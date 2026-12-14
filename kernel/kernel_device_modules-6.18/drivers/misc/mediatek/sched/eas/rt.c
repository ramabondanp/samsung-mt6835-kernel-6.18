// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023 MediaTek Inc.
 */
#include <linux/sched/cputime.h>
#include <sched/sched.h>
#include <linux/cpuidle.h>
#include "util/cpu_util.h"
#include "../sugov/cpufreq.h"
#include "common.h"
#include "sched_hook_ctrl.h"
#include "sched_knob_ctrl.h"
#include "eas_plus.h"
#include "eas_trace.h"
#include "vip.h"
#include "shortcut/compress.h"
#include "camera_policy.h"
#include <mt-plat/mtk_irq_mon.h>

bool skip_hiIRQ_enable;
void init_skip_hiIRQ(void)
{
	skip_hiIRQ_enable = sched_skip_hiIRQ_enable_get();
}

static inline void rt_energy_aware_output_init(struct rt_energy_aware_output *rt_ea_output,
			struct task_struct *p)
{
	rt_ea_output->rt_cpus = 0;
	rt_ea_output->cfs_cpus = 0;
	rt_ea_output->idle_cpus = 0;
	rt_ea_output->cfs_lowest_cpu = -1;
	rt_ea_output->cfs_lowest_prio = 0;
	rt_ea_output->cfs_lowest_pid = -1;
	rt_ea_output->rt_lowest_cpu = -1;
	rt_ea_output->rt_lowest_prio = p->prio;
	rt_ea_output->rt_lowest_pid = -1;
	rt_ea_output->shortcut = 0;
	rt_ea_output->select_reason = 0;
	rt_ea_output->rt_aggre_preempt_enable = -1;
}

#if IS_ENABLED(CONFIG_RT_SOFTINT_OPTIMIZATION)
/*
 * Return whether the task on the given cpu is currently non-preemptible
 * while handling a potentially long softint, or if the task is likely
 * to block preemptions soon because it is a ksoftirq thread that is
 * handling slow softints.
 */
bool task_may_not_preempt(struct task_struct *task, int cpu)
{
	__u32 softirqs = per_cpu(active_softirqs, cpu) |
			local_softirq_pending();

	struct task_struct *cpu_ksoftirqd = per_cpu(ksoftirqd, cpu);

	return ((softirqs & LONG_SOFTIRQ_MASK) &&
		(task == cpu_ksoftirqd ||
		 task_thread_info(task)->preempt_count & SOFTIRQ_MASK));
}
#else
static inline bool task_may_not_preempt(struct task_struct *task, int cpu)
{
	return false;
}
#endif /* CONFIG_RT_SOFTINT_OPTIMIZATION */

#if IS_ENABLED(CONFIG_SMP)
static inline bool should_honor_rt_sync(struct rq *rq, struct task_struct *p,
					bool sync)
{
	/*
	 * If the waker is CFS, then an RT sync wakeup would preempt the waker
	 * and force it to run for a likely small time after the RT wakee is
	 * done. So, only honor RT sync wakeups from RT wakers.
	 */
	return sync && task_has_rt_policy(rq->curr) &&
		p->prio <= rq->rt.highest_prio.next &&
		rq->rt.rt_nr_running <= 2;
}
#else
static inline bool should_honor_rt_sync(struct rq *rq, struct task_struct *p,
					bool sync)
{
	return 0;
}
#endif

#if IS_ENABLED(CONFIG_UCLAMP_TASK)
/*
 * Verify the fitness of task @p to run on @cpu taking into account the uclamp
 * settings.
 *
 * This check is only important for heterogeneous systems where uclamp_min value
 * is higher than the capacity of a @cpu. For non-heterogeneous system this
 * function will always return true.
 *
 * The function will return true if the capacity of the @cpu is >= the
 * uclamp_min and false otherwise.
 *
 * Note that uclamp_min will be clamped to uclamp_max if uclamp_min
 * > uclamp_max.
 */

/* should we change here? */
static inline bool rt_task_fits_capacity(struct task_struct *p, int cpu)
{
	unsigned int min_cap;
	unsigned int max_cap;
	unsigned int cpu_cap;

	/* Only heterogeneous systems can benefit from this check */
	if (!likely(mtk_sched_asym_cpucapacity))
		return true;

	min_cap = uclamp_eff_value(p, UCLAMP_MIN);
	max_cap = uclamp_eff_value(p, UCLAMP_MAX);

	cpu_cap = arch_scale_cpu_capacity(cpu);

	return cpu_cap >= min(min_cap, max_cap);
}
#else
static inline bool rt_task_fits_capacity(struct task_struct *p, int cpu)
{
	return true;
}
#endif

inline unsigned long mtk_sched_cpu_util(int cpu)
{
	unsigned long util;

	util = mtk_effective_cpu_util_total(
				cpu, NULL, -1, 0,
				NULL, NULL, NULL, NULL,
				NULL, 0, false, false);

	return util;
}

inline unsigned long mtk_sched_max_util(struct task_struct *p, int cpu,
						unsigned long min_cap, unsigned long max_cap)
{
	unsigned long min, max, util;

	util = mtk_effective_cpu_util_total(
				cpu, p, -1, 1,
				&min, &max, &min_cap, &max_cap,
				NULL, 0, false, false);

	return util;
}

unsigned int min_highirq_load[MAX_NR_CPUS] = {
	[0 ... MAX_NR_CPUS-1] = SCHED_CAPACITY_SCALE /* default 1024 */
};

unsigned int irq_ratio[MAX_NR_CPUS] = {
	[0 ... MAX_NR_CPUS-1] = 100 /* default irq=cpu */
};

inline void __set_cpu_irqUtil_threshold(int cpu, unsigned int min_util)
{
	min_highirq_load[cpu] = min_util;
}

inline void __set_cpu_irqRatio_threshold(int cpu, unsigned int min_ratio)
{
	irq_ratio[cpu] = min_ratio;
}

inline void __unset_cpu_irqUtil_threshold(int cpu)
{
	min_highirq_load[cpu] = SCHED_CAPACITY_SCALE;
}

inline void __unset_cpu_irqRatio_threshold(int cpu)
{
	irq_ratio[cpu] = 100;
}

int set_cpu_irqUtil_threshold(int cpu, int min_util);
int set_cpu_irqUtil_threshold(int cpu, int min_util)
{
	int ret = 0;

	/* check feature is enabled */
	if (!skip_hiIRQ_enable)
		goto done;

	/* check cpu validity */
	if (cpu < 0 || cpu > MAX_NR_CPUS-1)
		goto done;

	/* check util validity */
	if (min_util < 0 || min_util > SCHED_CAPACITY_SCALE)
		goto done;

	__set_cpu_irqUtil_threshold(cpu, min_util);
	ret = 1;

done:
	return ret;
}
EXPORT_SYMBOL_GPL(set_cpu_irqUtil_threshold);

int unset_cpu_irqUtil_threshold(int cpu);
int unset_cpu_irqUtil_threshold(int cpu)
{
	int ret = 0;

	/* check feature is enabled */
	if (!skip_hiIRQ_enable)
		goto done;

	/* check cpu validity */
	if (cpu < 0 || cpu > MAX_NR_CPUS-1)
		goto done;

	__unset_cpu_irqUtil_threshold(cpu);
	ret = 1;

done:
	return ret;
}
EXPORT_SYMBOL_GPL(unset_cpu_irqUtil_threshold);

int get_cpu_irqUtil_threshold(int cpu)
{
	int val = -1;

	/* check feature is enabled */
	if (!skip_hiIRQ_enable)
		goto done;

	/* check cpu validity */
	if (cpu < 0 || cpu > MAX_NR_CPUS-1)
		goto done;

	val = min_highirq_load[cpu];

done:
	return val;
}
EXPORT_SYMBOL_GPL(get_cpu_irqUtil_threshold);

int set_cpu_irqRatio_threshold(int cpu, int min_ratio);
int set_cpu_irqRatio_threshold(int cpu, int min_ratio)
{
	int ret = 0;

	/* check feature is enabled */
	if (!skip_hiIRQ_enable)
		goto done;

	/* check cpu validity */
	if (cpu < 0 || cpu > MAX_NR_CPUS-1)
		goto done;

	/* check util validity */
	if (min_ratio < 0 || min_ratio > 100)
		goto done;

	__set_cpu_irqRatio_threshold(cpu, min_ratio);
	ret = 1;

done:
	return ret;
}
EXPORT_SYMBOL_GPL(set_cpu_irqRatio_threshold);

int unset_cpu_irqRatio_threshold(int cpu);
int unset_cpu_irqRatio_threshold(int cpu)
{
	int ret = 0;

	/* check feature is enabled */
	if (!skip_hiIRQ_enable)
		goto done;

	/* check cpu validity */
	if (cpu < 0 || cpu > MAX_NR_CPUS-1)
		goto done;

	__unset_cpu_irqRatio_threshold(cpu);
	ret = 1;

done:
	return ret;
}
EXPORT_SYMBOL_GPL(unset_cpu_irqRatio_threshold);

int get_cpu_irqRatio_threshold(int cpu)
{
	int val = -1;

	/* check feature is enabled */
	if (!skip_hiIRQ_enable)
		goto done;

	/* check cpu validity */
	if (cpu < 0 || cpu > MAX_NR_CPUS-1)
		goto done;

	val = irq_ratio[cpu];

done:
	return val;
}
EXPORT_SYMBOL_GPL(get_cpu_irqRatio_threshold);

inline int cpu_high_irqload(int cpu)
{
	unsigned long irq_util, cpu_util;

	if (!skip_hiIRQ_enable)
		return 0;

	if (min_highirq_load[cpu] == SCHED_CAPACITY_SCALE)
		return 0;

	irq_util = cpu_util_irq(cpu_rq(cpu));
	if (irq_util < min_highirq_load[cpu])
		return 0;

	cpu_util = mtk_sched_cpu_util(cpu);
	if (irq_util * 100 < cpu_util * irq_ratio[cpu])
		return 0;

	return 1;
}

inline unsigned int mtk_get_idle_exit_latency(int cpu,
			struct rt_energy_aware_output *rt_ea_output)
{
	struct cpuidle_state *idle;
	struct task_struct *curr;

	/* CPU is idle */
	if (mtk_available_idle_cpu(cpu)) {
		if (rt_ea_output)
			rt_ea_output->idle_cpus = (rt_ea_output->idle_cpus | (1 << cpu));

		idle = idle_get_state(cpu_rq(cpu));
		if (idle)
			return idle->exit_latency;

		/* CPU is in WFI */
		return 0;
	}

	if (rt_ea_output) {
		curr = cpu_rq(cpu)->curr;
		if (curr && (curr->policy == SCHED_NORMAL)) {
			rt_ea_output->cfs_cpus = (rt_ea_output->cfs_cpus | (1 << cpu));

			if ((curr->prio > rt_ea_output->cfs_lowest_prio)
				&& (!task_may_not_preempt(curr, cpu))) {
				rt_ea_output->cfs_lowest_prio = curr->prio;
				rt_ea_output->cfs_lowest_cpu = cpu;
				rt_ea_output->cfs_lowest_pid = curr->pid;
			}
		}

		if (curr && rt_task(curr)) {
			rt_ea_output->rt_cpus = (rt_ea_output->rt_cpus | (1 << cpu));

			if (curr->prio > rt_ea_output->rt_lowest_prio) {
				rt_ea_output->rt_lowest_prio = curr->prio;
				rt_ea_output->rt_lowest_cpu = cpu;
				rt_ea_output->rt_lowest_pid = curr->pid;
			}
		}
	}

	/* CPU is not idle */
	return UINT_MAX;
}

void track_sched_cpu_util(struct task_struct *p, int cpu,
			unsigned long min_cap, unsigned long max_cap)
{
	if (trace_sched_cpu_util_other_enabled())
		trace_sched_cpu_util_other(p, cpu, skip_hiIRQ_enable, min_cap, max_cap);
}

static void mtk_rt_energy_aware_wake_cpu(struct task_struct *p,
			struct cpumask *lowest_mask, int ret, int *best_cpu, bool energy_eval,
			struct rt_energy_aware_output *rt_ea_output, int source)
{
	int dpt_v2_support = is_dpt_v2_support();
	dpt_v2_cap_params_struct dpt_v2_cap_params[MAX_NR_CPUS] = {0};
	bool __rt_aggre_preempt_enable = rt_ea_output->rt_aggre_preempt_enable;
	unsigned long min_cap = uclamp_eff_value(p, UCLAMP_MIN);
	unsigned long max_cap = uclamp_eff_value(p, UCLAMP_MAX);
	int order_index, end_index, reverse;
	unsigned long util_cum[MAX_NR_CPUS] = {[0 ... MAX_NR_CPUS-1] = ULONG_MAX};
	unsigned long pwr_eff, this_pwr_eff;
	struct perf_domain *target_pd, *pd;
	int cluster, cpu, weight;
	cpumask_t candidates;

	mtk_get_gear_indicies(p, &order_index, &end_index, &reverse, false);

	end_index = energy_eval ? end_index : 0;

	cpumask_copy(&candidates, lowest_mask);
	cpumask_clear(&candidates);

	irq_log_store();
	/* No targets found */
	if (!ret)
		return;

	rcu_read_lock();

	pd = rcu_dereference((cpu_rq(smp_processor_id())->rd)->pd);
	/* pd not existed */
	if (!pd)
		goto unlock;

	irq_log_store();
	for (cluster = 0; cluster < num_sched_clusters; cluster++) {
		struct cpumask *this_gear_hint_cpus = &cpu_array[order_index][cluster][reverse];
		struct cpumask this_usable_cpus, next_usable_cpus;
		int this_order_cluster = -1;
		int best_idle_cpu_cluster = -1;
		int best_non_idle_cpu_cluster = -1;
		int non_idle_cpu_prio = -1;
		unsigned long best_cpu_util_cum = ULONG_MAX;
		unsigned long cpu_util_cum = ULONG_MAX;
		unsigned long non_idle_cpu_util_cum = ULONG_MAX;
		unsigned long best_idle_exit_latency = ULONG_MAX;
		unsigned long cpu_idle_exit_latency = ULONG_MAX;
		bool best_cpu_has_lt = true;
		bool cpu_has_lt = true;

		target_pd = rcu_dereference(pd);
		target_pd = find_pd(target_pd,
				cpumask_first(&cpu_array[order_index][cluster][reverse]));
		if (!target_pd)
			continue;

		cpumask_and(&this_usable_cpus, this_gear_hint_cpus, cpu_active_mask);
		cpumask_and(&this_usable_cpus, &this_usable_cpus, p->cpus_ptr);
		cpumask_andnot(&this_usable_cpus, &this_usable_cpus, cpu_pause_mask);
		cpumask_and(&this_usable_cpus, &this_usable_cpus, lowest_mask);

		if (cpumask_empty(&this_usable_cpus))
			continue;

		this_order_cluster = topology_cluster_id(cpumask_first(&this_usable_cpus));

		cpumask_clear(&next_usable_cpus);
		if (cluster < end_index) {
			struct cpumask *next_gear_hint_cpus =
				&cpu_array[order_index][cluster + 1][reverse];

			cpumask_and(&next_usable_cpus, next_gear_hint_cpus, cpu_active_mask);
			cpumask_and(&next_usable_cpus, &next_usable_cpus, p->cpus_ptr);
			cpumask_andnot(&next_usable_cpus, &next_usable_cpus, cpu_pause_mask);
			cpumask_and(&next_usable_cpus, &next_usable_cpus, lowest_mask);
		}

		if (order_index == 0) {
			int compress_cpu = compress_to_cpu(p, &min_cap, &max_cap,
							this_order_cluster, &this_usable_cpus,
							&next_usable_cpus, NULL, source);

			if (compress_cpu >= 0) {
				cpumask_set_cpu(compress_cpu, &candidates);

				/* set policy if no future competition among candidates */
				if (cpumask_weight(&candidates) == 1)
					rt_ea_output->select_reason
						= rt_ea_output->shortcut = LB_SHORTCUT_COMPRESS;
				else
					util_cum[compress_cpu] = mtk_sched_max_util(
						p, compress_cpu, min_cap, max_cap);

				goto target;
			}
		}

		for_each_cpu(cpu, &this_usable_cpus) {
			track_sched_cpu_util(p, cpu, min_cap, max_cap);

			if (cpu_high_irqload(cpu))
				continue;

			/* RT task skips cpu that runs latency_sensitive or vip tasks */
			cpu_has_lt = is_task_latency_sensitive(cpu_rq(cpu)->curr);

#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
			cpu_has_lt = cpu_has_lt || sum_num_vip_in_cpu(cpu);
#endif

			/*
			 * When the best cpu is suitable and the current is not,
			 * skip it
			 */
			if (cpu_has_lt && !best_cpu_has_lt)
				continue;

			/* record best non-idle cpu in gear if gear don't have idle cpus */
			if (dpt_v2_support) {
				unsigned long dpt_v2_cpu_util_local = 0, dpt_v2_coef1_util_local = 0;
				unsigned long dpt_v2_coef2_util_local = 0, min, max, unused[2];
				int IPC_scaling_factor = get_task_ipc_scaling_factor(p, topology_cluster_id(cpu));

				if (cpu == 7)
					IPC_scaling_factor = 1024;

				mtk_cpu_util_cfs_dpt_v2(cpu, &dpt_v2_cpu_util_local, &dpt_v2_coef1_util_local,
					&dpt_v2_coef2_util_local);
				mtk_effective_cpu_util_dpt_v2(cpu, &dpt_v2_cpu_util_local, &dpt_v2_coef1_util_local, &dpt_v2_coef2_util_local, p, &min, &max);
				cpu_util_cum = dpt_v2_util2cap_needed_local_hook(dpt_v2_cpu_util_local,
					dpt_v2_coef1_util_local, dpt_v2_coef2_util_local, unused);
				dpt_v2_uclamp2local_cap_hook(cpu, false, &min_cap, &max_cap);

				min = max(min, min_cap);
				/*
				* If there is no active max uclamp constraint,
				* directly use task's one, otherwise keep max.
				*/
				if (uclamp_rq_is_idle(cpu_rq(cpu)))
					max = max_cap;
				else
					max = max(max, max_cap);

				if (mtk_uclamp_involve(min, max))
					cpu_util_cum = (cpu_util_cum * DEFAULT_MARGIN) >> SCHED_CAPACITY_SHIFT;
				else
					cpu_util_cum = get_cpu_util_with_margin(cpu, cpu_util_cum);

				cpu_util_cum = sugov_effective_cpu_perf_clamp(cpu_util_cum, min, max);

				dpt_v2_cap_params[cpu].cpu_util_local = dpt_v2_cpu_util_local;
				dpt_v2_cap_params[cpu].total_util_local = (dpt_v2_cpu_util_local+dpt_v2_coef1_util_local+dpt_v2_coef2_util_local);
				dpt_v2_cap_params[cpu].IPC_scaling_factor = IPC_scaling_factor;
			} else
				cpu_util_cum = mtk_sched_max_util(
							p, cpu, min_cap, max_cap);

			util_cum[cpu] = cpu_util_cum;
			if (__rt_aggre_preempt_enable &&
				!cpu_has_lt && ((cpu_rq(cpu)->curr->policy) == SCHED_NORMAL)) {
				if (((cpu_rq(cpu)->curr->prio) > non_idle_cpu_prio) ||
					(((cpu_rq(cpu)->curr->prio) == non_idle_cpu_prio)
						&& (non_idle_cpu_util_cum > cpu_util_cum))) {
					best_non_idle_cpu_cluster = cpu;
					non_idle_cpu_prio = (cpu_rq(cpu)->curr->prio);
					non_idle_cpu_util_cum = cpu_util_cum;
				}
			}

			/*
			 * If candidate CPU is the previous CPU, select it.
			 * Otherwise, if its load is same with best_cpu and in
			 * a shallow C-State, select it. If all above
			 * conditions are same, select the least cumulative
			 * window demand CPU.
			 */
			cpu_idle_exit_latency = mtk_get_idle_exit_latency(cpu, rt_ea_output);

			if (cpu_idle_exit_latency == UINT_MAX)
				continue;

			if (best_idle_exit_latency < cpu_idle_exit_latency)
				continue;

			if (best_idle_exit_latency == cpu_idle_exit_latency &&
					best_cpu_util_cum < cpu_util_cum)
				continue;

			best_idle_exit_latency = cpu_idle_exit_latency;
			best_cpu_util_cum = cpu_util_cum;
			best_idle_cpu_cluster = cpu;
			best_cpu_has_lt = cpu_has_lt;
		}

		if (best_idle_cpu_cluster != -1)
			cpumask_set_cpu(best_idle_cpu_cluster, &candidates);
		else if (best_non_idle_cpu_cluster != -1) {
			rt_ea_output->select_reason = LB_RT_NON_IDLE;
			cpumask_set_cpu(best_non_idle_cpu_cluster, &candidates);
		}

		if ((cluster >= end_index) && (!cpumask_empty(&candidates)))
			break;
	}
	irq_log_store();

	if ((cluster > end_index) && target_pd)
		rt_ea_output->select_reason = LB_FAIL;

target:
	weight = cpumask_weight(&candidates);

	if (!weight)
		goto unlock;

	if (weight == 1) {
		/* fast path */
		*best_cpu = cpumask_first(&candidates);
		goto unlock;
	} else {
		int wl;

		wl = get_em_wl();
		pwr_eff = ULONG_MAX;
		/* compare pwr_eff among clusters */
		irq_log_store();
		for_each_cpu(cpu, &candidates) {
			this_pwr_eff = calc_pwr_eff(wl, cpu, util_cum[cpu],
						NULL, dpt_v2_support, dpt_v2_cap_params[cpu]);

			if (trace_sched_aware_energy_rt_enabled())
				trace_sched_aware_energy_rt(p, cpu, &candidates,
					rt_ea_output->select_reason, wl,
					this_pwr_eff, pwr_eff, util_cum[cpu]);

			if (this_pwr_eff < pwr_eff) {
				pwr_eff = this_pwr_eff;
				*best_cpu = cpu;
			}
		}
		irq_log_store();
	}

unlock:
	rcu_read_unlock();
}

DEFINE_PER_CPU(cpumask_var_t, mtk_select_rq_rt_mask);

void mtk_select_task_rq_rt(void *data, struct task_struct *p, int source_cpu,
				int sd_flag, int flags, int *target_cpu)
{
	struct task_struct *curr;
	struct rq *rq, *this_cpu_rq;
	bool may_not_preempt;
	bool sync = !!(flags & WF_SYNC);
	int ret, target = -1, this_cpu, select_reason = -1;
	struct cpumask *lowest_mask = this_cpu_cpumask_var_ptr(mtk_select_rq_rt_mask);
	struct rt_energy_aware_output rt_ea_output;

	if (!get_eas_hook())
		return;

	if (is_sched_camera_select_rt()) {
		*target_cpu = camera_select_rq_rt(p, source_cpu);
		return;
	}

	rt_energy_aware_output_init(&rt_ea_output, p);
	rt_ea_output.rt_aggre_preempt_enable = rt_non_idle_preempt_enable_get() > 0;

	/* For anything but wake ups, just return the task_cpu */
	if (!(flags & (WF_TTWU | WF_FORK))) {
		if (!cpu_paused(source_cpu)) {
			select_reason = LB_RT_FAIL;
			*target_cpu = source_cpu;
			goto out;
		}
	}

	this_cpu = smp_processor_id();
	this_cpu_rq = cpu_rq(this_cpu);

	/*
	 * Respect the sync flag as long as the task can run on this CPU.
	 */
	if (should_honor_rt_sync(this_cpu_rq, p, sync) &&
	    cpumask_test_cpu(this_cpu, p->cpus_ptr)) {
		*target_cpu = this_cpu;
		select_reason = LB_RT_SYNC;
		goto out;
	}

	rq = cpu_rq(source_cpu);

	rcu_read_lock();
	/* unlocked access */
	curr = READ_ONCE(rq->curr);

	/* check source_cpu status */
	may_not_preempt = task_may_not_preempt(curr, source_cpu);

	irq_log_entry_store(cpupri_find_fitness);
	ret = cpupri_find_fitness(&task_rq(p)->rd->cpupri, p, p, lowest_mask, rt_task_fits_capacity);
	irq_log_exit_store(cpupri_find_fitness);

	cpumask_andnot(lowest_mask, lowest_mask, cpu_pause_mask);
	cpumask_and(lowest_mask, lowest_mask, cpu_active_mask);

	irq_log_entry_store(mtk_rt_energy_aware_wake_cpu);
	mtk_rt_energy_aware_wake_cpu(p, lowest_mask, ret, &target, true,
							&rt_ea_output, RT_TASK_PLACEMENT);
	irq_log_exit_store(mtk_rt_energy_aware_wake_cpu);

	if (target >= 0) {
		if (rt_ea_output.shortcut > 0 && rt_ea_output.select_reason == rt_ea_output.shortcut) {
			select_reason = rt_ea_output.select_reason;
			*target_cpu = target;

			goto unlock;
		}
	}

	if (target != -1 &&
		(may_not_preempt || p->prio < cpu_rq(target)->rt.highest_prio.curr)) {
		*target_cpu = target;

		if (rt_ea_output.select_reason == LB_RT_NON_IDLE) {
			select_reason = rt_ea_output.select_reason;

			goto unlock;
		}

		select_reason = LB_RT_IDLE | rt_ea_output.select_reason;
		if (!(rt_ea_output.idle_cpus & (1 << target)))
			select_reason = select_reason | LB_FAIL_IN_REGULAR;
	} else if (rt_ea_output.cfs_lowest_cpu != -1) {
		*target_cpu = rt_ea_output.cfs_lowest_cpu;
		select_reason = LB_RT_LOWEST_PRIO_NORMAL;
	} else if (rt_ea_output.rt_lowest_cpu != -1) {
		*target_cpu = rt_ea_output.rt_lowest_cpu;
		select_reason = LB_RT_LOWEST_PRIO_RT;
	} else {
		/* previous CPU as backup */
		*target_cpu = source_cpu;
		select_reason = LB_RT_SOURCE_CPU;
	}

unlock:
	rcu_read_unlock();

out:
	if (trace_sched_select_task_rq_rt_enabled())
		trace_sched_select_task_rq_rt(p, select_reason, *target_cpu, &rt_ea_output,
				lowest_mask, sd_flag, sync, task_util_est(p), uclamp_task_util(p));
}

void mtk_find_lowest_rq(void *data, struct task_struct *p, struct cpumask *lowest_mask,
			int ret, int *lowest_cpu)
{
	int cpu, source_cpu, best_cpu;
	int this_cpu = smp_processor_id();
	cpumask_t avail_lowest_mask;
	int target = -1, select_reason = -1;
	struct rt_energy_aware_output rt_ea_output;

	if (!get_eas_hook())
		return;

	rt_energy_aware_output_init(&rt_ea_output, p);
	rt_ea_output.rt_aggre_preempt_enable = rt_non_idle_preempt_enable_get() > 0;

	if (!ret) {
		select_reason = LB_RT_NO_LOWEST_RQ;
		goto out; /* No targets found */
	}

	cpumask_andnot(&avail_lowest_mask, lowest_mask, cpu_pause_mask);
	cpumask_and(&avail_lowest_mask, &avail_lowest_mask, cpu_active_mask);

	irq_log_entry_store(mtk_rt_energy_aware_wake_cpu);
	mtk_rt_energy_aware_wake_cpu(p, &avail_lowest_mask, ret, &target, false,
								&rt_ea_output, RT_FIND_LOWEST_RQ);
	irq_log_exit_store(mtk_rt_energy_aware_wake_cpu);

	if (target >= 0) {
		if (rt_ea_output.select_reason == rt_ea_output.shortcut) {
			select_reason = rt_ea_output.select_reason;
			*lowest_cpu = target;

			goto out;
		}
	}

	/* best energy cpu found */
	if (target != -1) {
		*lowest_cpu = target;

		if (rt_ea_output.select_reason == LB_RT_NON_IDLE) {
			select_reason = rt_ea_output.select_reason;

			goto out;
		}

		select_reason = LB_RT_IDLE | rt_ea_output.select_reason;
		if (!(rt_ea_output.idle_cpus & (1 << target)))
			select_reason = select_reason | LB_FAIL_IN_REGULAR;
		goto out;
	}

	if (rt_ea_output.cfs_lowest_cpu != -1) {
		*lowest_cpu = rt_ea_output.cfs_lowest_cpu;
		select_reason = LB_RT_LOWEST_PRIO_NORMAL;
		goto out;
	}

	if (rt_ea_output.rt_lowest_cpu != -1) {
		*lowest_cpu = rt_ea_output.rt_lowest_cpu;
		select_reason = LB_RT_LOWEST_PRIO_RT;
		goto out;
	}

	source_cpu = task_cpu(p);

	/* use prev cpu as target */
	if (cpumask_test_cpu(source_cpu, &avail_lowest_mask)) {
		*lowest_cpu = source_cpu;
		select_reason = LB_RT_SOURCE_CPU;
		goto out;
	}

	/* Skip this_cpu if it is not among lowest */
	if (!cpumask_test_cpu(this_cpu, &avail_lowest_mask))
		this_cpu = -1;

	/* Find best_cpu on same cluster with task_cpu(p) */
	for (int cluster_idx = 0; cluster_idx < num_sched_clusters; cluster_idx++) {
		struct cpumask *clustered_cpus = get_gear_cpumask(cluster_idx);

		if (!cpumask_test_cpu(source_cpu, clustered_cpus))
			continue;

		/*
		 * "this_cpu" is cheaper to preempt than a
		 * remote processor.
		 */
		if (this_cpu != -1 && cpumask_test_cpu(this_cpu, clustered_cpus)) {
			*lowest_cpu = this_cpu;
			select_reason = LB_RT_SAME_SYNC;
			goto out;
		}

		best_cpu = cpumask_any_and_distribute(&avail_lowest_mask, clustered_cpus);

		if (best_cpu < nr_cpu_ids) {
			*lowest_cpu = best_cpu;
			select_reason = LB_RT_SAME_FIRST;
			goto out;
		}
	}

	/*
	 * And finally, if there were no matches within the domains
	 * just give the caller *something* to work with from the compatible
	 * locations.
	 */
	if (this_cpu != -1) {
		*lowest_cpu = this_cpu;
		select_reason = LB_RT_FAIL_SYNC;
		goto out;
	}

	cpu = cpumask_any_and_distribute(&avail_lowest_mask, cpu_possible_mask);
	if (cpu < nr_cpu_ids) {
		*lowest_cpu = cpu;
		select_reason = LB_RT_FAIL_FIRST;
		goto out;
	}

	/* Let find_lowest_rq not to choose dst_cpu */
	*lowest_cpu = -1;
	select_reason = LB_RT_FAIL;
out:
	if (trace_sched_find_lowest_rq_enabled())
		trace_sched_find_lowest_rq(p, select_reason, *lowest_cpu,
				&avail_lowest_mask, lowest_mask, cpu_active_mask);
	/*
	 * move here so that we can see lowest_mask in trace event,
	 * work only if lowest_cpu == -1
	 */
	cpumask_clear(lowest_mask);
}

#ifdef CONFIG_RT_GROUP_SCHED
void throttled_rt_tasks_debug(void *unused, int cpu, u64 clock,
		ktime_t rt_period, u64 rt_runtime, s64 rt_period_timer_expires)
{
	printk_deferred("sched: RT throttling activated for cpu %d\n", cpu);
	printk_deferred("sched: cpu=%d, expires=%lld now=%llu rt_time=%llu runtime=%llu period=%llu\n",
			cpu, rt_period_timer_expires, ktime_get_raw_ns(),
			task_rq(current)->rt.rt_time, rt_runtime, rt_period);
#ifdef CONFIG_SCHED_INFO
	if (sched_info_on())
		printk_deferred("cpu=%d, current %s (%d) is running for %llu nsec\n",
				cpu, current->comm, current->pid,
				clock - current->sched_info.last_arrival);
#endif
}
#endif

void mtk_pelt_rt_tp(void *data, struct rq *rq)
{
	if (!get_eas_hook())
		return;

	if (is_sched_camera_select_rt())
		return;

	if (rt_aggressive_update_cpufreq_enable_get() > 0)
		cpufreq_update_util(rq, 0);
}
