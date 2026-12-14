// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2025 MediaTek Inc.
 */

#include <linux/spinlock.h>
#include <linux/mutex.h>
#include <linux/workqueue.h>
#include <linux/slab.h>
#include <linux/sched/signal.h>
#include <uapi/linux/sched/types.h>
#include <drivers/android/binder_internal.h>
#include <kernel/sched/sched.h>

#include <trace/hooks/sched.h>
#include <trace/hooks/binder.h>

#include <common.h>
#include "vip_engine/vip_engine_main.h"
#include "vip_engine_sysfs.h"
#include "vip_engine_binder.h"
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
#include "eas/vip.h"
#endif

#include "trace_vip_engine.h"

/* Define UCLAMP_MIN_VALUE/UCLAMP_MAX_VALUE if not present in kernel 6.12 */
#define UCLAMP_MAX_VALUE	1024
#define UCLAMP_MIN_VALUE	0

/* Binder-related global variables */
static DEFINE_RAW_SPINLOCK(binder_uclamp_lock);
static DEFINE_RAW_SPINLOCK(binder_vipServer_lock);
static pid_t unset_binder_uclamp_pid;
static struct workqueue_struct *uclamp_wq;

/* Binder-related lists */
LIST_HEAD(uclamp_data_head);
LIST_HEAD(vipServer_data_head);

/* Binder-related feature flags */
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
static int binder_vip_inheritance_enable = 1;
static int binder_nonvip_inheritance_enable;
#endif
static int binder_uclamp_inheritance_enable;
static int binder_uclamp_inheritance_enable_authority = 1;
static int binder_vipServer_enable;

/* === binder-related kernel_param_ops and module_param_cb === */
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
// binder_vip_inheritance_enable
static int set_binder_vip_inheritance_enable(const char *buf, const struct kernel_param *kp)
{
	int val, ret;
	ret = kstrtoint(buf, 0, &val);
	if (ret)
		return -EINVAL;
	return enable_binder_vip_inheritance_func(val);
}
static int get_binder_vip_inheritance_enable(char *buffer, const struct kernel_param *kp)
{
	return scnprintf(buffer, PAGE_SIZE, "%d\n", binder_vip_inheritance_enable);
}
static const struct kernel_param_ops binder_vip_inheritance_enable_ops = {
	.set = set_binder_vip_inheritance_enable,
	.get = get_binder_vip_inheritance_enable,
};
module_param_cb(binder_vip_inheritance_enable, &binder_vip_inheritance_enable_ops, &binder_vip_inheritance_enable, 0664);
MODULE_PARM_DESC(binder_vip_inheritance_enable, "Enable or disable binder VIP inheritance");

// binder_nonvip_inheritance_enable
static int set_binder_nonvip_inheritance_enable(const char *buf, const struct kernel_param *kp)
{
	int val, ret;
	ret = kstrtoint(buf, 0, &val);
	if (ret)
		return -EINVAL;
	return enable_binder_nonvip_inheritance_func(val);
}
static int get_binder_nonvip_inheritance_enable(char *buffer, const struct kernel_param *kp)
{
	return scnprintf(buffer, PAGE_SIZE, "%d\n", binder_nonvip_inheritance_enable);
}
static const struct kernel_param_ops binder_nonvip_inheritance_enable_ops = {
	.set = set_binder_nonvip_inheritance_enable,
	.get = get_binder_nonvip_inheritance_enable,
};
module_param_cb(binder_nonvip_inheritance_enable, &binder_nonvip_inheritance_enable_ops, &binder_nonvip_inheritance_enable, 0664);
MODULE_PARM_DESC(binder_nonvip_inheritance_enable, "Enable or disable binder non-VIP inheritance");

// binder_vipServer_enable
static int set_binder_vipServer_enable(const char *buf, const struct kernel_param *kp)
{
	int val, ret;
	ret = kstrtoint(buf, 0, &val);
	if (ret)
		return -EINVAL;
	return enable_binder_vipServer_func(val);
}
static int get_binder_vipServer_enable(char *buffer, const struct kernel_param *kp)
{
	return scnprintf(buffer, PAGE_SIZE, "%d\n", binder_vipServer_enable);
}
static const struct kernel_param_ops binder_vipServer_enable_ops = {
	.set = set_binder_vipServer_enable,
	.get = get_binder_vipServer_enable,
};
module_param_cb(binder_vipServer_enable, &binder_vipServer_enable_ops, &binder_vipServer_enable, 0664);
MODULE_PARM_DESC(binder_vipServer_enable, "Enable or disable binder VIP server");
#endif

// binder_uclamp_inheritance_enable
static int set_binder_uclamp_inheritance_enable(const char *buf, const struct kernel_param *kp)
{
	int val, ret;
	ret = kstrtoint(buf, 0, &val);
	if (ret)
		return -EINVAL;
	return enable_binder_uclamp_inheritance_func(val);
}
static int get_binder_uclamp_inheritance_enable(char *buffer, const struct kernel_param *kp)
{
	return scnprintf(buffer, PAGE_SIZE, "%d\n", binder_uclamp_inheritance_enable);
}
static const struct kernel_param_ops binder_uclamp_inheritance_enable_ops = {
	.set = set_binder_uclamp_inheritance_enable,
	.get = get_binder_uclamp_inheritance_enable,
};
module_param_cb(binder_uclamp_inheritance_enable, &binder_uclamp_inheritance_enable_ops, &binder_uclamp_inheritance_enable, 0664);
MODULE_PARM_DESC(binder_uclamp_inheritance_enable, "Enable or disable binder uclamp inheritance");

// binder_uclamp_inheritance_enable_authority
static int set_binder_uclamp_inheritance_enable_authority(const char *buf, const struct kernel_param *kp)
{
	int val, ret;
	ret = kstrtoint(buf, 0, &val);
	if (ret)
		return -EINVAL;
	return enable_binder_uclamp_inheritance_authority_func(val);
}
static int get_binder_uclamp_inheritance_enable_authority(char *buffer, const struct kernel_param *kp)
{
	return scnprintf(buffer, PAGE_SIZE, "%d\n", binder_uclamp_inheritance_enable_authority);
}
static const struct kernel_param_ops binder_uclamp_inheritance_enable_authority_ops = {
	.set = set_binder_uclamp_inheritance_enable_authority,
	.get = get_binder_uclamp_inheritance_enable_authority,
};
module_param_cb(binder_uclamp_inheritance_enable_authority, &binder_uclamp_inheritance_enable_authority_ops, &binder_uclamp_inheritance_enable_authority, 0664);
MODULE_PARM_DESC(binder_uclamp_inheritance_enable_authority, "Enable or disable binder uclamp inheritance authority");
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
void (*binder_start_vip_inherit_hook)(int, int) = NULL;
EXPORT_SYMBOL(binder_start_vip_inherit_hook);
void (*binder_stop_vip_inherit_hook)(int, int) = NULL;
EXPORT_SYMBOL(binder_stop_vip_inherit_hook);
#endif

/* === turbo_attr initialization === */
static void init_turbo_attr(struct task_struct *p)
{
	struct task_turbo_t *turbo_data = get_task_turbo_t(p);

	turbo_data->vip_prio_backup = 0;
	turbo_data->throttle_time_backup = 0;
	turbo_data->is_uclamp_binder = 0;
	turbo_data->uclamp_binder_cnt = 0;
	turbo_data->uclamp_value_min = 0;
	turbo_data->uclamp_value_max = 0;
	turbo_data->is_binder_vip_server = 0;
	turbo_data->is_binder_vip_server_done = 0;
}

static void probe_android_rvh_prepare_prio_fork(void *ignore, struct task_struct *p)
{
	init_turbo_attr(p);
}

/*
 * sched_attr_work_func - Work function to set scheduler attributes
 * @work: Work structure containing the task and attributes to set
 *
 * This function is executed in a workqueue context to set scheduler attributes
 * for a task, particularly for uclamp values. It checks if the current effective
 * uclamp values match the requested ones, and if not, applies the new values.
 *
 * Owns the task reference taken by set_sched_attr_non_blocking() and releases
 * it on every exit path.
 */
static void sched_attr_work_func(struct work_struct *work)
{
	struct sched_attr_work *sched_work = container_of(work, struct sched_attr_work, work);
	struct task_turbo_t *task_turbo_data;
	int ret;

	if(uclamp_eff_value(sched_work->task, UCLAMP_MIN) == sched_work->attr.sched_util_min &&
			uclamp_eff_value(sched_work->task, UCLAMP_MAX) == sched_work->attr.sched_util_max) {
		trace_binder_uclamp_set(sched_work->task->pid,
			sched_work->attr.sched_util_max, sched_work->attr.sched_util_min, 1);
		goto out;
	}
	ret = sched_setattr_nocheck(sched_work->task, &sched_work->attr);
	trace_binder_uclamp_set(sched_work->task->pid,
		sched_work->attr.sched_util_max, sched_work->attr.sched_util_min, ret);
	if (ret < 0) {
		if(sched_work->toSet==0){
			task_turbo_data = get_task_turbo_t(sched_work->task);
			task_turbo_data->uclamp_binder_cnt++;
		}
		switch (-ret) {
		case ESRCH:
			pr_info("%s: Error: No such process\n", __func__);
			break;
		case EINVAL:
			pr_info("%s: Error: Invalid argument\n", __func__);
			break;
		case EPERM:
			pr_info("%s: Error: Operation not permitted\n", __func__);
			break;
		case ENOMEM:
			pr_info("%s: Error: Out of memory\n", __func__);
			break;
		default:
			pr_info("%s: Error: unknown\n", __func__);
			break;
		}
	}
out:
	/* Pairs with the get_task_struct() in set_sched_attr_non_blocking(). */
	put_task_struct(sched_work->task);
	kfree(sched_work);
}

/*
 * set_sched_attr_non_blocking - Set scheduler attributes in a non-blocking way
 * @task: Task to set attributes for
 * @attr: Scheduler attributes to set
 * @toSet: Flag indicating whether to set or unset attributes
 *
 * This function queues a work item to set scheduler attributes for a task
 * in a non-blocking way, allowing the caller to continue execution.
 *
 * @task is pinned for the work item because the caller drops its own reference
 * as soon as this returns; sched_attr_work_func() releases it.  Every caller
 * holds a reference here, so taking one more is safe.
 */
static void set_sched_attr_non_blocking(struct task_struct *task, const struct sched_attr *attr, int toSet)
{
	struct sched_attr_work *sched_work;

	sched_work = kmalloc(sizeof(*sched_work), GFP_NOWAIT);
	if(!sched_work)
		return;

	get_task_struct(task);
	INIT_WORK(&sched_work->work, sched_attr_work_func);
	sched_work->task = task;
	sched_work->toSet = toSet;
	memcpy(&sched_work->attr, attr, sizeof(struct sched_attr));
	queue_work(uclamp_wq, &sched_work->work);
}

/*
 * doUclamp - Set uclamp values for a task
 * @to: Task to set uclamp values for
 * @max: Maximum utilization clamp value
 * @min: Minimum utilization clamp value
 * @toSet: Flag indicating whether to set or unset uclamp values
 *
 * This function prepares scheduler attributes with the specified uclamp values
 * and calls set_sched_attr_non_blocking to apply them.
 */
static void doUclamp(struct task_struct *to, int max, int min, int toSet)
{
	struct sched_attr attr = {};

	attr.sched_policy = -1;
	attr.sched_flags =
		SCHED_FLAG_KEEP_ALL |
		SCHED_FLAG_UTIL_CLAMP |
		SCHED_FLAG_RESET_ON_FORK;
	attr.sched_util_min = min;
	attr.sched_util_max = max;

	if(likely(to)) {
		attr.sched_policy = to->policy;
		if(rt_policy(to->policy))
			attr.sched_priority = to->rt_priority;
		set_sched_attr_non_blocking(to, &attr, toSet);
	}
}

/*
 * write_uclamp_to_list - Add a PID to the uclamp list
 * @pid: Process ID to add
 *
 * This function adds a PID to the uclamp list for tracking purposes.
 *
 * Return: 0 on success, -ENOMEM if memory allocation fails
 */
static int write_uclamp_to_list(pid_t pid)
{
	unsigned long flags;
	struct uclamp_data_node *newNode = kmalloc(sizeof(struct uclamp_data_node), GFP_NOWAIT);

	if(!newNode)
		return -ENOMEM;

	newNode->pid = pid;
	INIT_LIST_HEAD(&newNode->list);
	raw_spin_lock_irqsave(&binder_uclamp_lock, flags);
	list_add_tail(&newNode->list, &uclamp_data_head);
	raw_spin_unlock_irqrestore(&binder_uclamp_lock, flags);
	return 0;
}

/*
 * erase_uclamp_in_list - Remove a PID from the uclamp list
 * @pid: Process ID to remove
 *
 * This function removes a PID from the uclamp list and frees the associated memory.
 */
static void erase_uclamp_in_list(pid_t pid)
{
	struct list_head *pos, *n;
	struct uclamp_data_node *tmp_node;
	unsigned long flags;

	raw_spin_lock_irqsave(&binder_uclamp_lock, flags);
	list_for_each_safe(pos, n, &uclamp_data_head){
		tmp_node = list_entry(pos, struct uclamp_data_node, list);
		if(tmp_node->pid == pid){
			list_del(&tmp_node->list);
			kfree(tmp_node);
		}
	}
	raw_spin_unlock_irqrestore(&binder_uclamp_lock, flags);
}

/*
 * uclamp_list_clear - Clear all entries in the uclamp list
 *
 * This function removes all entries from the uclamp list, resets uclamp values
 * for the associated tasks, and frees the memory.
 */
static void uclamp_list_clear(void)
{
	struct task_turbo_t *task_turbo_data;
	struct task_struct *task_struct_data;
	struct list_head *pos, *n;
	struct uclamp_data_node *tmp_node;
	unsigned long flags;

	raw_spin_lock_irqsave(&binder_uclamp_lock, flags);
	list_for_each_safe(pos, n, &uclamp_data_head){
		tmp_node = list_entry(pos, struct uclamp_data_node, list);
		rcu_read_lock();
		task_struct_data = find_task_by_vpid(tmp_node->pid);
		if(!task_struct_data){
			rcu_read_unlock();
			continue;
		}
		get_task_struct(task_struct_data);
		rcu_read_unlock();
		task_turbo_data = get_task_turbo_t(task_struct_data);
		if(!task_turbo_data){
			put_task_struct(task_struct_data);
			continue;
		}
		doUclamp(task_struct_data, UCLAMP_MAX_VALUE, UCLAMP_MIN_VALUE, 0);
		task_turbo_data->uclamp_binder_cnt = 0;
		task_turbo_data->is_uclamp_binder = 0;
		task_turbo_data->uclamp_value_max = 0;
		task_turbo_data->uclamp_value_min = 0;
		put_task_struct(task_struct_data);
		list_del(&tmp_node->list);
		kfree(tmp_node);
	}
	raw_spin_unlock_irqrestore(&binder_uclamp_lock, flags);
}

/*
 * print_uclamp_list - Print all entries in the uclamp list
 *
 * This function prints all PIDs in the uclamp list for debugging purposes.
 */
static void print_uclamp_list(void)
{
	struct list_head *pos, *n;
	struct uclamp_data_node *tmp_node;
	unsigned long flags;

	raw_spin_lock_irqsave(&binder_uclamp_lock, flags);
	list_for_each_safe(pos, n, &uclamp_data_head){
		tmp_node = list_entry(pos, struct uclamp_data_node, list);
		pr_info("%s: tid: %d", __func__, tmp_node->pid);
	}
	raw_spin_unlock_irqrestore(&binder_uclamp_lock, flags);
}

/*
 * do_set_binder_uclamp_param - Set uclamp parameters for a binder task
 * @pid: Process ID to set parameters for
 * @binder_uclamp_max: Maximum utilization clamp value
 * @binder_uclamp_min: Minimum utilization clamp value
 *
 * This function sets uclamp parameters for a binder task, adding it to the
 * uclamp list if necessary.
 */
void do_set_binder_uclamp_param(pid_t pid, int binder_uclamp_max, int binder_uclamp_min)
{
	struct task_turbo_t *task_turbo_data;
	struct task_struct *task_struct_data;

	if(!binder_uclamp_inheritance_enable_authority)
		return;
	trace_binder_uclamp_parameters_set(pid, binder_uclamp_max, binder_uclamp_min);
	if (binder_uclamp_min<UCLAMP_MIN_VALUE || binder_uclamp_min>UCLAMP_MAX_VALUE ||
		binder_uclamp_max<UCLAMP_MIN_VALUE || binder_uclamp_max>UCLAMP_MAX_VALUE)
		return;
	rcu_read_lock();
	task_struct_data = find_task_by_vpid(pid);
	if(!task_struct_data){
		rcu_read_unlock();
		return;
	}
	get_task_struct(task_struct_data);
	rcu_read_unlock();
	task_turbo_data = get_task_turbo_t(task_struct_data);
	if(!task_turbo_data){
		put_task_struct(task_struct_data);
		return;
	}
	if (!task_turbo_data->is_uclamp_binder){
		if(task_turbo_data->uclamp_binder_cnt == 0){
			if(unlikely(write_uclamp_to_list(pid))){
				put_task_struct(task_struct_data);
				return;
			}
		}
		task_turbo_data->is_uclamp_binder = 1;
	}
	task_turbo_data->uclamp_value_min = binder_uclamp_min;
	task_turbo_data->uclamp_value_max = binder_uclamp_max;
	task_turbo_data->uclamp_binder_cnt++;
	doUclamp(task_struct_data, binder_uclamp_max, binder_uclamp_min, 1);
	put_task_struct(task_struct_data);
}
EXPORT_SYMBOL_GPL(do_set_binder_uclamp_param);

void do_unset_binder_uclamp_param(int pid)
{
	struct task_turbo_t *task_turbo_data;
	struct task_struct *task_struct_data;

	if (pid < 0 || (!binder_uclamp_inheritance_enable_authority))
		return;

	unset_binder_uclamp_pid = pid;
	trace_binder_uclamp_parameters_set(unset_binder_uclamp_pid, -1, -1);

	rcu_read_lock();
	task_struct_data = find_task_by_vpid(unset_binder_uclamp_pid);
	if(!task_struct_data){
		rcu_read_unlock();
		return;
	}
	get_task_struct(task_struct_data);
	rcu_read_unlock();
	task_turbo_data = get_task_turbo_t(task_struct_data);
	if(!task_turbo_data){
		put_task_struct(task_struct_data);
		return;
	}
	if (task_turbo_data->is_uclamp_binder){
		task_turbo_data->is_uclamp_binder = 0;
		if(task_turbo_data->uclamp_binder_cnt > 0){
			if(--task_turbo_data->uclamp_binder_cnt == 0){
				doUclamp(task_struct_data, UCLAMP_MAX_VALUE, UCLAMP_MIN_VALUE, 0);
				erase_uclamp_in_list(pid);
				task_turbo_data->uclamp_value_min = 0;
				task_turbo_data->uclamp_value_max = 0;
			}
		}
	}
	put_task_struct(task_struct_data);
}
EXPORT_SYMBOL_GPL(do_unset_binder_uclamp_param);


void do_binder_uclamp_stuff(int cmd)
{
	if(!binder_uclamp_inheritance_enable_authority)
		return;
	trace_binder_uclamp_parameters_set(cmd, -2, -2);
	if(cmd == PRINT_UCLAMP_LIST)
		print_uclamp_list();
	else if (cmd == CLEAR_UCLAMP_LIST)
		uclamp_list_clear();
}

void do_enable_binder_uclamp_inheritance(int enable)
{
	if(!binder_uclamp_inheritance_enable_authority)
		return;
	if (enable < 0)
		return;
	if (!enable)
		uclamp_list_clear();
	binder_uclamp_inheritance_enable = !!enable;
}
EXPORT_SYMBOL_GPL(do_enable_binder_uclamp_inheritance);

int write_vipServer_to_list(pid_t proc_pid, pid_t pid)
{
	unsigned long flags;
	struct vipServer_data_node *newNode = kmalloc(sizeof(struct vipServer_data_node), GFP_NOWAIT);

	if(!newNode)
		return -ENOMEM;

	newNode->proc_pid = proc_pid;
	newNode->pid = pid;
	raw_spin_lock_irqsave(&binder_vipServer_lock, flags);
	INIT_LIST_HEAD(&newNode->list);
	list_add_tail(&newNode->list, &vipServer_data_head);
	raw_spin_unlock_irqrestore(&binder_vipServer_lock, flags);
	return 0;
}

void reset_and_erase_proc_vipServer_in_list(pid_t proc_pid)
{
	struct task_turbo_t *task_turbo_data;
	struct task_struct *task_struct_data;
	struct list_head *pos, *n;
	struct vipServer_data_node *tmp_node;
	unsigned long flags;

	raw_spin_lock_irqsave(&binder_vipServer_lock, flags);
	list_for_each_safe(pos, n, &vipServer_data_head){
		tmp_node = list_entry(pos, struct vipServer_data_node, list);
		if((proc_pid != 0) && (tmp_node->proc_pid != proc_pid))
			continue;
		rcu_read_lock();
		task_struct_data = find_task_by_vpid(tmp_node->pid);
		if(!task_struct_data){
			rcu_read_unlock();
			list_del(&tmp_node->list);
			kfree(tmp_node);
			continue;
		}
		get_task_struct(task_struct_data);
		rcu_read_unlock();
		task_turbo_data = get_task_turbo_t(task_struct_data);
		if(!task_turbo_data){
			put_task_struct(task_struct_data);
			list_del(&tmp_node->list);
			kfree(tmp_node);
			continue;
		}
		if(task_turbo_data->is_binder_vip_server_done){
			task_turbo_data->is_binder_vip_server_done = 0;
			unset_task_basic_vip(tmp_node->pid);
			trace_binder_vip_server_vip_set(tmp_node->pid, 0);
		}
		put_task_struct(task_struct_data);
		list_del(&tmp_node->list);
		kfree(tmp_node);
	}
	raw_spin_unlock_irqrestore(&binder_vipServer_lock, flags);
}

void check_dirty_vipServer_in_list(void)
{
	struct task_struct *task_struct_data;
	struct list_head *pos, *n;
	struct vipServer_data_node *tmp_node;
	unsigned long flags;

	raw_spin_lock_irqsave(&binder_vipServer_lock, flags);
	list_for_each_safe(pos, n, &vipServer_data_head){
		tmp_node = list_entry(pos, struct vipServer_data_node, list);
		rcu_read_lock();
		task_struct_data = find_task_by_vpid(tmp_node->pid);
		if(!task_struct_data){
			list_del(&tmp_node->list);
			kfree(tmp_node);
		}
		rcu_read_unlock();
	}
	raw_spin_unlock_irqrestore(&binder_vipServer_lock, flags);
}

void print_vipServer_list(void)
{
	struct list_head *pos, *n;
	struct vipServer_data_node *tmp_node;
	unsigned long flags;

	raw_spin_lock_irqsave(&binder_vipServer_lock, flags);
	list_for_each_safe(pos, n, &vipServer_data_head){
		tmp_node = list_entry(pos, struct vipServer_data_node, list);
		pr_info("%s: %d:%d", __func__, tmp_node->proc_pid, tmp_node->pid);
	}
	raw_spin_unlock_irqrestore(&binder_vipServer_lock, flags);
}

void do_binder_vipServer_stuff(int cmd)
{
	if(cmd == PRINT_UCLAMP_LIST)
		print_vipServer_list();
	else if (cmd == CLEAR_UCLAMP_LIST)
		reset_and_erase_proc_vipServer_in_list(0);
}

void do_enable_binder_vipServer(int enable)
{
	if (!enable)
		reset_and_erase_proc_vipServer_in_list(0);
	binder_vipServer_enable = !!enable;
}
EXPORT_SYMBOL_GPL(do_enable_binder_vipServer);

int do_set_server_vip(pid_t pid, int enable)
{
	struct task_turbo_t *task_turbo_data;
	struct task_struct *task_struct_data;

	if (pid <= 0 || pid > PID_MAX_DEFAULT)
		return -EINVAL;
	if (enable < 0)
		return -EINVAL;

	check_dirty_vipServer_in_list();
	trace_binder_vip_server_parameters_set(pid, enable);
	rcu_read_lock();
	task_struct_data = find_task_by_vpid(pid);
	if(!task_struct_data){
		rcu_read_unlock();
		return -ESRCH;
	}
	get_task_struct(task_struct_data);
	rcu_read_unlock();
	task_turbo_data = get_task_turbo_t(task_struct_data);
	if(!task_turbo_data){
		put_task_struct(task_struct_data);
		return -ESRCH;
	}
	task_turbo_data->is_binder_vip_server = !!enable;
	if(!enable)
		reset_and_erase_proc_vipServer_in_list(pid);
	put_task_struct(task_struct_data);
	return 0;
}
EXPORT_SYMBOL_GPL(do_set_server_vip);

void binder_start_uclamp_inherit(struct task_struct *from, struct task_struct *to)
{
	struct task_turbo_t *from_turbo_data;
	struct task_turbo_t *to_turbo_data;
	int from_min, from_max;

	if (!from || !to)
		return;

	from_turbo_data = get_task_turbo_t(from);
	if (from_turbo_data->uclamp_binder_cnt == 0)
		return;
	from_min = from_turbo_data->uclamp_value_min;
	from_max = from_turbo_data->uclamp_value_max;
	trace_binder_start_uclamp_inherit(from->pid, to->pid, from_max, from_min);

	if (from_min<UCLAMP_MIN_VALUE || from_min>UCLAMP_MAX_VALUE ||
		from_max<UCLAMP_MIN_VALUE || from_max>UCLAMP_MAX_VALUE)
		return;

	to_turbo_data = get_task_turbo_t(to);
	if(to_turbo_data->uclamp_binder_cnt==0){
		if(unlikely(write_uclamp_to_list(to->pid)))
			return;
	}
	to_turbo_data->uclamp_value_min = from_min;
	to_turbo_data->uclamp_value_max = from_max;
	to_turbo_data->uclamp_binder_cnt++;
	doUclamp(to, from_max, from_min, 1);
}

void binder_stop_uclamp_inherit(struct task_struct *p)
{
	struct task_turbo_t *turbo_data;

	turbo_data = get_task_turbo_t(p);
	if(turbo_data->uclamp_binder_cnt>0){
		trace_binder_stop_uclamp_inherit(p->pid);
		if(--turbo_data->uclamp_binder_cnt==0){
			if(turbo_data->is_uclamp_binder){
				turbo_data->uclamp_binder_cnt = 1;
				return;
			}
			turbo_data->uclamp_value_min = 0;
			turbo_data->uclamp_value_max = 0;
			erase_uclamp_in_list(p->pid);
			doUclamp(p, UCLAMP_MAX_VALUE, UCLAMP_MIN_VALUE, 0);
		}
	}
}

void binder_start_set_vipServer(struct task_struct *from, struct task_struct *to)
{
	struct task_turbo_t *to_turbo_data;
	struct task_turbo_t *to_proc_turbo_data;

	if (!from || !to)
		return;
	to_turbo_data = get_task_turbo_t(to);
	if(to_turbo_data->is_binder_vip_server_done)
		return;

	to_proc_turbo_data = get_task_turbo_t(to->group_leader);
	if(to_proc_turbo_data->is_binder_vip_server){
		if(unlikely(write_vipServer_to_list(to->tgid, to->pid)))
			return;
		to_turbo_data->is_binder_vip_server_done = 1;
		set_task_basic_vip(to->pid);
		trace_binder_vip_server_vip_set(to->pid, 1);
	}
}

static void probe_android_vh_binder_set_priority(void *ignore, struct binder_transaction *t,
							struct task_struct *task)
{
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
	if (binder_vip_inheritance_enable && tt_vip_enable == VIPE_MODE_ON && binder_start_vip_inherit_hook)
		binder_start_vip_inherit(t->from ? t->from->task : NULL, task);
#endif
	if (binder_vipServer_enable && tt_vip_enable == VIPE_MODE_ON)
		binder_start_set_vipServer(t->from ? t->from->task : NULL, task);
	if (binder_uclamp_inheritance_enable && binder_uclamp_inheritance_enable_authority)
		binder_start_uclamp_inherit(t->from ? t->from->task : NULL, task);
}

static void probe_android_vh_binder_restore_priority(void *ignore,
		struct binder_transaction *in_reply_to)
{
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
	if (binder_stop_vip_inherit_hook)
		binder_stop_vip_inherit(current);
#endif
	binder_stop_uclamp_inherit(current);
}

#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
bool binder_start_vip_inherit(struct task_struct *from,
					struct task_struct *to)
{
	struct task_turbo_t *to_turbo_data;
	struct vip_sched_entity *vts_from;
	struct vip_sched_entity *vts_to;
	int inherited_vip_prio;
	int to_pid;

	if (!from || !to)
		goto done;

	inherited_vip_prio = get_vip_task_prio(from);
	vts_from = get_vip_t(from);
	if (inherited_vip_prio == NOT_VIP) {
		if (!rt_task(from))
			goto done;
		if (is_VVIP(vts_from))
			inherited_vip_prio = VVIP;
		else if (is_priority_based_vip(vts_from))
			inherited_vip_prio = vts_from->priority_based_prio;
		else if (is_VIP_basic(vts_from))
			inherited_vip_prio = WORKER_VIP;
		else
			goto done;
	}
	to_turbo_data = get_task_turbo_t(to);
	if (to_turbo_data->vip_prio_backup != 0)
		goto done;

	if (get_vip_task_prio(to) == inherited_vip_prio)
		goto done;

	vts_to = get_vip_t(to);
	if (inherited_vip_prio == VVIP) {
		if (is_VVIP(vts_to))
			goto done;
	} else if (inherited_vip_prio == WORKER_VIP) {
		if (is_VIP_basic(vts_to))
			goto done;
	} else {
		if (is_priority_based_vip(vts_to))
			goto done;
	}
	to_pid = to->pid;
	to_turbo_data->vip_prio_backup = inherited_vip_prio + VIP_PRIO_OFFSET;
	trace_binder_vip_set(from->pid, to_pid, inherited_vip_prio, vts_from->throttle_time,
					get_vip_task_prio(to), vts_to->throttle_time);
	binder_start_vip_inherit_hook(to_pid, inherited_vip_prio);
	vts_to->throttle_time = vts_from->throttle_time;
	return true;
done:
	return false;
}

void binder_stop_vip_inherit(struct task_struct *p)
{
	struct task_turbo_t *turbo_data;
	int pid;
	int inherited_vip_prio;

	turbo_data = get_task_turbo_t(p);
	inherited_vip_prio = turbo_data->vip_prio_backup;
	if (inherited_vip_prio == 0)
		return;
	inherited_vip_prio -= VIP_PRIO_OFFSET;
	pid = p->pid;
	trace_binder_vip_restore(pid, inherited_vip_prio);
	binder_stop_vip_inherit_hook(pid, inherited_vip_prio);
	turbo_data->vip_prio_backup = 0;
}
#endif

/* Reserved for binder_init implementation */
/* sysfs/kparam callback interface implementation */

#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
int enable_binder_vip_inheritance_func(int val)
{
	int retval = 0;

	if (val < 0)
		return -EINVAL;

	binder_vip_inheritance_enable = !!val;
	return retval;
}

int enable_binder_nonvip_inheritance_func(int val)
{
	int retval = 0;

	if (val < 0)
		return -EINVAL;

	binder_nonvip_inheritance_enable = !!val;
	return retval;
}

int binder_vipServer_stuff_func(int cmd)
{
	do_binder_vipServer_stuff(cmd);
	return 0;
}

int enable_binder_vipServer_func(int val)
{
	int retval = 0;

	if (val < 0)
		return -EINVAL;

	do_enable_binder_vipServer(val);
	return retval;
}

int set_server_vip_func(int pid, int enable)
{
	return do_set_server_vip(pid, enable);
}
#endif

int enable_binder_uclamp_inheritance_func(int val)
{
	int retval = 0;

	if (val < 0)
		return -EINVAL;

	do_enable_binder_uclamp_inheritance(val);
	return retval;
}

int enable_binder_uclamp_inheritance_authority_func(int val)
{
	int retval = 0;

	if (val < 0)
		return -EINVAL;

	if (!val)
		do_enable_binder_uclamp_inheritance(val);

	binder_uclamp_inheritance_enable_authority = !!val;
	return retval;
}

int set_binder_uclamp_param_func(int pid, int min, int max)
{
	if (pid <= 0 || pid > PID_MAX_DEFAULT)
		return -EINVAL;

	do_set_binder_uclamp_param(pid, max, min);
	return 0;
}

int unset_binder_uclamp_param_func(int pid)
{
	if (pid <= 0)
		return -EINVAL;

	do_unset_binder_uclamp_param(pid);
	return 0;
}

int binder_uclamp_stuff_func(int cmd)
{
	do_binder_uclamp_stuff(cmd);
	return 0;
}

int vip_engine_binder_init(void)
{
	int ret, ret_erri_line;

	ret = register_trace_android_rvh_prepare_prio_fork(
			probe_android_rvh_prepare_prio_fork, NULL);
	if (ret) {
		ret_erri_line = __LINE__;
		goto failed;
	}
		// Register binder-related trace hooks
		ret = register_trace_android_vh_binder_set_priority(probe_android_vh_binder_set_priority, NULL);
		if (ret)
			pr_info("binder_init: register_trace_android_vh_binder_set_priority failed, ret=%d\n", ret);

		ret = register_trace_android_vh_binder_restore_priority(probe_android_vh_binder_restore_priority, NULL);
		if (ret)
			pr_info("binder_init: register_trace_android_vh_binder_restore_priority failed, ret=%d\n", ret);

		uclamp_wq = create_singlethread_workqueue("uclamp_singlethread_wq");

	return 0;

failed:
	return ret_erri_line;
}


void vip_engine_binder_exit(void)
{
	destroy_workqueue(uclamp_wq);
	uclamp_list_clear();
}
