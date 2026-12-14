/* SPDX-License-Identifier: GPL-2.0
 * Copyright (c) 2020 MediaTek Inc.
 */

#ifndef __MVPU_DECODER_V1_OSAL_H
#define __MVPU_DECODER_V1_OSAL_H

/* switch */
#ifdef __KERNEL__
#define MVPU_ENV_KERNEL 1
#else
#define MVPU_ENV_KERNEL 0
#endif

/* basic data type */
#if MVPU_ENV_KERNEL
#include <linux/types.h>
#else
#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#endif

/* packed */
#if MVPU_ENV_KERNEL == 0
#if !defined(__packed)
#endif
#endif

/* memory */
#if MVPU_ENV_KERNEL
#include <linux/gfp.h>
#include <linux/slab.h>
static inline void *mvpu_malloc(size_t sz)
{
	return kmalloc(sz, GFP_KERNEL);
}
static inline void *mvpu_zalloc(size_t sz)
{
	return kzalloc(sz, GFP_KERNEL);
}
static inline void *mvpu_realloc(void *p, size_t s)
{
	return krealloc(p, s, GFP_KERNEL);
}
static inline void *mvpu_calloc(size_t n, size_t s)
{
	return kcalloc(n, s, GFP_KERNEL);
}
static inline void mvpu_free(void *p)
{
	kfree(p);
}
#else
#include <stdlib.h>
#include <string.h>
static inline void *mvpu_malloc(size_t sz)
{
	return malloc(sz);
}
static inline void *mvpu_zalloc(size_t sz)
{
	void *p = malloc(sz);
	if (p)
		memset(p, 0, sz);
	return p;
}
static inline void *mvpu_realloc(void *p, size_t s)
{
	return realloc(p, s);
}
static inline void *mvpu_calloc(size_t n, size_t s)
{
	return calloc(n, s);
}
static inline void mvpu_free(void *p)
{
	free(p);
}
#endif

/* log */
#if MVPU_ENV_KERNEL
#include <linux/device.h>
#include <linux/printk.h>

#define mvpu_log_info(fmt, args...) pr_info(fmt, ##args)
#define mvpu_log_err(fmt, args...)  pr_info(fmt, ##args)
#define mvpu_log_dbg(fmt, args...)  pr_info(fmt, ##args)

#else
#include <stdarg.h>
#include <stdio.h>
#define mvpu_log_info(fmt, args...) printf(fmt, ##args)
#define mvpu_log_err(fmt, args...) mvpu_log_info(fmt, ##args)
#define mvpu_log_dbg(fmt, args...) mvpu_log_info(fmt, ##args)

#endif

#endif /* __MVPU_DECODER_V1_OSAL_H */
