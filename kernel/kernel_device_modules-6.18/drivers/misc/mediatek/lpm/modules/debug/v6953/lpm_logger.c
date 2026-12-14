// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */


#include <linux/kernel.h>
#include <linux/errno.h>
#include <linux/of.h>
#include <linux/of_irq.h>
#include <linux/of_address.h>
#include <linux/io.h>
#include <linux/rtc.h>
#include <linux/wakeup_reason.h>
#include <linux/syscore_ops.h>
#include <linux/suspend.h>
#include <linux/spinlock.h>

#include <lpm.h>
#include <lpm_module.h>
#include <lpm_spm_comm.h>
#include <lpm_pcm_def.h>
#include <lpm_dbg_common_v2.h>
#include <lpm_dbg_fs_common.h>
#include <lpm_dbg_trace_event.h>
#include <lpm_dbg_logger.h>
#include <spm_reg.h>
#include <pwr_ctrl.h>
#include <lpm_timer.h>
#include <mtk_lpm_sysfs.h>
#include <mtk_cpupm_dbg.h>
#if IS_ENABLED(CONFIG_MTK_SYS_RES_DBG_SUPPORT)
#include <lpm_sys_res.h>
#endif

//#include "clkchk-mt6953.h"

#define PCM_32K_TICKS_PER_SEC		(32768)
#define PCM_TICK_TO_SEC(TICK)	(TICK / PCM_32K_TICKS_PER_SEC)

#define SPM_HW_CG_CHECK_MASK_0 (0x7)
#define SPM_HW_CG_CHECK_MASK_1 (0x1f)
#define SPM_HW_CG_CHECK_SHIFT_0 (29)
#define SPM_HW_CG_CHECK_SHIFT_1 (3)
#define SPM_REQ_STA_NUM (((SPM_REQ_STA_12 - SPM_REQ_STA_0) / 4) + 1)

#define plat_mmio_read(offset)	__raw_readl(lpm_spm_base + offset)

const char *wakesrc_str[32] = {
	[0] = " R12_PCM_TIMER_B",
	[1] = " R12_TWAM_PMSR_DVFSRC",
	[2] = " R12_KP_IRQ_B",
	[3] = " R12_APWDT_EVENT_B",
	[4] = " R12_APXGPT_EVENT_B",
	[5] = " R12_CONN2AP_WAKEUP_B",
	[6] = " R12_EINT_EVENT_B",
	[7] = " R12_CONN_WDT_IRQ_B",
	[8] = " R12_CCIF0_EVENT_B",
	[9] = " R12_CCIF1_EVENT_B",
	[10] = " R12_SSPM2SPM_WAKEUP_B",
	[11] = " R12_SCP2SPM_WAKEUP_B",
	[12] = " R12_ADSP2SPM_WAKEUP_B",
	[13] = " R12_PCM_WDT_WAKEUP_B",
	[14] = " R12_SSUSB_WAKEUP_EVENT_B_0",
	[15] = " R12_SSUSB_WAKEUP_EVENT_B_1",
	[16] = " R12_RESERVED_BIT16",
	[17] = " R12_DEBUGTOP_FLAG_IRQ_B",
	[18] = " R12_SYSTIMER_EVENT_B",
	[19] = " R12_EINT_EVENT_SECURE_B",
	[20] = " R12_AFE_IRQ_MCU_B",
	[21] = " R12_THERM_CTRL_EVENT_B",
	[22] = " R12_SYS_CIRQ_IRQ_B",
	[23] = " R12_MD2SP_PEER_WAKEUP",
	[24] = " R12_CSYSPWREQ_B",
	[25] = " R12_MD_WDT_B",
	[26] = " R12_AP2AP_PEER_WAKEUP_B",
	[27] = " R12_SEJ_EVENT_B",
	[28] = " R12_CPU_WAKEUP",
	[29] = " R12_APUSYS_WAKE_HOST",
	[30] = " R12_PCIE_EVENT_B",
	[31] = " R12_MSDC_EVENT_B",
};

static char *pwr_ctrl_str[PW_MAX_COUNT] = {
	[PW_PCM_FLAGS] = "pcm_flags",
	[PW_PCM_FLAGS_CUST] = "pcm_flags_cust",
	[PW_PCM_FLAGS_CUST_SET] = "pcm_flags_cust_set",
	[PW_PCM_FLAGS_CUST_CLR] = "pcm_flags_cust_clr",
	[PW_PCM_FLAGS1] = "pcm_flags1",
	[PW_PCM_FLAGS1_CUST] = "pcm_flags1_cust",
	[PW_PCM_FLAGS1_CUST_SET] = "pcm_flags1_cust_set",
	[PW_PCM_FLAGS1_CUST_CLR] = "pcm_flags1_cust_clr",
	[PW_TIMER_VAL] = "timer_val",
	[PW_TIMER_VAL_CUST] = "timer_val_cust",
	[PW_WAKE_SRC] = "wake_src",
	[PW_WAKE_SRC_CUST] = "wake_src_cust",

	/* SPM_SRC_REQ */
	[PW_REG_SPM_ADSP_MAILBOX_REQ] = "reg_spm_adsp_mailbox_req",
	[PW_REG_SPM_APSRC_REQ] = "reg_spm_apsrc_req",
	[PW_REG_SPM_DDREN_REQ] = "reg_spm_ddren_req",
	[PW_REG_SPM_DVFS_REQ] = "reg_spm_dvfs_req",
	[PW_REG_SPM_EMI_REQ] = "reg_spm_emi_req",
	[PW_REG_SPM_F26M_REQ] = "reg_spm_f26m_req",
	[PW_REG_SPM_INFRA_REQ] = "reg_spm_infra_req",
	[PW_REG_SPM_PMIC_REQ] = "reg_spm_pmic_req",
	[PW_REG_SPM_SCP_MAILBOX_REQ] = "reg_spm_scp_mailbox_req",
	[PW_REG_SPM_SSPM_MAILBOX_REQ] = "reg_spm_sspm_mailbox_req",
	[PW_REG_SPM_SW_MAILBOX_REQ] = "reg_spm_sw_mailbox_req",
	[PW_REG_SPM_VCORE_REQ] = "reg_spm_vcore_req",
	[PW_REG_SPM_VRF18_REQ] = "reg_spm_vrf18_req",

	/* SPM_SRC_MASK_0 */
	[PW_REG_APU_APSRC_REQ_MASK_B] = "reg_apu_apsrc_req_mask_b",
	[PW_REG_APU_DDREN_REQ_MASK_B] = "reg_apu_ddren_req_mask_b",
	[PW_REG_APU_EMI_REQ_MASK_B] = "reg_apu_emi_req_mask_b",
	[PW_REG_APU_INFRA_REQ_MASK_B] = "reg_apu_infra_req_mask_b",
	[PW_REG_APU_PMIC_REQ_MASK_B] = "reg_apu_pmic_req_mask_b",
	[PW_REG_APU_SRCCLKENA_MASK_B] = "reg_apu_srcclkena_mask_b",
	[PW_REG_APU_VCORE_REQ_MASK_B] = "reg_apu_vcore_req_mask_b",
	[PW_REG_APU_VRF18_REQ_MASK_B] = "reg_apu_vrf18_req_mask_b",
	[PW_REG_AUDIO_DSP_APSRC_REQ_MASK_B] = "reg_audio_dsp_apsrc_req_mask_b",
	[PW_REG_AUDIO_DSP_DDREN_REQ_MASK_B] = "reg_audio_dsp_ddren_req_mask_b",
	[PW_REG_AUDIO_DSP_EMI_REQ_MASK_B] = "reg_audio_dsp_emi_req_mask_b",
	[PW_REG_AUDIO_DSP_INFRA_REQ_MASK_B] = "reg_audio_dsp_infra_req_mask_b",
	[PW_REG_AUDIO_DSP_PMIC_REQ_MASK_B] = "reg_audio_dsp_pmic_req_mask_b",
	[PW_REG_AUDIO_DSP_SRCCLKENA_MASK_B] = "reg_audio_dsp_srcclkena_mask_b",
	[PW_REG_AUDIO_DSP_VCORE_REQ_MASK_B] = "reg_audio_dsp_vcore_req_mask_b",
	[PW_REG_AUDIO_DSP_VRF18_REQ_MASK_B] = "reg_audio_dsp_vrf18_req_mask_b",
	[PW_REG_CAM_APSRC_REQ_MASK_B] = "reg_cam_apsrc_req_mask_b",
	[PW_REG_CAM_DDREN_REQ_MASK_B] = "reg_cam_ddren_req_mask_b",
	[PW_REG_CAM_EMI_REQ_MASK_B] = "reg_cam_emi_req_mask_b",
	[PW_REG_CAM_INFRA_REQ_MASK_B] = "reg_cam_infra_req_mask_b",
	[PW_REG_CAM_PMIC_REQ_MASK_B] = "reg_cam_pmic_req_mask_b",
	[PW_REG_CAM_SRCCLKENA_MASK_B] = "reg_cam_srcclkena_mask_b",
	[PW_REG_CAM_VCORE_REQ_MASK_B] = "reg_cam_vcore_req_mask_b",
	[PW_REG_CAM_VRF18_REQ_MASK_B] = "reg_cam_vrf18_req_mask_b",
	[PW_REG_UNIVPLL_26M_REQ_PMIC_REQ_MASK_B] = "reg_univpll_26m_req_pmic_req_mask_b",
	[PW_REG_UNIVPLL_26M_REQ_SRCCLKENA_MASK_B] = "reg_univpll_26m_req_srcclkena_mask_b",
	[PW_REG_UNIVPLL_26M_REQ_VCORE_REQ_MASK_B] = "reg_univpll_26m_req_vcore_req_mask_b",

	/* SPM_SRC_MASK_1 */
	[PW_REG_ADSPPLL_26M_REQ_PMIC_REQ_MASK_B] = "reg_adsppll_26m_req_pmic_req_mask_b",
	[PW_REG_ADSPPLL_26M_REQ_SRCCLKENA_MASK_B] = "reg_adsppll_26m_req_srcclkena_mask_b",
	[PW_REG_ADSPPLL_26M_REQ_VCORE_REQ_MASK_B] = "reg_adsppll_26m_req_vcore_req_mask_b",
	[PW_REG_APLL1_26M_REQ_PMIC_REQ_MASK_B] = "reg_apll1_26m_req_pmic_req_mask_b",
	[PW_REG_APLL1_26M_REQ_SRCCLKENA_MASK_B] = "reg_apll1_26m_req_srcclkena_mask_b",
	[PW_REG_APLL1_26M_REQ_VCORE_REQ_MASK_B] = "reg_apll1_26m_req_vcore_req_mask_b",
	[PW_REG_APLL2_26M_REQ_PMIC_REQ_MASK_B] = "reg_apll2_26m_req_pmic_req_mask_b",
	[PW_REG_APLL2_26M_REQ_SRCCLKENA_MASK_B] = "reg_apll2_26m_req_srcclkena_mask_b",
	[PW_REG_APLL2_26M_REQ_VCORE_REQ_MASK_B] = "reg_apll2_26m_req_vcore_req_mask_b",
	[PW_REG_EMIPLL2_26M_REQ_PMIC_REQ_MASK_B] = "reg_emipll2_26m_req_pmic_req_mask_b",
	[PW_REG_EMIPLL2_26M_REQ_SRCCLKENA_MASK_B] = "reg_emipll2_26m_req_srcclkena_mask_b",
	[PW_REG_EMIPLL2_26M_REQ_VCORE_REQ_MASK_B] = "reg_emipll2_26m_req_vcore_req_mask_b",
	[PW_REG_EMIPLL_26M_REQ_PMIC_REQ_MASK_B] = "reg_emipll_26m_req_pmic_req_mask_b",
	[PW_REG_EMIPLL_26M_REQ_SRCCLKENA_MASK_B] = "reg_emipll_26m_req_srcclkena_mask_b",
	[PW_REG_EMIPLL_26M_REQ_VCORE_REQ_MASK_B] = "reg_emipll_26m_req_vcore_req_mask_b",
	[PW_REG_IMGPLL_26M_REQ_PMIC_REQ_MASK_B] = "reg_imgpll_26m_req_pmic_req_mask_b",
	[PW_REG_IMGPLL_26M_REQ_SRCCLKENA_MASK_B] = "reg_imgpll_26m_req_srcclkena_mask_b",
	[PW_REG_IMGPLL_26M_REQ_VCORE_REQ_MASK_B] = "reg_imgpll_26m_req_vcore_req_mask_b",
	[PW_REG_MAINPLL_26M_REQ_PMIC_REQ_MASK_B] = "reg_mainpll_26m_req_pmic_req_mask_b",
	[PW_REG_MAINPLL_26M_REQ_SRCCLKENA_MASK_B] = "reg_mainpll_26m_req_srcclkena_mask_b",
	[PW_REG_MAINPLL_26M_REQ_VCORE_REQ_MASK_B] = "reg_mainpll_26m_req_vcore_req_mask_b",
	[PW_REG_MMPLL_26M_REQ_PMIC_REQ_MASK_B] = "reg_mmpll_26m_req_pmic_req_mask_b",
	[PW_REG_MMPLL_26M_REQ_SRCCLKENA_MASK_B] = "reg_mmpll_26m_req_srcclkena_mask_b",
	[PW_REG_MMPLL_26M_REQ_VCORE_REQ_MASK_B] = "reg_mmpll_26m_req_vcore_req_mask_b",
	[PW_REG_MSDCPLL_26M_REQ_PMIC_REQ_MASK_B] = "reg_msdcpll_26m_req_pmic_req_mask_b",
	[PW_REG_MSDCPLL_26M_REQ_SRCCLKENA_MASK_B] = "reg_msdcpll_26m_req_srcclkena_mask_b",
	[PW_REG_MSDCPLL_26M_REQ_VCORE_REQ_MASK_B] = "reg_msdcpll_26m_req_vcore_req_mask_b",
	[PW_REG_TVDPLL_26M_REQ_PMIC_REQ_MASK_B] = "reg_tvdpll_26m_req_pmic_req_mask_b",
	[PW_REG_TVDPLL_26M_REQ_SRCCLKENA_MASK_B] = "reg_tvdpll_26m_req_srcclkena_mask_b",
	[PW_REG_TVDPLL_26M_REQ_VCORE_REQ_MASK_B] = "reg_tvdpll_26m_req_vcore_req_mask_b",

	/* SPM_SRC_MASK_2 */
	[PW_REG_CCIF_APSRC_REQ_MASK_B] = "reg_ccif_apsrc_req_mask_b",
	[PW_REG_CCIF_EMI_REQ_MASK_B] = "reg_ccif_emi_req_mask_b",
	[PW_REG_VLPCFG_RSV0_APSRC_REQ_MASK_B] = "reg_vlpcfg_rsv0_apsrc_req_mask_b",
	[PW_REG_VLPCFG_RSV0_DDREN_REQ_MASK_B] = "reg_vlpcfg_rsv0_ddren_req_mask_b",
	[PW_REG_VLPCFG_RSV0_EMI_REQ_MASK_B] = "reg_vlpcfg_rsv0_emi_req_mask_b",
	[PW_REG_VLPCFG_RSV0_INFRA_REQ_MASK_B] = "reg_vlpcfg_rsv0_infra_req_mask_b",
	[PW_REG_VLPCFG_RSV0_PMIC_REQ_MASK_B] = "reg_vlpcfg_rsv0_pmic_req_mask_b",
	[PW_REG_VLPCFG_RSV0_SRCCLKENA_MASK_B] = "reg_vlpcfg_rsv0_srcclkena_mask_b",
	[PW_REG_VLPCFG_RSV0_VCORE_REQ_MASK_B] = "reg_vlpcfg_rsv0_vcore_req_mask_b",
	[PW_REG_VLPCFG_RSV0_VRF18_REQ_MASK_B] = "reg_vlpcfg_rsv0_vrf18_req_mask_b",

	/* SPM_SRC_MASK_3 */
	[PW_REG_CCIF_INFRA_REQ_MASK_B] = "reg_ccif_infra_req_mask_b",
	[PW_REG_CCIF_PMIC_REQ_MASK_B] = "reg_ccif_pmic_req_mask_b",
	[PW_REG_VLPCFG_RSV1_APSRC_REQ_MASK_B] = "reg_vlpcfg_rsv1_apsrc_req_mask_b",
	[PW_REG_VLPCFG_RSV1_DDREN_REQ_MASK_B] = "reg_vlpcfg_rsv1_ddren_req_mask_b",
	[PW_REG_VLPCFG_RSV1_EMI_REQ_MASK_B] = "reg_vlpcfg_rsv1_emi_req_mask_b",
	[PW_REG_VLPCFG_RSV1_INFRA_REQ_MASK_B] = "reg_vlpcfg_rsv1_infra_req_mask_b",
	[PW_REG_VLPCFG_RSV1_PMIC_REQ_MASK_B] = "reg_vlpcfg_rsv1_pmic_req_mask_b",
	[PW_REG_VLPCFG_RSV1_SRCCLKENA_MASK_B] = "reg_vlpcfg_rsv1_srcclkena_mask_b",
	[PW_REG_VLPCFG_RSV1_VCORE_REQ_MASK_B] = "reg_vlpcfg_rsv1_vcore_req_mask_b",
	[PW_REG_VLPCFG_RSV1_VRF18_REQ_MASK_B] = "reg_vlpcfg_rsv1_vrf18_req_mask_b",

	/* SPM_SRC_MASK_4 */
	[PW_REG_CCIF_SRCCLKENA_MASK_B] = "reg_ccif_srcclkena_mask_b",
	[PW_REG_CCIF_VRF18_REQ_MASK_B] = "reg_ccif_vrf18_req_mask_b",
	[PW_REG_CCU_APSRC_REQ_MASK_B] = "reg_ccu_apsrc_req_mask_b",
	[PW_REG_CCU_DDREN_REQ_MASK_B] = "reg_ccu_ddren_req_mask_b",
	[PW_REG_CCU_EMI_REQ_MASK_B] = "reg_ccu_emi_req_mask_b",
	[PW_REG_CCU_INFRA_REQ_MASK_B] = "reg_ccu_infra_req_mask_b",
	[PW_REG_CCU_VRF18_REQ_MASK_B] = "reg_ccu_vrf18_req_mask_b",
	[PW_REG_CG_CHECK_APSRC_REQ_MASK_B] = "reg_cg_check_apsrc_req_mask_b",
	[PW_REG_CG_CHECK_DDREN_REQ_MASK_B] = "reg_cg_check_ddren_req_mask_b",
	[PW_REG_CG_CHECK_EMI_REQ_MASK_B] = "reg_cg_check_emi_req_mask_b",

	/* SPM_SRC_MASK_5 */
	[PW_REG_CG_CHECK_INFRA_REQ_MASK_B] = "reg_cg_check_infra_req_mask_b",
	[PW_REG_CG_CHECK_PMIC_REQ_MASK_B] = "reg_cg_check_pmic_req_mask_b",
	[PW_REG_CG_CHECK_SRCCLKENA_MASK_B] = "reg_cg_check_srcclkena_mask_b",
	[PW_REG_CG_CHECK_VCORE_REQ_MASK_B] = "reg_cg_check_vcore_req_mask_b",
	[PW_REG_CG_CHECK_VRF18_REQ_MASK_B] = "reg_cg_check_vrf18_req_mask_b",
	[PW_REG_CONN_APSRC_REQ_MASK_B] = "reg_conn_apsrc_req_mask_b",
	[PW_REG_CONN_DDREN_REQ_MASK_B] = "reg_conn_ddren_req_mask_b",
	[PW_REG_CONN_EMI_REQ_MASK_B] = "reg_conn_emi_req_mask_b",
	[PW_REG_CONN_INFRA_REQ_MASK_B] = "reg_conn_infra_req_mask_b",
	[PW_REG_CONN_PMIC_REQ_MASK_B] = "reg_conn_pmic_req_mask_b",
	[PW_REG_CONN_SRCCLKENA_MASK_B] = "reg_conn_srcclkena_mask_b",
	[PW_REG_CONN_VCORE_REQ_MASK_B] = "reg_conn_vcore_req_mask_b",
	[PW_REG_CONN_VRF18_REQ_MASK_B] = "reg_conn_vrf18_req_mask_b",
	[PW_REG_DISP0_APSRC_REQ_MASK_B] = "reg_disp0_apsrc_req_mask_b",
	[PW_REG_DISP0_DDREN_REQ_MASK_B] = "reg_disp0_ddren_req_mask_b",
	[PW_REG_DISP0_EMI_REQ_MASK_B] = "reg_disp0_emi_req_mask_b",
	[PW_REG_DISP0_INFRA_REQ_MASK_B] = "reg_disp0_infra_req_mask_b",
	[PW_REG_DISP0_PMIC_REQ_MASK_B] = "reg_disp0_pmic_req_mask_b",
	[PW_REG_DISP0_SRCCLKENA_MASK_B] = "reg_disp0_srcclkena_mask_b",
	[PW_REG_DISP0_VRF18_REQ_MASK_B] = "reg_disp0_vrf18_req_mask_b",
	[PW_REG_DISP1_APSRC_REQ_MASK_B] = "reg_disp1_apsrc_req_mask_b",
	[PW_REG_DISP1_DDREN_REQ_MASK_B] = "reg_disp1_ddren_req_mask_b",
	[PW_REG_DISP1_EMI_REQ_MASK_B] = "reg_disp1_emi_req_mask_b",
	[PW_REG_DISP1_INFRA_REQ_MASK_B] = "reg_disp1_infra_req_mask_b",
	[PW_REG_DISP1_PMIC_REQ_MASK_B] = "reg_disp1_pmic_req_mask_b",
	[PW_REG_DISP1_SRCCLKENA_MASK_B] = "reg_disp1_srcclkena_mask_b",
	[PW_REG_DISP1_VRF18_REQ_MASK_B] = "reg_disp1_vrf18_req_mask_b",
	[PW_REG_DPM_APSRC_REQ_MASK_B] = "reg_dpm_apsrc_req_mask_b",

	/* SPM_SRC_MASK_6 */
	[PW_REG_DPM_DDREN_REQ_MASK_B] = "reg_dpm_ddren_req_mask_b",
	[PW_REG_DPM_EMI_REQ_MASK_B] = "reg_dpm_emi_req_mask_b",
	[PW_REG_DPM_INFRA_REQ_MASK_B] = "reg_dpm_infra_req_mask_b",
	[PW_REG_DPM_PMIC_REQ_MASK_B] = "reg_dpm_pmic_req_mask_b",
	[PW_REG_DPM_SRCCLKENA_MASK_B] = "reg_dpm_srcclkena_mask_b",
	[PW_REG_DPM_VCORE_REQ_MASK_B] = "reg_dpm_vcore_req_mask_b",
	[PW_REG_DPM_VRF18_REQ_MASK_B] = "reg_dpm_vrf18_req_mask_b",
	[PW_REG_DPMAIF_APSRC_REQ_MASK_B] = "reg_dpmaif_apsrc_req_mask_b",
	[PW_REG_DPMAIF_DDREN_REQ_MASK_B] = "reg_dpmaif_ddren_req_mask_b",
	[PW_REG_DPMAIF_EMI_REQ_MASK_B] = "reg_dpmaif_emi_req_mask_b",
	[PW_REG_DPMAIF_INFRA_REQ_MASK_B] = "reg_dpmaif_infra_req_mask_b",

	/* SPM_SRC_MASK_7 */
	[PW_REG_DPMAIF_PMIC_REQ_MASK_B] = "reg_dpmaif_pmic_req_mask_b",
	[PW_REG_DPMAIF_SRCCLKENA_MASK_B] = "reg_dpmaif_srcclkena_mask_b",
	[PW_REG_DPMAIF_VRF18_REQ_MASK_B] = "reg_dpmaif_vrf18_req_mask_b",
	[PW_REG_DVFSRC_LEVEL_REQ_MASK_B] = "reg_dvfsrc_level_req_mask_b",
	[PW_REG_EMISYS_APSRC_REQ_MASK_B] = "reg_emisys_apsrc_req_mask_b",
	[PW_REG_EMISYS_DDREN_REQ_MASK_B] = "reg_emisys_ddren_req_mask_b",
	[PW_REG_EMISYS_EMI_REQ_MASK_B] = "reg_emisys_emi_req_mask_b",
	[PW_REG_GCE_D_APSRC_REQ_MASK_B] = "reg_gce_d_apsrc_req_mask_b",
	[PW_REG_GCE_D_DDREN_REQ_MASK_B] = "reg_gce_d_ddren_req_mask_b",
	[PW_REG_GCE_D_EMI_REQ_MASK_B] = "reg_gce_d_emi_req_mask_b",
	[PW_REG_GCE_M_APSRC_REQ_MASK_B] = "reg_gce_m_apsrc_req_mask_b",
	[PW_REG_GCE_M_DDREN_REQ_MASK_B] = "reg_gce_m_ddren_req_mask_b",
	[PW_REG_GCE_M_EMI_REQ_MASK_B] = "reg_gce_m_emi_req_mask_b",
	[PW_REG_GCE_M2_APSRC_REQ_MASK_B] = "reg_gce_m2_apsrc_req_mask_b",
	[PW_REG_GCE_M2_DDREN_REQ_MASK_B] = "reg_gce_m2_ddren_req_mask_b",
	[PW_REG_GCE_M2_EMI_REQ_MASK_B] = "reg_gce_m2_emi_req_mask_b",
	[PW_REG_GPUEB_APSRC_REQ_MASK_B] = "reg_gpueb_apsrc_req_mask_b",
	[PW_REG_GPUEB_DDREN_REQ_MASK_B] = "reg_gpueb_ddren_req_mask_b",
	[PW_REG_GPUEB_EMI_REQ_MASK_B] = "reg_gpueb_emi_req_mask_b",
	[PW_REG_GPUEB_INFRA_REQ_MASK_B] = "reg_gpueb_infra_req_mask_b",
	[PW_REG_GPUEB_PMIC_REQ_MASK_B] = "reg_gpueb_pmic_req_mask_b",
	[PW_REG_GPUEB_SRCCLKENA_MASK_B] = "reg_gpueb_srcclkena_mask_b",
	[PW_REG_GPUEB_VCORE_REQ_MASK_B] = "reg_gpueb_vcore_req_mask_b",
	[PW_REG_GPUEB_VRF18_REQ_MASK_B] = "reg_gpueb_vrf18_req_mask_b",
	[PW_REG_HWCCF_APSRC_REQ_MASK_B] = "reg_hwccf_apsrc_req_mask_b",
	[PW_REG_HWCCF_DDREN_REQ_MASK_B] = "reg_hwccf_ddren_req_mask_b",

	/* SPM_SRC_MASK_8 */
	[PW_REG_HWCCF_EMI_REQ_MASK_B] = "reg_hwccf_emi_req_mask_b",
	[PW_REG_HWCCF_INFRA_REQ_MASK_B] = "reg_hwccf_infra_req_mask_b",
	[PW_REG_HWCCF_PMIC_REQ_MASK_B] = "reg_hwccf_pmic_req_mask_b",
	[PW_REG_HWCCF_SRCCLKENA_MASK_B] = "reg_hwccf_srcclkena_mask_b",
	[PW_REG_HWCCF_VCORE_REQ_MASK_B] = "reg_hwccf_vcore_req_mask_b",
	[PW_REG_HWCCF_VRF18_REQ_MASK_B] = "reg_hwccf_vrf18_req_mask_b",
	[PW_REG_IMG_APSRC_REQ_MASK_B] = "reg_img_apsrc_req_mask_b",
	[PW_REG_IMG_DDREN_REQ_MASK_B] = "reg_img_ddren_req_mask_b",
	[PW_REG_IMG_EMI_REQ_MASK_B] = "reg_img_emi_req_mask_b",
	[PW_REG_IMG_INFRA_REQ_MASK_B] = "reg_img_infra_req_mask_b",
	[PW_REG_IMG_PMIC_REQ_MASK_B] = "reg_img_pmic_req_mask_b",
	[PW_REG_IMG_SRCCLKENA_MASK_B] = "reg_img_srcclkena_mask_b",
	[PW_REG_IMG_VCORE_REQ_MASK_B] = "reg_img_vcore_req_mask_b",
	[PW_REG_IMG_VRF18_REQ_MASK_B] = "reg_img_vrf18_req_mask_b",
	[PW_REG_INFRASYS_APSRC_REQ_MASK_B] = "reg_infrasys_apsrc_req_mask_b",
	[PW_REG_INFRASYS_DDREN_REQ_MASK_B] = "reg_infrasys_ddren_req_mask_b",
	[PW_REG_INFRASYS_EMI_REQ_MASK_B] = "reg_infrasys_emi_req_mask_b",
	[PW_REG_INFRASYS_INFRA_REQ_MASK_B] = "reg_infrasys_infra_req_mask_b",
	[PW_REG_INFRASYS_VRF18_REQ_MASK_B] = "reg_infrasys_vrf18_req_mask_b",
	[PW_REG_IPIC_INFRA_REQ_MASK_B] = "reg_ipic_infra_req_mask_b",
	[PW_REG_IPIC_VRF18_REQ_MASK_B] = "reg_ipic_vrf18_req_mask_b",
	[PW_REG_MCU_AXI_APSRC_REQ_MASK_B] = "reg_mcu_axi_apsrc_req_mask_b",
	[PW_REG_MCU_AXI_DDREN_REQ_MASK_B] = "reg_mcu_axi_ddren_req_mask_b",
	[PW_REG_MCU_AXI_EMI_REQ_MASK_B] = "reg_mcu_axi_emi_req_mask_b",
	[PW_REG_MCU_AXI_INFRA_REQ_MASK_B] = "reg_mcu_axi_infra_req_mask_b",
	[PW_REG_MCU_AXI_PMIC_REQ_MASK_B] = "reg_mcu_axi_pmic_req_mask_b",

	/* SPM_SRC_MASK_9 */
	[PW_REG_MCU_AXI_SRCCLKENA_MASK_B] = "reg_mcu_axi_srcclkena_mask_b",
	[PW_REG_MCU_AXI_VCORE_REQ_MASK_B] = "reg_mcu_axi_vcore_req_mask_b",
	[PW_REG_MCU_AXI_VRF18_REQ_MASK_B] = "reg_mcu_axi_vrf18_req_mask_b",
	[PW_REG_MCU_CHI_APSRC_REQ_MASK_B] = "reg_mcu_chi_apsrc_req_mask_b",
	[PW_REG_MCU_CHI_DDREN_REQ_MASK_B] = "reg_mcu_chi_ddren_req_mask_b",
	[PW_REG_MCU_CHI_EMI_REQ_MASK_B] = "reg_mcu_chi_emi_req_mask_b",
	[PW_REG_MD_APSRC_REQ_MASK_B] = "reg_md_apsrc_req_mask_b",
	[PW_REG_MD_DDREN_REQ_MASK_B] = "reg_md_ddren_req_mask_b",
	[PW_REG_MD_EMI_REQ_MASK_B] = "reg_md_emi_req_mask_b",
	[PW_REG_MD_INFRA_REQ_MASK_B] = "reg_md_infra_req_mask_b",
	[PW_REG_MD_PMIC_REQ_MASK_B] = "reg_md_pmic_req_mask_b",
	[PW_REG_MD_SRCCLKENA_MASK_B] = "reg_md_srcclkena_mask_b",
	[PW_REG_MD_SRCCLKENA1_MASK_B] = "reg_md_srcclkena1_mask_b",
	[PW_REG_MD_VCORE_REQ_MASK_B] = "reg_md_vcore_req_mask_b",
	[PW_REG_MD_VRF18_REQ_MASK_B] = "reg_md_vrf18_req_mask_b",
	[PW_REG_MM_PROC_APSRC_REQ_MASK_B] = "reg_mm_proc_apsrc_req_mask_b",
	[PW_REG_MM_PROC_DDREN_REQ_MASK_B] = "reg_mm_proc_ddren_req_mask_b",
	[PW_REG_MM_PROC_EMI_REQ_MASK_B] = "reg_mm_proc_emi_req_mask_b",
	[PW_REG_MM_PROC_INFRA_REQ_MASK_B] = "reg_mm_proc_infra_req_mask_b",
	[PW_REG_MM_PROC_PMIC_REQ_MASK_B] = "reg_mm_proc_pmic_req_mask_b",
	[PW_REG_MM_PROC_SRCCLKENA_MASK_B] = "reg_mm_proc_srcclkena_mask_b",
	[PW_REG_MM_PROC_VRF18_REQ_MASK_B] = "reg_mm_proc_vrf18_req_mask_b",
	[PW_REG_MMINFRA_APSRC_REQ_MASK_B] = "reg_mminfra_apsrc_req_mask_b",
	[PW_REG_MMINFRA_DDREN_REQ_MASK_B] = "reg_mminfra_ddren_req_mask_b",
	[PW_REG_MMINFRA_EMI_REQ_MASK_B] = "reg_mminfra_emi_req_mask_b",
	[PW_REG_MMINFRA_INFRA_REQ_MASK_B] = "reg_mminfra_infra_req_mask_b",
	[PW_REG_MMINFRA_PMIC_REQ_MASK_B] = "reg_mminfra_pmic_req_mask_b",
	[PW_REG_MMINFRA_SRCCLKENA_MASK_B] = "reg_mminfra_srcclkena_mask_b",
	[PW_REG_MMINFRA_VRF18_REQ_MASK_B] = "reg_mminfra_vrf18_req_mask_b",
	[PW_REG_MML0_APSRC_REQ_MASK_B] = "reg_mml0_apsrc_req_mask_b",
	[PW_REG_MML0_DDREN_REQ_MASK_B] = "reg_mml0_ddren_req_mask_b",
	[PW_REG_MML0_EMI_REQ_MASK_B] = "reg_mml0_emi_req_mask_b",

	/* SPM_SRC_MASK_10 */
	[PW_REG_MML0_INFRA_REQ_MASK_B] = "reg_mml0_infra_req_mask_b",
	[PW_REG_MML0_PMIC_REQ_MASK_B] = "reg_mml0_pmic_req_mask_b",
	[PW_REG_MML0_SRCCLKENA_MASK_B] = "reg_mml0_srcclkena_mask_b",
	[PW_REG_MML0_VRF18_REQ_MASK_B] = "reg_mml0_vrf18_req_mask_b",
	[PW_REG_MML1_APSRC_REQ_MASK_B] = "reg_mml1_apsrc_req_mask_b",
	[PW_REG_MML1_DDREN_REQ_MASK_B] = "reg_mml1_ddren_req_mask_b",
	[PW_REG_MML1_EMI_REQ_MASK_B] = "reg_mml1_emi_req_mask_b",
	[PW_REG_MML1_INFRA_REQ_MASK_B] = "reg_mml1_infra_req_mask_b",
	[PW_REG_MML1_PMIC_REQ_MASK_B] = "reg_mml1_pmic_req_mask_b",
	[PW_REG_MML1_SRCCLKENA_MASK_B] = "reg_mml1_srcclkena_mask_b",
	[PW_REG_MML1_VRF18_REQ_MASK_B] = "reg_mml1_vrf18_req_mask_b",
	[PW_REG_OVL0_APSRC_REQ_MASK_B] = "reg_ovl0_apsrc_req_mask_b",
	[PW_REG_OVL0_DDREN_REQ_MASK_B] = "reg_ovl0_ddren_req_mask_b",
	[PW_REG_OVL0_EMI_REQ_MASK_B] = "reg_ovl0_emi_req_mask_b",
	[PW_REG_OVL0_INFRA_REQ_MASK_B] = "reg_ovl0_infra_req_mask_b",
	[PW_REG_OVL0_PMIC_REQ_MASK_B] = "reg_ovl0_pmic_req_mask_b",
	[PW_REG_OVL0_SRCCLKENA_MASK_B] = "reg_ovl0_srcclkena_mask_b",
	[PW_REG_OVL0_VRF18_REQ_MASK_B] = "reg_ovl0_vrf18_req_mask_b",
	[PW_REG_OVL1_APSRC_REQ_MASK_B] = "reg_ovl1_apsrc_req_mask_b",
	[PW_REG_OVL1_DDREN_REQ_MASK_B] = "reg_ovl1_ddren_req_mask_b",
	[PW_REG_OVL1_EMI_REQ_MASK_B] = "reg_ovl1_emi_req_mask_b",
	[PW_REG_OVL1_INFRA_REQ_MASK_B] = "reg_ovl1_infra_req_mask_b",
	[PW_REG_OVL1_PMIC_REQ_MASK_B] = "reg_ovl1_pmic_req_mask_b",
	[PW_REG_OVL1_SRCCLKENA_MASK_B] = "reg_ovl1_srcclkena_mask_b",
	[PW_REG_OVL1_VRF18_REQ_MASK_B] = "reg_ovl1_vrf18_req_mask_b",
	[PW_REG_PCIE0_APSRC_REQ_MASK_B] = "reg_pcie0_apsrc_req_mask_b",

	/* SPM_SRC_MASK_11 */
	[PW_REG_PCIE0_DDREN_REQ_MASK_B] = "reg_pcie0_ddren_req_mask_b",
	[PW_REG_PCIE0_EMI_REQ_MASK_B] = "reg_pcie0_emi_req_mask_b",
	[PW_REG_PCIE0_INFRA_REQ_MASK_B] = "reg_pcie0_infra_req_mask_b",
	[PW_REG_PCIE0_PMIC_REQ_MASK_B] = "reg_pcie0_pmic_req_mask_b",
	[PW_REG_PCIE0_SRCCLKENA_MASK_B] = "reg_pcie0_srcclkena_mask_b",
	[PW_REG_PCIE0_VCORE_REQ_MASK_B] = "reg_pcie0_vcore_req_mask_b",
	[PW_REG_PCIE0_VRF18_REQ_MASK_B] = "reg_pcie0_vrf18_req_mask_b",
	[PW_REG_PERISYS_APSRC_REQ_MASK_B] = "reg_perisys_apsrc_req_mask_b",
	[PW_REG_PERISYS_DDREN_REQ_MASK_B] = "reg_perisys_ddren_req_mask_b",
	[PW_REG_PERISYS_EMI_REQ_MASK_B] = "reg_perisys_emi_req_mask_b",
	[PW_REG_PERISYS_INFRA_REQ_MASK_B] = "reg_perisys_infra_req_mask_b",
	[PW_REG_PERISYS_PMIC_REQ_MASK_B] = "reg_perisys_pmic_req_mask_b",
	[PW_REG_PERISYS_SRCCLKENA_MASK_B] = "reg_perisys_srcclkena_mask_b",
	[PW_REG_PERISYS_VCORE_REQ_MASK_B] = "reg_perisys_vcore_req_mask_b",
	[PW_REG_PERISYS_VRF18_REQ_MASK_B] = "reg_perisys_vrf18_req_mask_b",
	[PW_REG_SCP_APSRC_REQ_MASK_B] = "reg_scp_apsrc_req_mask_b",
	[PW_REG_SCP_DDREN_REQ_MASK_B] = "reg_scp_ddren_req_mask_b",
	[PW_REG_SCP_EMI_REQ_MASK_B] = "reg_scp_emi_req_mask_b",
	[PW_REG_SCP_INFRA_REQ_MASK_B] = "reg_scp_infra_req_mask_b",
	[PW_REG_SCP_PMIC_REQ_MASK_B] = "reg_scp_pmic_req_mask_b",
	[PW_REG_SCP_SRCCLKENA_MASK_B] = "reg_scp_srcclkena_mask_b",
	[PW_REG_SCP_VCORE_REQ_MASK_B] = "reg_scp_vcore_req_mask_b",
	[PW_REG_SCP_VRF18_REQ_MASK_B] = "reg_scp_vrf18_req_mask_b",
	[PW_REG_SPU_HWROT_APSRC_REQ_MASK_B] = "reg_spu_hwrot_apsrc_req_mask_b",
	[PW_REG_SPU_HWROT_DDREN_REQ_MASK_B] = "reg_spu_hwrot_ddren_req_mask_b",
	[PW_REG_SPU_HWROT_EMI_REQ_MASK_B] = "reg_spu_hwrot_emi_req_mask_b",
	[PW_REG_SPU_HWROT_INFRA_REQ_MASK_B] = "reg_spu_hwrot_infra_req_mask_b",
	[PW_REG_SPU_HWROT_PMIC_REQ_MASK_B] = "reg_spu_hwrot_pmic_req_mask_b",
	[PW_REG_SPU_HWROT_SRCCLKENA_MASK_B] = "reg_spu_hwrot_srcclkena_mask_b",
	[PW_REG_SPU_HWROT_VRF18_REQ_MASK_B] = "reg_spu_hwrot_vrf18_req_mask_b",
	[PW_REG_SPU_ISE_APSRC_REQ_MASK_B] = "reg_spu_ise_apsrc_req_mask_b",
	[PW_REG_SPU_ISE_DDREN_REQ_MASK_B] = "reg_spu_ise_ddren_req_mask_b",

	/* SPM_SRC_MASK_12 */
	[PW_REG_SPU_ISE_EMI_REQ_MASK_B] = "reg_spu_ise_emi_req_mask_b",
	[PW_REG_SPU_ISE_INFRA_REQ_MASK_B] = "reg_spu_ise_infra_req_mask_b",
	[PW_REG_SPU_ISE_PMIC_REQ_MASK_B] = "reg_spu_ise_pmic_req_mask_b",
	[PW_REG_SPU_ISE_SRCCLKENA_MASK_B] = "reg_spu_ise_srcclkena_mask_b",
	[PW_REG_SPU_ISE_VRF18_REQ_MASK_B] = "reg_spu_ise_vrf18_req_mask_b",
	[PW_REG_SRCCLKENI_INFRA_REQ_MASK_B] = "reg_srcclkeni_infra_req_mask_b",
	[PW_REG_SRCCLKENI_PMIC_REQ_MASK_B] = "reg_srcclkeni_pmic_req_mask_b",
	[PW_REG_SRCCLKENI_SRCCLKENA_MASK_B] = "reg_srcclkeni_srcclkena_mask_b",
	[PW_REG_SSPM_APSRC_REQ_MASK_B] = "reg_sspm_apsrc_req_mask_b",
	[PW_REG_SSPM_DDREN_REQ_MASK_B] = "reg_sspm_ddren_req_mask_b",
	[PW_REG_SSPM_EMI_REQ_MASK_B] = "reg_sspm_emi_req_mask_b",
	[PW_REG_SSPM_INFRA_REQ_MASK_B] = "reg_sspm_infra_req_mask_b",
	[PW_REG_SSPM_PMIC_REQ_MASK_B] = "reg_sspm_pmic_req_mask_b",
	[PW_REG_SSPM_SRCCLKENA_MASK_B] = "reg_sspm_srcclkena_mask_b",
	[PW_REG_SSPM_VCORE_REQ_MASK_B] = "reg_sspm_vcore_req_mask_b",
	[PW_REG_SSPM_VRF18_REQ_MASK_B] = "reg_sspm_vrf18_req_mask_b",
	[PW_REG_SSRSYS_APSRC_REQ_MASK_B] = "reg_ssrsys_apsrc_req_mask_b",
	[PW_REG_SSRSYS_DDREN_REQ_MASK_B] = "reg_ssrsys_ddren_req_mask_b",
	[PW_REG_SSRSYS_EMI_REQ_MASK_B] = "reg_ssrsys_emi_req_mask_b",
	[PW_REG_SSRSYS_INFRA_REQ_MASK_B] = "reg_ssrsys_infra_req_mask_b",
	[PW_REG_SSRSYS_PMIC_REQ_MASK_B] = "reg_ssrsys_pmic_req_mask_b",
	[PW_REG_SSRSYS_SRCCLKENA_MASK_B] = "reg_ssrsys_srcclkena_mask_b",
	[PW_REG_SSRSYS_VRF18_REQ_MASK_B] = "reg_ssrsys_vrf18_req_mask_b",
	[PW_REG_GCE_D2_APSRC_REQ_MASK_B] = "reg_gce_d2_apsrc_req_mask_b",
	[PW_REG_GCE_D2_DDREN_REQ_MASK_B] = "reg_gce_d2_ddren_req_mask_b",
	[PW_REG_GCE_D2_EMI_REQ_MASK_B] = "reg_gce_d2_emi_req_mask_b",

	/* SPM_SRC_MASK_13 */
	[PW_REG_UFS_APSRC_REQ_MASK_B] = "reg_ufs_apsrc_req_mask_b",
	[PW_REG_UFS_DDREN_REQ_MASK_B] = "reg_ufs_ddren_req_mask_b",
	[PW_REG_UFS_EMI_REQ_MASK_B] = "reg_ufs_emi_req_mask_b",
	[PW_REG_UFS_INFRA_REQ_MASK_B] = "reg_ufs_infra_req_mask_b",
	[PW_REG_UFS_PMIC_REQ_MASK_B] = "reg_ufs_pmic_req_mask_b",
	[PW_REG_UFS_SRCCLKENA_MASK_B] = "reg_ufs_srcclkena_mask_b",
	[PW_REG_UFS_VCORE_REQ_MASK_B] = "reg_ufs_vcore_req_mask_b",
	[PW_REG_UFS_VRF18_REQ_MASK_B] = "reg_ufs_vrf18_req_mask_b",
	[PW_REG_VDEC_APSRC_REQ_MASK_B] = "reg_vdec_apsrc_req_mask_b",
	[PW_REG_VDEC_DDREN_REQ_MASK_B] = "reg_vdec_ddren_req_mask_b",
	[PW_REG_VDEC_EMI_REQ_MASK_B] = "reg_vdec_emi_req_mask_b",
	[PW_REG_VENC_APSRC_REQ_MASK_B] = "reg_venc_apsrc_req_mask_b",
	[PW_REG_VENC_DDREN_REQ_MASK_B] = "reg_venc_ddren_req_mask_b",
	[PW_REG_VENC_EMI_REQ_MASK_B] = "reg_venc_emi_req_mask_b",
	[PW_REG_MCUPLL0_26M_REQ_SRCCLKENA_MASK_B] = "reg_mcupll0_26m_req_srcclkena_mask_b",
	[PW_REG_MCUPLL1_26M_REQ_SRCCLKENA_MASK_B] = "reg_mcupll1_26m_req_srcclkena_mask_b",
};

struct subsys_req plat_subsys_req[] = {
	{"conn", SPM_REQ_STA_4, (0xFF << 5), 0, 0, 0},
	{"disp", SPM_REQ_STA_4, (0x3FFF << 13), 0, 0, 0},
	{"scp", SPM_REQ_STA_10, (0xFF << 15), 0, 0, 0},
	{"adsp", SPM_REQ_STA_0, (0xFF << 17), 0, 0, 0},
	{"ufs", SPM_REQ_STA_11, (0x7 << 29), SPM_REQ_STA_12, 0x1F, 0},
	{"apu", SPM_REQ_STA_0, (0xFF << 9), 0, 0, 0},
	{"perisys", SPM_REQ_STA_10, (0xFF << 7), 0, 0, 0},
	{"srclkeni", SPM_REQ_STA_11, (0x3F << 5), 0, 0, 0},
	{"spm", SPM_SRC_REQ, 0x18F6, 0, 0, 0},
};

struct logger_timer {
	struct lpm_timer tm;
	unsigned int fired;
};
#define	STATE_NUM	10
#define	STATE_NAME_SIZE	15
struct logger_fired_info {
	unsigned int fired;
	unsigned int state_index;
	char state_name[STATE_NUM][STATE_NAME_SIZE];
	int fired_index;
};

static struct lpm_spm_wake_status wakesrc;

static struct lpm_log_helper log_help = {
	.wakesrc = &wakesrc,
	.cur = 0,
	.prev = 0,
};

static unsigned int lpm_get_last_suspend_wakesrc(void)
{
	struct lpm_spm_wake_status *wakesrc = log_help.wakesrc;

	return wakesrc->r12_last_suspend;
}


static int lpm_get_common_status(void)
{
	struct lpm_log_helper *help = &log_help;

	if (!help->wakesrc || !lpm_spm_base)
		return -EINVAL;

	help->wakesrc->debug_flag2 = plat_mmio_read(PCM_WDT_LATCH_SPARE_2);
	help->wakesrc->common_cnt0 = plat_mmio_read(SPM_SW_RSV_0);
	help->wakesrc->common_cnt1 = plat_mmio_read(PCM_WDT_LATCH_SPARE_9);

	help->wakesrc->req_sta0 = plat_mmio_read(SPM_REQ_STA_0);
	help->wakesrc->req_sta1 = plat_mmio_read(SPM_REQ_STA_1);
	help->wakesrc->req_sta2 = plat_mmio_read(SPM_REQ_STA_2);
	help->wakesrc->req_sta3 = plat_mmio_read(SPM_REQ_STA_3);
	help->wakesrc->req_sta4 = plat_mmio_read(SPM_REQ_STA_4);
	help->wakesrc->req_sta5 = plat_mmio_read(SPM_REQ_STA_5);
	help->wakesrc->req_sta6 = plat_mmio_read(SPM_REQ_STA_6);
	help->wakesrc->req_sta7 = plat_mmio_read(SPM_REQ_STA_7);
	help->wakesrc->req_sta8 = plat_mmio_read(SPM_REQ_STA_8);
	help->wakesrc->req_sta9 = plat_mmio_read(SPM_REQ_STA_9);
	help->wakesrc->req_sta10 = plat_mmio_read(SPM_REQ_STA_10);
	help->wakesrc->req_sta11 = plat_mmio_read(SPM_REQ_STA_11);
	help->wakesrc->req_sta12 = plat_mmio_read(SPM_REQ_STA_12);

	return 0;
}

static int lpm_log_common_info(void)
{
	struct lpm_spm_wake_status *wakesrc = log_help.wakesrc;
#define LOG_BUF_SIZE	256
	char log_buf[LOG_BUF_SIZE] = { 0 };
	int log_size = 0;

	lpm_get_common_status();
	log_size += scnprintf(log_buf + log_size,
			LOG_BUF_SIZE - log_size,
			"Common: debug_flag = 0x%x, cnt = 0x%x 0x%x, ",
			wakesrc->debug_flag2, wakesrc->common_cnt0,
			wakesrc->common_cnt1);

	log_size += scnprintf(log_buf + log_size,
			LOG_BUF_SIZE - log_size,
			"req_sta =  0x%x 0x%x 0x%x 0x%x | 0x%x 0x%x 0x%x 0x%x | ",
			wakesrc->req_sta0, wakesrc->req_sta1,
			wakesrc->req_sta2, wakesrc->req_sta3,
			wakesrc->req_sta4, wakesrc->req_sta5,
			wakesrc->req_sta6, wakesrc->req_sta7);

	log_size += scnprintf(log_buf + log_size,
			LOG_BUF_SIZE - log_size,
			"0x%x 0x%x 0x%x 0x%x | 0x%x\n",
			wakesrc->req_sta8, wakesrc->req_sta9,
			wakesrc->req_sta10, wakesrc->req_sta11,
			wakesrc->req_sta12);

	pr_info("[name:spm&][SPM] %s", log_buf);

	return 0;
}

static int lpm_get_wakeup_status(void)
{
	struct lpm_log_helper *help = &log_help;

	if (!help->wakesrc || !lpm_spm_base)
		return -EINVAL;

	help->wakesrc->r12 = plat_mmio_read(SPM_BK_WAKE_EVENT);
	help->wakesrc->r12_ext = plat_mmio_read(SPM_WAKEUP_STA);
	help->wakesrc->raw_sta = plat_mmio_read(SPM_WAKEUP_STA);
	help->wakesrc->raw_ext_sta = plat_mmio_read(SPM_WAKEUP_EXT_STA);
	help->wakesrc->md32pcm_wakeup_sta = plat_mmio_read(MD32PCM_WAKEUP_STA);
	help->wakesrc->md32pcm_event_sta = plat_mmio_read(MD32PCM_EVENT_STA);

	help->wakesrc->src_req = plat_mmio_read(SPM_SRC_REQ);

	/* backup of SPM_WAKEUP_MISC */
	help->wakesrc->wake_misc = plat_mmio_read(SPM_BK_WAKE_MISC);

	/* get sleep time */
	/* backup of PCM_TIMER_OUT */
	help->wakesrc->timer_out = plat_mmio_read(SPM_BK_PCM_TIMER);

	/* get other SYS and co-clock status */
	help->wakesrc->r13 = plat_mmio_read(MD32PCM_SCU_STA0);
	help->wakesrc->req_sta0 = plat_mmio_read(SPM_REQ_STA_0);
	help->wakesrc->req_sta1 = plat_mmio_read(SPM_REQ_STA_1);
	help->wakesrc->req_sta2 = plat_mmio_read(SPM_REQ_STA_2);
	help->wakesrc->req_sta3 = plat_mmio_read(SPM_REQ_STA_3);
	help->wakesrc->req_sta4 = plat_mmio_read(SPM_REQ_STA_4);
	help->wakesrc->req_sta5 = plat_mmio_read(SPM_REQ_STA_5);
	help->wakesrc->req_sta6 = plat_mmio_read(SPM_REQ_STA_6);
	help->wakesrc->req_sta7 = plat_mmio_read(SPM_REQ_STA_7);
	help->wakesrc->req_sta8 = plat_mmio_read(SPM_REQ_STA_8);
	help->wakesrc->req_sta9 = plat_mmio_read(SPM_REQ_STA_9);
	help->wakesrc->req_sta10 = plat_mmio_read(SPM_REQ_STA_10);
	help->wakesrc->req_sta11 = plat_mmio_read(SPM_REQ_STA_11);
	help->wakesrc->req_sta12 = plat_mmio_read(SPM_REQ_STA_12);

	/* get HW CG check status */
	help->wakesrc->cg_check_sta =
	(((plat_mmio_read(SPM_REQ_STA_3) >> SPM_HW_CG_CHECK_SHIFT_0) & SPM_HW_CG_CHECK_MASK_0) |
	((plat_mmio_read(SPM_REQ_STA_4) & SPM_HW_CG_CHECK_MASK_1) << SPM_HW_CG_CHECK_SHIFT_1));

	/* get debug flag for PCM execution check */
	help->wakesrc->debug_flag = plat_mmio_read(PCM_WDT_LATCH_SPARE_0);
	help->wakesrc->debug_flag1 = plat_mmio_read(PCM_WDT_LATCH_SPARE_1);

	/* get backup SW flag status */
	help->wakesrc->b_sw_flag0 = plat_mmio_read(SPM_SW_RSV_7);
	help->wakesrc->b_sw_flag1 = plat_mmio_read(SPM_SW_RSV_8);

	help->wakesrc->sw_rsv_0 = plat_mmio_read(SPM_SW_RSV_0);
	help->wakesrc->sw_rsv_1 = plat_mmio_read(SPM_SW_RSV_1);
	help->wakesrc->sw_rsv_2 = plat_mmio_read(SPM_SW_RSV_2);
	help->wakesrc->sw_rsv_3 = plat_mmio_read(SPM_SW_RSV_3);
	help->wakesrc->sw_rsv_4 = plat_mmio_read(SPM_SW_RSV_4);
	help->wakesrc->sw_rsv_5 = plat_mmio_read(SPM_SW_RSV_5);
	help->wakesrc->sw_rsv_6 = plat_mmio_read(SPM_SW_RSV_6);

	help->wakesrc->debug_spare2 = plat_mmio_read(PCM_WDT_LATCH_SPARE_2);
	help->wakesrc->debug_spare3 = plat_mmio_read(PCM_WDT_LATCH_SPARE_3);
	help->wakesrc->debug_spare4 = plat_mmio_read(PCM_WDT_LATCH_SPARE_4);
	help->wakesrc->debug_spare5 = plat_mmio_read(PCM_WDT_LATCH_SPARE_5);
	help->wakesrc->debug_spare6 = plat_mmio_read(PCM_WDT_LATCH_SPARE_6);
	help->wakesrc->debug_spare7 = plat_mmio_read(PCM_WDT_LATCH_SPARE_7);
	help->wakesrc->debug_spare8 = plat_mmio_read(PCM_WDT_LATCH_SPARE_8);
	help->wakesrc->debug_spare9 = plat_mmio_read(PCM_WDT_LATCH_SPARE_9);

	/* get ISR status */
	help->wakesrc->isr = plat_mmio_read(SPM_IRQ_STA);

	/* get SW flag status */
	help->wakesrc->sw_flag0 = plat_mmio_read(SPM_SW_FLAG_0);
	help->wakesrc->sw_flag1 = plat_mmio_read(SPM_SW_FLAG_1);

	/* get CLK SETTLE */
	help->wakesrc->clk_settle = plat_mmio_read(SPM_CLK_SETTLE);

	return 0;
}

static void lpm_save_sleep_info(void)
{
}

static void suspend_show_detailed_wakeup_reason
	(struct lpm_spm_wake_status *wakesta)
{
	unsigned long isr_num;

	if (wakesta->r12 == 0) {
		isr_num = lpm_smc_spm_dbg(MT_SPM_DBG_SMC_SPM_EL1, MT_LPM_SMC_ACT_GET, 0, 0);
		pr_info("[name:spm&][SPM] Wake up by none, pending isr number = 0x%lx\n", isr_num);
	}
}

static int lpm_show_message(int type, const char *prefix, void *data)
{
	struct lpm_spm_wake_status *wakesrc = log_help.wakesrc;

#undef LOG_BUF_SIZE
	#define LOG_BUF_SIZE		256
	/* FIXME: check log buffer size */
	#define LOG_BUF_OUT_SZ		1024
	#define IS_WAKE_MISC(x)	(wakesrc->wake_misc & x)
	#define IS_LOGBUF(ptr, newstr) \
		((strlen(ptr) + strlen(newstr)) < LOG_BUF_SIZE)

	unsigned int spm_26M_off_pct = 0;
	unsigned int spm_vcore_off_pct = 0;
	char buf[LOG_BUF_SIZE] = { 0 };
	char log_buf[LOG_BUF_OUT_SZ] = { 0 };
	char *local_ptr = NULL;
	int i = 0, log_size = 0, log_type = 0;
	unsigned int wr = WR_UNKNOWN;
	unsigned int abort = 0;
	const char *scenario = prefix ?: "UNKNOWN";

	log_type = ((struct lpm_issuer *)data)->log_type;

	if (log_type == LOG_MCUSYS_NOT_OFF) {
		pr_info("[name:spm&][SPM] %s didn't enter mcusys off, mcusys off cnt is no update\n",
					scenario);
		wr =  WR_ABORT;

		goto end;
	}

	if (wakesrc->r12 & R12_TWAM_PMSR_DVFSRC) {
		if (IS_WAKE_MISC(WAKE_MISC_SRCLKEN_RC_ERR_INT)) {
			local_ptr = " SRCLKEN_RC_ERR_INT";
			if (IS_LOGBUF(buf, local_ptr))
				strncat(buf, local_ptr,
					strlen(local_ptr));
			wr = WR_SPM_ACK_CHK;
		}
		if (IS_WAKE_MISC(WAKE_MISC_SPM_TIMEOUT_WAKEUP_0)) {
			local_ptr = " SPM_TIMEOUT_WAKEUP_0";
			if (IS_LOGBUF(buf, local_ptr))
				strncat(buf, local_ptr,
					strlen(local_ptr));
			wr = WR_SPM_ACK_CHK;
		}
		if (IS_WAKE_MISC(WAKE_MISC_SPM_TIMEOUT_WAKEUP_1)) {
			local_ptr = " SPM_TIMEOUT_WAKEUP_1";
			if (IS_LOGBUF(buf, local_ptr))
				strncat(buf, local_ptr,
					strlen(local_ptr));
			wr = WR_SPM_ACK_CHK;
		}
		if (IS_WAKE_MISC(WAKE_MISC_SPM_TIMEOUT_WAKEUP_2)) {
			local_ptr = " SPM_TIMEOUT_WAKEUP_2";
			if (IS_LOGBUF(buf, local_ptr))
				strncat(buf, local_ptr,
					strlen(local_ptr));
			wr = WR_SPM_ACK_CHK;
		}
		if (IS_WAKE_MISC(WAKE_MISC_DVFSRC_IRQ)) {
			local_ptr = " DVFSRC";
			if (IS_LOGBUF(buf, local_ptr))
				strncat(buf, local_ptr,
					strlen(local_ptr));
			wr = WR_DVFSRC;
		}
		if (IS_WAKE_MISC(WAKE_MISC_TWAM_IRQ_B)) {
			local_ptr = " TWAM";
			if (IS_LOGBUF(buf, local_ptr))
				strncat(buf, local_ptr,
					strlen(local_ptr));
			wr = WR_TWAM;
		}
		if (IS_WAKE_MISC(WAKE_MISC_SPM_ACK_CHK_WAKEUP_0)) {
			local_ptr = " SPM_ACK_CHK";
			if (IS_LOGBUF(buf, local_ptr))
				strncat(buf, local_ptr,
					strlen(local_ptr));
			wr = WR_SPM_ACK_CHK;
		}
		if (IS_WAKE_MISC(WAKE_MISC_SPM_ACK_CHK_WAKEUP_1)) {
			local_ptr = " SPM_ACK_CHK";
			if (IS_LOGBUF(buf, local_ptr))
				strncat(buf, local_ptr,
					strlen(local_ptr));
			wr = WR_SPM_ACK_CHK;
		}
		if (IS_WAKE_MISC(WAKE_MISC_SPM_ACK_CHK_WAKEUP_2)) {
			local_ptr = " SPM_ACK_CHK";
			if (IS_LOGBUF(buf, local_ptr))
				strncat(buf, local_ptr,
					strlen(local_ptr));
			wr = WR_SPM_ACK_CHK;
		}
		if (IS_WAKE_MISC(WAKE_MISC_SPM_ACK_CHK_WAKEUP_3)) {
			local_ptr = " SPM_ACK_CHK";
			if (IS_LOGBUF(buf, local_ptr))
				strncat(buf, local_ptr,
					strlen(local_ptr));
			wr = WR_SPM_ACK_CHK;
		}
		if (IS_WAKE_MISC(WAKE_MISC_SPM_ACK_CHK_WAKEUP_ALL)) {
			local_ptr = " SPM_ACK_CHK";
			if (IS_LOGBUF(buf, local_ptr))
				strncat(buf, local_ptr,
					strlen(local_ptr));
			wr = WR_SPM_ACK_CHK;
		}
		if (IS_WAKE_MISC(WAKE_MISC_VLP_BUS_TIMEOUT_IRQ)) {
			local_ptr = " VLP_BUS_TIMEOUT_IRQ";
			if (IS_LOGBUF(buf, local_ptr))
				strncat(buf, local_ptr,
					strlen(local_ptr));
			wr = WR_SPM_ACK_CHK;
		}
		if (IS_WAKE_MISC(WAKE_MISC_PMIC_EINT_OUT)) {
			local_ptr = " PMIC_EINT_OUT";
			if (IS_LOGBUF(buf, local_ptr))
				strncat(buf, local_ptr,
					strlen(local_ptr));
			wr = WR_SPM_ACK_CHK;
		}
		if (IS_WAKE_MISC(WAKE_MISC_PMIC_IRQ_ACK)) {
			local_ptr = " PMIC_IRQ_ACK";
			if (IS_LOGBUF(buf, local_ptr))
				strncat(buf, local_ptr,
					strlen(local_ptr));
			wr = WR_SPM_ACK_CHK;
		}
		if (IS_WAKE_MISC(WAKE_MISC_PMIC_SCP_IRQ)) {
			local_ptr = " PMIC_SCP_IRQ";
			if (IS_LOGBUF(buf, local_ptr))
				strncat(buf, local_ptr,
					strlen(local_ptr));
			wr = WR_SPM_ACK_CHK;
		}
	}
	for (i = 0; i < 32; i++) {
		if (wakesrc->r12 & (1U << i)) {
			if (IS_LOGBUF(buf, wakesrc_str[i]))
				strncat(buf, wakesrc_str[i],
					strlen(wakesrc_str[i]));

			wr = WR_WAKE_SRC;
		}
	}
	WARN_ON(strlen(buf) >= LOG_BUF_SIZE);

	log_size += scnprintf(log_buf + log_size,
		LOG_BUF_OUT_SZ - log_size,
		"%s wake up by %s, timer_out = %u, r13 = 0x%x, debug_flag = 0x%x 0x%x, ",
		scenario, buf, wakesrc->timer_out, wakesrc->r13,
		wakesrc->debug_flag, wakesrc->debug_flag1);

	log_size += scnprintf(log_buf + log_size,
		LOG_BUF_OUT_SZ - log_size,
		"r12 = 0x%x, r12_ext = 0x%x, raw_sta = 0x%x 0x%x 0x%x, idle_sta = 0x%x, ",
		wakesrc->r12, wakesrc->r12_ext,
		wakesrc->raw_sta,
		wakesrc->md32pcm_wakeup_sta,
		wakesrc->md32pcm_event_sta,
		wakesrc->idle_sta);

	log_size += scnprintf(log_buf + log_size,
		LOG_BUF_OUT_SZ - log_size,
		"req_sta =  0x%x 0x%x 0x%x 0x%x | 0x%x 0x%x 0x%x 0x%x | 0x%x 0x%x 0x%x 0x%x | 0x%x, ",
		wakesrc->req_sta0, wakesrc->req_sta1, wakesrc->req_sta2,
		wakesrc->req_sta3, wakesrc->req_sta4, wakesrc->req_sta5,
		wakesrc->req_sta6, wakesrc->req_sta7, wakesrc->req_sta8,
		wakesrc->req_sta9, wakesrc->req_sta10, wakesrc->req_sta11,
		wakesrc->req_sta12);

	log_size += scnprintf(log_buf + log_size,
		LOG_BUF_OUT_SZ - log_size,
		"spm_src_req = 0x%x, ",
		wakesrc->src_req);

	log_size += scnprintf(log_buf + log_size,
		LOG_BUF_OUT_SZ - log_size,
		"cg_check_sta = 0x%x, isr = 0x%x, sw_rsv = 0x%x 0x%x 0x%x 0x%x | 0x%x 0x%x 0x%x, ",
		wakesrc->cg_check_sta,
		wakesrc->isr, wakesrc->sw_rsv_0, wakesrc->sw_rsv_1,
		wakesrc->sw_rsv_2, wakesrc->sw_rsv_3,
		wakesrc->sw_rsv_4, wakesrc->sw_rsv_5, wakesrc->sw_rsv_6);

	log_size += scnprintf(log_buf + log_size,
		LOG_BUF_OUT_SZ - log_size,
		"debug = 0x%x 0x%x 0x%x 0x%x | 0x%x 0x%x 0x%x 0x%x, ",
		wakesrc->debug_spare2, wakesrc->debug_spare3,
		wakesrc->debug_spare4, wakesrc->debug_spare5,
		wakesrc->debug_spare6, wakesrc->debug_spare7,
		wakesrc->debug_spare8, wakesrc->debug_spare9);

	log_size += scnprintf(log_buf + log_size,
		LOG_BUF_OUT_SZ - log_size,
		"raw_ext_sta = 0x%x, wake_misc = 0x%x, sw_flag = 0x%x 0x%x, b_sw_flag = 0x%x 0x%x, ",
		wakesrc->raw_ext_sta,
		wakesrc->wake_misc,
		wakesrc->sw_flag0, wakesrc->sw_flag1,
		wakesrc->b_sw_flag0, wakesrc->b_sw_flag1);

	log_size += scnprintf(log_buf + log_size,
		LOG_BUF_OUT_SZ - log_size,
		"clk_settle = 0x%x, ", wakesrc->clk_settle);

	if (type == LPM_ISSUER_SUSPEND && lpm_spm_base) {
		/* calculate 26M off percentage in suspend period */
		if (wakesrc->timer_out != 0) {
			spm_26M_off_pct =
				(100UL * plat_mmio_read(SPM_BK_VTCXO_DUR))
						/ wakesrc->timer_out;
			spm_vcore_off_pct =
				(100UL * plat_mmio_read(SPM_SW_RSV_4))
						/ wakesrc->timer_out;
		}
		log_size += scnprintf(log_buf + log_size,
			LOG_BUF_OUT_SZ - log_size,
			"wlk_cntcv_l = 0x%x, wlk_cntcv_h = 0x%x, 26M_off_pct = %d, vcore_off_pct = %d\n",
			plat_mmio_read(SYS_TIMER_VALUE_L),
			plat_mmio_read(SYS_TIMER_VALUE_H),
			spm_26M_off_pct, spm_vcore_off_pct);
	}

	WARN_ON(log_size >= LOG_BUF_OUT_SZ);

	if (type == LPM_ISSUER_SUSPEND) {
		pr_info("[name:spm&][SPM] %s", log_buf);
		suspend_show_detailed_wakeup_reason(wakesrc);
		lpm_dbg_spm_rsc_req_check(wakesrc->debug_flag);
		pr_info("[name:spm&][SPM] suspended for %d.%03d seconds",
			PCM_TICK_TO_SEC(wakesrc->timer_out),
			PCM_TICK_TO_SEC((wakesrc->timer_out %
				PCM_32K_TICKS_PER_SEC)
			* 1000));
		abort = lpm_smc_cpu_pm_lp(SUSPEND_ABORT_REASON, MT_LPM_SMC_ACT_GET, 0, 0);
		if (abort)
			pr_info("[name:spm&][SPM] platform abort reason = %u\n", abort);
#if IS_ENABLED(CONFIG_MTK_ECCCI_DRIVER)
		log_md_sleep_info();
#endif
		wakesrc->r12_last_suspend = wakesrc->r12;
	} else
		pr_info("[name:spm&][SPM] %s", log_buf);

	if ((wakesrc->sw_flag1 | wakesrc->b_sw_flag1)
		& (SPM_FLAG1_ENABLE_WAKE_PROF | SPM_FLAG1_ENABLE_SLEEP_PROF)) {
		uint32_t addr;

		for (addr = SYS_TIMER_LATCH_L_00; addr <= SYS_TIMER_LATCH_L_15; addr += 8) {
			pr_info("[name:spm&][SPM][timestamp] 0x%08x 0x%08x\n",
				plat_mmio_read(addr + 4), plat_mmio_read(addr));
		}
	}

end:
	return wr;
}

static void lpm_clkchk_dump(void)
{
	/* dump all CLK_EN_*PLL registers */
	//print_subsys_reg_mt6953_with_range(cksys_vlp, 0x0700, 0x0820);
	//print_subsys_reg_mt6953_with_range(cksys_top, 0x0720, 0x08A0);
	//print_subsys_reg_mt6953_with_range(cksys_mm, 0x0700, 0x0840);
}

static struct lpm_dbg_plat_ops dbg_ops = {
	.lpm_show_message = lpm_show_message,
	.lpm_save_sleep_info = lpm_save_sleep_info,
	.lpm_get_spm_wakesrc_irq = NULL,
	.lpm_get_wakeup_status = lpm_get_wakeup_status,
	.lpm_log_common_status = lpm_log_common_info,
	.lpm_clkchk_dump = lpm_clkchk_dump,
};

static struct lpm_dbg_plat_info dbg_info = {
	.spm_req = plat_subsys_req,
	.spm_req_num = sizeof(plat_subsys_req)/sizeof(struct subsys_req),
	.spm_req_sta_addr = SPM_REQ_STA_0,
	.spm_req_sta_num = SPM_REQ_STA_NUM,
};

static struct lpm_logger_mbrain_dbg_ops lpm_logger_mbrain_ops = {
	.get_last_suspend_wakesrc = lpm_get_last_suspend_wakesrc,
};

static int __init mt6953_dbg_device_initcall(void)
{
	int ret;

	lpm_dbg_plat_info_set(dbg_info);

	ret = lpm_dbg_plat_ops_register(&dbg_ops);
	if (ret)
		pr_info("[name:spm&][SPM] Failed to register dbg plat ops notifier.\n");

	lpm_spm_fs_init(pwr_ctrl_str, PW_MAX_COUNT);
	lpm_ocla_fs_init();

#if IS_ENABLED(CONFIG_MTK_SYS_RES_DBG_SUPPORT)
	ret = lpm_sys_res_stat_init();
	if(ret)
		pr_info("[name:spm&][SPM] Failed to init sys_res plat\n");
#endif

	ret = register_lpm_logger_mbrain_dbg_ops(&lpm_logger_mbrain_ops);
	if(ret)
		pr_info("[name:spm&][SPM] Failed to register lpm logger mbrain dbg ops\n");

	return 0;
}

static int __init mt6953_dbg_late_initcall(void)
{
	lpm_trace_event_init(plat_subsys_req, sizeof(plat_subsys_req)/sizeof(struct subsys_req));

	return 0;
}

int __init mt6953_dbg_init(void);
int __init mt6953_dbg_init(void)
{
	int ret = 0;

	ret = mt6953_dbg_device_initcall();
	if (ret)
		goto mt6953_dbg_init_fail;

	ret = mt6953_dbg_late_initcall();
	if (ret)
		goto mt6953_dbg_init_fail;

	return 0;

mt6953_dbg_init_fail:
	return -EAGAIN;
}

void __exit mt6953_dbg_exit(void);
void __exit mt6953_dbg_exit(void)
{
	lpm_trace_event_deinit();
#if IS_ENABLED(CONFIG_MTK_SYS_RES_DBG_SUPPORT)
	lpm_sys_res_stat_deinit();
#endif
	unregister_lpm_logger_mbrain_dbg_ops();
}

module_init(mt6953_dbg_init);
module_exit(mt6953_dbg_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("mt6953 low power debug module");
MODULE_AUTHOR("MediaTek Inc.");
