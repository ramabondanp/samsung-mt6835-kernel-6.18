/* SPDX-License-Identifier: GPL-2.0 */
/* Copyright (c) 2019 MediaTek Inc. */

#ifndef __ADAPTOR_CORE_AOV_H__
#define __ADAPTOR_CORE_AOV_H__

#include "adaptor-aov-imgsensor-header.h"
#include "adaptor.h"

#define MAX_ADAPTOR_CORE_SUPPORT_SENSOR_NUM 10



int adaptor_core_aov_init(void);

int adaptor_core_aov_register_sensor_ctx(struct adaptor_ctx *ctx);

int adaptor_core_aov_get_aov_info_from_ap(struct aov_sensors_info *info);


#endif //__ADAPTOR_CORE_AOV_H__
