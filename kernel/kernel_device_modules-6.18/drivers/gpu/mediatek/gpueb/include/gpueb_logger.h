// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#ifndef __GPUEB_LOGGER_H__
#define __GPUEB_LOGGER_H__

#include <linux/poll.h>

#define ROUNDUP(a, b)       (((a) + ((b)-1)) & ~((b)-1))

#define PLT_LOG_INIT                0x504C5401
#define PLT_LOG_ENABLE              0x504C5402 /*magic*/
#define GPUEB_LOGGER_IPI_INIT       0x4C4F4701

#define GPUEB_TIMER_TIMEOUT	    (1 * HZ) /* 1 seconds*/

struct log_ctrl_s {
    unsigned int base;
    unsigned int size;
    unsigned int enable;
    unsigned int info_ofs;
    unsigned int buff_ofs;
    unsigned int buff_size;
};

struct buffer_info_s {
    unsigned int r_pos;
    unsigned int w_pos;
};

struct GPUEB_LOG_INFO {
	uint32_t log_dram_addr;
	uint32_t log_buf_addr;
	uint32_t log_start_addr;
	uint32_t log_end_addr;
	uint32_t log_buf_maxlen;
};

struct gpueb_logger_ctrl_msg {
	unsigned int cmd;
	union {
		struct {
			unsigned int addr;
			unsigned int size;
		} init;
		struct {
			unsigned int enable;
		} flag;
		struct GPUEB_LOG_INFO info;
	} u;
};

ssize_t gpueb_log_read(char __user *data, size_t len);
unsigned int gpueb_log_poll(void);

int gpueb_logger_init(u64 start, u64 limit);
int gpueb_logger_init_done(void);

#endif /* __GPUEB_LOGGER_H__ */