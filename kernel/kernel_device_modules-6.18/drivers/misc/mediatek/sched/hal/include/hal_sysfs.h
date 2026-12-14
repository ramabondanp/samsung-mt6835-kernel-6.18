/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __HAL_SYSFS_H__
#define __HAL_SYSFS_H__

#include <linux/kobject.h>
#include <linux/string.h>
#include <linux/slab.h>

#if IS_ENABLED(CONFIG_ARM64)
#define HAL_SYSFS_MAX_BUFF_SIZE 2048
#else
#define HAL_SYSFS_MAX_BUFF_SIZE 800
#endif

#define KOBJ_ATTR_RW(_name) \
	struct kobj_attribute kobj_attr_##_name = \
		__ATTR(_name, 0660, _name##_show, _name##_store)
#define KOBJ_ATTR_RO(_name) \
	struct kobj_attribute kobj_attr_##_name = \
		__ATTR(_name, 0440, _name##_show, NULL)
#define KOBJ_ATTR_WO(_name) \
	struct kobj_attribute kobj_attr_##_name = \
		__ATTR(_name, 0660, NULL, _name##_store)
#define KOBJ_ATTR_RWO(_name) \
	struct kobj_attribute kobj_attr_##_name = \
		__ATTR(_name, 0664, _name##_show, _name##_store)
#define KOBJ_ATTR_ROO(_name) \
	struct kobj_attribute kobj_attr_##_name = \
		__ATTR(_name, 0444, _name##_show, NULL)

#define HAL_SYSFS_READ(name, show, variable); \
static ssize_t name##_show(struct kobject *kobj, \
		struct kobj_attribute *attr, \
		char *buf) \
{ \
	if ((show)) \
		return scnprintf(buf, PAGE_SIZE, "%d\n", (variable)); \
	else \
		return 0; \
}

#define HAL_SYSFS_WRITE(name, min, max, set_func); \
static ssize_t name##_store(struct kobject *kobj, \
		struct kobj_attribute *attr, \
		const char *buf, size_t count) \
{ \
	char *acBuffer = NULL; \
	int arg; \
\
	acBuffer = kcalloc(HAL_SYSFS_MAX_BUFF_SIZE, sizeof(char), GFP_KERNEL); \
	if (!acBuffer) \
		goto out; \
\
	if ((count > 0) && (count < HAL_SYSFS_MAX_BUFF_SIZE)) { \
		if (scnprintf(acBuffer, HAL_SYSFS_MAX_BUFF_SIZE, "%s", buf)) { \
			if (kstrtoint(acBuffer, 0, &arg) == 0) { \
				if (arg >= (min) && arg <= (max)) { \
					set_func(arg); \
				} \
			} \
		} \
	} \
\
out: \
	kfree(acBuffer); \
	return count; \
}

int hal_sysfs_create_dir(struct kobject *parent, const char *name, struct kobject **ppsKobj);
void hal_sysfs_remove_dir(struct kobject **ppsKobj);
void hal_sysfs_create_file(struct kobject *parent, struct kobj_attribute *kobj_attr);
void hal_sysfs_remove_file(struct kobject *parent, struct kobj_attribute *kobj_attr);
void hal_sysfs_init(void);
void hal_sysfs_exit(void);

extern struct kobject *kernel_kobj;

#endif /* __HAL_SYSFS_H__ */
