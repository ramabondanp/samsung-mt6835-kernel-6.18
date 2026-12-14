/* SPDX-License-Identifier: GPL-2.0
 *
 * Copyright (c) 2021 MediaTek Inc.
 */
#ifndef __MTK_DISP_CHIST_H__
#define __MTK_DISP_CHIST_H__

#include <linux/uaccess.h>
#include <uapi/drm/mediatek_drm.h>
#include "mtk_disp_pq_device.h"
#include "mtk_disp_aul.h"

struct mtk_disp_chist_data {
	bool support_shadow;
	bool need_bypass_shadow;
	unsigned int module_count;
	unsigned int color_format;
	unsigned int max_channel;
	unsigned int max_bin;
	unsigned int chist_shift_num;
	bool support_apl;
};

struct mtk_disp_block_config {
	unsigned int blk_xofs;
	unsigned int left_column;
	unsigned int sum_column;
	int merge_column;
};

struct mtk_disp_chist_primary {
	struct mtk_disp_block_config block_config[DISP_CHIST_CHANNEL_COUNT];
	struct drm_mtk_channel_config_v2 chist_config[DISP_CHIST_CHANNEL_COUNT];
	struct drm_mtk_channel_hist disp_hist[DISP_CHIST_CHANNEL_COUNT];
	unsigned int frame_cnt[DISP_CHIST_CHANNEL_COUNT];

	atomic_t irq_event;
	struct wait_queue_head event_wq;
	struct mutex clk_lock;
	struct mutex data_lock;
	atomic_t clock_on;
	bool need_restore;
	unsigned int active_channels;
	unsigned int present_fence;
	unsigned int pipe_width;
	unsigned int pre_frame_width;
	unsigned int frame_width;
	unsigned int frame_height;
	unsigned int relay_state;
	unsigned int device_id;
	unsigned int config_channel_count;
	unsigned int dirty_flag;
	enum MTK_DRM_CHIST_CALLER caller;
	struct mtk_disp_aul_client aul_client;
};

struct mtk_disp_chist {
	struct mtk_ddp_comp ddp_comp;
	struct drm_crtc *crtc;
	const struct mtk_disp_chist_data *data;

	unsigned int tile_overhead;
	bool is_right_pipe;
	int path_order;
	struct mtk_ddp_comp *companion;
	struct mtk_disp_chist_primary *primary_data;
	/* aul */
	struct platform_device *aul_pdev;
};

enum DISP_CHIST_DIRTY_FLAG {
	SET_CHIST_CONFIG = 0x00000001,
};

static inline struct mtk_disp_chist *comp_to_chist(struct mtk_ddp_comp *comp)
{
	return container_of(comp, struct mtk_disp_chist, ddp_comp);
}

int mtk_drm_ioctl_chist_get_hist(struct drm_device *dev, void *data,
	struct drm_file *file_priv);


int mtk_drm_ioctl_chist_get_caps(struct drm_device *dev, void *data,
	struct drm_file *file_priv);

int mtk_drm_ioctl_chist_set_config(struct drm_device *dev, void *data,
	struct drm_file *file_priv);

void disp_chist_set_tile_overhead(struct mtk_drm_crtc *mtk_crtc, int overhead, bool is_right);

unsigned int disp_chist_bypass_info(struct mtk_drm_crtc *mtk_crtc, unsigned int chist_id);
#endif

