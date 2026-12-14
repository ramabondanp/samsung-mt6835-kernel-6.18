/* SPDX-License-Identifier: GPL-2.0 */
/* Copyright (c) 2023 MediaTek Inc. */

#ifndef __MTK_CAM_SENINF_SENTEST_CTRL_H__
#define __MTK_CAM_SENINF_SENTEST_CTRL_H__

#include "mtk_cam-seninf.h"
#include "mtk_cam-seninf-tsrec.h"
#include "mtk_cam-seninf_control-66.h"

/******************************************************************************/
// seninf sentest call back ctrl --- function
/******************************************************************************/

int seninf_sentest_get_debug_reg_result(struct seninf_ctx *ctx, void *arg);

int seninf_sentest_watchingdog_en(struct mtk_cam_sentest_watchdog *wd, bool en);

int seninf_sentest_watchdog_init(struct mtk_cam_sentest_watchdog *wd);

int seninf_sentest_flag_init(struct seninf_ctx *ctx);

int seninf_sentest_probe_init(struct seninf_ctx *ctx);

int seninf_sentest_uninit(struct seninf_ctx *ctx);

int notify_sentest_irq(struct seninf_ctx *ctx,
			const struct mtk_cam_seninf_tsrec_irq_notify_info *p_info);

int seninf_sentest_get_csi_mipi_measure_result(struct seninf_ctx *ctx,
			struct mtk_cam_seninf_meter_info *info);

int seninf_sentest_set_tsrec_manual_vc_config(struct seninf_ctx *ctx, struct seninf_vc *vc);

int seninf_sentest_set_csi_chk_ctrl(struct seninf_ctx *ctx);

int seninf_sentest_senmon_config(struct seninf_ctx *ctx);

#ifdef SENTEST_DVT_SUPPORT

int seninf_sentest_dvt_set_reg(struct seninf_ctx *ctx, enum SENINF_SENTEST_DVT_TESTCASE_ID *dvt_case);

int seninf_sentest_read_csi_port_from_file(const char *path);

#endif

extern int seninf_dfs_set(struct seninf_ctx *ctx, unsigned long freq);

extern int s_sentest_max_isp_clk_clk_en_for_set_ctrl(struct seninf_ctx *ctx, u32 en);

#endif
