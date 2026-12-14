/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#ifndef __SBE_BASE_H__
#define __SBE_BASE_H__

#include <linux/rbtree.h>
#include <linux/vmalloc.h>
#include "sbe_wv.h"

/* Forward declaration */
struct hwui_frame_info;
struct sbe_frame_boost;

#define NSEC_PER_HUSEC 100000
#define TIME_MS_TO_NS  1000000ULL
#define TARGET_UNLIMITED_FPS 240
#define MAX_TASK_NUM 100
#define HWUI_MAX_FRAME_SAME_TIME 8
#define MAX_SBE_SPID_LOADING_SIZE 10
#define MAX_SBE_RECYCLE_IDLE_CNT 5
#define MAX_PROCESS_NAME_LEN 16
#define SBE_DEFAULT_TARGET_FPS 60
#define SBE_HWUI_BUFFER_ID 5566
#define SBE_HWUI_VIRTUAL_BUFFER_ID 11223344
#define SBE_DEFAULT_DEUQUE_MARGIN_TIME_NS 2500000
#define SBE_DEFAULT_DEUQUE_MARGIN_MAX_TIME_NS 8333333
#define SBE_DEFAULT_AFFINITY_TASK_MIN_CAP 7
#define SBE_DEFAULT_AFFINITY_TASK_LOW_THRESHOLD_CAP 30
#define RESCUE_MAX_MONITOR_DROP_ARR_SIZE 10
#define SBE_MAX_WORKTHREAD_CNT 2

#define SBE_MAX_SMAPLE_INTERVAL 500
#define MIN_SMART_CAP 8

#define SBE_TASK_RUNNING (1 << 1)
#define SBE_INVALID_FRAME_ID -10000

#define IS_BIT_SET(mask, bit) (test_bit((bit), &(mask)))

#define CTRL_TYPE_SCROLLING (1 << 1)
#define CTRL_TYPE_ANIM (1 << 2)

enum SBE_HWUI_POLICY {
	DOFRAME_START = 0,
	DRAWFRAME_END,
	DOFRAME_END,
	UPDATE_CRITICAL,
	DRAWFRAME_START,
	RENDER_FRAME_START,
	RENDER_FRAME_END,
	NOTIFY_FRAME_INFO
};

enum SBE_ERROR_STATUS {
	SBE_SUCCESS = 0,
	SBE_INPUT_ERROR,
	SBE_COPY_STR_ERROR,
	SBE_PID_NOT_FIND,
};

enum SBE_TASK_POLICY {
	SBE_TASK_DISABLE = 0,
	SBE_TASK_ENABLE = 1,
};

struct sbe_info {
	int pid;
	int ux_crtl_type;
	int ux_scrolling;
	struct rb_node entry;
};

struct sbe_render_info {
	int pid;
	int tgid;
	int ownerId;

	int workthread_tid[SBE_MAX_WORKTHREAD_CNT];
	int vip_boost_level;
	int workthread_policy_status;

	int hwui_arr_idx;
	int type;
	int scroll_status;
	int ux_blc_next;
	int ux_blc_cur;
	int target_fps;
	int dep_self_ctrl;
	int dep_num;
	int dep_arr[MAX_TASK_NUM];
	int aff_dep_arr[MAX_TASK_NUM];
	int ai_boost;
	int ai_boost_ctl;
	int render_ctrl_type;

	/* sbe rescue */
	int sbe_dy_enhance_f;
	int cur_buffer_count;
	int max_buffer_count;
	int sbe_rescuing_frame_id;
	int sbe_enhance;
	int sbe_rescue_type;
	unsigned int sbe_rescue;
	unsigned long long sbe_rescue_target_time;
	unsigned long long rescue_start_time;
	int queue_count;

	/* scroll policy */
	int user_request_affinity_mask;
	int affinity_task_mask;
	int affinity_task_mask_cnt;
	int calculate_dy_enhance_idx;
	int ux_affinity_task_basic_cap;
	int critical_basic_cap;
	int render_type;
	int is_webfunctor;

	/* WebViewFunctor critical thread active ratio monitoring */
	int wf_sandbox_tgid;	/* sandbox process tgid, 0 = in-process mode */
	int wf_tid_cached;
	int wf_cached_tid_arr[MAX_SBE_SPID_LOADING_SIZE];
	int wf_cached_tid_num;
	unsigned long long wf_monitor_runtime_start[MAX_SBE_SPID_LOADING_SIZE];
	int wf_monitor_spid_num;
	unsigned long long wf_scroll_start_ts;
	int wf_active_ratio_pct;
	int wf_peak_hold_count;
	unsigned long long wf_last_runtime_delta;

	int core_ctl_ignore_vip_task;
	int fpsgo_critical_flag;
	int dpt_policy_enable;
	int dpt_bypass_task_flag;

	unsigned long long buffer_id;
	unsigned long long frame_time;
	unsigned long long target_time;
	unsigned long long target_time_ns;

	unsigned long long t_last_start;
	unsigned long long latest_use_ts;
	struct list_head scroll_list;
	struct rb_root ux_frame_info_tree;
	struct rb_node entry;
	struct mutex ux_mlock;
	struct hwui_frame_info *tmp_hwui_frame_info_arr[HWUI_MAX_FRAME_SAME_TIME];

	long long cur_frame_id;//cur ui/render running frame id
	long long last_frame_id;//already frame end
	long long overlap_frame_id;
	unsigned long long last_frame_end_time;
	unsigned long long ema_running_time;
	unsigned long long raw_running_time;

	/* loading detect */
	int dy_compute_rescue;
	int loading_type;                /* Current loading type (final output after stability filter) */
	int loading_detect;              /* Enable flag: 1=active, 0=disabled */
	int loading_type_raw;            /* Previous raw loading type (before stability filter) */
	int loading_type_confirm_count;  /* Confirmation counter for pending type change */
	int loading_upgrade_threshold;   /* Threshold to upgrade from LOW to HIGH/PEAK */
	int loading_downgrade_threshold; /* Threshold to downgrade from HIGH/PEAK to LOW */

	/* dynamic sample rate */
	int start_sample_count;
	int end_sample_count;
	long long fake_frame_id;
	long long sameple_overlap_frame_id;
	int frame_sampling_cap;
	int frame_sampling_interval; /* Sampling interval */

	/* core_ctl bypass power calc control */
	int bypass_power_calc_enabled;  /* Flag: 1=bypass enabled in scrolling_start, 0=not enabled */

	/* smart_cap uclamp control */
	int smart_cap_uclamp_set;  /* Flag: 1=uclamp has been set, 0=not set */
	int smart_cap_allowed;     /* Flag: 1=smart_cap allowed for this render_type, 0=not allowed */

	/* Frame boost pool tracking */
	int timer_pool_index;  /* Index of frame_boost in pool, -1 if not using pool */
	struct sbe_frame_boost *frame_boost;

	/* Frame status statistics */
	int input_frame_count;  /* Total count of INPUT frames */
	int fling_frame_count;  /* Total count of FLING frames */

	/* WebView TopN boost (on-demand allocation, NULL by default) */
	struct sbe_wv_ctrl *wv;
};

struct sbe_spid_loading {
	int tgid;
	int spid_arr[MAX_TASK_NUM];
	unsigned long long spid_latest_runtime[MAX_TASK_NUM];
	int spid_num;
	unsigned long long ts;
	struct rb_node rb_node;
};

struct sbe_loading_config {
	int scroll_cnt;
	int loading_threashold_l;
	int loading_threashold_m;
	int loading_threashold_h;
	int affinity_task;
	int affinity_task_min_cap;
	int frame_skip_aware_loading;
	int jank_threshold;
	int loading_type_stable_enable;
};

struct sbe_loading_result {
	int loading_type;
	int raw_loading_type;
};

struct sbe_enhance_config {
	int dy_max_enhance;
	int dy_frame_threshold;
	int affinity_task_mask;
};

struct sbe_enhance_result {
	int new_enhance;
	int last_enhance;
};

int nsec_to_100usec(unsigned long long nsec);
extern int nsec_to_100usec(unsigned long long nsec);
int nsec_to_ms(unsigned long long nsec);
extern int nsec_to_ms(unsigned long long nsec);
void sbe_trace(const char *fmt, ...);
extern void sbe_trace(const char *fmt, ...);
void sbe_systrace_c(pid_t pid, unsigned long long bufID,
	int val, const char *fmt, ...);
extern void sbe_systrace_c(pid_t pid, unsigned long long bufID,
	int val, const char *fmt, ...);
unsigned long long sbe_get_time(void);
extern unsigned long long sbe_get_time(void);
void sbe_set_display_rate(int fps);
int sbe_get_display_rate(void);
int sbe_get_tgid(int pid);
int sbe_arch_nr_clusters(void);
int sbe_arch_nr_get_opp_cpu(int cpu);
int sbe_arch_nr_max_opp_cpu(void);
int sbe_get_kthread_tid(void);
void sbe_lockprove(const char *tag);
void sbe_get_tree_lock(const char *tag);
void sbe_put_tree_lock(const char *tag);
struct sbe_info *sbe_get_info(int pid, int force);
void sbe_delete_info(int pid);
int sbe_check_info_status(void);
struct sbe_render_info *sbe_get_render_info(int pid,
	unsigned long long buffer_id, int force);
struct sbe_render_info *sbe_get_render_info_by_owner_id(int ownerId, unsigned long long identifier);
struct sbe_render_info *sbe_get_render_info_by_thread_name(int tgid, char *thread_name);
int sbe_check_render_info_status(void);
int sbe_check_spid_loading_status(void);
int sbe_delete_spid_loading(int tgid);
int sbe_update_spid_loading(int *cur_pid_arr, int cur_pid_num, int tgid);
int sbe_query_spid_loading(void);
int sbe_split_task_name(int tgid, char *dep_name, int dep_num, int *out_tid_arr, const char *caller);
int sbe_split_task_tid(char *dep_name, int dep_num, int *out_tid_arr, const char *caller);
int sbe_base_init(void);
void sbe_base_exit(void);
void sbe_get_proc_name(int tgid, char *name);
int sbe_forece_reset_fpsgo_critical_tasks(void);
int sbe_get_render_tid_by_render_pid(int tgid, int pid,
	int *out_tid_arr, unsigned long long *out_bufID_arr,
	int *out_tid_num, int out_tid_max_num);
int sbe_do_dpt_task_util_policy(int tgid, int start);
int sbe_force_reset_dpt_task_util_policy(void);
int sbe_forece_reset_workthread_policy(void);

void sbe_delete_render_info(struct sbe_render_info *iter);
void _sbe_set_vip_with_scroll(struct sbe_render_info *thr);
int sbe_validate_time(unsigned long long start, unsigned long long end,
			unsigned long long t_dequeue_start, unsigned long long t_dequeue_end,
			unsigned long long t_enqueue_start, unsigned long long t_enqueue_end);
void sbe_receive_webfunctor(int pid, unsigned long long identifier);
int sbe_validate_dequeue_time_span(unsigned long long t_dequeue_start,
				unsigned long long t_dequeue_end);

void sbe_set_critical_task(int cur_pid, unsigned long long id,
		int dep_mode, char *dep_name, int dep_num);
void sbe_del_dep_if_render_in_same_proc(int cur_pid, unsigned long long id,
		int dep_mode, char *dep_name, int dep_num);
void sbe_disable_runnable_est_boost(int disable);
void sbe_enforce_update_sbe_info_by_thread_name(int tgid, char *thread_name,
		int start, unsigned long long ts);
int sbe_notify_hwui_frame_hint(int start,
	int pid, int frameID, unsigned long long id,
	int dep_mode, char *dep_name, int dep_num, long long frame_flags);
int sbe_notify_webview_policy(int tgid, int pid, char *name, unsigned long mask,
	int start, char *specific_name, int num, int ownerId);
void sbe_notify_rescue(int pid, int start, int enhance, int rescue_type,
	unsigned long long rescue_target, unsigned long long frameID, int ownerId);
int sbe_notify_qudeq(int qudeq, unsigned int startend,
	int pid, unsigned long long identifier, unsigned long long sf_buf_id);
void sbe_notify_vsync(int pid, int ownerId, unsigned long long vsyncId);
int sbe_notify_ux_buffer_count(int pid, int count, int max_buffer);
void sbe_consistency_policy_vip(int enabled, int pid, int uclamp_min, int uclamp_max, int vip);
extern void sbe_consistency_policy_vip(int enabled, int pid,
		int uclamp_min, int uclamp_max, int vip);
int sbe_notify_set_sbb(int pid, int set, int active_ratio);
void sbe_receive_display_rate(unsigned int fps_limit);
int sbe_query_is_game_tgid(int tgid);
extern int sbe_query_is_game_tgid(int tgid);

int get_sbe_work_thread_vip_level(void);
int sbe_get_rescue_task_thread_pid(void);
int get_sbe_work_thread_switch_rt(void);
#define SBE_WF_SANDBOX_MAX 4
void sbe_get_wf_sandbox_tgids(int *out_arr, int *out_count, int max);

void sbe_trace(const char *fmt, ...);
#endif