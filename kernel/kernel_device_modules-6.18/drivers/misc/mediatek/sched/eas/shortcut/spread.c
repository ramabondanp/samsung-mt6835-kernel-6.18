// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include <linux/sched.h>
#include <linux/sched/cputime.h>
#include <sched/sched.h>
#include <linux/cpuidle.h>

#include "eas/eas_plus.h"
#include "sugov/cpufreq.h"
#include "util/cpu_util.h"
#include "spread.h"

#include "sched_trace.h"

/*
 * Remove and clamp on negative, from a local variable.
 *
 * A variant of sub_positive(), which does not use explicit load-store
 * and is thus optimized for local variable updates.
 */
#define lsub_positive(_ptr, _val) do {				\
	typeof(_ptr) ptr = (_ptr);				\
	*ptr -= min_t(typeof(*ptr), *ptr, _val);		\
} while (0)

static unsigned long util_Th;

void get_most_powerful_pd_and_util_Th(void)
{
	unsigned int nr_gear = get_nr_gears();

	/* no mutliple pd */
	if (nr_gear <= 1) {
		util_Th = 0;
		cpumask_clear(&bcpus);
		return;
	}

	/* pd_capacity_tbl is sorted by ascending order,
	 * so nr_gear-1 is most powerful gear and
	 * nr_gear is the second powerful gear.
	 */
	cpumask_copy(&bcpus, get_gear_cpumask(nr_gear-1));
	/* threshold is set to large capacity in mcpus */
	util_Th = (pd_get_opp_capacity(
		cpumask_first(get_gear_cpumask(nr_gear-2)), 0) >> 2);

}

static bool is_target_max_spare_cpu(long spare_cap, long target_max_spare_cap,
		int best_cpu, int new_cpu, const char *type,
		unsigned long cpu_cap, unsigned long cpu_util)
{
	bool replace = true;

	if (spare_cap <= target_max_spare_cap)
		replace = false;

	if (trace_sched_target_max_spare_cpu_enabled())
		trace_sched_target_max_spare_cpu(type, best_cpu, new_cpu, replace,
			spare_cap, target_max_spare_cap, cpu_cap, cpu_util);

	return replace;
}

static bool task_can_skip_this_cpu(struct task_struct *p, unsigned long p_uclamp_min,
		bool latency_sensitive, int cpu, struct cpumask *bcpus, struct energy_env *eenv)
{
	bool cpu_in_bcpus;
	unsigned long task_util;
	struct task_gear_hints *ghts =
			&((struct mtk_task *)android_task_vendor_data(p))->gear_hints;

	if (latency_sensitive)
		return 0;

	if (get_gear_hints() &&
		ghts->gear_start >= 0 &&
		ghts->gear_start <= num_sched_clusters-1)
		return 0;

	if (p_uclamp_min > 0)
		return 0;

	if (cpumask_empty(bcpus))
		return 0;

	if (cpumask_weight(p->cpus_ptr) < 8)
		return 0;

	cpu_in_bcpus = cpumask_test_cpu(cpu, bcpus);
	/* comment out for the possibility of future necessity
	 *if (eenv->dpt_v2_support) {
	 *	task_global_to_local_dpt_v2(cpu, p,
	 *			&local_util_cpu_avg, &local_util_coef1_avg, &local_util_coef2_avg,
	 *			&local_util_cpu_est, &local_util_coef1_est, &local_util_coef2_est);
	 *	task_util = max(local_util_cpu_avg + local_util_coef1_avg + local_util_coef2_avg,
	 *			local_util_cpu_est + local_util_coef1_est + local_util_coef2_est);
	 *}
	 *else
	 */
	task_util = task_util_est(p);
	if (!cpu_in_bcpus || !fits_capacity(task_util, util_Th, get_adaptive_margin(cpu)))
		return 0;

	return 1;
}

static long dpt_v2_spare_cap(int cpu, struct task_struct *p, int dst_cpu,
		unsigned long *cpu_util_local,
		unsigned long *coef1_util_local, unsigned long *coef2_util_local,
		unsigned long *cpu_cap, unsigned long *cpu_util, unsigned long *total_util_global,
		struct energy_env *eenv)
{
	unsigned long total_util_local, cpu_util_ratio_shifted;
	long spare_cap;
	int shift_bit = 10;

	mtk_cpu_util_next_dpt_v2(cpu, p, dst_cpu, 0,
					cpu_util_local, coef1_util_local, coef2_util_local);

	total_util_local = (*cpu_util_local + *coef1_util_local + *coef2_util_local);
	*total_util_global = mtk_cpu_util_next(cpu, p, dst_cpu, 0);
	/* For numbers of division reduction. */
	cpu_util_ratio_shifted = ((*cpu_util_local) << shift_bit) / total_util_local;

	*cpu_cap = (((DPT_V2_MAX_RUNNING_TIME_LOCAL *
			eenv->dpt_v2_cap_params[cpu][0].IPC_scaling_factor) >>
			__get_scaling_factor_shift_bit()) * cpu_util_ratio_shifted) >> shift_bit;
	/* aware freq ceiling */
	*cpu_cap = (*cpu_cap) * get_freq_ceiling_ratio(cpu) >> FREQ_CEILING_RATIO_BIT;
	*cpu_util = *total_util_global * cpu_util_ratio_shifted >> shift_bit;
	spare_cap = *cpu_cap;
	lsub_positive(&spare_cap, *cpu_util);

	return spare_cap;
}


int spread_to_cpu(struct task_struct *p, struct cpumask *this_usable_cpus,
		unsigned int *ordered_cpus, unsigned int ordered_cpus_num,
		struct cpumask *effective_softmask, struct cpumask *allowed_cpu_mask,
		struct energy_env *eenv, struct find_best_candidates_parameters *fbc_params,
		int *sys_max_spare_cap_cpu, int *idle_max_spare_cap_cpu,
		long *sys_max_spare_cap, long *idle_max_spare_cap)
{
	int dpt_v2_support = eenv->dpt_v2_support;
	unsigned long min_cap = eenv->min_cap;
	unsigned long max_cap = eenv->max_cap;
	bool is_vip = fbc_params->is_vip;
	bool in_irq = fbc_params->in_irq;
	bool latency_sensitive = fbc_params->latency_sensitive;
	long spare_cap, spare_cap_without_p, pd_max_spare_cap = LONG_MIN;
	unsigned long cpu_cap, cpu_util, cpu_cap_without_p, cpu_util_without_p;
	unsigned long cpu_util_without_uclamp, rq_uclamp_max, rq_uclamp_min;
	int pd_max_spare_cap_cpu = -1;
	int pd_max_spare_cap_cpu_ls_idle = -1;
	long pd_max_spare_cap_ls_idle = LONG_MIN;
	unsigned int pd_min_exit_lat = UINT_MAX;
	unsigned long total_util_global, total_util_global_without_p;
	unsigned long dpt_v2_cpu_util_local, dpt_v2_cpu_util_local_without_p;
	unsigned long dpt_v2_coef1_util_local, dpt_v2_coef1_util_local_without_p;
	unsigned long dpt_v2_coef2_util_local, dpt_v2_coef2_util_local_without_p;
	unsigned long target_cap = 0;
	int fit;
	int i;

	for (i = 0; i < ordered_cpus_num; i++) {
		int cpu = ordered_cpus[i];
		struct rq *rq = cpu_rq(cpu);
#if IS_ENABLED(CONFIG_MTK_PRIO_TASK_CONTROL)
			if (!cpumask_test_cpu(cpu, effective_softmask))
				continue;
#endif
		track_sched_cpu_util(p, cpu, min_cap, max_cap);

		if (!cpumask_test_cpu(cpu, this_usable_cpus))
			continue;

		if (!is_vip) {
			if (cpu_high_irqload(cpu))
				continue;

			cpumask_set_cpu(cpu, allowed_cpu_mask);

			if (in_irq && task_can_skip_this_cpu(p, min_cap, latency_sensitive, cpu,
								&bcpus, eenv))
				continue;

			if (rq->rt.rt_nr_running >= 1 && !rt_rq_throttled(&(rq->rt)))
				continue;
		}

		if (dpt_v2_support) {
			/* cpu_util 更精確來說是需要的capacity. */
			spare_cap = dpt_v2_spare_cap(cpu, p, cpu, &dpt_v2_cpu_util_local,
					&dpt_v2_coef1_util_local, &dpt_v2_coef2_util_local,
					&cpu_cap, &cpu_util, &total_util_global, eenv);

			spare_cap_without_p = dpt_v2_spare_cap(cpu, p, -1,
				&dpt_v2_cpu_util_local_without_p,
				&dpt_v2_coef1_util_local_without_p,
				&dpt_v2_coef2_util_local_without_p,
				&cpu_cap_without_p, &cpu_util_without_p,
				&total_util_global_without_p, eenv);

			if (trace_sched_dpt_v2_spare_capacity_enabled()) {
				int values_for_debug[4] = {
					eenv->dpt_v2_cap_params[cpu][0].IPC_scaling_factor,
					total_util_global, total_util_global_without_p,
					get_freq_ceiling_ratio(cpu)
				};
				unsigned long total_util_local =
					dpt_v2_cpu_util_local +
					dpt_v2_coef1_util_local +
					dpt_v2_coef2_util_local;
				unsigned long total_util_local_withuot_p =
					dpt_v2_cpu_util_local_without_p +
					dpt_v2_coef1_util_local_without_p +
					dpt_v2_coef2_util_local_without_p;

				trace_sched_dpt_v2_spare_capacity(cpu, spare_cap, cpu_cap, cpu_util,
					dpt_v2_cpu_util_local, total_util_local,
					spare_cap_without_p, cpu_cap_without_p, cpu_util_without_p,
					dpt_v2_cpu_util_local_without_p,
					total_util_local_withuot_p, values_for_debug);
			}
		} else {
			cpu_util = mtk_cpu_util_next(cpu, p, cpu, 0);
			cpu_util_without_uclamp = cpu_util;
			cpu_util_without_p = mtk_cpu_util_next(cpu, p, -1, 0);
			cpu_cap = capacity_of(cpu);
			spare_cap = cpu_cap;
			spare_cap_without_p = cpu_cap;
			lsub_positive(&spare_cap, cpu_util);
			lsub_positive(&spare_cap_without_p, cpu_util_without_p);
		}

		/* not_in_softmask */
		if (latency_sensitive && !cpumask_test_cpu(cpu, effective_softmask))
			continue;

		/* spare cap may exceed 1024 when dptv2 turn on, yet reasonable. */
		if (cpu == fbc_params->prev_cpu)
			spare_cap += spare_cap >> 6;

		if (is_target_max_spare_cpu(
				spare_cap_without_p, *sys_max_spare_cap, *sys_max_spare_cap_cpu,
				cpu, "sys_max_spare", cpu_cap, cpu_util_without_p)) {
			*sys_max_spare_cap = spare_cap_without_p;
			*sys_max_spare_cap_cpu = cpu;
		}

		/*
		 * if there is no best idle cpu, then select max spare cap
		 * and idle cpu for latency_sensitive task to avoid runnable.
		 * Because this is just a backup option, we do not take care
		 * of exit latency.
		 */
		if (latency_sensitive && mtk_available_idle_cpu(cpu)) {
			if (is_target_max_spare_cpu(spare_cap_without_p, *idle_max_spare_cap,
				*idle_max_spare_cap_cpu, cpu, "idle_max_spare", cpu_cap, cpu_util)) {
				*idle_max_spare_cap = spare_cap_without_p;
				*idle_max_spare_cap_cpu = cpu;
			}
		}

		/*
		 * Skip CPUs that cannot satisfy the capacity request.
		 * IOW, placing the task there would make the CPU
		 * overutilized. Take uclamp into account to see how
		 * much capacity we can get out of the CPU; this is
		 * aligned with effective_cpu_util().
		 */

		cpu_util = mtk_uclamp_rq_util_with(rq, cpu_util, p,
				min_cap, max_cap, &rq_uclamp_min, &rq_uclamp_max);

		if (dpt_v2_support) {
			unsigned long cpu_util_uclamped; /* not use for now */

			fit = util_fits_capacity_dpt_v2(dpt_v2_cpu_util_local,
				dpt_v2_coef1_util_local, dpt_v2_coef2_util_local,
				rq_uclamp_min, rq_uclamp_max,
				dpt_v2_local_capacity_all_util_of(cpu), cpu, &cpu_util_uclamped);
		} else {
			/* record pre-clamping cpu_util */

			if (trace_sched_util_fits_cpu_enabled())
				trace_sched_util_fits_cpu(cpu, cpu_util,
					cpu_cap, min_cap, max_cap, rq);

			fit = util_fits_capacity(cpu_util_without_uclamp,
					rq_uclamp_min, rq_uclamp_max, cpu_cap, cpu);
		}

		if (fit <= 0)
			continue;

		/*
		 * Find the CPU with the maximum spare capacity in
		 * the performance domain
		 */

		if (!latency_sensitive && is_target_max_spare_cpu(spare_cap, pd_max_spare_cap,
				pd_max_spare_cap_cpu, cpu, "pd_max_spare", cpu_cap, cpu_util)) {
			pd_max_spare_cap = spare_cap;
			pd_max_spare_cap_cpu = cpu;
		}

		if (!latency_sensitive)
			continue;

		if (mtk_available_idle_cpu(cpu)) {
			struct cpuidle_state *idle = idle_get_state(rq);

			cpu_cap = arch_scale_cpu_capacity(cpu);

			if (idle && idle->exit_latency > pd_min_exit_lat && cpu_cap == target_cap)
				continue;

#if IS_ENABLED(CONFIG_MTK_THERMAL_AWARE_SCHEDULING)
			if (idle && idle->exit_latency == pd_min_exit_lat && cpu_cap == target_cap
					&& !in_irq)
				continue;
#endif // CONFIG_MTK_THERMAL_AWARE_SCHEDULING
			if (!is_target_max_spare_cpu(spare_cap, pd_max_spare_cap_ls_idle,
				pd_max_spare_cap_cpu_ls_idle, cpu, "pd_max_spare_is_idle",
				cpu_cap, cpu_util))
				continue;

			pd_min_exit_lat = idle ? idle->exit_latency : 0;

			pd_max_spare_cap_ls_idle = spare_cap;
			target_cap = cpu_cap;
			pd_max_spare_cap_cpu_ls_idle = cpu;
		}
	}

	if (pd_max_spare_cap_cpu_ls_idle != -1)
		return pd_max_spare_cap_cpu_ls_idle;

	if (pd_max_spare_cap_cpu != -1)
		return pd_max_spare_cap_cpu;

	return -1;
}
