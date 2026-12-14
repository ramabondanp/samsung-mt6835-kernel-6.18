// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <sched/sched.h>

#include "sched_knob_ctrl.h"
#include "sched_knob_init.h"
#include "sugov/cpufreq.h"
#include "sugov/sugov_trace.h"

#define CREATE_TRACE_POINTS
#include "sched_knob_trace.h"
EXPORT_TRACEPOINT_SYMBOL(sched_rq_lock_start);
EXPORT_TRACEPOINT_SYMBOL(sched_rq_lock_end);
EXPORT_TRACEPOINT_SYMBOL(sched_rq_unlock_start);
EXPORT_TRACEPOINT_SYMBOL(sched_rq_unlock_end);
#undef CREATE_TRACE_POINTS

static void cpu_util_margin_turn_point_util_init(struct _knob knob);
static void cpu_util_margin_turn_point_util_set_with_key(
		unsigned int key, int value, unsigned int input);

static void cpu_util_margin_high_scale_init(struct _knob knob);
static void cpu_util_margin_high_scale_set_with_key(
		unsigned int key, int value, unsigned int input);

static void cpu_util_margin_low_scale_init(struct _knob knob);
static void cpu_util_margin_low_scale_set_with_key(
		unsigned int key, int value, unsigned int input);

static void after_core_tf_high_set_with_key(
		unsigned int key, int value, unsigned int input);
static void after_core_tf_low_set_with_key(
		unsigned int key, int value, unsigned int input);

#define X(knob)                                                                                 \
static struct _knob knob;                                                                       \
												\
void (*hook_after_##knob##_init)(struct _knob knob) = NULL;                                     \
												\
static void knob##_init(void)                                                                   \
{                                                                                               \
	knob = default_##knob##_get();                                                          \
												\
	if (hook_after_##knob##_init)                                                           \
		hook_after_##knob##_init(knob);                                                 \
}                                                                                               \
												\
struct _knob knob##_log(void)                                                                   \
{                                                                                               \
	return knob;                                                                            \
} EXPORT_SYMBOL(knob##_log);                                                                    \
												\
int knob##_get_with_key(int key)                                                                \
{                                                                                               \
	if (key < 0 || key >= MAX_NR_CPUS)                                                      \
		return SCHED_DEADBEEF;                                                          \
												\
	for (int input = INPUT_FROM_TEST_WITH_KNOB; input < INPUT_SIZE; input ++) {             \
		if (knob.value[input][key] == SCHED_DEADBEEF)                                   \
			continue;                                                               \
												\
		return knob.value[input][key];                                                  \
	}                                                                                       \
												\
	return SCHED_DEADBEEF;                                                                  \
} EXPORT_SYMBOL(knob##_get_with_key);                                                           \
												\
int knob##_get(void)                                                                            \
{                                                                                               \
	return knob##_get_with_key(0);                                                          \
} EXPORT_SYMBOL(knob##_get);                                                                    \
												\
void (*hook_after_##knob##_set_with_key)(                                                       \
		unsigned int key, int value, unsigned int input) = NULL;                        \
												\
void knob##_set_with_key(int key, int value, int input)                                         \
{                                                                                               \
	int eas_mode_is_setting = !strcmp(__func__, "eas_mode_set_with_key");                   \
												\
	if (key < 0 || key >= MAX_NR_CPUS)                                                      \
		return;                                                                         \
												\
	if (value != SCHED_DEADBEEF) {                                                          \
		if (value < knob.range[RANGE_MIN] || value > knob.range[RANGE_MAX])             \
			return;                                                                 \
	}                                                                                       \
												\
	if (input < 0 || input >= INPUT_SIZE)                                                   \
		return;                                                                         \
												\
	if (trace_sched_knob_set_with_key_enabled()) {                                          \
		if (input != INPUT_FROM_EAS_WITH_KNOB && input != INPUT_FROM_EAS_WITH_MODE)     \
			trace_sched_knob_set_with_key(#knob, key,                               \
						knob.value[input][key], value, input, _RET_IP_);\
	}                                                                                       \
												\
	knob.value[input][key] = value;                                                         \
												\
	if (hook_after_##knob##_set_with_key)                                                   \
		hook_after_##knob##_set_with_key(key, value, input);                            \
												\
	if (eas_mode_is_setting) {                                                              \
		for (int value_idx = 0; value_idx < MAX_NR_CPUS; value_idx++)                   \
			set_sched_knob(value_idx, value, input);                                \
	}                                                                                       \
} EXPORT_SYMBOL(knob##_set_with_key);                                                           \
												\
void knob##_set(int value, int input)                                                           \
{                                                                                               \
	knob##_set_with_key(0, value, input);                                                   \
} EXPORT_SYMBOL(knob##_set);                                                                    \
												\
void knob##_unset_with_key(int key, int input)                                                  \
{                                                                                               \
	knob##_set_with_key(key, SCHED_DEADBEEF, input);                                        \
} EXPORT_SYMBOL(knob##_unset_with_key);                                                         \
												\
void knob##_unset(int input)                                                                    \
{                                                                                               \
	knob##_set_with_key(0, SCHED_DEADBEEF, input);                                          \
} EXPORT_SYMBOL(knob##_unset);
ALL_LIST
#undef X

void init_sched_knob(void) /* <= cpufreq_mtk_init() */
{
	hook_after_cpu_util_margin_turn_point_freq_init
			= cpu_util_margin_turn_point_util_init;
	hook_after_cpu_util_margin_turn_point_freq_set_with_key
			= cpu_util_margin_turn_point_util_set_with_key;

	hook_after_cpu_util_margin_high_init
			= cpu_util_margin_high_scale_init;
	hook_after_cpu_util_margin_high_set_with_key
			= cpu_util_margin_high_scale_set_with_key;

	hook_after_cpu_util_margin_low_init
			= cpu_util_margin_low_scale_init;
	hook_after_cpu_util_margin_low_set_with_key
			= cpu_util_margin_low_scale_set_with_key;

	hook_after_core_tf_high_set_with_key
			= after_core_tf_high_set_with_key;
	hook_after_core_tf_low_set_with_key
			= after_core_tf_low_set_with_key;

	#define X(knob) knob##_init();
	ALL_LIST
	#undef X
}

void set_sched_knob(int key, int mode, int input)
{
	if (mode != SCHED_DEADBEEF) {
		if (mode < 0 || mode >= MODE_SIZE)
			return;

		if (mode < eas_mode.range[RANGE_MIN] || mode > eas_mode.range[RANGE_MAX])
			return;
	}

	if (key < 0 || key >= MAX_NR_CPUS)
		return;

	#define X(knob)                                                                         \
		knob##_set_with_key(                                                            \
			key,                                                                    \
			mode == SCHED_DEADBEEF ? SCHED_DEADBEEF : knob.table[mode][key],        \
			input);
	KNOB_LIST
	#undef X
}

static struct _knob cpu_util_margin_turn_point_util;

static void cpu_util_margin_turn_point_util_init(struct _knob knob)
{
	/* init for range and table */
	cpu_util_margin_turn_point_util = knob;

	/* init for value */
	for (int key = 0; key < MAX_NR_CPUS; key++)
		cpu_util_margin_turn_point_util_set_with_key(
			key, knob.value[INPUT_FROM_EAS_WITH_MODE][key], INPUT_FROM_EAS_WITH_MODE);
}

static void cpu_util_margin_turn_point_util_set_with_key(
		unsigned int key, int value, unsigned int input)
{
	if (key >= MAX_NR_CPUS)
		return;

	if (input >= INPUT_SIZE)
		return;

	/* unset */
	if (value == SCHED_DEADBEEF) {
		cpu_util_margin_turn_point_util.value[input][key] = SCHED_DEADBEEF;
		return;
	}

	/* use adaptive margin if turn point is meaningless zero */
	if (value == 0) {
		cpu_util_margin_turn_point_util.value[input][key] = 0;
		return;
	}

	/* set freq2util with curr wl type if turn point is meaningful */
	cpu_util_margin_turn_point_util.value[input][key]
		= pd_freq2util(key, value, false, -1, NULL, true);
}

int cpu_util_margin_turn_point_util_get_with_key(unsigned int key)
{
	if (key >= MAX_NR_CPUS)
		return SCHED_DEADBEEF;

	for (int input = INPUT_FROM_TEST_WITH_KNOB; input < INPUT_SIZE; input ++) {
		int val = cpu_util_margin_turn_point_util.value[input][key];

		if (val == SCHED_DEADBEEF)
			continue;

		return val;
	}

	return SCHED_DEADBEEF;
} EXPORT_SYMBOL(cpu_util_margin_turn_point_util_get_with_key);

static struct _knob cpu_util_margin_high_scale;

static void cpu_util_margin_high_scale_init(struct _knob knob)
{
	/* init for range and table */
	cpu_util_margin_high_scale = knob;

	/* init for value */
	for (int key = 0; key < MAX_NR_CPUS; key++)
		cpu_util_margin_high_scale_set_with_key(
			key, knob.value[INPUT_FROM_EAS_WITH_MODE][key], INPUT_FROM_EAS_WITH_MODE);
}

static void cpu_util_margin_high_scale_set_with_key(
		unsigned int key, int value, unsigned int input)
{
	if (key >= MAX_NR_CPUS)
		return;

	if (input >= INPUT_SIZE)
		return;

	/* unset */
	if (value == SCHED_DEADBEEF) {
		cpu_util_margin_high_scale.value[input][key] = SCHED_DEADBEEF;
		return;
	}

	/* set scale with 1024 */
	cpu_util_margin_high_scale.value[input][key]
		= SCHED_CAPACITY_SCALE * 100 / (100 - value);
}

int cpu_util_margin_high_scale_get_with_key(unsigned int key)
{
	if (key >= MAX_NR_CPUS)
		return SCHED_DEADBEEF;

	for (int input = INPUT_FROM_TEST_WITH_KNOB; input < INPUT_SIZE; input ++) {
		int val = cpu_util_margin_high_scale.value[input][key];

		if (val == SCHED_DEADBEEF)
			continue;

		return val;
	}

	return SCHED_DEADBEEF;
} EXPORT_SYMBOL(cpu_util_margin_high_scale_get_with_key);

static struct _knob cpu_util_margin_low_scale;

static void cpu_util_margin_low_scale_init(struct _knob knob)
{
	/* init for range and table */
	cpu_util_margin_low_scale = knob;

	/* init for value */
	for (int key = 0; key < MAX_NR_CPUS; key++)
		cpu_util_margin_low_scale_set_with_key(
			key, knob.value[INPUT_FROM_EAS_WITH_MODE][key], INPUT_FROM_EAS_WITH_MODE);
}

static void cpu_util_margin_low_scale_set_with_key(
		unsigned int key, int value, unsigned int input)
{
	if (key >= MAX_NR_CPUS)
		return;

	if (input >= INPUT_SIZE)
		return;

	/* unset */
	if (value == SCHED_DEADBEEF) {
		cpu_util_margin_low_scale.value[input][key] = SCHED_DEADBEEF;
		return;
	}

	/* set scale with 1024 */
	cpu_util_margin_low_scale.value[input][key]
		= SCHED_CAPACITY_SCALE * 100 / (100 - value);
}

int cpu_util_margin_low_scale_get_with_key(unsigned int key)
{
	if (key >= MAX_NR_CPUS)
		return SCHED_DEADBEEF;

	for (int input = INPUT_FROM_TEST_WITH_KNOB; input < INPUT_SIZE; input ++) {
		int val = cpu_util_margin_low_scale.value[input][key];

		if (val == SCHED_DEADBEEF)
			continue;

		return val;
	}

	return SCHED_DEADBEEF;
} EXPORT_SYMBOL(cpu_util_margin_low_scale_get_with_key);

static void after_core_tf_high_set_with_key(
		unsigned int key, int value, unsigned int input)
{
	if (key >= MAX_NR_CPUS)
		return;

	if (input >= INPUT_SIZE)
		return;

	if (value == SCHED_DEADBEEF) /* unset */
		core_tf_update[key] = false;
	else
		core_tf_update[key] = true;
}

static void after_core_tf_low_set_with_key(
		unsigned int key, int value, unsigned int input)
{
	if (key >= MAX_NR_CPUS)
		return;

	if (input >= INPUT_SIZE)
		return;

	if (value == SCHED_DEADBEEF) /* unset */
		core_tf_update[key] = false;
	else
		core_tf_update[key] = true;
}
