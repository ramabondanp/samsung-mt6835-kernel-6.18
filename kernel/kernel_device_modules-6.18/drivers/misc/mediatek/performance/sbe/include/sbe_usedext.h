/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#ifndef __SBE_USEDEXT_H__
#define __SBE_USEDEXT_H__
#include "fpsgo_frame_info.h"

enum SBE_NOTIFIER_PUSH_TYPE {
	SBE_NOTIFIER_DISPLAY_RATE,
	SBE_NOTIFIER_RESCUE,
	SBE_NOTIFIER_HWUI_FRAME_HINT,
	SBE_NOTIFIER_WEBVIEW_POLICY,
	SBE_NOTIFIER_SET_SBB,
	SBE_NOTIFIER_FPSGO_CALLBACK_INFO,
	SBE_NOTIFIER_ACTIVITY_SWITCH,
	SBE_NOTIFIER_VSYNC,
	SBE_NOTIFIER_CONTROL_UID,
	SBE_NOTIFIER_UX_BUFFER_COUNT,
	SBE_NOTIFIER_QUDEQ,
};

enum SBE_ACTION_MASK {
	SBE_CPU_CONTROL,
	SBE_DISPLAY_TARGET_FPS,
	SBE_PAGE_WEBVIEW,
	SBE_PAGE_FLUTTER,
	SBE_PAGE_MULTI_WINDOW,
	SBE_PAGE_APPBRAND,
	SBE_RUNNING_CHECK,
	SBE_RUNNING_QUERY,
	SBE_NON_HWUI,
	SBE_HWUI,
	SBE_CLEAR_SCROLLING_INFO,
	SBE_MOVEING,
	SBE_FLING,
	SBE_SCROLLING_V,
	SBE_CLEAR_RENDERS,
	SBE_DISABLE_DPT,
	SBE_REQUEST_AFFNITY_TASK,
	SBE_PAGE_NO_ACTIVITY,
	SBE_SCROLLING_H,
	SBE_QUERY_APPLICATION_TYPE,
	SBE_PAGE_MINI_PROGRAM,
};

struct SBE_NOTIFIER_PUSH_TAG {
	enum SBE_NOTIFIER_PUSH_TYPE ePushType;

	char name[16];
	char specific_name[1000];
	int tgid;
	int pid;
	int ownerId;
	int start;
	int num;
	int mode;
	int display_rate;
	int enable;
	int enhance;
	int rescue_type;
	int buffer_count;
	int max_buffer;
	int qudeq;
	unsigned int startend;
	unsigned long mask;
	long long frameID;
	long long frame_flags;
	unsigned long long cur_ts;
	unsigned long long identifier;
	unsigned long long rescue_target;
	unsigned long long sf_buf_id;
	unsigned long long caller_cpu_runtime;
	struct task_info *dep_arr;
	struct list_head queue_list;
};

extern int (*sbe_notify_smart_launch_algorithm_fp)(int feedback_time,
	int target_time, int pre_opp, int capabilty_ration);
extern int (*sbe_notify_webview_policy_fp)(int tgid, int pid, char *name,
	unsigned long mask, int start, char *specific_name, int num, int ownerId);
extern int (*sbe_notify_hwui_frame_hint_fp)(int qudeq,
		int pid, int frameID,
		unsigned long long id,
		int dep_mode, char *dep_name, int dep_num, long long frame_flags);
extern void (*sbe_notify_rescue_fp)(int pid, int start, int enhance,
		int rescue_type, unsigned long long rescue_target,
		unsigned long long frameID, int ownerId);
extern void (*sbe_consistency_policy_fp)(int start, int pid, int uclamp_min, int uclamp_max);
extern int (*sbe_set_sbb_fp)(int pid, int set, int active_ratio);
extern int (*sbe_notify_activity_switch_fp)(int start, int pid, int lastPid, char *s_name);
extern int (*sbe_notify_get_miniprogram_status_fp)(int start);
extern void (*sbe_notify_vsync_fp)(int pid, int ownerId, unsigned long long vsyncId);
extern int (*sbe_notify_ux_buffer_count_fp)(int pid, int count, int max_buffer);
extern int (*sbe_notify_qudeq_fp)(int qudeq, unsigned int startend,
		int pid, unsigned long long identifier, unsigned long long sf_buf_id);
extern int (*sbe_notify_game_ctrl_pid_info_fp)(int tgid, int enable);

extern void sbe_notify_update_fpsgo_jerk_boost_info(int tgid, int pid, int blc,
		unsigned long mask, int jerk_boost_flag, struct task_info *dep_arr_fpsgo);

extern int get_fpsgo_frame_info(int max_num, unsigned long mask,
	int filter_bypass, int tgid, struct render_frame_info *frame_info_arr);

#endif