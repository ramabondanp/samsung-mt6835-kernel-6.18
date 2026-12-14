/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <asm/kvm_pkvm_module.h>

#define PFX "[pkvm_isp] "

void kvm_nvhe_sym(isp_hyp_kbuf_to_sec)(struct user_pt_regs *regs);
void kvm_nvhe_sym(isp_hyp_sethsfcam)(struct user_pt_regs *regs);
void kvm_nvhe_sym(isp_hyp_sethsfcamsv)(struct user_pt_regs *regs);
void kvm_nvhe_sym(isp_hyp_streamon)(struct user_pt_regs *regs);
void kvm_nvhe_sym(isp_hyp_slc_config)(struct user_pt_regs *regs);
int kvm_nvhe_sym(isp_hyp_uninit)(const struct pkvm_module_ops *ops);
int kvm_nvhe_sym(isp_hyp_init)(const struct pkvm_module_ops *ops);

int kvm_nvhe_sym(get_chk_va)(void);
