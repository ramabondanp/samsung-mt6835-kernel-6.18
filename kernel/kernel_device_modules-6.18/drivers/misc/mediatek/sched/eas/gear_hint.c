// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include <linux/sched.h>
#include <linux/sched/cputime.h>
#include <sched/sched.h>

#include "common.h"
#include "eas_plus.h"
#include "group.h"
#include "vip.h"

#include "sched_trace.h"

bool gear_hints_enable;

void init_gear_hints(void)
{
	gear_hints_enable = sched_gear_hints_enable_get();
}

/*default value: gear_start = -1, num_gear = -1, reverse = 0 */
bool gear_hints_from_user(struct task_gear_hints *ghts)
{
	if (ghts->gear_start >= 0)
		return true;

	if (ghts->num_gear > 0 && ghts->num_gear <= num_sched_clusters)
		return true;

	if (ghts->reverse)
		return true;

	return false;
}

void mtk_get_gear_indicies(struct task_struct *p, int *order_index, int *end_index,
		int *reverse, bool is_vip)
{
	struct task_gear_hints *ghts =
			&((struct mtk_task *)android_task_vendor_data(p))->gear_hints;
	int max_num_gear = -1;

	if (num_sched_clusters <= 1)
		goto out;

#if IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
	/* group based prefer MCPU */
	if (gear_hints_enable && !gear_hints_from_user(ghts) && group_get_gear_hint(p)) {
		*order_index = 1;
		*reverse = 1;
		*end_index = 0;
		goto out;
	}
#endif // CONFIG_MTK_SCHED_FAST_LOAD_TRACKING

	/* task has customized gear prefer */
	if (gear_hints_enable && ghts->gear_start >= 0)
		*order_index = ghts->gear_start;
#if IS_ENABLED(CONFIG_MTK_PRIO_TASK_CONTROL)
	else if (prio_ctrl_is_low_prio_task(p))
		*order_index = 0;
	else if (prio_ctrl_is_high_prio_task(p))
		*order_index = 1;
#endif
	else if ( !(gear_hints_enable
				&& ghts->gear_start < 0
				&& is_vip
				&& vip_in_gh)) {
		int i;

		for (i = 0; i < num_sched_clusters - 1; i++) {
			if (task_demand_fits(p, cpumask_first(&cpu_array[i][0][0])))
				break;
		}

		*order_index = i;
	} else
		*order_index = 0;

	if (gear_hints_enable)
		*reverse = ghts->reverse;
	else
		*reverse = 0;

	if (gear_hints_enable && *reverse)
		max_num_gear = *order_index + 1;
	else
		max_num_gear = num_sched_clusters - *order_index;

	if (gear_hints_enable && ghts->num_gear > 0 && ghts->num_gear <= max_num_gear)
		*end_index = ghts->num_gear - 1;
	else
		*end_index = max_num_gear - 1;

out:
	if (trace_sched_get_gear_indices_enabled())
		trace_sched_get_gear_indices(p, uclamp_task_util(p), gear_hints_enable,
			ghts->gear_start, ghts->num_gear, ghts->reverse,
			num_sched_clusters, max_num_gear, *order_index, *end_index, *reverse);
}

bool get_gear_hints(void)
{
	return gear_hints_enable;
}

static void __get_gear_indices(struct task_struct *p, int *gear_start, int *num_gear, int *reverse)
{
	struct task_gear_hints *ghts = &((struct mtk_task *)android_task_vendor_data(p))->gear_hints;

	*gear_start = ghts->gear_start;
	*num_gear = ghts->num_gear;
	*reverse = ghts->reverse;
}

int get_gear_indices(int pid, int *gear_start, int *num_gear, int *reverse)
{
	struct task_struct *p;
	int ret = 0;

	/* check feature is enabled */
	if (!gear_hints_enable)
		return ret;

	scoped_guard(rcu) {
		p = find_task_by_vpid(pid);
		if (!p)
			goto done;
		get_task_struct(p);
		__get_gear_indices(p, gear_start, num_gear, reverse);
		put_task_struct(p);
		ret = 1;
	}

done:
	return ret;
}
EXPORT_SYMBOL_GPL(get_gear_indices);

static void __set_gear_indices(struct task_struct *p, int gear_start, int num_gear, int reverse)
{
	struct task_gear_hints *ghts = &((struct mtk_task *)android_task_vendor_data(p))->gear_hints;

	ghts->gear_start = gear_start;
	ghts->num_gear   = num_gear;
	ghts->reverse    = reverse;
}

int set_gear_indices(int pid, int gear_start, int num_gear, int reverse)
{
	struct task_struct *p;
	int ret = 0;

	/* check feature is enabled */
	if (!gear_hints_enable)
		return ret;

	/* check gear_start validity */
	if (gear_start < -1 || gear_start > num_sched_clusters-1)
		return ret;

	/* check num_gear validity */
	if ((num_gear != -1 && num_gear < 1) || num_gear > num_sched_clusters)
		return ret;

	/* check num_gear validity */
	if (reverse < 0 || reverse > 1)
		return ret;

	scoped_guard(rcu) {
		p = find_task_by_vpid(pid);
		if (!p)
			goto done;
		get_task_struct(p);
		__set_gear_indices(p, gear_start, num_gear, reverse);
		put_task_struct(p);
		ret = 1;
	}

done:
	return ret;
}
EXPORT_SYMBOL_GPL(set_gear_indices);

int unset_gear_indices(int pid)
{
	struct task_struct *p;
	int ret = 0;

	/* check feature is enabled */
	if (!gear_hints_enable)
		return ret;

	scoped_guard(rcu) {
		p = find_task_by_vpid(pid);
		if (!p)
			goto done;
		get_task_struct(p);
		__set_gear_indices(p, GEAR_HINT_UNSET, GEAR_HINT_UNSET, 0);
		put_task_struct(p);
		ret = 1;
	}

done:
	return ret;
}
EXPORT_SYMBOL_GPL(unset_gear_indices);
