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

#ifndef DRM_CMDQ_DISABLE
#include <linux/soc/mediatek/mtk-cmdq-ext.h>
#else
#include "mtk-cmdq-ext.h"
#endif

#include "../mtk_dump.h"
#include "../mtk_drm_crtc.h"
#include "../mtk_drm_drv.h"
#include "../mtk_drm_ddp_comp.h"
#include "../mtk_drm_mmp.h"
#include "../mtk_disp_vidle.h"
#include "mtk_disp_bif.h"
#include "mtk_disp_bif_debug.h"
#include "mtk_disp_bif_slbc.h"
#include "mtk_disp_bif_platform.h"

/* BIF operation mode:: bif_mode
 * -1: Force disable BIF
 *  0: Auto (decide by platform)
 *  1: Enable BIF in HS-IDLE
 *  2: Enable BIF in all scenarios
 */
int bif_mode;
module_param(bif_mode, int, 0644);


/* Check if BIF component should be skipped (NULL or VIRTUAL type) */
#define IS_BIF_COMP_SKIP(comp) \
	(!(comp) || mtk_ddp_comp_get_type((comp)->id) == MTK_DISP_VIRTUAL)

/* ========== Common BIF Functions ========== */

bool mtk_crtc_support_bif(struct mtk_drm_crtc *mtk_crtc)
{
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;
	const struct mtk_bif_platform_config *config;

	config = mtk_bif_get_platform_config(priv);
	return config ? config->support_bif : false;
}

bool bif_support_mode_by_dts(struct mtk_drm_private *priv)
{
	return (priv) ? priv->bif_support_mode : false;
}

int bif_enabled(struct drm_crtc *crtc)
{
	int crtc_index = 0;
	struct mtk_drm_crtc *mtk_crtc = NULL;

	if (unlikely(!crtc || !crtc->dev))
		return 0;

	if (get_bif_mode() < 0) {
		DDPMSG("BIF_FORCE_DISABLE\n");
		return 0;
	}

	mtk_crtc = to_mtk_crtc(crtc);
	if (unlikely(!mtk_crtc || !mtk_crtc->bif_info || !mtk_crtc->bif_info->config || !mtk_crtc->bif_info->slbc_ctx))
		return 0;

	if (!mtk_crtc_support_bif(mtk_crtc))
		return 0;
	if (mtk_crtc->bif_info->bif_enable == BIF_DISABLE)
		return 0;
	if (!mtk_drm_lcm_is_connect(mtk_crtc))
		return 0;
	if (mtk_crtc->sec_on)
		return 0;
	if (!mtk_crtc->bif_info->config->align_by_dma && !mtk_crtc->bif_info->wdma_offset)
		return 0;

	crtc_index = drm_crtc_index(crtc);
	if (crtc_index) {
		DDPDBG("%s:invalid crtc:0x%p, index:%d\n", __func__, crtc, crtc_index);
		return 0;
	}
	if (mtk_crtc_is_frame_trigger_mode(crtc))
		return 0;

	return mtk_crtc->bif_info->bif_enable;
}

void set_bif_enable(struct drm_crtc *crtc, bool en, int line)
{
	struct mtk_drm_private *priv = NULL;
	struct mtk_drm_crtc *mtk_crtc = NULL;

	if (!crtc)
		return;

	if (!crtc->dev)
		return;

	priv = crtc->dev->dev_private;
	if (!priv)
		return;

	if (!bif_support_mode_by_dts(priv))
		return;

	mtk_crtc = to_mtk_crtc(crtc);

	if (!mtk_crtc)
		return;
	if (!mtk_crtc->bif_info)
		return;
	if (en) {
		if (!mtk_crtc->bif_info->bif_enable && mtk_drm_crtc_subsys_pwr_check(priv)) {
			DDPMSG("set BIF_ENABLE(%d)\n", line);
			mtk_crtc->bif_info->bif_enable = bif_support_mode_by_dts(priv);
		}
	} else {
		mtk_crtc->bif_info->bif_enable = BIF_DISABLE;
		CRTC_MMP_MARK(0, bif_src_release, 0xFFFFFFFF, line);
		DDPMSG("set BIF_DISABLE(%d)\n", line);
	}
}

enum BIF_STAGE get_bif_stage(struct mtk_drm_crtc *mtk_crtc)
{
	if (!mtk_crtc)
		return BIF_UNKNOWN_MODE;
	if (!mtk_crtc->bif_info)
		return BIF_UNKNOWN_MODE;

	return mtk_crtc->bif_info->stage;
}

static void set_bif_stage(struct mtk_drm_crtc *mtk_crtc, enum BIF_STAGE stage)
{
	if (!mtk_crtc)
		return;
	if (!mtk_crtc->bif_info)
		return;

	mtk_crtc->bif_info->stage = stage;
}

static void mtk_crtc_bif_smi_config(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle, bool en)
{
	if (!mtk_crtc || !mtk_crtc->bif_info || !handle)
		return;

	if (en) {
		if (mtk_crtc->bif_info->read_comp)
			cmdq_pkt_write(handle, mtk_crtc->bif_info->read_comp->cmdq_base,
				mtk_crtc->bif_info->read_comp->larb_cons[0], GENMASK(19, 16), GENMASK(19, 16));
		if (mtk_crtc->bif_info->wb_comp)
			cmdq_pkt_write(handle, mtk_crtc->bif_info->wb_comp->cmdq_base,
				mtk_crtc->bif_info->wb_comp->larb_cons[0], GENMASK(19, 16), GENMASK(19, 16));
	} else {
		if (mtk_crtc->bif_info->read_comp)
			cmdq_pkt_write(handle, mtk_crtc->bif_info->read_comp->cmdq_base,
				mtk_crtc->bif_info->read_comp->larb_cons[0], 0x0, GENMASK(19, 16));
		if (mtk_crtc->bif_info->wb_comp)
			cmdq_pkt_write(handle, mtk_crtc->bif_info->wb_comp->cmdq_base,
				mtk_crtc->bif_info->wb_comp->larb_cons[0], 0x0, GENMASK(19, 16));
	}
}

static void mtk_crtc_bif_restore_path_mutex(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle)
{
	struct mtk_disp_mutex *mutex = NULL;
	struct mtk_ddp *ddp = NULL;
	unsigned int mutex_id = 0;
	struct mtk_bif_info *bif_info = mtk_crtc->bif_info;


	if (!bif_info)
		return;

	mutex = mtk_crtc->mutex[mutex_id];
	if (!mutex) {
		DDPPR_ERR("%s: mutex[%d] is NULL\n", __func__, mutex_id);
		return;
	}
	ddp = container_of(mutex, struct mtk_ddp, mutex[mutex->id]);
	if (&ddp->mutex[mutex->id] != mutex)
		DDPAEE("%s:%d, invalid mutex:(%p,%p) id:%d\n",
			__func__, __LINE__,
			&ddp->mutex[mutex->id], mutex, mutex->id);

	if (!ddp || !ddp->ovlsys0_regs_pa || !ddp->ovlsys1_regs_pa || !ddp->regs_pa || !ddp->side_regs_pa) {
		DDPPR_ERR("%s: invalid ddp pointers\n", __func__);
		return;
	}

	DDPDBG("bif_rs_m,ovlsys_0_0:0x%x,ovlsys_0_1:0x%x,ovlsys_1_0:0x%x,ovlsys_1_1:0x%x\n",
		mtk_crtc->bif_info->ovlsys_0[0], mtk_crtc->bif_info->ovlsys_0[1],
		mtk_crtc->bif_info->ovlsys_1[0], mtk_crtc->bif_info->ovlsys_1[1]);
	DDPDBG("bif_rs_m,dispsys_0_0:0x%x,dispsys_0_1:0x%x,dispsys_1_0:0x%x,dispsys_1_1:0x%x\n",
		mtk_crtc->bif_info->dispsys_0[0], mtk_crtc->bif_info->dispsys_0[1],
		mtk_crtc->bif_info->dispsys_1[0], mtk_crtc->bif_info->dispsys_1[1]);

	cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
		ddp->ovlsys0_regs_pa + DISP_REG_MUTEX_MOD(0, ddp->data, mutex->id),
		mtk_crtc->bif_info->ovlsys_0[0], ~0);
	cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
		ddp->ovlsys0_regs_pa + DISP_REG_MUTEX_MOD(1, ddp->data, mutex->id),
		mtk_crtc->bif_info->ovlsys_0[1], ~0);

	cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
		ddp->ovlsys1_regs_pa + DISP_REG_MUTEX_MOD(0, ddp->data, mutex->id),
		mtk_crtc->bif_info->ovlsys_1[0], ~0);
	cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
		ddp->ovlsys1_regs_pa + DISP_REG_MUTEX_MOD(1, ddp->data, mutex->id),
		mtk_crtc->bif_info->ovlsys_1[1], ~0);

	cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
		ddp->regs_pa + DISP_REG_MUTEX_MOD(0, ddp->data, mutex->id),
		mtk_crtc->bif_info->dispsys_0[0], ~0);
	cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
		ddp->regs_pa + DISP_REG_MUTEX_MOD(1, ddp->data, mutex->id),
		mtk_crtc->bif_info->dispsys_0[1], ~0);

	cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
		ddp->side_regs_pa + DISP_REG_MUTEX_MOD(0, ddp->data, mutex->id),
		mtk_crtc->bif_info->dispsys_1[0], ~0);
	cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
		ddp->side_regs_pa + DISP_REG_MUTEX_MOD(1, ddp->data, mutex->id),
		mtk_crtc->bif_info->dispsys_1[1], ~0);

	mtk_crtc_bif_smi_config(mtk_crtc, handle, false);
}

static void mtk_crtc_bif_backup_path_mutex(struct mtk_drm_crtc *mtk_crtc)
{
	struct mtk_disp_mutex *mutex = NULL;
	struct mtk_ddp *ddp = NULL;
	unsigned int mutex_id = 0;
	bool racing_en;

	if (!mtk_crtc->bif_info)
		return;

	racing_en = mtk_crtc->bif_info->racing_en;
	if (racing_en)
		return;

	mutex = mtk_crtc->mutex[mutex_id];
	if (!mutex) {
		DDPPR_ERR("%s: mutex[%d] is NULL\n", __func__, mutex_id);
		return;
	}
	ddp = container_of(mutex, struct mtk_ddp, mutex[mutex->id]);
	if (&ddp->mutex[mutex->id] != mutex)
		DDPAEE("%s:%d, invalid mutex:(%p,%p) id:%d\n",
			__func__, __LINE__,
			&ddp->mutex[mutex->id], mutex, mutex->id);

	mtk_crtc->bif_info->ovlsys_0[0] = readl(ddp->ovlsys0_regs + DISP_REG_MUTEX_MOD(0, ddp->data, mutex->id));
	mtk_crtc->bif_info->ovlsys_0[1] = readl(ddp->ovlsys0_regs + DISP_REG_MUTEX_MOD(1, ddp->data, mutex->id));
	mtk_crtc->bif_info->ovlsys_1[0] = readl(ddp->ovlsys1_regs + DISP_REG_MUTEX_MOD(0, ddp->data, mutex->id));
	mtk_crtc->bif_info->ovlsys_1[1] = readl(ddp->ovlsys1_regs + DISP_REG_MUTEX_MOD(1, ddp->data, mutex->id));
	mtk_crtc->bif_info->dispsys_0[0] = readl(ddp->regs + DISP_REG_MUTEX_MOD(0, ddp->data, mutex->id));
	mtk_crtc->bif_info->dispsys_0[1] = readl(ddp->regs + DISP_REG_MUTEX_MOD(1, ddp->data, mutex->id));
	mtk_crtc->bif_info->dispsys_1[0] = readl(ddp->side_regs + DISP_REG_MUTEX_MOD(0, ddp->data, mutex->id));
	mtk_crtc->bif_info->dispsys_1[1] = readl(ddp->side_regs + DISP_REG_MUTEX_MOD(1, ddp->data, mutex->id));

	DDPDBG("bif_bk_m,ovlsys_0_0:0x%x,ovlsys_0_1:0x%x,ovlsys_1_0:0x%x,ovlsys_1_1:0x%x\n",
		mtk_crtc->bif_info->ovlsys_0[0],  mtk_crtc->bif_info->ovlsys_0[1],
		mtk_crtc->bif_info->ovlsys_1[0], mtk_crtc->bif_info->ovlsys_1[1]);
	DDPDBG("bif_bk_m,dispsys_0_0:0x%x,dispsys_0_1:0x%x,dispsys_1_0:0x%x,dispsys_1_1:0x%x\n",
		mtk_crtc->bif_info->dispsys_0[0], mtk_crtc->bif_info->dispsys_0[1],
		mtk_crtc->bif_info->dispsys_1[0], mtk_crtc->bif_info->dispsys_1[1]);

}

void mtk_crtc_bif_set_comp_bw(struct mtk_drm_crtc *mtk_crtc, struct mtk_ddp_comp *comp, bool zero)
{
	// bandwidth setting
	int bpp;
	uint32_t format = DRM_FORMAT_RGB888;
	unsigned long long bw_base = 0;

	if (!zero) {
		bpp = mtk_get_format_bpp(format);
		bw_base = mtk_drm_primary_frame_bw(&mtk_crtc->base);
		bw_base = div_u64(bw_base, 4) * bpp;
	}

	if (comp) {
		mtk_ddp_comp_io_cmd(comp, NULL, PMQOS_SET_HRT_BW, &bw_base);
		comp->hrt_bw = bw_base;
	}
}

static void mtk_crtc_bif_keep_read_path(struct drm_crtc *crtc, struct cmdq_pkt *handle)
{
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	struct mtk_bif_info *bif_info = mtk_crtc->bif_info;

	if (!priv) {
		DDPPR_ERR("%s: priv error\n", __func__);
		return;
	}

	if (!bif_info || !bif_info->ops) {
		DDPPR_ERR("%s: bif_info or ops error\n", __func__);
		return;
	}

	if (bif_info->ops->racing_config)
		bif_info->ops->racing_config(handle, mtk_crtc, false);

	if (bif_info->ops->read_path_mutex)
		bif_info->ops->read_path_mutex(mtk_crtc, handle);
}

static void mtk_crtc_bif_enable_mutex(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle, bool en)
{
	int i;
	struct mtk_ddp_comp *comp = NULL;
	struct mtk_crtc_ddp_ctx *ddp_ctx = &mtk_crtc->ddp_ctx[mtk_crtc->ddp_mode];

	for (i = 0; i < ddp_ctx->bif_write_comp_nr; i++) {
		comp = ddp_ctx->bif_write_comp[i];

		if (IS_BIF_COMP_SKIP(comp))
			continue;

		DDPDBG("%s,comp:%s\n", __func__, mtk_dump_comp_str(comp));

		if (handle) {
			if (en)
				mtk_disp_mutex_add_comp_with_cmdq(mtk_crtc, comp->id, false, handle, 0);
			else
				mtk_disp_mutex_remove_comp_with_cmdq(mtk_crtc, comp->id, handle, 0);
		} else {
			if (en)
				mtk_disp_mutex_add_comp(mtk_crtc->mutex[0], comp->id);
			else
				mtk_disp_mutex_remove_comp(mtk_crtc->mutex[0], comp->id);
		}
	}

	for (i = 0; i < ddp_ctx->bif_read_comp_nr; i++) {
		comp = ddp_ctx->bif_read_comp[i];

		if (IS_BIF_COMP_SKIP(comp))
			continue;

		DDPDBG("%s,comp:%s\n", __func__, mtk_dump_comp_str(comp));

		if (handle) {
			if (en)
				mtk_disp_mutex_add_comp_with_cmdq(mtk_crtc, comp->id, false, handle, 0);
			else
				mtk_disp_mutex_remove_comp_with_cmdq(mtk_crtc, comp->id, handle, 0);
		} else {
			if (en)
				mtk_disp_mutex_add_comp(mtk_crtc->mutex[0], comp->id);
			else
				mtk_disp_mutex_remove_comp(mtk_crtc->mutex[0], comp->id);
		}
	}
	DDPBIF("%s -\n", __func__);
}

static void mtk_crtc_bif_enable_racing(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle)
{
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_bif_info *bif_info = mtk_crtc->bif_info;
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	int bpp;
	unsigned long long bw_base;
	uint32_t format = DRM_FORMAT_RGB888;

	DDPBIF("%s,w:%s,r:%s\n", __func__,
		mtk_dump_comp_str(bif_info->wb_comp), mtk_dump_comp_str(bif_info->read_comp));

	mtk_crtc_bif_smi_config(mtk_crtc, handle, true);
	mtk_crtc_bif_set_comp_bw(mtk_crtc, bif_info->wb_comp, false);
	mtk_crtc_bif_set_comp_bw(mtk_crtc, bif_info->read_comp, false);

	if ((bif_enabled(crtc) == BIF_HS_IDLE) && bif_info->ops &&
	    bif_info->ops->path_insert)
		bif_info->ops->path_insert(mtk_crtc, handle);

	if (priv && bif_info->dsc_comp) {
		struct mtk_ddp_comp *dsc_comp = priv->ddp_comp[DDP_COMPONENT_DSC0];

		mtk_disp_mutex_remove_comp_with_cmdq(mtk_crtc, dsc_comp->id, handle, 0);
	}
	mtk_crtc_bif_enable_mutex(mtk_crtc, handle, true);

	if (bif_info->ops && bif_info->ops->racing_config)
		bif_info->ops->racing_config(handle, mtk_crtc, true);
}

void mtk_bif_info_init(struct mtk_drm_crtc *mtk_crtc)
{
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;
	struct mtk_bif_info *bif_info = NULL;

	if (!mtk_crtc_support_bif(mtk_crtc))
		return;

	if (!mtk_crtc->bif_info) {
		mtk_crtc->bif_info = kzalloc(sizeof(struct mtk_bif_info), GFP_KERNEL);
		DDPBIF("%s: need allocate memory\n", __func__);
	}

	if (!mtk_crtc->bif_info) {
		DDPPR_ERR("%s: bif_info allocate memory fail\n", __func__);
		return;
	}

	bif_info = mtk_crtc->bif_info;

	/* Initialize platform configuration and operations */
	bif_info->config = mtk_bif_get_platform_config(priv);
	bif_info->ops = mtk_bif_get_platform_ops(priv);

	if (!bif_info->config || !bif_info->ops) {
		DDPPR_ERR("%s: failed to get platform config/ops\n", __func__);
		kfree(mtk_crtc->bif_info);
		mtk_crtc->bif_info = NULL;
		return;
	}

	if (mtk_bif_slbc_init(mtk_crtc) < 0)
		return;

	init_waitqueue_head(&bif_info->bif_task_wq);
	atomic_set(&bif_info->bif_release, 0);
	wake_up_process(bif_info->bif_task);

	mtk_update_bif_roi(mtk_crtc);

	DDPBIF("%s,lcm:%dx%d\n", __func__, mtk_crtc->bif_info->lcm_width, mtk_crtc->bif_info->lcm_height);
}

void mtk_bif_info_deinit(struct mtk_drm_crtc *mtk_crtc)
{
	struct mtk_bif_info *bif_info = mtk_crtc->bif_info;

	if (!bif_info)
		return;

	/* Stop kthread if exists */
	if (bif_info->bif_task) {
		kthread_stop(bif_info->bif_task);
		bif_info->bif_task = NULL;
	}

	mtk_bif_slbc_deinit(mtk_crtc);

	/* Free bif_info */
	kfree(mtk_crtc->bif_info);
	mtk_crtc->bif_info = NULL;

	DDPBIF("%s: BIF info cleanup done\n", __func__);
}

void mtk_update_bif_roi(struct mtk_drm_crtc *mtk_crtc)
{
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_bif_info *bif_info;
	unsigned int align;
	unsigned int w = 0, w_dsc = 0, h = 0;
	int crtc_idx = drm_crtc_index(crtc);

	if (!mtk_crtc->bif_info) {
		DDPPR_ERR("%s: bif_info_null fail\n", __func__);
		return;
	}

	if (crtc_idx != 0) {
		set_bif_enable(crtc, false, __LINE__);
		DDPPR_ERR("%s:error,only suppot crtc 0\n", __func__);
		return;
	}

	bif_info = mtk_crtc->bif_info;

	if (!bif_info->config) {
		DDPPR_ERR("%s: bif_info->config is NULL\n", __func__);
		return;
	}

	align = bif_info->config->wdma_limit;
	w = mtk_crtc_get_width_by_comp(__func__, crtc, NULL, true);
	h = mtk_crtc_get_height_by_comp(__func__, crtc, NULL, true);
	w_dsc = (w + 3 - 1)/3;// width_floor after dsc

	if (align)
		bif_info->wdma_offset = (align - (w_dsc%align)) % align;

	if ((get_bif_mode() < 0) || (!bif_info->config->align_by_dma &&
		((w != bif_info->lcm_width) || (h != bif_info->lcm_height)
		|| (bif_info->wdma_offset == 0)))) {
		set_bif_enable(crtc, false, __LINE__);
		return;
	}

	/* w/ dsc, 3:dsc_compress_rate */
	if (bif_info->config->align_by_dma)
		bif_info->src_roi.width = w_dsc;
	else
		bif_info->src_roi.width = w_dsc + bif_info->wdma_offset;

	bif_info->src_roi.height = h;
	DDPBIF("%s,{%dx%d:%d)\n", __func__,
		bif_info->src_roi.width, bif_info->src_roi.height, bif_info->wdma_offset);

	if (get_bif_mode()) {
		bif_info->bif_enable = get_bif_mode();
		DDPMSG("%s,force mode:%d\n", __func__, bif_info->bif_enable);
		mtk_bif_data_init(mtk_crtc, mtk_crtc->base.dev, mtk_crtc->path_data, DDP_MAJOR);
		return;
	}

	set_bif_enable(crtc, true, __LINE__);
}

void mtk_bif_data_init(struct mtk_drm_crtc *mtk_crtc,
	struct drm_device *drm_dev, const struct mtk_crtc_path_data *path_data, int i)
{
	struct mtk_drm_private *priv = drm_dev->dev_private;
	struct device *dev = drm_dev->dev;
	enum mtk_ddp_comp_id comp_id;
	int j, p_mode;
	struct mtk_ddp_comp *comp;
	struct device_node *node;

	DDPBIF("%s,i:%d\n", __func__, i);
	mtk_crtc->ddp_ctx[i].bif_write_comp_nr = path_data->bif_write_path_len[i];
	mtk_crtc->ddp_ctx[i].bif_write_comp = devm_kmalloc_array(
		dev, path_data->bif_write_path_len[i],
		sizeof(struct mtk_ddp_comp *), GFP_KERNEL | __GFP_ZERO);

	mtk_crtc->ddp_ctx[i].bif_read_comp_nr = path_data->bif_read_path_len[i];
	mtk_crtc->ddp_ctx[i].bif_read_comp = devm_kmalloc_array(
		dev, path_data->bif_read_path_len[i],
		sizeof(struct mtk_ddp_comp *), GFP_KERNEL | __GFP_ZERO);


	for_each_bif_write_comp_id_in_path_data(comp_id, path_data, i, p_mode) {
		if (comp_id < 0) {
			DDPPR_ERR("%s: comp_id:%d error\n", __func__, comp_id);
			goto err;
		}

		if (mtk_ddp_comp_get_type(comp_id) == MTK_DISP_VIRTUAL) {
			struct mtk_ddp_comp *comp;

			comp = kzalloc(sizeof(*comp), GFP_KERNEL);
			if (!comp)
				goto err;
			comp->id = comp_id;
			mtk_crtc->ddp_ctx[p_mode].bif_write_comp[i] = comp;
			continue;
		}
		if (comp_id < 0) {
			DDPPR_ERR("%s: comp_id:%d error\n", __func__, comp_id);
			goto err;
		}
		node = priv->comp_node[comp_id];
		comp = priv->ddp_comp[comp_id];

		if (!comp) {
			dev_err(dev, "error, component %s not initialized\n",
				node->full_name);
			goto err;
		}
		mtk_crtc->ddp_ctx[p_mode].bif_write_comp[i] = comp;
	}

	for_each_bif_read_comp_id_in_path_data(comp_id, path_data, i, p_mode) {
		if (comp_id < 0) {
			DDPPR_ERR("%s: error comp_id:%d\n", __func__, comp_id);
			goto err;
		}

		if (mtk_ddp_comp_get_type(comp_id) == MTK_DISP_VIRTUAL) {
			struct mtk_ddp_comp *comp;

			comp = kzalloc(sizeof(*comp), GFP_KERNEL);
			if (!comp)
				goto err;
			comp->id = comp_id;
			mtk_crtc->ddp_ctx[p_mode].bif_read_comp[i] = comp;
			continue;
		}
		if (comp_id < 0) {
			DDPPR_ERR("%s: error comp_id:%d\n", __func__, comp_id);
			goto err;
		}
		node = priv->comp_node[comp_id];
		comp = priv->ddp_comp[comp_id];

		if (!comp) {
			dev_err(dev, "error, Component %s not initialized\n",
				node->full_name);
			goto err;
		}
		mtk_crtc->ddp_ctx[p_mode].bif_read_comp[i] = comp;
	}

	return;
err:
	set_bif_enable(&mtk_crtc->base, false, __LINE__);
	DDPPR_ERR("%s: error\n", __func__);
}

void mtk_bif_path_prepare(struct mtk_drm_crtc *mtk_crtc)
{
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_crtc_ddp_ctx *ddp_ctx = &mtk_crtc->ddp_ctx[mtk_crtc->ddp_mode];
	struct mtk_ddp_comp *comp, *tmp_comp;
	enum mtk_ddp_comp_id prev_id, next_id;
	int i = 0;

	if (!bif_enabled(crtc))
		return;

	for (i = 0; i < ddp_ctx->bif_write_comp_nr-1; i++) {
		comp = ddp_ctx->bif_write_comp[i];

		if (i == 0) {
			prev_id = DDP_COMPONENT_ID_MAX;
		} else {
			tmp_comp = ddp_ctx->bif_write_comp[i-1];
			prev_id = tmp_comp->id;
		}
		if (i < (ddp_ctx->bif_write_comp_nr-1)) {
			tmp_comp = ddp_ctx->bif_write_comp[i+1];
			next_id = tmp_comp ? tmp_comp->id : DDP_COMPONENT_ID_MAX;
		} else {
			next_id = DDP_COMPONENT_ID_MAX;
		}

		DDPDBG("%s,write path: %s --> %s --> %s\n", __func__,
			mtk_dump_comp_str_id(prev_id),
			mtk_dump_comp_str(comp),
			mtk_dump_comp_str_id(next_id));

		mtk_ddp_add_comp_to_path(mtk_crtc, comp, prev_id, next_id);
	}

	for (i = 0; i < ddp_ctx->bif_read_comp_nr-1; i++) {
		comp = ddp_ctx->bif_read_comp[i];

		if (i == 0) {
			prev_id = DDP_COMPONENT_ID_MAX;
		} else {
			tmp_comp = ddp_ctx->bif_read_comp[i-1];
			prev_id = tmp_comp->id;
		}

		if (i < (ddp_ctx->bif_read_comp_nr-1)) {
			tmp_comp = ddp_ctx->bif_read_comp[i+1];
			next_id = tmp_comp ? tmp_comp->id : DDP_COMPONENT_ID_MAX;
		} else {
			next_id = DDP_COMPONENT_ID_MAX;
		}

		DDPDBG("%s,read path:%s --> %s --> %s\n", __func__,
			mtk_dump_comp_str_id(prev_id),
			mtk_dump_comp_str(comp),
			mtk_dump_comp_str_id(next_id));

		mtk_ddp_add_comp_to_path(mtk_crtc, comp, prev_id, next_id);
	}
	DDPBIF("%s -\n", __func__);
}

void mtk_bif_ddp_comp_prepare(struct mtk_drm_crtc *mtk_crtc)
{
	struct mtk_crtc_ddp_ctx *ddp_ctx = &mtk_crtc->ddp_ctx[mtk_crtc->ddp_mode];
	struct mtk_ddp_comp *comp;
	int i;

	if (!mtk_crtc_support_bif(mtk_crtc))
		return;

	for (i = 0; i < ddp_ctx->bif_write_comp_nr; i++) {
		comp = ddp_ctx->bif_write_comp[i];

		if (IS_BIF_COMP_SKIP(comp))
			continue;

		mtk_ddp_comp_prepare(comp);
	}

	for (i = 0; i < ddp_ctx->bif_read_comp_nr; i++) {
		comp = ddp_ctx->bif_read_comp[i];

		if (IS_BIF_COMP_SKIP(comp))
			continue;

		mtk_ddp_comp_prepare(comp);
	}
}

void mtk_bif_ddp_comp_unprepare(struct mtk_drm_crtc *mtk_crtc)
{
	struct mtk_crtc_ddp_ctx *ddp_ctx = &mtk_crtc->ddp_ctx[mtk_crtc->ddp_mode];
	struct mtk_ddp_comp *comp;
	int i;

	if (!mtk_crtc_support_bif(mtk_crtc))
		return;

	for (i = 0; i < ddp_ctx->bif_write_comp_nr; i++) {
		comp = ddp_ctx->bif_write_comp[i];

		if (IS_BIF_COMP_SKIP(comp))
			continue;

		mtk_ddp_comp_unprepare(comp);
	}

	for (i = 0; i < ddp_ctx->bif_read_comp_nr; i++) {
		comp = ddp_ctx->bif_read_comp[i];

		if (IS_BIF_COMP_SKIP(comp))
			continue;

		mtk_ddp_comp_unprepare(comp);
	}
}

void mtk_attach_bif_comp(struct mtk_drm_crtc *mtk_crtc)
{
	struct mtk_crtc_ddp_ctx *ddp_ctx = &mtk_crtc->ddp_ctx[mtk_crtc->ddp_mode];
	struct mtk_ddp_comp *comp;
	int i;

	if (!mtk_crtc_support_bif(mtk_crtc))
		return;

	for (i = 0; i < ddp_ctx->bif_write_comp_nr; i++) {
		comp = ddp_ctx->bif_write_comp[i];
		if (comp)
			comp->mtk_crtc = mtk_crtc;
	}

	for (i = 0; i < ddp_ctx->bif_read_comp_nr; i++) {
		comp = ddp_ctx->bif_read_comp[i];
		if (comp)
			comp->mtk_crtc = mtk_crtc;
	}
}

enum BIF_STAGE mtk_bif_on_backup(struct mtk_drm_crtc *mtk_crtc, enum BIF_EN_MODE en_mode)
{
	if (en_mode != BIF_HS_IDLE)
		return BIF_UNKNOWN_MODE;
	mtk_crtc_bif_backup_path_mutex(mtk_crtc);
	mtk_bif_slbc_request(mtk_crtc, SLBC_REQUEST, __LINE__);
	return BIF_ON;
}

void mtk_bif_on_enter(struct drm_crtc *crtc, struct cmdq_pkt *handle, enum BIF_STAGE stage)
{
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	struct mtk_crtc_state *state = to_mtk_crtc_state(crtc->state);

	if (stage != BIF_ON)
		return;

	/* mtk_drm_vdo_mode_enter_idle
	 * wait frame done
	 * racing mode: DISP_SLOT_BIF_EN[BIF_RACING]
	 * wait frame done
	 * read mode: DISP_SLOT_BIF_EN[BIF_READ_MODE]
	 */
	if (mtk_crtc->bif_info && mtk_crtc->bif_info->slbc_ctx &&
	    atomic_read(&mtk_crtc->bif_info->slbc_ctx->sram_en)) {
		mtk_crtc_wait_frame_done(mtk_crtc, handle, DDP_FIRST_PATH, 0);
		cmdq_pkt_write_value_addr(handle,
			mtk_get_gce_backup_slot_pa(mtk_crtc, DISP_SLOT_BIF_EN), BIF_RACING, ~0);
		mtk_crtc_bif_enable_racing(mtk_crtc, handle);

		cmdq_pkt_clear_event(handle, mtk_crtc->bif_info->wb_frame_done_event);

		/* stop mml dl to make mml stop during hs idle */
		if (state->lye_state.mml_dl_lye) {
			struct mml_drm_ctx *mml_ctx = mtk_drm_get_mml_drm_ctx(crtc->dev, crtc);

			CRTC_MMP_MARK(0, mml_dbg, (unsigned long)handle, DISP_MML_IR_CLEAR);

			mml_drm_racing_stop_sync(mml_ctx, handle);
			DDPBIF("%s stop sync pkt %#lx\n", __func__, (unsigned long)handle);
		}

		cmdq_pkt_wfe(handle, mtk_crtc->bif_info->wb_frame_done_event);
		mtk_crtc_wait_frame_done(mtk_crtc, handle, DDP_FIRST_PATH, 0);
		mtk_crtc_bif_keep_read_path(crtc, handle);
		cmdq_pkt_write_value_addr(handle,
			mtk_get_gce_backup_slot_pa(mtk_crtc, DISP_SLOT_BIF_EN), BIF_READ_MODE, ~0);
	} else {
		set_bif_enable(crtc, false, __LINE__);
		CRTC_MMP_MARK(0, bif_slbc, 0xFFFFFFFF, 0xFFFFFFFF);
	}
}

void mtk_bif_on_source_release(struct drm_crtc *crtc, enum BIF_STAGE stage)
{
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);

	if (stage != BIF_ON)
		return;

	/* clr wdma bw */
	if (priv->power_state) {
		if (mtk_crtc->bif_info && mtk_crtc->bif_info->wb_comp)
			mtk_crtc_bif_set_comp_bw(mtk_crtc, mtk_crtc->bif_info->wb_comp, true);
	}

	if (mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_MMQOS_SUPPORT))
		mtk_disp_set_hrt_bw(mtk_crtc, 0);
	mtk_bif_apsrc_ddren_control(mtk_crtc, NULL, false);

	set_bif_stage(mtk_crtc, BIF_READ_MODE);
}

void mtk_bif_source_keep(struct drm_crtc *crtc)
{
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);

	mtk_bif_apsrc_ddren_control(mtk_crtc, NULL, true);
	if (mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_MMQOS_SUPPORT))
		mtk_disp_set_hrt_bw(mtk_crtc, mtk_crtc->qos_ctx->last_hrt_req);

	set_bif_stage(mtk_crtc, BIF_DEFAULT_MODE);
}

void mtk_bif_leave(struct drm_crtc *crtc, struct cmdq_pkt *handle)
{
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	struct mtk_crtc_state *state = to_mtk_crtc_state(crtc->state);

	CRTC_MMP_MARK(0, leave_idle, 0, (unsigned long)handle);

	/* restore mml dl task and sync with disp */
	if (state->lye_state.mml_dl_lye) {
		struct mml_drm_ctx *mml_ctx = mtk_drm_get_mml_drm_ctx(crtc->dev, crtc);

		if (mml_ctx) {
			DDPBIF("%s leave hs dl pkt %#lx\n",
				__func__, (unsigned long)handle);
			mtk_crtc->mml_cfg->info.disp_done_event = 0;
			mml_drm_submit(mml_ctx, mtk_crtc->mml_cfg, &mtk_crtc->mml_cb);
		}
	}

	mtk_crtc_wait_frame_done(mtk_crtc, handle, DDP_FIRST_PATH, 0);
	if (state->lye_state.mml_dl_lye) {
		struct mml_drm_ctx *mml_ctx = mtk_drm_get_mml_drm_ctx(crtc->dev, crtc);

		mml_drm_racing_config_sync(mml_ctx, handle, false);
	}

	if (mtk_crtc->bif_info && mtk_crtc->bif_info->ops &&
	    mtk_crtc->bif_info->ops->path_remove)
		mtk_crtc->bif_info->ops->path_remove(mtk_crtc, handle);

	mtk_crtc_bif_restore_path_mutex(mtk_crtc, handle);
	cmdq_pkt_write_value_addr(handle,
	mtk_get_gce_backup_slot_pa(mtk_crtc, DISP_SLOT_BIF_EN), BIF_DEFAULT_MODE, ~0);
}

void mtk_bif_apsrc_ddren_control(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle, bool en)
{
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_bif_info *bif_info = mtk_crtc->bif_info;

	if (get_bif_sodi_keep()) {
		DDPMSG("%s,resource return\n", __func__);
		return;
	}

	if (!bif_info || !bif_info->ops) {
		DDPPR_ERR("%s: bif_info or ops error\n", __func__);
		return;
	}

	if (en) {
		if (bif_info->ops->resource_ctrl)
			bif_info->ops->resource_ctrl(mtk_crtc, handle, en);

		if (bif_info->ops->sodi_config)
			bif_info->ops->sodi_config(mtk_crtc, handle, en);

		CRTC_MMP_EVENT_END(0, bif_src_release, 0, 0);
		drm_trace_tag_end("bif_read");
	} else {
		// enter read mode
		if (bif_info->ops->sodi_config)
			bif_info->ops->sodi_config(mtk_crtc, handle, en);

		if (bif_info->ops->resource_ctrl)
			bif_info->ops->resource_ctrl(mtk_crtc, handle, en);

		CRTC_MMP_EVENT_START(0, bif_src_release, 0, 0);
		drm_trace_tag_start("bif_read");
	}

	DDPBIF("%s(%d)\n", __func__, en);
}

void mtk_bif_comp_config(struct mtk_drm_crtc *mtk_crtc, struct mtk_ddp_config *cfg,
	struct cmdq_pkt *cmdq_handle)
{
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_ddp_comp *comp;
	struct mtk_crtc_ddp_ctx *ddp_ctx = &mtk_crtc->ddp_ctx[mtk_crtc->ddp_mode];
	struct mtk_bif_info *bif_info = mtk_crtc->bif_info;
	int i = 0;

	if (!bif_enabled(crtc))
		return;

	for (i = 0; i < ddp_ctx->bif_write_comp_nr; i++) {
		comp = ddp_ctx->bif_write_comp[i];

		if (IS_BIF_COMP_SKIP(comp))
			continue;

		if (mtk_ddp_comp_get_type(comp->id) == MTK_DISP_WDMA) {
			if (ddp_ctx->wb_fb)
				comp->fb = ddp_ctx->wb_fb;

			bif_info->wb_comp = comp;
			bif_info->wb_frame_done_event = get_comp_wait_event(mtk_crtc, comp);
		}

		if (mtk_ddp_comp_get_type(comp->id) == MTK_DISP_DSC)
			bif_info->dsc_comp = true;

		mtk_ddp_comp_bif_write_config(comp, cfg, cmdq_handle);
		mtk_ddp_comp_start(comp, cmdq_handle);
	}

	for (i = 0; i < ddp_ctx->bif_read_comp_nr; i++) {
		comp = ddp_ctx->bif_read_comp[i];

		if (IS_BIF_COMP_SKIP(comp))
			continue;

		if ((mtk_ddp_comp_get_type(comp->id) == MTK_DISP_MDP_RDMA) ||
			(mtk_ddp_comp_get_type(comp->id) == MTK_DISP_GDMA))
			bif_info->read_comp = comp;

		mtk_ddp_comp_bif_read_config(comp, cfg, cmdq_handle);
		mtk_ddp_comp_start(comp, cmdq_handle);
	}
	DDPBIF("%s,\n", __func__);
}

void mtk_bif_comp_stop(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *cmdq_handle)
{
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_ddp_comp *comp;
	struct mtk_crtc_ddp_ctx *ddp_ctx = &mtk_crtc->ddp_ctx[mtk_crtc->ddp_mode];
	int i = 0;

	if (!bif_enabled(crtc))
		return;

	for (i = 0; i < ddp_ctx->bif_write_comp_nr; i++) {
		comp = ddp_ctx->bif_write_comp[i];

		if (IS_BIF_COMP_SKIP(comp))
			continue;

		mtk_ddp_comp_stop(comp, cmdq_handle);
	}

	for (i = 0; i < ddp_ctx->bif_read_comp_nr; i++) {
		comp = ddp_ctx->bif_read_comp[i];

		if (IS_BIF_COMP_SKIP(comp))
			continue;

		mtk_ddp_comp_stop(comp, cmdq_handle);
	}
	DDPBIF("%s,\n", __func__);
}

void mtk_dump_bif_info(struct mtk_bif_info *bif_info, struct drm_crtc *crtc)
{
	int ret = 0;

	if (!bif_info)
		return;

	if (bif_info->slbc_ctx) {
		DDPFENCE("bif_enabled(%d)addr:0x%llx,sz:%llx (%dx%d)\n", bif_enabled(crtc),
			bif_info->slbc_ctx->sram_pa, bif_info->slbc_ctx->sram_size,
			bif_info->src_roi.width, bif_info->src_roi.height);
	} else {
		DDPFENCE("bif_enabled(%d) slbc_ctx not initialized\n", bif_enabled(crtc));
	}
}

void mtk_dump_bif_comp(struct mtk_drm_crtc *mtk_crtc)
{
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_crtc_ddp_ctx *ddp_ctx = &mtk_crtc->ddp_ctx[mtk_crtc->ddp_mode];
	int i;

	if (!bif_enabled(crtc))
		return;

	for (i = 0; i < ddp_ctx->bif_write_comp_nr; i++) {
		if (mtk_ddp_comp_get_type(ddp_ctx->bif_write_comp[i]->id) == MTK_DISP_VIRTUAL)
			continue;
		mtk_dump_reg(ddp_ctx->bif_write_comp[i]);
	}

	for (i = 0; i < ddp_ctx->bif_read_comp_nr; i++) {
		if (mtk_ddp_comp_get_type(ddp_ctx->bif_read_comp[i]->id) == MTK_DISP_VIRTUAL)
			continue;
		mtk_dump_reg(ddp_ctx->bif_read_comp[i]);
	}
}

void mtk_bif_read_dpc_stage(struct mtk_drm_crtc *mtk_crtc)
{
	if (get_bif_stage(mtk_crtc) == BIF_READ_MODE && mtk_crtc->bif_info &&
			mtk_crtc->bif_info->ops && mtk_crtc->bif_info->ops->resource_ctrl)
		mtk_vidle_bif_mtcmos_ctrl(0);
}
