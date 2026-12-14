/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __GED_PLATFORM_COMMON_H__
#define __GED_PLATFORM_COMMON_H__

#include <linux/types.h>
#include "ged_log.h"


struct ged_core_mask_info {
	unsigned int num;
	unsigned int mask;
};

/**************************************************
 * DVFS PLATFORM DEFINE
 **************************************************/
enum PLAT_PARAM_DEBUG_TYPE {
	PLAT_PARAM_DEBUG_TRACE,
	PLAT_PARAM_DEBUG_LOG,
	PLAT_PARAM_DEBUG_NUM,
};

enum PLAT_PARAM_SRC {
	PLAT_PARAM_SRC_DEFUALT,
	PLAT_PARAM_SRC_CMD,
	PLAT_PARAM_SRC_NUM,
};

enum PLAT_PARAM_TYPE {
	PLAT_PARAM_TUNING_LB_MARGIN,
	PLAT_PARAM_TUNING_LB_STEP,
	PLAT_PARAM_TUNING_LB_STRIDE,
	PLAT_PARAM_TUNING_LB_WINDOW,
	PLAT_PARAM_TUNING_FB_REAL_PCT,
	PLAT_PARAM_TUNING_CUSTOM,
	PLAT_PARAM_TUNING_TYPE_NUM,
};

enum PLAT_PARAM_INIT_SCOPE {
	PLAT_PARAM_INIT_NONE,
	PLAT_PARAM_INIT_COMMON,
	PLAT_PARAM_INIT_PLATFORM,
	PLAT_PARAM_INIT_SCOPE_NUM,
};


#endif // __GED_PLATFORM_COMMON__

