/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#ifndef _MTK_DISP_PQ_HELPER_H_
#define _MTK_DISP_PQ_HELPER_H_

#include "mtk_disp_pq_device.h"
#include "mtk_disp_vidle.h"
#include "mtk_drm_trace.h"
#include "mtk_drm_crtc.h"

#define PQ_MAX_REG_NUM 0x800
#define PQ_MAX_DATA_SIZE 0x2000
#define PQ_MAX_DATA_SIZE_EXT (PQ_MAX_DATA_SIZE * 2) // extend to 16K for gamma/dbi/PQ_COLOR_SET_PQINDEX
#define PQ_CMD_WRITE 0x1
#define PQ_CMD_READ 0x2
#define PQ_CMD_RW 0x3
#define PQ_CMD_SIZE_ANY (~(uint32_t)0)

#define for_each_pq_comp_by_type_in_crtc_path(comp, mtk_crtc, type)               \
		for (int __i = 0; __i < MAX_NUM_OF_SAME_TYPE; __i++)                      \
			for_each_if(comp = mtk_crtc->pq_data->comp_by_type[type][__i])

#define mtk_ddp_pq_comp_sel_in_cur_crtc_path(mtk_crtc, type, num)                 \
		(mtk_crtc->pq_data->comp_by_type[type][num])

enum mtk_pq_persist_property {
	DISP_PQ_CCORR_SILKY_BRIGHTNESS,
	DISP_PQ_GAMMA_SILKY_BRIGHTNESS,
	DISP_PQ_DITHER_COLOR_DETECT,
	DISP_PQ_PERSIST_PROPERTY_MAX,
};

// SW Reg
/* ------------------------------------------------------------------------- */
#define MIRAVISION_HW_VERSION_MASK  (0xFF000000)
#define MIRAVISION_SW_VERSION_MASK  (0x00FF0000)
#define MIRAVISION_SW_FEATURE_MASK  (0x0000FFFF)
#define MIRAVISION_HW_VERSION_SHIFT (24)
#define MIRAVISION_SW_VERSION_SHIFT (16)
#define MIRAVISION_SW_FEATURE_SHIFT (0)
#define MIRAVISION_HW_VERSION       (0)

#define MIRAVISION_SW_VERSION       (3)	/* 3:Android N*/
#define MIRAVISION_SW_FEATURE_VIDEO_DC	(0x1)
#define MIRAVISION_SW_FEATURE_AAL	(0x2)
#define MIRAVISION_SW_FEATURE_PQDS	(0x4)

#define MIRAVISION_VERSION \
	((MIRAVISION_HW_VERSION << MIRAVISION_HW_VERSION_SHIFT) | \
	(MIRAVISION_SW_VERSION << MIRAVISION_SW_VERSION_SHIFT) | \
	MIRAVISION_SW_FEATURE_VIDEO_DC | \
	MIRAVISION_SW_FEATURE_AAL | \
	MIRAVISION_SW_FEATURE_PQDS)

#define SW_VERSION_VIDEO_DC         (1)
#define SW_VERSION_AAL              (1)
#define SW_VERSION_PQDS             (1)

#define DISP_COLOR_SWREG_START          (0xFFFF0000)
#define DISP_COLOR_SWREG_COLOR_BASE     (DISP_COLOR_SWREG_START)
#define DISP_COLOR_SWREG_TDSHP_BASE     (DISP_COLOR_SWREG_COLOR_BASE + 0x1000)
#define DISP_COLOR_SWREG_PQDC_BASE      (DISP_COLOR_SWREG_TDSHP_BASE + 0x1000)

#define DISP_COLOR_SWREG_PQDS_BASE	(DISP_COLOR_SWREG_PQDC_BASE + 0x1000)
#define DISP_COLOR_SWREG_MDP_COLOR_BASE	(DISP_COLOR_SWREG_PQDS_BASE + 0x1000)
#define DISP_COLOR_SWREG_END		(DISP_COLOR_SWREG_MDP_COLOR_BASE + 0x1000)

#define SWREG_COLOR_BASE_ADDRESS              (DISP_COLOR_SWREG_COLOR_BASE + 0x0000)
#define SWREG_GAMMA_BASE_ADDRESS              (DISP_COLOR_SWREG_COLOR_BASE + 0x0001)
#define SWREG_MDP_TDSHP_BASE_ADDRESS          (DISP_COLOR_SWREG_COLOR_BASE + 0x0002)
#define SWREG_AAL_BASE_ADDRESS                (DISP_COLOR_SWREG_COLOR_BASE + 0x0003)
#define SWREG_MIRAVISION_VERSION              (DISP_COLOR_SWREG_COLOR_BASE + 0x0004)
#define SWREG_SW_VERSION_VIDEO_DC             (DISP_COLOR_SWREG_COLOR_BASE + 0x0005)
#define SWREG_SW_VERSION_AAL                  (DISP_COLOR_SWREG_COLOR_BASE + 0x0006)
#define SWREG_CCORR_LINEAR_BASE_ADDRESS       (DISP_COLOR_SWREG_COLOR_BASE + 0x0007)
#define SWREG_MDP_COLOR_BASE_ADDRESS          (DISP_COLOR_SWREG_COLOR_BASE + 0x0008)
#define SWREG_COLOR_MODE                      (DISP_COLOR_SWREG_COLOR_BASE + 0x0009)
#define SWREG_RSZ_BASE_ADDRESS                (DISP_COLOR_SWREG_COLOR_BASE + 0x000A)
#define SWREG_MDP_RDMA_BASE_ADDRESS           (DISP_COLOR_SWREG_COLOR_BASE + 0x000B)
#define SWREG_MDP_AAL_BASE_ADDRESS            (DISP_COLOR_SWREG_COLOR_BASE + 0x000C)
#define SWREG_MDP_HDR_BASE_ADDRESS            (DISP_COLOR_SWREG_COLOR_BASE + 0x000D)
#define SWREG_MML_COLOR_BASE_ADDRESS          (DISP_COLOR_SWREG_COLOR_BASE + 0x000E)
#define SWREG_MML_TDSHP_BASE_ADDRESS          (DISP_COLOR_SWREG_COLOR_BASE + 0x000F)
#define SWREG_DISP_TDSHP_BASE_ADDRESS         (DISP_COLOR_SWREG_COLOR_BASE + 0x0010)
#define SWREG_MML_AAL_BASE_ADDRESS            (DISP_COLOR_SWREG_COLOR_BASE + 0x0011)
#define SWREG_MML_HDR_BASE_ADDRESS            (DISP_COLOR_SWREG_COLOR_BASE + 0x0012)
#define SWREG_C3D9_BASE_ADDRESS               (DISP_COLOR_SWREG_COLOR_BASE + 0x0013)
#define SWREG_C3D17_BASE_ADDRESS              (DISP_COLOR_SWREG_COLOR_BASE + 0x0014)
#define SWREG_DITHER_BASE_ADDRESS             (DISP_COLOR_SWREG_COLOR_BASE + 0x0015)
#define SWREG_CCORR_NON_LINEAR_BASE_ADDRESS   (DISP_COLOR_SWREG_COLOR_BASE + 0x0016)
#define SWREG_DMDP_AAL_BASE_ADDRESS           (DISP_COLOR_SWREG_COLOR_BASE + 0x0017)
#define SWREG_CHIST_BEFORE_PQ_BASE_ADDRESS    (DISP_COLOR_SWREG_COLOR_BASE + 0x0018)
#define SWREG_CHIST_AFTER_PQ_BASE_ADDRESS     (DISP_COLOR_SWREG_COLOR_BASE + 0x0019)
#define SWREG_SPR_BASE_ADDRESS                (DISP_COLOR_SWREG_COLOR_BASE + 0x001A)
#define SWREG_ODDMR_BASE_ADDRESS              (DISP_COLOR_SWREG_COLOR_BASE + 0x001B)
#define SWREG_DBI_COUNT_BASE_ADDRESS          (DISP_COLOR_SWREG_COLOR_BASE + 0x001C)

#define SWREG_TDSHP_TUNING_MODE         (DISP_COLOR_SWREG_TDSHP_BASE + 0x0000)
/* ------------------------------------------------------------------------- */

enum PQ_REG_TABLE_IDX {
	TUNING_DISP_COLOR = 0,
	TUNING_DISP_CCORR_LINEAR,
	TUNING_DISP_AAL,
	TUNING_DISP_GAMMA,
	TUNING_DISP_DITHER,
	TUNING_DISP_TDSHP,
	TUNING_DISP_C3D9,
	TUNING_DISP_C3D17,
	TUNING_DISP_DMDP_AAL,
	TUNING_DISP_CCORR_NON_LINEAR,
	TUNING_DISP_CHIST_BEFORE_PQ,
	TUNING_DISP_CHIST_AFTER_PQ,
	TUNING_DISP_SPR,
	TUNING_DISP_ODDMR,
	TUNING_DISP_DBI_COUNT,
	TUNING_REG_MAX
};

struct pq_tuning_pa_base {
	enum mtk_ddp_comp_type type;
	resource_size_t pa_base;
	resource_size_t companion_pa_base;
};

struct pq_cmd_prop {
	enum mtk_pq_frame_cfg_cmd cmd;
	uint32_t size;
	uint32_t direction;
};
extern const struct pq_cmd_prop g_pq_cmd_map[];

int mtk_drm_ioctl_pq_frame_config(struct drm_device *dev, void *data,
	struct drm_file *file_priv);
int mtk_drm_ioctl_pq_proxy(struct drm_device *dev, void *data,
	struct drm_file *file_priv);
int disp_pq_helper_frame_config(struct drm_crtc *crtc, struct cmdq_pkt *cmdq_handle,
	void *data, bool user_lock);
void fill_pq_pipe_info(struct mtk_drm_crtc *mtk_crtc,
	struct cmdq_pkt *cmdq_handle, struct mtk_ddp_config *cfg);
struct drm_crtc* map_to_crtc(unsigned int crtc_id);
int mtk_drm_ioctl_pq_frame_config_v2(struct drm_device *dev, void *data,
	struct drm_file *file_priv);
int disp_pq_helper_frame_config_v2(struct drm_crtc *crtc, void *data);
void disp_pq_set_config_intercept(struct mtk_drm_crtc *mtk_crtc, bool enable);
int disp_pq_helper_fill_comp_pipe_info(struct mtk_ddp_comp *comp, int *path_order,
	bool *is_right_pipe, struct mtk_ddp_comp **companion);
struct drm_crtc *disp_pq_get_crtc_from_connector(int connector_id, struct drm_device *drm_dev);
int disp_pq_proxy_virtual_sw_write(struct drm_crtc *crtc, void *data);
int disp_pq_proxy_virtual_sw_read(struct drm_crtc *crtc, void *data);
int disp_pq_proxy_virtual_hw_read(struct drm_crtc *crtc, void *data, int size);
int disp_pq_proxy_virtual_hw_write(struct drm_crtc *crtc, void *data, int size);
int disp_pq_proxy_virtual_relay_engines(struct drm_crtc *crtc, void *data);
void disp_pq_path_sel_set(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle);
void notify_disp_pq_backlight_info(struct mtk_drm_crtc *mtk_crtc, unsigned long long csc_bl,
	unsigned long long csc_nits, bool set_gain);

#endif /* _MTK_DISP_PQ_HELPER_H_ */
