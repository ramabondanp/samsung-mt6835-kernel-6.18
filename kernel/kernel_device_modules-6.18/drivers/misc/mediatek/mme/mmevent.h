/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#ifndef __MMEVENT_H__
#define __MMEVENT_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "mmevent_common.h"

#define MME_VERSION_STRING "version"
#define MME_VERSION_NUMBER 1
#define MME_SECTION_MAX 24
#define MME_DATA_MAX 15
#define MME_MODULE_NAME_LEN 16
#define MME_CPU_ID_MAX 12

enum mme_log_modules {
	MME_MODULE_DISP = 0,
	MME_MODULE_MMSYS,
	MME_MODULE_VIDEO,
	MME_MODULE_CAMERA,
	MME_MODULE_TEST,
	MME_MODULE_MAX
};

enum mme_buffer_index {
	MME_BUFFER_INDEX_0,
	MME_BUFFER_INDEX_1,
	MME_BUFFER_INDEX_2,
	MME_BUFFER_INDEX_3,
	MME_BUFFER_INDEX_4,
	MME_BUFFER_INDEX_5,
	MME_BUFFER_INDEX_6,
	MME_BUFFER_INDEX_7,
	MME_BUFFER_INDEX_8,
	MME_BUFFER_INDEX_9,
	MME_BUFFER_INDEX_MAX
};

enum mme_log_level {
	LOG_LEVEL_ERROR = 0,
	LOG_LEVEL_WARN,  // 1
	LOG_LEVEL_INFO,  // 2
	LOG_LEVEL_DEBUG, // 3
	LOG_LEVEL_MAX
};

enum mme_log_type {
	LOG_TYPE_BASIC = 0,
	LOG_TYPE_CPU_ID
};

enum mme_invalid_flag {
	INVALID_FLAG_HEADER = 100,
	INVALID_MODULE_TOKEN,
	INVALID_MISMATCH_UNIT_SIZE,
	INVALID_SMALL_UNIT_SIZE,
	INVALID_LOG_LEVEL,
	INVALID_FLAG_TYPE
};

struct android_time {
	unsigned int year;
	unsigned int month;
	unsigned int day;
	unsigned int hour;
	unsigned int minute;
	unsigned int second;
	unsigned int microsecond;
};

struct mme_section_info_t {
	const char *ko_name;
	const char *section_name;
	unsigned long section_base_addr;
	size_t section_size;
	u32 core_size;
	u32 init_size;
};

struct mme_module_t {
	unsigned int enable;
	int start;
	unsigned int module;
	char module_buffer_name[MME_BUFFER_INDEX_MAX][MME_MODULE_NAME_LEN];
	unsigned int write_pointer[MME_BUFFER_INDEX_MAX];
	unsigned int buffer_units[MME_BUFFER_INDEX_MAX];
	unsigned int buffer_bytes[MME_BUFFER_INDEX_MAX];
	unsigned int buffer_start_pos[MME_BUFFER_INDEX_MAX]; // start postion of the debug buffer
	unsigned int module_dump_bytes;
	unsigned int reserve[2];
};

typedef uint64_t mme_unit_t;

struct mme_header_t {
	unsigned int module_number;
	unsigned int module_info_size;
	unsigned int pid_number;
	unsigned int pid_info_size;
	unsigned long long kernel_time;
	struct android_time android_time;
	unsigned int unit_size;
	unsigned int reserve[2];
};

struct pid_info_t {
	unsigned int pid;
	char name[TASK_COMM_LEN];
};

extern struct mutex g_mme_mutex;
extern struct mme_section_info_t g_mme_sections[MME_SECTION_MAX];
extern unsigned int g_mme_section_count;
extern struct mme_module_t g_mme_globals[MME_MODULE_MAX];
extern mme_unit_t *g_mme_ring_buffer[MME_MODULE_MAX][MME_BUFFER_INDEX_MAX];
extern unsigned int g_ring_buffer_units[MME_MODULE_MAX][MME_BUFFER_INDEX_MAX];
extern unsigned int g_flag_shifts[MME_DATA_MAX];

extern bool g_print_mme_log[MME_MODULE_MAX];

enum data_flag_t {
	DATA_FLAG_INVALID = 0,
	DATA_FLAG_SIZE_1 = 1,
	DATA_FLAG_SIZE_2 = 2,
	DATA_FLAG_SIZE_4 = 3,
	DATA_FLAG_SIZE_8 = 4,
	DATA_FLAG_STACK_REGION_STRING = 5,
	DATA_FLAG_INT_POINTER = 6,
	DATA_FLAG_CODE_REGION_STRING = 7,
	DATA_FLAG_MAX,
};

#define FLAG_INT_POINTER_SIZE 16

extern const int g_data_size_table[DATA_FLAG_MAX];

typedef void (*mme_dump_callback)(char *buf, int buf_size, int *dump_size);

extern int mme_register_section(struct module *mod, const char *section_name, const char *in_code_str);
extern void mme_register_dump_callback(unsigned int module, mme_dump_callback func);
extern bool mme_register_buffer(unsigned int module, char *module_buffer_name, unsigned int type,
		unsigned int buffer_size);
extern void mme_clear_buffer(unsigned int module, unsigned int type);
extern void mme_snapshot_buffer(unsigned int module, unsigned int src_type, unsigned int dst_type);
extern uint8_t *mmevent_log(mme_unit_t timestamp, unsigned int length, mme_unit_t flag,
		unsigned int module, unsigned int type, unsigned int log_level,
		unsigned int log_type);

extern void mme_module_pause(unsigned int module);
extern void mme_log_pause(void);
extern void mme_module_start(unsigned int module);
extern void mme_log_start(void);

/* =MME HEADER FLAG BITMASK=      6666555555555544444444443333333333222222222211111111110000000000
 *                                3210987654321098765432109876543210987654321098765432109876543210
 *                                ||||||||||||||||||||||||||||||||||||||||||||||||||||||||||||||||
 * FLAG_HEADER____________________101010||||||||||||||||||||||||||||||||||||||||||||||||||||||||||
 * CPU_ID(optional)_____________________xxxx||||||||||||||||||||||||||||||||||||||||||||||||||||||
 * UNIT_SIZE________________________________xxxxxx||||||||||||||||||||||||||||||||||||||||||||||||
 * IS_IRQ(optional)_______________________________x|||||||||||||||||||||||||||||||||||||||||||||||
 * LOG_LEVEL_ERROR_________________________________00|||||||||||||||||||||||||||||||||||||||||||||
 * LOG_LEVEL_WARN__________________________________01|||||||||||||||||||||||||||||||||||||||||||||
 * LOG_LEVEL_INFO__________________________________10|||||||||||||||||||||||||||||||||||||||||||||
 * LOG_LEVEL_DEBUG_________________________________11|||||||||||||||||||||||||||||||||||||||||||||
 * MME_DATA_15_FLAG__________________________________xxx||||||||||||||||||||||||||||||||||||||||||
 * MME_DATA_14_FLAG_____________________________________xxx|||||||||||||||||||||||||||||||||||||||
 * MME_DATA_13_FLAG________________________________________xxx||||||||||||||||||||||||||||||||||||
 * MME_DATA_12_FLAG___________________________________________xxx|||||||||||||||||||||||||||||||||
 * MME_DATA_11_FLAG______________________________________________xxx||||||||||||||||||||||||||||||
 * MME_DATA_10_FLAG_________________________________________________xxx|||||||||||||||||||||||||||
 * MME_DATA_09_FLAG____________________________________________________xxx||||||||||||||||||||||||
 * MME_DATA_08_FLAG_______________________________________________________xxx|||||||||||||||||||||
 * MME_DATA_07_FLAG__________________________________________________________xxx||||||||||||||||||
 * MME_DATA_06_FLAG_____________________________________________________________xxx|||||||||||||||
 * MME_DATA_05_FLAG________________________________________________________________xxx||||||||||||
 * MME_DATA_04_FLAG___________________________________________________________________xxx|||||||||
 * MME_DATA_03_FLAG______________________________________________________________________xxx||||||
 * MME_DATA_02_FLAG_________________________________________________________________________xxx|||
 * MME_DATA_01_FLAG____________________________________________________________________________xxx
 *
 * =MME LOG ARRANGEMENT=
 *
 * [timestamp] [header_flag] [pid   ] [format_str   ] [DATA_1(optional)] ... [DATA_15(optional)]
 *  8Bytes      8Bytes        4Bytes   8Bytes          nBytes                 nBytes
 *
 */
// Do not use sizeof(char *), or it will cause 32bit platform shift 4 bytes.
#define MME_POINTER_SIZE 8

#define MME_UNIT_SIZE sizeof(mme_unit_t)

#define MME_HEADER_UNIT_SIZE 2 // time(8bit), flag(8bit)
#define MME_PID_SIZE 4  // PID 4 byte
#define MME_FMT_SIZE MME_POINTER_SIZE
#define MME_TIMER_SIZE 8
#define MME_FLAG_SIZE 8
#define MME_HEADER_SIZE 16

#define RESERVE_BUFFER_UNITS 64

#define MAX_PID_COUNT 480

#define MAX_STACK_STR_SIZE 1015

#define MME_MAX_UNIT_NUM 256

#define MME_UNIT_NUM(x) ((((x) + 7) >> 3) + MME_HEADER_UNIT_SIZE)

#define FLAG_HEADER_DATA_OFFSET 58
#define FLAG_CPU_ID_OFFSET 54
#define FLAG_UNIT_NUM_OFFSET 48
#define FLAG_IRQ_TOKEN_OFFSET 47
#define FLAG_LOG_LEVEL_OFFSET 45
#define FLAG_HEADER_DATA_MASK (0x3FULL << FLAG_HEADER_DATA_OFFSET)
#define FLAG_UNIT_NUM_MASK (0x3FULL << FLAG_UNIT_NUM_OFFSET)
#define FLAG_CPU_ID_MASK (0xFULL << FLAG_CPU_ID_OFFSET)
#define FLAG_IRQ_TOKEN_MASK (0x1ULL << FLAG_IRQ_TOKEN_OFFSET)
#define FLAG_LOG_LEVEL_MASK (0x3ULL << FLAG_LOG_LEVEL_OFFSET)
#define FLAG_HEADER_DATA (0x2AULL << FLAG_HEADER_DATA_OFFSET)

#define EXTEND_STRING_BUFFER_SIZE MAX_STACK_STR_SIZE
extern spinlock_t g_mme_extend_buf_lock;
extern char g_mme_extend_buf[EXTEND_STRING_BUFFER_SIZE];

#ifdef __cplusplus
}
#endif
#endif
