/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2023 MediaTek Inc.
 */

#ifndef _CPU_UTIL_H
#define _CPU_UTIL_H

void hook_cpu_util_cfs_boost(void *data, int cpu, unsigned long *util);

unsigned long mtk_cpu_util_cfs(int cpu);
unsigned long mtk_cpu_util_cfs_boost(int cpu);

unsigned long mtk_cpu_util_next(int cpu, struct task_struct *p, int dst_cpu, int boost);

unsigned long mtk_cpu_bw_dl(struct rq *rq);

unsigned long mtk_effective_cpu_util(unsigned int cpu, unsigned long util_cfs,
		struct task_struct *p, unsigned long *min, unsigned long *max);

int mtk_effective_cpu_util_with_margin(int util, int cpu,
		struct cpumask *sg_cpumask, int flt_coef_margin_ctrl, int source);

int mtk_effective_cpu_util_with_uclamp(int util, int cpu,
		unsigned long *min, unsigned long *max, int curr_task_uclamp);

int mtk_effective_cpu_util_total(int cpu, struct task_struct *p, int dst_cpu, int runnable_boost,
		unsigned long *min, unsigned long *max,
		unsigned long *tsk_min_clp, unsigned long *tsk_max_clp,
		struct cpumask *sg_cpumask, unsigned long cpu_util_iowait,
		int curr_task_uclamp, int flt_coef_margin_ctrl);

unsigned long mtk_uclamp_rq_util_with(struct rq *rq, unsigned long util,
		struct task_struct *p, unsigned long min_cap, unsigned long max_cap,
		unsigned long *__min_util, unsigned long *__max_util);

int mtk_effective_cpu_util_total_est(struct rq *rq,
		struct task_struct *p, unsigned long *tsk_min_clp, unsigned long *tsk_max_clp);

#endif /* _CPU_UTIL_H */
