/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __MTK_PLATFORM_DEBUG_UPF_DFD_DUMP_H__
#define __MTK_PLATFORM_DEBUG_UPF_DFD_DUMP_H__

bool mtk_debug_upf_dfd_dump_enable(void);
int mtk_debug_upf_dfd_dump_debugfs_init(struct kbase_device *kbdev);
int mtk_debug_upf_dfd_dump_init(void);

#endif /* __MTK_PLATFORM_DEBUG_UPF_DFD_DUMP_H__ */
