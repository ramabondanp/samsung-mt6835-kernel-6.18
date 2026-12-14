/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2023 MediaTek Inc.
 */
#ifndef __SBE_CPU_CTRL_H__
#define __SBE_CPU_CTRL_H__
#include <linux/rbtree.h>
#include <linux/workqueue.h>
#include <linux/hrtimer.h>
#include <linux/slab.h>

#include "fpsgo_frame_info.h"

/* Forward declaration */
struct sbe_render_info;

#define SBE_AFFNITY_TASK 0
/*define cpu mask, maybe change setting to DTS not here*/
#define SBE_PREFER_NONE 255
#define SBE_PREFER_BIG 192
#define SBE_PREFER_LM 63
#define SBE_PREFER_M 56
#define SBE_PREFER_L 7

//high 16bit for frame status
#define FRAME_MASK 0xFFFF0000
#define FRAME_STATUS_OBTAINVIEW       (1 << 0)
#define FRAME_STATUS_INFLATE          (1 << 1)
#define FRAME_STATUS_INPUT            (1 << 2)
#define FRAME_STATUS_FLING            (1 << 3)
#define FRAME_STATUS_PREFETCHER_FRAME  (1 << 4)
#define FRAME_STATUS_TRAVERSAL_BEGIN  (1 << 5)
#define FRAME_STATUS_MULTI_FRAME      (1 << 6)
#define FRAME_STATUS_SCROLLING        (1 << 7)
#define FRAME_STATUS_HAS_NEXT_FRAME   (1 << 8)
//low 16bit for rescue reason
#define RESCUE_MASK 0x0000FFFF

/*define render loading */
#define RENDER_LOADING_LOW         (1 << 0)
#define RENDER_LOADING_MEDIUM      (1 << 1)
#define RENDER_LOADING_HIGH        (1 << 2)
#define RENDER_LOADING_PEAK        (1 << 3)

struct ux_frame_info {
	unsigned long long frameID;
	unsigned long long start_ts;
	struct rb_node entry;
};

struct ux_rescue_check {
	unsigned long long pid;
	unsigned long long frameID;
	int rescue_type;
	unsigned long long rsc_hint_ts;
	struct hrtimer timer;
	struct work_struct work;
};

struct ux_scroll_info {
	struct list_head queue_list;
	struct list_head frame_list;
	unsigned long long start_ts;
	unsigned long long end_ts;
	unsigned long long dur_ts;
	int enhance;
	int type;

	int checked;
	int rescue_frame_oi_count;
	int rescue_with_perf_mode;
	int *score;

	unsigned long long last_frame_ID;
	unsigned long long timestamp;
	unsigned long long wf_runtime_delta;
};

struct hwui_frame_info{
	int frame_source;
	int is_prefetcher_frame;
	int pid;
	int ownerId;
	struct list_head queue_list;
	unsigned long long frameID;
	unsigned long long start_ts;
	unsigned long long end_ts;
	unsigned long long dur_ts;
	unsigned long long queue_start_ts;
	unsigned long long queue_dur_ts;
	unsigned long long dequeue_start_ts;
	unsigned long long dequeue_dur_ts;
	unsigned long long rsc_start_ts;
	unsigned long long rsc_dur_ts;
	unsigned long long dur_running_ts;
	unsigned long long draw_frame_start_ts;
	unsigned long long do_frame_end_ts;
	unsigned long long frame_start_to_traversal_time;
	unsigned long long running_rescue_dur;

	int display_rate;

	int perf_idx;
	int rescue_reason;
	int enhance;
	int frame_status;
	int cur_frame_step;
	bool overtime;
	int drop;
	bool rescue;
	bool rescue_suc;
	bool promotion;
	int count_rescue;

	/* CPU runtime tracking for sleep time calculation */
	unsigned long long render_cpu_time_start;
	unsigned long long render_cpu_time_end;
	unsigned long long tgid_cpu_time_start;
	unsigned long long tgid_cpu_time_end;

	/* Buffer count at frame end */
	int end_buffer_count;  /* render buffer count recorded at frame_end */

	/* Whether a next frame was requested before this frame ended */
	bool has_next_frame;
};

extern void set_task_basic_vip(int pid);
extern void unset_task_basic_vip(int pid);
extern void set_task_ls_prefer_cpus(int pid, unsigned int cpumask_val);
extern void unset_task_ls_prefer_cpus(int pid);
extern int set_tgid_vip(int tgid);
extern int unset_tgid_vip(int tgid);
extern void turn_on_tgid_vip(void);
extern void turn_off_tgid_vip(void);

extern unsigned int core_ctl_get_policy(void);

void sbe_do_frame_start(struct sbe_render_info *thr, unsigned long long frameid, unsigned long long ts);
void sbe_do_frame_end(struct sbe_render_info *thr, unsigned long long frameid,
		unsigned long long start_ts, unsigned long long end_ts);
void sbe_do_frame_err(struct sbe_render_info *thr, int frame_count,
		unsigned long long frameID,unsigned long long ts);
void sbe_ux_reset(struct sbe_render_info *thr);
void sbe_set_per_task_cap(struct sbe_render_info *thr);
void sbe_set_smart_cap_uclamp(struct sbe_render_info *thr, int boost_delta);
void sbe_unset_smart_cap_uclamp(struct sbe_render_info *thr);
int sbe_set_sbb(int pid, int set, int active_ratio);
void sbe_set_dpt_policy(struct sbe_render_info *thr, int start);
int sbe_get_fpsgo_info(int tgid, int pid, int blc, unsigned long mask,
		int jerk_boost_flag, struct task_info *dep_arr);
void sbe_reset_frame_cap(struct sbe_render_info *thr);
void sbe_notify_fpsgo_do_virtual_boost(int enable, int tgid, int render_tid);
void  __sbe_set_per_task_cap(struct sbe_render_info *thr, int min_cap, int max_cap);
int get_sbe_critical_basic_cap(void);
int get_sbe_sbe_without_dpt_enable(void);
void sbe_core_ctl_ignore_vip_task(struct sbe_render_info *thr, int ignore_enable);
void sbe_force_reset_dpt_policy(void);
void sbe_init_ux(struct sbe_render_info *thr);
void sbe_del_ux(struct sbe_render_info *info);
void reset_hwui_frame_info(struct hwui_frame_info *frame);
struct hwui_frame_info *get_valid_hwui_frame_info_from_pool(struct sbe_render_info *info);
struct hwui_frame_info *get_hwui_frame_info_by_frameid(struct sbe_render_info *info,
		unsigned long long frameid);
extern struct hwui_frame_info *get_hwui_frame_info_by_frameid(struct sbe_render_info *info,
		unsigned long long frameid);
struct hwui_frame_info *insert_hwui_frame_info_from_tmp(struct sbe_render_info *thr,
			struct hwui_frame_info *frame);
extern struct hwui_frame_info *insert_hwui_frame_info_from_tmp(struct sbe_render_info *thr,
			struct hwui_frame_info *frame);

int get_ux_list_length(struct list_head *head);
void clear_ux_info(struct sbe_render_info *thr);
void enqueue_ux_scroll_info(int type, unsigned long long start_ts, struct sbe_render_info *thr);
struct ux_scroll_info *search_ux_scroll_info(unsigned long long ts, struct sbe_render_info *thr);
int sbe_calculate_scroll_info(struct sbe_render_info *thr);
void sbe_ux_scrolling_end(unsigned long long ts, struct sbe_render_info *thr);
void sbe_ux_scrolling_start(int type, unsigned long long start_ts,
			    struct sbe_render_info *thr);
void sbe_ux_update_scroll_policy(struct sbe_render_info *thr, int start);
void update_fpsgo_hint_param(int scrolling, int tgid);

void sbe_delete_frame_info(struct sbe_render_info *thr, struct ux_frame_info *info);
struct ux_frame_info *sbe_search_and_add_frame_info(struct sbe_render_info *thr,
		unsigned long long frameID, unsigned long long start_ts, int action);
int sbe_count_frame_info(struct sbe_render_info *thr, int target);
void sbe_boost_non_hwui_policy(struct sbe_render_info *thr, int set_vip);
void sbe_set_ux_general_policy(int scrolling, unsigned long ux_mask);
int get_ux_general_policy(void);
void sbe_enable_vip_sitch(int start, int tgid);
void sbe_reset_deplist_task_priority(struct sbe_render_info *thr);
void sbe_set_group_dvfs(int start);
void sbe_set_gas_policy(int start);
void update_ux_general_policy(void);
void sbe_set_deplist_policy(struct sbe_render_info *thr, int policy);

struct ux_scroll_info *get_latest_ux_scroll_info(struct sbe_render_info *thr);
void update_hwui_frame_info(struct sbe_render_info *info,
		struct hwui_frame_info *frame, unsigned long long id,
		unsigned long long start_ts, unsigned long long end_ts,
		unsigned long long rsc_start_ts, unsigned long long rsc_end_ts,
		int rescue_reason);
extern void update_hwui_frame_info(struct sbe_render_info *info,
		struct hwui_frame_info *frame, unsigned long long id,
		unsigned long long start_ts, unsigned long long end_ts,
		unsigned long long rsc_start_ts, unsigned long long rsc_end_ts,
		int rescue_reason);
void sbe_do_rescue(struct sbe_render_info *thr, int start, int enhance,
		int rescue_type, unsigned long long rescue_target, unsigned long long frame_id);
void sbe_do_rescue_legacy(struct sbe_render_info *thr, int start, int enhance,
		unsigned long long frame_id);

int sbe_get_perf(void);
int sbe_get_rescue_enhance(void);
int sbe_get_render_loading(void);
int sbe_query_render_loading_by_pid(int pid);
int get_sbe_disable_runnable_util_est_status(void);
int get_sbe_extra_sub_en_deque_enable(void);
unsigned long long get_sbe_extra_sub_deque_margin_time(void);
void fbt_ux_set_perf(int cur_pid, int cur_blc);
void sbe_set_global_sbe_dy_enhance(int cur_pid, int cur_dy_enhance);
void sbe_set_global_render_loading(int cur_pid, int cur_loading);
void sbe_register_jank_cb(unsigned long mask);
void sbe_notify_ux_jank_detection(bool enable, int tgid, int pid, unsigned long mask,
					struct sbe_render_info *sbe_thr, unsigned long long buf_id);
void sbe_set_affinity_on_scrolling(int pid, int r_cpu_mask);
void sbe_set_task_ls(int pid, int set, unsigned int prefer_type);
void sbe_set_curr_thread_info(int pid, unsigned long long identifier);
void receive_jank_detection(int perf, int tgid, int pid, unsigned long long frameid);
void sbe_notify_ai_frame_hint(int frame_start, int capacity_area, struct sbe_render_info *thr,
							unsigned long long frameid);
int sbe_query_cur_buffer_count(struct sbe_render_info *thr);
void fpsgo_ai_boost(struct sbe_render_info *thr, int start, int boost, int frame_id);
void sbe_notify_ai_do_boost(struct sbe_render_info *thr, int start,
							int rescue_type, int boost, int frame_id);
int sbe_switch_ai_clear_boost_info(struct sbe_render_info *thr);
#if IS_ENABLED(CONFIG_ARM64)
int updata_smart_launch_capacity_tb(void);
int findBestFitNumTabIdx(int *numbers, int size, int target);
int sbe_notify_smart_launch_algorithm(int feedback_time, int target_time,
			int pre_opp, int ration);
int init_smart_launch_capacity_tb(int cluster_num);
#endif
void init_smart_launch_engine(void);
void destroy_smart_launch_capinfo(void);
void fpsgo2sbe_hint_frameinfo(unsigned long cmd, struct render_frame_info *iter);

extern int group_set_threshold(int grp_id, int val);
extern int group_reset_threshold(int grp_id);
extern void sugov_ignore_idle_cpu_util_enable_set(int value, int input);
extern void set_grp_dvfs_ctrl(int set);
#if IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
extern void flt_ctrl_force_set(int set);
extern void set_rt_task_dpt_pass(int val);
extern void unset_rt_task_dpt_pass(void);
extern void set_flt_coef_ratio_ctrl(int val);
extern int set_all_cpu_flt_margin(int val);
#endif
#if IS_ENABLED(CONFIG_MTK_SCHED_GROUP_AWARE)
extern void group_set_mode(u32 mode);
#endif

int get_sbe_scroll_cnt(void);
extern int get_sbe_scroll_cnt(void);
int get_sbe_dy_rescue_enable(void);
extern int get_sbe_dy_rescue_enable(void);
int nsec_to_100usec(unsigned long long nsec);
extern int nsec_to_100usec(unsigned long long nsec);
int get_sbe_loading_threashold_m(void);
extern int get_sbe_loading_threashold_m(void);
int get_sbe_loading_threashold_h(void);
extern int get_sbe_loading_threashold_h(void);
int get_sbe_loading_threashold_l(void);
extern int get_sbe_loading_threashold_l(void);
int get_sbe_enhance_f(void);
extern int get_sbe_enhance_f(void);
int get_set_deplist_affinity(void);
extern int get_set_deplist_affinity(void);
int get_sbe_affinity_task(void);
extern int get_sbe_affinity_task(void);
int get_sbe_affinity_task_min_cap(void);
int get_sbe_set_deplist_affinity(void);
extern int get_sbe_set_deplist_affinity(void);
extern int get_sbe_affinity_task_min_cap(void);
int get_sbe_dy_frame_threshold(void);
extern int get_sbe_dy_frame_threshold(void);
int get_sbe_dy_max_enhance(void);
extern int get_sbe_dy_max_enhance(void);
int get_ux_list_length(struct list_head *head);
extern int get_ux_list_length(struct list_head *head);

void __exit sbe_cpu_ctrl_exit(void);
int __init sbe_cpu_ctrl_init(void);

#endif /* __SBE_SMART_CAP_H__ */
