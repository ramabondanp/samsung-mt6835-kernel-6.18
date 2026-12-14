// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 * Author: Alex Sheng <alex.sheng@mediatek.com>
 */

#include <linux/component.h>
#include <linux/dma-mapping.h>
#include <linux/module.h>
#include <linux/of_device.h>
#include <linux/platform_device.h>
#include <cmdq-util.h>
#include <mtk-smmu-v3.h>

#include "mtk-mml-buf.h"
#include "mtk-mml-color.h"
#include "mtk-mml-core.h"
#include "mtk-mml-driver.h"
#include "mtk-mml-mat-fw.h"
#include "tile_driver.h"
#include "mtk-mml-tile.h"
#include "tile_mdp_func.h"
#include "mtk-mml-mmp.h"
#include "mtk-mml-pq-core.h"
#include "mtk-mml-c3d.h"
#include "mtk-mml-hdr.h"

#undef pr_fmt
#define pr_fmt(fmt) "[mml_pq_adl]" fmt

#define ADL_WAIT_TIMEOUT_MS		(50)
#define DISP_CLK_FREQ			(364)
#define PREULTRA_WORK_TIME		(5)
#define ULTRA_WORK_TIME			(10)
#define PREURGENT_WORK_TIME		(15)
#define URGENT_WORK_TIME		(20)
#define MUTE_URGENT_WORK_TIME	(20)
#define MUTE_SAFE_WORK_TIME		(48)

/* ADL stash leading time in us */
int adl_stash_lead_time = 12;
module_param(adl_stash_lead_time, int, 0644);

enum mml_adl_reg_index {
	ADL_0004_NR_ADL_BLDMA_BKA549,
	ADL_0008_NR_ADL_BLDMA_BKA549,
	ADL_000C_NR_ADL_BLDMA_BKA549,
	ADL_0010_NR_ADL_BLDMA_BKA549,
	ADL_001C_NR_ADL_BLDMA_BKA549,
	ADL_0020_NR_ADL_BLDMA_BKA549,
	ADL_0024_NR_ADL_BLDMA_BKA549,
	ADL_0028_NR_ADL_BLDMA_BKA549,
	ADL_0034_NR_ADL_BLDMA_BKA549,
	ADL_0038_NR_ADL_BLDMA_BKA549,
	ADL_003C_NR_ADL_BLDMA_BKA549,
	ADL_0040_NR_ADL_BLDMA_BKA549,
	ADL_004C_NR_ADL_BLDMA_BKA549,
	ADL_0050_NR_ADL_BLDMA_BKA549,
	ADL_0054_NR_ADL_BLDMA_BKA549,
	ADL_0058_NR_ADL_BLDMA_BKA549,
	ADL_0064_NR_ADL_BLDMA_BKA549,
	ADL_0068_NR_ADL_BLDMA_BKA549,
	ADL_006C_NR_ADL_BLDMA_BKA549,
	ADL_0070_NR_ADL_BLDMA_BKA549,
	ADL_00E0_NR_ADL_BLDMA_BKA549,
	ADL_00E4_NR_ADL_BLDMA_BKA549,
	ADL_01FC_NR_ADL_BLDMA_BKA549,
	ADL_0020_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_0024_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_0028_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_0038_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_0040_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_0048_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_0050_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_0054_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_0058_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_005C_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_0060_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_0064_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_0068_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_006C_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_0070_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_00C8_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_00CC_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_00D0_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_00D4_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_00D8_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_00DC_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_01D4_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_01DC_NR_ADL_BLDMA_CRC_BKA54A,
	ADL_UDMA_R_CTRL30,
	ADL_UDMA_R_CTRL36,
	ADL_REG_MAX_COUNT
};

enum adl_client_index {
	ADL_CLIENT_FG,
	ADL_CLIENT_AAL,
	ADL_CLIENT_HDR,
	ADL_CLIENT_C3D,
};

static const u16 adl_reg_table_mt6995[ADL_REG_MAX_COUNT] = {
	[ADL_0004_NR_ADL_BLDMA_BKA549] = 0x0004,
	[ADL_0008_NR_ADL_BLDMA_BKA549] = 0x0008,
	[ADL_000C_NR_ADL_BLDMA_BKA549] = 0x000C,
	[ADL_0010_NR_ADL_BLDMA_BKA549] = 0x0010,
	[ADL_001C_NR_ADL_BLDMA_BKA549] = 0x001C,
	[ADL_0020_NR_ADL_BLDMA_BKA549] = 0x0020,
	[ADL_0024_NR_ADL_BLDMA_BKA549] = 0x0024,
	[ADL_0028_NR_ADL_BLDMA_BKA549] = 0x0028,
	[ADL_0034_NR_ADL_BLDMA_BKA549] = 0x0034,
	[ADL_0038_NR_ADL_BLDMA_BKA549] = 0x0038,
	[ADL_003C_NR_ADL_BLDMA_BKA549] = 0x003C,
	[ADL_0040_NR_ADL_BLDMA_BKA549] = 0x0040,
	[ADL_004C_NR_ADL_BLDMA_BKA549] = 0x004C,
	[ADL_0050_NR_ADL_BLDMA_BKA549] = 0x0050,
	[ADL_0054_NR_ADL_BLDMA_BKA549] = 0x0054,
	[ADL_0058_NR_ADL_BLDMA_BKA549] = 0x0058,
	[ADL_0064_NR_ADL_BLDMA_BKA549] = 0x0064,
	[ADL_0068_NR_ADL_BLDMA_BKA549] = 0x0068,
	[ADL_006C_NR_ADL_BLDMA_BKA549] = 0x006C,
	[ADL_0070_NR_ADL_BLDMA_BKA549] = 0x0070,
	[ADL_00E0_NR_ADL_BLDMA_BKA549] = 0x00E0,
	[ADL_00E4_NR_ADL_BLDMA_BKA549] = 0x00E4,
	[ADL_01FC_NR_ADL_BLDMA_BKA549] = 0x01FC,
	[ADL_0020_NR_ADL_BLDMA_CRC_BKA54A] = 0x0220,
	[ADL_0024_NR_ADL_BLDMA_CRC_BKA54A] = 0x0224,
	[ADL_0028_NR_ADL_BLDMA_CRC_BKA54A] = 0x0228,
	[ADL_0038_NR_ADL_BLDMA_CRC_BKA54A] = 0x0238,
	[ADL_0040_NR_ADL_BLDMA_CRC_BKA54A] = 0x0240,
	[ADL_0048_NR_ADL_BLDMA_CRC_BKA54A] = 0x0248,
	[ADL_0050_NR_ADL_BLDMA_CRC_BKA54A] = 0x0250,
	[ADL_0054_NR_ADL_BLDMA_CRC_BKA54A] = 0x0254,
	[ADL_0058_NR_ADL_BLDMA_CRC_BKA54A] = 0x0258,
	[ADL_005C_NR_ADL_BLDMA_CRC_BKA54A] = 0x025C,
	[ADL_0060_NR_ADL_BLDMA_CRC_BKA54A] = 0x0260,
	[ADL_0064_NR_ADL_BLDMA_CRC_BKA54A] = 0x0264,
	[ADL_0068_NR_ADL_BLDMA_CRC_BKA54A] = 0x0268,
	[ADL_006C_NR_ADL_BLDMA_CRC_BKA54A] = 0x026C,
	[ADL_0070_NR_ADL_BLDMA_CRC_BKA54A] = 0x0270,
	[ADL_00C8_NR_ADL_BLDMA_CRC_BKA54A] = 0x02C8,
	[ADL_00CC_NR_ADL_BLDMA_CRC_BKA54A] = 0x02CC,
	[ADL_00D0_NR_ADL_BLDMA_CRC_BKA54A] = 0x02D0,
	[ADL_00D4_NR_ADL_BLDMA_CRC_BKA54A] = 0x02D4,
	[ADL_00D8_NR_ADL_BLDMA_CRC_BKA54A] = 0x02D8,
	[ADL_00DC_NR_ADL_BLDMA_CRC_BKA54A] = 0x02DC,
	[ADL_01D4_NR_ADL_BLDMA_CRC_BKA54A] = 0x03D4,
	[ADL_01DC_NR_ADL_BLDMA_CRC_BKA54A] = 0x03DC,
	[ADL_UDMA_R_CTRL30] = 0x046C,
	[ADL_UDMA_R_CTRL36] = 0x0470
};

/* SMI offset */
#define SMI_LARB_NON_SEC_CON		0x380

enum adl_label {
	ADL_0008_NR_ADL_BLDMA_BKA549_LABEL,
	ADL_0020_NR_ADL_BLDMA_BKA549_LABEL,
	ADL_0038_NR_ADL_BLDMA_BKA549_LABEL,
	ADL_0050_NR_ADL_BLDMA_BKA549_LABEL,
	ADL_0068_NR_ADL_BLDMA_BKA549_LABEL,
	ADL_000C_NR_ADL_BLDMA_BKA549_LABEL,
	ADL_0024_NR_ADL_BLDMA_BKA549_LABEL,
	ADL_003C_NR_ADL_BLDMA_BKA549_LABEL,
	ADL_0054_NR_ADL_BLDMA_BKA549_LABEL,
	ADL_006C_NR_ADL_BLDMA_BKA549_LABEL,
	ADL_LABEL_TOTAL
};

/* client 1~5: reg for assigning buf addr. */
static const u16 adl_buf_addr[] = {
	ADL_0008_NR_ADL_BLDMA_BKA549,
	ADL_0020_NR_ADL_BLDMA_BKA549,
	ADL_0038_NR_ADL_BLDMA_BKA549,
	ADL_0050_NR_ADL_BLDMA_BKA549,
	ADL_0068_NR_ADL_BLDMA_BKA549,
};

/* client 1~5: reg for assigning buf addr. msb */
static const u16 adl_buf_addr_msb[] = {
	ADL_000C_NR_ADL_BLDMA_BKA549,
	ADL_0024_NR_ADL_BLDMA_BKA549,
	ADL_003C_NR_ADL_BLDMA_BKA549,
	ADL_0054_NR_ADL_BLDMA_BKA549,
	ADL_006C_NR_ADL_BLDMA_BKA549,
};

/* client 1~5: reg for assigning buf depth */
static const u16 adl_buf_depth[] = {
	ADL_0010_NR_ADL_BLDMA_BKA549,
	ADL_0028_NR_ADL_BLDMA_BKA549,
	ADL_0040_NR_ADL_BLDMA_BKA549,
	ADL_0058_NR_ADL_BLDMA_BKA549,
	ADL_0070_NR_ADL_BLDMA_BKA549,
};

/* client 1~5: reg for enable client */
static const u16 adl_client_enable[] = {
	ADL_0004_NR_ADL_BLDMA_BKA549,
	ADL_001C_NR_ADL_BLDMA_BKA549,
	ADL_0034_NR_ADL_BLDMA_BKA549,
	ADL_004C_NR_ADL_BLDMA_BKA549,
	ADL_0064_NR_ADL_BLDMA_BKA549,
};

/* client 1~5: reg for assigning buf addr. */
static const u16 adl_buf_addr_label[] = {
	ADL_0008_NR_ADL_BLDMA_BKA549_LABEL,
	ADL_0020_NR_ADL_BLDMA_BKA549_LABEL,
	ADL_0038_NR_ADL_BLDMA_BKA549_LABEL,
	ADL_0050_NR_ADL_BLDMA_BKA549_LABEL,
	ADL_0068_NR_ADL_BLDMA_BKA549_LABEL,
};

/* client 1~5: reg for assigning buf addr. msb */
static const u16 adl_buf_addr_msb_label[] = {
	ADL_000C_NR_ADL_BLDMA_BKA549_LABEL,
	ADL_0024_NR_ADL_BLDMA_BKA549_LABEL,
	ADL_003C_NR_ADL_BLDMA_BKA549_LABEL,
	ADL_0054_NR_ADL_BLDMA_BKA549_LABEL,
	ADL_006C_NR_ADL_BLDMA_BKA549_LABEL,
};

struct adl_data {
	const u16 *reg_table;
	bool stash;		/* enable stash prefetch with delay time */
	bool ddren_reg;		/* platform with ddren reg */

	/* threshold golden setting for racing mode */
	// struct adl_golden golden[GOLDEN_FMT_TOTAL];
	u32 ostdl_stash_min;
	u32 ostdl_afbc_stash_min;
};

static const struct adl_data mt6995_mml_adl_data = {
	.reg_table = adl_reg_table_mt6995,
	.stash = true,
	.ddren_reg = true,
	.ostdl_stash_min = 49,
	.ostdl_afbc_stash_min = 513,
};

struct mml_comp_adl {
	struct mml_comp comp;
	const struct adl_data *data;
	struct device *mmu_dev;	/* for dmabuf to iova */
	struct device *mmu_dev_sec; /* for secure dmabuf to secure iova */

	u16 event_merge_done;

	/* smi register to config sram/dram mode */
	phys_addr_t smi_larb_con;

	u32 sram_cnt;
	u64 sram_pa;
	struct mutex sram_mutex;
};

struct adl_frame_data {
	u32 datasize;		/* qos data size in bytes */
	bool config_success;
	bool buf_success;
	u16 labels[ADL_LABEL_TOTAL];
};

static inline struct adl_frame_data *adl_frm_data(struct mml_comp_config *ccfg)
{
	return ccfg->data;
}

static inline struct mml_comp_adl *comp_to_adl(struct mml_comp *comp)
{
	return container_of(comp, struct mml_comp_adl, comp);
}

static s32 adl_prepare(struct mml_comp *comp, struct mml_task *task,
			struct mml_comp_config *ccfg)
{

	ccfg->data = kzalloc(sizeof(struct adl_frame_data), GFP_KERNEL);
	if (!ccfg->data)
		return -ENOMEM;

	return (s32)sizeof(struct adl_frame_data);
}

static u32 adl_get_label_count(struct mml_comp *comp, struct mml_task *task,
				struct mml_comp_config *ccfg)
{
	return ADL_LABEL_TOTAL;
}

static void adl_relay(struct mml_comp *comp, struct cmdq_pkt *pkt, const phys_addr_t base_pa,
		      u32 relay)
{
	// struct mml_comp_adl *adl = comp_to_adl(comp);

	/* TODO: copy c3d/hdr/aal default curve to adl buffer */
}

static s32 adl_config_init(struct mml_comp *comp, struct mml_task *task,
			   struct mml_comp_config *ccfg)
{
	struct cmdq_pkt *pkt = task->pkts[ccfg->pipe];
	const phys_addr_t base_pa = comp->base_pa;
	struct mml_comp_adl *adl = comp_to_adl(comp);
	struct mml_frame_config *cfg = task->config;
	const struct mml_frame_dest *dest = &cfg->info.dest[ccfg->node->out_idx];
	bool adl_fg_en = dest->pq_config.en_fg & dest->pq_config.en_adl_fg;
	bool adl_c3d_en = dest->pq_config.en_c3d & dest->pq_config.en_adl_c3d;
	bool adl_hdr_en = dest->pq_config.en_hdr & dest->pq_config.en_adl_hdr;
	/* TODO: bool adl_aal_en = dest->pq_config.en_adl_aal; */

	/* TODO: && !adl_aal_en */
	if (!adl_fg_en && !adl_c3d_en && !adl_hdr_en)
		return 0;

	cmdq_pkt_write(pkt, NULL,
		base_pa + adl->data->reg_table[ADL_0020_NR_ADL_BLDMA_CRC_BKA54A],
		0x0, U32_MAX);
	cmdq_pkt_write(pkt, NULL,
		base_pa + adl->data->reg_table[ADL_0024_NR_ADL_BLDMA_CRC_BKA54A],
		0x0, U32_MAX);
	cmdq_pkt_write(pkt, NULL,
		base_pa + adl->data->reg_table[ADL_01FC_NR_ADL_BLDMA_BKA549],
		0x0000B800 | (task->config->shadow ? 0 : 1) << 14, U32_MAX);
	return 0;
}

static struct mml_pq_comp_config_result *get_adl_comp_config_result(
	struct mml_task *task)
{
	return task->pq_task->comp_config.result;
}

static bool set_adl_buffer(struct mml_comp *comp, struct mml_comp_config *ccfg,
	struct mml_task *task, struct mml_pq_dma_buffer **adl_buf,
	u8 *curve, u32 size, u8 client)
{
	struct cmdq_pkt *pkt = task->pkts[ccfg->pipe];
	const phys_addr_t base_pa = comp->base_pa;
	struct mml_comp_adl *adl = comp_to_adl(comp);
	struct adl_frame_data *adl_frm = adl_frm_data(ccfg);
	struct mml_task_reuse *reuse = &task->reuse[ccfg->pipe];
	struct mml_pipe_cache *cache = &task->config->cache[ccfg->pipe];
	struct device *dev = smmu_v3_enabled()?
		adl->mmu_dev : task->config->path[ccfg->pipe]->clt->chan->mbox->dev;
	dma_addr_t buf_iova;

	mml_pq_msg("%s engine_id[%d] size[%d] client[%d]",
		__func__, comp->id, size, client);

	mml_pq_trace_begin("%s buf_create", __func__);
	mml_mmp(adl_buf_create, MMPROFILE_FLAG_START, task->job.jobid, size);
	mml_pq_get_dma_buffer(task, ccfg->pipe, dev, adl_buf, size);
	mml_mmp(adl_buf_create, MMPROFILE_FLAG_END, task->job.jobid, client);
	mml_pq_trace_end();
	if (unlikely(!(*adl_buf)) || unlikely(!(*adl_buf)->va) || unlikely(!(*adl_buf)->pa)) {
		mml_err("%s job_id[%d] dma buf is null size[%d]",
			__func__, task->job.jobid, size);
		return false;
	}
	mml_pq_trace_begin("%s memcpy", __func__);
	mml_mmp(adl_memcpy, MMPROFILE_FLAG_START, task->job.jobid, size);
	memcpy((*adl_buf)->va, curve, size);
	mml_mmp(adl_memcpy, MMPROFILE_FLAG_END, task->job.jobid, client);
	mml_pq_trace_end();
	mml_pq_trace_begin("%s dma_sync", __func__);
	mml_mmp(adl_sync, MMPROFILE_FLAG_START, task->job.jobid, size);
	dma_sync_single_range_for_device(dev, (*adl_buf)->pa, 0, size, DMA_TO_DEVICE);
	mml_mmp(adl_sync, MMPROFILE_FLAG_END, task->job.jobid, client);
	mml_pq_trace_end();

	/* each base addr. corresponds to a data unit of 32 bytes */
	buf_iova = (*adl_buf)->pa >> 5;
	mml_write(comp->id, pkt, base_pa + adl->data->reg_table[adl_buf_addr[client]],
		buf_iova & 0xFFFF,
		U32_MAX, reuse, cache, &adl_frm->labels[adl_buf_addr_label[client]]);
	mml_write(comp->id, pkt, base_pa + adl->data->reg_table[adl_buf_addr_msb[client]],
		DO_SHIFT_RIGHT(buf_iova, 16),
		U32_MAX, reuse, cache, &adl_frm->labels[adl_buf_addr_msb_label[client]]);

	cmdq_pkt_write(pkt, NULL, base_pa + adl->data->reg_table[adl_buf_depth[client]],
		size >> 4, U32_MAX);
	cmdq_pkt_write(pkt, NULL, base_pa + adl->data->reg_table[adl_client_enable[client]],
		0x1, U32_MAX);

	mml_pq_msg("%s job_id[%d] client[%d] iova[%pad] adl_buf[0x%llX] adb_buf_msb[0x%llX]",
		__func__, task->job.jobid, client, &(*adl_buf)->pa,
		buf_iova & 0xFFFF, DO_SHIFT_RIGHT(buf_iova, 16));

	return true;
}

static bool set_adl_buffer_reuse(struct mml_comp *comp, struct mml_comp_config *ccfg,
	struct mml_task *task, struct mml_pq_dma_buffer **adl_buf,
	u8 *curve, u32 size, u8 client)
{
	struct mml_comp_adl *adl = comp_to_adl(comp);
	struct adl_frame_data *adl_frm = adl_frm_data(ccfg);
	struct mml_task_reuse *reuse = &task->reuse[ccfg->pipe];
	struct device *dev = smmu_v3_enabled()?
		adl->mmu_dev : task->config->path[ccfg->pipe]->clt->chan->mbox->dev;
	dma_addr_t buf_iova;

	mml_pq_trace_begin("%s buf_create", __func__);
	mml_mmp(adl_buf_create, MMPROFILE_FLAG_START, task->job.jobid, size);
	mml_pq_get_dma_buffer(task, ccfg->pipe, dev, adl_buf, size);
	mml_mmp(adl_buf_create, MMPROFILE_FLAG_END, task->job.jobid, client);
	mml_pq_trace_end();
	if (unlikely(!(*adl_buf)) || unlikely(!(*adl_buf)->va) || unlikely(!(*adl_buf)->pa)) {
		mml_err("%s job_id[%d] dma buf is null size[%d]",
			__func__, task->job.jobid, size);
		return false;
	}
	mml_pq_trace_begin("%s memcpy", __func__);
	mml_mmp(adl_memcpy, MMPROFILE_FLAG_START, task->job.jobid, size);
	memcpy((*adl_buf)->va, curve, size);
	mml_mmp(adl_memcpy, MMPROFILE_FLAG_END, task->job.jobid, client);
	mml_pq_trace_end();
	mml_pq_trace_begin("%s dma_sync", __func__);
	mml_mmp(adl_sync, MMPROFILE_FLAG_START, task->job.jobid, size);
	dma_sync_single_range_for_device(dev, (*adl_buf)->pa, 0, size, DMA_TO_DEVICE);
	mml_mmp(adl_sync, MMPROFILE_FLAG_END, task->job.jobid, client);
	mml_pq_trace_end();

	/* each base addr. corresponds to a data unit of 32 bytes */
	buf_iova = (*adl_buf)->pa >> 5;
	mml_update(comp->id, reuse, adl_frm->labels[adl_buf_addr_label[client]],
		buf_iova & 0xFFFF);
	mml_update(comp->id, reuse, adl_frm->labels[adl_buf_addr_msb_label[client]],
		DO_SHIFT_RIGHT(buf_iova, 16));

	mml_pq_msg("%s job_id[%d] client[%d] iova[%pad] adl_buf[0x%llX] adb_buf_msb[0x%llX]",
		__func__, task->job.jobid, client, &(*adl_buf)->pa,
		buf_iova & 0xFFFF, DO_SHIFT_RIGHT(buf_iova, 16));

	return true;
}

static bool set_adl_buffer_prefilled(struct mml_comp *comp, struct mml_comp_config *ccfg,
	struct mml_task *task, struct mml_pq_dma_buffer *adl_buf,
	u32 size, u8 client)
{
	struct cmdq_pkt *pkt = task->pkts[ccfg->pipe];
	const phys_addr_t base_pa = comp->base_pa;
	struct mml_comp_adl *adl = comp_to_adl(comp);
	struct adl_frame_data *adl_frm = adl_frm_data(ccfg);
	struct mml_task_reuse *reuse = &task->reuse[ccfg->pipe];
	struct mml_pipe_cache *cache = &task->config->cache[ccfg->pipe];
	dma_addr_t buf_iova;

	mml_pq_msg("%s engine_id[%d] size[%d] client[%d]",
		__func__, comp->id, size, client);

	if (unlikely(!adl_buf) || unlikely(!adl_buf->va) || unlikely(!adl_buf->pa)) {
		mml_err("%s job_id[%d] dma buf is null size[%d]",
			__func__, task->job.jobid, size);
		return false;
	}

	/* each base addr. corresponds to a data unit of 32 bytes */
	buf_iova = adl_buf->pa >> 5;
	mml_write(comp->id, pkt, base_pa + adl->data->reg_table[adl_buf_addr[client]],
		buf_iova & 0xFFFF,
		U32_MAX, reuse, cache, &adl_frm->labels[adl_buf_addr_label[client]]);
	mml_write(comp->id, pkt, base_pa + adl->data->reg_table[adl_buf_addr_msb[client]],
		DO_SHIFT_RIGHT(buf_iova, 16),
		U32_MAX, reuse, cache, &adl_frm->labels[adl_buf_addr_msb_label[client]]);

	cmdq_pkt_write(pkt, NULL, base_pa + adl->data->reg_table[adl_buf_depth[client]],
		size >> 4, U32_MAX);
	cmdq_pkt_write(pkt, NULL, base_pa + adl->data->reg_table[adl_client_enable[client]],
		0x1, U32_MAX);

	mml_pq_msg("%s job_id[%d] client[%d] iova[%pad] adl_buf[0x%llX] adb_buf_msb[0x%llX]",
		__func__, task->job.jobid, client, &adl_buf->pa,
		buf_iova & 0xFFFF, DO_SHIFT_RIGHT(buf_iova, 16));

	return true;
}

static bool set_adl_buffer_prefilled_reuse(struct mml_comp *comp, struct mml_comp_config *ccfg,
	struct mml_task *task, struct mml_pq_dma_buffer *adl_buf, u8 client)
{
	struct adl_frame_data *adl_frm = adl_frm_data(ccfg);
	struct mml_task_reuse *reuse = &task->reuse[ccfg->pipe];
	dma_addr_t buf_iova;

	if (unlikely(!adl_buf) || unlikely(!adl_buf->va) || unlikely(!adl_buf->pa)) {
		mml_err("%s job_id[%d] dma buf is null",
			__func__, task->job.jobid);
		return false;
	}

	/* each base addr. corresponds to a data unit of 32 bytes */
	buf_iova = adl_buf->pa >> 5;
	mml_update(comp->id, reuse, adl_frm->labels[adl_buf_addr_label[client]],
		buf_iova & 0xFFFF);
	mml_update(comp->id, reuse, adl_frm->labels[adl_buf_addr_msb_label[client]],
		DO_SHIFT_RIGHT(buf_iova, 16));

	mml_pq_msg("%s job_id[%d] client[%d] iova[%pad] adl_buf[0x%llX] adb_buf_msb[0x%llX]",
		__func__, task->job.jobid, client, &adl_buf->pa,
		buf_iova & 0xFFFF, DO_SHIFT_RIGHT(buf_iova, 16));

	return true;
}

static void adl_config_threshold(struct mml_comp_adl *adl,
	struct cmdq_pkt *pkt, const phys_addr_t base_pa)
{
	/* enable qos (preultra/ultra/preurgent/urrgent) */
	cmdq_pkt_write(pkt, NULL, base_pa +
		adl->data->reg_table[ADL_01D4_NR_ADL_BLDMA_CRC_BKA54A], 0xF, U32_MAX);

	/* preultra threshold high */
	cmdq_pkt_write(pkt, NULL, base_pa +
		adl->data->reg_table[ADL_00C8_NR_ADL_BLDMA_CRC_BKA54A],
		DISP_CLK_FREQ * PREULTRA_WORK_TIME, U32_MAX);
	/* ultra threshold high */
	cmdq_pkt_write(pkt, NULL, base_pa +
		adl->data->reg_table[ADL_00CC_NR_ADL_BLDMA_CRC_BKA54A],
		DISP_CLK_FREQ * ULTRA_WORK_TIME, U32_MAX);
	/* preurgent threshold high */
	cmdq_pkt_write(pkt, NULL, base_pa +
		adl->data->reg_table[ADL_00D0_NR_ADL_BLDMA_CRC_BKA54A],
		DISP_CLK_FREQ * PREURGENT_WORK_TIME, U32_MAX);
	/* urgent threshold high */
	cmdq_pkt_write(pkt, NULL, base_pa +
		adl->data->reg_table[ADL_01DC_NR_ADL_BLDMA_CRC_BKA54A],
		DISP_CLK_FREQ * URGENT_WORK_TIME, U32_MAX);
	/* mute urgent threshold high */
	cmdq_pkt_write(pkt, NULL, base_pa +
		adl->data->reg_table[ADL_00D4_NR_ADL_BLDMA_CRC_BKA54A],
		DISP_CLK_FREQ * MUTE_URGENT_WORK_TIME, U32_MAX);
	/* mute urgent safe threshold high */
	cmdq_pkt_write(pkt, NULL, base_pa +
		adl->data->reg_table[ADL_00D8_NR_ADL_BLDMA_CRC_BKA54A],
		DISP_CLK_FREQ * MUTE_SAFE_WORK_TIME, U32_MAX);

	/* setting prefill */
	cmdq_pkt_write(pkt, NULL, base_pa +
		adl->data->reg_table[ADL_00DC_NR_ADL_BLDMA_CRC_BKA54A],
		0x3, U32_MAX);
}

static void adl_config_stash(struct mml_comp_adl *adl,
	struct cmdq_pkt *pkt, const phys_addr_t base_pa)
{
	u32 adl_stash_size = 8; /* TODO: get from hw config */
	// u32 adl_peak_bw = 4; /* TODO: get from hw config */
	u32 stash_lead_cnt = 6;

	cmdq_pkt_write(pkt, NULL, base_pa +
		adl->data->reg_table[ADL_UDMA_R_CTRL30],
		0x1 << 8 | adl_stash_size << 12, U32_MAX);
	cmdq_pkt_write(pkt, NULL, base_pa +
		adl->data->reg_table[ADL_UDMA_R_CTRL36], stash_lead_cnt, U32_MAX);
}

static s32 adl_config_frame(struct mml_comp *comp, struct mml_task *task,
			     struct mml_comp_config *ccfg)
{
	struct mml_comp_adl *adl = comp_to_adl(comp);
	struct mml_frame_config *cfg = task->config;
	struct adl_frame_data *adl_frm = adl_frm_data(ccfg);
	struct cmdq_pkt *pkt = task->pkts[ccfg->pipe];

	const phys_addr_t base_pa = comp->base_pa;
	const struct mml_frame_dest *dest = &cfg->info.dest[ccfg->node->out_idx];
	struct mml_pq_comp_config_result *result = NULL;
	u8 *c3d_lut = NULL, *hdr_curve = NULL, *aal_curve = NULL;
	u32 c3d_buf_size, hdr_buf_size, aal_buf_size;
	s32 ret = 0;
	bool adl_fg_en = dest->pq_config.en_fg & dest->pq_config.en_adl_fg;
	bool adl_c3d_en = dest->pq_config.en_c3d & dest->pq_config.en_adl_c3d;
	bool adl_hdr_en = dest->pq_config.en_hdr & dest->pq_config.en_adl_hdr;
	bool c3d_linear = adl_c3d_en && dest->pq_config.en_c3d_linear_lut;
	bool need_comp_config = (adl_c3d_en && !c3d_linear) || adl_hdr_en;
	/* TODO: bool adl_aal_en = dest->pq_config.en_adl_aal; */

	mml_pq_trace_ex_begin("%s %d", __func__, cfg->info.mode);
	mml_pq_msg("%s engine_id[%d] adl_fg[%d] adl_c3d[%d] adl_hdr[%d] adl_dre[%d] c3d_linear[%d]",
		__func__, comp->id, adl_fg_en, dest->pq_config.en_adl_c3d,
		dest->pq_config.en_adl_hdr, dest->pq_config.en_adl_aal, c3d_linear);

	/* TODO: add adl support for aal (&& !dest->pq_config.en_dre) */
	if (!adl_fg_en && !adl_c3d_en && !adl_hdr_en)
		goto exit;

	/* clear event */
	cmdq_pkt_clear_event(pkt, adl->event_merge_done);

	if (need_comp_config) {
		do {
			if ((mml_pq_debug_mode & MML_PQ_FORCE_TIMEOUT_DBG) ||
				mml_pq_get_comp_config_result(task, ADL_WAIT_TIMEOUT_MS)) {
				mml_pq_comp_config_clear(task);
				adl_relay(comp, pkt, base_pa, 0x1);
				ret = -ETIMEDOUT;
				mml_pq_err("%s: %s adl param timeout: %d in %dms", __func__,
					(mml_pq_debug_mode & MML_PQ_FORCE_TIMEOUT_DBG) ?
					"simulate" : "get",
					ret, ADL_WAIT_TIMEOUT_MS);
				break;
			}

			result = get_adl_comp_config_result(task);
			if (!result) {
				mml_pq_err("%s: not get result from user lib", __func__);
				ret = -EBUSY;
				adl_relay(comp, pkt, base_pa, 0x1);
				break;
			}
		} while ((mml_pq_debug_mode & MML_PQ_SET_TEST) && result->is_set_test);

		if (result) {
			c3d_lut = result->c3d_lut_adl;
			hdr_curve = result->hdr_curve_adl;
			aal_curve = result->aal_curve_adl;
			c3d_buf_size = result->c3d_adl_buf_size;
			hdr_buf_size = result->hdr_adl_buf_size;
			aal_buf_size = result->aal_adl_buf_size;
		} else {
			c3d_lut = c3d_handle_timeout_curve(&c3d_buf_size);
			hdr_curve = hdr_handle_timeout_curve(&hdr_buf_size);
		}
	}

	/* free run clk enable, hw gating clk enable */
	cmdq_pkt_write(pkt, NULL, base_pa + adl->data->reg_table[ADL_01FC_NR_ADL_BLDMA_BKA549],
		0x0000B800 | (task->config->shadow ? 0 : 1) << 14, U32_MAX);

	/* set bit0 = 1 to clear merged done status */
	cmdq_pkt_write(pkt, NULL,
		base_pa + adl->data->reg_table[ADL_0070_NR_ADL_BLDMA_CRC_BKA54A],
		0x1, U32_MAX);

	/* unmask(enable) client */
	cmdq_pkt_write(pkt, NULL,
		base_pa + adl->data->reg_table[ADL_0068_NR_ADL_BLDMA_CRC_BKA54A],
		0x0, 0x1);

	adl_frm->datasize = 0;
	adl_frm->buf_success = true;

	if (adl_fg_en) {
		if (!set_adl_buffer_prefilled(comp, ccfg, task, task->pq_task->fg_adl_buf,
			FG_ADL_BUF_SIZE, ADL_CLIENT_FG))
			adl_frm->buf_success = false;
		adl_frm->datasize += FG_ADL_BUF_SIZE;
	}

	if (c3d_linear) {
		struct device *linear_dev = smmu_v3_enabled() ?
			adl->mmu_dev :
			cfg->path[ccfg->pipe]->clt->chan->mbox->dev;
		bool is_new = false;

		mml_pq_get_c3d_linear_dma_buffer(task, ccfg->pipe,
			linear_dev, &task->pq_task->c3d_adl_buf, &is_new);
		if (is_new && task->pq_task->c3d_adl_buf &&
			task->pq_task->c3d_adl_buf->va) {
			u32 linear_size;
			u8 *curve = c3d_handle_timeout_curve(&linear_size);

			memcpy(task->pq_task->c3d_adl_buf->va, curve,
				linear_size);
			dma_sync_single_range_for_device(linear_dev,
				task->pq_task->c3d_adl_buf->pa, 0,
				linear_size, DMA_TO_DEVICE);
		}
		if (!set_adl_buffer_prefilled(comp, ccfg, task,
			task->pq_task->c3d_adl_buf,
			C3D_ADL_BUF_SIZE, ADL_CLIENT_C3D))
			adl_frm->buf_success = false;
		adl_frm->datasize += C3D_ADL_BUF_SIZE;
	} else if (adl_c3d_en) {
		if (!set_adl_buffer(comp, ccfg, task, &task->pq_task->c3d_adl_buf, c3d_lut,
			c3d_buf_size, ADL_CLIENT_C3D))
			adl_frm->buf_success = false;
		adl_frm->datasize += c3d_buf_size;
	}

	if (adl_hdr_en) {
		if (!set_adl_buffer(comp, ccfg, task, &task->pq_task->hdr_adl_buf, hdr_curve,
			hdr_buf_size, ADL_CLIENT_HDR))
			adl_frm->buf_success = false;
		adl_frm->datasize += hdr_buf_size;
	}

	/* TODO: add adl support for aal */
	/* if (adl_aal_en) {
	 *	set_adl_buffer(comp, ccfg, task, &task->pq_task->aal_adl_buf, aal_curve,
	 *		aal_buf_size, ADL_CLIENT_AAL);
	 *	adl_frm->datasize += aal_buf_size;
	 * }
	 */

	if (!adl_frm->buf_success) {
		mml_pq_err("%s job_id[%d] buf alloc fail, skip trigger and wfe",
			__func__, task->job.jobid);
		adl_frm->config_success = false;
		goto exit;
	}

	/* DMA setting */
	adl_config_threshold(adl, pkt, base_pa);
	adl_config_stash(adl, pkt, base_pa);

	/* enable sw trigger for client 1 ~ 4 */
	/* TODO: add adl_aal_en << 1 */
	cmdq_pkt_write(pkt, NULL, base_pa + adl->data->reg_table[ADL_00E0_NR_ADL_BLDMA_BKA549],
		adl_fg_en << 0 |
		adl_hdr_en << 2 |
		adl_c3d_en << 3, U32_MAX);
	cmdq_pkt_write(pkt, NULL, base_pa + adl->data->reg_table[ADL_00E4_NR_ADL_BLDMA_BKA549],
		adl_fg_en << 0 |
		adl_hdr_en << 2 |
		adl_c3d_en << 3, U32_MAX);

	cmdq_pkt_wfe(task->pkts[ccfg->pipe], comp_to_adl(comp)->event_merge_done);

	/* set bit0 = 1 to clear merged done status */
	cmdq_pkt_write(pkt, NULL,
		base_pa + adl->data->reg_table[ADL_0070_NR_ADL_BLDMA_CRC_BKA54A],
		0x1, U32_MAX);

	adl_frm->config_success = true;

exit:
	mml_pq_trace_ex_end();
	return ret;
}

static s32 adl_reconfig_frame(struct mml_comp *comp, struct mml_task *task,
			       struct mml_comp_config *ccfg)
{
	struct mml_frame_config *cfg = task->config;
	struct adl_frame_data *adl_frm = adl_frm_data(ccfg);
	const struct mml_frame_dest *dest = &cfg->info.dest[ccfg->node->out_idx];
	struct mml_pq_comp_config_result *result = NULL;
	u8 *c3d_lut = NULL, *hdr_curve = NULL, *aal_curve = NULL;
	u32 c3d_buf_size, hdr_buf_size, aal_buf_size;
	s32 ret = 0;
	bool adl_fg_en = dest->pq_config.en_fg & dest->pq_config.en_adl_fg;
	bool adl_c3d_en = dest->pq_config.en_c3d & dest->pq_config.en_adl_c3d;
	bool adl_hdr_en = dest->pq_config.en_hdr & dest->pq_config.en_adl_hdr;
	bool c3d_linear = adl_c3d_en && dest->pq_config.en_c3d_linear_lut;
	bool need_comp_config = (adl_c3d_en && !c3d_linear) || adl_hdr_en;
	/* TODO: bool adl_aal_en = dest->pq_config.en_adl_aal; */

	mml_pq_msg("%s engine_id[%d] adl_fg[%d] adl_c3d[%d] adl_hdr[%d]",
		__func__, comp->id, adl_fg_en, dest->pq_config.en_adl_c3d,
		dest->pq_config.en_adl_hdr);
	mml_pq_msg("%s config_sta[%d] c3d_linear[%d]",
		__func__, adl_frm->config_success, c3d_linear);

	/* TODO: add && !dest->pq_config.en_dre*/
	if (!adl_frm->config_success ||
		(!adl_fg_en && !adl_c3d_en && !adl_hdr_en))
		goto exit;

	if (need_comp_config) {
		do {
			if ((mml_pq_debug_mode & MML_PQ_FORCE_TIMEOUT_DBG) ||
				mml_pq_get_comp_config_result(task, ADL_WAIT_TIMEOUT_MS)) {
				mml_pq_comp_config_clear(task);
				ret = -ETIMEDOUT;
				mml_pq_err("%s: %s adl param timeout: %d in %dms", __func__,
					(mml_pq_debug_mode & MML_PQ_FORCE_TIMEOUT_DBG) ?
					"simulate" : "get",
					ret, ADL_WAIT_TIMEOUT_MS);
				break;
			}

			result = get_adl_comp_config_result(task);
			if (!result) {
				mml_pq_err("%s: not get result from user lib", __func__);
				ret = -EBUSY;
				break;
			}
		} while ((mml_pq_debug_mode & MML_PQ_SET_TEST) && result->is_set_test);

		if (result) {
			c3d_lut = result->c3d_lut_adl;
			hdr_curve = result->hdr_curve_adl;
			aal_curve = result->aal_curve_adl;
			c3d_buf_size = result->c3d_adl_buf_size;
			hdr_buf_size = result->hdr_adl_buf_size;
			aal_buf_size = result->aal_adl_buf_size;
		} else {
			c3d_lut = c3d_handle_timeout_curve(&c3d_buf_size);
			hdr_curve = hdr_handle_timeout_curve(&hdr_buf_size);
		}
	}

	adl_frm->buf_success = true;

	if (adl_fg_en) {
		if (!set_adl_buffer_prefilled_reuse(comp, ccfg, task,
			task->pq_task->fg_adl_buf, ADL_CLIENT_FG))
			adl_frm->buf_success = false;
	}

	if (c3d_linear) {
		struct mml_comp_adl *adl = comp_to_adl(comp);
		struct device *linear_dev = smmu_v3_enabled() ?
			adl->mmu_dev :
			cfg->path[ccfg->pipe]->clt->chan->mbox->dev;
		bool is_new = false;

		mml_pq_get_c3d_linear_dma_buffer(task, ccfg->pipe,
			linear_dev, &task->pq_task->c3d_adl_buf, &is_new);
		if (is_new && task->pq_task->c3d_adl_buf &&
			task->pq_task->c3d_adl_buf->va) {
			u32 linear_size;
			u8 *curve = c3d_handle_timeout_curve(&linear_size);

			memcpy(task->pq_task->c3d_adl_buf->va, curve,
				linear_size);
			dma_sync_single_range_for_device(linear_dev,
				task->pq_task->c3d_adl_buf->pa, 0,
				linear_size, DMA_TO_DEVICE);
		}
		if (!set_adl_buffer_prefilled_reuse(comp, ccfg, task,
			task->pq_task->c3d_adl_buf, ADL_CLIENT_C3D))
			adl_frm->buf_success = false;
	} else if (adl_c3d_en) {
		if (!set_adl_buffer_reuse(comp, ccfg, task, &task->pq_task->c3d_adl_buf, c3d_lut,
			c3d_buf_size, ADL_CLIENT_C3D))
			adl_frm->buf_success = false;
	}

	if (adl_hdr_en) {
		if (!set_adl_buffer_reuse(comp, ccfg, task, &task->pq_task->hdr_adl_buf, hdr_curve,
			hdr_buf_size, ADL_CLIENT_HDR))
			adl_frm->buf_success = false;
	}

	if (!adl_frm->buf_success) {
		mml_pq_err("%s job_id[%d] buf alloc fail in reconfig",
			__func__, task->job.jobid);
		adl_frm->config_success = false;
	}

	/* TODO: add support for aal */
	/* if (adl_aal_en)
	 *	set_adl_buffer_reuse(comp, ccfg, task, &task->pq_task->aal_adl_buf, aal_curve,
	 *		aal_buf_size, ADL_CLIENT_AAL);
	 */
exit:
	return ret;
}

static s32 adl_config_post(struct mml_comp *comp, struct mml_task *task,
	struct mml_comp_config *ccfg)
{
	struct mml_frame_dest *dest = &task->config->info.dest[ccfg->node->out_idx];
	bool adl_c3d_en = dest->pq_config.en_c3d & dest->pq_config.en_adl_c3d;
	bool adl_hdr_en = dest->pq_config.en_hdr & dest->pq_config.en_adl_hdr;
	bool c3d_linear = adl_c3d_en && dest->pq_config.en_c3d_linear_lut;
	bool need_comp_config = (adl_c3d_en && !c3d_linear) || adl_hdr_en;
	/* TODO: bool adl_aal_en = dest->pq_config.en_adl_aal; */

	/* TODO: add || adl_aal_en */
	if (need_comp_config)
		mml_pq_put_comp_config_result(task);
	return 0;
}

static const struct mml_comp_config_ops adl_cfg_ops = {
	.prepare = adl_prepare,
	.get_label_count = adl_get_label_count,
	.init = adl_config_init,
	.frame = adl_config_frame,
	.reframe = adl_reconfig_frame,
	.post = adl_config_post,
	.repost = adl_config_post,
};

static u32 adl_datasize_get(struct mml_task *task, struct mml_comp_config *ccfg)
{
	struct adl_frame_data *adl_frm = adl_frm_data(ccfg);

	return adl_frm->datasize;
}

static u32 adl_qos_stash_bw_get(struct mml_comp *comp, struct mml_task *task,
	struct mml_comp_config *ccfg, u32 *srt_bw_out, u32 *hrt_bw_out)
{
	struct mml_comp_adl *adl = comp_to_adl(comp);
	u32 qos_min_stash_bw = MML_QOS_MIN_STASH_BW;

	/* stash command for every 4KB size, 4K to 1 stash (1 burst), 1 burst = 16bytes, thus
	 * stash_bw = normal_bw / 4K * 16
	 *	    = normal_bw / 256
	 */
	*srt_bw_out = *srt_bw_out / 256;
	*hrt_bw_out = *hrt_bw_out / 256;

	if (adl->data->ostdl_afbc_stash_min &&
		MML_FMT_AFBC(task->config->info.src.format))
		qos_min_stash_bw = adl->data->ostdl_afbc_stash_min;
	else if (adl->data->ostdl_stash_min)
		qos_min_stash_bw = adl->data->ostdl_stash_min;

	*srt_bw_out = max_t(u32, qos_min_stash_bw, *srt_bw_out);
	if (*hrt_bw_out)
		*hrt_bw_out= max_t(u32, qos_min_stash_bw, *hrt_bw_out);

	return 0;
}

static u32 adl_format_get(struct mml_task *task, struct mml_comp_config *ccfg)
{
	return MML_FMT_UNKNOWN; /* Just data array */
}

static void adl_task_done(struct mml_comp *comp, struct mml_task *task,
			   struct mml_comp_config *ccfg)
{
	struct mml_frame_config *cfg = task->config;
	const struct mml_frame_dest *dest = &cfg->info.dest[ccfg->node->out_idx];
	struct mml_comp_adl *adl = comp_to_adl(comp);
	struct device *dev = smmu_v3_enabled()?
		adl->mmu_dev : task->config->path[ccfg->pipe]->clt->chan->mbox->dev;
	bool adl_fg_en = dest->pq_config.en_fg & dest->pq_config.en_adl_fg;
	bool adl_c3d_en = dest->pq_config.en_c3d & dest->pq_config.en_adl_c3d;
	bool adl_hdr_en = dest->pq_config.en_hdr & dest->pq_config.en_adl_hdr;
	bool adl_aal_en = dest->pq_config.en_adl_aal;

	mml_pq_trace_ex_begin("%s %d", __func__, cfg->info.mode);
	mml_pq_msg("%s engine_id[%d] adl_fg_en[%d] adl_c3d_en[%d] adl_hdr_en[%d] adl_aal_en[%d]",
		__func__, comp->id, adl_fg_en, adl_c3d_en, adl_hdr_en, adl_aal_en);

	if (adl_fg_en)
		mml_pq_put_dma_buffer(task, ccfg->pipe, dev,
			&task->pq_task->fg_adl_buf, FG_ADL_BUF_SIZE);

	if (adl_c3d_en) {
		if (dest->pq_config.en_c3d_linear_lut)
			mml_pq_put_c3d_linear_dma_buffer(task, ccfg->pipe,
				dev, &task->pq_task->c3d_adl_buf);
		else
			mml_pq_put_dma_buffer(task, ccfg->pipe, dev,
				&task->pq_task->c3d_adl_buf,
				C3D_ADL_BUF_SIZE);
	}
	if (adl_hdr_en) {
		mml_pq_put_dma_buffer(task, ccfg->pipe, dev, &task->pq_task->hdr_adl_buf,
			HDR_ADL_BUF_SIZE);
	}
	/* TODO: support aal */
	/* if (adl_aal_en) {
	 *	mml_pq_put_dma_buffer(task, ccfg->pipe, dev, &task->pq_task->aal_adl_buf,
	 *		AAL_ADL_BUF_SIZE);
	 * }
	 */

	mml_pq_trace_ex_end();
}

static const struct mml_comp_hw_ops adl_hw_ops = {
	.clk_enable = &mml_comp_clk_enable,
	.clk_disable = &mml_comp_clk_disable,
	.qos_datasize_get = &adl_datasize_get,
	.qos_stash_bw_get = &adl_qos_stash_bw_get,
	.qos_format_get = &adl_format_get,
	.qos_set = &mml_comp_qos_set,
	.qos_clear = &mml_comp_qos_clear,
	.task_done = adl_task_done,
};

static void adl_debug_dump(struct mml_comp *comp)
{
	struct mml_comp_adl *adl = comp_to_adl(comp);
	void __iomem *base = comp->base;
	u32 value[10];

	mml_err("adl component %u dump:", comp->id);

	value[0] = readl(base + adl->data->reg_table[ADL_0054_NR_ADL_BLDMA_CRC_BKA54A]);
	value[1] = readl(base + adl->data->reg_table[ADL_0058_NR_ADL_BLDMA_CRC_BKA54A]);
	value[2] = readl(base + adl->data->reg_table[ADL_005C_NR_ADL_BLDMA_CRC_BKA54A]);
	value[3] = readl(base + adl->data->reg_table[ADL_0060_NR_ADL_BLDMA_CRC_BKA54A]);
	value[4] = readl(base + adl->data->reg_table[ADL_0064_NR_ADL_BLDMA_CRC_BKA54A]);
	value[5] = readl(base + adl->data->reg_table[ADL_0068_NR_ADL_BLDMA_CRC_BKA54A]);
	value[6] = readl(base + adl->data->reg_table[ADL_006C_NR_ADL_BLDMA_CRC_BKA54A]);

	mml_err("ADL_0054_NR_ADL_BLDMA_CRC_BKA54A %#010x", value[0]);
	mml_err("ADL_0058_NR_ADL_BLDMA_CRC_BKA54A %#010x", value[1]);
	mml_err("ADL_005C_NR_ADL_BLDMA_CRC_BKA54A %#010x", value[2]);
	mml_err("ADL_0060_NR_ADL_BLDMA_CRC_BKA54A %#010x", value[3]);
	mml_err("ADL_0064_NR_ADL_BLDMA_CRC_BKA54A %#010x", value[4]);
	mml_err("ADL_0068_NR_ADL_BLDMA_CRC_BKA54A %#010x", value[5]);
	mml_err("ADL_006C_NR_ADL_BLDMA_CRC_BKA54A %#010x", value[6]);
}

static const struct mml_comp_debug_ops adl_debug_ops = {
	.dump = &adl_debug_dump,
};

static int mml_bind(struct device *dev, struct device *master, void *data)
{
	struct mml_comp_adl *adl = dev_get_drvdata(dev);
	s32 ret;

	ret = mml_register_comp(master, &adl->comp);
	if (ret)
		dev_err(dev, "Failed to register mml component %s: %d\n",
			dev->of_node->full_name, ret);
	return ret;
}

static void mml_unbind(struct device *dev, struct device *master, void *data)
{
	struct mml_comp_adl *adl = dev_get_drvdata(dev);

	mml_unregister_comp(master, &adl->comp);
}

static const struct component_ops mml_comp_ops = {
	.bind	= mml_bind,
	.unbind = mml_unbind,
};

static struct mml_comp_adl *dbg_probed_components[4];
static int dbg_probed_count;

static int probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mml_comp_adl *priv;
	s32 ret;

	priv = devm_kzalloc(dev, sizeof(*priv), GFP_KERNEL);
	if (!priv)
		return -ENOMEM;

	platform_set_drvdata(pdev, priv);
	priv->data = of_device_get_match_data(dev);

	if (smmu_v3_enabled()) {
		/* shared smmu device, setup 34bit in dts */
		priv->mmu_dev = mml_smmu_get_shared_device(dev, "mtk,smmu-shared");
		priv->mmu_dev_sec = mml_smmu_get_shared_device(dev, "mtk,smmu-shared-sec");
	} else {
		priv->mmu_dev = dev;
		priv->mmu_dev_sec = dev;
		ret = dma_set_mask_and_coherent(dev, DMA_BIT_MASK(34));
		if (ret)
			mml_err("fail to config adl dma mask %d", ret);
	}

	ret = mml_comp_init(pdev, &priv->comp);
	if (ret) {
		dev_err(dev, "Failed to init mml component: %d\n", ret);
		return ret;
	}

	/* init larb for smi and mtcmos */
	ret = mml_comp_init_larb(&priv->comp, dev);
	if (ret) {
		if (ret == -EPROBE_DEFER)
			return ret;
		dev_err(dev, "fail to init component %u larb ret %d",
			priv->comp.id, ret);
	}

	/* store smi larb con register for later use */
	priv->smi_larb_con = priv->comp.larb_base +
		SMI_LARB_NON_SEC_CON + priv->comp.larb_port * 4;
	mutex_init(&priv->sram_mutex);
	mml_log("comp(adl) %u smi larb con %pa", priv->comp.id, &priv->smi_larb_con);

	if (of_property_read_u16(dev->of_node, "event-merge-done",
				 &priv->event_merge_done))
		dev_err(dev, "read event merge_done fail\n");

	/* assign ops */
	// priv->comp.tile_ops = &adl_tile_ops;
	priv->comp.config_ops = &adl_cfg_ops;
	priv->comp.hw_ops = &adl_hw_ops;
	priv->comp.debug_ops = &adl_debug_ops;

	dbg_probed_components[dbg_probed_count++] = priv;

	ret = mml_comp_add(priv->comp.id, dev, &mml_comp_ops);
	mml_log("%s end ret %d", __func__, ret);

	return ret;
}

static void remove(struct platform_device *pdev)
{
	component_del(&pdev->dev, &mml_comp_ops);
}

const struct of_device_id mml_adl_driver_dt_match[] = {
	{
		.compatible = "mediatek,mt6995-mml2_adl0",
		.data = &mt6995_mml_adl_data,
	},
	{
		.compatible = "mediatek,mt6995-mml1_adl0",
		.data = &mt6995_mml_adl_data,
	},
	{},
};
MODULE_DEVICE_TABLE(of, mml_adl_driver_dt_match);

struct platform_driver mml_adl_driver = {
	.probe = probe,
	.remove = remove,
	.driver = {
		.name = "mediatek-mml-adl",
		.owner = THIS_MODULE,
		.of_match_table = mml_adl_driver_dt_match,
	},
};

//module_platform_driver(mml_adl_driver);

static s32 dbg_case;
static s32 dbg_set(const char *val, const struct kernel_param *kp)
{
	s32 result;

	result = kstrtos32(val, 0, &dbg_case);
	mml_log("%s: debug_case=%d", __func__, dbg_case);

	switch (dbg_case) {
	case 0:
		mml_log("use read to dump component status");
		break;
	default:
		mml_err("invalid debug_case: %d", dbg_case);
		break;
	}
	return result;
}

static s32 dbg_get(char *buf, const struct kernel_param *kp)
{
	s32 length = 0;
	u32 i;

	switch (dbg_case) {
	case 0:
		length += snprintf(buf + length, PAGE_SIZE - length,
			"[%d] probed count: %d\n", dbg_case, dbg_probed_count);
		for (i = 0; i < dbg_probed_count; i++) {
			struct mml_comp *comp = &dbg_probed_components[i]->comp;

			length += snprintf(buf + length, PAGE_SIZE - length,
				"  - [%d] mml comp_id: %d.%d @%pa name: %s bound: %d\n", i,
				comp->id, comp->sub_idx, &comp->base_pa,
				comp->name ? comp->name : "(null)", comp->bound);
			length += snprintf(buf + length, PAGE_SIZE - length,
				"  -         larb_port: %d @%pa pw: %d clk: %d\n",
				comp->larb_port, &comp->larb_base,
				comp->pw_cnt, comp->clk_cnt);
		}
		break;
	default:
		mml_err("not support read for debug_case: %d", dbg_case);
		break;
	}
	buf[length] = '\0';

	return length;
}

static const struct kernel_param_ops dbg_param_ops = {
	.set = dbg_set,
	.get = dbg_get,
};
module_param_cb(adl_debug, &dbg_param_ops, NULL, 0644);
MODULE_PARM_DESC(adl_debug, "mml adl debug case");

MODULE_AUTHOR("Alex Sheng <alex.sheng@mediatek.com>");
MODULE_DESCRIPTION("MediaTek SoC display MML ADL driver");
MODULE_IMPORT_NS("DMA_BUF");
MODULE_LICENSE("GPL");
