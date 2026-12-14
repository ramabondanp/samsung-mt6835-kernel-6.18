// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#if IS_ENABLED(CONFIG_DEBUG_FS) && IS_ENABLED(CONFIG_MALI_MTK_NEURAL_COMPUTE)
#include <mali_kbase.h>
#include <mali_kbase_defs.h>
#include <linux/delay.h>
#include <backend/gpu/mali_kbase_pm_internal.h>

#include "mtk_platform_debug_vknc.h"

static int mtk_vknc_debug_enable_show(struct seq_file *m, void *v)
{
	seq_printf(m, "DEBUG VKNC\n");

	return 0;
}

static int mtk_vknc_debug_enable_open(struct inode *in, struct file *file)
{
	struct kbase_device *kbdev = in->i_private;
	file->private_data = kbdev;

	if (file->f_mode & FMODE_WRITE)
		return 0;

	return single_open(file, mtk_vknc_debug_enable_show, in->i_private);
}

static int mtk_vknc_debug_enable_release(struct inode *in, struct file *file)
{
	if (!(file->f_mode & FMODE_WRITE)) {
		struct seq_file *m = (struct seq_file *)file->private_data;

		if (m)
			seq_release(in, file);
	}

	return 0;
}

static ssize_t mtk_vknc_debug_enable_write(struct file *file, const char __user *ubuf,
			size_t count, loff_t *ppos)
{
	struct kbase_device *kbdev = (struct kbase_device *)file->private_data;
	int ret = 0;
	int temp = 0;
	CSTD_UNUSED(ppos);

	if (!kbdev)
		return -ENODEV;

	ret = kstrtoint_from_user(ubuf, count, 0, &temp);
	if (ret)
		return ret;

	kbdev->vknc_debug_mode = 0; /* only error log */
	if (temp & 1u << 1)
		kbdev->vknc_debug_mode = 1; /* only error log and warning log */
	if (temp & 1u << 2)
		kbdev->vknc_debug_mode = 2; /* show all log */
	if (temp & 1u << 3)
		kbdev->vknc_debug_mode = 3; /* show all log and more debug information */

	pr_info("[mali-debug] mtk_vknc_debug_mode %d", kbdev->vknc_debug_mode);

	return count;
}

static const struct file_operations mtk_vknc_debug_enable_fops = {
	.open    = mtk_vknc_debug_enable_open,
	.release = mtk_vknc_debug_enable_release,
	.read    = seq_read,
	.write   = mtk_vknc_debug_enable_write,
	.llseek  = seq_lseek
};

int mtk_vknc_debug_debugfs_init(struct kbase_device *kbdev)
{
	if (IS_ERR_OR_NULL(kbdev))
		return -1;

	debugfs_create_file("vknc_debug_mode", 0444,
			kbdev->mali_debugfs_directory, kbdev,
			&mtk_vknc_debug_enable_fops);

	kbdev->vknc_debug_mode = 0; /* only error log */
	return 0;
}
#endif /* CONFIG_DEBUG_FS && CONFIG_MALI_MTK_NEURAL_COMPUTE*/

#if IS_ENABLED(CONFIG_MALI_MTK_NEURAL_COMPUTE)
static noinline int tracing_mark_write(const char *buf)
{
	trace_puts(buf);
	return 0;
}

void vknc_trace_write(const char *format, ...)
{
	char buf[TRACE_LEN];
	int error_code;

	va_list args;

	va_start(args, format);
	error_code = vsnprintf(buf, TRACE_LEN, format, args);
	va_end(args);

	if(error_code < 0)
		return; /* error handling required by coverity */

	tracing_mark_write(buf);
}
#endif /* CONFIG_MALI_MTK_NEURAL_COMPUTE*/
