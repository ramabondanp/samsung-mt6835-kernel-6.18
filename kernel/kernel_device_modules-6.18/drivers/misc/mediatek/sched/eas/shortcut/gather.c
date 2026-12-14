// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#include <linux/sched.h>
#include <linux/sched/cputime.h>
#include <sched/sched.h>

#include "common.h"
#include "sched_knob_ctrl.h"
#include "gather.h"
#include "util/cpu_util.h"
#include "eas/eas_plus.h"
#include "sugov/cpufreq.h"
#include "eas/eas_trace.h"

bool gather_to_cluster(struct task_struct *p, unsigned int spread_cpu,
			struct cpumask *this_cluster_cpumask, struct cpumask *next_cluster_cpumask,
			struct cpumask *next_usable_cpus, struct energy_env *eenv)
{
	int wl = eenv->wl_cpu;
	unsigned int this_cpu, next_cpu;
	struct cpumask *this_epd_mask = NULL, *next_epd_mask = NULL;
	unsigned long this_worst_util, next_best_util;
	int this_worst_cost = -1, next_best_cost = -1, next_best_cost_scale = -1;
	bool gathering = false;
	int margin_scale = 0;

	if (cpumask_empty(next_usable_cpus))
		return true;

	margin_scale = shortcut_gather_margin_get();
	if (!margin_scale)
		return false;

	this_cpu = spread_cpu;
	this_epd_mask = eenv->epd_mask[this_cpu];
	if (!this_epd_mask) /* in case of hotplug test */
		return false;

	next_cpu = cpumask_first(next_usable_cpus);
	next_epd_mask = eenv->epd_mask[next_cpu];
	if (!next_epd_mask) /* in case of hotplug test */
		return false;

	this_worst_util = eenv_pd_max_util(eenv, this_epd_mask, p, this_cpu);
	next_best_util = eenv_pd_max_util(eenv, next_epd_mask, p, -1);

	this_worst_cost = pd_util2pwr_eff(this_cpu, this_worst_util, false, wl);
	next_best_cost = pd_util2pwr_eff(next_cpu, next_best_util, false, wl);

	/* the more the margin_scale is, the more the gathering rate is */
	next_best_cost_scale = cap_scale(next_best_cost, margin_scale);

	if (this_worst_cost <= next_best_cost_scale)
		gathering = true;

	if (trace_sched_gather_to_cluster_enabled()) {
		int tsk_util_est = task_util_est(p);
		int this_cluster = topology_cluster_id(this_cpu);
		int next_cluster = topology_cluster_id(next_cpu);

		trace_sched_gather_to_cluster(p, tsk_util_est,
				gathering, spread_cpu,
				this_cluster, this_worst_util, this_worst_cost,
				next_cluster, next_best_util, next_best_cost_scale, next_best_cost,
				margin_scale);
	}

	return gathering;
}
