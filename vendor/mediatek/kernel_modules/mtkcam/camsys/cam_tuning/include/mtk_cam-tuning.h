/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __MTK_CAM_TUNING_H
#define __MTK_CAM_TUNING_H
#include <linux/types.h>

#define CAM_TUNING_BEGIN_F_RATIO 50
#define CAM_TUNING_DELAY_NS      0
#define CAM_TUNING_DEADLINE_NS        3000000
#define CAM_TUNING_ALGO_DEADLINE_NS   2000000

struct mtk_cam_tuning_buffer {
	void *ptr;
	size_t size;
};

struct mtk_cam_tuning {
	/* sensor */
	int sensor_idx;
	u32 sensor_mode;
	u32 width;
	u32 height;
	u64 sof_boottime_ns;
	u64 ois_time_ns;  /* current calling time */
	u64 exp_time_ns;
	u64 readout_ns;

	/* shading table */
	unsigned int *shading_tbl;  /* TODO: remove */
	struct vb2_buffer *meta_cfg_vb2_buf;  /* TODO: remove */

	/* tuning param */
	struct mtk_cam_tuning_buffer lsc_param;
	struct mtk_cam_tuning_buffer db_param;
	struct mtk_cam_tuning_buffer ois_param;

	/* NDD */
	int seq_num;
	bool normal_dump_enabled;

	/* timestamp */
	u64 begin_ts_ns;
	u64 end_ts_ns;

	/* crop */
	void *crop_info;
};


void mtk_cam_tuning_probe(void);

void mtk_cam_tuning_init(struct mtk_cam_tuning *param);

void mtk_cam_tuning_uninit(int sensor_idx);

void mtk_cam_tuning_update(struct mtk_cam_tuning *param);

#endif /*__MTK_CAM_TUNING_H*/
