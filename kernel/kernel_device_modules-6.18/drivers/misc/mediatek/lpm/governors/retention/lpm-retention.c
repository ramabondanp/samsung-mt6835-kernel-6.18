// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include <linux/cpu.h>
#include <linux/cpuidle.h>
#include <linux/ktime.h>
#include <linux/of.h>
#include <linux/topology.h>

#include <lpm_module.h>
#include "lpm-retention.h"
#include "lpm_retention_dbg_fs.h"
#define CREATE_TRACE_POINTS
#include "lpm_retention_trace_event.h"

static DEFINE_MUTEX(reten_lock);

LIST_HEAD(reten_governors);
static struct reten_governor *reten_curr_governor;

inline int cpu_reten_control(uint32_t action, bool enabled)
{
#ifdef MTK_SIP_KERNEL_CPU_CONTROL
	struct arm_smccc_res res;

	arm_smccc_smc(MTK_SIP_KERNEL_CPU_CONTROL, action,
		      enabled ? RETENTION_CPU_DEBOUNCE : RETENTION_CPU_OFF,
		      0, 0, 0, 0, 0, &res);
	if (res.a0) {
		pr_info("[mtk-gov] Failed to control retention\n");
		return -EINVAL;
	}
#else
	pr_info("[mtk-gov] cpu retention smc is not defined\n");
#endif

	return 0;
}

int reten_select_update(struct cpuidle_device *dev, int last_cstate)
{
	int ret = 0;

	if (!reten_curr_governor || !reten_curr_governor->reten_enabled)
		return ret;

	if (reten_curr_governor->select_update)
		ret = reten_curr_governor->select_update(dev, last_cstate);

	return ret;
}

int reten_reflect_update(struct cpuidle_device *dev, s64 shallow_state_ns)
{
	int ret = 0;

	if (!reten_curr_governor || !reten_curr_governor->reten_enabled)
		return ret;

	if (reten_curr_governor->reflect_update)
		ret = reten_curr_governor->reflect_update(dev, shallow_state_ns);

	return ret;
}

int reten_toggle(struct cpuidle_device *dev)
{
	bool enabled = true;
	int ret = 0;

	if ((cpu_topology[dev->cpu].cluster_id != 0) || !reten_curr_governor)
		return ret;

	/*
	 * If retention is disabled while the retention status of this CPU is enabled,
	 * we forcibly disable retention here.
	 */
	if (!reten_curr_governor->reten_enabled) {
		if (reten_curr_governor->get_status)
			if (reten_curr_governor->get_status(dev->cpu)) {
				cpu_reten_control(MT_RET_SMC_ACT_DEBOUNCE_SET, false);
				reten_disable_device(dev->cpu);
			}

		return ret;
	}

	if (reten_curr_governor->toggle)
		ret = reten_curr_governor->toggle(dev, &enabled);

	trace_retention(dev->cpu, enabled);

	return ret;
}

int reten_enable_device(int cpu)
{
	int ret = 0;

	if (!reten_curr_governor)
		return ret;

	if (cpu_topology[cpu].cluster_id == 0) {
		ret = cpu_reten_control(MT_RET_SMC_ACT_DEBOUNCE_SUPPORTED, false);
		if (ret) {
			pr_info("[mtk-gov] cpu=%d retention is not supported\n", cpu);
			return ret;
		}
	}

	if (reten_curr_governor->enable)
		ret = reten_curr_governor->enable(cpu);

	return ret;
}

int reten_disable_device(int cpu)
{
	int ret = 0;

	if (!reten_curr_governor)
		return ret;

	if ((cpu_topology[cpu].cluster_id == 0) && (reten_curr_governor->reten_enabled))
		cpu_reten_control(MT_RET_SMC_ACT_DEBOUNCE_SET, false);

	if (reten_curr_governor->disable)
		ret = reten_curr_governor->disable(cpu);

	return ret;
}

static struct reten_governor *reten_find_governor(const char *str)
{
	struct reten_governor *gov;

	list_for_each_entry(gov, &reten_governors, governor_list)
		if (!strncasecmp(str, gov->name, RETEN_NAME_LEN))
			return gov;

	return NULL;
}

/*
 * reten_switch_governor - changes the governor
 * @gov: the new target governor
 * Must be called with reten_lock acquired.
 */
static int reten_switch_governor(struct reten_governor *gov)
{
	int i;
	int ret = 0;

	if (!gov)
		return -EINVAL;

	if (gov == reten_curr_governor)
		return 0;

	cpuidle_pause_and_lock();
	if (reten_curr_governor) {
		for_each_possible_cpu(i)
			reten_disable_device(i);
		reten_curr_governor->reten_enabled = false;
	}
	reten_curr_governor = gov;
	for_each_possible_cpu(i) {
		ret = reten_enable_device(i);
		if (ret)
			break;
	}
	if (!ret)
		reten_curr_governor->reten_enabled = true;
	cpuidle_resume_and_unlock();
	pr_info("[mtk-gov] reten: using governor %s, rating=%u\n", gov->name, gov->rating);

	return ret;
}

int reten_register_governor(struct reten_governor *gov)
{
	int ret = -EEXIST;

	mutex_lock(&reten_lock);
	if (reten_find_governor(gov->name) == NULL) {
		ret = 0;
		list_add_tail(&gov->governor_list, &reten_governors);
		if (!reten_curr_governor || (reten_curr_governor->rating < gov->rating))
			reten_switch_governor(gov);
	}
	mutex_unlock(&reten_lock);

	return ret;
}

bool reten_get_status(void)
{
	if (!reten_curr_governor)
		return false;

	return reten_curr_governor->reten_enabled;
}

void reten_set_status(uint32_t en)
{
	int i;
	int ret = 0;

	if (!reten_curr_governor ||
	    reten_curr_governor->reten_enabled == !!en)
		return;

	cpuidle_pause_and_lock();
	if (!!en) {
		for_each_possible_cpu(i) {
			ret = reten_enable_device(i);
			if (ret)
				break;
		}
	}
	if (!ret)
		reten_curr_governor->reten_enabled = !!en;
	cpuidle_resume_and_unlock();
}

int __init reten_gov_init(void)
{
	struct device_node *devnp = NULL;
	const char *version = NULL;
	int ret = 0;

	devnp = of_find_compatible_node(NULL, NULL, "mediatek,mtk-lpm");
	if (devnp) {
		of_property_read_string(devnp, "retention-gov-version", &version);
		of_node_put(devnp);
		if (version)
			pr_info("[mtk-gov] cpu retention gov version = %s\n", version);
		else {
			pr_info("[mtk-gov] dts find retention-gov-version fail\n");

			return -EINVAL;
		}
	}
	if (!strcmp(version, "v1"))
		ret = v1_governor_init();
	else if (!strcmp(version, "v2"))
		ret = v2_governor_init();
	else
		ret = -EINVAL;

	if (ret) {
		pr_info("[mtk-gov] cpu retention gov init fail\n");

		return ret;
	}

	reten_gov_fs_init();

	pr_info("[mtk-gov] cpu retention gov init done\n");

	return ret;
}


