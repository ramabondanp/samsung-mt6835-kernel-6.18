// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2024 MediaTek Inc.
 */

#include <linux/string.h>
#include <linux/kernel.h>
#include "sbe_miniprogram.h"
#include "sbe_base.h"

/* Mini Program Configuration */
#define MINIPROGRAM_PKG_NAME_LEN 64
#define MINIPROGRAM_ACTIVITY_NAME_LEN 256

/* Mini Program Platform Configuration */
static const char *wechat_package = "com.tencent.mm";
static const char *alipay_package = "com.example.wechatfriendforwebviewtexture";
static const char *douyin_package = "com.example.wechatfriendforwebviewsurface";

/* WeChat mini program keywords */
static const char * const wechat_keywords[] = {
	"plugin.appbrand",
	"AppBrand"
};
#define WECHAT_KEYWORDS_COUNT 2

/* Alipay mini program activity prefix */
static const char *alipay_activity_prefix
	= "com.alipay.mobile.nebulax.xriver.activity.XRiverActivity";

/* Douyin mini program activity prefix */
static const char *douyin_activity_prefix = "com.tt.miniapphost.placeholder";

/* Mini Program State */
static int sbe_miniprogram_detected;
static enum miniprogram_type sbe_current_miniprogram_type = MINIPROGRAM_TYPE_UNKNOWN;
static char sbe_current_package[MINIPROGRAM_PKG_NAME_LEN];
static char sbe_current_activity[MINIPROGRAM_ACTIVITY_NAME_LEN];
static int sbe_current_miniprogram_pid;

/**
 * is_wechat_miniprogram - Check if activity matches WeChat mini program pattern
 * @activity_name: Activity name to check
 *
 * Returns true if matches non-game mini program pattern
 * Excludes game mini programs (AppBrandUI + single digit 0-5)
 */
static bool is_wechat_miniprogram(const char *activity_name)
{
	int i;
	bool contains_keyword = false;
	int len;

	if (!activity_name)
		return false;

	/* Check if contains WeChat keywords */
	for (i = 0; i < WECHAT_KEYWORDS_COUNT; i++) {
		if (strstr(activity_name, wechat_keywords[i])) {
			contains_keyword = true;
			break;
		}
	}

	if (!contains_keyword)
		return false;

	/* Filter out game mini programs */
	/* Game pattern: AppBrandUI + single digit (0-5) */
	len = strlen(activity_name);
	if (len >= 11) { /* "AppBrandUI" is 10 chars */
		const char *appbrand_pos = strstr(activity_name, "AppBrandUI");

		if (appbrand_pos) {
			const char *after_appbrand = appbrand_pos + 10;
			/* Check if followed by single digit 0-5 and end of string */
			if (strlen(after_appbrand) == 1 &&
			    *after_appbrand >= '0' && *after_appbrand <= '5') {
				return false; /* This is a game, exclude it */
			}
		}
	}

	/* Accept non-game mini programs */
	return true;
}

/**
 * is_alipay_miniprogram - Check if activity matches Alipay mini program pattern
 * @activity_name: Activity name to check
 *
 * Returns true if activity starts with Alipay prefix
 */
static bool is_alipay_miniprogram(const char *activity_name)
{
	if (!activity_name)
		return false;

	return strncmp(activity_name, alipay_activity_prefix,
		       strlen(alipay_activity_prefix)) == 0;
}

/**
 * is_douyin_miniprogram - Check if activity matches Douyin mini program pattern
 * @activity_name: Activity name to check
 *
 * Returns true if activity starts with Douyin prefix
 */
static bool is_douyin_miniprogram(const char *activity_name)
{
	if (!activity_name)
		return false;

	return strncmp(activity_name, douyin_activity_prefix,
		       strlen(douyin_activity_prefix)) == 0;
}

/**
 * get_miniprogram_type - Get mini program type based on package name
 * @package_name: Package name to check
 *
 * Returns miniprogram_type enumeration
 */
static enum miniprogram_type get_miniprogram_type(const char *package_name)
{
	if (!package_name)
		return MINIPROGRAM_TYPE_UNKNOWN;

	if (strcmp(package_name, wechat_package) == 0)
		return MINIPROGRAM_TYPE_WECHAT;
	else if (strcmp(package_name, alipay_package) == 0)
		return MINIPROGRAM_TYPE_ALIPAY;
	else if (strcmp(package_name, douyin_package) == 0)
		return MINIPROGRAM_TYPE_DOUYIN;

	return MINIPROGRAM_TYPE_UNKNOWN;
}

/**
 * get_platform_name - Get platform name for display
 * @type: Mini program type
 *
 * Returns platform name string
 */
static const char *get_platform_name(enum miniprogram_type type)
{
	switch (type) {
	case MINIPROGRAM_TYPE_WECHAT:
		return "WeChat";
	case MINIPROGRAM_TYPE_ALIPAY:
		return "Alipay";
	case MINIPROGRAM_TYPE_DOUYIN:
		return "Douyin";
	default:
		return "Unknown";
	}
}

/**
 * sbe_miniprogram_check - Check if it's a mini program launch
 * @package_name: Package name
 * @activity_name: Activity name
 * @pid: Process PID
 *
 * Returns true if it's a mini program launch
 */
int sbe_miniprogram_check(const char *package_name,
			  const char *activity_name, int pid)
{
	enum miniprogram_type type;
	int is_detected = 0;

	/* Basic validation */
	if (!package_name || !activity_name || pid <= 0)
		return 0;

	/* Get mini program type */
	type = get_miniprogram_type(package_name);
	if (type == MINIPROGRAM_TYPE_UNKNOWN)
		return 0;

	/* Check activity pattern based on package name */
	switch (type) {
	case MINIPROGRAM_TYPE_WECHAT:
		is_detected = is_wechat_miniprogram(activity_name) ? 1 : 0;
		break;
	case MINIPROGRAM_TYPE_ALIPAY:
		is_detected = is_alipay_miniprogram(activity_name) ? 1 : 0;
		break;
	case MINIPROGRAM_TYPE_DOUYIN:
		is_detected = is_douyin_miniprogram(activity_name) ? 1 : 0;
		break;
	default:
		is_detected = 0;
		break;
	}

	if (is_detected) {
		/* Update mini program state */
		sbe_miniprogram_detected = 1;
		sbe_current_miniprogram_type = type;
		strscpy(sbe_current_package, package_name,
			MINIPROGRAM_PKG_NAME_LEN);
		strscpy(sbe_current_activity, activity_name,
			MINIPROGRAM_ACTIVITY_NAME_LEN);
		sbe_current_miniprogram_pid = pid;

		sbe_trace("SBE: Detected %s mini program launch : %s, pid=%d\n",
			get_platform_name(type), activity_name, pid);
	} else {
		sbe_trace("SBE: is not a mini program, pid=%d", pid);
		sbe_miniprogram_detected = 0;
	}

	return is_detected;
}

/**
 * sbe_miniprogram_get_status - Get current mini program status
 *
 * Returns 1 if current activity is mini program, 0 otherwise
 */
int sbe_miniprogram_get_status(int pid)
{
	int status = sbe_miniprogram_detected;

	if (pid <= 0 || pid != sbe_current_miniprogram_pid)
		status = 0;

	sbe_trace("SBE: sbe_miniprogram_get_status, pid=%d, mini pid=%d, detected status=%d\n",
		pid, sbe_current_miniprogram_pid, status);

	return status;
}

/**
 * sbe_miniprogram_get_type - Get current mini program type
 *
 * Returns miniprogram_type enumeration
 */
enum miniprogram_type sbe_miniprogram_get_type(void)
{
	return sbe_current_miniprogram_type;
}

/**
 * sbe_miniprogram_get_platform_name - Get platform name for current mini program
 *
 * Returns platform name string
 */
const char *sbe_miniprogram_get_platform_name(void)
{
	return get_platform_name(sbe_current_miniprogram_type);
}

/**
 * sbe_miniprogram_reset - Reset mini program state
 */
void sbe_miniprogram_reset(void)
{
	sbe_trace("SBE: sbe_miniprogram_reset");
	sbe_miniprogram_detected = 0;
	sbe_current_miniprogram_type = MINIPROGRAM_TYPE_UNKNOWN;
	memset(sbe_current_package, 0, MINIPROGRAM_PKG_NAME_LEN);
	memset(sbe_current_activity, 0, MINIPROGRAM_ACTIVITY_NAME_LEN);
	sbe_current_miniprogram_pid = 0;
}
