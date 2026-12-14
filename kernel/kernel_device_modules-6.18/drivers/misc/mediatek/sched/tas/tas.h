// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __TAS_H__
#define __TAS_H__

#include "../common.h"

enum tas_rotate_reason {
	ROTATE_SUCCESS = 0,
	FORCE_DISABLE_ROTATE,
	NOT_FAIR_TASK,
	CPU_NOT_ON,
	TASK_AFFINITY_MISMATCH,
	TASK_NOT_MISFIT,
	MAX_TAS_ROTATE_REASON
};

DECLARE_KNOB(sched_tas_rotate_enable);
void set_sched_softirq_lb_force_enable(int val);
int get_sched_softirq_lb_force_enable(void);
bool is_tas_ignore_sched_softirq(void);
void tas_sched_tick(void);
void tas_init(void);
void tas_exit(void);

#endif /* __TAS_H__ */
