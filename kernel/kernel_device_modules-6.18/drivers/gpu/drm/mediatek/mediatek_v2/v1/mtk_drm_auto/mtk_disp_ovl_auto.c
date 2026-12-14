// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#include <drm/drm_modes.h>
#include <linux/clk.h>
#include <linux/component.h>
#include <linux/of_device.h>
#include <linux/of_irq.h>
#include <linux/platform_device.h>

#include "mtk_drm_drv.h"
#include "mtk_drm_crtc.h"
#include "mtk_drm_ddp_comp.h"
#include "mtk_disp_ovl_auto.h"
#include "mtk_dump.h"

unsigned int mtk_ovl_calculate_max_qos_bw(struct mtk_ddp_comp *comp)
{
	struct drm_crtc *crtc;
	struct mtk_drm_crtc *mtk_crtc;
	struct mtk_ddp_comp *output_comp;
	struct drm_display_mode *mode = NULL;
	unsigned long long max_peak_bw = 0;
	u32 vrefresh = 0;
	u32 ratio_tmp = 0;
	unsigned int vact = 0;
	unsigned int vtotal = 0;

	if (unlikely(!comp->mtk_crtc))
		return 0;

	mtk_crtc = comp->mtk_crtc;
	crtc = &mtk_crtc->base;

	if (!crtc->state)
		return 0;

	/* Get vrefresh */
	if (mtk_crtc->panel_ext && mtk_crtc->panel_ext->params &&
		mtk_crtc->panel_ext->params->dyn_fps.switch_en == 1 &&
		mtk_crtc->panel_ext->params->dyn_fps.vact_timing_fps != 0)
		vrefresh = mtk_crtc->panel_ext->params->dyn_fps.vact_timing_fps;
	else
		vrefresh = drm_mode_vrefresh(&crtc->state->adjusted_mode);

	/* Get ratio_tmp */
	output_comp = mtk_ddp_comp_request_output(mtk_crtc);
	if (output_comp && output_comp->funcs && output_comp->funcs->io_cmd)
		output_comp->funcs->io_cmd(output_comp, NULL,
			DSI_GET_TIMING, &mode);

	if (mode && output_comp && !(mtk_dsi_is_cmd_mode(output_comp))) {
		vtotal = mode->vtotal;
		vact = mode->vdisplay;
		if (vact > 0)
			ratio_tmp = vtotal * 100 / vact;
		else
			ratio_tmp = 125;  // Default ratio for invalid vact
	} else {
		ratio_tmp = 125;
	}

	/* Calculate max_peak_bw based on display mode */
	max_peak_bw = (unsigned long long)crtc->state->adjusted_mode.vdisplay *
		crtc->state->adjusted_mode.hdisplay;

	/* Assume 4 bytes per pixel (32 bpp) for bandwidth calculation */
	max_peak_bw *= 4;

	do_div(max_peak_bw, 1000);
	max_peak_bw *= ratio_tmp;
	do_div(max_peak_bw, 100);
	max_peak_bw = max_peak_bw * vrefresh;
	do_div(max_peak_bw, 1000);

	return (unsigned int)max_peak_bw;
}
