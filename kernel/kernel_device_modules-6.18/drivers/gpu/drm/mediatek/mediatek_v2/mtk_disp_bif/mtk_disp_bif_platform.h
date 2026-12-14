/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __MTK_DISP_BIF_PLATFORM_H__
#define __MTK_DISP_BIF_PLATFORM_H__

/* Forward declarations */
struct cmdq_pkt;
struct mtk_drm_crtc;
struct mtk_drm_private;

/* ========== Platform Topology Definitions ========== */
static const enum mtk_ddp_comp_id mt6991_mtk_ddp_main_bif_write_path[] = {
	DDP_COMPONENT_SPLITTER0,
	DDP_COMPONENT_DSC1,
	DDP_COMPONENT_MERGE0,
	DDP_COMPONENT_WDMA1,
	DDP_COMPONENT_SPLITTER0_OUT_CB1, // for 2 splitter
	DDP_COMPONENT_COMP0_OUT_CB7,
	DDP_COMPONENT_MERGE0_OUT_CB12,
};
static const enum mtk_ddp_comp_id mt6991_mtk_ddp_main_bif_read_path[] = {
	DDP_COMPONENT_MDP_RDMA1,
	DDP_COMPONENT_SPLITTER1,
	DDP_COMPONENT_COMP0_OUT_CB8,
};
static const enum mtk_ddp_comp_id mt6993_mtk_ddp_main_bif_write_path[] = {
	DDP_COMPONENT_SPLITTER0,
	DDP_COMPONENT_DSC1,
	DDP_COMPONENT_MERGE0,
	DDP_COMPONENT_WDMA0,
	DDP_COMPONENT_SPLITTER0_OUT_CB7, // for 2 splitter
	DDP_COMPONENT_COMP0_OUT_CB5,
	DDP_COMPONENT_MERGE0_OUT_CB7,
};
static const enum mtk_ddp_comp_id mt6993_mtk_ddp_main_bif_read_path[] = {
	DDP_COMPONENT_GDMA0,
	DDP_COMPONENT_SPLITTER1,
	DDP_COMPONENT_COMP0_OUT_CB4,
};
static const enum mtk_ddp_comp_id mt6995_mtk_ddp_main_bif_write_path[] = {
	DDP_COMPONENT_WDMA0,
};
static const enum mtk_ddp_comp_id mt6995_mtk_ddp_main_bif_read_path[] = {
	DDP_COMPONENT_MDP_RDMA1,
	DDP_COMPONENT_SPLITTER0_OUT_CB4,
	DDP_COMPONENT_COMP0_OUT_CB4,
	DDP_COMPONENT_MERGE0_OUT_CB4,
};

/* ------------ Platform Configuration Query ------------ */

/**
 * mtk_bif_get_platform_config - Get platform-specific BIF configuration
 * @priv: MTK DRM private data
 *
 * Retrieves the BIF configuration structure for the current platform,
 * including alignment settings, WDMA limits, and mutex configurations.
 *
 * Return: Pointer to platform config structure, or NULL if not found
 */
const struct mtk_bif_platform_config *mtk_bif_get_platform_config(struct mtk_drm_private *priv);

/**
 * mtk_bif_get_platform_ops - Get platform-specific BIF operations
 * @priv: MTK DRM private data
 *
 * Retrieves the BIF operations structure for the current platform,
 * containing function pointers for platform-specific implementations.
 *
 * Return: Pointer to platform ops structure, or NULL if not found
 */
const struct mtk_bif_platform_ops *mtk_bif_get_platform_ops(struct mtk_drm_private *priv);

/* ------------ Common Platform Functions ------------ */

/**
 * mtk_disp_bif_racing_config - Configure BIF racing mode
 * @handle: CMDQ packet handle for hardware commands
 * @mtk_crtc: MTK CRTC instance
 * @racing: true to enable racing mode, false to disable
 *
 * Configures display pipeline for BIF racing mode, which allows simultaneous
 * write (backup) and read (display) operations for faster state transitions.
 */
void mtk_disp_bif_racing_config(struct cmdq_pkt *handle, struct mtk_drm_crtc *mtk_crtc, bool racing);

/**
 * mtk_disp_bif_keep_read_mutex_common - Configure read path mutex (common implementation)
 * @mtk_crtc: MTK CRTC instance
 * @handle: CMDQ packet handle for hardware commands
 *
 * Common implementation for configuring mutex modules in BIF read path.
 * Used by platforms that share the same mutex configuration logic.
 */
void mtk_disp_bif_keep_read_mutex_common(struct mtk_drm_crtc *mtk_crtc,struct cmdq_pkt *handle);

/**
 * mtk_disp_bif_resource_control_MTXXXX - Control platform resources
 * @mtk_crtc: MTK CRTC instance
 * @handle: CMDQ packet handle for hardware commands
 * @en: true to request resources, false to release
 */
void mtk_disp_bif_resource_control_MT6991(struct mtk_drm_crtc *mtk_crtc,
					  struct cmdq_pkt *handle,
					  bool en);
void mtk_disp_bif_resource_control_MT6993(struct mtk_drm_crtc *mtk_crtc,
					  struct cmdq_pkt *handle,
					  bool en);
void mtk_disp_bif_sodi_config_MT6993(struct mtk_drm_crtc *mtk_crtc,
				     struct cmdq_pkt *handle,
				     bool en);
void mtk_disp_bif_resource_control_MT6995(struct mtk_drm_crtc *mtk_crtc,
					  struct cmdq_pkt *handle,
					  bool en);

#endif /* __MTK_DISP_BIF_PLATFORM_H__ */
