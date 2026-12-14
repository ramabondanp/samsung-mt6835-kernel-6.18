/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include "gps_dl_log.h"
#include "gps_dl_mnl_evt.h"
#include "gps_dl_time_tick.h"

static struct gps_dl_mnl_fix_event_statistic g_gps_mnl_fix_stat;

void gps_dl_mnl_fix_event_statistic_handle(enum gps_dl_mnl_fix_event_id evt_id, unsigned int data)
{
	unsigned long now = gps_dl_tick_get_ktime_ms();
	unsigned long duration = 0;
	unsigned long first_fixed_duration = 0;

	switch (evt_id) {
	case GPS_DL_MNL_FIX_START:
		g_gps_mnl_fix_stat.fix_start_time_ms = now;
		g_gps_mnl_fix_stat.fix_type = data;
		g_gps_mnl_fix_stat.hz2_cnt = 0;
		g_gps_mnl_fix_stat.hz2_start_time_ms = 0;
		g_gps_mnl_fix_stat.hz2_end_time_ms = 0;
		g_gps_mnl_fix_stat.first_fixed_time_ms = 0;
		g_gps_mnl_fix_stat.fix_end_time_ms = 0;
		GDL_LOGD("fix_str: type=%d", g_gps_mnl_fix_stat.fix_type);
		break;
	case GPS_DL_MNL_1ST_FIXED:
		g_gps_mnl_fix_stat.first_fixed_time_ms = now;
		if (!g_gps_mnl_fix_stat.fix_start_time_ms) {
			GDL_LOGW("1st_fix, no_fix_str");
			break;
		}
		GDL_LOGI("1st_fix, type=%d, ttff_ms=%lu",
			g_gps_mnl_fix_stat.fix_type, now - g_gps_mnl_fix_stat.fix_start_time_ms);
		break;
	case GPS_DL_MNL_FIX_END:
		g_gps_mnl_fix_stat.fix_end_time_ms = now;
		if (g_gps_mnl_fix_stat.fix_start_time_ms)
			duration = now - g_gps_mnl_fix_stat.fix_start_time_ms;
		if (g_gps_mnl_fix_stat.first_fixed_time_ms &&
			g_gps_mnl_fix_stat.fix_start_time_ms) {
			first_fixed_duration =
				g_gps_mnl_fix_stat.first_fixed_time_ms -
				g_gps_mnl_fix_stat.fix_start_time_ms;
		}
		GDL_LOGI("fix_end: type=%d, dur_ms=%lu, ttff_ms=%lu, 2hz_cnt=%d",
			g_gps_mnl_fix_stat.fix_type, duration,
			first_fixed_duration, g_gps_mnl_fix_stat.hz2_cnt);
		break;
	case GPS_DL_MNL_2HZ_START:
		g_gps_mnl_fix_stat.hz2_start_time_ms = now;
		g_gps_mnl_fix_stat.hz2_cnt++;
		GDL_LOGD("2hz_str");
		break;
	case GPS_DL_MNL_2HZ_END:
		g_gps_mnl_fix_stat.hz2_end_time_ms = now;
		GDL_LOGD("2hz_end");
		break;
	default:
		break;
	}
}
