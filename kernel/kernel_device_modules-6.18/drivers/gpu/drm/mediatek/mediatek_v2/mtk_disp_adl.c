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
#include <linux/of_device.h>
#include <linux/of_irq.h>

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

#include "mtk_task_queue.h"
#include "mtk_disp_adl.h"
#include "mtk_disp_adl_reg.h"

/* Logging Macros */
#define log_en (1)
#define adl_dbg(fmt, arg...) do { \
			if (log_en) \
				DDPINFO("[ADL]%s:" fmt, __func__, ##arg); \
		} while (0)

#define adl_warn(fmt, arg...) do { \
			if (log_en) \
				DDPMSG("[ADL_WARN]%s:" fmt, __func__, ##arg); \
		} while (0)

#define adl_err(fmt, arg...) do { \
			if (log_en) \
				DDPPR_ERR("[ADL_ERR]%s:" fmt, __func__, ##arg); \
		} while (0)

#define ROUNDUP(a, b) (((a) + ((b)-1)) & ~((b)-1))

static inline unsigned int mtk_adl_read(struct mtk_ddp_comp *comp,
	unsigned int offset)
{
	u32 max_offset = 0x1000;

	if (offset >= max_offset || (offset % 4) != 0) {
		adl_err("%s: invalid addr 0x%x\n", offset);
		return 0;
	}
	return readl(comp->regs + offset);
}

static inline void mtk_adl_write_mask_cpu(struct mtk_ddp_comp *comp,
	unsigned int offset, unsigned int value, unsigned int mask)
{
	u32 max_offset = 0x1000;
	unsigned int tmp;

	if (offset >= max_offset || (offset % 4) != 0) {
		adl_err("%s: invalid addr 0x%x\n", offset);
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

static inline void mtk_adl_write_mask(void *handle, struct mtk_ddp_comp *comp,
	unsigned int offset, unsigned int value, unsigned int mask)
{
	u32 max_offset = 0x1000;

	if (offset >= max_offset || (offset % 4) != 0) {
		adl_err("%s: invalid addr 0x%x\n", offset);
		return;
	}

	if (handle != NULL) {
		cmdq_pkt_write((struct cmdq_pkt *)handle, NULL,
			comp->regs_pa + offset, value, mask);
	} else {
		mtk_adl_write_mask_cpu(comp, offset, value, mask);
	}
}

enum GS_ADL_FLD {
	/* perf */
	MIU_PREULTRA_TH_HI,
	MIU_ULTRA_TH_HI,
	MIU_PREURGENT_TH_HI,
	MIU_MUTE_URGENT_TH_HI,
	MIU_MUTE_URGENT_TH_SAFE,
	PREFILL_FREQ_UP_EN,
	PREFILL_FREQ_DOWN_EN,
	DMA_ID_EN,
	REQ_BURST_LEN,
	MIU_PRE_ULTRA_MASK,
	MIU_ULTRA_MASK,
	MIU_PREURGENT_MASK,
	MIU_URGENT_MASK,
	MIU_URGENT_TH_HI,
	/* stash */
	REQ_STASH_EN,
	REQ_STASH_SIZE_SEL,
	REQ_STASH_LEAD_CNT,
	/* bringup */
	HF_FENG_CK_EN,
	HG_FENG_CK_EN,
	ADL_UDMA_START,
	FAKE_ACTIVE_EN_0,
	FAKE_ACTIVE_EN_1,
	GS_ADL_FLD_NUM,
};

static const char * const gs_str[] = {
	/* perf */
	"miu_preultra_th_hi",
	"miu_ultra_th_hi",
	"miu_preurgent_th_hi",
	"miu_mute_urgent_th_hi",
	"miu_mute_urgent_th_safe",
	"prefill_freq_up_en",
	"prefill_freq_down_en",
	"dma_id_en",
	"req_burst_len",
	"miu_pre_ultra_mask",
	"miu_ultra_mask",
	"miu_preurgent_mask",
	"miu_urgent_mask",
	"miu_urgent_th_hi",
	/* stash */
	"req_stash_en",
	"req_stash_size_sel",
	"req_stash_lead_cnt",
	/* bringup */
	"hf_feng_ck_en",
	"hg_feng_ck_en",
	"adl_udma_start",
	"fake_active_en_0",
	"fake_active_en_1",
};

struct mtk_disp_adl_gs_param {
	/* perf */
	uint32_t max_time;
	uint32_t ratio_pre_ultra;
	uint32_t ratio_ultra;
	uint32_t ratio_pre_urgent;
	uint32_t ratio_urgent;
	/* prefill */
	uint32_t mute_urgent_high_time;
	uint32_t mute_safe_time;
	/* stash */
	uint32_t stash_lead_time;
};

struct mtk_disp_adl_data {
	struct mtk_disp_adl_gs_param gs_param;
	uint32_t min_port_bw;
	uint32_t min_stash_port_bw;
};

struct mtk_disp_adl_primary {
	struct mtk_disp_adl_client *clients[ADL_MAX_CLIENTS];
	uint32_t trig_clients;
	uint32_t trig_num;
	uint32_t trigged_clients;
	uint32_t trigged_num;
};

struct mtk_disp_adl {
	struct mtk_ddp_comp ddp_comp;
	const struct mtk_disp_adl_data *data;
	bool is_right_pipe;
	int path_order;
	struct mtk_ddp_comp *companion;
	struct mtk_disp_adl_primary *primary_data;
	struct icc_qos_ctx *qos_req;
	struct icc_qos_ctx *hrt_qos_req;
	struct icc_qos_ctx *stash_qos_req;
	uint32_t qos_srt;
	uint32_t last_qos_srt;
	uint32_t last_hrt;
};

uint32_t g_adl_crc_client;
inline struct mtk_disp_adl *comp_to_adl(struct mtk_ddp_comp *comp)
{
	return container_of(comp, struct mtk_disp_adl, ddp_comp);
}

/*
 * Helper function: Extract specific bit range from 128-bit (16 bytes) data
 * data: Pointer to 16-byte buffer (Little Endian: data[0] is bits 7:0)
 * msb: Most Significant Bit (inclusive)
 * lsb: Least Significant Bit (inclusive)
 * Emulate Python: (number >> lsb) & mask
 */
static u32 disp_adl_get_bits(const u8 *data, int msb, int lsb)
{
	u32 result = 0;
	int width = msb - lsb + 1;
	int i;

	/* Parameter guard: If LSB is out of range, return 0 (Emulate Python behavior) */
	if (lsb >= 128)
		return 0;

	for (i = 0; i < width; i++) {
		int current_bit_pos = lsb + i;

		/* Bits out of 128-bit range are treated as 0 */
		if (current_bit_pos >= 128)
			break;

		int byte_idx = current_bit_pos / 8;
		int bit_in_byte = current_bit_pos % 8;

		if (data[byte_idx] & (1 << bit_in_byte))
			result |= (1U << i);
	}
	return result;
}

/*
 * Execute CRC calculation for a single 128-bit data block
 * adl_data_ptr: Pointer to current 16 bytes data
 * chk_sum_d2_in: Current cumulative Checksum
 */
static u16 disp_adl_crc_step(const u8 *adl_data_ptr, u16 chk_sum_d2_in)
{
	u32 s1_a, s1_b, s1_c, s1_d;
	u32 s2_a, s2_b, s2_c, s2_d;
	u32 chk_sum1, chk_sum2;
	u32 term_A, term_B, term_C, term_D;
	u16 chk_sum;
	u16 new_chk_sum_d2;
	u16 shifted_d2, feedback;

	/* =========================================
	 * Calculate chk_sum1
	 * =========================================
	 */
	s1_a = disp_adl_get_bits(adl_data_ptr, 124, 93);
	s1_b = disp_adl_get_bits(adl_data_ptr, 91, 60);
	s1_c = disp_adl_get_bits(adl_data_ptr, 57, 26);

	/* s1_d = {adl_data[25:0], adl_data[127:125], adl_data[92], adl_data[59:58]} */
	/* Concatenation logic: (Val1 << Width_Remaining) | Val2 ... */
	s1_d = (disp_adl_get_bits(adl_data_ptr, 25, 0)   << 6) |
	       (disp_adl_get_bits(adl_data_ptr, 127, 125) << 3) |
	       (disp_adl_get_bits(adl_data_ptr, 92, 92)   << 2) |
	       (disp_adl_get_bits(adl_data_ptr, 59, 58));

	chk_sum1 = s1_a ^ s1_b ^ s1_c ^ s1_d;

	/* =========================================
	 * Calculate chk_sum2
	 * =========================================
	 * Note: Since input is only 128 bits, all bits > 127 are 0.
	 * get_bits handles this and returns 0, keeping logic here for consistency with Python.
	 */
	s2_a = disp_adl_get_bits(adl_data_ptr, 254, 223);
	s2_b = disp_adl_get_bits(adl_data_ptr, 220, 189);
	s2_c = disp_adl_get_bits(adl_data_ptr, 185, 154);

	/* s2_d = {adl_data[255], adl_data[222:221], adl_data[188:186], adl_data[153:128]} */
	s2_d = (disp_adl_get_bits(adl_data_ptr, 255, 255) << 31) |
	       /* bit 31 is actually bit 0 in this context slice? No, logic is concat */
	       /* Correct Concat logic: Total width is 1+2+3+26 = 32 */
	       (disp_adl_get_bits(adl_data_ptr, 255, 255) << 31) |
	       (disp_adl_get_bits(adl_data_ptr, 222, 221) << 29) |
	       (disp_adl_get_bits(adl_data_ptr, 188, 186) << 26) |
	       (disp_adl_get_bits(adl_data_ptr, 153, 128));

	chk_sum2 = s2_a ^ s2_b ^ s2_c ^ s2_d;
	/* Actually chk_sum2 is always 0 in this scenario because all input bits > 127 */

	/* =========================================
	 * Calculate chk_sum (16-bit)
	 * =========================================
	 */

	/* Term A = {chk_sum2[20], chk_sum1[31:27], chk_sum2[31:26], chk_sum1[25:22]} */
	term_A = (disp_adl_get_bits((u8 *)&chk_sum2, 20, 20) << 15) |
		 (disp_adl_get_bits((u8 *)&chk_sum1, 31, 27) << 10) |
		 (disp_adl_get_bits((u8 *)&chk_sum2, 31, 26) << 4)  |
		 (disp_adl_get_bits((u8 *)&chk_sum1, 25, 22));

	/* Term B = {chk_sum1[26], chk_sum2[25:21], chk_sum1[21:16], chk_sum2[19:16]} */
	term_B = (disp_adl_get_bits((u8 *)&chk_sum1, 26, 26) << 15) |
		 (disp_adl_get_bits((u8 *)&chk_sum2, 25, 21) << 10) |
		 (disp_adl_get_bits((u8 *)&chk_sum1, 21, 16) << 4)  |
		 (disp_adl_get_bits((u8 *)&chk_sum2, 19, 16));

	/* Term C = {chk_sum1[9], chk_sum2[2:0], chk_sum1[15:10], chk_sum2[11:6]} */
	term_C = (disp_adl_get_bits((u8 *)&chk_sum1, 9, 9)   << 15) |
		 (disp_adl_get_bits((u8 *)&chk_sum2, 2, 0)   << 12) |
		 (disp_adl_get_bits((u8 *)&chk_sum1, 15, 10) << 6)  |
		 (disp_adl_get_bits((u8 *)&chk_sum2, 11, 6));

	/* Term D = {chk_sum2[15:12], chk_sum1[1:0], chk_sum2[5:3], chk_sum1[8:2]} */
	term_D = (disp_adl_get_bits((u8 *)&chk_sum2, 15, 12) << 12) |
		 (disp_adl_get_bits((u8 *)&chk_sum1, 1, 0)   << 10) |
		 (disp_adl_get_bits((u8 *)&chk_sum2, 5, 3)   << 7)  |
		 (disp_adl_get_bits((u8 *)&chk_sum1, 8, 2));

	chk_sum = (u16)(term_A ^ term_B ^ term_C ^ term_D);

	/* =========================================
	 * Update chk_sum_d2
	 * =========================================
	 */
	shifted_d2 = (chk_sum_d2_in << 1); /* u16 implicit mask */
	feedback = (chk_sum_d2_in & 0x8000) ? 0x1021 : 0;

	new_chk_sum_d2 = shifted_d2 ^ feedback ^ chk_sum;

	return new_chk_sum_d2;
}

/**
 * disp_adl_crc_calculate - Calculate CRC from memory block
 * @start_addr: Virtual memory start address (Kernel Virtual Address)
 * @len_bytes: Data length (Must be multiple of 16, otherwise tail is ignored)
 *
 * Return: Calculated 16-bit CRC
 */
u16 disp_adl_crc_calculate(void *start_addr, size_t len_bytes)
{
	u8 *data_ptr = (u8 *)start_addr;
	u16 chk_sum_d2 = 0xFFFF; // Initial value
	size_t i;
	size_t steps = len_bytes / 16;
	size_t remainder = len_bytes % 16;

	adl_dbg("ADL_CRC: Starting CRC calculation at address %p, length 0x%zx\n",
		   start_addr, len_bytes);

	for (i = 0; i < steps; i++) {
		chk_sum_d2 = disp_adl_crc_step(data_ptr, chk_sum_d2);

		/* Move to next 128-bit block */
		data_ptr += 16;

		/* Avoid Watchdog trigger; for large memory blocks, suggest adding cond_resched() */
		//if ((i % 1000) == 0)
		//	cond_resched(); // Requires #include <linux/sched.h>
	}

	/* Handle remaining bytes if length is not multiple of 16 */
	if (remainder > 0) {
		u8 temp_buf[16] = {0}; /* Initialize with 0 */

		memcpy(temp_buf, data_ptr, remainder); /* Copy remaining data to low address */
		/* High address bytes remain 0 */
		chk_sum_d2 = disp_adl_crc_step(temp_buf, chk_sum_d2);
	}

	adl_dbg("ADL_CRC: Final Result: 0x%04x\n", chk_sum_d2);

	return chk_sum_d2;
}

/* TQ */
struct mtk_drm_gem_obj *
disp_adl_create_buffer(struct drm_device *dev, size_t size)
{
	struct mtk_drm_gem_obj *gem;

	adl_dbg("+\n");

	if (!size) {
		adl_err("%s invalid size\n",
				__func__);
		return NULL;
	}

	gem = mtk_drm_gem_create(dev, size, true);

	if (!gem) {
		adl_err("%s gem create fail\n", __func__);
		return NULL;
	}
	memset(gem->kvaddr, 0, size);
	adl_dbg("%s gem create kvaddr %p dma_addr %pad size %zu, %zu\n", __func__,
		gem->kvaddr, &gem->dma_addr, size, gem->size);

	return gem;
}

void disp_adl_free_buffer(struct drm_gem_object *gem)
{
	mtk_drm_gem_free_object(gem);
}

// create tq item data
void *disp_adl_create_item_data(void *data)
{
	struct mtk_disp_adl_client *client = (struct mtk_disp_adl_client *)data;
	struct mtk_drm_gem_obj *gem = NULL;
	struct mtk_disp_adl_idata *idata = NULL;
	uint32_t size16;

	size16 = ROUNDUP(client->size, 16);
	gem = disp_adl_create_buffer(client->drm_dev, size16);
	if (!gem)
		return NULL;

	idata = kzalloc(sizeof(struct mtk_disp_adl_idata), GFP_KERNEL);
	if (!idata) {
		disp_adl_free_buffer(&gem->base);
		return NULL;
	}

	idata->gem = gem;
	idata->client = client;
	adl_dbg("create item for client %u, size(%u/%u)\n",
		client->client_id, client->size, size16);
	return idata;
}

// destroy tq item data
void disp_adl_destroy_item_data(void *data)
{
	struct mtk_disp_adl_idata *idata = (struct mtk_disp_adl_idata *)data;

	if (idata->gem)
		disp_adl_free_buffer(&idata->gem->base);
	kfree(idata);
}

int disp_adl_client_connect(struct platform_device *adl_pdev,
	struct mtk_disp_adl_client *client)
{
	struct mtk_disp_adl *adl_data;
	uint32_t id;

	if (!adl_pdev || !client) {
		adl_err("Invalid input: adl_pdev %p, client %p\n", adl_pdev, client);
		if (client)
			client->status = CLIENT_INVALID;
		return -EINVAL;
	}

	adl_data = platform_get_drvdata(adl_pdev);
	if (!adl_data) {
		adl_err("adl_data is NULL, ADL driver not probed yet? (pdev %p)\n", adl_pdev);
		client->status = CLIENT_INVALID;
		return -EPROBE_DEFER;
	}

	id = client->client_id;

	adl_dbg("adl_pdev %p, client %p %d\n", adl_pdev, client, id);
	if (id < 1 || id > ADL_MAX_CLIENTS) {
		adl_err("client id %d invalid\n", id);
		client->status = CLIENT_INVALID;
		return -EINVAL;
	}
	adl_data->primary_data->clients[id - 1] = client;
	client->status = CLIENT_CONNECT;
	adl_dbg("+ client %s id %d connected to %s adl_data %p adl_comp %p\n",
		mtk_dump_comp_str(client->client_comp), id,
		mtk_dump_comp_str(&adl_data->ddp_comp), adl_data, &adl_data->ddp_comp);
	return 0;
}

int disp_adl_client_disconnect(struct platform_device *adl_pdev, struct mtk_disp_adl_client *client)
{
	struct mtk_disp_adl *adl_data = platform_get_drvdata(adl_pdev);
	uint32_t id = client->client_id;

	if (id < 1 || id > ADL_MAX_CLIENTS) {
		adl_err("client id %d invalid\n", id);
		client->status = CLIENT_INVALID;
		return -1;
	}
	client->status = CLIENT_DISCONNECT;
	adl_data->primary_data->clients[id - 1] = NULL;
	return 0;
}

int disp_adl_client_create_connect(struct platform_device *adl_pdev,
	struct mtk_disp_adl_client *client)
{
	char name[32];

	adl_dbg("adl_pdev %p, client %p\n", adl_pdev, client);
	snprintf(name, sizeof(name), "adl_c%u", client->client_id);
	client->tq = mtk_tq_init(name, 3, 1,
		TQ_FIFO|TQ_ENQ_REPLACE_IF_FULL|TQ_DEQ_EXIT_IF_EMPTY|TQ_ENQ_ALLOC_IF_POOL_EMPTY,
		client, disp_adl_create_item_data, disp_adl_destroy_item_data);

	if (!client->tq) {
		adl_err("client %d tq create error\n", client->client_id);
		return -1;
	}
	disp_adl_client_connect(adl_pdev, client);
	return 0;
}

struct mtk_task_item *disp_adl_get_src(struct mtk_disp_adl_client *client)
{
	return mtk_tq_get_src(client->tq);
}

void disp_adl_put_src(struct mtk_disp_adl_client *client, struct mtk_task_item *item)
{
	mtk_tq_put_src(item);
}

int disp_adl_enqueue(struct mtk_disp_adl_client *client, struct mtk_task_item *item)
{
	return mtk_tq_enqueue(item);
}

struct mtk_task_item *disp_adl_dequeue(struct mtk_disp_adl_client *client)
{
	return mtk_tq_dequeue(client->tq);
}
/*********************************************************************************/

static uint32_t disp_adl_stash_size_sel(uint32_t page_size)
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
		break;
	case 32:
		ret = 3;
		break;
	case 64:
		ret = 4;
		break;
	default:
		break;
	}

	return ret;
}

static void disp_adl_golden(struct cmdq_pkt *handle, struct mtk_ddp_comp *comp, struct drm_crtc *crtc)
{
	struct mtk_disp_adl *adl_data = comp_to_adl(comp);
	const struct mtk_disp_adl_gs_param *gs_param = &adl_data->data->gs_param;
	uint32_t gs[GS_ADL_FLD_NUM];
	uint32_t value, mask;
	uint32_t mmclk = mtk_drm_get_mmclk(crtc, __func__) / 1000000;
	uint32_t max_time, ratio_pre_ultra, ratio_ultra, ratio_pre_urgent, ratio_urgent;
	uint32_t prefill_enable = 1, mute_urgent_high_time, mute_safe_time;
	uint32_t stash_enable = 1, stash_lead_time, stash_page_size = 4, peak_bw = 4;
	int i;

	max_time = gs_param->max_time;
	ratio_pre_ultra = gs_param->ratio_pre_ultra;
	ratio_ultra = gs_param->ratio_ultra;
	ratio_pre_urgent = gs_param->ratio_pre_urgent;
	ratio_urgent = gs_param->ratio_urgent;
	mute_urgent_high_time = gs_param->mute_urgent_high_time;
	mute_safe_time = gs_param->mute_safe_time;
	stash_lead_time = gs_param->stash_lead_time;
	/* perf */
	gs[MIU_PREULTRA_TH_HI] = mmclk * max_time * ratio_pre_ultra / 100;
	gs[MIU_ULTRA_TH_HI] = mmclk * max_time * ratio_ultra / 100;
	gs[MIU_PREURGENT_TH_HI] = mmclk * max_time * ratio_pre_urgent / 100;
	gs[MIU_MUTE_URGENT_TH_HI] = mmclk * mute_urgent_high_time;
	gs[MIU_MUTE_URGENT_TH_SAFE] = mmclk * mute_safe_time;
	gs[PREFILL_FREQ_UP_EN] = !!prefill_enable;
	gs[PREFILL_FREQ_DOWN_EN] = !!prefill_enable;
	gs[DMA_ID_EN] = 15;
	gs[REQ_BURST_LEN] = 128;
	gs[MIU_PRE_ULTRA_MASK] = ratio_pre_ultra < 100 ? 0 : 1;
	gs[MIU_ULTRA_MASK] = ratio_ultra < 100 ? 0 : 1;
	gs[MIU_PREURGENT_MASK] = ratio_pre_urgent  < 100 ? 0 : 1;
	gs[MIU_URGENT_MASK] = ratio_urgent  < 100 ? 0 : 1;
	gs[MIU_URGENT_TH_HI] = mmclk * max_time * ratio_urgent / 100;
	/* stash */
	gs[REQ_STASH_EN] = stash_enable;
	gs[REQ_STASH_SIZE_SEL] = disp_adl_stash_size_sel(stash_page_size);
	gs[REQ_STASH_LEAD_CNT] = ROUNDUP(stash_lead_time * peak_bw, stash_page_size) / stash_page_size;
	/* bringup */
	//gs[HF_FENG_CK_EN] = 1;
	//gs[HG_FENG_CK_EN] = 1;
	//gs[ADL_UDMA_START] = 1;
	gs[FAKE_ACTIVE_EN_0] = 0;
	gs[FAKE_ACTIVE_EN_1] = 0;

	adl_dbg("mmclk %u\n", mmclk);
	for (i = 0; i < GS_ADL_FLD_NUM; i ++)
		adl_dbg(" %s = %u\n", gs_str[i], gs[i]);
	/* perf */
	mtk_adl_write_mask(handle, comp, REG_MIU_PREULTRA_TH_HI_00C8, gs[MIU_PREULTRA_TH_HI], ~0);
	mtk_adl_write_mask(handle, comp, REG_MIU_ULTRA_TH_HI_00CC, gs[MIU_ULTRA_TH_HI], ~0);
	mtk_adl_write_mask(handle, comp, REG_MIU_PREURGENT_TH_HI_00D0, gs[MIU_PREURGENT_TH_HI], ~0);
	mtk_adl_write_mask(handle, comp, REG_MIU_MUTE_URGENT_TH_HI_00D4, gs[MIU_MUTE_URGENT_TH_HI], ~0);
	mtk_adl_write_mask(handle, comp, REG_MIU_MUTE_URGENT_TH_SAFE_00D8, gs[MIU_MUTE_URGENT_TH_SAFE], ~0);
	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, gs[PREFILL_FREQ_UP_EN], REG_PREFILL_FREQ_UP_EN_00DC);
	SET_VAL_MASK(value, mask, gs[PREFILL_FREQ_DOWN_EN], REG_PREFILL_FREQ_DOWN_EN_00DC);
	mtk_adl_write_mask(handle, comp, REG_00DC_NR_ADL_BLDMA_CRC_BKA54A, value, ~0);
	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, gs[DMA_ID_EN], REG_DMA_ID_EN_01B8);
	mtk_adl_write_mask(handle, comp, REG_01B8_NR_ADL_BLDMA_CRC_BKA54A, gs[DMA_ID_EN], mask);
	mtk_adl_write_mask(handle, comp, REG_REQ_BURST_LEN_01D0, gs[REQ_BURST_LEN], ~0);
	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, gs[MIU_PRE_ULTRA_MASK], REG_MIU_PRE_ULTRA_MASK_01D4);
	SET_VAL_MASK(value, mask, gs[MIU_ULTRA_MASK], REG_MIU_ULTRA_MASK_01D4);
	SET_VAL_MASK(value, mask, gs[MIU_PREURGENT_MASK], REG_MIU_PREURGENT_MASK_01D4);
	SET_VAL_MASK(value, mask, gs[MIU_URGENT_MASK], REG_MIU_URGENT_MASK_01D4);
	mtk_adl_write_mask(handle, comp, REG_01D4_NR_ADL_BLDMA_CRC_BKA54A, value, mask);
	mtk_adl_write_mask(handle, comp, REG_MIU_URGENT_TH_HI_01DC, gs[MIU_URGENT_TH_HI], ~0);

	/* stash */
	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, gs[REQ_STASH_EN], REG_REQ_STASH_EN);
	SET_VAL_MASK(value, mask, gs[REQ_STASH_SIZE_SEL], REG_REQ_STASH_SIZE_SEL);
	mtk_adl_write_mask(handle, comp, DISP_ADL_UDMA_R_CTRL30, value, mask);
	mtk_adl_write_mask(handle, comp, REG_REQ_STASH_LEAD_CNT, gs[REQ_STASH_LEAD_CNT], ~0);

	/* Bring UP */
	// fake active
	mtk_adl_write_mask(handle, comp, REG_0020_NR_ADL_BLDMA_CRC_BKA54A, 0, ~0);
	mtk_adl_write_mask(handle, comp, REG_0024_NR_ADL_BLDMA_CRC_BKA54A, 0, ~0);
}

static void disp_adl_clk_on(struct cmdq_pkt *handle, struct mtk_ddp_comp *comp, bool en)
{
	uint32_t value, mask;

	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, en, REG_ADL_UDMA_START_01FC);
	SET_VAL_MASK(value, mask, en, REG_HG_FENG_CK_EN_01FC);
	SET_VAL_MASK(value, mask, en, REG_HF_FENG_CK_EN_01FC);
	mtk_adl_write_mask(handle, comp, REG_01FC_NR_ADL_BLDMA_BKA549, value, mask);
}

static void disp_adl_set_gce_merge(struct cmdq_pkt *handle, struct mtk_ddp_comp *comp)
{
	mtk_adl_write_mask(handle, comp, REG_0068_NR_ADL_BLDMA_CRC_BKA54A, 0, 0x1);
}

static void disp_adl_clear_gce_status_merge(struct cmdq_pkt *handle, struct mtk_ddp_comp *comp)
{
	uint32_t value, mask;

	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_ADL_DONE_GCE_CLR_0_0070);
	mtk_adl_write_mask(handle, comp, REG_0070_NR_ADL_BLDMA_CRC_BKA54A, value, mask);
	adl_dbg("value 0x%x mask 0x%x\n", value, mask);
}

static void  disp_adl_set_udma(struct cmdq_pkt *handle, struct mtk_ddp_comp *comp,
	int client, dma_addr_t addr, uint32_t size)
{
	uint32_t offset = (client - 1) * 0x18;
	uint32_t addr0 = (addr / 32) & 0xFFFF;
	uint32_t addr1 = (addr / 32) >> 16;
	uint32_t depth = ROUNDUP(size, 16) / 16;

	adl_dbg("client%d addr %pad(%x, %x) size %u depth %u\n", client, &addr, addr0, addr1, size, depth);
	mtk_adl_write_mask(handle, comp, REG_CLIENT1_BASEADR_0_0008 + offset, addr0, ~0);
	mtk_adl_write_mask(handle, comp, REG_CLIENT1_BASEADR_1_000C + offset, addr1, ~0);
	mtk_adl_write_mask(handle, comp, REG_CLIENT1_DEPTH_0010 + offset, depth, ~0);
}

static void disp_adl_client_trigger(struct cmdq_pkt *handle, struct mtk_ddp_comp *comp, int client)
{
	uint32_t offset = (client - 1) * 0x18;
	uint32_t value, mask;

	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, 0, REG_CLIENT1_TRIG_MODE_0004); // once trig
	SET_VAL_MASK(value, mask, 1, REG_CLIENT1_EN_0004);
	mtk_adl_write_mask(handle, comp, REG_0004_NR_ADL_BLDMA_BKA549 + offset, value, mask);
}

static void disp_adl_clients_trigger(struct cmdq_pkt *handle, struct mtk_ddp_comp *comp, int trig_clients)
{
	adl_dbg("trig_clients 0x%x\n", trig_clients);
	mtk_adl_write_mask(handle, comp, REG_ADL_SW_TRIG_00E4, trig_clients, ~0);
}

static void disp_adl_crc_set(struct cmdq_pkt *handle, struct mtk_ddp_comp *comp, uint32_t client)
{
	adl_dbg("client %u\n", client);
	mtk_adl_write_mask(handle, comp, REG_0004_NR_ADL_BLDMA_CRC_BKA54A, 1, ~0);
	mtk_adl_write_mask(handle, comp, REG_0018_NR_ADL_BLDMA_CRC_BKA54A, client, ~0);
}

static void disp_adl_crc_read(struct mtk_ddp_comp *comp)
{
	adl_dbg("crc 0x%x done 0x%x\n", readl(comp->regs + REG_001C_NR_ADL_BLDMA_CRC_BKA54A),
		readl(comp->regs + REG_0008_NR_ADL_BLDMA_CRC_BKA54A));
}

void disp_adl_timing_chg(struct cmdq_pkt *handle, struct mtk_drm_crtc *mtk_crtc)
{
	struct mtk_ddp_comp *comp;
	struct mtk_disp_adl *adl_data;
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;

	if (!priv->pq_adl)
		return;
	comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ADL, 0);
	if (comp) {
		disp_adl_golden(handle, comp, &mtk_crtc->base);
		adl_data = comp_to_adl(comp);
		if (mtk_crtc->is_dual_pipe && adl_data->companion)
			disp_adl_golden(handle, adl_data->companion, &mtk_crtc->base);
	}
}

void disp_adl_atomic_top(struct cmdq_pkt *handle, struct mtk_drm_crtc *mtk_crtc, struct mtk_retrig *retrig)
{
	struct mtk_ddp_comp *comp;
	struct mtk_ddp_comp *comp1 = NULL;
	struct mtk_disp_adl *adl_data;
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;
	int i;
	uint32_t trig_clients = 0, trig_num = 0;

	if (!priv->pq_adl)
		return;
	comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ADL, 0);
	if (!comp)
		return;
	if (!mtk_crtc->gce_obj.pkt_info || !mtk_crtc->gce_obj.pkt_info->cb_data) {
		adl_err("pkt_info or cb_data is NULL\n");
		return;
	}
	adl_data = comp_to_adl(comp);
	if (mtk_crtc->is_dual_pipe)
		comp1 = adl_data->companion;

	mtk_crtc->gce_obj.pkt_info->cb_data->adl_trig_clients = 0;
	adl_data->primary_data->trig_clients = 0;
	adl_data->primary_data->trig_num = 0;
	CRTC_MMP_EVENT_START(0, adl, 0, (unsigned long)handle);
	for (i = 0; i < ADL_MAX_CLIENTS; i++) {
		struct mtk_task_item *item;
		struct mtk_disp_adl_idata *idata;
		struct mtk_disp_adl_client *client;
		uint32_t id;

		client = adl_data->primary_data->clients[i];
		if (!client)
			continue;
		id = client->client_id;
		item = disp_adl_dequeue(client);
		CRTC_MMP_MARK(0, adl, 1, 0);
		if (!item) {
			//adl_dbg("id %u, idx %d nothing to do\n", id, i);
			continue;
		}
		mtk_tq_put_src(client->cur_item);
		CRTC_MMP_MARK(0, adl, 2, 0);
		client->cur_item = item;
		adl_dbg("id %u, idx %d dequeue success\n", id, i);
		idata = (struct mtk_disp_adl_idata *)mtk_tq_get_data(item);
		if (client->before_top)
			client->before_top(handle, client->client_comp);
		/* clk en at first client */
		if (!trig_clients) {
			disp_adl_clk_on(handle, comp, 1);
			if (comp1)
				disp_adl_clk_on(handle, comp1, 1);
		}
		disp_adl_set_udma(handle, comp, id, idata->gem->dma_addr, client->size);
		disp_adl_client_trigger(handle, comp, id);
		if (comp1) {
			disp_adl_set_udma(handle, comp1, id, idata->gem->dma_addr, client->size);
			disp_adl_client_trigger(handle, comp1, id);
		}
		trig_clients |= 1 << (id - 1);
		trig_num += 1;
		if (g_adl_crc_client && g_adl_crc_client == id) {
			disp_adl_crc_calculate(idata->gem->kvaddr, client->size);
			CRTC_MMP_MARK(0, adl, 3, 0);
		}
	}
	if (trig_clients) {
		uint32_t new_trigged;

		mtk_crtc->gce_obj.pkt_info->cb_data->adl_trig_clients = trig_clients;
		adl_data->primary_data->trig_clients = trig_clients;
		adl_data->primary_data->trig_num = trig_num;

		new_trigged = trig_clients & ~adl_data->primary_data->trigged_clients;
		if (new_trigged) {
			adl_data->primary_data->trigged_clients |= new_trigged;
			adl_data->primary_data->trigged_num += __builtin_popcount(new_trigged);
		}

		if (g_adl_crc_client) {
			disp_adl_crc_set(handle, comp, g_adl_crc_client);
			if (comp1)
				disp_adl_crc_set(handle, comp1, g_adl_crc_client);
		}
		disp_adl_clear_gce_status_merge(handle, comp);
		cmdq_pkt_clear_event(handle, mtk_crtc->gce_obj.event[EVENT_ADL_DONE]);
		disp_adl_clients_trigger(handle, comp, trig_clients);
		if (comp1) {
			disp_adl_clear_gce_status_merge(handle, comp1);
			cmdq_pkt_clear_event(handle, mtk_crtc->gce_obj.event[EVENT_ADL_DONE1]);
			disp_adl_clients_trigger(handle, comp1, trig_clients);
		}
		CRTC_MMP_MARK(0, adl, 4, trig_clients);
	}
	CRTC_MMP_EVENT_END(0, adl, 0, 0);
}

void disp_adl_atomic_btm(struct cmdq_pkt *handle, struct mtk_drm_crtc *mtk_crtc, struct mtk_retrig *retrig)
{
	struct mtk_ddp_comp *comp;
	struct mtk_ddp_comp *comp1 = NULL;
	struct mtk_disp_adl *adl_data;
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;
	uint32_t trig_clients;
	int i;

	if (!priv->pq_adl)
		return;
	comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ADL, 0);
	if (!comp)
		return;

	if (!mtk_crtc->gce_obj.pkt_info || !mtk_crtc->gce_obj.pkt_info->cb_data) {
		adl_err("pkt_info or cb_data is NULL\n");
		return;
	}

	trig_clients = mtk_crtc->gce_obj.pkt_info->cb_data->adl_trig_clients;

	if (!trig_clients)
		return;

	adl_data = comp_to_adl(comp);
	if (mtk_crtc->is_dual_pipe)
		comp1 = adl_data->companion;

	adl_dbg("trig_clients 0x%x retrig %d +\n", trig_clients, !!retrig);
	cmdq_pkt_wait_no_clear(handle, mtk_crtc->gce_obj.event[EVENT_ADL_DONE]);
	disp_adl_clk_on(handle, comp, 0);
	if (comp1) {
		cmdq_pkt_wait_no_clear(handle, mtk_crtc->gce_obj.event[EVENT_ADL_DONE1]);
		disp_adl_clk_on(handle, comp1, 0);
	}
	for (i = 0; i < ADL_MAX_CLIENTS; i++) {
		struct mtk_disp_adl_client *client = adl_data->primary_data->clients[i];

		if (trig_clients & (1 << i) && client && client->after_btm)
			client->after_btm(handle, client->client_comp);
	}
}

void disp_adl_clients_config(struct mtk_drm_crtc *mtk_crtc)
{
	struct mtk_ddp_comp *comp;
	struct mtk_ddp_comp *comp1 = NULL;
	struct mtk_disp_adl *adl_data;
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;
	int i;
	uint32_t trigged_num, trigged_clients, trig_clients = 0;
	struct cmdq_pkt *handle = NULL;

	if (!priv->pq_adl)
		return;
	comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ADL, 0);
	if (!comp)
		return;
	adl_data = comp_to_adl(comp);
	if (mtk_crtc->is_dual_pipe)
		comp1 = adl_data->companion;

	trigged_num = adl_data->primary_data->trigged_num;
	trigged_clients = adl_data->primary_data->trigged_clients;
	if (!trigged_num)
		return;

	mtk_crtc_pkt_create(&handle, &mtk_crtc->base,
		mtk_crtc->gce_obj.client[CLIENT_CFG]);

	if (!handle) {
		DDPPR_ERR("%s:%d NULL cmdq handle\n", __func__, __LINE__);
		return;
	}
	/* top half */
	for (i = 0; i < ADL_MAX_CLIENTS; i++) {
		struct mtk_task_item *item;
		struct mtk_disp_adl_idata *idata;
		struct mtk_disp_adl_client *client;
		uint32_t id;

		client = adl_data->primary_data->clients[i];
		if (!client)
			continue;
		id = client->client_id;
		item = client->cur_item;
		if (!item)
			continue;
		adl_dbg("id %u, idx %d has item\n", id, i);
		idata = (struct mtk_disp_adl_idata *)mtk_tq_get_data(item);
		/* clk en at first client */
		if (!trig_clients) {
			disp_adl_clk_on(handle, comp, 1);
			if (comp1)
				disp_adl_clk_on(handle, comp1, 1);
		}
		disp_adl_set_udma(handle, comp, id, idata->gem->dma_addr, client->size);
		disp_adl_client_trigger(handle, comp, id);
		if (comp1) {
			disp_adl_set_udma(handle, comp1, id, idata->gem->dma_addr, client->size);
			disp_adl_client_trigger(handle, comp1, id);
		}
		trig_clients |= 1 << (id - 1);
	}
	if (trig_clients != trigged_clients)
		adl_warn("triggered clients not match 0x%x 0x%x\n", trig_clients, trigged_clients);
	if (trig_clients) {
		CRTC_MMP_EVENT_START(0, adl_cfg, 1, trig_clients);
		disp_adl_clear_gce_status_merge(handle, comp);
		cmdq_pkt_clear_event(handle, mtk_crtc->gce_obj.event[EVENT_ADL_DONE]);
		disp_adl_clients_trigger(handle, comp, trig_clients);
		if (comp1) {
			disp_adl_clear_gce_status_merge(handle, comp1);
			cmdq_pkt_clear_event(handle, mtk_crtc->gce_obj.event[EVENT_ADL_DONE1]);
			disp_adl_clients_trigger(handle, comp1, trig_clients);
		}
		/* btm half */
		cmdq_pkt_wait_no_clear(handle, mtk_crtc->gce_obj.event[EVENT_ADL_DONE]);
		disp_adl_clk_on(handle, comp, 0);
		if (comp1) {
			cmdq_pkt_wait_no_clear(handle, mtk_crtc->gce_obj.event[EVENT_ADL_DONE1]);
			disp_adl_clk_on(handle, comp1, 0);
		}
		CRTC_MMP_EVENT_END(0, adl_cfg, 2, (unsigned long)handle);
	}
	if (mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_IDLEMGR_ASYNC))
		mtk_drm_idle_async_flush(&mtk_crtc->base, USER_SW_ASYNC_ADL, handle);
	else {
		cmdq_pkt_flush(handle);
		cmdq_pkt_destroy(handle);
	}
}

void disp_adl_atomic_cb(struct mtk_cmdq_cb_data *cb_data)
{
	int i;
	struct drm_crtc_state *crtc_state;
	struct drm_atomic_state *atomic_state;
	struct drm_crtc *crtc;
	struct mtk_drm_crtc *mtk_crtc;
	struct mtk_ddp_comp *comp;
	struct mtk_disp_adl *adl_data;
	struct mtk_drm_private *priv;
	//uint32_t t0, t1, t2, t3;

	if (!cb_data->adl_trig_clients || !g_adl_crc_client)
		return;
	if (cb_data->is_retrig) {
		crtc = cb_data->crtc;
		mtk_crtc = to_mtk_crtc(crtc);
	} else {
		crtc_state = cb_data->state;
		atomic_state = crtc_state->state;
		crtc = crtc_state->crtc;
		mtk_crtc = to_mtk_crtc(crtc);
	}

	if (unlikely(!mtk_crtc)) {
		adl_err("%s:%d invalid pointer mtk_crtc\n",
			__func__, __LINE__);
		return;
	}

	if (mtk_crtc->base.dev && mtk_crtc->base.dev->dev_private)
		priv = mtk_crtc->base.dev->dev_private;
	else if (!priv) {
		adl_err("%s:%d errors with NULL mtk_crtc->base.dev->dev_private\n",
			__func__, __LINE__);
		return;
	}

	if (!priv->pq_adl)
		return;
	comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ADL, 0);
	if (!comp)
		return;
	adl_dbg("+\n");
	adl_data = comp_to_adl(comp);
	disp_adl_crc_read(comp);
	if (mtk_crtc->is_dual_pipe && adl_data->companion)
		disp_adl_crc_read(adl_data->companion);
	CRTC_MMP_MARK(0, adl, 5, (unsigned long)cb_data->cmdq_handle);
}

static void disp_adl_primary_data_init(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_adl *adl_data = comp_to_adl(comp);

	if (adl_data->is_right_pipe) {
		struct mtk_disp_adl *companion_adl_data = comp_to_adl(adl_data->companion);

		kfree(adl_data->primary_data);
		adl_data->primary_data = NULL;
		adl_data->primary_data = companion_adl_data->primary_data;
	}
}

static int disp_adl_io_cmd(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle,
		enum mtk_ddp_io_cmd cmd, void *params)
{
	struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;
	struct mtk_disp_adl *adl_data = comp_to_adl(comp);

	if (!priv->pq_adl)
		return 0;

	switch (cmd) {
	case PQ_FILL_COMP_PIPE_INFO:
	{
		struct mtk_disp_adl *data = comp_to_adl(comp);
		bool *is_right_pipe = &data->is_right_pipe;
		int ret, *path_order = &data->path_order;
		struct mtk_ddp_comp **companion = &data->companion;
		struct mtk_disp_adl *companion_data;

		if (atomic_read(&comp->mtk_crtc->pq_data->pipe_info_filled) == 1)
			break;
		ret = disp_pq_helper_fill_comp_pipe_info(comp, path_order, is_right_pipe, companion);
		if (!ret && comp->mtk_crtc->is_dual_pipe && data->companion) {
			companion_data = comp_to_adl(data->companion);
			companion_data->path_order = data->path_order;
			companion_data->is_right_pipe = !data->is_right_pipe;
			companion_data->companion = comp;
		}
		disp_adl_primary_data_init(comp);
		if (comp->mtk_crtc->is_dual_pipe && data->companion)
			disp_adl_primary_data_init(data->companion);
		break;
	}
	case PMQOS_GET_LARB_PORT_HRT_BW: // channel bw
		break;
	case PMQOS_UPDATE_BW: // srt
		break;
	case PMQOS_SET_HRT_BW: // port
	case PMQOS_SET_HRT_BW_DELAY:
	{
		uint32_t stash_bw, bw_val, min_port_bw, min_stash_port_bw;
		uint32_t en, trig_num, bw_base = *(unsigned int *)params;

		if (!mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_MMQOS_SUPPORT))
			break;

		if (cmd == PMQOS_SET_HRT_BW_DELAY)
			trig_num = adl_data->primary_data->trig_num;
		else
			trig_num = adl_data->primary_data->trigged_num;
		trig_num = 4;
		en = !!bw_base && trig_num;

		min_stash_port_bw = adl_data->data->min_stash_port_bw;
		min_port_bw = adl_data->data->min_port_bw;
		bw_val = trig_num * 1000;
		bw_val = bw_val > min_port_bw ? bw_val : min_port_bw;
		bw_val *= (en > 0) ? 1 : 0;
		stash_bw = bw_val / 256;
		stash_bw = stash_bw > min_stash_port_bw ? stash_bw : min_stash_port_bw;
		stash_bw *= (en > 0) ? 1 : 0;
		if(bw_val == adl_data->last_hrt)
			break;
		adl_data->last_hrt = bw_val;
		__mtk_disp_set_module_hrt(adl_data->hrt_qos_req,
				comp, bw_val, priv->data->respective_ostdl);
		__mtk_disp_set_module_hrt(adl_data->stash_qos_req,
				comp, stash_bw, priv->data->respective_ostdl);

		adl_dbg("port hrt %d %d\n", bw_val, stash_bw);
		break;
	}
	default:
		break;
	}

	return 0;
}

static void disp_adl_config(struct mtk_ddp_comp *comp,
			     struct mtk_ddp_config *cfg,
			     struct cmdq_pkt *handle)
{
	struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;

	//if (priv->data->mmsys_id == MMSYS_MT6995) {
		// done fp sel
	//	mtk_adl_write_mask(handle, comp, REG_0090_NR_ADL_BLDMA_CRC_BKA54A, 1, 0x1);
	//}
	disp_adl_golden(handle, comp, &comp->mtk_crtc->base);
	disp_adl_set_gce_merge(handle, comp);
	mtk_adl_write_mask(handle, comp, REG_ADL_SW_TRIG_EN_00E0, ~0, ~0);
	disp_adl_clk_on(handle, comp, 0);
}

static void disp_adl_first_cfg(struct mtk_ddp_comp *comp,
	       struct mtk_ddp_config *cfg, struct cmdq_pkt *handle)
{
	disp_adl_config(comp, cfg, handle);
}

static void disp_adl_start(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
}

static void disp_adl_stop(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_adl *adl_data = comp_to_adl(comp);

	adl_data->qos_srt = 0;
}

static void disp_adl_prepare(struct mtk_ddp_comp *comp)
{
	DDPINFO("%s, comp: %s\n", __func__, mtk_dump_comp_str(comp));
	mtk_ddp_comp_clk_prepare(comp);
}

static void disp_adl_unprepare(struct mtk_ddp_comp *comp)
{
	DDPINFO("%s, comp: %s\n", __func__, mtk_dump_comp_str(comp));
	mtk_ddp_comp_clk_unprepare(comp);
}

static int disp_adl_bind(struct device *dev, struct device *master,
			       void *data)
{
	struct mtk_disp_adl *adl_data = dev_get_drvdata(dev);
	struct mtk_ddp_comp *comp = &adl_data->ddp_comp;
	struct drm_device *drm_dev = data;
	int ret;

	pr_notice("%s+\n", __func__);
	ret = mtk_ddp_comp_register(drm_dev, &adl_data->ddp_comp);
	if (ret < 0) {
		dev_err(dev, "Failed to register component %s: %d\n",
			dev->of_node->full_name, ret);
		return ret;
	}
	mtk_disp_icc_get(dev, comp, &adl_data->qos_req, "qos");
	mtk_disp_icc_get(dev, comp, &adl_data->hrt_qos_req, "hrt_qos");
	mtk_disp_icc_get(dev, comp, &adl_data->stash_qos_req, "stash_qos");
	return 0;
}

static void disp_adl_unbind(struct device *dev, struct device *master,
				  void *data)
{
	struct mtk_disp_adl *priv = dev_get_drvdata(dev);
	struct drm_device *drm_dev = data;

	pr_notice("%s+\n", __func__);
	mtk_ddp_comp_unregister(drm_dev, &priv->ddp_comp);
}

static const struct mtk_ddp_comp_funcs mtk_disp_adl_funcs = {
	.config = disp_adl_config,
	.first_cfg = disp_adl_first_cfg,
	.start = disp_adl_start,
	.stop = disp_adl_stop,
	.prepare = disp_adl_prepare,
	.unprepare = disp_adl_unprepare,
	.io_cmd = disp_adl_io_cmd,
};

static const struct component_ops mtk_disp_adl_component_ops = {
	.bind	= disp_adl_bind,
	.unbind = disp_adl_unbind,
};

static int disp_adl_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mtk_disp_adl *priv;
	enum mtk_ddp_comp_id comp_id;
	int ret = -1;

	pr_notice("%s+\n", __func__);

	priv = devm_kzalloc(dev, sizeof(*priv), GFP_KERNEL);
	if (priv == NULL)
		return -ENOMEM;
	priv->primary_data = kzalloc(sizeof(*priv->primary_data), GFP_KERNEL);
	if (priv->primary_data == NULL) {
		ret = -ENOMEM;
		PQPR_ERR("%s, Failed to alloc primary_data %d\n", __func__, ret);
		goto error_dev_init;
	}

	comp_id = mtk_ddp_comp_get_id(dev->of_node, MTK_DISP_ADL);
	if ((int)comp_id < 0) {
		PQPR_ERR("Failed to identify by alias: %d\n", comp_id);
		ret = (int)comp_id;
		goto error_primary;
	}

	ret = mtk_ddp_comp_init(dev, dev->of_node, &priv->ddp_comp, comp_id,
				&mtk_disp_adl_funcs);
	if (ret != 0) {
		PQPR_ERR("Failed to initialize component: %d\n", ret);
		goto error_primary;
	}

	priv->data = of_device_get_match_data(dev);

	platform_set_drvdata(pdev, priv);

	mtk_ddp_comp_pm_enable(&priv->ddp_comp);

	ret = component_add(dev, &mtk_disp_adl_component_ops);
	if (ret != 0) {
		dev_err(dev, "Failed to add component: %d\n", ret);
		mtk_ddp_comp_pm_disable(&priv->ddp_comp);
	}
	pr_notice("%s %s ret %d adl_data %p adl_comp %p pdev %p-\n", __func__,
		mtk_dump_comp_str(&priv->ddp_comp), ret, priv, &priv->ddp_comp, pdev);

	DDPMSG("%s- %d\n", __func__, comp_id);
	return ret;

error_primary:
	if (ret < 0)
		kfree(priv->primary_data);
error_dev_init:
	if (ret < 0)
		devm_kfree(dev, priv);

	return ret;
}

static void disp_adl_remove(struct platform_device *pdev)
{
	struct mtk_disp_adl *priv = dev_get_drvdata(&pdev->dev);

	component_del(&pdev->dev, &mtk_disp_adl_component_ops);
	DDPMSG("%s-\n", __func__);
	mtk_ddp_comp_pm_disable(&priv->ddp_comp);
}

static const struct mtk_disp_adl_data mt6995_adl_driver_data = {
	.gs_param = {
		.max_time = 50,
		.ratio_pre_ultra = 0,
		.ratio_ultra = 60,
		.ratio_pre_urgent = 102,
		.ratio_urgent = 80,
		.mute_urgent_high_time = 48,
		.mute_safe_time = 48,
		.stash_lead_time = 20,
	},
	.min_port_bw = 1025,
	.min_stash_port_bw = 49,

};

static const struct of_device_id mtk_disp_adl_driver_dt_match[] = {
	{ .compatible = "mediatek,mt6995-disp-adl",
	  .data = &mt6995_adl_driver_data},
	{},
};

MODULE_DEVICE_TABLE(of, mtk_disp_adl_driver_dt_match);

struct platform_driver mtk_disp_adl_driver = {
	.probe = disp_adl_probe,
	.remove = disp_adl_remove,
	.driver = {

			.name = "mediatek-disp-adl",
			.owner = THIS_MODULE,
			.of_match_table = mtk_disp_adl_driver_dt_match,
		},
};

void disp_adl_dump(struct mtk_ddp_comp *comp)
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

void disp_adl_debug(struct drm_crtc *crtc, const char *opt)
{
	struct mtk_ddp_comp *comp;
	struct mtk_disp_adl *adl_data;
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);

	comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ADL, 0);
	if (!comp) {
		DDPMSG("[ADL DEBUG] no comp\n");
		return;
	}
	adl_data = comp_to_adl(comp);
	if (!adl_data->primary_data) {
		DDPMSG("[ADL DEBUG] no primary_data\n");
		return;
	}

	if (strncmp(opt, "crc_client:", 11) == 0) {
		unsigned int val, ret;

		ret = sscanf(opt, "crc_client:%d\n", &val);
		if (ret != 1) {
			DDPMSG("[ADL DEBUG] error to parse cmd %s\n", opt);
			return;
		}
		g_adl_crc_client = val;
		DDPMSG("[ADL DEBUG] adl_crc_client %u\n", g_adl_crc_client);
	} else if (strncmp(opt, "en:", 3) == 0) {
		int i;

		priv->pq_adl = strncmp(opt + 3, "1", 1) == 0;
		DDPMSG("[ADL DEBUG] pq_adl %u\n", priv->pq_adl);

		/* sync pq_adl to all connected clients */
		for (i = 0; i < ADL_MAX_CLIENTS; i++) {
			struct mtk_disp_adl_client *client = adl_data->primary_data->clients[i];

			if (!client)
				continue;
			client->pq_adl = priv->pq_adl;
			DDPMSG("[ADL DEBUG] client %u pq_adl %u\n", client->client_id, client->pq_adl);
		}
	}
}

