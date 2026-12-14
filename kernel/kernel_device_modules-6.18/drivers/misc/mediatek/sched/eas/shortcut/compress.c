// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#include <linux/sched.h>
#include <linux/sched/cputime.h>
#include <sched/sched.h>

#include "common.h"
#include "sched_knob_ctrl.h"
#include "eas/eas_plus.h"
#include "compress.h"
#include "util/cpu_util.h"
#include "sugov/cpufreq.h"

#include "eas/eas_trace.h"

#define RT_TASK_PLACEMENT_ALLOWED_NR_RUNNING 1
#define RT_FIND_LOWEST_RQ_ALLOWED_NR_RUNNING (RT_TASK_PLACEMENT_ALLOWED_NR_RUNNING + 1)

static DEFINE_SPINLOCK(shortcut_compress_update_lock);
static int prev_wl_cpu = -1;

static void shortcut_compress_cpu_util_ceiling_update(int cluster_idx, int util)
{
	shortcut_compress_cpu_util_ceiling_set_with_key(cluster_idx, util,
			INPUT_FROM_EAS_WITH_KNOB);
}

static void shortcut_compress_tsk_util_ceiling_update(int cluster_idx, int util)
{
	shortcut_compress_tsk_util_ceiling_set_with_key(cluster_idx, util,
			INPUT_FROM_EAS_WITH_KNOB);
}

void shortcut_compress_update(int curr_wl_cpu)
{
	if (curr_wl_cpu == prev_wl_cpu)
		return;

	if (spin_trylock(&shortcut_compress_update_lock)) {
		int num_sched_clusters = get_nr_gears();

		for (int cluster_idx = 0; cluster_idx < num_sched_clusters; cluster_idx++) {
			cpumask_t *cluster_cpus = get_gear_cpumask(cluster_idx);
			int first_cpu = cpumask_first(cluster_cpus);
			int opp = pd_util2opp(first_cpu, 0, false, curr_wl_cpu);
			int util = pd_opp2cap(first_cpu, opp, false, curr_wl_cpu);

			shortcut_compress_cpu_util_ceiling_update(cluster_idx, util);
			shortcut_compress_tsk_util_ceiling_update(cluster_idx, util);
		}

		prev_wl_cpu = curr_wl_cpu;

		spin_unlock(&shortcut_compress_update_lock);
	}
}

int compress_to_cpu(struct task_struct *p, unsigned long *tsk_min_clp, unsigned long *tsk_max_clp,
				int this_cluster,
				struct cpumask *this_usable_cpus, struct cpumask *next_usable_cpus,
				struct energy_env *eenv, enum compress_source source)
{
	int shortcut_compress_rate =
			shortcut_compress_rate_get_with_key(this_cluster);
	int shortcut_compress_cpu_util_ceiling =
			shortcut_compress_cpu_util_ceiling_get_with_key(this_cluster);
	int shortcut_compress_tsk_util_ceiling =
			shortcut_compress_tsk_util_ceiling_get_with_key(this_cluster);

	bool is_rt_src = ((source == RT_TASK_PLACEMENT) || (source == RT_FIND_LOWEST_RQ));
	bool is_normal_src = (source == NL_TASK_PLACEMENT);
	int compress_cpu = -1;
	struct rq *candidate_rq = NULL;
	int cpu_util_tal = -1, tsk_util_clp = -1;
	unsigned long min = 0, max = SCHED_CAPACITY_SCALE;
	int cpu_num = 0;
	int cpu_idx = -1;
	int wl = -1;
	int next_min_cost = -1;
	enum compress_policy policy = NOPACKING;
	enum compress_skip_reason skip_reason = SKIP_NONE;

	if (runnable_boost_enable_get())
		return compress_cpu;

	if (shortcut_compress_rate <= 0)
		return compress_cpu;

	for_each_cpu(cpu_idx, this_usable_cpus) {
		if (cpu_num >= shortcut_compress_rate)
			break;

		cpu_num++;

		compress_cpu = cpu_idx;
		candidate_rq = cpu_rq(cpu_idx);

		if (is_rt_src)
			cpu_util_tal = mtk_effective_cpu_util_total(cpu_idx, p, -1, 1, &min,
					&max, tsk_min_clp, tsk_max_clp, NULL, 0, false, false);
		else
			cpu_util_tal = eenv_cpu_max_util(cpu_idx, p, cpu_idx, 1,
					tsk_min_clp, tsk_max_clp, eenv);

		if (tsk_util_clp == -1)
			tsk_util_clp = uclamp_task_util(p);

		if (mtk_available_idle_cpu(cpu_idx)) {
			int this_cpu = -1;
			int this_cpu_util = -1;
			int this_cpu_cost = -1;

			/* ignore BCPU */
			if (this_cluster == get_nr_gears() - 1)
				goto next;

			/* take first idle in the cluster if no other available clusters exist */
			if (cpumask_empty(next_usable_cpus)) {
				policy = BASE_IDLE;
				goto done;
			}

			if (wl == -1)
				wl = is_rt_src ? get_em_wl() : eenv->wl_cpu;

			this_cpu = cpu_idx;
			this_cpu_util = cpu_util_tal;
			this_cpu_cost = pd_util2pwr_eff(this_cpu, this_cpu_util, false, wl);

			if (next_min_cost == -1) {
				int next_min = cpumask_first(next_usable_cpus);
				int next_min_util = tsk_util_clp;

				next_min_cost = pd_util2pwr_eff(next_min, next_min_util, false, wl);
			}

			/* task first idle in the cluster if cost less than next cluster min cost */
			if (this_cpu_cost <= next_min_cost) {
				policy = COST_IDLE;
				goto done;
			}
		} else {
			struct task_struct *curr;
			bool is_curr_rt = false;

			if (source == RT_TASK_PLACEMENT) {
				if (candidate_rq->rt.rt_nr_running >
							RT_TASK_PLACEMENT_ALLOWED_NR_RUNNING) {
					skip_reason = SKIP_RT_PLACEMENT_NR_RUNNING;
					goto skip_cpu;
				}
			}

			if (source == RT_FIND_LOWEST_RQ) {
				if (candidate_rq->rt.rt_nr_running >
							RT_FIND_LOWEST_RQ_ALLOWED_NR_RUNNING) {
					skip_reason = SKIP_RT_FIND_LOWEST_NR_RUNNING;
					goto skip_cpu;
				}
			}

			curr = candidate_rq->curr;

			is_curr_rt = rt_policy(curr->policy);

			if (is_curr_rt) {
				if (is_normal_src) {
					skip_reason = SKIP_CURR_RT_WITH_NL;
					goto skip_cpu;
				}

				if (curr->prio > p->prio) {
					skip_reason = SKIP_CURR_RT_PRIO;
					goto skip_cpu;
				}
			}

#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
			if (!is_curr_rt) {
				bool is_curr_vip = prio_is_vip(get_vip_task_prio(curr), NOT_VIP);

				if (is_curr_vip && is_normal_src) {
					skip_reason = SKIP_CURR_VIP_WITH_NL;
					goto skip_cpu;
				}
			}
#endif // CONFIG_MTK_SCHED_VIP_TASK

			/* skip if CPU's uclamp_max cannot accommodate task's max clamp */
			if (uclamp_rq_get(candidate_rq, UCLAMP_MAX) < *tsk_max_clp) {
				skip_reason = SKIP_CPU_CLP_MAX;
				goto skip_cpu;
			}
		}

next:
		if (cpu_util_tal >= shortcut_compress_cpu_util_ceiling) {
			skip_reason = SKIP_CPU_UTIL_CEILING;
			goto skip_cpu;
		}

		if (tsk_util_clp >= shortcut_compress_tsk_util_ceiling) {
			skip_reason = SKIP_TSK_UTIL_CEILING;
			goto skip_cpu;
		}

		policy = THRESHOLD;

		break;

skip_cpu:
		compress_cpu = -1;
		if (trace_sched_compress_to_cpu_enabled() && candidate_rq) {
			trace_sched_compress_to_cpu(p, policy, compress_cpu,
				this_cluster, this_usable_cpus,
				tsk_util_clp, cpu_util_tal, candidate_rq,
				source, skip_reason);
		}
	}

done:
	if (trace_sched_compress_to_cpu_enabled() && candidate_rq) {
		trace_sched_compress_to_cpu(p, policy, compress_cpu,
			this_cluster, this_usable_cpus,
			tsk_util_clp, cpu_util_tal, candidate_rq,
			source, SKIP_NONE);
	}

	return compress_cpu;
}

bool shortcut_compress_cpu_should_keep_busy(int cpu, int cpu_util_tal)
{
	int cluster = topology_cluster_id(cpu);
	int cpu_util_ceiling = shortcut_compress_cpu_util_ceiling_get_with_key(cluster);

	return (cpu_util_tal <= cpu_util_ceiling);
}

bool shortcut_compress_sys_should_keep_busy(void)
{
	int cluster = 0; /* LCPU */
	cpumask_t *cluster_cpus = get_gear_cpumask(cluster);
	cpumask_t unpaused_cpus, unpaused_cluster_cpus;
	int cpu_util_ceiling = shortcut_compress_cpu_util_ceiling_get_with_key(cluster);
	int cluster_util_tal_est = 0;
	int cluster_util_ceiling = 0;
	int cpu_idx = -1;

	cpumask_andnot(&unpaused_cpus, cpu_active_mask, cpu_pause_mask);
	cpumask_and(&unpaused_cluster_cpus, &unpaused_cpus, cluster_cpus);

	if (cpumask_equal(&unpaused_cluster_cpus, &unpaused_cpus))
		return true;

	for_each_cpu_and(cpu_idx, cluster_cpus, cpu_active_mask) {
		struct rq *rq = cpu_rq(cpu_idx);

		cluster_util_tal_est += mtk_effective_cpu_util_total_est(rq, NULL, NULL, NULL);
		cluster_util_ceiling += cpu_util_ceiling;
	}

	return (cluster_util_tal_est <= cluster_util_ceiling);
}
