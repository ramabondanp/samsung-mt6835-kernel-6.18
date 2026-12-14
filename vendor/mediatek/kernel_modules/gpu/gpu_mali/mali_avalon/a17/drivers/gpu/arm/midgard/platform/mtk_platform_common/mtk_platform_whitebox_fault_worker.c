// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#include <mali_kbase.h>
#include <mali_kbase_defs.h>
#include "mali_kbase_ctx_sched.h"

#if IS_ENABLED(CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG)
#include <platform/mtk_platform_common/mtk_platform_debug.h>
#endif

#if IS_ENABLED(CONFIG_DEBUG_FS)
static int mtk_whitebox_fault_worker_enable_show(struct seq_file *m, void *v)
{
	seq_printf(m, "WHITEBOX fault worker is ready for user\n");

	return 0;
}

static int mtk_whitebox_fault_worker_enable_open(struct inode *in, struct file *file)
{
	struct kbase_device *kbdev = in->i_private;
	file->private_data = kbdev;

	if (file->f_mode & FMODE_WRITE)
		return 0;

	return single_open(file, mtk_whitebox_fault_worker_enable_show, in->i_private);
}

static int mtk_whitebox_fault_worker_enable_release(struct inode *in, struct file *file)
{
	if (!(file->f_mode & FMODE_WRITE)) {
		struct seq_file *m = (struct seq_file *)file->private_data;

		if (m)
			seq_release(in, file);
	}

	return 0;
}

static ssize_t mtk_whitebox_fault_worker_enable_write(struct file *file, const char __user *ubuf,
			size_t count, loff_t *ppos)
{
	struct kbase_device *kbdev = (struct kbase_device *)file->private_data;
	int ret = 0;
	int temp = 0;
	CSTD_UNUSED(ppos);
	unsigned long flags;
	bool queue_ret = true;

	if (!kbdev)
		return -ENODEV;

	ret = kstrtoint_from_user(ubuf, count, 0, &temp);
	if (ret)
		return ret;

	if (temp == 1) {
		struct kbase_as *as = &kbdev->as[1];
		struct kbase_context *kctx;
		kctx = kbase_ctx_sched_as_to_ctx(kbdev, as->number);
		if (!kctx) {
				pr_info("[WHITEBOX] no kctx to enqueue worker ignore this time");
				return -EBUSY;
		}

		/* Retain ctx or it might be released in the middle of page worker handler
		* we do this in kbase_mmu_interrupt but this simulator one don't run mmu_interrupt
		* so need do it explictly
		* */
		/* 1 time for page fault worker */
		if (!kbase_ctx_sched_inc_refcount_if_as_valid(kctx)) {
				pr_info("[WHITEBOX] no kctx at this point to enqueue worker ignore this time");
				return -EBUSY;
		}
		/* 1 time for bus fault worker */
		if (!kbase_ctx_sched_inc_refcount_if_as_valid(kctx)) {
				pr_info("[WHITEBOX] no kctx at this point to enqueue worker ignore this time");
				kbase_ctx_sched_release_ctx_lock(kctx);
				return -EBUSY;
		}

		/* L2 already power off ignore the page fault worker trigger or it will touch l2 register */
		spin_lock_irqsave(&kbdev->hwaccess_lock, flags);
#if IS_ENABLED(CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG)
		mtk_debug_pm_add_record(PM_faults_pending, atomic_read(&kbdev->faults_pending), __LINE__);
#endif /* CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG */
		if (kbdev->pm.backend.l2_state == KBASE_L2_OFF) {
#if IS_ENABLED(CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG)
				mtk_debug_pm_add_record(PM_faults_pending, atomic_read(&kbdev->faults_pending), __LINE__);
#endif /* CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG */
				spin_unlock_irqrestore(&kbdev->hwaccess_lock, flags);
				pr_info("[WHITEBOX] enqueue worker ignore this time because of l2 already off");
				kbase_ctx_sched_release_ctx_lock(kctx);
				kbase_ctx_sched_release_ctx_lock(kctx);
				return -EBUSY;
		}
		spin_unlock_irqrestore(&kbdev->hwaccess_lock, flags);

		pr_info("[WHITEBOX] Enqueue bus fault worker for kctx %d_%d", kctx->tgid, kctx->id);
		atomic_inc(&kbdev->faults_pending);
		queue_ret = queue_work(as->pf_wq, &as->work_busfault);
		if (!queue_ret) {
			atomic_dec(&kbdev->faults_pending);
			kbase_ctx_sched_release_ctx(kctx);
			pr_info("[WHITEBOX] Fail to enqueue page fault worker, exist pending bus fault worker");
		} else
			pr_info("[WHITEBOX] Successfully enqueue bus fault worker");

		pr_info("[WHITEBOX] Enqueue page fault worker for kctx %d_%d", kctx->tgid, kctx->id);
		atomic_inc(&kbdev->faults_pending);
#if IS_ENABLED(CONFIG_MALI_MTK_WORKQUEUE_TO_KTHREAD_WORKER)
		queue_ret = kthread_queue_work(kbdev->csf.scheduler.mmu_page_fault_worker, &as->work_pagefault);
#else
		queue_ret = queue_work(as->pf_wq, &as->work_pagefault);
#endif /* CONFIG_MALI_MTK_WORKQUEUE_TO_KTHREAD_WORKER */
		if (!queue_ret) {
			atomic_dec(&kbdev->faults_pending);
			kbase_ctx_sched_release_ctx(kctx);
			pr_info("[WHITEBOX] Fail to enqueue page fault worker, exist pending page fault worker");
		} else {
			pr_info("[WHITEBOX] Successfully enqueue page fault worker");
#if IS_ENABLED(CONFIG_MALI_MTK_WORKQUEUE_TO_KTHREAD_WORKER)
#if IS_ENABLED(CONFIG_MALI_MTK_KBASE_THREAD_DEBUG)
			struct kbase_context *kctx = kbase_ctx_sched_as_to_ctx(kbdev, as->number);
			if (kctx) {
				mali_kthread_event("queue work", kctx, "kbase_mmu_page_fault_worker");
			}
#endif /* CONFIG_MALI_MTK_KBASE_THREAD_DEBUG */
#endif /* CONFIG_MALI_MTK_WORKQUEUE_TO_KTHREAD_WORKER */
		}
	}

	return count;
}

static const struct file_operations mtk_whitebox_fault_worker_enable_fops = {
	.open    = mtk_whitebox_fault_worker_enable_open,
	.release = mtk_whitebox_fault_worker_enable_release,
	.read    = seq_read,
	.write   = mtk_whitebox_fault_worker_enable_write,
	.llseek  = seq_lseek
};

int mtk_whitebox_fault_worker_debugfs_init(struct kbase_device *kbdev)
{
	if (IS_ERR_OR_NULL(kbdev))
		return -1;

	debugfs_create_file("whitebox_fault_worker", 0444,
			kbdev->mali_debugfs_directory, kbdev,
			&mtk_whitebox_fault_worker_enable_fops);
	return 0;
}
#else /* CONFIG_DEBUG_FS */
int mtk_whitebox_fault_worker_debugfs_init(struct kbase_device *kbdev)
{
	return 0;
}
#endif /* CONFIG_DEBUG_FS */
