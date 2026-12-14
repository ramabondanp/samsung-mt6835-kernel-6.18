// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __GPU_BM_H__
#define __GPU_BM_H__

#define GPU_BW_DEFAULT_MODE             (0)
#define GPU_BW_SPORT_MODE               (1)
#define GPU_BW_NO_PRED_MODE             (2)
#define GPU_BW_LP_MODE                  (3)
#define GPU_BW_PEAK_PERF_MODE           (4)
#define GPU_BW_PEAK_PERF_MODE_LIMIT     (5)
#define GPU_BW_MLP_MODE                 (6)
#define GPU_BW_FB_PRED_MODE             (7)
#define GPU_BW_PEAK_SP_PERF_MODE        (8)
#define GPU_BW_MED_CURVE_MODE           (9)

#define GPU_BW_RATIO_CEIL               (300)
#define GPU_BW_RATIO_FLOOR              (10)
#define GPU_BW_NO_PRED_RATIO_CEIL       (2300)
#define GPU_BW_NO_PRED_RATIO_FLOOR      (2010)
#define GPU_BW_MLP_RATIO_CEIL           (6300)
#define GPU_BW_MLP_RATIO_FLOOR          (6010)
#define GPU_BW_FB_PRED_RATIO_CEIL       (7300)
#define GPU_BW_FB_PRED_RATIO_FLOOR      (7010)

#define GPU_BW_PEAK_INDEX_TOP_LIMIT     (1)

#define GPU_MED_OPT_ENABLE              (1)
#define GPU_MED_THRESHOLD               (50)
#define GPU_MED_PLUS_THRESHOLD          (57)
#define GPU_HIGH_INDEX(opp_num) (((opp_num - 1) / (4)) + (1))
#define GPU_MED_PLUS_INDEX(opp_num) (((opp_num - 1) / (7) * (3)) + (3))
#define GPU_MED_INDEX(opp_num) (((opp_num - 1) / (5) * (2)) + (1))
#define GPU_LOW_INDEX(opp_num) (((opp_num - 1) / (3) * (2)) + (1))

#define SYSRAM_LOG_SIZE sizeof(int)

enum gpu_bm_counter {
	BM_COUNTER_CURRENT_VERSION          = 0,
	BM_COUNTER_CTX                      = 1,
	BM_COUNTER_FRAME                    = 2,
	BM_COUNTER_JOB                      = 3,
	BM_COUNTER_FREQ                     = 4,

	NR_BM_COUNTER
};

/**
 * struct v1_data - sync object
 * @version:    struct version.
 * @ctx:        context number. Useful for checking gpu staus, ctx = 0 is gpu poqwer off.
 * @frame:      frame number.
 * @job:        job number.
 * @freq:       gpu qos policy: mode + ratio.
 */
struct v1_data {
	unsigned int version;
	unsigned int ctx;
	unsigned int frame;
	unsigned int job;
	unsigned int freq;
};

struct setupfw_t {
	phys_addr_t phyaddr;
	size_t size;
};

enum set_source {
	SRC_AP = 0U,
	SRC_CMD = 1U,
};

int MTKGPUQoS_bandwidth_resource_init(void);
void MTKGPUQoS_bandwidth_update_info(int pid, int frame_nr, int job_id, int seg_flag);
void MTKGPUQoS_set_mode(int mode, unsigned int src_type);
void MTKGPUQoS_mode(int seg_flag);
void MTKGPUQoS_mode_ratio(int mode);
void MTKGPUQoS_setup(struct v1_data *v1, phys_addr_t phyaddr, size_t size);
int MTKGPUQoS_init_callback(int enable);
int MTKGPUQoS_is_inited(void);

#endif

