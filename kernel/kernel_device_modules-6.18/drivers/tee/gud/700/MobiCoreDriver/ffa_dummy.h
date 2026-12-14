/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef KINIBI_FFA_DUMMY_H
#define KINIBI_FFA_DUMMY_H

#include <linux/arm_ffa.h>
#include <linux/interrupt.h>
#include "mmu.h"
#include "fastcall.h"

inline int ffa_fastcall(union fc_common *fc);

int ffa_register_module(void);
void ffa_unregister_module(void);
int ffa_module_probe(void);
int ffa_register_notif_handler(irq_handler_t handler);
int ffa_share_trace_buffer(phys_addr_t buffer, u32 size, u64 *ffa_handle);
int ffa_share_mci_buffer(const void *mci, size_t n_cont_pages, u64 *ffa_handle);
int ffa_register_buffer(struct page **pages, struct tee_mmu *mmu, u64 tag);
int ffa_reclaim_buffer(struct tee_mmu *mmu);
int tt_ffa_memory_lend(struct ffa_mem_ops_args *args);
int tt_ffa_memory_reclaim(u64 handle, u64 tag);

#endif /* KINIBI_FFA_DUMMY_H */
