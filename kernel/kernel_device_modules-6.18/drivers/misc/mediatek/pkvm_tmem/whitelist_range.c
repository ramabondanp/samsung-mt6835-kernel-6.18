// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include <asm/kvm_pkvm_module.h>
#include <linux/array_size.h>
#include <linux/limits.h>
#include <linux/of.h>
#include "whitelist_range.h"

/* {ID, PA, size} require {1, 2, 2} u32 cells */
#define RANGE_CELL_NUM 5

static inline void whitelist_range_parse(struct device_node *node,
					const char *property, u32 index,
					u64 *range_id, u64 *physaddr, u64 *size)
{
	u32 buf = 0;

	if (index > U32_MAX - RANGE_CELL_NUM + 1)
		return;

	if (of_property_read_u32_index(node, property, index, &buf) < 0)
		return;

	*range_id = buf;

	if (of_property_read_u32_index(node, property, index + 1, &buf) < 0)
		return;

	*physaddr = buf;
	*physaddr <<= 32;

	if (of_property_read_u32_index(node, property, index + 2, &buf) < 0)
		return;

	*physaddr |= buf;

	if (of_property_read_u32_index(node, property, index + 3, &buf) < 0)
		return;

	*size = buf;
	*size <<= 32;

	if (of_property_read_u32_index(node, property, index + 4, &buf) < 0)
		return;

	*size |= buf;
}

/**
 * whitelist_range_probe - probe dts for whitelist ranges to be protected
 *
 * Return the number of whitelist ranges found.
 */
int whitelist_range_probe(void)
{
	static const char * const node_path[] = {"pkvm", "tmem"};
	static const char * const property = "whitelist-range";
	struct device_node *node = NULL;
	int i, ret, range_num, hvc_id;

	for (i = 0; i < ARRAY_SIZE(node_path); i++) {
		node = of_find_node_by_name(node, node_path[i]);
		if (node == NULL)
			return 0;
	}

	ret = of_property_count_u32_elems(node, property);
	if (ret <= 0)
		return 0;

	range_num = ret / RANGE_CELL_NUM;

	hvc_id = pkvm_register_el2_mod_call(kvm_nvhe_sym(whitelist_range_register));
	if (hvc_id < 0)
		return 0;

	for (i = 0; i < range_num; i++) {
		u64 range_id = 0, physaddr = 0, size = 0;

		whitelist_range_parse(node, property, i * RANGE_CELL_NUM,
					&range_id, &physaddr, &size);
		pkvm_el2_mod_call(hvc_id, range_id, physaddr, size);
	}

	return range_num;
}
