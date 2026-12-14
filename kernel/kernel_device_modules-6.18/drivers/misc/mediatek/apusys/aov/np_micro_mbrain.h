/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __NP_MICRO_MBRAIN_DBG__
#define __NP_MICRO_MBRAIN_DBG__

#include <linux/types.h>

#define SCP_AOV_MBRAIN_VERSION (0x10) /* 0x10 for scp aov mbrain data*/
#define ADSP_ENPU_MBRAIN_VERSION (0x20) /* 0x20 for adsp eNPU mbrain data*/
#define NP_MICRO_MBRAIN_MAX_NAME_LEN (32)
#define NP_MICRO_MBRAIN_MAX_TIMESLOT (16)
#define NP_MICRO_MBRAIN_MAX_MODEL_COUNT (8)

struct np_micro_mbrain_header {
	uint8_t sys_ver;			// Subsys version
	uint8_t model_cnt;
} __packed;

struct np_micro_mbrain_data {
	char model_name[NP_MICRO_MBRAIN_MAX_NAME_LEN];
	uint8_t model_id;
	uint8_t curr_idx;			// Current index of latency history ring buffer
	uint64_t timestamps[NP_MICRO_MBRAIN_MAX_TIMESLOT];	// Timestamp history in ns
	uint64_t lat_hist_us[NP_MICRO_MBRAIN_MAX_TIMESLOT];	// Latency history in us
	uint32_t opp_hist[NP_MICRO_MBRAIN_MAX_TIMESLOT];	// OPP history
	uint64_t std_dev_us;		// Standard deviation of latency in us
	uint64_t lat_avg_us;		// Average latency in us
} __packed;

struct np_micro_mbrain {
	struct np_micro_mbrain_header header;
	struct np_micro_mbrain_data data[NP_MICRO_MBRAIN_MAX_MODEL_COUNT];
} __packed;

typedef int (*np_micro_mbrain_cb)(struct np_micro_mbrain *np_micro_mbrain);
np_micro_mbrain_cb get_np_micro_mbrain_cb(void);
int register_np_micro_mbrain_cb(np_micro_mbrain_cb np_micro_mbrain_cb);
void unregister_np_micro_mbrain_cb(void);

#endif
