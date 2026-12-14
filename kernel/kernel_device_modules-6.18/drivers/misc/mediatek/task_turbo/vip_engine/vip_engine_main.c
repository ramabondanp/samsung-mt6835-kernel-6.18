// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2025 MediaTek Inc.
 */

#include <linux/spinlock.h>
#include <linux/mutex.h>
#include <linux/workqueue.h>
#include <linux/slab.h>
#include <linux/input.h>
#include <linux/sched/signal.h>
#include <uapi/linux/sched/types.h>
#include <linux/platform_device.h>
#include <linux/cpumask.h>
#include <kernel/sched/sched.h>
#include <drivers/android/binder_internal.h>
#include <linux/of.h>
#include <linux/list.h>
#include <linux/bitops.h>
#include <linux/hashtable.h>

#include <trace/hooks/sched.h>
#include <trace/hooks/binder.h>

#include <common.h>
#include "mtk_irq_mon.h"
#include "vip_engine/vip_engine_main.h"
#include "vip_engine_loom.h"
#include "vip_engine_binder.h"
#include "vip_engine_sysfs.h"
#include "eas/eas_plus.h"
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
#include "eas/vip.h"
#endif

const char * const caller_id_desc[VIPE_MAX_TYPE] = {
	"VIPE", "GAME", "UX", "VIDEO", "AUDIO"
};

struct cpu_time {
	u64 time;
};

struct cpu_info {
	int *cpu_loading;
};

#define CREATE_TRACE_POINTS
#include "trace_vip_engine.h"

#define OWNER_HT_BITS 6  /* 64 buckets, adjustable */
DEFINE_HASHTABLE(owner_ht, OWNER_HT_BITS);

/* Module tag for logging */
#define TAG			"VIP-Engine"

/* Maximum number of stale owner nodes that can be collected in one set_vip_ctrl_node call.
 * Each module can have at most one stale node per call (it held exactly one prio before),
 * so VIPE_MAX_TYPE is the theoretical max; 8 provides a small safety margin.
 */
#define VIPE_STALE_MAX		8

/*
 * VIP ctrl node cap and on-demand GC.
 *
 * GC strategy: on-demand, triggered only when count reaches vip_owner_max.
 * Normal operation never reaches the cap; GC adds zero overhead in the common path.
 */
#define VIP_GC_BATCH		32   /* dead nodes collected per GC call; bounds stack usage */

/* "Max VIP ctrl nodes globally; on-demand GC fires when reached (default: 256)" */
static int vip_owner_max = 256;

static atomic_t vip_node_count = ATOMIC_INIT(0);


static DEFINE_RAW_SPINLOCK(check_lock);
static DEFINE_MUTEX(cpu_lock);
static DEFINE_MUTEX(cpu_loading_lock);
static DEFINE_MUTEX(wi_lock);
static DEFINE_MUTEX(enforced_qualified_lock);
static DEFINE_RAW_SPINLOCK(vip_owner_lock);

static int avg_cpu_loading;
int cpu_loading_thres = 95;
int vip_util_thres = 80;

static struct cpu_info ci;
static u64 checked_timestamp;
static int max_cpus;
static struct cpu_time *cur_wall_time, *cur_idle_time,
	*prev_wall_time, *prev_idle_time;
static void tt_vip_event_handler(struct work_struct *work);
static DECLARE_WORK(tt_vip_worker, tt_vip_event_handler);
static void tt_vip_periodic_handler(struct work_struct *work);
static DECLARE_WORK(tt_vip_periodic_worker, tt_vip_periodic_handler);
static int find_target_tgid_by_type(int type, int prev_tgid);
static int ssid_tgid;
static int sui_tgid;
static int f_tgid;
static ktime_t cur_touch_time;
static ktime_t cur_touch_down_time;
static u64 enforced_qualified_mask;


int (*wi_add_tgid_hook)(int pid) = NULL;
EXPORT_SYMBOL(wi_add_tgid_hook);
int (*wi_del_tgid_hook)(int pid) = NULL;
EXPORT_SYMBOL(wi_del_tgid_hook);
int (*disable_tt_vip_hook)(u64) = NULL;
EXPORT_SYMBOL(disable_tt_vip_hook);
void (*turn_on_tgd_hook)(void) = NULL;
EXPORT_SYMBOL(turn_on_tgd_hook);
void (*turn_off_tgd_hook)(void) = NULL;
EXPORT_SYMBOL(turn_off_tgd_hook);
int (*set_tgd_hook)(int tgd) = NULL;
EXPORT_SYMBOL(set_tgd_hook);
int (*unset_tgd_hook)(int tgd) = NULL;
EXPORT_SYMBOL(unset_tgd_hook);
void (*set_td_hook)(int td) = NULL;
EXPORT_SYMBOL(set_td_hook);
void (*unset_td_hook)(int td) = NULL;
EXPORT_SYMBOL(unset_td_hook);
void (*set_tdtgd_hook)(int tgd) = NULL;
EXPORT_SYMBOL(set_tdtgd_hook);
void (*unset_tdtgd_hook)(int tgd) = NULL;
EXPORT_SYMBOL(unset_tdtgd_hook);
int (*tt_vip_algo_hook)(int ct_vip_qualified, int launch_vip_qualified,
						int ssid_tgid, int sui_tgid, int f_tgid,
						bool touching) = NULL;
EXPORT_SYMBOL(tt_vip_algo_hook);
int (*is_target_found_hook)(const char*, int) = NULL;
EXPORT_SYMBOL(is_target_found_hook);

/*
 * === [ Global enable/disable kernel_param (module_param_cb) region ] ===
 */

// enable_tt_vip
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
int tt_vip_enable = VIPE_MODE_SPECIAL;
#else
int tt_vip_enable = VIPE_MODE_OFF;
#endif
static int set_enable_tt_vip(const char *buf, const struct kernel_param *kp)
{
	int val, ret;
	ret = kstrtoint(buf, 0, &val);
	if (ret)
		return -EINVAL;
	return enable_tt_vip_func(val);
}
static int get_enable_tt_vip(char *buffer, const struct kernel_param *kp)
{
	return scnprintf(buffer, PAGE_SIZE, "%d\n", tt_vip_enable);
}
static const struct kernel_param_ops enable_tt_vip_ops = {
	.set = set_enable_tt_vip,
	.get = get_enable_tt_vip,
};
module_param_cb(enable_tt_vip, &enable_tt_vip_ops, &tt_vip_enable, 0664);
MODULE_PARM_DESC(enable_tt_vip, "Enable or disable Task Turbo VIP feature");

// enable_tgd
static int enable_tgd_param;
static int set_enable_tgd(const char *buf, const struct kernel_param *kp)
{
	int val, ret;

	ret = kstrtoint(buf, 0, &val);
	if (ret)
		return -EINVAL;

	ret = enable_tgd_func(val);
	if (ret)
		return ret;

	/*
	 * module_param_cb() with a custom .set does not write kp->arg, so the
	 * accepted state has to be recorded here for get_enable_tgd().
	 */
	enable_tgd_param = !!val;
	return 0;
}
static int get_enable_tgd(char *buffer, const struct kernel_param *kp)
{
	return scnprintf(buffer, PAGE_SIZE, "%d\n", enable_tgd_param);
}
static const struct kernel_param_ops enable_tgd_ops = {
	.set = set_enable_tgd,
	.get = get_enable_tgd,
};
module_param_cb(enable_tgd, &enable_tgd_ops, &enable_tgd_param, 0664);
MODULE_PARM_DESC(enable_tgd, "Enable or disable TGD feature");

// update_win_pid_status
static int set_update_win_pid_status(const char *buf, const struct kernel_param *kp)
{
	int pid, status;

	if (sscanf(buf, "%9d %9d", &pid, &status) != 2)
		return -EINVAL;

	return update_win_pid_status_func(pid, status);
}

static int get_update_win_pid_status(char *buffer, const struct kernel_param *kp)
{
	return scnprintf(buffer, PAGE_SIZE,
			 "write-only: echo <pid> <status> to update window PID status\n");
}

static const struct kernel_param_ops update_win_pid_status_ops = {
	.set = set_update_win_pid_status,
	.get = get_update_win_pid_status,
};

module_param_cb(update_win_pid_status, &update_win_pid_status_ops, NULL, 0664);
MODULE_PARM_DESC(update_win_pid_status, "Update window PID statusa to VIP Engine");

/*
 * get_cpu_loading - Calculates the CPU loading for each CPU
 * @_ci: Pointer to a cpu_info structure to store the loading of each CPU
 *
 * This function iterates over each possible CPU and calculates its loading
 * based on the difference between total wall time and idle time since the last
 * measurement. It stores the calculated CPU loading in the provided cpu_info
 * structure.
 *
 * The CPU loading is calculated as a percentage value representing the
 * proportion of non-idle time(active time) over the total measured wall time for each CPU.
 *
 * Return: 0 on success, negative error code on failure
 */
static int get_cpu_loading(struct cpu_info *_ci)
{
	int i, cpu_loading = 0;
	u64 wall_time = 0, idle_time = 0;

	mutex_lock(&cpu_lock);
	if (ZERO_OR_NULL_PTR(cur_wall_time)) {
		mutex_unlock(&cpu_lock);
		return -ENOMEM;
	}
	for (i = 0; i < max_cpus; i++)
		_ci->cpu_loading[i] = 0;
	for_each_possible_cpu(i) {
		if (i >= max_cpus)
			break;
		cpu_loading = 0;
		wall_time = 0;
		idle_time = 0;
		prev_wall_time[i].time = cur_wall_time[i].time;
		prev_idle_time[i].time = cur_idle_time[i].time;
		/*idle time include iowait time*/
		cur_idle_time[i].time = get_cpu_idle_time(i,
				&cur_wall_time[i].time, 1);
		if (cpu_active(i)) {
			wall_time = cur_wall_time[i].time - prev_wall_time[i].time;
			idle_time = cur_idle_time[i].time - prev_idle_time[i].time;
		}
		if (wall_time > 0 && wall_time > idle_time)
			cpu_loading = div_u64((100 * (wall_time - idle_time)),
			wall_time);
		_ci->cpu_loading[i] = cpu_loading;
	}
	mutex_unlock(&cpu_lock);
	return 0;
}

void exp_trace_turbo_vip(const char *desc, int pid)
{
	int tmp_avg_cpu_loading;
	u64 tmp_enforced_qualified_mask;

	mutex_lock(&cpu_loading_lock);
	tmp_avg_cpu_loading = avg_cpu_loading;
	mutex_unlock(&cpu_loading_lock);

	mutex_lock(&enforced_qualified_lock);
	tmp_enforced_qualified_mask = enforced_qualified_mask;
	mutex_unlock(&enforced_qualified_lock);

	trace_turbo_vip(tmp_avg_cpu_loading, cpu_loading_thres, desc, pid, "-1",
			INVALID_VAL, tmp_enforced_qualified_mask);
}
EXPORT_SYMBOL(exp_trace_turbo_vip);

/*
 * Launch boost: when entering app-launch turbo, raise vip_util_thres
 * so the algo treats CPUs as not "over-high" and ssid_tgid (system_server)
 * stays a valid VIP candidate. Restore on launch exit. A watchdog auto
 * restores after LAUNCH_BOOST_TIMEOUT_MS in case the exit notify never
 * arrives (e.g. framework wedged, app crashed before turbo_feats=0).
 *
 * Lock order (outermost first):
 *   TURBO_FEATS_MUTEX_LOCK (held by task_turbo.c around the cb invocation)
 *     -> launch_boost_lock
 *       -> enforced_qualified_lock
 * The watchdog handler races vs launch_exit cancel are idempotent: both
 * paths re-check launch_boost_active under launch_boost_lock and bail out
 * if already restored. cancel_delayed_work() (not _sync) is intentional in
 * the notify path - using _sync would deadlock since the handler tries to
 * acquire launch_boost_lock which the cancelling thread already holds.
 */
#define LAUNCH_VIP_UTIL_THRES		99
#define LAUNCH_BOOST_TIMEOUT_MS		8000
static bool launch_boost_active;
static int saved_vip_util_thres;
static DEFINE_MUTEX(launch_boost_lock);
static void launch_boost_timeout_handler(struct work_struct *work);
static DECLARE_DELAYED_WORK(launch_boost_dwork, launch_boost_timeout_handler);

/* Caller must hold launch_boost_lock. */
static void launch_boost_restore_locked(const char *reason)
{
	u64 tmp_mask;
	int prev_thres;
	char desc[64];

	if (!launch_boost_active)
		return;

	prev_thres = READ_ONCE(vip_util_thres);
	WRITE_ONCE(vip_util_thres, saved_vip_util_thres);
	launch_boost_active = false;

	mutex_lock(&enforced_qualified_lock);
	tmp_mask = enforced_qualified_mask;
	mutex_unlock(&enforced_qualified_lock);
	scnprintf(desc, sizeof(desc),
		  "%s util_thres=%d->%d ssid_tgid=%d", reason,
		  prev_thres, saved_vip_util_thres, ssid_tgid);
	/* cpu_loading_thres does not apply to this event; the util_thres
	 * transition is in desc.
	 */
	trace_turbo_vip(INVALID_LOADING, INVALID_LOADING,
			desc, ssid_tgid, "-1",
			INVALID_VAL, tmp_mask);
}

static void launch_boost_timeout_handler(struct work_struct *work)
{
	mutex_lock(&launch_boost_lock);
	launch_boost_restore_locked("launch_timeout:");
	mutex_unlock(&launch_boost_lock);

	if (tt_vip_enable == VIPE_MODE_ON)
		queue_work(system_highpri_wq, &tt_vip_worker);
}

/*
 * launch_boost_qualified - same gate tt_vip() applies to ct_vip_qualified:
 * either CPU loading is high enough or some caller is forcing it. We only
 * arm the boost when it would actually do something useful; otherwise the
 * snapshot/restore cycle is pure noise (and pollutes trace).
 *
 * Read avg_cpu_loading and enforced_qualified_mask under their respective
 * locks; both are short non-sleeping reads.
 */
static bool launch_boost_qualified(void)
{
	int loading;
	u64 mask;

	mutex_lock(&cpu_loading_lock);
	loading = avg_cpu_loading;
	mutex_unlock(&cpu_loading_lock);

	mutex_lock(&enforced_qualified_lock);
	mask = enforced_qualified_mask;
	mutex_unlock(&enforced_qualified_lock);

	return (loading >= cpu_loading_thres) || mask != 0;
}

/*
 * Callback for turbo state change notification from task_turbo.
 * Detect launch enter/exit edges: on enter, snapshot vip_util_thres,
 * raise to LAUNCH_VIP_UTIL_THRES, refresh ssid_tgid, and arm an 8s
 * watchdog. On exit, cancel the watchdog and restore. system_server
 * VIP set/unset itself is left to tt_vip_algo.
 *
 * Fast paths:
 *  - tt_vip feature disabled -> nothing to boost; bail without touching
 *    the boost state machine.
 *  - launch enter but qualification gate not met -> bail. Exit is still
 *    honoured so any active boost can always be torn down.
 * Return 0 on success, <0 on error.
 */
static int task_turbo_launch_turbo_notify(void)
{
	bool now_launch = launch_turbo_enable();
	u64 tmp_mask;
	int prev_thres, prev_ssid;
	char desc[64];

	if (tt_vip_enable != VIPE_MODE_ON)
		return 0;

	/* Enter-edge only; never bail on exit or VIPs may leak. */
	if (now_launch && !launch_boost_qualified())
		return 0;

	mutex_lock(&launch_boost_lock);
	if (now_launch && !launch_boost_active) {
		prev_thres = READ_ONCE(vip_util_thres);
		prev_ssid = ssid_tgid;
		saved_vip_util_thres = prev_thres;
		WRITE_ONCE(vip_util_thres, LAUNCH_VIP_UTIL_THRES);
		if (is_target_found_hook) {
			int new_ssid = find_target_tgid_by_type(1, ssid_tgid);

			/* Don't clobber a known-good ssid_tgid with 0 if the
			 * lookup failed (hook not yet wired or system_server
			 * transiently not findable) - the stale value is still
			 * the best candidate for the boost window.
			 */
			if (new_ssid > 0)
				ssid_tgid = new_ssid;
		}
		launch_boost_active = true;

		mutex_lock(&enforced_qualified_lock);
		tmp_mask = enforced_qualified_mask;
		mutex_unlock(&enforced_qualified_lock);
		scnprintf(desc, sizeof(desc),
			  "launch_enter: util_thres=%d->%d ssid_tgid=%d->%d",
			  prev_thres, READ_ONCE(vip_util_thres), prev_ssid, ssid_tgid);
		/* cpu_loading_thres does not apply to this event; the util_thres
		 * transition is in desc.
		 */
		trace_turbo_vip(INVALID_LOADING, INVALID_LOADING,
				desc, ssid_tgid, "-1",
				INVALID_VAL, tmp_mask);

		mod_delayed_work(system_highpri_wq, &launch_boost_dwork,
				 msecs_to_jiffies(LAUNCH_BOOST_TIMEOUT_MS));
	} else if (!now_launch && launch_boost_active) {
		launch_boost_restore_locked("launch_exit:");
		cancel_delayed_work(&launch_boost_dwork);
	}
	mutex_unlock(&launch_boost_lock);

	if (tt_vip_enable == VIPE_MODE_ON)
		queue_work(system_highpri_wq, &tt_vip_worker);
	return 0;
}

/*
 * enforce_ct_to_vip - Enforce critical task(ct) VIP status based on caller id
 * @val: the value indicating whether to enforce VIP status
 * @caller_id: the caller id, which determines the context of the enforcement
 *
 * Sets or clears the enforced VIP status based on the value and caller id.
 * If any caller id has enforced VIP status, the corresponding bit in the
 * mask is set, and process the VIP settings.
 * Otherwise, the enforcement is cleared. The function also logs the action
 * for debugging purposes.
 *
 * Return: 0 on success, -EINVAL if the caller id is out of range
 */
int enforce_ct_to_vip(int val, int caller_id)
{
	u64 tmp_mask;

	if (caller_id < 0 || caller_id >= VIPE_MAX_TYPE)
		return -EINVAL;

	val = (val > 0) ? 1 : 0;
	mutex_lock(&enforced_qualified_lock);
	if (val)
		enforced_qualified_mask |= (1U << caller_id);
	else
		enforced_qualified_mask &= ~(1U << caller_id);

	tmp_mask = enforced_qualified_mask;
	mutex_unlock(&enforced_qualified_lock);
	if (tmp_mask && val && tt_vip_enable == VIPE_MODE_ON)
		queue_work(system_highpri_wq, &tt_vip_worker);

	trace_turbo_vip(INVALID_LOADING, INVALID_LOADING, "enforce:",
					INVALID_TGID, caller_id_desc[caller_id], val, tmp_mask);

	return 0;
}
EXPORT_SYMBOL_GPL(enforce_ct_to_vip);

/*
 * update_cpu_loading - Update the average CPU loading
 *
 * Retrieves the CPU loading (CPU active time / wall time duration) and
 * updates the average CPU loading across all CPUs. The value is then used
 * to determine if tasks should be promoted to VIP status based on CPU load.
 */
static void update_cpu_loading(void)
{
	int ret = 0, i = 0;

	ret = get_cpu_loading(&ci);

	if (ret < 0)
		return;

	mutex_lock(&cpu_loading_lock);
	avg_cpu_loading = 0;
	for (i = 0; i < max_cpus; i++)
		avg_cpu_loading += ci.cpu_loading[i];
	avg_cpu_loading /= max_cpus;
	mutex_unlock(&cpu_loading_lock);
}

unsigned long cpu_cap_ceiling(int cpu)
{
	unsigned long cap_ceiling;

	cap_ceiling = min_t(unsigned long, arch_scale_cpu_capacity(cpu),
		get_cpu_gear_uclamp_max_capacity(cpu, GU_RET_UTIL));
	return clamp_t(unsigned long, cap_ceiling,
		READ_ONCE(per_cpu(min_freq_scale, cpu)), READ_ONCE(per_cpu(max_freq_scale, cpu)));
}

unsigned long get_tgid_util(int tgid)
{
	struct task_struct *p, *t;
	unsigned long vip_total_util = 0;
	int i = 0;

	rcu_read_lock();
	p = find_task_by_vpid(tgid);
	if (!p) {
		rcu_read_unlock();
		return 0;
	}

	get_task_struct(p);
	for_each_thread(p, t) {
		i++;
		if (i > MAX_NR_THREAD)
			break;
		get_task_struct(t);
		if (READ_ONCE(t->__state) == TASK_RUNNING)
			vip_total_util += task_util(t);
		put_task_struct(t);
	}
	put_task_struct(p);
	rcu_read_unlock();

	return vip_total_util;
}
EXPORT_SYMBOL(get_tgid_util);

bool is_util_overhigh(unsigned long util)
{
	int cpu;
	unsigned long total_capacity = 0;
	int thres = READ_ONCE(vip_util_thres);

	for_each_online_cpu(cpu) {
		total_capacity += min(cpu_cap_ceiling(cpu), cpu_rq(cpu)->cpu_capacity);
	}
	if ((u64)util * 100UL > (u64)thres * total_capacity)
		return true;

	return false;
}
EXPORT_SYMBOL(is_util_overhigh);

static inline void cpumask_complement(struct cpumask *dstp,
				      const struct cpumask *srcp)
{
	bitmap_complement(cpumask_bits(dstp), cpumask_bits(srcp),
					      nr_cpumask_bits);
}

static int tt_cpu_count_check(void)
{
	cpumask_t count_mask = CPU_MASK_NONE;

	cpumask_complement(&count_mask, cpu_pause_mask);
	cpumask_and(&count_mask, &count_mask, cpu_online_mask);

	return cpumask_weight(&count_mask);
}

/*
 * tt_vip - Task Turbo VIP management routine
 *
 * Manages the VIP status of tasks based on various conditions such as CPU load,
 * enforced VIP status, and touch input. It sets or clears the VIP status for
 * tasks and logs these actions for debugging purposes.
 */
static void tt_vip(void)
{
	bool ct_vip_qualified = false;
	bool launch_vip_qualified = false;
	bool touching = false;
	int tmp_avg_cpu_loading = 0;

	/* The effect after touch ends lasts for TOUCH_SUSTAIN_MS milliseconds */
	if (ktime_to_ms(ktime_get() - cur_touch_time) < TOUCH_SUSTAIN_MS)
		touching = true;

	mutex_lock(&cpu_loading_lock);
	tmp_avg_cpu_loading = avg_cpu_loading;
	mutex_unlock(&cpu_loading_lock);
	ct_vip_qualified = tmp_avg_cpu_loading >= cpu_loading_thres;

	mutex_lock(&enforced_qualified_lock);
	/* enforced_qualified_mask can forcibly make critical task(s) to VIP */
	if (enforced_qualified_mask)
		ct_vip_qualified = true;
	if (tt_cpu_count_check() <= MIN_CPUS)
		ct_vip_qualified = false;
	mutex_unlock(&enforced_qualified_lock);

#if IS_ENABLED(CONFIG_MTK_TASK_TURBO)
	launch_vip_qualified = (launch_turbo_enable() && ct_vip_qualified);
#endif
	mutex_lock(&wi_lock);
	if (tt_vip_algo_hook)
		tt_vip_algo_hook(ct_vip_qualified, launch_vip_qualified,
								ssid_tgid, sui_tgid, f_tgid, touching);

	mutex_unlock(&wi_lock);
}

/**
 * tt_vip_event_handler - Event-triggered work handler for VIP management
 *
 * This function is designed to be called in response to specific events that require
 * immediate attention to VIP status management.
 */
static void tt_vip_event_handler(struct work_struct *work)
{
	tt_vip();
}

static int find_target_tgid_by_type(int type, int prev_tgid)
{
	struct task_struct *p;
	int tgid = 0;

	if (!is_target_found_hook)
		return 0;

	rcu_read_lock();
	p = find_task_by_vpid(prev_tgid);
	if (p && is_target_found_hook(p->comm, type)) {
		tgid = p->tgid;
	} else {
		for_each_process(p) {
			if (is_target_found_hook(p->comm, type)) {
				tgid = p->tgid;
				break;
			}
		}
	}
	rcu_read_unlock();
	return tgid;
}

/*
 * tt_vip_periodic_handler - Periodic work handler for VIP management
 *
 * This function is invoked periodically, to perform regular updates
 * of the CPU loading information and TGID.
 * After updating the CPU loading, it calls the tt_vip function
 * to manage the VIP status.
 */
static void tt_vip_periodic_handler(struct work_struct *work)
{
	if (is_target_found_hook)
		f_tgid = find_target_tgid_by_type(3, f_tgid);

	update_cpu_loading();
	tt_vip();
}

static bool is_task_exiting(struct task_struct *task)
{
	return task->exit_state == EXIT_ZOMBIE || task->exit_state == EXIT_DEAD;
}

/*
 * tt_input_event - Handles touch input events for VIP management
 * @handle: input handle associated with the event
 * @type: type of input event (e.g., EV_KEY for key events)
 * @code: event code (e.g., BTN_TOUCH for touch events)
 * @value: value of the event (e.g., TOUCH_DOWN)
 *
 * This function is invoked upon receiving input events and serves two primary purposes:
 * 1. Updates the `cur_touch_time` with the current time for all types of touch events. This
 *	timestamp is used to determine if touch-based VIP management should be active, allowing
 *	for VIP status to be maintained for a period after the last touch event.
 * 2. Specifically for TOUCH_DOWN events (indicating the start of a touch), it triggers the
 *	VIP management logic if the VIP feature is enabled.
 *	This is done by finding the `ss` task (if not already known) and
 *	updating the `ssid_tgid` with its task group ID, then queuing the VIP management
 *	work (`tt_vip_worker`).
 *
 * The effect of this logic is to potentially elevate tasks to VIP status from the moment of touch
 * down and to continue considering them for VIP status for up to TOUCH_SUSTAIN_MS milliseconds after
 * the last touch event. This approach aims to ensure that the system remains responsive during
 * and shortly after user interactions.
 */
static void tt_input_event(struct input_handle *handle, unsigned int type,
						   unsigned int code, int value)
{
	ktime_t diff = 0;

	cur_touch_time = ktime_get();
	if (tt_vip_enable == VIPE_MODE_ON && type == EV_KEY && code == BTN_TOUCH && value == TOUCH_DOWN) {
		diff = cur_touch_time - cur_touch_down_time;
		cur_touch_down_time = cur_touch_time;
		/*
		 * diff is in ns, so it has to be converted before comparing
		 * against TOUCH_SUSTAIN_MS.  cur_touch_down_time is updated
		 * unconditionally above, making this a debounce: the target tgids
		 * are refreshed only on the first touch down after
		 * TOUCH_SUSTAIN_MS without one, i.e. at the start of a new
		 * interaction session, and never during a sustained stream of
		 * downs.  sui_tgid is assigned here and nowhere else, so it can
		 * stay stale across a SystemUI restart until the next quiet gap;
		 * ssid_tgid is also refreshed on the launch path.
		 */
		if (ktime_to_ms(diff) >= TOUCH_SUSTAIN_MS) {
			if (!is_target_found_hook || is_task_exiting(current))
				goto hook_unready;

			ssid_tgid = find_target_tgid_by_type(1, ssid_tgid);
			sui_tgid  = find_target_tgid_by_type(2, sui_tgid);
hook_unready:
			if (ssid_tgid > 0 || sui_tgid > 0)
				queue_work(system_highpri_wq, &tt_vip_worker);
		}
	}
}

static int tt_input_connect(struct input_handler *handler,
		struct input_dev *dev,
		const struct input_device_id *id)
{
	struct input_handle *handle;
	int error;

	handle = kzalloc(sizeof(struct input_handle), GFP_KERNEL);

	if (!handle)
		return -ENOMEM;

	handle->dev = dev;
	handle->handler = handler;
	handle->name = "tt_touch_handle";

	error = input_register_handle(handle);

	if (error)
		goto err2;

	error = input_open_device(handle);

	if (error)
		goto err1;

	return 0;
err1:
	input_unregister_handle(handle);
err2:
	kfree(handle);
	return error;
}

static void tt_input_disconnect(struct input_handle *handle)
{
	input_close_device(handle);
	input_unregister_handle(handle);
	kfree(handle);
}

static const struct input_device_id tt_input_ids[] = {
{
	.flags = INPUT_DEVICE_ID_MATCH_EVBIT,
	.evbit = { BIT_MASK(EV_KEY) },
},
{},
};
MODULE_DEVICE_TABLE(input, tt_input_ids);

static struct input_handler tt_input_handler = {
	.event = tt_input_event,
	.connect = tt_input_connect,
	.disconnect = tt_input_disconnect,
	.name = "tt_input_handler",
	.id_table = tt_input_ids,
};

static int init_cpu_time(void)
{
	int i;

	mutex_lock(&cpu_lock);
	max_cpus = num_possible_cpus();

	ci.cpu_loading = kmalloc_array(max_cpus, sizeof(int), GFP_KERNEL);
	if (ZERO_OR_NULL_PTR(ci.cpu_loading))
		goto err_cur_wall_time;

	cur_wall_time = kcalloc(max_cpus, sizeof(struct cpu_time), GFP_KERNEL);
	if (ZERO_OR_NULL_PTR(cur_wall_time))
		goto err_cur_wall_time;

	cur_idle_time = kcalloc(max_cpus, sizeof(struct cpu_time), GFP_KERNEL);
	if (ZERO_OR_NULL_PTR(cur_idle_time))
		goto err_cur_idle_time;

	prev_wall_time = kcalloc(max_cpus, sizeof(struct cpu_time), GFP_KERNEL);
	if (ZERO_OR_NULL_PTR(prev_wall_time))
		goto err_prev_wall_time;

	prev_idle_time = kcalloc(max_cpus, sizeof(struct cpu_time), GFP_KERNEL);
	if (ZERO_OR_NULL_PTR(prev_idle_time))
		goto err_prev_idle_time;

	for_each_possible_cpu(i) {
		prev_wall_time[i].time = cur_wall_time[i].time = 0;
		prev_idle_time[i].time = cur_idle_time[i].time = 0;
	}
	mutex_unlock(&cpu_lock);
	return 0;

err_prev_idle_time:
	kfree(prev_wall_time);
err_prev_wall_time:
	kfree(cur_idle_time);
err_cur_idle_time:
	kfree(cur_wall_time);
err_cur_wall_time:
	kfree(ci.cpu_loading);
	pr_debug(TAG "%s failed to alloc cpu time", __func__);
	mutex_unlock(&cpu_lock);
	return -ENOMEM;
}

static int init_tt_input_handler(void)
{
	cur_touch_time = 0;
	cur_touch_down_time = 0;
	return input_register_handler(&tt_input_handler);
}

static inline bool tt_vip_do_check(u64 wallclock)
{
	bool do_check = false;
	unsigned long flags;

	/* check interval */
	irq_log_store();
	raw_spin_lock_irqsave(&check_lock, flags);
	irq_log_store();
	if ((s64)(wallclock - checked_timestamp)
			>= (s64)(1000 * NSEC_PER_MSEC)) {
		checked_timestamp = wallclock;
		do_check = true;
	}
	irq_log_store();
	raw_spin_unlock_irqrestore(&check_lock, flags);
	irq_log_store();

	return do_check;
}

static void tt_tick(void *data, struct rq *rq)
{
	u64 wallclock;

	irq_log_store();
	if (tt_vip_enable == VIPE_MODE_ON) {
		wallclock = ktime_get_ns();
		irq_log_store();
		if (!tt_vip_do_check(wallclock)) {
			irq_log_store();
			return;
		}
		irq_log_store();
		queue_work(system_highpri_wq, &tt_vip_periodic_worker);
		irq_log_store();
	}
	irq_log_store();
}

int set_task_priority(struct task_struct *task, int prio)
{

	struct sched_param param;
	int policy;

	if (prio < 0 || prio >= MAX_NORMAL_PRIO)
		return -EINVAL;

	if (!task)
		return -ESRCH;

	if (prio < MAX_RT_PRIO) {
		policy = SCHED_FIFO;
		param.sched_priority = prio;
		if (sched_setscheduler_nocheck(task, policy, &param) != 0)
			return -EINVAL;
	} else {
		policy = SCHED_NORMAL;
		param.sched_priority = 0;
		if (sched_setscheduler_nocheck(task, policy, &param) != 0)
			return -EINVAL;

		set_user_nice(task, prio - 120);
	}
	return 0;
}
EXPORT_SYMBOL(set_task_priority);
/* end of task rt prio interface */

/* Find owner node by (pid, prio) in hash table */
static struct vip_pid_prio_owner *find_pid_prio_owner(pid_t pid, int prio)
{
	struct vip_pid_prio_owner *owner;
	hash_for_each_possible(owner_ht, owner, hnode, ((u32)pid ^ (u32)prio)) {
		if (owner->pid == pid && owner->prio == prio)
			return owner;
	}
	return NULL;
}

/* Recompute max_throttle_time from all currently live owners in owner_mask.
 * Must be called with vip_owner_lock held.
 */
static void recompute_max_throttle(struct vip_pid_prio_owner *owner)
{
	unsigned int new_max = 0;
	int i;

	lockdep_assert_held(&vip_owner_lock);

	for (i = 0; i < VIPE_MAX_TYPE; i++) {
		if (test_bit(i, &owner->owner_mask))
			new_max = max(new_max, owner->owner_throttle[i]);
	}
	owner->max_throttle_time = new_max;
}

/* Dispatch VIP unset to the appropriate underlying function based on prio level */
static void do_vip_unset(int pid, int prio)
{
	switch (prio) {
	case WORKER_VIP:
		unset_task_basic_vip(pid);
		break;
	case MIN_PRIORITY_BASED_VIP ... MAX_PRIORITY_BASED_VIP:
		unset_task_priority_based_vip(pid);
		break;
	case VVIP:
		unset_task_vvip(pid);
		break;
	default:
		break;
	}
}

/* Dispatch VIP set to the appropriate underlying function based on prio level */
static void do_vip_set(int pid, int prio, unsigned int throttle)
{
	switch (prio) {
	case WORKER_VIP:
		set_task_basic_vip_and_throttle(pid, throttle);
		break;
	case MIN_PRIORITY_BASED_VIP ... MAX_PRIORITY_BASED_VIP:
		set_task_priority_based_vip_and_throttle(pid, prio, throttle);
		break;
	case VVIP:
		set_task_vvip_and_throttle(pid, throttle);
		break;
	default:
		break;
	}
}

/**
 * vip_gc_collect_dead - On-demand GC: reclaim VIP ctrl nodes whose owner task has exited.
 *
 * Scans owner_ht for nodes whose pid no longer maps to a live task and removes
 * them, dispatching VIP_UNSET to the scheduler post-lock.  Uses the same
 * collect-then-process pattern as set_vip_ctrl_node stale cleanup: hash_del
 * inside the spinlock, kfree/do_vip_unset after unlock.
 *
 * find_task_by_vpid() is safe under raw_spinlock (RCU read-lock, no blocking).
 * Processes up to VIP_GC_BATCH nodes per call to bound stack usage; the caller
 * is responsible for looping if further reclamation is needed.
 */
static void vip_gc_collect_dead(void)
{
	struct vip_pid_prio_owner *dead[VIP_GC_BATCH] = {};
	unsigned int dead_count = 0, i;
	unsigned long flags;

	raw_spin_lock_irqsave(&vip_owner_lock, flags);
	{
		struct vip_pid_prio_owner *owner;
		struct hlist_node *tmp;
		int bkt;

		hash_for_each_safe(owner_ht, bkt, tmp, owner, hnode) {
			struct task_struct *t;

			if (dead_count >= VIP_GC_BATCH)
				break;
			t = find_task_by_vpid(owner->pid);
			if (!t || is_task_exiting(t)) {
				hash_del(&owner->hnode);
				atomic_dec(&vip_node_count);
				dead[dead_count++] = owner;
			}
		}
	}
	raw_spin_unlock_irqrestore(&vip_owner_lock, flags);

	for (i = 0; i < dead_count; i++) {
		/* GC removes the entire node (all owners); module_id=-1 signals GC origin.
		 * owner_mask reflects all bits set before hash_del — useful for debugging
		 * cases where multiple modules leaked ownership on the same dead task.
		 */
		trace_vip_ctrl_unset(dead[i]->pid, dead[i]->prio, -1,
				     dead[i]->owner_mask, "GC", 1);
		do_vip_unset(dead[i]->pid, dead[i]->prio);
		kfree(dead[i]);
	}
}

/**
 * set_vip_ctrl_node - Set VIP control node for a process and priority using bitmask owner tracking
 * @pid: Process ID
 * @vip_prio: VIP priority
 * @throttle_time: Throttle time
 * @module_id: Caller's module ID (DEBUG_NODE, GAME, UX, VIDEO, AUDIO)
 *
 * Sets ownership of (pid, vip_prio) for module_id and applies VIP to the task.
 * - Creates the node if it does not exist (double-checked locking for allocation).
 * - Updates owner_throttle[module_id] and recomputes max_throttle_time from all live owners.
 * - Auto-cleans stale prio nodes: if module_id owns a different prio for the same pid,
 *   its bit is cleared; if it was the last owner the node is deleted and VIP is unset.
 * - Stale VIP unset is performed before the new VIP set for a clean prio transition.
 * - Thread safety: protected by vip_owner_lock (raw_spinlock).
 */
void set_vip_ctrl_node(int pid, int vip_prio, unsigned int throttle_time, int module_id)
{
	struct vip_pid_prio_owner *owner = NULL;
	struct vip_pid_prio_owner *new_owner = NULL;
	struct vip_pid_prio_owner *stale_owners[VIPE_STALE_MAX] = { };
	unsigned long owner_mask = 0;
	unsigned int max_throttle = 0;
	unsigned long flags;
	int stale_count = 0;
	int i;

	if (tt_vip_enable == VIPE_MODE_OFF)
		return;

	if (module_id < 0 || module_id >= VIPE_MAX_TYPE)
		return;

	/*
	 * On-demand GC: when node count hits the cap, scan for dead-task nodes
	 * and reclaim them before admitting a new one.  In the common path the
	 * count is well below vip_owner_max and this block is never entered.
	 * If all nodes are live tasks after GC, drop the request and warn.
	 */
	if (atomic_read(&vip_node_count) >= vip_owner_max) {
		vip_gc_collect_dead();
		if (atomic_read(&vip_node_count) >= vip_owner_max) {
			pr_info_ratelimited(TAG ": cap=%d reached with all live nodes, dropping set (pid=%d prio=%d mod=%d)\n",
					    vip_owner_max, pid, vip_prio, module_id);
			return;
		}
	}

	raw_spin_lock_irqsave(&vip_owner_lock, flags);
	owner = find_pid_prio_owner(pid, vip_prio);
	if (!owner) {
		raw_spin_unlock_irqrestore(&vip_owner_lock, flags);

		new_owner = kzalloc(sizeof(*new_owner), GFP_KERNEL);
		if (!new_owner)
			return;

		new_owner->pid = pid;
		new_owner->prio = vip_prio;

		raw_spin_lock_irqsave(&vip_owner_lock, flags);
		owner = find_pid_prio_owner(pid, vip_prio);
		if (!owner) {
			/* TOCTOU guard: another CPU may have added nodes after the GC check */
			if (atomic_read(&vip_node_count) >= vip_owner_max) {
				raw_spin_unlock_irqrestore(&vip_owner_lock, flags);
				kfree(new_owner);
				return;
			}
			hash_add(owner_ht, &new_owner->hnode, ((u32)pid ^ (u32)vip_prio));
			atomic_inc(&vip_node_count);
			owner = new_owner;
			new_owner = NULL;
		}
	}

	/* owner is always non-NULL here; update throttle and recompute max */
	owner->owner_throttle[module_id] = throttle_time;
	set_bit(module_id, &owner->owner_mask);
	recompute_max_throttle(owner);
	max_throttle = owner->max_throttle_time;
	owner_mask = owner->owner_mask;

	/* Auto-cleanup: clear stale prio ownership of this module_id for the same pid.
	 * If module_id switches prio without an explicit unset, its old bit is removed here.
	 * Nodes with no remaining owners are collected for post-lock VIP unset.
	 */
	{
		struct vip_pid_prio_owner *scan;
		struct hlist_node *tmp;
		int bkt;

		hash_for_each_safe(owner_ht, bkt, tmp, scan, hnode) {
			if (scan->pid != pid || scan->prio == vip_prio)
				continue;
			if (!test_bit(module_id, &scan->owner_mask))
				continue;
			clear_bit(module_id, &scan->owner_mask);
			scan->owner_throttle[module_id] = 0;
			if (scan->owner_mask == 0) {
				hash_del(&scan->hnode);
				atomic_dec(&vip_node_count);
				if (stale_count < ARRAY_SIZE(stale_owners))
					stale_owners[stale_count++] = scan;
			} else {
				recompute_max_throttle(scan);
				trace_vip_ctrl_unset(pid, scan->prio, module_id,
						     scan->owner_mask,
						     caller_id_desc[module_id], 0);
			}
		}
	}

	raw_spin_unlock_irqrestore(&vip_owner_lock, flags);

	/* Free unused pre-allocated node (kfree(NULL) is safe) */
	kfree(new_owner);

	/* Unset stale prio nodes before applying new prio for a clean transition */
	for (i = 0; i < stale_count; i++) {
		int p = stale_owners[i]->prio;

		trace_vip_ctrl_unset(pid, p, module_id, 0, caller_id_desc[module_id], 1);
		kfree(stale_owners[i]);
		do_vip_unset(pid, p);
	}

	trace_vip_ctrl_set(pid, vip_prio, throttle_time, module_id, owner_mask, caller_id_desc[module_id]);
	do_vip_set(pid, vip_prio, max_throttle);
}
EXPORT_SYMBOL_GPL(set_vip_ctrl_node);

/**
 * unset_vip_ctrl_node - Unset VIP control node for a process and priority using bitmask owner tracking
 * @pid: Process ID
 * @vip_prio: VIP priority (-1 to scan all prios for the given pid)
 * @module_id: Caller's module ID (DEBUG_NODE, GAME, UX, VIDEO, AUDIO)
 *
 * Clears module_id ownership of (pid, vip_prio). If owner_mask reaches zero the node
 * is deleted and the underlying VIP is unset. Otherwise only max_throttle_time is
 * recomputed from remaining live owners.
 * - vip_prio == -1: iterates all buckets; only the first fully-cleared node is removed.
 * - Thread safety: protected by vip_owner_lock (raw_spinlock).
 */
void unset_vip_ctrl_node(int pid, int vip_prio, int module_id)
{
	struct vip_pid_prio_owner *owner = NULL;
	struct vip_pid_prio_owner *owner_to_free = NULL;
	unsigned long flags;

	if (module_id < 0 || module_id >= VIPE_MAX_TYPE)
		return;

	raw_spin_lock_irqsave(&vip_owner_lock, flags);

	if (vip_prio == -1) {
		/* One pid holds at most NUM_VIP_PRIO nodes, so VIPE_STALE_MAX
		 * entries always cover every node this call empties.
		 */
		struct vip_pid_prio_owner *dead[VIPE_STALE_MAX] = { };
		struct hlist_node *tmp;
		int dead_count = 0, bkt, i;

		hash_for_each_safe(owner_ht, bkt, tmp, owner, hnode) {
			if (owner->pid != pid || !test_bit(module_id, &owner->owner_mask))
				continue;
			clear_bit(module_id, &owner->owner_mask);
			owner->owner_throttle[module_id] = 0;
			if (owner->owner_mask == 0) {
				hash_del(&owner->hnode);
				atomic_dec(&vip_node_count);
				/* vip_prio == -1 means all prios: keep scanning so
				 * every node this module owns is released, not just
				 * the first one.
				 */
				if (dead_count < ARRAY_SIZE(dead))
					dead[dead_count++] = owner;
				continue;
			}
			/* Partial unset: other owners remain; recompute max and trace.
			 * trace_* is safe inside raw_spinlock (lockless per-cpu ring buffer).
			 */
			recompute_max_throttle(owner);
			trace_vip_ctrl_unset(pid, owner->prio, module_id, owner->owner_mask,
					     caller_id_desc[module_id], 0);
		}
		raw_spin_unlock_irqrestore(&vip_owner_lock, flags);

		/* Free and unset outside the lock, as in the single-prio path. */
		for (i = 0; i < dead_count; i++) {
			int p = dead[i]->prio;

			kfree(dead[i]);
			trace_vip_ctrl_unset(pid, p, module_id, 0,
					     caller_id_desc[module_id], 1);
			do_vip_unset(pid, p);
		}
		return;
	}

	owner = find_pid_prio_owner(pid, vip_prio);
	if (!owner)
		goto out_unlock;

	clear_bit(module_id, &owner->owner_mask);
	owner->owner_throttle[module_id] = 0;
	if (owner->owner_mask == 0) {
		hash_del(&owner->hnode);
		atomic_dec(&vip_node_count);
		owner_to_free = owner;
	} else {
		/* Partial unset: other owners remain; recompute max and trace.
		 * trace_* is safe inside raw_spinlock (lockless per-cpu ring buffer).
		 */
		recompute_max_throttle(owner);
		trace_vip_ctrl_unset(pid, owner->prio, module_id, owner->owner_mask,
				     caller_id_desc[module_id], 0);
	}

out_unlock:
	raw_spin_unlock_irqrestore(&vip_owner_lock, flags);

	if (owner_to_free) {
		int p = owner_to_free->prio;

		kfree(owner_to_free);
		trace_vip_ctrl_unset(pid, p, module_id, 0, caller_id_desc[module_id], 1);
		do_vip_unset(pid, p);
	}
}
EXPORT_SYMBOL_GPL(unset_vip_ctrl_node);

/* Implementation of functions for sysfs interface */

/**
 * enforce_ct_to_vip_param - Callback for setting enforce_ct_to_vip via sysfs
 * @buf: the user-provided buffer with the value and caller id
 * @kp: kernel parameter structure
 *
 * Parses the value and caller id from the user-provided buffer and calls
 * enforce_ct_to_vip() to enforce or clear VIP status accordingly.
 *
 * Return: 0 on success, negative error code on failure
 */
int enforce_ct_to_vip_param_func(int val, int caller_id)
{
	if (val < 0 || val > 1)
		return -EINVAL;

	return enforce_ct_to_vip(val, caller_id);
}

/*
 * update_win_pid_status - Update the status of a window PID
 * Parses the PID and status from the user-provided buffer. If the parsing
 * succeeds, the function either adds or deletes the PID from the window
 * info list based on the status value.
 * status: 0 [PAUSED] APP in background, 1 [RESUMED] APP on screen, 3 [DEAD] APP is killed.
 *
 * Return: 0 on success, negative error code on failure
 */
int update_win_pid_status_func(int pid, int status)
{
	int retval = 0;

	if (pid < 0 || pid > PID_MAX_DEFAULT)
		return -EINVAL;

	if (tt_vip_enable == VIPE_MODE_ON) {
		mutex_lock(&wi_lock);
		if (status == 1 && wi_add_tgid_hook)
			retval = wi_add_tgid_hook(pid);
		else if (wi_del_tgid_hook)
			retval = wi_del_tgid_hook(pid);
		mutex_unlock(&wi_lock);

		pr_info("turbo_vip: %s: retval=%d\n", __func__, retval);
	}
	return 0;
}

/*
 * enable_tt_vip - Master switch for enabling or disabling tt vip feature
 * Return: 0 on success, negative error code on failure
 */
int enable_tt_vip_func(int val)
{
	int retval = 0;
	u64 enforced_mask;

	if (val < 0)
		return -EINVAL;

	if (val < VIPE_MODE_OFF || val >= VIPE_MODE_MAX)
		return -EINVAL;

	tt_vip_enable = val;

	/* Order: hook unsets all VIPs synchronously, then we tear down boost state. */
	if ((tt_vip_enable == VIPE_MODE_OFF || tt_vip_enable == VIPE_MODE_SPECIAL) &&
	    disable_tt_vip_hook) {
		mutex_lock(&enforced_qualified_lock);
		enforced_mask = enforced_qualified_mask;
		mutex_unlock(&enforced_qualified_lock);

		disable_tt_vip_hook(enforced_mask);
	}

	if (tt_vip_enable != VIPE_MODE_ON) {
		mutex_lock(&launch_boost_lock);
		launch_boost_restore_locked("launch_disabled:");
		cancel_delayed_work(&launch_boost_dwork);
		mutex_unlock(&launch_boost_lock);
	}

	return retval;
}

int enable_tgd_func(int val)
{
	int retval = 0;

	if (val < 0)
		return -EINVAL;

	if (turn_on_tgd_hook && turn_off_tgd_hook) {
		if (val)
			turn_on_tgd_hook();
		else
			turn_off_tgd_hook();
		trace_turbo_vip(INVALID_LOADING, INVALID_LOADING, "DEBUG enable: tgd_hook:",
					val, "-1", INVALID_VAL,
					data_race(enforced_qualified_mask)); /* use data_race to bypass. */
	}

	return retval;
}

int set_tgd_func(int tgd)
{
	int retval = 0;

	if (tgd < 0 || tgd > PID_MAX_DEFAULT)
		return -EINVAL;

	if (set_tgd_hook && tt_vip_enable == VIPE_MODE_ON) {
		set_tgd_hook(tgd);
		trace_turbo_vip(INVALID_LOADING, INVALID_LOADING, "DEBUG set: tgd_hook:",
					tgd, "-1", INVALID_VAL,
					data_race(enforced_qualified_mask)); /* use data_race to bypass. */
	}

	return retval;
}

int unset_tgd_func(int tgd)
{
	int retval = 0;

	if (tgd < 0 || tgd > PID_MAX_DEFAULT)
		return -EINVAL;

	if (unset_tgd_hook) {
		unset_tgd_hook(tgd);
		trace_turbo_vip(INVALID_LOADING, INVALID_LOADING, "DEBUG unset: tgd_hook:",
					tgd, "-1", INVALID_VAL,
					data_race(enforced_qualified_mask)); /* use data_race to bypass. */
	}

	return retval;
}

int set_vctd_func(int pid, int vip_prio, unsigned int throttle_time, int module_id)
{
	/* pid 0 is the idle task and is never a valid VIP target. */
	if (pid <= 0 || pid > PID_MAX_DEFAULT)
		return -EINVAL;

	if (vip_prio < WORKER_VIP || vip_prio >= NUM_VIP_PRIO)
		return -EINVAL;

	if (module_id < 0 || module_id >= VIPE_MAX_TYPE)
		return -EINVAL;

	if (throttle_time > 0) {
		throttle_time = throttle_time * NSEC_PER_MSEC;
		if (throttle_time < VIP_TIME_SLICE || throttle_time > VIP_TIME_LIMIT_MAX)
			return -EINVAL;
	}

	set_vip_ctrl_node(pid, vip_prio, throttle_time, module_id);

	trace_turbo_vip(INVALID_LOADING, INVALID_LOADING, "DEBUG set: vctd:",
		pid, "-1", vip_prio,
		data_race(enforced_qualified_mask)); /* use data_race to bypass. */

	return 0;
}

int unset_vctd_func(int pid, int vip_prio, int module_id)
{
	if (pid <= 0 || pid > PID_MAX_DEFAULT)
		return -EINVAL;

	if (vip_prio < WORKER_VIP || vip_prio >= NUM_VIP_PRIO)
		return -EINVAL;

	if (module_id < 0 || module_id >= VIPE_MAX_TYPE)
		return -EINVAL;

	unset_vip_ctrl_node(pid, vip_prio, module_id);

	trace_turbo_vip(INVALID_LOADING, INVALID_LOADING, "DEBUG unset: vctd:",
		pid, "-1", vip_prio,
		data_race(enforced_qualified_mask)); /* use data_race to bypass. */

	return 0;
}

int set_tdtgd_func(int tdtgd)
{
	struct task_struct *p;
	int retval = 0;

	if (tdtgd < 0 || tdtgd > PID_MAX_DEFAULT)
		return -EINVAL;

	if (set_tdtgd_hook && tt_vip_enable == VIPE_MODE_ON) {
		rcu_read_lock();
		p = find_task_by_vpid(tdtgd);
		if (p)
			set_tdtgd_hook(p->tgid);
		rcu_read_unlock();
		trace_turbo_vip(INVALID_LOADING, INVALID_LOADING, "DEBUG set: tdtgd_hook:",
					tdtgd, "-1", INVALID_VAL,
					data_race(enforced_qualified_mask)); /* use data_race to bypass. */
	}

	return retval;
}

int unset_tdtgd_func(int tdtgd)
{
	struct task_struct *p;
	int retval = 0;

	if (tdtgd < 0 || tdtgd > PID_MAX_DEFAULT)
		return -EINVAL;

	if (unset_tdtgd_hook) {
		rcu_read_lock();
		p = find_task_by_vpid(tdtgd);
		if (p)
			unset_tdtgd_hook(p->tgid);
		rcu_read_unlock();
		trace_turbo_vip(INVALID_LOADING, INVALID_LOADING, "DEBUG unset: tdtgd_hook:",
					tdtgd, "-1", INVALID_VAL,
					data_race(enforced_qualified_mask)); /* use data_race to bypass. */
	}

	return retval;
}


int set_tdp_func(int pid, int prio)
{
	struct task_struct *task;
	int ret;

	if (pid <= 0 || pid > PID_MAX_DEFAULT)
		return -EINVAL;

	/*
	 * find_task_by_vpid() needs RCU, while set_task_priority() can sleep:
	 * sched_setscheduler_nocheck() takes cpuset_read_lock() for RT policies.
	 * Pin the task, drop RCU, then apply the priority.
	 */
	rcu_read_lock();
	task = find_task_by_vpid(pid);
	if (task)
		get_task_struct(task);
	rcu_read_unlock();

	if (!task)
		return -ESRCH;

	ret = set_task_priority(task, prio);
	put_task_struct(task);

	return ret;
}


static int __init init_vip_engine(void)
{
	int ret, ret_erri_line;

	pr_info("%s called, register platform driver\n", __func__);

	/* register tracepoint of scheduler_tick */
	ret = register_trace_android_vh_scheduler_tick(tt_tick, NULL);
	if (ret) {
		pr_info("%s: register hooks failed, returned %d\n", TAG, ret);
		goto register_failed;
	}

	ret = init_cpu_time();
	if (ret) {
		pr_info("%s: init cpu time failed, returned %d\n", TAG, ret);
		goto register_failed;
	}

	ret = init_tt_input_handler();
	if (ret)
		pr_info("%s: init input handler failed, returned %d\n", TAG, ret);
#if IS_ENABLED(CONFIG_MTK_TASK_TURBO)
	tt_vip_enable_p = &tt_vip_enable;
	task_turbo_launch_turbo_cb = task_turbo_launch_turbo_notify;
#endif
	/* Call loom_affinity_node_init from vip_engine_loom.c */
	loom_affinity_node_init();

	/* Binder module initialization */
	vip_engine_binder_init();

	/* Initialize sysfs interface */
	ret = vip_engine_sysfs_init();
	if (ret) {
		pr_info("%s: init sysfs interface failed, returned %d\n", TAG, ret);
		ret_erri_line = __LINE__;
		goto failed;
	}

failed:
	if (ret)
		pr_info("register hooks failed, ret %d line %d\n", ret, ret_erri_line);
	return ret;

register_failed:
	unregister_trace_android_vh_scheduler_tick(tt_tick, NULL);
	return ret;
}

static void __exit exit_vip_engine(void)
{
	/* Cleanup sysfs interface */
	vip_engine_sysfs_exit();

	/* Unregister trace hook to avoid callbacks after module exit */
	unregister_trace_android_vh_scheduler_tick(tt_tick, NULL);

	/* Unregister input handler */
	input_unregister_handler(&tt_input_handler);

	/* Flush pending works to avoid use-after-free */
	mutex_lock(&launch_boost_lock);
	cancel_delayed_work(&launch_boost_dwork);
	mutex_unlock(&launch_boost_lock);
	flush_work(&launch_boost_dwork.work);
	flush_work(&tt_vip_worker);
	flush_work(&tt_vip_periodic_worker);

	/* Binder cleanup (includes its own trace hook unregister and list clear) */
	vip_engine_binder_exit();

	/* loom cleanup */
	loom_affinity_node_exit();
}
module_init(init_vip_engine);
module_exit(exit_vip_engine);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("MediaTek Inc.");
MODULE_DESCRIPTION("MediaTek vip-engine");
