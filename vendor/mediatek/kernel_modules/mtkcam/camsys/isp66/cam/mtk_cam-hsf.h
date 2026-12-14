/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#ifndef __MTK_CAM_HSF_H
#define __MTK_CAM_HSF_H

#include "mtk_cam.h"
#include "mtk_cam-hsf-pkvm.h"
#include "mtk_cam-hsf-def.h"

uint64_t get_chk_pa(void);

int mtk_cam_hsf_init(struct mtk_cam_ctx *ctx);
int mtk_cam_hsf_config(struct mtk_cam_ctx *ctx, unsigned int raw_id);
int mtk_cam_hsf_uninit(struct mtk_cam_ctx *ctx);
int mtk_cam_hsf_aid(struct mtk_cam_ctx *ctx, unsigned int enable,
		    unsigned int feature, unsigned int used_engine);
int mtk_cam_sv_start_fifo_detection(struct mtk_camsv_device *sv_dev);
int mtk_cam_sv_execute_fifo_dump(struct mtk_camsv_device *sv_dev, uint64_t timestamp);
int mtk_cam_sv_stop_fifo_detection(struct mtk_camsv_device *sv_dev);
int mtk_cam_hsf_qof_config(struct mtk_raw_device *raw,
						   bool on_lock, bool off_lock, bool out_lock);
int mtk_cam_sv_hsf_config(struct mtk_cam_ctx *ctx, bool En);
int mtk_cam_hsf_stream_ctrl(struct mtk_cam_ctx *ctx, unsigned int without_tg);
int mtk_cam_hsf_slc_config(struct mtk_raw_device *raw, struct mtk_cam_hsf_id_info info);
struct dma_buf *mtk_cam_dmabuf_alloc(struct mtk_cam_ctx *ctx, unsigned int size);
int mtk_cam_dmabuf_get_iova(struct mtk_cam_ctx *ctx, struct device *dev,
struct mtk_cam_dma_map *dmap);
void mtk_cam_dmabuf_free_iova(struct mtk_cam_ctx *ctx, struct mtk_cam_dma_map *dmap);

#endif /*__MTK_CAM_RAW_H*/
