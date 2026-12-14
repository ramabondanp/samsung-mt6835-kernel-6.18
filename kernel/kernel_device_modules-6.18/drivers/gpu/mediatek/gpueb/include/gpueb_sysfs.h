// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#ifndef __GPUEB_SYSFS_H__
#define __GPUEB_SYSFS_H__

#include <linux/sysfs.h>
#include <linux/device.h>

extern void gpueb_log_if_wake(void);
extern int gpueb_sysfs_init(void);
extern int gpueb_sysfs_create_file(const struct device_attribute *attr);
extern int gpueb_sysfs_create_bin_file(const struct bin_attribute *attr);

#endif /* __GPUEB_SYSFS_H__ */