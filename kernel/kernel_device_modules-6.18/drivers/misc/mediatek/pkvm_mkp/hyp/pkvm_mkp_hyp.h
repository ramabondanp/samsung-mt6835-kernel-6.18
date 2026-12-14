// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
int mkp_hyp_init(const struct pkvm_module_ops *ops);
int mkp_hyp_prepare2(u64 fixaddr_top, u64 fixaddr_real_start, u64 ticket_ipa);
int mkp_hyp_prepare1(u64 start_ipa, u64 dram_size, u64 heap_start, u64 heap_size);
void handle__mkp_hyp_hvc(struct user_pt_regs *regs);
