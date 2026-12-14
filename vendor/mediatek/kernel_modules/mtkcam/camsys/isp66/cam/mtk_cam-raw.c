// SPDX-License-Identifier: GPL-2.0
//
// Copyright (c) 2019 MediaTek Inc.

#include <linux/clk.h>
#include <linux/component.h>
#include <linux/interrupt.h>
#include <linux/iopoll.h>
#include <linux/module.h>
#include <linux/of_platform.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/vmalloc.h>
#include <linux/suspend.h>
#include <linux/sched/clock.h>
#include <linux/rtc.h>

#include <soc/mediatek/smi.h>
#include <soc/mediatek/emi.h>
#include <linux/soc/mediatek/mtk-cmdq-ext.h>

#include "mtk_cam.h"
#include "mtk_cam-debug.h"
#include "mtk_cam-dvfs_qos.h"
#include "mtk_cam-raw.h"
#include "mtk_cam-qof.h"
#include "mtk_cam-qos.h"
#include "mtk_cam-topctrl.h"
#include "mtk_cam-raw_debug.h"
#include "mtk_cam-dmadbg.h"
#include "mtk_cam-raw_regs.h"
#include "mtk_cam-reg_utils.h"
#include "mtk_cam-hsf.h"
#include "mtk_cam-trace.h"
#include "iommu_debug.h"
#include "mmqos-mtk.h"
#include "mtk-smi-dbg.h"
#include "mtk-mmdvfs-debug.h"

// place below all other include
#include "mtk_cam-virt-isp.h"

//static int debug_dump_fbc;
//module_param(debug_dump_fbc, int, 0644);
//MODULE_PARM_DESC(debug_dump_fbc, "debug: dump fbc");

static int debug_ddren_sw_mode;
module_param(debug_ddren_sw_mode, int, 0644);
MODULE_PARM_DESC(debug_ddren_sw_mode, "debug: 1 : active sw mode");

#define MTK_RAW_STOP_HW_TIMEOUT			(33)

#define RAW_DEBUG 1
#define AEO_SW_WORKAROUND 1

#define FIFO_THRESHOLD(FIFO_SIZE, HEIGHT_RATIO, LOW_RATIO) \
	(((FIFO_SIZE * HEIGHT_RATIO) & 0xFFF) << 16 | \
	((FIFO_SIZE * LOW_RATIO) & 0xFFF))

#define raw_readl(raw, base, off) \
({\
		raw->io_ops->__readl(raw, base, off); \
})

#define raw_readl_relaxed(raw, base, off) \
({\
		raw->io_ops->__readl_relaxed(raw, base, off); \
})

#define raw_writel(val, raw, base, off) \
({\
	raw->io_ops->__writel(raw, val, base, off); \
})

#define raw_writel_relaxed(val, raw, base, off) \
({\
	raw->io_ops->__writel_relaxed(raw, val, base, off); \
})

static bool raw_dump_debug_ufbc_status(struct mtk_raw_device *dev);
static void raw_dump_debug_cqi_status(struct mtk_raw_device *dev);

static struct mtk_yuv_device *get_yuv_dev(struct mtk_raw_device *raw_dev)
{
	struct device *dev;
	struct mtk_cam_device *cam = raw_dev->cam;

	dev = cam->engines.yuv_devs[raw_dev->id];

	return dev_get_drvdata(dev);
}

static struct mtk_rms_device *get_rms_dev(struct mtk_raw_device *raw_dev)
{
	struct device *dev;
	struct mtk_cam_device *cam = raw_dev->cam;

	dev = cam->engines.rms_devs[raw_dev->id];

	return dev_get_drvdata(dev);
}

static struct mtk_raw_device *get_raw_dev(struct mtk_yuv_device *yuv_dev)
{
	struct device *dev;
	struct mtk_cam_device *cam = yuv_dev->cam;

	dev = cam->engines.raw_devs[yuv_dev->id];

	return dev_get_drvdata(dev);
}

static void init_raw_ddren(struct mtk_raw_device *dev, int is_srt,
			   int frm_time_us, int force_sw_ddren_mode)
{
	int val = 0;

	if (debug_ddren_sw_mode || force_sw_ddren_mode) {
		SET_FIELD(&val, CAMCTL_DDREN_SW_SET, 1);
		raw_writel(val, dev, dev->base, REG_CAMCTL_DDREN_CTL);
	} else {
		SET_FIELD(&val, CAMCTL_DDREN_HW_EN, 1);
		raw_writel(val, dev, dev->base, REG_CAMCTL_DDREN_HW_EN);
		mtk_cam_qos_ddren_setting(dev, frm_time_us, is_srt);
	}
	if (CAM_DEBUG_ENABLED(RAW_INT) || force_sw_ddren_mode)
		dev_info(dev->dev, "ddren_sw_mode:%d/%d\n",
			debug_ddren_sw_mode, force_sw_ddren_mode);
}

// TODO: QOF io ops?
void init_raw_settings(struct mtk_raw_device *dev, bool is_srt,
		       bool force_sw_ddren, int frm_time_us)
{
	struct mtk_yuv_device *yuv_dev = get_yuv_dev(dev);

	init_raw_ddren(dev, is_srt, frm_time_us, force_sw_ddren);

	/* Set rdy/req snapshot */
	set_topdebug_rdyreq(dev, is_srt ? ALL_THE_TIME : TG_OVERRUN);

	/* Set 16level qos */
	mtk_cam_vcore_qos_remap(dev, is_srt);

	/* Set raw urgent */
	mtk_cam_main_raw_urg(dev, is_srt);

	/* reset mmqos */
	mtk_cam_reset_qos(dev->dev, &dev->qos);
	mtk_cam_reset_qos(yuv_dev->dev, &yuv_dev->qos);

#ifdef DISABLE_LOW_LATENCY
	//Disable low latency
	raw_writel_relaxed(0xffff,
		dev, dev->dmatop_base, REG_CAMRAWDMATOP_LOW_LATENCY_LINE_CNT_IMGO_R1);
	raw_writel_relaxed(0xffff,
		dev, yuv_dev->dmatop_base, REG_CAMYUVDMATOP_LOW_LATENCY_LINE_CNT_YUVO_R1);
	raw_writel_relaxed(0xffff,
		dev, yuv_dev->dmatop_base, REG_CAMYUVDMATOP_LOW_LATENCY_LINE_CNT_YUVO_R3);
	raw_writel_relaxed(0xffff,
		dev, yuv_dev->dmatop_base, REG_CAMYUVDMATOP_LOW_LATENCY_LINE_CNT_DRZS4NO_R1);
#endif

#ifdef DEBUG_DMA_ENABLE_CRC_EN
	/* for debug: crc_en */
	raw_writel(BIT(24), dev, dev->base_dmatop, REG_CAMRAWDMATOP_DMA_DBG_SEL);
	raw_writel(BIT(24), dev, dev->base_dmatop, REG_CAMYUVDMATOP_DMA_DBG_SEL);
#endif
}

void disable_rms_pcrp(struct mtk_raw_device *raw)
{
	struct mtk_rms_device *rms = get_rms_dev(raw);

	basic_writel(raw, 0x0, rms->ctl4_base, REG_BPC_BPC_PCRP_CTRL);
	basic_writel(raw, 0x0, rms->ctl3_base, REG_CBN_PCRP_CTRL);
}

void disable_rms_module(struct mtk_raw_device *raw)
{
	struct mtk_rms_device *rms = get_rms_dev(raw);

	basic_writel(raw, 0x0, rms->ctl3_base, REG_CAMCTL3_MOD_EN);
	basic_writel(raw, 0x0, rms->ctl3_base, REG_CAMCTL3_MOD2_EN);
	basic_writel(raw, 0x0, rms->ctl3_base, REG_CAMCTL3_MOD3_EN);

	basic_writel(raw, 0x0, rms->ctl4_base, REG_CAMCTL4_MOD_EN);
	basic_writel(raw, 0x0, rms->ctl4_base, REG_CAMCTL4_MOD2_EN);
	basic_writel(raw, 0x0, rms->ctl4_base, REG_CAMCTL4_MOD3_EN);
}

static inline void dump_dmai_reg(struct mtk_raw_device *dev, char *name, u32 addr)
{
	u32 base, base_m, oft, oft_m, xsize, ysize, stride;

	base   = raw_readl_relaxed(dev, dev->dmatop_base_inner, addr + 0x0);
	base_m = raw_readl_relaxed(dev, dev->dmatop_base_inner, addr + 0x4);
	oft    = raw_readl_relaxed(dev, dev->dmatop_base_inner, addr + 0x8);
	oft_m  = raw_readl_relaxed(dev, dev->dmatop_base_inner, addr + 0xc);
	xsize  = raw_readl_relaxed(dev, dev->dmatop_base_inner, addr + 0x10);
	ysize  = raw_readl_relaxed(dev, dev->dmatop_base_inner, addr + 0x14);
	stride = raw_readl_relaxed(dev, dev->dmatop_base_inner, addr + 0x18);

	dev_info(dev->dev,
		"[%s] raw%d - %s [in] %#x/%#x/%#x/%#x/%#x/%#x/%#x\n",
		__func__, dev->id,
		name, base, base_m, oft, oft_m, xsize, ysize, stride);
}

static void dump_dmai(struct mtk_raw_device *dev)
{
	dump_dmai_reg(dev, "caci_r1", REG_CACI_R1_BASE);
	dump_dmai_reg(dev, "bpci_r1", REG_BPCI_R1_BASE);
	dump_dmai_reg(dev, "bpci_r2", REG_BPCI_R2_BASE);
	dump_dmai_reg(dev, "bpci_r3", REG_BPCI_R3_BASE);
	dump_dmai_reg(dev, "pdi_r1",  REG_PDI_R1_BASE);
	dump_dmai_reg(dev, "rawi_r2", REG_RAWI_R2_BASE);
	dump_dmai_reg(dev, "ufdi_r2", REG_UFDI_R2_BASE);
	dump_dmai_reg(dev, "rawi_r5", REG_RAWI_R5_BASE);
	dump_dmai_reg(dev, "ufdi_r5", REG_UFDI_R5_BASE);
}

static void dump_rms_reg(struct mtk_raw_device *dev)
{
	struct mtk_rms_device *rms = get_rms_dev(dev);

	/* camctl3 */
	dev_info(dev->dev,
		"[%s]%d: ctl3 mod1/2/3_en/CBN_PCRP [in] %#x/%#x/%#x/%#x\n",
		__func__, rms->id,
		raw_readl_relaxed(dev, rms->ctl3_base_inner, REG_CAMCTL3_MOD_EN),
		raw_readl_relaxed(dev, rms->ctl3_base_inner, REG_CAMCTL3_MOD2_EN),
		raw_readl_relaxed(dev, rms->ctl3_base_inner, REG_CAMCTL3_MOD3_EN),
		raw_readl_relaxed(dev, rms->ctl3_base_inner, REG_CBN_PCRP_CTRL));

	/* camctl4 */
	dev_info(dev->dev,
		"[%s]%d: ctl4 mod1/2/3_en/BPC_PCRP [in] %#x/%#x/%#x/%#x\n",
		__func__, rms->id,
		raw_readl_relaxed(dev, rms->ctl4_base_inner, REG_CAMCTL4_MOD_EN),
		raw_readl_relaxed(dev, rms->ctl4_base_inner, REG_CAMCTL4_MOD2_EN),
		raw_readl_relaxed(dev, rms->ctl4_base_inner, REG_CAMCTL4_MOD3_EN),
		raw_readl_relaxed(dev, rms->ctl4_base_inner, REG_BPC_BPC_PCRP_CTRL));
}

static void dump_ae_reg(struct mtk_raw_device *dev, bool force)
{
	u32 ae_stat_en, ae_win_org, ae_win_size, ae_win_pit, ae_win_num;
	u32 qbn_ctl, qbn_pcrp0_ctrl, qbn_pcrp0_xpos, qbn_pcrp0_ypos;

	ae_stat_en  = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_AESTAT_AWB_STAT_EN);
	ae_win_org  = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_AESTAT_AE_WIN_ORG);
	ae_win_size = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_AESTAT_AE_WIN_SIZE);
	ae_win_pit  = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_AESTAT_AE_WIN_PIT);
	ae_win_num  = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_AESTAT_AE_WIN_NUM);

	qbn_ctl        = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_QBN_R1_CTL);
	qbn_pcrp0_ctrl = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_QBN_R1_PCRP0_CTRL);
	qbn_pcrp0_xpos = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_QBN_R1_PCRP0_XPOS);
	qbn_pcrp0_ypos = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_QBN_R1_PCRP0_YPOS);

	if (CAM_DEBUG_ENABLED(RAW_INT) || force)
		dev_info(dev->dev,
			"[%s] raw%d - [in] ae_stat_en/ae_win_org/ae_win_size/ae_win_pit/ae_win_num:%#x/%#x/%#x/%#x/%#x\n",
			__func__, dev->id,
			ae_stat_en, ae_win_org, ae_win_size, ae_win_pit, ae_win_num);

	if (CAM_DEBUG_ENABLED(RAW_INT) || force)
		dev_info(dev->dev,
			"[%s] raw%d - [in] qbn_r1_ctl/pcrp0_ctrl/pcrp0_xpos/pcrp0_ypos:%#x/%#x/%#x/%#x\n",
			__func__, dev->id,
			qbn_ctl, qbn_pcrp0_ctrl, qbn_pcrp0_xpos, qbn_pcrp0_ypos);

	qbn_ctl        = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_QBN_R9_CTL);
	qbn_pcrp0_ctrl = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_QBN_R9_PCRP0_CTRL);
	qbn_pcrp0_xpos = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_QBN_R9_PCRP0_XPOS);
	qbn_pcrp0_ypos = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_QBN_R9_PCRP0_YPOS);

	if (CAM_DEBUG_ENABLED(RAW_INT) || force)
		dev_info(dev->dev,
			"[%s] raw%d - [in] qbn_r9_ctl/pcrp0_ctrl/pcrp0_xpos/pcrp0_ypos:%#x/%#x/%#x/%#x\n",
			__func__, dev->id,
			qbn_ctl, qbn_pcrp0_ctrl, qbn_pcrp0_xpos, qbn_pcrp0_ypos);
}

static void dump_awb_reg(struct mtk_raw_device *dev, bool force)
{
	struct mtk_yuv_device *yuv = get_yuv_dev(dev);
	u32 awb_stat_en, awb_win_org, awb_win_size, awb_win_pit, awb_win_num;
	u32 qbn_ctl, qbn_pcrp0_ctrl, qbn_pcrp0_xpos, qbn_pcrp0_ypos;
	u32 awbo_x, awbo_y, awbo_s, awbo_basic, con0, con1, con2, con3, con4;
	void *awbo_base;

	awb_stat_en  = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_AWB_STAT_EN);
	awb_win_org  = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_AWB_WIN_ORG);
	awb_win_size = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_AWB_WIN_SIZE);
	awb_win_pit  = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_AWB_WIN_PIT);
	awb_win_num  = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_AWB_WIN_NUM);

	qbn_ctl        = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_QBN_R8_CTL);
	qbn_pcrp0_ctrl = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_QBN_R8_PCRP0_CTRL);
	qbn_pcrp0_xpos = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_QBN_R8_PCRP0_XPOS);
	qbn_pcrp0_ypos = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_QBN_R8_PCRP0_YPOS);

	awbo_base = yuv->dmatop_base_inner + REG_AWBO_R1_BASE;
	awbo_x     = raw_readl_relaxed(dev, awbo_base, DMA_OFFSET_XSIZE);
	awbo_y     = raw_readl_relaxed(dev, awbo_base, DMA_OFFSET_YSIZE);
	awbo_s     = raw_readl_relaxed(dev, awbo_base, DMA_OFFSET_STRIDE);
	awbo_basic = raw_readl_relaxed(dev, awbo_base, DMA_OFFSET_BASIC);
	con0       = raw_readl_relaxed(dev, awbo_base, DMA_OFFSET_CON0);
	con1       = raw_readl_relaxed(dev, awbo_base, DMA_OFFSET_CON1);
	con2       = raw_readl_relaxed(dev, awbo_base, DMA_OFFSET_CON2);
	con3       = raw_readl_relaxed(dev, awbo_base, DMA_OFFSET_CON3);
	con4       = raw_readl_relaxed(dev, awbo_base, DMA_OFFSET_CON4);

	if (CAM_DEBUG_ENABLED(RAW_INT) || force)
		dev_info(dev->dev,
			"[%s] raw%d - [in] awb_stat_en/awb_win_org/awb_win_size/awb_win_pit/awb_win_num:%#x/%#x/%#x/%#x/%#x\n",
			__func__, dev->id,
			awb_stat_en, awb_win_org, awb_win_size, awb_win_pit, awb_win_num);

	if (CAM_DEBUG_ENABLED(RAW_INT) || force)
		dev_info(dev->dev,
			"[%s] raw%d - [in] qbn_r8_ctl/pcrp0_ctrl/pcrp0_xpos/pcrp0_ypos:%#x/%#x/%#x/%#x\n",
			__func__, dev->id,
			qbn_ctl, qbn_pcrp0_ctrl, qbn_pcrp0_xpos, qbn_pcrp0_ypos);

	if (CAM_DEBUG_ENABLED(RAW_INT) || force)
		dev_info(dev->dev,
			"[%s] raw%d - [in] awbo_x/y/stride/basic/con0/1/2/3/4:%#x/%#x/%#x/%#x/%#x/%#x/%#x/%#x/%#x\n",
			__func__, dev->id,
			awbo_x, awbo_y, awbo_s, awbo_basic,
			con0, con1, con2, con3, con4);
}

static void dump_af_reg(struct mtk_raw_device *dev, bool force)
{
	struct mtk_yuv_device *yuv = get_yuv_dev(dev);
	u32 af_size, af_vld, af_blk_prot, af_blk_0, af_blk_1;
	u32 qbn_ctl, qbn_pcrp0_ctrl, qbn_pcrp0_xpos, qbn_pcrp0_ypos;
	u32 afo_xsize, afo_ysize, afo_stride;
	void *afo_base;

	af_size     = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_AF_SIZE);
	af_vld      = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_AF_VLD);
	af_blk_prot = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_AF_BLK_PROT);
	af_blk_0    = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_AF_BLK_0);
	af_blk_1    = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_AF_BLK_1);

	qbn_ctl        = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_QBN_R6_CTL);
	qbn_pcrp0_ctrl = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_QBN_R6_PCRP0_CTRL);
	qbn_pcrp0_xpos = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_QBN_R6_PCRP0_XPOS);
	qbn_pcrp0_ypos = raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_QBN_R6_PCRP0_YPOS);

	afo_base = yuv->dmatop_base_inner + REG_AFO_R1_BASE;
	afo_xsize  = raw_readl_relaxed(dev, dev->dmatop_base_inner, DMA_OFFSET_XSIZE);
	afo_ysize  = raw_readl_relaxed(dev, dev->dmatop_base_inner, DMA_OFFSET_YSIZE);
	afo_stride = raw_readl_relaxed(dev, dev->dmatop_base_inner, DMA_OFFSET_STRIDE);


	if (CAM_DEBUG_ENABLED(RAW_INT) || force)
		dev_info(dev->dev,
			 "[%s] raw%d - [in] af_size/af_vld/af_blk_prot/af_blk_0/af_blk_1:%#x/%#x/%#x/%#x/%#x\n",
			 __func__, dev->id,
			 af_size, af_vld, af_blk_prot, af_blk_0, af_blk_1);

	if (CAM_DEBUG_ENABLED(RAW_INT) || force)
		dev_info(dev->dev,
			 "[%s] raw%d - [in] afo_xsize/afo_ysize/afo_stride:%#x/%#x/%#x\n",
			 __func__, dev->id,
			 afo_xsize, afo_ysize, afo_stride);

	if (CAM_DEBUG_ENABLED(RAW_INT) || force)
		dev_info(dev->dev,
			"[%s] raw%d - [in] qbn_r6_ctl/pcrp0_ctrl/pcrp0_xpos/pcrp0_ypos:%#x/%#x/%#x/%#x\n",
			__func__, dev->id,
			qbn_ctl, qbn_pcrp0_ctrl, qbn_pcrp0_xpos, qbn_pcrp0_ypos);
}

static void dump_dc_setting(struct mtk_raw_device *dev)
{
	dev_info_ratelimited(dev->dev, "[outer] CAMCTL_SCENARIO_CTL/MODE 0x%08x/0x%08x DCIF_CTL/2:0x%08x/0x%08x, CHASING_SRC_SEL:0x%08x, TG_DCIF_CTL:0x%08x, LOCK_SOF:0x%08x\n",
		 raw_readl(dev, dev->base, REG_CAMCTL_SCENARIO_CTL),
		 raw_readl(dev, dev->base, REG_CAMCTL_SCENARIO_MODE),
		 raw_readl(dev, dev->base, REG_CAMCTL_DCIF_CTL),
		 raw_readl(dev, dev->base, REG_CAMCTL_DCIF2_CTL),
		 raw_readl(dev, dev->base, REG_CAMCTL_DCIF_CHASING_SRC_SEL),
		 raw_readl(dev, dev->base, REG_TG_DCIF_CTL),
		 raw_readl(dev, dev->base, REG_CAMCTL_LOCK_SOF_SEL));

	dev_info_ratelimited(dev->dev, "[inner] CAMCTL_SCENARIO_CTL/MODE 0x%08x/0x%08x DCIF_CTL/2:0x%08x/0x%08x, CHASING_SRC_SEL:0x%08x, TG_DCIF_CTL:0x%08x, LOCK_SOF:0x%08x\n",
		 raw_readl(dev, dev->base_inner, REG_CAMCTL_SCENARIO_CTL),
		 raw_readl(dev, dev->base_inner, REG_CAMCTL_SCENARIO_MODE),
		 raw_readl(dev, dev->base_inner, REG_CAMCTL_DCIF_CTL),
		 raw_readl(dev, dev->base_inner, REG_CAMCTL_DCIF2_CTL),
		 raw_readl(dev, dev->base_inner, REG_CAMCTL_DCIF_CHASING_SRC_SEL),
		 raw_readl(dev, dev->base_inner, REG_TG_DCIF_CTL),
		 raw_readl(dev, dev->base_inner, REG_CAMCTL_LOCK_SOF_SEL));
}

static void dump_cq_setting(struct mtk_raw_device *dev)
{
	dev_info(dev->dev, "CQ_EN 0x%08x THR_CTL 0x%08x 0x%08x, 0x%08x\n",
		 raw_readl(dev, dev->base, REG_CAMCQ_CQ_EN),
		 raw_readl(dev, dev->base, REG_CAMCQ_CQ_THR0_CTL),
		 raw_readl(dev, dev->base, REG_CAMCQ_CQ_SUB_THR0_CTL),
		 raw_readl(dev, dev->base, REG_CAMCQ_SCQ_START_PERIOD));
}

static void dump_interrupt(struct mtk_raw_device *raw)
{
	int i = 0;
	u32 base;

	static const u32 ctl_int_idx[] = {
		1,2,3,5,6,7,9,10,11,12,17,18,20,21
	};
	for (i = 0; i < ARRAY_SIZE(ctl_int_idx); ++i) {
		base = REG_CAMCTL_INT_EN + ((ctl_int_idx[i] - 1) * 0x10);
		dev_info(raw->dev, "%s: CTL int%d_en/sta/stax 0x%08x 0x%08x 0x%08x",
			 __func__, ctl_int_idx[i],
			 readl(raw->base + base),
			 readl(raw->base + base + 0x4),
			 readl(raw->base + base + 0x8));
	}

	static const u32 ctl2_int_idx[] = {
		1,2,5,9,10,11,17
	};
	for (i = 0; i < ARRAY_SIZE(ctl2_int_idx); ++i) {
		base = REG_CAMCTL2_INT_EN + ((ctl2_int_idx[i] - 1) * 0x10);
		dev_info(raw->dev, "%s: CTL2 int%d_en/sta/stax 0x%08x 0x%08x 0x%08x",
			 __func__, ctl2_int_idx[i],
			 readl(raw->ctl2_base + base),
			 readl(raw->ctl2_base + base + 0x4),
			 readl(raw->ctl2_base + base + 0x8));
	}

	static const u32 ctl5_int_idx[] = {
		2,5,9,10
	};
	for (i = 0; i < ARRAY_SIZE(ctl5_int_idx); ++i) {
		base = REG_CAMCTL5_INT2_EN + ((ctl5_int_idx[i] - 2) * 0x10);
		dev_info(raw->dev, "%s: CTL5 int%d_en/sta/stax 0x%08x 0x%08x 0x%08x",
			 __func__, ctl5_int_idx[i],
			 readl(raw->ctl5_base + base),
			 readl(raw->ctl5_base + base + 0x4),
			 readl(raw->ctl5_base + base + 0x8));
	}
}

static void dump_tg_setting(struct mtk_raw_device *dev, const char *msg)
{
	dev_info(dev->dev,
		 "%s [outer] TG SENMODE/VFCON/PATHCFG/VSEOL_SUB: %x/%x/%x/%x FRMSIZE/R GRABPXL/LIN: %x/%x %x/%x\n",
		 msg,
		 raw_readl_relaxed(dev, dev->base, REG_TG_SEN_MODE),
		 raw_readl_relaxed(dev, dev->base, REG_TG_VF_CON),
		 raw_readl_relaxed(dev, dev->base, REG_TG_PATH_CFG),
		 raw_readl_relaxed(dev, dev->base, REG_TG_VSEOL_SUB_CTL),
		 raw_readl_relaxed(dev, dev->base, REG_TG_FRMSIZE_ST),
		 raw_readl_relaxed(dev, dev->base, REG_TG_FRMSIZE_ST_R),
		 raw_readl_relaxed(dev, dev->base, REG_TG_SEN_GRAB_PXL),
		 raw_readl_relaxed(dev, dev->base, REG_TG_SEN_GRAB_LIN));

	dev_info_ratelimited(dev->dev,
		 "%s [inner] TG SENMODE/VFCON/PATHCFG/VSEOL_SUB: %x/%x/%x/%x GRABPXL/LIN: %x/%x\n",
		 msg,
		 raw_readl_relaxed(dev, dev->base_inner, REG_TG_SEN_MODE),
		 raw_readl_relaxed(dev, dev->base_inner, REG_TG_VF_CON),
		 raw_readl_relaxed(dev, dev->base_inner, REG_TG_PATH_CFG),
		 raw_readl_relaxed(dev, dev->base_inner, REG_TG_VSEOL_SUB_CTL),
		 raw_readl_relaxed(dev, dev->base_inner, REG_TG_SEN_GRAB_PXL),
		 raw_readl_relaxed(dev, dev->base_inner, REG_TG_SEN_GRAB_LIN));
}

static void dump_seqence(struct mtk_raw_device *dev)
{
	dev_info(dev->dev, "in 0x%08x out 0x%08x, hw_p1D:%#x/%#x\n",
		 basic_readl_relaxed(dev, dev->base_inner, REG_FRAME_IDX),
		 basic_readl_relaxed(dev, dev->base, REG_FRAME_IDX),
		 basic_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_SKIP_BUF_CNT_ST),
		 basic_readl_relaxed(dev, dev->base, REG_CAMCTL_SKIP_BUF_CNT_ST));
}

static void reset_error_handling(struct mtk_raw_device *dev)
{
	struct mtk_yuv_device *yuv = get_yuv_dev(dev);

	dev->tg_grab_err_handle_cnt = 0;
	dev->dma_err_handle_cnt = 0;
	dev->tg_overrun_handle_cnt = 0;
	dev->cq_err_handle_cnt = 0;
	dev->skip_buffer_handle_cnt = 0;
	yuv->dma_err_handle_cnt = 0;
}

#define CAMCQ_CQ_EN_DEFAULT 0x14
void initialize(struct mtk_raw_device *dev, struct engine_callback *cb,
		int is_slave, int is_srt, int frm_time_us, bool chk_first_cq_start,
		int last_F_init, int force_sw_ddren)
{
	struct mtk_yuv_device *yuv = get_yuv_dev(dev);
	u32 val;

	val = CAMCQ_CQ_EN_DEFAULT;
	SET_FIELD(&val, CAMCQ_CQ_DROP_FRAME_EN, 1);
	raw_writel_relaxed(val, dev, dev->base, REG_CAMCQ_CQ_EN);

	raw_writel_relaxed(0xffffffff, dev, dev->base, REG_CAMCQ_SCQ_START_PERIOD);
	qof_set_cq_start_max(dev, -1);

	val = FBIT(CAMCQ_CQ_THR0_EN);
	SET_FIELD(&val, CAMCQ_CQ_THR0_MODE, 1);
	raw_writel_relaxed(val, dev, dev->base, REG_CAMCQ_CQ_THR0_CTL);
	raw_writel_relaxed(val, dev, dev->base, REG_CAMCQ_CQ_SUB_THR0_CTL);

	/* enable interrupt */
	val = FBIT(CAMCTL_CQ_THR0_DONE_EN) | FBIT(CAMCTL_CQ_THRSUB_DONE_EN) |
	      FBIT(CAMCTL_CQ_ALL_THR_DONE_EN) |
	      FBIT(CAMCTL_CQ_MAIN_VS_ERR_EN) | FBIT(CAMCTL_CQ_MAIN_CODE_ERR_EN) |
	      FBIT(CAMCTL_CQ_SUB_VS_ERR_EN) | FBIT(CAMCTL_CQ_SUB_CODE_ERR_EN) |
	      FBIT(CAMCTL_CQ_DB_LOAD_ERR_EN) | FBIT(CAMCTL_CQ_TRIG_DLY_INT_EN) |
	      FBIT(CAMCTL_CQ_MAX_START_DLY_SMALL_INT_EN) |
	      FBIT(CAMCTL_CQ_MAX_START_DLY_ERR_INT_EN);
	raw_writel_relaxed(val, dev, dev->base, REG_CAMCTL_INT21_EN);

#ifdef RAW_DEBUG_INIT
	dump_interrupt(dev);
	dump_cq_setting(dev);
#endif
	dev->log_en = false;
	dev->is_slave = is_slave;
	dev->sof_count = 0;
	dev->pending_cq_count = 0;
	dev->last_handle_frame = last_F_init;
	dev->pending_max_frame = -1;
	dev->tg_count = 0;
	dev->vsync_count = 0;
	dev->subsample_ratio = 1;
	dev->sub_sensor_ctrl_en = false;
	dev->sub_sensor_applied = false;
	dev->ois_comp_en = false;
	atomic_set(&dev->read_skip_frame_id, 0);
	atomic_set(&dev->sub_f_chk_cnt, 0);

	dev->target_dcif_cq_start = (chk_first_cq_start) ?
		FBIT(CAMCTL_DCIF_FIRST_CQ_START_INT_ST) :
		FBIT(CAMCTL_DCIF_LAST_CQ_START_INT_ST);

	dev->dc_dbg_ln_idx = 0;

	atomic_set(&dev->vf_en, 0);
	mtk_cam_raw_reset_msgfifo(dev);

	init_raw_settings(dev, is_srt, force_sw_ddren, frm_time_us);

#ifdef RAW_DEBUG_INIT
	dump_topdebug_rdyreq_status(dev);
#endif
	dev->engine_cb = cb;
	engine_fsm_reset(&dev->fsm, dev->dev);
	dev->cq_ref = NULL;

	reset_error_handling(dev);

	/* Workaround: disable FLKO error_sof: double sof error
	 *   HW will send FLKO dma error when
	 *      FLKO rcnt = 0 (not going to output this frame)
	 *      However, HW_PASS1_DONE still comes as expected
	 */
	/* Workaround: in ISP7SP and before, the DMA ports
	 * in the same merge group will mistakenly emit
	 * double SOF DMA error if they write out interleavingly,
	 * ex. mstream w/ UFO
	 */
	raw_writel_relaxed(0xFFFE0000, dev, dev->dmatop_base,
			   REG_FLKO_R1_BASE + DMA_OFFSET_ERR_STAT);
	raw_writel_relaxed(0xFFFE0000, dev, dev->dmatop_base,
			   REG_UFEO_R1_BASE + DMA_OFFSET_ERR_STAT);
	raw_writel_relaxed(0xFFFE0000, dev, dev->dmatop_base,
			   REG_PDO_R1_BASE + DMA_OFFSET_ERR_STAT);
	/* Workaround: disable AAO/AAHO error: double sof error for smvr
	 *  HW would send double sof to aao/aaho in subsample mode
	 *  disable it to bypass
	 */
	raw_writel_relaxed(0xFFFE0000, dev, yuv->dmatop_base,
			   REG_AEO_R1_BASE + DMA_OFFSET_ERR_STAT);
	raw_writel_relaxed(0xFFFE0000, dev, yuv->dmatop_base,
			   REG_AEHO_R1_BASE + DMA_OFFSET_ERR_STAT);
}

static void subsample_set_sensor_time(struct mtk_raw_device *dev,
	u32 subsample_ratio)
{
	dev->sub_sensor_ctrl_en = true;
	dev->sub_sensor_applied = false;
	dev->set_sensor_idx = subsample_ratio - 2;
	dev->cur_vsync_idx = -1;
}

void clear_reg(struct mtk_raw_device *dev)
{
	raw_writel(0, dev, dev->base_inner, REG_CAMCTL_MOD10_EN);
	raw_writel(0, dev, dev->base, REG_CAMCTL_MOD10_EN);

	raw_writel(0, dev, dev->base_inner, REG_CAMCTL_CTRL_SIG_SEL);
	raw_writel(0, dev, dev->base, REG_CAMCTL_CTRL_SIG_SEL);

	raw_writel(0, dev, dev->base_inner, REG_CAMCTL_DCIF_CTL);
	raw_writel(0, dev, dev->base, REG_CAMCTL_DCIF_CTL);

	raw_writel(0, dev, dev->base_inner, REG_CAMCTL_DCIF2_CTL);
	raw_writel(0, dev, dev->base, REG_CAMCTL_DCIF2_CTL);

	disable_rms_pcrp(dev);
	disable_rms_module(dev);
}

static void reset_int_en(struct mtk_raw_device *dev)
{
	/* camctl */
	raw_writel(0, dev, dev->base_inner, REG_CAMCTL_INT_EN);
	raw_writel(0, dev, dev->base, REG_CAMCTL_INT_EN);

	raw_writel(0, dev, dev->base_inner, REG_CAMCTL_INT2_EN);
	raw_writel(0, dev, dev->base, REG_CAMCTL_INT2_EN);

	raw_writel(0, dev, dev->base_inner, REG_CAMCTL_INT3_EN);
	raw_writel(0, dev, dev->base, REG_CAMCTL_INT3_EN);

	raw_writel(0, dev, dev->base_inner, REG_CAMCTL_INT5_EN);
	raw_writel(0, dev, dev->base, REG_CAMCTL_INT5_EN);

	raw_writel(0, dev, dev->base_inner, REG_CAMCTL_INT6_EN);
	raw_writel(0, dev, dev->base, REG_CAMCTL_INT6_EN);

	raw_writel(0, dev, dev->base_inner, REG_CAMCTL_INT7_EN);
	raw_writel(0, dev, dev->base, REG_CAMCTL_INT7_EN);

	raw_writel(0, dev, dev->base_inner, REG_CAMCTL_INT17_EN);
	raw_writel(0, dev, dev->base, REG_CAMCTL_INT17_EN);

	raw_writel(0, dev, dev->base_inner, REG_CAMCTL_INT18_EN);
	raw_writel(0, dev, dev->base, REG_CAMCTL_INT18_EN);

	raw_writel(0, dev, dev->base_inner, REG_CAMCTL_INT20_EN);
	raw_writel(0, dev, dev->base, REG_CAMCTL_INT20_EN);

	raw_writel(0, dev, dev->base_inner, REG_CAMCTL_INT21_EN);
	raw_writel(0, dev, dev->base, REG_CAMCTL_INT21_EN);

	/* camctl2 */
	raw_writel(0, dev, dev->ctl2_base_inner, REG_CAMCTL2_INT_EN);
	raw_writel(0, dev, dev->ctl2_base, REG_CAMCTL2_INT_EN);

	raw_writel(0, dev, dev->ctl2_base_inner, REG_CAMCTL2_INT2_EN);
	raw_writel(0, dev, dev->ctl2_base, REG_CAMCTL2_INT2_EN);

	raw_writel(0, dev, dev->ctl2_base_inner, REG_CAMCTL2_INT5_EN);
	raw_writel(0, dev, dev->ctl2_base, REG_CAMCTL2_INT5_EN);

	raw_writel(0, dev, dev->ctl2_base_inner, REG_CAMCTL2_INT17_EN);
	raw_writel(0, dev, dev->ctl2_base, REG_CAMCTL2_INT17_EN);

	/* camctl5 */
	raw_writel(0, dev, dev->ctl5_base_inner, REG_CAMCTL5_INT2_EN);
	raw_writel(0, dev, dev->ctl5_base, REG_CAMCTL5_INT2_EN);

	raw_writel(0, dev, dev->ctl5_base_inner, REG_CAMCTL5_INT5_EN);
	raw_writel(0, dev, dev->ctl5_base, REG_CAMCTL5_INT5_EN);

	if (CAM_DEBUG_ENABLED(RAW_INT)) {
		dev_info_ratelimited(dev->dev,
			"[%s] ctl INT2/3/5/17/18/20/21_EN [in] %#x/%#x/%#x/%#x/%#x/%#x/%#x [out] %#x/%#x/%#x/%#x/%#x/%#x/%#x",
			__func__,
			raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_INT2_EN),
			raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_INT3_EN),
			raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_INT5_EN),
			raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_INT17_EN),
			raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_INT18_EN),
			raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_INT20_EN),
			raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_INT21_EN),
			raw_readl_relaxed(dev, dev->base, REG_CAMCTL_INT2_EN),
			raw_readl_relaxed(dev, dev->base, REG_CAMCTL_INT3_EN),
			raw_readl_relaxed(dev, dev->base, REG_CAMCTL_INT5_EN),
			raw_readl_relaxed(dev, dev->base, REG_CAMCTL_INT17_EN),
			raw_readl_relaxed(dev, dev->base, REG_CAMCTL_INT18_EN),
			raw_readl_relaxed(dev, dev->base, REG_CAMCTL_INT20_EN),
			raw_readl_relaxed(dev, dev->base, REG_CAMCTL_INT21_EN));

		dev_info_ratelimited(dev->dev,
			"[%s] ctl2 INT1/2/5/17_EN [in] %#x/%#x/%#x/%#x [out] %#x/%#x/%#x/%#x",
			__func__,
			raw_readl_relaxed(dev, dev->ctl2_base_inner, REG_CAMCTL2_INT_EN),
			raw_readl_relaxed(dev, dev->ctl2_base_inner, REG_CAMCTL2_INT2_EN),
			raw_readl_relaxed(dev, dev->ctl2_base_inner, REG_CAMCTL2_INT5_EN),
			raw_readl_relaxed(dev, dev->ctl2_base_inner, REG_CAMCTL2_INT17_EN),
			raw_readl_relaxed(dev, dev->ctl2_base, REG_CAMCTL2_INT_EN),
			raw_readl_relaxed(dev, dev->ctl2_base, REG_CAMCTL2_INT2_EN),
			raw_readl_relaxed(dev, dev->ctl2_base, REG_CAMCTL2_INT5_EN),
			raw_readl_relaxed(dev, dev->ctl2_base, REG_CAMCTL2_INT17_EN));

		dev_info_ratelimited(dev->dev,
			"[%s] ctl5 INT2/5_EN [in] %#x/%#x [out] %#x/%#x",
			__func__,
			raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_CAMCTL5_INT2_EN),
			raw_readl_relaxed(dev, dev->ctl5_base_inner, REG_CAMCTL5_INT5_EN),
			raw_readl_relaxed(dev, dev->ctl5_base, REG_CAMCTL5_INT2_EN),
			raw_readl_relaxed(dev, dev->ctl5_base, REG_CAMCTL5_INT5_EN));
	}
}

void dump_raw_sub_reg(struct mtk_raw_device *dev, char *prefix)
{
	dev_info(dev->dev,
		"[%s]%s: CQ_EN/CQ_SUB_EN/SW_SUB_CTL/SW_SUB_PERIOD/DDREN_ST/SIG_SEL/MOD10/MOD12 [in] %#x/%#x/%#x/%#x/%#x/%#x/%#x/%#x [out] %#x/%#x/%#x/%#x/%x/%#x/%#x/%#x\n",
		__func__, prefix,
		raw_readl_relaxed(dev, dev->base_inner, REG_CAMCQ_CQ_EN),
		raw_readl_relaxed(dev, dev->base_inner, REG_CAMCQ_CQ_SUB_EN),
		raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_SW_SUB_CTL),
		raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_SW_SUB_PERIOD_CTL),
		raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_DDREN_ST),
		raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_CTRL_SIG_SEL),
		raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_MOD10_EN),
		raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_MOD12_EN),
		raw_readl_relaxed(dev, dev->base, REG_CAMCQ_CQ_EN),
		raw_readl_relaxed(dev, dev->base, REG_CAMCQ_CQ_SUB_EN),
		raw_readl_relaxed(dev, dev->base, REG_CAMCTL_SW_SUB_CTL),
		raw_readl_relaxed(dev, dev->base, REG_CAMCTL_SW_SUB_PERIOD_CTL),
		raw_readl_relaxed(dev, dev->base, REG_CAMCTL_DDREN_ST),
		raw_readl_relaxed(dev, dev->base, REG_CAMCTL_CTRL_SIG_SEL),
		raw_readl_relaxed(dev, dev->base, REG_CAMCTL_MOD10_EN),
		raw_readl_relaxed(dev, dev->base, REG_CAMCTL_MOD12_EN));
}

static void reset_reg(struct mtk_raw_device *dev)
{
	u32 cq_en, sw_sub_period, sw_sub_ctl;

	cq_en = raw_readl_relaxed(dev, dev->base_inner, REG_CAMCQ_CQ_EN);
	sw_sub_period = raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_SW_SUB_PERIOD_CTL);
	sw_sub_ctl = raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_SW_SUB_CTL);

	SET_FIELD(&cq_en, CAMCQ_SCQ_SUBSAMPLE_EN, 0);
	SET_FIELD(&cq_en, CAMCQ_SCQ_STAGGER_MODE, 0);
	raw_writel(cq_en, dev, dev->base_inner, REG_CAMCQ_CQ_EN);
	raw_writel(cq_en, dev, dev->base, REG_CAMCQ_CQ_EN);

	SET_FIELD(&sw_sub_period, CAMCTL_DOWN_SAMPLE_EN, 0);
	raw_writel(sw_sub_period, dev, dev->base_inner, REG_CAMCTL_SW_SUB_PERIOD_CTL);
	raw_writel(sw_sub_period, dev, dev->base, REG_CAMCTL_SW_SUB_PERIOD_CTL);

	raw_writel(0, dev, dev->base_inner, REG_CAMCTL_SW_SUB_CTL);
	raw_writel(0, dev, dev->base, REG_CAMCTL_SW_SUB_CTL);

	reset_int_en(dev);

	/* reset rawi2/5 gid/bid */
	if (dev->slc_configed) {
		rawi_r5_slc_config(dev, 0, false);
		rawi_r2_slc_config(dev, 0, false);
		dev->slc_configed = false;
	}

	wmb(); /* make sure committed */
	reset_error_handling(dev);
	atomic_set(&dev->is_in_recovery, 0);

	if (CAM_DEBUG_ENABLED(RAW_INT))
		dump_raw_sub_reg(dev, "reset");
}

void subsample_enable(struct mtk_raw_device *dev, int subsample_ratio)
{
	u32 val;
	u32 sub_ratio = subsample_ratio - 1;

	dev->subsample_ratio = subsample_ratio;
	subsample_set_sensor_time(dev, subsample_ratio);

	val = raw_readl_relaxed(dev, dev->base, REG_CAMCQ_CQ_EN);
	SET_FIELD(&val, CAMCQ_SCQ_SUBSAMPLE_EN, 1);
	SET_FIELD(&val, CAMCQ_CQ_DROP_FRAME_EN, 0);
	raw_writel_relaxed(val, dev, dev->base, REG_CAMCQ_CQ_EN);

	val = FBIT(CAMCTL_DOWN_SAMPLE_EN);
	SET_FIELD(&val, CAMCTL_DOWN_SAMPLE_PERIOD, sub_ratio);
	raw_writel_relaxed(val, dev, dev->base, REG_CAMCTL_SW_SUB_PERIOD_CTL);
	raw_writel_relaxed(val, dev, dev->base_inner, REG_CAMCTL_SW_SUB_PERIOD_CTL);

	if (CAM_DEBUG_ENABLED(RAW_INT))
		dev_info(dev->dev,
			 "[%s] raw%d - CQ_EN:0x%x ratio %d\n",
			 __func__, dev->id,
			 raw_readl_relaxed(dev, dev->base, REG_CAMCQ_CQ_EN),
			 subsample_ratio);
}

/* TODO: cq_set_stagger_mode(dev, 0/1) */
void stagger_enable(struct mtk_raw_device *dev)
{
	u32 val;

	val = raw_readl_relaxed(dev, dev->base, REG_CAMCQ_CQ_EN);
	SET_FIELD(&val, CAMCQ_SCQ_STAGGER_MODE, 1);
	SET_FIELD(&val, CAMCQ_SCQ_INVLD_CLR_CHK, 1);
	raw_writel_relaxed(val, dev, dev->base, REG_CAMCQ_CQ_EN);

	if (CAM_DEBUG_ENABLED(RAW_INT))
		dev_info(dev->dev,
			 "[%s] raw%d - CQ_EN:%#x\n",
			 __func__, dev->id,
			 raw_readl_relaxed(dev, dev->base, REG_CAMCQ_CQ_EN));
}

void ae_disable(struct mtk_raw_device *dev)
{
	u32 val_mod22;

	val_mod22 = raw_readl_relaxed(dev, dev->ctl5_base, REG_CAMCTL5_MOD22_EN);

	if (CAM_DEBUG_ENABLED(RAW_INT))
		dev_info(dev->dev,
			 "[%s++] raw%d - ctl5 MOD22: [out]%#x [in]%#x\n",
			 __func__, dev->id, val_mod22,
			 readl_relaxed(dev->ctl5_base_inner + REG_CAMCTL5_MOD22_EN));

	/* disable CAMCTL5_AESTAT_R1_EN*/
	SET_FIELD(&val_mod22, CAMCTL5_AESTAT_R1_EN, 0);
	raw_writel_relaxed(val_mod22, dev, dev->ctl5_base, REG_CAMCTL5_MOD22_EN);

	wmb(); /* wmb */
	if (CAM_DEBUG_ENABLED(RAW_INT))
		dev_info(dev->dev,
			 "[%s--] raw%d - ctl5 MOD22: [out]%#x [in]%#x\n",
			 __func__, dev->id, val_mod22,
			 readl_relaxed(dev->ctl5_base_inner + REG_CAMCTL5_MOD22_EN));
}

void stagger_disable(struct mtk_raw_device *dev)
{
	u32 val;

	val = raw_readl_relaxed(dev, dev->base, REG_CAMCQ_CQ_EN);
	SET_FIELD(&val, CAMCQ_SCQ_STAGGER_MODE, 0);
	SET_FIELD(&val, CAMCQ_SCQ_INVLD_CLR_CHK, 0);
	raw_writel_relaxed(val, dev, dev->base, REG_CAMCQ_CQ_EN);

	if (CAM_DEBUG_ENABLED(RAW_INT))
		dev_info(dev->dev,
			 "[%s] raw%d - CQ_EN:0x%x\n",
			 __func__, dev->id,
			 raw_readl_relaxed(dev, dev->base, REG_CAMCQ_CQ_EN));
}

bool is_cq_stagger_en(struct mtk_raw_device *dev)
{
	u32 val;

	val = raw_readl_relaxed(dev, dev->base, REG_CAMCQ_CQ_EN);

	return !!READ_FIELD(val, CAMCQ_SCQ_STAGGER_MODE);
}

void ois_compenstion_enable(struct mtk_raw_device *dev, int on)
{
	raw_writel(on, dev, dev->base, REG_CAMCTL_LOCK_SOF_SEL);

	dev->ois_comp_en = on;

	if (CAM_DEBUG_ENABLED(RAW_INT))
		dev_info(dev->dev, "[%s] raw%d - on:%d\n", __func__, dev->id, on);
}

void lock_sof_en(struct mtk_raw_device *dev, int on)
{
	raw_writel(on, dev, dev->base, REG_CAMCTL_LOCK_SOF_SEL);
	if (CAM_DEBUG_ENABLED(RAW_INT))
		dev_info(dev->dev,
			 "[%s] raw%d - LOCK_SOF_SEL:0x%x\n",
			 __func__, dev->id, raw_readl_relaxed(dev, dev->base, REG_CAMCTL_LOCK_SOF_SEL));
}

void apply_cq(struct mtk_raw_device *dev,
	      dma_addr_t cq_addr,
	      unsigned int cq_size, unsigned int cq_offset,
	      unsigned int sub_cq_size, unsigned int sub_cq_offset)
{
	dma_addr_t main, sub;

	qof_dump_trigger_cnt(dev);
	qof_dump_voter(dev);
	qof_dump_power_state(dev);

	if (CAM_DEBUG_ENABLED(RAW_INT))
		dev_info(dev->dev,
			 "apply raw%d cq - addr:0x%llx, size:%d/%d, offset:%d\n",
			 dev->id, cq_addr, cq_size, sub_cq_size, sub_cq_offset);

	/* note: apply cq with size = 0, will cause cq hang */
	if (WARN_ON(!cq_size || !sub_cq_size))
		return;

	main = cq_addr + cq_offset;
	sub = cq_addr + sub_cq_offset;

	raw_writel_relaxed(dmaaddr_lsb(main),
			   dev, dev->base, REG_CAMCQ_CQ_THR0_BASEADDR);
	raw_writel_relaxed(dmaaddr_msb(main),
			   dev, dev->base, REG_CAMCQ_CQ_THR0_BASEADDR_MSB);
	raw_writel_relaxed(cq_size,
			   dev, dev->base, REG_CAMCQ_CQ_THR0_DESC_SIZE);

	raw_writel_relaxed(dmaaddr_lsb(sub),
			   dev, dev->base, REG_CAMCQ_CQ_SUB_THR0_BASEADDR_2);
	raw_writel_relaxed(dmaaddr_msb(sub),
			   dev, dev->base, REG_CAMCQ_CQ_SUB_THR0_BASEADDR_2_MSB);
	raw_writel_relaxed(sub_cq_size,
			   dev, dev->base, REG_CAMCQ_CQ_SUB_THR0_DESC_SIZE_2);

	raw_writel(FBIT(CAMCTL_CQ_THR0_START), dev, dev->base, REG_CAMCTL_CQ_START);
	dev->apply_ts = ktime_get_boottime_ns();
}

void dbload_force(struct mtk_raw_device *dev)
{
	u32 val;

	val = raw_readl_relaxed(dev, dev->base, REG_CAMCTL_DB_LOAD_CTL2);
	SET_FIELD(&val, CAMCTL_DB_LOAD_FORCE, 1);
	raw_writel_relaxed(val, dev, dev->base, REG_CAMCTL_DB_LOAD_CTL2);
	raw_writel_relaxed(val, dev, dev->base_inner, REG_CAMCTL_DB_LOAD_CTL2);
	wmb(); /* TBC */
	if (CAM_DEBUG_ENABLED(RAW_INT))
		dev_info(dev->dev, "%s: %#x\n", __func__, val);
}

void toggle_db(struct mtk_raw_device *dev)
{
	u32 val, sep_vsz, sep_vsz_inner;

	sep_vsz = raw_readl_relaxed(dev, dev->base, REG_SEP_VSIZE);
	sep_vsz_inner = raw_readl_relaxed(dev, dev->base_inner, REG_SEP_VSIZE);

	val = raw_readl(dev, dev->base, REG_CAMCTL_DB_LOAD_CTL1);
	raw_writel(val & ~FBIT(CAMCTL_DB_EN), dev, dev->base, REG_CAMCTL_DB_LOAD_CTL1);

	/* read back to make sure committed */
	val = raw_readl(dev, dev->base, REG_CAMCTL_DB_LOAD_CTL1);
	raw_writel(val | FBIT(CAMCTL_DB_EN), dev, dev->base, REG_CAMCTL_DB_LOAD_CTL1);

	if (CAM_DEBUG_ENABLED(RAW_INT))
		dev_info(dev->dev,
			"%s: 0x%x seq:0x%x/0x%x, sep_vsize [in] %#x->%#x [out] %#x->%#x\n",
			__func__, raw_readl(dev, dev->base, REG_CAMCTL_DB_LOAD_CTL1),
			raw_readl_relaxed(dev, dev->base, REG_FRAME_IDX),
			raw_readl_relaxed(dev, dev->base_inner, REG_FRAME_IDX),
			sep_vsz_inner, raw_readl_relaxed(dev, dev->base_inner, REG_SEP_VSIZE),
			sep_vsz, raw_readl_relaxed(dev, dev->base, REG_SEP_VSIZE));
}

void enable_tg_db(struct mtk_raw_device *dev, int en)
{
	u32 val;

	val = raw_readl(dev, dev->base, REG_TG_PATH_CFG);
	SET_FIELD(&val, TG_DB_LOAD_DIS, !en);
	raw_writel(val, dev, dev->base, REG_TG_PATH_CFG);
}

static void set_tg_vfdata_en(struct mtk_raw_device *dev, int on)
{
	u32 val;

	atomic_set(&dev->vf_en, !!on);

	val = raw_readl(dev, dev->base, REG_TG_VF_CON);
	SET_FIELD(&val, TG_VFDATA_EN, on);
	raw_writel(val, dev, dev->base, REG_TG_VF_CON);
	if (on)
		dev_info(dev->dev, "%s: 0x%08x, seq:%#x/%#x\n",
			__func__, raw_readl(dev, dev->base, REG_TG_VF_CON),
			raw_readl_relaxed(dev, dev->base, REG_FRAME_IDX),
			raw_readl_relaxed(dev, dev->base_inner, REG_FRAME_IDX));
}

static u32 scq_cnt_rate_khz(u32 time_stamp_cnt)
{
	return SCQ_DEFAULT_CLK_RATE * 1000 / ((time_stamp_cnt + 1) * 2);
}

void update_scq_start_period(struct mtk_raw_device *dev,
			     int scq_ms, int frame_ms,
			     int max_p1_delay_mul)
{
	u32 val, start_period, max_p1_delay;

	val = raw_readl_relaxed(dev, dev->base, REG_TG_TIME_STAMP_CNT);
	start_period = (scq_ms == -1) ? 0xFFFFFFFF : scq_ms * scq_cnt_rate_khz(val);
	max_p1_delay = start_period - 1;

	if (scq_ms == -1 || max_p1_delay_mul != 1)
		max_p1_delay = max_p1_delay_mul * frame_ms * scq_cnt_rate_khz(val);

	raw_writel_relaxed(start_period,
			   dev, dev->base, REG_CAMCQ_SCQ_START_PERIOD);

	raw_writel_relaxed(max_p1_delay,
			   dev, dev->base, REG_CAMCTL_DC_STAG_CTL);

	qof_set_cq_start_max(dev, scq_ms);

	dev_info(dev->dev,
		"[%s] STAMP_CNT:0x%08x, SCQ_START_PERIOD:0x%08x (%dms) P1_DELAY:0x%08x (%dms) multi:%d\n",
		__func__, val,
		raw_readl(dev, dev->base, REG_CAMCQ_SCQ_START_PERIOD), scq_ms,
		raw_readl(dev, dev->base, REG_CAMCTL_DC_STAG_CTL), frame_ms,
		max_p1_delay_mul);
}

void rwfbc_inc_setup(struct mtk_raw_device *dev)
{
	u32 wfbc_en_ctl = 0, wfbc_en_ctl2 = 0, wfbc_en_ctl5 = 0, rfbc_en_ctl = 0;

	if (!GET_PLAT_HW(rwfbc_support))
		return;

	rfbc_en_ctl  = raw_readl_relaxed(dev, dev->base, REG_CAMCTL_RFBC_EN);
	wfbc_en_ctl  = raw_readl_relaxed(dev, dev->base, REG_CAMCTL_WFBC_EN);
	wfbc_en_ctl2 = raw_readl_relaxed(dev, dev->ctl2_base, REG_CAMCTL2_WFBC_EN);
	wfbc_en_ctl5 = raw_readl_relaxed(dev, dev->ctl5_base, REG_CAMCTL5_WFBC_EN);

	raw_writel(rfbc_en_ctl, dev, dev->base, REG_CAMCTL_RFBC_INC);
	raw_writel(wfbc_en_ctl, dev, dev->base, REG_CAMCTL_WFBC_INC);
	raw_writel(wfbc_en_ctl2, dev, dev->ctl2_base, REG_CAMCTL2_WFBC_INC);
	raw_writel(wfbc_en_ctl5, dev, dev->ctl5_base, REG_CAMCTL5_WFBC_INC);

	if (CAM_DEBUG_ENABLED(RAW_INT)) {
		dev_info(dev->dev, "[%s] WFBC_INC ctl:%#x\n", __func__, rfbc_en_ctl);
		dev_info(dev->dev,
			"[%s] WFBC_INC ctl/ctl2/ctl5:%#x/%#x/%#x seq:%#x/%#x\n",
			__func__, wfbc_en_ctl, wfbc_en_ctl2, wfbc_en_ctl5,
			raw_readl_relaxed(dev, dev->base, REG_FRAME_IDX),
			raw_readl_relaxed(dev, dev->base_inner, REG_FRAME_IDX));
	}

	if (CAM_DEBUG_ENABLED(RAW_INT))
		dev_info(dev->dev,
			"[%s] (CTRL_SIG_SEL, SEL, SEL2, SEL3) out/in:(%#x/%#x,%#x/%#x,%#x/%#x,%#x/%#x)\n",
			__func__,
			raw_readl_relaxed(dev, dev->base, REG_CAMCTL_CTRL_SIG_SEL),
			raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_CTRL_SIG_SEL),
			raw_readl_relaxed(dev, dev->base, REG_CAMCTL_SEL),
			raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_SEL),
			raw_readl_relaxed(dev, dev->base, REG_CAMCTL_SEL2),
			raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_SEL2),
			raw_readl_relaxed(dev, dev->base, REG_CAMCTL_SEL3),
			raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_SEL3));

	if (CAM_DEBUG_ENABLED(RAW_INT))
		dump_dc_setting(dev);
}

void set_sig_sel_master(struct mtk_raw_device *dev)
{
	unsigned int camctl_sel3 = raw_readl_relaxed(dev, dev->base, REG_CAMCTL_SEL3);

	raw_writel(0x0, dev, dev->base, REG_CAMCTL_CTRL_SIG_SEL);
	/* sig_sel -> cq -> toggle db -> failed */
	raw_writel(0x0, dev, dev->base_inner, REG_CAMCTL_CTRL_SIG_SEL);
	if (dev->id == RAW_C) {
		raw_writel(camctl_sel3 | 0x0, dev, dev->base, REG_CAMCTL_SEL3);
		raw_writel(camctl_sel3 | 0x0, dev, dev->base_inner, REG_CAMCTL_SEL3);
	}

	if (CAM_DEBUG_ENABLED(RAW_INT))
		dev_info(dev->dev, "[%s] (CTRL_SIG_SEL, SEL3) out/in:(0x%x/0x%x, 0x%x->0x%x/0x%x)\n",
			__func__,
			raw_readl_relaxed(dev, dev->base, REG_CAMCTL_CTRL_SIG_SEL),
			raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_CTRL_SIG_SEL),
			camctl_sel3,
			raw_readl_relaxed(dev, dev->base, REG_CAMCTL_SEL3),
			raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_SEL3));
}

void set_dcif_en_slave(struct mtk_raw_device *dev)
{
	raw_writel(0x1, dev, dev->base, REG_CAMCTL_DCIF2_CTL);
	raw_writel(0x1, dev, dev->base_inner, REG_CAMCTL_DCIF2_CTL);

	dev_info(dev->dev, "[%s] (DCIF_CTL, DCIF_CTL2) out/in:(0x%x/0x%x, 0x%x/0x%x)\n",
		__func__,
		raw_readl_relaxed(dev, dev->base, REG_CAMCTL_DCIF_CTL),
		raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_DCIF_CTL),
		raw_readl_relaxed(dev, dev->base, REG_CAMCTL_DCIF2_CTL),
		raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_DCIF2_CTL));
}

void set_sig_sel_slave(struct mtk_raw_device *dev)
{
	unsigned int camctl_sel3 = raw_readl_relaxed(dev, dev->base, REG_CAMCTL_SEL3);

	raw_writel(0x1, dev, dev->base, REG_CAMCTL_CTRL_SIG_SEL);
	raw_writel(0x1, dev, dev->base_inner, REG_CAMCTL_CTRL_SIG_SEL);

	if (dev->id == RAW_C) {
		raw_writel(camctl_sel3 | 0x1, dev, dev->base, REG_CAMCTL_SEL3);
		raw_writel(camctl_sel3 | 0x1, dev, dev->base_inner, REG_CAMCTL_SEL3);
	}
	dev_info(dev->dev, "[%s] (CTRL_SIG_SEL, SEL3, SEL) out/in:(0x%x/0x%x, 0x%x/0x%x, 0x%x/0x%x)\n",
		__func__,
		raw_readl_relaxed(dev, dev->base, REG_CAMCTL_CTRL_SIG_SEL),
		raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_CTRL_SIG_SEL),
		raw_readl_relaxed(dev, dev->base, REG_CAMCTL_SEL3),
		raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_SEL3),
		raw_readl_relaxed(dev, dev->base, REG_CAMCTL_SEL),
		raw_readl_relaxed(dev, dev->base_inner, REG_CAMCTL_SEL));
}

void check_master_raw_vf_en(struct mtk_raw_device *dev)
{
	unsigned int vf_con = raw_readl_relaxed(dev, dev->base, REG_TG_VF_CON);
	unsigned int vf_con_inner = raw_readl_relaxed(dev, dev->base_inner, REG_TG_VF_CON);

	dev_info(dev->dev, "%s: 0x%08x/0x%08x, seq:%#x/%#x\n",
		__func__, vf_con, vf_con_inner,
		raw_readl_relaxed(dev, dev->base, REG_FRAME_IDX),
		raw_readl_relaxed(dev, dev->base_inner, REG_FRAME_IDX));

	if ((vf_con & BIT(0)) == 0 || (vf_con_inner & BIT(0)) == 0) {
		set_tg_vfdata_en(dev, 1);
		dev_info(dev->dev, "%s:fix: 0x%08x/0x%08x, seq:%#x/%#x\n",
			__func__,
			raw_readl(dev, dev->base, REG_TG_VF_CON),
			raw_readl(dev, dev->base_inner, REG_TG_VF_CON),
			raw_readl_relaxed(dev, dev->base, REG_FRAME_IDX),
			raw_readl_relaxed(dev, dev->base_inner, REG_FRAME_IDX));
	}
}

void set_dl_en(struct mtk_raw_device *dev)
{

	raw_writel(0x7FEF, dev, dev->base, REG_CAMCTL_TIF_DL_EN);
	raw_writel(0x7FEF, dev, dev->base_inner, REG_CAMCTL_TIF_DL_EN);

	raw_writel(0x3C, dev, dev->base, REG_CAMCTL_OTR_DL_EN);
	raw_writel(0x3C, dev, dev->base_inner, REG_CAMCTL_OTR_DL_EN);

	raw_writel(0x1F, dev, dev->ctl2_base, REG_CAMCTL2_TIF_DL_EN);
	raw_writel(0x1F, dev, dev->ctl2_base_inner, REG_CAMCTL2_TIF_DL_EN);

	raw_writel(0x3, dev, dev->ctl4_base, REG_CAMCTL4_TIF_DL_EN);
	raw_writel(0x3, dev, dev->ctl4_base_inner, REG_CAMCTL4_TIF_DL_EN);

	raw_writel(0x3, dev, dev->ctl5_base, REG_CAMCTL5_TIF_DL_EN);
	raw_writel(0x3, dev, dev->ctl5_base_inner, REG_CAMCTL5_TIF_DL_EN);

	if (CAM_DEBUG_ENABLED(RAW_INT)) {
		dev_info(dev->dev, "%s: REG_CAMCTL_TIF_DL_EN 0x%08x/0x%08x",
			__func__,
			raw_readl(dev, dev->base, REG_CAMCTL_TIF_DL_EN),
			raw_readl(dev, dev->base_inner, REG_CAMCTL_TIF_DL_EN));
		dev_info(dev->dev, "%s: REG_CAMCTL_OTR_DL_EN 0x%08x/0x%08x",
			__func__,
			raw_readl(dev, dev->base, REG_CAMCTL_OTR_DL_EN),
			raw_readl(dev, dev->base_inner, REG_CAMCTL_OTR_DL_EN));
		dev_info(dev->dev, "%s: REG_CAMCTL2_TIF_DL_EN 0x%08x/0x%08x",
			__func__,
			raw_readl(dev, dev->ctl2_base, REG_CAMCTL2_TIF_DL_EN),
			raw_readl(dev, dev->ctl2_base_inner, REG_CAMCTL2_TIF_DL_EN));
		dev_info(dev->dev, "%s: REG_CAMCTL4_TIF_DL_EN 0x%08x/0x%08x",
			__func__,
			raw_readl(dev, dev->ctl4_base, REG_CAMCTL4_TIF_DL_EN),
			raw_readl(dev, dev->ctl4_base_inner, REG_CAMCTL4_TIF_DL_EN));
		dev_info(dev->dev, "%s: REG_CAMCTL5_TIF_DL_EN 0x%08x/0x%08x",
			__func__,
			raw_readl(dev, dev->ctl5_base, REG_CAMCTL5_TIF_DL_EN),
			raw_readl(dev, dev->ctl5_base_inner, REG_CAMCTL5_TIF_DL_EN));

		dev_info(dev->dev, "%s: check reg: before: SEP_VSIZE outer:%#x/ inner:%#x\n",
			__func__,
			raw_readl_relaxed(dev, dev->base, 0x1308),
			raw_readl_relaxed(dev, dev->base_inner, 0x1308));
	}
}

void stream_on(struct mtk_raw_device *dev, int on, bool reset_at_off)
{
	if (on) {
		/* toggle db before stream-on */
		enable_tg_db(dev, 0);
		enable_tg_db(dev, 1);
		set_tg_vfdata_en(dev, 1);
	} else {
		set_tg_vfdata_en(dev, 0);
		enable_tg_db(dev, 0);
		enable_tg_db(dev, 1);

		/* TODO: move reset_reg into initialize? */
		if (reset_at_off)
			reset_reg(dev);
	}
	//dev_info(dev->dev, "%s: %d\n", __func__, on);
}

static void dump_fifo_max(struct mtk_raw_device *dev)
{
	struct mtk_yuv_device *yuv = get_yuv_dev(dev);

	dev_info(dev->dev,
		 "[%s] raw%d - RAW_MAX_FIFO:0x%x YUV_MAX_FIFO:0x%x\n",
		 __func__, dev->id,
		 raw_readl_relaxed(dev, dev->dmatop_base, REG_CAMRAWDMATOP_MAX_FIFO_STATUS),
		 raw_readl_relaxed(dev, yuv->dmatop_base, REG_CAMYUVDMATOP_MAX_FIFO_STATUS));
}

static void dump_dmatop_slc(struct mtk_raw_device *dev, bool force, char *prefix)
{
	if (CAM_DEBUG_ENABLED(RAW_INT) || force) {
		dev_info(dev->dev,
			 "[%s][%s] raw%d - AXSLC_1/AXSLC_2/GID9_2/GID9_3:[in]%#x/%#x/%#x/%#x [out]%#x/%#x/%#x/%#x\n",
			 __func__, prefix, dev->id,
			 raw_readl_relaxed(dev, dev->dmatop_base_inner, REG_CAMRAWDMATOP_AXSLC_REGISTER_1),
			 raw_readl_relaxed(dev, dev->dmatop_base_inner, REG_CAMRAWDMATOP_AXSLC_REGISTER_2),
			 raw_readl_relaxed(dev, dev->dmatop_base_inner, REG_CAMRAWDMATOP_ISC_GID9_REGISTER_2),
			 raw_readl_relaxed(dev, dev->dmatop_base_inner, REG_CAMRAWDMATOP_ISC_GID9_REGISTER_3),
			 raw_readl_relaxed(dev, dev->dmatop_base, REG_CAMRAWDMATOP_AXSLC_REGISTER_1),
			 raw_readl_relaxed(dev, dev->dmatop_base, REG_CAMRAWDMATOP_AXSLC_REGISTER_2),
			 raw_readl_relaxed(dev, dev->dmatop_base, REG_CAMRAWDMATOP_ISC_GID9_REGISTER_2),
			 raw_readl_relaxed(dev, dev->dmatop_base, REG_CAMRAWDMATOP_ISC_GID9_REGISTER_3));
	}
}

static void dump_wla_2_0(struct mtk_raw_device *raw)
{
	struct mtk_cam_device *cam = raw->cam;
	mtk_cam_vcore_wla20_dbg_dump(cam);
}

static void dump_raw_slice_gals(struct mtk_raw_device *raw)
{
	/* TODO: update with DE requirement */
	static const u32 raw_debug_sel[] = {
		0x0, 0x1, 0x2, 0x3, 0x4, 0x1f,
	};

	static const u32 yuv_debug_sel[] = {
		0x1, 0xe,
	};

	struct mtk_cam_device *cam = raw->cam;
	struct mtk_yuv_device *yuv = get_yuv_dev(raw);
	void __iomem *dbg_sel;
	void __iomem *dbg_port;
	char str_buf[512];
	size_t str_buf_size;
	int i = 0;
	int n = 0;

	str_buf[0] = '\0';
	str_buf_size = sizeof(str_buf);

	switch (raw->id) {
	case RAW_A:
		dbg_sel  = cam->cam_rawa_base + REG_CAM_RAW_CAMSYS_DBG_SEL;
		dbg_port = cam->cam_rawa_base + REG_CAM_RAW_CAMSYS_DBG_BUS;
		break;
	case RAW_B:
		dbg_sel  = cam->cam_rawb_base + REG_CAM_RAW_CAMSYS_DBG_SEL;
		dbg_port = cam->cam_rawb_base + REG_CAM_RAW_CAMSYS_DBG_BUS;
		break;
	case RAW_C:
		dbg_sel  = cam->cam_rawc_base + REG_CAM_RAW_CAMSYS_DBG_SEL;
		dbg_port = cam->cam_rawc_base + REG_CAM_RAW_CAMSYS_DBG_BUS;
		break;
	default:
		dev_info(raw->dev, "%s unknown raw %d\n", __func__, raw->id);
		return;
	}

	for (i = 0; i < ARRAY_SIZE(raw_debug_sel); i++) {
		writel(raw_debug_sel[i], dbg_sel);
		n += scnprintf(str_buf + n, str_buf_size - n,
				"(sel 0x%08x port 0x%08x)",
				readl(dbg_sel), readl(dbg_port));
	}
	dev_info(raw->dev, "%s RAW: %s\n", __func__, str_buf);

	str_buf[0] = '\0';
	n = 0;

	switch (raw->id) {
	case RAW_A:
		dbg_sel  = cam->cam_yuva_base + REG_CAM_RAW_CAMSYS_DBG_SEL;
		dbg_port = cam->cam_yuva_base + REG_CAM_RAW_CAMSYS_DBG_BUS;
		break;
	case RAW_B:
		dbg_sel  = cam->cam_yuvb_base + REG_CAM_RAW_CAMSYS_DBG_SEL;
		dbg_port = cam->cam_yuvb_base + REG_CAM_RAW_CAMSYS_DBG_BUS;
		break;
	case RAW_C:
		dbg_sel  = cam->cam_yuvc_base + REG_CAM_RAW_CAMSYS_DBG_SEL;
		dbg_port = cam->cam_yuvc_base + REG_CAM_RAW_CAMSYS_DBG_BUS;
		break;
	default:
		dev_info(yuv->dev, "%s unknown yuv %d\n", __func__, yuv->id);
		return;
	}

	for (i = 0; i < ARRAY_SIZE(yuv_debug_sel); i++) {
		writel(yuv_debug_sel[i], dbg_sel);
		n += scnprintf(str_buf + n, str_buf_size - n,
				"(sel 0x%08x port 0x%08x)", readl(dbg_sel), readl(dbg_port));
	}
	dev_info(yuv->dev, "%s YUV: %s\n", __func__, str_buf);
}

static void dump_vcore_gals(struct mtk_raw_device *raw)
{
	struct mtk_cam_device *cam = raw->cam;
	mtk_cam_vcore_gals_dump(cam);
}

static void dump_dcm_status(struct mtk_raw_device *raw)
{
	struct mtk_cam_device *cam = raw->cam;
	struct mtk_yuv_device *yuv = get_yuv_dev(raw);

	dev_info(cam->dev, "%s RAW DCM status10/11/15 0x%08x 0x%08x 0x%08x\n",
		 __func__,
		 readl(raw->base + REG_CAMCTL_MOD10_DCM_STATUS),
		 readl(raw->base + REG_CAMCTL_MOD11_DCM_STATUS),
		 readl(raw->base + REG_CAMCTL_MOD15_DCM_STATUS));

	dev_info(cam->dev, "%s YUV DCM status10/11/15 0x%08x 0x%08x 0x%08x\n",
		 __func__,
		 readl(yuv->ctl2_base + REG_CAMCTL2_MOD10_DCM_STATUS),
		 readl(yuv->ctl2_base + REG_CAMCTL2_MOD11_DCM_STATUS),
		 readl(yuv->ctl2_base + REG_CAMCTL2_MOD15_DCM_STATUS));
}

static void dump_pmrg_reg(struct mtk_raw_device *raw)
{
	/* pmrg r6 + rcnc_r18/r1 */
	mtk_cam_dump_raw_pmrg_debug(raw, "PMRG_R6", REG_PMRG_R6_BASE);
	mtk_cam_dump_rcnc_debug(raw, "RCNC_R18", REG_RCNC_R18_BASE);
	mtk_cam_dump_rcnc_debug(raw, "RCNC_R1", REG_RCNC_R1_BASE);

	/* pmrg_r1 */
	mtk_cam_dump_yuv_pmrg_debug(raw, "PMRG_R1", REG_PMRG_R1_BASE);
}

void raw_enable_skip_buffer(struct mtk_raw_device *raw_dev,
			    unsigned int first_tag,
			    unsigned int last_tag)
{
	u32 val;

	if (!is_skip_buffer_enabled())
		return;

	val = 0;
	SET_FIELD(&val, CAMCTL_SKIP_BUF_DC_STAG_1ST_EXP_SRC, first_tag);
	SET_FIELD(&val, CAMCTL_SKIP_BUF_DC_STAG_LAST_EXP_SRC, last_tag);
	SET_FIELD(&val, CAMCTL_SKIP_BUF_PROCESS_EN, 1);
	raw_writel(val, raw_dev, raw_dev->base, REG_CAMCTL_SKIP_BUF_CTL);
	raw_writel(0, raw_dev, raw_dev->base, REG_CAMCTL_SKIP_BUF_AFR_CTL);

	/* the 1st CQ is applied */
	dev_info(raw_dev->dev,
		"%s first/last:%#x/%#x SKIP_BUF_CTL/AFR_CTL:%#x/%#x INT20_EN:%#x",
		__func__, first_tag, last_tag,
		raw_readl(raw_dev, raw_dev->base, REG_CAMCTL_SKIP_BUF_CTL),
		raw_readl(raw_dev, raw_dev->base, REG_CAMCTL_SKIP_BUF_AFR_CTL),
		raw_readl(raw_dev, raw_dev->base, REG_CAMCTL_INT20_EN));
}

int rawi_r2_slc_config(struct mtk_raw_device *raw_dev, int bid, bool enable)
{
	struct mtk_cam_hsf_id_info hsf_info;

	qof_mtcmos_raw_voter(raw_dev, true);

	hsf_info.enable = enable;
	hsf_info.with_discard = bid;
	hsf_info.port_id = SLC_PORT_RAWI_R2;
	mtk_cam_hsf_slc_config(raw_dev, hsf_info);  /* update AXSLC/BID/GID in HSF */

	dump_dmatop_slc(raw_dev, false, "r2_slc");

	qof_mtcmos_raw_voter(raw_dev, false);

	return 0;
}

int rawi_r5_slc_config(struct mtk_raw_device *raw_dev, int bid, bool enable)
{
	struct mtk_cam_hsf_id_info hsf_info;

	qof_mtcmos_raw_voter(raw_dev, true);

	hsf_info.enable = enable;
	hsf_info.with_discard = bid;
	hsf_info.port_id = SLC_PORT_RAWI_R5;
	mtk_cam_hsf_slc_config(raw_dev, hsf_info);  /* update AXSLC/BID/GID in HSF */

	dump_dmatop_slc(raw_dev, false, "r5_slc");

	qof_mtcmos_raw_voter(raw_dev, false);

	return 0;
}

void immediate_stream_off(struct mtk_raw_device *dev)
{
	if (WARN_ON_ONCE(1))
		dev_info(dev->dev, "not ready\n");
}

void m2m_update_sof_state(struct mtk_raw_device *dev)
{
	int cookie;

	/* update fsm's cookie_inner since m2m flow has no sof to update it */
	cookie = raw_readl(dev, dev->base_inner, REG_FRAME_IDX);
	engine_fsm_sof(&dev->fsm, cookie, cookie, 0, NULL);

	engine_handle_sof(&dev->cq_ref,
			  bit_map_bit(MAP_HW_RAW, dev->id),
			  cookie);
}

static inline void trigger_rawi(struct mtk_raw_device *dev, u32 val)
{
	//dev_info(dev->dev, "%s: 0x%x\n", __func__, val);
	raw_writel(val, dev, dev->base, REG_CAMCTL_RAW_TRIG);
}

void trigger_rawi_r2(struct mtk_raw_device *dev)
{
	trigger_rawi(dev, FBIT(CAMCTL_RAWI_R2_TRIG));
}

void trigger_rawi_r5(struct mtk_raw_device *dev)
{
	trigger_rawi(dev, FBIT(CAMCTL_RAWI_R5_TRIG));
}

static __maybe_unused bool is_rawi_ufdi_rdone_zero(struct mtk_raw_device *dev)
{
	u32 rawi_r2_dbg, ufdi_r2_dbg, rawi_r5_dbg, ufdi_r5_dbg;
	void __iomem *dbg_sel  = dev->dmatop_base + REG_CAMRAWDMATOP_DMA_DBG_SEL;
	void __iomem *dbg_port = dev->dmatop_base + REG_CAMRAWDMATOP_DMA_DBG_PORT;

	writel(dbg_RAWI_R2[4].debug_sel, dbg_sel);
	rawi_r2_dbg = readl(dbg_port);
	writel(dbg_UFDI_R2[4].debug_sel, dbg_sel);
	ufdi_r2_dbg = readl(dbg_port);
	writel(dbg_RAWI_R5[4].debug_sel, dbg_sel);
	rawi_r5_dbg = readl(dbg_port);
	writel(dbg_UFDI_R5[4].debug_sel, dbg_sel);
	ufdi_r5_dbg = readl(dbg_port);

	if (rawi_r2_dbg & BIT(19) && ufdi_r2_dbg & BIT(19) &&
	    rawi_r5_dbg & BIT(19) && ufdi_r5_dbg & BIT(19))
		return true;

	return false;
}

#define SOFT_RST_STAT_RAW_DMA 0x1FFF
#define SOFT_RST_STAT_YUV_DMA 0x7FF
#define SOFT_RST_STAT_CQ_DMA 0xF
static __maybe_unused bool is_all_dma_idle(struct mtk_raw_device *dev)
{
	struct mtk_yuv_device *yuv = get_yuv_dev(dev);

	u32 raw_rst_stat =
		raw_readl(dev, dev->dmatop_base, REG_CAMRAWDMATOP_DMA_SOFT_RST_STAT);
	u32 yuv_rst_stat =
		raw_readl(dev, yuv->dmatop_base, REG_CAMYUVDMATOP_DMA_SOFT_RST_STAT);
	u32 cq_rst_stat =
		raw_readl(dev, dev->dmatop_base, REG_CQDMATOP_DMA_SOFT_RST_STAT);

	return ((raw_rst_stat & SOFT_RST_STAT_RAW_DMA) == SOFT_RST_STAT_RAW_DMA) &&
		((yuv_rst_stat & SOFT_RST_STAT_YUV_DMA) == SOFT_RST_STAT_YUV_DMA) &&
		((cq_rst_stat & SOFT_RST_STAT_CQ_DMA) == SOFT_RST_STAT_CQ_DMA);
}

static void dump_dma_soft_rst_stat(struct mtk_raw_device *dev)
{
	struct mtk_yuv_device *yuv = get_yuv_dev(dev);

	int raw_rst_stat =
		raw_readl(dev, dev->dmatop_base, REG_CAMRAWDMATOP_DMA_SOFT_RST_STAT);
	int yuv_rst_stat =
		raw_readl(dev, yuv->dmatop_base, REG_CAMYUVDMATOP_DMA_SOFT_RST_STAT);
	int cq_rst_stat =
		raw_readl(dev, dev->dmatop_base, REG_CQDMATOP_DMA_SOFT_RST_STAT);

	dev_info(dev->dev, "%s: rst_stat: raw 0x%08x yuv 0x%08x cq 0x%08x\n",
		 __func__, raw_rst_stat, yuv_rst_stat, cq_rst_stat);
}

void reset(struct mtk_raw_device *dev)
{
	int sw_ctl;
	u32 mod12_en, val, soft_rst;
	int ret;

	dev_info(dev->dev, "%s, start+", __func__);

	/* Disable all DMA DCM before reset */
	raw_writel(0xffffffff, dev, dev->base, REG_CAMCTL_MOD10_DCM_DIS);
	raw_writel(0xffffffff, dev, dev->base, REG_CAMCTL_MOD11_DCM_DIS);
	raw_writel(0xffffffff, dev, dev->base, REG_CAMCTL_MOD12_DCM_DIS);
	raw_writel(0xffffffff, dev, dev->ctl2_base, REG_CAMCTL2_MOD11_DCM_DIS);
	raw_writel(0xffffffff, dev, dev->ctl5_base, REG_CAMCTL5_MOD25_DCM_DIS);

	/* enable CQI_R1 ~ R4 before reset and make sure loaded to inner */
	mod12_en = raw_readl(dev, dev->base, REG_CAMCTL_MOD12_EN);
	val = mod12_en |
	      FBIT(CAMCTL_CQI_R1_EN) | FBIT(CAMCTL_CQI_R2_EN) |
	      FBIT(CAMCTL_CQI_R3_EN) | FBIT(CAMCTL_CQI_R4_EN);
	raw_writel(val, dev, dev->base, REG_CAMCTL_MOD12_EN);
	raw_writel(val, dev, dev->base_inner, REG_CAMCTL_MOD12_EN);
	if (CAM_DEBUG_ENABLED(RAW_CG))
		dev_info(dev->dev, "%s mod12_en/val:%#x/%#x\n", __func__, mod12_en, val);

	raw_writel(0, dev, dev->base, REG_CAMCTL_SW_RST_CTL);
	raw_writel(FBIT(CAMCTL_SW_RST_TRIG), dev, dev->base, REG_CAMCTL_SW_RST_CTL);
	wmb(); /* make sure committed */

	ret = readx_poll_timeout(readl,
				 dev->base + REG_CAMCTL_SW_RST_ST, sw_ctl,
				 sw_ctl & FBIT(CAMCTL_SW_RST_ST) || is_all_dma_idle(dev),
				 50 /* delay, us */,
				 5000 /* timeout, us */);
	if (ret < 0) {
		dump_dma_soft_rst_stat(dev);
		dev_info(dev->dev, "%s: error: timeout!\n", __func__);
		qof_mtcmos_raw_voter(dev, true);
		raw_dump_debug_ufbc_status(dev);
		qof_mtcmos_raw_voter(dev, false);
		dump_wla_2_0(dev);
		dump_raw_slice_gals(dev);
		dump_vcore_gals(dev);
		mtk_smi_dbg_hang_detect("camsys-raw");
		goto RESET_FAILURE;
	}

	/* DEBUG use */
	soft_rst = raw_readl(dev, dev->dmatop_base, REG_CAMRAWDMATOP_DMA_SOFT_RST_STAT);
	if (!(soft_rst & BIT(0)) || !(soft_rst & BIT(2))) {
		/* NOTE: BIT(0) RAWI/UFDI_r2, BIT(2) RAWI/UFDI_r5 */
		dev_info(dev->dev,
			"%s, soft_rst 0x%x, rawi/ufdi may not idle",
			__func__, soft_rst);
		// qof_mtcmos_raw_voter(dev, true);
		// raw_dump_debug_ufbc_status(dev);
		// raw_dump_debug_cqi_status(dev);
		// qof_mtcmos_raw_voter(dev, false);
	}

	reset_error_handling(dev);
	/* do hw rst */
	raw_writel(FBIT(CAMCTL_HW_RST), dev, dev->base, REG_CAMCTL_SW_RST_CTL);
	raw_writel(0, dev, dev->base, REG_CAMCTL_SW_RST_CTL);

	set_dl_en(dev);

RESET_FAILURE:
	/* write original val back */
	raw_writel(mod12_en, dev, dev->base, REG_CAMCTL_MOD12_EN);
	raw_writel(mod12_en, dev, dev->base_inner, REG_CAMCTL_MOD12_EN);

	/* Enable all DMA DCM back */
	raw_writel(0x0, dev, dev->base, REG_CAMCTL_MOD10_DCM_DIS);
	raw_writel(0x0, dev, dev->base, REG_CAMCTL_MOD11_DCM_DIS);
	raw_writel(0x0, dev, dev->base, REG_CAMCTL_MOD12_DCM_DIS);
	raw_writel(0x0, dev, dev->ctl2_base, REG_CAMCTL2_MOD11_DCM_DIS);
	raw_writel(0x0, dev, dev->ctl5_base, REG_CAMCTL5_MOD25_DCM_DIS);

	wmb(); /* make sure committed */
}

int mtk_cam_raw_reset_msgfifo(struct mtk_raw_device *dev)
{
	atomic_set(&dev->is_fifo_overflow, 0);
	return kfifo_init(&dev->msg_fifo, dev->msg_buffer, dev->fifo_size);
}

static int push_msgfifo(struct mtk_raw_device *dev,
			struct mtk_camsys_irq_info *info)
{
	int len;

	if (unlikely(kfifo_avail(&dev->msg_fifo) < sizeof(*info))) {
		atomic_set(&dev->is_fifo_overflow, 1);
		return -1;
	}

	len = kfifo_in(&dev->msg_fifo, info, sizeof(*info));
	WARN_ON(len != sizeof(*info));

	return 0;
}

/* Frame IRQ Error Mask */
#define INT_ST_MASK_CAM_ERR_FRAME				\
	(FBIT(CAMCTL_DMA_ERR_ST)			|	\
	 FBIT(CAMCTL_CFG_SW_INCOMP_INT_ST))

/* CQ IRQ Error Mask */
#define INT_ST_MASK_CAM_ERR_CQ					\
	(FBIT(CAMCTL_CQ_MAX_START_DLY_SMALL_INT_ST)	|	\
	 FBIT(CAMCTL_CQ_MAX_START_DLY_ERR_INT_ST)	|	\
	 FBIT(CAMCTL_CQ_MAIN_CODE_ERR_ST)		|	\
	 FBIT(CAMCTL_CQ_DB_LOAD_ERR_ST)			|	\
	 FBIT(CAMCTL_CQ_MAIN_VS_ERR_ST)			|	\
	 FBIT(CAMCTL_CQ_TRIG_DLY_INT_ST)		|	\
	 FBIT(CAMCTL_CQ_SUB_CODE_ERR_ST)		|	\
	 FBIT(CAMCTL_CQ_SUB_VS_ERR_ST))

#define CQ_ERR_TO_BE_HANDLED	\
	(FBIT(CAMCTL_CQ_MAIN_CODE_ERR_ST)		|	\
	 FBIT(CAMCTL_CQ_MAIN_VS_ERR_ST)			|	\
	 FBIT(CAMCTL_CQ_SUB_CODE_ERR_ST)		|	\
	 FBIT(CAMCTL_CQ_SUB_VS_ERR_ST))

/* TG IRQ Error Mask */
#define INT_ST_MASK_CAM_ERR_TG1					\
	(FBIT(CAMCTL_TG_OVRUN_ST)			|	\
	 FBIT(CAMCTL_TG_GRABERR_ST)			|	\
	 FBIT(CAMCTL_TG_SOF_DROP_ST))

/* dcif IRQ Error Mask */
#define INT_ST_MASK_CAM_ERR_DCIF				\
	(FBIT(CAMCTL_P1_OTF_INCOMP_INT_STX)		|	\
	 FBIT(CAMCTL_DCIF_INCOMP_INT_STX)		|	\
	 FBIT(CAMCTL_SKIP_BUF_P1_SKIP_INCOMP_INT_STX)	|	\
	 FBIT(CAMCTL_P1_SKIP_FRAME_DC_STAG_INT_STX))

#define RING_BUFFER_OFL_MASK \
	(FBIT(CAMCTL_UFDI_R5_RING_BUFFER_OVERFLOW_ST)		|	\
	 FBIT(CAMCTL_RAWI_R5_RING_BUFFER_OVERFLOW_ST)		|	\
	 FBIT(CAMCTL_UFDI_R3_RING_BUFFER_OVERFLOW_ST)		|	\
	 FBIT(CAMCTL_RAWI_R3_RING_BUFFER_OVERFLOW_ST)		|	\
	 FBIT(CAMCTL_UFDI_R2_RING_BUFFER_OVERFLOW_ST)		|	\
	 FBIT(CAMCTL_RAWI_R2_RING_BUFFER_OVERFLOW_ST))

static void raw_handle_tg_grab_err(struct mtk_raw_device *raw_dev,
				   unsigned int fh_cookie);
static void raw_handle_dma_err(struct mtk_raw_device *raw_dev,
			       unsigned int fh_cookie);
static void raw_handle_tg_overrun_err(struct mtk_raw_device *raw_dev,
				      unsigned int fh_cookie);

static void raw_handle_cq_error(struct mtk_raw_device *raw_dev,
				unsigned int fh_cookie);

static void raw_handle_yuv_dma_err(struct mtk_raw_device *raw_dev,
				   unsigned int fh_cookie);

static int raw_handle_error(struct mtk_raw_device *raw_dev,
			     struct mtk_camsys_irq_info *data)
{
	int err_status = data->e.err_status;  /* TODO(jyun): check overlap issue */
	int err_status2 = data->e.err_status2;
	int ret = 0;
	unsigned int fh_cookie = data->frame_idx_inner;

	if (err_status2 & FBIT(CAMCTL2_DMA_ERR_ST))
		raw_handle_yuv_dma_err(raw_dev, fh_cookie);

	if (err_status & FBIT(CAMCTL_DMA_ERR_ST))
		raw_handle_dma_err(raw_dev, fh_cookie);

	if (err_status & FBIT(CAMCTL_TG_GRABERR_ST))
		raw_handle_tg_grab_err(raw_dev, fh_cookie);

	if (err_status & FBIT(CAMCTL_TG_OVRUN_ST))
		raw_handle_tg_overrun_err(raw_dev, fh_cookie);

	if (err_status & CQ_ERR_TO_BE_HANDLED) {
		raw_handle_cq_error(raw_dev, fh_cookie);
		ret = 1; /* force frame error */
	}

	dev_info(raw_dev->dev,
		"%s: ts:%llu err_status/2:%#x/%#x, fh_cookie:%#x\n",
		__func__, data->ts_ns,
		err_status, err_status2, fh_cookie);

	return ret;
}

static bool raw_dump_debug_ufbc_status(struct mtk_raw_device *dev)
{
	u32 ufd_r2_sel10_val;

	mtk_cam_dump_ufd_debug(dev, "UFD_R2", REG_UFD_R2_BASE);
	mtk_cam_dump_ufd_debug(dev, "UFD_R5", REG_UFD_R5_BASE);
	mtk_cam_dump_dma_debug(dev,
			       dev->dmatop_base, /* DMATOP_BASE */
			       "RAWI_R2",
			       dbg_RAWI_R2, ARRAY_SIZE(dbg_RAWI_R2));
	mtk_cam_dump_dma_debug(dev,
			       dev->dmatop_base, /* DMATOP_BASE */
			       "UFDI_R2",
			       dbg_UFDI_R2, ARRAY_SIZE(dbg_UFDI_R2));
	mtk_cam_dump_dma_debug(dev,
			       dev->dmatop_base, /* DMATOP_BASE */
			       "RAWI_R5",
			       dbg_RAWI_R5, ARRAY_SIZE(dbg_RAWI_R5));
	mtk_cam_dump_dma_debug(dev,
			       dev->dmatop_base, /* DMATOP_BASE */
			       "UFDI_R5",
			       dbg_UFDI_R5, ARRAY_SIZE(dbg_UFDI_R5));

	writel(0x10, dev->base + REG_UFD_R2_BASE + UFD_DBG_DEBUG_SEL);
	ufd_r2_sel10_val = readl(dev->base + REG_UFD_R2_BASE + UFD_DBG_DEBUG_DATA);

	return (ufd_r2_sel10_val != 0);
}

static void raw_dump_debug_cqi_status(struct mtk_raw_device *dev)
{
	/* CAM_CQDMA_TOP addr */
	mtk_cam_dump_cq_dma_debug(dev,
				  dev->dmatop_base,
				  "CQI_R1",
				  dbg_CQI_R1, ARRAY_SIZE(dbg_CQI_R1));
	mtk_cam_dump_cq_dma_debug(dev,
				  dev->dmatop_base,
				  "CQI_R2",
				  dbg_CQI_R2, ARRAY_SIZE(dbg_CQI_R2));
	mtk_cam_dump_cq_dma_debug(dev,
				  dev->dmatop_base,
				  "CQI_R3",
				  dbg_CQI_R3, ARRAY_SIZE(dbg_CQI_R3));
	mtk_cam_dump_cq_dma_debug(dev,
				  dev->dmatop_base,
				  "CQI_R4",
				  dbg_CQI_R4, ARRAY_SIZE(dbg_CQI_R4));
}

static void raw_dump_debug_lsci_status(struct mtk_raw_device *dev)
{
	mtk_cam_dump_lsc_debug(dev);
	mtk_cam_dump_dma_debug(dev,
			       dev->dmatop_base, /* DMATOP_BASE */
			       "LSCI_R1",
			       dbg_LSCI_R1, ARRAY_SIZE(dbg_LSCI_R1));
}

static void raw_trigger_error(struct mtk_raw_device *raw_dev,
			      unsigned int fh_cookie, char *msg)
{
	do_engine_callback(raw_dev->engine_cb, trigger_error,
			   raw_dev->cam, CAMSYS_ENGINE_RAW,
			   raw_dev->id, fh_cookie, msg);
}

#define MAX_SKIP_BUF_CNT 10
static int raw_handle_skip_buffer(struct mtk_raw_device *raw_dev,
				  struct mtk_camsys_irq_info *data)
{
	unsigned int fh_cookie = data->frame_idx_inner;
	int cnt, check_isr_event = 0;

	cnt = ++raw_dev->skip_buffer_handle_cnt;

	/* if db_load is executed, the frame_idx_inner is not reliable */
	/* dump job at Frame ID recorded (SOF) */
	if(data->e.err_status & FBIT(CAMCTL_P1_OTF_INCOMP_INT_STX)) {
		if (cnt == (MAX_SKIP_BUF_CNT * raw_dev->subsample_ratio)) {
			raw_trigger_error(raw_dev, fh_cookie, MSG_DEQUE_ERROR);
			goto ERR_EXIT;
		}
	}

	if(data->e.err_status & FBIT(CAMCTL_DCIF_INCOMP_INT_STX)) {
		if (cnt == MAX_SKIP_BUF_CNT) {
			raw_trigger_error(raw_dev, fh_cookie, MSG_DC_INCOMP);
			goto ERR_EXIT;
		}
	}

	if(data->e.err_status & FBIT(CAMCTL_P1_SKIP_FRAME_DC_STAG_INT_STX)) {
		if (cnt == MAX_SKIP_BUF_CNT) {
			raw_trigger_error(raw_dev, fh_cookie, MSG_OVER_MAX_P1_DELAY);
			goto ERR_EXIT;
		}
		check_isr_event = 1;
	}

	if(data->e.err_status & FBIT(CAMCTL_SKIP_BUF_P1_SKIP_INCOMP_INT_STX)) {
		if (cnt == MAX_SKIP_BUF_CNT * 2) {
			raw_trigger_error(raw_dev, fh_cookie, MSG_DC_MIXED_ERROR);
			goto ERR_EXIT;
		}
	}

ERR_EXIT:
	dev_info(raw_dev->dev,
		"%s: ts:%llu type:%#x status:%#x fh_cookie_inner:%#x check_isr:%d cnt:%d\n",
		__func__, data->ts_ns, data->irq_type, data->e.err_status, fh_cookie,
		check_isr_event, cnt);
	return check_isr_event;
}

static void raw_handle_ringbuffer_ofl(struct mtk_raw_device *raw,
				      struct mtk_camsys_irq_info *data)
{
	unsigned int fh_cookie = data->frame_idx_inner;

	dev_info(raw->dev, "%s: fh_cookie: 0x%x, chasing_status 0x%x, 0x%x line_cnt:0x%x 0x%x 0x%x 0x%x\n",
		 __func__, fh_cookie,
		 raw_readl_relaxed(raw, raw->dmatop_base, REG_CAMRAWDMATOP_DC_DBG_CHASING_STATUS),
		 raw_readl_relaxed(raw, raw->dmatop_base, REG_CAMRAWDMATOP_DC_DBG_CHASING_STATUS2),
		 raw_readl_relaxed(raw, raw->dmatop_base, REG_CAMRAWDMATOP_DC_DBG_LINE_CNT_RAWI_R2),
		 raw_readl_relaxed(raw, raw->dmatop_base, REG_CAMRAWDMATOP_DC_DBG_LINE_CNT_UFDI_R2),
		 raw_readl_relaxed(raw, raw->dmatop_base, REG_CAMRAWDMATOP_DC_DBG_LINE_CNT_RAWI_R5),
		 raw_readl_relaxed(raw, raw->dmatop_base, REG_CAMRAWDMATOP_DC_DBG_LINE_CNT_UFDI_R5));

	WRAP_AEE_EXCEPTION(MSG_RINGBUFFER_OFL, dev_name(raw->dev));
}

static bool is_sub_sample_sensor_timing(struct mtk_raw_device *dev)
{
	return dev->cur_vsync_idx >= dev->set_sensor_idx;
}

static bool is_sub_sample_last_frame(struct mtk_raw_device *dev)
{
	return dev->cur_vsync_idx == dev->subsample_ratio - 1;
}

static bool is_rawi_r5_read_done(struct mtk_raw_device *dev)
{
	u32 rawi_r5_line_cnt = raw_readl_relaxed(dev, dev->dmatop_base,
			REG_CAMRAWDMATOP_DC_DBG_LINE_CNT_RAWI_R5);

	return (READ_FIELD(rawi_r5_line_cnt, CAMRAWDMATOP_DC_DBG_W_LINE_CNT_RAWI_R5) - 1) ==
		READ_FIELD(rawi_r5_line_cnt, CAMRAWDMATOP_DC_DBG_R_LINE_CNT_RAWI_R5);
}

static irqreturn_t mtk_irq_raw_yuv(int irq, void *data)
{
	struct mtk_raw_device *raw = (struct mtk_raw_device *)data;
	struct mtk_yuv_device *yuv = get_yuv_dev(raw);
	struct device *dev = raw->dev;
	struct mtk_camsys_irq_info irq_info;
	/* ctl part */
	unsigned int frame_idx, frame_idx_inner, basic_frame_idx, basic_frame_idx_inner;
	unsigned int frame_status, tg1_status, cq_status, dcif_status, lock_sof_sel;
	unsigned int frame_e_status, tg1_e_status, cq_e_status, dcif_e_status;
	unsigned int dma_ofl_status, dmao_done_status, dmai_done_status;
	unsigned int dma_ufl_status;
	unsigned int tg_cnt, err_status;
	/* ctl2 part */
	unsigned int frame_status_2, err_status_2, wdma_done_status_2;
	unsigned int dma_ofl_status_2;
	/* ctl5 part */
	unsigned int wdma_done_status_5, dma_ofl_status_5;
	bool wake_thread = 0;

	/* ctl5 part */
	wdma_done_status_5 =
		raw_readl_relaxed(raw, yuv->ctl5_base, REG_CAMCTL5_INT2_STATUS);
	dma_ofl_status_5 =
		raw_readl_relaxed(raw, yuv->ctl5_base, REG_CAMCTL5_INT5_STATUS);

	if (unlikely(CAM_DEBUG_ENABLED(RAW_INT)))
		dev_info(yuv->dev,
			"CTL5-INT: 2/5:%#x/%#x\n",
			wdma_done_status_5, dma_ofl_status_5);
	/* ctl5 trace */

	/* ctl2 part */
	frame_status_2 =
		raw_readl_relaxed(raw, yuv->ctl2_base, REG_CAMCTL2_INT17_STATUS);
	wdma_done_status_2 =
		raw_readl_relaxed(raw, yuv->ctl2_base, REG_CAMCTL2_INT2_STATUS);
	dma_ofl_status_2 =
		raw_readl_relaxed(raw, yuv->ctl2_base, REG_CAMCTL2_INT5_STATUS);

	err_status_2 = frame_status_2 & FBIT(CAMCTL2_DMA_ERR_ST);

	if (unlikely(CAM_DEBUG_ENABLED(RAW_INT)))
		dev_info(yuv->dev,
			"CTL2-INT: 17/2/5:%#x(err:%#x)/%#x/%#x\n",
			frame_status_2, err_status_2,
			wdma_done_status_2, dma_ofl_status_2);

	/* ctl2 trace */
	trace_yuv_irq(yuv->dev, frame_status_2, wdma_done_status_2);
	trace_raw_dma_status(yuv->dev, frame_status_2, dma_ofl_status_2);


	/* raw part */
	dmao_done_status = raw_readl_relaxed(raw, raw->base, REG_CAMCTL_INT2_STATUS);
	dmai_done_status = raw_readl_relaxed(raw, raw->base, REG_CAMCTL_INT3_STATUS);
	dma_ofl_status	 = raw_readl_relaxed(raw, raw->base, REG_CAMCTL_INT5_STATUS);
	dma_ufl_status	 = raw_readl_relaxed(raw, raw->base, REG_CAMCTL_INT6_STATUS);

	frame_status	 = raw_readl_relaxed(raw, raw->base, REG_CAMCTL_INT17_STATUS);
	tg1_status	 = raw_readl_relaxed(raw, raw->base, REG_CAMCTL_INT18_STATUS);
	dcif_status	 = raw_readl_relaxed(raw, raw->base, REG_CAMCTL_INT20_STATUS);
	cq_status	 = raw_readl_relaxed(raw, raw->base, REG_CAMCTL_INT21_STATUS);

	frame_idx	 = raw_readl_relaxed(raw, raw->base, REG_FRAME_IDX);
	frame_idx_inner	 = raw_readl_relaxed(raw, raw->base_inner, REG_FRAME_IDX);
	lock_sof_sel	 = raw_readl_relaxed(raw, raw->base, REG_CAMCTL_LOCK_SOF_SEL);
	tg_cnt		 = raw_readl_relaxed(raw, raw->base, REG_TG_INTER_ST);
	tg_cnt		 = (raw->tg_count & 0xffffff00) + ((tg_cnt & 0xff000000) >> 24);

	frame_e_status	 = frame_status & INT_ST_MASK_CAM_ERR_FRAME;
	tg1_e_status	 = tg1_status & INT_ST_MASK_CAM_ERR_TG1;
	cq_e_status	 = cq_status & INT_ST_MASK_CAM_ERR_CQ;
	dcif_e_status	 = dcif_status & INT_ST_MASK_CAM_ERR_DCIF;
	err_status	 = frame_e_status | tg1_e_status | cq_e_status;  /* TODO(jyun): check bit mask overlap */

	if (unlikely(CAM_DEBUG_ENABLED(RAW_INT)))
		dev_info(dev,
			"RAW-INT: 17/18/20/21/2/3/5/6 %#x(err:%#x)/%#x/%#x/%#x/%#x/%#x/%#x/%#x lock:%#x, in:%#x out:%#x\n",
			frame_status, err_status, tg1_status, dcif_status, cq_status,
			dmao_done_status, dmai_done_status, dma_ofl_status, dma_ufl_status,
			lock_sof_sel, frame_idx_inner, frame_idx);

	irq_info.irq_type = 0;
	irq_info.frame_idx = frame_idx;
	irq_info.frame_idx_inner = frame_idx_inner;
	irq_info.fbc_empty = 0;
	irq_info.sub_f_chk = !!atomic_read(&raw->sub_f_chk_cnt);
	irq_info.ts_ns = ktime_get_boottime_ns();
	irq_info.hw_p1_done_cnt =
		raw_readl_relaxed(raw, raw->base, REG_CAMCTL_SKIP_BUF_CNT_ST);

	/* CQ done */
	if (cq_status & FBIT(CAMCTL_CQ_THR0_DONE_ST)) {
		raw->pending_cq_count++;
		if (raw->is_timeshared) {
			irq_info.irq_type |= 1 << CAMSYS_IRQ_SETTING_DONE;
		} else if (raw->cq_ref != NULL) {
			long mask = bit_map_bit(MAP_HW_RAW, raw->id);

			if (engine_handle_cq_done(&raw->cq_ref, mask)) {
				irq_info.irq_type |= 1 << CAMSYS_IRQ_SETTING_DONE;
				qof_dump_voter(raw);
				qof_dump_power_state(raw);
			}
		}
	}

	/* DMAO done, only for AFO */
	if (wdma_done_status_5 & FBIT(CAMCTL5_AFO_R1_DONE_ST)) {
		irq_info.irq_type |= 1 << CAMSYS_IRQ_AFO_DONE;
		/* enable AFO_DONE_EN at backend manually */
	}

	/* must handle skip before SOF */
	if (unlikely(dcif_e_status &&
		     seq_from_fh_cookie(irq_info.frame_idx_inner) > raw->last_handle_frame)) {
		struct mtk_camsys_irq_info err_info;

		if ((dcif_e_status & FBIT(CAMCTL_P1_OTF_INCOMP_INT_STX)) ||
		    (dcif_e_status & FBIT(CAMCTL_DCIF_INCOMP_INT_STX))  ||
		    (dcif_e_status & FBIT(CAMCTL_SKIP_BUF_P1_SKIP_INCOMP_INT_STX)))
			atomic_set(&raw->read_skip_frame_id, 2);

		if (dcif_e_status & FBIT(CAMCTL_P1_SKIP_FRAME_DC_STAG_INT_STX)) {
			/* ctx id + seq id */
			err_info.skip_buf_frame_id[0] =
				raw_readl_relaxed(raw, raw->base, REG_CAMCTL_SKIP_BUF_ID);
			err_info.skip_buf_frame_id[1] =
				raw_readl_relaxed(raw, raw->base, REG_CAMCTL_SKIP_BUF_ID2);
			err_info.skip_buf_frame_id[2] =
				raw_readl_relaxed(raw, raw->base, REG_CAMCTL_SKIP_BUF_ID3);
			err_info.skip_buf_frame_id[3] =
				raw_readl_relaxed(raw, raw->base, REG_CAMCTL_SKIP_BUF_ID4);
		}

		err_info.irq_type = 1 << CAMSYS_IRQ_SKIP_BUFFER;
		err_info.ts_ns = irq_info.ts_ns;
		err_info.frame_idx = irq_info.frame_idx;
		err_info.frame_idx_inner = irq_info.frame_idx_inner;
		err_info.hw_p1_done_cnt = irq_info.hw_p1_done_cnt;
		err_info.e.err_status = dcif_e_status;

		if (push_msgfifo(raw, &err_info) == 0)
			wake_thread = 1;
	}

	if (dma_ufl_status & RING_BUFFER_OFL_MASK)
		irq_info.irq_type |= 1 << CAMSYS_IRQ_RINGBUFFER_OVERFLOW;
#ifdef DEBUG_WDMA
	if (wdma_done_status_2 & FBIT(CAMCTL2_TCYSO_R1_DONE_ST))
		irq_info.irq_type |= 1 << CAMSYS_IRQ_DEBUG_1;
#endif
	/* Frame done */
	if (frame_status & FBIT(CAMCTL_SW_PASS1_DONE_ST)) {
		irq_info.irq_type |= 1 << CAMSYS_IRQ_FRAME_DONE;
		qof_dump_trigger_cnt(raw);
		qof_dump_voter(raw);
		qof_dump_power_state(raw);
	}

	/* ois compensation */
	if (raw->ois_comp_en  &&
	    (dmao_done_status & FBIT(CAMCTL_FHO_R1_DONE_ST)))
		raw_writel(1, raw, raw->base, REG_CAMCTL_LOCK_SOF_SEL);

	/* Frame start */
	if ((tg1_status & FBIT(CAMCTL_TG_SOF_INT_ST)) /* OTF + SMVR */ ||
	    (!raw->sub_sensor_ctrl_en && dmao_done_status & FBIT(CAMCTL_FHO_R1_DONE_ST)) /* DC */ ||
	    (dcif_status & raw->target_dcif_cq_start) /* DC no enque */) {
		irq_info.irq_type |= 1 << CAMSYS_IRQ_FRAME_START;
		raw->sof_count++;
		raw->cur_vsync_idx = 0;
		raw->sub_sensor_applied = false;

		irq_info.skip_buf_frame_id[0] =
			raw_readl_relaxed(raw, raw->base, REG_CAMCTL_SKIP_BUF_ID);
		irq_info.skip_buf_frame_id[1] =
			raw_readl_relaxed(raw, raw->base, REG_CAMCTL_SKIP_BUF_ID2);
		irq_info.skip_buf_frame_id[2] =
			raw_readl_relaxed(raw, raw->base, REG_CAMCTL_SKIP_BUF_ID3);
		irq_info.skip_buf_frame_id[3] =
			raw_readl_relaxed(raw, raw->base, REG_CAMCTL_SKIP_BUF_ID4);

		if (atomic_read(&raw->read_skip_frame_id)) {
			atomic_dec(&raw->read_skip_frame_id);
			irq_info.check_skip = 1;
		}

		if (raw->pending_cq_count > 2)
			irq_info.check_skip = 1;

		if (frame_status & FBIT(CAMCTL_SW_ENQUE_ERR_ST))  /* not work w/ cq ready mask */
			irq_info.fbc_empty = 1;
		else if (dcif_status & FBIT(CAMCTL_DCIF_LAST_CQ_START_INT_ST))
			irq_info.fbc_empty = is_rawi_r5_read_done(raw);
		else
			irq_info.fbc_empty = 0;

		if (tg_cnt < raw->tg_count)
			raw->tg_count = tg_cnt + BIT(8);
		else
			raw->tg_count = tg_cnt;
		irq_info.tg_cnt = raw->tg_count;

		if (CAM_DEBUG_ENABLED(EXTISP_SW_CNT))
			irq_info.tg_cnt = raw->sof_count - 2;

		/* frame idx check */
		basic_frame_idx_inner =
			basic_readl_relaxed(raw, raw->base_inner, REG_FRAME_IDX);
		basic_frame_idx =
			basic_readl_relaxed(raw, raw->base, REG_FRAME_IDX);

		if ((basic_frame_idx_inner != irq_info.frame_idx_inner) ||
		    (basic_frame_idx != irq_info.frame_idx)) {
			/* should not happen */
			dev_info(dev, "F_idx[in/out] %#x/%#x -> %#x/%#x",
				irq_info.frame_idx_inner,
				irq_info.frame_idx,
				basic_frame_idx_inner,
				basic_frame_idx);
			irq_info.frame_idx_inner =
				max_t(int, irq_info.frame_idx_inner, basic_frame_idx_inner);
			irq_info.frame_idx =
				max_t(int, irq_info.frame_idx, basic_frame_idx);
		}

		engine_handle_sof(&raw->cq_ref,
				  bit_map_bit(MAP_HW_RAW, raw->id),
				  irq_info.frame_idx_inner);

		qof_dump_trigger_cnt(raw);
		qof_dump_voter(raw);
		qof_dump_power_state(raw);
	}

	/* DCIF main sof */
	if (dcif_status & FBIT(CAMCTL_DCIF_FIRST_SOF_INT_ST))
		irq_info.irq_type |= 1 << CAMSYS_IRQ_FRAME_START_DCIF_MAIN;

	/* Vsync interrupt */
	if (tg1_status & FBIT(CAMCTL_TG_VS_INT_ST))
		raw->vsync_count++;

	if (raw->sub_sensor_ctrl_en &&
	    (tg1_status & FBIT(CAMCTL_TG_VS_INT_ORG_ST)) &&
	    (raw->cur_vsync_idx >= 0)) {
		if (is_sub_sample_sensor_timing(raw) && !raw->sub_sensor_applied) {
			irq_info.irq_type |= 1 << CAMSYS_IRQ_TRY_SENSOR_SET;
			raw->sub_sensor_applied = true;
		}
		if (is_sub_sample_last_frame(raw) && irq_info.sub_f_chk) {
			raw->cur_vsync_idx = -1;
			irq_info.irq_type |= 1 << CAMSYS_IRQ_LAST_SUB_FRAME;
		}
		++raw->cur_vsync_idx;
	}

	if (irq_info.irq_type && !raw->is_slave) {
		if (push_msgfifo(raw, &irq_info) == 0)
			wake_thread = 1;
	}

	/* Check ISP error status */
	if (unlikely(err_status)) {
		struct mtk_camsys_irq_info err_info;

		err_info.irq_type = 1 << CAMSYS_IRQ_ERROR;
		err_info.ts_ns = irq_info.ts_ns;
		err_info.frame_idx = irq_info.frame_idx;
		err_info.frame_idx_inner = irq_info.frame_idx_inner;
		err_info.hw_p1_done_cnt = irq_info.hw_p1_done_cnt;
		err_info.e.err_status = err_status;

		if (push_msgfifo(raw, &err_info) == 0)
			wake_thread = 1;
	}

	if (unlikely(err_status_2)) {
		struct mtk_camsys_irq_info err_info;

		err_info.irq_type = 1 << CAMSYS_IRQ_ERROR;
		err_info.ts_ns = irq_info.ts_ns;
		err_info.frame_idx = irq_info.frame_idx;
		err_info.frame_idx_inner = irq_info.frame_idx_inner;
		err_info.hw_p1_done_cnt = irq_info.hw_p1_done_cnt;
		err_info.e.err_status2 = err_status_2;

		if (push_msgfifo(raw, &err_info) == 0)
			wake_thread = 1;
	}

	/* enable to debug fbc related */
	//if (debug_raw && debug_dump_fbc && (irq_status & SOF_INT_ST))
	//	mtk_cam_raw_dump_fbc(raw_dev->dev, raw_dev->base, raw_dev->yuv_base);

	/* trace */
	trace_raw_irq(dev, frame_idx_inner,
		      frame_status, tg1_status, cq_status,
		      dmao_done_status, dmai_done_status, dcif_status);
	trace_raw_dma_status(dev, frame_status, dma_ofl_status);

#ifdef NOT_READY
	if (MTK_CAM_TRACE_ENABLED(FBC) && (tg1_status & TG_VS_INT_ORG_ST)) {
#ifdef DUMP_FBC_SEL_OUTER
		// TODO: QOF: need RTC to read register
		MTK_CAM_TRACE(FBC, "frame %d FBC_SEL 0x% 8x/0x% 8x (outer)",
			irq_info.frame_idx_inner,
			raw_readl_relaxed(raw, raw->base, REG_CAMCTL_FBC_SEL),
			raw_readl_relaxed(raw, raw->yuv_base, REG_CAMCTL_FBC_SEL));
#endif
		// TODO: QOF: need RTC to read register
		mtk_cam_raw_dump_fbc(dev, raw->base, raw->yuv_base);
	}
#endif

	return wake_thread ? IRQ_WAKE_THREAD : IRQ_HANDLED;
}

static int raw_process_fsm(struct mtk_raw_device *raw_dev,
			   struct mtk_camsys_irq_info *irq_info,
			   int *recovered_done)
{
	struct engine_fsm *fsm = &raw_dev->fsm;
	int done_type, sof_type;
	int cookie_done;
	int ret;
	int recovered = 0, postponed = 0;

	sof_type = irq_info->irq_type &
		(BIT(CAMSYS_IRQ_FRAME_START) |
		 BIT(CAMSYS_IRQ_FRAME_START_DCIF_MAIN));
	done_type = irq_info->irq_type &
		(BIT(CAMSYS_IRQ_AFO_DONE) |
		 BIT(CAMSYS_IRQ_FRAME_DONE));

	if (done_type == BIT(CAMSYS_IRQ_AFO_DONE)) {
		/* special case: should not update state */
		ret = engine_fsm_partial_done(fsm, &cookie_done);
		if (!ret)
			irq_info->cookie_done = cookie_done;
	} else if (done_type) {

		ret = engine_fsm_hw_done(fsm, &cookie_done);
		if (ret > 0)
			irq_info->cookie_done = cookie_done;
		else if (sof_type && (irq_info->fbc_empty == 0))
			postponed = 1;
		else {
			/* handle for fake p1 done */
			dev_info_ratelimited(raw_dev->dev,
					     "warn: fake done in/out: %#x %#x, fsm: last_D/inner:%#x/%#x, hw_p1D:%#x last_f:%#x\n",
					     irq_info->frame_idx_inner,
					     irq_info->frame_idx,
					     fsm->latest_done,
					     fsm->inner,
					     irq_info->hw_p1_done_cnt,
					     raw_dev->last_handle_frame);
			irq_info->irq_type &= ~done_type;
			irq_info->cookie_done = 0;
			irq_info->trigger_cq_rdy = 1;
		}
	}

	if (irq_info->irq_type & BIT(CAMSYS_IRQ_FRAME_START))
		recovered = engine_fsm_sof(fsm, irq_info->frame_idx_inner,
					   irq_info->frame_idx,
					   irq_info->fbc_empty,
					   recovered_done);
	if (postponed) {
		irq_info->cookie_done = engine_update_for_done(fsm);
		dev_info(raw_dev->dev, "postponed sof in/out: 0x%x 0x%x\n",
			 irq_info->frame_idx_inner,
			 irq_info->frame_idx);
	}

	if (recovered)  /* p1 done irq missed */
		dev_info(raw_dev->dev, "skip or recovered done %#x in/out: %#x %#x\n",
			 *recovered_done,
			 irq_info->frame_idx_inner,
			 irq_info->frame_idx);

	return recovered;
}

#define LOG_THREADED_IRQ (100 * 1000000)
static irqreturn_t mtk_thread_irq_raw(int irq, void *data)
{
	struct mtk_raw_device *raw_dev = (struct mtk_raw_device *)data;
	struct mtk_camsys_irq_info irq_info;
	int recovered_done = 0, seq = 0;
	int do_recover;

	if (unlikely(atomic_cmpxchg(&raw_dev->is_fifo_overflow, 1, 0))) {
		dev_info(raw_dev->dev, "msg fifo overflow\n");
		WARN_ON(is_msg_fifo_overflow_warn_enabled());
	}

	while (kfifo_len(&raw_dev->msg_fifo) >= sizeof(irq_info)) {
		int len = kfifo_out(&raw_dev->msg_fifo, &irq_info, sizeof(irq_info));

		WARN_ON(len != sizeof(irq_info));

		if (irq_info.irq_type & BIT(CAMSYS_IRQ_FRAME_START) ||
		    irq_info.irq_type & BIT(CAMSYS_IRQ_SETTING_DONE) ||
		    irq_info.irq_type & BIT(CAMSYS_IRQ_DEBUG_1) ||
		    irq_info.irq_type & BIT(CAMSYS_IRQ_ERROR) ||
		    irq_info.irq_type & BIT(CAMSYS_IRQ_SKIP_BUFFER) ||
		    irq_info.irq_type & BIT(CAMSYS_IRQ_FRAME_DONE)) {
			char *str_buf;
			size_t str_buf_size;

			str_buf = raw_dev->str_debug_irq_data;
			str_buf_size = sizeof(raw_dev->str_debug_irq_data);
			memset(str_buf, 0, str_buf_size);

			if (raw_dev->log_en || CAM_DEBUG_ENABLED(CTRL)
			    /* ||(seq_from_fh_cookie(irq_info.frame_idx_inner) < 3 )*/)
				dev_info(raw_dev->dev,
					"ts=%llu irq %d, req:%#x/%#x td:%llu (%#x/%#x) sub_f_chk:%d re_cnt:%d qof:%#x hw_p1D:%#x pending_cq:%d last/pending_f:%d/%d\n",
					irq_info.ts_ns / 1000, irq_info.irq_type,
					irq_info.frame_idx_inner, irq_info.frame_idx,
					ktime_get_boottime_ns() - irq_info.ts_ns,
					raw_readl_relaxed(raw_dev, raw_dev->base_inner, REG_FRAME_IDX),
					raw_readl_relaxed(raw_dev, raw_dev->base, REG_FRAME_IDX),
					atomic_read(&raw_dev->sub_f_chk_cnt),
					atomic_read(&raw_dev->is_in_recovery),
					qof_on_off_cnt(raw_dev),
					irq_info.hw_p1_done_cnt,
					raw_dev->pending_cq_count,
					raw_dev->last_handle_frame,
					raw_dev->pending_max_frame);
			else
				scnprintf(str_buf, str_buf_size,
					"[%llu] ts=%llu irq %d, req:%#x/%#x td:%llu (%#x/%#x) sub_f_chk:%d re_cnt:%d qof:%#x hw_p1D:%#x pending_cq:%d last/pending_f:%d/%d",
					local_clock(),
					irq_info.ts_ns / 1000, irq_info.irq_type,
					irq_info.frame_idx_inner, irq_info.frame_idx,
					ktime_get_boottime_ns() - irq_info.ts_ns,
					raw_readl_relaxed(raw_dev, raw_dev->base_inner, REG_FRAME_IDX),
					raw_readl_relaxed(raw_dev, raw_dev->base, REG_FRAME_IDX),
					atomic_read(&raw_dev->sub_f_chk_cnt),
					atomic_read(&raw_dev->is_in_recovery),
					qof_on_off_cnt(raw_dev),
					irq_info.hw_p1_done_cnt,
					raw_dev->pending_cq_count,
					raw_dev->last_handle_frame,
					raw_dev->pending_max_frame);
		}

		/* error case */
		if (unlikely(irq_info.irq_type == (1 << CAMSYS_IRQ_ERROR))) {
			if (raw_handle_error(raw_dev, &irq_info)) {
				/* force frame error */
				do_engine_callback(raw_dev->engine_cb, isr_event,
						   raw_dev->cam,
						   CAMSYS_ENGINE_RAW, raw_dev->id,
						   &irq_info);
			}
			continue;
		}

		/* skip buffer case */
		if (unlikely(irq_info.irq_type == (1 << CAMSYS_IRQ_SKIP_BUFFER))) {
			if (seq_from_fh_cookie(irq_info.frame_idx_inner) <= raw_dev->last_handle_frame) {
				/* frame already handled */
				continue;
			}

			if (!raw_handle_skip_buffer(raw_dev, &irq_info))
				continue;
		}

		/* ringbuffer overflow case */
		if (unlikely(irq_info.irq_type & BIT(CAMSYS_IRQ_RINGBUFFER_OVERFLOW)))
			raw_handle_ringbuffer_ofl(raw_dev, &irq_info);

		/* normal case */
		do_recover = raw_process_fsm(raw_dev, &irq_info,
					     &recovered_done);

		/* REAL sw p1 done */
		if (irq_info.irq_type & (1 << CAMSYS_IRQ_FRAME_DONE)) {
			raw_dev->pending_cq_count--;
			reset_error_handling(raw_dev);
			if (atomic_read(&raw_dev->is_in_recovery) > 0)
				atomic_dec(&raw_dev->is_in_recovery);
		}

		/* handle isr */
		do_engine_callback(raw_dev->engine_cb, isr_event,
				   raw_dev->cam,
				   CAMSYS_ENGINE_RAW, raw_dev->id, &irq_info);

		seq = seq_from_fh_cookie(recovered_done);
		if (do_recover && seq && (seq > raw_dev->last_handle_frame)) {
			irq_info.irq_type = BIT(CAMSYS_IRQ_FRAME_DONE);
			irq_info.cookie_done = recovered_done;
			irq_info.force_error =
				is_skip_buffer_enabled() ||
				atomic_read(&raw_dev->is_in_recovery);
			dev_info(raw_dev->dev,
				"recovered done %#x in/out: %#x %#x force_err %d\n",
				recovered_done,
				irq_info.frame_idx_inner,
				irq_info.frame_idx,
				irq_info.force_error);

			reset_error_handling(raw_dev);
			raw_dev->pending_cq_count--;
			do_engine_callback(raw_dev->engine_cb, isr_event,
					   raw_dev->cam,
					   CAMSYS_ENGINE_RAW, raw_dev->id,
					   &irq_info);
		} else if (do_recover) {
			dev_info(raw_dev->dev,
				"SKIP recovered done %#x in/out: %#x %#x, seq:%#x/%#x, hw_p1D:%#x\n",
				recovered_done,
				irq_info.frame_idx_inner,
				irq_info.frame_idx,
				seq_from_fh_cookie(recovered_done),
				raw_dev->last_handle_frame,
				irq_info.hw_p1_done_cnt);
		}
	}

	return IRQ_HANDLED;
}

void mtk_raw_handle_masked_vsync(struct mtk_raw_device *raw_dev,
				 struct mtk_camsys_irq_info *irq_info)
{
	/* do not change the raw_dev info */

	/* frame number */
	irq_info->frame_idx =
		raw_readl_relaxed(raw_dev, raw_dev->base, REG_FRAME_IDX);
	irq_info->frame_idx_inner =
		raw_readl_relaxed(raw_dev, raw_dev->base_inner, REG_FRAME_IDX);

	/* no sw enque error for sw recovery */

	engine_handle_sof(&raw_dev->cq_ref,
			  bit_map_bit(MAP_HW_RAW, raw_dev->id),
			  irq_info->frame_idx_inner);

	do_engine_callback(raw_dev->engine_cb, isr_event,
			   raw_dev->cam, CAMSYS_ENGINE_RAW,
			   raw_dev->id, irq_info);
}

#define MAX_RETRY_SENSOR_CNT 2
static void raw_handle_tg_grab_err(struct mtk_raw_device *raw_dev,
				   unsigned int fh_cookie)
{
	int cnt;

	if (!atomic_read(&raw_dev->vf_en)) {
		dev_info(raw_dev->dev, "%s: skipped since vf is off\n", __func__);
		return;
	}

	cnt = raw_dev->tg_grab_err_handle_cnt++;

	dev_info_ratelimited(raw_dev->dev, "%s: cnt=%d, seq 0x%x\n",
			     __func__, cnt, fh_cookie);

	if (cnt <= MAX_RETRY_SENSOR_CNT)
		dump_tg_setting(raw_dev, "GRAB_ERR");

	if (cnt < MAX_RETRY_SENSOR_CNT)
		do_engine_callback(raw_dev->engine_cb, reset_sensor,
				   raw_dev->cam, CAMSYS_ENGINE_RAW, raw_dev->id,
				   fh_cookie);
	else if (cnt == MAX_RETRY_SENSOR_CNT)
		do_engine_callback(raw_dev->engine_cb, dump_request,
				   raw_dev->cam, CAMSYS_ENGINE_RAW, raw_dev->id,
				   fh_cookie, MSG_TG_GRAB_ERROR);
}

static void dump_tcyso_dma_debug(struct mtk_yuv_device *yuv)
{
	mtk_cam_dump_yuv_dma_debug(yuv,
				   yuv->dmatop_base, /* DMATOP_BASE */
				   "TCYSO_R1",
				   dbg_TCYSO_R1, ARRAY_SIZE(dbg_TCYSO_R1));
}

static void dump_yuv_ctl(struct mtk_raw_device *dev)
{
	/* camctl2 */
	/* camctl5 */
	dev_info_ratelimited(dev->dev,
		"[outter] CTL5 MOD_21/22/25_EN 0x%08x/0x%08x/0x%08x FBC_EN/INC/SEL 0x%08x/0x%08x/0x%08x\n",
		raw_readl(dev, dev->ctl5_base, REG_CAMCTL5_MOD21_EN),
		raw_readl(dev, dev->ctl5_base, REG_CAMCTL5_MOD22_EN),
		raw_readl(dev, dev->ctl5_base, REG_CAMCTL5_MOD25_EN),
		raw_readl(dev, dev->ctl5_base, REG_CAMCTL5_WFBC_EN),
		raw_readl(dev, dev->ctl5_base, REG_CAMCTL5_WFBC_INC),
		raw_readl(dev, dev->ctl5_base, REG_CAMCTL5_FBC_SEL));
	dev_info_ratelimited(dev->dev,
		"[inner] CTL5 MOD_21/22/25_EN 0x%08x/0x%08x/0x%08x FBC_EN/INC/SEL 0x%08x/0x%08x/0x%08x\n",
		raw_readl(dev, dev->ctl5_base_inner, REG_CAMCTL5_MOD21_EN),
		raw_readl(dev, dev->ctl5_base_inner, REG_CAMCTL5_MOD22_EN),
		raw_readl(dev, dev->ctl5_base_inner, REG_CAMCTL5_MOD25_EN),
		raw_readl(dev, dev->ctl5_base_inner, REG_CAMCTL5_WFBC_EN),
		raw_readl(dev, dev->ctl5_base_inner, REG_CAMCTL5_WFBC_INC),
		raw_readl(dev, dev->ctl5_base_inner, REG_CAMCTL5_FBC_SEL));
}

static void raw_handle_yuv_dma_err(struct mtk_raw_device *raw_dev,
				   unsigned int fh_cookie)
{
	struct mtk_yuv_device *yuv_dev = get_yuv_dev(raw_dev);
	int cnt, cnt_max;

	cnt = yuv_dev->dma_err_handle_cnt++;
	cnt_max = (raw_dev->sub_sensor_ctrl_en) ?
		raw_dev->subsample_ratio * 5 : 3;

	if (cnt < cnt_max) {
		qof_mtcmos_raw_voter(raw_dev, true);
		dump_topdebug_rdyreq_status(raw_dev);
		dump_yuv_dma_err_st(yuv_dev);
		dump_yuv_ctl(raw_dev);
		dump_wla_2_0(raw_dev);
		dump_raw_slice_gals(raw_dev);
		dump_vcore_gals(raw_dev);
		dump_dcm_status(raw_dev);
		dump_tcyso_dma_debug(yuv_dev);
		qof_mtcmos_raw_voter(raw_dev, false);
#ifdef READY_FOR_USE
	} else if (cnt == cnt_max) {
		do_engine_callback(raw_dev->engine_cb, dump_request,
				   raw_dev->cam, CAMSYS_ENGINE_RAW, raw_dev->id,
				   fh_cookie, MSG_DMA_ERROR);
#endif
	} else {
		dev_info(raw_dev->dev, "%s cnt:%d\n", __func__, cnt);
	}
}

static void raw_handle_dma_err(struct mtk_raw_device *raw_dev,
			       unsigned int fh_cookie)
{
	struct mtk_yuv_device *yuv_dev = get_yuv_dev(raw_dev);
	int cnt, cnt_max;

	cnt = raw_dev->dma_err_handle_cnt++;
	cnt_max = (raw_dev->sub_sensor_ctrl_en) ?
		raw_dev->subsample_ratio * 5 : 3;

	if (cnt < cnt_max) {
		qof_mtcmos_raw_voter(raw_dev, true);
		dump_topdebug_rdyreq_status(raw_dev);
		dump_raw_dma_err_st(raw_dev);
		dump_yuv_dma_err_st(yuv_dev);
		qof_mtcmos_raw_voter(raw_dev, false);
#ifdef READY_FOR_USE
	} else if (cnt == cnt_max) {
		do_engine_callback(raw_dev->engine_cb, dump_request,
				   raw_dev->cam, CAMSYS_ENGINE_RAW, raw_dev->id,
				   fh_cookie, MSG_DMA_ERROR);
#endif
	} else {
		dev_info(raw_dev->dev, "%s cnt:%d\n", __func__, cnt);
	}
}

#define OVERRUN_DUMP_CNT 3
static void raw_handle_tg_overrun_err(struct mtk_raw_device *raw_dev,
				      unsigned int fh_cookie)
{
	int cnt;

	cnt = raw_dev->tg_overrun_handle_cnt++;

	dev_info_ratelimited(raw_dev->dev, "%s: cnt=%d, seq 0x%x\n",
			     __func__, cnt, fh_cookie);

	qof_mtcmos_raw_voter(raw_dev, true);

	if (cnt < OVERRUN_DUMP_CNT) {
		raw_dump_debug_lsci_status(raw_dev);
		dump_dma_soft_rst_stat(raw_dev);
		dump_raw_slice_gals(raw_dev);
		dump_vcore_gals(raw_dev);
		dump_wla_2_0(raw_dev);
		dump_dcm_status(raw_dev);
		dump_fifo_max(raw_dev);
	}

	if (cnt < (OVERRUN_DUMP_CNT + raw_dev->sub_sensor_ctrl_en * 10)) {
		dump_topdebug_rdyreq_status(raw_dev);
	} else if (cnt == (OVERRUN_DUMP_CNT + raw_dev->sub_sensor_ctrl_en * 10)) {
#if !IS_ENABLED(CONFIG_MTK_EMI_LEGACY)
		mtk_emiisu_record_off();
#endif
		mmqos_stop_record();
		mmdvfs_stop_record();
		mtk_cam_main_urg_dump(raw_dev->cam);
		mtk_cam_isp66_bwr_dbg_dump(raw_dev->cam->bwr);
		mmdvfs_debug_status_dump(NULL);
		mmqos_hrt_dump();
		mtk_hrt_issue_flag_set(true);
		do_engine_callback(raw_dev->engine_cb, reset_sensor,
				   raw_dev->cam, CAMSYS_ENGINE_RAW, raw_dev->id,
				   fh_cookie);
		do_engine_callback(raw_dev->engine_cb, dump_request,
				   raw_dev->cam, CAMSYS_ENGINE_RAW, raw_dev->id,
				   fh_cookie, MSG_TG_OVERRUN);
	}

	if (cnt == 0)
		mtk_smi_dbg_hang_detect("camsys-raw");

	qof_mtcmos_raw_voter(raw_dev, false);
}

static void raw_handle_cq_error(struct mtk_raw_device *raw_dev,
				unsigned int fh_cookie)
{
	int cnt, is_in_recovery;
	u32 mod12_en = raw_readl(raw_dev, raw_dev->base, REG_CAMCTL_MOD12_EN);

	raw_writel(mod12_en |
		   FBIT(CAMCTL_CQI_R1_EN) | FBIT(CAMCTL_CQI_R2_EN) |
		   FBIT(CAMCTL_CQI_R3_EN) | FBIT(CAMCTL_CQI_R4_EN),
		   raw_dev, raw_dev->base, REG_CAMCTL_MOD12_EN);
	raw_writel(mod12_en |
		   FBIT(CAMCTL_CQI_R1_EN) | FBIT(CAMCTL_CQI_R2_EN) |
		   FBIT(CAMCTL_CQI_R3_EN) | FBIT(CAMCTL_CQI_R4_EN),
		   raw_dev, raw_dev->base_inner, REG_CAMCTL_MOD12_EN);

	cnt = raw_dev->cq_err_handle_cnt++;
	is_in_recovery = atomic_read(&raw_dev->is_in_recovery);

	if (is_in_recovery) {  /* already handled */
		pr_info("%s skip, cnt:%d, is_in_recovery:%d", __func__, cnt, is_in_recovery);
		if (cnt == 4)
			mtk_smi_dbg_hang_detect("camsys-raw-cq-err");
		return;
	}

	if (cnt < 4) {
		mtk_cam_dump_cq_debug(raw_dev);
		raw_dump_debug_cqi_status(raw_dev);
	}
#ifdef READY_FOR_USE
	if (cnt < 32) {
		u32 csr = readl(raw_dev->dmatop_base + REG_CAMRAWDMATOP_DMA_DBG_SEL);

		SET_FIELD(&csr, CAMRAWDMATOP_DMA_DBG_EN, 1);
		writel(csr, raw_dev->dmatop_base + REG_CAMRAWDMATOP_DMA_DBG_SEL);
		mtk_cam_dump_dma_debug(raw_dev,
				       raw_dev->dmatop_base, /* DMATOP_BASE */
				       "CQ bus",
				       dbg_cq_bus, ARRAY_SIZE(dbg_cq_bus));
	}
#endif
	raw_writel(mod12_en, raw_dev, raw_dev->base, REG_CAMCTL_MOD12_EN);
	raw_writel(mod12_en, raw_dev, raw_dev->base_inner, REG_CAMCTL_MOD12_EN);

	if (cnt == 4) {
		dump_wla_2_0(raw_dev);
		mtk_smi_dbg_hang_detect("camsys-raw-cq-err");
	}

	/* handle smvr cq over vsync */
	raw_dev->log_en = true;
	atomic_inc(&raw_dev->is_in_recovery);  /* reset by REAL p1_done, not in reset_error */
	do_engine_callback(raw_dev->engine_cb, do_sw_recovery,
			   raw_dev->cam, CAMSYS_ENGINE_RAW,
			   raw_dev->id, fh_cookie);
	raw_dev->log_en = false;
}

u32 basic_readl(struct mtk_raw_device *raw, void __iomem *base, u32 offset)
{
	(void)raw;

	return readl(base + offset);
}

u32 basic_readl_relaxed(struct mtk_raw_device *raw, void __iomem *base, u32 offset)
{
	(void)raw;

	return readl_relaxed(base + offset);
}

void basic_writel(struct mtk_raw_device *raw, u32 val, void __iomem *base, u32 offset)
{
	(void)raw;

	writel(val, base + offset);
}

void basic_writel_relaxed(struct mtk_raw_device *raw, u32 val, void __iomem *base, u32 offset)
{
	(void)raw;

	writel_relaxed(val, base + offset);
}

struct raw_io_ops basic_io_ops = {
	.__readl = basic_readl,
	.__readl_relaxed = basic_readl_relaxed,
	.__writel = basic_writel,
	.__writel_relaxed = basic_writel_relaxed,
};

static int mtk_raw_pm_suspend_prepare(struct mtk_raw_device *dev)
{
//	u32 val;
	int ret;

	dev_dbg(dev->dev, "- %s\n", __func__);

	if (pm_runtime_suspended(dev->dev))
		return 0;

	/* Disable ISP's view finder and wait for TG idle */
	dev_dbg(dev->dev, "cam suspend, disable VF\n");
#ifdef NOT_READY
	val = raw_readl(dev, dev->base, REG_TG_VF_CON);
	raw_writel(val & (~TG_VFDATA_EN), dev, dev->base, REG_TG_VF_CON);
	ret = readl_poll_timeout_atomic(dev->base + REG_TG_INTER_ST, val,
					(val & TG_CAM_CS_MASK) == TG_IDLE_ST,
					USEC_PER_MSEC, MTK_RAW_STOP_HW_TIMEOUT);
	if (ret)
		dev_dbg(dev->dev, "can't stop HW:%d:0x%x\n", ret, val);

	/* Disable CMOS */
	val = raw_readl(dev, dev->base, REG_TG_SEN_MODE);
	raw_writel(val & (~TG_SEN_MODE_CMOS_EN), dev, dev->base, REG_TG_SEN_MODE);
#endif

	/* Force ISP HW to idle */
	ret = pm_runtime_force_suspend(dev->dev);
	return ret;
}

static int mtk_raw_pm_post_suspend(struct mtk_raw_device *dev)
{
//	u32 val;
	int ret;

	dev_dbg(dev->dev, "- %s\n", __func__);

	if (pm_runtime_suspended(dev->dev))
		return 0;

	/* Force ISP HW to resume */
	ret = pm_runtime_force_resume(dev->dev);
	if (ret)
		return ret;

#ifdef NOT_READY
	/* Enable CMOS */
	dev_dbg(dev->dev, "cam resume, enable CMOS/VF\n");
	val = raw_readl(dev, dev->base, REG_TG_SEN_MODE);
	raw_writel(val | TG_SEN_MODE_CMOS_EN, dev, dev->base, REG_TG_SEN_MODE);

	/* Enable VF */
	val = raw_readl(dev->base + REG_TG_VF_CON);
	raw_writel(val | TG_VFDATA_EN, dev, dev->base, REG_TG_VF_CON);
#endif

	return 0;
}

int cg_dump_and_test(struct device *dev, int type, bool test)
{
	struct mtk_raw_device *raw;
	struct mtk_raw_device *yuv;
	struct mtk_rms_device *rms;
	void __iomem *dev_iomem;

	if (type == CG_RAW) {
		raw = dev_get_drvdata(dev);
		if (raw->id == 0)
			dev_iomem = raw->cam->hwccf_cg_all + REG_CAM_RAWA_CG_BASE;
		else if (raw->id == 1)
			dev_iomem = raw->cam->hwccf_cg_all + REG_CAM_RAWB_CG_BASE;
		else if (raw->id == 2)
			dev_iomem = raw->cam->hwccf_cg_all + REG_CAM_RAWC_CG_BASE;
		else
			return -1;
	} else if (type == CG_YUV) {
		yuv = dev_get_drvdata(dev);
		if (yuv->id == 0)
			dev_iomem = yuv->cam->hwccf_cg_all + REG_CAM_YUVA_CG_BASE;
		else if (yuv->id == 1)
			dev_iomem = yuv->cam->hwccf_cg_all + REG_CAM_YUVB_CG_BASE;
		else if (yuv->id == 2)
			dev_iomem = yuv->cam->hwccf_cg_all + REG_CAM_YUVB_CG_BASE;
		else
			return -1;
	} else if (type == CG_RMS0) {
		rms = dev_get_drvdata(dev);
		if (rms->id == 0)
			dev_iomem = rms->cam->hwccf_cg_all + REG_CAM_RMS0A_CG_BASE;
		else if (rms->id == 1)
			dev_iomem = rms->cam->hwccf_cg_all + REG_CAM_RMS0B_CG_BASE;
		else if (rms->id == 2)
			dev_iomem = rms->cam->hwccf_cg_all + REG_CAM_RMS0C_CG_BASE;
		else
			return -1;
	} else if (type == CG_RMS1) {
		rms = dev_get_drvdata(dev);
		if (rms->id == 0)
			dev_iomem = rms->cam->hwccf_cg_all + REG_CAM_RMS1A_CG_BASE;
		else if (rms->id == 1)
			dev_iomem = rms->cam->hwccf_cg_all + REG_CAM_RMS1B_CG_BASE;
		else if (rms->id == 2)
			dev_iomem = rms->cam->hwccf_cg_all + REG_CAM_RMS1C_CG_BASE;
		else
			return -1;
	} else {
		pr_info("wrong type!");
		return -1;
	}

	if (test) {
		dev_info(dev, "%s-status:cg:%#x", __func__, readl(dev_iomem));

		writel(0x1, dev_iomem + 0x4);
		wmb(); /* make sure committed */
		dev_info(dev, "%s-status(after write cg set):cg:%#x",
			__func__, readl(dev_iomem));

		writel(0x1, dev_iomem + 0x8);
		wmb(); /* make sure committed */
		dev_info(dev, "%s-status(after write cg clr):cg:%#x",
			__func__, readl(dev_iomem));
	} else {
		dev_info(dev, "%s-status:cg:%#x", __func__, readl(dev_iomem));
	}

	return 0;
}

static int raw_pm_notifier(struct notifier_block *nb,
			   unsigned long action, void *data)
{
	struct mtk_raw_device *raw_dev =
		container_of(nb, struct mtk_raw_device, pm_notifier);

	switch (action) {
	case PM_SUSPEND_PREPARE:
		mtk_raw_pm_suspend_prepare(raw_dev);
		break;
	case PM_POST_SUSPEND:
		mtk_raw_pm_post_suspend(raw_dev);
		break;
	default:
		break;
	}

	return NOTIFY_OK;
}

static int mtk_raw_of_probe(struct platform_device *pdev,
			    struct mtk_raw_device *raw)
{
	struct device *dev = &pdev->dev;
	struct platform_device *larb_pdev;
	struct device_node *larb_node;
	struct device_link *link;
	struct of_phandle_args args;
	struct resource *res;
	unsigned int i;
	int clks, larbs, iommus, smmus, ret;

	ret = of_property_read_u32(dev->of_node, "mediatek,cam-id",
				   &raw->id);
	if (ret) {
		dev_info(dev, "missing camid property\n");
		return ret;
	}

	if (dma_set_mask_and_coherent(dev, DMA_BIT_MASK(34)))
		dev_info(dev, "%s: No suitable DMA available\n", __func__);

	if (!dev->dma_parms) {
		dev->dma_parms = devm_kzalloc(dev,
					      sizeof(*dev->dma_parms),
					      GFP_KERNEL);
		if (!dev->dma_parms) {
			dev_info(dev, "failed to alloc dma_parms\n");
			return -ENOMEM;
		}
	}

	if (dev->dma_parms)
		dma_set_max_seg_size(dev, UINT_MAX);
#ifdef MTK_CAM_IS_VIRT_ISP
	goto SKIP_MAP;
#endif
	/* base outer register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "base");
	if (!res) {
		dev_info(dev, "failed to get mem base\n");
		return -ENODEV;
	}
	raw->base_reg_addr = res->start;

	raw->base = devm_ioremap_resource(dev, res);
	if (IS_ERR(raw->base)) {
		dev_info(dev, "failed to map register base\n");
		return PTR_ERR(raw->base);
	}

	/* base inner register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "inner_base");
	if (!res) {
		dev_info(dev, "failed to get mem inner_base\n");
		return -ENODEV;
	}
	raw->base_inner_reg_addr = res->start;

	raw->base_inner = devm_ioremap_resource(dev, res);
	if (IS_ERR(raw->base_inner)) {
		dev_info(dev, "failed to map register inner base\n");
		return PTR_ERR(raw->base_inner);
	}

	/* dmatop base register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "dmatop_base");
	if (!res) {
		dev_info(dev, "failed to get mem dmatop_base\n");
		return -ENODEV;
	}

	raw->dmatop_base = devm_ioremap_resource(dev, res);
	if (IS_ERR(raw->dmatop_base)) {
		dev_info(dev, "failed to map register dmatop_base\n");
		return PTR_ERR(raw->dmatop_base);
	}

	/* dmatop base inner register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "inner_dmatop_base");
	if (!res) {
		dev_info(dev, "failed to get mem inner_dmatop_base\n");
		return -ENODEV;
	}

	raw->dmatop_base_inner = devm_ioremap_resource(dev, res);
	if (IS_ERR(raw->dmatop_base_inner)) {
		dev_info(dev, "failed to map register dmatop_base_inner\n");
		return PTR_ERR(raw->dmatop_base_inner);
	}

	/* qof base register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "qof_base");
	if (!res) {
		dev_info(dev, "failed to get mem qof_base\n");
		return -ENODEV;
	}

	raw->qof_base = devm_ioremap_resource(dev, res);
	if (IS_ERR(raw->qof_base)) {
		dev_info(dev, "failed to map register qof_base\n");
		return PTR_ERR(raw->qof_base);
	}

	/* qos base register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "qos_base");
	if (!res) {
		dev_info(dev, "failed to get mem qos_base\n");
		return -ENODEV;
	}

	raw->qos_base = devm_ioremap_resource(dev, res);
	if (IS_ERR(raw->qos_base)) {
		dev_info(dev, "failed to map register qos_base\n");
		return PTR_ERR(raw->qos_base);
	}

#ifdef MTK_CAM_IS_VIRT_ISP
SKIP_MAP:
#endif

	/* ctl2/ctl3/ctl4/ctl5 will be assigned later */
	raw->ctl2_base = NULL;
	raw->ctl2_base_inner = NULL;
	raw->ctl5_base = NULL;
	raw->ctl5_base_inner = NULL;
	raw->ctl3_base = NULL;
	raw->ctl3_base_inner = NULL;
	raw->ctl4_base = NULL;
	raw->ctl4_base_inner = NULL;

	raw->irq = platform_get_irq(pdev, 0);
	if (raw->irq < 0) {
		dev_info(dev, "failed to get irq\n");
		return -ENODEV;
	}

	ret = devm_request_threaded_irq(dev, raw->irq,
					mtk_irq_raw_yuv,
					mtk_thread_irq_raw,
					IRQF_NO_AUTOEN, dev_name(dev), raw);
	if (ret) {
		dev_info(dev, "failed to request irq=%d\n", raw->irq);
		return ret;
	}
	dev_info(dev, "registered irq=%d\n", raw->irq);

	clks = of_count_phandle_with_args(pdev->dev.of_node,
					  "clocks", "#clock-cells");
	raw->num_clks = (clks <= 0) ? 0:clks;
	dev_info(dev, "clk_num:%d\n", raw->num_clks);

	if (raw->num_clks) {
		raw->clks = devm_kcalloc(dev,
					 raw->num_clks,
					 sizeof(*raw->clks),
					 GFP_KERNEL);
		if (!raw->clks) {
			dev_info(dev, "failed to alloc clk\n");
			return -ENOMEM;
		}
	}

	for (i = 0; i < raw->num_clks; i++) {
		raw->clks[i] = of_clk_get(pdev->dev.of_node, i);
		if (IS_ERR(raw->clks[i])) {
			dev_info(dev, "failed to get clk %d\n", i);
			return -ENODEV;
		}
	}

	larbs = of_count_phandle_with_args(pdev->dev.of_node,
					   "mediatek,larbs", NULL);
	raw->num_larbs = (larbs < 0) ? 0 : larbs;
	dev_info(dev, "larb_num:%d\n", larbs);

	if (raw->num_larbs) {
		raw->larbs = devm_kcalloc(dev,
					  raw->num_larbs,
					  sizeof(*raw->larbs),
					  GFP_KERNEL);
		if (!raw->larbs)
			return -ENOMEM;
	}

	for (i = 0; i < raw->num_larbs; i++) {
		larb_node = of_parse_phandle(pdev->dev.of_node,
					     "mediatek,larbs", i);
		if (!larb_node) {
			dev_info(dev, "failed to get larb id\n");
			continue;
		}

		larb_pdev = of_find_device_by_node(larb_node);
		if (WARN_ON(!larb_pdev)) {
			of_node_put(larb_node);
			dev_info(dev, "failed to get larb pdev\n");
			continue;
		}
		of_node_put(larb_node);

		if (!GET_PLAT_HW(is_hwccf_apply)) {
			link = device_link_add(dev,
					       &larb_pdev->dev,
					       DL_FLAG_PM_RUNTIME | DL_FLAG_STATELESS);
			if (!link)
				dev_info(dev, "unable to link smi larb%d\n", i);
		}

		raw->larbs[i] = larb_pdev;
	}

#ifdef CONFIG_PM_SLEEP
	raw->pm_notifier.notifier_call = raw_pm_notifier;
	ret = register_pm_notifier(&raw->pm_notifier);
	if (ret) {
		dev_info(dev, "failed to register notifier block.\n");
		return ret;
	}
#endif

	iommus = of_count_phandle_with_args(pdev->dev.of_node,
					    "iommus", "#iommu-cells");
	iommus = (iommus > 0) ? iommus : 0;
	dev_info(dev, "iommus:%d\n", iommus);

	for (i = 0; i < iommus; i++) {
		if (!of_parse_phandle_with_args(pdev->dev.of_node,
						"iommus", "#iommu-cells",
						i, &args)) {
			mtk_iommu_register_fault_callback(args.args[0],
							  mtk_raw_translation_fault_cb,
							  (void *)raw,
							  false);
		}
	}

	smmus = of_property_count_u32_elems(
		pdev->dev.of_node, "mediatek,smmu-dma-axid");
	smmus = (smmus > 0) ? smmus : 0;
	dev_info(dev, "smmus:%d\n", smmus);

	for (i = 0; i < smmus; i++) {
		u32 axid;

		if (!of_property_read_u32_index(pdev->dev.of_node,
						"mediatek,smmu-dma-axid",
						i, &axid)) {
			mtk_iommu_register_fault_callback(axid,
							  mtk_raw_translation_fault_cb,
							  (void *)raw,
							  false);
		}
	}

	return 0;
}

static int mtk_raw_component_bind(struct device *dev, struct device *master,
				  void *data)
{
	struct mtk_raw_device *raw_dev = dev_get_drvdata(dev);
	struct mtk_cam_device *cam_dev = data;

	dev_info(dev, "%s: id=%d\n", __func__, raw_dev->id);
	raw_dev->cam = cam_dev;
	return mtk_cam_set_dev_raw(cam_dev->dev, raw_dev->id, dev, NULL, NULL);
}

static void mtk_raw_component_unbind(struct device *dev, struct device *master,
				     void *data)
{
}

static const struct component_ops mtk_raw_component_ops = {
	.bind = mtk_raw_component_bind,
	.unbind = mtk_raw_component_unbind,
};

static int mtk_raw_smi_pwr_get(void *data)
{
	struct mtk_raw_device *raw = data;

	if (raw)
		qof_mtcmos_raw_voter(raw, true);

	return 0;
}

static int mtk_raw_smi_pwr_get_if_in_use(void *data)
{
	struct mtk_raw_device *raw = data;

	if (raw && pm_runtime_active(raw->dev)) {
		qof_mtcmos_raw_voter(raw, true);
		return 1;
	}

	return 0;
}

static int mtk_raw_smi_pwr_put(void *data)
{
	struct mtk_raw_device *raw = data;

	if (raw && pm_runtime_active(raw->dev)) {
		qof_mtcmos_raw_voter(raw, false);
		return 1;
	}

	return 0;
}

static struct smi_user_pwr_ctrl smi_raw_a_pwr_cb = {
	 .name = "cam_rawa_cb",
	 .data = NULL,
	 .smi_user_id =  MTK_SMI_CAM_RAWA,
	 .smi_user_get = mtk_raw_smi_pwr_get,
	 .smi_user_get_if_in_use = mtk_raw_smi_pwr_get_if_in_use,
	 .smi_user_put = mtk_raw_smi_pwr_put,
};

static struct smi_user_pwr_ctrl smi_raw_b_pwr_cb = {
	 .name = "cam_rawb_cb",
	 .data = NULL,
	 .smi_user_id =  MTK_SMI_CAM_RAWB,
	 .smi_user_get = mtk_raw_smi_pwr_get,
	 .smi_user_get_if_in_use = mtk_raw_smi_pwr_get_if_in_use,
	 .smi_user_put = mtk_raw_smi_pwr_put,
};

static struct smi_user_pwr_ctrl smi_raw_c_pwr_cb = {
	 .name = "cam_rawc_cb",
	 .data = NULL,
	 .smi_user_id =  MTK_SMI_CAM_RAWC,
	 .smi_user_get = mtk_raw_smi_pwr_get,
	 .smi_user_get_if_in_use = mtk_raw_smi_pwr_get_if_in_use,
	 .smi_user_put = mtk_raw_smi_pwr_put,
};

static int mtk_raw_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mtk_raw_device *raw_dev;
	int ret;

	raw_dev = devm_kzalloc(dev, sizeof(*raw_dev), GFP_KERNEL);
	if (!raw_dev)
		return -ENOMEM;

	raw_dev->dev = dev;
	dev_set_drvdata(dev, raw_dev);

	ret = mtk_raw_of_probe(pdev, raw_dev);
	if (ret) {
		dev_info(dev, "mtk_raw_of_probe failed\n");
		return ret;
	}

	ret = mtk_cam_qos_probe(dev, &raw_dev->qos,
				GET_PLAT_HW(raw_icc_path_num));
	if (ret) {
		dev_info(dev, "mtk_cam_qos_probe failed\n");
		goto UNREGISTER_PM_NOTIFIER;
	}

	raw_dev->io_ops = &basic_io_ops;

	raw_dev->fifo_size =
		roundup_pow_of_two(8 * sizeof(struct mtk_camsys_irq_info));

	raw_dev->msg_buffer = devm_kzalloc(dev, raw_dev->fifo_size, GFP_KERNEL);
	if (!raw_dev->msg_buffer) {
		ret = -ENOMEM;
		dev_info(dev, "alloc msg_buffer failed\n");
		goto UNREGISTER_PM_NOTIFIER;
	}

	raw_dev->apmcu_voter_cnt = 0;
	spin_lock_init(&raw_dev->apmcu_voter_lock);
	spin_lock_init(&raw_dev->qof_ctrl_lock);

	pm_runtime_enable(dev);

	ret = component_add(dev, &mtk_raw_component_ops);
	if (ret) {
		dev_info(dev, "component_add failed\n");
		goto UNREGISTER_PM_NOTIFIER;
	}

	if (!GET_PLAT_HW(is_hwccf_apply)) {
		switch (raw_dev->id) {
		case RAW_A:
			smi_raw_a_pwr_cb.data = raw_dev;
			mtk_smi_dbg_register_pwr_ctrl_cb(&smi_raw_a_pwr_cb);
			break;
		case RAW_B:
			smi_raw_b_pwr_cb.data = raw_dev;
			mtk_smi_dbg_register_pwr_ctrl_cb(&smi_raw_b_pwr_cb);
			break;
		case RAW_C:
			smi_raw_c_pwr_cb.data = raw_dev;
			mtk_smi_dbg_register_pwr_ctrl_cb(&smi_raw_c_pwr_cb);
			break;
		default:
			break;
		}
	}

	return ret;

UNREGISTER_PM_NOTIFIER:
#ifdef CONFIG_PM_SLEEP
	/* paired with mtk_raw_of_probe */
	unregister_pm_notifier(&raw_dev->pm_notifier);
#endif
	return ret;
}

static void mtk_raw_remove(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mtk_raw_device *raw_dev = dev_get_drvdata(dev);
	int i;

#ifdef CONFIG_PM_SLEEP
	unregister_pm_notifier(&raw_dev->pm_notifier);
#endif
	if (!GET_PLAT_HW(is_hwccf_apply)) {
		switch (raw_dev->id) {
		case RAW_A:
			smi_raw_a_pwr_cb.data = NULL;
			mtk_smi_dbg_unregister_pwr_ctrl_cb(&smi_raw_a_pwr_cb);
			break;
		case RAW_B:
			smi_raw_b_pwr_cb.data = NULL;
			mtk_smi_dbg_unregister_pwr_ctrl_cb(&smi_raw_b_pwr_cb);
			break;
		case RAW_C:
			smi_raw_c_pwr_cb.data = NULL;
			mtk_smi_dbg_unregister_pwr_ctrl_cb(&smi_raw_c_pwr_cb);
			break;
		default:
			break;
		}
	}

	pm_runtime_disable(dev);
	mtk_cam_qos_remove(&raw_dev->qos);
	component_del(dev, &mtk_raw_component_ops);

	for (i = 0; i < raw_dev->num_clks; i++)
		clk_put(raw_dev->clks[i]);
}

int mtk_raw_runtime_suspend(struct device *dev)
{
	struct mtk_raw_device *drvdata = dev_get_drvdata(dev);
	int i;

	if (CAM_DEBUG_ENABLED(RAW_INT))
		dev_info(dev, "%s:disable clock\n", __func__);

	mtk_cam_reset_qos(dev, &drvdata->qos);
	mtk_cam_isp66_bwr_clr_bw(drvdata->cam->bwr,
				 get_bwr_engine(drvdata->id),
				 get_axi_port(drvdata->id,
				 true));
	mtk_cam_dvc_unint(&drvdata->cam->dvfs.dvc, drvdata->id);

	if (CAM_DEBUG_ENABLED(RAW_CG))
		cg_dump_and_test(dev, CG_RAW, 0);

	for (i = drvdata->num_clks - 1; i >= 0; i--)
		clk_disable_unprepare(drvdata->clks[i]);

	if (CAM_DEBUG_ENABLED(RAW_CG))
		cg_dump_and_test(dev, CG_RAW, 0);

	if (GET_PLAT_HW(is_hwccf_apply) && drvdata->larbs)
		mtk_smi_larb_disable(&drvdata->larbs[0]->dev);

	return 0;
}

int mtk_raw_runtime_resume(struct device *dev)
{
	struct mtk_raw_device *drvdata = dev_get_drvdata(dev);
	int i, ret;

	if (GET_PLAT_HW(is_hwccf_apply) && drvdata->larbs)
		mtk_smi_larb_enable(&drvdata->larbs[0]->dev);

	/* reset_msgfifo before enable_irq */
	ret = mtk_cam_raw_reset_msgfifo(drvdata);
	if (ret)
		return ret;

	if (CAM_DEBUG_ENABLED(RAW_INT))
		dev_info(dev, "%s:enable clock\n", __func__);

	if (CAM_DEBUG_ENABLED(RAW_CG))
		cg_dump_and_test(dev, CG_RAW, 1);

	for (i = 0; i < drvdata->num_clks; i++) {
		ret = clk_prepare_enable(drvdata->clks[i]);
		if (ret) {
			dev_info(dev, "enable failed at clk #%d, ret = %d\n",
				 i, ret);
			i--;
			while (i >= 0)
				clk_disable_unprepare(drvdata->clks[i--]);

			return ret;
		}
	}

	if (CAM_DEBUG_ENABLED(RAW_CG))
		cg_dump_and_test(dev, CG_RAW, 0);

	reset(drvdata);
	reset_int_en(drvdata);
	qof_dump_int_en_addr(drvdata);

	//if (CAM_DEBUG_ENABLED(RAW_INT))
	//	dump_raw_slice_gals(drvdata);

	enable_irq(drvdata->irq);

	return 0;
}

static const struct dev_pm_ops mtk_raw_pm_ops = {
	SET_RUNTIME_PM_OPS(mtk_raw_runtime_suspend,
			   mtk_raw_runtime_resume,
			   NULL /* idle */)
};

static const struct of_device_id mtk_raw_of_ids[] = {
	{.compatible = "mediatek,cam-raw",},
	{}
};
MODULE_DEVICE_TABLE(of, mtk_raw_of_ids);

struct platform_driver mtk_cam_raw_driver = {
	.probe   = mtk_raw_probe,
	.remove  = mtk_raw_remove,
	.driver  = {
		.name           = "mtk-cam raw",
		.of_match_table = of_match_ptr(mtk_raw_of_ids),
		.pm             = &mtk_raw_pm_ops,
	}
};

static int mtk_yuv_component_bind(struct device *dev, struct device *master,
				  void *data)
{
	struct mtk_yuv_device *drvdata = dev_get_drvdata(dev);
	struct mtk_cam_device *cam_dev = data;

	dev_info(dev, "%s: id=%d\n", __func__, drvdata->id);
	drvdata->cam = cam_dev;
	return mtk_cam_set_dev_raw(cam_dev->dev, drvdata->id, NULL, dev, NULL);
}

static void mtk_yuv_component_unbind(struct device *dev, struct device *master,
				     void *data)
{
}

static const struct component_ops mtk_yuv_component_ops = {
	.bind = mtk_yuv_component_bind,
	.unbind = mtk_yuv_component_unbind,
};

static int mtk_yuv_pm_suspend_prepare(struct mtk_yuv_device *dev)
{
	int ret;

	if (pm_runtime_suspended(dev->dev))
		return 0;

	/* Force ISP HW to idle */
	ret = pm_runtime_force_suspend(dev->dev);
	return ret;
}

static int mtk_yuv_pm_post_suspend(struct mtk_yuv_device *dev)
{
	int ret;

	if (pm_runtime_suspended(dev->dev))
		return 0;

	/* Force ISP HW to resume */
	ret = pm_runtime_force_resume(dev->dev);
	if (ret)
		return ret;

	return 0;
}

static int yuv_pm_notifier(struct notifier_block *nb,
			   unsigned long action, void *data)
{
	struct mtk_yuv_device *yuv_dev =
		container_of(nb, struct mtk_yuv_device, pm_notifier);

	switch (action) {
	case PM_SUSPEND_PREPARE:
		mtk_yuv_pm_suspend_prepare(yuv_dev);
		break;
	case PM_POST_SUSPEND:
		mtk_yuv_pm_post_suspend(yuv_dev);
		break;
	default:
		break;
	}

	return NOTIFY_OK;
}

static int mtk_yuv_of_probe(struct platform_device *pdev,
			    struct mtk_yuv_device *drvdata)
{
	struct device *dev = &pdev->dev;
	struct platform_device *larb_pdev;
	struct device_node *larb_node;
	struct device_link *link;
	struct of_phandle_args args;
	struct resource *res;
	unsigned int i;
	int clks, larbs, iommus, smmus, ret;

	ret = of_property_read_u32(dev->of_node, "mediatek,cam-id",
				   &drvdata->id);
	if (ret) {
		dev_dbg(dev, "missing camid property\n");
		return ret;
	}

	if (dma_set_mask_and_coherent(dev, DMA_BIT_MASK(34)))
		dev_info(dev, "%s: No suitable DMA available\n", __func__);

	if (!dev->dma_parms) {
		dev->dma_parms = devm_kzalloc(dev,
					      sizeof(*dev->dma_parms),
					      GFP_KERNEL);
		if (!dev->dma_parms) {
			dev_info(dev, "failed to alloc dma_parms\n");
			return -ENOMEM;
		}
	}

	if (dev->dma_parms)
		dma_set_max_seg_size(dev, UINT_MAX);
#ifdef MTK_CAM_IS_VIRT_ISP
	goto SKIP_MAP;
#endif
	/* ctl2_base outer register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "ctl2_base");
	if (!res) {
		dev_info(dev, "failed to get mem ctl2_base\n");
		return -ENODEV;
	}

	drvdata->ctl2_base = devm_ioremap_resource(dev, res);
	if (IS_ERR(drvdata->ctl2_base)) {
		dev_info(dev, "failed to map register ctl2_base\n");
		return PTR_ERR(drvdata->ctl2_base);
	}

	/* ctl2_base_inner register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "ctl2_inner_base");
	if (!res) {
		dev_info(dev, "failed to get mem ctl2_inner_base\n");
		return -ENODEV;
	}

	drvdata->ctl2_base_inner = devm_ioremap_resource(dev, res);
	if (IS_ERR(drvdata->ctl2_base_inner)) {
		dev_info(dev, "failed to map register ctl2_base_inner\n");
		return PTR_ERR(drvdata->ctl2_base_inner);
	}

	/* ctl5_base outer register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "ctl5_base");
	if (!res) {
		dev_info(dev, "failed to get mem ctl5_base\n");
		return -ENODEV;
	}

	drvdata->ctl5_base = devm_ioremap_resource(dev, res);
	if (IS_ERR(drvdata->ctl5_base)) {
		dev_info(dev, "failed to map register ctl5_base\n");
		return PTR_ERR(drvdata->ctl5_base);
	}

	/* ctl5_base_inner register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "ctl5_inner_base");
	if (!res) {
		dev_info(dev, "failed to get mem ctl5_inner_base\n");
		return -ENODEV;
	}

	drvdata->ctl5_base_inner = devm_ioremap_resource(dev, res);
	if (IS_ERR(drvdata->ctl5_base_inner)) {
		dev_info(dev, "failed to map register ctl5_base_inner\n");
		return PTR_ERR(drvdata->ctl5_base_inner);
	}

	/* dmatop base outer register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "dmatop_base");
	if (!res) {
		dev_info(dev, "failed to get mem dmatop_base\n");
		return -ENODEV;
	}

	drvdata->dmatop_base = devm_ioremap_resource(dev, res);
	if (IS_ERR(drvdata->dmatop_base)) {
		dev_info(dev, "failed to map register dmatop_base\n");
		return PTR_ERR(drvdata->dmatop_base);
	}

	/* dmatop base inner register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "inner_dmatop_base");
	if (!res) {
		dev_info(dev, "failed to get mem inner_dmatop_base\n");
		return -ENODEV;
	}

	drvdata->dmatop_base_inner = devm_ioremap_resource(dev, res);
	if (IS_ERR(drvdata->dmatop_base_inner)) {
		dev_info(dev, "failed to map register dmatop_base_inner\n");
		return PTR_ERR(drvdata->dmatop_base_inner);
	}
#ifdef MTK_CAM_IS_VIRT_ISP
SKIP_MAP:
#endif
	clks = of_count_phandle_with_args(pdev->dev.of_node,
					  "clocks", "#clock-cells");
	drvdata->num_clks  = (clks <= 0) ? 0:clks;
	dev_info(dev, "clk_num:%d\n", drvdata->num_clks);

	if (drvdata->num_clks) {
		drvdata->clks = devm_kcalloc(dev,
					     drvdata->num_clks,
					     sizeof(*drvdata->clks),
					     GFP_KERNEL);
		if (!drvdata->clks)
			return -ENOMEM;
	}

	for (i = 0; i < drvdata->num_clks; i++) {
		drvdata->clks[i] = of_clk_get(pdev->dev.of_node, i);
		if (IS_ERR(drvdata->clks[i])) {
			dev_info(dev, "failed to get clk %d\n", i);
			return -ENODEV;
		}
	}

	larbs = of_count_phandle_with_args(pdev->dev.of_node,
					   "mediatek,larbs",
					   NULL);
	drvdata->num_larbs = (larbs < 0) ? 0 : larbs;
	dev_info(dev, "larb_num:%d\n", larbs);

	if (drvdata->num_larbs) {
		drvdata->larbs = devm_kcalloc(dev,
					     drvdata->num_larbs,
					     sizeof(*drvdata->larbs),
					     GFP_KERNEL);
		if (!drvdata->larbs)
			return -ENOMEM;
	}

	for (i = 0; i < drvdata->num_larbs; i++) {
		larb_node = of_parse_phandle(pdev->dev.of_node,
					     "mediatek,larbs", i);
		if (!larb_node) {
			dev_info(dev, "failed to get larb id\n");
			continue;
		}

		larb_pdev = of_find_device_by_node(larb_node);
		if (WARN_ON(!larb_pdev)) {
			of_node_put(larb_node);
			dev_info(dev, "failed to get larb pdev\n");
			continue;
		}
		of_node_put(larb_node);

		if (!GET_PLAT_HW(is_hwccf_apply)) {
			link = device_link_add(dev,
					       &larb_pdev->dev,
					       DL_FLAG_PM_RUNTIME | DL_FLAG_STATELESS);
			if (!link)
				dev_info(dev, "unable to link smi larb%d\n", i);
		}

		drvdata->larbs[i] = larb_pdev;
	}

#ifdef CONFIG_PM_SLEEP
	drvdata->pm_notifier.notifier_call = yuv_pm_notifier;
	ret = register_pm_notifier(&drvdata->pm_notifier);
	if (ret) {
		dev_info(dev, "failed to register notifier block.\n");
		return ret;
	}
#endif

	iommus = of_count_phandle_with_args(pdev->dev.of_node,
					    "iommus", "#iommu-cells");
	iommus = (iommus > 0) ? iommus : 0;
	dev_info(dev, "iommus:%d\n", iommus);

	for (i = 0; i < iommus; i++) {
		if (!of_parse_phandle_with_args(pdev->dev.of_node,
						"iommus", "#iommu-cells",
						i, &args)) {
			mtk_iommu_register_fault_callback(args.args[0],
							  mtk_yuv_translation_fault_cb,
							  (void *)drvdata,
							  false);
		}
	}

	smmus = of_property_count_u32_elems(
		pdev->dev.of_node, "mediatek,smmu-dma-axid");
	smmus = (smmus > 0) ? smmus : 0;
	dev_info(dev, "smmus:%d\n", smmus);

	for (i = 0; i < smmus; i++) {
		u32 axid;

		if (!of_property_read_u32_index(pdev->dev.of_node,
						"mediatek,smmu-dma-axid",
						i, &axid)) {
			mtk_iommu_register_fault_callback(axid,
							  mtk_yuv_translation_fault_cb,
							  (void *)drvdata,
							  false);
		}
	}

	return 0;
}

static int mtk_yuv_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mtk_yuv_device *drvdata;
	int ret;

	drvdata = devm_kzalloc(dev, sizeof(*drvdata), GFP_KERNEL);
	if (!drvdata)
		return -ENOMEM;

	drvdata->dev = dev;
	dev_set_drvdata(dev, drvdata);

	ret = mtk_yuv_of_probe(pdev, drvdata);
	if (ret) {
		dev_info(dev, "mtk_yuv_of_probe failed\n");
		return ret;
	}

	ret = mtk_cam_qos_probe(dev, &drvdata->qos,
				GET_PLAT_HW(yuv_icc_path_num));
	if (ret)
		goto UNREGISTER_PM_NOTIFIER;

	pm_runtime_enable(dev);

	ret = component_add(dev, &mtk_yuv_component_ops);
	if (ret) {

		dev_info(dev, "component_add failed\n");
		goto UNREGISTER_PM_NOTIFIER;
	}

	return ret;

UNREGISTER_PM_NOTIFIER:
#ifdef CONFIG_PM_SLEEP
	/* paired with mtk_yuv_of_probe */
	unregister_pm_notifier(&drvdata->pm_notifier);
#endif
	return ret;
}

static void mtk_yuv_remove(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mtk_yuv_device *drvdata = dev_get_drvdata(dev);
	int i;

#ifdef CONFIG_PM_SLEEP
	unregister_pm_notifier(&drvdata->pm_notifier);
#endif
	pm_runtime_disable(dev);
	mtk_cam_qos_remove(&drvdata->qos);
	component_del(dev, &mtk_yuv_component_ops);

	for (i = 0; i < drvdata->num_clks; i++)
		clk_put(drvdata->clks[i]);
}

/* driver for yuv part */
int mtk_yuv_runtime_suspend(struct device *dev)
{
	struct mtk_yuv_device *drvdata = dev_get_drvdata(dev);
	int i;

	if (CAM_DEBUG_ENABLED(RAW_INT))
		dev_info(dev, "%s:disable clock\n", __func__);

	if (CAM_DEBUG_ENABLED(RAW_CG))
		cg_dump_and_test(dev, CG_YUV, 0);

	mtk_cam_reset_qos(dev, &drvdata->qos);
	mtk_cam_isp66_bwr_clr_bw(drvdata->cam->bwr,
				 get_bwr_engine(drvdata->id),
				 get_axi_port(drvdata->id,
				 false));

	for (i = drvdata->num_clks - 1; i >= 0; i--)
		clk_disable_unprepare(drvdata->clks[i]);

	if (CAM_DEBUG_ENABLED(RAW_CG))
		cg_dump_and_test(dev, CG_YUV, 0);

	if (GET_PLAT_HW(is_hwccf_apply) && drvdata->larbs)
		mtk_smi_larb_disable(&drvdata->larbs[0]->dev);

	return 0;
}

int mtk_yuv_runtime_resume(struct device *dev)
{
	struct mtk_yuv_device *drvdata = dev_get_drvdata(dev);
	int i, ret;

	if (GET_PLAT_HW(is_hwccf_apply) && drvdata->larbs)
		mtk_smi_larb_enable(&drvdata->larbs[0]->dev);

	if (CAM_DEBUG_ENABLED(RAW_INT))
		dev_info(dev, "%s:enable clock\n", __func__);

	if (CAM_DEBUG_ENABLED(RAW_CG))
		cg_dump_and_test(dev, CG_YUV, 1);

	for (i = 0; i < drvdata->num_clks; i++) {
		ret = clk_prepare_enable(drvdata->clks[i]);
		if (ret) {
			dev_info(dev, "enable failed at clk #%d, ret = %d\n",
				 i, ret);
			i--;
			while (i >= 0)
				clk_disable_unprepare(drvdata->clks[i--]);

			return ret;
		}
	}

	if (CAM_DEBUG_ENABLED(RAW_CG))
		cg_dump_and_test(dev, CG_YUV, 0);

	return 0;
}

static void print_cq_settings(struct mtk_raw_device *raw, void __iomem *base)
{
	unsigned int inner_addr, inner_addr_msb, size;

	inner_addr = raw_readl_relaxed(raw, base, REG_CAMCQ_CQ_THR0_BASEADDR);
	inner_addr_msb = raw_readl_relaxed(raw, base, REG_CAMCQ_CQ_THR0_BASEADDR_MSB);
	size = raw_readl_relaxed(raw, base, REG_CAMCQ_CQ_THR0_DESC_SIZE);

	pr_info("CQ_THR0_inner_addr_msb:0x%x, CQ_THR0_inner_addr:%08x, size:0x%x\n",
		inner_addr_msb, inner_addr, size);

	inner_addr = raw_readl_relaxed(raw, base, REG_CAMCQ_CQ_SUB_THR0_BASEADDR_2);
	inner_addr_msb = raw_readl_relaxed(raw, base, REG_CAMCQ_CQ_SUB_THR0_BASEADDR_2_MSB);
	size = raw_readl_relaxed(raw, base, REG_CAMCQ_CQ_SUB_THR0_DESC_SIZE_2);

	pr_info("CQ_SUB_THR0_2: inner_addr_msb:0x%x, inner_addr:%08x, size:0x%x\n",
		inner_addr_msb, inner_addr, size);
}

static void print_dma_settings(void __iomem *base, u32 dmao_base)
{
	// TODO: QOF readl ops?
	pr_info("0x%x: addr:0x%08x, addr_msb:%08x, addr_offset:0x%08x, addr_msb_offset:%08x, xsize:0x%08x, ysize:0x%08x, stride:0x%08x\n",
		dmao_base,
		readl_relaxed(base + dmao_base + DMA_OFFSET_BASE_ADDR),
		readl_relaxed(base + dmao_base + DMA_OFFSET_BASE_ADDR_MSB),
		readl_relaxed(base + dmao_base + DMA_OFFSET_OFST_ADDR),
		readl_relaxed(base + dmao_base + DMA_OFFSET_OFST_ADDR_MSB),
		readl_relaxed(base + dmao_base + DMA_OFFSET_XSIZE),
		readl_relaxed(base + dmao_base + DMA_OFFSET_YSIZE),
		readl_relaxed(base + dmao_base + DMA_OFFSET_STRIDE));
}

int mtk_raw_translation_fault_cb(int port, dma_addr_t mva, void *data)
{
	struct mtk_raw_device *raw = (struct mtk_raw_device *)data;
	unsigned int fh_cookie =
			raw_readl_relaxed(raw, raw->base_inner, REG_FRAME_IDX);
	unsigned int m4u_port = MTK_M4U_TO_PORT(port);
	struct dma_group group;
	int i;

	/* SMMU_[L16/L43/L45]_P0_CAM_RAW_A_SMI_CQ_DMA_R_0_PORT0	 */
	if (m4u_port == 0) { /* cq info */
		print_cq_settings(raw, raw->base_inner);
	}

	if (CALL_PLAT_HW(query_raw_dma_group, m4u_port, &group))
		return 0;

	for (i = 0; i < ARRAY_SIZE(group.dma); i++) {
		if (group.dma[i] == 0x0)
			continue;

		print_dma_settings(raw->dmatop_base_inner,  group.dma[i]);
	}

	do_engine_callback(raw->engine_cb, dump_request,
			   raw->cam, CAMSYS_ENGINE_RAW, raw->id,
			   fh_cookie, MSG_M4U_TF);

	return 0;
}

int mtk_yuv_translation_fault_cb(int port, dma_addr_t mva, void *data)
{
	struct mtk_yuv_device *yuv = (struct mtk_yuv_device *)data;
	struct mtk_raw_device *raw = get_raw_dev(yuv);
	unsigned int fh_cookie =
			raw_readl_relaxed(raw, raw->base_inner, REG_FRAME_IDX);
	unsigned int m4u_port = MTK_M4U_TO_PORT(port);
	struct dma_group group;
	int i;

	if (CALL_PLAT_HW(query_yuv_dma_group, m4u_port, &group))
		return 0;

	for (i = 0; i < ARRAY_SIZE(group.dma); i++) {
		if (group.dma[i] == 0x0)
			continue;

		print_dma_settings(yuv->dmatop_base_inner, group.dma[i]);
	}

	do_engine_callback(raw->engine_cb, dump_request,
			   raw->cam, CAMSYS_ENGINE_RAW, raw->id,
			   fh_cookie, MSG_M4U_TF);

	return 0;
}

void fill_aa_info(struct mtk_raw_device *raw,
		  struct mtk_ae_debug_data *ae_info)
{
	/* OBC, R */
	ae_info->OBC_R1_Sum[0] +=
		((u64)raw_readl(raw, raw->base, REG_OBC_R1_R_SUM_H) << 32) |
		raw_readl(raw, raw->base, REG_OBC_R1_R_SUM_L);
	ae_info->OBC_R2_Sum[0] +=
		((u64)raw_readl(raw, raw->ctl4_base, REG_OBC_R2_R_SUM_H) << 32) |
		raw_readl(raw, raw->ctl4_base, REG_OBC_R2_R_SUM_L);

	/* OBC, B */
	ae_info->OBC_R1_Sum[1] +=
		((u64)raw_readl(raw, raw->base, REG_OBC_R1_B_SUM_H) << 32) |
		raw_readl(raw, raw->base, REG_OBC_R1_B_SUM_L);
	ae_info->OBC_R2_Sum[1] +=
		((u64)raw_readl(raw, raw->ctl4_base, REG_OBC_R2_B_SUM_H) << 32) |
		raw_readl(raw, raw->ctl4_base, REG_OBC_R2_B_SUM_L);

	/* OBC, GR */
	ae_info->OBC_R1_Sum[2] +=
		((u64)raw_readl(raw, raw->base, REG_OBC_R1_GR_SUM_H) << 32) |
		raw_readl(raw, raw->base, REG_OBC_R1_GR_SUM_L);
	ae_info->OBC_R2_Sum[2] +=
		((u64)raw_readl(raw, raw->ctl4_base, REG_OBC_R2_GR_SUM_H) << 32) |
		raw_readl(raw, raw->ctl4_base, REG_OBC_R2_GR_SUM_L);

	/* OBC, GB */
	ae_info->OBC_R1_Sum[3] +=
		((u64)raw_readl(raw, raw->base, REG_OBC_R1_GB_SUM_H) << 32) |
		raw_readl(raw, raw->base, REG_OBC_R1_GB_SUM_L);
	ae_info->OBC_R2_Sum[3] +=
		((u64)raw_readl(raw, raw->ctl4_base, REG_OBC_R2_GB_SUM_H) << 32) |
		raw_readl(raw, raw->ctl4_base, REG_OBC_R2_GB_SUM_L);

	/* DGN, R, B, GR, GB */
	ae_info->DGN_Sum[0] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_DGN_R_SUM_H) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_DGN_R_SUM_L);
	ae_info->DGN_Sum[1] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_DGN_B_SUM_H) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_DGN_B_SUM_L);
	ae_info->DGN_Sum[2] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_DGN_GR_SUM_H) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_DGN_GR_SUM_L);
	ae_info->DGN_Sum[3] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_DGN_GB_SUM_H) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_DGN_GB_SUM_L);

	/* DGN, clipped, R, B, GR, GB */
	ae_info->DGN_Sum[4] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_DGN_R_CLIP_SUM_H) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_DGN_R_CLIP_SUM_L);
	ae_info->DGN_Sum[5] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_DGN_B_CLIP_SUM_H) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_DGN_B_CLIP_SUM_L);
	ae_info->DGN_Sum[6] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_DGN_GR_CLIP_SUM_H) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_DGN_GR_CLIP_SUM_L);
	ae_info->DGN_Sum[7] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_DGN_GB_CLIP_SUM_H) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_DGN_GB_CLIP_SUM_L);

	/* AESTAT, R, B, GR, GB */
	ae_info->AESTAT_Sum[0] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_AESTAT_R_SUM_H) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_AESTAT_R_SUM_L);
	ae_info->AESTAT_Sum[1] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_AESTAT_B_SUM_H) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_AESTAT_B_SUM_L);
	ae_info->AESTAT_Sum[2] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_AESTAT_GR_SUM_H) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_AESTAT_GR_SUM_L);
	ae_info->AESTAT_Sum[3] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_AESTAT_GB_SUM_H) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_AESTAT_GB_SUM_L);

	/* AESTAT, clipped, R, B, GR, GB */
	ae_info->AESTAT_Sum[4] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_AESTAT_R_CLIP_SUM_H) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_AESTAT_R_CLIP_SUM_L);
	ae_info->AESTAT_Sum[5] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_AESTAT_B_CLIP_SUM_H) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_AESTAT_B_CLIP_SUM_L);
	ae_info->AESTAT_Sum[6] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_AESTAT_GR_CLIP_SUM_H) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_AESTAT_GR_CLIP_SUM_L);
	ae_info->AESTAT_Sum[7] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_AESTAT_GB_CLIP_SUM_H) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_AESTAT_GB_CLIP_SUM_L);

	/* LTM, R, B, GR, GB */
	ae_info->LTM_Sum[0] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_LTM_AE_DEBUG_R_MSB) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_LTM_AE_DEBUG_R_LSB);
	ae_info->LTM_Sum[1] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_LTM_AE_DEBUG_B_MSB) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_LTM_AE_DEBUG_B_LSB);
	ae_info->LTM_Sum[2] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_LTM_AE_DEBUG_GR_MSB) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_LTM_AE_DEBUG_GR_LSB);
	ae_info->LTM_Sum[3] +=
		((u64)raw_readl(raw, raw->ctl5_base, REG_LTM_AE_DEBUG_GB_MSB) << 32) |
		raw_readl(raw, raw->ctl5_base, REG_LTM_AE_DEBUG_GB_LSB);

	/* CCM, R, B, G */
	ae_info->CCM_Sum[0] +=
		((u64)raw_readl(raw, raw->ctl2_base, REG_CCM_R_SUM_H) << 32) |
		raw_readl(raw, raw->ctl2_base, REG_CCM_R_SUM_L);
	ae_info->CCM_Sum[1] +=
		((u64)raw_readl(raw, raw->ctl2_base, REG_CCM_B_SUM_H) << 32) |
		raw_readl(raw, raw->ctl2_base, REG_CCM_B_SUM_L);
	ae_info->CCM_Sum[2] +=
		((u64)raw_readl(raw, raw->ctl2_base, REG_CCM_G_SUM_H) << 32) |
		raw_readl(raw, raw->ctl2_base, REG_CCM_G_SUM_L);
	ae_info->CCM_Sum[3] = 0x0;
}

static const struct dev_pm_ops mtk_yuv_pm_ops = {
	SET_RUNTIME_PM_OPS(mtk_yuv_runtime_suspend,
			   mtk_yuv_runtime_resume,
			   NULL  /* idle */)
};

static const struct of_device_id mtk_yuv_of_ids[] = {
	{.compatible = "mediatek,cam-yuv",},
	{}
};
MODULE_DEVICE_TABLE(of, mtk_yuv_of_ids);

struct platform_driver mtk_cam_yuv_driver = {
	.probe   = mtk_yuv_probe,
	.remove  = mtk_yuv_remove,
	.driver  = {
		.name           = "mtk-cam yuv",
		.of_match_table = of_match_ptr(mtk_yuv_of_ids),
		.pm             = &mtk_yuv_pm_ops,
	}
};

/* rms partition */

static int mtk_rms_component_bind(struct device *dev, struct device *master,
				  void *data)
{
	struct mtk_rms_device *drvdata = dev_get_drvdata(dev);
	struct mtk_cam_device *cam_dev = data;

	dev_info(dev, "%s: id=%d\n", __func__, drvdata->id);
	drvdata->cam = cam_dev;
	return mtk_cam_set_dev_raw(cam_dev->dev, drvdata->id, NULL, NULL, dev);
}

static void mtk_rms_component_unbind(struct device *dev, struct device *master,
				     void *data)
{
}

static const struct component_ops mtk_rms_component_ops = {
	.bind = mtk_rms_component_bind,
	.unbind = mtk_rms_component_unbind,
};

static int mtk_rms_pm_suspend_prepare(struct mtk_rms_device *dev)
{
	int ret;

	if (pm_runtime_suspended(dev->dev))
		return 0;

	/* Force ISP HW to idle */
	ret = pm_runtime_force_suspend(dev->dev);
	return ret;
}

static int mtk_rms_pm_post_suspend(struct mtk_rms_device *dev)
{
	int ret;

	if (pm_runtime_suspended(dev->dev))
		return 0;

	/* Force ISP HW to resume */
	ret = pm_runtime_force_resume(dev->dev);
	if (ret)
		return ret;

	return 0;
}

static int rms_pm_notifier(struct notifier_block *nb,
			   unsigned long action, void *data)
{
	struct mtk_rms_device *rms_dev =
		container_of(nb, struct mtk_rms_device, pm_notifier);

	switch (action) {
	case PM_SUSPEND_PREPARE:
		mtk_rms_pm_suspend_prepare(rms_dev);
		break;
	case PM_POST_SUSPEND:
		mtk_rms_pm_post_suspend(rms_dev);
		break;
	default:
		break;
	}

	return NOTIFY_OK;
}

static int mtk_rms_of_probe(struct platform_device *pdev,
			    struct mtk_rms_device *drvdata)
{
	struct device *dev = &pdev->dev;
	struct resource *res;
	unsigned int i;
	int clks, ret;

	ret = of_property_read_u32(dev->of_node, "mediatek,cam-id",
				   &drvdata->id);
	if (ret) {
		dev_info(dev, "missing camid property\n");
		return ret;
	}
#ifdef MTK_CAM_IS_VIRT_ISP
	goto SKIP_MAP;
#endif
	/* ctl3_base outer register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "ctl3_base");
	if (!res) {
		dev_info(dev, "failed to get mem ctl3_base\n");
		return -ENODEV;
	}

	drvdata->ctl3_base = devm_ioremap_resource(dev, res);
	if (IS_ERR(drvdata->ctl3_base)) {
		dev_info(dev, "failed to map register ctl3_base\n");
		return PTR_ERR(drvdata->ctl3_base);
	}

	/* ctl3_base_inner register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "ctl3_inner_base");
	if (!res) {
		dev_info(dev, "failed to get mem ctl3_inner_base\n");
		return -ENODEV;
	}

	drvdata->ctl3_base_inner = devm_ioremap_resource(dev, res);
	if (IS_ERR(drvdata->ctl3_base_inner)) {
		dev_info(dev, "failed to map register ctl3_base_inner\n");
		return PTR_ERR(drvdata->ctl3_base_inner);
	}

	/* ctl4_base outer register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "ctl4_base");
	if (!res) {
		dev_info(dev, "failed to get mem ctl4_base\n");
		return -ENODEV;
	}

	drvdata->ctl4_base = devm_ioremap_resource(dev, res);
	if (IS_ERR(drvdata->ctl4_base)) {
		dev_info(dev, "failed to map register ctl4_base\n");
		return PTR_ERR(drvdata->ctl4_base);
	}

	/* ctl4_base_inner register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "ctl4_inner_base");
	if (!res) {
		dev_info(dev, "failed to get mem ctl4_inner_base\n");
		return -ENODEV;
	}

	drvdata->ctl4_base_inner = devm_ioremap_resource(dev, res);
	if (IS_ERR(drvdata->ctl4_base_inner)) {
		dev_info(dev, "failed to map register ctl4_base_inner\n");
		return PTR_ERR(drvdata->ctl4_base_inner);
	}
#ifdef MTK_CAM_IS_VIRT_ISP
SKIP_MAP:
#endif
	clks = of_count_phandle_with_args(pdev->dev.of_node,
					  "clocks", "#clock-cells");
	drvdata->num_clks = (clks <= 0) ? 0 : clks;
	dev_info(dev, "clk_num:%d\n", drvdata->num_clks);

	if (drvdata->num_clks) {
		drvdata->clks = devm_kcalloc(dev,
					     drvdata->num_clks,
					     sizeof(*drvdata->clks),
					     GFP_KERNEL);
		if (!drvdata->clks)
			return -ENOMEM;
	}

	for (i = 0; i < drvdata->num_clks; i++) {
		drvdata->clks[i] = of_clk_get(pdev->dev.of_node, i);
		if (IS_ERR(drvdata->clks[i])) {
			dev_info(dev, "failed to get clk %d\n", i);
			return -ENODEV;
		}
	}

#ifdef CONFIG_PM_SLEEP
	drvdata->pm_notifier.notifier_call = rms_pm_notifier;
	ret = register_pm_notifier(&drvdata->pm_notifier);
	if (ret) {
		dev_info(dev, "failed to register notifier block.\n");
		return ret;
	}
#endif

	return 0;
}

static int mtk_rms_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mtk_rms_device *drvdata;
	int ret;

	drvdata = devm_kzalloc(dev, sizeof(*drvdata), GFP_KERNEL);
	if (!drvdata)
		return -ENOMEM;

	drvdata->dev = dev;
	dev_set_drvdata(dev, drvdata);

	ret = mtk_rms_of_probe(pdev, drvdata);
	if (ret) {
		dev_info(dev, "mtk_rms_of_probe failed\n");
		return ret;
	}

	pm_runtime_enable(dev);

	ret = component_add(dev, &mtk_rms_component_ops);
	if (ret) {
		dev_info(dev, "component_add failed\n");
		goto UNREGISTER_PM_NOTIFIER;
	}

	return ret;

UNREGISTER_PM_NOTIFIER:
#ifdef CONFIG_PM_SLEEP
	unregister_pm_notifier(&drvdata->pm_notifier);
#endif
	return ret;
}

static void mtk_rms_remove(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mtk_rms_device *drvdata = dev_get_drvdata(dev);
	int i;

	unregister_pm_notifier(&drvdata->pm_notifier);
#ifdef CONFIG_PM_SLEEP
	pm_runtime_disable(dev);
#endif
	component_del(dev, &mtk_rms_component_ops);

	for (i = 0; i < drvdata->num_clks; i++)
		clk_put(drvdata->clks[i]);
}

int mtk_rms_runtime_suspend(struct device *dev)
{
	struct mtk_rms_device *drvdata = dev_get_drvdata(dev);
	int i;

	if (CAM_DEBUG_ENABLED(RAW_INT))
		dev_info(dev, "%s:disable clock\n", __func__);

	if (CAM_DEBUG_ENABLED(RAW_CG)) {
		cg_dump_and_test(dev, CG_RMS0, 0);
		cg_dump_and_test(dev, CG_RMS1, 0);
	}

	for (i = drvdata->num_clks - 1; i >= 0; i--)
		clk_disable_unprepare(drvdata->clks[i]);

	if (CAM_DEBUG_ENABLED(RAW_CG)) {
		cg_dump_and_test(dev, CG_RMS0, 0);
		cg_dump_and_test(dev, CG_RMS1, 0);
	}

	return 0;
}

int mtk_rms_runtime_resume(struct device *dev)
{
	struct mtk_rms_device *drvdata = dev_get_drvdata(dev);
	int i, ret;

	if (CAM_DEBUG_ENABLED(RAW_INT))
		dev_info(dev, "%s:enable clock\n", __func__);

	if (CAM_DEBUG_ENABLED(RAW_CG)) {
		cg_dump_and_test(dev, CG_RMS0, 1);
		cg_dump_and_test(dev, CG_RMS1, 1);
	}

	for (i = 0; i < drvdata->num_clks; i++) {
		ret = clk_prepare_enable(drvdata->clks[i]);
		if (ret) {
			dev_info(dev, "enable failed at clk #%d, ret = %d\n",
				 i, ret);
			i--;
			while (i >= 0)
				clk_disable_unprepare(drvdata->clks[i--]);

			return ret;
		}
	}
	if (CAM_DEBUG_ENABLED(RAW_CG)) {
		cg_dump_and_test(dev, CG_RMS0, 0);
		cg_dump_and_test(dev, CG_RMS1, 0);
	}

	return 0;
}
static const struct dev_pm_ops mtk_rms_pm_ops = {
	SET_RUNTIME_PM_OPS(mtk_rms_runtime_suspend,
			   mtk_rms_runtime_resume,
			   NULL  /* idle */)
};

static const struct of_device_id mtk_rms_of_ids[] = {
	{.compatible = "mediatek,cam-rms",},
	{}
};
MODULE_DEVICE_TABLE(of, mtk_rms_of_ids);

struct platform_driver mtk_cam_rms_driver = {
	.probe   = mtk_rms_probe,
	.remove  = mtk_rms_remove,
	.driver  = {
		.name           = "mtk-cam rms",
		.of_match_table = of_match_ptr(mtk_rms_of_ids),
		.pm             = &mtk_rms_pm_ops,
	}
};


int raw_to_tg_idx(int raw_id)
{
	int cammux_id_raw_start = GET_PLAT_HW(cammux_id_raw_start);

	return raw_id + cammux_id_raw_start;
}

//#define DEBUG_RAWI_R5
int raw_dump_debug_status(struct mtk_raw_device *dev, int dma_debug_dump)
{
	int need_smi_dump = 0;

	qof_mtcmos_raw_voter(dev, true);
	dump_seqence(dev);
	dump_dc_setting(dev);
	dump_cq_setting(dev);
	dump_tg_setting(dev, "debug");
	dump_dmatop_dc_st(dev);
	dump_dc_dbg_ln_history(dev);
	dump_interrupt(dev);
	dump_rms_reg(dev);
	dump_dmai(dev);
	dump_ae_reg(dev, 1);
	dump_awb_reg(dev, 1);
	dump_af_reg(dev, 1);
	dump_dmatop_slc(dev, 1, "debug");
	dump_wla_2_0(dev);
	dump_raw_slice_gals(dev);
	dump_vcore_gals(dev);
	dump_dcm_status(dev);
	dump_pmrg_reg(dev);
	qof_force_dump_all(dev);

	if (dma_debug_dump) {
		dump_topdebug_rdyreq_status(dev);

		if (dma_debug_dump & DD_DUMP_SRT) {
			if (raw_dump_debug_ufbc_status(dev))
				need_smi_dump |= DD_UFD_ERR;
		}

		if (dma_debug_dump & DD_DUMP_CQ)
			raw_dump_debug_cqi_status(dev);
	}

#ifdef DEBUG_RAWI_R5
	mtk_cam_dump_dma_debug(dev,
			       dev->base + 0x4000, /* DMATOP_BASE */
			       "RAWI_R5",
			       dbg_RAWI_R5, ARRAY_SIZE(dbg_RAWI_R5));
#endif

	/* avoid rdma TF */
	clear_reg(dev);
	qof_mtcmos_raw_voter(dev, false);

	if (dev->tg_overrun_handle_cnt > 0)
		need_smi_dump |= 1;

	return need_smi_dump;
}

void mtk_raw_push_dc_dbg_ln(struct mtk_raw_device *raw, u64 irq_boottime_ns)
{
	u32 idx = raw->dc_dbg_ln_idx;

	raw->dc_dbg_ln[idx].cur_boottime_ns = ktime_get_boottime_ns();
	raw->dc_dbg_ln[idx].irq_boottime_ns = irq_boottime_ns;
	raw->dc_dbg_ln[idx].rawi5 =
		readl(raw->dmatop_base + REG_CAMRAWDMATOP_DC_DBG_LINE_CNT_RAWI_R5);
	raw->dc_dbg_ln[idx].ufdi5 =
		readl(raw->dmatop_base + REG_CAMRAWDMATOP_DC_DBG_LINE_CNT_UFDI_R5);
	raw->dc_dbg_ln[idx].rawi2 =
		readl(raw->dmatop_base + REG_CAMRAWDMATOP_DC_DBG_LINE_CNT_RAWI_R2);
	raw->dc_dbg_ln[idx].ufdi2 =
		readl(raw->dmatop_base + REG_CAMRAWDMATOP_DC_DBG_LINE_CNT_UFDI_R2);

	raw->dc_dbg_ln_idx = ((raw->dc_dbg_ln_idx + 1) % DC_DBG_LN_STORE);
}
