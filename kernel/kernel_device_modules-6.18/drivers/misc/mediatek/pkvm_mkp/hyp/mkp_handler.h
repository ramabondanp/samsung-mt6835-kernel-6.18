/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#ifndef __MKP_HANDLER_H
#define __MKP_HANDLER_H

#include <asm/kvm_pkvm_module.h>
#include "handle.h"

#define MKP_EXCEPTION_BYPASS	(-1)	/* Unable to handle */
#define MKP_EXCEPTION_HANDLED	(0)	/* Handle correctly */
#define MKP_EXCEPTION_TRYAGAIN	(1)	/* Try again */

extern u64 FIX_END;
extern u64 FIX_START;
extern u64 GRANT_TICKET_BASE;

int mkp_sync_handler(struct user_pt_regs *regs, u64 esr, u64 far, u64 elr);
int mkp_perm_fault_handler(struct user_pt_regs *regs, u64 esr, u64 addr);
u32 arch_curr_cpu_num(void);

#endif
