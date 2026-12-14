/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#ifndef _LOOM_H_
#define _LOOM_H_
#include "fpsgo_frame_info.h"
#include "vip_engine/vip_engine_main.h"
#include "vip_engine/vip_engine_loom.h"

int loom_init(void);
void loom_exit(void);


int loom_set_task_cfg(char *proc_name, char *thread_name,
	int pid, int mode, int matching_num, int prio, int cpu_mask,
	int set_exclusive, int loading_ub, int loading_lb, int bhr,
	int limit_min_freq, int limit_max_freq,
	int set_rescue, int rescue_f_opp, int rescue_c_freq, int rescue_time);
int loom_reset_task_cfg(char *proc_name, char *thread_name, int pid);
int cpumask_to_cpu_id(int cpu_mask);
void fpsgo_loom_frame_info_cb(unsigned long cmd, struct render_frame_info *iter);
extern void set_task_priority_based_vip_and_throttle(int pid, int prio, unsigned int throttle_time);
extern void unset_task_priority_based_vip(int pid);


#endif  // _LOOM_H_
