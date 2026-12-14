// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2019 MediaTek Inc.
 */

/**
 * @file    gpueb_logger.c
 * @brief   Mobile log for GPUEB
 */

#include <linux/types.h>
#include <linux/module.h>       /* needed by all modules */
#include <linux/init.h>         /* needed by module macros */
#include <linux/fs.h>           /* needed by file_operations* */
#include <linux/miscdevice.h>   /* needed by miscdevice* */
#include <linux/device.h>       /* needed by device_* */
#include <linux/fs.h>           /* needed by file_operations* */
#include <linux/poll.h>         /* needed by poll */
#include <linux/mutex.h>
#include <linux/atomic.h>

#include "gpueb_logger.h"
#include "gpueb_helper.h"
#include "gpueb_sysfs.h"

static wait_queue_head_t logwait;

static ssize_t gpueb_log_if_read(struct file *file, char __user *data, size_t len, loff_t *ppos)
{
	ssize_t ret = 0;

	gpueb_log_d(GPUEB_TAG, "Entry");

	if (access_ok(data, len))
		ret = gpueb_log_read(data, len);

	return ret;
}

static int gpueb_log_if_open(struct inode *inode, struct file *file)
{
	gpueb_log_d(GPUEB_TAG, "Entry");

	return nonseekable_open(inode, file);
}

static unsigned int gpueb_log_if_poll(struct file *file, poll_table *wait)
{
	unsigned int ret = 0;

	gpueb_log_d(GPUEB_TAG, "Entry");

	if (!(file->f_mode & FMODE_READ))
		return ret;

	gpueb_log_d(GPUEB_TAG, "poll_wait");
	poll_wait(file, &logwait, wait);
	gpueb_log_d(GPUEB_TAG, "poll_wait done");

	ret = gpueb_log_poll();

	return ret;
}

void gpueb_log_if_wake(void)
{
	gpueb_log_d(GPUEB_TAG, "Entry");
	wake_up(&logwait);
}

static const struct file_operations gpueb_log_file_ops = {
	.owner = THIS_MODULE,
	.read = gpueb_log_if_read,
	.open = gpueb_log_if_open,
	.poll = gpueb_log_if_poll,
};

static struct miscdevice gpueb_device = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = "gpueb",
	.fops = &gpueb_log_file_ops
};

int gpueb_sysfs_init(void)
{
	int ret;

	init_waitqueue_head(&logwait);

	ret = misc_register(&gpueb_device);
	if (unlikely(ret != 0)) {
		gpueb_log_e(GPUEB_TAG, "misc register failed");
		misc_deregister(&gpueb_device);
		return ret;
	}

	return 0;
}

int gpueb_sysfs_create_file(const struct device_attribute *attr)
{
	return device_create_file(gpueb_device.this_device, attr);
}

int gpueb_sysfs_create_bin_file(const struct bin_attribute *attr)
{
	return device_create_bin_file(gpueb_device.this_device, attr);
}