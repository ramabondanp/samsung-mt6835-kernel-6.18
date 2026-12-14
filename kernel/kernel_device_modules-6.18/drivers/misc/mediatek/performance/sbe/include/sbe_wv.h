/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#ifndef _SBE_WV_H_
#define _SBE_WV_H_

#include <linux/types.h>
#include <linux/sched.h>

#define SBE_WV_MAX_TRACK    32
#define SBE_WV_TIER1_MAX     3
#define SBE_WV_TIER2_MAX     3
#define SBE_WV_BOOST_MAX    32	/* max threads that can be boosted across all tiers */
#define SBE_WV_CACHE_MAX     6	/* Tier1 + Tier2 cached for predict */

struct sbe_wv_thread_stat {
	pid_t tid;
	pid_t tgid;
	char comm[TASK_COMM_LEN];
	u64 runtime_start;
	u64 runtime_delta;
	unsigned long util_avg;
	unsigned long cpu_cap;
	int last_uclamp;	/* previous boost uclamp (0 if not previously boosted) */
};

struct sbe_wv_boost_info {
	pid_t tid;
	char comm[TASK_COMM_LEN];
	int vip_level;
	int uclamp_min;
	int tier;		/* 1, 2, or 3 */
	int boosted;
};

struct sbe_wv_cache {
	struct sbe_wv_boost_info entries[SBE_WV_CACHE_MAX];
	int count;
	int valid;
};

struct sbe_wv_ctrl {
	int active;
	int decided;
	int sandbox_snapshotted;
	unsigned long long scroll_start_ts;	/* scroll 开始时间 (超时保护, 不重置) */
	unsigned long long start_ts;		/* 当前评估窗口起点 (re_snapshot 重置) */
	unsigned long long last_eval_ts;
	int frame_count;
	int target_fps;

	struct sbe_wv_thread_stat thread_pool[SBE_WV_MAX_TRACK];
	int track_count;

	struct sbe_wv_boost_info boosted[SBE_WV_BOOST_MAX];
	int boost_count;

	int tier1_last_uclamp;	/* max uclamp from previous Tier 1 threads */
	int tier2_last_uclamp;	/* max uclamp from previous Tier 2 threads */

	struct sbe_wv_cache cache;
};

struct sbe_render_info;

/* Public API - all require sbe_tree_lock held */
void sbe_wv_on_scroll_start(struct sbe_render_info *thr);
void sbe_wv_on_queue_buffer(struct sbe_render_info *thr, unsigned long long ts);
void sbe_wv_on_scroll_end(struct sbe_render_info *thr);
void sbe_wv_free(struct sbe_render_info *thr);

/*
 * sbe_wv_is_boosted_tid - query if tid is currently boosted by TopN
 *
 * Caller must hold sbe_tree_lock.
 * Complexity: O(3), only iterates boosted[] array.
 */
int sbe_wv_is_boosted_tid(struct sbe_render_info *thr, int tid);

#endif /* _SBE_WV_H_ */
