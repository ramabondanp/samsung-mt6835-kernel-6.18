/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#ifndef _GAME_EXTERNAL_H_
#define _GAME_EXTERNAL_H_
#include <linux/types.h>

enum GAME_TRACE_TYPE {
	GAME_DEBUG_MANDATORY = 0
};

struct engine_cooler_data {
	int pid;
	int render_pid;
	int heaviest_pid;
	int target_fps;
	int target_fps_diff;
	int last_sleep_duration_ns;
};

void get_mutext_lock(void **lock);
void engine_cooler_get_info(struct engine_cooler_data *ec_data);
void engine_cooler_set_last_sleep_duration(int pid, uint64_t duration);
int engine_cooler_trigger_duration(void);
int is_engine_cooler_enabled(void);
int engine_cooler_get_lr_frame_time_buffer(void);
int engine_cooler_get_smallest_yield_time(void);
void game_lock_from_private(void *lock);
void game_unlock_from_private(void *lock);
void game_register_func(void *funcPtr, void *data);
void call_usleep_range_state(int min, int max, int state);

struct game_cpu_dvfs_info {
	int num_cpu;
	int first_cpu;
	int num_active_cpu;
};

#endif //_GAME_EXTERNAL_H_
