// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef _CAMERA_POLICY_H
#define _CAMERA_POLICY_H

#include "../../common.h"
int camera_select_rq_fair(struct task_struct *p, unsigned int src_cpu);
int camera_select_rq_rt(struct task_struct *p, unsigned int src_cpu);
void camera_new_idle(struct rq *this_rq, struct rq_flags *rf, int *pulled_task, int *done);
void mtk_update_deadline_hook(void *unused, struct cfs_rq *cfs_rq, struct sched_entity *se, bool *skip_preempt);
DECLARE_KNOB(sched_camera_new_idle);
DECLARE_KNOB(sched_camera_select_fair);
DECLARE_KNOB(sched_camera_select_rt);
DECLARE_KNOB(sched_camera_preempt);

enum CAMERA_POLICY_BIT {
	CAMERA_NEW_IDLE,
	CAMERA_SELECT_FAIR,
	CAMERA_SELECT_RT,
	CAMERA_PREEMPT,
	CAMERA_POLICY_NUM
};

#endif /* _CAMERA_POLICY_H */
