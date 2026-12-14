// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#include <mali_kbase.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/sysfs.h>
#include <linux/string.h>
#include <platform/mtk_platform_common.h>
#include <mtk_gpufreq.h>
#include <ged_dvfs.h>
#include <ged_base.h>
#include <ged_type.h>
#include <mtk_ddk_define.h>  /* MTK_INLINE */

#if IS_ENABLED(CONFIG_MTK_AEE_FEATURE)
#include <aee.h>
#endif /* CONFIG_MTK_AEE_FEATURE */

#if IS_ENABLED(CONFIG_MALI_MTK_DIAGNOSIS_MODE)
#include "mtk_platform_diagnosis_mode.h"

#if IS_ENABLED(CONFIG_MALI_MTK_KE_DUMP_FWLOG)
#include "csf/mali_kbase_csf_trace_buffer.h"
#endif /* CONFIG_MALI_MTK_KE_DUMP_FWLOG */
#endif /* CONFIG_MALI_MTK_DIAGNOSIS_MODE */

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
#include <platform/mtk_platform_common/mtk_platform_logbuffer.h>
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */

#if IS_ENABLED(CONFIG_MALI_MTK_DIAGNOSIS_MODE)
#include "mtk_platform_diagnosis_mode.h"

#if IS_ENABLED(CONFIG_MALI_MTK_KE_DUMP_FWLOG)
#include "csf/mali_kbase_csf_trace_buffer.h"
#endif /* CONFIG_MALI_MTK_KE_DUMP_FWLOG */
#endif /* CONFIG_MALI_MTK_DIAGNOSIS_MODE */

#if IS_ENABLED(CONFIG_MALI_MTK_PROC_FS)
#include <linux/proc_fs.h>

#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
#include <platform/mtk_platform_common/mtk_platform_dvfs.h>
#if IS_ENABLED(CONFIG_MALI_MTK_GPU_DVFS_HINT_26M_LOADING)
#include <platform/mtk_platform_common/mtk_platform_dvfs_hint_26m_perf_cnting.h>
#endif /* CONFIG_MALI_MTK_GPU_DVFS_HINT_26M_LOADING */
#endif /* CONFIG_MALI_MIDGARD_DVFS && CONFIG_MALI_MTK_DVFS_POLICY */

#if IS_ENABLED(CONFIG_MALI_MTK_GPU_PMU)
#include <platform/mtk_mfg_counter.h>
#include <mtk_ltr_pmu.h>
#include <mtk_gpu_power_model_sspm_ipi.h>
#endif /* CONFIG_MALI_MTK_GPU_PMU */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_GPU_POWER_TEST)
#include <platform/mtk_platform_common/mtk_platform_whitebox_gpu_power_test.h>
#endif /* CONFIG_MALI_MTK_WHITEBOX_GPU_POWER_TEST */

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP) || IS_ENABLED(CONFIG_MALI_MTK_MMAP_LOGGING)
#include <platform/mtk_platform_common/mtk_platform_debug.h>
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP || CONFIG_MALI_MTK_MMAP_LOGGING */

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
#include <platform/mtk_platform_common/mtk_platform_extra_fence_debug.h>
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_FAULT_WORKER)
#include <platform/mtk_platform_common/mtk_platform_whitebox_fault_worker.h>
#endif /* CONFIG_MALI_MTK_WHITEBOX_FAULT_WORKER */

#if IS_ENABLED(CONFIG_MALI_MTK_MEMTRACK)
#include <platform/mtk_platform_common/mtk_platform_memtrack.h>
#endif /* CONFIG_MALI_MTK_MEMTRACK */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_FORCE_HARD_RESET)
#include <platform/mtk_platform_common/mtk_platform_whitebox_force_hard_reset.h>
#endif /* CONFIG_MALI_MTK_WHITEBOX_FORCE_HARD_RESET */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_DIRECTLY_HARD_RESET)
#include <platform/mtk_platform_common/mtk_platform_whitebox_directly_hard_reset.h>
#endif /* CONFIG_MALI_MTK_WHITEBOX_DIRECTLY_HARD_RESET */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_FORCE_TERMINATE_CSG)
#include <platform/mtk_platform_common/mtk_platform_whitebox_force_terminate_csg.h>
#endif /* CONFIG_MALI_MTK_WHITEBOX_FORCE_TERMINATE_CSG */

#if IS_ENABLED(CONFIG_MALI_MTK_FW_CORE_DUMP)
#include "csf/mali_kbase_csf_firmware_core_dump.h"
#endif /* CONFIG_MALI_MTK_FW_CORE_DUMP */

/* name of the proc root dir */
#define	PROC_ROOT "mtk_mali"
static struct proc_dir_entry *proc_root;
#endif /* CONFIG_MALI_MTK_PROC_FS */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_MISSING_DOORBELL)
#include <platform/mtk_platform_common/mtk_platform_whitebox_missing_doorbell.h>
#endif /* CONFIG_MALI_MTK_WHITEBOX_MISSING_DOORBELL */

#if IS_ENABLED(CONFIG_MALI_MTK_MBRAIN_SUPPORT)
#include <ged_mali_event.h>
#include <platform/mtk_platform_common/mtk_platform_mali_event.h>
#endif /* CONFIG_MALI_MTK_MBRAIN_SUPPORT */
#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_SYNC_UPDATE)
#include <platform/mtk_platform_common/mtk_platform_whitebox_sync_update.h>
#endif /* CONFIG_MALI_MTK_WHITEBOX_SYNC_UPDATE */

#if IS_ENABLED(CONFIG_MALI_MTK_MEMORY_DEBUG)
#include <platform/mtk_platform_common/mtk_platform_debug_memory.h>
#endif /* CONFIG_MALI_MTK_MEMORY_DEBUG */

#if IS_ENABLED(CONFIG_MALI_MTK_POI_KTRACE)
#include <platform/mtk_platform_common/mtk_platform_debug_dump_poi_ktrace.h>
#endif /* CONFIG_MALI_MTK_POI_KTRACE */

#if IS_ENABLED(CONFIG_MALI_MTK_KBASE_MMU_PAGE_FAULT_COUNTER)
#include <platform/mtk_platform_common/mtk_platform_upf_counter.h>
#endif /* CONFIG_MALI_MTK_KBASE_MMU_PAGE_FAULT_COUNTER */

#if IS_ENABLED(CONFIG_MALI_MTK_NEURAL_COMPUTE)
#include <platform/mtk_platform_common/mtk_platform_debug_vknc.h>
#endif /* CONFIG_MALI_MTK_NEURAL_COMPUTE */

#if IS_ENABLED(CONFIG_MALI_MTK_UPF_DFD_DUMP)
#include <platform/mtk_platform_common/mtk_platform_debug_upf_dfd_dump.h>
#endif /* CONFIG_MALI_MTK_UPF_DFD_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_IRQ_OPTIMIZATION)
#include <platform/mtk_platform_common/mtk_platform_irq_optimization.h>
#endif /* CONFIG_MALI_MTK_IRQ_OPTIMIZATION */
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
static unsigned int ipa_register_num;
#endif /* CONFIG_MALI_MIDGARD_DVFS && CONFIG_MALI_MTK_DVFS_POLICY */

#if IS_ENABLED(CONFIG_MALI_MTK_ACCELERATION_STRUCTURE_FORCE_LARGE_PAGE)
#include <platform/mtk_platform_common/mtk_platform_debug_asflp.h>
#endif /* CONFIG_MALI_MTK_ACCELERATION_STRUCTURE_FORCE_LARGE_PAGE */

static bool mfg_powered;
static DEFINE_MUTEX(mfg_pm_lock);
static DEFINE_MUTEX(common_debug_lock);

static struct kbase_device *mali_kbdev;

void mtk_platform_set_ipa_counter(unsigned int cnt_num){
	ipa_register_num = cnt_num;
}
unsigned int mtk_platform_get_ipa_counter(void){
	return ipa_register_num;
}

struct kbase_device *mtk_common_get_kbdev(void)
{
	return mali_kbdev;
}

bool mtk_common_pm_is_mfg_active(void)
{
	return mfg_powered;
}

void mtk_common_pm_mfg_active(void)
{
	mutex_lock(&mfg_pm_lock);
	mfg_powered = true;
	mutex_unlock(&mfg_pm_lock);
}

void mtk_common_pm_mfg_idle(void)
{
	mutex_lock(&mfg_pm_lock);
	mfg_powered = false;
	mutex_unlock(&mfg_pm_lock);
}

#if IS_ENABLED(CONFIG_MALI_MTK_DIAGNOSIS_MODE)
#if IS_ENABLED(CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG)
#define MAX_STATES_NUM 16
extern u8 mcu_state_array[MAX_STATES_NUM];
extern u8 l2_state_array[MAX_STATES_NUM];
extern int mcu_history_idx;
extern int l2_history_idx;
extern unsigned int mcu_change_count;
extern unsigned int l2_change_count;
#endif /* CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG */
#endif /* CONFIG_MALI_MTK_DIAGNOSIS_MODE */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_SYNC_UPDATE)
int mtk_common_whitebox_sync_update_test_mode(void)
{
	return mtk_whitebox_sync_update_test_mode();
}
#endif /* CONFIG_MALI_MTK_WHITEBOX_SYNC_UPDATE */

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
int mtk_common_extra_fence_debug_mode(void)
{
	return mtk_extra_fence_debug_mode();
}

void mtk_common_print_backtrace_for_task(struct kbase_device *kbdev, struct task_struct *task)
{
#ifdef CONFIG_STACKTRACE
	unsigned long stacks[32];
	unsigned int nr_entries;
	int i;

	if (IS_ERR_OR_NULL(kbdev))
		return;

	nr_entries = stack_trace_save_tsk(task, stacks, ARRAY_SIZE(stacks), 0);

	if (nr_entries <= 0) {
		dev_err(kbdev->dev, "Failed to retrieve stack trace: %d\n", nr_entries);
		return;
	}

	dev_err(kbdev->dev, "Backtrace for task %s (pid: %d):", task->comm, task->pid);
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
		mtk_logbuffer_type_print(kbdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION,
			"Backtrace for task %s (pid: %d):\n", task->comm, task->pid);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
	for (i = 0; i < nr_entries; i++) {
		unsigned long addr = stacks[i];
		char sym[KSYM_SYMBOL_LEN];

		sprint_symbol(sym, addr);
		dev_err(kbdev->dev, "%d: [<%p>] %s", i, (void *)addr, sym);
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
		mtk_logbuffer_type_print(kbdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION,
			"%d: [<%p>] %s\n", i, (void *)addr, sym);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
	}
#else
	if (IS_ERR_OR_NULL(kbdev))
		return;

	dev_err(kbdev->dev, "kernel config of STACKTRACE is disabled\n");
#endif /* CONFIG_STACKTRACE */
}
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

#if IS_ENABLED(CONFIG_MALI_MTK_POI_KTRACE)
struct mtk_common_poi_ktrace_data* mtk_common_poi_ktrace_get_recording_entry(enum kbase_ktrace_code code)
{
	return mtk_poi_ktrace_get_recording_entry(code);
}
#endif /* CONFIG_MALI_MTK_POI_KTRACE */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_FORCE_HARD_RESET)
bool mtk_common_whitebox_force_hard_reset_enable(void)
{
	return mtk_whitebox_force_hard_reset_enable();
}
#endif /* CONFIG_MALI_MTK_WHITEBOX_FORCE_HARD_RESET */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_DIRECTLY_HARD_RESET)
bool mtk_common_whitebox_directly_hard_reset_enable(void)
{
	return mtk_whitebox_directly_hard_reset_enable();
}
#endif /* CONFIG_MALI_MTK_WHITEBOX_DIRECTLY_HARD_RESET */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_FORCE_TERMINATE_CSG)
bool mtk_common_whitebox_force_terminate_csg_enable(void)
{
	return mtk_whitebox_force_terminate_csg_enable();
}
#endif /* CONFIG_MALI_MTK_WHITEBOX_FORCE_TERMINATE_CSG */

#if IS_ENABLED(CONFIG_MALI_MTK_KBASE_MMU_PAGE_FAULT_COUNTER)
void mtk_common_upf_counter_add(void)
{
	return mtk_upf_counter_add();
}
#endif /* CONFIG_MALI_MTK_KBASE_MMU_PAGE_FAULT_COUNTER */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_MISSING_DOORBELL)
bool mtk_common_whitebox_missing_doorbell_enable(void)
{
	return mtk_whitebox_missing_doorbell_enable();
}
#endif /* CONFIG_MALI_MTK_WHITEBOX_MISSING_DOORBELL */

#if IS_ENABLED(CONFIG_MALI_MTK_UPF_DFD_DUMP)
bool mtk_common_debug_upf_dfd_dump_enable(void)
{
	return mtk_debug_upf_dfd_dump_enable();
}
#endif /* CONFIG_MALI_MTK_UPF_DFD_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_IRQ_OPTIMIZATION)
unsigned int mtk_common_irq_optimization_enable(void)
{
	return mtk_irq_optimization_enable();
}
#endif /* CONFIG_MALI_MTK_IRQ_OPTIMIZATION */

void mtk_common_debug(enum mtk_common_debug_types type, struct kbase_context *kctx, u64 hook_point)
{
	struct kbase_device *kbdev = (struct kbase_device *)mtk_common_get_kbdev();
#if IS_ENABLED(CONFIG_MALI_MTK_DIAGNOSIS_MODE)
	u64 diagnosis_mode = 0;
	u64 diagnosis_dump_mask = 0;
#endif /* CONFIG_MALI_MTK_DIAGNOSIS_MODE */

	if (IS_ERR_OR_NULL(kbdev))
		return;

	if (type == MTK_COMMON_DBG_DUMP_DB_BY_SETTING)
	{
#if IS_ENABLED(CONFIG_MALI_MTK_DIAGNOSIS_MODE)
		diagnosis_mode = mtk_diagnosis_mode_get_mode();
		diagnosis_dump_mask = mtk_diagnosis_mode_get_dump_mask();

		/* Prevent have log in job irq handler for CS_FAULT, CS_FATAL */
		if (((hook_point & MTK_DBG_HOOK_CSFAULT) != MTK_DBG_HOOK_CSFAULT) &&
			((hook_point & MTK_DBG_HOOK_CSFATAL) != MTK_DBG_HOOK_CSFATAL)) {
#if IS_ENABLED(CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG)
			lockdep_off();
			mtk_debug_dump_pm_status(kbdev);
			mtk_debug_pm_mcu_l2_status(kbdev);
			lockdep_on();
#endif /* CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG */
		}

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
		mtk_logbuffer_type_print(kbdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION,
			"diagnosis hook = 0x%08llx, mode = %llu, mask = 0x%08llx\n", hook_point, diagnosis_mode, diagnosis_dump_mask);
#else /* CONFIG_MALI_MTK_LOG_BUFFER */
		dev_info(kbdev->dev, "diagnosis hook = 0x%08llx, mode = %llu, mask = 0x%08llx", hook_point, diagnosis_mode, diagnosis_dump_mask);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
		if (hook_point & diagnosis_dump_mask) {
			if (diagnosis_mode == 0) {
				return; // do nothing if diagnosis mode is not enabled
			} else if (diagnosis_mode == 1) {
				type = MTK_COMMON_DBG_TRIGGER_KERNEL_API;
			} else if (diagnosis_mode == 2) {
				type = MTK_COMMON_DBG_DUMP_FULL_DB;
			}
		} else {
			return; // do nothing if hook point is not matched
		}
#else /* CONFIG_MALI_MTK_DIAGNOSIS_MODE */
		return;
#endif /* CONFIG_MALI_MTK_DIAGNOSIS_MODE */
	}

	lockdep_off();
#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
#if IS_ENABLED(CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG)
	if ( type == MTK_COMMON_DBG_DUMP_PM_STATUS) {
		mtk_debug_dump_pm_status(kbdev);
		mtk_debug_pm_mcu_l2_status(kbdev);
	}
#endif /* CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG */
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP*/
	do {
		if (!mutex_trylock(&common_debug_lock)) {
			pr_info("[%s]lock held, bypass debug dump", __func__);
			break;
		}
		switch (type) {
#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
		case MTK_COMMON_DBG_CSF_DUMP_GROUPS_QUEUES:
			mtk_debug_csf_dump_groups_and_queues(kbdev, kctx);
			break;
		case MTK_COMMON_DBG_CSF_DUMP_ITER_HWIF:
			mtk_debug_csf_dump_iterator_hwif(kbdev);
			break;
		case MTK_COMMON_DBG_CSF_DUMP_ITER_HWIF_LOCKED:
			mtk_debug_csf_dump_iterator_hwif_locked(kbdev);
			break;
		case MTK_COMMON_DBG_DUMP_INFRA_STATUS:
			if (!mtk_common_gpufreq_bringup())
				mtk_debug_dump_infra_status(kbdev);
			break;
		case MTK_COMMON_DBG_DUMP_GIC_STATUS:
			mtk_debug_dump_gic_status(kbdev);
			break;
		case MTK_COMMON_DBG_DUMP_AS_STATUS:
			mtk_debug_dump_as_status(kbdev);
			break;
		case MTK_COMMON_DBG_DUMP_AS_STATUS_NOLOCK:
			mtk_debug_dump_as_status_nolock(kbdev);
			break;
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP*/
#if IS_ENABLED(CONFIG_MALI_MTK_FW_CORE_DUMP)
		case MTK_COMMON_DBG_DUMP_FW_CORE_DUMP:
			mtk_debug_dump_fw_core_dump(kbdev);
			break;
#endif /* CONFIG_MALI_MTK_FW_CORE_DUMP */
#if IS_ENABLED(CONFIG_MALI_MTK_POI_KTRACE)
		case MTK_COMMON_DBG_DUMP_POI_KTRACE:
			mtk_debug_dump_poi_ktrace(kbdev);
			break;
#endif /* CONFIG_MALI_MTK_POI_KTRACE */
#if IS_ENABLED(CONFIG_MALI_MTK_DIAGNOSIS_MODE)
		case MTK_COMMON_DBG_DUMP_FULL_DB:
			dev_info(kbdev->dev, "trigger gpu full DB dump");
#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG) && IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
			if (diagnosis_dump_mask & MTK_DBG_COMMON_DUMP_ENABLE_GROUPS_QUEUES) {
				mtk_debug_csf_dump_groups_and_queues(kbdev, kctx);
			}
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */
#if IS_ENABLED(CONFIG_MALI_MTK_KE_DUMP_FWLOG)
			if (!(diagnosis_dump_mask & MTK_DBG_COMMON_DUMP_SKIP_FWLOG)) {
				mtk_kbase_csf_firmware_ke_dump_fwlog(kbdev); /* dump fwlog, reserve 1MB for fwlog */
			}
#endif /* CONFIG_MALI_MTK_KE_DUMP_FWLOG */
			BUG_ON(1);
			break;
		case MTK_COMMON_DBG_TRIGGER_KERNEL_API:
#if IS_ENABLED(CONFIG_MTK_AEE_FEATURE)
			aee_kernel_exception("GPU", "pid:%d", (kctx) ? kctx->tgid : -1);
#endif /* CONFIG_MTK_AEE_FEATURE */
			break;
#endif /* CONFIG_MALI_MTK_DIAGNOSIS_MODE */
		default:
			dev_info(kbdev->dev, "@%s: unsupported type (%d)", __func__, type);
			break;
		}
		mutex_unlock(&common_debug_lock);
	} while (false);
	lockdep_on();
}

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

int mtk_common_gpufreq_commit(int opp_idx)
{
	int ret = -1;

	mutex_lock(&mfg_pm_lock);
	if (opp_idx >= 0 && mtk_common_pm_is_mfg_active()) {
#if IS_ENABLED(CONFIG_MTK_GPUFREQ_V2)
		ret = mtk_common_gpufreq_bringup() ?
			-1 : gpufreq_commit(TARGET_DEFAULT, opp_idx);
#else
		ret = mtk_common_gpufreq_bringup() ?
			-1 : mt_gpufreq_target(opp_idx, KIR_POLICY);
#endif /* CONFIG_MTK_GPUFREQ_V2 */
	}
	mutex_unlock(&mfg_pm_lock);

	return ret;
}

int mtk_common_gpufreq_dual_commit(int gpu_oppidx, int stack_oppidx)
{
	int ret = -1;

	mutex_lock(&mfg_pm_lock);
	if (stack_oppidx >= 0 && mtk_common_pm_is_mfg_active()) {
#if IS_ENABLED(CONFIG_MTK_GPUFREQ_V2)
		ret = mtk_common_gpufreq_bringup() ?
			-1 : gpufreq_dual_commit(gpu_oppidx, stack_oppidx);
#else
		ret = mtk_common_gpufreq_bringup() ?
			-1 : mt_gpufreq_target(stack_oppidx, KIR_POLICY);
#endif /* CONFIG_MTK_GPUFREQ_V2 */
	}
	mutex_unlock(&mfg_pm_lock);

	return ret;
}

int mtk_common_ged_dvfs_get_last_commit_idx(void)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	return (int)ged_dvfs_get_last_commit_idx();
#else
	return -1;
#endif
}

int mtk_common_ged_dvfs_get_last_commit_top_idx(void)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	return (int)ged_dvfs_get_last_commit_top_idx();
#else
	return -1;
#endif
}

int mtk_common_ged_dvfs_get_last_commit_stack_idx(void)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	return (int)ged_dvfs_get_last_commit_stack_idx();
#else
	return -1;
#endif
}
unsigned long mtk_common_ged_dvfs_write_sysram_last_commit_idx(void)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	return (unsigned long)ged_dvfs_write_sysram_last_commit_idx();
#else
	return -1;
#endif
}

unsigned long mtk_common_ged_dvfs_write_sysram_last_commit_top_idx(void)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	return (unsigned long)ged_dvfs_write_sysram_last_commit_top_idx();
#else
	return -1;
#endif
}

unsigned long mtk_common_ged_dvfs_write_sysram_last_commit_stack_idx(void)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	return (unsigned long)ged_dvfs_write_sysram_last_commit_stack_idx();
#else
	return -1;
#endif
}

unsigned long mtk_common_ged_dvfs_write_sysram_last_commit_dual(void) {
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
		return (unsigned long)ged_dvfs_write_sysram_last_commit_dual();
#else
		return -1;
#endif
}

unsigned long mtk_common_ged_dvfs_write_sysram_last_commit_idx_test(int commit_idx) {
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	return (unsigned long)ged_dvfs_write_sysram_last_commit_idx_test(commit_idx);
#else
	return -1;
#endif
}

unsigned long mtk_common_ged_dvfs_write_sysram_last_commit_top_idx_test(int commit_idx)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	return (unsigned long)ged_dvfs_write_sysram_last_commit_top_idx_test(commit_idx);
#else
	return -1;
#endif
}

unsigned long mtk_common_ged_dvfs_write_sysram_last_commit_stack_idx_test(int commit_idx)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	return (unsigned long)ged_dvfs_write_sysram_last_commit_stack_idx_test(commit_idx);
#else
	return -1;
#endif
}

unsigned long mtk_common_ged_dvfs_write_sysram_last_commit_dual_test(int top_idx, int stack_idx)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	return (unsigned long)ged_dvfs_write_sysram_last_commit_dual_test(top_idx, stack_idx);
#else
	return -1;
#endif
}

int mtk_common_ged_dvfs_update_step_size(int low_step, int med_step, int high_step)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	return ged_dvfs_update_step_size(low_step, med_step, high_step);
#else
	return -1;
#endif
}

int mtk_common_ged_dvfs_update_platform_step_size(int low_step, int med_step, int high_step ,int ultra_low_step, int ultra_med_step, int ultra_high_step)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	return ged_dvfs_update_platform_step_size(low_step, med_step, high_step,ultra_low_step,ultra_med_step,ultra_high_step);
#else
	return -1;
#endif
}


int mtk_common_ged_dvfs_get_gov_mask_support(void)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	return (unsigned int)ged_dvfs_get_gov_mask_support();
#else
	return -1;
#endif
}

int mtk_common_ged_dvfs_get_gov_mask_enable(void)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	return (unsigned int)ged_dvfs_get_gov_mask_enable();
#else
	return -1;
#endif
}

int mtk_common_ged_dvfs_get_desire_mask(void)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	return (unsigned int)ged_dvfs_get_desire_mask();
#else
	return -1;
#endif
}

int mtk_common_ged_dvfs_set_gov_mask_enable(unsigned int enable)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	ged_dvfs_set_gov_mask_enable(enable);
	return 0;
#else
	return -1;
#endif
}

int mtk_common_ged_dvfs_get_dcs_enable(void)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	return ged_dvfs_get_dcs_enable();
#else
	return -1;
#endif
}

#if IS_ENABLED(CONFIG_MALI_MTK_AUTOLP_ENABLE)
unsigned int mtk_common_ged_dvfs_get_autolp_status(void)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	return (unsigned int)ged_dvfs_get_autolp_status();
#else
	return -1;
#endif
}

int mtk_common_ged_dvfs_set_autolp_disable(unsigned int disable)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	ged_dvfs_set_autolp_disable(disable);
	return 0;
#else
	return -1;
#endif
}

#endif

void mtk_common_get_system_timer_and_record(struct kbase_device *kbdev)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && \
	IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY) && \
	IS_ENABLED(CONFIG_MALI_MTK_GPU_DVFS_READ_SOC_TIMER)
	u64 system_time_tmp = 0;
	bool gpu_ready;

	lockdep_assert_held(&kbdev->hwaccess_lock);

	gpu_ready = kbdev->pm.backend.gpu_ready;

	if (gpu_ready) {
		kbase_backend_get_gpu_time_norequest(kbdev, NULL, &system_time_tmp, NULL);
		ged_dvfs_record_soc_timer(system_time_tmp);
	}

	return;
#else
	return;
#endif

}

int mtk_common_ged_pwr_hint(int pwr_hint)
{
	return 0;
}

void mtk_common_ged_set_apo_api_sync_status(int apo_api_sync_status)
{
	ged_set_apo_api_sync_status(apo_api_sync_status);
}

#if IS_ENABLED(CONFIG_PROC_FS)
static void mtk_common_procfs_init(struct kbase_device *kbdev)
{
	if (IS_ERR_OR_NULL(kbdev))
		return;

  	proc_root = proc_mkdir(PROC_ROOT, NULL);
  	if (!proc_root) {
		dev_info(kbdev->dev, "@%s: Cann't create /proc/%s", __func__, PROC_ROOT);
  		return;
  	}

#if IS_ENABLED(CONFIG_MALI_MTK_MEMTRACK)
	mtk_memtrack_procfs_init(kbdev, proc_root);
#endif /* CONFIG_MALI_MTK_MEMTRACK */
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
	mtk_logbuffer_procfs_init(kbdev, proc_root);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */

#if IS_ENABLED(CONFIG_MALI_MTK_FW_CORE_DUMP)
	mtk_debug_dump_fw_core_dump_procfs_init(kbdev, proc_root);
#endif /* CONFIG_MALI_MTK_FW_CORE_DUMP */
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	mtk_dvfs_procfs_init(kbdev, proc_root);
#endif /* CONFIG_MALI_MIDGARD_DVFS && CONFIG_MALI_MTK_DVFS_POLICY */
#if IS_ENABLED(CONFIG_MALI_MTK_ACCELERATION_STRUCTURE_FORCE_LARGE_PAGE)
	mtk_debug_asflp_procfs_init(kbdev, proc_root);
#endif /* CONFIG_MALI_MTK_ACCELERATION_STRUCTURE_FORCE_LARGE_PAGE */
}

static void mtk_common_procfs_term(struct kbase_device *kbdev)
{
	if (IS_ERR_OR_NULL(kbdev))
		return;

#if IS_ENABLED(CONFIG_MALI_MTK_MEMTRACK)
	mtk_memtrack_procfs_term(kbdev, proc_root);
#endif /* CONFIG_MALI_MTK_MEMTRACK */
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
	mtk_logbuffer_procfs_term(kbdev, proc_root);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	mtk_dvfs_procfs_term(kbdev, proc_root);
#endif /* CONFIG_MALI_MIDGARD_DVFS && CONFIG_MALI_MTK_DVFS_POLICY */
#if IS_ENABLED(CONFIG_MALI_MTK_ACCELERATION_STRUCTURE_FORCE_LARGE_PAGE)
	mtk_debug_asflp_procfs_term(kbdev, proc_root);
#endif /* CONFIG_MALI_MTK_ACCELERATION_STRUCTURE_FORCE_LARGE_PAGE */
#if IS_ENABLED(CONFIG_MALI_MTK_FW_CORE_DUMP)
	mtk_debug_dump_fw_core_dump_procfs_term(kbdev, proc_root);
#endif /* CONFIG_MALI_MTK_FW_CORE_DUMP */

	proc_root = NULL;
	remove_proc_entry(PROC_ROOT, NULL);
}
#endif /* CONFIG_MALI_MTK_PROC_FS */

#if IS_ENABLED(CONFIG_MALI_MTK_SYSFS)
void mtk_common_sysfs_init(struct kbase_device *kbdev)
{
	if (IS_ERR_OR_NULL(kbdev))
		return;

#if IS_ENABLED(CONFIG_MALI_MTK_DIAGNOSIS_MODE)
	mtk_diagnosis_mode_sysfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_DIAGNOSIS_MODE */
}

void mtk_common_sysfs_term(struct kbase_device *kbdev)
{
	if (IS_ERR_OR_NULL(kbdev))
		return;

#if IS_ENABLED(CONFIG_MALI_MTK_DIAGNOSIS_MODE)
	mtk_diagnosis_mode_sysfs_term(kbdev);
#endif /* CONFIG_MALI_MTK_DIAGNOSIS_MODE */
}
#endif /* CONFIG_MALI_MTK_SYSFS */

#if IS_ENABLED(CONFIG_MALI_MTK_KBASE_MMU_PAGE_FAULT_COUNTER)
unsigned long long mtk_common_upf_counter_get(void)
{
	return mtk_upf_counter_get();
}
void mtk_common_upf_counter_reset(void)
{
	mtk_upf_counter_reset();
}
#endif /* CONFIG_MALI_MTK_KBASE_MMU_PAGE_FAULT_COUNTER */

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_FS)
void mtk_common_debugfs_init(struct kbase_device *kbdev)
{
	if (IS_ERR_OR_NULL(kbdev))
		return;

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_GPU_POWER_TEST)
	mtk_debug_whitebox_gpu_power_test_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_WHITEBOX_GPU_POWER_TEST */

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
	mtk_debug_csf_debugfs_init(kbdev);
	mtk_debug_cshw_ctrl_dump_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP */
#if IS_ENABLED(CONFIG_MALI_MTK_MMAP_LOGGING)
	mtk_debug_mmap_logging_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_MMAP_LOGGING */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_SYNC_UPDATE)
	mtk_whitebox_sync_update_test_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_WHITEBOX_SYNC_UPDATE */

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
	mtk_logbuffer_deferred_enable_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	mtk_extra_fence_debug_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_FAULT_WORKER)
	mtk_whitebox_fault_worker_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_WHITEBOX_FAULT_WORKER */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_FORCE_HARD_RESET)
	mtk_whitebox_force_hard_reset_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_WHITEBOX_FORCE_HARD_RESET */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_DIRECTLY_HARD_RESET)
	mtk_whitebox_directly_hard_reset_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_WHITEBOX_DIRECTLY_HARD_RESET */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_FORCE_TERMINATE_CSG)
	mtk_whitebox_force_terminate_csg_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_WHITEBOX_FORCE_TERMINATE_CSG */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_MISSING_DOORBELL)
	mtk_whitebox_missing_doorbell_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_WHITEBOX_MISSING_DOORBELL */

#if IS_ENABLED(CONFIG_MALI_MTK_MEMORY_DEBUG)
	mtk_memory_debug_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_MEMORY_DEBUG */

#if IS_ENABLED(CONFIG_MALI_MTK_FW_ANALYSIS_DUMP)
	mtk_debug_dump_fw_analysis_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_FW_ANALYSIS_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_KBASE_MMU_PAGE_FAULT_COUNTER)
	mtk_upf_counter_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_KBASE_MMU_PAGE_FAULT_COUNTER */

#if IS_ENABLED(CONFIG_MALI_MTK_NEURAL_COMPUTE)
	mtk_vknc_debug_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_NEURAL_COMPUTE */

#if IS_ENABLED(CONFIG_MALI_MTK_UPF_DFD_DUMP)
	mtk_debug_upf_dfd_dump_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_UPF_DFD_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_IRQ_OPTIMIZATION)
	mtk_irq_optimization_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_IRQ_OPTIMIZATION */

#if IS_ENABLED(CONFIG_MALI_MTK_ACCELERATION_STRUCTURE_FORCE_LARGE_PAGE)
	mtk_debug_asflp_enable_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_ACCELERATION_STRUCTURE_FORCE_LARGE_PAGE */

}
#if IS_ENABLED(CONFIG_MALI_CSF_SUPPORT)
void mtk_common_csf_debugfs_init(struct kbase_device *kbdev)
{
	if (IS_ERR_OR_NULL(kbdev))
		return;

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
	mtk_debug_csf_debugfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP */
}
#endif /* CONFIG_MALI_CSF_SUPPORT */
#endif /* CONFIG_MALI_MTK_DEBUG_FS */

int mtk_common_device_init(struct kbase_device *kbdev)
{
	if (IS_ERR_OR_NULL(kbdev)) {
		dev_info(kbdev->dev, "@%s: invalid kbdev", __func__);
		return -1;
	}

	mali_kbdev = kbdev;

	if (mtk_platform_pm_init(kbdev)) {
		dev_info(kbdev->dev, "@%s: Failed to init Platform PM", __func__);
		return -1;
	}

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
	mtk_logbuffer_init(kbdev);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */

#if IS_ENABLED(CONFIG_MALI_MTK_PROC_FS)
	mtk_common_procfs_init(kbdev);
#endif /* CONFIG_MALI_MTK_PROC_FS */

#if IS_ENABLED(CONFIG_MALI_MTK_KBASE_MMU_PAGE_FAULT_LOG)
	mutex_init(&kbdev->register_check_lock);
	mutex_init(&kbdev->mmu_debug_info_lock);
	kbdev->mmu_debug_info_head = 0;
#endif /* CONFIG_MALI_MTK_KBASE_MMU_PAGE_FAULT_LOG */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_GPU_POWER_TEST)
	mtk_debug_whitebox_gpu_power_test_init();
#endif /* CONFIG_MALI_MTK_WHITEBOX_GPU_POWER_TEST */

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
	mtk_debug_dump_infra_status_init();
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_KBASE_MMU_PAGE_FAULT_COUNTER)
	mtk_upf_counter_init();
#endif /* CONFIG_MALI_MTK_KBASE_MMU_PAGE_FAULT_COUNTER */

#if IS_ENABLED(CONFIG_MALI_MTK_TRIGGER_KE)
	kbdev->exception_mask = (1u << EXCEPTION_RESET_FAILED);
	if (!of_property_read_u32(kbdev->dev->of_node, "exception-mask", &kbdev->exception_mask))
		dev_info(kbdev->dev, "@%s: exception_mask=0x%x",
				__func__, kbdev->exception_mask);
	else
		dev_info(kbdev->dev, "@%s: no dts property setting, default exception_mask=0x%x",
				__func__, kbdev->exception_mask);
#endif /* CONFIG_MALI_MTK_TRIGGER_KE */

#if IS_ENABLED(CONFIG_MALI_MTK_GPU_PMU)
	mtk_mfg_counter_init();
	MTK_GPU_Power_model_init();
	MTK_LTR_gpu_pmu_init();
#endif /* CONFIG_MALI_MTK_GPU_PMU */

#if IS_ENABLED(CONFIG_MALI_MTK_GPU_RESET_DEBUG)
	kbdev->reset_exception_mask = 0;
	if (!of_property_read_u32(kbdev->dev->of_node, "reset-exception-mask", &kbdev->reset_exception_mask))
		dev_info(kbdev->dev, "@%s: reset_exception_mask=0x%x",
				__func__, kbdev->reset_exception_mask);
	else
		dev_info(kbdev->dev, "@%s: no dts property setting, default reset_exception_mask=0x%x",
				__func__, kbdev->reset_exception_mask);
#endif /* CONFIG_MALI_MTK_GPU_RESET_DEBUG */

#if IS_ENABLED(CONFIG_MALI_MTK_MBRAIN_SUPPORT)
	ged_mali_event_init();
#endif /* CONFIG_MALI_MTK_MBRAIN_SUPPORT */
#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_SYNC_UPDATE)
	mtk_whitebox_sync_update_test_init();
#endif /* CONFIG_MALI_MTK_WHITEBOX_SYNC_UPDATE */

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	mtk_extra_fence_debug_init();
	kbdev->scheduler_kthread_exec_begin_time = ktime_get();
	kbdev->scheduler_kthread_exec_end_time = ktime_get();
	kbdev->kcpuq_kthread_exec_begin_time = ktime_get();
	kbdev->kcpuq_kthread_exec_end_time = ktime_get();
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

#if IS_ENABLED(CONFIG_MALI_MTK_MEMORY_DEBUG)
	kbdev->memory_debug_mode = false;
#endif /* CONFIG_MALI_MTK_MEMORY_DEBUG */

#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	mtk_dvfs_init(kbdev);
#endif /* CONFIG_MALI_MIDGARD_DVFS && CONFIG_MALI_MTK_DVFS_POLICY */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_FORCE_HARD_RESET)
	mtk_whitebox_force_hard_reset_init();
#endif /* CONFIG_MALI_MTK_WHITEBOX_FORCE_HARD_RESET */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_DIRECTLY_HARD_RESET)
	mtk_whitebox_directly_hard_reset_init();
#endif /* CONFIG_MALI_MTK_WHITEBOX_DIRECTLY_HARD_RESET */

#if IS_ENABLED(CONFIG_MALI_MTK_MEMTRACK)
	mtk_memtrack_init(kbdev);
#endif /* CONFIG_MALI_MTK_MEMTRACK */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_FORCE_TERMINATE_CSG)
	mtk_whitebox_force_terminate_csg_init();
#endif /* CONFIG_MALI_MTK_WHITEBOX_FORCE_TERMINATE_CSG */

#if IS_ENABLED(CONFIG_MALI_MTK_WHITEBOX_MISSING_DOORBELL)
	mtk_whitebox_missing_doorbell_init();
#endif /* CONFIG_MALI_MTK_WHITEBOX_MISSING_DOORBELL */

#if IS_ENABLED(CONFIG_MALI_MTK_FW_ANALYSIS_DUMP)
	mtk_debug_dump_fw_analysis_init(kbdev);
#endif /* CONFIG_MALI_MTK_FW_ANALYSIS_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_GOV_CORE_MASK_DEBUG)
	kbdev->gov_core_mask_disable = 0;
#endif /* CONFIG_MALI_MTK_GOV_CORE_MASK_DEBUG */

#if IS_ENABLED(CONFIG_MALI_MTK_AUTOLP_ENABLE)
	kbdev->set_AutoLP_disable = 0;
#endif /* CONFIG_MALI_MTK_GOV_CORE_MASK_DEBUG */

#if IS_ENABLED(CONFIG_MALI_MTK_NEURAL_CORE_MASK_VALID_DISABLE)
	kbdev->neural_core_mask_valid_disable = 0;
#endif /* CONFIG_MALI_MTK_GOV_CORE_MASK_DEBUG */

#if IS_ENABLED(CONFIG_MALI_MTK_POI_KTRACE)
	mtk_debug_dump_poi_ktrace_init();
#endif /* CONFIG_MALI_MTK_POI_KTRACE */

#if IS_ENABLED(CONFIG_MALI_MTK_UPF_DFD_DUMP)
	mtk_debug_upf_dfd_dump_init();
#endif /* CONFIG_MALI_MTK_UPF_DFD_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_IRQ_OPTIMIZATION)
	mtk_irq_optimization_init();
#endif /* CONFIG_MALI_MTK_IRQ_OPTIMIZATION */

#if IS_ENABLED(CONFIG_MALI_MTK_ACCELERATION_STRUCTURE_FORCE_LARGE_PAGE)
	mtk_debug_asflp_init(kbdev);
#endif /* CONFIG_MALI_MTK_ACCELERATION_STRUCTURE_FORCE_LARGE_PAGE */

	return 0;
}

void mtk_common_device_term(struct kbase_device *kbdev)
{
	if (IS_ERR_OR_NULL(kbdev)) {
		dev_info(kbdev->dev, "@%s: invalid kbdev", __func__);
		return;
	}

#if IS_ENABLED(CONFIG_MALI_MTK_PROC_FS)
	mtk_common_procfs_term(kbdev);
#endif /* CONFIG_MALI_MTK_PROC_FS */

#if IS_ENABLED(CONFIG_MALI_MTK_KBASE_MMU_PAGE_FAULT_LOG)
	mutex_destroy(&kbdev->register_check_lock);
	mutex_destroy(&kbdev->mmu_debug_info_lock);
#endif /* CONFIG_MALI_MTK_KBASE_MMU_PAGE_FAULT_LOG */

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
	mtk_logbuffer_term(kbdev);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	mtk_dvfs_term(kbdev);
#endif /* CONFIG_MALI_MIDGARD_DVFS && CONFIG_MALI_MTK_DVFS_POLICY */

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
	mtk_debug_dump_infra_status_term();
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_GPU_PMU)
	mtk_mfg_counter_destroy();
	MTK_GPU_Power_model_destroy();
	MTK_LTR_gpu_pmu_destroy();
#endif /* CONFIG_MALI_MTK_GPU_PMU */

#if IS_ENABLED(CONFIG_MALI_MTK_MEMTRACK)
	mtk_memtrack_term(kbdev);
#endif /* CONFIG_MALI_MTK_MEMTRACK */

	mtk_platform_pm_term(kbdev);
}
