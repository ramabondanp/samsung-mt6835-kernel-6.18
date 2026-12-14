// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#define THIS_FILE_PHASE_OUT_MTKFB
#define __INCLUDE_MTK_LOG_H_FROM_C_FILE__
#include "mtk_log.h"
#undef __INCLUDE_MTK_LOG_H_FROM_C_FILE__

#include <drm/drm_blend.h>
#include <drm/drm_framebuffer.h>
#include <linux/clk.h>
#include <linux/component.h>
#include <linux/of_device.h>
#include <linux/of_irq.h>
#include <linux/platform_device.h>
#include <linux/dma-mapping.h>
#include <linux/ratelimit.h>
#include <linux/iommu.h>
#include <arm/arm-smmu-v3/arm-smmu-v3.h>
#ifndef DRM_CMDQ_DISABLE
#include <linux/soc/mediatek/mtk-cmdq-ext.h>
#else
#include "mtk-cmdq-ext.h"
#endif

#include "mtk_drm_drv.h"
#include "mtk_drm_crtc.h"
#include "mtk_drm_ddp_comp.h"
#include "mtk_dump.h"
#include "mtk_layering_rule_base.h"
#include "mtk_rect.h"
#include "mtk_drm_mmp.h"
#include "mtk_drm_graphics_base.h"
#include "mtk_drm_helper.h"
#include "mtk_drm_drv.h"
#include "platform/mtk_ovl_exdma_reg.h"
#include "platform/mtk_disp_ovlsys_reg.h"
#include "mtk_disp_ovl_exdma.h"
#include "mtk_disp_pmqos.h"
#ifdef IF_ZERO
#include "mtk_iommu_ext.h"
#endif
#include "mtk_layer_layout_trace.h"
#include "mtk_drm_mmp.h"
#include "mtk_drm_gem.h"
#include "platform/mtk_drm_platform.h"

#include "slbc_ops.h"
#include "../mml/mtk-mml.h"
#include <soc/mediatek/smi.h>
#include "mtk-smmu-v3.h"

#define MAX_LAYER_NUM 1
struct mtk_ovl_backup_info {
	unsigned int layer;
	unsigned int layer_en;
	unsigned int con;
	dma_addr_t addr;
	unsigned int src_size;
	unsigned int src_pitch;
	unsigned int data_path_con;
};


/**
 * struct mtk_disp_ovl_virtual_exdma - DISP_OVL driver structure
 * @ddp_comp - structure containing type enum and hardware resources
 * @crtc - associated crtc to report vblank events to
 */
struct mtk_disp_ovl_virtual_exdma {
	struct mtk_ddp_comp ddp_comp;
	const struct mtk_disp_ovl_exdma_data *data;
	unsigned int underflow_cnt;
	bool ovl_dis;
	int bg_w, bg_h;
	struct clk *fbdc_clk;
	struct mtk_ovl_backup_info backup_info[MAX_LAYER_NUM];
	unsigned int set_partial_update;
	unsigned int roi_height;
};

#define CEILING(n, s) ((n) + ((s) - ((n) % (s))))

static inline struct mtk_disp_ovl_virtual_exdma *comp_to_ovl_virtual_exdma(struct mtk_ddp_comp *comp)
{
	return container_of(comp, struct mtk_disp_ovl_virtual_exdma, ddp_comp);
}


static void mtk_ovl_virtual_exdma_layer_off(struct mtk_ddp_comp *comp, unsigned int idx,
			      unsigned int ext_idx, struct cmdq_pkt *handle)
{

	if (!comp)
		return;

	DDPINFO("%s, %s pkt:%p idx:%d, ext_idx:%d\n", __func__,
		mtk_dump_comp_str(comp), handle, idx, ext_idx);


#if !IS_ENABLED(CONFIG_DRM_MEDIATEK_AUTO_YCT)
	if (comp->bind_comp)
		mtk_drm_crtc_exdma_ovl_path(comp->mtk_crtc, comp, comp->bind_comp->id, handle, true, false);

#endif

	if (comp && comp->bind_comp && comp->bind_comp->funcs
		&& comp->bind_comp->funcs->layer_off && !comp->bind_comp->blank_mode)
		comp->bind_comp->funcs->layer_off(comp->bind_comp, idx, ext_idx, handle);
}

static void mtk_ovl_virtual_exdma_broadcast_layer_off(struct mtk_ddp_comp *comp, unsigned int idx,
			      unsigned int ext_idx, struct cmdq_pkt *handle)
{
	struct mtk_drm_crtc *mtk_crtc = NULL;
	struct drm_crtc *crtc = NULL;
	struct mtk_drm_private *priv = NULL;

	if (!comp)
		return;

	mtk_crtc = comp->mtk_crtc;
	crtc = &mtk_crtc->base;
	priv= crtc->dev->dev_private;


	if (!mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_BROADCAST_CFG)){
		mtk_ovl_virtual_exdma_layer_off(comp, idx, ext_idx, handle);
		return;
	}

	if (drm_crtc_index(crtc) ||
			!mtk_crtc->mmsys_reg_data->ovlsys0_apb_broadcast) {
		mtk_ovl_virtual_exdma_layer_off(comp, idx, ext_idx, handle);
		return;
	}

	DDPINFO("%s, %s pkt:%p idx:%d, ext_idx:%d layer_idx_bit:0x%08x\n", __func__,
		mtk_dump_comp_str(comp), handle, idx, ext_idx, comp->layer_idx_bit);

#if !IS_ENABLED(CONFIG_DRM_MEDIATEK_AUTO_YCT)
	if (comp->bind_comp)
		mtk_drm_crtc_exdma_ovl_path(mtk_crtc, comp, comp->bind_comp->id, handle, true, false);
#endif

	if (comp && comp->bind_comp && comp->bind_comp->funcs
		&& comp->bind_comp->funcs->broadcast_layer_off && !comp->bind_comp->blank_mode)
		comp->bind_comp->funcs->broadcast_layer_off(comp->bind_comp, idx, ext_idx, handle);
}



static void mtk_ovl_virtual_exdma_layer_config(struct mtk_ddp_comp *comp, unsigned int idx,
				 struct mtk_plane_state *state,
				 struct cmdq_pkt *handle)
{
	struct mtk_disp_ovl_virtual_exdma *exdma = comp_to_ovl_virtual_exdma(comp);
	struct mtk_plane_pending_state *pending = &state->pending;
	int rotate = 0;
	unsigned int fmt = pending->format;
	unsigned int offset;
	unsigned int Ln_CLRFMT = 0, layer_src = 0, con = 0;
	unsigned int lye_idx = 0, ext_lye_idx = 0;
	unsigned int alpha = 0;
	unsigned int alpha_con = 1;
	unsigned int fmt_ex = 0;
	unsigned long long temp_bw, temp_peak_bw;
	unsigned int dim_color;
	struct drm_crtc *crtc;
	struct mtk_drm_crtc *mtk_crtc;
	struct mtk_crtc_state *mtk_crtc_state;
	unsigned int frame_idx;
	unsigned long alloc_id = state->prop_val[PLANE_PROP_BUFFER_ALLOC_ID];
	unsigned int avg_ratio = 0;
	struct mtk_drm_private *priv;
	unsigned long crtc_idx;
	int i = 0;
	unsigned int disp_reg_ovl_pitch = 0;
	unsigned int pixel_blend_mode = DRM_MODE_BLEND_PIXEL_NONE;
	unsigned int modifier = 0;
	unsigned int blender_id = 0;
	bool rpo_check_flag = false;
	unsigned int cmp_id = DDP_COMPONENT_ID_MAX;
	const u16 *regs = exdma->data->regs;
	const u32 *reg_fld = exdma->data->reg_fld;
	union mtk_addon_config addon_config;
	const struct mtk_mmsys_reg_data *reg_data;
	struct mtk_addon_module_data module_data;

	if (!comp)
		return;

	/* OVL comp might not attach to CRTC in layer_config(), need to check */
	if (unlikely(!comp->mtk_crtc)) {
		DDPMSG("[E] %s, %s has no CRTC\n", __func__, mtk_dump_comp_str(comp));
		return;
	}

	mtk_crtc = comp->mtk_crtc;
	crtc = &mtk_crtc->base;
	mtk_crtc_state = to_mtk_crtc_state(crtc->state);
	frame_idx = mtk_crtc_state->prop_val[CRTC_PROP_OVL_DSI_SEQ];
	priv = crtc->dev->dev_private;
	crtc_idx = (unsigned long)drm_crtc_index(crtc);
	blender_id = state->comp_state.blender_comp_id;
	reg_data = mtk_crtc->mmsys_reg_data;

	/* handle dim layer for compression flag & color dim*/
	if (fmt == DRM_FORMAT_C8) {
		pending->prop_val[PLANE_PROP_COMPRESS] = 0;
		dim_color = (unsigned int)pending->prop_val[PLANE_PROP_DIM_COLOR];
	} else {
		dim_color = 0xff000000;
	}

	DDPINFO("%s idx[%d] comp[%s] bind_comp[%s] matrix_idx[%u]\n", __func__,
		idx, mtk_dump_comp_str(comp), mtk_dump_comp_str(comp->bind_comp),
		pending->prop_val[PLANE_PROP_OVL_Y2R_MATRIX_IDX]);


#ifdef CONFIG_MTK_LCM_PHYSICAL_ROTATION_HW
	if (drm_crtc_index(crtc) == 0)
		rotate = 1;
#endif

	if (state->comp_state.comp_id) {
		lye_idx = state->comp_state.lye_id;
		ext_lye_idx = state->comp_state.ext_lye_id;
	} else
		lye_idx = idx;

	if (fmt == DRM_FORMAT_RGB332) {
		pending->enable = false;
		DDPINFO("%s: DRM_FORMAT_RGB332 not support, so skip it\n", __func__);
	}

	if (exdma->ovl_dis == true && pending->enable == true) {
		if (mtk_crtc_is_frame_trigger_mode(crtc))
			pending->enable = false;

		DDPMSG("%s, %s, idx:%d, lye_idx:%d, ext_idx:%d, en:%d\n",
			__func__, mtk_dump_comp_str_id(comp->id), idx, lye_idx,
			ext_lye_idx, pending->enable);
		exdma->ovl_dis = false;
	}

	if (!pending->enable)
		mtk_ovl_virtual_exdma_layer_off(comp, lye_idx, ext_lye_idx, handle);

	if (state->comp_state.layer_caps & (MTK_DISP_RSZ_LAYER))
		rpo_check_flag = true;

#if !IS_ENABLED(CONFIG_DRM_MEDIATEK_AUTO_YCT)
	if (blender_id)
		mtk_drm_crtc_exdma_ovl_path(mtk_crtc, comp, blender_id, handle, false, rpo_check_flag);
	else {
		mtk_drm_crtc_exdma_ovl_path(mtk_crtc, comp, comp->bind_comp->id, handle, false,
			rpo_check_flag);
		blender_id = comp->bind_comp->id;
	}
#endif

#define _LAYER_CONFIG_FMT \
	"%s %s idx:%d lye_idx:%d ext_idx:%d en:%d fmt:0x%x " \
	"addr:0x%lx compr:%d con:0x%x offset:0x%x lye_cap:%x mml:%d layer_src:%d\n"

	DDPINFO(_LAYER_CONFIG_FMT, __func__,
		mtk_dump_comp_str_id(comp->id), idx, lye_idx, ext_lye_idx,
		pending->enable, pending->format, (unsigned long)pending->addr,
		(unsigned int)pending->prop_val[PLANE_PROP_COMPRESS], con, offset,
		state->comp_state.layer_caps & (MTK_DISP_RSZ_LAYER | DISP_MML_CAPS_MASK),
		pending->mml_mode, layer_src);

	DDPINFO("%s alpha= 0x%x, con=0x%x, blend = 0x%x, reg_ovl_pitch=0x%x rpo[%d]\n",
		 __func__,
		alpha,
		alpha_con,
		pixel_blend_mode,
		disp_reg_ovl_pitch,
		rpo_check_flag);


	if (comp && comp->bind_comp && comp->bind_comp->funcs
		&& comp->bind_comp->funcs->layer_config && !comp->bind_comp->blank_mode)
		comp->bind_comp->funcs->layer_config(comp->bind_comp, idx, state, handle);

}


static const struct mtk_ddp_comp_funcs mtk_disp_ovl_virtual_exdma_funcs = {
	.config = NULL,
	.first_cfg = NULL,
//	.config_begin = mtk_ovl_exdma_config_begin,
	.start = NULL,
	.stop = NULL,
	.reset = NULL,
	.layer_on = NULL,
	.broadcast_layer_off = mtk_ovl_virtual_exdma_broadcast_layer_off,
	.layer_off = mtk_ovl_virtual_exdma_layer_off,
	.layer_config = mtk_ovl_virtual_exdma_layer_config,
	.addon_config = NULL,
	.io_cmd = NULL,
	.prepare = NULL,
	.unprepare = NULL,
	.connect = NULL,
	.config_trigger = NULL,
	.partial_update = NULL,
	.ddren_config = NULL,
};

static int mtk_disp_ovl_virtual_exdma_bind(struct device *dev, struct device *master,
			     void *data)
{
	struct mtk_disp_ovl_virtual_exdma *priv = dev_get_drvdata(dev);
	struct mtk_ddp_comp *comp = &priv->ddp_comp;
	struct drm_device *drm_dev = data;
	struct mtk_drm_private *private = drm_dev->dev_private;
	int ret;
	unsigned int bg_h, bg_w;
	void __iomem *baddr;
	char buf[50];

	DDPMSG("%s:%d\n", __func__, __LINE__);
	ret = mtk_ddp_comp_register(drm_dev, &priv->ddp_comp);
	if (ret < 0) {
		dev_err(dev, "%s:%d Failed to register component %s: %d\n",
			__func__, __LINE__, dev->of_node->full_name, ret);
		return ret;
	}

	return 0;
}

static void mtk_disp_ovl_virtual_exdma_unbind(struct device *dev, struct device *master,
				void *data)
{
	struct mtk_disp_ovl_virtual_exdma *priv = dev_get_drvdata(dev);
	struct drm_device *drm_dev = data;

	mtk_ddp_comp_unregister(drm_dev, &priv->ddp_comp);
}

static const struct component_ops mtk_disp_ovl_virtual_exdma_component_ops = {
	.bind = mtk_disp_ovl_virtual_exdma_bind, .unbind = mtk_disp_ovl_virtual_exdma_unbind,
};


static int mtk_disp_ovl_virtual_exdma_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mtk_disp_ovl_virtual_exdma *priv;
	enum mtk_ddp_comp_id comp_id;
	int irq, num_irqs;
	int ret, len;
	const __be32 *ranges = NULL;

	DDPMSG("%s+\n", __func__);
	priv = devm_kzalloc(dev, sizeof(*priv), GFP_KERNEL);
	if (!priv)
		return -ENOMEM;


	comp_id = mtk_ddp_comp_get_id(dev->of_node, MTK_OVL_VIRTUAL_EXDMA);
	if ((int)comp_id < 0) {
		dev_err(dev, "Failed to identify by alias: %d\n", comp_id);
		return comp_id;
	}

	DDPINFO("%s comp_id:%d\n", __func__, comp_id);

	ret = mtk_ddp_comp_init(dev, dev->of_node, &priv->ddp_comp, comp_id,
				&mtk_disp_ovl_virtual_exdma_funcs);
	if (ret) {
		dev_err(dev, "Failed to initialize component: %d\n", ret);
		return ret;
	}

	priv->data = of_device_get_match_data(dev);

	platform_set_drvdata(pdev, priv);

	ranges = of_get_property(dev->of_node, "dma-ranges", &len);
	if (ranges && priv->data && priv->data->is_support_34bits)
		ret = dma_set_mask_and_coherent(dev, DMA_BIT_MASK(34));

	ret = component_add(dev, &mtk_disp_ovl_virtual_exdma_component_ops);
	if (ret != 0) {
		dev_err(dev, "Failed to add component: %d\n", ret);
		mtk_ddp_comp_pm_disable(&priv->ddp_comp);
	}

	DDPMSG("%s- %d\n", __func__, comp_id);
	return ret;
}

static void mtk_disp_ovl_virtual_exdma_remove(struct platform_device *pdev)
{
	struct mtk_disp_ovl_virtual_exdma *priv = dev_get_drvdata(&pdev->dev);

	component_del(&pdev->dev, &mtk_disp_ovl_virtual_exdma_component_ops);
	DDPMSG("%s-\n", __func__);
	mtk_ddp_comp_pm_disable(&priv->ddp_comp);
}


static const struct mtk_disp_ovl_exdma_data mt6995_ovl_virtual_exdma_driver_data = {
	.addr = DISP_REG_OVL_ADDR_BASE,
	.el_addr_offset = 0x10,
	.el_hdr_addr_offset = 0x10,
	.fmt_rgb565_is_0 = true,
	.fmt_uyvy = 4U,
	.fmt_yuyv = 5U,
	.compr_info = NULL,
	.support_shadow = false,
	.need_bypass_shadow = true,
	.skip_larb_con = true,
	.preultra_th_dc = 0x3ff,
	.fifo_size = 1536,
	.issue_req_th_dl = 511,
	.issue_req_th_dc = 31,
	.issue_req_th_urg_dl = 255,
	.issue_req_th_urg_dc = 31,
	.greq_num_dl = 0x00FF,
	.stash_en = 0,
	.stash_cfg = 0x1,
	.is_support_34bits = true,
	.aid_per_layer_setting = true,
	.mmsys_mapping = NULL,
	.source_bpc = 10,
	//.is_right_ovl_comp = &is_right_ovl_comp_MT6985,
	.ovl_phy_mapping = NULL,
	.regs = ovl_exdma_regs_mt6995,
	.reg_fld = ovl_exdma_fld_mt6995,
	.apb_mcyc_rd = 0,
	.output_interlace = 0,
	.output_round = 0x2,
	.lead_time = 200,
	.stash_min_ostdl = 4,
	.afbc_header_min_ostdl = 5,
	.ovl_fifo_depth = 1536,
	.ovl_hdr_fifo_depth = 320,
};

static const struct of_device_id mtk_disp_ovl_virtual_exdma_driver_dt_match[] = {
	{.compatible = "mediatek,mt6995-disp-ovl-virtual-exdma",
	 .data = &mt6995_ovl_virtual_exdma_driver_data},
	{},
};
MODULE_DEVICE_TABLE(of, mtk_disp_ovl_virtual_exdma_driver_dt_match);

struct platform_driver mtk_ovl_virtual_exdma_driver = {
	.probe = mtk_disp_ovl_virtual_exdma_probe,
	.remove = mtk_disp_ovl_virtual_exdma_remove,
	.driver = {

			.name = "mediatek-disp-ovl-virtual-exdma",
			.owner = THIS_MODULE,
			.of_match_table = mtk_disp_ovl_virtual_exdma_driver_dt_match,
		},
};


