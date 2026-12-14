// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#include <mali_kbase.h>
#include <mali_kbase_defs.h>
#include "backend/gpu/mali_kbase_pm_internal.h"

#if IS_ENABLED(CONFIG_MALI_CORESIGHT)
#include <debug/backend/mali_kbase_debug_coresight_internal_csf.h>
#endif /* IS_ENABLED(CONFIG_MALI_CORESIGHT) */

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
#include "mtk_platform_logbuffer.h"
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */

#if IS_ENABLED(CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG)
#include "mtk_platform_debug.h"
#endif

static void pm_status_print(struct kbase_device *kbdev, const char *fmt, ...)
{
	va_list args;
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
	uint8_t buffer[MTK_LOG_BUFFER_ENTRY_SIZE];
#else /* CONFIG_MALI_MTK_LOG_BUFFER */
	uint8_t buffer[512];
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */

	va_start(args, fmt);
	int ret = vsnprintf(buffer, sizeof(buffer), fmt, args);
	va_end(args);

	if (ret > 0) {
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
		mtk_logbuffer_type_print(kbdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION, "%s", buffer);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
		dev_info(kbdev->dev, "%s", buffer);
	}
}

#if IS_ENABLED(CONFIG_MALI_CSF_SUPPORT)
static const char *mtk_debug_mcu_state_to_string(enum kbase_mcu_state state)
{
	const char *const strings[] = {
#define KBASEP_MCU_STATE(n) #n,
#include "mali_kbase_pm_mcu_states.h"
#undef KBASEP_MCU_STATE
	};
	if ((size_t)state >= ARRAY_SIZE(strings))
		return "Bad MCU state";
	else
		return strings[state];
}
#else
static const char *mtk_debug_core_state_to_string(enum kbase_shader_core_state state)
{
	const char *const strings[] = {
#define KBASEP_SHADER_STATE(n) #n,
#include "mali_kbase_pm_shader_states.h"
#undef KBASEP_SHADER_STATE
	};
	if ((size_t)state >= ARRAY_SIZE(strings))
		return "Bad shader core state";
	else
		return strings[state];
}
#endif

static const char *mtk_debug_l2_core_state_to_string(enum kbase_l2_core_state state)
{
	const char *const strings[] = {
#define KBASEP_L2_STATE(n) #n,
#include "mali_kbase_pm_l2_states.h"
#undef KBASEP_L2_STATE
	};
	if ((size_t)state >= ARRAY_SIZE(strings))
		return "Bad level 2 cache state";
	else
		return strings[state];
}
#if IS_ENABLED(CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG)

struct record {
	var_name_t var;
	int value;
	int line;
};

static struct record records[MAX_RECORDS];
static int record_count = 0;

void mtk_debug_pm_add_record(var_name_t var, int value, int line)
{
	if (record_count < 0)
		record_count  = 0;
	if (record_count < MAX_RECORDS) {
		records[record_count].var = var;
		records[record_count].value = value;
		records[record_count].line = line;
		record_count++;
	} else {
		record_count = 0;
		records[record_count].var = var;
		records[record_count].value = value;
		records[record_count].line = line;
	record_count++;
	}
}

void mtk_debug_print_records(struct kbase_device *kbdev)
{
	int i, record_tmp;
	record_tmp = record_count;

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
	mtk_logbuffer_type_print(kbdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION, "=== Records ===\n");
#else
	pm_status_print(kbdev, "=== Records ===\n");
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */

	for (i = 0; i < MAX_RECORDS; i++) {
		if (record_tmp + i >= MAX_RECORDS)
			record_tmp = -i;
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
		mtk_logbuffer_type_print(kbdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION, "[%d] %s, %d, %d\n",
			i,
			var_name_str[records[record_tmp + i].var],
			records[record_tmp + i].value,
			records[record_tmp + i].line);
#else
		pm_status_print(kbdev, "[%d] %s, %d, %d\n",
			i,
			var_name_str[records[record_tmp + i].var],
			records[record_tmp + i].value,
			records[record_tmp + i].line);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
	}
}

void mtk_debug_dump_backup_history_pm_status(struct kbase_device *kbdev)
{
#if IS_ENABLED(CONFIG_MALI_CSF_SUPPORT)
	pm_status_print(kbdev,
		"Dump backup history pm status\n");
	pm_status_print(kbdev,
		"[CSF_HIST] firmware_booted_once:%d firmware_inited=%d firmware_reloaded=%d firmware_reload_needed=%d interrupt_received=%d\n",
			 kbdev->csf.backup_hist_firmware_booted_once,
			 kbdev->csf.backup_hist_firmware_inited,
			 kbdev->csf.backup_hist_firmware_reloaded,
			 kbdev->csf.backup_hist_firmware_reload_needed,
			 kbdev->csf.backup_hist_interrupt_received);
#if IS_ENABLED(CONFIG_MALI_CORESIGHT)
	pm_status_print(kbdev,
		"[CSF_HIST] firmware_hctl_core_pwr=%d glb_init_request_pending=%d disable_on_pmode_enter=%d enable_on_pmode_exit=%d\n",
			 kbdev->csf.backup_hist_firmware_hctl_core_pwr,
			 kbdev->csf.backup_hist_glb_init_request_pending,
			 kbdev->csf.backup_hist_coresight.disable_on_pmode_enter,
			 kbdev->csf.backup_hist_coresight.enable_on_pmode_exit);
#else
	pm_status_print(kbdev,
		"[CSF_HIST] firmware_hctl_core_pwr=%d glb_init_request_pending=%d\n",
			 kbdev->csf.backup_hist_firmware_hctl_core_pwr,
			 kbdev->csf.backup_hist_glb_init_request_pending);
#endif
	pm_status_print(kbdev,
		"[PM_HIST] in_reset=%d reset_done=%d gpu_powered=%d gpu_ready=%d mcu_state=%s l2_state=%s mcu_desired=%d l2_desired=%d l2_always_on=%d\n",
			 kbdev->pm.backend.backup_hist_in_reset,
			 kbdev->pm.backend.backup_hist_reset_done,
			 kbdev->pm.backend.backup_hist_is_gpu_powered,
			 kbdev->pm.backend.backup_hist_gpu_ready,
			 mtk_debug_mcu_state_to_string(kbdev->pm.backend.backup_hist_mcu_state),
			 mtk_debug_l2_core_state_to_string(kbdev->pm.backend.backup_hist_l2_state),
			 kbdev->pm.backend.backup_hist_mcu_desired,
			 kbdev->pm.backend.backup_hist_l2_desired,
			 kbdev->pm.backend.backup_hist_l2_always_on);
	pm_status_print(kbdev,
		"[PM_HIST] l2_force_off_after_mcu_halt=%d policy_change_clamp_state_to_off=%d gpu_wakeup_override=%d runtime_suspend_abort_reason=%d\n",
			 kbdev->pm.backend.backup_hist_l2_force_off_after_mcu_halt,
			 kbdev->pm.backend.backup_hist_policy_change_clamp_state_to_off,
			 kbdev->pm.backend.backup_hist_gpu_wakeup_override,
			 kbdev->pm.backend.backup_hist_runtime_suspend_abort_reason);
	pm_status_print(kbdev,
		"[PM_HIST] hwcnt_desired=%d hwcnt_disabled=%d poweroff_wait_in_progress=%d invoke_poweroff_wait_wq_when_l2_off=%d poweron_required=%d\n",
			 kbdev->pm.backend.backup_hist_hwcnt_desired,
			 kbdev->pm.backend.backup_hist_hwcnt_disabled,
			 kbdev->pm.backend.backup_hist_poweroff_wait_in_progress,
			 kbdev->pm.backend.backup_hist_invoke_poweroff_wait_wq_when_l2_off,
			 kbdev->pm.backend.backup_hist_poweron_required);
	pm_status_print(kbdev,
		"[PM_HIST] pm.suspending=%d pm_sched_flags=%d mmu_page_migrate_in_progress=%d faults_pending=%d corestack_driver_control=%d\n",
			 kbase_pm_is_suspending(kbdev),
			 kbdev->pm.backend.backup_hist_csf_pm_sched_flags,
			 kbdev->backup_hist_mmu_page_migrate_in_progress,
			 atomic_read(&kbdev->backup_hist_faults_pending),
			 corestack_driver_control);
	pm_status_print(kbdev,
		"[PM_HIST] kbase_pm_is_mcu_desired=%d kbase_pm_is_l2_desired=%d has_host_pwr_iface=%d pwr_cntl_delegated=%d cache_clean_in_progress=%d\n",
			 kbdev->pm.backend.backup_hist_is_mcu_desired,
			 kbdev->pm.backend.backup_hist_is_l2_desired,
			 kbdev->pm.backend.backup_hist_has_host_pwr_iface,
			 kbdev->pm.backend.backup_hist_pwr_cntl_delegated,
			 kbdev->backup_hist_cache_clean_in_progress);
#endif /* CONFIG_MALI_CSF_SUPPORT */
}
void mtk_debug_backup_history_pm_status(struct kbase_device *kbdev)
{
#if IS_ENABLED(CONFIG_MALI_CSF_SUPPORT)
	kbdev->csf.backup_hist_firmware_booted_once = kbdev->csf.firmware_booted_once;
	kbdev->csf.backup_hist_firmware_inited = kbdev->csf.firmware_inited;
	kbdev->csf.backup_hist_firmware_reloaded = kbdev->csf.firmware_reloaded;
	kbdev->csf.backup_hist_firmware_reload_needed = kbdev->csf.firmware_reload_needed;
	kbdev->csf.backup_hist_interrupt_received = kbdev->csf.interrupt_received;
	kbdev->csf.backup_hist_firmware_hctl_core_pwr = kbdev->csf.firmware_hctl_core_pwr;
	kbdev->csf.backup_hist_glb_init_request_pending = kbdev->csf.glb_init_request_pending;
#if IS_ENABLED(CONFIG_MALI_CORESIGHT)
	kbdev->csf.coresight.backup_hist_disable_on_pmode_enter = kbdev->csf.coresight.disable_on_pmode_enter;
	kbdev->csf.coresight.backup_hist_enable_on_pmode_exit = kbdev->csf.coresight.enable_on_pmode_exit;
#endif /* CONFIG_MALI_CORESIGHT */
	kbdev->pm.backend.backup_hist_in_reset = kbdev->pm.backend.in_reset;
	kbdev->pm.backend.backup_hist_reset_done = kbdev->pm.backend.reset_done;
	kbdev->pm.backend.backup_hist_is_gpu_powered = kbase_io_is_gpu_powered(kbdev);
	kbdev->pm.backend.backup_hist_gpu_ready = kbdev->pm.backend.gpu_ready;
	kbdev->pm.backend.backup_hist_mcu_state = kbdev->pm.backend.mcu_state;
	kbdev->pm.backend.backup_hist_l2_state = kbdev->pm.backend.l2_state;
	kbdev->pm.backend.backup_hist_mcu_desired = kbdev->pm.backend.mcu_desired;
	kbdev->pm.backend.backup_hist_l2_desired = kbdev->pm.backend.l2_desired;
	kbdev->pm.backend.backup_hist_l2_always_on = kbdev->pm.backend.l2_always_on;
	kbdev->pm.backend.backup_hist_l2_force_off_after_mcu_halt = kbdev->pm.backend.l2_force_off_after_mcu_halt;
	kbdev->pm.backend.backup_hist_policy_change_clamp_state_to_off = kbdev->pm.backend.policy_change_clamp_state_to_off;
	kbdev->pm.backend.backup_hist_gpu_wakeup_override = kbdev->pm.backend.gpu_wakeup_override;
	kbdev->pm.backend.backup_hist_runtime_suspend_abort_reason = kbdev->pm.backend.runtime_suspend_abort_reason;
	kbdev->pm.backend.backup_hist_hwcnt_desired = kbdev->pm.backend.hwcnt_desired;
	kbdev->pm.backend.backup_hist_hwcnt_disabled = kbdev->pm.backend.hwcnt_disabled;
	kbdev->pm.backend.backup_hist_poweroff_wait_in_progress = kbdev->pm.backend.poweroff_wait_in_progress;
	kbdev->pm.backend.backup_hist_invoke_poweroff_wait_wq_when_l2_off = kbdev->pm.backend.invoke_poweroff_wait_wq_when_l2_off;
	kbdev->pm.backend.backup_hist_poweron_required = kbdev->pm.backend.poweron_required;
	kbdev->pm.backup_hist_suspending = kbase_pm_is_suspending(kbdev);
	kbdev->pm.backend.backup_hist_csf_pm_sched_flags = kbdev->pm.backend.csf_pm_sched_flags;
	kbdev->backup_hist_mmu_page_migrate_in_progress = kbdev->mmu_page_migrate_in_progress;
	kbdev->backup_hist_faults_pending = kbdev->faults_pending;
	lockdep_off();
	kbdev->pm.backend.backup_hist_is_mcu_desired = kbase_pm_is_mcu_desired(kbdev);
	kbdev->pm.backend.backup_hist_is_l2_desired = kbase_pm_is_l2_desired(kbdev);
	lockdep_on();
	kbdev->pm.backend.backup_hist_has_host_pwr_iface = kbdev->pm.backend.has_host_pwr_iface;
	kbdev->pm.backend.backup_hist_pwr_cntl_delegated = kbdev->pm.backend.pwr_cntl_delegated;
	kbdev->backup_hist_cache_clean_in_progress = kbdev->cache_clean_in_progress;
#endif /* CONFIG_MALI_CSF_SUPPORT */
}
#endif /* CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG */

extern bool corestack_driver_control;
void mtk_debug_dump_pm_status(struct kbase_device *kbdev)
{
#if IS_ENABLED(CONFIG_MALI_CSF_SUPPORT)
	pm_status_print(kbdev,
		"[CSF] firmware_booted_once:%d firmware_inited=%d firmware_reloaded=%d firmware_reload_needed=%d interrupt_received=%d\n",
			 kbdev->csf.firmware_booted_once,
			 kbdev->csf.firmware_inited,
			 kbdev->csf.firmware_reloaded,
			 kbdev->csf.firmware_reload_needed,
			 kbdev->csf.interrupt_received);
#if IS_ENABLED(CONFIG_MALI_CORESIGHT)
	pm_status_print(kbdev,
		"[CSF] firmware_hctl_core_pwr=%d glb_init_request_pending=%d disable_on_pmode_enter=%d enable_on_pmode_exit=%d\n",
			 kbdev->csf.firmware_hctl_core_pwr,
			 kbdev->csf.glb_init_request_pending,
			 kbdev->csf.coresight.disable_on_pmode_enter,
			 kbdev->csf.coresight.enable_on_pmode_exit);
#else
	pm_status_print(kbdev,
		"[CSF] firmware_hctl_core_pwr=%d glb_init_request_pending=%d\n",
			 kbdev->csf.firmware_hctl_core_pwr,
			 kbdev->csf.glb_init_request_pending);
#endif
	pm_status_print(kbdev,
		"[PM] in_reset=%d reset_done=%d gpu_powered=%d gpu_ready=%d mcu_state=%s l2_state=%s mcu_desired=%d l2_desired=%d l2_always_on=%d\n",
			 kbdev->pm.backend.in_reset,
			 kbdev->pm.backend.reset_done,
			 kbase_io_is_gpu_powered(kbdev),
			 kbdev->pm.backend.gpu_ready,
			 mtk_debug_mcu_state_to_string(kbdev->pm.backend.mcu_state),
			 mtk_debug_l2_core_state_to_string(kbdev->pm.backend.l2_state),
			 kbdev->pm.backend.mcu_desired,
			 kbdev->pm.backend.l2_desired,
			 kbdev->pm.backend.l2_always_on);
	pm_status_print(kbdev,
		"[PM] l2_force_off_after_mcu_halt=%d policy_change_clamp_state_to_off=%d gpu_wakeup_override=%d runtime_suspend_abort_reason=%d\n",
			 kbdev->pm.backend.l2_force_off_after_mcu_halt,
			 kbdev->pm.backend.policy_change_clamp_state_to_off,
			 kbdev->pm.backend.gpu_wakeup_override,
			 kbdev->pm.backend.runtime_suspend_abort_reason);
	pm_status_print(kbdev,
		"[PM] hwcnt_desired=%d hwcnt_disabled=%d poweroff_wait_in_progress=%d invoke_poweroff_wait_wq_when_l2_off=%d poweron_required=%d\n",
			 kbdev->pm.backend.hwcnt_desired,
			 kbdev->pm.backend.hwcnt_disabled,
			 kbdev->pm.backend.poweroff_wait_in_progress,
			 kbdev->pm.backend.invoke_poweroff_wait_wq_when_l2_off,
			 kbdev->pm.backend.poweron_required);
	pm_status_print(kbdev,
		"[PM] pm.suspending=%d pm_sched_flags=%d mmu_page_migrate_in_progress=%d faults_pending=%d corestack_driver_control=%d\n",
			 kbase_pm_is_suspending(kbdev),
			 kbdev->pm.backend.csf_pm_sched_flags,
			 kbdev->mmu_page_migrate_in_progress,
			 atomic_read(&kbdev->faults_pending),
			 corestack_driver_control);
	pm_status_print(kbdev,
		"[PM] kbase_pm_is_mcu_desired=%d kbase_pm_is_l2_desired=%d has_host_pwr_iface=%d pwr_cntl_delegated=%d cache_clean_in_progress=%d\n",
			 kbase_pm_is_mcu_desired(kbdev),
			 kbase_pm_is_l2_desired(kbdev),
			 kbdev->pm.backend.has_host_pwr_iface,
			 kbdev->pm.backend.pwr_cntl_delegated,
			 kbdev->cache_clean_in_progress);
#else /* CONFIG_MALI_CSF_SUPPORT */
	pm_status_print(kbdev,
		"[PM] in_reset=%d reset_done=%d gpu_powered=%d gpu_ready=%d shaders_state=%s l2_state=%s shaders_desired=%d l2_desired=%d l2_always_on=%d",
			 kbdev->pm.backend.in_reset,
			 kbdev->pm.backend.reset_done,
			 kbase_io_is_gpu_powered(kbdev),
			 kbdev->pm.backend.gpu_ready,
			 mtk_debug_core_state_to_string(kbdev->pm.backend.shaders_state),
			 mtk_debug_l2_core_state_to_string(kbdev->pm.backend.l2_state),
			 kbdev->pm.backend.shaders_desired,
			 kbdev->pm.backend.l2_desired,
			 kbdev->pm.backend.l2_always_on);
	pm_status_print(kbdev,
		"[PM] hwcnt_desired=%d hwcnt_disabled=%d poweroff_wait_in_progress=%d invoke_poweroff_wait_wq_when_l2_off=%d poweron_required=%d",
			 kbdev->pm.backend.hwcnt_desired,
			 kbdev->pm.backend.hwcnt_disabled,
			 kbdev->pm.backend.poweroff_wait_in_progress,
			 kbdev->pm.backend.invoke_poweroff_wait_wq_when_l2_off,
			 kbdev->pm.backend.poweron_required);
#endif /* CONFIG_MALI_CSF_SUPPORT */
}

#if IS_ENABLED(CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG)
#define MAX_STATES_NUM 16
extern u8 mcu_state_array[MAX_STATES_NUM];
extern u8 l2_state_array[MAX_STATES_NUM];
extern int mcu_history_idx;
extern int l2_history_idx;
extern unsigned int mcu_change_count;
extern unsigned int l2_change_count;
#endif /* CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG */

void mtk_debug_pm_mcu_l2_status(struct kbase_device *kbdev)
{
#if IS_ENABLED(CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG)
	u8 tmp_state_array[MAX_STATES_NUM];
	int tmp_idx = 0 ;
	int i = 0 ;
#endif /* CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG */
#if IS_ENABLED(CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG)
			tmp_idx = mcu_history_idx % MAX_STATES_NUM; // Ensure tmp_idx is within bounds
			for (i = 0; i < MAX_STATES_NUM; i++) {
				tmp_state_array[i] = mcu_state_array[tmp_idx];
				tmp_idx = (tmp_idx + 1) % MAX_STATES_NUM; // Wrap around to 0 when reaching MAX_STATES_NUM
			}
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
			mtk_logbuffer_type_print(kbdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION,
				"mcu state back trace %hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu (%u)\n",
				tmp_state_array[0], tmp_state_array[1], tmp_state_array[2], tmp_state_array[3],
				tmp_state_array[4], tmp_state_array[5], tmp_state_array[6], tmp_state_array[7],
				tmp_state_array[8], tmp_state_array[9], tmp_state_array[10], tmp_state_array[11],
				tmp_state_array[12], tmp_state_array[13], tmp_state_array[14], tmp_state_array[15],
				mcu_change_count);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
			dev_info(kbdev->dev, "mcu state back trace %hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu (%u)\n",
				tmp_state_array[0], tmp_state_array[1], tmp_state_array[2], tmp_state_array[3],
				tmp_state_array[4], tmp_state_array[5], tmp_state_array[6], tmp_state_array[7],
				tmp_state_array[8], tmp_state_array[9], tmp_state_array[10], tmp_state_array[11],
				tmp_state_array[12], tmp_state_array[13], tmp_state_array[14], tmp_state_array[15],
				mcu_change_count);

			tmp_idx = l2_history_idx % MAX_STATES_NUM;  // Ensure tmp_idx is within bounds
			for (i = 0; i < MAX_STATES_NUM; i++) {
				tmp_state_array[i] = l2_state_array[tmp_idx];
				tmp_idx = (tmp_idx + 1) % MAX_STATES_NUM;  // Increment and wrap around
			}
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
			mtk_logbuffer_type_print(kbdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION,
				"l2 state back trace %hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu (%u)\n",
				tmp_state_array[0], tmp_state_array[1], tmp_state_array[2], tmp_state_array[3],
				tmp_state_array[4], tmp_state_array[5], tmp_state_array[6], tmp_state_array[7],
				tmp_state_array[8], tmp_state_array[9], tmp_state_array[10], tmp_state_array[11],
				tmp_state_array[12], tmp_state_array[13], tmp_state_array[14], tmp_state_array[15],
				l2_change_count);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
			dev_info(kbdev->dev, "l2 state back trace %hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu->%hhu (%u)\n",
				tmp_state_array[0], tmp_state_array[1], tmp_state_array[2], tmp_state_array[3],
				tmp_state_array[4], tmp_state_array[5], tmp_state_array[6], tmp_state_array[7],
				tmp_state_array[8], tmp_state_array[9], tmp_state_array[10], tmp_state_array[11],
				tmp_state_array[12], tmp_state_array[13], tmp_state_array[14], tmp_state_array[15],
				l2_change_count);
#endif /* CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG */

}
