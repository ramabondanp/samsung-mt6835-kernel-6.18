/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __HAL_USEDEXT_H__
#define __HAL_USEDEXT_H__

#define MAX_NR_CPUS CONFIG_MAX_NR_CPUS

enum tcm_addr_type {
	USRAM_ADDR,
	CSRAM_ADDR,
	CURVE_ADJ_ADDR,
	WL_TBL_ADDR,
	DSU_CTRL_ADDR,
	MAX_ADDR_TYPE
};

enum wl_type {
	WL_CPU_TYPE,
	WL_DSU_TYPE,
	MAX_WL_TYPE
};

enum hal_platform_setting_bit {
	PER_CORE_THERMAL,
	RECV_IRQ,
};

struct wl_info {
	int support;
	unsigned int total_type;
	unsigned int nr_cpu_type;
	unsigned int nr_dsu_type;
	unsigned int *cpu_to_dsu_cpu_type;
	unsigned int *cpu_to_dsu_dsu_type;
	void __iomem *sram_base_addr;
	void __iomem *tbl_base_addr;
};

struct cpuhvfs_info {
	int curve_adj_support;
	void __iomem *usram_base_addr;
	void __iomem *csram_base_addr;
	void __iomem *curve_adj_base_addr;
};

struct cpuqos_info {
	void __iomem *l3ctl_base_addr;
};

struct hal_cpu_data {
	int cpu_num;
	int cluster_num;
	unsigned int nr_type[MAX_WL_TYPE];
	void __iomem *addr[MAX_ADDR_TYPE];
	int cpu2cluster_id[MAX_NR_CPUS];
};

struct hal_cpu_irq_data_s {
	atomic_t thermal_irq_enable;
};

void hal_cpu_notify_recv_thermal_irq_cb(int irq_id, struct cpu_thermal_irq *info);

int __init hal_cpu_init(void);
void __exit hal_cpu_exit(void);

#endif /* __HAL_USEDEXT_H__ */
