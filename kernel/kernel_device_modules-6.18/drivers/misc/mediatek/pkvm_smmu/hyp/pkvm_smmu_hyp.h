/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#ifndef __PKVM_SMMU_HYP_H
#define __PKVM_SMMU_HYP_H

#include <asm/kvm_pkvm_module.h>
#include "include/mod_debug.h"

extern const struct pkvm_module_ops *pkvm_smmu_ops;
#define CALL_FROM_OPS(fn, ...) pkvm_smmu_ops->fn(__VA_ARGS__)
#define pkvm_time_get_us(x) CALL_FROM_OPS(get_time, x)

void mtk_smmu_sync(void);
void smmu_merge_s2_table(struct user_pt_regs *regs);
void mtk_smmu_share(struct user_pt_regs *regs);
void mtk_smmu_secure(struct user_pt_regs *regs);
void mtk_smmu_unsecure(struct user_pt_regs *regs);
void mtk_smmu_secure_v2(struct user_pt_regs *regs);
void mtk_smmu_unsecure_v2(struct user_pt_regs *regs);
void mtk_smmu_host_debug(struct user_pt_regs *regs);
void dvm_mi_reg_mapping(struct user_pt_regs *regs);
void setup_vm(struct user_pt_regs *regs);
int smmu_hyp_init(const struct pkvm_module_ops *ops);
void smmu_finalize(struct user_pt_regs *regs);
void mtk_iommu_init_start(struct user_pt_regs *regs);
void mtk_iommu_init_smmu_mem(struct user_pt_regs *regs);
void mtk_iommu_init_end(struct user_pt_regs *regs);
#endif
