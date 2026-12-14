/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2024 MediaTek Inc.
 */
#ifndef __SBE_MINIPROGRAM_H__
#define __SBE_MINIPROGRAM_H__

#include <linux/types.h>

/* Buffer size definitions for activity switch parsing */
#define SBE_PKG_NAME_LEN 64
#define SBE_ACTIVITY_NAME_LEN 128

/* Mini Program Type Enumeration */
enum miniprogram_type {
	MINIPROGRAM_TYPE_UNKNOWN = 0,
	MINIPROGRAM_TYPE_WECHAT = 1,
	MINIPROGRAM_TYPE_ALIPAY = 2,
	MINIPROGRAM_TYPE_DOUYIN = 3
};

/**
 * sbe_miniprogram_check - Check if activity is a mini program
 * @package_name: Package name
 * @activity_name: Activity name
 * @pid: Process PID
 *
 * Returns 1 if it's a mini program, 0 otherwise
 */
int sbe_miniprogram_check(const char *package_name,
			  const char *activity_name, int pid);

/**
 * sbe_miniprogram_get_status - Get current mini program status
 *
 * Returns 1 if current activity is mini program, 0 otherwise
 */
int sbe_miniprogram_get_status(int pid);

/**
 * sbe_miniprogram_get_type - Get current mini program type
 *
 * Returns miniprogram_type enumeration
 */
enum miniprogram_type sbe_miniprogram_get_type(void);

/**
 * sbe_miniprogram_get_platform_name - Get platform name for current mini program
 *
 * Returns platform name string
 */
const char *sbe_miniprogram_get_platform_name(void);

/**
 * sbe_miniprogram_reset - Reset mini program state
 */
void sbe_miniprogram_reset(void);

#endif /* __SBE_MINIPROGRAM_H__ */
