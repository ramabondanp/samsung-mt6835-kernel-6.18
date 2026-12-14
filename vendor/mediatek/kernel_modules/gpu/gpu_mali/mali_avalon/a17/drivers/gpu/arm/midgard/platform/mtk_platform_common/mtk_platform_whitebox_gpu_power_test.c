// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023 MediaTek Inc.
 */
#include <mali_kbase.h>
#include <mali_kbase_defs.h>
#include <platform/mtk_platform_common.h>
#include <platform/mtk_platform_common/mtk_platform_whitebox_gpu_power_test.h>
#include <backend/gpu/mali_kbase_pm_internal.h>
#include "hwcnt/mali_kbase_hwcnt_context.h"
#include "hwcnt/mali_kbase_hwcnt_accumulator.h"
#include "hwcnt/backend/mali_kbase_hwcnt_backend.h"
#include "hwcnt/mali_kbase_hwcnt_types.h"
#if IS_ENABLED(CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG)
#include "mtk_platform_debug.h"
#endif /* CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG */
/**
 * enum kbase_hwcnt_accum_state - Hardware counter accumulator states.
 * @ACCUM_STATE_ERROR:    Error state, where all accumulator operations fail.
 * @ACCUM_STATE_DISABLED: Disabled state, where dumping is always disabled.
 * @ACCUM_STATE_ENABLED:  Enabled state, where dumping is enabled if there are
 *                        any enabled counters.
 */
enum kbase_hwcnt_accum_state { ACCUM_STATE_ERROR, ACCUM_STATE_DISABLED, ACCUM_STATE_ENABLED };

/**
 * struct kbase_hwcnt_accumulator - Hardware counter accumulator structure.
 * @metadata:               Pointer to immutable hwcnt metadata.
 * @backend:                Pointer to created counter backend.
 * @state:                  The current state of the accumulator.
 *                           - State transition from disabled->enabled or
 *                             disabled->error requires state_lock.
 *                           - State transition from enabled->disabled or
 *                             enabled->error requires both accum_lock and
 *                             state_lock.
 *                           - Error state persists until next disable.
 * @enable_map:             The current set of enabled counters.
 *                           - Must only be modified while holding both
 *                             accum_lock and state_lock.
 *                           - Can be read while holding either lock.
 *                           - Must stay in sync with enable_map_any_enabled.
 * @enable_map_any_enabled: True if any counters in the map are enabled, else
 *                          false. If true, and state is ACCUM_STATE_ENABLED,
 *                          then the counter backend will be enabled.
 *                           - Must only be modified while holding both
 *                             accum_lock and state_lock.
 *                           - Can be read while holding either lock.
 *                           - Must stay in sync with enable_map.
 * @scratch_map:            Scratch enable map, used as temporary enable map
 *                          storage during dumps.
 *                           - Must only be read or modified while holding
 *                             accum_lock.
 * @accum_buf:              Accumulation buffer, where dumps will be accumulated
 *                          into on transition to a disable state.
 *                           - Must only be read or modified while holding
 *                             accum_lock.
 * @ts_last_dump_ns:        Timestamp (ns) of the end time of the most recent
 *                          dump that was requested by the user.
 *                           - Must only be read or modified while holding
 *                             accum_lock.
 */
struct kbase_hwcnt_accumulator {
	const struct kbase_hwcnt_metadata *metadata;
	struct kbase_hwcnt_backend *backend;
	enum kbase_hwcnt_accum_state state;
	struct kbase_hwcnt_enable_map enable_map;
	bool enable_map_any_enabled;
	struct kbase_hwcnt_enable_map scratch_map;
	struct kbase_hwcnt_dump_buffer accum_buf;
	u64 ts_last_dump_ns;
};

/**
 * struct kbase_hwcnt_context - Hardware counter context structure.
 * @iface:         Pointer to hardware counter backend interface.
 * @state_lock:    Spinlock protecting state.
 * @disable_count: Disable count of the context. Initialised to 1.
 *                 Decremented when the accumulator is acquired, and incremented
 *                 on release. Incremented on calls to
 *                 kbase_hwcnt_context_disable[_atomic], and decremented on
 *                 calls to kbase_hwcnt_context_enable.
 *                  - Must only be read or modified while holding state_lock.
 * @accum_lock:    Mutex protecting accumulator.
 * @accum_inited:  Flag to prevent concurrent accumulator initialisation and/or
 *                 termination. Set to true before accumulator initialisation,
 *                 and false after accumulator termination.
 *                  - Must only be modified while holding both accum_lock and
 *                    state_lock.
 *                  - Can be read while holding either lock.
 * @accum:         Hardware counter accumulator structure.
 * @wq:            Centralized workqueue for users of hardware counters to
 *                 submit async hardware counter related work. Never directly
 *                 called, but it's expected that a lot of the functions in this
 *                 API will end up called from the enqueued async work.
 */
struct kbase_hwcnt_context {
	const struct kbase_hwcnt_backend_interface *iface;
	spinlock_t state_lock;
	size_t disable_count;
	struct mutex accum_lock;
	bool accum_inited;
	struct kbase_hwcnt_accumulator accum;
	struct workqueue_struct *wq;
};

int mtk_gpu_power_test_mode;
enum GPU_POWER_TEST_MODE {
	GPU_POWER_TEST_MODE_NONE = 0,
	GPU_POWER_TEST_MODE_CHECK_HWCNT,
	GPU_POWER_TEST_MODE_PM_TIMEOUT,
	GPU_POWER_TEST_MODE_PM_DEBUG,
	GPU_POWER_TEST_MODE_COUNT,
};
void kbase_pm_timed_out(struct kbase_device *kbdev, const char *timeout_msg);
#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
void kbase_csf_debug_dump_registers(struct kbase_device *kbdev, bool firmware_inited);
#endif
#if IS_ENABLED(CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG)
void kbase_pm_debug_status(struct kbase_device *kbdev);
#endif /*CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG*/
#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_FS)
static int mtk_gpu_power_test_show(struct seq_file *m, void *v)
{
	struct kbase_device *kbdev = m->private;
	struct kbase_hwcnt_context *hctx = kbdev->hwcnt_gpu_ctx;
	unsigned long flags;

	if (mtk_gpu_power_test_mode == GPU_POWER_TEST_MODE_CHECK_HWCNT)
		seq_printf(m, "hwcnt_disable_count = %zu\n",  hctx->disable_count);
	else if(mtk_gpu_power_test_mode == GPU_POWER_TEST_MODE_PM_TIMEOUT) {
		kbase_pm_lock(kbdev);
		kbase_pm_timed_out(kbdev, "test kbase_pm_timed_out");
		kbase_pm_unlock(kbdev);
	} else if (mtk_gpu_power_test_mode == GPU_POWER_TEST_MODE_PM_DEBUG) {
#if IS_ENABLED(CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG)
		kbase_pm_lock(kbdev);
		spin_lock_irqsave(&kbdev->hwaccess_lock, flags);
		kbase_pm_debug_status(kbdev);
		spin_unlock_irqrestore(&kbdev->hwaccess_lock, flags);
		kbase_pm_unlock(kbdev);
#endif /*CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG*/
	} else {
		seq_printf(m, "mtk_gpu_power_test_mode = %d\n",  mtk_gpu_power_test_mode);
	}

	return 0;
}

static ssize_t mtk_whitebox_sync_update_test_write(struct file *file, const char __user *ubuf,
			size_t count, loff_t *ppos)
{
	struct kbase_device *kbdev = (struct kbase_device *)file->private_data;
	struct kbase_csf_scheduler *const scheduler = &kbdev->csf.scheduler;
	int ret = 0;
	int temp = 0;
	int i = 0;
	CSTD_UNUSED(ppos);

	ret = kstrtoint_from_user(ubuf, count, 0, &temp);
	if (ret)
		return ret;

	if (temp >= GPU_POWER_TEST_MODE_NONE && temp < GPU_POWER_TEST_MODE_COUNT)
		mtk_gpu_power_test_mode = temp;
	else
		mtk_gpu_power_test_mode = 0;

	return count;
}

static int mtk_gpu_power_test_debugfs_open(struct inode *in, struct file *file)
{
	return single_open(file, mtk_gpu_power_test_show,
	                   in->i_private);
}

static const struct file_operations mtk_gpu_power_test_debugfs_fops = {
	.open    = mtk_gpu_power_test_debugfs_open,
	.read    = seq_read,
	.write   = mtk_whitebox_sync_update_test_write,
	.llseek  = seq_lseek,
	.release = single_release
};

int mtk_debug_whitebox_gpu_power_test_debugfs_init(struct kbase_device *kbdev)
{
	if (IS_ERR_OR_NULL(kbdev))
		return -1;

	debugfs_create_file("gpu_power_test", 0444,
		kbdev->mali_debugfs_directory, kbdev,
		&mtk_gpu_power_test_debugfs_fops);

	return 0;
}

int mtk_debug_whitebox_gpu_power_test_init(void)
{
	mtk_gpu_power_test_mode = 0;
	return 0;
}

#endif /* CONFIG_MALI_MTK_DEBUG_FS */