/* SPDX-License-Identifier: GPL-2.0
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __MMEXT_UTILS_H__
#define __MMEXT_UTILS_H__

#include <linux/string.h>
#include <linux/printk.h>

extern bool g_mmext_utils_debug;

#define MMEXT_INFO(fmt, arg...) \
	do { \
		if (g_mmext_utils_debug) \
			pr_info("MMEXT_INFO: %s(%d): "fmt"\n", __func__, __LINE__, ##arg); \
	} while (0)

#define MMEXT_MSG(fmt, arg...) pr_info("MMEXT_MSG: %s(%d): "fmt"\n", __func__, __LINE__, ##arg)
#define MMEXT_ERR(fmt, arg...) pr_info("MMEXT_ERR: %s(%d): "fmt"\n", __func__, __LINE__, ##arg)

int32_t mmext_utils_init(void);

int32_t mmext_utils_dump(char *buf, size_t size);

void mmext_utils_debug_command(char *cmd);

#endif //__MMEXT_UTILS_H__
