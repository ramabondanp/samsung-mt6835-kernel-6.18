/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#ifndef VIDEOGO_POLICY_TABLE_H
#define VIDEOGO_POLICY_TABLE_H

#include <linux/of.h>
#include <linux/jiffies.h>
#include "videogo_utils.h"
#include "pf_ctrl.h"

#define LOG_MSG_LEN 64
#define MAX_POLICY_PARAM 3
#define VGO_MAX_PARAMS 8
#define VGO_POLICY_UNSET_PARAM (-0x7fffffff-1)
#define VGO_POLICY_END (-1)

static int enable = 1;
static int disable;
static int ct_to_vip_video = 3;
static int margin_default_val[3];

extern atomic_t reset_loom;
extern int isTranscoding;
extern int lowlatencydec_count;
extern atomic_t isSCHint[VGO_HINT_TYPE_COUNT];
extern int match_fps_count[CODEC_TYPE_COUNT];
extern int over_fps_count[CODEC_TYPE_COUNT];
extern int alive_count[CODEC_TYPE_COUNT];
extern int sec_count[CODEC_TYPE_COUNT];
extern struct list_head inst_list[CODEC_TYPE_COUNT];
extern int dts_gpu_min_opp_val;

// CPU margin control threshold parameters (configurable via sysfs)
extern int margin_cpul_usage_lower;
extern int margin_cpul_usage_upper;
extern int margin_cpul_max_usage_thres;
extern int margin_cpul_usage_high;
extern int margin_cooling_off_remain_time;

// Margin history tracking structures
// Note: MARGIN_MIN_LIMIT, MARGIN_MAX_LIMIT, MARGIN_STEP_SIZE are defined in videogo_policy_table.c
// Margin starts from 0 and adjusts by ±15, clamped to [-55, 20]
// All possible margin values: {-55, -40, -25, -15, 0, 15, 20}
#define MARGIN_HISTORY_ENTRIES 7

struct margin_usage_entry {
	int margin_value;    // Exact margin value
	int max_total_usage; // Average total little cluster usage
	int max_usage;   // Average max single-core usage
	int sample_count;    // Number of samples collected
	bool valid;          // Whether entry has sufficient samples
};

struct margin_history {
	struct margin_usage_entry entries[MARGIN_HISTORY_ENTRIES];
	spinlock_t lock;
	bool enabled;
	int usage_threshold;  // Threshold for blocking margin decrease
	int consecutive_low_load_count;  // Consecutive low load periods for exploration
	int explore_threshold; // Required consecutive low loads before exploring (default 20)
};

extern struct margin_history margin_hist;

enum vgo_scenario_id {
	VGO_VCODEC_PERF,
	VGO_VP_LOOM,
	VGO_VP,
	VGO_TRANS,
	VGO_THUMB,
	VGO_LOW_LATENCY_DEC,
	VGO_HEIF_CRABBY,
	VGO_HEIF_CRABBY_SPORT,
	VGO_HEIF_LIB,
	VGO_HEIF_LIB_SPORT,
	VGO_IMAGE_SW_CODEC,
	VGO_IMAGE_SW_CODEC_SPORT,
	VGO_SVP,
	VGO_SCENARIO_COUNT
};

enum vgo_policy_id {
	VGO_BTASK_UP_THRESH_0,
	VGO_CORE_CTL_RT_NR_TASK_THRES_0,
	VGO_CPUCORE_MIN_0,
	VGO_CPU_BUSY_THRES_0,
	VGO_CPU_FREQ_MIN,
	VGO_CPU_PF_0,
	VGO_CT_TO_VIP,
	VGO_EAS_MODE,
	VGO_GPU_FREQ_MIN,
	VGO_MARGIN_CONTROL_0,
	VGO_OFFLINE_THROTTLE_MS_0,
	VGO_OFFLINE_THROTTLE_MS_1,
	VGO_OFFLINE_THROTTLE_MS_2,
	VGO_RT_NON_IDLE_PREEMPT,
	VGO_RUNNABLE_BOOST,
	VGO_UCLAMP_MIN_FG,
	VGO_UCLAMP_MIN_TA,
	VGO_UTIL_EST_BOOST,
	VGO_VDEC_TASK_TURBO_PER_TASK_VIP,
	VGO_VENC_TASK_TURBO_PER_TASK_VIP,
	VGO_DISABLE_WCE_TO_SLC,
	VGO_LDVFS_CPU_CAP_ADJ_INT_0,
	VGO_POLICY_COUNT
};

struct vgo_scenario {
	enum vgo_scenario_id id;
	const char *name;
	int policy_ids[VGO_POLICY_COUNT + 1];	// point to vgo_policy.id
	int policy_params[VGO_POLICY_COUNT][MAX_POLICY_PARAM];	//scenario-specific param
	bool policy_enable[VGO_POLICY_COUNT];	// scenario-specific policy
	bool policy_set[VGO_POLICY_COUNT];	// scenario-specific policy
	bool enable;	// scenario enable
	bool is_perf;
	bool active;
	bool (*check_func)(void);
	void (*proc_func)(struct vgo_scenario *sc);
};

struct vgo_policy {
	enum vgo_policy_id id;
	const char *name;
	int param_cnt;
	bool enable;
	void (*set_func)(int, int, int, int*, const char*);
	void (*unset_func)(int, int, const char*);
	int version;
	bool allow_params_update;
};

struct vgo_powerhal_msg {
	enum vgo_scenario_id scenario_id;
	enum vgo_policy_id policy_id;
	int param_cnt;
	int params[VGO_MAX_PARAMS];
};

static struct task_tgid old_video_task;

bool is_vcodec_perf(void);
bool is_vp(void);
bool is_loom(void);
bool is_trans(void);
bool is_low_latency_dec(void);
bool is_svp(void);
bool is_thumb(void);
bool is_heif_crabby(void);
bool is_heif_crabby_sport(void);
bool is_heif_lib(void);
bool is_image_sw_codec_sport(void);

extern struct vgo_scenario scenario_table[VGO_SCENARIO_COUNT];
extern struct vgo_policy policy_table[VGO_POLICY_COUNT];
int clear_session_ctx(int pid);

int find_scenario_by_name(const char *name);
int find_policy_by_name(const char *name);
int parse_policy_table(struct device_node *np);
int parse_scenario_table(struct device_node *np);
void init_margin_history(void);
void reset_margin_history(void);

#endif //VIDEOGO_POLICY_TABLE_H
