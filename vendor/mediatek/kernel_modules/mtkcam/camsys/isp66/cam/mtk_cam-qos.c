// SPDX-License-Identifier: GPL-2.0
//
// Copyright (c) 2024 MediaTek Inc.

#include <linux/iopoll.h>

#include "mtk_cam-debug_option.h"
#include "mtk_cam-qos.h"
#include "mtk_cam-qos_regs.h"
#include "mtk_cam-raw.h"
#include "mtk_cam-reg_utils.h"

#define QOS_TIMER_FREQ_DIV 3  /* how to check? */
#define DDR_GEN_BEFORE_US 10
#define QOS_GEN_BEFORE_US 100
void mtk_cam_qos_ddren_setting(struct mtk_raw_device *raw, int frm_time_us, int is_srt)
{
	int ddr_gen_pulse, qos_gen_pulse;
	u32 val = 0;

	if (!raw->qos_base) {
		dev_info(raw->dev, "%s qos is not ready", __func__);
		return;
	}

	if (is_srt) {
		val = readl_relaxed(raw->qos_base + REG_CAM_QOS_QOS_CTL);
		val = val & ~(FBIT(CAM_QOS_DDREN_HW_EN) |
			      FBIT(CAM_QOS_BW_QOS_HW_EN) |
			      FBIT(CAM_QOS_COH_HW_EN));
		writel_relaxed(val, raw->qos_base + REG_CAM_QOS_QOS_CTL);
	} else {
		ddr_gen_pulse =
			(frm_time_us - DDR_GEN_BEFORE_US) * SCQ_DEFAULT_CLK_RATE /
			(2 * (QOS_TIMER_FREQ_DIV + 1)) - 1;
		qos_gen_pulse =
			(frm_time_us - QOS_GEN_BEFORE_US) * SCQ_DEFAULT_CLK_RATE /
			(2 * (QOS_TIMER_FREQ_DIV + 1)) - 1;

		val = readl_relaxed(raw->qos_base + REG_CAM_QOS_QOS_CTL);
		val = val | (FBIT(CAM_QOS_DDREN_HW_EN) |
			     FBIT(CAM_QOS_BW_QOS_HW_EN) |
			     FBIT(CAM_QOS_COH_HW_EN));
		writel_relaxed(val,raw->qos_base + REG_CAM_QOS_QOS_CTL);

		writel_relaxed(ddr_gen_pulse, raw->qos_base + REG_CAM_QOS_QOS_DDREN_CYC_MAX);
		writel_relaxed(qos_gen_pulse, raw->qos_base + REG_CAM_QOS_QOS_BWQOS_CYC_MAX);
		writel_relaxed(ddr_gen_pulse, raw->qos_base + REG_CAM_QOS_QOS_COH_CYC_MAX);
	}

	if (CAM_DEBUG_ENABLED(MMQOS))
		pr_info("%s: frm_time_us:%d, qos_ctrl:%#x ddren/qos/coh cyc_max:0x%x/0x%x/0x%x\n",
			__func__, frm_time_us,
			readl_relaxed(raw->qos_base + REG_CAM_QOS_QOS_CTL),
			readl_relaxed(raw->qos_base + REG_CAM_QOS_QOS_DDREN_CYC_MAX),
			readl_relaxed(raw->qos_base + REG_CAM_QOS_QOS_BWQOS_CYC_MAX),
			readl_relaxed(raw->qos_base + REG_CAM_QOS_QOS_COH_CYC_MAX));
}
