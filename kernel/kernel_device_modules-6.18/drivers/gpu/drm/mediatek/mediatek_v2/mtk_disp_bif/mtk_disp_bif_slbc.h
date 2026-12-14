/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __MTK_DISP_BIF_SLBC_H__
#define __MTK_DISP_BIF_SLBC_H__

#include <linux/mutex.h>
#include <linux/atomic.h>
#include "slbc_ops.h"

/* Forward declarations */
struct mtk_drm_crtc;

/**
 * enum BIF_SLBC - BIF SLBC operation types
 * @SLBC_RELEASE: Normal release when leaving idle
 * @SLBC_REQUEST: Request SLBC buffer
 * @SLBC_FORCE_RELEASE: Force release regardless of state
 */
enum BIF_SLBC {
	SLBC_RELEASE = 0,
	SLBC_REQUEST = 1,
	SLBC_FORCE_RELEASE = 2,
};

/**
 * enum BIF_SLC_STATE - BIF SLBC state machine
 * @SLC_UNINT: Uninitialized state, SLBC not configured
 * @SLC_REQUEST: SLBC request in progress
 * @SLC_VALID: SLBC buffer allocated and valid for use
 * @SLC_INVALID: SLBC buffer invalidated, needs refresh
 * @SLC_RELEASE: SLBC buffer released, no longer available
 *
 * State transitions:
 *   SLC_UNINT -> SLC_REQUEST -> SLC_VALID -> SLC_INVALID -> SLC_RELEASE
 *                     ^                                          |
 *                     +------------------------------------------+
 */
enum BIF_SLC_STATE {
	SLC_UNINT = 0,
	SLC_REQUEST = 1,
	SLC_VALID = 2,
	SLC_INVALID = 3,
	SLC_RELEASE = 4,
};

/**
 * struct mtk_bif_slbc_ctx - BIF SLBC context with dedicated lock
 * @sram_data: SLBC data structure
 * @lock: Mutex to protect SLBC operations
 * @sram_en: SRAM enable status (atomic access for lockless reads)
 * @sram_pa: SRAM physical address
 * @sram_size: SRAM size
 */
struct mtk_bif_slbc_ctx {
	struct slbc_data sram_data;
	struct mutex lock;
	atomic_t sram_en;
	u64 sram_pa;
	u64 sram_size;
};

/* ------------ SLBC Resource Management  ------------ */

/**
 * mtk_bif_slbc_init - Initialize SLBC context for BIF
 * @mtk_crtc: MTK CRTC instance
 *
 * Return: 0 on success, negative error code on failure
 */
int mtk_bif_slbc_init(struct mtk_drm_crtc *mtk_crtc);

/**
 * mtk_bif_slbc_deinit - Clean up SLBC context for BIF
 * @mtk_crtc: MTK CRTC instance
 */
void mtk_bif_slbc_deinit(struct mtk_drm_crtc *mtk_crtc);

/**
 * mtk_bif_slbc_request - Request or release SLBC buffer
 * @mtk_crtc: MTK CRTC instance
 * @slbc: SLBC operation type (SLBC_REQUEST, SLBC_RELEASE, SLBC_FORCE_RELEASE)
 * @line: Caller line number for debug tracking
 *
 * Manages SLBC (System Level Buffer Cache) buffer allocation for BIF.
 * SLBC provides faster memory access for the buffered frame data.
 *
 * Return: true on success, false on failure
 */
bool mtk_bif_slbc_request(struct mtk_drm_crtc *mtk_crtc, enum BIF_SLBC slbc, int line);

#endif /* __MTK_DISP_BIF_SLBC_H__ */
