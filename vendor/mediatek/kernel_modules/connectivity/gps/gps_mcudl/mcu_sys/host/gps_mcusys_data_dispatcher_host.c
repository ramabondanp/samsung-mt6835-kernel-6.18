/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#include "gps_dl_log.h"
#include "gps_dl_mnl_evt.h"
#include "gps_dl_dynamic_ctrl.h"

#include "gps_mcusys_data_api.h"
#include "gps_mcusys_fsm.h"


static void gps_mcusys_mnl_fix_event_handle(enum gps_mcusys_mnl_fix_event_id evt_id, gpsmdl_u32 data)
{
	enum gps_dl_mnl_fix_event_id dl_evt_id = GPS_DL_MNL_FIX_EVT_NUM;
	enum gps_dl_dynamic_ctrl_event_id dyn_evt_id = GPS_DL_DYNAMIC_CTRL_EVENT_NUM;

	switch (evt_id) {
	case GPS_MCUSYS_MNL_FIX_START:
		dl_evt_id = GPS_DL_MNL_FIX_START;
		if (data == 0)
			dyn_evt_id = GPS_DL_DYNAMIC_CTRL_FIX_START_DEF;
		else if (data == 1)
			dyn_evt_id = GPS_DL_DYNAMIC_CTRL_FIX_START_HOT;
		GDL_LOGI("evt_id=%d, fix_str: type=%u, dyn_id=%d",
			evt_id, data, dyn_evt_id);
		break;
	case GPS_MCUSYS_MNL_1ST_FIXED:
		dl_evt_id = GPS_DL_MNL_1ST_FIXED;
		dyn_evt_id = GPS_DL_DYNAMIC_CTRL_1ST_FIXED;
		/* log print in gps_dl_mnl_fix_event_statistic_handle */
		break;
	case GPS_MCUSYS_MNL_FIX_END:
		dl_evt_id = GPS_DL_MNL_FIX_END;
		dyn_evt_id = GPS_DL_DYNAMIC_CTRL_FIX_END;
		/* log print in gps_dl_mnl_fix_event_statistic_handle */
		break;
	case GPS_MCUSYS_MNL_2HZ_START:
		dl_evt_id = GPS_DL_MNL_2HZ_START;
		dyn_evt_id = GPS_DL_DYNAMIC_CTRL_2HZ_START;
		GDL_LOGW("evt_id=%d, 2hz_str: itvl_ms=%u", evt_id, data);
		break;
	case GPS_MCUSYS_MNL_2HZ_END:
		dl_evt_id = GPS_DL_MNL_2HZ_END;
		dyn_evt_id = GPS_DL_DYNAMIC_CTRL_2HZ_END;
		GDL_LOGW("evt_id=%d, 2hz_end: itvl_ms=%u", evt_id, data);
		break;
	default:
		GDL_LOGW("evt_id=%d, unknown: data=%u", evt_id, data);
		return;
	}

	if (dl_evt_id != GPS_DL_MNL_FIX_EVT_NUM)
		gps_dl_mnl_fix_event_statistic_handle(dl_evt_id, data);

	if (dyn_evt_id != GPS_DL_DYNAMIC_CTRL_EVENT_NUM)
		gps_dl_dynamic_ctrl_event_handle(dyn_evt_id);
}

void gps_mcusys_data_frame_proc(const gpsmdl_u8 *payload_ptr, gpsmdl_u16 payload_len)
{
	struct gps_mcusys_data_sync_frame frame;
	gpsmdl_u16 copy_len;
	gpsmdl_u16 frame_size = sizeof(frame);

	copy_len = payload_len;
	if (copy_len > frame_size) {
		copy_len = frame_size;
		memcpy(&frame, payload_ptr, copy_len);
		GDL_LOGW("type=%d, data_size=%d, sizeof(frame)=%d, recv_len=%d is too long!",
			frame.type, frame.data_size, frame_size, payload_len);
	} else {
		memcpy(&frame, payload_ptr, copy_len);
		if (frame.type == GPS_MCUSYS_DST_MNL_FIX_EVENT) {
			/* avoid print this log for some messages in info level,
			 * if there is another printing later.
			 */
			GDL_LOGD("type=%d, data_size=%d, sizeof(frame)=%d, recv_len=%d",
				frame.type, frame.data_size, frame_size, payload_len);
		} else {
			GDL_LOGI("type=%d, data_size=%d, sizeof(frame)=%d, recv_len=%d",
				frame.type, frame.data_size, frame_size, payload_len);
		}
	}

	/* TODO: check frame.data_size with copy_len */
	switch (frame.type) {
	case GPS_MCUSYS_DST_MNLBIN_EVENT:
		/* TODO: enable the check */
		/*if (frame.data_size < sizeof(frame.data.mnlbin_event))*/
		/*	break;*/
		gps_mcusys_mnlbin_fsm(frame.data.mnlbin_event);
		break;

	case GPS_MCUSYS_DST_NVLOCK_EVENT:
		gps_mcusys_nvlock_fsm(
			frame.data.nvlock_event.nv_id,
			frame.data.nvlock_event.evt_id);
		break;

	case GPS_MCUSYS_DST_NVDATA_EVENT:
		gps_mcusys_nvdata_on_remote_event(
			frame.data.nvdata_event.nv_id,
			frame.data.nvdata_event.evt_id);
		break;

	case GPS_MCUSYS_DST_SCIF_READY_EVENT:
		gps_mcusys_scif_set_ready(frame.data.scif_ready_tick);
		break;

	case GPS_MCUSYS_DST_MNL_FIX_EVENT:
		gps_mcusys_mnl_fix_event_handle(
			frame.data.mnl_fix_event.evt_id,
			frame.data.mnl_fix_event.data);
		break;

	default:
		break;
	}
}

