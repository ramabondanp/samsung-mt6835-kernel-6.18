// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#define THIS_FILE_PHASE_OUT_MTKFB
#define __INCLUDE_MTK_LOG_H_FROM_C_FILE__
#include "mtk_log.h"
#undef __INCLUDE_MTK_LOG_H_FROM_C_FILE__

#include <linux/string.h>
#include "mtk_disp_bif.h"
#include "mtk_disp_bif_debug.h"
#include "mtk_disp_bif_slbc.h"

/* BIF debug option definitions */
struct mtk_crtc_bif_debug bif_debug_info[BIF_DEBUG_OPT_NUM] = {
	{BIF_DEBUG_SLB, 0, "BIF_DEBUG_SLB"},
	{BIF_DEBUG_SLC, 0, "BIF_DEBUG_SLC"},
	{BIF_DEBUG_SODI_KEEP, 0, "BIF_DEBUG_SODI_KEEP"},
	{BIF_DEBUG_RACING_FORCE, 1, "BIF_DEBUG_RACING_FORCE"},
};

/* Keep BIF resources (for debugging): bif_sodi_keep
 * 0: Normal mode, release resources when leave idle
 * 1: Keep resources (APSRC/DDREN/SLBC) for debugging
 */
int bif_sodi_keep;
int get_bif_sodi_keep(void)
{
	return bif_sodi_keep;
}
/**
 * mtk_bif_debug - Execute BIF debug command
 * @mtk_crtc: MTK CRTC instance
 * @bif_debug_opt: Debug option to execute
 * @value: Value for the debug operation
 */
static void mtk_bif_debug(struct mtk_drm_crtc *mtk_crtc,
			  enum BIF_DEBUG_OPT bif_debug_opt, int value)
{
	switch (bif_debug_opt) {
	case BIF_DEBUG_SLB:
		DDPMSG("%s, BIF_DEBUG_SLB value %x\n", __func__, value);
		if (value == SLBC_RELEASE)
			mtk_bif_slbc_request(mtk_crtc, SLBC_RELEASE, __LINE__);
		else if (value == SLBC_REQUEST)
			mtk_bif_slbc_request(mtk_crtc, SLBC_REQUEST, __LINE__);
		else
			DDPMSG("%s, BIF_DEBUG_SLB Ignor value %x\n", __func__, value);
		break;
	case BIF_DEBUG_SLC:
		DDPMSG("%s, BIF_DEBUG_SLC value %x\n", __func__, value);
		switch(value) {
		case SLC_REQUEST:
			break;
		case SLC_VALID:
			break;
		case SLC_INVALID:
			break;
		case SLC_RELEASE:
			break;
		default:
			break;
		}
		break;
	case BIF_DEBUG_SODI_KEEP:
		DDPMSG("%s, BIF_DEBUG_SODI_KEEP\n", __func__);
		mtk_bif_apsrc_ddren_control(mtk_crtc, NULL, true);
		bif_sodi_keep = value;
		DDPMSG("bif_keep = %d\n", bif_sodi_keep);
		break;
	case BIF_DEBUG_RACING_FORCE:
		DDPMSG("%s, BIF_DEBUG_RACING_FORCE\n", __func__);
		break;
	default:
		DDPMSG("%s, debug not support\n", __func__);
		break;
	}
}

/**
 * mtk_crtc_bif_debug_opt_spy - Get debug option description
 * @bif_debug_opt: Debug option array
 * @option: Option enum to query
 *
 * Return: Description string for the option
 */
static const char *mtk_crtc_bif_debug_opt_spy(struct mtk_crtc_bif_debug *bif_debug_opt,
					      enum BIF_DEBUG_OPT option)
{
	if (unlikely(option >= BIF_DEBUG_OPT_NUM))
		return "unknown option!!";
	return bif_debug_info[option].desc;
}

/**
 * mtk_crtc_bif_debug_name_to_opt - Convert debug option name to enum
 * @bif_debug_opt: Debug option array
 * @name: Option name string
 *
 * Return: Debug option enum, or BIF_DEBUG_OPT_NUM if not found
 */
static enum BIF_DEBUG_OPT mtk_crtc_bif_debug_name_to_opt(struct mtk_crtc_bif_debug *bif_debug_opt,
							  const char *name)
{
	int i;

	for (i = 0; i < BIF_DEBUG_OPT_NUM; i++) {
		const char *opt_name = mtk_crtc_bif_debug_opt_spy(bif_debug_info, i);

		if (strcmp(name, opt_name) == 0)
			return i;
	}
	DDPBIF("%s: unknown name: %s\n", __func__, name);

	return BIF_DEBUG_OPT_NUM;
}

int mtk_crtc_bif_debug_set_opt_by_name(struct mtk_drm_crtc *mtk_crtc,
					const char *name, int value)
{
	enum BIF_DEBUG_OPT opt;

	DDPMSG("%s: %s value %d\n", __func__, name, value);

	opt = mtk_crtc_bif_debug_name_to_opt(bif_debug_info, name);

	DDPMSG("%s: opt %d value %d\n", __func__, opt, value);
	if (opt >= BIF_DEBUG_OPT_NUM)
		return -1;

	mtk_bif_debug(mtk_crtc, opt, value);
	return 0;
}
