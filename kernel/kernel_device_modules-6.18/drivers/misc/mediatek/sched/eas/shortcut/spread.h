/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2026 MediaTek Inc.
 */

#ifndef _SPREAD_H
#define _SPREAD_H

int spread_to_cpu(struct task_struct *p, struct cpumask *this_usable_cpus,
		unsigned int *ordered_cpus, unsigned int ordered_cpus_num,
		struct cpumask *effective_softmask, struct cpumask *allowed_cpu_mask,
		struct energy_env *eenv, struct find_best_candidates_parameters *fbc_params,
		int *sys_max_spare_cap_cpu, int *idle_max_spare_cap_cpu,
		long *sys_max_spare_cap, long *idle_max_spare_cap);

#endif /* _SPREAD_H */
