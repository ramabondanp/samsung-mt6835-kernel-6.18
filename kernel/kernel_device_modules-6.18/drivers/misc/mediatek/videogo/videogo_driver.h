/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef MTK_VIDEOGO_H
#define MTK_VIDEOGO_H

#include <linux/list.h>
#include "videogo_policy_table.h"
#include "mtk-v4l2-controls.h"

#define DEVICE_NAME "videogo"
#define CLASS_NAME "videogo_class"
#define VGO_IOCTL_SET_PROCTIME _IOWR('v', 1, struct inst_data_user)
#define VGO_IOCTL_GET _IOR('a', 'a', struct vgo_powerhal_msg*)
#define VGO_IOCTL_NOTIFY_SC _IOW('a', 'b', struct VGOCommand)

#define TARGET_FPS  (60ULL)   // 60fps
#define MAX_VILTE_RES    (1920*1088*30)
#define TARGET_FPS_CHECKER(val0, val1, val2) \
	(((unsigned long long)(val0) * 100ULL) <= \
	((unsigned long long)(val1) * (100ULL + (unsigned long long)(val2))))

extern void mtk_vcodec_vgo_send(int type, void *data);
extern int videogo_active_fn(void *arg);
extern int enforce_ct_to_vip(int val, int caller_id);

enum work_type {
	VGO_REL_RUNNABLE_BOOST_ENABLE,
	VGO_REL_CGRP
};

enum vgo_fps_state {
	VGO_FPS_STATE_UNKNOW,
	VGO_FPS_STATE_MATCH,
	VGO_FPS_STATE_OVER
};

struct vgo_delay_work {
	struct delayed_work delayed_work;
	enum work_type type;
	int inst_type;
	int ctx_id;
};


struct data_entry {
	int type;
	void *data;
	struct list_head list;
};

struct inst_perf_info {
	int inst_type;
	int ctx_id;
	int avg_time;
	int max_time;
	int min_time;
	int count;
	int reserved;
};

struct inst_data_user {
	int inst_id;
	int module_id;
	int codec_id;
	int ctx_id;
	int avg_proc_time;
	int max_proc_time;
	int min_proc_time;
	int count;
};

// VGO_RECV_INSTANCE_UPDATE
struct inst_node {
	int inst_type;      /* VDEC/VENC */
	int ctx_id;
	int caller_pid;
	int fourcc;
	int oprate;         /* Set from Framework */
	int oprate_avdvfs;
	int oprate_vgo;
	int width;
	int height;
	int hw_proc_time[3];
	int post_proc_time;
	int sec_mode;
	struct list_head list;
	enum v4l2_vdec_decode_mode decode_mode;
	enum vgo_fps_state fps_state;
};

static const char * const thermal_zones[] = {
	"cpu-little-core0",
	"cpu-little-core1",
	"cpu-little-core2",
	"cpu-little-core3",
	"cpu-medium-core4-0",
	"cpu-medium-core4-1",
	"cpu-medium-core5-0",
	"cpu-medium-core5-1",
	"cpu-medium-core6-0",
	"cpu-medium-core6-1",
	"cpu-big-core7-0",
	"cpu-big-core7-1"
};
#endif /* _MTK_VIDEOGO_H */
