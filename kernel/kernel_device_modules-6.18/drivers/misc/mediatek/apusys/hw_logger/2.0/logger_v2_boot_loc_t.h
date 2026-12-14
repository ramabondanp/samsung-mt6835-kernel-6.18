// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#ifndef __BOOT_LOC_T_H__
#define __BOOT_LOC_T_H__
#include <linux/platform_device.h>

#define BOOT_LOC_T_DIR       "apusys_logger/sync"
#define PROC_WRITE_BUFSIZE      (64)

int logger_v2_boot_loc_t_create_procfs(struct platform_device *pdev);
int logger_v2_boot_loc_t_remove_procfs(struct platform_device *pdev);
#endif
