// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#include <linux/arm-smccc.h>
#include <linux/clk.h>
#include <linux/io.h>
#include <linux/iopoll.h>
#include <linux/module.h>
#include <linux/of_device.h>
#include <linux/platform_device.h>
#include <linux/regulator/consumer.h>
#include <linux/soc/mediatek/mtk_dvfsrc.h>
#include <linux/soc/mediatek/mtk_sip_svc.h>

#if IS_ENABLED(CONFIG_MTK_DRAMC)
#include <soc/mediatek/dramc.h>
#endif

#include "dvfsrc-helper.h"
#include "dvfsrc-common.h"


#define POLL_TIMEOUT        1500
#define STARTUP_TIME        1

enum dvfsrc_regs {
	DVFSRC_BASIC_CONTROL,
	DVFSRC_SW_REQ1,
	DVFSRC_SW_REQ9,
	DVFSRC_SW_REQ_FORCE,
	DVFSRC_INT,
	DVFSRC_INT_EN,
	DVFSRC_SW_BW_0,
	DVFSRC_SW_BW_0_DDR,
	DVFSRC_HRT_0,
	DVFSRC_DEBUG_STA_0,
	DVFSRC_CURRENT_LEVEL,
	DVFSRC_TARGET_LEVEL,
	DVFSRC_TARGET_REQ,
	DVFSRC_LAST,
	DVFSRC_RECORD_0,
	DVFSRC_RSRV_4,
	DVFSRC_RSRV_5,
	DVFSRC_MD_DDR_FLOOR_REQUEST,
	DVFSRC_LEVEL_LABEL_L,
	DVFSRC_LEVEL_LABEL_H,
	DVFSRC_CEILING,
	DVFSRC_CEILING_SW_REQ,
	DVFSRC_CEILING_LEVEL,
	DVFSRC_FORCE_EN,
	DVFSRC_FORCE_MUX_SEL,
	DVFSRC_DEFAULT_OPP,
};

static const int mt6995_regs[] = {
	[DVFSRC_BASIC_CONTROL] = 0x0,
	[DVFSRC_SW_REQ1] = 0x14,
	[DVFSRC_SW_REQ9] = 0x5F8,
	[DVFSRC_SW_REQ_FORCE] = 0x604,
	[DVFSRC_INT] = 0xC8,
	[DVFSRC_INT_EN] = 0xCC,
	[DVFSRC_SW_BW_0] = 0x1DC,
	[DVFSRC_SW_BW_0_DDR] = 0xB68,
	[DVFSRC_HRT_0] = 0xBF4,
	[DVFSRC_DEBUG_STA_0] = 0x29C,
	[DVFSRC_CURRENT_LEVEL] = 0x5C4,
	[DVFSRC_TARGET_LEVEL] = 0x5CC,
	[DVFSRC_TARGET_REQ] = 0x5EC,
	[DVFSRC_LAST] = 0x3AC,
	[DVFSRC_RECORD_0] = 0x3B8,
	[DVFSRC_RSRV_4] = 0x290,
	[DVFSRC_RSRV_5] = 0x294,
	[DVFSRC_MD_DDR_FLOOR_REQUEST] = 0x5E0,
	[DVFSRC_LEVEL_LABEL_L] = 0xFC,
	[DVFSRC_LEVEL_LABEL_H] = 0x6B0,
	[DVFSRC_CEILING] = 0x6A8,  /* legacy mode*/
	[DVFSRC_CEILING_SW_REQ] = 0x600,
	[DVFSRC_CEILING_LEVEL] = 0xE20, /* chassis mode*/
	[DVFSRC_FORCE_EN] = 0xE28,
	[DVFSRC_FORCE_MUX_SEL] = 0xE2C, /* chassis mode*/
	[DVFSRC_DEFAULT_OPP] = 0x22C,
};

enum dvfsrc_spm_regs {
	POWERON_CONFIG_EN,
	SPM_PC_STA,
	SPM_SW_FLAG,
	SPM_DVFS_LEVEL,
	SPM_DVFS_STA,
	SPM_MD32PCM_SCU_CTRL0,
	SPM_MD32PCM_SCU_CTRL1,
	SPM_PCM_WDT_LATCH_SPARE_6,
	SPM_DVS_DFS_LEVEL,
	SPM_DVFS_HISTORY_STA0,
	SPM_DVFS_HISTORY_STA1,
	SPM_DVFS_CMD0,
	SPM_DVFS_CMD1,
	SPM_DVFS_CMD2,
	SPM_DVFS_CMD3,
	SPM_DVFS_CMD4,
	SPM_TIMER_LATCH,
};

static const int mt6897_spm_regs[] = {
	[POWERON_CONFIG_EN] = 0x0,
	[SPM_PC_STA] = 0x0194,
	[SPM_SW_FLAG] = 0x600,
	[SPM_DVFS_LEVEL] = 0x03A0,
	[SPM_DVFS_STA] = 0x0398,
	[SPM_MD32PCM_SCU_CTRL0] = 0x0100,
	[SPM_MD32PCM_SCU_CTRL1] = 0x0104,
	[SPM_PCM_WDT_LATCH_SPARE_6] = 0x0990,
	[SPM_DVS_DFS_LEVEL] = 0x039C,
	[SPM_DVFS_CMD0] = 0x0310,
	[SPM_DVFS_CMD1] = 0x0314,
	[SPM_DVFS_CMD2] = 0x0318,
	[SPM_DVFS_CMD3] = 0x031C,
	[SPM_DVFS_CMD4] = 0x0320,
	[SPM_TIMER_LATCH] = 0x514,
};

enum dvfsrc_hvs_regs {
	AVS_PHASE1_VMIN_OFFSET_1_universe_Part1,
};

static const int mt6993_hvs_regs[] = {
	[AVS_PHASE1_VMIN_OFFSET_1_universe_Part1] = 0x0,
};

static u32 dvfsrc_read(struct mtk_dvfsrc *dvfs, u32 reg, u32 offset)
{
	return readl(dvfs->regs + dvfs->dvd->config->regs[reg] + offset);
}

static void dvfsrc_write(struct mtk_dvfsrc *dvfs, u32 reg, u32 val)
{
	writel(val, dvfs->regs + dvfs->dvd->config->regs[reg]);
}

static u32 spm_read(struct mtk_dvfsrc *dvfs, u32 reg)
{
	return readl(dvfs->spm_regs + dvfs->dvd->config->spm_regs[reg]);
}

static u32 spm_read_offset(struct mtk_dvfsrc *dvfs, u32 reg, u32 offset)
{
	return readl(dvfs->spm_regs + dvfs->dvd->config->spm_regs[reg] + offset);
}

static u32 hvs_read_offset(struct mtk_dvfsrc *dvfs, u32 reg, u32 offset)
{
	return readl(dvfs->hvs_regs + dvfs->dvd->config->hvs_regs[reg] + offset);
}

static u32 dvfsrc_get_hrt_bw_ddr_gear(struct mtk_dvfsrc *dvfsrc) //OK
{
	u32 val = 0;

	val = dvfsrc_read(dvfsrc, DVFSRC_DEBUG_STA_0, 0x24);
	val = (val >> 24) & 0xF;

	return val;
}

static char *dvfsrc_dump_record(struct mtk_dvfsrc *dvfsrc,
	char *p, u32 size)
{
	int i, rec_offset, offset;
	char *buff_end = p + size;

	p += snprintf(p, buff_end - p, "%-11s: %d\n",
			"DVFSRC_LAST",
			dvfsrc_read(dvfsrc, DVFSRC_LAST, 0));

	rec_offset = 0x20;
	for (i = 0; i < 8; i++) {
		offset = i * rec_offset;
		p += snprintf(p, buff_end - p,
			"[%d]%-4s:%08x,%08x,%08x,%08x\n",
			i,
			"0~3",
			dvfsrc_read(dvfsrc, DVFSRC_RECORD_0, offset + 0x0),
			dvfsrc_read(dvfsrc, DVFSRC_RECORD_0, offset + 0x4),
			dvfsrc_read(dvfsrc, DVFSRC_RECORD_0, offset + 0x8),
			dvfsrc_read(dvfsrc, DVFSRC_RECORD_0, offset + 0xC));
			p += snprintf(p, buff_end - p,
			"[%d]%-4s:%08x,%08x,%08x,%08x\n",
			i,
			"4~7",
			dvfsrc_read(dvfsrc, DVFSRC_RECORD_0, offset + 0x10),
			dvfsrc_read(dvfsrc, DVFSRC_RECORD_0, offset + 0x14),
			dvfsrc_read(dvfsrc, DVFSRC_RECORD_0, offset + 0x18),
			dvfsrc_read(dvfsrc, DVFSRC_RECORD_0, offset + 0x1C));
	}
	p += snprintf(p, buff_end - p, "\n");

	return p;
}

static char *dvfsrc_dump_reg_mt6995(struct mtk_dvfsrc *dvfsrc, char *p, u32 size)
{
	char *buff_end = p + size;

	p += snprintf(p, buff_end - p, "%-12s: %08x\n",
		"CONTROL",
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x0));

	p += snprintf(p, buff_end - p, "%-12s: %08x\n",
		"CURRENT",
		dvfsrc_read(dvfsrc, DVFSRC_CURRENT_LEVEL, 0x0));

	p += snprintf(p, buff_end - p, "%-12s: %08x\n",
		"TARGET",
		dvfsrc_read(dvfsrc, DVFSRC_TARGET_LEVEL, 0x0));

	p += snprintf(p, buff_end - p,
		"%-12s: %08x, %08x, %08x, %08x\n",
		"SW_REQ 1~4",
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ1, 0x0),
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ1, 0x4),
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ1, 0x8),
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ1, 0xC));

	p += snprintf(p, buff_end - p,
		"%-12s: %08x, %08x, %08x, %08x\n",
		"SW_REQ 5~8",
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ1, 0x10),
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ1, 0x14),
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ1, 0x18),
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ1, 0x1C));

	p += snprintf(p, buff_end - p,
		"%-12s: %08x, %08x, %08x, %08x\n",
		"SW_REQ 9~12",
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ9, 0x0),
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ9, 0x4),
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ9, 0x8),
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ9, 0xC));

	p += snprintf(p, buff_end - p,
		"%-12s: %d, %d, %d, %d, %d, %d, %d\n",
		"SW_BW_0~6",
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0_DDR, 0x0),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0_DDR, 0x4),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0_DDR, 0x8),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0_DDR, 0xC),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0_DDR, 0x10),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0_DDR, 0x14),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0_DDR, 0x18));

	p += snprintf(p, buff_end - p,
		"%-12s: %d, %d, %d, %d\n",
		"SW_BW_7~10",
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0_DDR, 0x1C),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0_DDR, 0x20),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0_DDR, 0x24),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x94) & 0xFFFF);

	p += snprintf(p, buff_end - p,
		"%-12s: %d, %d, %d, %d, %d, %d, %d\n",
		"EMI_SW_BW_0~6",
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0, 0x0),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0, 0x4),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0, 0x8),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0, 0xC),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0, 0x10),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0, 0x14),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0, 0x18));

	p += snprintf(p, buff_end - p,
		"%-12s: %d, %d, %d %d\n",
		"EMI_SW_BW_7~10",
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0, 0x1C),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0, 0x20),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0, 0x24),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x90) & 0xFFFF);

	p += snprintf(p, buff_end - p, "%-12s: %x\n",
		"INT",
		dvfsrc_read(dvfsrc, DVFSRC_INT, 0x0));

	p += snprintf(p, buff_end - p, "%-12s: %x\n",
		"INT_EN",
		dvfsrc_read(dvfsrc, DVFSRC_INT_EN, 0x0));

	p += snprintf(p, buff_end - p, "%-12s: %d, %d, %d, %d\n",
		"HRT",
		dvfsrc_read(dvfsrc, DVFSRC_HRT_0, 0x0),
		dvfsrc_read(dvfsrc, DVFSRC_HRT_0, 0x4),
		dvfsrc_read(dvfsrc, DVFSRC_HRT_0, 0x8),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x98) & 0xFFFF);

	p += snprintf(p, buff_end - p,
		"%-12s: %x, %x, %x, %x\n",
		"DEBUG_STA_0",
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x29C),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x2A0),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x2A4),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x2AC));

	p += snprintf(p, buff_end - p,
		"%-12s: %x, %x, %x, %x\n",
		"DEBUG_STA_1",
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x2B0),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x2BC),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x2C0),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x2C4));

	p += snprintf(p, buff_end - p,
		"%-12s: %x, %x, %x, %x\n",
		"DEBUG_STA_2",
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x294),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x304),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x308),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x30C));

	p += snprintf(p, buff_end - p, "%-12s: %d\n",
		"HRT_BW_REQ",
		dvfsrc_get_hrt_bw_ddr_gear(dvfsrc));

	p += snprintf(p, buff_end - p, "\n");

	return p;
}

static char *dvfsrc_dump_mt6873_spm_info(struct mtk_dvfsrc *dvfsrc,
	char *p, u32 size)
{
	char *buff_end = p + size;

	if (!dvfsrc->spm_regs)
		return p;

	p += snprintf(p, buff_end - p, "%-24s: 0x%08x\n",
			"SPM_SW_FLAG_0",
			spm_read(dvfsrc, SPM_SW_FLAG));
	p += snprintf(p, buff_end - p, "%-24s: 0x%08x\n",
			"SPM_PC_STA",
			spm_read(dvfsrc, SPM_PC_STA));
	p += snprintf(p, buff_end - p, "%-24s: 0x%08x\n",
			"SPM_DVFS_LEVEL",
			spm_read(dvfsrc, SPM_DVFS_LEVEL));
	p += snprintf(p, buff_end - p, "%-24s: 0x%08x\n",
			"SPM_DVS_DFS_LEVEL",
			spm_read(dvfsrc, SPM_DVS_DFS_LEVEL));
	return p;
}

static char *dvfsrc_dump_mt6993_hvs_info(struct mtk_dvfsrc *dvfsrc,
	char *p, u32 size)
{
	char *buff_end = p + size;

	if (!dvfsrc->hvs_regs)
		return p;

	p += snprintf(p, buff_end - p,
			"%-24s: 0x%08x, 0x%08x, 0x%08x, 0x%08x\n",
			"HVS_INFO0~3",
			hvs_read_offset(dvfsrc, AVS_PHASE1_VMIN_OFFSET_1_universe_Part1, 0),
			hvs_read_offset(dvfsrc, AVS_PHASE1_VMIN_OFFSET_1_universe_Part1, 4),
			hvs_read_offset(dvfsrc, AVS_PHASE1_VMIN_OFFSET_1_universe_Part1, 8),
			hvs_read_offset(dvfsrc, AVS_PHASE1_VMIN_OFFSET_1_universe_Part1, 12));

	return p;
}

static char *dvfsrc_dump_vcore_avs_zone(struct mtk_dvfsrc *dvfsrc,
	char *p, u32 size)
{
	char *buff_end = p + size;

	if (!dvfsrc->regs)
		return p;

	p += snprintf(p, buff_end - p, "vcore avs temp zone: %x\n",
			dvfsrc_read(dvfsrc, DVFSRC_RSRV_5, 0));

	return p;
}

#define MTK_SIP_VCOREFS_GET_VCORE_INFO 18
static int dvfsrc_dvfs_get_vcore_info_data(u32 idx)
{
	struct arm_smccc_res ares;

	arm_smccc_smc(MTK_SIP_VCOREFS_CONTROL, MTK_SIP_VCOREFS_GET_VCORE_INFO,
		idx, 0, 0, 0, 0, 0,
		&ares);

	if (!ares.a0)
		return ares.a1;

	return 0;
}

static char *dvfsrc_dump_mt6873_vmode_info(struct mtk_dvfsrc *dvfsrc,
	char *p, u32 size)
{
	char *buff_end = p + size;
	int max_info = 3;
	int i;

	if (!dvfsrc->afl_fuzzer_en) {
		for (i = 0; i < max_info; i++)
			p += snprintf(p, buff_end - p, "VBINFO_%d: %08x\n",
				i, dvfsrc_dvfs_get_vcore_info_data(i));
	} else {
		pr_notice("%s: afl_fuzzer enable\n", __func__);
	}

	p += snprintf(p, buff_end - p, "%s: 0x%08x\n",
			"V_MODE",
			dvfsrc_read(dvfsrc, DVFSRC_RSRV_4, 0));

	return p;
}

static u32 dvfsrc_get_opp_count(struct mtk_dvfsrc *dvfsrc)
{
	u32 val = 0;

	val = (dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x0) >> 20) & 0xFF;

	return val;
}

static u32 dvfsrc_get_opp_gear_info(struct mtk_dvfsrc *dvfsrc, u32 idx)
{
	u32 val = 0;

	if (idx < 64) {
		val = dvfsrc_read(dvfsrc, DVFSRC_LEVEL_LABEL_L, 0x4 * (idx / 2));
		val = (val >> (16 * (idx % 2)));
	} else if (idx < 128) {
		val = dvfsrc_read(dvfsrc, DVFSRC_LEVEL_LABEL_H, 0x4 * ((idx - 64) / 2));
		val = (val >> (16 * (idx % 2)));
	}

	return val;
}

#ifdef DVFSRC_COMMON_CEILING
static void dvfsrc_set_ceiling_ddr_opp(struct mtk_dvfsrc *dvfsrc, u32 gear, bool force_en)
{
	u32 val;
	u32 num_ddr_opp;

	num_ddr_opp = dvfsrc->opp_desc->num_dram_opp;

	if (force_en) {
		dvfsrc_write(dvfsrc, DVFSRC_CEILING_SW_REQ,
			(num_ddr_opp - 1) << 12);
	} else
		dvfsrc_write(dvfsrc, DVFSRC_CEILING_SW_REQ, 0x0);

	if (dvfsrc->chassis_en) {
		val = dvfsrc_read(dvfsrc, DVFSRC_CEILING_LEVEL, 0) & ~(0xF);
		if (gear == 0xFF)
			dvfsrc_write(dvfsrc, DVFSRC_CEILING_LEVEL, val | num_ddr_opp);
		else
			dvfsrc_write(dvfsrc, DVFSRC_CEILING_LEVEL, val | gear);
	} else {
		val = dvfsrc_read(dvfsrc, DVFSRC_CEILING, 0);
		if (gear == 0xFF)
			dvfsrc_write(dvfsrc, DVFSRC_CEILING, val & ~(1 << 16));
		else {
			val = val & ~((0xF << 4) | (1 << 16));
			val = val | ((gear & 0xF) << 4) | (1 << 16);
			dvfsrc_write(dvfsrc, DVFSRC_CEILING, val);
		}
	}
}
#endif

#define MTK_SIP_VCOREFS_CEINING_SET   19
static void dvfsrc_set_ceiling_6995_ddr_opp(struct mtk_dvfsrc *dvfsrc, u32 gear, bool force_en)
{
	u32 val;
	u32 num_ddr_opp;
	struct arm_smccc_res ares;

	num_ddr_opp = dvfsrc->opp_desc->num_dram_opp;

	if (force_en) {
		dvfsrc_write(dvfsrc, DVFSRC_CEILING_SW_REQ,
			(num_ddr_opp - 1) << 12);
	} else
		dvfsrc_write(dvfsrc, DVFSRC_CEILING_SW_REQ, 0x0);

	if (!force_en) {
		val = dvfsrc_read(dvfsrc, DVFSRC_CEILING, 0);
		dvfsrc_write(dvfsrc, DVFSRC_CEILING, val & ~(1 << 16));

		arm_smccc_smc(MTK_SIP_VCOREFS_CONTROL, MTK_SIP_VCOREFS_CEINING_SET,
			gear, 0, 0, 0, 0, 0,
			&ares);

		if (ares.a0)
			pr_info("set_ceiling_priv not support\n");
	}

	if (dvfsrc->chassis_en) {
		val = dvfsrc_read(dvfsrc, DVFSRC_CEILING_LEVEL, 0) & ~(0xF);
		if (gear == 0xFF)
			dvfsrc_write(dvfsrc, DVFSRC_CEILING_LEVEL, val | num_ddr_opp);
		else
			dvfsrc_write(dvfsrc, DVFSRC_CEILING_LEVEL, val | gear);
	} else {
		val = dvfsrc_read(dvfsrc, DVFSRC_CEILING, 0);
		if (gear == 0xFF)
			dvfsrc_write(dvfsrc, DVFSRC_CEILING, val & ~(1 << 16));
		else {
			val = val & ~((0xF << 4) | (1 << 16));
			val = val | ((gear & 0xF) << 4) | (1 << 16);
			dvfsrc_write(dvfsrc, DVFSRC_CEILING, val);
		}
	}
}

static int dvfsrc_query_request_status(struct mtk_dvfsrc *dvfsrc, u32 id)
{
	return 0;
}

static u64 dvfsrc_query_dvfs_time(struct mtk_dvfsrc *dvfsrc)
{
	u32 last, offset;
	u64 time_1, time_2;
	u64 dvfs_time_us;

	last = dvfsrc_read(dvfsrc, DVFSRC_LAST, 0);
	offset = last * 0x20;
	time_1 = dvfsrc_read(dvfsrc, DVFSRC_RECORD_0, offset + 0x4);
	time_1 = time_1 << 32;
	time_1 = dvfsrc_read(dvfsrc, DVFSRC_RECORD_0, offset + 0x0) + time_1;

	last = (last + 7) % 8;
	offset = last * 0x20;
	time_2 = dvfsrc_read(dvfsrc, DVFSRC_RECORD_0, offset + 0x4);
	time_2 = time_2 << 32;
	time_2 = dvfsrc_read(dvfsrc, DVFSRC_RECORD_0, offset + 0x0) + time_2;

	dvfs_time_us = div_u64((time_1 - time_2),13);

	return dvfs_time_us;
}

static char *dvfsrc_dump_therm_idx_mt6995(struct mtk_dvfsrc *dvfsrc, char *p, u32 size)
{
	char *buff_end = p + size;
	u32 data_rate = 0;
	int vcore_uv = 0;
	u32 mmpc;

	if (dvfsrc->vcore_power)
		vcore_uv = regulator_get_voltage(dvfsrc->vcore_power);

	data_rate = mtk_dvfsrc_query_opp_info(MTK_DVFSRC_CURR_DRAM_KHZ) / 1000;

	p += snprintf(p, buff_end - p, "%s", "[on/v/d/f/op/s_r/b_r/sta]=");

	p += snprintf(p, buff_end - p, "%d/%d/%d/%d/%d",
		dvfsrc->therma_hint_val, vcore_uv, data_rate, dvfsrc->force_opp_idx,
		dvfsrc_read(dvfsrc, DVFSRC_TARGET_LEVEL, 0x0));

	p += snprintf(p, buff_end - p, "/%x,%x,%x,%x,%x,%x,%x,%x",
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ1, 0x0),
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ1, 0x4),
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ1, 0x8),
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ1, 0xC),
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ1, 0x10),
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ1, 0x14),
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ1, 0x18),
		dvfsrc_read(dvfsrc, DVFSRC_SW_REQ1, 0x1C));

	p += snprintf(p, buff_end - p, "/%x,%x,%x,%x",
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x5F8),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x5FC),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x600),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x604));

	p += snprintf(p, buff_end - p, "/%d,%d,%d,%d,%d,%d,%d,%d",
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0_DDR, 0x0),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0_DDR, 0x4),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0_DDR, 0x8),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0_DDR, 0xC),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0_DDR, 0x10),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0_DDR, 0x14),
		dvfsrc_read(dvfsrc, DVFSRC_SW_BW_0_DDR, 0x18),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x20C));

	mmpc = dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x90) & 0xFFFF;
	mmpc |= ((dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x94) & 0xFFFF) << 16);

	p += snprintf(p, buff_end - p, "/%x,%x,%x,%x,%x,%x,%x,%x,%x,%x\n",
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x294),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x29C),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x2BC),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x2C0),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x5E8),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x308),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x30C),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x310),
		dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x98),
		mmpc);

	return p;
}

static char *dvfsrc_dump_spm_cmd(struct mtk_dvfsrc *dvfsrc,
	char *p, u32 size)
{
	char *buff_end = p + size;
	int i;

	if (!dvfsrc->spm_regs)
		return p;

	for (i = 0; i < 24; i++) {
		p += snprintf(p, buff_end - p, "CMD%d: 0x%08x\n", i,
			spm_read_offset(dvfsrc, SPM_DVFS_CMD0, i * 4));
	}

	return p;
}

static int dvfsrc_query_sw_req_vcore_opp(struct mtk_dvfsrc *dvfsrc, int vcore_opp)
{
	int sw_req_opp;
	int sw_req = 0;

	if (dvfsrc->force_opp_idx >= dvfsrc->opp_desc->num_opp) {
		mtk_dvfsrc_query_info(dvfsrc->dev->parent,
				      MTK_DVFSRC_CMD_VCORE_LEVEL_QUERY,
				      &sw_req);
		sw_req_opp = dvfsrc->opp_desc->num_vcore_opp - (sw_req + 1);
		return sw_req_opp;
	}

	return vcore_opp;

}

static int dvfsrc_is_chassis(struct mtk_dvfsrc *dvfsrc)
{
	return !((dvfsrc_read(dvfsrc, DVFSRC_BASIC_CONTROL, 0x0) >> 16) & 0x1);
}

static int dvfsrc_query_info_v6995(struct mtk_dvfsrc *dvfsrc, u32 id)
{
	int ret = 0;
	int level = 0, dram_lvl = 0, vcore_lvl = 0, emi_lvl = 0;

	level    =   dvfsrc_read(dvfsrc, DVFSRC_CURRENT_LEVEL, 0x0);
	dram_lvl  =  (dvfsrc_read(dvfsrc, DVFSRC_DEBUG_STA_0, 0x14) >> 26) & 0xF;
	vcore_lvl =  (dvfsrc_read(dvfsrc, DVFSRC_DEBUG_STA_0, 0x4)  >> 24) & 0xF;
	emi_lvl   =  (dvfsrc_read(dvfsrc, DVFSRC_DEBUG_STA_0, 0x4)  >> 28) & 0xF;
	if ((level >= dvfsrc->opp_desc->num_opp) || (vcore_lvl >= dvfsrc->opp_desc->num_vcore_opp) ||
		(emi_lvl >= dvfsrc->opp_desc->num_emi_opp) || (dram_lvl >= dvfsrc->opp_desc->num_dram_opp))
		return 0;

	switch (id) {
	case MTK_DVFSRC_NUM_DVFS_OPP:
		ret = dvfsrc->opp_desc->num_opp;
		break;
	case MTK_DVFSRC_NUM_DRAM_OPP:
		ret = dvfsrc->opp_desc->num_dram_opp;
		break;
	case MTK_DVFSRC_NUM_VCORE_OPP:
		ret = dvfsrc->opp_desc->num_vcore_opp;
		break;
	case MTK_DVFSRC_CURR_DVFS_OPP:
		ret = level;
		break;
	case MTK_DVFSRC_CURR_DRAM_OPP:
		ret = dvfsrc->opp_desc->num_dram_opp - (dram_lvl + 1);
		break;
	case MTK_DVFSRC_CURR_VCORE_OPP:
		ret = dvfsrc->opp_desc->num_vcore_opp - (vcore_lvl + 1);
		break;
	case MTK_DVFSRC_CURR_DVFS_LEVEL:
		ret = level;
		break;
	case MTK_DVFSRC_CURR_DRAM_KHZ:
		ret = dvfsrc->dopp_kbps_tlb[dram_lvl];
		break;
	case MTK_DVFSRC_CURR_VCORE_UV:
		ret = dvfsrc->vopp_uv_tlb[vcore_lvl];
		break;
	case MTK_DVFSRC_SW_REQ_VCORE_OPP:
		ret = dvfsrc->opp_desc->num_vcore_opp - (vcore_lvl + 1);
		ret = dvfsrc_query_sw_req_vcore_opp(dvfsrc, ret);
		break;
	case MTK_DVFSRC_CURR_EMI_OPP:
		ret = dvfsrc->opp_desc->num_emi_opp - (emi_lvl + 1);
		break;
	case MTK_DVFSRC_CHASSIS_INFO:
		ret = dvfsrc_is_chassis(dvfsrc);
		break;
	}

	return ret;
}


static int dvfsrc_force_opp_v6995_legacy(struct mtk_dvfsrc *dvfsrc, u32 level)
{
	int val;
	int ret = 0;
	static bool opp_forced;

	if (level >= dvfsrc->opp_desc->num_opp) {
		if (opp_forced) {
			dvfsrc_write(dvfsrc, DVFSRC_SW_REQ_FORCE, 0);
			dvfsrc_write(dvfsrc, DVFSRC_DEFAULT_OPP, 0);
			opp_forced = false;
		}
		goto out;
	}
	opp_forced = true;
	udelay(STARTUP_TIME);
	readl_poll_timeout_atomic(
		dvfsrc->regs + mt6995_regs[DVFSRC_TARGET_REQ],
		val, val & 0x1, STARTUP_TIME, POLL_TIMEOUT);

	dvfsrc_write(dvfsrc, DVFSRC_SW_REQ_FORCE, 0xFFFFFFFF);
	dvfsrc_write(dvfsrc, DVFSRC_DEFAULT_OPP, level);
	ret = readl_poll_timeout_atomic(
			dvfsrc->regs + mt6995_regs[DVFSRC_CURRENT_LEVEL],
			val, val == level, STARTUP_TIME, POLL_TIMEOUT);

out:
	return ret;
}

static int dvfsrc_force_opp_v6995_classis(struct mtk_dvfsrc *dvfsrc, u32 level)
{
	int val;
	int ret = 0;
	u32 opp_idx;
	static bool opp_forced;
	const struct dvfsrc_opp *opp;

	if (level >= dvfsrc->opp_desc->num_opp) {
		if (opp_forced) {
			dvfsrc_write(dvfsrc, DVFSRC_SW_REQ_FORCE, 0);
			dvfsrc_write(dvfsrc, DVFSRC_FORCE_EN, 0x0);
			opp_forced = false;
		}
		goto out;
	}
	opp_forced = true;
	opp_idx = dvfsrc->opp_desc->num_opp - level - 1;
	opp = &dvfsrc->opp_desc->opps[opp_idx];
	val = (opp->emi_opp << 4) | opp->dram_opp;

	dvfsrc_write(dvfsrc, DVFSRC_SW_REQ_FORCE, opp->vcore_opp << 4);
	dvfsrc_write(dvfsrc, DVFSRC_FORCE_MUX_SEL, val);
	dvfsrc_write(dvfsrc, DVFSRC_FORCE_EN, 0x3);
	ret = readl_poll_timeout_atomic(
			dvfsrc->regs + mt6995_regs[DVFSRC_DEBUG_STA_0] + 0x4,
			val, ((val >> 28) & 0xf) == opp->emi_opp, STARTUP_TIME, POLL_TIMEOUT);

	if (ret != 0)
		goto out;

	ret = readl_poll_timeout_atomic(
			dvfsrc->regs + mt6995_regs[DVFSRC_DEBUG_STA_0] + 0x14,
			val, ((val >> 26) & 0xf) == opp->dram_opp, STARTUP_TIME, 5);
out:
	return ret;
}

static int dvfsrc_force_opp_v6995(struct mtk_dvfsrc *dvfsrc, u32 level)
{
	int ret = 0;
	unsigned long flags;
	static bool opp_force_lock;
	struct arm_smccc_res ares;


	spin_lock_irqsave(&dvfsrc->force_lock, flags);
	if ((level == 0xDEAD) || opp_force_lock) {
		opp_force_lock = true;
		dev_info(dvfsrc->dev, "[Lock] force mode disable\n");
		spin_unlock_irqrestore(&dvfsrc->force_lock, flags);
		return 0;
	}

	if (!dvfsrc->afl_fuzzer_en) {
		if (dvfsrc->dvd->mem_res_req_en)
			arm_smccc_smc(MTK_SIP_VCOREFS_CONTROL, MTK_SIP_MEM_RS_REQ,
				0, 0, 0, 0, 0, 0, &ares);
	} else {
		dev_info(dvfsrc->dev, "%s: afl_fuzzer enable\n", __func__);
	}

	if (dvfsrc->chassis_en)
		ret = dvfsrc_force_opp_v6995_classis(dvfsrc, level);
	else
		ret = dvfsrc_force_opp_v6995_legacy(dvfsrc, level);

	if (!dvfsrc->afl_fuzzer_en) {
		if (dvfsrc->dvd->mem_res_req_en) {
			arm_smccc_smc(MTK_SIP_VCOREFS_CONTROL, MTK_SIP_MEM_RS_REL,
				0, 0, 0, 0, 0, 0, &ares);
		}
	} else {
		dev_info(dvfsrc->dev, "%s: afl_fuzzer enable\n", __func__);
	}
	spin_unlock_irqrestore(&dvfsrc->force_lock, flags);

	return ret;
}

#define MTK_SIP_VCOREFS_MASK_DDR_LEVEL 20
static void dvfsrc_mask_ddr_level_v6995(struct mtk_dvfsrc *dvfsrc, u32 magic, u32 ddr_level)
{
	struct arm_smccc_res ares;

	arm_smccc_smc(MTK_SIP_VCOREFS_CONTROL, MTK_SIP_VCOREFS_MASK_DDR_LEVEL,
				magic, ddr_level, 0, 0, 0, 0, &ares);
}

#define MTK_SIP_VCOREFS_VCORE_AVS_MARGIN 21
static void vcore_avs_margin_v6995(struct mtk_dvfsrc *dvfsrc, u32 magic, u32 avs_margin)
{
	struct arm_smccc_res ares;

	arm_smccc_smc(MTK_SIP_VCOREFS_CONTROL, MTK_SIP_VCOREFS_VCORE_AVS_MARGIN,
				magic, avs_margin, 0, 0, 0, 0, &ares);
}

const struct dvfsrc_config mt6995_dvfsrc_config = {
	.ip_version = 0x6995, /*mt6995 series*/
	.regs = mt6995_regs,
	.spm_regs = mt6897_spm_regs,
	.hvs_regs = mt6993_hvs_regs,
	.dump_record = dvfsrc_dump_record,
	.dump_reg = dvfsrc_dump_reg_mt6995,
	.dump_spm_info = dvfsrc_dump_mt6873_spm_info,
	.dump_vmode_info = dvfsrc_dump_mt6873_vmode_info,
	.query_request = dvfsrc_query_request_status,
	.dump_spm_cmd = dvfsrc_dump_spm_cmd,
	.query_dvfs_time = dvfsrc_query_dvfs_time,
	.query_opp_count = dvfsrc_get_opp_count,
	.query_opp_gear_info = dvfsrc_get_opp_gear_info,
	.set_ddr_ceiling = dvfsrc_set_ceiling_6995_ddr_opp,
	.dump_vcore_avs_zone = dvfsrc_dump_vcore_avs_zone,
	.dump_therm_info = dvfsrc_dump_therm_idx_mt6995,
	.dump_hvs_info = dvfsrc_dump_mt6993_hvs_info,
	.dvfsrc_query_info = dvfsrc_query_info_v6995,
	.dvfsrc_force_opp = dvfsrc_force_opp_v6995,
	.dvfsrc_mask_ddr_level = dvfsrc_mask_ddr_level_v6995,
	.vcore_avs_margin = vcore_avs_margin_v6995,
};

