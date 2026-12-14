// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __MTK_PLATFORM_COMMON_H__
#define __MTK_PLATFORM_COMMON_H__

#include <linux/platform_device.h>
#include "panthor_device.h"

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_FS)
#include <drm/drm_file.h>
#include <linux/debugfs.h>
#endif /* CONFIG_MALI_MTK_DEBUG_FS */

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
enum mtk_common_debug_types {
	MTK_COMMON_DBG_DUMP_PM_STATUS,
	MTK_COMMON_DBG_DUMP_INFRA_STATUS,
	MTK_COMMON_DBG_CSF_DUMP_GROUPS_QUEUES,
	MTK_COMMON_DBG_CSF_DUMP_ITER_HWIF,
	MTK_COMMON_DBG_CSF_DUMP_ITER_HWIF_LOCKED,
	MTK_COMMON_DBG_TRIGGER_KERNEL_API,
	MTK_COMMON_DBG_TRIGGER_WARN_ON,
	MTK_COMMON_DBG_TRIGGER_BUG_ON,
	MTK_COMMON_DBG_DUMP_FULL_DB,
	MTK_COMMON_DBG_DUMP_DB_BY_SETTING,
	MTK_COMMON_DBG_DUMP_ENOP_METADATA,
	MTK_COMMON_DBG_DUMP_GIC_STATUS,
	MTK_COMMON_DBG_DUMP_AS_STATUS,
	MTK_COMMON_DBG_DUMP_AS_STATUS_NOLOCK,
#if IS_ENABLED(CONFIG_MALI_MTK_FW_CORE_DUMP)
	MTK_COMMON_DBG_DUMP_FW_CORE_DUMP,
#endif /* CONFIG_MALI_MTK_FW_CORE_DUMP */
#if IS_ENABLED(CONFIG_MALI_MTK_POI_KTRACE)
	MTK_COMMON_DBG_DUMP_POI_KTRACE,
#endif /* CONFIG_MALI_MTK_POI_KTRACE */
};

#define MTK_DBG_HOOK_NA                                        ((u64)0x0)
#define MTK_DBG_HOOK_CSFATAL                                   ((u64)0x1<<0)
#define MTK_DBG_HOOK_CSFATAL_FWINTERNAL                        ((u64)0x1<<1)
#define MTK_DBG_HOOK_CSFATAL_QUEUENOTBOUND                     ((u64)0x1<<2)
#define MTK_DBG_HOOK_CSFAULT                                   ((u64)0x1<<9)
#define MTK_DBG_HOOK_MMU_UNHANDLEDPAGEFAULT                    ((u64)0x1<<12)
#define MTK_DBG_HOOK_MMU_UNEXPECTEDPAGEFAULT                   ((u64)0x1<<13)
#define MTK_DBG_HOOK_MMU_BUSFAULT                              ((u64)0x1<<14)
#define MTK_DBG_HOOK_FENCE_EXTERNAL_TIMEOUT                    ((u64)0x1<<16)
#define MTK_DBG_HOOK_FENCE_EXTERNAL_KCPU_TIMEOUT               ((u64)0x1<<17)
#define MTK_DBG_HOOK_FENCE_INTERNAL_TIMEOUT                    ((u64)0x1<<18)
#define MTK_DBG_HOOK_RESET                                     ((u64)0x1<<24)
#define MTK_DBG_HOOK_RESET_FAIL                                ((u64)0x1<<25)
#define MTK_DBG_HOOK_BITSTUCK_FAIL                             ((u64)0x1<<32)
#define MTK_DBG_HOOK_GLOBALREQUEST_TIMEOUT                     ((u64)0x1<<33)
#define MTK_DBG_HOOK_MCUPOWERON_FAIL                           ((u64)0x1<<34)
#define MTK_DBG_HOOK_FWRELOAD_FAIL                             ((u64)0x1<<35)
#define MTK_DBG_HOOK_CSG_TIMEOUT                               ((u64)0x1<<36)
#define MTK_DBG_HOOK_PM_TIMEOUT                                ((u64)0x1<<37)
#define MTK_DBG_HOOK_PM_RESET_FAIL                             ((u64)0x1<<38)
#define MTK_DBG_HOOK_FWBOOT_TIMEOUT                            ((u64)0x1<<39)
#define MTK_DBG_HOOK_MALI_FENCE_SIGNAL_TIMEOUT                 ((u64)0x1<<40)
#define MTK_DBG_HOOK_ITER_PROGRESS_TIMER_TIMEOUT               ((u64)0x1<<41)
// bit 56~63 to control dump in common dump flow
#define MTK_DBG_COMMON_DUMP_SKIP_ETB                           ((u64)0x1<<60)
#define MTK_DBG_COMMON_DUMP_SKIP_FWLOG                         ((u64)0x1<<61)
#define MTK_DBG_COMMON_DUMP_SKIP_COREDUMP                      ((u64)0x1<<62)
#define MTK_DBG_COMMON_DUMP_ENABLE_GROUPS_QUEUES               ((u64)0x1<<63)
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP */


struct panthor_device *mtk_common_get_ptdev(void);

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
/*
 * Bit flags used in struct mtk_common_debug_args::flags to indicate
 * which optional fields are valid. When adding a new field in the future,
 * please add a corresponding MTK_DBG_ARG_FLAG_* bit here and add the
 * matching field inside the struct.
 */
#define MTK_DBG_ARG_FLAG_CALLER     ((u32)0x1 << 0)  /* @caller is valid */
#define MTK_DBG_ARG_FLAG_FST_SEQ    ((u32)0x1 << 1)  /* @fst_seq is valid */

/**
 * struct mtk_common_debug_args - Extra arguments for mtk_common_debug().
 *
 * Used to carry additional information that the caller wants to annotate
 * in the dump (e.g. the sequence number of a fence signal timeout, or the
 * caller name), so multiple dumps can be correlated and segmented in the
 * log. More fields can be appended here in the future without changing
 * the API signature:
 *   1) Add a new MTK_DBG_ARG_FLAG_* bit above
 *   2) Add the corresponding field inside this struct
 *   3) On the caller side, set flags |= MTK_DBG_ARG_FLAG_XXX and fill in
 *      the field
 *
 * @flags:   Bit flags (MTK_DBG_ARG_FLAG_*) indicating which of the
 *           following fields are valid.
 * @caller:  Caller name (typically __func__). Valid only when @flags
 *           contains MTK_DBG_ARG_FLAG_CALLER.
 * @fst_seq: Sequence number of the fence signal timeout. Valid only when
 *           @flags contains MTK_DBG_ARG_FLAG_FST_SEQ.
 */
struct mtk_common_debug_args {
	u32 flags;
	const char *caller;
	u32 fst_seq;
};

void mtk_common_debug(enum mtk_common_debug_types type, u64 hook_point,
		      const struct mtk_common_debug_args *args);
int mtk_common_gpufreq_bringup(void);
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_FS)
void mtk_common_debugfs_init(struct drm_minor *minor);
#endif /* CONFIG_MALI_MTK_DEBUG_FS */

#if IS_ENABLED(CONFIG_MALI_MTK_SYSFS)
void mtk_common_sysfs_init(struct panthor_device *ptdev);
void mtk_common_sysfs_term(struct panthor_device *ptdev);
#endif /* CONFIG_MALI_MTK_SYSFS */

int panthor_mtk_common_init(struct panthor_device *ptdev);
void panthor_mtk_common_unplug(struct panthor_device *ptdev);

#if IS_ENABLED(CONFIG_MALI_MTK_UPF_DFD_DUMP)
bool mtk_common_debug_upf_dfd_dump_enable(void);
#endif /* CONFIG_MALI_MTK_UPF_DFD_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
int mtk_common_extra_fence_debug_mode(void);
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

#endif /* __MTK_PLATFORM_COMMON_H__ */
