// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023 MediaTek Inc.
 */
#include <linux/rbtree.h>
#include <linux/atomic.h>
#include <linux/module.h>
#include <linux/slab.h>
#include <linux/cpufreq.h>
#include <linux/list.h>
#include <linux/kernel.h>
#include <linux/types.h>
#include <linux/math64.h>
#include <linux/math.h>
#include <linux/cpufreq.h>
#include <linux/workqueue.h>
#include <linux/hrtimer.h>
#include <linux/ktime.h>
#include <linux/sched.h>
#include <uapi/linux/sched/types.h>
#include <linux/cgroup-defs.h>
#include <linux/sched/cputime.h>
#include <linux/atomic.h>
#include <sched/sched.h>

#include "sched_knob_ctrl.h"
#include "eas/grp_awr.h"
#include "eas/group.h"
#include "eas/eas_plus.h"
#include "eas/vip.h"
#include "sugov/cpufreq.h"
//#include "fpsgo_frame_info.h"
#include "sbe_base.h"
#include "sbe_cpu_ctrl.h"
#include "sbe_usedext.h"
#include "sbe_sysfs.h"
#include "core_ctl.h"
#include "sbe_frame_rescue.h"
#include "sbe_trace_event.h"

#define SBE_RESCUE_MODE_UNTIL_QUEUE_END 2
#define UX_TARGET_DEFAULT_FPS 60
#define GAS_ENABLE_FPS 70
#define SBE_FRAME_CAP_THREASHOLD_P 90
#define SBE_FRAME_CAP_THREASHOLD 21
#define SBE_FRAME_CAP_THREASHOLD_L 18
#define SBE_RESCUE_MORE_THREASHOLD 5
#define SBE_RESUCE_MODE_END 0
#define SBE_RESUCE_MODE_START 1
#define SBE_RESUCE_MODE_TO_QUEUE_END 2
#define SBE_RESUCE_MODE_UPDATE_RESCUE_STRENGTH 3
#define UTIL_EST_RESET_VALUE 0

#define WF_MONITOR_THREAD_NAMES    "CrRendererMain,Chrome_InProcGp"
#define WF_MONITOR_THREAD_COUNT    2
#define WF_SANDBOX_THREAD_NAME     "CrRendererMain"
#define WF_SANDBOX_THREAD_COUNT    1

static DEFINE_MUTEX(sbe_rescue_lock);

static struct kmem_cache *frame_info_cachep __ro_after_init;
static struct kmem_cache *ux_scroll_info_cachep __ro_after_init;
static struct kmem_cache *hwui_frame_info_cachep __ro_after_init;

static int sbe_notify_fpsgo_vir_boost;
static atomic_t sbe_notify_fpsgo_vir_boost_status = ATOMIC_INIT(0);
static int sbe_rescue_enable;
static int sbe_enhance_f;
static int sbe_dy_max_enhance;
static int sbe_dy_enhance_margin;
static int sbe_dy_rescue_enable;
static int sbe_dy_frame_threshold;
static int scroll_cnt;
static int global_ux_blc;
static int global_ux_max_pid;
static int set_deplist_vip;
static int set_deplist_affinity;
static int set_deplist_ls;
static int ux_general_policy;
static int ux_general_policy_type;
static int ux_general_policy_dpt_setwl;
static int gas_threshold;
static int gas_threshold_for_low_TLP;
static int gas_threshold_for_high_TLP;
static int global_sbe_dy_enhance;
static int global_sbe_dy_enhance_max_pid;
/* Render loading record array - similar to rescue_type_records
 * Array size is 5, using round-robin when PID not found
 * Format: high 14 bits = PID % 16384, low 18 bits = render_loading
 *
 * Lock-free design rationale:
 * - Each array element is int32, which is atomically read/written on all platforms
 * - We use READ_ONCE/WRITE_ONCE to prevent compiler optimizations and ensure
 *   single-copy atomicity (no torn reads/writes)
 * - The round-robin index uses atomic_t for safe concurrent increment
 * - Slight inconsistency (reading stale data) is acceptable for this use case
 *   since render_loading is advisory information, not critical for correctness
 */
#define RENDER_LOADING_RECORD_SIZE 5
#define RENDER_LOADING_PID_MASK 0xFFFC0000
#define RENDER_LOADING_PID_SHIFT 18
#define RENDER_LOADING_VALUE_MASK 0x0003FFFF
#define FLT_COEF_RATIO_CTRL -1
#define FLT_MARGIN 20
#define WF_ACTIVE_RATIO_PEAK_THRESHOLD 40
#define WF_MIN_SCROLL_DUR_NS 500000000ULL
#define WF_PEAK_HOLD_SCROLLS 6
static int render_loading_records[RENDER_LOADING_RECORD_SIZE];
static atomic_t render_loading_record_idx = ATOMIC_INIT(0);
static int sbe_critical_basic_cap;
static int sbe_ai_ctrl_enabled;
static int sbe_uclamp_margin;
static int sbe_runnable_util_est_disable;
static int sbe_extra_sub_en_deque_enable;
static int sbe_extra_sub_deque_margin_time;
static int sbe_dpt_enable;
static int sbe_dpt_status;
static int switch_dpt_version;
static int sbe_force_bypass_dpt;
static int sbe_loading_threshold_el;
static int sbe_loading_threashold_l;
static int sbe_loading_threashold_m;
static int sbe_loading_threashold_h;
static int sbe_frame_skip_aware_loading;
static int sbe_jank_threshold;
static int sbe_loading_type_stable_enable;
static int sbe_affinity_task;
static int sbe_affinity_task_min_cap;
static int sbe_affinity_task_low_threshold_cap;
static int sbe_ignore_vip_task_enable;
static int sbe_ignore_vip_task_status;
static int sbe_without_dpt_enable;
static int sbe_bypass_power_calc_enable = 1;
/*For AI jank detection*/
static int ai_rescuing_frame_id;
static int registered;
static int curr_pid;
static unsigned long long curr_idf;

/*For smart cap begin*/
static int sbe_dy_frame_sample_cap;
static int sbe_smart_cap_enable = 1;
static int sbe_uclamp_separation_delta = 10;
static int sbe_skip_cancel_rescue_area_threshold = 1000;//perf_idx * ms
static int sbe_skip_cancel_consecutive_jank_threshold = 3;
static int sbe_skip_cancel_jank_rate_threshold = 80;
static int sbe_skip_cancel_check_window = 10;
static int sbe_optimize_cap_stability_threshold = 50;
/* Must match SBE_SMART_CAP_WINDOW_SIZE in ux_smart_cap.h */
#define SBE_SMART_CAP_WINDOW_SIZE 6
static int sbe_decay_weights[SBE_SMART_CAP_WINDOW_SIZE] = {6, 5, 4, 3, 1, 1};
/* Dynamic configuration for low loading frame sampling interval */
static int sbe_loading_sample_interval;

static int sbe_work_thread_vip_level;
static int sbe_work_thread_switch_rt;

module_param(sbe_dy_frame_sample_cap, int, 0644);
module_param(sbe_skip_cancel_consecutive_jank_threshold, int, 0644);
module_param(sbe_skip_cancel_jank_rate_threshold, int, 0644);
module_param(sbe_skip_cancel_check_window, int, 0644);
module_param(sbe_optimize_cap_stability_threshold, int, 0644);
module_param(sbe_without_dpt_enable, int, 0644);
module_param(switch_dpt_version, int, 0644);
module_param(sbe_smart_cap_enable, int, 0644);
module_param(sbe_uclamp_separation_delta, int, 0644);
module_param(sbe_skip_cancel_rescue_area_threshold, int, 0644);
module_param(sbe_loading_sample_interval, int, 0644);
module_param(sbe_work_thread_vip_level, int, 0644);

/*For smart cap end*/


atomic_t g_web_or_flutter_tgid = ATOMIC_INIT(0);
struct task_info g_dep_arr_last[FPSGO_MAX_TASK_NUM];

typedef void (*heavy_fp)(int jank, int tgid, int pid, unsigned long long frameid);
int (*register_jank_ux_callback_fp)(heavy_fp cb);
EXPORT_SYMBOL(register_jank_ux_callback_fp);
int (*unregister_jank_ux_callback_fp)(heavy_fp cb);
EXPORT_SYMBOL(unregister_jank_ux_callback_fp);
void (*sbe_frame_hint_fp)(int frame_start, int perf_index, int capacity_area,
								int buffer_count, unsigned long long frame_id);
EXPORT_SYMBOL(sbe_frame_hint_fp);

void (*enable_ux_jank_detection_fp)(bool enable, const char *info, int tgid, int pid);
EXPORT_SYMBOL(enable_ux_jank_detection_fp);


#include "vip_engine/vip_engine_main.h"

#if IS_ENABLED(CONFIG_ARM64)
#define SMART_LAUNCH_BOOST_SUPPORT_CLUSTER_NUM 3
static int smart_launch_off_on;
static int cluster_num;
static int nr_freq_opp_cnt;
struct smart_launch_capacity_info {
	unsigned int *capacity;
	int first_cpu_id;
	int num_opp;
};
struct smart_launch_capacity_info *capacity_info;
#endif

module_param(sbe_rescue_enable, int, 0644);
module_param(sbe_enhance_f, int, 0644);
module_param(sbe_dy_frame_threshold, int, 0644);
module_param(sbe_dy_rescue_enable, int, 0644);
module_param(sbe_dy_max_enhance, int, 0644);
module_param(sbe_dy_enhance_margin, int, 0644);
module_param(scroll_cnt, int, 0644);
module_param(set_deplist_vip, int, 0644);
module_param(set_deplist_affinity, int, 0644);
module_param(set_deplist_ls, int, 0644);
module_param(ux_general_policy, int, 0644);
module_param(ux_general_policy_type, int, 0644);
module_param(ux_general_policy_dpt_setwl, int, 0644);
module_param(gas_threshold_for_low_TLP, int, 0644);
module_param(gas_threshold_for_high_TLP, int, 0644);
module_param(smart_launch_off_on, int, 0644);
module_param(sbe_critical_basic_cap, int, 0644);
module_param(sbe_ai_ctrl_enabled, int, 0644);
module_param(sbe_uclamp_margin, int, 0644);
module_param(sbe_runnable_util_est_disable, int, 0644);
module_param(sbe_extra_sub_en_deque_enable, int, 0644);
module_param(sbe_extra_sub_deque_margin_time, int, 0644);
module_param(sbe_notify_fpsgo_vir_boost, int, 0644);
module_param(sbe_dpt_enable, int, 0644);
module_param(sbe_force_bypass_dpt, int, 0644);
module_param(sbe_loading_threashold_l, int, 0644);
module_param(sbe_loading_threashold_m, int, 0644);
module_param(sbe_loading_threashold_h, int, 0644);
module_param(sbe_affinity_task, int, 0644);
module_param(sbe_affinity_task_min_cap, int, 0644);
module_param(sbe_affinity_task_low_threshold_cap, int, 0644);
module_param(sbe_ignore_vip_task_enable, int, 0644);
module_param(sbe_frame_skip_aware_loading, int, 0644);
module_param(sbe_jank_threshold, int, 0644);
module_param(sbe_loading_type_stable_enable, int, 0644);
module_param(sbe_bypass_power_calc_enable, int, 0644);
module_param(sbe_work_thread_switch_rt, int, 0644);

int get_sbe_work_thread_switch_rt(void)
{
	return sbe_work_thread_switch_rt;
}
EXPORT_SYMBOL(get_sbe_work_thread_switch_rt);

int get_sbe_work_thread_vip_level(void)
{
	return sbe_work_thread_vip_level;
}
EXPORT_SYMBOL(get_sbe_work_thread_vip_level);

int get_sbe_dy_max_enhance(void)
{
	return sbe_dy_max_enhance;
}
EXPORT_SYMBOL(get_sbe_dy_max_enhance);

int get_sbe_dy_frame_threshold(void)
{
	return sbe_dy_frame_threshold;
}
EXPORT_SYMBOL(get_sbe_dy_frame_threshold);

int get_sbe_affinity_task_min_cap(void)
{
	return sbe_affinity_task_min_cap;
}
EXPORT_SYMBOL(get_sbe_affinity_task_min_cap);

int get_sbe_affinity_task(void)
{
	return sbe_affinity_task;
}
EXPORT_SYMBOL(get_sbe_affinity_task);

int get_sbe_set_deplist_affinity(void)
{
	return set_deplist_affinity;
}
EXPORT_SYMBOL(get_sbe_set_deplist_affinity);

int get_sbe_enhance_f(void)
{
	return sbe_enhance_f;
}
EXPORT_SYMBOL(get_sbe_enhance_f);

int get_sbe_loading_threashold_l(void)
{
	return sbe_loading_threashold_l;
}
EXPORT_SYMBOL(get_sbe_loading_threashold_l);

int get_sbe_loading_threashold_h(void)
{
	return sbe_loading_threashold_h;
}
EXPORT_SYMBOL(get_sbe_loading_threashold_h);

int get_sbe_loading_threashold_m(void)
{
	return sbe_loading_threashold_m;
}
EXPORT_SYMBOL(get_sbe_loading_threashold_m);

int get_sbe_scroll_cnt(void)
{
	return scroll_cnt;
}
EXPORT_SYMBOL(get_sbe_scroll_cnt);

int get_sbe_dy_rescue_enable(void)
{
	return sbe_dy_rescue_enable;
}
EXPORT_SYMBOL(get_sbe_dy_rescue_enable);

int get_sbe_sbe_without_dpt_enable(void)
{
	return sbe_without_dpt_enable;
}

int get_sbe_critical_basic_cap(void)
{
	return sbe_critical_basic_cap;
}

int get_sbe_extra_sub_en_deque_enable(void)
{
	return sbe_extra_sub_en_deque_enable;
}

unsigned long long get_sbe_extra_sub_deque_margin_time(void)
{
	if (sbe_extra_sub_deque_margin_time < 0 ||
		sbe_extra_sub_deque_margin_time >= SBE_DEFAULT_DEUQUE_MARGIN_MAX_TIME_NS)
		return SBE_DEFAULT_DEUQUE_MARGIN_TIME_NS;

	return sbe_extra_sub_deque_margin_time;
}

int get_sbe_disable_runnable_util_est_status(void)
{
	return sbe_runnable_util_est_disable;
}

int get_ux_general_policy(void)
{
	return ux_general_policy;
}

int sbe_get_perf(void)
{
	return global_ux_blc;
}
int sbe_get_rescue_enhance(void)
{
	return global_sbe_dy_enhance;
}

/**
 * sbe_query_render_loading - Query render loading for a given PID
 * @pid: Process ID to query
 *
 * Queries the recorded render_loading for the given PID.
 *
 * Return: render_loading value if found, 0 if not found
 */
static int sbe_query_render_loading(int pid)
{
	int pid_mod = pid & 0x3FFF;  /* Use bitwise AND instead of modulo (equivalent to % 16384) */
	int render_loading = 0;
	int i;
	int stored_record;

	/* Search for matching PID (lock-free read) */
	for (i = 0; i < RENDER_LOADING_RECORD_SIZE; i++) {
		stored_record = READ_ONCE(render_loading_records[i]);
		if (((stored_record >> RENDER_LOADING_PID_SHIFT) & 0x3FFF) == pid_mod) {
			render_loading = stored_record & RENDER_LOADING_VALUE_MASK;
			break;
		}
	}

	return render_loading;
}

/**
 * sbe_get_render_loading - Get render loading for current PID
 *
 * Queries the recorded render_loading for the current process.
 * This function searches through the render_loading_records array
 * to find a matching PID and returns its loading value.
 *
 * Return: render_loading value if found, 0 if not found
 */
int sbe_get_render_loading(void)
{
	return sbe_query_render_loading(current->pid);
}

/**
 * sbe_query_render_loading_by_pid - Query render loading for a specific PID (exported)
 * @pid: Process ID to query
 *
 * Exported wrapper function to query render loading for any given PID.
 * This allows external modules to query render loading information.
 *
 * Return: render_loading value if found, 0 if not found
 */
int sbe_query_render_loading_by_pid(int pid)
{
	return sbe_query_render_loading(pid);
}
EXPORT_SYMBOL(sbe_query_render_loading_by_pid);


void sbe_core_ctl_ignore_vip_task(struct sbe_render_info *thr, int ignore_enable)
{

	if (!thr)
		return;

	if (sbe_ignore_vip_task_enable) {
		if (ignore_enable) {
			core_ctl_consider_VIP(0);
			sbe_ignore_vip_task_status = 1;
		} else {
			core_ctl_consider_VIP(1);
			sbe_ignore_vip_task_status = 0;
		}
		sbe_trace("[SBE] pid:%d, bufid:%llu, ignore_vip_task:%d",
					thr->pid, thr->buffer_id, ignore_enable);
	} else {
		if (sbe_ignore_vip_task_status) {
			core_ctl_consider_VIP(1);
			sbe_ignore_vip_task_status = 0;
		}
		sbe_trace("[SBE] pid:%d, bufid:%llu, ignore_vip_task:%d",
					thr->pid, thr->buffer_id, 0);
	}
}
EXPORT_SYMBOL(sbe_core_ctl_ignore_vip_task);

static void sbe_dpt_reset_scheduler_params(void)
{
#if IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
		if(switch_dpt_version == 2) {
			set_flt_coef_ratio_ctrl(FLT_COEF_RATIO_CTRL);
			set_all_cpu_flt_margin(FLT_MARGIN);
			unset_rt_task_dpt_pass();
			sbe_trace("%s: reset scheduler params", __func__);
		}
#endif
}

void sbe_set_dpt_policy(struct sbe_render_info *thr, int start)
{
	if (!sbe_dpt_enable) {
		if (sbe_dpt_status) {
			set_flt_coef_margin_ctrl(0);
			sbe_dpt_reset_scheduler_params();
			sbe_dpt_status = 0;
			sbe_trace("%s: force set disable", __func__);
		}
		sbe_systrace_c(10000, 6666, 0, "[ux]dpt_policy_status");
		sbe_systrace_c(thr->pid, thr->buffer_id, 0, "[ux]dpt_policy");
		return;
	}

	if (start) {
		set_flt_coef_margin_ctrl(1);
		sbe_dpt_status = 1;
		if (thr->loading_type == RENDER_LOADING_LOW && switch_dpt_version == 2){
			set_flt_coef_ratio_ctrl(100);
			set_rt_task_dpt_pass(0);
			set_all_cpu_flt_margin(-25);
			sbe_trace("[SBE] pid:%d, flt_ratio=100, rt bypass, margin-25", thr->pid);
		}
		sbe_systrace_c(10000, 6666, 1, "[ux]dpt_policy_status");
		sbe_systrace_c(thr->pid, thr->buffer_id, 1, "[ux]dpt_policy");
		sbe_trace("%s: set enable", __func__);
	} else {
		set_flt_coef_margin_ctrl(0);
		sbe_dpt_reset_scheduler_params();
		sbe_dpt_status = 0;
		sbe_systrace_c(10000, 6666, 0, "[ux]dpt_policy_status");
		sbe_systrace_c(thr->pid, thr->buffer_id, 0, "[ux]dpt_policy");
		sbe_trace("%s: set disable", __func__);
	}
}

void sbe_force_reset_dpt_policy(void)
{
	set_flt_coef_margin_ctrl(0);
	sbe_dpt_reset_scheduler_params();
	sbe_systrace_c(10000, 6666, 0, "[ux]dpt_policy_status");
}

int sbe_set_sbb(int pid, int set, int active_ratio)
{
	if (set)
		set_sbb(SBB_TASK, pid, true);
	else
		set_sbb(SBB_TASK, pid, false);

	if (active_ratio > 0 && active_ratio <= 100)
		set_sbb_active_ratio(active_ratio);

	return 0;
}

void fbt_ux_set_perf(int cur_pid, int cur_blc)
{
	global_ux_blc = cur_blc;
	global_ux_max_pid = cur_pid;
}

void sbe_set_global_sbe_dy_enhance(int cur_pid, int cur_dy_enhance)
{
	global_sbe_dy_enhance = cur_dy_enhance;
	global_sbe_dy_enhance_max_pid = cur_pid;
}

/**
 * sbe_set_global_render_loading - Record render loading for a given PID
 * @cur_pid: Process ID to record
 * @cur_loading: Render loading value to store
 *
 * Records the render loading value for the specified PID using a lock-free
 * array-based approach with round-robin allocation. Similar to rescue_type
 * recording mechanism.
 *
 * The function first searches for an existing record with matching PID.
 * If found, it updates the value in place. If not found, it uses the
 * round-robin index to allocate a new slot.
 *
 * Context: Any. Lock-free implementation using READ_ONCE/WRITE_ONCE.
 */
void sbe_set_global_render_loading(int cur_pid, int cur_loading)
{
	int pid_mod = cur_pid & 0x3FFF;  /* Use bitwise AND instead of modulo (equivalent to % 16384) */
	int record_value = (pid_mod << RENDER_LOADING_PID_SHIFT) | (cur_loading & RENDER_LOADING_VALUE_MASK);
	int i;
	int stored_record;
	int found = 0;
	int idx;

	/* First, try to find existing record for this PID (lock-free read) */
	for (i = 0; i < RENDER_LOADING_RECORD_SIZE; i++) {
		stored_record = READ_ONCE(render_loading_records[i]);
		if (((stored_record >> RENDER_LOADING_PID_SHIFT) & 0x3FFF) == pid_mod) {
			WRITE_ONCE(render_loading_records[i], record_value);
			found = 1;
			break;
		}
	}

	/* If not found, use round-robin index (atomic increment) */
	if (!found) {
		idx = atomic_read(&render_loading_record_idx);
		WRITE_ONCE(render_loading_records[idx], record_value);
		/* Atomic increment with wrap-around using if instead of modulo */
		idx++;
		if (idx >= RENDER_LOADING_RECORD_SIZE)
			idx = 0;
		atomic_set(&render_loading_record_idx, idx);
	}
}

/**
 * sbe_notify_fpsgo_do_virtual_boost - Control virtual boost for FPSGO
 * @enable: Enable/disable virtual boost
 * @tgid: Task group ID
 * @render_tid: Render thread ID
 *
 * This function manages the virtual boost state for FPSGO performance optimization.
 * It handles the creation and cleanup of virtual boost components based on the
 * enable flag and current system state.
 *
 * Return: void
 */
void sbe_notify_fpsgo_do_virtual_boost(int enable, int tgid, int render_tid)
{
	int ret = 0;

	/* Parameter validation */
	if (tgid <= 0 || render_tid <= 0) {
		sbe_systrace_c(tgid, SBE_HWUI_VIRTUAL_BUFFER_ID, -1, "virtual_boost");
		return;
	}

	/* Handle disabled state */
	if (!sbe_notify_fpsgo_vir_boost) {
		if (atomic_read(&sbe_notify_fpsgo_vir_boost_status)) {
			sbe_trace("Cleaning up virtual boost: tgid=%d, render_tid=%d\n",
				  tgid, render_tid);
			fpsgo_other2comp_control_pause(render_tid, SBE_HWUI_VIRTUAL_BUFFER_ID);
			fpsgo_other2comp_user_close(tgid, render_tid, SBE_HWUI_VIRTUAL_BUFFER_ID);
			atomic_set(&sbe_notify_fpsgo_vir_boost_status, 0);
		}
		sbe_systrace_c(tgid, SBE_HWUI_VIRTUAL_BUFFER_ID, 0, "virtual_boost");
		return;
	}

	/* Handle enable/disable requests */
	if (enable) {
		sbe_trace("Creating virtual boost: tgid=%d, render_tid=%d\n",
			  tgid, render_tid);
		ret = fpsgo_other2comp_user_create(tgid, render_tid,
						 SBE_HWUI_VIRTUAL_BUFFER_ID,
						 NULL, 0, 0);
		if (ret) {
			sbe_systrace_c(tgid, SBE_HWUI_VIRTUAL_BUFFER_ID, -2, "virtual_boost");
			return;
		}
		fpsgo_other2comp_control_resume(render_tid, SBE_HWUI_VIRTUAL_BUFFER_ID);
		atomic_set(&sbe_notify_fpsgo_vir_boost_status, 1);
	} else {
		sbe_trace("Disabling virtual boost: tgid=%d, render_tid=%d\n",
			  tgid, render_tid);
		fpsgo_other2comp_control_pause(render_tid, SBE_HWUI_VIRTUAL_BUFFER_ID);
		fpsgo_other2comp_user_close(tgid, render_tid, SBE_HWUI_VIRTUAL_BUFFER_ID);
		atomic_set(&sbe_notify_fpsgo_vir_boost_status, 0);
	}

	sbe_systrace_c(tgid, SBE_HWUI_VIRTUAL_BUFFER_ID, enable, "virtual_boost");
}

static int sbe_set_affinity(int pid, const struct cpumask *in_mask)
{
	struct task_struct *p;
	int retval;

	rcu_read_lock();

	p = find_task_by_vpid(pid);
	if (!p) {
		rcu_read_unlock();
		return -ESRCH;
	}

	/* Prevent p going away */
	get_task_struct(p);
	rcu_read_unlock();

	if (p->flags & PF_NO_SETAFFINITY) {
		retval = -EINVAL;
		goto out_put_task;
	}

	retval = set_cpus_allowed_ptr(p, in_mask);
out_put_task:
	put_task_struct(p);
	return retval;
}

void sbe_set_affinity_on_scrolling(int pid, int r_cpu_mask)
{
	int ret;
	int cpu;
	struct cpumask new_mask;

	cpumask_clear(&new_mask);
	for_each_possible_cpu(cpu) {
		if (r_cpu_mask & (1 << cpu))
			cpumask_set_cpu(cpu, &new_mask);
	}

	ret = sbe_set_affinity(pid, &new_mask);
	if (ret) {
		sbe_systrace_c(pid, 0, ret, "setaffinity fail");
		sbe_systrace_c(pid, 0, 0, "setaffinity fail");
	}
}

void sbe_set_task_ls(int pid, int set, unsigned int prefer_type)
{
#if IS_ENABLED(CONFIG_MTK_SCHEDULER)
	if (set)
		set_task_ls_prefer_cpus(pid, prefer_type);
	else
		unset_task_ls_prefer_cpus(pid);
#endif
}

void sbe_set_deplist_policy(struct sbe_render_info *thr, int policy)
{
	int i, ret;
	char pid_buf[320] = {0};

	if (!thr)
		return;

#if IS_ENABLED(CONFIG_MTK_SCHEDULER) && IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
	for (i = 0; i < thr->dep_num; i++) {
		if (thr->dep_arr[i] <= 0)
			continue;
		/* TopN thread VIP managed by sbe_wv, skip WORKER_VIP */
		if (sbe_wv_is_boosted_tid(NULL, thr->dep_arr[i]))
			continue;

		char pid_str[10];

		ret = snprintf(pid_str, sizeof(pid_str), "%d,", thr->dep_arr[i]);
		if (ret > 0
				&& strlen(pid_buf) + strlen(pid_str) < sizeof(pid_buf))
			strcat(pid_buf, pid_str);

		if (set_deplist_vip) {
			if (policy == SBE_TASK_DISABLE)
				unset_vip_ctrl_node(thr->dep_arr[i], WORKER_VIP, 2);
			else if (policy == SBE_TASK_ENABLE)
				set_vip_ctrl_node(thr->dep_arr[i], WORKER_VIP, 12, 2);
		}
		if (set_deplist_ls)
			sbe_set_task_ls(thr->dep_arr[i], policy, SBE_PREFER_NONE);
	}
#endif

	if (set_deplist_vip) {
		sbe_trace("[ux]set_deplist_vip=%d for %s\n", policy, pid_buf);
		sbe_systrace_c(thr->pid, thr->buffer_id, policy, "[ux]set_vip");
	}
	if (set_deplist_ls) {
		sbe_trace("[ux]set_deplist_ls=%d for %s\n", policy, pid_buf);
		sbe_systrace_c(thr->pid, thr->buffer_id, policy, "[ux]set_ls");
	}
}

void sbe_set_curr_thread_info(int pid, unsigned long long identifier)
{
	curr_pid = pid;
	curr_idf = identifier;
}

void receive_jank_detection(int perf, int tgid, int pid, unsigned long long frameid)
{
	struct sbe_render_info *sbe_rinfo = NULL;

	sbe_get_tree_lock(__func__);
	sbe_rinfo =	sbe_get_render_info(curr_pid, curr_idf, 0);

	if (sbe_rinfo != NULL) {
		sbe_trace("Received curr_pid %d, heavy detection: %d", curr_pid, perf);
		sbe_do_rescue(sbe_rinfo, 1, perf, RESCUE_TYPE_AI_RESCUE, 0, frameid);
	}
	sbe_put_tree_lock(__func__);
}

void sbe_notify_ux_jank_detection(bool enable, int tgid, int pid, unsigned long mask,
			struct sbe_render_info *sbe_thr, unsigned long long buf_id)
{
	char *proc_name = NULL;

	if (!enable_ux_jank_detection_fp || !sbe_ai_ctrl_enabled)
		return;

	proc_name = vzalloc(MAX_PROCESS_NAME_LEN * sizeof(char));
	if (!proc_name)
		goto out;

	proc_name[15] = '\0';
	sbe_get_proc_name(tgid, proc_name);
	enable_ux_jank_detection_fp(enable, proc_name, tgid, pid);
	sbe_trace("ux jank detection: tgid=%d, pid=%d, proc_name=%s,enable=%d, mask=%llu\n",
		tgid, pid, proc_name, enable, mask);

	if (enable && test_bit(SBE_HWUI, &mask) && sbe_thr != NULL)
		sbe_set_curr_thread_info(pid, buf_id);

	vfree(proc_name);
out:
	return;
}

void sbe_register_jank_cb(unsigned long mask)
{
	if (test_bit(SBE_HWUI, &mask)) {
		if (!sbe_ai_ctrl_enabled) {
			if (unregister_jank_ux_callback_fp && registered == 1) {
				unregister_jank_ux_callback_fp(receive_jank_detection);
				sbe_trace("unregister_jank_ux_callback_fp...");
				registered = 0;
			}
		} else {
			if (register_jank_ux_callback_fp && registered == 0) {
				register_jank_ux_callback_fp(receive_jank_detection);
				sbe_trace("register_jank_ux_callback_fp...");
				registered = 1;
			}
		}
	}

}

static int sbe_cal_perf(long long t_cpu_cur, long long target_time,
	struct sbe_render_info *thread_info, long aa)
{
	unsigned int blc_wt = 0U;
	int pid;
	unsigned long long buffer_id;
	unsigned long long t1, t2, t_Q2Q;
	long aa_n = -1;
	int ret = 0;

	if (!thread_info) {
		pr_debug("ERROR %d\n", __LINE__);
		return 0;
	}

	pid = thread_info->pid;
	buffer_id = thread_info->buffer_id;

	t1 = (unsigned long long)t_cpu_cur;
	t1 = nsec_to_100usec(t1);
	t2 = target_time;
	t2 = nsec_to_100usec(t2);
	t_Q2Q = thread_info->frame_time;
	t_Q2Q = nsec_to_100usec(t_Q2Q);
	aa_n = aa;

	ret = fpsgo_other2fbt_calculate_frame_loading(aa, t1, t_Q2Q, &aa_n);
	if (ret) {
		pr_debug("ERROR %d\n", __LINE__);
		goto out;
	}

	ret = fpsgo_other2fbt_calculate_blc(aa_n, t2, 0, t_Q2Q, 0, &blc_wt);
	if (ret)
		pr_debug("ERROR %d\n", __LINE__);

out:
	sbe_systrace_c(pid, buffer_id, aa_n, "[ux]aa");
	blc_wt = clamp(blc_wt, 1U, 100U);

	return blc_wt;
}

void __sbe_set_per_task_cap(struct sbe_render_info *thr, int min_cap, int max_cap)
{
	int i;
	char temp[7] = {"\0"};
	char *local_dep_str = NULL;
	int ret = 0;
	unsigned int min_uclamp;
	unsigned int max_uclamp;
	unsigned long cur_min;
	unsigned long cur_max;
	struct sched_attr attr = {};
	struct task_struct *p;
	bool need_trace = trace_sbe_trace_enabled();

	attr.sched_policy = -1;
	attr.sched_flags =
		SCHED_FLAG_KEEP_ALL |
		SCHED_FLAG_UTIL_CLAMP |
		SCHED_FLAG_RESET_ON_FORK;

	if (min_cap == 0 && max_cap == 100) {
		attr.sched_util_min = -1;
		attr.sched_util_max = -1;
	} else {
		max_uclamp = (max_cap << 10) / 100U;
		max_uclamp = clamp(max_uclamp, 1U, 1024U);
		min_uclamp = (min_cap << 10) / 100U;
		min_uclamp = clamp(min_uclamp, 1U, max_uclamp);

		if (sbe_uclamp_margin) {
			attr.sched_util_min = (min_uclamp << 10) / 1280;
			attr.sched_util_max = (max_uclamp << 10) / 1280;
		} else {
			attr.sched_util_min = min_uclamp;
			attr.sched_util_max = max_uclamp;
		}
	}

	if (need_trace) {
		local_dep_str = vzalloc((MAX_TASK_NUM + 1) * 7 * sizeof(char));
		if (!local_dep_str)
			goto out;
		local_dep_str[0] = '\0';
	}

	for (i = 0; i < min(thr->dep_num, MAX_TASK_NUM); i++) {
		if (thr->dep_arr[i] <= 0)
			continue;
		/* TopN thread uclamp managed by sbe_wv, skip BLC override */
		if (sbe_wv_is_boosted_tid(NULL, thr->dep_arr[i]))
			continue;

		rcu_read_lock();
		p = find_task_by_vpid(thr->dep_arr[i]);
		if (likely(p))
			get_task_struct(p);
		rcu_read_unlock();

		if (likely(p)) {
			cur_min = uclamp_eff_value(p, UCLAMP_MIN);
			cur_max = uclamp_eff_value(p, UCLAMP_MAX);
			if (cur_min != attr.sched_util_min || cur_max != attr.sched_util_max) {
				attr.sched_policy = p->policy;

				if (rt_policy(p->policy))
					attr.sched_priority = p->rt_priority;
				else
					attr.sched_priority = 0;

				ret = sched_setattr_nocheck(p, &attr);
			}
			put_task_struct(p);
		}

		if (ret) {
			sbe_systrace_c(thr->dep_arr[i], 0, ret, "uclamp fail");
			sbe_systrace_c(thr->dep_arr[i], 0, 0, "uclamp fail");
		}
		sbe_systrace_c(thr->dep_arr[i], 0, attr.sched_util_min, "min_cap");
		sbe_systrace_c(thr->dep_arr[i], 0, attr.sched_util_max, "max_cap");

		if (need_trace && local_dep_str) {
			if (strlen(local_dep_str) == 0)
				ret = snprintf(temp, sizeof(temp), "%d", thr->dep_arr[i]);
			else
				ret = snprintf(temp, sizeof(temp), ",%d", thr->dep_arr[i]);

			if (ret > 0 && strlen(local_dep_str) + strlen(temp) < 256)
				strcat(local_dep_str, temp);
		}
	}

	if (need_trace && local_dep_str) {
		local_dep_str[255] = '\0';
		sbe_trace("[%d] dep-list %s", thr->pid, local_dep_str);
	}

out:
	if (local_dep_str)
		vfree(local_dep_str);
}

void sbe_set_per_task_cap(struct sbe_render_info *thr)
{
	int set_blc_wt;
	int local_min_cap = 0;
	int local_max_cap = 100;
	int ai_boost = 0;
	bool is_valid_affinity;
	bool is_valid_threshold;

	if (thr->smart_cap_uclamp_set && thr->ux_blc_cur > 0)
		return;

	set_blc_wt = thr->ux_blc_cur + thr->sbe_enhance;

	if (thr->critical_basic_cap > 0)
		set_blc_wt += thr->critical_basic_cap;

	set_blc_wt = clamp(set_blc_wt, 0, 100);

	/* Check affinity task conditions */
	is_valid_affinity = (thr->affinity_task_mask > 0) &&
		(thr->ux_affinity_task_basic_cap > 0) &&
		(thr->ux_affinity_task_basic_cap <= 100);

	is_valid_threshold = (sbe_affinity_task_low_threshold_cap > 0) &&
		(sbe_affinity_task_low_threshold_cap <= 100);

	/* Apply affinity task boost if conditions are met */
	if (is_valid_affinity && is_valid_threshold) {
		if ((set_blc_wt >= 0) && (thr->ux_blc_cur < sbe_affinity_task_low_threshold_cap)) {
			set_blc_wt += thr->ux_affinity_task_basic_cap;
			set_blc_wt = clamp(set_blc_wt, 0, 100);
		}
	}

	if (!sbe_ai_ctrl_enabled) {
		local_min_cap = set_blc_wt;
		if (!set_blc_wt || thr->sbe_enhance > 0)
			local_max_cap = 100;
		else
			local_max_cap = set_blc_wt;
	} else {
		ai_boost = thr->ai_boost > 0 ? thr->ai_boost : set_blc_wt;
		ai_boost = clamp(ai_boost, 0, 100);
		local_min_cap = ai_boost >= set_blc_wt ? thr->ai_boost : set_blc_wt;
		if (!set_blc_wt || (!thr->ai_boost || thr->sbe_enhance > 0))
			local_max_cap = 100;
		else
			local_max_cap = local_min_cap;

		sbe_systrace_c(thr->pid, thr->buffer_id, ai_boost, "[ux_ai]perf_idx");
		sbe_systrace_c(thr->pid, thr->buffer_id, set_blc_wt, "[ux_sbe]perf_idx");
	}

	__sbe_set_per_task_cap(thr, local_min_cap, local_max_cap);

	sbe_systrace_c(thr->pid, thr->buffer_id, local_min_cap, "[ux]perf_idx");
	sbe_systrace_c(thr->pid, thr->buffer_id, local_max_cap, "[ux]perf_idx_max");
}

void sbe_notify_ai_frame_hint(int frame_start, int capacity_area, struct sbe_render_info *thr,
							unsigned long long frameid)
{
	if (!sbe_frame_hint_fp || !thr || !sbe_ai_ctrl_enabled)
		return;

	if (frame_start) {
		thr->ai_boost = 0;
		sbe_trace("[ai_hint] start: %d, sbe_rescued:%d, enhance_f: %d, frameid: %llu",
				frame_start, thr->ux_blc_cur, thr->sbe_dy_enhance_f);
		sbe_frame_hint_fp(1, thr->ux_blc_cur, capacity_area, thr->cur_buffer_count, frameid);
	} else {
		sbe_trace("[ai_hint] start: %d, sbe_rescued:%d, enhance_f: %d, frameid: %llu",
				frame_start, thr->sbe_rescue, thr->sbe_dy_enhance_f);
		sbe_frame_hint_fp(0, 0, capacity_area, thr->cur_buffer_count, frameid);
	}

}

/**
 * sbe_set_smart_cap_uclamp - Set uclamp based on frame_sampling_cap
 * @thr: Render thread info
 * @boost_delta: Additional boost percentage to add to frame_sampling_cap (can be negative)
 *
 * This function sets uclamp values based on frame_sampling_cap with an optional
 * boost delta. Used both for normal smart_cap application and rescue boost.
 *
 * When boost_delta > 0: Increases uclamp for rescue
 * When boost_delta == 0: Normal smart_cap application
 * When boost_delta < 0: Decreases uclamp (not typically used)
 *
 * The final cap is clamped to [0, 100] range before converting to uclamp.
 */
void sbe_set_smart_cap_uclamp(struct sbe_render_info *thr, int boost_delta)
{
	int uclamp_min, uclamp_max;
	int effective_cap;
	u64 temp;

	if (!thr || thr->frame_sampling_cap <= 0)
		return;

	/* Remove previous perf_idx setting */
	sbe_reset_frame_cap(thr);

	/* Calculate effective cap with boost delta */
	effective_cap = thr->frame_sampling_cap + boost_delta;
	effective_cap = clamp(effective_cap, 0, 100);

	/* Convert effective_cap (0-100) to uclamp value (0-1024) */
	temp = (u64)effective_cap * 1024;
	uclamp_min = (int)div_u64(temp, 100);
	if (uclamp_min < 0)
		uclamp_min = 0;
	else if (uclamp_min > 1024)
		uclamp_min = 1024;

	uclamp_max = uclamp_min + sbe_uclamp_separation_delta;
	if (uclamp_max > 1024 || uclamp_min == 0)
		uclamp_max = 1024;

	sbe_consistency_policy_vip(1, thr->pid, uclamp_min, uclamp_max, 1);
	sbe_consistency_policy_vip(1, thr->tgid, uclamp_min, uclamp_max, 1);

	sbe_systrace_c(thr->pid, 5566, uclamp_min, "[ux]smart_cap");

	sbe_trace("[SBE_SMART_CAP] set_uclamp: pid=%d base_cap=%d boost=%d ef_cap=%d u_min=%d u_max=%d",
			thr->pid, thr->frame_sampling_cap, boost_delta, effective_cap,
			uclamp_min, uclamp_max);
}

/**
 * sbe_unset_smart_cap_uclamp - Unset smart_cap uclamp constraint
 * @thr: Render thread info
 *
 * This function removes the smart_cap uclamp constraint by unsetting VIP policy.
 * Used when exiting smart_cap mode or when rescue needs full CPU performance.
 */
void sbe_unset_smart_cap_uclamp(struct sbe_render_info *thr)
{
	if (!thr)
		return;

	sbe_consistency_policy_vip(0, thr->pid, 0, 1024, 1);
	sbe_consistency_policy_vip(0, thr->tgid, 0, 1024, 1);
	sbe_systrace_c(thr->pid, 5566, 0, "[ux]smart_cap");

}

void sbe_do_frame_start(struct sbe_render_info *thr, unsigned long long frameid, unsigned long long ts)
{

	if (!thr)
		return;

	/* Check if smart_cap uclamp was set but frame_sampling_cap is now 0 */
	if (thr->smart_cap_uclamp_set && thr->frame_sampling_cap == 0) {
		sbe_unset_smart_cap_uclamp(thr);
		thr->smart_cap_uclamp_set = 0;
		sbe_trace("[SBE_SMART_CAP] frame_start: unset uclamp due to cap=0 pid=%d",
				thr->pid);
	}

	thr->ux_blc_cur = thr->ux_blc_next;

	thr->ux_affinity_task_basic_cap = 0;
	if (thr->affinity_task_mask)
		thr->ux_affinity_task_basic_cap = clamp(sbe_affinity_task_min_cap, 0, 100);

	sbe_set_per_task_cap(thr);

	//todo add frame peak detect here

	sbe_notify_ai_frame_hint(1, -1, thr, frameid);
}
EXPORT_SYMBOL(sbe_do_frame_start);

void sbe_reset_frame_cap(struct sbe_render_info *thr)
{
	if (!thr)
		return;

	thr->ux_affinity_task_basic_cap = 0;
	__sbe_set_per_task_cap(thr, 0, 100);
	sbe_systrace_c(thr->pid, thr->buffer_id, 0, "[ux]perf_idx");
	sbe_systrace_c(thr->pid, thr->buffer_id, 100, "[ux]perf_idx_max");
}
EXPORT_SYMBOL(sbe_reset_frame_cap);

void sbe_do_frame_end(struct sbe_render_info *thr, unsigned long long frameid,
		unsigned long long start_ts, unsigned long long end_ts)
{
	long long runtime;
	int targettime, targetfps;
	unsigned long long loading = 0;

	if (!thr)
		return;

	runtime = thr->ema_running_time;
	targetfps = thr->target_fps;
	targettime = thr->target_time;

	if (targetfps <= 0)
		targetfps = TARGET_UNLIMITED_FPS;

	if (start_ts == 0)
		goto EXIT;

	thr->frame_time = end_ts - start_ts;

	sbe_systrace_c(thr->pid, thr->buffer_id, targetfps, "[ux]target_fps");
	sbe_systrace_c(thr->pid, thr->buffer_id, targettime, "[ux]target_time");
	sbe_systrace_c(thr->pid, thr->buffer_id, (int)thr->frame_time, "[ux]frame_time");

	fpsgo_other2fbt_get_cpu_capacity_area(100/*magic number*/, thr->pid, thr->buffer_id,
		&loading, start_ts, end_ts);
	sbe_systrace_c(thr->pid, thr->buffer_id, (int)loading, "[ux]compute_loading");

	thr->ux_blc_next = sbe_cal_perf(runtime, targettime, thr, loading);

	if ((thr->pid != global_ux_max_pid && thr->ux_blc_next > global_ux_blc) ||
			thr->pid == global_ux_max_pid)
		fbt_ux_set_perf(thr->pid, thr->ux_blc_next);

	sbe_systrace_c(thr->pid, thr->buffer_id, thr->ux_blc_next, "[ux]ux_blc_next");

EXIT:
	thr->ux_blc_cur = 0;
	sbe_notify_ai_frame_hint(0, loading, thr, frameid);
	sbe_reset_deplist_task_priority(thr);
	sbe_reset_frame_cap(thr);
}
EXPORT_SYMBOL(sbe_do_frame_end);

void sbe_do_frame_err(struct sbe_render_info *thr, int frame_count,
		unsigned long long frameID, unsigned long long ts)
{
	if (!thr)
		return;

	if (frame_count == 0) {
		sbe_set_deplist_policy(thr, SBE_TASK_DISABLE);
		sbe_reset_frame_cap(thr);
	}

	//try end this frame rescue when err
	if (thr->sbe_rescuing_frame_id == frameID && thr->sbe_rescue != 0)
		sbe_do_rescue(thr, 0, 0, 0, 0, frameID);

}

void sbe_delete_frame_info(struct sbe_render_info *thr, struct ux_frame_info *info)
{
	if (!info)
		return;
	rb_erase(&info->entry, &(thr->ux_frame_info_tree));
	kmem_cache_free(frame_info_cachep, info);
}

struct ux_frame_info *sbe_search_and_add_frame_info(struct sbe_render_info *thr,
		unsigned long long frameID, unsigned long long start_ts, int action)
{
	struct rb_node **p = &(thr->ux_frame_info_tree).rb_node;
	struct rb_node *parent = NULL;
	struct ux_frame_info *tmp = NULL;

	while (*p) {
		parent = *p;
		tmp = rb_entry(parent, struct ux_frame_info, entry);
		if (frameID < tmp->frameID)
			p = &(*p)->rb_left;
		else if (frameID > tmp->frameID)
			p = &(*p)->rb_right;
		else
			return tmp;
	}
	if (action == 0)
		return NULL;
	if (frame_info_cachep)
		tmp = kmem_cache_alloc(frame_info_cachep,
			GFP_KERNEL | __GFP_ZERO);
	if (!tmp)
		return NULL;

	tmp->frameID = frameID;
	tmp->start_ts = start_ts;
	rb_link_node(&tmp->entry, parent, p);
	rb_insert_color(&tmp->entry, &(thr->ux_frame_info_tree));

	return tmp;
}

static struct ux_frame_info *sbe_find_earliest_frame_info (struct sbe_render_info *thr)
{
	struct rb_node *cur;
	struct ux_frame_info *tmp = NULL, *ret = NULL;
	unsigned long long min_ts = ULLONG_MAX;

	cur = rb_first(&(thr->ux_frame_info_tree));

	while (cur) {
		tmp = rb_entry(cur, struct ux_frame_info, entry);
		if (tmp->start_ts < min_ts) {
			min_ts = tmp->start_ts;
			ret = tmp;
		}
		cur = rb_next(cur);
	}
	return ret;

}

int sbe_count_frame_info(struct sbe_render_info *thr, int target)
{
	struct rb_node *cur;
	struct ux_frame_info *tmp = NULL;
	int ret = 0;
	int remove = 0;

	if (RB_EMPTY_ROOT(&thr->ux_frame_info_tree) == 1)
		return ret;

	cur = rb_first(&(thr->ux_frame_info_tree));
	while (cur) {
		cur = rb_next(cur);
		ret += 1;
	}
	/* error handling */
	while (ret > target) {
		tmp = sbe_find_earliest_frame_info(thr);
		if (!tmp)
			break;

		sbe_delete_frame_info(thr, tmp);
		ret -= 1;
		remove += 1;
	}
	sbe_systrace_c(thr->pid, thr->buffer_id, remove, "[ux]rb_err_remove");
	return ret;
}

void sbe_ux_reset(struct sbe_render_info *thr)
{
	struct rb_node *cur;
	struct ux_frame_info *tmp = NULL;

	if(!thr)
		return;


	cur = rb_first(&(thr->ux_frame_info_tree));

	while (cur) {
		tmp = rb_entry(cur, struct ux_frame_info, entry);
		rb_erase(&tmp->entry, &(thr->ux_frame_info_tree));
		kmem_cache_free(frame_info_cachep, tmp);
		cur = rb_first(&(thr->ux_frame_info_tree));
	}

}

void sbe_reset_deplist_task_priority(struct sbe_render_info *thr)
{
	if (!thr) {
		pr_debug("%s: NON render info!!!!\n", __func__);
		return;
	}

	sbe_set_deplist_policy(thr, SBE_TASK_DISABLE);

}

#if IS_ENABLED(CONFIG_MTK_SCHED_GROUP_AWARE) && IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
void sbe_set_group_dvfs(int start)
{
	if (start){
		//disable group dvfs when scroll begin
		group_set_mode(0);
		flt_ctrl_force_set(1);
		set_grp_dvfs_ctrl(0);
	}else{
		//enable group dvfs when scroll end
		flt_ctrl_force_set(0);
		group_set_mode(1);
	}
}

void sbe_set_gas_policy(int start)
{
	if (start){
		group_set_mode(1);
		group_set_threshold(0, gas_threshold);
		set_top_grp_aware(1,0);
		flt_ctrl_force_set(1);
		set_grp_dvfs_ctrl(9);
	}else{
		group_reset_threshold(0);
		set_top_grp_aware(0,0);
	}
	sbe_trace("gas enabled : %d, %d", start, gas_threshold);
}

void update_ux_general_policy(void)
{
	if (ux_general_policy_type == 1) {
		//update threshold for multi window, multi window is hight TLP scenario
		group_set_threshold(0, gas_threshold_for_high_TLP);
	}
}
#endif

// TODO: how to apply ?
void sbe_boost_non_hwui_policy(struct sbe_render_info *thr, int set_vip)
{
	if (!thr) {
		sbe_trace("%s: NON render info!!!!\n",
			__func__);
		return;
	}
	if (set_vip)
		sbe_set_deplist_policy(thr, SBE_TASK_ENABLE);
	else
		sbe_set_deplist_policy(thr, SBE_TASK_DISABLE);
}

void sbe_set_ux_general_policy(int scrolling, unsigned long ux_mask)
{
	int need_gas_policy __maybe_unused = 1;

#if IS_ENABLED(CONFIG_MTK_SCHED_GROUP_AWARE) && IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
	sugov_ignore_idle_cpu_util_enable_set(scrolling, INPUT_FROM_USER_WITH_KNOB);
	sbe_set_group_dvfs(scrolling);
#endif

	if (ux_general_policy_type == 0) {
		if (scrolling) {
#if IS_ENABLED(CONFIG_MTK_GEARLESS_SUPPORT)
			if (ux_general_policy_dpt_setwl) {
				set_wl_cpu_manual(0);
				sbe_trace("set_wl_cpu_manual: 0");
			}
#endif
			if (change_dpt_support_driver_hook)
				change_dpt_support_driver_hook(1);
			sbe_trace("start runtime power talbe");
		} else {
#if IS_ENABLED(CONFIG_MTK_GEARLESS_SUPPORT)
			if (ux_general_policy_dpt_setwl) {
				set_wl_cpu_manual(-1);
				sbe_trace("set_wl_cpu_manual: -1");
			}
#endif
			if (change_dpt_support_driver_hook)
				change_dpt_support_driver_hook(0);
			sbe_trace("end runtime power talbe");
		}
	} else if (ux_general_policy_type == 1) {
		sbe_trace("gas will call, fps = %d", sbe_get_display_rate());
		//If GAS policy, we will set gas_threshold for different ux type
		if (test_bit(SBE_HWUI, &ux_mask)) {
			gas_threshold = gas_threshold_for_low_TLP;
			// If dfrc < limit, dont enable gas policy
			if (sbe_get_display_rate() < GAS_ENABLE_FPS)
				need_gas_policy = 0;
		} else if (test_bit(SBE_NON_HWUI, &ux_mask)) {
			gas_threshold = gas_threshold_for_high_TLP;
		}

#if IS_ENABLED(CONFIG_MTK_SCHED_GROUP_AWARE) && IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
		if (need_gas_policy)
			sbe_set_gas_policy(scrolling);
#endif
	}
}

void sbe_enable_vip_sitch(int start, int tgid)
{
	if (start)
		set_vip_switch_push();
	else
		unset_vip_switch_push();
}

static void sbe_loading_detect_apply_policy(struct sbe_render_info *thr,
					  struct sbe_loading_result *result,
					  struct sbe_loading_config *config)
{
	if (!thr || !result || !config)
		return;

	/* Reset policy fields */
	thr->affinity_task_mask = 0;
	thr->ux_affinity_task_basic_cap = 0;
	thr->core_ctl_ignore_vip_task = 0;

	/* Apply policy based on loading type */
	if (result->loading_type == RENDER_LOADING_LOW) {
		thr->core_ctl_ignore_vip_task = 1;

	} else if (result->loading_type == RENDER_LOADING_HIGH) {
		if (config->affinity_task > 0) {
			thr->affinity_task_mask = config->affinity_task;
			thr->ux_affinity_task_basic_cap = clamp(config->affinity_task_min_cap, 0, 100);
		}
	} else if (result->loading_type == RENDER_LOADING_PEAK) {
		thr->affinity_task_mask = SBE_PREFER_NONE;
	}

	sbe_trace("[SBE]  pid: %d, bufid:%llu, af_cap: %d, t: %d", thr->pid, thr->buffer_id,
			thr->ux_affinity_task_basic_cap, thr->loading_type);
}

void (*sbe_init_smart_cap_config_hook)(int smart_cap_enable,
				int dy_frame_sample_cap, int uclamp_separation_delta,
				int skip_cancel_rescue_area_threshold,
				int skip_cancel_consecutive_jank_threshold,
				int skip_cancel_jank_rate_threshold,
				int skip_cancel_check_window,
				int optimize_cap_stability_threshold,
				const int *decay_weights);
EXPORT_SYMBOL(sbe_init_smart_cap_config_hook);

void (*sbe_loading_detect_init_config_hook)(struct sbe_loading_config *config,
					int scroll_cnt, int loading_threashold_l, int loading_threashold_m,
					int loading_threashold_h, int affinity_task, int affinity_task_min_cap,
					int frame_skip_aware_loading, int jank_threshold,
					int loading_type_stable_enable);
EXPORT_SYMBOL(sbe_loading_detect_init_config_hook);

int (*sbe_loading_detect_calculate_hook)(struct sbe_render_info *thr,
				  struct sbe_loading_config *config, struct sbe_loading_result *result);
EXPORT_SYMBOL(sbe_loading_detect_calculate_hook);

void (*sbe_smart_cap_init_enhance_config_hook)(struct sbe_enhance_config *config,
					int dy_max_enhance, int dy_frame_threshold, int affinity_task_mask);
EXPORT_SYMBOL(sbe_smart_cap_init_enhance_config_hook);

int (*sbe_smart_cap_calculate_dynamic_enhance_hook)(struct sbe_render_info *thr,
					struct sbe_enhance_config *config, struct sbe_enhance_result *result);
EXPORT_SYMBOL(sbe_smart_cap_calculate_dynamic_enhance_hook);

void (*sbe_smart_cap_on_scroll_start_hook)(struct sbe_render_info *thr);
EXPORT_SYMBOL(sbe_smart_cap_on_scroll_start_hook);

void (*sbe_smart_cap_on_scroll_end_hook)(struct ux_scroll_info *scroll_info,
				struct sbe_render_info *thr, int loading_type);
EXPORT_SYMBOL(sbe_smart_cap_on_scroll_end_hook);

void (*clear_render_perf_stats_hook)(struct sbe_render_info *render_info);
EXPORT_SYMBOL(clear_render_perf_stats_hook);

int sbe_calculate_scroll_info(struct sbe_render_info *thr)
{
	struct sbe_loading_config loading_config;
	struct sbe_loading_result loading_result;
	struct sbe_enhance_config enhance_config;
	struct sbe_enhance_result enhance_result;
	int result = -1;
	int scroll_count = 0;
	int ret = 0;

	if (!sbe_dy_rescue_enable || !thr || list_empty(&thr->scroll_list))
		return result;

	if (thr->target_time <= 0)
		return result;

	scroll_count = get_ux_list_length(&thr->scroll_list);

	if (thr->is_webfunctor) {
		thr->user_request_affinity_mask = 1;
	}

	if (sbe_loading_detect_init_config_hook)
		/* Initialize loading detection configuration */
		sbe_loading_detect_init_config_hook(&loading_config,
							scroll_cnt,
							sbe_loading_threashold_l,
							sbe_loading_threashold_m,
							sbe_loading_threashold_h,
							set_deplist_affinity ? sbe_affinity_task : 0,
							sbe_affinity_task_min_cap,
							sbe_frame_skip_aware_loading,
							sbe_jank_threshold,
							sbe_loading_type_stable_enable);

	/* Part 1: Calculate loading type */
	if (sbe_loading_detect_calculate_hook) {
		ret = sbe_loading_detect_calculate_hook(thr, &loading_config, &loading_result);
		if (ret == 0) {
			/* Apply loading-based policy */
			sbe_loading_detect_apply_policy(thr, &loading_result, &loading_config);
		} else if (ret == -EAGAIN) {
			/* Not enough scroll data yet */
			return result;
		}
	}

	/* Part 2: Calculate dynamic enhance if enabled and enough data */
	if (scroll_cnt > 0 && scroll_count < scroll_cnt) {
		/* Not enough scrolls to compute new rescue */
		result = (thr->sbe_dy_enhance_f > 0 && thr->dy_compute_rescue)
			? thr->sbe_dy_enhance_f : sbe_enhance_f;
		return result;
	}

	if (thr->dy_compute_rescue) {
		/* Initialize enhance calculation configuration */
		if (sbe_smart_cap_init_enhance_config_hook)
			sbe_smart_cap_init_enhance_config_hook(&enhance_config,
								sbe_dy_max_enhance,
								sbe_dy_frame_threshold,
								thr->affinity_task_mask);

		/* Calculate new enhance value */
		if (sbe_smart_cap_calculate_dynamic_enhance_hook) {
			ret = sbe_smart_cap_calculate_dynamic_enhance_hook(thr,
					&enhance_config, &enhance_result);

			/* Use last enhance if calculation failed */
			if (ret == 0)
				result = enhance_result.new_enhance;
			else
				result = (thr->sbe_dy_enhance_f > 0 && thr->dy_compute_rescue)
						? thr->sbe_dy_enhance_f : sbe_enhance_f;
		} else
			result = sbe_enhance_f;
	} else
		result = sbe_enhance_f;

	return result;
}

static inline void sbe_wf_invalidate_cache(struct sbe_render_info *thr)
{
	if (thr) {
		thr->wf_tid_cached = 0;
		thr->wf_cached_tid_num = 0;
		thr->wf_monitor_spid_num = 0;
		thr->wf_scroll_start_ts = 0;
		thr->wf_active_ratio_pct = 0;
		thr->wf_peak_hold_count = 0;
	}
}

/*
 * sbe_wf_ensure_tid_cache - Build or reuse tid cache for webfunctor threads.
 * Searches app_tgid for both threads (covers in-process mode),
 * then sandbox_tgid for CrRendererMain (covers multi-process mode).
 * Must hold sbe_tree_lock.
 */
static void sbe_wf_ensure_tid_cache(struct sbe_render_info *thr)
{
	int count = 0;
	int tid_arr_local[MAX_SBE_SPID_LOADING_SIZE];
	int found, i, j;
	/* sbe_split_task_name uses strsep which modifies the input string,
	 * so we must pass a writable copy, not a string literal.
	 */
	char name_buf[64];

	if (!thr || !thr->is_webfunctor)
		return;

	if (thr->wf_tid_cached && thr->wf_cached_tid_num > 0) {
		/* Rebuild if sandbox is known but not yet in cache.
		 * Expected: 2 tids (CrRendererMain + Chrome_InProcGp).
		 * If sandbox_tgid > 0 but only 1 tid cached, sandbox is missing.
		 */
		if (thr->wf_sandbox_tgid > 0
				&& thr->wf_sandbox_tgid != thr->tgid
				&& thr->wf_cached_tid_num < WF_MONITOR_THREAD_COUNT) {
			sbe_trace("[SBE_WF] cache stale: sandbox=%d tid_num=%d, rebuild",
					thr->wf_sandbox_tgid, thr->wf_cached_tid_num);
		} else {
			return;
		}
	}

	memset(thr->wf_cached_tid_arr, 0, sizeof(thr->wf_cached_tid_arr));

	/* Step 1: search in APP process
	 * In-process mode: finds both CrRendererMain + Chrome_InProcGp
	 * Multi-process mode: finds only Chrome_InProcGp
	 */
	strscpy(name_buf, WF_MONITOR_THREAD_NAMES, sizeof(name_buf));
	found = sbe_split_task_name(thr->tgid,
			name_buf,
			WF_MONITOR_THREAD_COUNT, tid_arr_local, __func__);

	for (i = 0; i < found && count < MAX_SBE_SPID_LOADING_SIZE; i++)
		thr->wf_cached_tid_arr[count++] = tid_arr_local[i];

	/* Step 2: search in sandbox process (multi-process mode only)
	 * wf_sandbox_tgid is populated by sbe_do_scrolling_status_change
	 * from the static sbe_wf_sandbox_tgid recorded by
	 * sbe_do_webview_notify_fpsgo_ctrl.
	 */
	if (thr->wf_sandbox_tgid > 0 && thr->wf_sandbox_tgid != thr->tgid) {
		strscpy(name_buf, WF_SANDBOX_THREAD_NAME, sizeof(name_buf));
		found = sbe_split_task_name(thr->wf_sandbox_tgid,
				name_buf,
				WF_SANDBOX_THREAD_COUNT, tid_arr_local, __func__);

		for (i = 0; i < found && count < MAX_SBE_SPID_LOADING_SIZE; i++) {
			int dup = 0;

			for (j = 0; j < count; j++) {
				if (thr->wf_cached_tid_arr[j] == tid_arr_local[i]) {
					dup = 1;
					break;
				}
			}
			if (!dup)
				thr->wf_cached_tid_arr[count++] = tid_arr_local[i];
		}
	}

	thr->wf_cached_tid_num = count;
	thr->wf_tid_cached = (count > 0) ? 1 : 0;

	sbe_trace("[SBE_WF] cache built: pid=%d tid_num=%d sandbox=%d",
			thr->pid, count, thr->wf_sandbox_tgid);
}

/*
 * sbe_wf_snapshot_runtime - Snapshot sum_exec_runtime using cached tids.
 * Must hold sbe_tree_lock.
 */
static void sbe_wf_snapshot_runtime(struct sbe_render_info *thr)
{
	int i;
	struct task_struct *tsk;

	if (!thr || !thr->is_webfunctor)
		return;

	sbe_wf_ensure_tid_cache(thr);

	if (thr->wf_cached_tid_num <= 0)
		return;

	for (i = 0; i < thr->wf_cached_tid_num; i++) {
		unsigned long long runtime = 0;

		rcu_read_lock();
		tsk = find_task_by_vpid(thr->wf_cached_tid_arr[i]);
		if (tsk) {
			get_task_struct(tsk);
			runtime = tsk->se.sum_exec_runtime;
			put_task_struct(tsk);
		}
		rcu_read_unlock();

		thr->wf_monitor_runtime_start[i] = runtime;
	}
	thr->wf_monitor_spid_num = thr->wf_cached_tid_num;
	thr->wf_scroll_start_ts = sbe_get_time();

	sbe_trace("[SBE_WF] snapshot: pid=%d num=%d ts=%llu",
			thr->pid, thr->wf_monitor_spid_num, thr->wf_scroll_start_ts);
}

/*
 * sbe_wf_evaluate_active_ratio - Calculate active ratio at scroll end.
 * ratio = sum(thread_runtime_delta) / scroll_duration * 100
 * Must hold sbe_tree_lock.
 */
static void sbe_wf_evaluate_active_ratio(struct sbe_render_info *thr)
{
	int i;
	unsigned long long total_delta = 0, scroll_dur, current_ts;
	int active_ratio_pct = 0;
	int cache_dirty = 0;

	if (!thr || thr->wf_monitor_spid_num <= 0
			|| thr->wf_monitor_spid_num > MAX_SBE_SPID_LOADING_SIZE)
		return;

	current_ts = sbe_get_time();
	if (current_ts <= thr->wf_scroll_start_ts)
		goto reset;

	scroll_dur = current_ts - thr->wf_scroll_start_ts;

	for (i = 0; i < thr->wf_monitor_spid_num; i++) {
		struct task_struct *tsk;
		unsigned long long cur_runtime = 0;
		unsigned long long delta;

		rcu_read_lock();
		tsk = find_task_by_vpid(thr->wf_cached_tid_arr[i]);
		if (tsk) {
			get_task_struct(tsk);
			cur_runtime = tsk->se.sum_exec_runtime;
			put_task_struct(tsk);
		} else {
			cache_dirty = 1;
		}
		rcu_read_unlock();

		delta = (cur_runtime > thr->wf_monitor_runtime_start[i]) ?
			cur_runtime - thr->wf_monitor_runtime_start[i] : 0;
		total_delta += delta;

		sbe_trace("[SBE_WF] tid=%d rt %llu->%llu delta=%llums",
				thr->wf_cached_tid_arr[i],
				thr->wf_monitor_runtime_start[i], cur_runtime,
				div_u64(delta, 1000000));
	}

	thr->wf_last_runtime_delta = total_delta;

	if (scroll_dur >= WF_MIN_SCROLL_DUR_NS) {
		active_ratio_pct = (int)div_u64(total_delta * 100, scroll_dur);
		thr->wf_active_ratio_pct = active_ratio_pct;

		sbe_trace("[SBE_WF] ratio=%d%% rt=%llu dur=%llu pid=%d",
				active_ratio_pct, total_delta, scroll_dur, thr->pid);
	} else
		sbe_trace("[SBE_WF] short scroll: rt=%llu dur=%llu pid=%d (keep prev ratio=%d)",
				total_delta, scroll_dur, thr->pid, thr->wf_active_ratio_pct);

reset:
	thr->wf_monitor_spid_num = 0;
	thr->wf_scroll_start_ts = 0;
	if (cache_dirty)
		sbe_wf_invalidate_cache(thr);
}

/* ---- End WebViewFunctor active ratio monitoring ---- */

void sbe_ux_scrolling_start(int type, unsigned long long start_ts, struct sbe_render_info *thr)
{

	if(!thr)
		return;

	/* Scroll Start Logic */
	enqueue_ux_scroll_info(type, start_ts, thr);

	thr->frame_sampling_cap = 0;
	thr->frame_sampling_interval = 0;

	if (sbe_init_smart_cap_config_hook)
		sbe_init_smart_cap_config_hook(sbe_smart_cap_enable,
			sbe_dy_frame_sample_cap,
			sbe_uclamp_separation_delta,
			sbe_skip_cancel_rescue_area_threshold,
			sbe_skip_cancel_consecutive_jank_threshold,
			sbe_skip_cancel_jank_rate_threshold,
			sbe_skip_cancel_check_window,
			sbe_optimize_cap_stability_threshold,
			sbe_decay_weights);

	/* Get frame_sampling_cap and frame_sampling_interval from smart_cap via hook.
	 * The hook writes back smart_cap->frame_sampling_cap and frame_sampling_interval
	 * into thr, so we can apply them here instead of inside ux_engine.
	 */
	if (sbe_smart_cap_on_scroll_start_hook)
		sbe_smart_cap_on_scroll_start_hook(thr);

	/* Clear smart_cap results when not allowed for this render_type */
	if (!thr->smart_cap_allowed) {
		thr->frame_sampling_cap = 0;
		thr->frame_sampling_interval = 0;
	}

	// enable cluster 1
	if (thr->affinity_task_mask) {
		//copy dep set new
		memset(thr->aff_dep_arr, 0, sizeof(int) * MAX_TASK_NUM);
		memcpy(thr->aff_dep_arr, thr->dep_arr, sizeof(int) * MAX_TASK_NUM);
	}
}
EXPORT_SYMBOL(sbe_ux_scrolling_start);

/**
 * sbe_ux_update_scroll_policy - Update scroll policy for smart_cap and power calculation
 * @thr: render info structure
 * @start: 1 for scroll start, 0 for scroll end
 *
 * This function handles smart_cap uclamp settings and core_ctl bypass power calculation
 * for both scroll start and scroll end scenarios.
 */
void sbe_ux_update_scroll_policy(struct sbe_render_info *thr, int start)
{
	if (!thr)
		return;

	if (start) {
		/* Apply low loading sample interval from dynamic node configuration */
		if (sbe_loading_sample_interval > 0 && thr->frame_sampling_interval > 0) {
			thr->frame_sampling_interval = sbe_loading_sample_interval;
			if (thr->frame_sampling_interval != SBE_MAX_SMAPLE_INTERVAL)
				thr->frame_sampling_cap = 0;
			sbe_trace("[SBE_SMART_CAP] scrolling_start: loading interval=%d pid=%d",
					thr->frame_sampling_interval, thr->pid);
		}

		/* Reset per-render DPT flags (handles continuous scroll without end) */
		thr->dpt_policy_enable = 0;
		thr->dpt_bypass_task_flag = 0;

		if (thr->render_type == (1 << SBE_HWUI)) {
			sbe_set_dpt_policy(thr, start);
			thr->dpt_policy_enable = 1;
			sbe_trace("[SBE] pid:%d, bufid:%llu, DPT enabled for pagetype %d",
				thr->pid, thr->buffer_id, thr->render_type);
		} else {
			sbe_trace("[SBE] pid:%d, bufid:%llu, pagetype = %d",
				thr->pid, thr->buffer_id, thr->render_type);
		}
		/* Enable core_ctl bypass power calculation for LOW loading scenarios */
		if (sbe_bypass_power_calc_enable && thr->loading_type == RENDER_LOADING_LOW) {
			core_ctl_bypass_power_calc(1);
			thr->bypass_power_calc_enabled = 1;
		} else
			thr->bypass_power_calc_enabled = 0;

		/* Snapshot WebViewFunctor critical thread runtime at scroll start.
		 * Cache rebuild is handled by sbe_wf_ensure_tid_cache when
		 * sandbox_tgid changes (detected via tid_num mismatch).
		 */
		if (thr->is_webfunctor)
			sbe_wf_snapshot_runtime(thr);

		sbe_systrace_c(thr->pid, thr->buffer_id, thr->wf_sandbox_tgid, "[ux]wf_tgid");
	} else {
		/* Evaluate WebViewFunctor active ratio at scroll end */
		if (thr->is_webfunctor && thr->wf_monitor_spid_num > 0)
			sbe_wf_evaluate_active_ratio(thr);

		sbe_systrace_c(thr->pid, thr->buffer_id, 0, "[ux]wf_tgid");

		/* Scroll End Logic */
		if (thr->smart_cap_uclamp_set) {
			sbe_unset_smart_cap_uclamp(thr);
			thr->smart_cap_uclamp_set = 0;
			thr->frame_sampling_cap = 0;
			thr->frame_sampling_interval = 0;
		}

		sbe_set_dpt_policy(thr, 0);
		thr->dpt_policy_enable = 0;
		thr->dpt_bypass_task_flag = 0;
		sbe_trace("[SBE] pid:%d, bufid:%llu, DPT disabled",
				thr->pid, thr->buffer_id);
		/* Disable core_ctl bypass power calculation only if it was enabled in scrolling_start */
		if (thr->bypass_power_calc_enabled) {
			core_ctl_bypass_power_calc(0);
			thr->bypass_power_calc_enabled = 0;
		}
	}

	sbe_trace("update scroll policy start=%d pid=%d cap=%d interval=%d uclamp_set=%d by_pr=%d",
			start, thr->pid, thr->frame_sampling_cap, thr->frame_sampling_interval,
			thr->smart_cap_uclamp_set, thr->bypass_power_calc_enabled);
}
EXPORT_SYMBOL(sbe_ux_update_scroll_policy);

int (*sbe_calculate_dy_enhance_hook)(struct sbe_render_info *thr);
EXPORT_SYMBOL(sbe_calculate_dy_enhance_hook);

/**
 * call after sbe_ux_update_scroll_policy
 */
void sbe_ux_scrolling_end(unsigned long long ts, struct sbe_render_info *thr)
{
	struct ux_scroll_info *scroll_info;

	if (!thr || !sbe_dy_rescue_enable)
		return;

	//reset rescue affnity if needed
	scroll_info = get_latest_ux_scroll_info(thr);

	if (scroll_info && thr->is_webfunctor)
		scroll_info->wf_runtime_delta = thr->wf_last_runtime_delta;
	thr->wf_last_runtime_delta = 0;

	thr->sbe_dy_enhance_f = sbe_calculate_scroll_info(thr);

	if (thr->is_webfunctor) {
		if (thr->wf_active_ratio_pct > WF_ACTIVE_RATIO_PEAK_THRESHOLD)
			thr->wf_peak_hold_count = WF_PEAK_HOLD_SCROLLS;
		else if (thr->wf_peak_hold_count > 0)
			thr->wf_peak_hold_count--;

		if (thr->wf_peak_hold_count > 0) {
			thr->loading_type = RENDER_LOADING_PEAK;
			thr->affinity_task_mask = SBE_PREFER_NONE;
			sbe_trace("[SBE_WF] PEAK: ratio=%d%% hold=%d pid=%d",
					thr->wf_active_ratio_pct,
					thr->wf_peak_hold_count, thr->pid);
		}
	} else if (thr->render_type & (1 << SBE_PAGE_WEBVIEW)) {
		/* WebView without WebFunctor: force MEDIUM */
		thr->loading_type = RENDER_LOADING_MEDIUM;
		sbe_trace("[SBE] non-WF webview: force MEDIUM pid=%d", thr->pid);
	}

	if (sbe_smart_cap_on_scroll_end_hook)
		sbe_smart_cap_on_scroll_end_hook(scroll_info, thr, thr->loading_type);

	/*
	 * Keep sbe_dy_enhance_f from sbe_calculate_scroll_info when
	 * dy_compute_rescue is enabled; clear it otherwise.
	 * The previous code unconditionally set it to 0 (via an uninitialized
	 * local variable), discarding the dynamically computed enhance value.
	 */
	if (!thr->dy_compute_rescue)
		thr->sbe_dy_enhance_f = 0;

	//store global info
	if (thr->sbe_dy_enhance_f > 0
			&& ((thr->pid != global_sbe_dy_enhance_max_pid
			&& thr->sbe_dy_enhance_f > global_sbe_dy_enhance)
			|| thr->pid == global_sbe_dy_enhance_max_pid))
		sbe_set_global_sbe_dy_enhance(thr->pid, thr->sbe_dy_enhance_f);
	sbe_systrace_c(thr->pid, thr->buffer_id, thr->sbe_dy_enhance_f, "[ux]sbe_dy_enhance_f");
	sbe_systrace_c(thr->pid, thr->buffer_id, 0, "[ux]sbe_dy_enhance_f");

	if (thr->loading_type > 0) {
		int current_loading = sbe_query_render_loading(thr->pid);
		/* Update if this PID has higher loading or is already recorded */
		if (thr->loading_type > current_loading || current_loading > 0)
			sbe_set_global_render_loading(thr->pid, thr->loading_type);
	}

}
EXPORT_SYMBOL(sbe_ux_scrolling_end);

static void release_scroll(struct ux_scroll_info *info)
{
	struct hwui_frame_info *frame, *tmpFrame;

	list_for_each_entry_safe(frame, tmpFrame, &info->frame_list, queue_list) {
		list_del(&frame->queue_list);
		kmem_cache_free(hwui_frame_info_cachep, frame);
	}

	list_del(&info->queue_list);
	vfree(info->score);
	kmem_cache_free(ux_scroll_info_cachep, info);
}

static void release_all_ux_info(struct sbe_render_info *thr)
{
	struct ux_scroll_info *pos, *tmp;

	// clear ux scroll infos for new activity
	sbe_trace("SBE_UX clear_ux %d", thr->pid);
	list_for_each_entry_safe(pos, tmp, &thr->scroll_list, queue_list) {
		release_scroll(pos);
	}
	// reset sbe dy enhance
	thr->sbe_dy_enhance_f = -1;
}

void clear_ux_info(struct sbe_render_info *thr)
{
	int i;

	//when activity pause, will call this function
	global_sbe_dy_enhance = 0;
	global_sbe_dy_enhance_max_pid = 0;
	/* Clear render loading record for this PID */
	sbe_set_global_render_loading(thr->pid, 0);
	global_ux_blc = 0;
	global_ux_max_pid = 0;
	thr->loading_type = 0;
	thr->is_webfunctor = 0;
	thr->wf_sandbox_tgid = 0;

	sbe_wf_invalidate_cache(thr);
	sbe_ux_update_scroll_policy(thr, 0);

	/* Clear DPT state */
	sbe_set_dpt_policy(thr, 0);
	thr->dpt_policy_enable = 0;
	thr->dpt_bypass_task_flag = 0;

	// reset all hwui_frame_info in tmp_hwui_frame_info_arr
	for (i = 0; i < HWUI_MAX_FRAME_SAME_TIME; i++) {
		if (thr->tmp_hwui_frame_info_arr[i])
			reset_hwui_frame_info(thr->tmp_hwui_frame_info_arr[i]);
	}

	release_all_ux_info(thr);

	/* Safety fallback: release WebView TopN boost on activity pause */
	sbe_wv_on_scroll_end(thr);
	/* Invalidate cache: Activity context changed, old predict is stale */
	if (thr->wv) {
		thr->wv->cache.valid = 0;
		thr->wv->cache.count = 0;
	}

	if (clear_render_perf_stats_hook)
		clear_render_perf_stats_hook(thr);
}

struct ux_scroll_info *get_latest_ux_scroll_info(struct sbe_render_info *thr)
{
	struct ux_scroll_info *result = NULL;

	if (!thr || list_empty(&thr->scroll_list))
		return result;

	// get latest scrolling worker
	return list_first_entry_or_null(&(thr->scroll_list), struct ux_scroll_info, queue_list);
}

void fpsgo_ai_boost(struct sbe_render_info *thr, int start, int boost, int frame_id)
{
	mutex_lock(&sbe_rescue_lock);
	if (start) {
		struct hwui_frame_info *frame =
			get_hwui_frame_info_by_frameid(thr, frame_id);

		if (frame == NULL) {
			sbe_trace("frame not found!\n");
			goto leave;
		} else if (frame->end_ts > frame->start_ts) {
			sbe_trace("frame is end :%llu\n", frame_id);
			goto leave;
		}

		ai_rescuing_frame_id = frame_id;

		thr->ai_boost = boost < 0 ?  0 : boost;
		thr->ai_boost = clamp(thr->ai_boost, 0, 100);
		thr->ai_boost_ctl = 1;

		sbe_set_per_task_cap(thr);
		sbe_systrace_c(thr->pid, thr->buffer_id, thr->ai_boost, "[ux]ai_boost");
	} else {
		if (thr->ai_boost_ctl == 0)
			goto leave;
		if (frame_id < ai_rescuing_frame_id)
			goto leave;
		ai_rescuing_frame_id = -1;
		thr->ai_boost_ctl = 0;
		thr->ai_boost = 0;

		sbe_set_per_task_cap(thr);
		sbe_systrace_c(thr->pid, thr->buffer_id, thr->ai_boost, "[ux]ai_boost");
	}
leave:
	mutex_unlock(&sbe_rescue_lock);
}

void sbe_notify_ai_do_boost(struct sbe_render_info *thr, int start,
							int rescue_type, int boost, int frame_id)
{
	if (!thr || !sbe_ai_ctrl_enabled)
		return;

	if (rescue_type == RESCUE_TYPE_AI_RESCUE) {
		fpsgo_ai_boost(thr, start, boost, frame_id);
		return;
	}

	if (!start)
		fpsgo_ai_boost(thr, 0, 0, frame_id);

}

int sbe_switch_ai_clear_boost_info(struct sbe_render_info *thr)
{
	if (!thr || !sbe_ai_ctrl_enabled)
		return 0;

	if (thr->ai_boost_ctl) {
		thr->sbe_enhance = 0;
		return 1;
	}

	return 0;
}

void sbe_do_rescue(struct sbe_render_info *thr, int start, int enhance,
		int rescue_type, unsigned long long rescue_target, unsigned long long frame_id)
{
	unsigned long long ts = 0;
	int sbe_dy_enhance = -1;

	if (!thr || !sbe_rescue_enable)	//thr must find the 5566 one.
		return;

	sbe_notify_ai_do_boost(thr, start, rescue_type, enhance, frame_id);

	mutex_lock(&sbe_rescue_lock);
	if (start) {
		if (start == SBE_RESUCE_MODE_UPDATE_RESCUE_STRENGTH) {
			sbe_enhance_f = enhance;
			goto leave;
		}

		thr->sbe_rescuing_frame_id = frame_id;

		//update sbe rescue enhance
		if (sbe_dy_max_enhance > 0 && ((rescue_type & RESCUE_TYPE_TRAVERSAL_HEAVY) != 0
				|| (rescue_type & RESCUE_TYPE_TRAVERSAL_OVER_VSYNC) != 0
				|| (rescue_type & RESCUE_TYPE_DRAW_FRAME) != 0))
			sbe_dy_enhance = sbe_enhance_f;
		else if (sbe_dy_max_enhance > 0 && ((rescue_type & RESCUE_TYPE_MAX_ENHANCE) != 0))
			sbe_dy_enhance = sbe_dy_max_enhance;
		else if (!sbe_dy_rescue_enable)
			sbe_dy_enhance = sbe_enhance_f;
		else if (thr->sbe_dy_enhance_f <= 0) {
			//dy_rescue is enable, try use global_sbe_dy_enhance
			if (global_sbe_dy_enhance > 0)
				sbe_dy_enhance = thr->sbe_dy_enhance_f = global_sbe_dy_enhance;
			else
				sbe_dy_enhance = sbe_enhance_f;
		} else
			sbe_dy_enhance = thr->sbe_dy_enhance_f;

		if (sbe_dy_rescue_enable && sbe_dy_max_enhance > 0
				&& (rescue_type & RESCUE_TYPE_ENABLE_MARGIN) != 0) {
			sbe_dy_enhance += sbe_dy_enhance_margin;
			sbe_dy_enhance = clamp(sbe_dy_enhance, 0, sbe_dy_max_enhance);
		}

		thr->sbe_enhance = enhance < 0 ?  sbe_dy_enhance : (enhance + sbe_dy_enhance);
		thr->sbe_enhance = clamp(thr->sbe_enhance, 0, 100);

		//if already rescuing, only second rescue can re-apply cap
		if (thr->sbe_rescue != 0) {
			if ((rescue_type & RESCUE_TYPE_SECOND_RESCUE) == 0)
				goto leave;
		} else {
			thr->sbe_rescue = 1;

			if (sbe_dy_rescue_enable) {
				struct ux_scroll_info *last_scroll = get_latest_ux_scroll_info(thr);

				if (last_scroll && !last_scroll->rescue_with_perf_mode)
					last_scroll->rescue_with_perf_mode = 0;

				if (last_scroll && last_scroll->rescue_with_perf_mode > 0) {
					sbe_set_affinity_on_scrolling(thr->tgid, SBE_PREFER_M);
					sbe_set_affinity_on_scrolling(thr->pid, SBE_PREFER_M);
				}
			}
		}

		if (sbe_switch_ai_clear_boost_info(thr))
			goto leave;

		/* Smart_cap mode: boost uclamp by sbe_enhance on top of frame_sampling_cap */
		if (thr->smart_cap_uclamp_set > 0)
			sbe_set_smart_cap_uclamp(thr, thr->sbe_enhance);
		else
			sbe_set_per_task_cap(thr);

		sbe_systrace_c(thr->pid, thr->buffer_id, thr->sbe_enhance, "[ux]sbe_rescue");
	} else {
		if (thr->sbe_rescue == 0)
			goto leave;
		if (frame_id < thr->sbe_rescuing_frame_id)
			goto leave;
		thr->sbe_rescuing_frame_id = -1;
		thr->sbe_rescue = 0;
		thr->sbe_enhance = 0;

		if (sbe_dy_rescue_enable ) {
			struct hwui_frame_info *frame = get_hwui_frame_info_by_frameid(thr, frame_id);
			struct ux_scroll_info *last_scroll = get_latest_ux_scroll_info(thr);
			//update rescue end time
			ts = sbe_get_time();
			update_hwui_frame_info(thr, frame, frame_id, 0, 0, 0, ts, 0);
			thr->rescue_start_time = 0;
			//frame->rescue_reason is update in doframe end
			if (last_scroll && last_scroll->rescue_with_perf_mode > 0) {
				sbe_set_affinity_on_scrolling(thr->tgid, SBE_PREFER_NONE);
				sbe_set_affinity_on_scrolling(thr->pid, SBE_PREFER_NONE);
			}
		}

		/* Restore state based on mode */
		if (thr->smart_cap_uclamp_set > 0) {
			/* Smart_cap mode: restore base frame_sampling_cap uclamp (no boost) */
			sbe_set_smart_cap_uclamp(thr, 0);
		} else {
			/* Traditional mode: restore per_task_cap */
			if (rescue_type == RESCUE_TYPE_TIME_OUT)
				__sbe_set_per_task_cap(thr, 0, 100);
			else
				sbe_set_per_task_cap(thr);
		}

		sbe_systrace_c(thr->pid, thr->buffer_id, 0, "[ux]rescue_type");
		sbe_systrace_c(thr->pid, thr->buffer_id, 0, "[ux]sbe_rescue");
	}
leave:
	mutex_unlock(&sbe_rescue_lock);
}

int get_ux_list_length(struct list_head *head)
{
	struct list_head *temp;
	int count = 0;

	list_for_each(temp, head) {
		count++;
	}
	return count;
}
EXPORT_SYMBOL(get_ux_list_length);

struct ux_scroll_info *search_ux_scroll_info(unsigned long long ts,
						 struct sbe_render_info *thr)
{
	struct ux_scroll_info *scr;

	list_for_each_entry (scr, &thr->scroll_list, queue_list) {
		if (scr->start_ts == ts)
			return scr;
	}
	return NULL;
}

void enqueue_ux_scroll_info(int type, unsigned long long start_ts, struct sbe_render_info *thr)
{
	int list_length;
	struct ux_scroll_info *new_node;
	struct ux_scroll_info *tmp;
	struct ux_scroll_info *first_node = NULL;

	if (!sbe_dy_rescue_enable)
		return;

	if (!thr)
		return;

	new_node = kmem_cache_alloc(ux_scroll_info_cachep, GFP_KERNEL);
	if (!new_node)
		return;

	if (new_node != NULL)
		memset(new_node, 0, sizeof(struct ux_scroll_info));

	new_node->score = vzalloc((RESCUE_MAX_MONITOR_DROP_ARR_SIZE) * sizeof(int));

	if (!new_node->score) {
		kmem_cache_free(ux_scroll_info_cachep, new_node);
		return;
	}

	if (new_node->score != NULL)
		memset(new_node->score, 0, (RESCUE_MAX_MONITOR_DROP_ARR_SIZE) * sizeof(int));

	INIT_LIST_HEAD(&new_node->frame_list);
	INIT_LIST_HEAD(&new_node->queue_list);
	new_node->start_ts = start_ts;
	new_node->type = type;

	list_length = get_ux_list_length(&thr->scroll_list);

	if (list_length >= scroll_cnt) {
		list_for_each_entry_reverse(tmp, &thr->scroll_list, queue_list) {
			first_node = tmp;
			break;
		}
		if (first_node != NULL)
			release_scroll(first_node);

	}
	list_add(&new_node->queue_list, &thr->scroll_list);

}

void update_hwui_frame_info(struct sbe_render_info *info,
		struct hwui_frame_info *frame, unsigned long long id,
		unsigned long long start_ts, unsigned long long end_ts,
		unsigned long long rsc_start_ts, unsigned long long rsc_end_ts,
		int rescue_reason)
{
	if (frame && frame->frameID == id) {
		// Update the fields for this frame.
		if (start_ts) {
			frame->start_ts = start_ts;
			frame->display_rate = info->target_fps;
			/* tgid_cpu_time_start is now set in sbe_receive_frame_start()
			 * using pre-sampled value from ioctl caller (main thread).
			 */
		}

		if (rsc_start_ts) {
			frame->rescue = true;
			frame->rsc_start_ts = rsc_start_ts;
		}
		if (rsc_end_ts && rsc_end_ts > frame->rsc_start_ts)
			frame->rsc_dur_ts = rsc_end_ts - frame->rsc_start_ts;
		if (rescue_reason)
			frame->rescue_reason = rescue_reason;
		if (end_ts) {
			frame->end_ts = end_ts;
			if (end_ts > frame->start_ts)
				frame->dur_ts = end_ts - frame->start_ts;
			else
				frame->dur_ts = 0;
			if (frame->dur_ts > info->target_time) {
				frame->overtime = true;
				frame->rescue_suc = false;
			} else {
				frame->overtime = false;
				if(frame->rescue)
					frame->rescue_suc = true;
			}
			if (frame->rescue && !frame->rsc_dur_ts
					&& end_ts > frame->rsc_start_ts)
				frame->rsc_dur_ts = end_ts - frame->rsc_start_ts;

		}
	}
}
EXPORT_SYMBOL(update_hwui_frame_info);

void reset_hwui_frame_info(struct hwui_frame_info *frame)
{
	if (frame) {
		/* Clear entire structure to zero */
		memset(frame, 0, sizeof(*frame));

		/* Set non-zero default values */
		frame->perf_idx = -1;
		frame->drop = -1;
		frame->cur_frame_step = -1;
		frame->frame_source = -1;
		frame->ownerId = -1;
		frame->pid = -1;
		frame->count_rescue = 1;
	}
}

struct hwui_frame_info *get_valid_hwui_frame_info_from_pool(struct sbe_render_info *info)
{
	struct hwui_frame_info *frame;

	if (!info)
		return NULL;

	if (info->hwui_arr_idx < 0
			|| info->hwui_arr_idx >= HWUI_MAX_FRAME_SAME_TIME)
		info->hwui_arr_idx = 0;

	frame = info->tmp_hwui_frame_info_arr[info->hwui_arr_idx];

	reset_hwui_frame_info(frame);

	info->hwui_arr_idx++;
	return frame;
}

struct hwui_frame_info *get_hwui_frame_info_by_frameid(
		struct sbe_render_info *info, unsigned long long frameid)
{
	if (!info)
		return NULL;

	for (size_t i = 0; i < HWUI_MAX_FRAME_SAME_TIME; i++) {
		struct hwui_frame_info *frame = info->tmp_hwui_frame_info_arr[i];

		if (frame && frameid == frame->frameID)
			return frame;
	}
	return NULL;
}
EXPORT_SYMBOL(get_hwui_frame_info_by_frameid);

struct hwui_frame_info *insert_hwui_frame_info_from_tmp(struct sbe_render_info *thr,
			struct hwui_frame_info *frame)
{
	struct hwui_frame_info *new_frame;
	struct ux_scroll_info *last = NULL;

	if (!thr  || list_empty(&thr->scroll_list) || !frame)
		return NULL;

	// add to the frame list.
	last = list_first_entry_or_null(&(thr->scroll_list), struct ux_scroll_info, queue_list);

	if (!last)
		return NULL;

	new_frame = kmem_cache_alloc(hwui_frame_info_cachep, GFP_KERNEL);
	if (!new_frame)
		return NULL;

	/* Copy entire structure content */
	memcpy(new_frame, frame, sizeof(*frame));

	/* Re-initialize the list head as it should not be copied */
	INIT_LIST_HEAD(&new_frame->queue_list);

	list_add_tail(&(new_frame->queue_list), &(last->frame_list));
	return new_frame;
}
EXPORT_SYMBOL(insert_hwui_frame_info_from_tmp);

void sbe_init_ux(struct sbe_render_info *thr)
{
	for (size_t i = 0; i < HWUI_MAX_FRAME_SAME_TIME; i++) {
		if (thr->tmp_hwui_frame_info_arr[i])
			continue;

		struct hwui_frame_info *frame = kmem_cache_alloc(hwui_frame_info_cachep, GFP_KERNEL);

		if (!frame)//allocate memory failed
			break;

		reset_hwui_frame_info(frame);
		INIT_LIST_HEAD(&frame->queue_list);
		thr->tmp_hwui_frame_info_arr[i] = frame;
	}
	thr->hwui_arr_idx = 0;
}

void sbe_del_ux(struct sbe_render_info *info)
{
	if (!info)
		return;

	sbe_reset_deplist_task_priority(info);

	if (sbe_dy_rescue_enable)
		release_all_ux_info(info);

	/* Safety fallback: release TopN boost + free memory on render_info destroy */
	sbe_wv_free(info);

	for (size_t i = 0; i < HWUI_MAX_FRAME_SAME_TIME; i++) {
		if (info->tmp_hwui_frame_info_arr[i])
			kmem_cache_free(hwui_frame_info_cachep, info->tmp_hwui_frame_info_arr[i]);
	}

	//reset sbe tag when render del
	sbe_systrace_c(info->pid, info->buffer_id, 2, "[ux]sbe_set_ctrl");
	list_del(&(info->scroll_list));

	//delete ux_frame_info
	sbe_ux_reset(info);
}

#if IS_ENABLED(CONFIG_ARM64)
int updata_smart_launch_capacity_tb(void)
{
#if IS_ENABLED(CONFIG_MTK_CPUFREQ_SUGOV_EXT)
	int i = 0;
	int big_clsuter_num = cluster_num -1;
	int big_cluster_cpu = capacity_info[big_clsuter_num].first_cpu_id;

	if ((cluster_num > 0) && capacity_info &&
		capacity_info[big_clsuter_num].capacity &&
		(nr_freq_opp_cnt > 0)) {
		for (i = 0; i < nr_freq_opp_cnt; i++) {
			capacity_info[big_clsuter_num].capacity[i]
			= pd_X2Y(big_cluster_cpu, i, OPP, CAP, true);
		}
	}
#endif
	return 0;
}

static inline int abs_f(int value)
{
	return value < 0 ? -value : value;
}

int findBestFitNumTabIdx(int *numbers, int size, int target)
{
	int idx = 0;
	int closest = 0;
	int min_diff = 0;
	int diff = 0;

	if (size == 0)
		return idx;

	closest = numbers[0];
	min_diff = abs_f(target - closest);

	for (int i = 0; i < size; ++i) {
		diff = abs_f(target - numbers[i]);
		if (diff < min_diff) {
			min_diff = diff;
			closest = numbers[i];
			idx = i;
		}
	}
	return idx;
}

int sbe_notify_smart_launch_algorithm(int feedback_time, int target_time,
			int pre_opp, int ration)
{
	int delta = 0;
	int gap_capacity = 0;
	int next_capacity = 0;
	int pre_capacity = 0;
	int min_cap = 0;
	int max_cap = 1024;
	int kp = 1;
	int big_cluster = cluster_num -1;
	int next_opp = pre_opp;

	if (target_time <= 0 || feedback_time <= 0
		|| pre_opp < 0 || ration < 0)
		return next_opp;

	if (capacity_info && big_cluster>= 0 &&
		capacity_info[big_cluster].capacity &&
		nr_freq_opp_cnt >= 1 &&
		pre_opp <= nr_freq_opp_cnt-1) {
		pre_capacity = capacity_info[big_cluster].capacity[pre_opp];
		next_capacity = pre_capacity;
		min_cap = capacity_info[big_cluster].capacity[nr_freq_opp_cnt -1];
		max_cap = capacity_info[big_cluster].capacity[0];
	} else {
		return next_opp;
	}

	delta = feedback_time - target_time;

	if (delta <= 0) {
		delta = abs(delta) << 10;
		kp = div64_u64(delta, target_time);
		gap_capacity = (kp * pre_capacity) >> 10;
		gap_capacity = gap_capacity * (100 - ration);
		gap_capacity = div64_u64(gap_capacity, 100);
		next_capacity = pre_capacity - gap_capacity;
	} else {
		delta = delta << 10;
		kp = div64_u64(delta, target_time);
		gap_capacity = (kp * pre_capacity) >> 10;
		gap_capacity = gap_capacity * (100 + ration);
		gap_capacity = div64_u64(gap_capacity, 100);
		next_capacity = pre_capacity + gap_capacity;
	}

	next_capacity = clamp(next_capacity, min_cap, max_cap);
	next_opp = findBestFitNumTabIdx(capacity_info[big_cluster].capacity,
				nr_freq_opp_cnt, next_capacity);
	return next_opp;
}

int init_smart_launch_capacity_tb(int cluster_num)
{
	struct cpufreq_policy *policy;
	int cluster = 0;
	int cpu;

	for_each_possible_cpu(cpu) {
		if (cluster_num <= 0 || cluster >= cluster_num)
			break;
		policy = cpufreq_cpu_get(cpu);
		if (!policy)
			break;

		capacity_info[cluster].first_cpu_id = cpumask_first(policy->related_cpus);
		capacity_info[cluster].num_opp =
		sbe_arch_nr_get_opp_cpu(capacity_info[cluster].first_cpu_id);
		capacity_info[cluster].capacity = kcalloc(nr_freq_opp_cnt,
					sizeof(unsigned int), GFP_KERNEL);

		cluster++;
		cpu = cpumask_last(policy->related_cpus);
		cpufreq_cpu_put(policy);
	}
	return 0;
}
#endif

void init_smart_launch_engine(void)
{
#if IS_ENABLED(CONFIG_ARM64)
	smart_launch_off_on = 0;
	if (smart_launch_off_on) {
		cluster_num  = sbe_arch_nr_clusters();
		if (cluster_num != SMART_LAUNCH_BOOST_SUPPORT_CLUSTER_NUM)
			return;
		nr_freq_opp_cnt = sbe_arch_nr_max_opp_cpu();
		capacity_info = kcalloc(cluster_num,
				sizeof(struct smart_launch_capacity_info), GFP_KERNEL);
		init_smart_launch_capacity_tb(cluster_num);
		updata_smart_launch_capacity_tb();
		sbe_notify_smart_launch_algorithm_fp =
		sbe_notify_smart_launch_algorithm;
	}
#endif
}

void destroy_smart_launch_capinfo(void)
{
#if IS_ENABLED(CONFIG_ARM64)
	int i = 0;

	if (smart_launch_off_on) {
		for (i = 0; i < cluster_num; i++) {
			if (capacity_info && capacity_info[i].capacity)
				kfree(capacity_info[i].capacity);
		}
		kfree(capacity_info);
	}
#endif
}

void fpsgo2sbe_hint_frameinfo(unsigned long cmd, struct render_frame_info *iter)
{
	struct task_info *tmp_dep_arr = NULL;
	int dep_num = 0;
	int sbe_tgid = atomic_read(&g_web_or_flutter_tgid);

	if (sbe_tgid <= 0 || iter->tgid != sbe_tgid)
		return;

	tmp_dep_arr = vzalloc(sizeof(struct task_info) * MAX_TASK_NUM);
	//get cur render dep
	if (tmp_dep_arr)
		dep_num = fpsgo_other2xgf_get_critical_tasks(iter->pid,
						MAX_TASK_NUM, tmp_dep_arr, 1, iter->buffer_id);

	if (dep_num > 0)
		sbe_notify_update_fpsgo_jerk_boost_info(iter->tgid, iter->pid,
				iter->blc, cmd,  iter->jerk_boost_flag, tmp_dep_arr);

	if (tmp_dep_arr)
		vfree(tmp_dep_arr);
}

void update_fpsgo_hint_param(int scrolling, int tgid)
{
	if (scrolling) {
		if (tgid > 0)
			atomic_set(&g_web_or_flutter_tgid, tgid);
	} else {
		//reset the tgid
		atomic_set(&g_web_or_flutter_tgid, 0);
		//clear vip!!

		sbe_get_tree_lock(__func__);
		for (size_t i = 0; i < FPSGO_MAX_TASK_NUM; i++) {
			struct task_info *dep_task = g_dep_arr_last;

			if (dep_task && dep_task[i].pid > 0) {
				if (sbe_wv_is_boosted_tid(NULL, dep_task[i].pid))
					continue;
				if (set_deplist_vip)
					unset_task_basic_vip(dep_task[i].pid);
			}
		}
		memset(g_dep_arr_last, 0, sizeof(struct task_info) * FPSGO_MAX_TASK_NUM);
		sbe_put_tree_lock(__func__);
	}
}

int sbe_get_fpsgo_info(int tgid, int pid, int blc,
		unsigned long mask, int jerk_boost_flag, struct task_info *dep_arr)
{
	if (tgid == atomic_read(&g_web_or_flutter_tgid)
			&& dep_arr) {
		sbe_get_tree_lock(__func__);
		for (size_t i = 0; i < FPSGO_MAX_TASK_NUM; i++) {
			struct task_info *dep_task = g_dep_arr_last;

			if (dep_task && dep_task[i].pid > 0) {
				if (sbe_wv_is_boosted_tid(NULL, dep_task[i].pid))
					continue;
				if (set_deplist_vip)
					unset_vip_ctrl_node(dep_task[i].pid, WORKER_VIP, 2);
			}
		}

		//copy once reset when scrolling end!!!!
		memset(g_dep_arr_last, 0, sizeof(struct task_info) * FPSGO_MAX_TASK_NUM);
		memcpy(g_dep_arr_last, dep_arr, sizeof(struct task_info) * FPSGO_MAX_TASK_NUM);

		for (size_t i = 0; i < FPSGO_MAX_TASK_NUM; i++) {
			struct task_info *dep_task = g_dep_arr_last;

			if (dep_task && dep_task[i].pid > 0) {
				if (sbe_wv_is_boosted_tid(NULL, dep_task[i].pid))
					continue;
				if (set_deplist_vip)
					set_vip_ctrl_node(dep_task[i].pid, WORKER_VIP, 12, 2);
			}
		}

		sbe_put_tree_lock(__func__);
	}
	return 0;
}
EXPORT_SYMBOL(sbe_get_fpsgo_info);

void __exit sbe_cpu_ctrl_exit(void)
{
	unregister_fpsgo_frame_info_callback(fpsgo2sbe_hint_frameinfo);
	destroy_smart_launch_capinfo();
	kmem_cache_destroy(frame_info_cachep);
	kmem_cache_destroy(ux_scroll_info_cachep);
	kmem_cache_destroy(hwui_frame_info_cachep);
}

int __init sbe_cpu_ctrl_init(void)
{
	sbe_rescue_enable = 1;
	init_smart_launch_engine();
	ux_general_policy = 0;
	ux_general_policy_type = 0;
	ux_general_policy_dpt_setwl = 0;
	sbe_enhance_f = 50;
	sbe_critical_basic_cap = 0;
	sbe_dy_max_enhance = 70;
	sbe_dy_enhance_margin = 15;
	sbe_dy_frame_threshold = 3;
	sbe_dy_rescue_enable = 1;
	scroll_cnt = 6;
	set_deplist_vip = 1;
	set_deplist_affinity = 1;
	set_deplist_ls = 1;
	gas_threshold = 10;
	gas_threshold_for_low_TLP = 10;
	gas_threshold_for_high_TLP = 5;
	sbe_runnable_util_est_disable = 1;
	sbe_extra_sub_en_deque_enable = 1;
	sbe_notify_fpsgo_vir_boost = 0;
	sbe_dpt_enable = 1;
	sbe_loading_threshold_el = 64;
	sbe_loading_threashold_l = SBE_FRAME_CAP_THREASHOLD_L;
	sbe_loading_threashold_m = SBE_FRAME_CAP_THREASHOLD;
	sbe_loading_threashold_h = SBE_FRAME_CAP_THREASHOLD_P;
	sbe_frame_skip_aware_loading = 1;
	sbe_jank_threshold = 4;
	sbe_loading_type_stable_enable = 1;
	sbe_affinity_task = SBE_PREFER_M;
	sbe_affinity_task_min_cap = SBE_DEFAULT_AFFINITY_TASK_MIN_CAP;
	sbe_affinity_task_low_threshold_cap = SBE_DEFAULT_AFFINITY_TASK_LOW_THRESHOLD_CAP;
	sbe_extra_sub_deque_margin_time = SBE_DEFAULT_DEUQUE_MARGIN_TIME_NS;
	sbe_dpt_status = 0;
	switch_dpt_version = 2;
	sbe_force_bypass_dpt = 0;
	sbe_ignore_vip_task_enable = 1;
	sbe_ignore_vip_task_status = 0;
	sbe_without_dpt_enable = 1;
	sbe_dy_frame_sample_cap = 0;
	sbe_loading_sample_interval = 0;
	sbe_work_thread_vip_level = 0;
	sbe_work_thread_switch_rt = 0;

	ai_rescuing_frame_id = -1;
	registered = 0;
	sbe_ai_ctrl_enabled = 0;
	sbe_uclamp_margin = 0;

	atomic_set(&g_web_or_flutter_tgid, 0);

	register_fpsgo_frame_info_callback(1 << GET_FPSGO_Q2Q_TIME,
			fpsgo2sbe_hint_frameinfo);

	frame_info_cachep = kmem_cache_create("ux_frame_info",
		sizeof(struct ux_frame_info), 0, SLAB_HWCACHE_ALIGN, NULL);
	ux_scroll_info_cachep = kmem_cache_create("ux_scroll_info",
		sizeof(struct ux_scroll_info), 0, SLAB_HWCACHE_ALIGN, NULL);
	hwui_frame_info_cachep = kmem_cache_create("hwui_frame_info",
		sizeof(struct hwui_frame_info), 0, SLAB_HWCACHE_ALIGN, NULL);
	if (!frame_info_cachep || !ux_scroll_info_cachep
		|| !hwui_frame_info_cachep)
		return -1;

	return 0;
}
