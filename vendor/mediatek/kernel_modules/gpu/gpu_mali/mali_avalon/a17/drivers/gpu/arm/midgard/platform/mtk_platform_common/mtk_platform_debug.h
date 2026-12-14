// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#ifndef __MTK_PLATFORM_DEBUG_H__
#define __MTK_PLATFORM_DEBUG_H__

#define KBASE_PLATFORM_TAG  "[KBASE/PLATFORM]"
#define KBASE_PLATFORM_LOGD(fmt, args...) \
	do { if (KBASE_PLATFORM_DEBUG_ENABLE) \
            {pr_info(KBASE_PLATFORM_TAG"[DEBUG]@%s: "fmt"\n", __func__, ##args);} \
        else \
            {pr_debug(KBASE_PLATFORM_TAG"[DEBUG]@%s: "fmt"\n", __func__, ##args);} \
        } while (0)
#define KBASE_PLATFORM_LOGE(fmt, args...) \
	pr_info(KBASE_PLATFORM_TAG"[ERROR]@%s: "fmt"\n", __func__, ##args)
#define KBASE_PLATFORM_LOGI(fmt, args...) \
	pr_info(KBASE_PLATFORM_TAG"[INFO]@%s: "fmt"\n", __func__, ##args)

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
/*
 * memory dump mode control for command stream buffers
 */
#define MTK_DEBUG_MEM_DUMP_DISABLE  0
#define MTK_DEBUG_MEM_DUMP_CS_BUFFER    0b001           /* dump command stream buffers */
#define MTK_DEBUG_MEM_DUMP_MASK     0b001
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
#include <platform/mtk_platform_common/mtk_platform_logbuffer.h>
#define mtk_log_critical_exception(kbdev, to_dev, fmt, args...) \
    do { \
        if (to_dev) \
            mtk_logbuffer_type_print(kbdev, MTK_LOGBUFFER_TYPE_DEFERRED, fmt "\n", ##args); \
        mtk_logbuffer_type_print(kbdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION, fmt "\n", ##args); \
    } while (0)
#define mtk_log_regular(kbdev, to_dev, fmt, args...) \
    do { \
        if (to_dev) \
            mtk_logbuffer_type_print(kbdev, MTK_LOGBUFFER_TYPE_DEFERRED, fmt "\n", ##args); \
        mtk_logbuffer_type_print(kbdev, MTK_LOGBUFFER_TYPE_REGULAR, fmt "\n", ##args); \
    } while (0)
#define mtk_log_exception(kbdev, to_dev, fmt, args...) \
    do { \
        if (to_dev) \
            mtk_logbuffer_type_print(kbdev, MTK_LOGBUFFER_TYPE_DEFERRED, fmt "\n", ##args); \
        mtk_logbuffer_type_print(kbdev, MTK_LOGBUFFER_TYPE_EXCEPTION, fmt "\n", ##args); \
    } while (0)
#else /* CONFIG_MALI_MTK_LOG_BUFFER */
#define mtk_log_critical_exception(kbdev, to_dev, fmt, args...) \
    do { \
        if (to_dev) \
            dev_info(kbdev->dev, fmt, ##args); \
    } while (0)
#define mtk_log_regular(kbdev, to_dev, fmt, args...) \
    do { \
        if (to_dev) \
            dev_info(kbdev->dev, fmt, ##args); \
    } while (0)
#define mtk_log_exception(kbdev, to_dev, fmt, args...) \
    do { \
        if (to_dev) \
            dev_info(kbdev->dev, fmt, ##args); \
    } while (0)

#endif /* CONFIG_MALI_MTK_LOG_BUFFER */

struct mtk_debug_cs_queue_data {
    struct list_head queue_list;
    struct kbase_context *kctx;
    int group_type;     /* 0: active groups, 1: groups */
    u8 handle;
};

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
int mtk_debug_csf_debugfs_init(struct kbase_device *kbdev);
int mtk_debug_csf_debugfs_dump_mode(void);
int mtk_debug_cshw_ctrl_dump_debugfs_init(struct kbase_device *kbdev);
void mtk_debug_csf_dump_groups_and_queues(struct kbase_device *kbdev, struct kbase_context *kctx);
void mtk_debug_csf_dump_iterator_hwif(struct kbase_device *kbdev);
void mtk_debug_csf_dump_iterator_hwif_locked(struct kbase_device *kbdev);
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_MMAP_LOGGING)
int mtk_debug_mmap_logging_debugfs_init(struct kbase_device *kbdev);
int mtk_debug_debugfs_mmap_logging_mode(void);
#endif /* CONFIG_MALI_MTK_MMAP_LOGGING */

/* Dump infra status */
void mtk_debug_dump_infra_status_init(void);
void mtk_debug_dump_infra_status_term(void);
void mtk_debug_dump_infra_status(struct kbase_device *kbdev);

/* Dump gic status */
void mtk_debug_dump_gic_status(struct kbase_device *kbdev);

/* Dump pm status */
#if IS_ENABLED(CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG)

#define MAX_RECORDS 512

typedef enum {
    PM_firmware_booted_once = 0,
    PM_firmware_inited,
    PM_firmware_reloaded,
    PM_firmware_reload_needed,
    PM_interrupt_received,
    PM_firmware_hctl_core_pwr,
    PM_glb_init_request_pending,
    PM_disable_on_pmode_enter,
    PM_enable_on_pmode_exit,
    PM_in_reset,
    PM_reset_done,
    PM_gpu_powered,
    PM_gpu_ready,
    PM_mcu_state,
    PM_l2_state,
    PM_l2_desired,
    PM_l2_always_on,
    PM_l2_force_off_after_mcu_halt,
    PM_mcu_desired,
    PM_policy_change_clamp_state_to_off,
    PM_gpu_wakeup_override,
    PM_runtime_suspend_abort_reason,
    PM_hwcnt_desired,
    PM_hwcnt_disabled,
    PM_poweroff_wait_in_progress,
    PM_invoke_poweroff_wait_wq_when_l2_off,
    PM_poweron_required,
    PM_suspending,
    PM_csf_pm_sched_flags,
    PM_mmu_page_migrate_in_progress,
    PM_faults_pending,
    PM_has_host_pwr_iface,
    PM_pwr_cntl_delegated,
    PM_cache_clean_in_progress,
    PM_WAIT_START,
    PM_POWER_TRANSITION_TIMEOUT,
    VAR_MAX
} var_name_t;

static const char *var_name_str[VAR_MAX] = {
    "firmware_booted_once",
    "firmware_inited",
    "firmware_reloaded",
    "firmware_reload_needed",
    "interrupt_received",
    "firmware_hctl_core_pwr",
    "glb_init_request_pending",
    "disable_on_pmode_enter",
    "enable_on_pmode_exit",
    "in_reset",
    "reset_done",
    "gpu_powered",
    "gpu_ready",
    "mcu_state",
    "PM_l2_state",
    "l2_desired",
    "l2_always_on",
    "l2_force_off_after_mcu_halt",
    "mcu_desired",
    "policy_change_clamp_state_to_off",
    "gpu_wakeup_override",
    "runtime_suspend_abort_reason",
    "hwcnt_desired",
    "hwcnt_disabled",
    "poweroff_wait_in_progress",
    "invoke_poweroff_wait_wq_when_l2_off",
    "poweron_required",
    "suspending",
    "csf_pm_sched_flags",
    "mmu_page_migrate_in_progress",
    "faults_pending",
    "has_host_pwr_iface",
    "pwr_cntl_delegated",
    "cache_clean_in_progress",
    "WAIT_START",
    "POWER_TRANSITION_TIMEOUT"
};
void mtk_debug_pm_add_record(var_name_t var, int value, int line);
void mtk_debug_print_records(struct kbase_device *kbdev);
void mtk_debug_dump_backup_history_pm_status(struct kbase_device *kbdev);
void mtk_debug_backup_history_pm_status(struct kbase_device *kbdev);
#endif /* CONFIG_MALI_MTK_POWER_TRANSITION_TIMEOUT_DEBUG */
void mtk_debug_dump_pm_status(struct kbase_device *kbdev);

/* Dump pm mcu l2 status */
void mtk_debug_pm_mcu_l2_status(struct kbase_device *kbdev);

/* Dump AS status */
void mtk_debug_dump_as_status(struct kbase_device *kbdev);
void mtk_debug_dump_as_status_nolock(struct kbase_device *kbdev);

/* Dump FW analysis */
#if IS_ENABLED(CONFIG_MALI_MTK_FW_ANALYSIS_DUMP)
int mtk_debug_dump_fw_analysis_debugfs_init(struct kbase_device *kbdev);
int mtk_debug_dump_fw_analysis_init(struct kbase_device *kbdev);
#endif /* CONFIG_MALI_MTK_FW_ANALYSIS_DUMP */

#endif /* __MTK_PLATFORM_DEBUG_H__ */
