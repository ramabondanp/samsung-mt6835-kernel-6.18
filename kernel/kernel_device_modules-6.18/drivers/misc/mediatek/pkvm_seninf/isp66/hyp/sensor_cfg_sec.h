/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __SENSOR_CFG_SEC_H__
#define __SENSOR_CFG_SEC_H__

#include "secure_port.h"
#include "seninf_drv_csi_info.h"

enum Custom_cfg_secure sensor_cfg_sec_from_seninf(enum Seninf_async_enum seninf);

int sensor_cfg_multi_sec_port_front(enum Custom_cfg_csi_port secure_port);
int sensor_cfg_multi_sec_port_rear(enum Custom_cfg_csi_port secure_port);
int sensor_cfg_single_sec_port(enum Custom_cfg_csi_port secure_port);

#endif
