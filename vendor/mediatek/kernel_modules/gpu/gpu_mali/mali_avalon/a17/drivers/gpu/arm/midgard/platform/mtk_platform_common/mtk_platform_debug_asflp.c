// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#include <linux/seq_file.h>
#if IS_ENABLED(CONFIG_PROC_FS)
#include <linux/proc_fs.h>
#endif
#include <mali_kbase.h>
#include <mali_kbase_defs.h>
#include <platform/mtk_platform_common.h>
#include <platform/mtk_platform_common/mtk_platform_debug_asflp.h>
#include <linux/delay.h>

bool mtk_asflp_enable_bool;
bool mtk_asflp_sao_bool;
bool mtk_asflp_debug_bool;
bool mtk_asflp_as_bool;
u32 mtk_asflp_timeout_msec_u32;

bool mtk_asflp_enable(void)
{
	return READ_ONCE(mtk_asflp_enable_bool);
}

bool mtk_asflp_sao(void)
{
	return READ_ONCE(mtk_asflp_sao_bool);
}

bool mtk_asflp_debug(void)
{
	return READ_ONCE(mtk_asflp_debug_bool);
}

bool mtk_asflp_as(void)
{
	return READ_ONCE(mtk_asflp_as_bool);
}

u32 mtk_asflp_timeout_msec(void)
{
	return READ_ONCE(mtk_asflp_timeout_msec_u32);
}

#if IS_ENABLED(CONFIG_PROC_FS)

#define	MTK_DEBUG_ASFLP_PFS_NAME "mtk_debug_asflp_pfs" // name of the proc fs entry
#define MTK_DEBUG_ASFLP_DFS_NAME "mtk_debug_asflp_dfs" // name of the debug fs entry

static DEFINE_MUTEX(mtk_asflp_lock);

static int mtk_debug_asflp_info_show(struct seq_file *m, void *v)
{
	struct kbase_device *kbdev = (struct kbase_device *)mtk_common_get_kbdev();
	unsigned int trylock_count = 0;

	if (IS_ERR_OR_NULL(kbdev))
		return -1;

	lockdep_off();

	mutex_lock(&mtk_asflp_lock);

	while (!mutex_trylock(&kbdev->kctx_list_lock)) {
		if (trylock_count > 3) {
			pr_info("[%s]lock held, bypass debug asflp info query", __func__);
			seq_printf(m, "<INVALID>");
			goto out_lock_held;
		}
		trylock_count ++;
		udelay(10);
	}

	seq_printf(m, "MTK_ASFLP v2 (enable, sao, debug, as, timeout_msec, gpu_alloc_counts, gpu_alloc_pages, gpu_alloc_info, cpu_alloc_counts, cpu_alloc_pages, cpu_alloc_info) : %d %d %d %d %u %d %d %u %d %d %u\n",
		mtk_asflp_enable_bool, mtk_asflp_sao_bool, mtk_asflp_debug_bool, mtk_asflp_as_bool, mtk_asflp_timeout_msec_u32,
		atomic_read(&(kbdev->mtk_debug_asflp_atomic_fs_gpu_alloc_counts)), atomic_read(&(kbdev->mtk_debug_asflp_atomic_fs_gpu_alloc_pages)), (atomic_read(&(kbdev->mtk_debug_asflp_atomic_fs_info)) >> MTK_ASFLP_INFO_BITS) & MTK_ASFLP_INFO_MASK,
		atomic_read(&(kbdev->mtk_debug_asflp_atomic_fs_cpu_alloc_counts)), atomic_read(&(kbdev->mtk_debug_asflp_atomic_fs_cpu_alloc_pages)), (atomic_read(&(kbdev->mtk_debug_asflp_atomic_fs_info)) & MTK_ASFLP_INFO_MASK)
	);

	mutex_unlock(&kbdev->kctx_list_lock);

out_lock_held:
	mutex_unlock(&mtk_asflp_lock);

	lockdep_on();

	return 0;
}
DEFINE_PROC_SHOW_ATTRIBUTE(mtk_debug_asflp_info);

int mtk_debug_asflp_procfs_init(struct kbase_device *kbdev, struct proc_dir_entry *parent)
{
	if (IS_ERR_OR_NULL(kbdev))
		return -1;

	proc_create(MTK_DEBUG_ASFLP_PFS_NAME, 0444, parent, &mtk_debug_asflp_info_proc_ops);

	return 0;
}

int mtk_debug_asflp_procfs_term(struct kbase_device *kbdev, struct proc_dir_entry *parent)
{
	if (IS_ERR_OR_NULL(kbdev))
		return -1;

	remove_proc_entry(MTK_DEBUG_ASFLP_PFS_NAME, parent);

	return 0;
}

#if 1
#if IS_ENABLED(CONFIG_DEBUG_FS)
static int mtk_debug_asflp_enable_debugfs_show(struct seq_file *m, void *v)
{
	struct kbase_device *kbdev = (struct kbase_device *)mtk_common_get_kbdev();
	unsigned int trylock_count = 0;

	if (IS_ERR_OR_NULL(kbdev))
		return -1;

	lockdep_off();

	mutex_lock(&mtk_asflp_lock);

	while (!mutex_trylock(&kbdev->kctx_list_lock)) {
		if (trylock_count > 3) {
			pr_info("[%s]lock held, bypass debug asflp info query", __func__);
			seq_printf(m, "<INVALID>");
			goto out_lock_held;
		}
		trylock_count ++;
		udelay(10);
	}

	seq_printf(m, "MTK_ASFLP v2 (enable, sao, debug, as, timeout_msec, gpu_alloc_counts, gpu_alloc_pages, gpu_alloc_info, cpu_alloc_counts, cpu_alloc_pages, cpu_alloc_info) : %d %d %d %d %u %d %d %u %d %d %u\n",
		mtk_asflp_enable_bool, mtk_asflp_sao_bool, mtk_asflp_debug_bool, mtk_asflp_as_bool, mtk_asflp_timeout_msec_u32,
		atomic_read(&(kbdev->mtk_debug_asflp_atomic_fs_gpu_alloc_counts)), atomic_read(&(kbdev->mtk_debug_asflp_atomic_fs_gpu_alloc_pages)), (atomic_read(&(kbdev->mtk_debug_asflp_atomic_fs_info)) >> MTK_ASFLP_INFO_BITS) & MTK_ASFLP_INFO_MASK,
		atomic_read(&(kbdev->mtk_debug_asflp_atomic_fs_cpu_alloc_counts)), atomic_read(&(kbdev->mtk_debug_asflp_atomic_fs_cpu_alloc_pages)), (atomic_read(&(kbdev->mtk_debug_asflp_atomic_fs_info)) & MTK_ASFLP_INFO_MASK)
	);

	mutex_unlock(&kbdev->kctx_list_lock);

out_lock_held:
	mutex_unlock(&mtk_asflp_lock);

	lockdep_on();

	return 0;
}

static int mtk_debug_asflp_enable_debugfs_open(struct inode *in, struct file *file)
{
	return single_open(file, mtk_debug_asflp_enable_debugfs_show, NULL);
}

#define MTK_ASFLP_CMD_ENABLE_BIT    ((u32)0x1<<0)
#define MTK_ASFLP_CMD_CHECK_SAO_BIT ((u32)0x1<<1)
#define MTK_ASFLP_CMD_DEBUG_BIT     ((u32)0x1<<2)
#define MTK_ASFLP_CMD_CHECK_AS_BIT  ((u32)0x1<<3)

static ssize_t mtk_debug_asflp_enable_debugfs_write(struct file *file, const char __user *ubuf, size_t count, loff_t *ppos)
{
	struct kbase_device *kbdev = (struct kbase_device *)mtk_common_get_kbdev();

	if (IS_ERR_OR_NULL(kbdev))
		return -EINVAL;

	u32 read_len = 0, temp = 0;
	char kbuf[16];
	CSTD_UNUSED(ppos);

	read_len = count < (sizeof(kbuf) - 1) ? count : (sizeof(kbuf) - 1);
	if (copy_from_user(kbuf, ubuf, read_len))
		return -EFAULT;
	kbuf[read_len] = '\0';

	if (read_len < 2 || kstrtou32(kbuf+1, 10, &temp) < 0)
		return -EINVAL;

	switch (kbuf[0])
	{
		case 'b': {
			// set ASFLP enable
			WRITE_ONCE(mtk_asflp_enable_bool, temp & MTK_ASFLP_CMD_ENABLE_BIT);
			// set SAO check
			WRITE_ONCE(mtk_asflp_sao_bool, temp & MTK_ASFLP_CMD_CHECK_SAO_BIT);
			// set ASFLP debug
			WRITE_ONCE(mtk_asflp_debug_bool, temp & MTK_ASFLP_CMD_DEBUG_BIT);
			if (mtk_asflp_debug_bool)
			{
				atomic_set(&(kbdev->mtk_debug_asflp_atomic_fs_info), MTK_ASFLP_INFO_NONE);
				atomic_set(&(kbdev->mtk_debug_asflp_atomic_fs_cpu_alloc_pages), 0);
				atomic_set(&(kbdev->mtk_debug_asflp_atomic_fs_gpu_alloc_pages), 0);
				atomic_set(&(kbdev->mtk_debug_asflp_atomic_fs_cpu_alloc_counts), 0);
				atomic_set(&(kbdev->mtk_debug_asflp_atomic_fs_gpu_alloc_counts), 0);
			}
			// set AS check
			WRITE_ONCE(mtk_asflp_as_bool, temp & MTK_ASFLP_CMD_CHECK_AS_BIT);
			break;
		}
		case 't': {
			// set ASFLP alloc_pages timeout in milliseconds
			WRITE_ONCE(mtk_asflp_timeout_msec_u32, temp);
			break;
		}
	}

	return count;
}

static const struct file_operations mtk_debug_asflp_enable_debugfs_fops = {
	.open    = mtk_debug_asflp_enable_debugfs_open,
	.release = single_release,
	.read    = seq_read,
	.write   = mtk_debug_asflp_enable_debugfs_write,
	.llseek  = seq_lseek
};

int mtk_debug_asflp_enable_debugfs_init(struct kbase_device *kbdev)
{
	if (IS_ERR_OR_NULL(kbdev))
		return -1;

	debugfs_create_file(MTK_DEBUG_ASFLP_DFS_NAME, 0444, kbdev->mali_debugfs_directory, kbdev, &mtk_debug_asflp_enable_debugfs_fops);

	return 0;
}
#else /* CONFIG_DEBUG_FS */
int mtk_debug_asflp_enable_debugfs_init(struct kbase_device *kbdev)
{
	return 0;
}
#endif /* CONFIG_DEBUG_FS */
#endif

#else
int mtk_debug_asflp_procfs_init(struct kbase_device *kbdev, struct proc_dir_entry *parent)
{
	return 0;
}

int mtk_debug_asflp_procfs_term(struct kbase_device *kbdev, struct proc_dir_entry *parent)
{
	return 0;
}
#endif /* CONFIG_PROC_FS */

int mtk_debug_asflp_init(struct kbase_device *kbdev)
{
	if (IS_ERR_OR_NULL(kbdev))
		return -1;

	/* Default enable debug asflp */
	mtk_asflp_enable_bool = true;
	mtk_asflp_sao_bool = true;
	mtk_asflp_debug_bool = false;
	mtk_asflp_as_bool = true;
	mtk_asflp_timeout_msec_u32 = MTK_ASFLP_INIT_TIMEOUT_MSEC;

	return 0;
}
