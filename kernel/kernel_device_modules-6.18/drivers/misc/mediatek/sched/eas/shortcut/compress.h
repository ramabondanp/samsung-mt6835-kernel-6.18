/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2024 MediaTek Inc.
 */

#ifndef _COMPRESS_H
#define _COMPRESS_H

#include "eas/eas_plus.h"

enum compress_source {
	NL_TASK_PLACEMENT,
	RT_TASK_PLACEMENT,
	RT_FIND_LOWEST_RQ,
};

enum compress_policy {
	NOPACKING,
	THRESHOLD,
	BASE_IDLE,
	COST_IDLE,
};

enum compress_skip_reason {
	SKIP_NONE,
	SKIP_RT_PLACEMENT_NR_RUNNING,
	SKIP_RT_FIND_LOWEST_NR_RUNNING,
	SKIP_CURR_RT_PRIO,
	SKIP_CURR_RT_WITH_NL,
	SKIP_CURR_VIP_WITH_NL,
	SKIP_CPU_CLP_MAX,
	SKIP_CPU_UTIL_CEILING,
	SKIP_TSK_UTIL_CEILING,
};

static const char *const COMPRESS_SOURCE_NAME[] = {
	[NL_TASK_PLACEMENT] = "NL_TASK_PLACEMENT",
	[RT_TASK_PLACEMENT] = "RT_TASK_PLACEMENT",
	[RT_FIND_LOWEST_RQ] = "RT_FIND_LOWEST_RQ",
};

static const char *const COMPRESS_POLICY_NAME[] = {
	[NOPACKING] = "NOPACKING",
	[THRESHOLD] = "THRESHOLD",
	[BASE_IDLE] = "BASE_IDLE",
	[COST_IDLE] = "COST_IDLE",
};

static const char *const COMPRESS_SKIP_REASON_NAME[] = {
	[SKIP_NONE]                      = "SKIP_NONE",
	[SKIP_RT_PLACEMENT_NR_RUNNING]   = "SKIP_RT_PLACEMENT_NR_RUNNING",
	[SKIP_RT_FIND_LOWEST_NR_RUNNING] = "SKIP_RT_FIND_LOWEST_NR_RUNNING",
	[SKIP_CURR_RT_PRIO]              = "SKIP_CURR_RT_PRIO",
	[SKIP_CURR_RT_WITH_NL]           = "SKIP_CURR_RT_WITH_NL",
	[SKIP_CURR_VIP_WITH_NL]          = "SKIP_CURR_VIP_WITH_NL",
	[SKIP_CPU_CLP_MAX]               = "SKIP_CPU_CLP_MAX",
	[SKIP_CPU_UTIL_CEILING]          = "SKIP_CPU_UTIL_CEILING",
	[SKIP_TSK_UTIL_CEILING]          = "SKIP_TSK_UTIL_CEILING",
};

void shortcut_compress_update(int curr_wl_cpu);

bool shortcut_compress_cpu_should_keep_busy(int cpu, int cpu_util_tal);
bool shortcut_compress_sys_should_keep_busy(void);

int compress_to_cpu(struct task_struct *p, unsigned long *tsk_min_clp, unsigned long *tsk_max_clp,
				int this_cluster,
				struct cpumask *this_usable_cpus, struct cpumask *next_usable_cpus,
				struct energy_env *eenv, enum compress_source source);

#endif /* _COMPRESS_H */
