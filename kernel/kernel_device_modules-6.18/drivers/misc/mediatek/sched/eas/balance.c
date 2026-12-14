// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#include <sched/sched.h>
#include <linux/sched/clock.h>

#include "common.h"
#include "sched_hook_ctrl.h"
#include "eas/eas_plus.h"
#include "balance.h"
#include "util/cpu_util.h"
#include "eas/shortcut/compress.h"
#include "vip.h"
#include "camera_policy.h"
#include "sugov/cpufreq.h"

#include "sched_trace.h"
#include "sched_lock_ctrl.h"
#include "mt-plat/mtk_irq_mon.h"

#define CORE_PAUSE_OUT		0
#define IB_ASYM_MISFIT		(0x02)
#define IB_SAME_CLUSTER		(0x01)
#define IB_OVERUTILIZATION	(0x04)

static DEFINE_PER_CPU(u64, next_update_new_balance_time_ns);

/* modified from kmainline can_migrate_task() */
int __mtk_can_migrate_task(struct task_struct *p, int dst_cpu, unsigned int flags)
{
	int src_cpu = task_cpu(p);
	struct rq *src_rq = cpu_rq(src_cpu);
	struct cpumask eff_mask;
	bool latency_sensitive;
	enum can_migrate_reject_reason reason;

	if (p->se.sched_delayed) {
		reason = SCHED_DELAYED;
		goto reject;
	}

	if (cpu_paused(dst_cpu)) {
		reason = CPU_PAUSED;
		goto reject;
	}

	/*
	 * A proxy-blocked task must be handled by find_proxy_task() to be
	 * migrated back to its lock owner's CPU. Pulling it here races with
	 * proxy_migrate_task() and traps __schedule() in the pick_again loop
	 * with IRQs disabled, eventually triggering watchdog reset.
	 */

	if (task_is_blocked(p)) {
		reason = TASK_BLOCKED;
		goto reject;
	}


	if (!cpumask_test_cpu(dst_cpu, p->cpus_ptr)) {
		reason = CPUS_PTR;
		goto reject;
	}

	if (task_is_vip(p, VVIP)) {
		int num_vip_src = num_vip_in_cpu(src_cpu, VVIP);
		int num_vip_dst = num_vip_in_cpu(dst_cpu, VVIP);

		if (num_vip_src-1 < num_vip_dst) {
			reason = VVIP_BALANCE;
			goto reject;
		} else if ((num_vip_src-1 == num_vip_dst) &&
			(arch_scale_cpu_capacity(src_cpu) > arch_scale_cpu_capacity(dst_cpu))) {
			reason = VVIP_CAPACITY;
			goto reject;
		}
	}

	if (task_on_cpu(src_rq, p) ||
		task_current_donor(src_rq, p)) {
		reason = TASK_ON_CPU;
		goto reject;
	}

	if (mtk_is_rd_overutilized(src_rq->rd))
		return true;

	compute_effective_softmask(p, &latency_sensitive, &eff_mask);
	if (latency_sensitive && !(cpumask_test_cpu(dst_cpu, &eff_mask))) {
		reason = LATENCY_SENSITIVE;
		goto reject;
	}
#if IS_ENABLED(CONFIG_MTK_PRIO_TASK_CONTROL)
	if ((prio_ctrl_is_low_prio_task(p) || prio_ctrl_is_high_prio_task(p)) &&
		!(cpumask_test_cpu(dst_cpu, &eff_mask)))
		goto reject;
#endif

	if ((flags & COMPRESS_CHECK) && src_cpu < dst_cpu) {
		int cpu_util_tal_est = mtk_effective_cpu_util_total_est(src_rq, NULL, NULL, NULL);

		if (shortcut_compress_cpu_should_keep_busy(src_cpu, cpu_util_tal_est)) {
			reason = COMPRESS_CHECK;
			goto reject;
		}
	}

	return true;

reject:
	if (trace_sched_can_migrate_task_reject_enabled())
		trace_sched_can_migrate_task_reject(p, src_cpu, dst_cpu, reason);
	return false;
}

int mtk_can_migrate_task(struct task_struct *p, int dst_cpu)
{
	return __mtk_can_migrate_task(p, dst_cpu, COMPRESS_CHECK);
}

/* hooked from kmainline can_migrate_task() */
void hook_can_migrate_task(void *data, struct task_struct *p, int dst_cpu, int *can_migrate)
{
	if (!get_eas_hook())
		return;

	*can_migrate = mtk_can_migrate_task(p, dst_cpu);
}

/* modified from kmainline detach_task() */
void detach_task(struct task_struct *p, struct rq *src_rq, int dst_cpu)
{
	lockdep_assert_rq_held(src_rq);

	deactivate_task(src_rq, p, DEQUEUE_NOCLOCK);
	set_task_cpu(p, dst_cpu);
}

/* modified from kmainline detach_one_task() */
static struct task_struct *detach_one_task(struct rq *src_rq, int dst_cpu)
{
	int src_cpu = src_rq->cpu;
	struct task_struct *p = NULL, *best_task = NULL, *backup = NULL;
	struct mtk_task *mts;
	int dst_capacity, src_capacity;
	int turn_point_util = cpu_util_margin_turn_point_util_get_with_key(src_cpu);
	unsigned int task_util_src, task_util_dst, margin_src;
	bool latency_sensitive = false, in_many_heavy_tasks;
	struct vip_rq *vip_rq = &per_cpu(vrq, src_rq->cpu);

	lockdep_assert_rq_held(src_rq);

	rcu_read_lock(); /* must hold runqueue lock for queue se is currently on */

	in_many_heavy_tasks = atomic_read(&system_in_many_heavy_tasks);

	if (is_dpt_v2_support()) {
		src_capacity = DPT_V2_MAX_RUNNING_TIME_LOCAL;
		dst_capacity = DPT_V2_MAX_RUNNING_TIME_LOCAL * cpu_freq_ceiling(dst_cpu) / get_cpu_max_freq(dst_cpu);
	} else {
		src_capacity = arch_scale_cpu_capacity(src_rq->cpu);
		dst_capacity = cpu_cap_ceiling(dst_cpu);
		margin_src = get_adaptive_margin_with_turn_point_util(src_cpu, turn_point_util);
	}

	list_for_each_entry_reverse(mts, &vip_rq->pushable_list, pushable_node) {
		p = task_of_mts(mts);
		if (!mtk_can_migrate_task(p, dst_cpu))
			continue;

		latency_sensitive = is_task_latency_sensitive(p);

		/*task_util = uclamp_task_util(p);*/
		if (is_dpt_v2_support()) {
			int using_uclamp_freq = 0;

			task_util_src = uclamp_task_util_dpt_v2(p, src_rq->cpu, &using_uclamp_freq);
			margin_src =
				using_uclamp_freq ?
				NO_MARGIN :
				get_adaptive_margin_with_turn_point_util(src_cpu, turn_point_util);

			task_util_dst = uclamp_task_util_dpt_v2(p, src_rq->cpu, &using_uclamp_freq);
		} else
			task_util_src = task_util_dst = uclamp_task_util(p);

		if (in_many_heavy_tasks &&
			!fits_capacity(task_util_src, src_capacity, margin_src)) {
			/* when too many big task, pull misfit runnable task */
			best_task = p;
			break;
		} else if (latency_sensitive &&
			task_util_dst <= dst_capacity) {
			best_task = p;
			break;
		} else if (latency_sensitive && !backup) {
			backup = p;
		}
	}
	p = best_task ? best_task : backup;

	if (p)
		detach_task(p, src_rq, dst_cpu);

	rcu_read_unlock();

	return p;
}

/* cloned from kmainline attach_task() */
static void attach_task(struct rq *rq, struct task_struct *p)
{
	lockdep_assert_rq_held(rq);

	WARN_ON_ONCE(task_rq(p) != rq);
	activate_task(rq, p, ENQUEUE_NOCLOCK);
	wakeup_preempt(rq, p, 0);
}

/* cloned from kmainline attach_one_task() */
void attach_one_task(struct rq *rq, struct task_struct *p)
{
	struct rq_flags rf;

	eas_rq_lock(rq, &rf);
	update_rq_clock(rq);
	attach_task(rq, p);
	eas_rq_unlock(rq, &rf);
}

/* modified from kmainline active_load_balance_cpu_stop() */
static int mtk_active_load_balance_cpu_stop(void *data)
{
	struct task_struct *target_task = data;
	int busiest_cpu = smp_processor_id();
	struct rq *busiest_rq = cpu_rq(busiest_cpu);
	int target_cpu = busiest_rq->push_cpu;
	struct rq *target_rq = cpu_rq(target_cpu);
	struct rq_flags rf;
	int deactivated = 0;

	local_irq_disable();
	raw_spin_lock(&target_task->pi_lock);
	eas_rq_lock(busiest_rq, &rf);

	if (task_cpu(target_task) != busiest_cpu ||
		(!cpumask_test_cpu(target_cpu, target_task->cpus_ptr)) ||
		task_on_cpu(busiest_rq, target_task) ||
		task_current_donor(busiest_rq, target_task) ||
		target_rq == busiest_rq)
		goto out_unlock;

	if (!task_on_rq_queued(target_task))
		goto out_unlock;

	if (!cpu_active(busiest_cpu) || !cpu_active(target_cpu))
		goto out_unlock;

	if (cpu_paused(busiest_cpu) || cpu_paused(target_cpu))
		goto out_unlock;

	/* Make sure the requested CPU hasn't gone down in the meantime: */
	if (unlikely(!busiest_rq->active_balance))
		goto out_unlock;

	/* Is there any task to move? */
	if (busiest_rq->nr_running <= 1)
		goto out_unlock;

	update_rq_clock(busiest_rq);
	deactivate_task(busiest_rq, target_task, DEQUEUE_NOCLOCK);
	set_task_cpu(target_task, target_cpu);
	deactivated = 1;
out_unlock:
	busiest_rq->active_balance = 0;
	eas_rq_unlock(busiest_rq, &rf);

	if (deactivated)
		attach_one_task(target_rq, target_task);

	raw_spin_unlock(&target_task->pi_lock);
	put_task_struct(target_task);

	local_irq_enable();
	return 0;
}

/* modified from kmainline sched_balance_rq() about need_active_balance() */
int migrate_running_task(int this_cpu, struct task_struct *p, struct rq *target, int reason);
int migrate_running_task(int this_cpu, struct task_struct *p, struct rq *target, int reason)
{
	int active_balance = false;
	unsigned long flags;
	bool latency_sensitive = false;
	struct cpumask effective_softmask;

	compute_effective_softmask(p, &latency_sensitive, &effective_softmask);

	eas_raw_spin_rq_lock_irqsave(target, flags);
	if (!target->active_balance &&
		(task_rq(p) == target) && READ_ONCE((p)->__state) != TASK_DEAD &&
#if IS_ENABLED(CONFIG_MTK_PRIO_TASK_CONTROL)
		 !(latency_sensitive && !cpumask_test_cpu(this_cpu, &effective_softmask)) &&
		 !((prio_ctrl_is_low_prio_task(p) || prio_ctrl_is_high_prio_task(p)) &&
		 !cpumask_test_cpu(this_cpu, &effective_softmask))) {
#else
		 !(latency_sensitive && !cpumask_test_cpu(this_cpu, &effective_softmask))) {
#endif
		target->active_balance = 1;
		target->push_cpu = this_cpu;
		active_balance = true;
		get_task_struct(p);
	}

	preempt_disable();
	eas_raw_spin_rq_unlock_irqrestore(target, flags);
	if (active_balance) {
		if (trace_sched_force_migrate_enabled())
			trace_sched_force_migrate(p, this_cpu, reason);

		stop_one_cpu_nowait(cpu_of(target),
				mtk_active_load_balance_cpu_stop,
				p, &target->active_balance_work);
	}
	preempt_enable();
	return active_balance;
}

/* hooked from kmainline sched_balance_newidle() */
void hook_sched_balance_newidle(void *data, struct rq *this_rq, struct rq_flags *rf, int *pulled_task, int *done)
{
	int cpu;
	struct rq *src_rq, *misfit_task_rq = NULL;
	struct task_struct *p = NULL, *best_running_task = NULL;
	struct rq_flags src_rf;
	int this_cpu = this_rq->cpu;
	unsigned long misfit_load = 0;
	u64 now_ns;
	bool latency_sensitive = false;
	struct cpumask effective_softmask;

	if (!get_eas_hook())
		return;

	if (cpu_paused(this_cpu)) {
		*done = 1;
		return;
	}

	/*
	 * There is a task waiting to run. No need to search for one.
	 * Return 0; the task will be enqueued when switching to idle.
	 */
	if (this_rq->ttwu_pending)
		return;

	/*
	 * We must set idle_stamp _before_ calling idle_balance(), such that we
	 * measure the duration of idle_balance() as idle time.
	 */
	this_rq->idle_stamp = rq_clock(this_rq);

	/*
	 * Do not pull tasks towards !active CPUs...
	 */
	if (!cpu_active(this_cpu))
		return;

	/* if camera new idle enabled, bypass to the other dicissuon*/
	if (is_sched_camera_new_idle()) {
		camera_new_idle(this_rq, rf, pulled_task, done);
		return;
	}

	now_ns = ktime_get_real_ns();
	if (now_ns < per_cpu(next_update_new_balance_time_ns, this_cpu))
		return;
	per_cpu(next_update_new_balance_time_ns, this_cpu) = now_ns + new_idle_balance_interval_ns;

	if (trace_sched_next_new_balance_enabled())
		trace_sched_next_new_balance(now_ns, per_cpu(next_update_new_balance_time_ns, this_cpu));

	if (shortcut_compress_sys_should_keep_busy()) {
		*done = 1;
		return;
	}

	/*
	 * This is OK, because current is on_cpu, which avoids it being picked
	 * for load-balance and preemption/IRQs are still disabled avoiding
	 * further scheduler activity on it and we're being very careful to
	 * re-start the picking loop.
	 */
	rq_unpin_lock(this_rq, rf);
	eas_raw_spin_rq_unlock(this_rq);

	this_cpu = this_rq->cpu;

	/* try to pull runnable VVIP if this_cpu is in big gear */
	if (try_to_pull_VVIP(this_cpu))
		goto out;

	/* try to pull VIP tasks with vip_timer enabled */
	if (try_to_pull_VIP(this_cpu))
		goto out;

	for_each_cpu(cpu, cpu_active_mask) {
		if (cpu == this_cpu)
			continue;

		src_rq = cpu_rq(cpu);
		eas_rq_lock_irqsave(src_rq, &src_rf);
		update_rq_clock(src_rq);
		if (src_rq->active_balance) {
			eas_rq_unlock_irqrestore(src_rq, &src_rf);
			continue;
		}
		if ((src_rq->misfit_task_load > misfit_load) &&
			(cpu_cap_ceiling(this_cpu) > cpu_cap_ceiling(cpu))) {
			p = src_rq->curr;
			if (p) {
				compute_effective_softmask(p, &latency_sensitive,
							&effective_softmask);
				if (p->policy == SCHED_NORMAL &&
					cpumask_test_cpu(this_cpu, p->cpus_ptr) &&
					!(latency_sensitive &&
					!cpumask_test_cpu(this_cpu, &effective_softmask))) {

					misfit_task_rq = src_rq;
					misfit_load = src_rq->misfit_task_load;
					if (best_running_task)
						put_task_struct(best_running_task);
					best_running_task = p;
					get_task_struct(best_running_task);
				}
			}
			p = NULL;
		}

		if (src_rq->nr_running <= 1) {
			eas_rq_unlock_irqrestore(src_rq, &src_rf);
			continue;
		}

		p = detach_one_task(src_rq, this_cpu);

		eas_rq_unlock_irqrestore(src_rq, &src_rf);

		if (p) {
			if (trace_sched_force_migrate_enabled())
				trace_sched_force_migrate(p, this_cpu, MIGR_IDLE_BALANCE);
			attach_one_task(this_rq, p);
			break;
		}
	}

	/*
	 * If p is null meaning that we have not pull a runnable task, we try to
	 * pull a latency sensitive running task.
	 */
	if (!p && misfit_task_rq)
		*done = migrate_running_task(this_cpu, best_running_task,
					misfit_task_rq, MIGR_IDLE_PULL_MISFIT_RUNNING);
	if (best_running_task)
		put_task_struct(best_running_task);
out:
	eas_raw_spin_rq_lock(this_rq);
	/*
	 * While browsing the domains, we released the rq lock, a task could
	 * have been enqueued in the meantime. Since we're not going idle,
	 * pretend we pulled a task.
	 */
	if (this_rq->cfs.h_nr_queued && !*pulled_task)
		*pulled_task = 1;

	/* Is there a task of a high priority class? */
	if (this_rq->nr_running != this_rq->cfs.h_nr_queued)
		*pulled_task = -1;

	if (*pulled_task)
		this_rq->idle_stamp = 0;

	if (*pulled_task != 0)
		*done = 1;

	rq_repin_lock(this_rq, rf);

}

static int select_bigger_idle_cpu(struct task_struct *p)
{
	unsigned long task_cpu_capacity = cpu_cap_ceiling(task_cpu(p));

	for (int cluster_idx = 0; cluster_idx < num_sched_clusters; cluster_idx++) {
		struct cpumask *clustered_cpus = get_gear_cpumask(cluster_idx);
		unsigned long cluster_cpu_capacity = cpu_cap_ceiling(cpumask_first(clustered_cpus));
		int cpu_idx = -1;

		if (cluster_cpu_capacity <= task_cpu_capacity)
			continue;

		for_each_cpu_and(cpu_idx, clustered_cpus, cpu_active_mask) {
			if (!cpumask_test_cpu(cpu_idx, p->cpus_ptr))
				continue;
			if (cpu_paused(cpu_idx))
				continue;
			if (mtk_available_idle_cpu(cpu_idx))
				return cpu_idx;
		}
	}

	return -1;
}

void check_for_migration(struct task_struct *p)
{
	int new_cpu = -1, better_idle_cpu = -1;
	int cpu = task_cpu(p);
	struct rq *rq = cpu_rq(cpu);
#if IS_ENABLED(CONFIG_MTK_PRIO_TASK_CONTROL)
	bool is_low_prio_task = prio_ctrl_is_low_prio_task(p);
	bool is_high_prio_task = prio_ctrl_is_high_prio_task(p);
#endif

	irq_log_store();

	if (rq->misfit_task_load) {
		struct em_perf_domain *pd;
		struct cpufreq_policy *policy;
		int opp_curr = 0, thre = 0, thre_idx = 0;

		if (rq->curr->__state != TASK_RUNNING ||
			rq->curr->nr_cpus_allowed == 1)
			return;

		pd = em_cpu_get(cpu);
		if (!pd)
			return;

		thre_idx = (pd->nr_perf_states >> 3) - 1;
		if (thre_idx >= 0)
			thre = pd->em_table->state[thre_idx].frequency;

		policy = cpufreq_cpu_get(cpu);
		irq_log_store();

		if (policy) {
			opp_curr = policy->cur;
			cpufreq_cpu_put(policy);
		}

		if (opp_curr <= thre) {
			irq_log_store();
			return;
		}

		irq_log_store();
		raw_spin_lock(&p->pi_lock);
		irq_log_store();

		new_cpu = p->sched_class->select_task_rq(p, cpu, WF_TTWU);
		irq_log_store();

		raw_spin_unlock(&p->pi_lock);

		if ((new_cpu < 0) || new_cpu >= MAX_NR_CPUS ||
#if IS_ENABLED(CONFIG_MTK_PRIO_TASK_CONTROL)
			((cpu_cap_ceiling(new_cpu) <= cpu_cap_ceiling(cpu)) && !is_low_prio_task))
#else
			(cpu_cap_ceiling(new_cpu) <= cpu_cap_ceiling(cpu)))
#endif
			better_idle_cpu = select_bigger_idle_cpu(p);

		if (better_idle_cpu >= 0)
			new_cpu = better_idle_cpu;

		if (new_cpu < 0) {
			irq_log_store();
			return;
		}

		irq_log_store();
		if ((better_idle_cpu >= 0) ||
			(new_cpu < MAX_NR_CPUS && new_cpu >= 0 &&
#if IS_ENABLED(CONFIG_MTK_PRIO_TASK_CONTROL)
			((is_low_prio_task && (cpu_cap_ceiling(new_cpu) <= cpu_cap_ceiling(cpu))) ||
			(is_high_prio_task && (cpu_cap_ceiling(new_cpu) >= cpu_cap_ceiling(cpu))) ||
			(!is_low_prio_task && !is_high_prio_task &&
			(cpu_cap_ceiling(new_cpu) > cpu_cap_ceiling(cpu)))))) {
#else
			(cpu_cap_ceiling(new_cpu) > cpu_cap_ceiling(cpu)))) {
#endif
			migrate_running_task(new_cpu, p, rq, MIGR_TICK_PULL_MISFIT_RUNNING);
			irq_log_store();
		} else {
#if IS_ENABLED(CONFIG_MTK_SCHED_BIG_TASK_ROTATE)
			int thre_rot = 0, thre_rot_idx = 0;

			thre_rot_idx = (pd->nr_perf_states >> 1) - 1;
			if (thre_rot_idx >= 0)
				thre_rot = pd->em_table->state[thre_rot_idx].frequency;

			if (opp_curr > thre_rot) {
				task_check_for_rotation(rq);
				irq_log_store();
			}

#endif
		}
	}

	irq_log_store();
}

static inline bool check_faster_idle_balance(struct sched_group *busiest, struct rq *dst_rq)
{

	int src_cpu = cpumask_first(sched_group_span(busiest));
	int dst_cpu = cpu_of(dst_rq);
	int cpu;

	if (cpu_cap_ceiling(dst_cpu) <= cpu_cap_ceiling(src_cpu))
		return false;

	for_each_cpu(cpu, sched_group_span(busiest)) {
		if (cpu_rq(cpu)->misfit_task_load)
			return true;
	}

	return false;
}

void hook_sched_balance_find_src_group(void *data,
	struct sched_group *busiest, struct rq *dst_rq, int *out_balance)
{
	int src_cpu = -1;
	int dst_cpu = dst_rq->cpu;


	if (!get_eas_hook())
		return;

	if (cpu_paused(dst_cpu)) {
		*out_balance = 1;
		if (trace_sched_balance_find_src_group_enabled())
			trace_sched_balance_find_src_group(src_cpu, dst_cpu,
								*out_balance, CORE_PAUSE_OUT);
		return;
	}

	if (busiest) {
		int dst_cpu = dst_rq->cpu;
		int fbg_reason = 0;

		src_cpu = cpumask_first(sched_group_span(busiest));

		/*
		 *  1.same cluster
		 *  2.not same cluster but dst_cpu has a higher capacity and
		 *    busiest group has misfit task. The purpose of this condition
		 *    is trying to let misfit task goto hiehger cpu.
		 */
		if (cpumask_test_cpu(src_cpu, get_gear_cpumask(topology_cluster_id(dst_cpu)))) {
			*out_balance = 0;
			fbg_reason |= IB_SAME_CLUSTER;
		} else if (check_faster_idle_balance(busiest, dst_rq)) {
			*out_balance = 0;
			fbg_reason |= IB_ASYM_MISFIT;
		} else if (check_has_overutilize_cpu(sched_group_span(busiest))) {
			*out_balance = 0;
			fbg_reason |= IB_OVERUTILIZATION;
		}

		if (trace_sched_balance_find_src_group_enabled())
			trace_sched_balance_find_src_group(src_cpu, dst_cpu,
								*out_balance, fbg_reason);
	}
}

void hook_sched_nohz_balancer_kick(void *data, struct rq *rq, unsigned int *flags, int *done)
{
	if (!get_eas_hook())
		return;

	/* carefully to add policy(s) here in ordered NOT to by pass util update of idle cpus */

	if (trace_sched_nohz_balance_enabled()) {
		enum nohz_balance_policy policy = GKI;

		trace_sched_nohz_balance(rq, policy);
	}
}
