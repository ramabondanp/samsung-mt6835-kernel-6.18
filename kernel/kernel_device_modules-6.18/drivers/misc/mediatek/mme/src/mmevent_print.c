// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#include "mmevent_print.h"

bool g_mme_print_debug;
EXPORT_SYMBOL(g_mme_print_debug);

#define PRINT_DEBUG_TRACE_STATE(state_name, state_fmt, value) \
	do { \
		if (g_mme_print_debug) { \
			mme_trace_print("C|"MME_TRACE_ID"|pb_%u_%u_"state_name"|"state_fmt"\n", \
					module, type, value); \
		} \
	} while(0)

#define PRINT_DEBUG_TRACE_MARK(state_name, state_fmt, value) \
	do { \
		if (g_mme_print_debug) { \
			mme_trace_print("C|"MME_TRACE_ID"|pb_%u_%u_"state_name"|"state_fmt"\n", \
					module, type, value); \
			mme_trace_print("C|"MME_TRACE_ID"|pb_%u_%u_"state_name"|0\n", \
					module, type); \
		} \
	} while(0)

static void mme_print_buffer_start_locked(unsigned int module,
		struct mme_log_context *log_context, unsigned int type)
{
	if (module >= MME_MODULE_MAX || type >= MME_BUFFER_INDEX_MAX) {
		MMEERR("fail, module:%u, type:%u", module, type);
		return;
	}

	if (log_context == NULL) {
		MMEERR("fail, log_context is NULL, module:%u, type:%u", module, type);
		return;
	}

	if (log_context->data[type] != NULL) {
		MMEERR("fail, already start, module:%u, type:%u", module, type);
		return;
	}

	log_context->iter[type].start_pos =
		atomic_read((atomic_t *)&(g_mme_globals[module].write_pointer[type]));
	log_context->iter[type].unit_idx = log_context->iter[type].start_pos;
	log_context->iter[type].unit_count = 0;
	log_context->data[type] = kzalloc(sizeof(struct mme_log_data), GFP_ATOMIC);
	log_context->iter[type].iter_done = false;

	PRINT_DEBUG_TRACE_STATE("start", "%d", 1);
	PRINT_DEBUG_TRACE_STATE("iter_done", "%d", 0);
	PRINT_DEBUG_TRACE_STATE("buf_len", "%d", 0);
	PRINT_DEBUG_TRACE_STATE("pri_len", "%d", 0);
	PRINT_DEBUG_TRACE_STATE("log_units", "%u", g_mme_globals[module].buffer_units[type]);
	PRINT_DEBUG_TRACE_STATE("it_idx", "%u", log_context->iter[type].unit_idx);
	PRINT_DEBUG_TRACE_STATE("it_cnt", "%u", 0);
}

void mme_print_buffer_start(unsigned int module, struct mme_log_context *log_context)
{
	unsigned int type;

	if (module >= MME_MODULE_MAX) {
		MMEERR("fail, module:%u", module);
		return;
	}

	if (log_context == NULL) {
		MMEERR("fail, log_context is NULL, module:%u", module);
		return;
	}

	mutex_lock(&g_mme_mutex);

	for (type = 0; type < MME_BUFFER_INDEX_MAX; type++)
		mme_print_buffer_start_locked(module, log_context, type);

	mutex_unlock(&g_mme_mutex);
}
EXPORT_SYMBOL(mme_print_buffer_start);

static void mme_print_buffer_stop_locked(unsigned int module,
		struct mme_log_context *log_context, unsigned int type)
{
	if (module >= MME_MODULE_MAX || type >= MME_BUFFER_INDEX_MAX) {
		MMEERR("fail, module:%u, type:%u", module, type);
		return;
	}

	if (log_context == NULL) {
		MMEERR("fail, log_context is NULL, module:%u, type:%u", module, type);
		return;
	}

	if (log_context->data[type] == NULL) {
		MMEERR("fail, already end, module:%u, type:%u", module, type);
		return;
	}

	log_context->iter[type].start_pos = 0;
	log_context->iter[type].unit_idx = 0;
	log_context->iter[type].unit_count = 0;
	kfree(log_context->data[type]);
	log_context->data[type] = NULL;
	log_context->iter[type].iter_done = false;

	PRINT_DEBUG_TRACE_STATE("start", "%d", 0);
	PRINT_DEBUG_TRACE_STATE("iter_done", "%d", 0);
	PRINT_DEBUG_TRACE_STATE("buf_len", "%d", 0);
	PRINT_DEBUG_TRACE_STATE("pri_len", "%d", 0);
	PRINT_DEBUG_TRACE_STATE("log_units", "%u", 0);
	PRINT_DEBUG_TRACE_STATE("it_idx", "%u", 0);
	PRINT_DEBUG_TRACE_STATE("it_cnt", "%u", 0);
}

void mme_print_buffer_stop(unsigned int module, struct mme_log_context *log_context)
{
	unsigned int type;

	if (module >= MME_MODULE_MAX) {
		MMEERR("fail, module:%u", module);
		return;
	}

	if (log_context == NULL) {
		MMEERR("fail, log_context is NULL, module:%u", module);
		return;
	}

	mutex_lock(&g_mme_mutex);

	for (type = 0; type < MME_BUFFER_INDEX_MAX; type++)
		mme_print_buffer_stop_locked(module, log_context, type);

	mutex_unlock(&g_mme_mutex);
}
EXPORT_SYMBOL(mme_print_buffer_stop);

#define MIN_LOG_DATA_UNITS ( \
		MME_HEADER_UNIT_SIZE + \
		DIV_ROUND_UP((MME_FMT_SIZE + MME_PID_SIZE), MME_UNIT_SIZE))

static int mme_print_buffer_locked(unsigned int module, struct mme_log_context *log_context,
		unsigned int type, unsigned char *buf, int buf_len)
{
	int len = 0;
	unsigned int arg_idx, str_idx;
	mme_unit_t *log_buffer;
	unsigned int log_units;
	char *log_name;
	struct mme_log_iter *log_iter;
	struct mme_log_data *log_data;
	int print_pos = 0;

	if (module >= MME_MODULE_MAX || type >= MME_BUFFER_INDEX_MAX) {
		MMEERR("fail, module:%u, type:%u", module, type);
		return 0;
	}

	if (log_context == NULL) {
		MMEERR("fail, log_context is NULL, module:%u, type:%u", module, type);
		return 0;
	}

	log_iter = &log_context->iter[type];
	if (log_iter->iter_done)
		return 0;

	log_data = log_context->data[type];
	if (!log_data) {
		MMEERR("log_data is NULL, module:%u, type:%u",
				module, type);
		return 0;
	}

	log_buffer = g_mme_ring_buffer[module][type];
	log_units = g_mme_globals[module].buffer_units[type];
	log_name = g_mme_globals[module].module_buffer_name[type];
	if (!log_buffer || log_units == 0) {
		MMEERR("buffer is not registered, module:%u, type:%u",
				module, type);
		log_iter->iter_done = true;
		PRINT_DEBUG_TRACE_STATE("iter_done", "%d", 1);
		mme_trace_name_end("mme_print_buffer");
		return 0;
	}

	PRINT_DEBUG_TRACE_STATE("buf_len", "%d", buf_len);
	PRINT_DEBUG_TRACE_STATE("log_units", "%u", log_units);

	if (g_mme_print_debug)
		mme_trace_begin("%s", log_name);

	while(log_iter->unit_count < log_units) {
		uint8_t *seek_data_ptr;
		unsigned int seek_data_size;
		unsigned int seek_data_units;
		bool seek_data_have_local_str;
		char *seek_str_ptr;
		int print_len;
		int print_ret;
		uint64_t time;
		unsigned long rem_nsec;

		// init log_data
		log_data->fmt = NULL;

		// update seek_data_ptr, seek_data_ptr must inside log buffer
		if ((log_iter->unit_idx + MIN_LOG_DATA_UNITS) > log_units) {
			log_iter->unit_idx = 0;
			PRINT_DEBUG_TRACE_STATE("it_idx", "%u", log_iter->unit_idx);
			if (log_iter->unit_idx == log_iter->start_pos)
				break;
		}
		seek_data_ptr = (uint8_t *)&log_buffer[log_iter->unit_idx + MME_HEADER_UNIT_SIZE];

		// try parse timestamp
		log_data->timestamp = log_buffer[log_iter->unit_idx];
		if (log_data->timestamp == 0) {
			PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
			goto log_iter_error;
		}

		// try parse flag
		log_data->flag = log_buffer[log_iter->unit_idx + 1];
		if((log_data->flag & FLAG_HEADER_DATA_MASK) != FLAG_HEADER_DATA) {
			PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
			PRINT_DEBUG_TRACE_MARK("it_flag", "%llu", log_data->flag);
			goto log_iter_error;
		}

		// try parse cpu_id and is_irq
		log_data->cpu_id = (log_data->flag & FLAG_CPU_ID_MASK) >> FLAG_CPU_ID_OFFSET;
		log_data->is_irq = (log_data->flag & FLAG_IRQ_TOKEN_MASK) >> FLAG_IRQ_TOKEN_OFFSET;
		if (log_data->cpu_id >= MME_CPU_ID_MAX) {
			PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
			PRINT_DEBUG_TRACE_MARK("it_cpu", "%u", log_data->cpu_id);
			goto log_iter_error;
		}

		// try parse units
		log_data->units = (log_data->flag & FLAG_UNIT_NUM_MASK) >> FLAG_UNIT_NUM_OFFSET;
		if (log_data->units < MIN_LOG_DATA_UNITS ||
			log_iter->unit_idx + log_data->units >= log_units) {
			PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
			PRINT_DEBUG_TRACE_MARK("it_units", "%u", log_data->units);
			goto log_iter_error;
		}

		// try parse log_level
		log_data->log_level =
				(log_data->flag & FLAG_LOG_LEVEL_MASK) >> FLAG_LOG_LEVEL_OFFSET;
		if (log_data->log_level >= LOG_LEVEL_MAX) {
			PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
			PRINT_DEBUG_TRACE_MARK("it_log_lv", "%u", log_data->log_level);
			goto log_iter_error;
		}

		log_data->arg_num = 0;
		seek_data_size = MME_FMT_SIZE + MME_PID_SIZE;
		seek_data_have_local_str = false;
		for (arg_idx = 0; arg_idx < MME_DATA_MAX; arg_idx++) {
			log_data->args[arg_idx].type =
					(log_data->flag >> g_flag_shifts[arg_idx]) & 0x7;

			switch(log_data->args[arg_idx].type) {
			case DATA_FLAG_SIZE_1:
			case DATA_FLAG_SIZE_2:
			case DATA_FLAG_SIZE_4:
			case DATA_FLAG_SIZE_8:
			case DATA_FLAG_INT_POINTER:
			case DATA_FLAG_CODE_REGION_STRING:
				break;
			case DATA_FLAG_STACK_REGION_STRING:
				seek_data_have_local_str = true;
				break;
			default: // DATA_FLAG_INVALID
				arg_idx = MME_DATA_MAX;
				continue;
			}

			log_data->args[arg_idx].size =
					g_data_size_table[log_data->args[arg_idx].type];
			seek_data_size += log_data->args[arg_idx].size;
			log_data->arg_num++;
		}
		seek_data_units = MME_UNIT_NUM(seek_data_size);
		if ((!seek_data_have_local_str && log_data->units != seek_data_units) ||
			log_data->units < seek_data_units) {
			PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
			PRINT_DEBUG_TRACE_MARK("it_units", "%u", log_data->units);
			PRINT_DEBUG_TRACE_MARK("it_args", "%u", log_data->arg_num);
			if (g_mme_print_debug) {
				for (arg_idx = 0; arg_idx < log_data->arg_num; arg_idx++) {
					mme_trace_print("C|"MME_TRACE_ID"|pb_%u_%u_it_arg%u_t|%u\n",
							module, type, arg_idx, log_data->args[arg_idx].type);
					mme_trace_print("C|"MME_TRACE_ID"|pb_%u_%u_it_arg%u_t|0\n",
							module, type, arg_idx);
				}
			}
			goto log_iter_error;
		}

		log_data->pid = *((unsigned int *)seek_data_ptr);
		seek_data_ptr += MME_PID_SIZE;

		log_data->fmt = *((char **)seek_data_ptr);
		seek_data_ptr += MME_FMT_SIZE;
		if (!is_valid_and_readable(log_data->fmt)) {
			PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
			goto log_iter_error;
		}
		if (g_mme_print_debug)
			mme_trace_begin("%s", log_data->fmt);

		arg_idx = 0;
		seek_str_ptr = log_data->fmt;
		while ((seek_str_ptr = strchr(seek_str_ptr, '%')) != NULL) {
			seek_str_ptr++; // skip '%'
			if (!is_valid_and_readable(seek_str_ptr)) {
				PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
				goto log_iter_error;
			}
			if (*seek_str_ptr == '%') { // skip '%%'
				seek_str_ptr++;
				if (!is_valid_and_readable(seek_str_ptr)) {
					PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
					goto log_iter_error;
				}
				continue;
			}
			// skip flags, width, precision, length
			while (*seek_str_ptr != '\0' &&
				strchr("-+ #0*.0123456789hlLzjt", *seek_str_ptr) != NULL) {
				seek_str_ptr++;
				if (!is_valid_and_readable(seek_str_ptr)) {
					PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
					goto log_iter_error;
				}
			}
			if (*seek_str_ptr == '\0')
				break;
			if (arg_idx >= log_data->arg_num) {
				PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
				PRINT_DEBUG_TRACE_MARK("it_args", "%u", log_data->arg_num);
				goto log_iter_error;
			}
			log_data->args[arg_idx].fmt = seek_str_ptr;
			arg_idx++;
		}
		if (arg_idx != log_data->arg_num) {
			PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
			PRINT_DEBUG_TRACE_MARK("it_args", "%u", log_data->arg_num);
			goto log_iter_error;
		}

		for (arg_idx = 0; arg_idx < log_data->arg_num; arg_idx++) {
			log_data->args[arg_idx].is_pa = false;
			if (strncmp(log_data->args[arg_idx].fmt, "p4cc", 4) == 0 ||
				strncmp(log_data->args[arg_idx].fmt, "pa", 2) == 0) {
				if (log_data->args[arg_idx].type != DATA_FLAG_INT_POINTER) {
					PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
					goto log_iter_error;
				}
				log_data->args[arg_idx].is_pa = true;
			}
			if (log_data->args[arg_idx].fmt[0] == 's') {
				if (log_data->args[arg_idx].type != DATA_FLAG_CODE_REGION_STRING &&
					log_data->args[arg_idx].type != DATA_FLAG_STACK_REGION_STRING) {
					PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
					goto log_iter_error;
				}
			}
		}

		for (arg_idx = 0; arg_idx < log_data->arg_num; arg_idx++) {
			int max_length;
			bool find_null_char;

			log_data->args[arg_idx].value.size_8 = 0;

			switch(log_data->args[arg_idx].type) {
			case DATA_FLAG_CODE_REGION_STRING:
				seek_str_ptr = *((char **)seek_data_ptr);
				if (!is_valid_and_readable(seek_str_ptr)) {
					PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
					goto log_iter_error;
				}
				log_data->args[arg_idx].ptr = seek_data_ptr;
				log_data->args[arg_idx].value.str = seek_str_ptr;
				break;
			case DATA_FLAG_STACK_REGION_STRING:
				max_length = (log_data->units - MME_HEADER_UNIT_SIZE) *
						MME_UNIT_SIZE - MME_POINTER_SIZE - seek_data_size;
				find_null_char = false;
				// skip local str ptr in data
				log_data->args[arg_idx].size = MME_POINTER_SIZE;
				log_data->args[arg_idx].ptr = (seek_data_ptr + MME_POINTER_SIZE);
				seek_str_ptr = (char *)(log_data->args[arg_idx].ptr);
				log_data->args[arg_idx].value.str = seek_str_ptr;
				// at least 1 char to store null char
				if (max_length < 1) {
					PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
					goto log_iter_error;
				}
				if (max_length > MAX_STACK_STR_SIZE) {
					PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
					goto log_iter_error;
				}
				for (str_idx = 0; str_idx < max_length; str_idx++) {
					if (*seek_str_ptr == '\0') {
						find_null_char = true;
						log_data->args[arg_idx].size++;
						break;
					}
					log_data->args[arg_idx].size++;
					seek_str_ptr++;
					if (!is_valid_and_readable(seek_str_ptr)) {
						PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
						goto log_iter_error;
					}
				}
				if (!find_null_char) {
					PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
					goto log_iter_error;
				}
				log_data->args[arg_idx].size =
						ALIGN_4_BYTES(log_data->args[arg_idx].size);
				seek_data_size += log_data->args[arg_idx].size;
				seek_data_units = MME_UNIT_NUM(seek_data_size);
				break;
			case DATA_FLAG_INT_POINTER:
				// skip ptr in data
				if (log_data->args[arg_idx].is_pa) {
					log_data->args[arg_idx].ptr =
							(seek_data_ptr + MME_POINTER_SIZE);
					log_data->args[arg_idx].value.ptr =
							(void *)log_data->args[arg_idx].ptr;
				} else {
					log_data->args[arg_idx].ptr = seek_data_ptr;
					log_data->args[arg_idx].value.ptr =
							*((void **)log_data->args[arg_idx].ptr);
					if (!is_valid_and_readable(log_data->args[arg_idx].value.ptr)) {
						PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
						goto log_iter_error;
					}
				}
				break;
			case DATA_FLAG_SIZE_1:
				log_data->args[arg_idx].ptr = seek_data_ptr;
				log_data->args[arg_idx].value.size_1 =
						*((uint8_t *)log_data->args[arg_idx].ptr);
				break;
			case DATA_FLAG_SIZE_2:
				log_data->args[arg_idx].ptr = seek_data_ptr;
				log_data->args[arg_idx].value.size_2 =
						*((uint16_t *)log_data->args[arg_idx].ptr);
				break;
			case DATA_FLAG_SIZE_4:
				log_data->args[arg_idx].ptr = seek_data_ptr;
				log_data->args[arg_idx].value.size_4 =
						*((uint32_t *)log_data->args[arg_idx].ptr);
				break;
			case DATA_FLAG_SIZE_8:
				log_data->args[arg_idx].ptr = seek_data_ptr;
				log_data->args[arg_idx].value.size_8 =
						*((uint64_t *)log_data->args[arg_idx].ptr);
				break;
			default:
				PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
				goto log_iter_error;
			}
			seek_data_ptr += log_data->args[arg_idx].size;
		}
		if (log_data->units != seek_data_units) {
			PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
			PRINT_DEBUG_TRACE_MARK("it_units", "%u", log_data->units);
			PRINT_DEBUG_TRACE_MARK("it_args", "%u", log_data->arg_num);
			if (g_mme_print_debug) {
				for (arg_idx = 0; arg_idx < log_data->arg_num; arg_idx++) {
					mme_trace_print("C|"MME_TRACE_ID"|pb_%u_%u_it_arg%u_t|%u\n",
							module, type, arg_idx, log_data->args[arg_idx].type);
					mme_trace_print("C|"MME_TRACE_ID"|pb_%u_%u_it_arg%u_t|0\n",
							module, type, arg_idx);
				}
			}
			goto log_iter_error;
		}

		print_pos = len;
		print_len = len;
		time = log_data->timestamp;
		rem_nsec = do_div(time, 1000000000);
		print_ret = snprintf(buf + print_len, buf_len - print_len, "[%5lu.%06lu][PID:%06u][%s]",
				(unsigned long)time, rem_nsec / 1000, log_data->pid, log_name);
		if (print_ret < 0) {
			if (g_mme_print_debug) {
				if (log_data->fmt)
					mme_trace_end("%s", log_data->fmt);
			}
			break;
		}
		print_len += print_ret;
		if (print_len >= buf_len) {
			if (g_mme_print_debug) {
				if (log_data->fmt)
					mme_trace_end("%s", log_data->fmt);
			}
			break;
		}

		switch(log_data->arg_num) {
		case 0:
			print_ret = mme_snprintf(buf + print_len, buf_len - print_len,
					log_data->fmt);
			break;
		case 1:
			print_ret = mme_snprintf(buf + print_len, buf_len - print_len,
					log_data->fmt,
					log_data->args[0].value);
			break;
		case 2:
			print_ret = mme_snprintf(buf + print_len, buf_len - print_len,
					log_data->fmt,
					log_data->args[0].value, log_data->args[1].value);
			break;
		case 3:
			print_ret = mme_snprintf(buf + print_len, buf_len - print_len,
					log_data->fmt,
					log_data->args[0].value, log_data->args[1].value,
					log_data->args[2].value);
			break;
		case 4:
			print_ret = mme_snprintf(buf + print_len, buf_len - print_len,
					log_data->fmt,
					log_data->args[0].value, log_data->args[1].value,
					log_data->args[2].value, log_data->args[3].value);
			break;
		case 5:
			print_ret = mme_snprintf(buf + print_len, buf_len - print_len,
					log_data->fmt,
					log_data->args[0].value, log_data->args[1].value,
					log_data->args[2].value, log_data->args[3].value,
					log_data->args[4].value);
			break;
		case 6:
			print_ret = mme_snprintf(buf + print_len, buf_len - print_len,
					log_data->fmt,
					log_data->args[0].value, log_data->args[1].value,
					log_data->args[2].value, log_data->args[3].value,
					log_data->args[4].value, log_data->args[5].value);
			break;
		case 7:
			print_ret = mme_snprintf(buf + print_len, buf_len - print_len,
					log_data->fmt,
					log_data->args[0].value, log_data->args[1].value,
					log_data->args[2].value, log_data->args[3].value,
					log_data->args[4].value, log_data->args[5].value,
					log_data->args[6].value);
			break;
		case 8:
			print_ret = mme_snprintf(buf + print_len, buf_len - print_len,
					log_data->fmt,
					log_data->args[0].value, log_data->args[1].value,
					log_data->args[2].value, log_data->args[3].value,
					log_data->args[4].value, log_data->args[5].value,
					log_data->args[6].value, log_data->args[7].value);
			break;
		case 9:
			print_ret = mme_snprintf(buf + print_len, buf_len - print_len,
					log_data->fmt,
					log_data->args[0].value, log_data->args[1].value,
					log_data->args[2].value, log_data->args[3].value,
					log_data->args[4].value, log_data->args[5].value,
					log_data->args[6].value, log_data->args[7].value,
					log_data->args[8].value);
			break;
		case 10:
			print_ret = mme_snprintf(buf + print_len, buf_len - print_len,
					log_data->fmt,
					log_data->args[0].value, log_data->args[1].value,
					log_data->args[2].value, log_data->args[3].value,
					log_data->args[4].value, log_data->args[5].value,
					log_data->args[6].value, log_data->args[7].value,
					log_data->args[8].value, log_data->args[9].value);
			break;
		case 11:
			print_ret = mme_snprintf(buf + print_len, buf_len - print_len,
					log_data->fmt,
					log_data->args[0].value, log_data->args[1].value,
					log_data->args[2].value, log_data->args[3].value,
					log_data->args[4].value, log_data->args[5].value,
					log_data->args[6].value, log_data->args[7].value,
					log_data->args[8].value, log_data->args[9].value,
					log_data->args[10].value);
			break;
		case 12:
			print_ret = mme_snprintf(buf + print_len, buf_len - print_len,
					log_data->fmt,
					log_data->args[0].value, log_data->args[1].value,
					log_data->args[2].value, log_data->args[3].value,
					log_data->args[4].value, log_data->args[5].value,
					log_data->args[6].value, log_data->args[7].value,
					log_data->args[8].value, log_data->args[9].value,
					log_data->args[10].value, log_data->args[11].value);
			break;
		case 13:
			print_ret = mme_snprintf(buf + print_len, buf_len - print_len,
					log_data->fmt,
					log_data->args[0].value, log_data->args[1].value,
					log_data->args[2].value, log_data->args[3].value,
					log_data->args[4].value, log_data->args[5].value,
					log_data->args[6].value, log_data->args[7].value,
					log_data->args[8].value, log_data->args[9].value,
					log_data->args[10].value, log_data->args[11].value,
					log_data->args[12].value);
			break;
		case 14:
			print_ret = mme_snprintf(buf + print_len, buf_len - print_len,
					log_data->fmt,
					log_data->args[0].value, log_data->args[1].value,
					log_data->args[2].value, log_data->args[3].value,
					log_data->args[4].value, log_data->args[5].value,
					log_data->args[6].value, log_data->args[7].value,
					log_data->args[8].value, log_data->args[9].value,
					log_data->args[10].value, log_data->args[11].value,
					log_data->args[12].value, log_data->args[13].value);
			break;
		case 15:
			print_ret = mme_snprintf(buf + print_len, buf_len - print_len,
					log_data->fmt,
					log_data->args[0].value, log_data->args[1].value,
					log_data->args[2].value, log_data->args[3].value,
					log_data->args[4].value, log_data->args[5].value,
					log_data->args[6].value, log_data->args[7].value,
					log_data->args[8].value, log_data->args[9].value,
					log_data->args[10].value, log_data->args[11].value,
					log_data->args[12].value, log_data->args[13].value,
					log_data->args[14].value);
			break;
		default:
			PRINT_DEBUG_TRACE_MARK("it_err", "%d", __LINE__);
			goto log_iter_error;
		}

		if (print_ret < 0) {
			if (g_mme_print_debug) {
				if (log_data->fmt)
					mme_trace_end("%s", log_data->fmt);
			}
			break;
		}
		print_len += print_ret;
		if (print_len >= buf_len) {
			if (g_mme_print_debug) {
				if (log_data->fmt)
					mme_trace_end("%s", log_data->fmt);
			}
			break;
		}
		if (g_mme_print_debug)
			mme_trace_begin("%s", buf + print_pos);

		len = print_len;
		PRINT_DEBUG_TRACE_STATE("pri_len", "%d", len);
		log_iter->unit_idx += log_data->units;
		log_iter->unit_count += log_data->units;
		PRINT_DEBUG_TRACE_STATE("it_idx", "%u", log_iter->unit_idx);
		PRINT_DEBUG_TRACE_STATE("it_cnt", "%u", log_iter->unit_count);
		if (g_mme_print_debug) {
			mme_trace_end("%s", buf + print_pos);
			mme_trace_end("%s", log_data->fmt);
		}
		if (log_iter->unit_idx == log_iter->start_pos)
			break;
		continue;

log_iter_error:
		log_iter->unit_idx++;
		log_iter->unit_count++;
		PRINT_DEBUG_TRACE_STATE("it_idx", "%u", log_iter->unit_idx);
		PRINT_DEBUG_TRACE_STATE("it_cnt", "%u", log_iter->unit_count);
		if (g_mme_print_debug) {
			if (log_data->fmt)
				mme_trace_end("%s", log_data->fmt);
		}
		if (log_iter->unit_idx == log_iter->start_pos)
			break;
	}

	if (log_iter->unit_count >= log_units) {
		log_iter->iter_done = true;
		PRINT_DEBUG_TRACE_STATE("iter_done", "%d", 1);
	}

	if (g_mme_print_debug)
		mme_trace_end("%s", log_name);

	return len;
}

int mme_print_buffer(unsigned int module, struct mme_log_context *log_context,
		unsigned char *buf, int buf_len)
{
	int len = 0;
	unsigned int type;

	mme_trace_name_beg("mme_print_buffer");

	if (module >= MME_MODULE_MAX) {
		MMEERR("fail, module:%u", module);
		mme_trace_name_end("mme_print_buffer");
		return 0;
	}

	if (log_context == NULL) {
		MMEERR("fail, log_context is NULL, module:%u", module);
		return 0;
	}

	if (buf_len <= 0) {
		mme_trace_name_end("mme_print_buffer");
		return 0;
	}

	mutex_lock(&g_mme_mutex);

	if (!g_mme_globals[module].enable) {
		mutex_unlock(&g_mme_mutex);
		mme_trace_name_end("mme_print_buffer");
		return 0;
	}

	for (type = 0; type < MME_BUFFER_INDEX_MAX; type++)
		len += mme_print_buffer_locked(module, log_context, type, buf + len, buf_len - len);

	mutex_unlock(&g_mme_mutex);
	mme_trace_name_end("mme_print_buffer");
	return len;
}
EXPORT_SYMBOL(mme_print_buffer);
