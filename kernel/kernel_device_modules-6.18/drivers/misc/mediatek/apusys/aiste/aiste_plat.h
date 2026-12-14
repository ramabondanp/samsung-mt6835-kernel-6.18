/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __AISTE_PLAT_H__
#define __AISTE_PLAT_H__

#include <linux/types.h>
#include <linux/kernel.h>

#define AISTE_COMMON_PERF_LEVEL_BEGIN   0
#define AISTE_COMMON_PERF_LEVEL_END     100
#define AISTE_PLATFORM_PERF_LEVEL_BEGIN 3

enum {
	AISTE_INIT = AISTE_COMMON_PERF_LEVEL_BEGIN,
	AISTE_OFF,
	AISTE_Power_Saving,
	AISTE_MAX = AISTE_COMMON_PERF_LEVEL_END,
};

struct CpuBoostConfig {
	int threshold;
	int uclamp_min;
	int uclamp_max;
};

struct DdrBoostConfig {
	int threshold;
	int performance_level;
};

struct aiste_plat_data {
	char *plat_name;
	const struct CpuBoostConfig *cpu_boost_configs;
	const struct DdrBoostConfig *ddr_boost_configs;
	size_t num_cpu_boost_configs;
	size_t num_ddr_boost_configs;
	void (*plat_smc_set)(int);
};

extern const struct aiste_plat_data mt6993_aiste_plat_data;
extern const struct aiste_plat_data mt6995_aiste_plat_data;

extern const struct aiste_plat_data *aiste_data;

#endif /* __AISTE_PLAT_H__ */
