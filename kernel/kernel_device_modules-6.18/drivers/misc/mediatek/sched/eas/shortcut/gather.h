/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2024 MediaTek Inc.
 */

#ifndef _GATHER_H
#define _GATHER_H

#include "eas/eas_plus.h"

bool gather_to_cluster(struct task_struct *p, unsigned int spread_cpu,
			struct cpumask *this_cluster_cpumask, struct cpumask *next_cluster_cpumask,
			struct cpumask *next_usable_cpus, struct energy_env *eenv);

#endif /* _GATHER_H */
