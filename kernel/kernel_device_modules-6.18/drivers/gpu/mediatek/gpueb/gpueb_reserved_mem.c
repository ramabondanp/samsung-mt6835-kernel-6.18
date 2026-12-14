// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2019 MediaTek Inc.
 */

/**
 * @file    gpueb_reserved_mem.c
 * @brief   Reserved memory info init for GPUEB
 */

#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/slab.h>
#include <linux/proc_fs.h>
#include <linux/platform_device.h>
#include <linux/regulator/consumer.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/uaccess.h>
#include <linux/random.h>
#include <linux/seq_file.h>
#include <linux/pm_runtime.h>
#include <mboot_params.h>
#include <linux/of_reserved_mem.h>
#include <linux/vmalloc.h>

#include "gpueb_helper.h"
#include "gpueb_reserved_mem.h"

phys_addr_t gpueb_mem_base_phys;
phys_addr_t gpueb_mem_base_virt;
phys_addr_t gpueb_mem_size;
int gpueb_mem_num;

struct gpueb_reserve_mblock *gpueb_reserve_mblock_ary;
const char *gpueb_reserve_mblock_ary_name[20];

#if GPUEB_RESERVED_MEM && defined(CONFIG_OF_RESERVED_MEM)
static int __init gpueb_reserve_mem_of_init(struct reserved_mem *rmem)
{
	gpueb_log_d(GPUEB_TAG, "%pa %pa", &rmem->base, &rmem->size);
	gpueb_mem_base_phys = (phys_addr_t) rmem->base;
	gpueb_mem_size = (phys_addr_t) rmem->size;

	return 0;
}
RESERVEDMEM_OF_DECLARE(gpueb_reserve_mem_init,
		GPUEB_MEM_RESERVED_KEY, gpueb_reserve_mem_of_init);
#endif  /* GPUEB_RESERVED_MEM && defined(CONFIG_OF_RESERVED_MEM) */

phys_addr_t gpueb_get_reserve_mem_phys(enum gpueb_reserve_mem_id_t id)
{
	if (id >= gpueb_mem_num) {
		gpueb_log_d(GPUEB_TAG, "no reserve memory for %d", id);
		return 0;
	} else
		return gpueb_reserve_mblock_ary[id].start_phys;
}
EXPORT_SYMBOL_GPL(gpueb_get_reserve_mem_phys);

phys_addr_t gpueb_get_reserve_mem_virt(enum gpueb_reserve_mem_id_t id)
{
	if (id >= gpueb_mem_num) {
		gpueb_log_d(GPUEB_TAG, "no reserve memory for %d", id);
		return 0;
	} else
		return gpueb_reserve_mblock_ary[id].start_virt;
}
EXPORT_SYMBOL_GPL(gpueb_get_reserve_mem_virt);

phys_addr_t gpueb_get_reserve_mem_size(enum gpueb_reserve_mem_id_t id)
{
	if (id >= gpueb_mem_num) {
		gpueb_log_d(GPUEB_TAG, "no reserve memory for %d", id);
		return 0;
	} else
		return gpueb_reserve_mblock_ary[id].size;
}
EXPORT_SYMBOL_GPL(gpueb_get_reserve_mem_size);

phys_addr_t gpueb_get_reserve_mem_phys_by_name(char *mem_id_name)
{
	int id = -1;
	int i;

	for (i = 0; i < gpueb_mem_num; i++) {
		if (!strcmp(gpueb_reserve_mblock_ary_name[i], mem_id_name))
			id = i;
	}

	if (id < 0 || id >= gpueb_mem_num) {
		gpueb_log_d(GPUEB_TAG, "no reserve memory for %d (%s)", id, mem_id_name);
		return 0;
	} else
		return gpueb_reserve_mblock_ary[id].start_phys;
}
EXPORT_SYMBOL_GPL(gpueb_get_reserve_mem_phys_by_name);

phys_addr_t gpueb_get_reserve_mem_virt_by_name(char *mem_id_name)
{
	int id = -1;
	int i;

	for (i = 0; i < gpueb_mem_num; i++) {
		if (!strcmp(gpueb_reserve_mblock_ary_name[i], mem_id_name))
			id = i;
	}

	if (id < 0 || id >= gpueb_mem_num) {
		gpueb_log_d(GPUEB_TAG, "no reserve memory for %d (%s)", id, mem_id_name);
		return 0;
	} else
		return gpueb_reserve_mblock_ary[id].start_virt;
}
EXPORT_SYMBOL_GPL(gpueb_get_reserve_mem_virt_by_name);

phys_addr_t gpueb_get_reserve_mem_size_by_name(char *mem_id_name)
{
	int id = -1;
	int i;

	for (i = 0; i < gpueb_mem_num; i++) {
		if (!strcmp(gpueb_reserve_mblock_ary_name[i], mem_id_name))
			id = i;
	}

	if (id < 0 || id >= gpueb_mem_num) {
		gpueb_log_d(GPUEB_TAG, "no reserve memory for %d (%s)", id, mem_id_name);
		return 0;
	} else
		return gpueb_reserve_mblock_ary[id].size;
}
EXPORT_SYMBOL_GPL(gpueb_get_reserve_mem_size_by_name);

int gpueb_reserve_mem_init(struct platform_device *pdev)
{
	unsigned int i, m_idx, m_size;
	phys_addr_t accumlate_memory_size = 0;
	int ret;
	struct device_node *rmem_node;
	struct reserved_mem *rmem;

	rmem_node = of_find_compatible_node(NULL, NULL, GPUEB_MEM_RESERVED_KEY);
	if (!rmem_node) {
		gpueb_log_e(GPUEB_TAG, "No node for reserved memory");
		return -EINVAL;
	}
	rmem = of_reserved_mem_lookup(rmem_node);
	if (!rmem) {
		gpueb_log_e(GPUEB_TAG, "Cannot lookup reserved memory");
		return -EINVAL;
	}

	gpueb_mem_base_phys = (phys_addr_t) rmem->base;
	gpueb_mem_size = (phys_addr_t) rmem->size;

	/* Set reserved memory table */
	gpueb_mem_num = of_property_count_u32_elems(
			pdev->dev.of_node,
			"gpueb-mem-table")
			/ MEMORY_TBL_ELEM_NUM;
	if (gpueb_mem_num <= 0) {
		gpueb_log_e(GPUEB_TAG, "gpueb-mem-table not found");
		return -EINVAL;
	}

	if (gpueb_mem_num != GPUEB_RSV_MEM_ID_NUM) {
		gpueb_log_e(GPUEB_TAG, "Num of reserved mem not match %d != %d",
			gpueb_mem_num, GPUEB_RSV_MEM_ID_NUM);
		return -EINVAL;
	}

	/* Get reserved mblock name */
	ret = of_property_read_string_array(pdev->dev.of_node,
			"gpueb-mem-name-table",
			gpueb_reserve_mblock_ary_name,
			gpueb_mem_num);
	if (ret < 0) {
		gpueb_log_e(GPUEB_TAG, "gpueb-mem-name-table not found");
		return -EINVAL;
	}

	for (i = 0; i < gpueb_mem_num; i++) {
		gpueb_log_d(GPUEB_TAG, "gpueb_reserve_mblock_ary_name[%d] = %s",
			i, gpueb_reserve_mblock_ary_name[i]);
	}

	gpueb_reserve_mblock_ary = vzalloc(sizeof(struct gpueb_reserve_mblock) * gpueb_mem_num);

	for (i = 0; i < gpueb_mem_num; i++) {
		/* Get reserved block's ID */
		ret = of_property_read_u32_index(pdev->dev.of_node,
				"gpueb-mem-table",
				i * MEMORY_TBL_ELEM_NUM,
				&m_idx);
		if (ret) {
			gpueb_log_e(GPUEB_TAG, "Cannot get memory index(%d)", i);
			return -EINVAL;
		}
		gpueb_reserve_mblock_ary[m_idx].num = m_idx;

		/* Get reserved block's size */
		ret = of_property_read_u32_index(pdev->dev.of_node,
				"gpueb-mem-table",
				(i * MEMORY_TBL_ELEM_NUM) + 1,
				&m_size);
		if (ret) {
			gpueb_log_e(GPUEB_TAG, "Cannot get memory size(%d)", i);
			return -EINVAL;
		}

		if (m_idx >= gpueb_mem_num) {
			gpueb_log_e(GPUEB_TAG, "Skip unexpected index, %d", m_idx);
			continue;
		}

		gpueb_reserve_mblock_ary[m_idx].size = m_size;
		gpueb_log_d(GPUEB_TAG, "Reserved block <%d  %d>", m_idx, m_size);
	}

	/* Transfer physical address to virtual address */
	gpueb_mem_base_virt = (phys_addr_t)(size_t)ioremap_wc(
			gpueb_mem_base_phys, gpueb_mem_size);
	gpueb_log_d(GPUEB_TAG, "Reserved phy_base = 0x%llx, len:0x%llx, Reserved virt_base = 0x%llx",
		gpueb_mem_base_phys, gpueb_mem_size, gpueb_mem_base_virt);

	/* Init the access address for each block */
	for (i = 0; i < gpueb_mem_num; i++) {
		gpueb_reserve_mblock_ary[i].start_phys = gpueb_mem_base_phys +
			accumlate_memory_size;
		gpueb_reserve_mblock_ary[i].start_virt = gpueb_mem_base_virt +
			accumlate_memory_size;
		accumlate_memory_size += gpueb_reserve_mblock_ary[i].size;
		gpueb_log_d(GPUEB_TAG, "Reserved block[%d] phys:0x%llx, virt:0x%llx, len:0x%llx",
			i, gpueb_reserve_mblock_ary[i].start_phys,
			gpueb_reserve_mblock_ary[i].start_virt, gpueb_reserve_mblock_ary[i].size);
	}

	if (accumlate_memory_size > gpueb_mem_size)
		gpueb_log_e(GPUEB_TAG, "Total memory in memory table is more than reserved");

	return 0;
}
