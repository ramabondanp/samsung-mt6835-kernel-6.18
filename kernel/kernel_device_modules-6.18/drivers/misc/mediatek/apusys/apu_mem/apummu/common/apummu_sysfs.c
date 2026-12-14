// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#include <linux/sysfs.h>
#include <linux/device.h>
#include <apummu_cmn.h>
#include <apummu_sysfs.h>

static ssize_t klog_show(struct device *dev,
	struct device_attribute *attr, char *buf)
{
	int ret = 0;

	ret = snprintf(buf, 32, "%u\n", g_ammu_klog);
	if (ret < 0)
		AMMU_LOG_ERR("show klog fail(%d)\n", g_ammu_klog);

	return ret;
}

static ssize_t klog_store(struct device *dev,
	struct device_attribute *attr, const char *buf,
	size_t count)
{
	uint32_t val = 0;

	if (!kstrtouint(buf, 0, &val)) {
		AMMU_LOG_INFO("set klog(%u)\n", val);
		g_ammu_klog = val;
	}

	return count;
}
static DEVICE_ATTR_RW(klog);

static struct attribute *ammu_log_attrs[] = {
	&dev_attr_klog.attr,
	NULL,
};

static struct attribute_group apu_ammu_log_attr_group = {
	.name  = "log",
	.attrs = ammu_log_attrs,
};

int apu_ammu_sysfs_init(struct device *ammu_sysfs_dev)
{
	int ret = 0;

	ret = sysfs_create_group(&ammu_sysfs_dev->kobj, &apu_ammu_log_attr_group);
	if (ret)
		AMMU_LOG_ERR("create APUMMU log attr fail, ret %d\n", ret);

	return ret;
}

void apu_ammu_sysfs_deinit(struct device *ammu_sysfs_dev)
{
	sysfs_remove_group(&ammu_sysfs_dev->kobj, &apu_ammu_log_attr_group);
}
