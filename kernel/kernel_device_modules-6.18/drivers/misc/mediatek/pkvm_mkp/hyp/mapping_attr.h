/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#ifndef __MAPPING_ATTR_H
#define __MAPPING_ATTR_H

#include <asm/kvm_pgtable.h>

/* enum kvm_pgtable_prot */
#define MT_X	KVM_PGTABLE_PROT_X
#define MT_RD	KVM_PGTABLE_PROT_R
#define MT_WR	KVM_PGTABLE_PROT_W
#define MT_UXN	KVM_PGTABLE_PROT_UXN
#define MT_PXN	KVM_PGTABLE_PROT_PXN
#define MT_RW	(MT_RD | MT_WR)
#define MT_AXN	(MT_UXN | MT_PXN)

/* enum kvm_pgtable_prot : arch/arm64/kvm/hyp/pgtable.c#664 */
#define MT_MEM	0x0	// Set it as 0 because no obvious flags for it.
#define MT_DEV	KVM_PGTABLE_PROT_DEVICE

/* S2 permission (KVM_PTE_LEAF_ATTR, which is PTE permission bits) */
#define S2AP_R	(0x1UL << 6)
#define S2AP_W	(0x1UL << 7)
#define S2XN	(0x1UL << 54)

/* S2 MemAttr, bits[5..2] */
#define S2MT_NORMAL	(0x3UL << 4)

/* Default S2 attribute for MT_MEM (KVM_PGTABLE_PROT_RWX) */
#define S2_MEM_DEFAULT_ATTR	(MT_MEM | MT_RW | MT_X)

/* swbits, Bit 55-58 [reserved bits] */
#define HW_IS_FORBIDDEN	KVM_PGTABLE_PROT_SW3

#define KP_RGN_KERNEL_CODE	0
#define KP_RGN_KERNEL_RODATA	1

int mkp_clear_mapping(u32 policy, u32 handle);
int mkp_lookup_mapping_entry(u32 policy, u32 handle, u64 *entry_size, u64 *permission);
int mkp_set_mapping_x(u32 policy, u32 handle);
int mkp_set_mapping_nx(u32 policy, u32 handle);
int mkp_set_mapping_rw(u32 policy, u32 handle);
int mkp_set_mapping_ro(u32 policy, u32 handle);
int reset_to_default_state(u64 perm, u64 start_pfn, u64 nr_pages);
#endif
