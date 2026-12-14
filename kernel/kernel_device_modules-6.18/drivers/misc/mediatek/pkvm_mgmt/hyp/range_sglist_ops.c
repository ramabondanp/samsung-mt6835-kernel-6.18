// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <asm/kvm_pkvm_module.h>
#include <linux/arm-smccc.h>
#include <range_sglist_ops.h>
#include "pkvm_mgmt_hyp.h"

int map_module_sglist(void *va, struct pkvm_sglist_page *sglist, size_t nr_pages, bool unmap)
{
	size_t p, nr_sub_pages, size = 0, size_total = 0;
	int ret;

	for (p = 0; p < nr_pages; p++) {
		if (check_shl_overflow(1, sglist[p].order, &nr_sub_pages))
			return -EINVAL;

		if (unmap)
			ret = CALL_FROM_OPS(unmap_module_pages, sglist[p].pfn, va, nr_sub_pages);
		else
			ret = CALL_FROM_OPS(map_module_pages, sglist[p].pfn, va, nr_sub_pages,
				PAGE_HYP, true);

		if (ret) {
			MOD_PUTS_V2("map/unmap_module_pages fail. ret, unmap =", ret, !!unmap);
			MOD_PUTS_V2("p, sglist[p].pfn, va, nr_sub_pages =",
				p, sglist[p].pfn, (u64)va, nr_sub_pages);
			return ret;
		}

		if (check_mul_overflow(PAGE_SIZE, nr_sub_pages, &size))
			return -EINVAL;

		va = (void *)((u64)va + size);
		size_total += size;
	}

	MOD_PUTS_V2("map_module_sglist done. size_total, unmap =", size_total, !!unmap);

	return 0;
}
