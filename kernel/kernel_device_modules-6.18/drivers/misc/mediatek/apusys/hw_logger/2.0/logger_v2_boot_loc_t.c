// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/delay.h>
#include <linux/spinlock.h>
#include <linux/poll.h>
#include <linux/workqueue.h>
#include <linux/device.h>
#include <linux/sched/clock.h>

#include <linux/ktime.h>
#include <linux/timekeeping.h>
#include <linux/delay.h>
#include <linux/io.h>
#include <linux/types.h>
#include "hw_logger.h"
#include "logger_v2_boot_loc_t.h"

static char lbt_mode = 'd';
static s64 boot_loc_offset;
static spinlock_t boot_loc_lock;
static unsigned long boot_loc_flag;

static struct proc_dir_entry *proc_root;
static struct proc_dir_entry *proc_boot_loc_t;

static ssize_t proc_boot_loc_t_write(struct file *flip,
	const char __user *buffer, size_t count, loff_t *f_pos)
{
	int ret = 0;

	char meta_buf[PROC_WRITE_BUFSIZE] = {0};

	if (count + 1 >= PROC_WRITE_BUFSIZE)
		return -ENOMEM;

	ret = copy_from_user(meta_buf, buffer, count);
	if (ret) {
		HWLOGR_ERR("copy_from_user failed (%d)\n", ret);
		goto out;
	}

	meta_buf[count] = '\0';
	HWLOGR_INFO("cmd = %s\n", meta_buf);

	s64 loc_time = 0;
	s64 boot_time = 0;

	lbt_mode = meta_buf[0];
	spin_lock_irqsave(&boot_loc_lock, boot_loc_flag);
	loc_time = sched_clock();
	boot_time = ktime_get_boottime_ns();
	spin_unlock_irqrestore(&boot_loc_lock, boot_loc_flag);
	HWLOGR_INFO("boot_loc time obtained loc_time=%lld | boot_time=%lld\n", loc_time, boot_time);
	boot_loc_offset = boot_time - loc_time;

out:
	return count;
}

static int proc_boot_loc_t_seq_show(struct seq_file *s, void *v)
{
	s64 tmp_clk = boot_loc_offset;

	if (boot_loc_offset < 0)
		tmp_clk *= -1;

	s64 boot_loc_ns = tmp_clk % (s64)10E9;
	s64 boot_loc_sec = tmp_clk / (s64)10E9;

	if (boot_loc_ns > (10E9 / 2))
		boot_loc_sec += 1;

	if (boot_loc_offset < 0) {
		seq_printf(s, "-%lld.%09lld\n", boot_loc_sec, boot_loc_ns);
		if (lbt_mode == 'd')
			seq_printf(s, "(boot time - local time = %lld ns)\n", boot_loc_offset);
	} else {
		seq_printf(s, "%lld.%09lld\n", boot_loc_sec, boot_loc_ns);
		if (lbt_mode == 'd')
			seq_printf(s, "(boot time - local time = %lld ns)\n", boot_loc_offset);
	}

	return 0;
}

static int proc_boot_loc_t_sqopen(struct inode *inode, struct file *file)
{
	return single_open(file, proc_boot_loc_t_seq_show, NULL);
}

static const struct proc_ops proc_boot_loc_t_ops = {
	.proc_open		= proc_boot_loc_t_sqopen,
	.proc_write		= proc_boot_loc_t_write,
	.proc_read		= seq_read,
	.proc_lseek		= seq_lseek,
	.proc_release	= single_release
};

int logger_v2_boot_loc_t_create_procfs(struct platform_device *pdev)
{
	int ret = 0;

	proc_root = proc_mkdir(BOOT_LOC_T_DIR, NULL);
	ret = IS_ERR_OR_NULL(proc_root);
	if (ret) {
		HWLOGR_ERR("create dir fail (%d)\n", ret);
		goto out;
	}

	proc_boot_loc_t = proc_create("boot_loc_log", 0440,  proc_root, &proc_boot_loc_t_ops);
	ret = IS_ERR_OR_NULL(proc_boot_loc_t);
	if (ret) {
		HWLOGR_ERR("create ut test log fail (%d)\n", ret);
		goto out;
	}
	spin_lock_init(&boot_loc_lock);

out:
	return ret;
}

int logger_v2_boot_loc_t_remove_procfs(struct platform_device *pdev)
{
	remove_proc_entry("boot_loc_log", proc_root);
	remove_proc_entry(BOOT_LOC_T_DIR, NULL);
	return 0;
}
