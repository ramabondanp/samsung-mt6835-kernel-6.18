/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#ifndef __MMEVENT_PRINT_H__
#define __MMEVENT_PRINT_H__

#include "mmevent.h"

extern bool g_mme_print_debug;

union mme_log_arg_value {
	uint8_t size_1;
	uint16_t size_2;
	uint32_t size_4;
	uint64_t size_8;
	char *str;
	void *ptr;
};

struct mme_log_arg {
	unsigned int type;
	unsigned int size;
	uint8_t *ptr;
	char *fmt;
	bool is_pa;
	union mme_log_arg_value value;
};

struct mme_log_data {
	mme_unit_t timestamp;
	mme_unit_t flag;
	unsigned int pid;
	char *fmt;
	unsigned int arg_num;
	struct mme_log_arg args[MME_DATA_MAX];
	unsigned int cpu_id;
	bool is_irq;
	unsigned int units;
	unsigned int log_level;
};

struct mme_log_iter {
	unsigned int start_pos;
	unsigned int unit_idx;
	unsigned int unit_count;
	bool iter_done;
};

struct mme_log_context {
	struct mme_log_iter iter[MME_BUFFER_INDEX_MAX];
	struct mme_log_data *data[MME_BUFFER_INDEX_MAX];
};

extern void mme_print_buffer_start(unsigned int module, struct mme_log_context *log_context);
extern void mme_print_buffer_stop(unsigned int module, struct mme_log_context *log_context);
extern int mme_print_buffer(unsigned int module, struct mme_log_context *log_context,
		unsigned char *buf, int buf_len);

#endif
