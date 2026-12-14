// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#include <linux/module.h>
#include <linux/slab.h>
#include <linux/kthread.h>
#include <sched/sched.h>
#if IS_ENABLED(CONFIG_MTK_GPU_SUPPORT)
#include "ged_kpi.h"
#endif
#include "mtk_drm_arr.h"
#include "fpsgo_frame_info.h"
#include "sbe_base.h"
#include "sbe_usedext.h"
#include "sbe_sysfs.h"
#include "ux_engine_ctrl.h"
#include "sbe_miniprogram.h"

#include "sbe_frame_rescue.h"
#include "sbe_cpu_ctrl.h"
#include "sched_knob_ctrl.h"

#include <linux/sched.h>
#include <uapi/linux/sched/types.h>
#include <linux/sched/cputime.h>
#include <linux/sched/task.h>
#include <linux/rcupdate.h>

#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
#include <eas/vip.h>
#endif

#define SBE_RESUCE_CHECK_VSYNC 9999

static int sbe_query_is_running;
static int sbe_recycle_idle_cnt;
static int sbe_recycle_active = 1;
static int condition_notifier_wq;
static int sbe_disable_runnable_est;
static struct task_struct *sbe_ktsk;
static struct hrtimer sbe_recycle_hrt;
static LIST_HEAD(head);
static DEFINE_MUTEX(notifier_wq_lock);
static DEFINE_MUTEX(sbe_recycle_lock);
static DECLARE_WAIT_QUEUE_HEAD(notifier_wq_queue);

/* UID management for buffer hint */
#define MAX_BUFFER_HINT_UIDS 20
/*
 * Use rwlock for buffer_hint_uids access optimization:
 * - Read path (sbe_notify_vsync): SF frequently checks UID in APP threads
 * - Write path (sbe_notify_buffer_hint_uid): 3~4 APPs occasionally register/unregister
 * rwlock allows multiple concurrent readers while writes are exclusive,
 * which is more efficient for this read-heavy workload.
 */
static DEFINE_RWLOCK(buffer_hint_uid_lock);
static __u32 buffer_hint_uids[MAX_BUFFER_HINT_UIDS];
static int buffer_hint_uid_count;
static int buffer_hint_uid_next_idx;  /* Next index for circular buffer insertion */

/* Game TGID management - lock-free array
 * Array size is 32, using round-robin when TGID not found
 * Format: high 30 bits = TGID, low 2 bits = state (0=disabled, 1=enabled)
 *
 * Lock-free design rationale:
 * - Each array element is u32, which is atomically read/written on all platforms
 * - We use READ_ONCE/WRITE_ONCE to prevent compiler optimizations and ensure
 *   single-copy atomicity (no torn reads/writes)
 * - The round-robin index uses atomic_t for safe concurrent increment
 * - Slight inconsistency (reading stale data) is acceptable for this use case
 *   since game status is advisory information, not critical for correctness
 */
#define GAME_TGID_RECORD_SIZE 32
#define GAME_TGID_MASK 0xFFFFFFFC
#define GAME_TGID_SHIFT 2
#define GAME_STATE_MASK 0x00000003
#define GAME_STATE_DISABLED 0
#define GAME_STATE_ENABLED 1
static u32 game_tgid_records[GAME_TGID_RECORD_SIZE];
static atomic_t game_tgid_record_idx = ATOMIC_INIT(0);

struct task_info g_dep_arr[FPSGO_MAX_TASK_NUM];

static int sbe_without_dpt_status;

/* WebViewFunctor sandbox detection:
 * sbe_scrolling_app_tgid: set in sbe_do_scrolling_status_change, used to compare
 * sbe_wf_sandbox_tgid: legacy single-value for sbe_cpu_ctrl.c (active ratio monitoring)
 * sbe_wf_sandbox_tgids[]: multi-sandbox array for sbe_wv.c TopN boost
 */
static int sbe_scrolling_app_tgid;
static int sbe_wf_sandbox_tgid;

static int sbe_wf_sandbox_tgids[SBE_WF_SANDBOX_MAX];
static int sbe_wf_sandbox_count;

void sbe_get_wf_sandbox_tgids(int *out_arr, int *out_count, int max)
{
	int i, n;

	n = sbe_wf_sandbox_count;
	if (n > max)
		n = max;
	for (i = 0; i < n; i++)
		out_arr[i] = sbe_wf_sandbox_tgids[i];
	*out_count = n;
}

/*
 * Directly include VIP Engine and Binder headers to access cross-module APIs.
 */
#include "vip_engine/vip_engine_main.h"
#include "vip_engine/vip_engine_binder.h"

struct scroll_policy_details_info {
	char thread_name[MAX_PROCESS_NAME_LEN];
	int final_pid_arr[FPSGO_MAX_RENDER_INFO_SIZE];
	int local_specific_tid_arr[FPSGO_MAX_RENDER_INFO_SIZE];
	unsigned long long final_bufID_arr[FPSGO_MAX_RENDER_INFO_SIZE];
	struct task_info local_specific_action_arr[FPSGO_MAX_RENDER_INFO_SIZE];
};

static int sbe_get_render_tid_by_render_name(int tgid, char *name,
	int *out_tid_arr, unsigned long long *out_bufID_arr,
	int *out_tid_num, int out_tid_max_num);

static void sbe_do_recycle(struct work_struct *work)
{
	int non_empty = 0;

	sbe_get_tree_lock(__func__);
	non_empty += !!sbe_check_info_status();
	non_empty += !!sbe_check_render_info_status();
	non_empty += !!sbe_check_spid_loading_status();
	sbe_forece_reset_fpsgo_critical_tasks();
	sbe_put_tree_lock(__func__);

	mutex_lock(&sbe_recycle_lock);
	sbe_recycle_idle_cnt++;
	if (sbe_recycle_idle_cnt >= MAX_SBE_RECYCLE_IDLE_CNT) {
		sbe_recycle_active = 0;
		sbe_force_reset_dpt_policy();
		goto out;
	}
	sbe_trace("[SBE] %s: non_empty: %d", __func__, non_empty);
	hrtimer_start(&sbe_recycle_hrt, ktime_set(0, NSEC_PER_SEC), HRTIMER_MODE_REL);

out:
	mutex_unlock(&sbe_recycle_lock);
}
static DECLARE_WORK(sbe_recycle_work, sbe_do_recycle);

static enum hrtimer_restart sbe_prepare_do_recycle(struct hrtimer *timer)
{
	schedule_work(&sbe_recycle_work);

	return HRTIMER_NORESTART;
}

static void sbe_check_restart_recycle_hrt(void)
{
	mutex_lock(&sbe_recycle_lock);
	if (sbe_recycle_idle_cnt) {
		sbe_recycle_idle_cnt = 0;
		if (!sbe_recycle_active) {
			sbe_recycle_active = 1;
			hrtimer_start(&sbe_recycle_hrt, ktime_set(0, NSEC_PER_SEC), HRTIMER_MODE_REL);
		}
	}
	mutex_unlock(&sbe_recycle_lock);
}

static void sbe_cancel_vsync_boost_timers(struct sbe_render_info *render_info, const char *reason)
{
	// must call with sbe_render_lock held
	if (!render_info)
		return;

	sbe_frame_rescue_cancel(render_info, 0);
	if (render_info->sbe_rescue && render_info->sbe_rescuing_frame_id > 0) {
		sbe_trace("[SBE] %s: STOP RESCUE for pid=%d vsyncId=%llu",
				reason, render_info->pid, render_info->sbe_rescuing_frame_id);
		sbe_do_rescue_timeout(render_info, 0, 0, RESCUE_TYPE_TIME_OUT,
				0, render_info->sbe_rescuing_frame_id);
	}

}

static void sbe_notifier_wq_cb_display_rate(int display_rate)
{
	sbe_set_display_rate(display_rate);
}

static void __sbe_receive_frame_start(struct sbe_render_info *f_render,
	unsigned long long frameID,
	unsigned long long frame_start_time,
	unsigned long long bufID)
{
	int i;

	sbe_systrace_c(f_render->pid, bufID, 1, "[ux]sbe_set_ctrl");

	for (i = 0; i < f_render->dep_num; i++)
		fpsgo_other2comp_set_no_boost_info(1, f_render->dep_arr[i], 1);

	sbe_do_frame_start(f_render, frameID, frame_start_time);
}

void _sbe_set_vip_with_scroll(struct sbe_render_info *thr)
{
	struct sbe_info *s_info = sbe_get_info(thr->tgid, 0);

	if (!s_info) {
		sbe_trace("%d: not find sbe_info ", __func__);
		return;
	}

	if (s_info->ux_scrolling)
		sbe_set_deplist_policy(thr, SBE_TASK_ENABLE);
}

int sbe_validate_time(unsigned long long start, unsigned long long end,
			unsigned long long t_dequeue_start, unsigned long long t_dequeue_end,
			unsigned long long t_enqueue_start, unsigned long long t_enqueue_end)
{

	// Check basic condition
	if (start >= end)
		return -1;

	// Check if all time points are between start and end
	if (t_dequeue_start <= start || t_dequeue_end >= end ||
		t_enqueue_start <= start || t_enqueue_end >= end) {
		return -1;
	}

	// Verify chronological order
	if (t_dequeue_start >= t_dequeue_end ||
		t_dequeue_end >= t_enqueue_start ||
		t_enqueue_start >= t_enqueue_end) {
		return -1;
	}

	// All conditions satisfied
	return 0;
}

void sbe_receive_webfunctor(int pid, unsigned long long identifier)
{
	struct sbe_render_info *f_render;

	sbe_get_tree_lock(__func__);
	f_render = sbe_get_render_info(pid, identifier, 0);
	if (!f_render) {
		sbe_put_tree_lock(__func__);
		return;
	}

	f_render->is_webfunctor = 1;
	sbe_trace("[SBE_WF] webfunctor: pid=%d bufid=%llu",
				f_render->pid, f_render->buffer_id);
	sbe_put_tree_lock(__func__);
}

int sbe_validate_dequeue_time_span(unsigned long long t_dequeue_start,
				unsigned long long t_dequeue_end)
{
	unsigned long long t_dequeue_time = t_dequeue_end - t_dequeue_start;
	unsigned long long dequeue_margin_time = get_sbe_extra_sub_deque_margin_time();

	if (t_dequeue_time >= dequeue_margin_time)
		return 0;

	return -1;
}

static void __sbe_receive_frame_end(struct sbe_render_info *f_render,
	unsigned long long frame_start_time,
	unsigned long long frame_end_time,
	unsigned long long frameid,
	unsigned long long bufID, int is_fling)
{
	int i, j;
	int dep_idx = 0;
	int pid_in_workthread = 0;
	unsigned long long local_ema = 0, local_raw = 0;
	unsigned long long enq_running_time = 0;
	struct task_info *tmp_dep_arr = NULL;
	struct render_frame_info *fpsgo_render_info = NULL;
	int find_match_render = 0;
	int render_num = 0;
	int sample_interval = 0;
	unsigned long long t_dequeue_start = 0;
	unsigned long long t_dequeue_end   = 0;
	unsigned long long t_enqueue_start = 0;
	unsigned long long t_enqueue_end   = 0;

	if (get_sbe_extra_sub_en_deque_enable()) {
		fpsgo_render_info = vzalloc(sizeof(struct render_frame_info) * FPSGO_MAX_RENDER_INFO_SIZE);
		if (!fpsgo_render_info) {
			fpsgo_other2xgf_calculate_dep(f_render->pid, f_render->buffer_id,
				&local_raw, &local_ema, &enq_running_time,
				frame_start_time, frame_end_time,
				0, 0, 0, 0, 0);
			sbe_trace("[SBE]: failed to allocate memory for fpsgo_render_info");
		} else {
			render_num = get_fpsgo_frame_info(FPSGO_MAX_RENDER_INFO_SIZE, 1 << GET_FPSGO_QDQ_TS,
						0, -1, fpsgo_render_info);
			sbe_trace("[SBE]: get f_render_info: %d", render_num);
			for (i = 0; i < render_num; i++) {
				if (fpsgo_render_info[i].pid == f_render->pid) {
					t_dequeue_start = fpsgo_render_info[i].t_dequeue_start;
					t_dequeue_end   = fpsgo_render_info[i].t_dequeue_end;
					t_enqueue_start = fpsgo_render_info[i].t_enqueue_start;
					t_enqueue_end   = fpsgo_render_info[i].t_enqueue_end;
					find_match_render = 1;
					break;
				}
			}
			vfree(fpsgo_render_info);
		}

		if (find_match_render
			&& !sbe_validate_time(frame_start_time, frame_end_time, t_dequeue_start,
			t_dequeue_end, t_enqueue_start, t_enqueue_end)
			&& !sbe_validate_dequeue_time_span(t_dequeue_start, t_dequeue_end)) {
			fpsgo_other2xgf_calculate_dep(f_render->pid, f_render->buffer_id,
				&local_raw, &local_ema, &enq_running_time,
				frame_start_time, frame_end_time,
				t_dequeue_start, t_dequeue_end,
				t_enqueue_start, t_enqueue_end, 0);
			sbe_trace("[SBE]:id:%llu,f_s:%llu,f_e:%llu,t_dq_s:%llu,t_dq_e:%llu,t_eq_s:%llu,t_eq_e:%llu\n",
			frameid, frame_start_time, frame_end_time, t_dequeue_start,
			t_dequeue_end, t_enqueue_start, t_enqueue_end);
		} else {
			fpsgo_other2xgf_calculate_dep(f_render->pid, f_render->buffer_id,
				&local_raw, &local_ema, &enq_running_time,
				frame_start_time, frame_end_time,
				0, 0, 0, 0, 0);
		}
	} else
		fpsgo_other2xgf_calculate_dep(f_render->pid, f_render->buffer_id,
			&local_raw, &local_ema, &enq_running_time,
			frame_start_time, frame_end_time,
			0, 0, 0, 0, 0);

	f_render->raw_running_time = local_raw;
	f_render->ema_running_time = local_ema;
	sbe_systrace_c(f_render->pid, bufID, (int)local_raw, "[ux]raw_t_cpu");
	sbe_systrace_c(f_render->pid, bufID, (int)local_ema, "[ux]t_cpu");

	f_render->target_fps = sbe_get_display_rate();
	f_render->target_time = div_u64(NSEC_PER_SEC, sbe_get_display_rate());

	sample_interval = f_render->frame_sampling_interval;
	if (sample_interval > 0 && is_fling)
		f_render->target_time = f_render->target_time * sample_interval;

	sbe_do_frame_end(f_render, frameid, frame_start_time, frame_end_time);
	// notify GPU target fps
	ged_kpi_set_target_FPS_margin(f_render->buffer_id, f_render->target_fps,
		0, 0, f_render->ema_running_time);
	sbe_systrace_c(f_render->pid, bufID, 0, "[ux]sbe_set_ctrl");

	for (i = 0; i < f_render->dep_num; i++) {
		/* Don't clear no_boost for TopN-managed tids */
		if (sbe_wv_is_boosted_tid(NULL, f_render->dep_arr[i]))
			continue;
		fpsgo_other2comp_set_no_boost_info(1, f_render->dep_arr[i], 0);
	}

	memset(f_render->dep_arr, 0, MAX_TASK_NUM * sizeof(int));
	tmp_dep_arr = vzalloc(sizeof(struct task_info) * MAX_TASK_NUM);
	if (tmp_dep_arr) {
		f_render->dep_num = fpsgo_other2xgf_get_critical_tasks(f_render->pid,
			MAX_TASK_NUM, tmp_dep_arr, 1, f_render->buffer_id);
		if (f_render->dep_num > 0 && f_render->dep_num <= MAX_TASK_NUM) {
			for (i = 0; i < f_render->dep_num; i++) {
				pid_in_workthread = 0;
				for (j = 0; j < SBE_MAX_WORKTHREAD_CNT; j++) {
					if (f_render->workthread_tid[j] > 0 &&
					    f_render->workthread_tid[j] == tmp_dep_arr[i].pid) {
						pid_in_workthread = 1;
						break;
					}
				}
				if (!pid_in_workthread &&
			    !sbe_wv_is_boosted_tid(NULL, tmp_dep_arr[i].pid))
					f_render->dep_arr[dep_idx++] = tmp_dep_arr[i].pid;
			}
			f_render->dep_num = dep_idx;
		} else
			f_render->dep_num = 0;
		vfree(tmp_dep_arr);
	} else {
		sbe_systrace_c(f_render->pid, bufID, frameid, "[ux]get_dep_malloc_fail");
		sbe_systrace_c(f_render->pid, bufID, 0, "[ux]get_dep_malloc_fail");
	}
	//frame_end blc must be 0, set sbe enhance to new dep
	sbe_set_per_task_cap(f_render);
	_sbe_set_vip_with_scroll(f_render);
}

static void sbe_receive_frame_err(int pid,
	unsigned long long frameID,
	unsigned long long time,
	unsigned long long identifier, long long frame_flags)
{
	struct sbe_render_info *f_render;
	struct ux_frame_info *frame_info;
	int ux_frame_cnt = 0;
	int i;
	unsigned long long frame_id_to_use = frameID;
	int sample_interval;

	sbe_get_tree_lock(__func__);

	f_render = sbe_get_render_info(pid, identifier, 0);
	if (!f_render) {
		sbe_put_tree_lock(__func__);
		return;
	}

	/* Notify frame rescue module about frame error */
	sbe_frame_rescue_on_frame_err(f_render, frameID, time, frame_flags);

	sample_interval = f_render->frame_sampling_interval;

	if (sample_interval > 0) {
		// Always use the current fake ID in case of error
		frame_id_to_use = f_render->fake_frame_id;
		// Reset sample count immediately on error
		f_render->start_sample_count = 0;
		f_render->end_sample_count = 0;
		sbe_trace("[SBE] frame_err: pid=%d orig_id=%llu using_fake_id=%llu, sample_count %d",
				pid, frameID, frame_id_to_use, f_render->start_sample_count);
	}

	f_render->latest_use_ts = time; // for recycle only.

	// Cancel vsync boost timers when frame_err occurs
	if (frameID >= (f_render->frame_boost ? f_render->frame_boost->last_vsync_id : 0))//already goto next frame
		sbe_cancel_vsync_boost_timers(f_render, "frame_err");

	mutex_lock(&f_render->ux_mlock);
	frame_info = sbe_search_and_add_frame_info(f_render, frame_id_to_use, time, 0);
	if (!frame_info) {
		sbe_systrace_c(pid, identifier, frame_id_to_use, "[ux]start_not_found");
		sbe_systrace_c(pid, identifier, 0, "[ux]start_not_found");
	} else
		sbe_delete_frame_info(f_render, frame_info);
	ux_frame_cnt = sbe_count_frame_info(f_render, 1);
	if (ux_frame_cnt == 0)
		sbe_systrace_c(f_render->pid, identifier, 0, "[ux]sbe_set_ctrl");

	// Always execute frame_err regardless of sampling interval
	sbe_do_frame_err(f_render, ux_frame_cnt, frame_id_to_use, time);
	sbe_systrace_c(pid, identifier, ux_frame_cnt, "[ux]ux_frame_cnt");
	mutex_unlock(&f_render->ux_mlock);

	for (i = 0; i < f_render->dep_num; i++) {
		if (sbe_wv_is_boosted_tid(NULL, f_render->dep_arr[i]))
			continue;
		fpsgo_other2comp_set_no_boost_info(1, f_render->dep_arr[i], 0);
	}

	sbe_put_tree_lock(__func__);
}

static void sbe_receive_frame_start(int pid,
	unsigned long long frameID,
	unsigned long long frame_start_time,
	unsigned long long identifier, long long frame_flags,
	unsigned long long caller_cpu_runtime)
{
	struct sbe_render_info *f_render;
	struct ux_frame_info *frame_info;
	int ux_frame_cnt = 0;
	unsigned long long frame_id_to_use = frameID;
	int frame_skip = 0;
	int sample_interval;
	int is_input_frame = 0;

	sbe_get_tree_lock(__func__);

	// prepare render info
	f_render = sbe_get_render_info(pid, identifier, 1);
	if (!f_render) {
		sbe_put_tree_lock(__func__);
		return;
	}

	/* Notify frame rescue module about frame start */
	sbe_frame_rescue_on_frame_start(f_render, frameID, frame_start_time, frame_flags);

	/* Record tgid (main thread) CPU time using pre-sampled value from ioctl caller.
	 * When called from DOFRAME_START, caller_cpu_runtime is the main thread's
	 * sum_exec_runtime sampled at ioctl entry. When called from other paths
	 * (drawframe_start new_frame, dispatchframe_start), it's 0 and we skip.
	 */
	if (caller_cpu_runtime > 0 && f_render->tgid != f_render->pid) {
		struct hwui_frame_info *frame;

		frame = get_hwui_frame_info_by_frameid(f_render, frameID);
		if (frame)
			frame->tgid_cpu_time_start = caller_cpu_runtime;
	}

	/* Check if this is an input frame - input frames should not be skipped */
	is_input_frame = ((frame_flags & FRAME_MASK) >> 16 & FRAME_STATUS_INPUT) != 0;

	sample_interval = f_render->frame_sampling_interval;

	if (sample_interval > 0 && !is_input_frame) {
		frame_skip = 1;
		// Update sample count
		f_render->start_sample_count++;

		// Check if this is first frame in interval
		if (f_render->start_sample_count == 1) {
			// Generate new fake ID only for first frame
			f_render->fake_frame_id = frameID;
			frame_id_to_use = f_render->fake_frame_id;
			//checking use smart cap or fpsgo sample
			frame_skip = 0;
			if (f_render->frame_sampling_cap > 0 && !f_render->smart_cap_uclamp_set
					&& f_render->smart_cap_allowed) {
				f_render->smart_cap_uclamp_set = 1;  /* Mark that uclamp has been set */
				sbe_set_smart_cap_uclamp(f_render, 0);
				sbe_trace("[SBE_SMART_CAP] scrolling_start: apply cap=%d interval=%d pid=%d",
						f_render->frame_sampling_cap, f_render->frame_sampling_interval,
						f_render->pid);
			}
			// Only log sampling info for first frame
		} else if (f_render->start_sample_count > sample_interval) {
			// overlap frame, there is a frame start, but last still not end
			// record frame id for next fake id, and update to real frame id
			frame_skip = 0;
			f_render->sameple_overlap_frame_id = frameID;
			frame_id_to_use = frameID;
		}

		sbe_trace("[SBE] frame_start: pid=%d skip=%d orig_id=%llu fake_id=%llu sample_count=%d",
				pid, frame_skip, frameID, frame_id_to_use, f_render->start_sample_count);
	} else if (is_input_frame) {
		f_render->end_sample_count = 0;
		f_render->start_sample_count = 0;
		frame_skip = 0;
	}

	// update recycle counter
	f_render->latest_use_ts = frame_start_time; // for recycle only

	if (frame_skip) {
		sbe_put_tree_lock(__func__);
		return;
	}

	// fill the frame info
	f_render->buffer_id = identifier;	        // UX: using a magic number 5566
	f_render->t_last_start = frame_start_time;
	f_render->dep_self_ctrl = 1;

	mutex_lock(&f_render->ux_mlock);
	frame_info = sbe_search_and_add_frame_info(f_render, frame_id_to_use, frame_start_time, 1);
	if (!frame_info) {
		sbe_systrace_c(pid, identifier, frame_id_to_use, "[ux]start_malloc_fail");
		sbe_systrace_c(pid, identifier, 0, "[ux]start_malloc_fail");
	}
	ux_frame_cnt = sbe_count_frame_info(f_render, 2);
	sbe_systrace_c(pid, identifier, ux_frame_cnt, "[ux]ux_frame_cnt");
	mutex_unlock(&f_render->ux_mlock);

	// if not overlap, call frame start.
	if (ux_frame_cnt == 1)
		__sbe_receive_frame_start(f_render, frame_id_to_use, frame_start_time, identifier);

	sbe_put_tree_lock(__func__);

	// TODO : need to notify EAS ?
	// fpsgo_com_notify_fpsgo_is_boost(1);
}

static void sbe_receive_drawframe_start(int pid,
	unsigned long long frameID,
	unsigned long long ts,
	unsigned long long identifier, long long frame_flags,
	unsigned long long caller_cpu_runtime)
{
	struct sbe_render_info *f_render;
	int new_frame;

	sbe_get_tree_lock(__func__);

	// prepare frame info.
	f_render = sbe_get_render_info(pid, identifier, 0);
	if (!f_render) {
		sbe_put_tree_lock(__func__);
		return;
	}

	/* Notify frame rescue module about draw frame start */
	new_frame = sbe_frame_rescue_on_drawframe_start(f_render, frameID, ts, frame_flags);
	// Record render thread CPU time regardless of new_frame.
	{
		struct hwui_frame_info *frame;

		frame = get_hwui_frame_info_by_frameid(f_render, frameID);
		if (frame) {
			frame->render_cpu_time_start = caller_cpu_runtime;
			frame->draw_frame_start_ts = ts;
		}
	}

	sbe_put_tree_lock(__func__);

	if (new_frame)
		sbe_receive_frame_start(pid, frameID, ts, identifier, frame_flags, 0);

}

void (*sbe_smart_cap_on_frame_end_hook)(struct sbe_render_info *f_render,
				unsigned long long frame_id, int frame_skip,
				unsigned long long frame_end_time,
				unsigned long long frame_dur);
EXPORT_SYMBOL(sbe_smart_cap_on_frame_end_hook);

/**
 * sbe_calculate_frame_running_dur - Calculate actual CPU running duration for a frame
 * @f_render: Render thread info
 * @frame_info: Frame info structure to update
 * @max_dur: Upper bound for the calculated running duration (e.g. 500 * target_time)
 *
 * Calculates the actual CPU running time for the render thread (pid + tgid),
 * excluding all sleep/wait time. The result is stored in frame_info->dur_running_ts.
 *
 * If CPU runtime tracking data is available (render_cpu_time_start > 0 and
 * valid start/end timestamps), uses sum_exec_runtime delta to get true CPU time.
 * Otherwise, falls back to wall-clock duration minus queue/dequeue time.
 *
 * Context: May sleep (uses rcu_read_lock). Must not hold spinlocks.
 */
static void sbe_calculate_frame_running_dur(struct sbe_render_info *f_render,
					struct hwui_frame_info *frame_info,
					unsigned long long max_dur,
					unsigned long long caller_cpu_runtime)
{
	unsigned long long real_frame_dur;

	if (!f_render || !frame_info)
		return;

	/* Use dur_ts if available, otherwise fall back to wall-clock frame_dur */
	real_frame_dur = frame_info->dur_ts;

	/* Calculate actual CPU running time of render pid (tgid & pid)
	 * Note: We use sum_exec_runtime which only counts actual CPU time,
	 * so we don't need to subtract queue/dequeue time anymore.
	 * The CPU runtime naturally excludes all waiting time.
	 */
	if (frame_info->render_cpu_time_start > 0
			&& frame_info->start_ts > 0 && frame_info->end_ts > 0) {
		unsigned long long render_cpu_time_end = caller_cpu_runtime;
		unsigned long long tgid_cpu_time_end = 0;
		unsigned long long render_cpu_run_time = 0;
		unsigned long long tgid_cpu_run_time = 0;
		unsigned long long cpu_run_time = 0;
		unsigned long long sleep_time = 0;
		unsigned long long exclude_time = 0;

		tgid_cpu_time_end = frame_info->tgid_cpu_time_end;

		/* Calculate CPU running time for render pid */
		if (render_cpu_time_end > frame_info->render_cpu_time_start)
			render_cpu_run_time = render_cpu_time_end - frame_info->render_cpu_time_start;

		/* Calculate CPU running time for tgid (main thread) */
		if (tgid_cpu_time_end > frame_info->tgid_cpu_time_start)
			tgid_cpu_run_time = tgid_cpu_time_end - frame_info->tgid_cpu_time_start;

		/* Total CPU running time = render pid + tgid */
		cpu_run_time = render_cpu_run_time + tgid_cpu_run_time;

		/* Use actual CPU running time as the real frame duration
		 * This represents the true computational cost, excluding all sleep/wait time
		 */
		if (cpu_run_time > 0) {
			unsigned long long orig_dur = real_frame_dur;
			unsigned long long qd_dur = 0ULL;

			/* Calculate sleep/wait time for logging */
			if (real_frame_dur > cpu_run_time)
				sleep_time = real_frame_dur - cpu_run_time;

			if (frame_info->queue_dur_ts > 0 && frame_info->dequeue_dur_ts > 0)
				qd_dur = frame_info->dequeue_dur_ts + frame_info->queue_dur_ts;

			// Calculate exclude time for overlap part
			if (frame_info->do_frame_end_ts > 0 && frame_info->draw_frame_start_ts > 0
					&& frame_info->do_frame_end_ts > frame_info->draw_frame_start_ts)
				exclude_time =
					(frame_info->do_frame_end_ts - frame_info->draw_frame_start_ts) >> 1;

			/* Update real_frame_dur to actual CPU running time */
			if (cpu_run_time > exclude_time)
				real_frame_dur = cpu_run_time - exclude_time;
			else
				real_frame_dur = cpu_run_time;

			if (frame_info->end_buffer_count <= 3
					&& qd_dur > 0 && sleep_time > qd_dur + 500000ULL)//0.5ms buffer
				real_frame_dur += (sleep_time - qd_dur);

			if (frame_info->running_rescue_dur > 0)
				real_frame_dur += frame_info->running_rescue_dur;

			sbe_trace("[SBE] pid=%d f=%llu cpu=%llu(r=%llu t=%llu) wait=%llu orig=%llu",
				f_render->pid, frame_info->frameID, cpu_run_time,
				render_cpu_run_time, tgid_cpu_run_time, sleep_time, orig_dur);
			sbe_trace("[SBE] pid=%d f=%llu qd=%llu end_buffer=%d real=%llu exclude=%llu",
				f_render->pid, frame_info->frameID,
				qd_dur, frame_info->end_buffer_count, real_frame_dur, exclude_time);
		}
	} else {
		unsigned long long qd_dur = 0ULL;

		if (frame_info->queue_dur_ts > 0 && frame_info->dequeue_dur_ts > 0)
			qd_dur = frame_info->dequeue_dur_ts + frame_info->queue_dur_ts;

		if (real_frame_dur > qd_dur)
			real_frame_dur = real_frame_dur - qd_dur;
	}

	if (max_dur == 0)
		real_frame_dur = 0;
	else if (real_frame_dur > max_dur)
		real_frame_dur = max_dur;

	frame_info->dur_running_ts = real_frame_dur;
}

static void sbe_receive_frame_end(int pid,
	unsigned long long frameID,
	unsigned long long frame_end_time,
	unsigned long long identifier, long long frame_flags,
	unsigned long long caller_cpu_runtime)
{
	struct sbe_render_info *f_render;
	struct ux_frame_info *frame_info;
	struct hwui_frame_info *hwui_info;
	unsigned long long frame_start_time = 0;
	int ux_frame_cnt = 0;
	unsigned long long frame_id_to_use = frameID;
	int frame_skip = 0;
	int sample_interval;
	int is_input = 0;
	int is_fling = 0;

	sbe_get_tree_lock(__func__);

	// prepare frame info.
	f_render = sbe_get_render_info(pid, identifier, 0);
	if (!f_render) {
		sbe_put_tree_lock(__func__);
		return;
	}

	/* Notify frame rescue module about frame end */
	sbe_frame_rescue_on_frame_end(f_render, frameID, frame_end_time, frame_flags);
	hwui_info = get_hwui_frame_info_by_frameid(f_render, frameID);
	if (hwui_info) {
		is_input = (hwui_info->frame_status & FRAME_STATUS_INPUT) != 0;
		is_fling = (hwui_info->frame_status & FRAME_STATUS_FLING) != 0;
	}

	sample_interval = f_render->frame_sampling_interval;

	if (sample_interval > 0 && !is_input) {
		// Always use the current fake ID for all frames in interval
		frame_id_to_use = f_render->fake_frame_id;

		f_render->end_sample_count++;
		// Reset sample count when interval is complete
		if (f_render->end_sample_count >= sample_interval
				|| !f_render->scroll_status) {// if not scrolling
			f_render->end_sample_count = 0;
			f_render->start_sample_count = 0;
			frame_skip = 0;
		} else
			frame_skip = 1;
		sbe_trace("[SBE] frame_end: pid=%d orig_id=%llu skip=%d fake_id=%llu esample_count=%d",
				pid, frameID, frame_skip, frame_id_to_use, f_render->end_sample_count);
	} else if (is_input) {
		f_render->end_sample_count = 0;
		f_render->start_sample_count = 0;
		frame_skip = 0;
	}

	// update recycle counter
	f_render->latest_use_ts = frame_end_time; // for recycle only.

	/* Calculate frame CPU running duration before calling smart cap hook */
	if (hwui_info && hwui_info->dur_ts > 0) {
		unsigned long long max_dur = 500000000ULL;

		sbe_calculate_frame_running_dur(f_render, hwui_info, max_dur,
				caller_cpu_runtime);

		/* Accumulate frame statistics */
		if (is_input)
			f_render->input_frame_count++;
		if (is_fling)
			f_render->fling_frame_count++;

		/* Print frame_status in text format */
		sbe_trace("[SBE] frame_end: pid=%d frameID=%llu frame_status=0x%x (%s%s%s)",
				pid, frameID, hwui_info->frame_status,
				is_fling ? "FLING" : "",
				(is_fling && is_input) ? "|" : "",
				is_input ? "INPUT" : (is_fling ? "" : "NONE"));

		/* Call smart cap with frame duration calculated */
		if (sbe_smart_cap_on_frame_end_hook && hwui_info->dur_ts < max_dur)
			sbe_smart_cap_on_frame_end_hook(f_render, frameID, frame_skip,
					frame_end_time, hwui_info->dur_ts);

		/*
		 * Ensure the latest scroll's frame_list is non-empty by inserting
		 * the first completed frame. Loading detection skips scrolls with
		 * empty frame_list, which causes under-sampling in low-load
		 * scenarios where rescue rarely fires (frame_list only contains
		 * rescue frames otherwise).
		 */
		if (f_render->scroll_status && !list_empty(&f_render->scroll_list)) {
			struct ux_scroll_info *cur_scroll;

			cur_scroll = list_first_entry_or_null(&f_render->scroll_list,
					struct ux_scroll_info, queue_list);
			if (cur_scroll && list_empty(&cur_scroll->frame_list))
				insert_hwui_frame_info_from_tmp(f_render, hwui_info);
		}

		if (f_render->frame_sampling_cap == 0
				&& f_render->smart_cap_uclamp_set) {
			sbe_unset_smart_cap_uclamp(f_render);
			f_render->frame_sampling_interval = 0;
			f_render->smart_cap_uclamp_set = 0;
		}
	}

	if (frame_skip) {
		sbe_put_tree_lock(__func__);
		return;
	}

	mutex_lock(&f_render->ux_mlock);
	frame_info = sbe_search_and_add_frame_info(f_render, frame_id_to_use, frame_start_time, 0);
	if (!frame_info) {
		sbe_systrace_c(pid, identifier, frame_id_to_use, "[ux]start_not_found");
		sbe_systrace_c(pid, identifier, 0, "[ux]start_not_found");
	} else {
		frame_start_time = frame_info->start_ts;
		sbe_delete_frame_info(f_render, frame_info);
	}
	ux_frame_cnt = sbe_count_frame_info(f_render, 1);
	mutex_unlock(&f_render->ux_mlock);

	// frame end.
	__sbe_receive_frame_end(f_render, frame_start_time, frame_end_time,
			frame_id_to_use, identifier, is_fling);
	if (ux_frame_cnt == 1) {
		__sbe_receive_frame_start(f_render, frame_id_to_use, frame_end_time, identifier);

		if (sample_interval > 0 && f_render->sameple_overlap_frame_id > SBE_INVALID_FRAME_ID) {
			//overlap case
			f_render->fake_frame_id = f_render->sameple_overlap_frame_id;
			f_render->start_sample_count = 1;
			f_render->sameple_overlap_frame_id = SBE_INVALID_FRAME_ID;
		}
	}
	sbe_systrace_c(pid, identifier, ux_frame_cnt, "[ux]ux_frame_cnt");

	sbe_put_tree_lock(__func__);
}

static void sbe_receive_dispatchframe_start(int pid,
	unsigned long long frameID,
	unsigned long long ts,
	unsigned long long identifier, long long frame_flags)
{
	struct sbe_render_info *f_render;

	sbe_get_tree_lock(__func__);

	// prepare frame info.
	f_render = sbe_get_render_info(pid, identifier, 0);
	if (!f_render) {
		sbe_put_tree_lock(__func__);
		return;
	}

	/* Notify frame rescue module about dispatch frame start */
	sbe_frame_rescue_on_dispatchframe_start(f_render, frameID, ts, frame_flags);
	sbe_put_tree_lock(__func__);

	sbe_receive_frame_start(pid, frameID, ts, identifier, frame_flags, 0);
}

static void sbe_receive_dispatchframe_end(int pid,
	unsigned long long frameID,
	unsigned long long ts,
	unsigned long long identifier, long long frame_flags)
{
	struct sbe_render_info *f_render;

	sbe_get_tree_lock(__func__);

	// prepare frame info.
	f_render = sbe_get_render_info(pid, identifier, 0);
	if (!f_render) {
		sbe_put_tree_lock(__func__);
		return;
	}

	/* Notify frame rescue module about dispatch frame end */
	sbe_frame_rescue_on_dispatchframe_end(f_render, frameID, ts, frame_flags);
	sbe_put_tree_lock(__func__);

	sbe_receive_frame_end(pid, frameID, ts, identifier, frame_flags, 0);

}

static void sbe_receive_doframe_end(int pid,
	unsigned long long frameID,
	unsigned long long frame_end_time,
	unsigned long long identifier, long long frame_flags,
	unsigned long long caller_cpu_runtime)
{
	struct sbe_render_info *f_render;
	struct hwui_frame_info *frame;

	sbe_get_tree_lock(__func__);
	f_render = sbe_get_render_info(pid, identifier, 0);
	if (!f_render) {
		sbe_put_tree_lock(__func__);
		return;
	}

	/* Notify frame rescue module about doframe end */
	sbe_frame_rescue_on_doframe_end(f_render, frameID, frame_flags);

	frame = get_hwui_frame_info_by_frameid(f_render, frameID);
	if (frame) {
		/* Use pre-sampled CPU runtime from ioctl caller (main thread) */
		if (f_render->tgid != f_render->pid && frame->tgid_cpu_time_start > 0)
			frame->tgid_cpu_time_end = caller_cpu_runtime;

		frame->do_frame_end_ts = frame_end_time;
	}

	sbe_put_tree_lock(__func__);
}

static void sbe_receive_frame_info(int pid,
	unsigned long long frameID,
	unsigned long long frame_end_time,
	unsigned long long identifier, long long frame_flags)
{
	struct sbe_render_info *f_render;
	int frame_status;

	sbe_get_tree_lock(__func__);
	f_render = sbe_get_render_info(pid, identifier, 0);
	if (!f_render) {
		sbe_put_tree_lock(__func__);
		return;
	}
	frame_status = (frame_flags & FRAME_MASK) >> 16;

	// else if ((frame_status & FRAME_STATUS_MULTI_FRAME) != 0)
	// update render page type
	sbe_frame_rescue_on_receive_frame_info(f_render, frameID, frame_status, frame_end_time);

	sbe_put_tree_lock(__func__);
}

void sbe_set_critical_task(int cur_pid, unsigned long long id,
		int dep_mode, char *dep_name, int dep_num)
{
	int i;
	int local_specific_tid_num = 0;
	int *local_specific_tid_arr = NULL;
	struct task_info *local_specific_action_arr = NULL;
	int out_tid_arr[FPSGO_MAX_RENDER_INFO_SIZE];
	unsigned long long out_bufID_arr[FPSGO_MAX_RENDER_INFO_SIZE];
	int out_tid_num = 0;
	struct sbe_render_info *thr = NULL;

	sbe_get_render_tid_by_render_pid(sbe_get_tgid(cur_pid), cur_pid, out_tid_arr,
		out_bufID_arr, &out_tid_num, FPSGO_MAX_RENDER_INFO_SIZE);
	if (out_tid_num <= 0) {
		sbe_trace("%s: out_tid_num = 0", __func__);
		return;
	}

	if (dep_mode && dep_num > 0) {
		local_specific_tid_arr = vzalloc(dep_num * sizeof(int));
		local_specific_action_arr = vzalloc(dep_num * sizeof(struct task_info));
		if (local_specific_tid_arr && local_specific_action_arr) {
			int local_action = 0;
			int op_dep_by_tid = 0;

			switch (dep_mode) {
			case 1:
				local_action = XGF_DEL_DEP;
				break;
			case 2:
				local_action = XGF_ADD_DEP_NO_LLF;
				break;
			case 3:
				local_action = XGF_ADD_DEP_NO_LLF;
				op_dep_by_tid = 1;
				break;
			case 4:
				local_action = XGF_DEL_DEP;
				op_dep_by_tid = 1;
				break;
			default:
				local_action = -100;
				break;
			}

			if (local_action != -100) {
				if (op_dep_by_tid)
					local_specific_tid_num = sbe_split_task_tid(dep_name, dep_num,
						local_specific_tid_arr, __func__);
				else
					local_specific_tid_num = sbe_split_task_name(sbe_get_tgid(cur_pid),
						dep_name, dep_num, local_specific_tid_arr, __func__);

				/*
				 * Filter out TopN-boosted tids: threads managed by
				 * sbe_wv should not enter XGF dep tracking.
				 */
				int valid_count = 0;

				sbe_get_tree_lock(__func__);
				for (i = 0; i < local_specific_tid_num; i++) {
					if (sbe_wv_is_boosted_tid(NULL,
					    local_specific_tid_arr[i]))
						continue;
					local_specific_action_arr[valid_count].pid =
						local_specific_tid_arr[i];
					local_specific_action_arr[valid_count].action =
						local_action;
					valid_count++;
				}
				sbe_put_tree_lock(__func__);

				//clear dep set before
				fpsgo_other2xgf_set_critical_tasks(cur_pid, id, NULL, 0, 0);
				//set new dep task
				if (valid_count > 0) {
					fpsgo_other2xgf_set_critical_tasks(cur_pid, id,
						local_specific_action_arr, valid_count, 1);
					sbe_get_tree_lock(__func__);
					thr = sbe_get_render_info(cur_pid, id, 1);
					if (thr)
						thr->fpsgo_critical_flag = 1;
					sbe_put_tree_lock(__func__);
				}
			}
		}

		vfree(local_specific_action_arr);
		vfree(local_specific_tid_arr);
	} else if (dep_mode == 5 && dep_num == 0) {
		//CLEAR dep set before
		fpsgo_other2xgf_set_critical_tasks(cur_pid, id, NULL, 0, 0);
		sbe_get_tree_lock(__func__);
		thr = sbe_get_render_info(cur_pid, id, 0);
		if (thr)
			thr->fpsgo_critical_flag = 0;
		sbe_put_tree_lock(__func__);
	}
}

static int sbe_check_render_tasks_exist(int tgid, char *dep_name, int dep_num)
{
	char *token, *str, *tmp_str;
	int out_tid_arr[FPSGO_MAX_RENDER_INFO_SIZE];
	unsigned long long out_bufID_arr[FPSGO_MAX_RENDER_INFO_SIZE];
	int out_tid_num;
	int found_tid = 0;

	if (!dep_name || dep_num <= 0)
		return 0;

	str = kstrdup(dep_name, GFP_KERNEL);
	if (!str)
		return 0;

	tmp_str = str;
	while ((token = strsep(&tmp_str, ",")) != NULL) {
		out_tid_num = 0;
		if (!sbe_get_render_tid_by_render_name(tgid, token,
				out_tid_arr, out_bufID_arr, &out_tid_num, FPSGO_MAX_RENDER_INFO_SIZE)
				&& out_tid_num > 0) {
			found_tid = 1;
			break;
		}
	}

	kfree(str);
	return found_tid;
}

void sbe_del_dep_if_render_in_same_proc(int cur_pid, unsigned long long id,
		int dep_mode, char *dep_name, int dep_num)
{
	int found_tid;
	int tgid;

	if (!dep_name || dep_num <= 0)
		return;

	tgid = sbe_get_tgid(cur_pid);
	if (tgid <= 0)
		return;

	found_tid = sbe_check_render_tasks_exist(tgid, dep_name, dep_num);
	if (found_tid > 0)
		sbe_set_critical_task(cur_pid, id, dep_mode, dep_name, dep_num);
}

static void sbe_notifier_wq_cb_rescue(int pid, int start, int enhance,
	int rescue_type, unsigned long long rescue_target, unsigned long long frameID,
	int ownerId)
{
	unsigned long long buffer_id = SBE_HWUI_BUFFER_ID;
	struct sbe_render_info *f_render;

	sbe_get_tree_lock(__func__);
	f_render = sbe_get_render_info(pid, buffer_id, 0);
	if (!f_render)
		goto out;

	if (ownerId > 0 && !f_render->ownerId)
		f_render->ownerId = ownerId;

	if (enhance == SBE_RESUCE_CHECK_VSYNC)
		goto out;

	if (start == SBE_RESUCE_MODE_NOTIFY_FRAME_INFO)
		update_frame_rescue_feature_option(enhance);
	else
		sbe_do_rescue_timeout(f_render, start, enhance, rescue_type, rescue_target, frameID);

out:
	sbe_put_tree_lock(__func__);
}

static void sbe_notifier_wq_cb_ux_buffer_count(int pid, int count, int max_buffer)
{
	struct sbe_render_info *f_render;
	unsigned long long buffer_id = SBE_HWUI_BUFFER_ID;

	sbe_get_tree_lock(__func__);
	f_render = sbe_get_render_info(pid, buffer_id, 0);
	if (!f_render) {
		sbe_put_tree_lock(__func__);
		return;
	}

	f_render->cur_buffer_count = count;
	f_render->max_buffer_count = max_buffer;

	sbe_systrace_c(f_render->pid, f_render->buffer_id,
			f_render->cur_buffer_count, "[ux]cur_buffer_count");

	sbe_trace("[SBE] ux_buffer_count: pid=%d count=%d max_buffer=%d",
		pid, count, max_buffer);

	sbe_frame_rescue_on_buffer_count_update(f_render, count);

	sbe_put_tree_lock(__func__);
}

static void sbe_notifier_wq_cb_qudeq(int qudeq, unsigned int startend, int pid,
	unsigned long long identifier, unsigned long long sf_buf_id, unsigned long long ts)
{
	struct sbe_render_info *f_render;

	sbe_trace("[SBE] notifier qudeq: pid=%d identifier=%llu qudeq=%d startend=%u sf_buf_id=%llu",
		pid, identifier, qudeq, startend, sf_buf_id);

	sbe_get_tree_lock(__func__);
	//todo how to identify this hwui frame?
	f_render = sbe_get_render_info(pid, SBE_HWUI_BUFFER_ID, 0);
	if (!f_render) {
		/* Non-HWUI path: try real buffer_id (e.g., UC/QQ/Firefox with own Surface) */
		f_render = sbe_get_render_info(pid, identifier, 0);
		if (!f_render) {
			sbe_put_tree_lock(__func__);
			return;
		}
		/* Non-HWUI render: TopN QB sampling (if active on this render_info) */
		if (qudeq == 1 && startend == 0
				&& f_render->wv
				&& f_render->wv->active) {
			sbe_wv_on_queue_buffer(f_render, ts);
		}
		sbe_put_tree_lock(__func__);
		return;
	}

	/* Notify frame rescue module about queue/dequeue buffer event */
	sbe_frame_rescue_on_qudeq(f_render, qudeq, startend, ts);

	/* WebView TopN sampling driven by queue buffer end */
	if (qudeq == 1 && startend == 0
			&& f_render->wv
			&& f_render->wv->active) {
		sbe_wv_on_queue_buffer(f_render, ts);
	}

	sbe_put_tree_lock(__func__);
}

static void sbe_notifier_wq_cb_vsync(int pid, int ownerId,
		unsigned long long vsyncId, unsigned long long ts)
{
	unsigned long long buffer_id = SBE_HWUI_BUFFER_ID;// align with HWUI buffer id
	struct sbe_render_info *render_info;

	sbe_get_tree_lock(__func__);
	render_info = sbe_get_render_info_by_owner_id(ownerId, buffer_id);
	if (!render_info) {
		sbe_trace("[SBE] vsync: no render for vsync=%llu identifier=%llu ownerId=%d",
				vsyncId, buffer_id, ownerId);
		sbe_put_tree_lock(__func__);
		return;
	}

	sbe_frame_rescue_check_vsync_start(render_info, ownerId, vsyncId, ts);
	sbe_put_tree_lock(__func__);
}

static void sbe_notifier_wq_cb_hwui_frame_hint(int start,
		int cur_pid, unsigned long long frameID,
		unsigned long long curr_ts, unsigned long long id,
		int dep_mode, char *dep_name, int dep_num, long long frame_flags,
		unsigned long long caller_cpu_runtime)
{
	sbe_trace("[SBE] notfiy hwui start=%d pid=%d frameID=%llu curr_ts=%llu mode=%llu flags=%lld"
			, start, cur_pid, frameID, curr_ts, dep_mode, frame_flags);
	switch (start) {
	case -100:
		//hint this is webfunctor page
		sbe_receive_webfunctor(cur_pid, id);
		break;
	case -1:
		sbe_receive_frame_err(cur_pid, frameID, curr_ts, id, frame_flags);
		break;
	case DOFRAME_START:
		sbe_receive_frame_start(cur_pid, frameID, curr_ts, id, frame_flags,
				caller_cpu_runtime);
		sbe_del_dep_if_render_in_same_proc(cur_pid, id, dep_mode, dep_name, dep_num);
		break;
	case DRAWFRAME_END:
		sbe_receive_frame_end(cur_pid, frameID, curr_ts, id, frame_flags,
				caller_cpu_runtime);
		sbe_set_critical_task(cur_pid, id, dep_mode, dep_name, dep_num);
		break;
	case DOFRAME_END:
		sbe_receive_doframe_end(cur_pid, frameID, curr_ts, id, frame_flags,
				caller_cpu_runtime);
		break;
	case UPDATE_CRITICAL://only dep actions
		sbe_set_critical_task(cur_pid, id, dep_mode, dep_name, dep_num);
		break;
	case NOTIFY_FRAME_INFO:
		sbe_receive_frame_info(cur_pid, frameID, curr_ts, id, frame_flags);
		break;
	case DRAWFRAME_START:
		sbe_receive_drawframe_start(cur_pid, frameID, curr_ts, id, frame_flags,
				caller_cpu_runtime);
		break;
	case RENDER_FRAME_START:
		sbe_receive_dispatchframe_start(cur_pid, frameID, curr_ts, id, frame_flags);
		break;
	case RENDER_FRAME_END:
		sbe_receive_dispatchframe_end(cur_pid, frameID, curr_ts, id, frame_flags);
		break;
	default:
		break;
	}
}

int sbe_get_render_tid_by_render_name(int tgid, char *name,
	int *out_tid_arr, unsigned long long *out_bufID_arr,
	int *out_tid_num, int out_tid_max_num)
{
	int i;
	int index = 0;
	struct render_fw_info *tmp_arr = NULL;
	struct task_struct *tsk;

	if (tgid <= 0 || !name ||
		!out_tid_arr || !out_bufID_arr ||
		!out_tid_num || out_tid_max_num <= 0)
		return -EINVAL;

	tmp_arr = vzalloc(out_tid_max_num * sizeof(struct render_fw_info));
	if (!tmp_arr)
		return -ENOMEM;

	fpsgo_other2comp_get_render_fw_info(0, out_tid_max_num, out_tid_num, tmp_arr);
	for (i = 0; i < *out_tid_num; i++) {
		if (tmp_arr[i].producer_tgid != tgid)
			continue;

		rcu_read_lock();
		tsk = find_task_by_vpid(tmp_arr[i].producer_pid);
		if (tsk) {
			get_task_struct(tsk);
			if (!strncmp(tsk->comm, name, 16) && index < out_tid_max_num) {
				out_tid_arr[index] = tmp_arr[i].producer_pid;
				out_bufID_arr[index] = tmp_arr[i].buffer_id;
				index++;
			}
			put_task_struct(tsk);
		}
		rcu_read_unlock();
	}
	*out_tid_num = index;

	vfree(tmp_arr);

	return 0;
}

void sbe_disable_runnable_est_boost(int disable)
{
	if (!get_sbe_disable_runnable_util_est_status()) {
		if (sbe_disable_runnable_est) {
			util_est_boost_enable_unset(INPUT_FROM_USER_WITH_KNOB);
			sbe_disable_runnable_est = 0;
			sbe_trace("[SBE]: Runnable_EST_Boost=%d", 0);
		}
		return;
	}

	if (disable) {
		util_est_boost_enable_set(0, INPUT_FROM_USER_WITH_KNOB);
		sbe_disable_runnable_est = 1;
	} else {
		util_est_boost_enable_unset(INPUT_FROM_USER_WITH_KNOB);
		sbe_disable_runnable_est = 0;
	}

	sbe_trace("[SBE]: Runnable_EST_Boost=%d", sbe_disable_runnable_est);
}

void sbe_enforce_update_sbe_info_by_thread_name(int tgid, char *thread_name,
		int start, unsigned long long ts)
{
	struct sbe_render_info *sbe_thr = NULL;

	sbe_thr = sbe_get_render_info_by_thread_name(tgid, thread_name);
	if(!sbe_thr)
		return;

	if (!start) {
		sbe_thr->latest_use_ts = ts;
		sbe_thr->scroll_status = 0;
		sbe_thr->cur_frame_id = -1;
		sbe_thr->last_frame_id = -1;
		sbe_thr->last_frame_end_time = -1;
		__sbe_set_per_task_cap(sbe_thr, 0, 100);
		sbe_systrace_c(sbe_thr->pid, sbe_thr->buffer_id, 0, "[ux]sbe_set_ctrl");
		sbe_systrace_c(sbe_thr->pid, sbe_thr->buffer_id, 0, "[ux]perf_idx");
		sbe_systrace_c(sbe_thr->pid, sbe_thr->buffer_id, 100, "[ux]perf_idx_max");
		sbe_forece_reset_fpsgo_critical_tasks();
	}
}
EXPORT_SYMBOL(sbe_enforce_update_sbe_info_by_thread_name);

static int sbe_do_running_check(int start, int tgid, char *specific_name, int num)
{
	int ret = 0;
	int local_specific_tid_num = 0;
	int local_specific_tid_arr[FPSGO_MAX_RENDER_INFO_SIZE];

	if (num < 0 || num >= FPSGO_MAX_RENDER_INFO_SIZE
		|| specific_name == NULL || tgid <= 0 ) {
		ret = SBE_INPUT_ERROR;
		return ret;
	}

	if (start) {
		local_specific_tid_num = sbe_split_task_name(tgid,
			specific_name, num, local_specific_tid_arr, __func__);
		sbe_update_spid_loading(local_specific_tid_arr,
			local_specific_tid_num, tgid);
	} else
		sbe_delete_spid_loading(tgid);

	return ret;
}

/**
 * sbe_set_task_rt_policy - Set RT scheduling policy for a task
 * @enabled: 1 to set RT policy, 0 to restore normal policy
 * @pid: Process ID of the task
 * @rt_priority: RT priority (1-99, typically use 1 for lowest RT priority)
 *
 * This function sets or removes RT scheduling policy (SCHED_FIFO) for a task.
 * When enabled=1, the task is set to SCHED_FIFO with specified priority.
 * When enabled=0, the task is restored to SCHED_NORMAL.
 */
static void sbe_set_task_rt_policy(int enabled, int pid, int rt_priority)
{
	struct task_struct *p;
	struct sched_param param;
	int ret;

	if (pid <= 0)
		return;

	rcu_read_lock();
	p = find_task_by_vpid(pid);
	if (p)
		get_task_struct(p);
	rcu_read_unlock();

	if (!p) {
		sbe_trace("%s: pid=%d not found", __func__, pid);
		return;
	}

	if (enabled == 1) {
		/* Set to RT policy (SCHED_FIFO) */
		param.sched_priority = (rt_priority > 0 && rt_priority < 100) ? rt_priority : 1;
		ret = sched_setscheduler(p, SCHED_FIFO, &param);
		sbe_trace("Set RT policy: pid=%d priority=%d ret=%d",
			  pid, param.sched_priority, ret);
	} else {
		/* Restore to normal policy (SCHED_NORMAL) */
		param.sched_priority = 0;
		ret = sched_setscheduler(p, SCHED_NORMAL, &param);
		sbe_trace("Restore normal policy: pid=%d ret=%d", pid, ret);
	}

	put_task_struct(p);
}

static int sbe_do_set_workthread_policy(int tgid, char *render_name, int workthread_pid, int vip_leave, int start)
{
	struct sbe_render_info *f_render;
	char local_render_name[MAX_PROCESS_NAME_LEN];
	int i;
	int slot_found = 0;

	if (!render_name)
		return 0;

	if (strscpy(local_render_name, render_name, MAX_PROCESS_NAME_LEN) < 0)
		return 0;

	sbe_get_tree_lock(__func__);

	/*
	 * Force reset all render workthread boost policy before applying new one.
	 * This ensures only one render's workthread is boosted at a time.
	 */
	sbe_forece_reset_workthread_policy();

	/* Check if RT policy should be used instead of VIP policy */
	if (get_sbe_work_thread_switch_rt() == 1) {
		/* Use RT scheduling policy (SCHED_FIFO) for work threads */
		if (sbe_ktsk)
			sbe_set_task_rt_policy(start, sbe_ktsk->pid, 1);

		if (sbe_get_rescue_task_thread_pid() > 0)
			sbe_set_task_rt_policy(start, sbe_get_rescue_task_thread_pid(), 1);
	} else {
		/* Use VIP policy (default behavior) */
		if (sbe_ktsk)
			sbe_consistency_policy_vip(start, sbe_ktsk->pid, 0, 1024, vip_leave);

		if (sbe_get_rescue_task_thread_pid() > 0)
			sbe_consistency_policy_vip(start, sbe_get_rescue_task_thread_pid(), 0, 1024, vip_leave);
	}

	f_render = sbe_get_render_info_by_thread_name(tgid, local_render_name);
	if (!f_render) {
		sbe_put_tree_lock(__func__);
		return 0;
	}

	if (start) {
		/*
		 * Step 1: Register workthread_pid into the first available slot.
		 * Slots are considered empty when value <= 0 (0 = unset, negative = invalid).
		 * If workthread_pid is already registered in any slot, skip re-registration
		 * but still proceed to boost all registered threads below.
		 */
		for (i = 0; i < SBE_MAX_WORKTHREAD_CNT; i++) {
			if (f_render->workthread_tid[i] == workthread_pid) {
				/* Already registered in this slot, no need to insert again */
				slot_found = 1;
				break;
			}
			if (f_render->workthread_tid[i] <= 0 && !slot_found) {
				/* Claim the first empty slot */
				f_render->workthread_tid[i] = workthread_pid;
				slot_found = 1;
				/* Do not break: continue scanning to detect duplicates */
			}
		}

		/* Update vip_boost_level from caller's request */
		f_render->vip_boost_level = vip_leave;

		if (slot_found && f_render->vip_boost_level >= 0) {
			/*
			 * Step 2: Apply VIP boost to ALL registered workthrads in the slots.
			 * This ensures every non-zero tid in the pool is boosted, not just
			 * the newly registered one.
			 */
			for (i = 0; i < SBE_MAX_WORKTHREAD_CNT; i++) {
				if (f_render->workthread_tid[i] > 0) {
					sbe_consistency_policy_vip(start,
						f_render->workthread_tid[i],
						0, 1024, f_render->vip_boost_level);
					sbe_trace("Set Work-Thread As VVIP tid- %d, enabled- %d, boost- %d",
						f_render->workthread_tid[i], start,
						f_render->vip_boost_level);
				}
			}
			f_render->workthread_policy_status = 1;
		}
	} else {
		/*
		 * On stop: release the specific workthread slot.
		 * sbe_forece_reset_workthread_policy() above already cleared the boost
		 * for all renders; here we clean up the tid slot for this workthread.
		 */
		for (i = 0; i < SBE_MAX_WORKTHREAD_CNT; i++) {
			if (f_render->workthread_tid[i] == workthread_pid) {
				f_render->workthread_tid[i] = 0;
				break;
			}
		}
	}

	sbe_put_tree_lock(__func__);

	return 0;
}

static void sbe_do_workthread_policy(int tgid, char *render_name, char *workthread_tid_string, int start, int num)
{
	int tid_arr[SBE_MAX_WORKTHREAD_CNT];
	int tid_num;
	int in_num;
	int i;

	if (!workthread_tid_string || num <= 0)
		return;

	in_num = num > SBE_MAX_WORKTHREAD_CNT ? SBE_MAX_WORKTHREAD_CNT : num;

	memset(tid_arr, 0, sizeof(tid_arr));
	tid_num = sbe_split_task_tid(workthread_tid_string, in_num, tid_arr, __func__);
	tid_num = tid_num > SBE_MAX_WORKTHREAD_CNT ? SBE_MAX_WORKTHREAD_CNT : tid_num;

	for (i = 0; i < tid_num; i++)
		sbe_do_set_workthread_policy(tgid, render_name, tid_arr[i], get_sbe_work_thread_vip_level(), start);
}

static int sbe_do_scrolling_status_change(int tgid, int pid, int start, char *name, char *specific_name, int num,
				unsigned long mask, int ownerId)
{
	int ret = 0;
	struct sbe_info *sbe_info = NULL;
	struct sbe_render_info *render_info = NULL;

	if (num < 0 || num >= FPSGO_MAX_RENDER_INFO_SIZE
		|| tgid <= 0 ) {
		ret = SBE_INPUT_ERROR;
		return ret;
	}

	/* Force reset global DPT on every scroll event as safety net,
	 * in case render thread is not found and per-render cleanup is skipped
	 */
	sbe_force_reset_dpt_policy();

	sbe_get_tree_lock(__func__);
	sbe_info = sbe_get_info(tgid, 1);
	if (sbe_info)
		sbe_info->ux_scrolling = start;
	sbe_put_tree_lock(__func__);

	if (start)
		sbe_scrolling_app_tgid = tgid;
	else
		sbe_scrolling_app_tgid = 0;

	sbe_do_workthread_policy(tgid, name, specific_name, start, num);
	sbe_enable_vip_sitch(start, tgid);

	if (!start && (test_bit(SBE_PAGE_FLUTTER, &mask)
			|| test_bit(SBE_PAGE_WEBVIEW, &mask))) {
		//force clear vip when scrolling end
		update_fpsgo_hint_param(start, tgid);
	}

	if (get_sbe_sbe_without_dpt_enable()) {
		sbe_get_tree_lock(__func__);
		sbe_do_dpt_task_util_policy(tgid, start);
		sbe_put_tree_lock(__func__);
		sbe_without_dpt_status = 1;
	} else {
		if (sbe_without_dpt_status) {
			sbe_get_tree_lock(__func__);
			sbe_force_reset_dpt_task_util_policy();
			sbe_put_tree_lock(__func__);
			sbe_without_dpt_status = 0;
		}
	}

	sbe_get_tree_lock(__func__);
	render_info = sbe_get_render_info(pid, SBE_HWUI_BUFFER_ID, 0);

	if (render_info) {

		if (!render_info->ownerId)
			render_info->ownerId = ownerId;

		if (test_bit(SBE_HWUI, &mask)) {
			if (start) {
				render_info->render_type = (1 << SBE_HWUI);
				/* Assign page_type based on mask bits */
				if (test_bit(SBE_PAGE_WEBVIEW, &mask))
					render_info->render_type |= (1 << SBE_PAGE_WEBVIEW);
				else if (test_bit(SBE_PAGE_FLUTTER, &mask))
					render_info->render_type |= (1 << SBE_PAGE_FLUTTER);
				else if (test_bit(SBE_PAGE_APPBRAND, &mask))
					render_info->render_type |= (1 << SBE_PAGE_APPBRAND);
				else if (test_bit(SBE_PAGE_MINI_PROGRAM, &mask))
					render_info->render_type |= (1 << SBE_PAGE_MINI_PROGRAM);

				if (test_bit(SBE_PAGE_MULTI_WINDOW, &mask))
					render_info->render_type |= (1 << SBE_PAGE_MULTI_WINDOW);

				/* Smart cap only allowed for pure HWUI page type */
				render_info->smart_cap_allowed =
					(render_info->render_type == (1 << SBE_HWUI)) ? 1 : 0;

				/* Reset frame statistics at scroll start */
				render_info->input_frame_count = 0;
				render_info->fling_frame_count = 0;

				render_info->wf_sandbox_tgid = 0;
				/* Copy sandbox tgid for webview monitoring (WebFunctor + non-WebFunctor browsers) */
				if (sbe_wf_sandbox_tgid > 0)
					render_info->wf_sandbox_tgid = sbe_wf_sandbox_tgid;
			}
			sbe_frame_rescue_on_hwui_scroll(render_info, start, mask);

			/* Update scroll policy for smart_cap and power calculation */
			sbe_ux_update_scroll_policy(render_info, start);

			/* WebView TopN boost on HWUI render_info (driven by HWUI QB) */
			if (test_bit(SBE_PAGE_WEBVIEW, &mask)) {
				if (start)
					sbe_wv_on_scroll_start(render_info);
				else if (render_info->wv && render_info->wv->active)
					sbe_wv_on_scroll_end(render_info);
			}
		}

	}
	sbe_put_tree_lock(__func__);
	return ret;
}

static int sbe_do_webview_notify_fpsgo_ctrl(int tgid, char *name, int start, char *specific_name,
					int num, unsigned long long ts, unsigned long mask)
{
	int ret = SBE_SUCCESS;
	int final_pid_arr_idx = 0;
	int local_specific_tid_num = 0;
	int i = 0;
	int is_webview = test_bit(SBE_PAGE_WEBVIEW, &mask);
	struct xgf_policy_cmd xgf_attr_iter;
	struct fpsgo_boost_attr attr_iter;
	struct sbe_render_info *thr = NULL;
	struct scroll_policy_details_info scroll_policy_info = {0};

	if (num < 0 || num >= FPSGO_MAX_RENDER_INFO_SIZE
		|| specific_name == NULL || tgid <= 0 || name == NULL) {
		ret = SBE_INPUT_ERROR;
		return ret;
	}

	/*
	 * Detect WebView sandbox process.
	 * Multiple sandboxes can coexist — append to array if not already present.
	 * Legacy single-value updated for sbe_cpu_ctrl.c compatibility.
	 */
	if (start && sbe_scrolling_app_tgid > 0
			&& tgid != sbe_scrolling_app_tgid) {
		int i, found = 0;

		sbe_get_tree_lock(__func__);
		for (i = 0; i < sbe_wf_sandbox_count; i++) {
			if (sbe_wf_sandbox_tgids[i] == tgid) {
				found = 1;
				break;
			}
		}
		if (!found && sbe_wf_sandbox_count < SBE_WF_SANDBOX_MAX) {
			sbe_wf_sandbox_tgids[sbe_wf_sandbox_count++] = tgid;
			sbe_trace("[SBE_WV] sandbox added: tgid=%d idx=%d for app=%d",
					tgid, sbe_wf_sandbox_count - 1,
					sbe_scrolling_app_tgid);
		}
		sbe_put_tree_lock(__func__);
		if (!sbe_wf_sandbox_tgid)
			sbe_wf_sandbox_tgid = tgid;
	}

	if (strscpy(scroll_policy_info.thread_name, name, MAX_PROCESS_NAME_LEN) < 0) {
		ret = SBE_COPY_STR_ERROR;
		return ret;
	}
	scroll_policy_info.thread_name[MAX_PROCESS_NAME_LEN - 1] = '\0';

	sbe_get_render_tid_by_render_name(tgid, scroll_policy_info.thread_name,
		scroll_policy_info.final_pid_arr, scroll_policy_info.final_bufID_arr,
		&final_pid_arr_idx, FPSGO_MAX_RENDER_INFO_SIZE);

	if (!final_pid_arr_idx) {
		sbe_get_tree_lock(__func__);
		sbe_enforce_update_sbe_info_by_thread_name(tgid, scroll_policy_info.thread_name, start, ts);
		sbe_put_tree_lock(__func__);
		ret = SBE_PID_NOT_FIND;
		return ret;
	}

	for (i = 0; i < final_pid_arr_idx; i++) {
		sbe_get_tree_lock(__func__);
		thr = sbe_get_render_info(scroll_policy_info.final_pid_arr[i],
			scroll_policy_info.final_bufID_arr[i], 1);
		if (thr) {
			thr->latest_use_ts = ts;
			thr->scroll_status = start;

			/* WebView TopN: fallback release */
			if (!start && thr->wv && thr->wv->active)
				sbe_wv_on_scroll_end(thr);
		}
		sbe_put_tree_lock(__func__);
		sbe_systrace_c(scroll_policy_info.final_pid_arr[i], scroll_policy_info.final_bufID_arr[i],
				start, "[ux]sbe_set_ctrl");

		/*
		 * WebView: FPSGO not needed here.
		 *   - WebFunctor: dep found via HWUI path (sbe_do_hwui_scrolling_status_policy)
		 *   - Independent render (UC/QQ): dep found by TopN for_each_thread
		 *   - Boost: handled by SBE TopN exclusively
		 *
		 * Non-WebView (Flutter etc): full FPSGO control.
		 */
		if (is_webview) {
			sbe_trace("[SBE] %s %dth rtid:%d buf:0x%llx start=%d (webview, skip fpsgo)",
				__func__, i+1, scroll_policy_info.final_pid_arr[i],
				scroll_policy_info.final_bufID_arr[i], start);
			continue;
		}

		update_fpsgo_hint_param(start, tgid);
		switch_fpsgo_control(1, scroll_policy_info.final_pid_arr[i], start,
							scroll_policy_info.final_bufID_arr[i]);

		if (start) {
			memset(&xgf_attr_iter, 0, sizeof(struct xgf_policy_cmd));
			xgf_attr_iter.mode = 1;
			xgf_attr_iter.pid = scroll_policy_info.final_pid_arr[i];
			xgf_attr_iter.bufid = scroll_policy_info.final_bufID_arr[i];
			xgf_attr_iter.calculate_dep_enable = 1;
			xgf_attr_iter.ts = sbe_get_time();
			fpsgo_other2xgf_set_attr(1, &xgf_attr_iter);

			memset(&attr_iter, 0, sizeof(struct fpsgo_boost_attr));
			attr_iter.aa_enable_by_pid = 1;
			attr_iter.rescue_enable_by_pid = 1;
			attr_iter.gcc_enable_by_pid = 0;
			attr_iter.qr_enable_by_pid = 0;
			set_fpsgo_attr(1, scroll_policy_info.final_pid_arr[i], 1, &attr_iter);
		} else {
			memset(&xgf_attr_iter, 0, sizeof(struct xgf_policy_cmd));
			xgf_attr_iter.mode = 1;
			xgf_attr_iter.pid = scroll_policy_info.final_pid_arr[i];
			xgf_attr_iter.bufid = scroll_policy_info.final_bufID_arr[i];
			xgf_attr_iter.ts = sbe_get_time();
			fpsgo_other2xgf_set_attr(0, &xgf_attr_iter);
			set_fpsgo_attr(1, scroll_policy_info.final_pid_arr[i], 0, &attr_iter);

			if (!test_bit(SBE_HWUI, &mask))
				fpsgo_other2comp_control_pause(scroll_policy_info.final_pid_arr[i],
					scroll_policy_info.final_bufID_arr[i]);
		}

		sbe_trace("[SBE] %s %dth rtid:%d buf:0x%llx start=%d",
			__func__, i+1, scroll_policy_info.final_pid_arr[i],
			scroll_policy_info.final_bufID_arr[i], start);
	}

	/* Register critical tasks: only for non-WebView */
	if (!is_webview && final_pid_arr_idx > 0) {
		local_specific_tid_num = sbe_split_task_name(tgid,
				specific_name, num, scroll_policy_info.local_specific_tid_arr, __func__);
		for (i = 0; i < local_specific_tid_num; i++) {
			scroll_policy_info.local_specific_action_arr[i].pid =
				scroll_policy_info.local_specific_tid_arr[i];
			scroll_policy_info.local_specific_action_arr[i].action = 0;
		}
		for (i = 0; i < final_pid_arr_idx; i++) {
			if (start && local_specific_tid_num > 0) {
				fpsgo_other2xgf_set_critical_tasks(scroll_policy_info.final_pid_arr[i],
					scroll_policy_info.final_bufID_arr[i],
					scroll_policy_info.local_specific_action_arr,
					local_specific_tid_num, 1);

				sbe_get_tree_lock(__func__);
				thr = sbe_get_render_info(scroll_policy_info.final_pid_arr[i],
					scroll_policy_info.final_bufID_arr[i], 1);
				if (thr) {
					thr->latest_use_ts = ts;
					thr->scroll_status = start;
					thr->fpsgo_critical_flag = 1;
				}
				sbe_put_tree_lock(__func__);
			}
		}
	}

	if (!start) {
		sbe_get_tree_lock(__func__);
		sbe_forece_reset_fpsgo_critical_tasks();
		sbe_put_tree_lock(__func__);
	}

	return ret;
}

static int sbe_do_display_target_fps(int tgid, char *name, int start, unsigned long long ts)
{
	int ret = SBE_SUCCESS;
	int final_pid_arr_idx = 0;
	int i = 0;
	struct scroll_policy_details_info scroll_policy_info = {0};

	if (!name || tgid < 0) {
		ret = SBE_INPUT_ERROR;
		return ret;
	}

	if (strscpy(scroll_policy_info.thread_name, name, MAX_PROCESS_NAME_LEN) < 0) {
		ret = SBE_COPY_STR_ERROR;
		return ret;
	}
	scroll_policy_info.thread_name[MAX_PROCESS_NAME_LEN - 1] = '\0';

	sbe_get_render_tid_by_render_name(tgid, scroll_policy_info.thread_name,
		scroll_policy_info.final_pid_arr, scroll_policy_info.final_bufID_arr,
		&final_pid_arr_idx, FPSGO_MAX_RENDER_INFO_SIZE);

	if (!final_pid_arr_idx) {
		sbe_get_tree_lock(__func__);
		sbe_enforce_update_sbe_info_by_thread_name(tgid, scroll_policy_info.thread_name, start, ts);
		sbe_put_tree_lock(__func__);
		ret = SBE_PID_NOT_FIND;
		return ret;
	}

	for (i = 0; i < final_pid_arr_idx; i++)
		fpsgo_other2fstb_set_target(1, scroll_policy_info.final_pid_arr[i],
			start, 0, start ? sbe_get_display_rate() : 0, 0, scroll_policy_info.final_bufID_arr[i]);

	return ret;
}

static int sbe_do_clear_scrolling_info(int tgid, char *name, unsigned long long ts)
{
	int ret = SBE_SUCCESS;
	int i = 0;
	int final_pid_arr_idx = 0;
	struct sbe_render_info *thr = NULL;
	unsigned int display_rate = 0;
	struct scroll_policy_details_info scroll_policy_info = {0};

	sbe_force_reset_dpt_policy();
	sbe_wf_sandbox_tgid = 0;

	sbe_get_tree_lock(__func__);
	memset(sbe_wf_sandbox_tgids, 0, sizeof(sbe_wf_sandbox_tgids));
	sbe_wf_sandbox_count = 0;
	sbe_forece_reset_workthread_policy();
	sbe_put_tree_lock(__func__);

	if (!name || tgid < 0 ) {
		ret = SBE_INPUT_ERROR;
		return ret;
	}

	if (strscpy(scroll_policy_info.thread_name, name, MAX_PROCESS_NAME_LEN) < 0) {
		ret = SBE_COPY_STR_ERROR;
		return ret;
	}
	scroll_policy_info.thread_name[MAX_PROCESS_NAME_LEN - 1] = '\0';

	sbe_get_render_tid_by_render_name(tgid, scroll_policy_info.thread_name,
		scroll_policy_info.final_pid_arr, scroll_policy_info.final_bufID_arr,
		&final_pid_arr_idx, FPSGO_MAX_RENDER_INFO_SIZE);

	for (i = 0; i < final_pid_arr_idx; i++) {
		sbe_get_tree_lock(__func__);
		thr = sbe_get_render_info(scroll_policy_info.final_pid_arr[i],
			scroll_policy_info.final_bufID_arr[i], 0);
		if (!thr) {
			sbe_systrace_c(scroll_policy_info.final_pid_arr[i],
				scroll_policy_info.final_bufID_arr[i], -1, "[ux]sbe_set_ctrl");
			sbe_put_tree_lock(__func__);
			continue;
		}
		thr->cur_frame_id = -1;
		thr->last_frame_id = -1;
		thr->last_frame_end_time = -1;

		display_rate = sbe_get_display_rate();
		thr->target_fps = display_rate;
		if (display_rate > 0)
			thr->target_time = div_u64(NSEC_PER_SEC, display_rate);
		else
			thr->target_time = div_u64(NSEC_PER_SEC, SBE_DEFAULT_TARGET_FPS);
		thr->dep_self_ctrl = 0;
		thr->latest_use_ts = ts;
		thr->dep_self_ctrl = 1;
		thr->dy_compute_rescue = 1;

		// Cancel vsync boost timers when clearing scrolling info
		sbe_cancel_vsync_boost_timers(thr, "clear_scrolling");

		clear_ux_info(thr);
		sbe_put_tree_lock(__func__);
	}

	return ret;
}

static int sbe_do_hwui_scrolling_status_policy(int tgid, char *name, unsigned long mask,
				unsigned long long ts, int start,
				char *specific_name, int num)
{
	int ret = SBE_SUCCESS;
	int i = 0;
	int type = 0;
	int final_pid_arr_idx = 0;
	int add_new_scrolling = 1;
	int local_specific_tid_num = 0;
	int critical_basic_cap;
	unsigned int display_rate = 0;

	struct sbe_render_info *thr = NULL;
	struct ux_scroll_info *last = NULL;
	struct xgf_policy_cmd xgf_attr_iter;
	struct fpsgo_boost_attr attr_iter;
	struct scroll_policy_details_info scroll_policy_info = {0};

	if (num < 0 || num >= FPSGO_MAX_RENDER_INFO_SIZE
		|| specific_name == NULL || tgid <= 0 || name == NULL) {
		ret = SBE_INPUT_ERROR;
		return ret;
	}

	if (strscpy(scroll_policy_info.thread_name, name, MAX_PROCESS_NAME_LEN) < 0) {
		ret = SBE_COPY_STR_ERROR;
		return ret;
	}
	scroll_policy_info.thread_name[MAX_PROCESS_NAME_LEN - 1] = '\0';

	sbe_get_render_tid_by_render_name(tgid, scroll_policy_info.thread_name,
		scroll_policy_info.final_pid_arr, scroll_policy_info.final_bufID_arr,
		&final_pid_arr_idx, FPSGO_MAX_RENDER_INFO_SIZE);

	sbe_notify_fpsgo_do_virtual_boost(start, tgid, tgid);

	if (!final_pid_arr_idx) {
		sbe_get_tree_lock(__func__);
		sbe_enforce_update_sbe_info_by_thread_name(tgid, scroll_policy_info.thread_name,
						start, ts);
		sbe_put_tree_lock(__func__);
		sbe_disable_runnable_est_boost(0);
		ret = SBE_PID_NOT_FIND;
		return ret;
	}

	sbe_disable_runnable_est_boost(start);

	for (i = 0; i < final_pid_arr_idx; i++) {
		sbe_get_tree_lock(__func__);
		thr = sbe_get_render_info(scroll_policy_info.final_pid_arr[i],
				scroll_policy_info.final_bufID_arr[i], 1);
		if (!thr) {
			sbe_systrace_c(scroll_policy_info.final_pid_arr[i],
				scroll_policy_info.final_bufID_arr[i], -1, "[ux]sbe_set_ctrl");
			sbe_put_tree_lock(__func__);
			continue;
		}

		sbe_systrace_c(scroll_policy_info.final_pid_arr[i], scroll_policy_info.final_bufID_arr[i],
			start, "[ux]sbe_set_ctrl");
		display_rate = sbe_get_display_rate();
		thr->target_fps = display_rate;
		if (display_rate > 0)
			thr->target_time = div_u64(NSEC_PER_SEC, display_rate);
		else
			thr->target_time = div_u64(NSEC_PER_SEC, SBE_DEFAULT_TARGET_FPS);
		/*
		 * It's essential to update the status here.
		 * This ensures timely reclamation of buffer information.
		 */
		thr->latest_use_ts = ts;
		thr->scroll_status = start;
		thr->dep_self_ctrl = 1;
		thr->critical_basic_cap = 0;
		critical_basic_cap = get_sbe_critical_basic_cap();

		if (start) {
			if (critical_basic_cap > 0)
				thr->critical_basic_cap = clamp(critical_basic_cap, 0, 100);
		} else
			sbe_reset_frame_cap(thr);

		if (test_bit(SBE_PAGE_FLUTTER, &mask)
				|| test_bit(SBE_PAGE_WEBVIEW, &mask))
			thr->dy_compute_rescue = 0;
		else
			thr->dy_compute_rescue = 1;

		sbe_trace("[SBE] pid:%d, bufid:%llu, byPassWebFut:0, render_type:0, byPass_affinity:0",
					thr->pid, thr->buffer_id);

		thr->user_request_affinity_mask = 0;
		if (test_bit(SBE_REQUEST_AFFNITY_TASK, &mask))
			thr->user_request_affinity_mask = 1;

		thr->loading_detect = 1;
		if (test_bit(SBE_PAGE_NO_ACTIVITY, &mask))
			thr->loading_detect = 0;

		if (thr->core_ctl_ignore_vip_task)
			sbe_core_ctl_ignore_vip_task(thr, start);
		else
			sbe_core_ctl_ignore_vip_task(thr, 0);

		if (start) {
			type = test_bit(SBE_MOVEING, &mask) ? SBE_MOVEING :
						(test_bit(SBE_FLING, &mask) ? SBE_FLING : 0);
			if (get_ux_list_length(&thr->scroll_list) >= 1) {
				last = list_first_entry(&thr->scroll_list, struct ux_scroll_info, queue_list);
				if (last) {
					if (last->type == SBE_MOVEING && type == SBE_FLING)
						add_new_scrolling = 0;

					if (add_new_scrolling && !last->end_ts) {
						last->end_ts = ts; // last scroll endtime is current ts
						sbe_ux_scrolling_end(ts, thr);
					} else if (!add_new_scrolling) {
						last->type = SBE_FLING;
					}
				}
			}
			if (add_new_scrolling) {
				//add new scroll_info into sbe_render_info struct
				sbe_ux_scrolling_start(type, ts, thr);
			}
			memset(&xgf_attr_iter, 0, sizeof(struct xgf_policy_cmd));
			xgf_attr_iter.mode = 1;
			xgf_attr_iter.pid = scroll_policy_info.final_pid_arr[i];
			xgf_attr_iter.bufid = scroll_policy_info.final_bufID_arr[i];
			xgf_attr_iter.calculate_dep_enable = 1;
			xgf_attr_iter.ts = sbe_get_time();
			fpsgo_other2xgf_set_attr(1, &xgf_attr_iter);

			if (get_sbe_extra_sub_en_deque_enable()) {
				memset(&xgf_attr_iter, 0, sizeof(struct xgf_policy_cmd));
				xgf_attr_iter.mode = 1;
				xgf_attr_iter.pid = scroll_policy_info.final_pid_arr[i];
				xgf_attr_iter.bufid = SBE_HWUI_BUFFER_ID;
				xgf_attr_iter.ts = sbe_get_time();
				xgf_attr_iter.xgf_extra_sub = 1;
				sbe_trace("xgf_extra_sub enable: pid = %d, buffer_id: 0x%llx ",
					xgf_attr_iter.pid, xgf_attr_iter.bufid);
				fpsgo_other2xgf_set_attr(1, &xgf_attr_iter);
			}

			memset(&attr_iter, 0, sizeof(struct fpsgo_boost_attr));
			attr_iter.aa_enable_by_pid = 1;
			attr_iter.rescue_enable_by_pid = 1;
			attr_iter.gcc_enable_by_pid = 0;
			attr_iter.qr_enable_by_pid = 0;
			set_fpsgo_attr(1, scroll_policy_info.final_pid_arr[i], 1, &attr_iter);

			sbe_notify_ux_jank_detection(true, tgid, scroll_policy_info.final_pid_arr[i], mask,
				thr, scroll_policy_info.final_bufID_arr[i]);
		} else {
			// Cancel vsync boost timers when scrolling ends
			sbe_cancel_vsync_boost_timers(thr, "scrolling_end");
			thr->cur_frame_id = -1;
			thr->last_frame_id = -1;
			thr->last_frame_end_time = -1;

			//update scroll_info when scroll end
			if (get_ux_list_length(&thr->scroll_list) > 0) {
				type = test_bit(SBE_MOVEING, &mask) ? SBE_MOVEING :
						(test_bit(SBE_FLING, &mask) ? SBE_FLING : 0);
				last = list_first_entry(&thr->scroll_list, struct ux_scroll_info, queue_list);
				if (last && !last->end_ts) {
					last->end_ts = ts;
					if (last->end_ts > last->start_ts)
						last->dur_ts = last->end_ts - last->start_ts;

					if (last->type != type && type > 0)
						last->type = type;
					sbe_ux_scrolling_end(ts, thr);
				}
			}
			thr->render_type = 0;

			memset(&xgf_attr_iter, 0, sizeof(struct xgf_policy_cmd));
			xgf_attr_iter.mode = 1;
			xgf_attr_iter.pid = scroll_policy_info.final_pid_arr[i];
			xgf_attr_iter.bufid = scroll_policy_info.final_bufID_arr[i];
			xgf_attr_iter.ts = sbe_get_time();
			fpsgo_other2xgf_set_attr(0, &xgf_attr_iter);

			if (get_sbe_extra_sub_en_deque_enable()) {
				memset(&xgf_attr_iter, 0, sizeof(struct xgf_policy_cmd));
				xgf_attr_iter.mode = 1;
				xgf_attr_iter.pid = scroll_policy_info.final_pid_arr[i];
				xgf_attr_iter.bufid = SBE_HWUI_BUFFER_ID;
				xgf_attr_iter.ts = sbe_get_time();
				xgf_attr_iter.xgf_extra_sub = 0;
				sbe_trace("xgf_extra_sub disable: pid = %d, buffer_id: 0x%llx ",
					xgf_attr_iter.pid, xgf_attr_iter.bufid);
				fpsgo_other2xgf_set_attr(0, &xgf_attr_iter);
			}

			memset(&attr_iter, 0, sizeof(struct fpsgo_boost_attr));
			attr_iter.aa_enable_by_pid = 1;
			attr_iter.rescue_enable_by_pid = 1;
			attr_iter.gcc_enable_by_pid = 0;
			attr_iter.qr_enable_by_pid = 0;
			set_fpsgo_attr(1, scroll_policy_info.final_pid_arr[i], 0, &attr_iter);

			sbe_notify_ux_jank_detection(false, tgid, scroll_policy_info.final_pid_arr[i], mask,
				thr, scroll_policy_info.final_bufID_arr[i]);
		}
		sbe_put_tree_lock(__func__);
	}

	if (final_pid_arr_idx > 0) {
		local_specific_tid_num = sbe_split_task_name(tgid,
				specific_name, num, scroll_policy_info.local_specific_tid_arr, __func__);
		for (i = 0; i < local_specific_tid_num; i++) {
			scroll_policy_info.local_specific_action_arr[i].pid =
				scroll_policy_info.local_specific_tid_arr[i];
			scroll_policy_info.local_specific_action_arr[i].action = 0;  // XGF_ADD_DEP
		}
		/*
		 * TODO: This might be redundant?
		 * Manually adding render thread to dep list.
		 * Consider removing this in the future.
		 * Evaluate the impact of removal and optimize
		 * only if it doesn't cause any issues.
		 */
		for (i = 0; i < final_pid_arr_idx; i++) {
			if (start && local_specific_tid_num > 0) {
				fpsgo_other2xgf_set_critical_tasks(scroll_policy_info.final_pid_arr[i],
					scroll_policy_info.final_bufID_arr[i],
					scroll_policy_info.local_specific_action_arr,
					local_specific_tid_num, 1);
				sbe_trace("[SBE]: %s: pid %d, bufID %llu, start %d, local_s_tid_num %d",
					__func__,
					scroll_policy_info.final_pid_arr[i],
					scroll_policy_info.final_bufID_arr[i],
					start, local_specific_tid_num);

				sbe_get_tree_lock(__func__);
				thr = sbe_get_render_info(scroll_policy_info.final_pid_arr[i],
					scroll_policy_info.final_bufID_arr[i], 1);
				if (thr) {
					thr->latest_use_ts = ts;
					thr->scroll_status = start;
					thr->fpsgo_critical_flag = 1;
				}
				sbe_put_tree_lock(__func__);
			}
		}
	}

	if (!start) {
		sbe_get_tree_lock(__func__);
		sbe_forece_reset_fpsgo_critical_tasks();
		sbe_force_reset_dpt_policy();
		sbe_put_tree_lock(__func__);
	}

	return ret;
}

static int sbe_set_scroll_policy(int tgid, int pid, char *name, unsigned long mask,
				unsigned long long ts, int start,
				char *specific_name, int num, int ownerId)
{
	int ret = 0;

	sbe_trace("[SBE] scroll policy: tgid:%d, name:%s, mask:%lx, ts:%llu, start:%d, s_name:%s, num:%d, ownerId%d",
		tgid, name, mask, ts, start, specific_name, num, ownerId);

	if (IS_BIT_SET(mask, SBE_RUNNING_CHECK)) {
		/*
		 * The running check only performs update actions and doesn't involve any other behaviors.
		 * After updating the loading information, it should exit immediately.
		 */
		ret = sbe_do_running_check(start, pid, specific_name, num);
		sbe_trace("[SBE]: Do running check ret %d", ret);
		goto out;
	}

	sbe_register_jank_cb(mask);

	if (IS_BIT_SET(mask, SBE_SCROLLING_V) || IS_BIT_SET(mask, SBE_SCROLLING_H)) {
		/*
		 * The mask may include multiple scenarios simultaneously, so we need to check all cases.
		 * Each case is processed independently without early returns.
		 */
		ret = sbe_do_scrolling_status_change(tgid, pid, start, name, specific_name, num, mask, ownerId);
		sbe_trace("[SBE] %s hwui scrolling: %d, mask:%lx, start:%d, s_name:%s, num:%d, ret:%d",
			__func__, tgid, mask, start, specific_name, num, ret);
	}

	if (IS_BIT_SET(mask, SBE_CPU_CONTROL)) {
		ret = sbe_do_webview_notify_fpsgo_ctrl(pid, name, start, specific_name, num, ts, mask);
		sbe_trace("[SBE] %s webview notify fpsgo ctrl start: %d, ret = %d", __func__, start, ret);
	}

	if (IS_BIT_SET(mask, SBE_DISPLAY_TARGET_FPS)) {
		ret = sbe_do_display_target_fps(pid, name, start, ts);
		sbe_trace("[SBE] %s do display target fps start: %d, ret = %d", __func__, start, ret);
	}

	if (IS_BIT_SET(mask, SBE_CLEAR_SCROLLING_INFO)) {
		ret = sbe_do_clear_scrolling_info(tgid, name, ts);
		sbe_trace("[SBE] %s do clear scrolling info: %d, ret = %d", __func__, tgid, ret);
	}

	if (IS_BIT_SET(mask, SBE_HWUI) && IS_BIT_SET(mask, SBE_SCROLLING_V)) {
		ret = sbe_do_hwui_scrolling_status_policy(tgid, name, mask, ts, start, specific_name, num);
		sbe_trace("[SBE] %s hwui scrolling status policy: %d, mask:%lx, start:%d, s_name:%s, num:%d, ret:%d",
			__func__, tgid, mask, start, specific_name, num, ret);
	}

out:
	return ret;
}

static void sbe_queue_work(struct SBE_NOTIFIER_PUSH_TAG *vpPush)
{
	mutex_lock(&notifier_wq_lock);
	list_add_tail(&vpPush->queue_list, &head);
	condition_notifier_wq = 1;
	mutex_unlock(&notifier_wq_lock);

	wake_up_interruptible(&notifier_wq_queue);
}

static void sbe_notifier_wq_cb(void)
{
	struct SBE_NOTIFIER_PUSH_TAG *vpPush = NULL;

	wait_event_interruptible(notifier_wq_queue, condition_notifier_wq);

	mutex_lock(&notifier_wq_lock);
	if (!list_empty(&head)) {
		vpPush = list_first_entry(&head, struct SBE_NOTIFIER_PUSH_TAG, queue_list);
		list_del(&vpPush->queue_list);
		if (list_empty(&head))
			condition_notifier_wq = 0;
		mutex_unlock(&notifier_wq_lock);
	} else {
		condition_notifier_wq = 0;
		mutex_unlock(&notifier_wq_lock);
		return;
	}

	switch (vpPush->ePushType) {
	case SBE_NOTIFIER_DISPLAY_RATE:
		sbe_notifier_wq_cb_display_rate(vpPush->display_rate);
		break;
	case SBE_NOTIFIER_RESCUE:
		sbe_notifier_wq_cb_rescue(vpPush->pid, vpPush->enable, vpPush->enhance,
			vpPush->rescue_type, vpPush->rescue_target, vpPush->frameID,
			vpPush->ownerId);
		break;
	case SBE_NOTIFIER_HWUI_FRAME_HINT:
		sbe_notifier_wq_cb_hwui_frame_hint(vpPush->start,
				vpPush->pid, vpPush->frameID,
				vpPush->cur_ts, vpPush->identifier,
				vpPush->mode, vpPush->specific_name, vpPush->num, vpPush->frame_flags,
				vpPush->caller_cpu_runtime);
		sbe_check_restart_recycle_hrt();
		break;
	case SBE_NOTIFIER_WEBVIEW_POLICY:
		sbe_set_scroll_policy(vpPush->tgid, vpPush->pid,
				vpPush->name, vpPush->mask,
				vpPush->cur_ts, vpPush->start,
				vpPush->specific_name, vpPush->num, vpPush->ownerId);
		sbe_check_restart_recycle_hrt();
		break;
	case SBE_NOTIFIER_SET_SBB:
		sbe_set_sbb(vpPush->pid, vpPush->start, vpPush->mode);
		break;
	case SBE_NOTIFIER_FPSGO_CALLBACK_INFO:
		sbe_get_fpsgo_info(vpPush->tgid, vpPush->pid, vpPush->enhance,
				vpPush->mask, vpPush->rescue_type, vpPush->dep_arr);
		break;
	case SBE_NOTIFIER_ACTIVITY_SWITCH:
		sbe_do_activity_switch(vpPush->start, vpPush->pid, vpPush->tgid, vpPush->specific_name);
		break;
	case SBE_NOTIFIER_VSYNC:
		sbe_notifier_wq_cb_vsync(vpPush->pid, vpPush->ownerId,
			vpPush->frameID, vpPush->cur_ts);
		break;
	case SBE_NOTIFIER_UX_BUFFER_COUNT:
		sbe_notifier_wq_cb_ux_buffer_count(vpPush->pid,
			vpPush->buffer_count, vpPush->max_buffer);
		break;
	case SBE_NOTIFIER_QUDEQ:
		sbe_notifier_wq_cb_qudeq(vpPush->qudeq, vpPush->startend,
			vpPush->pid, vpPush->identifier, vpPush->sf_buf_id, vpPush->cur_ts);
		break;

	default:
		break;
	}

	kfree(vpPush);
}

/* Buffer hint UID management functions */
static int sbe_notify_buffer_hint_uid(__u32 uid, int enable)
{
	int i;
	int ret = 0;
	int search_count;
	unsigned long flags;

	if (!get_frame_rescue_enable())
		return 0;

	/*
	 * Write lock for UID registration/unregistration.
	 * This path is called by 3~4 APPs at scroll start/end,
	 * which is infrequent compared to the read path.
	 */
	write_lock_irqsave(&buffer_hint_uid_lock, flags);

	if (enable) {
		/* Check if UID already exists */
		search_count = min(buffer_hint_uid_count, MAX_BUFFER_HINT_UIDS);
		for (i = 0; i < search_count; i++) {
			if (buffer_hint_uids[i] == uid) {
				/* Already registered */
				write_unlock_irqrestore(&buffer_hint_uid_lock, flags);
				return 0;
			}
		}

		/* Add new UID using circular buffer */
		if (buffer_hint_uid_count < MAX_BUFFER_HINT_UIDS
				&& buffer_hint_uid_count >= 0) {
			/* Buffer not full yet, append at next available slot */
			buffer_hint_uids[buffer_hint_uid_count] = uid;
			buffer_hint_uid_count++;
			/* Avoid modulo: if count reaches MAX, next_idx wraps to 0 */
			if (buffer_hint_uid_count >= MAX_BUFFER_HINT_UIDS)
				buffer_hint_uid_next_idx = 0;
			else
				buffer_hint_uid_next_idx = buffer_hint_uid_count;

		} else {
			/* Buffer full, overwrite oldest entry at next_idx (circular) */
			buffer_hint_uids[buffer_hint_uid_next_idx] = uid;
			/* Avoid modulo: increment and wrap using if */
			buffer_hint_uid_next_idx++;
			if (buffer_hint_uid_next_idx >= MAX_BUFFER_HINT_UIDS)
				buffer_hint_uid_next_idx = 0;

		}
	} else {
		/* Remove UID by marking slot as invalid (0) */
		search_count = min(buffer_hint_uid_count, MAX_BUFFER_HINT_UIDS);
		for (i = 0; i < search_count; i++) {
			if (buffer_hint_uids[i] == uid) {
				buffer_hint_uids[i] = 0;  /* Mark as invalid */
				break;
			}
		}
	}

	write_unlock_irqrestore(&buffer_hint_uid_lock, flags);
	return ret;
}

int sbe_notify_hwui_frame_hint(int start,
	int pid, int frameID, unsigned long long id,
	int dep_mode, char *dep_name, int dep_num, long long frame_flags)
{
	int ret;
	int enhance;
	int rescue_type = 0;
	unsigned long long cur_ts;
	struct SBE_NOTIFIER_PUSH_TAG *vpPush;

	vpPush = kzalloc(sizeof(struct SBE_NOTIFIER_PUSH_TAG), GFP_KERNEL);
	if (!vpPush)
		return -ENOMEM;

	if (!sbe_ktsk) {
		kfree(vpPush);
		return -ENOMEM;
	}

	cur_ts = sbe_get_time();

	vpPush->ePushType = SBE_NOTIFIER_HWUI_FRAME_HINT;
	vpPush->pid = pid;
	vpPush->cur_ts = cur_ts;
	vpPush->start = start;
	vpPush->frameID = frameID;
	vpPush->frame_flags = frame_flags;
	if (start == DOFRAME_START || start == DRAWFRAME_END
			|| start == DOFRAME_END || start == DRAWFRAME_START)
		vpPush->caller_cpu_runtime = current->se.sum_exec_runtime;
	else
		vpPush->caller_cpu_runtime = 0;
	// SBE UX: bufid magic number.
	vpPush->identifier = SBE_HWUI_BUFFER_ID;
	vpPush->mode = dep_mode;
	if (dep_mode && dep_num > 0) {
		memcpy(vpPush->specific_name, dep_name, 1000);
		vpPush->num = dep_num;
	} else
		vpPush->num = 0;

	sbe_queue_work(vpPush);

	if (start == 2 && get_frame_rescue_enable()){
		sbe_record_frameid_by_pid(pid, frameID);
		rescue_type = sbe_get_rescue_type_by_pid(pid);
		ret = rescue_type;
	} else if (start == 0){
		/* Return format: high 16 bits = capacity, low 16 bits = enhance or rescue_type
		 * When start==2, low 16 bits contain rescue_type instead of enhance
		 */
		ret = sbe_get_perf();
		enhance = sbe_get_rescue_enhance();
		ret = ((ret & 0xFFFF) << 16) | (enhance & 0xFFFF);
	} else
		ret = 0;

	return ret;
}

int sbe_notify_webview_policy(int tgid, int pid, char *name, unsigned long mask,
	int start, char *specific_name, int num, int ownerId)
{
	unsigned long long cur_ts;
	struct SBE_NOTIFIER_PUSH_TAG *vpPush;
	int loading = 0;
	int ret = 0;

	vpPush = kzalloc(sizeof(struct SBE_NOTIFIER_PUSH_TAG), GFP_KERNEL);
	if (!vpPush)
		return -ENOMEM;

	if (!sbe_ktsk) {
		kfree(vpPush);
		return -ENOMEM;
	}

	if (test_bit(SBE_RUNNING_QUERY, &mask)) {
		//low 16bit for running status
		//high 16bit for render loading

		kfree(vpPush);
		sbe_query_is_running = sbe_query_spid_loading();
		if (sbe_query_is_running)
			ret |= SBE_TASK_RUNNING;

		return ret;
	}

	if (test_bit(SBE_QUERY_APPLICATION_TYPE, &mask)) {
		kfree(vpPush);
		if (sbe_query_is_game_tgid(tgid))
			ret = 1;
		else
			ret = 0;

		return ret;
	}

	cur_ts = sbe_get_time();

	vpPush->ePushType = SBE_NOTIFIER_WEBVIEW_POLICY;
	vpPush->pid = pid;
	vpPush->tgid = tgid;
	vpPush->cur_ts = cur_ts;
	vpPush->mask = mask;
	vpPush->start = start;
	vpPush->ownerId = ownerId;
	memcpy(vpPush->name, name, 16);
	memcpy(vpPush->specific_name, specific_name, 1000);
	vpPush->num = num;

	sbe_queue_work(vpPush);

	if (pid > 0 && test_bit(SBE_HWUI, &mask)) {
		if (start) {
			loading = sbe_query_render_loading_by_pid(pid);
			sbe_trace("sbe_query_render_loading_by_pid(pid=%d) = %d", pid, loading);
			// Shift loading to high 16 bits
			if (loading) {
				sbe_trace("ret |= (loading << 16), loading=%d, ret(before)=%x", loading, ret);
				ret |= (loading << 16);
				sbe_trace("ret(after)=%x", ret);
			}
		}
	}

	return ret;
}

void sbe_notify_rescue(int pid, int start, int enhance, int rescue_type,
	unsigned long long rescue_target, unsigned long long frameID, int ownerId)
{
	struct SBE_NOTIFIER_PUSH_TAG *vpPush;

	vpPush = kzalloc(sizeof(struct SBE_NOTIFIER_PUSH_TAG), GFP_KERNEL);
	if (!vpPush)
		return;

	if (!sbe_ktsk) {
		kfree(vpPush);
		return;
	}

	if (pid > 0 && enhance == SBE_RESUCE_CHECK_VSYNC) {
		sbe_notify_buffer_hint_uid(ownerId, start);
		sbe_trace("sbe_notify_buffer_hint_uid(ownerId=%d, start=%d)", ownerId, start);
	}

	vpPush->ePushType = SBE_NOTIFIER_RESCUE;
	vpPush->pid = pid;
	vpPush->enable = start;
	vpPush->enhance = enhance;
	vpPush->rescue_type = rescue_type;
	vpPush->rescue_target = rescue_target;
	vpPush->frameID = frameID;
	vpPush->ownerId = ownerId;

	sbe_queue_work(vpPush);
}

void sbe_notify_vsync(int pid, int ownerId, unsigned long long vsyncId)
{
	struct SBE_NOTIFIER_PUSH_TAG *vpPush;
	int i;
	int allowed = 0;
	int search_count;
	unsigned long long cur_ts;
	unsigned long flags;

	if (!get_frame_rescue_enable())
		return;
	/*
	 * Read lock for UID permission check.
	 * This path is called frequently by SF in APP threads.
	 * Multiple readers can hold the lock concurrently,
	 * improving throughput for this read-heavy workload.
	 */
	read_lock_irqsave(&buffer_hint_uid_lock, flags);
	search_count = min(buffer_hint_uid_count, MAX_BUFFER_HINT_UIDS);
	for (i = 0; i < search_count; i++) {
		if (buffer_hint_uids[i] == (__u32)ownerId) {
			allowed = 1;
			break;
		}
	}
	read_unlock_irqrestore(&buffer_hint_uid_lock, flags);

	sbe_trace("[SBE] vsync hint: pid=%d ownerId=%d vsyncId=%llu allowed=%d",
			pid, ownerId, vsyncId, allowed);
	if (!allowed)
		return;

	vpPush = kzalloc(sizeof(struct SBE_NOTIFIER_PUSH_TAG), GFP_KERNEL);
	if (!vpPush)
		return;

	if (!sbe_ktsk) {
		kfree(vpPush);
		return;
	}
	cur_ts = sbe_get_time();

	vpPush->ePushType = SBE_NOTIFIER_VSYNC;
	vpPush->pid = pid;
	vpPush->cur_ts = cur_ts;
	vpPush->ownerId = ownerId;
	vpPush->frameID = vsyncId;

	sbe_queue_work(vpPush);
}

int sbe_notify_ux_buffer_count(int pid, int count, int max_buffer)
{
	struct SBE_NOTIFIER_PUSH_TAG *vpPush;

	vpPush = kzalloc(sizeof(struct SBE_NOTIFIER_PUSH_TAG), GFP_KERNEL);
	if (!vpPush)
		return -ENOMEM;

	if (!sbe_ktsk) {
		kfree(vpPush);
		return -EAGAIN;
	}

	vpPush->ePushType = SBE_NOTIFIER_UX_BUFFER_COUNT;
	vpPush->pid = pid;
	vpPush->buffer_count = count;
	vpPush->max_buffer = max_buffer;

	sbe_queue_work(vpPush);

	return 0;
}

int sbe_notify_qudeq(int qudeq, unsigned int startend,
	int pid, unsigned long long identifier, unsigned long long sf_buf_id)
{
	struct SBE_NOTIFIER_PUSH_TAG *vpPush;
	unsigned long long cur_ts;

	vpPush = kzalloc(sizeof(struct SBE_NOTIFIER_PUSH_TAG), GFP_KERNEL);
	if (!vpPush)
		return -ENOMEM;

	if (!sbe_ktsk) {
		kfree(vpPush);
		return -EAGAIN;
	}

	cur_ts = sbe_get_time();

	vpPush->ePushType = SBE_NOTIFIER_QUDEQ;
	vpPush->qudeq = qudeq;
	vpPush->startend = startend;
	vpPush->pid = pid;
	vpPush->identifier = identifier;
	vpPush->sf_buf_id = sf_buf_id;
	vpPush->cur_ts = cur_ts;

	sbe_queue_work(vpPush);

	return 0;
}

static void sbe_consistency_policy(int enabled, int pid, int uclamp_min, int uclamp_max)
{
	sbe_consistency_policy_vip(enabled, pid, uclamp_min, uclamp_max, VVIP);
}

void sbe_consistency_policy_vip(int enabled, int pid, int uclamp_min, int uclamp_max, int vip)
{
	sbe_trace("Consistency_policy, pid=%d enable=%d uclamp_min=%d uclamp_max=%d",
			pid, enabled, uclamp_min, uclamp_max);
#if IS_ENABLED(CONFIG_MTK_SCHEDULER) && IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
	if (enabled == 1) {
		set_vip_ctrl_node(pid, vip, 12, 2);
	} else {
		unset_vip_ctrl_node(pid, vip, 2);
	}
#endif
	if (enabled == 1) {
		do_enable_binder_uclamp_inheritance(enabled);
		do_set_binder_uclamp_param(pid, uclamp_max, uclamp_min);
	} else {
		do_unset_binder_uclamp_param(pid);
	}
}
EXPORT_SYMBOL(sbe_consistency_policy_vip);

int sbe_notify_set_sbb(int pid, int set, int active_ratio)
{
	struct SBE_NOTIFIER_PUSH_TAG *vpPush;

	vpPush = kzalloc(sizeof(struct SBE_NOTIFIER_PUSH_TAG), GFP_KERNEL);
	if (!vpPush)
		return -ENOMEM;

	if (!sbe_ktsk) {
		kfree(vpPush);
		return -ENOMEM;
	}

	vpPush->ePushType = SBE_NOTIFIER_SET_SBB;
	vpPush->pid = pid;
	vpPush->start = set;
	vpPush->mode = active_ratio;

	sbe_queue_work(vpPush);

	return 0;
}

void sbe_receive_display_rate(unsigned int fps_limit)
{
	unsigned int vTmp = TARGET_UNLIMITED_FPS;
	struct SBE_NOTIFIER_PUSH_TAG *vpPush;

	if (fps_limit > 0 && fps_limit <= TARGET_UNLIMITED_FPS)
		vTmp = fps_limit;

	vpPush = kzalloc(sizeof(struct SBE_NOTIFIER_PUSH_TAG), GFP_KERNEL);
	if (!vpPush)
		return;

	if (!sbe_ktsk) {
		kfree(vpPush);
		return;
	}

	vpPush->ePushType = SBE_NOTIFIER_DISPLAY_RATE;
	vpPush->display_rate = vTmp;

	sbe_queue_work(vpPush);
}

void sbe_notify_update_fpsgo_jerk_boost_info(int tgid, int pid, int blc, unsigned long mask,
		int jerk_boost_flag, struct task_info *dep_arr_fpsgo)
{
	struct SBE_NOTIFIER_PUSH_TAG *vpPush;

	vpPush = kzalloc(sizeof(struct SBE_NOTIFIER_PUSH_TAG), GFP_KERNEL);
	if (!vpPush)
		return;

	if (!sbe_ktsk) {
		kfree(vpPush);
		return;
	}

	if (dep_arr_fpsgo) {
		memset(g_dep_arr, 0, sizeof(struct task_info) * FPSGO_MAX_TASK_NUM);
		memcpy(g_dep_arr, dep_arr_fpsgo, sizeof(struct task_info) * FPSGO_MAX_TASK_NUM);
	}

	vpPush->ePushType = SBE_NOTIFIER_FPSGO_CALLBACK_INFO;
	vpPush->tgid = tgid;
	vpPush->pid = pid;
	vpPush->mask = mask;
	vpPush->enhance = blc;
	vpPush->rescue_type = jerk_boost_flag;
	if (dep_arr_fpsgo)
		vpPush->dep_arr = g_dep_arr;

	sbe_queue_work(vpPush);
}

static int sbe_notify_activity_switch(int start, int pid, int lastPid, char *s_name)
{
	struct SBE_NOTIFIER_PUSH_TAG *vpPush;

	vpPush = kzalloc(sizeof(struct SBE_NOTIFIER_PUSH_TAG), GFP_KERNEL);
	if (!vpPush)
		return -ENOMEM;

	if (!sbe_ktsk) {
		kfree(vpPush);
		return -ENOMEM;
	}

	vpPush->ePushType = SBE_NOTIFIER_ACTIVITY_SWITCH;
	vpPush->pid = pid;
	vpPush->tgid = lastPid;
	vpPush->start = start;
	if (s_name)
		memcpy(vpPush->specific_name, s_name, 1000);
	sbe_queue_work(vpPush);

	return 0;
}

static int sbe_notify_get_miniprogram_status(int pid)
{
	return sbe_miniprogram_get_status(pid);
}

/**
 * sbe_set_game_tgid - Record game TGID with state
 * @tgid: Thread group ID to record
 * @enable: Game state (0=disabled, 1=enabled)
 *
 * Records the game TGID and its state using a lock-free round-robin array.
 * Format: high 30 bits = TGID, low 2 bits = state
 *
 * Lock-free implementation:
 * - Uses READ_ONCE/WRITE_ONCE for atomic access
 * - Round-robin replacement when array is full
 * - Safe for concurrent access from multiple contexts
 */
static void sbe_set_game_tgid(int tgid, int enable)
{
	int i;
	u32 stored_record;
	u32 new_record;
	int found = 0;
	int state = enable ? GAME_STATE_ENABLED : GAME_STATE_DISABLED;

	if (tgid <= 0)
		return;

	/* Create new record: high 30 bits = TGID, low 2 bits = state */
	new_record = ((u32)tgid << GAME_TGID_SHIFT) | (state & GAME_STATE_MASK);

	/* First, try to find existing entry for this TGID */
	for (i = 0; i < GAME_TGID_RECORD_SIZE; i++) {
		stored_record = READ_ONCE(game_tgid_records[i]);
		if ((stored_record >> GAME_TGID_SHIFT) == (u32)tgid) {
			/* Found existing entry, update it */
			WRITE_ONCE(game_tgid_records[i], new_record);
			found = 1;
			sbe_trace("[SBE] update game tgid=%d enable=%d at idx=%d", tgid, enable, i);
			break;
		}
	}

	/* If not found, add new entry using round-robin */
	if (!found) {
		int idx = atomic_inc_return(&game_tgid_record_idx) % GAME_TGID_RECORD_SIZE;

		WRITE_ONCE(game_tgid_records[idx], new_record);
		sbe_trace("[SBE] add game tgid=%d enable=%d at idx=%d", tgid, enable, idx);
	}
}

/**
 * sbe_query_is_game_tgid - Query if a TGID is a game
 * @tgid: Thread group ID to query
 *
 * Queries the recorded game TGID array to check if the given TGID
 * is registered as a game and is currently enabled.
 *
 * Return: 1 if TGID is a game and enabled, 0 otherwise
 */
int sbe_query_is_game_tgid(int tgid)
{
	int i;
	u32 stored_record;
	u32 stored_tgid;
	u32 stored_state;

	if (tgid <= 0)
		return 0;

	/* Search for matching TGID (lock-free read) */
	for (i = 0; i < GAME_TGID_RECORD_SIZE; i++) {
		stored_record = READ_ONCE(game_tgid_records[i]);
		stored_tgid = stored_record >> GAME_TGID_SHIFT;
		stored_state = stored_record & GAME_STATE_MASK;

		if (stored_tgid == (u32)tgid && stored_state == GAME_STATE_ENABLED)
			return 1;

	}

	return 0;
}
EXPORT_SYMBOL(sbe_query_is_game_tgid);

/**
 * sbe_notify_game_ctrl_pid_info - Handle GAME_CTRL_PID_INFO notification
 * @tgid: Thread group ID (note: parameter name is 'pid' but actually is tgid)
 * @enable: Game state (0=disabled, 1=enabled)
 *
 * This function is called from perf_ioctl when userspace sends GAME_CTRL_PID_INFO.
 * Note: The parameter is actually TGID, not PID, as per requirement.
 *
 * Unlike sbe_notify_qudeq, this function does NOT queue messages to the workqueue.
 * It directly updates the lock-free game TGID array for immediate effect.
 *
 * Return: 0 on success, negative error code on failure
 */
static int sbe_notify_game_ctrl_pid_info(int tgid, int enable)
{
	sbe_trace("[SBE] game_ctrl_pid_info: tgid=%d enable=%d", tgid, enable);

	/* Directly update the lock-free array without queuing to workqueue */
	sbe_set_game_tgid(tgid, enable);

	return 0;
}

int sbe_get_kthread_tid(void)
{
	return sbe_ktsk ? sbe_ktsk->pid : 0;
}

static int sbe_kthread(void *arg)
{
	while (!kthread_should_stop())
		sbe_notifier_wq_cb();

	return 0;
}

static int __init sbe_init(void)
{
	hrtimer_setup(&sbe_recycle_hrt, &sbe_prepare_do_recycle,
			CLOCK_MONOTONIC, HRTIMER_MODE_REL);
	hrtimer_start(&sbe_recycle_hrt, ktime_set(0, NSEC_PER_SEC), HRTIMER_MODE_REL);

	sbe_ktsk = kthread_create(sbe_kthread, NULL, "sbe_kthread");
	if (sbe_ktsk == NULL)
		return -EFAULT;
	wake_up_process(sbe_ktsk);

	sbe_notify_rescue_fp = sbe_notify_rescue;
	sbe_notify_hwui_frame_hint_fp = sbe_notify_hwui_frame_hint;
	sbe_notify_webview_policy_fp = sbe_notify_webview_policy;
	sbe_consistency_policy_fp = sbe_consistency_policy;
	sbe_set_sbb_fp = sbe_notify_set_sbb;
	sbe_notify_activity_switch_fp = sbe_notify_activity_switch;
	sbe_notify_get_miniprogram_status_fp = sbe_notify_get_miniprogram_status;
	sbe_notify_vsync_fp = sbe_notify_vsync;
	sbe_notify_ux_buffer_count_fp = sbe_notify_ux_buffer_count;
	sbe_notify_qudeq_fp = sbe_notify_qudeq;
	sbe_notify_game_ctrl_pid_info_fp = sbe_notify_game_ctrl_pid_info;
#if IS_ENABLED(CONFIG_DEVICE_MODULES_DRM_MEDIATEK)
	drm_register_fps_chg_callback(sbe_receive_display_rate);
#endif

	sbe_init_ux_engine_ctrl();

	sbe_sysfs_init();
	sbe_base_init();
	sbe_cpu_ctrl_init();
	sbe_frame_rescue_init();

	return 0;
}

static void __exit sbe_exit(void)
{
	if (sbe_ktsk)
		kthread_stop(sbe_ktsk);

#if IS_ENABLED(CONFIG_DEVICE_MODULES_DRM_MEDIATEK)
	drm_unregister_fps_chg_callback(sbe_receive_display_rate);
#endif

	sbe_cpu_ctrl_exit();
	sbe_base_exit();
	sbe_sysfs_exit();
	sbe_frame_rescue_exit();
}

module_init(sbe_init);
module_exit(sbe_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("MediaTek Scenario Boost Engine");
MODULE_AUTHOR("MediaTek Inc.");
