// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include <linux/cpu.h>
#include <linux/cpuidle.h>
#include <linux/ktime.h>
#include <linux/topology.h>

#include "lpm-retention.h"
#include "lpm_retention_trace_event.h"

#define RETEN_DISABLE_ACTIVE	(1u << 0)
#define RETEN_DISABLE_CPU(cpu)  (1u << (24 + cpu))

struct reten_info {
	bool enabled;
	ktime_t last_enter_time;
};

static DEFINE_PER_CPU(struct reten_info, reten_infos);

static int v2_select_update(struct cpuidle_device *dev, int last_cstate)
{
	struct reten_info *reten = this_cpu_ptr(&reten_infos);

	reten->last_enter_time = ktime_get();

	return 0;
}

static int v2_reflect_update(struct cpuidle_device *dev, s64 shallow_state_ns)
{
	struct reten_info *reten = this_cpu_ptr(&reten_infos);

	reten->last_enter_time = 0;

	return 0;
}

static int v2_toggle(struct cpuidle_device *dev, bool *reten_enabled)
{
	struct reten_info *this_cpu_reten = this_cpu_ptr(&reten_infos);
	int i;
	int ret = 0;
	uint32_t flow = 0;

	for_each_online_cpu(i) {
		if (cpu_topology[i].cluster_id != 0) {
			struct reten_info *reten = per_cpu_ptr(&reten_infos, i);

			if (!reten->last_enter_time) {
				*reten_enabled = false;
				flow |= RETEN_DISABLE_CPU(i) | RETEN_DISABLE_ACTIVE;
				break;
			}
		}
	}

	if (this_cpu_reten->enabled != *reten_enabled) {
		ret = cpu_reten_control(MT_RET_SMC_ACT_DEBOUNCE_SET, *reten_enabled);
		if (ret)
			*reten_enabled = this_cpu_reten->enabled;
		else
			this_cpu_reten->enabled = *reten_enabled;
	}
	trace_reten_status(dev->cpu, "v2",
			   this_cpu_reten->enabled, flow, 0);

	return ret;
}

static bool v2_get_status(int cpu)
{
	struct reten_info *reten = per_cpu_ptr(&reten_infos, cpu);

	return reten->enabled;
}

static int v2_enable_device(int cpu)
{
	struct reten_info *reten = per_cpu_ptr(&reten_infos, cpu);

	memset(reten, 0, sizeof(*reten));

	return 0;
}

static int v2_disable_device(int cpu)
{
	struct reten_info *reten = per_cpu_ptr(&reten_infos, cpu);

	memset(reten, 0, sizeof(*reten));

	return 0;
}

static struct reten_governor v2_governor = {
	.name		= "v2",
	.rating		= 15,
	.enable		= v2_enable_device,
	.disable	= v2_disable_device,
	.select_update	= v2_select_update,
	.reflect_update	= v2_reflect_update,
	.toggle		= v2_toggle,
	.get_status	= v2_get_status,
	.init		= v2_governor_init,
};

int v2_governor_init(void)
{
	return reten_register_governor(&v2_governor);
}
