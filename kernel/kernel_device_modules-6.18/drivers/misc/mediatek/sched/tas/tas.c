// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <linux/sched.h>
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/cpumask.h>
#include <linux/cpufreq.h>
#include <sched/sched.h>
#include "common.h"
#include "eas_plus.h"
#include "vip.h"
#include "cpufreq.h"
#include "balance.h"
#include "util/cpu_util.h"
#include "sched_trace.h"
#include "hal_cpu.h"
#include "tas.h"

static const char *tas_rotate_ret_str[MAX_TAS_ROTATE_REASON] = {
	[ROTATE_SUCCESS]         = "ROTATE_SUCCESS",
	[FORCE_DISABLE_ROTATE]   = "FORCE_DISABLE_ROTATE",
	[NOT_FAIR_TASK]          = "NOT_FAIR_TASK",
	[CPU_NOT_ON]             = "CPU_NOT_ON",
	[TASK_AFFINITY_MISMATCH] = "TASK_AFFINITY_MISMATCH",
	[TASK_NOT_MISFIT]        = "TASK_NOT_MISFIT",
};

static atomic_t ignore_sched_softirq;
static unsigned long latest_check_ignore_ts;
DEFINE_KNOB(sched_tas_rotate_enable, true);

static int sched_softirq_lb_force_enable = -1;
void set_sched_softirq_lb_force_enable(int val)
{
	sched_softirq_lb_force_enable = val;
	sched_knob_changed(val, "softirq_lb_force_enable");
}
EXPORT_SYMBOL(set_sched_softirq_lb_force_enable);

int get_sched_softirq_lb_force_enable(void)
{
	return sched_softirq_lb_force_enable;
}
EXPORT_SYMBOL(get_sched_softirq_lb_force_enable);

static bool should_tas_rotate(void)
{
	unsigned int cpu, busy_cpu = UINT_MAX;
	unsigned int busy_num = 0;
	unsigned long busy_util = 0, other_util = 0;
	struct cpumask *max_cap_cpus;

	if (!is_sched_tas_rotate_enable())
		return false;

	max_cap_cpus = get_gear_cpumask(num_sched_clusters - 1);
	if (cpumask_weight(max_cap_cpus) <= 1)
		return false;

	for_each_cpu(cpu, max_cap_cpus) {
		if (!available_idle_cpu(cpu)) {
			busy_cpu = cpu;
			busy_num++;
		}
	}
	if (busy_num != 1)
		return false;

	for_each_cpu(cpu, cpu_active_mask) {
		if (cpu == busy_cpu)
			busy_util += READ_ONCE(cpu_rq(cpu)->cfs.avg.util_avg);
		else
			other_util += READ_ONCE(cpu_rq(cpu)->cfs.avg.util_avg);
	}
	if (busy_util <= 1000 || busy_util >> 3 <= other_util)
		return false;

	return true;
}

static bool task_is_misfit(struct rq *rq, struct task_struct *p)
{
	unsigned int cpu = rq->cpu;
	unsigned long util, cap;

	if (rq->misfit_task_load)
		return true;

	if (arch_scale_cpu_capacity(cpu) != p->max_allowed_capacity)
		return false;

	util = clamp(task_util_est(p), uclamp_rq_get(rq, UCLAMP_MIN), uclamp_rq_get(rq, UCLAMP_MAX));
	cap = mtk_get_actual_cpu_capacity(cpu);

	return !fits_capacity(util, cap, 1280);
}

static int tas_force_rotate(struct cpu_thermal_irq *info)
{
	int ret = ROTATE_SUCCESS;
	int src_cpu = info->src_cpu;
	int dst_cpu = info->dst_cpu;
	struct rq *src_rq = cpu_rq(src_cpu);
	struct rq *dst_rq = cpu_rq(dst_cpu);
	struct task_struct *p = cpu_curr(src_cpu);

	if (!is_sched_tas_rotate_enable()) {
		ret = FORCE_DISABLE_ROTATE;
		goto out;
	}

	if (!p || !fair_policy(p->policy)) {
		ret = NOT_FAIR_TASK;
		goto out;
	}

	if (!cpu_active(src_cpu) || cpu_paused(src_cpu) ||
		!cpu_active(dst_cpu) || cpu_paused(dst_cpu)) {
		ret = CPU_NOT_ON;
		goto out;
	}

	if (!cpumask_test_cpu(dst_cpu, p->cpus_ptr)) {
		ret = TASK_AFFINITY_MISMATCH;
		goto out;
	}

	if (!task_is_misfit(src_rq, p)) {
		ret = TASK_NOT_MISFIT;
		goto out;
	}

	migrate_running_task(dst_cpu, p, src_rq, MIGR_THERMAL_PUSH_MISFIT_RUNNING);

out:
	if (trace_sched_thermal_rotate_enabled()) {
		int pid = p ? p->pid : -1;
		int prio = p ? p->prio : -1;
		const struct cpumask *mask = p ? p->cpus_ptr : cpu_present_mask;

		trace_sched_thermal_rotate(pid, prio, mask, src_rq, dst_rq, tas_rotate_ret_str[ret]);
	}

	return ret;
}

bool is_tas_ignore_sched_softirq(void)
{
	int force = get_sched_softirq_lb_force_enable();

	return (force >= 0 ? !force : !!atomic_read(&ignore_sched_softirq));
}

void tas_sched_tick(void)
{
	bool flag;

	if (time_before(jiffies, latest_check_ignore_ts))
		return;

	flag = should_tas_rotate();
	if (is_tas_ignore_sched_softirq() != flag)
		atomic_set(&ignore_sched_softirq, flag);
	latest_check_ignore_ts = jiffies + (HZ >> 1);
}

void tas_init(void)
{
	register_hal_cpu_recv_thermal_irq_cb(tas_force_rotate);
}

void tas_exit(void)
{
	unregister_hal_cpu_recv_thermal_irq_cb(tas_force_rotate);
}
