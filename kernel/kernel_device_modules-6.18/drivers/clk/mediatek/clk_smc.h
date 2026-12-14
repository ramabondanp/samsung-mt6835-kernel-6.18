/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2018 MediaTek Inc.
 * Author: Qiqi Wang <qiqi.wang@mediatek.com>
 */

#ifndef _CLK_SMC_H_
#define _CLK_SMC_H_

enum {
	ANDROID_VM = 0,
	TBOX_VM,
	SOS_VM,
	ATF_VM,
	VM_COUNT,
};

#define VM_ID(cmd) ((cmd >> 24) & 0x7)
#define CLK_TYPE(cmd) ((cmd >> 21) & 0x7)
#define CLK_OPC(cmd) (cmd & 0x7)
#define CLK_CID(cmd) ((cmd >> 3) & 0x3FFFF)

/* clk smc cmd define */
#define PVD_ID_SHIFT			9
#define CLK_ID(pvd, idx)		(((pvd) << PVD_ID_SHIFT) | (idx)) /* add pvd_id */

#define CLK_SMC_CMD(vm_id, type, clk_id, opc)  (((uint64_t)vm_id << 24) \
			| ((uint64_t)type << 21) | ((uint64_t)clk_id << 3) | ((uint64_t)opc))

#define    ETIMEOUT       60              /* Operation timed out */
#define  MTK_KERNEL_OP_CLOCK_CTRL     0x1000

enum clk_smc_op_type {
	CLK_EN = 0,
	CLK_DIS = 1,
	CLK_PREPARE = 2,
	CLK_UNPREPARE = 3,
	SCPSYS_EN = 4,
	SCPSYS_DIS = 5,
	INFRA_HYP_ON = 6,
	INFRA_HYP_OFF = 7,
};

enum clk_cmd_type {
	CLK_OPS = 1,
	SCPSYS_OPS = 2,
};

#if IS_ENABLED(CONFIG_HYPER_VM_UOS)
#define VM_NUM ANDROID_VM
#else
#if IS_ENABLED(CONFIG_HYPER_SOS)
#define VM_NUM SOS_VM
#else
#define VM_NUM TBOX_VM
#endif /* CONFIG_HYPER_SOS */
#endif /* CONFIG_HYPER_VM_UOS */

#endif /* __CLK_SMC_H */
