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

#define RETEN_VALID_POWER		4
#define RETEN_VALID_MAX			(1u << RETEN_VALID_POWER)
#define RETEN_VALID_MASK		(RETEN_VALID_MAX - 1)
#define RETEN_REMEDY_THRES1_NS		4000000
#define RETEN_REMEDY_THRES2_NS		6000000
#define RETEN_REMEDY_THRES3_NS		10000000
#define RETEN_DISABLE_ACTIVE		(1u << 0)
#define RETEN_DISABLE_WFI		(1u << 1)
#define RETEN_DISABLE_NORMAL		(1u << 2)
#define RETEN_DISABLE_THRES1		(1u << 3)
#define RETEN_DISABLE_THRES2		(1u << 4)
#define RETEN_REMEDY_THRES3_CPU(cpu)	(1u << (16 + cpu))
#define RETEN_DISABLE_CPU(cpu)		(1u << (24 + cpu))

struct reten_info {
	bool enabled;
	int nsamp;
	int last_cstate;
	ktime_t last_enter_time;
	uint32_t state_hist[RETEN_VALID_MAX];
	uint32_t cur;
	uint32_t count[2];
	uint32_t cont_wfi_count;
};

static DEFINE_PER_CPU(struct reten_info, reten_infos);

static int v1_select_update(struct cpuidle_device *dev, int last_cstate)
{
	struct reten_info *reten = this_cpu_ptr(&reten_infos);

	reten->last_cstate = last_cstate;
	reten->last_enter_time = ktime_get();

	return 0;
}

static int v1_reflect_update(struct cpuidle_device *dev, s64 shallow_state_ns)
{
	struct reten_info *reten = this_cpu_ptr(&reten_infos);

	if (cpu_topology[dev->cpu].cluster_id != 0) {
		if (reten->nsamp < RETEN_VALID_MAX)
			reten->nsamp++;
		else
			reten->count[reten->state_hist[reten->cur]]--;

		if (dev->last_residency_ns < shallow_state_ns) {
			reten->cont_wfi_count++;
			reten->state_hist[reten->cur] = 0;
		} else {
			reten->cont_wfi_count = 0;
			reten->state_hist[reten->cur] = 1;
		}

		reten->count[reten->state_hist[reten->cur]]++;
		reten->cur = ((reten->cur + 1) & RETEN_VALID_MASK);
		if (reten->nsamp >= RETEN_VALID_MAX) {
			if ((reten->count[0] >= reten->count[1]) ||
			    (reten->cont_wfi_count >= 3))
				reten->enabled = false;
			else
				reten->enabled = true;
		}
	}
	reten->last_enter_time = 0;

	return 0;
}

static int v1_toggle(struct cpuidle_device *dev, bool *reten_enabled)
{
	struct reten_info *this_cpu_reten = this_cpu_ptr(&reten_infos);
	int i;
	int ret = 0;
	uint32_t flow = 0;
	ktime_t idle_duration = 0;

	for_each_online_cpu(i) {
		if (cpu_topology[i].cluster_id != 0) {
			struct reten_info *reten = per_cpu_ptr(&reten_infos, i);

			if (!reten->last_enter_time) {
				*reten_enabled = false;
				flow |= RETEN_DISABLE_CPU(i) | RETEN_DISABLE_ACTIVE;
				break;
			}
			if (reten->enabled)
				continue;
			if (reten->last_cstate == 0) {
				*reten_enabled = false;
				flow |= RETEN_DISABLE_CPU(i) | RETEN_DISABLE_WFI;
				break;
			}
			idle_duration = ktime_sub(this_cpu_reten->last_enter_time,
							  reten->last_enter_time);
			if (idle_duration > RETEN_REMEDY_THRES3_NS)
				flow |= RETEN_REMEDY_THRES3_CPU(i);
			else if (idle_duration > RETEN_REMEDY_THRES2_NS) {
				if (reten->count[0] >= (reten->count[1] + 2)) {
					*reten_enabled = false;
					flow |= RETEN_DISABLE_CPU(i) | RETEN_DISABLE_THRES2;
					break;
				}
			} else if (idle_duration > RETEN_REMEDY_THRES1_NS) {
				if (reten->count[0] >= (reten->count[1] + 1)) {
					*reten_enabled = false;
					flow |= RETEN_DISABLE_CPU(i) | RETEN_DISABLE_THRES1;
					break;
				}
			} else {
				*reten_enabled = false;
				flow |= RETEN_DISABLE_CPU(i) | RETEN_DISABLE_NORMAL;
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
	trace_reten_status(dev->cpu, "v1",
			   this_cpu_reten->enabled, flow, idle_duration);

	return ret;
}

static bool v1_get_status(int cpu)
{
	struct reten_info *reten = per_cpu_ptr(&reten_infos, cpu);

	return reten->enabled;
}

static int v1_enable_device(int cpu)
{
	struct reten_info *reten = per_cpu_ptr(&reten_infos, cpu);

	memset(reten, 0, sizeof(*reten));

	return 0;
}

static int v1_disable_device(int cpu)
{
	struct reten_info *reten = per_cpu_ptr(&reten_infos, cpu);

	memset(reten, 0, sizeof(*reten));

	return 0;
}

static struct reten_governor v1_governor = {
	.name		= "v1",
	.rating		= 30,
	.enable		= v1_enable_device,
	.disable	= v1_disable_device,
	.select_update	= v1_select_update,
	.reflect_update	= v1_reflect_update,
	.toggle		= v1_toggle,
	.get_status	= v1_get_status,
	.init		= v1_governor_init,
};

int v1_governor_init(void)
{
	return reten_register_governor(&v1_governor);
}
