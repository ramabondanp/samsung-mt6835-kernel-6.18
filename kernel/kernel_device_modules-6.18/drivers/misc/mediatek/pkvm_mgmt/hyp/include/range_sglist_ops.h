/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __RANGE_SGLIST_OPS_H__
#define __RANGE_SGLIST_OPS_H__

#include <asm/kvm_pkvm_module.h>

int map_module_sglist(void *va, struct pkvm_sglist_page *sglist, size_t nr_pages, bool unmap);

#endif /* __RANGE_SGLIST_OPS_H__ */
