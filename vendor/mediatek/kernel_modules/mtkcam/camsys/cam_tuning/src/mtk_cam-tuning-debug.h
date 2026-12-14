/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __MTK_CAM_TUNING_DEBUG__
#define __MTK_CAM_TUNING_DEBUG__

#include <linux/mutex.h>
#include <linux/types.h>
#include <linux/debugfs.h>

#include "mtk_cam-tuning.h"
#include "mtk_cam-tuning-util.h"

#define TUNING_DEBUG_HDR_VER 1
struct tuning_dump_header {
	int32_t header_size;
	int32_t header_version;
	int32_t seq_num;
	int32_t rsv_1;
	int64_t frame_id;
	int32_t ois_x;
	int32_t ois_y;
	int32_t avaliable_data;
	int32_t rsv_2;
	int64_t exp_time_ns;
	int64_t readout_time_ns;
	int64_t sof_boottime_ns;
	int32_t ois_buffer_offset;
	int32_t ois_buffer_size;
	int32_t ois_buffer_data_offset;
	int32_t ois_buffer_data_size;
};

struct tuning_dump_param {
	struct mtk_cam_tuning *p_cam_tuning;
	struct ois_ring_buffer *p_ois_buf;
	int32_t ois_x;
	int32_t ois_y;
	int32_t avaliable_data;
	int64_t frame_id;
};

struct dump_ctrl;

struct tuning_normal_dump {
	struct dentry *dbg_entry;
	int num_ctrls;
	struct dump_ctrl *ctrls;

	atomic_long_t enabled;
};

struct tuning_debug {
	struct tuning_normal_dump dump;
};

int tuning_debug_init(struct tuning_debug *dbg);
void tuning_debug_deinit(struct tuning_debug *dbg);

/* normal dump */
bool tuning_debug_dump_enabled(struct tuning_debug *dbg, int sensor_idx);

int tuning_debug_dump(struct tuning_debug *dbg,
			int sensor_idx, struct tuning_dump_param *param);


#endif /* __MTK_CAM_DEBUG__ */
