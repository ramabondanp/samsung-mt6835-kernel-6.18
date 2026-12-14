// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#define THIS_FILE_PHASE_OUT_MTKFB
#define __INCLUDE_MTK_LOG_H_FROM_C_FILE__
#include "mtk_log.h"
#undef __INCLUDE_MTK_LOG_H_FROM_C_FILE__

#include <linux/clk.h>
#include <linux/component.h>
#include <linux/of_device.h>
#include <linux/of_irq.h>
#include <linux/platform_device.h>
#include <linux/ratelimit.h>
#include <linux/module.h>
#include <linux/arm-smccc.h>
#include <linux/soc/mediatek/mtk_sip_svc.h>

#ifndef DRM_CMDQ_DISABLE
#include <linux/soc/mediatek/mtk-cmdq-ext.h>
#else
#include "mtk-cmdq-ext.h"
#endif

#include "../mtk_drm_crtc.h"
#include "../mtk_drm_drv.h"
#include "../mtk_drm_ddp_comp.h"
#include "../mtk_drm_ddp.h"
#include "mtk_disp_bif.h"
#include "mtk_disp_bif_platform.h"
#include "mtk_disp_bif_slbc.h"
#include "../mtk_disp_vidle.h"
#include "../mtk_disp_wla.h"


/* ========== Platform Configuration Tables ========== */

/* MT6991 Configuration */
static const struct mtk_bif_platform_config mt6991_bif_config = {
	.support_bif = false,
	.align_by_dma = 0,
	.wdma_limit = 16,
	.diff_thr = 16,
	.mutex_mod_0 = BIT(23),
	.mutex_mod_1 = BIT(12) | BIT(20),
};

static const struct mtk_bif_platform_ops mt6991_bif_ops = {
	.racing_config = mtk_disp_bif_racing_config,
	.read_path_mutex = mtk_disp_bif_keep_read_mutex_common,
	.path_insert = mtk_ddp_insert_bif_racing_MT6991,
	.path_remove = mtk_ddp_remove_bif_racing_MT6991,
	.resource_ctrl = mtk_disp_bif_resource_control_MT6991,
	.sodi_config = NULL,
};

/* MT6993 Configuration */
static const struct mtk_bif_platform_config mt6993_bif_config = {
	.support_bif = true,
	.align_by_dma = 0,
	.wdma_limit = 16,
	.diff_thr = 16,
	.mutex_mod_0 = 0,
	.mutex_mod_1 = BIT(0) | BIT(13) | BIT(19),
};

static const struct mtk_bif_platform_ops mt6993_bif_ops = {
	.racing_config = mtk_disp_bif_racing_config,
	.read_path_mutex = mtk_disp_bif_keep_read_mutex_common,
	.path_insert = mtk_ddp_insert_bif_racing_MT6993,
	.path_remove = mtk_ddp_remove_bif_racing_MT6993,
	.resource_ctrl = mtk_disp_bif_resource_control_MT6993,
	.sodi_config = mtk_disp_bif_sodi_config_MT6993,
};

/* MT6995 Configuration */
static const struct mtk_bif_platform_config mt6995_bif_config = {
	.support_bif = true,
	.align_by_dma = 1,
	.wdma_limit = 16,
	.diff_thr = 16,
	.mutex_mod_0 = 0,
	.mutex_mod_1 = BIT(1) | BIT(20),
};

static const struct mtk_bif_platform_ops mt6995_bif_ops = {
	.racing_config = mtk_disp_bif_racing_config,
	.read_path_mutex = mtk_disp_bif_keep_read_mutex_common,
	.path_insert = mtk_ddp_insert_bif_racing_MT6995,
	.path_remove = mtk_ddp_remove_bif_racing_MT6995,
	.resource_ctrl = mtk_disp_bif_resource_control_MT6995,
	.sodi_config = NULL,
};

/* Platform Configuration Query Functions */
const struct mtk_bif_platform_config *mtk_bif_get_platform_config(struct mtk_drm_private *priv)
{
	if (!priv || !priv->data)
		return NULL;

	if (priv->data->mmsys_id == MMSYS_MT6991)
		return &mt6991_bif_config;
	else if (priv->data->mmsys_id == MMSYS_MT6993)
		return &mt6993_bif_config;
	else if (priv->data->mmsys_id == MMSYS_MT6995)
		return &mt6995_bif_config;

	return NULL;
}

const struct mtk_bif_platform_ops *mtk_bif_get_platform_ops(struct mtk_drm_private *priv)
{
	if (!priv || !priv->data)
		return NULL;

	if (priv->data->mmsys_id == MMSYS_MT6991)
		return &mt6991_bif_ops;
	else if (priv->data->mmsys_id == MMSYS_MT6993)
		return &mt6993_bif_ops;
	else if (priv->data->mmsys_id == MMSYS_MT6995)
		return &mt6995_bif_ops;

	return NULL;
}

/* ========== Platform-Specific Implementations ========== */

void mtk_disp_bif_racing_config(struct cmdq_pkt *handle, struct mtk_drm_crtc *mtk_crtc, bool racing)
{
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;
	struct cmdq_base *cmdq_base = mtk_crtc->gce_obj.base;
	struct mtk_bif_info *bif_info = NULL;
	unsigned int bif_con = 0;

	if (!priv) {
		DDPPR_ERR("error,%s,priv null\n", __func__);
		return;
	}

	if (!mtk_crtc->bif_info) {
		DDPPR_ERR("error,%s,bif_info null\n", __func__);
		return;
	}

	bif_info = mtk_crtc->bif_info;
	if (bif_info->racing_en == racing)
		return;
	bif_info->racing_en = racing;

	if (!bif_info->slbc_ctx)
		return;

	if (!atomic_read(&bif_info->slbc_ctx->sram_en))
		goto none_racing_config;
	else {
		if (racing) {
			if (priv->side_config_regs) {
				bif_con = bif_info->slbc_ctx->sram_size;
				if (bif_info->config)
					bif_con |= (bif_info->config->diff_thr << 24);
				bif_con |= RG_BIF_EN;

				if (handle) {
					cmdq_pkt_write(handle, cmdq_base,
						priv->side_config_regs_pa + DISP1_BIF_CON, bif_con, ~0);
					cmdq_pkt_write(handle, cmdq_base,
						priv->side_config_regs_pa + DISP1_BIF_OFFSET_ADDR,
								bif_info->slbc_ctx->sram_pa, ~0);
				} else {
					writel_relaxed(bif_con, priv->side_config_regs + DISP1_BIF_CON);
					writel_relaxed(bif_info->slbc_ctx->sram_pa,
						priv->side_config_regs + DISP1_BIF_OFFSET_ADDR);
				}
			}
			DDPBIF("%s,sram_en:%d,racing:%d,BIF_CON:0x%x\n", __func__,
				atomic_read(&bif_info->slbc_ctx->sram_en), racing, bif_con);

			return;
		}
	}
none_racing_config:
	if (priv->side_config_regs) {
		if (handle) {
			cmdq_pkt_write(handle, cmdq_base,
				priv->side_config_regs_pa + DISP1_BIF_CON, 0, ~0);
			cmdq_pkt_write(handle, cmdq_base,
				priv->side_config_regs_pa + DISP1_BIF_OFFSET_ADDR, 0, ~0);
		} else {
			writel_relaxed(0, priv->side_config_regs + DISP1_BIF_CON);
			writel_relaxed(0, priv->side_config_regs + DISP1_BIF_OFFSET_ADDR);

		}
	}
	DDPBIF("%s,sram_en:%d,racing:%d\n", __func__, atomic_read(&bif_info->slbc_ctx->sram_en), racing);
}

/* ========== Common Platform Helper Functions ========== */

/**
 * mtk_disp_bif_keep_read_mutex_common - Common implementation for keeping read mutex
 * @mtk_crtc: MTK CRTC context
 * @handle: CMDQ packet handle (NULL for direct register write)
 */
void mtk_disp_bif_keep_read_mutex_common(
	struct mtk_drm_crtc *mtk_crtc,
	struct cmdq_pkt *handle)
{
	struct mtk_drm_private *priv = NULL;
	const struct mtk_bif_platform_config *config = NULL;
	struct mtk_disp_mutex *mutex = NULL;
	struct mtk_ddp *ddp = NULL;
	unsigned int mutex_id = 0;

	if (!mtk_crtc)
		return;

	priv = mtk_crtc->base.dev->dev_private;
	config = mtk_bif_get_platform_config(priv);
	if (!config)
		return;

	mutex = mtk_crtc->mutex[mutex_id];
	if (!mutex)
		return;

	ddp = container_of(mutex, struct mtk_ddp, mutex[mutex->id]);

	/* Validate mutex pointer */
	if (&ddp->mutex[mutex->id] != mutex) {
		DDPAEE("%s:%d, invalid mutex:(%p,%p) id:%d\n",
			__func__, __LINE__,
			&ddp->mutex[mutex->id], mutex, mutex->id);
		return;
	}

	/*
	 * Keep dispsys1 read path with platform-specific configuration
	 * Remove ovlsys/dispsys0 SOF
	 */
	if (handle) {
		/* Write to side_regs (dispsys1) with platform config */
		cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
			ddp->side_regs_pa + DISP_REG_MUTEX_MOD(0, ddp->data, mutex->id),
			config->mutex_mod_0, ~0);
		cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
			ddp->side_regs_pa + DISP_REG_MUTEX_MOD(1, ddp->data, mutex->id),
			config->mutex_mod_1, ~0);

		/* Remove ovlsys/dispsys0 sof */
		cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
			ddp->regs_pa + DISP_REG_MUTEX_MOD(0, ddp->data, mutex->id),
			0, ~0);
		cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
			ddp->regs_pa + DISP_REG_MUTEX_MOD(1, ddp->data, mutex->id),
			0, ~0);

		cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
			ddp->ovlsys0_regs_pa + DISP_REG_MUTEX_MOD(0, ddp->data, mutex->id),
			0, ~0);
		cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
			ddp->ovlsys0_regs_pa + DISP_REG_MUTEX_MOD(1, ddp->data, mutex->id),
			0, ~0);

		cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
			ddp->ovlsys1_regs_pa + DISP_REG_MUTEX_MOD(0, ddp->data, mutex->id),
			0, ~0);
		cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
			ddp->ovlsys1_regs_pa + DISP_REG_MUTEX_MOD(1, ddp->data, mutex->id),
			0, ~0);
	} else {
		/* Direct register write */
		writel_relaxed(config->mutex_mod_0,
			ddp->side_regs + DISP_REG_MUTEX_MOD(0, ddp->data, mutex->id));
		writel_relaxed(config->mutex_mod_1,
			ddp->side_regs + DISP_REG_MUTEX_MOD(1, ddp->data, mutex->id));

		writel_relaxed(0, ddp->regs + DISP_REG_MUTEX_MOD(0, ddp->data, mutex->id));
		writel_relaxed(0, ddp->regs + DISP_REG_MUTEX_MOD(1, ddp->data, mutex->id));

		writel_relaxed(0, ddp->ovlsys0_regs + DISP_REG_MUTEX_MOD(0, ddp->data, mutex->id));
		writel_relaxed(0, ddp->ovlsys0_regs + DISP_REG_MUTEX_MOD(1, ddp->data, mutex->id));

		writel_relaxed(0, ddp->ovlsys1_regs + DISP_REG_MUTEX_MOD(0, ddp->data, mutex->id));
		writel_relaxed(0, ddp->ovlsys1_regs + DISP_REG_MUTEX_MOD(1, ddp->data, mutex->id));
	}
}

/* ------------ MT6991 Platform Functions ------------ */
void mtk_disp_bif_resource_control_MT6991(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle, bool en)
{
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	struct mtk_crtc_state *mtk_crtc_state = to_mtk_crtc_state(crtc->state);
	struct mtk_ddp_comp *comp = NULL;
	int i = 0, j = 0, tgt_comp = 0;

	for_each_comp_in_crtc_path_bound(comp, mtk_crtc, i, j, 1)
		mtk_ddp_comp_ddren_config(comp, en, handle);

	if (priv->data->ovl_exdma_rule && mtk_crtc_state->lye_state.rpo_lye) {
		mtk_addon_get_comp(crtc, mtk_crtc_state->lye_state.rpo_lye, &tgt_comp, NULL);
		mtk_ddp_comp_ddren_config(priv->ddp_comp[tgt_comp], en, handle);
	}

	if (priv->data->ovl_exdma_rule && mtk_crtc_state->lye_state.mml_dl_lye) {
		mtk_addon_get_comp(crtc, mtk_crtc_state->lye_state.mml_dl_lye, &tgt_comp, NULL);
		mtk_ddp_comp_ddren_config(priv->ddp_comp[tgt_comp], en, handle);
	}

	mtk_vidle_bif_resource_ctrl(en, handle);
}

/* ------------ MT6993 Platform Functions ------------ */
void mtk_disp_bif_resource_control_MT6993(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle, bool en)
{
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv = crtc->dev->dev_private;

	mtk_vidle_bif_mtcmos_ctrl(en ? 2 : 1);
	mtk_vidle_bif_resource_ctrl(en, handle);

	if (priv->data->wla_config)
		priv->data->wla_config(crtc->dev, NULL, en, priv->side_config_regs);
}

void mtk_disp_bif_sodi_config_MT6993(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle, bool en)
{
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	unsigned int val = 0;

	if (handle == NULL) {
		if (en) {
			val = (readl(priv->side_config_regs + DISPSYS1_SODI_REQ_SEL));
			val &= ~ DISPSYS1_SODI_REQ_SEL_DSI0;
			writel_relaxed(val, priv->side_config_regs + DISPSYS1_SODI_REQ_SEL);
		} else {
			val = (readl(priv->side_config_regs + DISPSYS1_SODI_REQ_SEL));
			val |= DISPSYS1_SODI_REQ_SEL_DSI0;
			writel_relaxed(val, priv->side_config_regs + DISPSYS1_SODI_REQ_SEL);
		}
	}
}

/* ------------ MT6995 Platform Functions ------------ */
void mtk_disp_bif_resource_control_MT6995(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle, bool en)
{
	struct arm_smccc_res res;
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	struct mtk_ddp_comp *comp;
	enum DISP_WLA_MODE wla_mode;

	comp = priv->ddp_comp[DDP_COMPONENT_WLA];
	if (!comp) {
		DDPPR_ERR("%s: error, wla comp is NULL! Can't set ddren to %s mode\n",
					__func__, (en) ? "bif" : "subcomm");
		return;
	}

	/* enable/disable resource when leave/enter read mode
	 * en = 1: ddren to subcomm mode, request apsrc/emi/infra, release aov_req
	 * en = 0: ddren to bif mode, release apsrc/emi/infra, request aov_req
	 */
	wla_mode = (en) ? WLA_SUBCOMM_MODE : WLA_BIF_MODE;
	mtk_ddp_comp_io_cmd(comp, handle, WLA_SET_DDREN_MODE, &wla_mode);

	mtk_vidle_bif_resource_ctrl(en, handle);

	arm_smccc_smc(MTK_SIP_DISP_CONTROL, BIF_RES_CRTL, !en,
					0, 0, 0, 0, 0, &res);
	DDPBIF("%s: %s 'aov_bus' resource: 0x%lx-0x%lx\n",
			__func__, en ? "release" : "request", res.a0, res.a1);

}
