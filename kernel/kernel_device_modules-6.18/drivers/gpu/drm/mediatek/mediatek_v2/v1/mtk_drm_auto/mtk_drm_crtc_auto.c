// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#if IS_ENABLED(CONFIG_DRM_MEDIATEK_AUTO)
#define THIS_FILE_PHASE_OUT_MTKFB
#define __INCLUDE_MTK_LOG_H_FROM_C_FILE__
#include "mtk_log.h"
#undef __INCLUDE_MTK_LOG_H_FROM_C_FILE__
#endif

#include <drm/drm_crtc.h>
#include <drm/drm_vblank.h>
#include <drm/drm_atomic_helper.h>
#include <drm/drm_atomic_uapi.h>
#include <drm/drm_crtc_helper.h>
#include <drm/drm_drv.h>
#include <drm/drm_plane.h>
#include <linux/videodev2.h>
#include <drm/drm_framebuffer.h>

#if IS_ENABLED(CONFIG_DRM_MEDIATEK_AUTO)
#include "mtk_drm_crtc.h"
#include "mtk_drm_ddp_comp.h"
#include "mtk_dump.h"
#include "mtk_drm_drv.h"
#include "mtk_drm_plane.h"
#include "mtk_drm_gem.h"
#include "mtk_drm_mmp.h"

#include "mtk_drm_ddp_comp_auto.h"
#include "mtk_drm_crtc_auto.h"
#include "mtk_drm_crtc_auto_guest.h"
#include "mtk_virtio_disp.h"

#include "mtk_drm_se.h"
#include "mtk_fence.h"
#include "mtk_sync.h"
#include "platform/mtk_drm_platform_auto.h"
#include <dt-bindings/disp/ddp_comp.h>

/*=======================================HOST===================================================*/
#if IS_ENABLED(CONFIG_DRM_MEDIATEK_AUTO_HOST)
static struct drm_device *g_drm_dev;

static bool mtk_drm_crtc_check_android_layer_on(struct drm_crtc *crtc)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	unsigned int i, j;
	struct mtk_ddp_comp *comp;

	/* check android exdma layer on or not */
	for_each_comp_in_cur_crtc_path(comp, mtk_crtc, i, j) {
		if (mtk_ddp_comp_is_rdma(comp) &&
		    mtk_ddp_comp_is_virt(comp) &&
		    mtk_ddp_comp_is_layer_on(comp)) {
			DDPMSG("%s CRTC%d comp %s is layer on\n",
				__func__, drm_crtc_index(crtc), mtk_dump_comp_str(comp));
			return true;
		}
	}

	return false;
}

static void mtk_drm_crtc_layer_off_logo_plane(struct drm_crtc *crtc)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);

	struct drm_crtc_state *crtc_state = NULL;
	struct mtk_crtc_state *mt_crtc_state = NULL;
	struct mtk_ddp_comp *comp = mtk_crtc->first_exdma;

	struct cmdq_pkt *cmdq_handle = NULL;

	if (mtk_crtc->logo_state != LOGO_INIT)
		return;

	/* keep logo layer on until android exdma layer not on,  */
	if (!mtk_drm_crtc_check_android_layer_on(crtc))
		return;

	crtc_state = crtc->state;
	if (!crtc_state) {
		DDPMSG("[E]%s invalid crtc_state!\n", __func__);
		return;
	}

	mt_crtc_state = to_mtk_crtc_state(crtc_state);
	if (!crtc_state) {
		DDPMSG("[E]%s invalid state!\n", __func__);
		return;
	}

	if (!mtk_crtc->is_primary_layer_swap) {
		DDPMSG("%s CRTC%d no need swap layer\n", __func__, drm_crtc_index(crtc));
		return;
	}

	mtk_crtc_pkt_create(&cmdq_handle, crtc,
				mtk_crtc->gce_obj.client[CLIENT_CFG]);

	DDPMSG("%s CRTC%d comp %s cmdq_handle 0x%p\n",
	       __func__, drm_crtc_index(crtc), mtk_dump_comp_str(comp), cmdq_handle);

	mtk_crtc_wait_frame_done(mtk_crtc, cmdq_handle, DDP_FIRST_PATH, 0);

	mtk_ddp_comp_layer_off(comp, 0, 0, cmdq_handle);

	cmdq_pkt_flush(cmdq_handle);
	cmdq_pkt_destroy(cmdq_handle);

	mtk_crtc->logo_state = LOGO_LAYER_OFF;
}

static void mtk_drm_crtc_free_logo_buffer(struct drm_crtc *crtc)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);

	if (mtk_crtc->logo_state != LOGO_LAYER_OFF)
		return;

	DDPMSG("%s CRTC%d free frame buffer\n", __func__, drm_crtc_index(crtc));
	mtk_drm_fb_gem_release(crtc->dev);
	free_fb_buf();

	mtk_crtc->logo_state = LOGO_FB_FREE;
}

static int mtk_drm_crtc_logo_layer_thread(void *data)
{
	int ret = 0;
	struct drm_crtc *crtc = (struct drm_crtc *)data;
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);

	while (1) {
		ret = wait_event_interruptible(
			mtk_crtc->logo_layer_wq,
			atomic_read(&mtk_crtc->logo_layer_task_active));

		/* release logo buffer in 2nd vsync */
		mtk_drm_crtc_free_logo_buffer(crtc);

		/* layer off logo layer in 1st vsync */
		mtk_drm_crtc_layer_off_logo_plane(crtc);

		atomic_set(&mtk_crtc->logo_layer_task_active, 0);

		if (kthread_should_stop()) {
			DDPMSG("[E] %s stopped\n", __func__);
			break;
		}
	}

	return 0;
}

static void mtk_drm_crtc_create_logo_layer_thread(struct mtk_drm_crtc *mtk_crtc, int pipe)
{
	char name[50];
	int len = 0;

	len = snprintf(name, sizeof(name), "crtc%d_logo", pipe);
	if (len < 0)
		DDPMSG("[E]%s:%d snprintf failed\n", __func__, __LINE__);
	mtk_crtc->logo_layer_task = kthread_create(
		mtk_drm_crtc_logo_layer_thread, &mtk_crtc->base, name);
	init_waitqueue_head(&mtk_crtc->logo_layer_wq);
	wake_up_process(mtk_crtc->logo_layer_task);

	DDPMSG("%s CRTC%d create thread %s\n", __func__, pipe, name);
}

void mtk_drm_crtc_init_logo_layer_on(struct mtk_drm_crtc *mtk_crtc, int pipe)
{
	struct mtk_ddp_comp *output_comp;

	output_comp = mtk_ddp_comp_request_output(mtk_crtc);
	if (output_comp && mtk_ddp_comp_is_enable_from_lk(output_comp->id) && (pipe == 0)) {
		mtk_crtc->logo_state = LOGO_INIT;
		mtk_drm_crtc_create_logo_layer_thread(mtk_crtc, pipe);
	} else {
		mtk_crtc->logo_state = LOGO_STATE_INVALID;
	}

	DDPMSG("%s CRTC%d logo_state %d\n", __func__, pipe, mtk_crtc->logo_state);
}

void mtk_drm_crtc_wakeup_logo_layer_thread(struct mtk_drm_crtc *mtk_crtc)
{
	if (mtk_crtc->logo_state == LOGO_STATE_INVALID ||
	    mtk_crtc->logo_state == LOGO_FB_FREE)
		return;

	if (mtk_crtc->logo_state == LOGO_INIT ||
	    mtk_crtc->logo_state == LOGO_LAYER_OFF) {
		atomic_set(&mtk_crtc->logo_layer_task_active, 1);
		wake_up_interruptible(&mtk_crtc->logo_layer_wq);
	}
}

static void set_value_to_regs_field(u16 in_value, void __iomem *base_addr, int field)
{
	u32 val = 0, value = 0, mask = 0;

	SET_VAL_MASK(value, mask,
		in_value, field);

	val = readl(base_addr);
	val = (val & ~mask) | (value & mask);
	writel(val, base_addr);
}

static void mtk_drm_connector_notify_guest(struct mtk_drm_crtc *mtk_crtc,
					   unsigned int connector_enable)
{
	void __iomem *regs_base = NULL;
	struct mtk_ddp_comp *comp;

	comp = mtk_ddp_comp_request_output(mtk_crtc);
	if (comp == NULL) {
		DDPMSG("[E] %s get comp fail!", __func__);
		return;
	}

	regs_base = ioremap(DUMMY_REG_BASE, 0x1000);
	if (regs_base == NULL) {
		DDPMSG("[E] %s regs base ioremap fail!", __func__);
		return;
	}

	if (comp->id == DDP_COMPONENT_DP_INTF0)
		set_value_to_regs_field(connector_enable, regs_base +
				MT6991_OVL_MDP_RSZ0_DUMM20, DP_INTF0_CONNECTOR_READY);

	iounmap(regs_base);
}

void mtk_get_output_timing(struct drm_crtc *crtc)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	struct mtk_ddp_comp *comp;
	struct drm_display_mode timing = {0};
	unsigned int connector_enable = 0;
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	int ret = 0;

	comp = mtk_ddp_comp_request_output(mtk_crtc);
	if (comp == NULL)
		return;

	drm_mode_copy(&timing, &crtc->state->adjusted_mode);

	// backup panel timing for android using.
	if (priv->data->mmsys_id == MMSYS_MT6991) {
		mtk_drm_backup_default_timing(mtk_crtc, &timing);
		mtk_ddp_comp_io_cmd(comp, NULL, CONNECTOR_IS_ENABLE, &connector_enable);
		mtk_drm_connector_notify_guest(mtk_crtc, connector_enable);
	}
}

static void store_timing_to_dummy(struct drm_display_mode *timing,
				  void __iomem *regs_base, enum mtk_ddp_comp_id id)
{
	if ((timing != NULL) && (regs_base != NULL)) {
		if (id == DDP_COMPONENT_DSI0) {
			set_value_to_regs_field(timing->hdisplay, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY0, DSI_HDISPLAY_VALUE);
			set_value_to_regs_field(timing->vdisplay, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY0, DSI_VDISPLAY_VALUE);
			set_value_to_regs_field(timing->hsync_start, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY1, DSI_HSYNC_START_VALUE);
			set_value_to_regs_field(timing->hsync_end, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY1, DSI_HSYNC_END_VALUE);
			set_value_to_regs_field(timing->vsync_start, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY2, DSI_VSYNC_START_VALUE);
			set_value_to_regs_field(timing->vsync_end, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY2, DSI_VSYNC_END_VALUE);
			set_value_to_regs_field(timing->htotal, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY3, DSI_HSYNC_TOTAL_VALUE);
			set_value_to_regs_field(timing->vtotal, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY3, DSI_VSYNC_TOTAL_VALUE);
			writel(timing->clock, regs_base + MT6991_OVL_MDP_RSZ0_DUMMY4);
			set_value_to_regs_field(timing->height_mm, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY5, DSI_HEIGHT_MM_VALUE);
			set_value_to_regs_field(timing->width_mm, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY5, DSI_WIDTH_MM_VALUE);
		} else if (id == DDP_COMPONENT_DP_INTF0) {
			set_value_to_regs_field(timing->hdisplay, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY6, DP_HDISPLAY_VALUE);
			set_value_to_regs_field(timing->vdisplay, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY6, DP_VDISPLAY_VALUE);
			set_value_to_regs_field(timing->hsync_start, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY7, DP_HSYNC_START_VALUE);
			set_value_to_regs_field(timing->hsync_end, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY7, DP_HSYNC_END_VALUE);
			set_value_to_regs_field(timing->vsync_start, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY8, DP_VSYNC_START_VALUE);
			set_value_to_regs_field(timing->vsync_end, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY8, DP_VSYNC_END_VALUE);
			set_value_to_regs_field(timing->htotal, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY9, DP_HSYNC_TOTAL_VALUE);
			set_value_to_regs_field(timing->vtotal, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY9, DP_VSYNC_TOTAL_VALUE);
			writel(timing->clock, regs_base + MT6991_OVL_MDP_RSZ0_DUMMY10);
			set_value_to_regs_field(timing->height_mm, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY11, DP_HEIGHT_MM_VALUE);
			set_value_to_regs_field(timing->width_mm, regs_base +
					MT6991_OVL_MDP_RSZ0_DUMMY11, DP_WIDTH_MM_VALUE);
		}

		DDPMSG("%s,%d,[%d]DUMMY 0=0x%x, 1=0x%x 2=0x%x, 3=0x%x 4=0x%x, 5=0x%x\n",
			__func__, __LINE__, id,
			readl(regs_base + MT6991_OVL_MDP_RSZ0_DUMMY6),
			readl(regs_base + MT6991_OVL_MDP_RSZ0_DUMMY7),
			readl(regs_base + MT6991_OVL_MDP_RSZ0_DUMMY8),
			readl(regs_base + MT6991_OVL_MDP_RSZ0_DUMMY9),
			readl(regs_base + MT6991_OVL_MDP_RSZ0_DUMMY10),
			readl(regs_base + MT6991_OVL_MDP_RSZ0_DUMMY11));

	} else {
		DDPMSG("[E] %s timing or regs_base is error!", __func__);
	}
}

void mtk_drm_backup_default_timing(struct mtk_drm_crtc *mtk_crtc, struct drm_display_mode *timing)
{
	void __iomem *regs_base = NULL;
	struct mtk_ddp_comp *comp;
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;

	DDPMSG("%s+, %d\n", __func__, __LINE__);

	if (timing == NULL) {
		DDPMSG("[E] %s invalid timing!", __func__);
		return;
	}

	comp = mtk_ddp_comp_request_output(mtk_crtc);
	if (comp == NULL) {
		DDPMSG("[E] %s get comp fail!", __func__);
		return;
	}

	if (priv->data->mmsys_id == MMSYS_MT6991) {
		regs_base = ioremap(DUMMY_REG_BASE, 0x1000);
		if (regs_base == NULL) {
			DDPMSG("[E] %s regs base ioremap fail!", __func__);
			return;
		}
		store_timing_to_dummy(timing, regs_base, comp->id);
		iounmap(regs_base);
	}

}

void mtk_drm_crtc_dev_init(struct drm_device *dev)
{
	if (IS_ERR_OR_NULL(dev))
		DDPMSG("%s, invalid dev\n", __func__);

	g_drm_dev = dev;
}

struct drm_device *mtk_drm_get_dev(void)
{
	return g_drm_dev;
}

struct mtk_drm_crtc *mtk_drm_get_crtc_by_output(unsigned int comp_id)
{
	struct mtk_drm_crtc *mtk_crtc;
	struct mtk_ddp_comp *comp;
	struct mtk_drm_private *priv;
	struct cmdq_pkt *cmdq_handle = NULL;
	int i;

	if (IS_ERR_OR_NULL(g_drm_dev)) {
		DDPMSG("%s invalid drm dev\n", __func__);
		return NULL;
	}

	priv = g_drm_dev->dev_private;

	for (i = 0; i < MAX_CRTC; i++) {
		if (!priv->crtc[i])
			continue;

		mtk_crtc = to_mtk_crtc(priv->crtc[i]);
		if (!mtk_crtc)
			continue;
		comp = mtk_ddp_comp_request_output(mtk_crtc);

		if (comp && comp->id == comp_id)
			return mtk_crtc;
	}

	return NULL;
}

void mtk_drm_crtc_backup_ovl_status_for_pq(struct mtk_drm_crtc *mtk_crtc,
					   struct cmdq_pkt *cmdq_handle)
{
	u32 crtc_idx = drm_crtc_index(&mtk_crtc->base);
	struct mtk_ddp_comp *comp;

	comp = mtk_crtc->first_exdma;

	if (IS_ERR_OR_NULL(comp))
		DDPMSG("%s CRTC%d failed to backup ovl status\n", __func__, crtc_idx);
	else
		mtk_ddp_comp_io_cmd(comp, cmdq_handle,
				    BACKUP_OVL_STATUS_FOR_PQ, NULL);
}

void mtk_drm_crtc_check_ovl_status_for_pq(struct mtk_drm_crtc *mtk_crtc)
{
	u32 crtc_idx = drm_crtc_index(&mtk_crtc->base);
	unsigned int ovl_status = 0;

	if (mtk_crtc->enabled) {
		ovl_status = *(unsigned int *)mtk_get_gce_backup_slot_va(mtk_crtc,
				DISP_SLOT_OVL_STATUS_FOR_PQ(crtc_idx));

		if (ovl_status & 1)
			DDPPR_ERR("%s CRTC%d ovl status error:0x%x\n",
				  __func__, crtc_idx, ovl_status);
	}
}
#endif //auto host

/*======================================COMMON===================================================*/
void mtk_get_fence_from_timeline(unsigned int session_id, unsigned int timeline_id,
	unsigned int index, struct dma_fence **fence)
{
	struct mtk_fence_info *layer_info = NULL;

	layer_info = mtk_fence_get_layer_info(session_id, timeline_id);

	if (layer_info == NULL) {
		DDPPR_ERR("%s:%d layer_info is null\n", __func__, __LINE__);
		return;
	}

	if (layer_info->timeline == NULL)
		return;

	mtk_sync_timeline_to_fence(layer_info->timeline, index, fence);
}

void mtk_crtc_set_rel_fence_to_monitor(struct mtk_drm_private *priv, unsigned int session_id,
	unsigned int timeline_id, unsigned int fence_idx)
{
	struct mtk_drm_crtc *mtk_crtc;
	struct mtk_crtc_fence_mon_node *fence_node = NULL;
	uint32_t idx = 0;

	if ((MTK_SESSION_TYPE(session_id) >= MTK_SESSION_PRIMARY) &&
		(MTK_SESSION_TYPE(session_id) < MTK_SESSION_MAX))
		idx = MTK_SESSION_TYPE(session_id) - 1;
	else
		DDPMSG("fence_monitor invalid session id:%d\n", session_id);

	if (idx < MAX_CRTC) {
		mtk_crtc = to_mtk_crtc(priv->crtc[idx]);

		if (!mtk_crtc->enabled) {
			mtk_crtc = to_mtk_crtc(priv->crtc[0]);
			DDPMSG("crtc[%d] not enable\n", idx);
		}
	} else {
		mtk_crtc = to_mtk_crtc(priv->crtc[0]);
		DDPMSG("session id over max crtc\n");
	}

	fence_node = kmalloc(sizeof(struct mtk_crtc_fence_mon_node), GFP_KERNEL);
	if (!fence_node) {
		DDPMSG("%s alloc fence node fail\n", __func__);
		return;
	}

	fence_node->fence_idx = fence_idx;
	fence_node->session_id = session_id;
	fence_node->timeline_id = timeline_id;
	fence_node->fence = NULL;

	/*dma_fence_get*/
	mtk_get_fence_from_timeline(session_id, timeline_id,
					fence_idx, &fence_node->fence);
	if (fence_node->fence) {
		INIT_LIST_HEAD(&fence_node->link);
		mtk_sync_fence_get(fence_node->fence);
		mutex_lock(&mtk_crtc->layer_fence_lock);
		list_add_tail(&fence_node->link, &mtk_crtc->fence_monitor_head);
		mtk_crtc->layer_f_count++;
		mutex_unlock(&mtk_crtc->layer_fence_lock);

		atomic_set(&mtk_crtc->monitor_event, 1);
		wake_up_interruptible(&mtk_crtc->fence_monitor_wq);
	} else
		kfree(fence_node);
}

void mtk_crtc_set_pf_fence_to_monitor(struct drm_crtc *crtc, unsigned int fence_idx)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	unsigned int index = drm_crtc_index(crtc);
	struct mtk_crtc_fence_mon_node *fence_node = NULL;

	fence_node = kmalloc(sizeof(struct mtk_crtc_fence_mon_node), GFP_KERNEL);
	if (!fence_node) {
		DDPMSG("%s alloc fence node fail\n", __func__);
		return;
	}

	fence_node->crtc_id = index;
	fence_node->fence_idx = fence_idx;
	fence_node->session_id = mtk_get_session_id(crtc);
	fence_node->timeline_id =
		mtk_fence_get_present_timeline_id(fence_node->session_id);
	fence_node->fence = NULL;

	/*dma_fence_get*/
	mtk_get_fence_from_timeline(fence_node->session_id, fence_node->timeline_id,
					fence_idx, &fence_node->fence);
	if (fence_node->fence) {
		INIT_LIST_HEAD(&fence_node->link);
		mtk_sync_fence_get(fence_node->fence);
		mutex_lock(&mtk_crtc->pf_fence_lock);
		list_add_tail(&fence_node->link, &mtk_crtc->pf_fence_monitor_head);
		mtk_crtc->pre_f_count++;
		mutex_unlock(&mtk_crtc->pf_fence_lock);

		atomic_set(&mtk_crtc->pf_monitor_event, 1);
		wake_up_interruptible(&mtk_crtc->pf_fence_monitor_wq);
	} else
		kfree(fence_node);
}

void mtk_unsignaled_fence_info(struct drm_crtc *crtc,
		struct mtk_crtc_fence_mon_node *fence_node, bool is_pf)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	struct mtk_crtc_fence_mon_node *node = NULL, *next = NULL;

	if (mtk_crtc && is_pf) {
		unsigned int fence_idx = readl(mtk_get_gce_backup_slot_va(mtk_crtc,
				DISP_SLOT_PRESENT_FENCE(drm_crtc_index(crtc))));
		DDPMSG("hw last rel fence index:%d\n", fence_idx);

		mutex_lock(&mtk_crtc->pf_fence_lock);
		if (!list_empty(&mtk_crtc->pf_fence_monitor_head)) {
			node = list_last_entry(&mtk_crtc->pf_fence_monitor_head,
					struct mtk_crtc_fence_mon_node, link);
		}
		mutex_unlock(&mtk_crtc->pf_fence_lock);
		if (node)
			DDPMSG("latest fence index:crtc[%d], %d, %d\n", node->crtc_id, node->fence_idx,
				node->timeline_id);

		DDPMSG("current fence index:%d\n", fence_node->fence_idx);
	} else if (mtk_crtc) {
		unsigned int last_fence;
		int i;

		for (i = 0; i < mtk_crtc->layer_nr; i++) {
			last_fence = *(unsigned int *)mtk_get_gce_backup_slot_va(mtk_crtc,
			   DISP_SLOT_CUR_CONFIG_FENCE(mtk_get_plane_slot_idx(mtk_crtc, i)));
			DDPMSG("hw last rel fence index:[%d]-[%d]\n", i, last_fence);
		}

		mutex_lock(&mtk_crtc->layer_fence_lock);
		if (!list_empty(&mtk_crtc->fence_monitor_head)) {
			list_for_each_entry_safe(node, next, &mtk_crtc->fence_monitor_head, link) {
				if (node)
					DDPMSG("latest fence index: %d, %d, %d\n", node->session_id,
						node->timeline_id, node->fence_idx);
			}
		}
		mutex_unlock(&mtk_crtc->layer_fence_lock);
		DDPMSG("current fence index:%d\n", fence_node->fence_idx);
	}
}

void mtk_fence_timeout_handle(struct drm_crtc *crtc,
	struct mtk_crtc_fence_mon_node *fence_node, unsigned long time, bool is_pf)
{
	int ret = 0;

	ret = mtk_sync_fence_wait_timeout(fence_node->fence, time);
	if (ret < 0) {
		DDPMSG("%s %d release fence\n", __func__, __LINE__);

		/*should release crtc fence & all release fence*/
		if (is_pf) {
			//get last fence info
			mtk_unsignaled_fence_info(crtc, fence_node, true);

			//mtk_release_present_fence(fence_node->session_id, fence_node->fence_idx, ktime_get());
			//mtk_drm_crtc_release_fence(crtc);
		} else {
			mtk_unsignaled_fence_info(crtc, fence_node, false);
			//mtk_drm_crtc_release_fence(crtc);
		}
	#ifdef IF_ZERO /* printf log only */
		/*trigger aee*/
		DDPAEE_FATAL("aee disp fence timeout");
	#endif
#if IS_ENABLED(CONFIG_DRM_MEDIATEK_AUTO_MBRAIN)
		char key_str[KEY_STR_LENGTH];

		generate_key_str(key_str);

		DDPMSG("%s[%d]Generated key:%s\n", __func__, __LINE__, key_str);

		struct mb_disp_data mb_data = { 0 };

		mb_data.mtk_crtc_id = drm_crtc_index(crtc);
		mb_data.event = DISP_FENCE_TIMEOUT;
		mb_data.req_type = DISP_SCRAP_YOCTO_ANDROID_HYP_TRACE;
		int len = snprintf(mb_data.identity_info, sizeof(mb_data.identity_info),
			"AN-CRTC%d-DISP_FENCE_TIMEOUT-key_%s",
			mb_data.mtk_crtc_id, key_str);
		if (len < 0 || len >=  sizeof(mb_data.identity_info))
			DDPPR_ERR("%s[%d]: snprintf return error", __func__, __LINE__);
		mb_data.identity_info[sizeof(mb_data.identity_info) - 1] = '\0';

		disp_mb_event_trigger(&mb_data);
#endif
	}

	mtk_sync_fence_put(fence_node->fence);
}

int mtk_drm_monitor_pf_fence_thread(void *data)
{
	struct sched_param param = {.sched_priority = 87};
	struct mtk_drm_crtc *mtk_crtc = (struct mtk_drm_crtc *)data;
	struct mtk_crtc_fence_mon_node *node = NULL;
	unsigned long timeout = msecs_to_jiffies(500);

	sched_setscheduler(current, SCHED_RR, &param);

	while (!kthread_should_stop()) {
		if (!mtk_crtc) {
			DDPMSG("[%s] mtk_crtc is null\n", __func__);
			continue;
		}
		wait_event_interruptible(mtk_crtc->pf_fence_monitor_wq,
					 atomic_read(&mtk_crtc->pf_monitor_event));
		atomic_set(&mtk_crtc->pf_monitor_event, 0);

		while (mtk_crtc->pre_f_count > 0) {

			/*start wait fence*/
			mutex_lock(&mtk_crtc->pf_fence_lock);
			mtk_crtc->pre_f_count--;
			if (!list_empty(&mtk_crtc->pf_fence_monitor_head)) {
				node = list_first_entry(&mtk_crtc->pf_fence_monitor_head,
						struct mtk_crtc_fence_mon_node, link);
				if (node)
					list_del(&node->link);
				else
					node = NULL;
			}
			mutex_unlock(&mtk_crtc->pf_fence_lock);

			if (node) {
				DDPDBG("[%s] crtc[%d] wait fence %llu\n", __func__, node->crtc_id, node->fence->seqno);
				mtk_fence_timeout_handle(&mtk_crtc->base, node, timeout, true);
				kfree(node);
				node = NULL;
			}
		}
	}
	return 0;
}

int mtk_drm_monitor_rel_fence_thread(void *data)
{
	struct mtk_crtc_fence_mon_node *node = NULL;
	struct sched_param param = {.sched_priority = 87};
	struct mtk_drm_crtc *mtk_crtc = (struct mtk_drm_crtc *)data;
	unsigned long timeout = msecs_to_jiffies(500);

	sched_setscheduler(current, SCHED_RR, &param);

	while (!kthread_should_stop()) {
		if (!mtk_crtc) {
			DDPMSG("[%s] mtk_crtc is null\n", __func__);
			continue;
		}

		wait_event_interruptible(mtk_crtc->fence_monitor_wq,
					 atomic_read(&mtk_crtc->monitor_event));
		atomic_set(&mtk_crtc->monitor_event, 0);

		while (mtk_crtc->layer_f_count > 0) {

			/*start wait fence*/
			mutex_lock(&mtk_crtc->layer_fence_lock);
			mtk_crtc->layer_f_count--;
			if (!list_empty(&mtk_crtc->fence_monitor_head)) {
				node = list_first_entry(&mtk_crtc->fence_monitor_head,
						struct mtk_crtc_fence_mon_node, link);
				if (node)
					list_del(&node->link);
				else
					node = NULL;
			}
			mutex_unlock(&mtk_crtc->layer_fence_lock);

			if (node) {
				DDPDBG("[%s] s[%d] t[%d] wait fence:%llu\n", __func__, node->session_id,
						node->timeline_id, node->fence->seqno);
				mtk_fence_timeout_handle(&mtk_crtc->base, node, timeout, false);
				kfree(node);
				node = NULL;
			}
		}
	}

	return 0;
}

u32 mtk_crtc_get_plane_local_index(struct mtk_drm_crtc *mtk_crtc,
				   struct mtk_plane_state *plane_state)
{
	struct drm_plane *plane = plane_state->base.plane;
	struct drm_plane *base_plane = &mtk_crtc->planes[0].base;
	unsigned int local_index = 0;

	if (!plane) {
		local_index = plane_state->comp_state.lye_id;
	} else {
		local_index = plane->index - base_plane->index;

#if IS_ENABLED(CONFIG_DRM_MEDIATEK_AUTO_HOST)
		if (mtk_crtc->is_primary_layer_swap)
			local_index = mtk_crtc->layer_nr - 1 - local_index;
#endif
	}

	if (mtk_crtc->virtual_path && mtk_crtc->p_mtk_crtc
		&& (!mtk_crtc_is_dc_mode(&mtk_crtc->base)))
		local_index += mtk_crtc->p_mtk_crtc->layer_nr;

	DDPINFO("%s plane index %d base %d local_index %d\n",
		__func__, plane ? plane->index : -1,
		base_plane->index, local_index);

	return local_index;
}

u32 mtk_crtc_get_comp_local_index(struct mtk_drm_crtc *mtk_crtc,
				  struct mtk_plane_state *plane_state)
{
	unsigned int crtc_local_index = 0, comp_local_index = 0, crtc_id = 0;
	struct mtk_ddp_comp *comp;

	crtc_id = drm_crtc_index(&mtk_crtc->base);

	crtc_local_index = mtk_crtc_get_plane_local_index(mtk_crtc, plane_state);

	comp = mtk_crtc_get_comp_with_index(mtk_crtc, crtc_local_index);
	if (!comp) {
		DDPMSG("%s CRTC-%d crtc_local_index %d crtc layer_nr %d invalid\n",
			__func__, crtc_id,
			crtc_local_index, mtk_crtc->layer_nr);
		return 0;
	}

	if (crtc_local_index < comp->crtc_local_layer_index) {
		DDPMSG("%s CRTC-%d comp %s crtc_local_index %d crtc_local_layer_index %d layer_nr %d\n",
			__func__, crtc_id,
			mtk_dump_comp_str(comp),
			crtc_local_index,
			comp->crtc_local_layer_index, mtk_crtc->layer_nr);
		return 0;
	}

	comp_local_index = crtc_local_index - comp->crtc_local_layer_index;

	DDPINFO("%s CRTC-%d crtc_local_index %d comp %s crtc_local_layer_index %d comp_local_index %d\n",
		__func__, crtc_id, crtc_local_index,
		mtk_dump_comp_str(comp),
		comp->crtc_local_layer_index, comp_local_index);

	return comp_local_index;
}

struct mtk_ddp_comp *mtk_crtc_get_comp_with_index(struct mtk_drm_crtc *mtk_crtc,
						  u32 local_index)
{
	unsigned int comp_idx = 0, layer_nr = 0, max_layer_nr = 0;

	unsigned int i, j;
	struct mtk_ddp_comp *comp;

	max_layer_nr = mtk_crtc->layer_nr;
	if (mtk_crtc->virtual_path && mtk_crtc->p_mtk_crtc)
		max_layer_nr += mtk_crtc->p_mtk_crtc->layer_nr;

	if (local_index >= max_layer_nr) {
		DDPMSG("[E]%s CRTC%d invalid layer index %d\n",
			__func__, drm_crtc_index(&mtk_crtc->base), local_index);
		return mtk_crtc->first_exdma;
	}

	DDPINFO("%s crtc %d local_index %d\n", __func__, drm_crtc_index(&mtk_crtc->base), local_index);

	for_each_comp_in_cur_crtc_path(comp, mtk_crtc, i, j) {
		if (mtk_ddp_comp_is_rdma(comp) && !mtk_ddp_comp_is_virt(comp)) {
			if (comp_idx == local_index) {
				DDPINFO("%s get comp %s\n",
					__func__, mtk_dump_comp_str(comp));
				return comp;
			}

			comp_idx++;
		} else if (mtk_ddp_comp_is_ovl(comp)) {
			layer_nr += mtk_ddp_comp_get_visible_layer_nr(mtk_crtc, comp);
			if (layer_nr > local_index / OVL_MAX_LAYER_NR) {
				DDPINFO("%s get comp %s\n",
					__func__, mtk_dump_comp_str(comp));
				return comp;
			}

			comp_idx++;
		}
	}

	DDPMSG("[E]%s crtc %d local_index %d cannot find comp\n",
		__func__, drm_crtc_index(&mtk_crtc->base), local_index);

	return NULL;
}

struct mtk_ddp_comp *mtk_crtc_get_comp_with_plane_state(struct mtk_drm_crtc *mtk_crtc,
						  struct mtk_plane_state *plane_state)
{
	unsigned int local_index = 0;

	struct mtk_ddp_comp *comp;

	local_index = mtk_crtc_get_plane_local_index(mtk_crtc, plane_state);

	DDPINFO("%s crtc %d local_index %d\n", __func__, drm_crtc_index(&mtk_crtc->base), local_index);

	comp = mtk_crtc_get_comp_with_index(mtk_crtc, local_index);

	return comp;
}

void mtk_drm_crtc_init_layer_nr(struct mtk_drm_crtc *mtk_crtc, int pipe)
{
	unsigned int i, j, comp_layer_nr = 0;
	struct mtk_ddp_comp *comp, *next_comp, *output_comp;

	mtk_crtc->layer_nr = 0;

#if IS_ENABLED(CONFIG_DRM_MEDIATEK_AUTO_HOST)
	output_comp = mtk_ddp_comp_request_output(mtk_crtc);
	if (output_comp && mtk_ddp_comp_is_virt_output_comp(output_comp->id)) {
		mtk_crtc->virtual_path = true;
		DDPMSG("%s CRTC %d output_comp %s virtual_path\n",
			__func__, pipe, mtk_dump_comp_str(output_comp));
	}
#endif

	for_each_comp_in_cur_crtc_path(comp, mtk_crtc, i, j) {
		DDPMSG("%s CRTC %d comp id %d %s\n",
			__func__,
			pipe,
			comp->id,
			mtk_dump_comp_str(comp));

		if (mtk_crtc_is_dc_mode(&mtk_crtc->base) && i == 1)
			continue;

		if (mtk_ddp_comp_is_rdma(comp) && !mtk_ddp_comp_is_virt(comp)) {
			next_comp = mtk_crtc_get_comp(&mtk_crtc->base, mtk_crtc->ddp_mode, i, j + 1);

			if (next_comp &&
			    (mtk_ddp_comp_get_type(next_comp->id) == MTK_OVL_BLENDER)) {
				DDPINFO("%s layer %d comp %s\n",
					__func__, mtk_crtc->layer_nr, mtk_dump_comp_str(comp));
				mtk_crtc->layer_nr++;
			}
		} else if (mtk_ddp_comp_is_ovl(comp)) {
			comp_layer_nr = mtk_ddp_comp_get_phy_layer_nr(mtk_crtc, comp);
			if (comp_layer_nr != 0) {
				comp->crtc_local_layer_index = mtk_crtc->layer_nr;
				DDPMSG("%s comp %s crtc_local_layer_index %d\n",
					__func__, mtk_dump_comp_str(comp), mtk_crtc->layer_nr);
			}
			mtk_crtc->layer_nr += comp_layer_nr;
		}
	}

#if IS_ENABLED(CONFIG_DRM_MEDIATEK_AUTO_HOST)
	comp = mtk_ddp_comp_request_output(mtk_crtc);
	if (comp && (comp->id == DDP_COMPONENT_DSI2 ||
		     mtk_ddp_comp_get_type(comp->id) == MTK_DISP_WDMA))
		mtk_crtc->layer_nr = 1;
#endif

	DDPMSG("%s crtc%d virtual_path %d layer_nr %d\n", __func__, pipe, mtk_crtc->virtual_path, mtk_crtc->layer_nr);
}

void mtk_drm_crtc_comp_update(struct mtk_drm_crtc *mtk_crtc,
	struct mtk_ddp_comp *comp, int i, int j, int p_mode)
{
	if (mtk_crtc->ddp_ctx[p_mode].ovl_comp_nr[i] &&
			j < mtk_crtc->ddp_ctx[p_mode].ovl_comp_nr[i])
		mtk_crtc->ddp_ctx[p_mode].ovl_comp[i][j] = comp;
	else
		/* shift comp_idx from global idx to local idx for ddp_comp array */
		mtk_crtc->ddp_ctx[p_mode].ddp_comp[i]
			[j - mtk_crtc->ddp_ctx[p_mode].ovl_comp_nr[i]] = comp;

}
int mtk_drm_crtc_init_plane(struct drm_device *drm_dev, struct mtk_drm_crtc *mtk_crtc, int pipe)
{
	unsigned int zpos;
	enum drm_plane_type type;
	int ret;

	DDPMSG("%s CRTC%d layer_nr %d\n",
	       __func__, pipe, mtk_crtc->layer_nr);

	for (zpos = 0; zpos < mtk_crtc->layer_nr; zpos++) {
		if (zpos == 0)
			type = DRM_PLANE_TYPE_PRIMARY;
		else
			type = DRM_PLANE_TYPE_OVERLAY;

		ret = mtk_plane_init(drm_dev, &mtk_crtc->planes[zpos], zpos,
				     BIT(pipe), type);
		if (ret) {
			DDPMSG("[E] %s CRTC%d plane %d init fail!\n", __func__, pipe, zpos);
			return ret;
		}
	}

	return 0;
}

void mtk_drm_crtc_auto_init(struct mtk_drm_private *priv,
			    struct mtk_drm_crtc *mtk_crtc,
			    const struct mtk_crtc_path_data *path_data,
			    int pipe)
{
	unsigned int possible_crtcs = 0;
	struct mtk_ddp_comp *output_comp;

#if IS_ENABLED(CONFIG_DRM_MEDIATEK_AUTO_GUEST)
	return mtk_drm_crtc_auto_init_guest(mtk_crtc, path_data, pipe);
#endif

#if IS_ENABLED(CONFIG_DRM_MEDIATEK_AUTO_HOST)
	mtk_drm_se_crtc_init(mtk_crtc);

	mtk_crtc->offset_x = 0;
	mtk_crtc->offset_y = 0;
	mtk_crtc->is_guest_exclusive_device = path_data->is_guest_exclusive_device;
	mtk_crtc->is_primary_layer_swap = path_data->is_primary_layer_swap;

//	if (check_comp_in_crtc(path_data, MTK_DISP_CHIST))
//		mtk_crtc->crtc_caps.crtc_ability |= ABILITY_CHIST;

	mtk_drm_crtc_init_logo_layer_on(mtk_crtc, pipe);
#endif
	atomic_set(&mtk_crtc->dc_path_ttl_event, 0);
	if (path_data->is_support_ttl)
		mtk_crtc->is_support_ttl = true;

	output_comp = mtk_ddp_comp_request_output(mtk_crtc);
	if (output_comp) {
		if (output_comp->id == DDP_COMPONENT_DSI0 ||
			output_comp->id == DDP_COMPONENT_DSI0_VIRTUAL) {
			mtk_crtc->emi_req = false;
			DDPMSG("%s CRTC-%d emi_req %d\n", __func__, pipe, mtk_crtc->emi_req);
		}
		possible_crtcs = 1 << pipe;
		mtk_ddp_comp_io_cmd(output_comp, NULL, SET_CRTC_ID,
				    &possible_crtcs);

		//dsi2 default enable superframe
		if (output_comp->id == DDP_COMPONENT_DSI0_VIRTUAL ||
			output_comp->id == DDP_COMPONENT_DSI1_VIRTUAL ||
			output_comp->id == DDP_COMPONENT_DSI2_VIRTUAL ||
			output_comp->id == DDP_COMPONENT_DVO_VIRTUAL) {
			mtk_crtc->virtual_path = 0x1;
			mtk_drm_crtc_phy_map(priv, mtk_crtc, pipe);
			if (mtk_crtc->p_mtk_crtc &&
				mtk_crtc->p_mtk_crtc->panel_ext &&
				mtk_crtc->p_mtk_crtc->panel_ext->params)
				mtk_crtc->offset_x = mtk_crtc->p_mtk_crtc->panel_ext->params->crop_width[0];
			else
				DDPMSG("%s CRTC%d panel is not connect\n", __func__, pipe);
			if (mtk_crtc_is_dc_mode(&mtk_crtc->base))
				mtk_update_virtual_path(mtk_crtc);

			DDPMSG("%s CRTC%d virtual_path:0x%x offset_x:%u output_comp->id:%d.is_dc:%d.\n",
				__func__, pipe, mtk_crtc->virtual_path,
				mtk_crtc->offset_x, output_comp->id,
				mtk_crtc_is_dc_mode(&mtk_crtc->base));
		}
	}
}

/* auto superframe api */
void mtk_drm_crtc_enable_path(struct mtk_drm_crtc *mtk_crtc)
{
	struct cmdq_client *client;
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv =
			mtk_crtc->base.dev->dev_private;
	int i;
	unsigned int crtc_id = drm_crtc_index(&mtk_crtc->base);

	DDPMSG("%s CRTC%d enable_cnt %d\n",
		__func__, crtc_id, mtk_crtc->enable_cnt);
	if (mtk_crtc->enable_cnt > 0) {
		mtk_crtc->enable_cnt++;
		DDPMSG("%s CRTC%d enable_cnt %d skip\n",
			__func__, crtc_id, mtk_crtc->enable_cnt);
		return;
	}
	mtk_crtc->enable_cnt++;

#ifndef DRM_CMDQ_DISABLE
	/* 3. power on cmdq client */
	client = mtk_crtc->gce_obj.client[CLIENT_CFG];
	cmdq_mbox_enable(client->chan);

	if (disp_helper_get_stage() == DISP_HELPER_STAGE_NORMAL)
		mtk_crtc_prepare_instr(crtc);
#endif
/* 4. start trigger loop first to keep gce alive */
	if (mtk_crtc_with_trigger_loop(crtc)) {
		if (mtk_crtc_with_sodi_loop(crtc) &&
			(!mtk_crtc_is_frame_trigger_mode(crtc)))
			mtk_crtc_start_sodi_loop(crtc);

		if (mtk_crtc_with_event_loop(crtc) &&
				(mtk_crtc_is_frame_trigger_mode(crtc)))
			mtk_crtc_start_event_loop(crtc);
		mtk_crtc_start_trig_loop(crtc);
	}

	/* 2. prepare modules would be used in this CRTC */
	mtk_crtc_ddp_prepare(mtk_crtc);

	/* 5. connect path */
	mtk_crtc_connect_default_path(mtk_crtc);

	mtk_crtc->qos_ctx->last_hrt_req = 0;
	mtk_crtc->qos_ctx->last_larb_hrt_req = 0;
	for (i = 0; i < BW_CHANNEL_NR; i++)
		mtk_crtc->qos_ctx->last_channel_req[i] = 0;

	/* 6. config ddp engine */
	mtk_crtc_config_default_path(mtk_crtc);
	// CRTC_MMP_MARK(crtc_id, enable, 1, 3);

	/* 7. disconnect addon module and config */
	mtk_crtc_connect_addon_module(&mtk_crtc->base, false);
	DDPINFO("%s --\n", __func__);
}

void mtk_drm_crtc_disable_path(struct mtk_drm_crtc *mtk_crtc, bool need_wait)
{

	struct mtk_drm_private *priv =
			mtk_crtc->base.dev->dev_private;
#ifndef DRM_CMDQ_DISABLE
	struct cmdq_client *client;
#endif
	unsigned int crtc_id = drm_crtc_index(&mtk_crtc->base);

	if (mtk_crtc->enable_cnt > 0) {
		mtk_crtc->enable_cnt--;
		DDPMSG("%s CRTC%d enable_cnt %d\n", __func__, crtc_id, mtk_crtc->enable_cnt);
	} else {
		DDPMSG("%s CRTC%d enable_cnt %d already zero\n", __func__, crtc_id, mtk_crtc->enable_cnt);
		return;
	}

	if (mtk_crtc->enable_cnt > 0) {
		DDPMSG("%s CRTC%d enable_cnt %d skip\n",
			__func__, crtc_id, mtk_crtc->enable_cnt);
		return;
	}

	/* 4. stop CRTC */
	mtk_crtc_stop(mtk_crtc, need_wait);
	// CRTC_MMP_MARK(crtc_id, disable, 1, 1);

	/* 5. disconnect addon module and recover config */
	mtk_crtc_disconnect_addon_module(&mtk_crtc->base);

	/* 6. disconnect path */
	mtk_crtc_disconnect_default_path(mtk_crtc);

	/* 9. power off all modules in this CRTC */
	mtk_crtc_ddp_unprepare(mtk_crtc);

#ifndef DRM_CMDQ_DISABLE
	/* 8. power off cmdq client */
	client = mtk_crtc->gce_obj.client[CLIENT_CFG];
	cmdq_mbox_disable(client->chan);
#endif
}

void mtk_drm_crtc_disable_virtual(struct drm_crtc *crtc)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	unsigned int crtc_id = drm_crtc_index(&mtk_crtc->base);

	DDPMSG("%s crtc%d +\n", __func__, crtc_id);

	if (!mtk_crtc->enabled) {
		DDPMSG("%s crtc%d skip -\n", __func__, crtc_id);
		return;
	}
	mtk_drm_crtc_disable_path(mtk_crtc->p_mtk_crtc, true);

	if (mtk_crtc_with_trigger_loop(crtc))
		mtk_crtc_stop_trig_loop(crtc);

	drm_crtc_vblank_off(crtc);

	if (disp_helper_get_stage() == DISP_HELPER_STAGE_NORMAL) {
		mtk_drm_mmdvfs_enable_vcp(crtc, false);

		/*power off MTCMOS*/
		DDPFENCE("%s:%d power_state = false\n", __func__, __LINE__);
		mtk_drm_top_clk_disable_unprepare(crtc);
	}

	DDPMSG("%s crtc%d -\n", __func__, crtc_id);
}

void mtk_drm_crtc_enable_virtual(struct drm_crtc *crtc)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	unsigned int crtc_id = drm_crtc_index(crtc);

	DDPMSG("%s crtc%d +\n", __func__, crtc_id);

	if (mtk_crtc->enabled) {
		DDPMSG("%s crtc%d skip -\n", __func__, crtc_id);
		return;
	}

	if (disp_helper_get_stage() == DISP_HELPER_STAGE_NORMAL) {
		/* power on mtcmos & init apsrc*/
		mtk_drm_top_clk_prepare_enable(crtc);
		mtk_drm_mmdvfs_enable_vcp(crtc, true);
	}

	if ((mtk_crtc->p_mtk_crtc) && !mtk_crtc->p_mtk_crtc->enabled) {
		DDPMSG("crtc%d mtk_crtc_attach_ddp_comp dp phy %s\n", crtc_id, __func__);
		/* attach the crtc to each componet */
		mtk_crtc_attach_ddp_comp(mtk_crtc->crtc_p, mtk_crtc->p_mtk_crtc->ddp_mode, true);
	}

	mtk_crtc_attach_ddp_comp(crtc, mtk_crtc->ddp_mode, true);

	if (mtk_crtc_with_trigger_loop(crtc))
		mtk_crtc_start_trig_loop(crtc);

	if (mtk_crtc->p_mtk_crtc)
		mtk_drm_crtc_enable_path(mtk_crtc->p_mtk_crtc);

	drm_crtc_vblank_on(crtc);

	DDPMSG("%s crtc%d -\n", __func__, crtc_id);
}

static unsigned int mtk_gcd(unsigned int a, unsigned int b)
{
	unsigned int temp;

	if (a == 0 || b == 0)
		return 1;

	while (b != 0) {
		temp = b;
		b = a % b;
		a = temp;
	}

	return a;
}

void mtk_update_virtual_path(struct mtk_drm_crtc *mtk_crtc)
{
	unsigned int phy_height = 0, virt_height = 0, common_divisor = 0;
	unsigned int max_piches = 0, is_tile_mode = 0;

	if (mtk_crtc->panel_ext && mtk_crtc->panel_ext->params &&
		mtk_crtc->p_mtk_crtc && mtk_crtc->p_mtk_crtc->panel_ext &&
		mtk_crtc->p_mtk_crtc->panel_ext->params) {
		phy_height = mtk_crtc->p_mtk_crtc->panel_ext->params->crop_height[0];
		virt_height = mtk_crtc->panel_ext->params->crop_height[1];

		common_divisor = mtk_gcd(phy_height, virt_height);
		max_piches = (virt_height / common_divisor) * 3 * mtk_crtc->panel_ext->params->crop_width[1];
		if (max_piches > 0xFFFF)
			is_tile_mode = 1;

		mtk_crtc->virtual_path = ((phy_height / common_divisor) << MTK_BIG_PLANE_RATIO_BIT) |
			((virt_height / common_divisor) << MTK_S_PLANE_RATIO_BIT) |
			(is_tile_mode << 4) | 0x1;
		DDPMSG("%s: virtual_path:0x%x, divisor:%u, A:B(%u:%u)\n",
			__func__, mtk_crtc->virtual_path,
			common_divisor, (phy_height / common_divisor),
			(virt_height / common_divisor));
	} else
		mtk_crtc->virtual_path = 0x100101; // dc mode, default 1:1
}

void mtk_drm_crtc_phy_map(struct mtk_drm_private *private, struct mtk_drm_crtc *mtk_crtc, int i)
{
	int j = 0;
	struct mtk_ddp_comp *phy_output_comp = NULL;
	struct mtk_ddp_comp *output_comp = NULL;
	struct mtk_drm_crtc *phy_mtk_crtc = NULL;

	if (!mtk_crtc) {
		DDPMSG("[E] %s:%d invalid mtk_crtc\n", __func__, __LINE__);
		return;
	}

	output_comp = mtk_ddp_comp_request_output(mtk_crtc);
	if (!output_comp) {
		DDPPR_ERR("%s:%d NULL output_comp\n", __func__, __LINE__);
		return;
	}

	mtk_crtc->p_mtk_crtc = NULL;
	mtk_crtc->crtc_p = NULL;

	for (j = 0; j < private->num_pipes; j++) {
		phy_mtk_crtc = to_mtk_crtc(private->crtc[j]);

		phy_output_comp = mtk_ddp_comp_request_output(phy_mtk_crtc);
		if (!phy_output_comp) {
			DDPPR_ERR("%s:%d NULL phy_output_comp\n",
				__func__, __LINE__);
			return;
		}
		if (mtk_ddp_comp_check_output_comp(output_comp->id, phy_output_comp->id)) {
			mtk_crtc->p_mtk_crtc = phy_mtk_crtc;
			mtk_crtc->crtc_p = private->crtc[j];
			phy_mtk_crtc->v_mtk_crtc = mtk_crtc;
			DDPMSG("%s virt crtc-%d map phy crtc-%d\n", __func__, i, j);
		}
	}
}
/* auto superframe api */

void mtk_drm_crtc_enable_auto(struct drm_crtc *crtc)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);

#if IS_ENABLED(CONFIG_DRM_MEDIATEK_AUTO_GUEST)
	if (mtk_crtc->is_virtio_path)
		mtk_drm_crtc_enable_virtio(crtc);
#else
	//auto, auto host
	if (mtk_crtc->virtual_path && !mtk_crtc_is_dc_mode(crtc))
		mtk_drm_crtc_enable_virtual(crtc);
	else
		mtk_drm_crtc_enable(crtc, false);
#endif
}

void mtk_drm_crtc_disable_auto(struct drm_crtc *crtc)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);

#if IS_ENABLED(CONFIG_DRM_MEDIATEK_AUTO_GUEST)
	if (mtk_crtc->is_virtio_path)
		mtk_drm_crtc_disable_virtio(crtc);
#else
	//auto, auto host
	if (mtk_crtc->virtual_path && !mtk_crtc_is_dc_mode(crtc))
		mtk_drm_crtc_disable_virtual(crtc);
	else
		mtk_drm_crtc_disable(crtc, true);
#endif
}

bool mtk_drm_skip_update(struct drm_crtc *crtc)
{
	int index = 0;
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	struct mtk_drm_private *private = crtc->dev->dev_private;
	struct mtk_drm_crtc *mtk_crtc_p = NULL;

	if (mtk_crtc->virtual_path) {
		index = drm_crtc_index(crtc);
		mtk_crtc_p = mtk_crtc->p_mtk_crtc;
		if (mtk_crtc_p && !mtk_crtc_p->enabled) {
			DDPMSG("%s CRTC-%d the parent CRTC-%d is disable, skip this commit\n",
			       __func__, index, drm_crtc_index(&mtk_crtc_p->base));
			return true;
		}
	}
	return false;
}

void mtk_drm_crtc_dump_info(struct drm_crtc *crtc)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	struct mtk_ddp_comp *comp;
	int crtc_id = drm_crtc_index(crtc);
	int i, j;
	struct mtk_drm_crtc *p_mtk_crtc = mtk_crtc->p_mtk_crtc; //physical crtc for vitural crtc
	struct mtk_drm_crtc *v_mtk_crtc = mtk_crtc->v_mtk_crtc; //virtual crtc for physical crtc

	DDPDUMP("%s crtc-%d obj id %d\n", __func__, crtc_id, crtc->base.id);
	DDPDUMP("enabled %d enable_cnt %d\n", mtk_crtc->enabled, mtk_crtc->enable_cnt);
	DDPDUMP("vblank_en %d\n", mtk_crtc->vblank_en);
	DDPDUMP("cmd mode %d\n", mtk_crtc_is_frame_trigger_mode(crtc));

	if (mtk_crtc->virtual_path)
		DDPDUMP("is virtual_path, phy crtc-%d\n",
			p_mtk_crtc ? drm_crtc_index(&p_mtk_crtc->base) : 0);
	else
		DDPDUMP("is phy_path, virt crtc-%d\n",
			v_mtk_crtc ? drm_crtc_index(&v_mtk_crtc->base) : 0);

	for_each_comp_in_cur_crtc_path(comp, mtk_crtc, i, j) {
		DDPDUMP("comps %s\n", mtk_dump_comp_str(comp));
	}
}

int mtk_crtc_get_auto_fb_size(struct drm_crtc *crtc)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);

	if (mtk_crtc->virtual_path)
		return mtk_crtc->crtc_p->state->adjusted_mode.vdisplay *
			mtk_crtc->panel_ext->params->crop_width[1] * 3;
	else
		return crtc->state->adjusted_mode.vdisplay *
			crtc->state->adjusted_mode.hdisplay * 3;
}

void auto_get_golden_setting_context(struct mtk_drm_crtc *mtk_crtc,
	struct golden_setting_context *gs_ctx)
{
	struct drm_crtc *crtc = &mtk_crtc->base;
	int idx = drm_crtc_index(&mtk_crtc->base);
	struct mtk_ddp_comp *output_comp;
	bool is_primary_display = false;

	output_comp = mtk_ddp_comp_request_output(mtk_crtc);
	if (output_comp->id == DDP_COMPONENT_DSI0_VIRTUAL ||
		output_comp->id == DDP_COMPONENT_DSI1_VIRTUAL ||
		output_comp->id == DDP_COMPONENT_DSI2_VIRTUAL ||
		output_comp->id == DDP_COMPONENT_DSI0 ||
		output_comp->id == DDP_COMPONENT_DSI1 ||
		output_comp->id == DDP_COMPONENT_DSI2)
		is_primary_display = true;

	/* primary_display */
	if (is_primary_display) {
		gs_ctx[idx].is_vdo_mode =
				mtk_crtc_is_frame_trigger_mode(crtc) ? 0 : 1;
		gs_ctx[idx].dst_width = crtc->state->adjusted_mode.hdisplay;
		gs_ctx[idx].dst_height = crtc->state->adjusted_mode.vdisplay;
		if (mtk_crtc->panel_ext && mtk_crtc->panel_ext->params) {
			struct mtk_panel_params *params;

			params = mtk_crtc->panel_ext->params;
			if (params->dyn_fps.vact_timing_fps != 0)
				gs_ctx[idx].vrefresh =
					params->dyn_fps.vact_timing_fps;
			else
				gs_ctx[idx].vrefresh =
					drm_mode_vrefresh(&crtc->state->adjusted_mode);
		} else
			gs_ctx[idx].vrefresh =
				drm_mode_vrefresh(&crtc->state->adjusted_mode);
		DDPMSG("%s: crtc[%d], htt: %d, vtt: %d, clk :%d, fps: %d\n", __func__, idx,
						crtc->state->adjusted_mode.htotal, crtc->state->adjusted_mode.vtotal,
						crtc->state->adjusted_mode.clock, gs_ctx[idx].vrefresh);

	} else {
		switch (idx) {
		case 1:
			/* TO DO: need more smart judge */
			gs_ctx[idx].is_vdo_mode = 1;
			gs_ctx[idx].dst_width = crtc->state->adjusted_mode.hdisplay;
			gs_ctx[idx].dst_height = crtc->state->adjusted_mode.vdisplay;
			gs_ctx[idx].vrefresh = (crtc->state->adjusted_mode.clock * 1000) /
				(crtc->state->adjusted_mode.htotal * crtc->state->adjusted_mode.vtotal);
			DDPMSG("%s: crtc[%d], htt: %d, vtt: %d, clk :%d, fps: %d\n", __func__, idx,
				crtc->state->adjusted_mode.htotal, crtc->state->adjusted_mode.vtotal,
				crtc->state->adjusted_mode.clock, gs_ctx[idx].vrefresh);
			break;
		case 2:
			/* TO DO: need more smart judge */
			gs_ctx[idx].is_vdo_mode = 0;
			break;
		}
	}
}

static void mtk_crtc_auto_wb_backup_to_slot(struct drm_crtc *crtc,
	struct cmdq_pkt *cmdq_handle)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	struct mtk_crtc_state *state = to_mtk_crtc_state(crtc->state);
	struct mtk_crtc_ddp_ctx *ddp_ctx = NULL;
	dma_addr_t addr;

	ddp_ctx = &mtk_crtc->ddp_ctx[mtk_crtc->ddp_mode];

	addr = mtk_get_gce_backup_slot_pa(mtk_crtc, DISP_SLOT_RDMA_FB_IDX);
	if (state->prop_val[CRTC_PROP_OUTPUT_ENABLE]) {
		cmdq_pkt_write(cmdq_handle, mtk_crtc->gce_obj.base,
			addr, 0, ~0);
	} else {
		cmdq_pkt_write(cmdq_handle, mtk_crtc->gce_obj.base,
			addr, ddp_ctx->dc_fb_idx, ~0);
	}

	addr = mtk_get_gce_backup_slot_pa(mtk_crtc, DISP_SLOT_RDMA_FB_ID);
	if (state->prop_val[CRTC_PROP_OUTPUT_ENABLE]) {
		cmdq_pkt_write(cmdq_handle, mtk_crtc->gce_obj.base,
			addr, state->prop_val[CRTC_PROP_OUTPUT_FB_ID], ~0);
	} else {
		cmdq_pkt_write(cmdq_handle, mtk_crtc->gce_obj.base,
			addr, ddp_ctx->dc_fb->base.id, ~0);
	}

	addr = mtk_get_gce_backup_slot_pa(mtk_crtc, DISP_SLOT_CUR_OUTPUT_FENCE);
	cmdq_pkt_write(cmdq_handle, mtk_crtc->gce_obj.base,
		addr, state->prop_val[CRTC_PROP_OUTPUT_FENCE_IDX], ~0);

	addr = mtk_get_gce_backup_slot_pa(mtk_crtc, DISP_SLOT_CUR_INTERFACE_FENCE);
	cmdq_pkt_write(cmdq_handle, mtk_crtc->gce_obj.base,
		addr, state->prop_val[CRTC_PROP_INTF_FENCE_IDX], ~0);
}


void mtk_crtc_auto_wb_comp_config(struct drm_crtc *crtc,
	struct cmdq_pkt *cmdq_handle, bool reuse)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	struct mtk_crtc_state *state = to_mtk_crtc_state(crtc->state);
	struct mtk_ddp_comp *comp = NULL;
	struct mtk_crtc_ddp_ctx *ddp_ctx = NULL;
	struct mtk_ddp_config cfg, cfg_l, cfg_r;
	unsigned int virt_panel_ratio, local_idx = 0;
	struct mtk_ddp_comp *ovl_comp = NULL;
	int event = 0;
	int gce_event =
		get_path_wait_event(mtk_crtc, mtk_crtc->ddp_mode);

	if (reuse) {
		if (mtk_crtc->ddp_ctx[0].ovl_comp_nr[0])
			ovl_comp = mtk_crtc->ddp_ctx[0].ovl_comp[0][0];
		else
			ovl_comp = mtk_crtc->ddp_ctx[0].ddp_comp[0][0];

		if (!IS_ERR_OR_NULL(ovl_comp))
			mtk_ddp_comp_layer_off(ovl_comp, 0, 0, cmdq_handle);
	}

	comp = mtk_ddp_comp_find_by_id(crtc, DDP_COMPONENT_WDMA0);
	if (!comp)
		comp = mtk_ddp_comp_find_by_id(crtc, DDP_COMPONENT_WDMA1);
	if (!comp)
		comp = mtk_ddp_comp_find_by_id(crtc, DDP_COMPONENT_OVLSYS_WDMA0);
	if (!comp)
		comp = mtk_ddp_comp_find_by_id(crtc, DDP_COMPONENT_OVLSYS_WDMA2);
	if (!comp) {
		DDPMSG("The wb component is not exsit\n");
		return;
	}

	memset(&cfg, 0x0, sizeof(struct mtk_ddp_config));
	/* Output buffer configuration for internal decouple mode */
	ddp_ctx = &mtk_crtc->ddp_ctx[mtk_crtc->ddp_mode];
	comp->fb = ddp_ctx->dc_fb;

	if (reuse) {
		local_idx = (ddp_ctx->dc_fb_idx >> 4) & 0xF;
		local_idx = ((local_idx + 1) % MAX_CRTC_DC_FB) + MAX_CRTC_DC_FB;
		ddp_ctx->dc_fb_idx = (ddp_ctx->dc_fb_idx & 0xF) | (local_idx << 4);
	} else {
		local_idx = ddp_ctx->dc_fb_idx & 0xF;
		local_idx = (local_idx + 1) % MAX_CRTC_DC_FB;
		ddp_ctx->dc_fb_idx = (ddp_ctx->dc_fb_idx & 0xF0) | local_idx;
	}
	DDPINFO("local_idx :%d ddp_ctx->dc_fb_idx:%x is_ttl:%d\n",
		local_idx, ddp_ctx->dc_fb_idx, reuse);
	ddp_ctx->dc_fb->offsets[0] =
		mtk_crtc_get_auto_fb_size(crtc) * local_idx;

	if (mtk_crtc->virtual_path) {
		virt_panel_ratio = (mtk_crtc->virtual_path & 0xFFF00) >> MTK_S_PLANE_RATIO_BIT;
		cfg.w = crtc->state->adjusted_mode.hdisplay * virt_panel_ratio;
		cfg.h = crtc->state->adjusted_mode.vdisplay / virt_panel_ratio;
	}
	if (mtk_crtc->panel_ext && mtk_crtc->panel_ext->params) {
		struct mtk_panel_params *params;

		params = mtk_crtc->panel_ext->params;
		if (params->dyn_fps.vact_timing_fps != 0)
			cfg.vrefresh =
				params->dyn_fps.vact_timing_fps;
		else
			cfg.vrefresh =
				drm_mode_vrefresh(&crtc->state->adjusted_mode);
	} else
		cfg.vrefresh =
			drm_mode_vrefresh(&crtc->state->adjusted_mode);
	cfg.bpc = mtk_crtc->bpc;
	cfg.p_golden_setting_context =
			__get_golden_setting_context(mtk_crtc);

	mtk_ddp_comp_config(comp, &cfg, cmdq_handle);

	if (reuse) {
		if (mtk_crtc_is_dc_mode(crtc))
			/* Decouple and Decouple mirror mode */
			mtk_disp_mutex_enable_cmdq(mtk_crtc->mutex[1],
					cmdq_handle, mtk_crtc->gce_obj.base);
		else {
			/* For virtual display write-back path */
			cmdq_pkt_clear_event(cmdq_handle, gce_event);
			mtk_disp_mutex_enable_cmdq(mtk_crtc->mutex[0],
					cmdq_handle, mtk_crtc->gce_obj.base);
		}

		cmdq_pkt_wait_no_clear(cmdq_handle, gce_event);
		event = mtk_crtc_wb_addon_get_event(crtc);
		cmdq_pkt_clear_event(cmdq_handle, event);
		cmdq_pkt_set_event(cmdq_handle,
			mtk_crtc->gce_obj.event[EVENT_STREAM_DIRTY]);

		if (!IS_ERR_OR_NULL(ovl_comp))
			mtk_ddp_comp_layer_on(ovl_comp, 0, 0, cmdq_handle);
		mtk_crtc_auto_wb_backup_to_slot(crtc, cmdq_handle);
	}
}

static void sub_ttl_cmdq_cb(struct cmdq_cb_data data)
{
	struct mtk_cmdq_cb_data *cb_data = data.data;
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(cb_data->crtc);
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;

	cmdq_pkt_destroy(cb_data->cmdq_handle);
	kfree(cb_data);
}

void mtk_crtc_dc_ttl_path_update(struct drm_crtc *crtc)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	struct cmdq_pkt *cmdq_handle;
	struct mtk_plane_state plane_state;
	struct drm_framebuffer *fb;
	struct mtk_crtc_ddp_ctx *ddp_ctx;
	struct mtk_cmdq_cb_data *cb_data;
	unsigned int fb_idx, fb_id;
	int session_id;
	unsigned int idx = 0;
	static bool fb_pre_init;
	static unsigned int fb_idx_pre;

	DDPINFO("%s+\n", __func__);

	if ((atomic_read(&mtk_crtc->dc_path_ttl_event) == 0)
		&& !mtk_crtc->is_support_ttl && !mtk_crtc->auto_dc_fb) {
		DDPINFO("%s not support ttl.\n", __func__);
		return;
	}

	DDP_MUTEX_LOCK(&mtk_crtc->lock, __func__, __LINE__);
	atomic_set(&mtk_crtc->dc_path_ttl_event, 0);

	session_id = mtk_get_session_id(crtc);
	mtk_crtc_release_output_buffer_fence(crtc, session_id);

	/* find fb for RDMA */
	fb_idx = *(unsigned int *)mtk_get_gce_backup_slot_va(mtk_crtc, DISP_SLOT_RDMA_FB_IDX);
	fb_idx = (fb_idx >> 4) & 0xF;
	if (!fb_pre_init)
		fb_pre_init = true;
	else if (fb_idx_pre == fb_idx) {
		DDPMSG("%s skip it\n", __func__);
		goto end;
	}
	fb_idx_pre = fb_idx;

	fb = mtk_crtc->auto_dc_fb;
	if (fb == NULL) {
		DDPMSG("%s cannot find fb.\n", __func__);
		goto end;
	}

	cb_data = kmalloc(sizeof(*cb_data), GFP_KERNEL);
	if (!cb_data) {
		DDP_MUTEX_UNLOCK(&mtk_crtc->lock, __func__, __LINE__);

		DDPMSG("cb data creation failed\n");
		return;
	}

	mtk_crtc_pkt_create(&cmdq_handle, crtc,
		mtk_crtc->gce_obj.client[CLIENT_CFG]);
	if (!cmdq_handle) {
		DDPMSG("%s:%d NULL cmdq handle\n", __func__, __LINE__);
		DDP_MUTEX_UNLOCK(&mtk_crtc->lock, __func__, __LINE__);
		return;
	}
	cmdq_pkt_wfe(cmdq_handle,
		mtk_crtc->gce_obj.event[EVENT_STREAM_DIRTY]);
	cmdq_pkt_wait_no_clear(cmdq_handle,
		       get_path_wait_event(mtk_crtc, DDP_FIRST_PATH));
	mtk_crtc_wait_frame_done(mtk_crtc, cmdq_handle, DDP_SECOND_PATH, 0);

	ddp_ctx = &mtk_crtc->ddp_ctx[mtk_crtc->ddp_mode];

	plane_state.pending.enable = true;
	plane_state.pending.pitch = fb->pitches[0];
	plane_state.pending.format = fb->format->format;
	plane_state.pending.addr =
		mtk_fb_get_dma(fb) +
		(dma_addr_t)mtk_crtc_get_auto_fb_size(crtc) *
		(dma_addr_t)fb_idx;
	plane_state.pending.size = mtk_fb_get_size(fb);
	plane_state.pending.src_x = 0;
	plane_state.pending.src_y = 0;
	plane_state.pending.dst_x = 0;
	plane_state.pending.dst_y = 0;
	plane_state.comp_state.lye_id = 1;
	idx = 1;

	if (mtk_crtc->virtual_path) {
		plane_state.pending.width = crtc->state->adjusted_mode.hdisplay;
		plane_state.pending.height = mtk_crtc->crtc_p->state->adjusted_mode.vdisplay;
		plane_state.pending.offset = mtk_crtc->offset_x;
		plane_state.pending.pitch = plane_state.pending.width * 3;
		plane_state.base.alpha = (0xFF << 8);
	}
	/* config TTL layer */
	//mtk_ddp_comp_layer_config(ddp_ctx->ddp_comp[DDP_SECOND_PATH][0], idx,
	//			  &plane_state, cmdq_handle);

	cb_data->crtc = crtc;
	cb_data->cmdq_handle = cmdq_handle;
	if (cmdq_pkt_flush_threaded(cmdq_handle, sub_ttl_cmdq_cb, cb_data) < 0)
		DDPMSG("failed to flush sub\n");
end:
	DDP_MUTEX_UNLOCK(&mtk_crtc->lock, __func__, __LINE__);
}

#endif
