// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2019 MediaTek Inc.
 */

#undef pr_fmt
#define pr_fmt(fmt) "Task-Turbo: " fmt

#include <linux/sched/cputime.h>
#include <linux/sched.h>
#include <linux/pid.h>
#include <linux/module.h>
#include <linux/printk.h>
#include <uapi/linux/sched/types.h>
#include <uapi/linux/prctl.h>
#include <linux/futex.h>
#include <linux/plist.h>

#include <kernel/futex/futex.h>
#include <kernel/sched/sched.h>
#include <drivers/android/binder_internal.h>

#include <trace/hooks/vendor_hooks.h>
#include <trace/hooks/sched.h>
#include <trace/hooks/binder.h>
#include <trace/hooks/rwsem.h>
#include <trace/hooks/futex.h>
#include <trace/hooks/dtask.h>
#include <trace/hooks/sys.h>

#include <task_turbo.h>
#include "util/cpu_util.h"
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
#include <eas/vip.h>
#endif

#define CREATE_TRACE_POINTS
#include <trace_task_turbo.h>

LIST_HEAD(cluster_infos);

#define TURBO_PID_COUNT		8
#define INHERITED_RWSEM_COUNT	4
#define RENDER_THREAD_NAME	"RenderThread"
#define CRITIAL_THREAD_NAME	"wmshell.main"
#define TAG			"Task-Turbo"
#define TURBO_ENABLE		1
#define TURBO_DISABLE		0
#define INHERIT_THRESHOLD	4
#define type_offset(type)		 (type * 4)
#define type_number(type)		 (1U << type_offset(type))
#define get_value_with_type(value, type)				\
	(value & ((unsigned int)(0x0000000f) << (type_offset(type))))
#define for_each_cluster_info_B_first(cinfo) \
		list_for_each_entry(cinfo, &cluster_infos, cluster_infos)

/*
 * Remove and clamp on negative, from a local variable.
 *
 * A variant of sub_positive(), which does not use explicit load-store
 * and is thus optimized for local variable updates.
 */
#define lsub_positive(_ptr, _val) do {				\
	typeof(_ptr) ptr = (_ptr);				\
	*ptr -= min_t(typeof(*ptr), *ptr, _val);		\
} while (0)

#define RWSEM_READER_OWNED	(1UL << 0)
#define RWSEM_RD_NONSPINNABLE	(1UL << 1)
#define RWSEM_WR_NONSPINNABLE	(1UL << 2)
#define RWSEM_NONSPINNABLE	(RWSEM_RD_NONSPINNABLE | RWSEM_WR_NONSPINNABLE)
#define RWSEM_OWNER_FLAGS_MASK	(RWSEM_READER_OWNED | RWSEM_NONSPINNABLE)
#define RWSEM_WRITER_LOCKED	(1UL << 0)
#define RWSEM_WRITER_MASK	RWSEM_WRITER_LOCKED

static uint32_t latency_turbo = SUB_FEAT_LOCK | SUB_FEAT_BINDER |
				SUB_FEAT_SCHED;
static uint32_t launch_turbo =  SUB_FEAT_LOCK | SUB_FEAT_BINDER |
				SUB_FEAT_SCHED | SUB_FEAT_FLAVOR_BIGCORE;
static DEFINE_SPINLOCK(TURBO_SPIN_LOCK);
static DEFINE_RAW_SPINLOCK(RWSEM_RAW_SPIN_LOCK);
static DEFINE_MUTEX(TURBO_FEATS_MUTEX_LOCK);
static pid_t turbo_pid[TURBO_PID_COUNT] = {0};
static unsigned int task_turbo_feats;
static struct task_struct *inherited_rwsem_owners[INHERITED_RWSEM_COUNT] = {NULL};
static struct cgroup_subsys_state *top_app_css;

/*
* Exported pointer for VIP engine enable flag.
*/
int *tt_vip_enable_p;
EXPORT_SYMBOL(tt_vip_enable_p);

/*
* Callback for turbo state change notification to VIP engine.
* Should be set by VIP engine module if interested.
* Return 0 on success, <0 on error.
*/
int (*task_turbo_launch_turbo_cb)(void) = NULL;
EXPORT_SYMBOL_GPL(task_turbo_launch_turbo_cb);

static bool is_turbo_task(struct task_struct *p);
static void rwsem_stop_turbo_inherit(struct rw_semaphore *sem);
static void rwsem_list_add(struct task_struct *task, struct list_head *entry,
				struct list_head *head);
static bool binder_start_turbo_inherit(struct task_struct *from,
					struct task_struct *to);
static void binder_stop_turbo_inherit(struct task_struct *p);
static inline struct task_struct *mtk_rwsem_owner(struct rw_semaphore *sem);
static inline bool rwsem_test_oflags(struct rw_semaphore *sem, long flags);
static inline bool mtk_is_rwsem_reader_owned(struct rw_semaphore *sem);
static void rwsem_start_turbo_inherit(struct rw_semaphore *sem);
static bool sub_feat_enable(int type);
static bool start_turbo_inherit(struct task_struct *task, int type, int cnt);
static bool stop_turbo_inherit(struct task_struct *task, int type);
static inline bool should_set_inherit_turbo(struct task_struct *task);
static inline void add_inherit_types(struct task_struct *task, int type);
static inline void sub_inherit_types(struct task_struct *task, int type);
static inline void set_scheduler_tuning(struct task_struct *task);
static inline void unset_scheduler_tuning(struct task_struct *task);
static bool is_inherit_turbo(struct task_struct *task, int type);
static bool test_turbo_cnt(struct task_struct *task);
static int select_turbo_cpu(struct task_struct *p);
static int find_best_turbo_cpu(struct task_struct *p);
static unsigned long capacity_of(int cpu);
static void init_turbo_attr(struct task_struct *p);
static void register_hooks(void);
static void unregister_hooks(void);
static inline bool is_top_app(struct task_struct *task);

static void probe_android_rvh_prepare_prio_fork(void *ignore, struct task_struct *p)
{
	init_turbo_attr(p);
}

static void probe_android_vh_rwsem_wait_finish(void *ignore, struct rw_semaphore *sem)
{
	rwsem_stop_turbo_inherit(sem);
}

static void probe_android_vh_rwsem_init(void *ignore, struct rw_semaphore *sem)
{
	sem->android_vendor_data1 = 0;
}

static void probe_android_vh_alter_rwsem_list_add(void *ignore, struct rwsem_waiter *waiter,
							struct rw_semaphore *sem,
							bool *already_on_list)
{
	rwsem_list_add(waiter->task, &waiter->list, &sem->wait_list);
	*already_on_list = true;
}

static void probe_android_vh_rwsem_wait_start(void *ignore, struct rw_semaphore *sem)
{
	rwsem_start_turbo_inherit(sem);
}

static void probe_android_vh_binder_set_priority(void *ignore, struct binder_transaction *t,
							struct task_struct *task)
{
	if (binder_start_turbo_inherit(t->from ?
			t->from->task : NULL, task)) {
		t->android_vendor_data1 = (u64)task;
	}
}

static void probe_android_vh_binder_restore_priority(void *ignore,
		struct binder_transaction *in_reply_to)
{
	struct task_struct *inherit_task;

	if (in_reply_to) {
		inherit_task = get_inherit_task(in_reply_to);
		if (current == inherit_task) {
			binder_stop_turbo_inherit(current);
			in_reply_to->android_vendor_data1 = 0;
		}
	} else
		binder_stop_turbo_inherit(current);
}

static void probe_android_vh_alter_futex_plist_add(void *ignore, struct plist_node *q_list,
						struct plist_head *hb_chain, bool *already_on_hb)
{
	struct futex_q *this, *next;
	struct plist_node *current_node = q_list;
	struct plist_node *this_node;
	int prev_pid = 0;
	bool prev_turbo = 1;
	bool this_turbo;

	if (!sub_feat_enable(SUB_FEAT_LOCK) ||
	    !is_turbo_task(current)) {
		*already_on_hb = false;
		return;
	}

	plist_for_each_entry_safe(this, next, hb_chain, list) {
		this_turbo = is_turbo_task(this->task);
		if ((!this->pi_state || !this->rt_waiter) && !this_turbo) {
			this_node = &this->list;
			trace_turbo_futex_plist_add(prev_pid, prev_turbo,
					this->task->pid, this_turbo);
			list_add(&current_node->node_list,
				 this_node->node_list.prev);
			*already_on_hb = true;
			return;
		}
		prev_pid = this->task->pid;
		prev_turbo = this_turbo;
	}

	*already_on_hb = false;
}

static void task_turbo_select_task_rq_fair(struct task_struct *p, int *target_cpu)
{
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
	/* skip if p is vip */
	if (get_vip_task_prio(p) != NOT_VIP)
		return;
#endif

	*target_cpu = select_turbo_cpu(p);
}

static inline struct task_struct *mtk_rwsem_owner(struct rw_semaphore *sem)
{
	return (struct task_struct *)
		(atomic_long_read(&sem->owner) & ~RWSEM_OWNER_FLAGS_MASK);
}

static inline bool rwsem_test_oflags(struct rw_semaphore *sem, long flags)
{
	return atomic_long_read(&sem->owner) & flags;
}

static inline bool mtk_is_rwsem_reader_owned(struct rw_semaphore *sem)
{
#if IS_ENABLED(CONFIG_DEBUG_RWSEMS)
	/*
	 * Check the count to see if it is write-locked.
	 */
	long count = atomic_long_read(&sem->count);

	if (count & RWSEM_WRITER_MASK)
		return false;
#endif
	return rwsem_test_oflags(sem, RWSEM_READER_OWNED);
}

static unsigned long capacity_of(int cpu)
{
	return cpu_rq(cpu)->cpu_capacity;
}

int find_best_turbo_cpu(struct task_struct *p)
{
	struct cluster_info *cinfo;
	int iter_cpu;
	unsigned long cpu_util_without_p, spare_cap, max_spare_cap = 0;
	const struct cpumask *tsk_cpus_ptr = p->cpus_ptr;
	int max_spare_cpu = -1;
	int new_cpu = -1;

	/* The order is B, BL, LL cluster */
	for_each_cluster_info_B_first(cinfo) {
		for_each_cpu(iter_cpu, &cinfo->possible_cpus) {
			if (!cpu_online(iter_cpu) ||
			    !cpumask_test_cpu(iter_cpu, tsk_cpus_ptr) ||
			    !cpu_active(iter_cpu))
				continue;

			/*
			 * favor tasks that prefer idle cpus
			 * to improve latency
			 */
			if (mtk_available_idle_cpu(iter_cpu)) {
				new_cpu = iter_cpu;
				goto out;
			}

			cpu_util_without_p = mtk_cpu_util_next(iter_cpu, p, -1, 0);
			spare_cap = capacity_of(iter_cpu);
			lsub_positive(&spare_cap, cpu_util_without_p);
			if (spare_cap > max_spare_cap) {
				max_spare_cap = spare_cap;
				max_spare_cpu = iter_cpu;
			}
		}
		/* only check fastest cluster for turbo task */
		break;
	}
	if (max_spare_cpu > 0)
		new_cpu = max_spare_cpu;
out:
	trace_select_turbo_cpu(new_cpu, p, max_spare_cap, max_spare_cpu);
	return new_cpu;
}

int select_turbo_cpu(struct task_struct *p)
{
	int target_cpu = -1;

	if (!is_turbo_task(p))
		return -1;

	if (!sub_feat_enable(SUB_FEAT_FLAVOR_BIGCORE))
		return -1;

	target_cpu = find_best_turbo_cpu(p);

	return target_cpu;
}

static void rwsem_stop_turbo_inherit(struct rw_semaphore *sem)
{
	struct task_struct *inherited_owner;
	int i;
	bool found = false;

	guard(raw_spinlock_irqsave)(&RWSEM_RAW_SPIN_LOCK);
	inherited_owner = get_inherit_task(sem);
	if (!inherited_owner)
		return;

	for (i = 0; i < INHERITED_RWSEM_COUNT; i++)
		if (inherited_rwsem_owners[i] == inherited_owner) {
			found = true;
			inherited_rwsem_owners[i] = NULL;
			break;
		}
	if (!found)
		return;

	stop_turbo_inherit(inherited_owner, RWSEM_INHERIT);
	sem->android_vendor_data1 = 0;
	trace_turbo_inherit_end(inherited_owner);
	put_task_struct(inherited_owner);
}

static void rwsem_list_add(struct task_struct *task,
			   struct list_head *entry,
			   struct list_head *head)
{
	if (!sub_feat_enable(SUB_FEAT_LOCK)) {
		list_add_tail(entry, head);
		return;
	}

	if (is_turbo_task(task)) {
		struct list_head *pos = NULL;
		struct list_head *n = NULL;
		struct rwsem_waiter *waiter = NULL;
		struct rwsem_waiter *entry_waiter;

		/*
		 * Insert turbo task prior to first non-turbo task.
		 * Make sure only the first waiter can have its handoff_set
		 * set here.
		 */
		entry_waiter = list_entry(entry, struct rwsem_waiter, list);
		list_for_each_safe(pos, n, head) {
			waiter = list_entry(pos,
					struct rwsem_waiter, list);
			if (!is_turbo_task(waiter->task)) {
				entry_waiter->handoff_set = waiter->handoff_set;
				waiter->handoff_set = false;
				list_add(entry, waiter->list.prev);
				return;
			}
		}
	}
	list_add_tail(entry, head);
}

static void rwsem_start_turbo_inherit(struct rw_semaphore *sem)
{
	bool should_inherit;
	struct task_struct *owner, *inherited_owner;
	struct task_turbo_t *turbo_data;
	int i;
	bool found = false;

	if (!sub_feat_enable(SUB_FEAT_LOCK))
		return;

	guard(raw_spinlock_irqsave)(&RWSEM_RAW_SPIN_LOCK);
	owner = mtk_rwsem_owner(sem);
	should_inherit = should_set_inherit_turbo(current);
	if (should_inherit) {
		inherited_owner = get_inherit_task(sem);
		turbo_data = get_task_turbo_t(current);
		if (owner && !mtk_is_rwsem_reader_owned(sem) &&
		    !is_turbo_task(owner) &&
		    !inherited_owner) {
			for (i = 0; i < INHERITED_RWSEM_COUNT; i++)
				if (!inherited_rwsem_owners[i]) {
					found = true;
					inherited_rwsem_owners[i] = owner;
					break;
				}
			if (!found)
				return;
			get_task_struct(owner);
			start_turbo_inherit(owner,
					    RWSEM_INHERIT,
					    turbo_data->inherit_cnt);
			sem->android_vendor_data1 = (u64)owner;
			trace_turbo_inherit_start(current, owner);
		}
	}
}

static bool start_turbo_inherit(struct task_struct *task,
				int type,
				int cnt)
{
	struct task_turbo_t *turbo_data;

	if (type <= START_INHERIT || type >= END_INHERIT)
		return false;

	add_inherit_types(task, type);
	turbo_data = get_task_turbo_t(task);
	if (turbo_data->inherit_cnt < cnt + 1)
		turbo_data->inherit_cnt = cnt + 1;

	/* scheduler tuning start */
	set_scheduler_tuning(task);
	return true;
}

static bool stop_turbo_inherit(struct task_struct *task,
				int type)
{
	unsigned int inherit_types;
	bool ret = false;
	struct task_turbo_t *turbo_data;

	if (type <= START_INHERIT || type >= END_INHERIT)
		goto done;

	turbo_data = get_task_turbo_t(task);
	inherit_types = atomic_read(&turbo_data->inherit_types);
	if (inherit_types == 0)
		goto done;

	sub_inherit_types(task, type);
	turbo_data = get_task_turbo_t(task);
	inherit_types = atomic_read(&turbo_data->inherit_types);
	if (inherit_types > 0)
		goto done;

	/* scheduler tuning stop */
	unset_scheduler_tuning(task);
	turbo_data->inherit_cnt = 0;
	ret = true;
done:
	return ret;
}

static inline void set_scheduler_tuning(struct task_struct *task)
{
	if (!sub_feat_enable(SUB_FEAT_SCHED))
		return;

#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
	if ((tt_vip_enable_p && *tt_vip_enable_p) || !tt_vip_enable_p) {
		set_task_vvip_and_throttle(task_pid_nr(task), 60);
		trace_turbo_vvip_set(task_pid_nr(task));
	}
#endif
}

static inline void unset_scheduler_tuning(struct task_struct *task)
{
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
	unset_task_vvip(task_pid_nr(task));
	trace_turbo_vvip_unset(task_pid_nr(task));
#endif
}

static inline void add_inherit_types(struct task_struct *task, int type)
{
	struct task_turbo_t *turbo_data;

	turbo_data = get_task_turbo_t(task);
	atomic_add(type_number(type), &turbo_data->inherit_types);
}

static inline void sub_inherit_types(struct task_struct *task, int type)
{
	struct task_turbo_t *turbo_data;

	turbo_data = get_task_turbo_t(task);
	atomic_sub(type_number(type), &turbo_data->inherit_types);
}

static bool binder_start_turbo_inherit(struct task_struct *from,
					struct task_struct *to)
{
	bool ret = false;
	struct task_turbo_t *from_turbo_data;

	if (!sub_feat_enable(SUB_FEAT_BINDER))
		goto done;

	if (!from || !to)
		goto done;

	from_turbo_data = get_task_turbo_t(from);

	if ((!is_turbo_task(from) &&
		!(is_top_app(from) &&
		(from == from->group_leader || from_turbo_data->render))) ||
		!test_turbo_cnt(from)) {
		trace_turbo_inherit_failed(from_turbo_data->turbo,
					atomic_read(&from_turbo_data->inherit_types),
					from_turbo_data->inherit_cnt, __LINE__);
		goto done;
	}

	if (!is_turbo_task(to)) {
		from_turbo_data = get_task_turbo_t(from);
		ret = start_turbo_inherit(to, BINDER_INHERIT,
					from_turbo_data->inherit_cnt);
		trace_turbo_inherit_start(from, to);
	}
done:
	return ret;
}

static void binder_stop_turbo_inherit(struct task_struct *p)
{
	if (is_inherit_turbo(p, BINDER_INHERIT)) {
		stop_turbo_inherit(p, BINDER_INHERIT);
		trace_turbo_inherit_end(p);
	}
}

static bool is_inherit_turbo(struct task_struct *task, int type)
{
	unsigned int inherit_types;
	struct task_turbo_t *turbo_data;

	if (!task)
		return false;

	turbo_data = get_task_turbo_t(task);
	inherit_types = atomic_read(&turbo_data->inherit_types);

	if (inherit_types == 0)
		return false;

	return get_value_with_type(inherit_types, type) > 0;
}

static bool is_turbo_task(struct task_struct *p)
{
	struct task_turbo_t *turbo_data;

	if (!p)
		return false;

	turbo_data = get_task_turbo_t(p);
	return turbo_data->turbo || atomic_read(&turbo_data->inherit_types);
}

static bool test_turbo_cnt(struct task_struct *task)
{
	struct task_turbo_t *turbo_data;

	turbo_data = get_task_turbo_t(task);
	/* TODO:limit number should be discuss */
	return turbo_data->inherit_cnt < INHERIT_THRESHOLD;
}

static inline bool should_set_inherit_turbo(struct task_struct *task)
{
	return is_turbo_task(task) && test_turbo_cnt(task);
}

inline bool latency_turbo_enable(void)
{
	return task_turbo_feats == latency_turbo;
}

inline bool launch_turbo_enable(void)
{
	return task_turbo_feats == launch_turbo;
}
EXPORT_SYMBOL(launch_turbo_enable);

static void init_turbo_attr(struct task_struct *p)
{
	struct task_turbo_t *turbo_data = get_task_turbo_t(p);

	turbo_data->turbo = TURBO_DISABLE;
	turbo_data->render = 0;
	atomic_set(&(turbo_data->inherit_types), 0);
	turbo_data->inherit_cnt = 0;
}

static int get_turbo_feats(void)
{
	return task_turbo_feats;
}

static bool sub_feat_enable(int type)
{
	return get_turbo_feats() & type;
}

/*
 * set task to turbo by pid
 */
static int set_turbo_task(int pid, int val)
{
	struct task_struct *p;
	struct task_turbo_t *turbo_data;
	int retval = 0;

	if (pid < 0 || pid > PID_MAX_DEFAULT)
		return -EINVAL;

	if (val < 0 || val > 1)
		return -EINVAL;

	guard(rcu)();
	p = find_task_by_vpid(pid);

	if (p != NULL) {
		get_task_struct(p);
		turbo_data = get_task_turbo_t(p);
		turbo_data->turbo = val;
		/*TODO: scheduler tuning */
		if (turbo_data->turbo == TURBO_ENABLE)
			set_scheduler_tuning(p);
		else
			unset_scheduler_tuning(p);
		trace_turbo_set(p);
		put_task_struct(p);
	} else
		retval = -ESRCH;

	return retval;
}

static int unset_turbo_task(int pid)
{
	return set_turbo_task(pid, TURBO_DISABLE);
}

static int set_task_turbo_feats(const char *buf,
				const struct kernel_param *kp)
{
	int ret, i;
	unsigned int val;

	ret = kstrtouint(buf, 0, &val);
	if (ret)
		return ret;

	guard(mutex)(&TURBO_FEATS_MUTEX_LOCK);
	scoped_guard(spinlock, &TURBO_SPIN_LOCK) {
		if (val == latency_turbo ||
		    val == launch_turbo  || val == 0)
			ret = param_set_uint(buf, kp);
		else
			ret = -EINVAL;

		/* if disable turbo, remove all turbo tasks */
		if (val == 0) {
			for (i = 0; i < TURBO_PID_COUNT; i++) {
				if (turbo_pid[i]) {
					unset_turbo_task(turbo_pid[i]);
					turbo_pid[i] = 0;
				}
			}
		}
	}

	if (!ret) {
		if (task_turbo_launch_turbo_cb)
			task_turbo_launch_turbo_cb();
		if (task_turbo_feats)
			register_hooks();
		else
			unregister_hooks();
		pr_info("%s: task_turbo_feats is change to %d successfully",
				TAG, task_turbo_feats);
		trace_turbo_feats_set(task_turbo_feats);
	}
	return ret;
}

static const struct kernel_param_ops task_turbo_feats_param_ops = {
	.set = set_task_turbo_feats,
	.get = param_get_uint,
};

param_check_uint(feats, &task_turbo_feats);
module_param_cb(feats, &task_turbo_feats_param_ops, &task_turbo_feats, 0644);
MODULE_PARM_DESC(feats, "enable task turbo features if needed");

static bool add_turbo_list_locked(pid_t pid);
static void remove_turbo_list_locked(pid_t pid);

/*
 * use pid set turbo task
 */
static int add_turbo_list_by_pid(pid_t pid)
{
	int retval = -EINVAL;

	if (!task_turbo_feats)
		return retval;

	if (pid < 0 || pid > PID_MAX_DEFAULT)
		return retval;

	guard(spinlock)(&TURBO_SPIN_LOCK);
	if (add_turbo_list_locked(pid))
		retval = set_turbo_task(pid, TURBO_ENABLE);
	return retval;
}

static pid_t turbo_pid_param;
static int set_turbo_task_param(const char *buf,
				const struct kernel_param *kp)
{
	int retval = 0;
	pid_t pid;

	retval = kstrtouint(buf, 0, &pid);

	if (!retval)
		retval = add_turbo_list_by_pid(pid);

	if (!retval)
		turbo_pid_param = pid;

	return retval;
}

static struct kernel_param_ops turbo_pid_param_ops = {
	.set = set_turbo_task_param,
	.get = param_get_int,
};

param_check_uint(turbo_pid, &turbo_pid_param);
module_param_cb(turbo_pid, &turbo_pid_param_ops, &turbo_pid_param, 0644);
MODULE_PARM_DESC(turbo_pid, "set turbo task by pid");

static int unset_turbo_list_by_pid(pid_t pid)
{
	int retval = -EINVAL;

	if (pid < 0 || pid > PID_MAX_DEFAULT)
		return retval;

	guard(spinlock)(&TURBO_SPIN_LOCK);
	remove_turbo_list_locked(pid);
	retval = unset_turbo_task(pid);
	return retval;
}

static pid_t unset_turbo_pid_param;
static int unset_turbo_task_param(const char *buf,
				  const struct kernel_param *kp)
{
	int retval = 0;
	pid_t pid;

	retval = kstrtouint(buf, 0, &pid);

	if (!retval)
		retval = unset_turbo_list_by_pid(pid);

	if (!retval)
		unset_turbo_pid_param = pid;

	return retval;
}

static struct kernel_param_ops unset_turbo_pid_param_ops = {
	.set = unset_turbo_task_param,
	.get = param_get_int,
};

param_check_uint(unset_turbo_pid, &unset_turbo_pid_param);
module_param_cb(unset_turbo_pid, &unset_turbo_pid_param_ops,
		&unset_turbo_pid_param, 0644);
MODULE_PARM_DESC(unset_turbo_pid, "unset turbo task by pid");

static inline bool is_top_app(struct task_struct *task)
{
#if IS_ENABLED(CONFIG_CGROUP_SCHED)
	guard(rcu)();
	return top_app_css == task_css(task, cpu_cgrp_id);
#else
	return false;
#endif
}

static inline bool cgroup_check_set_turbo(struct task_struct *p)
{
	struct task_turbo_t *turbo_data = get_task_turbo_t(p);
	char comm_buf[TASK_COMM_LEN]; 

	if (turbo_data->turbo)
		return false;

	get_task_comm(comm_buf, p);

	if (!(strcmp(comm_buf, CRITIAL_THREAD_NAME)))
		return true;

	/* set critical tasks for UI or UX to turbo */
	return (turbo_data->render ||
	       (p == p->group_leader &&
		p->real_parent->pid != 1));
}

/*
 * record task to turbo list
 */
static bool add_turbo_list_locked(pid_t pid)
{
	int i, free_idx = -1;
	bool ret = false;

	if (unlikely(!get_turbo_feats()))
		goto done;

	for (i = 0; i < TURBO_PID_COUNT; i++) {
		if (free_idx < 0 && !turbo_pid[i])
			free_idx = i;

		if (unlikely(turbo_pid[i] == pid)) {
			free_idx = i;
			break;
		}
	}

	if (free_idx >= 0) {
		turbo_pid[free_idx] = pid;
		ret = true;
	}
done:
	return ret;
}

static void add_turbo_list(struct task_struct *p)
{
	struct task_turbo_t *turbo_data;

	guard(spinlock)(&TURBO_SPIN_LOCK);
	if (add_turbo_list_locked(p->pid)) {
		turbo_data = get_task_turbo_t(p);
		turbo_data->turbo = TURBO_ENABLE;
		/* TODO: scheduler tuninng */
		set_scheduler_tuning(p);
		trace_turbo_set(p);
	}
}

/*
 * remove task from turbo list
 */
static void remove_turbo_list_locked(pid_t pid)
{
	int i;

	for (i = 0; i < TURBO_PID_COUNT; i++) {
		if (turbo_pid[i] == pid) {
			turbo_pid[i] = 0;
			break;
		}
	}
}

static void remove_turbo_list(struct task_struct *p)
{
	struct task_turbo_t *turbo_data;

	guard(spinlock)(&TURBO_SPIN_LOCK);
	turbo_data = get_task_turbo_t(p);
	remove_turbo_list_locked(p->pid);
	turbo_data->turbo = TURBO_DISABLE;
	unset_scheduler_tuning(p);
	trace_turbo_set(p);
}

static void cgroup_set_turbo(struct task_struct *p)
{
	struct task_turbo_t *turbo_data;
	struct task_struct *t;
	int i;

	if (is_top_app(p)) {
		for_each_thread(p, t) {
			if (!cgroup_check_set_turbo(t))
				continue;
			add_turbo_list(t);
		}
	} else {
		turbo_data = get_task_turbo_t(p);
		if (turbo_data->turbo) {
			for (i = 0; i < TURBO_PID_COUNT; i++) {
				if (turbo_pid[i] == p->pid && turbo_pid_param == p->pid)
					return;
			}
			for_each_thread(p, t) {
				turbo_data = get_task_turbo_t(t);
				if (turbo_data->turbo)
					remove_turbo_list(t);
			}
		}
	}
}

static void probe_cgroup_attach_task(void *ignore, struct cgroup *cgrp, const char *path,
				     struct task_struct *p, bool threadgroup)
{
	struct task_turbo_t *turbo_data;
	struct task_struct *t;

	// No need to set again if expected turbo status == current turbo status
	turbo_data = get_task_turbo_t(p);
	if (is_top_app(p) == turbo_data->turbo)
		return;

	if (!threadgroup)
		cgroup_set_turbo(p);
	else {
		guard(rcu)();
		for_each_thread(p, t) {
			get_task_struct(t);
			cgroup_set_turbo(t);
			put_task_struct(t);
		}
	}
}

static void probe_task_rename(void *ignore, struct task_struct *p, const char *comm)
{
	struct task_turbo_t *turbo_data;

	if (strcmp(comm, RENDER_THREAD_NAME) && strcmp(comm, CRITIAL_THREAD_NAME) )
		return;

	turbo_data = get_task_turbo_t(p);
	turbo_data->render = 1;

	if (is_top_app(p) && !turbo_data->turbo)
		add_turbo_list(p);
}

static int cluster_info_compare(void *priv, const struct list_head *a,
					    const struct list_head *b)
{
	struct cluster_info *cinfo_a = list_entry(a, struct cluster_info, cluster_infos);
	struct cluster_info *cinfo_b = list_entry(b, struct cluster_info, cluster_infos);

	if (cinfo_a->cpu_perf != cinfo_b->cpu_perf)
		return (cinfo_a->cpu_perf > cinfo_b->cpu_perf) ? -1 : 1;
	return (cpumask_bits(&cinfo_a->possible_cpus)[0] > cpumask_bits(&cinfo_b->possible_cpus)[0]) ? -1 : 1;
}

static void init_cluster_infos(void)
{
	struct cluster_info *cinfo;
	struct cpumask remain_cpumask;
	cpumask_copy(&remain_cpumask, cpu_possible_mask);

	/* Initialize cluster_info */
	do {
		int cpu = cpumask_first(&remain_cpumask);
		if (cpu >= nr_cpu_ids)
			break;

		cinfo = (struct cluster_info *) kmalloc(sizeof(struct cluster_info), GFP_KERNEL);
		if (cinfo) {
			cpumask_copy(&cinfo->possible_cpus, topology_cluster_cpumask(cpu));
			cinfo->cpu_perf = arch_scale_cpu_capacity(cpu);
			list_add(&cinfo->cluster_infos, &cluster_infos);
		}
		cpumask_andnot(&remain_cpumask, &remain_cpumask, topology_cluster_cpumask(cpu));
	} while (!cpumask_empty(&remain_cpumask));

	/* Sort cluster_info by CPU capacity */
	list_sort(NULL, &cluster_infos, &cluster_info_compare);
	pr_info("Sort cluster_infos from big to little:\n");
	for_each_cluster_info_B_first(cinfo) {
		pr_info("    cpumask: 0x%02lx, capacity: %lu\n",
				*cpumask_bits(&cinfo->possible_cpus), cinfo->cpu_perf);
	}
}

static void init_top_app_css(void)
{
	struct cgroup_subsys_state *root_css = &root_task_group.css;
	struct cgroup_subsys_state *css = root_css;

	guard(rcu)();
	css_for_each_child(css, root_css)
		if (css && css->cgroup && css->cgroup->kn && css->cgroup->kn->name &&
		    !strcmp(css->cgroup->kn->name, "top-app")) {
			top_app_css = css;
			return;
		}
}

struct tracepoints_table {
	const char *name;
	void *func;
	struct tracepoint *tp;
	bool registered;
};

struct tracepoints_table task_turbo_hooks[] = {
	/* Process */
	{.name = "cgroup_attach_task", .func = probe_cgroup_attach_task},
	{.name = "task_rename", .func = probe_task_rename},
};

#define FOR_EACH_INTEREST(i) \
	for (i = 0; i < sizeof(task_turbo_hooks) / sizeof(struct tracepoints_table); i++)

static void lookup_tracepoints(struct tracepoint *tp, void *ignore)
{
	int i;

	FOR_EACH_INTEREST(i) {
		if (task_turbo_hooks[i].tp)
			continue;
		if (!strcmp(tp->name, task_turbo_hooks[i].name)) {
			task_turbo_hooks[i].tp = tp;
			task_turbo_hooks[i].registered = false;
		}
	}
}

static void register_hooks(void)
{
	int i;

	FOR_EACH_INTEREST(i)
		if (!task_turbo_hooks[i].registered) {
			tracepoint_probe_register(task_turbo_hooks[i].tp, task_turbo_hooks[i].func, NULL);
			task_turbo_hooks[i].registered = true;
		}
}

static void unregister_hooks(void)
{
	int i;

	FOR_EACH_INTEREST(i)
		if (task_turbo_hooks[i].registered) {
			tracepoint_probe_unregister(task_turbo_hooks[i].tp, task_turbo_hooks[i].func, NULL);
			task_turbo_hooks[i].registered = false;
		}
}

static int init_task_turbo_hooks(void)
{
	int i, error = 0;

	for_each_kernel_tracepoint(lookup_tracepoints, NULL);
	FOR_EACH_INTEREST(i)
		if (task_turbo_hooks[i].tp == NULL) {
			pr_info("%s: No tracepoint defined for %s\n", TAG, task_turbo_hooks[i].name);
			return -EINVAL;
		}

	/* Process */
	error |= WARN_ON(register_trace_android_rvh_prepare_prio_fork(
				  probe_android_rvh_prepare_prio_fork, NULL));

	/* Scheduler */
	task_turbo_select_task_rq_fair_hook = task_turbo_select_task_rq_fair;

	/* IPC */
	error |= WARN_ON(register_trace_android_vh_binder_set_priority(
				  probe_android_vh_binder_set_priority, NULL));
	error |= WARN_ON(register_trace_android_vh_binder_restore_priority(
				  probe_android_vh_binder_restore_priority, NULL));

	/* Lock */
	error |= WARN_ON(register_trace_android_vh_alter_futex_plist_add(
				  probe_android_vh_alter_futex_plist_add, NULL));
	error |= WARN_ON(register_trace_android_vh_alter_rwsem_list_add(
				  probe_android_vh_alter_rwsem_list_add, NULL));
	error |= WARN_ON(register_trace_android_vh_rwsem_init(
				  probe_android_vh_rwsem_init, NULL));
	error |= WARN_ON(register_trace_android_vh_rwsem_read_wait_finish(
				  probe_android_vh_rwsem_wait_finish, NULL));
	error |= WARN_ON(register_trace_android_vh_rwsem_write_wait_finish(
				  probe_android_vh_rwsem_wait_finish, NULL));
	error |= WARN_ON(register_trace_android_vh_rwsem_read_wait_start(
				  probe_android_vh_rwsem_wait_start, NULL));
	error |= WARN_ON(register_trace_android_vh_rwsem_write_wait_start(
				  probe_android_vh_rwsem_wait_start, NULL));

	return error ? -EINVAL : 0;
}

static int __init init_task_turbo(void)
{
	if (init_task_turbo_hooks())
		return -EINVAL;

	init_cluster_infos();
	init_top_app_css();

	return 0;
}

static void  __exit exit_task_turbo(void)
{
	/*
	 * vendor hook cannot unregister, please check vendor_hook.h
	 */
}
module_init(init_task_turbo);
module_exit(exit_task_turbo);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("MediaTek Inc.");
MODULE_DESCRIPTION("MediaTek task-turbo");
