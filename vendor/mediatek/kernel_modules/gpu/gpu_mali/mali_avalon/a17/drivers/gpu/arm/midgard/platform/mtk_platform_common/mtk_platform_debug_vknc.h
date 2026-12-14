/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __MTK_PLATFORM_DEBUG_VKNC_H__
#define __MTK_PLATFORM_DEBUG_VKNC_H__

#include <linux/string.h>
#include <linux/kernel.h>

int mtk_vknc_debug_debugfs_init(struct kbase_device *kbdev);

enum VKNC_LOG_LEVEL
{
	VKNC_LOG_LEVEL_ONLY_ERROR = 0,
	VKNC_LOG_LEVEL_ONLY_ERROR_AND_WARNNING = 1,
	VKNC_LOG_LEVEL_ALL = 2,
	VKNC_LOG_LEVEL_DETAILED = 3,
};

#define MTK_VKNC_KLOGE(kbdev, format, ...) 																						\
	do { 																														\
		if (likely(kbdev->vknc_debug_mode >= VKNC_LOG_LEVEL_ONLY_ERROR))														\
		{ 																														\
			if (likely(kbdev->vknc_debug_mode < VKNC_LOG_LEVEL_DETAILED))	 													\
				dev_err(kbdev->dev, "[VKNC][ERROR] " format, ##__VA_ARGS__); 													\
			else 																												\
				dev_err(kbdev->dev, "[VKNC][ERROR] (%s:%d) %s: " format, __FILE_NAME__, __LINE__, __FUNCTION__, ##__VA_ARGS__);	\
		} 																														\
	} while (false) 																											\

#define MTK_VKNC_KLOGW(kbdev, format, ...) 																						\
	do { 																														\
		if (unlikely(kbdev->vknc_debug_mode >= VKNC_LOG_LEVEL_ONLY_ERROR_AND_WARNNING ))										\
		{ 																														\
			if (kbdev->vknc_debug_mode < VKNC_LOG_LEVEL_DETAILED) 																\
				dev_warn(kbdev->dev, "[VKNC][WARN] " format, ##__VA_ARGS__); 													\
			else 																												\
				dev_warn(kbdev->dev, "[VKNC][WARN] (%s:%d) %s: " format, __FILE_NAME__, __LINE__, __FUNCTION__, ##__VA_ARGS__);	\
		} 																														\
	} while (false) 																											\

#define MTK_VKNC_KLOGI(kbdev, format, ...) 																						\
	do { 																														\
		if (unlikely(kbdev->vknc_debug_mode >= VKNC_LOG_LEVEL_ALL))																\
		{ 																														\
			if (kbdev->vknc_debug_mode < VKNC_LOG_LEVEL_DETAILED) 																\
				dev_info(kbdev->dev, "[VKNC][INFO] " format, ##__VA_ARGS__); 													\
			else 																												\
				dev_info(kbdev->dev, "[VKNC][INFO] (%s:%d) %s: " format, __FILE_NAME__, __LINE__, __FUNCTION__, ##__VA_ARGS__);	\
		} 																														\
	} while (false) 																											\



#define TRACE_LEN 256
void vknc_trace_write(const char *format, ...);


#endif /* __MTK_PLATFORM_DEBUG_VKNC_H__ */
