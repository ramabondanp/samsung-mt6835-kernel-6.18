// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <mali_kbase.h>
#include <mali_kbase_defs.h>

bool upf_dfd_dump;

#if IS_ENABLED(CONFIG_DEBUG_FS)
static int mtk_debug_upf_dfd_dump_show(struct seq_file *m, void *v)
{
	seq_printf(m, "upf_dfd_dump = %d\n", upf_dfd_dump);

	return 0;
}

static int mtk_debug_upf_dfd_dump_open(struct inode *in, struct file *file)
{
	struct kbase_device *kbdev = in->i_private;
	file->private_data = kbdev;

	if (file->f_mode & FMODE_WRITE)
		return 0;

	return single_open(file, mtk_debug_upf_dfd_dump_show, in->i_private);
}

static int mtk_debug_upf_dfd_dump_release(struct inode *in, struct file *file)
{
	if (!(file->f_mode & FMODE_WRITE)) {
		struct seq_file *m = (struct seq_file *)file->private_data;

		if (m)
			seq_release(in, file);
	}

	return 0;
}

static ssize_t mtk_debug_upf_dfd_dump_write(struct file *file, const char __user *ubuf,
			size_t count, loff_t *ppos)
{
	struct kbase_device *kbdev = (struct kbase_device *)file->private_data;
	int ret = 0;
	int temp = 0;
	CSTD_UNUSED(ppos);

	ret = kstrtoint_from_user(ubuf, count, 0, &temp);
	if (ret)
		return ret;

	if (temp == 1)
		upf_dfd_dump = 1;
	else
		upf_dfd_dump = 0;

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
	mtk_logbuffer_type_print(kbdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION,
		"[debug] upf_dfd_dump = %d\n", upf_dfd_dump);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
	dev_info(kbdev->dev, "[debug] upf_dfd_dump = %d", upf_dfd_dump);

	return count;
}

static const struct file_operations mtk_debug_upf_dfd_dump_fops = {
	.open    = mtk_debug_upf_dfd_dump_open,
	.release = mtk_debug_upf_dfd_dump_release,
	.read    = seq_read,
	.write   = mtk_debug_upf_dfd_dump_write,
	.llseek  = seq_lseek
};

int mtk_debug_upf_dfd_dump_debugfs_init(struct kbase_device *kbdev)
{
	if (IS_ERR_OR_NULL(kbdev))
		return -1;

	debugfs_create_file("upf_dfd_dump", 0444,
			kbdev->mali_debugfs_directory, kbdev,
			&mtk_debug_upf_dfd_dump_fops);
	return 0;
}
#else /* CONFIG_DEBUG_FS */
int mtk_debug_upf_dfd_dump_debugfs_init(struct kbase_device *kbdev)
{
	return 0;
}
#endif /* CONFIG_DEBUG_FS */

bool mtk_debug_upf_dfd_dump_enable(void)
{
	return upf_dfd_dump;
}

int mtk_debug_upf_dfd_dump_init(void)
{
	upf_dfd_dump = false;
	return 0;
}
