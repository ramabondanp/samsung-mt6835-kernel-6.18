/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2024 MediaTek Inc.
 */
#ifndef __MTK_DSI_LPC_H__
#define __MTK_DSI_LPC_H__

void mtk_dsi_lpc_for_debug_config(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *cmdq_handle);
void mtk_dsi_lpc_te_irq_en(struct mtk_ddp_comp *comp, bool en,
	struct mtk_drm_crtc *mtk_crtc, int index, int need_lock);
void mtk_dsi_lpc_init(struct mtk_drm_private *priv, struct mtk_drm_crtc *mtk_crtc);
void set_pl_kernel_offset(void);

void mtk_dsi_lpc_sof_ts(unsigned long long *sof_ts, struct mtk_drm_crtc *mtk_crtc,
	struct mtk_ddp_comp *comp, int index);
void mtk_dsi_lpc_te_ts(unsigned long long *te_ts, struct mtk_drm_crtc *mtk_crtc,
	struct mtk_ddp_comp *comp, int index);
void mtk_dsi_lpc_update_panel_params(struct mtk_drm_crtc *mtk_crtc,
	struct mtk_ddp_comp *comp, struct cmdq_pkt *cmdq_handle,
	struct mtk_panel_params *params, int index);
int mtk_dsi_lpc_interrupt_enable(struct mtk_drm_crtc *mtk_crtc,
	struct mtk_ddp_comp *comp, bool en, int index);

#endif
