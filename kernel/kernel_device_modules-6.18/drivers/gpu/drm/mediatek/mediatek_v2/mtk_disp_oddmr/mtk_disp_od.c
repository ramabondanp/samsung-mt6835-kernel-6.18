// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#define THIS_FILE_PHASE_OUT_MTKFB
#define __INCLUDE_MTK_LOG_H_FROM_C_FILE__
#include "../mtk_log.h"
#undef __INCLUDE_MTK_LOG_H_FROM_C_FILE__

#include <linux/clk.h>
#include <linux/component.h>
#include <linux/of_device.h>
#include <linux/of_irq.h>
#include <linux/of_address.h>
#include <linux/platform_device.h>
#include <linux/module.h>
#include <linux/vmalloc.h>
#include <linux/workqueue.h>
#include <linux/delay.h>
#include <linux/time.h>
#include <linux/sched.h>
#include <uapi/linux/sched/types.h>
#include <linux/ratelimit.h>
#ifndef DRM_CMDQ_DISABLE
#include <linux/soc/mediatek/mtk-cmdq-ext.h>
#else
#include "mtk-cmdq-ext.h"
#endif
#include <linux/uaccess.h>
#include <uapi/drm/mediatek_drm.h>

#include "../mtk_drm_crtc.h"
#include "../mtk_drm_ddp_comp.h"
#include "../mtk_drm_drv.h"
#include "../mtk_drm_lowpower.h"
#include "../mtk_dump.h"
#include "../mtk_drm_mmp.h"
#include "../mtk_drm_gem.h"
#include "../mtk_drm_fb.h"
#include "mtk_disp_oddmr.h"
#include "mtk_disp_oddmr_tuning.h"
#include "mtk_disp_od.h"
#include "mtk_irq_mon.h"

/* ODDMR TOP */
#define DISP_ODDMR_TOP_SHADOW_CTRL					0x14
	#define BYPASS_SHADOW							REG_FLD_MSB_LSB(0, 0)
	#define SR2WRK_CG_ON							REG_FLD_MSB_LSB(3, 3)
#define DISP_ODDMR_OD_SHADOW_CTRL					0x18
	#define OD_BYPASS_SHADOW						REG_FLD_MSB_LSB(0, 0)
#define DISP_ODDMR_SPR_SHADOW_CTRL					0x10934
	#define SPR2RGB_BYPASS_SHADOW					REG_FLD_MSB_LSB(0, 0)
	#define SPR2RGB_SR2WRK_CG_ON					REG_FLD_MSB_LSB(3, 3)
#define DISP_ODDMR_OD_SPR_SHADOW_CTRL				0x10974
	#define OD_SPR2RGB_BYPASS_SHADOW				REG_FLD_MSB_LSB(0, 0)
	#define OD_SPR2RGB_SR2WRK_CG_ON					REG_FLD_MSB_LSB(3, 3)

#define DISP_ODDMR_IRQ_MASK 0x0028

#define DISP_ODDMR_DITHER_CTR_1 0x0044//11bit
#define DISP_ODDMR_DITHER_CTR_2 0x0048//10bit

#define MT6991_DISP_ODDMR_REG_ODDMR_FRAME_WIDTH			0x098
#define MT6991_DISP_ODDMR_REG_ODDMR_FRAME_HEIGHT		0x09C
#define MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_HSIZE		0x0A0
#define MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_VSIZE		0x0A4
#define MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_HSIZE		0x0A8
#define MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_VSIZE		0x0AC

#define DISP_ODDMR_OD_UDMA_CTR_0 0x0100
#define REG_OD_RD_REG_EN REG_FLD_MSB_LSB(7, 7)
#define REG_OD_CLK_EN REG_FLD_MSB_LSB(11, 11)

#define DISP_ODDMR_OD_HSK_0 0x0180
#define DISP_ODDMR_OD_HSK_1 0x0184
#define DISP_ODDMR_OD_HSK_2 0x0188
#define DISP_ODDMR_OD_HSK_3 0x018C
#define DISP_ODDMR_OD_HSK_4 0x0190

#define DISP_ODDMR_CRP_CTR_0 0x0194
#define DISP_ODDMR_CRP_CTR_1 0x0198

#define DISP_ODDMR_TOP_RESERVE_1 0x01A4
#define DISP_ODDMR_ODR_H DISP_ODDMR_TOP_RESERVE_1
#define DISP_ODDMR_TOP_RESERVE_2 0x01A8
#define DISP_ODDMR_ODR_V DISP_ODDMR_TOP_RESERVE_2
#define DISP_ODDMR_TOP_RESERVE_3 0x01AC
#define DISP_ODDMR_TOP_OD_BYASS 0x01C0
#define DISP_ODDMR_TOP_CRP_BYPSS 0x01D8

#define DISP_ODDMR_TOP_HRT0_BYPASS 0x01CC
#define DISP_ODDMR_DITHER_12TO11_BYPASS 0x01E8
#define DISP_ODDMR_DITHER_12TO10_BYPASS 0x01EC

#define MT6991_DISP_ODDMR_TOP_OD_S2R_BYPASS			0x1C8
	#define MT6991_REG_OD_SPR2RGB_BYPASS			REG_FLD_MSB_LSB(0, 0)
	#define MT6991_REG_SPR2RGB_BYPASS				REG_FLD_MSB_LSB(1, 1)

/* OD */
#define DISP_ODDMR_REG_SMI_BASE 0x000
#define DISP_ODDMR_SMI_SB_FLG_ODR_0 (0x0060 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODR_1 (0x0074 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODR_2 (0x0068 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODR_3 (0x006C + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODR_4 (0x0070 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODR_5 (0x0074 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODR_6 (0x0078 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODR_7 (0x007C + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODR_8 (0x0054 + DISP_ODDMR_REG_SMI_BASE)
#define REG_ODR_POACH_CFG_OFF REG_FLD_MSB_LSB(1, 1)
#define REG_ODR_RE_ULTRA_MODE REG_FLD_MSB_LSB(11, 8)
#define DISP_ODDMR_SMI_SB_FLG_ODW_0  (0x0080 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODW_1  (0x0084 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODW_2  (0x0088 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODW_3  (0x008C + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODW_4  (0x0090 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODW_5  (0x0094 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODW_6  (0x0098 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODW_7  (0x009C + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODW_8 (0x0058 + DISP_ODDMR_REG_SMI_BASE)
#define REG_ODW_POACH_CFG_OFF REG_FLD_MSB_LSB(1, 1)
#define REG_ODW_WR_ULTRA_MODE REG_FLD_MSB_LSB(11, 8)

#define DISP_ODDMR_REG_OD_BASE 0x1000
#define DISP_ODDMR_OD_SRAM_CTRL_0 (0x0004 + DISP_ODDMR_REG_OD_BASE)
#define REG_WBGR_OD_SRAM_IO_EN REG_FLD_MSB_LSB(3, 0)
#define REG_OD_SRAM_WRITE_SEL REG_FLD_MSB_LSB(4, 4)
#define REG_OD_SRAM_READ_SEL REG_FLD_MSB_LSB(5, 5)
#define REG_OD_SRAM_READ_BACK_SEL REG_FLD_MSB_LSB(6, 6)
#define REG_OD_TABLE_DB_EFF_EN REG_FLD_MSB_LSB(7, 7)
#define REG_AUTO_SRAM_ADR_INC_EN REG_FLD_MSB_LSB(11, 11)
#define DISP_ODDMR_OD_SRAM_CTRL_1 (0x0008 + DISP_ODDMR_REG_OD_BASE)
#define DISP_ODDMR_OD_SRAM_CTRL_2 (0x000C + DISP_ODDMR_REG_OD_BASE)
#define DISP_ODDMR_OD_SRAM_CTRL_3 (0x0010 + DISP_ODDMR_REG_OD_BASE)

#define DISP_ODDMR_OD_CTRL_EN (0x0040 + DISP_ODDMR_REG_OD_BASE)
#define REG_OD_EN REG_FLD_MSB_LSB(0, 0)
#define REG_OD_MODE REG_FLD_MSB_LSB(3, 1)
#define REG_OD_FORCE_EN REG_FLD_MSB_LSB(13, 13)
#define DISP_ODDMR_OD_PQ_0 (0x0044 + DISP_ODDMR_REG_OD_BASE)
#define DISP_ODDMR_OD_BASE_ADDR_R_LSB (0x0054 + DISP_ODDMR_REG_OD_BASE)
#define DISP_ODDMR_OD_BASE_ADDR_R_MSB (0x0058 + DISP_ODDMR_REG_OD_BASE)
#define DISP_ODDMR_OD_BASE_ADDR_G_LSB (0x005C + DISP_ODDMR_REG_OD_BASE)
#define DISP_ODDMR_OD_BASE_ADDR_G_MSB (0x0060 + DISP_ODDMR_REG_OD_BASE)
#define DISP_ODDMR_OD_BASE_ADDR_B_LSB (0x0064 + DISP_ODDMR_REG_OD_BASE)
#define DISP_ODDMR_OD_BASE_ADDR_B_MSB (0x0068 + DISP_ODDMR_REG_OD_BASE)
#define REG_OD_BASE_ADDR REG_FLD_MSB_LSB(15, 0)
#define DISP_ODDMR_OD_SW_RESET (0x0094 + DISP_ODDMR_REG_OD_BASE)
#define DISP_ODDMR_OD_UMDA_CTRL_0 (0x00B0 + DISP_ODDMR_REG_OD_BASE)//all 0
#define DISP_ODDMR_OD_UMDA_CTRL_1 (0x00B4 + DISP_ODDMR_REG_OD_BASE)
#define DISP_ODDMR_OD_UMDA_CTRL_2 (0x00B8 + DISP_ODDMR_REG_OD_BASE)
#define DISP_ODDMR_OD_UMDA_CTRL_3 (0x00BC + DISP_ODDMR_REG_OD_BASE)
#define DISP_ODDMR_OD_SCALING_6 (0x01B0 + DISP_ODDMR_REG_OD_BASE)
#define REG_ENABLE_HSCALING REG_FLD_MSB_LSB(0, 0)
#define REG_ENABLE_VSCALING REG_FLD_MSB_LSB(1, 1)
#define REG_DE_ALIGN8_EN REG_FLD_MSB_LSB(6, 6)
#define REG_HSD_2X4X_SEL REG_FLD_MSB_LSB(7, 7)
#define DISP_ODDMR_OD_DUMMY_0 (0x01C4 + DISP_ODDMR_REG_OD_BASE)
#define REG_CUR_LINE_BUFFER_DE_2P_ALIGN REG_FLD_MSB_LSB(0, 0)
#define REG_UDMA_HSIZE_USER_MODE REG_FLD_MSB_LSB(1, 1)
#define REG_UDMA_VSIZE_USER_MODE REG_FLD_MSB_LSB(2, 2)
#define REG_HVSP2UDMA_W_LAST_MASK REG_FLD_MSB_LSB(3, 3)
#define REG_BUF_LV_INVERSE REG_FLD_MSB_LSB(4, 4)
#define REG_BYPASS_MIU2SMI_W_BRIDGE REG_FLD_MSB_LSB(7, 7)
#define DISP_ODDMR_OD_DUMMY_1 (0x01C8 + DISP_ODDMR_REG_OD_BASE)
#define DISP_ODDMR_OD_DUMMY_2 (0x01CC + DISP_ODDMR_REG_OD_BASE)
#define DISP_ODDMR_OD_DUMMY_3 (0x01D0 + DISP_ODDMR_REG_OD_BASE)

/* MT6991 OD_BASE */
#define MT6991_DISP_ODDMR_REG_OD_BASE 0x0200
#define MT6991_DISP_ODDMR_OD_SRAM_CTRL_0 (0x0004 + MT6991_DISP_ODDMR_REG_OD_BASE)
	#define REG_ADL_SRC_SEL REG_FLD_MSB_LSB(14, 14)
#define MT6991_DISP_ODDMR_OD_SRAM_CTRL_1 (0x0008 + MT6991_DISP_ODDMR_REG_OD_BASE)
#define MT6991_DISP_ODDMR_OD_SRAM_CTRL_2 (0x000C + MT6991_DISP_ODDMR_REG_OD_BASE)
#define MT6991_DISP_ODDMR_OD_SRAM_CTRL_3 (0x0010 + MT6991_DISP_ODDMR_REG_OD_BASE)

#define MT6991_DISP_ODDMR_OD_CTRL_EN (0x0040 + MT6991_DISP_ODDMR_REG_OD_BASE)
#define MT6991_DISP_ODDMR_OD_PQ_0 (0x0044 + MT6991_DISP_ODDMR_REG_OD_BASE)

// MT6991 single base
#define MT6991_DISP_ODDMR_OD_BASE_ADDR_LSB (0x0054 + MT6991_DISP_ODDMR_REG_OD_BASE)
#define MT6991_DISP_ODDMR_OD_BASE_ADDR_MSB (0x0058 + MT6991_DISP_ODDMR_REG_OD_BASE)

#define MT6991_DISP_ODDMR_OD_SW_RESET (0x0094 + MT6991_DISP_ODDMR_REG_OD_BASE)
#define MT6991_DISP_ODDMR_OD_UMDA_CTRL_0 (0x00B0 + MT6991_DISP_ODDMR_REG_OD_BASE)//all 0
#define MT6991_DISP_ODDMR_OD_UMDA_CTRL_1 (0x00B4 + MT6991_DISP_ODDMR_REG_OD_BASE)
#define MT6991_DISP_ODDMR_OD_UMDA_CTRL_2 (0x00B8 + MT6991_DISP_ODDMR_REG_OD_BASE)
#define MT6991_DISP_ODDMR_OD_UMDA_CTRL_3 (0x00BC + MT6991_DISP_ODDMR_REG_OD_BASE)
#define MT6991_DISP_ODDMR_OD_SCALING_6 (0x01B0 + MT6991_DISP_ODDMR_REG_OD_BASE)
#define MT6991_REG_SPR_RGBG_MODE REG_FLD_MSB_LSB(3, 3)

// TIMING_DETECT for debug
#define DISP_ODDMR_OD_TIMING_DETECT_0 (0x01E0 + MT6991_DISP_ODDMR_REG_OD_BASE)
	#define REG_HV_TIMING_INFO_SEL		REG_FLD_MSB_LSB(1, 1)

/* SMI SB */
#define DISP_ODDMR_SMI_SB_FLG_ODR_0 (0x0060 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODR_1 (0x0074 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODR_2 (0x0068 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODR_3 (0x006C + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODR_4 (0x0070 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODR_5 (0x0074 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODR_6 (0x0078 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODR_7 (0x007C + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODR_8 (0x0054 + DISP_ODDMR_REG_SMI_BASE)
#define REG_ODR_POACH_CFG_OFF REG_FLD_MSB_LSB(1, 1)
#define REG_ODR_RE_ULTRA_MODE REG_FLD_MSB_LSB(11, 8)
#define DISP_ODDMR_SMI_SB_FLG_ODW_0  (0x0080 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODW_1  (0x0084 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODW_2  (0x0088 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODW_3  (0x008C + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODW_4  (0x0090 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODW_5  (0x0094 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODW_6  (0x0098 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODW_7  (0x009C + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_ODW_8 (0x0058 + DISP_ODDMR_REG_SMI_BASE)
#define REG_ODW_POACH_CFG_OFF REG_FLD_MSB_LSB(1, 1)
#define REG_ODW_WR_ULTRA_MODE REG_FLD_MSB_LSB(11, 8)

// MT6991 OD DDREN
#define MT6991_DISP_ODDMR_REG_ODW_DDREN_CTRL 0x008C //CODA: DISP_ODDMR_SMI_SB_FLG_ODW_2
#define MT6991_DISP_ODDMR_REG_ODR_DDREN_CTRL 0x0090 //CODA: DISP_ODDMR_SMI_SB_FLG_ODW_3

/* OD UDMA R*/
#define DISP_ODDMR_REG_UDMA_R_BASE 0x1600
#define DISP_ODDMR_UDMA_R_CTRL84_0	(0x0160 + DISP_ODDMR_REG_UDMA_R_BASE)//R
#define DISP_ODDMR_UDMA_R_CTRL86_0	(0x01A0 + DISP_ODDMR_REG_UDMA_R_BASE)//R
#define DISP_ODDMR_UDMA_R_CTRL88	(0x01C0 + DISP_ODDMR_REG_UDMA_R_BASE)//W 1

/* MT6991 OD UDMA R*/
#define MT6991_DISP_ODDMR_REG_UDMA_R_BASE 0x0800
#define MT6991_DISP_ODDMR_UDMA_R_CTRL84_0  (0x0160 + MT6991_DISP_ODDMR_REG_UDMA_R_BASE)//R
#define MT6991_DISP_ODDMR_UDMA_R_CTRL86_0  (0x01A0 + MT6991_DISP_ODDMR_REG_UDMA_R_BASE)//R
#define MT6991_DISP_ODDMR_UDMA_R_CTRL88    (0x01C0 + MT6991_DISP_ODDMR_REG_UDMA_R_BASE)//W 1
	#define REG_OD_RB_EN	REG_FLD_MSB_LSB(0, 0)
	#define REG_OD_RB_MODE	REG_FLD_MSB_LSB(7, 6)
#define MT6991_DISP_ODDMR_UDMA_R_CTRL70    (0x0100 + MT6991_DISP_ODDMR_REG_UDMA_R_BASE)
	#define MT6991_REG_PRTCL_PROT_OFF					REG_FLD_MSB_LSB(7, 7)

#define MT6991_OD_DISP_ODDMR_SMI_SB_FLG_ODR_8 (0x0054)
#define MT6991_OD_REG_ODR_POACH_CFG_OFF REG_FLD_MSB_LSB(4, 4)
#define MT6991_OD_DISP_ODDMR_UDMA_R_CTRL21 (0x0054 + MT6991_DISP_ODDMR_REG_UDMA_R_BASE)
#define MT6991_OD_REG_REQ_PREULTRA_RISE_LV REG_FLD_MSB_LSB(6, 0)
#define MT6991_OD_REG_REQ_PREULTRA_FALL_LV REG_FLD_MSB_LSB(14, 8)
#define MT6991_OD_DISP_ODDMR_UDMA_R_CTRL22 (0x0058 + MT6991_DISP_ODDMR_REG_UDMA_R_BASE)
#define MT6991_OD_REG_REQ_ULTRA_RISE_LV REG_FLD_MSB_LSB(6, 0)
#define MT6991_OD_REG_REQ_ULTRA_FALL_LV REG_FLD_MSB_LSB(14, 8)


/* OD UDMA W*/
#define DISP_ODDMR_REG_UDMA_W_BASE 0x1800
#define DISP_ODDMR_UDMA_W_CTR_16	(0x005C + DISP_ODDMR_REG_UDMA_W_BASE)//0x01
#define DISP_ODDMR_UDMA_W_CTR_23	(0x0084 + DISP_ODDMR_REG_UDMA_W_BASE)//0xFF

/* MT6991 OD UDMA W*/
#define MT6991_DISP_ODDMR_REG_UDMA_W_BASE 0xA00
#define MT6991_DISP_ODDMR_UDMA_W_CTR_1D    (0x0074 + MT6991_DISP_ODDMR_REG_UDMA_W_BASE)//6991
#define MT6991_DISP_ODDMR_UDMA_W_CTR_23    (0x0084 + MT6991_DISP_ODDMR_REG_UDMA_W_BASE)//0xFF
#define MT6991_DISP_ODDMR_UDMA_W_CTR_47    (0x0100 + MT6991_DISP_ODDMR_REG_UDMA_W_BASE)
#define MT6991_DISP_ODDMR_UDMA_W_CTR_82    (0x01C0 + MT6991_DISP_ODDMR_REG_UDMA_W_BASE)


#define MT6991_OD_DISP_ODDMR_SMI_SB_FLG_ODW_8 (0x0058)
#define MT6991_OD_REG_ODW_POACH_CFG_OFF REG_FLD_MSB_LSB(4, 4)
#define MT6991_OD_DISP_ODDMR_UDMA_W_CTR_15 (0x0054 + MT6991_DISP_ODDMR_REG_UDMA_W_BASE)
#define MT6991_OD_DISP_ODDMR_UDMA_W_CTR_16 (0x0058 + MT6991_DISP_ODDMR_REG_UDMA_W_BASE)

#define OD_H_ALIGN_BITS 128


#define ODDMR_READ_IN_PRE_ULTRA(size)     (size * 2 / 3 + 3135)
#define ODDMR_READ_IN_ULTRA(size)         (size * 1 / 3 + 3135)
#define ODDMR_READ_OUT_PRE_ULTRA(size)    (size * 3 / 4 + 3135)
#define ODDMR_READ_OUT_ULTRA(size)        (size * 2 / 4 + 3135)
#define ODDMR_WRITE_IN_PRE_ULTRA(size)    (size * 1 / 3)
#define ODDMR_WRITE_IN_ULTRA(size)        (size * 2 / 3)
#define ODDMR_WRITE_OUT_PRE_ULTRA(size)   (size * 1 / 4)
#define ODDMR_WRITE_OUT_ULTRA(size)       (size * 2 / 4)

/* MT6991 OD ultra&preultra */
#define MT6991_OD_ODDMR_READ_IN_PRE_ULTRA     (120 - 120 * 2 / 3)
#define MT6991_OD_ODDMR_READ_IN_ULTRA         (120 - 120 * 1 / 3)
#define MT6991_OD_ODDMR_READ_OUT_PRE_ULTRA    (120 - 120 * 3 / 4)
#define MT6991_OD_ODDMR_READ_OUT_ULTRA        (120 - 120 * 2 / 4)
#define MT6991_OD_ODDMR_WRITE_IN_PRE_ULTRA    (120 * 1 / 3)
#define MT6991_OD_ODDMR_WRITE_IN_ULTRA        (120 * 2 / 3)
#define MT6991_OD_ODDMR_WRITE_OUT_PRE_ULTRA   (120 * 1 / 4)
#define MT6991_OD_ODDMR_WRITE_OUT_ULTRA       (120 * 2 / 4)

#define ODDMR_IRQ_MASK_VAL 0x2F

/* MT6991 SPR */
#define MT6991_DISP_ODDMR_REG_DMR_SPR_MODE				0x154
	#define MT6991_REG_DMR_SPR_MODE						REG_FLD_MSB_LSB(1, 0)
	#define MT6991_REG_DMR_DELTA_MODE_EVEN				REG_FLD_MSB_LSB(4, 2)
	#define MT6991_REG_DMR_DELTA_MODE_ODD				REG_FLD_MSB_LSB(7, 5)
	#define MT6991_REG_OD_SPR_MODE						REG_FLD_MSB_LSB(9, 8) //MT6991 OD mode
	#define MT6991_REG_OD_DELTA_MODE_EVEN				REG_FLD_MSB_LSB(12, 10) //MT6991 OD mode
	#define MT6991_REG_OD_DELTA_MODE_ODD				REG_FLD_MSB_LSB(15, 13) //MT6991 OD mode

/* MT6993 OD*/
#define DISP_ODDMR_DDREN_CTRL_ODW					0x7C
#define DISP_ODDMR_DDREN_CTRL_ODR					0x80
	#define REG_OD_DDREN_REQ_DISABLE				REG_FLD_MSB_LSB(0, 0)
	#define REG_OD_USE_HRT_DDREN_REQ				REG_FLD_MSB_LSB(1, 1)
	#define REG_OD_STASH_DDREN_REQ_DISABLE			REG_FLD_MSB_LSB(16, 16)
	#define REG_OD_STASH_USE_HRT_DDREN_REQ			REG_FLD_MSB_LSB(17, 17)
#define MT6993_DISP_ODDMR_SMI_SB_FLG_ODR			0x54
	#define REG_ODR_STASH_ULTRA_RE_FRCE				REG_FLD_MSB_LSB(19, 19)
#define MT6993_DISP_ODDMR_SMI_SB_FLG_ODW			0x58
	#define REG_ODW_STASH_ULTRA_WR_FRCE				REG_FLD_MSB_LSB(19, 19)
#define MT6993_DISP_ODDMR_UDMA_R_CTRL30				(0x006C + MT6991_DISP_ODDMR_REG_UDMA_R_BASE)
#define MT6993_DISP_ODDMR_UDMA_W_CTR_1B				(0x006C + MT6991_DISP_ODDMR_REG_UDMA_W_BASE)
#define MT6993_DISP_ODDMR_OD_USER_WEIGHT_R (0x004C + MT6991_DISP_ODDMR_REG_OD_BASE)
#define MT6993_DISP_ODDMR_OD_USER_WEIGHT_B (0x0050 + MT6991_DISP_ODDMR_REG_OD_BASE)

/* MT6995 OD*/
#define REG_OD_SPR_PACK_EN		REG_FLD_MSB_LSB(5, 5) //of MT6991_DISP_ODDMR_OD_CTRL_EN
#define REG_DE_ALIGN4_EN		REG_FLD_MSB_LSB(6, 6) //of DISP_ODDMR_OD_SCALING_6
#define REG_444TO422_BYPASS		REG_FLD_MSB_LSB(10, 10) //of DISP_ODDMR_OD_SCALING_6

#define MT6995_DISP_ODDMR_OD_SRAM_CTRL_13 (0x0038 + MT6991_DISP_ODDMR_REG_OD_BASE)
	#define REG_OD_2ND_TABLE_BYPASS_EN		REG_FLD_MSB_LSB(0, 0)
	#define REG_BGR_OD_SRAM_IO_EN			REG_FLD_MSB_LSB(3, 1)

#define MT6995_DISP_ODDMR_REG_OD_2ND_BASE 0x0400
#define reg_013C_OD_2ND_BKA337 (0x013C + MT6995_DISP_ODDMR_REG_OD_2ND_BASE) //pu_enable, and others
	#define REG_PU_ENABLE		REG_FLD_MSB_LSB(11, 8)
#define reg_0150_OD_2ND_BKA337 (0x0150 + MT6995_DISP_ODDMR_REG_OD_2ND_BASE) //pu_y_axis_0
#define reg_0160_OD_2ND_BKA337 (0x0160 + MT6995_DISP_ODDMR_REG_OD_2ND_BASE) //pu_hsize_0
#define reg_0170_OD_2ND_BKA337 (0x0170 + MT6995_DISP_ODDMR_REG_OD_2ND_BASE) //pu_vsize_0
#define reg_0154_OD_2ND_BKA337 (0x0154 + MT6995_DISP_ODDMR_REG_OD_2ND_BASE) //pu_y_axis_1
#define reg_0164_OD_2ND_BKA337 (0x0164 + MT6995_DISP_ODDMR_REG_OD_2ND_BASE) //pu_hsize_1
#define reg_0174_OD_2ND_BKA337 (0x0174 + MT6995_DISP_ODDMR_REG_OD_2ND_BASE) //pu_vsize_1

#define MT6995_DISP_ODDMR_UDMA_R_CTRL36		(0x0070 + MT6991_DISP_ODDMR_REG_UDMA_R_BASE) //stash
#define MT6995_DISP_ODDMR_UDMA_W_CTR_1C		(0x0070 + MT6991_DISP_ODDMR_REG_UDMA_W_BASE) //stash

/* MT6995 OD ADL*/
#define DISP_ODDMR_IRQ_CTR_1 0x0024 //irq_mask
#define DISP_ODDMR_IRQ_CTR_2 0x0028 //irq_raw_status
#define DISP_ODDMR_IRQ_CTR_3 0x002C //irq_status
#define DISP_ODDMR_IRQ_CTR_4 0x0030 //irq_status_clr

#define reg_003C_OD_1ST_BKA336 (0x003C + MT6991_DISP_ODDMR_REG_OD_BASE) //sram_read/write_idx
	#define REG_OD_SRAM_WRITE_IDX		REG_FLD_MSB_LSB(2, 0)
	#define REG_OD_2ND_SRAM_WRITE_IDX	REG_FLD_MSB_LSB(10, 8)
#define reg_00E0_OD_1ST_BKA336 (0x00E0 + MT6991_DISP_ODDMR_REG_OD_BASE) //adl trig ctrl
	#define REG_UDMA_ADL_CORE2USR_EN	REG_FLD_MSB_LSB(12, 12)
	#define REG_UDMA_ADL_SW_TRIG		REG_FLD_MSB_LSB(13, 13)
	#define REG_UDMA_ADL_TRIG_SEL		REG_FLD_MSB_LSB(15, 14)
#define reg_007C_OD_1ST_BKA336 (0x007C + MT6991_DISP_ODDMR_REG_OD_BASE) //addr_sw_en, table_load_en
#define reg_0140_OD_1ST_BKA336 (0x0140 + MT6991_DISP_ODDMR_REG_OD_BASE) //2nd_table_load_en
#define reg_005C_OD_1ST_BKA336 (0x005c + MT6991_DISP_ODDMR_REG_OD_BASE) // 1st adl addr lsb
#define reg_0060_OD_1ST_BKA336 (0x0060 + MT6991_DISP_ODDMR_REG_OD_BASE) // 1st adl addr msb
#define reg_0120_OD_1ST_BKA336 (0x0120 + MT6991_DISP_ODDMR_REG_OD_BASE) // 2nd adl addr lsb
#define reg_0124_OD_1ST_BKA336 (0x0124 + MT6991_DISP_ODDMR_REG_OD_BASE) // 2nd adl addr msb

#define reg_0100_OD_2ND_BKA337 (0x0100 + MT6995_DISP_ODDMR_REG_OD_2ND_BASE) //inter_sram_en, and others
#define reg_0124_OD_2ND_BKA337 (0x0124 + MT6995_DISP_ODDMR_REG_OD_2ND_BASE) //2nd_inter_sram_en, and others
#define reg_011C_OD_2ND_BKA337 (0x011C + MT6995_DISP_ODDMR_REG_OD_2ND_BASE)
	#define REG_OD_AUTO_TABLE_DEPTH			REG_FLD_MSB_LSB(9, 0)
	#define REG_AUTO_TABLE_MODE				REG_FLD_MSB_LSB(15, 15)

#define MT6995_DISP_ODDMR_REG_OD_3ND_BASE 0x0600
#define reg_0000_OD_3RD_BKA338 (0x0000 + MT6995_DISP_ODDMR_REG_OD_3ND_BASE)
	#define REG_SW_FPS_EN			REG_FLD_MSB_LSB(0, 0)
	#define REG_FPS_RB				REG_FLD_MSB_LSB(15, 8)
#define reg_000C_OD_3RD_BKA338 (0x000C + MT6995_DISP_ODDMR_REG_OD_3ND_BASE) //reg_rfps_0, reg_sw_fps
#define reg_00D0_OD_3RD_BKA338 (0x00D0 + MT6995_DISP_ODDMR_REG_OD_3ND_BASE)
	#define REG_ADL_HW_TBL_IDX_EN		REG_FLD_MSB_LSB(9, 9)
	#define REG_2ND_ADL_HW_TBL_IDX_EN	REG_FLD_MSB_LSB(10, 10)
#define reg_00D4_OD_3RD_BKA338 (0x00D4 + MT6995_DISP_ODDMR_REG_OD_3ND_BASE) //adl_unit_count, index_h, index_l
#define reg_00D8_OD_3RD_BKA338 (0x00D8 + MT6995_DISP_ODDMR_REG_OD_3ND_BASE) //2nd_adl_unit_alpha, adl_unit_alpha
#define reg_00DC_OD_3RD_BKA338 (0x00DC + MT6995_DISP_ODDMR_REG_OD_3ND_BASE) //reg_adl_unit_size
#define reg_00F0_OD_3RD_BKA338 (0x00F0 + MT6995_DISP_ODDMR_REG_OD_3ND_BASE) //fps_node_1, fps_node_0
#define reg_00F4_OD_3RD_BKA338 (0x00F4 + MT6995_DISP_ODDMR_REG_OD_3ND_BASE) //fps_node_3, fps_node_2
#define reg_00F8_OD_3RD_BKA338 (0x00F8 + MT6995_DISP_ODDMR_REG_OD_3ND_BASE) //fps_node_5, fps_node_4
#define reg_00FC_OD_3RD_BKA338 (0x00FC + MT6995_DISP_ODDMR_REG_OD_3ND_BASE) //fps_node_7, fps_node_6
#define reg_0100_OD_3RD_BKA338 (0x0100 + MT6995_DISP_ODDMR_REG_OD_3ND_BASE) //reg_fps_alpha_table_1/0
#define reg_01FC_OD_3RD_BKA338 (0x01FC + MT6995_DISP_ODDMR_REG_OD_3ND_BASE) //reg_fps_alpha_table_127/126

/* MT6995 TC_FMT */
#define MT6995_DISP_ODDMR_TC_FMT_BASE 0x30000
#define reg_0100_TC_FMT_BKA517 (0x0100 + MT6995_DISP_ODDMR_TC_FMT_BASE)
	#define REG_R2Y_CSC_DITHER_EN_0100		REG_FLD_MSB_LSB(5, 5)
#define reg_0140_TC_FMT_BKA517 (0x0140 + MT6995_DISP_ODDMR_TC_FMT_BASE)
	#define REG_Y2R_CSC_DITHER_EN_0140		REG_FLD_MSB_LSB(5, 5)
#define reg_01E0_TC_FMT_BKA517 (0x01E0 + MT6995_DISP_ODDMR_TC_FMT_BASE)
	#define REG_TC_PATH_SEL_01E0			REG_FLD_MSB_LSB(0, 0)

/* MT6995 TCE_WP0 */
#define MT6995_DISP_ODDMR_TCE_WP0_BASE 0x30200
#define reg_0000_TCE_WP0 (0x0000 + MT6995_DISP_ODDMR_TCE_WP0_BASE) //0x0000~0x00FC: TCE tc_setting
#define reg_0100_TCE_WP0 (0x0100 + MT6995_DISP_ODDMR_TCE_WP0_BASE)
#define reg_0104_TCE_WP0 (0x0104 + MT6995_DISP_ODDMR_TCE_WP0_BASE)
	#define REG_SLICE_WIDTH_MOD3_0104		REG_FLD_MSB_LSB(13, 12)
#define reg_011C_TCE_WP0 (0x011C + MT6995_DISP_ODDMR_TCE_WP0_BASE)
	#define REG_TC_CFG_0_011C_BIT15			REG_FLD_MSB_LSB(15, 15)
#define reg_0180_TCE_WP0 (0x0180 + MT6995_DISP_ODDMR_TCE_WP0_BASE)
	#define REG_TCE_WRAP_MODE_0180			REG_FLD_MSB_LSB(1, 0)
	#define REG_SLICE_NUM_M1_0180			REG_FLD_MSB_LSB(6, 4)
#define reg_01BC_TCE_WP0 (0x01BC + MT6995_DISP_ODDMR_TCE_WP0_BASE)
	#define REG_DEBUG_EN_01BC				REG_FLD_MSB_LSB(15, 15)

/* MT6995 TCE_TOP */
#define MT6995_DISP_ODDMR_TCE_TOP_BASE 0x30400
#define reg_0040_TCE_TOP (0x0040 + MT6995_DISP_ODDMR_TCE_TOP_BASE)
	#define REG_SRC1_EN_0040				REG_FLD_MSB_LSB(0, 0)
#define reg_0044_TCE_TOP (0x0044 + MT6995_DISP_ODDMR_TCE_TOP_BASE)
	#define REG_SRC1_WP_SEL_0044			REG_FLD_MSB_LSB(15, 15)
#define reg_01C0_TCE_TOP (0x01C0 + MT6995_DISP_ODDMR_TCE_TOP_BASE)
	#define REG_DEBUG_RB_ON_01C0			REG_FLD_MSB_LSB(0, 0)

/* MT6995 TCD_TOP */
#define MT6995_DISP_ODDMR_TCD_TOP_BASE 0x30600
#define reg_0040_TCD_TOP (0x0040 + MT6995_DISP_ODDMR_TCD_TOP_BASE) //0x0040~0x013C: TCD tc_setting
#define reg_0144_TCD_TOP (0x0144 + MT6995_DISP_ODDMR_TCD_TOP_BASE)
#define reg_014C_TCD_TOP (0x014C + MT6995_DISP_ODDMR_TCD_TOP_BASE)
	#define REG_SLICE_NUM_014C					REG_FLD_MSB_LSB(4, 0)
	#define REG_INPUT_TRIG_SEL_014C				REG_FLD_MSB_LSB(10, 10)
	#define REG_READ_BACK_AUTO_VSYNC_RST_014C	REG_FLD_MSB_LSB(14, 14)
#define reg_017C_TCD_TOP (0x017C + MT6995_DISP_ODDMR_TCD_TOP_BASE)
	#define REG_TCD_CORE_CG_BYPASS_017C	REG_FLD_MSB_LSB(6, 6)
#define reg_01C4_TCD_TOP (0x01C4 + MT6995_DISP_ODDMR_TCD_TOP_BASE)
	#define REG_DB_OFF_01C4					REG_FLD_MSB_LSB(4, 4)
#define reg_01E0_TCD_TOP (0x01E0 + MT6995_DISP_ODDMR_TCD_TOP_BASE)
	#define REG_USE_STR_TC_SETTING_01E0			REG_FLD_MSB_LSB(5, 5)
	#define REG_422_OUT_SEL_01E0			REG_FLD_MSB_LSB(6, 6)

/* MT6995 TCDIF */
#define MT6995_DISP_ODDMR_TCDIF_BASE 0x30800
#define reg_0000_TCDIF (0x0000 + MT6995_DISP_ODDMR_TCDIF_BASE)
	#define REG_TCDIF_PATH_EN_0000			REG_FLD_MSB_LSB(0, 0)
#define reg_0080_TCDIF (0x0080 + MT6995_DISP_ODDMR_TCDIF_BASE)
	#define REG_OW_TCDIF_W_EN_0080			REG_FLD_MSB_LSB(0, 0)
#define reg_0084_TCDIF (0x0084 + MT6995_DISP_ODDMR_TCDIF_BASE)
	#define REG_OW_TCDIF_R_EN_0084			REG_FLD_MSB_LSB(0, 0)
	#define REG_OW_TCDIF_SIZE_EN_0084		REG_FLD_MSB_LSB(1, 1)
	#define REG_OW_TCDIF_R_OFF_EN_0084		REG_FLD_MSB_LSB(2, 2)
	#define REG_OW_TCDIF_R_BLACK_EN_0084	REG_FLD_MSB_LSB(3, 3)
#define reg_0098_TCDIF (0x0098 + MT6995_DISP_ODDMR_TCDIF_BASE)
#define reg_009C_TCDIF (0x009C + MT6995_DISP_ODDMR_TCDIF_BASE)
#define reg_00A0_TCDIF (0x00A0 + MT6995_DISP_ODDMR_TCDIF_BASE)
#define reg_00A4_TCDIF (0x00A4 + MT6995_DISP_ODDMR_TCDIF_BASE)
#define reg_00A8_TCDIF (0x00A8 + MT6995_DISP_ODDMR_TCDIF_BASE)
#define reg_00AC_TCDIF (0x00AC + MT6995_DISP_ODDMR_TCDIF_BASE)
#define reg_0024_TCDIF (0x0024 + MT6995_DISP_ODDMR_TCDIF_BASE)

/* MT6995 TC UDMA SW_MD */
#define reg_00C0_OD_1ST_BKA336 (0x00C0 + MT6991_DISP_ODDMR_REG_OD_BASE)
#define reg_00C4_OD_1ST_BKA336 (0x00C4 + MT6991_DISP_ODDMR_REG_OD_BASE)
#define reg_00AC_OD_1ST_BKA336 (0x00AC + MT6991_DISP_ODDMR_REG_OD_BASE)
#define reg_00D0_OD_1ST_BKA336 (0x00D0 + MT6991_DISP_ODDMR_REG_OD_BASE)
#define reg_01C0_OD_1ST_BKA336 (0x01C0 + MT6991_DISP_ODDMR_REG_OD_BASE)
#define reg_01C4_OD_1ST_BKA336 (0x01C4 + MT6991_DISP_ODDMR_REG_OD_BASE)
#define reg_01C8_OD_1ST_BKA336 (0x01C8 + MT6991_DISP_ODDMR_REG_OD_BASE)
#define reg_01CC_OD_1ST_BKA336 (0x01CC + MT6991_DISP_ODDMR_REG_OD_BASE)
#define reg_01D0_OD_1ST_BKA336 (0x01D0 + MT6991_DISP_ODDMR_REG_OD_BASE)
#define reg_01D4_OD_1ST_BKA336 (0x01D4 + MT6991_DISP_ODDMR_REG_OD_BASE)
#define reg_01D8_OD_1ST_BKA336 (0x01D8 + MT6991_DISP_ODDMR_REG_OD_BASE)
#define reg_01DC_OD_1ST_BKA336 (0x01DC + MT6991_DISP_ODDMR_REG_OD_BASE)

static bool g_oddmr_ddren = true;
static uint32_t g_od_udma_merge_lines;
/* 0: instant trigger, 1: delay trigger 2: no trigger*/
uint32_t g_od_check_trigger = 1;

#define MAX_LONG_BURST_SIZE 16
#define DDR_RATE_800
#ifdef DDR_RATE_800
static uint32_t g_od_udma_effi[MAX_LONG_BURST_SIZE] = {
	3436, 6946, 6327, 8883,
	7001, 9045, 7357, 9013,
	7780, 8963, 7919, 8682,
	8095, 8803, 7821, 8611
};
#endif
#ifdef DDR_RATE_1600
static uint32_t g_od_udma_effi[MAX_LONG_BURST_SIZE] = {
	3183, 6356, 6365, 8933,
	7525, 9186, 8224, 9491,
	8390, 9578, 8697, 9521,
	8761, 9471, 8825, 9613
};
#endif
static uint32_t g_od_udma_merge_lines_cand[] = {
	1, 2, 4, 6, 8, 10, 12, 14, 16,
};

static inline void od_kfree(void **ptr)
{
	if (*ptr != NULL) {
		kfree(*ptr);
		*ptr = NULL;
	}
}

static inline void od_param_free(void **ptr)
{
	if (*ptr != NULL) {
#ifdef APP_DEBUG
		free(*ptr);
#else
		kfree(*ptr);
#endif
		*ptr = NULL;
	}
}

static int mtk_oddmr_od_dump_sram(struct mtk_ddp_comp *comp, int sram_idx,
		int channel, bool od_sram_check);

/* must check after get current table idx*/
static inline bool mtk_oddmr_is_table_valid(int table_idx,
		bool *valid_table, const char *name, int line, int log)
{
	int i;
	char valid_table_str[OD_TABLE_MAX + 1];

	if (table_idx < 0) {
		if (log)
			PCPR_ERR("%s[%d] invalid tableidx %d\n",
					name, line, table_idx);
		return false;
	}
	if (valid_table[table_idx])
		return true;
	if (log) {
		for (i = 0; i < OD_TABLE_MAX; i++)
			valid_table_str[i] = valid_table[i] ? '1' : '0';
		valid_table_str[OD_TABLE_MAX] = '\0';
		PCPR_ERR("%s[%d] table %d is invalid: %s\n",
				name, line, table_idx, valid_table_str);
	}
	return false;
}
#define IS_TABLE_VALID(idx, valid) mtk_oddmr_is_table_valid(idx, valid, __func__, __LINE__, 1)
#define IS_TABLE_VALID_LOW(idx, valid) mtk_oddmr_is_table_valid(idx, valid, __func__, __LINE__, 0)

static int mtk_oddmr_create_gce_pkt(struct drm_crtc *crtc,
		struct cmdq_pkt **pkt)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	int index = 0;

	if (!mtk_crtc) {
		DDPMSG("%s:%d, invalid crtc:0x%p\n",
				__func__, __LINE__, crtc);
		return -1;
	}

	index = drm_crtc_index(crtc);
	if (index) {
		DDPMSG("%s:%d, invalid crtc:0x%p, index:%d\n",
				__func__, __LINE__, crtc, index);
		return -1;
	}

	if (*pkt != NULL)
		return 0;

	if (mtk_crtc->gce_obj.client[CLIENT_PQ])
		*pkt = cmdq_pkt_create(mtk_crtc->gce_obj.client[CLIENT_PQ]);
	else
		*pkt = cmdq_pkt_create(mtk_crtc->gce_obj.client[CLIENT_CFG]);

	mtk_crtc_set_aee_cb((*pkt));

	return 0;
}

static void mtk_oddmr_set_od_clk(struct mtk_ddp_comp *comp, uint32_t enable, struct cmdq_pkt *handle)
{
	uint32_t value = 0, mask = 0;

	ODDMRAPI_LOG("%d\n", enable);
	if (enable) {
		value = 0x0880; mask = 0x0880;
		SET_VAL_MASK(value, mask, 1, REG_OD_CLK_EN);
	} else {
		SET_VAL_MASK(value, mask, 0, REG_OD_CLK_EN);
	}
	mtk_oddmr_write_mask(comp, value,
			DISP_ODDMR_OD_UDMA_CTR_0, mask, handle);
}

static void mtk_oddmr_od_hsk_force_clk(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	ODDMRAPI_LOG("+\n");
	mtk_oddmr_write(comp, 1, DISP_ODDMR_OD_HSK_0, pkg);
	mtk_oddmr_write(comp, 1, DISP_ODDMR_OD_HSK_1, pkg);
	mtk_oddmr_write(comp, 0xFFF, DISP_ODDMR_OD_HSK_2, pkg);
	mtk_oddmr_write(comp, 0xFFF, DISP_ODDMR_OD_HSK_3, pkg);
	mtk_oddmr_write(comp, 0xFFF, DISP_ODDMR_OD_HSK_4, pkg);
}

static void mtk_oddmr_od_hsk_force_clk_dual(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	ODDMRAPI_LOG("+\n");
	mtk_oddmr_od_hsk_force_clk(comp, pkg);
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

		mtk_oddmr_od_hsk_force_clk(comp1, pkg);
	}
}

void mtk_oddmr_od_prepare(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRFLOW_LOG("%s+\n", mtk_dump_comp_str(comp));
	if (oddmr_data->data->is_od_need_force_clk)
		mtk_oddmr_od_hsk_force_clk(comp, NULL);
	if (oddmr_data->data->is_od_need_crop_garbage == true) {
		mtk_oddmr_write_cpu(comp, 0, DISP_ODDMR_CRP_CTR_0);
		mtk_oddmr_write_cpu(comp, 0, DISP_ODDMR_CRP_CTR_1);
		mtk_oddmr_write_cpu(comp, 0, DISP_ODDMR_TOP_CRP_BYPSS);
		udelay(1);
	}
	if (oddmr_data->data->od_version >= MTK_OD_V2) {
		mtk_oddmr_set_od_clk(comp, 0, NULL);
	} else {
		mtk_oddmr_set_od_clk(comp, 1, NULL);
		//crop off, add for first boot
		if (comp->mtk_crtc->is_dual_pipe)
			mtk_oddmr_set_crop(comp, NULL);
		else
			mtk_oddmr_write(comp, 1, DISP_ODDMR_TOP_CRP_BYPSS, NULL);
	}
}

static int mtk_oddmr_od_trigger_frame(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	int ret = 0;

	atomic_set(&oddmr_data->primary_data->od_primary.sof_irq_for_od_sram, 0);
	drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, comp->mtk_crtc->base.dev);
	ret = wait_event_interruptible_timeout(oddmr_data->primary_data->od_primary.od_sram_wq,
			atomic_read(&oddmr_data->primary_data->od_primary.sof_irq_for_od_sram) == 1,
			msecs_to_jiffies(200));
	if (ret <= 0)
		PCPR_ERR("oddmr_od_trigger_frame timeout %d\n", ret);
	else if (oddmr_data->primary_data->od_primary.od_fps_mode != 1)
		oddmr_data->primary_data->od_primary.sof_time = comp->mtk_crtc->sof_time;
	return ret;
}

static void mtk_oddmr_od_udma_init(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint32_t od_mode = oddmr_data->primary_data->od_primary.od_param.od_basic_info.basic_param.od_mode;

	ODDMRAPI_LOG("+\n");
	switch (od_mode) {
	case OD_MODE_2:
		break;
	case OD_MODE_5:
		if (oddmr_data->data->od_version >= MTK_OD_V2) {
			mtk_oddmr_write(comp, 0x00000000, 0x0A3c, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x0A00, pkg);
			mtk_oddmr_write(comp, 0x00000009, 0x0A04, pkg);
			mtk_oddmr_write(comp, 0x00007fff, 0x0A08, pkg);
			mtk_oddmr_write(comp, 0x00008008, 0x0A0c, pkg);
			mtk_oddmr_write(comp, 0x00008008, 0x0A10, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x0A14, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x0A18, pkg);
			mtk_oddmr_write(comp, 0x00000008, 0x0A1c, pkg);
			mtk_oddmr_write(comp, 0x00000010, 0x0A20, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x0A24, pkg);
			mtk_oddmr_write(comp, 0x00000020, 0x0A28, pkg);
			mtk_oddmr_write(comp, 0x00000001, 0x0A3c, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x0A00, pkg);
			mtk_oddmr_write(comp, 0x00000009, 0x0A04, pkg);
			mtk_oddmr_write(comp, 0x00007fff, 0x0A08, pkg);
			mtk_oddmr_write(comp, 0x00008008, 0x0A0c, pkg);
			mtk_oddmr_write(comp, 0x00008008, 0x0A10, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x0A14, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x0A18, pkg);
			mtk_oddmr_write(comp, 0x00000008, 0x0A1c, pkg);
			mtk_oddmr_write(comp, 0x00000010, 0x0A20, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x0A24, pkg);
			mtk_oddmr_write(comp, 0x00000020, 0x0A28, pkg);
			mtk_oddmr_write(comp, 0x00000002, 0x0A3c, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x0A00, pkg);
			mtk_oddmr_write(comp, 0x00000009, 0x0A04, pkg);
			mtk_oddmr_write(comp, 0x00007fff, 0x0A08, pkg);
			mtk_oddmr_write(comp, 0x00008008, 0x0A0c, pkg);
			mtk_oddmr_write(comp, 0x00008008, 0x0A10, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x0A14, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x0A18, pkg);
			mtk_oddmr_write(comp, 0x00000008, 0x0A1c, pkg);
			mtk_oddmr_write(comp, 0x00000010, 0x0A20, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x0A24, pkg);
			mtk_oddmr_write(comp, 0x00000020, 0x0A28, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x0800, pkg);
			mtk_oddmr_write(comp, 0x000000ff, 0x0804, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x0808, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x080c, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x0810, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x0814, pkg);
			mtk_oddmr_write(comp, 0x000000ff, 0x0818, pkg);
			mtk_oddmr_write(comp, 0x000000ff, 0x081c, pkg);
			mtk_oddmr_write(comp, 0x00000007, 0x0820, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x0824, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x0828, pkg);
			mtk_oddmr_write(comp, 0x000000f8, 0x082c, pkg);
			mtk_oddmr_write(comp, 0x000000f8, 0x0830, pkg);
			mtk_oddmr_write(comp, 0x000000f8, 0x0834, pkg);
			mtk_oddmr_write(comp, 0x0000ffea, 0x0838, pkg);
		} else {
			mtk_oddmr_write(comp, 0x00000000, 0x183c, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x1800, pkg);
			mtk_oddmr_write(comp, 0x00000009, 0x1804, pkg);
			mtk_oddmr_write(comp, 0x00007fff, 0x1808, pkg);
			mtk_oddmr_write(comp, 0x00008008, 0x180c, pkg);
			mtk_oddmr_write(comp, 0x00008008, 0x1810, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x1814, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x1818, pkg);
			mtk_oddmr_write(comp, 0x00000008, 0x181c, pkg);
			mtk_oddmr_write(comp, 0x00000010, 0x1820, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x1824, pkg);
			mtk_oddmr_write(comp, 0x00000020, 0x1828, pkg);
			mtk_oddmr_write(comp, 0x00000001, 0x183c, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x1800, pkg);
			mtk_oddmr_write(comp, 0x00000009, 0x1804, pkg);
			mtk_oddmr_write(comp, 0x00007fff, 0x1808, pkg);
			mtk_oddmr_write(comp, 0x00008008, 0x180c, pkg);
			mtk_oddmr_write(comp, 0x00008008, 0x1810, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x1814, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x1818, pkg);
			mtk_oddmr_write(comp, 0x00000008, 0x181c, pkg);
			mtk_oddmr_write(comp, 0x00000010, 0x1820, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x1824, pkg);
			mtk_oddmr_write(comp, 0x00000020, 0x1828, pkg);
			mtk_oddmr_write(comp, 0x00000002, 0x183c, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x1800, pkg);
			mtk_oddmr_write(comp, 0x00000009, 0x1804, pkg);
			mtk_oddmr_write(comp, 0x00007fff, 0x1808, pkg);
			mtk_oddmr_write(comp, 0x00008008, 0x180c, pkg);
			mtk_oddmr_write(comp, 0x00008008, 0x1810, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x1814, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x1818, pkg);
			mtk_oddmr_write(comp, 0x00000008, 0x181c, pkg);
			mtk_oddmr_write(comp, 0x00000010, 0x1820, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x1824, pkg);
			mtk_oddmr_write(comp, 0x00000020, 0x1828, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x1600, pkg);
			mtk_oddmr_write(comp, 0x000000ff, 0x1604, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x1608, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x160c, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x1610, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x1614, pkg);
			mtk_oddmr_write(comp, 0x000000ff, 0x1618, pkg);
			mtk_oddmr_write(comp, 0x000000ff, 0x161c, pkg);
			mtk_oddmr_write(comp, 0x00000007, 0x1620, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x1624, pkg);
			mtk_oddmr_write(comp, 0x00000000, 0x1628, pkg);
			mtk_oddmr_write(comp, 0x000000f8, 0x162c, pkg);
			mtk_oddmr_write(comp, 0x000000f8, 0x1630, pkg);
			mtk_oddmr_write(comp, 0x000000f8, 0x1634, pkg);
			mtk_oddmr_write(comp, 0x0000ffea, 0x1638, pkg);
		}
		break;
	default:
		break;
	}

	if (oddmr_data->data->od_version >= MTK_OD_V4) {
		mtk_oddmr_write(comp, 0xFF, MT6991_DISP_ODDMR_UDMA_W_CTR_23, pkg);
		//reg_req_rsp_en_mode =1, reg_req_write_done_sel=1
		mtk_oddmr_write(comp, 0x05, MT6991_DISP_ODDMR_UDMA_W_CTR_1D, pkg);
	} else if (oddmr_data->data->od_version >= MTK_OD_V2) {
		mtk_oddmr_write(comp, 0xFF, MT6991_DISP_ODDMR_UDMA_W_CTR_23, pkg);
		mtk_oddmr_write(comp, 0x01, MT6991_DISP_ODDMR_UDMA_W_CTR_1D, pkg);
	} else {
		mtk_oddmr_write(comp, 0xFF, DISP_ODDMR_UDMA_W_CTR_23, pkg);
		mtk_oddmr_write(comp, 0x01, DISP_ODDMR_UDMA_W_CTR_16, pkg);
	}
}

static void mtk_oddmr_set_pq(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *pkg, struct mtk_oddmr_pq_param *pq)
{
	struct mtk_oddmr_pq_pair *param;
	uint32_t cnt;
	int i;

	ODDMRAPI_LOG("+\n");
	param = pq->param;
	cnt = pq->counts;
	if (0 == cnt || NULL == param) {
		ODDMRFLOW_LOG("pq is NULL\n");
	} else {
		for (i = 0; i < cnt; i++) {
			ODDMRLOW_LOG("i %d, 0x%x 0x%x\n", i, param[i].addr, param[i].value);
			mtk_oddmr_write(comp, param[i].value, param[i].addr, pkg);
		}
	}
}

/* top,dither,common pq, udma */
static void mtk_oddmr_od_common_init(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	uint32_t value = 0, mask = 0;

	ODDMRAPI_LOG("+\n");
	/* top */
	if (oddmr_data->data->od_version >= MTK_OD_V4)
		SET_VAL_MASK(value, mask, 0, REG_OD_SPR_PACK_EN); //not use spr pack
	SET_VAL_MASK(value, mask, 0, REG_OD_EN);
	SET_VAL_MASK(value, mask, od_param->od_basic_info.basic_param.od_mode, REG_OD_MODE);
	if (oddmr_data->data->od_version >= MTK_OD_V2)
		mtk_oddmr_write(comp, value, MT6991_DISP_ODDMR_OD_CTRL_EN, pkg);
	else {
		mtk_oddmr_write(comp, value, DISP_ODDMR_OD_CTRL_EN, pkg);
		if (od_param->od_basic_info.basic_param.dither_sel == 1) {
			mtk_oddmr_write(comp, od_param->od_basic_info.basic_param.dither_ctl,
					DISP_ODDMR_DITHER_CTR_1, pkg);
			mtk_oddmr_write(comp, 0, DISP_ODDMR_DITHER_12TO11_BYPASS, pkg);
			mtk_oddmr_write(comp, 1, DISP_ODDMR_DITHER_12TO10_BYPASS, pkg);
		} else if (od_param->od_basic_info.basic_param.dither_sel == 2) {
			mtk_oddmr_write(comp, od_param->od_basic_info.basic_param.dither_ctl,
					DISP_ODDMR_DITHER_CTR_2, pkg);
			mtk_oddmr_write(comp, 1, DISP_ODDMR_DITHER_12TO11_BYPASS, pkg);
			mtk_oddmr_write(comp, 0, DISP_ODDMR_DITHER_12TO10_BYPASS, pkg);
		} else if (od_param->od_basic_info.basic_param.dither_sel == 0) {
			mtk_oddmr_write(comp, 1, DISP_ODDMR_DITHER_12TO11_BYPASS, pkg);
			mtk_oddmr_write(comp, 1, DISP_ODDMR_DITHER_12TO10_BYPASS, pkg);
		}
	}
	/* od basic pq */
	mtk_oddmr_set_pq(comp, pkg, &od_param->od_basic_info.basic_pq);
}

/* top,dither,common pq, udma */
static void mtk_oddmr_od_common_init_dual(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	ODDMRAPI_LOG("+\n");
	mtk_oddmr_od_common_init(comp, pkg);
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

		mtk_oddmr_od_common_init(comp1, pkg);
	}
}

/*
 *od_dummy_0 = bit0~bit4,bit7 always 1
 *hscaling = hsacling_enable ? (h_2x4x_sel ? 4 : 2) : 1
 *hsize_align = hscaling_en ? (h_2x4x_sel ?
 *      DIV_ROUND_UP(width, 8) * 8 : DIV_ROUND_UP(width, 4) * 4) : width;
 *hsize_scale = hsize_align / hscaling
 *od_dummy_1 = hsize_scale * merge_line
 *vsize_scale = height / vscaling;
 *od_dummy_2 = vsize_scale / merge_lines;
 *od_dummy_3 = merge_line - 1
 */
static void mtk_oddmr_od_dummy(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;
	uint32_t hscaling, h_2x4x_sel, vscaling, hsize_align, hsize_scale, scaling_mode;
	uint32_t hscaling_en, merge_lines, value, mask, width, height, vsize_scale;

	ODDMRAPI_LOG("+\n");
	if (priv->data->mmsys_id != MMSYS_MT6989)
		return;

	if (oddmr_data == NULL)
		return;

	width = oddmr_data->cfg.comp_in_width;
	height = oddmr_data->cfg.height;
	scaling_mode = oddmr_data->primary_data->od_primary.scaling_mode_cur;

	ODDMRFLOW_LOG("scaling_mode %u,width %u\n",scaling_mode,width);
	hscaling_en = (scaling_mode & BIT(0)) ? 1 : 0;
	ODDMRFLOW_LOG("hscaling_en %u\n",hscaling_en);
	vscaling = (scaling_mode & BIT(1)) ? 2 : 1;
	h_2x4x_sel = (scaling_mode & BIT(2)) ? 1 : 0;
	hscaling = hscaling_en ? (h_2x4x_sel ? 4 : 2) : 1;

	hsize_align = hscaling_en ?
		(h_2x4x_sel ?
		DIV_ROUND_UP(width, 8) * 8 : DIV_ROUND_UP(width, 4) * 4)
		: width;
	hsize_scale = hsize_align / hscaling;
	merge_lines = oddmr_data->od_data.merge_lines;

	ODDMRFLOW_LOG("hscaling %u h_2x4x_sel %u hsize_align %u hsize_scale %u merge_lines %u\n",
		hscaling, h_2x4x_sel, hsize_align, hsize_scale, merge_lines);
	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_CUR_LINE_BUFFER_DE_2P_ALIGN);
	SET_VAL_MASK(value, mask, 1, REG_UDMA_HSIZE_USER_MODE);
	SET_VAL_MASK(value, mask, 1, REG_UDMA_VSIZE_USER_MODE);
	SET_VAL_MASK(value, mask, 1, REG_HVSP2UDMA_W_LAST_MASK);
	SET_VAL_MASK(value, mask, 1, REG_BUF_LV_INVERSE);
	SET_VAL_MASK(value, mask, 1, REG_BYPASS_MIU2SMI_W_BRIDGE);
	mtk_oddmr_write(comp, value, DISP_ODDMR_OD_DUMMY_0, pkg);

	value = hsize_scale * merge_lines;
	mtk_oddmr_write(comp, value, DISP_ODDMR_OD_DUMMY_1, pkg);
	vsize_scale = height / vscaling;
	value = vsize_scale / merge_lines;
	ODDMRFLOW_LOG("vsize_scale %u, vscaling %u\n", vsize_scale, vscaling);
	mtk_oddmr_write(comp, value, DISP_ODDMR_OD_DUMMY_2, pkg);
	value = merge_lines - 1;
	mtk_oddmr_write(comp, value, DISP_ODDMR_OD_DUMMY_3, pkg);
}

static void mtk_oddmr_od_hsk_6985(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	uint32_t hsk_0, hsk_1, hsk_2, merge_lines;

	if (oddmr_data == NULL)
		return;

	merge_lines = oddmr_data->od_data.merge_lines;
	hsk_0 = oddmr_data->cfg.comp_in_width * merge_lines;
	hsk_1 = oddmr_data->cfg.height / merge_lines;
	hsk_2 = (4368 + hsk_0) / 16;

	mtk_oddmr_write(comp, hsk_0, DISP_ODDMR_OD_HSK_0, pkg);
	mtk_oddmr_write(comp, hsk_1, DISP_ODDMR_OD_HSK_1, pkg);
	mtk_oddmr_write(comp, hsk_2,
			DISP_ODDMR_OD_HSK_2, pkg);
	mtk_oddmr_write(comp, 0xFFF,
			DISP_ODDMR_OD_HSK_3, pkg);
	mtk_oddmr_write(comp, od_param->od_basic_info.basic_param.od_hsk_4,
			DISP_ODDMR_OD_HSK_4, pkg);
}

static void mtk_oddmr_od_hsk_6989(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	uint32_t comp_width, hsk_0, hsk_1, hsk_2;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRAPI_LOG("+\n");
	if (oddmr_data == NULL)
		return;
	//merge_lines = oddmr_data->od_data.merge_lines;
	hsk_0 = oddmr_data->cfg.comp_in_width / 2;
	hsk_1 = oddmr_data->cfg.height;

	comp_width = oddmr_data->cfg.comp_in_width;
	if(oddmr_data->data->p_num != 0)
		hsk_2 = comp_width / oddmr_data->data->p_num;
	else
		hsk_2 = comp_width / 2;

	mtk_oddmr_write(comp, hsk_0, DISP_ODDMR_OD_HSK_0, pkg);
	mtk_oddmr_write(comp, hsk_1, DISP_ODDMR_OD_HSK_1, pkg);
	mtk_oddmr_write(comp, hsk_2, DISP_ODDMR_OD_HSK_2, pkg);
	mtk_oddmr_write(comp, 1, DISP_ODDMR_OD_HSK_3, pkg);
	mtk_oddmr_write(comp, 0x8003, DISP_ODDMR_OD_HSK_4, pkg);
}

static void mtk_oddmr_od_hsk(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	uint32_t hsk_0, hsk_1, hsk_2, merge_lines;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRAPI_LOG("+\n");
	if (oddmr_data == NULL)
		return;
	if (oddmr_data->data->od_version >= MTK_OD_V4) {
		//hsk_0, hsk_1 not used after mt6995
		hsk_2 = 1;
		ODDMRAPI_LOG("de_align4_en %d\n", oddmr_data->od_data.de_align4_en);
		mtk_oddmr_write(comp, hsk_2, DISP_ODDMR_OD_HSK_2, pkg);
		mtk_oddmr_write(comp, 0, DISP_ODDMR_OD_HSK_3, pkg);
		if (oddmr_data->od_data.de_align4_en)
			mtk_oddmr_write(comp, 0x8008, DISP_ODDMR_OD_HSK_4, pkg);
		else
			mtk_oddmr_write(comp, 0x8003, DISP_ODDMR_OD_HSK_4, pkg);
		return;
	}

	merge_lines = oddmr_data->od_data.merge_lines;
	hsk_0 = DIV_ROUND_UP(oddmr_data->cfg.comp_in_width * merge_lines, 2); //2p-align/2
	if (oddmr_data->set_partial_update == MTK_PARTIAL_UPDATE_SISO) {//OD_PU
		unsigned int top_overhead_v =
						(!comp->mtk_crtc->tile_overhead_v.top_overhead_v)
						? 0 : oddmr_data->tile_overhead_v.top_overhead_v;
		unsigned int bot_overhead_v =
						(!comp->mtk_crtc->tile_overhead_v.bot_overhead_v)
						? 0 : oddmr_data->tile_overhead_v.bot_overhead_v;
		ODDMRAPI_LOG("PU=1: roi_height %d, overhead_v T %d B %d\n",
					oddmr_data->roi_height,top_overhead_v, bot_overhead_v);
		hsk_1 = (oddmr_data->roi_height + top_overhead_v + bot_overhead_v)
				/ merge_lines;
	} else
		hsk_1 = oddmr_data->cfg.height / merge_lines;
	hsk_2 = 1;
	ODDMRAPI_LOG("hsk_0 %d, hsk_1 %d\n", hsk_0, hsk_1);
	mtk_oddmr_write(comp, hsk_0, DISP_ODDMR_OD_HSK_0, pkg);
	mtk_oddmr_write(comp, hsk_1, DISP_ODDMR_OD_HSK_1, pkg);
	mtk_oddmr_write(comp, hsk_2, DISP_ODDMR_OD_HSK_2, pkg);
	mtk_oddmr_write(comp, 0, DISP_ODDMR_OD_HSK_3, pkg);
	mtk_oddmr_write(comp, 0x8003, DISP_ODDMR_OD_HSK_4, pkg);
}

static void mtk_oddmr_od_init_end(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint32_t value = 0, mask = 0;

	ODDMRAPI_LOG("+\n");
	if (oddmr_data->data->od_version >= MTK_OD_V2 && oddmr_data->od_data.od_enable == 0) {
		ODDMRAPI_LOG("od_en %d\n",oddmr_data->od_data.od_enable);
		return;
	}
	//od reset
	if (oddmr_data->data->od_version >= MTK_OD_V2) {
		mtk_oddmr_set_top_clk_force(comp, 1, handle); //needed by writing sram and udma init
		mtk_oddmr_set_od_clk(comp, 1, handle);
		mtk_oddmr_write(comp, 0x200, MT6991_DISP_ODDMR_OD_SW_RESET, handle);
		mtk_oddmr_write(comp, 0, MT6991_DISP_ODDMR_OD_SW_RESET, handle);
	} else {
		mtk_oddmr_write(comp, 0x200, DISP_ODDMR_OD_SW_RESET, handle);
		mtk_oddmr_write(comp, 0, DISP_ODDMR_OD_SW_RESET, handle);
	}
	mtk_oddmr_od_udma_init(comp, handle);
	if (mtk_drm_helper_get_opt(priv->helper_opt,
		MTK_DRM_OPT_ODDMR_OD_AEE)) {
		/* better hw aee check method in future */
		mtk_oddmr_write_mask(comp, ODDMR_IRQ_MASK_VAL,
			DISP_ODDMR_IRQ_MASK, ODDMR_IRQ_MASK_VAL, handle);
		if (oddmr_data->data->od_version >= MTK_OD_V2)
			mtk_oddmr_write(comp, 1, MT6991_DISP_ODDMR_UDMA_R_CTRL88, handle);
		else
			mtk_oddmr_write(comp, 1, DISP_ODDMR_UDMA_R_CTRL88, handle);
	}
	if (oddmr_data->data->od_version >= MTK_OD_V4) {
		SET_VAL_MASK(value, mask, 1, REG_HV_TIMING_INFO_SEL);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_OD_TIMING_DETECT_0, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 1, REG_OD_RB_EN);
		SET_VAL_MASK(value, mask, 0, REG_OD_RB_MODE);
		mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_UDMA_R_CTRL88, mask, handle);
		mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_UDMA_W_CTR_82, mask, handle);
	}
	//force clk off
	if (oddmr_data->data->od_version >= MTK_OD_V2)
		mtk_oddmr_od_hsk(comp, handle);
	else if (priv->data->mmsys_id == MMSYS_MT6985)
		mtk_oddmr_od_hsk_6985(comp, handle);
	else {
		mtk_oddmr_od_hsk_6989(comp, handle);
		mtk_oddmr_od_dummy(comp, handle);
	}

	//bypass off
	mtk_oddmr_write(comp, 0,
			DISP_ODDMR_TOP_OD_BYASS, handle);
	if (oddmr_data->data->od_version < MTK_OD_V2)
		mtk_oddmr_write(comp, 1,
				DISP_ODDMR_TOP_HRT0_BYPASS, handle);

	if (oddmr_data->data->od_version == MTK_OD_V2 && oddmr_data->od_data.od_update_sram == 0 &&
			!oddmr_data->dmr_enable)
		mtk_oddmr_set_top_clk_force(comp, 0, handle); //no need to update sram table, top_clk can be closed

}

static void mtk_oddmr_od_init_end_dual(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	ODDMRFLOW_LOG("+\n");
	mtk_oddmr_od_init_end(comp, handle);
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

		mtk_oddmr_od_init_end(comp1, handle);
	}
}

/* return hscaling and vscaling */
void mtk_oddmr_od_get_scaling(uint32_t scaling_mode, uint32_t *hscaling, uint32_t *vscaling)
{
	uint32_t h_2x4x_sel;

	ODDMRAPI_LOG("+\n");
	*hscaling = (scaling_mode & BIT(0)) > 0 ? 2 : 1;
	*vscaling = (scaling_mode & BIT(1)) > 0 ? 2 : 1;
	h_2x4x_sel = (scaling_mode & BIT(2)) > 0 ? 2 : 1;
	*hscaling = (*hscaling) * h_2x4x_sel;
	ODDMRAPI_LOG("od_bpp_h, od_bpp_v, od_bpp_2x4x, %d, %d, %d\n", *hscaling, *vscaling, h_2x4x_sel);
}

/* return 100 x byte per pixel */
int mtk_oddmr_od_bpp(struct mtk_ddp_comp *comp, int mode, uint32_t scaling_mode)
{
	int bits, ret = 100;
	uint32_t hscaling, vscaling;

	ODDMRAPI_LOG("+\n");
	mtk_oddmr_od_get_scaling(scaling_mode, &hscaling, &vscaling);
	switch (mode) {
	case OD_MODE_0:
	case OD_MODE_5:
		bits = 12;
		break;
	case OD_MODE_1:
		bits = 16;
		break;
	case OD_MODE_2:
		bits = 18;
		break;
	case OD_MODE_6:
		bits = 15;
		break;
	case OD_MODE_7:
		bits = 24;
		break;
	default:
		bits = 24;
		break;
	}
	/* double for R & W */
	ret = 2 * ret;
	ret = ret * bits / ((int)hscaling * (int)vscaling * 8);
	ODDMRAPI_LOG("od hrt %d\n", ret);
	return ret;
}

static int mtk_oddmr_od_scaling_mode_to_sel(uint32_t scaling_mode)
{
	switch (scaling_mode) {
	case MTK_OD_SCALING_MODE_H:
		return 1;
	case MTK_OD_SCALING_MODE_M:
		return 2;
	case MTK_OD_SCALING_MODE_L:
		return 3;
	default:
		return -1;
	}
}

static int mtk_oddmr_od_tc_data_size(struct mtk_ddp_comp *comp, uint32_t scaling_mode)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_tc_param *od_tc = NULL;
	int mode_sel = -1;
	uint32_t hscaling, vscaling, bpp;
	uint32_t comp_width, merge_lines, hsize, hsize_align, full_height, vsize;
	uint32_t pic_height, pic_width, slice_height, slice_width, slice_num;
	uint32_t data_bytes, data_bytes_aligned;

	ODDMRAPI_LOG("+\n");
	mode_sel = mtk_oddmr_od_scaling_mode_to_sel(scaling_mode);
	if (mode_sel == -1) {
		PCPR_ERR("%s scaling_mode %d is not supported\n", __func__, scaling_mode);
		return -1;
	}

	od_tc = &oddmr_data->od_data.od_tc;
	/* scaling mode */
	mtk_oddmr_od_get_scaling(scaling_mode, &hscaling, &vscaling);
	ODDMRFLOW_LOG("scaling_mode %u hscaling %u vscaling %u\n", scaling_mode, hscaling, vscaling);

	/* hsize, vsize */
	comp_width = oddmr_data->cfg.comp_in_width;
	full_height = oddmr_data->cfg.height;
	od_tc->full_width = comp_width;
	od_tc->full_height = full_height;

	merge_lines = 1;
	hsize = comp_width * merge_lines;
	if (hscaling == 4)
		hsize_align = DIV_ROUND_UP(hsize, 8) * 8;
	else
		hsize_align = hsize;
	vsize = full_height / merge_lines;
	ODDMRFLOW_LOG("comp_width %u full_height %u merge_lines %u hsize %u hsize_align %u vsize %u\n",
		comp_width, full_height, merge_lines, hsize, hsize_align, vsize);

	/* unaligned data size: num of bytes for full frame*/
	bpp = 8; //both 422 and 444 have bpp=8
	data_bytes = comp_width * full_height * bpp / hscaling / vscaling / 8;

	/* TC param */
	slice_height = od_tc->slice_height;
	slice_num = od_tc->slice_num;
	if (vsize % (vscaling * slice_height) != 0) {
		PCPR_ERR("%s: vsize %u not aligned to (vscaling %u * slice_height %u)\n",
			__func__, vsize, vscaling, slice_height);
		ODDMRFLOW_LOG("data_bytes %u = data_bytes_aligned\n", data_bytes);
		od_tc->data_bytes[mode_sel - 1] = data_bytes;
		od_tc->data_bytes_aligned[mode_sel - 1] = data_bytes;
		return -1;
	}
	if (hsize_align % (hscaling * slice_num) != 0) {
		PCPR_ERR("%s: hsize_align %u not aligned to (hscaling %u * slice_num %u)\n",
			__func__, hsize_align, hscaling, slice_num);
		ODDMRFLOW_LOG("data_bytes %u = data_bytes_aligned\n", data_bytes);
		od_tc->data_bytes[mode_sel - 1] = data_bytes;
		od_tc->data_bytes_aligned[mode_sel - 1] = data_bytes;
		return -1;
	}
	pic_height = vsize / vscaling;
	pic_width = hsize_align / hscaling;
	slice_width = pic_width / slice_num;
	ODDMRFLOW_LOG("TC param: slice_num %u pic_height %u pic_width %u\n",
		slice_num, pic_height, pic_width);
	ODDMRFLOW_LOG("TC param: slice_height %u slice_width %u\n",
		slice_height, slice_width);

	/* aligned data size: num of bytes for full frame*/
	data_bytes = comp_width * full_height * bpp / hscaling / vscaling / 8;
	data_bytes_aligned
		= DIV_ROUND_UP(slice_width * slice_height * bpp, 144) * 144
			* slice_num * (pic_height / slice_height) / 8;
	ODDMRFLOW_LOG("data_bytes %u data_bytes_aligned %u\n", data_bytes, data_bytes_aligned);
	od_tc->data_bytes[mode_sel - 1] = data_bytes;
	od_tc->data_bytes_aligned[mode_sel - 1] = data_bytes_aligned;
	return 0;
}

/* TC mode: compute data size for all scaling mode */
static int mtk_oddmr_od_tc_data_size_update(struct mtk_ddp_comp *comp)
{
	int ret = 0;

	ODDMRAPI_LOG("+\n");
	if (mtk_oddmr_od_tc_data_size(comp, MTK_OD_SCALING_MODE_H) < 0)
		ret = -1;
	if (mtk_oddmr_od_tc_data_size(comp, MTK_OD_SCALING_MODE_M) < 0)
		ret = -1;
	if (mtk_oddmr_od_tc_data_size(comp, MTK_OD_SCALING_MODE_L) < 0)
		ret = -1;
	return ret;
}

/* MT6991 return 100 x byte per pixel */
int mtk_oddmr_od_bpp_v(struct mtk_ddp_comp *comp, int mode, uint32_t scaling_mode)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_tc_param *od_tc = NULL;
	int bits, ret = 100, mode_sel = -1;
	uint32_t hscaling, vscaling;
	uint32_t align_ratio = 100, data_bytes, data_bytes_aligned;

	ODDMRAPI_LOG("+\n");
	mtk_oddmr_od_get_scaling(scaling_mode, &hscaling, &vscaling);
	if (oddmr_data->data->od_tc_support && mode == OD_MODE_8) {
		mode_sel = mtk_oddmr_od_scaling_mode_to_sel(scaling_mode);
		if (mode_sel == -1) {
			PCPR_ERR("%s scaling_mode %d is not supported\n", __func__, scaling_mode);
			mode_sel = 1; //using max solution, MTK_OD_SCALING_MODE_H
		}
		od_tc = &oddmr_data->od_data.od_tc;
		if (od_tc->full_width != oddmr_data->cfg.comp_in_width
			|| od_tc->full_height != oddmr_data->cfg.height)
			mtk_oddmr_od_tc_data_size_update(comp); //in case h/w changed
		bits = 8;
		data_bytes = od_tc->data_bytes[mode_sel - 1];
		data_bytes_aligned = od_tc->data_bytes_aligned[mode_sel - 1];
		if (data_bytes == 0 || data_bytes_aligned == 0) {
			align_ratio = 100;
			PCPR_ERR("%s: mode %d bpp %d data_bytes %u aligned %u align_ratio %u\n",
				__func__, mode, bits, data_bytes, data_bytes_aligned, align_ratio);
		} else {
			align_ratio = DIV_ROUND_UP(data_bytes_aligned * 100, data_bytes);
			ODDMRAPI_LOG("mode %d bpp %d data_bytes %u aligned %u align_ratio %u\n",
				mode, bits, data_bytes, data_bytes_aligned, align_ratio);
		}
		oddmr_data->od_data.bpp = bits;
		/* double for R & W */
		ret = 2 * ret;
		ret = DIV_ROUND_UP(ret * bits * (int)align_ratio, (int)hscaling * (int)vscaling * 8 * 100);
		ODDMRAPI_LOG("od hrt %d\n", ret);
		return ret;
	}

	if (oddmr_data->od_data.spr_rgbg_mode == 1 &&//spr_rgbg_mode=0 after mt6995.
		(oddmr_data->spr_enable == 1 && oddmr_data->spr_relay == 0 &&
		(oddmr_data->spr_format == MTK_PANEL_RGBG_BGRG_TYPE ||
		oddmr_data->spr_format == MTK_PANEL_BGRG_RGBG_TYPE))) {
		switch (mode) {
		case OD_MODE_0:
		case OD_MODE_5:
			bits = 8;
			break;
		case OD_MODE_1:
			bits = 12;
			break;
		case OD_MODE_2:
			bits = 12;
			break;
		case OD_MODE_6:
			bits = 10;
			break;
		case OD_MODE_7:
			bits = 16;
			break;
		default:
			bits = 16;
			break;
		}
	} else {
		switch (mode) {
		case OD_MODE_0:
		case OD_MODE_5:
			bits = 12;
			break;
		case OD_MODE_1:
			bits = 16;
			break;
		case OD_MODE_2:
			bits = 18;
			break;
		case OD_MODE_6:
			bits = 15;
			break;
		case OD_MODE_7:
			bits = 24;
			break;
		default:
			bits = 24;
			break;
		}
	}
	oddmr_data->od_data.bpp = bits;
	ODDMRAPI_LOG("od_data.bpp= %d, mode= %d, spr_enable = %d, spr_relay =%d, spr_format= %d\n",
			oddmr_data->od_data.bpp, mode, oddmr_data->spr_enable,
			oddmr_data->spr_relay, oddmr_data->spr_format);
	/* double for R & W */
	ret = 2 * ret;
	ret = DIV_ROUND_UP(ret * bits, (int)hscaling * (int)vscaling * 8);
	ODDMRAPI_LOG("od hrt %d\n", ret);
	return ret;
}

/* channel: 0:B 1:G 2:R */
static int mtk_oddmr_od_get_bpc(uint32_t od_mode, uint32_t channel)
{
	int bpc = 0;

	ODDMRAPI_LOG("+\n");
	switch (od_mode) {
	case OD_MODE_0:
	case OD_MODE_5:
		bpc = 4;
		break;
	case OD_MODE_1:
		if (channel == 1)
			bpc = 6;
		else
			bpc = 5;
		break;
	case OD_MODE_2:
		bpc = 6;
		break;
	case OD_MODE_6:
		bpc = 5;
		break;
	case OD_MODE_7:
		bpc = 8;
		break;
	default:
		bpc = 4;
		break;
	}
	return bpc;
}

/*
 * hscaling : 1,2,4; vscaling: 1,2
 * Width = align_up(Width, 8)
 * channel size = align_up(Width / hscaling x bpc, 128) x Height / vscaling / 8
 */
static uint32_t mtk_oddmr_od_get_data_size(struct mtk_ddp_comp *comp, uint32_t width, uint32_t height,
		uint32_t scaling_mode, uint32_t od_mode, uint32_t channel)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_tc_param *od_tc = NULL;
	uint32_t hscaling, vscaling, bpc, size, width_up;
	uint32_t data_bytes, data_bytes_aligned;
	int mode_sel = -1;

	ODDMRAPI_LOG("+\n");
	if (oddmr_data->data->od_tc_support && od_mode == OD_MODE_8) {
		mode_sel = mtk_oddmr_od_scaling_mode_to_sel(scaling_mode);
		if (mode_sel == -1) {
			PCPR_ERR("%s scaling_mode %d is not supported\n", __func__, scaling_mode);
			mode_sel = 1; //using max solution, MTK_OD_SCALING_MODE_H
		}
		od_tc = &oddmr_data->od_data.od_tc;
		if (od_tc->full_width != width
			|| od_tc->full_height != height)
			mtk_oddmr_od_tc_data_size_update(comp); //in case h/w changed
		data_bytes = od_tc->data_bytes[mode_sel - 1];
		data_bytes_aligned = od_tc->data_bytes_aligned[mode_sel - 1];
		if (data_bytes == 0 || data_bytes_aligned == 0) {
			PCPR_ERR("%s: mode %d data_bytes %u data_bytes_aligned %u\n",
				__func__, od_mode, data_bytes, data_bytes_aligned);
		} else {
			size = data_bytes_aligned;
			ODDMRAPI_LOG("mode %d data size unaligned %u data size %u\n",
				od_mode, data_bytes, size);
			return size;
		}
	}

	mtk_oddmr_od_get_scaling(scaling_mode, &hscaling, &vscaling);
	if (oddmr_data->data->od_version >= MTK_OD_V2) {
		mtk_oddmr_od_bpp_v(comp, od_mode, scaling_mode);
		bpc = oddmr_data->od_data.bpp;
	} else
		bpc = mtk_oddmr_od_get_bpc(od_mode, channel);
	mtk_oddmr_od_get_scaling(scaling_mode, &hscaling, &vscaling);
	width_up = DIV_ROUND_UP(width, 8) * 8;
	size = width / hscaling * bpc;
	size = DIV_ROUND_UP(size, OD_H_ALIGN_BITS);
	size = size * OD_H_ALIGN_BITS * height / vscaling / 8;

	ODDMRLOW_LOG("width %u width_up %u hscaling %u vscaling %u bpc %u\n",
		width, width_up, hscaling, vscaling, bpc);
	ODDMRLOW_LOG("table mode %u channel %u data size %u\n", od_mode, channel, size);
	return size;
}

static void mtk_oddmr_od_srt_cal(struct mtk_ddp_comp *comp, int en)
{
	struct mtk_disp_oddmr *oddmr_data;
	struct mtk_oddmr_od_param *od_param;
	uint32_t srt = 0, scaling_mode, od_mode, vrefresh;

	ODDMRAPI_LOG("+\n");
	if (comp == NULL)
		return;
	oddmr_data = comp_to_oddmr(comp);
	od_param = &oddmr_data->primary_data->od_primary.od_param;
	if (en) {
		scaling_mode = oddmr_data->primary_data->od_primary.scaling_mode_cur;
		od_mode = od_param->od_basic_info.basic_param.od_mode;
		srt += mtk_oddmr_od_get_data_size(comp, oddmr_data->cfg.comp_in_width,
			oddmr_data->cfg.height, scaling_mode, od_mode, 0);
		if (oddmr_data->data->od_version < MTK_OD_V2) {
			srt += mtk_oddmr_od_get_data_size(comp, oddmr_data->cfg.comp_in_width,
				oddmr_data->cfg.height, scaling_mode, od_mode, 1);
			srt += mtk_oddmr_od_get_data_size(comp, oddmr_data->cfg.comp_in_width,
				oddmr_data->cfg.height, scaling_mode, od_mode, 2);
		}
		vrefresh = oddmr_data->primary_data->current_timing.vrefresh;
		//blanking ratio
		srt = DO_COMMON_DIV(srt, 1000);
		srt *= 125;
		srt = DO_COMMON_DIV(srt, 100);
		srt = srt * vrefresh;
		srt = DO_COMMON_DIV(srt, 1000);
		oddmr_data->qos_srt_odr = srt;
		oddmr_data->qos_srt_odw = srt;
	} else {
		oddmr_data->qos_srt_odr = 0;
		oddmr_data->qos_srt_odw = 0;
	}
	ODDMRAPI_LOG("srt %u -\n", srt);
}

/*
 * hscaling : 1,2,4; vscaling: 1,2
 * dram_ln_beats = roundup(merge_width*bpc/hscaling/128)
 * long_burst = dram_ln_beats / 16
 * short_burst = dram_ln_beats % 16 > 0 ? 1:0
 * short_size = dram_ln_beats % 16
 * 1. Height / vscaling % merge_lines == 0
 * 2. short_size >= 4 long_burst >= 1x16 + 10
 * 3. select merge_lines with max avg effeciency, min lines
 */
static uint32_t mtk_oddmr_od_get_udma_effi(uint32_t dram_ln_beats)
{
	uint32_t effi_avg, effi_long, effi_short, long_burst, short_burst, short_size;

	ODDMRAPI_LOG("+\n");
	effi_long = g_od_udma_effi[MAX_LONG_BURST_SIZE - 1];
	long_burst = dram_ln_beats / MAX_LONG_BURST_SIZE;
	short_burst = dram_ln_beats % MAX_LONG_BURST_SIZE > 0 ? 1 : 0;
	if (short_burst > 0) {
		short_size = dram_ln_beats % 16;
		effi_short = g_od_udma_effi[short_size - 1];
	} else {
		short_size = 0;
		effi_short = 0;
	}
	effi_avg = (effi_long * long_burst + short_burst * effi_short) / (long_burst + short_burst);
	if (short_size < 4 || long_burst < 1 || (long_burst == 1 && short_size < 10)) {
		ODDMRLOW_LOG("beats %u, burst(16x%u+%u) effi %u skip\n",
			dram_ln_beats, long_burst, short_size, effi_avg);
		effi_avg = 0;
	}
	return effi_avg;
}

static uint32_t mtk_oddmr_od_find_merge_lines(struct mtk_ddp_comp *comp, uint32_t width,
	uint32_t height, uint32_t hscaling, uint32_t vscaling, uint32_t bpc)
{
	uint32_t merge_width, dram_ln_beats, merge_lines;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRAPI_LOG("+\n");
	if (oddmr_data == NULL)
		return 1;
	if (g_od_udma_merge_lines != 0)
		merge_lines = g_od_udma_merge_lines;
	else if (oddmr_data->data->is_od_merge_lines == false)
		merge_lines = 1;
	else {
		int i, lines, min_lines = 1, effi = 0, max_effi = 0;

		for (i = 2; i < sizeof(g_od_udma_merge_lines_cand) / sizeof(uint32_t); i++) {
			lines = g_od_udma_merge_lines_cand[i];
			if (height / vscaling % lines != 0)
				continue;
			merge_width = DIV_ROUND_UP(width * lines, 8) * 8;
			dram_ln_beats = merge_width * bpc / hscaling;
			dram_ln_beats = DIV_ROUND_UP(dram_ln_beats, 128);
			effi = mtk_oddmr_od_get_udma_effi(dram_ln_beats);
			// will choose more lines if effi raise more than 400
			if (max_effi + 400 < effi) {
				max_effi = effi;
				min_lines = lines;
			}
			ODDMRLOW_LOG("merge_width %u beats %u, (%u, %u),max (%u, %u)\n",
				merge_width, dram_ln_beats, lines, effi, min_lines, max_effi);
		}
		merge_lines = min_lines;
		ODDMRAPI_LOG("find merge_lines %u with effi %u\n", min_lines, max_effi);
	}
	return merge_lines;
}

/*
 * Condition 1: (ln_offset*bpc)%(128*16) = 0
 * Condition 2: ln_offset > (merge_width/hscaling)
 * hscaling : 1,2,4; vscaling: 1,2
 * merge_width = align_up((w+gb)*merge_lines, 8)
 * merge_lines = 8,10,20
 * dram_ln_beats = roundup(merge_width*bpc/hscaling/128)
 * dram_ln_beats_aligned = align_up(dram_ln_beats, 16)
 * ln_offset = dram_ln_beats_aligned * 128 / bpc
 * channel size = dram_ln_beats_aligned*128*Height/vscaling/merge_line/8
 * If is_write == 1, write ln_offset, merge_lines, base_line_jump into od_data
 */
static uint32_t mtk_oddmr_od_get_dram_size(struct mtk_ddp_comp *comp, uint32_t width,
		uint32_t height, uint32_t scaling_mode, uint32_t od_mode, uint32_t channel, int is_write)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_tc_param *od_tc = NULL;
	uint32_t hscaling, vscaling, bpc, size, merge_width, merge_lines;
	uint32_t dram_ln_beats, dram_ln_beats_aligned, ln_offset, ln_offset_unalign;
	uint32_t hsize, hsize_align, vsize, bpp;
	uint32_t pic_height, pic_width, slice_height, slice_width, slice_num;
	uint32_t chunk_size, chunk_size_144b_num;

	ODDMRAPI_LOG("+\n");
	if (oddmr_data == NULL)
		return 0;

	if (oddmr_data->data->od_tc_support && od_mode == OD_MODE_8) {
		od_tc = &oddmr_data->od_data.od_tc;
		slice_height = od_tc->slice_height;
		slice_num = od_tc->slice_num;
		if (is_write == 1) {
			ln_offset_unalign = od_tc->chunk_size_144b_num * 8 * slice_height;
			// (ln_offset*18)%(128*16)==0: ln_offset is a multiple of 1024=128*16/gcd(18,128*16)
			ln_offset = DIV_ROUND_UP(ln_offset_unalign, 1024) * 1024;
			oddmr_data->od_data.ln_offset = ln_offset;
			oddmr_data->od_data.merge_lines = 1;
			ODDMRFLOW_LOG("table mode %u ln_offset_unalign %u ln_offset %u\n",
				od_mode, ln_offset_unalign, ln_offset);
			return 0;
		}
		mtk_oddmr_od_get_scaling(scaling_mode, &hscaling, &vscaling);
		merge_lines = 1;
		hsize = width * merge_lines;
		if (hscaling == 4)
			hsize_align = DIV_ROUND_UP(hsize, 8) * 8;
		else
			hsize_align = hsize;
		vsize = height / merge_lines;
		if (vsize % (vscaling * slice_height) != 0)
			PCPR_ERR("%s: vsize %u not aligned to (vscaling %u * slice_height %u)\n",
				__func__, vsize, vscaling, slice_height);
		if (hsize_align % (hscaling * slice_num) != 0)
			PCPR_ERR("%s: hsize_align %u not aligned to (hscaling %u * slice_num %u)\n",
				__func__, hsize_align, hscaling, slice_num);
		pic_height = vsize / vscaling;
		pic_width = hsize_align / hscaling;
		slice_width = pic_width / slice_num;
		bpp = 8; //both 422 and 444 have bpp=8
		chunk_size = DIV_ROUND_UP(slice_width * bpp, 8);
		chunk_size_144b_num = (chunk_size * 8 + 143) / 144;
		ln_offset_unalign = chunk_size_144b_num * 8 * slice_height;
		// (ln_offset*18)%(128*16)==0: ln_offset is a multiple of 1024=128*16/gcd(18,128*16)
		ln_offset = DIV_ROUND_UP(ln_offset_unalign, 1024) * 1024;
		size = ln_offset * 18 * pic_height / slice_height / 8;
		ODDMRFLOW_LOG("scaling_mode %u hscaling %u vscaling %u\n", scaling_mode, hscaling, vscaling);
		ODDMRFLOW_LOG("width %u hsize %u hsize_align %u height %u vsize %u\n",
				width, hsize, hsize_align, height, vsize);
		ODDMRFLOW_LOG("TC param: slice_num %u pic_height %u pic_width %u\n",
				slice_num, pic_height, pic_width);
		ODDMRFLOW_LOG("TC param: slice_height %u slice_width %u chunk_size %u chunk_size_144b_num %u\n",
				slice_height, slice_width, chunk_size, chunk_size_144b_num);
		ODDMRFLOW_LOG("table mode %u ln_offset_unalign %u ln_offset %u dram size %u\n",
				od_mode, ln_offset_unalign, ln_offset, size);
		return size;
	}

	if (oddmr_data->data->od_version >= MTK_OD_V2) {
		mtk_oddmr_od_bpp_v(comp, od_mode, scaling_mode);
		bpc = oddmr_data->od_data.bpp;
	} else
		bpc = mtk_oddmr_od_get_bpc(od_mode, channel);
	mtk_oddmr_od_get_scaling(scaling_mode, &hscaling, &vscaling);
	merge_lines = mtk_oddmr_od_find_merge_lines(comp, width, height, hscaling, vscaling, bpc);
	merge_width = DIV_ROUND_UP(width * merge_lines, 8) * 8;
	dram_ln_beats = merge_width * bpc / hscaling;
	dram_ln_beats = DIV_ROUND_UP(dram_ln_beats, 128);
	dram_ln_beats_aligned = DIV_ROUND_UP(dram_ln_beats, 16) * 16;
	while ((dram_ln_beats_aligned * 128) % bpc != 0)
		dram_ln_beats_aligned += 16;
	ln_offset = dram_ln_beats_aligned * 128 / bpc;
	size = dram_ln_beats_aligned * 128 * height / vscaling / merge_lines / 8;

	if (is_write == 1) {
		oddmr_data->od_data.ln_offset = ln_offset;
		oddmr_data->od_data.merge_lines = merge_lines;
		if (oddmr_data->data->od_version >= MTK_OD_V2) {
			oddmr_data->od_data.base_line_jump =
				dram_ln_beats_aligned * 128 / vscaling / merge_lines / 8;
			ODDMRFLOW_LOG("base_line_jump %u\n", oddmr_data->od_data.base_line_jump);
		}
	}

	ODDMRFLOW_LOG("width %u merge_width %u hscaling %u vscaling %u bpc %u\n",
		width, merge_width, hscaling, vscaling, bpc);
	ODDMRFLOW_LOG("table mode %u channel %u dram size %u\n", od_mode, channel, size);
	ODDMRFLOW_LOG("dram_ln_beats %u dram_ln_beats_aligned %u ln_offset %u\n",
		dram_ln_beats, dram_ln_beats_aligned, ln_offset);
	return size;
}

static void mtk_oddmr_od_set_dram(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	dma_addr_t addr = 0;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;

	ODDMRAPI_LOG("+\n");
	if (oddmr_data->data->od_version >= MTK_OD_V4) {
		if (oddmr_data->od_data.channel != NULL) {//no need to addr jump for pu after mt6995
			addr = oddmr_data->od_data.channel->dma_addr;
			mtk_oddmr_write_mask(comp, addr >> 4, MT6991_DISP_ODDMR_OD_BASE_ADDR_LSB,
				REG_FLD_MASK(REG_OD_BASE_ADDR), pkg);
			mtk_oddmr_write_mask(comp, addr >> 20, MT6991_DISP_ODDMR_OD_BASE_ADDR_MSB,
				REG_FLD_MASK(REG_OD_BASE_ADDR), pkg);
		} else {
			DDPMSG("%s buffer is invalid\n", __func__);
		}
	} else if (oddmr_data->data->od_version >= MTK_OD_V2) {
		if (oddmr_data->od_data.channel != NULL) {
			addr = oddmr_data->od_data.channel->dma_addr;
			if (oddmr_data->set_partial_update == MTK_PARTIAL_UPDATE_SISO) {//OD_PU
				if (oddmr_data->od_data.base_line_jump == 0)
					mtk_oddmr_od_get_dram_size(comp, oddmr_data->cfg.width, oddmr_data->cfg.height,
							oddmr_data->primary_data->od_primary.scaling_mode_cur,
							od_param->od_basic_info.basic_param.od_mode, 0, 1);
				ODDMRAPI_LOG("PU=1:  partial_roi.y %d, base_line_jump %d\n",
						oddmr_data->roi_y, oddmr_data->od_data.base_line_jump);
				addr += (dma_addr_t)(oddmr_data->od_data.base_line_jump)
						* (dma_addr_t)(oddmr_data->roi_y);
			}
			mtk_oddmr_write_mask(comp, addr >> 4, MT6991_DISP_ODDMR_OD_BASE_ADDR_LSB,
				REG_FLD_MASK(REG_OD_BASE_ADDR), pkg);
			mtk_oddmr_write_mask(comp, addr >> 20, MT6991_DISP_ODDMR_OD_BASE_ADDR_MSB,
				REG_FLD_MASK(REG_OD_BASE_ADDR), pkg);
		} else {
			DDPMSG("%s buffer is invalid\n", __func__);
		}
	} else {
		if ((oddmr_data->od_data.r_channel != NULL) &&
				(oddmr_data->od_data.g_channel != NULL) &&
				(oddmr_data->od_data.b_channel != NULL)) {
			addr = oddmr_data->od_data.r_channel->dma_addr;
			mtk_oddmr_write_mask(comp, addr >> 4, DISP_ODDMR_OD_BASE_ADDR_R_LSB,
					REG_FLD_MASK(REG_OD_BASE_ADDR), pkg);
			mtk_oddmr_write_mask(comp, addr >> 20, DISP_ODDMR_OD_BASE_ADDR_R_MSB,
					REG_FLD_MASK(REG_OD_BASE_ADDR), pkg);
			addr = oddmr_data->od_data.g_channel->dma_addr;
			mtk_oddmr_write_mask(comp, addr >> 4, DISP_ODDMR_OD_BASE_ADDR_G_LSB,
					REG_FLD_MASK(REG_OD_BASE_ADDR), pkg);
			mtk_oddmr_write_mask(comp, addr >> 20, DISP_ODDMR_OD_BASE_ADDR_G_MSB,
					REG_FLD_MASK(REG_OD_BASE_ADDR), pkg);
			addr = oddmr_data->od_data.b_channel->dma_addr;
			mtk_oddmr_write_mask(comp, addr >> 4, DISP_ODDMR_OD_BASE_ADDR_B_LSB,
					REG_FLD_MASK(REG_OD_BASE_ADDR), pkg);
			mtk_oddmr_write_mask(comp, addr >> 20, DISP_ODDMR_OD_BASE_ADDR_B_MSB,
					REG_FLD_MASK(REG_OD_BASE_ADDR), pkg);
		} else {
			DDPMSG("%s buffer is invalid\n", __func__);
		}
	}
}

static void mtk_oddmr_od_set_dram_dual(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	ODDMRAPI_LOG("+\n");
	mtk_oddmr_od_set_dram(comp, pkg);
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

		mtk_oddmr_od_set_dram(comp1, pkg);
	}
}

static void mtk_oddmr_od_set_res_udma(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	struct mtk_oddmr_od_tc_param *od_tc = &oddmr_data->od_data.od_tc;
	uint32_t scaling_mode, hsize_scale, od_mode, dummy_1, hsize_align, hscaling;
	uint32_t comp_width, width, height, line_offset = 0, hsize = 0, vsize = 0, merge_lines;
	uint32_t reg_value, reg_mask, is_hscaling, is_vscaling, is_h_2x4x_sel;

	ODDMRAPI_LOG("+\n");
	scaling_mode = oddmr_data->primary_data->od_primary.scaling_mode_cur;
	od_mode = od_param->od_basic_info.basic_param.od_mode;
	is_hscaling = (scaling_mode & BIT(0)) > 0 ? 1 : 0;
	is_vscaling = (scaling_mode & BIT(1)) > 0 ? 1 : 0;
	is_h_2x4x_sel = (scaling_mode & BIT(2)) > 0 ? 1 : 0;
	comp_width = oddmr_data->cfg.comp_in_width;
	width = oddmr_data->cfg.width;
	height = oddmr_data->cfg.height;
	mtk_oddmr_od_get_dram_size(comp, comp_width, height, scaling_mode, od_mode, 0, 1);
	line_offset = oddmr_data->od_data.ln_offset;
	merge_lines = oddmr_data->od_data.merge_lines;
	if (priv->data->mmsys_id == MMSYS_MT6989) {
		hsize = comp_width;
		vsize = height;
		line_offset = line_offset > hsize ? line_offset:hsize;
		ODDMRAPI_LOG("line_offset %u, hsize %u\n", line_offset, hsize);

		hscaling = is_hscaling ? (is_h_2x4x_sel ? 4 : 2) : 1;
		hsize_align = is_hscaling ?
			(is_h_2x4x_sel ?
			DIV_ROUND_UP(comp_width, 8) * 8 : DIV_ROUND_UP(comp_width, 4) * 4)
			: comp_width;
		hsize_scale = hsize_align / hscaling;
		dummy_1 = hsize_scale * merge_lines;
		ODDMRAPI_LOG("hscaling %u, hsize_align %u, hsize_scale %u\n",
			hscaling, hsize_align, hsize_scale);
		line_offset = line_offset > dummy_1 ? line_offset : dummy_1;
		ODDMRAPI_LOG("line_offset %u, dummy_1 %u\n", line_offset, dummy_1);
	} else {
		hsize = comp_width * merge_lines;
		vsize = height / merge_lines;
	}
	if (oddmr_data->data->od_version >= MTK_OD_V2) {
		mtk_oddmr_write(comp, 0, MT6991_DISP_ODDMR_OD_UMDA_CTRL_0, pkg);
		mtk_oddmr_write(comp, line_offset, MT6991_DISP_ODDMR_OD_UMDA_CTRL_1, pkg);
		mtk_oddmr_write(comp, hsize, MT6991_DISP_ODDMR_OD_UMDA_CTRL_2, pkg);
		if (oddmr_data->set_partial_update == MTK_PARTIAL_UPDATE_SISO) {//OD_PU
			unsigned int top_overhead_v =
						(!comp->mtk_crtc->tile_overhead_v.top_overhead_v)
						? 0 : oddmr_data->tile_overhead_v.top_overhead_v;
			unsigned int bot_overhead_v =
						(!comp->mtk_crtc->tile_overhead_v.bot_overhead_v)
						? 0 : oddmr_data->tile_overhead_v.bot_overhead_v;
			ODDMRAPI_LOG("PU=1: roi_height %d, overhead_v T %d B %d\n",
					oddmr_data->roi_height, top_overhead_v, bot_overhead_v);
			vsize = (oddmr_data->roi_height + top_overhead_v + bot_overhead_v)
					/ merge_lines;
		}
		mtk_oddmr_write(comp, vsize, MT6991_DISP_ODDMR_OD_UMDA_CTRL_3, pkg);
	} else {
		mtk_oddmr_write(comp, 0, DISP_ODDMR_OD_UMDA_CTRL_0, pkg);
		mtk_oddmr_write(comp, line_offset, DISP_ODDMR_OD_UMDA_CTRL_1, pkg);
		mtk_oddmr_write(comp, hsize, DISP_ODDMR_OD_UMDA_CTRL_2, pkg);
		mtk_oddmr_write(comp, vsize, DISP_ODDMR_OD_UMDA_CTRL_3, pkg);
	}
	if (oddmr_data->data->od_version >= MTK_OD_V4) {//pu setting after mt6995
		reg_value = 0; reg_mask = 0;
		SET_VAL_MASK(reg_value, reg_mask, 1, REG_PU_ENABLE); //od pu enable without od2dbi
		mtk_oddmr_write_mask(comp, reg_value, reg_013C_OD_2ND_BKA337, reg_mask, pkg);
		mtk_oddmr_write(comp, oddmr_data->roi_y, reg_0150_OD_2ND_BKA337, pkg);//pu_y_axis_0
		mtk_oddmr_write(comp, hsize, reg_0160_OD_2ND_BKA337, pkg);//pu_hsize_0
		mtk_oddmr_write(comp, vsize, reg_0170_OD_2ND_BKA337, pkg);//pu_vsize_0
		mtk_oddmr_write(comp, oddmr_data->roi_y, reg_0154_OD_2ND_BKA337, pkg);//pu_y_axis_1
		mtk_oddmr_write(comp, hsize, reg_0164_OD_2ND_BKA337, pkg);//pu_hsize_1
		mtk_oddmr_write(comp, vsize, reg_0174_OD_2ND_BKA337, pkg);//pu_vsize_1
	}
	reg_value = 0; reg_mask = 0;
	SET_VAL_MASK(reg_value, reg_mask, is_hscaling, REG_ENABLE_HSCALING);
	SET_VAL_MASK(reg_value, reg_mask, is_vscaling, REG_ENABLE_VSCALING);
	SET_VAL_MASK(reg_value, reg_mask, is_h_2x4x_sel, REG_HSD_2X4X_SEL);
	if (oddmr_data->data->od_version >= MTK_OD_V4) {
		if (is_hscaling && (od_mode == OD_MODE_2
			|| od_mode == OD_MODE_5
			|| od_mode == OD_MODE_8)) {
			oddmr_data->od_data.de_align4_en = true;
			SET_VAL_MASK(reg_value, reg_mask, 1, REG_DE_ALIGN4_EN);
		} else {
			oddmr_data->od_data.de_align4_en = false;
			SET_VAL_MASK(reg_value, reg_mask, 0, REG_DE_ALIGN4_EN);
		}
		ODDMRAPI_LOG("de_align4_en %d\n", oddmr_data->od_data.de_align4_en);
		if (od_mode == OD_MODE_8 && od_tc->tc_422)
			SET_VAL_MASK(reg_value, reg_mask, 0, REG_444TO422_BYPASS);
		else
			SET_VAL_MASK(reg_value, reg_mask, 1, REG_444TO422_BYPASS);
	} else
		SET_VAL_MASK(reg_value, reg_mask, 1, REG_DE_ALIGN8_EN);
	if (oddmr_data->data->od_version >= MTK_OD_V2) {
		if (oddmr_data->od_data.spr_rgbg_mode == 1 &&
			(oddmr_data->spr_enable == 1 && oddmr_data->spr_relay == 0 &&
				(oddmr_data->spr_format == MTK_PANEL_RGBG_BGRG_TYPE ||
				oddmr_data->spr_format == MTK_PANEL_BGRG_RGBG_TYPE)))
			SET_VAL_MASK(reg_value, reg_mask, 1, MT6991_REG_SPR_RGBG_MODE);
		else
			SET_VAL_MASK(reg_value, reg_mask, 0, MT6991_REG_SPR_RGBG_MODE);//spr_rgbg_mode=0 after mt6995
		mtk_oddmr_write_mask(comp, reg_value, MT6991_DISP_ODDMR_OD_SCALING_6, reg_mask, pkg);
	} else
		mtk_oddmr_write_mask(comp, reg_value, DISP_ODDMR_OD_SCALING_6, reg_mask, pkg);
	ODDMRAPI_LOG("w %u, h %u, comp_w %u ln_h_v %u, %u, %u, spr_format %d, OD_SCALING_6 0x%x\n",
		width, height, comp_width, line_offset, hsize, vsize, oddmr_data->spr_format, reg_value);
}

static void mtk_oddmr_od_set_res_udma_dual(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	mtk_oddmr_od_set_res_udma(comp, pkg);
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

		mtk_oddmr_od_set_res_udma(comp1, pkg);
	}
}

/*
 * TC mode: init fixed parameters.
 * Run before mtk_oddmr_od_set_res_udma which needs variable tc_422
 */
static void mtk_oddmr_od_tc_params_init(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_tc_param *od_tc = &oddmr_data->od_data.od_tc;
	struct mtk_panel_dsc_params *dsc_params;
	struct mtk_panel_spr_params *spr_params;
	uint32_t slice_height;
	unsigned int full_height = oddmr_data->cfg.height;

	ODDMRAPI_LOG("+\n");
	/* slice_height */
	spr_params = &comp->mtk_crtc->panel_ext->params->spr_params;
	if (spr_params->enable == 1 && spr_params->relay == 0 && comp->mtk_crtc->spr_is_on == 1) {
		dsc_params = &comp->mtk_crtc->panel_ext->params->dsc_params_spr_in;
		slice_height = dsc_params->slice_height;
		ODDMRFLOW_LOG("slice_height %u (SPR on), full_height %u\n", slice_height, full_height);
	} else {
		dsc_params = &comp->mtk_crtc->panel_ext->params->dsc_params;
		slice_height = dsc_params->slice_height;
		ODDMRFLOW_LOG("slice_height %u (SPR off), full_height %u\n", slice_height, full_height);
	}
	if (slice_height > 0 && (full_height % (slice_height * 2)) != 0) {
		slice_height /= 2;
		od_tc->slice_height_halved = true;
	} else {
		od_tc->slice_height_halved = false;
	}
	/* TC param init */
	od_tc->tc_422 = 0;
	od_tc->slice_num = 1;
	od_tc->slice_height = slice_height;
	ODDMRAPI_LOG("od slice_height %u -\n", slice_height);
}

/* Update params for tc_setting */
static void mtk_oddmr_od_tc_setting(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_tc_param *od_tc = &oddmr_data->od_data.od_tc;
	uint32_t slice_height = od_tc->slice_height;
	uint32_t slice_width = od_tc->slice_width;
	uint32_t chunk_size = od_tc->chunk_size;
	uint32_t bit_per_pixel, bpc, sgw;
	uint32_t hd, io, flbo, idd, ixd, rms, rbs_min;
	uint32_t mws, sb, nemb, fo, final_scale, isv, group_total, nbo, sbo, sii, sdi;

	ODDMRAPI_LOG("+\n");
	bpc = 10;
	bit_per_pixel = 128; //=16*bpp
	sgw = (slice_width + 2)/3;
	ixd = 512;

	/* flbo */
	flbo = (slice_height >= 8) ?
		(12 + (MIN(34, (slice_height - 8)) * 9 / 100)) : (2 * (slice_height - 1));
	flbo = flbo < 6 ? 6 : flbo;

	io = 6144;
	rms = 8192;

	/* idd */
	rbs_min = rms - io + (ixd * (bit_per_pixel/16)) + (sgw * flbo);
	hd = (rbs_min + ((bit_per_pixel/16) - 1)) / (bit_per_pixel/16);
	idd = hd - ixd;

	mws = 48; //for bpc = 10
	sb = 8 * chunk_size * slice_height;
	//nemb = 3 * (mws + 4 * (bpc + 1) - 2); //RGB
	nemb = 3 * mws + (4 * bpc + 4) + 2 * (4 * bpc) - 2; //YCbCr
	while ((nemb > 0) && ((sb - nemb) % mws != 0))
		nemb--;

	/* fo */
	fo = rms + nemb - ((ixd * ((bit_per_pixel/16) << 4) + 8) >> 4);
	final_scale = 8 * rms / (rms - fo);

	/* isv */
	isv = 8 * rms / (rms - io);
	isv = isv > (sgw + 8) ? (sgw + 8) : isv;

	group_total = sgw * slice_height;

	/* nbo */
	nbo = ((flbo << 11) + (slice_height - 1) - 1) / (slice_height - 1);

	/* sbo */
	sbo = (2048 * (rms - io + nemb) + group_total - 1) / group_total;

	/* sii */
	sii = (final_scale > 9) ? 2048 * fo / ((final_scale - 9) * (nbo + sbo)) : 0;
	sii = sii & 0xffff;

	/* sdi */
	sdi = (isv > 8) ? sgw / (isv - 8) : 4095;

	ODDMRFLOW_LOG("idd %u, isv %u, sii %u, sdi %u, flbo %u, nbo %u, sbo %u, fo %u\n",
		idd, isv, sii, sdi, flbo, nbo, sbo, fo);

	od_tc->idd = idd;
	od_tc->isv = isv;
	od_tc->sii = sii;
	od_tc->sdi = sdi;
	od_tc->flbo = flbo;
	od_tc->nbo = nbo;
	od_tc->sbo = sbo;
	od_tc->fo = fo;
}

/*
 * Run before mtk_oddmr_od_alloc_dram_dual which needs chunk_size_144b_num for ln_offset.
 */
static void mtk_oddmr_od_tc_init(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle, bool is_full)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_tc_param *od_tc = &oddmr_data->od_data.od_tc;
	unsigned int full_height = oddmr_data->cfg.height;
	int i;
	uint32_t scaling_mode, hscaling, vscaling, is_vscaling, od_mode;
	uint32_t comp_width, merge_lines, hsize, hsize_align, vsize, roi_y, bpp;
	uint32_t pic_height, pic_width, slice_height, slice_width, slice_num;
	uint32_t chunk_size, chunk_size_144b_num;
	uint32_t value = 0, mask = 0;
	uint8_t *tc_setting;
	uint8_t tc_setting_yuv444[128] ={
		0x12, 0x00, 0x00, 0xa0, 0x20, 0x80, 0x00, 0xa0,
		0x02, 0x1c, 0x00, 0x14, 0x02, 0x1c, 0x02, 0x1c,
		0x02, 0x00, 0x02, 0x25, 0x00, 0x20, 0x01, 0xd5,
		0x00, 0x07, 0x00, 0x0d, 0x05, 0x7a, 0x05, 0x16,
		0x18, 0x00, 0x10, 0xf0, 0x07, 0x10, 0x20, 0x00,
		0x06, 0x0f, 0x0f, 0x33, 0x0e, 0x1c, 0x2a, 0x38,
		0x46, 0x54, 0x62, 0x69, 0x70, 0x77, 0x79, 0x7b,
		0x7d, 0x7e, 0x02, 0x02, 0x22, 0x00, 0x2a, 0x40,
		0x2a, 0xbe, 0x3a, 0xfc, 0x3a, 0xfa, 0x3a, 0xf8,
		0x3b, 0x38, 0x3b, 0x78, 0x3b, 0xb6, 0x4b, 0xb6,
		0x4b, 0xf4, 0x4b, 0xf4, 0x6c, 0x34, 0x84, 0x74,
		0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
	};

	ODDMRAPI_LOG("+\n");
	/* scaling mode */
	scaling_mode = oddmr_data->primary_data->od_primary.scaling_mode_cur;
	mtk_oddmr_od_get_scaling(scaling_mode, &hscaling, &vscaling);
	ODDMRFLOW_LOG("scaling_mode %u hscaling %u vscaling %u\n", scaling_mode, hscaling, vscaling);

	/* hsize, vsize */
	comp_width = oddmr_data->cfg.comp_in_width;
	//If using merge_lines, needs to compute it here instead of in mtk_oddmr_od_set_res_udma
	merge_lines = 1;
	hsize = comp_width * merge_lines;
	if (hscaling == 4)
		hsize_align = DIV_ROUND_UP(hsize, 8) * 8;
	else
		hsize_align = hsize;
	ODDMRFLOW_LOG("comp_width %u merge_lines %u hsize %u hsize_align %u\n",
		comp_width, merge_lines, hsize, hsize_align);
	if (!is_full && oddmr_data->set_partial_update == MTK_PARTIAL_UPDATE_SISO) {//OD_PU
		unsigned int top_overhead_v =
					(!comp->mtk_crtc->tile_overhead_v.top_overhead_v)
					? 0 : oddmr_data->tile_overhead_v.top_overhead_v;
		unsigned int bot_overhead_v =
					(!comp->mtk_crtc->tile_overhead_v.bot_overhead_v)
					? 0 : oddmr_data->tile_overhead_v.bot_overhead_v;
		vsize = (oddmr_data->roi_height + top_overhead_v + bot_overhead_v) / merge_lines;
		roi_y = oddmr_data->roi_y;
		ODDMRAPI_LOG("vsize %u, roi_y %u (roi_height %d, overhead_v T %d B %d, merge_lines %u)\n",
			vsize, roi_y, oddmr_data->roi_height, top_overhead_v, bot_overhead_v, merge_lines);
	} else {
		vsize = full_height / merge_lines;
		roi_y = 0;
		ODDMRAPI_LOG("vsize %u, roi_y %u (full_height %d, merge_lines %u)\n",
			vsize, roi_y, full_height, merge_lines);
	}

	/* TC param */
	slice_height = od_tc->slice_height;
	slice_num = od_tc->slice_num;
	if (vsize % (vscaling * slice_height) != 0)
		PCPR_ERR("%s: vsize %u not aligned to (vscaling %u * slice_height %u)\n",
			__func__, vsize, vscaling, slice_height);
	if (hsize_align % (hscaling * slice_num) != 0)
		PCPR_ERR("%s: hsize_align %u not aligned to (hscaling %u * slice_num %u)\n",
			__func__, hsize_align, hscaling, slice_num);
	pic_height = vsize / vscaling;
	pic_width = hsize_align / hscaling;
	slice_width = pic_width / slice_num;
	bpp = 8; //both 422 and 444 have bpp=8
	chunk_size = DIV_ROUND_UP(slice_width * bpp, 8);
	chunk_size_144b_num = (chunk_size * 8 + 143) / 144;

	ODDMRFLOW_LOG("TC param: tc_422 %u slice_num %u pic_height %u pic_width %u\n",
		od_tc->tc_422, slice_num, pic_height, pic_width);
	ODDMRFLOW_LOG("TC param: slice_height %u slice_width %u chunk_size %u chunk_size_144b_num %u\n",
		slice_height, slice_width, chunk_size, chunk_size_144b_num);
	od_tc->pic_height = pic_height;
	od_tc->pic_width = pic_width;
	od_tc->slice_width = slice_width;
	od_tc->chunk_size = chunk_size;
	od_tc->chunk_size_144b_num = chunk_size_144b_num;

	/* TC_FMT: turn off dither for debug */
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 0, REG_R2Y_CSC_DITHER_EN_0100);
	mtk_oddmr_write_mask(comp, value, reg_0100_TC_FMT_BKA517, mask, handle);
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 0, REG_Y2R_CSC_DITHER_EN_0140);
	mtk_oddmr_write_mask(comp, value, reg_0140_TC_FMT_BKA517, mask, handle);
	/* TCE_TOP: turn on debug */
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 0, REG_SRC1_WP_SEL_0044);
	mtk_oddmr_write_mask(comp, value, reg_0044_TCE_TOP, mask, handle);
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_DEBUG_RB_ON_01C0);
	mtk_oddmr_write_mask(comp, value, reg_01C0_TCE_TOP, mask, handle);
	/* TCE_WP0: turn on checksum */
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_TC_CFG_0_011C_BIT15);
	mtk_oddmr_write_mask(comp, value, reg_011C_TCE_WP0, mask, handle);
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_DEBUG_EN_01BC);
	mtk_oddmr_write_mask(comp, value, reg_01BC_TCE_WP0, mask, handle);

	/* TC_FMT reg */
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_TC_PATH_SEL_01E0);
	mtk_oddmr_write_mask(comp, value, reg_01E0_TC_FMT_BKA517, mask, handle);
	/* TCE_WP0 reg */
	mtk_oddmr_write(comp, (slice_width + 2) / 3 - 1, reg_0100_TCE_WP0, handle);
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, slice_width % 3, REG_SLICE_WIDTH_MOD3_0104);
	mtk_oddmr_write_mask(comp, value, reg_0104_TCE_WP0, mask, handle);
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_TCE_WRAP_MODE_0180);
	SET_VAL_MASK(value, mask, slice_num - 1, REG_SLICE_NUM_M1_0180);
	mtk_oddmr_write_mask(comp, value, reg_0180_TCE_WP0, mask, handle);
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_SRC1_EN_0040);
	mtk_oddmr_write_mask(comp, value, reg_0040_TCE_TOP, mask, handle);
	/* TCD_TOP reg */
	mtk_oddmr_write(comp, 6, reg_0144_TCD_TOP, handle);
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, slice_num, REG_SLICE_NUM_014C);
	SET_VAL_MASK(value, mask, 1, REG_INPUT_TRIG_SEL_014C);
	SET_VAL_MASK(value, mask, 1, REG_READ_BACK_AUTO_VSYNC_RST_014C);
	mtk_oddmr_write_mask(comp, value, reg_014C_TCD_TOP, mask, handle);
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 0, REG_TCD_CORE_CG_BYPASS_017C);
	mtk_oddmr_write_mask(comp, value, reg_017C_TCD_TOP, mask, handle);
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_DB_OFF_01C4);
	mtk_oddmr_write_mask(comp, value, reg_01C4_TCD_TOP, mask, handle);
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 0, REG_USE_STR_TC_SETTING_01E0);
	SET_VAL_MASK(value, mask, 1, REG_422_OUT_SEL_01E0);//fixed 1
	mtk_oddmr_write_mask(comp, value, reg_01E0_TCD_TOP, mask, handle);
	/* TCDIF reg */
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_TCDIF_PATH_EN_0000);
	mtk_oddmr_write_mask(comp, value, reg_0000_TCDIF, mask, handle);
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_OW_TCDIF_W_EN_0080);
	mtk_oddmr_write_mask(comp, value, reg_0080_TCDIF, mask, handle);
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_OW_TCDIF_R_EN_0084);
	SET_VAL_MASK(value, mask, 1, REG_OW_TCDIF_SIZE_EN_0084);
	SET_VAL_MASK(value, mask, 0, REG_OW_TCDIF_R_OFF_EN_0084);
	SET_VAL_MASK(value, mask, 1, REG_OW_TCDIF_R_BLACK_EN_0084);
	mtk_oddmr_write_mask(comp, value, reg_0084_TCDIF, mask, handle);
	//reg_ow_tcdif_w_chunk_size_0098
	mtk_oddmr_write(comp, chunk_size, reg_0098_TCDIF, handle);
	//reg_ow_tcdif_w_hsize_per_chunk_009C
	mtk_oddmr_write(comp, (chunk_size + 17) / 18, reg_009C_TCDIF, handle);
	//reg_ow_tcdif_w_slice_num_00A0
	mtk_oddmr_write(comp, slice_num, reg_00A0_TCDIF, handle);
	//reg_ow_tcdif_r_chunk_size_00A4
	mtk_oddmr_write(comp, chunk_size, reg_00A4_TCDIF, handle);
	//reg_ow_tcdif_r_hsize_per_chunk_00A8
	mtk_oddmr_write(comp, (chunk_size + 17) / 18, reg_00A8_TCDIF, handle);
	//reg_ow_tcdif_r_slice_num_00AC
	mtk_oddmr_write(comp, slice_num, reg_00AC_TCDIF, handle);
	//vs begin=0x1, end=0x8
	mtk_oddmr_write(comp, 0x0801, reg_0024_TCDIF, handle);

	/* update tc_setting */
	tc_setting = tc_setting_yuv444;
	if (is_full) //compute fixed tc_setting params when init or mode change
		mtk_oddmr_od_tc_setting(comp);
	tc_setting[18] = (od_tc->idd >> 8) & 0xFF;
	tc_setting[19] = od_tc->idd & 0xFF;
	tc_setting[21] = (0 & 0xC0) | (od_tc->isv & 0x3F);
	tc_setting[22] = (od_tc->sii >> 8) & 0xFF;
	tc_setting[23] = od_tc->sii & 0xFF;
	tc_setting[24] = (0 & 0xF0) | ((od_tc->sdi >> 8) & 0x0F);
	tc_setting[25] = od_tc->sdi & 0xFF;
	tc_setting[27] = (0 & 0xE0) | (od_tc->flbo & 0x1F);
	tc_setting[28] = (od_tc->nbo >> 8) & 0xFF;
	tc_setting[29] = od_tc->nbo & 0xFF;
	tc_setting[30] = (od_tc->sbo >> 8) & 0xFF;
	tc_setting[31] = od_tc->sbo & 0xFF;
	tc_setting[34] = (od_tc->fo >> 8) & 0xFF;
	tc_setting[35] = od_tc->fo & 0xFF;

	tc_setting[88] = od_tc->tc_422;
	tc_setting[6] = (pic_height & 0xFFFF) >> 8;
	tc_setting[7] = pic_height & 0xFF;
	tc_setting[8] = (pic_width & 0xFFFF) >> 8;
	tc_setting[9] = pic_width & 0xFF;
	tc_setting[10] = (slice_height & 0xFFFF) >> 8;
	tc_setting[11] = slice_height & 0xFF;
	tc_setting[12] = (slice_width & 0xFFFF) >> 8;
	tc_setting[13] = slice_width & 0xFF;
	tc_setting[14] = (chunk_size & 0xFFFF) >> 8;
	tc_setting[15] = chunk_size & 0xFF;

	if (is_full) { //print when init or mode change
		for (i = 0; i < 16; i++)
			ODDMRFLOW_LOG("%02x %02x %02x %02x %02x %02x %02x %02x\n",
				tc_setting[0 + i * 8], tc_setting[1 + i * 8], tc_setting[2 + i * 8],
				tc_setting[3 + i * 8], tc_setting[4 + i * 8], tc_setting[5 + i * 8],
				tc_setting[6 + i * 8], tc_setting[7 + i * 8]);
	}

	/* TCE tc_setting reg */
	for (i = 0; i < 64; i++)
		mtk_oddmr_write(comp, (tc_setting[2 * i + 1] << 8) | tc_setting[2 * i],
		reg_0000_TCE_WP0 + i * 4, handle);
	/* TCD tc_setting reg */
	for (i = 0; i < 64; i++)
		mtk_oddmr_write(comp, (tc_setting[2 * i] << 8) | tc_setting[2 * i + 1],
		reg_0040_TCD_TOP + i * 4, handle);

	/* UDMA SW_MD */
	is_vscaling = (scaling_mode & BIT(1)) > 0 ? 1 : 0;
	// = (od_mode == OD_MODE_8). This func is called only for OD_MODE_8.
	mtk_oddmr_write(comp, 1, reg_00D0_OD_1ST_BKA336, handle);
	//PU0 setting:
	// reg_chunk_size_144b_num*8*tce_slice_height
	mtk_oddmr_write(comp, chunk_size_144b_num * 8 * slice_height, reg_01C0_OD_1ST_BKA336, handle);
	// (reg_pu_vsize_0 >> od_vsd)/tce_slice_height
	mtk_oddmr_write(comp, (vsize >> is_vscaling) / slice_height, reg_01C4_OD_1ST_BKA336, handle);
	mtk_oddmr_write(comp, 0, reg_01C8_OD_1ST_BKA336, handle);
	// (reg_pu_y_axis_0 >> od_vsd)/tce_slice_height)
	mtk_oddmr_write(comp, (roi_y >> is_vscaling) / slice_height, reg_01CC_OD_1ST_BKA336, handle);
	//PU1=PU0 setting:
	// reg_chunk_size_144b_num*8*tce_slice_height
	mtk_oddmr_write(comp, chunk_size_144b_num * 8 * slice_height, reg_01D0_OD_1ST_BKA336, handle);
	// (reg_pu_vsize_1 >> od_vsd)/tce_slice_height
	mtk_oddmr_write(comp, (vsize >> is_vscaling) / slice_height, reg_01D4_OD_1ST_BKA336, handle);
	mtk_oddmr_write(comp, 0, reg_01D8_OD_1ST_BKA336, handle);
	// (reg_pu_y_axis_1 >> od_vsd)/tce_slice_height)
	mtk_oddmr_write(comp, (roi_y >> is_vscaling) / slice_height, reg_01DC_OD_1ST_BKA336, handle);

	// tcd_chunk_size_144b_num*8*tcd_slice_height
	mtk_oddmr_write(comp, chunk_size_144b_num * 8 * slice_height, reg_00C0_OD_1ST_BKA336, handle);
	// (reg_pu_vsize_0 >> vsd_en_d1)/tcd_slice_height. Without dynamic scaling, vsd_en_d1 = od_vsd
	mtk_oddmr_write(comp, (vsize >> is_vscaling) / slice_height, reg_00C4_OD_1ST_BKA336, handle);
	// tcd_chunk_size_144b_num * 8
	mtk_oddmr_write(comp, chunk_size_144b_num * 8, reg_00AC_OD_1ST_BKA336, handle);
}

static void mtk_oddmr_od_tc_init_dual(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle, bool is_full)
{
	mtk_oddmr_od_tc_init(comp, handle, is_full);
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

		mtk_oddmr_od_tc_init(comp1, handle, is_full);
	}
}

/* TC mode: update pu-related setting */
static void mtk_oddmr_od_tc_for_pu(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *handle, uint32_t vsize, uint32_t roi_y)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_tc_param *od_tc = &oddmr_data->od_data.od_tc;
	uint32_t scaling_mode, vscaling, is_vscaling;
	uint32_t slice_height, pic_height;
	uint32_t value = 0, mask = 0;
	uint8_t tc_setting_6, tc_setting_7;

	ODDMRAPI_LOG("+\n");
	/* scaling mode */
	scaling_mode = oddmr_data->primary_data->od_primary.scaling_mode_cur;
	vscaling = (scaling_mode & BIT(1)) ? 2 : 1;

	/* update TC param */
	slice_height = od_tc->slice_height;
	if (vsize % (vscaling * slice_height) != 0)
		PCPR_ERR("%s: vsize %u not aligned to (vscaling %u * slice_height %u)\n",
			__func__, vsize, vscaling, slice_height);
	pic_height = vsize / vscaling;
	ODDMRFLOW_LOG("Update TC param: pic_height %u (vsize %u vscaling %u slice_height %u)\n",
		pic_height, vsize, vscaling, slice_height);
	od_tc->pic_height = pic_height;

	/* update TC tc_setting */
	tc_setting_6 = (pic_height & 0xFFFF) >> 8;
	tc_setting_7 = pic_height & 0xFF;

	/* update TCE tc_setting reg */
	mtk_oddmr_write(comp, (tc_setting_7 << 8) | tc_setting_6, reg_0000_TCE_WP0 + 3 * 4, handle);
	/* update TCD tc_setting reg */
	mtk_oddmr_write(comp, (tc_setting_6 << 8) | tc_setting_7, reg_0040_TCD_TOP + 3 * 4, handle);

	/* update UDMA SW_MD */
	is_vscaling = (scaling_mode & BIT(1)) > 0 ? 1 : 0;
	//PU0 setting:
	// (reg_pu_vsize_0 >> od_vsd)/tce_slice_height
	mtk_oddmr_write(comp, (vsize >> is_vscaling) / slice_height, reg_01C4_OD_1ST_BKA336, handle);
	// (reg_pu_y_axis_0 >> od_vsd)/tce_slice_height)
	mtk_oddmr_write(comp, (roi_y >> is_vscaling) / slice_height, reg_01CC_OD_1ST_BKA336, handle);
	//PU1=PU0 setting:
	// (reg_pu_vsize_1 >> od_vsd)/tce_slice_height
	mtk_oddmr_write(comp, (vsize >> is_vscaling) / slice_height, reg_01D4_OD_1ST_BKA336, handle);
	// (reg_pu_y_axis_1 >> od_vsd)/tce_slice_height)
	mtk_oddmr_write(comp, (roi_y >> is_vscaling) / slice_height, reg_01DC_OD_1ST_BKA336, handle);

	// (reg_pu_vsize_0 >> vsd_en_d1)/tcd_slice_height. Without dynamic scaling, vsd_en_d1 = od_vsd
	mtk_oddmr_write(comp, (vsize >> is_vscaling) / slice_height, reg_00C4_OD_1ST_BKA336, handle);
}

static void mtk_oddmr_od_free_buffer(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRAPI_LOG("+\n");
	if (oddmr_data->data->od_version >= MTK_OD_V2) {
		if (oddmr_data->od_data.channel != NULL) {
			mtk_drm_gem_free_object(&oddmr_data->od_data.channel->base);
			oddmr_data->od_data.channel = NULL;
		}
	} else {
		if (oddmr_data->od_data.r_channel != NULL) {
			mtk_drm_gem_free_object(&oddmr_data->od_data.r_channel->base);
			oddmr_data->od_data.r_channel = NULL;
		}
		if (oddmr_data->od_data.g_channel != NULL) {
			mtk_drm_gem_free_object(&oddmr_data->od_data.g_channel->base);
			oddmr_data->od_data.g_channel = NULL;
		}
		if (oddmr_data->od_data.b_channel != NULL) {
			mtk_drm_gem_free_object(&oddmr_data->od_data.b_channel->base);
			oddmr_data->od_data.b_channel = NULL;
		}
	}
}

static uint32_t mtk_oddmr_od_find_max_dram_size(struct mtk_ddp_comp *comp,
	uint32_t scaling_mode, uint32_t od_mode)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint32_t width = 0, height = 0, tile_overhead, size_max = 0, size;
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;

	ODDMRAPI_LOG("+\n");
	if (oddmr_data->data->od_version >= MTK_OD_V4) {
		width = oddmr_data->cfg.comp_in_width;
		height = oddmr_data->cfg.height;
		size_max = mtk_oddmr_od_get_dram_size(comp, width, height,
						scaling_mode, od_mode, 1, 0);
		ODDMRFLOW_LOG("find size_max %u (comp_in_width %u height %u)\n",
				size_max, width, height);
		return size_max;
	}

	tile_overhead = oddmr_data->cfg.comp_overhead;
	ODDMRAPI_LOG("tile_overhead %d, avail_modes_num %d\n",
			tile_overhead, mtk_crtc->avail_modes_num);
	if (mtk_crtc->avail_modes_num > 0) {
		int i;

		for (i = 0; i < mtk_crtc->avail_modes_num; i++) {
			struct drm_display_mode *mode = &mtk_crtc->avail_modes[i];

			if (mtk_crtc->is_dual_pipe)
				width = mode->hdisplay / 2 + tile_overhead;
			else
				width = mode->hdisplay;
			height = mode->vdisplay;
			size = mtk_oddmr_od_get_dram_size(comp, width, height,
							scaling_mode, od_mode, 1, 0);
			if (size_max < size)
				size_max = size;
		}
	} else {
		size_max = 0;
		DDPMSG("invalid display mode\n");
	}
	ODDMRFLOW_LOG("find size_max %u\n", size_max);
	return size_max;
}

#define MIN_SCALING_MODE 1
static void mtk_oddmr_od_alloc_dram_dual(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	uint32_t scaling_mode, size_max, od_mode;
	bool secu;

	ODDMRAPI_LOG("+\n");

	if (oddmr_data->data != NULL && oddmr_data->data->is_od_support_mode_chg)
		scaling_mode = MIN_SCALING_MODE;
	else
		scaling_mode = oddmr_data->primary_data->od_primary.scaling_mode_cur;
	od_mode = od_param->od_basic_info.basic_param.od_mode;
	size_max = mtk_oddmr_od_find_max_dram_size(comp, scaling_mode, od_mode);
	ODDMRFLOW_LOG("alloc_dram_size_max, %u\n", size_max);
	if (size_max == 0)
		return;
	secu = mtk_oddmr_is_svp_on_mtee();
	//od do not support secu for short of secu mem
	if (oddmr_data->data != NULL && !oddmr_data->data->is_od_support_sec)
		secu = false;
	mtk_oddmr_od_free_buffer(comp);
	if (oddmr_data->data != NULL && oddmr_data->data->od_version >= MTK_OD_V2) {
		oddmr_data->od_data.channel =
			mtk_oddmr_load_buffer(&comp->mtk_crtc->base, size_max, NULL, secu);
	} else {
		oddmr_data->od_data.b_channel =
			mtk_oddmr_load_buffer(&comp->mtk_crtc->base, size_max, NULL, secu);
		oddmr_data->od_data.g_channel =
			mtk_oddmr_load_buffer(&comp->mtk_crtc->base, size_max, NULL, secu);
		oddmr_data->od_data.r_channel =
			mtk_oddmr_load_buffer(&comp->mtk_crtc->base, size_max, NULL, secu);
	}
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;
		struct mtk_disp_oddmr *oddmr1_data = comp_to_oddmr(comp1);

		/* non secure */
		mtk_oddmr_od_free_buffer(comp1);
		if (oddmr1_data->data != NULL && oddmr1_data->data->od_version >= MTK_OD_V2) {
			oddmr1_data->od_data.channel =
				mtk_oddmr_load_buffer(&comp->mtk_crtc->base, size_max, NULL, secu);
		} else {
			oddmr1_data->od_data.b_channel =
				mtk_oddmr_load_buffer(&comp->mtk_crtc->base, size_max, NULL, secu);
			oddmr1_data->od_data.g_channel =
				mtk_oddmr_load_buffer(&comp->mtk_crtc->base, size_max, NULL, secu);
			oddmr1_data->od_data.r_channel =
				mtk_oddmr_load_buffer(&comp->mtk_crtc->base, size_max, NULL, secu);
		}
	}
}

static void mtk_oddmr_od_smi(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	uint32_t value, mask, buf_size;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;

	if (priv->data->mmsys_id == MMSYS_MT6897 || priv->data->mmsys_id == MMSYS_MT6985)
		return;
	ODDMRAPI_LOG("+\n");
	if (oddmr_data->data->od_version >= MTK_OD_V3) {
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 1, MT6991_REG_PRTCL_PROT_OFF);
		mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_UDMA_R_CTRL70, mask, pkg);
		mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_UDMA_W_CTR_47, mask, pkg);

		/* odr*/
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 2, REG_ODR_RE_ULTRA_MODE);
		SET_VAL_MASK(value, mask, 1, REG_ODR_STASH_ULTRA_RE_FRCE);
		mtk_oddmr_write_mask(comp, value, MT6993_DISP_ODDMR_SMI_SB_FLG_ODR, mask, pkg);
		/* odw*/
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 2, REG_ODW_WR_ULTRA_MODE);
		SET_VAL_MASK(value, mask, 1, REG_ODW_STASH_ULTRA_WR_FRCE);
		mtk_oddmr_write_mask(comp, value, MT6993_DISP_ODDMR_SMI_SB_FLG_ODW, mask, pkg);
	} else if (oddmr_data->data->od_version == MTK_OD_V2) {
		/* odr*/
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 4, REG_ODR_RE_ULTRA_MODE);
		SET_VAL_MASK(value, mask, 0, MT6991_OD_REG_ODR_POACH_CFG_OFF);
		mtk_oddmr_write_mask(comp, value, MT6991_OD_DISP_ODDMR_SMI_SB_FLG_ODR_8, mask, pkg);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, MT6991_OD_ODDMR_READ_IN_PRE_ULTRA,
				MT6991_OD_REG_REQ_PREULTRA_RISE_LV);//read in pre-ultra
		SET_VAL_MASK(value, mask, MT6991_OD_ODDMR_READ_OUT_PRE_ULTRA,
				MT6991_OD_REG_REQ_PREULTRA_FALL_LV);//read out pre-ultra
		mtk_oddmr_write_mask(comp, value, MT6991_OD_DISP_ODDMR_UDMA_R_CTRL21, mask, pkg);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, MT6991_OD_ODDMR_READ_IN_ULTRA,
				MT6991_OD_REG_REQ_ULTRA_RISE_LV);//read in ultra
		SET_VAL_MASK(value, mask, MT6991_OD_ODDMR_READ_OUT_ULTRA,
				MT6991_OD_REG_REQ_ULTRA_FALL_LV);//read out ultra
		mtk_oddmr_write_mask(comp, value, MT6991_OD_DISP_ODDMR_UDMA_R_CTRL22, mask, pkg);

		/* odw*/
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 4, REG_ODW_WR_ULTRA_MODE);
		SET_VAL_MASK(value, mask, 0, MT6991_OD_REG_ODW_POACH_CFG_OFF);
		mtk_oddmr_write_mask(comp, value, MT6991_OD_DISP_ODDMR_SMI_SB_FLG_ODW_8, mask, pkg);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, MT6991_OD_ODDMR_WRITE_IN_PRE_ULTRA,
				MT6991_OD_REG_REQ_PREULTRA_RISE_LV);//write in pre-ultra
		SET_VAL_MASK(value, mask, MT6991_OD_ODDMR_WRITE_OUT_PRE_ULTRA,
				MT6991_OD_REG_REQ_PREULTRA_FALL_LV);//write out pre-ultra
		mtk_oddmr_write_mask(comp, value, MT6991_OD_DISP_ODDMR_UDMA_W_CTR_15, mask, pkg);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, MT6991_OD_ODDMR_WRITE_IN_ULTRA,
				MT6991_OD_REG_REQ_ULTRA_RISE_LV);//write in ultra
		SET_VAL_MASK(value, mask, MT6991_OD_ODDMR_WRITE_OUT_ULTRA,
				MT6991_OD_REG_REQ_ULTRA_FALL_LV);//write out ultra
		mtk_oddmr_write_mask(comp, value, MT6991_OD_DISP_ODDMR_UDMA_W_CTR_16, mask, pkg);
		ODDMRAPI_LOG("od_smi, %u\n", 66);
	} else {
		value = 0;
		mask = 0;
		/* odr*/
		SET_VAL_MASK(value, mask, 4, REG_ODR_RE_ULTRA_MODE);
		SET_VAL_MASK(value, mask, 0, REG_ODR_POACH_CFG_OFF);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_SMI_SB_FLG_ODR_8, mask, pkg);
		buf_size = oddmr_data->data->odr_buffer_size;
		value = ODDMR_READ_IN_PRE_ULTRA(buf_size);//read in pre-ultra
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_SMI_SB_FLG_ODR_0, 0xFFFF, pkg);
		value = ODDMR_READ_IN_ULTRA(buf_size);//read in ultra
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_SMI_SB_FLG_ODR_4, 0xFFFF, pkg);
		value = ODDMR_READ_OUT_PRE_ULTRA(buf_size);//read out pre-ultra
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_SMI_SB_FLG_ODR_2, 0xFFFF, pkg);
		value = ODDMR_READ_OUT_ULTRA(buf_size);//read out ultra
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_SMI_SB_FLG_ODR_6, 0xFFFF, pkg);
		value = 0;
		mask = 0;
		/* odw*/
		SET_VAL_MASK(value, mask, 4, REG_ODW_WR_ULTRA_MODE);
		SET_VAL_MASK(value, mask, 0, REG_ODW_POACH_CFG_OFF);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_SMI_SB_FLG_ODW_8, mask, pkg);
		buf_size = oddmr_data->data->odw_buffer_size;
		value = ODDMR_WRITE_IN_PRE_ULTRA(buf_size);//write in pre-ultra
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_SMI_SB_FLG_ODW_0, 0xFFFF, pkg);
		value = ODDMR_WRITE_IN_ULTRA(buf_size);//write in ultra
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_SMI_SB_FLG_ODW_4, 0xFFFF, pkg);
		value = ODDMR_WRITE_OUT_PRE_ULTRA(buf_size);//write out pre-ultra
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_SMI_SB_FLG_ODW_2, 0xFFFF, pkg);
		value = ODDMR_WRITE_OUT_ULTRA(buf_size);//write out ultra
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_SMI_SB_FLG_ODW_6, 0xFFFF, pkg);
	}
}

static void mtk_oddmr_od_smi_dual(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	mtk_oddmr_od_smi(comp, pkg);
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

		mtk_oddmr_od_smi(comp1, pkg);
	}
}

static int mtk_oddmr_od_init_sram(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *pkg, int table_idx, int sram_idx)
{
	struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	struct mtk_oddmr_od_table *table;
	struct mtk_oddmr_pq_pair *param_pq;
	uint8_t *raw_table, tmp_data;
	int channel, srams, cols, rows, raw_idx, i, change_channel;
	uint32_t value, mask, tmp_r_sel, tmp_w_sel, table_size;
	uint32_t sram_write_change;

	ODDMRAPI_LOG("+\n");
	if (!IS_TABLE_VALID(table_idx, od_param->valid_table)) {
		PCPR_ERR("%s table %d is invalid\n", __func__, table_idx);
		return -EFAULT;
	}
	table = od_param->od_tables[table_idx];
	param_pq = table->pq_od.param;
	raw_table = table->raw_table.value;
	table_size = table->raw_table.size;
	ODDMRAPI_LOG("table_index, table_size, %d, %u\n", table_idx, table_size);
	raw_idx = 0;
	if (table_size < 33 * 33 * 3) {
		PCPR_ERR("%s table%d size %u is too small\n", __func__, table_idx, table_size);
		return -EFAULT;
	}
	ODDMRAPI_LOG("od_init_sram_pq_count, %d\n", table->pq_od.counts);
	for (i = 0; i < table->pq_od.counts; i++) {
		mtk_oddmr_write(comp, param_pq[i].value, param_pq[i].addr, pkg);
		//ODDMRAPI_LOG("i %d, 0x%x 0x%x\n", i, param_pq[i].value, param_pq[i].addr);
	}

	if (priv->data->mmsys_id != MMSYS_MT6897)
		sram_write_change = 1;
	else
		sram_write_change = 0;

	/* B:0-bit1, G:1-bit2, R:2-bit3*/
	for (channel = 0; channel < 3; channel++) {
		/* 1: 17x17 2:16x17 3:17x16 4:16x16*/

		//change begin
		//B:0-bit1, G:1-bit2, R:2-bit3 -->> B:2-bit1, G:1-bit2, R:0-bit3
		ODDMRAPI_LOG("channel %d, sram_write_change %d\n", channel, sram_write_change);
		if(sram_write_change)
			change_channel = channel - (channel-1)*2;
		else
			change_channel = channel;
		//change end

		for (srams = 1; srams < 5; srams++) {
			value = 0;
			mask = 0;
			tmp_w_sel = sram_idx;
			tmp_r_sel = !sram_idx;
			SET_VAL_MASK(value, mask, 1 << (change_channel  + 1), REG_WBGR_OD_SRAM_IO_EN);
			SET_VAL_MASK(value, mask, 0, REG_AUTO_SRAM_ADR_INC_EN);
			SET_VAL_MASK(value, mask, tmp_w_sel, REG_OD_SRAM_WRITE_SEL);
			SET_VAL_MASK(value, mask, tmp_r_sel, REG_OD_SRAM_READ_SEL);
			if (oddmr_data->data->od_version >= MTK_OD_V3)
				SET_VAL_MASK(value, mask, 1, REG_OD_SRAM_READ_BACK_SEL);
			if (oddmr_data->data->od_version >= MTK_OD_V2) {
				SET_VAL_MASK(value, mask, 1, REG_OD_TABLE_DB_EFF_EN);
				mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, mask, pkg);
			} else
				mtk_oddmr_write_mask(comp, value, DISP_ODDMR_OD_SRAM_CTRL_0, mask, pkg);
			rows = (srams < 3) ? 17 : 16;
			cols = (srams % 2 == 1) ? 17 : 16;
			//ODDMRFLOW_LOG("channel%d sram%d size %dx%d\n", change_channel , srams, rows, cols);
			for (i = 0; i < rows * cols; i++) {
				tmp_data = raw_table[raw_idx];
				//ODDMRAPI_LOG("od_init_sram_tmp_data, %u\n", tmp_data);
				raw_idx++;
				if (oddmr_data->data->od_version >= MTK_OD_V2) {
					mtk_oddmr_write(comp, tmp_data,
						(MT6991_DISP_ODDMR_OD_SRAM_CTRL_2 + 12 * (srams - 1)), pkg);
					mtk_oddmr_write(comp, 0x8000 | (i & 0x1FF),
						(MT6991_DISP_ODDMR_OD_SRAM_CTRL_1 + 12 * (srams - 1)), pkg);
				} else {
					mtk_oddmr_write(comp, tmp_data,
						(DISP_ODDMR_OD_SRAM_CTRL_2 + 12 * (srams - 1)), pkg);
					mtk_oddmr_write(comp, 0x8000 | (i & 0x1FF),
						(DISP_ODDMR_OD_SRAM_CTRL_1 + 12 * (srams - 1)), pkg);
				}
			}
			value = 0;
			mask = 0;
			SET_VAL_MASK(value, mask, 0, REG_WBGR_OD_SRAM_IO_EN);
			SET_VAL_MASK(value, mask, tmp_w_sel, REG_OD_SRAM_WRITE_SEL);
			SET_VAL_MASK(value, mask, tmp_r_sel, REG_OD_SRAM_READ_SEL);
			SET_VAL_MASK(value, mask, 0, REG_AUTO_SRAM_ADR_INC_EN);
			if (oddmr_data->data->od_version >= MTK_OD_V3)
				SET_VAL_MASK(value, mask, 1, REG_OD_SRAM_READ_BACK_SEL);
			if (oddmr_data->data->od_version >= MTK_OD_V2) {
				SET_VAL_MASK(value, mask, 1, REG_OD_TABLE_DB_EFF_EN);
				mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, mask, pkg);
			} else
				mtk_oddmr_write_mask(comp, value, DISP_ODDMR_OD_SRAM_CTRL_0, mask, pkg);
		}
		//SET_VAL_MASK(value, mask, 0, REG_FLD(1, channel + 1));
		//mtk_oddmr_write_mask(comp, value, DISP_ODDMR_OD_SRAM_CTRL_0, mask, pkg);
		//mtk_oddmr_write(comp, 0, DISP_ODDMR_OD_SRAM_CTRL_0, pkg);
		value = 0;
		mask = 0;
		SET_VAL_MASK(value, mask, tmp_w_sel, REG_OD_SRAM_WRITE_SEL);
		SET_VAL_MASK(value, mask, tmp_r_sel, REG_OD_SRAM_READ_SEL);
		if (oddmr_data->data->od_version >= MTK_OD_V3)
			SET_VAL_MASK(value, mask, 1, REG_OD_SRAM_READ_BACK_SEL);
		if (oddmr_data->data->od_version >= MTK_OD_V2) {
			SET_VAL_MASK(value, mask, 1, REG_OD_TABLE_DB_EFF_EN);
			mtk_oddmr_write(comp, value, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
		} else
			mtk_oddmr_write(comp, value, DISP_ODDMR_OD_SRAM_CTRL_0, NULL);

	}
	return 0;
}

static void mtk_oddmr_od_gce_pkt_init(struct mtk_drm_crtc *mtk_crtc,
	struct mtk_ddp_comp *comp,
	struct mtk_disp_oddmr *oddmr_data, uint32_t dram_id)
{
	ODDMRAPI_LOG("+\n");
	//create table  gce for sram 0
	mtk_oddmr_create_gce_pkt(&mtk_crtc->base,
		&oddmr_data->od_data.od_sram_pkgs[dram_id][0]);
	//table write in sram 0
	mtk_oddmr_od_init_sram(comp,
		oddmr_data->od_data.od_sram_pkgs[dram_id][0], dram_id, 0);
	//create table  gce for sram 1
	mtk_oddmr_create_gce_pkt(&mtk_crtc->base,
		&oddmr_data->od_data.od_sram_pkgs[dram_id][1]);
	//table write in sram 1
	mtk_oddmr_od_init_sram(comp,
		oddmr_data->od_data.od_sram_pkgs[dram_id][1], dram_id, 1);
}

/* find max and min fps of all tables */
static void mtk_oddmr_od_table_fps_minmax(struct mtk_disp_oddmr *oddmr_data)
{
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	int idx;
	uint32_t min_fps = 10000;
	uint32_t max_fps = 0;
	uint32_t cnts = od_param->od_basic_info.basic_param.table_cnt;

	for (idx = 0; idx < cnts; idx++) {
		if (IS_TABLE_VALID(idx, od_param->valid_table)) {
			if (min_fps > od_param->od_tables[idx]->table_basic_info.min_fps)
				min_fps = od_param->od_tables[idx]->table_basic_info.min_fps;
			if (max_fps < od_param->od_tables[idx]->table_basic_info.max_fps)
				max_fps = od_param->od_tables[idx]->table_basic_info.max_fps;
			// ODDMRAPI_LOG("table_idx %d,min_fps:%d,max_fps:%d\n", idx,
			// od_param->od_tables[idx]->table_basic_info.min_fps,
			// od_param->od_tables[idx]->table_basic_info.max_fps);
		}
	}
	if (min_fps == 0) {
		ODDMRAPI_LOG("error: od_min_fps=0, use 1 instead");
		min_fps = 1;
	}
	oddmr_data->primary_data->od_primary.od_min_fps = min_fps;
	oddmr_data->primary_data->od_primary.od_max_fps = max_fps;
	ODDMRAPI_LOG("od_min_fps %d, od_max_fps %d\n", min_fps, max_fps);
}

static int _mtk_oddmr_od_table_lookup(struct mtk_disp_oddmr *oddmr_data,
		struct mtk_oddmr_timing *cur_timing)
{
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	int idx;
	unsigned int fps = cur_timing->vrefresh;
	unsigned int dbv = cur_timing->bl_level;
	uint32_t cnts = od_param->od_basic_info.basic_param.table_cnt;

	for (idx = 0; idx < cnts; idx++) {
		if ((IS_TABLE_VALID(idx, od_param->valid_table)) &&
			(fps >= od_param->od_tables[idx]->table_basic_info.min_fps) &&
			(fps <= od_param->od_tables[idx]->table_basic_info.max_fps) &&
			(!oddmr_data->data->is_od_table_bl_chg || (oddmr_data->data->is_od_table_bl_chg &&
			(dbv >= od_param->od_tables[idx]->table_basic_info.min_dbv) &&
			(dbv <= od_param->od_tables[idx]->table_basic_info.max_dbv)))) {
			ODDMRFLOW_LOG("table_idx %d,is_4_tab:%d,min_fps:%d,max_fps:%d,min_dbv:%d,max_dbv:%d\n", idx,
			oddmr_data->data->is_od_table_bl_chg,
			od_param->od_tables[idx]->table_basic_info.min_fps,
			od_param->od_tables[idx]->table_basic_info.max_fps,
			od_param->od_tables[idx]->table_basic_info.min_dbv,
			od_param->od_tables[idx]->table_basic_info.max_dbv);
		break;
		}
	}

	if ((idx == cnts) ||
			!IS_TABLE_VALID(idx, od_param->valid_table)) {
		ODDMRFLOW_LOG("not find table!\n");
		idx = -1;
	}
	ODDMRFLOW_LOG("expected table%d\n", idx);
	return idx;
}

/*
 *table_idx: output table_idx found
 *return 0: state cur sram (current sram matches or another sram is still updating)
 *       1: flip sram (another sram matches)
 *		 2: update sram table (both srams do not match)
 *       3: force flip sram (in content fps mode, avoid sram keep updating)
 *       4: table still updating
 */
static int mtk_oddmr_od_table_lookup(struct mtk_disp_oddmr *oddmr_data,
		struct mtk_oddmr_timing *cur_timing, int *table_idx, bool check_force_flip)
{
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	int tmp_table_idx, tmp1_table_idx, tmp_sram_idx, ret;
	int sram_table_idx, sram1_table_idx;

	ODDMRAPI_LOG("fps %u,dbv %d\n", cur_timing->vrefresh, cur_timing->bl_level);
	if (oddmr_data->od_data.od_sram_read_sel < 0 ||
			oddmr_data->od_data.od_sram_table_idx[0] < 0) {
		PCPR_ERR("%s od is not init properly\n", __func__);
		return -EFAULT;
	}
	// fps quick check
	if (cur_timing->vrefresh < oddmr_data->primary_data->od_primary.od_min_fps ||
			cur_timing->vrefresh > oddmr_data->primary_data->od_primary.od_max_fps) {
		ODDMRFLOW_LOG("fps %u out of range\n", cur_timing->vrefresh);
		return -EFAULT;
	}
	tmp_sram_idx = oddmr_data->od_data.od_sram_read_sel;
	ODDMRFLOW_LOG("%d,tmp_sram_idx %d\n", __LINE__,tmp_sram_idx);
	sram_table_idx = oddmr_data->od_data.od_sram_table_idx[!!tmp_sram_idx];
	sram1_table_idx = oddmr_data->od_data.od_sram_table_idx[!tmp_sram_idx];
	ODDMRFLOW_LOG("%d,sram %d,sram1 %d\n", __LINE__,sram_table_idx,sram1_table_idx);
	tmp_table_idx = oddmr_data->od_data.od_dram_sel[sram_table_idx];
	tmp1_table_idx = oddmr_data->od_data.od_dram_sel[sram1_table_idx];
	ODDMRFLOW_LOG("%d,dram %d,dram1 %d\n", __LINE__,tmp_table_idx,tmp1_table_idx);
	/* best stay at current table */
	if ((IS_TABLE_VALID(tmp_table_idx, od_param->valid_table)) &&
	(cur_timing->vrefresh >= od_param->od_tables[tmp_table_idx]->table_basic_info.min_fps) &&
	(cur_timing->vrefresh <= od_param->od_tables[tmp_table_idx]->table_basic_info.max_fps) &&
	(!oddmr_data->data->is_od_table_bl_chg || //if is_od_table_bl_chg = 1, need judge bl_level
	(oddmr_data->data->is_od_table_bl_chg &&
	(cur_timing->bl_level >= od_param->od_tables[tmp_table_idx]->table_basic_info.min_dbv) &&
	(cur_timing->bl_level <= od_param->od_tables[tmp_table_idx]->table_basic_info.max_dbv)))) {
		*table_idx = tmp_table_idx;
		ODDMRFLOW_LOG("No change: use table%d\n", *table_idx);
		return 0;
	}
	//if od in updating, used old table before updata table finish
	if (oddmr_data->primary_data->od_state == ODDMR_TABLE_UPDATING) {
		*table_idx = tmp_table_idx;
		ODDMRFLOW_LOG("TABLE_UPDATING: use table%d\n", *table_idx);
		if (oddmr_data->data->od_version >= MTK_OD_V2)
			oddmr_data->od_data.od_update_sram = 1;
		return 4;
	}

	/* second best just flip sram */
	if ((IS_TABLE_VALID(tmp1_table_idx, od_param->valid_table)) &&
	(cur_timing->vrefresh >= od_param->od_tables[tmp1_table_idx]->table_basic_info.min_fps) &&
	(cur_timing->vrefresh <= od_param->od_tables[tmp1_table_idx]->table_basic_info.max_fps) &&
	(!oddmr_data->data->is_od_table_bl_chg || //if is_od_table_bl_chg = 1, need judge bl_level
	(oddmr_data->data->is_od_table_bl_chg &&
	(cur_timing->bl_level >= od_param->od_tables[tmp1_table_idx]->table_basic_info.min_dbv) &&
	(cur_timing->bl_level <= od_param->od_tables[tmp1_table_idx]->table_basic_info.max_dbv)))) {
		*table_idx = tmp1_table_idx;
		ODDMRFLOW_LOG("Flip sram: use table%d\n", *table_idx);
		CRTC_MMP_MARK(0, oddmr_ctl, 0xf, tmp1_table_idx);
		return 1;
	}

	/* worst case should update table */
	ret = _mtk_oddmr_od_table_lookup(oddmr_data,cur_timing);
	if (ret >= 0 && oddmr_data->data->is_od_table_bl_chg) {
		//In content fps mode, force sram flip instead of updating sram again,
		//if sram was just updated previously but now both srams do not match.
		if (check_force_flip) {
			*table_idx = tmp1_table_idx;
			ODDMRFLOW_LOG("Force flip sram: use table%d\n", *table_idx);
			CRTC_MMP_MARK(0, oddmr_ctl, 0xe, tmp1_table_idx);
			return 3;
		}

		*table_idx = tmp_table_idx; //used table not change before updata table finish
		od_param->updata_dram_table = ret;
		ODDMRFLOW_LOG("update table fps %u, vrefresh %u, table_idx %d sram(%d %d); use table%d\n",
				cur_timing->vrefresh, cur_timing->vrefresh,
				ret, oddmr_data->od_data.od_dram_sel[0],
				oddmr_data->od_data.od_dram_sel[1], *table_idx);
		CRTC_MMP_MARK(0, oddmr_ctl, 0xc, tmp_table_idx);
		return 2;
	}
	ODDMRFLOW_LOG("fps %u bl %u out of range\n", cur_timing->vrefresh, cur_timing->bl_level);
	return -EFAULT;
}

static inline int mtk_oddmr_gain_interpolation(int left_item,
		int tmp_item, int right_item, int left_value, int right_value)
{
	int result;

	if (right_item == left_item)
		return left_value;

	result = (100 * (tmp_item - left_item) / (right_item - left_item) *
			(right_value - left_value) + 100 * left_value)/100;
	return result;
}

static void mtk_oddmr_common_gain_lookup(struct mtk_disp_oddmr *oddmr_data,
	int item, void *table, uint32_t cnt, int *result)
{
	int i, left_value, right_value, left_item, right_item, tmp_item;
	struct mtk_oddmr_table_gain *gain_table;

	ODDMRAPI_LOG("cnt %u\n", cnt);
	gain_table = (struct mtk_oddmr_table_gain *)table;
	tmp_item = item;

	if (oddmr_data->data->od_version >= MTK_OD_V3) {
		if (tmp_item < gain_table[0].item) {
			if (tmp_item != 0)
				ODDMRFLOW_LOG("item %d outof range (%u, %u)\n", tmp_item,
						gain_table[0].item, gain_table[cnt - 1].item);
			result[0] = 0;
			result[1] = 0;
			result[2] = 0;
			return;
		}
		if (tmp_item == gain_table[0].item) {
			result[0] = gain_table[0].value_r;
			result[1] = gain_table[0].value;
			result[2] = gain_table[0].value_b;
			ODDMRFLOW_LOG("R: L:(%d,%d) V:(%d,%d)\n", tmp_item, result[0], tmp_item, result[0]);
			ODDMRFLOW_LOG("G: L:(%d,%d) V:(%d,%d)\n", tmp_item, result[1], tmp_item, result[1]);
			ODDMRFLOW_LOG("B: L:(%d,%d) V:(%d,%d)\n", tmp_item, result[2], tmp_item, result[2]);
			return;
		}
		for (i = 1; i < cnt; i++) {
			if (tmp_item <= gain_table[i].item)
				break;
		}
		if (i >= cnt) {
			result[0] = 0;
			result[1] = 0;
			result[2] = 0;
			ODDMRFLOW_LOG("item %u outof range (%u, %u)\n", tmp_item,
					gain_table[0].item, gain_table[cnt - 1].item);
		} else {
			//to cover negative value in calculate
			left_item = (int)gain_table[i - 1].item;
			right_item = (int)gain_table[i].item;
			//R
			left_value = (int)gain_table[i - 1].value_r;
			right_value = (int)gain_table[i].value_r;
			result[0] = mtk_oddmr_gain_interpolation(left_item, tmp_item, right_item,
					left_value, right_value);
			ODDMRFLOW_LOG("R: idx %d L:(%d,%d),R:(%d,%d) V:(%d,%d)\n", i,
					left_item, left_value, right_item, right_value, tmp_item, result[0]);
			//G
			left_value = (int)gain_table[i - 1].value;
			right_value = (int)gain_table[i].value;
			result[1] = mtk_oddmr_gain_interpolation(left_item, tmp_item, right_item,
					left_value, right_value);
			ODDMRFLOW_LOG("G: idx %d L:(%d,%d),R:(%d,%d) V:(%d,%d)\n", i,
					left_item, left_value, right_item, right_value, tmp_item, result[1]);
			//B
			left_value = (int)gain_table[i - 1].value_b;
			right_value = (int)gain_table[i].value_b;
			result[2] = mtk_oddmr_gain_interpolation(left_item, tmp_item, right_item,
					left_value, right_value);
			ODDMRFLOW_LOG("B: idx %d L:(%d,%d),R:(%d,%d) V:(%d,%d)\n", i,
					left_item, left_value, right_item, right_value, tmp_item, result[2]);
		}
		return;
	}

	if (tmp_item < gain_table[0].item) {
		if (tmp_item != 0)
			ODDMRFLOW_LOG("item %d outof range (%u, %u)\n", tmp_item,
					gain_table[0].item, gain_table[cnt - 1].item);
		result[1] = 0;
		return;
	}
	if (tmp_item == gain_table[0].item) {
		result[1] = gain_table[0].value;
		ODDMRFLOW_LOG("L:(%d,%d) V:(%d,%d)\n",
			gain_table[0].item, gain_table[0].value, tmp_item, result[1]);
		return;
	}
	for (i = 1; i < cnt; i++) {
		if (tmp_item <= gain_table[i].item)
			break;
	}
	if (i >= cnt) {
		result[1] = 0;
		ODDMRFLOW_LOG("item %u outof range (%u, %u)\n", tmp_item,
				gain_table[0].item, gain_table[cnt - 1].item);
	} else {
		//to cover negative value in calculate
		left_value = (int)gain_table[i - 1].value;
		right_value = (int)gain_table[i].value;
		left_item = (int)gain_table[i - 1].item;
		right_item = (int)gain_table[i].item;
		result[1] = mtk_oddmr_gain_interpolation(left_item, tmp_item, right_item,
				left_value, right_value);
		ODDMRFLOW_LOG("idx %d L:(%d,%d),R:(%d,%d) V:(%d,%d)\n", i,
				left_item, left_value, right_item, right_value, tmp_item, result[1]);
	}
}

static int mtk_oddmr_od_gain_lookup(struct mtk_ddp_comp *comp,
	uint32_t fps, uint32_t dbv, int table_idx, uint32_t *weight)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	int result_fps[3] = {0}, result_dbv[3] = {0}, tmp_item, channel;
	uint32_t cnt, result;
	uint32_t user_gain = oddmr_data->od_user_gain;
	struct mtk_oddmr_table_gain *bl_gain_table;
	struct mtk_oddmr_table_gain *fps_gain_table;

	ODDMRAPI_LOG("fps %u, dbv %u, table%d\n", fps, dbv, table_idx);
	if (!IS_TABLE_VALID(table_idx, od_param->valid_table)) {
		weight[0] = 0;
		weight[1] = 0;
		weight[2] = 0;
		PCPR_ERR("%s table%d is invalid\n", __func__, table_idx);
		return -EFAULT;
	}
	/*fps*/
	cnt = od_param->od_tables[table_idx]->fps_cnt;
	fps_gain_table = od_param->od_tables[table_idx]->fps_table;
	tmp_item = (int)fps;
	mtk_oddmr_common_gain_lookup(oddmr_data, tmp_item, fps_gain_table, cnt, result_fps);
	/* dbv */
	cnt = od_param->od_tables[table_idx]->bl_cnt;
	bl_gain_table = od_param->od_tables[table_idx]->bl_table;
	tmp_item = (int)dbv;
	mtk_oddmr_common_gain_lookup(oddmr_data, tmp_item, bl_gain_table, cnt, result_dbv);

	for (channel = 0; channel < 3; channel++) {
		if (oddmr_data->data->od_version < MTK_OD_V3 && channel != 1)
			continue;
		result = ((uint32_t)result_dbv[channel] * (uint32_t)result_fps[channel] + 32) / 64;
		result = (result * user_gain + 32) / 64;
		if (result > 255)
			result = 255;
		weight[channel] = result;
		ODDMRAPI_LOG("channel %d: dbv_gain %d, fps_gain %d, user_gain %d weight %d\n",
			channel, result_dbv[channel], result_fps[channel], user_gain, result);
	}
	return 0;
}

static void mtk_oddmr_od_flip(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	int table_idx, tmp_sram_idx;
	uint32_t value, mask, r_sel, w_sel;

	ODDMRAPI_LOG("+\n");
	//flip
	oddmr_data->od_data.od_sram_read_sel = !oddmr_data->od_data.od_sram_read_sel;
	tmp_sram_idx = oddmr_data->od_data.od_sram_read_sel;
	table_idx = oddmr_data->od_data.od_dram_sel[oddmr_data->od_data.od_sram_table_idx[!!tmp_sram_idx]];
	r_sel = oddmr_data->od_data.od_sram_read_sel;
	w_sel = !r_sel;
	value = 0;
	mask = 0;
	SET_VAL_MASK(value, mask, w_sel, REG_OD_SRAM_WRITE_SEL);
	SET_VAL_MASK(value, mask, r_sel, REG_OD_SRAM_READ_SEL);
	if (oddmr_data->data->od_version >= MTK_OD_V3)
		SET_VAL_MASK(value, mask, 1, REG_OD_SRAM_READ_BACK_SEL);
	ODDMRFLOW_LOG("value w_sel %d r_sel %d 0x%x\n", w_sel, r_sel, value);
	if (oddmr_data->data->od_version >= MTK_OD_V2) {
		SET_VAL_MASK(value, mask, 1, REG_OD_TABLE_DB_EFF_EN);
		mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, mask, handle);
	} else
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_OD_SRAM_CTRL_0, mask, handle);
	/* od pq */
	if (IS_TABLE_VALID(table_idx, od_param->valid_table))
		mtk_oddmr_set_pq(comp, handle, &od_param->od_tables[table_idx]->pq_od);
}

static void mtk_oddmr_set_od_weight(struct mtk_ddp_comp *comp, uint32_t *weight,
		struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	if (oddmr_data->data->od_version >= MTK_OD_V4) {
		if (weight[0] > 0) {
			struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
			struct mtk_oddmr_od_basic_param2 *basic_param2 = &od_param->od_basic_info.basic_param2;
			uint32_t weight1[3] = {
				basic_param2->od_1st_user_weight_R * oddmr_data->od_user_gain / 64,
				basic_param2->od_1st_user_weight_G * oddmr_data->od_user_gain / 64,
				basic_param2->od_1st_user_weight_B * oddmr_data->od_user_gain / 64
			};
			uint32_t weight2[3] = {
				basic_param2->od_2nd_user_weight_R * oddmr_data->od_user_gain2 / 64,
				basic_param2->od_2nd_user_weight_G * oddmr_data->od_user_gain2 / 64,
				basic_param2->od_2nd_user_weight_B * oddmr_data->od_user_gain2 / 64
			};
			ODDMRAPI_LOG("R %u G %u B %u / R %u G %u B %u\n",
				weight1[0], weight1[1], weight1[2], weight2[0], weight2[1], weight2[2]);
			mtk_oddmr_write(comp, (weight2[0] << 8) | weight1[0],
				MT6993_DISP_ODDMR_OD_USER_WEIGHT_R, handle);
			mtk_oddmr_write(comp, (weight2[1] << 8) | weight1[1],
				MT6991_DISP_ODDMR_OD_PQ_0, handle);
			mtk_oddmr_write(comp, (weight2[2] << 8) | weight1[2],
				MT6993_DISP_ODDMR_OD_USER_WEIGHT_B, handle);
		} else {
			ODDMRAPI_LOG("R %u G %u B %u / R %u G %u B %u\n", 0, 0, 0, 0, 0, 0);
			mtk_oddmr_write(comp, 0, MT6993_DISP_ODDMR_OD_USER_WEIGHT_R, handle);
			mtk_oddmr_write(comp, 0, MT6991_DISP_ODDMR_OD_PQ_0, handle);
			mtk_oddmr_write(comp, 0, MT6993_DISP_ODDMR_OD_USER_WEIGHT_B, handle);
		}
	} else if (oddmr_data->data->od_version == MTK_OD_V3) {
		ODDMRAPI_LOG("R %u, G %u, B %u\n", weight[0], weight[1], weight[2]);
		mtk_oddmr_write(comp, weight[0], MT6993_DISP_ODDMR_OD_USER_WEIGHT_R, handle);
		mtk_oddmr_write(comp, weight[1], MT6991_DISP_ODDMR_OD_PQ_0, handle);
		mtk_oddmr_write(comp, weight[2], MT6993_DISP_ODDMR_OD_USER_WEIGHT_B, handle);
	} else if (oddmr_data->data->od_version == MTK_OD_V2) {
		ODDMRAPI_LOG("%u\n", weight[1]);
		mtk_oddmr_write(comp, weight[1], MT6991_DISP_ODDMR_OD_PQ_0, handle);
	} else {
		ODDMRAPI_LOG("%u\n", weight[1]);
		mtk_oddmr_write(comp, weight[1], DISP_ODDMR_OD_PQ_0, handle);
	}
}

static void mtk_oddmr_set_od_weight_dual(struct mtk_ddp_comp *comp, uint32_t *weight,
		struct cmdq_pkt *handle)
{
	ODDMRAPI_LOG("+\n");
	mtk_oddmr_set_od_weight(comp, weight, handle);
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

		mtk_oddmr_set_od_weight(comp1, weight, handle);
	}
}

void mtk_oddmr_od_timing_chg_dual(struct mtk_ddp_comp *comp,
	struct mtk_oddmr_timing *timing, struct cmdq_pkt *handle)
{
	uint32_t weight[3] = {0};
	int ret, table_idx;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	struct mtk_ddp_comp *comp1;
	struct mtk_disp_oddmr *oddmr1_data;

	ODDMRAPI_LOG("+\n");
	if (oddmr_data->primary_data->od_state >= ODDMR_INIT_DONE) {
		if (oddmr_data->data->od_version >= MTK_OD_V4) {//no od_force_off
			oddmr_data->primary_data->od_primary.adl_req = true;
			mtk_oddmr_od_adl_req(comp);
			if ((timing->mode_chg_index & MODE_DSI_RES) &&
			(od_param->od_basic_info.basic_param.resolution_switch_mode == 1)) {
				/* res switch in ddic */
				PCPR_ERR("%s: not support ddic res switch\n", __func__);
				atomic_set(&oddmr_data->primary_data->od_primary.od_weight_trigger, 1);
				mtk_oddmr_od_set_res_udma_dual(comp, handle);
				mtk_oddmr_set_od_weight_dual(comp, weight, handle);
			}
			return;
		}
		ret = mtk_oddmr_od_table_lookup(oddmr_data, timing, &table_idx, false);
		if (ret >= 0) {
			if ((timing->mode_chg_index & MODE_DSI_RES) &&
			(od_param->od_basic_info.basic_param.resolution_switch_mode == 1)) {
				/* res switch in ddic */
				atomic_set(&oddmr_data->primary_data->od_primary.od_weight_trigger, 1);
				mtk_oddmr_od_set_res_udma_dual(comp, handle);
				mtk_oddmr_set_od_weight_dual(comp, weight, handle);
			}
			oddmr_data->od_data.od_force_off = false;
		} else
			oddmr_data->od_data.od_force_off = true;
		if (comp->mtk_crtc->is_dual_pipe) {
			comp1 = oddmr_data->companion;
			oddmr1_data = comp_to_oddmr(comp1);
			oddmr1_data->od_data.od_force_off = oddmr_data->od_data.od_force_off;
		}
	}
}

/* dbv table lookup and alpha blending */
static struct mtk_disp_od_dbv_param mtk_oddmr_od_dbv_lookup(struct mtk_ddp_comp *comp,
	uint32_t bl_level)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	struct mtk_oddmr_od_node dbv_nodes = od_param->adl_basic_info.dbv_nodes;
	struct mtk_oddmr_od_alpha dbv_alphas = od_param->adl_basic_info.dbv_alphas;
	int idx, left_value, right_value, left_item, right_item, tmp_item, result;
	struct mtk_disp_od_dbv_param param = {0, 0, 0};

	ODDMRAPI_LOG("bl %d+\n", bl_level);
	if (dbv_nodes.count > 1) {
		//dbv < node 0:             l=0,   h=0,   alpha=0 (arbitrary)
		//dbv >= node N-1:          l=N-1, h=N-1, alpha=0 (arbitrary)
		//node n <= dbv < node n+1: l=n,   h=n+1, 0 <= alpha < 128
		if (bl_level < dbv_nodes.node[0]) {
			param.index_l = 0;
			param.index_h = 0;
			param.alpha = 0;
		} else if (bl_level >= dbv_nodes.node[dbv_nodes.count - 1]) {
			param.index_l = dbv_nodes.count - 1;
			param.index_h = dbv_nodes.count - 1;
			param.alpha = 0;
		} else {
			for (idx = 0; idx < dbv_nodes.count - 1; idx++) {
				if (bl_level < dbv_nodes.node[idx + 1])
					break;
			}
			param.index_l = idx;
			param.index_h = idx + 1;

			//dbv blending
			left_item = (int)dbv_nodes.node[param.index_l];
			left_value = 0;
			right_item = (int)dbv_nodes.node[param.index_h];
			right_value = 128;
			for (idx = 0; idx < dbv_alphas.count; idx++) {
				if (dbv_alphas.node[idx] >= dbv_nodes.node[param.index_h])
					break;
				if (dbv_alphas.node[idx] <=  dbv_nodes.node[param.index_l])
					continue;
				if (bl_level >= dbv_alphas.node[idx]) {
					left_item = (int)dbv_alphas.node[idx];
					left_value = (int)dbv_alphas.value[idx];
				} else {
					right_item = (int)dbv_alphas.node[idx];
					right_value = (int)dbv_alphas.value[idx];
					break;
				}
			}
			tmp_item = (int)bl_level;
			result = mtk_oddmr_gain_interpolation(left_item, tmp_item, right_item,
					left_value, right_value);
			ODDMRFLOW_LOG("dbv blending L:(%d,%d),R:(%d,%d) V:(%d,%d)\n",
					left_item, left_value, right_item, right_value, tmp_item, result);
			if (result < 0) {
				result = 0;
				ODDMRFLOW_LOG("alpha out of range [0, 128], use %d instead\n", result);
			}
			if (result > 128) {
				result = 128;
				ODDMRFLOW_LOG("alpha out of range [0, 128], use %d instead\n", result);
			}
			param.alpha = (uint32_t)result;
		}
	} else {
		param.index_l = 0;
		param.index_h = 0;
		param.alpha = 0;
	}
	return param;
}

static void mtk_oddmr_od_remap(struct mtk_ddp_comp *comp,
	 uint32_t bl_level, enum mtk_oddmr_remap_ctrl remap_ctrl)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	uint32_t *remap_offset= od_param->adl_basic_info.remap_offset;
	struct mtk_oddmr_remap_user_info user_info;
	uint32_t remap_l, remap_h, remap_v;
	int result;
	struct mtk_disp_od_dbv_param dbv_param;

	ODDMRAPI_LOG("bl %d+\n", bl_level);
	user_info.user = REMAP_USER_OD;
	user_info.reduce_offset = 0;
	user_info.remap_gain = MAX_REMAP_GAIN;

	/* USER_UNREGISTER */
	if (remap_ctrl == USER_UNREGISTER) {
		mtk_oddmr_remap_gain_update(comp, remap_ctrl, user_info);
		return;
	}

	/* USER_REGISTER or BL_CHG*/
	//dbv blending: index_l, index_h, alpha
	dbv_param = mtk_oddmr_od_dbv_lookup(comp, bl_level);
	//remap blending using index_l, index_h, alpha
	remap_l = remap_offset[dbv_param.index_l];
	remap_h = remap_offset[dbv_param.index_h];
	result = mtk_oddmr_gain_interpolation(0, dbv_param.alpha, 128, remap_l, remap_h);
	remap_v = (uint32_t)result;
	ODDMRFLOW_LOG("dbv index_l/h: %d / %d, alpha %d\n",
		dbv_param.index_l, dbv_param.index_h, dbv_param.alpha);
	ODDMRFLOW_LOG("remap blending L:(%d,%d),R:(%d,%d) V:(%d,%d)\n",
			0, remap_l, 128, remap_h, dbv_param.alpha, remap_v);

	user_info.reduce_offset = remap_v;
	mtk_oddmr_remap_gain_update(comp, remap_ctrl, user_info);
}

void mtk_oddmr_od_bl_chg(struct mtk_ddp_comp *comp, uint32_t bl_level, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	int table_idx, ret;

	if (oddmr_data->primary_data->od_state >= ODDMR_INIT_DONE) {
		ODDMRAPI_LOG("+\n");
		if (oddmr_data->data->od_version >= MTK_OD_V4) {//no od_force_off
			oddmr_data->primary_data->od_primary.adl_req = true;
			mtk_oddmr_od_adl_req(comp);
			//only re-compute od remap if the od remap user is still registered.
			if (oddmr_data->remap_data.remap_user & (0x1 << REMAP_USER_OD))
				mtk_oddmr_od_remap(comp, bl_level, BL_CHG);//start remap after od init
			return;
		}

		ret = mtk_oddmr_od_table_lookup(oddmr_data, &oddmr_data->primary_data->current_timing,
			&table_idx, false);
		ODDMRAPI_LOG("od_bl_change, %d\n", ret);
		if (ret >= 0)
			oddmr_data->od_data.od_force_off = false;
		else
			oddmr_data->od_data.od_force_off = true;
		if (comp->mtk_crtc->is_dual_pipe) {
			struct mtk_ddp_comp *comp1 = oddmr_data->companion;
			struct mtk_disp_oddmr *oddmr1_data = comp_to_oddmr(comp1);

			oddmr1_data->od_data.od_force_off = oddmr_data->od_data.od_force_off;
		}
	}
}

/*
 * content fps computed by diff of two dirty-frame sof
 * current_timing records vrefresh
 * content_timing records content fps
 * content_timing and current_timing record same bl
 */
static void mtk_oddmr_od_content_timing(struct mtk_disp_oddmr *oddmr_data,
		struct mtk_oddmr_timing *content_timing)
{
	ktime_t sof_diff = 0;
	unsigned int content_fps = 0;
	struct mtk_oddmr_timing *current_timing = &oddmr_data->primary_data->current_timing;

	if (oddmr_data->primary_data->fix_bl_fps)
		return;
	sof_diff = oddmr_data->primary_data->od_primary.sof_time
			- oddmr_data->primary_data->od_primary.sof_time_last; //ns
	if (sof_diff <= 0) {
		content_fps = current_timing->vrefresh;
		ODDMRAPI_LOG("error: sof_diff<=0, content_fps=vrefresh\n");
	} else {
		content_fps = 1000000000 / sof_diff;
	}
	ODDMRAPI_LOG("sof: last %lld, curr %lld, diff %lld; content_fps %d\n",
			oddmr_data->primary_data->od_primary.sof_time_last,
			oddmr_data->primary_data->od_primary.sof_time, sof_diff, content_fps);

	content_timing->vrefresh = content_fps;
	content_timing->bl_level = current_timing->bl_level;
}

/*
 * od table changes by bl and vrefresh (content fps when od_fps_mode=1)
 * od_force_off = true if vrefresh and/or bl not supported (when od_fps_mode=0)
 * od_force_off also changed by mtk_oddmr_od_timing_chg_dual and mtk_oddmr_od_bl_chg
 * od_force_off2 = true if content fps and/or bl not supported (when od_fps_mode=1)
 * od_cur_vrefresh and od_cur_bl_level will only record last supported fps and bl
 */
static void mtk_oddmr_od_table_chg_by_timing(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle,
		struct mtk_oddmr_timing *current_timing)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_ddp_comp *comp1;
	struct mtk_disp_oddmr *oddmr1_data = NULL;
	uint32_t weight[3] = {0};
	int ret = 0;
	uint32_t od_fps_mode = oddmr_data->primary_data->od_primary.od_fps_mode;
	int od_update_sram_last = 0;
	bool check_force_flip = false;
	static unsigned int old_vrefresh, old_bl_level;
	int sram_idx, sram_table_idx, table_idx;

	ODDMRAPI_LOG("+\n");
	ODDMRAPI_LOG("before, od_cur_vrefresh %d vrefresh %d od_cur_bl_level %d bl_level %d\n",
			oddmr_data->od_data.od_cur_vrefresh, current_timing->vrefresh,
			oddmr_data->od_data.od_cur_bl_level, current_timing->bl_level);
	if (oddmr_data->data->od_version >= MTK_OD_V2) {
		od_update_sram_last = oddmr_data->od_data.od_update_sram;
		oddmr_data->od_data.od_update_sram = 0;
	}
	if (oddmr_data->od_data.od_cur_vrefresh != current_timing->vrefresh ||
		oddmr_data->od_data.od_cur_bl_level != current_timing->bl_level) {
		check_force_flip = (oddmr_data->data->od_version >= MTK_OD_V2) && (od_fps_mode == 1) &&
			(od_update_sram_last == 1); //check if need force flip in mtk_oddmr_od_table_lookup.
		ret = mtk_oddmr_od_table_lookup(oddmr_data, current_timing, &table_idx, check_force_flip);
		ODDMRLOW_LOG("od_table_chg_ret %d, check_force_flip %d\n", ret, check_force_flip);
		if (comp->mtk_crtc->is_dual_pipe) {
			comp1 = oddmr_data->companion;
			oddmr1_data = comp_to_oddmr(comp1);
		}
		if (ret >= 0) {
			if (ret == 1) {
				//flip
				mtk_oddmr_od_flip(comp, handle);
				if (comp->mtk_crtc->is_dual_pipe)
					mtk_oddmr_od_flip(comp1, handle);
				oddmr_data->od_data.od_cur_vrefresh = current_timing->vrefresh;
				oddmr_data->od_data.od_cur_bl_level = current_timing->bl_level;
			} else if (oddmr_data->data->is_od_table_bl_chg && ret == 2) {
				if (oddmr_data->data->od_version >= MTK_OD_V2)
					oddmr_data->od_data.od_update_sram = 1;
				oddmr_data->primary_data->update_table_work.data = (void *)comp;
				queue_work(oddmr_data->primary_data->oddmr_wq,
					&oddmr_data->primary_data->update_table_work.task);
				old_vrefresh = current_timing->vrefresh;
				old_bl_level = current_timing->bl_level;
			} else if (ret == 0) {
				//current table is best choice, or sram is updating
				oddmr_data->od_data.od_cur_vrefresh = current_timing->vrefresh;
				oddmr_data->od_data.od_cur_bl_level = current_timing->bl_level;
			} else if (ret == 3) {
				// force flip sram
				mtk_oddmr_od_flip(comp, handle);
				if (comp->mtk_crtc->is_dual_pipe)
					mtk_oddmr_od_flip(comp1, handle);
				oddmr_data->od_data.od_cur_vrefresh = old_vrefresh;
				oddmr_data->od_data.od_cur_bl_level = old_bl_level;
			}

			mtk_oddmr_od_gain_lookup(comp, current_timing->vrefresh,
					current_timing->bl_level, table_idx, weight);
			mtk_oddmr_set_od_weight_dual(comp, weight, handle);
			if (od_fps_mode == 1) {
				oddmr_data->od_data.od_force_off2 = false;
				if (comp->mtk_crtc->is_dual_pipe)
					oddmr1_data->od_data.od_force_off2 = false;
			} else {
				oddmr_data->od_data.od_force_off = false;
				if (comp->mtk_crtc->is_dual_pipe)
					oddmr1_data->od_data.od_force_off = false;
			}
		} else {
			if (od_fps_mode == 1) {
				oddmr_data->od_data.od_force_off2 = true;
				if (comp->mtk_crtc->is_dual_pipe)
					oddmr1_data->od_data.od_force_off2 = true;
			} else {
				oddmr_data->od_data.od_force_off = true;
				if (comp->mtk_crtc->is_dual_pipe)
					oddmr1_data->od_data.od_force_off = true;
			}
		}
	} else {
		if (od_fps_mode == 1) {
			oddmr_data->od_data.od_force_off2 =false;
			if (comp->mtk_crtc->is_dual_pipe)
				oddmr1_data->od_data.od_force_off2 = false;
		}
		if (oddmr_data->od_data.od_force_off_last &&
			!oddmr_data->od_data.od_force_off && !oddmr_data->od_data.od_force_off2) {
			sram_idx = oddmr_data->od_data.od_sram_read_sel;
			sram_table_idx = oddmr_data->od_data.od_sram_table_idx[!!sram_idx];
			table_idx = oddmr_data->od_data.od_dram_sel[sram_table_idx];
			mtk_oddmr_od_gain_lookup(comp, current_timing->vrefresh,
					current_timing->bl_level, table_idx, weight);
			if (oddmr_data->data->od_version >= MTK_OD_V3)
				DDPMSG("OD weight restore from force off: R %u G %u B %u (sram%d %d table%d)\n",
					weight[0], weight[1], weight[2], sram_idx, sram_table_idx, table_idx);
			else
				DDPMSG("OD weight restore from force off: %u (sram%d %d table%d)\n",
					weight[1], sram_idx, sram_table_idx, table_idx);
			mtk_oddmr_set_od_weight_dual(comp, weight, handle);
		}
	}
	ODDMRAPI_LOG("after, od_cur_vrefresh %d vrefresh %d od_cur_bl_level %d bl_level %d\n",
			oddmr_data->od_data.od_cur_vrefresh, current_timing->vrefresh,
			oddmr_data->od_data.od_cur_bl_level, current_timing->bl_level);
}

/*
 * table changed by vrefresh and bl if od_fps_mode=0
 * table changed by content_fps and bl if od_fps_mode=1
 */
static void mtk_oddmr_od_table_chg(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_timing *current_timing = &oddmr_data->primary_data->current_timing;
	struct mtk_oddmr_timing *od_content_timing = &oddmr_data->primary_data->od_primary.od_content_timing;

	if (oddmr_data->primary_data->od_state >= ODDMR_INIT_DONE) {
		ODDMRAPI_LOG("+\n");
		if (oddmr_data->primary_data->od_primary.od_fps_mode == 1){
			mtk_oddmr_od_content_timing(oddmr_data, od_content_timing);
			mtk_oddmr_od_table_chg_by_timing(comp, handle, od_content_timing);
			return;
		}
		mtk_oddmr_od_table_chg_by_timing(comp, handle, current_timing);
	}
}

static int mtk_oddmr_od_adl_sram_read(struct mtk_ddp_comp *comp, uint8_t *sram_buf,
	uint32_t idx_od, uint32_t sram_idx)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;
	int srams, cols, rows, raw_offset, i;
	uint32_t value, mask, channel;
	ktime_t time_diff;
	bool od_en;

	ODDMRAPI_LOG("+\n");
	for (channel = 0; channel < 3; channel ++) {
		time_diff = ktime_get();
		od_en = oddmr_data->od_data.od_enable && !comp->mtk_crtc->sec_on;
		if (!od_en || !(oddmr_data->od_data.od_enable_req && !oddmr_data->pq_od_bypass)
			|| (mtk_oddmr_read(comp, MT6991_DISP_ODDMR_OD_CTRL_EN) & 0x01) == 0)
			return -1;

		if((priv->sw_ver == A0_CHIP) && (priv->data->mmsys_id == MMSYS_MT6995)) {
			mtk_oddmr_top_prepare(comp, NULL);
			// mtk_oddmr_top_config(comp, NULL, sram_handle);
			value = 0; mask = 0;
			SET_VAL_MASK(value, mask, 1, BYPASS_SHADOW);
			mtk_oddmr_write_mask(comp, value, DISP_ODDMR_TOP_SHADOW_CTRL, mask, NULL);
			value = 0; mask = 0;
			SET_VAL_MASK(value, mask, 1, OD_BYPASS_SHADOW);
			mtk_oddmr_write_mask(comp, value, DISP_ODDMR_OD_SHADOW_CTRL, mask, NULL);
			value = 0; mask = 0;
			SET_VAL_MASK(value, mask, 1, SPR2RGB_BYPASS_SHADOW);
			mtk_oddmr_write_mask(comp, value, DISP_ODDMR_SPR_SHADOW_CTRL, mask, NULL);
			value = 0; mask = 0;
			SET_VAL_MASK(value, mask, 1, OD_SPR2RGB_BYPASS_SHADOW);
			mtk_oddmr_write_mask(comp, value, DISP_ODDMR_OD_SPR_SHADOW_CTRL, mask, NULL);
			// mtk_oddmr_od_restore_pre_cfg_mt6995(comp, NULL);
			value = 0; mask = 0;
			SET_VAL_MASK(value, mask, 0, MT6991_REG_OD_SPR2RGB_BYPASS); // =1 will cause OD bypass
			mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_TOP_OD_S2R_BYPASS, mask, NULL);
			mtk_oddmr_set_od_clk(comp, 1, NULL);
			mtk_oddmr_write(comp, 0, DISP_ODDMR_TOP_OD_BYASS, NULL);
		}

		value = 0; mask = 0;
		if (idx_od == 0) {// 1st OD
			SET_VAL_MASK(value, mask, sram_idx, REG_OD_SRAM_WRITE_IDX);
			mtk_oddmr_write_mask(comp, value, reg_003C_OD_1ST_BKA336, mask, NULL);
			value = 0; mask = 0;
			SET_VAL_MASK(value, mask, 1 << channel, REG_BGR_OD_SRAM_IO_EN); //bit0: W, bit1~bit3: BGR
			mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, mask, NULL);
		} else {// 2nd OD
			SET_VAL_MASK(value, mask, sram_idx, REG_OD_2ND_SRAM_WRITE_IDX);
			mtk_oddmr_write_mask(comp, value, reg_003C_OD_1ST_BKA336, mask, NULL);
			value = 0; mask = 0;
			SET_VAL_MASK(value, mask, 1 << channel, REG_BGR_OD_SRAM_IO_EN); //bit1~bit3: BGR, bit4: W
			mtk_oddmr_write_mask(comp, value, MT6995_DISP_ODDMR_OD_SRAM_CTRL_13, mask, NULL);
		}

		for (srams = 1; srams < 5; srams++) {
			rows = (srams < 3) ? 17 : 16;
			cols = (srams % 2 == 1) ? 17 : 16;
			raw_offset = channel * 4 + srams - 1;
			for (i = 0; i < rows * cols; i++) {
				mtk_oddmr_write_cpu(comp, 0x4000 | (i & 0x1FF),
					(MT6991_DISP_ODDMR_OD_SRAM_CTRL_1 + 12 * (srams - 1)));
				sram_buf[16 * i + raw_offset] = mtk_oddmr_read(comp,
					(MT6991_DISP_ODDMR_OD_SRAM_CTRL_3 + 12 * (srams - 1)));
			}
		}

		value = 0; mask = 0;
		if (idx_od == 0) {// 1st OD
			SET_VAL_MASK(value, mask, 0, REG_OD_SRAM_WRITE_IDX);
			mtk_oddmr_write_mask(comp, value, reg_003C_OD_1ST_BKA336, mask, NULL);
			value = 0; mask = 0;
			SET_VAL_MASK(value, mask, 0, REG_BGR_OD_SRAM_IO_EN); //bit0: W, bit1~bit3: BGR
			mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, mask, NULL);
		} else {// 2nd OD
			SET_VAL_MASK(value, mask, 0, REG_OD_2ND_SRAM_WRITE_IDX);
			mtk_oddmr_write_mask(comp, value, reg_003C_OD_1ST_BKA336, mask, NULL);
			value = 0; mask = 0;
			SET_VAL_MASK(value, mask, 0, REG_BGR_OD_SRAM_IO_EN); //bit1~bit3: BGR, bit4: W
			mtk_oddmr_write_mask(comp, value, MT6995_DISP_ODDMR_OD_SRAM_CTRL_13, mask, NULL);
		}

		od_en = oddmr_data->od_data.od_enable && !comp->mtk_crtc->sec_on;
		if (!od_en || !(oddmr_data->od_data.od_enable_req && !oddmr_data->pq_od_bypass)
			|| (mtk_oddmr_read(comp, MT6991_DISP_ODDMR_OD_CTRL_EN) & 0x01) == 0)
			return -1;
		time_diff = div_u64(ktime_get() - time_diff, 1000); //us
		ODDMRAPI_LOG("-, SRAM[%d], Channel %d, %lld us\n", idx_od * 2 + sram_idx, channel, time_diff);
	}
	return 0;
}

static int mtk_oddmr_od_adl_sram_compare(uint8_t *buf, uint8_t *buf2)
{
	int raw_offset, rows, cols, channel, srams, i, num_wrong = 0;

	for (channel = 0; channel < 3; channel++) {
		for (srams = 1; srams < 5; srams++) {
			rows = (srams < 3) ? 17 : 16;
			cols = (srams % 2 == 1) ? 17 : 16;
			raw_offset = channel * 4 + srams - 1;
			for (i = 0; i < rows * cols; i++) {
				if (buf[16 * i + raw_offset] != buf2[16 * i + raw_offset])
					num_wrong++;
			}
		}
	}
	return num_wrong;
}

static int mtk_oddmr_od_adl_sram_dump(struct mtk_ddp_comp *comp, bool sram_check)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_disp_od_primary *od_primary = &oddmr_data->primary_data->od_primary;
	struct mtk_oddmr_od_param *od_param = &od_primary->od_param;
	struct mtk_oddmr_od_tuning_param *tuning_param = &od_primary->od_tuning_param;
	int ret, pm_ret;
	int idx_od, sram_idx, num_wrong = 0;
	uint8_t *buf, *buf2;
	bool dump_en_tmp;
	int adl_idx[4];

	mutex_lock(&od_primary->od_load_param_lock);
	memcpy(adl_idx, od_primary->adl_idx, sizeof(adl_idx));
	mutex_unlock(&od_primary->od_load_param_lock);

	ODDMRFLOW_LOG("+, adl table index: %d, %d, %d, %d\n",
		adl_idx[0], adl_idx[1], adl_idx[2], adl_idx[3]);
	if (adl_idx[0] < 0) {
		if (sram_check)
			atomic_set(&od_primary->adl_lock, 0);
		return 0;
	}
	if (sram_check && oddmr_data->od_data.buf_read_sram == NULL) {
		oddmr_data->od_data.buf_read_sram = kzalloc(289 * 16, GFP_KERNEL);
		if (oddmr_data->od_data.buf_read_sram == NULL) {
			PCPR_ERR("%s fail kzalloc size 289*16 u8\n", __func__);
			goto fail;
		}
	}

	ret = mtk_oddmr_od_trigger_frame(comp);//wait nex sof to make sure adl done in sof-mode
	if (ret <= 0)
		goto fail;

	mtk_drm_idlemgr_kick(__func__, &comp->mtk_crtc->base, 1);
	ret = mtk_oddmr_acquire_clock(comp);
	if (ret != 0)
		goto fail;
	pm_ret = mtk_vidle_pq_power_get(__func__);
	if (pm_ret) {
		PCPR_ERR("%s pq_power_get failed %d, skip\n", __func__, pm_ret);
		mtk_oddmr_release_clock(comp);
		goto fail;
	}

	for (idx_od = 0; idx_od < 2; idx_od++) {
		for (sram_idx = 0; sram_idx < 2; sram_idx++) {
			if (adl_idx[idx_od * 2 + sram_idx] < 0)
				continue;

			if (sram_check) {
				buf = oddmr_data->od_data.buf_read_sram;
				memset(buf, 0, 289 * 16);
			} else {
				buf = (uint8_t *)(tuning_param->buf + tuning_param->start_adlr);
				buf += 289 * 16 * (idx_od * 2 + sram_idx);
			}
			ret = mtk_oddmr_od_adl_sram_read(comp, buf, idx_od, sram_idx);
			if (ret < 0) {
				ODDMRFLOW_LOG("SRAM[%d], adl_idx %d: OD off, stop sram dump\n",
					idx_od * 2 + sram_idx, adl_idx[idx_od * 2 + sram_idx]);
				goto exit;
			}

			if (sram_check) {
				// compare to bin file
				if (idx_od == 0)
					buf2 = (uint8_t *)od_param->adl_table[0]->kvaddr;
				else
					buf2 = (uint8_t *)od_param->adl_table[1]->kvaddr;
				buf2 += adl_idx[idx_od * 2 + sram_idx] * 289 * 16;

				num_wrong = mtk_oddmr_od_adl_sram_compare(buf, buf2);
				if (num_wrong > 0) {
					DDPAEE("%s: SRAM[%d], adl_idx %d: num_wrong %d\n",
						__func__, idx_od * 2 + sram_idx,
						adl_idx[idx_od * 2 + sram_idx], num_wrong);
					dump_en_tmp = g_oddmr_dump_en;
					g_oddmr_dump_en = true;
					mtk_drm_crtc_analysis(&(comp->mtk_crtc->base));
					mtk_drm_crtc_dump(&(comp->mtk_crtc->base));
					g_oddmr_dump_en = dump_en_tmp;
				} else {
					ODDMRFLOW_LOG("SRAM[%d], adl_idx %d: num_wrong %d\n",
						idx_od * 2 + sram_idx,
						adl_idx[idx_od * 2 + sram_idx], num_wrong);
				}
			}
		}
	}
exit:
	if (!pm_ret)
		mtk_vidle_pq_power_put(__func__);
	mtk_oddmr_release_clock(comp);
	if (sram_check) {
		mutex_lock(&od_primary->od_load_param_lock);
		od_primary->adl_idx[0] = -1;//stop adl check
		mutex_unlock(&od_primary->od_load_param_lock);
		atomic_set(&od_primary->adl_lock, 0);
	}
	return 0;
fail:
	if (sram_check) {
		mutex_lock(&od_primary->od_load_param_lock);
		od_primary->adl_idx[0] = -1;//stop adl check
		mutex_unlock(&od_primary->od_load_param_lock);
		atomic_set(&od_primary->adl_lock, 0);
	}
	return -1;
}

static void mtk_oddmr_update_table_handle(struct work_struct *work_item)
{
	struct mtk_disp_oddmr *oddmr_data = NULL;
	struct mtk_oddmr_od_param *od_param = NULL;
	struct mtk_ddp_comp *comp = NULL;
	struct cmdq_pkt *cmdq_handle0 = NULL;
	struct cmdq_pkt *cmdq_handle1 = NULL;
	struct mtk_drm_crtc *mtk_crtc = NULL;
	struct cmdq_client *client = NULL;
	uint32_t update_sram_idx, updata_dram_idx;
	int ret, pm_ret;
	struct work_struct_oddmr_data *work_data = container_of(work_item,
						struct work_struct_oddmr_data, task);

	if (!work_data->data)
		return;
	comp  = (struct mtk_ddp_comp *)work_data->data;
	oddmr_data = comp_to_oddmr(work_data->data);
	od_param = &oddmr_data->primary_data->od_primary.od_param;
	mtk_crtc = comp->mtk_crtc;

	ODDMRFLOW_LOG("+\n");
	if (oddmr_data->data->od_version >= MTK_OD_V4) {
		if (oddmr_data->od_data.od_sram_check)
			mtk_oddmr_od_adl_sram_dump(comp, true);
		else
			atomic_set(&oddmr_data->primary_data->od_primary.adl_lock, 0);
		return;
	}
	mtk_drm_idlemgr_kick(__func__,
			&comp->mtk_crtc->base, 1);
	ret = mtk_oddmr_acquire_clock(comp);
	if (ret == 0) {
		pm_ret = mtk_vidle_pq_power_get(__func__);
		if (pm_ret) {
			PCPR_ERR("%s pq_power_get failed %d, skip\n", __func__, pm_ret);
			mtk_oddmr_release_clock(comp);
			return;
		}
		CRTC_MMP_EVENT_START(0, oddmr_ctl,
			oddmr_data->od_data.od_dram_sel[0], oddmr_data->od_data.od_dram_sel[1]);
		ODDMRFLOW_LOG("ODDMR_TABLE_UPDATING\n");
		oddmr_data->primary_data->od_state = ODDMR_TABLE_UPDATING;
		/* In case hasn't yet enabled by mtk_oddmr_set_od_enable. */
		if (oddmr_data->data->od_version >= MTK_OD_V2)
			mtk_oddmr_set_top_clk_force(comp, 1, NULL);

		if (mtk_crtc->gce_obj.client[CLIENT_PQ])
			client = mtk_crtc->gce_obj.client[CLIENT_PQ];
		else
			client = mtk_crtc->gce_obj.client[CLIENT_CFG];
		cmdq_mbox_enable(client->chan);
		update_sram_idx = (uint32_t)!oddmr_data->od_data.od_sram_read_sel;
		updata_dram_idx = (uint32_t)od_param->updata_dram_table;
		CRTC_MMP_MARK(0, oddmr_ctl, 10, 0);
		cmdq_handle0 =
			oddmr_data->od_data.od_sram_pkgs[updata_dram_idx][update_sram_idx];
		cmdq_pkt_refinalize(cmdq_handle0);
		CRTC_MMP_MARK(0, oddmr_ctl, (unsigned long)cmdq_handle0, updata_dram_idx);
		cmdq_pkt_flush(cmdq_handle0);
		CRTC_MMP_MARK(0, oddmr_ctl, 10, 2);
		ODDMRFLOW_LOG("now dram0 %d, now_dram1 %d\n",
			oddmr_data->od_data.od_dram_sel[0], oddmr_data->od_data.od_dram_sel[1]);
		oddmr_data->od_data.od_dram_sel[update_sram_idx] = updata_dram_idx;
		if (comp->mtk_crtc->is_dual_pipe) {
			struct mtk_ddp_comp *comp1 = oddmr_data->companion;
			struct mtk_disp_oddmr *oddmr1_data = comp_to_oddmr(comp1);

			cmdq_handle1 =
				oddmr1_data->od_data.od_sram_pkgs[updata_dram_idx][update_sram_idx];
			cmdq_pkt_refinalize(cmdq_handle1);
			CRTC_MMP_MARK(0, oddmr_ctl, 11, 0);
			CRTC_MMP_MARK(0, oddmr_ctl, (unsigned long)cmdq_handle1, updata_dram_idx);
			cmdq_pkt_flush(cmdq_handle1);
			CRTC_MMP_MARK(0, oddmr_ctl, 11, 2);
			oddmr1_data->od_data.od_dram_sel[update_sram_idx] = updata_dram_idx;
		}
		cmdq_mbox_disable(client->chan);
		ODDMRFLOW_LOG("now sram %d, update_sram %d, dram %d\n",
			oddmr_data->od_data.od_sram_read_sel,update_sram_idx, updata_dram_idx);
		if (!oddmr_data->od_data.od_sram_check) {
			oddmr_data->primary_data->od_state = ODDMR_INIT_DONE;
			ODDMRFLOW_LOG("ODDMR_INIT_DONE\n");
		}

		CRTC_MMP_EVENT_END(0, oddmr_ctl, update_sram_idx, updata_dram_idx);
		if (!pm_ret)
			mtk_vidle_pq_power_put(__func__);
		mtk_oddmr_release_clock(comp);

		if (oddmr_data->od_data.od_sram_check) {
			/* SRAM read back checking */
			ODDMRFLOW_LOG("od sram %d check\n", update_sram_idx);
			oddmr_data->od_data.od_sram_reading = true;
			mtk_oddmr_od_dump_sram(comp, update_sram_idx, 0,
				oddmr_data->od_data.od_sram_check);
			mtk_oddmr_od_dump_sram(comp, update_sram_idx, 1,
				oddmr_data->od_data.od_sram_check);
			mtk_oddmr_od_dump_sram(comp, update_sram_idx, 2,
				oddmr_data->od_data.od_sram_check);
			oddmr_data->od_data.od_sram_reading = false;
			oddmr_data->primary_data->od_state = ODDMR_INIT_DONE;
			ODDMRFLOW_LOG("ODDMR_INIT_DONE\n");
		}
	} else {
		ODDMRFLOW_LOG("clock not on %d\n", ret);
	}
}

void mtk_oddmr_create_workqueue(struct mtk_disp_oddmr *oddmr_data)
{
	char thread_name[20] = "mtk_oddmr_wq_0";

	sprintf(thread_name, "mtk_oddmr_wq_%d", oddmr_data->ddp_comp.id);
	oddmr_data->primary_data->oddmr_wq = create_singlethread_workqueue(thread_name);
	if (!oddmr_data->primary_data->oddmr_wq) {
		DDPMSG("Failed to create oddmr workqueue\n");
		return;
	}

	INIT_WORK(&oddmr_data->primary_data->update_table_work.task, mtk_oddmr_update_table_handle);
}

/* Restore config for mt6995 A0. Will be called by mtk_oddmr_od_pre_cfg for ADL. */
void mtk_oddmr_od_restore_pre_cfg_mt6995(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	uint32_t value, mask;
	bool od_en;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRAPI_LOG("state %d+\n", oddmr_data->primary_data->od_state);
	if (oddmr_data->primary_data->od_state < ODDMR_INIT_DONE)
		return;

	/* SLC RG Setting*/
	mtk_oddmr_od_set_slc(comp, handle, 0x12, 0x6);

	/* SMI */
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 2, REG_ODR_RE_ULTRA_MODE);
	SET_VAL_MASK(value, mask, 1, REG_ODR_STASH_ULTRA_RE_FRCE);
	mtk_oddmr_write_mask(comp, value, MT6993_DISP_ODDMR_SMI_SB_FLG_ODR, mask, handle);
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 2, REG_ODW_WR_ULTRA_MODE);
	SET_VAL_MASK(value, mask, 1, REG_ODW_STASH_ULTRA_WR_FRCE);
	mtk_oddmr_write_mask(comp, value, MT6993_DISP_ODDMR_SMI_SB_FLG_ODW, mask, handle);

	od_en = oddmr_data->od_data.od_enable && !comp->mtk_crtc->sec_on;
	/* od_clk (OD_UDMA_CTR_0), TOP_OD_BYASS, DDREN */
	if (od_en) {
		mtk_oddmr_set_od_clk(comp, 1, handle);
		mtk_oddmr_write(comp, 0, DISP_ODDMR_TOP_OD_BYASS, handle);
	} else {
		mtk_oddmr_write(comp, 1, DISP_ODDMR_TOP_OD_BYASS, handle);
		mtk_oddmr_set_od_clk(comp, 0, handle);
	}
}

/*
 * Restore config for mt6995 A0. Will be called by mtk_oddmr_od_late_cfg to avoid potential
 * overwritten by mtk_oddmr_top_config in COMP_ODDMR_CFG.
 */
void mtk_oddmr_od_restore_late_cfg_mt6995(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	uint32_t value, mask;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRAPI_LOG("state %d+\n", oddmr_data->primary_data->od_state);
	if (oddmr_data->primary_data->od_state < ODDMR_INIT_DONE)
		return;

	/* FRAME_HEIGHT / VSIZE for PU */
	if (oddmr_data->set_partial_update == MTK_PARTIAL_UPDATE_SISO) {
		unsigned int top_overhead_v =
					(!comp->mtk_crtc->tile_overhead_v.top_overhead_v)
					? 0 : oddmr_data->tile_overhead_v.top_overhead_v;
		unsigned int bot_overhead_v =
					(!comp->mtk_crtc->tile_overhead_v.bot_overhead_v)
					? 0 : oddmr_data->tile_overhead_v.bot_overhead_v;
		ODDMRAPI_LOG("PU=1: roi_height %d, overhead_v T %d B %d\n",
				oddmr_data->roi_height, top_overhead_v, bot_overhead_v);
		if (oddmr_data->data->od_version >= MTK_OD_V2) {
			//ODDMR input size
			mtk_oddmr_write(comp,
				(oddmr_data->roi_height + top_overhead_v + bot_overhead_v),
				MT6991_DISP_ODDMR_REG_ODDMR_FRAME_HEIGHT, handle);
			//OUTP size
			mtk_oddmr_write(comp,
				(oddmr_data->roi_height + top_overhead_v + bot_overhead_v),
				MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_VSIZE, handle);
			mtk_oddmr_write(comp,
				(oddmr_data->roi_height + top_overhead_v + bot_overhead_v),
				MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_VSIZE, handle);
		}
	}

	/* OD_HSK */
	mtk_oddmr_od_hsk(comp, handle);
}

static int mtk_oddmr_od_2nd_od_ctrl(struct mtk_ddp_comp *comp, void *data)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = NULL;
	uint32_t od_2nd;

	ODDMRAPI_LOG("+\n");
	if (oddmr_data->data->od_version < MTK_OD_V4) {
		PCPR_ERR("%s 2nd od not support\n", __func__);
		return -1;
	}
	if (!data) {
		PCPR_ERR("%s 2nd od ctrl is invalid\n", __func__);
		return -EINVAL;
	}
	if (oddmr_data->primary_data->od_state < ODDMR_INIT_DONE) {
		PCPR_ERR("%s cannot change 2nd od ctrl, state %d\n", __func__, oddmr_data->primary_data->od_state);
		return -1;
	}
	od_param = &oddmr_data->primary_data->od_primary.od_param;
	od_2nd = (uint32_t)(*(uint8_t *)data);
	DDPMSG("%s: 2nd od enable %d +\n", __func__, od_2nd);
	if (od_2nd == 1 && od_param->adl_table[1] == NULL) {
		PCPR_ERR("%s: invalid 2nd od table\n", __func__);
		return -EINVAL;
	}
	mutex_lock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
	oddmr_data->primary_data->od_primary.od_2nd_req = od_2nd;
	mutex_unlock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
	return 0;
}

static int mtk_oddmr_set_od_retrig(struct mtk_disp_oddmr *oddmr_data,
	uint32_t en, uint32_t retrig_num, uint32_t floor_fps, uint32_t suppress_fps)
{
	struct mtk_ddp_comp *comp = &oddmr_data->ddp_comp;
	struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;
	struct mtk_msg_pq_session msg_data;
	int ret;

	ODDMRAPI_LOG("%s+ en %d, retrig_num %d, floor_fps %d, suppress_fps %d\n",
		__func__, en, retrig_num, floor_fps, suppress_fps);

	msg_data.crtc_id = drm_crtc_index(&comp->mtk_crtc->base);
	msg_data.feature = MTK_PQ_FEATURE_33;
	if (en) {
		msg_data.retrig_info.is_set = true;
		msg_data.retrig_info.enable= true;
		msg_data.retrig_info.floor_fps = floor_fps;
		msg_data.retrig_info.suppress_num= retrig_num;
		msg_data.retrig_info.suppress_fps = suppress_fps;
	} else {
		msg_data.retrig_info.is_set = true;
		msg_data.retrig_info.enable= false;
	}

	ret = mtk_request_pq_session(priv, &msg_data, msecs_to_jiffies(1000));
	if (ret <= 0) {
		PCPR_ERR("od retrig request %d timeout %d\n", en, ret);
		return -EAGAIN;
	}
	ODDMRAPI_LOG("- ret %d\n", ret);
	return 0;
}

static int mtk_oddmr_od_retrig_ctrl(struct mtk_ddp_comp *comp, void *data, unsigned int size)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = NULL;
	uint32_t od_2nd, retrig_num_req = 0, retrig_fps_req = 0, retrig_fps = 0;
	uint32_t retrig_num, floor_fps, suppress_fps;
	bool od_en;
	int ret;
	uint32_t *self_refresh_cnt = NULL;
	uint32_t index_l, index_h;
	struct mtk_disp_od_dbv_param dbv_param;

	ODDMRAPI_LOG("size %d+\n", size);
	if (oddmr_data->data->od_version < MTK_OD_V4) {
		PCPR_ERR("%s od retrig ctrl not support\n", __func__);
		return -1;
	}
	if (!data) {
		PCPR_ERR("%s od retrig arguments are invalid\n", __func__);
		return -EINVAL;
	}
	if (oddmr_data->primary_data->od_state < ODDMR_INIT_DONE) {
		PCPR_ERR("%s od not init, state %d\n", __func__, oddmr_data->primary_data->od_state);
		return -1;
	}

	od_param = &oddmr_data->primary_data->od_primary.od_param;
	mutex_lock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
	od_en = oddmr_data->od_data.od_enable && !comp->mtk_crtc->sec_on;
	od_2nd = od_param->od_basic_info.basic_param2.od_2nd;

	retrig_num_req = (uint32_t)(*(uint8_t *)data);
	if (size >= 2)
		retrig_fps_req = (uint32_t)(*((uint8_t *)data + 1));
	// retrig_num depends on od_2nd and retrig_num_req. Save retrig_num_req because for later use.
	oddmr_data->primary_data->od_primary.retrig_num_req = retrig_num_req;
	// update retrig_fps directly because it only depends on retrig_fps_req
	if (retrig_fps_req != 0)
		oddmr_data->primary_data->od_primary.retrig_fps = retrig_fps_req;
	retrig_fps = oddmr_data->primary_data->od_primary.retrig_fps;
	mutex_unlock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
	DDPMSG("%s: en %d, 2nd %d, num_req %d, fps_req %d, fps %d\n",
		__func__, od_en, od_2nd, retrig_num_req, retrig_fps_req, retrig_fps);

	if (!od_en) {
		ODDMRFLOW_LOG("config retrig later when od enabled\n");
		return 1;
	}
	/* disable retrig */
	if (retrig_num_req == 0) {
		ODDMRFLOW_LOG("no retrig\n");
		ret = mtk_oddmr_set_od_retrig(oddmr_data, 0, 0, 0, 0);
		return ret;
	}

	floor_fps = retrig_fps;
	suppress_fps = retrig_fps;

	/* force retrig only one frame, or single-frame od */
	if (retrig_num_req == 1 || od_2nd == 0) {
		ODDMRFLOW_LOG("single-frame od OR single-frame retrig\n");
		retrig_num = 1;
		mutex_lock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
		oddmr_data->primary_data->od_primary.retrig_num = retrig_num;
		mutex_unlock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
		ret = mtk_oddmr_set_od_retrig(oddmr_data, od_en, retrig_num, floor_fps, suppress_fps);
		return ret;
	}

	/* multi-frame od + retrig multiple frames */
	ODDMRFLOW_LOG("multi-frame od + multi-frame retrig\n");
	dbv_param = mtk_oddmr_od_dbv_lookup(comp, oddmr_data->primary_data->current_timing.bl_level);
	index_l = dbv_param.index_l;
	index_h = dbv_param.index_h;
	//max of self_refresh_cnt of two dbv node
	self_refresh_cnt = od_param->adl_basic_info.self_refresh_cnt;
	retrig_num = (self_refresh_cnt[index_l] > self_refresh_cnt[index_h]) ?
			self_refresh_cnt[index_l]: self_refresh_cnt[index_h];
	ODDMRFLOW_LOG("od_2nd %d, self_refresh_cnt_l/h: %d / %d, retrig_num %d\n",
		od_2nd, self_refresh_cnt[index_l], self_refresh_cnt[index_h], retrig_num);
	mutex_lock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
	oddmr_data->primary_data->od_primary.retrig_num = retrig_num;
	mutex_unlock(&oddmr_data->primary_data->od_primary.od_load_param_lock);

	ret = mtk_oddmr_set_od_retrig(oddmr_data, od_en, retrig_num, floor_fps, suppress_fps);
	return ret;
}

static int mtk_oddmr_od_retrig_enable(struct mtk_ddp_comp *comp,
	bool od_en, uint32_t od_2nd, uint32_t index_l, uint32_t index_h)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = NULL;
	uint32_t retrig_num_req = 0, retrig_fps_req = 0, retrig_fps = 0;
	uint32_t retrig_num, floor_fps, suppress_fps;
	int ret;
	uint32_t *self_refresh_cnt = NULL;

	ODDMRAPI_LOG("od_en %d+\n", od_en);
	if (!od_en) {
		ret = mtk_oddmr_set_od_retrig(oddmr_data, 0, 0, 0, 0);
		return ret;
	}

	od_param = &oddmr_data->primary_data->od_primary.od_param;
	mutex_lock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
	retrig_num_req = oddmr_data->primary_data->od_primary.retrig_num_req;
	retrig_fps = oddmr_data->primary_data->od_primary.retrig_fps;
	mutex_unlock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
	DDPINFO("%s: en %d, 2nd %d, num_req %d, fps %d\n",
		__func__, od_en, od_2nd, retrig_num_req, retrig_fps);

	/* disable retrig */
	if (retrig_num_req == 0) {
		ODDMRFLOW_LOG("no retrig\n");
		ret = mtk_oddmr_set_od_retrig(oddmr_data, 0, 0, 0, 0);
		return ret;
	}

	floor_fps = retrig_fps;
	suppress_fps = retrig_fps;

	/* force retrig only one frame, or single-frame od */
	if (retrig_num_req == 1 || od_2nd == 0) {
		ODDMRFLOW_LOG("single-frame od OR single-frame retrig\n");
		retrig_num = 1;
		mutex_lock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
		oddmr_data->primary_data->od_primary.retrig_num = retrig_num;
		mutex_unlock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
		ret = mtk_oddmr_set_od_retrig(oddmr_data, od_en, retrig_num, floor_fps, suppress_fps);
		return ret;
	}

	/* multi-frame od + retrig multiple frames */
	ODDMRFLOW_LOG("multi-frame od + multi-frame retrig\n");
	//max of self_refresh_cnt of two dbv node
	self_refresh_cnt = od_param->adl_basic_info.self_refresh_cnt;
	retrig_num = (self_refresh_cnt[index_l] > self_refresh_cnt[index_h]) ?
			self_refresh_cnt[index_l]: self_refresh_cnt[index_h];
	ODDMRFLOW_LOG("od_2nd %d, self_refresh_cnt_l/h: %d / %d, retrig_num %d\n",
		od_2nd, self_refresh_cnt[index_l], self_refresh_cnt[index_h], retrig_num);
	mutex_lock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
	oddmr_data->primary_data->od_primary.retrig_num = retrig_num;
	mutex_unlock(&oddmr_data->primary_data->od_primary.od_load_param_lock);

	ret = mtk_oddmr_set_od_retrig(oddmr_data, od_en, retrig_num, floor_fps, suppress_fps);
	return ret;
}

/* ADL init */
static void mtk_oddmr_od_adl_init(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	int i;
	uint32_t value, mask, od_2nd;
	dma_addr_t addr_1st = od_param->adl_table[0]->dma_addr;
	dma_addr_t addr_2nd = NULL;

	ODDMRAPI_LOG("+\n");
	mutex_lock(&oddmr_data->primary_data->od_primary.od_load_param_lock);//for 2nd_od_ctrl
	od_2nd = od_param->od_basic_info.basic_param2.od_2nd;
	mutex_unlock(&oddmr_data->primary_data->od_primary.od_load_param_lock);

	//1st adl addr setting
	for (i = 0; i < 4; i++) {
		// 1st adl addr
		mtk_oddmr_write_mask(comp, addr_1st >> 4, reg_005C_OD_1ST_BKA336 + i * 8,
			REG_FLD_MASK(REG_OD_BASE_ADDR), handle);
		mtk_oddmr_write_mask(comp, addr_1st >> 20, reg_0060_OD_1ST_BKA336 + i * 8,
			REG_FLD_MASK(REG_OD_BASE_ADDR), handle);
	}
	//2nd adl addr setting, always program if table exists to survive resume
	if (od_param->adl_table[1] != NULL) {
		addr_2nd = od_param->adl_table[1]->dma_addr;
		for (i = 0; i < 4; i++) {
			mtk_oddmr_write_mask(comp, addr_2nd >> 4, reg_0120_OD_1ST_BKA336 + i * 8,
				REG_FLD_MASK(REG_OD_BASE_ADDR), handle);
			mtk_oddmr_write_mask(comp, addr_2nd >> 20, reg_0124_OD_1ST_BKA336 + i * 8,
				REG_FLD_MASK(REG_OD_BASE_ADDR), handle);
		}
	}

	//adl index enable: for adl addr auto-jump
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_ADL_HW_TBL_IDX_EN);
	SET_VAL_MASK(value, mask, 1, REG_2ND_ADL_HW_TBL_IDX_EN);
	mtk_oddmr_write_mask(comp, value, reg_00D0_OD_3RD_BKA338, mask, handle);

	//adl mode setting
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_ADL_SRC_SEL);
	mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, mask, handle);
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_AUTO_TABLE_MODE);
	SET_VAL_MASK(value, mask, od_param->adl_basic_info.adl_offset, REG_OD_AUTO_TABLE_DEPTH);
	mtk_oddmr_write_mask(comp, value, reg_011C_OD_2ND_BKA337, mask, handle);
	mtk_oddmr_write(comp, od_param->adl_basic_info.adl_offset,
		reg_00DC_OD_3RD_BKA338, handle); //reg_adl_unit_size

	// 2nd OD on/off
	value = 0; mask = 0;
	if (od_2nd)
		SET_VAL_MASK(value, mask, 0, REG_OD_2ND_TABLE_BYPASS_EN);
	else
		SET_VAL_MASK(value, mask, 1, REG_OD_2ND_TABLE_BYPASS_EN);
	mtk_oddmr_write_mask(comp, value, MT6995_DISP_ODDMR_OD_SRAM_CTRL_13, mask, handle);

	//fps setting
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 1, REG_SW_FPS_EN);
	mtk_oddmr_write_mask(comp, value, reg_0000_OD_3RD_BKA338, mask, handle);

	//dbv setting
	value = od_param->adl_basic_info.dbv_nodes.count << 8; //adl_unit_count, index_h=0, index_l=0
	mtk_oddmr_write(comp, value, reg_00D4_OD_3RD_BKA338, handle);

	//trig_sel (& sw_trig=0, core2usr_en=0, 2nd_sram_length=0x121)
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 0, REG_UDMA_ADL_TRIG_SEL); // sof trig mode
	mtk_oddmr_write_mask(comp, value, reg_00E0_OD_1ST_BKA336, mask, handle);
	// mtk_oddmr_write(comp, 0x8121, reg_00E0_OD_1ST_BKA336, handle);

	//irq_mask for adl
	// mtk_oddmr_write(comp, 1 << 4, DISP_ODDMR_IRQ_CTR_1, handle);
	//TODO: irq_status_clr for adl
}

static void mtk_oddmr_od_adl_init_dual(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	ODDMRAPI_LOG("+\n");
	mtk_oddmr_od_adl_init(comp, handle);
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

		mtk_oddmr_od_adl_init(comp1, handle);
	}
}

/* ADL config */
static void mtk_oddmr_od_adl_cfg(struct mtk_ddp_comp *comp, uint32_t od_2nd,
	uint32_t sw_fps, bool *fps_blend, uint32_t index_l, uint32_t index_h, uint32_t *alpha,
	struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_disp_od_primary *od_primary = &oddmr_data->primary_data->od_primary;
	struct mtk_oddmr_od_param *od_param = &od_primary->od_param;
	struct mtk_oddmr_od_basic_param2 *basic_param2 = &od_param->od_basic_info.basic_param2;
	uint32_t mask, value;

	ODDMRAPI_LOG("+\n");
	// 2nd OD on/off changed dynamically
	value = 0; mask = 0;
	if (od_2nd)
		SET_VAL_MASK(value, mask, 0, REG_OD_2ND_TABLE_BYPASS_EN);
	else
		SET_VAL_MASK(value, mask, 1, REG_OD_2ND_TABLE_BYPASS_EN);
	mtk_oddmr_write_mask(comp, value, MT6995_DISP_ODDMR_OD_SRAM_CTRL_13, mask, handle);

	//sw_fps (& rfps_0=0)
	mtk_oddmr_write(comp, sw_fps, reg_000C_OD_3RD_BKA338, handle);
	//1st od fps blending: inter_sram_en (& others=0)
	mtk_oddmr_write(comp, fps_blend[0] << 15, reg_0100_OD_2ND_BKA337, handle);
	//2nd od fps blending: 2nd_inter_sram_en (& others=0)
	mtk_oddmr_write(comp, fps_blend[1] << 15, reg_0124_OD_2ND_BKA337, handle);

	//dbv node: adl_unit_count, index_h, index_l
	value = (od_param->adl_basic_info.dbv_nodes.count << 8) | (index_h << 4) | index_l;
	mtk_oddmr_write(comp, value, reg_00D4_OD_3RD_BKA338, handle);
	//dbv alpha: 2nd_adl_unit_alpha, adl_unit_alpha
	value = (alpha[1] << 8) | alpha[0];
	mtk_oddmr_write(comp, value, reg_00D8_OD_3RD_BKA338, handle);

	//1st od adl on: table_load_en (& addr_sw_en=0)
	mtk_oddmr_write(comp, od_primary->adl_1st_en, reg_007C_OD_1ST_BKA336, handle);
	//2ns od adl on: 2nd_table_load_en
	if (od_primary->adl_2nd_en)
		mtk_oddmr_write(comp, od_primary->adl_2nd_en, reg_0140_OD_1ST_BKA336, handle);
}

static void mtk_oddmr_od_adl_cfg_dual(struct mtk_ddp_comp *comp, uint32_t od_2nd,
	uint32_t sw_fps, bool *fps_blend, uint32_t index_l, uint32_t index_h, uint32_t *alpha,
	struct cmdq_pkt *handle)
{
	ODDMRFLOW_LOG("+\n");
	mtk_oddmr_od_adl_cfg(comp, od_2nd, sw_fps, fps_blend, index_l, index_h, alpha, handle);
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

		mtk_oddmr_od_adl_cfg(comp1, od_2nd, sw_fps, fps_blend, index_l, index_h, alpha, handle);
	}
}

/* ADL disable */
static void mtk_oddmr_od_adl_disable_daul(struct mtk_ddp_comp *comp,
	uint8_t adl_1st_en, uint8_t adl_2nd_en, struct cmdq_pkt *handle)
{
	ODDMRAPI_LOG("+\n");
	if (adl_1st_en != 0)
		mtk_oddmr_write(comp, 0, reg_007C_OD_1ST_BKA336, handle);
	if (adl_2nd_en != 0)
		mtk_oddmr_write(comp, 0, reg_0140_OD_1ST_BKA336, handle);

	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

		if (adl_1st_en != 0)
			mtk_oddmr_write(comp1, 0, reg_007C_OD_1ST_BKA336, handle);
		if (adl_2nd_en != 0)
			mtk_oddmr_write(comp1, 0, reg_0140_OD_1ST_BKA336, handle);
	}
}

/* Check if need ADL: od isenabled or table needs updated */
void mtk_oddmr_od_adl_req(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_timing *current_timing;
	struct mtk_disp_od_primary *od_primary = &oddmr_data->primary_data->od_primary;
	struct mtk_oddmr_od_param *od_param = &od_primary->od_param;
	bool od_en, adl_req, adl_force_req;
	uint32_t od_2nd;

	ODDMRAPI_LOG("+\n");
	mutex_lock(&od_primary->od_load_param_lock);
	od_en = oddmr_data->od_data.od_enable && !comp->mtk_crtc->sec_on;
	od_2nd = od_param->od_basic_info.basic_param2.od_2nd;
	adl_req = od_primary->adl_req;
	adl_force_req = od_primary->adl_force_req;
	ODDMRAPI_LOG("od_en %d, od_2nd %d, adl_req %d, adl_force_req %d\n",
		od_en, od_2nd, adl_req, adl_force_req);
	mutex_unlock(&od_primary->od_load_param_lock);

	if (!od_en || (!adl_req && !adl_force_req)) {// od not enabled, or no adl request
		od_primary->adl_en = false;
		ODDMRAPI_LOG("adl_en %u: od not enabled or no adl request -\n", od_primary->adl_en);
		return;
	}

	//check if need adl
	if (oddmr_data->primary_data->od_primary.od_fps_mode == 1)
		current_timing = &oddmr_data->primary_data->od_primary.od_content_timing; //content fps
	else
		current_timing = &oddmr_data->primary_data->current_timing; //disp mode fps
	ODDMRAPI_LOG("(fps, bl): new (%d, %d), old (%d, %d)\n",
			current_timing->vrefresh, current_timing->bl_level,
			oddmr_data->od_data.od_cur_vrefresh, oddmr_data->od_data.od_cur_bl_level);
	if (!adl_force_req //no request from od_config
		&& oddmr_data->od_data.od_cur_vrefresh == current_timing->vrefresh
		&& oddmr_data->od_data.od_cur_bl_level == current_timing->bl_level) {
		od_primary->adl_en = false;
		ODDMRAPI_LOG("adl_en %u: fps/bl unchange and not resume -\n", od_primary->adl_en);
		return;
	}
	od_primary->adl_en = true;
	ODDMRAPI_LOG("adl_en %u -\n", od_primary->adl_en);
}

static void mtk_oddmr_od_adl_idx(struct mtk_disp_od_primary *od_primary,
	uint32_t od_2nd, uint32_t sw_fps, struct mtk_disp_od_dbv_param dbv_param)
{
	struct mtk_oddmr_od_node fps_nodes = od_primary->od_param.adl_basic_info.fps_nodes;
	uint32_t dbv_nodes_count = od_primary->od_param.adl_basic_info.dbv_nodes.count;
	int idx, adl_idx[4];

	ODDMRAPI_LOG("+ alpha %d\n", dbv_param.alpha);
	for (idx = 0; idx < 4; idx ++)
		adl_idx[idx] = -1;
	if (dbv_param.alpha == 0) {
		if (fps_nodes.count > 1) {
			//fps < node 0:             l=0,   h=0,
			//fps >= node N-1:          l=N-1, h=N-1
			//node n <= fps < node n+1: l=n,   h=n+1
			if (sw_fps < fps_nodes.node[0]) {
				adl_idx[0] = 0;
				adl_idx[1] = 0;
			} else if (sw_fps >= fps_nodes.node[fps_nodes.count - 1]) {
				adl_idx[0] = fps_nodes.count - 1;
				adl_idx[1] = fps_nodes.count - 1;
			} else {
				for (idx = 0; idx < fps_nodes.count - 1; idx++) {
					if (sw_fps < fps_nodes.node[idx + 1]) {
						adl_idx[0] = idx;
						adl_idx[1] = idx + 1;
						break;
					}
				}
			}
		} else {
			adl_idx[0] = 0;
			adl_idx[1] = 0;
		}
		if (od_2nd) {
			adl_idx[2] = adl_idx[0];
			adl_idx[3] = adl_idx[1];
		}
	}
	ODDMRFLOW_LOG("fps node: %d, %d, %d, %d\n",
		adl_idx[0], adl_idx[1], adl_idx[2], adl_idx[3]);

	mutex_lock(&od_primary->od_load_param_lock);
	for (idx = 0; idx < 4; idx ++) {
		if (adl_idx[idx] >= 0)
			adl_idx[idx] = adl_idx[idx] * dbv_nodes_count + dbv_param.index_l;
		od_primary->adl_idx[idx] = adl_idx[idx];
	}
	mutex_unlock(&od_primary->od_load_param_lock);
	ODDMRFLOW_LOG("adl idx: %d, %d, %d, %d\n",
		adl_idx[0], adl_idx[1], adl_idx[2], adl_idx[3]);
}

/* Config and trigger ADL */
void mtk_oddmr_od_adl_trig(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle)
{
	struct mtk_ddp_comp *comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ODDMR, 0);
	struct mtk_disp_oddmr *oddmr_data;
	struct mtk_oddmr_timing *current_timing;
	struct mtk_disp_od_primary *od_primary;
	struct mtk_oddmr_od_param *od_param;
	struct mtk_oddmr_od_basic_param2 *basic_param2;
	struct mtk_oddmr_od_node fps_nodes;
	struct mtk_oddmr_od_alpha dbv_alphas;
	uint32_t *multiframe_cnt;
	bool adl[8] = {1, 1, 1, 1, 1, 1, 1, 1};
	bool fps_blend[2];
	bool od_en, adl_req, adl_force_req, sram_check;
	uint32_t sw_fps, index_l, index_h, od_2nd, od_2nd_last;
	int adl_idx_0 = -1;
	uint32_t alpha[2];
	struct mtk_disp_od_dbv_param dbv_param;

	if (!comp)
		return;
	oddmr_data = comp_to_oddmr(comp);
	ODDMRAPI_LOG("+\n");
	if (oddmr_data->data->od_version < MTK_OD_V4)
		return;
	if (!oddmr_data->primary_data->od_support)
		return;
	if (oddmr_data->is_right_pipe)
		return;
	if (oddmr_data->primary_data->od_state < ODDMR_INIT_DONE)
		return;

	od_primary = &oddmr_data->primary_data->od_primary;
	od_param = &od_primary->od_param;
	basic_param2 = &od_param->od_basic_info.basic_param2;
	fps_nodes = od_param->adl_basic_info.fps_nodes;
	dbv_alphas = od_param->adl_basic_info.dbv_alphas;
	multiframe_cnt = od_param->adl_basic_info.multiframe_cnt;

	ODDMRAPI_LOG("adl_en %u +\n", od_primary->adl_en);
	mutex_lock(&od_primary->od_load_param_lock);
	od_en = oddmr_data->od_data.od_enable && !comp->mtk_crtc->sec_on;
	od_2nd = od_param->od_basic_info.basic_param2.od_2nd;
	od_2nd_last = od_primary->od_2nd_last;
	adl_req = od_primary->adl_req;
	adl_force_req = od_primary->adl_force_req;
	ODDMRAPI_LOG("od_en %d, od_2nd %d, adl_req %d, adl_force_req %d\n",
		od_en, od_2nd, adl_req, adl_force_req);
	od_primary->adl_req = false;
	od_primary->adl_force_req = false;
	sram_check = oddmr_data->od_data.od_sram_check;
	if (sram_check)
		adl_idx_0 = od_primary->adl_idx[0];
	mutex_unlock(&od_primary->od_load_param_lock);

	if (!od_primary->adl_en ||
		(sram_check && atomic_read(&od_primary->adl_lock))) {
		//sof trig mode disable adl
		mtk_oddmr_od_adl_disable_daul(comp,
			od_primary->adl_1st_en, od_primary->adl_2nd_en, handle);
		od_primary->adl_1st_en = 0;
		od_primary->adl_2nd_en = 0;
		od_primary->adl_en = false;
		ODDMRAPI_LOG("od adl disabled -\n");

		if (sram_check && od_en
			&& (oddmr_data->od_data.od_enable_req && !oddmr_data->pq_od_bypass)
			&& adl_idx_0 >= 0 && !atomic_read(&od_primary->adl_lock)) {
			atomic_set(&od_primary->adl_lock, 1);
			oddmr_data->primary_data->update_table_work.data = (void *)comp;
			queue_work(oddmr_data->primary_data->oddmr_wq,
				&oddmr_data->primary_data->update_table_work.task);
		}
		return;
	}

	//use disp mode fps or content fps
	if (oddmr_data->primary_data->od_primary.od_fps_mode == 1)
		current_timing = &oddmr_data->primary_data->od_primary.od_content_timing; //content fps
	else
		current_timing = &oddmr_data->primary_data->current_timing; //disp mode fps
	ODDMRAPI_LOG("(fps, bl): new (%d, %d), old (%d, %d)\n",
			current_timing->vrefresh, current_timing->bl_level,
			oddmr_data->od_data.od_cur_vrefresh, oddmr_data->od_data.od_cur_bl_level);

	//fps: sw_fsp, fps blending
	sw_fps = current_timing->vrefresh / basic_param2->fps_div;
	if (fps_nodes.count == 1) {//close 1st/2nd sram[1], and close fps blending
		adl[2] = 0;
		adl[3] = 0;
		adl[6] = 0;
		adl[7] = 0;
		fps_blend[0] = 0;
		fps_blend[1] = 0;
	} else {
		fps_blend[0] = 1;
		if (od_2nd)
			fps_blend[1] = 1;
		else
			fps_blend[1] = 0;
	}
	ODDMRFLOW_LOG("sw_fps: %d (div %d, %d nodes), fps_blend 1st/2nd: %d / %d\n",
		sw_fps, basic_param2->fps_div, fps_nodes.count, fps_blend[0], fps_blend[1]);

	//dbv setting: index_l, index_h, adl_unit_alpha, 2nd_adl_unit_alpha
	dbv_param = mtk_oddmr_od_dbv_lookup(comp, current_timing->bl_level);
	index_l = dbv_param.index_l;
	index_h = dbv_param.index_h;
	alpha[0] = dbv_param.alpha;
	if (od_2nd)
		alpha[1] = dbv_param.alpha;
	else
		alpha[1] = 0;
	ODDMRFLOW_LOG("dbv index_l/h: %d / %d, alpha 1st/2nd: %d / %d (%d nodes)\n",
		index_l, index_h, alpha[0], alpha[1], dbv_alphas.count);

	if (!od_2nd) {//close 2nd OD
		adl[4] = 0;
		adl[5] = 0;
		adl[6] = 0;
		adl[7] = 0;
	}
	//adl enable setting
	od_primary->adl_1st_en = (adl[3] << 3) | (adl[2] << 2) | (adl[1] << 1) | adl[0];
	od_primary->adl_2nd_en = (adl[7] << 3) | (adl[6] << 2) | (adl[5] << 1) | adl[4];
	ODDMRFLOW_LOG("adl_1st_en 0x%x (%d%d%d%d), adl_2nd_en 0x%x (%d%d%d%d)\n",
		od_primary->adl_1st_en, adl[3], adl[2], adl[1], adl[0],
		od_primary->adl_2nd_en, adl[7], adl[6], adl[5], adl[4]);
	mtk_oddmr_od_adl_cfg_dual(comp, od_2nd, sw_fps, fps_blend, index_l, index_h, alpha, handle);

	//record table idx for later read-back sram check (and on dbv node)
	if (sram_check && current_timing->bl_level != 0)
		mtk_oddmr_od_adl_idx(od_primary, od_2nd, sw_fps, dbv_param);
	//record od_2nd, sw_fps, dbv_param of the last adl for tuning
	od_primary->od_tuning_param.od_2nd = od_2nd;
	od_primary->od_tuning_param.sw_fps = sw_fps;
	od_primary->od_tuning_param.dbv_param = dbv_param;

	//od retrigger setting: adl_force_req (disable->enable, resume, od_2nd change) or bl change
	if (adl_force_req
		|| oddmr_data->od_data.od_cur_bl_level != current_timing->bl_level)
		mtk_oddmr_od_retrig_enable(comp, od_en, od_2nd, index_l, index_h);

	//cur_pu_cnt set when od_2nd changing or bl changing
	if (od_2nd_last != od_2nd
		|| oddmr_data->od_data.od_cur_bl_level != current_timing->bl_level) {
		if (od_2nd) {//max of multiframe_cnt of two dbv node
			od_primary->cur_pu_cnt = (multiframe_cnt[index_l] > multiframe_cnt[index_h]) ?
					multiframe_cnt[index_l]: multiframe_cnt[index_h];
			ODDMRFLOW_LOG("od_2nd %d, multiframe_cnt_l/h: %d / %d, cur_pu_cnt %d\n",
				od_2nd, multiframe_cnt[index_l], multiframe_cnt[index_h], od_primary->cur_pu_cnt);
			//For od_2nd=1, if bl change, treated as 1st frame (no effect + full frame)
			od_primary->is_1st_frame = true;
		} else {
			od_primary->cur_pu_cnt = 1;
			ODDMRFLOW_LOG("od_2nd %d, cur_pu_cnt %d\n",
				od_2nd, od_primary->cur_pu_cnt);
		}
	}
	//If od_2nd changing, treated as 1st frame (no effect + full frame)
	if (od_2nd_last != od_2nd) {
		od_primary->od_2nd_last = od_2nd;
		od_primary->is_1st_frame = true;
	}
	oddmr_data->od_data.od_cur_vrefresh = current_timing->vrefresh;
	oddmr_data->od_data.od_cur_bl_level = current_timing->bl_level;
	od_primary->adl_en = false;
}

static void mtk_oddmr_set_fps_alphas(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *pkg, struct mtk_oddmr_pq_param *pq)
{
	struct mtk_oddmr_pq_pair *param;
	uint32_t cnt;
	int i;

	ODDMRAPI_LOG("+\n");
	param = pq->param;
	cnt = pq->counts;
	if (0 == cnt || NULL == param) {
		ODDMRFLOW_LOG("pq is NULL\n");
	} else {
		for (i = 0; i < cnt; i++) {
			if (param[i].addr < reg_0100_OD_3RD_BKA338 || param[i].addr > reg_01FC_OD_3RD_BKA338)
				continue;
			// ODDMRLOW_LOG("i %d, 0x%x 0x%x\n", i, param[i].addr, param[i].value);
			mtk_oddmr_write(comp, param[i].value, param[i].addr, pkg);
		}
	}
}

/*
 * Copy tuning buffer od_param: basic_pq, fps_alphas, dbv_nodes, 4 adl srams.
 * Update hw fps_alphas.
 * Update hw remap params.
 * Set adl_force_req, updated adl later in mtk_oddmr_od_adl_trig.
 * Set as 1st frame.
 */
static int mtk_oddmr_od_adl_tuning_cpy(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_disp_od_primary *od_primary = &oddmr_data->primary_data->od_primary;
	struct mtk_oddmr_od_param *od_param = &od_primary->od_param;
	struct mtk_oddmr_od_basic_info *od_basic_info = &od_param->od_basic_info;
	struct mtk_oddmr_od_adl_basic_info *adl_basic_info = &od_param->adl_basic_info;
	struct mtk_oddmr_od_tuning_param *tuning_param = &od_primary->od_tuning_param;
	uint32_t *p32 = NULL;
	uint8_t *p8 = NULL, *p_adl = NULL;
	uint32_t pq_cnt = od_basic_info->basic_pq.counts;
	uint32_t fps_alpha_cnt = adl_basic_info->fps_alphas.count;
	uint32_t dbv_alpha_cnt = adl_basic_info->dbv_alphas.count;
	ktime_t time_diff;

	ODDMRAPI_LOG("+\n");
	time_diff = ktime_get();
	mutex_lock(&od_primary->od_tuning_lock);
	if (tuning_param->buf == NULL) {
		mutex_unlock(&od_primary->od_tuning_lock);
		PCPR_ERR("%s tuning buf not allocated\n", __func__);
		return -ENOMEM;
	}
	ODDMRFLOW_LOG("start_pq %d, len_pq %d(u32)\n",
		tuning_param->start_pq, tuning_param->len_pq);
	ODDMRFLOW_LOG("start_fps_alpha %d, start_dbv_alpha %d (u32)\n",
		tuning_param->start_fps_alpha, tuning_param->start_dbv_alpha);
	ODDMRFLOW_LOG("start_adlr %d, start_adlw %d (u32)\n",
		tuning_param->start_adlr, tuning_param->start_adlw);
	ODDMRFLOW_LOG("od_2nd %d, sw_fps %d, dbv_param %d %d %d\n",
		tuning_param->od_2nd, tuning_param->sw_fps, tuning_param->dbv_param.index_l,
		tuning_param->dbv_param.index_h, tuning_param->dbv_param.alpha);

	/* basic_pq: counts then param array */
	p32 = tuning_param->buf + tuning_param->start_pq;
	if (pq_cnt && od_basic_info->basic_pq.param)
		memcpy(od_basic_info->basic_pq.param, p32, pq_cnt * sizeof(struct mtk_oddmr_pq_pair));

	/* adl_basic_info: fps_alphas */
	p32 = tuning_param->buf + tuning_param->start_fps_alpha;
	if (adl_basic_info->fps_alphas.node)
		memcpy(adl_basic_info->fps_alphas.node, p32, fps_alpha_cnt * sizeof(uint32_t));
	p32 += fps_alpha_cnt;
	if (adl_basic_info->fps_alphas.value)
		memcpy(adl_basic_info->fps_alphas.value, p32, fps_alpha_cnt * sizeof(uint32_t));

	/* adl_basic_info: dbv_alphas */
	p32 = tuning_param->buf + tuning_param->start_dbv_alpha;
	if (adl_basic_info->dbv_alphas.node)
		memcpy(adl_basic_info->dbv_alphas.node, p32, dbv_alpha_cnt * sizeof(uint32_t));
	p32 += dbv_alpha_cnt;
	if (adl_basic_info->dbv_alphas.value)
		memcpy(adl_basic_info->dbv_alphas.value, p32, dbv_alpha_cnt * sizeof(uint32_t));

	/* adl tables */
	mtk_oddmr_od_adl_idx(od_primary, tuning_param->od_2nd,
		tuning_param->sw_fps, tuning_param->dbv_param);
	p8 = (uint8_t *)(tuning_param->buf + tuning_param->start_adlw); //1st OD
	if (od_primary->adl_idx[0] >= 0) {
		p_adl = (uint8_t *)od_param->adl_table[0]->kvaddr;
		p_adl += od_primary->adl_idx[0] * 289 * 16;
		memcpy(p_adl, p8, 289 * 16);
	}
	p8 += 289 * 16;
	if (od_primary->adl_idx[1] >= 0) {
		p_adl = (uint8_t *)od_param->adl_table[0]->kvaddr;
		p_adl += od_primary->adl_idx[1] * 289 * 16;
		memcpy(p_adl,  p8, 289 * 16);
	}
	p8 += 289 * 16; //2nd OD
	if (od_primary->adl_idx[2] >= 0) {
		p_adl = (uint8_t *)od_param->adl_table[1]->kvaddr;
		p_adl += od_primary->adl_idx[2] * 289 * 16;
		memcpy(p_adl,  p8, 289 * 16);
	}
	p8 += 289 * 16;
	if (od_primary->adl_idx[3] >= 0) {
		p_adl = (uint8_t *)od_param->adl_table[1]->kvaddr;
		p_adl += od_primary->adl_idx[3] * 289 * 16;
		memcpy(p_adl,  p8, 289 * 16);
	}
	mutex_unlock(&od_primary->od_tuning_lock);

	/* Update hw fps_alpha_table */
	mtk_oddmr_set_fps_alphas(comp, handle, &od_param->od_basic_info.basic_pq);

	/* Update hw remap params */
	mtk_oddmr_od_remap(comp, oddmr_data->primary_data->current_timing.bl_level,
			BL_CHG);//because dbv_alphas may be changed

	od_primary->adl_force_req = true;
	mtk_oddmr_od_adl_req(comp);
	od_primary->is_1st_frame = true;
	time_diff = div_u64(ktime_get() - time_diff, 1000); //us
	ODDMRAPI_LOG("- %lld us\n", time_diff);
	return 0;
}

void mtk_oddmr_od_pre_cfg(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle)
{
	struct mtk_ddp_comp *comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ODDMR, 0);
	struct mtk_disp_oddmr *oddmr_data;
	struct mtk_disp_od_primary *od_primary;
	struct drm_crtc *crtc = NULL;
	struct mtk_crtc_state *crtc_state = NULL;
	struct mtk_drm_private *priv = NULL;
	unsigned int prop_lye_idx = 0;
	bool sec_on, od_en;

	if (!comp)
		return;
	oddmr_data = comp_to_oddmr(comp);
	ODDMRAPI_LOG("+\n");
	if (!oddmr_data->primary_data->od_support)
		return;
	if (oddmr_data->is_right_pipe)
		return;
	if (oddmr_data->primary_data->od_state < ODDMR_INIT_DONE)
		return;

	od_primary = &oddmr_data->primary_data->od_primary;
	/* od enable/disable decision: od_enable_req --> od_enable */
	mutex_lock(&od_primary->od_enable_req_lock);
	if (atomic_read(&od_primary->od_hrt_done) == 1) {
		crtc = &mtk_crtc->base;
		crtc_state = to_mtk_crtc_state(crtc->state);
		prop_lye_idx = crtc_state->prop_val[CRTC_PROP_LYE_IDX];
		DDPINFO("%s, hrt_idx %d prop_lye_idx %d od_enable_req %d pq_od_bypass %d mode_req %d\n",
			__func__, oddmr_data->od_data.hrt_idx, prop_lye_idx,
			oddmr_data->od_data.od_enable_req, oddmr_data->pq_od_bypass,
			od_primary->scaling_mode_req);
		if (prop_lye_idx >= oddmr_data->od_data.hrt_idx) {
			if (oddmr_data->data->is_od_support_mode_chg &&
				(od_primary->scaling_mode_cur != od_primary->scaling_mode_req)) {
				od_primary->scaling_mode_cur = od_primary->scaling_mode_req;
				od_primary->scaling_mode_chg = true;
			}
			oddmr_data->od_data.od_enable =
				oddmr_data->od_data.od_enable_req && !oddmr_data->pq_od_bypass;
			if (od_primary->scaling_mode_chg && oddmr_data->od_data.od_enable > 0)
				oddmr_data->od_data.od_enable_last = 0; //treated as 1st frame when mode change
			if (comp->mtk_crtc->is_dual_pipe) {
				struct mtk_ddp_comp *comp1 = oddmr_data->companion;
				struct mtk_disp_oddmr *oddmr1_data = comp_to_oddmr(comp1);

				oddmr1_data->od_data.od_enable =
					oddmr1_data->od_data.od_enable_req && !oddmr_data->pq_od_bypass;
				if (oddmr1_data->primary_data->od_primary.scaling_mode_chg &&
						oddmr1_data->od_data.od_enable > 0)
					oddmr1_data->od_data.od_enable_last = 0; //treated as 1st frame when mode change
			}
			atomic_set(&od_primary->od_hrt_done, 0);
			if (atomic_read(&od_primary->od_deinit) == 1)
				wake_up_interruptible(&od_primary->od_deinit_wq);
		}
	}
	mutex_unlock(&od_primary->od_enable_req_lock);

	/* restore some config here for ADL */
	priv = comp->mtk_crtc->base.dev->dev_private;
	if((priv->sw_ver == A0_CHIP) && (priv->data->mmsys_id == MMSYS_MT6995)) {
		mtk_oddmr_top_prepare(comp, handle);
		mtk_oddmr_top_config(comp, NULL, handle);
		mtk_oddmr_od_restore_pre_cfg_mt6995(comp, handle);
		if (comp->mtk_crtc->is_dual_pipe) {
			struct mtk_ddp_comp *comp1 = oddmr_data->companion;

			mtk_oddmr_top_prepare(comp1, handle);
			mtk_oddmr_top_config(comp1, NULL, handle);
			mtk_oddmr_od_restore_pre_cfg_mt6995(comp1, handle);
		}
	}

	if (oddmr_data->data->od_version < MTK_OD_V4)
		return;
	mutex_lock(&od_primary->od_load_param_lock);
	od_primary->od_param.od_basic_info.basic_param2.od_2nd
		= od_primary->od_2nd_req;//only update od_2nd here to avoid racing
	mutex_unlock(&od_primary->od_load_param_lock);

	//apply tuning change
	if (atomic_read(&od_primary->od_tuning_apply) == 1) {
		atomic_set(&od_primary->od_tuning_apply, 0);
		mtk_oddmr_od_adl_tuning_cpy(comp, handle);
	}

	sec_on = comp->mtk_crtc->sec_on;
	mtk_oddmr_od_sec_bypass(comp, sec_on, handle);
}

void mtk_oddmr_od_retrig_cfg(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle)
{
	struct mtk_ddp_comp *comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ODDMR, 0);
	struct mtk_disp_oddmr *oddmr_data;
	struct mtk_disp_od_primary *od_primary;
	struct mtk_oddmr_od_param *od_param;
	struct mtk_oddmr_od_basic_param2 *basic_param2;

	if (!handle) {
		DDPINFO("%s, handle is NULL\n", __func__);
		return;
	}
	if (!comp)
		return;
	oddmr_data = comp_to_oddmr(comp);
	if (oddmr_data->data->od_version < MTK_OD_V4)
		return;
	ODDMRAPI_LOG("+\n");
	if (!oddmr_data->primary_data->od_support)
		return;
	if (oddmr_data->is_right_pipe)
		return;
	od_primary = &oddmr_data->primary_data->od_primary;
	od_param = &oddmr_data->primary_data->od_primary.od_param;
	basic_param2 = &od_param->od_basic_info.basic_param2;
	ODDMRFLOW_LOG("od_enable %d, sec_on %d, od_2nd %d, retrig_num %d, prev_frame %d\n",
		oddmr_data->od_data.od_enable, comp->mtk_crtc->sec_on,
		basic_param2->od_2nd, od_primary->retrig_num, od_primary->prev_frame);
	if (!(oddmr_data->od_data.od_enable && !comp->mtk_crtc->sec_on)) // od not enabled
		return;
	if (!(basic_param2->od_2nd && od_primary->retrig_num == 1)) //not multiframe OD + retrig 1 frame
		return;
	if (od_primary->prev_frame == 1) //prev fram is retrig
		return;
	mtk_oddmr_write(comp, 0x200, MT6991_DISP_ODDMR_OD_SW_RESET, handle);
	mtk_oddmr_write(comp, 0, MT6991_DISP_ODDMR_OD_SW_RESET, handle);
	ODDMRFLOW_LOG("no od effect\n");
	oddmr_data->primary_data->od_primary.prev_frame = 1;//retrig frame
}

int mtk_cal_oddmr_od_valid_partial_roi(struct mtk_ddp_comp *comp,
				struct mtk_rect *partial_roi)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	bool od_en, od_en_last;
	unsigned int y1, y2, y2_last, y2_cur, roi_y_cur, roi_height_cur, scale_v, y_diff;
	uint32_t max_pu_cnt, cur_pu_cnt, scaling_mode, vscaling;
	int i;
	unsigned int full_height = mtk_crtc_get_height_by_comp(__func__,
				&comp->mtk_crtc->base, comp, true);

	if (oddmr_data->primary_data->od_support &&
		(oddmr_data->primary_data->od_state >= ODDMR_INIT_DONE ||
		oddmr_data->od_data.od_sram_reading) &&
		oddmr_data->data->od_version >= MTK_OD_V2) {
		od_en = oddmr_data->od_data.od_enable && !comp->mtk_crtc->sec_on;
		od_en_last = oddmr_data->od_data.od_enable_last;
		roi_y_cur = partial_roi->y;
		roi_height_cur = partial_roi->height;
		/* When OD on, 1st frame needs full frame */
		if ((!od_en_last && od_en) || oddmr_data->od_data.od_sram_reading
			|| oddmr_data->primary_data->od_primary.is_1st_frame) {
			//update current roi y, height
			partial_roi->y = 0;
			partial_roi->height = full_height;
			ODDMRLOW_LOG("line: %d, OD en_last %d en %d, change roi to full (%d, %d)\n",
				__LINE__, od_en_last, od_en, partial_roi->y, partial_roi->height);
			ODDMRLOW_LOG("line: %d end partial_y:%d partial_height:%d\n",
				__LINE__, partial_roi->y, partial_roi->height);
			//record original roi y, height for next frame
			if (oddmr_data->data->od_version >= MTK_OD_V4) {
				max_pu_cnt = oddmr_data->primary_data->od_primary.max_pu_cnt;
				memset(oddmr_data->od_data.roi_y_last, 0, max_pu_cnt * sizeof(unsigned int));
				memset(oddmr_data->od_data.roi_height_last, 0, max_pu_cnt * sizeof(unsigned int));
			}
			oddmr_data->od_data.roi_y_last[0] = roi_y_cur;
			oddmr_data->od_data.roi_height_last[0] = roi_height_cur;
			return 1;
		}
		/* 2nd and following frames */
		cur_pu_cnt = oddmr_data->primary_data->od_primary.cur_pu_cnt;
		if (od_en_last && od_en) {
			/* Multi-frame od: OD ROI = union of current and previous N origianl ROIs*/
			if (oddmr_data->data->od_version >= MTK_OD_V4 && cur_pu_cnt > 1) {
				//y1 = min(cur y, N last y)
				y1 = roi_y_cur;
				for (i = 0; i < cur_pu_cnt; i++)
					y1 = (y1 < oddmr_data->od_data.roi_y_last[i]) ?
						y1 : oddmr_data->od_data.roi_y_last[i];
				//y2 = max(cur y+height, N last y+height)
				y2 = roi_y_cur + roi_height_cur;
				for (i = 0; i < cur_pu_cnt; i++) {
					y2_last = oddmr_data->od_data.roi_y_last[i]
						+ oddmr_data->od_data.roi_height_last[i];
					y2 = (y2 > y2_last) ? y2 : y2_last;
				}
				for (i = 0; i < cur_pu_cnt; i++)
					ODDMRLOW_LOG("line: %d, last %dth original roi (%d, %d)\n",
						__LINE__, i, oddmr_data->od_data.roi_y_last[i],
						oddmr_data->od_data.roi_height_last[i]);
				//update current roi y, height
				partial_roi->y = y1;
				partial_roi->height = y2 - y1;
				ODDMRLOW_LOG("line: %d, OD en_last %d en %d, change roi to union (%d, %d)\n",
					__LINE__, od_en_last, od_en, partial_roi->y, partial_roi->height);
				max_pu_cnt = oddmr_data->primary_data->od_primary.max_pu_cnt;
				memmove(oddmr_data->od_data.roi_y_last + 1,
					oddmr_data->od_data.roi_y_last, (cur_pu_cnt - 1) * sizeof(uint32_t));
				memmove(oddmr_data->od_data.roi_height_last + 1,
					oddmr_data->od_data.roi_height_last, (cur_pu_cnt - 1) * sizeof(uint32_t));
			}
			/* Single-frame od: OD ROI = union of previous and current origianl ROI */
			if (oddmr_data->data->od_version < MTK_OD_V4
				|| (oddmr_data->data->od_version >= MTK_OD_V4 && cur_pu_cnt == 1)) {
				//y1 = min(cur y, last y)
				y1 = (roi_y_cur < oddmr_data->od_data.roi_y_last[0]) ?
					roi_y_cur : oddmr_data->od_data.roi_y_last[0];
				//y2 = max(cur y+height, last y+height)
				y2_last = oddmr_data->od_data.roi_y_last[0] + oddmr_data->od_data.roi_height_last[0];
				y2_cur = roi_y_cur + roi_height_cur;
				y2 = (y2_cur > y2_last) ? y2_cur : y2_last;
				ODDMRLOW_LOG("line: %d, last original roi (%d, %d)\n",
					__LINE__, oddmr_data->od_data.roi_y_last[0],
					oddmr_data->od_data.roi_height_last[0]);
				//update current roi y, height
				partial_roi->y = y1;
				partial_roi->height = y2 - y1;
				ODDMRLOW_LOG("line: %d, OD en_last %d en %d, change roi to union (%d, %d)\n",
					__LINE__, od_en_last, od_en, partial_roi->y, partial_roi->height);
			}
		}
		//record original roi y, height for next frame
		oddmr_data->od_data.roi_y_last[0] = roi_y_cur;
		oddmr_data->od_data.roi_height_last[0] = roi_height_cur;
	}
	return 0;
}

/* TC mode: request alignment to vscaling*slice_height */
int mtk_oddmr_od_tc_vscaling2(struct mtk_drm_crtc *mtk_crtc)
{
	struct mtk_ddp_comp *comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ODDMR, 0);
	struct mtk_disp_oddmr *oddmr_data;
	struct mtk_oddmr_od_param *od_param;
	int ret = 0;
	uint32_t scaling_mode, vscaling;
	bool od_en;

	if (!comp)
		return 0;
	oddmr_data = comp_to_oddmr(comp);
	od_param = &oddmr_data->primary_data->od_primary.od_param;

	ODDMRAPI_LOG("+\n");
	if (oddmr_data->primary_data->od_support
		&& oddmr_data->data->od_tc_support
		&& od_param->od_basic_info.basic_param.od_mode == OD_MODE_8
		&& oddmr_data->primary_data->od_state >= ODDMR_INIT_DONE) {
		od_en = oddmr_data->od_data.od_enable && !comp->mtk_crtc->sec_on;
		scaling_mode = oddmr_data->primary_data->od_primary.scaling_mode_cur;
		vscaling = (scaling_mode & BIT(1)) ? 2 : 1;
		if (od_en && vscaling == 2
			&& !oddmr_data->od_data.od_tc.slice_height_halved)
			ret = 1;
		ODDMRFLOW_LOG("ret %d (en %d, vscaling %d, half %d)\n",
			ret, od_en, vscaling, oddmr_data->od_data.od_tc.slice_height_halved);
	}
	return ret;
}

/* OD vsize and base address setting for PU */
int mtk_oddmr_od_set_partial_update(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *handle, unsigned int top_overhead_v,
		unsigned int bot_overhead_v, unsigned int full_height)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	dma_addr_t addr = 0;
	uint32_t hsk_1, merge_lines, vsize;

	ODDMRAPI_LOG("set_partial_update %d +\n", oddmr_data->set_partial_update);
	ODDMRAPI_LOG("roi_height %d, overhead_v T %d B %d, full_height %d\n",
		oddmr_data->roi_height, top_overhead_v, bot_overhead_v, full_height);
	merge_lines = oddmr_data->od_data.merge_lines;
	/* oddmr reg config */
	if (oddmr_data->set_partial_update == MTK_PARTIAL_UPDATE_SISO) {
		vsize = (oddmr_data->roi_height + top_overhead_v + bot_overhead_v) / merge_lines;
		//OD UDMA vsize
		mtk_oddmr_write(comp, vsize, MT6991_DISP_ODDMR_OD_UMDA_CTRL_3, handle);

		if (oddmr_data->data->od_version >= MTK_OD_V4) {//pu setting after mt6995
			mtk_oddmr_write(comp, oddmr_data->roi_y, reg_0150_OD_2ND_BKA337, handle);//pu_y_axis_0
			mtk_oddmr_write(comp, vsize, reg_0170_OD_2ND_BKA337, handle);//pu_vsize_0
			mtk_oddmr_write(comp, oddmr_data->roi_y, reg_0154_OD_2ND_BKA337, handle);//pu_y_axis_1
			mtk_oddmr_write(comp, vsize, reg_0174_OD_2ND_BKA337, handle);//pu_vsize_1
			if (od_param->od_basic_info.basic_param.od_mode == OD_MODE_8)
				mtk_oddmr_od_tc_for_pu(comp, handle, vsize, oddmr_data->roi_y);
		} else {
			//OD base address
			if (oddmr_data->od_data.channel != NULL) {
				if (oddmr_data->od_data.base_line_jump == 0)
					mtk_oddmr_od_get_dram_size(comp, oddmr_data->cfg.width, oddmr_data->cfg.height,
							oddmr_data->primary_data->od_primary.scaling_mode_cur,
							od_param->od_basic_info.basic_param.od_mode, 0, 1);
				ODDMRAPI_LOG("PU=1: base_line_jump %d, roi_y %d\n",
						oddmr_data->od_data.base_line_jump, oddmr_data->roi_y);
				addr = oddmr_data->od_data.channel->dma_addr;
				addr += (dma_addr_t)(oddmr_data->od_data.base_line_jump)
						* (dma_addr_t)(oddmr_data->roi_y);
				mtk_oddmr_write_mask(comp, addr >> 4, MT6991_DISP_ODDMR_OD_BASE_ADDR_LSB,
					REG_FLD_MASK(REG_OD_BASE_ADDR), handle);
				mtk_oddmr_write_mask(comp, addr >> 20, MT6991_DISP_ODDMR_OD_BASE_ADDR_MSB,
					REG_FLD_MASK(REG_OD_BASE_ADDR), handle);
			}
			//OD HSK vhsize
			hsk_1 = vsize;
			mtk_oddmr_write(comp, hsk_1, DISP_ODDMR_OD_HSK_1, handle);
			ODDMRAPI_LOG("PU=1: merge_lines %d, hsk_1 %d\n", merge_lines, hsk_1);
		}
	} else {
		//OD UDMA vsize
		vsize = full_height / merge_lines;
		mtk_oddmr_write(comp, vsize, MT6991_DISP_ODDMR_OD_UMDA_CTRL_3, handle);

		if (oddmr_data->data->od_version >= MTK_OD_V4) {//pu setting after mt6995
			mtk_oddmr_write(comp, 0, reg_0150_OD_2ND_BKA337, handle);//pu_y_axis_0
			mtk_oddmr_write(comp, vsize, reg_0170_OD_2ND_BKA337, handle);//pu_vsize_0
			mtk_oddmr_write(comp, 0, reg_0154_OD_2ND_BKA337, handle);//pu_y_axis_1
			mtk_oddmr_write(comp, vsize, reg_0174_OD_2ND_BKA337, handle);//pu_vsize_1
			if (od_param->od_basic_info.basic_param.od_mode == OD_MODE_8)
				mtk_oddmr_od_tc_for_pu(comp, handle, vsize, 0);
		} else {
			//OD base address
			if (oddmr_data->od_data.channel != NULL) {
				addr = oddmr_data->od_data.channel->dma_addr;
				mtk_oddmr_write_mask(comp, addr >> 4, MT6991_DISP_ODDMR_OD_BASE_ADDR_LSB,
					REG_FLD_MASK(REG_OD_BASE_ADDR), handle);
				mtk_oddmr_write_mask(comp, addr >> 20, MT6991_DISP_ODDMR_OD_BASE_ADDR_MSB,
					REG_FLD_MASK(REG_OD_BASE_ADDR), handle);
			}
			//OD HSK vsize
			hsk_1 = vsize;
			mtk_oddmr_write(comp, hsk_1, DISP_ODDMR_OD_HSK_1, handle);
			ODDMRAPI_LOG("PU=0: merge_lines %d, hsk_1 %d\n", merge_lines, hsk_1);
		}
	}
	oddmr_data->od_data.od_set_pu_done = 1;
	return 0;
}

/*
 * When od changes from disable to enable, od needs full frame.
 * OD vsize and base address setting for full height,
 * if mtk_oddmr_od_set_partial_update isn't called.
 */
static void mtk_oddmr_od_set_full_height(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	dma_addr_t addr = 0;
	uint32_t hsk_1, merge_lines, vsize;
	unsigned int full_height = mtk_crtc_get_height_by_comp(__func__,
		&comp->mtk_crtc->base, comp, true);

	merge_lines = oddmr_data->od_data.merge_lines;
	vsize = full_height / merge_lines;
	//OD UDMA vsize
	mtk_oddmr_write(comp, vsize,
		MT6991_DISP_ODDMR_OD_UMDA_CTRL_3, handle);
	if (oddmr_data->data->od_version >= MTK_OD_V4) {//pu setting after mt6995
		mtk_oddmr_write(comp, 0, reg_0150_OD_2ND_BKA337, handle);//pu_y_axis_0
		mtk_oddmr_write(comp, vsize, reg_0170_OD_2ND_BKA337, handle);//pu_vsize_0
		mtk_oddmr_write(comp, 0, reg_0154_OD_2ND_BKA337, handle);//pu_y_axis_1
		mtk_oddmr_write(comp, vsize, reg_0174_OD_2ND_BKA337, handle);//pu_vsize_1
		if (od_param->od_basic_info.basic_param.od_mode == OD_MODE_8)
			mtk_oddmr_od_tc_for_pu(comp, handle, vsize, 0);
		ODDMRAPI_LOG("full height %d\n", full_height);
		return;
	}
	//OD base address
	if (oddmr_data->od_data.channel != NULL) {
		addr = oddmr_data->od_data.channel->dma_addr;
		mtk_oddmr_write_mask(comp, addr >> 4, MT6991_DISP_ODDMR_OD_BASE_ADDR_LSB,
			REG_FLD_MASK(REG_OD_BASE_ADDR), handle);
		mtk_oddmr_write_mask(comp, addr >> 20, MT6991_DISP_ODDMR_OD_BASE_ADDR_MSB,
			REG_FLD_MASK(REG_OD_BASE_ADDR), handle);
	}
	//OD HSK vsize
	hsk_1 = vsize;
	mtk_oddmr_write(comp, hsk_1, DISP_ODDMR_OD_HSK_1, handle);
	ODDMRAPI_LOG("full height %d, merge_lines %d, hsk_1 %d\n", full_height, merge_lines, hsk_1);
}

static void mtk_oddmr_od_bypass(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRLOW_LOG("+\n");
	mtk_oddmr_write(comp, 1,
			DISP_ODDMR_TOP_OD_BYASS, handle);
	if (oddmr_data->data->od_version < MTK_OD_V2)
		mtk_oddmr_write(comp, 0x200, DISP_ODDMR_OD_SW_RESET, handle);
}

static void mtk_oddmr_od_stash_enable(struct mtk_ddp_comp *comp, uint32_t stash_en,
	struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_ddp_comp *output_comp = NULL;
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	unsigned int dsi_line_time = 0;
	unsigned int stash_lead_time = 20, stash_lead_cnt = 1;
	unsigned int line_cnt = 0, stash_data = 0, hsize = 0, stash_size_sel = 0, hrt = 0;
	uint32_t value;

	if (!oddmr_data->data->is_od_support_stash)
		return;
	ODDMRAPI_LOG("%d+\n", stash_en);
	if (oddmr_data->data->od_version >= MTK_OD_V4) {
		if (stash_en) {
			/* stash_lead_cnt = (line_cnt * hsize * bpp) / 8 / stash_size */
			stash_lead_time = oddmr_data->data->stash_lead_time;
			output_comp = mtk_ddp_comp_request_output(comp->mtk_crtc);
			if (output_comp && (mtk_ddp_comp_get_type(output_comp->id) == MTK_DSI))
				mtk_ddp_comp_io_cmd(output_comp, NULL,
					DSI_GET_LINE_TIME_NS, &dsi_line_time);
			dsi_line_time /= 1000;
			if (dsi_line_time > 0)
				line_cnt = (stash_lead_time + dsi_line_time - 1) / dsi_line_time;
			hsize =  oddmr_data->cfg.comp_in_width * oddmr_data->od_data.merge_lines;
			//OD's bpp = bpp/hscale/vscale, hrt = 100*2*bpp/hscale/vscale/8
			hrt = mtk_oddmr_od_bpp_v(comp, od_param->od_basic_info.basic_param.od_mode,
					oddmr_data->primary_data->od_primary.scaling_mode_cur);
			stash_data = DIV_ROUND_UP(line_cnt * hsize * hrt, 200);
			stash_lead_cnt = 1;
			if (stash_data > 65536) {//64K
				stash_size_sel = 4;
				stash_lead_cnt = (stash_data + 65536 - 1) / 65536;
			} else if (stash_data > 32768) {//32K
				stash_size_sel = 3;
			} else if (stash_data > 16384) {//16K
				stash_size_sel = 2;
			} else if (stash_data > 8192) {//8K
				stash_size_sel = 1;
			} else {//4K
				stash_size_sel = 0;
			}
			ODDMRLOW_LOG("stash_lead_time %d dsi_line_time %d line_cnt %d hsize %d hrt %d\n",
				stash_lead_time, dsi_line_time, line_cnt, hsize, hrt);
			ODDMRLOW_LOG("stash_data %d stash_size_sel %d stash_lead_cnt %d\n",
				stash_data, stash_size_sel, stash_lead_cnt);
			value = (stash_size_sel << 12) | (1 << 8);
			mtk_oddmr_write(comp, value, MT6993_DISP_ODDMR_UDMA_R_CTRL30, handle);
			mtk_oddmr_write(comp, value, MT6993_DISP_ODDMR_UDMA_W_CTR_1B, handle);
			mtk_oddmr_write(comp, stash_lead_cnt, MT6995_DISP_ODDMR_UDMA_R_CTRL36, handle);
			mtk_oddmr_write(comp, stash_lead_cnt, MT6995_DISP_ODDMR_UDMA_W_CTR_1C, handle);
		} else {
			mtk_oddmr_write(comp, 0, MT6993_DISP_ODDMR_UDMA_R_CTRL30, handle);
			mtk_oddmr_write(comp, 0, MT6993_DISP_ODDMR_UDMA_W_CTR_1B, handle);
			mtk_oddmr_write(comp, 0, MT6995_DISP_ODDMR_UDMA_R_CTRL36, handle);
			mtk_oddmr_write(comp, 0, MT6995_DISP_ODDMR_UDMA_W_CTR_1C, handle);
		}
		return;
	}

	// < MTK_OD_V4
	if (stash_en) {
		/* stash_lead_cnt = stash_lead_time / dsi_line_time */
		stash_lead_time = oddmr_data->data->stash_lead_time;
		output_comp = mtk_ddp_comp_request_output(comp->mtk_crtc);
		if (output_comp && (mtk_ddp_comp_get_type(output_comp->id) == MTK_DSI))
			mtk_ddp_comp_io_cmd(output_comp, NULL,
				DSI_GET_LINE_TIME_NS, &dsi_line_time);
		dsi_line_time /= 1000;
		if (dsi_line_time > 0)
			stash_lead_cnt = (stash_lead_time + dsi_line_time - 1) / dsi_line_time;
		value = (1 << 8) | stash_lead_cnt;
		mtk_oddmr_write(comp, value, MT6993_DISP_ODDMR_UDMA_R_CTRL30, handle);
		mtk_oddmr_write(comp, value, MT6993_DISP_ODDMR_UDMA_W_CTR_1B, handle);
	} else {
		mtk_oddmr_write(comp, 0, MT6993_DISP_ODDMR_UDMA_R_CTRL30, handle);
		mtk_oddmr_write(comp, 0, MT6993_DISP_ODDMR_UDMA_W_CTR_1B, handle);
	}
}

static void mtk_oddmr_set_od_enable(struct mtk_ddp_comp *comp, uint32_t enable,
		bool force_config, struct cmdq_pkt *handle)
{
	bool sec_on, en, od_force_off;
	uint32_t value = 0, mask = 0;
	uint32_t weight[3] = {0};
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_disp_od_primary *od_primary = &oddmr_data->primary_data->od_primary;
	struct mtk_ddp_comp *output_comp = NULL;
	unsigned int dsi_line_time = 0;
	unsigned int stash_lead_time = 12;
	unsigned int stash_lead_cnt = 0;
	int sram_idx, sram_table_idx, table_idx, ret;

	if (oddmr_data->primary_data->od_state < ODDMR_INIT_DONE)
		return;
	sec_on = comp->mtk_crtc->sec_on;
	en = enable && !sec_on;
	od_force_off = (oddmr_data->od_data.od_force_off || oddmr_data->od_data.od_force_off2);
	ODDMRAPI_LOG("en %d: enable %d, sec_on %d; en_last %d; force_config %d\n",
		en, enable, sec_on, oddmr_data->od_data.od_enable_last, force_config);
	ODDMRAPI_LOG("force_off %d, force_off2 %d, force_off_last %d\n",
		oddmr_data->od_data.od_force_off, oddmr_data->od_data.od_force_off2,
		oddmr_data->od_data.od_force_off_last);
	mtk_oddmr_od_srt_cal(comp, en);
	if (oddmr_data->data->od_version >= MTK_OD_V4 &&
		(force_config || atomic_read(&oddmr_data->od_data.od_gain_update) > 0)) {
		weight[0] = 1; //all weights != 0
		mutex_lock(&od_primary->od_load_param_lock);
		mtk_oddmr_set_od_weight(comp, weight, handle);
		atomic_set(&oddmr_data->od_data.od_gain_update, 0);
		mutex_unlock(&od_primary->od_load_param_lock);
	}
	if (force_config || en != oddmr_data->od_data.od_enable_last) {
		if (en) {
			if (oddmr_data->data->od_version >= MTK_OD_V4) {
				od_primary->adl_force_req = true;
				mtk_oddmr_od_adl_req(comp);
				if (oddmr_data->use_slc[OD_SLC]) {
					ret = disp_oddmr_slc_request(comp, OD_SLC);
					if (!ret)
						disp_oddmr_slc_valid(comp, OD_SLC);
				}
				mtk_oddmr_od_set_slc(comp, handle, 0x12, 0x6);
			} else {
				if (oddmr_data->data->is_od_support_hw_skip_first_frame) {
					sram_idx = oddmr_data->od_data.od_sram_read_sel;
					sram_table_idx = oddmr_data->od_data.od_sram_table_idx[!!sram_idx];
					table_idx = oddmr_data->od_data.od_dram_sel[sram_table_idx];
					if (od_primary->od_fps_mode == 1)
						mtk_oddmr_od_gain_lookup(comp,
							od_primary->od_content_timing.vrefresh,
							od_primary->od_content_timing.bl_level,
							table_idx, weight);
					else
						mtk_oddmr_od_gain_lookup(comp,
							oddmr_data->primary_data->current_timing.vrefresh,
							oddmr_data->primary_data->current_timing.bl_level,
							table_idx, weight);
					if (oddmr_data->data->od_version >= MTK_OD_V3)
						DDPMSG("OD weight: R %u G %u B %u (sram%d %d table%d)\n",
						weight[0], weight[1], weight[2], sram_idx, sram_table_idx, table_idx);
					else
						DDPMSG("OD weight: %u (sram%d %d table%d)\n",
						weight[1], sram_idx, sram_table_idx, table_idx);
				} else if (!od_force_off) {
					atomic_set(&od_primary->od_weight_trigger, 1);
				}
				mtk_oddmr_set_od_weight(comp, weight, handle);
			}
			mtk_oddmr_od_init_end(comp, handle);
			if (oddmr_data->data->od_version >= MTK_OD_V2 &&
				oddmr_data->data->od_version < MTK_OD_V4 &&
				!force_config &&
				oddmr_data->od_data.od_set_pu_done == 0)
				mtk_oddmr_od_set_full_height(comp, handle);
			if (oddmr_data->data->od_version >= MTK_OD_V3) {
				if (oddmr_data->data->sodi_config)
					oddmr_data->data->sodi_config(comp->mtk_crtc->base.dev, comp->id, handle, &en);
				SET_VAL_MASK(value, mask, 1, REG_OD_EN);
				if (oddmr_data->data->od_version == MTK_OD_V3)
					SET_VAL_MASK(value, mask, 1, REG_OD_FORCE_EN);//V3's WA
				mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_OD_CTRL_EN, mask, handle);
				value = 0; mask = 0;
				mtk_oddmr_write(comp, 0, DISP_ODDMR_TOP_OD_BYASS, handle);
				if (oddmr_data->data->od_version == MTK_OD_V3) {
					//OD DDREN ctrl
					SET_VAL_MASK(value, mask, 0, REG_OD_DDREN_REQ_DISABLE);
					SET_VAL_MASK(value, mask, 1, REG_OD_USE_HRT_DDREN_REQ);
					if (oddmr_data->data->is_od_support_stash) {
						SET_VAL_MASK(value, mask, 0, REG_OD_STASH_DDREN_REQ_DISABLE);
						SET_VAL_MASK(value, mask, 1, REG_OD_STASH_USE_HRT_DDREN_REQ);
					}
					mtk_oddmr_write_mask(comp, value, DISP_ODDMR_DDREN_CTRL_ODW, mask, handle);
					mtk_oddmr_write_mask(comp, value, DISP_ODDMR_DDREN_CTRL_ODR, mask, handle);
				}
				//stash enable
				mtk_oddmr_od_stash_enable(comp, 1, handle);
			} else if (oddmr_data->data->od_version == MTK_OD_V2) {
				mtk_oddmr_write_mask(comp, 1, MT6991_DISP_ODDMR_OD_CTRL_EN, 0x01, handle);
				mtk_oddmr_write(comp, 0, DISP_ODDMR_TOP_OD_BYASS, handle);
				mtk_oddmr_write(comp, 4, MT6991_DISP_ODDMR_REG_ODW_DDREN_CTRL, handle);
				mtk_oddmr_write(comp, 4, MT6991_DISP_ODDMR_REG_ODR_DDREN_CTRL, handle);
			} else {
				mtk_oddmr_write_mask(comp, 1, DISP_ODDMR_OD_CTRL_EN, 0x01, handle);
			}
		} else {
			if (oddmr_data->data->od_version >= MTK_OD_V3) {
				mtk_oddmr_od_retrig_enable(comp, 0, 0, 0, 0);//disable od retrigger
				SET_VAL_MASK(value, mask, 0, REG_OD_EN);
				if (oddmr_data->data->od_version == MTK_OD_V3)
					SET_VAL_MASK(value, mask, 0, REG_OD_FORCE_EN);//V3's WA
				mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_OD_CTRL_EN, mask, handle);
				value = 0; mask = 0;
				mtk_oddmr_od_bypass(comp, handle);
				if (oddmr_data->data->od_version == MTK_OD_V3) {
					//OD DDREN ctrl
					SET_VAL_MASK(value, mask, 1, REG_OD_DDREN_REQ_DISABLE);
					SET_VAL_MASK(value, mask, 0, REG_OD_USE_HRT_DDREN_REQ);
					if (oddmr_data->data->is_od_support_stash) {
						SET_VAL_MASK(value, mask, 1, REG_OD_STASH_DDREN_REQ_DISABLE);
						SET_VAL_MASK(value, mask, 0, REG_OD_STASH_USE_HRT_DDREN_REQ);
					}
					mtk_oddmr_write_mask(comp, value, DISP_ODDMR_DDREN_CTRL_ODW, mask, handle);
					mtk_oddmr_write_mask(comp, value, DISP_ODDMR_DDREN_CTRL_ODR, mask, handle);
				}
				//stash disable
				mtk_oddmr_od_stash_enable(comp, 0, handle);
				mtk_oddmr_set_od_clk(comp, 0, handle);
				if (oddmr_data->data->sodi_config)
					oddmr_data->data->sodi_config(comp->mtk_crtc->base.dev, comp->id, handle, &en);
			} else if (oddmr_data->data->od_version == MTK_OD_V2) {
				mtk_oddmr_write_mask(comp, 0, MT6991_DISP_ODDMR_OD_CTRL_EN, 0x01, handle);
				mtk_oddmr_od_bypass(comp, handle);
				mtk_oddmr_write(comp, 9, MT6991_DISP_ODDMR_REG_ODW_DDREN_CTRL, handle);
				mtk_oddmr_write(comp, 9, MT6991_DISP_ODDMR_REG_ODR_DDREN_CTRL, handle);
				mtk_oddmr_set_od_clk(comp, 0, handle);
			} else {
				mtk_oddmr_write_mask(comp, 0, DISP_ODDMR_OD_CTRL_EN, 0x01, handle);
				mtk_oddmr_od_bypass(comp, handle);
			}
		}
		if (oddmr_data->data->od_version < MTK_OD_V4)
			oddmr_data->od_data.od_enable_last = en;
		oddmr_data->od_data.od_force_off_last = od_force_off;
	} else if (od_force_off != oddmr_data->od_data.od_force_off_last) {
		if (od_force_off) {
			DDPMSG("OD weight force off\n");
			mtk_oddmr_set_od_weight(comp, weight, handle); //all weights = 0
		}
		oddmr_data->od_data.od_force_off_last = od_force_off;
	} else if (en
		&& od_primary->od_2nd_last != od_primary->od_param.od_basic_info.basic_param2.od_2nd) {
		od_primary->adl_force_req = true;
		mtk_oddmr_od_adl_req(comp);
	}
	if (oddmr_data->data->od_version >= MTK_OD_V2
		&& oddmr_data->data->od_version < MTK_OD_V4)
		oddmr_data->od_data.od_set_pu_done = 0;
}

/*
 * After V4, mtk_oddmr_set_od_enable is done in mtk_oddmr_od_pre_cfg.
 * But part of mtk_oddmr_set_od_enable needed to be done late in ODDMR_CFG:
 *  - Do mtk_oddmr_od_set_full_height if mtk_oddmr_od_set_partial_update is not called.
 *  - Update od_enable_last here because needed by mtk_cal_oddmr_od_valid_partial_roi.
 *  - Keep enabled but treated as 1st frame, simply do sw reset &pu full frame
 *    (simplified enabled flow).
 */
static void mtk_oddmr_od_late_cfg(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	bool en;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_private *priv = NULL;

	if (oddmr_data->primary_data->od_state < ODDMR_INIT_DONE)
		return;
	en = oddmr_data->od_data.od_enable && !comp->mtk_crtc->sec_on;
	ODDMRAPI_LOG("en %d: enable %d, sec_on %d; en_last %d\n",
		en, oddmr_data->od_data.od_enable, comp->mtk_crtc->sec_on,
		oddmr_data->od_data.od_enable_last);
	if (en != oddmr_data->od_data.od_enable_last) {
		if (en) {
			if (oddmr_data->od_data.od_set_pu_done == 0)
				mtk_oddmr_od_set_full_height(comp, handle);
		}
		oddmr_data->od_data.od_enable_last = en;
	} else if (oddmr_data->primary_data->od_primary.is_1st_frame) {
		//treated as 1st frame (no effect + full frame)
		mtk_oddmr_write(comp, 0x200, MT6991_DISP_ODDMR_OD_SW_RESET, handle);
		mtk_oddmr_write(comp, 0, MT6991_DISP_ODDMR_OD_SW_RESET, handle);
		if (oddmr_data->od_data.od_set_pu_done == 0)
			mtk_oddmr_od_set_full_height(comp, handle);
	}
	oddmr_data->od_data.od_set_pu_done = 0;
	oddmr_data->primary_data->od_primary.is_1st_frame = false;

	//restore pu-related config here to avoid overwritten by mtk_oddmr_top_config
	priv = comp->mtk_crtc->base.dev->dev_private;
	if((priv->sw_ver == A0_CHIP) && (priv->data->mmsys_id == MMSYS_MT6995)) {
		mtk_oddmr_od_restore_late_cfg_mt6995(comp, handle);
		if (comp->mtk_crtc->is_dual_pipe) {
			struct mtk_ddp_comp *comp1 = oddmr_data->companion;

			mtk_oddmr_od_restore_late_cfg_mt6995(comp1, handle);
		}
	}
}

void mtk_oddmr_od_late_cfg_dual(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	ODDMRAPI_LOG("+\n");
	mtk_oddmr_od_late_cfg(comp, handle);
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

		mtk_oddmr_od_late_cfg(comp1, handle);
	}
}

int mtk_oddmr_get_od_enable(struct mtk_ddp_comp *comp)
{
	int en;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	if (oddmr_data->data->od_version < MTK_OD_V2)
		return 0;
	if (oddmr_data->primary_data->od_state < ODDMR_INIT_DONE)
		return 0;
	en = oddmr_data->od_data.od_enable && !comp->mtk_crtc->sec_on;
	ODDMRLOW_LOG("en %d: od_enable %d, sec_on %d\n",
		en, oddmr_data->od_data.od_enable, comp->mtk_crtc->sec_on);
	return en;
}

static void mtk_oddmr_set_od_enable_dual(struct mtk_ddp_comp *comp, uint32_t enable,
		bool force_config, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_ddp_comp *comp1;
	struct mtk_disp_oddmr *oddmr1_data;
	bool sec_on, en;
	int od_update_sram_last = 0;
	struct mtk_oddmr_timing *od_content_timing = NULL;

	ODDMRAPI_LOG("+\n");
	sec_on = comp->mtk_crtc->sec_on;
	if (comp->mtk_crtc->is_dual_pipe) {
		comp1 = oddmr_data->companion;
		oddmr1_data = comp_to_oddmr(comp1);
		sec_on = sec_on && comp1->mtk_crtc->sec_on;
	}

	en = enable && !sec_on && !oddmr_data->od_data.od_force_off;
	if (comp->mtk_crtc->is_dual_pipe)
		en = en && !oddmr1_data->od_data.od_force_off;

	if (oddmr_data->data->od_version >= MTK_OD_V4
		&& oddmr_data->primary_data->od_primary.od_fps_mode == 1
		&& en && oddmr_data->primary_data->od_state >= ODDMR_INIT_DONE) {
		//need to compute content fps for every AC
		od_content_timing = &oddmr_data->primary_data->od_primary.od_content_timing;
		mtk_oddmr_od_content_timing(oddmr_data, od_content_timing);
		//request table update if content fps changes
		if (oddmr_data->od_data.od_cur_vrefresh != od_content_timing->vrefresh) {
			oddmr_data->primary_data->od_primary.adl_req = true;
			mtk_oddmr_od_adl_req(comp);
		}
	} else if (oddmr_data->data->od_version < MTK_OD_V4) {
		if (oddmr_data->data->od_version >= MTK_OD_V2 &&
			oddmr_data->primary_data->od_state >= ODDMR_INIT_DONE)
			od_update_sram_last = oddmr_data->od_data.od_update_sram;
		// od_update_sram = 1 means OD will or still update sram table
		if(en && oddmr_data->primary_data->od_state >= ODDMR_INIT_DONE)
			mtk_oddmr_od_table_chg(comp, handle); //will update od_update_sram
		else if (oddmr_data->primary_data->od_state == ODDMR_INIT_DONE) //!=ODDMR_TABLE_UPDATING
			oddmr_data->od_data.od_update_sram = 0;
	}

	// mtk_oddmr_set_od_enable will close top_clk if od_update_sram = 0
	mtk_oddmr_set_od_enable(comp, enable, force_config, handle);
	if (comp->mtk_crtc->is_dual_pipe)
		mtk_oddmr_set_od_enable(comp1, enable, force_config, handle);

	//updating sram done, top_clk can be closed
	if (oddmr_data->data->od_version == MTK_OD_V2  &&
			od_update_sram_last == 1 && oddmr_data->od_data.od_update_sram == 0 &&
			!oddmr_data->dmr_enable)
		mtk_oddmr_set_top_clk_force(comp, 0, handle);
}

/*
 * Scaling-related part of mtk_oddmr_od_set_res_udma.
 * Ignore MTK_OD_V1 which dones't support scaling mode change.
 * OD_UMDA_CTRL_3 and OD_BASE_ADDR will be set by pu-related function.
 */
static void mtk_oddmr_od_scaling_mode_chg(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	struct mtk_oddmr_od_tc_param *od_tc = &oddmr_data->od_data.od_tc;
	uint32_t scaling_mode, od_mode;
	uint32_t comp_width, width, height, line_offset = 0, hsize = 0, vsize = 0, merge_lines;
	uint32_t reg_value = 0, reg_mask = 0, is_hscaling, is_vscaling, is_h_2x4x_sel;

	ODDMRAPI_LOG("+\n");
	scaling_mode = oddmr_data->primary_data->od_primary.scaling_mode_cur;
	od_mode = od_param->od_basic_info.basic_param.od_mode;
	is_hscaling = (scaling_mode & BIT(0)) > 0 ? 1 : 0;
	is_vscaling = (scaling_mode & BIT(1)) > 0 ? 1 : 0;
	is_h_2x4x_sel = (scaling_mode & BIT(2)) > 0 ? 1 : 0;
	comp_width = oddmr_data->cfg.comp_in_width;
	width = oddmr_data->cfg.width;
	height = oddmr_data->cfg.height;
	mtk_oddmr_od_get_dram_size(comp, comp_width, height, scaling_mode, od_mode, 0, 1);
	line_offset = oddmr_data->od_data.ln_offset;
	merge_lines = oddmr_data->od_data.merge_lines;
	hsize = comp_width * merge_lines;
	vsize = height / merge_lines;
	mtk_oddmr_write(comp, line_offset, MT6991_DISP_ODDMR_OD_UMDA_CTRL_1, pkg);
	mtk_oddmr_write(comp, hsize, MT6991_DISP_ODDMR_OD_UMDA_CTRL_2, pkg);

	SET_VAL_MASK(reg_value, reg_mask, is_hscaling, REG_ENABLE_HSCALING);
	SET_VAL_MASK(reg_value, reg_mask, is_vscaling, REG_ENABLE_VSCALING);
	SET_VAL_MASK(reg_value, reg_mask, is_h_2x4x_sel, REG_HSD_2X4X_SEL);
	if (oddmr_data->data->od_version >= MTK_OD_V4) {
		if (is_hscaling && (od_mode == OD_MODE_2
			|| od_mode == OD_MODE_5
			|| od_mode == OD_MODE_8)) {
			oddmr_data->od_data.de_align4_en = true;
			SET_VAL_MASK(reg_value, reg_mask, 1, REG_DE_ALIGN4_EN);
		} else {
			oddmr_data->od_data.de_align4_en = false;
			SET_VAL_MASK(reg_value, reg_mask, 0, REG_DE_ALIGN4_EN);
		}
		ODDMRAPI_LOG("de_align4_en %d\n", oddmr_data->od_data.de_align4_en);
	}
	mtk_oddmr_write_mask(comp, reg_value, MT6991_DISP_ODDMR_OD_SCALING_6, reg_mask, pkg);
	ODDMRAPI_LOG("w %u, h %u, comp_w %u ln_h_v %u, %u, %u, spr_format %d, OD_SCALING_6 0x%x\n",
		width, height, comp_width, line_offset, hsize, vsize, oddmr_data->spr_format, reg_value);
}

static void mtk_oddmr_od_scaling_mode_chg_dual(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	ODDMRFLOW_LOG("+\n");
	mtk_oddmr_od_scaling_mode_chg(comp, handle);
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

		mtk_oddmr_od_scaling_mode_chg(comp1, handle);
	}
}

void mtk_oddmr_od_sec_bypass(struct mtk_ddp_comp *comp, uint32_t sec_on, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint32_t enable;
	bool od_support;

	ODDMRAPI_LOG("+\n");
	od_support = oddmr_data->primary_data->od_support;
	if (od_support) {
		if (oddmr_data->primary_data->od_primary.scaling_mode_chg) {
			oddmr_data->primary_data->od_primary.scaling_mode_chg = false;
			//Use full height for mode chg. Note that OD PU doesn't update to full frame yet.
			mtk_oddmr_od_tc_init_dual(comp, handle, true);
			mtk_oddmr_od_scaling_mode_chg_dual(comp, handle);
		}
		enable = oddmr_data->od_data.od_enable && (!sec_on);
		mtk_oddmr_set_od_enable_dual(comp, enable, false, handle);
	}
}

void mtk_oddmr_pq_od_bypass(struct mtk_ddp_comp *comp, int bypass,
		int caller, struct cmdq_pkt *handle)
{
	ODDMRAPI_LOG("+\n");
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	bool od_support;

	od_support = oddmr_data->primary_data->od_support;
	if (od_support && (oddmr_data->pq_od_bypass != bypass)) {
		mutex_lock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
		oddmr_data->pq_od_bypass = bypass;
		oddmr_data->od_data.od_enable =
			oddmr_data->od_data.od_enable_req && !oddmr_data->pq_od_bypass;

		if (comp->mtk_crtc->is_dual_pipe) {
			struct mtk_ddp_comp *comp1 = oddmr_data->companion;
			struct mtk_disp_oddmr *oddmr1_data = comp_to_oddmr(comp1);

			oddmr1_data->pq_od_bypass = bypass;
			oddmr1_data->od_data.od_enable =
				oddmr1_data->od_data.od_enable_req && !oddmr1_data->pq_od_bypass;
		}
		ODDMRLOW_LOG("pq_od_bypass %d, caller: 0x%x, od_enable %d\n",
			oddmr_data->pq_od_bypass, caller, oddmr_data->od_data.od_enable);
		if (bypass == 0) {
			mtk_oddmr_set_od_enable_dual(comp,
				oddmr_data->od_data.od_enable_req, false, handle);
		} else if (bypass == 1) {
			mtk_oddmr_set_od_enable_dual(comp, 0, false, handle);
		}
		mutex_unlock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
	}
}

static void mtk_oddmr_od_table_config(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	struct cmdq_pkt *cmdq_handle0 = NULL;
	struct cmdq_pkt *cmdq_handle1 = NULL;
	struct cmdq_client *client = NULL;

	ODDMRAPI_LOG("+\n");
	if (mtk_crtc->gce_obj.client[CLIENT_PQ])
		client = mtk_crtc->gce_obj.client[CLIENT_PQ];
	else
		client = mtk_crtc->gce_obj.client[CLIENT_CFG];
	//write sram
	cmdq_mbox_enable(client->chan);
	cmdq_handle0 =
		oddmr_data->od_data.od_sram_pkgs[oddmr_data->od_data.od_dram_sel[0]][0];
	cmdq_handle1 =
		oddmr_data->od_data.od_sram_pkgs[oddmr_data->od_data.od_dram_sel[1]][1];
	if (cmdq_handle0) {
		CRTC_MMP_MARK(0, oddmr_ctl, comp->id, 0);
		cmdq_pkt_refinalize(cmdq_handle0);
		CRTC_MMP_MARK(0, oddmr_ctl, comp->id, 1);
		cmdq_pkt_flush(cmdq_handle0);
		CRTC_MMP_MARK(0, oddmr_ctl, comp->id, 2);
	}
	if (cmdq_handle1) {
		CRTC_MMP_MARK(0, oddmr_ctl, comp->id, 3);
		cmdq_pkt_refinalize(cmdq_handle1);
		CRTC_MMP_MARK(0, oddmr_ctl, comp->id, 4);
		cmdq_pkt_flush(cmdq_handle1);
		CRTC_MMP_MARK(0, oddmr_ctl, comp->id, 5);
	}
	cmdq_mbox_disable(client->chan);
	ODDMRAPI_LOG("oddmr_config_od_sram, %d\n", oddmr_data->od_data.od_sram_read_sel);
	if (oddmr_data->data->od_version >= MTK_OD_V3) {
		if (oddmr_data->od_data.od_sram_read_sel == 1)
			mtk_oddmr_write(comp, 0xE0, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
		else
			mtk_oddmr_write(comp, 0xD0, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
	} else if (oddmr_data->data->od_version == MTK_OD_V2) {
		if (oddmr_data->od_data.od_sram_read_sel == 1)
			mtk_oddmr_write(comp, 0xA0, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
		else
			mtk_oddmr_write(comp, 0x90, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
	} else {
		if (oddmr_data->od_data.od_sram_read_sel == 1)
			mtk_oddmr_write(comp, 0x20, DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
		else
			mtk_oddmr_write(comp, 0x10, DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
	}
}

void mtk_oddmr_od_config(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	bool od_support;
	uint32_t value = 0, mask = 0;

	ODDMRFLOW_LOG("%s+\n", mtk_dump_comp_str(comp));
	od_support = oddmr_data->primary_data->od_support;
	if (od_support == true &&
		oddmr_data->primary_data->od_state >= ODDMR_INIT_DONE) {
		if (oddmr_data->data->od_version >= MTK_OD_V2) {
			SET_VAL_MASK(value, mask, 1, REG_OD_RD_REG_EN); //for sram read
			mtk_oddmr_write_mask(comp, value, DISP_ODDMR_OD_UDMA_CTR_0, mask, NULL);
			value = 0; mask = 0;
			mtk_oddmr_set_top_clk_force(comp, 1, NULL); //needed by writing sram and udma init
		}

		if (oddmr_data->data->od_version < MTK_OD_V2) {
			//crop off
			if (comp->mtk_crtc->is_dual_pipe)
				mtk_oddmr_set_crop(comp, NULL);
			else
				mtk_oddmr_write(comp, 1, DISP_ODDMR_TOP_CRP_BYPSS, NULL);
		}

		uint32_t width = oddmr_data->cfg.width;

		if (oddmr_data->data->od_version == MTK_OD_V2) { //OD TODO: MT6993 no need?
			mtk_oddmr_write(comp, width,
				MT6991_DISP_ODDMR_REG_ODDMR_FRAME_WIDTH, handle);
			if (oddmr_data->spr_enable == 1 && oddmr_data->spr_relay == 0) {
				switch (oddmr_data->spr_format) {
				case MTK_PANEL_RGBG_BGRG_TYPE:
				case MTK_PANEL_BGRG_RGBG_TYPE:
					mtk_oddmr_write(comp, (((width + 1) / 2) * 2),
						MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_HSIZE, handle);
					break;
				case MTK_PANEL_RGBRGB_BGRBGR_TYPE:
				case MTK_PANEL_BGRBGR_RGBRGB_TYPE:
				case MTK_PANEL_RGBRGB_BRGBRG_TYPE:
				case MTK_PANEL_BRGBRG_RGBRGB_TYPE:
					mtk_oddmr_write(comp, (((width + 5) / 6) * 6),
						MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_HSIZE, handle);
					break;
				default:
					break;
				}
			} else {
				mtk_oddmr_write(comp, (((width + 1) / 2) * 2),
					MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_HSIZE, handle);
			}
		}

		if (oddmr_data->set_partial_update == MTK_PARTIAL_UPDATE_SISO) {//OD_PU
			unsigned int top_overhead_v =
						(!comp->mtk_crtc->tile_overhead_v.top_overhead_v)
						? 0 : oddmr_data->tile_overhead_v.top_overhead_v;
			unsigned int bot_overhead_v =
						(!comp->mtk_crtc->tile_overhead_v.bot_overhead_v)
						? 0 : oddmr_data->tile_overhead_v.bot_overhead_v;
			ODDMRAPI_LOG("PU=1: roi_height %d, overhead_v T %d B %d\n",
					oddmr_data->roi_height, top_overhead_v, bot_overhead_v);
			if (oddmr_data->data->od_version >= MTK_OD_V2) {
				//ODDMR input size
				mtk_oddmr_write(comp,
					(oddmr_data->roi_height + top_overhead_v + bot_overhead_v),
					MT6991_DISP_ODDMR_REG_ODDMR_FRAME_HEIGHT, handle);
				//OUTP size
				mtk_oddmr_write(comp,
					(oddmr_data->roi_height + top_overhead_v + bot_overhead_v),
					MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_VSIZE, handle);
				mtk_oddmr_write(comp,
					(oddmr_data->roi_height + top_overhead_v + bot_overhead_v),
					MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_VSIZE, handle);
			}
		}

		mtk_oddmr_od_smi(comp, NULL);
		if (od_param->od_basic_info.basic_param.od_mode == OD_MODE_8)
			mtk_oddmr_od_tc_init(comp, NULL, false);
		mtk_oddmr_od_set_dram(comp, NULL);
		mtk_oddmr_od_common_init(comp, NULL);
		if (oddmr_data->data->od_version < MTK_OD_V4)
			mtk_oddmr_od_table_config(comp);//after mtk_oddmr_set_pq in case NL_TABLE is used
		else
			mtk_oddmr_od_adl_init(comp, NULL);
		mtk_oddmr_od_set_res_udma(comp, NULL);
		if (oddmr_data->data->od_version == MTK_OD_V2 && !oddmr_data->dmr_enable)
			mtk_oddmr_set_top_clk_force(comp, 0, NULL);
		mtk_oddmr_set_od_enable(comp, oddmr_data->od_data.od_enable, true, handle);
		//sw bypass first frame od pq
		ODDMRAPI_LOG("oddmr_config_od_enable, %d\n", oddmr_data->od_data.od_enable);
	}
}

static int mtk_oddmr_od_table_init(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	struct mtk_drm_crtc *mtk_crtc;
	int idx, table_idx;
	struct cmdq_client *client = NULL;
	uint32_t cnts = od_param->od_basic_info.basic_param.table_cnt;

	ODDMRAPI_LOG("+\n");
	mtk_crtc = comp->mtk_crtc;
	table_idx = _mtk_oddmr_od_table_lookup(oddmr_data, &oddmr_data->primary_data->current_timing);
	if (table_idx == -1)
		table_idx = 0;
	ODDMRFLOW_LOG("init table_idx %d\n", table_idx);
	//init srams
	if (mtk_crtc->gce_obj.client[CLIENT_PQ])
		client = mtk_crtc->gce_obj.client[CLIENT_PQ];
	else
		client = mtk_crtc->gce_obj.client[CLIENT_CFG];
	cmdq_mbox_enable(client->chan);
	//sram [0] --> dram [0]
	//sram [1] --> dram [table_idx]
	if (IS_TABLE_VALID(0, od_param->valid_table)) {
		CRTC_MMP_MARK(0, oddmr_ctl, 0, 0);
		mtk_oddmr_od_gce_pkt_init(mtk_crtc, comp, oddmr_data, 0);
		oddmr_data->od_data.od_sram_table_idx[0] = 0;
		oddmr_data->od_data.od_dram_sel[0] = 0;
		CRTC_MMP_MARK(0, oddmr_ctl, 0, 1);
		//use gce for sram 0
		cmdq_pkt_flush(oddmr_data->od_data.od_sram_pkgs[0][0]);
		CRTC_MMP_MARK(0, oddmr_ctl, 0, 2);
	} else {
		ODDMRFLOW_LOG("table0 must be valid\n");
		oddmr_data->primary_data->od_state = ODDMR_LOAD_PARTS;
		return -1;
	}
	if (IS_TABLE_VALID(1, od_param->valid_table)) {
		CRTC_MMP_MARK(0, oddmr_ctl, 0, 10);
		mtk_oddmr_od_gce_pkt_init(mtk_crtc, comp, oddmr_data, 1);
		if(table_idx == 0 || table_idx == 1) {
			oddmr_data->od_data.od_sram_table_idx[1] = 1;
			oddmr_data->od_data.od_dram_sel[1] = 1;
			CRTC_MMP_MARK(0, oddmr_ctl, 0, 11);
			//use gce for sram 1
			cmdq_pkt_flush(oddmr_data->od_data.od_sram_pkgs[1][1]);
		}
		CRTC_MMP_MARK(0, oddmr_ctl, 0, 12);
	}
	for (idx = 2; idx < cnts; idx++) {
		if (IS_TABLE_VALID(idx, od_param->valid_table)) {
			CRTC_MMP_MARK(0, oddmr_ctl, 0, idx * 10);
			mtk_oddmr_od_gce_pkt_init(mtk_crtc, comp, oddmr_data, idx);
			if(table_idx == idx) {
				oddmr_data->od_data.od_sram_table_idx[1] = 1;
				oddmr_data->od_data.od_dram_sel[1] = idx;
				CRTC_MMP_MARK(0, oddmr_ctl, 0, idx * 10 + 1);
				cmdq_pkt_flush(oddmr_data->od_data.od_sram_pkgs[idx][1]);
			}
			CRTC_MMP_MARK(0, oddmr_ctl, 0, idx * 10 + 2);
		}
	}

	if (table_idx == 0) {
		if (oddmr_data->data->od_version >= MTK_OD_V3)
			mtk_oddmr_write(comp,
				0xD0, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
		else if (oddmr_data->data->od_version == MTK_OD_V2)
			mtk_oddmr_write(comp,
				0x90, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
		else
			mtk_oddmr_write(comp,
				0x10, DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
		oddmr_data->od_data.od_sram_read_sel = 0;
	} else {
		if (oddmr_data->data->od_version >= MTK_OD_V3)
			mtk_oddmr_write(comp,
				0xE0, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
		else if (oddmr_data->data->od_version == MTK_OD_V2)
			mtk_oddmr_write(comp,
				0xA0, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
		else
			mtk_oddmr_write(comp,
				0x20, DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
		oddmr_data->od_data.od_sram_read_sel = 1;
	}
	//sram [0] --> dram [0]
	//sram [1] --> dram [table_idx]
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;
		struct mtk_disp_oddmr *oddmr1_data = comp_to_oddmr(comp1);

		if (IS_TABLE_VALID(0, od_param->valid_table)) {
			CRTC_MMP_MARK(0, oddmr_ctl, 1, 0);
			mtk_oddmr_od_gce_pkt_init(mtk_crtc, comp1, oddmr1_data, 0);
			oddmr1_data->od_data.od_sram_table_idx[0] = 0;
			oddmr1_data->od_data.od_dram_sel[0] = 0;
			CRTC_MMP_MARK(0, oddmr_ctl, 1, 1);
			cmdq_pkt_flush(oddmr1_data->od_data.od_sram_pkgs[0][0]);
			CRTC_MMP_MARK(0, oddmr_ctl, 1, 2);
		}
		if (IS_TABLE_VALID(1, od_param->valid_table)) {
			CRTC_MMP_MARK(0, oddmr_ctl, 1, 10);
			mtk_oddmr_od_gce_pkt_init(mtk_crtc, comp1, oddmr1_data, 1);
			if (table_idx == 0 || table_idx == 1) {
				oddmr1_data->od_data.od_sram_table_idx[1] = 1;
				oddmr1_data->od_data.od_dram_sel[1] = 1;
				CRTC_MMP_MARK(0, oddmr_ctl, 1, 11);
				cmdq_pkt_flush(oddmr1_data->od_data.od_sram_pkgs[1][1]);
			}
			CRTC_MMP_MARK(0, oddmr_ctl, 1, 12);
		}
		for (idx = 2; idx < cnts; idx++) {
			if (IS_TABLE_VALID(idx, od_param->valid_table)) {
				CRTC_MMP_MARK(0, oddmr_ctl, 1, idx * 10);
				mtk_oddmr_od_gce_pkt_init(mtk_crtc, comp1, oddmr1_data, idx);
				if(table_idx == idx) {
					oddmr1_data->od_data.od_sram_table_idx[1] = 1;
					oddmr1_data->od_data.od_dram_sel[1] = idx;
					CRTC_MMP_MARK(0, oddmr_ctl, 1, idx * 10 +1);
					cmdq_pkt_flush(oddmr1_data->od_data.od_sram_pkgs[idx][1]);
				}
				CRTC_MMP_MARK(0, oddmr_ctl, 1, idx * 10 + 2);
			}
		}

		if (table_idx == 0) {
			if (oddmr_data->data->od_version >= MTK_OD_V3)
				mtk_oddmr_write(comp1,
					0xD0, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
			else if (oddmr_data->data->od_version == MTK_OD_V2)
				mtk_oddmr_write(comp1,
					0x90, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
			else
				mtk_oddmr_write(comp1,
					0x10, DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
			oddmr1_data->od_data.od_sram_read_sel = 0;
		} else {
			if (oddmr_data->data->od_version >= MTK_OD_V3)
				mtk_oddmr_write(comp1,
					0xE0, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
			else if (oddmr_data->data->od_version == MTK_OD_V2)
				mtk_oddmr_write(comp1,
					0xA0, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
			else
				mtk_oddmr_write(comp1,
					0x20, DISP_ODDMR_OD_SRAM_CTRL_0, NULL);
			oddmr1_data->od_data.od_sram_read_sel = 1;
		}
	}
	cmdq_mbox_disable(client->chan);
	return 0;
}

static int mtk_oddmr_od_pu_init(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;

	uint32_t max_pu_cnt = 1;
	uint32_t count = od_param->adl_basic_info.dbv_nodes.count;
	struct mtk_oddmr_pq_param *basic_pq = &od_param->od_basic_info.basic_pq;


	ODDMRAPI_LOG("+\n");
	oddmr_data->primary_data->od_primary.cur_pu_cnt = 1;
	if (oddmr_data->data->od_version >= MTK_OD_V4) {
		for (int i = 0; i < count; i++) {
			ODDMRLOW_LOG("node %d multiframe_cnt %d\n",
				i, od_param->adl_basic_info.multiframe_cnt[i]);
			if (max_pu_cnt < od_param->adl_basic_info.multiframe_cnt[i])
				max_pu_cnt = od_param->adl_basic_info.multiframe_cnt[i];
		}
	}
	oddmr_data->primary_data->od_primary.max_pu_cnt = max_pu_cnt;
	ODDMRLOW_LOG("max_pu_cnt %d cur_pu_cnt %d\n",
		max_pu_cnt, oddmr_data->primary_data->od_primary.cur_pu_cnt);

	oddmr_data->od_data.roi_y_last
		= kcalloc(max_pu_cnt, sizeof(unsigned int), GFP_KERNEL);
	if (oddmr_data->od_data.roi_y_last == NULL) {
		PCPR_ERR("%s fail kzalloc size for roi_y_last: %d\n", __func__, max_pu_cnt);
		goto fail;
	}
	oddmr_data->od_data.roi_height_last
		= kcalloc(max_pu_cnt, sizeof(unsigned int), GFP_KERNEL);
	if (oddmr_data->od_data.roi_height_last == NULL) {
		PCPR_ERR("%s fail kzalloc size for roi_height_last: %d\n", __func__, max_pu_cnt);
		goto fail;
	}
	return 0;

fail:
	od_kfree((void **)&oddmr_data->od_data.roi_y_last);
	od_kfree((void **)&oddmr_data->od_data.roi_height_last);
	return -ENOMEM;
}

static int mtk_oddmr_od_init(struct mtk_ddp_comp *comp, void *data)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	struct mtk_drm_crtc *mtk_crtc;
	int ret, pm_ret = 0;
	bool od_support = oddmr_data->primary_data->od_support;
	uint32_t value = 0, mask = 0, i = 0;
	struct mtk_oddmr_pq_param *basic_pq = &od_param->od_basic_info.basic_pq;

	ODDMRAPI_LOG("+\n");
	DDPMSG("%s+\n",__func__);
	if (!od_support) {
		ODDMRFLOW_LOG("od is not support\n");
		return -1;
	}
	if (oddmr_data->primary_data->od_state != ODDMR_LOAD_PARTS) {
		ODDMRFLOW_LOG("od can not init, state %d\n", oddmr_data->primary_data->od_state);
		return -1;
	}
	if (oddmr_data->od_data.od_enable > 0) {
		ODDMRFLOW_LOG("od can not init when running\n");
		return -1;
	}
	if (oddmr_data->data->od_version < MTK_OD_V4 &&
		od_param->od_basic_info.basic_param.table_cnt != od_param->valid_table_cnt) {
		oddmr_data->primary_data->od_state = ODDMR_INVALID;
		ODDMRFLOW_LOG("tables are not fully loaded,cnts %d, valid %d\n",
			od_param->od_basic_info.basic_param.table_cnt, od_param->valid_table_cnt);
		return -EINVAL;
	}
	if (!mtk_oddmr_match_panelid(&oddmr_data->primary_data->panelid,
		&od_param->od_basic_info.basic_param.panelid)) {
		ODDMRFLOW_LOG("panelid does not match\n");
		return -EINVAL;
	}

	if (oddmr_data->data->od_version >= MTK_OD_V4) {//after load bin done
		if (od_param->od_basic_info.basic_param2.od_2nd == 1
			&& od_param->adl_table[1] == NULL) {
			od_param->od_basic_info.basic_param2.od_2nd = 0;
			PCPR_ERR("%s: invalid 2nd od table\n", __func__);
		}
		oddmr_data->primary_data->od_primary.od_2nd_last
			= od_param->od_basic_info.basic_param2.od_2nd;
		oddmr_data->primary_data->od_primary.od_2nd_req
			= od_param->od_basic_info.basic_param2.od_2nd;
		if (oddmr_data->primary_data->od_primary.od_fps_mode == 1 &&
				oddmr_data->primary_data->od_primary.od_wait_time == 0)
			oddmr_data->primary_data->od_primary.od_wait_time = 100;//no min_fps, use 10hz
	} else {
		mtk_oddmr_od_table_fps_minmax(oddmr_data);
		if (oddmr_data->primary_data->od_primary.od_fps_mode == 1 &&
				oddmr_data->primary_data->od_primary.od_wait_time == 0) {
			//use defuault 1000/od_min_fps if given 0
			oddmr_data->primary_data->od_primary.od_wait_time =
				1000 / oddmr_data->primary_data->od_primary.od_min_fps;
		}
	}

	if (oddmr_data->data->od_version >= MTK_OD_V4)
		oddmr_data->od_data.spr_rgbg_mode = 0;//not use spr mode after mt6995
	else if (oddmr_data->data->od_version == MTK_OD_V3) {
		for (i = 0; i < basic_pq->counts; i++) {
			if (basic_pq->param[i].addr == MT6991_DISP_ODDMR_OD_SCALING_6) {
				oddmr_data->od_data.spr_rgbg_mode = (basic_pq->param[i].value & 0x8) >> 3;
				break;
			}
		}
		ODDMRAPI_LOG("spr_rgbg_mode %d (0x%x = 0x%x)\n", oddmr_data->od_data.spr_rgbg_mode,
			basic_pq->param[i].addr, basic_pq->param[i].value);
	}

	//scaling mode init
	if (oddmr_data->data->is_od_support_mode_chg) {
		if (od_param->od_basic_info.basic_param.scaling_mode < MIN_SCALING_MODE) {
			PCPR_ERR("od dram size not support scaling mode %d, change to %d\n",
				od_param->od_basic_info.basic_param.scaling_mode, MIN_SCALING_MODE);
			od_param->od_basic_info.basic_param.scaling_mode = MIN_SCALING_MODE;
		}
	}
	oddmr_data->primary_data->od_primary.scaling_mode_req =
		od_param->od_basic_info.basic_param.scaling_mode;
	oddmr_data->primary_data->od_primary.scaling_mode_cur =
		oddmr_data->primary_data->od_primary.scaling_mode_req;
	//TC mode init
	if (od_param->od_basic_info.basic_param.od_mode == OD_MODE_8) {
		mtk_oddmr_od_tc_params_init(comp);
		if (mtk_oddmr_od_tc_data_size_update(comp) < 0)
			return -EINVAL; //if frame size doesn't fit alignment requirement
	}

	if (oddmr_data->data->od_version == MTK_OD_V3) {
		mtk_drm_idlemgr_kick(__func__, &comp->mtk_crtc->base, 1);
		ret = mtk_oddmr_acquire_clock(comp);
		ODDMRAPI_LOG("od_init_ret-1, %d\n", ret);
		if (ret == 0) {
			pm_ret = mtk_vidle_pq_power_get(__func__);
			if (pm_ret) {
				PCPR_ERR("%s pq_power_get failed %d, skip\n", __func__, pm_ret);
				mtk_oddmr_release_clock(comp);
				return -EAGAIN;
			}
			mtk_oddmr_set_top_clk_force(comp, 1, NULL); //needed by writing sram and udma init
			if (!pm_ret)
				mtk_vidle_pq_power_put(__func__);
			mtk_oddmr_release_clock(comp);

			ret = mtk_oddmr_od_trigger_frame(comp);
			if (ret <= 0)
				return -EAGAIN;
		} else {
			PCPR_ERR("%s:%d, clock not on %d\n", __func__, __LINE__, ret);
			return ret;
		}
	}

	mtk_crtc = comp->mtk_crtc;
	mtk_drm_idlemgr_kick(__func__, &comp->mtk_crtc->base, 1);
	ret = mtk_oddmr_acquire_clock(comp);
	ODDMRAPI_LOG("od_init_ret-2, %d\n", ret);
	if (ret == 0) {
		pm_ret = mtk_vidle_pq_power_get(__func__);
		if (pm_ret) {
			PCPR_ERR("%s pq_power_get failed %d, skip\n", __func__, pm_ret);
			mtk_oddmr_release_clock(comp);
			return -EAGAIN;
		}
		oddmr_data->primary_data->od_state = ODDMR_LOAD_DONE;

		if (oddmr_data->data->od_version >= MTK_OD_V2) {
			ret = mtk_oddmr_od_pu_init(comp); //pu params init
			if (ret < 0) {
				/* buffer already cleaned up inside mtk_oddmr_od_pu_init */
				if (!pm_ret)
					mtk_vidle_pq_power_put(__func__);
				mtk_oddmr_release_clock(comp);
				return ret;
			}
			SET_VAL_MASK(value, mask, 1, REG_OD_RD_REG_EN); //for sram read
			mtk_oddmr_write_mask(comp, value, DISP_ODDMR_OD_UDMA_CTR_0, mask, NULL);
			value = 0; mask = 0;
			if (oddmr_data->data->od_version != MTK_OD_V3)
				mtk_oddmr_set_top_clk_force(comp, 1, NULL); //needed by writing sram and udma init
		}
		mtk_oddmr_od_common_init_dual(comp, NULL);
		if (oddmr_data->data->od_version >= MTK_OD_V2) {
			SET_VAL_MASK(value, mask, 0, MT6991_REG_OD_SPR2RGB_BYPASS); // =1 will cause OD bypass
			mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_TOP_OD_S2R_BYPASS, mask, NULL);
		}
		mtk_oddmr_od_smi_dual(comp, NULL);
		if (od_param->od_basic_info.basic_param.od_mode == OD_MODE_8)
			mtk_oddmr_od_tc_init_dual(comp, NULL, true);//OD PU is not working yet. Use full height.
		mtk_oddmr_od_alloc_dram_dual(comp);
		mtk_oddmr_od_set_dram_dual(comp, NULL);

		if (oddmr_data->data->od_version >= MTK_OD_V4) {
			uint32_t weight = 1; //all weights != 0

			mutex_lock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
			mtk_oddmr_set_od_weight_dual(comp, &weight, NULL);
			mutex_unlock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
		}
		//for 6985 force en clk, need to restore od_hsk later
		if (oddmr_data->data->is_od_need_force_clk)
			mtk_oddmr_od_hsk_force_clk_dual(comp, NULL);
		if (oddmr_data->data->od_version < MTK_OD_V4) {
			ret = mtk_oddmr_od_table_init(comp);//after mtk_oddmr_set_pq in case NL_TABLE is used
			if (ret == -1) {
				if (!pm_ret)
					mtk_vidle_pq_power_put(__func__);
				mtk_oddmr_release_clock(comp);
				od_kfree((void **)&oddmr_data->od_data.roi_y_last);
				od_kfree((void **)&oddmr_data->od_data.roi_height_last);
				return -EINVAL;
			}
		} else {
			mtk_oddmr_od_adl_init_dual(comp, NULL);
			/* avoid racing with mtk_oddmr_remap_config in atomic commit */
			DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
			// request remap_config on the next frame (not rely on bl-change or resusme)
			oddmr_data->remap_data.remap_update = 1;
			mtk_oddmr_od_remap(comp, oddmr_data->primary_data->current_timing.bl_level,
				USER_REGISTER);// register od to remap
			DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		}
		mtk_oddmr_od_set_res_udma_dual(comp, NULL);
		if (oddmr_data->data->od_version < MTK_OD_V2)
			mtk_oddmr_set_crop_dual(comp, NULL);
		oddmr_data->primary_data->od_state = ODDMR_INIT_DONE;
		if (!pm_ret)
			mtk_vidle_pq_power_put(__func__);
		mtk_oddmr_release_clock(comp);

		ret = mtk_crtc_user_cmd(&comp->mtk_crtc->base,
				comp, ODDMR_CMD_SET_SPR2RGB, NULL);
		if (oddmr_data->data->od_version < MTK_OD_V2)
			ret = mtk_crtc_user_cmd(&comp->mtk_crtc->base,
					comp, ODDMR_CMD_OD_INIT_END, NULL);
		if (oddmr_data->data->od_version == MTK_OD_V2 && !oddmr_data->dmr_enable)
			mtk_oddmr_set_top_clk_force(comp, 0, NULL);
		mtk_crtc_check_trigger(comp->mtk_crtc, false, true);
	} else {
		PCPR_ERR("%s:%d, clock not on %d\n", __func__, __LINE__, ret);
	}
	return ret;
}

static int mtk_oddmr_od_scaling_mode_sel(struct mtk_ddp_comp *comp, void *data)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = NULL;
	int sel = 0;
	uint32_t scaling_mode;

	ODDMRAPI_LOG("+\n");
	if (!oddmr_data->data->is_od_support_mode_chg || oddmr_data->data->od_version < MTK_OD_V2) {
		PCPR_ERR("od mode change not support\n");
		return -1;
	}
	if (!data) {
		PCPR_ERR("od mode param is invalid\n");
		return -EINVAL;
	}
	if (oddmr_data->primary_data->od_state < ODDMR_INIT_DONE) {
		PCPR_ERR("od cannot change mode, state %d\n", oddmr_data->primary_data->od_state);
		return -1;
	}
	od_param = &oddmr_data->primary_data->od_primary.od_param;
	sel = (int)(*(uint8_t *)data);
	switch (sel) {
	case 0:
		scaling_mode = od_param->od_basic_info.basic_param.scaling_mode;
		break;
	case 1:
		scaling_mode = MTK_OD_SCALING_MODE_H;
		break;
	case 2:
		scaling_mode = MTK_OD_SCALING_MODE_M;
		break;
	case 3:
		scaling_mode = MTK_OD_SCALING_MODE_L;
		break;
	default:
		scaling_mode = od_param->od_basic_info.basic_param.scaling_mode;
		break;
	}
	DDPMSG("%s:%d %d+\n", __func__, sel, scaling_mode);

	if (scaling_mode < MIN_SCALING_MODE) {
		PCPR_ERR("od dram size not support mode sel %d\n", sel);
		return -EINVAL;
	}
	mutex_lock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
	if (atomic_read(&oddmr_data->primary_data->od_primary.od_deinit) == 1) {
		PCPR_ERR("od cannot change mode when deinit\n");
		mutex_unlock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
		return -1;
	}
	if (atomic_read(&oddmr_data->primary_data->od_primary.od_hrt_done) != 0) {
		PCPR_ERR("od mode change is being processed\n");
		mutex_unlock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
		return -EBUSY;
	}
	oddmr_data->primary_data->od_primary.scaling_mode_req = scaling_mode;
	atomic_set(&oddmr_data->primary_data->od_primary.od_hrt_done, 2);
	mutex_unlock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);

	drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, comp->mtk_crtc->base.dev);
	return 0;
}

static int mtk_oddmr_od_enable(struct mtk_ddp_comp *comp, int en)
{
	int enable = en;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRAPI_LOG("+\n");
	DDPMSG("%s:%d+\n",__func__,enable);

	if (oddmr_data->primary_data->od_state < ODDMR_INIT_DONE) {
		PCPR_ERR("od cannot enable/disable, state %d\n", oddmr_data->primary_data->od_state);
		return -1;
	}

	mutex_lock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
	if (atomic_read(&oddmr_data->primary_data->od_primary.od_deinit) == 1) {
		PCPR_ERR("od cannot enable/disable when deinit\n");
		mutex_unlock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
		return -1;
	}
	if (atomic_read(&oddmr_data->primary_data->od_primary.od_hrt_done) != 0) {
		PCPR_ERR("od_enable_req is being processed\n");
		mutex_unlock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
		return -EBUSY;
	}
	if (oddmr_data->od_data.od_sram_check &&
		atomic_read(&oddmr_data->primary_data->od_primary.adl_lock)) {
		PCPR_ERR("od cannot disable when reading table\n");
		mutex_unlock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
		return -EFAULT;
	}
	oddmr_data->od_data.od_enable_req = enable;
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;
		struct mtk_disp_oddmr *oddmr1_data = comp_to_oddmr(comp1);

		oddmr1_data->od_data.od_enable_req = enable;
	}
	atomic_set(&oddmr_data->primary_data->od_primary.od_hrt_done, 2);
	mutex_unlock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);

	drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, comp->mtk_crtc->base.dev);
	return 0;
}

static int mtk_oddmr_od_user_gain(struct mtk_ddp_comp *comp, void *data, unsigned int size)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint8_t od_user_gain = 0, od_user_gain2 = 0;

	ODDMRAPI_LOG("size %d+\n", size);
	if (!comp || !data) {
		ODDMRFLOW_LOG("param is invalid\n");
		return -EINVAL;
	}
	od_user_gain = *(uint8_t *)data;
	if (oddmr_data->data->od_version >= MTK_OD_V4 && size >= 2)
		od_user_gain2 = *((uint8_t *)data + 1);

	mutex_lock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
	oddmr_data->od_user_gain = od_user_gain;
	if (oddmr_data->data->od_version >= MTK_OD_V4 && size >= 2)
		oddmr_data->od_user_gain2 = od_user_gain2;
	atomic_set(&oddmr_data->od_data.od_gain_update, 1);
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

		oddmr_data = comp_to_oddmr(comp1);
		oddmr_data->od_user_gain = od_user_gain;
		if (oddmr_data->data->od_version >= MTK_OD_V4 && size >= 2)
			oddmr_data->od_user_gain2 = od_user_gain2;
		atomic_set(&oddmr_data->od_data.od_gain_update, 1);
	}
	mutex_unlock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
	if (oddmr_data->data->od_version >= MTK_OD_V4) {
		ODDMRFLOW_LOG("weight set user gain %u %u\n",
			oddmr_data->od_user_gain, oddmr_data->od_user_gain2);
	} else {
		mtk_drm_idlemgr_kick(__func__, &comp->mtk_crtc->base, 1);
		mtk_crtc_check_trigger(comp->mtk_crtc, true, true);
		ODDMRFLOW_LOG("weight set user gain %u\n", od_user_gain);
	}
	return 0;
}

static int mtk_oddmr_od_deinit(struct mtk_ddp_comp *comp, void *data)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_disp_od_primary *od_primary = &oddmr_data->primary_data->od_primary;
	struct mtk_oddmr_od_param *od_param = &od_primary->od_param;
	int ret = 0, idx, ret_val = 0;
	bool od_support = oddmr_data->primary_data->od_support;
	uint32_t value = 0, mask = 0;
	uint32_t cnts = od_param->od_basic_info.basic_param.table_cnt;
	struct mtk_oddmr_pq_param *basic_pq = &od_param->od_basic_info.basic_pq;
	struct mtk_ddp_comp *comp1 = NULL;
	struct mtk_disp_oddmr *oddmr1_data = NULL;

	DDPMSG("%s+\n",__func__);
	if (!od_support) {
		ODDMRFLOW_LOG("od is not support\n");
		ret_val = -1;
		goto fail;
	}
	if (oddmr_data->primary_data->od_state != ODDMR_INIT_DONE) {
		ODDMRFLOW_LOG("cannot deinit, state %d\n", oddmr_data->primary_data->od_state);
		ret_val = -1;
		goto fail;
	}
	if (comp->mtk_crtc->is_dual_pipe) {
		comp1 = oddmr_data->companion;
		oddmr1_data = comp_to_oddmr(comp1);
	}

	mutex_lock(&od_primary->od_enable_req_lock);
	if (oddmr_data->od_data.od_enable_req > 0) {//dual will change at the same time
		ODDMRFLOW_LOG("cannot deinit, enable_req %d\n", oddmr_data->od_data.od_enable_req);
		mutex_unlock(&od_primary->od_enable_req_lock);
		ret_val = -1;
		goto fail;
	}
	atomic_set(&od_primary->od_deinit, 1); //od_enable_req cannot change
	mutex_unlock(&od_primary->od_enable_req_lock);

	/* wait od really disabled */
	/* 1.1. wait od_enable = 0 after od_enable_req = 0 (dual will change at the same time) */
	if (oddmr_data->od_data.od_enable > 0) {
		if (atomic_read(&od_primary->od_hrt_done) != 1) {
			ODDMRFLOW_LOG("cannot deinit, enable_req %d enable %d\n",
					oddmr_data->od_data.od_enable_req, oddmr_data->od_data.od_enable);
			ret_val = -EAGAIN;
			goto fail;
		} else {
			ret = wait_event_interruptible_timeout(od_primary->od_deinit_wq,
					atomic_read(&od_primary->od_hrt_done) == 0,
					msecs_to_jiffies(1000));
			if (ret <= 0 || oddmr_data->od_data.od_enable > 0) {
				ODDMRFLOW_LOG("ret %d, cannot deinit, enable_req %d enable %d\n",
					ret, oddmr_data->od_data.od_enable_req, oddmr_data->od_data.od_enable);
				ret_val = -EAGAIN;
				goto fail;
			}
		}
	}
	/* 1.2. wait FRAME_DIRTY (mtk_oddmr_set_od_enable already done) */
	if (oddmr_data->od_data.od_enable_last > 0) {
		atomic_set(&oddmr_data->primary_data->frame_dirty, 0);
		ret = wait_event_interruptible_timeout(oddmr_data->primary_data->frame_dirty_wq,
			atomic_read(&oddmr_data->primary_data->frame_dirty) == 1,
			msecs_to_jiffies(1000));
		if (ret <= 0 || oddmr_data->od_data.od_enable_last > 0) {
			ODDMRFLOW_LOG("ret %d, cannot deinit, enable_req %d enable %d enable_last %d\n",
				ret, oddmr_data->od_data.od_enable_req,
				oddmr_data->od_data.od_enable, oddmr_data->od_data.od_enable_last);
			ret_val = -EAGAIN;
			goto fail;
		}
	}
	/* 1.3. wait to next sof for od disable HW config done */
	ret = mtk_oddmr_od_trigger_frame(comp);
	if (ret <= 0) {
		ret_val = -EAGAIN;
		goto fail;
	}
	ODDMRFLOW_LOG("done trigger_frame, ret %d\n", ret);
	/* 1.4. final check */
	if (oddmr_data->od_data.od_enable_req > 0 || oddmr_data->od_data.od_enable > 0 ||
			oddmr_data->od_data.od_enable_last > 0) {
		PCPR_ERR("%s failed, enable_req %d enable %d enable_last %d\n", __func__,
			oddmr_data->od_data.od_enable_req,
			oddmr_data->od_data.od_enable, oddmr_data->od_data.od_enable_last);
		ret_val = -EAGAIN;
		goto fail;
	}

	/* 2. flush workque */
	if (oddmr_data->data->od_version < MTK_OD_V4) {
		flush_workqueue(oddmr_data->primary_data->oddmr_wq);
		ODDMRFLOW_LOG("done flush_workqueue\n");
	}

	oddmr_data->primary_data->od_state = ODDMR_LOAD_DONE; //cannot init or enable/disable

	/* 3. destroy sram pkgs */
	if (oddmr_data->data->od_version < MTK_OD_V4) {
		for (idx = 0; idx < cnts; idx++) {
			cmdq_pkt_destroy(oddmr_data->od_data.od_sram_pkgs[idx][0]);
			cmdq_pkt_destroy(oddmr_data->od_data.od_sram_pkgs[idx][1]);
		}
		if (comp->mtk_crtc->is_dual_pipe) {
			for (idx = 0; idx < cnts; idx++) {
				cmdq_pkt_destroy(oddmr1_data->od_data.od_sram_pkgs[idx][0]);
				cmdq_pkt_destroy(oddmr1_data->od_data.od_sram_pkgs[idx][1]);
			}
		}
		ODDMRFLOW_LOG("done destroy sram pkgs\n");
	}

	/* 4. reset od_data (free buffers before memset 0) */
	if (oddmr_data->data->od_version < MTK_OD_V4) {//temporarily not free for mt6995
		/* 4.1 free frame buffer */
		mtk_oddmr_od_free_buffer(comp);
		if (comp->mtk_crtc->is_dual_pipe)
			mtk_oddmr_od_free_buffer(comp1);
		ODDMRFLOW_LOG("done free frame buffer\n");
	}
	/* 4.2 free pu-param, sram-read buffers, and tuning buffer */
	od_kfree((void **)&oddmr_data->od_data.buf_read_sram);
	od_kfree((void **)&oddmr_data->od_data.roi_height_last);
	od_kfree((void **)&oddmr_data->od_data.roi_y_last);
	if (comp->mtk_crtc->is_dual_pipe) {
		od_kfree((void **)&oddmr1_data->od_data.buf_read_sram);
		od_kfree((void **)&oddmr1_data->od_data.roi_height_last);
		od_kfree((void **)&oddmr1_data->od_data.roi_y_last);
	}
	if (oddmr_data->data->od_version >= MTK_OD_V4) {
		mutex_lock(&od_primary->od_tuning_lock);
		od_kfree((void **)&od_primary->od_tuning_param.buf);
		memset(&od_primary->od_tuning_param, 0, sizeof(od_primary->od_tuning_param));
		mutex_unlock(&od_primary->od_tuning_lock);
	}
	ODDMRFLOW_LOG("done free pu-param and sram-read buffer\n");
	/* reset od_data */
	memset(&oddmr_data->od_data, 0, sizeof(oddmr_data->od_data));
	if (oddmr_data->data->od_version < MTK_OD_V4) {
		oddmr_data->od_data.od_sram_read_sel = -1;
		oddmr_data->od_data.od_sram_table_idx[0] = -1;
		oddmr_data->od_data.od_sram_table_idx[1] = -1;
	}
	if (comp->mtk_crtc->is_dual_pipe) {
		memset(&oddmr1_data->od_data, 0, sizeof(oddmr1_data->od_data));
		if (oddmr_data->data->od_version < MTK_OD_V4) {
			oddmr1_data->od_data.od_sram_read_sel = -1;
			oddmr1_data->od_data.od_sram_table_idx[0] = -1;
			oddmr1_data->od_data.od_sram_table_idx[1] = -1;
		}
	}
	ODDMRFLOW_LOG("done reset od_data\n");

	/* 5. reset primary_data and od_primary */
	atomic_set(&od_primary->od_weight_trigger, 0);
	// atomic_set(&oddmr_data->primary_data->frame_dirty, 0);
	atomic_set(&oddmr_data->primary_data->sof_irq_available, 0);
	// atomic_set(&od_primary->sof_irq_for_od_sram, 0);
	atomic_set(&od_primary->od_hrt_done, 0);
	memset(&od_primary->od_content_timing, 0,
		sizeof(od_primary->od_content_timing));
	od_primary->frame_dirty_last = 0;
	// od_primary->od_fps_mode = 0;
	// od_primary->od_wait_time = 0;
	od_primary->od_min_fps = 0;
	od_primary->od_max_fps = 0;
	od_primary->sof_time = ktime_set(0, 0);
	od_primary->sof_time_last = ktime_set(0, 0);
	od_primary->scaling_mode_req = 0;
	od_primary->scaling_mode_cur = 0;
	od_primary->scaling_mode_chg = false;
	if (oddmr_data->data->od_version >= MTK_OD_V4) {
		od_primary->is_1st_frame = false;
		od_primary->max_pu_cnt = 0;
		od_primary->cur_pu_cnt = 0;
		od_primary->adl_1st_en = 0;
		od_primary->adl_2nd_en = 0;
		od_primary->adl_req = false;
		od_primary->adl_force_req = false;
		od_primary->prev_frame = false;
	}
	ODDMRFLOW_LOG("done reset primary_data and od_primary\n");

	/* 6. reset od_param (free od_param buffers before memset 0) */
	// Free od_basic_info.basic_pq.param
	od_param_free((void **)&od_param->od_basic_info.basic_pq.param);
	ODDMRFLOW_LOG("done free od_basic_info.basic_pq.param\n");
	if (oddmr_data->data->od_version < MTK_OD_V4) {
		// Free od_tables and their members
		for (idx = 0; idx < cnts; idx++) {
			if (od_param->od_tables[idx] != NULL) {
				od_param_free((void **)&od_param->od_tables[idx]->pq_od.param);
				od_param_free((void **)&od_param->od_tables[idx]->raw_table.value);
				od_param_free((void **)&od_param->od_tables[idx]->gain_table_raw);
				od_param_free((void **)&od_param->od_tables[idx]);
				ODDMRFLOW_LOG("done free od_tables[%d]\n", idx);
			}
		}
	} else {
		// Free adl_basic_info arrays
		od_param_free((void **)&od_param->adl_basic_info.remap_offset);
		od_param_free((void **)&od_param->adl_basic_info.multiframe_cnt);
		od_param_free((void **)&od_param->adl_basic_info.self_refresh_cnt);
		// Free adl_basic_info nodes and alphas
		od_param_free((void **)&od_param->adl_basic_info.fps_nodes.node);
		od_param_free((void **)&od_param->adl_basic_info.fps_alphas.node);
		od_param_free((void **)&od_param->adl_basic_info.fps_alphas.value);
		od_param_free((void **)&od_param->adl_basic_info.dbv_nodes.node);
		od_param_free((void **)&od_param->adl_basic_info.dbv_alphas.node);
		od_param_free((void **)&od_param->adl_basic_info.dbv_alphas.value);
		ODDMRFLOW_LOG("done free adl_basic_info\n");
		// Free adl_table
		for (idx = 0; idx < 2; idx++) {
			if (od_param->adl_table[idx] != NULL) {
				mtk_drm_gem_free_object(&od_param->adl_table[idx]->base);
				od_param->adl_table[idx] = NULL;
			}
			ODDMRFLOW_LOG("done free adl_table[%d]\n", idx);
		}
	}
	// reset od_param
	memset(&od_primary->od_param, 0,
		sizeof(od_primary->od_param));
	ODDMRFLOW_LOG("done reset od_param\n");

	/* 7. od_state back to no load params */
	oddmr_data->primary_data->od_state = ODDMR_INVALID;
	od_primary->od_basic_info_loaded = 0; //can do mtk_oddmr_load_param again
	ODDMRFLOW_LOG("od deinit complete\n");

	atomic_set(&od_primary->od_deinit, 0);
	return 0;

fail:
	atomic_set(&od_primary->od_deinit, 0);
	return ret_val;
}

static void mtk_oddmr_od_tuning_write_sram(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, struct mtk_oddmr_od_tuning_sram *tuning_data)
{
	uint32_t channel, sram, idx, val, ctl;
	uint32_t value = 0, mask = 0, tmp_r_sel = 0, tmp_w_sel = 0;
	uint32_t sram_write_change;
	struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRAPI_LOG("+\n");
	if (priv->data->mmsys_id != MMSYS_MT6897)
		sram_write_change = 1;
	else
		sram_write_change = 0;

	channel = tuning_data->channel;
	sram = tuning_data->sram;
	idx = tuning_data->idx;
	val = tuning_data->value;

	if (oddmr_data->data->od_version >= MTK_OD_V2)
		ctl = mtk_oddmr_read(comp, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0);
	else
		ctl = mtk_oddmr_read(comp, DISP_ODDMR_OD_SRAM_CTRL_0);

	tmp_r_sel = (ctl & 0x20) >> 5;
	tmp_w_sel = tmp_r_sel;
	value = 0;
	mask = 0;
	//change begin
	//B:0-bit1, G:1-bit2, R:2-bit3 -->> B:2-bit1, G:1-bit2, R:0-bit3
	if(sram_write_change)
		channel = channel - (channel-1)*2;
	//change end
	SET_VAL_MASK(value, mask, 1 << (channel + 1), REG_WBGR_OD_SRAM_IO_EN);
	SET_VAL_MASK(value, mask, 0, REG_AUTO_SRAM_ADR_INC_EN);
	SET_VAL_MASK(value, mask, tmp_w_sel, REG_OD_SRAM_WRITE_SEL);
	SET_VAL_MASK(value, mask, tmp_r_sel, REG_OD_SRAM_READ_SEL);
	if (oddmr_data->data->od_version >= MTK_OD_V3)
		SET_VAL_MASK(value, mask, 1, REG_OD_SRAM_READ_BACK_SEL);
	if (oddmr_data->data->od_version >= MTK_OD_V2) {
		SET_VAL_MASK(value, mask, 1, REG_OD_TABLE_DB_EFF_EN);
		mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, mask, handle);
		mtk_oddmr_write(comp, val,
			(MT6991_DISP_ODDMR_OD_SRAM_CTRL_2 + 12 * (sram - 1)), handle);
		mtk_oddmr_write(comp, 0x8000 | (idx & 0x1FF),
			(MT6991_DISP_ODDMR_OD_SRAM_CTRL_1 + 12 * (sram - 1)), handle);
		mtk_oddmr_write_mask(comp, ctl, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, 0xFFFFFFFF, handle);
	} else {
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_OD_SRAM_CTRL_0, mask, handle);
		mtk_oddmr_write(comp, val,
			(DISP_ODDMR_OD_SRAM_CTRL_2 + 12 * (sram - 1)), handle);
		mtk_oddmr_write(comp, 0x8000 | (idx & 0x1FF),
			(DISP_ODDMR_OD_SRAM_CTRL_1 + 12 * (sram - 1)), handle);
		mtk_oddmr_write_mask(comp, ctl, DISP_ODDMR_OD_SRAM_CTRL_0, 0xFFFFFFFF, handle);
	}
}

static void mtk_oddmr_od_tuning_write_sram_dual(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, struct mtk_oddmr_od_tuning_sram *tuning_data)
{
	ODDMRAPI_LOG("+\n");
	mtk_oddmr_od_tuning_write_sram(comp, handle, tuning_data);
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

		mtk_oddmr_od_tuning_write_sram(comp1, handle, tuning_data);
	}
}

#define NUM_OD_SRAM_READ 7
#define NUM_OD_SRAM_READ_RETRY 23
static uint8_t mtk_oddmr_od_find_most_repeated(uint8_t *ptr)
{
	uint32_t freq[NUM_OD_SRAM_READ] = {0};
	uint32_t i, j, max_freq = 0;
	uint8_t most_repeated = ptr[0];

	// Count the occurrences of each value
	for (i = 0; i < NUM_OD_SRAM_READ; i++) {
		for (j = 0; j < NUM_OD_SRAM_READ; j++) {
			if (ptr[i] == ptr[j])
				freq[i]++;
		}
	}
	// Find the most repeated value
	for (i = 0; i < NUM_OD_SRAM_READ; i++) {
		if (freq[i] >= max_freq) {
			max_freq = freq[i];
			most_repeated = ptr[i];
		}
	}
	return most_repeated;
}

static int mtk_oddmr_od_sram_compare_dram(struct mtk_ddp_comp *comp, int sram_idx,
		uint8_t (*read_buf)[NUM_OD_SRAM_READ], int channel)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	int table_idx = oddmr_data->od_data.od_dram_sel[sram_idx];
	struct mtk_oddmr_od_table *table = od_param->od_tables[table_idx];
	uint8_t *raw_table = table->raw_table.value;
	uint8_t read_val, tmp_data;
	int raw_offset = 33 * 33 * channel; //raw_table contains all 3 channels
	uint32_t check_cnt = 0, num_wrong = 0;
	int srams, cols, rows, raw_idx, i;

	ODDMRAPI_LOG("read sram %d, compared to dram %d\n", sram_idx, table_idx);
	for (srams = 1; srams < 5; srams++) {
		rows = (srams < 3) ? 17 : 16;
		cols = (srams % 2 == 1) ? 17 : 16;
		for (i = 0; i < rows * cols; i++) {
			read_val = mtk_oddmr_od_find_most_repeated(read_buf[raw_idx]);
			tmp_data = raw_table[raw_idx + raw_offset];
			if (tmp_data != read_val) {
				num_wrong += 1;
				if (num_wrong <= 10) {
					for (check_cnt = 0; check_cnt < NUM_OD_SRAM_READ; check_cnt++)
						PCPR_ERR("%s, channel %d, srams %d, i %d: %dth-read %d, target %d\n",
							__func__, channel, srams, i, check_cnt,
							read_buf[raw_idx][check_cnt], tmp_data);
				}
			}
			raw_idx++;
		}
	}
	ODDMRAPI_LOG("num_check %d, num_wrong %d\n", raw_idx, num_wrong);
	if (num_wrong > 0)
		PCPR_ERR("%s, num_check %d, num_wrong %d\n", __func__, raw_idx, num_wrong);
	return num_wrong;
}

static int mtk_oddmr_od_dump_sram(struct mtk_ddp_comp *comp, int sram_idx,
		int channel, bool od_sram_check)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	int srams, cols, rows, raw_idx, i, change_channel;
	uint32_t value, mask, tmp_r_sel, tmp_w_sel, ctl;
	uint32_t check_cnt = 0, num_wrong = 0, num_retry = 0;
	int ret = 0, pm_ret = 0;
	uint8_t read_val;
	uint8_t (*read_buf)[NUM_OD_SRAM_READ] = NULL;
	ktime_t time_diff;

	ODDMRFLOW_LOG("+\n");
	/* 1.create sram readback buffer */
	read_buf = kzalloc(33 * 33 * NUM_OD_SRAM_READ * sizeof(uint8_t), GFP_KERNEL);
	if (read_buf == NULL) {
		PCPR_ERR("%s fail kzalloc size %d\n", __func__, 33 * 33 * NUM_OD_SRAM_READ);
		goto fail;
	}
	//B:0-bit1, G:1-bit2, R:2-bit3 -->> B:2-bit1, G:1-bit2, R:0-bit3
	change_channel = channel - (channel-1)*2;

	/* 5.read sram NUM_OD_SRAM_READ times */
	do {
		ret = mtk_oddmr_od_trigger_frame(comp);
		if (ret <= 0)
			goto fail;
		ODDMRAPI_LOG("Read%d: od_trigger_frame done %d\n", check_cnt, ret);

		//mtk_drm_idlemgr_kick(__func__, &comp->mtk_crtc->base, 1);
		ret = mtk_oddmr_acquire_clock(comp);
		if (ret != 0)
			goto fail;
		pm_ret = mtk_vidle_pq_power_get(__func__);
		if (pm_ret) {
			PCPR_ERR("%s pq_power_get failed %d, skip\n", __func__, pm_ret);
			mtk_oddmr_release_clock(comp);
			goto fail;
		}

		time_diff = div_u64(ktime_get() - oddmr_data->primary_data->od_primary.sof_time, 1000); //us
		if (time_diff > 3000 && num_retry < NUM_OD_SRAM_READ_RETRY) {
			num_retry++;
			ODDMRAPI_LOG("Read%d: start after %d us, retry %d\n", check_cnt, time_diff, num_retry);
			if (!pm_ret)
				mtk_vidle_pq_power_put(__func__);
			mtk_oddmr_release_clock(comp);
			continue;
		}

		ctl = mtk_oddmr_read(comp, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0);
		value = 0;
		mask = 0;
		if (sram_idx == -1) {
			tmp_r_sel = (ctl & 0x20) >> 5;
			tmp_w_sel = tmp_r_sel;
		} else {
			tmp_w_sel = sram_idx;
			tmp_r_sel = !sram_idx;
		}
		SET_VAL_MASK(value, mask, 1 << (change_channel  + 1), REG_WBGR_OD_SRAM_IO_EN);
		SET_VAL_MASK(value, mask, 0, REG_AUTO_SRAM_ADR_INC_EN);
		SET_VAL_MASK(value, mask, tmp_w_sel, REG_OD_SRAM_WRITE_SEL);
		SET_VAL_MASK(value, mask, tmp_r_sel, REG_OD_SRAM_READ_SEL);
		SET_VAL_MASK(value, mask, 1, REG_OD_SRAM_READ_BACK_SEL);
		SET_VAL_MASK(value, mask, 1, REG_OD_TABLE_DB_EFF_EN);
		mtk_oddmr_write_mask_cpu(comp, value, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, mask);

		raw_idx = 0;
		for (srams = 1; srams < 5; srams++) {
			rows = (srams < 3) ? 17 : 16;
			cols = (srams % 2 == 1) ? 17 : 16;
			for (i = 0; i < rows * cols; i++) {
				mtk_oddmr_write_cpu(comp, 0x4000 | (i & 0x1FF),
					(MT6991_DISP_ODDMR_OD_SRAM_CTRL_1 + 12 * (srams - 1)));
				read_buf[raw_idx][check_cnt] = mtk_oddmr_read(comp,
					(MT6991_DISP_ODDMR_OD_SRAM_CTRL_3 + 12 * (srams - 1)));
				raw_idx++;
			}
		}
		mtk_oddmr_write_cpu(comp, ctl, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0);

		time_diff = div_u64(ktime_get() - oddmr_data->primary_data->od_primary.sof_time, 1000); //us
		if (time_diff > 7000 && num_retry < NUM_OD_SRAM_READ_RETRY) {
			num_retry++;
			ODDMRAPI_LOG("Read%d: end after %d ms, retry %d\n", check_cnt, time_diff, num_retry);
			if (!pm_ret)
				mtk_vidle_pq_power_put(__func__);
			mtk_oddmr_release_clock(comp);
			continue;
		}

		if (!pm_ret)
			mtk_vidle_pq_power_put(__func__);
		mtk_oddmr_release_clock(comp);

		ODDMRAPI_LOG("Read%d: sram %d channel %d\n", check_cnt, tmp_w_sel, channel);
		check_cnt++;
	} while (check_cnt < NUM_OD_SRAM_READ);

	/* 6.find the most repeated value from NUM_OD_SRAM_READ values */
	raw_idx = 0;
	if (od_sram_check) {
		// compared to dram (table from bin file)
		num_wrong = mtk_oddmr_od_sram_compare_dram(comp, sram_idx, read_buf, channel);
	} else {
		// save to buffer for tuning tool
		for (srams = 1; srams < 5; srams++) {
			rows = (srams < 3) ? 17 : 16;
			cols = (srams % 2 == 1) ? 17 : 16;
			for (i = 0; i < rows * cols; i++) {
				read_val = mtk_oddmr_od_find_most_repeated(read_buf[raw_idx]);
				if (oddmr_data->od_data.buf_read_sram != NULL)
					oddmr_data->od_data.buf_read_sram[raw_idx] = read_val;
				raw_idx++;
			}
		}
	}
	kfree(read_buf);
	return num_wrong;

fail:
	if (read_buf != NULL)
		kfree(read_buf);
	return -EFAULT;
}

static void mtk_oddmr_od_tuning_read_sram(struct mtk_ddp_comp *comp,
	struct mtk_oddmr_od_tuning_sram *tuning_data)
{
	uint32_t channel, sram, idx;
	int ret, cols, rows, i, raw_idx = 0;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRFLOW_LOG("+\n");
	if (oddmr_data->data->od_version == MTK_OD_V3) {
		channel = tuning_data->channel;
		sram = tuning_data->sram;
		idx = tuning_data->idx;
		if (sram == 1 && idx == 0) {
			ODDMRAPI_LOG("channel %d, sram %d, idx %d: read start\n");
			if (oddmr_data->od_data.buf_read_sram != NULL) {
				kfree(oddmr_data->od_data.buf_read_sram);
				oddmr_data->od_data.buf_read_sram = NULL;
			}
			oddmr_data->od_data.buf_read_sram = kzalloc(33 * 33 * sizeof(uint8_t), GFP_KERNEL);
			if (oddmr_data->od_data.buf_read_sram == NULL) {
				PCPR_ERR("%s fail kzalloc size 33*33\n", __func__);
				tuning_data->value = 0;
				return;
			}
			oddmr_data->od_data.od_sram_reading = true;
			ret = mtk_oddmr_od_dump_sram(comp, -1, channel, 0);
			oddmr_data->od_data.od_sram_reading = false;
			ODDMRAPI_LOG("od_dump_sram done, %d\n", ret);
			if (ret < 0) {
				kfree(oddmr_data->od_data.buf_read_sram);
				oddmr_data->od_data.buf_read_sram = NULL;
				tuning_data->value = 0;
				return;
			}
		} else {
			if (oddmr_data->od_data.buf_read_sram == NULL) {
				tuning_data->value = 0;
				return;
			}
		}

		for (i = 1; i < sram; i++) {
			rows = (i < 3) ? 17 : 16;
			cols = (i % 2 == 1) ? 17 : 16;
			raw_idx += rows * cols;
		}
		raw_idx += idx;
		tuning_data->value = oddmr_data->od_data.buf_read_sram[raw_idx];
		// ODDMRAPI_LOG("raw_idx %d, value %d\n", raw_idx, tuning_data->value);

		if (raw_idx == 33 * 33 - 1) {
			kfree(oddmr_data->od_data.buf_read_sram);
			oddmr_data->od_data.buf_read_sram = NULL;
			ODDMRAPI_LOG("channel %d, sram %d, idx %d: read done, free buffer\n");
		}
		return;
	}

	uint32_t ctl, value = 0, mask = 0, tmp_r_sel = 0, tmp_w_sel = 0;
	uint32_t sram_write_change;
	struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;

	if (priv->data->mmsys_id != MMSYS_MT6897)
		sram_write_change = 1;
	else
		sram_write_change = 0;

	channel = tuning_data->channel;
	sram = tuning_data->sram;
	idx = tuning_data->idx;
	if (oddmr_data->data->od_version >= MTK_OD_V2)
		ctl = mtk_oddmr_read(comp, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0);
	else
		ctl = mtk_oddmr_read(comp, DISP_ODDMR_OD_SRAM_CTRL_0);

	tmp_r_sel = (ctl & 0x20) >> 5;
	tmp_w_sel = tmp_r_sel;
	value = 0;
	mask = 0;
	//change begin
	//B:0-bit1, G:1-bit2, R:2-bit3 -->> B:2-bit1, G:1-bit2, R:0-bit3
	if(sram_write_change)
		channel = channel - (channel-1)*2;
	//change end
	SET_VAL_MASK(value, mask, 1 << (channel + 1), REG_WBGR_OD_SRAM_IO_EN);
	SET_VAL_MASK(value, mask, 0, REG_AUTO_SRAM_ADR_INC_EN);
	SET_VAL_MASK(value, mask, tmp_w_sel, REG_OD_SRAM_WRITE_SEL);
	SET_VAL_MASK(value, mask, tmp_r_sel, REG_OD_SRAM_READ_SEL);
	if (oddmr_data->data->od_version >= MTK_OD_V3)
		SET_VAL_MASK(value, mask, 1, REG_OD_SRAM_READ_BACK_SEL);
	if (oddmr_data->data->od_version >= MTK_OD_V2) {
		SET_VAL_MASK(value, mask, 1, REG_OD_TABLE_DB_EFF_EN);
		mtk_oddmr_write_mask_cpu(comp, value, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0, mask);
		mtk_oddmr_write_cpu(comp, 0x4000 | (idx & 0x1FF),
			(MT6991_DISP_ODDMR_OD_SRAM_CTRL_1 + 12 * (sram - 1)));
		tuning_data->value = mtk_oddmr_read(comp,
			(MT6991_DISP_ODDMR_OD_SRAM_CTRL_3 + 12 * (sram - 1)));
		mtk_oddmr_write_cpu(comp, ctl, MT6991_DISP_ODDMR_OD_SRAM_CTRL_0);
	} else {
		mtk_oddmr_write_mask_cpu(comp, value, DISP_ODDMR_OD_SRAM_CTRL_0, mask);
		mtk_oddmr_write_cpu(comp, 0x4000 | (idx & 0x1FF),
			(DISP_ODDMR_OD_SRAM_CTRL_1 + 12 * (sram - 1)));
		tuning_data->value = mtk_oddmr_read(comp,
			(DISP_ODDMR_OD_SRAM_CTRL_3 + 12 * (sram - 1)));
		mtk_oddmr_write_cpu(comp, ctl, DISP_ODDMR_OD_SRAM_CTRL_0);
	}
}

static int mtk_oddmr_tuning_od_set_sram_data(uint32_t map_id,
	struct mtk_oddmr_od_tuning_sram *tuning_data)
{
	ODDMRAPI_LOG("+\n");
	/* B:0-bit1, G:1-bit2, R:2-bit3*/
	if (map_id >= OD_TABLE_B_SRAM1_START && map_id <= OD_TABLE_B_SRAM1_END) {
		tuning_data->channel = 0;
		tuning_data->sram = 1;
		tuning_data->idx = map_id - OD_TABLE_B_SRAM1_START;
	} else if (map_id >= OD_TABLE_B_SRAM2_START && map_id <= OD_TABLE_B_SRAM2_END) {
		tuning_data->channel = 0;
		tuning_data->sram = 2;
		tuning_data->idx = map_id - OD_TABLE_B_SRAM2_START;
	} else if (map_id >= OD_TABLE_B_SRAM3_START && map_id <= OD_TABLE_B_SRAM3_END) {
		tuning_data->channel = 0;
		tuning_data->sram = 3;
		tuning_data->idx = map_id - OD_TABLE_B_SRAM3_START;
	} else if (map_id >= OD_TABLE_B_SRAM4_START && map_id <= OD_TABLE_B_SRAM4_END) {
		tuning_data->channel = 0;
		tuning_data->sram = 4;
		tuning_data->idx = map_id - OD_TABLE_B_SRAM4_START;
	} else if (map_id >= OD_TABLE_G_SRAM1_START && map_id <= OD_TABLE_G_SRAM1_END) {
		tuning_data->channel = 1;
		tuning_data->sram = 1;
		tuning_data->idx = map_id - OD_TABLE_G_SRAM1_START;
	} else if (map_id >= OD_TABLE_G_SRAM2_START && map_id <= OD_TABLE_G_SRAM2_END) {
		tuning_data->channel = 1;
		tuning_data->sram = 2;
		tuning_data->idx = map_id - OD_TABLE_G_SRAM2_START;
	} else if (map_id >= OD_TABLE_G_SRAM3_START && map_id <= OD_TABLE_G_SRAM3_END) {
		tuning_data->channel = 1;
		tuning_data->sram = 3;
		tuning_data->idx = map_id - OD_TABLE_G_SRAM3_START;
	} else if (map_id >= OD_TABLE_G_SRAM4_START && map_id <= OD_TABLE_G_SRAM4_END) {
		tuning_data->channel = 1;
		tuning_data->sram = 4;
		tuning_data->idx = map_id - OD_TABLE_G_SRAM4_START;
	} else if (map_id >= OD_TABLE_R_SRAM1_START && map_id <= OD_TABLE_R_SRAM1_END) {
		tuning_data->channel = 2;
		tuning_data->sram = 1;
		tuning_data->idx = map_id - OD_TABLE_R_SRAM1_START;
	} else if (map_id >= OD_TABLE_R_SRAM2_START && map_id <= OD_TABLE_R_SRAM2_END) {
		tuning_data->channel = 2;
		tuning_data->sram = 2;
		tuning_data->idx = map_id - OD_TABLE_R_SRAM2_START;
	} else if (map_id >= OD_TABLE_R_SRAM3_START && map_id <= OD_TABLE_R_SRAM3_END) {
		tuning_data->channel = 2;
		tuning_data->sram = 3;
		tuning_data->idx = map_id - OD_TABLE_R_SRAM3_START;
	} else if (map_id >= OD_TABLE_R_SRAM4_START && map_id <= OD_TABLE_R_SRAM4_END) {
		tuning_data->channel = 2;
		tuning_data->sram = 4;
		tuning_data->idx = map_id - OD_TABLE_R_SRAM4_START;
	} else {
		ODDMRFLOW_LOG("map_id 0x%x outof bound\n", map_id);
		return -EFAULT;
	}
	return 0;
}

static int mtk_oddmr_od_sram_read(struct mtk_ddp_comp *comp, int table_idx,
			struct mtk_oddmr_sw_reg *sw_reg, struct mtk_oddmr_od_param *pparam)
{
	struct mtk_oddmr_od_table *table;
	uint8_t *raw_table;
	uint32_t table_size, map_id, *val;
	int idx;
	struct mtk_oddmr_od_tuning_sram tuning_data = {0};

	ODDMRAPI_LOG("+\n");
	if (!IS_TABLE_VALID(table_idx, pparam->valid_table)) {
		ODDMRFLOW_LOG("table %d is invalid\n", table_idx);
		return -EFAULT;
	}
	table = pparam->od_tables[table_idx];
	raw_table = table->raw_table.value;
	table_size = table->raw_table.size;

	map_id = (sw_reg->reg & 0xFFFF) / 4;
	val = &sw_reg->val;
	idx = map_id - OD_TABLE_B_SRAM1_START;
	if (idx >= table_size) {
		ODDMRFLOW_LOG("table%d idx %d outof size %d\n", table_idx, idx, table_size);
		return -EFAULT;
	}
	mtk_oddmr_tuning_od_set_sram_data(map_id, &tuning_data);
	mtk_oddmr_od_tuning_read_sram(comp, &tuning_data);
	*val = tuning_data.value;
	ODDMRAPI_LOG("map_id 0x%x table_idx %d, idx %d val %u\n", map_id, table_idx, idx, *val);
	return 0;
}

static int mtk_oddmr_od_sram_write(struct mtk_ddp_comp *comp, int table_idx,
			struct mtk_oddmr_sw_reg *sw_reg, struct mtk_oddmr_od_param *pparam)
{
	struct mtk_oddmr_od_table *table;
	uint8_t *raw_table;
	uint32_t table_size, map_id, val;
	int idx, ret = 0;
	struct mtk_oddmr_od_tuning_sram tuning_data = {0};

	ODDMRAPI_LOG("+\n");
	if (!IS_TABLE_VALID(table_idx, pparam->valid_table)) {
		ODDMRFLOW_LOG("table %d is invalid\n", table_idx);
		return -EFAULT;
	}
	table = pparam->od_tables[table_idx];
	raw_table = table->raw_table.value;
	table_size = table->raw_table.size;

	map_id = (sw_reg->reg & 0xFFFF) / 4;
	val = sw_reg->val;
	idx = map_id - OD_TABLE_B_SRAM1_START;
	if (idx >= table_size) {
		ODDMRFLOW_LOG("table%d idx %d outof size %d\n", table_idx, idx, table_size);
		return -EFAULT;
	}
	//raw_table[idx] = val;
	mtk_oddmr_tuning_od_set_sram_data(map_id, &tuning_data);
	tuning_data.value = val;

	ret = mtk_crtc_user_cmd(&comp->mtk_crtc->base, comp,
		ODDMR_CMD_OD_TUNING_WRITE_SRAM, &tuning_data);
	if (ret == 1)
		ret = -EFAULT;
	ODDMRAPI_LOG("ret %d map_id:0x%x(%u,%u,%u,%u)\n", ret, map_id,
		tuning_data.channel, tuning_data.sram, tuning_data.idx, tuning_data.value);
	return ret;
}

static int mtk_oddmr_od_status_read(struct mtk_ddp_comp *comp, int table_idx,
			struct mtk_oddmr_sw_reg *sw_reg, struct mtk_oddmr_timing *timing)
{
	uint32_t map_id, *val;
	int ret = 0;

	ODDMRAPI_LOG("+\n");
	map_id = (sw_reg->reg & 0xFFFF) / 4;
	val = &sw_reg->val;
	switch (map_id) {
	case OD_CURRENT_TABLE:
		*val = table_idx;
		break;
	case OD_CURRENT_BL:
		*val = timing->bl_level;
		break;
	case OD_CURRENT_FPS:
		*val = timing->vrefresh;
		break;
	case OD_CURRENT_HDISPLAY:
		*val = timing->hdisplay;
		break;
	case OD_CURRENT_VDISPLAY:
		*val = timing->vdisplay;
		break;
	default:
		ret = -EFAULT;
		break;
	}
	ODDMRAPI_LOG("map_id 0x%x, %d\n", map_id, *val);
	return ret;
}

static int mtk_oddmr_od_read_sw_reg(struct mtk_ddp_comp *comp, void *data,
			struct mtk_oddmr_od_param *pparam)
{
	int ret, table_idx, tmp_sram_idx;
	struct mtk_oddmr_sw_reg *sw_reg = NULL;
	uint32_t map_id;
	struct mtk_disp_oddmr *oddmr_data;
	bool od_en;

	ODDMRAPI_LOG("+\n");
	if (!comp || !data || pparam == NULL) {
		ODDMRFLOW_LOG("params is invalid\n");
		return -EINVAL;
	}
	oddmr_data = comp_to_oddmr(comp);
	mutex_lock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
	od_en = oddmr_data->od_data.od_enable && !comp->mtk_crtc->sec_on;
	mutex_unlock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
	if (!od_en) {
		ODDMRFLOW_LOG("od not enabled\n");
		return -1;
	}

	sw_reg = (struct mtk_oddmr_sw_reg *)data;
	tmp_sram_idx = oddmr_data->od_data.od_sram_read_sel;
	table_idx = oddmr_data->od_data.od_dram_sel[oddmr_data->od_data.od_sram_table_idx[!!tmp_sram_idx]];
	if (!IS_TABLE_VALID(table_idx, pparam->valid_table)) {
		ODDMRFLOW_LOG("table %d is invalid\n", table_idx);
		return -EFAULT;
	}
	map_id = (sw_reg->reg & 0xFFFF) / 4;
	if (map_id >= OD_TABLE_B_SRAM1_START && map_id <= OD_TABLE_R_SRAM4_END)
		ret = mtk_oddmr_od_sram_read(comp, table_idx, sw_reg, pparam);
	else if (map_id <= OD_CURRENT_VDISPLAY)
		ret = mtk_oddmr_od_status_read(comp, table_idx, sw_reg, &oddmr_data->primary_data->current_timing);
	else
		ret = mtk_oddmr_od_tuning_read(comp, table_idx, sw_reg, pparam);
	ODDMRFLOW_LOG("reg 0x%x 0x%x+\n", sw_reg->reg, sw_reg->val);
	return ret;
}

static int mtk_oddmr_od_write_sw_reg(struct mtk_ddp_comp *comp, void *data,
			struct mtk_oddmr_od_param *pparam)
{
	int ret, table_idx, tmp_sram_idx;
	struct mtk_oddmr_sw_reg *sw_reg = NULL;
	uint32_t map_id;
	struct mtk_disp_oddmr *oddmr_data;
	bool od_en;

	ODDMRAPI_LOG("+\n");
	if (!comp || !data || pparam == NULL) {
		ODDMRFLOW_LOG("params is invalid\n");
		return -EINVAL;
	}
	oddmr_data = comp_to_oddmr(comp);
	mutex_lock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
	od_en = oddmr_data->od_data.od_enable && !comp->mtk_crtc->sec_on;
	mutex_unlock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
	if (!od_en) {
		ODDMRFLOW_LOG("od not enabled\n");
		return -1;
	}
	sw_reg = (struct mtk_oddmr_sw_reg *)data;
	ODDMRFLOW_LOG("reg 0x%x val 0x%x+\n", sw_reg->reg, sw_reg->val);
	tmp_sram_idx = oddmr_data->od_data.od_sram_read_sel;
	table_idx = oddmr_data->od_data.od_dram_sel[oddmr_data->od_data.od_sram_table_idx[!!tmp_sram_idx]];
	if (!IS_TABLE_VALID(table_idx, pparam->valid_table)) {
		ODDMRFLOW_LOG("table %d is invalid\n", table_idx);
		return -EFAULT;
	}
	map_id = (sw_reg->reg & 0xFFFF) / 4;
	if (map_id >= OD_TABLE_B_SRAM1_START && map_id <= OD_TABLE_R_SRAM4_END)
		ret = mtk_oddmr_od_sram_write(comp, table_idx, sw_reg, pparam);
	else
		ret = mtk_oddmr_od_tuning_write(comp, table_idx, sw_reg, pparam);
	return ret;
}


/* Allocate tuning buffer. */
static int mtk_oddmr_od_adl_tuning_alloc(struct mtk_disp_od_primary *od_primary)
{
	struct mtk_oddmr_od_param *od_param = &od_primary->od_param;
	struct mtk_oddmr_od_basic_info *od_basic_info = &od_param->od_basic_info;
	struct mtk_oddmr_od_adl_basic_info *adl_basic_info = &od_param->adl_basic_info;
	struct mtk_oddmr_od_tuning_param *tuning_param = &od_primary->od_tuning_param;
	uint32_t n = 0;
	uint32_t pq_cnt = od_basic_info->basic_pq.counts;
	uint32_t fps_cnt = adl_basic_info->fps_nodes.count;
	uint32_t fps_alpha_cnt = adl_basic_info->fps_alphas.count;
	uint32_t dbv_cnt = adl_basic_info->dbv_nodes.count;
	uint32_t dbv_alpha_cnt = adl_basic_info->dbv_alphas.count;
	ktime_t time_diff;

	ODDMRAPI_LOG("+\n");
	time_diff = ktime_get();
	n += 7; /* additional info for tuning */
	n += sizeof(struct mtk_oddmr_od_basic_param)  / sizeof(uint32_t); /* basic_param */
	n += sizeof(struct mtk_oddmr_od_basic_param2) / sizeof(uint32_t); /* basic_param2 */
	tuning_param->start_pq = n + 1; //start of pq regs
	n += 1 + pq_cnt * 2; /* basic_pq */
	tuning_param->len_pq = n - tuning_param->start_pq;
	n += 1; /* adl_offset */
	n += 1 + fps_cnt; /* fps_nodes */
	tuning_param->start_fps_alpha = n + 1; //start of fps_alphas
	n += 1 + fps_alpha_cnt * 2; /* fps_alphas */
	n += 1 + dbv_cnt; /* dbv_nodes */
	n += dbv_cnt * 3; /* remap/multiframe/self_refresh */
	tuning_param->start_dbv_alpha = n + 1; //start of dbv_alphas
	n += 1 + dbv_alpha_cnt * 2; /* dbv_alphas */
	tuning_param->start_adlr = n; //start of adl read
	n += 289 * 16 * 4 / 4; /* 4 adl read sram, each 289 * 16 uint8_t */
	tuning_param->start_adlw = n; //start of adl write
	n += 289 * 16 * 4 / 4; /* 4 adl write sram, each 289 * 16 uint8_t */

	tuning_param->buf = kcalloc(n, sizeof(uint32_t), GFP_KERNEL);
	if (tuning_param->buf == NULL) {
		PCPR_ERR("%s fail kcalloc size for tuning: %d u32\n", __func__, n);
		return -ENOMEM;
	}
	tuning_param->buf_size = n * sizeof(uint32_t);
	time_diff = div_u64(ktime_get() - time_diff, 1000); //us
	ODDMRAPI_LOG("- size %d, %lld us\n", n, time_diff);
	return 0;
}

/* Copy od_param to tuning buffer. Read 4 srams to tuning buffer. */
static int mtk_oddmr_od_adl_tuning_read(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_disp_od_primary *od_primary = &oddmr_data->primary_data->od_primary;
	struct mtk_oddmr_od_param *od_param = &od_primary->od_param;
	struct mtk_oddmr_od_basic_info *od_basic_info = &od_param->od_basic_info;
	struct mtk_oddmr_od_adl_basic_info *adl_basic_info = &od_param->adl_basic_info;
	struct mtk_oddmr_od_tuning_param *tuning_param = &od_primary->od_tuning_param;
	uint32_t *p32 = NULL;
	uint8_t *p8 = NULL;
	int ret = 0;
	uint32_t pq_cnt = od_basic_info->basic_pq.counts;
	uint32_t fps_cnt = adl_basic_info->fps_nodes.count;
	uint32_t fps_alpha_cnt = adl_basic_info->fps_alphas.count;
	uint32_t dbv_cnt = adl_basic_info->dbv_nodes.count;
	uint32_t dbv_alpha_cnt = adl_basic_info->dbv_alphas.count;
	ktime_t time_diff;

	ODDMRAPI_LOG("+\n");
	time_diff = ktime_get();
	p32 = tuning_param->buf;
	/* additional info for tuning */
	*p32++ = oddmr_data->od_data.od_cur_bl_level;
	*p32++ = oddmr_data->od_data.od_cur_vrefresh;
	*p32++ = pq_cnt;
	*p32++ = fps_cnt;
	*p32++ = fps_alpha_cnt;
	*p32++ = dbv_cnt;
	*p32++ = dbv_alpha_cnt;

	/* basic_param and basic_param2 */
	memcpy(p32, &od_basic_info->basic_param, sizeof(struct mtk_oddmr_od_basic_param));
	p32 += sizeof(struct mtk_oddmr_od_basic_param) / sizeof(uint32_t);
	memcpy(p32, &od_basic_info->basic_param2, sizeof(struct mtk_oddmr_od_basic_param2));
	p32 += sizeof(struct mtk_oddmr_od_basic_param2) / sizeof(uint32_t);

	/* basic_pq: counts then param array */
	*p32++ = pq_cnt;
	if (pq_cnt && od_basic_info->basic_pq.param)
		memcpy(p32, od_basic_info->basic_pq.param, pq_cnt * sizeof(struct mtk_oddmr_pq_pair));
	p32 += pq_cnt * 2;

	/* adl_basic_info */
	*p32++ = adl_basic_info->adl_offset;

	*p32++ = fps_cnt;
	if (adl_basic_info->fps_nodes.node)
		memcpy(p32, adl_basic_info->fps_nodes.node, fps_cnt * sizeof(uint32_t));
	p32 += fps_cnt;

	*p32++ = fps_alpha_cnt;
	if (adl_basic_info->fps_alphas.node)
		memcpy(p32, adl_basic_info->fps_alphas.node, fps_alpha_cnt * sizeof(uint32_t));
	p32 += fps_alpha_cnt;
	if (adl_basic_info->fps_alphas.value)
		memcpy(p32, adl_basic_info->fps_alphas.value, fps_alpha_cnt * sizeof(uint32_t));
	p32 += fps_alpha_cnt;

	*p32++ = dbv_cnt;
	if (adl_basic_info->dbv_nodes.node)
		memcpy(p32, adl_basic_info->dbv_nodes.node, dbv_cnt * sizeof(uint32_t));
	p32 += dbv_cnt;
	if (adl_basic_info->remap_offset)
		memcpy(p32, adl_basic_info->remap_offset, dbv_cnt * sizeof(uint32_t));
	p32 += dbv_cnt;
	if (adl_basic_info->multiframe_cnt)
		memcpy(p32, adl_basic_info->multiframe_cnt, dbv_cnt * sizeof(uint32_t));
	p32 += dbv_cnt;
	if (adl_basic_info->self_refresh_cnt)
		memcpy(p32, adl_basic_info->self_refresh_cnt, dbv_cnt * sizeof(uint32_t));
	p32 += dbv_cnt;

	*p32++ = dbv_alpha_cnt;
	if (adl_basic_info->dbv_alphas.node)
		memcpy(p32, adl_basic_info->dbv_alphas.node, dbv_alpha_cnt * sizeof(uint32_t));
	p32 += dbv_alpha_cnt;
	if (adl_basic_info->dbv_alphas.value)
		memcpy(p32, adl_basic_info->dbv_alphas.value, dbv_alpha_cnt * sizeof(uint32_t));
	p32 += dbv_alpha_cnt;

	/* adl tables */
	mtk_oddmr_od_adl_idx(od_primary, tuning_param->od_2nd,
		tuning_param->sw_fps, tuning_param->dbv_param);
	p8 = (uint8_t *)(tuning_param->buf + tuning_param->start_adlr); //1st OD
	memset(p8, 0, 289 * 16 * 4);
	ret = mtk_oddmr_od_adl_sram_dump(comp, false);
	time_diff = div_u64(ktime_get() - time_diff, 1000); //us
	ODDMRAPI_LOG("- %lld us\n", time_diff);
	return ret;
}

/*
 * Request applying tuning buffer to od_param and updating hw config.
 */
static int mtk_oddmr_od_apply_tuning_buffer(struct mtk_ddp_comp *comp, void *data,
			struct mtk_oddmr_od_param *pparam)
{
	struct mtk_disp_oddmr *oddmr_data;
	bool od_en;

	ODDMRAPI_LOG("+\n");
	if (!comp || pparam == NULL) {
		PCPR_ERR("%s, params is invalid\n", __func__);
		return -EINVAL;
	}
	oddmr_data = comp_to_oddmr(comp);
	if (oddmr_data->data->od_version < MTK_OD_V4) {
		PCPR_ERR("%s, not support\n", __func__);
		return -1;
	}
	mutex_lock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
	od_en = oddmr_data->od_data.od_enable && !comp->mtk_crtc->sec_on;
	mutex_unlock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
	if (!od_en) {
		PCPR_ERR("%s, od not enabled\n", __func__);
		return -1;
	}

	atomic_set(&oddmr_data->primary_data->od_primary.od_tuning_apply, 1);
	drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, comp->mtk_crtc->base.dev);
	return 0;
}

/*
 * Given startField and length, copy the given sw regs into the tuning buffer.
 */
static int mtk_oddmr_od_set_tuning_fields(struct mtk_ddp_comp *comp, void *data,
			struct mtk_oddmr_od_param *pparam)
{
	int i;
	struct mtk_oddmr_od_tuning_info *in = NULL;
	struct mtk_oddmr_od_tuning_param *tuning_param = NULL;
	struct mtk_disp_oddmr *oddmr_data;
	bool od_en;
	ktime_t time_diff;
	uint32_t *ptmp;

	ODDMRAPI_LOG("+\n");
	if (!comp || !data || pparam == NULL) {
		PCPR_ERR("%s, params is invalid\n", __func__);
		return -EINVAL;
	}
	oddmr_data = comp_to_oddmr(comp);
	if (oddmr_data->data->od_version < MTK_OD_V4) {
		PCPR_ERR("%s, not support\n", __func__);
		return -1;
	}
	mutex_lock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
	od_en = oddmr_data->od_data.od_enable && !comp->mtk_crtc->sec_on;
	mutex_unlock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
	if (!od_en) {
		PCPR_ERR("%s, od not enabled\n", __func__);
		return -1;
	}

	time_diff = ktime_get();
	in = (struct mtk_oddmr_od_tuning_info *)data;
	tuning_param = &oddmr_data->primary_data->od_primary.od_tuning_param;

	mutex_lock(&oddmr_data->primary_data->od_primary.od_tuning_lock);
	if (tuning_param->buf == NULL) {
		mutex_unlock(&oddmr_data->primary_data->od_primary.od_tuning_lock);
		PCPR_ERR("%s tuning buf not allocated\n", __func__);
		return -ENOMEM;
	}
	ODDMRFLOW_LOG("startField %d u8, length %d u32, tuning buf_size %d u8\n",
		in->startField, in->length, tuning_param->buf_size);
	if (in->startField < 0 || in->length <= 0 ||
		in->startField >= tuning_param->buf_size ||
		in->length > (tuning_param->buf_size - in->startField) / (int)sizeof(uint32_t)) {
		mutex_unlock(&oddmr_data->primary_data->od_primary.od_tuning_lock);
		PCPR_ERR("%s: oob startField %d u8, length %d u32, tuning buf_size %d u8\n",
			__func__, in->startField, in->length, tuning_param->buf_size);
		return -EINVAL;
	}
	ODDMRFLOW_LOG("start_pq %d, len_pq %d(u32)\n",
		tuning_param->start_pq, tuning_param->len_pq);
	ODDMRFLOW_LOG("start_fps_alpha %d, start_dbv_alpha %d (u32)\n",
		tuning_param->start_fps_alpha, tuning_param->start_dbv_alpha);
	ODDMRFLOW_LOG("start_adlr %d, start_adlw %d (u32)\n",
		tuning_param->start_adlr, tuning_param->start_adlw);
	ODDMRFLOW_LOG("od_2nd %d, sw_fps %d, dbv_param %d %d %d\n",
		tuning_param->od_2nd, tuning_param->sw_fps, tuning_param->dbv_param.index_l,
		tuning_param->dbv_param.index_h, tuning_param->dbv_param.alpha);
	if (copy_from_user((uint8_t *)tuning_param->buf + in->startField,
		in->buf, in->length * sizeof(uint32_t))) {
		mutex_unlock(&oddmr_data->primary_data->od_primary.od_tuning_lock);
		PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
		return -EFAULT;
	}

	ptmp = (uint32_t *)((uint8_t *)tuning_param->buf + in->startField);
	if (in->length < 8) {
		for (i = 0; i < in->length; i++)
			ODDMRLOW_LOG("%4d: 0x%08x\n", in->startField / sizeof(uint32_t) + i, ptmp[i]);
	} else {
		for (i = 0; i < 4; i++)
			ODDMRLOW_LOG("%4d: 0x%08x\n", in->startField / sizeof(uint32_t) + i, ptmp[i]);
		for (i = in->length - 4; i < in->length; i++)
			ODDMRLOW_LOG("%4d: 0x%08x\n", in->startField / sizeof(uint32_t) + i, ptmp[i]);
	}
	mutex_unlock(&oddmr_data->primary_data->od_primary.od_tuning_lock);

	time_diff = div_u64(ktime_get() - time_diff, 1000); //us
	ODDMRAPI_LOG("- %lld us\n", time_diff);
	return 0;
}

/*
 * Allocate tuning buffer if not exist.
 * Copy current od_param to tuning buffer. Read 4 srams to tuning buffer.
 * Given startField and length, return the sw regs from the tuning buffer.
 */
static int mtk_oddmr_od_get_tuning_fields(struct mtk_ddp_comp *comp, void *data,
			struct mtk_oddmr_od_param *pparam)
{
	int i, ret;
	struct mtk_oddmr_od_tuning_info *out = NULL;
	struct mtk_oddmr_od_tuning_param *tuning_param = NULL;
	struct mtk_disp_oddmr *oddmr_data;
	bool od_en;
	ktime_t time_diff;
	uint32_t *ptmp;

	ODDMRAPI_LOG("+\n");
	if (!comp || !data || pparam == NULL) {
		PCPR_ERR("%s, params is invalid\n", __func__);
		return -EINVAL;
	}
	oddmr_data = comp_to_oddmr(comp);
	if (oddmr_data->data->od_version < MTK_OD_V4) {
		PCPR_ERR("%s, not support\n", __func__);
		return -1;
	}
	mutex_lock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
	od_en = oddmr_data->od_data.od_enable && !comp->mtk_crtc->sec_on;
	mutex_unlock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
	if (!od_en) {
		PCPR_ERR("%s, od not enabled\n", __func__);
		return -1;
	}

	time_diff = ktime_get();
	out = (struct mtk_oddmr_od_tuning_info *)data;
	tuning_param = &oddmr_data->primary_data->od_primary.od_tuning_param;

	mutex_lock(&oddmr_data->primary_data->od_primary.od_tuning_lock);
	if (tuning_param->buf == NULL) {
		ret = mtk_oddmr_od_adl_tuning_alloc(&oddmr_data->primary_data->od_primary);
		if (ret < 0) {
			mutex_unlock(&oddmr_data->primary_data->od_primary.od_tuning_lock);
			return ret;
		}
	}
	ODDMRFLOW_LOG("startField %d u8, length %d u32, tuning buf_size %d u8\n",
		out->startField, out->length, tuning_param->buf_size);
	if (out->startField < 0 || out->length <= 0 ||
		out->startField >= tuning_param->buf_size ||
		out->length > (tuning_param->buf_size - out->startField) / (int)sizeof(uint32_t)) {
		mutex_unlock(&oddmr_data->primary_data->od_primary.od_tuning_lock);
		PCPR_ERR("%s: oob startField %d u8, length %d u32, tuning buf_size %d u8\n",
			__func__, out->startField, out->length, tuning_param->buf_size);
		return -EINVAL;
	}

	ODDMRFLOW_LOG("start_pq %d, len_pq %d(u32)\n",
		tuning_param->start_pq, tuning_param->len_pq);
	ODDMRFLOW_LOG("start_fps_alpha %d, start_dbv_alpha %d (u32)\n",
		tuning_param->start_fps_alpha, tuning_param->start_dbv_alpha);
	ODDMRFLOW_LOG("start_adlr %d, start_adlw %d (u32)\n",
		tuning_param->start_adlr, tuning_param->start_adlw);
	ODDMRFLOW_LOG("od_2nd %d, sw_fps %d, dbv_param %d %d %d\n",
		tuning_param->od_2nd, tuning_param->sw_fps, tuning_param->dbv_param.index_l,
		tuning_param->dbv_param.index_h, tuning_param->dbv_param.alpha);
	ret = mtk_oddmr_od_adl_tuning_read(comp);
	if (ret < 0) {
		mutex_unlock(&oddmr_data->primary_data->od_primary.od_tuning_lock);
		PCPR_ERR("%s: tuning_read failed %d\n", __func__, ret);
		return ret;
	}
	if (copy_to_user(out->buf,
		(uint8_t *)tuning_param->buf + out->startField, out->length * sizeof(uint32_t))) {
		mutex_unlock(&oddmr_data->primary_data->od_primary.od_tuning_lock);
		PCPR_ERR("%s:%d, copy_to_user fail\n", __func__, __LINE__);
		return -EFAULT;
	}

	ptmp = (uint32_t *)((uint8_t *)tuning_param->buf + out->startField);
	if (out->length < 8) {
		for (i = 0; i < out->length; i++)
			ODDMRLOW_LOG("%4d: 0x%08x\n", out->startField / sizeof(uint32_t) + i, ptmp[i]);
	} else {
		for (i = 0; i < 4; i++)
			ODDMRLOW_LOG("%4d: 0x%08x\n", out->startField / sizeof(uint32_t) + i, ptmp[i]);
		for (i = out->length - 4; i < out->length; i++)
			ODDMRLOW_LOG("%4d: 0x%08x\n", out->startField / sizeof(uint32_t) + i, ptmp[i]);
	}
	mutex_unlock(&oddmr_data->primary_data->od_primary.od_tuning_lock);

	time_diff = div_u64(ktime_get() - time_diff, 1000); //us
	ODDMRAPI_LOG("- %lld us\n", time_diff);
	return 0;
}

static int disp_oddmr_act_od_load_param(struct mtk_ddp_comp *comp, void *data)
{
	int ret;
	struct mtk_drm_oddmr_param *param = data;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	bool od_support = oddmr_data->primary_data->od_support;

	ODDMRAPI_LOG("+\n");
	if (param == NULL) {
		ODDMRFLOW_LOG("param is NULL\n");
		return -EINVAL;
	}
	ret = 0;
	switch (param->head_id >> 24) {
	case ODDMR_OD_BASIC_INFO:
	case ODDMR_OD_TABLE:
		if (!od_support) {
			ODDMRFLOW_LOG("od not support\n");
			ret = -1;
		}
		break;
	case ODDMR_1ST_OD_TABLE:
		if (!od_support) {
			ODDMRFLOW_LOG("od not support\n");
			ret = -1;
		}
		break;
	case ODDMR_2ST_OD_TABLE:
		if (!od_support) {
			ODDMRFLOW_LOG("od not support\n");
			ret = -1;
		}
		break;
	default:
		ret = -EFAULT;
		break;
	}
	if (ret < 0)
		return ret;
	/*
	 * If any section is loaded, set all to loading,
	 * set loading done in init to support partial loading.
	 */
	mutex_lock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
	ret = mtk_oddmr_load_param(oddmr_data, data);
	mutex_unlock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
	return ret;
}

void mtk_oddmr_odr_get_status(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	const u16 reg_jump = CMDQ_THR_SPR_IDX1;
	const u16 var1 = CMDQ_THR_SPR_IDX2;
	struct cmdq_operand lop, rop;
	u32 inst_condi_jump;
	u64 *inst, jump_pa;

	ODDMRAPI_LOG("+\n");
	/* 1. get od status */
	lop.reg = true;
	lop.idx = CMDQ_THR_SPR_IDX2;
	rop.reg = false;
	rop.value = 1;

	if (oddmr_data->data->od_version >= MTK_OD_V2)
		cmdq_pkt_read(handle, NULL,
					comp->regs_pa + MT6991_DISP_ODDMR_OD_CTRL_EN, var1);
	else
		cmdq_pkt_read(handle, NULL,
					comp->regs_pa + DISP_ODDMR_OD_CTRL_EN, var1);
	cmdq_pkt_logic_command(handle, CMDQ_LOGIC_AND, var1, &lop, &rop);
	/* 2. read odr cnts if od is enabled */
	lop.reg = true;
	lop.idx = CMDQ_THR_SPR_IDX2;
	rop.reg = false;
	rop.value = 1;

	/*mark condition jump */
	inst_condi_jump = handle->cmd_buf_size;
	cmdq_pkt_assign_command(handle, reg_jump, 0);

	cmdq_pkt_cond_jump_abs(handle, reg_jump, &lop, &rop,
		CMDQ_NOT_EQUAL);

	/* if condition false, here is nop jump, od enable */
	{
		if (oddmr_data->data->od_version >= MTK_OD_V2) {
			cmdq_pkt_mem_move(handle, NULL, comp->regs_pa + MT6991_DISP_ODDMR_UDMA_R_CTRL84_0,
				comp->regs_pa + DISP_ODDMR_ODR_H,
				CMDQ_THR_SPR_IDX3);
			cmdq_pkt_mem_move(handle, NULL, comp->regs_pa + MT6991_DISP_ODDMR_UDMA_R_CTRL86_0,
				comp->regs_pa + DISP_ODDMR_ODR_V,
				CMDQ_THR_SPR_IDX3);
		} else {
			cmdq_pkt_mem_move(handle, NULL, comp->regs_pa + DISP_ODDMR_UDMA_R_CTRL84_0,
				comp->regs_pa + DISP_ODDMR_ODR_H,
				CMDQ_THR_SPR_IDX3);
			cmdq_pkt_mem_move(handle, NULL, comp->regs_pa + DISP_ODDMR_UDMA_R_CTRL86_0,
				comp->regs_pa + DISP_ODDMR_ODR_V,
				CMDQ_THR_SPR_IDX3);
		}
	}

	/* end condition */
	inst = cmdq_pkt_get_va_by_offset(handle, inst_condi_jump);
	jump_pa = cmdq_pkt_get_pa_by_offset(handle,
				handle->cmd_buf_size);
	*inst = *inst | CMDQ_REG_SHIFT_ADDR(jump_pa);
}

void mtk_oddmr_ddren(struct cmdq_pkt *cmdq_handle,
	struct drm_crtc *crtc, int en)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	unsigned long crtc_id = (unsigned long)drm_crtc_index(crtc);
	struct mtk_ddp_comp *comp;
	const u16 reg_jump = CMDQ_THR_SPR_IDX1;
	const u16 var1 = CMDQ_THR_SPR_IDX2;
	struct cmdq_operand lop, rop;
	u32 inst_condi_jump;
	u64 *inst, jump_pa;
	resource_size_t pa;
	unsigned int mmsys_sodi_req_mask, sodi_req_sel_val_sw;

	if (priv->data->mmsys_id != MMSYS_MT6985 || g_oddmr_ddren == false)
		return;
	if (crtc_id != 0)
		return;
	comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ODDMR, 0);
	if (!comp)
		return;
	mmsys_sodi_req_mask = 0xF4;
	sodi_req_sel_val_sw = 0x4100;
	pa = 0x14013000;
	if (comp)
		pa = comp->regs_pa;
	if (en) {
		/* 1. get od status */
		lop.reg = true;
		lop.idx = CMDQ_THR_SPR_IDX2;
		rop.reg = false;
		rop.value = 1;
		cmdq_pkt_read(cmdq_handle, NULL,
					pa + DISP_ODDMR_OD_CTRL_EN, var1);
		cmdq_pkt_logic_command(cmdq_handle, CMDQ_LOGIC_AND, var1, &lop, &rop);
		/* 2. set ddren if od is enabled*/
		lop.reg = true;
		lop.idx = CMDQ_THR_SPR_IDX2;
		rop.reg = false;
		rop.value = 1;

		/*mark condition jump */
		inst_condi_jump = cmdq_handle->cmd_buf_size;
		cmdq_pkt_assign_command(cmdq_handle, reg_jump, 0);

		cmdq_pkt_cond_jump_abs(cmdq_handle, reg_jump, &lop, &rop,
			CMDQ_NOT_EQUAL);

		/* if condition false, will jump here */
		{
			cmdq_pkt_write(cmdq_handle, mtk_crtc->gce_obj.base,
				mtk_crtc->config_regs_pa + mmsys_sodi_req_mask,
				sodi_req_sel_val_sw, sodi_req_sel_val_sw);
		}

		/* if condition true, will jump curreent postzion */
		inst = cmdq_pkt_get_va_by_offset(cmdq_handle,  inst_condi_jump);
		jump_pa = cmdq_pkt_get_pa_by_offset(cmdq_handle,
					cmdq_handle->cmd_buf_size);
		*inst = *inst | CMDQ_REG_SHIFT_ADDR(jump_pa);

	} else
		cmdq_pkt_write(cmdq_handle, mtk_crtc->gce_obj.base,
			mtk_crtc->config_regs_pa + mmsys_sodi_req_mask,
			0x4000, sodi_req_sel_val_sw);
}

/* OD MT6991 DDREN */
void mtk_oddmr_od_ddren_en(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, unsigned int en)
{
	GCE_COND_DECLARE;
	struct cmdq_operand lop, rop;
	const u16 var1 = CMDQ_THR_SPR_IDX2;
	const u16 var2 = 0;

	if (en == 1) {
		GCE_COND_ASSIGN(handle, CMDQ_THR_SPR_IDX1, CMDQ_GPR_R07);
		/* get od status */
		lop.reg = true;
		lop.idx = var1;
		rop.reg = false;
		rop.value = 1;
		cmdq_pkt_read(handle, NULL,
			comp->regs_pa + MT6991_DISP_ODDMR_OD_CTRL_EN, var1);
		cmdq_pkt_logic_command(handle, CMDQ_LOGIC_AND, var1, &lop, &rop);

		lop.reg = true;
		lop.idx = var1;
		rop.reg = false;
		rop.idx = var2;
		rop.value = 1;
		GCE_IF(lop, R_CMDQ_EQUAL, rop);
		/* condition true: OD enabled, enable OD ddren */
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + MT6991_DISP_ODDMR_REG_ODW_DDREN_CTRL, 4, ~0);
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + MT6991_DISP_ODDMR_REG_ODR_DDREN_CTRL, 4, ~0);
		GCE_FI;
	} else {
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + MT6991_DISP_ODDMR_REG_ODW_DDREN_CTRL, 9, ~0);
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + MT6991_DISP_ODDMR_REG_ODR_DDREN_CTRL, 9, ~0);
	}
}

void mtk_oddmr_od_sw_reset(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	GCE_COND_DECLARE;
	struct cmdq_operand lop, rop;
	const u16 var1 = CMDQ_THR_SPR_IDX2;
	const u16 var2 = 0;

	GCE_COND_ASSIGN(handle, CMDQ_THR_SPR_IDX1, CMDQ_GPR_R07);
	/* get od status */
	lop.reg = true;
	lop.idx = var1;
	rop.reg = false;
	rop.value = 1;
	cmdq_pkt_read(handle, NULL,
		comp->regs_pa + MT6991_DISP_ODDMR_OD_CTRL_EN, var1);
	cmdq_pkt_logic_command(handle, CMDQ_LOGIC_AND, var1, &lop, &rop);

	lop.reg = true;
	lop.idx = var1;
	rop.reg = false;
	rop.idx = var2;
	rop.value = 1;
	GCE_IF(lop, R_CMDQ_EQUAL, rop);
	/* condition true: OD enabled, sw reset */
	cmdq_pkt_write(handle, comp->cmdq_base,
		comp->regs_pa + MT6991_DISP_ODDMR_OD_SW_RESET, 0x200, ~0);
	cmdq_pkt_write(handle, comp->cmdq_base,
		comp->regs_pa + MT6991_DISP_ODDMR_OD_SW_RESET, 0, ~0);
	GCE_FI;
}

static void disp_oddmr_sof_handle(struct mtk_ddp_comp *comp)
{
	uint32_t weight[3] = {0};
	bool frame_req_trig;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	atomic_t *od_weight_trigger = &oddmr_data->primary_data->od_primary.od_weight_trigger;
	uint32_t od_fps_mode = oddmr_data->primary_data->od_primary.od_fps_mode;
	int ret = 0;
	int sram_idx, sram_table_idx, table_idx;

	ODDMRAPI_LOG("+\n");
	CRTC_MMP_EVENT_START(0, oddmr_sof_thread, 0, 0);
	CRTC_MMP_MARK(0, oddmr_sof_thread, atomic_read(od_weight_trigger), 0);
	if (oddmr_data->od_data.od_enable) {
		struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;
		/* 1. restore user weight */
		if (atomic_read(od_weight_trigger) > 0) {
			atomic_dec(od_weight_trigger);
			if (atomic_read(od_weight_trigger) == 0) {
				if (oddmr_data->data->od_version < MTK_OD_V4) {
					sram_idx = oddmr_data->od_data.od_sram_read_sel;
					sram_table_idx = oddmr_data->od_data.od_sram_table_idx[!!sram_idx];
					table_idx = oddmr_data->od_data.od_dram_sel[sram_table_idx];
					if (od_fps_mode == 1)
						mtk_oddmr_od_gain_lookup(comp,
							oddmr_data->primary_data->od_primary.od_content_timing.vrefresh,
							oddmr_data->primary_data->od_primary.od_content_timing.bl_level,
							table_idx, weight);
					else
						mtk_oddmr_od_gain_lookup(comp,
							oddmr_data->primary_data->current_timing.vrefresh,
							oddmr_data->primary_data->current_timing.bl_level,
							table_idx, weight);
					if (oddmr_data->data->od_version >= MTK_OD_V3)
						DDPMSG("OD weight restore: R %u G %u B %u (sram%d %d table%d)\n",
							weight[0], weight[1], weight[2],
							sram_idx, sram_table_idx, table_idx);
					else
						DDPMSG("OD weight restore: %u (sram%d %d table%d)\n",
							weight[1], sram_idx, sram_table_idx, table_idx);
				} else {
					weight[0] = 1; //all weights != 0
					DDPMSG("OD weight restore\n");
				}
				mtk_crtc_user_cmd(&comp->mtk_crtc->base,
					comp, ODDMR_CMD_OD_SET_WEIGHT, weight);
				CRTC_MMP_MARK(0, oddmr_sof_thread, weight[1], 1);
			}
		}
		/* 2. wait until near next frame te */
		frame_req_trig = (atomic_read(&oddmr_data->primary_data->frame_dirty) == 1);
		if (od_fps_mode == 1)
			oddmr_data->primary_data->od_primary.frame_dirty_last = frame_req_trig;

		if (priv->data->mmsys_id != MMSYS_MT6989) {
			if (oddmr_data->primary_data->od_primary.od_wait_time == 0) {
				uint32_t second = 1000000, eof;
				u16 fps = oddmr_data->primary_data->current_timing.vrefresh;

				if (fps <= 0)
					fps = 10;
				eof = 1 * second / fps;
				ODDMRLOW_LOG("fps: %u eof %u\n", fps, eof);

				atomic_set(&oddmr_data->primary_data->frame_dirty, 0);
				if (eof > 2000) {
					ret = wait_event_interruptible_timeout(oddmr_data->primary_data->frame_dirty_wq,
						atomic_read(&oddmr_data->primary_data->frame_dirty) == 1,
						usecs_to_jiffies(eof - 2000));
				}
			} else {
				ODDMRLOW_LOG("od_wait_time %u\n", oddmr_data->primary_data->od_primary.od_wait_time);
				atomic_set(&oddmr_data->primary_data->frame_dirty, 0);
				ret = wait_event_interruptible_timeout(oddmr_data->primary_data->frame_dirty_wq,
					atomic_read(&oddmr_data->primary_data->frame_dirty) == 1,
					msecs_to_jiffies(oddmr_data->primary_data->od_primary.od_wait_time));
			}
		} else {
			atomic_set(&oddmr_data->primary_data->frame_dirty, 0);
		}

		CRTC_MMP_MARK(0, oddmr_sof_thread, 0, 2);
		/* 3. check & trigger */
		ODDMRLOW_LOG("frame %d,weight_trigger%d, ret %d\n",
			frame_req_trig,atomic_read(od_weight_trigger), ret);
		if ((frame_req_trig && od_fps_mode == 0) ||
				atomic_read(od_weight_trigger)) {
			ODDMRLOW_LOG("%d,%d,%d\n",
				atomic_read(&oddmr_data->primary_data->frame_dirty),
				mtk_crtc_is_frame_trigger_mode(&comp->mtk_crtc->base),g_od_check_trigger);
			if (atomic_read(&oddmr_data->primary_data->frame_dirty) == 0 &&
				mtk_crtc_is_frame_trigger_mode(&comp->mtk_crtc->base) &&
				g_od_check_trigger != 2) {
				ODDMRLOW_LOG("check trigger\n");
				mtk_crtc_check_trigger(comp->mtk_crtc,
					!!g_od_check_trigger, true);
				CRTC_MMP_MARK(0, oddmr_sof_thread, 0, 3);
			}
		}
	}
	CRTC_MMP_EVENT_END(0, oddmr_sof_thread, 0, 0);
}

int disp_oddmr_sof_kthread(void *data)
{
	struct mtk_ddp_comp *comp = (struct mtk_ddp_comp *)data;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	int ret;
	uint32_t timeout, od_wait_time;
	ktime_t time_diff;

	while (!kthread_should_stop()) {
		if (atomic_read(&oddmr_data->primary_data->sof_irq_available) == 0) {
			//clear frame_dirty_last when od disabled
			if (oddmr_data->primary_data->od_primary.od_fps_mode == 1 && !oddmr_data->od_data.od_enable)
				oddmr_data->primary_data->od_primary.frame_dirty_last = false;
			//when od enabled and last frame is dirty, instant trigger when waiting sof timeout
			if (oddmr_data->primary_data->od_primary.od_fps_mode == 1 &&
					oddmr_data->od_data.od_enable &&
					oddmr_data->primary_data->od_primary.frame_dirty_last) {
				oddmr_data->primary_data->od_primary.frame_dirty_last = false;
				//subtracts the usleep time in disp_oddmr_sof_handle
				od_wait_time = oddmr_data->primary_data->od_primary.od_wait_time;
				time_diff = div_u64(ktime_get() - oddmr_data->primary_data->od_primary.sof_time,
					1000000); //ms
				ret = 0;
				//if od_wait_time <= time_diff, no waiting
				if (od_wait_time > time_diff) {
					timeout = od_wait_time - time_diff;
					ODDMRLOW_LOG(
						"wait_event_interruptible_timeout: sof_time %lld, wait_time %d, timeout %d\n",
						oddmr_data->primary_data->od_primary.sof_time, od_wait_time, timeout);
					ret = wait_event_interruptible_timeout(oddmr_data->primary_data->sof_irq_wq,
							atomic_read(&oddmr_data->primary_data->sof_irq_available) == 1,
							msecs_to_jiffies(timeout));
					ODDMRLOW_LOG("sof_irq_available = %d, ret = %d, waken up; od_enable %d\n",
							atomic_read(&oddmr_data->primary_data->sof_irq_available),
							ret, oddmr_data->od_data.od_enable);
				}
				if (ret == 0 && oddmr_data->od_data.od_enable) {
					//may change to disable when timeout
					mtk_crtc_check_trigger(comp->mtk_crtc, false, true);
					ODDMRLOW_LOG("instant trigger\n");
				}
				if (ret > 0)
					disp_oddmr_sof_handle(comp);
			} else {
				ODDMRLOW_LOG("wait_event_interruptible\n");
				ret = wait_event_interruptible(oddmr_data->primary_data->sof_irq_wq,
						atomic_read(&oddmr_data->primary_data->sof_irq_available) == 1);
				ODDMRLOW_LOG("sof_irq_available = 1, waken up, ret = %d\n", ret);
				if (ret == 0)
					disp_oddmr_sof_handle(comp);
			}
		} else
			ODDMRLOW_LOG("sof_irq_available already 1,ret = %d, skip\n", ret);
		atomic_set(&oddmr_data->primary_data->sof_irq_available, 0);
	}
	return 0;
}

#define	TAB_MSG_LEN	(OD_GAIN_MAX * 23 + 15)
static void mtk_oddmr_dump_od_table(struct mtk_ddp_comp *comp, int table_idx, bool dump_detail)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	struct mtk_oddmr_od_table *table = od_param->od_tables[table_idx];
	struct mtk_oddmr_od_table_basic_info *info = &table->table_basic_info;
	int i, len = 0, n = 0;
	char msg[TAB_MSG_LEN];

	DDPDUMP("OD Table%d: %ux%u, fps %u(%d-%d), dbv 0x%x(0x%x-0x%x)\n",
			table_idx, info->width, info->height,
			info->fps, info->min_fps, info->max_fps,
			info->dbv, info->min_dbv, info->max_dbv);
	if (!dump_detail)
		return;

	len = snprintf(msg, TAB_MSG_LEN, " fps cnt %d, ", table->fps_cnt);
	if (len < 0) {
		DDPDUMP("%s:%d snprintf failed, %d\n", __func__, __LINE__, len);
		return;
	}
	for (i = 0; i < table->fps_cnt && i < OD_GAIN_MAX; i++) {
		if (oddmr_data->data->od_version >= MTK_OD_V3)
			n = snprintf(msg + len, TAB_MSG_LEN - len, "(%d,%d,%d,%d) ",
				table->fps_table[i].item, table->fps_table[i].value_r,
				table->fps_table[i].value, table->fps_table[i].value_b);
		else
			n = snprintf(msg + len, TAB_MSG_LEN - len, "(%d, %d) ",
				table->fps_table[i].item, table->fps_table[i].value);
		if (n < 0) {
			DDPDUMP("%s:%d snprintf failed, %d\n", __func__, __LINE__, n);
			return;
		}
		len += n;
	}
	DDPDUMP("%s\n", msg);

	len = snprintf(msg, TAB_MSG_LEN, " dbv cnt %d, ", table->bl_cnt);
	if (len < 0) {
		DDPDUMP("%s:%d snprintf failed, %d\n", __func__, __LINE__, len);
		return;
	}
	for (i = 0; i < table->bl_cnt && i < OD_GAIN_MAX; i++) {
		if (oddmr_data->data->od_version >= MTK_OD_V3)
			n = snprintf(msg + len, TAB_MSG_LEN - len, "(%d,%d,%d,%d) ",
				table->bl_table[i].item, table->bl_table[i].value_r,
				table->bl_table[i].value, table->bl_table[i].value_b);
		else
			n = snprintf(msg + len, TAB_MSG_LEN - len, "(%d, %d) ",
				table->bl_table[i].item, table->bl_table[i].value);
		if (n < 0) {
			DDPDUMP("%s:%d snprintf failed, %d\n", __func__, __LINE__, n);
			return;
		}
		len += n;
	}
	DDPDUMP("%s\n", msg);
}

void mtk_oddmr_dump_od_param(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;
	struct mtk_oddmr_od_basic_param *basic_param = &od_param->od_basic_info.basic_param;
	struct mtk_oddmr_od_basic_param2 *basic_param2;
	struct mtk_oddmr_od_adl_basic_info *adl_basic_info;
	struct mtk_oddmr_od_tuning_param *tuning_param;
	int i = 0, cnt = 0, len = 0, n = 0;
	char valid_table_str[OD_TABLE_MAX + 1];
	char msg[TAB_MSG_LEN];
	bool dump_detail = true;

	if (oddmr_data->data->od_version >= MTK_OD_V4) {
		basic_param2 = &od_param->od_basic_info.basic_param2;
		adl_basic_info = &od_param->adl_basic_info;
		tuning_param = &oddmr_data->primary_data->od_primary.od_tuning_param;

		DDPDUMP("-- OD info dump --\n");
		DDPDUMP("table_cnt %u, od_mode %u, scaling_mode 0x%x (default 0x%x)\n",
			basic_param->table_cnt, basic_param->od_mode,
			oddmr_data->primary_data->od_primary.scaling_mode_cur,
			basic_param->scaling_mode);

		len = snprintf(msg, TAB_MSG_LEN, "%u fps nodes: ",
				adl_basic_info->fps_nodes.count);
		if (adl_basic_info->fps_nodes.node) {
			for (i = 0; i < adl_basic_info->fps_nodes.count && len > 0 &&
					len < TAB_MSG_LEN; i++) {
				n = snprintf(msg + len, TAB_MSG_LEN - len, "%u ",
						adl_basic_info->fps_nodes.node[i]);
				if (n < 0)
					break;
				len += n;
			}
		}
		DDPDUMP("%s\n", msg);
		len = snprintf(msg, TAB_MSG_LEN, "%u dbv nodes: ",
				adl_basic_info->dbv_nodes.count);
		if (adl_basic_info->dbv_nodes.node) {
			for (i = 0; i < adl_basic_info->dbv_nodes.count && len > 0 &&
					len < TAB_MSG_LEN; i++) {
				n = snprintf(msg + len, TAB_MSG_LEN - len, "%u ",
						adl_basic_info->dbv_nodes.node[i]);
				if (n < 0)
					break;
				len += n;
			}
		}
		DDPDUMP("%s\n", msg);
		DDPDUMP("%u fps alphas, %u dbv alphas\n",
			adl_basic_info->fps_alphas.count, adl_basic_info->dbv_alphas.count);

		DDPDUMP("od current bl %u, fps %u, od_2nd %u (sw_fps %u, fps_div %u, dbv_param %u %u %u)\n",
			oddmr_data->od_data.od_cur_bl_level, oddmr_data->od_data.od_cur_vrefresh,
			tuning_param->od_2nd, tuning_param->sw_fps, basic_param2->fps_div,
			tuning_param->dbv_param.index_l,
			tuning_param->dbv_param.index_h, tuning_param->dbv_param.alpha);

		DDPDUMP("od remap: en %d, offset %u, gain %u\n",
			!!(oddmr_data->remap_data.remap_user & (0x1 << REMAP_USER_OD)),
			oddmr_data->remap_data.user_info[REMAP_USER_OD].reduce_offset,
			oddmr_data->remap_data.user_info[REMAP_USER_OD].remap_gain);
		return;
	}

	DDPDUMP("OD: r_sel %d, dram_sel %d, dram_sel %d, sram0 %d, sram1 %d\n",
			oddmr_data->od_data.od_sram_read_sel,
			oddmr_data->od_data.od_dram_sel[0],
			oddmr_data->od_data.od_dram_sel[1],
			oddmr_data->od_data.od_sram_table_idx[0],
			oddmr_data->od_data.od_sram_table_idx[1]);
	DDPDUMP("OD Basic info:\n");
	for (i = 0; i < OD_TABLE_MAX; i++)
		valid_table_str[i] = od_param->valid_table[i] ? '1' : '0';
	valid_table_str[OD_TABLE_MAX] = '\0';
	DDPDUMP("%d valid tables: %s\n",
			od_param->valid_table_cnt, valid_table_str);
	DDPDUMP("res_switch_mode %d, %u x %u, table cnts %d, od_mode %d\n",
			basic_param->resolution_switch_mode,
			basic_param->panel_width, basic_param->panel_height,
			basic_param->table_cnt, basic_param->od_mode);
	DDPDUMP("dither_sel %d scaling_mode 0x%x\n",
			basic_param->dither_sel, basic_param->scaling_mode);
	if (od_param->valid_table_cnt > 8) {
		dump_detail = false;
		DDPDUMP("too many tables, not dump fps/dbv tables\n");
	}
	for (i = 0; i < basic_param->table_cnt; i++) {
		if (IS_TABLE_VALID_LOW(i, od_param->valid_table)) {
			cnt += 1;
			mtk_oddmr_dump_od_table(comp, i, dump_detail);
		}
		if (cnt == 20) {
			DDPDUMP("too many tables, only dump first 20 valid tables\n");
			return;
		}
	}
}

void mtk_oddmr_od_debug(struct mtk_disp_oddmr *oddmr_data, const char *opt)
{
	// ODDMRFLOW_LOG(":%s\n", opt);
	if (strncmp(opt, "ddren:", 6) == 0) {
		g_oddmr_ddren = strncmp(opt + 6, "1", 1) == 0;
		ODDMRFLOW_LOG("g_oddmr_ddren = %d\n", g_oddmr_ddren);
	} else if (strncmp(opt, "od_support:", 11) == 0) {
		oddmr_data->primary_data->od_support = strncmp(opt + 11, "1", 1) == 0;
		ODDMRFLOW_LOG("od_support = %d\n", oddmr_data->primary_data->od_support);
	} else if (strncmp(opt, "check_trigger:", 14) == 0) {
		unsigned int on, ret, val;

		ret = sscanf(opt, "check_trigger:%u,%u\n", &on, &val);
		if (ret == 2) {
			if (on != 0) {
				ODDMRFLOW_LOG("error to parse cmd %s\n", opt);
				return;
			}
			ODDMRFLOW_LOG("check_trigger = %u, od_wait_time = %u\n", on, val);
			g_od_check_trigger = on;
			oddmr_data->primary_data->od_primary.od_wait_time = val;
			return;
		}
		if (ret != 1) {
			ODDMRFLOW_LOG("error to parse cmd %s\n", opt);
			return;
		}
		oddmr_data->primary_data->od_primary.od_wait_time = 0;
		ODDMRFLOW_LOG("check_trigger = %u\n", on);
		g_od_check_trigger = on;
	} else if (strncmp(opt, "od_fps_mode:", 12) == 0) {
		unsigned int on, ret, val;

		ret = sscanf(opt, "od_fps_mode:%u,%u\n", &on, &val);
		if (ret != 2) {
			ODDMRFLOW_LOG("error to parse cmd %s\n", opt);
			return;
		}
		if (oddmr_data->primary_data->od_state >= ODDMR_INIT_DONE &&
				oddmr_data->primary_data->od_primary.od_fps_mode != on) {
			ODDMRFLOW_LOG("error: need before od init\n");
			return;
		}
		ODDMRFLOW_LOG("od_fps_mode = %u, od_wait_time = %u\n", on, val);
		oddmr_data->primary_data->od_primary.od_fps_mode = on;
		if (oddmr_data->primary_data->od_primary.od_fps_mode == 1) {
			if (oddmr_data->data->od_version >= MTK_OD_V4) {
				if (val == 0)
					val = 100;//no min_fps, use 10hz
			} else {
				//use defuault 1000/od_min_fps if given 0
				if (val == 0 && oddmr_data->primary_data->od_primary.od_min_fps != 0)
					val = 1000 / oddmr_data->primary_data->od_primary.od_min_fps;
			}
			oddmr_data->primary_data->od_primary.od_wait_time = val;
		}
	} else if (strncmp(opt, "od_merge_lines:", 15) == 0) {
		unsigned int lines, ret;

		ret = sscanf(opt, "od_merge_lines:%u\n", &lines);
		if (ret != 1) {
			ODDMRFLOW_LOG("error to parse cmd %s\n", opt);
			return;
		}
		ODDMRFLOW_LOG("od_merge_lines = %u\n", lines);
		g_od_udma_merge_lines = lines;
	} else if (strncmp(opt, "od_sram_check:", 14) == 0) {
		oddmr_data->od_data.od_sram_check = strncmp(opt + 14, "1", 1) == 0;
		if (oddmr_data->data->od_version >= MTK_OD_V4 &&
				oddmr_data->od_data.od_sram_check) {
			mutex_lock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
			oddmr_data->primary_data->od_primary.adl_idx[0] = -1;//prvent adl check imediately
			mutex_unlock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
		}
		ODDMRFLOW_LOG("od_sram_check:%d\n", oddmr_data->od_data.od_sram_check);
	} else if (strncmp(opt, "od_retrig:", 10) == 0) {
		unsigned int ret, en, retrig_num, floor_fps, suppress_fps;

		ret = sscanf(opt, "od_retrig:%u,%u,%u,%u\n", &en, &retrig_num, &floor_fps, &suppress_fps);
		if (ret != 4) {
			ODDMRFLOW_LOG("error to parse cmd %s\n", opt);
			return;
		}
		ODDMRFLOW_LOG("od_retrig: en %d, retrig_num %d, floor_fps %d, suppress_fps %d\n",
			en, retrig_num, floor_fps, suppress_fps);

		mtk_oddmr_set_od_retrig(oddmr_data, en, retrig_num, floor_fps, suppress_fps);
	}
}

int mtk_oddmr_od_pq_ioctl_transact(struct mtk_ddp_comp *comp,
	unsigned int cmd, void *params, unsigned int size)
{
	int ret = -1;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	switch (cmd) {
	case PQ_ODDMR_OD_INIT:
		ret = mtk_oddmr_od_init(comp, params);
		break;
	case PQ_ODDMR_OD_ENABLE:
		ret = mtk_oddmr_od_enable(comp, 1);
		break;
	case PQ_ODDMR_OD_DISABLE:
		ret = mtk_oddmr_od_enable(comp, 0);
		break;
	case PQ_ODDMR_OD_DEINIT:
		ret = mtk_oddmr_od_deinit(comp, params);
		break;
	case PQ_ODDMR_OD_READ_SW_REG:
	{
		struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;

		ret = mtk_oddmr_od_read_sw_reg(comp, params, od_param);
	}
		break;
	case PQ_ODDMR_OD_WRITE_SW_REG:
	{
		struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;

		ret = mtk_oddmr_od_write_sw_reg(comp, params, od_param);
	}
		break;
	case PQ_ODDMR_OD_APPLY_TUNING_BUFFER:
	{
		struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;

		ret = mtk_oddmr_od_apply_tuning_buffer(comp, params, od_param);
	}
		break;
	case PQ_ODDMR_OD_SET_TUNING_FIELDS:
	{
		struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;

		ret = mtk_oddmr_od_set_tuning_fields(comp, params, od_param);
	}
		break;
	case PQ_ODDMR_OD_GET_TUNING_FIELDS:
	{
		struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;

		ret = mtk_oddmr_od_get_tuning_fields(comp, params, od_param);
	}
		break;
	case PQ_ODDMR_OD_USER_GAIN:
		ret = mtk_oddmr_od_user_gain(comp, params, size);
		break;
	case PQ_ODDMR_OD_LOAD_PARAM:
		ret = disp_oddmr_act_od_load_param(comp, params);
		break;
	case PQ_ODDMR_OD_SCALING_MODE_SEL:
		ret = mtk_oddmr_od_scaling_mode_sel(comp, params);
		break;
	case PQ_ODDMR_OD_2ND_OD_CTRL:
		ret = mtk_oddmr_od_2nd_od_ctrl(comp, params);
		break;
	case PQ_ODDMR_OD_RETRIGGER_CTRL:
		ret = mtk_oddmr_od_retrig_ctrl(comp, params, size);
		break;
	case PQ_ODDMR_OD_REMAP_ENABLE:
	{
		uint32_t bl_level;

		// Register od to remap and compute gain from the od bin (bin must be present)
		if (oddmr_data->primary_data->od_state < ODDMR_INIT_DONE) {
			DDPMSG("%s, OD_REMAP_ENABLE: od not inited (state %d)\n",
				__func__, oddmr_data->primary_data->od_state);
			ret = -1;
			break;
		}
		ret = 0;
		mutex_lock(&oddmr_data->primary_data->timing_lock);
		bl_level = oddmr_data->primary_data->current_timing.bl_level;
		mutex_unlock(&oddmr_data->primary_data->timing_lock);
		DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		oddmr_data->remap_data.remap_update = 1;
		mtk_oddmr_od_remap(comp, bl_level, USER_REGISTER);
		DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		DDPMSG("%s, PQ_ODDMR_OD_REMAP_ENABLE bl_level:%d\n", __func__, bl_level);
		drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, comp->mtk_crtc->base.dev);
	}
		break;
	case PQ_ODDMR_OD_REMAP_DISABLE:
		// Unregister od remap while the od bin is not touched.
		// Thus it is allowed in any state - including after od deinit.
		ret = 0;
		DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		oddmr_data->remap_data.remap_update = 1;
		mtk_oddmr_od_remap(comp, 0, USER_UNREGISTER);
		DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		DDPMSG("%s, PQ_ODDMR_OD_REMAP_DISABLE\n", __func__);
		drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, comp->mtk_crtc->base.dev);
		break;
	default:
		break;
	}
	return ret;
}


/* all oddmr user cmd use handle dualpipe itself because it is not drm atomic */
int mtk_oddmr_od_user_cmd(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle,
		uint32_t cmd, void *data)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	// ODDMRFLOW_LOG("+ cmd: %d\n", cmd);
	switch (cmd) {
	case ODDMR_CMD_OD_SET_WEIGHT:
	{
		uint32_t *value = (uint32_t *)data;

		mutex_lock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
		mtk_oddmr_set_od_weight_dual(comp, value, handle);
		atomic_set(&oddmr_data->od_data.od_gain_update, 0);
		mutex_unlock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
		break;
	}
	case ODDMR_CMD_OD_ENABLE:
	{
		uint32_t value = *(uint32_t *)data;

		//sw bypass first frame od pq
		mtk_oddmr_set_od_enable_dual(comp, value, true, handle);
		break;
	}
	case ODDMR_CMD_OD_INIT_END:
	{
		mtk_oddmr_od_init_end_dual(comp, handle);
		break;
	}
	case ODDMR_CMD_OD_TUNING_WRITE_SRAM:
	{
		struct mtk_oddmr_od_tuning_sram *tuning_data = data;

		if (tuning_data == NULL) {
			ODDMRFLOW_LOG("%d tuning data is NULL\n", cmd);
			return -EFAULT;
		}
		mtk_oddmr_od_tuning_write_sram_dual(comp, handle, tuning_data);
		break;
	}
	default:
		ODDMRFLOW_LOG("error cmd: %d\n", cmd);
		return -EINVAL;
	}
	return 0;
}

static const uint32_t od_debug_offsets[OD_DBG_NUM] = {
	[OD_DBG_920]   = 0x920,
	[OD_DBG_980]   = 0x980,
	[OD_DBG_9A0]   = 0x9a0,
	[OD_DBG_9D4]   = 0x9d4,
	[OD_DBG_B20]   = 0xb20,
	[OD_DBG_B80]   = 0xb80,
	[OD_DBG_BA0]   = 0xba0,
	[OD_DBG_BD4]   = 0xbd4,
	[OD_DBG_30920] = 0x30920,
	[OD_DBG_30924] = 0x30924,
	[OD_DBG_30928] = 0x30928,
	[OD_DBG_3092C] = 0x3092c,
	[OD_DBG_30940] = 0x30940,
	[OD_DBG_30944] = 0x30944,
	[OD_DBG_30948] = 0x30948,
	[OD_DBG_3094C] = 0x3094c,
	[OD_DBG_30950] = 0x30950,
	[OD_DBG_30954] = 0x30954,
	[OD_DBG_30958] = 0x30958,
	[OD_DBG_3095C] = 0x3095c,
	[OD_DBG_30960] = 0x30960,
	[OD_DBG_30964] = 0x30964,
	[OD_DBG_30968] = 0x30968,
	[OD_DBG_3096C] = 0x3096c,
	[OD_DBG_30970] = 0x30970,
	[OD_DBG_30974] = 0x30974,
	[OD_DBG_30978] = 0x30978,
	[OD_DBG_3097C] = 0x3097c,
	[OD_DBG_307E4] = 0x307e4,
	[OD_DBG_307E8] = 0x307e8,
	[OD_DBG_307EC] = 0x307ec,
	[OD_DBG_307F0] = 0x307f0,
	[OD_DBG_307F4] = 0x307f4,
	[OD_DBG_307F8] = 0x307f8,
	[OD_DBG_30758] = 0x30758,
	[OD_DBG_3075C] = 0x3075c,
	[OD_DBG_30880] = 0x30880,
	[OD_DBG_30898] = 0x30898,
	[OD_DBG_3089C] = 0x3089c,
	[OD_DBG_308A0] = 0x308a0,
	[OD_DBG_30884] = 0x30884,
	[OD_DBG_308A4] = 0x308a4,
	[OD_DBG_308A8] = 0x308a8,
	[OD_DBG_308AC] = 0x308ac,
};

void mtk_oddmr_od_read_after_eof(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	uint32_t n;

	/* OD debug regs must fit the reserved GCE slots */
	BUILD_BUG_ON(OD_DBG_NUM > OD_DBG_MAX);

	for (n = 0; n < OD_DBG_NUM; n++) {
		cmdq_pkt_mem_move(handle, NULL,
			comp->regs_pa + od_debug_offsets[n],
			mtk_get_gce_backup_slot_pa(comp->mtk_crtc, DISP_SLOT_OD_DEBUG(n)),
			CMDQ_THR_SPR_IDX3);
	}
}

void mtk_oddmr_od_trig_done_cb(struct mtk_drm_crtc *mtk_crtc)
{
	struct mtk_ddp_comp *comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ODDMR, 0);
	struct mtk_disp_oddmr *oddmr_data;
	u32 val[OD_DBG_NUM] = {0};
	uint32_t n;

	if (!comp)
		return;
	oddmr_data = comp_to_oddmr(comp);
	irq_log_store();

	if (oddmr_data->primary_data->od_support && oddmr_data->data->od_tc_support) {
		for (n = 0; n < OD_DBG_NUM; n++)
			val[n] = *(unsigned int *)mtk_get_gce_backup_slot_va(mtk_crtc,
				DISP_SLOT_OD_DEBUG(n));
		irq_log_store();
		CRTC_MMP_MARK(0, od_eof_920,
			(val[OD_DBG_920] & 0xffff) << 16 | (val[OD_DBG_980] & 0xffff),
			(val[OD_DBG_9A0] & 0xffff) << 16 | (val[OD_DBG_9D4] & 0xffff));
		CRTC_MMP_MARK(0, od_eof_b20,
			(val[OD_DBG_B20] & 0xffff) << 16 | (val[OD_DBG_B80] & 0xffff),
			(val[OD_DBG_BA0] & 0xffff) << 16 | (val[OD_DBG_BD4] & 0xffff));
		CRTC_MMP_MARK(0, od_eof_30920,
			(val[OD_DBG_30920] & 0xffff) << 16 | (val[OD_DBG_30924] & 0xffff),
			(val[OD_DBG_30928] & 0xffff) << 16 | (val[OD_DBG_3092C] & 0xffff));
		CRTC_MMP_MARK(0, od_eof_30940,
			(val[OD_DBG_30940] & 0xffff) << 16 | (val[OD_DBG_30944] & 0xffff),
			(val[OD_DBG_30948] & 0xffff) << 16 | (val[OD_DBG_3094C] & 0xffff));
		CRTC_MMP_MARK(0, od_eof_30950,
			(val[OD_DBG_30950] & 0xffff) << 16 | (val[OD_DBG_30954] & 0xffff),
			(val[OD_DBG_30958] & 0xffff) << 16 | (val[OD_DBG_3095C] & 0xffff));
		CRTC_MMP_MARK(0, od_eof_30960,
			(val[OD_DBG_30960] & 0xffff) << 16 | (val[OD_DBG_30964] & 0xffff),
			(val[OD_DBG_30968] & 0xffff) << 16 | (val[OD_DBG_3096C] & 0xffff));
		CRTC_MMP_MARK(0, od_eof_30970,
			(val[OD_DBG_30970] & 0xffff) << 16 | (val[OD_DBG_30974] & 0xffff),
			(val[OD_DBG_30978] & 0xffff) << 16 | (val[OD_DBG_3097C] & 0xffff));
		CRTC_MMP_MARK(0, od_eof_307e4,
			(val[OD_DBG_307E4] & 0xffff),
			(val[OD_DBG_307E8] & 0xffff) << 16 | (val[OD_DBG_307EC] & 0xffff));
		CRTC_MMP_MARK(0, od_eof_307f0,
			(val[OD_DBG_307F0] & 0xffff),
			(val[OD_DBG_307F4] & 0xffff) << 16 | (val[OD_DBG_307F8] & 0xffff));
		CRTC_MMP_MARK(0, od_eof_30758,
			(val[OD_DBG_30758] & 0xffff),
			(val[OD_DBG_3075C] & 0xffff));
		CRTC_MMP_MARK(0, od_eof_30880,
			(val[OD_DBG_30880] & 0xffff) << 16 | (val[OD_DBG_30898] & 0xffff),
			(val[OD_DBG_3089C] & 0xffff) << 16 | (val[OD_DBG_308A0] & 0xffff));
		CRTC_MMP_MARK(0, od_eof_30884,
			(val[OD_DBG_30884] & 0xffff) << 16 | (val[OD_DBG_308A4] & 0xffff),
			(val[OD_DBG_308A8] & 0xffff) << 16 | (val[OD_DBG_308AC] & 0xffff));
		irq_log_store();
		/* OD udma_r status, udma_w status */
		DDPINFO("od_eof_920: 0x%x 0x%x 0x%x 0x%x, b20: 0x%x 0x%x 0x%x 0x%x\n",
			val[OD_DBG_920], val[OD_DBG_980], val[OD_DBG_9A0], val[OD_DBG_9D4],
			val[OD_DBG_B20], val[OD_DBG_B80], val[OD_DBG_BA0], val[OD_DBG_BD4]);
		/* TCDIF A B C D CRCs */
		DDPINFO("od_eof_30920: 0x%x 0x%x 0x%x 0x%x\n",
			val[OD_DBG_30920], val[OD_DBG_30924], val[OD_DBG_30928], val[OD_DBG_3092C]);
		/* TCDIF A in/out cnt, B in/out cnt */
		DDPINFO("od_eof_30940: 0x%x 0x%x 0x%x 0x%x, 30950: 0x%x 0x%x 0x%x 0x%x\n",
			val[OD_DBG_30940], val[OD_DBG_30944], val[OD_DBG_30948], val[OD_DBG_3094C],
			val[OD_DBG_30950], val[OD_DBG_30954], val[OD_DBG_30958], val[OD_DBG_3095C]);
		/* TCDIF C in/out cnt, D in/out cnt */
		DDPINFO("od_eof_30960: 0x%x 0x%x 0x%x 0x%x, 30970: 0x%x 0x%x 0x%x 0x%x\n",
			val[OD_DBG_30960], val[OD_DBG_30964], val[OD_DBG_30968], val[OD_DBG_3096C],
			val[OD_DBG_30970], val[OD_DBG_30974], val[OD_DBG_30978], val[OD_DBG_3097C]);
		/* TCD_TOP input CRC, output CRC */
		DDPINFO("od_eof_307e4: 0x%x 0x%x 0x%x, 307f0: 0x%x 0x%x 0x%x\n",
			val[OD_DBG_307E4], val[OD_DBG_307E8], val[OD_DBG_307EC],
			val[OD_DBG_307F0], val[OD_DBG_307F4], val[OD_DBG_307F8]);
		/* TCD_TOP buffer status */
		DDPINFO("od_eof_30758: 0x%x 0x%x\n",
			val[OD_DBG_30758], val[OD_DBG_3075C]);
		/* TCDIF write side, TCDIF read side */
		DDPINFO("od_eof_30880: 0x%x 0x%x 0x%x 0x%x, 30884: 0x%x 0x%x 0x%x 0x%x\n",
			val[OD_DBG_30880], val[OD_DBG_30898], val[OD_DBG_3089C], val[OD_DBG_308A0],
			val[OD_DBG_30884], val[OD_DBG_308A4], val[OD_DBG_308A8], val[OD_DBG_308AC]);
	}
}


void mtk_oddmr_od_key_dump(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint32_t n, od_enable;
	unsigned int val[OD_DBG_NUM] = {0};

	if (oddmr_data->primary_data->od_support && oddmr_data->data->od_tc_support) {
		od_enable = readl_relaxed(comp->regs + MT6991_DISP_ODDMR_OD_CTRL_EN) & 0x01;

		/* ODDMR outp line cnt, pixel_cnt */
		DDPMSG("ODDMR_KEY_REG 168: 0x%x 0x%x 0x%x 0x%x\n",
			readl_relaxed(comp->regs + 0x168), readl_relaxed(comp->regs + 0x16c),
			readl_relaxed(comp->regs + 0x170), readl_relaxed(comp->regs + 0x174));

		if (!od_enable) //od not enabled
			return;

		for (n = 0; n < OD_DBG_NUM; n++)
			val[n] = readl_relaxed(comp->regs + od_debug_offsets[n]);

		/* OD udma, udma_r setting */
		DDPMSG("ODDMR_KEY_REG 2ac: 0x%x 0x%x 0x%x 0x%x 0x%x 0x%x 0x%x\n",
			readl_relaxed(comp->regs + 0x2ac), readl_relaxed(comp->regs + 0x2b0),
			readl_relaxed(comp->regs + 0x2b4), readl_relaxed(comp->regs + 0x2b8),
			readl_relaxed(comp->regs + 0x2bc), readl_relaxed(comp->regs + 0x2c0),
			readl_relaxed(comp->regs + 0x2c4));
		/* OD udma_w setting */
		DDPMSG("ODDMR_KEY_REG 3c0: 0x%x 0x%x 0x%x 0x%x 0x%x 0x%x\n",
			readl_relaxed(comp->regs + 0x3c0), readl_relaxed(comp->regs + 0x3c4),
			readl_relaxed(comp->regs + 0x3c8), readl_relaxed(comp->regs + 0x3cc),
			readl_relaxed(comp->regs + 0x3d0), readl_relaxed(comp->regs + 0x3d4));
		/* OD udma_r status, udma_w status */
		DDPMSG("ODDMR_KEY_REG 920: 0x%x 0x%x 0x%x 0x%x, b20: 0x%x 0x%x 0x%x 0x%x\n",
			val[OD_DBG_920], val[OD_DBG_980], val[OD_DBG_9A0], val[OD_DBG_9D4],
			val[OD_DBG_B20], val[OD_DBG_B80], val[OD_DBG_BA0], val[OD_DBG_BD4]);
		/* TCDIF A B C D CRCs */
		DDPMSG("ODDMR_KEY_REG 30920: 0x%x 0x%x 0x%x 0x%x\n",
			val[OD_DBG_30920], val[OD_DBG_30924], val[OD_DBG_30928], val[OD_DBG_3092C]);
		/* TCDIF A in/out cnt, B in/out cnt */
		DDPMSG("ODDMR_KEY_REG 30940: 0x%x 0x%x 0x%x 0x%x, 30950: 0x%x 0x%x 0x%x 0x%x\n",
			val[OD_DBG_30940], val[OD_DBG_30944], val[OD_DBG_30948], val[OD_DBG_3094C],
			val[OD_DBG_30950], val[OD_DBG_30954], val[OD_DBG_30958], val[OD_DBG_3095C]);
		/* TCDIF C in/out cnt, D in/out cnt */
		DDPMSG("ODDMR_KEY_REG 30960: 0x%x 0x%x 0x%x 0x%x, 30970: 0x%x 0x%x 0x%x 0x%x\n",
			val[OD_DBG_30960], val[OD_DBG_30964], val[OD_DBG_30968], val[OD_DBG_3096C],
			val[OD_DBG_30970], val[OD_DBG_30974], val[OD_DBG_30978], val[OD_DBG_3097C]);
		/* TCD_TOP input CRC, output CRC */
		DDPMSG("ODDMR_KEY_REG 307e4: 0x%x 0x%x 0x%x, 307f0: 0x%x 0x%x 0x%x\n",
			val[OD_DBG_307E4], val[OD_DBG_307E8], val[OD_DBG_307EC],
			val[OD_DBG_307F0], val[OD_DBG_307F4], val[OD_DBG_307F8]);
		/* TCD_TOP buffer status */
		DDPMSG("ODDMR_KEY_REG 30758: 0x%x 0x%x\n",
			val[OD_DBG_30758], val[OD_DBG_3075C]);
		/* TCDIF write side, TCDIF read side */
		DDPMSG("ODDMR_KEY_REG 30880: 0x%x 0x%x 0x%x 0x%x, 30884: 0x%x 0x%x 0x%x 0x%x\n",
			val[OD_DBG_30880], val[OD_DBG_30898], val[OD_DBG_3089C], val[OD_DBG_308A0],
			val[OD_DBG_30884], val[OD_DBG_308A4], val[OD_DBG_308A8], val[OD_DBG_308AC]);
		/* TCD_TOP other settings */
		DDPMSG("ODDMR_KEY_REG 30744: 0x%x, 3074c: 0x%x\n",
			readl_relaxed(comp->regs + 0x30744), readl_relaxed(comp->regs + 0x3074c));
		DDPMSG("ODDMR_KEY_REG 3077c: 0x%x, 307c4: 0x%x, 307d4: 0x%x, 307e0: 0x%x\n",
			readl_relaxed(comp->regs + 0x3077c), readl_relaxed(comp->regs + 0x307c4),
			readl_relaxed(comp->regs + 0x307d4), readl_relaxed(comp->regs + 0x307e0));
	}
}
