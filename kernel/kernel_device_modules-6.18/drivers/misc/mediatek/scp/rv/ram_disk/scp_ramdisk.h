/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2024 MediaTek Inc.
 */

#ifndef __SCP_RAMDISK_H__
#define __SCP_RAMDISK_H__

#include <linux/types.h>

/*
 * SCP Ramdisk Module
 * Handles SCP debug wake functionality
 */

/* Debug wake user ID definition */
enum debug_wake_user_id {
	DBG_WAKE_I2C = 0,
	DBG_WAKE_AUDIO = 1,
	DBG_WAKE_AOV = 2,
	DBG_WAKE_CAM = 3,
	DBG_WAKE_CAM_VCM = 4,
	DBG_WAKE_CAM_TOF = 5,
	DBG_WAKE_SCP_AWAKE = 6,
	DBG_WAKE_ADSP = 7,
	DBG_WAKE_USER_ID_MAX,
};

/* Debug wake usage info structure */
struct DebugWakeUsageInfo {
	uint32_t user_cnt;
};

/* Debug wake functions */
extern int scp_debug_wake_request(enum debug_wake_user_id user_id);
extern int scp_debug_wake_release(enum debug_wake_user_id user_id);
extern void scp_debug_wake_dump(void);

/* SCP ready status notification */
extern void scp_ramdisk_set_cold_boot_ready(unsigned int ready);

#endif /* __SCP_RAMDISK_H__ */
