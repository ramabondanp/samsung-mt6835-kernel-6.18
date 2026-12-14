/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#ifndef __MTK_DISP_AAL_H__
#define __MTK_DISP_AAL_H__

struct mtk_disp_aal_data {
	bool support_shadow;
	bool need_bypass_shadow;
	int aal_dre_hist_start;
	int aal_dre_hist_end;
	int aal_dre_gain_start;
	int aal_dre_gain_end;
	bool aal_dre3_curve_sram;
	bool disable_sram_auto_inc;
	bool mdp_aal_ghist_support;
	int bitShift;
};

void disp_aal_debug(struct drm_crtc *crtc, const char *opt);
/* Provide for LED */
void disp_aal_notify_backlight_changed(struct mtk_ddp_comp *comp, int trans_backlight,
	int panel_nits, int max_backlight, int need_lock);

/* AAL Control API in Kernel */
void disp_aal_set_ess_level(struct mtk_ddp_comp *comp, int level);
void disp_aal_set_ess_en(struct mtk_ddp_comp *comp, int enable);
void disp_aal_set_dre_en(struct mtk_ddp_comp *comp, int enable);
void disp_aal_regdump(struct mtk_ddp_comp *comp);
void disp_aal_dump_ghist(struct mtk_ddp_comp *comp, struct DISP_AAL_HIST *data);
void disp_aal_dump_status(struct mtk_ddp_comp *comp, int sram_size);

// for displayPQ update to swpm tppa
unsigned int disp_aal_bypass_info(struct mtk_drm_crtc *mtk_crtc);
void disp_aal_check_dre3_curve_sram(struct mtk_ddp_comp *comp, const char *caller);

#endif

