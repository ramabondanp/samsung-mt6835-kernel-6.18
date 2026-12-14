// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#ifndef __SMMU_UT_H__
#define __SMMU_UT_H__
#include <linux/platform_device.h>

#define SMMU_UT_HWLOGR_DIR       "apusys_logger/ut"
#define PROC_WRITE_BUFSIZE      (64)

extern void *apu_logtop_data;
extern int apu_boot_flag;

#define LOGGER_DATA_PORT        (apu_logtop_data)
#define APU_LOG_DATA_FLUSH  (LOGGER_DATA_PORT + 0x20)

int logger_v2_smmu_ut_create_procfs(struct platform_device *pdev, struct hw_logger_v2_platdata ut_platdata);
int logger_v2_smmu_ut_remove_procfs(struct platform_device *pdev);

#endif