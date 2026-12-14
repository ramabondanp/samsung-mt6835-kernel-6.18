/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __MTK_PLATFORM_DEBUG_UPF_DFD_DUMP_H__
#define __MTK_PLATFORM_DEBUG_UPF_DFD_DUMP_H__

bool mtk_debug_upf_dfd_dump_enable(void);
int mtk_debug_upf_dfd_dump_debugfs_init(struct drm_minor *minor);
int mtk_debug_upf_dfd_dump_init(void);

#endif /* __MTK_PLATFORM_DEBUG_UPF_DFD_DUMP_H__ */
