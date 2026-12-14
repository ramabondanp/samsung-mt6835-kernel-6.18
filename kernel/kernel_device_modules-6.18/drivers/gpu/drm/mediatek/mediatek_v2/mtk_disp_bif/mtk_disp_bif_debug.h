/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __MTK_DISP_BIF_DEBUG_H__
#define __MTK_DISP_BIF_DEBUG_H__

/* Forward declarations */
struct mtk_drm_crtc;

/**
 * enum BIF_DEBUG_OPT - BIF debug options
 * @BIF_DEBUG_SLB: SLBC request/release control
 * @BIF_DEBUG_SODI_KEEP: Keep SODI resources for debugging
 * @BIF_DEBUG_RACING_FORCE: Force racing mode
 * @BIF_DEBUG_OPT_NUM: Number of debug options
 */
enum BIF_DEBUG_OPT {
	BIF_DEBUG_SLB = 0,
	BIF_DEBUG_SLC,
	BIF_DEBUG_SODI_KEEP,
	BIF_DEBUG_RACING_FORCE,
	BIF_DEBUG_OPT_NUM
};

/**
 * struct mtk_crtc_bif_debug - BIF debug option descriptor
 * @opt: Debug option enum
 * @val: Default value
 * @desc: Option description string
 */
struct mtk_crtc_bif_debug {
	enum BIF_DEBUG_OPT opt;
	unsigned int val;
	const char *desc;
};

/* Global debug variables shared between modules */

/**
 * bif_debug_info - Array of BIF debug option descriptors
 *
 * Defines available debug options with their default values and descriptions.
 * Used for debugfs interface and option name to enum conversion.
 */
extern struct mtk_crtc_bif_debug bif_debug_info[BIF_DEBUG_OPT_NUM];

/**
 * get_bif_sodi_keep - Get current SODI keep state
 *
 * Returns current value of bif_sodi_keep flag for SODI resource management.
 *
 * Return: Current bif_sodi_keep value (0=normal, 1=keep resources)
 */
int get_bif_sodi_keep(void);

/**
 * mtk_crtc_bif_debug_set_opt_by_name - Set BIF debug option by name
 * @mtk_crtc: MTK CRTC instance
 * @name: Debug option name (e.g., "BIF_DEBUG_SLB", "BIF_DEBUG_SODI_KEEP")
 * @value: Value to set for the debug option
 *
 * Configures BIF debug options via debugfs interface.
 *
 * Return: 0 on success, negative error code if option name not found
 */
int mtk_crtc_bif_debug_set_opt_by_name(struct mtk_drm_crtc *mtk_crtc,
					const char *name, int value);
#endif /* __MTK_DISP_BIF_DEBUG_H__ */
