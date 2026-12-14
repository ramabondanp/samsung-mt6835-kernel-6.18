// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include <linux/vmalloc.h>
#include <linux/fs.h>
#include <linux/debugfs.h>

#if IS_ENABLED(CONFIG_PROC_FS)
#include <linux/proc_fs.h>
#endif

#include "mmext_utils.h"
#include "mmext_dev.h"
#include "mmext_fs.h"

static struct dentry *g_mmext_fs_dir_debug;
static struct dentry *g_mmext_fs_buf_debug;

static int32_t mmext_fs_open_debug(struct inode *inode, struct file *file)
{
	file->private_data = inode->i_private;
	return 0;
}

static ssize_t mmext_fs_read_debug(struct file *file, char __user *buf,
	size_t size, loff_t *ppos)
{
	char *log_buf = NULL;
	int32_t log_buf_size = 10240;
	int32_t log_buf_len = 0;
	ssize_t ret = 0;

	MMEXT_INFO("size=%zu ppos=%lld", size, *ppos);

	log_buf = vmalloc(sizeof(char) * log_buf_size);
	if (log_buf == NULL) {
		MMEXT_ERR("failed to alloc log_buf");
		return -ENOMEM;
	}

	log_buf_len += mmext_fs_dump(
		log_buf + log_buf_len, log_buf_size - log_buf_len);

	ret = simple_read_from_buffer(buf, size, ppos, log_buf, log_buf_len);
	vfree(log_buf);
	return ret;
}

static ssize_t mmext_fs_write_debug(struct file *file,
	const char __user *ubuf, size_t count, loff_t *ppos)
{
	int32_t ret;
	size_t length = count;
	char cmd_buf[1024];

	if (length > 1023)
		length = 1023;

	ret = copy_from_user(&cmd_buf, ubuf, length);
	if (ret != 0) {
		MMEXT_ERR("copy_from_user failed, err %d", ret);
		return 0;
	}

	cmd_buf[length] = 0;
	mmext_utils_debug_command(cmd_buf);

	return length;
}

static const struct file_operations g_mmext_fs_fops_debug = {
	.open = mmext_fs_open_debug,
	.read = mmext_fs_read_debug,
	.write = mmext_fs_write_debug,
	.llseek = generic_file_llseek,
};

static int32_t mmext_fs_init_debug(void)
{
	g_mmext_fs_dir_debug = debugfs_create_dir("mmext", NULL);
	if (g_mmext_fs_dir_debug == NULL) {
		MMEXT_ERR("debugfs_create_dir failed");
		return -ENOENT;
	}
	g_mmext_fs_buf_debug =
		debugfs_create_file("buffer", 0400,
							g_mmext_fs_dir_debug, NULL,
							&g_mmext_fs_fops_debug);
	if (g_mmext_fs_buf_debug == NULL) {
		MMEXT_ERR("debugfs_create_file failed");
		return -ENOENT;
	}
	return 0;
}

#if IS_ENABLED(CONFIG_PROC_FS)
static struct proc_dir_entry *g_mmext_fs_dir_proc;
static struct proc_dir_entry *g_mmext_fs_buf_proc;

static int32_t mmext_fs_open_proc(struct inode *inode, struct file *file)
{
	return mmext_fs_open_debug(inode, file);
}

static ssize_t mmext_fs_read_proc(struct file *file, char __user *buf,
	size_t size, loff_t *ppos)
{
	return mmext_fs_read_debug(file, buf, size, ppos);
}

static ssize_t mmext_fs_write_proc(struct file *file,
	const char __user *ubuf, size_t count, loff_t *ppos)
{
	return mmext_fs_write_debug(file, ubuf, count, ppos);
}

static const struct proc_ops g_mmext_fs_fops_proc = {
	.proc_open = mmext_fs_open_proc,
	.proc_read = mmext_fs_read_proc,
	.proc_write = mmext_fs_write_proc,
	.proc_lseek = generic_file_llseek,
};

static int32_t mmext_fs_init_proc(void)
{
	g_mmext_fs_dir_proc = proc_mkdir("mmext", NULL);
	if (g_mmext_fs_dir_proc == NULL) {
		MMEXT_ERR("proc_mkdir failed");
		return -ENOENT;
	}
	g_mmext_fs_buf_proc =
		proc_create("buffer", 0400,
					g_mmext_fs_dir_proc,
					&g_mmext_fs_fops_proc);
	if (g_mmext_fs_buf_proc == NULL) {
		MMEXT_ERR("proc_create failed");
		return -ENOENT;
	}
	return 0;
}
#endif

int32_t mmext_fs_init(void)
{
	int32_t ret = 0;

	ret = mmext_fs_init_debug();
	if (ret != 0) {
		MMEXT_ERR("mmext_fs_init_debug failed, err %d", ret);
		return ret;
	}

#if IS_ENABLED(CONFIG_PROC_FS)
	ret = mmext_fs_init_proc();
	if (ret != 0) {
		MMEXT_ERR("mmext_fs_init_proc failed, err %d", ret);
		return ret;
	}
#endif

	return ret;
}

int32_t mmext_fs_dump(char *buf, size_t size)
{
	int32_t len = 0;

	len += mmext_utils_dump(buf + len, size - len);
	len += mmext_dev_dump(buf + len, size - len);
	return len;
}
