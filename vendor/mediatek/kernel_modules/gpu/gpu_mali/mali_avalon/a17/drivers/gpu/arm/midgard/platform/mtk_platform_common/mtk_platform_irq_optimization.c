// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <mali_kbase.h>
#include <mali_kbase_defs.h>
#include "mtk_platform_irq_optimization.h"

static atomic_t irq_optimization_enable = ATOMIC_INIT(0);

#if IS_ENABLED(CONFIG_DEBUG_FS)
static int mtk_irq_optimization_enable_show(struct seq_file *m, void *v)
{
	seq_printf(m, "irq_optimization_enable = %d\n", atomic_read(&irq_optimization_enable));

	return 0;
}

static int mtk_irq_optimization_enable_open(struct inode *in, struct file *file)
{
	struct kbase_device *kbdev = in->i_private;
	file->private_data = kbdev;

	if (file->f_mode & FMODE_WRITE)
		return 0;

	return single_open(file, mtk_irq_optimization_enable_show, in->i_private);
}

static int mtk_irq_optimization_enable_release(struct inode *in, struct file *file)
{
	if (!(file->f_mode & FMODE_WRITE)) {
		struct seq_file *m = (struct seq_file *)file->private_data;

		if (m)
			seq_release(in, file);
	}

	return 0;
}

static ssize_t mtk_irq_optimization_enable_write(struct file *file, const char __user *ubuf,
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

	if (temp == 1) {
		atomic_set(&irq_optimization_enable, 1);
		dev_info(kbdev->dev, "[MTK_IRQ_OPTIMIZATION_DEBUG] Switch to Mode 1: Debug mode\n");
	}
	else if (temp == 2) {
		atomic_set(&irq_optimization_enable, 2);
		dev_info(kbdev->dev, "[MTK_IRQ_OPTIMIZATION_DEBUG] Switch to Mode 2: Ignore CSG_IDLE in all conditions\n");
	}
	else if (temp == 3) {
		atomic_set(&irq_optimization_enable, 3);
		dev_info(kbdev->dev, "[MTK_IRQ_OPTIMIZATION_DEBUG] Switch to Mode 3: CSG_IDLE reduction feature off\n");
	}
	else if (temp == 100) {
		atomic_set(&irq_optimization_enable, 100);
		dev_info(kbdev->dev, "[MTK_IRQ_OPTIMIZATION_DEBUG] Switch to Mode 100: Tuota-used Mode: Feature off initially\n");
	}
	else {
		atomic_set(&irq_optimization_enable, 0); // Default: CSG_IDLE on/off according to specific condition
		dev_info(kbdev->dev, "[MTK_IRQ_OPTIMIZATION_DEBUG] Switch to Mode 0: Auto mode (default)\n");
	}

	return count;
}

static const struct file_operations mtk_irq_optimization_enable_fops = {
	.open    = mtk_irq_optimization_enable_open,
	.release = mtk_irq_optimization_enable_release,
	.read    = seq_read,
	.write   = mtk_irq_optimization_enable_write,
	.llseek  = seq_lseek
};

int mtk_irq_optimization_debugfs_init(struct kbase_device *kbdev)
{
	if (IS_ERR_OR_NULL(kbdev))
		return -1;

	debugfs_create_file("irq_optimization", 0444,
			kbdev->mali_debugfs_directory, kbdev,
			&mtk_irq_optimization_enable_fops);
	return 0;
}
#else /* CONFIG_DEBUG_FS */
int mtk_irq_optimization_debugfs_init(struct kbase_device *kbdev)
{
	return 0;
}
#endif /* CONFIG_DEBUG_FS */

unsigned int mtk_irq_optimization_enable(void)
{
	return atomic_read(&irq_optimization_enable);
}

int mtk_irq_optimization_init(void)
{
    atomic_set(&irq_optimization_enable, 0);
	return 0;
}