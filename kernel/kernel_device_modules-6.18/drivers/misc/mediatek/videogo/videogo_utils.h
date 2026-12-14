/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#ifndef VIDEOGO_UTILS_H
#define VIDEOGO_UTILS_H

extern bool mtk_vgo_debug_log;

#define mtk_vgo_debug(format, args...) \
	do { \
		if (mtk_vgo_debug_log) \
			pr_info("[VGO][DEBUG] %s:%d " format "\n", \
				__func__, __LINE__, ##args); \
	} while (0)

#define mtk_vgo_info(format, args...) \
	pr_info("[VGO][INFO] %s:%d " format "\n", __func__, __LINE__, \
		##args)

#define mtk_vgo_err(format, args...) \
	pr_err("[VGO][ERROR] %s:%d " format "\n", __func__, __LINE__, \
		##args)

#define MAX_PROC_NAME 8
#define MAX_TGID_LIST 8
#define MAX_CPU_CLUSTER 4

enum codec_type {
	VDEC,
	VENC,
	CODEC_TYPE_COUNT
};

enum TranscodingDetectResult {
	TRANSCODING_NONE = 0,				// not transcoding
	TRANSCODING_OPRATE_HIGH,			// VDEC or VENC oprate > 960
	TRANSCODING_EXCEED_VILTE_MAX_RES,	// VDEC/VENC oprate=0, resolution > MAX_VILTE_RES
	TRANSCODING_JIANYING_SPECIAL,		// VDEC oprate=0, VENC oprate>=120 (Jianying case)
	TRANSCODING_VENC_AVDVFS_HIGH,		// VENC oprate set, oprate_avdvfs - oprate > 20
	TRANSCODING_VDEC_AVDVFS_HIGH,		// VDEC oprate set, oprate_avdvfs - oprate > 20
	TRANSCODING_DETECT_RESULT_COUNT
};

enum VGOHintType {
	VGO_HINT_THUMB,
	VGO_HINT_HEIF_LIB,
	VGO_HINT_HEIF_LIB_SPORT,
	VGO_HINT_HEIF_CRABBY,
	VGO_HINT_HEIF_CRABBY_SPORT,
	VGO_HINT_IMAGE_SW_CODEC,
	VGO_HINT_IMAGE_SW_CODEC_SPORT,
	VGO_HINT_TYPE_COUNT
};

enum VGOCommandType {
	VGO_END = 0,
	VGO_BEGIN = 1,
	VGO_COMMAND_TYPE_COUNT
};


struct VGOCommand {
	enum VGOCommandType command;
	enum VGOHintType hint_type;
	int pid;
	int duration;
	int handle;
};

struct cluster {
	unsigned int max_freq;
	struct cpumask mask;
	int cpu_count;
};

extern struct cluster clusters[MAX_CPU_CLUSTER];
extern int cluster_num;


struct task_tgid {
	pid_t worker_tgid[CODEC_TYPE_COUNT];
	pid_t ipi_recv_tgid[CODEC_TYPE_COUNT];
	pid_t c2_tgid;
};

extern struct task_tgid video_task;
extern struct mutex video_task_mutex;

static const char *target_names[MAX_PROC_NAME] = {
	"android.hardware.media.c2-mediatek-64b",
	"vdec_worker",
	"vdec_ipi_recv",
	"venc_worker",
	"venc_ipi_recv"
};
static int target_name_count = 5;
static pid_t tgid_list[MAX_TGID_LIST];
static int tgid_count;

void find_tgids_by_names(void);
void cpu_usage_init(void);
void cpu_usage_exit(void);
int get_cpu_usage(int cpu);
void cluster_classify(void);
#endif // VIDEOGO_UTILS_H
