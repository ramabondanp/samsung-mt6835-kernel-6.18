/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __GPS_DL_MNL_EVT_H__
#define __GPS_DL_MNL_EVT_H__

enum gps_dl_mnl_fix_event_id {
	GPS_DL_MNL_FIX_START,
	GPS_DL_MNL_1ST_FIXED,
	GPS_DL_MNL_FIX_END,
	GPS_DL_MNL_2HZ_START,
	GPS_DL_MNL_2HZ_END,
	GPS_DL_MNL_FIX_EVT_NUM
};

struct gps_dl_mnl_fix_event_statistic {
	unsigned long fix_start_time_ms;
	unsigned long first_fixed_time_ms;
	unsigned long fix_end_time_ms;
	unsigned long hz2_start_time_ms;
	unsigned long hz2_end_time_ms;
	int fix_type; /* 0:hot, 1:non-hot */
	unsigned int hz2_cnt;
};

void gps_dl_mnl_fix_event_statistic_handle(enum gps_dl_mnl_fix_event_id evt_id, unsigned int data);

#endif /* __GPS_DL_MNL_EVT_H__ */
