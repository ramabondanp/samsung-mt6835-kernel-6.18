/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */
#ifndef __UX_ENGINE_CTRL_H__
#define __UX_ENGINE_CTRL_H__

#include <linux/kobject.h>
#include <linux/sched.h>
#include "sbe_trace_event.h"

/* Each thread maintains a ring buffer of length 10 for loading history */
#define LOADING_HISTORY_LEN		10

/* Callback function type for thread iteration */
typedef void (*thread_iterator_callback_t)(struct task_struct *t, void *data);

int sbe_predefined_sysfs_init(struct kobject *parent);
void sbe_predefined_sysfs_exit(void);
void sbe_init_ux_engine_ctrl(void);
int sbe_do_activity_switch(int start, int pid, int lastPid, char *s_name);
int sbe_iterate_process_threads(pid_t pid, thread_iterator_callback_t callback, void *data);

int get_sbe_ux_engine_pelt_current_weight(void);
extern int get_sbe_ux_engine_pelt_current_weight(void);
int get_sbe_ux_engine_pelt_history_decay(void);
extern int get_sbe_ux_engine_pelt_history_decay(void);

struct thread_stat {
	pid_t tid;
	char comm[TASK_COMM_LEN];
	u64 cpu_time_start;
	u64 cpu_time_now;
	u64 cpu_time_delta;
	int loading;
	u64 best_running_history[LOADING_HISTORY_LEN]; /* Save the best 10 running times of the task */
	int best_running_history_count;
	u64 pelt_estimated_runtime; /* PELT-style weighted estimated runtime */
};

void refresh_boost_thread_pool(pid_t app_pid);

#endif
