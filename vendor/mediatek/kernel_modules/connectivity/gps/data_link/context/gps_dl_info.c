/* SPDX-License-Identifier: GPL-2.0 OR MIT */
/*
 * Copyright (c) 2023 - 2026 MediaTek Inc.
 */

#include "gps_dl_info.h"
#include "gps_dl_log.h"
#include "gps_dl_osal.h"

#define MCUDL_ECID_NUM_MAX 2

static unsigned long ecid[MCUDL_ECID_NUM_MAX];
static struct gps_dl_osal_sleepable_lock gps_dl_info_data_lock;
static char fw_ver[GPS_MCU_FW_VER_STR_MAX_LEN + 1];
static bool is_saved;

void gps_dl_info_data_lock_init(void)
{
	gps_dl_osal_sleepable_lock_init(&gps_dl_info_data_lock);
}

void gps_dl_info_data_lock_deinit(void)
{
	gps_dl_osal_sleepable_lock_deinit(&gps_dl_info_data_lock);
}

void gps_dl_info_save_ecid_to_buf(unsigned long ecid_data1,
	unsigned long ecid_data2)
{
	gps_dl_osal_lock_sleepable_lock(&gps_dl_info_data_lock);
	ecid[0] = ecid_data1;
	ecid[1] = ecid_data2;
	gps_dl_osal_unlock_sleepable_lock(&gps_dl_info_data_lock);
}

bool gps_dl_info_get_ecid(int index, unsigned long *ecid_data)
{
	if ((index < 0) || (index >= MCUDL_ECID_NUM_MAX))
		return false;

	if (ecid_data == NULL)
		return false;

	gps_dl_osal_lock_sleepable_lock(&gps_dl_info_data_lock);
	*ecid_data = ecid[index];
	gps_dl_osal_unlock_sleepable_lock(&gps_dl_info_data_lock);

	return true;
}

bool gps_dl_info_is_fw_version_saved(void)
{
	bool saved;

	gps_dl_osal_lock_sleepable_lock(&gps_dl_info_data_lock);
	saved = is_saved;
	gps_dl_osal_unlock_sleepable_lock(&gps_dl_info_data_lock);

	return saved;
}

bool gps_dl_info_save_fw_version_to_buf(char *src, unsigned int len)
{
	unsigned int copy_len = 0;

	if (src == NULL)
		return false;

	if (len == 0)
		return false;

	copy_len = len > GPS_MCU_FW_VER_STR_MAX_LEN ? GPS_MCU_FW_VER_STR_MAX_LEN : len;

	gps_dl_osal_lock_sleepable_lock(&gps_dl_info_data_lock);
	gps_dl_osal_memset(fw_ver, 0x0, sizeof(fw_ver));
	gps_dl_osal_memcpy(fw_ver, src, copy_len);
	is_saved = true;
	gps_dl_osal_unlock_sleepable_lock(&gps_dl_info_data_lock);

	return true;
}

bool gps_dl_info_get_fw_version(char *dist, unsigned int len)
{
	unsigned int copy_len = 0;
	bool saved;

	if (dist == NULL)
		return false;

	if (len == 0)
		return false;

	gps_dl_osal_lock_sleepable_lock(&gps_dl_info_data_lock);
	saved = is_saved;
	if (saved) {
		copy_len = len > GPS_MCU_FW_VER_STR_MAX_LEN ? GPS_MCU_FW_VER_STR_MAX_LEN : len;
		gps_dl_osal_memcpy(dist, fw_ver, copy_len);
	}
	gps_dl_osal_unlock_sleepable_lock(&gps_dl_info_data_lock);

	if (!saved)
		return false;

	if (copy_len < len)
		dist[copy_len] = '\0';
	else
		dist[copy_len - 1] = '\0';

	return true;
}

void gps_dl_info_print_fw_version(void)
{
	char local_fw_ver[GPS_MCU_FW_VER_STR_MAX_LEN + 1];
	bool saved;

	gps_dl_osal_lock_sleepable_lock(&gps_dl_info_data_lock);
	saved = is_saved;
	if (saved)
		gps_dl_osal_memcpy(local_fw_ver, fw_ver, sizeof(local_fw_ver));
	gps_dl_osal_unlock_sleepable_lock(&gps_dl_info_data_lock);

	if (saved)
		GDL_LOGE("fw_ver=%s", local_fw_ver);
	else
		GDL_LOGE("fw_ver not available");
}
