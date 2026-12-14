// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#ifndef __MTK_PLATFORM_DEBUG_ASFLP_H__
#define __MTK_PLATFORM_DEBUG_ASFLP_H__

#define MTK_ASFLP_INFO_NONE           ((u32)0x0)
#define MTK_ASFLP_INFO_BITS           ((u32)0x4)
#define MTK_ASFLP_INFO_MASK           ((u32)0xF)
#define MTK_ASFLP_INFO_SAO_BIT        ((u32)0x1<<0)
#define MTK_ASFLP_INFO_AS_BIT         ((u32)0x1<<1)
#define MTK_ASFLP_INFO_SMALL_PAGE_BIT ((u32)0x1<<2)
#define MTK_ASFLP_INFO_LARGE_PAGE_BIT ((u32)0x1<<3)

#define MTK_ASFLP_INIT_TIMEOUT_MSEC 1000

bool mtk_asflp_enable(void); // Is ASFLP enabled?
bool mtk_asflp_sao(void); // Does ASFLP check SAO?
bool mtk_asflp_debug(void); // Is ASFLP debug enabled?
bool mtk_asflp_as(void); // Does ASFLP check AS?
u32 mtk_asflp_timeout_msec(void); // Get ASFLP alloc_pages timeout in milliseconds

int mtk_debug_asflp_procfs_init(struct kbase_device *kbdev, struct proc_dir_entry *parent);
int mtk_debug_asflp_procfs_term(struct kbase_device *kbdev, struct proc_dir_entry *parent);
int mtk_debug_asflp_init(struct kbase_device *kbdev);
int mtk_debug_asflp_enable_debugfs_init(struct kbase_device *kbdev);

#endif /* __MTK_PLATFORM_DEBUG_ASFLP_H__ */
