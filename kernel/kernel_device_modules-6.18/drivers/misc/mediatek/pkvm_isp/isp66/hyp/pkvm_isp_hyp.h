/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <asm/kvm_pkvm_module.h>
#include "isp_hyp_def.h"
#include <mod_debug.h>

#define PFX "[pkvm_isp] "
#define CALL_FROM_OPS(fn, ...) pkvm_isp_ops->fn(__VA_ARGS__)

#define CAMSYS_SEC_LOG(fmt, ...) MOD_PUTS_V2(PFX FUNC fmt, ##__VA_ARGS__)

extern const struct pkvm_module_ops *pkvm_isp_ops;

void isp_hyp_kbuf_to_sec(struct user_pt_regs *regs);
void isp_hyp_sethsfcam(struct user_pt_regs *regs);
void isp_hyp_sethsfcamsv(struct user_pt_regs *regs);
void isp_hyp_streamon(struct user_pt_regs *regs);
void isp_hyp_slc_config(struct user_pt_regs *regs);
int isp_hyp_init(const struct pkvm_module_ops *ops);
