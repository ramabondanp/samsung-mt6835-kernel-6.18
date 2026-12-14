/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2018 MediaTek Inc.
 *
 * Author: Christopher Chen <christopher.chen@mediatek.com>
 *
 */

#ifndef _MTK_IMGSYS_PLAT_H_
#define _MTK_IMGSYS_PLAT_H_

#include <linux/clk.h>

struct clk_bulk_data imgsys_isp66_clks_mt6995[] = {
	{  // img_confg_h_cg_vcore_e1a_clk IMG_HV_IMG_CONFG_H_VCORE_MAIN_CAM_P2
		.id = "IMG_HV_IMG_CONFG_H_VCORE_MAIN",
	},
	{  // img_main_h_cg_clk IMG_MAIN_H_LARB9_CAM_P2
		.id = "IMG_MAIN_H_LARB9",
	},
	{  // img_mae_h_cg_clk IMG_MAE_H_LARB12_CAM_P2
		.id = "IMG_MAE_H_LARB12",
	},
	{  // dip_top_h_cg_clk DIP_TOP_H_DIP_CGPDN_0_CAM_P2
		.id = "DIP_TOP_H_DIP_CGPDN_0",
	},
	{  // dip_cine_h_cg_clk DIP_CINE_H_DIP_CINE_CGPDN_0_CAM_P2
		.id = "DIP_CINE_H_DIP_CINE_CGPDN_0",
	},
	{  // traw_main_h_cg_clk TRAW_MAIN_H_LARB28_CAM_P2
		.id = "TRAW_MAIN_H_LARB28",
	},
	{  // traw_cap_h_cg_clk TRAW_CAP_H_TRAW_CAP_CAM_P2
		.id = "TRAW_CAP_H_TRAW_CAP",
	},
	{  // wpe_eis_h_cg_clk WPE_EIS_H_LARB_U0_CAM_P2
		.id = "WPE_EIS_H_LARB_U0",
	},
	{  // wpe_lite_h_cg_clk WPE_LITE_H_LARB_U0_CAM_P2
		.id = "WPE_LITE_H_LARB_U0",
	},
	{  // wpe_tnr_h_cg_clk WPE_TNR_H_LARB_U0_CAM_P2
		.id = "WPE_TNR_H_LARB_U0",
	},
	{  // img_confg_cg_vcore_e1a_clk IMG_V_IMG_CONFG_VCORE_SUB0_CAM_P2
		.id = "IMG_V_IMG_CONFG_VCORE_SUB0",
	},
	{  // img_confg_cg_vcore_e1a_clk IMG_V_IMG_CONFG_VCORE_SUB1_CAM_P2
		.id = "IMG_V_IMG_CONFG_VCORE_SUB1",
	},
	{  // img_confg_cg_vcore_e1a_clk IMG_V_IMG_CONFG_VCORE_SUB2_CAM_P2
		.id = "IMG_V_IMG_CONFG_VCORE_SUB2",
	},
	{  // img_confg_cg_vcore_e1a_clk IMG_V_IMG_CONFG_VCORE_IMG_26M_CAM_P2
		.id = "IMG_V_IMG_CONFG_VCORE_IMG_26M",
	},
	{  // img_main_cg_clk IMG_MAIN_ADLWR0_CAM_P2
		.id = "IMG_MAIN_ADLWR0",
	},
	{  // img_main_cg_clk IMG_MAIN_IPS_CAM_P2
		.id = "IMG_MAIN_IPS",
	},
	{  // img_main_cg_clk IMG_MAIN_ADLWR1_CAM_P2
		.id = "IMG_MAIN_ADLWR1",
	},
	{  // img_main_cg_clk IMG_MAIN_ROOTCQ_CAM_P2
		.id = "IMG_MAIN_ROOTCQ",
	},
	{  // img_main_cg_clk IMG_MAIN_BLS_CAM_P2
		.id = "IMG_MAIN_BLS",
	},
	{  // img_main_cg_clk IMG_MAIN_SDL0_CAM_P2
		.id = "IMG_MAIN_SDL0",
	},
	{  // img_main_cg_clk IMG_MAIN_SDL1_CAM_P2
		.id = "IMG_MAIN_SDL1",
	},
	{  // img_main_cg_clk IMG_MAIN_SDL2_CAM_P2
		.id = "IMG_MAIN_SDL2",
	},
	{  // img_main_cg_clk IMG_MAIN_SDL3_CAM_P2
		.id = "IMG_MAIN_SDL3",
	},
	{  // img_main_cg_clk IMG_MAIN_SUB_COMMON0_CAM_P2
		.id = "IMG_MAIN_SUB_COMMON0",
	},
	{  // img_main_cg_clk IMG_MAIN_SUB_COMMON1_CAM_P2
		.id = "IMG_MAIN_SUB_COMMON1",
	},
	{  // img_main_cg_clk IMG_MAIN_SUB_COMMON2_CAM_P2
		.id = "IMG_MAIN_SUB_COMMON2",
	},
	{  // img_main_cg_clk IMG_MAIN_SUB_COMMON3_CAM_P2
		.id = "IMG_MAIN_SUB_COMMON3",
	},
	{  // img_main_cg_clk IMG_MAIN_SUB_COMMON4_CAM_P2
		.id = "IMG_MAIN_SUB_COMMON4",
	},
	{  // img_main_cg_clk IMG_MAIN_SUB_COMMON5_CAM_P2
		.id = "IMG_MAIN_SUB_COMMON5",
	},
	{  // img_main_cg_clk IMG_MAIN_SUB_COMMON6_CAM_P2
		.id = "IMG_MAIN_SUB_COMMON6",
	},
	{  // img_main_cg_clk IMG_MAIN_GALS7_CAM_P2
		.id = "IMG_MAIN_GALS7",
	},
	{  // img_main_cg_clk IMG_MAIN_FAKE_ENG_CAM_P2
		.id = "IMG_MAIN_FAKE_ENG",
	},
	{  // img_main_cg_clk IMG_MAIN_IMG26_CAM_P2
		.id = "IMG_MAIN_IMG26",
	},
	{  // img_main_cg_clk IMG_MAIN_BWR_CAM_P2
		.id = "IMG_MAIN_BWR",
	},
	{  // img_main_cg_clk IMG_MAIN_ISC_CAM_P2
		.id = "IMG_MAIN_ISC",
	},
	{  // img_main_cg_clk IMG_MAIN_IMGSYS_CVFS26_CAM_P2
		.id = "IMG_MAIN_IMGSYS_CVFS26",
	},
	{  // img_main_h_cg_clk IMG_MAIN_H_TRAW0_CAM_P2
		.id = "IMG_MAIN_H_TRAW0",
	},
	{  // img_main_h_cg_clk IMG_MAIN_H_TRAW1_CAM_P2
		.id = "IMG_MAIN_H_TRAW1",
	},
	{  // img_main_h_cg_clk IMG_MAIN_H_DIP0_CAM_P2
		.id = "IMG_MAIN_H_DIP0",
	},
	{  // img_main_h_cg_clk IMG_MAIN_H_WPE0_CAM_P2
		.id = "IMG_MAIN_H_WPE0",
	},
	{  // img_main_h_cg_clk IMG_MAIN_H_IPE_CAM_P2
		.id = "IMG_MAIN_H_IPE",
	},
	{  // img_main_h_cg_clk IMG_MAIN_H_WPE1_CAM_P2
		.id = "IMG_MAIN_H_WPE1",
	},
	{  // img_main_h_cg_clk IMG_MAIN_H_WPE2_CAM_P2
		.id = "IMG_MAIN_H_WPE2",
	},
	{  // img_main_h_cg_clk IMG_MAIN_H_ADL_LARB_CAM_P2
		.id = "IMG_MAIN_H_ADL_LARB",
	},
	{  // img_main_h_cg_clk IMG_MAIN_H_ADLRD_CAM_P2
		.id = "IMG_MAIN_H_ADLRD",
	},
	{  // img_main_h_cg_clk IMG_MAIN_H_AVS_CAM_P2
		.id = "IMG_MAIN_H_AVS",
	},
	{  // img_main_h_cg_clk IMG_MAIN_H_DFPS_CAM_P2
		.id = "IMG_MAIN_H_DFPS",
	},
	{  // img_main_h_cg_clk IMG_MAIN_H_DFP0_CAM_P2
		.id = "IMG_MAIN_H_DFP0",
	},
	{  // img_main_h_cg_clk IMG_MAIN_H_DFP1_CAM_P2
		.id = "IMG_MAIN_H_DFP1",
	},
	{  // dip_bok_cg_clk DIP_BOK_DIP_CINE_CGPDN_0_CAM_P2
		.id = "DIP_BOK_DIP_CINE_CGPDN_0",
	},
	{  // dip_nr1_cg_clk DIP_NR1_DIP_CGPDN_0_CAM_P2
		.id = "DIP_NR1_DIP_CGPDN_0",
	},
	{  // dip_nr2_cg_clk DIP_NR2_DIP_CGPDN_0_CAM_P2
		.id = "DIP_NR2_DIP_CGPDN_0",
	},
	{  // dip_nr2_cg_clk DIP_NR2_LARB10_CGPDN_1_CAM_P2
		.id = "DIP_NR2_LARB10_CGPDN_1",
	},
	{  // dip_nr2_cg_clk DIP_NR2_LARB15_CGPDN_2_CAM_P2
		.id = "DIP_NR2_LARB15_CGPDN_2",
	},
	{  // dip_nr2_cg_clk DIP_NR2_LARB38_CGPDN_3_CAM_P2
		.id = "DIP_NR2_LARB38_CGPDN_3",
	},
	{  // dip_nr2_cg_clk DIP_NR2_LARB39_CGPDN_4_CAM_P2
		.id = "DIP_NR2_LARB39_CGPDN_4",
	},
	{  // dip_nr3d_cg_clk DIP_NR3D_DIP_CGPDN_0_CAM_P2
		.id = "DIP_NR3D_DIP_CGPDN_0",
	},
	{  // dip_snr_cg_clk DIP_SNR_DIP_CGPDN_0_CAM_P2
		.id = "DIP_SNR_DIP_CGPDN_0",
	},
	{  // dip_tnc_cg_clk DIP_TNC_DIP_CGPDN_0_CAM_P2
		.id = "DIP_TNC_DIP_CGPDN_0",
	},
	{  // dip_top_h_cg_clk DIP_TOP_H_LARB10_CGPDN_1_CAM_P2
		.id = "DIP_TOP_H_LARB10_CGPDN_1",
	},
	{  // dip_top_h_cg_clk DIP_TOP_H_LARB15_CGPDN_2_CAM_P2
		.id = "DIP_TOP_H_LARB15_CGPDN_2",
	},
	{  // dip_top_h_cg_clk DIP_TOP_H_LARB38_CGPDN_3_CAM_P2
		.id = "DIP_TOP_H_LARB38_CGPDN_3",
	},
	{  // dip_top_h_cg_clk DIP_TOP_H_LARB39_CGPDN_4_CAM_P2
		.id = "DIP_TOP_H_LARB39_CGPDN_4",
	},
	{  // img_mae_cg_clk IMG_MAE_CVFS_26M_CAM_P2
		.id = "IMG_MAE_CVFS_26M",
	},
	{  // img_mae_cg_clk IMG_MAE_ODPM_26M_CAM_P2
		.id = "IMG_MAE_ODPM_26M",
	},
	{  // img_mae_h_cg_clk IMG_MAE_H_LARB22_CAM_P2
		.id = "IMG_MAE_H_LARB22",
	},
	{  // img_mae_h_cg_clk IMG_MAE_H_MAE_CAM_P2
		.id = "IMG_MAE_H_MAE",
	},
	{  // traw_main_h_cg_clk TRAW_MAIN_H_LARB40_CAM_P2
		.id = "TRAW_MAIN_H_LARB40",
	},
	{  // traw_main_h_cg_clk TRAW_MAIN_H_TRAW_CAM_P2
		.id = "TRAW_MAIN_H_TRAW",
	},
	{  // traw_proc_cg_clk TRAW_PROC_TRAW_CAP_CAM_P2
		.id = "TRAW_PROC_TRAW_CAP",
	},
	{  // wpe_eis_h_cg_clk WPE_EIS_H_LARB_U1_CAM_P2
		.id = "WPE_EIS_H_LARB_U1",
	},
	{  // wpe_eis_h_cg_clk WPE_EIS_H_WPE_MACRO_CAM_P2
		.id = "WPE_EIS_H_WPE_MACRO",
	},
	{  // wpe_eis_h_cg_clk WPE_EIS_H_WPE_CAM_P2
		.id = "WPE_EIS_H_WPE",
	},
	{  // wpe_eis_h_cg_clk WPE_EIS_H_PQDIP_CAM_P2
		.id = "WPE_EIS_H_PQDIP",
	},
	{  // wpe_eis_h_cg_clk WPE_EIS_H_PQDIP_DMA_CAM_P2
		.id = "WPE_EIS_H_PQDIP_DMA",
	},
	{  // wpe_eis_h_cg_clk WPE_EIS_H_OMC_CAM_P2
		.id = "WPE_EIS_H_OMC",
	},
	{  // wpe_eis_h_cg_clk WPE_EIS_H_DPE_CAM_P2
		.id = "WPE_EIS_H_DPE",
	},
	{  // wpe_eis_h_cg_clk WPE_EIS_H_DFPS_CAM_P2
		.id = "WPE_EIS_H_DFPS",
	},
	{  // wpe_eis_h_cg_clk WPE_EIS_H_DFP0_CAM_P2
		.id = "WPE_EIS_H_DFP0",
	},
	{  // wpe_eis_h_cg_clk WPE_EIS_H_DFP1_CAM_P2
		.id = "WPE_EIS_H_DFP1",
	},
	{  // wpe_eis_h_cg_clk WPE_EIS_H_DWPE_CAM_P2
		.id = "WPE_EIS_H_DWPE",
	},
	{  // wpe_eis_h_cg_clk WPE_EIS_H_ME_CAM_P2
		.id = "WPE_EIS_H_ME",
	},
	{  // wpe_eis_h_cg_clk WPE_EIS_H_MMG_CAM_P2
		.id = "WPE_EIS_H_MMG",
	},
	{  // wpe_eis_h_cg_clk WPE_EIS_H_WPE_26M_EN_CAM_P2
		.id = "WPE_EIS_H_WPE_26M_EN",
	},
	{  // wpe_eis_h_cg_clk WPE_EIS_H_OPG_EN_CAM_P2
		.id = "WPE_EIS_H_OPG_EN",
	},
	{  // wpe_lite_h_cg_clk WPE_LITE_H_LARB_U1_CAM_P2
		.id = "WPE_LITE_H_LARB_U1",
	},
	{  // wpe_lite_h_cg_clk WPE_LITE_H_WPE_MACRO_CAM_P2
		.id = "WPE_LITE_H_WPE_MACRO",
	},
	{  // wpe_lite_h_cg_clk WPE_LITE_H_WPE_CAM_P2
		.id = "WPE_LITE_H_WPE",
	},
	{  // wpe_lite_h_cg_clk WPE_LITE_H_PQDIP_CAM_P2
		.id = "WPE_LITE_H_PQDIP",
	},
	{  // wpe_lite_h_cg_clk WPE_LITE_H_PQDIP_DMA_CAM_P2
		.id = "WPE_LITE_H_PQDIP_DMA",
	},
	{  // wpe_lite_h_cg_clk WPE_LITE_H_OMC_CAM_P2
		.id = "WPE_LITE_H_OMC",
	},
	{  // wpe_lite_h_cg_clk WPE_LITE_H_DPE_CAM_P2
		.id = "WPE_LITE_H_DPE",
	},
	{  // wpe_lite_h_cg_clk WPE_LITE_H_DFPS_CAM_P2
		.id = "WPE_LITE_H_DFPS",
	},
	{  // wpe_lite_h_cg_clk WPE_LITE_H_DFP0_CAM_P2
		.id = "WPE_LITE_H_DFP0",
	},
	{  // wpe_lite_h_cg_clk WPE_LITE_H_DFP1_CAM_P2
		.id = "WPE_LITE_H_DFP1",
	},
	{  // wpe_lite_h_cg_clk WPE_LITE_H_DWPE_CAM_P2
		.id = "WPE_LITE_H_DWPE",
	},
	{  // wpe_lite_h_cg_clk WPE_LITE_H_ME_CAM_P2
		.id = "WPE_LITE_H_ME",
	},
	{  // wpe_lite_h_cg_clk WPE_LITE_H_MMG_CAM_P2
		.id = "WPE_LITE_H_MMG",
	},
	{  // wpe_lite_h_cg_clk WPE_LITE_H_WPE_26M_CAM_P2
		.id = "WPE_LITE_H_WPE_26M",
	},
	{  // wpe_lite_h_cg_clk WPE_LITE_H_OPG_CAM_P2
		.id = "WPE_LITE_H_OPG",
	},
	{  // wpe_tnr_h_cg_clk WPE_TNR_H_LARB_U1_CAM_SMI
		.id = "WPE_TNR_H_LARB_U1",
	},
	{  // wpe_tnr_h_cg_clk WPE_TNR_H_WPE_MACRO_CAM_P2
		.id = "WPE_TNR_H_WPE_MACRO",
	},
	{  // wpe_tnr_h_cg_clk WPE_TNR_H_WPE_CAM_P2
		.id = "WPE_TNR_H_WPE",
	},
	{  // wpe_tnr_h_cg_clk WPE_TNR_H_PQDIP_CAM_P2
		.id = "WPE_TNR_H_PQDIP",
	},
	{  // wpe_tnr_h_cg_clk WPE_TNR_H_PQDIP_DMA_CAM_P2
		.id = "WPE_TNR_H_PQDIP_DMA",
	},
	{  // wpe_tnr_h_cg_clk WPE_TNR_H_OMC_CAM_P2
		.id = "WPE_TNR_H_OMC",
	},
	{  // wpe_tnr_h_cg_clk WPE_TNR_H_DPE_CAM_P2
		.id = "WPE_TNR_H_DPE",
	},
	{  // wpe_tnr_h_cg_clk WPE_TNR_H_DFPS_CAM_P2
		.id = "WPE_TNR_H_DFPS",
	},
	{  // wpe_tnr_h_cg_clk WPE_TNR_H_DFP0_CAM_P2
		.id = "WPE_TNR_H_DFP0",
	},
	{  // wpe_tnr_h_cg_clk WPE_TNR_H_DFP1_CAM_P2
		.id = "WPE_TNR_H_DFP1",
	},
	{  // wpe_tnr_h_cg_clk WPE_TNR_H_DWPE_CAM_P2
		.id = "WPE_TNR_H_DWPE",
	},
	{  // wpe_tnr_h_cg_clk WPE_TNR_H_ME_CAM_P2
		.id = "WPE_TNR_H_ME",
	},
	{  // wpe_tnr_h_cg_clk WPE_TNR_H_MMG_CAM_P2
		.id = "WPE_TNR_H_MMG",
	},
	{  // wpe_tnr_h_cg_clk WPE_TNR_H_WPE_26M_CAM_P2
		.id = "WPE_TNR_H_WPE_26M",
	},
	{  // wpe_tnr_h_cg_clk WPE_TNR_H_OPG_CAM_P2
		.id = "WPE_TNR_H_OPG",
	},
};

struct clk_bulk_data imgsys_isp66_clks_mt6953[] = {
	{  /* img_confg_h_cg_vcore_e1a_clk IMG_HV_IMG_CONFG_H_VCORE_MAIN_CAM_P2 */
		.id = "IMG_HV_IMG_CONFG_H_VCORE_MAIN",
	},
	{  /* img_main_h_cg_clk IMG_MAIN_H_LARB9_CAM_P2 */
		.id = "IMG_MAIN_H_LARB9",
	},
	{  /* img_mae_h_cg_clk IMG_MAE_H_LARB12_CAM_P2 */
		.id = "IMG_MAE_H_LARB12",
	},
	{  /* dip_top_h_cg_clk DIP_TOP_H_DIP_CGPDN_0_CAM_P2 */
		.id = "DIP_TOP_H_DIP_CGPDN_0",
	},
	{  /* dip_cine_h_cg_clk DIP_CINE_H_DIP_CINE_CGPDN_0_CAM_P2 */
		.id = "DIP_CINE_H_DIP_CINE_CGPDN_0",
	},
	{  /* traw_main_h_cg_clk TRAW_MAIN_H_LARB28_CAM_P2 */
		.id = "TRAW_MAIN_H_LARB28",
	},
	{  /* traw_cap_h_cg_clk TRAW_CAP_H_TRAW_CAP_CAM_P2 */
		.id = "TRAW_CAP_H_TRAW_CAP",
	},
	{  /* wpe_eis_h_cg_clk WPE_EIS_H_LARB_U0_CAM_P2 */
		.id = "WPE_EIS_H_LARB_U0",
	},
	{  /* wpe_lite_h_cg_clk WPE_LITE_H_LARB_U0_CAM_P2 */
		.id = "WPE_LITE_H_LARB_U0",
	},
	{  /* wpe_tnr_h_cg_clk WPE_TNR_H_LARB_U0_CAM_P2 */
		.id = "WPE_TNR_H_LARB_U0",
	},
	{  /* img_confg_cg_vcore_e1a_clk IMG_V_IMG_CONFG_VCORE_SUB0_CAM_P2 */
		.id = "IMG_V_IMG_CONFG_VCORE_SUB0",
	},
	{  /* img_confg_cg_vcore_e1a_clk IMG_V_IMG_CONFG_VCORE_SUB1_CAM_P2 */
		.id = "IMG_V_IMG_CONFG_VCORE_SUB1",
	},
	{  /* img_confg_cg_vcore_e1a_clk IMG_V_IMG_CONFG_VCORE_SUB2_CAM_P2 */
		.id = "IMG_V_IMG_CONFG_VCORE_SUB2",
	},
	{  /* img_confg_cg_vcore_e1a_clk IMG_V_IMG_CONFG_VCORE_IMG_26M_CAM_P2 */
		.id = "IMG_V_IMG_CONFG_VCORE_IMG_26M",
	},
	{  /* img_main_cg_clk IMG_MAIN_ADLWR0_CAM_P2 */
		.id = "IMG_MAIN_ADLWR0",
	},
	{  /* img_main_cg_clk IMG_MAIN_IPS_CAM_P2 */
		.id = "IMG_MAIN_IPS",
	},
	{  /* img_main_cg_clk IMG_MAIN_ADLWR1_CAM_P2 */
		.id = "IMG_MAIN_ADLWR1",
	},
	{  /* img_main_cg_clk IMG_MAIN_ROOTCQ_CAM_P2 */
		.id = "IMG_MAIN_ROOTCQ",
	},
	{  /* img_main_cg_clk IMG_MAIN_BLS_CAM_P2 */
		.id = "IMG_MAIN_BLS",
	},
	{  /* img_main_cg_clk IMG_MAIN_SDL0_CAM_P2 */
		.id = "IMG_MAIN_SDL0",
	},
	{  /* img_main_cg_clk IMG_MAIN_SDL1_CAM_P2 */
		.id = "IMG_MAIN_SDL1",
	},
	{  /* img_main_cg_clk IMG_MAIN_SDL2_CAM_P2 */
		.id = "IMG_MAIN_SDL2",
	},
	{  /* img_main_cg_clk IMG_MAIN_SDL3_CAM_P2 */
		.id = "IMG_MAIN_SDL3",
	},
	{  /* img_main_cg_clk IMG_MAIN_SUB_COMMON0_CAM_P2 */
		.id = "IMG_MAIN_SUB_COMMON0",
	},
	{  /* img_main_cg_clk IMG_MAIN_SUB_COMMON1_CAM_P2 */
		.id = "IMG_MAIN_SUB_COMMON1",
	},
	{  /* img_main_cg_clk IMG_MAIN_SUB_COMMON2_CAM_P2 */
		.id = "IMG_MAIN_SUB_COMMON2",
	},
	{  /* img_main_cg_clk IMG_MAIN_SUB_COMMON3_CAM_P2 */
		.id = "IMG_MAIN_SUB_COMMON3",
	},
	{  /* img_main_cg_clk IMG_MAIN_SUB_COMMON4_CAM_P2 */
		.id = "IMG_MAIN_SUB_COMMON4",
	},
	{  /* img_main_cg_clk IMG_MAIN_SUB_COMMON5_CAM_P2 */
		.id = "IMG_MAIN_SUB_COMMON5",
	},
	{  /* img_main_cg_clk IMG_MAIN_SUB_COMMON6_CAM_P2 */
		.id = "IMG_MAIN_SUB_COMMON6",
	},
	{  /* img_main_cg_clk IMG_MAIN_GALS7_CAM_P2 */
		.id = "IMG_MAIN_GALS7",
	},
	{  /* img_main_cg_clk IMG_MAIN_FAKE_ENG_CAM_P2 */
		.id = "IMG_MAIN_FAKE_ENG",
	},
	{  /* img_main_cg_clk IMG_MAIN_IMG26_CAM_P2 */
		.id = "IMG_MAIN_IMG26",
	},
	{  /* img_main_cg_clk IMG_MAIN_BWR_CAM_P2 */
		.id = "IMG_MAIN_BWR",
	},
	{  /* img_main_cg_clk IMG_MAIN_ISC_CAM_P2 */
		.id = "IMG_MAIN_ISC",
	},
	{  /* img_main_cg_clk IMG_MAIN_IMGSYS_CVFS26_CAM_P2 */
		.id = "IMG_MAIN_IMGSYS_CVFS26",
	},
	{  /* img_main_h_cg_clk IMG_MAIN_H_TRAW0_CAM_P2 */
		.id = "IMG_MAIN_H_TRAW0",
	},
	{  /* img_main_h_cg_clk IMG_MAIN_H_TRAW1_CAM_P2 */
		.id = "IMG_MAIN_H_TRAW1",
	},
	{  /* img_main_h_cg_clk IMG_MAIN_H_DIP0_CAM_P2 */
		.id = "IMG_MAIN_H_DIP0",
	},
	{  /* img_main_h_cg_clk IMG_MAIN_H_WPE0_CAM_P2 */
		.id = "IMG_MAIN_H_WPE0",
	},
	{  /* img_main_h_cg_clk IMG_MAIN_H_IPE_CAM_P2 */
		.id = "IMG_MAIN_H_IPE",
	},
	{  /* img_main_h_cg_clk IMG_MAIN_H_WPE1_CAM_P2 */
		.id = "IMG_MAIN_H_WPE1",
	},
	{  /* img_main_h_cg_clk IMG_MAIN_H_WPE2_CAM_P2 */
		.id = "IMG_MAIN_H_WPE2",
	},
	{  /* img_main_h_cg_clk IMG_MAIN_H_ADL_LARB_CAM_P2 */
		.id = "IMG_MAIN_H_ADL_LARB",
	},
	{  /* img_main_h_cg_clk IMG_MAIN_H_ADLRD_CAM_P2 */
		.id = "IMG_MAIN_H_ADLRD",
	},
	{  /* img_main_h_cg_clk IMG_MAIN_H_AVS_CAM_P2 */
		.id = "IMG_MAIN_H_AVS",
	},
	{  /* img_main_h_cg_clk IMG_MAIN_H_DFPS_CAM_P2 */
		.id = "IMG_MAIN_H_DFPS",
	},
	{  /* img_main_h_cg_clk IMG_MAIN_H_DFP0_CAM_P2 */
		.id = "IMG_MAIN_H_DFP0",
	},
	{  /* img_main_h_cg_clk IMG_MAIN_H_DFP1_CAM_P2 */
		.id = "IMG_MAIN_H_DFP1",
	},
	{  /* dip_bok_cg_clk DIP_BOK_DIP_CINE_CGPDN_0_CAM_P2 */
		.id = "DIP_BOK_DIP_CINE_CGPDN_0",
	},
	{  /* dip_nr1_cg_clk DIP_NR1_DIP_CGPDN_0_CAM_P2 */
		.id = "DIP_NR1_DIP_CGPDN_0",
	},
	{  /* dip_nr2_cg_clk DIP_NR2_DIP_CGPDN_0_CAM_P2 */
		.id = "DIP_NR2_DIP_CGPDN_0",
	},
	{  /* dip_nr2_cg_clk DIP_NR2_LARB10_CGPDN_1_CAM_P2 */
		.id = "DIP_NR2_LARB10_CGPDN_1",
	},
	{  /* dip_nr2_cg_clk DIP_NR2_LARB15_CGPDN_2_CAM_P2 */
		.id = "DIP_NR2_LARB15_CGPDN_2",
	},
	{  /* dip_nr2_cg_clk DIP_NR2_LARB38_CGPDN_3_CAM_P2 */
		.id = "DIP_NR2_LARB38_CGPDN_3",
	},
	{  /* dip_nr2_cg_clk DIP_NR2_LARB39_CGPDN_4_CAM_P2 */
		.id = "DIP_NR2_LARB39_CGPDN_4",
	},
	{  /* dip_nr3d_cg_clk DIP_NR3D_DIP_CGPDN_0_CAM_P2 */
		.id = "DIP_NR3D_DIP_CGPDN_0",
	},
	{  /* dip_snr_cg_clk DIP_SNR_DIP_CGPDN_0_CAM_P2 */
		.id = "DIP_SNR_DIP_CGPDN_0",
	},
	{  /* dip_tnc_cg_clk DIP_TNC_DIP_CGPDN_0_CAM_P2 */
		.id = "DIP_TNC_DIP_CGPDN_0",
	},
	{  /* dip_top_h_cg_clk DIP_TOP_H_LARB10_CGPDN_1_CAM_P2 */
		.id = "DIP_TOP_H_LARB10_CGPDN_1",
	},
	{  /* dip_top_h_cg_clk DIP_TOP_H_LARB15_CGPDN_2_CAM_P2 */
		.id = "DIP_TOP_H_LARB15_CGPDN_2",
	},
	{  /* dip_top_h_cg_clk DIP_TOP_H_LARB38_CGPDN_3_CAM_P2 */
		.id = "DIP_TOP_H_LARB38_CGPDN_3",
	},
	{  /* dip_top_h_cg_clk DIP_TOP_H_LARB39_CGPDN_4_CAM_P2 */
		.id = "DIP_TOP_H_LARB39_CGPDN_4",
	},
	{  /* img_mae_cg_clk IMG_MAE_CVFS_26M_CAM_P2 */
		.id = "IMG_MAE_CVFS_26M",
	},
	{  /* img_mae_cg_clk IMG_MAE_ODPM_26M_CAM_P2 */
		.id = "IMG_MAE_ODPM_26M",
	},
	{  /* img_mae_h_cg_clk IMG_MAE_H_LARB22_CAM_P2 */
		.id = "IMG_MAE_H_LARB22",
	},
	{  /* img_mae_h_cg_clk IMG_MAE_H_MAE_CAM_P2 */
		.id = "IMG_MAE_H_MAE",
	},
	{  /* traw_main_h_cg_clk TRAW_MAIN_H_LARB40_CAM_P2 */
		.id = "TRAW_MAIN_H_LARB40",
	},
	{  /* traw_main_h_cg_clk TRAW_MAIN_H_TRAW_CAM_P2 */
		.id = "TRAW_MAIN_H_TRAW",
	},
	{  /* traw_proc_cg_clk TRAW_PROC_TRAW_CAP_CAM_P2 */
		.id = "TRAW_PROC_TRAW_CAP",
	},
	{  /* wpe_eis_h_cg_clk WPE_EIS_H_LARB_U1_CAM_P2 */
		.id = "WPE_EIS_H_LARB_U1",
	},
	{  /* wpe_eis_h_cg_clk WPE_EIS_H_WPE_MACRO_CAM_P2 */
		.id = "WPE_EIS_H_WPE_MACRO",
	},
	{  /* wpe_eis_h_cg_clk WPE_EIS_H_WPE_CAM_P2 */
		.id = "WPE_EIS_H_WPE",
	},
	{  /* wpe_eis_h_cg_clk WPE_EIS_H_PQDIP_CAM_P2 */
		.id = "WPE_EIS_H_PQDIP",
	},
	{  /* wpe_eis_h_cg_clk WPE_EIS_H_PQDIP_DMA_CAM_P2 */
		.id = "WPE_EIS_H_PQDIP_DMA",
	},
	{  /* wpe_eis_h_cg_clk WPE_EIS_H_OMC_CAM_P2 */
		.id = "WPE_EIS_H_OMC",
	},
	{  /* wpe_eis_h_cg_clk WPE_EIS_H_DPE_CAM_P2 */
		.id = "WPE_EIS_H_DPE",
	},
	{  /* wpe_eis_h_cg_clk WPE_EIS_H_DFPS_CAM_P2 */
		.id = "WPE_EIS_H_DFPS",
	},
	{  /* wpe_eis_h_cg_clk WPE_EIS_H_DFP0_CAM_P2 */
		.id = "WPE_EIS_H_DFP0",
	},
	{  /* wpe_eis_h_cg_clk WPE_EIS_H_DFP1_CAM_P2 */
		.id = "WPE_EIS_H_DFP1",
	},
	{  /* wpe_eis_h_cg_clk WPE_EIS_H_DWPE_CAM_P2 */
		.id = "WPE_EIS_H_DWPE",
	},
	{  /* wpe_eis_h_cg_clk WPE_EIS_H_ME_CAM_P2 */
		.id = "WPE_EIS_H_ME",
	},
	{  /* wpe_eis_h_cg_clk WPE_EIS_H_MMG_CAM_P2 */
		.id = "WPE_EIS_H_MMG",
	},
	{  /* wpe_eis_h_cg_clk WPE_EIS_H_WPE_26M_EN_CAM_P2 */
		.id = "WPE_EIS_H_WPE_26M_EN",
	},
	{  /* wpe_eis_h_cg_clk WPE_EIS_H_OPG_EN_CAM_P2 */
		.id = "WPE_EIS_H_OPG_EN",
	},
	{  /* wpe_lite_h_cg_clk WPE_LITE_H_LARB_U1_CAM_P2 */
		.id = "WPE_LITE_H_LARB_U1",
	},
	{  /* wpe_lite_h_cg_clk WPE_LITE_H_WPE_MACRO_CAM_P2 */
		.id = "WPE_LITE_H_WPE_MACRO",
	},
	{  /* wpe_lite_h_cg_clk WPE_LITE_H_WPE_CAM_P2 */
		.id = "WPE_LITE_H_WPE",
	},
	{  /* wpe_lite_h_cg_clk WPE_LITE_H_PQDIP_CAM_P2 */
		.id = "WPE_LITE_H_PQDIP",
	},
	{  /* wpe_lite_h_cg_clk WPE_LITE_H_PQDIP_DMA_CAM_P2 */
		.id = "WPE_LITE_H_PQDIP_DMA",
	},
	{  /* wpe_lite_h_cg_clk WPE_LITE_H_OMC_CAM_P2 */
		.id = "WPE_LITE_H_OMC",
	},
	{  /* wpe_lite_h_cg_clk WPE_LITE_H_DPE_CAM_P2 */
		.id = "WPE_LITE_H_DPE",
	},
	{  /* wpe_lite_h_cg_clk WPE_LITE_H_DFPS_CAM_P2 */
		.id = "WPE_LITE_H_DFPS",
	},
	{  /* wpe_lite_h_cg_clk WPE_LITE_H_DFP0_CAM_P2 */
		.id = "WPE_LITE_H_DFP0",
	},
	{  /* wpe_lite_h_cg_clk WPE_LITE_H_DFP1_CAM_P2 */
		.id = "WPE_LITE_H_DFP1",
	},
	{  /* wpe_lite_h_cg_clk WPE_LITE_H_DWPE_CAM_P2 */
		.id = "WPE_LITE_H_DWPE",
	},
	{  /* wpe_lite_h_cg_clk WPE_LITE_H_ME_CAM_P2 */
		.id = "WPE_LITE_H_ME",
	},
	{  /* wpe_lite_h_cg_clk WPE_LITE_H_MMG_CAM_P2 */
		.id = "WPE_LITE_H_MMG",
	},
	{  /* wpe_lite_h_cg_clk WPE_LITE_H_WPE_26M_CAM_P2 */
		.id = "WPE_LITE_H_WPE_26M",
	},
	{  /* wpe_lite_h_cg_clk WPE_LITE_H_OPG_CAM_P2 */
		.id = "WPE_LITE_H_OPG",
	},
	{  /* wpe_tnr_h_cg_clk WPE_TNR_H_LARB_U1_CAM_SMI */
		.id = "WPE_TNR_H_LARB_U1",
	},
	{  /* wpe_tnr_h_cg_clk WPE_TNR_H_WPE_MACRO_CAM_P2 */
		.id = "WPE_TNR_H_WPE_MACRO",
	},
	{  /* wpe_tnr_h_cg_clk WPE_TNR_H_WPE_CAM_P2 */
		.id = "WPE_TNR_H_WPE",
	},
	{  /* wpe_tnr_h_cg_clk WPE_TNR_H_PQDIP_CAM_P2 */
		.id = "WPE_TNR_H_PQDIP",
	},
	{  /* wpe_tnr_h_cg_clk WPE_TNR_H_PQDIP_DMA_CAM_P2 */
		.id = "WPE_TNR_H_PQDIP_DMA",
	},
	{  /* wpe_tnr_h_cg_clk WPE_TNR_H_OMC_CAM_P2 */
		.id = "WPE_TNR_H_OMC",
	},
	{  /* wpe_tnr_h_cg_clk WPE_TNR_H_DPE_CAM_P2 */
		.id = "WPE_TNR_H_DPE",
	},
	{  /* wpe_tnr_h_cg_clk WPE_TNR_H_DFPS_CAM_P2 */
		.id = "WPE_TNR_H_DFPS",
	},
	{  /* wpe_tnr_h_cg_clk WPE_TNR_H_DFP0_CAM_P2 */
		.id = "WPE_TNR_H_DFP0",
	},
	{  /* wpe_tnr_h_cg_clk WPE_TNR_H_DFP1_CAM_P2 */
		.id = "WPE_TNR_H_DFP1",
	},
	{  /* wpe_tnr_h_cg_clk WPE_TNR_H_DWPE_CAM_P2 */
		.id = "WPE_TNR_H_DWPE",
	},
	{  /* wpe_tnr_h_cg_clk WPE_TNR_H_ME_CAM_P2 */
		.id = "WPE_TNR_H_ME",
	},
	{  /* wpe_tnr_h_cg_clk WPE_TNR_H_MMG_CAM_P2 */
		.id = "WPE_TNR_H_MMG",
	},
	{  /* wpe_tnr_h_cg_clk WPE_TNR_H_WPE_26M_CAM_P2 */
		.id = "WPE_TNR_H_WPE_26M",
	},
	{  /* wpe_tnr_h_cg_clk WPE_TNR_H_OPG_CAM_P2 */
		.id = "WPE_TNR_H_OPG",
	},
};

#define MTK_IMGSYS_CLK_NUM_MT6995	ARRAY_SIZE(imgsys_isp66_clks_mt6995)
#define MTK_IMGSYS_CLK_NUM_MT6953	ARRAY_SIZE(imgsys_isp66_clks_mt6953)

#endif /* _MTK_IMGSYS_PLAT_H_ */
