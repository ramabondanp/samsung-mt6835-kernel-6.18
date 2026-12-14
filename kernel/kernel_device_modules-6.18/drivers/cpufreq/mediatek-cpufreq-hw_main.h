/* SPDX-License-Identifier: GPL-2.0
 *
 * Copyright (c) 2025 MediaTek Inc.
 */


enum {
	REG_FREQ_LUT_TABLE,
	REG_FREQ_ENABLE,
	REG_FREQ_PERF_STATE,
	REG_FREQ_HW_STATE,
	REG_EM_POWER_TBL,
	REG_FREQ_LATENCY,

	REG_ARRAY_SIZE,
};

struct cpufreq_mtk {
	struct cpufreq_frequency_table *table;
	void __iomem *reg_bases[REG_ARRAY_SIZE];
	int nr_opp;
	unsigned int last_index;
	cpumask_t related_cpus;
	long sb_ch;
	/* ccyeh */
	bool pc;
	cpumask_t pc_mask;
	unsigned int max;
	unsigned int tf[NR_CPUS];
	unsigned int sc[NR_CPUS];
};
