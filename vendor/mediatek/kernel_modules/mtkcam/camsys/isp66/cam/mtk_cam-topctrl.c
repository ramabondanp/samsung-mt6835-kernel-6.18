// SPDX-License-Identifier: GPL-2.0
//
// Copyright (c) 2019 MediaTek Inc.

#include <linux/iopoll.h>

#include "mtk_cam.h"
#include "mtk_cam-raw_regs.h"
#include "mtk_cam-reg_utils.h"
#include "mtk_cam-topctrl.h"
#include "mtk_cam-topctrl_regs.h"
#include "mtk_cam-debug_option.h"

// place below all other include
#include "mtk_cam-virt-isp.h"

static int cam_remap_qos_en = 1;
module_param(cam_remap_qos_en, int, 0644);
MODULE_PARM_DESC(cam_remap_qos_en, "1 : active 16 level qos");

static int cam_remap_hrt_tbl = 0xCCE0CCD;  /* W + R */
module_param(cam_remap_hrt_tbl, int, 0644);
MODULE_PARM_DESC(cam_remap_hrt_tbl, "hrt remap lut");

static int cam_remap_srt_tbl = 0x0990199;  /* W + R */
module_param(cam_remap_srt_tbl, int, 0644);
MODULE_PARM_DESC(cam_remap_srt_tbl, "srt remap lut");

static int cam_coh_req_swmode;
module_param(cam_coh_req_swmode, int, 0644);
MODULE_PARM_DESC(cam_coh_req_swmode, "1 : active sw mode");

static int cam_wal20_mode;
module_param(cam_wal20_mode, int, 0644);
MODULE_PARM_DESC(cam_wal20_mode, "-1 : legecy mode, 0: swmode 1: hwmode");

static bool qos_remap_enable(void)
{
	return cam_remap_qos_en && GET_PLAT_HW(qos_remap_support);
}

void mtk_cam_main_prefill(struct mtk_cam_device *cam)
{
	u32 val = 0;

	/* CAM_MAIN_PREFILL_SW_MODE, default value, add debug param */

	SET_FIELD(&val, CAM_MAIN_PFC_UP_WAIT_URG_EN, 0);
	SET_FIELD(&val, CAM_MAIN_PFC_DOWN_WAIT_URG_EN, 0);
	SET_FIELD(&val, CAM_MAIN_PFC_EN, 1);
	writel_relaxed(val, cam->base + REG_CAM_MAIN_PREFILL_CTRL);

	mtk_cam_main_prefill_dump(cam);
}

void mtk_cam_main_prefill_dump(struct mtk_cam_device *cam)
{
	pr_info("%s: CTRL/ST:%#x/%#x UP_CNT/TO_CNT:%#x/%#x DOWN_CNT/TO_CNT:%#x/%#x\n",
		__func__,
		readl(cam->base + REG_CAM_MAIN_PREFILL_CTRL),
		readl(cam->base + REG_CAM_MAIN_PREFILL_STATUS),
		readl(cam->base + REG_CAM_MAIN_PREFILL_DVFS_UP_CNT),
		readl(cam->base + REG_CAM_MAIN_PREFILL_DVFS_UP_TIMEOUT_CNT),
		readl(cam->base + REG_CAM_MAIN_PREFILL_DVFS_DOWN_CNT),
		readl(cam->base + REG_CAM_MAIN_PREFILL_DVFS_DOWN_TIMEOUT_CNT));
}

/* todo : camsv, with on/off, with debug cmd */
void mtk_cam_main_raw_urg(struct mtk_raw_device *raw, int is_srt)
{
	struct mtk_cam_device *cam = raw->cam;
	u32 ori_val = 0, pfc_val = 0;

	ori_val = readl(cam->base + REG_CAM_MAIN_URG_0_EN);
	pfc_val = readl(cam->base + REG_CAM_MAIN_PREFILL_URG_0_EN);
	switch (raw->id) {
	case RAW_A:
		SET_FIELD(&pfc_val, CAM_MAIN_SUBA_YUV_WDMA_PFC_URG_EN, (is_srt) ? 0 : 1);
		SET_FIELD(&pfc_val, CAM_MAIN_SUBA_YUV_STG_PFC_URG_EN, 0);
		SET_FIELD(&pfc_val, CAM_MAIN_SUBA_RAW_STG_PFC_URG_EN, 0);
		SET_FIELD(&pfc_val, CAM_MAIN_SUBA_RAW_WDMA_PFC_URG_EN, (is_srt) ? 0 : 1);
		SET_FIELD(&pfc_val, CAM_MAIN_SUBA_RAW_RDMA_PFC_URG_EN, (is_srt) ? 0 : 1);
		SET_FIELD(&pfc_val, CAM_MAIN_SUBA_RAW_CQ_PFC_URG_EN, 0);

		SET_FIELD(&ori_val, CAM_MAIN_SUBA_YUV_WDMA_URG_EN, (is_srt) ? 0 : 1);
		SET_FIELD(&ori_val, CAM_MAIN_SUBA_RAW_WDMA_URG_EN, (is_srt) ? 0 : 1);
		SET_FIELD(&ori_val, CAM_MAIN_SUBA_RAW_RDMA_URG_EN, 0);
		SET_FIELD(&ori_val, CAM_MAIN_SUBA_RAW_CQ_URG_EN, 0);
		break;
	case RAW_B:
		SET_FIELD(&pfc_val, CAM_MAIN_SUBB_YUV_WDMA_PFC_URG_EN, (is_srt) ? 0 : 1);
		SET_FIELD(&pfc_val, CAM_MAIN_SUBB_YUV_STG_PFC_URG_EN, 0);
		SET_FIELD(&pfc_val, CAM_MAIN_SUBB_RAW_STG_PFC_URG_EN, 0);
		SET_FIELD(&pfc_val, CAM_MAIN_SUBB_RAW_WDMA_PFC_URG_EN, (is_srt) ? 0 : 1);
		SET_FIELD(&pfc_val, CAM_MAIN_SUBB_RAW_RDMA_PFC_URG_EN, (is_srt) ? 0 : 1);
		SET_FIELD(&pfc_val, CAM_MAIN_SUBB_RAW_CQ_PFC_URG_EN, 0);

		SET_FIELD(&ori_val, CAM_MAIN_SUBB_YUV_WDMA_URG_EN, (is_srt) ? 0 : 1);
		SET_FIELD(&ori_val, CAM_MAIN_SUBB_RAW_WDMA_URG_EN, (is_srt) ? 0 : 1);
		SET_FIELD(&ori_val, CAM_MAIN_SUBB_RAW_RDMA_URG_EN, 0);
		SET_FIELD(&ori_val, CAM_MAIN_SUBB_RAW_CQ_URG_EN, 0);
		break;
	case RAW_C:
		SET_FIELD(&pfc_val, CAM_MAIN_SUBC_YUV_WDMA_PFC_URG_EN, (is_srt) ? 0 : 1);
		SET_FIELD(&pfc_val, CAM_MAIN_SUBC_YUV_STG_PFC_URG_EN, 0);
		SET_FIELD(&pfc_val, CAM_MAIN_SUBC_RAW_STG_PFC_URG_EN, 0);
		SET_FIELD(&pfc_val, CAM_MAIN_SUBC_RAW_WDMA_PFC_URG_EN, (is_srt) ? 0 : 1);
		SET_FIELD(&pfc_val, CAM_MAIN_SUBC_RAW_RDMA_PFC_URG_EN, (is_srt) ? 0 : 1);
		SET_FIELD(&pfc_val, CAM_MAIN_SUBC_RAW_CQ_PFC_URG_EN, 0);

		SET_FIELD(&ori_val, CAM_MAIN_SUBC_YUV_WDMA_URG_EN, (is_srt) ? 0 : 1);
		SET_FIELD(&ori_val, CAM_MAIN_SUBC_RAW_WDMA_URG_EN, (is_srt) ? 0 : 1);
		SET_FIELD(&ori_val, CAM_MAIN_SUBC_RAW_RDMA_URG_EN, 0);
		SET_FIELD(&ori_val, CAM_MAIN_SUBC_RAW_CQ_URG_EN, 0);
		break;
	default:
		dev_info(raw->dev, "%s: unknown raw id %d\n", __func__, raw->id);
		return;
	}

	writel_relaxed(pfc_val, cam->base + REG_CAM_MAIN_PREFILL_URG_0_EN);
	writel_relaxed(ori_val, cam->base + REG_CAM_MAIN_URG_0_EN);

	mtk_cam_main_urg_dump(cam);
}

void mtk_cam_main_sv_urg(struct mtk_cam_device *cam)
{
	u32 val;

	/* camsv default urgent enable */

	val = readl(cam->base + REG_CAM_MAIN_PREFILL_URG_0_EN);
	SET_FIELD(&val, CAM_MAIN_CAMSV_D0_PFC_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_D1_PFC_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_B0_PFC_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_C1_PFC_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_B0_STG_PFC_URG_EN, 0);
	SET_FIELD(&val, CAM_MAIN_CAMSV_C1_STG_PFC_URG_EN, 0);
	SET_FIELD(&val, CAM_MAIN_CAMSV_B_CQ_PFC_URG_EN, 0);
	SET_FIELD(&val, CAM_MAIN_CAMSV_A0_PFC_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_B2_PFC_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_A0_STG_PFC_URG_EN, 0);
	SET_FIELD(&val, CAM_MAIN_CAMSV_B2_STG_PFC_URG_EN, 0);
	SET_FIELD(&val, CAM_MAIN_CAMSV_D0_STG_PFC_URG_EN, 0);
	SET_FIELD(&val, CAM_MAIN_CAMSV_A_CQ_PFC_URG_EN, 0);
	SET_FIELD(&val, CAM_MAIN_CAMSV_D1_STG_PFC_URG_EN, 0);
	writel_relaxed(val, cam->base + REG_CAM_MAIN_PREFILL_URG_0_EN);

	val = readl(cam->base + REG_CAM_MAIN_PREFILL_URG_1_EN);
	SET_FIELD(&val, CAM_MAIN_CAMSV_A1_PFC_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_C2_PFC_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_A1_STG_PFC_URG_EN, 0);
	SET_FIELD(&val, CAM_MAIN_CAMSV_C2_STG_PFC_URG_EN, 0);
	SET_FIELD(&val, CAM_MAIN_CAMSV_D_CQ_PFC_URG_EN, 0);
	SET_FIELD(&val, CAM_MAIN_CAMSV_A2_PFC_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_E0_PFC_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_A2_STG_PFC_URG_EN, 0);
	SET_FIELD(&val, CAM_MAIN_CAMSV_E0_STG_PFC_URG_EN, 0);
	SET_FIELD(&val, CAM_MAIN_CAMSV_E_CQ_PFC_URG_EN, 0);
	SET_FIELD(&val, CAM_MAIN_CAMSV_B1_PFC_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_C0_PFC_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_B1_STG_PFC_URG_EN, 0);
	SET_FIELD(&val, CAM_MAIN_CAMSV_C0_STG_PFC_URG_EN, 0);
	SET_FIELD(&val, CAM_MAIN_CAMSV_C_CQ_PFC_URG_EN, 0);
	writel_relaxed(val, cam->base + REG_CAM_MAIN_PREFILL_URG_1_EN);

	val = readl(cam->base + REG_CAM_MAIN_URG_0_EN);
	SET_FIELD(&val, CAM_MAIN_CAMSV_D0_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_D1_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_B2_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_A0_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_B0_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_C1_URG_EN, 1);
	writel_relaxed(val, cam->base + REG_CAM_MAIN_URG_0_EN);

	val = readl(cam->base + REG_CAM_MAIN_URG_1_EN);
	SET_FIELD(&val, CAM_MAIN_CAMSV_A1_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_A2_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_B1_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_C0_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_C2_URG_EN, 1);
	SET_FIELD(&val, CAM_MAIN_CAMSV_E0_URG_EN, 1);
	writel_relaxed(val, cam->base + REG_CAM_MAIN_URG_1_EN);

	mtk_cam_main_urg_dump(cam);
}

void mtk_cam_main_urg_dump(struct mtk_cam_device *cam)
{
	pr_info("%s: PREFILL_URG_0/1/2:%#x/%#x/%#x, ORI_URG_0/1/2:%#x/%#x/%#x\n",
		__func__,
		readl(cam->base + REG_CAM_MAIN_PREFILL_URG_0_EN),
		readl(cam->base + REG_CAM_MAIN_PREFILL_URG_1_EN),
		readl(cam->base + REG_CAM_MAIN_PREFILL_URG_2_EN),
		readl(cam->base + REG_CAM_MAIN_URG_0_EN),
		readl(cam->base + REG_CAM_MAIN_URG_1_EN),
		readl(cam->base + REG_CAM_MAIN_URG_2_EN));
}

void mtk_cam_main_dump_debug(struct mtk_cam_device *cam)
{
	/* afifo */
	dev_info(cam->dev,
		"%s MRG_R6B_DBG0/PMRG_R6B_DBG1/PMRG_R6B_DBG2 0x%08x/0x%08x/0x%08x\n",
		__func__,
		readl(cam->base + REG_CAM_MAIN_SUBB2SUBA_RAW_MRG_R6B_DEBUG0),
		readl(cam->base + REG_CAM_MAIN_SUBB2SUBA_RAW_PMRG_R6B_DEBUG1),
		readl(cam->base + REG_CAM_MAIN_SUBB2SUBA_RAW_PMRG_R6B_DEBUG2));
}

/* todo : with on/off, with debug cmd */
void mtk_cam_vcore_qos_remap(struct mtk_raw_device *raw, int is_srt)
{
	struct mtk_cam_device *cam = raw->cam;
	u32 tbl, val = 0;

	if (!qos_remap_enable())
		return;

	tbl = is_srt ? cam_remap_srt_tbl : cam_remap_hrt_tbl;
	/* raw/yuv */
	switch(raw->id) {
	case RAW_A:
		/* raw-a lut */
		val = tbl;
		SET_FIELD(&val, CAM_VCORE_sub_comm2_0_armmqos_hrt_en, is_srt ? 0 : 1);
		SET_FIELD(&val, CAM_VCORE_sub_comm2_0_awmmqos_hrt_en, is_srt ? 0 : 1);
		SET_FIELD(&val, CAM_VCORE_sub_comm2_0_armmqos_en, 1);
		SET_FIELD(&val, CAM_VCORE_sub_comm2_0_awmmqos_en, 1);
		writel(val, cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM2_0);

		/* yuv-a lut */
		val = tbl;
		SET_FIELD(&val, CAM_VCORE_sub_comm3_1_armmqos_hrt_en, is_srt ? 0 : 1);
		SET_FIELD(&val, CAM_VCORE_sub_comm3_1_awmmqos_hrt_en, is_srt ? 0 : 1);
		SET_FIELD(&val, CAM_VCORE_sub_comm3_1_armmqos_en, 1);
		SET_FIELD(&val, CAM_VCORE_sub_comm3_1_awmmqos_en, 1);
		writel(val, cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM3_1);

		if (CAM_DEBUG_ENABLED(MMQOS))
			pr_info("%s: raw-a remap sub_comm2_0/3_1: %#x/%#x\n", __func__,
				readl(cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM2_0),
				readl(cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM3_1));
	break;
	case RAW_B:
		/* raw-b lut */
		val = tbl;
		SET_FIELD(&val, CAM_VCORE_sub_comm1_0_armmqos_hrt_en, is_srt ? 0 : 1);
		SET_FIELD(&val, CAM_VCORE_sub_comm1_0_awmmqos_hrt_en, is_srt ? 0 : 1);
		SET_FIELD(&val, CAM_VCORE_sub_comm1_0_armmqos_en, 1);
		SET_FIELD(&val, CAM_VCORE_sub_comm1_0_awmmqos_en, 1);
		writel(val, cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM1_0);

		/* yuv-b lut */
		val = tbl;
		SET_FIELD(&val, CAM_VCORE_sub_comm0_2_armmqos_hrt_en, is_srt ? 0 : 1);
		SET_FIELD(&val, CAM_VCORE_sub_comm0_2_awmmqos_hrt_en, is_srt ? 0 : 1);
		SET_FIELD(&val, CAM_VCORE_sub_comm0_2_armmqos_en, 1);
		SET_FIELD(&val, CAM_VCORE_sub_comm0_2_awmmqos_en, 1);
		writel(val, cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM0_2);

		if (CAM_DEBUG_ENABLED(MMQOS))
			pr_info("%s: raw-b remap sub_comm1_0/0_2: %#x/%#x\n", __func__,
				readl(cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM1_0),
				readl(cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM0_2));
	break;
	case RAW_C:
		/* raw-c lut */
		val = tbl;
		SET_FIELD(&val, CAM_VCORE_sub_comm3_0_armmqos_hrt_en, is_srt ? 0 : 1);
		SET_FIELD(&val, CAM_VCORE_sub_comm3_0_awmmqos_hrt_en, is_srt ? 0 : 1);
		SET_FIELD(&val, CAM_VCORE_sub_comm3_0_armmqos_en, 1);
		SET_FIELD(&val, CAM_VCORE_sub_comm3_0_awmmqos_en, 1);
		writel(val, cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM3_0);

		/* yuv-c lut */
		val = tbl;
		SET_FIELD(&val, CAM_VCORE_sub_comm2_1_armmqos_hrt_en, is_srt ? 0 : 1);
		SET_FIELD(&val, CAM_VCORE_sub_comm2_1_awmmqos_hrt_en, is_srt ? 0 : 1);
		SET_FIELD(&val, CAM_VCORE_sub_comm2_1_armmqos_en, 1);
		SET_FIELD(&val, CAM_VCORE_sub_comm2_1_awmmqos_en, 1);
		writel(val, cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM2_1);

		if (CAM_DEBUG_ENABLED(MMQOS))
			pr_info("%s: raw-c remap sub_comm3_0/2_1: %#x/%#x\n", __func__,
				readl(cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM3_0),
				readl(cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM2_1));
	break;
	default:
		pr_info("%s: unsupport id:%d\n", __func__, raw->id);
	break;
	}
}

void mtk_cam_vcore_sv_qos_remap(struct mtk_cam_device *cam)
{
	u32 val = 0;

	if (!qos_remap_enable())
		return;

	val = cam_remap_hrt_tbl | 0x30003000;
	writel(val, cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM0_0);
	writel(val, cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM0_1);
	writel(val, cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM1_2);
	writel(val, cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM2_2);
	writel(val, cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM3_2);

	if (CAM_DEBUG_ENABLED(MMQOS))
		pr_info("%s: camsv remap sub_comm0_0/0_1/1_2/2_2/3_2: %#x/%#x/%#x/%#x/%#x\n",
			__func__,
			readl(cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM0_0),
			readl(cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM0_1),
			readl(cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM1_2),
			readl(cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM2_2),
			readl(cam->vcore_base + REG_CAM_VCORE_MMQOS_CTRL_SUB_COMM3_2));
}

/* todo: must ? */
void mtk_cam_vcore_ddren(struct mtk_cam_device *cam, int on_off)
{
	int ret, ack = 0;

	writel(on_off ? 0x1fd : 0x0, cam->vcore_base + REG_CAM_VCORE_DDREN_EN);

	if (on_off) {
		ret = readx_poll_timeout(readl, cam->vcore_base + REG_CAM_VCORE_DDREN_ACK,
					 ack,
					 ack & 0x1fc,
					 1 /* delay, us */,
					 2000 /* timeout, us */);
		if (ret < 0) {
			dev_info(cam->dev, "%s: error: timeout!, (ack 0x%x)\n",
				__func__, ack);
			return;
		}
	}

	if (CAM_DEBUG_ENABLED(MMQOS))
		dev_info(cam->dev, "%s: ddren:%#x, ack:%#x", __func__,
			readl_relaxed(cam->vcore_base + REG_CAM_VCORE_DDREN_EN),
			readl_relaxed(cam->vcore_base + REG_CAM_VCORE_DDREN_ACK));
}

void mtk_cam_vcore_coh_req(struct mtk_cam_device *cam)
{
	u32 val = 0;

	if (cam_coh_req_swmode) {
		SET_FIELD(&val, CAM_VCORE_COH_REQ_TCU_SW_MODE, 1);
		SET_FIELD(&val, CAM_VCORE_COH_REQ_TBU_SW_MODE, 1);
		SET_FIELD(&val, CAM_VCORE_COH_REQ_TCU_SW_MODE_SEL, 1);
		SET_FIELD(&val, CAM_VCORE_COH_REQ_TBU_SW_MODE_SEL, 1);
		writel(val, cam->vcore_base + REG_CAM_VCORE_COH_REQ_CTRL_0);
	}

	if (CAM_DEBUG_ENABLED(MMQOS))
		pr_info("%s: %#x\n", __func__,
			readl(cam->vcore_base + REG_CAM_VCORE_COH_REQ_CTRL_0));
}

#define WLA2P0_DEBOUNCE 0x80006000
void mtk_cam_vcore_wla20(struct mtk_cam_device *cam, int on_off)
{
	u32 val = 0;

	if (on_off) {
		/* set debounce to 15us */
		writel(WLA2P0_DEBOUNCE, cam->vcore_base + REG_CAM_VCORE_WLA2P0_DEBOUNCE);

		val = readl(cam->vcore_base + REG_CAM_VCORE_WLA2P0_CTRL_0);
		SET_FIELD(&val, CAM_VCORE_WLA2P0_LEGACY_MODE, (cam_wal20_mode < 0) ? 1 : 0);
		SET_FIELD(&val, CAM_VCORE_WLA2P0_SW_DDREN_VOTE, (cam_wal20_mode == 0) ? 0 : 1);
		SET_FIELD(&val, CAM_VCORE_WLA2P0_SW_DDREN_VOTE_MUX_EN, (cam_wal20_mode == 0) ? 1 : 0);
		writel(val, cam->vcore_base + REG_CAM_VCORE_WLA2P0_CTRL_0);
	} else {
		/* set to hw default */
		writel(0x7d0000, cam->vcore_base + REG_CAM_VCORE_WLA2P0_CTRL_0);
	}

	if (CAM_DEBUG_ENABLED(MMQOS))
		pr_info("%s: on:%d ctrl_0:%#x wla20_deb:%#x\n", __func__, on_off,
			readl(cam->vcore_base + REG_CAM_VCORE_WLA2P0_CTRL_0),
			readl(cam->vcore_base + REG_CAM_VCORE_WLA2P0_DEBOUNCE));
}

#define DUMP_REG_WITH_BASE_OFFSET(base, offset) \
	pr_info("%s:%s + 0x%04x: 0x%08x", \
		__func__, #base, offset, readl((base) + (offset)))
void mtk_cam_vcore_wla20_dbg_dump(struct mtk_cam_device *cam)
{
	DUMP_REG_WITH_BASE_OFFSET(cam->vcore_base, REG_CAM_VCORE_WLA2P0_CTRL_0);

	DUMP_REG_WITH_BASE_OFFSET(cam->vcore_base, REG_CAM_VCORE_WLA2P0_STATUS_0);
	DUMP_REG_WITH_BASE_OFFSET(cam->vcore_base, REG_CAM_VCORE_WLA2P0_STATUS_1);
	DUMP_REG_WITH_BASE_OFFSET(cam->vcore_base, REG_CAM_VCORE_WLA2P0_STATUS_2);
	DUMP_REG_WITH_BASE_OFFSET(cam->vcore_base, REG_CAM_VCORE_WLA2P0_STATUS_3);
	DUMP_REG_WITH_BASE_OFFSET(cam->vcore_base, REG_CAM_VCORE_WLA2P0_STATUS_4);

	DUMP_REG_WITH_BASE_OFFSET(cam->vcore_base, REG_CAM_VCORE_WLA2P0_CTRL_DBG_0);

	DUMP_REG_WITH_BASE_OFFSET(cam->vcore_base, REG_CAM_VCORE_WLA2P0_STATUS_DBG_0);
	DUMP_REG_WITH_BASE_OFFSET(cam->vcore_base, REG_CAM_VCORE_WLA2P0_STATUS_DBG_1);
	DUMP_REG_WITH_BASE_OFFSET(cam->vcore_base, REG_CAM_VCORE_WLA2P0_STATUS_DBG_2);

	DUMP_REG_WITH_BASE_OFFSET(cam->vcore_base, REG_CAM_VCORE_WLA2P0_DEBOUNCE);

	DUMP_REG_WITH_BASE_OFFSET(cam->vcore_base, REG_CAM_VCORE_WLA2P0_AXI_GATE_M0_DBG);
	DUMP_REG_WITH_BASE_OFFSET(cam->vcore_base, REG_CAM_VCORE_WLA2P0_AXI_GATE_M1_DBG);
	DUMP_REG_WITH_BASE_OFFSET(cam->vcore_base, REG_CAM_VCORE_WLA2P0_AXI_GATE_M2_DBG);
	DUMP_REG_WITH_BASE_OFFSET(cam->vcore_base, REG_CAM_VCORE_WLA2P0_AXI_GATE_M3_DBG);
}

void mtk_cam_vcore_gals_dump(struct mtk_cam_device *cam)
{
	void __iomem *dbg_sel =  cam->vcore_base + REG_CAM_VCORE_DBG_SEL;
	void __iomem *dbg_port = cam->vcore_base + REG_CAM_VCORE_DBG_DATA;
	int i;

	for (i = 0x0; i <= 0x1a; i++) {
		writel(i | BIT(16) | BIT(10), dbg_sel);
		dev_info(cam->dev, "%s sel 0x%08x port 0x%08x\n",
			 __func__, readl(dbg_sel), readl(dbg_port));
	}

	for (i = 0x0; i <= 0x1b; i++) {
		writel((i << 5 | 0x1b) | BIT(16) | BIT(10), dbg_sel);
		dev_info(cam->dev, "%s sel 0x%08x port 0x%08x\n",
			 __func__, readl(dbg_sel), readl(dbg_port));
	}
}

void mtk_cam_vcore_axi_setting(struct mtk_cam_device *cam)
{
	unsigned int val;

	val = readl(cam->vcore_base + REG_CAM_VCORE_AXI_MONI_BWR_CTRL);
	SET_FIELD(&val, CAM_VCORE_REMAP3_SRC_SEL, 1);
	writel(val, cam->vcore_base + REG_CAM_VCORE_AXI_MONI_BWR_CTRL);
}

void dump_top_cg_con(struct mtk_cam_device *cam, const char *caller, char *prefix)
{
	if (CAM_DEBUG_ENABLED(RAW_CG)) {
		pr_info("%s %s %s vcore hwccf_cg/cg: 0x%08x/0x%08x",
			__func__, caller, prefix,
			readl(cam->vcore_base + REG_CAM_VCORE_HWCCF_CG_CG_CON_0),
			readl(cam->vcore_base + REG_CAM_VCORE_CG_CG_CON_0));
		pr_info("%s %s %s cam_main hwccf_cg/cg: 0x%08x/0x%08x",
			__func__, caller, prefix,
			readl(cam->hwccf_cg_all + REG_CAM_MAIN_CG_BASE),
			readl(cam->cg_all + REG_CAM_MAIN_CG_BASE));
	}
}
