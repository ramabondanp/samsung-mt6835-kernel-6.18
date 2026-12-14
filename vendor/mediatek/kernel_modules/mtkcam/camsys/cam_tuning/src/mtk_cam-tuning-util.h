/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __MTK_CAM_TUNING_UTIL_H
#define __MTK_CAM_TUNING_UTIL_H

#include <linux/types.h>
#include "mtk_cam-tuning.h"

/* ALLOC_SIZE should be power of 2 for performance */
#define MTK_OIS_RING_BUF_ALLOC_SIZE 256
/* MAX_SIZE should < ALLOC_SIZE  for buf.head != buf.cur_idx when buf full */
#define MTK_OIS_RING_BUF_MAX_SIZE 200
#define MTK_OIS_RING_BUF_SIZE_MASK (MTK_OIS_RING_BUF_ALLOC_SIZE - 1)
#define MTK_OIS_RING_BUF_NEXT_IDX(idx) ((idx + 1) & MTK_OIS_RING_BUF_SIZE_MASK)
#define MTK_OIS_RING_BUF_PREV_IDX(idx) \
	((idx - 1 + MTK_OIS_RING_BUF_ALLOC_SIZE) & MTK_OIS_RING_BUF_SIZE_MASK)

#define ois_ring_buffer_for_each(buf, idx) \
	for (idx = (buf).head; \
		idx != (buf).cur_idx; \
		idx = MTK_OIS_RING_BUF_NEXT_IDX(idx))

extern int debug_opt;

struct ois_code{
	int ois_x;
	int ois_y;
	int32_t avaliable_data;
};

struct ois_data {
	int64_t timestamp;
	int32_t x;
	int32_t y;
};

/* update TUNING_DEBUG_HDR_VER if ois_ring_buffer is updated */
struct ois_ring_buffer {
	uint32_t head;  /* first out data */
	uint32_t tail;  /* latest data */
	uint32_t cur_idx;  /* next index to write data */
	uint32_t data_count;
	uint32_t gain;
	uint32_t rsv_1;
	struct ois_data data[MTK_OIS_RING_BUF_ALLOC_SIZE];
};

static inline bool ois_ring_buffer_is_empty(struct ois_ring_buffer *pBuf)
{
	return pBuf->data_count == 0;
}

static inline bool ois_ring_buffer_is_full(struct ois_ring_buffer *pBuf)
{
	return pBuf->data_count >= MTK_OIS_RING_BUF_MAX_SIZE;
}

void mtk_cam_tuning_util_init(struct mtk_cam_tuning *param);
void mtk_cam_tuning_util_uninit(int sensor_idx);
void mtk_cam_tuning_util_clean_up(void);

struct ois_ring_buffer *get_ois_data(int sensor_idx);

struct ois_code get_ois_mean(u64 start, u64 end, int sensor_idx);


struct tuning_sensor_winsize_info {
	__u16 full_w;
	__u16 full_h;
	__u16 x0_offset;
	__u16 y0_offset;
	__u16 w0_size;
	__u16 h0_size;
	__u16 scale_w;
	__u16 scale_h;
	__u16 x1_offset;
	__u16 y1_offset;
	__u16 w1_size;
	__u16 h1_size;
	__u16 x2_tg_offset;
	__u16 y2_tg_offset;
	__u16 w2_tg_size;
	__u16 h2_tg_size;
};

#endif /* __MTK_CAM_TUNING_H */
