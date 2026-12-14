// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include "sched_hook_ctrl.h"

#include "mt-plat/mtk_irq_mon.h"

void hook_android_rvh_wake_up_new_task(void *unused,
	struct task_struct *new)
{
	irq_log_entry_store(hook_android_rvh_wake_up_new_task);

#if IS_ENABLED(CONFIG_MTK_SCHED_GROUP_AWARE)
	group_android_rvh_wake_up_new_task(unused, new);
#endif // CONFIG_MTK_SCHED_GROUP_AWARE

	irq_log_exit_store(hook_android_rvh_wake_up_new_task);
}

void hook_android_rvh_try_to_wake_up(void *unused,
	struct task_struct *p)
{
	irq_log_entry_store(hook_android_rvh_try_to_wake_up);

#if IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
	flt_android_rvh_try_to_wake_up(unused, p);
#endif // CONFIG_MTK_SCHED_FAST_LOAD_TRACKING

	irq_log_exit_store(hook_android_rvh_try_to_wake_up);
}

void hook_android_rvh_select_task_rq_fair(void *ignore,
	struct task_struct *p, int prev_cpu, int sd_flag, int wake_flags, int *target_cpu)
{
	irq_log_entry_store(hook_android_rvh_select_task_rq_fair);

	sched_select_task_rq_fair_hook(ignore, p, prev_cpu, sd_flag, wake_flags, target_cpu);

	irq_log_exit_store(hook_android_rvh_select_task_rq_fair);
}

void hook_android_rvh_select_task_rq_rt(void *data,
	struct task_struct *p, int cpu, int sd_flag, int flags, int *target_cpu)
{
	irq_log_entry_store(hook_android_rvh_select_task_rq_rt);

	mtk_select_task_rq_rt(data, p, cpu, sd_flag, flags, target_cpu);

	irq_log_exit_store(hook_android_rvh_select_task_rq_rt);
}

void hook_android_rvh_find_lowest_rq(void *data,
	struct task_struct *sched_ctx, struct task_struct *exec_ctx,
	struct cpumask *lowest_mask, int ret, int *lowest_cpu)
{
	irq_log_entry_store(hook_android_rvh_find_lowest_rq);

	mtk_find_lowest_rq(data, sched_ctx, lowest_mask, ret, lowest_cpu);

	irq_log_exit_store(hook_android_rvh_find_lowest_rq);
}

void hook_android_rvh_enqueue_task(void *data,
	struct rq *rq, struct task_struct *p, int flags)
{
	irq_log_entry_store(hook_android_rvh_enqueue_task);

	sched_queue_task_hook(data, rq, p, flags);

	irq_log_exit_store(hook_android_rvh_enqueue_task);
}

void hook_android_rvh_enqueue_task_fair(void *data,
	struct rq *rq, struct task_struct *p, int flags)
{
	irq_log_entry_store(hook_android_rvh_enqueue_task_fair);

	hook_enqueue_task_fair(data, rq, p, flags);

	irq_log_exit_store(hook_android_rvh_enqueue_task_fair);
}

void hook_android_rvh_enqueue_entity(void *data,
	struct cfs_rq *cfs, struct sched_entity *se)
{
	irq_log_entry_store(hook_android_rvh_enqueue_entity);

	/* ex: hook_mtk_enqueue_entity(); */

	irq_log_exit_store(hook_android_rvh_enqueue_entity);
}

void hook_android_rvh_after_enqueue_task(void *data,
	struct rq *rq, struct task_struct *p, int flags)
{
	irq_log_entry_store(hook_android_rvh_after_enqueue_task);

	mtk_hook_after_enqueue_task(data, rq, p, flags);

	irq_log_exit_store(hook_android_rvh_after_enqueue_task);
}

void hook_android_rvh_dequeue_task(void *data,
	struct rq *rq, struct task_struct *p, int flags)
{
	irq_log_entry_store(hook_android_rvh_dequeue_task);

	sched_queue_task_hook(data, rq, p, flags);

	irq_log_exit_store(hook_android_rvh_dequeue_task);
}

void hook_android_rvh_dequeue_task_fair(void *data,
	struct rq *rq, struct task_struct *p, int flags)
{
	irq_log_entry_store(hook_android_rvh_dequeue_task_fair);

	hook_dequeue_task_fair(data, rq, p, flags);

	irq_log_exit_store(hook_android_rvh_dequeue_task_fair);
}

void hook_android_rvh_dequeue_entity(void *data,
	struct cfs_rq *cfs, struct sched_entity *se)
{
	irq_log_entry_store(hook_android_rvh_dequeue_entity);

	/* ex: hook_mtk_dequeue_entity(); */

	irq_log_exit_store(hook_android_rvh_dequeue_entity);
}

void hook_android_rvh_after_dequeue_task(void *data,
	struct rq *rq, struct task_struct *p, int flags, bool *dequeue_task_result)
{
	irq_log_entry_store(hook_android_rvh_after_dequeue_task);

	mtk_hook_after_dequeue_task(data, rq, p, flags, dequeue_task_result);

	irq_log_exit_store(hook_android_rvh_after_dequeue_task);
}

void hook_android_rvh_try_to_wake_up_success(void *unused,
	struct task_struct *p)
{
	irq_log_entry_store(hook_android_rvh_try_to_wake_up_success);

#if IS_ENABLED(CONFIG_MTK_SCHED_GROUP_AWARE)
	group_android_rvh_try_to_wake_up_success(unused, p);
#endif // CONFIG_MTK_SCHED_GROUP_AWARE

	irq_log_exit_store(hook_android_rvh_try_to_wake_up_success);
}

void hook_android_rvh_cpu_overutilized(void *data,
	int cpu, int *overutilized)
{
	irq_log_entry_store(hook_android_rvh_cpu_overutilized);

	hook_cpu_overutilized(data, cpu, overutilized);

	irq_log_exit_store(hook_android_rvh_cpu_overutilized);
}

void hook_android_rvh_sched_newidle_balance(void *data,
	struct rq *this_rq, struct rq_flags *rf, int *pulled_task, int *done)
{
	irq_log_entry_store(hook_android_rvh_sched_newidle_balance);

#if IS_ENABLED(CONFIG_MTK_NEWIDLE_BALANCE)
	hook_sched_balance_newidle(data, this_rq, rf, pulled_task, done);
#endif // CONFIG_MTK_NEWIDLE_BALANCE

	irq_log_exit_store(hook_android_rvh_sched_newidle_balance);
}

void hook_android_rvh_sched_balance_find_src_group(void *data,
	struct sched_group *busiest, struct rq *dst_rq, int *out_balance)
{
	irq_log_entry_store(hook_android_rvh_sched_balance_find_src_group);

	hook_sched_balance_find_src_group(data, busiest, dst_rq, out_balance);

	irq_log_exit_store(hook_android_rvh_sched_balance_find_src_group);
}

void hook_android_rvh_tick_entry(void *data,
	struct rq *rq)
{
	irq_log_entry_store(hook_android_rvh_tick_entry);

	mtk_tick_entry(data, rq);

	irq_log_exit_store(hook_android_rvh_tick_entry);
}

void hook_android_vh_scheduler_tick(void *data,
	struct rq *rq)
{
	irq_log_entry_store(hook_android_vh_scheduler_tick);

	hook_sched_tick(data, rq);

	irq_log_exit_store(hook_android_vh_scheduler_tick);
}
