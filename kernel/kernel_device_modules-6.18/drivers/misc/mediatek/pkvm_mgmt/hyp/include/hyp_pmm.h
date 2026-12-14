/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2024 MediaTek Inc.
 */

#ifndef __HYP_PMM_H__
#define __HYP_PMM_H__

#include <asm/kvm_pkvm_module.h>
#include "export.h"

enum mgmt_command {
	DISABLE_CPU_PROTECTION       = 1,
	ENABLE_CPU_PROTECTION        = 2,
	DISABLE_GPU_PROTECTION       = 3,
	ENABLE_GPU_PROTECTION        = 4,
	DISABLE_INFRA_MPU_PROTECTION = 5,
	ENABLE_INFRA_MPU_PROTECTION  = 6,
	DISABLE_SMMU_PROTECTION      = 7,
	ENABLE_SMMU_PROTECTION       = 8,
	DUMP_PROTECTION_STATUS       = 9,
	INIT_DEBUG_PAGE              = 10,
	RESET_PGTBL_TIME             = 11,
	INVALID_COMMAND              = 12,
};

int hyp_pmm_init(void);
/* register cpu hal for hyp-pmm */
int register_cpu_hal(void);
void hyp_pmm_assign_buffer_v2(struct user_pt_regs *regs);
void hyp_pmm_unassign_buffer_v2(struct user_pt_regs *regs);
void hyp_pmm_defragment(struct user_pt_regs *regs);
void hyp_pmm_debug_hypmmu(struct user_pt_regs *regs);

#endif
