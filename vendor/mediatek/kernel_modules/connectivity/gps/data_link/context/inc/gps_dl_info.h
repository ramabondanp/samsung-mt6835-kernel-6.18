/* SPDX-License-Identifier: GPL-2.0 OR MIT */
/*
 * Copyright (c) 2023 - 2026 MediaTek Inc.
 */

#ifndef _GPS_MCUDL_INFO_H
#define _GPS_MCUDL_INFO_H

#ifdef __KERNEL__
#include <linux/types.h>
#else
#include <stdbool.h>
#include <stddef.h>
#endif


#define GPS_MCU_FW_VER_STR_MAX_LEN (255)


struct ioctl_string_data {
	char *buffer;
	unsigned int length;
	unsigned int magic_num;
	unsigned int id;
};

void gps_dl_info_data_lock_init(void);
void gps_dl_info_data_lock_deinit(void);

void gps_dl_info_save_ecid_to_buf(unsigned long ecid_data1,
	unsigned long ecid_data2);

bool gps_dl_info_get_ecid(int index, unsigned long *ecid_data);

bool gps_dl_info_is_fw_version_saved(void);
bool gps_dl_info_save_fw_version_to_buf(char *src, unsigned int len);
bool gps_dl_info_get_fw_version(char *dist, unsigned int len);
void gps_dl_info_print_fw_version(void);

#endif /* _GPS_MCUDL_INFO_H */

