// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <asm/kvm_pkvm_module.h>
#include "mkp_handler.h"

u32 arch_curr_cpu_num(void)
{
	int cpu = module_ops->hyp_smp_processor_id();

	return (cpu >= 0) ? (u32)cpu : 0;
}
