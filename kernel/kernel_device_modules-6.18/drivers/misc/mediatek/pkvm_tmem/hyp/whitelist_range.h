/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __PKVM_TMEM_HYP_WHITELIST_RANGE_H__
#define __PKVM_TMEM_HYP_WHITELIST_RANGE_H__

#include <asm/kvm_pkvm_module.h>

struct whitelist_range {
	u64 physaddr;
	u64 size;
};

void whitelist_range_register(struct user_pt_regs *regs);
int whitelist_range_cpus2_prot(uint64_t range_id, bool enable);

#endif /* __PKVM_TMEM_HYP_WHITELIST_RANGE_H__ */
