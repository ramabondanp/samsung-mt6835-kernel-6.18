/* SPDX-License-Identifier: GPL-2.0 */
/* Copyright (c) 2019 MediaTek Inc. */

#ifndef __ADAPTOR_CORE_AOV_UT_H__
#define __ADAPTOR_CORE_AOV_UT_H__

#include "adaptor-aov-imgsensor-header.h"
#include "adaptor-core.h"

int adaptor_core_aov_chk_sensor_mode_setting_ut(const struct subdrv_mode_struct *ap_sensor_mode_info,
	struct imgsensor_mode_struct *aov_mode_info);

int adaptor_core_aov_chk_sensor_init_setting_ut(const struct adaptor_ctx *pctx,
	struct aov_sensor_global_info *aov_sensor_info);

#endif //__ADAPTOR_CORE_AOV_UT_H__
