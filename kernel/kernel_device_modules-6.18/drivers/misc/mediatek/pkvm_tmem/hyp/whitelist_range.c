// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include <asm/kvm_pkvm_module.h>
#include <linux/arm-smccc.h>
#include "hyp_tmem_mpu.h"
#include "pkvm_tmem_hyp.h"
#include "whitelist_range.h"

#define WHITELIST_RANGE_NUM_MAX 8

static struct whitelist_range whitelist_ranges[WHITELIST_RANGE_NUM_MAX];

void whitelist_range_register(struct user_pt_regs *regs)
{
	u64 range_id, physaddr, size;

	range_id = regs->regs[1];
	physaddr = regs->regs[2];
	size = regs->regs[3];

	regs->regs[0] = SMCCC_RET_SUCCESS;

	if (range_id >= WHITELIST_RANGE_NUM_MAX || physaddr == 0)
		return;

	whitelist_ranges[range_id].physaddr = physaddr;
	whitelist_ranges[range_id].size = size;

	MOD_PUTS_V2("whitelist_range_register: range_id, physaddr, size =",
		range_id, physaddr, size);
}

int whitelist_range_cpus2_prot(uint64_t range_id, bool enable)
{
	enum kvm_pgtable_prot prot = enable ? 0 : PKVM_HOST_MEM_PROT;
	int ret;

	if (range_id >= WHITELIST_RANGE_NUM_MAX || whitelist_ranges[range_id].physaddr == 0)
		return -1;

	MOD_PUTS_V2("whitelist_range_cpus2_prot: range_id, enable, pa, size =",
	       range_id, enable ? 1 : 0,
	       whitelist_ranges[range_id].physaddr,
	       whitelist_ranges[range_id].size);

	ret = CALL_FROM_OPS(host_stage2_mod_prot,
		whitelist_ranges[range_id].physaddr >> PAGE_SHIFT,
		prot,
		whitelist_ranges[range_id].size >> PAGE_SHIFT,
		false);

	if (ret) {
		MOD_PUTS_V2("whitelist_range_cpus2_prot fail. ret =", ret);
		return -1;
	}

	return 0;
}
