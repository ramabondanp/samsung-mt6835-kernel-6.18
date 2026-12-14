// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2025 MediaTek Inc.
 */

#include <linux/spinlock.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/sched/signal.h>
#include <uapi/linux/sched/types.h>
#include <linux/cpumask.h>
#include <linux/of.h>
#include <kernel/sched/sched.h>
#include <include/trace/events/task.h>

#include <common.h>
#include "vip_engine_loom.h"
#include "vip_engine_sysfs.h"
#include "eas/eas_plus.h"
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
#include "eas/vip.h"
#endif
#if IS_ENABLED(CONFIG_MTK_CORE_CTL)
#include "core_ctl/core_ctl.h"
#endif
#if IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
/* #include "sched/flt/flt.h" */
#endif

#include "trace_vip_engine.h"

#define MAX_LOOM_BUF_SIZE 4
#define HWCODE_IDX		20
#define SEGMENT_IDX		30

/* Loom-related global variables */
static DEFINE_RAW_SPINLOCK(loom_affinity_lock);
static atomic_t vip_loom_select_cfg;
#if IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
static atomic_t vip_loom_flt_cfg;
static int flt_orig_mode = -1;
#endif
static atomic_t loom_cpu_dedicated_enable;
static atomic_t loom_aff_ctl_enable = ATOMIC_INIT(1);

struct tracepoints_table {
	const char *name;
	void *func;
	struct tracepoint *tp;
	bool registered;
};

static struct affinity_data_node loom_rec_buffer[MAX_LOOM_BUF_SIZE];

/* Function pointers */
int  (*loom_set_cpus_allowed_ptr_by_kernel_fp)(struct task_struct *p, const struct cpumask *new_mask) = NULL;
EXPORT_SYMBOL(loom_set_cpus_allowed_ptr_by_kernel_fp);

enum {
	DEBUG_DISABLE = 0,
	DEBUG_ENABLE,
	DEBUG_MODE_CNT
};

static int loom_debug_mode = DEBUG_DISABLE;
module_param_named(loom_debug_mode, loom_debug_mode, int, 0600);

#define loom_debug(x...)		\
	do {				\
		if (loom_debug_mode == DEBUG_ENABLE)	\
			pr_info(x);	\
	} while (0)

/* Structure definitions */
struct devinfo_tag {
	u32 data_size;
	u32 data[300];
};

/* Define loom_support_rule structure */
struct loom_support_rule {
	u32 hwcode;
	u32 segment_mask;   /* 0x00 = don't care */
};

/*
 * get_devinfo - Get device information
 *
 * This function retrieves device information from the device tree.
 *
 * Return: Pointer to device information structure, or NULL if not found
 */
static const struct devinfo_tag *get_devinfo(void)
{
	static const struct devinfo_tag *tags;
	static bool initialized;

	if (likely(initialized))
		return tags;

	if (!initialized) {
		struct device_node *np;

		np = of_find_node_by_path("/chosen");
		if (np) {
			tags = (struct devinfo_tag *) of_get_property(np, "atag,devinfo", NULL);
			of_node_put(np);
		}
		initialized = true;
	}

	return tags;
}

/*
 * is_device_support_loom - Check if the device supports Loom functionality
 *
 * This function checks if the current device supports Loom functionality
 * based on hardware code and segment information.
 *
 * Return: true if the device supports Loom, false otherwise
 */

static bool is_device_support_loom(void)
{
	static const struct loom_support_rule rules[] = {
		{ 0x1471, 0x00 },
		{ 0x6899, 0x08 },
		{ 0x1529, 0x00 },
	};

	const struct devinfo_tag *tags;
	size_t i;

	tags = get_devinfo();
	if (!tags) {
		pr_info("%s: devinfo property missing\n", __func__);
		return false;
	}

	for (i = 0; i < ARRAY_SIZE(rules); i++) {
		if (tags->data[HWCODE_IDX] != rules[i].hwcode)
			continue;

		if (!rules[i].segment_mask ||
		    (tags->data[SEGMENT_IDX] & rules[i].segment_mask))
			return true;
	}
	return false;
}

/*
 * This function influences the fair scheduler's CPU selection for VIP tasks.
 * If the task is not a VIP task and vip_loom_select_cfg is set, it sets the
 * flag to ORIGINAL_PATH to use the original CPU selection path.
 */
void vip_loom_select_task_rq_fair(struct task_struct *p, int *target_cpu, int *flag)
{
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
	int vip_prio = get_vip_task_prio(p);
	bool is_vip = prio_is_vip(vip_prio, NOT_VIP);

	if (is_vip)
		return;
#endif

	if (atomic_read(&vip_loom_select_cfg))
		*flag = ORIGINAL_PATH;
}

/*
 * vip_loom_select_cfg_apply - Apply Loom selection configuration
 * @val: Value to set (0 to disable, non-zero to enable)
 * @caller_id: ID of the caller
 *
 * This function applies the Loom selection configuration based on the
 * provided value and caller ID.
 *
 * Return: 0 on success, -EINVAL if the device doesn't support Loom or
 *         if the parameters are invalid
 */
int vip_loom_select_cfg_apply(int val, int caller_id)
{
	if (!is_device_support_loom())
		return -EINVAL;

	if (val < 0 || caller_id < 0 || caller_id >= VIPE_MAX_TYPE)
		return -EINVAL;

	atomic_set(&vip_loom_select_cfg, !!val);

	trace_vip_loom("select_cfg", !!val, caller_id_desc[caller_id]);

	return 0;
}
EXPORT_SYMBOL(vip_loom_select_cfg_apply);

#if IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
/*
 * vip_loom_flt_cfg_apply - Apply Fast Load Tracking configuration for Loom
 * @val: Value to set (0 to disable, non-zero to enable)
 * @caller_id: ID of the caller
 *
 * This function applies the Fast Load Tracking configuration for Loom
 * based on the provided value and caller ID.
 *
 * Return: 0 on success, -EINVAL if the device doesn't support Loom or
 *         if the parameters are invalid
 */
int vip_loom_flt_cfg_apply(int val, int caller_id)
{
	if (!is_device_support_loom()){
		pr_info("Loom is not supported on this device\n");
		return -EINVAL;
	}

	if (val < 0 || caller_id < 0 || caller_id >= VIPE_MAX_TYPE)
		return -EINVAL;

	atomic_set(&vip_loom_flt_cfg, !!val);

	if (atomic_read(&vip_loom_flt_cfg) && flt_get_mode() != FLT_MODE_0) {
		if (flt_orig_mode == -1)
			flt_orig_mode = flt_get_mode();
		flt_set_mode(FLT_MODE_0);
	} else if (!atomic_read(&vip_loom_flt_cfg) && flt_get_mode() != flt_orig_mode) {
		if (flt_orig_mode != -1)
			flt_set_mode(flt_orig_mode);
	}

	trace_vip_loom("flt_cfg", !!val, caller_id_desc[caller_id]);

	return 0;
}
EXPORT_SYMBOL(vip_loom_flt_cfg_apply);
#endif

#if IS_ENABLED(CONFIG_MTK_CORE_CTL)
/*
 * loom_set_affinity - Set CPU affinity for a task
 * @pid: Process ID of the task
 * @aff_cpu: CPU to set affinity to, or LOOM_NO_AFFINITY to unset
 *
 * This function sets the CPU affinity for a task with the specified PID.
 * If aff_cpu is LOOM_NO_AFFINITY, it unsets the affinity.
 *
 * Return: 0 on success, negative error code on failure
 */
static int loom_set_affinity(int pid, int aff_cpu)
{
	struct task_struct *p;
	struct cpumask aff_mask;
	int cpu = 0, ret = 0;

	if (!atomic_read(&loom_cpu_dedicated_enable))
		return -EINVAL;

	if (pid < 0 || pid >= PID_MAX_DEFAULT)
		return -EINVAL;

	if (aff_cpu >= MAX_NR_CPUS || aff_cpu < LOOM_NO_AFFINITY)
		return -EINVAL;

	cpumask_clear(&aff_mask);

	/* Unset affinity */
	if (aff_cpu == LOOM_NO_AFFINITY) {
		for_each_possible_cpu(cpu)
			cpumask_set_cpu(cpu, &aff_mask);
	} else
		cpumask_set_cpu(aff_cpu, &aff_mask);

	/* find task struct by pid */
	rcu_read_lock();
	p = find_task_by_vpid(pid);
	if (!p) {
		rcu_read_unlock();
		return -ESRCH;
	}

	/* prevent p going away */
	get_task_struct(p);
	rcu_read_unlock();

	/* task not allowed to set affinity */
	if (p->flags & PF_NO_SETAFFINITY) {
		ret = -EINVAL;
		goto out_put_task;
	}

	if (loom_set_cpus_allowed_ptr_by_kernel_fp)
		ret = loom_set_cpus_allowed_ptr_by_kernel_fp(p, &aff_mask);
	else
		ret = set_cpus_allowed_ptr(p, &aff_mask);

out_put_task:
	put_task_struct(p);
	return ret;
}

/*
 * loom_unset_affinity_buf - Unset affinity for a task in the buffer
 * @index: Index in the buffer
 *
 * This function unsets the affinity for a task in the buffer at the
 * specified index.
 *
 * Return: 0 on success, negative error code on failure
 */
static int loom_unset_affinity_buf(unsigned int index)
{
	int ret = 0;
	unsigned long flags;
	int pid, cpu;

	raw_spin_lock_irqsave(&loom_affinity_lock, flags);
	pid = loom_rec_buffer[index].pid;
	cpu = loom_rec_buffer[index].aff_cpu;
	loom_rec_buffer[index].pid = LOOM_NO_TASK;
	loom_rec_buffer[index].aff_cpu = LOOM_NO_AFFINITY;
	raw_spin_unlock_irqrestore(&loom_affinity_lock, flags);

	if (cpu != LOOM_NO_AFFINITY) {
		ret = core_ctl_force_pause_request(cpu, false, LOOM_FORCE_PAUSE);
		if (ret < 0) {
			loom_debug("%s: Fail to reset buffer[%u] with force resume CPU#%d.",
				__func__, index, cpu);
			return ret;
		}
	}

	if (pid != LOOM_NO_TASK) {
		ret = loom_set_affinity(pid, LOOM_NO_AFFINITY);
		if (ret < 0) {
			loom_debug("%s: Fail to reset buffer[%u] with pid=%d affinity.",
				__func__, index, pid);
			return ret;
		}
	}

	return ret;
}

/*
 * loom_update_affinity_buf - Update the affinity buffer
 * @pid: Process ID to set affinity for
 * @aff_cpu: CPU to set affinity to
 *
 * This function updates the affinity buffer with the specified PID and CPU.
 *
 * Return: 0 on success, negative error code on failure
 */
static int loom_update_affinity_buf(int pid, int aff_cpu)
{
	int ret = 0;
	unsigned long flags;
	unsigned int now_update_idx;
	static unsigned int update_idx;

	raw_spin_lock_irqsave(&loom_affinity_lock, flags);
	now_update_idx = update_idx;
	update_idx = (update_idx + 1) % MAX_LOOM_BUF_SIZE;
	raw_spin_unlock_irqrestore(&loom_affinity_lock, flags);

	/* remove old PID and CPU affinity with buffer */
	ret = loom_unset_affinity_buf(now_update_idx);

	/* update buffer */
	raw_spin_lock_irqsave(&loom_affinity_lock, flags);
	loom_rec_buffer[now_update_idx].pid = pid;
	loom_rec_buffer[now_update_idx].aff_cpu = aff_cpu;
	raw_spin_unlock_irqrestore(&loom_affinity_lock, flags);

	ret = core_ctl_force_pause_request(aff_cpu, true, LOOM_FORCE_PAUSE);
	if (ret < 0) {
		raw_spin_lock_irqsave(&loom_affinity_lock, flags);
		loom_rec_buffer[now_update_idx].pid = LOOM_NO_TASK;
		loom_rec_buffer[now_update_idx].aff_cpu = LOOM_NO_AFFINITY;
		raw_spin_unlock_irqrestore(&loom_affinity_lock, flags);
		loom_debug("%s: Fail to set pid=%d into record buffer[%u] with CPU#%d, reset it.\n",
			__func__ , pid, now_update_idx, aff_cpu);
	} else {
		loom_debug("%s: Success to set pid=%d into record buffer[%u] with CPU#%d\n",
			__func__ , pid, now_update_idx, aff_cpu);
	}

	return ret;
}

/*
	* loom_specify_pause - Specify a CPU to pause for a task
	* @pid: Process ID of the task
	* @aff_cpu: CPU to set affinity to
	*
	* This function specifies a CPU to pause for a task with the specified PID.
	* It updates the affinity buffer and sets the task's affinity to the specified CPU.
	*
	* Return: 0 on success, negative error code on failure
	*/
static int loom_specify_pause(int pid, int aff_cpu)
{
	unsigned long flags;
	int i, ret = 0;
	bool dup_set = false;
	int rec_pid[MAX_LOOM_BUF_SIZE], rec_aff_cpu[MAX_LOOM_BUF_SIZE];
	int tmp_pid, tmp_aff_cpu;

	if ((aff_cpu >= MAX_NR_CPUS) || (aff_cpu < LOOM_NO_AFFINITY) || aff_cpu == 0)
		return -EINVAL;

	if (pid < 0 || pid >= PID_MAX_DEFAULT)
		return -EINVAL;

	/* check already assigned CPU */
	raw_spin_lock_irqsave(&loom_affinity_lock, flags);
	for(i=0; i<MAX_LOOM_BUF_SIZE; i++) {
		tmp_pid = loom_rec_buffer[i].pid;
		tmp_aff_cpu = loom_rec_buffer[i].aff_cpu;

		if (tmp_aff_cpu == LOOM_NO_AFFINITY)
			continue;

		if (tmp_aff_cpu == aff_cpu) {
			/* set already setting again */
			if (tmp_pid == pid) {
				dup_set = true;
				break;
			}

			pr_info("%s: CPU#%d is already bound to pid=%d\n",
				__func__, tmp_aff_cpu, tmp_pid);
			ret = -EINVAL;
			break;
		}
	}
	raw_spin_unlock_irqrestore(&loom_affinity_lock, flags);
	if (dup_set) {
		ret = core_ctl_force_pause_request(aff_cpu, true, LOOM_FORCE_PAUSE);
		goto print_log;
	}
	/* CPU already been bound or force paused */
	if (ret < 0)
		return ret;

	/* remove existing pid node */
	for(i=0; i<MAX_LOOM_BUF_SIZE; i++) {
		raw_spin_lock_irqsave(&loom_affinity_lock, flags);
		tmp_pid = loom_rec_buffer[i].pid;
		tmp_aff_cpu = loom_rec_buffer[i].aff_cpu;
		raw_spin_unlock_irqrestore(&loom_affinity_lock, flags);

		if (tmp_pid == pid)
			ret = loom_unset_affinity_buf(i);
	}

	/* Add new node to buffer */
	if (aff_cpu != LOOM_NO_AFFINITY)
		ret = loom_update_affinity_buf(pid, aff_cpu);

print_log:
	for(i=0; i<MAX_LOOM_BUF_SIZE; i++) {
		raw_spin_lock_irqsave(&loom_affinity_lock, flags);
		rec_pid[i] = loom_rec_buffer[i].pid;
		rec_aff_cpu[i] = loom_rec_buffer[i].aff_cpu;
		raw_spin_unlock_irqrestore(&loom_affinity_lock, flags);
	}

	trace_loom_bind_to_specify_cpu(atomic_read(&loom_cpu_dedicated_enable),
		rec_pid, rec_aff_cpu, dup_set, ret);
	return ret;
}

/*
 * loom_ctask_cpu_dedicated - Set CPU dedication (enable/disable)
 * @val: Value to set (0 to disable, non-zero to enable)
 * @caller_id: ID of the caller
 *
 * This function sets the CPU dedication based on the provided value and caller ID.
 *
 * Return: 0 on success, -EINVAL if the device doesn't support Loom or
 *         if the parameters are invalid
 */
int loom_ctask_cpu_dedicated(int pid, int aff_cpu)
{
	int ret = 0;

	if (!is_device_support_loom())
		return -EINVAL;

	if (!atomic_read(&loom_cpu_dedicated_enable))
		return -EINVAL;

	ret = loom_specify_pause(pid, aff_cpu);
	if (ret < 0)
		return ret;

	ret = loom_set_affinity(pid, aff_cpu);
	/* rollback force pause */
	if (ret < 0) {
		loom_specify_pause(pid, LOOM_NO_AFFINITY);
		loom_debug("%s: Pause CPU#%d success, but bound affinity pid=%d fail.\n",
			__func__ , aff_cpu, pid);
	}

	return ret;
}
EXPORT_SYMBOL(loom_ctask_cpu_dedicated);

/*
	* loom_force_pause - Force pause a CPU
	* @cpu: CPU to pause
	* @pause: true to pause, false to resume
	*
	* This function forces a CPU to pause or resume based on the provided
	* parameters.
	*
	* Return: 0 on success, negative error code on failure
	*/
int loom_force_pause(int cpu, bool pause)
{
	int i, ret = 0;
	unsigned long flags;
	int tmp_pid, tmp_aff_cpu;

	if (!is_device_support_loom())
		return -EINVAL;

	if (!atomic_read(&loom_cpu_dedicated_enable))
		return -EINVAL;

	/* Not allow to force pause CPU0 */
	if ((cpu >= MAX_NR_CPUS) || (cpu <= 0))
		return -EINVAL;

	/* Unset all already set combination with this CPU */
	for (i=0; i<MAX_LOOM_BUF_SIZE; i++) {
		raw_spin_lock_irqsave(&loom_affinity_lock, flags);
		tmp_pid = loom_rec_buffer[i].pid;
		tmp_aff_cpu = loom_rec_buffer[i].aff_cpu;
		raw_spin_unlock_irqrestore(&loom_affinity_lock, flags);

		if (tmp_aff_cpu == cpu)
			ret = loom_unset_affinity_buf(i);
	}

	/* Add new node to buffer, without pid */
	if (pause) {
		ret = loom_update_affinity_buf(LOOM_NO_TASK, cpu);
		if (ret == 0)
			loom_debug("%s: Loom force pause success with CPU#%d\n", __func__ , cpu);
	} else
		loom_debug("%s: Loom force resume success with CPU#%d\n", __func__ , cpu);

	return ret;
}
EXPORT_SYMBOL(loom_force_pause);

/*
	* loom_cpu_dedicated - Set CPU dedication
	* @val: Value to set (0 to disable, non-zero to enable)
	*
	* This function sets the CPU dedication based on the provided value
	*
	* Return: 0 on success, -EINVAL if the device doesn't support Loom or
	*         if the parameters are invalid
	*/
int loom_cpu_dedicated(unsigned int enable)
{
	int i;
	int ret = 0;
	unsigned int old_val = atomic_read(&loom_cpu_dedicated_enable);
	unsigned int new_val;

	if (!is_device_support_loom())
		return -EINVAL;

	/* disable loom affinity feature */
	if (enable == 0) {
		for(i=0; i<MAX_LOOM_BUF_SIZE; i++)
			ret = loom_unset_affinity_buf(i);
	}

	atomic_set(&loom_cpu_dedicated_enable, enable);
	new_val = atomic_read(&loom_cpu_dedicated_enable);

	pr_info("%s: enable from %u to %u\n",
		 __func__, old_val, new_val);

	return ret;
}
EXPORT_SYMBOL(loom_cpu_dedicated);

int loom_aff_ctl(unsigned int enable)
{
	unsigned int old_val = atomic_read(&loom_aff_ctl_enable);
	unsigned int new_val;

	if (enable > 1)
		return -EINVAL;

	atomic_set(&loom_aff_ctl_enable, enable);
	new_val = atomic_read(&loom_aff_ctl_enable);

	pr_info("%s: loom affinity control enable from %u to %u\n",
		 __func__, old_val, new_val);

	return 0;
}
EXPORT_SYMBOL(loom_aff_ctl);

static int set_loom_aff_ctl_enable(const char *buf, const struct kernel_param *kp)
{
	int retval = 0, val = 0;

	retval = kstrtouint(buf, 0, &val);

	if (retval)
		return -EINVAL;

	retval = loom_aff_ctl(!!val);

	return retval;
}

static int get_loom_aff_ctl_enable(char *buffer, const struct kernel_param *kp)
{
	int len = 0;

	return scnprintf(buffer + len, PAGE_SIZE - len,
		"loom_aff_ctl_enable=%u\n", atomic_read(&loom_aff_ctl_enable));
}

static const struct kernel_param_ops loom_aff_ctl_enable_ops = {
	.set = set_loom_aff_ctl_enable,
	.get = get_loom_aff_ctl_enable,
};
module_param_cb(loom_aff_ctl_enable, &loom_aff_ctl_enable_ops, NULL, 0664);
MODULE_PARM_DESC(loom_aff_ctl_enable, "Enable or disable affinity control");

static unsigned int cpumask_to_uint(const cpumask_t *mask)
{
	if (mask)
		return (unsigned int)cpumask_bits(mask)[0];
	return 0;
}

static void loom_sched_process_fork(void *data, struct task_struct *parent, struct task_struct *child)
{
	unsigned long flags;
	int i;

	if (!atomic_read(&loom_cpu_dedicated_enable) || !atomic_read(&loom_aff_ctl_enable))
		return;

	/* check dedicated CPU for new task */
	raw_spin_lock_irqsave(&loom_affinity_lock, flags);
	for(i=0; i<MAX_LOOM_BUF_SIZE; i++) {
		if (loom_rec_buffer[i].pid == parent->pid) {
			cpumask_setall(&child->cpus_mask);
			child->cpus_ptr = &child->cpus_mask;
			child->nr_cpus_allowed = cpumask_weight(&child->cpus_mask);
			trace_loom_affinity_ctl(parent->pid, loom_rec_buffer[i].aff_cpu,
				child->pid, cpumask_to_uint(child->cpus_ptr));
			break;
		}
	}
	raw_spin_unlock_irqrestore(&loom_affinity_lock, flags);
}

#define FOR_EACH_INTEREST(i) \
	for (i = 0; i < sizeof(loom_tracepoints) / sizeof(struct tracepoints_table); i++)

struct tracepoints_table loom_tracepoints[] = {
	{.name = "sched_process_fork", .func = loom_sched_process_fork},
};

static void lookup_tracepoints(struct tracepoint *tp, void *ignore)
{
	int i;

	FOR_EACH_INTEREST(i) {
		if (strcmp(loom_tracepoints[i].name, tp->name) == 0)
			loom_tracepoints[i].tp = tp;
	}
}

static void tracepoint_cleanup(void)
{
	int i;

	FOR_EACH_INTEREST(i) {
		if (loom_tracepoints[i].registered) {
			tracepoint_probe_unregister(
				loom_tracepoints[i].tp,
				loom_tracepoints[i].func, NULL);
			loom_tracepoints[i].registered = false;
		}
	}
}

static int init_tracepoints(void)
{
	int i = 0, ret = 0;

	FOR_EACH_INTEREST(i) {
		if (loom_tracepoints[i].tp == NULL) {
			pr_info("[LOOM] %s: invalid register trace-name=%s\n", __func__, loom_tracepoints[i].name);
			tracepoint_cleanup();
			return -1;
		}
	}

	FOR_EACH_INTEREST(i) {
		ret = tracepoint_probe_register(loom_tracepoints[i].tp, loom_tracepoints[i].func,  NULL);
		if (ret) {
			pr_info("[LOOM] %s: invalid activate trace-name=%s\n", __func__, loom_tracepoints[i].name);
			continue;
		}
		loom_tracepoints[i].registered = true;
	}
	return ret;
}

void loom_affinity_node_init(void)
{
	unsigned int i;
	unsigned long flags;

	raw_spin_lock_irqsave(&loom_affinity_lock, flags);
	for (i = 0; i < MAX_LOOM_BUF_SIZE; i++) {
		loom_rec_buffer[i].pid = LOOM_NO_TASK;
		loom_rec_buffer[i].aff_cpu = LOOM_NO_AFFINITY;
	}
	raw_spin_unlock_irqrestore(&loom_affinity_lock, flags);

	vip_loom_select_task_rq_fair_hook = vip_loom_select_task_rq_fair;

	for_each_kernel_tracepoint(lookup_tracepoints, NULL);
	init_tracepoints();
}

/* Kernel parameter operations for Loom-related parameters */
static int get_loom_force_pause(char *buffer, const struct kernel_param *kp)
{
	int len = 0;
	unsigned int force_pause_mask = core_ctl_get_force_pause_mask();

	return scnprintf(buffer + len, PAGE_SIZE - len,
		"force_pause_mask=%x\n", force_pause_mask);
}

static const struct kernel_param_ops loom_force_pause_ops = {
	.set = NULL,
	.get = get_loom_force_pause,
};

module_param_cb(loom_force_pause, &loom_force_pause_ops, NULL, 0664);
MODULE_PARM_DESC(loom_force_pause, "get pause mask status ");

static int get_loom_cpu_dedicated_enable(char *buffer, const struct kernel_param *kp)
{
	int len = 0;

	return scnprintf(buffer + len, PAGE_SIZE - len,
		"loom_cpu_dedicated_enable=%u\n", atomic_read(&loom_cpu_dedicated_enable));
}

static const struct kernel_param_ops loom_cpu_dedicated_enable_ops = {
	.set = NULL,
	.get = get_loom_cpu_dedicated_enable,
};

module_param_cb(loom_cpu_dedicated_enable, &loom_cpu_dedicated_enable_ops, NULL, 0664);
MODULE_PARM_DESC(loom_cpu_dedicated_enable, "enable API of loom affinity");

static int get_loom_ctask_cpu_dedicated(char *buffer, const struct kernel_param *kp)
{
	int i, len = 0;
	unsigned long flags;

	raw_spin_lock_irqsave(&loom_affinity_lock, flags);
	for (i = 0; i < MAX_LOOM_BUF_SIZE; i++) {
		len += scnprintf(buffer + len, PAGE_SIZE - len, "buf[%d]: pid=%d, aff_cpu=%d\n",
			i, loom_rec_buffer[i].pid, loom_rec_buffer[i].aff_cpu);
	}
	raw_spin_unlock_irqrestore(&loom_affinity_lock, flags);

	len += scnprintf(buffer + len, PAGE_SIZE - len, "\n");
	return len;
}

static const struct kernel_param_ops loom_ctask_cpu_dedicated_ops = {
	.set = NULL,
	.get = get_loom_ctask_cpu_dedicated,
};

module_param_cb(loom_ctask_cpu_dedicated, &loom_ctask_cpu_dedicated_ops, NULL, 0664);
MODULE_PARM_DESC(loom_ctask_cpu_dedicated, "set pid bind to specify cpu for specify usage");

void loom_affinity_node_exit(void)
{
	tracepoint_cleanup();
}

#endif /* CONFIG_MTK_CORE_CTL */
