// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#ifndef __MTK_PLATFORM_DEBUG_ITER_CSHW_DUMP_H__
#define __MTK_PLATFORM_DEBUG_ITER_CSHW_DUMP_H__

#include <platform/mtk_platform_common.h>

void mtk_debug_csf_dump_iter_hwif_locked(struct panthor_device *ptdev,
					 const struct mtk_common_debug_args *args);
int mtk_debug_cshw_ctrl_dump_debugfs_init(struct drm_minor *minor);

#endif /* __MTK_PLATFORM_DEBUG_ITER_CSHW_DUMP_H__ */