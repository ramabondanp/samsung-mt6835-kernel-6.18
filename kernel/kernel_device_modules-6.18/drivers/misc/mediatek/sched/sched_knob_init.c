// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <linux/sched.h>

#include "sched_knob_init.h"
#include "sugov/cpufreq.h"

#define DEADBEEF SCHED_DEADBEEF

#define X(knob)                                                                                 \
												\
static struct _knob knob;                                                                       \
												\
struct _knob default_##knob##_get(void)                                                         \
{                                                                                               \
	return knob;                                                                            \
}                                                                                               \
												\
void default_##knob##_set(int min, int max,                                                     \
		int mode_default_value_num, int mode_default_value_list[],                      \
		int mode_light_value_num, int mode_light_value_list[])                          \
{                                                                                               \
	if (mode_default_value_num > MAX_NR_CPUS || mode_light_value_num > MAX_NR_CPUS)         \
		return;                                                                         \
												\
	knob.range[RANGE_MIN] = min;                                                            \
	knob.range[RANGE_MAX] = max;                                                            \
												\
	for (int value_idx = 0; value_idx < mode_default_value_num; value_idx++)                \
		knob.table[MODE_DEFAULT][value_idx] = mode_default_value_list[value_idx];       \
												\
	for (int value_idx = 0; value_idx < mode_light_value_num; value_idx++)                  \
		knob.table[MODE_LIGHT][value_idx] = mode_light_value_list[value_idx];           \
												\
	for (int value_idx = 0; value_idx < MAX_NR_CPUS; value_idx++)                           \
		knob.value[INPUT_FROM_EAS_WITH_MODE][value_idx]                                 \
			= knob.table[MODE_DEFAULT][value_idx];                                  \
}                                                                                               \
												\
void default_##knob##_init(void)                                                                \
{                                                                                               \
	for (int range_idx = 0; range_idx < RANGE_SIZE; range_idx++)                            \
		knob.range[range_idx] = SCHED_DEADBEEF;                                         \
												\
	for (int mode_idx = 0; mode_idx < MODE_SIZE; mode_idx++) {                              \
		for (int value_idx = 0; value_idx < MAX_NR_CPUS; value_idx++)                   \
			knob.table[mode_idx][value_idx] = SCHED_DEADBEEF;                       \
	}                                                                                       \
												\
	for (int mode_idx = 0; mode_idx < MODE_SIZE; mode_idx++) {                              \
		for (int value_idx = 0; value_idx < MAX_NR_CPUS; value_idx++)                   \
			knob.table[mode_idx][value_idx] = SCHED_DEADBEEF;                       \
	}                                                                                       \
												\
	for (int input_idx = 0; input_idx < INPUT_SIZE; input_idx++) {                          \
		for (int value_idx = 0; value_idx < MAX_NR_CPUS; value_idx++)                   \
			knob.value[input_idx][value_idx] = SCHED_DEADBEEF;                      \
	}                                                                                       \
}
ALL_LIST
#undef X

static void default_knob_init(int PER_GEAR, int CINC_MIN, int CINC_MAX)
{
	default_eas_mode_set(SCHED_DEADBEEF, SCHED_DEADBEEF,
		SYS_WIDE,	(int[]){	MODE_DEFAULT},
		SYS_WIDE,	(int[]){	MODE_DEFAULT});
	default_core_base_per_cluster_support_set(SCHED_DEADBEEF, SCHED_DEADBEEF,
		PER_GEAR,	(int[]){	false,     false,     false},
		PER_GEAR,	(int[]){	false,     false,     false});
	default_core_base_enable_set(SCHED_DEADBEEF, SCHED_DEADBEEF,
		SYS_WIDE,	(int[]){	false},
		SYS_WIDE,	(int[]){	false});
	default_util_est_boost_enable_set(SCHED_DEADBEEF, SCHED_DEADBEEF,
		SYS_WIDE,	(int[]){	false},
		SYS_WIDE,	(int[]){	false});
	default_runnable_boost_enable_set(SCHED_DEADBEEF, SCHED_DEADBEEF,
		SYS_WIDE,	(int[]){	false},
		SYS_WIDE,	(int[]){	false});
	default_cpu_util_ignore_dl_server_bw_enable_set(SCHED_DEADBEEF, SCHED_DEADBEEF,
		SYS_WIDE,	(int[]){	false},
		SYS_WIDE,	(int[]){	false});
	default_cpu_util_margin_turn_point_freq_set(FREQ_MIN, FREQ_MAX,
		PER_CORE,	(int[]){	DONT_TRN, DONT_TRN, DONT_TRN, DONT_TRN,
						DONT_TRN, DONT_TRN, DONT_TRN, DONT_TRN},
		PER_CORE,	(int[]){	DONT_TRN, DONT_TRN, DONT_TRN, DONT_TRN,
						DONT_TRN, DONT_TRN, DONT_TRN, DONT_TRN});
	default_cpu_util_margin_high_set(-2000, 99,
		PER_CORE,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF,
						DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF},
		PER_CORE,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF,
						DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF});
	default_cpu_util_margin_low_set(-2000, 99,
		PER_CORE,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF,
						DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF},
		PER_CORE,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF,
						DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF});
	default_shortcut_compress_rate_set(SCHED_DEADBEEF, SCHED_DEADBEEF,
		PER_GEAR,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF},
		PER_GEAR,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF});
	default_shortcut_compress_cpu_util_ceiling_set(SCHED_DEADBEEF, SCHED_DEADBEEF,
		PER_GEAR,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF},
		PER_GEAR,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF});
	default_shortcut_compress_tsk_util_ceiling_set(SCHED_DEADBEEF, SCHED_DEADBEEF,
		PER_GEAR,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF},
		PER_GEAR,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF});
	default_shortcut_gather_margin_set(SCHED_DEADBEEF, SCHED_DEADBEEF,
		SYS_WIDE,	(int[]){	GTHR_MIN},
		SYS_WIDE,	(int[]){	GTHR_MIN});
	default_rt_non_idle_preempt_enable_set(SCHED_DEADBEEF, SCHED_DEADBEEF,
		SYS_WIDE,	(int[]){	false},
		SYS_WIDE,	(int[]){	false});
	default_sugov_ignore_idle_cpu_util_enable_set(SCHED_DEADBEEF, SCHED_DEADBEEF,
		SYS_WIDE,	(int[]){	false},
		SYS_WIDE,	(int[]){	false});
	default_core_tf_high_set(SCHED_DEADBEEF, SCHED_DEADBEEF,
		PER_CORE,	(int[]){	FREQ_MAX, FREQ_MAX, FREQ_MAX, FREQ_MAX,
						FREQ_MAX, FREQ_MAX, FREQ_MAX, FREQ_MAX},
		PER_CORE,	(int[]){	FREQ_MAX, FREQ_MAX, FREQ_MAX, FREQ_MAX,
						FREQ_MAX, FREQ_MAX, FREQ_MAX, FREQ_MAX});
	default_core_tf_low_set(SCHED_DEADBEEF, SCHED_DEADBEEF,
		PER_CORE,	(int[]){	FREQ_MIN, FREQ_MIN, FREQ_MIN, FREQ_MIN,
						FREQ_MIN, FREQ_MIN, FREQ_MIN, FREQ_MIN},
		PER_CORE,	(int[]){	FREQ_MIN, FREQ_MIN, FREQ_MIN, FREQ_MIN,
						FREQ_MIN, FREQ_MIN, FREQ_MIN, FREQ_MIN});
	default_rotat_enable_set(SCHED_DEADBEEF, SCHED_DEADBEEF,
		SYS_WIDE,	(int[]){	true},
		SYS_WIDE,	(int[]){	true});
	default_cpu_overutilized_disable_set(SCHED_DEADBEEF, SCHED_DEADBEEF,
		SYS_WIDE,	(int[]){	false},
		SYS_WIDE,	(int[]){	false});
	default_thermal_aware_enable_set(0, 7,
		SYS_WIDE,	(int[]){	7},
		SYS_WIDE,	(int[]){	7});
	default_rt_aggressive_update_cpufreq_enable_set(SCHED_DEADBEEF, SCHED_DEADBEEF,
		SYS_WIDE,	(int[]){	false},
		SYS_WIDE,	(int[]){	false});
}

void version_knob_init(enum _sched_version sched_ctrl)
{
	int PER_GEAR = get_nr_gears();
	int CORES[MAX_NR_GEARS];
	int CINC_MIN = 0;  /* default min core num for any cluster */
	int CINC_MAX = -1; /* default max core num for any cluster */

	for (int cluster_idx = 0; cluster_idx < PER_GEAR; cluster_idx++) {
		CORES[cluster_idx] = cpumask_weight(get_gear_cpumask(cluster_idx));

		if (CORES[cluster_idx] > CINC_MAX)
			CINC_MAX = CORES[cluster_idx];
	}

	default_knob_init(PER_GEAR, CINC_MIN, CINC_MAX);

	switch(sched_ctrl) {
	case EAS_5_5:
		break;

	case EAS_5_5_1:
		break;

	case EAS_6_1:
		default_sugov_ignore_idle_cpu_util_enable_set(false, true,
			SYS_WIDE,	(int[]){	false},
			SYS_WIDE,	(int[]){	true });
		break;

	case EAS_6_5:
		default_runnable_boost_enable_set(false, true,
			SYS_WIDE,	(int[]){	true },
			SYS_WIDE,	(int[]){	false});
		default_cpu_util_margin_turn_point_freq_set(FREQ_MIN, FREQ_MAX,
			PER_CORE,	(int[]){	DONT_TRN, DONT_TRN, DONT_TRN, DONT_TRN,
							DONT_TRN, DONT_TRN, DONT_TRN, DONT_TRN},
			PER_CORE,	(int[]){	FREQ_TRN, FREQ_TRN, FREQ_TRN, FREQ_TRN,
							FREQ_TRN, FREQ_TRN, FREQ_TRN, FREQ_TRN});
		default_cpu_util_margin_high_set(-2000, 99,
			PER_CORE,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF,
							DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF},
			PER_CORE,	(int[]){	ZERO_MGN, ZERO_MGN, ZERO_MGN, ZERO_MGN,
							ZERO_MGN, ZERO_MGN, ZERO_MGN, ZERO_MGN});
		default_cpu_util_margin_low_set(-2000, 99,
			PER_CORE,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF,
							DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF},
			PER_CORE,	(int[]){	ZERO_MGN, ZERO_MGN, ZERO_MGN, ZERO_MGN,
							ZERO_MGN, ZERO_MGN, ZERO_MGN, ZERO_MGN});
		default_sugov_ignore_idle_cpu_util_enable_set(false, true,
			SYS_WIDE,	(int[]){	false},
			SYS_WIDE,	(int[]){	true });
		break;

	case EAS_6_12:
		default_eas_mode_set(0, 1,
			SYS_WIDE,	(int[]){	MODE_DEFAULT},
			SYS_WIDE,	(int[]){	MODE_LIGHT  });
		default_core_base_per_cluster_support_set(false, true,           /* swrgo tmp use */
			PER_GEAR,	(int[]){	true,     true,     false},
			PER_GEAR,	(int[]){	true,     true,     false});
		default_core_base_enable_set(false, true,                        /* swrgo tmp use */
			SYS_WIDE,	(int[]){	false},
			SYS_WIDE,	(int[]){	false});
		default_util_est_boost_enable_set(false, true,
			SYS_WIDE,	(int[]){	true },
			SYS_WIDE,	(int[]){	false});
		default_runnable_boost_enable_set(false, true,
			SYS_WIDE,	(int[]){	true },
			SYS_WIDE,	(int[]){	false});
		default_cpu_util_ignore_dl_server_bw_enable_set(false, true,
			SYS_WIDE,	(int[]){	false},
			SYS_WIDE,	(int[]){	true });
		default_cpu_util_margin_turn_point_freq_set(FREQ_MIN, FREQ_MAX,
			PER_CORE,	(int[]){	DONT_TRN, DONT_TRN, DONT_TRN, DONT_TRN,
							DONT_TRN, DONT_TRN, DONT_TRN, DONT_TRN},
			PER_CORE,	(int[]){	FREQ_TRN, FREQ_TRN, FREQ_TRN, FREQ_TRN,
							FREQ_TRN, FREQ_TRN, FREQ_TRN, FREQ_TRN});
		default_cpu_util_margin_high_set(-2000, 99,
			PER_CORE,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF,
							DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF},
			PER_CORE,	(int[]){	ZERO_MGN, ZERO_MGN, ZERO_MGN, ZERO_MGN,
							ZERO_MGN, ZERO_MGN, ZERO_MGN, ZERO_MGN});
		default_cpu_util_margin_low_set(-2000, 99,
			PER_CORE,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF,
							DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF},
			PER_CORE,	(int[]){	ZERO_MGN, ZERO_MGN, ZERO_MGN, ZERO_MGN,
							ZERO_MGN, ZERO_MGN, ZERO_MGN, ZERO_MGN});
		default_shortcut_compress_rate_set(CINC_MIN, CINC_MAX,
			PER_GEAR,	(int[]){	CORES[0], CORES[1], CORES[2]},
			PER_GEAR,	(int[]){	CORES[0], CORES[1], CORES[2]});
		default_shortcut_compress_cpu_util_ceiling_set(UTIL_MIN, UTIL_MAX,
			PER_GEAR,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF},
			PER_GEAR,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF});
		default_shortcut_compress_tsk_util_ceiling_set(UTIL_MIN, UTIL_MAX,
			PER_GEAR,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF},
			PER_GEAR,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF});
		default_rt_non_idle_preempt_enable_set(false, true,
			SYS_WIDE,	(int[]){	false},
			SYS_WIDE,	(int[]){	false});
		default_sugov_ignore_idle_cpu_util_enable_set(false, true,
			SYS_WIDE,	(int[]){	false},
			SYS_WIDE,	(int[]){	true });
		default_core_tf_high_set(FREQ_MIN, FREQ_MAX,                     /* swrgo tmp use */
			PER_CORE,	(int[]){	FREQ_MAX, FREQ_MAX, FREQ_MAX, FREQ_MAX,
							FREQ_MAX, FREQ_MAX, FREQ_MAX, FREQ_MAX},
			PER_CORE,	(int[]){	FREQ_MAX, FREQ_MAX, FREQ_MAX, FREQ_MAX,
							FREQ_MAX, FREQ_MAX, FREQ_MAX, FREQ_MAX});
		default_core_tf_low_set(FREQ_MIN, FREQ_MAX,                      /* swrgo tmp use */
			PER_CORE,	(int[]){	FREQ_MIN, FREQ_MIN, FREQ_MIN, FREQ_MIN,
							FREQ_MIN, FREQ_MIN, FREQ_MIN, FREQ_MIN},
			PER_CORE,	(int[]){	FREQ_MIN, FREQ_MIN, FREQ_MIN, FREQ_MIN,
							FREQ_MIN, FREQ_MIN, FREQ_MIN, FREQ_MIN});
		default_rotat_enable_set(false, true,
			SYS_WIDE,	(int[]){	true },
			SYS_WIDE,	(int[]){	false});
		default_cpu_overutilized_disable_set(false, true,
			SYS_WIDE,	(int[]){	false},
			SYS_WIDE,	(int[]){	false});
		default_thermal_aware_enable_set(0, 7,
			SYS_WIDE,	(int[]){	1},
			SYS_WIDE,	(int[]){	0});
		default_rt_aggressive_update_cpufreq_enable_set(false, true,
			SYS_WIDE,	(int[]){	true },
			SYS_WIDE,	(int[]){	false});
		break;

	case EAS_6_18:
		default_eas_mode_set(0, 1,
			SYS_WIDE,	(int[]){	MODE_DEFAULT},
			SYS_WIDE,	(int[]){	MODE_LIGHT  });
		default_core_base_per_cluster_support_set(false, true,
			PER_GEAR,	(int[]){	true,     true,     false},
			PER_GEAR,	(int[]){	true,     true,     false});
		default_core_base_enable_set(false, true,
			SYS_WIDE,	(int[]){	false},
			SYS_WIDE,	(int[]){	false});
		default_util_est_boost_enable_set(false, true,
			SYS_WIDE,	(int[]){	true },
			SYS_WIDE,	(int[]){	false});
		default_runnable_boost_enable_set(false, true,
			SYS_WIDE,	(int[]){	true },
			SYS_WIDE,	(int[]){	false});
		default_cpu_util_ignore_dl_server_bw_enable_set(false, true,
			SYS_WIDE,	(int[]){	true },
			SYS_WIDE,	(int[]){	true });
		default_cpu_util_margin_turn_point_freq_set(FREQ_MIN, FREQ_MAX,
			PER_CORE,	(int[]){	DONT_TRN, DONT_TRN, DONT_TRN, DONT_TRN,
							DONT_TRN, DONT_TRN, DONT_TRN, DONT_TRN},
			PER_CORE,	(int[]){	FREQ_TRN, FREQ_TRN, FREQ_TRN, FREQ_TRN,
							FREQ_TRN, FREQ_TRN, FREQ_TRN, FREQ_TRN});
		default_cpu_util_margin_high_set(-2000, 99,
			PER_CORE,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF,
							DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF},
			PER_CORE,	(int[]){	ZERO_MGN, ZERO_MGN, ZERO_MGN, ZERO_MGN,
							ZERO_MGN, ZERO_MGN, ZERO_MGN, ZERO_MGN});
		default_cpu_util_margin_low_set(-2000, 99,
			PER_CORE,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF,
							DEADBEEF, DEADBEEF, DEADBEEF, DEADBEEF},
			PER_CORE,	(int[]){	ZERO_MGN, ZERO_MGN, ZERO_MGN, ZERO_MGN,
							ZERO_MGN, ZERO_MGN, ZERO_MGN, ZERO_MGN});
		default_shortcut_compress_rate_set(CINC_MIN, CINC_MAX,
			PER_GEAR,	(int[]){	CORES[0], CORES[1], CORES[2]},
			PER_GEAR,	(int[]){	CORES[0], CORES[1], CORES[2]});
		default_shortcut_compress_cpu_util_ceiling_set(UTIL_MIN, UTIL_MAX,
			PER_GEAR,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF},
			PER_GEAR,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF});
		default_shortcut_compress_tsk_util_ceiling_set(UTIL_MIN, UTIL_MAX,
			PER_GEAR,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF},
			PER_GEAR,	(int[]){	DEADBEEF, DEADBEEF, DEADBEEF});
		default_shortcut_gather_margin_set(GTHR_MIN, GTHR_MAX,
			SYS_WIDE,	(int[]){	GTHR_DFT},
			SYS_WIDE,	(int[]){	GTHR_DFT});
		default_rt_non_idle_preempt_enable_set(false, true,
			SYS_WIDE,	(int[]){	false},
			SYS_WIDE,	(int[]){	false});
		default_sugov_ignore_idle_cpu_util_enable_set(false, true,
			SYS_WIDE,	(int[]){	false},
			SYS_WIDE,	(int[]){	true });
		default_core_tf_high_set(FREQ_MIN, FREQ_MAX,
			PER_CORE,	(int[]){	FREQ_MAX, FREQ_MAX, FREQ_MAX, FREQ_MAX,
							FREQ_MAX, FREQ_MAX, FREQ_MAX, FREQ_MAX},
			PER_CORE,	(int[]){	FREQ_MAX, FREQ_MAX, FREQ_MAX, FREQ_MAX,
							FREQ_MAX, FREQ_MAX, FREQ_MAX, FREQ_MAX});
		default_core_tf_low_set(FREQ_MIN, FREQ_MAX,
			PER_CORE,	(int[]){	FREQ_MIN, FREQ_MIN, FREQ_MIN, FREQ_MIN,
							FREQ_MIN, FREQ_MIN, FREQ_MIN, FREQ_MIN},
			PER_CORE,	(int[]){	FREQ_MIN, FREQ_MIN, FREQ_MIN, FREQ_MIN,
							FREQ_MIN, FREQ_MIN, FREQ_MIN, FREQ_MIN});
		default_rotat_enable_set(false, true,
			SYS_WIDE,	(int[]){	true },
			SYS_WIDE,	(int[]){	false});
		default_cpu_overutilized_disable_set(false, true,
			SYS_WIDE,	(int[]){	false},
			SYS_WIDE,	(int[]){	false});
		default_thermal_aware_enable_set(0, 7,
			SYS_WIDE,	(int[]){	1},
			SYS_WIDE,	(int[]){	0});
		default_rt_aggressive_update_cpufreq_enable_set(false, true,
			SYS_WIDE,	(int[]){	true },
			SYS_WIDE,	(int[]){	false});
		break;


	/* default: */
		/* do not handle the default case for compiler to check unhandled sched version */
		/* chips not marked with sched version have been handled by default_knob_init() */
	}

#if !IS_ENABLED(CONFIG_MTK_GEARLESS_SUPPORT)
	if (legacy_api_support_get()) {
		default_cpu_util_margin_turn_point_freq_set(FREQ_MIN, FREQ_MAX,
			PER_CORE,	(int[]){	FREQ_TRN, FREQ_TRN, FREQ_TRN, FREQ_TRN,
							FREQ_TRN, FREQ_TRN, FREQ_TRN, FREQ_TRN},
			PER_CORE,	(int[]){	FREQ_TRN, FREQ_TRN, FREQ_TRN, FREQ_TRN,
							FREQ_TRN, FREQ_TRN, FREQ_TRN, FREQ_TRN});
		default_cpu_util_margin_high_set(-2000, 99,
			PER_CORE,	(int[]){	UTIL_MGN, UTIL_MGN, UTIL_MGN, UTIL_MGN,
							UTIL_MGN, UTIL_MGN, UTIL_MGN, UTIL_MGN},
			PER_CORE,	(int[]){	UTIL_MGN, UTIL_MGN, UTIL_MGN, UTIL_MGN,
							UTIL_MGN, UTIL_MGN, UTIL_MGN, UTIL_MGN});
		default_cpu_util_margin_low_set(-2000, 99,
			PER_CORE,	(int[]){	UTIL_MGN, UTIL_MGN, UTIL_MGN, UTIL_MGN,
							UTIL_MGN, UTIL_MGN, UTIL_MGN, UTIL_MGN},
			PER_CORE,	(int[]){	UTIL_MGN, UTIL_MGN, UTIL_MGN, UTIL_MGN,
							UTIL_MGN, UTIL_MGN, UTIL_MGN, UTIL_MGN});
	}
#endif // CONFIG_MTK_GEARLESS_SUPPORT
}
