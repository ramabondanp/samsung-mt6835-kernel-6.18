// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#define THIS_FILE_PHASE_OUT_MTKFB
#define __INCLUDE_MTK_LOG_H_FROM_C_FILE__
#include "mtk_log.h"
#undef __INCLUDE_MTK_LOG_H_FROM_C_FILE__

#include <linux/clk.h>
#include <linux/component.h>
#include <linux/of_platform.h>
#include <linux/of_device.h>
#include <linux/of_irq.h>
#include <linux/platform_device.h>
#include <linux/kthread.h>
#include <linux/sched.h>
#include <linux/list.h>
#include <linux/spinlock.h>
#include <linux/wait.h>
#include <uapi/linux/sched/types.h>

#ifndef DRM_CMDQ_DISABLE
#include <linux/soc/mediatek/mtk-cmdq-ext.h>
#else
#include "mtk-cmdq-ext.h"
#endif

#include "mtk_drm_crtc.h"
#include "mtk_drm_ddp_comp.h"
#include "mtk_drm_drv.h"
#include "mtk_dump.h"
#include "mtk_drm_helper.h"
#include "platform/mtk_drm_platform.h"
#include "mtk_disp_pq_helper.h"
#include "mtk_drm_trace.h"
#include "mtk_drm_mmp.h"
#include "mtk_disp_aul.h"
#include "mtk_disp_aul_reg.h"
#include "mtk_task_queue.h"
#include "mtk_drm_ddp.h"

/* Logging Macros */
#define log_en 1
#define aul_dbg(fmt, arg...) do { \
			if (log_en) \
				DDPINFO("[AUL]%s:" fmt, __func__, ##arg); \
		} while (0)

#define aul_warn(fmt, arg...) do { \
			if (log_en) \
				DDPMSG("[AUL_WARN]%s:" fmt, __func__, ##arg); \
		} while (0)

#define aul_err(fmt, arg...) do { \
			if (log_en) \
				DDPPR_ERR("[AUL_ERR]%s:" fmt, __func__, ##arg); \
		} while (0)

enum GS_AUL_FLD {
	MIU_PREURGENT_TH_HI,
	MIU_PREURGENT_TH_LO,
	MIU_MUTE_URGENT_TH_HI,
	MIU_MUTE_URGENT_TH_LO,
	MIU_MUTE_URGENT_TH_SAFE,
	PREFILL_FREQ_UP_EN,
	PREFILL_FREQ_DOWN_EN,
	MIU_PREULTRA_TH_HI,
	MIU_PREULTRA_TH_LO,
	MIU_ULTRA_TH_HI,
	MIU_ULTRA_TH_LO,
	MIU_URGENT_TH_HI,
	MIU_URGENT_TH_LO,
	MIU_PRE_ULTRA_MASK,
	MIU_ULTRA_MASK,
	MIU_PREURGENT_MASK,
	MIU_URGENT_MASK,
	REQ_TH,
	FIFO_PSEUDO_SIZE,
	// stash
	REQ_STASH_EN,
	REQ_STASH_SIZE_SEL,
	REQ_STASH_LEAD_CNT,
	AUL_STASH_SIZE_SEL,
	AUL_STASH_ON,
	// bring up
	MIU_LAST_DONE_Z_EN,
	GS_AUL_FLD_NUM,
};

static const char * const gs_str[] = {
	// perf
	"miu_preurgent_th_hi",
	"miu_preurgent_th_lo",
	"miu_mute_urgent_th_hi",
	"miu_mute_urgent_th_lo",
	"miu_mute_urgent_th_safe",
	"prefill_freq_up_en",
	"prefill_freq_down_en",
	"miu_preultra_th_hi",
	"miu_preultra_th_lo",
	"miu_ultra_th_hi",
	"miu_ultra_th_lo",
	"miu_urgent_th_hi",
	"miu_urgent_th_lo",
	"miu_pre_ultra_mask",
	"miu_ultra_mask",
	"miu_preurgent_mask",
	"miu_urgent_mask",
	"req_th",
	"fifo_pseudo_size",
	// stash
	"req_stash_en",
	"req_stash_size_sel",
	"req_stash_lead_cnt",
	"aul_stash_size_sel",
	"aul_stash_on",
	// bring up
	"miu_last_done_z_en",
};

struct mtk_disp_aul_gs_param {
	/* perf */
	uint32_t pseudo_fifo_size;
	uint32_t bw;
	uint32_t preultra_high_ratio;
	uint32_t preultra_low_ratio;
	uint32_t ultra_high_ratio;
	uint32_t ultra_low_ratio;
	uint32_t pre_urgent_high_ratio;
	uint32_t pre_urgent_low_ratio;
	uint32_t urgent_high_ratio;
	uint32_t urgent_low_ratio;
	/* stash */
	uint32_t stash_lead_time;
};

struct mtk_disp_aul_data {
	struct mtk_disp_aul_gs_param gs_param;
	uint32_t min_port_bw;
	uint32_t min_stash_port_bw;
};

struct mtk_disp_aul_primary {
	struct mtk_disp_aul_client *clients[AUL_MAX_CLIENTS];
	uint32_t trig_clients; // for hrt
	uint32_t trig_num; // for hrt
	uint64_t prev_pf_idx;
	/* IRQ bottom-half worker for cmdq_pkt_flush_async callback */
	struct task_struct *done_worker;
	wait_queue_head_t done_wq;
	struct list_head done_list;     // pending mtk_aul_cb_data list
	spinlock_t done_lock;           // protect done_list
	atomic_t done_event;
};

struct mtk_disp_aul {
	struct mtk_ddp_comp ddp_comp;
	const struct mtk_disp_aul_data *data;
	bool is_right_pipe;
	int path_order;
	struct mtk_ddp_comp *companion;
	struct mtk_disp_aul_primary *primary_data;
	struct icc_qos_ctx *qos_req;
	struct icc_qos_ctx *hrt_qos_req;
	struct icc_qos_ctx *stash_qos_req;
	uint32_t qos_srt;
	uint32_t last_qos_srt;
	struct mtk_disp_mutex *mutex;
};

struct mtk_aul_cb_data {
	struct cmdq_pkt *cmdq_handle;
	uint32_t trig_clients;
	struct mtk_task_item *items[AUL_MAX_CLIENTS];
	struct list_head node;          // for primary_data->done_list
	struct mtk_disp_aul *aul_data;  // back-ref to find worker
};

static inline unsigned int mtk_aul_read(struct mtk_ddp_comp *comp,
	unsigned int offset)
{
	u32 max_offset = 0x1000;

	if (offset >= max_offset || (offset % 4) != 0) {
		aul_err("%s: invalid addr 0x%x\n",
				__func__, offset);
		return 0;
	}
	return readl(comp->regs + offset);
}

static inline void mtk_aul_write_mask_cpu(struct mtk_ddp_comp *comp,
	unsigned int offset, unsigned int value, unsigned int mask)
{
	u32 max_offset = 0x1000;
	unsigned int tmp;

	if (offset >= max_offset || (offset % 4) != 0) {
		aul_err("%s: invalid addr 0x%x\n",
				__func__, offset);
		return;
	}
	if (mask == ~0)
		tmp = value;
	else {
		tmp = readl(comp->regs + offset);
		tmp = (tmp & ~mask) | (value & mask);
	}
	writel(tmp, comp->regs + offset);
}

static inline void mtk_aul_write_mask(void *handle, struct mtk_ddp_comp *comp,
	unsigned int offset, unsigned int value, unsigned int mask)
{
	u32 max_offset = 0x1000;

	if (offset >= max_offset || (offset % 4) != 0) {
		aul_err("%s: invalid addr 0x%x\n",
				__func__, offset);
		return;
	}

	if (handle != NULL) {
		cmdq_pkt_write((struct cmdq_pkt *)handle, NULL,
			comp->regs_pa + offset, value, mask);
	} else {
		mtk_aul_write_mask_cpu(comp, offset, value, mask);
	}
}

inline struct mtk_disp_aul *comp_to_aul(struct mtk_ddp_comp *comp)
{
	return container_of(comp, struct mtk_disp_aul, ddp_comp);
}

/* TQ */
struct mtk_drm_gem_obj *
disp_aul_create_buffer(struct drm_device *dev, size_t size)
{
	struct mtk_drm_gem_obj *gem;

	aul_dbg("+\n");

	if (!size) {
		aul_err("%s invalid size\n",
				__func__);
		return NULL;
	}

	gem = mtk_drm_gem_create(dev, size, true);

	if (!gem) {
		aul_err("%s gem create fail\n", __func__);
		return NULL;
	}
	memset(gem->kvaddr, 0, size);
	aul_dbg("%s gem create kvaddr %p dma_addr %pad size %zu, %zu\n", __func__,
		gem->kvaddr, &gem->dma_addr, size, gem->size);

	return gem;
}

void disp_aul_free_buffer(struct drm_gem_object *gem)
{
	mtk_drm_gem_free_object(gem);
}

// create tq item data
void *disp_aul_create_item_data(void *data)
{
	struct mtk_disp_aul_client *client = (struct mtk_disp_aul_client *)data;
	struct mtk_drm_gem_obj *gem = NULL;
	struct mtk_drm_gem_obj *gem1 = NULL;
	struct cmdq_pkt_buffer *cmdq_buf = NULL;
	struct mtk_disp_aul_idata *idata = NULL;
	uint32_t size16;

	size16 = ROUNDUP(client->size, 16);
	gem = disp_aul_create_buffer(client->drm_dev, size16);
	if (!gem)
		return NULL;
	if (client->client_comp->mtk_crtc->is_dual_pipe) {
		gem1 = disp_aul_create_buffer(client->drm_dev, size16);
		if (!gem1) {
			if (gem)
				disp_aul_free_buffer(&gem->base);
			return NULL;
		}
	}

	idata = kzalloc(sizeof(struct mtk_disp_aul_idata), GFP_KERNEL);
	if (!idata) {
		if (gem)
			disp_aul_free_buffer(&gem->base);
		if (gem1)
			disp_aul_free_buffer(&gem1->base);
		return NULL;
	}
	if (client->size_priv) {
		idata->client_priv = kzalloc(client->size_priv, GFP_KERNEL);
		if (!idata->client_priv) {
			if (gem)
				disp_aul_free_buffer(&gem->base);
			if (gem1)
				disp_aul_free_buffer(&gem1->base);
			kfree(idata);
			return NULL;
		}
	}
	if (client->size_cmdq) {
		cmdq_buf = &idata->cmdq_buf;
		cmdq_buf->va_base = cmdq_mbox_buf_alloc(
			client->client_comp->mtk_crtc->gce_obj.client[CLIENT_AUL],
			&(cmdq_buf->pa_base));
		if (!cmdq_buf->va_base) {
			aul_err("cmdq va base is NULL\n");
			if (gem)
				disp_aul_free_buffer(&gem->base);
			if (gem1)
				disp_aul_free_buffer(&gem1->base);
			return NULL;
		}
		memset(cmdq_buf->va_base, 0, client->size_cmdq);
	}
	idata->gem[0] = gem;
	idata->gem[1] = gem1;
	idata->client = client;
	aul_dbg("create item data for client %u, size(%u/%u) cmdq size %u client_priv size %u\n",
		client->client_id, client->size, size16, client->size_cmdq, client->size_priv);
	return idata;
}

// destroy tq item data
void disp_aul_destroy_item_data(void *data)
{
	struct mtk_disp_aul_idata *idata = (struct mtk_disp_aul_idata *)data;
	struct mtk_disp_aul_client *client = idata->client;

	if (idata->gem[0])
		disp_aul_free_buffer(&idata->gem[0]->base);
	if (idata->gem[1])
		disp_aul_free_buffer(&idata->gem[1]->base);
	if (idata->cmdq_buf.va_base)
		cmdq_mbox_buf_free(client->client_comp->mtk_crtc->gce_obj.client[CLIENT_AUL],
				idata->cmdq_buf.va_base, idata->cmdq_buf.pa_base);
	kfree(idata->client_priv);
	kfree(idata);
}
int disp_aul_client_connect(struct platform_device *aul_pdev,
	struct mtk_disp_aul_client *client)
{
	struct mtk_disp_aul *aul_data;
	uint32_t id;

	if (!aul_pdev || !client) {
		aul_err("Invalid input: aul_pdev %p, client %p\n", aul_pdev, client);
		if (client)
			client->status = AUL_CLIENT_INVALID;
		return -EINVAL;
	}

	aul_data = platform_get_drvdata(aul_pdev);
	if (!aul_data) {
		aul_err("aul_data is NULL, aul driver not probed yet? (pdev %p)\n", aul_pdev);
		client->status = AUL_CLIENT_INVALID;
		return -EPROBE_DEFER;
	}

	id = client->client_id;

	//aul_dbg("aul_pdev %p, aul_data %p client %p %d\n", aul_pdev, aul_data, client, id);
	if (id < 1 || id > AUL_MAX_CLIENTS) {
		aul_err("client id %d invalid\n", id);
		client->status = AUL_CLIENT_INVALID;
		return -EINVAL;
	}
	aul_data->primary_data->clients[id - 1] = client;
	client->status = AUL_CLIENT_CONNECT;
	aul_dbg("+ client %s id %d connected to %s aul_data %p aul_comp %p\n",
		mtk_dump_comp_str(client->client_comp), id,
		mtk_dump_comp_str(&aul_data->ddp_comp), aul_data, &aul_data->ddp_comp);
	return 0;
}

int disp_aul_client_disconnect(struct platform_device *aul_pdev, struct mtk_disp_aul_client *client)
{
	struct mtk_disp_aul *aul_data = platform_get_drvdata(aul_pdev);
	uint32_t id = client->client_id;

	if (id < 1 || id > AUL_MAX_CLIENTS) {
		aul_err("client id %d invalid\n", id);
		client->status = AUL_CLIENT_INVALID;
		return -1;
	}
	client->status = AUL_CLIENT_DISCONNECT;
	aul_data->primary_data->clients[id - 1] = NULL;
	return 0;
}

int disp_aul_client_create_connect(struct platform_device *aul_pdev,
	struct mtk_disp_aul_client *client)
{
	char name[32];

	aul_dbg("aul_pdev %p, client %p\n", aul_pdev, client);
	snprintf(name, sizeof(name), "aul_c%u", client->client_id);
	client->tq = mtk_tq_init(name, 4, 1,
		TQ_FIFO|TQ_ENQ_REPLACE_IF_FULL|TQ_DEQ_EXIT_IF_EMPTY|TQ_ENQ_ALLOC_IF_POOL_EMPTY,
		client, disp_aul_create_item_data, disp_aul_destroy_item_data);
	if (!client->tq) {
		aul_err("client %d tq create error\n", client->client_id);
		return -1;
	}
	disp_aul_client_connect(aul_pdev, client);
	return 0;
}

struct mtk_task_item *disp_aul_get_src(struct mtk_disp_aul_client *client)
{
	return mtk_tq_get_src(client->tq);
}

void disp_aul_put_src(struct mtk_task_item *item)
{
	mtk_tq_put_src(item);
}

int disp_aul_enqueue(struct mtk_disp_aul_client *client, struct mtk_task_item *item)
{
	return mtk_tq_enqueue(item);
}

struct mtk_task_item *disp_aul_dequeue(struct mtk_disp_aul_client *client)
{
	return mtk_tq_dequeue(client->tq);
}
/*********************************************************************************/

static void disp_aul_common_init(struct cmdq_pkt *handle, struct mtk_ddp_comp *comp)
{
	uint32_t value, mask;

	// depth data pack num
	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_CLIENT1_WMIU_DAT_PACK_NUM_0044);
	SET_VAL_MASK(value, mask, 1, REG_CLIENT2_WMIU_DAT_PACK_NUM_0044);
	mtk_aul_write_mask(handle, comp, REG_0044_IP_AUL2_BKA44E, value, mask);
	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_CLIENT3_WMIU_DAT_PACK_NUM_0048);
	mtk_aul_write_mask(handle, comp, REG_0048_IP_AUL2_BKA44E, value, mask);

	// sw trig disable
	mtk_aul_write_mask(handle, comp, REG_AUL_SW_TRIG_EN_00E0, 0, ~0);
	// fp_sel
	mtk_aul_write_mask(handle, comp, REG_01B8_IP_AUL2_BKA44E, 1, ~0);
}

static uint32_t disp_aul_stash_size_sel(uint32_t page_size, enum GS_AUL_FLD fld)
{
	uint32_t ret = 0;

	switch (page_size) {
	case 4:
		ret = 0;
		break;
	case 8:
		ret = 1;
		break;
	case 16:
		ret = 2;
		if (fld == AUL_STASH_SIZE_SEL)
			ret = 1;
		break;
	case 32:
		ret = 3;
		break;
	case 64:
		ret = 4;
		if (fld == AUL_STASH_SIZE_SEL)
			ret = 2;
		break;
	default:
		break;
	}
	return ret;
}

static void disp_aul_golden(struct cmdq_pkt *handle, struct mtk_ddp_comp *comp)
{
	struct mtk_disp_aul *aul_data = comp_to_aul(comp);
	const struct mtk_disp_aul_gs_param *gs_param = &aul_data->data->gs_param;
	uint32_t gs[GS_AUL_FLD_NUM];
	uint32_t pseudo_fifo_size, bw, preultra_high_ratio, preultra_low_ratio;
	uint32_t ultra_high_ratio, ultra_low_ratio, pre_urgent_high_ratio, pre_urgent_low_ratio;
	uint32_t urgent_high_ratio, urgent_low_ratio;
	uint32_t prefill_enable = 1;
	uint32_t stash_enable = 1, stash_lead_time, stash_page_size = 4, peak_bw = 4;
	int i;
	uint32_t value, mask;

	pseudo_fifo_size = gs_param->pseudo_fifo_size;
	bw = gs_param->bw;
	preultra_high_ratio = gs_param->preultra_high_ratio;
	preultra_low_ratio = gs_param->preultra_low_ratio;
	ultra_high_ratio = gs_param->ultra_high_ratio;
	ultra_low_ratio = gs_param->ultra_low_ratio;
	pre_urgent_high_ratio = gs_param->pre_urgent_high_ratio;
	pre_urgent_low_ratio = gs_param->pre_urgent_low_ratio;
	urgent_high_ratio = gs_param->urgent_high_ratio;
	urgent_low_ratio = gs_param->urgent_low_ratio;
	stash_lead_time = gs_param->stash_lead_time;

	gs[MIU_PREURGENT_TH_HI] =
		DIV_ROUND_UP((u64)pre_urgent_high_ratio * pseudo_fifo_size * bw / USEC_PER_SEC / 100, 16);
	gs[MIU_PREURGENT_TH_LO] =
		DIV_ROUND_UP((u64)pre_urgent_low_ratio * pseudo_fifo_size * bw / USEC_PER_SEC / 100, 16);
	gs[MIU_MUTE_URGENT_TH_HI] =
		DIV_ROUND_UP((u64)(urgent_high_ratio * pseudo_fifo_size + 1100) * bw / USEC_PER_SEC / 100, 16);
	gs[MIU_MUTE_URGENT_TH_LO] =
		DIV_ROUND_UP((u64)(urgent_low_ratio * pseudo_fifo_size + 1100) * bw / USEC_PER_SEC / 100, 16);
	gs[MIU_MUTE_URGENT_TH_SAFE] =
		DIV_ROUND_UP((u64)(urgent_low_ratio * pseudo_fifo_size + 1100) * bw / USEC_PER_SEC / 100, 16);
	gs[PREFILL_FREQ_UP_EN] = prefill_enable > 0 ? 1: 0;
	gs[PREFILL_FREQ_DOWN_EN] = prefill_enable > 0 ? 1: 0;
	gs[MIU_PREULTRA_TH_HI] =
		DIV_ROUND_UP((u64)preultra_high_ratio * pseudo_fifo_size * bw / USEC_PER_SEC / 100, 16);
	gs[MIU_PREULTRA_TH_LO] =
		DIV_ROUND_UP((u64)preultra_low_ratio * pseudo_fifo_size * bw / USEC_PER_SEC / 100, 16);
	gs[MIU_ULTRA_TH_HI] =
		DIV_ROUND_UP((u64)ultra_high_ratio * pseudo_fifo_size * bw / USEC_PER_SEC / 100, 16);
	gs[MIU_ULTRA_TH_LO] =
		DIV_ROUND_UP((u64)ultra_low_ratio * pseudo_fifo_size * bw / USEC_PER_SEC / 100, 16);
	gs[MIU_URGENT_TH_HI] =
		DIV_ROUND_UP((u64)urgent_high_ratio * pseudo_fifo_size * bw / USEC_PER_SEC / 100, 16);
	gs[MIU_URGENT_TH_LO] =
		DIV_ROUND_UP((u64)urgent_low_ratio * pseudo_fifo_size * bw / USEC_PER_SEC / 100, 16);
	gs[MIU_PRE_ULTRA_MASK] = preultra_high_ratio < 100 ? 0 : 1;
	gs[MIU_ULTRA_MASK] = ultra_high_ratio < 100 ? 0 : 1;
	gs[MIU_PREURGENT_MASK] = pre_urgent_high_ratio < 100 ? 0 : 1;
	gs[MIU_URGENT_MASK] = urgent_high_ratio < 100 ? 0 : 1;
	gs[REQ_TH] = 128;
	gs[FIFO_PSEUDO_SIZE] = DIV_ROUND_UP((u64)pseudo_fifo_size * bw / USEC_PER_SEC, 16);
	// stash
	gs[REQ_STASH_EN] = stash_enable;
	gs[REQ_STASH_SIZE_SEL] = disp_aul_stash_size_sel(stash_page_size, REQ_STASH_SIZE_SEL);
	gs[REQ_STASH_LEAD_CNT] = DIV_ROUND_UP((u64)stash_lead_time * bw / USEC_PER_SEC, stash_page_size * SZ_1K);
	gs[AUL_STASH_SIZE_SEL] = disp_aul_stash_size_sel(stash_page_size, AUL_STASH_SIZE_SEL);
	gs[AUL_STASH_ON] = stash_lead_time == 0 ? 1 : 0;
	gs[MIU_LAST_DONE_Z_EN] = 1;

	for (i = 0; i < GS_AUL_FLD_NUM; i++)
		aul_dbg("%s = %u\n", gs_str[i], gs[i]);

	//perf
	mtk_aul_write_mask(handle, comp, REG_00C8_IP_AUL2_BKA44E, gs[MIU_PREURGENT_TH_HI], 0xFFF);
	mtk_aul_write_mask(handle, comp, REG_00CC_IP_AUL2_BKA44E, gs[MIU_PREURGENT_TH_LO], 0xFFF);
	mtk_aul_write_mask(handle, comp, REG_00D0_IP_AUL2_BKA44E, gs[MIU_MUTE_URGENT_TH_HI], 0xFFF);
	mtk_aul_write_mask(handle, comp, REG_00D4_IP_AUL2_BKA44E, gs[MIU_MUTE_URGENT_TH_LO], 0xFFF);
	mtk_aul_write_mask(handle, comp, REG_00D8_IP_AUL2_BKA44E, gs[MIU_MUTE_URGENT_TH_SAFE], 0xFFF);
	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, gs[PREFILL_FREQ_UP_EN], REG_PREFILL_FREQ_UP_EN_00DC);
	SET_VAL_MASK(value, mask, gs[PREFILL_FREQ_DOWN_EN], REG_PREFILL_FREQ_DOWN_EN_00DC);
	mtk_aul_write_mask(handle, comp, REG_00DC_IP_AUL2_BKA44E, value, mask);
	mtk_aul_write_mask(handle, comp, REG_01BC_IP_AUL2_BKA44E, gs[MIU_PREULTRA_TH_HI], 0xFFF);
	mtk_aul_write_mask(handle, comp, REG_01C0_IP_AUL2_BKA44E, gs[MIU_PREULTRA_TH_LO], 0xFFF);
	mtk_aul_write_mask(handle, comp, REG_01C4_IP_AUL2_BKA44E, gs[MIU_ULTRA_TH_HI], 0xFFF);
	mtk_aul_write_mask(handle, comp, REG_01C8_IP_AUL2_BKA44E, gs[MIU_ULTRA_TH_LO], 0xFFF);
	mtk_aul_write_mask(handle, comp, REG_01CC_IP_AUL2_BKA44E, gs[MIU_URGENT_TH_HI], 0xFFF);
	mtk_aul_write_mask(handle, comp, REG_01D0_IP_AUL2_BKA44E, gs[MIU_URGENT_TH_LO], 0xFFF);
	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, gs[MIU_PRE_ULTRA_MASK], REG_MIU_PRE_ULTRA_MASK_01D4);
	SET_VAL_MASK(value, mask, gs[MIU_ULTRA_MASK], REG_MIU_ULTRA_MASK_01D4);
	SET_VAL_MASK(value, mask, gs[MIU_PREURGENT_MASK], REG_MIU_PREURGENT_MASK_01D4);
	SET_VAL_MASK(value, mask, gs[MIU_URGENT_MASK], REG_MIU_URGENT_MASK_01D4);
	mtk_aul_write_mask(handle, comp, REG_01D4_IP_AUL2_BKA44E, value, mask);
	mtk_aul_write_mask(handle, comp, REG_01AC_IP_AUL_BKA34C, gs[REQ_TH], 0xFFF);
	mtk_aul_write_mask(handle, comp, REG_01A8_IP_AUL_BKA34C, gs[FIFO_PSEUDO_SIZE], 0xFFF);
	// stash
	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, gs[REQ_STASH_EN], REG_REQ_STASH_EN);
	SET_VAL_MASK(value, mask, gs[REQ_STASH_SIZE_SEL], REG_REQ_STASH_SIZE_SEL);
	mtk_aul_write_mask(handle, comp, DISP_AUL_UDMA_W_CTR_1B, value, mask);
	mtk_aul_write_mask(handle, comp, DISP_AUL_UDMA_W_CTR_1C, gs[REQ_STASH_LEAD_CNT], 0xFF);
	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, gs[AUL_STASH_SIZE_SEL], REG_AUL_STASH_SIZE_SEL_01F8);
	SET_VAL_MASK(value, mask, gs[AUL_STASH_ON], REG_AUL_STASH_ON_01F8);
	mtk_aul_write_mask(handle, comp, REG_01F8_IP_AUL2_BKA44E, value, mask);
	// bring up
	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, gs[MIU_LAST_DONE_Z_EN], REG_MIU_LAST_DONE_Z_EN_01DC);
	mtk_aul_write_mask(handle, comp, REG_01DC_IP_AUL_BKA34C, value, mask);
}

static void disp_aul_clk_on(struct cmdq_pkt *handle, struct mtk_ddp_comp *comp, bool en)
{
	uint32_t value, mask;

	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, en, REG_AUL_UDMA_START_01E4);
	SET_VAL_MASK(value, mask, en, REG_HG_FENG_CK_EN_01E4);
	SET_VAL_MASK(value, mask, en, REG_HF_FENG_CK_EN_01E4);
	mtk_aul_write_mask(handle, comp, REG_01E4_IP_AUL_BKA34C, value, mask);
}

static void disp_aul_irq_enable(struct cmdq_pkt *handle, struct mtk_ddp_comp *comp, bool en)
{
	uint32_t value, mask, irq_mask = !en;

	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, irq_mask, REG_AUL_DONE_IRQ_MASK_01D0);
	mtk_aul_write_mask(handle, comp, REG_01D0_IP_AUL_BKA34C, value, mask);
}

static void disp_aul_clear_irq_status(struct cmdq_pkt *handle, struct mtk_ddp_comp *comp)
{
	uint32_t value, mask;

	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_AUL_DONE_IRQ_CLR_01D4);
	mtk_aul_write_mask(handle, comp, REG_01D4_IP_AUL_BKA34C, value, mask);
}

static void disp_aul_set_gce_done(struct cmdq_pkt *handle, struct mtk_ddp_comp *comp, int client)
{
	uint32_t value;

	value = ~(1 << client);
	aul_dbg("set done for client%d 0x%x\n", client, value);
	mtk_aul_write_mask(handle, comp, REG_01AC_IP_AUL2_BKA44E, value, 0xFFFF);
}

static void disp_aul_clear_gce_status(struct cmdq_pkt *handle, struct mtk_ddp_comp *comp)
{
	uint32_t value, mask;

	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_AUL_DONE_GCE_CLR_01B0);
	mtk_aul_write_mask(handle, comp, REG_01B0_IP_AUL2_BKA44E, value, mask);
}

static void  disp_aul_set_udma(struct cmdq_pkt *handle, struct mtk_ddp_comp *comp,
	int client, dma_addr_t addr, uint32_t size)
{
	uint32_t offset = (client - 1) * 0x18;
	uint32_t addr0 = (addr / 32) & 0xFFFF;
	uint32_t addr1 = (addr / 32) >> 16;
	uint32_t offset4 = (client - 1) * 0x4;
	uint32_t depth = DIV_ROUND_UP(size, 16);

	aul_dbg("client%d addr %pad(%x, %x) size %u depth %u\n", client, &addr, addr0, addr1, size, depth);
	mtk_aul_write_mask(handle, comp, REG_CLIENT1_BASEADR_0_0008 + offset, addr0, ~0);
	mtk_aul_write_mask(handle, comp, REG_CLIENT1_BASEADR_1_000C + offset, addr1, ~0);
	mtk_aul_write_mask(handle, comp, REG_CLIENT1_DEPTH_0010 + offset, depth, ~0);
	mtk_aul_write_mask(handle, comp, REG_CLIENT1_WMIU_DEPTH_0004 + offset4, depth, ~0);
}

static void disp_aul_client_trigger(struct cmdq_pkt *handle, struct mtk_ddp_comp *comp, int client)
{
	uint32_t offset = (client - 1) * 0x18;
	uint32_t value, mask;

	value = 0;
	mask = 0;
	// client done trigger
	//SET_VAL_MASK(value, mask, 0, REG_CLIENT1_HW_TRIG_SEL_0004);
	// mutex trigger
	SET_VAL_MASK(value, mask, 1, REG_CLIENT1_HW_TRIG_SEL_0004);
	// once trigger
	SET_VAL_MASK(value, mask, 0, REG_CLIENT1_TRIG_MODE_0004);
	SET_VAL_MASK(value, mask, 1, REG_CLIENT1_EN_0004);
	mtk_aul_write_mask(handle, comp, REG_0004_IP_AUL_BKA34C + offset, value, mask);
}

static int disp_aul_create_gce_pkt(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt **pkt)
{
	if (!mtk_crtc) {
		aul_err("%s:%d, invalid crtc\n", __func__, __LINE__);
		return -1;
	}

	if (*pkt != NULL)
		return 0;

	mtk_crtc_pkt_create(pkt, &mtk_crtc->base, mtk_crtc->gce_obj.client[CLIENT_AUL]);
	if (*pkt == NULL)
		PQPR_ERR("%s:%d NULL cmdq handle\n", __func__, __LINE__);

	return 0;
}

#define MT6995_MUTEX1_MOD1_DISP_AUL0			(BIT(22) | BIT(31))	//54
static void mtk_disp_aul_cmdq_use_mutex(struct cmdq_pkt *handle,
	struct mtk_disp_mutex *mutex, int mutex_id)
{
	struct mtk_ddp *ddp = container_of(mutex, struct mtk_ddp, mutex[mutex->id]);

//	aul_dbg("%s mutex %d 0x%llx SOF 0x%llx MOD 0x%llx MOD1 0x%llx EN 0x%llx\n", __func__, mutex_id,
//		ddp->side_regs_pa,
//		DISP_REG_MUTEX_SOF(ddp->data, mutex_id),
//		DISP_REG_MUTEX_MOD(0, ddp->data, mutex_id),
//		DISP_REG_MUTEX_MOD(1, ddp->data, mutex_id),
//		DISP_REG_MUTEX_EN(mutex_id));
	if (!ddp->side_regs_pa)
		return;

	//real irq
	cmdq_pkt_write(handle, NULL,
		ddp->side_regs_pa + DISP_REG_MUTEX_SOF(ddp->data, mutex_id), 0x10a1, ~0);
	cmdq_pkt_write(handle, NULL,
		ddp->side_regs_pa + DISP_REG_MUTEX_MOD(0, ddp->data, mutex_id), 0, ~0);
	cmdq_pkt_write(handle, NULL, ddp->side_regs_pa + DISP_REG_MUTEX_MOD(1, ddp->data, mutex_id),
		MT6995_MUTEX1_MOD1_DISP_AUL0 & 0x7FFFFFFF, ~0);
	cmdq_pkt_write(handle, NULL,
		ddp->side_regs_pa + DISP_REG_MUTEX_EN(mutex_id), 1, ~0);
}

/*
 * Real done processing: may sleep (client->done_cb usually takes mutex,
 * does memory access etc). Must NOT be called from IRQ context.
 */
static void disp_aul_done_process(struct mtk_aul_cb_data *cb_data)
{
	uint32_t trig_clients = cb_data->trig_clients, pres_fence_idx = 0;
	int i;

	aul_dbg("+ trig_clients 0x%x\n", trig_clients);
	if (!trig_clients)
		goto _return;
	CRTC_MMP_EVENT_START(0, aul_done, (unsigned long)cb_data->cmdq_handle, trig_clients);
	for (i = 0; i < AUL_MAX_CLIENTS; i++) {
		struct mtk_task_item *item;
		struct mtk_disp_aul_idata *idata;
		struct mtk_disp_aul_client *client;

		if ((trig_clients & (1 << i)) == 0)
			continue;
		item = cb_data->items[i];
		if (!item) {
			aul_err("item NULL!!\n");
			continue;
		}
		idata = mtk_tq_get_data(item);
		client = idata->client;
		client->done_cb(idata);
		pres_fence_idx = idata->pres_fence_idx;
		aul_dbg("client %d pf %u process item %d done\n",
			client->client_id, idata->pres_fence_idx, mtk_tq_item_get_id(item));
		mtk_tq_put_src(item);
	}
	CRTC_MMP_EVENT_END(0, aul_done, 0, pres_fence_idx);
_return:
	cmdq_pkt_destroy(cb_data->cmdq_handle);
	kfree(cb_data);
	aul_dbg("- done\n");
}

/*
 * IRQ-context callback from cmdq_pkt_flush_async.
 * Keep it short: queue cb_data to worker thread and wake it up.
 */
static void disp_aul_done_cb_irq(struct cmdq_cb_data data)
{
	struct mtk_aul_cb_data *cb_data = data.data;
	struct mtk_disp_aul *aul_data;
	struct mtk_disp_aul_primary *primary_data;
	unsigned long flags;

	if (!cb_data)
		return;

	aul_data = cb_data->aul_data;
	if (!aul_data || !aul_data->primary_data || !aul_data->primary_data->done_worker) {
		/* worker not ready, fallback: just destroy pkt to avoid leak.
		 * client items will be leaked here but this should never happen
		 * once driver is fully probed.
		 */
		aul_err("worker not ready, drop cb_data\n");
		cmdq_pkt_destroy(cb_data->cmdq_handle);
		kfree(cb_data);
		return;
	}
	primary_data = aul_data->primary_data;

	spin_lock_irqsave(&primary_data->done_lock, flags);
	list_add_tail(&cb_data->node, &primary_data->done_list);
	atomic_set(&primary_data->done_event, 1);
	spin_unlock_irqrestore(&primary_data->done_lock, flags);

	wake_up_interruptible(&primary_data->done_wq);
}

/*
 * High-priority RT kthread acting as IRQ bottom-half for AUL done cb.
 * Drains done_list and runs disp_aul_done_process() for each entry.
 */
static int disp_aul_worker_thread(void *arg)
{
	struct mtk_disp_aul *aul_data = (struct mtk_disp_aul *)arg;
	struct mtk_disp_aul_primary *primary_data = aul_data->primary_data;
	struct mtk_aul_cb_data *cb_data;
	unsigned long flags;
	int ret;

	while (!kthread_should_stop()) {
		ret = wait_event_interruptible(primary_data->done_wq,
			atomic_read(&primary_data->done_event) ||
			kthread_should_stop());
		if (ret < 0)
			continue;
		if (kthread_should_stop())
			break;

		atomic_set(&primary_data->done_event, 0);

		/* drain all pending cb_data */
		while (1) {
			spin_lock_irqsave(&primary_data->done_lock, flags);
			if (list_empty(&primary_data->done_list)) {
				spin_unlock_irqrestore(&primary_data->done_lock, flags);
				break;
			}
			cb_data = list_first_entry(&primary_data->done_list,
				struct mtk_aul_cb_data, node);
			list_del(&cb_data->node);
			spin_unlock_irqrestore(&primary_data->done_lock, flags);

			disp_aul_done_process(cb_data);
		}
	}
	return 0;
}

static int disp_aul_worker_init(struct mtk_disp_aul *aul_data)
{
	struct mtk_disp_aul_primary *primary_data = aul_data->primary_data;
	struct sched_param param = { .sched_priority = 80 };
	struct task_struct *task;
	static cpumask_t cpumask;
	int ret;

	if (primary_data->done_worker) {
		aul_dbg("worker already created\n");
		return 0;
	}

	INIT_LIST_HEAD(&primary_data->done_list);
	spin_lock_init(&primary_data->done_lock);
	init_waitqueue_head(&primary_data->done_wq);
	atomic_set(&primary_data->done_event, 0);

	task = kthread_create(disp_aul_worker_thread, aul_data, "disp_aul_done");
	if (IS_ERR(task)) {
		aul_err("create aul worker thread fail %ld\n", PTR_ERR(task));
		return PTR_ERR(task);
	}
	/* Do not use CPU0 to avoid serious delays */
	cpumask_xor(&cpumask, cpu_all_mask, cpumask_of(0));
	kthread_bind_mask(task, &cpumask);
	/* SCHED_FIFO prio 50: similar to threaded-IRQ default,
	 * faster than CMDQ workqueue, but not blocking system RT threads.
	 */
	ret = sched_setscheduler(task, SCHED_FIFO, &param);
	if (ret)
		aul_warn("sched_setscheduler ret %d, fallback to default\n", ret);

	primary_data->done_worker = task;
	wake_up_process(task);
	aul_dbg("- done worker %p prio %d bind !cpu0\n", task, param.sched_priority);
	return 0;
}

static void disp_aul_worker_deinit(struct mtk_disp_aul *aul_data)
{
	struct mtk_disp_aul_primary *primary_data = aul_data->primary_data;

	if (!primary_data || !primary_data->done_worker)
		return;
	kthread_stop(primary_data->done_worker);
	primary_data->done_worker = NULL;
}

void disp_aul_atomic_top(struct cmdq_pkt *handle, struct mtk_drm_crtc *mtk_crtc, struct mtk_retrig *retrig)
{
	struct mtk_ddp_comp *comp = NULL;
	struct mtk_ddp_comp *comp1 = NULL;
	struct mtk_disp_aul *aul_data = NULL;
	struct mtk_disp_aul *aul1_data = NULL;
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;
	int i;
	uint32_t trig_clients = 0, trig_num = 0, id;
	struct cmdq_pkt *pkt = NULL;
	struct mtk_aul_cb_data *cb_data = NULL;
	struct mtk_crtc_state *state;
	struct mtk_disp_aul_idata *idata;
	struct mtk_disp_aul_client *client;
	struct mtk_task_item *item;
	uint64_t pres_fence_idx;
	int32_t err = 0;

	if (!priv->pq_aul)
		return;
	comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_AUL, 0);
	if (!comp)
		return;
	aul_data = comp_to_aul(comp);
	if (mtk_crtc->is_dual_pipe) {
		comp1 = aul_data->companion;
		aul1_data = comp_to_aul(comp1);
	}
	state = to_mtk_crtc_state(mtk_crtc->base.state);
	if (!retrig)
		pres_fence_idx = state->prop_val[CRTC_PROP_PRES_FENCE_IDX];
	else
		pres_fence_idx = retrig->present_fence_idx;
	if (aul_data->primary_data->prev_pf_idx == pres_fence_idx) // skip atomic when killing hwc
		return;
	aul_data->primary_data->prev_pf_idx = pres_fence_idx;
	if (pres_fence_idx == 0) // skip resume atomic
		return;
	aul_data->primary_data->trig_clients = 0;
	aul_data->primary_data->trig_num = 0;
	for (i = 0; i < AUL_MAX_CLIENTS; i++) {
		uint32_t channels;

		client = aul_data->primary_data->clients[i];
		if (!client)
			continue;
		channels = client->need_trig(client->client_comp);
		if (!channels)
			continue;
		if (!trig_clients)
			CRTC_MMP_EVENT_START(0, aul, 0, (unsigned long)handle);
		id = client->client_id;
		item = disp_aul_get_src(client);
		CRTC_MMP_MARK(0, aul, 1, 0);
		if (!item) {
			aul_warn("id %u, idx %d can not get item!!\n", id, i);
			err = err > 0 ? err : -1;
			continue;
		}
		CRTC_MMP_MARK(0, aul, 2, mtk_tq_item_get_id(item));
		aul_dbg("id %u, idx %d get success\n", id, i);
		idata = (struct mtk_disp_aul_idata *)mtk_tq_get_data(item);
		/* first client */
		if (!trig_clients) {
			// TODO: use pkt pool to save time
			disp_aul_create_gce_pkt(mtk_crtc, &pkt);
			if (!pkt) {
				aul_err("NULL cmdq handle\n");
				disp_aul_put_src(item);
				err = err > 0 ? err : -2;
				break;
			}
			cb_data = kzalloc(sizeof(struct mtk_aul_cb_data), GFP_KERNEL);
			if (!cb_data) {
				disp_aul_put_src(item);
				cmdq_pkt_destroy(pkt);
				err = err > 0 ? err : -3;
				break;
			}
			INIT_LIST_HEAD(&cb_data->node);
			cb_data->aul_data = aul_data;
			cb_data->cmdq_handle = pkt;
			mtk_vidle_user_power_keep_by_gce(DISP_VIDLE_USER_PQ_CMDQ, pkt, 0);
			cmdq_pkt_wfe(pkt, mtk_crtc->gce_obj.event[EVENT_SYNC_TOKEN_AUL_START]);
			disp_aul_clk_on(pkt, comp, 1);
			if (comp1)
				disp_aul_clk_on(pkt, comp1, 1);
			CRTC_MMP_MARK(0, aul, 3, (unsigned long)pkt);
		}
		idata->pres_fence_idx = pres_fence_idx;
		idata->channels = channels;
		disp_aul_set_udma(pkt, comp, id, idata->gem[0]->dma_addr, client->size);
		disp_aul_client_trigger(pkt, comp, id);
		if (comp1) {
			disp_aul_set_udma(pkt, comp1, id, idata->gem[1]->dma_addr, client->size);
			disp_aul_client_trigger(pkt, comp1, id);
		}
		cb_data->items[i] = item;
		trig_clients |= 1 << (id - 1);
		trig_num += 1;
		err = 0xFFFF;
	}
	if (err < 0)
		goto _err_return;
	if (trig_clients) {
		CRTC_MMP_MARK(0, aul, 4, trig_clients);
		aul_dbg("trig_clients 0x%x retrig %d pf %llu+\n", trig_clients, !!retrig, pres_fence_idx);
		mtk_disp_aul_cmdq_use_mutex(handle, aul_data->mutex, aul_data->mutex->id);
		cb_data->trig_clients = trig_clients;
		aul_data->primary_data->trig_clients = trig_clients;
		aul_data->primary_data->trig_num = trig_num;
		disp_aul_clear_gce_status(pkt, comp);
		cmdq_pkt_clear_event(pkt, mtk_crtc->gce_obj.event[EVENT_AUL_DONE]);
		if (comp1) {
			disp_aul_clear_gce_status(pkt, comp1);
			cmdq_pkt_clear_event(pkt, mtk_crtc->gce_obj.event[EVENT_AUL_DONE1]);
		}
		cmdq_pkt_wait_no_clear(pkt, mtk_crtc->gce_obj.event[EVENT_AUL_DONE]);
		if (comp1)
			cmdq_pkt_wait_no_clear(pkt, mtk_crtc->gce_obj.event[EVENT_AUL_DONE1]);
		CRTC_MMP_MARK(0, aul, 4, 1);
		for (i = 0; i < AUL_MAX_CLIENTS; i++) {
			client = aul_data->primary_data->clients[i];
			if (!client)
				continue;
			id = client->client_id;
			if (client->top_after_aul_done && (trig_clients & (1 << (id - 1)))) {
				item = cb_data->items[i];
				if (!item) {
					aul_err("item NULL at top_after_aul_done idx %d\n", i);
					continue;
				}
				idata = (struct mtk_disp_aul_idata *)mtk_tq_get_data(item);
				client->top_after_aul_done(pkt, idata);
			}
		}
		disp_aul_clk_on(pkt, comp, 0);
		if (comp1)
			disp_aul_clk_on(pkt, comp1, 0);
		CRTC_MMP_MARK(0, aul, 4, 2);
		mtk_vidle_user_power_release_by_gce(DISP_VIDLE_USER_PQ_CMDQ, pkt);
		CRTC_MMP_MARK(0, aul, 4, 3);
		cmdq_pkt_flush_async(pkt, disp_aul_done_cb_irq, cb_data);
		CRTC_MMP_MARK(0, aul, 5, trig_clients);
		cmdq_pkt_set_event(handle, mtk_crtc->gce_obj.event[EVENT_SYNC_TOKEN_AUL_START]);
		CRTC_MMP_EVENT_END(0, aul, 0, pres_fence_idx);
	}
	return;
_err_return:
	aul_err("err %d\n", err);
	CRTC_MMP_EVENT_END(0, aul, 0, err);
}

static void disp_aul_primary_data_init(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_aul *aul_data = comp_to_aul(comp);

	if (aul_data->is_right_pipe) {
		struct mtk_disp_aul *companion_aul_data = comp_to_aul(aul_data->companion);

		kfree(aul_data->primary_data);
		aul_data->primary_data = NULL;
		aul_data->primary_data = companion_aul_data->primary_data;
	} else
		disp_aul_worker_init(aul_data);
}
static int disp_aul_io_cmd(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle,
		enum mtk_ddp_io_cmd cmd, void *params)
{
	struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;
	struct mtk_disp_aul *aul_data = comp_to_aul(comp);

	if (!priv->pq_aul)
		return 0;

	switch (cmd) {
	case PQ_FILL_COMP_PIPE_INFO:
	{
		struct mtk_disp_aul *data = comp_to_aul(comp);
		bool *is_right_pipe = &data->is_right_pipe;
		int ret, *path_order = &data->path_order;
		struct mtk_ddp_comp **companion = &data->companion;
		struct mtk_disp_aul *companion_data;

		if (atomic_read(&comp->mtk_crtc->pq_data->pipe_info_filled) == 1)
			break;
		ret = disp_pq_helper_fill_comp_pipe_info(comp, path_order, is_right_pipe, companion);
		if (!ret && comp->mtk_crtc->is_dual_pipe && data->companion) {
			companion_data = comp_to_aul(data->companion);
			companion_data->path_order = data->path_order;
			companion_data->is_right_pipe = !data->is_right_pipe;
			companion_data->companion = comp;
		}
		disp_aul_primary_data_init(comp);
		if (comp->mtk_crtc->is_dual_pipe && data->companion)
			disp_aul_primary_data_init(data->companion);
	}
		break;
	case PMQOS_GET_LARB_PORT_HRT_BW: // channel bw
		break;
	case PMQOS_UPDATE_BW: // srt
		break;
	case PMQOS_SET_HRT_BW: // port
	case PMQOS_SET_HRT_BW_DELAY:
	{
		uint32_t stash_bw, bw_val, min_port_bw, min_stash_port_bw;
		uint32_t en, bw_base = *(unsigned int *)params;

		if (!mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_MMQOS_SUPPORT))
			break;
		en = !!bw_base;
		min_stash_port_bw = aul_data->data->min_stash_port_bw;
		min_port_bw = aul_data->data->min_port_bw;
		bw_val = 1 * 1000;
		bw_val = bw_val > min_port_bw ? bw_val : min_port_bw;
		bw_val *= (en > 0) ? 1 : 0;
		stash_bw = bw_val / 256;
		stash_bw = stash_bw > min_stash_port_bw ? stash_bw : min_stash_port_bw;
		stash_bw *= (en > 0) ? 1 : 0;
		//if (aul_data->primary_data->trig_num)
		__mtk_disp_set_module_hrt(aul_data->hrt_qos_req,
				comp, bw_val, priv->data->respective_ostdl);
		__mtk_disp_set_module_hrt(aul_data->stash_qos_req,
				comp, stash_bw, priv->data->respective_ostdl);
		aul_dbg("port hrt %d %d\n", bw_val, stash_bw);
		break;
	}
	//case PMQOS_SET_HRT_BW_DELAY:
	//	break;
	case PMQOS_SET_HRT_BW_DELAY_POST:
		break;
	default:
		break;
	}

	return 0;
}

static void disp_aul_config(struct mtk_ddp_comp *comp,
			     struct mtk_ddp_config *cfg,
			     struct cmdq_pkt *handle)
{
	aul_dbg("+\n");
	disp_aul_common_init(handle, comp);
	disp_aul_golden(handle, comp);
	disp_aul_set_gce_done(handle, comp, 0);
	disp_aul_clk_on(handle, comp, 0);
}

static void disp_aul_first_cfg(struct mtk_ddp_comp *comp,
	       struct mtk_ddp_config *cfg, struct cmdq_pkt *handle)
{
	struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;
	struct mtk_disp_aul *aul_data = comp_to_aul(comp);
	int i;

	for (i = 8; i > 4 ; --i) {
		struct mtk_disp_mutex *mutex;

		mutex = mtk_disp_mutex_get(priv->mutex_dev, i);
		if (IS_ERR(mutex))
			continue;
		aul_data->mutex = mutex;
		DDPMSG("%s %s get mutex%d\n", __func__, mtk_dump_comp_str(comp), mutex->id);
		break;
	}
	disp_aul_config(comp, cfg, handle);
	aul_dbg("end\n");
}

static void disp_aul_start(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
}

static void disp_aul_stop(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_aul *aul_data = comp_to_aul(comp);

	aul_data->qos_srt = 0;
}

static void disp_aul_prepare(struct mtk_ddp_comp *comp)
{
	struct cmdq_client *client = NULL;

	aul_dbg("comp: %s\n", mtk_dump_comp_str(comp));
	mtk_ddp_comp_clk_prepare(comp);
	if (comp->mtk_crtc->gce_obj.client[CLIENT_AUL]) {
		client = comp->mtk_crtc->gce_obj.client[CLIENT_AUL];
		cmdq_mbox_enable(client->chan);
	}
}

static void disp_aul_unprepare(struct mtk_ddp_comp *comp)
{
	struct cmdq_client *client = NULL;

	aul_dbg("comp: %s\n", mtk_dump_comp_str(comp));

	if (comp->mtk_crtc->gce_obj.client[CLIENT_AUL]) {
		client = comp->mtk_crtc->gce_obj.client[CLIENT_AUL];
		cmdq_mbox_disable(client->chan);
	}
	mtk_ddp_comp_clk_unprepare(comp);
}

static int disp_aul_bind(struct device *dev, struct device *master,
			       void *data)
{
	struct mtk_disp_aul *aul_data = dev_get_drvdata(dev);
	struct mtk_ddp_comp *comp = &aul_data->ddp_comp;
	struct drm_device *drm_dev = data;
	int ret;

	pr_notice("%s+\n", __func__);
	ret = mtk_ddp_comp_register(drm_dev, &aul_data->ddp_comp);
	if (ret < 0) {
		dev_err(dev, "Failed to register component %s: %d\n",
			dev->of_node->full_name, ret);
		return ret;
	}
	mtk_disp_icc_get(dev, comp, &aul_data->qos_req, "qos");
	mtk_disp_icc_get(dev, comp, &aul_data->hrt_qos_req, "hrt_qos");
	mtk_disp_icc_get(dev, comp, &aul_data->stash_qos_req, "stash_qos");
	return 0;
}

static void disp_aul_unbind(struct device *dev, struct device *master,
				  void *data)
{
	struct mtk_disp_aul *priv = dev_get_drvdata(dev);
	struct drm_device *drm_dev = data;

	pr_notice("%s+\n", __func__);
	mtk_ddp_comp_unregister(drm_dev, &priv->ddp_comp);
}

static const struct mtk_ddp_comp_funcs mtk_disp_aul_funcs = {
	.config = disp_aul_config,
	.first_cfg = disp_aul_first_cfg,
	.start = disp_aul_start,
	.stop = disp_aul_stop,
	.prepare = disp_aul_prepare,
	.unprepare = disp_aul_unprepare,
	.io_cmd = disp_aul_io_cmd,
};

static const struct component_ops mtk_disp_aul_component_ops = {
	.bind	= disp_aul_bind,
	.unbind = disp_aul_unbind,
};

static int disp_aul_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mtk_disp_aul *priv;
	enum mtk_ddp_comp_id comp_id;
	int ret = -1;

	DDPINFO("%s+\n", __func__);

	priv = devm_kzalloc(dev, sizeof(*priv), GFP_KERNEL);
	if (priv == NULL)
		return -ENOMEM;
	priv->primary_data = kzalloc(sizeof(*priv->primary_data), GFP_KERNEL);
	if (priv->primary_data == NULL) {
		ret = -ENOMEM;
		PQPR_ERR("%s, Failed to alloc primary_data %d\n", __func__, ret);
		goto error_dev_init;
	}

	comp_id = mtk_ddp_comp_get_id(dev->of_node, MTK_DISP_AUL);
	if ((int)comp_id < 0) {
		PQPR_ERR("Failed to identify by alias: %d\n", comp_id);
		ret = (int)comp_id;
		goto error_primary;
	}

	ret = mtk_ddp_comp_init(dev, dev->of_node, &priv->ddp_comp, comp_id,
				&mtk_disp_aul_funcs);
	if (ret != 0) {
		PQPR_ERR("Failed to initialize component: %d\n", ret);
		goto error_primary;
	}

	priv->data = of_device_get_match_data(dev);

	platform_set_drvdata(pdev, priv);

	mtk_ddp_comp_pm_enable(&priv->ddp_comp);

	ret = component_add(dev, &mtk_disp_aul_component_ops);
	if (ret != 0) {
		dev_err(dev, "Failed to add component: %d\n", ret);
		mtk_ddp_comp_pm_disable(&priv->ddp_comp);
	}
	pr_notice("%s %s ret %d aul_data %p aul_comp %p pdev %p-\n", __func__,
		mtk_dump_comp_str(&priv->ddp_comp), ret, priv, &priv->ddp_comp, pdev);
	return ret;

error_primary:
	if (ret < 0)
		kfree(priv->primary_data);
error_dev_init:
	if (ret < 0)
		devm_kfree(dev, priv);

	return ret;
}

static void disp_aul_remove(struct platform_device *pdev)
{
	struct mtk_disp_aul *priv = dev_get_drvdata(&pdev->dev);

	if (priv && !priv->is_right_pipe)
		disp_aul_worker_deinit(priv);
	component_del(&pdev->dev, &mtk_disp_aul_component_ops);
	DDPMSG("%s-\n", __func__);
	mtk_ddp_comp_pm_disable(&priv->ddp_comp);
}

static const struct mtk_disp_aul_data mt6995_aul_driver_data = {
	.gs_param = {
		.pseudo_fifo_size = 22,
		.bw = 1 * SZ_1G,
		.preultra_high_ratio = 0,
		.preultra_low_ratio = 0,
		.ultra_high_ratio = 20,
		.ultra_low_ratio = 10,
		.pre_urgent_high_ratio =110,
		.pre_urgent_low_ratio = 110,
		.urgent_high_ratio = 40,
		.urgent_low_ratio = 20,
		.stash_lead_time = 12,
	},
	.min_port_bw = 1025,
	.min_stash_port_bw = 49,
};

static const struct of_device_id mtk_disp_aul_driver_dt_match[] = {
	{ .compatible = "mediatek,mt6995-disp-aul",
	  .data = &mt6995_aul_driver_data},
	{},
};

MODULE_DEVICE_TABLE(of, mtk_disp_aul_driver_dt_match);

struct platform_driver mtk_disp_aul_driver = {
	.probe = disp_aul_probe,
	.remove = disp_aul_remove,
	.driver = {

			.name = "mediatek-disp-aul",
			.owner = THIS_MODULE,
			.of_match_table = mtk_disp_aul_driver_dt_match,
		},
};

void disp_aul_dump(struct mtk_ddp_comp *comp)
{
	void __iomem *baddr = comp->regs;
	int k;

	if (!baddr) {
		DDPDUMP("%s, %s is NULL!\n", __func__, mtk_dump_comp_str(comp));
		return;
	}

	DDPDUMP("== %s REGS:0x%llx ==\n", mtk_dump_comp_str(comp), comp->regs_pa);
	for (k = 0; k <= 0x5dc; k += 16)
		mtk_cust_dump_reg(baddr, k + 0, k + 0x4, k + 0x8, k + 0xc);
}

void disp_aul_debug(struct drm_crtc *crtc, const char *opt)
{
	struct mtk_drm_private *priv = crtc->dev->dev_private;

	if (strncmp(opt, "en:", 3) == 0) {
		priv->pq_aul = strncmp(opt + 3, "1", 1) == 0;
		DDPMSG("[AUL DEBUG] pq_aul %u\n", priv->pq_aul);
	}
}
