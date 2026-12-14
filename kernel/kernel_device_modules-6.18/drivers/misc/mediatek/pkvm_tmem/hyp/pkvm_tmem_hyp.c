// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#include <asm/alternative-macros.h>
#include <asm/barrier.h>
#include <asm/kvm_mmu.h>
#include <asm/kvm_pkvm_module.h>
#include <asm/io.h>
#include <linux/arm-smccc.h>

#include "hyp_tmem_mpu.h"
#include "pkvm_tmem_hyp.h"

#define cpu_reg(ctxt, r)    ((ctxt)->regs[r])

const struct pkvm_module_ops *tmem_ops;

int hyp_tmem_init(const struct pkvm_module_ops *ops)
{
	tmem_ops = ops;

	MOD_PUTS_V2("pkvm_tmem: hyp_tmem_init");

	return 0;
}

void hyp_region_protect(struct user_pt_regs *regs)
{
	MOD_PUTS_V2("pkvm_tmem: hyp_region_protect");
	cpu_reg(regs, 1) = (u64)enable_region_protection(regs->regs[1],
						regs->regs[2], regs->regs[3], tmem_ops);
	cpu_reg(regs, 0) = SMCCC_RET_SUCCESS;
}

void hyp_region_unprotect(struct user_pt_regs *regs)
{
	MOD_PUTS_V2("pkvm_tmem: hyp_region_unprotect");
	cpu_reg(regs, 1) = (u64)disable_region_protection(regs->regs[1], regs->regs[2], tmem_ops);
	cpu_reg(regs, 0) = SMCCC_RET_SUCCESS;
}
