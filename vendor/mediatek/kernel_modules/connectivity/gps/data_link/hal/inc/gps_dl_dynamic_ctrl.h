/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __GPS_DL_DYNAMIC_CTRL_H__
#define __GPS_DL_DYNAMIC_CTRL_H__

#include "gps_dl_mnl_evt.h"

enum gps_dl_dynamic_ctrl_event_id {
	GPS_DL_DYNAMIC_CTRL_MCU_PRE_ON          = 0,
	GPS_DL_DYNAMIC_CTRL_MCU_POST_ON         = 1,
	GPS_DL_DYNAMIC_CTRL_MCU_PRE_OFF         = 2,
	GPS_DL_DYNAMIC_CTRL_MCU_POST_OFF        = 3,

	GPS_DL_DYNAMIC_CTRL_MNLD_START_WORKING  = 4,
	GPS_DL_DYNAMIC_CTRL_MNLD_STOP_WORKING   = 5,
	GPS_DL_DYNAMIC_CTRL_FIX_START_DEF       = 6,
	GPS_DL_DYNAMIC_CTRL_FIX_START_HOT       = 7,

	GPS_DL_DYNAMIC_CTRL_1ST_FIXED           = 8,
	GPS_DL_DYNAMIC_CTRL_FIX_END             = 9,
	GPS_DL_DYNAMIC_CTRL_2HZ_START           = 10,
	GPS_DL_DYNAMIC_CTRL_2HZ_END             = 11,

	GPS_DL_DYNAMIC_CTRL_TIMEOUT             = 12,
	GPS_DL_DYNAMIC_CTRL_EVENT_NUM           = 13
};

void gps_dl_dynamic_ctrl_init(void);
void gps_dl_dynamic_ctrl_event_handle(enum gps_dl_dynamic_ctrl_event_id event);

void gps_dl_dynamic_ctrl_test_set_dvfs_req_up_val(unsigned int up_val);
void gps_dl_dynamic_ctrl_test_set_dvfs_req_down_val(unsigned int down_val);
void gps_dl_dynamic_ctrl_test_set_ignore_evt_mask(unsigned int mask);

#endif /* __GPS_DL_DYNAMIC_CTRL_H__ */
