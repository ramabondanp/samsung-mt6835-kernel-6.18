// SPDX-License-Identifier: GPL-2.0 or MIT
/* Copyright 2025 ARM Limited. All rights reserved. */

/*
 * SysFS handling for the Mali reference arbiter
 */
#include <linux/kobject.h>
#include <linux/sysfs.h>
#include <linux/device.h>
#include <linux/platform_device.h>
#include <linux/sched.h>
#include <linux/slab.h>
#include <linux/version.h>

#include "panthor_arbiter.h"
#include "panthor_arbiter_sysfs.h"

/* Maximum dynamic entry name size */
#define PANTHOR_ARB_NAMESIZE 16

#define index_of(ptr, container) ((size_t)((ptr) - (container)))

struct panthor_arb_sysfs_slice_entry {
	struct panthor_arb_sysfs *root;
	struct kobject kobj;
	struct device *dev;
};

struct panthor_arb_sysfs_partition_entry {
	struct panthor_arb_sysfs *root;
	struct kobject kobj;
	struct device *dev;
	struct kobject *slices_kobj;
};

struct panthor_arb_sysfs {
	struct panthor_arb *arb;
	struct device *dev;

	int (*get_slice_assignment)(struct panthor_arb *arb, u8 partition_index, u32 *buf);
	int (*set_slice_assignment)(struct panthor_arb *arb, u8 partition_index, u32 slices,
				    u32 *old_slices);
	int (*get_aw_assignment)(struct panthor_arb *arb, u8 partition_index, u32 *buf);
	int (*set_aw_assignment)(struct panthor_arb *arb, u8 partition_index, u32 access_windows,
				 u32 *old_access_windows);

	char name[PANTHOR_ARB_NAMESIZE];
	struct kobject *kobj;
	struct kobject *slices_kobj;
	struct kobject *partitions_kobj;

	struct panthor_arb_sysfs_slice_entry slices[PANTHOR_AM_SLICES_COUNT];
	struct panthor_arb_sysfs_partition_entry partitions[PANTHOR_AM_PARTITION_COUNT];
};

struct panthor_arb_sysfs_entry_attr {
	struct attribute attr;
	ssize_t (*show)(struct kobject *kobj, char *buf);
	ssize_t (*store)(struct kobject *kobj, const char *buf, size_t size);
};

static int get_slice_partition(struct panthor_arb_sysfs_slice_entry *entry)
{
	int i;
	u32 slices = 0;
	const size_t slice = index_of(entry, entry->root->slices);

	for (i = 0; i < PANTHOR_AM_PARTITION_COUNT; ++i) {
		if (entry->root->get_slice_assignment(entry->root->arb, i, &slices))
			return -1;

		if (slices & (1 << slice))
			break;
	}

	/* It is valid for a slice to not be assigned to any partition */
	if (i == PANTHOR_AM_PARTITION_COUNT)
		i = -1;

	return i;
}

static ssize_t panthor_arb_sysfs_entry_attr_show(struct kobject *kobj, struct attribute *attr,
					      char *buf)
{
	int ret = -EIO;
	struct panthor_arb_sysfs_entry_attr *eattr =
		container_of(attr, struct panthor_arb_sysfs_entry_attr, attr);

	if (eattr->show)
		ret = eattr->show(kobj, buf);

	return ret;
}

static ssize_t panthor_arb_sysfs_entry_attr_store(struct kobject *kobj, struct attribute *attr,
					       const char *buf, size_t size)
{
	int ret = -EIO;
	struct panthor_arb_sysfs_entry_attr *eattr =
		container_of(attr, struct panthor_arb_sysfs_entry_attr, attr);

	if (eattr->store)
		ret = eattr->store(kobj, buf, size);

	return ret;
}

static const struct sysfs_ops panthor_arb_sysfs_entry_ops = {
	.show = panthor_arb_sysfs_entry_attr_show,
	.store = panthor_arb_sysfs_entry_attr_store,
};

static void panthor_arb_sysfs_slice_entry_release(struct kobject *kobj)
{
	struct panthor_arb_sysfs_slice_entry *entry =
		container_of(kobj, struct panthor_arb_sysfs_slice_entry, kobj);
	entry->root = NULL;
}

static void panthor_arb_sysfs_partition_entry_release(struct kobject *kobj)
{
	struct panthor_arb_sysfs_partition_entry *entry =
		container_of(kobj, struct panthor_arb_sysfs_partition_entry, kobj);
	entry->root = NULL;
	entry->dev = NULL;
	entry->slices_kobj = NULL;
}

/* Slice entries */

static ssize_t slice_partition_show(struct kobject *kobj, char *buf)
{
	struct panthor_arb_sysfs_slice_entry *entry =
		container_of(kobj, struct panthor_arb_sysfs_slice_entry, kobj);
	return scnprintf(buf, PAGE_SIZE, "%d\n", get_slice_partition(entry));
}

static struct panthor_arb_sysfs_entry_attr slice_partition_attr =
	__ATTR(partition, 0444, slice_partition_show, NULL);

static struct attribute *panthor_arb_sysfs_slice_attrs[] = {
	&slice_partition_attr.attr,
	NULL,
};
ATTRIBUTE_GROUPS(panthor_arb_sysfs_slice);

static const struct kobj_type panthor_arb_slice_ktype = {
	.sysfs_ops = &panthor_arb_sysfs_entry_ops,
	.default_groups = panthor_arb_sysfs_slice_groups,
	.release = panthor_arb_sysfs_slice_entry_release,
};

/* Partition entries */
static ssize_t partition_active_slices_show(struct kobject *kobj, char *buf)
{
	u32 slices = 0;
	struct panthor_arb_sysfs_partition_entry *entry =
		container_of(kobj, struct panthor_arb_sysfs_partition_entry, kobj);
	const size_t p = index_of(entry, entry->root->partitions);
	const int err = entry->root->get_slice_assignment(entry->root->arb, p, &slices);

	if (err)
		return err;

	return scnprintf(buf, PAGE_SIZE, "0x%X\n", slices);
}

static ssize_t partition_active_slices_store(struct kobject *kobj, const char *buf, size_t size)
{
	struct panthor_arb_sysfs_partition_entry *entry =
		container_of(kobj, struct panthor_arb_sysfs_partition_entry, kobj);
	const size_t p = index_of(entry, entry->root->partitions);
	u32 old_slices = 0, slices = 0;
	int err, i;

	err = kstrtouint(buf, 0, &slices);
	if (err) {
		dev_dbg(entry->root->dev, "Failed to parse input\n");
		return err;
	}

	err = entry->root->set_slice_assignment(entry->root->arb, p, slices, &old_slices);
	if (err)
		return err;

	/* Update the sysfs symlinks as necessary */
	for (i = 0; i < PANTHOR_AM_SLICES_COUNT; ++i) {
		if ((old_slices & (1 << i)) && !(slices & (1 << i))) {
			/* Remove unused */
			sysfs_remove_link(entry->slices_kobj, entry->root->slices[i].kobj.name);
		} else if (!(old_slices & (1 << i)) && (slices & (1 << i))) {
			/* Add new */
			if (sysfs_create_link(entry->slices_kobj, &(entry->root->slices[i].kobj),
					      entry->root->slices[i].kobj.name))
				dev_dbg(entry->root->dev, "Cannot create slice%d SysFS link\n", i);
		}
	}

	return size;
}

static ssize_t partition_assigned_aws_show(struct kobject *kobj, char *buf)
{
	struct panthor_arb_sysfs_partition_entry *entry =
		container_of(kobj, struct panthor_arb_sysfs_partition_entry, kobj);
	const size_t p = index_of(entry, entry->root->partitions);
	u32 aws = 0;

	if (entry->root->get_aw_assignment(entry->root->arb, p, &aws))
		return scnprintf(buf, PAGE_SIZE, "0x0\n");

	return scnprintf(buf, PAGE_SIZE, "0x%X\n", aws);
}

static ssize_t partition_assigned_aws_store(struct kobject *kobj, const char *buf, size_t size)
{
	struct panthor_arb_sysfs_partition_entry *entry =
		container_of(kobj, struct panthor_arb_sysfs_partition_entry, kobj);
	const size_t p = index_of(entry, entry->root->partitions);
	u32 old_aws = 0, aws = 0;
	int err;

	err = kstrtouint(buf, 0, &aws);
	if (err) {
		dev_dbg(entry->root->dev, "Failed to parse input\n");
		return err;
	}

	err = entry->root->set_aw_assignment(entry->root->arb, p, aws, &old_aws);
	if (err)
		return err;

	return size;
}

static struct panthor_arb_sysfs_entry_attr parition_active_slices =
	__ATTR(active_slices, 0664, partition_active_slices_show, partition_active_slices_store);
static struct panthor_arb_sysfs_entry_attr partition_assigned_aws = __ATTR(
	assigned_access_windows, 0664, partition_assigned_aws_show, partition_assigned_aws_store);

static struct attribute *panthor_arb_sysfs_partition_attrs[] = {
	&parition_active_slices.attr,
	&partition_assigned_aws.attr,
	NULL,
};

static struct attribute *panthor_arb_sysfs_partition_no_slices_attrs[] = {
	&partition_assigned_aws.attr, NULL
};

ATTRIBUTE_GROUPS(panthor_arb_sysfs_partition);
ATTRIBUTE_GROUPS(panthor_arb_sysfs_partition_no_slices);

static const struct kobj_type panthor_arb_partition_ktype = {
	.sysfs_ops = &panthor_arb_sysfs_entry_ops,
	.default_groups = panthor_arb_sysfs_partition_groups,
	.release = panthor_arb_sysfs_partition_entry_release,
};

static const struct kobj_type panthor_arb_partition_ktype_no_slices = {
	.sysfs_ops = &panthor_arb_sysfs_entry_ops,
	.default_groups = panthor_arb_sysfs_partition_no_slices_groups,
	.release = panthor_arb_sysfs_partition_entry_release,
};

struct panthor_arb_sysfs *
panthor_arb_sysfs_create_root(struct panthor_arb *arb, struct device *dev,
			   int (*get_slice_assignment)(struct panthor_arb *, u8, u32 *),
			   int (*set_slice_assignment)(struct panthor_arb *, u8, u32, u32 *),
			   int (*get_aw_assignment)(struct panthor_arb *, u8, u32 *),
			   int (*set_aw_assignment)(struct panthor_arb *, u8, u32, u32 *))
{
	struct panthor_arb_sysfs *root;

	root = kzalloc(sizeof(struct panthor_arb_sysfs), GFP_KERNEL);
	if (!root)
		return NULL;

	root->arb = arb;
	root->dev = dev;
	root->get_slice_assignment = get_slice_assignment;
	root->set_slice_assignment = set_slice_assignment;
	root->get_aw_assignment = get_aw_assignment;
	root->set_aw_assignment = set_aw_assignment;

	/* Create the root */
	scnprintf(root->name, PANTHOR_ARB_NAMESIZE, "arbiter");
	root->kobj = &dev->kobj;

	/* Create the subfolders */
	root->slices_kobj = kobject_create_and_add("slices", root->kobj);
	if (!root->slices_kobj) {
		dev_dbg(dev, "Failed to allocate sysfs slice root\n");
		goto clean_up_root;
	}
	root->partitions_kobj = kobject_create_and_add("partitions", root->kobj);
	if (!root->partitions_kobj) {
		dev_dbg(dev, "Failed to allocate sysfs partitions root\n");
		goto clean_up_slices;
	}

	return root;

clean_up_slices:
	kobject_put(root->slices_kobj);
clean_up_root:
	kfree(root);
	return NULL;
}

void panthor_arb_sysfs_destroy_root(struct panthor_arb_sysfs *root)
{
	if (!root)
		return;

	if (root->partitions_kobj)
		kobject_put(root->partitions_kobj);
	if (root->slices_kobj)
		kobject_put(root->slices_kobj);

	kfree(root);
}

int panthor_arb_sysfs_add_slice(struct panthor_arb_sysfs *data, u8 index, struct device *dev)
{
	struct panthor_arb_sysfs_slice_entry *entry;
	int err;

	if (!data || (index >= PANTHOR_AM_SLICES_COUNT) || !dev || data->slices[index].dev)
		return -EINVAL;

	/* Create the slice group */
	entry = &(data->slices[index]);
	entry->root = data;
	entry->dev = dev;
	err = kobject_init_and_add(&entry->kobj, &panthor_arb_slice_ktype, data->slices_kobj,
				   "slice%u", index);
	if (err) {
		dev_dbg(data->dev, "Failed to init slice%u sysfs entry: %d", index, err);
		goto clean_up;
	}

	return 0;

clean_up:
	kobject_put(&entry->kobj);
	return err;
}

int panthor_arb_sysfs_add_partition(struct panthor_arb_sysfs *data, u8 index, struct device *dev,
				 bool has_slice)
{
	struct panthor_arb_sysfs_partition_entry *entry;
	int err;

	if (!data || (index >= PANTHOR_AM_PARTITION_COUNT) || !dev || data->partitions[index].dev)
		return -EINVAL;

	dev_dbg(data->dev, "Adding sysfs partition%u to %s (slices = %d)", index,
		data->kobj->parent->name, has_slice);

	/* Create the partition group */
	entry = &(data->partitions[index]);
	entry->root = data;
	entry->dev = dev;
	if (has_slice)
		err = kobject_init_and_add(&entry->kobj, &panthor_arb_partition_ktype,
					   data->partitions_kobj, "partition%u", index);
	else
		err = kobject_init_and_add(&entry->kobj, &panthor_arb_partition_ktype_no_slices,
					   data->partitions_kobj, "partition%u", index);

	if (err) {
		dev_dbg(data->dev, "Failed to init partition%u sysfs entry: %d", index, err);
		goto clean_up;
	}

	if (has_slice) {
		entry->slices_kobj = kobject_create_and_add("slices", &entry->kobj);
		if (!entry->slices_kobj) {
			dev_dbg(data->dev, "Failed to init partition%u/slices sysfs entry\n",
				index);
			err = -ENOMEM;
			goto clean_up;
		}
	} else {
		entry->slices_kobj = NULL;
	}

	return 0;

clean_up:
	if (entry->slices_kobj)
		kobject_put(entry->slices_kobj);
	kobject_put(&entry->kobj);
	return err;
}

void panthor_arb_sysfs_free(struct panthor_arb_sysfs *data)
{
	int i;

	if (WARN_ON(!data))
		return;

	for (i = 0; i < PANTHOR_AM_SLICES_COUNT; ++i) {
		if (data->slices[i].root)
			kobject_put(&(data->slices[i].kobj));
	}

	for (i = 0; i < PANTHOR_AM_PARTITION_COUNT; ++i) {
		if (!data->partitions[i].root)
			continue;

		if (data->partitions[i].slices_kobj)
			kobject_put(data->partitions[i].slices_kobj);
		kobject_put(&(data->partitions[i].kobj));
	}

	panthor_arb_sysfs_destroy_root(data);
}
