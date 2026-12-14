/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2024 MediaTek Inc.
 */
#ifndef _LOOM_CFP_H_
#define _LOOM_CFP_H_
#include "game_external.h"
struct cpu_info {
	u64 prev_wall_time;
	u64 prev_idle_time;
	u64 cur_wall_time;
	u64 cur_idle_time;
	int cur_loading;
	int is_isolated;
	// may add util info ??
};
extern int ofp_is_overload;
extern int loom_cpu_num;
extern int *ofp_cl_is_overload;
void loom_notify_dedicated(int cpu_id, int set);
void loom_ofp_exit(void);
void loom_ofp_init(void);
extern void fbt_get_cpu_dvfs_info(struct game_cpu_dvfs_info *dvfs_info);
extern int fbt_get_cpu_cluster_num(void);
int cpuid_with_cl(int cpuid);
#endif  // __LOOM_CFP_H__
