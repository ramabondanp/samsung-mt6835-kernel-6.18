/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <asm/kvm_pkvm_module.h>

#define PFX "[pkvm_seninf] "
#define CALL_FROM_OPS(fn, ...) pkvm_seninf_ops->fn(__VA_ARGS__)

extern const struct pkvm_module_ops *pkvm_seninf_ops;
void seninf_hyp_checkpipe(struct user_pt_regs *regs);
void seninf_hyp_free(struct user_pt_regs *regs);
int seninf_hyp_init(const struct pkvm_module_ops *ops);