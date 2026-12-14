/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __MTK_DISP_WLA_H__
#define __MTK_DISP_WLA_H__

enum DISP_WLA_MODE {
	WLA_SUBCOMM_MODE, /* a.k.a NORMAL mode (HW default) */
	WLA_SUBSYS_MODE,
	WLA_BIF_MODE,
	WLA_LEGACY_MODE,
};
struct mtk_disp_wla_data {
	enum DISP_WLA_MODE ddren_default_mode;
	unsigned int rg_cfg_default_val;
	unsigned int rg_timer_default_val;
	unsigned int rg_swctrl_default_val;
};

#endif
