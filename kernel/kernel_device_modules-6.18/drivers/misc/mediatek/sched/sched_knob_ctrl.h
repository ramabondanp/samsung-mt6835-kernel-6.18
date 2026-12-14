/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2025 MediaTek Inc.
 */

#ifndef _SCHED_KNOB_CTRL_H
#define _SCHED_KNOB_CTRL_H

#define MAX_NR_CPUS CONFIG_MAX_NR_CPUS
#define SCHED_DEADBEEF -9999

#define KNOB_LIST                                                                                  \
	X(core_base_enable)                                                                        \
	X(core_base_per_cluster_support) /* static config, only for unit test */                   \
	X(util_est_boost_enable)                                                                   \
	X(cpu_util_ignore_dl_server_bw_enable)                                                     \
	X(runnable_boost_enable)                                                                   \
	X(cpu_util_margin_turn_point_freq) /* kHz */                                               \
	X(cpu_util_margin_high) /* % */                                                            \
	X(cpu_util_margin_low) /* % */                                                             \
	X(shortcut_compress_rate)                                                                  \
	X(shortcut_compress_cpu_util_ceiling)                                                      \
	X(shortcut_compress_tsk_util_ceiling)                                                      \
	X(shortcut_gather_margin)                                                                  \
	X(core_tf_high)                                                                            \
	X(core_tf_low)                                                                             \
	X(rotat_enable)                                                                            \
	X(rt_non_idle_preempt_enable)                                                              \
	X(sugov_ignore_idle_cpu_util_enable)                                                       \
	X(cpu_overutilized_disable)                                                                \
	X(thermal_aware_enable)                                                                    \
	X(rt_aggressive_update_cpufreq_enable)

#define ALL_LIST                                                                                   \
	X(eas_mode)                                                                                \
	KNOB_LIST

#define INPUT_LIST                                                                                 \
	Y(INPUT_FROM_TEST_WITH_KNOB)                                                               \
	Y(INPUT_FROM_TEST_WITH_MODE)                                                               \
	Y(INPUT_FROM_USER_WITH_KNOB)                                                               \
	Y(INPUT_FROM_USER_WITH_MODE)                                                               \
	Y(INPUT_FROM_EAS_WITH_KNOB)                                                                \
	Y(INPUT_FROM_EAS_WITH_MODE)

/* the more the mode value is, the more the loading should be */
/* do not add new mode among all existed modes, they must be ordered consecutively */
/* should add new mode above (never below) all existed modes, without breaking the sequence */
#define MODE_LIST                                                                                  \
	Z(MODE_LIGHT)    /* must be 0 */                                                           \
	Z(MODE_DEFAULT)  /* must be 1 */

enum INPUT_TYPE {
	#define Y(type) type,
	INPUT_LIST
	#undef Y
	INPUT_SIZE
};

enum SCHED_MODE {
	#define Z(mode) mode,
	MODE_LIST
	#undef Z
	MODE_SIZE
};

enum RANGE {
	RANGE_MIN,
	RANGE_MAX,
	RANGE_SIZE
};

struct _knob {
	int range[RANGE_SIZE];
	int table[MODE_SIZE][MAX_NR_CPUS];
	int value[INPUT_SIZE][MAX_NR_CPUS];
};

#define X(knob)                                                                                    \
struct _knob knob##_log(void);                                                                     \
int knob##_get_with_key(int key);                                                                  \
void knob##_set_with_key(int key, int value, int input);                                           \
void knob##_unset_with_key(int key, int input);                                                    \
int knob##_get(void);                                                                              \
void knob##_set(int value, int input);                                                             \
void knob##_unset(int input);
ALL_LIST
#undef X

void init_sched_knob(void);
void set_sched_knob(int key, int mode, int input);

/* cpu_util_margin */
int cpu_util_margin_turn_point_util_get_with_key(unsigned int key);
int cpu_util_margin_high_scale_get_with_key(unsigned int key);
int cpu_util_margin_low_scale_get_with_key(unsigned int key);

#define MODE_SET_BY_IOCTL(mode) do {                                                            \
	int val = SCHED_DEADBEEF;                                                               \
												\
	if (easctl_copy_from_user(&val, (void *)arg, sizeof(int)))                              \
		return -1;                                                                      \
												\
	mode##_set(val, INPUT_FROM_USER_WITH_MODE);                                             \
} while(false)

#define MODE_UNSET_BY_IOCTL(mode) do {                                                          \
	int val = SCHED_DEADBEEF;                                                               \
												\
	if (easctl_copy_from_user(&val, (void *)arg, sizeof(int)))                              \
		return -1;                                                                      \
												\
	mode##_unset(INPUT_FROM_USER_WITH_MODE);                                                \
} while(false)

#define KNOB_SET_BY_IOCTL(knob) do {                                                            \
	int val = SCHED_DEADBEEF;                                                               \
												\
	if (easctl_copy_from_user(&val, (void *)arg, sizeof(int)))                              \
		return -1;                                                                      \
												\
	knob##_set(val, INPUT_FROM_USER_WITH_KNOB);                                             \
} while(false)

#define KNOB_UNSET_BY_IOCTL(knob) do {                                                          \
	int val = SCHED_DEADBEEF;                                                               \
												\
	if (easctl_copy_from_user(&val, (void *)arg, sizeof(int)))                              \
		return -1;                                                                      \
												\
	knob##_unset(INPUT_FROM_USER_WITH_KNOB);                                                \
} while(false)

#define KNOB_SET_BY_IOCTL_WITH_KEY(knob) do {                                                   \
	struct _pair pair = {                                                                   \
		.key = -1,                                                                      \
		.val = SCHED_DEADBEEF                                                           \
	};                                                                                      \
												\
	if (easctl_copy_from_user(&pair, (void *)arg, sizeof(struct _pair)))                    \
		return -1;                                                                      \
												\
	knob##_set_with_key(pair.key, pair.val, INPUT_FROM_USER_WITH_KNOB);                     \
} while(false)

#define KNOB_UNSET_BY_IOCTL_WITH_KEY(knob) do {                                                 \
	int key = -1;                                                                           \
												\
	if (easctl_copy_from_user(&key, (void *)arg, sizeof(int)))                              \
		return -1;                                                                      \
												\
	knob##_unset_with_key(key, INPUT_FROM_USER_WITH_KNOB);                                  \
} while(false)

#endif /* _SCHED_KNOB_CTRL_H */
