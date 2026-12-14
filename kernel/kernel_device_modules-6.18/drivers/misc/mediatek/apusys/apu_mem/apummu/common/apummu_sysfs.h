/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */


#ifndef __APUSYS_APUMMU_SYSFS_H__
#define __APUSYS_APUMMU_SYSFS_H__

int apu_ammu_sysfs_init(struct device *ammu_sysfs_dev);
void apu_ammu_sysfs_deinit(struct device *ammu_sysfs_dev);

#endif
