/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __HAL_CPU_H__
#define __HAL_CPU_H__

enum {
	HW_INFO_DSU,
	HW_INFO_CPU,
};

enum {
	THERMAL_HEADROOM,
	THERMAL_FREQUENCY,
	THERMAL_TEMPERATURE,
};

enum {
	WLC_NR_TOTAL_TYPE,
	WLC_NR_CPU_TYPE,
	WLC_NR_DSU_TYPE,
	WLC_CPU_TO_DSU_TYPE,
	WLC_CURR_TYPE,
};

enum {
	EM_VER,
	EM_WL,
	EM_OPP,
	EM_CAP,
	EM_FREQ,
	EM_DYN_PWR,
	EM_VOLT,
	EM_LKG,
	EM_BW,
};

enum {
	DSU_PER_CPU_BW,
	DSU_PELT_BW,
	EMI_PELT_BW,
	DSU_ACTIVE_RATIO,
	DSU_FLOOR_FREQ,
	DSU_CEIL_FREQ,
	DSU_A_COEF1,
	DSU_A_COEF2,
	DSU_A_COEF3,
	DSU_B_COEF1,
	DSU_B_COEF2
};

struct cpu_thermal_info {
	int cpu;
	int headroom;
	int frequency;
	int temp;
};

struct cpu_wl_info {
	union {
		unsigned int nr_total_type;
		unsigned int cur_wl_type;
	};
	union {
		unsigned int nr_cpu_type;
		unsigned int cpu_to_dsu_cpu_type;
	};
	union {
		unsigned int nr_dsu_type;
		unsigned int cpu_to_dsu_dsu_type;
	};
	unsigned int cpu_to_dsu_type_idx;
};

struct cpu_em_table_info {
	unsigned int version;
	unsigned int wl_type;
	unsigned int opp;
	unsigned int capacity;
	unsigned int frequency;
	unsigned int dyn_pwr;
	unsigned int voltage;
	unsigned int leakage_a;
	unsigned int leakage_b;
	unsigned int leakage_c;
	unsigned int dsu_freq_rel;
	unsigned int dsu_bandwidth;
	unsigned int emi_bandwidth;
	unsigned int dsu_weight;
	unsigned int emi_weight;
};

struct cpu_dsu_info {
	unsigned int per_cpu_dsu_bw;
	unsigned int pelt_dsu_bw;
	unsigned int pelt_emi_bw;
	unsigned int dsu_active_ratio;
	unsigned int dsu_floor_freq;
	unsigned int dsu_ceil_freq;
	unsigned int dsu_a_coef1;
	unsigned int dsu_a_coef2;
	unsigned int dsu_a_coef3;
	unsigned int dsu_b_coef1;
	unsigned int dsu_b_coef2;
};

struct cpu_thermal_irq {
	int src_cpu;
	int dst_cpu;
};

typedef int (*hal_cpu_recv_thermal_irq)(struct cpu_thermal_irq *info);

int hal_cpu_get_thermal_info(int type, unsigned int cpu, unsigned long mask,
	struct cpu_thermal_info *info);
int hal_cpu_get_wl_info(unsigned long mask,
	struct cpu_wl_info *info);
extern int (*hal_cpu_get_em_table_info_fp)(int hw_type, int cpu, unsigned long in_mask,
	unsigned long out_mask, void *info);
extern int (*hal_cpu_get_dsu_info_fp)(unsigned long mask, void *info);

int register_hal_cpu_recv_thermal_irq_cb(hal_cpu_recv_thermal_irq cb);
void unregister_hal_cpu_recv_thermal_irq_cb(hal_cpu_recv_thermal_irq cb);

#endif /* __HAL_CPU_H__ */
