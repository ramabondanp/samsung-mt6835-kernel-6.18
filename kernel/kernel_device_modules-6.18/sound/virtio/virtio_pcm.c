// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2024 MediaTek Inc.
 * virtio-snd: Virtio sound device
 * Copyright (C) 2021 OpenSynergy GmbH
 */
#include <linux/moduleparam.h>
#include <linux/virtio_config.h>
#include <linux/debugfs.h>

#include "virtio_card.h"
#include "virt_utils.h"
#include <linux/of_platform.h>

#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
#include <linux/err.h>
#include <linux/io.h>
#include <linux/of.h>
#include <linux/of_address.h>
// #include <linux/regmap.h>
#include <linux/irqdomain.h>
#include <linux/arm-smccc.h> /* for Kernel Native SMC API */
#if defined(CONFIG_HYPER_VM_UOS)
#include <linux/hypervisor/hvcall.h>
#endif
#include <linux/irq.h>
#include "audio_task.h"

#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
#include "virt_adsp.h"
#include "virt_ipi.h"
#endif

#define SMC_HYP_SECURE_ID 1
#define HWIRQ 383
static DEFINE_SPINLOCK(virtsnd_set_reg_lock);


#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
static const struct mtk_base_irq_data irq_data[MT6995_IRQ_NUM] = {
	[MT6995_IRQ_0] = {
		.id = MT6995_IRQ_0,
		.irq_cnt_reg = AFE_IRQ0_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ0_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ0_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ0_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ0_MCU_CFG0,
		.irq_en_shift = AFE_IRQ0_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ0_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ0_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ0_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_1] = {
		.id = MT6995_IRQ_1,
		.irq_cnt_reg = AFE_IRQ1_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ1_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ1_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ1_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ1_MCU_CFG0,
		.irq_en_shift = AFE_IRQ1_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ1_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ1_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ1_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_2] = {
		.id = MT6995_IRQ_2,
		.irq_cnt_reg = AFE_IRQ2_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ2_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ2_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ2_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ2_MCU_CFG0,
		.irq_en_shift = AFE_IRQ2_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ2_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ2_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ2_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_3] = {
		.id = MT6995_IRQ_3,
		.irq_cnt_reg = AFE_IRQ3_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ3_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ3_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ3_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ3_MCU_CFG0,
		.irq_en_shift = AFE_IRQ3_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ3_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ3_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ3_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_4] = {
		.id = MT6995_IRQ_4,
		.irq_cnt_reg = AFE_IRQ4_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ4_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ4_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ4_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ4_MCU_CFG0,
		.irq_en_shift = AFE_IRQ4_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ4_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ4_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ4_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_5] = {
		.id = MT6995_IRQ_5,
		.irq_cnt_reg = AFE_IRQ5_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ5_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ5_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ5_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ5_MCU_CFG0,
		.irq_en_shift = AFE_IRQ5_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ5_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ5_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ5_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_6] = {
		.id = MT6995_IRQ_6,
		.irq_cnt_reg = AFE_IRQ6_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ6_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ6_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ6_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ6_MCU_CFG0,
		.irq_en_shift = AFE_IRQ6_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ6_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ6_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ6_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_7] = {
		.id = MT6995_IRQ_7,
		.irq_cnt_reg = AFE_IRQ7_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ7_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ7_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ7_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ7_MCU_CFG0,
		.irq_en_shift = AFE_IRQ7_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ7_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ7_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ7_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_8] = {
		.id = MT6995_IRQ_8,
		.irq_cnt_reg = AFE_IRQ8_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ8_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ8_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ8_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ8_MCU_CFG0,
		.irq_en_shift = AFE_IRQ8_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ8_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ8_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ8_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_9] = {
		.id = MT6995_IRQ_9,
		.irq_cnt_reg = AFE_IRQ9_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ9_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ9_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ9_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ9_MCU_CFG0,
		.irq_en_shift = AFE_IRQ9_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ9_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ9_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ9_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_10] = {
		.id = MT6995_IRQ_10,
		.irq_cnt_reg = AFE_IRQ10_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ10_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ10_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ10_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ10_MCU_CFG0,
		.irq_en_shift = AFE_IRQ10_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ10_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ10_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ10_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_11] = {
		.id = MT6995_IRQ_11,
		.irq_cnt_reg = AFE_IRQ11_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ11_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ11_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ11_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ11_MCU_CFG0,
		.irq_en_shift = AFE_IRQ11_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ11_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ11_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ11_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_12] = {
		.id = MT6995_IRQ_12,
		.irq_cnt_reg = AFE_IRQ12_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ12_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ12_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ12_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ12_MCU_CFG0,
		.irq_en_shift = AFE_IRQ12_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ12_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ12_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ12_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_13] = {
		.id = MT6995_IRQ_13,
		.irq_cnt_reg = AFE_IRQ13_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ13_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ13_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ13_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ13_MCU_CFG0,
		.irq_en_shift = AFE_IRQ13_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ13_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ13_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ13_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_14] = {
		.id = MT6995_IRQ_14,
		.irq_cnt_reg = AFE_IRQ14_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ14_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ14_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ14_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ14_MCU_CFG0,
		.irq_en_shift = AFE_IRQ14_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ14_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ14_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ14_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_15] = {
		.id = MT6995_IRQ_15,
		.irq_cnt_reg = AFE_IRQ15_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ15_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ15_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ15_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ15_MCU_CFG0,
		.irq_en_shift = AFE_IRQ15_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ15_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ15_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ15_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_16] = {
		.id = MT6995_IRQ_16,
		.irq_cnt_reg = AFE_IRQ16_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ16_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ16_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ16_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ16_MCU_CFG0,
		.irq_en_shift = AFE_IRQ16_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ16_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ16_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ16_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_17] = {
		.id = MT6995_IRQ_17,
		.irq_cnt_reg = AFE_IRQ17_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ17_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ17_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ17_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ17_MCU_CFG0,
		.irq_en_shift = AFE_IRQ17_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ17_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ17_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ17_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_18] = {
		.id = MT6995_IRQ_18,
		.irq_cnt_reg = AFE_IRQ18_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ18_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ18_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ18_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ18_MCU_CFG0,
		.irq_en_shift = AFE_IRQ18_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ18_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ18_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ18_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_19] = {
		.id = MT6995_IRQ_19,
		.irq_cnt_reg = AFE_IRQ19_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ19_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ19_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ19_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ19_MCU_CFG0,
		.irq_en_shift = AFE_IRQ19_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ19_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ19_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ19_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_20] = {
		.id = MT6995_IRQ_20,
		.irq_cnt_reg = AFE_IRQ20_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ20_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ20_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ20_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ20_MCU_CFG0,
		.irq_en_shift = AFE_IRQ20_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ20_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ20_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ20_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_21] = {
		.id = MT6995_IRQ_21,
		.irq_cnt_reg = AFE_IRQ21_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ21_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ21_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ21_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ21_MCU_CFG0,
		.irq_en_shift = AFE_IRQ21_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ21_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ21_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ21_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_22] = {
		.id = MT6995_IRQ_22,
		.irq_cnt_reg = AFE_IRQ22_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ22_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ22_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ22_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ22_MCU_CFG0,
		.irq_en_shift = AFE_IRQ22_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ22_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ22_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ22_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_23] = {
		.id = MT6995_IRQ_23,
		.irq_cnt_reg = AFE_IRQ23_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ23_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ23_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ23_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ23_MCU_CFG0,
		.irq_en_shift = AFE_IRQ23_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ23_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ23_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ23_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_24] = {
		.id = MT6995_IRQ_24,
		.irq_cnt_reg = AFE_IRQ24_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ24_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ24_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ24_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ24_MCU_CFG0,
		.irq_en_shift = AFE_IRQ24_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ24_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ24_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ24_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_25] = {
		.id = MT6995_IRQ_25,
		.irq_cnt_reg = AFE_IRQ25_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ25_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ25_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ25_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ25_MCU_CFG0,
		.irq_en_shift = AFE_IRQ25_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ25_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ25_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ25_MCU_SCP_EN_SFT,
	},
	[MT6995_IRQ_26] = {
		.id = MT6995_IRQ_26,
		.irq_cnt_reg = AFE_IRQ26_MCU_CFG1,
		.irq_cnt_shift = AFE_IRQ_CNT_SHIFT,
		.irq_cnt_maskbit = AFE_IRQ_CNT_MASK,
		.irq_fs_reg = AFE_IRQ26_MCU_CFG0,
		.irq_fs_shift = AFE_IRQ26_MCU_FS_SFT,
		.irq_fs_maskbit = AFE_IRQ26_MCU_FS_MASK,
		.irq_en_reg = AFE_IRQ26_MCU_CFG0,
		.irq_en_shift = AFE_IRQ26_MCU_ON_SFT,
		.irq_clr_reg = AFE_IRQ26_MCU_CFG1,
		.irq_clr_shift = AFE_IRQ26_CLR_CFG_SFT,
		.irq_ap_en_reg = AFE_IRQ_MCU_EN,
		.irq_scp_en_reg = AFE_IRQ_MCU_SCP_EN,
		.irq_scp_en_shift = IRQ26_MCU_SCP_EN_SFT,
	},
};

static const struct mtk_base_memif_data memif_data[MT6995_MEMIF_NUM] = {
	[MT6995_MEMIF_DL0] = {
		.name = "DL0",
		.id = MT6995_MEMIF_DL0,
		.reg_ofs_base = AFE_DL0_BASE,
		.reg_ofs_cur = AFE_DL0_CUR,
		.reg_ofs_end = AFE_DL0_END,
		.reg_ofs_base_msb = AFE_DL0_BASE_MSB,
		.reg_ofs_cur_msb = AFE_DL0_CUR_MSB,
		.reg_ofs_end_msb = AFE_DL0_END_MSB,
		.fs_reg = AFE_DL0_CON0,
		.fs_shift = DL0_SEL_FS_SFT,
		.fs_maskbit = DL0_SEL_FS_MASK,
		.mono_reg = AFE_DL0_CON0,
		.mono_shift = DL0_MONO_SFT,
		.enable_reg = AFE_DL0_CON0,
		.enable_shift = DL0_ON_SFT,
		.hd_reg = AFE_DL0_CON0,
		.hd_mask = DL0_HD_MODE_MASK,
		.hd_shift = DL0_HD_MODE_SFT,
		.hd_align_reg = AFE_DL0_CON0,
		.hd_align_mshift = DL0_HALIGN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
		.pbuf_reg = AFE_DL0_CON0,
		.pbuf_mask = DL0_PBUF_SIZE_MASK,
		.pbuf_shift = DL0_PBUF_SIZE_SFT,
		.minlen_reg = AFE_DL0_CON0,
		.minlen_mask = DL0_MINLEN_MASK,
		.minlen_shift = DL0_MINLEN_SFT,
		.maxlen_reg = AFE_DL0_CON0,
		.maxlen_mask = DL0_MAXLEN_MASK,
		.maxlen_shift = DL0_MAXLEN_SFT,
	},
	[MT6995_MEMIF_DL1] = {
		.name = "DL1",
		.id = MT6995_MEMIF_DL1,
		.reg_ofs_base = AFE_DL1_BASE,
		.reg_ofs_cur = AFE_DL1_CUR,
		.reg_ofs_end = AFE_DL1_END,
		.reg_ofs_base_msb = AFE_DL1_BASE_MSB,
		.reg_ofs_cur_msb = AFE_DL1_CUR_MSB,
		.reg_ofs_end_msb = AFE_DL1_END_MSB,
		.fs_reg = AFE_DL1_CON0,
		.fs_shift = DL1_SEL_FS_SFT,
		.fs_maskbit = DL1_SEL_FS_MASK,
		.mono_reg = AFE_DL1_CON0,
		.mono_shift = DL1_MONO_SFT,
		.enable_reg = AFE_DL1_CON0,
		.enable_shift = DL1_ON_SFT,
		.hd_reg = AFE_DL1_CON0,
		.hd_mask = DL1_HD_MODE_MASK,
		.hd_shift = DL1_HD_MODE_SFT,
		.hd_align_reg = AFE_DL1_CON0,
		.hd_align_mshift = DL1_HALIGN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
		.pbuf_reg = AFE_DL1_CON0,
		.pbuf_mask = DL1_PBUF_SIZE_MASK,
		.pbuf_shift = DL1_PBUF_SIZE_SFT,
		.minlen_reg = AFE_DL1_CON0,
		.minlen_mask = DL1_MINLEN_MASK,
		.minlen_shift = DL1_MINLEN_SFT,
		.maxlen_reg = AFE_DL1_CON0,
		.maxlen_mask = DL1_MAXLEN_MASK,
		.maxlen_shift = DL1_MAXLEN_SFT,
	},
	[MT6995_MEMIF_DL2] = {
		.name = "DL2",
		.id = MT6995_MEMIF_DL2,
		.reg_ofs_base = AFE_DL2_BASE,
		.reg_ofs_cur = AFE_DL2_CUR,
		.reg_ofs_end = AFE_DL2_END,
		.reg_ofs_base_msb = AFE_DL2_BASE_MSB,
		.reg_ofs_cur_msb = AFE_DL2_CUR_MSB,
		.reg_ofs_end_msb = AFE_DL2_END_MSB,
		.fs_reg = AFE_DL2_CON0,
		.fs_shift = DL2_SEL_FS_SFT,
		.fs_maskbit = DL2_SEL_FS_MASK,
		.mono_reg = AFE_DL2_CON0,
		.mono_shift = DL2_MONO_SFT,
		.enable_reg = AFE_DL2_CON0,
		.enable_shift = DL2_ON_SFT,
		.hd_reg = AFE_DL2_CON0,
		.hd_mask = DL2_HD_MODE_MASK,
		.hd_shift = DL2_HD_MODE_SFT,
		.hd_align_reg = AFE_DL2_CON0,
		.hd_align_mshift = DL2_HALIGN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
		.pbuf_reg = AFE_DL2_CON0,
		.pbuf_mask = DL2_PBUF_SIZE_MASK,
		.pbuf_shift = DL2_PBUF_SIZE_SFT,
		.minlen_reg = AFE_DL2_CON0,
		.minlen_mask = DL2_MINLEN_MASK,
		.minlen_shift = DL2_MINLEN_SFT,
		.maxlen_reg = AFE_DL2_CON0,
		.maxlen_mask = DL2_MAXLEN_MASK,
		.maxlen_shift = DL2_MAXLEN_SFT,
	},
	[MT6995_MEMIF_DL3] = {
		.name = "DL3",
		.id = MT6995_MEMIF_DL3,
		.reg_ofs_base = AFE_DL3_BASE,
		.reg_ofs_cur = AFE_DL3_CUR,
		.reg_ofs_end = AFE_DL3_END,
		.reg_ofs_base_msb = AFE_DL3_BASE_MSB,
		.reg_ofs_cur_msb = AFE_DL3_CUR_MSB,
		.reg_ofs_end_msb = AFE_DL3_END_MSB,
		.fs_reg = AFE_DL3_CON0,
		.fs_shift = DL3_SEL_FS_SFT,
		.fs_maskbit = DL3_SEL_FS_MASK,
		.mono_reg = AFE_DL3_CON0,
		.mono_shift = DL3_MONO_SFT,
		.enable_reg = AFE_DL3_CON0,
		.enable_shift = DL3_ON_SFT,
		.hd_reg = AFE_DL3_CON0,
		.hd_mask = DL3_HD_MODE_MASK,
		.hd_shift = DL3_HD_MODE_SFT,
		.hd_align_reg = AFE_DL3_CON0,
		.hd_align_mshift = DL3_HALIGN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
		.pbuf_reg = AFE_DL3_CON0,
		.pbuf_mask = DL3_PBUF_SIZE_MASK,
		.pbuf_shift = DL3_PBUF_SIZE_SFT,
		.minlen_reg = AFE_DL3_CON0,
		.minlen_mask = DL3_MINLEN_MASK,
		.minlen_shift = DL3_MINLEN_SFT,
		.maxlen_reg = AFE_DL3_CON0,
		.maxlen_mask = DL3_MAXLEN_MASK,
		.maxlen_shift = DL3_MAXLEN_SFT,
	},
	[MT6995_MEMIF_DL4] = {
		.name = "DL4",
		.id = MT6995_MEMIF_DL4,
		.reg_ofs_base = AFE_DL4_BASE,
		.reg_ofs_cur = AFE_DL4_CUR,
		.reg_ofs_end = AFE_DL4_END,
		.reg_ofs_base_msb = AFE_DL4_BASE_MSB,
		.reg_ofs_cur_msb = AFE_DL4_CUR_MSB,
		.reg_ofs_end_msb = AFE_DL4_END_MSB,
		.fs_reg = AFE_DL4_CON0,
		.fs_shift = DL4_SEL_FS_SFT,
		.fs_maskbit = DL4_SEL_FS_MASK,
		.mono_reg = AFE_DL4_CON0,
		.mono_shift = DL4_MONO_SFT,
		.enable_reg = AFE_DL4_CON0,
		.enable_shift = DL4_ON_SFT,
		.hd_reg = AFE_DL4_CON0,
		.hd_mask = DL4_HD_MODE_MASK,
		.hd_shift = DL4_HD_MODE_SFT,
		.hd_align_reg = AFE_DL4_CON0,
		.hd_align_mshift = DL4_HALIGN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
		.pbuf_reg = AFE_DL4_CON0,
		.pbuf_mask = DL4_PBUF_SIZE_MASK,
		.pbuf_shift = DL4_PBUF_SIZE_SFT,
		.minlen_reg = AFE_DL4_CON0,
		.minlen_mask = DL4_MINLEN_MASK,
		.minlen_shift = DL4_MINLEN_SFT,
		.maxlen_reg = AFE_DL4_CON0,
		.maxlen_mask = DL4_MAXLEN_MASK,
		.maxlen_shift = DL4_MAXLEN_SFT,
	},
	[MT6995_MEMIF_DL5] = {
		.name = "DL5",
		.id = MT6995_MEMIF_DL5,
		.reg_ofs_base = AFE_DL5_BASE,
		.reg_ofs_cur = AFE_DL5_CUR,
		.reg_ofs_end = AFE_DL5_END,
		.reg_ofs_base_msb = AFE_DL5_BASE_MSB,
		.reg_ofs_cur_msb = AFE_DL5_CUR_MSB,
		.reg_ofs_end_msb = AFE_DL5_END_MSB,
		.fs_reg = AFE_DL5_CON0,
		.fs_shift = DL5_SEL_FS_SFT,
		.fs_maskbit = DL5_SEL_FS_MASK,
		.mono_reg = AFE_DL5_CON0,
		.mono_shift = DL5_MONO_SFT,
		.enable_reg = AFE_DL5_CON0,
		.enable_shift = DL5_ON_SFT,
		.hd_reg = AFE_DL5_CON0,
		.hd_mask = DL5_HD_MODE_MASK,
		.hd_shift = DL5_HD_MODE_SFT,
		.hd_align_reg = AFE_DL5_CON0,
		.hd_align_mshift = DL5_HALIGN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
		.pbuf_reg = AFE_DL5_CON0,
		.pbuf_mask = DL5_PBUF_SIZE_MASK,
		.pbuf_shift = DL5_PBUF_SIZE_SFT,
		.minlen_reg = AFE_DL5_CON0,
		.minlen_mask = DL5_MINLEN_MASK,
		.minlen_shift = DL5_MINLEN_SFT,
		.maxlen_reg = AFE_DL5_CON0,
		.maxlen_mask = DL5_MAXLEN_MASK,
		.maxlen_shift = DL5_MAXLEN_SFT,
	},
	[MT6995_MEMIF_DL6] = {
		.name = "DL6",
		.id = MT6995_MEMIF_DL6,
		.reg_ofs_base = AFE_DL6_BASE,
		.reg_ofs_cur = AFE_DL6_CUR,
		.reg_ofs_end = AFE_DL6_END,
		.reg_ofs_base_msb = AFE_DL6_BASE_MSB,
		.reg_ofs_cur_msb = AFE_DL6_CUR_MSB,
		.reg_ofs_end_msb = AFE_DL6_END_MSB,
		.fs_reg = AFE_DL6_CON0,
		.fs_shift = DL6_SEL_FS_SFT,
		.fs_maskbit = DL6_SEL_FS_MASK,
		.mono_reg = AFE_DL6_CON0,
		.mono_shift = DL6_MONO_SFT,
		.enable_reg = AFE_DL6_CON0,
		.enable_shift = DL6_ON_SFT,
		.hd_reg = AFE_DL6_CON0,
		.hd_mask = DL6_HD_MODE_MASK,
		.hd_shift = DL6_HD_MODE_SFT,
		.hd_align_reg = AFE_DL6_CON0,
		.hd_align_mshift = DL6_HALIGN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
		.pbuf_reg = AFE_DL6_CON0,
		.pbuf_mask = DL6_PBUF_SIZE_MASK,
		.pbuf_shift = DL6_PBUF_SIZE_SFT,
		.minlen_reg = AFE_DL6_CON0,
		.minlen_mask = DL6_MINLEN_MASK,
		.minlen_shift = DL6_MINLEN_SFT,
		.maxlen_reg = AFE_DL6_CON0,
		.maxlen_mask = DL6_MAXLEN_MASK,
		.maxlen_shift = DL6_MAXLEN_SFT,
	},
	[MT6995_MEMIF_DL7] = {
		.name = "DL7",
		.id = MT6995_MEMIF_DL7,
		.reg_ofs_base = AFE_DL7_BASE,
		.reg_ofs_cur = AFE_DL7_CUR,
		.reg_ofs_end = AFE_DL7_END,
		.reg_ofs_base_msb = AFE_DL7_BASE_MSB,
		.reg_ofs_cur_msb = AFE_DL7_CUR_MSB,
		.reg_ofs_end_msb = AFE_DL7_END_MSB,
		.fs_reg = AFE_DL7_CON0,
		.fs_shift = DL7_SEL_FS_SFT,
		.fs_maskbit = DL7_SEL_FS_MASK,
		.mono_reg = AFE_DL7_CON0,
		.mono_shift = DL7_MONO_SFT,
		.enable_reg = AFE_DL7_CON0,
		.enable_shift = DL7_ON_SFT,
		.hd_reg = AFE_DL7_CON0,
		.hd_mask = DL7_HD_MODE_MASK,
		.hd_shift = DL7_HD_MODE_SFT,
		.hd_align_reg = AFE_DL7_CON0,
		.hd_align_mshift = DL7_HALIGN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
		.pbuf_reg = AFE_DL7_CON0,
		.pbuf_mask = DL7_PBUF_SIZE_MASK,
		.pbuf_shift = DL7_PBUF_SIZE_SFT,
		.minlen_reg = AFE_DL7_CON0,
		.minlen_mask = DL7_MINLEN_MASK,
		.minlen_shift = DL7_MINLEN_SFT,
		.maxlen_reg = AFE_DL7_CON0,
		.maxlen_mask = DL7_MAXLEN_MASK,
		.maxlen_shift = DL7_MAXLEN_SFT,
	},
	[MT6995_MEMIF_DL8] = {
		.name = "DL8",
		.id = MT6995_MEMIF_DL8,
		.reg_ofs_base = AFE_DL8_BASE,
		.reg_ofs_cur = AFE_DL8_CUR,
		.reg_ofs_end = AFE_DL8_END,
		.reg_ofs_base_msb = AFE_DL8_BASE_MSB,
		.reg_ofs_cur_msb = AFE_DL8_CUR_MSB,
		.reg_ofs_end_msb = AFE_DL8_END_MSB,
		.fs_reg = AFE_DL8_CON0,
		.fs_shift = DL8_SEL_FS_SFT,
		.fs_maskbit = DL8_SEL_FS_MASK,
		.mono_reg = AFE_DL8_CON0,
		.mono_shift = DL8_MONO_SFT,
		.enable_reg = AFE_DL8_CON0,
		.enable_shift = DL8_ON_SFT,
		.hd_reg = AFE_DL8_CON0,
		.hd_mask = DL8_HD_MODE_MASK,
		.hd_shift = DL8_HD_MODE_SFT,
		.hd_align_reg = AFE_DL8_CON0,
		.hd_align_mshift = DL8_HALIGN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
		.pbuf_reg = AFE_DL8_CON0,
		.pbuf_mask = DL8_PBUF_SIZE_MASK,
		.pbuf_shift = DL8_PBUF_SIZE_SFT,
		.minlen_reg = AFE_DL8_CON0,
		.minlen_mask = DL8_MINLEN_MASK,
		.minlen_shift = DL8_MINLEN_SFT,
		.maxlen_reg = AFE_DL8_CON0,
		.maxlen_mask = DL8_MAXLEN_MASK,
		.maxlen_shift = DL8_MAXLEN_SFT,
	},
	[MT6995_MEMIF_DL44] = {
		.name = "DL44",
		.id = MT6995_MEMIF_DL44,
		.reg_ofs_base = AFE_DL44_BASE,
		.reg_ofs_cur = AFE_DL44_CUR,
		.reg_ofs_end = AFE_DL44_END,
		.reg_ofs_base_msb = AFE_DL44_BASE_MSB,
		.reg_ofs_cur_msb = AFE_DL44_CUR_MSB,
		.reg_ofs_end_msb = AFE_DL44_END_MSB,
		.fs_reg = AFE_DL44_CON0,
		.fs_shift = DL44_SEL_FS_SFT,
		.fs_maskbit = DL44_SEL_FS_MASK,
		.mono_reg = AFE_DL44_CON0,
		.mono_shift = DL44_MONO_SFT,
		.enable_reg = AFE_DL44_CON0,
		.enable_shift = DL44_ON_SFT,
		.hd_reg = AFE_DL44_CON0,
		.hd_mask = DL44_HD_MODE_MASK,
		.hd_shift = DL44_HD_MODE_SFT,
		.hd_align_reg = AFE_DL44_CON0,
		.hd_align_mshift = DL44_HALIGN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
		.pbuf_reg = AFE_DL44_CON0,
		.pbuf_mask = DL44_PBUF_SIZE_MASK,
		.pbuf_shift = DL44_PBUF_SIZE_SFT,
		.minlen_reg = AFE_DL44_CON0,
		.minlen_mask = DL44_MINLEN_MASK,
		.minlen_shift = DL44_MINLEN_SFT,
		.maxlen_reg = AFE_DL44_CON0,
		.maxlen_mask = DL44_MAXLEN_MASK,
		.maxlen_shift = DL44_MAXLEN_SFT,
	},
	[MT6995_MEMIF_DL45] = {
		.name = "DL45",
		.id = MT6995_MEMIF_DL45,
		.reg_ofs_base = AFE_DL45_BASE,
		.reg_ofs_cur = AFE_DL45_CUR,
		.reg_ofs_end = AFE_DL45_END,
		.reg_ofs_base_msb = AFE_DL45_BASE_MSB,
		.reg_ofs_cur_msb = AFE_DL45_CUR_MSB,
		.reg_ofs_end_msb = AFE_DL45_END_MSB,
		.fs_reg = AFE_DL45_CON0,
		.fs_shift = DL45_SEL_FS_SFT,
		.fs_maskbit = DL45_SEL_FS_MASK,
		.mono_reg = AFE_DL45_CON0,
		.mono_shift = DL45_MONO_SFT,
		.enable_reg = AFE_DL45_CON0,
		.enable_shift = DL45_ON_SFT,
		.hd_reg = AFE_DL45_CON0,
		.hd_mask = DL45_HD_MODE_MASK,
		.hd_shift = DL45_HD_MODE_SFT,
		.hd_align_reg = AFE_DL45_CON0,
		.hd_align_mshift = DL45_HALIGN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
		.pbuf_reg = AFE_DL45_CON0,
		.pbuf_mask = DL45_PBUF_SIZE_MASK,
		.pbuf_shift = DL45_PBUF_SIZE_SFT,
		.minlen_reg = AFE_DL45_CON0,
		.minlen_mask = DL45_MINLEN_MASK,
		.minlen_shift = DL45_MINLEN_SFT,
		.maxlen_reg = AFE_DL45_CON0,
		.maxlen_mask = DL45_MAXLEN_MASK,
		.maxlen_shift = DL45_MAXLEN_SFT,
	},
	[MT6995_MEMIF_DL46] = {
		.name = "DL46",
		.id = MT6995_MEMIF_DL46,
		.reg_ofs_base = AFE_DL46_BASE,
		.reg_ofs_cur = AFE_DL46_CUR,
		.reg_ofs_end = AFE_DL46_END,
		.reg_ofs_base_msb = AFE_DL46_BASE_MSB,
		.reg_ofs_cur_msb = AFE_DL46_CUR_MSB,
		.reg_ofs_end_msb = AFE_DL46_END_MSB,
		.fs_reg = AFE_DL46_CON0,
		.fs_shift = DL46_SEL_FS_SFT,
		.fs_maskbit = DL46_SEL_FS_MASK,
		.mono_reg = AFE_DL46_CON0,
		.mono_shift = DL46_MONO_SFT,
		.enable_reg = AFE_DL46_CON0,
		.enable_shift = DL46_ON_SFT,
		.hd_reg = AFE_DL46_CON0,
		.hd_mask = DL46_HD_MODE_MASK,
		.hd_shift = DL46_HD_MODE_SFT,
		.hd_align_reg = AFE_DL46_CON0,
		.hd_align_mshift = DL46_HALIGN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
		.pbuf_reg = AFE_DL46_CON0,
		.pbuf_mask = DL46_PBUF_SIZE_MASK,
		.pbuf_shift = DL46_PBUF_SIZE_SFT,
		.minlen_reg = AFE_DL46_CON0,
		.minlen_mask = DL46_MINLEN_MASK,
		.minlen_shift = DL46_MINLEN_SFT,
		.maxlen_reg = AFE_DL46_CON0,
		.maxlen_mask = DL46_MAXLEN_MASK,
		.maxlen_shift = DL46_MAXLEN_SFT,
	},
	[MT6995_MEMIF_DL_24CH] = {
		.name = "DL_24CH",
		.id = MT6995_MEMIF_DL_24CH,
		.reg_ofs_base = AFE_DL_24CH_BASE,
		.reg_ofs_cur = AFE_DL_24CH_CUR,
		.reg_ofs_end = AFE_DL_24CH_END,
		.reg_ofs_base_msb = AFE_DL_24CH_BASE_MSB,
		.reg_ofs_cur_msb = AFE_DL_24CH_CUR_MSB,
		.reg_ofs_end_msb = AFE_DL_24CH_END_MSB,
		.fs_reg = AFE_DL_24CH_CON0,
		.fs_shift = DL_24CH_SEL_FS_SFT,
		.fs_maskbit = DL_24CH_SEL_FS_MASK,
		.mono_reg = -1,
		.mono_shift = -1,
		.enable_reg = AFE_DL_24CH_CON0,
		.enable_shift = DL_24CH_ON_SFT,
		.hd_reg = AFE_DL_24CH_CON0,
		.hd_mask = DL_24CH_HD_MODE_MASK,
		.hd_shift = DL_24CH_HD_MODE_SFT,
		.hd_align_reg = AFE_DL_24CH_CON0,
		.hd_align_mshift = DL_24CH_HALIGN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
		.pbuf_reg = AFE_DL_24CH_CON0,
		.pbuf_mask = DL_24CH_PBUF_SIZE_MASK,
		.pbuf_shift = DL_24CH_PBUF_SIZE_SFT,
		.minlen_reg = AFE_DL_24CH_CON0,
		.minlen_mask = DL_24CH_MINLEN_MASK,
		.minlen_shift = DL_24CH_MINLEN_SFT,
		.maxlen_reg = AFE_DL_24CH_CON0,
		.maxlen_mask = DL_24CH_MAXLEN_MASK,
		.maxlen_shift = DL_24CH_MAXLEN_SFT,
		.ch_num_reg = AFE_DL_24CH_CON0,
		.ch_num_maskbit = DL_24CH_NUM_MASK,
		.ch_num_shift = DL_24CH_NUM_SFT,
	},
	[MT6995_MEMIF_VUL0] = {
		.name = "VUL0",
		.id = MT6995_MEMIF_VUL0,
		.reg_ofs_base = AFE_VUL0_BASE,
		.reg_ofs_cur = AFE_VUL0_CUR,
		.reg_ofs_end = AFE_VUL0_END,
		.reg_ofs_base_msb = AFE_VUL0_BASE_MSB,
		.reg_ofs_cur_msb = AFE_VUL0_CUR_MSB,
		.reg_ofs_end_msb = AFE_VUL0_END_MSB,
		.fs_reg = AFE_VUL0_CON0,
		.fs_shift = VUL0_SEL_FS_SFT,
		.fs_maskbit = VUL0_SEL_FS_MASK,
		.mono_reg = AFE_VUL0_CON0,
		.mono_shift = VUL0_MONO_SFT,
		.enable_reg = AFE_VUL0_CON0,
		.enable_shift = VUL0_ON_SFT,
		.hd_reg = AFE_VUL0_CON0,
		.hd_mask = VUL0_HD_MODE_MASK,
		.hd_shift = VUL0_HD_MODE_SFT,
		.hd_align_reg = AFE_VUL0_CON0,
		.hd_align_mshift = VUL0_HALIGN_SFT,
		.minlen_reg = AFE_VUL0_CON0,
		.minlen_mask = VUL0_MINLEN_MASK,
		.minlen_shift = VUL0_MINLEN_SFT,
		.maxlen_reg = AFE_VUL0_CON0,
		.maxlen_mask = VUL0_MAXLEN_MASK,
		.maxlen_shift = VUL0_MAXLEN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
	},
	[MT6995_MEMIF_VUL1] = {
		.name = "VUL1",
		.id = MT6995_MEMIF_VUL1,
		.reg_ofs_base = AFE_VUL1_BASE,
		.reg_ofs_cur = AFE_VUL1_CUR,
		.reg_ofs_end = AFE_VUL1_END,
		.reg_ofs_base_msb = AFE_VUL1_BASE_MSB,
		.reg_ofs_cur_msb = AFE_VUL1_CUR_MSB,
		.reg_ofs_end_msb = AFE_VUL1_END_MSB,
		.fs_reg = AFE_VUL1_CON0,
		.fs_shift = VUL1_SEL_FS_SFT,
		.fs_maskbit = VUL1_SEL_FS_MASK,
		.mono_reg = AFE_VUL1_CON0,
		.mono_shift = VUL1_MONO_SFT,
		.enable_reg = AFE_VUL1_CON0,
		.enable_shift = VUL1_ON_SFT,
		.hd_reg = AFE_VUL1_CON0,
		.hd_mask = VUL1_HD_MODE_MASK,
		.hd_shift = VUL1_HD_MODE_SFT,
		.hd_align_reg = AFE_VUL1_CON0,
		.hd_align_mshift = VUL1_HALIGN_SFT,
		.minlen_reg = AFE_VUL1_CON0,
		.minlen_mask = VUL1_MINLEN_MASK,
		.minlen_shift = VUL1_MINLEN_SFT,
		.maxlen_reg = AFE_VUL1_CON0,
		.maxlen_mask = VUL1_MAXLEN_MASK,
		.maxlen_shift = VUL1_MAXLEN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
	},
	[MT6995_MEMIF_VUL2] = {
		.name = "VUL2",
		.id = MT6995_MEMIF_VUL2,
		.reg_ofs_base = AFE_VUL2_BASE,
		.reg_ofs_cur = AFE_VUL2_CUR,
		.reg_ofs_end = AFE_VUL2_END,
		.reg_ofs_base_msb = AFE_VUL2_BASE_MSB,
		.reg_ofs_cur_msb = AFE_VUL2_CUR_MSB,
		.reg_ofs_end_msb = AFE_VUL2_END_MSB,
		.fs_reg = AFE_VUL2_CON0,
		.fs_shift = VUL2_SEL_FS_SFT,
		.fs_maskbit = VUL2_SEL_FS_MASK,
		.mono_reg = AFE_VUL2_CON0,
		.mono_shift = VUL2_MONO_SFT,
		.enable_reg = AFE_VUL2_CON0,
		.enable_shift = VUL2_ON_SFT,
		.hd_reg = AFE_VUL2_CON0,
		.hd_mask = VUL2_HD_MODE_MASK,
		.hd_shift = VUL2_HD_MODE_SFT,
		.hd_align_reg = AFE_VUL2_CON0,
		.hd_align_mshift = VUL2_HALIGN_SFT,
		.minlen_reg = AFE_VUL2_CON0,
		.minlen_mask = VUL2_MINLEN_MASK,
		.minlen_shift = VUL2_MINLEN_SFT,
		.maxlen_reg = AFE_VUL2_CON0,
		.maxlen_mask = VUL2_MAXLEN_MASK,
		.maxlen_shift = VUL2_MAXLEN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
	},
	[MT6995_MEMIF_VUL3] = {
		.name = "VUL3",
		.id = MT6995_MEMIF_VUL3,
		.reg_ofs_base = AFE_VUL3_BASE,
		.reg_ofs_cur = AFE_VUL3_CUR,
		.reg_ofs_end = AFE_VUL3_END,
		.reg_ofs_base_msb = AFE_VUL3_BASE_MSB,
		.reg_ofs_cur_msb = AFE_VUL3_CUR_MSB,
		.reg_ofs_end_msb = AFE_VUL3_END_MSB,
		.fs_reg = AFE_VUL3_CON0,
		.fs_shift = VUL3_SEL_FS_SFT,
		.fs_maskbit = VUL3_SEL_FS_MASK,
		.mono_reg = AFE_VUL3_CON0,
		.mono_shift = VUL3_MONO_SFT,
		.enable_reg = AFE_VUL3_CON0,
		.enable_shift = VUL3_ON_SFT,
		.hd_reg = AFE_VUL3_CON0,
		.hd_mask = VUL3_HD_MODE_MASK,
		.hd_shift = VUL3_HD_MODE_SFT,
		.hd_align_reg = AFE_VUL3_CON0,
		.hd_align_mshift = VUL3_HALIGN_SFT,
		.minlen_reg = AFE_VUL3_CON0,
		.minlen_mask = VUL3_MINLEN_MASK,
		.minlen_shift = VUL3_MINLEN_SFT,
		.maxlen_reg = AFE_VUL3_CON0,
		.maxlen_mask = VUL3_MAXLEN_MASK,
		.maxlen_shift = VUL3_MAXLEN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
	},
	[MT6995_MEMIF_VUL4] = {
		.name = "VUL4",
		.id = MT6995_MEMIF_VUL4,
		.reg_ofs_base = AFE_VUL4_BASE,
		.reg_ofs_cur = AFE_VUL4_CUR,
		.reg_ofs_end = AFE_VUL4_END,
		.reg_ofs_base_msb = AFE_VUL4_BASE_MSB,
		.reg_ofs_cur_msb = AFE_VUL4_CUR_MSB,
		.reg_ofs_end_msb = AFE_VUL4_END_MSB,
		.fs_reg = AFE_VUL4_CON0,
		.fs_shift = VUL4_SEL_FS_SFT,
		.fs_maskbit = VUL4_SEL_FS_MASK,
		.mono_reg = AFE_VUL4_CON0,
		.mono_shift = VUL4_MONO_SFT,
		.enable_reg = AFE_VUL4_CON0,
		.enable_shift = VUL4_ON_SFT,
		.hd_reg = AFE_VUL4_CON0,
		.hd_mask = VUL4_HD_MODE_MASK,
		.hd_shift = VUL4_HD_MODE_SFT,
		.hd_align_reg = AFE_VUL4_CON0,
		.hd_align_mshift = VUL4_HALIGN_SFT,
		.minlen_reg = AFE_VUL4_CON0,
		.minlen_mask = VUL4_MINLEN_MASK,
		.minlen_shift = VUL4_MINLEN_SFT,
		.maxlen_reg = AFE_VUL4_CON0,
		.maxlen_mask = VUL4_MAXLEN_MASK,
		.maxlen_shift = VUL4_MAXLEN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
	},
	[MT6995_MEMIF_VUL5] = {
		.name = "VUL5",
		.id = MT6995_MEMIF_VUL5,
		.reg_ofs_base = AFE_VUL5_BASE,
		.reg_ofs_cur = AFE_VUL5_CUR,
		.reg_ofs_end = AFE_VUL5_END,
		.reg_ofs_base_msb = AFE_VUL5_BASE_MSB,
		.reg_ofs_cur_msb = AFE_VUL5_CUR_MSB,
		.reg_ofs_end_msb = AFE_VUL5_END_MSB,
		.fs_reg = AFE_VUL5_CON0,
		.fs_shift = VUL5_SEL_FS_SFT,
		.fs_maskbit = VUL5_SEL_FS_MASK,
		.mono_reg = AFE_VUL5_CON0,
		.mono_shift = VUL5_MONO_SFT,
		.enable_reg = AFE_VUL5_CON0,
		.enable_shift = VUL5_ON_SFT,
		.hd_reg = AFE_VUL5_CON0,
		.hd_mask = VUL5_HD_MODE_MASK,
		.hd_shift = VUL5_HD_MODE_SFT,
		.hd_align_reg = AFE_VUL5_CON0,
		.hd_align_mshift = VUL5_HALIGN_SFT,
		.minlen_reg = AFE_VUL5_CON0,
		.minlen_mask = VUL5_MINLEN_MASK,
		.minlen_shift = VUL5_MINLEN_SFT,
		.maxlen_reg = AFE_VUL5_CON0,
		.maxlen_mask = VUL5_MAXLEN_MASK,
		.maxlen_shift = VUL5_MAXLEN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
	},
	[MT6995_MEMIF_VUL6] = {
		.name = "VUL6",
		.id = MT6995_MEMIF_VUL6,
		.reg_ofs_base = AFE_VUL6_BASE,
		.reg_ofs_cur = AFE_VUL6_CUR,
		.reg_ofs_end = AFE_VUL6_END,
		.reg_ofs_base_msb = AFE_VUL6_BASE_MSB,
		.reg_ofs_cur_msb = AFE_VUL6_CUR_MSB,
		.reg_ofs_end_msb = AFE_VUL6_END_MSB,
		.fs_reg = AFE_VUL6_CON0,
		.fs_shift = VUL6_SEL_FS_SFT,
		.fs_maskbit = VUL6_SEL_FS_MASK,
		.mono_reg = AFE_VUL6_CON0,
		.mono_shift = VUL6_MONO_SFT,
		.enable_reg = AFE_VUL6_CON0,
		.enable_shift = VUL6_ON_SFT,
		.hd_reg = AFE_VUL6_CON0,
		.hd_mask = VUL6_HD_MODE_MASK,
		.hd_shift = VUL6_HD_MODE_SFT,
		.hd_align_reg = AFE_VUL6_CON0,
		.hd_align_mshift = VUL6_HALIGN_SFT,
		.minlen_reg = AFE_VUL6_CON0,
		.minlen_mask = VUL6_MINLEN_MASK,
		.minlen_shift = VUL6_MINLEN_SFT,
		.maxlen_reg = AFE_VUL6_CON0,
		.maxlen_mask = VUL6_MAXLEN_MASK,
		.maxlen_shift = VUL6_MAXLEN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
	},
	[MT6995_MEMIF_VUL7] = {
		.name = "VUL7",
		.id = MT6995_MEMIF_VUL7,
		.reg_ofs_base = AFE_VUL7_BASE,
		.reg_ofs_cur = AFE_VUL7_CUR,
		.reg_ofs_end = AFE_VUL7_END,
		.reg_ofs_base_msb = AFE_VUL7_BASE_MSB,
		.reg_ofs_cur_msb = AFE_VUL7_CUR_MSB,
		.reg_ofs_end_msb = AFE_VUL7_END_MSB,
		.fs_reg = AFE_VUL7_CON0,
		.fs_shift = VUL7_SEL_FS_SFT,
		.fs_maskbit = VUL7_SEL_FS_MASK,
		.mono_reg = AFE_VUL7_CON0,
		.mono_shift = VUL7_MONO_SFT,
		.enable_reg = AFE_VUL7_CON0,
		.enable_shift = VUL7_ON_SFT,
		.hd_reg = AFE_VUL7_CON0,
		.hd_mask = VUL7_HD_MODE_MASK,
		.hd_shift = VUL7_HD_MODE_SFT,
		.hd_align_reg = AFE_VUL7_CON0,
		.hd_align_mshift = VUL7_HALIGN_SFT,
		.minlen_reg = AFE_VUL7_CON0,
		.minlen_mask = VUL7_MINLEN_MASK,
		.minlen_shift = VUL7_MINLEN_SFT,
		.maxlen_reg = AFE_VUL7_CON0,
		.maxlen_mask = VUL7_MAXLEN_MASK,
		.maxlen_shift = VUL7_MAXLEN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
	},
	[MT6995_MEMIF_VUL8] = {
		.name = "VUL8",
		.id = MT6995_MEMIF_VUL8,
		.reg_ofs_base = AFE_VUL8_BASE,
		.reg_ofs_cur = AFE_VUL8_CUR,
		.reg_ofs_end = AFE_VUL8_END,
		.reg_ofs_base_msb = AFE_VUL8_BASE_MSB,
		.reg_ofs_cur_msb = AFE_VUL8_CUR_MSB,
		.reg_ofs_end_msb = AFE_VUL8_END_MSB,
		.fs_reg = AFE_VUL8_CON0,
		.fs_shift = VUL8_SEL_FS_SFT,
		.fs_maskbit = VUL8_SEL_FS_MASK,
		.mono_reg = AFE_VUL8_CON0,
		.mono_shift = VUL8_MONO_SFT,
		.enable_reg = AFE_VUL8_CON0,
		.enable_shift = VUL8_ON_SFT,
		.hd_reg = AFE_VUL8_CON0,
		.hd_mask = VUL8_HD_MODE_MASK,
		.hd_shift = VUL8_HD_MODE_SFT,
		.hd_align_reg = AFE_VUL8_CON0,
		.hd_align_mshift = VUL8_HALIGN_SFT,
		.minlen_reg = AFE_VUL8_CON0,
		.minlen_mask = VUL8_MINLEN_MASK,
		.minlen_shift = VUL8_MINLEN_SFT,
		.maxlen_reg = AFE_VUL8_CON0,
		.maxlen_mask = VUL8_MAXLEN_MASK,
		.maxlen_shift = VUL8_MAXLEN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
	},
	[MT6995_MEMIF_VUL9] = {
		.name = "VUL9",
		.id = MT6995_MEMIF_VUL9,
		.reg_ofs_base = AFE_VUL9_BASE,
		.reg_ofs_cur = AFE_VUL9_CUR,
		.reg_ofs_end = AFE_VUL9_END,
		.reg_ofs_base_msb = AFE_VUL9_BASE_MSB,
		.reg_ofs_cur_msb = AFE_VUL9_CUR_MSB,
		.reg_ofs_end_msb = AFE_VUL9_END_MSB,
		.fs_reg = AFE_VUL9_CON0,
		.fs_shift = VUL9_SEL_FS_SFT,
		.fs_maskbit = VUL9_SEL_FS_MASK,
		.mono_reg = AFE_VUL9_CON0,
		.mono_shift = VUL9_MONO_SFT,
		.enable_reg = AFE_VUL9_CON0,
		.enable_shift = VUL9_ON_SFT,
		.hd_reg = AFE_VUL9_CON0,
		.hd_mask = VUL9_HD_MODE_MASK,
		.hd_shift = VUL9_HD_MODE_SFT,
		.hd_align_reg = AFE_VUL9_CON0,
		.hd_align_mshift = VUL9_HALIGN_SFT,
		.minlen_reg = AFE_VUL9_CON0,
		.minlen_mask = VUL9_MINLEN_MASK,
		.minlen_shift = VUL9_MINLEN_SFT,
		.maxlen_reg = AFE_VUL9_CON0,
		.maxlen_mask = VUL9_MAXLEN_MASK,
		.maxlen_shift = VUL9_MAXLEN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
	},
	[MT6995_MEMIF_VUL10] = {
		.name = "VUL10",
		.id = MT6995_MEMIF_VUL10,
		.reg_ofs_base = AFE_VUL10_BASE,
		.reg_ofs_cur = AFE_VUL10_CUR,
		.reg_ofs_end = AFE_VUL10_END,
		.reg_ofs_base_msb = AFE_VUL10_BASE_MSB,
		.reg_ofs_cur_msb = AFE_VUL10_CUR_MSB,
		.reg_ofs_end_msb = AFE_VUL10_END_MSB,
		.fs_reg = AFE_VUL10_CON0,
		.fs_shift = VUL10_SEL_FS_SFT,
		.fs_maskbit = VUL10_SEL_FS_MASK,
		.mono_reg = AFE_VUL10_CON0,
		.mono_shift = VUL10_MONO_SFT,
		.enable_reg = AFE_VUL10_CON0,
		.enable_shift = VUL10_ON_SFT,
		.hd_reg = AFE_VUL10_CON0,
		.hd_mask = VUL10_HD_MODE_MASK,
		.hd_shift = VUL10_HD_MODE_SFT,
		.hd_align_reg = AFE_VUL10_CON0,
		.hd_align_mshift = VUL10_HALIGN_SFT,
		.minlen_reg = AFE_VUL10_CON0,
		.minlen_mask = VUL10_MINLEN_MASK,
		.minlen_shift = VUL10_MINLEN_SFT,
		.maxlen_reg = AFE_VUL10_CON0,
		.maxlen_mask = VUL10_MAXLEN_MASK,
		.maxlen_shift = VUL10_MAXLEN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
	},
	[MT6995_MEMIF_VUL37] = {
		.name = "VUL37",
		.id = MT6995_MEMIF_VUL37,
		.reg_ofs_base = AFE_VUL37_BASE,
		.reg_ofs_cur = AFE_VUL37_CUR,
		.reg_ofs_end = AFE_VUL37_END,
		.reg_ofs_base_msb = AFE_VUL37_BASE_MSB,
		.reg_ofs_cur_msb = AFE_VUL37_CUR_MSB,
		.reg_ofs_end_msb = AFE_VUL37_END_MSB,
		.fs_reg = AFE_VUL37_CON0,
		.fs_shift = VUL37_SEL_FS_SFT,
		.fs_maskbit = VUL37_SEL_FS_MASK,
		.mono_reg = AFE_VUL37_CON0,
		.mono_shift = VUL37_MONO_SFT,
		.enable_reg = AFE_VUL37_CON0,
		.enable_shift = VUL37_ON_SFT,
		.hd_reg = AFE_VUL37_CON0,
		.hd_mask = VUL37_HD_MODE_MASK,
		.hd_shift = VUL37_HD_MODE_SFT,
		.hd_align_reg = AFE_VUL37_CON0,
		.hd_align_mshift = VUL37_HALIGN_SFT,
		.minlen_reg = AFE_VUL37_CON0,
		.minlen_mask = VUL37_MINLEN_MASK,
		.minlen_shift = VUL37_MINLEN_SFT,
		.maxlen_reg = AFE_VUL37_CON0,
		.maxlen_mask = VUL37_MAXLEN_MASK,
		.maxlen_shift = VUL37_MAXLEN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
		.out_on_use_reg = AFE_VUL37_CON0,
		.out_on_use_mask = OUT_ON_USE_VUL37_MASK,
		.out_on_use_shift = OUT_ON_USE_VUL37_SFT,
	},
	[MT6995_MEMIF_VUL38] = {
		.name = "VUL38",
		.id = MT6995_MEMIF_VUL38,
		.reg_ofs_base = AFE_VUL38_BASE,
		.reg_ofs_cur = AFE_VUL38_CUR,
		.reg_ofs_end = AFE_VUL38_END,
		.reg_ofs_base_msb = AFE_VUL38_BASE_MSB,
		.reg_ofs_cur_msb = AFE_VUL38_CUR_MSB,
		.reg_ofs_end_msb = AFE_VUL38_END_MSB,
		.fs_reg = AFE_VUL38_CON0,
		.fs_shift = VUL38_SEL_FS_SFT,
		.fs_maskbit = VUL38_SEL_FS_MASK,
		.mono_reg = AFE_VUL38_CON0,
		.mono_shift = VUL38_MONO_SFT,
		.enable_reg = AFE_VUL38_CON0,
		.enable_shift = VUL38_ON_SFT,
		.hd_reg = AFE_VUL38_CON0,
		.hd_mask = VUL38_HD_MODE_MASK,
		.hd_shift = VUL38_HD_MODE_SFT,
		.hd_align_reg = AFE_VUL38_CON0,
		.hd_align_mshift = VUL38_HALIGN_SFT,
		.minlen_reg = AFE_VUL38_CON0,
		.minlen_mask = VUL38_MINLEN_MASK,
		.minlen_shift = VUL38_MINLEN_SFT,
		.maxlen_reg = AFE_VUL38_CON0,
		.maxlen_mask = VUL38_MAXLEN_MASK,
		.maxlen_shift = VUL38_MAXLEN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
		.out_on_use_reg = AFE_VUL38_CON0,
		.out_on_use_mask = OUT_ON_USE_VUL38_MASK,
		.out_on_use_shift = OUT_ON_USE_VUL38_SFT,
	},
	[MT6995_MEMIF_VUL_CM0] = {
		.name = "VUL_CM0",
		.id = MT6995_MEMIF_VUL_CM0,
		.reg_ofs_base = AFE_VUL_CM0_BASE,
		.reg_ofs_cur = AFE_VUL_CM0_CUR,
		.reg_ofs_end = AFE_VUL_CM0_END,
		.reg_ofs_base_msb = AFE_VUL_CM0_BASE_MSB,
		.reg_ofs_cur_msb = AFE_VUL_CM0_CUR_MSB,
		.reg_ofs_end_msb = AFE_VUL_CM0_END_MSB,
		//.fs_reg = AFE_CM0_CON0,
		//.fs_shift = AFE_CM0_1X_EN_SEL_FS_SFT,
		//.fs_maskbit = AFE_CM0_1X_EN_SEL_FS_MASK,
		//.mono_reg = AFE_VUL_CM0_CON0,
		//.mono_shift = VUL_CM0_MONO_SFT,
		.enable_reg = AFE_VUL_CM0_CON0,
		.enable_shift = VUL_CM0_ON_SFT,
		.hd_reg = AFE_VUL_CM0_CON0,
		.hd_mask = VUL_CM0_HD_MODE_MASK,
		.hd_shift = VUL_CM0_HD_MODE_SFT,
		.hd_align_reg = AFE_VUL_CM0_CON0,
		.hd_align_mshift = VUL_CM0_HALIGN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
		.minlen_reg = AFE_VUL_CM0_CON0,
		.minlen_mask = VUL_CM0_AXI_REQ_MINLEN_MASK,
		.minlen_shift = VUL_CM0_AXI_REQ_MINLEN_SFT,
		.maxlen_reg = AFE_VUL_CM0_CON0,
		.maxlen_mask = VUL_CM0_AXI_REQ_MAXLEN_MASK,
		.maxlen_shift = VUL_CM0_AXI_REQ_MAXLEN_SFT,
	},
	[MT6995_MEMIF_VUL_CM1] = {
		.name = "VUL_CM1",
		.id = MT6995_MEMIF_VUL_CM1,
		.reg_ofs_base = AFE_VUL_CM1_BASE,
		.reg_ofs_cur = AFE_VUL_CM1_CUR,
		.reg_ofs_end = AFE_VUL_CM1_END,
		.reg_ofs_base_msb = AFE_VUL_CM1_BASE_MSB,
		.reg_ofs_cur_msb = AFE_VUL_CM1_CUR_MSB,
		.reg_ofs_end_msb = AFE_VUL_CM1_END_MSB,
		//.fs_reg = AFE_CM1_CON0,
		//.fs_shift = AFE_CM1_1X_EN_SEL_FS_SFT,
		//.fs_maskbit = AFE_CM1_1X_EN_SEL_FS_MASK,
		//.mono_reg = AFE_VUL_CM1_CON0,
		//.mono_shift = VUL_CM1_MONO_SFT,
		.enable_reg = AFE_VUL_CM1_CON0,
		.enable_shift = VUL_CM1_ON_SFT,
		.hd_reg = AFE_VUL_CM1_CON0,
		.hd_mask = VUL_CM1_HD_MODE_MASK,
		.hd_shift = VUL_CM1_HD_MODE_SFT,
		.hd_align_reg = AFE_VUL_CM1_CON0,
		.hd_align_mshift = VUL_CM1_HALIGN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
		.minlen_reg = AFE_VUL_CM1_CON0,
		.minlen_mask = VUL_CM1_AXI_REQ_MINLEN_MASK,
		.minlen_shift = VUL_CM1_AXI_REQ_MINLEN_SFT,
		.maxlen_reg = AFE_VUL_CM1_CON0,
		.maxlen_mask = VUL_CM1_AXI_REQ_MAXLEN_MASK,
		.maxlen_shift = VUL_CM1_AXI_REQ_MAXLEN_SFT,
	},
	[MT6995_MEMIF_VUL_CM2] = {
		.name = "VUL_CM2",
		.id = MT6995_MEMIF_VUL_CM2,
		.reg_ofs_base = AFE_VUL_CM2_BASE,
		.reg_ofs_cur = AFE_VUL_CM2_CUR,
		.reg_ofs_end = AFE_VUL_CM2_END,
		.reg_ofs_base_msb = AFE_VUL_CM2_BASE_MSB,
		.reg_ofs_cur_msb = AFE_VUL_CM2_CUR_MSB,
		.reg_ofs_end_msb = AFE_VUL_CM2_END_MSB,
		//.fs_reg = AFE_CM2_CON0,
		//.fs_shift = AFE_CM2_1X_EN_SEL_FS_SFT,
		//.fs_maskbit = AFE_CM2_1X_EN_SEL_FS_MASK,
		//.mono_reg = AFE_VUL_CM2_CON0,
		//.mono_shift = VUL_CM2_MONO_SFT,
		.enable_reg = AFE_VUL_CM2_CON0,
		.enable_shift = VUL_CM2_ON_SFT,
		.hd_reg = AFE_VUL_CM2_CON0,
		.hd_mask = VUL_CM2_HD_MODE_MASK,
		.hd_shift = VUL_CM2_HD_MODE_SFT,
		.hd_align_reg = AFE_VUL_CM2_CON0,
		.hd_align_mshift = VUL_CM2_HALIGN_SFT,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
		.minlen_reg = AFE_VUL_CM2_CON0,
		.minlen_mask = VUL_CM2_AXI_REQ_MINLEN_MASK,
		.minlen_shift = VUL_CM2_AXI_REQ_MINLEN_SFT,
		.maxlen_reg = AFE_VUL_CM2_CON0,
		.maxlen_mask = VUL_CM2_AXI_REQ_MAXLEN_MASK,
		.maxlen_shift = VUL_CM2_AXI_REQ_MAXLEN_SFT,
	},
	[MT6995_MEMIF_ETDM_IN1] = {
		.name = "ETDM_IN1",
		.id = MT6995_MEMIF_ETDM_IN1,
		.reg_ofs_base = AFE_ETDM_IN1_BASE,
		.reg_ofs_cur = AFE_ETDM_IN1_CUR,
		.reg_ofs_end = AFE_ETDM_IN1_END,
		.reg_ofs_base_msb = AFE_ETDM_IN1_BASE_MSB,
		.reg_ofs_cur_msb = AFE_ETDM_IN1_CUR_MSB,
		.reg_ofs_end_msb = AFE_ETDM_IN1_END_MSB,
		.fs_reg = ETDM_IN1_CON3,
		.fs_shift = REG_FS_TIMING_SEL_SFT,
		.fs_maskbit = REG_FS_TIMING_SEL_MASK,
		//.mono_reg = ,
		//.mono_shift = ,
		.enable_reg = AFE_ETDM_IN1_CON0,
		.enable_shift = ETDM_IN1_ON_SFT,
		.hd_reg = AFE_ETDM_IN1_CON0,
		.hd_mask = ETDM_IN1_HD_MODE_MASK,
		.hd_shift = ETDM_IN1_HD_MODE_SFT,
		.hd_align_reg = AFE_ETDM_IN1_CON0,
		.hd_align_mshift = ETDM_IN1_HALIGN_SFT,
		.hd_msb_shift = -1,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
	},
	[MT6995_MEMIF_ETDM_IN2] = {
		.name = "ETDM_IN2",
		.id = MT6995_MEMIF_ETDM_IN2,
		.reg_ofs_base = AFE_ETDM_IN2_BASE,
		.reg_ofs_cur = AFE_ETDM_IN2_CUR,
		.reg_ofs_end = AFE_ETDM_IN2_END,
		.reg_ofs_base_msb = AFE_ETDM_IN2_BASE_MSB,
		.reg_ofs_cur_msb = AFE_ETDM_IN2_CUR_MSB,
		.reg_ofs_end_msb = AFE_ETDM_IN2_END_MSB,
		.fs_reg = ETDM_IN2_CON3,
		.fs_shift = REG_FS_TIMING_SEL_SFT,
		.fs_maskbit = REG_FS_TIMING_SEL_MASK,
		//.mono_reg = ,
		//.mono_shift = ,
		.enable_reg = AFE_ETDM_IN2_CON0,
		.enable_shift = ETDM_IN2_ON_SFT,
		.hd_reg = AFE_ETDM_IN2_CON0,
		.hd_mask = ETDM_IN2_HD_MODE_MASK,
		.hd_shift = ETDM_IN2_HD_MODE_SFT,
		.hd_align_reg = AFE_ETDM_IN2_CON0,
		.hd_align_mshift = ETDM_IN2_HALIGN_SFT,
		.hd_msb_shift = -1,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
	},
	[MT6995_MEMIF_ETDM_IN6] = {
		.name = "ETDM_IN6",
		.id = MT6995_MEMIF_ETDM_IN6,
		.reg_ofs_base = AFE_ETDM_IN6_BASE,
		.reg_ofs_cur = AFE_ETDM_IN6_CUR,
		.reg_ofs_end = AFE_ETDM_IN6_END,
		.reg_ofs_base_msb = AFE_ETDM_IN6_BASE_MSB,
		.reg_ofs_cur_msb = AFE_ETDM_IN6_CUR_MSB,
		.reg_ofs_end_msb = AFE_ETDM_IN6_END_MSB,
		.fs_reg = ETDM_IN6_CON3,
		.fs_shift = REG_FS_TIMING_SEL_SFT,
		.fs_maskbit = REG_FS_TIMING_SEL_MASK,
		//.mono_reg = ,
		//.mono_shift = ,
		.enable_reg = AFE_ETDM_IN6_CON0,
		.enable_shift = ETDM_IN6_ON_SFT,
		.hd_reg = AFE_ETDM_IN6_CON0,
		.hd_mask = ETDM_IN6_HD_MODE_MASK,
		.hd_shift = ETDM_IN6_HD_MODE_SFT,
		.hd_align_reg = AFE_ETDM_IN6_CON0,
		.hd_align_mshift = ETDM_IN6_HALIGN_SFT,
		.hd_msb_shift = -1,
		.agent_disable_reg = -1,
		.agent_disable_shift = -1,
		.msb_reg = -1,
		.msb_shift = -1,
	},
};

static const int memif_irq_usage[MT6995_MEMIF_NUM] = {
	/* TODO: verify each memif & irq */
	[MT6995_MEMIF_DL0] = MT6995_IRQ_4,
	[MT6995_MEMIF_DL1] = MT6995_IRQ_1,
	[MT6995_MEMIF_DL2] = MT6995_IRQ_2,
	[MT6995_MEMIF_DL3] = MT6995_IRQ_3,
	[MT6995_MEMIF_DL4] = MT6995_IRQ_3,
	[MT6995_MEMIF_DL5] = MT6995_IRQ_3,
	[MT6995_MEMIF_DL6] = MT6995_IRQ_3,
	[MT6995_MEMIF_DL7] = MT6995_IRQ_7,
	[MT6995_MEMIF_DL8] = MT6995_IRQ_8,
	[MT6995_MEMIF_DL44] = MT6995_IRQ_9,
	[MT6995_MEMIF_DL45] = MT6995_IRQ_10,
	[MT6995_MEMIF_DL46] = MT6995_IRQ_11,
	[MT6995_MEMIF_DL_24CH] = MT6995_IRQ_12,
	[MT6995_MEMIF_VUL0] = MT6995_IRQ_13,
	[MT6995_MEMIF_VUL1] = MT6995_IRQ_14,
	[MT6995_MEMIF_VUL2] = MT6995_IRQ_15,
	[MT6995_MEMIF_VUL3] = MT6995_IRQ_16,
	[MT6995_MEMIF_VUL4] = MT6995_IRQ_17,
	[MT6995_MEMIF_VUL5] = MT6995_IRQ_18,
	[MT6995_MEMIF_VUL6] = MT6995_IRQ_19,
	[MT6995_MEMIF_VUL7] = MT6995_IRQ_20,
	[MT6995_MEMIF_VUL8] = MT6995_IRQ_21,
	[MT6995_MEMIF_VUL9] = MT6995_IRQ_22,
	[MT6995_MEMIF_VUL10] = MT6995_IRQ_23,
	[MT6995_MEMIF_VUL37] = MT6995_IRQ_24,
	[MT6995_MEMIF_VUL38] = MT6995_IRQ_25,
	[MT6995_MEMIF_VUL_CM0] = MT6995_IRQ_26,
	[MT6995_MEMIF_VUL_CM1] = MT6995_IRQ_0,
	[MT6995_MEMIF_VUL_CM2] = MT6995_IRQ_0,
	[MT6995_MEMIF_ETDM_IN1] = MT6995_IRQ_0,
	[MT6995_MEMIF_ETDM_IN2] = MT6995_IRQ_0,
	[MT6995_MEMIF_ETDM_IN6] = MT6995_IRQ_0,
};
#endif
#endif

static u32 pcm_buffer_ms = 160;
module_param(pcm_buffer_ms, uint, 0644);
MODULE_PARM_DESC(pcm_buffer_ms, "PCM substream buffer time in milliseconds");

static u32 pcm_periods_min = 2;
module_param(pcm_periods_min, uint, 0644);
MODULE_PARM_DESC(pcm_periods_min, "Minimum number of PCM periods");

static u32 pcm_periods_max = 32;
module_param(pcm_periods_max, uint, 0644);
MODULE_PARM_DESC(pcm_periods_max, "Maximum number of PCM periods");

static u32 pcm_period_ms_min = 10;
module_param(pcm_period_ms_min, uint, 0644);
MODULE_PARM_DESC(pcm_period_ms_min, "Minimum PCM period time in milliseconds");

static u32 pcm_period_ms_max = 80;
module_param(pcm_period_ms_max, uint, 0644);
MODULE_PARM_DESC(pcm_period_ms_max, "Maximum PCM period time in milliseconds");

/* Map for converting VirtIO format to ALSA format. */
static const snd_pcm_format_t g_v2a_format_map[] = {
	[VIRTIO_SND_PCM_FMT_IMA_ADPCM] = SNDRV_PCM_FORMAT_IMA_ADPCM,
	[VIRTIO_SND_PCM_FMT_MU_LAW] = SNDRV_PCM_FORMAT_MU_LAW,
	[VIRTIO_SND_PCM_FMT_A_LAW] = SNDRV_PCM_FORMAT_A_LAW,
	[VIRTIO_SND_PCM_FMT_S8] = SNDRV_PCM_FORMAT_S8,
	[VIRTIO_SND_PCM_FMT_U8] = SNDRV_PCM_FORMAT_U8,
	[VIRTIO_SND_PCM_FMT_S16] = SNDRV_PCM_FORMAT_S16_LE,
	[VIRTIO_SND_PCM_FMT_U16] = SNDRV_PCM_FORMAT_U16_LE,
	[VIRTIO_SND_PCM_FMT_S18_3] = SNDRV_PCM_FORMAT_S18_3LE,
	[VIRTIO_SND_PCM_FMT_U18_3] = SNDRV_PCM_FORMAT_U18_3LE,
	[VIRTIO_SND_PCM_FMT_S20_3] = SNDRV_PCM_FORMAT_S20_3LE,
	[VIRTIO_SND_PCM_FMT_U20_3] = SNDRV_PCM_FORMAT_U20_3LE,
	[VIRTIO_SND_PCM_FMT_S24_3] = SNDRV_PCM_FORMAT_S24_3LE,
	[VIRTIO_SND_PCM_FMT_U24_3] = SNDRV_PCM_FORMAT_U24_3LE,
	[VIRTIO_SND_PCM_FMT_S20] = SNDRV_PCM_FORMAT_S20_LE,
	[VIRTIO_SND_PCM_FMT_U20] = SNDRV_PCM_FORMAT_U20_LE,
	[VIRTIO_SND_PCM_FMT_S24] = SNDRV_PCM_FORMAT_S24_LE,
	[VIRTIO_SND_PCM_FMT_U24] = SNDRV_PCM_FORMAT_U24_LE,
	[VIRTIO_SND_PCM_FMT_S32] = SNDRV_PCM_FORMAT_S32_LE,
	[VIRTIO_SND_PCM_FMT_U32] = SNDRV_PCM_FORMAT_U32_LE,
	[VIRTIO_SND_PCM_FMT_FLOAT] = SNDRV_PCM_FORMAT_FLOAT_LE,
	[VIRTIO_SND_PCM_FMT_FLOAT64] = SNDRV_PCM_FORMAT_FLOAT64_LE,
	[VIRTIO_SND_PCM_FMT_DSD_U8] = SNDRV_PCM_FORMAT_DSD_U8,
	[VIRTIO_SND_PCM_FMT_DSD_U16] = SNDRV_PCM_FORMAT_DSD_U16_LE,
	[VIRTIO_SND_PCM_FMT_DSD_U32] = SNDRV_PCM_FORMAT_DSD_U32_LE,
	[VIRTIO_SND_PCM_FMT_IEC958_SUBFRAME] =
		SNDRV_PCM_FORMAT_IEC958_SUBFRAME_LE
};

/* Map for converting VirtIO frame rate to ALSA frame rate. */
struct virtsnd_v2a_rate {
	unsigned int alsa_bit;
	unsigned int rate;
};

static const struct virtsnd_v2a_rate g_v2a_rate_map[] = {
	[VIRTIO_SND_PCM_RATE_5512] = { SNDRV_PCM_RATE_5512, 5512 },
	[VIRTIO_SND_PCM_RATE_8000] = { SNDRV_PCM_RATE_8000, 8000 },
	[VIRTIO_SND_PCM_RATE_11025] = { SNDRV_PCM_RATE_11025, 11025 },
	[VIRTIO_SND_PCM_RATE_16000] = { SNDRV_PCM_RATE_16000, 16000 },
	[VIRTIO_SND_PCM_RATE_22050] = { SNDRV_PCM_RATE_22050, 22050 },
	[VIRTIO_SND_PCM_RATE_32000] = { SNDRV_PCM_RATE_32000, 32000 },
	[VIRTIO_SND_PCM_RATE_44100] = { SNDRV_PCM_RATE_44100, 44100 },
	[VIRTIO_SND_PCM_RATE_48000] = { SNDRV_PCM_RATE_48000, 48000 },
	[VIRTIO_SND_PCM_RATE_64000] = { SNDRV_PCM_RATE_64000, 64000 },
	[VIRTIO_SND_PCM_RATE_88200] = { SNDRV_PCM_RATE_88200, 88200 },
	[VIRTIO_SND_PCM_RATE_96000] = { SNDRV_PCM_RATE_96000, 96000 },
	[VIRTIO_SND_PCM_RATE_176400] = { SNDRV_PCM_RATE_176400, 176400 },
	[VIRTIO_SND_PCM_RATE_192000] = { SNDRV_PCM_RATE_192000, 192000 }
};

static int nid_to_afe_dai_id[MT6995_MEMIF_NUM] = {
	[DL0] = MT6995_MEMIF_DL0,
	[DL1] = MT6995_MEMIF_DL1,
	[DL2] = MT6995_MEMIF_DL2,
	[DL3] = MT6995_MEMIF_DL3,
	[DL4] = MT6995_MEMIF_DL4,
	[DL5] = MT6995_MEMIF_DL5,
	[DL6] = MT6995_MEMIF_DL6,
	[DL7] = MT6995_MEMIF_DL7,
	[DL8] = MT6995_MEMIF_DL8,
	[DL44] = MT6995_MEMIF_DL44,
	[DL45] = MT6995_MEMIF_DL45,
	[DL46] = MT6995_MEMIF_DL46,
	[DLM1] = MT6995_MEMIF_DL_24CH,
	[UL0] = MT6995_MEMIF_VUL0,
	[UL1] = MT6995_MEMIF_VUL1,
	[UL2] = MT6995_MEMIF_VUL2,
	[UL3] = MT6995_MEMIF_VUL3,
	[UL4] = MT6995_MEMIF_VUL4,
	[UL5] = MT6995_MEMIF_VUL5,
	[UL6] = MT6995_MEMIF_VUL6,
	[UL7] = MT6995_MEMIF_VUL7,
	[UL8] = MT6995_MEMIF_VUL8,
	[UL9] = MT6995_MEMIF_VUL9,
	[UL10] = MT6995_MEMIF_VUL10,
	[UL37] = MT6995_MEMIF_VUL37,
	[UL38] = MT6995_MEMIF_VUL38,
	[ULCM0] = MT6995_MEMIF_VUL_CM0,
	[ULCM1] = MT6995_MEMIF_VUL_CM1,
	[ULCM2] = MT6995_MEMIF_VUL_CM2,
};

int virtsnd_write_reg(int reg, unsigned int res)
{
	void __iomem *reg_va = 0;
	unsigned long flags = 0;

	reg_va = ioremap(reg, sizeof(*reg_va));

	if (IS_ERR(reg_va))
		return PTR_ERR(reg_va);
	spin_lock_irqsave(&virtsnd_set_reg_lock, flags);
	writel(res, reg_va);
	spin_unlock_irqrestore(&virtsnd_set_reg_lock, flags);
	iounmap(reg_va);
	return 0;
}
int virtsnd_read_reg(int reg, unsigned int *res)
{
	void __iomem *reg_va = 0;

	reg_va = ioremap(reg, sizeof(*reg_va));

	if (IS_ERR(reg_va))
		return PTR_ERR(reg_va);
	*res = readl(reg_va);
	iounmap(reg_va);
	return 0;
}
int virtsnd_mtk_reg_update_bits(int reg,
			   unsigned int mask,
			   unsigned int val)
{
	void __iomem *reg_va = 0;
	unsigned int tmp, orig;
	unsigned long flags = 0;

	if (reg < 0)
		return 0;

	reg_va = ioremap(reg, sizeof(*reg_va));

	if (IS_ERR(reg_va))
		return PTR_ERR(reg_va);
	spin_lock_irqsave(&virtsnd_set_reg_lock, flags);
	orig = readl(reg_va);

	tmp = orig & ~mask;
	tmp |= val & mask;

	// if (tmp != orig)
		writel(tmp, reg_va);

	spin_unlock_irqrestore(&virtsnd_set_reg_lock, flags);
	iounmap(reg_va);
	return 0;
}

int virtsnd_mtk_reg_write(int reg, unsigned int val)
{
	if (reg < 0)
		return 0;
	return virtsnd_write_reg(reg, val);
}

/**
 * virtsnd_pcm_build_hw() - Parse substream config and build HW descriptor.
 * @vss: VirtIO substream.
 * @info: VirtIO substream information entry.
 *
 * Context: Any context.
 * Return: 0 on success, -EINVAL if configuration is invalid.
 */
static int virtsnd_pcm_build_hw(struct virtio_pcm_substream *vss,
				struct virtio_snd_pcm_info *info)
{
	struct virtio_device *vdev = vss->snd->vdev;
	unsigned int i;
	u64 values;
	size_t sample_max = 0;
	size_t sample_min = 0;

	vss->features = le32_to_cpu(info->features);

	/*
	 * TODO: set SNDRV_PCM_INFO_{BATCH,BLOCK_TRANSFER} if device supports
	 * only message-based transport.
	 */
	vss->hw.info =
		SNDRV_PCM_INFO_MMAP |
		SNDRV_PCM_INFO_MMAP_VALID |
		SNDRV_PCM_INFO_BATCH |
		SNDRV_PCM_INFO_BLOCK_TRANSFER |
		SNDRV_PCM_INFO_INTERLEAVED |
		SNDRV_PCM_INFO_PAUSE |
		SNDRV_PCM_INFO_EXPLICIT_SYNC |
		SNDRV_PCM_INFO_NO_PERIOD_WAKEUP;

	if (!info->channels_min || info->channels_min > info->channels_max) {
		dev_info(&vdev->dev,
			"SID %u: invalid channel range [%u %u]\n",
			vss->sid, info->channels_min, info->channels_max);
		return -EINVAL;
	}

	vss->hw.channels_min = info->channels_min;
	vss->hw.channels_max = info->channels_max;

	values = le64_to_cpu(info->formats);

	vss->hw.formats = 0;

	for (i = 0; i < ARRAY_SIZE(g_v2a_format_map); ++i)
		if (values & (1ULL << i)) {
			snd_pcm_format_t alsa_fmt = g_v2a_format_map[i];
			int bytes = snd_pcm_format_physical_width(alsa_fmt) / 8;

			if (!sample_min || sample_min > bytes)
				sample_min = bytes;

			if (sample_max < bytes)
				sample_max = bytes;

			vss->hw.formats |= pcm_format_to_bits(alsa_fmt);
		}

	if (!vss->hw.formats) {
		dev_info(&vdev->dev,
			"SID %u: no supported PCM sample formats found\n",
			vss->sid);
		return -EINVAL;
	}

	values = le64_to_cpu(info->rates);

	vss->hw.rates = 0;

	for (i = 0; i < ARRAY_SIZE(g_v2a_rate_map); ++i)
		if (values & (1ULL << i)) {
			if (!vss->hw.rate_min ||
				vss->hw.rate_min > g_v2a_rate_map[i].rate)
				vss->hw.rate_min = g_v2a_rate_map[i].rate;

			if (vss->hw.rate_max < g_v2a_rate_map[i].rate)
				vss->hw.rate_max = g_v2a_rate_map[i].rate;

			vss->hw.rates |= g_v2a_rate_map[i].alsa_bit;
		}

	if (!vss->hw.rates) {
		dev_info(&vdev->dev,
			"SID %u: no supported PCM frame rates found\n",
			vss->sid);
		return -EINVAL;
	}

	vss->hw.periods_min = pcm_periods_min;
	vss->hw.periods_max = pcm_periods_max;

	/*
	 * We must ensure that there is enough space in the buffer to store
	 * pcm_buffer_ms ms for the combination (Cmax, Smax, Rmax), where:
	 *   Cmax = maximum supported number of channels,
	 *   Smax = maximum supported sample size in bytes,
	 *   Rmax = maximum supported frame rate.
	 */
	vss->hw.buffer_bytes_max =
		PAGE_ALIGN(sample_max * vss->hw.channels_max * pcm_buffer_ms *
			   (vss->hw.rate_max / MSEC_PER_SEC));

	/*
	 * We must ensure that the minimum period size is enough to store
	 * pcm_period_ms_min ms for the combination (Cmin, Smin, Rmin), where:
	 *   Cmin = minimum supported number of channels,
	 *   Smin = minimum supported sample size in bytes,
	 *   Rmin = minimum supported frame rate.
	 */
	vss->hw.period_bytes_min =
		sample_min * vss->hw.channels_min * pcm_period_ms_min *
		(vss->hw.rate_min / MSEC_PER_SEC);

	/*
	 * We must ensure that the maximum period size is enough to store
	 * pcm_period_ms_max ms for the combination (Cmax, Smax, Rmax).
	 */
	vss->hw.period_bytes_max =
		sample_max * vss->hw.channels_max * pcm_period_ms_max *
		(vss->hw.rate_max / MSEC_PER_SEC);

	return 0;
}

/**
 * virtsnd_pcm_find() - Find the PCM device for the specified node ID.
 * @snd: VirtIO sound device.
 * @nid: Function node ID.
 *
 * Context: Any context.
 * Return: a pointer to the PCM device or ERR_PTR(-ENOENT).
 */
struct virtio_pcm *virtsnd_pcm_find(struct virtio_snd *snd, u32 nid)
{
	struct virtio_pcm *vpcm;

	list_for_each_entry(vpcm, &snd->pcm_list, list)
		if (vpcm->nid == nid)
			return vpcm;

	return ERR_PTR(-ENOENT);
}

/**
 * virtsnd_pcm_find_or_create() - Find or create the PCM device for the
 *                                specified node ID.
 * @snd: VirtIO sound device.
 * @nid: Function node ID.
 *
 * Context: Any context that permits to sleep.
 * Return: a pointer to the PCM device or ERR_PTR(-errno).
 */
struct virtio_pcm *virtsnd_pcm_find_or_create(struct virtio_snd *snd, u32 nid)
{
	struct virtio_device *vdev = snd->vdev;
	struct virtio_pcm *vpcm;

	vpcm = virtsnd_pcm_find(snd, nid);
	if (!IS_ERR(vpcm))
		return vpcm;

	vpcm = devm_kzalloc(&vdev->dev, sizeof(*vpcm), GFP_KERNEL);
	if (!vpcm)
		return ERR_PTR(-ENOMEM);

	vpcm->nid = nid;
	list_add_tail(&vpcm->list, &snd->pcm_list);

	return vpcm;
}

/**
 * virtsnd_pcm_validate() - Validate if the device can be started.
 * @vdev: VirtIO parent device.
 *
 * Context: Any context.
 * Return: 0 on success, -EINVAL on failure.
 */
int virtsnd_pcm_validate(struct virtio_device *vdev)
{
	if (pcm_periods_min < 2 || pcm_periods_min > pcm_periods_max) {
		dev_info(&vdev->dev,
			"invalid range [%u %u] of the number of PCM periods\n",
			pcm_periods_min, pcm_periods_max);
		return -EINVAL;
	}

	if (!pcm_period_ms_min || pcm_period_ms_min > pcm_period_ms_max) {
		dev_info(&vdev->dev,
			"invalid range [%u %u] of the size of the PCM period\n",
			pcm_period_ms_min, pcm_period_ms_max);
		return -EINVAL;
	}

	if (pcm_buffer_ms < pcm_periods_min * pcm_period_ms_min) {
		dev_info(&vdev->dev,
			"pcm_buffer_ms(=%u) value cannot be < %u ms\n",
			pcm_buffer_ms, pcm_periods_min * pcm_period_ms_min);
		return -EINVAL;
	}

	if (pcm_period_ms_max > pcm_buffer_ms / 2) {
		dev_info(&vdev->dev,
			"pcm_period_ms_max(=%u) value cannot be > %u ms\n",
			pcm_period_ms_max, pcm_buffer_ms / 2);
		return -EINVAL;
	}

	return 0;
}

#if !defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
/**
 * virtsnd_pcm_period_elapsed() - Kernel work function to handle the elapsed
 *                                period state.
 * @work: Elapsed period work.
 *
 * The main purpose of this function is to call snd_pcm_period_elapsed() in
 * a process context, not in an interrupt context. This is necessary because PCM
 * devices operate in non-atomic mode.
 *
 * Context: Process context.
 */
static void virtsnd_pcm_period_elapsed(struct work_struct *work)
{
	struct virtio_pcm_substream *vss =
		container_of(work, struct virtio_pcm_substream, elapsed_period);

	snd_pcm_period_elapsed(vss->substream);
}
#endif

/**
 * virtsnd_pcm_parse_cfg() - Parse the stream configuration.
 * @snd: VirtIO sound device.
 *
 * This function is called during initial device initialization.
 *
 * Context: Any context that permits to sleep.
 * Return: 0 on success, -errno on failure.
 */
int virtsnd_pcm_parse_cfg(struct virtio_snd *snd)
{
	struct virtio_device *vdev = snd->vdev;
	struct virtio_snd_pcm_info *info;
	u32 i;
	int rc;

	virtio_cread_le(vdev, struct virtio_snd_config, streams,
			&snd->nsubstreams);
	if (!snd->nsubstreams)
		return 0;

	snd->substreams = devm_kcalloc(&vdev->dev, snd->nsubstreams,
					   sizeof(*snd->substreams), GFP_KERNEL);
	if (!snd->substreams)
		return -ENOMEM;

	info = kcalloc(snd->nsubstreams, sizeof(*info), GFP_KERNEL);
	if (!info)
		return -ENOMEM;

	rc = virtsnd_ctl_query_info(snd, VIRTIO_SND_R_PCM_INFO, 0,
					snd->nsubstreams, sizeof(*info), info);
	if (rc)
		goto on_exit;

	for (i = 0; i < snd->nsubstreams; ++i) {
		struct virtio_pcm_substream *vss = &snd->substreams[i];
		struct virtio_pcm *vpcm;

		vss->snd = snd;
		vss->sid = i;
#if !defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
		INIT_WORK(&vss->elapsed_period, virtsnd_pcm_period_elapsed);
#endif
		init_waitqueue_head(&vss->msg_empty);
		spin_lock_init(&vss->lock);

		rc = virtsnd_pcm_build_hw(vss, &info[i]);
		if (rc)
			goto on_exit;

		vss->nid = le32_to_cpu(info[i].hdr.hda_fn_nid);

		vpcm = virtsnd_pcm_find_or_create(snd, vss->nid);
		if (IS_ERR(vpcm)) {
			rc = PTR_ERR(vpcm);
			goto on_exit;
		}

		switch (info[i].direction) {
		case VIRTIO_SND_D_OUTPUT:
			vss->direction = SNDRV_PCM_STREAM_PLAYBACK;
			break;
		case VIRTIO_SND_D_INPUT:
			vss->direction = SNDRV_PCM_STREAM_CAPTURE;
			break;
		default:
			dev_info(&vdev->dev, "SID %u: unknown direction (%u)\n",
				vss->sid, info[i].direction);
			rc = -EINVAL;
			goto on_exit;
		}

		vpcm->streams[vss->direction].nsubstreams++;
	}

on_exit:
	kfree(info);

	return rc;
}

#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
static const struct mtk_audio_sram_ops virtio_sram_ops = {
	.set_sram_mode = virtio_set_sram_mode,
};

#if !IS_ENABLED(CONFIG_SND_VIRTIO_VAFE_USE_TIMER)
uint64_t afe_intr_cnt[MT6995_MEMIF_NUM] = {0};
static irqreturn_t virtio_snd_irq_handler(int irq_id, void *dev)
{
	struct virtio_snd *snd = dev;
	struct virtio_pcm *vpcm;
	struct virtio_pcm_stream *vs;
	struct virtio_pcm_substream *vss;
	struct mtk_base_afe_irq *irq;
	unsigned int status;
	unsigned int status_mcu;
	int i;
	struct arm_smccc_res res;
	struct mtk_base_afe *afe;
#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
	int taskid;
#endif
	uint64_t start_time = 0;
	uint64_t end_time = 0;
#if IS_ENABLED(CONFIG_HYPER_VM_UOS)
	unsigned long r7 = SMC_HYP_SECURE_ID << 16;
#endif
	start_time = get_time_ns();
#if IS_ENABLED(CONFIG_HYPER_VM_UOS)
	arm_smccc_smc(SMC_SC_NBL_VHM_REQ, 0x90000000, HWIRQ, 0, 0, 0, 0, r7, &res);
#endif
	//pr_info("%s() res.a0=%lu, res.a1=%lu, res.a2==%lu clear status -1-\n", __func__, res.a0, res.a1, res.a2);

	afe = dev;

	status = res.a0;//regmap_read(afe->regmap, AFE_IRQ_MCU_STATUS, &status);
	/* only care IRQ which is sent to MCU */
	status_mcu = status /*& mcu_en*/ & AFE_IRQ_STATUS_BITS;

	if (IS_ERR(snd)) {
		pr_info("%s() snd is NULL\n", __func__);
		goto err_irq;
	}
	for (i = 0; i < snd->nsubstreams; ++i) {

		vss = &snd->substreams[i];
		if (IS_ERR(vss)) {
			pr_info("%s() vss is NULL for substream\n", __func__);
			goto err_irq;
		}
#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
		taskid = get_taskid_by_nid(vss->nid);
		if (taskid != -1)
			continue;
#endif

		vpcm = virtsnd_pcm_find(snd, vss->nid);
		if (IS_ERR(vpcm))
			goto err_irq;

		vs = &vpcm->streams[vss->direction];
		if (!vs->nsubstreams)
			continue;

		if (vpcm->irq_usage < 0)
			continue;

		irq = &snd->irqs[vpcm->irq_usage];
		if (IS_ERR(irq->irq_data)) {
			pr_info("%s() irq->irq_data is NULL\n", __func__);
			continue;
		}

		if (status_mcu & (1 << irq->irq_data->id)) {
			if (vss->xfer_enabled) {
				snd_pcm_period_elapsed(vss->substream);
				end_time = get_time_ns();
				if(is_memif_node(vss->nid)) {
					afe_intr_cnt[vss->nid]++;
					virtsnd_mbrain_write_noise_data(1, vss->nid, VIRTSND_IRQ_HANDLER,
						start_time, end_time, afe_intr_cnt[vss->nid]);
				}
			}
		}
	}

err_irq:
	/* clear irq */

#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
	//arm_smccc_smc(SMC_SC_NBL_VHM_REQ, 0x90000001, HWIRQ, AFE_IRQ_STATUS_BITS, res.a1, res.a2, 0,
		//r7, &res);
#else
	for (i = 0; i < MT6995_IRQ_NUM; ++i) {
		if (i == MT6995_IRQ_31) {
			if (cus_status_mcu & (0x1)) {
				arm_smccc_smc(SMC_SC_NBL_VHM_REQ, 0x90000001, HWIRQ,
						AFE_CUSTOM_IRQ_MCU_STATUS, res.a1, res.a2, 0,
						r7, &res);
			}
		} else {
			if (status_mcu & (0x1 << i)) {
				arm_smccc_smc(SMC_SC_NBL_VHM_REQ, 0x90000001, HWIRQ,
						AFE_CUSTOM_IRQ_MCU_STATUS, res.a1, res.a2, 0,
						r7, &res);
			}
		}
	}
#endif
	return IRQ_HANDLED;
}
#endif

static const struct regmap_config virtsnd_afe_regmap_config = {
	.reg_bits = 32,
	.reg_stride = 4,
	.val_bits = 32,

	.max_register = AFE_MAX_REGISTER,
	.num_reg_defaults_raw = AFE_MAX_REGISTER,

	.cache_type = REGCACHE_FLAT,
};

static unsigned int virtsnd_mtk_general_rate_transform(struct device *dev,
					   unsigned int rate)
{
	switch (rate) {
	case 8000:
		return MTK_AFE_RATE_8K;
	case 11025:
		return MTK_AFE_RATE_11K;
	case 12000:
		return MTK_AFE_RATE_12K;
	case 16000:
		return MTK_AFE_RATE_16K;
	case 22050:
		return MTK_AFE_RATE_22K;
	case 24000:
		return MTK_AFE_RATE_24K;
	case 32000:
		return MTK_AFE_RATE_32K;
	case 44100:
		return MTK_AFE_RATE_44K;
	case 48000:
		return MTK_AFE_RATE_48K;
	case 88200:
		return MTK_AFE_RATE_88K;
	case 96000:
		return MTK_AFE_RATE_96K;
	case 176400:
		return MTK_AFE_RATE_176K;
	case 192000:
		return MTK_AFE_RATE_192K;
	case 260000:
		return MTK_AFE_RATE_260K;
	case 352800:
		return MTK_AFE_RATE_352K;
	case 384000:
		return MTK_AFE_RATE_384K;
	default:
		dev_info(dev, "%s(), rate %u invalid, use %d!!!\n",
			 __func__,
			 rate, MTK_AFE_RATE_48K);
		return MTK_AFE_RATE_48K;
	}
}

static int virtsnd_irq_fs(struct snd_pcm_substream *substream, unsigned int rate)
{
	struct virtio_pcm_substream *vss = snd_pcm_substream_chip(substream);
	struct virtio_snd *snd = vss->snd;

	return virtsnd_mtk_general_rate_transform(&snd->vdev->dev, rate);
}

#endif

#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
static unsigned long long get_cntpct(void)
{
	unsigned long long cval;

	asm volatile("mrs %0, cntpct_el0" : "=r" (cval));
	return cval;
}
uint64_t get_ptr_cnt[TASK_SCENE_SIZE] = {0};

snd_pcm_uframes_t
guest_get_pcm_pointer(struct snd_pcm_substream *substream)
{
	struct virtio_pcm_substream *vss = snd_pcm_substream_chip(substream);
	int task_id = get_taskid_by_nid(vss->nid);
	snd_pcm_uframes_t hw_ptr = 0;
	unsigned long long cntpct_b, cntpct_e;

	cntpct_b = get_cntpct();

	if (task_id < 0) {
		pr_info("task_id=%d is invalid!\n", task_id);
		return -EINVAL;
	}
	hw_ptr = virtio_adsp_get_pointer(task_id);

	cntpct_e = get_cntpct();
	if (task_id > 0 && task_id < TASK_SCENE_SIZE) {
		get_ptr_cnt[task_id]++;
#if IS_ENABLED(CONFIG_MTK_VIRTSND_DEBUG_SUPPORT)
		//trace_printk("[VADSP] %s() app_ptr:%lu, hw_ptr:%lu, hw_ptr_base:%lu, buffer_size:%lu get_ptr:%lu,\n",
			//__func__, substream->runtime->control->appl_ptr,
			//substream->runtime->status->hw_ptr, substream->runtime->hw_ptr_base,
			//substream->runtime->buffer_size, hw_ptr);
		//trace_printk("ptr_cnt:%llu cntpct_b:%llu, cntpct_diff:%llu\n",
			//get_ptr_cnt[task_id], cntpct_b, cntpct_e - cntpct_b);
#endif
	}
	return hw_ptr;
}

int32_t guest_copy_pcm_dl(uint64_t task_id, uint64_t phy_addr, uint64_t copy_size)
{
	return virtio_adsp_copy_pcm_dl(task_id, phy_addr, copy_size);
}

int32_t guest_copy_pcm_ul(uint64_t task_id, uint64_t phy_addr, uint64_t copy_size)
{
	return virtio_adsp_copy_pcm_ul(task_id, phy_addr, copy_size);
}


int32_t guest_pcm_trigger(uint64_t type, uint64_t task_id, uint64_t cmd)
{
	return virtio_adsp_pcm_trigger(type, task_id, cmd);
}
#endif

#ifdef CONFIG_DEBUG_FS
/* debugfs ops */
static int virtsnd_mtk_debugfs_open(struct inode *inode, struct file *file)
{
	file->private_data = inode->i_private;
	return 0;
}

static ssize_t virtsnd_mtk_debugfs_read(struct file *file, char __user *buf,
				   size_t count, loff_t *pos)
{
	struct virtio_snd *snd = file->private_data;
	const int size = 32768;
	char *buffer = NULL; /* for reduce kernel stack */
	int n = 0;
	int ret = 0;
	unsigned int value = 0;

	buffer = kmalloc(size, GFP_KERNEL);
	if (!buffer)
		return -ENOMEM;

	virtsnd_read_reg(snd->res.start + AUDIO_TOP_CON0, &value);
	n += scnprintf(buffer + n, size - n,
			   "AUDIO_TOP_CON0 = 0x%x\n", value);
	virtsnd_read_reg(snd->res.start + AUDIO_TOP_CON1, &value);
	n += scnprintf(buffer + n, size - n,
			   "AUDIO_TOP_CON1 = 0x%x\n", value);
	virtsnd_read_reg(snd->res.start + AUDIO_TOP_CON2, &value);
	n += scnprintf(buffer + n, size - n,
			   "AUDIO_TOP_CON2 = 0x%x\n", value);
	ret = simple_read_from_buffer(buf, count, pos, buffer, n);
	kfree(buffer);
	return ret;
}

static const struct file_operations virtsnd_mtk_debugfs_ops = {
	.open = virtsnd_mtk_debugfs_open,
	.read = virtsnd_mtk_debugfs_read,
};
#endif

static char *nid_to_pcm_name[MAX_NID] = {
	[DL0] = "DL0",
	[DL1] = "DL1",
	[DL2] = "DL2",
	[DL3] = "DL3",
	[DL4] = "DL4",
	[DL5] = "DL5",
	[DL6] = "DL6",
	[DL7] = "DL7",
	[DL8] = "DL8",
	[DL44] = "DL44",
	[DL45] = "DL45",
	[DL46] = "DL46",
	[DLM1] = "DLM1",
	[DLM2] = "DLM2",
	[UL0] = "UL0",
	[UL1] = "UL1",
	[UL2] = "UL2",
	[UL3] = "UL3",
	[UL4] = "UL4",
	[UL5] = "UL5",
	[UL6] = "UL6",
	[UL7] = "UL7",
	[UL8] = "UL8",
	[UL9] = "UL9",
	[UL10] = "UL10",
	[UL37] = "UL37",
	[UL38] = "UL38",
	[ULCM0] = "ULCM0",
	[ULCM1] = "ULCM1",
	[ULCM2] = "ULCM2",
	[HOSTLESS_LPBK_NID] = "Hostless_LPBK",
	[HOSTLESS_FM_NID] = "Hostless_FM",
	[HOSTLESS_SPEECH_NID] = "Hostless_Speech",
	[HOSTLESS_BT_NID] = "Hostless_BT",
	[HOSTLESS_SPH_ECHO_REF_NID] = "Hostless_Sph_Echo_Ref",
	[HOSTLESS_SPK_INIT_NID] = "Hostless_Spk_Init",
	[HOSTLESS_ADDA_DL_I2S_OUT_NID] = "Hostless_ADDA_DL_I2S_OUT",
	[HOSTLESS_SRC_1_NID] = "Hostless_SRC_1",
	[HOSTLESS_SRC_3_NID] = "Hostless_SRC_3",
	[HOSTLESS_HW_SRC_1_OUT_NID] = "Hostless_HW_SRC_1_OUT",
	[HOSTLESS_HW_SRC_1_IN_NID] = "Hostless_HW_SRC_1_IN",
	[HOSTLESS_HW_SRC_2_OUT_NID] = "Hostless_HW_SRC_2_OUT",
	[HOSTLESS_HW_SRC_2_IN_NID] = "Hostless_HW_SRC_2_IN",
	[HOSTLESS_HW_SRC_3_OUT_NID] "Hostless_HW_SRC_3_OUT",
	[HOSTLESS_HW_SRC_3_IN_NID] = "Hostless_HW_SRC_3_IN",
	[HOSTLESS_SRC_BARGEIN_NID] = "Hostless_SRC_Bargein",
	[HOSTLESS_HW_GAIN_AAUDIO_NID ] = "Hostless_HW_Gain_AAudio",
	[HOSTLESS_SRC_AAUDIO_NID] = "Hostless_SRC_AAudio",
	[DSP_VOIP_NID] = "DSP_Playback_Voip",
	[DSP_PRIMARY_NID] = "DSP_Playback_Primary",
	[DSP_DEEPBUFFER_NID] = "DSP_Playback_DeepBuf",
	[DSP_PLAYBACK_FAST_NID] = "DSP_Playback_Fast",
	[DSP_PLAYBACK_SPATIAL_NID] = "DSP_Playback_Spatializer",
	[DSP_PLAYBACK_DYNAMIC_NID] = "DSP_Playback_Dynamic",
	[DSP_PLAYBACK_PLAYBACK_NID] = "DSP_Playback_Playback",
	[DSP_CAPTURE_UL1_NID] = "DSP_Capture_Ul1",
	[DSP_CAPTURE_KTV_NID] = "DSP_Capture_Ktv",
	[DSP_CAPTURE_RAW_NID] = "DSP_Capture_Raw",
	[DSP_PLAYBACK_FM_ADSP_NID] = "DSP_Playback_Fm_Adsp",
	[DSP_CAPTURE_PROCESS_NID] = "DSP_Capture_Process",
	[DSP_PLAYBACK_ECHOREF_NID] = "DSP_Playback_Echoref",
	[DSP_PLAYBACK_MDDL_NID] = "DSP_Capture_MDDL",
	[DSP_PLAYBACK_MDUL_NID] = "DSP_Playback_MDUL",
	[DSP_PLAYBACK_HFP_CLIENT_RX_NID] = "DSP_Playback_HFP_CLIENT_RX",
	[DSP_PLAYBACK_HFP_CLIENT_TX_NID] = "DSP_Playback_HFP_CLIENT_TX",
	[DSP_PLAYBACK_ANC_NID] = "DSP_Playback_ANC",
	[DSP_PLAYBACK_EXTSTREAM1_NID] = "DSP_Playback_EXTSTREAM1",
	[DSP_PLAYBACK_EXTSTREAM2_NID] = "DSP_Playback_EXTSTREAM2",
	[DSP_PLAYBACK_SUB_PLAYBACK_NID] = "DSP_Playback_Sub_Playback",
	[DSP_PLAYBACK_PLAYBACK0_NID] = "DSP_Playback_Playback0",
	[DSP_PLAYBACK_PLAYBACK1_NID] = "DSP_Playback_Playback1",
	[DSP_PLAYBACK_PLAYBACK2_NID] = "DSP_Playback_Playback2",
	[DSP_PLAYBACK_PLAYBACK3_NID] = "DSP_Playback_Playback3",
	[DSP_PLAYBACK_PLAYBACK4_NID] = "DSP_Playback_Playback4",
	[DSP_PLAYBACK_PLAYBACK5_NID] = "DSP_Playback_Playback5",
	[DSP_PLAYBACK_PLAYBACK6_NID] = "DSP_Playback_Playback6",
	[DSP_PLAYBACK_PLAYBACK7_NID] = "DSP_Playback_Playback7",
	[DSP_PLAYBACK_PLAYBACK8_NID] = "DSP_Playback_Playback8",
	[DSP_PLAYBACK_PLAYBACK9_NID] = "DSP_Playback_Playback9",
	[DSP_PLAYBACK_PLAYBACK10_NID] = "DSP_Playback_Playback10",
	[DSP_PLAYBACK_PLAYBACK11_NID] = "DSP_Playback_Playback11",
	[DSP_PLAYBACK_PLAYBACK12_NID] = "DSP_Playback_Playback12",
	[DSP_PLAYBACK_PLAYBACK13_NID] = "DSP_Playback_Playback13",
	[DSP_PLAYBACK_PLAYBACK14_NID] = "DSP_Playback_Playback14",
	[DSP_PLAYBACK_PLAYBACK15_NID] = "DSP_Playback_Playback15",
	[BTCVSD_NID] = "BTCVSD",
};

bool is_memif_node(u32 pcm_id)
{
	const char *pcm_name;

	if (pcm_id < 0 || pcm_id >= MT6995_MEMIF_NUM)
		return false;

	pcm_name = nid_to_pcm_name[pcm_id];
	if (!pcm_name)
		return false;

	if (!strncmp(pcm_name, "DL", 2) ||
		!strncmp(pcm_name, "UL", 2))
		return true;

	return false;
}

bool is_hostless_node(u32 pcm_id)
{
	const char *pcm_name;

	if (pcm_id < 0 || pcm_id >= MAX_NID)
		return false;

	pcm_name = nid_to_pcm_name[pcm_id];
	if (!pcm_name)
		return false;

	if (!strncmp(pcm_name, "Hostless", 8))
		return true;

	return false;
}

bool is_dsp_node(u32 pcm_id)
{
	const char *pcm_name;

	if (pcm_id < 0 || pcm_id >= MAX_NID)
		return false;

	pcm_name = nid_to_pcm_name[pcm_id];
	if (!pcm_name)
		return false;

	if (!strncmp(pcm_name, "DSP", 3))
		return true;

	return false;
}

bool is_btsvsd_node(u32 pcm_id)
{
	const char *pcm_name;

	if (pcm_id < 0 || pcm_id >= MAX_NID)
		return false;

	pcm_name = nid_to_pcm_name[pcm_id];
	if (!pcm_name)
		return false;

	if (!strncmp(pcm_name, "BTCVSD", 6))
		return true;

	return false;
}

int is_adsp_memif(int direction, int pcm_id)
{
	int afe_daiid = -1;

	if (vadsp_get_runtime_enable() && is_memif_node(pcm_id))
		afe_daiid = nid_to_afe_dai_id[pcm_id];
	else
		return 0;
	return vadsp_get_taskid_by_afe_daiid(afe_daiid) >= 0;
}

/**
 * virtsnd_pcm_build_devs() - Build ALSA PCM devices.
 * @snd: VirtIO sound device.
 *
 * Context: Any context that permits to sleep.
 * Return: 0 on success, -errno on failure.
 */
int virtsnd_pcm_build_devs(struct virtio_snd *snd)
{
	struct virtio_device *vdev = snd->vdev;
	struct virtio_pcm *vpcm;
	u32 i;
	int rc;
	struct platform_device *pdev;
	int virq;
#if !IS_ENABLED(CONFIG_SND_VIRTIO_VAFE_USE_TIMER)
	cpumask_t mask;
#endif
#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
	char pcm_name[80] = "\0";
	// struct resource res;
	//struct regmap *regmap;
	//void __iomem *base_addr;
	//struct irq_domain *domain;
	struct device_node *np = of_find_node_by_name(NULL, "sound");

	if (np == NULL){
		dev_info(&vdev->dev, "afe node not found!\n");
		return -EINVAL;
	}

	pdev = of_find_device_by_node(np);

	/* init irq */
	snd->irqs_size = MT6995_IRQ_NUM;
	snd->irqs = devm_kcalloc(&vdev->dev, snd->irqs_size, sizeof(*snd->irqs),
				 GFP_KERNEL);

	if (!snd->irqs)
		return -ENOMEM;

	for (i = 0; i < snd->irqs_size; i++)
		snd->irqs[i].irq_data = &irq_data[i];

	snd->irq_fs = virtsnd_irq_fs;

	virq = platform_get_irq(pdev, 0);

	if (of_address_to_resource(np, 0, &(snd->res))){
		dev_info(&vdev->dev, "of address to resource failed!\n");
		rc = ENOMEM;
		return rc;
	}

#if !IS_ENABLED(CONFIG_SND_VIRTIO_VAFE_USE_TIMER)
	rc = request_threaded_irq(virq, NULL, virtio_snd_irq_handler,
					  IRQF_ONESHOT,
					  dev_name(&vdev->dev), (void *)snd);
	if (rc < 0) {
		dev_info(&vdev->dev, "failed to request_irq:%d\n", rc);
		return -EINVAL;
	}

	//change Android bottom half to CPU core3 to avoid conflict with YOCTO
	cpumask_clear(&mask);
	cpumask_set_cpu(3, &mask);
	irq_set_affinity_hint(virq, &mask);
#endif

#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
	virtio_register_adsp_event_cb(vadsp_event_handler, (void *)snd);
	create_elapse_task((void *)snd);
	virtio_register_adsp_ipi_cb(virt_ipi_dma_msg_write);
	virtio_register_adsp_virtdsp_cb(send_adsp_recovery_event_to_hal);
	virtio_register_adsp_mbrain_cb(virtsnd_mbrain_write_noise_data);
#endif

	rc = virtsnd_kctl_find_by_name(snd, "use_dram_only", &snd->remote_use_dram_only_ctl);
	if (rc) {
		dev_info(&vdev->dev,
				"use_dram_only kctl not found in virtio-end backend: %d\n", rc);
		return rc;
	}

	rc = virtsnd_kctl_find_by_name(snd, "sram_mode", &snd->remote_sram_mode_ctl);
	if (rc) {
		dev_info(&vdev->dev,
				"sram_mode kctl not found in virtio-end backend: %d\n", rc);
		return rc;
	}

	rc = virtsnd_kctl_find_by_name(snd, "passthrough_shm", &snd->remote_passthrough_shm_ctl);
	if (rc) {
		dev_info(&vdev->dev,
				"passthrough_shm kctl not found in virtio-end backend: %d\n",
				rc);
		return rc;
	}
#endif

	list_for_each_entry(vpcm, &snd->pcm_list, list) {
		unsigned int npbs =
			vpcm->streams[SNDRV_PCM_STREAM_PLAYBACK].nsubstreams;
		unsigned int ncps =
			vpcm->streams[SNDRV_PCM_STREAM_CAPTURE].nsubstreams;

		if (!npbs && !ncps)
			continue;

#if !defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
		rc = snd_pcm_new(snd->card, VIRTIO_SND_CARD_DRIVER, vpcm->nid,
				 npbs, ncps, &vpcm->pcm);
#else
#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
		if (vpcm->nid < MAX_NID
				&& nid_to_pcm_name[vpcm->nid]) {
			size_t len = strlen(nid_to_pcm_name[vpcm->nid]);
			size_t size = sizeof(pcm_name) - 1;

			dev_info(&vdev->dev,
					"[VADSP] %s() nid: %d, pcm name:%s\n", __func__, vpcm->nid,
					nid_to_pcm_name[vpcm->nid] != NULL ? nid_to_pcm_name[vpcm->nid]
					: "null");

			if (len > size)
				len = size;
			memcpy(pcm_name, nid_to_pcm_name[vpcm->nid], len);
			pcm_name[len] = '\0';
		} else
			snprintf(pcm_name, sizeof(pcm_name),
				VIRTIO_SND_CARD_DRIVER);
#else
		if (ncps == 1 && npbs == 0) {
			int cpsIndex = 0;

			if (vpcm->nid >= 10)
				cpsIndex = vpcm->nid - 10;
			snprintf(pcm_name, sizeof(pcm_name),
				"Capture_%u", ++cpsIndex);
		} else if (ncps == 0 && npbs == 1) {
			if (vpcm->nid == 21) {
				snprintf(pcm_name, sizeof(pcm_name),
					"Playback_%s", "HDMI");
			} else
				snprintf(pcm_name, sizeof(pcm_name),
					"Playback_%u", vpcm->nid);
		} else {
			snprintf(pcm_name, sizeof(pcm_name),
				VIRTIO_SND_CARD_DRIVER);
		}
#endif // CONFIG_MTK_VIRT_ADSP
		rc = snd_pcm_new(snd->card, pcm_name, vpcm->nid,
				 npbs, ncps, &vpcm->pcm);
#endif // CONFIG_SND_VIRTIO_MTK_PASSTHROUGH
		if (rc) {
			dev_info(&vdev->dev, "snd_pcm_new[%u] failed: %d\n",
				vpcm->nid, rc);
			return rc;
		}

		vpcm->pcm->info_flags = 0;
		vpcm->pcm->dev_class = SNDRV_PCM_CLASS_GENERIC;
		vpcm->pcm->dev_subclass = SNDRV_PCM_SUBCLASS_GENERIC_MIX;
#if !defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
		snprintf(vpcm->pcm->name, sizeof(vpcm->pcm->name),
			 VIRTIO_SND_PCM_NAME " %u", vpcm->pcm->device);
#endif
		vpcm->pcm->private_data = vpcm;
		vpcm->pcm->nonatomic = true;

		for (i = 0; i < ARRAY_SIZE(vpcm->streams); ++i) {
			struct virtio_pcm_stream *stream = &vpcm->streams[i];

			if (!stream->nsubstreams)
				continue;

			stream->substreams =
				devm_kcalloc(&vdev->dev, stream->nsubstreams,
						 sizeof(*stream->substreams),
						 GFP_KERNEL);
			if (!stream->substreams)
				return -ENOMEM;

			stream->nsubstreams = 0;
		}
	}

	for (i = 0; i < snd->nsubstreams; ++i) {
		struct virtio_pcm_stream *vs;
		struct virtio_pcm_substream *vss = &snd->substreams[i];
		int memif_nid_num = sizeof(nid_to_mt6995_memifid) / sizeof(struct virtsnd_nid_to_memifid_mapping);

		vpcm = virtsnd_pcm_find(snd, vss->nid);
		if (IS_ERR(vpcm))
			return PTR_ERR(vpcm);

#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
		/*memif case*/
		if (vss->nid < memif_nid_num) {
			vpcm->data = &memif_data[nid_to_mt6995_memifid[vss->nid].id];
			vpcm->irq_usage = memif_irq_usage[nid_to_mt6995_memifid[vss->nid].id];
			vpcm->const_irq = 1;
		} else {
			/*adsp case or hostless case*/
			vpcm->data = NULL;
			vpcm->irq_usage = -1;
			vpcm->const_irq = 0;
		}
#else
		if (vss->nid < 0 || vss->nid >= memif_nid_num) {
			dev_info(&vdev->dev, "%s() invalid nid: %u\n", __func__, vss->nid);
			vpcm->data = NULL;
			vpcm->irq_usage = -1;
			vpcm->const_irq = 0;
			continue;
		}
		vpcm->data = &memif_data[nid_to_mt6995_memifid[vss->nid].id];
		vpcm->irq_usage = memif_irq_usage[nid_to_mt6995_memifid[vss->nid].id];
		vpcm->const_irq = 1;
#endif
#endif
		vs = &vpcm->streams[vss->direction];
		vs->substreams[vs->nsubstreams++] = vss;
	}

	list_for_each_entry(vpcm, &snd->pcm_list, list) {

		for (i = 0; i < ARRAY_SIZE(vpcm->streams); ++i) {
			struct virtio_pcm_stream *vs = &vpcm->streams[i];
			struct snd_pcm_str *ks = &vpcm->pcm->streams[i];
			struct snd_pcm_substream *kss;

			if (!vs->nsubstreams)
				continue;

			for (kss = ks->substream; kss; kss = kss->next)
				vs->substreams[kss->number]->substream = kss;

			snd_pcm_set_ops(vpcm->pcm, i, &virtsnd_pcm_ops);
		}
#if !defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
		snd_pcm_set_managed_buffer_all(vpcm->pcm,
				SNDRV_DMA_TYPE_DEV, NULL,
						   0, 0);
#endif
	}

#ifdef CONFIG_DEBUG_FS
	/* debugfs */
	snd->debugfs = debugfs_create_file("mtksocaudio",
					   S_IFREG | 0444, NULL,
					   snd, &virtsnd_mtk_debugfs_ops);
#endif

	return 0;
}

/**
 * virtsnd_pcm_event() - Handle the PCM device event notification.
 * @snd: VirtIO sound device.
 * @event: VirtIO sound event.
 *
 * Context: Interrupt context.
 */
void virtsnd_pcm_event(struct virtio_snd *snd, struct virtio_snd_event *event)
{
	struct virtio_pcm_substream *vss;
	u32 sid = le32_to_cpu(event->data);

	if (sid >= snd->nsubstreams)
		return;

	vss = &snd->substreams[sid];

	switch (le32_to_cpu(event->hdr.code)) {
	case VIRTIO_SND_EVT_PCM_PERIOD_ELAPSED:
		/* TODO: deal with shmem elapsed period */
		break;
	case VIRTIO_SND_EVT_PCM_XRUN:
		spin_lock(&vss->lock);
		if (vss->xfer_enabled)
			vss->xfer_xrun = true;
		spin_unlock(&vss->lock);
		break;
	}
}
