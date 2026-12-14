/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (c) 2023 MediaTek Inc.
 * Author: Ning Li <ning.li@mediatek.com>
 */

#ifndef _MTK_IO_PGTABLE_ARM_
#define _MTK_IO_PGTABLE_ARM_

#include "io-pgtable-arm.h"

/* The block mask to cauclue the block entry virtual address */
#define ARM_LPAE_LVL_MASK(l,d)		((u64)(~0UL << ARM_LPAE_BLOCK_SIZE(l,d)))

/* MediaTek smmu contiguous bit support */
#define ARM_LPAE_PTE_CONT		(((arm_lpae_iopte)1) << 52)
#define ARM_LPAE_CONT_PTE_SIZE(l)					\
	((l) == (ARM_LPAE_MAX_LEVELS - 1) ? CONT_PTES : CONT_PMDS)

struct arm_lpae_io_pgtable_ext {
	struct arm_lpae_io_pgtable	data;
	spinlock_t			split_lock;
};

/* Struct accessors */
#define io_pgtable_to_data_ext(x)					\
	container_of((x), struct arm_lpae_io_pgtable_ext, data)

#define ARM_64_LPAE_S1_CONTIG U32_MAX
extern struct io_pgtable_init_fns mtk_io_pgtable_arm_64_lpae_s1_contig_fns;

struct io_pgtable_ops *mtk_alloc_io_pgtable_ops(enum io_pgtable_fmt fmt,
			struct io_pgtable_cfg *cfg,
			void *cookie);

void mtk_free_io_pgtable_ops(struct io_pgtable_ops *ops);

#endif /* _MTK_IO_PGTABLE_ARM_ */
