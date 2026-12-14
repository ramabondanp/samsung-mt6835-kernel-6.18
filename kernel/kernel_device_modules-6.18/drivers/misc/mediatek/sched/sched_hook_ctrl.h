/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2025 MediaTek Inc.
 */

#ifndef _SCHED_HOOK_CTRL_H
#define _SCHED_HOOK_CTRL_H

#include <linux/sched.h>
#include <sched/sched.h>

#define REGISTER_ANDROID_HOOK(point, arg) do {                                                  \
	int ret = register_trace_##point(hook_##point, arg);                                    \
												\
	if (ret)                                                                                \
		pr_info("register %s failed, returned %d!\n", #point, ret);                     \
} while (false)

#if IS_ENABLED(CONFIG_MTK_SCHED_GROUP_AWARE)
void group_android_rvh_wake_up_new_task(void *unused,
	struct task_struct *new);
#endif // CONFIG_MTK_SCHED_GROUP_AWARE
void hook_android_rvh_wake_up_new_task(void *unused,
	struct task_struct *new);

#if IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
void flt_android_rvh_try_to_wake_up(void *unused,
	struct task_struct *p);
#endif // CONFIG_MTK_SCHED_FAST_LOAD_TRACKING
void hook_android_rvh_try_to_wake_up(void *unused,
	struct task_struct *p);

void sched_select_task_rq_fair_hook(void *ignore,
	struct task_struct *p, int prev_cpu, int sd_flag, int wake_flags, int *target_cpu);
void hook_android_rvh_select_task_rq_fair(void *ignore,
	struct task_struct *p, int prev_cpu, int sd_flag, int wake_flags, int *target_cpu);

void mtk_select_task_rq_rt(void *data,
	struct task_struct *p, int cpu, int sd_flag, int flags, int *target_cpu);
void hook_android_rvh_select_task_rq_rt(void *data,
	struct task_struct *p, int cpu, int sd_flag, int flags, int *target_cpu);

void mtk_find_lowest_rq(void *data,
	struct task_struct *p, struct cpumask *lowest_mask, int ret, int *lowest_cpu);
void hook_android_rvh_find_lowest_rq(void *data,
	struct task_struct *sched_ctx, struct task_struct *exec_ctx,
	struct cpumask *lowest_mask, int ret, int *lowest_cpu);

void sched_queue_task_hook(void *data,
	struct rq *rq, struct task_struct *p, int flags);
void hook_android_rvh_enqueue_task(void *data,
	struct rq *rq, struct task_struct *p, int flags);

void hook_enqueue_task_fair(void *data,
	struct rq *rq, struct task_struct *p, int flags);
void hook_android_rvh_enqueue_task_fair(void *data,
	struct rq *rq, struct task_struct *p, int flags);

void hook_android_rvh_enqueue_entity(void *data,
	struct cfs_rq *cfs, struct sched_entity *se);

void mtk_hook_after_enqueue_task(void *data,
	struct rq *rq, struct task_struct *p, int flags);
void hook_android_rvh_after_enqueue_task(void *data,
	struct rq *rq, struct task_struct *p, int flags);

void hook_android_rvh_dequeue_task(void *data,
	struct rq *rq, struct task_struct *p, int flags);

void hook_dequeue_task_fair(void *data,
	struct rq *rq, struct task_struct *p, int flags);
void hook_android_rvh_dequeue_task_fair(void *data,
	struct rq *rq, struct task_struct *p, int flags);

void hook_android_rvh_dequeue_entity(void *data,
	struct cfs_rq *cfs, struct sched_entity *se);

void mtk_hook_after_dequeue_task(void *data,
	struct rq *rq, struct task_struct *p, int flags, bool *dequeue_task_result);
void hook_android_rvh_after_dequeue_task(void *data,
	struct rq *rq, struct task_struct *p, int flags, bool *dequeue_task_result);

#if IS_ENABLED(CONFIG_MTK_SCHED_GROUP_AWARE)
void group_android_rvh_try_to_wake_up_success(void *unused,
	struct task_struct *p);
#endif // CONFIG_MTK_SCHED_GROUP_AWARE
void hook_android_rvh_try_to_wake_up_success(void *unused,
	struct task_struct *p);

void hook_cpu_overutilized(void *data,
	int cpu, int *overutilized);
void hook_android_rvh_cpu_overutilized(void *data,
	int cpu, int *overutilized);

#if IS_ENABLED(CONFIG_MTK_NEWIDLE_BALANCE)
void hook_sched_balance_newidle(void *data,
	struct rq *this_rq, struct rq_flags *rf, int *pulled_task, int *done);
#endif // CONFIG_MTK_NEWIDLE_BALANCE
void hook_android_rvh_sched_newidle_balance(void *data,
	struct rq *this_rq, struct rq_flags *rf, int *pulled_task, int *done);

void hook_sched_balance_find_src_group(void *data,
	struct sched_group *busiest, struct rq *dst_rq, int *out_balance);
void hook_android_rvh_sched_balance_find_src_group(void *data,
	struct sched_group *busiest, struct rq *dst_rq, int *out_balance);

void mtk_tick_entry(void *data,
	struct rq *rq);
void hook_android_rvh_tick_entry(void *data,
	struct rq *rq);

void hook_sched_tick(void *data,
	struct rq *rq);
void hook_android_vh_scheduler_tick(void *data,
	struct rq *rq);

#endif /* _SCHED_HOOK_CTRL_H */
