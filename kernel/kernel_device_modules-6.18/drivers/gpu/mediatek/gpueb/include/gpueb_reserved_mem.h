// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#ifndef __GPUEB_RESERVED_MEM_H__
#define __GPUEB_RESERVED_MEM_H__

#define GPUEB_RESERVED_MEM  (1)

#define DRAM_BUF_LEN    (1 * 1024 * 1024)
#define GPUEB_MEM_RESERVED_KEY "mediatek,me_GPUEB_SHARED"
#define MEMORY_TBL_ELEM_NUM (2) // Two column

/* Align with gpueb-mem-name-table in DTS */
enum gpueb_reserve_mem_id_t {
	MEM_ID_GPUFREQ,
	MEM_ID_CORRELATION,
	MEM_ID_DVFS_POLICY,
	MEM_ID_GPUEB,
	MEM_ID_LOGGER,
	GPUEB_RSV_MEM_ID_NUM
};

struct gpueb_reserve_mblock {
	unsigned int num;
	phys_addr_t start_phys;
	phys_addr_t start_virt;
	phys_addr_t size;
};

phys_addr_t gpueb_get_reserve_mem_phys(unsigned int id);
phys_addr_t gpueb_get_reserve_mem_virt(unsigned int id);
phys_addr_t gpueb_get_reserve_mem_size(unsigned int id);
phys_addr_t gpueb_get_reserve_mem_phys_by_name(char *mem_id_name);
phys_addr_t gpueb_get_reserve_mem_virt_by_name(char *mem_id_name);
phys_addr_t gpueb_get_reserve_mem_size_by_name(char *mem_id_name);
int gpueb_reserve_mem_init(struct platform_device *pdev);

extern struct gpueb_reserve_mblock *gpueb_reserve_mblock_ary;

#endif /* __GPUEB_RESERVED_MEM_H__ */