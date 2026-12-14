// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include <linux/seq_file.h>
#include <linux/sysfs.h>
#include <linux/string.h>
#include <platform/mtk_platform_common.h>
#include <mtk_gpufreq.h>
#include <ged_dvfs.h>
#include <ged_base.h>
#include <ged_type.h>

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
#include <platform/mtk_platform_common/mtk_platform_logbuffer.h>
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
#include "mtk_platform_extra_fence_debug.h"
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

#if IS_ENABLED(CONFIG_MALI_MTK_UPF_DFD_DUMP)
#include <platform/mtk_platform_common/mtk_platform_debug_upf_dfd_dump.h>
#endif /* CONFIG_MALI_MTK_UPF_DFD_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_HWIF_ITER_DUMP)
#include <platform/mtk_platform_common/mtk_platform_debug_iter_cshw_dump.h>
#endif /* CONFIG_MALI_MTK_HWIF_ITER_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG)
#include "panthor_pwr.h"
#include <platform/mtk_platform_common/mtk_platform_debug_dump_information.h>
#endif /* CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG */

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
#include <platform/mtk_platform_common/mtk_platform_debug.h>
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_PROC_FS)
#include <linux/proc_fs.h>
/* name of the proc root dir */
#define	PROC_ROOT "mtk_mali"
static struct proc_dir_entry *proc_root;
static DEFINE_MUTEX(proc_root_lock);
static int proc_root_refcount;
#endif /* CONFIG_MALI_MTK_PROC_FS */

static struct panthor_device *mali_ptdev;

static DEFINE_MUTEX(common_debug_lock);

struct panthor_device *mtk_common_get_ptdev(void)
{
	return mali_ptdev;
}

#if IS_ENABLED(CONFIG_MALI_MTK_UPF_DFD_DUMP)
bool mtk_common_debug_upf_dfd_dump_enable(void)
{
	return mtk_debug_upf_dfd_dump_enable();
}
#endif /* CONFIG_MALI_MTK_UPF_DFD_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
int mtk_common_extra_fence_debug_mode(void)
{
	return mtk_extra_fence_debug_mode();
}
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

#if IS_ENABLED(CONFIG_MALI_MTK_PROC_FS)
static void mtk_common_procfs_init(struct panthor_device *ptdev)
{
	if (IS_ERR_OR_NULL(ptdev))
		return;

	mutex_lock(&proc_root_lock);

	/* Only create the proc root dir once for all instances */
	if (proc_root_refcount == 0) {
		proc_root = proc_mkdir(PROC_ROOT, NULL);
		if (!proc_root) {
			dev_info(ptdev->base.dev, "@%s: Can't create /proc/%s", __func__, PROC_ROOT);
			mutex_unlock(&proc_root_lock);
			return;
		}
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
		mtk_logbuffer_procfs_init(ptdev, proc_root);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
	}

	proc_root_refcount++;

	mutex_unlock(&proc_root_lock);
}

static void mtk_common_procfs_term(struct panthor_device *ptdev)
{
	if (IS_ERR_OR_NULL(ptdev))
		return;

	mutex_lock(&proc_root_lock);

	proc_root_refcount--;

	/* Only remove the proc root dir when all instances have unregistered */
	if (proc_root_refcount == 0) {
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
		mtk_logbuffer_procfs_term(ptdev, proc_root);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
		remove_proc_entry(PROC_ROOT, NULL);
		proc_root = NULL;
	}

	mutex_unlock(&proc_root_lock);
}
#endif /* CONFIG_MALI_MTK_PROC_FS */

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_FS)
void mtk_common_debugfs_init(struct drm_minor *minor)
{
	if (IS_ERR_OR_NULL(minor))
		return;

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
	mtk_logbuffer_deferred_enable_debugfs_init(minor);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */

#if IS_ENABLED(CONFIG_MALI_MTK_UPF_DFD_DUMP)
	mtk_debug_upf_dfd_dump_debugfs_init(minor);
#endif /* CONFIG_MALI_MTK_UPF_DFD_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_HWIF_ITER_DUMP)
	mtk_debug_cshw_ctrl_dump_debugfs_init(minor);
#endif /* CONFIG_MALI_MTK_HWIF_ITER_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	mtk_extra_fence_debug_debugfs_init(minor);
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

}
#endif /* CONFIG_MALI_MTK_DEBUG_FS */

#if IS_ENABLED(CONFIG_MALI_MTK_SYSFS)
void mtk_common_sysfs_init(struct panthor_device *ptdev)
{
	if (IS_ERR_OR_NULL(ptdev))
		return;
}

void mtk_common_sysfs_term(struct panthor_device *ptdev)
{
	if (IS_ERR_OR_NULL(ptdev))
		return;
}
#endif /* CONFIG_MALI_MTK_SYSFS */

int panthor_mtk_common_init(struct panthor_device *ptdev)
{
	if (IS_ERR_OR_NULL(ptdev)) {
		dev_info(ptdev->base.dev, "@%s: invalid ptdev", __func__);
		return -1;
	}

	mali_ptdev = ptdev;

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
	mtk_logbuffer_init(ptdev);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */

#if IS_ENABLED(CONFIG_MALI_MTK_PROC_FS)
	mtk_common_procfs_init(ptdev);
#endif /* CONFIG_MALI_MTK_PROC_FS */

#if IS_ENABLED(CONFIG_MALI_MTK_UPF_DFD_DUMP)
	mtk_debug_upf_dfd_dump_init();
#endif /* CONFIG_MALI_MTK_UPF_DFD_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	mtk_extra_fence_debug_init();
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
	mtk_debug_dump_infra_status_init();
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP */

	return 0;
}

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
void mtk_common_debug(enum mtk_common_debug_types type, u64 hook_point,
		      const struct mtk_common_debug_args *args)
{
	struct panthor_device *ptdev = (struct panthor_device *)mtk_common_get_ptdev();

	if (IS_ERR_OR_NULL(ptdev))
		return;

	lockdep_off();

	do {
		if (!mutex_trylock(&common_debug_lock)) {
			pr_info("[%s]lock held, bypass debug dump", __func__);
			break;
		}
		switch (type) {
#if IS_ENABLED(CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG)
		case MTK_COMMON_DBG_DUMP_PM_STATUS:
			/* Pass args directly; callee resolves caller name internally. */
			mtk_am_fw_global_status(ptdev, args);
			panthor_mtk_pwr_gpu_info(ptdev);
			break;
#endif /* CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG */
		case MTK_COMMON_DBG_CSF_DUMP_ITER_HWIF_LOCKED:
#if IS_ENABLED(CONFIG_MALI_MTK_HWIF_ITER_DUMP)
			mtk_debug_csf_dump_iter_hwif_locked(ptdev, args);
#endif /* CONFIG_MALI_MTK_HWIF_ITER_DUMP */
			break;
		case MTK_COMMON_DBG_DUMP_INFRA_STATUS:
			if (!mtk_common_gpufreq_bringup())
				mtk_debug_dump_infra_status(ptdev);
			break;
		case MTK_COMMON_DBG_DUMP_GIC_STATUS:
			mtk_debug_dump_gic_status(ptdev);
			break;
		default:
			dev_info(ptdev->base.dev, "@%s: unsupported type (%d)",
				 __func__, type);
			break;
		}
		mutex_unlock(&common_debug_lock);
	} while (false);

	lockdep_on();
}
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP */

int mtk_common_gpufreq_bringup(void)
{
	static int bringup = -1;

	if (bringup == -1) {
#if IS_ENABLED(CONFIG_MTK_GPUFREQ_V2)
		bringup = gpufreq_bringup();
#else
		bringup = mt_gpufreq_bringup();
#endif /* CONFIG_MTK_GPUFREQ_V2 */
	}

	return bringup;
}

void panthor_mtk_common_unplug(struct panthor_device *ptdev)
{
	if (IS_ERR_OR_NULL(ptdev)) {
		dev_info(ptdev->base.dev, "@%s: invalid ptdev", __func__);
		return;
	}

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
	mtk_debug_dump_infra_status_term();
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_PROC_FS)
	mtk_common_procfs_term(ptdev);
#endif /* CONFIG_MALI_MTK_PROC_FS */

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
	mtk_logbuffer_term(ptdev);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
}
