// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include "hal_sysfs.h"

#define HAL_SYSFS_DIR_NAME "sched_hal"

static struct kobject *hal_kobj;

int hal_sysfs_create_dir(struct kobject *parent, const char *name, struct kobject **ppsKobj)
{
	struct kobject *psKobj = NULL;

	if (name == NULL || ppsKobj == NULL) {
		pr_debug("Failed to create sysfs directory %p %p\n",
				name, ppsKobj);
		return -1;
	}

	parent = (parent != NULL) ? parent : hal_kobj;
	psKobj = kobject_create_and_add(name, parent);
	if (!psKobj) {
		pr_debug("Failed to create '%s' sysfs directory\n",
				name);
		return -1;
	}
	*ppsKobj = psKobj;

	return 0;
}

void hal_sysfs_remove_dir(struct kobject **ppsKobj)
{
	if (ppsKobj == NULL)
		return;
	kobject_put(*ppsKobj);
	*ppsKobj = NULL;
}

void hal_sysfs_create_file(struct kobject *parent,
		struct kobj_attribute *kobj_attr)
{
	if (kobj_attr == NULL) {
		pr_debug("Failed to create '%s' sysfs file kobj_attr=NULL\n", HAL_SYSFS_DIR_NAME);
		return;
	}

	parent = (parent != NULL) ? parent : hal_kobj;
	if (sysfs_create_file(parent, &(kobj_attr->attr))) {
		pr_debug("Failed to create sysfs file\n");
		return;
	}

}

void hal_sysfs_remove_file(struct kobject *parent,
		struct kobj_attribute *kobj_attr)
{
	if (kobj_attr == NULL)
		return;
	parent = (parent != NULL) ? parent : hal_kobj;
	sysfs_remove_file(parent, &(kobj_attr->attr));
}

void hal_sysfs_init(void)
{
	hal_kobj = kobject_create_and_add(HAL_SYSFS_DIR_NAME,
			kernel_kobj);
	if (!hal_kobj) {
		pr_debug("Failed to create '%s' sysfs root directory\n",
				HAL_SYSFS_DIR_NAME);
	}

}

void hal_sysfs_exit(void)
{
	kobject_put(hal_kobj);
	hal_kobj = NULL;
}
