/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2024 MediaTek Inc.
 */

#ifndef __ARM64_KVM_NVHE_PKVM_CTRL_H__
#define __ARM64_KVM_NVHE_PKVM_CTRL_H__

#include <asm/kvm_pkvm_module.h>
#include <linux/arm-smccc.h>
#include <linux/soc/mediatek/mtk_sip_svc.h>

enum pkvm_control_ops {
	PKVM_HYP_PUTS = 0,
};

void pkvm_print_tfa_char(const char ch);
int pkvm_mgmt_hyp_init(const struct pkvm_module_ops *ops);
enum pkvm_smc_handler_ret tz_guest_smc_handler(struct arm_smccc_1_2_regs *args,
		struct arm_smccc_1_2_regs *res, pkvm_handle_t handle);

#endif
