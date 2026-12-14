// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#define THIS_FILE_PHASE_OUT_MTKFB
#define __INCLUDE_MTK_LOG_H_FROM_C_FILE__
#include "mtk_log.h"
#undef __INCLUDE_MTK_LOG_H_FROM_C_FILE__

#include <linux/slab.h>
#include <linux/mutex.h>
#include <linux/atomic.h>

#include "../mtk_drm_mmp.h"
#include "../mtk_drm_trace.h"
#include "mtk_disp_bif.h"
#include "mtk_disp_bif_slbc.h"

static void mtk_bif_slbc_release_wq(struct mtk_drm_crtc *mtk_crtc)
{
	mtk_crtc_release_cmdq_pkt(mtk_crtc->bif_info->bif_pkt_info);
	mtk_crtc->bif_info->bif_pkt_info = NULL;

	if (mtk_bif_slbc_request(mtk_crtc, SLBC_RELEASE, __LINE__))
		mtk_crtc_bif_set_comp_bw(mtk_crtc, mtk_crtc->bif_info->read_comp, true);

	atomic_set(&mtk_crtc->bif_info->bif_release, 0);
}

static int mtk_bif_worker_kthread(void *data)
{
	struct mtk_drm_crtc *mtk_crtc = (struct mtk_drm_crtc *) data;
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct sched_param param = {.sched_priority = 94 };
	int ret;

	sched_setscheduler(current, SCHED_RR, &param);

	while (1) {
		ret = wait_event_interruptible(mtk_crtc->bif_info->bif_task_wq,
			atomic_read(&mtk_crtc->bif_info->bif_release));
		if (ret < 0)
			DDPPR_ERR("wait %s fail, ret=%d\n", __func__, ret);

		CRTC_MMP_EVENT_START(0, leave_idle, __LINE__, 0);
		mtk_bif_slbc_release_wq(mtk_crtc);
		CRTC_MMP_EVENT_END(0, leave_idle, __LINE__, 0);

		if (kthread_should_stop())
			break;
	}
	return 0;
}

/**
 * mtk_bif_slbc_init - Initialize SLBC context for BIF
 * @mtk_crtc: MTK CRTC instance
 *
 * Return: 0 on success, negative error code on failure
 */
int mtk_bif_slbc_init(struct mtk_drm_crtc *mtk_crtc)
{
	struct drm_crtc *crtc = &mtk_crtc->base;

	/* Allocate and initialize SLBC context */
	mtk_crtc->bif_info->slbc_ctx = kzalloc(sizeof(struct mtk_bif_slbc_ctx), GFP_KERNEL);
	if (!mtk_crtc->bif_info->slbc_ctx) {
		DDPPR_ERR("%s: slbc_ctx allocate memory fail\n", __func__);
		kfree(mtk_crtc->bif_info);
		mtk_crtc->bif_info = NULL;
		return -ENOMEM;
	}
	mutex_init(&mtk_crtc->bif_info->slbc_ctx->lock);

	mtk_crtc->bif_info->slbc_ctx->sram_data.uid = UID_BIF;
	mtk_crtc->bif_info->slbc_ctx->sram_data.type = TP_BUFFER;

	mtk_drm_crtc_get_panel_original_size(crtc,
		&mtk_crtc->bif_info->lcm_width, &mtk_crtc->bif_info->lcm_height);

	mtk_crtc->bif_info->bif_task = kthread_create(mtk_bif_worker_kthread, crtc, "bif_thd");
	if (IS_ERR(mtk_crtc->bif_info->bif_task)) {
		DDPPR_ERR("%s: kthread_create failed, err=%ld\n", __func__, PTR_ERR(mtk_crtc->bif_info->bif_task));
		mtk_crtc->bif_info->bif_task = NULL;
		if (mtk_crtc->bif_info->slbc_ctx) {
			mutex_destroy(&mtk_crtc->bif_info->slbc_ctx->lock);
			kfree(mtk_crtc->bif_info->slbc_ctx);
		}
		kfree(mtk_crtc->bif_info);
		mtk_crtc->bif_info = NULL;
		return -EFAULT;
	}

	return 0;
}

/**
 * mtk_bif_slbc_deinit - Clean up SLBC context for BIF
 * @mtk_crtc: MTK CRTC instance
 */
void mtk_bif_slbc_deinit(struct mtk_drm_crtc *mtk_crtc)
{
	/* Cleanup SLBC context */
	if (mtk_crtc->bif_info->slbc_ctx) {
		/* Release SLBC if still holding */
		if (atomic_read(&mtk_crtc->bif_info->slbc_ctx->sram_en)) {
			mtk_bif_slbc_request(mtk_crtc, SLBC_FORCE_RELEASE, __LINE__);
			atomic_set(&mtk_crtc->bif_info->slbc_ctx->sram_en, 0);
		}
		mutex_destroy(&mtk_crtc->bif_info->slbc_ctx->lock);
		kfree(mtk_crtc->bif_info->slbc_ctx);
		mtk_crtc->bif_info->slbc_ctx = NULL;
	}
}

static void bif_comp_init_pkt(struct mtk_drm_crtc *mtk_crtc)
{
	struct cmdq_pkt *handle = NULL;
	struct cmdq_client *client = mtk_crtc->gce_obj.client[CLIENT_CFG];

	mtk_crtc_pkt_create(&handle, &mtk_crtc->base, client);
	mtk_bif_comp_config(mtk_crtc, &mtk_crtc->bif_info->cfg, handle);
	cmdq_pkt_flush(handle);
	cmdq_pkt_destroy(handle);
	DDPFUNC("-\n", __func__);
}

bool mtk_bif_slbc_request(struct mtk_drm_crtc *mtk_crtc, enum BIF_SLBC slbc, int line)
{
	struct mtk_bif_info *bif_info = mtk_crtc->bif_info;
	struct mtk_bif_slbc_ctx *slbc_ctx;
	enum BIF_STAGE stage = get_bif_stage(mtk_crtc);

	if (!bif_info || !bif_info->slbc_ctx)
		return false;

	slbc_ctx = bif_info->slbc_ctx;

	if (slbc == SLBC_REQUEST) {
		if (atomic_read(&slbc_ctx->sram_en))
			return true;

		drm_trace_tag_start("bif_slbc_request");

		mutex_lock(&slbc_ctx->lock);
		if (slbc_request(&slbc_ctx->sram_data) < 0) {
			DDPPR_ERR("%s, slbc_request fail\n", __func__);
			atomic_set(&slbc_ctx->sram_en, 0);
			CRTC_MMP_MARK(0, bif_slbc, 0xFFFFFFFF, __LINE__);
			mutex_unlock(&slbc_ctx->lock);
			return false;
		}
		mutex_unlock(&slbc_ctx->lock);

		drm_trace_tag_end("bif_slbc_request");

		if (slbc_ctx->sram_size == 0) {
			slbc_ctx->sram_pa = (size_t) slbc_ctx->sram_data.paddr;
			slbc_ctx->sram_size = (size_t) slbc_ctx->sram_data.size;
			DDPBIF("%s,sram addr:0x%llx,sz:0x%llx\n", __func__,
				slbc_ctx->sram_pa, slbc_ctx->sram_size);
			bif_comp_init_pkt(mtk_crtc);
		}
		atomic_set(&slbc_ctx->sram_en, 1);
	} else {
		if (!atomic_read(&slbc_ctx->sram_en))
			return true;

		if (stage == BIF_READ_MODE)
			return true;

		if (slbc == SLBC_RELEASE) {
			unsigned int bif_status = 0;
			bool is_safe_to_release = false;

			DDP_MUTEX_LOCK_CONDITION(&mtk_crtc->lock, __func__, __LINE__, false);
			bif_status = readl(mtk_get_gce_backup_slot_va(mtk_crtc, DISP_SLOT_BIF_EN));
			DDP_MUTEX_UNLOCK_CONDITION(&mtk_crtc->lock, __func__, __LINE__, false);

			is_safe_to_release = (get_bif_stage(mtk_crtc) == BIF_DEFAULT_MODE) &&
				(bif_status == BIF_DEFAULT_MODE);

			if (!is_safe_to_release)
				return false;
		}

		atomic_set(&slbc_ctx->sram_en, 0);
		drm_trace_tag_start("bif_slbc_release");

		mutex_lock(&slbc_ctx->lock);
		if (slbc_release(&slbc_ctx->sram_data) < 0) {
			DDPPR_ERR("%s, slbc_release fail\n", __func__);
			CRTC_MMP_MARK(0, bif_slbc, 0xFFFFFFFF, __LINE__);
			mutex_unlock(&slbc_ctx->lock);
			return false;
		}
		mutex_unlock(&slbc_ctx->lock);

		drm_trace_tag_end("bif_slbc_release");
	}

	DDPBIF("%s[%d][ln:%d]\n", __func__, slbc, line);
	CRTC_MMP_MARK(0, bif_slbc, slbc, line);
	if (slbc == SLBC_REQUEST)
		CRTC_MMP_EVENT_START(0, bif_slbc, slbc, 0);
	else
		CRTC_MMP_EVENT_END(0, bif_slbc, slbc, 0);

	return true;
}
