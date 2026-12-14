// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2024 MediaTek Inc.
 *
 * SBE WebView TopN thread dynamic VIP + uclamp boost
 *
 * During WebView scrolling, identifies the TOP N most active threads
 * (by runtime delta in a 500ms sampling window) across APP + sandbox
 * processes, and applies differentiated VIP + dynamic uclamp boost.
 */

#include <linux/module.h>
#include <linux/sched.h>
#include <linux/sched/topology.h>
#include <linux/sched/task.h>
#include <uapi/linux/sched/types.h>
#include <linux/slab.h>
#include <linux/vmalloc.h>
#include <linux/rcupdate.h>
#include <linux/math64.h>
#include <linux/string.h>
#include <linux/cgroup.h>

/*
 * VIP priority levels (from eas/vip.h enum).
 * We cannot include <eas/vip.h> directly because it pulls in
 * scheduler-internal common.h which requires symbols not available
 * in out-of-tree modules.
 */
#define SBE_WV_VIP_PRIO_WORKER  0  /* WORKER_VIP */
#define SBE_WV_VIP_PRIO_VVIP    4  /* VVIP */

#include "sbe_base.h"
#include "sbe_usedext.h"
#include "sbe_wv.h"
#include "sbe_cpu_ctrl.h"
#include "vip_engine/vip_engine_main.h"
#include "fpsgo_frame_info.h"

/* Module parameters */
static int sbe_wv_enable = 1;
static int sbe_wv_eval_frames = 60;
static int sbe_wv_min_scroll_ms = 300;
static int sbe_wv_uclamp_mode;		/* 0=dynamic, 1=fixed */
static int sbe_wv_uclamp_fixed = 512;
static int sbe_wv_uclamp_floor = 320;
static int sbe_wv_uclamp_ceil = 900;
static int sbe_wv_unboost_threshold = 205;	/* ~20% of 1024 max capacity */
static int sbe_wv_max_boost_ms = 5000;
static int sbe_wv_tier1_loading_pct = 20;	/* Tier1 threshold (webview) */
static int sbe_wv_tier1_loading_pct_mp = 5;	/* Tier1 threshold (mini-program) */
static int sbe_wv_tier2_loading_pct = 10;	/* Tier2 threshold */
static int sbe_wv_tier3_uclamp_min = 50;	/* Tier3: below this, skip uclamp (VIP only) */
static int sbe_wv_duration_pct = 70;		/* duration scaling factor (%), auto-adjusted */
static int sbe_wv_duration_min = 20;		/* duration_pct lower bound */
static int sbe_wv_duration_max = 80;		/* duration_pct upper bound */
static int sbe_wv_target_loading_pct = 65;	/* target Tier1 loading for feedback */
static int sbe_wv_duration_step = 5;		/* adjustment step per evaluation */
static int sbe_wv_uclamp_max = 100;		/* Tier1 uclamp_max (0-100 → mapped to 0-1024) */

module_param(sbe_wv_enable, int, 0644);
module_param(sbe_wv_eval_frames, int, 0644);
module_param(sbe_wv_min_scroll_ms, int, 0644);
module_param(sbe_wv_uclamp_mode, int, 0644);
module_param(sbe_wv_uclamp_fixed, int, 0644);
module_param(sbe_wv_uclamp_floor, int, 0644);
module_param(sbe_wv_uclamp_ceil, int, 0644);
module_param(sbe_wv_unboost_threshold, int, 0644);
module_param(sbe_wv_max_boost_ms, int, 0644);
module_param(sbe_wv_tier1_loading_pct, int, 0644);
module_param(sbe_wv_tier1_loading_pct_mp, int, 0644);
module_param(sbe_wv_tier2_loading_pct, int, 0644);
module_param(sbe_wv_tier3_uclamp_min, int, 0644);
module_param(sbe_wv_duration_pct, int, 0644);
module_param(sbe_wv_duration_min, int, 0644);
module_param(sbe_wv_duration_max, int, 0644);
module_param(sbe_wv_target_loading_pct, int, 0644);
module_param(sbe_wv_duration_step, int, 0644);
module_param(sbe_wv_uclamp_max, int, 0644);

#define sbe_wv_min_scroll_ns ((u64)sbe_wv_min_scroll_ms * NSEC_PER_MSEC)
#define SBE_WV_PREFER_CPUS	0xf8	/* CPU3~7 big core prefer mask */

/* Skip list: threads that should never be tracked/boosted by TopN */
static const char * const sbe_wv_skip_list[] = {
	"HeapTaskDaemon",
	"FinalizerDaemon",
	"Signal Catcher",
	"Jit thread pool",
	"ReferenceQueueD",
	"GC",
	"perfetto_hprof_",
	"Profile Saver",
	"FramePolicy",
	"RenderThread",
	NULL
};

/*
 * Priority list: WebView-related threads collected first to guarantee slots.
 * Covers both standard Chrome/WebView and custom-kernel browsers.
 * Substring match — e.g., "Chrome_" matches Chrome_InProcGp, Chrome_ChildIOT, etc.
 *
 * NOTE: RenderThread and UI thread (main thread) are excluded — they are
 * already managed by FPSGO BLC and should not be double-boosted by TopN.
 */
static const char * const sbe_wv_priority_list[] = {
	"CrRendererMain",
	"Compositor",
	"VizCompositorTh",
	"VizGpuMain",
	"Chrome_",
	"ThreadPoolForeg",
	"CrGpuMain",
	"Renderer",
	NULL
};

static int sbe_wv_skip_thread(const char *comm)
{
	int i;

	for (i = 0; sbe_wv_skip_list[i]; i++) {
		if (strstr(comm, sbe_wv_skip_list[i]))
			return 1;
	}
	return 0;
}

static int sbe_wv_is_priority_thread(const char *comm)
{
	int i;

	for (i = 0; sbe_wv_priority_list[i]; i++) {
		if (strstr(comm, sbe_wv_priority_list[i]))
			return 1;
	}
	return 0;
}

/* --- Global boosted tid tracking --- */

/*
 * Global array for cross-render_info queries (e.g., sbe_get_fpsgo_info,
 * update_fpsgo_hint_param) that don't have access to a specific render_info.
 * Protected by sbe_tree_lock (same as all sbe_wv operations).
 */
#define SBE_WV_GLOBAL_BOOSTED_MAX SBE_WV_BOOST_MAX
static pid_t sbe_wv_global_boosted[SBE_WV_GLOBAL_BOOSTED_MAX];
static int sbe_wv_global_boosted_count;

static void sbe_wv_global_add(pid_t tid)
{
	if (sbe_wv_global_boosted_count < SBE_WV_GLOBAL_BOOSTED_MAX)
		sbe_wv_global_boosted[sbe_wv_global_boosted_count++] = tid;
}

static void sbe_wv_global_remove(pid_t tid)
{
	int i;

	for (i = 0; i < sbe_wv_global_boosted_count; i++) {
		if (sbe_wv_global_boosted[i] == tid) {
			sbe_wv_global_boosted[i] =
				sbe_wv_global_boosted[--sbe_wv_global_boosted_count];
			return;
		}
	}
}

/* --- uclamp set/reset (pure sched_setattr, no binder inheritance) --- */

static void sbe_wv_set_uclamp(pid_t tid, int uclamp_min, int uclamp_max)
{
	struct task_struct *p;
	struct sched_attr attr = {};

	rcu_read_lock();
	p = find_task_by_vpid(tid);
	if (p)
		get_task_struct(p);
	rcu_read_unlock();

	if (!p)
		return;

	attr.sched_policy = p->policy;
	attr.sched_flags = SCHED_FLAG_KEEP_ALL | SCHED_FLAG_UTIL_CLAMP;
	attr.sched_util_min = uclamp_min;
	attr.sched_util_max = uclamp_max;
	if (p->policy == SCHED_FIFO || p->policy == SCHED_RR)
		attr.sched_priority = p->rt_priority;

	sched_setattr_nocheck(p, &attr);
	put_task_struct(p);
}

static void sbe_wv_reset_uclamp(pid_t tid)
{
	sbe_wv_set_uclamp(tid, 0, 1024);
}

/* --- Boost apply / release --- */

static void sbe_wv_apply_boost(struct sbe_wv_boost_info *info)
{
	int uclamp_max = 1024;

#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
	set_vip_ctrl_node(info->tid, info->vip_level, 12, 2);
#endif
	if (info->tier == 1) {
		uclamp_max = clamp(sbe_wv_uclamp_max * 1024 / 100, 0, 1024);
		set_task_ls_prefer_cpus(info->tid, SBE_WV_PREFER_CPUS);
		sbe_systrace_c(info->tid, 0, info->uclamp_min, "[wv]uclamp_t1");
	} else if (info->tier == 2) {
		set_task_ls_prefer_cpus(info->tid, SBE_PREFER_NONE);
	}
	if (info->uclamp_min > 0)
		sbe_wv_set_uclamp(info->tid, info->uclamp_min, uclamp_max);

	fpsgo_other2comp_set_no_boost_info(1, info->tid, 1);
	sbe_wv_global_add(info->tid);
}

static void sbe_wv_release_one(struct sbe_wv_boost_info *info)
{
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
	unset_vip_ctrl_node(info->tid, info->vip_level, 2);
#endif
	if (info->uclamp_min > 0)
		sbe_wv_reset_uclamp(info->tid);
	if (info->tier == 1) {
		unset_task_ls_prefer_cpus(info->tid);
		sbe_systrace_c(info->tid, 0, 0, "[wv]uclamp_t1");
	} else if (info->tier == 2) {
		unset_task_ls_prefer_cpus(info->tid);
	}

	fpsgo_other2comp_set_no_boost_info(1, info->tid, 0);
	sbe_wv_global_remove(info->tid);
}

static void sbe_wv_save_last_uclamp(struct sbe_wv_ctrl *ctrl)
{
	int i, j;

	for (i = 0; i < ctrl->track_count; i++)
		ctrl->thread_pool[i].last_uclamp = 0;

	for (i = 0; i < ctrl->boost_count; i++) {
		if (!ctrl->boosted[i].boosted || ctrl->boosted[i].uclamp_min <= 0)
			continue;
		for (j = 0; j < ctrl->track_count; j++) {
			if (ctrl->thread_pool[j].tid == ctrl->boosted[i].tid) {
				ctrl->thread_pool[j].last_uclamp =
					ctrl->boosted[i].uclamp_min;
				break;
			}
		}
	}
}

static void sbe_wv_release_boost(struct sbe_wv_ctrl *ctrl)
{
	int i;

	for (i = 0; i < ctrl->boost_count; i++) {
		if (ctrl->boosted[i].boosted) {
			sbe_wv_release_one(&ctrl->boosted[i]);
			ctrl->boosted[i].boosted = 0;
		}
	}
	ctrl->boost_count = 0;
}

/* --- uclamp computation (dual-mode) --- */


/* --- Thread snapshot --- */

#define SBE_WV_TOP_APP_GRP_ID  4
#define SBE_WV_FOREGROUND_GRP_ID  6

#if IS_ENABLED(CONFIG_CGROUP_SCHED)
static bool sbe_wv_is_top_app(struct task_struct *t)
{
	struct cgroup_subsys_state *css;

	css = task_css(t, cpu_cgrp_id);
	if (css && (css->id == SBE_WV_TOP_APP_GRP_ID ||
		    css->id == SBE_WV_FOREGROUND_GRP_ID))
		return true;
	return false;
}
#else
static inline bool sbe_wv_is_top_app(struct task_struct *t)
{
	return true;
}
#endif

/*
 * Collect threads from a process into thread_pool with priority-first ordering.
 * priority_only=1: collect only priority threads (guaranteed slots).
 * priority_only=0: collect only non-priority threads (fill remaining slots).
 * Returns updated count.
 */
static int sbe_wv_collect_thread(struct sbe_wv_ctrl *ctrl, int count,
				pid_t tgid, struct task_struct *t,
				int priority_only)
{
	if (count < 0 || count >= SBE_WV_MAX_TRACK)
		return count;
	if (sbe_wv_skip_thread(t->comm))
		return count;
	if (priority_only && !sbe_wv_is_priority_thread(t->comm))
		return count;
	if (!priority_only && sbe_wv_is_priority_thread(t->comm))
		return count;
	if (!sbe_wv_is_top_app(t))
		return count;

	ctrl->thread_pool[count].tid = t->pid;
	ctrl->thread_pool[count].tgid = tgid;
	ctrl->thread_pool[count].runtime_start = t->se.sum_exec_runtime;
	strscpy(ctrl->thread_pool[count].comm, t->comm, TASK_COMM_LEN);
	return count + 1;
}

static int sbe_wv_collect_app_process(struct sbe_wv_ctrl *ctrl, int count,
				     pid_t tgid, struct task_struct *leader,
				     int priority_only)
{
	struct task_struct *t;

	for_each_thread(leader, t) {
		if (count >= SBE_WV_MAX_TRACK)
			break;
		if (t == leader)
			continue;
		count = sbe_wv_collect_thread(ctrl, count, tgid, t, priority_only);
	}
	return count;
}

static int sbe_wv_collect_sandbox_process(struct sbe_wv_ctrl *ctrl, int count,
					 pid_t tgid, struct task_struct *leader,
					 int priority_only)
{
	struct task_struct *t;

	/* Collect leader explicitly (may be CrRendererMain) */
	count = sbe_wv_collect_thread(ctrl, count, tgid, leader, priority_only);

	for_each_thread(leader, t) {
		if (count >= SBE_WV_MAX_TRACK)
			break;
		if (t == leader)
			continue;
		count = sbe_wv_collect_thread(ctrl, count, tgid, t, priority_only);
	}
	return count;
}

/*
 * Collect threads from all sandbox processes into thread_pool.
 * Reads the global sandbox array directly. Dead sandboxes are
 * naturally skipped (find_task_by_vpid returns NULL).
 */
static int sbe_wv_collect_all_sandboxes(struct sbe_wv_ctrl *ctrl, int count,
					pid_t app_tgid, int priority_only)
{
	int sandbox_arr[SBE_WF_SANDBOX_MAX] = {0};
	int sandbox_count = 0;
	struct task_struct *task;
	int i;

	sbe_get_wf_sandbox_tgids(sandbox_arr, &sandbox_count, SBE_WF_SANDBOX_MAX);

	for (i = 0; i < sandbox_count && count < SBE_WV_MAX_TRACK; i++) {
		if (sandbox_arr[i] <= 0 || sandbox_arr[i] == app_tgid)
			continue;
		task = find_task_by_vpid(sandbox_arr[i]);
		if (!task)
			continue;
		get_task_struct(task);
		count = sbe_wv_collect_sandbox_process(ctrl, count,
						sandbox_arr[i], task,
						priority_only);
		put_task_struct(task);
	}
	return count;
}

static void sbe_wv_snapshot(struct sbe_render_info *thr)
{
	struct sbe_wv_ctrl *ctrl = thr->wv;
	struct task_struct *task;
	int count = 0;
	int priority_only;

	memset(ctrl->thread_pool, 0, sizeof(ctrl->thread_pool));
	ctrl->sandbox_snapshotted = 0;

	rcu_read_lock();

	/*
	 * Two-pass collection: priority threads first, then others.
	 * Ensures WebView critical threads always get slots even when
	 * total thread count exceeds SBE_WV_MAX_TRACK.
	 */
	for (priority_only = 1; priority_only >= 0 && count < SBE_WV_MAX_TRACK;
			priority_only--) {
		int before_sandbox;

		/* Sandbox processes first — their priority threads
		 * (CrRendererMain, VizGpuMain, Compositor) are the actual
		 * WebView rendering threads and must get slots before APP's
		 * ThreadPoolForeg fills the pool.
		 */
		before_sandbox = count;
		count = sbe_wv_collect_all_sandboxes(ctrl, count,
						thr->tgid, priority_only);
		if (priority_only && count > before_sandbox)
			ctrl->sandbox_snapshotted = 1;

		/* APP process */
		task = find_task_by_vpid(thr->tgid);
		if (task) {
			get_task_struct(task);
			count = sbe_wv_collect_app_process(ctrl, count,
							thr->tgid, task,
							priority_only);
			put_task_struct(task);
		}
	}

	rcu_read_unlock();

	ctrl->track_count = count;
	ctrl->scroll_start_ts = sbe_get_time();
	ctrl->start_ts = ctrl->scroll_start_ts;
	ctrl->active = 1;
	ctrl->decided = 0;
	ctrl->frame_count = 0;
	ctrl->boost_count = 0;
	ctrl->target_fps = thr->target_fps > 0 ? thr->target_fps : 120;
}

/* Delayed sandbox snapshot supplement (priority-first) */
static void sbe_wv_snapshot_sandbox(struct sbe_render_info *thr)
{
	struct sbe_wv_ctrl *ctrl = thr->wv;
	int count = ctrl->track_count;
	int priority_only;

	rcu_read_lock();
	for (priority_only = 1; priority_only >= 0 &&
			count < SBE_WV_MAX_TRACK; priority_only--)
		count = sbe_wv_collect_all_sandboxes(ctrl, count,
						thr->tgid, priority_only);
	rcu_read_unlock();

	{
		int sb_arr[SBE_WF_SANDBOX_MAX] = {0};
		int sb_cnt = 0;

		sbe_get_wf_sandbox_tgids(sb_arr, &sb_cnt, SBE_WF_SANDBOX_MAX);
		sbe_trace("[WV_TOPN] sandbox delayed: added=%d total=%d sandbox=[%d,%d,%d,%d] cnt=%d",
			  count - ctrl->track_count, count,
			  sb_cnt > 0 ? sb_arr[0] : 0,
			  sb_cnt > 1 ? sb_arr[1] : 0,
			  sb_cnt > 2 ? sb_arr[2] : 0,
			  sb_cnt > 3 ? sb_arr[3] : 0,
			  sb_cnt);
	}

	ctrl->track_count = count;
	ctrl->sandbox_snapshotted = 1;
}

/*
 * Re-snapshot for next evaluation window — full re-collection.
 *
 * Rebuilds thread_pool from scratch so that threads created after the
 * initial scroll_start snapshot (e.g., CrRendererMain) get picked up
 * in the next evaluation window.
 */
static void sbe_wv_re_snapshot(struct sbe_render_info *thr,
					unsigned long long ts)
{
	struct sbe_wv_ctrl *ctrl = thr->wv;
	struct task_struct *task;
	int count = 0;
	int priority_only;

	memset(ctrl->thread_pool, 0, sizeof(ctrl->thread_pool));

	rcu_read_lock();
	for (priority_only = 1; priority_only >= 0 && count < SBE_WV_MAX_TRACK;
			priority_only--) {
		/* Sandbox processes first */
		count = sbe_wv_collect_all_sandboxes(ctrl, count,
						thr->tgid, priority_only);

		/* APP process */
		task = find_task_by_vpid(thr->tgid);
		if (task) {
			get_task_struct(task);
			count = sbe_wv_collect_app_process(ctrl, count,
							thr->tgid, task,
							priority_only);
			put_task_struct(task);
		}
	}
	rcu_read_unlock();

	ctrl->track_count = count;
	ctrl->start_ts = ts;
	ctrl->frame_count = 0;
}

/* --- Window evaluation --- */

static int sbe_wv_compute_tiered_uclamp(u64 runtime_delta, u64 duration_ns,
					unsigned long cpu_cap, unsigned long util_avg,
					int tier, pid_t tid, pid_t tgid,
					const char *comm,
					int tid_last_uclamp, int tier_last_uclamp)
{
	int runtime_based, uclamp;
	unsigned long effective_cap;

	if (sbe_wv_uclamp_mode == 1)
		return clamp(sbe_wv_uclamp_fixed, 0, 1024);

	if (duration_ns == 0)
		return 0;

	/*
	 * Determine effective cpu_cap for rt_based calculation:
	 *   1. Thread's own last_uclamp (most accurate, thread was boosted last round)
	 *   2. Tier-level last_uclamp (same tier's max from last round)
	 *   3. Fallback: use arch cpu_cap for all tiers
	 */
	if (tid_last_uclamp > 0)
		effective_cap = tid_last_uclamp;
	else if (tier_last_uclamp > 0)
		effective_cap = tier_last_uclamp;
	else
		effective_cap = cpu_cap;

	runtime_based = (int)div64_u64(runtime_delta * effective_cap, duration_ns);
	uclamp = max_t(int, runtime_based, util_avg);

	if (tier == 1)
		uclamp = clamp(uclamp, sbe_wv_uclamp_floor, sbe_wv_uclamp_ceil);
	else
		uclamp = clamp(uclamp, 0, sbe_wv_uclamp_ceil);

	sbe_trace("[WV_TOPN] calc: tid=%d comm=%s T%d loading=%llu%% rt=%d pelt=%lu uc=%d cap=%lu win=%llums",
			tid, comm, tier,
			div64_u64(runtime_delta * 100, duration_ns),
			runtime_based, util_avg, uclamp, effective_cap,
			div_u64(duration_ns, 1000000));

	return uclamp;
}

static void sbe_wv_evaluate(struct sbe_render_info *thr, unsigned long long ts)
{
	struct sbe_wv_ctrl *ctrl = thr->wv;
	struct task_struct *tsk;
	u64 wall_duration_ns;	/* real wall-clock duration for loading calculation */
	u64 eff_duration_ns;	/* scaled duration for uclamp calculation */
	int i, j;
	int tier1_count = 0, tier2_count = 0;
	unsigned int tier1_max_loading = 0;

	wall_duration_ns = ts - ctrl->start_ts;
	if (wall_duration_ns == 0)
		return;

	/* Effective duration for uclamp: scaled by duration_pct */
	eff_duration_ns = div_u64(wall_duration_ns * sbe_wv_duration_pct, 100);

	/* Step 1: Read current runtime + PELT, compute delta */
	rcu_read_lock();
	for (i = 0; i < ctrl->track_count; i++) {
		tsk = find_task_by_vpid(ctrl->thread_pool[i].tid);
		if (tsk && tsk->tgid == ctrl->thread_pool[i].tgid &&
		    sbe_wv_is_top_app(tsk)) {
			u64 cur = tsk->se.sum_exec_runtime;

			ctrl->thread_pool[i].runtime_delta =
				(cur > ctrl->thread_pool[i].runtime_start) ?
				(cur - ctrl->thread_pool[i].runtime_start) : 0;
			ctrl->thread_pool[i].util_avg =
				READ_ONCE(tsk->se.avg.util_avg);
			ctrl->thread_pool[i].cpu_cap =
				arch_scale_cpu_capacity(task_cpu(tsk));
		} else {
			ctrl->thread_pool[i].runtime_delta = 0;
			ctrl->thread_pool[i].util_avg = 0;
			ctrl->thread_pool[i].cpu_cap = 0;
		}
	}
	rcu_read_unlock();

	/* Step 2: Full sort by runtime_delta descending */
	for (i = 0; i < ctrl->track_count - 1; i++) {
		int max_idx = i;

		for (j = i + 1; j < ctrl->track_count; j++) {
			if (ctrl->thread_pool[j].runtime_delta >
					ctrl->thread_pool[max_idx].runtime_delta)
				max_idx = j;
		}
		if (max_idx != i) {
			struct sbe_wv_thread_stat tmp = ctrl->thread_pool[i];

			ctrl->thread_pool[i] = ctrl->thread_pool[max_idx];
			ctrl->thread_pool[max_idx] = tmp;
		}
		/* Stop sorting once we hit zero-runtime threads */
		if (ctrl->thread_pool[i].runtime_delta == 0)
			break;
	}

	/* Log priority threads with non-zero loading */
	for (i = 0; i < ctrl->track_count; i++) {
		unsigned int prio_loading;

		if (ctrl->thread_pool[i].runtime_delta == 0)
			break;
		if (!sbe_wv_is_priority_thread(ctrl->thread_pool[i].comm))
			continue;
		prio_loading = (unsigned int)div64_u64(
			ctrl->thread_pool[i].runtime_delta * 100, wall_duration_ns);
		if (prio_loading == 0)
			continue;
		sbe_trace("[WV_TOPN] prio: tgid=%d tid=%d comm=%s loading=%u%% pelt=%lu",
				ctrl->thread_pool[i].tgid,
				ctrl->thread_pool[i].tid,
				ctrl->thread_pool[i].comm,
				prio_loading,
				ctrl->thread_pool[i].util_avg);
	}

	/* Step 3: Tiered assignment */
	ctrl->boost_count = 0;
	{
	int t1_loading_thr = (thr->render_type & (1 << SBE_PAGE_MINI_PROGRAM)) ?
		sbe_wv_tier1_loading_pct_mp : sbe_wv_tier1_loading_pct;

	for (i = 0; i < ctrl->track_count; i++) {
		unsigned int loading_pct;
		int tier, uclamp, vip_level;

		if (ctrl->thread_pool[i].runtime_delta == 0)
			break;
		if (ctrl->boost_count >= SBE_WV_BOOST_MAX)
			break;

		loading_pct = (unsigned int)div64_u64(
			ctrl->thread_pool[i].runtime_delta * 100, wall_duration_ns);

		/* Determine tier */
		if (loading_pct >= t1_loading_thr &&
		    tier1_count < SBE_WV_TIER1_MAX) {
			tier = 1;
			tier1_count++;
			if (loading_pct > tier1_max_loading)
				tier1_max_loading = loading_pct;
			vip_level = SBE_WV_VIP_PRIO_VVIP;
		} else if (loading_pct >= sbe_wv_tier2_loading_pct &&
			   tier2_count < SBE_WV_TIER2_MAX) {
			tier = 2;
			tier2_count++;
			vip_level = SBE_WV_VIP_PRIO_WORKER;
		} else {
			/* Tier 3: no boost from sbe_wv */
			continue;
		}

		/* Compute uclamp with tier-appropriate cap */
		uclamp = sbe_wv_compute_tiered_uclamp(
			ctrl->thread_pool[i].runtime_delta, eff_duration_ns,
			ctrl->thread_pool[i].cpu_cap,
			ctrl->thread_pool[i].util_avg, tier,
			ctrl->thread_pool[i].tid,
			ctrl->thread_pool[i].tgid,
			ctrl->thread_pool[i].comm,
			ctrl->thread_pool[i].last_uclamp,
			(tier == 1) ? ctrl->tier1_last_uclamp :
				      ctrl->tier2_last_uclamp);

		/* Skip T1 if below unboost threshold (T2 already passed loading gate) */
		if (tier == 1 && uclamp <= sbe_wv_unboost_threshold)
			continue;

		ctrl->boosted[ctrl->boost_count].tid = ctrl->thread_pool[i].tid;
		strscpy(ctrl->boosted[ctrl->boost_count].comm,
			ctrl->thread_pool[i].comm, TASK_COMM_LEN);
		ctrl->boosted[ctrl->boost_count].vip_level = vip_level;
		ctrl->boosted[ctrl->boost_count].uclamp_min = uclamp;
		ctrl->boosted[ctrl->boost_count].tier = tier;

		sbe_wv_apply_boost(&ctrl->boosted[ctrl->boost_count]);
		ctrl->boosted[ctrl->boost_count].boosted = 1;
		ctrl->boost_count++;

		sbe_trace("[WV_TOPN] T%d[%d]: tgid=%d tid=%d comm=%s loading=%u%% uclamp=%d vip=%d",
				tier, ctrl->boost_count - 1, ctrl->thread_pool[i].tgid,
				ctrl->thread_pool[i].tid, ctrl->thread_pool[i].comm,
				loading_pct, uclamp, vip_level);
	}
	}

	/* Save tier-level last_uclamp (max of each tier) for next evaluation */
	ctrl->tier1_last_uclamp = 0;
	ctrl->tier2_last_uclamp = 0;
	for (i = 0; i < ctrl->boost_count; i++) {
		if (ctrl->boosted[i].tier == 1 &&
		    ctrl->boosted[i].uclamp_min > ctrl->tier1_last_uclamp)
			ctrl->tier1_last_uclamp = ctrl->boosted[i].uclamp_min;
		else if (ctrl->boosted[i].tier == 2 &&
			 ctrl->boosted[i].uclamp_min > ctrl->tier2_last_uclamp)
			ctrl->tier2_last_uclamp = ctrl->boosted[i].uclamp_min;
	}

	/*
	 * Feedback: asymmetric adjustment.
	 * Decrease (boost more) is easier to trigger than increase (boost less).
	 * This biases toward performance over power.
	 */
	if (tier1_count > 0 && sbe_wv_target_loading_pct > 0) {
		if (tier1_max_loading > sbe_wv_target_loading_pct + sbe_wv_duration_step)
			sbe_wv_duration_pct -= sbe_wv_duration_step;
		else if (tier1_max_loading < sbe_wv_target_loading_pct - 2 * sbe_wv_duration_step)
			sbe_wv_duration_pct += sbe_wv_duration_step;
		sbe_wv_duration_pct = clamp(sbe_wv_duration_pct,
					    sbe_wv_duration_min, sbe_wv_duration_max);
	}

	sbe_trace("[WV_TOPN] eval: t1=%d t2=%d tot=%d t1cap=%d t2cap=%d load=%u%% dur=%d tracks=%d",
			tier1_count, tier2_count, ctrl->boost_count,
			ctrl->tier1_last_uclamp, ctrl->tier2_last_uclamp,
			tier1_max_loading, sbe_wv_duration_pct,
			ctrl->track_count);
}

/* --- Predict boost from cache --- */

static void sbe_wv_predict_boost(struct sbe_render_info *thr)
{
	struct sbe_wv_ctrl *ctrl = thr->wv;
	struct sbe_wv_boost_info *boost_info;
	struct sbe_wv_boost_info *cached;
	int i, j;

	if (!ctrl->cache.valid || ctrl->cache.count <= 0)
		return;

	for (i = 0; i < ctrl->cache.count &&
			ctrl->boost_count < SBE_WV_CACHE_MAX; i++) {
		cached = &ctrl->cache.entries[i];

		for (j = 0; j < ctrl->track_count; j++) {
			if (ctrl->thread_pool[j].tid != cached->tid)
				continue;
			break;
		}
		if (j >= ctrl->track_count)
			continue;

		boost_info = &ctrl->boosted[ctrl->boost_count];
		memcpy(boost_info, cached, sizeof(*boost_info));
		boost_info->boosted = 0;
		sbe_wv_apply_boost(boost_info);
		boost_info->boosted = 1;
		ctrl->boost_count++;

		sbe_trace("[WV_TOPN] predict: tid=%d comm=%s tier=%d vip=%d uclamp=%d",
				boost_info->tid, boost_info->comm, boost_info->tier,
				boost_info->vip_level, boost_info->uclamp_min);
	}
}

/* --- Public API --- */

void sbe_wv_on_scroll_start(struct sbe_render_info *thr)
{
	if (!sbe_wv_enable)
		return;

	if (!thr->wv) {
		thr->wv = vzalloc(sizeof(*thr->wv));
		if (!thr->wv)
			return;
	}

	/* Release any residual boost from previous scroll (if scroll_end was missed) */
	if (thr->wv->active && thr->wv->boost_count > 0)
		sbe_wv_release_boost(thr->wv);

	sbe_wv_snapshot(thr);

	if (thr->wv->cache.valid)
		sbe_wv_predict_boost(thr);

	{
		int sb_arr[SBE_WF_SANDBOX_MAX] = {0};
		int sb_cnt = 0;

		sbe_get_wf_sandbox_tgids(sb_arr, &sb_cnt, SBE_WF_SANDBOX_MAX);
		sbe_trace("[WV_TOPN] start: tgid=%d threads=%d fps=%d dur_pct=%d sandbox=[%d,%d,%d,%d] cnt=%d",
				thr->tgid, thr->wv->track_count,
				thr->wv->target_fps, sbe_wv_duration_pct,
				sb_cnt > 0 ? sb_arr[0] : 0,
				sb_cnt > 1 ? sb_arr[1] : 0,
				sb_cnt > 2 ? sb_arr[2] : 0,
				sb_cnt > 3 ? sb_arr[3] : 0,
				sb_cnt);
	}
}

void sbe_wv_on_queue_buffer(struct sbe_render_info *thr, unsigned long long ts)
{
	struct sbe_wv_ctrl *ctrl = thr->wv;
	unsigned long long elapsed;

	if (!ctrl || !ctrl->active || ctrl->track_count <= 0)
		return;

	/* Safety timeout: force release if scroll end is lost.
	 * Guard ts > scroll_start_ts: first QBs after scroll start may carry
	 * timestamps from frames rendered BEFORE scroll started.
	 *
	 * Preserve cache: save current boosted[] to cache before releasing,
	 * so next scroll can still predict-boost (avoid cold start after
	 * long continuous scrolls that exceed max_boost_ms).
	 */
	if (ts > ctrl->scroll_start_ts &&
	    (ts - ctrl->scroll_start_ts) > (u64)sbe_wv_max_boost_ms * NSEC_PER_MSEC) {
		int i;

		sbe_trace("[WV_TOPN] timeout: force release after %dms",
				sbe_wv_max_boost_ms);

		/* Save Tier 1+2 cache before release (same as scroll_end) */
		ctrl->cache.count = 0;
		for (i = 0; i < ctrl->boost_count && ctrl->cache.count < SBE_WV_CACHE_MAX; i++) {
			if (ctrl->boosted[i].tier > 2)
				continue;
			memcpy(&ctrl->cache.entries[ctrl->cache.count],
			       &ctrl->boosted[i], sizeof(struct sbe_wv_boost_info));
			ctrl->cache.count++;
		}
		ctrl->cache.valid = (ctrl->cache.count > 0) ? 1 : 0;

		sbe_wv_release_boost(ctrl);
		ctrl->active = 0;
		ctrl->decided = 0;
		return;
	}

	/* Delayed sandbox snapshot supplement */
	if (!ctrl->sandbox_snapshotted) {
		int sb_arr[SBE_WF_SANDBOX_MAX] = {0};
		int sb_count = 0;

		sbe_get_wf_sandbox_tgids(sb_arr, &sb_count, SBE_WF_SANDBOX_MAX);
		if (sb_count > 0)
			sbe_wv_snapshot_sandbox(thr);
	}

	ctrl->frame_count++;

	/* First evaluation: N frames + minimum duration */
	if (!ctrl->decided) {
		if (ts <= ctrl->start_ts)
			return;
		elapsed = ts - ctrl->start_ts;
		if (ctrl->frame_count >= sbe_wv_eval_frames &&
				elapsed >= sbe_wv_min_scroll_ns) {
			/* Release predict boost before first evaluate to
			 * avoid residual VIP/uclamp on threads that may
			 * not be in the new TOP N.
			 */
			sbe_wv_save_last_uclamp(ctrl);
			sbe_wv_release_boost(ctrl);
			sbe_wv_evaluate(thr, ts);
			ctrl->decided = 1;
			ctrl->last_eval_ts = ts;
			ctrl->frame_count = 0;
		}
		return;
	}

	/* Re-evaluation: every N frames */
	if (ctrl->frame_count >= sbe_wv_eval_frames) {
		sbe_wv_save_last_uclamp(ctrl);
		sbe_wv_release_boost(ctrl);
		sbe_wv_evaluate(thr, ts);	/* evaluate current window first */
		sbe_wv_re_snapshot(thr, ts);	/* then start new window */
		ctrl->last_eval_ts = ts;
		ctrl->frame_count = 0;
	}
}

void sbe_wv_on_scroll_end(struct sbe_render_info *thr)
{
	struct sbe_wv_ctrl *ctrl = thr->wv;
	int i;

	if (!ctrl || !ctrl->active)
		return;

	/* Cache Tier 1+2 for next scroll prediction */
	ctrl->cache.count = 0;
	for (i = 0; i < ctrl->boost_count && ctrl->cache.count < SBE_WV_CACHE_MAX; i++) {
		if (ctrl->boosted[i].tier > 2)
			continue;
		memcpy(&ctrl->cache.entries[ctrl->cache.count],
		       &ctrl->boosted[i], sizeof(struct sbe_wv_boost_info));
		ctrl->cache.count++;
	}
	ctrl->cache.valid = (ctrl->cache.count > 0) ? 1 : 0;

	sbe_wv_release_boost(ctrl);

	{
		int sb_arr[SBE_WF_SANDBOX_MAX] = {0};
		int sb_cnt = 0;

		sbe_get_wf_sandbox_tgids(sb_arr, &sb_cnt, SBE_WF_SANDBOX_MAX);
		sbe_trace("[WV_TOPN] end: cached %d threads sandbox=[%d,%d,%d,%d] cnt=%d",
				ctrl->cache.count,
				sb_cnt > 0 ? sb_arr[0] : 0,
				sb_cnt > 1 ? sb_arr[1] : 0,
				sb_cnt > 2 ? sb_arr[2] : 0,
				sb_cnt > 3 ? sb_arr[3] : 0,
				sb_cnt);
	}

	ctrl->active = 0;
	ctrl->decided = 0;
}

void sbe_wv_free(struct sbe_render_info *thr)
{
	if (thr->wv) {
		sbe_wv_release_boost(thr->wv);
		vfree(thr->wv);
		thr->wv = NULL;
	}
}

/*
 * sbe_wv_is_boosted_tid - check if tid is currently boosted by TopN
 *
 * @thr: render_info to check (per-render_info path), or NULL for global lookup.
 *       When thr is provided and has active wv, checks thr->wv->boosted[].
 *       When thr is NULL (or wv inactive), falls back to global boosted array.
 *
 * Caller must hold sbe_tree_lock.
 */
int sbe_wv_is_boosted_tid(struct sbe_render_info *thr, int tid)
{
	int i;

	/* Per-render_info path (fast, for callers on 5566 render_info) */
	if (thr && thr->wv && thr->wv->active) {
		for (i = 0; i < thr->wv->boost_count; i++) {
			if (thr->wv->boosted[i].tid == tid &&
					thr->wv->boosted[i].boosted)
				return 1;
		}
		return 0;
	}

	/* Global path (for callers without render_info context) */
	for (i = 0; i < sbe_wv_global_boosted_count; i++) {
		if (sbe_wv_global_boosted[i] == tid)
			return 1;
	}
	return 0;
}

