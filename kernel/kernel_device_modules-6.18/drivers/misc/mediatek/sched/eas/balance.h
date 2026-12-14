/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2024 MediaTek Inc.
 */

#ifndef _BALANCE_H
#define _BALANCE_H

enum nohz_balance_policy {
	GKI,
	COMPRESS,
	NOHZ_BALANCE_POLICY_SIZE,
};

static const char *const NOHZ_BALANCE_POLICY_NAME[NOHZ_BALANCE_POLICY_SIZE] = {
	[GKI]      = "GKI",
	[COMPRESS] = "COMPRESS",
};

enum can_migrate_reject_reason {
	SCHED_DELAYED     = BIT(0),
	CPU_PAUSED        = BIT(1),
	CPUS_PTR          = BIT(2),
	VVIP_BALANCE      = BIT(3),
	VVIP_CAPACITY     = BIT(4),
	TASK_ON_CPU       = BIT(5),
	LATENCY_SENSITIVE = BIT(6),
	COMPRESS_CHECK    = BIT(7),
	TASK_BLOCKED      = BIT(8),
};

static const char *const CAN_MIGRATE_REJECT_REASON_STR[] = {
	[SCHED_DELAYED]     = "SCHED_DELAYED",
	[CPU_PAUSED]        = "CPU_PAUSED",
	[CPUS_PTR]          = "CPUS_PTR",
	[VVIP_BALANCE]      = "VVIP_BALANCE",
	[VVIP_CAPACITY]     = "VVIP_CAPACITY",
	[TASK_ON_CPU]       = "TASK_ON_CPU",
	[LATENCY_SENSITIVE] = "LATENCY_SENSITIVE",
	[COMPRESS_CHECK]    = "COMPRESS_CHECK",
	[TASK_BLOCKED]      = "TASK_BLOCKED",
};

void hook_sched_nohz_balancer_kick(void *data, struct rq *rq, unsigned int *flags, int *done);
void hook_can_migrate_task(void *data, struct task_struct *p, int dst_cpu, int *can_migrate);

void check_for_migration(struct task_struct *p);
int migrate_running_task(int this_cpu, struct task_struct *p, struct rq *target, int reason);
int mtk_can_migrate_task(struct task_struct *p, int dst_cpu);
int __mtk_can_migrate_task(struct task_struct *p, int dst_cpu, unsigned int flags);
void detach_task(struct task_struct *p, struct rq *src_rq, int dst_cpu);
void attach_one_task(struct rq *rq, struct task_struct *p);
bool try_to_pull_VVIP(int this_cpu);

#endif /* _BALANCE_H */
