/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#ifndef __MMEVENT_COMMON_H__
#define __MMEVENT_COMMON_H__

#ifdef __cplusplus
extern "C" {
#endif

// for current->tgid, raw_smp_processor_id, in_irq
#include <linux/sched.h>

// for sched_clock
#include <linux/sched/clock.h>

// for uint8_t, uint64_t
#include <linux/types.h>

// for pr_info, vsnprintf
#include <linux/printk.h>

// for static_assert
#include <linux/build_bug.h>

// for spinlock_t
#include <linux/spinlock.h>

// for mutex_t
#include <linux/mutex.h>

// for atomic_t
#include <linux/atomic.h>

// for vmalloc
#include <linux/vmalloc.h>

// for module_t
#include <linux/module.h>

// for tacing
#include <linux/trace_events.h>

// for __pa_nodebug, __pa_symbol_nodebug, __pa
#include <asm/memory.h>

/* If it is 64bit use __pa_nodebug,
 * otherwise use __pa_symbol_nodebug or __pa
 */
#ifndef __pa_nodebug
#ifdef __pa_symbol_nodebug
#define __pa_nodebug __pa_symbol_nodebug
#else
#define __pa_nodebug __pa
#endif
#endif

#define MME_TRACE_ID "268373760" //0xFFF0F00

#define ALIGN_4_BYTES(x) (((x) + 3) & ~0x03)
#define ALIGN_8_BYTES(x) (((x) + 7) & ~0x07)

extern bool g_mme_debug_on;
extern bool g_mme_trace_on;

#define MMEINFO(fmt, arg...) \
	do { \
		if (g_mme_debug_on) \
			pr_info("MME:%s(): "fmt"\n", __func__, ##arg); \
	} while (0)

#define MMEMSG(fmt, arg...) pr_info("MME: %s(): "fmt"\n", __func__, ##arg)
#define MMEERR(fmt, arg...) pr_info("MME ERROR: %s(): "fmt"\n", __func__, ##arg)

static inline int mme_snprintf(char *buf, size_t buf_size, const char *fmt, ...)
{
	va_list args;
	int ret;

	va_start(args, fmt);
	ret = vsnprintf(buf, buf_size, fmt, args);
	va_end(args);
	return ret;
}

static inline int mme_scnprintf(char *buf, size_t buf_size, const char *fmt, ...)
{
	va_list args;
	int ret;

	va_start(args, fmt);
	ret = vscnprintf(buf, buf_size, fmt, args);
	va_end(args);
	return ret;
}

#if IS_ENABLED(CONFIG_TRACING)
#define _mme_trace_puts(str) \
	do { \
		/* Avoid trace_puts use __builtin_constant_p flow */ \
		char *mme_trace_put_str = str; \
		trace_puts(mme_trace_put_str); \
	} while (0)
#else
#define _mme_trace_puts(str) pr_info("trace_puts: %s\n", str)
#endif

void _mme_trace_print(char *fmt, ...);

#define mme_trace_print(fmt, args...) \
	do { \
		if (g_mme_trace_on) \
			_mme_trace_print(fmt, ##args); \
	} while (0)

#define mme_trace_name_beg(name) \
	do { \
		if (g_mme_trace_on) { \
			_mme_trace_puts("B|"MME_TRACE_ID"|"name"\n"); \
		} \
	} while (0)

#define mme_trace_name_end(name) \
	do { \
		if (g_mme_trace_on) { \
			_mme_trace_puts("E|"MME_TRACE_ID"|"name"\n"); \
		} \
	} while (0)

#define mme_trace_begin(fmt, args...) \
	mme_trace_print("B|"MME_TRACE_ID"|"fmt"\n", ##args)

#define mme_trace_end(fmt, args...) \
	mme_trace_print("E|"MME_TRACE_ID"|"fmt"\n", ##args)

#define mme_trace_state(tag, value) \
	mme_trace_print("C|"MME_TRACE_ID"|"tag"|%d\n", value)

#define mme_trace_state64(tag, value) \
	mme_trace_print("C|"MME_TRACE_ID"|"tag"|%llu\n", value)

#define mme_trace_mark(tag, value) \
	do { \
		if (g_mme_trace_on) { \
			_mme_trace_print("C|"MME_TRACE_ID"|"tag"|%d\n", value); \
			_mme_trace_puts("C|"MME_TRACE_ID"|"tag"|0\n"); \
		} \
	} while (0)

#define mme_trace_mark64(tag, value) \
	do { \
		if (g_mme_trace_on) { \
			_mme_trace_print("C|"MME_TRACE_ID"|"tag"|%llu\n", value); \
			_mme_trace_puts("C|"MME_TRACE_ID"|"tag"|0\n"); \
		} \
	} while (0)

#define mme_trace_signal(tag) \
	do { \
		if (g_mme_trace_on) { \
			_mme_trace_puts("C|"MME_TRACE_ID"|"tag"|1\n"); \
			_mme_trace_puts("C|"MME_TRACE_ID"|"tag"|0\n"); \
		} \
	} while (0)

static inline long check_address_readable(void *addr)
{
	char c;

	return copy_from_kernel_nofault(&c, addr, sizeof(c));
}

static inline bool is_valid_and_readable(void *addr)
{
	return check_address_readable(addr) == 0;
}

void str_hash_init(void);
void str_hash_add(unsigned long key, char *value);
char *str_hash_get(unsigned long key);
char *dump_str_hash_to_buffer(unsigned int *buffer_size);

int get_rodata_section_by_name(struct module *mod, const char *section_name, unsigned long *base,
		size_t *size);

int get_rodata_section_by_str(struct module *mod, const char *in_code_str, unsigned long *base,
		size_t *size);

#ifdef __cplusplus
}
#endif
#endif
