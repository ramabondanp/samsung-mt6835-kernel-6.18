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
#include <linux/soc/mediatek/mtk-cmdq-ext.h>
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
#include "../mtk_disp_dbi_count.h"
#include "mtk_disp_oddmr.h"
#include "mtk_disp_oddmr_tuning.h"
#include "mtk_disp_od.h"
#include "mtk_irq_mon.h"

#include "scp.h"
#include <linux/iommu.h>
#include <mtk-smmu-v3.h>

/* ODDMR TOP */
#define DISP_ODDMR_TOP_CTR_1 0x0004
#define DISP_ODDMR_TOP_CTR_2 0x0008
#define REG_VS_RE_GEN REG_FLD_MSB_LSB(1, 1)
#define DISP_ODDMR_TOP_CTR_3 0x000C
#define REG_ODDMR_TOP_CLK_FORCE_EN REG_FLD_MSB_LSB(15, 15)
#define REG_FORCE_COMMIT REG_FLD_MSB_LSB(4, 4)
#define REG_BYPASS_SHADOW REG_FLD_MSB_LSB(5, 5)
#define REG_ODDMR_BYPASS REG_FLD_MSB_LSB(0, 0)
#define DISP_ODDMR_TOP_CTR_4 0x001C//rst
#define REG_DMR_SMI_BRG_SW_RST REG_FLD_MSB_LSB(2, 2)
#define REG_ODR_SMI_BRG_SW_RST REG_FLD_MSB_LSB(3, 3)
#define REG_ODW_SMI_BRG_SW_RST REG_FLD_MSB_LSB(4, 4)
#define DISP_ODDMR_IRQ_FORCE 0x0020
#define DISP_ODDMR_IRQ_CLEAR 0x0024
#define DISP_ODDMR_IRQ_STATUS 0x002C
#define DISP_ODDMR_IRQ_FRAME_DONE BIT(0)
#define DISP_ODDMR_IRQ_ODW_DONE BIT(1)
#define DISP_ODDMR_IRQ_I_FRM_DNE BIT(2)
#define DISP_ODDMR_IRQ_O_FRM_DNE BIT(3)
#define DISP_ODDMR_IRQ_SOF BIT(5)
#define DISP_ODDMR_IRQ_RAW_STATUS 0x0030
#define DISP_ODDMR_DMR_UDMA_CTR_4 0x00D0
#define REG_DMR_BASE_ADDR_L REG_FLD_MSB_LSB(15, 0)
#define DISP_ODDMR_DMR_UDMA_CTR_5 0x00D4
#define REG_DMR_BASE_ADDR_H REG_FLD_MSB_LSB(15, 0)

#define DISP_ODDMR_DMR_UDMA_CTR_6 0x00D8
#define DISP_ODDMR_DMR_UDMA_CTR_7 0x00DC

#define DISP_ODDMR_FMT_CTR_0 0x0140
#define DISP_ODDMR_FMT_CTR_1 0x0144

#define DISP_ODDMR_CRP_CTR_0 0x0194
#define DISP_ODDMR_CRP_CTR_1 0x0198
#define DISP_ODDMR_CRP_CTR_2 0x019C
#define REG_WINDOW_LR REG_FLD_MSB_LSB(0, 0)
#define REG_GUARD_BAND_PIXEL REG_FLD_MSB_LSB(14, 8)
#define DISP_ODDMR_TOP_RESERVE_1 0x01A4
#define DISP_ODDMR_ODR_H DISP_ODDMR_TOP_RESERVE_1
#define DISP_ODDMR_TOP_RESERVE_2 0x01A8
#define DISP_ODDMR_ODR_V DISP_ODDMR_TOP_RESERVE_2
#define DISP_ODDMR_TOP_RESERVE_3 0x01AC
#define DISP_ODDMR_TOP_DMR_BYASS 0x01C4
#define DISP_ODDMR_TOP_S2R_BYPASS 0x01C8
#define DISP_ODDMR_TOP_CRP_BYPSS 0x01D8
#define DISP_ODDMR_TOP_CLK_GATING 0x01E0
#define DISP_ODDMR_DMR_UDMA_ENABLE 0x01E4
#define DISP_ODDMR_DMR_SECURITY 0x01FC


/* OD */
#define DISP_ODDMR_REG_OD_BASE 0x1000
#define DISP_ODDMR_OD_CTRL_EN (0x0040 + DISP_ODDMR_REG_OD_BASE)
/* MT6991 OD_BASE */
#define MT6991_DISP_ODDMR_REG_OD_BASE 0x0200
#define MT6991_DISP_ODDMR_OD_CTRL_EN (0x0040 + MT6991_DISP_ODDMR_REG_OD_BASE)

/* SPR2RGB */
#define DISP_ODDMR_REG_SPR2RGB_BASE 0x800
#define DISP_ODDMR_REG_SPR_COMP_EN (0x0004 + DISP_ODDMR_REG_SPR2RGB_BASE)
#define DISP_ODDMR_REG_SPR_MASK_0 (0x0008 + DISP_ODDMR_REG_SPR2RGB_BASE)
#define DISP_ODDMR_REG_SPR_MASK_1 (0x000C + DISP_ODDMR_REG_SPR2RGB_BASE)
#define DISP_ODDMR_REG_SPR_MASK_2 (0x0010 + DISP_ODDMR_REG_SPR2RGB_BASE)
#define DISP_ODDMR_REG_SPR_MASK_3 (0x0014 + DISP_ODDMR_REG_SPR2RGB_BASE)
#define DISP_ODDMR_REG_SPR_MASK_4 (0x0018 + DISP_ODDMR_REG_SPR2RGB_BASE)
#define DISP_ODDMR_REG_SPR_MASK_5 (0x001C + DISP_ODDMR_REG_SPR2RGB_BASE)
#define DISP_ODDMR_REG_SPR_MASK_2X2 (0x0020 + DISP_ODDMR_REG_SPR2RGB_BASE)
#define DISP_ODDMR_REG_SPR_PANEL_WIDTH (0x0024 + DISP_ODDMR_REG_SPR2RGB_BASE)
#define DISP_ODDMR_REG_SPR_X_INIT (0x0028 + DISP_ODDMR_REG_SPR2RGB_BASE)
#define DISP_ODDMR_REG_SPR_REMAP_EN (0x002C + DISP_ODDMR_REG_SPR2RGB_BASE)
#define DISP_ODDMR_REG_SPR_REMAP_GAIN (0x0030 + DISP_ODDMR_REG_SPR2RGB_BASE)

#define ODDMR_ENABLE_IRQ

/* ODDMR Reg for Partial Update */
#define DISP_ODDMR_REG_DMR_Y_INI			(0xE30)//bit 0-12
#define DISP_ODDMR_REG_Y_IDX2_INI			(0x3D0)//bit 0-12
#define DISP_ODDMR_REG_Y_REMAIN2_INI		(0x3D4)//bit 0-12

/* DBI&DMR in mt6991 */
// mt6991 DBI&DMR TOP CTL
#define MT6991_DISP_ODDMR_TOP_CTR_1					0x004
#define MT6991_DISP_ODDMR_TOP_CTR_2					0x008
#define MT6991_DISP_ODDMR_TOP_CTR_3					0x00C
	#define MT6991_REG_ODDMR_BYPASS					REG_FLD_MSB_LSB(0, 0)
	#define MT6991_REG_BYPASS_SHADOW				REG_FLD_MSB_LSB(5, 5)
	#define MT6991_REG_ODDMR_TOP_CLK_GATING_DB_EN	REG_FLD_MSB_LSB(14, 14)
	#define MT6991_REG_ODDMR_TOP_CLK_FORCE_EN		REG_FLD_MSB_LSB(15, 15)
#define MT6991_DISP_ODDMR_TOP_OD_S2R_BYPASS			0x1C8
	#define MT6991_REG_OD_SPR2RGB_BYPASS			REG_FLD_MSB_LSB(0, 0)
	#define MT6991_REG_SPR2RGB_BYPASS				REG_FLD_MSB_LSB(1, 1)
#define MT6991_DISP_ODDMR_REG_DMR_CLK_EN			0x10140

// mt6991 DBI CTL
#define MT6991_DISP_ODDMR_REG_ODDMR_FRAME_WIDTH			0x098
#define MT6991_DISP_ODDMR_REG_ODDMR_FRAME_HEIGHT		0x09C
#define MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_HSIZE		0x0A0
#define MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_VSIZE		0x0A4
#define MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_HSIZE		0x0A8
#define MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_VSIZE		0x0AC
#define MT6991_DISP_ODDMR_REG_DBI_UDMA_HEIGHT			0x11C
#define MT6991_DISP_ODDMR_REG_DBI_UDMA_X_INI			0x12C
#define MT6991_DISP_ODDMR_REG_DBI_UDMA_Y_INI			0x130
#define MT6991_DISP_ODDMR_REG_ODDMR_OUTP_EN				0x158
	#define MT6991_REG_ODDMR_OUTP_EN					REG_FLD_MSB_LSB(0, 0)
	#define MT6991_REG_ODDMR_OUTP_RST					REG_FLD_MSB_LSB(1, 1)
	#define MT6991_REG_ODDMR_OUTP_1TNP					REG_FLD_MSB_LSB(3, 2)
	#define MT6991_REG_ODDMR_INP_EN						REG_FLD_MSB_LSB(4, 4)
	#define MT6991_REG_ODDMR_INP_RST					REG_FLD_MSB_LSB(5, 5)
	#define MT6991_REG_ODDMR_INP_1TNP					REG_FLD_MSB_LSB(7, 6)
#define MT6991_DISP_ODDMR_REG_DMR_FRAME_HEIGHT			0x10104
#define MT6991_DISP_ODDMR_DMR_SHADOW_CTRL				0x106C8
	#define MT6991_DMR_BYPASS_SHADOW					REG_FLD_MSB_LSB(0, 0)
	#define MT6991_DMR_FORCE_COMMIT						REG_FLD_MSB_LSB(1, 1)
	#define MT6991_DMR_READ_WRK_REG						REG_FLD_MSB_LSB(2, 2)
#define MT6991_DISP_ODDMR_REG_DBI_SCL_VSIZE				0x1070C
#define MT6991_DISP_ODDMR_DBI_SHADOW_CTRL				0x10734
	#define MT6991_DBI_BYPASS_SHADOW					REG_FLD_MSB_LSB(0, 0)
	#define MT6991_DBI_FORCE_COMMIT						REG_FLD_MSB_LSB(1, 1)
	#define MT6991_DBI_READ_WRK_REG						REG_FLD_MSB_LSB(2, 2)
#define MT6991_DISP_ODDMR_MURA_SHADOW_CTRL				0x108B8
	#define MT6991_DMR_DECODER_BYPASS_SHADWO			REG_FLD_MSB_LSB(0, 0)
	#define MT6991_DMR_DECODER_FORCE_COMMIT				REG_FLD_MSB_LSB(1, 1)
	#define MT6991_DMR_DECODER_READ_WRK_REG				REG_FLD_MSB_LSB(2, 2)

/* mt6991 SPR2RGB */
#define MT6991_DISP_ODDMR_REG_DMR_SPR_MODE			0x154
	#define MT6991_REG_DMR_SPR_MODE					REG_FLD_MSB_LSB(1, 0)
	#define MT6991_REG_DMR_DELTA_MODE_EVEN			REG_FLD_MSB_LSB(4, 2)
	#define MT6991_REG_DMR_DELTA_MODE_ODD			REG_FLD_MSB_LSB(7, 5)
	#define MT6991_REG_OD_SPR_MODE					REG_FLD_MSB_LSB(9, 8)
	#define MT6991_REG_OD_DELTA_MODE_EVEN			REG_FLD_MSB_LSB(12, 10)
	#define MT6991_REG_OD_DELTA_MODE_ODD			REG_FLD_MSB_LSB(15, 13)
#define MT6991_DISP_ODDMR_REG_SPR_COMP_EN			0x10900
#define MT6991_DISP_ODDMR_REG_SPR_MASK_0			0x10904
#define MT6991_DISP_ODDMR_REG_SPR_MASK_1			0x10908
#define MT6991_DISP_ODDMR_REG_SPR_MASK_2			0x1090C
#define MT6991_DISP_ODDMR_REG_SPR_MASK_3			0x10910
#define MT6991_DISP_ODDMR_REG_SPR_MASK_4			0x10914
#define MT6991_DISP_ODDMR_REG_SPR_MASK_5			0x10918
#define MT6991_DISP_ODDMR_REG_SPR_MASK_2X2			0x1091C
#define MT6991_DISP_ODDMR_REG_SPR_PANEL_WIDTH		0x10920
#define MT6991_DISP_ODDMR_REG_SPR_X_INIT			0x10924
#define MT6991_DISP_ODDMR_REG_SPR_REMAP_EN			0x10928
#define MT6991_DISP_ODDMR_REG_SPR_REMAP_GAIN		0x1092C
#define MT6991_DISP_ODDMR_SPR_SHADOW_CTRL			0x10934
	#define MT6991_SPR_BYPASS_SHADOW				REG_FLD_MSB_LSB(0, 0)
	#define MT6991_SPR_FORCE_COMMIT					REG_FLD_MSB_LSB(1, 1)
	#define MT6991_SPR_READ_WRK_REG					REG_FLD_MSB_LSB(2, 2)

/* mt6991 partial update */
#define MT6991_DISP_ODDMR_REG_DBI_VSIZE				0x10704

/* dbi table crop */
#define MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_R			(0x1073C)
	#define MT6991_REG_DBI_V_LENGTH_R				REG_FLD_MSB_LSB(13, 0)
	#define MT6991_REG_DBI_V_ST_R					REG_FLD_MSB_LSB(29, 16)
	#define MT6991_REG_DBI_V_CROP_EN_R				REG_FLD_MSB_LSB(31, 31)
#define MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_G			(0x10744)
	#define MT6991_REG_DBI_V_LENGTH_G				REG_FLD_MSB_LSB(13, 0)
	#define MT6991_REG_DBI_V_ST_G					REG_FLD_MSB_LSB(29, 16)
	#define MT6991_REG_DBI_V_CROP_EN_G				REG_FLD_MSB_LSB(31, 31)
#define MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_B			(0x1074C)
	#define MT6991_REG_DBI_V_LENGTH_B				REG_FLD_MSB_LSB(13, 0)
	#define MT6991_REG_DBI_V_ST_B					REG_FLD_MSB_LSB(29, 16)
	#define MT6991_REG_DBI_V_CROP_EN_B				REG_FLD_MSB_LSB(31, 31)

#define MT6991_DISP_ODDMR_REG_DMR_Y_INI				0x10834

/* ODDMR in mt6993 */
//ODDMR TOP
#define DISP_ODDMR_TOP_SHADOW_CTRL					0x14
	#define BYPASS_SHADOW							REG_FLD_MSB_LSB(0, 0)
	#define SR2WRK_CG_ON							REG_FLD_MSB_LSB(3, 3)
#define MT6993_DISP_ODDMR_REG_ODDMR_OUTP_EN			0x158
	#define MT6993_REG_ODDMR_OUTP_EN				REG_FLD_MSB_LSB(0, 0)
	#define MT6993_REG_ODDMR_OUTP_SUB_EN			REG_FLD_MSB_LSB(4, 4)
	#define MT6993_REG_ODDMR_INP_EN					REG_FLD_MSB_LSB(8, 8)
//OD ctrl
#define DISP_ODDMR_OD_SHADOW_CTRL					0x18
	#define OD_BYPASS_SHADOW						REG_FLD_MSB_LSB(0, 0)
//DMR ctrl
#define DISP_ODDMR_MURA_SHADOW_CTRL					0x108B8
	#define MURA_BYPASS_SHADOW						REG_FLD_MSB_LSB(0, 0)
	#define MURA_SR2WRK_CG_ON						REG_FLD_MSB_LSB(3, 3)
#define DISP_ODDMR_AREAL_SHADOW_CTRL				0x108BC
	#define AREAL_BYPASS_SHADOW						REG_FLD_MSB_LSB(0, 0)
	#define AREAL_SR2WRK_CG_ON						REG_FLD_MSB_LSB(3, 3)
#define DISP_ODDMR_DMR_SHADOW_CTRL					0x106C8
	#define DMR_BYPASS_SHADOW						REG_FLD_MSB_LSB(0, 0)
	#define DMR_SR2WRK_CG_ON						REG_FLD_MSB_LSB(3, 3)
#define MT6993_DISP_ODDMR_REG_DMR_Y_INI				0xB8
#define DISP_ODDMR_REG_DMR_FRAME_WIDTH				0xBC
#define DISP_ODDMR_REG_DMR_FRAME_HEIGHT				0xC0
#define DISP_ODDMR_REG_DMR_REAL_FRAME_WIDTH			0xC4
//DBI ctrl
#define DISP_ODDMR_DBI_SHADOW_CTRL					0x10734
	#define DBI_BYPASS_SHADOW						REG_FLD_MSB_LSB(0, 0)
	#define DBI_SR2WRK_CG_ON						REG_FLD_MSB_LSB(3, 3)
//SPR2RGB ctrl
#define DISP_ODDMR_SPR_SHADOW_CTRL					0x10934
	#define SPR2RGB_BYPASS_SHADOW					REG_FLD_MSB_LSB(0, 0)
	#define SPR2RGB_SR2WRK_CG_ON					REG_FLD_MSB_LSB(3, 3)
#define DISP_ODDMR_OD_SPR_SHADOW_CTRL				0x10974
	#define OD_SPR2RGB_BYPASS_SHADOW				REG_FLD_MSB_LSB(0, 0)
	#define OD_SPR2RGB_SR2WRK_CG_ON					REG_FLD_MSB_LSB(3, 3)

#define DISP_ODDMR_SLC_GID	0x1
#define DISP_ODDMR_DBI_GUSER_CTRL_1 0x084
	#define REG_DBI_SLC_AR REG_FLD_MSB_LSB(4, 0)
	#define REG_DBI_SLC_BID REG_FLD_MSB_LSB(9, 8)
	#define REG_DBI_SLC_GID REG_FLD_MSB_LSB(22, 16)
#define DISP_ODDMR_DMR_GUSER_CTRL_1 0x088
	#define REG_DMR_SLC_AR REG_FLD_MSB_LSB(4, 0)
	#define REG_DMR_SLC_BID REG_FLD_MSB_LSB(9, 8)
	#define REG_DMR_SLC_GID REG_FLD_MSB_LSB(22, 16)
#define DISP_ODDMR_ODR_GUSER_CTRL_1 0x08c
	#define REG_ODR_SLC_AR REG_FLD_MSB_LSB(4, 0)
	#define REG_ODR_SLC_BID REG_FLD_MSB_LSB(9, 8)
	#define REG_ODR_SLC_GID REG_FLD_MSB_LSB(22, 16)
#define DISP_ODDMR_ODW_GUSER_CTRL_1 0x090
	#define REG_ODW_SLC_AR REG_FLD_MSB_LSB(4, 0)
	#define REG_ODW_SLC_BID REG_FLD_MSB_LSB(9, 8)
	#define REG_ODW_SLC_GID REG_FLD_MSB_LSB(22, 16)

#define DISP_ODDMR_OUTP_SUB_IN_HSIZE 0x1E8
#define DISP_ODDMR_OUTP_SUB_IN_VSIZE 0x1EC
#define DISP_ODDMR_OUTP_SUB_OUT_HSIZE 0x1F0
#define DISP_ODDMR_OUTP_SUB_OUT_VSIZE 0x0F4

#define DISP_ODDMR_IRQ_CTR_1 0x24 //ODDMR irq enable dmr_v2
#define DISP_ODDMR_IRQ_CRT_4 0x30 //ODDMR irq clear dmr_v2

#define MASK_GAIN(mask) \
	({uint64_t _mask = (mask); \
	((_mask^(_mask-1))+1)>>1;})

#define SHIFT_BY_MASK(value , mask) \
	((typeof(value))(value*MASK_GAIN(mask)))

bool debug_flow_log;
bool debug_flow_msg;
bool debug_low_log;
bool debug_api_log;

//TODO split dmr table in sw for dynamic overhead
static bool g_oddmr_hrt_en = true;
bool g_oddmr_dump_en;

static unsigned char lookup[16] = {
	0x0, 0x8, 0x4, 0xc, 0x2, 0xa, 0x6, 0xe,
	0x1, 0x9, 0x5, 0xd, 0x3, 0xb, 0x7, 0xf,
};

enum ODDMR_SLC_STATE {
	ODDMR_SLC_UNINIT = 0,
	ODDMR_SLC_REQUESTED = 1,
	ODDMR_SLC_VALID = 2,
};

static DEFINE_MUTEX(g_slc_lock);
static int g_slc_gid = -1;
static int g_slc_state = ODDMR_SLC_UNINIT;
static int g_slc_votes;
static int g_slc_read_alloc;
static int g_slc_period;

static int g_dbi_update;

/*
 * od err: bit(0-3)
 * dmr err: bit(4-7)
 */
#define ODDMR_OD_UDMA_W_ERR 0x01
#define ODDMR_OD_UDMA_R_ERR 0x02
static unsigned int oddmr_err_trigger;
static unsigned int oddmr_err_trigger_mask = 0xFF;

// It's a work around for no comp assigned in functions.
struct mtk_disp_oddmr *g_oddmr_priv;

DECLARE_WAIT_QUEUE_HEAD(g_oddmr_hrt_wq);


static int mtk_oddmr_io_cmd(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle,
	enum mtk_ddp_io_cmd cmd, void *params);
static int mtk_oddmr_set_partial_update(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, struct mtk_rect partial_roi, unsigned int enable);

inline unsigned int mtk_oddmr_read(struct mtk_ddp_comp *comp,
		unsigned int offset)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	u32 max_offset = 0x2000;

	if (oddmr_data->data->dmr_version == MTK_DMR_V2)
		max_offset = 0x40000;
	else if (oddmr_data->data->dbi_version >= MTK_DBI_V2 || oddmr_data->data->od_version >= MTK_OD_V2)
		max_offset = 0x20000;

	if (offset >= max_offset || (offset % 4) != 0) {
		PCPR_ERR("%s: invalid addr 0x%x\n",__func__, offset);
		return 0;
	}

	return readl(comp->regs + offset);
}

inline void mtk_oddmr_write_mask_cpu(struct mtk_ddp_comp *comp,
		unsigned int value, unsigned int offset, unsigned int mask)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	u32 max_offset = 0x2000;
	unsigned int tmp;

	if (oddmr_data->data->dmr_version == MTK_DMR_V2)
		max_offset = 0x40000;
	else if (oddmr_data->data->dbi_version >= MTK_DBI_V2 || oddmr_data->data->od_version >= MTK_OD_V2)
		max_offset = 0x20000;

	if (offset >= max_offset || (offset % 4) != 0) {
		PCPR_ERR("%s: invalid addr 0x%x\n",
				__func__, offset);
		return;
	}

	tmp = readl(comp->regs + offset);
	tmp = (tmp & ~mask) | (value & mask);
	writel(tmp, comp->regs + offset);
}

inline void mtk_oddmr_write_cpu(struct mtk_ddp_comp *comp,
		unsigned int value, unsigned int offset)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	u32 max_offset = 0x2000;

	if (oddmr_data->data->dmr_version == MTK_DMR_V2)
		max_offset = 0x40000;
	else if (oddmr_data->data->dbi_version >= MTK_DBI_V2 || oddmr_data->data->od_version >= MTK_OD_V2)
		max_offset = 0x20000;

	if (offset >= max_offset || (offset % 4) != 0) {
		PCPR_ERR("%s: invalid addr 0x%x\n",
				__func__, offset);
		return;
	}
	writel(value, comp->regs + offset);
}

inline void mtk_oddmr_write(struct mtk_ddp_comp *comp, unsigned int value,
		unsigned int offset, void *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	u32 max_offset = 0x2000;

	if (comp == NULL) {
		PCPR_ERR("%s: invalid comp\n", __func__);
		return;
	}
	if (oddmr_data->data->dmr_version == MTK_DMR_V2)
		max_offset = 0x40000;
	else if (oddmr_data->data->dbi_version >= MTK_DBI_V2 || oddmr_data->data->od_version >= MTK_OD_V2)
		max_offset = 0x20000;

	if (offset >= max_offset || (offset % 4) != 0) {
		PCPR_ERR("%s: invalid addr 0x%x\n",
				__func__, offset);
		return;
	}
	if (handle != NULL) {
		cmdq_pkt_write((struct cmdq_pkt *)handle, comp->cmdq_base,
				comp->regs_pa + offset, value, ~0);
	} else {
		writel(value, comp->regs + offset);
	}
}

inline void mtk_oddmr_write_mask(struct mtk_ddp_comp *comp, unsigned int value,
		unsigned int offset, unsigned int mask, void *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	u32 max_offset = 0x2000;

	if (oddmr_data->data->dmr_version == MTK_DMR_V2)
		max_offset = 0x40000;
	else if (oddmr_data->data->dbi_version >= MTK_DBI_V2 || oddmr_data->data->od_version >= MTK_OD_V2)
		max_offset = 0x20000;

	if (offset >= max_offset || (offset % 4) != 0) {
		PCPR_ERR("%s: invalid addr 0x%x\n",
				__func__, offset);
		return;
	}

	if (handle != NULL) {
		cmdq_pkt_write((struct cmdq_pkt *)handle, comp->cmdq_base,
				comp->regs_pa + offset, value, mask);
	} else {
		mtk_oddmr_write_mask_cpu(comp, value, offset, mask);
	}
}

//config register with absolute PA address, value and mask.
inline void mtk_oddmr_register_write_mask_cpu(struct mtk_ddp_comp *comp,
		unsigned int addr, unsigned int value, unsigned int mask)
{
	unsigned int tmp;
	void __iomem *offset = 0;

	if ((addr % 4) != 0) {
		PCPR_ERR("%s: invalid addr 0x%x\n",
				__func__, addr);
		return;
	}

	tmp = readl(offset + addr);
	tmp = (tmp & ~mask) | (value & mask);
	writel(tmp, (offset + addr));
}

inline void mtk_oddmr_register_write_mask(struct mtk_ddp_comp *comp,
		unsigned int addr, unsigned int value, unsigned int mask, void *handle)
{
	if ((addr % 4) != 0) {
		PCPR_ERR("%s: invalid addr 0x%x\n",
				__func__, addr);
		return;
	}

	if (handle != NULL) {
		cmdq_pkt_write((struct cmdq_pkt *)handle, comp->cmdq_base,
				addr, value, mask);
	} else {
		mtk_oddmr_write_mask_cpu(comp, addr, value, mask);
	}
}

inline struct mtk_disp_oddmr *comp_to_oddmr(struct mtk_ddp_comp *comp)
{
	return container_of(comp, struct mtk_disp_oddmr, ddp_comp);
}

bool mtk_oddmr_is_svp_on_mtee(void)
{
	struct device_node *dt_node;

	dt_node = of_find_node_by_name(NULL, "MTEE");
	if (!dt_node)
		return false;

	return true;
}
/*
 * @addr init data from addr if needed, set to NULL when no need
 * @secu alloc svp iommu if needed
 */
inline struct mtk_drm_gem_obj *
mtk_oddmr_load_buffer(struct drm_crtc *crtc,
		size_t size, void *addr, bool secu)
{
	struct mtk_drm_gem_obj *gem;

	ODDMRAPI_LOG("+\n");

	if (!size) {
		DDPMSG("%s invalid size\n",
				__func__);
		return NULL;
	}
	if (secu) {
		//mtk_svp_page-uncached,mtk_mm-uncached
		gem = mtk_drm_gem_create_from_heap(crtc->dev,
				"mtk_svp_page-uncached", size);
	} else {
		gem = mtk_drm_gem_create(
				crtc->dev, size, true);
	}

	if (!gem) {
		DDPMSG("%s gem create fail\n", __func__);
		return NULL;
	}
	DDPMSG("%s gem create %p iommu %llx size %lu\n", __func__,
		gem->kvaddr, gem->dma_addr, size);

	if ((addr != NULL) && (!secu))
		memcpy(gem->kvaddr, addr, size);

	/* if demura and dbi opened at the same time need combine */

	return gem;
}

int mtk_oddmr_acquire_clock(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRAPI_LOG("%d+\n",
			atomic_read(&oddmr_data->oddmr_clock_ref));

	mutex_lock(&oddmr_data->primary_data->clock_lock);
	if (atomic_read(&oddmr_data->oddmr_clock_ref) == 0) {
		ODDMRFLOW_LOG("top clock is off\n");
		mutex_unlock(&oddmr_data->primary_data->clock_lock);
		return -EAGAIN;
	}
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_oddmr *oddmr1_data = comp_to_oddmr(oddmr_data->companion);

		if (atomic_read(&oddmr1_data->oddmr_clock_ref) == 0) {
			ODDMRFLOW_LOG("top clock is off\n");
			mutex_unlock(&oddmr_data->primary_data->clock_lock);
			return -EAGAIN;
		}
		atomic_inc(&oddmr1_data->oddmr_clock_ref);
	}
	atomic_inc(&oddmr_data->oddmr_clock_ref);
	mutex_unlock(&oddmr_data->primary_data->clock_lock);
	ODDMRAPI_LOG("%d-\n",
			atomic_read(&oddmr_data->oddmr_clock_ref));
	return 0;
}

int mtk_oddmr_release_clock(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRAPI_LOG("%d+\n",
			atomic_read(&oddmr_data->oddmr_clock_ref));

	mutex_lock(&oddmr_data->primary_data->clock_lock);
	if (atomic_read(&oddmr_data->oddmr_clock_ref) == 0) {
		ODDMRFLOW_LOG("top clock is off\n");
		mutex_unlock(&oddmr_data->primary_data->clock_lock);
		return -EAGAIN;
	}
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_oddmr *oddmr1_data = comp_to_oddmr(oddmr_data->companion);

		if (atomic_read(&oddmr1_data->oddmr_clock_ref) == 0) {
			ODDMRFLOW_LOG("top clock is off\n");
			mutex_unlock(&oddmr_data->primary_data->clock_lock);
			return -EAGAIN;
		}
		atomic_dec(&oddmr1_data->oddmr_clock_ref);
	}
	atomic_dec(&oddmr_data->oddmr_clock_ref);
	mutex_unlock(&oddmr_data->primary_data->clock_lock);
	ODDMRAPI_LOG("%d-\n",
			atomic_read(&oddmr_data->oddmr_clock_ref));
	return 0;
}

static inline void mtk_drm_oddmr_dbv_node_cpy(struct mtk_drm_oddmr_dbv_node *dst,
	struct mtk_drm_oddmr_dbv_node *src, bool need_free)
{
	if (!dst || !src)
		return;

	if (dst->DBV_node && need_free)
		vfree(dst->DBV_node);

	*dst = *src;

	dst->DBV_node = NULL;
}

static inline void mtk_drm_oddmr_dbv_node_free(struct mtk_drm_oddmr_dbv_node *data)
{
	if (data)
		return;

	if (data->DBV_node)
		vfree(data->DBV_node);

	data->DBV_node = NULL;
}

static inline void mtk_drm_oddmr_dbv_chg_cfg_cpy(struct mtk_drm_oddmr_dbv_chg_cfg *dst,
	struct mtk_drm_oddmr_dbv_chg_cfg *src, bool need_free)
{
	if (!dst || !src)
		return;

	if (need_free) {
		if (dst->reg_offset)
			vfree(dst->reg_offset);
		if (dst->reg_mask)
			vfree(dst->reg_mask);
		if (dst->reg_value)
			vfree(dst->reg_value);
	}

	*dst = *src;

	dst->reg_offset = NULL;
	dst->reg_mask = NULL;
	dst->reg_value = NULL;
}

static inline void mtk_drm_oddmr_dbv_chg_cfg_free(struct mtk_drm_oddmr_dbv_chg_cfg *data)
{
	if (!data)
		return;

	if (data->reg_offset)
		vfree(data->reg_offset);
	if (data->reg_mask)
		vfree(data->reg_mask);
	if (data->reg_value)
		vfree(data->reg_value);

	data->reg_offset = NULL;
	data->reg_mask = NULL;
	data->reg_value = NULL;
}

void mtk_oddmr_set_top_clk_force(struct mtk_ddp_comp *comp, uint32_t enable, struct cmdq_pkt *handle)
{
	uint32_t value = 0, mask = 0;

	ODDMRAPI_LOG("%d\n", enable);
	if (enable)
		SET_VAL_MASK(value, mask, 1, MT6991_REG_ODDMR_TOP_CLK_FORCE_EN);
	else
		SET_VAL_MASK(value, mask, 0, MT6991_REG_ODDMR_TOP_CLK_FORCE_EN);
	mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_TOP_CTR_3, mask, handle);
}

void mtk_oddmr_set_crop(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint32_t tile_overhead, comp_width, height;
	uint32_t reg_value, reg_mask, win_lr = 0;

	ODDMRAPI_LOG("+\n");
	reg_value = 0;
	reg_mask = 0;
	tile_overhead = oddmr_data->cfg.comp_overhead;
	comp_width = oddmr_data->cfg.comp_in_width;
	height = oddmr_data->cfg.height;
	if (oddmr_data->is_right_pipe)
		win_lr = 1;
	ODDMRAPI_LOG("comp_width %u tile_overhead %u win_lr %u+\n",
		comp_width, tile_overhead, win_lr);
	SET_VAL_MASK(reg_value, reg_mask, win_lr, REG_WINDOW_LR);
	SET_VAL_MASK(reg_value, reg_mask, tile_overhead, REG_GUARD_BAND_PIXEL);
	mtk_oddmr_write(comp, reg_value, DISP_ODDMR_CRP_CTR_2, pkg);
	//actual width
	mtk_oddmr_write(comp, comp_width - tile_overhead, DISP_ODDMR_CRP_CTR_0, pkg);
	mtk_oddmr_write(comp, height, DISP_ODDMR_CRP_CTR_1, pkg);
	mtk_oddmr_write(comp, !tile_overhead, DISP_ODDMR_TOP_CRP_BYPSS, pkg);
}

void mtk_oddmr_set_crop_dual(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	ODDMRAPI_LOG("+\n");
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

		mtk_oddmr_set_crop(comp, pkg);
		mtk_oddmr_set_crop(comp1, pkg);
	} else
		mtk_oddmr_write(comp, 1, DISP_ODDMR_TOP_CRP_BYPSS, pkg);
}

static int disp_oddmr_get_slc_uid(void)
{

	if (g_slc_gid <= 0)
		return ID_OD;
	else
		return ID_DMR;
}

int disp_oddmr_slc_request(struct mtk_ddp_comp *comp, enum DISP_ODDMR_SLC_IDX idx)
{
	struct slbc_gid_data data = {0};
	int uid, gid;
	int ret = 0;

	uid = disp_oddmr_get_slc_uid();
	if (uid < 0)
		return -1;

	mutex_lock(&g_slc_lock);

	/* Only the first caller triggers the hardware request */
	if (g_slc_state == ODDMR_SLC_UNINIT) {
		data.sign = SLC_DATA_MAGIC;
		gid = -1;
		ret = slbc_gid_request(uid, &gid, &data);
		if (g_slc_gid <= 0)
			g_slc_gid = gid;
		if (ret)
			PCPR_ERR("%s request failed %d\n", __func__, ret);
		else {
			g_slc_state = ODDMR_SLC_REQUESTED;
			DDPMSG("%s request success gid %d\n", __func__, g_slc_gid);
		}
	} else
		ODDMRFLOW_LOG("%s already requested, state %d\n", __func__, g_slc_state);

	mutex_unlock(&g_slc_lock);
	return ret;
}

int disp_oddmr_slc_valid(struct mtk_ddp_comp *comp, enum DISP_ODDMR_SLC_IDX idx)
{
	int uid;
	int ret = 0;

	uid = disp_oddmr_get_slc_uid();
	if (uid < 0)
		return -1;

	mutex_lock(&g_slc_lock);

	/* Mark this component as active */
	g_slc_votes |= BIT(idx);

	/* Trigger hardware validate only if it is the first vote */
	if (g_slc_state == ODDMR_SLC_REQUESTED) {
		ret = slbc_validate(uid, g_slc_gid);
		if (ret)
			PCPR_ERR("%s HW validate failed %d\n", __func__, ret);
		else {
			g_slc_state = ODDMR_SLC_VALID;
			DDPINFO("%s HW validate success gid %d by idx %d\n",
				__func__, g_slc_gid, idx);
		}
	} else {
		ODDMRFLOW_LOG("%s SLC already valid or invalid state, state %d, votes 0x%x\n",
			__func__, g_slc_state, g_slc_votes);
	}

	mutex_unlock(&g_slc_lock);
	return ret;
}

static int disp_oddmr_slc_invalid(struct mtk_ddp_comp *comp, enum DISP_ODDMR_SLC_IDX idx)
{
	int uid;
	int ret = 0;

	uid = disp_oddmr_get_slc_uid();
	if (uid < 0)
		return -1;

	mutex_lock(&g_slc_lock);

	/* Clear this component's vote */
	g_slc_votes &= ~BIT(idx);

	/* Trigger hardware invalidate only if no components are using SLC */
	if (g_slc_state == ODDMR_SLC_VALID && g_slc_votes == 0) {
		ret = slbc_invalidate(uid, g_slc_gid);
		if (ret)
			PCPR_ERR("%s HW invalidate failed %d\n", __func__, ret);
		else {
			g_slc_state = ODDMR_SLC_REQUESTED;
			DDPINFO("%s HW invalidate success gid %d\n", __func__, g_slc_gid);
		}
	} else {
		ODDMRFLOW_LOG("%s SLC still in use or wrong state, state %d, votes 0x%x\n",
			__func__, g_slc_state, g_slc_votes);
	}

	mutex_unlock(&g_slc_lock);
	return ret;
}

static void mtk_oddmr_fill_cfg(struct mtk_ddp_comp *comp, struct mtk_ddp_config *cfg)
{
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRAPI_LOG("+\n");
	oddmr_data->cfg.width = cfg->w;
	oddmr_data->cfg.height = cfg->h;

	if (!cfg->tile_overhead.is_support) {
		if (mtk_crtc->is_dual_pipe) {
			oddmr_data->cfg.comp_in_width = cfg->w / 2;
			oddmr_data->cfg.comp_overhead = 0;
			oddmr_data->cfg.total_overhead = 0;
		} else {
			oddmr_data->cfg.comp_in_width = cfg->w;
			oddmr_data->cfg.comp_overhead = 0;
			oddmr_data->cfg.total_overhead = 0;
		}
	}
}
static bool mtk_oddmr_drm_mode_to_oddmr_timg(struct drm_display_mode *mode,
		struct mtk_oddmr_timing *oddmr_mode)
{
	bool ret = false;

	ODDMRAPI_LOG("+\n");
	if ((mode != NULL) && (oddmr_mode != NULL)) {
		oddmr_mode->hdisplay = mode->hdisplay;
		oddmr_mode->vdisplay = mode->vdisplay;
		oddmr_mode->vrefresh = drm_mode_vrefresh(mode);
		ret = true;
	} else
		ret =  false;
	return ret;
}

static void mtk_oddmr_copy_oddmr_timg(struct mtk_oddmr_timing *dst,
		struct mtk_oddmr_timing *src)
{
	ODDMRAPI_LOG("+\n");
	dst->hdisplay = src->hdisplay;
	dst->vdisplay = src->vdisplay;
	dst->vrefresh = src->vrefresh;
	dst->mode_chg_index = src->mode_chg_index;
	dst->bl_level = src->bl_level;
}

bool mtk_oddmr_match_panelid(struct mtk_oddmr_panelid *read,
		struct mtk_oddmr_panelid *expected)
{
	int i;
	bool flag = true;

	ODDMRAPI_LOG("+\n");
	/* always return true if panelid in bin is zero*/
	if (expected->len == 0)
		return true;
	if (expected->len > 16)
		expected->len = 16;

	for (i = 0; i < expected->len; i++) {
		if (expected->data[i] != 0) {
			flag = false;
			break;
		}
	}
	if (flag == true)
		return flag;
	/* compare */
	flag = true;
	if (read->len > 16)
		read->len = 16;

	for (i = 0; i < read->len; i++) {
		if (expected->data[i] != read->data[i]) {
			flag = false;
			PCPR_ERR("%s, idx %d, expected %u but %u\n",
					__func__, i, expected->data[i], read->data[i]);
			break;
		}
	}
	return flag;
}

void mtk_oddmr_set_spr2rgb(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	uint32_t mask_2x2 = 0, spr_mask[6] = {0}, x_init = 0, spr_format = 0;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	bool is_right_pipe = false;
	uint32_t overhead, comp_width, width;
	uint32_t value = 0, mask = 0;
	bool dmr_support, od_support, dbi_support;

	if (oddmr_data->spr_enable == 0 || oddmr_data->spr_relay == 1)
		return;
	ODDMRAPI_LOG("+\n");
	is_right_pipe = oddmr_data->is_right_pipe;
	spr_format = oddmr_data->spr_format;
	overhead = oddmr_data->cfg.comp_overhead;
	comp_width = oddmr_data->cfg.comp_in_width;
	width = oddmr_data->cfg.width;
	dmr_support = oddmr_data->primary_data->dmr_support;
	od_support = oddmr_data->primary_data->od_support;
	dbi_support = oddmr_data->primary_data->dbi_support;
	switch (spr_format) {
	case MTK_PANEL_RGBG_BGRG_TYPE:
		mask_2x2 = 1;
		spr_mask[0] = 1;
		spr_mask[1] = 3;
		spr_mask[2] = 3;
		spr_mask[3] = 1;
		spr_mask[4] = 0;
		spr_mask[5] = 0;
		break;
	case MTK_PANEL_BGRG_RGBG_TYPE:
		mask_2x2 = 1;
		spr_mask[0] = 3;
		spr_mask[1] = 1;
		spr_mask[2] = 1;
		spr_mask[3] = 3;
		spr_mask[4] = 0;
		spr_mask[5] = 0;
		break;
	case MTK_PANEL_RGBRGB_BGRBGR_TYPE:
		mask_2x2 = 0;
		spr_mask[0] = 1;
		spr_mask[1] = 2;
		spr_mask[2] = 3;
		spr_mask[3] = 3;
		spr_mask[4] = 2;
		spr_mask[5] = 1;
		break;
	case MTK_PANEL_BGRBGR_RGBRGB_TYPE:
		mask_2x2 = 0;
		spr_mask[0] = 3;
		spr_mask[1] = 2;
		spr_mask[2] = 1;
		spr_mask[3] = 1;
		spr_mask[4] = 2;
		spr_mask[5] = 3;
		break;
	case MTK_PANEL_RGBRGB_BRGBRG_TYPE:
		mask_2x2 = 0;
		spr_mask[0] = 1;
		spr_mask[1] = 2;
		spr_mask[2] = 3;
		spr_mask[3] = 2;
		spr_mask[4] = 3;
		spr_mask[5] = 1;
		break;
	case MTK_PANEL_BRGBRG_RGBRGB_TYPE:
		mask_2x2 = 0;
		spr_mask[0] = 2;
		spr_mask[1] = 3;
		spr_mask[2] = 1;
		spr_mask[3] = 1;
		spr_mask[4] = 2;
		spr_mask[5] = 3;
		break;
	default:
		break;
	}

	if (oddmr_data->data->s2r_version >= MTK_S2R_V2) {
		mtk_oddmr_write(comp, mask_2x2, MT6991_DISP_ODDMR_REG_SPR_MASK_2X2, pkg);
		mtk_oddmr_write(comp, spr_mask[0], MT6991_DISP_ODDMR_REG_SPR_MASK_0, pkg);
		mtk_oddmr_write(comp, spr_mask[1], MT6991_DISP_ODDMR_REG_SPR_MASK_1, pkg);
		mtk_oddmr_write(comp, spr_mask[2], MT6991_DISP_ODDMR_REG_SPR_MASK_2, pkg);
		mtk_oddmr_write(comp, spr_mask[3], MT6991_DISP_ODDMR_REG_SPR_MASK_3, pkg);
		mtk_oddmr_write(comp, spr_mask[4], MT6991_DISP_ODDMR_REG_SPR_MASK_4, pkg);
		mtk_oddmr_write(comp, spr_mask[5], MT6991_DISP_ODDMR_REG_SPR_MASK_5, pkg);
		if (width % 2 == 1)
			width += 1;
		if (is_right_pipe) {
			//start idx of right pipe
			x_init = width - comp_width;
			x_init = mask_2x2 ? x_init % 2 : x_init % 3;
		}
		mtk_oddmr_write(comp, x_init, MT6991_DISP_ODDMR_REG_SPR_X_INIT, pkg);
		if (comp->mtk_crtc->is_dual_pipe)
			mtk_oddmr_write(comp, comp_width, MT6991_DISP_ODDMR_REG_SPR_PANEL_WIDTH, pkg);
		else
			mtk_oddmr_write(comp, width, MT6991_DISP_ODDMR_REG_SPR_PANEL_WIDTH, pkg);
		mtk_oddmr_write(comp, 1, MT6991_DISP_ODDMR_REG_SPR_COMP_EN, pkg);
		return;
	}

	if (oddmr_data->data->s2r_version == MTK_S2R_V1) {
		mtk_oddmr_write(comp, mask_2x2, DISP_ODDMR_REG_SPR_MASK_2X2, pkg);
		mtk_oddmr_write(comp, spr_mask[0], DISP_ODDMR_REG_SPR_MASK_0, pkg);
		mtk_oddmr_write(comp, spr_mask[1], DISP_ODDMR_REG_SPR_MASK_1, pkg);
		mtk_oddmr_write(comp, spr_mask[2], DISP_ODDMR_REG_SPR_MASK_2, pkg);
		mtk_oddmr_write(comp, spr_mask[3], DISP_ODDMR_REG_SPR_MASK_3, pkg);
		mtk_oddmr_write(comp, spr_mask[4], DISP_ODDMR_REG_SPR_MASK_4, pkg);
		mtk_oddmr_write(comp, spr_mask[5], DISP_ODDMR_REG_SPR_MASK_5, pkg);
		if (is_right_pipe) {
			//start idx of right pipe
			x_init = width - comp_width;
			x_init = mask_2x2 ? x_init % 2 : x_init % 3;
		}
		mtk_oddmr_write(comp, x_init, DISP_ODDMR_REG_SPR_X_INIT, pkg);
		if (comp->mtk_crtc->is_dual_pipe)
			mtk_oddmr_write(comp, comp_width, DISP_ODDMR_REG_SPR_PANEL_WIDTH, pkg);
		else
			mtk_oddmr_write(comp, width, DISP_ODDMR_REG_SPR_PANEL_WIDTH, pkg);
		mtk_oddmr_write(comp, 1, DISP_ODDMR_REG_SPR_COMP_EN, pkg);
	}
}

static void mtk_oddmr_set_spr2rgb_dual(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRAPI_LOG("+\n");
	if (oddmr_data->spr_enable == 0 || oddmr_data->spr_relay == 1)
		return;
	mtk_oddmr_set_spr2rgb(comp, pkg);
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

		mtk_oddmr_set_spr2rgb(comp1, pkg);
	}
}

static void mtk_oddmr_start(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	ODDMRLOW_LOG("%s oddmr_start\n", mtk_dump_comp_str(comp));
}

static void mtk_oddmr_stop(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRFLOW_LOG("%s oddmr_stop\n", mtk_dump_comp_str(comp));
	oddmr_data->qos_srt_dmrr = 0;
	oddmr_data->qos_srt_dbir = 0;
	oddmr_data->qos_srt_odr = 0;
	oddmr_data->qos_srt_odw = 0;
}

void mtk_oddmr_top_prepare(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint32_t value = 0, mask = 0;
	bool od_support = oddmr_data->primary_data->od_support;

	ODDMRAPI_LOG("+\n");

	if (oddmr_data->data->dbi_version == MTK_DBI_V3 ||
		oddmr_data->data->dmr_version >= MTK_DMR_V1 ||
		oddmr_data->data->od_version == MTK_OD_V3) {
		mtk_oddmr_write(comp, 32, MT6991_DISP_ODDMR_TOP_CTR_1, handle);
		mtk_oddmr_write(comp, 1, MT6991_DISP_ODDMR_TOP_CTR_2, handle);
		if (od_support == true && oddmr_data->primary_data->od_state >= ODDMR_LOAD_PARTS)
			SET_VAL_MASK(value, mask, 1, MT6991_REG_ODDMR_TOP_CLK_FORCE_EN);
		else
			SET_VAL_MASK(value, mask, 0, MT6991_REG_ODDMR_TOP_CLK_FORCE_EN);
		SET_VAL_MASK(value, mask, 0, MT6991_REG_ODDMR_BYPASS);
		mtk_oddmr_write_mask(comp, value,
			MT6991_DISP_ODDMR_TOP_CTR_3, mask, handle);
		return;
	}

	if (oddmr_data->data->dbi_version == MTK_DBI_V2 ||
		oddmr_data->data->dmr_version == MTK_DMR_V1 ||
		oddmr_data->data->od_version == MTK_OD_V2) {
		mtk_oddmr_write(comp, 32, MT6991_DISP_ODDMR_TOP_CTR_1, handle);
		mtk_oddmr_write(comp, 1, MT6991_DISP_ODDMR_TOP_CTR_2, handle);
		SET_VAL_MASK(value, mask, 0, MT6991_REG_ODDMR_TOP_CLK_FORCE_EN);
		if (oddmr_data->data->need_bypass_shadow == true) {
			SET_VAL_MASK(value, mask, 1, MT6991_REG_BYPASS_SHADOW);
			mtk_oddmr_write(comp, 3,
				MT6991_DISP_ODDMR_DBI_SHADOW_CTRL, handle);
			mtk_oddmr_write(comp, 3,
				MT6991_DISP_ODDMR_DMR_SHADOW_CTRL, handle);
			mtk_oddmr_write(comp, 1,
				MT6991_DISP_ODDMR_MURA_SHADOW_CTRL, handle);
			mtk_oddmr_write(comp, 3,
				MT6991_DISP_ODDMR_SPR_SHADOW_CTRL, handle);
		} else {
			SET_VAL_MASK(value, mask, 0, MT6991_REG_BYPASS_SHADOW);
			mtk_oddmr_write(comp, 0,
				MT6991_DISP_ODDMR_DBI_SHADOW_CTRL, handle);
			mtk_oddmr_write(comp, 0,
				MT6991_DISP_ODDMR_DMR_SHADOW_CTRL, handle);
			mtk_oddmr_write(comp, 0,
				MT6991_DISP_ODDMR_MURA_SHADOW_CTRL, handle);
			mtk_oddmr_write(comp, 0,
				MT6991_DISP_ODDMR_SPR_SHADOW_CTRL, handle);
		}
		SET_VAL_MASK(value, mask, 0, MT6991_REG_ODDMR_BYPASS);
		mtk_oddmr_write_mask(comp, value,
			MT6991_DISP_ODDMR_TOP_CTR_3, mask, handle);

		/* ODDMR input&output enable */
		value = 0;
		mask = 0;
		SET_VAL_MASK(value, mask, 1, MT6991_REG_ODDMR_OUTP_EN);
		SET_VAL_MASK(value, mask, 1, MT6991_REG_ODDMR_INP_EN);
		mtk_oddmr_write_mask(comp, value,
			MT6991_DISP_ODDMR_REG_ODDMR_OUTP_EN, mask, handle);

		/* ODDMR input&output size */
		mtk_oddmr_write(comp, oddmr_data->cfg.width,
			MT6991_DISP_ODDMR_REG_ODDMR_FRAME_WIDTH, handle);
		mtk_oddmr_write(comp, oddmr_data->cfg.height,
			MT6991_DISP_ODDMR_REG_ODDMR_FRAME_HEIGHT, handle);
		mtk_oddmr_write(comp, oddmr_data->cfg.width,
			MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_HSIZE, handle);
		mtk_oddmr_write(comp, oddmr_data->cfg.height,
			MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_VSIZE, handle);
		mtk_oddmr_write(comp, oddmr_data->cfg.width,
			MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_HSIZE, handle);
		mtk_oddmr_write(comp, oddmr_data->cfg.height,
			MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_VSIZE, handle);
		mtk_oddmr_write(comp, 0,
						MT6991_DISP_ODDMR_REG_DMR_CLK_EN, handle);
		return;
	}

	SET_VAL_MASK(value, mask, 1, REG_ODDMR_TOP_CLK_FORCE_EN);
	SET_VAL_MASK(value, mask, 1, REG_FORCE_COMMIT);
	if (oddmr_data->data->need_bypass_shadow == true)
		SET_VAL_MASK(value, mask, 1, REG_BYPASS_SHADOW);
	else
		SET_VAL_MASK(value, mask, 0, REG_BYPASS_SHADOW);
	mtk_oddmr_write_mask(comp, value,
			DISP_ODDMR_TOP_CTR_3, mask, handle);

}

static void mtk_oddmr_relay(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint32_t value = 0, mask = 0;

	ODDMRAPI_LOG("+\n");

	if (oddmr_data->data->dbi_version == MTK_DBI_V3 ||
		oddmr_data->data->dmr_version >= MTK_DMR_V1 ||
		oddmr_data->data->od_version >= MTK_OD_V3) {
		mtk_oddmr_write(comp, 32, MT6991_DISP_ODDMR_TOP_CTR_1, handle);
		mtk_oddmr_write(comp, 1, MT6991_DISP_ODDMR_TOP_CTR_2, handle);
		SET_VAL_MASK(value, mask, 0, MT6991_REG_ODDMR_TOP_CLK_FORCE_EN);
		SET_VAL_MASK(value, mask, 0, MT6991_REG_ODDMR_BYPASS);
		mtk_oddmr_write_mask(comp, value,
			MT6991_DISP_ODDMR_TOP_CTR_3, mask, handle);
		return;
	}

	if (oddmr_data->data->dbi_version == MTK_DBI_V2 ||
		oddmr_data->data->dmr_version == MTK_DMR_V1 ||
		oddmr_data->data->od_version == MTK_OD_V2) {
		mtk_oddmr_write(comp, 32, MT6991_DISP_ODDMR_TOP_CTR_1, handle);
		mtk_oddmr_write(comp, 1, MT6991_DISP_ODDMR_TOP_CTR_2, handle);

		/* ODDMR relay */
		SET_VAL_MASK(value, mask, 0, MT6991_REG_ODDMR_TOP_CLK_FORCE_EN);
		if (oddmr_data->data->need_bypass_shadow == true)
			SET_VAL_MASK(value, mask, 1, MT6991_REG_BYPASS_SHADOW);
		else
			SET_VAL_MASK(value, mask, 0, MT6991_REG_BYPASS_SHADOW);
		SET_VAL_MASK(value, mask, 0, MT6991_REG_ODDMR_BYPASS);
		mtk_oddmr_write_mask(comp, value,
			MT6991_DISP_ODDMR_TOP_CTR_3, mask, handle);

		/* DMR&DBI clock off*/
		mtk_oddmr_write(comp, 0,
			MT6991_DISP_ODDMR_REG_DMR_CLK_EN, handle);

		/* ODDMR input&output enable */
		value = 0;
		mask = 0;
		SET_VAL_MASK(value, mask, 1, MT6991_REG_ODDMR_OUTP_EN);
		SET_VAL_MASK(value, mask, 1, MT6991_REG_ODDMR_INP_EN);
		mtk_oddmr_write_mask(comp, value,
			MT6991_DISP_ODDMR_REG_ODDMR_OUTP_EN, mask, handle);

		/* ODDMR input&output size */
		mtk_oddmr_write(comp, oddmr_data->cfg.width,
			MT6991_DISP_ODDMR_REG_ODDMR_FRAME_WIDTH, handle);
		mtk_oddmr_write(comp, oddmr_data->cfg.height,
			MT6991_DISP_ODDMR_REG_ODDMR_FRAME_HEIGHT, handle);
		mtk_oddmr_write(comp, oddmr_data->cfg.width,
			MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_HSIZE, handle);
		mtk_oddmr_write(comp, oddmr_data->cfg.height,
			MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_VSIZE, handle);
		mtk_oddmr_write(comp, oddmr_data->cfg.width,
			MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_HSIZE, handle);
		mtk_oddmr_write(comp, oddmr_data->cfg.height,
			MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_VSIZE, handle);
	}
}

static void mtk_oddmr_prepare(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	unsigned int postalign_en = comp->mtk_crtc->panel_ext->params->spr_params.postalign_en;
	bool dmr_support, od_support, dbi_support;
	int ret;

	ODDMRAPI_LOG("+\n");
	mtk_ddp_comp_clk_prepare(comp);
	if (oddmr_data->data->od_tc_support && oddmr_data->od_tc_clk) {
		ret = clk_prepare_enable(oddmr_data->od_tc_clk);
		if (ret)
			PCPR_ERR("clk prepare enable failed:%s od_tc_clk\n",
					mtk_dump_comp_str(comp));
	}
	dmr_support = oddmr_data->primary_data->dmr_support;
	od_support = oddmr_data->primary_data->od_support;
	dbi_support = oddmr_data->primary_data->dbi_support;
	if (od_support || dmr_support || dbi_support ||
		((comp->mtk_crtc->panel_ext->params->spr_params.enable == 1) &&
		(comp->mtk_crtc->panel_ext->params->spr_params.relay == 0) &&
		postalign_en == 0))
		mtk_oddmr_top_prepare(comp, NULL);
	else
		mtk_oddmr_relay(comp, NULL);

	if (od_support)
		mtk_oddmr_od_prepare(comp, NULL);

	atomic_set(&oddmr_data->oddmr_clock_ref, 1);
}

static void mtk_oddmr_unprepare(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRAPI_LOG("+\n");
	mutex_lock(&oddmr_data->primary_data->clock_lock);
	atomic_dec(&oddmr_data->oddmr_clock_ref);
	while (atomic_read(&oddmr_data->oddmr_clock_ref) > 0) {
		mutex_unlock(&oddmr_data->primary_data->clock_lock);
		DDPINFO("waiting for oddmr_lock, %d\n",
				atomic_read(&oddmr_data->oddmr_clock_ref));
		usleep_range(50, 100);
		mutex_lock(&oddmr_data->primary_data->clock_lock);
	}
	mutex_unlock(&oddmr_data->primary_data->clock_lock);
	mtk_ddp_comp_clk_unprepare(comp);
	if (oddmr_data->data->od_tc_support && oddmr_data->od_tc_clk)
		clk_disable_unprepare(oddmr_data->od_tc_clk);
}

static void mtk_disp_oddmr_config_overhead(struct mtk_ddp_comp *comp, struct mtk_ddp_config *cfg)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	uint32_t comp_overhead;
	bool dmr_support, od_support, dbi_support;

	ODDMRAPI_LOG("+\n");

	dmr_support = oddmr_data->primary_data->dmr_support;
	od_support = oddmr_data->primary_data->od_support;
	dbi_support = oddmr_data->primary_data->dbi_support;
	if (cfg->tile_overhead.is_support) {
		//TODO: dmr blocksize
		if (mtk_crtc->is_dual_pipe)
			comp_overhead = oddmr_data->data->tile_overhead;
		else
			comp_overhead = 0;
		dmr_support = comp->mtk_crtc->panel_ext->params->is_support_dmr;
		od_support = comp->mtk_crtc->panel_ext->params->is_support_od;
		if (!dmr_support && !od_support)
			comp_overhead = 0;
		if (oddmr_data->is_right_pipe) {
			cfg->tile_overhead.right_in_width += comp_overhead;
			cfg->tile_overhead.right_overhead += comp_overhead;
			oddmr_data->cfg.comp_overhead = comp_overhead;
			oddmr_data->cfg.comp_in_width = cfg->tile_overhead.right_in_width;
			oddmr_data->cfg.total_overhead = cfg->tile_overhead.right_overhead;
		} else {
			cfg->tile_overhead.left_in_width += comp_overhead;
			cfg->tile_overhead.left_overhead += comp_overhead;
			oddmr_data->cfg.comp_overhead = comp_overhead;
			oddmr_data->cfg.comp_in_width = cfg->tile_overhead.left_in_width;
			oddmr_data->cfg.total_overhead = cfg->tile_overhead.left_overhead;
		}
	}
}

static void mtk_disp_oddmr_config_overhead_v(struct mtk_ddp_comp *comp,
	struct total_tile_overhead_v  *tile_overhead_v)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	unsigned int oddmr_overhead_v = 0;
	unsigned int dbi_overhead_v = 0;

	DDPDBG("%s line: %d\n", __func__, __LINE__);

	if ( comp->mtk_crtc->panel_ext->params->is_support_dbi == true)
		oddmr_overhead_v += dbi_overhead_v;

	/*set component overhead*/
	oddmr_data->tile_overhead_v.comp_overhead_v = oddmr_overhead_v;
	/*add component overhead on total overhead*/
	tile_overhead_v->top_overhead_v +=
			oddmr_data->tile_overhead_v.comp_overhead_v;
	tile_overhead_v->bot_overhead_v +=
			oddmr_data->tile_overhead_v.comp_overhead_v;
	/*copy from total overhead info*/
	oddmr_data->tile_overhead_v.top_overhead_v =
				tile_overhead_v->top_overhead_v;
	oddmr_data->tile_overhead_v.bot_overhead_v =
				tile_overhead_v->bot_overhead_v;
}

void mtk_oddmr_top_config(struct mtk_ddp_comp *comp,
	struct mtk_ddp_config *cfg, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint32_t value = 0, mask = 0;

	/* TOP SPR2RGB BYPASS */
	if (oddmr_data->primary_data->od_support ||
		oddmr_data->primary_data->dmr_support ||
		oddmr_data->primary_data->dbi_support) {
		if (oddmr_data->data->s2r_version == MTK_S2R_V1) {
			mtk_oddmr_write(comp, 0, DISP_ODDMR_TOP_S2R_BYPASS, handle);
		} else if (oddmr_data->data->s2r_version >= MTK_S2R_V2) {
			SET_VAL_MASK(value, mask, 0, MT6991_REG_SPR2RGB_BYPASS);
			SET_VAL_MASK(value, mask, 0, MT6991_REG_OD_SPR2RGB_BYPASS);
			mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_TOP_OD_S2R_BYPASS,
				mask, handle);
		}
	}

	if (oddmr_data->data->dbi_version == MTK_DBI_V3 || oddmr_data->data->od_version >= MTK_OD_V3) {
		/* enable ODDMR irq */
		if (oddmr_data->oddmr_irq_en == 1)
			mtk_oddmr_write(comp, 0xffff, DISP_ODDMR_IRQ_CTR_1, handle);

		if (oddmr_data->data->need_bypass_shadow == true) {
			value = 0; mask = 0;
			SET_VAL_MASK(value, mask, 1, BYPASS_SHADOW);
			mtk_oddmr_write_mask(comp, value, DISP_ODDMR_TOP_SHADOW_CTRL, mask, handle);
			value = 0; mask = 0;
			SET_VAL_MASK(value, mask, 1, OD_BYPASS_SHADOW);
			mtk_oddmr_write_mask(comp, value, DISP_ODDMR_OD_SHADOW_CTRL, mask, handle);
			value = 0; mask = 0;
			SET_VAL_MASK(value, mask, 1, MURA_BYPASS_SHADOW);
			mtk_oddmr_write_mask(comp, value, DISP_ODDMR_MURA_SHADOW_CTRL, mask, handle);
			value = 0; mask = 0;
			SET_VAL_MASK(value, mask, 1, DMR_BYPASS_SHADOW);
			mtk_oddmr_write_mask(comp, value, DISP_ODDMR_DMR_SHADOW_CTRL, mask, handle);
			value = 0; mask = 0;
			SET_VAL_MASK(value, mask, 1, AREAL_BYPASS_SHADOW);
			mtk_oddmr_write_mask(comp, value, DISP_ODDMR_AREAL_SHADOW_CTRL, mask, handle);
			value = 0; mask = 0;
			SET_VAL_MASK(value, mask, 1, DBI_BYPASS_SHADOW);
			mtk_oddmr_write_mask(comp, value, DISP_ODDMR_DBI_SHADOW_CTRL, mask, handle);
			value = 0; mask = 0;
			SET_VAL_MASK(value, mask, 1, SPR2RGB_BYPASS_SHADOW);
			mtk_oddmr_write_mask(comp, value, DISP_ODDMR_SPR_SHADOW_CTRL, mask, handle);
			value = 0; mask = 0;
			SET_VAL_MASK(value, mask, 1, OD_SPR2RGB_BYPASS_SHADOW);
			mtk_oddmr_write_mask(comp, value, DISP_ODDMR_OD_SPR_SHADOW_CTRL, mask, handle);
		}
		/* ODDMR input&output enable */
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 1, MT6993_REG_ODDMR_OUTP_EN);
		SET_VAL_MASK(value, mask, 1, MT6993_REG_ODDMR_OUTP_SUB_EN);
		SET_VAL_MASK(value, mask, 1, MT6993_REG_ODDMR_INP_EN);
		mtk_oddmr_write_mask(comp, value,
			MT6993_DISP_ODDMR_REG_ODDMR_OUTP_EN, mask, handle);
		/* ODDMR input&output size */
		mtk_oddmr_write(comp, oddmr_data->cfg.width,
			MT6991_DISP_ODDMR_REG_ODDMR_FRAME_WIDTH, handle);
		mtk_oddmr_write(comp, oddmr_data->cfg.height,
			MT6991_DISP_ODDMR_REG_ODDMR_FRAME_HEIGHT, handle);
		mtk_oddmr_write(comp, oddmr_data->cfg.width,
			MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_HSIZE, handle);
		mtk_oddmr_write(comp, oddmr_data->cfg.height,
			MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_VSIZE, handle);
		mtk_oddmr_write(comp, oddmr_data->cfg.width,
			MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_HSIZE, handle);
		mtk_oddmr_write(comp, oddmr_data->cfg.height,
			MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_VSIZE, handle);

		mtk_oddmr_write(comp, oddmr_data->cfg.width,
			DISP_ODDMR_OUTP_SUB_IN_HSIZE, handle);
		mtk_oddmr_write(comp, oddmr_data->cfg.height,
			DISP_ODDMR_OUTP_SUB_IN_VSIZE, handle);
		mtk_oddmr_write(comp, oddmr_data->cfg.width,
			DISP_ODDMR_OUTP_SUB_OUT_HSIZE, handle);
		mtk_oddmr_write(comp, oddmr_data->cfg.height,
			DISP_ODDMR_OUTP_SUB_OUT_VSIZE, handle);
	}
}

static void mtk_oddmr_first_cfg(struct mtk_ddp_comp *comp,
		struct mtk_ddp_config *cfg, struct cmdq_pkt *handle)
{
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_ddp_comp *out_comp = NULL;
	int crtc_idx;
	unsigned int postalign_en;
	bool dmr_support, od_support, dbi_support;

	DDPMSG("%s+\n", __func__);
	dmr_support = oddmr_data->primary_data->dmr_support;
	od_support = oddmr_data->primary_data->od_support;
	dbi_support = oddmr_data->primary_data->dbi_support;
	postalign_en = comp->mtk_crtc->panel_ext->params->spr_params.postalign_en;
	/* get spr status */
	oddmr_data->spr_enable = comp->mtk_crtc->panel_ext->params->spr_params.enable;
	oddmr_data->spr_relay = comp->mtk_crtc->panel_ext->params->spr_params.relay;
	oddmr_data->spr_format = comp->mtk_crtc->panel_ext->params->spr_params.spr_format_type;
	mutex_lock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
	oddmr_data->od_user_gain = 64;
	if (oddmr_data->data->od_version >= MTK_OD_V4)
		oddmr_data->od_user_gain2 = 64;
	mutex_unlock(&oddmr_data->primary_data->od_primary.od_load_param_lock);
	/* read panelid */
	crtc_idx = drm_crtc_index(&mtk_crtc->base);
	if (crtc_idx == 0)
		out_comp = mtk_ddp_comp_request_output(mtk_crtc);
	if (out_comp && (dmr_support || od_support))
		out_comp->funcs->io_cmd(out_comp, NULL, DSI_READ_PANELID, &oddmr_data->primary_data->panelid);
	mtk_oddmr_fill_cfg(comp, cfg);
	if (dmr_support || od_support ||
		((comp->mtk_crtc->panel_ext->params->spr_params.enable == 1) &&
		(comp->mtk_crtc->panel_ext->params->spr_params.relay == 0) &&
		postalign_en == 0)) {
		mtk_oddmr_set_spr2rgb(comp, handle);
		if (oddmr_data->data->od_version < MTK_OD_V2) {
			if (comp->mtk_crtc->is_dual_pipe)
				mtk_oddmr_set_crop(comp, NULL);
			else
				mtk_oddmr_write(comp, 1, DISP_ODDMR_TOP_CRP_BYPSS, NULL);
		}
	}
	mtk_oddmr_top_config(comp, cfg, handle);
	DDPMSG("%s dmr %d od %d dbi %d-\n", __func__, dmr_support, od_support, dbi_support);
}

static void mtk_oddmr_remap_set_enable(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *pkg, bool en)
{
	int enable = en;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint32_t value = 0, mask = 0;

	ODDMRAPI_LOG("%d\n", enable);
	if (oddmr_data->data->dbi_version == MTK_DBI_V2 || oddmr_data->data->dbi_version == MTK_DBI_V3 ||
		oddmr_data->data->dmr_version >= MTK_DMR_V1) {
		if (en) {
			mtk_oddmr_write(comp, 1,
				MT6991_DISP_ODDMR_REG_SPR_REMAP_EN, pkg);
			SET_VAL_MASK(value, mask, 0, MT6991_REG_SPR2RGB_BYPASS);
			if (oddmr_data->data->od_version >= MTK_OD_V2)
				SET_VAL_MASK(value, mask, 0, MT6991_REG_OD_SPR2RGB_BYPASS);
			mtk_oddmr_write_mask(comp, value,
				MT6991_DISP_ODDMR_TOP_OD_S2R_BYPASS,
				mask, pkg);
		} else
			mtk_oddmr_write(comp, 0,
				MT6991_DISP_ODDMR_REG_SPR_REMAP_EN, pkg);
		return;
	}

	if (en) {
		mtk_oddmr_write_mask(comp, 1,
			DISP_ODDMR_REG_SPR_REMAP_EN, 0xffffffff, pkg);
		mtk_oddmr_write_mask(comp, 0,
			DISP_ODDMR_TOP_S2R_BYPASS, 0xffffffff, pkg);
	} else
		mtk_oddmr_write_mask(comp, 0,
			DISP_ODDMR_REG_SPR_REMAP_EN, 0xffffffff, pkg);
}

void mtk_oddmr_remap_gain_update(struct mtk_ddp_comp *comp,
	enum mtk_oddmr_remap_ctrl remap_ctrl, struct mtk_oddmr_remap_user_info user_info)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	unsigned int target_gain = 0;
	unsigned int i = 0;

	ODDMRLOW_LOG("user:%d reduce_offset:%d remap_gain:%d remap_ctrl:%d\n",
		user_info.user, user_info.reduce_offset, user_info.remap_gain, remap_ctrl);
	if (remap_ctrl == USER_REGISTER) {
		if (((0x1 << user_info.user) & oddmr_data->remap_data.remap_user) == 1)
			DDPMSG("user %d has already been registered\n", user_info.user);
		else
			oddmr_data->remap_data.remap_user |= (0x1 << user_info.user);
	} else if (remap_ctrl == USER_UNREGISTER) {
		if (((0x1 << user_info.user) & oddmr_data->remap_data.remap_user) == 0) {
			DDPMSG("user %d has already been unregistered\n", user_info.user);
			return;
		}
		oddmr_data->remap_data.remap_user &= (~(0x1 << user_info.user));
	}

	switch(user_info.user) {
	case REMAP_USER_OD:
	case REMAP_USER_DMR:
	case REMAP_USER_DBI:
	case REMAP_USER_CUST:
		for (i = 0; i < MAX_REMAP_USER_NUM; i++)
			if (user_info.user == i)
				break;
		if (((0x1 << user_info.user) & oddmr_data->remap_data.remap_user) == 0) {
			DDPMSG("user %d is unregistered\n", user_info.user);
			oddmr_data->remap_data.user_info[i].reduce_offset = 0;
			oddmr_data->remap_data.user_info[i].remap_gain = MAX_REMAP_GAIN;
			return;
		}
		oddmr_data->remap_data.user_info[i].reduce_offset =
			(user_info.reduce_offset > MAX_REDUCE_OFFSET) ? MAX_REDUCE_OFFSET : user_info.reduce_offset;
		oddmr_data->remap_data.user_info[i].remap_gain =
			(user_info.remap_gain > MAX_REMAP_GAIN) ? MAX_REMAP_GAIN : user_info.remap_gain;
		break;
	default:
		PCPR_ERR("remap user:%d is invalid\n", user_info.user);
		break;
	}
}

static void mtk_oddmr_remap_config(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	unsigned int remap_gain, remap_gain_prod = MAX_REMAP_GAIN, reduce_offset_sum = 0;
	int i, gain_offset;

	for (i = 0; i < MAX_REMAP_USER_NUM; i++) {
		ODDMRLOW_LOG("i:%d user:%d reduce_offset:%d remap_gain:%d\n", i,
			oddmr_data->remap_data.user_info[i].user,
			oddmr_data->remap_data.user_info[i].reduce_offset,
			oddmr_data->remap_data.user_info[i].remap_gain);
		reduce_offset_sum += oddmr_data->remap_data.user_info[i].reduce_offset;
		remap_gain_prod = (remap_gain_prod * oddmr_data->remap_data.user_info[i].remap_gain) / MAX_REMAP_GAIN;
	}
	reduce_offset_sum = (reduce_offset_sum > MAX_REDUCE_OFFSET) ? MAX_REDUCE_OFFSET : reduce_offset_sum;
	remap_gain_prod = (remap_gain_prod > MAX_REMAP_GAIN) ? MAX_REMAP_GAIN : remap_gain_prod;
	remap_gain = (remap_gain_prod * (MAX_REDUCE_OFFSET - reduce_offset_sum)) / MAX_REDUCE_OFFSET;

	/* target remap gain has been updated */
	if (oddmr_data->remap_data.trs_en) {
		if (remap_gain != oddmr_data->remap_data.target_remap_gain)
			oddmr_data->remap_data.target_remap_gain = remap_gain;
		gain_offset =
			oddmr_data->remap_data.target_remap_gain -oddmr_data->remap_data.cur_remap_gain;
		if (gain_offset > 0) {
			if (gain_offset < oddmr_data->remap_data.trs_step)
				oddmr_data->remap_data.cur_remap_gain = oddmr_data->remap_data.target_remap_gain;
			else
				oddmr_data->remap_data.cur_remap_gain += oddmr_data->remap_data.trs_step;
		} else if (gain_offset < 0) {
			if (gain_offset > -oddmr_data->remap_data.trs_step)
				oddmr_data->remap_data.cur_remap_gain = oddmr_data->remap_data.target_remap_gain;
			else
				oddmr_data->remap_data.cur_remap_gain -= oddmr_data->remap_data.trs_step;
		} else {
			ODDMRLOW_LOG("oddmr remap gain transition is finish");
			comp->mtk_crtc->oddmr_remap_update = false;
		}
	} else {
		if (remap_gain != oddmr_data->remap_data.target_remap_gain)
			oddmr_data->remap_data.target_remap_gain = remap_gain;
		oddmr_data->remap_data.cur_remap_gain = remap_gain;
		comp->mtk_crtc->oddmr_remap_update = false;
	}

	ODDMRLOW_LOG("remap_gain:%d target_remap_gain:%d cur_remap_gain:%d remap_user:%d\n",
		remap_gain, oddmr_data->remap_data.target_remap_gain,
		oddmr_data->remap_data.cur_remap_gain, oddmr_data->remap_data.remap_user);
	if (gain_offset == 0 && oddmr_data->remap_data.remap_user == 0) {
		mtk_oddmr_remap_set_enable(comp, handle, 0);
	} else {
		if (oddmr_data->data->dbi_version >= MTK_DBI_V2)
			mtk_oddmr_write(comp, oddmr_data->remap_data.cur_remap_gain,
				MT6991_DISP_ODDMR_REG_SPR_REMAP_GAIN, handle);
		else
			mtk_oddmr_write(comp, oddmr_data->remap_data.cur_remap_gain,
				DISP_ODDMR_REG_SPR_REMAP_GAIN, handle);
		mtk_oddmr_remap_set_enable(comp, handle, 1);
	}
}

void mtk_oddmr_dmr_set_slc(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle, int ar)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	int value, mask;

	if (oddmr_data->use_slc[DMR_SLC] && g_slc_state == ODDMR_SLC_VALID) {
		value = 0;
		mask = 0;
		SET_VAL_MASK(value, mask, ar, REG_DMR_SLC_AR);
		// slc_bid
		SET_VAL_MASK(value, mask, DMR_SLC, REG_DMR_SLC_BID);
		// slc_gid
		if (g_slc_gid <= 0)
			SET_VAL_MASK(value, mask, DISP_ODDMR_SLC_GID, REG_DMR_SLC_GID);
		else
			SET_VAL_MASK(value, mask, g_slc_gid, REG_DMR_SLC_GID);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_DMR_GUSER_CTRL_1, mask, handle);
	}
}

void mtk_oddmr_dbi_set_slc(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle, int ar)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	int value, mask;

	if (oddmr_data->use_slc[DBI_SLC] && g_slc_state == ODDMR_SLC_VALID) {
		value = 0;
		mask = 0;
		SET_VAL_MASK(value, mask, ar, REG_DBI_SLC_AR);
		// slc_bid
		SET_VAL_MASK(value, mask, DBI_SLC, REG_DBI_SLC_BID);
		// slc_gid
		if (g_slc_gid <= 0)
			SET_VAL_MASK(value, mask, DISP_ODDMR_SLC_GID, REG_DBI_SLC_GID);
		else
			SET_VAL_MASK(value, mask, g_slc_gid, REG_DBI_SLC_GID);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_DBI_GUSER_CTRL_1, mask, handle);
	}
}

void mtk_oddmr_od_set_slc(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle, int ar, int aw)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	int val_r, val_w, mask_r, mask_w;

	if (oddmr_data->use_slc[OD_SLC] && g_slc_state == ODDMR_SLC_VALID) {
		val_r = 0;
		val_w = 0;
		mask_r = 0;
		mask_w = 0;
		// odw_slc
		SET_VAL_MASK(val_r, mask_r, ar, REG_ODR_SLC_AR);
		SET_VAL_MASK(val_w, mask_w, aw, REG_ODW_SLC_AR);

		// slc_bid
		SET_VAL_MASK(val_r, mask_r, OD_SLC, REG_ODR_SLC_BID);
		SET_VAL_MASK(val_w, mask_w, OD_SLC, REG_ODW_SLC_BID);

		// odw_gid
		SET_VAL_MASK(val_r, mask_r, DISP_ODDMR_SLC_GID, REG_ODR_SLC_GID);
		SET_VAL_MASK(val_w, mask_w, DISP_ODDMR_SLC_GID, REG_ODW_SLC_GID);

		mtk_oddmr_write_mask(comp, val_r, DISP_ODDMR_ODR_GUSER_CTRL_1, mask_r, handle);
		mtk_oddmr_write_mask(comp, val_w, DISP_ODDMR_ODW_GUSER_CTRL_1, mask_w, handle);
	}
}

static void mtk_oddmr_s2r_config(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint32_t value = 0, mask = 0;

	if (oddmr_data->s2r_bypass || oddmr_data->spr_enable == 0 || oddmr_data->spr_relay == 1)
		return;

	if (!(oddmr_data->primary_data->od_support || oddmr_data->primary_data->dmr_support ||
		oddmr_data->primary_data->dbi_support))
		return;

	if (oddmr_data->primary_data->od_state < ODDMR_INIT_DONE &&
		oddmr_data->primary_data->dmr_state < ODDMR_INIT_DONE &&
		oddmr_data->primary_data->dbi_state < ODDMR_INIT_DONE &&
		comp->mtk_crtc->panel_ext->params->spr_params.postalign_en == 1)
		return;

	if (oddmr_data->data->s2r_version == MTK_S2R_V1)
		mtk_oddmr_set_spr2rgb(comp, handle);
	else if (oddmr_data->data->s2r_version == MTK_S2R_V2) {
		switch(oddmr_data->spr_format) {
		case MTK_PANEL_RGBG_BGRG_TYPE:
		case MTK_PANEL_BGRG_RGBG_TYPE:
			SET_VAL_MASK(value, mask, 0, MT6991_REG_OD_SPR_MODE);
			SET_VAL_MASK(value, mask, 0, MT6991_REG_DMR_SPR_MODE);
			mtk_oddmr_write_mask(comp, value,
				MT6991_DISP_ODDMR_REG_DMR_SPR_MODE, mask, handle);
			mtk_oddmr_set_spr2rgb(comp, handle);
			break;
		case MTK_PANEL_RGBRGB_BGRBGR_TYPE:
		case MTK_PANEL_BGRBGR_RGBRGB_TYPE:
		case MTK_PANEL_RGBRGB_BRGBRG_TYPE:
		case MTK_PANEL_BRGBRG_RGBRGB_TYPE:
			value = 0; mask = 0;
			SET_VAL_MASK(value, mask, 1, MT6991_REG_OD_SPR_MODE);
			SET_VAL_MASK(value, mask, 1, MT6991_REG_OD_DELTA_MODE_ODD);
			SET_VAL_MASK(value, mask, 1, MT6991_REG_OD_DELTA_MODE_EVEN);
			SET_VAL_MASK(value, mask, 1, MT6991_REG_DMR_SPR_MODE);
			SET_VAL_MASK(value, mask, 1, MT6991_REG_DMR_DELTA_MODE_ODD);
			SET_VAL_MASK(value, mask, 1, MT6991_REG_DMR_DELTA_MODE_EVEN);
			mtk_oddmr_write_mask(comp, value,
				MT6991_DISP_ODDMR_REG_DMR_SPR_MODE, mask, handle);
			break;
		default:
			break;
		}
	} else if (oddmr_data->data->s2r_version == MTK_S2R_V3) {
		SET_VAL_MASK(value, mask, 0, MT6991_REG_DMR_SPR_MODE);
		mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_REG_DMR_SPR_MODE, mask, handle);
		mtk_oddmr_set_spr2rgb(comp, handle);
	}
}

static void mtk_oddmr_s2r_bypass(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, bool s2r_bypass)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRFLOW_LOG("%s+\n", mtk_dump_comp_str(comp));
	oddmr_data->s2r_bypass = s2r_bypass;
	if (oddmr_data->data->s2r_version == MTK_S2R_V1)
		mtk_oddmr_write(comp, !s2r_bypass, DISP_ODDMR_REG_SPR_COMP_EN, handle);
	else
		mtk_oddmr_write(comp, !s2r_bypass, MT6991_DISP_ODDMR_REG_SPR_COMP_EN, handle);
}

static void mtk_oddmr_config(struct mtk_ddp_comp *comp,
		struct mtk_ddp_config *cfg,
		struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	unsigned int postalign_en = 0;
	bool dmr_support, od_support;

	if (!comp->mtk_crtc || !comp->mtk_crtc->panel_ext || oddmr_data == NULL) {
		ODDMRFLOW_LOG("comp is invalid-\n");
		return;
	}
	dmr_support = oddmr_data->primary_data->dmr_support;
	od_support = oddmr_data->primary_data->od_support;
	if (comp->mtk_crtc->panel_ext->params)
		postalign_en = comp->mtk_crtc->panel_ext->params->spr_params.postalign_en;

	mtk_oddmr_fill_cfg(comp, cfg);
	mtk_oddmr_top_config(comp, cfg, handle);
	if (od_support || dmr_support) {
		if (oddmr_data->data->od_version < MTK_OD_V2) {
			//crop off
			if (comp->mtk_crtc->is_dual_pipe)
				mtk_oddmr_set_crop(comp, NULL);
			else
				mtk_oddmr_write(comp, 1, DISP_ODDMR_TOP_CRP_BYPSS, NULL);
		}
	}

	mtk_oddmr_od_config(comp, handle);

	mutex_lock(&oddmr_data->primary_data->dmr_data_lock);
	mtk_oddmr_dmr_srt_cal(comp, oddmr_data->dmr_enable);
	mtk_oddmr_dmr_config(comp, handle);
	if (oddmr_data->data->dmr_version == MTK_DMR_V2)
		mtk_oddmr_bigdmr_config(comp, handle);
	mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);

	mtk_oddmr_s2r_config(comp, handle);

	mtk_oddmr_dbi_config(comp,handle);
	mtk_oddmr_set_dbi_enable(comp, oddmr_data->dbi_enable, handle);
	mtk_oddmr_remap_config(comp, handle);
}

int mtk_oddmr_analysis(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	bool dmr_support, od_support, dbi_support;
	unsigned int cur_binset_idx = atomic_read(&oddmr_data->dmr_data.cur_binset_idx);
	int cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);

	dmr_support = oddmr_data->primary_data->dmr_support;
	od_support = oddmr_data->primary_data->od_support;
	dbi_support = oddmr_data->primary_data->dbi_support;

	DDPDUMP("== %s ANALYSIS:0x%pa ==\n", mtk_dump_comp_str(comp), &comp->regs_pa);
	DDPDUMP("od_support %d dmr_support %d dbi_support %d\n", od_support, dmr_support, dbi_support);
	DDPDUMP("od_en %d, dmr_en %d, od_state %d, dmr_state %d, dbi_enable %d, dbi_state %d\n",
			oddmr_data->od_data.od_enable,
			oddmr_data->dmr_enable,
			oddmr_data->primary_data->od_state,
			oddmr_data->primary_data->dmr_state,
			oddmr_data->dbi_enable,
			oddmr_data->primary_data->dbi_state);
	DDPDUMP("oddmr current bl %u, fps %u, dbv_mode %u, %u x %u\n",
			oddmr_data->primary_data->current_timing.bl_level,
			oddmr_data->primary_data->current_timing.vrefresh,
			oddmr_data->primary_data->current_timing.dbv_mode,
			oddmr_data->primary_data->current_timing.hdisplay,
			oddmr_data->primary_data->current_timing.vdisplay);
	if (od_support)
		mtk_oddmr_dump_od_param(comp);
	DDPDUMP("-- DeMura Current info dump --\n");
	DDPDUMP("cur_binset_idx: %u\n", cur_binset_idx);
	DDPDUMP("cur_bin_idx: %d\n", cur_bin_idx);
	DDPDUMP("DMR: cur_dbv_node %d, cur_fps_node %d\n",
			atomic_read(&oddmr_data->dmr_data.cur_dbv_node),
			atomic_read(&oddmr_data->dmr_data.cur_fps_node));
	DDPDUMP("DMR: cur_dbv_table_idx %d, cur_fps_table_idx %d\n",
			atomic_read(&oddmr_data->dmr_data.cur_dbv_table_idx),
			atomic_read(&oddmr_data->dmr_data.cur_fps_table_idx));
	DDPDUMP("DMR: current dmr_bl %u, dmr_fps %u, dmr_dbv_mode %u, dmr_binset %u\n",
			oddmr_data->dmr_data.dmr_bl_level,
			oddmr_data->dmr_data.dmr_vrefresh,
			oddmr_data->dmr_data.dmr_dbv_mode,
			oddmr_data->dmr_data.dmr_binset_idx);
	unsigned int *eof_0x28 =
		mtk_get_gce_backup_slot_va(comp->mtk_crtc, DISP_SLOT_DMR_TEST_PRE_EOF_0X28);
	unsigned int *eof_0x9c =
		mtk_get_gce_backup_slot_va(comp->mtk_crtc, DISP_SLOT_DMR_TEST_PRE_EOF_0X9C);
	unsigned int *eof_0xd34 =
		mtk_get_gce_backup_slot_va(comp->mtk_crtc, DISP_SLOT_DMR_TEST_PRE_EOF_0XD34);
	unsigned int *eof_0xdc4 =
		mtk_get_gce_backup_slot_va(comp->mtk_crtc, DISP_SLOT_DMR_TEST_PRE_EOF_0XDC4);
	DDPDUMP("%s: dmr_eof status: 0x28:0x%x 0x9c:0x%x 0xd34:0x%x 0xdc4:0x%x\n",
		__func__, *eof_0x28, *eof_0x9c, *eof_0xd34, *eof_0xdc4);
	return 0;
}

void mtk_oddmr_key_dump(struct mtk_ddp_comp *comp)
{
	void __iomem *baddr;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	bool od_support = oddmr_data->primary_data->od_support;
	bool dmr_support = oddmr_data->primary_data->dmr_support;
	bool dbi_support = oddmr_data->primary_data->dbi_support;

	if (!(od_support || dmr_support || dbi_support))
		return;

	baddr = comp->regs;
	if (!baddr) {
		DDPINFO("%s, %s is NULL!\n", __func__, mtk_dump_comp_str(comp));
		return;
	}

	DDPMSG("ODDMR_KEY_REG 0x28:0x%x, 0x9c:0x%x, 0xd34:0x%x, 0xdc4:0x%x,\n",
			readl(baddr + 0x28),
			readl(baddr + 0x9c),
			readl(baddr + 0xd34),
			readl(baddr + 0xdc4));

	DDPMSG("ODDMR_KEY_REG 0x38:0x%x, 0x40:0x%x, 0x168:0x%x, 0x170:0x%x,\n",
		readl(baddr + 0x38),
		readl(baddr + 0x40),
		readl(baddr + 0x168),
		readl(baddr + 0x170));

	DDPMSG("ODDMR_KEY_REG 0xd20:0x%x, 0xd80:0x%x, 0xda0:0x%x, 0xdc4:0x%x,  0xdd4:0x%x,\n",
		readl(baddr + 0xd20),
		readl(baddr + 0xd80),
		readl(baddr + 0xda0),
		readl(baddr + 0xdc4),
		readl(baddr + 0xdd4));

	DDPMSG("ODDMR_KEY_REG 0xf20:0x%x, 0xf80:0x%x, 0xfa0:0x%x, 0xfc4:0x%x,  0xfd4:0x%x,\n",
		readl(baddr + 0xf20),
		readl(baddr + 0xf80),
		readl(baddr + 0xfa0),
		readl(baddr + 0xfc4),
		readl(baddr + 0xfd4));

	mtk_oddmr_od_key_dump(comp);
}

void mtk_oddmr_dump(struct mtk_ddp_comp *comp)
{
	void __iomem *baddr = comp->regs;
	void __iomem *mbaddr;
	int i;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	bool od_support = oddmr_data->primary_data->od_support;
	bool dmr_support = oddmr_data->primary_data->dmr_support;
	bool dbi_support = oddmr_data->primary_data->dbi_support;

	if (!(od_support || dmr_support || dbi_support))
		return;

	if (oddmr_data->data->dbi_version < MTK_DBI_V2) {
		DDPDUMP("== %s REGS:%pa ==\n", mtk_dump_comp_str(comp), &comp->regs_pa);
		DDPDUMP("-- Start dump oddmr registers --\n");
		mbaddr = baddr;
		for (i = 0; i < 0x2000; i += 16) {
			DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
				readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
				readl(mbaddr + i + 0xc));
		}
		return;
	}

	if(oddmr_data->data->dbi_version >= MTK_DBI_V2) {
		if (g_oddmr_dump_en == true) {
			/* Full DUMP */
			DDPDUMP("== %s REGS:%pa ==\n", mtk_dump_comp_str(comp), &comp->regs_pa);
			DDPDUMP("-- Start dump oddmr registers --\n");
			mbaddr = baddr;
			for (i = 0; i < 0x1000; i += 16) {
				DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
					readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
					readl(mbaddr + i + 0xc));
			}
			for (i = 0x10000; i < 0x11000; i += 16) {
				DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
					readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
					readl(mbaddr + i + 0xc));
			}
			if (oddmr_data->data->dmr_version == MTK_DMR_V2) {
				for (i = 0x20000; i < 0x20D00; i += 16) {
					DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
						readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
						readl(mbaddr + i + 0xc));
				}
			}
			/* OD TC mode register */
			if (oddmr_data->data->od_version >= MTK_OD_V4) {
				for (i = 0x30000; i < 0x303e0; i += 16) {
					DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
						readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
						readl(mbaddr + i + 0xc));
				}
				for (i = 0x30400; i < 0x305f0; i += 16) {
					DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
						readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
						readl(mbaddr + i + 0xc));
				}
				for (i = 0x30630; i < 0x309d0; i += 16) {
					DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
						readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
						readl(mbaddr + i + 0xc));
				}
			}
		} else {
			/* Partial DUMP */
			DDPDUMP("== %s REGS:%pa ==\n", mtk_dump_comp_str(comp), &comp->regs_pa);
			DDPDUMP("-- Start dump oddmr registers --\n");
			mbaddr = baddr;
			/* 1.TOP */
			for (i = 0; i < 0xd0; i += 16) {
				DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
					readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
					readl(mbaddr + i + 0xc));
			}
			DDPDUMP("ODDMR+%x: 0x%x\n", 0xf4, readl(mbaddr + 0xf4));
			DDPDUMP("ODDMR+%x: 0x%x\n", 0x100, readl(mbaddr + 0x100));
			for (i = 0x110; i < 0x200; i += 16) {
				DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
					readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
					readl(mbaddr + i + 0xc));
			}
			/* 2.OD Control */
			DDPDUMP("ODDMR+%x %x %x %x: 0x%x 0x%x 0x%x 0x%x\n",
				0x240, 0x3b0, 0x238, 0x2e0,
				readl(mbaddr + 0x240), readl(mbaddr + 0x3b0),//od_mode, od_en, scaling
				readl(mbaddr + 0x238), readl(mbaddr + 0x2e0));//od_2nd, adl_trig_sel
			if (oddmr_data->data->od_version >= MTK_OD_V4)
				DDPDUMP("ODDMR+%x %x %x %x: 0x%x 0x%x 0x%x 0x%x\n",
					0x27c, 0x340, 0x500, 0x524,
					readl(mbaddr + 0x27c), readl(mbaddr + 0x340),//table_load_en
					readl(mbaddr + 0x500), readl(mbaddr + 0x524));//inter_sram_en
			/* 3.OD UDMA */
			DDPDUMP("ODDMR+%x: 0x%x\n", 0x2ac, readl(mbaddr + 0x2ac));
			for (i = 0x2b0; i < 0x2c0; i += 16) {
				DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
					readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
					readl(mbaddr + i + 0xc));
			}
			DDPDUMP("ODDMR+%x: 0x%x 0x%x\n", 0x2c0, readl(mbaddr + 0x2c0), readl(mbaddr + 0x2c4));
			DDPDUMP("ODDMR+%x: 0x%x\n", 0x2e4, readl(mbaddr + 0x2e4));
			for (i = 0x3c0; i < 0x3e0; i += 16) {
				DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
					readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
					readl(mbaddr + i + 0xc));
			}
			DDPDUMP("ODDMR+%x: 0x%x 0x%x\n", 0x3e0, readl(mbaddr + 0x3e0), readl(mbaddr + 0x3e4));
			DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x\n", 0x3f0,
				readl(mbaddr + 0x3f0), readl(mbaddr + 0x3f4), readl(mbaddr + 0x3f8));
			if (oddmr_data->data->od_version >= MTK_OD_V4) {
				DDPDUMP("ODDMR+%x: 0x%x 0x%x\n", 0x550, readl(mbaddr + 0x550), readl(mbaddr + 0x554));
				DDPDUMP("ODDMR+%x: 0x%x 0x%x\n", 0x560, readl(mbaddr + 0x560), readl(mbaddr + 0x564));
				DDPDUMP("ODDMR+%x: 0x%x 0x%x\n", 0x570, readl(mbaddr + 0x570), readl(mbaddr + 0x574));

				/* OD UDMA READ-BACK */
				for (i = 0x920; i < 0x940; i += 16) {
					DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
						readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
						readl(mbaddr + i + 0xc));
				}
				for (i = 0x980; i < 0x9d0; i += 16) {
					DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
						readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
						readl(mbaddr + i + 0xc));
				}
				DDPDUMP("ODDMR+%x: 0x%x\n", 0x9d4, readl(mbaddr + 0x9d4));
				for (i = 0xb20; i < 0xb30; i += 16) {
					DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
						readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
						readl(mbaddr + i + 0xc));
				}
				DDPDUMP("ODDMR+%x: 0x%x 0x%x\n", 0xb30,
					readl(mbaddr + 0xb30), readl(mbaddr + 0xb34));
				for (i = 0xb80; i < 0xbd0; i += 16) {
					DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
						readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
						readl(mbaddr + i + 0xc));
				}
				DDPDUMP("ODDMR+%x: 0x%x\n", 0xbd4, readl(mbaddr + 0xbd4));
			}
			/* 4.DMR SMI */
			for (i = 0xd20; i < 0xdd0; i += 16) {
				DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
					readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
					readl(mbaddr + i + 0xc));
			}
			/* 5 DBI SMI */
			for (i = 0xf30; i < 0xfd0; i += 16) {
				DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
					readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
					readl(mbaddr + i + 0xc));
			}
			/* 6 DMR Control */
			DDPDUMP("ODDMR+%x: 0x%x\n", 0x100e4, readl(mbaddr + 0x100e4));
			DDPDUMP("ODDMR+%x: 0x%x\n", 0x100f4, readl(mbaddr + 0x100f4));
			for (i = 0x10140; i < 0x1015c; i += 16) {
				DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
					readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
					readl(mbaddr + i + 0xc));
			}
			for (i = 0x10800; i < 0x1080c; i += 16) {
				DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
					readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
					readl(mbaddr + i + 0xc));
			}
			for (i = 0x10a00; i < 0x10a1c; i += 16) {
				DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
					readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
					readl(mbaddr + i + 0xc));
			}
			/* 7 DBI Control */
			for (i = 0x10700; i < 0x10770; i += 16) {
				DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
					readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
					readl(mbaddr + i + 0xc));
			}
			DDPDUMP("ODDMR+%x: 0x%x 0x%x\n", 0x10ca4,
				readl(mbaddr + 0x10ca4), readl(mbaddr + 0x10ca8));
			/* 8 BIGDMR register */
			if (oddmr_data->data->dmr_version == MTK_DMR_V2) {
				for (i = 0x20000; i < 0x20020; i += 16) {
					DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
						readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
						readl(mbaddr + i + 0xc));
				}
				DDPDUMP("ODDMR+%x: 0x%x\n", 0x20160, readl(mbaddr + 0x20160));
			}
			/* 9 OD TC mode register */
			if (oddmr_data->data->od_version >= MTK_OD_V4) {
				/* TCE_WP0 TC_SETTING */
				for (i = 0x30200; i < 0x30300; i += 16) {
					DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
						readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
						readl(mbaddr + i + 0xc));
				}
				/* TCE_WP0 SW setting */
				DDPDUMP("ODDMR+%x: 0x%x 0x%x\n", 0x30300,
					readl(mbaddr + 0x30300), readl(mbaddr + 0x30304));

				/* TCE_TOP check sum & vcnt */
				for (i = 0x30470; i < 0x30480; i += 16) {
					DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
						readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
						readl(mbaddr + i + 0xc));
				}
				DDPDUMP("ODDMR+%x: 0x%x\n", 0x305cc, readl(mbaddr + 0x305cc));
				DDPDUMP("ODDMR+%x: 0x%x\n", 0x305d0, readl(mbaddr + 0x305d0));
				/* TCD TC_SETTING */
				for (i = 0x30640; i < 0x30740; i += 16) {
					DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
						readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
						readl(mbaddr + i + 0xc));
				}
				/* TCD_TOP SW setting & CRC */
				DDPDUMP("ODDMR+%x: 0x%x\n", 0x30744, readl(mbaddr + 0x30744));
				DDPDUMP("ODDMR+%x: 0x%x\n", 0x3074c, readl(mbaddr + 0x3074c));
				DDPDUMP("ODDMR+%x: 0x%x 0x%x\n", 0x30758,
					readl(mbaddr + 0x30758), readl(mbaddr + 0x3075c));
				DDPDUMP("ODDMR+%x: 0x%x\n", 0x3077c, readl(mbaddr + 0x3077c));
				DDPDUMP("ODDMR+%x: 0x%x\n", 0x307c4, readl(mbaddr + 0x307c4));
				DDPDUMP("ODDMR+%x: 0x%x\n", 0x307d4, readl(mbaddr + 0x307d4));
				for (i = 0x307e0; i < 0x307f0; i += 16) {
					DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
						readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
						readl(mbaddr + i + 0xc));
				}
				DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x\n", 0x307f0,
					readl(mbaddr + 0x307f0), readl(mbaddr + 0x307f4),
					readl(mbaddr + 0x307f8));

				/* TCDIF config regs */
				DDPDUMP("ODDMR+%x: 0x%x 0x%x\n", 0x30880,
					readl(mbaddr + 0x30880), readl(mbaddr + 0x30884));
				DDPDUMP("ODDMR+%x: 0x%x 0x%x\n", 0x30898,
					readl(mbaddr + 0x30898), readl(mbaddr + 0x3089c));
				for (i = 0x308a0; i < 0x308b0; i += 16) {
					DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
						readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
						readl(mbaddr + i + 0xc));
				}
				/* TCDIF path CRC & IO CNT */
				for (i = 0x30920; i < 0x30930; i += 16) {
					DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
						readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
						readl(mbaddr + i + 0xc));
				}
				DDPDUMP("ODDMR+%x: 0x%x 0x%x\n", 0x30930,
					readl(mbaddr + 0x30930), readl(mbaddr + 0x30934));
				for (i = 0x30940; i < 0x309a0; i += 16) {
					DDPDUMP("ODDMR+%x: 0x%x 0x%x 0x%x 0x%x\n", i, readl(mbaddr + i),
						readl(mbaddr + i + 0x4), readl(mbaddr + i + 0x8),
						readl(mbaddr + i + 0xc));
				}
			}
		}
		return;
	}
	return;
}

void mtk_disp_oddmr_debug(struct drm_crtc *crtc, const char *opt)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	struct mtk_ddp_comp *comp;
	struct mtk_disp_oddmr *oddmr_data;

	comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ODDMR, 0);
	if (!comp) {
		PCPR_ERR("%s, comp is null!\n", __func__);
		return;
	}
	oddmr_data = comp_to_oddmr(comp);

	ODDMRFLOW_LOG(":%s\n", opt);
	if (strncmp(opt, "flow_log:", 9) == 0) {
		debug_flow_log = strncmp(opt + 9, "1", 1) == 0;
		ODDMRFLOW_LOG("debug_flow_log = %d\n", debug_flow_log);
	} else if (strncmp(opt, "flow_msg:", 9) == 0) {
		debug_flow_msg = strncmp(opt + 9, "1", 1) == 0;
		ODDMRFLOW_LOG("debug_flow_msg = %d\n", debug_flow_msg);
	} else if (strncmp(opt, "api_log:", 8) == 0) {
		debug_api_log = strncmp(opt + 8, "1", 1) == 0;
		ODDMRFLOW_LOG("debug_api_log = %d\n", debug_api_log);
	} else if (strncmp(opt, "low_log:", 8) == 0) {
		debug_low_log = strncmp(opt + 8, "1", 1) == 0;
		ODDMRFLOW_LOG("debug_low_log = %d\n", debug_low_log);
	} else if (strncmp(opt, "dump_en:", 8) == 0) {
		g_oddmr_dump_en = strncmp(opt + 8, "1", 1) == 0;
		ODDMRFLOW_LOG("g_oddmr_dump_en = %d\n", g_oddmr_dump_en);
	} else if (strncmp(opt, "hrt:", 4) == 0) {
		g_oddmr_hrt_en = strncmp(opt + 4, "1", 1) == 0;
		ODDMRFLOW_LOG("g_oddmr_hrt_en = %d\n", g_oddmr_hrt_en);
	} else if (strncmp(opt, "dmr_support:", 12) == 0) {
		oddmr_data->primary_data->dmr_support = strncmp(opt + 12, "1", 1) == 0;
		ODDMRFLOW_LOG("dmr_support = %d\n", oddmr_data->primary_data->dmr_support);
	} else if (strncmp(opt, "ddren:", 6) == 0 ||
			strncmp(opt, "od_support:", 11) == 0 ||
			strncmp(opt, "check_trigger:", 14) == 0 ||
			strncmp(opt, "od_fps_mode:", 12) == 0 ||
			strncmp(opt, "od_merge_lines:", 15) == 0 ||
			strncmp(opt, "od_sram_check:", 14) == 0 ||
			strncmp(opt, "od_retrig:", 10) == 0) {
		mtk_oddmr_od_debug(oddmr_data, opt);
	} else if (strncmp(opt, "fix_bl_fps:", 11) == 0) {
		oddmr_data->primary_data->fix_bl_fps = strncmp(opt + 11, "1", 1) == 0;
		ODDMRFLOW_LOG("fix_bl_fps = %d\n",
			oddmr_data->primary_data->fix_bl_fps);
	} else if (strncmp(opt, "oddmr_err_trigger:", 18) == 0) {
		unsigned int val, ret;

		ret = sscanf(opt, "oddmr_err_trigger_mask:%u\n", &val);
		if (ret != 1) {
			ODDMRFLOW_LOG("error to parse cmd %s\n", opt);
			return;
		}
		ODDMRFLOW_LOG("oddmr_err_trigger_mask = %u\n", val);
		oddmr_err_trigger_mask = val;
	} else if (strncmp(opt, "slc_en:", 7) == 0) {
		int idx, en, ret;

		ret = sscanf(opt, "slc_en:%d,%d\n", &idx, &en);
		if (ret != 2) {
			PCPR_ERR("%d error to parse cmd %s\n", __LINE__, opt);
			return;
		}
		ODDMRFLOW_LOG("slc_en:%d,%d\n", idx, en);
		if (en) {
			oddmr_data->use_slc[idx] = 1;
			disp_oddmr_slc_request(comp, idx);
			disp_oddmr_slc_valid(comp, idx);
		} else
			disp_oddmr_slc_invalid(comp, idx);
	} else if (strncmp(opt, "slc_alloc:", 10) == 0) {
		int period, alloc, ret;

		ret = sscanf(opt, "slc_alloc:%d,%d\n", &alloc, &period);
		if (ret != 2) {
			PCPR_ERR("%d error to parse cmd %s\n", __LINE__, opt);
			return;
		}
		ODDMRFLOW_LOG("slc_alloc:%d/%d\n", alloc, period);
		g_slc_period = period;
		g_slc_read_alloc = alloc;
	} else if (strncmp(opt, "dbi_update:", 11) == 0) {
		int update, ret;

		ret = sscanf(opt, "dbi_update:%d\n", &update);
		if (ret != 1) {
			PCPR_ERR("%d error to parse cmd %s\n", __LINE__, opt);
			return;
		}
		ODDMRFLOW_LOG("dbi_update:%d\n", update);
		g_dbi_update = update;
	} else if (strncmp(opt, "debugdump:", 10) == 0) {
		ODDMRFLOW_LOG("debug_flow_log = %d\n", debug_flow_log);
		ODDMRFLOW_LOG("debug_api_log = %d\n", debug_api_log);
		ODDMRFLOW_LOG("debug_low_log = %d\n", debug_low_log);
	} else if (strncmp(opt, "dbv_mode:", 9) == 0) {
		unsigned int dbv_mode;
		int ret;

		ret = sscanf(opt, "dbv_mode:%u\n", &dbv_mode);
		if (ret != 1) {
			PCPR_ERR("%d error to parse cmd %s\n", __LINE__, opt);
			return;
		}
		ODDMRFLOW_LOG("dbv_mode:%u\n", dbv_mode);
		mtk_oddmr_io_cmd(comp, NULL, ODDMR_DBV_MODE_CHG, &dbv_mode);
	} else if (strncmp(opt, "binset:", 7) == 0) {
		unsigned int binset;
		int ret;

		ret = sscanf(opt, "binset:%d\n", &binset);
		if (ret != 1) {
			PCPR_ERR("%d error to parse cmd %s\n", __LINE__, opt);
			return;
		}
		ODDMRFLOW_LOG("binset:%d\n", binset);
		mtk_oddmr_io_cmd(comp, NULL, ODDMR_BINSET_CHG, &binset);
	} else if (strncmp(opt, "dmr_customized_info_dump", 7) == 0) {
		ODDMRFLOW_LOG("dump demura customize info\n");
		mutex_lock(&oddmr_data->primary_data->dmr_data_lock);
		mtk_oddmr_dmr_customize_info_dump(comp);
		mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);
	} else if (strncmp(opt, "dmr_dump_en:", 12) == 0) {
		bool dmr_dump_en;
		int ret;

		ret = sscanf(opt, "dmr_dump_en:%d\n", &dmr_dump_en);
		if (ret != 1) {
			PCPR_ERR("%d error to parse cmd %s\n", __LINE__, opt);
			return;
		}
		ODDMRFLOW_LOG("dmr_dump_en:%d\n", dmr_dump_en);
		mtk_oddmr_dmr_set_dmr_dump_enable(comp, dmr_dump_en);
	} else if (strncmp(opt, "oddmr_remap_trs_en:", 19) == 0) {
		unsigned int remap_trs_en;
		int ret;

		ret = sscanf(opt, "oddmr_remap_trs_en:%d\n", &remap_trs_en);
		if (ret != 1) {
			PCPR_ERR("%d error to parse cmd %s\n", __LINE__, opt);
			return;
		}
		ODDMRFLOW_LOG("oddmr_remap_trs_en:%d\n", remap_trs_en);
		DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		oddmr_data->remap_data.trs_en = remap_trs_en;
		DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
	}
}

/* call from drm atomic flow */
void mtk_oddmr_timing_chg(struct mtk_ddp_comp *comp, struct mtk_oddmr_timing *timing, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_timing timing_working_copy;
	bool dmr_support, od_support, dbi_support;

	dmr_support = oddmr_data->primary_data->dmr_support;
	od_support = oddmr_data->primary_data->od_support;
	dbi_support = oddmr_data->primary_data->dbi_support;
	if (dmr_support || od_support || dbi_support) {
		ODDMRAPI_LOG("+\n");
		if (oddmr_data->primary_data->fix_bl_fps)
			return;
		mtk_oddmr_copy_oddmr_timg(&timing_working_copy, timing);
		mutex_lock(&oddmr_data->primary_data->timing_lock);
		timing_working_copy.bl_level = oddmr_data->primary_data->current_timing.bl_level;
		oddmr_data->primary_data->current_timing.old_vrefresh =
			oddmr_data->primary_data->current_timing.vrefresh;
		mtk_oddmr_copy_oddmr_timg(&oddmr_data->primary_data->current_timing, &timing_working_copy);
		mutex_unlock(&oddmr_data->primary_data->timing_lock);
		ODDMRFLOW_LOG("w %u, h %u, fps %u, bl %u\n",
				timing_working_copy.hdisplay,
				timing_working_copy.vdisplay,
				timing_working_copy.vrefresh,
				timing_working_copy.bl_level);
	}
	if (od_support && handle != NULL)
		mtk_oddmr_od_timing_chg_dual(comp, &timing_working_copy, handle);
	if (dbi_support && handle != NULL)
		mtk_oddmr_dbi_timing_chg_dual(comp, &timing_working_copy, handle);
}

void mtk_oddmr_bl_chg(struct mtk_ddp_comp *comp, uint32_t bl_level, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	bool dmr_support, od_support, dbi_support;

	dmr_support = oddmr_data->primary_data->dmr_support;
	od_support = oddmr_data->primary_data->od_support;
	dbi_support = oddmr_data->primary_data->dbi_support;

	ODDMRAPI_LOG("bl_level %u\n", bl_level);
	if (oddmr_data->primary_data->fix_bl_fps)
		return;
	/* keep track of chg anytime */
	mutex_lock(&oddmr_data->primary_data->timing_lock);
	oddmr_data->primary_data->current_timing.old_bl_level =
		oddmr_data->primary_data->current_timing.bl_level;
	oddmr_data->primary_data->current_timing.bl_level = bl_level;
	mutex_unlock(&oddmr_data->primary_data->timing_lock);

	if (dbi_support && handle != NULL)
		mtk_oddmr_dbi_bl_chg(comp, bl_level, handle);

	if (od_support && handle != NULL)
		mtk_oddmr_od_bl_chg(comp, bl_level, handle);
}

static void mtk_oddmr_dbv_mode_chg(struct mtk_ddp_comp *comp,
	uint32_t dbv_mode, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRAPI_LOG("dbv_mode %u\n", dbv_mode);
	if(dbv_mode >= MAX_DBV_MODE_NUM) {
		PCPR_ERR("%s: dbv_mode:%d is invalid\n", __func__, dbv_mode);
		return;
	}

	/* keep track of chg anytime */
	mutex_lock(&oddmr_data->primary_data->timing_lock);
	oddmr_data->primary_data->current_timing.old_dbv_mode =
		oddmr_data->primary_data->current_timing.dbv_mode;
	oddmr_data->primary_data->current_timing.dbv_mode = dbv_mode;
	mutex_unlock(&oddmr_data->primary_data->timing_lock);
}

static void mtk_oddmr_binset_chg(struct mtk_ddp_comp *comp,
	uint32_t binset_idx, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRAPI_LOG("binset index %u\n", binset_idx);
	if(binset_idx >= MAX_BINSET_NUM) {
		PCPR_ERR("%s: binset_idx:%d is invalid\n", __func__, binset_idx);
		return;
	}

	/* keep track of chg anytime */
	mutex_lock(&oddmr_data->primary_data->timing_lock);
	oddmr_data->primary_data->current_timing.old_binset_idx =
		oddmr_data->primary_data->current_timing.binset_idx;
	oddmr_data->primary_data->current_timing.binset_idx = binset_idx;
	mutex_unlock(&oddmr_data->primary_data->timing_lock);
}

int mtk_oddmr_hrt_cal_notify(struct drm_device *dev, int disp_idx, int *oddmr_hrt)
{
	int sum = 0;
	unsigned long long res_ratio = 1000;
	struct mtk_drm_crtc *mtk_crtc = NULL;
	struct drm_crtc *crtc = NULL;
	struct mtk_ddp_comp *comp;
	struct mtk_disp_oddmr *oddmr_data;
	struct mtk_oddmr_od_param *od_param;
	struct mtk_drm_private *priv;
	int temp_hrt = 0;
	bool dmr_support, od_support, dbi_support, wakeup = false;
	int index;

	ODDMRAPI_LOG("+\n");
	priv = dev->dev_private;
	drm_for_each_crtc(crtc, dev) {
		comp = NULL;
		mtk_crtc = to_mtk_crtc(crtc);
		index = drm_crtc_index(crtc);
		if(index != disp_idx)
			continue;
		comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ODDMR, 0);
		if (!comp)
			continue;
		oddmr_data = comp_to_oddmr(comp);
		od_param = &oddmr_data->primary_data->od_primary.od_param;
		dmr_support = oddmr_data->primary_data->dmr_support;
		od_support = oddmr_data->primary_data->od_support;
		dbi_support = oddmr_data->primary_data->dbi_support;
		if (od_support || dmr_support || dbi_support) {
			if (atomic_read(&oddmr_data->primary_data->dbi_hrt_done) == 2)
				atomic_set(&oddmr_data->primary_data->dbi_hrt_done, 1);
			/* OD HRT */
			mutex_lock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
			if (atomic_read(&oddmr_data->primary_data->od_primary.od_hrt_done) == 2) {
				oddmr_data->od_data.hrt_idx = _layering_rule_get_hrt_idx(disp_idx);
				atomic_set(&oddmr_data->primary_data->od_primary.od_hrt_done, 1);
			}
			if (oddmr_data->od_data.od_enable_req) {
				if (oddmr_data->data->od_version >= MTK_OD_V2)
					temp_hrt = mtk_oddmr_od_bpp_v(comp,
							od_param->od_basic_info.basic_param.od_mode,
							oddmr_data->primary_data->od_primary.scaling_mode_req);
				else
					temp_hrt = mtk_oddmr_od_bpp(comp,
							od_param->od_basic_info.basic_param.od_mode,
							oddmr_data->primary_data->od_primary.scaling_mode_req);
				if (oddmr_data->data->is_od_support_stash &&
						oddmr_data->data->od_version >= MTK_OD_V3) {
					/* stash bw = data_bw / 4096 * 16 */
					temp_hrt += temp_hrt / 256;
				}
				sum += temp_hrt;
			}
			mutex_unlock(&oddmr_data->primary_data->od_primary.od_enable_req_lock);
			/* DMR HRT */
			mutex_lock(&oddmr_data->primary_data->dmr_data_lock);
			if (atomic_read(&oddmr_data->primary_data->dmr_hrt_done) == 2) {
				atomic_set(&oddmr_data->primary_data->dmr_hrt_done, 1);
				atomic_set(&oddmr_data->dmr_data.dmr_switch_event, 1);
			}
			if (oddmr_data->dmr_enable_req) {
				temp_hrt = mtk_oddmr_dmr_bpp(comp, true);
				if (oddmr_data->data->is_dmr_support_stash) {
					/* stash bw = data_bw / 4096 * 16 */
					temp_hrt += temp_hrt / 256;
				}
				sum += temp_hrt;
			}
			if (oddmr_data->dmr_enable != oddmr_data->dmr_enable_req)
				CRTC_MMP_MARK(0, oddmr_dmr_query_hrt_done, oddmr_data->dmr_enable_req,
					atomic_read(&oddmr_data->primary_data->dmr_hrt_done));
			oddmr_data->dmr_enable = oddmr_data->dmr_enable_req;
			mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);
			/* DBI HRT */
			if (oddmr_data->dbi_enable_req) {
				temp_hrt = mtk_oddmr_dbi_bpp(comp);
				if (oddmr_data->data->is_dbi_support_stash) {
					/* stash bw = data_bw / 4096 * 16 */
					temp_hrt += temp_hrt / 256;
				}
				sum += temp_hrt;
			}

			wakeup = true;
			oddmr_data->dbi_enable = oddmr_data->dbi_enable_req;
			if (comp->mtk_crtc->is_dual_pipe) {
				struct mtk_ddp_comp *comp1 = oddmr_data->companion;
				struct mtk_disp_oddmr *oddmr1_data = comp_to_oddmr(comp1);

				oddmr1_data->dmr_enable = oddmr1_data->dmr_enable_req;
				oddmr1_data->dbi_enable = oddmr1_data->dbi_enable_req;
			}
			mtk_crtc = comp->mtk_crtc;
			if (mtk_crtc->scaling_ctx.scaling_en) {
				res_ratio =
					((unsigned long long)mtk_crtc->scaling_ctx.lcm_width *
					mtk_crtc->scaling_ctx.lcm_height * 1000) /
					((unsigned long long)mtk_crtc->base.state->adjusted_mode.vdisplay *
					mtk_crtc->base.state->adjusted_mode.hdisplay);
			}
			sum = sum * res_ratio / 1000;
			DDPINFO("%s od %d (hrt_idx %d mode_req %d) dmr %d dbi %d sum %d res_ratio %llu\n",
				__func__,
				oddmr_data->od_data.od_enable_req, oddmr_data->od_data.hrt_idx,
				oddmr_data->primary_data->od_primary.scaling_mode_req,
				oddmr_data->dmr_enable, oddmr_data->dbi_enable, sum, res_ratio);
		}
	}
	if (wakeup)
		wake_up_all(&g_oddmr_hrt_wq);

	if (g_oddmr_hrt_en == false)
		return 0;
	*oddmr_hrt += sum;
	ODDMRAPI_LOG("-\n");
	return sum;
}

static int mtk_oddmr_sum_hrt(struct mtk_ddp_comp *comp, enum CHANNEL_TYPE type, int *oddmr_hrt)
{
	int sum = 0;
	unsigned long long res_ratio = 1000;
	struct mtk_disp_oddmr *oddmr_data;
	struct mtk_oddmr_od_param *od_param;
	struct mtk_drm_crtc *mtk_crtc;
	int temp_hrt = 0;
	bool dmr_support, od_support, dbi_support;
	int od_enable, sec_on;
	unsigned int prop_lye_idx = 0;
	struct drm_crtc *crtc = NULL;
	struct mtk_crtc_state *crtc_state = NULL;
	uint32_t od_scaling_mode;

	ODDMRAPI_LOG("+\n");
	if (comp == NULL || comp->mtk_crtc == NULL) {
		PCPR_ERR("%s no comp or crtc!\n", __func__);
		return 0;
	}
	mtk_crtc = comp->mtk_crtc;
	if (!(mtk_crtc->base.dev && mtk_crtc->base.dev->dev_private)) {
		PCPR_ERR("%s no drm device!\n", __func__);
		return 0;
	}
	oddmr_data = comp_to_oddmr(comp);
	od_param = &oddmr_data->primary_data->od_primary.od_param;
	dmr_support = oddmr_data->primary_data->dmr_support;
	od_support = oddmr_data->primary_data->od_support;
	dbi_support = oddmr_data->primary_data->dbi_support;

	if (!od_support && !dmr_support && !dbi_support)
		return 0;
	if (g_oddmr_hrt_en == false)
		return 0;

	sec_on = comp->mtk_crtc->sec_on;
	od_enable = oddmr_data->od_data.od_enable && (!sec_on);
	if (type == CHANNEL_HRT_WRITE) {
		if (od_enable) {
			//mtk_oddmr_od_bpp_v return R+W bpp
			if (oddmr_data->data->od_version >= MTK_OD_V2) {
				temp_hrt = mtk_oddmr_od_bpp_v(comp, od_param->od_basic_info.basic_param.od_mode,
					oddmr_data->primary_data->od_primary.scaling_mode_cur);
				temp_hrt = DIV_ROUND_UP(temp_hrt, 2);
			}
			if (oddmr_data->data->is_od_support_stash &&
					oddmr_data->data->od_version >= MTK_OD_V3) {
				/* stash bw = data_bw / 4096 * 16 */
				temp_hrt += temp_hrt / 256;
			}
			sum += temp_hrt;
		}
	} else {
		if (od_enable) {
			//mtk_oddmr_od_bpp_v return R+W bpp
			if (oddmr_data->data->od_version >= MTK_OD_V2) {
				temp_hrt = mtk_oddmr_od_bpp_v(comp, od_param->od_basic_info.basic_param.od_mode,
					oddmr_data->primary_data->od_primary.scaling_mode_cur);
				temp_hrt = DIV_ROUND_UP(temp_hrt, 2);
			} else
				temp_hrt = mtk_oddmr_od_bpp(comp, od_param->od_basic_info.basic_param.od_mode,
					oddmr_data->primary_data->od_primary.scaling_mode_cur);
			if (oddmr_data->data->is_od_support_stash &&
					oddmr_data->data->od_version >= MTK_OD_V3) {
				/* stash bw = data_bw / 4096 * 16 */
				temp_hrt += temp_hrt / 256;
			}
			sum += temp_hrt;
		}
		/* DMR HRT */
		if (oddmr_data->dmr_enable) {
			temp_hrt = mtk_oddmr_dmr_bpp(comp, false);
			if (oddmr_data->data->is_dmr_support_stash) {
				/* stash bw = data_bw / 4096 * 16 */
				temp_hrt += temp_hrt / 256;
			}
			sum += temp_hrt;
			CRTC_MMP_MARK(0, oddmr_dmr_ch_hrt, 0, temp_hrt);
		}
		/* DBI HRT */
		if (oddmr_data->dbi_enable) {
			temp_hrt = mtk_oddmr_dbi_bpp(comp);
			if (oddmr_data->data->is_dbi_support_stash) {
				/* stash bw = data_bw / 4096 * 16 */
				temp_hrt += temp_hrt / 256;
			}
			sum += temp_hrt;
		}
	}
	if (mtk_crtc->scaling_ctx.scaling_en) {
		res_ratio =
			((unsigned long long)mtk_crtc->scaling_ctx.lcm_width *
			mtk_crtc->scaling_ctx.lcm_height * 1000) /
			((unsigned long long)mtk_crtc->base.state->adjusted_mode.vdisplay *
			mtk_crtc->base.state->adjusted_mode.hdisplay);
	}
	sum = sum * res_ratio / 1000;
	DDPINFO("type:%d, od %d (scale mode %d) dmr %d dbi %d sum %d res_ratio %llu\n",
			type, od_enable, oddmr_data->primary_data->od_primary.scaling_mode_cur,
			oddmr_data->dmr_enable, oddmr_data->dbi_enable, sum, res_ratio);

	if (oddmr_hrt)
		*oddmr_hrt += sum;
	return sum;
}

static void mtk_oddmr_cal_larb_bw(struct mtk_ddp_comp *comp, struct mtk_larb_port_bw *params)
{
	unsigned long long res_ratio = 1000;
	struct mtk_disp_oddmr *oddmr_data;
	struct mtk_oddmr_od_param *od_param;
	struct mtk_drm_crtc *mtk_crtc;
	int temp_hrt = 0;
	bool dmr_support, od_support, dbi_support;
	int od_enable, sec_on;
	unsigned int prop_lye_idx = 0;
	struct drm_crtc *crtc = NULL;
	struct mtk_crtc_state *crtc_state = NULL;
	uint32_t od_scaling_mode;
	struct mtk_larb_port_bw *data = (struct mtk_larb_port_bw *)params;
	unsigned int bw_base = data->bw_base;

	ODDMRAPI_LOG("+\n");
	data->larb_num = 4;
	for(int i=0;i<data->larb_num;i++)
		data->larb_ids[i] = -1;
	for(int i=0;i<data->larb_num;i++)
		data->bws[i] = 0;

	if (comp == NULL || comp->mtk_crtc == NULL) {
		PCPR_ERR("%s no comp or crtc!\n", __func__);
		return;
	}
	if(comp->larb_num < 4)
		return;

	mtk_crtc = comp->mtk_crtc;
	if (!(mtk_crtc->base.dev && mtk_crtc->base.dev->dev_private)) {
		PCPR_ERR("%s no drm device!\n", __func__);
		return;
	}
	oddmr_data = comp_to_oddmr(comp);
	od_param = &oddmr_data->primary_data->od_primary.od_param;
	dmr_support = oddmr_data->primary_data->dmr_support;
	od_support = oddmr_data->primary_data->od_support;
	dbi_support = oddmr_data->primary_data->dbi_support;

	if (!od_support && !dmr_support && !dbi_support)
		return;
	if (g_oddmr_hrt_en == false)
		return;

	if(!bw_base)
		bw_base = mtk_drm_primary_frame_bw(&comp->mtk_crtc->base);

	sec_on = comp->mtk_crtc->sec_on;
	od_enable = oddmr_data->od_data.od_enable && (!sec_on);

	if (data->type == CHANNEL_HRT_WRITE) {
		if (od_enable && (oddmr_data->larb_odw < MAX_LARB_NR)) {
			//mtk_oddmr_od_bpp_v return R+W bpp
			temp_hrt = 0;
			data->larb_ids[oddmr_data->larb_odw] = comp->larb_ids[oddmr_data->larb_odw];
			if (oddmr_data->data->od_version >= MTK_OD_V2) {
				temp_hrt = mtk_oddmr_od_bpp_v(comp, od_param->od_basic_info.basic_param.od_mode,
					oddmr_data->primary_data->od_primary.scaling_mode_cur);
				temp_hrt = DIV_ROUND_UP(temp_hrt, 2);
			}
			if (oddmr_data->data->is_od_support_stash &&
					oddmr_data->data->od_version >= MTK_OD_V3) {
				/* stash bw = data_bw / 4096 * 16 */
				temp_hrt += temp_hrt / 256;
			}
			if (mtk_crtc->scaling_ctx.scaling_en)
				res_ratio =
					((unsigned long long)mtk_crtc->scaling_ctx.lcm_width *
					mtk_crtc->scaling_ctx.lcm_height * 1000) /
					((unsigned long long)mtk_crtc->base.state->adjusted_mode.vdisplay *
					mtk_crtc->base.state->adjusted_mode.hdisplay);
			temp_hrt = temp_hrt * res_ratio / 1000;
			if(temp_hrt)
				data->bws[oddmr_data->larb_odw]  = bw_base * temp_hrt / 400;
			DDPINFO("type:%d, od %d (scale mode %d) larbidx %d larbid %d hrt %d bw %d res_ratio %llu\n",
				data->type, od_enable, oddmr_data->primary_data->od_primary.scaling_mode_cur,
				oddmr_data->larb_odw, data->larb_ids[oddmr_data->larb_odw],
				temp_hrt, data->bws[oddmr_data->larb_odw], res_ratio);
		}
	} else {
		if (od_enable && (oddmr_data->larb_odw < MAX_LARB_NR) && (oddmr_data->larb_odr < MAX_LARB_NR)) {
			//mtk_oddmr_od_bpp_v return R+W bpp
			temp_hrt = 0;
			data->larb_ids[oddmr_data->larb_odr] = comp->larb_ids[oddmr_data->larb_odr];
			if (oddmr_data->data->od_version >= MTK_OD_V2) {
				temp_hrt = mtk_oddmr_od_bpp_v(comp, od_param->od_basic_info.basic_param.od_mode,
					oddmr_data->primary_data->od_primary.scaling_mode_cur);
				temp_hrt = DIV_ROUND_UP(temp_hrt, 2);
			} else
				temp_hrt = mtk_oddmr_od_bpp(comp, od_param->od_basic_info.basic_param.od_mode,
					oddmr_data->primary_data->od_primary.scaling_mode_cur);
			if (oddmr_data->data->is_od_support_stash &&
					oddmr_data->data->od_version >= MTK_OD_V3) {
				/* stash bw = data_bw / 4096 * 16 */
				temp_hrt += temp_hrt / 256;
			}
			if (mtk_crtc->scaling_ctx.scaling_en)
				res_ratio =
					((unsigned long long)mtk_crtc->scaling_ctx.lcm_width *
					mtk_crtc->scaling_ctx.lcm_height * 1000) /
					((unsigned long long)mtk_crtc->base.state->adjusted_mode.vdisplay *
					mtk_crtc->base.state->adjusted_mode.hdisplay);
			temp_hrt = temp_hrt * res_ratio / 1000;
			if(temp_hrt)
				data->bws[oddmr_data->larb_odr]  = bw_base * temp_hrt / 400;
			DDPINFO("type:%d, od %d (scale mode %d) larbidx %d larbid %d hrt %d bw %d res_ratio %llu\n",
				data->type, od_enable, oddmr_data->primary_data->od_primary.scaling_mode_cur,
				oddmr_data->larb_odr,data->larb_ids[oddmr_data->larb_odr],
				temp_hrt, data->bws[oddmr_data->larb_odr], res_ratio);
		}
		/* DMR HRT */
		if (oddmr_data->dmr_enable && (oddmr_data->larb_dmrr < MAX_LARB_NR)) {
			data->larb_ids[oddmr_data->larb_dmrr] = comp->larb_ids[oddmr_data->larb_dmrr];
			temp_hrt = mtk_oddmr_dmr_bpp(comp, false);
			if (oddmr_data->data->is_dmr_support_stash) {
				/* stash bw = data_bw / 4096 * 16 */
				temp_hrt += temp_hrt / 256;
			}
			CRTC_MMP_MARK(0, oddmr_dmr_ch_hrt, 0, temp_hrt);
			if (mtk_crtc->scaling_ctx.scaling_en)
				res_ratio =
					((unsigned long long)mtk_crtc->scaling_ctx.lcm_width *
					mtk_crtc->scaling_ctx.lcm_height * 1000) /
					((unsigned long long)mtk_crtc->base.state->adjusted_mode.vdisplay *
					mtk_crtc->base.state->adjusted_mode.hdisplay);
			temp_hrt = temp_hrt * res_ratio / 1000;
			if(temp_hrt)
				data->bws[oddmr_data->larb_dmrr]  = bw_base * temp_hrt / 400;
			DDPINFO("type:%d, dmr %d larbidx %d larbid %d hrt %d bw %d res_ratio %llu\n",
					data->type, oddmr_data->dmr_enable,
					oddmr_data->larb_dmrr,data->larb_ids[oddmr_data->larb_dmrr],
					temp_hrt, data->bws[oddmr_data->larb_dmrr], res_ratio);
		}
		/* DBI HRT */
		if (oddmr_data->dbi_enable && (oddmr_data->larb_dbir < MAX_LARB_NR)) {
			data->larb_ids[oddmr_data->larb_dbir] = comp->larb_ids[oddmr_data->larb_dbir];
			temp_hrt = mtk_oddmr_dbi_bpp(comp);
			if (oddmr_data->data->is_dbi_support_stash) {
				/* stash bw = data_bw / 4096 * 16 */
				temp_hrt += temp_hrt / 256;
			}
			if (mtk_crtc->scaling_ctx.scaling_en)
				res_ratio =
					((unsigned long long)mtk_crtc->scaling_ctx.lcm_width *
					mtk_crtc->scaling_ctx.lcm_height * 1000) /
					((unsigned long long)mtk_crtc->base.state->adjusted_mode.vdisplay *
					mtk_crtc->base.state->adjusted_mode.hdisplay);
			temp_hrt = temp_hrt * res_ratio / 1000;

			if(temp_hrt)
				data->bws[oddmr_data->larb_dbir]  = bw_base * temp_hrt / 400;
			DDPINFO("type:%d, dbi %d larbidx %d larbid %d hrt %d bw %d bw_base %d res_ratio %llu\n",
					data->type, oddmr_data->dbi_enable, oddmr_data->larb_dbir,
					data->larb_ids[oddmr_data->larb_dbir],
					temp_hrt, data->bws[oddmr_data->larb_dbir],bw_base, res_ratio);
		}
	}
}

static void mtk_cal_oddmr_valid_partial_roi(struct mtk_ddp_comp *comp,
				struct mtk_rect *partial_roi)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_dbi_cfg_info *dbi_cfg_data = &oddmr_data->primary_data->dbi_cfg_info;
	unsigned int scale_factor_v = 4;
	unsigned int dbi_y_diff = 0;
	bool od_en, od_en_last;
	unsigned int y1, y2, y2_last, y2_cur, roi_y_cur, roi_height_cur;
	int ret;

	ODDMRLOW_LOG("%s line: %d before partial_y:%d partial_height:%d\n",
		__func__, __LINE__, partial_roi->y, partial_roi->height);

	ret = mtk_cal_oddmr_od_valid_partial_roi(comp, partial_roi);
	if (ret == 1)//OD 1st frame set to full frame
		return;

	if (comp->mtk_crtc->panel_ext->params->is_support_dbi == true &&
		oddmr_data->primary_data->dbi_state == ODDMR_INIT_DONE) {
		scale_factor_v = dbi_cfg_data->basic_info.partial_update_scale_factor_v;
		if(oddmr_data->data->dbi_version >= MTK_DBI_V3)
			scale_factor_v = 4;
		/* align to scale factor v*/
		if (partial_roi->y % scale_factor_v != 0) {
			dbi_y_diff =
				partial_roi->y - (partial_roi->y / scale_factor_v) * scale_factor_v;
			partial_roi->y -= dbi_y_diff;
		}
		partial_roi->height += dbi_y_diff;
	}
	ODDMRLOW_LOG("%s line: %d end partial_y:%d partial_height:%d scale_v %d\n",
		__func__, __LINE__, partial_roi->y, partial_roi->height, scale_factor_v);
}

static void disp_oddmr_primary_data_init(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_disp_oddmr *companion_oddmr_data = comp_to_oddmr(oddmr_data->companion);
	struct mtk_disp_oddmr_primary *primary_data;
	struct drm_display_mode *mode;
	struct mtk_ddp_comp *out_comp = NULL;
	int crtc_idx;
	char thread_name[20] = "oddmr_sof_0";
	struct sched_param param = {.sched_priority = 85 };
	struct cpumask mask;

	if (oddmr_data->is_right_pipe) {
		kfree(oddmr_data->primary_data);
		oddmr_data->primary_data = NULL;
		oddmr_data->primary_data = companion_oddmr_data->primary_data;
		return;
	}

	primary_data = oddmr_data->primary_data;

	init_waitqueue_head(&primary_data->sof_irq_wq);
	init_waitqueue_head(&primary_data->hrt_wq);
	init_waitqueue_head(&primary_data->od_primary.od_sram_wq);
	init_waitqueue_head(&primary_data->od_primary.od_deinit_wq);
	init_waitqueue_head(&primary_data->frame_dirty_wq);
	init_waitqueue_head(&primary_data->dmr_switch_wq);
	init_waitqueue_head(&primary_data->dmr_enable_wq);
	mutex_init(&primary_data->clock_lock);
	mutex_init(&primary_data->timing_lock);
	mutex_init(&primary_data->dbi_data_lock);
	mutex_init(&primary_data->dmr_data_lock);
	mutex_init(&primary_data->od_primary.od_load_param_lock);
	mutex_init(&primary_data->od_primary.od_enable_req_lock);
	mutex_init(&primary_data->od_primary.od_tuning_lock);

	primary_data->dmr_support = comp->mtk_crtc->panel_ext->params->is_support_dmr;
	primary_data->od_support = comp->mtk_crtc->panel_ext->params->is_support_od;
	primary_data->dbi_support = comp->mtk_crtc->panel_ext->params->is_support_dbi;
	atomic_set(&primary_data->od_primary.od_weight_trigger, 0);
	atomic_set(&primary_data->frame_dirty, 0);
	atomic_set(&primary_data->sof_irq_available, 0);
	atomic_set(&primary_data->od_primary.sof_irq_for_od_sram, 0);
	atomic_set(&primary_data->dmr_hrt_done, 0);
	atomic_set(&primary_data->dbi_hrt_done, 0);
	atomic_set(&primary_data->od_primary.od_hrt_done, 0);
	atomic_set(&primary_data->od_primary.od_deinit, 0);
	atomic_set(&primary_data->od_primary.adl_lock, 0);

	crtc_idx = drm_crtc_index(&comp->mtk_crtc->base);
	out_comp = mtk_ddp_comp_request_output(comp->mtk_crtc);
	if (out_comp && (primary_data->dmr_support|| primary_data->od_support))
		out_comp->funcs->io_cmd(out_comp, NULL, DSI_READ_PANELID, &primary_data->panelid);
	mutex_lock(&primary_data->timing_lock);
	mode = mtk_crtc_get_display_mode_by_comp(__func__, &comp->mtk_crtc->base, comp, false);
	mtk_oddmr_drm_mode_to_oddmr_timg(mode, &primary_data->current_timing);
	mutex_unlock(&primary_data->timing_lock);

	if (oddmr_data->data->is_od_table_bl_chg)
		mtk_oddmr_create_workqueue(oddmr_data);
	// start thread for oddmr sof
	sprintf(thread_name, "oddmr_sof_%d", comp->id);
	primary_data->sof_irq_event_task = kthread_create(disp_oddmr_sof_kthread, comp, thread_name);
	cpumask_setall(&mask);
	cpumask_clear_cpu(0, &mask);
	set_cpus_allowed_ptr(primary_data->sof_irq_event_task, &mask);
	if (sched_setscheduler(primary_data->sof_irq_event_task, SCHED_RR, &param))
		pr_notice("oddmr sof_irq_event_task setschedule fail");
	wake_up_process(primary_data->sof_irq_event_task);
}

static uint32_t mtk_oddmr_get_channel_id_by_larb(uint32_t comp_larb_idx, u32 *comp_larb_ids, uint32_t comp_larb_num)
{
	uint32_t ret = -1;

	if((comp_larb_idx < MAX_LARB_NR) && (comp_larb_ids) && (comp_larb_num >=4))
		ret = mtk_disp_lookup_channel(comp_larb_ids[comp_larb_idx]);

	return ret;
}

static int mtk_oddmr_io_cmd(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle,
		enum mtk_ddp_io_cmd cmd, void *params)
{
	struct mtk_drm_private *priv;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRLOW_LOG("cmd %d+\n", cmd);
	if (!(comp->mtk_crtc && comp->mtk_crtc->base.dev)) {
		ODDMRFLOW_LOG("%s %u has invalid CRTC or device\n", mtk_dump_comp_str(comp), cmd);
		return -INVALID;
	}

	priv = comp->mtk_crtc->base.dev->dev_private;

	switch (cmd) {
	case PQ_FILL_COMP_PIPE_INFO:
	{
		bool *is_right_pipe = &oddmr_data->is_right_pipe;
		int ret, *path_order = &oddmr_data->path_order;
		struct mtk_ddp_comp **companion = &oddmr_data->companion;
		struct mtk_disp_oddmr *companion_data;

		if (atomic_read(&comp->mtk_crtc->pq_data->pipe_info_filled) == 1)
			break;
		ret = disp_pq_helper_fill_comp_pipe_info(comp, path_order, is_right_pipe, companion);
		if (!ret && comp->mtk_crtc->is_dual_pipe && oddmr_data->companion) {
			companion_data = comp_to_oddmr(oddmr_data->companion);
			companion_data->path_order = oddmr_data->path_order;
			companion_data->is_right_pipe = !oddmr_data->is_right_pipe;
			companion_data->companion = comp;
		}
		//disp_oddmr_data_init(comp);
		disp_oddmr_primary_data_init(comp);
		if (comp->mtk_crtc->is_dual_pipe && oddmr_data->companion) {
			//disp_oddmr_data_init(data->companion);
			disp_oddmr_primary_data_init(oddmr_data->companion);
		}
	}
		break;
	case FRAME_DIRTY:
	{
		if (oddmr_data->is_right_pipe)
			break;
		if (!atomic_read(&oddmr_data->primary_data->frame_dirty)) {
			atomic_set(&oddmr_data->primary_data->frame_dirty, 1);
			wake_up_interruptible(&oddmr_data->primary_data->frame_dirty_wq);
		}
		if (oddmr_data->data->od_version >= MTK_OD_V4)
			oddmr_data->primary_data->od_primary.prev_frame = 0;//AC frame
	}
		break;
	case ODDMR_TRIG_CTL:
	{
		uint32_t on = *(uint32_t *)params;

		if (oddmr_data->is_right_pipe)
			break;
		g_od_check_trigger = on;
	}
		break;
	case DISP_BL_CHG:
	{
		uint32_t bl_level = *(uint32_t *)params;

		if (oddmr_data->is_right_pipe)
			break;
		CRTC_MMP_MARK(0, oddmr_dmr_io_cmd, DISP_BL_CHG, bl_level);
		mtk_oddmr_bl_chg(comp, bl_level, handle);
	}
		break;
	case ODDMR_TIMING_CHG:
	{
		struct mtk_oddmr_timing *timing = (struct mtk_oddmr_timing *)params;

		if (oddmr_data->is_right_pipe)
			break;
		CRTC_MMP_MARK(0, oddmr_dmr_io_cmd, ODDMR_TIMING_CHG, timing->vrefresh);
		mtk_oddmr_timing_chg(comp, timing, handle);
	}
		break;
	case ODDMR_DBV_MODE_CHG:
	{
		uint32_t dbv_mode = *(uint32_t *)params;

		if (oddmr_data->is_right_pipe)
			break;
		CRTC_MMP_MARK(0, oddmr_dmr_io_cmd, ODDMR_DBV_MODE_CHG, dbv_mode);
		mtk_oddmr_dbv_mode_chg(comp, dbv_mode, handle);
	}
		break;
	case ODDMR_BINSET_CHG:
	{
		uint32_t dmr_binset_idx = *(uint32_t *)params;
		bool dmr_support;

		if (oddmr_data->is_right_pipe)
			break;
		CRTC_MMP_MARK(0, oddmr_dmr_io_cmd, ODDMR_BINSET_CHG, dmr_binset_idx);
		mtk_oddmr_binset_chg(comp, dmr_binset_idx, handle);
	}
		break;
	case COMP_ODDMR_VALID_HRT:
	{
		unsigned int cur_binset, cur_bin_idx, new_bin_idx;
		unsigned int bl_level, vrefresh, dbv_mode, binset_idx;
		unsigned int dmr_timing_state = 0;
		unsigned int cus_setting_state;

		if (!(oddmr_data->primary_data->dmr_support || oddmr_data->primary_data->dbi_support ||
			oddmr_data->primary_data->od_support))
			break;

		/* get current binset idx, dvb, fps and dbv_mode */
		mutex_lock(&oddmr_data->primary_data->timing_lock);
		bl_level = oddmr_data->primary_data->current_timing.bl_level;
		vrefresh = oddmr_data->primary_data->current_timing.vrefresh;
		dbv_mode = oddmr_data->primary_data->current_timing.dbv_mode;
		binset_idx = oddmr_data->primary_data->current_timing.binset_idx;
		mutex_unlock(&oddmr_data->primary_data->timing_lock);

		mutex_lock(&oddmr_data->primary_data->dmr_data_lock);
		if (oddmr_data->dmr_data.dmr_bl_level != bl_level) {
			DDPINFO("dmr_bl_level change from %d to %d\n",
				oddmr_data->dmr_data.dmr_bl_level, bl_level);
			oddmr_data->dmr_data.dmr_bl_level = bl_level;
			dmr_timing_state = 1;
			oddmr_data->remap_data.remap_update = 1;
		}
		if (oddmr_data->dmr_data.dmr_vrefresh != vrefresh) {
			DDPINFO("dmr_vrefresh change from %d to %d\n",
				oddmr_data->dmr_data.dmr_vrefresh, vrefresh);
			oddmr_data->dmr_data.dmr_vrefresh = vrefresh;
			dmr_timing_state = 1;
		}
		if (oddmr_data->dmr_data.dmr_dbv_mode != dbv_mode) {
			cus_setting_state = atomic_read(&oddmr_data->dmr_data.cus_setting_state);
			if (cus_setting_state == 1 &&
				dbv_mode > oddmr_data->primary_data->dmr_cus_setting_info.dbv_mode_num) {
				PCPR_ERR("%s: dbv_mode:%d is invalid\n", __func__, dbv_mode);
			} else {
				DDPINFO("dmr_dbv_mode change from %d to %d\n",
					oddmr_data->dmr_data.dmr_dbv_mode, dbv_mode);
				oddmr_data->dmr_data.dmr_dbv_mode = dbv_mode;
				dmr_timing_state = 1;
			}
		}
		if (oddmr_data->dmr_data.dmr_binset_idx != binset_idx) {
			DDPINFO("dmr_binset_idx change from %d to %d\n",
				oddmr_data->dmr_data.dmr_binset_idx, binset_idx);
			oddmr_data->dmr_data.dmr_binset_idx = binset_idx;
			dmr_timing_state = 1;
		}
		CRTC_MMP_MARK(0, oddmr_dmr_io_cmd, COMP_ODDMR_VALID_HRT, dmr_timing_state);
		if (oddmr_data->dmr_enable && dmr_timing_state ||
			atomic_read(&oddmr_data->dmr_data.dmr_switch_event) == 1) {
			CRTC_MMP_MARK(0, oddmr_dmr_timing_state_chg, 0, dmr_timing_state);
			atomic_set(&oddmr_data->dmr_data.dmr_timing_state, 1);
			cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);
			if(mtk_oddmr_dmr_binset_check(comp, oddmr_data->dmr_data.dmr_binset_idx,
				oddmr_data->dmr_data.dmr_bl_level, handle)) {
				atomic_set(&oddmr_data->dmr_data.dmr_bin_chg, 1);
				new_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);
				oddmr_data->remap_data.remap_update = 1;
				CRTC_MMP_MARK(0, oddmr_dmr_bin_chg, cur_bin_idx, new_bin_idx);
				DDPINFO("dmr bin index changed from %d to %d\n", cur_bin_idx, new_bin_idx);
			}
		}
		mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);
		if(atomic_read(&oddmr_data->dmr_data.dmr_switch_event) == 1 ||
			oddmr_data->remap_data.remap_update == 1) {
			comp->mtk_crtc->oddmr_remap_update = true;
			oddmr_data->remap_data.remap_update = 0;
		}
		DDPINFO("dmr_hw_enable:%d\n", mtk_oddmr_get_dmr_enable(comp));
	}
		break;
	case COMP_ODDMR_CFG:
	{
		bool sec_on = *(bool *)params;
		int cnt;
		int slc_alloc, slc_period;
		static int dmr_enable;
		static int dbi_enable;
		unsigned int remap_enable;
		unsigned int cur_dbv, cur_binset;
		unsigned int reg_tuning_chg, reg_tuning_en;
		unsigned int dmr_timing_state = 0;
		struct mtk_rect partial_roi;

		slc_alloc = oddmr_data->data->slc_read_alloc;
		slc_period = oddmr_data->data->slc_period;
		if (g_slc_period) {
			slc_alloc = g_slc_read_alloc;
			slc_period = g_slc_period;
		}
		if (oddmr_data->is_right_pipe)
			break;
		//workaround for DX6 AO RTFF
		if((priv->sw_ver == A0_CHIP)&& (priv->data->mmsys_id == MMSYS_MT6995)) {
			CRTC_MMP_MARK(0, oddmr_top_per_frame_cfg, COMP_ODDMR_CFG, 1);
			mtk_oddmr_top_prepare(comp, handle);
			mtk_oddmr_top_config(comp, NULL, handle);
		}

		if (oddmr_data->data->od_version < MTK_OD_V4)
			mtk_oddmr_od_sec_bypass(comp, sec_on, handle);
		else
			mtk_oddmr_od_late_cfg_dual(comp, handle);

		mutex_lock(&oddmr_data->primary_data->dmr_data_lock);
		if (oddmr_data->primary_data->dmr_support) {
			if (atomic_read(&oddmr_data->primary_data->dmr_hrt_done) == 1 &&
				atomic_read(&oddmr_data->dmr_data.dmr_cfg_done) == 2) {
				CRTC_MMP_MARK(0, oddmr_dmr_cfg_done, oddmr_data->dmr_enable, handle);
				comp->mtk_crtc->gce_obj.pkt_info->cb_data->dmr_en_req = DMR_AC_REQUEST;
			}
		}
		if(dmr_enable != oddmr_data->dmr_enable) {
			CRTC_MMP_MARK(0, oddmr_dmr_cfg_done, oddmr_data->dmr_enable, handle);
			oddmr_data->primary_data->slc_frame_cnt[DMR_SLC] = 0;
			mtk_oddmr_dmr_srt_cal(comp, oddmr_data->dmr_enable);
			if (oddmr_data->dmr_enable == 0)
				mtk_oddmr_set_dmr_enable_dual(comp, 0, handle);
			else
				mtk_oddmr_dmr_config(comp, handle);
			if (oddmr_data->data->dmr_version == MTK_DMR_V2)
				mtk_oddmr_bigdmr_config(comp, handle);
			dmr_enable = oddmr_data->dmr_enable;
			atomic_set(&oddmr_data->dmr_data.remap_enable, dmr_enable);
			mtk_oddmr_dmr_change_remap_gain(comp, handle);
			atomic_set(&oddmr_data->dmr_data.dmr_switch_event, 0);
		} else if (oddmr_data->dmr_enable) {
			dmr_timing_state = atomic_read(&oddmr_data->dmr_data.dmr_timing_state);
			CRTC_MMP_MARK(0, oddmr_dmr_io_cmd, COMP_ODDMR_CFG, dmr_timing_state);
			if((priv->sw_ver == A0_CHIP)&& (priv->data->mmsys_id == MMSYS_MT6995)) {
				if (!atomic_read(&oddmr_data->dmr_data.dmr_bin_chg))
					mtk_oddmr_top_dmr_cfg_per_frame(comp, handle);
			}
			if (dmr_timing_state) {
				CRTC_MMP_MARK(0, oddmr_dmr_timing_state_chg, 0, dmr_timing_state);
				mtk_oddmr_dmr_state_chg(comp, handle);
				atomic_set(&oddmr_data->dmr_data.dmr_timing_state, 0);
				wake_up_all(&oddmr_data->primary_data->dmr_switch_wq);
				mtk_oddmr_dmr_change_remap_gain(comp, handle);
			}
			/* dmr register tuning */
			reg_tuning_chg = atomic_read(&oddmr_data->dmr_data.reg_tuning_chg);
			reg_tuning_en = atomic_read(&oddmr_data->reg_tuning_en);
			if (reg_tuning_en && reg_tuning_chg) {
				mtk_oddmr_tuning_cfg(comp, handle, &oddmr_data->primary_data->oddmr_reg_tuning_info);
				atomic_set(&oddmr_data->dmr_data.reg_tuning_chg, 0);
			}
			cnt = oddmr_data->primary_data->slc_frame_cnt[DMR_SLC];
			if (cnt < slc_alloc)
				mtk_oddmr_dmr_set_slc(comp, handle, 6);
			if (cnt >= slc_alloc && cnt < slc_alloc + 2)
				mtk_oddmr_dmr_set_slc(comp, handle, 2);
			oddmr_data->primary_data->slc_frame_cnt[DMR_SLC] = (cnt + 1) % slc_period;
			ODDMRLOW_LOG("dmr slc cnt %d, alloc %d, period %d\n", cnt, slc_alloc, slc_period);
		}
		mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);

		mtk_oddmr_dbi_srt_cal(comp, oddmr_data->dbi_enable);

		if(dbi_enable != oddmr_data->dbi_enable || g_dbi_update) {
			oddmr_data->primary_data->slc_frame_cnt[DBI_SLC] = 0;
			g_dbi_update = 0;
			if (!oddmr_data->dbi_data.hw_init)
				mtk_oddmr_dbi_config(comp,handle);
			mtk_oddmr_set_dbi_enable(comp, oddmr_data->dbi_enable, handle);
			dbi_enable = oddmr_data->dbi_enable;
		} else if (oddmr_data->dbi_enable) {
			cnt = oddmr_data->primary_data->slc_frame_cnt[DBI_SLC];
			if (cnt < slc_alloc)
				mtk_oddmr_dbi_set_slc(comp, handle, 6);
			if (cnt >= slc_alloc && cnt < slc_alloc + 2)
				mtk_oddmr_dbi_set_slc(comp, handle, 2);
			oddmr_data->primary_data->slc_frame_cnt[DBI_SLC] = (cnt + 1) % slc_period;
			ODDMRLOW_LOG("dbi slc cnt %d, alloc %d, period %d\n", cnt, slc_alloc, slc_period);

			if((priv->sw_ver == A0_CHIP)&& (priv->data->mmsys_id == MMSYS_MT6995))
				mtk_oddmr_dbi_config_per_frame_MT6995_A0(comp, handle);
		}

		if (comp->mtk_crtc->oddmr_remap_update == true)
			mtk_oddmr_remap_config(comp, handle);

		if((priv->sw_ver == A0_CHIP)&& (priv->data->mmsys_id == MMSYS_MT6995)) {
			CRTC_MMP_MARK(0, oddmr_top_per_frame_cfg, COMP_ODDMR_CFG, 2);
			partial_roi.height = oddmr_data->roi_height;
			partial_roi.width = oddmr_data->cfg.width;
			partial_roi.x = 0;
			partial_roi.y = oddmr_data->roi_y;
			mtk_oddmr_set_partial_update(comp, handle,
				partial_roi, oddmr_data->set_partial_update);
		}
		break;
	}
	case PMQOS_GET_LARB_PORT_HRT_BW: {
		struct mtk_larb_port_bw *data = (struct mtk_larb_port_bw *)params;
		int weight = 0;
		unsigned int bw_base = data->bw_base;

		data->larb_id = -1;
		data->bw = 0;
		if (data->type != CHANNEL_HRT_RW && data->type != CHANNEL_HRT_WRITE)
			break;

		if (comp->larb_num == 1)
			data->larb_id = comp->larb_id;
		else if (comp->larb_num > 1)
			data->larb_id = comp->larb_ids[0];

		if (data->larb_id < 0)
			break;

		if(oddmr_data->data->multi_larbs_support){
			mtk_oddmr_cal_larb_bw(comp,data);
			CRTC_MMP_MARK(0, oddmr_dmr_io_cmd, PMQOS_GET_LARB_PORT_HRT_BW, weight);
			break;
		}

		mtk_oddmr_sum_hrt(comp, data->type, &weight);
		CRTC_MMP_MARK(0, oddmr_dmr_io_cmd, PMQOS_GET_LARB_PORT_HRT_BW, weight);
		if (weight > 0) {
			if (!bw_base)
				bw_base = mtk_drm_primary_frame_bw(&comp->mtk_crtc->base);
			data->bw = bw_base * weight / 400;
			DDPINFO("%s, oddmr comp:%d, larb:%d, type:%d, bw:%d, weight:%d\n",
				__func__, comp->id, data->larb_id, data->type, data->bw, weight);
		}
		break;
	}
	case PMQOS_UPDATE_BW:
	{
		struct mtk_drm_private *priv =
			comp->mtk_crtc->base.dev->dev_private;
		unsigned int force_update = 0; /* force_update repeat last qos BW */
		unsigned int update_pending = 0;
		unsigned int crtc_idx, channel_id = 0;
		struct drm_crtc *crtc;
		struct mtk_drm_crtc *mtk_crtc;

		if (!mtk_drm_helper_get_opt(priv->helper_opt,
				MTK_DRM_OPT_MMQOS_SUPPORT))
			break;

		mtk_crtc = comp->mtk_crtc;
		crtc = &mtk_crtc->base;
		crtc_idx = drm_crtc_index(crtc);

		if (priv->data->mmsys_id == MMSYS_MT6991)
			channel_id = 3;
		else if (priv->data->mmsys_id == MMSYS_MT6993)
			channel_id = 2;

		ODDMRLOW_LOG("srt odr(%u,%u),odw(%u,%u),dmrr(%u,%u) dbi(%u,%u)\n",
			oddmr_data->last_qos_srt_odr, oddmr_data->qos_srt_odr,
			oddmr_data->last_qos_srt_odw, oddmr_data->qos_srt_odw,
			oddmr_data->last_qos_srt_dmrr, oddmr_data->qos_srt_dmrr,
			oddmr_data->last_qos_srt_dbir, oddmr_data->qos_srt_dbir);
		CRTC_MMP_MARK(0, oddmr_dmr_io_cmd, PMQOS_UPDATE_BW, oddmr_data->qos_srt_dmrr);

		if (params) {
			force_update = *(unsigned int *)params;
			update_pending = (force_update == DISP_BW_UPDATE_PENDING);
			force_update = (force_update == DISP_BW_FORCE_UPDATE) ? 1 : 0;
		}

		if (!force_update && !update_pending) {
			mtk_crtc->total_srt += oddmr_data->qos_srt_odr;
			if(oddmr_data->data->multi_larbs_support)
				channel_id = mtk_oddmr_get_channel_id_by_larb(oddmr_data->larb_odr,
					comp->larb_ids, comp->larb_num);
			if (channel_id < 4)
				priv->srt_channel_bw_sum[crtc_idx][channel_id] += oddmr_data->qos_srt_odr;


			mtk_crtc->total_srt += oddmr_data->qos_srt_odw;
			if(oddmr_data->data->multi_larbs_support)
				channel_id = mtk_oddmr_get_channel_id_by_larb(oddmr_data->larb_odw,
					comp->larb_ids, comp->larb_num);
			if (channel_id < 4)
				priv->srt_channel_write_bw_sum[crtc_idx][channel_id] += oddmr_data->qos_srt_odw;

			mtk_crtc->total_srt += oddmr_data->qos_srt_dmrr;
			if(oddmr_data->data->multi_larbs_support)
				channel_id = mtk_oddmr_get_channel_id_by_larb(oddmr_data->larb_dmrr,
					comp->larb_ids, comp->larb_num);
			if (channel_id < 4)
				priv->srt_channel_bw_sum[crtc_idx][channel_id] += oddmr_data->qos_srt_dmrr;

			mtk_crtc->total_srt += oddmr_data->qos_srt_dbir;
			if(oddmr_data->data->multi_larbs_support)
				channel_id = mtk_oddmr_get_channel_id_by_larb(oddmr_data->larb_dbir,
					comp->larb_ids, comp->larb_num);
			DDPINFO("get channel id %d", channel_id);
			if (channel_id < 4)
				priv->srt_channel_bw_sum[crtc_idx][channel_id] += oddmr_data->qos_srt_dbir;
		}

		/* process normal */
		if (force_update || oddmr_data->last_qos_srt_odr != oddmr_data->qos_srt_odr) {
			__mtk_disp_set_module_srt(oddmr_data->qos_req_odr, comp,
				oddmr_data->qos_srt_odr, 0, DISP_BW_NORMAL_MODE,
				priv->data->real_srt_ostdl);
			oddmr_data->last_qos_srt_odr = oddmr_data->qos_srt_odr;
			if (!force_update && update_pending) {
				comp->mtk_crtc->total_srt += oddmr_data->qos_srt_odr;
				if(oddmr_data->data->multi_larbs_support)
					channel_id = mtk_oddmr_get_channel_id_by_larb(oddmr_data->larb_odr,
						comp->larb_ids, comp->larb_num);
				if (channel_id < 4)
					priv->srt_channel_bw_sum[crtc_idx][channel_id] += oddmr_data->qos_srt_odr;
			}
		}
		if (force_update || oddmr_data->last_qos_srt_odw != oddmr_data->qos_srt_odw) {
			__mtk_disp_set_module_srt(oddmr_data->qos_req_odw, comp,
				oddmr_data->qos_srt_odw, 0, DISP_BW_NORMAL_MODE,
				priv->data->real_srt_ostdl);
			oddmr_data->last_qos_srt_odw = oddmr_data->qos_srt_odw;
			if (!force_update && update_pending) {
				comp->mtk_crtc->total_srt += oddmr_data->qos_srt_odw;
				if(oddmr_data->data->multi_larbs_support)
					channel_id = mtk_oddmr_get_channel_id_by_larb(oddmr_data->larb_odw,
						comp->larb_ids, comp->larb_num);
				if (channel_id < 4)
					priv->srt_channel_write_bw_sum[crtc_idx][channel_id] += oddmr_data->qos_srt_odw;
			}
		}
		if (force_update || oddmr_data->last_qos_srt_dmrr != oddmr_data->qos_srt_dmrr) {
			CRTC_MMP_MARK(0, oddmr_dmr_srt, oddmr_data->last_qos_srt_dmrr, oddmr_data->qos_srt_dmrr);
			__mtk_disp_set_module_srt(oddmr_data->qos_req_dmrr, comp,
				oddmr_data->qos_srt_dmrr, 0, DISP_BW_NORMAL_MODE,
				priv->data->real_srt_ostdl);
			oddmr_data->last_qos_srt_dmrr = oddmr_data->qos_srt_dmrr;
			if (!force_update && update_pending) {
				comp->mtk_crtc->total_srt += oddmr_data->qos_srt_dmrr;
				if(oddmr_data->data->multi_larbs_support)
					channel_id = mtk_oddmr_get_channel_id_by_larb(oddmr_data->larb_dmrr,
						comp->larb_ids, comp->larb_num);
				if (channel_id < 4)
					priv->srt_channel_bw_sum[crtc_idx][channel_id] += oddmr_data->qos_srt_dmrr;
			}
		}
		if (force_update || oddmr_data->last_qos_srt_dbir != oddmr_data->qos_srt_dbir) {
			__mtk_disp_set_module_srt(oddmr_data->qos_req_dbir, comp,
				oddmr_data->qos_srt_dbir, 0, DISP_BW_NORMAL_MODE,
				priv->data->real_srt_ostdl);
			oddmr_data->last_qos_srt_dbir = oddmr_data->qos_srt_dbir;
			if (!force_update && update_pending) {
				comp->mtk_crtc->total_srt += oddmr_data->qos_srt_dbir;
				if(oddmr_data->data->multi_larbs_support)
					channel_id = mtk_oddmr_get_channel_id_by_larb(oddmr_data->larb_dbir,
						comp->larb_ids, comp->larb_num);
				DDPMSG("get channel1 id %d", channel_id);
				if (channel_id < 4)
					priv->srt_channel_bw_sum[crtc_idx][channel_id] += oddmr_data->qos_srt_dbir;
			}
		}
	}
		break;
	case PMQOS_SET_HRT_BW:
	{
		int od_enable, dmr_enable, dbi_enable, sec_on;
		u32 bw_val, bw_base = *(unsigned int *)params;
		struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;
		u32 layer_num = 0;
		u32 stash_bw = 0;
		int cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);
		struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;

		if (!mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_MMQOS_SUPPORT))
			break;
		sec_on = comp->mtk_crtc->sec_on;
		od_enable = oddmr_data->od_data.od_enable && (!sec_on);
		dmr_enable = oddmr_data->dmr_enable;
		dbi_enable = oddmr_data->dbi_enable;
		od_enable = !!bw_base && od_enable;
		dmr_enable = !!bw_base && dmr_enable;
		dbi_enable = !!bw_base && dbi_enable;

		if (priv->data->respective_ostdl) {
			/* DMR outstanding */
			if (cur_bin_idx == -1)
				dmr_enable = 0;
			layer_num = mtk_oddmr_dmr_bpp(comp, false);
			bw_val = (layer_num * bw_base / 400) * dmr_enable;
			/* stash bw = data_bw / 4096 * 16 */
			if (oddmr_data->data->is_dmr_support_stash) {
				stash_bw = bw_val / 256;
				stash_bw = stash_bw > oddmr_data->data->min_stash_port_bw ?
					stash_bw : oddmr_data->data->min_stash_port_bw; //set low bound
				if (oddmr_data->data->dbi_version == MTK_DBI_V3) {
					stash_bw = stash_bw * dmr_enable;
					__mtk_disp_set_module_hrt(oddmr_data->qos_req_dmrr_stash_hrt,
						comp, stash_bw, priv->data->respective_ostdl);
				} else {
					bw_val += (stash_bw * dmr_enable);
				}
			}
			bw_val = bw_val > oddmr_data->data->min_port_bw ?
				bw_val : oddmr_data->data->min_port_bw; //set low bound
			bw_val *= (dmr_enable > 0) ? 1 : 0;
			__mtk_disp_set_module_hrt(oddmr_data->qos_req_dmrr_hrt, comp, bw_val,
				priv->data->respective_ostdl);
			oddmr_data->last_hrt_dmrr = bw_val;
			oddmr_data->last_hrt_dmrr_stash = stash_bw;
			CRTC_MMP_MARK(0, oddmr_dmr_io_cmd, PMQOS_SET_HRT_BW, bw_val);

			/* DBI outstanding */
			layer_num = mtk_oddmr_dbi_bpp(comp);
			bw_val = (layer_num * bw_base) / 400;
			if (oddmr_data->data->is_dbi_support_stash && oddmr_data->data->dbi_version != MTK_DBI_V3) {
				/* stash bw = data_bw / 4096 * 16 */
				bw_val += (bw_val / 256 > 17) ? (bw_val / 256) : 17;
			}
			bw_val = bw_val > oddmr_data->data->min_port_bw ?
				bw_val : oddmr_data->data->min_port_bw; //set low bound
			bw_val *= (dbi_enable > 0) ? 1 : 0;
			__mtk_disp_set_module_hrt(oddmr_data->qos_req_dbir_hrt, comp, bw_val,
				priv->data->respective_ostdl);
			if(oddmr_data->data->is_dbi_support_stash && oddmr_data->data->dbi_version == MTK_DBI_V3){
				if(bw_val) {
					stash_bw = ((bw_val / 256) > oddmr_data->data->min_stash_port_bw ?
						((bw_val / 256)) : oddmr_data->data->min_stash_port_bw);
					__mtk_disp_set_module_hrt(oddmr_data->qos_req_dbir_stash_hrt,
							comp, stash_bw, priv->data->respective_ostdl);
				} else
					__mtk_disp_set_module_hrt(oddmr_data->qos_req_dbir_stash_hrt,
							comp, 0, priv->data->respective_ostdl);
			}
			oddmr_data->last_hrt_dbir = bw_val;

			/* OD outstanding */
			if (od_enable) {
				/* OD R/W data bw = bpp * base_bw / 400 */
				//mtk_oddmr_od_bpp_v return R+W bpp
				if (oddmr_data->data->od_version >= MTK_OD_V2)
					layer_num = mtk_oddmr_od_bpp_v(comp,
						od_param->od_basic_info.basic_param.od_mode,
						oddmr_data->primary_data->od_primary.scaling_mode_cur);
				else
					layer_num = mtk_oddmr_od_bpp(comp,
						od_param->od_basic_info.basic_param.od_mode,
						oddmr_data->primary_data->od_primary.scaling_mode_cur);
				bw_val = DIV_ROUND_UP(layer_num * bw_base, 2 * 400);
				/* OD R/W stash bw = data_bw / 4096 * 16 */
				if (oddmr_data->data->od_version >= MTK_OD_V3) {
					if (oddmr_data->data->is_od_support_stash) {
						stash_bw = bw_val / 256;
						stash_bw = stash_bw > oddmr_data->data->min_stash_port_bw ?
							stash_bw : oddmr_data->data->min_stash_port_bw; //set low bound
					}
					bw_val = bw_val > oddmr_data->data->min_port_bw ?
						bw_val : oddmr_data->data->min_port_bw; //set low bound
				}
			} else {
				bw_val = 0;
				stash_bw = 0;
			}
			__mtk_disp_set_module_hrt(oddmr_data->qos_req_odr_hrt, comp, bw_val,
				priv->data->respective_ostdl);
			__mtk_disp_set_module_hrt(oddmr_data->qos_req_odw_hrt, comp, bw_val,
				priv->data->respective_ostdl);
			oddmr_data->last_hrt_odrw = bw_val;
			if (oddmr_data->data->is_od_support_stash &&
					oddmr_data->data->od_version >= MTK_OD_V3) {
				__mtk_disp_set_module_hrt(oddmr_data->qos_req_odr_stash_hrt, comp, stash_bw,
					priv->data->respective_ostdl);
				__mtk_disp_set_module_hrt(oddmr_data->qos_req_odw_stash_hrt, comp, stash_bw,
					priv->data->respective_ostdl);
				oddmr_data->last_hrt_odrw_stash = stash_bw;
			}
		} else {
			oddmr_data->last_hrt_dmrr = dmr_enable;
			oddmr_data->last_hrt_dbir = dbi_enable;
			oddmr_data->last_hrt_odrw = od_enable;
			__mtk_disp_set_module_hrt(oddmr_data->qos_req_dmrr_hrt, comp, dmr_enable,
				priv->data->respective_ostdl);
			__mtk_disp_set_module_hrt(oddmr_data->qos_req_dbir_hrt, comp, dbi_enable,
				priv->data->respective_ostdl);
			__mtk_disp_set_module_hrt(oddmr_data->qos_req_odr_hrt, comp, od_enable,
				priv->data->respective_ostdl);
			__mtk_disp_set_module_hrt(oddmr_data->qos_req_odw_hrt, comp, od_enable,
				priv->data->respective_ostdl);
		}
		ODDMRLOW_LOG("hrt od %d dmr %d\n", od_enable, dmr_enable);
	}
		break;
	case PMQOS_SET_HRT_BW_DELAY:
	{
		int od_enable, dmr_enable, dbi_enable, sec_on;
		u32 bw_val, bw_base = *(unsigned int *)params;
		struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
		struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;
		u32 layer_num = 0;
		u32 stash_bw = 0;
		int cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);
		struct mtk_oddmr_od_param *od_param = &oddmr_data->primary_data->od_primary.od_param;

		if (!mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_MMQOS_SUPPORT))
			break;
		if (!priv->data->respective_ostdl) {
			PCPR_ERR("respective_ostdl do not set\n");
			break;
		}
		if (!handle) {
			PCPR_ERR("no cmdq handle\n");
			break;
		}

		sec_on = comp->mtk_crtc->sec_on;
		od_enable = oddmr_data->od_data.od_enable && (!sec_on);
		dmr_enable = oddmr_data->dmr_enable;
		dbi_enable = oddmr_data->dbi_enable;
		od_enable = !!bw_base && od_enable;
		dmr_enable = !!bw_base && dmr_enable;
		dbi_enable = !!bw_base && dbi_enable;

		/* DMR outstanding */
		if (cur_bin_idx == -1)
			dmr_enable = 0;
		layer_num = mtk_oddmr_dmr_bpp(comp, false);
		bw_val = (layer_num * bw_base / 400) * dmr_enable;
		if (oddmr_data->data->is_dmr_support_stash) {
			/* stash bw = data_bw / 4096 * 16 */
			stash_bw = bw_val / 256;
			stash_bw = stash_bw > oddmr_data->data->min_stash_port_bw ?
				stash_bw : oddmr_data->data->min_stash_port_bw; //set low bound
			if (oddmr_data->data->dbi_version == MTK_DBI_V3)
				stash_bw = stash_bw * dmr_enable;
			else
				bw_val += (stash_bw * dmr_enable);
		}
		bw_val = bw_val > oddmr_data->data->min_port_bw ?
			bw_val : oddmr_data->data->min_port_bw; //set low bound
		bw_val *= (dmr_enable > 0) ? 1 : 0;
		if (bw_val > oddmr_data->last_hrt_dmrr) {
			CRTC_MMP_MARK(0, oddmr_dmr_io_cmd, PMQOS_SET_HRT_BW_DELAY, 1);
			ODDMRLOW_LOG("dmrr bw_val fast up %u -> %u\n", oddmr_data->last_hrt_dmrr, bw_val);
			__mtk_disp_set_module_hrt(oddmr_data->qos_req_dmrr_hrt, comp, bw_val,
				priv->data->respective_ostdl);
			cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
				mtk_get_gce_backup_slot_pa(mtk_crtc, DISP_SLOT_CUR_HRT_VAL_DMRR),
				NO_PENDING_HRT, ~0);
			if (oddmr_data->data->dbi_version >= MTK_DBI_V3) {
				ODDMRLOW_LOG("dmrr stash_bw fast up %u -> %u\n",
					oddmr_data->last_hrt_dmrr_stash, stash_bw);
				__mtk_disp_set_module_hrt(oddmr_data->qos_req_dmrr_stash_hrt,
					comp, stash_bw, priv->data->respective_ostdl);
				cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
					mtk_get_gce_backup_slot_pa(mtk_crtc, DISP_SLOT_CUR_HRT_VAL_DMRR_STASH),
					NO_PENDING_HRT, ~0);
			}
		} else if (bw_val < oddmr_data->last_hrt_dmrr) {
			CRTC_MMP_MARK(0, oddmr_dmr_io_cmd, PMQOS_SET_HRT_BW_DELAY, 2);
			ODDMRLOW_LOG("dmrr bw_val will slow down %u -> %u\n",
				oddmr_data->last_hrt_dmrr, bw_val);
			cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
				mtk_get_gce_backup_slot_pa(mtk_crtc, DISP_SLOT_CUR_HRT_VAL_DMRR),
				bw_val, ~0);
			if (oddmr_data->data->dbi_version >= MTK_DBI_V3) {
				ODDMRLOW_LOG("dmrr stash_bw will slow down %u -> %u\n",
					oddmr_data->last_hrt_dmrr_stash, stash_bw);
				cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
					mtk_get_gce_backup_slot_pa(mtk_crtc, DISP_SLOT_CUR_HRT_VAL_DMRR_STASH),
					stash_bw, ~0);
			}
		}
		oddmr_data->last_hrt_dmrr = bw_val;
		oddmr_data->last_hrt_dmrr_stash = stash_bw;

		/* DBI outstanding */
		layer_num = mtk_oddmr_dbi_bpp(comp);
		bw_val = (layer_num * bw_base) / 400;
		if (oddmr_data->data->is_dbi_support_stash && oddmr_data->data->dbi_version != MTK_DBI_V3) {
			/* stash bw = data_bw / 4096 * 16 */
			bw_val += (bw_val / 256 > 17) ? (bw_val / 256) : 17;
		}
		bw_val = bw_val > oddmr_data->data->min_port_bw ?
				bw_val : oddmr_data->data->min_port_bw; //set low bound
		bw_val *= (dbi_enable > 0) ? 1 : 0;
		if (bw_val > oddmr_data->last_hrt_dbir) {
			ODDMRLOW_LOG("dbir bw_val fast up %u -> %u\n", oddmr_data->last_hrt_dbir, bw_val);
			__mtk_disp_set_module_hrt(oddmr_data->qos_req_dbir_hrt, comp, bw_val,
				priv->data->respective_ostdl);
			cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
				mtk_get_gce_backup_slot_pa(mtk_crtc, DISP_SLOT_CUR_HRT_VAL_DBIR),
				NO_PENDING_HRT, ~0);
			if(oddmr_data->data->is_dbi_support_stash && oddmr_data->data->dbi_version == MTK_DBI_V3){
				if(bw_val) {
					stash_bw = ((bw_val / 256) > oddmr_data->data->min_stash_port_bw ?
						((bw_val / 256)) : oddmr_data->data->min_stash_port_bw);
					__mtk_disp_set_module_hrt(oddmr_data->qos_req_dbir_stash_hrt,
							comp, stash_bw, priv->data->respective_ostdl);
				} else
					__mtk_disp_set_module_hrt(oddmr_data->qos_req_dbir_stash_hrt,
							comp, 0, priv->data->respective_ostdl);
			}
		} else if (bw_val < oddmr_data->last_hrt_dbir) {
			ODDMRLOW_LOG("dbir bw_val will slow down %u -> %u\n",
				oddmr_data->last_hrt_dbir, bw_val);
			cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
				mtk_get_gce_backup_slot_pa(mtk_crtc, DISP_SLOT_CUR_HRT_VAL_DBIR),
				bw_val, ~0);
		}
		oddmr_data->last_hrt_dbir = bw_val;

		/* OD outstanding */
		if (od_enable) {
			/* OD R/W data bw = bpp * base_bw / 400 */
			//mtk_oddmr_od_bpp_v return R+W bpp
			if (oddmr_data->data->od_version >= MTK_OD_V2)
				layer_num = mtk_oddmr_od_bpp_v(comp,
					od_param->od_basic_info.basic_param.od_mode,
					oddmr_data->primary_data->od_primary.scaling_mode_cur);
			else
				layer_num = mtk_oddmr_od_bpp(comp,
					od_param->od_basic_info.basic_param.od_mode,
					oddmr_data->primary_data->od_primary.scaling_mode_cur);
			bw_val = DIV_ROUND_UP(layer_num * bw_base, 2 * 400);
			/* OD R/W stash bw = data_bw / 4096 * 16 */
			if (oddmr_data->data->od_version >= MTK_OD_V3) {
				if (oddmr_data->data->is_od_support_stash) {
					stash_bw = bw_val / 256;
					stash_bw = stash_bw > oddmr_data->data->min_stash_port_bw ?
						stash_bw : oddmr_data->data->min_stash_port_bw; //set low bound
				}
				bw_val = bw_val > oddmr_data->data->min_port_bw ?
					bw_val : oddmr_data->data->min_port_bw; //set low bound
			}
		} else {
			bw_val = 0;
			stash_bw = 0;
		}
		if (bw_val > oddmr_data->last_hrt_odrw) {
			ODDMRLOW_LOG("odrw bw_val fast up %u -> %u\n", oddmr_data->last_hrt_odrw, bw_val);
			__mtk_disp_set_module_hrt(oddmr_data->qos_req_odr_hrt, comp, bw_val,
				priv->data->respective_ostdl);
			__mtk_disp_set_module_hrt(oddmr_data->qos_req_odw_hrt, comp, bw_val,
				priv->data->respective_ostdl);
			cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
				mtk_get_gce_backup_slot_pa(mtk_crtc, DISP_SLOT_CUR_HRT_VAL_ODRW),
				NO_PENDING_HRT, ~0);
			if (oddmr_data->data->is_od_support_stash &&
					oddmr_data->data->od_version >= MTK_OD_V3) {
				ODDMRLOW_LOG("odrw stash_bw fast up %u -> %u\n",
					oddmr_data->last_hrt_odrw_stash, stash_bw);
				__mtk_disp_set_module_hrt(oddmr_data->qos_req_odr_stash_hrt, comp, stash_bw,
					priv->data->respective_ostdl);
				__mtk_disp_set_module_hrt(oddmr_data->qos_req_odw_stash_hrt, comp, stash_bw,
					priv->data->respective_ostdl);
				cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
					mtk_get_gce_backup_slot_pa(mtk_crtc, DISP_SLOT_CUR_HRT_VAL_ODRW_STASH),
					NO_PENDING_HRT, ~0);
			}
		} else if (bw_val < oddmr_data->last_hrt_odrw) {
			ODDMRLOW_LOG("odrw bw_val will slow down %u -> %u\n",
				oddmr_data->last_hrt_odrw, bw_val);
			cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
				mtk_get_gce_backup_slot_pa(mtk_crtc, DISP_SLOT_CUR_HRT_VAL_ODRW),
				bw_val, ~0);
			if (oddmr_data->data->is_od_support_stash &&
					oddmr_data->data->od_version >= MTK_OD_V3) {
				ODDMRLOW_LOG("odrw stash_bw will slow down %u -> %u\n",
					oddmr_data->last_hrt_odrw_stash, stash_bw);
				cmdq_pkt_write(handle, mtk_crtc->gce_obj.base,
					mtk_get_gce_backup_slot_pa(mtk_crtc, DISP_SLOT_CUR_HRT_VAL_ODRW_STASH),
					stash_bw, ~0);
			}
		}
		oddmr_data->last_hrt_odrw = bw_val;
		if (oddmr_data->data->is_od_support_stash &&
				oddmr_data->data->od_version >= MTK_OD_V3)
			oddmr_data->last_hrt_odrw_stash = stash_bw;

		ODDMRLOW_LOG("hrt dmrr %d dbir %d odrw %d\n",
			oddmr_data->last_hrt_dmrr, oddmr_data->last_hrt_dbir, oddmr_data->last_hrt_odrw);
	}
		break;
	case PMQOS_SET_HRT_BW_DELAY_POST:
	{
		u32 bw_val = 0;
		u32 stash_bw = 0;
		struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
		struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;

		if (!mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_MMQOS_SUPPORT))
			break;

		if (!priv->data->respective_ostdl) {
			PCPR_ERR("respective_ostdl do not set\n");
			break;
		}

		/* DMR outstanding */
		bw_val = *(unsigned int *)mtk_get_gce_backup_slot_va(mtk_crtc,
			DISP_SLOT_CUR_HRT_VAL_DMRR);
		stash_bw = *(unsigned int *)mtk_get_gce_backup_slot_va(mtk_crtc,
			DISP_SLOT_CUR_HRT_VAL_DMRR_STASH);
		if (bw_val != NO_PENDING_HRT && bw_val >= oddmr_data->last_hrt_dmrr) {
			CRTC_MMP_MARK(0, oddmr_dmr_io_cmd, PMQOS_SET_HRT_BW_DELAY_POST, bw_val);
			ODDMRLOW_LOG("dmrr bw_val final down to %u,last:%u\n", bw_val, oddmr_data->last_hrt_dmrr);
			__mtk_disp_set_module_hrt(oddmr_data->qos_req_dmrr_hrt, comp, bw_val,
				priv->data->respective_ostdl);
			*(unsigned int *)mtk_get_gce_backup_slot_va(mtk_crtc,
				DISP_SLOT_CUR_HRT_VAL_DMRR) = NO_PENDING_HRT;
			if (oddmr_data->data->dbi_version >= MTK_DBI_V3) {
				ODDMRLOW_LOG("dmrr stash bw final down to %u,last:%u\n",
					stash_bw, oddmr_data->last_hrt_dmrr_stash);
				__mtk_disp_set_module_hrt(oddmr_data->qos_req_dmrr_stash_hrt,
					comp, stash_bw, priv->data->respective_ostdl);
				*(unsigned int *)mtk_get_gce_backup_slot_va(mtk_crtc,
					DISP_SLOT_CUR_HRT_VAL_DMRR_STASH) = NO_PENDING_HRT;
			}
		}

		/* DBI outstanding */
		bw_val = *(unsigned int *)mtk_get_gce_backup_slot_va(mtk_crtc,
			DISP_SLOT_CUR_HRT_VAL_DBIR);
		if (bw_val != NO_PENDING_HRT && bw_val >= oddmr_data->last_hrt_dbir) {
			ODDMRLOW_LOG("dbir bw_val final down to %u,last:%u\n", bw_val, oddmr_data->last_hrt_dbir);
			__mtk_disp_set_module_hrt(oddmr_data->qos_req_dbir_hrt, comp, bw_val,
				priv->data->respective_ostdl);
			*(unsigned int *)mtk_get_gce_backup_slot_va(mtk_crtc,
				DISP_SLOT_CUR_HRT_VAL_DBIR) =	NO_PENDING_HRT;
			if(oddmr_data->data->is_dbi_support_stash && oddmr_data->data->dbi_version == MTK_DBI_V3){
				if(bw_val) {
					stash_bw = ((bw_val / 256) > oddmr_data->data->min_stash_port_bw ?
						((bw_val / 256)) : oddmr_data->data->min_stash_port_bw);
					__mtk_disp_set_module_hrt(oddmr_data->qos_req_dbir_stash_hrt,
							comp, stash_bw, priv->data->respective_ostdl);
				} else
					__mtk_disp_set_module_hrt(oddmr_data->qos_req_dbir_stash_hrt,
							comp, 0, priv->data->respective_ostdl);
			}
		}

		/* OD outstanding */
		bw_val = *(unsigned int *)mtk_get_gce_backup_slot_va(mtk_crtc,
			DISP_SLOT_CUR_HRT_VAL_ODRW);
		if (bw_val != NO_PENDING_HRT && bw_val >= oddmr_data->last_hrt_odrw) {
			ODDMRLOW_LOG("odrw bw_val final down to %u,last:%u\n", bw_val, oddmr_data->last_hrt_odrw);
			__mtk_disp_set_module_hrt(oddmr_data->qos_req_odr_hrt, comp, bw_val,
				priv->data->respective_ostdl);
			__mtk_disp_set_module_hrt(oddmr_data->qos_req_odw_hrt, comp, bw_val,
				priv->data->respective_ostdl);
			*(unsigned int *)mtk_get_gce_backup_slot_va(mtk_crtc,
				DISP_SLOT_CUR_HRT_VAL_ODRW) =	NO_PENDING_HRT;
			if (oddmr_data->data->is_od_support_stash &&
					oddmr_data->data->od_version >= MTK_OD_V3) {
				stash_bw = *(unsigned int *)mtk_get_gce_backup_slot_va(mtk_crtc,
					DISP_SLOT_CUR_HRT_VAL_ODRW_STASH);
				ODDMRLOW_LOG("odrw stash_bw final down to %u,last:%u\n",
					stash_bw, oddmr_data->last_hrt_odrw_stash);
				__mtk_disp_set_module_hrt(oddmr_data->qos_req_odr_stash_hrt, comp, stash_bw,
					priv->data->respective_ostdl);
				__mtk_disp_set_module_hrt(oddmr_data->qos_req_odw_stash_hrt, comp, stash_bw,
					priv->data->respective_ostdl);
				*(unsigned int *)mtk_get_gce_backup_slot_va(mtk_crtc,
					DISP_SLOT_CUR_HRT_VAL_ODRW_STASH) =	NO_PENDING_HRT;
			}
		}
	}
		break;
	case GET_VALID_PARTIAL_ROI:
	{
		struct mtk_rect *partial_roi = NULL;

		partial_roi = (struct mtk_rect *)params;
		mtk_cal_oddmr_valid_partial_roi(comp, partial_roi);
	}
		break;
	case BYPASS_SPR2RGB:
	{
		bool s2r_bypass = *(bool *)params;

		mtk_oddmr_s2r_bypass(comp, handle, s2r_bypass);
	}
		break;
	case GET_ODDMR_CUS_OWN_DATA:
	{
		struct cus_own_data *cus_data = NULL;

		ODDMRLOW_LOG("+\n");
		if (oddmr_data->is_right_pipe)
			break;
		cus_data = (struct cus_own_data *)params;
		mtk_oddmr_get_dmr_cus_own_data(comp, cus_data);
	}
		break;
	default:
		break;
	}
	if (oddmr_data->primary_data->dmr_support && oddmr_data->dmr_enable)
		CRTC_MMP_MARK(0, oddmr_dmr_io_cmd, 0xFFFF, 0xFFFF);
	return 0;
}

static void mtk_oddmr_bypass(struct mtk_ddp_comp *comp, int bypass,
		int caller, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	bool od_support;

	DDPINFO("%s: comp: %s, bypass: %d, caller: %d\n",
		__func__, mtk_dump_comp_str(comp), bypass, caller);

	if (oddmr_data->is_right_pipe)
		return;

	switch (caller) {
	case PQ_FEATURE_KRN_DOZE:
	{
		//mtk_oddmr_dmr_bypass(comp, bypass, caller, handle);
		break;
	}
	case PQ_FEATURE_KRN_PU:
	{
		mtk_oddmr_pq_od_bypass(comp, bypass, caller, handle);
		break;
	}
	case PQ_FEATURE_KRN_OPT_USE_PQ:
	{
		if (oddmr_data->data->od_version < MTK_OD_V4)
			mtk_oddmr_pq_od_bypass(comp, bypass, caller, handle);
		break;
	}
	default:
		ODDMRFLOW_LOG("invalid caller: %d\n", caller);
		break;
	}
}

/* all oddmr user cmd use handle dualpipe itself because it is not drm atomic */
static int mtk_oddmr_user_cmd(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle,
		uint32_t cmd, void *data)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRFLOW_LOG("+ cmd: %d\n", cmd);
	/* only handle comp0 as main oddmr comp */
	if (comp->id == DDP_COMPONENT_ODDMR1)
		return 0;

	switch (cmd) {
	case ODDMR_CMD_OD_SET_WEIGHT:
	case ODDMR_CMD_OD_ENABLE:
	case ODDMR_CMD_OD_INIT_END:
	case ODDMR_CMD_OD_TUNING_WRITE_SRAM:
	{
		return mtk_oddmr_od_user_cmd(comp, handle, cmd, data);
	}
	case ODDMR_CMD_DMR_ENABLE:
	{
		uint32_t value = *(uint32_t *)data;

		mtk_oddmr_set_dmr_enable_dual(comp, value, handle);
		break;
	}
	case ODDMR_CMD_ODDMR_REMAP_EN:
	{
		mutex_lock(&oddmr_data->primary_data->dbi_data_lock);
		mtk_oddmr_dbi_change_remap_gain(comp, handle,
			oddmr_data->dbi_data.cur_max_time, USER_REGISTER);
		mtk_oddmr_remap_set_enable(comp, handle, true);
		mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
		break;
	}
	case ODDMR_CMD_ODDMR_REMAP_OFF:
	{
		mtk_oddmr_remap_set_enable(comp, handle, false);
		break;
	}
	case ODDMR_CMD_ODDMR_REMAP_CHG:
	{
		mutex_lock(&oddmr_data->primary_data->dbi_data_lock);
		mtk_oddmr_dbi_change_remap_gain(comp, handle,
			oddmr_data->dbi_data.cur_max_time, BL_CHG);
		mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
		break;
	}
	case ODDMR_CMD_SET_SPR2RGB:
	{
		mtk_oddmr_set_spr2rgb_dual(comp, handle);
		break;
	}
	default:
	ODDMRFLOW_LOG("error cmd: %d\n", cmd);
	return -EINVAL;
	}
	return 0;
}

//workaround for DX6 AO RTFF
void mtk_oddmr_top_cfg_per_frame(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle)
{
	struct mtk_ddp_comp *comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ODDMR, 0);
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint32_t value = 0, mask = 0;
	struct mtk_rect partial_roi;

	ODDMRAPI_LOG("+\n");
	if (!handle) {
		PCPR_ERR("%s, handle is NULL\n", __func__);
		return;
	}

	CRTC_MMP_MARK(0, oddmr_top_per_frame_cfg, COMP_ODDMR_CFG, 3);
	mtk_oddmr_top_prepare(comp, handle);
	mtk_oddmr_top_config(comp, NULL, handle);

	if (oddmr_data->dbi_enable)
		mtk_oddmr_dbi_config_per_frame_MT6995_A0(comp, handle);

	if (oddmr_data->dmr_enable)
		mtk_oddmr_top_dmr_cfg_per_frame(comp, handle);

	mtk_oddmr_od_restore_pre_cfg_mt6995(comp, handle);
	mtk_oddmr_od_restore_late_cfg_mt6995(comp, handle);

	partial_roi.height = oddmr_data->roi_height;
	partial_roi.width = oddmr_data->cfg.width;
	partial_roi.x = 0;
	partial_roi.y = oddmr_data->roi_y;
	mtk_oddmr_set_partial_update(comp, handle, partial_roi, oddmr_data->set_partial_update);
}

static void disp_oddmr_on_start_of_frame(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	bool od_support = oddmr_data->primary_data->od_support;

	if (!comp)
		return;

	if (oddmr_data->data->od_version >= MTK_OD_V4)
		ODDMRAPI_LOG("+\n");
	if (od_support == true &&
			oddmr_data->primary_data->od_state >= ODDMR_INIT_DONE &&
			oddmr_data->primary_data->od_primary.od_fps_mode == 1) {
		oddmr_data->primary_data->od_primary.sof_time_last = oddmr_data->primary_data->od_primary.sof_time;
		oddmr_data->primary_data->od_primary.sof_time = comp->mtk_crtc->sof_time;
	}

	if (od_support == true && oddmr_data->primary_data->od_state >= ODDMR_LOAD_PARTS) {
		if (!atomic_read(&oddmr_data->primary_data->od_primary.sof_irq_for_od_sram)) {
			atomic_set(&oddmr_data->primary_data->od_primary.sof_irq_for_od_sram, 1);
			wake_up_interruptible(&oddmr_data->primary_data->od_primary.od_sram_wq);
		}
	}

	if (oddmr_data->data->od_version >= MTK_OD_V4)
		return;

	if (od_support == false ||
			oddmr_data->primary_data->od_state < ODDMR_INIT_DONE ||
			oddmr_data->od_data.od_enable == 0)
		return;
	if (!atomic_read(&oddmr_data->primary_data->sof_irq_available)) {
		atomic_set(&oddmr_data->primary_data->sof_irq_available, 1);
		irq_log_store();
		wake_up_interruptible(&oddmr_data->primary_data->sof_irq_wq);
		irq_log_store();
	}
}

int mtk_oddmr_linear_interpolation(int x, int x1, int y1, int x2, int y2)
{
	int y;

	if(x1 == x2)
		return y1;
	y = (100 * (long long) y1 +
		100 * ((long long) y2 - (long long) y1) *
		((long long) x - (long long) x1) /
		((long long) x2 - (long long) x1)) / 100;
	return y;
}

int mtk_oddmr_linear_interpolation_round(int x, int x1, int y1, int x2, int y2)
{
	int y;

	if (x1 == x2)
		return y1;
	if (x <= x1)
		return y1;
	if (x >= x2)
		return y2;

	y = 100 * (long long) y1 +
		100 * ((long long) y2 - (long long) y1) *
		((long long) x - (long long) x1) /
		((long long) x2 - (long long) x1);
	y = (y >= 0) ? (y + 50) : (y - 50);
	y = y / 100;
	return y;
}

static void *oddmr_realloc_buffer(void *a, int old_size, int new_size)
{
	void *b;

	b = vmalloc(new_size);
	if (b) {
		memcpy(b,a,old_size);
		vfree(a);
	}
	return b;
}

static void insert_buffer(struct bitstream_buffer *a, uint8_t element)
{
	uint8_t *extended_array = NULL;

	if (a->used_entry == a->size) {
		a->size += 10; // extend size for 10 entries each time
		extended_array = (uint8_t *)oddmr_realloc_buffer(a->_buffer, a->size-10, a->size);

		if (extended_array != NULL)
			a->_buffer = extended_array;
		else {
			// Fail to extend array size
			a->_buffer = NULL;
		}
	}
	if(a->_buffer)
		a->_buffer[a->used_entry++] = element;
}

void init_buffer(struct bitstream_buffer *a, uint32_t initialSize)
{
	a->_buffer = vmalloc(initialSize * sizeof(uint8_t));
	a->used_entry = 0;
	a->used_bit = 0;
	a->size = initialSize;
}

void free_buffer(struct bitstream_buffer *a)
{
	vfree(a->_buffer);
	a->_buffer = NULL;
	a->used_entry = a->size = 0;
}


void init_read(struct bitstream_buffer *a)
{
	a->read_bit = 0;
}

int get_buffer(struct bitstream_buffer *a, int bits)
{
	int data = 0;
	unsigned int res_bits = a->read_bit & 0x7;
	int rem_bytes;
	unsigned int read_bits;

	if (res_bits > 0) {
		read_bits = MIN(8 - res_bits, (unsigned int)bits);
		data = (a->_buffer[a->read_bit >> 3] >> (8 - res_bits - read_bits)) & ((1 << read_bits) - 1);

		bits -= read_bits;
		a->read_bit += read_bits;
	}

	rem_bytes = bits >> 3;
	for (int i = 0; i < rem_bytes; ++i) {
		data = (data << 8) | a->_buffer[a->read_bit >> 3];
		bits -= 8;
		a->read_bit += 8;
	}

	if (bits > 0) {
		data = (data << bits) | (a->_buffer[a->read_bit >> 3] >> (8 - bits));
		a->read_bit += bits;
	}

	return data;
}

void put_buffer(struct bitstream_buffer *a, uint32_t data, uint32_t data_bits)
{
	uint32_t bytes = a->used_bit >> 3;
	uint32_t res_bits = a->used_bit & 0x7;
	int rem_bytes;
	uint32_t push_bits;

	a->used_bit += data_bits;
	if (res_bits > 0) {
		push_bits = MIN(8 - res_bits, data_bits);
		a->_buffer[bytes] = a->_buffer[bytes] | (
			(((1 << push_bits) - 1) & (data >> (data_bits - push_bits))
				) << (8 - res_bits - push_bits)
			);
		data_bits -= push_bits;
		data = data & ((1 << data_bits) - 1);
	}
	rem_bytes = data_bits >> 3;
	for (int i = 0; i < rem_bytes; ++i) {
		insert_buffer(a, (data >> (data_bits - 8)));
		data_bits -= 8;
	}

	if (data_bits > 0)
		insert_buffer(a, (data & ((1 << data_bits) - 1)) << (8 - data_bits));
}

unsigned char _reverse(unsigned char n)
{
	unsigned char tmp = n & 0xf;
	unsigned char tmp1 = n >> 4;

	// Reverse the top and bottom nibble then swap them.
	return (lookup[tmp] << 4) | lookup[tmp1];
}

void mtk_oddmr_scp_status(bool enable)
{
	if(enable)
		atomic_set(&g_oddmr_priv->dbi_data.enter_scp, 1);
}
EXPORT_SYMBOL(mtk_oddmr_scp_status);

static int mtk_oddmr_remap_update(struct mtk_ddp_comp *comp)
{
	int ret = 0;

	ODDMRAPI_LOG("+\n");

	ret = mtk_crtc_user_cmd(&comp->mtk_crtc->base, comp,
					ODDMR_CMD_ODDMR_REMAP_CHG, NULL);
	return ret;
}

void mtk_oddmr_dmr_read_after_eof(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	uint32_t value = 0, mask = 0;

	cmdq_pkt_mem_move(handle, NULL, comp->regs_pa + 0x28,
		mtk_get_gce_backup_slot_pa(comp->mtk_crtc, DISP_SLOT_DMR_TEST_PRE_EOF_0X28),
		CMDQ_THR_SPR_IDX3);
	cmdq_pkt_mem_move(handle, NULL, comp->regs_pa + 0x9c,
		mtk_get_gce_backup_slot_pa(comp->mtk_crtc, DISP_SLOT_DMR_TEST_PRE_EOF_0X9C),
		CMDQ_THR_SPR_IDX3);
	cmdq_pkt_mem_move(handle, NULL, comp->regs_pa + 0xd34,
		mtk_get_gce_backup_slot_pa(comp->mtk_crtc, DISP_SLOT_DMR_TEST_PRE_EOF_0XD34),
		CMDQ_THR_SPR_IDX3);
	cmdq_pkt_mem_move(handle, NULL, comp->regs_pa + 0xdc4,
		mtk_get_gce_backup_slot_pa(comp->mtk_crtc, DISP_SLOT_DMR_TEST_PRE_EOF_0XDC4),
		CMDQ_THR_SPR_IDX3);
}

static void mtk_oddmr_config_trigger(struct mtk_ddp_comp *comp,
				   struct cmdq_pkt *handle,
				   enum mtk_ddp_comp_trigger_flag flag)
{
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	struct mtk_drm_private *priv = NULL;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	bool dmr_support, dbi_support, od_support;

	if (!mtk_crtc) {
		PCPR_ERR("%s oddmr comp not configure CRTC yet\n", __func__);
		return;
	}
	if (!mtk_crtc->base.dev)
		return;
	priv = mtk_crtc->base.dev->dev_private;
	dmr_support = oddmr_data->primary_data->dmr_support;
	dbi_support = oddmr_data->primary_data->dbi_support;
	od_support = oddmr_data->primary_data->od_support;
	ODDMRFLOW_LOG("%d\n", flag);
	switch (flag) {
	case MTK_TRIG_FLAG_TRIGGER:
	{
		if (priv && (priv->data->mmsys_id == MMSYS_MT6991)) {
			if(dbi_support)
				mtk_oddmr_dbi_ddren_en(comp, handle, 1);
			if(dmr_support)
				mtk_oddmr_dmr_ddren_en(comp, handle, 1);
			if (od_support)
				mtk_oddmr_od_ddren_en(comp, handle, 1);
		}
	}
		break;
	case MTK_TRIG_FLAG_EOF:
	{
		if (priv && (priv->data->mmsys_id == MMSYS_MT6991)) {
			if (dbi_support)
				mtk_oddmr_dbi_ddren_en(comp, handle, 0);
			if(dmr_support)
				mtk_oddmr_dmr_ddren_en(comp, handle, 0);
			if (od_support)
				mtk_oddmr_od_ddren_en(comp, handle, 0);
		}

		if (priv && (priv->data->mmsys_id == MMSYS_MT6995)) {
			if(dmr_support)
				mtk_oddmr_dmr_read_after_eof(comp, handle);
			mtk_oddmr_write(comp, 0xffff, DISP_ODDMR_IRQ_CRT_4, handle);
		}
		if (od_support && oddmr_data->data->od_tc_support)
			mtk_oddmr_od_read_after_eof(comp, handle);

		if(oddmr_data->data->dbi_version >= MTK_DBI_V3)
			mtk_oddmr_dbi_read_ir_drop(comp, handle);

		if(od_support && oddmr_data->data->od_version == MTK_OD_V3)
			mtk_oddmr_od_sw_reset(comp, handle);

		if (priv && (!mtk_drm_helper_get_opt(priv->helper_opt,
				MTK_DRM_OPT_ODDMR_OD_AEE)))
			break;
		mtk_oddmr_odr_get_status(comp, handle);
	}
		break;
	default:
		break;
	}
}

void disp_oddmr_atomic_cb(struct mtk_cmdq_cb_data *cb_data)
{
	int i;
	struct drm_crtc_state *crtc_state;
	struct drm_atomic_state *atomic_state;
	struct drm_crtc *crtc;
	struct mtk_drm_crtc *mtk_crtc;
	struct mtk_ddp_comp *comp;
	struct mtk_disp_oddmr *oddmr_data;

	ODDMRFLOW_LOG("+ dmr_en_req:%d\n", cb_data->dmr_en_req);
	if (cb_data->dmr_en_req == AC_REQUEST_INVALID)
		return;
	if (cb_data->is_retrig) {
		crtc = cb_data->crtc;
		mtk_crtc = to_mtk_crtc(crtc);
	} else {
		crtc_state = cb_data->state;
		atomic_state = crtc_state->state;
		crtc = crtc_state->crtc;
		mtk_crtc = to_mtk_crtc(crtc);
	}

	if (unlikely(!mtk_crtc)) {
		PCPR_ERR("%s:%d invalid pointer mtk_crtc\n",
			__func__, __LINE__);
		return;
	}

	comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ODDMR, 0);
	if (!comp)
		return;

	oddmr_data = comp_to_oddmr(comp);
	if (oddmr_data->primary_data->dmr_support) {
		if (cb_data->dmr_en_req == DMR_AC_REQUEST) {
			atomic_set(&oddmr_data->dmr_data.dmr_cfg_done, 1);
			wake_up_all(&oddmr_data->primary_data->dmr_enable_wq);
			cb_data->dmr_en_req = AC_REQUEST_INVALID;
		}
	}
	CRTC_MMP_MARK(0, oddmr_ac_request, oddmr_data->dmr_enable, (unsigned long)cb_data->cmdq_handle);
	ODDMRFLOW_LOG("-\n");
}

static int mtk_oddmr_remap_enable(struct mtk_ddp_comp *comp, bool en)
{
	int ret = 0, enable = en;

	ODDMRAPI_LOG("%d\n", enable);

	if (en)
		ret = mtk_crtc_user_cmd(&comp->mtk_crtc->base, comp,
			ODDMR_CMD_ODDMR_REMAP_EN, NULL);
	else
		ret = mtk_crtc_user_cmd(&comp->mtk_crtc->base, comp,
			ODDMR_CMD_ODDMR_REMAP_OFF, NULL);

	drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, comp->mtk_crtc->base.dev);

	return ret;
}

static int mtk_oddmr_pq_ioctl_transact(struct mtk_ddp_comp *comp,
	unsigned int cmd, void *params, unsigned int size)
{
	int ret = -1;
	struct bitstream_buffer *stream_buffer;
	struct drm_mtk_dbi_caps *caps;
	void *ptr;
	unsigned int *cur_max_time;
	unsigned int *target_code;
	unsigned int *gain_ratio;
	struct mtk_drm_private *priv = NULL;
	unsigned int temp;
	unsigned int cur_dbv;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	unsigned int reg_tuning_en = 0;

	switch (cmd) {
	case PQ_ODDMR_DMR_INIT:
		ret = mtk_oddmr_dmr_init(comp, params);
		DDPMSG("%s, PQ_DMR_INIT ret:%d\n", __func__, ret);
		break;
	case PQ_ODDMR_BIGDMR_INIT:
		DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		ret = mtk_oddmr_bigdmr_init(comp, params);
		DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		DDPMSG("%s, PQ_ODDMR_BIGDMR_INIT ret:%d\n", __func__, ret);
		break;
	case PQ_ODDMR_DMR_ENABLE:
		ret = mtk_oddmr_dmr_enable(comp, true);
		DDPMSG("%s, PQ_DMR_ENABLE ret:%d\n", __func__, ret);
		break;
	case PQ_ODDMR_DMR_DISABLE:
		ret = mtk_oddmr_dmr_enable(comp, false);
		DDPMSG("%s, PQ_DMR_DISABLE ret:%d\n", __func__, ret);
		break;
	case PQ_ODDMR_DMR_BINSET_INIT:
		ret = mtk_oddmr_dmr_binset_init(comp, params);
		DDPMSG("%s, PQ_DMR_BINSET_INIT ret:%d\n", __func__, ret);
		break;
	case PQ_ODDMR_DMR_BINSET_CHG:
	{
		DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		mtk_oddmr_binset_chg(comp, *(unsigned int *)params, NULL);
		DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		if (oddmr_data->dmr_enable) {
			drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, comp->mtk_crtc->base.dev);
			ret = wait_event_interruptible_timeout(oddmr_data->primary_data->dmr_switch_wq,
				atomic_read(&oddmr_data->dmr_data.dmr_timing_state) == 0,
				msecs_to_jiffies(200));
			if (ret <= 0) {
				PCPR_ERR("repaint timeout\n");
				return -1;
			}
		}
		ret = 0;
		DDPMSG("%s, PQ_DMR_BINSET_CHG ret:%d\n", __func__, ret);
	}
		break;
	case PQ_ODDMR_DMR_CUS_BINSET_INIT:
		DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		ret = mtk_oddmr_dmr_cus_binset_init(comp, params);
		DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		DDPMSG("%s, PQ_ODDMR_DMR_CUS_BINSET_INIT ret:%d\n", __func__, ret);
		break;
	case PQ_ODDMR_DMR_CUS_SETTING_INIT:
		DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		ret = mtk_oddmr_dmr_cus_setting_init(comp, params);
		DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		DDPMSG("%s, PQ_ODDMR_DMR_CUS_SETTING_INIT ret:%d\n", __func__, ret);
		break;
	case PQ_ODDMR_DMR_CUS_OWN_DATA_INIT:
		ret = mtk_oddmr_dmr_cus_own_data_init(comp, params);
		DDPMSG("%s, PQ_ODDMR_DMR_CUS_OWN_DATA_INIT ret:%d\n", __func__, ret);
		break;
	case PQ_ODDMR_DMR_REG_TUNING_ENABLE:
		ret = 0;
		reg_tuning_en = *(unsigned int *)params;
		DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		atomic_set(&oddmr_data->reg_tuning_en, reg_tuning_en);
		atomic_set(&oddmr_data->dmr_data.reg_tuning_chg, 1);
		DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		if (oddmr_data->dmr_enable)
			drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, comp->mtk_crtc->base.dev);
		DDPMSG("%s, PQ_ODDMR_DMR_REG_TUNING_ENABLE\n", __func__);
		break;
	case PQ_ODDMR_DMR_REG_TUNING_INIT:
		DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		ret = mtk_oddmr_reg_tuning_init(comp, params);
		DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		if (ret == 0)
			drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, comp->mtk_crtc->base.dev);
		DDPMSG("%s, PQ_ODDMR_DMR_REG_TUNING_INIT ret:%d\n", __func__, ret);
		break;
	case PQ_ODDMR_DBI_LOAD_PARAM:
		ret = mtk_oddmr_dbi_init(comp, params);
		DDPMSG("%s, PQ_DBI_LOAD_PARAM\n", __func__);
		break;
	case PQ_ODDMR_DBI_LOAD_TB:
	{
		ret = 0;
		if (oddmr_data->primary_data->dbi_state < ODDMR_INIT_DONE) {
			ODDMRFLOW_LOG("can not load table, state %d\n", oddmr_data->primary_data->dbi_state);
			return -EFAULT;
		}
		if(oddmr_data->data->dbi_version == MTK_DBI_V3) {
			kernel_dbi_table_update_V3(comp, (struct mtk_dbi_alg_comp_hw_param *)params);
			DDPMSG("%s, PQ_DBI_LOAD_TB\n", __func__);
			break;
		}

		stream_buffer = params;
		size = stream_buffer->size;
		ptr = vmalloc(size);
		if (!ptr) {
			DDPMSG("%s:%d, param buffer alloc fail\n",
				__func__, __LINE__);
			return -1;
		}
		if (copy_from_user(ptr,
			stream_buffer->_buffer, size)) {
			DDPMSG("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			if (ptr)
				vfree(ptr);
			return -1;
		}
		stream_buffer->_buffer = ptr;

		if (oddmr_data->data->dbi_version == MTK_DBI_V2)
			kernel_dbi_table_update_V2(comp, stream_buffer);
		else
			kernel_dbi_table_update(comp, stream_buffer);
		if (ptr)
			vfree(ptr);
		if (!oddmr_data->dbi_data.hw_init) {
			struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;

			DDP_MUTEX_LOCK_CONDITION(&mtk_crtc->lock, __func__, __LINE__, false);
			if (!(mtk_crtc->enabled)) {
				DDPINFO("%s:%d, slepted\n", __func__, __LINE__);
				DDP_MUTEX_UNLOCK_CONDITION(&mtk_crtc->lock, __func__, __LINE__, false);
				return 1;
			}
			mtk_drm_idlemgr_kick(__func__, &mtk_crtc->base, 0);
			mtk_vidle_user_power_keep(DISP_VIDLE_USER_CRTC);
			mtk_oddmr_dbi_config(comp, NULL);
			mtk_vidle_user_power_release(DISP_VIDLE_USER_CRTC);
			DDP_MUTEX_UNLOCK_CONDITION(&mtk_crtc->lock, __func__, __LINE__, false);
		}
		DDPMSG("%s, PQ_DBI_LOAD_TB\n", __func__);
	}
		break;
	case PQ_ODDMR_DBI_ENABLE:
		ret = 0;
		mtk_oddmr_dbi_enable(comp, true);
		DDPMSG("%s, PQ_DBI_ENABLE\n", __func__);
		break;
	case PQ_ODDMR_DBI_DISABLE:
		ret = 0;
		mtk_oddmr_dbi_enable(comp, false);
		DDPMSG("%s, PQ_DBI_DISABLE\n", __func__);
		break;
	case PQ_ODDMR_DBI_REMAP_TARGET:
		ret = 0;
		mutex_lock(&oddmr_data->primary_data->dbi_data_lock);
		target_code = params;
		oddmr_data->primary_data->dbi_cfg_info.fps_dbv_node.remap_gain_target_code = *target_code;
		mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
		oddmr_data->dbi_data.remap_target_manual = 1;
		DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		oddmr_data->remap_data.remap_update = 1;
		mtk_oddmr_dbi_change_remap_gain(comp,
			NULL, oddmr_data->dbi_data.cur_max_time, USER_UPDATE);
		DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		DDPMSG("%s, PQ_DBI_REMAP_TARGET remap_gain_target_code:%d\n",
			__func__, oddmr_data->primary_data->dbi_cfg_info.fps_dbv_node.remap_gain_target_code);
		break;
	case PQ_ODDMR_DBI_REMAP_CHG:
		ret = 0;
		mutex_lock(&oddmr_data->primary_data->dbi_data_lock);
		cur_max_time = params;
		oddmr_data->dbi_data.cur_max_time = *cur_max_time;
		atomic_set(&oddmr_data->dbi_data.max_time_set_done, 1);
		mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
		/* oddmr remap gain update*/
		DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		oddmr_data->remap_data.remap_update = 1;
		mtk_oddmr_dbi_change_remap_gain(comp,
			NULL, oddmr_data->dbi_data.cur_max_time, USER_UPDATE);
		DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		DDPMSG("%s, PQ_DBI_REMAP cur_max_time:%d\n", __func__, oddmr_data->dbi_data.cur_max_time);
		drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, comp->mtk_crtc->base.dev);
		break;
	case PQ_ODDMR_DBI_REMAP_ENABLE:
		ret = 0;
		DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		oddmr_data->remap_data.remap_update = 1;
		atomic_set(&oddmr_data->dbi_data.remap_enable, 1);
		mtk_oddmr_dbi_change_remap_gain(comp,
			NULL, oddmr_data->dbi_data.cur_max_time, USER_REGISTER);
		DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, comp->mtk_crtc->base.dev);
		break;
	case PQ_ODDMR_DBI_REMAP_DISABLE:
		ret = 0;
		DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		oddmr_data->remap_data.remap_update = 1;
		atomic_set(&oddmr_data->dbi_data.remap_enable, 0);
		mtk_oddmr_dbi_change_remap_gain(comp,
			NULL, oddmr_data->dbi_data.cur_max_time, USER_UNREGISTER);
		DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, comp->mtk_crtc->base.dev);
		break;
	case PQ_ODDMR_DBI_GET_HW_ID:
		ret = 0;
		DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		priv = comp->mtk_crtc->base.dev->dev_private;
		*(unsigned int *)params = priv->data->mmsys_id;
		DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		break;
	case PQ_ODDMR_DBI_GET_WIDTH:
		ret = 0;
		DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		*(unsigned int *)params = mtk_crtc_get_width_by_comp(__func__,
			&comp->mtk_crtc->base, comp, false);
		DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		break;
	case PQ_ODDMR_DBI_GET_HEIGHT:
		ret = 0;
		DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		*(unsigned int *)params = mtk_crtc_get_height_by_comp(__func__,
			&comp->mtk_crtc->base, comp, false);
		DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		break;
	case PQ_ODDMR_DBI_GET_DBV:
		ret = 0;
		mutex_lock(&oddmr_data->primary_data->timing_lock);
		*(unsigned int *)params = oddmr_data->primary_data->current_timing.bl_level;
		mutex_unlock(&oddmr_data->primary_data->timing_lock);
		break;
	case PQ_ODDMR_DBI_GET_FPS:
		ret = 0;
		mutex_lock(&oddmr_data->primary_data->timing_lock);
		*(unsigned int *)params = oddmr_data->primary_data->current_timing.vrefresh;
		mutex_unlock(&oddmr_data->primary_data->timing_lock);
		break;
	case PQ_ODDMR_DBI_GET_SCP:
		ret = 0;
		temp = atomic_read(&oddmr_data->dbi_data.enter_scp);
		*(unsigned int *)params = temp;
		if(temp)
			atomic_set(&oddmr_data->dbi_data.enter_scp, 0);
		break;
	case PQ_ODDMR_DBI_GET_SCP_LIFECYCLE:
		ret = mtk_oddmr_dbi_get_scp_lifecycle(comp, params);
		DDPMSG("%s, PQ_ODDMR_DBI_GET_SCP_LIFECYCLE\n", __func__);
		return ret;
		break;
	case PQ_ODDMR_DBI_SET_GAIN_RATIO:
		ret = 0;
		gain_ratio = params;
		atomic_set(&oddmr_data->dbi_data.gain_ratio, *gain_ratio);
		break;
	case PQ_ODDMR_DBI_LOAD_SCP_PARAM:
		ret = 0;
		DDPMSG("%s, PQ_DBI_LOAD_SCP_PARAM\n", __func__);
		if(!oddmr_data->dbi_data.load_scp_param){
			ptr = vmalloc(size);
			if (!ptr) {
				DDPMSG("%s:%d, param buffer alloc fail\n", __func__, __LINE__);
				return -1;
			}
			memcpy(ptr, params, size);
			oddmr_data->dbi_data.scp_param_size = size;
			oddmr_data->dbi_data.scp_param = ptr;
			oddmr_data->dbi_data.load_scp_param =1;
			DDPMSG("PQ_DBI_LOAD_SCP_PARAM %d size\n", size);
		} else {
			DDPMSG("%s scp dbi already inited, state %d\n", __func__, oddmr_data->primary_data->dmr_state);
			return 0;
		}
		break;
	case PQ_ODDMR_OD_INIT:
	case PQ_ODDMR_OD_ENABLE:
	case PQ_ODDMR_OD_DISABLE:
	case PQ_ODDMR_OD_DEINIT:
	case PQ_ODDMR_OD_READ_SW_REG:
	case PQ_ODDMR_OD_WRITE_SW_REG:
	case PQ_ODDMR_OD_APPLY_TUNING_BUFFER:
	case PQ_ODDMR_OD_SET_TUNING_FIELDS:
	case PQ_ODDMR_OD_GET_TUNING_FIELDS:
	case PQ_ODDMR_OD_USER_GAIN:
	case PQ_ODDMR_OD_LOAD_PARAM:
	case PQ_ODDMR_OD_SCALING_MODE_SEL:
	case PQ_ODDMR_OD_2ND_OD_CTRL:
	case PQ_ODDMR_OD_RETRIGGER_CTRL:
	case PQ_ODDMR_OD_REMAP_ENABLE:
	case PQ_ODDMR_OD_REMAP_DISABLE:
		ret = mtk_oddmr_od_pq_ioctl_transact(comp, cmd, params, size);
		break;
	case PQ_ODDMR_DBI_GET_CAPS:
		priv = comp->mtk_crtc->base.dev->dev_private;
		if((priv->sw_ver == A0_CHIP)&& (priv->data->mmsys_id == MMSYS_MT6993))
			oddmr_data->primary_data->dbi_caps.compress_support = 0;
		caps = (struct drm_mtk_dbi_caps *)params;
		memcpy(caps, &oddmr_data->primary_data->dbi_caps,sizeof(struct drm_mtk_dbi_caps));
		ret = 0;
		break;
	case PQ_ODDMR_CUST_REMAP_GAIN_UPDATE:
	{
		struct mtk_oddmr_remap_user_info cust_remap_info;

		ret = 0;
		cust_remap_info.reduce_offset = 0;
		cust_remap_info.remap_gain = *(unsigned int *)params;
		cust_remap_info.user = REMAP_USER_CUST;
		DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		oddmr_data->remap_data.remap_update = 1;
		if (cust_remap_info.remap_gain == 0)
			mtk_oddmr_remap_gain_update(comp, USER_UNREGISTER, cust_remap_info);
		else
			mtk_oddmr_remap_gain_update(comp, USER_REGISTER, cust_remap_info);
		DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		DDPMSG("%s, PQ_ODDMR_CUST_REMAP_GAIN_UPDATE cust_remap_gain:%d\n",
			__func__, cust_remap_info.remap_gain);
		drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, comp->mtk_crtc->base.dev);
	}
		break;
	case PQ_ODDMR_REMAP_GAIN_GRAD_STEP:
	{
		ret = 0;
		DDP_MUTEX_LOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		oddmr_data->remap_data.trs_step = *(unsigned int *)params;
		DDP_MUTEX_UNLOCK_CONDITION(&comp->mtk_crtc->lock, __func__, __LINE__, false);
		DDPMSG("%s, PQ_ODDMR_REMAP_GAIN_GRAD_STEP step:%d\n", __func__, oddmr_data->remap_data.trs_step);
	}
		break;
	default:
		break;
	}
	return ret;
}

static int mtk_oddmr_set_partial_update(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *handle, struct mtk_rect partial_roi, unsigned int enable)
{
	struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_dbi_cfg_info *dbi_cfg_data = &oddmr_data->primary_data->dbi_cfg_info;
	unsigned int scale_factor_v = dbi_cfg_data->basic_info.partial_update_scale_factor_v;
	uint32_t value = 0, mask = 0;
	unsigned int pu_y_ini,pu_height,start_slice_idx,start_slice_offset,end_slice_idx;

	uint32_t dbi_table_size;
	uint32_t dbi_udma_width;
	uint32_t dbi_udma_height,udma_y_st,udma_y_ed, bit_stream_st, bit_stream_ed;
	uint32_t dbi_y_st,dbi_y_ed,dbi_vsize;

	unsigned int full_height = mtk_crtc_get_height_by_comp(__func__,
				&comp->mtk_crtc->base, comp, true);
	unsigned int crop_voffset = 0;
	unsigned int crop_height;
	unsigned int top_overhead_v, bot_overhead_v;
	unsigned int top_comp_overhead_v, bot_comp_overhead_v;

	unsigned int dbi_y_ini, dbi_udma_y_ini;
	unsigned int block_size;
	unsigned int y_idx2_ini, y_remain2_ini;
	unsigned int reg_val;

	unsigned int dmr_y_ini;
	unsigned int dmr_input_height; //pixel base
	bool dmr_support, od_support, dbi_support;

	DDPDBG("%s, %s set partial update, height:%d, enable:%d\n",
		__func__, mtk_dump_comp_str(comp), partial_roi.height, enable);
	dmr_support = oddmr_data->primary_data->dmr_support;
	od_support = oddmr_data->primary_data->od_support;
	dbi_support = oddmr_data->primary_data->dbi_support;

	if (od_support && oddmr_data->data->od_version < MTK_OD_V2)
		mtk_oddmr_bypass(comp, (enable == 1) ? 1 : 0, PQ_FEATURE_KRN_PU, handle);

	/* oddmr crop offset set*/
	oddmr_data->set_partial_update = enable;
	top_overhead_v = (!comp->mtk_crtc->tile_overhead_v.top_overhead_v)
			? 0 : oddmr_data->tile_overhead_v.top_overhead_v;
	bot_overhead_v = (!comp->mtk_crtc->tile_overhead_v.bot_overhead_v)
			? 0 : oddmr_data->tile_overhead_v.bot_overhead_v;
	top_comp_overhead_v = (!top_overhead_v)
			? 0 : oddmr_data->tile_overhead_v.comp_overhead_v;
	bot_comp_overhead_v = (!bot_overhead_v)
			? 0 : oddmr_data->tile_overhead_v.comp_overhead_v;
	oddmr_data->roi_height = partial_roi.height;
	oddmr_data->roi_y = partial_roi.y;
	crop_voffset = top_comp_overhead_v;
	crop_height = oddmr_data->roi_height +
					(top_overhead_v - top_comp_overhead_v) +
					(bot_overhead_v - bot_comp_overhead_v);
	dmr_input_height = partial_roi.height + top_overhead_v + bot_overhead_v;

	DDPDBG("%s, %s total overhead_v T:%d, oddmr overhead_v T:%d\n",
		__func__, mtk_dump_comp_str(comp), top_overhead_v, top_comp_overhead_v);
	DDPDBG("%s, %s total overhead_v T:%d, oddmr overhead_v B:%d, scale_factor_v:%d\n",
		__func__, mtk_dump_comp_str(comp), bot_overhead_v,
		bot_comp_overhead_v, scale_factor_v);

	/* update y ini */
	if (oddmr_data->set_partial_update == MTK_PARTIAL_UPDATE_SISO) {
		dbi_y_ini = partial_roi.y - top_overhead_v;
		dmr_y_ini = partial_roi.y - top_overhead_v;
	} else {
		dbi_y_ini = 0;
		dmr_y_ini = 0;
	}
	/* update udma y ini */
	dbi_udma_y_ini = dbi_y_ini / scale_factor_v;
	/* update idx/remain y ini */
	block_size = (full_height + 3) / 4;
	if (block_size) {
		y_idx2_ini = dbi_y_ini / block_size;
		y_remain2_ini = dbi_y_ini - block_size * y_idx2_ini;
	} else {
		DDPMSG("%s block_size = 0", __func__);
		y_idx2_ini = 0;
		y_remain2_ini = 0;
	}

	/* record dbi partial data */
	oddmr_data->dbi_pu_data.dbi_y_ini = dbi_y_ini;
	oddmr_data->dbi_pu_data.dbi_udma_y_ini = dbi_udma_y_ini;
	oddmr_data->dbi_pu_data.y_idx2_ini = y_idx2_ini;
	oddmr_data->dbi_pu_data.y_remain2_ini = y_remain2_ini;

	/* oddmr reg config */
	if (oddmr_data->set_partial_update == MTK_PARTIAL_UPDATE_SISO) {
		if (priv->data->mmsys_id == MMSYS_MT6989) {
			/* ODDMR on MT6989 not support V crop */
			mtk_oddmr_write(comp, dbi_y_ini,
					DISP_ODDMR_REG_DMR_Y_INI, handle);
			mtk_oddmr_write(comp, (oddmr_data->roi_height +
					top_overhead_v + bot_overhead_v),
					DISP_ODDMR_FMT_CTR_1, handle); // oddmr input height
			mtk_oddmr_write(comp, dbi_udma_y_ini,
					DISP_ODDMR_DMR_UDMA_CTR_7, handle);
			mtk_oddmr_write(comp, y_idx2_ini,
					DISP_ODDMR_REG_Y_IDX2_INI, handle);
			mtk_oddmr_write(comp, y_remain2_ini,
					DISP_ODDMR_REG_Y_REMAIN2_INI, handle);
		}
		if (oddmr_data->data->dbi_version == MTK_DBI_V2 || oddmr_data->data->dbi_version== MTK_DBI_V3 ||
			oddmr_data->data->dmr_version >= MTK_DMR_V1) {
			//ODDMR input size
			mtk_oddmr_write(comp,
				(partial_roi.height + top_overhead_v + bot_overhead_v),
				MT6991_DISP_ODDMR_REG_ODDMR_FRAME_HEIGHT, handle);
			//DBI&DMR input size and pos
			if (oddmr_data->data->dbi_version== MTK_DBI_V3) {
				mtk_oddmr_write(comp, dmr_input_height,
					DISP_ODDMR_REG_DMR_FRAME_HEIGHT, handle);
				mtk_oddmr_write(comp, dmr_y_ini,
					MT6993_DISP_ODDMR_REG_DMR_Y_INI, handle);
			} else {
				mtk_oddmr_write(comp, dmr_input_height,
					MT6991_DISP_ODDMR_REG_DMR_FRAME_HEIGHT, handle);
				mtk_oddmr_write(comp, dmr_y_ini,
					MT6991_DISP_ODDMR_REG_DMR_Y_INI, handle);
			}
			if (dbi_support && oddmr_data->dbi_enable) {
				if(oddmr_data->dbi_data.curr_table_format == DBI_COMP_TABLE_COMPRESSION){
					pu_y_ini = oddmr_data->dbi_pu_data.dbi_y_ini;
					pu_height = oddmr_data->roi_height + top_overhead_v + bot_overhead_v;
					start_slice_idx =
						mtk_oddmr_dbi_find_start_slice(oddmr_data->dbi_data.curr_slice_num,
						oddmr_data->dbi_data.curr_slice_height, pu_y_ini);

					dbi_table_size = oddmr_data->dbi_data.curr_used_entry;
					dbi_udma_width =
						oddmr_data->dbi_data.curr_used_entry >= (1<<24)?(1<<12):(1<<11);
					start_slice_offset = oddmr_data->dbi_data.curr_slice_offset[start_slice_idx];

					mtk_oddmr_write(comp, start_slice_offset/dbi_udma_width,
						MT6991_DISP_ODDMR_REG_DBI_UDMA_Y_INI, handle);
					mtk_oddmr_write(comp, start_slice_offset%dbi_udma_width,
						MT6991_DISP_ODDMR_REG_DBI_UDMA_X_INI, handle);

					end_slice_idx =
						(pu_y_ini + pu_height - 1)/oddmr_data->dbi_data.curr_slice_height;

					dbi_y_st = start_slice_idx*oddmr_data->dbi_data.curr_slice_height;
					dbi_y_ed =
						MIN((end_slice_idx+1)*oddmr_data->dbi_data.curr_slice_height-1,
						full_height-1);
					dbi_vsize = dbi_y_ed - dbi_y_st + 1;

					mtk_oddmr_write(comp, dbi_vsize,
						MT6991_DISP_ODDMR_REG_DBI_VSIZE, handle);
					mtk_oddmr_write(comp, dbi_vsize,
						MT6991_DISP_ODDMR_REG_DBI_SCL_VSIZE, handle);
					if(end_slice_idx >= (oddmr_data->dbi_data.curr_slice_num-1)) {
						bit_stream_st = oddmr_data->dbi_data.curr_slice_offset[start_slice_idx];
						udma_y_st = bit_stream_st/dbi_udma_width;
						bit_stream_ed = dbi_table_size -1;
						udma_y_ed = bit_stream_ed/dbi_udma_width;
						dbi_udma_height = udma_y_ed - udma_y_st + 1;
						dbi_udma_height +=
							((bit_stream_ed % dbi_udma_width) >=
							(dbi_udma_width-16))?(1):(0);
					} else {
						bit_stream_st = oddmr_data->dbi_data.curr_slice_offset[start_slice_idx];
						udma_y_st = bit_stream_st/dbi_udma_width;
						bit_stream_ed =
							oddmr_data->dbi_data.curr_slice_offset[end_slice_idx+1]-1;
						udma_y_ed = bit_stream_ed/dbi_udma_width;
						dbi_udma_height = udma_y_ed - udma_y_st + 1;
						dbi_udma_height +=
							((bit_stream_ed % dbi_udma_width) >=
							(dbi_udma_width-16))?(1):(0);
					}
					mtk_oddmr_write(comp, dbi_udma_height,
						MT6991_DISP_ODDMR_REG_DBI_UDMA_HEIGHT, handle);

					value = 0;mask = 0;
					SET_VAL_MASK(value, mask, 1, MT6991_REG_DBI_V_CROP_EN_R);
					SET_VAL_MASK(value, mask,
						pu_y_ini -start_slice_idx*oddmr_data->dbi_data.curr_slice_height,
						MT6991_REG_DBI_V_ST_R);
					SET_VAL_MASK(value, mask,
						pu_height,
						MT6991_REG_DBI_V_LENGTH_R);
					mtk_oddmr_write(comp, value,
						MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_R, handle);

					value = 0;mask = 0;
					SET_VAL_MASK(value, mask, 1, MT6991_REG_DBI_V_CROP_EN_G);
					SET_VAL_MASK(value, mask,
						pu_y_ini -start_slice_idx*oddmr_data->dbi_data.curr_slice_height,
						MT6991_REG_DBI_V_ST_G);
					SET_VAL_MASK(value, mask,
						pu_height,
						MT6991_REG_DBI_V_LENGTH_G);
					mtk_oddmr_write(comp, value,
						MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_G, handle);

					value = 0;mask = 0;
					SET_VAL_MASK(value, mask, 1, MT6991_REG_DBI_V_CROP_EN_B);
					SET_VAL_MASK(value, mask,
						pu_y_ini -start_slice_idx*oddmr_data->dbi_data.curr_slice_height,
						MT6991_REG_DBI_V_ST_B);
					SET_VAL_MASK(value, mask,
						pu_height,
						MT6991_REG_DBI_V_LENGTH_B);
					mtk_oddmr_write(comp, value,
						MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_B, handle);
				}else {
					mtk_oddmr_write(comp, dbi_udma_y_ini,
						MT6991_DISP_ODDMR_REG_DBI_UDMA_Y_INI, handle);
					//DBI table size as block
					reg_val = (partial_roi.height + top_overhead_v +
					bot_overhead_v + scale_factor_v -1)/ scale_factor_v;
					if ((reg_val < 0x10) && (oddmr_data->data->dbi_version == MTK_DBI_V2)) {
						reg_val = 0x10;
						mtk_oddmr_write(comp, reg_val,
							MT6991_DISP_ODDMR_REG_DBI_VSIZE, handle);
						mtk_oddmr_write(comp,
							reg_val * scale_factor_v,
							MT6991_DISP_ODDMR_REG_DBI_SCL_VSIZE, handle);
						mtk_oddmr_write(comp, reg_val,
							MT6991_DISP_ODDMR_REG_DBI_UDMA_HEIGHT, handle);
						value = 0;
						mask = 0;
						SET_VAL_MASK(value, mask, 1, MT6991_REG_DBI_V_CROP_EN_R);
						SET_VAL_MASK(value, mask, 0, MT6991_REG_DBI_V_ST_R);
						SET_VAL_MASK(value, mask, (partial_roi.height +
								top_overhead_v + bot_overhead_v),
							MT6991_REG_DBI_V_LENGTH_R);
						mtk_oddmr_write(comp, value,
							MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_R, handle);
						value = 0;
						mask = 0;
						SET_VAL_MASK(value, mask, 1, MT6991_REG_DBI_V_CROP_EN_G);
						SET_VAL_MASK(value, mask, 0, MT6991_REG_DBI_V_ST_G);
						SET_VAL_MASK(value, mask, (partial_roi.height +
							top_overhead_v + bot_overhead_v),
							MT6991_REG_DBI_V_LENGTH_G);
						mtk_oddmr_write(comp, value,
							MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_G, handle);
						value = 0;
						mask = 0;
						SET_VAL_MASK(value, mask, 1, MT6991_REG_DBI_V_CROP_EN_B);
						SET_VAL_MASK(value, mask, 0, MT6991_REG_DBI_V_ST_B);
						SET_VAL_MASK(value, mask, (partial_roi.height +
							top_overhead_v + bot_overhead_v),
							MT6991_REG_DBI_V_LENGTH_B);
						mtk_oddmr_write(comp, value,
							MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_B, handle);
					} else {
						mtk_oddmr_write(comp, reg_val,
							MT6991_DISP_ODDMR_REG_DBI_VSIZE, handle);
						//DBI table size as pixel
						mtk_oddmr_write(comp,
							(partial_roi.height + top_overhead_v + bot_overhead_v),
							MT6991_DISP_ODDMR_REG_DBI_SCL_VSIZE, handle);
						reg_val = (partial_roi.height + top_overhead_v + bot_overhead_v
							+ scale_factor_v -1) / scale_factor_v;
						mtk_oddmr_write(comp, reg_val,
							MT6991_DISP_ODDMR_REG_DBI_UDMA_HEIGHT, handle);
						mtk_oddmr_write(comp, 0,
							MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_R, handle);
						mtk_oddmr_write(comp, 0,
							MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_G, handle);
						mtk_oddmr_write(comp, 0,
							MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_B, handle);
					}
				}
			}

			//DBI&DMR output size
			mtk_oddmr_write(comp,
				(partial_roi.height + top_overhead_v + bot_overhead_v),
				MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_VSIZE, handle);
			mtk_oddmr_write(comp,
				(partial_roi.height + top_overhead_v + bot_overhead_v),
				MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_VSIZE, handle);
			if(oddmr_data->data->dbi_version== MTK_DBI_V3){
				mtk_oddmr_write(comp,
					(partial_roi.height + top_overhead_v + bot_overhead_v),
					DISP_ODDMR_OUTP_SUB_IN_VSIZE, handle);
				mtk_oddmr_write(comp,
					(partial_roi.height + top_overhead_v + bot_overhead_v),
					DISP_ODDMR_OUTP_SUB_OUT_VSIZE, handle);
			}
		}
	} else {
		if (priv->data->mmsys_id == MMSYS_MT6989) {
			mtk_oddmr_write(comp, 0,
					DISP_ODDMR_REG_DMR_Y_INI, handle);
			mtk_oddmr_write(comp, full_height,
					DISP_ODDMR_FMT_CTR_1, handle); // oddmr input height
			mtk_oddmr_write(comp, 0,
					DISP_ODDMR_DMR_UDMA_CTR_7, handle);
			mtk_oddmr_write(comp, 0,
					DISP_ODDMR_REG_Y_IDX2_INI, handle);
			mtk_oddmr_write(comp, 0,
					DISP_ODDMR_REG_Y_REMAIN2_INI, handle);
		}
		if (oddmr_data->data->dbi_version == MTK_DBI_V2 || oddmr_data->data->dbi_version== MTK_DBI_V3 ||
			oddmr_data->data->dmr_version >= MTK_DMR_V1) {
			//ODDMR input size
			mtk_oddmr_write(comp, full_height,
				MT6991_DISP_ODDMR_REG_ODDMR_FRAME_HEIGHT, handle);
			//DBI&DMR input size and pos
			if (oddmr_data->data->dbi_version== MTK_DBI_V3) {
				mtk_oddmr_write(comp, full_height,
					DISP_ODDMR_REG_DMR_FRAME_HEIGHT, handle);
				mtk_oddmr_write(comp, 0,
					MT6993_DISP_ODDMR_REG_DMR_Y_INI, handle);
			} else {
				mtk_oddmr_write(comp, full_height,
					MT6991_DISP_ODDMR_REG_DMR_FRAME_HEIGHT, handle);
				mtk_oddmr_write(comp, 0,
					MT6991_DISP_ODDMR_REG_DMR_Y_INI, handle);
			}
			if (dbi_support && oddmr_data->dbi_enable) {
				if(oddmr_data->dbi_data.curr_table_format == DBI_COMP_TABLE_COMPRESSION){

					mtk_oddmr_write(comp,0,
						MT6991_DISP_ODDMR_REG_DBI_UDMA_Y_INI, handle);
					mtk_oddmr_write(comp, 0,
						MT6991_DISP_ODDMR_REG_DBI_UDMA_X_INI, handle);
					dbi_table_size = oddmr_data->dbi_data.curr_used_entry;
					dbi_udma_width =
						oddmr_data->dbi_data.curr_used_entry >= (1<<24)?(1<<12):(1<<11);

					udma_y_st = 0;
					bit_stream_ed = dbi_table_size -1;
					udma_y_ed = bit_stream_ed/dbi_udma_width;
					dbi_udma_height = udma_y_ed - udma_y_st + 1;
					if((bit_stream_ed % dbi_udma_width) >= (dbi_udma_width-16))
						dbi_udma_height += 1;

					mtk_oddmr_write(comp, dbi_udma_height,
						MT6991_DISP_ODDMR_REG_DBI_UDMA_HEIGHT, handle);
					mtk_oddmr_write(comp, full_height,
						MT6991_DISP_ODDMR_REG_DBI_VSIZE, handle);
					mtk_oddmr_write(comp,
						full_height,
						MT6991_DISP_ODDMR_REG_DBI_SCL_VSIZE, handle);
				}else {
					//DBI table size as block
					reg_val = (full_height + scale_factor_v -1) / scale_factor_v;
					mtk_oddmr_write(comp, reg_val,
						MT6991_DISP_ODDMR_REG_DBI_VSIZE, handle);
					//DBI table size as pixel
					mtk_oddmr_write(comp, full_height,
						MT6991_DISP_ODDMR_REG_DBI_SCL_VSIZE, handle);
					//DBI udma size
					mtk_oddmr_write(comp, 0,
						MT6991_DISP_ODDMR_REG_DBI_UDMA_Y_INI, handle);
					reg_val = (full_height + scale_factor_v -1) / scale_factor_v;
					mtk_oddmr_write(comp, reg_val,
						MT6991_DISP_ODDMR_REG_DBI_UDMA_HEIGHT, handle);
				}
			}
			//DBI&DMR output size
			mtk_oddmr_write(comp, full_height,
				MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_VSIZE, handle);
			mtk_oddmr_write(comp, full_height,
				MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_VSIZE, handle);

			if(oddmr_data->data->dbi_version== MTK_DBI_V3){
				mtk_oddmr_write(comp, full_height,
					DISP_ODDMR_OUTP_SUB_IN_VSIZE, handle);
				mtk_oddmr_write(comp, full_height,
					DISP_ODDMR_OUTP_SUB_OUT_VSIZE, handle);
			}

			mtk_oddmr_write(comp, 0,
				MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_R, handle);
			mtk_oddmr_write(comp, 0,
				MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_G, handle);
			mtk_oddmr_write(comp, 0,
				MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_B, handle);
		}
	}
	mtk_dmr_udma_set_partial_update(comp, handle, partial_roi);
	if (oddmr_data->data->dmr_version == MTK_DMR_V2)
		mtk_bigdmr_set_partial_update(comp, handle, partial_roi);
	if (od_support && oddmr_data->data->od_version >= MTK_OD_V2 &&
		((oddmr_data->od_data.od_enable && !comp->mtk_crtc->sec_on) ||
		oddmr_data->od_data.od_sram_reading)) {
		mtk_oddmr_od_set_partial_update(comp, handle, top_overhead_v,
						bot_overhead_v, full_height);
	}
	return 0;
}

static const struct mtk_ddp_comp_funcs mtk_disp_oddmr_funcs = {
	.config = mtk_oddmr_config,
	.start = mtk_oddmr_start,
	.stop = mtk_oddmr_stop,
	.prepare = mtk_oddmr_prepare,
	.unprepare = mtk_oddmr_unprepare,
	.io_cmd = mtk_oddmr_io_cmd,
	.user_cmd = mtk_oddmr_user_cmd,
	.first_cfg = mtk_oddmr_first_cfg,
	.config_trigger = mtk_oddmr_config_trigger,
	.config_overhead = mtk_disp_oddmr_config_overhead,
	.mutex_sof_irq = disp_oddmr_on_start_of_frame,
	.pq_ioctl_transact = mtk_oddmr_pq_ioctl_transact,
	.bypass = mtk_oddmr_bypass,
	.config_overhead_v = mtk_disp_oddmr_config_overhead_v,
	.partial_update = mtk_oddmr_set_partial_update,
};

static int mtk_disp_oddmr_bind(struct device *dev, struct device *master,
		void *data)
{
	struct mtk_disp_oddmr *oddmr_data = dev_get_drvdata(dev);
	struct mtk_ddp_comp *comp = &oddmr_data->ddp_comp;
	struct drm_device *drm_dev = data;
	struct mtk_drm_private *private = drm_dev->dev_private;
	int ret;
	char buf[50];

	pr_notice("%s+\n", __func__);
	ret = mtk_ddp_comp_register(drm_dev, &oddmr_data->ddp_comp);
	if (ret < 0) {
		dev_err(dev, "Failed to register component %s: %d\n",
				dev->of_node->full_name, ret);
		return ret;
	}
	if (!mtk_drm_helper_get_opt(private->helper_opt, MTK_DRM_OPT_MMQOS_SUPPORT)) {
		pr_notice("%s-\n", __func__);
		return 0;
	}
	oddmr_data = comp_to_oddmr(&oddmr_data->ddp_comp);

	mtk_disp_icc_get(dev, comp, &oddmr_data->qos_req_dmrr, "DMRR");
	mtk_disp_icc_get(dev, comp, &oddmr_data->qos_req_dbir, "DBIR");
	mtk_disp_icc_get(dev, comp, &oddmr_data->qos_req_odr, "ODR");
	mtk_disp_icc_get(dev, comp, &oddmr_data->qos_req_odw, "ODW");
	mtk_disp_icc_get(dev, comp, &oddmr_data->qos_req_dmrr_hrt, "DMRR_HRT");
	mtk_disp_icc_get(dev, comp, &oddmr_data->qos_req_dbir_hrt, "DBIR_HRT");
	mtk_disp_icc_get(dev, comp, &oddmr_data->qos_req_odr_hrt, "ODR_HRT");
	mtk_disp_icc_get(dev, comp, &oddmr_data->qos_req_odw_hrt, "ODW_HRT");

	if (oddmr_data->data->dbi_version >= MTK_DBI_V3) {
		mtk_disp_icc_get(dev, comp,
			&oddmr_data->qos_req_dmrr_stash_hrt, "DMRR_STASH");
		mtk_disp_icc_get(dev, comp,
			&oddmr_data->qos_req_dbir_stash_hrt, "DBIR_STASH");
	}

	if (oddmr_data->data->od_version >= MTK_OD_V3) {
		mtk_disp_icc_get(dev, comp,
			&oddmr_data->qos_req_odr_stash_hrt, "ODR_STASH");
		mtk_disp_icc_get(dev, comp,
			&oddmr_data->qos_req_odw_stash_hrt, "ODW_STASH");
	}

	pr_notice("%s-\n", __func__);
	return 0;
}

static void mtk_disp_oddmr_unbind(struct device *dev, struct device *master,
		void *data)
{
	struct mtk_disp_oddmr *oddmr_data = dev_get_drvdata(dev);
	struct drm_device *drm_dev = data;

	pr_notice("%s+\n", __func__);
	mtk_ddp_comp_unregister(drm_dev, &oddmr_data->ddp_comp);
}

static const struct component_ops mtk_disp_oddmr_component_ops = {
	.bind = mtk_disp_oddmr_bind,
	.unbind = mtk_disp_oddmr_unbind,
};

unsigned int check_oddmr_err_event(void)
{
	return !!(oddmr_err_trigger & oddmr_err_trigger_mask);
}

void clear_oddmr_err_event(void)
{
	DDPMSG("%s, do clear underrun event\n", __func__);
	oddmr_err_trigger = 0;
}

#ifdef ODDMR_ENABLE_IRQ
/*
 * Check frame done status at sof.
 * It is a err detection with delay,
 * should be replaced when better ways come along.
 */
static irqreturn_t mtk_oddmr_check_framedone(int irq, void *dev_id)
{
	struct mtk_disp_oddmr *oddmr_data = dev_id;
	struct mtk_oddmr_od_param *od_param;
	struct mtk_ddp_comp *comp;
	unsigned int ret = 0;
	uint32_t status_raw, status, od_enable, oddmr_err = 0;
	bool dump_en_tmp;
	struct mtk_drm_private *priv = NULL;
	int od_opt = 0;

	if (IS_ERR_OR_NULL(oddmr_data))
		return IRQ_NONE;

	comp = &oddmr_data->ddp_comp;
	if (mtk_drm_top_clk_isr_get(comp) == false) {
		DDPIRQ("%s, top clk off\n", __func__);
		return IRQ_NONE;
	}
	od_param = &oddmr_data->primary_data->od_primary.od_param;
	status_raw = mtk_oddmr_read(comp, DISP_ODDMR_IRQ_RAW_STATUS);
	status = mtk_oddmr_read(comp, DISP_ODDMR_IRQ_STATUS);
	mtk_oddmr_write(comp, status, DISP_ODDMR_IRQ_CLEAR, NULL);
	mtk_oddmr_write(comp, 0, DISP_ODDMR_IRQ_CLEAR, NULL);
	priv = comp->mtk_crtc->base.dev->dev_private;
	od_opt = mtk_drm_helper_get_opt(priv->helper_opt,
		MTK_DRM_OPT_ODDMR_OD_AEE);
	CRTC_MMP_MARK(0, oddmr_ctl, status_raw, status);
	DDPIRQ("%s %s irq, val:0x%x,0x%x\n", __func__, mtk_dump_comp_str(comp),
		status_raw, status);
	if (status &
		(DISP_ODDMR_IRQ_FRAME_DONE |
		DISP_ODDMR_IRQ_ODW_DONE |
		DISP_ODDMR_IRQ_I_FRM_DNE |
		DISP_ODDMR_IRQ_O_FRM_DNE)) {
		//only care eof follows sof
		if (oddmr_data->irq_status & DISP_ODDMR_IRQ_SOF)
			oddmr_data->irq_status |= status;
		if (status & DISP_ODDMR_IRQ_O_FRM_DNE) {
			uint32_t odr_h, odr_v, odr_h_exp, odr_v_exp;
			uint32_t scaling_mode, hscaling, vscaling;
			uint32_t comp_width, merge_width, merge_lines;

			odr_h = mtk_oddmr_read(comp, DISP_ODDMR_ODR_H);
			odr_v = mtk_oddmr_read(comp, DISP_ODDMR_ODR_V);
			scaling_mode = oddmr_data->primary_data->od_primary.scaling_mode_cur;
			mtk_oddmr_od_get_scaling(scaling_mode, &hscaling, &vscaling);
			comp_width = oddmr_data->cfg.comp_in_width;
			merge_lines = oddmr_data->od_data.merge_lines;
			merge_width = DIV_ROUND_UP(comp_width * merge_lines, 8) * 8;
			odr_h_exp = merge_width / hscaling;
			odr_v_exp = oddmr_data->cfg.height / vscaling / merge_lines;
			ODDMRLOW_LOG("%s o_frm_done UDMA_R (0x%x 0x%x) exp (0x%x 0x%x)\n",
				mtk_dump_comp_str(comp), odr_h, odr_v, odr_h_exp, odr_v_exp);
			if ((odr_v != odr_v_exp && odr_v != 0)
				|| (odr_h != odr_h_exp && odr_h != 0)) {
				oddmr_err |= ODDMR_OD_UDMA_R_ERR;
				oddmr_err_trigger |= oddmr_err;
#if IS_ENABLED(CONFIG_ARM64)
				PCPR_ERR("%s %s err UDMA_R(0x%x 0x%x) exp(0x%x 0x%x) TS:%08llx\n",
					__func__, mtk_dump_comp_str(comp),
					odr_h, odr_v, odr_h_exp, odr_v_exp,
					arch_timer_read_counter());
#else
				PCPR_ERR("%s %s err UDMA_R(0x%x 0x%x) exp(0x%x 0x%x)\n",
					__func__, mtk_dump_comp_str(comp),
					odr_h, odr_v, odr_h_exp, odr_v_exp);
#endif
			}
		}
		DDPIRQ("%s %s eof status:0x%x,0x%x\n", __func__, mtk_dump_comp_str(comp),
			status, oddmr_data->irq_status);
	}
	if (status & DISP_ODDMR_IRQ_SOF) {
		status = oddmr_data->irq_status | DISP_ODDMR_IRQ_SOF;

		/* reset irq status */
		if (oddmr_data->data->od_version >= MTK_OD_V2)
			od_enable = mtk_oddmr_read(comp, MT6991_DISP_ODDMR_OD_CTRL_EN) & 0x01;
		else
			od_enable = mtk_oddmr_read(comp, DISP_ODDMR_OD_CTRL_EN) & 0x01;
		oddmr_data->irq_status = DISP_ODDMR_IRQ_SOF;
		/* do not care eof status when disable */
		if (!od_enable)
			oddmr_data->irq_status = 0;
		DDPIRQ("%s %s sof status:0x%x,0x%x\n", __func__, mtk_dump_comp_str(comp),
			status, oddmr_data->irq_status);
		if ((status & DISP_ODDMR_IRQ_I_FRM_DNE) &&
			(status & DISP_ODDMR_IRQ_O_FRM_DNE) &&
			!(status & DISP_ODDMR_IRQ_FRAME_DONE) &&
			!(status & DISP_ODDMR_IRQ_ODW_DONE)) {
			if (od_enable) {
				oddmr_err |= ODDMR_OD_UDMA_W_ERR;
				oddmr_err_trigger |= oddmr_err;
#if IS_ENABLED(CONFIG_ARM64)
				PCPR_ERR("%s %s err UDMA_W status 0x%x, TS: 0x%08llx\n", __func__,
					mtk_dump_comp_str(comp), status, arch_timer_read_counter());
#else
				PCPR_ERR("%s %s err UDMA_W status 0x%x\n", __func__,
					mtk_dump_comp_str(comp), status);
#endif
			}
		}
	}
	if (od_opt && oddmr_err) {
#if IS_ENABLED(CONFIG_ARM64)
		DDPAEE("ODDMR err 0x%x. TS: 0x%08llx\n",
			oddmr_err, arch_timer_read_counter());
#else
		DDPAEE("ODDMR err 0x%x\n",
			oddmr_err);
#endif
		dump_en_tmp = g_oddmr_dump_en;
		g_oddmr_dump_en = true;
		mtk_drm_crtc_analysis(&(comp->mtk_crtc->base));
		mtk_drm_crtc_dump(&(comp->mtk_crtc->base));
		g_oddmr_dump_en = dump_en_tmp;
		mtk_smi_dbg_hang_detect("oddmr err");
	}
	ret = IRQ_HANDLED;
	mtk_drm_top_clk_isr_put(comp);

	return ret;
}
#endif

static int mtk_disp_oddmr_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mtk_disp_oddmr *oddmr_data;
	enum mtk_ddp_comp_id comp_id;
	int ret, irq_num, ret_scp;
	struct device_node *smp_node = NULL;
	struct platform_device *spm_pdev = NULL;
	struct resource *res = NULL;
	int count = 0;
	unsigned int i;

	DDPMSG("%s+\n", __func__);
	oddmr_data = devm_kzalloc(dev, sizeof(*oddmr_data), GFP_KERNEL);
	if (!oddmr_data)
		return -ENOMEM;

	oddmr_data->primary_data = kzalloc(sizeof(*oddmr_data->primary_data), GFP_KERNEL);
	if (oddmr_data->primary_data == NULL) {
		ret = -ENOMEM;
		dev_err(dev, "%s failed to alloc primary_data %d\n", __func__, ret);
		goto error_dev_init;
	}

	comp_id = mtk_ddp_comp_get_id(dev->of_node, MTK_DISP_ODDMR);
	if ((int)comp_id < 0) {
		dev_err(dev, "%s failed to identify by alias: %d\n", __func__, comp_id);
		ret = comp_id;
		goto error_primary;
	}

	ret = mtk_ddp_comp_init(dev, dev->of_node, &oddmr_data->ddp_comp, comp_id,
			&mtk_disp_oddmr_funcs);
	if (ret) {
		dev_err(dev, "%s failed to initialize component: %d\n", __func__, ret);
		goto error_primary;
	}
	count = of_property_count_u32_elems(dev->of_node, "mediatek,oddmr-slc");
	if (count <= 0)
		memset(oddmr_data->use_slc, 0, sizeof(oddmr_data->use_slc));
	else
		of_property_read_u32_array(dev->of_node, "mediatek,oddmr-slc", oddmr_data->use_slc, count);

#if defined(DISP_PQ_ODDMR_SLC_ENABLE)
	if (DISP_PQ_ODDMR_SLC_ENABLE & (1 << OD_SLC))
		oddmr_data->use_slc[OD_SLC] = 1;
	if (DISP_PQ_ODDMR_SLC_ENABLE & (1 << DMR_SLC))
		oddmr_data->use_slc[DMR_SLC] = 1;
	if (DISP_PQ_ODDMR_SLC_ENABLE & (1 << DBI_SLC))
		oddmr_data->use_slc[DBI_SLC] = 1;
#endif
	of_property_read_u32(dev->of_node, "mediatek,oddmr-slc-gid", &g_slc_gid);
	DDPMSG("%s oddmr-slc-gid %d\n", __func__, g_slc_gid);

	ret = of_property_read_u32(dev->of_node, "mediatek,larb-oddmr-dmrr", &oddmr_data->larb_dmrr);
	if (ret) {
		dev_err(dev, "%s Failed to initialize oddmr-dmrr: %d\n", __func__, ret);
		oddmr_data->larb_dmrr = -1;
	}
	ret = of_property_read_u32(dev->of_node, "mediatek,larb-oddmr-dbir", &oddmr_data->larb_dbir);
	if (ret) {
		dev_err(dev, "%s failed to initialize oddmr-dbir: %d\n", __func__, ret);
		oddmr_data->larb_dbir = -1;
	}
	ret = of_property_read_u32(dev->of_node, "mediatek,larb-oddmr-odr", &oddmr_data->larb_odr);
	if (ret) {
		dev_err(dev, "%s failed to initialize oddmr-odr: %d\n", __func__, ret);
		oddmr_data->larb_odr = -1;
	}
	ret = of_property_read_u32(dev->of_node, "mediatek,larb-oddmr-odw", &oddmr_data->larb_odw);
	if (ret) {
		dev_err(dev, "%s failed to initialize oddmr-odw: %d\n", __func__, ret);
		oddmr_data->larb_odw = -1;
	}

	oddmr_data->data = of_device_get_match_data(dev);
	platform_set_drvdata(pdev, oddmr_data);
	//TODO: left for scp aod, remove later
	if (comp_id == DDP_COMPONENT_ODDMR0)
		g_oddmr_priv = oddmr_data;

#ifdef ODDMR_ENABLE_IRQ
	irq_num = platform_get_irq(pdev, 0);
	if (irq_num < 0 || !oddmr_data->data->irq_handler)
		dev_err(&pdev->dev, "%s failed to request oddmr irq resource\n", __func__);
	else {
		irq_set_status_flags(irq_num, IRQ_TYPE_LEVEL_HIGH);
		ret = devm_request_irq(
			&pdev->dev, irq_num, oddmr_data->data->irq_handler,
			IRQF_TRIGGER_NONE | IRQF_SHARED, dev_name(&pdev->dev), oddmr_data);
		if (ret) {
			DDPAEE("%s:%d, failed to request irq:%d ret:%d\n",
					__func__, __LINE__,
					irq_num, ret);
			ret = -EPROBE_DEFER;
			goto error_primary;
		}
	}
#endif

	mtk_ddp_comp_pm_enable(&oddmr_data->ddp_comp);

	ret = component_add(dev, &mtk_disp_oddmr_component_ops);
	if (ret) {
		dev_err(dev, "%s failed to add component: %d\n", __func__, ret);
		mtk_ddp_comp_pm_disable(&oddmr_data->ddp_comp);
		goto error_primary;
	}

	if(oddmr_data->data->od_tc_support) {
		oddmr_data->od_tc_clk = of_clk_get(dev->of_node, 1);
		if (IS_ERR(oddmr_data->od_tc_clk)) {
			oddmr_data->od_tc_clk = NULL;
			PCPR_ERR("%s get od_tc_clk failed\n", __func__);
		}
	}
	oddmr_data->od_data.od_sram_read_sel = -1;
	oddmr_data->od_data.od_sram_table_idx[0] = -1;
	oddmr_data->od_data.od_sram_table_idx[1] = -1;
	oddmr_data->primary_data->od_primary.retrig_num = 1;
	oddmr_data->primary_data->od_primary.retrig_fps = 30;
	oddmr_data->primary_data->od_primary.retrig_num_req = 1;

	ret_scp = of_property_read_u32(dev->of_node, "dbi-support-scp-aod", &oddmr_data->dbi_data.support_scp);
	if ((!ret_scp) && oddmr_data->dbi_data.support_scp)
		DDPMSG("%s support scp-aod\n", __func__);
	else {
		DDPMSG("%s do not support scp-aod\n", __func__);
		oddmr_data->dbi_data.support_scp = 0;
	}

	if (oddmr_data->dbi_data.support_scp) {
		smp_node = of_find_compatible_node(NULL, NULL, "mediatek,sleep");
		if (smp_node) {
			spm_pdev = of_find_device_by_node(smp_node);
			of_node_put(smp_node);
			if (!spm_pdev) {
				PCPR_ERR("%s: invalid spm device\n", __func__);
				oddmr_data->dbi_data.support_scp = 0;
			}
			res = platform_get_resource(spm_pdev, IORESOURCE_MEM, 0);
			oddmr_data->dbi_data.spm_base = devm_ioremap(&spm_pdev->dev, res->start, resource_size(res));
			if (unlikely(!oddmr_data->dbi_data.spm_base )) {
				PCPR_ERR("%s: fail to ioremap SPM: 0x%llx\n", __func__, res->start);
				oddmr_data->dbi_data.support_scp = 0;
			}
		} else
			PCPR_ERR("%s: fail to get smp_node\n", __func__);
	}

	atomic_set(&oddmr_data->dbi_data.cur_table_idx, 0);
	atomic_set(&oddmr_data->dbi_data.update_table_idx, 0);
	atomic_set(&oddmr_data->dbi_data.update_table_done, 0);
	oddmr_data->primary_data->dbi_cfg_info.fps_dbv_node.remap_gain_target_code = 255;
	atomic_set(&oddmr_data->dbi_data.enter_scp, 0);
	atomic_set(&oddmr_data->dbi_data.max_time_set_done, 0);
	atomic_set(&oddmr_data->dbi_data.gain_ratio, 100);
	atomic_set(&oddmr_data->dbi_data.remap_enable, 0);
	oddmr_data->primary_data->dbi_caps.compress_support = oddmr_data->data->dbi_compress_support;

	if (of_property_read_u32(dev->of_node, "remap-trs-en", &oddmr_data->remap_data.trs_en)) {
		dev_err(dev, "%s failed to initialize oddmr remap-trs-en\n", __func__);
		oddmr_data->remap_data.trs_en = 0;
	}
	for (i = 0; i < MAX_REMAP_USER_NUM; i++) {
		oddmr_data->remap_data.user_info[i].user = i;
		oddmr_data->remap_data.user_info[i].reduce_offset = 0;
		oddmr_data->remap_data.user_info[i].remap_gain = MAX_REMAP_GAIN;
	}
	oddmr_data->remap_data.cur_remap_gain = MAX_REMAP_GAIN;
	oddmr_data->remap_data.target_remap_gain = MAX_REMAP_GAIN;
	oddmr_data->remap_data.trs_step = SINGLE_REMAP_GAIN;

	if (of_property_read_u32(dev->of_node, "irq-en", &oddmr_data->oddmr_irq_en)) {
		dev_err(dev, "%s failed to initialize oddmr irq-en\n", __func__);
		oddmr_data->oddmr_irq_en = 0;
	}

	DDPMSG("%s id %d, ret %d-\n", __func__, comp_id, ret);
	return ret;
error_primary:
	if (ret)
		kfree(oddmr_data->primary_data);
error_dev_init:
	if (ret)
		devm_kfree(dev, oddmr_data);
	return ret;
}

static void mtk_disp_oddmr_remove(struct platform_device *pdev)
{
	struct mtk_disp_oddmr *oddmr_data = dev_get_drvdata(&pdev->dev);

	component_del(&pdev->dev, &mtk_disp_oddmr_component_ops);
	DDPMSG("%s-\n", __func__);
	mtk_ddp_comp_pm_disable(&oddmr_data->ddp_comp);
}

static const struct mtk_disp_oddmr_data mt6985_oddmr_driver_data = {
	.need_bypass_shadow = true,
	.is_od_support_table_update = false,
	.is_support_rtff = false,
	.is_od_support_hw_skip_first_frame = false,
	.is_od_need_crop_garbage = true,
	.is_od_need_force_clk = true,
	.is_od_support_sec = false,
	.is_od_merge_lines = true,
	.is_od_table_bl_chg = false,
	.is_od_support_mode_chg = false,
	.tile_overhead = 8,
	.dmr_buffer_size = 458,
	.odr_buffer_size = 264,
	.odw_buffer_size = 264,
	.irq_handler = mtk_oddmr_check_framedone,
	.dbi_compress_support = false,
};

static const struct mtk_disp_oddmr_data mt6897_oddmr_driver_data = {
	.need_bypass_shadow = true,
	.is_od_support_table_update = false,
	.is_support_rtff = false,
	.is_od_support_hw_skip_first_frame = false,
	.is_od_need_crop_garbage = false,
	.is_od_need_force_clk = false,
	.is_od_support_sec = false,
	.is_od_merge_lines = true,
	.is_od_table_bl_chg = false,
	.is_od_support_mode_chg = false,
	.tile_overhead = 0,
	.dmr_buffer_size = 458,
	.odr_buffer_size = 264,
	.odw_buffer_size = 264,
	.irq_handler = NULL,
	.dbi_compress_support = false,
};

static const struct mtk_disp_oddmr_data mt6989_oddmr_driver_data = {
	.need_bypass_shadow = true,
	.is_od_support_table_update = false,
	.is_support_rtff = false,
	.is_od_support_hw_skip_first_frame = false,
	.is_od_need_crop_garbage = false,
	.is_od_need_force_clk = false,
	.is_od_support_sec = false,
	.is_od_merge_lines = true,
	.is_od_table_bl_chg = true,
	.is_od_support_mode_chg = false,
	.p_num = 2,
	.tile_overhead = 8,
	.dmr_buffer_size = 458,
	.odr_buffer_size = 960,
	.odw_buffer_size = 960,
	.irq_handler = NULL,
	.dbi_compress_support = false,
};

static const struct mtk_disp_oddmr_data mt6991_oddmr_driver_data = {
	.need_bypass_shadow = true,
	.is_od_support_table_update = false,
	.is_support_rtff = false,
	.is_od_support_hw_skip_first_frame = false,
	.is_od_need_crop_garbage = false,
	.is_od_need_force_clk = false,
	.is_od_support_sec = false,
	.is_od_merge_lines = false,
	.is_od_table_bl_chg = true,
	.is_od_support_mode_chg = false,
	.tile_overhead = 8,
	.dmr_buffer_size = 102,
	.dbir_buffer_size = 72,
	.irq_handler = NULL,
	.dbi_version = MTK_DBI_V2,
	.dmr_version = MTK_DMR_V1,
	.od_version = MTK_OD_V2,
	.s2r_version = MTK_S2R_V2,
	.remap_version = MTK_REMAP_V2,
	.is_dmr_support_stash = true,
	.stash_lead_time = 24,
	.is_dbi_support_stash = true,
	.is_od_support_stash = false,
	.min_stash_port_bw = 17,
	.dbi_compress_support = false,
};

static const struct mtk_disp_oddmr_data mt6993_oddmr_driver_data = {
	.need_bypass_shadow = true,
	.is_od_support_table_update = false,
	.is_support_rtff = false,
	.is_od_support_hw_skip_first_frame = false,
	.is_od_need_crop_garbage = false,
	.is_od_need_force_clk = false,
	.is_od_support_sec = false,
	.is_od_merge_lines = false,
	.is_od_table_bl_chg = true,
	.is_od_support_mode_chg = true,
	.tile_overhead = 8,
	.dmr_buffer_size = 102,
	.dbir_buffer_size = 72,
	.irq_handler = NULL,
	.dbi_version = MTK_DBI_V3,
	.dmr_version = MTK_DMR_V1,
	.od_version = MTK_OD_V3,
	.s2r_version = MTK_S2R_V3,
	.remap_version = MTK_REMAP_V2,
	.is_dmr_support_stash = true,
	.stash_lead_time = 20,
	.is_dbi_support_stash = true,
	.is_od_support_stash = true,
	.min_port_bw = 1025,
	.min_stash_port_bw = 49,
	.slc_read_alloc = 1,
	.slc_period = 1,
	.sodi_config = mt6993_mtk_sodi_config,
	.dbi_compress_support = true,
};

static const struct mtk_disp_oddmr_data mt6995_oddmr_driver_data = {
	.need_bypass_shadow = true,
	.is_od_support_table_update = false,
	.is_support_rtff = false,
	.is_od_support_hw_skip_first_frame = false,
	.is_od_need_crop_garbage = false,
	.is_od_need_force_clk = false,
	.is_od_support_sec = false,
	.is_od_merge_lines = false,
	.is_od_table_bl_chg = true,
	.is_od_support_mode_chg = true,
	.tile_overhead = 8,
	.dmr_buffer_size = 102,
	.dbir_buffer_size = 72,
	.irq_handler = NULL,
	.dbi_version = MTK_DBI_V3,
	.dmr_version = MTK_DMR_V2,
	.od_version = MTK_OD_V4,
	.s2r_version = MTK_S2R_V3,
	.remap_version = MTK_REMAP_V2,
	.is_dmr_support_stash = true,
	.stash_lead_time = 20,
	.is_dbi_support_stash = true,
	.is_od_support_stash = true,
	.min_port_bw = 1025,
	.min_stash_port_bw = 49,
	.slc_read_alloc = 1,
	.slc_period = 1,
	//.sodi_config = mt6995_mtk_sodi_config,
	.dbi_compress_support = true,
	.multi_larbs_support = true,
	.dbi_need_close_ddren = true,
	.od_tc_support = true,
};

static const struct of_device_id mtk_disp_oddmr_driver_dt_match[] = {
	{ .compatible = "mediatek,mt6985-disp-oddmr",
	  .data = &mt6985_oddmr_driver_data},
	{ .compatible = "mediatek,mt6897-disp-oddmr",
	  .data = &mt6897_oddmr_driver_data},
	{ .compatible = "mediatek,mt6989-disp-oddmr",
	  .data = &mt6989_oddmr_driver_data},
	{ .compatible = "mediatek,mt6991-disp-oddmr",
	  .data = &mt6991_oddmr_driver_data},
	{ .compatible = "mediatek,mt6993-disp-oddmr",
	  .data = &mt6993_oddmr_driver_data},
	{ .compatible = "mediatek,mt6995-disp-oddmr",
	  .data = &mt6995_oddmr_driver_data},
	{},
};

MODULE_DEVICE_TABLE(of, mtk_disp_oddmr_driver_dt_match);

struct platform_driver mtk_disp_oddmr_driver = {
	.probe = mtk_disp_oddmr_probe,
	.remove = mtk_disp_oddmr_remove,
	.driver = {
		.name = "mediatek-disp-oddmr",
		.owner = THIS_MODULE,
		.of_match_table = mtk_disp_oddmr_driver_dt_match,
	},
};
