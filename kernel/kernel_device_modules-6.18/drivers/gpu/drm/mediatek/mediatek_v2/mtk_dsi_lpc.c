// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#define THIS_FILE_PHASE_OUT_MTKFB
#define __INCLUDE_MTK_LOG_H_FROM_C_FILE__
#include "mtk_log.h"
#undef __INCLUDE_MTK_LOG_H_FROM_C_FILE__

#include <drm/drm_vblank.h>

#include <linux/clk.h>
#include <linux/component.h>
#include <linux/of_device.h>
#include <linux/of_irq.h>
#include <linux/platform_device.h>
#include "mtk_drm_trace.h"
#include "mtk_irq_mon.h"

#ifndef DRM_CMDQ_DISABLE
#include <linux/soc/mediatek/mtk-cmdq-ext.h>
#else
#include "mtk-cmdq-ext.h"
#endif

#include "mtk_drm_crtc.h"
#include "mtk_drm_ddp_comp.h"
#include "mtk_dump.h"
#include "mtk_drm_drv.h"
#include "mtk_drm_mmp.h"
#include "mtk_dsi_lpc.h"
#include <linux/module.h>

#define DSI_LPC_EN (0x0)
#define DSI_LPC_EN_BIT_FLD REG_FLD_MSB_LSB(0, 0)
#define DSI_LPC_EN_BIT BIT(0)
#define DSI_LPC_DBG_MON_EN REG_FLD_MSB_LSB(4, 4)
#define DSI_LPC_DBG_MON_RST REG_FLD_MSB_LSB(5, 5)

#define DSI_LPC_PHY_CON (0x04)
#define DSI_LPC_EVENT_TYPE (0x08)
#define DSI_LPC_GPIO_OUT_CON (0x0C)
#define DSI_LPC_SYS_TIMER_TIMESTAMP0 (0x80)
#define DSI_LPC_SYS_TIMER_TIMESTAMP1 (0x84)

#define DSI_LPC_CONFIG(n) (0x100 + 0x100 * (n))
#define DSI_LPC_UNIT_EN BIT(0)
#define DSI_LPC_UNIT_EN_FLD REG_FLD_MSB_LSB(0, 0)
#define DSI_LPC_UNIT_REST BIT(1)
#define DSI_LPC_HYNC_PWR_ON_SEQ_EN BIT(4)
#define DSI_LPC_DCM_DIS BIT(31)

#define DSI_LPC_INTEN(n) (0x104 + 0x100 * (n))
#define DSI_SOF_INT_EN BIT(0)
#define DSI_DONE_INT_EN BIT(1)
#define DSI_START_INT_EN BIT(2)
#define DSI_FRAME_DONE_INT_EN BIT(3)
#define DSI_GATE_EVENT_INT_EN BIT(4)
#define DSI_LPC_INTERVAL_START_INT_EN BIT(5)
#define IDLE_FRAME_PRD_START_INT_EN BIT(6)
#define GPIO_HSYNC_INT_EN BIT(7)
#define DBG_CALI_FAIL_INT_EN BIT(8)
#define HSYNC_PWR_ON_PLUSE_INT_EN BIT(9)
#define EXT_TE_PLUS_INT_EN BIT(10)
#define EVENT_TE_INT_EN BIT(11)
#define REPORTED_RESYNC_INT_EN BIT(12)
#define MIPI_ERROR_FLAG_INT_EN BIT(13)

#define DSI_LPC_INSTA(n) (0x108 + 0x100 * (n))
#define DSI_SOF_INT BIT(0)
#define DSI_DONE_INT BIT(1)
#define DSI_START_INT BIT(2)
#define DSI_FRAME_DONE_INT BIT(3)
#define DSI_GATE_EVENT_INT BIT(4)
#define DSI_LPC_INTERVAL_START_INT BIT(5)
#define IDLE_FRAME_PRD_START_INT BIT(6)
#define GPIO_HSYNC_INT BIT(7)
#define DBG_CALI_FAIL_INT BIT(8)
#define HSYNC_PWR_ON_PLUSE_INT BIT(9)
#define EXT_TE_PLUS_INT BIT(10)
#define EVENT_TE_INT BIT(11)
#define REPORTED_RESYNC_INT BIT(12)
#define MIPI_ERROR_FLAG_INT BIT(13)

#define DSI_LPC_UP_INTEN(n) (0x10C + 0x100 * (n))
#define DSI_LPC_UP_INSTA(n) (0x110 + 0x100 * (n))
#define DSI_LPC_SCP_INTEN(n) (0x114 + 0x100 * (n))
#define DSI_LPC_SCP_INSTA(n) (0x118 + 0x100 * (n))

#define DSI_LPC_FRAME_SIZE(n) (0x11C + 0x100 * (n))
#define DSI_LPC_EM_PRD_NUM(n) (0x120 + 0x100 * (n))
#define DSI_LPC_HSYNC_PRD_NUM(n) (0x124 + 0x100 * (n))

#define DSI_LPC_VIDLE_CON(n) (0x128 + 0x100 * (n))
#define DSI_LPC_DSI_VIDLE_EN BIT(0)
#define DSI_LPC_HSYNC_MODE_SEL REG_FLD_MSB_LSB(6, 4)
#define DSI_LPC_GPIO_HSYNC_EN BIT(7)
#define DSI_LPC_GPIO_HSYNC_TYPE BIT(8)

#define DSI_LPC_GPIO_HSYNC_CON0(n) (0x12C + 0x100 * (n))
#define DSI_LPC_GPIO_HSYNC_WIDTH_A REG_FLD_MSB_LSB(15, 0)
#define DSI_LPC_GPIO_HSYNC_WIDTH_B REG_FLD_MSB_LSB(31, 16)
#define DSI_LPC_GPIO_HSYNC_CON1(n) (0x130 + 0x100 * (n))
#define DSI_LPC_GPIO_HSYNC_EVENT_SHIFT_NUM REG_FLD_MSB_LSB(15, 0)
#define DSI_LPC_GPIO_HSYNC_MASK_TIMER REG_FLD_MSB_LSB(31, 16)

#define DSI_LPC_GATE_NL(n) (0x134 + 0x100 * (n))
#define DSI_LPC_GATE_NL_SIZE REG_FLD_MSB_LSB(19, 0)
#define DSI_LPC_AFTER_TE_GATE_EVENT_EN BIT(28)

#define DSI_LPC_TE_CON0(n) (0x160 + 0x100 * (n))
#define DSI_LPC_TE_TYPE REG_FLD_MSB_LSB(2, 0)
#define DSI_FIXED_TE (1)
#define DSI_MULTI_TE (2)
#define DSI_REQUEST_TE (3)
#define DSI_LEVEL_TE (4)
#define DSI_ARP_TE (5)
#define DSI_LPC_EVENT_TE_SEL BIT(4)
#define DSI_LPC_TE_NUM REG_FLD_MSB_LSB(17, 8)
#define DSI_LPC_HW_VSYNC_ON BIT(31)
#define DSI_LPC_HW_VSYNC_ON_FLD REG_FLD_MSB_LSB(31, 31)

#define DSI_LPC_TE_CON1(n) (0x164 + 0x100 * (n))
#define DSI_LPC_FAKE_TE_PRD REG_FLD_MSB_LSB(17, 0)

#define DSI_LPC_TE_CON2(n) (0x168 + 0x100 * (n))
#define DSI_LPC_FTE_MASK_EN BIT(0)
#define DSI_LPC_FTE_MASK_NUM REG_FLD_MSB_LSB(7, 4)
#define DSI_LPC_TE_DOWNSAMP_EN BIT(8)
#define DSI_LPC_TE_DOWNSAMP_NUM REG_FLD_MSB_LSB(21, 12)

#define DSI_LPC_SOF_TIMESTAMP_0(n) (0x180 + 0x100 * (n))
#define DSI_LPC_SOF_TIMESTAMP_1(n) (0x184 + 0x100 * (n))
#define DSI_LPC_FRAME_DONE_TIMESTAMP_0(n) (0x188 + 0x100 * (n))
#define DSI_LPC_FRAME_DONE_TIMESTAMP_1(n) (0x18C + 0x100 * (n))
#define DSI_LPC_EVENT_TE_TIMESTAMP_0(n) (0x190 + 0x100 * (n))
#define DSI_LPC_EVENT_TE_TIMESTAMP_1(n) (0x194 + 0x100 * (n))
#define DSI_LPC_RESYNC_TE_TIMESTAMP_0(n) (0x198 + 0x100 * (n))
#define DSI_LPC_RESYNC_TE_TIMESTAMP_1(n) (0x19C + 0x100 * (n))
#define DSI_LPC_GATE_EVENT_TIMESTAMP_0(n) (0x1A0 + 0x100 * (n))
#define DSI_LPC_GATE_EVENT_TIMESTAMP_1(n) (0x1A4 + 0x100 * (n))

#define DSI_LPC_DBG0(n) (0x1B0 + 0x100 * (n))
#define HSYNC_ACCU_HSYNC_NUM REG_FLD_MSB_LSB(11, 0)
#define EM_PRD_CNT REG_FLD_MSB_LSB(31, 12)
#define DSI_LPC_DBG1(n) (0x1B4 + 0x100 * (n))
#define DSI_LPC_DBG2(n) (0x1B8 + 0x100 * (n))
#define DSI_LPC_DBG3(n) (0x1BC + 0x100 * (n))
#define FRAME_LINE_CNT REG_FLD_MSB_LSB(19, 0)
#define GPIO_HSYNC_FSM_STATE REG_FLD_MSB_LSB(22, 20)
#define IDLE_FRAME_PRD BIT(23)
#define DSI_LPC_THREAD BIT(24)
#define DSI_LPC_TRIG BIT(25)
#define TE_TYPE_WRK REG_FLD_MSB_LSB(28, 26)

#define DSI_LPC_DBG4(n) (0x1C0 + 0x100 * (n))
#define FAKE_TE_CNT REG_FLD_MSB_LSB(9, 0)
#define FAKE_TE_PRD_CNT REG_FLD_MSB_LSB(27, 10)

#define DSI_LPC_DBG5(n) (0x1C4 + 0x100 * (n))
#define USED_FAKE_TE_PRD REG_FLD_MSB_LSB(17, 0)
#define DSI_LPC_GPI(n) (0x1FC + 0x100 * (n))
#define DSI_LPC_EXT_TE_SEL REG_FLD_MSB_LSB(1, 0)
#define DSI_LPC_MIPI_ERROR_FLAG_SEL REG_FLD_MSB_LSB(3, 2)

#define LPC_MAX_UNIT	(4)
#define LPC_IS_VALID(n) ((n) >= 0 && (n) <= 3)

int lpc_te_enabled = 1;
module_param(lpc_te_enabled, int, 0644);

ktime_t ts_offset;	// arch_timer_get_cntfrq: MT6993 = 1,000,000,000

enum LPC_MMP_IDX {
	HW_VSYNC_ON_CONFIG = 0x1,
	RESYNC_IRQ = 0xF,
	IRQ_DISABLE = 0xFF,
};
struct mtk_dsi_lpc_data {
	const unsigned int te_limit;
	const bool dpc_te_by_lpc;
};
struct mtk_dsi_lpc {
	struct mtk_ddp_comp ddp_comp;
	const struct mtk_dsi_lpc_data *data;
};
struct mtk_dsi_lpc_irq_info {
	int irq_idx;
	int lpc_unit;
	struct mtk_dsi_lpc *dsi_lpc;
};
struct mtk_dsi_lpc_status {
	struct mtk_drm_crtc *mtk_crtc;
	bool lpc_en;
	bool te_irq_en;
	unsigned int sof_status;
	unsigned int te_index;
	unsigned int te_type;
	unsigned int skip_vblank;
	unsigned int real_te_duration;
	unsigned int cnt;
	ktime_t pf_time;
	unsigned int hwvsync_en;
};
static struct mtk_dsi_lpc_status g_mtk_dsi_lpc[LPC_MAX_UNIT];

static const struct mtk_dsi_lpc_data lpc_data_mt6993 = {
	.te_limit = 8333,
	.dpc_te_by_lpc = true,
};
static const struct mtk_dsi_lpc_data lpc_data_mt6995 = {
	.te_limit = 3000,
	.dpc_te_by_lpc = true,
};
void mtk_dsi_lpc_for_debug_config(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *cmdq_handle)
{
	unsigned int value = 0;
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;
	unsigned int val = 0;
	unsigned int mask = 0;
	struct mtk_ddp_comp *comp = mtk_ddp_comp_request_output_lpc(mtk_crtc);

	DDPDBG("%s:%d dsi lpc mon en:%d\n", __func__, __LINE__, priv->mtk_dbgtp_sta.dsi_lpc_mon_en);

	if (!comp) {
		DDPPR_ERR("%s: request lpc comp fail\n", __func__);
		return;
	}

	if (priv && priv->mtk_dbgtp_sta.dsi_lpc_mon_en) {
		value = (REG_FLD_VAL((DSI_LPC_DBG_MON_EN),
			priv->mtk_dbgtp_sta.dsi_lpc_mon_en));
		mask = REG_FLD_MASK(DSI_LPC_DBG_MON_EN);

		DDPDBG("%s:%d value:%x mask:%x\n", __func__, __LINE__, value, mask);
		if (cmdq_handle == NULL) {
			val = readl(comp->regs + DSI_LPC_EN);
			writel((val & ~mask) | value, comp->regs + DSI_LPC_EN);
		} else
			cmdq_pkt_write(cmdq_handle, comp->cmdq_base,
					comp->regs_pa + DSI_LPC_EN, value, mask);

	} else {
		value = (REG_FLD_VAL((DSI_LPC_DBG_MON_RST), 0x1));
		mask = REG_FLD_MASK(DSI_LPC_DBG_MON_RST);

		if (cmdq_handle == NULL) {
			val = readl(comp->regs + DSI_LPC_EN);
			writel((val & ~mask) | value, comp->regs + DSI_LPC_EN);
		} else
			cmdq_pkt_write(cmdq_handle, comp->cmdq_base,
					comp->regs_pa + DSI_LPC_EN, value, mask);

		value = (REG_FLD_VAL((DSI_LPC_DBG_MON_RST), 0x0));

		if (cmdq_handle == NULL) {
			val = readl(comp->regs + DSI_LPC_EN);
			writel((val & ~mask) | value, comp->regs + DSI_LPC_EN);
		} else
			cmdq_pkt_write(cmdq_handle, comp->cmdq_base,
					comp->regs_pa + DSI_LPC_EN, value, mask);
	}
}

static inline struct mtk_dsi_lpc *comp_to_dsi_lpc(struct mtk_ddp_comp *comp)
{
	return container_of(comp, struct mtk_dsi_lpc, ddp_comp);
}
void mtk_set_dsi_lpc_en(struct mtk_ddp_comp *comp, bool en, int index);
void mtk_set_dsi_lpc_en(struct mtk_ddp_comp *comp, bool en, int index)
{
	g_mtk_dsi_lpc[index].lpc_en = en;
}
int mtk_dsi_lpc_unit(struct mtk_drm_crtc *mtk_crtc);
int mtk_dsi_lpc_unit(struct mtk_drm_crtc *mtk_crtc)
{
	struct mtk_ddp_comp *output_comp = NULL;
	int index = -1, te_idx = 0;

	output_comp = mtk_ddp_comp_request_output(mtk_crtc);
	if (output_comp && (mtk_ddp_comp_get_type(output_comp->id) == MTK_DSI)) {
		if (output_comp->id == DDP_COMPONENT_DSI0)
			index = 0;
		else if (output_comp->id == DDP_COMPONENT_DSI1)
			index = 1;
	}

	if (!LPC_IS_VALID(index))
		DDPPR_ERR("%s, index error\n", __func__);
	else {
		mtk_ddp_comp_io_cmd(output_comp, NULL, DSI_GET_TE_INDEX, &te_idx);
		g_mtk_dsi_lpc[index].te_index = te_idx >> 4;
	}

	return index;
}
void mtk_dsi_lpc_te_irq_en(struct mtk_ddp_comp *comp, bool en,
	struct mtk_drm_crtc *mtk_crtc, int index, int need_lock);
void mtk_dsi_lpc_te_irq_en(struct mtk_ddp_comp *comp, bool en,
	struct mtk_drm_crtc *mtk_crtc, int index, int need_lock)
{
	unsigned int lpc_inten = 0;

	if (!mtk_crtc) {
		DDPPR_ERR("%s mtk_crtc is null\n", __func__);
		return;
	}

	if (!LPC_IS_VALID(index))
		return;

	if (need_lock) {
		DDP_MUTEX_LOCK_CONDITION(&mtk_crtc->lock, __func__, __LINE__, false);

		if (!mtk_crtc->enabled) {
			DDPINFO("%s crtc is disable(%d)\n", __func__, index);
			DDP_MUTEX_UNLOCK_CONDITION(&mtk_crtc->lock, __func__, __LINE__, false);
			return;
		}

		mtk_drm_idlemgr_kick(__func__, &mtk_crtc->base, 0);
		mtk_vidle_user_power_keep(DISP_VIDLE_USER_CRTC);
	}

	lpc_inten = readl(comp->regs + DSI_LPC_INTEN(index));
	if (en && lpc_te_enabled)
		lpc_inten |= EVENT_TE_INT_EN;
	else
		lpc_inten &= ~EVENT_TE_INT_EN;

	/* for ddic error */
	lpc_inten |= MIPI_ERROR_FLAG_INT_EN;

	writel(0, comp->regs + DSI_LPC_INTEN(index));
	writel(lpc_inten, comp->regs + DSI_LPC_INTEN(index));

	g_mtk_dsi_lpc[index].te_irq_en = en;

	if (need_lock) {
		mtk_vidle_user_power_release(DISP_VIDLE_USER_CRTC);
		DDP_MUTEX_UNLOCK_CONDITION(&mtk_crtc->lock, __func__, __LINE__, false);
	}
}
int mtk_dsi_lpc_dump(struct mtk_ddp_comp *comp)
{
	int i = 0;
	void __iomem *baddr = comp->regs;

	if (!baddr)
		return 0;

	DDPDUMP("== LPC REGS:0x%pa ==\n", &comp->regs_pa);

	for (i = 0; i < 0x4FF; i += 16) {
		DDPDUMP("0x%04x: 0x%08x 0x%08x 0x%08x 0x%08x\n", i,
			readl(baddr + i),
			readl(baddr + i + 0x4),
			readl(baddr + i + 0x8),
			readl(baddr + i + 0xC));
	}

	return 0;
}
void mtk_dsi_lpc_analysis(struct mtk_ddp_comp *comp)
{
	unsigned int reg_val = 0;
	int i = 0;
	void __iomem *baddr = comp->regs;

	if (!baddr)
		return;

	DDPDUMP("== LPC ANALYSIS:0x%pa ==\n", &comp->regs_pa);
	reg_val = readl(baddr + DSI_LPC_EN);
	DDPDUMP("LPC_EN:%d\n", REG_FLD_VAL_GET(DSI_LPC_EN_BIT_FLD, reg_val));
	for (i = 0; i < 4; i++) {
		reg_val = readl(baddr + DSI_LPC_CONFIG(i));
		if ((reg_val & 0x1) == 0)
			continue;
		DDPDUMP("LPC(%d) UNIT_EN:%d\n", i, REG_FLD_VAL_GET(DSI_LPC_UNIT_EN_FLD, reg_val));
		reg_val = readl(baddr + DSI_LPC_TE_CON0(i));
		DDPDUMP("TE_TYPE:%d,LPC_TE_NUM:%d,HW_VSYNC_ON:%d\n",
			REG_FLD_VAL_GET(DSI_LPC_TE_TYPE, reg_val),
			REG_FLD_VAL_GET(DSI_LPC_TE_NUM, reg_val),
			REG_FLD_VAL_GET(DSI_LPC_HW_VSYNC_ON_FLD, reg_val));
		reg_val = readl(baddr + DSI_LPC_TE_CON1(i));
		DDPDUMP("FAKE_TE_PRD:%d\n", REG_FLD_VAL_GET(DSI_LPC_FAKE_TE_PRD, reg_val));
	}
}
static void mtk_dsi_lpc_stop_unit(struct mtk_ddp_comp *comp, int index);
static void mtk_dsi_lpc_stop_unit(struct mtk_ddp_comp *comp, int index)
{
	if (!LPC_IS_VALID(index))
		return;

	writel(0, comp->regs + DSI_LPC_INTEN(index));
	writel(0, comp->regs + DSI_LPC_INSTA(index));
	g_mtk_dsi_lpc[index].sof_status = 0;
	drm_trace_tag_value_byid("lpc_stop", 1, index);
	DRM_MMP_MARK(dsi_lpc, IRQ_DISABLE, index);
	DDPINFO("%s[%d]\n", __func__, index);
}
void set_pl_kernel_offset(void);
void set_pl_kernel_offset(void)
{
	ktime_t ts = ktime_get();

	ts_offset = arch_timer_read_counter() - ts;

	drm_trace_tag_value("lpc_ts_offset", ts_offset);
}
void mtk_dsi_lpc_sys_time_ts(unsigned long long *sys_time_ts,
	struct mtk_drm_crtc *mtk_crtc, struct mtk_ddp_comp *comp, int index);
void mtk_dsi_lpc_sys_time_ts(unsigned long long *sys_time_ts,
	struct mtk_drm_crtc *mtk_crtc, struct mtk_ddp_comp *comp, int index)
{
	unsigned long ts0, ts1;

	ts0 = readl(comp->regs+ DSI_LPC_SYS_TIMER_TIMESTAMP0);
	ts1 = readl(comp->regs + DSI_LPC_SYS_TIMER_TIMESTAMP1);
	*sys_time_ts = (ts1 << 32 | ts0) << 7;
	if (*sys_time_ts > ts_offset)
		*sys_time_ts -= ts_offset;
	else
		DDPPR_ERR("%s,error,ts_offset:%llu\n", __func__, ts_offset);

	drm_trace_tag_value_byid("lpc_sys_time_timestamp0_", ts0, index);
	drm_trace_tag_value_byid("lpc_sys_time_timestamp1_", ts1, index);
	drm_trace_tag_value_byid("lpc_sys_time_timestamp_", *sys_time_ts, index);

	DDPPR_ERR("%s,[%d]error,t0:%llu,t1:%llu,sys_time_ts:%llu,ts_offset:%llu\n",
				__func__, index, ts0, ts1, *sys_time_ts, ts_offset);
}
void mtk_dsi_lpc_sof_ts(unsigned long long *sof_ts, struct mtk_drm_crtc *mtk_crtc,
	struct mtk_ddp_comp *comp, int index);
void mtk_dsi_lpc_sof_ts(unsigned long long *sof_ts, struct mtk_drm_crtc *mtk_crtc,
	struct mtk_ddp_comp *comp, int index)
{
	unsigned long ts0, ts1;

	ts0 = readl(comp->regs+ DSI_LPC_SOF_TIMESTAMP_0(index));
	ts1 = readl(comp->regs + DSI_LPC_SOF_TIMESTAMP_1(index));
	*sof_ts = (ts1 << 32 | ts0) << 7;
	if (*sof_ts > ts_offset)
		*sof_ts -= ts_offset;
	else {
		unsigned long long sys_time_ts = 0;

		DDPPR_ERR("%s,[%d]error,t0:%llu,t1:%llu,sof_ts:%llu,ts_offset:%llu\n",
						__func__, index, ts0, ts1, *sof_ts, ts_offset);

		mtk_dsi_lpc_sys_time_ts(&sys_time_ts, mtk_crtc, comp, index);

		*sof_ts = ktime_get();
	}

	g_mtk_dsi_lpc[index].sof_status = 1;
	drm_trace_tag_value_byid("lpc_sof_timestamp0_", ts0, index);
	drm_trace_tag_value_byid("lpc_sof_timestamp1_", ts1, index);
	drm_trace_tag_value_byid("lpc_sof_timestamp_", *sof_ts, index);
}
void mtk_dsi_lpc_te_ts(unsigned long long *te_ts, struct mtk_drm_crtc *mtk_crtc,
	struct mtk_ddp_comp *comp, int index)
{
	unsigned long ts0, ts1;

	ts0 = readl(comp->regs + DSI_LPC_EVENT_TE_TIMESTAMP_0(index));
	ts1 = readl(comp->regs + DSI_LPC_EVENT_TE_TIMESTAMP_1(index));
	*te_ts = (ts1 << 32 | ts0) << 7;
	if (*te_ts > ts_offset)
		*te_ts -= ts_offset;
	else {
		unsigned long long sys_time_ts = 0;

		DDPPR_ERR("%s,[%d]error,t0:%llu,t1:%llu,sof_ts:%llu,ts_offset:%llu\n",
						__func__, index, ts0, ts1, *te_ts, ts_offset);

		mtk_dsi_lpc_sys_time_ts(&sys_time_ts, mtk_crtc, comp, index);

		*te_ts = ktime_get();
	}

	g_mtk_dsi_lpc[index].sof_status = 1;
	drm_trace_tag_value_byid("lpc_te_timestamp0_", ts0, index);
	drm_trace_tag_value_byid("lpc_te_timestamp1_", ts1, index);
	drm_trace_tag_value_byid("lpc_te_timestamp_", *te_ts, index);
}

void mtk_dsi_lpc_event_te_ts(unsigned long *event_te_ts_diff, struct mtk_ddp_comp *comp, int index);
void mtk_dsi_lpc_event_te_ts(unsigned long *event_te_ts_diff, struct mtk_ddp_comp *comp, int index)
{
	unsigned long ts0 = 0, ts1 = 0;
	static unsigned long pre_event_te_ts;
	unsigned long event_te_ts = 0;

	ts0 = readl(comp->regs + DSI_LPC_EVENT_TE_TIMESTAMP_0(index));
	ts1 = readl(comp->regs + DSI_LPC_EVENT_TE_TIMESTAMP_1(index));
	event_te_ts = (ts1 << 32 | ts0) << 7;
	if (event_te_ts > pre_event_te_ts) {
		*event_te_ts_diff = event_te_ts - pre_event_te_ts;
		pre_event_te_ts = event_te_ts;
	}
}
void mtk_dsi_lpc_resync_ts(unsigned long long *resync_ts, struct mtk_drm_crtc *mtk_crtc,
	struct mtk_ddp_comp *comp, int index);
void mtk_dsi_lpc_resync_ts(unsigned long long *resync_ts, struct mtk_drm_crtc *mtk_crtc,
	struct mtk_ddp_comp *comp, int index)
{
	unsigned long ts0, ts1;

	ts0 = readl(comp->regs + DSI_LPC_RESYNC_TE_TIMESTAMP_0(index));
	ts1 = readl(comp->regs + DSI_LPC_RESYNC_TE_TIMESTAMP_1(index));
	*resync_ts = (ts1 << 32 | ts0) << 7;
	if (*resync_ts > ts_offset)
		*resync_ts -= ts_offset;
	else {
		unsigned long long sys_time_ts = 0;

		DDPPR_ERR("%s,[%d]error,t0:%llu,t1:%llu,resync_ts:%llu,ts_offset:%llu\n",
								__func__, index, ts0, ts1, *resync_ts, ts_offset);

		mtk_dsi_lpc_sys_time_ts(&sys_time_ts, mtk_crtc, comp, index);

		*resync_ts = ktime_get();
	}
	drm_trace_tag_value_byid("lpc_resync_timestamp0_", ts0, index);
	drm_trace_tag_value_byid("lpc_resync_timestamp1_", ts1, index);
	drm_trace_tag_value_byid("lpc_resync_timestamp_", *resync_ts, index);
}

int mtk_dsi_lpc_mipi_err_irq_enable(struct cmdq_pkt *cmdq_handle, struct mtk_ddp_comp *comp, bool en, int index);
int mtk_dsi_lpc_mipi_err_irq_enable(struct cmdq_pkt *cmdq_handle, struct mtk_ddp_comp *comp, bool en, int index)
{
	if (cmdq_handle)
		cmdq_pkt_write(cmdq_handle, comp->cmdq_base,
			comp->regs_pa+ DSI_LPC_INTEN(index), en, MIPI_ERROR_FLAG_INT_EN);

	return 0;
}
int mtk_dsi_lpc_interrupt_enable(struct mtk_drm_crtc *mtk_crtc,
	struct mtk_ddp_comp *comp, bool en, int index);
int mtk_dsi_lpc_interrupt_enable(struct mtk_drm_crtc *mtk_crtc,
	struct mtk_ddp_comp *comp, bool en, int index)
{
	unsigned int lpc_te_con0_val = 0;
	unsigned int inten = 0;
	int sof_status;
	int lpc_te_type = g_mtk_dsi_lpc[index].te_type;
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;

	DDP_MUTEX_LOCK_CONDITION(&mtk_crtc->lock, __func__, __LINE__, false);

	if (!mtk_crtc->enabled) {
		DDPINFO("%s crtc is disable(%d)\n", __func__, index);
		DDP_MUTEX_UNLOCK_CONDITION(&mtk_crtc->lock, __func__, __LINE__, false);
		return -EINVAL;
	}

	sof_status = g_mtk_dsi_lpc[index].sof_status;

	if (sof_status == 0) {
		drm_trace_tag_value_byid("lpc_hwvsync_on_ioctl_no_sof_", 1, index);
		DDP_MUTEX_UNLOCK_CONDITION(&mtk_crtc->lock, __func__, __LINE__, false);
		return -EPERM;
	}

	mtk_drm_idlemgr_kick(__func__, &mtk_crtc->base, 0);
	mtk_vidle_user_power_keep(DISP_VIDLE_USER_CRTC);

	lpc_te_con0_val = (g_mtk_dsi_lpc[index].skip_vblank << 8) |
						g_mtk_dsi_lpc[index].te_type;

	if (en) {
		if (!mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_CMD_PRE_SOF)) {
			inten |= REPORTED_RESYNC_INT_EN;
			lpc_te_con0_val |= DSI_LPC_HW_VSYNC_ON;
		} else
			inten |= EVENT_TE_INT_EN;
	} else {
		if (!mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_CMD_PRE_SOF)) {
			inten &= ~REPORTED_RESYNC_INT_EN;
			lpc_te_con0_val &= ~DSI_LPC_HW_VSYNC_ON;
		} else {
			if (!g_mtk_dsi_lpc[index].te_irq_en)
				inten &= ~EVENT_TE_INT_EN;
		}
	}

	g_mtk_dsi_lpc[index].hwvsync_en = mtk_crtc->hwvsync_en;

	if (g_mtk_dsi_lpc[index].te_irq_en && lpc_te_enabled)
		inten |= EVENT_TE_INT_EN;

	/* for ddic error */
	inten |= MIPI_ERROR_FLAG_INT_EN;

	writel(lpc_te_con0_val, comp->regs + DSI_LPC_TE_CON0(index));
	writel(0, comp->regs + DSI_LPC_INTEN(index));
	writel(inten, comp->regs + DSI_LPC_INTEN(index));

	if (readl(comp->regs + DSI_LPC_TE_CON0(index)) == 0) {
		DDPMSG("%s,%d,DSI_LPC_TE_CON0 is zero\n", __func__, __LINE__);
		drm_trace_tag_value_byid("lpc_te_con0_zero_", 1, index);
	}

	mtk_vidle_user_power_release(DISP_VIDLE_USER_CRTC);
	DDP_MUTEX_UNLOCK_CONDITION(&mtk_crtc->lock, __func__, __LINE__, false);

	if (en) {
		if (index == 0)
			DRM_MMP_MARK(dsi_lpc0, HW_VSYNC_ON_CONFIG, lpc_te_con0_val);
		else if (index == 1)
			DRM_MMP_MARK(dsi_lpc1, HW_VSYNC_ON_CONFIG, lpc_te_con0_val);

		drm_trace_tag_value_byid("lpc_hwvsync_on_", lpc_te_con0_val, index);
		DDPINFO("%s,ON[%d]inten:0x%x,lpc_te_con0_val:0x%x\n", __func__, index, inten, lpc_te_con0_val);
	} else {
		if (index == 0)
			DRM_MMP_MARK(dsi_lpc0, HW_VSYNC_ON_CONFIG, 0);
		else if (index == 1)
			DRM_MMP_MARK(dsi_lpc1, HW_VSYNC_ON_CONFIG, 0);

		drm_trace_tag_value_byid("lpc_hwvsync_off_", 1, index);
		DDPINFO("%s,OFF[%d]inten:0x%x,lpc_te_con0_val:0x%x\n", __func__, index, inten, lpc_te_con0_val);
	}

	return 0;
}
bool mtk_dsi_lpc_update_fake_te_info(struct mtk_dsi_lpc *lpc, struct mtk_panel_params *params,
	unsigned int *lpc_te_con0_val, unsigned long *dsi_lpc_fake_te_prd, int index);
bool mtk_dsi_lpc_update_fake_te_info(struct mtk_dsi_lpc *lpc, struct mtk_panel_params *params,
	unsigned int *lpc_te_con0_val, unsigned long *dsi_lpc_fake_te_prd, int index)
{
	unsigned int real_te_duration = 0;
	unsigned int skip_vblank = 0;
	int te_type = 0;
	bool lpc_reset = false;

	if (params->real_te_duration == 0 || params->skip_vblank == 0) {
		DDPPR_ERR("%s[%d][panel_params error]te_duration:%d->%d,skip_vblank:%d->%d\n", __func__, index,
					params->real_te_duration, real_te_duration, params->skip_vblank, skip_vblank);
		real_te_duration = g_mtk_dsi_lpc[index].real_te_duration;
		skip_vblank = g_mtk_dsi_lpc[index].skip_vblank;
	} else {
		real_te_duration = params->real_te_duration;
		skip_vblank = params->skip_vblank;
	}

	/*
	 * enable mte and fake te when te_duration <= te_limit,
	 * due to LPC_FAKE_TE_PRD REG_FLD_MSB_LSB(17, 0) limit.
	 * real_te_duration (us), FAKE_TE_PRD (26M clock cycle)
	 */
	if (lpc->data->te_limit) {
		if (real_te_duration <= lpc->data->te_limit) {
			*dsi_lpc_fake_te_prd = real_te_duration * 26;
			te_type = DSI_MULTI_TE;
		} else {
			*dsi_lpc_fake_te_prd = 0;
			te_type = DSI_FIXED_TE;
		}

	} else {
		*dsi_lpc_fake_te_prd = real_te_duration * 26;
		te_type = DSI_MULTI_TE;
	}

	if (skip_vblank == 0)
		skip_vblank = 1;
	*lpc_te_con0_val = (skip_vblank << 8) | te_type;

	if (te_type == DSI_MULTI_TE)
		lpc_reset = true;

	g_mtk_dsi_lpc[index].skip_vblank = skip_vblank;
	g_mtk_dsi_lpc[index].real_te_duration = real_te_duration;
	g_mtk_dsi_lpc[index].te_type = te_type;

	return lpc_reset;
}
void mtk_dsi_lpc_update_panel_params(struct mtk_drm_crtc *mtk_crtc,
	struct mtk_ddp_comp *comp, struct cmdq_pkt *cmdq_handle,
	struct mtk_panel_params *params, int index);
void mtk_dsi_lpc_update_panel_params(struct mtk_drm_crtc *mtk_crtc,
	struct mtk_ddp_comp *comp, struct cmdq_pkt *cmdq_handle,
	struct mtk_panel_params *params, int index)
{
	struct mtk_dsi_lpc *lpc = comp_to_dsi_lpc(comp);
	unsigned int lpc_te_con0_val = 0;
	unsigned long dsi_lpc_fake_te_prd = 0;
	unsigned int real_te_duration = 0;
	unsigned int skip_vblank = 0;
	unsigned int te_type = 0;
	int reg_val = 0;
	bool lpc_reset = false;
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;

	if (!params) {
		DDPPR_ERR("%s params error\n", __func__);
		return;
	}

	if (cmdq_handle) {
		skip_vblank = params->skip_vblank;
		real_te_duration = params->real_te_duration;
	} else {
		skip_vblank = params->cur_skip_vblank;
		real_te_duration = params->cur_te_duration;
	}
	lpc_reset = mtk_dsi_lpc_update_fake_te_info(lpc, params, &lpc_te_con0_val, &dsi_lpc_fake_te_prd, index);


	if (!mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_CMD_PRE_SOF)) {
		if (cmdq_handle)
			cmdq_pkt_write(cmdq_handle, comp->cmdq_base,
				comp->regs_pa+ DSI_LPC_TE_CON0(index),
				lpc_te_con0_val | DSI_LPC_HW_VSYNC_ON , ~0);
		else
			writel(lpc_te_con0_val | DSI_LPC_HW_VSYNC_ON, comp->regs + DSI_LPC_TE_CON0(index));
	}

	if (lpc_reset) {
		if (cmdq_handle) {
			reg_val = DSI_LPC_UNIT_EN;

			cmdq_pkt_write(cmdq_handle, comp->cmdq_base,
				comp->regs_pa+ DSI_LPC_TE_CON1(index), dsi_lpc_fake_te_prd, ~0);

			reg_val |= DSI_LPC_UNIT_REST;
			cmdq_pkt_write(cmdq_handle, comp->cmdq_base,
				comp->regs_pa+ DSI_LPC_CONFIG(index), reg_val, ~0);

			reg_val &= ~DSI_LPC_UNIT_REST;
			cmdq_pkt_write(cmdq_handle, comp->cmdq_base,
				comp->regs_pa+ DSI_LPC_CONFIG(index), reg_val, ~0);
		} else {
			reg_val = DSI_LPC_UNIT_EN;

			writel(dsi_lpc_fake_te_prd, comp->regs+ DSI_LPC_TE_CON1(index));

			reg_val |= DSI_LPC_UNIT_REST;
			writel(reg_val , comp->regs + DSI_LPC_CONFIG(index));

			reg_val &= ~DSI_LPC_UNIT_REST;
			writel(reg_val , comp->regs + DSI_LPC_CONFIG(index));
		}
	}

	DDPINFO("%s,[%d]reg_val:0x%x,lpc_te_con0_val:0x%x,real_te_duration:%d,cmdq:%p,reset:%d\n", __func__, reg_val,
		index, lpc_te_con0_val, real_te_duration, cmdq_handle, lpc_reset);
	if (index == 0)
		DRM_MMP_MARK(dsi_lpc0, lpc_te_con0_val,real_te_duration);
	else if (index == 1)
		DRM_MMP_MARK(dsi_lpc1, lpc_te_con0_val,real_te_duration);
	drm_trace_tag_value_byid("lpc_te_con0_val_", lpc_te_con0_val, index);
	drm_trace_tag_value_byid("lpc_real_te_duration_", real_te_duration, index);
}
void mtk_dsi_lpc_init(struct mtk_drm_private *priv, struct mtk_drm_crtc *mtk_crtc);
void mtk_dsi_lpc_init(struct mtk_drm_private *priv, struct mtk_drm_crtc *mtk_crtc)
{
	struct drm_crtc *crtc = NULL;
	struct mtk_ddp_comp *comp = NULL;
	struct mtk_panel_params *params = NULL;
	int index = -1, i = 0;

	if (!priv || !mtk_crtc) {
		DDPPR_ERR("%s: find priv or mtk_crtc fail\n", __func__);
		return;
	}

	crtc = &mtk_crtc->base;
	if (!crtc) {
		DDPPR_ERR("%s: find drm_crtc fail\n", __func__);
		return;
	}

	if (!mtk_crtc->lpc_info)
		mtk_crtc->lpc_info = kzalloc(sizeof(struct mkt_lpc_info), GFP_KERNEL);

	if (!mtk_crtc->lpc_info) {
		DDPPR_ERR("%s: lpc_info allocate memory fail\n", __func__);
		return;
	}

	if (!mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_DSI_LPC_EN))
		return;

	if (!priv->data->support_lpc)
		return;

	if (!mtk_drm_lcm_is_connect(mtk_crtc))
		return;

	comp = mtk_ddp_comp_request_output_lpc(mtk_crtc);
	if (comp) {
		if (mtk_crtc->is_frame_trigger_mode) {
			index = mtk_dsi_lpc_unit(mtk_crtc);

			if (!LPC_IS_VALID(index))
				return;

			mtk_crtc->lpc_info->lpc_enable = true;
			mtk_crtc->lpc_info->lpc_unit = index;
			g_mtk_dsi_lpc[index].mtk_crtc = mtk_crtc;
			mtk_set_dsi_lpc_en(comp, true, index);
			DDPMSG("%s,index:%d,crtc_idx:%d\n", __func__, index, drm_crtc_index(&mtk_crtc->base));
		}
	}
}
void mtk_dsi_lpc_init_config(struct drm_crtc *crtc, struct mtk_ddp_comp *comp, int index);
void mtk_dsi_lpc_init_config(struct drm_crtc *crtc, struct mtk_ddp_comp *comp, int index)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	struct mtk_panel_params *params = mtk_drm_get_lcm_ext_params(crtc);
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;
	struct mtk_dsi_lpc *lpc = comp_to_dsi_lpc(comp);
	unsigned int dsi_lpc_te_con = 0;
	unsigned long dsi_lpc_fake_te_prd = 0;
	bool te_en = false;

	writel(true, comp->regs + DSI_LPC_EN);

	if (!params)
		mtk_set_dsi_lpc_en(&lpc->ddp_comp, false, index);

	drm_trace_tag_start_byid("lpc_init_config_", index);

	if (g_mtk_dsi_lpc[index].lpc_en) {
		mtk_dsi_lpc_update_fake_te_info(lpc, params,
			&dsi_lpc_te_con, &dsi_lpc_fake_te_prd, index);

		writel(dsi_lpc_fake_te_prd, comp->regs + DSI_LPC_TE_CON1(index));
		writel(dsi_lpc_te_con, comp->regs+ DSI_LPC_TE_CON0(index));
		// set dsi(index)_TE
		writel(g_mtk_dsi_lpc[index].te_index, comp->regs+ DSI_LPC_GPI(index));

		DDPINFO("%s,[%d][te_index:%d]dsi_lpc_te_con:0x%x,fake_te_prd:%lu\n", __func__, index,
			g_mtk_dsi_lpc[index].te_index, dsi_lpc_te_con, dsi_lpc_fake_te_prd);

		te_en = g_mtk_dsi_lpc[index].te_irq_en | mtk_drm_helper_get_opt(priv->helper_opt,
			MTK_DRM_OPT_HRT_DEBUG);
		mtk_dsi_lpc_te_irq_en(comp, te_en, mtk_crtc, index, 0);
	}
	writel(g_mtk_dsi_lpc[index].lpc_en, comp->regs + DSI_LPC_CONFIG(index));

	if (lpc->data->dpc_te_by_lpc)
		mtk_vidle_dsi_pll_set(0);

	drm_trace_tag_end_byid("lpc_init_config_", index);
}
static int mtk_dsi_lpc_io_cmd(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle,
			  enum mtk_ddp_io_cmd cmd, void *params)
{
	if (!comp) {
		DDPPR_ERR("%s:error,comp=NULL!\n", __func__);
		return -INVALID;
	}
	if(mtk_ddp_comp_get_type(comp->id) != MTK_DSI_LPC) {
		DDPPR_ERR("%s:error,comp=%s,return!\n", __func__, mtk_dump_comp_str(comp));
		return -INVALID;
	}
	if (!(comp->mtk_crtc && comp->mtk_crtc->base.dev)) {
		DDPPR_ERR("%s,%s,%u error,invalid CRTC or device\n",
			__func__, mtk_dump_comp_str(comp), cmd);
		return -INVALID;
	}

	switch(cmd) {
	case DSI_LPC_STOP_UNIT:
	{
		unsigned int index = (unsigned int *)params;

		if (!LPC_IS_VALID(index))
			return -INVALID;

		mtk_dsi_lpc_stop_unit(comp, index);
	}
		break;
	case DSI_LPC_INIT_CONFIG:
	{
		unsigned int index = (unsigned int *)params;
		struct mtk_drm_crtc *mtk_crtc = NULL;
		struct drm_crtc *crtc = NULL;

		if (!LPC_IS_VALID(index))
			return -INVALID;

		mtk_crtc = g_mtk_dsi_lpc[index].mtk_crtc;
		crtc = &mtk_crtc->base;

		if (crtc)
			mtk_dsi_lpc_init_config(crtc, comp, index);
	}
		break;
	case DSI_LPC_INT_MIPI_ERR:
	{
		unsigned int index = (unsigned int *)params;

		if (!LPC_IS_VALID(index))
			return -INVALID;

		mtk_dsi_lpc_mipi_err_irq_enable(handle, comp, true, index);
	}
		break;
	default:
		break;
	}

	return 0;
}
static const struct mtk_ddp_comp_funcs mtk_dsi_lpc_funcs = {
	//.start = mtk_dsi_lpc_start,
	//.stop = mtk_dsi_lpc_stop,
	//.config = mtk_dsi_lpc_config,
	.io_cmd = mtk_dsi_lpc_io_cmd,
};
static int mtk_dsi_lpc_bind(struct device *dev, struct device *master,
			     void *data)
{
	struct mtk_dsi_lpc *priv = dev_get_drvdata(dev);
	struct drm_device *drm_dev = data;
	int ret;

	DDPFUNC("+");
	ret = mtk_ddp_comp_register(drm_dev, &priv->ddp_comp);
	if (ret < 0) {
		dev_err(dev, "Failed to register component %s: %d\n",
			dev->of_node->full_name, ret);
		return ret;
	}
	DDPFUNC("-");
	return 0;
}
static void mtk_dsi_lpc_unbind(struct device *dev, struct device *master,
				void *data)
{
	struct mtk_dsi_lpc  *priv = dev_get_drvdata(dev);
	struct drm_device *drm_dev = data;

	mtk_ddp_comp_unregister(drm_dev, &priv->ddp_comp);
}
static const struct component_ops mtk_dsi_lpc_component_ops = {
	.bind = mtk_dsi_lpc_bind, .unbind = mtk_dsi_lpc_unbind,
};

struct mipi_error_tasklet_data {
	struct tasklet_struct tasklet;
	struct mtk_ddp_comp *comp;
	int index;
	int status;
};
struct mipi_error_tasklet_data mipi_error_t_data;

static void lpc_mipi_error_tasklet_func(struct tasklet_struct *t)
{
	struct mipi_error_tasklet_data *data =
		container_of(t, struct mipi_error_tasklet_data, tasklet);

	if (data && data->comp)
		DDPPR_ERR("DSI LPC DDIC ERROR:%d\n", data->index);
}


int mtk_lpc_check_vblank_cnt(struct mtk_drm_crtc *mtk_crtc, unsigned int index);
int mtk_lpc_check_vblank_cnt(struct mtk_drm_crtc *mtk_crtc, unsigned int index)
{
	unsigned int last_pf = 0, time_between_te_pf_us = 0;
	unsigned int crtc_idx;
	struct drm_crtc *crtc = NULL;
	struct mtk_drm_private *priv = NULL;
	ktime_t last_present_ts = 0;

	priv = mtk_crtc->base.dev->dev_private;
	crtc = &mtk_crtc->base;
	if (!priv || !crtc) {
		DDPPR_ERR("%s priv or crtc is NULL\n", __func__);
		return -1;
	}
	crtc_idx = drm_crtc_index(crtc);

	last_present_ts = priv->crtc_last_present_ts[crtc_idx];
	priv->crtc_last_present_ts[crtc_idx] = 0;
	if (last_present_ts == 0)
		return -1;
	//pf_time was updated at dsi irq
	if(g_mtk_dsi_lpc[index].pf_time < last_present_ts) {
		DDPPR_ERR("%s pf_time should not be earlier than present_ts\n", __func__);
		return -1;
	}

	//last_pf: distance from current TE to last pf. unit is number of little TE
	//g_mtk_dsi_lpc[index].pf_time: last dsi irq time (nano s) TE
	//last_present_ts: last release present fence time (nano s)
	//g_mtk_dsi_lpc[index].real_te_duration: (micro s)
	if (g_mtk_dsi_lpc[index].pf_time > last_present_ts)
		time_between_te_pf_us =
				((g_mtk_dsi_lpc[index].pf_time - last_present_ts) / 1000);
	else
		time_between_te_pf_us =
				((last_present_ts - g_mtk_dsi_lpc[index].pf_time) / 1000);

	last_pf = DIV_ROUND_CLOSEST_ULL(time_between_te_pf_us,
		g_mtk_dsi_lpc[index].real_te_duration) % g_mtk_dsi_lpc[index].skip_vblank;

	if (g_mtk_dsi_lpc[index].hwvsync_en == 1)
		drm_trace_tag_value("hwvsync_en", last_pf);

	//change counter
	if (last_pf != g_mtk_dsi_lpc[index].cnt % g_mtk_dsi_lpc[index].skip_vblank) {
		DDPINFO("%s re-sync skip_vblank_cnt: %d -> %d, skip_vlnk %d\n", __func__,
			g_mtk_dsi_lpc[index].cnt%g_mtk_dsi_lpc[index].skip_vblank, last_pf,
			g_mtk_dsi_lpc[index].skip_vblank);
		DDPINFO("[%s] dsi %d, %d, %lld, %lld, %d\n", __func__,
			g_mtk_dsi_lpc[index].cnt, last_pf, g_mtk_dsi_lpc[index].pf_time,
			last_present_ts, g_mtk_dsi_lpc[index].real_te_duration);
		drm_trace_tag_value("re-sync_skip_vblank_cnt", last_pf);
		g_mtk_dsi_lpc[index].cnt = last_pf;
		return 0;
	}
	return 1;
}

static irqreturn_t mtk_dsi_lpc_irq_handler(int irq, void *dev_id)
{
	struct mtk_ddp_comp *comp = NULL;
	struct mtk_drm_crtc *mtk_crtc = NULL;
	struct mtk_dsi_lpc_irq_info *irq_info = dev_id;
	struct mtk_dsi_lpc *dsi_lpc = irq_info->dsi_lpc;
	int index = irq_info->lpc_unit;
	unsigned int status = 0;
	unsigned int lpc_inten = 0;
	unsigned int ret = 0;

	irq_log_store();//for debug irq long

	if (!LPC_IS_VALID(index)) {
		DDPPR_ERR("%s,irq index error\n", __func__);
		return IRQ_HANDLED;
	}
	if (!g_mtk_dsi_lpc[index].lpc_en) {
		DDPPR_ERR("%s,[%d]disable error\n", __func__, index);
		return IRQ_HANDLED;
	}

	comp = &dsi_lpc->ddp_comp;
	if (IS_ERR_OR_NULL(comp))
		return IRQ_NONE;

	if (mtk_drm_top_clk_isr_get(comp) == false) {
		drm_trace_tag_value_byid("lpc_irq_handler error 1_", 1, index);
		DDPIRQ("%s, top clk off\n", __func__);
		return IRQ_NONE;
	}

	irq_log_store();//for debug irq long

	mtk_crtc = g_mtk_dsi_lpc[index].mtk_crtc;
	if (!mtk_crtc) {
		drm_trace_tag_value_byid("lpc_irq_handler error 2_", 1, index);
		DDPPR_ERR("%s mtk_crtc is NULL\n", __func__);
		ret = IRQ_NONE;
		goto out;
	}

	if (!mtk_crtc->base.dev) {
		drm_trace_tag_value_byid("lpc_irq_handler error 3_", 1, index);
		DDPPR_ERR("%s mtk_crtc->base.dev is NULL\n", __func__);
		ret = IRQ_NONE;
		goto out;
	}

	status = readl(comp->regs + DSI_LPC_INSTA(index));
	if (!status) {
		ret = IRQ_NONE;
		goto out;
	}

	irq_log_store();//for debug irq long

	if (status) {
		writel(~status, comp->regs + DSI_LPC_INSTA(index));

		if (status & EVENT_TE_INT) {
			unsigned long event_te_ts_diff = 0;
			unsigned long long te_ts = 0;

			mtk_dsi_lpc_event_te_ts(&event_te_ts_diff, comp, index);
			event_te_ts_diff /= 1000;

			if (index == 0)
				DRM_MMP_MARK(dsi_lpc0_te, status, event_te_ts_diff);
			else if (index == 1)
				DRM_MMP_MARK(dsi_lpc1_te, status, event_te_ts_diff);

			drm_trace_tag_value_byid("lpc_te_irq_", 1, index);
			drm_trace_tag_value_byid("lpc_te_diff_", event_te_ts_diff, index);

			if (mtk_crtc->is_frame_trigger_mode &&
				g_mtk_dsi_lpc[index].skip_vblank) {
				mtk_dsi_lpc_te_ts(&te_ts, mtk_crtc, comp, index);
				g_mtk_dsi_lpc[index].pf_time = (ktime_t)te_ts;

				//force TE counter resync when enable vblank
				if (g_mtk_dsi_lpc[index].hwvsync_en == 1) {
					mtk_lpc_check_vblank_cnt(mtk_crtc, index);
					g_mtk_dsi_lpc[index].hwvsync_en = 0;
				}

				if (g_mtk_dsi_lpc[index].cnt %
					g_mtk_dsi_lpc[index].skip_vblank == 0
					&& mtk_crtc->vblank_en && mtk_crtc->hwvsync_en) {
					//send hwvsync to sf
					mtk_crtc_vblank_irq_for_lpc_resync(
						g_mtk_dsi_lpc[index].mtk_crtc, te_ts);
					g_mtk_dsi_lpc[index].cnt = 0;

					if (index == 0)
						DRM_MMP_MARK(dsi_lpc0, RESYNC_IRQ, status);
					else if (index == 1)
						DRM_MMP_MARK(dsi_lpc1, RESYNC_IRQ, status);
					drm_trace_tag_value_byid("lpc_resync_te_irq_", 1, index);
				} else if (g_mtk_dsi_lpc[index].cnt %
					g_mtk_dsi_lpc[index].skip_vblank == 0) {
					//checking if current TE is not aligned with PF
					g_mtk_dsi_lpc[index].cnt =
					(mtk_lpc_check_vblank_cnt(mtk_crtc, index)
					!= 0) ? 0 : g_mtk_dsi_lpc[index].cnt;
				}
				g_mtk_dsi_lpc[index].cnt++;
			}
		}

		irq_log_store();//for debug irq long

		if (status & REPORTED_RESYNC_INT) {
			unsigned long long ts = 0;

			mtk_dsi_lpc_resync_ts(&ts,mtk_crtc, comp, index);
			irq_log_store();//for debug irq long
			mtk_crtc_vblank_irq_for_lpc_resync(g_mtk_dsi_lpc[index].mtk_crtc, ts);
			irq_log_store();//for debug irq long

			if (index == 0)
				DRM_MMP_MARK(dsi_lpc0, RESYNC_IRQ, status);
			else if (index == 1)
				DRM_MMP_MARK(dsi_lpc1, RESYNC_IRQ, status);
			drm_trace_tag_value_byid("lpc_resync_irq_", 1, index);
		}

		irq_log_store();//for debug irq long

		if (status & MIPI_ERROR_FLAG_INT) {
			mipi_error_t_data.comp = comp;
			mipi_error_t_data.index = index;
			mipi_error_t_data.status = status;
			tasklet_schedule(&mipi_error_t_data.tasklet);
			irq_log_store();//for debug irq long
			if (index == 0)
				DRM_MMP_MARK(dsi_lpc0, status, 0xFFFF);
			else if (index == 1)
				DRM_MMP_MARK(dsi_lpc1, status, 0xFFFF);
			irq_log_store();//for debug irq long
			drm_trace_tag_value_byid("lpc_ddic_error_irq_", 1, index);

			irq_log_store();//for debug irq long

			/* As a large number of interrupts can cause HWT */
			/* Only monitor once ddic error until next enable */
			lpc_inten = readl(comp->regs + DSI_LPC_INTEN(index));
			irq_log_store();//for debug irq long
			if (!lpc_inten) {
				drm_trace_tag_value_byid("lpc_irq_handler error 6_", 1, index);
				ret = IRQ_NONE;
				goto out;
			}
			irq_log_store();//for debug irq long
			lpc_inten &= (0xFFFFFFFF & (~MIPI_ERROR_FLAG_INT_EN));
			writel(lpc_inten, comp->regs + DSI_LPC_INTEN(index));
		}

		irq_log_store();//for debug irq long
	}

	ret = IRQ_HANDLED;
out:
	mtk_drm_top_clk_isr_put(comp);

	irq_log_store();//for debug irq long

	return ret;
}

static int mtk_dsi_lpc_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mtk_dsi_lpc *dsi_lpc;
	const struct mtk_dsi_lpc_data *lpc_data;
	enum mtk_ddp_comp_id comp_id;
	int i, irq, ret, num_irqs;
	struct mtk_dsi_lpc_irq_info *irq_info;

	dsi_lpc = devm_kzalloc(dev, sizeof(*dsi_lpc), GFP_KERNEL);
	if (!dsi_lpc)
		return -ENOMEM;

	comp_id = mtk_ddp_comp_get_id(dev->of_node, MTK_DSI_LPC);
	if ((int)comp_id < 0) {
		dev_err(dev, "Failed to identify by alias: %d\n", comp_id);
		return comp_id;
	}

	lpc_data = (const struct mtk_dsi_lpc_data *)of_device_get_match_data(dev);
	ret = mtk_ddp_comp_init(dev, dev->of_node, &dsi_lpc->ddp_comp, comp_id,
				&mtk_dsi_lpc_funcs);
	if (ret) {
		dev_err(dev, "Failed to initialize component: %d\n", ret);
		return ret;
	}
	dsi_lpc->data = lpc_data;

	platform_set_drvdata(pdev, dsi_lpc);

	DDPMSG("%s DSI_INTSTA[%08x] DSI_INTEN[%08x]",
		__func__, readl(dsi_lpc->ddp_comp.regs + DSI_LPC_INTEN(0)),
		readl(dsi_lpc->ddp_comp.regs + DSI_LPC_INSTA(0)));

	writel(0, dsi_lpc->ddp_comp.regs + DSI_LPC_INTEN(0));
	writel(0, dsi_lpc->ddp_comp.regs + DSI_LPC_INSTA(0));

	num_irqs = platform_irq_count(pdev);
	DDPFUNC("+,num_irqs:%d\n", num_irqs);
	if (num_irqs) {
		irq_info = devm_kcalloc(dev, num_irqs, sizeof(struct mtk_dsi_lpc_irq_info), GFP_KERNEL);
		if (!irq_info)
			return -ENOMEM;

		for (i = 0; i < num_irqs; i++) {
			if (num_irqs >= LPC_MAX_UNIT)
				break;

			irq = platform_get_irq(pdev, i);
			if (irq < 0) {
				DDPAEE("%s:%d,Failed to platform_get_irq:%d\n", __func__, __LINE__, irq);
				continue;
			}
			irq_info[i].irq_idx = irq;
			irq_info[i].lpc_unit = i;
			irq_info[i].dsi_lpc = dsi_lpc;

			ret = devm_request_irq(dev, irq, mtk_dsi_lpc_irq_handler,
					   IRQF_TRIGGER_NONE | IRQF_SHARED, dev_name(dev), &irq_info[i]);
			if (ret < 0) {
				DDPAEE("%s:%d,Failed to devm_request_irq:%d\n", __func__, __LINE__,
					irq);
				disable_irq(irq);
				continue;
			}
		}
	}

	/* init tasklet for LPC mipi error irq handler */
	tasklet_setup(&mipi_error_t_data.tasklet, lpc_mipi_error_tasklet_func);

	mtk_ddp_comp_pm_enable(&dsi_lpc->ddp_comp);

	ret = component_add(dev, &mtk_dsi_lpc_component_ops);
	if (ret != 0) {
		dev_err(dev, "Failed to add component: %d\n", ret);
		mtk_ddp_comp_pm_disable(&dsi_lpc->ddp_comp);
	}
	set_pl_kernel_offset();
	DDPFUNC("-");
	DDPMSG("%s- %d\n", __func__, comp_id);

	return ret;
}
static void mtk_dsi_lpc_remove(struct platform_device *pdev)
{
	struct mtk_dsi_lpc *priv = dev_get_drvdata(&pdev->dev);

	tasklet_kill(&mipi_error_t_data.tasklet);
	component_del(&pdev->dev, &mtk_dsi_lpc_component_ops);
	DDPMSG("%s-\n", __func__);
	mtk_ddp_comp_pm_disable(&priv->ddp_comp);
}
static const struct of_device_id mtk_dsi_lpc_driver_dt_match[] = {
	{.compatible = "mediatek,mt6993-dsi-lpc",
		.data = (void *)&lpc_data_mt6993,},
	{.compatible = "mediatek,mt6995-dsi-lpc",
		.data = (void *)&lpc_data_mt6995,},
	{},
};
MODULE_DEVICE_TABLE(of, mtk_dsi_lpc_driver_dt_match);

struct platform_driver mtk_dsi_lpc_driver = {
	.probe = mtk_dsi_lpc_probe,
	.remove = mtk_dsi_lpc_remove,
	.driver = {
			.name = "mediatek-dsi-lpc",
			.owner = THIS_MODULE,
			.of_match_table = mtk_dsi_lpc_driver_dt_match,
		},
};
