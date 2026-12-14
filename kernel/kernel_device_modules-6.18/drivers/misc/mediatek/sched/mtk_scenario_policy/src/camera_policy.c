// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <linux/sched.h>
#include <linux/sched/clock.h>
#include <sched/sched.h>

#include "camera_policy.h"
#include "balance.h"
#include "vip.h"

#include "sched_trace.h"
#define CREATE_TRACE_POINTS
#include "camera_trace.h"
#undef CREATE_TRACE_POINTS
#include "sched_lock_ctrl.h"

DEFINE_KNOB(sched_camera_new_idle, 0);
DEFINE_KNOB(sched_camera_select_fair, 0);
DEFINE_KNOB(sched_camera_preempt, 0);
DEFINE_KNOB(sched_camera_select_rt, 0);

#define SANITY_CPU(cpu)  (cpu < MAX_NR_CPUS)

/* Clone from kernel mainline - has_pushable_tasks */
static inline int camera_has_pushable_tasks(struct rq *rq)
{
	return !plist_head_empty(&rq->rt.pushable_tasks);
}

/* Clone from kernel mainline - task_is_pushable */
static bool camera_task_is_pushable(struct rq *rq, struct task_struct *p, int cpu)
{
	if (!task_on_cpu(rq, p) &&
	    cpumask_test_cpu(cpu, p->cpus_ptr))
		return true;

	return false;
}

/* Clone from kernel mainline - pick_highest_pushable_task */
static struct task_struct *camera_pick_highest_pushable_task(struct rq *rq, int cpu)
{
	struct plist_head *head = &rq->rt.pushable_tasks;
	struct task_struct *p;

	if (!camera_has_pushable_tasks(rq))
		return NULL;

	plist_for_each_entry(p, head, pushable_tasks) {
		if (camera_task_is_pushable(rq, p, cpu))
			return p;
	}

	return NULL;
}

static struct task_struct *camera_detach_one_task(int dst_cpu, struct rq *src_rq, u64 *t0)
{
	struct task_struct *p = NULL, *entry = NULL;

	guard(rq_lock_irqsave)(src_rq);
	if (src_rq->nr_running <= 1)
		goto out;

	p = camera_pick_highest_pushable_task(src_rq, dst_cpu);
	if (p)
		goto picked;

	list_for_each_entry_reverse(entry, &src_rq->cfs_tasks, se.group_node) {
		if (__mtk_can_migrate_task(entry, dst_cpu, 0)) {
			p = entry;
			goto picked;
		}
	}
	goto out;

picked:
	update_rq_clock(src_rq);
	*t0 = cpu_clock(cpu_of(src_rq));
	detach_task(p, src_rq, dst_cpu);

out:
	return p;
}

static struct task_struct *camera_pull_one_task(int dst_cpu, int first_cpu)
{
	int src_cpu;
	struct rq *src_rq;
	struct rq *dst_rq = cpu_rq(dst_cpu);
	struct task_struct *p = NULL;

	for_each_cpu_wrap(src_cpu, cpu_active_mask, first_cpu) {
		u64 t0, delta, max;

		if (src_cpu == dst_cpu)
			continue;

		src_rq = cpu_rq(src_cpu);
		p = camera_detach_one_task(dst_cpu, src_rq, &t0);
		if (!p)
			continue;
		attach_one_task(dst_rq, p);
		delta = cpu_clock(src_cpu) - t0;
		max = 2 * src_rq->max_idle_balance_cost;
		per_cpu(vrq, src_cpu).migration_cost = (delta > max) ? max: delta;

		if (trace_sched_force_migrate_enabled())
			trace_sched_force_migrate(p, dst_cpu, MIGR_CAMERA_IDLE_BALANCE);
		break;
	}
	return p;
}

static int camera_pick_cpu(int dst_cpu, int *idle_cpu)
{
	int src_cpu, target;
	unsigned long max_util = 0, max_idle = 0;

	for_each_cpu(src_cpu, cpu_active_mask) {
		struct rq *src_rq = cpu_rq(src_cpu);
		unsigned long util = (src_rq->nr_running > 1) ? src_rq->cfs.avg.runnable_avg - fair_task(src_rq->curr) * src_rq->curr->se.avg.util_avg : 0;
		unsigned long idle = src_rq->avg_idle;

		if (idle >= max_idle) {
			*idle_cpu = src_cpu;
			max_idle = idle;
		}

		if (src_cpu != dst_cpu && util > max_util) {
			target = src_cpu;
			max_util = util;
		}

		if (trace_sched_camera_pick_cpu_detail_enabled())
			trace_sched_camera_pick_cpu_detail(dst_cpu, src_cpu, idle, util);
	}

	if (trace_sched_camera_pick_cpu_enabled())
		trace_sched_camera_pick_cpu(dst_cpu, target, *idle_cpu, max_util, max_idle);

	return target;
}

int camera_select_rq_fair(struct task_struct *p, unsigned int prev_cpu)
{
	int cpu, cluster;
	int dst_cpu = -1;
	int order_index;
	struct cpumask *cluster_mask;
	unsigned int max_sum = 0;


	if (!SANITY_CPU(prev_cpu))
		return dst_cpu;

	order_index = topology_cluster_id(prev_cpu);

	for (cluster = 0; cluster < num_sched_clusters; cluster++) {
		cluster_mask = &cpu_array[order_index][cluster][0];
		for_each_cpu_and(cpu, cluster_mask, cpu_active_mask) {
			unsigned long W1, W2, W3, W4, sum;
			struct rq *rq = cpu_rq(cpu);
			u64 migration_cost = per_cpu(vrq, cpu).migration_cost;
			u64 max = 2 * rq->max_idle_balance_cost;
			unsigned long runnable_avg = rq->cfs.avg.runnable_avg;
			unsigned long util_avg = rq->cfs.avg.util_avg;

			if (!cpumask_test_cpu(cpu, p->cpus_ptr))
				continue;

			if (cpu_paused(cpu))
				continue;

			W1 = (rq->avg_idle << 10) / max;
			W2 = 1024 + ((cpu == prev_cpu) << 7);
			W3 = (runnable_avg > util_avg) ? (runnable_avg - util_avg) : 0;
			W3 = 1024 - (W3 << 10) / runnable_avg;
			W4 = 1024 - (migration_cost << 10) / max;
			sum = W1 + W3 + W4;
			sum = (sum * W2) >> 10;
			if (sum > max_sum) {
				max_sum = sum;
				dst_cpu = cpu;
			}

			if (trace_sched_camera_select_detail_enabled())
				trace_sched_camera_select_detail(p->pid, prev_cpu, cpu, sum, W1, W2, W3, W4);
		}
	}

	if (trace_sched_camera_select_enabled())
		trace_sched_camera_select(p->pid, prev_cpu, dst_cpu);

	return dst_cpu;
}

int camera_select_rq_rt(struct task_struct *p, unsigned int src_cpu)
{
	int cpu, cluster;
	int dst_cpu = -1;
	int order_index;
	struct cpumask *cluster_mask;
	int max_prio = 0;

	if (!SANITY_CPU(src_cpu))
		return dst_cpu;

	order_index = topology_cluster_id(src_cpu);

	if (mtk_available_idle_cpu(src_cpu)) {
		dst_cpu = src_cpu;
		if (trace_sched_camera_select_rt_detail_enabled())
			trace_sched_camera_select_rt_detail(p->pid, src_cpu, src_cpu, 1, 0);
		goto done;
	}

	for (cluster = 0; cluster < num_sched_clusters; cluster++) {
		cluster_mask = &cpu_array[order_index][cluster][0];
		for_each_cpu_and(cpu, cluster_mask, cpu_active_mask) {
			if (!cpumask_test_cpu(cpu, p->cpus_ptr))
				continue;
			if (cpu_paused(cpu))
				continue;
			if (cpu == src_cpu)
				continue;
			if (mtk_available_idle_cpu(cpu)) {
				dst_cpu = cpu;

				if (trace_sched_camera_select_rt_detail_enabled())
					trace_sched_camera_select_rt_detail(p->pid, src_cpu, cpu, 1, 0);
				goto done;
			} else {
				int prio =  cpu_rq(cpu)->rt.highest_prio.curr;

				if (prio > max_prio) {
					max_prio = prio;
					dst_cpu = cpu;
				}

				if (trace_sched_camera_select_rt_detail_enabled())
					trace_sched_camera_select_rt_detail(p->pid, src_cpu, cpu, 0, prio);
			}
		}
	}

done:
	if (trace_sched_camera_select_rt_enabled())
		trace_sched_camera_select_rt(p->pid, src_cpu, dst_cpu);

	return dst_cpu;
}

void camera_new_idle(struct rq *this_rq, struct rq_flags *rf, int *pulled_task, int *done)
{
	int this_cpu = cpu_of(this_rq);
	struct task_struct *p = NULL;
	int first_cpu, idle_cpu = -1;

	rq_unpin_lock(this_rq, rf);
	eas_raw_spin_rq_unlock(this_rq);

	if (try_to_pull_VVIP(this_cpu))
		goto out;

	/* try to find the first cpu need to balance */
	first_cpu = camera_pick_cpu(this_cpu, &idle_cpu);

	/* do not balance the max idle cpu */
	if (this_cpu == idle_cpu)
		goto out;

	/* try to pull a task */
	p = camera_pull_one_task(this_cpu, first_cpu);
out:
	eas_raw_spin_rq_lock(this_rq);

	/* Case 1: a cfs task was pulled, try picking a CFS task again */
	if ((p && !rt_task(p)) || this_rq->cfs.h_nr_queued)
		*pulled_task = 1;

	/* Case 2: Try picking a task again, scanning from higher to lower scheduling classes */
	if ((p && rt_task(p)) || this_rq->nr_running != this_rq->cfs.h_nr_queued)
		*pulled_task = -1;

	/* If case 1/2 occurred, this rq is not ready to go idle; clear the idle_stamp just set by newidle_balance */
	if (*pulled_task)
		this_rq->idle_stamp = 0;

	*done = 1;
	rq_repin_lock(this_rq, rf);
}

static inline void mtk_set_protect_slice(struct cfs_rq *cfs_rq, struct sched_entity *se)
{
	/*
	 *	vlag of entity should not modify before enqueue,
	 *	it could confuse the avg_vruntime of cfs_rq to make all entities not eligible.
	 */
	if(unlikely(!se->on_rq))
		return;
	se->vprot = se->vruntime + 1;
}

void mtk_update_deadline_hook(void *unused, struct cfs_rq *cfs_rq, struct sched_entity *se, bool *skip_preempt)
{
	if(is_sched_camera_preempt()) {
		mtk_set_protect_slice(cfs_rq, se);
		*skip_preempt = true;
	}
}

void set_camera_policy(unsigned int val)
{
	if (val < 1 << BIT(CAMERA_POLICY_NUM)) {
		set_sched_camera_new_idle(val & BIT(CAMERA_NEW_IDLE));
		set_sched_camera_select_fair(val & BIT(CAMERA_SELECT_FAIR));
		set_sched_camera_preempt(val & BIT(CAMERA_SELECT_RT));
		set_sched_camera_select_rt(val & BIT(CAMERA_PREEMPT));
	}
}
