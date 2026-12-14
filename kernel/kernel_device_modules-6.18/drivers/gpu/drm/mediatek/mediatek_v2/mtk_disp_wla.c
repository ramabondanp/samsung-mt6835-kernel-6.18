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
#include "mtk_drm_mmp.h"
#include "mtk_drm_drv.h"
#include "mtk_disp_wla.h"


/* ===== DISP_WLA Register and Bit Field Definitions Start ===== */
#define DISP_WLA_EN	0x000
	#define SMI_GCE_BUSY_EN				BIT(20)
	#define SMI_SUBCOMM_BUSY_EN			REG_FLD_MSB_LSB(19, 16)
	#define DX6_WLA_DMA_ALL_ACK_TIE1	BIT(9)
	#define DX6_WLA_DMA_ACK_TIE1		BIT(8)
	#define DX5_WLA_EN					BIT(4)
	#define WLA_EN						BIT(0)

#define DISP_WLA_RESET	0x004
	#define WLA_RESET	BIT(0)

#define DISP_WLA_INTEN	0x008
	#define INTEN_DDREN_REQ_RISE		BIT(31)
	#define INTEN_DDREN_REQ_FALL		BIT(30)
	#define INTEN_DDREN_URG_RISE		BIT(29)
	#define INTEN_DDREN_URG_FALL		BIT(28)
	#define INTEN_DDREN_ACK_RISE		BIT(27)
	#define INTEN_DDREN_ACK_FALL		BIT(26)
	#define INTEN_DDREN_ALL_ACK_RISE	BIT(25)
	#define INTEN_DDREN_ALL_ACK_FALL	BIT(24)
	#define INTEN_SUBCOMM_RELEASE_RDY_0_RISE	BIT(23)
	#define INTEN_SUBCOMM_RELEASE_RDY_0_FALL	BIT(22)
	#define INTEN_SUBCOMM_RELEASE_RDY_1_RISE	BIT(21)
	#define INTEN_SUBCOMM_RELEASE_RDY_1_FALL	BIT(20)
	#define INTEN_SUBCOMM_RELEASE_RDY_2_RISE	BIT(19)
	#define INTEN_SUBCOMM_RELEASE_RDY_2_FALL	BIT(18)
	#define INTEN_SUBCOMM_RELEASE_RDY_3_RISE	BIT(17)
	#define INTEN_SUBCOMM_RELEASE_RDY_3_FALL	BIT(16)
	#define INTEN_SLPPROT_EN_RISE		BIT(15)
	#define INTEN_SLPPROT_EN_FALL		BIT(14)
	#define INTEN_HRT_FIFO_RISE			BIT(13)
	#define INTEN_HRT_FIFO_FALL			BIT(12)
	#define INTEN_ADL_AUL_URG_RISE		BIT(11)
	#define INTEN_ADL_AUL_URG_FALL		BIT(10)
	#define INTEN_GCE_BWM_URG_RISE		BIT(9)
	#define INTEN_GCE_BWM_URG_FALL		BIT(8)
	#define INTEN_DDREN_VOT				BIT(7)
	#define INTEN_SUBCOMM_RELEASE_WO_ACK		BIT(6)
	#define INTEN_WLA_WO_APSRC			BIT(5)
	#define INTEN_ALLSYS_IDLE_W_SUBCOMM_BUSY	BIT(4)
	#define INTEN_OD_ADL_URG_RISE		BIT(3)
	#define INTEN_OD_ADL_URG_FALL		BIT(2)
	#define INTEN_GCE_RELEASE_RDY_RISE	BIT(1)
	#define INTEN_GCE_RELEASE_RDY_FALL	BIT(0)

#define DISP_WLA_INTSTA	0x00C
	#define INTSTA_DDREN_REQ_RISE		BIT(31)
	#define INTSTA_DDREN_REQ_FALL		BIT(30)
	#define INTSTA_DDREN_URG_RISE		BIT(29)
	#define INTSTA_DDREN_URG_FALL		BIT(28)
	#define INTSTA_DDREN_ACK_RISE		BIT(27)
	#define INTSTA_DDREN_ACK_FALL		BIT(26)
	#define INTSTA_DDREN_ALL_ACK_RISE	BIT(25)
	#define INTSTA_DDREN_ALL_ACK_FALL	BIT(24)
	#define INTSTA_SUBCOMM_RELEASE_RDY_0_RISE	BIT(23)
	#define INTSTA_SUBCOMM_RELEASE_RDY_0_FALL	BIT(22)
	#define INTSTA_SUBCOMM_RELEASE_RDY_1_RISE	BIT(21)
	#define INTSTA_SUBCOMM_RELEASE_RDY_1_FALL	BIT(20)
	#define INTSTA_SUBCOMM_RELEASE_RDY_2_RISE	BIT(19)
	#define INTSTA_SUBCOMM_RELEASE_RDY_2_FALL	BIT(18)
	#define INTSTA_SUBCOMM_RELEASE_RDY_3_RISE	BIT(17)
	#define INTSTA_SUBCOMM_RELEASE_RDY_3_FALL	BIT(16)
	#define INTSTA_SLPPROT_EN_RISE		BIT(15)
	#define INTSTA_SLPPROT_EN_FALL		BIT(14)
	#define INTSTA_HRT_FIFO_RISE		BIT(13)
	#define INTSTA_HRT_FIFO_FALL		BIT(12)
	#define INTSTA_ADL_AUL_URG_RISE		BIT(11)
	#define INTSTA_ADL_AUL_URG_FALL		BIT(10)
	#define INTSTA_GCE_BWM_URG_RISE		BIT(9)
	#define INTSTA_GCE_BWM_URG_FALL		BIT(8)
	#define INTSTA_DDREN_VOT			BIT(7)
	#define INTSTA_SUBCOMM_RELEASE_WO_ACK		BIT(6)
	#define INTSTA_WLA_WO_APSRC			BIT(5)
	#define INTSTA_ALLSYS_IDLE_W_SUBCOMM_BUSY	BIT(4)
	#define INTSTA_OD_ADL_URG_RISE		BIT(3)
	#define INTSTA_OD_ADL_URG_FALL		BIT(2)
	#define INTSTA_GCE_RELEASE_RDY_RISE	BIT(1)
	#define INTSTA_GCE_RELEASE_RDY_FALL	BIT(0)

#define DISP_WLA_CFG	0x010
	#define ELA_DDREN_ACK_TIEH				BIT(16)
	#define MML_PREFETCH_FOLLOW_DDRSRC_REQ	BIT(13)
	#define DDREN_MML_PREFETCH_EN			BIT(12)
	#define DISP_PREFETCH_FOLLOW_DDRSRC_REQ	BIT(9)
	#define DDREN_DISP_PREFETCH_EN			BIT(8)
	#define URG_FOLLOW_REQ					BIT(5)
	#define URG_CHECK_REQ_PENDING			BIT(4)
	#define WLA_WO_DDRSRC_ACK				BIT(1)
	#define REQ_FOLLOW_SUBSYS				BIT(0)

#define DISP_WLA_HRT_SRC_CFG	0x014
	#define ELA_URG_EN		BIT(24)
	#define OD_ADL_URG_EN	BIT(20)
	#define BWM_URG_EN		BIT(16)
	#define AUL_URG_EN		REG_FLD_MSB_LSB(13, 12)
	#define ADL_URG_EN		REG_FLD_MSB_LSB(11, 8)
	#define GCE_URG_EN		BIT(4)
	#define HRT_FIFO_URG_EN	BIT(0)

#define DISP_WLA_SUBSYS_MODE_CFG	0x018
	#define FOLLOW_SUBSYS_MML2_ADL_EN		BIT(27)
	#define FOLLOW_SUBSYS_MML1_ADL_EN		BIT(26)
	#define FOLLOW_SUBSYS_DISP0B_ADL_EN		BIT(25)
	#define FOLLOW_SUBSYS_DISP0A_ADL_EN		BIT(24)
	#define FOLLOW_SUBSYS_MML1_AUL_EN		BIT(21)
	#define FOLLOW_SUBSYS_DISP1A_AUL_EN		BIT(20)
	#define FOLLOW_SUBSYS_MISC_EN	REG_FLD_MSB_LSB(17, 16)
	#define FOLLOW_SUBSYS_MML_EN	REG_FLD_MSB_LSB(13, 12)
	#define FOLLOW_SUBSYS_OVL_EN	REG_FLD_MSB_LSB(9, 8)
	#define FOLLOW_SUBSYS_DISP0_EN	REG_FLD_MSB_LSB(5, 4)
	#define FOLLOW_SUBSYS_DISP1_EN	REG_FLD_MSB_LSB(1, 0)

#define DISP_WLA_TIMER_CFG	0x01C
	#define TIME_RF2R	REG_FLD_MSB_LSB(23, 16)
	#define TIME_U2U	REG_FLD_MSB_LSB(15, 8)
	#define TIME_V2V	REG_FLD_MSB_LSB(7, 0)

#define DISP_WLA_SW_CTRL_CFG	0x020
	#define SLPPROT_EN_SW_CTRL	BIT(28)
	#define SLPPROT_EN_SW_VALUE	BIT(24)
	#define DDREN_REQ_SW_CTRL	BIT(20)
	#define DDREN_REQ_SW_VALUE	BIT(16)
	#define DDREN_URG_SW_CTRL	BIT(12)
	#define DDREN_URG_SW_VALUE	BIT(8)
	#define DDREN_VOT_SW_CTRL	BIT(4)
	#define DDREN_VOT_SW_VALUE	REG_FLD_MSB_LSB(1, 0)

#define DISP_WLA_IRQ_CFG	0x024
	#define MML2_ADL_URG_INT_SEL	BIT(9)
	#define MML1_ADL_URG_INT_SEL	BIT(8)
	#define DISP0B_ADL_URG_INT_SEL	BIT(7)
	#define DISP0A_ADL_URG_INT_SEL	BIT(6)
	#define MML1_AUL_URG_INT_SEL	BIT(5)
	#define DISP1A_AUL_URG_INT_SEL	BIT(4)
	#define BWM_URG_INT_SEL			BIT(1)
	#define GCE_URG_INT_SEL			BIT(0)

#define DISP_WLA_STA	0x040
	#define AXI_GCE_SLPPROT_EN	BIT(22)
	#define AXI_GCE_SLPPROT_RDY	BIT(21)
	#define SMI_GCE_BUSY		BIT(20)
	#define AXI_SLPPROT_EN		REG_FLD_MSB_LSB(19, 16)
	#define AXI_SLPPROT_RDY		REG_FLD_MSB_LSB(15, 12)
	#define SMI_SUBCOMM_BUSY	REG_FLD_MSB_LSB(11, 8)
	#define DDREN_VOT			REG_FLD_MSB_LSB(5, 4)
	#define DDREN_REQ			BIT(3)
	#define DDREN_URG			BIT(2)
	#define DDREN_ALL_ACK		BIT(1)
	#define DDREN_ACK			BIT(0)

#define DISP_WLA_SSYS_BUSY_STA	0x044
	#define MML1_AUL_BUSY		BIT(25)
	#define DISP1A_AUL_BUSY		BIT(24)
	#define MML2_ADL_BUSY		BIT(23)
	#define MML1_ADL_BUSY		BIT(22)
	#define DISP0B_ADL_BUSY		BIT(21)
	#define DISP0A_ADL_BUSY		BIT(20)
	#define MISC_SUBSYS_BUSY	REG_FLD_MSB_LSB(17, 16)
	#define MML_SUBSYS_BUSY		REG_FLD_MSB_LSB(13, 12)
	#define OVL_SUBSYS_BUSY		REG_FLD_MSB_LSB(9, 8)
	#define DISP0_SUBSYS_BUSY	REG_FLD_MSB_LSB(5, 4)
	#define DISP1_SUBSYS_BUSY	REG_FLD_MSB_LSB(1, 0)

#define DISP_WLA_URG_SRC_STA	0x048
	#define INT_ELA_URG			BIT(10)
	#define INT_OD_ADL_URG		BIT(9)
	#define INT_HRT_FIFO_REQ	BIT(8)
	#define INT_GCE_URG			BIT(7)
	#define INT_BWM_URG			BIT(6)
	#define INT_AUL_URG			REG_FLD_MSB_LSB(5, 4)
	#define INT_ADL_URG			REG_FLD_MSB_LSB(3, 0)

#define DISP_WLA_DBG3	0x04C
#define DISP_WLA_DUMMY	0x064

/* ===== DISP_WLA Register and Bit Field Definitions End ===== */

struct mtk_disp_wla {
	struct mtk_ddp_comp ddp_comp;
	const struct mtk_disp_wla_data *data;
	enum DISP_WLA_MODE ddren_mode;
};

static const char * const wla_ddren_mode_str[] = {
	[WLA_SUBCOMM_MODE] = "SUBCOMM",
	[WLA_SUBSYS_MODE]  = "SUBSYS",
	[WLA_BIF_MODE]     = "BIF",
	[WLA_LEGACY_MODE]  = "LEGACY",
};

static inline struct mtk_disp_wla *comp_to_wla(struct mtk_ddp_comp *comp)
{
	return container_of(comp, struct mtk_disp_wla, ddp_comp);
}

int mtk_disp_wla_analysis(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_wla *disp_wla = comp_to_wla(comp);
	void __iomem *baddr = comp->regs;
	unsigned int val;
	const char *mode_str;

	if (!baddr) {
		DDPDUMP("%s, %s is NULL!\n", __func__, mtk_dump_comp_str(comp));
		return 0;
	}

	if (disp_wla->ddren_mode <= WLA_LEGACY_MODE)
		mode_str = wla_ddren_mode_str[disp_wla->ddren_mode];
	else
		mode_str = "unknown";

	DDPDUMP("== %s ANALYSIS ==\n", mtk_dump_comp_str(comp));
	DDPDUMP("wla ddren mode: %d (%s))\n", disp_wla->ddren_mode, mode_str);

	val = readl(baddr + DISP_WLA_STA);
	DDPDUMP("STATUS: ddren ack:%d, all_ack:%d, urg:%d, req:%d, vote:0x%x\n",
		(val & DDREN_ACK) ? 1 : 0,
		(val & DDREN_ALL_ACK) ? 1 : 0,
		(val & DDREN_URG) ? 1 : 0,
		(val & DDREN_REQ) ? 1 : 0,
		REG_FLD_VAL_GET(DDREN_VOT, val));
	DDPDUMP("STATUS: smi_gce_busy:%d, smi_subcomm_busy:0x%x\n",
		(val & SMI_GCE_BUSY) ? 1 : 0,
		REG_FLD_VAL_GET(SMI_SUBCOMM_BUSY, val));
	DDPDUMP("STATUS: axi_slpprot_en:0x%x, axi_slpprot_rdy:0x%x\n",
		REG_FLD_VAL_GET(AXI_SLPPROT_EN, val),
		REG_FLD_VAL_GET(AXI_SLPPROT_RDY, val));
	DDPDUMP("STATUS: axi_gce_slpprot_en:%d, axi_gce_slpprot_rdy:%d\n",
		(val & AXI_GCE_SLPPROT_EN) ? 1 : 0,
		(val & AXI_GCE_SLPPROT_RDY) ? 1 : 0);


	val = readl(baddr + DISP_WLA_INTSTA);
	DDPDUMP("INTSTA: ddren vote: %d\n", (val & INTSTA_DDREN_VOT) ? 1 : 0);
	DDPDUMP("INTSTA: subcomm release w/o ack: %d\n", (val & INTSTA_SUBCOMM_RELEASE_WO_ACK) ? 1 : 0);
	DDPDUMP("INTSTA: wla w/o apsrc: %d\n", (val & INTSTA_WLA_WO_APSRC) ? 1 : 0);
	DDPDUMP("INTSTA: allsys idle w/ subcomm busy: %d\n", (val & INTSTA_ALLSYS_IDLE_W_SUBCOMM_BUSY) ? 1 : 0);
	DDPDUMP("INTSTA: ddren_req rise/fall: %d/%d, ddren_urg rise/fall: %d/%d\n",
		(val & INTSTA_DDREN_REQ_RISE) ? 1 : 0,
		(val & INTSTA_DDREN_REQ_FALL) ? 1 : 0,
		(val & INTSTA_DDREN_URG_RISE) ? 1 : 0,
		(val & INTSTA_DDREN_URG_FALL) ? 1 : 0);
	DDPDUMP("INTSTA: ddren_ack rise/fall: %d/%d, ddren_all_ack rise/fall: %d/%d\n",
		(val & INTSTA_DDREN_ACK_RISE) ? 1 : 0,
		(val & INTSTA_DDREN_ACK_FALL) ? 1 : 0,
		(val & INTSTA_DDREN_ALL_ACK_RISE) ? 1 : 0,
		(val & INTSTA_DDREN_ALL_ACK_FALL) ? 1 : 0);
	DDPDUMP("INTSTA: subcomm_release_rdy rise/fall: [0]%d/%d, [1]%d/%d, [2]%d/%d, [3]%d/%d\n",
		(val & INTSTA_SUBCOMM_RELEASE_RDY_0_RISE) ? 1 : 0,
		(val & INTSTA_SUBCOMM_RELEASE_RDY_0_FALL) ? 1 : 0,
		(val & INTSTA_SUBCOMM_RELEASE_RDY_1_RISE) ? 1 : 0,
		(val & INTSTA_SUBCOMM_RELEASE_RDY_1_FALL) ? 1 : 0,
		(val & INTSTA_SUBCOMM_RELEASE_RDY_2_RISE) ? 1 : 0,
		(val & INTSTA_SUBCOMM_RELEASE_RDY_2_FALL) ? 1 : 0,
		(val & INTSTA_SUBCOMM_RELEASE_RDY_3_RISE) ? 1 : 0,
		(val & INTSTA_SUBCOMM_RELEASE_RDY_3_FALL) ? 1 : 0);
	DDPDUMP("INTSTA: adl_aul_urg rise/fall: %d/%d, gce_bwm_urg rise/fall: %d/%d\n",
		(val & INTSTA_ADL_AUL_URG_RISE) ? 1 : 0,
		(val & INTSTA_ADL_AUL_URG_FALL) ? 1 : 0,
		(val & INTSTA_GCE_BWM_URG_RISE) ? 1 : 0,
		(val & INTSTA_GCE_BWM_URG_FALL) ? 1 : 0);
	DDPDUMP("INTSTA: od_adl_urg rise/fall: %d/%d, gce_release_rdy rise/fall: %d/%d\n",
		(val & INTSTA_OD_ADL_URG_RISE) ? 1 : 0,
		(val & INTSTA_OD_ADL_URG_FALL) ? 1 : 0,
		(val & INTSTA_GCE_RELEASE_RDY_RISE) ? 1 : 0,
		(val & INTSTA_GCE_RELEASE_RDY_FALL) ? 1 : 0);

	val = readl(baddr + DISP_WLA_SSYS_BUSY_STA);
	DDPDUMP("SSYS_BUSY: mml1_aul:%d, disp1a_aul:%d\n",
		(val & MML1_AUL_BUSY) ? 1 : 0,
		(val & DISP1A_AUL_BUSY) ? 1 : 0);
	DDPDUMP("SSYS_BUSY: mml2_adl:%d, mml1_adl:%d, disp0b_adl:%d, disp0a_adl:%d\n",
		(val & MML2_ADL_BUSY) ? 1 : 0,
		(val & MML1_ADL_BUSY) ? 1 : 0,
		(val & DISP0B_ADL_BUSY) ? 1 : 0,
		(val & DISP0A_ADL_BUSY) ? 1 : 0);
	DDPDUMP("SSYS_BUSY: misc:0x%x, mml:0x%x, ovl:0x%x, disp0:0x%x, disp1:0x%x\n",
		REG_FLD_VAL_GET(MISC_SUBSYS_BUSY, val),
		REG_FLD_VAL_GET(MML_SUBSYS_BUSY, val),
		REG_FLD_VAL_GET(OVL_SUBSYS_BUSY, val),
		REG_FLD_VAL_GET(DISP0_SUBSYS_BUSY, val),
		REG_FLD_VAL_GET(DISP1_SUBSYS_BUSY, val));

	val = readl(baddr + DISP_WLA_URG_SRC_STA);
	DDPDUMP("URG_SRC: ela:%d, od_adl:%d, hrt_fifo:%d, gce:%d, bwm:%d, aul:0x%x, adl:0x%x\n",
		(val & INT_ELA_URG) ? 1 : 0,
		(val & INT_OD_ADL_URG) ? 1 : 0,
		(val & INT_HRT_FIFO_REQ) ? 1 : 0,
		(val & INT_GCE_URG) ? 1 : 0,
		(val & INT_BWM_URG) ? 1 : 0,
		REG_FLD_VAL_GET(INT_AUL_URG, val),
		REG_FLD_VAL_GET(INT_ADL_URG, val));

	return 0;
}

int mtk_disp_wla_dump(struct mtk_ddp_comp *comp)
{
	void __iomem *baddr = comp->regs;

	if (!baddr) {
		DDPDUMP("%s, %s is NULL!\n", __func__, mtk_dump_comp_str(comp));
		return 0;
	}

	if (comp->blank_mode)
		return 0;

	DDPDUMP("== %s REGS:0x%pa ==\n", mtk_dump_comp_str(comp), &comp->regs_pa);
	mtk_serial_dump_reg(baddr, 0x0, 4);
	mtk_serial_dump_reg(baddr, 0x10, 4);
	mtk_serial_dump_reg(baddr, 0x20, 2);
	mtk_serial_dump_reg(baddr, 0x40, 4);
	mtk_serial_dump_reg(baddr, 0x64, 1);

	return 0;
}

static void wla_set_ddren_mode(struct mtk_ddp_comp *comp,
				struct cmdq_pkt *handle, enum DISP_WLA_MODE mode)
{
	struct mtk_disp_wla *disp_wla = comp_to_wla(comp);
	const struct mtk_disp_wla_data *data = disp_wla->data;
	unsigned int cfg_default_val = data->rg_cfg_default_val;
	unsigned int timer_default_val = data->rg_timer_default_val;
	unsigned int swctrl_default_val = data->rg_swctrl_default_val;
	unsigned int val;

	switch (mode) {
	case WLA_SUBCOMM_MODE:
		/*
		 * DDREN_REQ triggered by subcomm release ready.
		 * DDREN_URG triggered by HRT_FIFO / extra module.
		 */
		mtk_ddp_write_relaxed(comp, cfg_default_val, DISP_WLA_CFG, handle);

		// for ddren_urg cool down defeature
		val = timer_default_val & ~REG_FLD_MASK(TIME_U2U);
		mtk_ddp_write_relaxed(comp, val, DISP_WLA_TIMER_CFG, handle);

		mtk_ddp_write_relaxed(comp, swctrl_default_val, DISP_WLA_SW_CTRL_CFG, handle);
		break;

	case WLA_SUBSYS_MODE:
		/*
		 * DDREN_REQ triggered by subsys busy signal.
		 * DDREN_URG triggered by HRT_FIFO / extra module.
		 */
		val = cfg_default_val | REQ_FOLLOW_SUBSYS;
		mtk_ddp_write_relaxed(comp, val, DISP_WLA_CFG, handle);

		// for ddren_urg cool down defeature
		val = timer_default_val & ~REG_FLD_MASK(TIME_U2U);
		mtk_ddp_write_relaxed(comp, val, DISP_WLA_TIMER_CFG, handle);

		mtk_ddp_write_relaxed(comp, swctrl_default_val, DISP_WLA_SW_CTRL_CFG, handle);
		break;

	case WLA_BIF_MODE:
		/*
		 * DDREN_REQ/URG to SW mode w/ force on
		 * Notice: CWB must be disabled & Mutex set correctly.
		 */
		val = cfg_default_val | WLA_WO_DDRSRC_ACK;
		mtk_ddp_write_relaxed(comp, val, DISP_WLA_CFG, handle);

		mtk_ddp_write_relaxed(comp, timer_default_val, DISP_WLA_TIMER_CFG, handle);

		val = (DDREN_REQ_SW_CTRL | DDREN_REQ_SW_VALUE |
		       DDREN_URG_SW_CTRL | DDREN_URG_SW_VALUE);
		mtk_ddp_write_relaxed(comp, val, DISP_WLA_SW_CTRL_CFG, handle);
		break;

	case WLA_LEGACY_MODE:
		/* All ddren sideband from DPC with DX5 mode */
		mtk_ddp_write_relaxed(comp, DX5_WLA_EN, DISP_WLA_EN, handle);
		mtk_ddp_write_relaxed(comp, cfg_default_val, DISP_WLA_CFG, handle);
		mtk_ddp_write_relaxed(comp, timer_default_val, DISP_WLA_TIMER_CFG, handle);
		mtk_ddp_write_relaxed(comp, swctrl_default_val, DISP_WLA_SW_CTRL_CFG, handle);
		break;

	default:
		DDPDBG("%s: unknown mode %d\n", __func__, mode);
		break;
	}

	DDPDBG("%s: mode=%d, EN=0x%08x, CFG=0x%08x, TIMER=0x%08x, SW_CTRL=0x%08x\n",
	       __func__, mode,
		   readl(comp->regs + DISP_WLA_EN),
	       readl(comp->regs + DISP_WLA_CFG),
	       readl(comp->regs + DISP_WLA_TIMER_CFG),
	       readl(comp->regs + DISP_WLA_SW_CTRL_CFG));
}

static int mtk_disp_wla_io_cmd(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle,
			  enum mtk_ddp_io_cmd cmd, void *params)
{
	struct mtk_disp_wla *disp_wla;
	enum DISP_WLA_MODE mode;

	if (!comp) {
		DDPPR_ERR("%s:error,comp=NULL!\n", __func__);
		return -INVALID;
	}
	if (mtk_ddp_comp_get_type(comp->id) != MTK_DISP_WLA) {
		DDPPR_ERR("%s:error,comp=%s,return!\n", __func__, mtk_dump_comp_str(comp));
		return -INVALID;
	}
	if (!(comp->mtk_crtc && comp->mtk_crtc->base.dev)) {
		DDPPR_ERR("%s,%s,%u error,invalid CRTC or device\n",
			__func__, mtk_dump_comp_str(comp), cmd);
		return -INVALID;
	}

	disp_wla = comp_to_wla(comp);

	if (cmd == WLA_SET_DDREN_MODE) {
		if (!params)
			mode = WLA_SUBCOMM_MODE;
		else
			mode = *(enum DISP_WLA_MODE *)params;

		wla_set_ddren_mode(comp, handle, mode);
		disp_wla->ddren_mode = mode;
		DDPINFO("%s: set ddren mode to %d done\n", __func__, mode);
	}

	return 0;
}

static void mtk_disp_wla_prepare(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_wla *disp_wla = comp_to_wla(comp);
	enum DISP_WLA_MODE mode = disp_wla->ddren_mode;

	mtk_ddp_comp_clk_prepare(comp);

	wla_set_ddren_mode(comp, NULL, mode);
}

static void mtk_disp_wla_unprepare(struct mtk_ddp_comp *comp)
{
	mtk_ddp_comp_clk_unprepare(comp);
}

static const struct mtk_ddp_comp_funcs mtk_disp_wla_funcs = {
	.config = NULL,
	.start = NULL,
	.stop = NULL,
	.io_cmd = mtk_disp_wla_io_cmd,
	.prepare = mtk_disp_wla_prepare,
	.unprepare = mtk_disp_wla_unprepare,
};

static int mtk_disp_wla_bind(struct device *dev, struct device *master,
			     void *data)
{
	struct mtk_disp_wla *priv = dev_get_drvdata(dev);
	struct drm_device *drm_dev = data;
	int ret;

	DDPMSG("%s:%d\n", __func__, __LINE__);
	ret = mtk_ddp_comp_register(drm_dev, &priv->ddp_comp);
	if (ret < 0) {
		dev_err(dev, "%s:%d Failed to register component %s: %d\n",
			__func__, __LINE__, dev->of_node->full_name, ret);
		return ret;
	}

	return 0;
}

static void mtk_disp_wla_unbind(struct device *dev, struct device *master,
				void *data)
{
	struct mtk_disp_wla *priv = dev_get_drvdata(dev);
	struct drm_device *drm_dev = data;

	mtk_ddp_comp_unregister(drm_dev, &priv->ddp_comp);
}

static const struct component_ops mtk_disp_wla_component_ops = {
	.bind = mtk_disp_wla_bind, .unbind = mtk_disp_wla_unbind,
};

static int mtk_disp_wla_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mtk_disp_wla *priv;
	enum mtk_ddp_comp_id comp_id;
	int irq, num_irqs;
	int ret, len;
	const __be32 *ranges = NULL;

	DDPMSG("%s+\n", __func__);
	priv = devm_kzalloc(dev, sizeof(*priv), GFP_KERNEL);
	if (!priv)
		return -ENOMEM;


	comp_id = mtk_ddp_comp_get_id(dev->of_node, MTK_DISP_WLA);
	if ((int)comp_id < 0) {
		dev_err(dev, "Failed to identify by alias: %d\n", comp_id);
		return comp_id;
	}

	DDPMSG("%s comp_id:%d\n", __func__, comp_id);

	ret = mtk_ddp_comp_init(dev, dev->of_node, &priv->ddp_comp, comp_id,
				&mtk_disp_wla_funcs);

	if (ret) {
		dev_err(dev, "Failed to initialize component: %d\n", ret);
		return ret;
	}

	priv->data = of_device_get_match_data(dev);
	priv->ddren_mode = priv->data->ddren_default_mode;

	platform_set_drvdata(pdev, priv);


	ret = component_add(dev, &mtk_disp_wla_component_ops);
	if (ret != 0) {
		dev_err(dev, "Failed to add component: %d\n", ret);
		mtk_ddp_comp_pm_disable(&priv->ddp_comp);
	}

	DDPMSG("%s-\n", __func__);
	return ret;
}

static void mtk_disp_wla_remove(struct platform_device *pdev)
{
	struct mtk_disp_wla *priv = dev_get_drvdata(&pdev->dev);

	component_del(&pdev->dev, &mtk_disp_wla_component_ops);
	DDPMSG("%s-\n", __func__);
	mtk_ddp_comp_pm_disable(&priv->ddp_comp);
}

static const struct mtk_disp_wla_data mt6995_disp_wla_driver_data = {
	.ddren_default_mode = WLA_SUBCOMM_MODE,
	.rg_cfg_default_val = 0x00010000,
	.rg_timer_default_val = 0x00101009,
	.rg_swctrl_default_val = 0x0,
};

static const struct of_device_id mtk_disp_wla_driver_dt_match[] = {
	{.compatible = "mediatek,mt6995-disp-wla",
	 .data = &mt6995_disp_wla_driver_data},
	{},
};
MODULE_DEVICE_TABLE(of, mtk_disp_wla_driver_dt_match);

struct platform_driver mtk_disp_wla_driver = {
	.probe = mtk_disp_wla_probe,
	.remove = mtk_disp_wla_remove,
	.driver = {
			.name = "mediatek-disp-wla",
			.owner = THIS_MODULE,
			.of_match_table = mtk_disp_wla_driver_dt_match,
		},
};
