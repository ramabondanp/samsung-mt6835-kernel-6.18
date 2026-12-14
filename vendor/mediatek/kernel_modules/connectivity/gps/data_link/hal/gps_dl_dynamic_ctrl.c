/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include <linux/version.h>

#include "gps_dl_config.h"
#include "gps_dl_log.h"
#include "gps_dl_osal.h"
#include "gps_dl_dynamic_ctrl.h"
#include "gps_dl_time_tick.h"
#include "gps_dl_linux_plat_drv.h"
#if GPS_DL_HAS_MCUDL
#include "gps_mcudl_ylink.h"
#endif

#define GPS_DVFS_HTTFF_BIT      0
#define GPS_DVFS_2HZ_BIT        1
#define GPS_DVFS_TIMER_MS       3000
#define GPS_DVFS_INTERVAL_MS_LIMIT1 6000

/* DDR 4266 on dvfsrc_freq_opp7 */
#define GPS_DVFS_REQ_UP_VAL     31072
#define GPS_DVFS_REQ_DOWN_VAL   0
#define GPS_DVFS_REQ_UNIT       "MBps"

struct gps_dl_dynamic_ctrl_ctx {
	struct gps_dl_osal_timer timer;
	unsigned long last_speed_up_time;
	unsigned long speed_up_start_time;
	unsigned long speed_up_total_duration_ms;
	unsigned int speed_up_cnt;
	unsigned int status_mask;
	unsigned int ignore_evt_mask;
	unsigned int req_up_val;
	unsigned int req_down_val;
	unsigned int test_req_up_val;
	bool timer_setup_done;
	bool is_speed_up;
	bool mcu_is_on;
};

static struct gps_dl_dynamic_ctrl_ctx g_gps_dynamic_ctrl_ctx;

static void gps_dl_dynamic_ctrl_speed_up(void)
{
	int ret = 0;
	int plat_ret = 0;
	unsigned int req_val = g_gps_dynamic_ctrl_ctx.req_up_val;
	unsigned int dts_val = gps_dl_plat_get_opp_bw();
	const char *source = "def";

	if (g_gps_dynamic_ctrl_ctx.is_speed_up)
		return;

	if (g_gps_dynamic_ctrl_ctx.test_req_up_val > 0) {
		req_val = g_gps_dynamic_ctrl_ctx.test_req_up_val;
		source = "tst";
	} else if (dts_val > 0) {
		req_val = dts_val;
		source = "dts";
	}

	ret = gps_dl_plat_dvfsrc_request(req_val, &plat_ret);
	g_gps_dynamic_ctrl_ctx.speed_up_cnt++;
	g_gps_dynamic_ctrl_ctx.is_speed_up = true;
	g_gps_dynamic_ctrl_ctx.speed_up_start_time = gps_dl_tick_get_ktime_ms();
	GDL_LOGI("up: cnt=%u, req=%u(%s), by=%s, ret=%d(%d)",
		g_gps_dynamic_ctrl_ctx.speed_up_cnt,
		req_val, GPS_DVFS_REQ_UNIT, source, ret, plat_ret);
}

static void gps_dl_dynamic_ctrl_speed_down(void)
{
	unsigned int duration;
	int ret = 0;
	int plat_ret = 0;
	unsigned int req_val = g_gps_dynamic_ctrl_ctx.req_down_val;

	if (!g_gps_dynamic_ctrl_ctx.is_speed_up)
		return;

	ret = gps_dl_plat_dvfsrc_request(req_val, &plat_ret);
	g_gps_dynamic_ctrl_ctx.is_speed_up = false;
	duration = gps_dl_tick_get_ktime_ms() - g_gps_dynamic_ctrl_ctx.speed_up_start_time;
	g_gps_dynamic_ctrl_ctx.speed_up_total_duration_ms += duration;
	GDL_LOGI("down: cnt=%u, req=%u(%s), ret=%d(%d), d_ms=%u,%lu",
		g_gps_dynamic_ctrl_ctx.speed_up_cnt,
		req_val, GPS_DVFS_REQ_UNIT, ret, plat_ret,
		duration, g_gps_dynamic_ctrl_ctx.speed_up_total_duration_ms);
}

static void gps_dl_dynamic_ctrl_timeout_handler_inner(void)
{
#if GPS_DL_HAS_MCUDL
	gps_mcudl_ylink_event_send(GPS_MDLY_NORMAL, GPS_MCUDL_YLINK_EVT_ID_DYNAMIC_CTRL_TIMEOUT);
#endif
}

#if (LINUX_VERSION_CODE >= KERNEL_VERSION(4, 15, 0))
static void gps_dl_dynamic_ctrl_timer_handler(struct timer_list *t)
{
	gps_dl_dynamic_ctrl_timeout_handler_inner();
}
#else
static void gps_dl_dynamic_ctrl_timer_handler(unsigned long data)
{
	gps_dl_dynamic_ctrl_timeout_handler_inner();
}
#endif

void gps_dl_dynamic_ctrl_init(void)
{
	g_gps_dynamic_ctrl_ctx.status_mask = 0;
	g_gps_dynamic_ctrl_ctx.is_speed_up = false;
	g_gps_dynamic_ctrl_ctx.last_speed_up_time = 0;
	g_gps_dynamic_ctrl_ctx.mcu_is_on = false;
	g_gps_dynamic_ctrl_ctx.req_up_val = GPS_DVFS_REQ_UP_VAL;
	g_gps_dynamic_ctrl_ctx.req_down_val = GPS_DVFS_REQ_DOWN_VAL;
	g_gps_dynamic_ctrl_ctx.test_req_up_val = 0;
	g_gps_dynamic_ctrl_ctx.ignore_evt_mask = 0;

	g_gps_dynamic_ctrl_ctx.timer.timeoutHandler = gps_dl_dynamic_ctrl_timer_handler;
	g_gps_dynamic_ctrl_ctx.timer.timeroutHandlerData = 0;
	gps_dl_osal_timer_create(&g_gps_dynamic_ctrl_ctx.timer);
	g_gps_dynamic_ctrl_ctx.timer_setup_done = true;
}

static const char * const gps_dynamic_ctrl_evt_to_name[] = {
	[GPS_DL_DYNAMIC_CTRL_MCU_PRE_ON]         = "MCU_ON0",
	[GPS_DL_DYNAMIC_CTRL_MCU_POST_ON]        = "MCU_ON1",
	[GPS_DL_DYNAMIC_CTRL_MCU_PRE_OFF]        = "MCU_OF0",
	[GPS_DL_DYNAMIC_CTRL_MCU_POST_OFF]       = "MCU_OF1",

	[GPS_DL_DYNAMIC_CTRL_MNLD_START_WORKING] = "MNLD_SR",
	[GPS_DL_DYNAMIC_CTRL_MNLD_STOP_WORKING]  = "MNLD_SP",
	[GPS_DL_DYNAMIC_CTRL_FIX_START_DEF]      = "FIX_ST0",
	[GPS_DL_DYNAMIC_CTRL_FIX_START_HOT]      = "FIX_ST1",

	[GPS_DL_DYNAMIC_CTRL_1ST_FIXED]          = "1ST_FIX",
	[GPS_DL_DYNAMIC_CTRL_FIX_END]            = "FIX_END",
	[GPS_DL_DYNAMIC_CTRL_2HZ_START]          = "2HZ_STR",
	[GPS_DL_DYNAMIC_CTRL_2HZ_END]            = "2HZ_END",

	[GPS_DL_DYNAMIC_CTRL_TIMEOUT]            = "TIMEOUT",
};

static const char *gps_dl_dynamic_ctrl_get_event_name(enum gps_dl_dynamic_ctrl_event_id event)
{
	const char *p = NULL;

	if (event >= 0 && event < GPS_DL_DYNAMIC_CTRL_EVENT_NUM) {
		p = gps_dynamic_ctrl_evt_to_name[event];
		if (p != NULL)
			return p;
	}
	return "UNKNOWN";
}

void gps_dl_dynamic_ctrl_event_handle(enum gps_dl_dynamic_ctrl_event_id event)
{
	unsigned long curr_ms, curr_to_last_up_ms;
	unsigned int old_mask = g_gps_dynamic_ctrl_ctx.status_mask;
	unsigned int new_mask = old_mask;
	unsigned int ignore_mask;
	bool mcu_is_on = g_gps_dynamic_ctrl_ctx.mcu_is_on;
	bool is_speed_up = false;
	bool need_speed_up = false;
	bool do_speed_ctrl = false;
	bool print_log = false;
	bool timer_setup_done = g_gps_dynamic_ctrl_ctx.timer_setup_done;

	is_speed_up = g_gps_dynamic_ctrl_ctx.is_speed_up;
	curr_ms = gps_dl_tick_get_ktime_ms();
	curr_to_last_up_ms = curr_ms - g_gps_dynamic_ctrl_ctx.last_speed_up_time;
	ignore_mask = g_gps_dynamic_ctrl_ctx.ignore_evt_mask;
	if ((ignore_mask & (1 << event)) || !timer_setup_done) {
		GDL_LOGW("ignore evt=%s(%d), mask=0x%08x, tmr=%d",
			gps_dl_dynamic_ctrl_get_event_name(event), event,
			ignore_mask, timer_setup_done);
		return;
	}

	/* Update MCU status */
	if (event == GPS_DL_DYNAMIC_CTRL_MCU_POST_ON)
		g_gps_dynamic_ctrl_ctx.mcu_is_on = true;
	else if (event == GPS_DL_DYNAMIC_CTRL_MCU_PRE_OFF)
		g_gps_dynamic_ctrl_ctx.mcu_is_on = false;
	mcu_is_on = g_gps_dynamic_ctrl_ctx.mcu_is_on;

	/* Handle stop working or MCU OFF, speed down immediately */
	if (event == GPS_DL_DYNAMIC_CTRL_MNLD_STOP_WORKING ||
	    event == GPS_DL_DYNAMIC_CTRL_MCU_POST_OFF) {
		if (is_speed_up) {
			do_speed_ctrl = true;
			print_log = true;
			gps_dl_dynamic_ctrl_speed_down();
			gps_dl_osal_timer_stop(&g_gps_dynamic_ctrl_ctx.timer);
		}
		/* Clear mask as we are stopping */
		if (g_gps_dynamic_ctrl_ctx.status_mask) {
			new_mask = 0;
			g_gps_dynamic_ctrl_ctx.status_mask = new_mask;
			print_log = true;
		}
		goto out;
	}

	print_log = true;
	switch (event) {
	case GPS_DL_DYNAMIC_CTRL_FIX_START_DEF:
	case GPS_DL_DYNAMIC_CTRL_FIX_START_HOT:
		new_mask |= (1 << GPS_DVFS_HTTFF_BIT);
		break;

	case GPS_DL_DYNAMIC_CTRL_2HZ_START:
		new_mask |= (1 << GPS_DVFS_2HZ_BIT);
		break;

	case GPS_DL_DYNAMIC_CTRL_1ST_FIXED:
		new_mask &= ~(1 << GPS_DVFS_HTTFF_BIT);
		break;

	case GPS_DL_DYNAMIC_CTRL_FIX_END:
	case GPS_DL_DYNAMIC_CTRL_2HZ_END:
		new_mask &= ~(1 << GPS_DVFS_2HZ_BIT);
		/* Also clear HTTFF bit if fix ends, just in case */
		new_mask &= ~(1 << GPS_DVFS_HTTFF_BIT);
		break;

	case GPS_DL_DYNAMIC_CTRL_TIMEOUT:
		if (is_speed_up) {
			do_speed_ctrl = true;
			gps_dl_dynamic_ctrl_speed_down();
		}
		goto out;

	default:
		print_log = false;
		break;
	}

	g_gps_dynamic_ctrl_ctx.status_mask = new_mask;

	/* Check if we need to speed up */
	if (!is_speed_up && mcu_is_on) {
		if (event == GPS_DL_DYNAMIC_CTRL_FIX_START_HOT)
			need_speed_up = true;
		else if (event == GPS_DL_DYNAMIC_CTRL_FIX_START_DEF &&
			(curr_to_last_up_ms >= GPS_DVFS_INTERVAL_MS_LIMIT1))
			need_speed_up = true;
		else if (event == GPS_DL_DYNAMIC_CTRL_2HZ_START &&
			(curr_to_last_up_ms >= GPS_DVFS_INTERVAL_MS_LIMIT1))
			need_speed_up = true;
	}

	if (need_speed_up) {
		do_speed_ctrl = true;
		gps_dl_dynamic_ctrl_speed_up();
		g_gps_dynamic_ctrl_ctx.last_speed_up_time = curr_ms;
		/* Use modify to restart/update timer */
		gps_dl_osal_timer_modify(&g_gps_dynamic_ctrl_ctx.timer, GPS_DVFS_TIMER_MS);
	}

	/* Speed down if mask is 0 */
	if (new_mask == 0 && g_gps_dynamic_ctrl_ctx.is_speed_up) {
		do_speed_ctrl = true;
		print_log = true;
		gps_dl_dynamic_ctrl_speed_down();
		gps_dl_osal_timer_stop(&g_gps_dynamic_ctrl_ctx.timer);
	}

out:
	if (do_speed_ctrl || print_log) {
		GDL_LOGI("evt=%s(%d), mask=0x%x->0x%x, spd_up=%d, do=%d, d_last_up_ms=%lu",
			gps_dl_dynamic_ctrl_get_event_name(event), event, old_mask, new_mask,
			g_gps_dynamic_ctrl_ctx.is_speed_up, do_speed_ctrl, curr_to_last_up_ms);
	} else {
		GDL_LOGD("evt=%s(%d), mask=0x%x->0x%x, spd_up=%d, do=%d, d_last_up_ms=%lu",
			gps_dl_dynamic_ctrl_get_event_name(event), event, old_mask, new_mask,
			g_gps_dynamic_ctrl_ctx.is_speed_up, do_speed_ctrl, curr_to_last_up_ms);
	}
}

void gps_dl_dynamic_ctrl_test_set_dvfs_req_up_val(unsigned int up_val)
{
	g_gps_dynamic_ctrl_ctx.test_req_up_val = up_val;
	GDL_LOGI("set dvfs req up val: up=%u", up_val);
}

void gps_dl_dynamic_ctrl_test_set_dvfs_req_down_val(unsigned int down_val)
{
	g_gps_dynamic_ctrl_ctx.req_down_val = down_val;
	GDL_LOGI("set dvfs req down val: down=%u", down_val);
}

void gps_dl_dynamic_ctrl_test_set_ignore_evt_mask(unsigned int mask)
{
	g_gps_dynamic_ctrl_ctx.ignore_evt_mask = mask;
	GDL_LOGI("set ignore evt mask: 0x%x", mask);
}
