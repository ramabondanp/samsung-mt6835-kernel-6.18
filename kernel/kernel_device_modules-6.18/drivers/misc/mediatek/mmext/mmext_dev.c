// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include <linux/kernel.h>
#include <linux/file.h>
#include <linux/sched.h>
#include <linux/uaccess.h>

#include "mmext_utils.h"
#include "mmext_api.h"
#include "mmext_dev.h"

struct mmext_device *g_mmext_dev;

static int32_t mmext_dev_open(struct inode *inode, struct file *file)
{
	struct mmext_client *client = NULL;

	if (g_mmext_dev == NULL) {
		MMEXT_ERR("err, g_mmext_dev is NULL");
		return -EFAULT;
	}

	client = kzalloc(sizeof(struct mmext_client), GFP_KERNEL);
	if (client == NULL) {
		MMEXT_ERR("alloc client failed");
		return -ENOMEM;
	}

	mutex_lock(&g_mmext_dev->lock);
	client->id = g_mmext_dev->client_id_max;
	client->pid = (uint32_t)current->pid;
	client->dev = g_mmext_dev;
	MMEXT_INFO("call from client%llu, pid%u", client->id, client->pid);
	g_mmext_dev->client_id_max += 1;
	g_mmext_dev->client_num += 1;
	mutex_init(&client->lock);
	INIT_LIST_HEAD(&client->list_link);
	list_add_tail(&client->list_link, &g_mmext_dev->client_list);
	file->private_data = client;
	MMEXT_MSG("create client %p to file->private_data", file->private_data);
	mutex_unlock(&g_mmext_dev->lock);

	return 0;
}

static int32_t mmext_dev_release(struct inode *inode, struct file *file)
{
	struct mmext_client *client = NULL;

	if (g_mmext_dev == NULL) {
		MMEXT_ERR("err, g_mmext_dev is NULL");
		return -EFAULT;
	}

	if (file->private_data == NULL) {
		MMEXT_ERR("err, file->private_data is NULL");
		return -EFAULT;
	}
	client = file->private_data;

	mutex_lock(&g_mmext_dev->lock);
	mutex_lock(&client->lock);
	MMEXT_INFO("call from client%llu, pid%u", client->id, client->pid);
	file->private_data = NULL;
	list_del(&client->list_link);
	g_mmext_dev->client_num -= 1;
	mutex_unlock(&client->lock);
	mutex_unlock(&g_mmext_dev->lock);

	kfree(client);
	return 0;
}

static long mmext_dev_ioctl(struct file *file, uint32_t cmd,
	unsigned long arg)
{
	int32_t ret = 0;
	struct mmext_client *client = NULL;

	if (file->private_data == NULL) {
		MMEXT_ERR("err, file->private_data is NULL");
		return -EFAULT;
	}
	client = file->private_data;

	mutex_lock(&client->lock);
	MMEXT_INFO("call from client%llu, pid%u", client->id, client->pid);
	MMEXT_INFO("cmd=%u arg=%lu", cmd, arg);
	switch (cmd) {
	case MMEXT_IOCTL_GET_CLIENT_INFO:
		ret = mmext_ioctl_get_client_info_locked(
			client, (void __user *)arg);
		break;
	case MMEXT_IOCTL_GET_PD_CAPACITY_TBL_HEADER:
		ret = mmext_ioctl_get_pd_capacity_tbl_header_locked(
			client, (void __user *)arg);
		break;
	case MMEXT_IOCTL_GET_PD_CAPACITY_TBL_DATA:
		ret = mmext_ioctl_get_pd_capacity_tbl_data_locked(
			client, (void __user *)arg);
		break;
	default:
		MMEXT_ERR("err, cmd %u is not valid", cmd);
		ret = -EINVAL;
		break;
	}
	mutex_unlock(&client->lock);
	return ret;
}

static ssize_t mmext_dev_read(struct file *file, char __user *data, size_t len,
	loff_t *ppos)
{
	struct mmext_client *client = NULL;

	if (file->private_data == NULL) {
		MMEXT_ERR("err, file->private_data is NULL");
		return -EFAULT;
	}
	client = file->private_data;

	mutex_lock(&client->lock);
	MMEXT_INFO("call from client%llu, pid%u", client->id, client->pid);
	mutex_unlock(&client->lock);
	return 0;
}

static ssize_t mmext_dev_write(struct file *file, const char __user *data, size_t len,
	loff_t *ppos)
{
	struct mmext_client *client = NULL;

	if (file->private_data == NULL) {
		MMEXT_ERR("err, file->private_data is NULL");
		return -EFAULT;
	}
	client = file->private_data;

	mutex_lock(&client->lock);
	MMEXT_INFO("call from client%llu, pid%u", client->id, client->pid);
	mutex_unlock(&client->lock);
	return 0;
}

const struct file_operations mmext_dev_fops = {
	.owner = THIS_MODULE,
	.unlocked_ioctl = mmext_dev_ioctl,
	.open = mmext_dev_open,
	.release = mmext_dev_release,
	.read = mmext_dev_read,
	.write = mmext_dev_write,
};

int32_t mmext_dev_init(void)
{
	int32_t ret = 0;

	g_mmext_dev = kzalloc(sizeof(struct mmext_device), GFP_KERNEL);
	if (g_mmext_dev == NULL) {
		MMEXT_ERR("alloc g_mmext_dev failed");
		return -ENOMEM;
	}

	g_mmext_dev->dev.minor = MISC_DYNAMIC_MINOR;
	g_mmext_dev->dev.name = "mmext";
	g_mmext_dev->dev.fops = &mmext_dev_fops;
	g_mmext_dev->dev.parent = NULL;
	ret = misc_register(&g_mmext_dev->dev);
	if (ret) {
		MMEXT_ERR("failed to register misc device, err %d", ret);
		kfree(g_mmext_dev);
		return ret;
	}

	mutex_init(&g_mmext_dev->lock);
	g_mmext_dev->client_id_max = 0;
	g_mmext_dev->client_num = 0;
	INIT_LIST_HEAD(&g_mmext_dev->client_list);
	return ret;
}

int32_t mmext_dev_dump(char *buf, size_t size)
{
	int32_t len = 0;

	len += scnprintf(buf + len, size - len,
		"[MMEXT_DEV]\n");

	if (g_mmext_dev == NULL) {
		len += scnprintf(buf + len, size - len,
			"    mmext_device(NULL)\n");
	} else {
		mutex_lock(&g_mmext_dev->lock);

		len += scnprintf(buf + len, size - len,
			"    mmext_device(client_id_max=%llu, client_num=%u, dev(minor=%d, name=%s, nodename=%s, mode=%d))\n",
			g_mmext_dev->client_id_max,
			g_mmext_dev->client_num,
			g_mmext_dev->dev.minor,
			g_mmext_dev->dev.name,
			g_mmext_dev->dev.nodename,
			(int32_t)g_mmext_dev->dev.mode);
		if (!list_empty(&g_mmext_dev->client_list)) {
			struct mmext_client *client = NULL;

			list_for_each_entry(client, &g_mmext_dev->client_list, list_link) {
				mutex_lock(&client->lock);
				len += scnprintf(buf + len, size - len,
					"        mmext_client(id:%llu, pid:%u)\n",
					client->id, client->pid);
				mutex_unlock(&client->lock);
			}
		}

		mutex_unlock(&g_mmext_dev->lock);
	}
	return len;
}
