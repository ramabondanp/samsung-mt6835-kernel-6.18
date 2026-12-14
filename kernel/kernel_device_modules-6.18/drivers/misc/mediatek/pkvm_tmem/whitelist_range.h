/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __PKVM_TMEM_WHITELIST_RANGE_H__
#define __PKVM_TMEM_WHITELIST_RANGE_H__

int whitelist_range_probe(void);

void kvm_nvhe_sym(whitelist_range_register)(struct user_pt_regs *regs);

#endif /* __PKVM_TMEM_WHITELIST_RANGE_H__ */
