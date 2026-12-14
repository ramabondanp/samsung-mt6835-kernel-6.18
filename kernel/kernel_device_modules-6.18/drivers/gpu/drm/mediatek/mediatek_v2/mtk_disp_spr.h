/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#ifndef __MTK_DISP_SPR_H__
#define __MTK_DISP_SPR_H__

#include "mtk_drm_crtc.h"
#include "mtk_drm_ddp_comp.h"
#include "mtk_drm_drv.h"

struct mtk_disp_spr_tile_overhead_v {
	unsigned int top_overhead_v;
	unsigned int bot_overhead_v;
	unsigned int comp_overhead_v;
};

enum SPR_IP_TYPE {
	DISP_MTK_SPR = 0,
	DISP_NVT_SPR,
	DISP_ILI_SPR,
};

enum mtk_spr_version {
	MTK_SPR_V1,
	MTK_SPR_V2,
	MTK_SPR_V3,
	MTK_SPR_V4
};

struct mtk_disp_spr_tile_overhead {
	unsigned int left_in_width;
	unsigned int left_overhead;
	unsigned int left_comp_overhead;
	unsigned int right_in_width;
	unsigned int right_overhead;
	unsigned int right_comp_overhead;
};

struct mtk_disp_spr_data {
	bool support_shadow;
	bool need_bypass_shadow;
	enum mtk_spr_version version;
	bool shrink_cfg;
	unsigned int mtk_spr_ip_addr_offset;
};

/**
 * struct mtk_disp_spr - DISP_SPR driver structure
 * @ddp_comp - structure containing type enum and hardware resources
 */
struct mtk_disp_spr {
	struct mtk_ddp_comp ddp_comp;
	const struct mtk_disp_spr_data *data;
	int enable;
	struct mtk_disp_spr_tile_overhead_v tile_overhead_v;
	unsigned int set_partial_update;
	unsigned int roi_height;
	unsigned int partial_roi_y;
	enum SPR_IP_TYPE spr_ip_type;
};

struct mtk_drm_spr_share_info {
	unsigned int spr_ip_type;
	unsigned int spr_hw_enable;
	unsigned int backup_reg_size;
	unsigned int backup_spr_reg_size;
	unsigned int backup_reg_pa;
	unsigned int backup_value_pa;
	unsigned int panel_width;
	unsigned int panel_height;
};

unsigned int mtk_spr_get_format(struct mtk_drm_crtc *mtk_crtc);
int mtk_spr_check_postalign_status(struct mtk_drm_crtc *mtk_crtc);
bool mtk_drm_spr_backup(struct drm_crtc *crtc, void *get_phys, void *get_virt,
	unsigned int offset, unsigned int size);

#endif
