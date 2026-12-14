// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2022 MediaTek Inc.
 */
#include "panthor_device.h"
#include <platform/mtk_platform_common.h>

/**
 * mtk_am_fw_global_status() - Dump AM firmware global interface status.
 * @ptdev: Panthor device used to access the firmware global interface.
 * @args:  Optional debug args carrying caller name (and other metadata).
 *         May be NULL; in that case the caller string falls back to
 *         "unknown". The caller name is taken from @args->caller only
 *         when @args->flags has MTK_DBG_ARG_FLAG_CALLER set.
 *
 * This helper is used when a power-state transition times out so the current
 * firmware request/acknowledge state can be logged for debugging.
 */
void mtk_am_fw_global_status(struct panthor_device *ptdev,
			     const struct mtk_common_debug_args *args);
