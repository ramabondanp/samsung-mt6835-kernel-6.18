/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2025 MediaTek Inc.
 */
#ifndef _VIP_ENGINE_LOOM_H_
#define _VIP_ENGINE_LOOM_H_

#include <linux/types.h>
#include <linux/sched.h>
#include <linux/cpumask.h>

#define MAX_LOOM_BUF_SIZE 4
#define LOOM_NO_AFFINITY -1
#define LOOM_NO_TASK -1

struct affinity_data_node {
	pid_t pid;
	int aff_cpu;
};

/* FLT mode */
enum _flt_mode {
	FLT_MODE_0 = 0,
	FLT_MODE_1 = 1,
	FLT_MODE_2 = 2,
	FLT_MODE_3 = 3,
	FLT_MODE_4 = 4,
	FLT_MODE_NUM,
};

/* loom API */
void loom_affinity_node_init(void);
void loom_affinity_node_exit(void);
void vip_loom_select_task_rq_fair(struct task_struct *p, int *target_cpu, int *flag);
int vip_loom_select_cfg_apply(int val, int caller_id);
#if IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
int vip_loom_flt_cfg_apply(int val, int caller_id);
#endif
int loom_ctask_cpu_dedicated(int pid, int aff_cpu);
int loom_aff_ctl(unsigned int enable);
int loom_force_pause(int cpu, bool pause);
int loom_cpu_dedicated(unsigned int enable);

#if IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
extern void flt_set_mode(u32 mode);
extern u32 flt_get_mode(void);
#endif

/* loom function pointer */
extern int (*loom_set_cpus_allowed_ptr_by_kernel_fp)(struct task_struct *p, const struct cpumask *new_mask);
extern void (*vip_loom_select_task_rq_fair_hook)(struct task_struct *p, int *target_cpu, int *flag);
#endif /* _VIP_ENGINE_LOOM_H_ */
