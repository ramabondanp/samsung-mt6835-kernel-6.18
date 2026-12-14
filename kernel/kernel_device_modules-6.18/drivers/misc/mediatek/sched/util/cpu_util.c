// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2023 MediaTek Inc.
 */

#include <sched/sched.h>

#include "common.h"
#include "sched_knob_ctrl.h"
#include "cpu_util.h"
#include "sugov/cpufreq.h"
#include "sugov/sugov_trace.h"

#define lsub_positive(_ptr, _val) do {				\
	typeof(_ptr) ptr = (_ptr);				\
	*ptr -= min_t(typeof(*ptr), *ptr, _val);		\
} while (0)

/* hooked from cpu_util_cfs_boost() */
void hook_cpu_util_cfs_boost(void *data, int cpu, unsigned long *util)
{
	*util = mtk_cpu_util_cfs_boost(cpu);
}
EXPORT_SYMBOL_GPL(hook_cpu_util_cfs_boost);

/* cloned from kmainline cpu_util_cfs() */
unsigned long mtk_cpu_util_cfs(int cpu)
{
	return mtk_cpu_util_next(cpu, NULL, -1, 0);
}
EXPORT_SYMBOL_GPL(mtk_cpu_util_cfs);

/* cloned from kmainline cpu_util_cfs_boost() */
unsigned long mtk_cpu_util_cfs_boost(int cpu)
{
	return mtk_cpu_util_next(cpu, NULL, -1, 1);
}
EXPORT_SYMBOL_GPL(mtk_cpu_util_cfs_boost);

/* modified from kmainline cpu_util() */
unsigned long mtk_cpu_util_next(int cpu, struct task_struct *p, int dst_cpu, int boost)
{
	struct cfs_rq *cfs_rq = &cpu_rq(cpu)->cfs;
	unsigned long util = READ_ONCE(cfs_rq->avg.util_avg);
	unsigned long runnable;

	if (runnable_boost_enable_get() && boost) {
		runnable = READ_ONCE(cfs_rq->avg.runnable_avg);
		util = max(util, runnable);
	}

	if (p && task_cpu(p) == cpu && dst_cpu != cpu)
		lsub_positive(&util, task_util(p));
	else if (p && task_cpu(p) != cpu && dst_cpu == cpu)
		util += task_util(p);

	if (sched_feat(UTIL_EST) && is_util_est_enable()) {
		unsigned long util_est;

		util_est = READ_ONCE(cfs_rq->avg.util_est);

		if (dst_cpu == cpu)
			util_est += _task_util_est(p);
		else if (p && unlikely(task_on_rq_queued(p) || current == p))
			lsub_positive(&util_est, _task_util_est(p));

		util = max(util, util_est);
	}

	if (trace_sched_runnable_boost_enabled())
		trace_sched_runnable_boost(cpu, runnable_boost_enable_get(), boost,
			cfs_rq->avg.util_avg, cfs_rq->avg.util_est, runnable, util);

	return min(util, arch_scale_cpu_capacity(cpu) + 1);
}
EXPORT_SYMBOL_GPL(mtk_cpu_util_next);

/* modified from kmainline cpu_bw_dl() */
unsigned long mtk_cpu_bw_dl(struct rq *rq)
{
	u64 running_bw = rq->dl.running_bw;

	if (cpu_util_ignore_dl_server_bw_enable_get() > 0) {
		if (rq->dl.running_bw >= rq->fair_server.dl_bw)
			running_bw = rq->dl.running_bw - rq->fair_server.dl_bw;
	}

	return (running_bw * SCHED_CAPACITY_SCALE) >> BW_SHIFT;
}

/* modified from kmainline effective_cpu_util() */
unsigned long mtk_effective_cpu_util(unsigned int cpu, unsigned long util_cfs,
				struct task_struct *p, unsigned long *min, unsigned long *max)
{
	unsigned long util, irq, scale;
	unsigned long util_ori;
	struct rq *rq = cpu_rq(cpu);

	scale = arch_scale_cpu_capacity(cpu);

	irq = cpu_util_irq(rq);
	if (unlikely(irq >= scale)) {
		if (min)
			*min = scale;
		if (max)
			*max = scale;
		return scale;
	}

	if (min) {
		*min = max(irq + mtk_cpu_bw_dl(rq), uclamp_rq_get(rq, UCLAMP_MIN));

		if (!uclamp_is_used() && rt_rq_is_runnable(&rq->rt))
			*min = max(*min, scale);
	}

	util = util_cfs + cpu_util_rt(rq);
	util_ori = util;

	if (min && max) {
		bool sbb_trigger = false;
		struct sbb_cpu_data *sbb_data = per_cpu(sbb, cpu);

		if (sbb_data->active && p == (struct task_struct *)UINTPTR_MAX) {
			sbb_trigger = is_sbb_trigger(rq);

			if (sbb_trigger)
				util = util * sbb_data->boost_factor;
		}

		if (p == (struct task_struct *)UINTPTR_MAX) {
			unsigned long umin, umax;
			struct sugov_rq_data *sugov_data_ptr;

			umin = READ_ONCE(rq->uclamp[UCLAMP_MIN].value);
			umax = READ_ONCE(rq->uclamp[UCLAMP_MAX].value);
			sugov_data_ptr = &per_cpu(rq_data, cpu)->sugov_data;
			WRITE_ONCE(sugov_data_ptr->uclamp[UCLAMP_MIN], umin);
			WRITE_ONCE(sugov_data_ptr->uclamp[UCLAMP_MAX], umax);
			p = NULL;

			if (cu_ctrl && curr_clamp(rq, &util) == 0)
				goto skip_rq_uclamp;
			else if (gu_ctrl) {
				unsigned long umax_with_gear;

				umax_with_gear = min_t(unsigned long,
					umax, get_cpu_gear_uclamp_max(cpu));
				*max = umax_with_gear;

				if (trace_sugov_ext_gear_uclamp_enabled())
					trace_sugov_ext_gear_uclamp(cpu, util_ori,
						umin, umax, util, get_cpu_gear_uclamp_max(cpu));
				goto skip_rq_uclamp;
			}
		}
skip_rq_uclamp:
		if (sbb_trigger && trace_sugov_ext_sbb_enabled()) {
			int pid = -1;
			struct task_struct *curr;

			rcu_read_lock();
			curr = rcu_dereference(rq->curr);
			if (curr)
				pid = curr->pid;
			rcu_read_unlock();

			trace_sugov_ext_sbb(cpu, pid,
				sbb_data->boost_factor, util_ori, util,
				sbb_data->cpu_utilize,
				get_sbb_active_ratio_gear(topology_cluster_id(cpu)));
		}
	}


	util += cpu_util_dl(rq);

	if (max)
		*max = min(scale, uclamp_rq_get(rq, UCLAMP_MAX));

	if (util >= scale)
		return scale;

	if (trace_sched_dbg_effective_cpu_util_enabled())
		trace_sched_dbg_effective_cpu_util(cpu, util_cfs, cpu_util_rt(rq), cpu_util_dl(rq),
			irq, util, scale_irq_capacity(util, irq, scale), mtk_cpu_bw_dl(rq));

	util = scale_irq_capacity(util, irq, scale);
	util += irq;

	return min(scale, util);
}

int mtk_effective_cpu_util_total(int cpu, struct task_struct *p, int dst_cpu, int runnable_boost,
		unsigned long *min, unsigned long *max,
		unsigned long *tsk_min_clp, unsigned long *tsk_max_clp,
		struct cpumask *sg_cpumask, unsigned long cpu_util_iowait,
		int curr_task_uclamp, int flt_coef_margin_ctrl)
{
	int cpu_util_cfs = 0, cpu_util_eff, cpu_util_mgn, cpu_util_clp, cpu_util_tal;
	struct task_struct *tsk = NULL;
	int source = -1;

	if (trace_sched_cpu_util_enabled()) {
		if (sg_cpumask) /* sugov */
			source = 0;
		else if (p && !rt_task(p)) { /* fair */
			if (min && max)
				source = 11; /* max_util */
			else
				source = 10; /* sum_util */
		} else { /* rt */
			if (min && max)
				source = 21; /* max_util */
			else
				source = 20; /* sum_util */
		}
	}

	if (sg_cpumask) { /* sugov */
		/* TBD:need scx export symbol
		cpu_util_cfs = scx_cpuperf_target(cpu);

		if (!scx_switched_all())
		*/
			cpu_util_cfs += mtk_cpu_util_next(cpu, NULL, -1, 1);
	} else if (p && !rt_task(p)) /* normal */
		cpu_util_cfs = mtk_cpu_util_next(cpu, p, dst_cpu, runnable_boost);
	else /* rt */
		cpu_util_cfs = mtk_cpu_util_next(cpu, NULL, -1, runnable_boost);

#if IS_ENABLED(CONFIG_MTK_CPUFREQ_SUGOV_EXT)
	if (sg_cpumask)
		cpu_util_eff = mtk_effective_cpu_util(cpu, cpu_util_cfs, (struct task_struct *)UINTPTR_MAX, min, max);
	else
		cpu_util_eff = mtk_effective_cpu_util(cpu, cpu_util_cfs, p, min, max);
#else
	cpu_util_eff = effective_cpu_util(cpu, cpu_util_cfs, min, max);
#endif

	if (sg_cpumask) /* sugov */
		cpu_util_eff = max(cpu_util_eff, (int)cpu_util_iowait);

	if (p) {
		if (!rt_task(p)) /* normal */
			tsk = (cpu == dst_cpu) ? p : NULL;
		else /* rt */
			tsk = p;
	}

	if (tsk && uclamp_is_used()) { /* normal rt */
		*min = max_t(int, *min, *tsk_min_clp);

		if (uclamp_rq_is_idle(cpu_rq(cpu)))
			*max = *tsk_max_clp;
		else
			*max = max_t(int, *max, *tsk_max_clp);
	}

	/* modified from kmainline sugov_effective_cpu_perf() */
	if (min && max) { /* sugov, normal max_util, rt max_util */
		if (*min < *max)
			cpu_util_mgn = mtk_effective_cpu_util_with_margin(
				cpu_util_eff, cpu, sg_cpumask, flt_coef_margin_ctrl, source);
		else
			cpu_util_mgn = cpu_util_eff;

		cpu_util_clp = mtk_effective_cpu_util_with_uclamp(
				cpu_util_mgn, cpu, min, max, curr_task_uclamp);
		cpu_util_tal = cpu_util_clp;
	} else { /* normal sum_util, rt sum_util */
		cpu_util_mgn = cpu_util_eff;
		cpu_util_clp = cpu_util_eff;
		cpu_util_tal = cpu_util_eff;
	}

	if (trace_sched_cpu_util_enabled())
		trace_sched_cpu_util(cpu, cpu_util_tal, cpu_util_clp, cpu_util_mgn, cpu_util_eff, cpu_util_cfs,
				min, max, dst_cpu, p, source, cpu_util_iowait);

	return cpu_util_tal;
}
EXPORT_SYMBOL_GPL(mtk_effective_cpu_util_total);

unsigned long mtk_uclamp_rq_util_with(struct rq *rq, unsigned long util,
		struct task_struct *p, unsigned long min_cap, unsigned long max_cap,
		unsigned long *__min_util, unsigned long *__max_util)
{
	unsigned long min_util;
	unsigned long max_util;
	unsigned long max_util_curr = ULONG_MAX;
	struct task_struct *curr_task;

	if (!uclamp_is_used())
		return util;

	if (get_curr_task_uclamp_ctrl()) {
		rcu_read_lock();
		curr_task = rcu_dereference(rq->curr);
		if (curr_task) {
			if (!curr_task->exit_state)
				max_util_curr = curr_task->uclamp_req[UCLAMP_MAX].value;
		}
		rcu_read_unlock();
	}

	if (max_util_curr == ULONG_MAX || get_curr_task_uclamp_ctrl() == 0)
		max_util = READ_ONCE(rq->uclamp[UCLAMP_MAX].value);
	else
		max_util = max_util_curr;
	min_util = READ_ONCE(rq->uclamp[UCLAMP_MIN].value);

	if (p) {
		if (!uclamp_rq_is_idle(rq)) {
			min_util = max(min_util, min_cap);
			max_util = max(max_util, max_cap);
		} else {
			min_util = min_cap;
			max_util = max_cap;
		}
	}

	if (__min_util)
		*__min_util = min_util;

	if (__max_util)
		*__max_util = max_util;

	/*
	 * Since CPU's {min,max}_util clamps are MAX aggregated considering
	 * RUNNABLE tasks with _different_ clamps, we can end up with an
	 * inversion. Fix it now when the clamps are applied.
	 */
	if (unlikely(min_util >= max_util))
		return min_util;

	return clamp(util, min_util, max_util);
}
EXPORT_SYMBOL_GPL(mtk_uclamp_rq_util_with);

int mtk_effective_cpu_util_total_est(struct rq *rq,
		struct task_struct *p, unsigned long *tsk_min_clp, unsigned long *tsk_max_clp)
{
	int cpu_util_est = per_cpu(sugov_cpu, rq->cpu).util;

	if (p && tsk_min_clp && tsk_max_clp)
		cpu_util_est = mtk_uclamp_rq_util_with(rq, cpu_util_est,
					p, *tsk_min_clp, *tsk_max_clp, NULL, NULL);

	return cpu_util_est;
}
EXPORT_SYMBOL_GPL(mtk_effective_cpu_util_total_est);
