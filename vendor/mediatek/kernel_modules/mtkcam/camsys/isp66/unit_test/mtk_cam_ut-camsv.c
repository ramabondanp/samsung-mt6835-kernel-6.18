// SPDX-License-Identifier: GPL-2.0
//
// Copyright (c) 2019 MediaTek Inc.

#include <linux/clk.h>
#include <linux/component.h>
#include <linux/dma-mapping.h>
#include <linux/interrupt.h>
#include <linux/iopoll.h>
#include <linux/module.h>
#include <linux/of_platform.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include "mtk_cam_ut.h"
#include "mtk_cam_ut-engines.h"
#include "../cam/mtk_cam-sv-regs.h"

#define SCQ_DEFAULT_CLK_RATE 208 // default 208MHz

static int debug_ddren_camsv_sw_mode;
module_param(debug_ddren_camsv_sw_mode, int, 0644);
MODULE_PARM_DESC(debug_ddren_camsv_sw_mode, "debug: 1 : active camsv hw mode");

#define CAMSV_WRITE_BITS(RegAddr, RegName, FieldName, FieldValue) do {\
	union RegName reg;\
	\
	reg.Raw = readl_relaxed(RegAddr);\
	reg.Bits.FieldName = FieldValue;\
	writel_relaxed(reg.Raw, RegAddr);\
} while (0)
#define CAMSV_WRITE_REG(RegAddr, RegValue) ({\
	writel_relaxed(RegValue, RegAddr);\
})
#define CAMSV_READ_BITS(RegAddr, RegName, FieldName) ({\
	union RegName reg;\
	\
	reg.Raw = readl_relaxed(RegAddr);\
	reg.Bits.FieldName;\
})
#define CAMSV_READ_REG(RegAddr) ({\
	unsigned int var;\
	\
	var = readl_relaxed(RegAddr);\
	var;\
})
#define CAMSV_IRQ_NUM 4
#define MAX_SV_HW_GROUPS 4
enum camsv_db_load_src {
	SV_DB_SRC_SUB_P1_DONE = 0,
	SV_DB_SRC_SOF         = 1,
	SV_DB_SRC_SUB_SOF     = 2,
};
enum camsv_module_id {
	CAMSV_START = 0,
	CAMSV_0 = CAMSV_START,
	CAMSV_1 = 1,
	CAMSV_2 = 2,
	CAMSV_3 = 3,
	CAMSV_4 = 4,
	CAMSV_5 = 5,
	CAMSV_6 = 6,
	CAMSV_7 = 7,
	CAMSV_8 = 8,
	CAMSV_9 = 9,
	CAMSV_10 = 10,
	CAMSV_11 = 11,
	CAMSV_12 = 12,
	CAMSV_13 = 13,
	CAMSV_14 = 14,
	CAMSV_15 = 15,
	CAMSV_END
};

enum camsv_tg_fmt {
	SV_TG_FMT_RAW8      = 0,
	SV_TG_FMT_RAW10     = 1,
	SV_TG_FMT_RAW12     = 2,
	SV_TG_FMT_YUV422    = 3,
	SV_TG_FMT_RAW14     = 4,
	SV_TG_FMT_RSV1      = 5,
	SV_TG_FMT_RSV2      = 6,
	SV_TG_FMT_JPG       = 7,
};
enum camsv_tg_swap {
	TG_SW_UYVY = 0,
	TG_SW_YUYV = 1,
	TG_SW_VYUY = 2,
	TG_SW_YVYU = 3,
};
enum camsv_tag_idx {
	SVTAG_START = 0,
	SVTAG_IMG_START = SVTAG_START,
	SVTAG_0 = SVTAG_IMG_START,
	SVTAG_1,
	SVTAG_2,
	SVTAG_3,
	SVTAG_IMG_END,
	SVTAG_META_START = SVTAG_IMG_END,
	SVTAG_4 = SVTAG_META_START,
	SVTAG_5,
	SVTAG_6,
	SVTAG_7,
	SVTAG_META_END,
	SVTAG_END = SVTAG_META_END,
};

static int ut_mtk_cam_sv_toggle_db(
	struct device *dev)
{
	int ret = 0;
	struct mtk_ut_camsv_device *sv_dev = dev_get_drvdata(dev);
	int val, val2;

	val = CAMSV_READ_REG(sv_dev->base_inner_host + REG_CAMSVCENTRAL_HOST_MODULE_DB);
	CAMSV_WRITE_BITS(sv_dev->base_host + REG_CAMSVCENTRAL_HOST_MODULE_DB,
		CAMSVCENTRAL_HOST_MODULE_DB, CAMSVCENTRAL_HOST_CAM_DB_EN, 0);
	CAMSV_WRITE_BITS(sv_dev->base_host + REG_CAMSVCENTRAL_HOST_MODULE_DB,
		CAMSVCENTRAL_HOST_MODULE_DB, CAMSVCENTRAL_HOST_CAM_DB_EN, 1);
	val2 = CAMSV_READ_REG(sv_dev->base_inner_host + REG_CAMSVCENTRAL_HOST_MODULE_DB);
	dev_info(sv_dev->dev, "%s 0x%x->0x%x\n", __func__, val, val2);
	return ret;
}

static int ut_sv_reset(struct device *dev)
{
	unsigned long end = jiffies + msecs_to_jiffies(100);
	struct mtk_ut_camsv_device *sv_dev = dev_get_drvdata(dev);
	int i;

	dev_info(dev, "%s: sw rst\n", __func__);
	writel_relaxed(0, sv_dev->base_host + REG_CAMSVDMA_HOST_SW_RST_CTL);
	writel_relaxed(1, sv_dev->base_host + REG_CAMSVDMA_HOST_SW_RST_CTL);
	wmb(); /* TBC */
	while (time_before(jiffies, end)) {
		if (readl(sv_dev->base_host + REG_CAMSVDMA_HOST_SW_RST_CTL) & 0x2)
			break;
		usleep_range(10, 20);
	}
	/* enable dma dcm after dma is idle */
	writel_relaxed(0, sv_dev->base_host + REG_CAMSVCENTRAL_HOST_CAMSV_DCM_DIS);
	writel_relaxed(0, sv_dev->base_host + REG_CAMSVCENTRAL_HOST_SW_CTL);
	writel_relaxed(1, sv_dev->base_host + REG_CAMSVCENTRAL_HOST_SW_CTL);
	writel_relaxed(0, sv_dev->base_host + REG_CAMSVDMA_HOST_SW_RST_CTL);
	writel_relaxed(0, sv_dev->base_host + REG_CAMSVCENTRAL_HOST_SW_CTL);
	wmb(); /* make sure committed */
	/* reset cq dma */
	writel_relaxed(0, sv_dev->base_host + REG_CAMSVSCQ_HOST_SW_CTL);
	writel_relaxed(1, sv_dev->base_host + REG_CAMSVSCQ_HOST_SW_CTL);
	wmb(); /* make sure committed */
	while (time_before(jiffies, end)) {
		if (readl(sv_dev->base_host + REG_CAMSVSCQ_HOST_SW_CTL) & 0x2)
			break;
		usleep_range(10, 20);
	}
	writel_relaxed(0, sv_dev->base_host + REG_CAMSVSCQ_HOST_SW_CTL);
	wmb(); /* make sure committed */

	/* avoid camsv tag data leakage */
	for (i = SVTAG_START; i < SVTAG_END; i++) {
		writel(0, sv_dev->base + REG_CAMSVCENTRAL_GRAB_PXL_TAG1 +
			CAMSVCENTRAL_GRAB_PXL_TAG_SHIFT * i);
		writel(0, sv_dev->base + REG_CAMSVCENTRAL_GRAB_LIN_TAG1 +
			CAMSVCENTRAL_GRAB_LIN_TAG_SHIFT * i);
	}
	wmb();/* make sure committed */
	dev_info(dev, "reset hw done\n");
	return 0;
}

static int ut_mtk_cam_sv_toggle_tg_db(
	struct device *dev)
{
	int ret = 0;
	struct mtk_ut_camsv_device *sv_dev = dev_get_drvdata(dev);
	int val, val2;

	val = CAMSV_READ_REG(sv_dev->base_inner_host + REG_CAMSVCENTRAL_HOST_PATH_CFG);
	CAMSV_WRITE_BITS(sv_dev->base_host + REG_CAMSVCENTRAL_HOST_PATH_CFG,
		CAMSVCENTRAL_HOST_PATH_CFG, CAMSVCENTRAL_HOST_SYNC_VF_EN_DB_LOAD_DIS, 1);
	CAMSV_WRITE_BITS(sv_dev->base_host + REG_CAMSVCENTRAL_HOST_PATH_CFG,
		CAMSVCENTRAL_HOST_PATH_CFG, CAMSVCENTRAL_HOST_SYNC_VF_EN_DB_LOAD_DIS, 0);
	val2 = CAMSV_READ_REG(sv_dev->base_inner_host + REG_CAMSVCENTRAL_HOST_PATH_CFG);
	dev_info(sv_dev->dev, "%s 0x%x->0x%x\n", __func__, val, val2);
	return ret;
}

static int ut_mtk_cam_sv_fbc_disable(
	struct device *dev)
{
	int ret = 0, tag_idx;
	struct mtk_ut_camsv_device *sv_dev = dev_get_drvdata(dev);
	/* camsv todo: close all fbc? */
	for (tag_idx = SVTAG_START; tag_idx < SVTAG_END; tag_idx++)
		CAMSV_WRITE_REG(sv_dev->base + REG_CAMSVCENTRAL_FBC0_TAG1 +
			CAMSVCENTRAL_FBC0_TAG_SHIFT * tag_idx, 0);
	return ret;
}

static int ut_mtk_camsv_central_common_disable(struct device *dev)
{
	int ret = 0, tag_idx;
	struct mtk_ut_camsv_device *sv_dev = dev_get_drvdata(dev);

	/* disable dma dcm before do dma reset */
	writel(1, sv_dev->base_host + REG_CAMSVCENTRAL_HOST_CAMSV_DCM_DIS);

	/* turn off interrupt */
	for (tag_idx = SVTAG_START; tag_idx < SVTAG_END; tag_idx++)
		CAMSV_WRITE_REG(sv_dev->base + REG_CAMSVCENTRAL_STATUS_EN_TAG1 +
			CAMSVCENTRAL_STATUS_EN_TAG_SHIFT * tag_idx, 0);

	/* bypass tg_mode function before vf off */
	CAMSV_WRITE_BITS(sv_dev->base_host + REG_CAMSVCENTRAL_HOST_SEN_MODE,
		CAMSVCENTRAL_HOST_SEN_MODE, CAMSVCENTRAL_HOST_TG_MODE_OFF, 1);

	CAMSV_WRITE_BITS(sv_dev->base + REG_CAMSVCENTRAL_VF_CON_MULTI1,
		CAMSVCENTRAL_VF_CON_MULTI1, CAMSVCENTRAL_VFDATA_EN, 0);
	CAMSV_WRITE_BITS(sv_dev->base + REG_CAMSVCENTRAL_VF_CON_MULTI2,
		CAMSVCENTRAL_VF_CON_MULTI2, CAMSVCENTRAL_VFDATA_EN_MULTI2, 0);
	CAMSV_WRITE_BITS(sv_dev->base + REG_CAMSVCENTRAL_VF_CON_MULTI3,
		CAMSVCENTRAL_VF_CON_MULTI3, CAMSVCENTRAL_VFDATA_EN_MULTI3, 0);
	CAMSV_WRITE_BITS(sv_dev->base + REG_CAMSVCENTRAL_VF_CON_MULTI4,
		CAMSVCENTRAL_VF_CON_MULTI4, CAMSVCENTRAL_VFDATA_EN_MULTI4, 0);
	ut_mtk_cam_sv_toggle_tg_db(dev);

	CAMSV_WRITE_BITS(sv_dev->base_host + REG_CAMSVCENTRAL_HOST_SEN_MODE,
		CAMSVCENTRAL_HOST_SEN_MODE, CAMSVCENTRAL_HOST_CMOS_EN, 0);

	ut_sv_reset(dev);

	for (tag_idx = SVTAG_START; tag_idx < SVTAG_END; tag_idx++) {
		CAMSV_WRITE_BITS(sv_dev->base + REG_CAMSVCENTRAL_CONFG_TAG1 +
			CAMSVCENTRAL_CONFG_TAG_SHIFT * tag_idx,
			CAMSVCENTRAL_CONFG_TAG1, CAMSVCENTRAL_DMA_EN_IMG_TAG1, 0);
		CAMSV_WRITE_BITS(sv_dev->base + REG_CAMSVCENTRAL_CONFG_TAG1 +
			CAMSVCENTRAL_CONFG_TAG_SHIFT * tag_idx,
			CAMSVCENTRAL_CONFG_TAG1, CAMSVCENTRAL_DMA_EN_LEN_TAG1, 0);
	}
	CAMSV_WRITE_REG(sv_dev->base_host + REG_CAMSVCENTRAL_HOST_DCIF_SET, 0);
	CAMSV_WRITE_REG(sv_dev->base_host + REG_CAMSVCENTRAL_HOST_DCIF_SEL, 0);
	ut_mtk_cam_sv_toggle_db(dev);
	return ret;
}

static int ut_mtk_camsv_cq_disable(
	struct device *dev)
{
	int ret = 0;
	struct mtk_ut_camsv_device *sv_dev = dev_get_drvdata(dev);

	CAMSV_WRITE_BITS(sv_dev->base_host + REG_CAMSVSCQ_HOST_CQ_SUB_THR0_CTL,
		CAMSVSCQ_HOST_CQ_SUB_THR0_CTL, CAMSVSCQ_HOST_CQ_SUB_THR0_EN, 0);
	return ret;
}

static int ut_mtk_camsv_central_common_enable(
	struct device *dev)
{
	int ret = 0;
	struct mtk_ut_camsv_device *sv_dev = dev_get_drvdata(dev);

	CAMSV_WRITE_BITS(sv_dev->base_host + REG_CAMSVCENTRAL_HOST_SEN_MODE,
		CAMSVCENTRAL_HOST_SEN_MODE, CAMSVCENTRAL_HOST_CMOS_EN, 1);

	CAMSV_WRITE_BITS(sv_dev->base + REG_CAMSVCENTRAL_VF_CON_MULTI1,
		CAMSVCENTRAL_VF_CON_MULTI1, CAMSVCENTRAL_VFDATA_EN, 1);

	dev_info(sv_dev->dev, "%s sen_mode:0x%x vf_con:0x%x\n",
		__func__,
		CAMSV_READ_REG(sv_dev->base_host + REG_CAMSVCENTRAL_HOST_SEN_MODE),
		CAMSV_READ_REG(sv_dev->base + REG_CAMSVCENTRAL_VF_CON_MULTI1));
	return ret;
}

static int ut_mtk_cam_sv_cq_config(struct device *dev)
{
	struct mtk_ut_camsv_device *camsv_dev = dev_get_drvdata(dev);
	/* cq en */
	CAMSV_WRITE_BITS(camsv_dev->base_scq + REG_CAMSV_MULTI_THREAD_CQ_THREAD1_THR,
		CAMSV_MULTI_THREAD_CQ_THREAD1_THR, CAMSV_MULTI_THREAD_CQ_THREAD1_STAGGER_MODE, 0);
	/* todo: cq subsample mode */
	CAMSV_WRITE_BITS(camsv_dev->base_scq + REG_CAMSV_MULTI_THREAD_CQ_THREAD1_THR,
		CAMSV_MULTI_THREAD_CQ_THREAD1_THR, CAMSV_MULTI_THREAD_CQ_THREAD1_SUBSAMPLE_EN, 0);

	/* cq sub en */
	CAMSV_WRITE_BITS(camsv_dev->base_host + REG_CAMSVSCQ_HOST_CQ_SUB_EN,
		CAMSVSCQ_HOST_CQ_SUB_EN, CAMSVSCQ_HOST_CQ_SUB_DB_EN, 1);

	/* scq start period */
	CAMSV_WRITE_REG(camsv_dev->base_scq  + REG_CAMSV_MULTI_THREAD_CQ_THREAD1_START_PERIOD,
		0xFFFFFFFF);

	/* cq sub thr0 ctl */
	CAMSV_WRITE_BITS(camsv_dev->base_host + REG_CAMSVSCQ_HOST_CQ_SUB_THR0_CTL,
		CAMSVSCQ_HOST_CQ_SUB_THR0_CTL, CAMSVSCQ_HOST_CQ_SUB_THR0_MODE, 1);
	CAMSV_WRITE_BITS(camsv_dev->base_host + REG_CAMSVSCQ_HOST_CQ_SUB_THR0_CTL,
		CAMSVSCQ_HOST_CQ_SUB_THR0_CTL, CAMSVSCQ_HOST_CQ_SUB_THR0_EN, 1);

	/* cq int en */
	CAMSV_WRITE_BITS(camsv_dev->base_scq + REG_CAMSV_MULTI_THREAD_CQ_THR1_STATUS_EN,
		CAMSV_MULTI_THREAD_CQ_THR1_STATUS_EN, CAMSV_MULTI_THREAD_CQ_THR1_THR_DONE_ST_EN, 1);
	wmb(); /* TBC */

	dev_info(camsv_dev->dev, "[%s] cq_en:0x%x start_period:0x%x cq_sub_thr0_ctl:0x%x cq_int_en:0x%x\n",
		__func__,
		CAMSV_READ_REG(camsv_dev->base_host + REG_CAMSVSCQ_HOST_CQ_SUB_EN),
		CAMSV_READ_REG(camsv_dev->base_scq + REG_CAMSV_MULTI_THREAD_CQ_THREAD1_START_PERIOD),
		CAMSV_READ_REG(camsv_dev->base_host + REG_CAMSVSCQ_HOST_CQ_SUB_THR0_CTL),
		CAMSV_READ_REG(camsv_dev->base_scq + REG_CAMSV_MULTI_THREAD_CQ_THR1_STATUS_EN));

	return 0;
}

#define HW_TIMER_INC_PERIOD   0x2
#define DDR_GEN_BEFORE_US     3
#define QOS_GEN_BEFORE_US     100

static int ut_mtk_cam_sv_ddren_config(struct device *dev)
{
	struct mtk_ut_camsv_device *camsv_dev = dev_get_drvdata(dev);
	int ddr_gen_pulse = 0;
	int frm_time_us = 33333;

	ddr_gen_pulse = (frm_time_us - DDR_GEN_BEFORE_US) * SCQ_DEFAULT_CLK_RATE /
		(2 * (HW_TIMER_INC_PERIOD + 1)) - 1;

	if (debug_ddren_camsv_sw_mode) {
		/* sw ddr en */
		CAMSV_WRITE_BITS(camsv_dev->base_host + REG_CAMSVCENTRAL_HOST_DDR_CFG,
			CAMSVCENTRAL_HOST_DDR_CFG, CAMSVCENTRAL_HOST_DDR_SET, 1);

		/* cq en */
		CAMSV_WRITE_BITS(camsv_dev->base_host + REG_CAMSVCENTRAL_HOST_DDR_CFG,
			CAMSVCENTRAL_HOST_DDR_CFG, CAMSVCENTRAL_HOST_DDR_OR_CQ_EN, 1);
	} else {
		/* hw mode */
		CAMSV_WRITE_BITS(camsv_dev->base_host + REG_CAMSVCENTRAL_HOST_DDR_CFG,
			CAMSVCENTRAL_HOST_DDR_CFG, CAMSVCENTRAL_HOST_DDR_MODE_SEL, 0);

		/* ddr timer en */
		CAMSV_WRITE_BITS(camsv_dev->base_host + REG_CAMSVCENTRAL_HOST_DDR_CFG,
			CAMSVCENTRAL_HOST_DDR_CFG, CAMSVCENTRAL_HOST_DDR_TIMER_EN, 1);

		/* ddr threshold */
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVCENTRAL_HOST_DDR_THRESHOLD,
			ddr_gen_pulse);
	}

	return 0;
}

static int ut_mtk_cam_sv_bw_qos_config(struct device *dev)
{
	struct mtk_ut_camsv_device *camsv_dev = dev_get_drvdata(dev);
	int frm_time_us = 33333;
	int qos_gen_pulse = 0;

	qos_gen_pulse = (frm_time_us - QOS_GEN_BEFORE_US) * SCQ_DEFAULT_CLK_RATE /
		(2 * (HW_TIMER_INC_PERIOD + 1)) - 1;

	if (debug_ddren_camsv_sw_mode) {
		/* sw bw_qos en */
		CAMSV_WRITE_BITS(camsv_dev->base_host + REG_CAMSVCENTRAL_HOST_BW_QOS_CFG,
			CAMSVCENTRAL_HOST_BW_QOS_CFG, CAMSVCENTRAL_HOST_BW_QOS_SET, 1);

		/* cq en */
		CAMSV_WRITE_BITS(camsv_dev->base_host + REG_CAMSVCENTRAL_HOST_BW_QOS_CFG,
			CAMSVCENTRAL_HOST_BW_QOS_CFG, CAMSVCENTRAL_HOST_BW_QOS_OR_CQ_EN, 1);
	} else {
		/* hw mode */
		CAMSV_WRITE_BITS(camsv_dev->base_host + REG_CAMSVCENTRAL_HOST_BW_QOS_CFG,
			CAMSVCENTRAL_HOST_BW_QOS_CFG, CAMSVCENTRAL_HOST_BW_QOS_MODE_SEL, 0);

		/* ddr timer en */
		CAMSV_WRITE_BITS(camsv_dev->base_host + REG_CAMSVCENTRAL_HOST_BW_QOS_CFG,
			CAMSVCENTRAL_HOST_BW_QOS_CFG, CAMSVCENTRAL_HOST_BW_QOS_TIMER_EN, 1);

		/* ddr threshold */
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVCENTRAL_HOST_BW_QOS_THRESHOLD,
			qos_gen_pulse);
	}

	return 0;
}

static int ut_mtk_cam_sv_dmao_common_config(
	struct device *dev)
{
	int ret = 0;
	struct mtk_ut_camsv_device *camsv_dev = dev_get_drvdata(dev);

	switch (camsv_dev->id) {
	case CAMSV_0:
		/* wdma 1 */
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON3_IMG_1, 0x86660555);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON2_IMG_1, 0x14440333);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON1_IMG_1, 0x12220111);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON4_IMG_1, 0x81110000);
		/* wdma 2 */
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON3_IMG_2, 0x84000355);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON2_IMG_2, 0x12AB0200);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON1_IMG_2, 0x115600AB);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON4_IMG_2, 0x80AB0000);
		break;
	case CAMSV_1:
		/* wdma 1 */
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON3_IMG_1, 0x86660555);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON2_IMG_1, 0x14440333);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON1_IMG_1, 0x12220111);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON4_IMG_1, 0x81110000);
		/* wdma 2 */
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON3_IMG_2, 0x84000355);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON2_IMG_2, 0x12AB0200);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON1_IMG_2, 0x115600AB);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON4_IMG_2, 0x80AB0000);
		break;
	case CAMSV_2:
		/* wdma1 */
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON3_IMG_1, 0x84CE0401);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON2_IMG_1, 0x13340267);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON1_IMG_1, 0x119A00CD);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON4_IMG_1, 0x80CD0000);
		break;
	case CAMSV_3:
		/* imgo */
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON3_IMG_1, 0x83000280);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON2_IMG_1, 0x12000180);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON1_IMG_1, 0x11000080);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON4_IMG_1, 0x80800000);
		break;
	case CAMSV_4:
		/* imgo */
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON3_IMG_1, 0x80D800B4);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON2_IMG_1, 0x1090006C);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON1_IMG_1, 0x10480024);
		CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVDMA_HOST_CON4_IMG_1, 0x80240000);
		break;
	}
	/* cqi */
	CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVCQI_E1_ORIRDMA_CON0, 0x10000040);
	CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVCQI_E1_ORIRDMA_CON1, 0x000D0007);
	CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVCQI_E1_ORIRDMA_CON2, 0x001A0014);
	CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVCQI_E1_ORIRDMA_CON3, 0x00270020);
	CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVCQI_E1_ORIRDMA_CON4, 0x00070000);
	CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVCQI_E2_ORIRDMA_CON0, 0x10000040);
	CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVCQI_E2_ORIRDMA_CON1, 0x000D0007);
	CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVCQI_E2_ORIRDMA_CON2, 0x001A0014);
	CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVCQI_E2_ORIRDMA_CON3, 0x00270020);
	CAMSV_WRITE_REG(camsv_dev->base_host + REG_CAMSVCQI_E2_ORIRDMA_CON4, 0x00070000);
	return ret;
}
static int ut_camsv_apply_cq(struct device *dev,
			    dma_addr_t cq_addr, unsigned int cq_size, unsigned int cq_offset,
			    unsigned int sub_cq_size, unsigned int sub_cq_offset)
{
	struct mtk_ut_camsv_device *sv_dev = dev_get_drvdata(dev);
	#define CQ_VADDR_MASK 0xffffffff
	u32 cq_addr_lsb = (cq_addr + cq_offset) & CQ_VADDR_MASK;
	u32 cq_addr_msb = ((cq_addr + cq_offset) >> 32);

	CAMSV_WRITE_REG(sv_dev->base_scq  + REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR1_DESC_SIZE_MAIN,
		cq_size);
	CAMSV_WRITE_REG(sv_dev->base_scq  + REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR1_BASEADDR_MAIN_MSB,
		cq_addr_msb);
	CAMSV_WRITE_REG(sv_dev->base_scq  + REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR1_BASEADDR_MAIN,
		cq_addr_lsb);
	CAMSV_WRITE_BITS(sv_dev->base_scq + REG_CAMSV_MULTI_THREAD_CQ_THREAD1_THR_CTL,
			CAMSV_MULTI_THREAD_CQ_THREAD1_THR_CTL, CAMSV_MULTI_THREAD_CQ_THREAD1_THR_START, 1);
	dev_info(sv_dev->dev, "apply camsv scq: addr_msb:0x%x addr_lsb:0x%x size:%d",
			cq_addr_msb, cq_addr_lsb, cq_size);
	return 0;
}
static int ut_camsv_initialize(struct device *dev, void *ext_params)
{
	ut_mtk_cam_sv_dmao_common_config(dev);
	ut_mtk_cam_sv_ddren_config(dev);
	ut_mtk_cam_sv_bw_qos_config(dev);
	ut_mtk_cam_sv_cq_config(dev);
	return 0;
}
static int ut_camsv_s_stream(struct device *dev, enum streaming_enum on)
{
	int ret = 0;

	dev_info(dev, "%s: %d\n", __func__, on);
	if (on)
		ret = ut_mtk_camsv_central_common_enable(dev);
	else {
		ret = ut_mtk_camsv_cq_disable(dev) ||
			ut_mtk_camsv_central_common_disable(dev) ||
			ut_mtk_cam_sv_fbc_disable(dev);
	}
	return ret;
}
static int ut_camsv_dev_config(struct device *dev,
	struct mtkcam_ipi_input_param *cfg_in_param)
{
	int ret = 0;
	return ret;
}
static void ut_camsv_set_ops(struct device *dev)
{
	struct mtk_ut_camsv_device *sv_dev = dev_get_drvdata(dev);

	sv_dev->ops.initialize = ut_camsv_initialize;
	sv_dev->ops.reset = ut_sv_reset;
	sv_dev->ops.s_stream = ut_camsv_s_stream;
	sv_dev->ops.dev_config = ut_camsv_dev_config;
	sv_dev->ops.apply_cq = ut_camsv_apply_cq;
}
static int mtk_ut_camsv_component_bind(struct device *dev,
				     struct device *master, void *data)
{
	struct mtk_ut_camsv_device *sv_dev = dev_get_drvdata(dev);
	struct mtk_cam_ut *ut = data;
	struct ut_event evt;

	if (!data) {
		dev_info(dev, "no master data\n");
		return -1;
	}
	if (!ut->camsv) {
		dev_info(dev, "no camsv arr, num of camsv %d\n", ut->num_camsv);
		return -1;
	}
	ut->camsv[sv_dev->id] = dev;
	evt.mask = EVENT_SV_SOF | EVENT_CQ_DONE | EVENT_SW_P1_DONE | EVENT_CQ_MAIN_TRIG_DLY;
	add_listener(&sv_dev->event_src, &ut->listener, evt);
	return 0;
}

static int mtk_cam_ut_sv_debug_dump(struct mtk_ut_camsv_device *sv_dev, unsigned int error_tags)
{
	unsigned int i;
	unsigned int tg_sen_mode, tg_vf_con, tg_path_cfg;
	unsigned int seq_no_inner, seq_no_outer;
	unsigned int tag_fmt, tag_cfg;
	unsigned int tag_fbc_status, tag_addr, tag_addr_msb;
	unsigned int frm_size, frm_size_r, grab_pix, grab_lin;
	unsigned int dcif_set, dcif_sel;
	unsigned int first_tag, last_tag, group_info;

	/* check tg setting */
	tg_sen_mode = readl_relaxed(sv_dev->base_inner_host + REG_CAMSVCENTRAL_HOST_SEN_MODE);
	tg_vf_con = readl_relaxed(sv_dev->base_inner + REG_CAMSVCENTRAL_VF_CON_MULTI1);
	tg_path_cfg = readl_relaxed(sv_dev->base_inner_host + REG_CAMSVCENTRAL_HOST_PATH_CFG);
	dev_info(sv_dev->dev,
		"tg_sen_mode:0x%x tg_vf_con:0x%x tg_path_cfg:0x%x\n",
		tg_sen_mode, tg_vf_con, tg_path_cfg);

	for (i = 0; i < SVTAG_END; i++) {
		if ((error_tags & (1 << i)) == 0)
			continue;
		/* check frame setting and status for each tag */
		writel_relaxed((i << 22) + (i << 27),
			sv_dev->base_inner_host + REG_CAMSVCENTRAL_HOST_TAG_R_SEL);

		seq_no_inner =
		readl_relaxed(sv_dev->base_inner + REG_CAMSVCENTRAL_FH_SPARE_TAG1 +
			CAMSVCENTRAL_FH_SPARE_SHIFT * i);
		seq_no_outer =
		readl_relaxed(sv_dev->base + REG_CAMSVCENTRAL_FH_SPARE_TAG1 +
			CAMSVCENTRAL_FH_SPARE_SHIFT * i);
		tag_fmt =
		readl_relaxed(sv_dev->base_inner + REG_CAMSVCENTRAL_FORMAT_TAG1 +
			CAMSVCENTRAL_FORMAT_TAG_SHIFT * i);
		tag_cfg =
		readl_relaxed(sv_dev->base_inner + REG_CAMSVCENTRAL_CONFG_TAG1 +
			CAMSVCENTRAL_CONFG_TAG_SHIFT * i);
		tag_fbc_status =
		readl_relaxed(sv_dev->base_inner + REG_CAMSVCENTRAL_FBC1_TAG1 +
			CAMSVCENTRAL_FBC1_TAG_SHIFT * i);
		tag_addr_msb =
			readl_relaxed(sv_dev->base_inner_dma +
			REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG1A +
			CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG_SHIFT * i);
		tag_addr =
			readl_relaxed(sv_dev->base_inner_dma + REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG1A
			+ i * CAMSVDMATOP_WDMA_BASE_ADDR_IMG_SHIFT);
		frm_size =
			readl_relaxed(sv_dev->base_inner_host + REG_CAMSVCENTRAL_HOST_FRMSIZE_ST);
		frm_size_r =
			readl_relaxed(sv_dev->base_inner_host + REG_CAMSVCENTRAL_HOST_FRMSIZE_ST_R);
		grab_pix =
			readl_relaxed(sv_dev->base_inner + REG_CAMSVCENTRAL_GRAB_PXL_TAG1 +
			CAMSVCENTRAL_GRAB_PXL_TAG_SHIFT * i);
		grab_lin =
			readl_relaxed(sv_dev->base_inner + REG_CAMSVCENTRAL_GRAB_LIN_TAG1 +
			CAMSVCENTRAL_GRAB_LIN_TAG_SHIFT * i);

		dev_info_ratelimited(sv_dev->dev,
			"tag_idx:%d seq_no:%d_%d fmt:0x%x cfg:0x%x fbc_status:0x%x addr:0x%x_%x frm_size:0x%x frm_size_r:0x%x grab_pix:0x%x grab_lin:0x%x\n",
			i, seq_no_inner, seq_no_outer, tag_fmt, tag_cfg,
			tag_fbc_status, tag_addr_msb, tag_addr,
			frm_size, frm_size_r, grab_pix, grab_lin);
		dev_info(sv_dev->dev, "tag:%d imgo_stride_img_a:0x%x imgo_addr_img_a:0x%x_%x",
			i,
			readl_relaxed(sv_dev->base_inner_dma +
				REG_CAMSVDMATOP_WDMA_BASIC_IMG1A +
				i * CAMSVDMATOP_WDMA_BASIC_IMG_SHIFT),
			readl_relaxed(sv_dev->base_inner_dma +
				REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG1A +
				i * CAMSVDMATOP_WDMA_BASE_ADDR_IMG_SHIFT),
			readl_relaxed(sv_dev->base_inner_dma +
				REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG1A +
				i * CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG_SHIFT));

		dev_info(sv_dev->dev, "tag:%d imgo_stride_img_b:0x%x imgo_addr_img_b:0x%x_%x stride_len_a:0x%x addr_len_a:0x%x_%x stride_len_b:0x%x addr_len_b:0x%x_%x",
			i,
			readl_relaxed(sv_dev->base_inner_dma +
				REG_CAMSVDMATOP_WDMA_BASIC_IMG1B +
				i * CAMSVDMATOP_WDMA_BASIC_IMG_SHIFT),
			readl_relaxed(sv_dev->base_inner_dma +
				REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG1B +
				i * CAMSVDMATOP_WDMA_BASE_ADDR_IMG_SHIFT),
			readl_relaxed(sv_dev->base_inner_dma +
				REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG1B +
				i * CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG_SHIFT),
			readl_relaxed(sv_dev->base_inner_dma +
				REG_CAMSVDMATOP_WDMA_BASIC_LEN1A +
				i * CAMSVDMATOP_WDMA_BASIC_IMG_SHIFT),
			readl_relaxed(sv_dev->base_inner_dma +
				REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN1A +
				i * CAMSVDMATOP_WDMA_BASE_ADDR_IMG_SHIFT),
			readl_relaxed(sv_dev->base_inner_dma +
				REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN1A +
				i * CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG_SHIFT),
			readl_relaxed(sv_dev->base_inner_dma +
				REG_CAMSVDMATOP_WDMA_BASIC_LEN1B +
				i * CAMSVDMATOP_WDMA_BASIC_IMG_SHIFT),
			readl_relaxed(sv_dev->base_inner_dma +
				REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN1B +
				i * CAMSVDMATOP_WDMA_BASE_ADDR_IMG_SHIFT),
			readl_relaxed(sv_dev->base_inner_dma +
				REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN1B +
				i * CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG_SHIFT));
	}

	/* check dcif setting */
	dcif_set = readl_relaxed(sv_dev->base_inner_host + REG_CAMSVCENTRAL_HOST_DCIF_SET);
	dcif_sel = readl_relaxed(sv_dev->base_inner_host + REG_CAMSVCENTRAL_HOST_DCIF_SEL);
	dev_info(sv_dev->dev, "dcif_set:0x%x dcif_sel:0x%x\n",
		dcif_set, dcif_sel);

	/* check tag/group setting */
	first_tag = readl_relaxed(sv_dev->base_inner + REG_CAMSVCENTRAL_VM1_FIRST_TAG);
	last_tag = readl_relaxed(sv_dev->base_inner + REG_CAMSVCENTRAL_VM1_LAST_TAG);
	for (i = 0; i < 4; i++) {
		group_info = readl_relaxed(sv_dev->base_inner_host + REG_CAMSVCENTRAL_HOST_GROUP_TAG0 +
			CAMSVCENTRAL_GROUP_TAG_SHIFT * i);
		dev_info_ratelimited(sv_dev->dev, "group[%d]:0x%x\n", i, group_info);
	}
	dev_info_ratelimited(sv_dev->dev, "first_tag:0x%x last_tag:0x%x\n",
		first_tag, last_tag);

	return 0;
}
static void mtk_ut_camsv_component_unbind(struct device *dev,
					struct device *master, void *data)
{
	struct mtk_ut_camsv_device *sv_dev = dev_get_drvdata(dev);
	struct mtk_cam_ut *ut = data;

	ut->camsv[sv_dev->id] = NULL;
	remove_listener(&sv_dev->event_src, &ut->listener);
}
static const struct component_ops mtk_ut_camsv_component_ops = {
	.bind = mtk_ut_camsv_component_bind,
	.unbind = mtk_ut_camsv_component_unbind,
};

static irqreturn_t ut_mtk_irq_camsv(int irq, void *data)
{
	struct mtk_ut_camsv_device *camsv = data;
	struct ut_event event;
	unsigned int tag_status = 0, vm_status = 0;
	unsigned int sof_status = 0, err_tags = 0, done_status = 0, cq_done_status = 0;
	unsigned int tag_idx = 0, vm_idx = 0;

	for (tag_idx = SVTAG_START; tag_idx < SVTAG_END; tag_idx++) {
		tag_status =
			CAMSV_READ_REG(camsv->base +
					REG_CAMSVCENTRAL_STATUS_TAG1 +
					CAMSVCENTRAL_STATUS_TAG_SHIFT * tag_idx);
		dev_info(camsv->dev, "tag_idx:0x%x tag_status:0x%x ", tag_idx, tag_status);
		if ((tag_status & CAMSVCENTRAL_GRAB_ERR_TAG_MASK) ||
		    (tag_status & CAMSVCENTRAL_OVRUN_ERR_TAG_MASK) ||
		    (tag_status & CAMSVCENTRAL_DB_LOAD_ERR_MASK))
			err_tags |= (1 << tag_idx);

		if (tag_status & CAMSVCENTRAL_SOF_ST_TAG_MASK)
			sof_status |= (1 << tag_idx);
	}

	for (vm_idx = 0; vm_idx < MAX_SV_HW_GROUPS; vm_idx++) {
		vm_status = CAMSV_READ_REG(camsv->base + REG_CAMSVCENTRAL_STATUS_VM1 +
					CAMSVCENTRAL_STATUS_VM_SHIFT * vm_idx);
		dev_info(camsv->dev, "vm_idx:0x%x vm_status:0x%x ", vm_idx, vm_status);
		if (vm_status & CAMSVCENTRAL_SW_PASS1_DONE_0_ST_MASK)
			done_status |= (1 << vm_idx);
	}

	cq_done_status =
		CAMSV_READ_REG(camsv->base_scq + REG_CAMSV_MULTI_THREAD_CQ_THR1_STATUS);

	//mtk_cam_ut_sv_debug_dump(camsv, 0x70);

	if (err_tags) {
		dev_info(camsv->dev, "err_tag:0x%x", err_tags);
		mtk_cam_ut_sv_debug_dump(camsv, err_tags);
		return IRQ_HANDLED;
	}

	event.mask = 0;

	if (sof_status && !camsv->is_dc_mode) {
		event.mask |= EVENT_SV_SOF;
		dev_info(camsv->dev, "sof_status:0x%x", sof_status);
	}

	if (cq_done_status & CAMSV_MULTI_THREAD_CQ_THR1_THR_DONE_ST_MASK) {
		event.mask |= EVENT_CQ_DONE;
		dev_info(camsv->dev, "cq_done_status:0x%x", cq_done_status);
	}

	if (done_status && !camsv->is_dc_mode) {
		event.mask |= EVENT_SW_P1_DONE;
		dev_info(camsv->dev, "done_status:0x%x", done_status);
	}

	if (event.mask) {
		dev_info(camsv->dev, "send event 0x%x\n", event.mask);
		send_event(&camsv->event_src, event);
	}
	return IRQ_HANDLED;
}

static int mtk_ut_camsv_of_probe(struct platform_device *pdev,
			    struct mtk_ut_camsv_device *camsv)
{
	struct device *dev = &pdev->dev;
	struct resource *res;
	int irq[CAMSV_IRQ_NUM], clks, ret;
	int i;

	ret = of_property_read_u32(dev->of_node, "mediatek,camsv-id",
				   &camsv->id);
	dev_info(dev, "id = %d\n", camsv->id);
	if (ret) {
		dev_info(dev, "missing camsvid property\n");
		return ret;
	}
	ret = of_property_read_u32(dev->of_node, "mediatek,cammux-id",
						       &camsv->cammux_id);
	if (ret) {
		dev_info(dev, "missing cammux id property\n");
		return ret;
	}

	/* base host outer register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "base_host");
	if (!res) {
		dev_info(dev, "failed to get mem\n");
		return -ENODEV;
	}
	camsv->base_host = devm_ioremap_resource(dev, res);
	if (IS_ERR(camsv->base_host)) {
		dev_info(dev, "failed to map register base host\n");
		return PTR_ERR(camsv->base_host);
	}
	dev_info(dev, "camsv, map_addr=0x%p\n", camsv->base_host);

	/* base outer register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "base");
	if (!res) {
		dev_info(dev, "failed to get mem\n");
		return -ENODEV;
	}
	camsv->base = devm_ioremap_resource(dev, res);
	if (IS_ERR(camsv->base)) {
		dev_info(dev, "failed to map register base\n");
		return PTR_ERR(camsv->base);
	}
	dev_info(dev, "camsv, map_addr=0x%p\n", camsv->base);
	/* base dma outer register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "base_DMA");
	if (!res) {
		dev_info(dev, "failed to get mem\n");
		return -ENODEV;
	}
	camsv->base_dma = devm_ioremap_resource(dev, res);
	if (IS_ERR(camsv->base_dma)) {
		dev_info(dev, "failed to map register base dma\n");
		return PTR_ERR(camsv->base_dma);
	}
	dev_info(dev, "camsv, map_addr=0x%p\n", camsv->base_dma);
	/* base scq outer register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "base_SCQ");
	if (!res) {
		dev_info(dev, "failed to get mem\n");
		return -ENODEV;
	}
	camsv->base_scq = devm_ioremap_resource(dev, res);
	if (IS_ERR(camsv->base_scq)) {
		dev_info(dev, "failed to map register base scq\n");
		return PTR_ERR(camsv->base_scq);
	}
	dev_info(dev, "camsv, map_addr=0x%p\n", camsv->base_scq);

	/* base inner host register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "inner_base_host");
	if (!res) {
		dev_info(dev, "failed to get mem\n");
		return -ENODEV;
	}
	camsv->base_inner_host = devm_ioremap_resource(dev, res);
	if (IS_ERR(camsv->base_inner_host)) {
		dev_info(dev, "failed to map register inner base host\n");
		return PTR_ERR(camsv->base_inner_host);
	}
	dev_info(dev, "camsv, map_addr(inner)=0x%p\n", camsv->base_inner_host);

	/* base inner register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "inner_base");
	if (!res) {
		dev_info(dev, "failed to get mem\n");
		return -ENODEV;
	}
	camsv->base_inner = devm_ioremap_resource(dev, res);
	if (IS_ERR(camsv->base_inner)) {
		dev_info(dev, "failed to map register inner base\n");
		return PTR_ERR(camsv->base_inner);
	}
	dev_info(dev, "camsv, map_addr(inner)=0x%p\n", camsv->base_inner);
	/* base inner dma register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "inner_base_DMA");
	if (!res) {
		dev_info(dev, "failed to get mem\n");
		return -ENODEV;
	}
	camsv->base_inner_dma = devm_ioremap_resource(dev, res);
	if (IS_ERR(camsv->base_inner_dma)) {
		dev_info(dev, "failed to map register inner base dma\n");
		return PTR_ERR(camsv->base_inner_dma);
	}
	dev_info(dev, "camsv, map_addr(inner dma)=0x%p\n", camsv->base_inner_dma);
	/* base inner scq register */
	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "inner_base_SCQ");
	if (!res) {
		dev_info(dev, "failed to get mem\n");
		return -ENODEV;
	}
	camsv->base_inner_scq = devm_ioremap_resource(dev, res);
	if (IS_ERR(camsv->base_inner_scq)) {
		dev_info(dev, "failed to map register inner base scq\n");
		return PTR_ERR(camsv->base_inner_scq);
	}
	dev_info(dev, "camsv, map_addr(inner scq)=0x%p\n", camsv->base_inner_scq);

	for (i = 0; i < CAMSV_IRQ_NUM; i++) {
		irq[i] = platform_get_irq(pdev, i);
		if (!irq[i]) {
			dev_info(dev, "failed to get irq %d\n", i);
			return -ENODEV;
		}
	}
	for (i = 0; i < CAMSV_IRQ_NUM; i++) {
		ret = devm_request_irq(dev, irq[i],
					ut_mtk_irq_camsv,
					0, dev_name(dev), camsv);
		if (ret) {
			dev_info(dev, "failed to request irq=%d\n", irq[i]);
			return ret;
		}
		dev_info(dev, "registered irq=%d\n", irq[i]);
	}

	clks = of_count_phandle_with_args(pdev->dev.of_node,
				"clocks", "#clock-cells");
	camsv->num_clks = (clks == -ENOENT) ? 0:clks;
	dev_info(dev, "clk_num:%d\n", camsv->num_clks);
	if (camsv->num_clks) {
		camsv->clks = devm_kcalloc(dev, camsv->num_clks,
						sizeof(*camsv->clks), GFP_KERNEL);
		if (!camsv->clks)
			return -ENOMEM;
	}
	for (i = 0; i < camsv->num_clks; i++) {
		camsv->clks[i] = of_clk_get(pdev->dev.of_node, i);
		if (IS_ERR(camsv->clks[i])) {
			dev_info(dev, "failed to get clk %d\n", i);
			return -ENODEV;
		}
	}
	return 0;
}
static int mtk_ut_camsv_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mtk_ut_camsv_device *camsv;
	int ret;

	camsv = devm_kzalloc(dev, sizeof(*camsv), GFP_KERNEL);
	if (!camsv)
		return -ENOMEM;
	camsv->dev = dev;
	dev_set_drvdata(dev, camsv);
	ret = mtk_ut_camsv_of_probe(pdev, camsv);
	if (ret)
		return ret;
	init_event_source(&camsv->event_src);
	ut_camsv_set_ops(dev);
	pm_runtime_enable(dev);
	ret = component_add(dev, &mtk_ut_camsv_component_ops);
	if (ret)
		return ret;
	dev_info(dev, "%s: success\n", __func__);
	return 0;
}
static void mtk_ut_camsv_remove(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mtk_ut_camsv_device *camsv = dev_get_drvdata(dev);
	int i;

	for (i = 0; i < camsv->num_clks; i++) {
		if (camsv->clks[i])
			clk_put(camsv->clks[i]);
	}
	pm_runtime_disable(dev);
	component_del(dev, &mtk_ut_camsv_component_ops);
}
static int mtk_ut_camsv_pm_suspend(struct device *dev)
{
	dev_info(dev, "- %s\n", __func__);
	return 0;
}
static int mtk_ut_camsv_pm_resume(struct device *dev)
{
	dev_info(dev, "- %s\n", __func__);
	return 0;
}
static int ut_mtk_camsv_runtime_suspend(struct device *dev)
{
	struct mtk_ut_camsv_device *camsv = dev_get_drvdata(dev);
	int i;

	dev_info(dev, "%s:disable clock\n", __func__);
	for (i = 0; i < camsv->num_clks; i++)
		clk_disable_unprepare(camsv->clks[i]);
	return 0;
}
static int ut_mtk_camsv_runtime_resume(struct device *dev)
{
	struct mtk_ut_camsv_device *camsv = dev_get_drvdata(dev);
	int i, ret;

	for (i = 0; i < camsv->num_clks; i++) {
		ret = clk_prepare_enable(camsv->clks[i]);
		if (ret) {
			dev_info(dev, "enable failed at clk #%d, ret = %d\n",
				 i, ret);
			i--;
			while (i >= 0)
				clk_disable_unprepare(camsv->clks[i--]);
			return ret;
		}
	}
	ut_sv_reset(dev);
	return 0;
}
static const struct dev_pm_ops mtk_ut_camsv_pm_ops = {
	SET_SYSTEM_SLEEP_PM_OPS(mtk_ut_camsv_pm_suspend,
							mtk_ut_camsv_pm_resume)
	SET_RUNTIME_PM_OPS(ut_mtk_camsv_runtime_suspend,
						ut_mtk_camsv_runtime_resume,
						NULL)
};
static const struct of_device_id mtk_ut_camsv_of_ids[] = {
	{.compatible = "mediatek,camsv",},
	{}
};
MODULE_DEVICE_TABLE(of, mtk_ut_camsv_of_ids);
struct platform_driver mtk_ut_camsv_driver = {
	.probe   = mtk_ut_camsv_probe,
	.remove  = mtk_ut_camsv_remove,
	.driver  = {
		.name  = "mtk-cam camsv-ut",
		.of_match_table = of_match_ptr(mtk_ut_camsv_of_ids),
		.pm     = &mtk_ut_camsv_pm_ops,
	}
};
