/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#ifndef __MTK_APU_MDW_RV_MSG__
#define __MTK_APU_MDW_RV_MSG__

#include "mdw.h"
/* mdw queue cmd type */
enum {
	MDW_IPI_NONE,
	MDW_IPI_APU_CMD,
	MDW_IPI_HANDSHAKE,
	MDW_IPI_PARAM,
	MDW_IPI_ENQ_CMD,
	MDW_IPI_APU_CMD_ABORT,

	MDW_IPI_MAX = 0x20,
};

enum {
	MDW_INFO_SET,
	MDW_INFO_GET
};

enum {
	MDW_IPI_HANDSHAKE_BASIC_INFO,
	MDW_IPI_HANDSHAKE_DEV_NUM,
	MDW_IPI_HANDSHAKE_TASK_NUM,
	MDW_IPI_HANDSHAKE_MEM_INFO,
};

enum {
	MDW_IPI_MSG_STATUS_OK,
	MDW_IPI_MSG_STATUS_BUSY,
	MDW_IPI_MSG_STATUS_ERR,
	MDW_IPI_MSG_STATUS_TIMEOUT,
	MDW_IPI_MSG_STATUS_ABORT,
};

struct mdw_ipi_ucmd {
	uint32_t dev_type;
	uint32_t dev_idx;
	uint64_t iova;
	uint32_t size;
} __packed;

struct mdw_ipi_apu_cmd {
	uint64_t start_ts_ns; // cmd time
	uint64_t iova;
	uint32_t size;
} __packed;

struct mdw_gpu_param {
	uint32_t softlimit;
	uint32_t boost_value;
	uint64_t dvfs_target_time;
} __packed;

struct mdw_ipi_enq_cmd {
	uint8_t op;
	uint64_t iova;
	uint64_t enq_id;
	uint32_t size;
	uint32_t pid;
	uint64_t start_ts_ns; // cmd time
	uint64_t npu_start_ts_ns; // cmd before inference time
	struct mdw_gpu_param gp;
} __packed;

struct mdw_ipi_handshake {
	uint32_t h_id;
	union {
		struct {
			uint64_t magic;
			uint32_t version;
			uint64_t dev_bmp;
			uint64_t mem_bmp;
			uint64_t stat_iova;
			uint32_t stat_size;
			uint32_t power_gain_time;
		} basic;
		struct {
			uint32_t type;
			uint32_t num;
			uint8_t meta[MDW_DEV_META_SIZE];
		} dev;
		struct {
			uint32_t type;
			uint64_t start;
			uint32_t size;
		} mem;
		struct {
			uint32_t type;
			uint32_t norm_task_num;
			uint32_t deadline_task_num;
		} task;
	};
};

struct mdw_ipi_param {
	uint32_t type;
	uint32_t dir;
	uint32_t value;
} __packed;

struct mdw_stat {
	uint32_t task_num[APUSYS_DEVICE_LAST][MDW_QUEUE_MAX];
	uint32_t task_loading[APUSYS_DEVICE_LAST][MDW_QUEUE_MAX][2];
} __packed;

struct mdw_ipi_msg {
	uint64_t sync_id;
	uint32_t id; //ipi id
	int32_t ret;
	union {
		struct mdw_ipi_apu_cmd c;
		struct mdw_ipi_handshake h;
		struct mdw_ipi_param p;
		struct mdw_ipi_ucmd u;
		struct mdw_ipi_enq_cmd ec;
	};
	uint64_t inf_id;
} __packed;

struct mdw_ipi_msg_sync {
	struct mdw_ipi_msg msg;
	struct completion cmplt;
	void (*complete)(struct mdw_ipi_msg_sync *s_msg);
};

#endif
