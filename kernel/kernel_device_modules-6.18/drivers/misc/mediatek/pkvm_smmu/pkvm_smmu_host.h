/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

/* Common macro definitions */
#define F_BIT_SET(bit)      (1<<(bit))

/* PCTRL setting */
#define PCTRL_CON0          (0x0)
#define PCTRL_CON2          (0x8)
#define ACP_SWITCH_LOCK_EN  (F_BIT_SET(4))
#define SSYS3_SWITCH_MASK   (F_BIT_SET(11))

#define STATIC_VM_NUM (16)
#define VMID_MAX (STATIC_VM_NUM)

#define SMMU_DEBUG_MODE_EN  1

void kvm_nvhe_sym(add_smmu_device)(struct user_pt_regs *);
void kvm_nvhe_sym(mtk_smmu_share)(struct user_pt_regs *);
void kvm_nvhe_sym(pctrl_setup)(struct user_pt_regs *);
void kvm_nvhe_sym(mtk_smmu_host_debug)(struct user_pt_regs *);
void kvm_nvhe_sym(setup_vm)(struct user_pt_regs *);
void kvm_nvhe_sym(mtk_iommu_init_start)(struct user_pt_regs *);
void kvm_nvhe_sym(mtk_iommu_init_smmu_mem)(struct user_pt_regs *);
void kvm_nvhe_sym(mtk_iommu_init_end)(struct user_pt_regs *);
void kvm_nvhe_sym(smmu_finalize)(struct user_pt_regs *);
/* Map DVM MI register in to hypervisor */
void kvm_nvhe_sym(dvm_mi_reg_mapping)(struct user_pt_regs *);
extern struct kvm_iommu_ops kvm_nvhe_sym(smmu_ops);
