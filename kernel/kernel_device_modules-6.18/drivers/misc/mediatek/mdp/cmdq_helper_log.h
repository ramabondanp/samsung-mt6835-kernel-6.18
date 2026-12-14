/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2015 MediaTek Inc.
 */

#ifndef __CMDQ_HELPER_LOG_H__
#define __CMDQ_HELPER_LOG_H__

/* Do not expose cmdq_helper_log.h in public headers, since it introduces dependencies on mme headers.
 * For example, if cmdq_virtual.h includes cmdq_helper_log.h, any module (e.g., XXX.ko) that includes
 * cmdq_virtual.h will be forced to add mme headers to its Makefile, even if it does not use cmdq_helper_log.
 */
#ifndef __INCLUDE_CMDQ_HELPER_LOG_H_FROM_C_FILE__
#error "cmdq_helper_log.h should only be included from .c file"
#endif

#if IS_ENABLED(CONFIG_MTK_MME_SUPPORT)
#include "mmevent_function.h"
#endif

#if IS_ENABLED(CONFIG_MTK_CMDQ_DEBUG) && IS_ENABLED(CONFIG_MTK_MME_SUPPORT)
#define CMDQ_MME_MSG(fmt, args...) MME_INFO(MME_MODULE_MMSYS, MME_BUFFER_INDEX_0, fmt, ##args)
#else
#define CMDQ_MME_MSG(fmt, args...)
#endif

#endif
