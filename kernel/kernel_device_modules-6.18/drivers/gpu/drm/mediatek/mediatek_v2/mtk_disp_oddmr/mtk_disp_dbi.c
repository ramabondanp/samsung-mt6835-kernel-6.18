// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#define THIS_FILE_PHASE_OUT_MTKFB
#define __INCLUDE_MTK_LOG_H_FROM_C_FILE__
#include "../mtk_log.h"
#undef __INCLUDE_MTK_LOG_H_FROM_C_FILE__

#include <linux/vmalloc.h>
#include <linux/soc/mediatek/mtk-cmdq-ext.h>
#include "../mtk_drm_crtc.h"
#include "../mtk_drm_drv.h"
#include "../mtk_drm_ddp_comp.h"
#include "../mtk_dump.h"
#include "../mtk_drm_mmp.h"
#include "../mtk_drm_gem.h"
#include "scp.h"
#include <linux/iommu.h>
#include <mtk-smmu-v3.h>
#include "mtk_disp_dbi.h"
#include "mtk_disp_dbi_count.h"
#include "mtk_disp_oddmr.h"

/* DBI 1.0 */
#define DISP_ODDMR_TOP_DMR_BYASS 0x01C4
#define DISP_ODDMR_REG_SMI_BASE 0x000
#define DISP_ODDMR_REG_DMR_PREULTRA_RE_IN_THR_0  (0x00A0 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_REG_DMR_PREULTRA_RE_IN_THR_1  (0x00A4 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_REG_DMR_PREULTRA_RE_OUT_THR_0  (0x00A8 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_REG_DMR_PREULTRA_RE_OUT_THR_1  (0x00AC + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_REG_DMR_ULTRA_RE_IN_THR_0  (0x00B0 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_REG_DMR_ULTRA_RE_IN_THR_1  (0x00B4 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_REG_DMR_ULTRA_RE_OUT_THR_0  (0x00B8 + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_REG_DMR_ULTRA_RE_OUT_THR_1  (0x00BC + DISP_ODDMR_REG_SMI_BASE)//15 0
#define DISP_ODDMR_SMI_SB_FLG_DMR_8 (0x005c + DISP_ODDMR_REG_SMI_BASE)
	#define REG_DMR_RE_ULTRA_MODE REG_FLD_MSB_LSB(11, 8)
#define DISP_ODDMR_REG_DMR_DBI_EN (0x210)//bit 0
#define DISP_ODDMR_DMR_UDMA_ENABLE 0x01E4
#define DISP_ODDMR_REG_DMR_CLK_EN 0x0f00
#define DISP_ODDMR_DMR_UDMA_CTR_4 0x00D0
	#define REG_DMR_BASE_ADDR_L REG_FLD_MSB_LSB(15, 0)
#define DISP_ODDMR_DMR_UDMA_CTR_5 0x00D4
	#define REG_DMR_BASE_ADDR_H REG_FLD_MSB_LSB(15, 0)
#define DISP_ODDMR_REG_DMR_Y_INI			(0xE30)//bit 0-12
#define DISP_ODDMR_FMT_CTR_1 0x0144
#define DISP_ODDMR_DMR_UDMA_CTR_7 0x00DC
#define DISP_ODDMR_REG_Y_IDX2_INI			(0x3D0)//bit 0-12
#define DISP_ODDMR_REG_Y_REMAIN2_INI		(0x3D4)//bit 0-12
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

/* SPR2RGB */
#define DISP_ODDMR_TOP_OD_S2R_BYPASS			0x1C8
	#define REG_OD_SPR2RGB_BYPASS				REG_FLD_MSB_LSB(0, 0)
	#define REG_SPR2RGB_BYPASS					REG_FLD_MSB_LSB(1, 1)
#define DISP_ODDMR_REG_DMR_SPR_MODE				0x154
	#define REG_DMR_SPR_MODE					REG_FLD_MSB_LSB(1, 0)
	#define REG_DMR_DELTA_MODE_EVEN				REG_FLD_MSB_LSB(4, 2)
	#define REG_DMR_DELTA_MODE_ODD				REG_FLD_MSB_LSB(7, 5)

/* DBI 2.0 */
#define MT6991_DISP_ODDMR_TOP_CLK_GATING			0x1E0
// mt6991 SMI SB
#define MT6991_DISP_ODDMR_TOP_CTR_3					0x00C
	#define MT6991_REG_ODDMR_TOP_CLK_GATING_DB_EN	REG_FLD_MSB_LSB(14, 14)
	#define MT6991_REG_ODDMR_TOP_CLK_FORCE_EN		REG_FLD_MSB_LSB(15, 15)
#define MT6991_DISP_ODDMR_SMI_SB_FLG_DBI				0x05C
	#define MT6991_REG_DBI_RE_ULTRA_MODE				REG_FLD_MSB_LSB(11, 8)
#define MT6991_DISP_ODDMR_UDMA_DBI_CTRL21				0xE54
	#define MT6991_REG_DBI_REQ_PREULTRA_RISE_LV			REG_FLD_MSB_LSB(6, 0)
	#define MT6991_REG_DBI_REQ_PREULTRA_FAIL_LV			REG_FLD_MSB_LSB(14, 8)
#define MT6991_DISP_ODDMR_UDMA_DBI_CTRL22				0xE58
	#define MT6991_REG_DBI_REQ_ULTRA_RISE_LV			REG_FLD_MSB_LSB(6, 0)
	#define MT6991_REG_DBI_REQ_ULTRA_FAIL_LV			REG_FLD_MSB_LSB(14, 8)
#define MT6991_DISP_ODDMR_SMI_SB_FLG_ODR_1 (0x0068)
	#define MT6991_REG_DBI_GUSER_CTRL_1		REG_FLD_MSB_LSB(15, 0)
#define MT6991_DISP_ODDMR_REG_DMR_CLK_EN			0x10140
#define MT6991_DISP_ODDMR_TOP_CTR_4					0x01C
	#define MT6991_REG_DMR_SW_RST					REG_FLD_MSB_LSB(1, 1)
#define MT6991_DISP_ODDMR_REG_DMR_EN				0x10144
	#define MT6991_REG_DMR_DBI_EN					REG_FLD_MSB_LSB(1, 1)
	#define MT6991_REG_DMR_DBI_OUT_CUP_EN			REG_FLD_MSB_LSB(2, 2)
#define MT6991_DISP_ODDMR_REG_DMR_UDMA_EN			0x1E4
	#define MT6991_REG_DBI_UDMA_EN					REG_FLD_MSB_LSB(4, 4)
#define MT6991_DISP_ODDMR_TOP_DMR_BYPASS			0x1C4
#define MT6991_DISP_ODDMR_REG_DBI_DDREN_CTRL			0x084
#define MT6991_DISP_ODDMR_UDMA_DBI_CTRL30				0xE6C
	#define MT6991_REG_DBI_REQ_STASH_LEAD_CNT			REG_FLD_MSB_LSB(3, 0)
	#define MT6991_REG_DBI_REQ_STASH_EN					REG_FLD_MSB_LSB(8, 8)
#define MT6991_DISP_ODDMR_UDMA_DBI_CTRL70				0xF00
	#define MT6991_REG_PRTCL_PROT_OFF					REG_FLD_MSB_LSB(7, 7)
#define MT6991_DISP_ODDMR_UDMA_DBI_CTRL88				0xFC0
	#define MT6991_REG_RB_EN							REG_FLD_MSB_LSB(0, 0)
#define MT6991_DISP_ODDMR_REG_DBI_UDMA_BASE_ADDR_0		0x124
#define MT6991_DISP_ODDMR_REG_DBI_UDMA_BASE_ADDR_1		0x128
#define MT6991_DISP_ODDMR_REG_ODDMR_FRAME_HEIGHT		0x09C
#define MT6991_DISP_ODDMR_REG_DBI_UDMA_X_INI			0x12C
#define MT6991_DISP_ODDMR_REG_DBI_UDMA_Y_INI			0x130
#define MT6991_DISP_ODDMR_REG_DBI_VSIZE				0x10704
#define MT6991_DISP_ODDMR_REG_DBI_SCL_VSIZE				0x1070C
#define MT6991_DISP_ODDMR_REG_DBI_UDMA_HEIGHT			0x11C
#define MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_VSIZE		0x0A4
#define MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_VSIZE		0x0AC

#define DISP_ODDMR_OUTP_SUB_IN_HSIZE 0x1E8
#define DISP_ODDMR_OUTP_SUB_IN_VSIZE 0x1EC
#define DISP_ODDMR_OUTP_SUB_OUT_HSIZE 0x1F0
#define DISP_ODDMR_OUTP_SUB_OUT_VSIZE 0x0F4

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
#define MT6991_DISP_ODDMR_REG_DMR_FRAME_WIDTH			0x10100
#define MT6991_DISP_ODDMR_REG_DMR_FRAME_HEIGHT			0x10104
#define MT6991_DISP_ODDMR_REG_DMR_REAL_FRAME_WIDTH		0x10108
#define MT6991_DISP_ODDMR_REG_DMR_Y_INI				0x10834
#define MT6991_DISP_ODDMR_REG_ODDMR_FRAME_WIDTH			0x098
#define MT6991_DISP_ODDMR_REG_DBI_SCL_HSIZE				0x10708
#define MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_HSIZE		0x0A0
/* mt6991 SPR2RGB */
#define MT6991_DISP_ODDMR_REG_DMR_SPR_MODE				0x154
	#define MT6991_REG_DMR_SPR_MODE						REG_FLD_MSB_LSB(1, 0)
	#define MT6991_REG_DMR_DELTA_MODE_EVEN				REG_FLD_MSB_LSB(4, 2)
	#define MT6991_REG_DMR_DELTA_MODE_ODD				REG_FLD_MSB_LSB(7, 5)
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

/* DBI 3.0 */
#define MT6993_DISP_ODDMR_SMI_SB_FLG_DBI			0x5c
	#define MT6993_REG_DBI_RE_ULTRA_MODE			REG_FLD_MSB_LSB(11, 8)
	#define MT6993_REG_DBI_STASH_ULTRA_RE_FRCE		REG_FLD_MSB_LSB(19, 19)
#define MT6993_DISP_ODDMR_TOP_CTR_4					0x10
	#define MT6993_REG_DBI_SW_RST					REG_FLD_MSB_LSB(2, 2)
#define MT6993_DISP_ODDMR_TOP_DBI_BYPASS			0x1cc
#define MT6993_DISP_ODDMR_DDREN_CTRL_DBI					0x74
	#define REG_DBI_DDREN_REQ_DISABLE				REG_FLD_MSB_LSB(0, 0)
	#define REG_DBI_USE_SRT_DDREN_REQ				REG_FLD_MSB_LSB(5, 5)
	#define REG_DBI_STASH_DDREN_REQ_DISABLE			REG_FLD_MSB_LSB(16, 16)
	#define REG_DBI_STASH_USE_SRT_DDREN_REQ			REG_FLD_MSB_LSB(21, 21)
#define MT6993_DISP_ODDMR_REG_DMR_Y_INI				0xB8
#define DISP_ODDMR_REG_DMR_FRAME_HEIGHT				0xC0

#define REG_DBI_IR_DROP_STST_ACC_R (0x10c74)
#define REG_DBI_IR_DROP_STST_ACC_G (0x10c78)
#define REG_DBI_IR_DROP_STST_ACC_B (0x10c7c)
#define REG_DBI_IR_DROP_STST_SQUA_ACC_R_0 (0x10c80)
#define REG_DBI_IR_DROP_STST_SQUA_ACC_R_1 (0x10c84)
#define REG_DBI_IR_DROP_STST_SQUA_ACC_G_0 (0x10c88)
#define REG_DBI_IR_DROP_STST_SQUA_ACC_G_1 (0x10c8c)
#define REG_DBI_IR_DROP_STST_SQUA_ACC_B_0 (0x10c90)
#define REG_DBI_IR_DROP_STST_SQUA_ACC_B_1 (0x10c94)
#define REG_DBI_IR_DROP_STST_CLEAR (0x10c98)
#define REG_DBI_IR_DROP_STST_FORCE_UPDATE (0x10c9c)
#define REG_DBI_IR_DROP_EN (0x10ca4)
#define DISP_ODDMR_TOP_CTR_1 0x0004
#define DISP_ODDMR_TOP_CTR_2 0x0008
#define DISP_ODDMR_TOP_SHADOW_CTRL					0x14
	#define BYPASS_SHADOW							REG_FLD_MSB_LSB(0, 0)
	#define SR2WRK_CG_ON							REG_FLD_MSB_LSB(3, 3)
#define DISP_ODDMR_DMR_SHADOW_CTRL					0x106C8
	#define DMR_BYPASS_SHADOW						REG_FLD_MSB_LSB(0, 0)
	#define DMR_SR2WRK_CG_ON						REG_FLD_MSB_LSB(3, 3)
#define DISP_ODDMR_MURA_SHADOW_CTRL					0x108B8
	#define MURA_BYPASS_SHADOW						REG_FLD_MSB_LSB(0, 0)
	#define MURA_SR2WRK_CG_ON						REG_FLD_MSB_LSB(3, 3)
#define DISP_ODDMR_DBI_SHADOW_CTRL					0x10734
	#define DBI_BYPASS_SHADOW						REG_FLD_MSB_LSB(0, 0)
	#define DBI_SR2WRK_CG_ON						REG_FLD_MSB_LSB(3, 3)
#define DISP_ODDMR_REG_DMR_REAL_FRAME_WIDTH			0xC4
#define DISP_ODDMR_REG_DMR_FRAME_WIDTH				0xBC
#define DISP_ODDMR_TOP_DBI_BYPASS					0x1CC
#define MT6991_DISP_ODDMR_REG_ODDMR_OUTP_EN				0x158
	#define MT6991_REG_ODDMR_OUTP_EN					REG_FLD_MSB_LSB(0, 0)
	#define MT6991_REG_ODDMR_OUTP_RST					REG_FLD_MSB_LSB(1, 1)
	#define MT6991_REG_ODDMR_OUTP_1TNP					REG_FLD_MSB_LSB(3, 2)
	#define MT6991_REG_ODDMR_INP_EN						REG_FLD_MSB_LSB(4, 4)
	#define MT6991_REG_ODDMR_INP_RST					REG_FLD_MSB_LSB(5, 5)
	#define MT6991_REG_ODDMR_INP_1TNP					REG_FLD_MSB_LSB(7, 6)
#define MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_HSIZE		0x0A8
#define DISP_ODDMR_TOP_CLK_GATING 0x01E0
#define MT6991_DISP_ODDMR_SPR_SHADOW_CTRL			0x10934
	#define MT6991_SPR_BYPASS_SHADOW				REG_FLD_MSB_LSB(0, 0)
	#define MT6991_SPR_FORCE_COMMIT					REG_FLD_MSB_LSB(1, 1)
	#define MT6991_SPR_READ_WRK_REG					REG_FLD_MSB_LSB(2, 2)
#define MT6991_DISP_ODDMR_TOP_OD_S2R_BYPASS			0x1C8
	#define MT6991_REG_OD_SPR2RGB_BYPASS			REG_FLD_MSB_LSB(0, 0)
	#define MT6991_REG_SPR2RGB_BYPASS				REG_FLD_MSB_LSB(1, 1)


#define ODDMR_READ_IN_PRE_ULTRA(size)     (size * 2 / 3 + 3135)
#define ODDMR_READ_IN_ULTRA(size)         (size * 1 / 3 + 3135)
#define ODDMR_READ_OUT_PRE_ULTRA(size)    (size * 3 / 4 + 3135)
#define ODDMR_READ_OUT_ULTRA(size)        (size * 2 / 4 + 3135)


/* ultra&preultra in mt6991 */
#define MT6991_ODDMR_PRE_ULTRA_RISE_LV(size)    (size * 1 / 3)
#define MT6991_ODDMR_PRE_ULTRA_FAIL_LV(size)    (size * 1 / 4)
#define MT6991_ODDMR_ULTRA_RISE_LV(size)        (size * 2 / 3)
#define MT6991_ODDMR_ULTRA_FAIL_LV(size)        (size * 2 / 4)

#define MASK_GAIN(mask) \
	({uint64_t _mask = (mask); \
	((_mask^(_mask-1))+1)>>1;})

#define SHIFT_BY_MASK(value , mask) \
	((typeof(value))(value*MASK_GAIN(mask)))


#define OFST_M0_AP 0x69C
#define OFST_M1_SCP  0x6A0
#define KEY_HOLE    BIT(7)

#define share_lifecycle_offset (0x10000)

typedef phys_addr_t (*scp_get_reserve_mem_phys_by_id)(enum scp_reserve_mem_id_t id);
typedef phys_addr_t (*scp_get_reserve_mem_virt_by_id)(enum scp_reserve_mem_id_t id);
typedef phys_addr_t (*scp_get_reserve_mem_size_by_id)(enum scp_reserve_mem_id_t id);

scp_get_reserve_mem_phys_by_id get_mem_phys;
scp_get_reserve_mem_virt_by_id get_mem_virt;
scp_get_reserve_mem_size_by_id get_mem_size;
static void mtk_oddmr_dbi_set_pu(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle);

static void mtk_oddmr_dbi_common_init(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{

	ODDMRAPI_LOG("+\n");
	/* top */
	mtk_oddmr_write(comp, 1, MT6991_DISP_ODDMR_TOP_CLK_GATING, pkg);
}

static void mtk_oddmr_dbi_smi(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	uint32_t value, mask, buf_size;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	/* dbir */
	value = 0;
	mask = 0;
	if (oddmr_data->data->dbi_version == MTK_DBI_V1) {
		SET_VAL_MASK(value, mask, 4, REG_DMR_RE_ULTRA_MODE);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_SMI_SB_FLG_DMR_8, mask, pkg);
		buf_size = oddmr_data->data->dmr_buffer_size;
		value = ODDMR_READ_IN_PRE_ULTRA(buf_size);//read in pre-ultra
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_DMR_PREULTRA_RE_IN_THR_0, 0xFFFF, pkg);
		mtk_oddmr_write_mask(comp, value >> 16,
				DISP_ODDMR_REG_DMR_PREULTRA_RE_IN_THR_1, 0xFFFF, pkg);
		value = ODDMR_READ_IN_ULTRA(buf_size);//read in ultra
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_DMR_ULTRA_RE_IN_THR_0, 0xFFFF, pkg);
		mtk_oddmr_write_mask(comp, value >> 16, DISP_ODDMR_REG_DMR_ULTRA_RE_IN_THR_1, 0xFFFF, pkg);
		value = ODDMR_READ_OUT_PRE_ULTRA(buf_size);//read out pre-ultra
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_DMR_PREULTRA_RE_OUT_THR_0, 0xFFFF, pkg);
		mtk_oddmr_write_mask(comp, value >> 16,
				DISP_ODDMR_REG_DMR_PREULTRA_RE_OUT_THR_1, 0xFFFF, pkg);
		value = ODDMR_READ_OUT_ULTRA(buf_size);//read out ultra
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_DMR_ULTRA_RE_OUT_THR_0, 0xFFFF, pkg);
		mtk_oddmr_write_mask(comp, value >> 16, DISP_ODDMR_REG_DMR_ULTRA_RE_OUT_THR_1, 0xFFFF, pkg);
		return;
	}

	if(oddmr_data->data->dbi_version == MTK_DBI_V3) {
		SET_VAL_MASK(value, mask, 2, MT6993_REG_DBI_RE_ULTRA_MODE);
		SET_VAL_MASK(value, mask, 1, MT6993_REG_DBI_STASH_ULTRA_RE_FRCE);
		mtk_oddmr_write_mask(comp, value, MT6993_DISP_ODDMR_SMI_SB_FLG_DBI, mask, pkg);
	} else {
		SET_VAL_MASK(value, mask, 4, MT6991_REG_DBI_RE_ULTRA_MODE);
		mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_SMI_SB_FLG_DBI, mask, pkg);
	}
	buf_size = oddmr_data->data->dbir_buffer_size;
	value = MT6991_ODDMR_PRE_ULTRA_RISE_LV(buf_size);//pre-ultra rise level
	SET_VAL_MASK(value, mask, value, MT6991_REG_DBI_REQ_PREULTRA_RISE_LV);
	mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_UDMA_DBI_CTRL21,
		mask, pkg);
	value = MT6991_ODDMR_PRE_ULTRA_FAIL_LV(buf_size);//pre-ultra fail level
	SET_VAL_MASK(value, mask, value, MT6991_REG_DBI_REQ_PREULTRA_FAIL_LV);
	mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_UDMA_DBI_CTRL21,
		mask, pkg);
	value = MT6991_ODDMR_ULTRA_RISE_LV(buf_size);//ultra rise level
	SET_VAL_MASK(value, mask, value, MT6991_REG_DBI_REQ_ULTRA_RISE_LV);
	mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_UDMA_DBI_CTRL22,
		mask, pkg);
	value = MT6991_ODDMR_ULTRA_FAIL_LV(buf_size);//ultra fail level
	SET_VAL_MASK(value, mask, value, MT6991_REG_DBI_REQ_ULTRA_FAIL_LV);
	mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_UDMA_DBI_CTRL22,
		mask, pkg);
	value = 0x8000;
	SET_VAL_MASK(value, mask, value, MT6991_REG_DBI_GUSER_CTRL_1);
	mtk_oddmr_write_mask(comp, value, MT6991_DISP_ODDMR_SMI_SB_FLG_ODR_1,
			mask, pkg);
}

//static void mtk_oddmr_dbi_smi_dual(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
//{
//	mtk_oddmr_dbi_smi(comp, pkg);
//	if (comp->mtk_crtc->is_dual_pipe) {
//		struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
//		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

//		mtk_oddmr_dbi_smi(comp1, pkg);
//	}
//}

static int mtk_oddmr_dbi_dbv_lookup(unsigned int dbv, unsigned int *dbv_node_array, unsigned int dbv_node_num,
	unsigned int *dbv_node)
{
	unsigned int dbv_node_tmp;
	int i;

	ODDMRAPI_LOG("+\n");

	if(!dbv_node_array) {
		ODDMRFLOW_LOG("dbv_node_array is NULL\n");
		return -1;
	}

	//dbv mode lookup
	if(dbv_node_num == 0) {
		ODDMRFLOW_LOG("dbi dbv node number is 0\n");
		return -1;
	}

	//dbv mode lookup
	for(i = 0; i < dbv_node_num; i++) {
		if(dbv < dbv_node_array[i])
			break;
	}

	if(i >= dbv_node_num)
		dbv_node_tmp = dbv_node_num -1;
	else
		dbv_node_tmp = (i>0)?(i-1):i;

	*dbv_node = dbv_node_tmp;

	for(i = 0; i < dbv_node_num; i++)
		ODDMRFLOW_MSG("dbi_node_num:%d, dbv_node%d:%d\n",
			dbv_node_num, i, dbv_node_array[i]);

	ODDMRFLOW_MSG("dbi_current_dbv:%d,dbv_node:%d\n",
		dbv, *dbv_node);
	return 0;
}

static int mtk_oddmr_dbi_fps_lookup(unsigned int fps, struct mtk_drm_dbi_cfg_info *cfg_info,
	unsigned int *fps_node)
{
	struct mtk_drm_dbi_fps_dbv_node *fps_dbv_node;
	unsigned int fps_node_tmp;
	int i;

	ODDMRAPI_LOG("+\n");

	if(!cfg_info) {
		ODDMRFLOW_LOG("dmr config info is NULL\n");
		return -1;
	}

	if(!(cfg_info->fps_dbv_node.FPS_node)) {
		ODDMRFLOW_LOG("dmr config info:FPS_node is NULL\n");
		return -1;
	}

	fps_dbv_node = &cfg_info->fps_dbv_node;

	if(fps_dbv_node->FPS_num == 0) {
		ODDMRFLOW_LOG("dmr fps node number is 0\n");
		return -1;
	}

	//dmr fps node lookup
	for(i = 0; i < fps_dbv_node->FPS_num; i++) {
		if(fps < fps_dbv_node->FPS_node[i])
			break;
	}

	if(i >= fps_dbv_node->FPS_num)
		fps_node_tmp = fps_dbv_node->FPS_num -1;
	else
		fps_node_tmp = (i>0)?(i-1):i;

	*fps_node = fps_node_tmp;

	for(i = 0; i < fps_dbv_node->FPS_num; i++)
		ODDMRFLOW_MSG("dbi_node_num:%d, fps_node%d:%d\n",
			fps_dbv_node->FPS_num, i, fps_dbv_node->FPS_node[i]);

	ODDMRFLOW_MSG("dbi_current_fps:%d,fps_node:%d\n",
		fps,*fps_node);

	return 0;
}

static void mtk_oddmr_dbi_vfree(void *ptr_t)
{
	if(ptr_t)
		vfree(ptr_t);
}

static void *mtk_oddmr_dbi_vmalloc(unsigned int size)
{
	void *ptr_t;

	ptr_t = vmalloc(size);
	if (!ptr_t)
		PCPR_ERR("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
	return ptr_t;
}

static void mtk_oddmr_dbi_static_cfg(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *pkg, struct mtk_drm_dbi_static_cfg *static_cfg_data)
{
	uint32_t cnt;
	int i;

	ODDMRAPI_LOG("+\n");
	if (static_cfg_data && static_cfg_data->reg_num &&
		static_cfg_data->reg_offset &&
		static_cfg_data->reg_value &&
		static_cfg_data->reg_mask) {
		cnt = static_cfg_data->reg_num;
		for (i = 0; i < cnt; i++)
			if(static_cfg_data->reg_mask[i])
				mtk_oddmr_write_mask(comp,static_cfg_data->reg_value[i],
					static_cfg_data->reg_offset[i], static_cfg_data->reg_mask[i], pkg);
	} else
		ODDMRFLOW_LOG("dmr static config data error\n");
}

static void mtk_oddmr_dbi_gain_cfg(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *pkg, unsigned int dbv_node, unsigned int fps_node,
		struct mtk_drm_dbi_cfg_info *cfg_info, unsigned int gain_ratio)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	unsigned int cnt;
	int i;
	unsigned int base_idx;
	unsigned int base_idx_fps_add1;
	unsigned int base_idx_dbv_add1;
	unsigned int base_idx_dbv_fps_add1;

	unsigned int dbv_node_add1;
	unsigned int fps_node_add1;
	unsigned int value_interpolate_by_dbv;
	unsigned int value_interpolate_by_dbv1;
	unsigned int value_interpolate_by_fps;
	unsigned int cur_dbv;
	unsigned int cur_fps;

	/* keep track of chg anytime */
	mutex_lock(&oddmr_data->primary_data->timing_lock);
	cur_dbv = oddmr_data->primary_data->current_timing.bl_level;
	cur_fps = oddmr_data->primary_data->current_timing.vrefresh;
	mutex_unlock(&oddmr_data->primary_data->timing_lock);

	ODDMRAPI_LOG("+\n");

	if (cfg_info && cfg_info->fps_dbv_change_cfg.reg_offset && cfg_info->fps_dbv_change_cfg.reg_value) {
		cnt = cfg_info->fps_dbv_change_cfg.reg_num;
		if(dbv_node < (cfg_info->fps_dbv_node.DBV_num - 1))
			dbv_node_add1 = dbv_node + 1;
		else
			dbv_node_add1 = dbv_node;

		if(fps_node < (cfg_info->fps_dbv_node.FPS_num- 1))
			fps_node_add1 = fps_node + 1;
		else
			fps_node_add1 = fps_node;


		base_idx = dbv_node * (cfg_info->fps_dbv_node.FPS_num) * cnt + fps_node * cnt;
		base_idx_fps_add1 = dbv_node * (cfg_info->fps_dbv_node.FPS_num) * cnt + fps_node_add1 * cnt;
		base_idx_dbv_add1 = dbv_node_add1 * (cfg_info->fps_dbv_node.FPS_num) * cnt + fps_node * cnt;
		base_idx_dbv_fps_add1 = dbv_node_add1 * (cfg_info->fps_dbv_node.FPS_num) * cnt + fps_node_add1 * cnt;

		for(i = 0; i < cnt; i++) {
			value_interpolate_by_dbv = mtk_oddmr_linear_interpolation_round(cur_dbv,
				cfg_info->fps_dbv_node.DBV_node[dbv_node],
				cfg_info->fps_dbv_change_cfg.reg_value[base_idx + i],
				cfg_info->fps_dbv_node.DBV_node[dbv_node_add1],
				cfg_info->fps_dbv_change_cfg.reg_value[base_idx_dbv_add1 + i]);
			value_interpolate_by_dbv1 = mtk_oddmr_linear_interpolation_round(cur_dbv,
				cfg_info->fps_dbv_node.DBV_node[dbv_node],
				cfg_info->fps_dbv_change_cfg.reg_value[base_idx_fps_add1 + i],
				cfg_info->fps_dbv_node.DBV_node[dbv_node_add1],
				cfg_info->fps_dbv_change_cfg.reg_value[base_idx_dbv_fps_add1 + i]);
			value_interpolate_by_fps = mtk_oddmr_linear_interpolation_round(cur_fps,
				cfg_info->fps_dbv_node.FPS_node[fps_node],
				value_interpolate_by_dbv,
				cfg_info->fps_dbv_node.FPS_node[fps_node_add1],
				value_interpolate_by_dbv1);

			ODDMRAPI_LOG("gain_ratio : %d\n", gain_ratio);
			value_interpolate_by_fps *= gain_ratio;
			value_interpolate_by_fps /= 100;

			if(oddmr_data->data->dbi_version >= MTK_DBI_V3)
				mtk_oddmr_write_mask(comp,
				SHIFT_BY_MASK(value_interpolate_by_fps,cfg_info->fps_dbv_change_cfg.reg_mask[i]),
				cfg_info->fps_dbv_change_cfg.reg_offset[i],
				~0, pkg);
			else
				mtk_oddmr_write_mask(comp,
					value_interpolate_by_fps,
					cfg_info->fps_dbv_change_cfg.reg_offset[i],
					~0, pkg);
		}
	} else
		ODDMRFLOW_LOG("dbi gain config data error\n");
}

unsigned int mtk_oddmr_dbi_find_start_slice(uint32_t slice_num, uint32_t slice_height, uint32_t start_line)
{
	unsigned int i;

	for(i= 0;i<= slice_num;i++){
		if(i * slice_height > start_line)
			break;
	}
	i--;
	return i;
}

static void mtk_oddmt_print_dbi_table_log(struct mtk_ddp_comp *comp,
	int *value, struct mtk_drm_dbi_cfg_info *cfg_info,
	int i, int j,unsigned int value_interpolate_by_dbv)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	if(oddmr_data->data->dbi_version >= MTK_DBI_V3) {
		if(i/21 == 0)
			ODDMRAPI_LOG("R gray %d : %d\n", value[j],
				SHIFT_BY_MASK(value_interpolate_by_dbv,cfg_info->dbv_change_cfg.reg_mask[i])/4);
		if(i/21 == 1)
			ODDMRAPI_LOG("G gray %d : %d\n", value[j],
				SHIFT_BY_MASK(value_interpolate_by_dbv,cfg_info->dbv_change_cfg.reg_mask[i])/4);
		if(i/21 == 2)
			ODDMRAPI_LOG("B gray %d : %d\n", value[j],
				SHIFT_BY_MASK(value_interpolate_by_dbv,cfg_info->dbv_change_cfg.reg_mask[i])/4);
	} else {
		if(i/21 == 0)
			ODDMRAPI_LOG("R gray %d : %d\n", value[j],
				value_interpolate_by_dbv/4);
		if(i/21 == 1)
			ODDMRAPI_LOG("G gray %d : %d\n", value[j],
				value_interpolate_by_dbv/4);
		if(i/21 == 2)
			ODDMRAPI_LOG("B gray %d : %d\n", value[j],
				value_interpolate_by_dbv/4);
	}
}

static int offset_idx_in_dbv_change_cfg_nomask(unsigned int offset,
	struct mtk_drm_oddmr_dbv_chg_cfg *cfg)
{
	int index = -1, i;

	//ODDMRLOW_LOG("searching %x in regs %u\n", offset, cfg->reg_num);
	for (i = 0; i < cfg->reg_num; i++) {
		if (offset == cfg->reg_offset[i]) {
			index = i;
			break;
		}
	}
	if (index >= 0)
		ODDMRLOW_LOG("%s found %x in [0-%u][%d] = %x\n", __func__,
			offset, cfg->reg_num, index, cfg->reg_offset[index]);
	else
		ODDMRLOW_LOG("%s not found %x [0-%u]\n", __func__, offset, cfg->reg_num);
	return index;
}

static int mtk_oddmr_add_dbv_change_cfg_nomask(uint32_t offset, uint32_t value,
	uint32_t mask, struct mtk_drm_oddmr_dbv_chg_cfg *cfg_nomask)
{
	int index_nomask, idx = -1;

	index_nomask = offset_idx_in_dbv_change_cfg_nomask(offset, cfg_nomask);
	if (index_nomask < 0) {
		idx = cfg_nomask->reg_num;
		cfg_nomask->reg_offset[idx] = offset;
		cfg_nomask->reg_value[idx] = value & mask;
		cfg_nomask->reg_num++;
		ODDMRLOW_LOG("%s add idx %u addr %x value %x -> %x\n", __func__,
			idx, cfg_nomask->reg_offset[idx], value, cfg_nomask->reg_value[idx]);
	} else {
		idx = index_nomask;
		cfg_nomask->reg_value[idx] |= value & mask;
		ODDMRLOW_LOG("%s merge idx %d in [0-%u] addr %x value %x -> %x\n", __func__,
			idx, cfg_nomask->reg_num - 1, cfg_nomask->reg_offset[idx],
			value, cfg_nomask->reg_value[idx]);
	}
	return idx;
}


static void mtk_oddmr_dbi_dbv_table_cfg(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *pkg, unsigned int dbv_node,
		struct mtk_drm_dbi_cfg_info *cfg_info)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	unsigned int cnt;
	int i,j;
	unsigned int base_idx;
	unsigned int base_idx_dbv_add1;

	unsigned int dbv_node_add1;
	unsigned int value_interpolate_by_dbv;

	unsigned int cur_dbv;
	unsigned int cur_fps;
	int index[7] = {3, 4, 6, 8, 12, 18, 20};
	int value[7] = {4, 8, 32, 64, 128, 224, 255};
	uint32_t reg_offset, reg_value, reg_mask;
	struct mtk_drm_oddmr_dbv_chg_cfg *cfg_nomask = &oddmr_data->dbi_data.dbv_change_cfg_nomask;

	/* keep track of chg anytime */
	mutex_lock(&oddmr_data->primary_data->timing_lock);
	cur_dbv = oddmr_data->primary_data->current_timing.bl_level;
	cur_fps = oddmr_data->primary_data->current_timing.vrefresh;
	mutex_unlock(&oddmr_data->primary_data->timing_lock);

	ODDMRAPI_LOG("+\n");

	if (cfg_info && cfg_info->dbv_change_cfg.reg_offset && cfg_info->dbv_change_cfg.reg_value
		&& cfg_nomask->reg_offset && cfg_nomask->reg_value) {
		cnt = cfg_info->dbv_change_cfg.reg_num;
		if(dbv_node < (cfg_info->dbv_node.DBV_num - 1))
			dbv_node_add1 = dbv_node + 1;
		else
			dbv_node_add1 = dbv_node;

		base_idx = dbv_node * cfg_info->dbv_change_cfg.reg_num;
		base_idx_dbv_add1 = dbv_node_add1 * cfg_info->dbv_change_cfg.reg_num;

		ODDMRAPI_LOG("dbv num  %d\n", cfg_info->dbv_node.DBV_num);
		ODDMRAPI_LOG("curdbv : %d\n", cur_dbv);
		cfg_nomask->reg_num = 0;
		for(i = 0; i < cnt; i++) {
			int idx;
			value_interpolate_by_dbv = mtk_oddmr_linear_interpolation_round(cur_dbv,
				cfg_info->dbv_node.DBV_node[dbv_node],
				cfg_info->dbv_change_cfg.reg_value[base_idx + i],
				cfg_info->dbv_node.DBV_node[dbv_node_add1],
				cfg_info->dbv_change_cfg.reg_value[base_idx_dbv_add1 + i]);

			for(j = 0; j < 7; j++) {
				if(i%21 == index[j]) {
					ODDMRAPI_LOG("dbv_node : %d, value:%d\n",
						cfg_info->dbv_node.DBV_node[dbv_node],
						cfg_info->dbv_change_cfg.reg_value[base_idx + i]/4);
					ODDMRAPI_LOG("dbv_node+1 : %d, value:%d\n",
						cfg_info->dbv_node.DBV_node[dbv_node_add1],
						cfg_info->dbv_change_cfg.reg_value[base_idx_dbv_add1 + i]/4);
					mtk_oddmt_print_dbi_table_log(comp, value,
						cfg_info, i, j, value_interpolate_by_dbv);
				}
			}
			reg_offset = cfg_info->dbv_change_cfg.reg_offset[i];
			reg_mask = cfg_info->dbv_change_cfg.reg_mask[i];
			if (oddmr_data->data->dbi_version >= MTK_DBI_V3)
				reg_value = SHIFT_BY_MASK(value_interpolate_by_dbv, reg_mask);
			else
				reg_value = value_interpolate_by_dbv;
			idx = mtk_oddmr_add_dbv_change_cfg_nomask(reg_offset, reg_value, reg_mask, cfg_nomask);
			/*
			if(oddmr_data->data->dbi_version >= MTK_DBI_V3)
				mtk_oddmr_write_mask(comp,
					SHIFT_BY_MASK(value_interpolate_by_dbv,cfg_info->dbv_change_cfg.reg_mask[i]),
					cfg_info->dbv_change_cfg.reg_offset[i],
					cfg_info->dbv_change_cfg.reg_mask[i], pkg);
			else
				mtk_oddmr_write_mask(comp,
					value_interpolate_by_dbv,
					cfg_info->dbv_change_cfg.reg_offset[i],
					cfg_info->dbv_change_cfg.reg_mask[i], pkg);
			*/
		}
		ODDMRFLOW_LOG("reg merge done reg_num %u -> %u\n",
			cfg_info->dbv_change_cfg.reg_num, cfg_nomask->reg_num);
		cnt = cfg_nomask->reg_num;
		for (i = 0; i < cnt; i++) {
			mtk_oddmr_write_mask(comp, cfg_nomask->reg_value[i],
				cfg_nomask->reg_offset[i], ~0, pkg);
		}
	} else
		ODDMRFLOW_LOG("dbi dbv table config data error\n");
}

void mtk_oddmr_dbi_srt_cal(struct mtk_ddp_comp *comp, int en)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	unsigned int table_size = oddmr_data->dbi_data.table_size;
	uint32_t vrefresh;
	uint32_t srt = 0;

	if (en) {
		srt = table_size;
		vrefresh = oddmr_data->primary_data->current_timing.vrefresh;
		//blanking ratio
		srt = DO_COMMON_DIV(srt, 1000);
		srt *= 125;
		srt = DO_COMMON_DIV(srt, 100);
		srt = srt * vrefresh;
		srt = DO_COMMON_DIV(srt, 1000);

		if (srt < oddmr_data->last_cal_srt_dbi)
			oddmr_data->srt_delay_dbi = 0;

		if ((srt < oddmr_data->qos_srt_dbir) && (oddmr_data->srt_delay_dbi < 5)) {
			oddmr_data->srt_delay_dbi++;
		} else {
			oddmr_data->srt_delay_dbi = 0;
			oddmr_data->qos_srt_dbir = srt;
		}
		oddmr_data->last_cal_srt_dbi = srt;
	} else {
		oddmr_data->qos_srt_dbir = 0;
	}
	ODDMRAPI_LOG("cal srt %d/%d\n", oddmr_data->qos_srt_dbir,oddmr_data->last_qos_srt_dbir);
}

void mtk_oddmr_set_dbi_enable(struct mtk_ddp_comp *comp, uint32_t enable,
		struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_ddp_comp *output_comp = NULL;
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	uint32_t reg_val;
	unsigned int dsi_line_time = 0;
	unsigned int stash_lead_time = 12;
	unsigned int stash_lead_cnt = 0;
	uint32_t value = 0, mask = 0;

	ODDMRAPI_LOG("+\n");

	mtk_oddmr_dbi_srt_cal(comp, enable);

	if(oddmr_data->primary_data->dbi_support) {
		mtk_oddmr_dbi_set_pu(comp, handle);
		if (oddmr_data->data->dbi_version == MTK_DBI_V3) {
			if (enable) {
				value = 0;mask = 0;
				SET_VAL_MASK(value, mask, 1, MT6993_REG_DBI_SW_RST);
				mtk_oddmr_write_mask(comp, value,
					MT6993_DISP_ODDMR_TOP_CTR_4, mask, handle);

				value = 0;mask = 0;
				SET_VAL_MASK(value, mask, 0, MT6993_REG_DBI_SW_RST);
				mtk_oddmr_write_mask(comp, value,
					MT6993_DISP_ODDMR_TOP_CTR_4, mask, handle);

				value = 0;mask = 0;
				SET_VAL_MASK(value, mask, 1, MT6991_REG_DMR_DBI_EN);
				SET_VAL_MASK(value, mask, 1, MT6991_REG_DMR_DBI_OUT_CUP_EN);
				mtk_oddmr_write_mask(comp, value,
					MT6991_DISP_ODDMR_REG_DMR_EN, mask, handle);
				value = 0;
				mask = 0;
				SET_VAL_MASK(value, mask, 1, MT6991_REG_DBI_UDMA_EN);
				mtk_oddmr_write_mask(comp, value,
					MT6991_DISP_ODDMR_REG_DMR_UDMA_EN, mask, handle);
				mtk_oddmr_write(comp, 0,
					MT6993_DISP_ODDMR_TOP_DBI_BYPASS, handle);// dbi bypass

				if(oddmr_data->data->dbi_need_close_ddren) {
					value = 0;
					mask = 0;
					SET_VAL_MASK(value, mask, 1, REG_DBI_DDREN_REQ_DISABLE);
					SET_VAL_MASK(value, mask, 0, REG_DBI_USE_SRT_DDREN_REQ);
					SET_VAL_MASK(value, mask, 1, REG_DBI_STASH_DDREN_REQ_DISABLE);
					SET_VAL_MASK(value, mask, 0, REG_DBI_STASH_USE_SRT_DDREN_REQ);
					mtk_oddmr_write_mask(comp, value,
						MT6993_DISP_ODDMR_DDREN_CTRL_DBI, mask, handle);
				}else {
					value = 0;
					mask = 0;
					SET_VAL_MASK(value, mask, 0, REG_DBI_DDREN_REQ_DISABLE);
					SET_VAL_MASK(value, mask, 1, REG_DBI_USE_SRT_DDREN_REQ);
					SET_VAL_MASK(value, mask, 0, REG_DBI_STASH_DDREN_REQ_DISABLE);
					SET_VAL_MASK(value, mask, 1, REG_DBI_STASH_USE_SRT_DDREN_REQ);
					mtk_oddmr_write_mask(comp, value,
						MT6993_DISP_ODDMR_DDREN_CTRL_DBI, mask, handle);
				}

				value = 0;
				mask = 0;
				SET_VAL_MASK(value, mask, 1, MT6991_REG_PRTCL_PROT_OFF);
				mtk_oddmr_write_mask(comp, value,
					MT6991_DISP_ODDMR_UDMA_DBI_CTRL70, mask, handle);
				value = 0;
				mask = 0;
				SET_VAL_MASK(value, mask, 1, MT6991_REG_RB_EN);
				mtk_oddmr_write_mask(comp, value,
					MT6991_DISP_ODDMR_UDMA_DBI_CTRL88, mask, handle);

				/* stash_lead_cnt = stash_lead_time / dsi_line_time */
				if (oddmr_data->data->is_dbi_support_stash) {
					stash_lead_time = oddmr_data->data->stash_lead_time;
					output_comp = mtk_ddp_comp_request_output(mtk_crtc);
					if (output_comp && (mtk_ddp_comp_get_type(output_comp->id) == MTK_DSI))
						mtk_ddp_comp_io_cmd(output_comp, NULL,
							DSI_GET_LINE_TIME_NS, &dsi_line_time);
					dsi_line_time /= 1000;
					if (dsi_line_time > 0)
						stash_lead_cnt = (stash_lead_time + dsi_line_time - 1) / dsi_line_time;
					reg_val = (1 << 8) | stash_lead_cnt;
					mtk_oddmr_write(comp, reg_val,
						MT6991_DISP_ODDMR_UDMA_DBI_CTRL30, handle);
				}
			} else {
				SET_VAL_MASK(value, mask, 0, MT6991_REG_DMR_DBI_EN);
				SET_VAL_MASK(value, mask, 0, MT6991_REG_DMR_DBI_OUT_CUP_EN);
				mtk_oddmr_write_mask(comp, value,
					MT6991_DISP_ODDMR_REG_DMR_EN, mask, handle);
				value = 0;
				mask = 0;
				SET_VAL_MASK(value, mask, 0, MT6991_REG_DBI_UDMA_EN);
				mtk_oddmr_write_mask(comp, value,
					MT6991_DISP_ODDMR_REG_DMR_UDMA_EN, mask, handle);
				mtk_oddmr_write(comp, 1,
					MT6993_DISP_ODDMR_TOP_DBI_BYPASS, handle);

				value = 0; mask = 0;
				SET_VAL_MASK(value, mask, 1, REG_DBI_DDREN_REQ_DISABLE);
				SET_VAL_MASK(value, mask, 0, REG_DBI_USE_SRT_DDREN_REQ);
				SET_VAL_MASK(value, mask, 1, REG_DBI_STASH_DDREN_REQ_DISABLE);
				SET_VAL_MASK(value, mask, 0, REG_DBI_STASH_USE_SRT_DDREN_REQ);
				mtk_oddmr_write_mask(comp, value,
						MT6993_DISP_ODDMR_DDREN_CTRL_DBI, mask, handle);

				if (oddmr_data->data->is_dbi_support_stash)
					mtk_oddmr_write(comp, 0,
						MT6991_DISP_ODDMR_UDMA_DBI_CTRL30, handle);
			}
			return;
		}

		if (oddmr_data->data->dbi_version == MTK_DBI_V2) {
			if (enable) {
				SET_VAL_MASK(value, mask, 1, MT6991_REG_ODDMR_TOP_CLK_FORCE_EN);
				SET_VAL_MASK(value, mask, 1, MT6991_REG_ODDMR_TOP_CLK_GATING_DB_EN);
				mtk_oddmr_write_mask(comp, value,
					MT6991_DISP_ODDMR_TOP_CTR_3, mask, handle);
				mtk_oddmr_write(comp, 1,
						MT6991_DISP_ODDMR_REG_DMR_CLK_EN, handle);
				value = 0;
				mask = 0;
				SET_VAL_MASK(value, mask, 1, MT6991_REG_DMR_SW_RST);
				mtk_oddmr_write_mask(comp, value,
					MT6991_DISP_ODDMR_TOP_CTR_4, mask, handle);
				value = 0;
				mask = 0;
				SET_VAL_MASK(value, mask, 0, MT6991_REG_DMR_SW_RST);
				mtk_oddmr_write_mask(comp, value,
					MT6991_DISP_ODDMR_TOP_CTR_4, mask, handle);
				value = 0;
				mask = 0;
				SET_VAL_MASK(value, mask, 1, MT6991_REG_DMR_DBI_EN);
				SET_VAL_MASK(value, mask, 1, MT6991_REG_DMR_DBI_OUT_CUP_EN);
				mtk_oddmr_write_mask(comp, value,
					MT6991_DISP_ODDMR_REG_DMR_EN, mask, handle);
				value = 0;
				mask = 0;
				SET_VAL_MASK(value, mask, 1, MT6991_REG_DBI_UDMA_EN);
				mtk_oddmr_write_mask(comp, value,
					MT6991_DISP_ODDMR_REG_DMR_UDMA_EN, mask, handle);
				mtk_oddmr_write(comp, 0,
					MT6991_DISP_ODDMR_TOP_DMR_BYPASS, handle);
				mtk_oddmr_write(comp, 4,
					MT6991_DISP_ODDMR_REG_DBI_DDREN_CTRL, handle);
				value = 0;
				mask = 0;
				SET_VAL_MASK(value, mask, 1, MT6991_REG_PRTCL_PROT_OFF);
				mtk_oddmr_write_mask(comp, value,
					MT6991_DISP_ODDMR_UDMA_DBI_CTRL70, mask, handle);
				value = 0;
				mask = 0;
				SET_VAL_MASK(value, mask, 1, MT6991_REG_RB_EN);
				mtk_oddmr_write_mask(comp, value,
					MT6991_DISP_ODDMR_UDMA_DBI_CTRL88, mask, handle);

				/* stash_lead_cnt = stash_lead_time / dsi_line_time */
				if (oddmr_data->data->is_dbi_support_stash) {
					output_comp = mtk_ddp_comp_request_output(mtk_crtc);
					if (output_comp && (mtk_ddp_comp_get_type(output_comp->id) == MTK_DSI))
						mtk_ddp_comp_io_cmd(output_comp, NULL,
							DSI_GET_LINE_TIME_NS, &dsi_line_time);
					dsi_line_time /= 1000;
					if (dsi_line_time > 0)
						stash_lead_cnt = (24 + dsi_line_time - 1) / dsi_line_time;
					reg_val = (1 << 8) | stash_lead_cnt;
					mtk_oddmr_write(comp, reg_val,
						MT6991_DISP_ODDMR_UDMA_DBI_CTRL30, handle);
				}
				if (!oddmr_data->dmr_enable && oddmr_data->od_data.od_update_sram == 0) {
					value = 0;
					mask = 0;
					SET_VAL_MASK(value, mask, 0, MT6991_REG_ODDMR_TOP_CLK_FORCE_EN);
					mtk_oddmr_write_mask(comp, value,
						MT6991_DISP_ODDMR_TOP_CTR_3, mask, handle);
				}
			} else {
				SET_VAL_MASK(value, mask, 0, MT6991_REG_DMR_DBI_EN);
				SET_VAL_MASK(value, mask, 0, MT6991_REG_DMR_DBI_OUT_CUP_EN);
				mtk_oddmr_write_mask(comp, value,
					MT6991_DISP_ODDMR_REG_DMR_EN, mask, handle);
				value = 0;
				mask = 0;
				SET_VAL_MASK(value, mask, 0, MT6991_REG_DBI_UDMA_EN);
				mtk_oddmr_write_mask(comp, value,
					MT6991_DISP_ODDMR_REG_DMR_UDMA_EN, mask, handle);
				mtk_oddmr_write(comp, 1,
					MT6991_DISP_ODDMR_TOP_DMR_BYPASS, handle);
				mtk_oddmr_write(comp, 9,
					MT6991_DISP_ODDMR_REG_DBI_DDREN_CTRL, handle);
				if (oddmr_data->data->is_dbi_support_stash)
					mtk_oddmr_write(comp, 0,
						MT6991_DISP_ODDMR_UDMA_DBI_CTRL30, handle);
				if (!oddmr_data->dmr_enable)
					mtk_oddmr_write(comp, 0,
						MT6991_DISP_ODDMR_REG_DMR_CLK_EN, handle);
			}
			return;
		}

		if (enable) {
			//mtk_oddmr_top_prepare(comp, handle);
			mtk_oddmr_write(comp, 1, DISP_ODDMR_REG_DMR_DBI_EN, handle);
			mtk_oddmr_write(comp, 0,
				DISP_ODDMR_TOP_DMR_BYASS, handle);
			mtk_oddmr_write(comp, 1,
				DISP_ODDMR_DMR_UDMA_ENABLE, handle);
			mtk_oddmr_write(comp, 1,
				DISP_ODDMR_REG_DMR_CLK_EN, handle);
		} else {
			mtk_oddmr_write(comp, 1,
				DISP_ODDMR_TOP_DMR_BYASS, handle);
			mtk_oddmr_write(comp, 0,
				DISP_ODDMR_DMR_UDMA_ENABLE, handle);
			mtk_oddmr_write(comp, 0,
				DISP_ODDMR_REG_DMR_CLK_EN, handle);
			mtk_oddmr_write(comp, 0, DISP_ODDMR_REG_DMR_DBI_EN, handle);
		}
	}
}

static void mtk_oddmr_dbi_backup_cfg(struct mtk_ddp_comp *comp, struct mtk_drm_dbi_static_cfg *static_cfg_data)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint32_t cnt;
	struct mtk_dbi_staic_backup *static_backup;

	ODDMRAPI_LOG("+\n");

	if(!oddmr_data->dbi_data.static_backup)
		oddmr_data->dbi_data.static_backup =
			(struct mtk_dbi_staic_backup *)mtk_oddmr_dbi_vmalloc(sizeof(struct mtk_dbi_staic_backup));

	static_backup = oddmr_data->dbi_data.static_backup;
	static_backup->num = 0;

	if (static_cfg_data && static_cfg_data->reg_num &&
		static_cfg_data->reg_offset &&
		static_cfg_data->reg_value &&
		static_cfg_data->reg_mask) {
		cnt = static_cfg_data->reg_num;
		for (int i = 0; i < cnt; i++){
			if(static_cfg_data->reg_mask[i]  && (static_cfg_data->reg_offset[i]<=0x200)){
				static_backup->offset[static_backup->num] = static_cfg_data->reg_offset[i];
				static_backup->value[static_backup->num] = static_cfg_data->reg_value[i];
				static_backup->mask[static_backup->num] = static_cfg_data->reg_mask[i];
				static_backup->num++;
			}
		}
	} else
		ODDMRFLOW_LOG("dbi static config data error\n");
}


void mtk_oddmr_dbi_config_per_frame_MT6995_A0(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint32_t value, mask;
	bool dmr_support, od_support, dbi_support;
	struct mtk_dbi_staic_backup *static_backup;

	if (oddmr_data->primary_data->dbi_support && oddmr_data->primary_data->dbi_state == ODDMR_INIT_DONE
		&& atomic_read(&oddmr_data->dbi_data.update_table_done)) {

		mtk_oddmr_dbi_common_init(comp, handle);
		dmr_support = oddmr_data->primary_data->dmr_support;
		od_support = oddmr_data->primary_data->od_support;
		dbi_support = oddmr_data->primary_data->dbi_support;

		if (!(oddmr_data->spr_enable == 0 || oddmr_data->spr_relay == 1)) {
			value = 0;mask= 0;
			SET_VAL_MASK(value, mask, 0, REG_DMR_SPR_MODE);
			mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_DMR_SPR_MODE, mask, handle);
			if (dbi_support || dmr_support || od_support) {
				value = 0;mask= 0;
				SET_VAL_MASK(value, mask, 0, REG_SPR2RGB_BYPASS);
				if (od_support)
					SET_VAL_MASK(value, mask, 0, REG_OD_SPR2RGB_BYPASS);
				mtk_oddmr_write_mask(comp, value, DISP_ODDMR_TOP_OD_S2R_BYPASS, mask, handle);
			}
		}
	}
	value = 0;mask= 0;
	SET_VAL_MASK(value, mask, 2, MT6993_REG_DBI_RE_ULTRA_MODE);
	SET_VAL_MASK(value, mask, 1, MT6993_REG_DBI_STASH_ULTRA_RE_FRCE);
	mtk_oddmr_write_mask(comp, value, MT6993_DISP_ODDMR_SMI_SB_FLG_DBI, mask, handle);
	static_backup = oddmr_data->dbi_data.static_backup;

	if (static_backup){
		for(int i =0; i<static_backup->num; i++)
			mtk_oddmr_write_mask(comp,
				static_backup->value[i],
				static_backup->offset[i],
				static_backup->mask[i], handle);
	}else
		mtk_oddmr_dbi_config(comp,handle);

	mtk_oddmr_set_dbi_enable(comp, oddmr_data->dbi_enable, handle);
}

static void mtk_oddmr_dbi_set_pu(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_ddp_comp *output_comp = NULL;
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;	uint32_t reg_val;
	unsigned int dsi_line_time = 0;
	unsigned int stash_lead_time = 12;
	unsigned int stash_lead_cnt = 0;
	uint32_t value = 0, mask = 0;
	struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;
	uint32_t dbi_udma_height, udma_y_st, udma_y_ed,dbi_y_st, dbi_y_ed;
	uint32_t dbi_vsize, bit_stream_st, bit_stream_ed;
	unsigned int crop_height;
	unsigned int top_overhead_v, bot_overhead_v;
	unsigned int top_comp_overhead_v, bot_comp_overhead_v;
	unsigned int width,height;
	unsigned int pu_y_ini,pu_height,start_slice_idx,start_slice_offset,end_slice_idx;
	uint32_t dbi_table_size ;
	uint32_t dbi_udma_width ;
	struct mtk_drm_dbi_cfg_info *dbi_cfg_data =NULL;
	unsigned int scale_factor_v;
	unsigned int dbi_size_as_block = 0;

	if (oddmr_data->primary_data->dbi_support && oddmr_data->primary_data->dbi_state == ODDMR_INIT_DONE
		&& atomic_read(&oddmr_data->dbi_data.update_table_done)) {
		dbi_cfg_data = &oddmr_data->primary_data->dbi_cfg_info;
		if(oddmr_data->set_partial_update == MTK_PARTIAL_UPDATE_SISO) {
			top_overhead_v = (!comp->mtk_crtc->tile_overhead_v.top_overhead_v)
					? 0 : oddmr_data->tile_overhead_v.top_overhead_v;
			bot_overhead_v = (!comp->mtk_crtc->tile_overhead_v.bot_overhead_v)
					? 0 : oddmr_data->tile_overhead_v.bot_overhead_v;
			top_comp_overhead_v = (!top_overhead_v)
					? 0 : oddmr_data->tile_overhead_v.comp_overhead_v;
			bot_comp_overhead_v = (!bot_overhead_v)
					? 0 : oddmr_data->tile_overhead_v.comp_overhead_v;
			crop_height = oddmr_data->roi_height +
						(top_overhead_v - top_comp_overhead_v) +
						(bot_overhead_v - bot_comp_overhead_v);
			ODDMRAPI_LOG("log: %s %d overhead_v T:%d comp_overhead_v T:%d\n",
				__func__, __LINE__, top_overhead_v, top_comp_overhead_v);
			ODDMRAPI_LOG("log: %s %d overhead_v B:%d comp_overhead_v B:%d crop_h:%d\n",
				__func__, __LINE__,
				bot_overhead_v, bot_comp_overhead_v, crop_height);

			if (oddmr_data->data->dbi_version == MTK_DBI_V2 ||
				oddmr_data->data->dbi_version == MTK_DBI_V3) {
				//ODDMR input size
				mtk_oddmr_write(comp,
					(oddmr_data->roi_height + top_overhead_v + bot_overhead_v),
					MT6991_DISP_ODDMR_REG_ODDMR_FRAME_HEIGHT, handle);

				//DBI input size
				if (oddmr_data->data->dbi_version == MTK_DBI_V3) {
					mtk_oddmr_write(comp,
						(oddmr_data->roi_height + top_overhead_v + bot_overhead_v),
						DISP_ODDMR_REG_DMR_FRAME_HEIGHT, handle);
					mtk_oddmr_write(comp, oddmr_data->dbi_pu_data.dbi_y_ini,
						MT6993_DISP_ODDMR_REG_DMR_Y_INI, handle);
				} else {
					mtk_oddmr_write(comp,
						(oddmr_data->roi_height + top_overhead_v + bot_overhead_v),
						MT6991_DISP_ODDMR_REG_DMR_FRAME_HEIGHT, handle);
					//DBI input pos
					mtk_oddmr_write(comp, oddmr_data->dbi_pu_data.dbi_y_ini,
						MT6991_DISP_ODDMR_REG_DMR_Y_INI, handle);
				}

				if(oddmr_data->dbi_data.curr_table_format == DBI_COMP_TABLE_COMPRESSION){
					pu_y_ini = oddmr_data->dbi_pu_data.dbi_y_ini;
					pu_height = oddmr_data->roi_height + top_overhead_v + bot_overhead_v;
					start_slice_idx =
						mtk_oddmr_dbi_find_start_slice(oddmr_data->dbi_data.curr_slice_num,
						oddmr_data->dbi_data.curr_slice_height, pu_y_ini);
					start_slice_offset = oddmr_data->dbi_data.curr_slice_offset[start_slice_idx];

					dbi_table_size = oddmr_data->dbi_data.curr_used_entry;
					dbi_udma_width =
						oddmr_data->dbi_data.curr_used_entry >= (1<<24)?(1<<12):(1<<11);

					mtk_oddmr_write(comp, start_slice_offset/dbi_udma_width,
						MT6991_DISP_ODDMR_REG_DBI_UDMA_Y_INI, handle);

					mtk_oddmr_write(comp, start_slice_offset%dbi_udma_width,
						MT6991_DISP_ODDMR_REG_DBI_UDMA_X_INI, handle);

					end_slice_idx =
						(pu_y_ini + pu_height - 1)/oddmr_data->dbi_data.curr_slice_height;
					height = dbi_cfg_data->basic_info.panel_height;

					dbi_y_st = start_slice_idx*oddmr_data->dbi_data.curr_slice_height;
					dbi_y_ed =
						MIN((end_slice_idx+1)*oddmr_data->dbi_data.curr_slice_height-1,
						height-1);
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
				} else {
					scale_factor_v = dbi_cfg_data->basic_info.partial_update_scale_factor_v;
					//DBI udma size
					mtk_oddmr_write(comp, oddmr_data->dbi_pu_data.dbi_y_ini / scale_factor_v,
						MT6991_DISP_ODDMR_REG_DBI_UDMA_Y_INI, handle);

					//DBI table size as block
					dbi_size_as_block = (oddmr_data->roi_height + top_overhead_v +
						bot_overhead_v + scale_factor_v -1) / scale_factor_v;
					if ( (dbi_size_as_block < 0x10) &&
						(oddmr_data->data->dbi_version == MTK_DBI_V2)) {
						dbi_size_as_block = 0x10;
						mtk_oddmr_write(comp, dbi_size_as_block,
							MT6991_DISP_ODDMR_REG_DBI_VSIZE, handle);
						mtk_oddmr_write(comp,
							dbi_size_as_block * scale_factor_v,
							MT6991_DISP_ODDMR_REG_DBI_SCL_VSIZE, handle);
						mtk_oddmr_write(comp, dbi_size_as_block,
							MT6991_DISP_ODDMR_REG_DBI_UDMA_HEIGHT, handle);
						value = 0;
						mask = 0;
						SET_VAL_MASK(value, mask, 1, MT6991_REG_DBI_V_CROP_EN_R);
						SET_VAL_MASK(value, mask, 0, MT6991_REG_DBI_V_ST_R);
						SET_VAL_MASK(value, mask, (oddmr_data->roi_height +
							top_overhead_v + bot_overhead_v),
							MT6991_REG_DBI_V_LENGTH_R);
						mtk_oddmr_write(comp, value,
							MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_R, handle);
						value = 0;
						mask = 0;
						SET_VAL_MASK(value, mask, 1, MT6991_REG_DBI_V_CROP_EN_G);
						SET_VAL_MASK(value, mask, 0, MT6991_REG_DBI_V_ST_G);
						SET_VAL_MASK(value, mask, (oddmr_data->roi_height +
							top_overhead_v + bot_overhead_v),
							MT6991_REG_DBI_V_LENGTH_G);
						mtk_oddmr_write(comp, value,
							MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_G, handle);
						value = 0;
						mask = 0;
						SET_VAL_MASK(value, mask, 1, MT6991_REG_DBI_V_CROP_EN_B);
						SET_VAL_MASK(value, mask, 0, MT6991_REG_DBI_V_ST_B);
						SET_VAL_MASK(value, mask, (oddmr_data->roi_height +
							top_overhead_v + bot_overhead_v),
							MT6991_REG_DBI_V_LENGTH_B);
						mtk_oddmr_write(comp, value,
							MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_B, handle);
					} else {
						mtk_oddmr_write(comp, dbi_size_as_block,
							MT6991_DISP_ODDMR_REG_DBI_VSIZE, handle);

						//DBI table size as pixel
						mtk_oddmr_write(comp,
							(oddmr_data->roi_height +
							top_overhead_v + bot_overhead_v),
							MT6991_DISP_ODDMR_REG_DBI_SCL_VSIZE, handle);

						dbi_size_as_block = (oddmr_data->roi_height + top_overhead_v
							+ bot_overhead_v + scale_factor_v -1) /
							scale_factor_v;
						mtk_oddmr_write(comp, dbi_size_as_block,
							MT6991_DISP_ODDMR_REG_DBI_UDMA_HEIGHT, handle);
					}
				}

				//DBI output size
				mtk_oddmr_write(comp,
					(oddmr_data->roi_height + top_overhead_v + bot_overhead_v),
					MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_VSIZE, handle);
				mtk_oddmr_write(comp,
					(oddmr_data->roi_height + top_overhead_v + bot_overhead_v),
					MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_VSIZE, handle);
				if(oddmr_data->data->dbi_version== MTK_DBI_V3){
					mtk_oddmr_write(comp,
						(oddmr_data->roi_height + top_overhead_v + bot_overhead_v),
						DISP_ODDMR_OUTP_SUB_IN_VSIZE, handle);
					mtk_oddmr_write(comp,
						(oddmr_data->roi_height + top_overhead_v + bot_overhead_v),
						DISP_ODDMR_OUTP_SUB_OUT_VSIZE, handle);
				}
			}

			if (priv->data->mmsys_id == MMSYS_MT6989) {
				/* ODDMR on MT6989 dose not support V crop */
				mtk_oddmr_write(comp, oddmr_data->dbi_pu_data.dbi_y_ini,
					DISP_ODDMR_REG_DMR_Y_INI, handle);
				mtk_oddmr_write(comp, (oddmr_data->roi_height + top_overhead_v +
					bot_overhead_v),
					DISP_ODDMR_FMT_CTR_1, handle); // oddmr input height

				mtk_oddmr_write(comp, oddmr_data->dbi_pu_data.dbi_udma_y_ini,
					DISP_ODDMR_DMR_UDMA_CTR_7, handle);

				mtk_oddmr_write(comp, oddmr_data->dbi_pu_data.y_idx2_ini,
					DISP_ODDMR_REG_Y_IDX2_INI, handle);
				mtk_oddmr_write(comp, oddmr_data->dbi_pu_data.y_remain2_ini,
					DISP_ODDMR_REG_Y_REMAIN2_INI, handle);
			}
		} else {
			if (priv->data->mmsys_id == MMSYS_MT6989) {
				mtk_oddmr_write(comp, 0,
					DISP_ODDMR_REG_DMR_Y_INI, handle);
				mtk_oddmr_write(comp, dbi_cfg_data->basic_info.panel_height,
					DISP_ODDMR_FMT_CTR_1, handle); // oddmr input height

				mtk_oddmr_write(comp, 0,
					DISP_ODDMR_DMR_UDMA_CTR_7, handle);

				mtk_oddmr_write(comp, 0,
					DISP_ODDMR_REG_Y_IDX2_INI, handle);
				mtk_oddmr_write(comp, 0,
					DISP_ODDMR_REG_Y_REMAIN2_INI, handle);
			}

			if (oddmr_data->data->dbi_version == MTK_DBI_V2) {
				width = dbi_cfg_data->basic_info.panel_width;
				mtk_oddmr_write(comp, width,
					MT6991_DISP_ODDMR_REG_ODDMR_FRAME_WIDTH, handle);
				mtk_oddmr_write(comp, width,
					MT6991_DISP_ODDMR_REG_DMR_REAL_FRAME_WIDTH, handle);
				if (oddmr_data->spr_enable == 1 && oddmr_data->spr_relay == 0) {
					mtk_oddmr_write(comp, width,
						MT6991_DISP_ODDMR_REG_DMR_FRAME_WIDTH, handle);
					switch (oddmr_data->spr_format) {
					case MTK_PANEL_RGBG_BGRG_TYPE:
					case MTK_PANEL_BGRG_RGBG_TYPE:
						mtk_oddmr_write(comp, (((width + 1) / 2) * 2),
							MT6991_DISP_ODDMR_REG_DBI_SCL_HSIZE, handle);
						mtk_oddmr_write(comp, (((width + 1) / 2) * 2),
							MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_HSIZE, handle);
						break;
					case MTK_PANEL_RGBRGB_BGRBGR_TYPE:
					case MTK_PANEL_BGRBGR_RGBRGB_TYPE:
					case MTK_PANEL_RGBRGB_BRGBRG_TYPE:
					case MTK_PANEL_BRGBRG_RGBRGB_TYPE:
						mtk_oddmr_write(comp, (((width + 3) / 4) * 4),
							MT6991_DISP_ODDMR_REG_DBI_SCL_HSIZE, handle);
						mtk_oddmr_write(comp, (((width + 5) / 6) * 6),
							MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_HSIZE, handle);
						break;
					default:
						break;
					}
				} else {
					mtk_oddmr_write(comp, (((width + 1) / 2) * 2),
						MT6991_DISP_ODDMR_REG_DMR_FRAME_WIDTH, handle);
					mtk_oddmr_write(comp, (((width + 1) / 2) * 2),
						MT6991_DISP_ODDMR_REG_DBI_SCL_HSIZE, handle);
					mtk_oddmr_write(comp, (((width + 1) / 2) * 2),
						MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_HSIZE, handle);
				}
			}
			if(oddmr_data->data->dbi_version == MTK_DBI_V3){
				height = dbi_cfg_data->basic_info.panel_height;
				scale_factor_v = dbi_cfg_data->basic_info.partial_update_scale_factor_v;

				if(oddmr_data->dbi_data.curr_table_format == DBI_COMP_TABLE_COMPRESSION){
					dbi_table_size = oddmr_data->dbi_data.curr_used_entry;
					dbi_udma_width =
						oddmr_data->dbi_data.curr_used_entry >= (1<<24)?(1<<12):(1<<11);

					udma_y_st = 0;
					bit_stream_ed = dbi_table_size -1;
					udma_y_ed = bit_stream_ed/dbi_udma_width;
					dbi_udma_height = udma_y_ed - udma_y_st + 1;
					if((bit_stream_ed % dbi_udma_width) >= (dbi_udma_width-16))
						dbi_udma_height += 1;

					mtk_oddmr_write(comp, 0,
						MT6991_DISP_ODDMR_REG_DBI_UDMA_Y_INI, handle);
					mtk_oddmr_write(comp, dbi_udma_height,
						MT6991_DISP_ODDMR_REG_DBI_UDMA_HEIGHT, handle);
					mtk_oddmr_write(comp, 0,
						MT6991_DISP_ODDMR_REG_DBI_UDMA_X_INI, handle);
					mtk_oddmr_write(comp, height,
						MT6991_DISP_ODDMR_REG_DBI_VSIZE, handle);
					mtk_oddmr_write(comp,
						height,MT6991_DISP_ODDMR_REG_DBI_SCL_VSIZE, handle);
				} else {
					mtk_oddmr_write(comp, 0,
						MT6991_DISP_ODDMR_REG_DBI_UDMA_Y_INI, handle);

					reg_val = (height + scale_factor_v -1) / scale_factor_v;
					mtk_oddmr_write(comp, reg_val,
						MT6991_DISP_ODDMR_REG_DBI_VSIZE, handle);
					//DBI table size as pixel
					mtk_oddmr_write(comp, height,
						MT6991_DISP_ODDMR_REG_DBI_SCL_VSIZE, handle);
					//DBI udma size
					mtk_oddmr_write(comp, 0,
						MT6991_DISP_ODDMR_REG_DBI_UDMA_Y_INI, handle);
					reg_val = (height + scale_factor_v -1) / scale_factor_v;
					mtk_oddmr_write(comp, reg_val,
						MT6991_DISP_ODDMR_REG_DBI_UDMA_HEIGHT, handle);
				}

				mtk_oddmr_write(comp, height,
					DISP_ODDMR_REG_DMR_FRAME_HEIGHT, handle);
				mtk_oddmr_write(comp, 0,
					MT6993_DISP_ODDMR_REG_DMR_Y_INI, handle);
				mtk_oddmr_write(comp, 0,
					MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_R, handle);
				mtk_oddmr_write(comp, 0,
					MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_G, handle);
				mtk_oddmr_write(comp, 0,
					MT6991_DISP_ODDMR_REG_DBI_V_CROP_EN_B, handle);
			}
		}
	}
}



void mtk_oddmr_dbi_config(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	unsigned int dbi_fps_node = 0;
	unsigned int dbi_dbv_node = 0;
	int cur_tb;
	struct mtk_dbi_staic_backup *static_backup;

	struct mtk_drm_dbi_cfg_info *dbi_cfg_data = &oddmr_data->primary_data->dbi_cfg_info;
	struct mtk_drm_dbi_cfg_info *dbi_cfg_data_tb1 = &oddmr_data->primary_data->dbi_cfg_info_tb1;
	dma_addr_t addr = 0;

	unsigned int idx;

	struct mtk_ddp_comp *output_comp = mtk_ddp_comp_request_output(comp->mtk_crtc);
	struct mtk_dsi *dsi = container_of(output_comp, struct mtk_dsi, ddp_comp);

	unsigned int cur_dbv;
	unsigned int cur_fps;
	unsigned int gain_ratio;
	uint32_t value, mask;
	unsigned int size;
	void *ptr_t = NULL;

	if (oddmr_data->primary_data->dbi_support && oddmr_data->primary_data->dbi_state == ODDMR_INIT_DONE
		&& atomic_read(&oddmr_data->dbi_data.update_table_done)) {

		gain_ratio = atomic_read(&oddmr_data->dbi_data.gain_ratio);

		mutex_lock(&oddmr_data->primary_data->timing_lock);
		cur_dbv = oddmr_data->primary_data->current_timing.bl_level;
		cur_fps = oddmr_data->primary_data->current_timing.vrefresh;
		mutex_unlock(&oddmr_data->primary_data->timing_lock);

		mtk_oddmr_dbi_common_init(comp, handle);
		mtk_oddmr_dbi_smi(comp, handle);

		if(mtk_oddmr_dbi_dbv_lookup(cur_dbv,
			dbi_cfg_data->fps_dbv_node.DBV_node, dbi_cfg_data->fps_dbv_node.DBV_num, &dbi_dbv_node))
			ODDMRFLOW_LOG("dmr dbv lookup fail\n");
		if(mtk_oddmr_dbi_fps_lookup(cur_fps,
			dbi_cfg_data, &dbi_fps_node))
			ODDMRFLOW_LOG("dmr fps lookup fail\n");
		atomic_set(&oddmr_data->dbi_data.cur_dbv_node, dbi_dbv_node);
		atomic_set(&oddmr_data->dbi_data.cur_fps_node, dbi_fps_node);

		if (dsi->output_en) {
			idx = (unsigned int)atomic_read(&oddmr_data->dbi_data.cur_table_idx);
			addr = oddmr_data->dbi_data.dbi_table[idx]->dma_addr;
		} else {
			mutex_lock(&oddmr_data->primary_data->dbi_data_lock);
			idx = (unsigned int)atomic_read(&oddmr_data->dbi_data.update_table_idx);
			addr = oddmr_data->dbi_data.dbi_table[idx]->dma_addr;
			atomic_set(&oddmr_data->dbi_data.cur_table_idx, atomic_read(
				&oddmr_data->dbi_data.update_table_idx));
			if (oddmr_data->data->dbi_version == MTK_DBI_V2 ||
				oddmr_data->data->dbi_version == MTK_DBI_V3) {
				oddmr_data->dbi_data.table_size = oddmr_data->dbi_data.dbi_table_size[idx];
				dbi_cfg_data->basic_info.partial_update_scale_factor_v =
					oddmr_data->dbi_data.dbi_table_block_v[idx];
				dbi_cfg_data->basic_info.partial_update_scale_factor_h =
					oddmr_data->dbi_data.dbi_table_block_h[idx];
				if(oddmr_data->dbi_data.table_format[idx] == DBI_COMP_TABLE_COMPRESSION){
					oddmr_data->dbi_data.curr_table_format = oddmr_data->dbi_data.table_format[idx];
					oddmr_data->dbi_data.curr_slice_height = oddmr_data->dbi_data.slice_height[idx];
					oddmr_data->dbi_data.curr_used_entry = oddmr_data->dbi_data.used_entry[idx];
					if(oddmr_data->dbi_data.curr_slice_num != oddmr_data->dbi_data.slice_num[idx]){
						mtk_oddmr_dbi_vfree(oddmr_data->dbi_data.curr_slice_offset);
						oddmr_data->dbi_data.curr_slice_offset = NULL;
						size = oddmr_data->dbi_data.slice_num[idx] * sizeof(uint32_t);
						ptr_t = mtk_oddmr_dbi_vmalloc(size);
						memcpy(ptr_t, oddmr_data->dbi_data.slice_offset[idx], size);
						oddmr_data->dbi_data.curr_slice_offset= ptr_t;
						oddmr_data->dbi_data.curr_slice_num =
							oddmr_data->dbi_data.table_format[idx];
					}else {
						size = oddmr_data->dbi_data.slice_num[idx] * sizeof(uint32_t);
						memcpy(oddmr_data->dbi_data.curr_slice_offset,
							oddmr_data->dbi_data.slice_offset[idx], size);
					}
				}else
					oddmr_data->dbi_data.curr_table_format = DBI_COMP_TABLE_TRUNC;
			}
			oddmr_data->primary_data->slc_frame_cnt[DBI_SLC] = 0;
			mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
		}
		cur_tb = atomic_read(&oddmr_data->dbi_data.cur_table_idx);
		if (cur_tb) {
			mtk_oddmr_dbi_static_cfg(comp, handle, &dbi_cfg_data_tb1->static_cfg);
			mtk_oddmr_dbi_gain_cfg(comp,
				handle, dbi_dbv_node, dbi_fps_node, dbi_cfg_data_tb1 ,gain_ratio);
			if((priv->sw_ver == A0_CHIP)&& (priv->data->mmsys_id == MMSYS_MT6995))
				mtk_oddmr_dbi_backup_cfg(comp, &dbi_cfg_data_tb1->static_cfg);
		} else {
			mtk_oddmr_dbi_static_cfg(comp, handle, &dbi_cfg_data->static_cfg);
			mtk_oddmr_dbi_gain_cfg(comp,
				handle, dbi_dbv_node, dbi_fps_node, dbi_cfg_data,gain_ratio);
			if((priv->sw_ver == A0_CHIP)&& (priv->data->mmsys_id == MMSYS_MT6995))
				mtk_oddmr_dbi_backup_cfg(comp, &dbi_cfg_data_tb1->static_cfg);
		}

		if (oddmr_data->data->dbi_version == MTK_DBI_V2 || oddmr_data->data->dbi_version == MTK_DBI_V3) {
			mtk_oddmr_write(comp, addr >> 4,
				MT6991_DISP_ODDMR_REG_DBI_UDMA_BASE_ADDR_0, handle);
			mtk_oddmr_write(comp, addr >> 20,
				MT6991_DISP_ODDMR_REG_DBI_UDMA_BASE_ADDR_1, handle);
			if((priv->sw_ver == A0_CHIP)&& (priv->data->mmsys_id == MMSYS_MT6995)) {
				static_backup = oddmr_data->dbi_data.static_backup;
				static_backup->offset[static_backup->num] = MT6991_DISP_ODDMR_REG_DBI_UDMA_BASE_ADDR_0;
				static_backup->value[static_backup->num] = addr >> 4;
				static_backup->mask[static_backup->num] = ~0;
				static_backup->num++;

				static_backup = oddmr_data->dbi_data.static_backup;
				static_backup->offset[static_backup->num] = MT6991_DISP_ODDMR_REG_DBI_UDMA_BASE_ADDR_1;
				static_backup->value[static_backup->num] = addr >> 20;
				static_backup->mask[static_backup->num] = ~0;
				static_backup->num++;
			}
		} else {
			mtk_oddmr_write(comp, addr >> 4, DISP_ODDMR_DMR_UDMA_CTR_4, handle);
			mtk_oddmr_write(comp, addr >> 20, DISP_ODDMR_DMR_UDMA_CTR_5, handle);
		}

		if (dbi_cfg_data->dbv_node.DBV_num) {
			if(mtk_oddmr_dbi_dbv_lookup(cur_dbv,
				dbi_cfg_data->dbv_node.DBV_node, dbi_cfg_data->dbv_node.DBV_num, &dbi_dbv_node))
				ODDMRFLOW_LOG("dbi dbv lookup fail\n");
			mtk_oddmr_dbi_dbv_table_cfg(comp,
				handle, dbi_dbv_node, dbi_cfg_data);
		}
		//mtk_oddmr_set_dbi_enable(comp, oddmr_data->dbi_enable, handle);
		ODDMRLOW_LOG("slc cnt %d\n", oddmr_data->primary_data->slc_frame_cnt[DBI_SLC]);
		if (!oddmr_data->primary_data->slc_frame_cnt[DBI_SLC])
			mtk_oddmr_dbi_set_slc(comp, handle, 6);
		else
			mtk_oddmr_dbi_set_slc(comp, handle, 2);
		oddmr_data->dbi_data.hw_init = true;
	}
}

uint32_t mtk_oddmr_dbi_alpha_blend_int(uint32_t list_num, uint32_t *list_node,
	uint32_t *list_value, uint32_t target, uint32_t frac_bit)
{
	unsigned long num;
	int reduce_ind;
	unsigned long alpha;

	if (list_node == NULL || list_value == NULL || list_num == 0)
		return 0;

	if (target <= list_node[0])
		return (list_value[0] << frac_bit);

	if (target >= list_node[list_num - 1])
		return (list_value[list_num - 1] << frac_bit);

	for (reduce_ind = 1; reduce_ind < list_num; reduce_ind++) {
		if (target == list_node[reduce_ind])
			return (list_value[reduce_ind] << frac_bit);
		if (target < list_node[reduce_ind]) {
			num = list_node[reduce_ind] - list_node[reduce_ind - 1];
			alpha = target - list_node[reduce_ind - 1];
			if (num == 0)
				return (list_value[reduce_ind - 1] << frac_bit);
			else
				return (((unsigned long)(list_value[reduce_ind - 1] * (num - alpha))
					+ (unsigned long)(list_value[reduce_ind] * (alpha))) << frac_bit) / num;
		}
	}

	return 0;
}

void mtk_oddmr_dbi_change_remap_gain(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *pkg, uint32_t cur_max_time, enum mtk_oddmr_remap_ctrl remap_ctrl)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint32_t frac_bit = 0;
	struct mtk_drm_dbi_cfg_info *dbi_cfg_data = &oddmr_data->primary_data->dbi_cfg_info;
	uint32_t cur_dbv;
	uint32_t cur_offset;
	uint32_t cur_dbv_gain;
	uint32_t remap_gain_target_code;
	uint32_t remap_gain;
	uint32_t target_code;
	struct mtk_oddmr_remap_user_info user_info;

	if (oddmr_data->primary_data->dbi_state < ODDMR_INIT_DONE) {
		ODDMRLOW_LOG("dbi off remap_gain_target_code %u\n", dbi_cfg_data->fps_dbv_node.remap_gain_target_code);
		remap_gain_target_code = (dbi_cfg_data->fps_dbv_node.remap_gain_target_code<<16);
		remap_gain = MIN(((remap_gain_target_code  / 255) >> 4), 4096);
	} else {
		ODDMRLOW_LOG("cur_max_time %u\n", cur_max_time);
		ODDMRLOW_LOG("remap_gain_target_code %u\n", dbi_cfg_data->fps_dbv_node.remap_gain_target_code);

		mutex_lock(&oddmr_data->primary_data->timing_lock);
		cur_dbv = oddmr_data->primary_data->current_timing.bl_level;
		mutex_unlock(&oddmr_data->primary_data->timing_lock);

		cur_offset = mtk_oddmr_dbi_alpha_blend_int(dbi_cfg_data->fps_dbv_node.remap_reduce_offset_num,
			dbi_cfg_data->fps_dbv_node.remap_reduce_offset_node,
			dbi_cfg_data->fps_dbv_node.remap_reduce_offset_value, cur_max_time, frac_bit);
		cur_dbv_gain = mtk_oddmr_dbi_alpha_blend_int(dbi_cfg_data->fps_dbv_node.remap_dbv_gain_num,
			dbi_cfg_data->fps_dbv_node.remap_dbv_gain_node,
			dbi_cfg_data->fps_dbv_node.remap_dbv_gain_value, cur_dbv, frac_bit);

		remap_gain_target_code = (dbi_cfg_data->fps_dbv_node.remap_gain_target_code<<16);
		if(dbi_cfg_data->remap_param.remap_dbv_targetcode_curve.num
			&& (!oddmr_data->dbi_data.remap_target_manual)){
			target_code =
				mtk_dbi_curve_interpolate_signed(&dbi_cfg_data->remap_param.remap_dbv_targetcode_curve,
				cur_dbv);
			remap_gain_target_code = target_code <<8;
		}

		remap_gain = MIN((((remap_gain_target_code - (cur_offset * cur_dbv_gain)) / 255) >> 4), 4096);

		ODDMRLOW_LOG("remap gain:0x%x, remap offset:0x%x, remap DBV gain:0x%x\n",
			remap_gain, cur_offset, cur_dbv_gain);
	}
	user_info.reduce_offset = 0;
	user_info.remap_gain = remap_gain;
	user_info.user = REMAP_USER_DBI;
	mtk_oddmr_remap_gain_update(comp, remap_ctrl, user_info);
}

void mtk_oddmr_dbi_bl_chg(struct mtk_ddp_comp *comp, uint32_t bl_level, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint32_t dbv_node = 0;
	uint32_t fps_node = 0;
	int cur_tb;
	uint32_t max_time_set_done = 0;
	unsigned int gain_ratio;
	uint32_t remap_enable;

	if (oddmr_data->primary_data->dbi_state >= ODDMR_INIT_DONE) {
		ODDMRAPI_LOG("+\n");
		mtk_oddmr_dbi_dbv_lookup(bl_level, oddmr_data->primary_data->dbi_cfg_info.fps_dbv_node.DBV_node,
			oddmr_data->primary_data->dbi_cfg_info.fps_dbv_node.DBV_num, &dbv_node);
		fps_node = atomic_read(&oddmr_data->dbi_data.cur_fps_node);

		gain_ratio = atomic_read(&oddmr_data->dbi_data.gain_ratio);
		cur_tb = atomic_read(&oddmr_data->dbi_data.cur_table_idx);
		if(cur_tb)
			mtk_oddmr_dbi_gain_cfg(comp,
				handle, dbv_node, fps_node,
				&oddmr_data->primary_data->dbi_cfg_info_tb1, gain_ratio);
		else
			mtk_oddmr_dbi_gain_cfg(comp,
				handle, dbv_node, fps_node,
				&oddmr_data->primary_data->dbi_cfg_info, gain_ratio);
		atomic_set(&oddmr_data->dbi_data.cur_dbv_node, dbv_node);

		if (oddmr_data->primary_data->dbi_cfg_info.dbv_node.DBV_num) {
			if(mtk_oddmr_dbi_dbv_lookup(bl_level,
				oddmr_data->primary_data->dbi_cfg_info.dbv_node.DBV_node,
				oddmr_data->primary_data->dbi_cfg_info.dbv_node.DBV_num, &dbv_node))
				ODDMRFLOW_LOG("dbi dbv lookup fail\n");
			mtk_oddmr_dbi_dbv_table_cfg(comp,
				handle, dbv_node, &oddmr_data->primary_data->dbi_cfg_info);
		}

		max_time_set_done = atomic_read(&oddmr_data->dbi_data.max_time_set_done);
		remap_enable = atomic_read(&oddmr_data->dbi_data.remap_enable);
		if (max_time_set_done && remap_enable == 1) {
			mutex_lock(&oddmr_data->primary_data->dbi_data_lock);
			mtk_oddmr_dbi_change_remap_gain(comp, handle, oddmr_data->dbi_data.cur_max_time, BL_CHG);
			mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
		}
		ODDMRFLOW_LOG("dbi gain config: dbv_node:%d, fps_node:%d\n", dbv_node, fps_node);
	}
}

void mtk_oddmr_dbi_timing_chg_dual(struct mtk_ddp_comp *comp,
	struct mtk_oddmr_timing *timing, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint32_t dbv_node = 0;
	uint32_t fps_node = 0;
	uint32_t fps;
	int cur_tb;
	unsigned int gain_ratio;
	struct mtk_drm_dbi_cfg_info *dbi_cfg_data = &oddmr_data->primary_data->dbi_cfg_info;
	struct mtk_drm_dbi_cfg_info *dbi_cfg_data_tb1 = &oddmr_data->primary_data->dbi_cfg_info_tb1;

	ODDMRAPI_LOG("+\n");
	if (oddmr_data->primary_data->dbi_state >= ODDMR_INIT_DONE) {
		fps = timing->vrefresh;
		mtk_oddmr_dbi_fps_lookup(fps, &oddmr_data->primary_data->dbi_cfg_info,&fps_node);
		dbv_node = atomic_read(&oddmr_data->dbi_data.cur_dbv_node);
		gain_ratio = atomic_read(&oddmr_data->dbi_data.gain_ratio);

		cur_tb = atomic_read(&oddmr_data->dbi_data.cur_table_idx);
		if(cur_tb)
			mtk_oddmr_dbi_gain_cfg(comp,
				handle, dbv_node, fps_node,
				dbi_cfg_data_tb1, gain_ratio);
		else
			mtk_oddmr_dbi_gain_cfg(comp,
				handle, dbv_node, fps_node,
				dbi_cfg_data, gain_ratio);
		atomic_set(&oddmr_data->dbi_data.cur_fps_node, fps_node);

		ODDMRFLOW_LOG("dbi gain config: dbv_node:%d, fps_node:%d\n", dbv_node, fps_node);
	}
}


/* return 100 x byte per pixel */
int mtk_oddmr_dbi_bpp(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	int ret = 0;
	unsigned long  table_size = oddmr_data->dbi_data.table_size;
	unsigned long  layer_size;
	struct mtk_drm_dbi_cfg_info *dbi_cfg_info = &oddmr_data->primary_data->dbi_cfg_info;

	if(dbi_cfg_info){
		layer_size = dbi_cfg_info->basic_info.panel_width
			* dbi_cfg_info->basic_info.panel_height * 4;
		ret = (400 * table_size + layer_size -1)/layer_size;
		ODDMRFLOW_LOG("dbi hrt %d\n", ret);
	}
	return ret;
}

void mtk_oddmr_dbi_ddren_en(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, unsigned int en)
{
	GCE_COND_DECLARE;
	struct cmdq_operand lop, rop;
	const u16 var1 = CMDQ_THR_SPR_IDX2;
	const u16 var2 = 0;

	if (en == 1) {
		GCE_COND_ASSIGN(handle, CMDQ_THR_SPR_IDX1, CMDQ_GPR_R07);
		/* get dbi status */
		lop.reg = true;
		lop.idx = var1;
		rop.reg = false;
		rop.value = 2;
		cmdq_pkt_read(handle, NULL,
			comp->regs_pa + MT6991_DISP_ODDMR_REG_DMR_EN, var1);
		cmdq_pkt_logic_command(handle, CMDQ_LOGIC_AND, var1, &lop, &rop);

		lop.reg = true;
		lop.idx = var1;
		rop.reg = false;
		rop.idx = var2;
		rop.value = 2;
		GCE_IF(lop, R_CMDQ_EQUAL, rop);
		/* condition true: DBI enabled, enable dbi ddren */
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + MT6991_DISP_ODDMR_REG_DBI_DDREN_CTRL, 4, ~0);
		GCE_FI;
	} else {
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + MT6991_DISP_ODDMR_REG_DBI_DDREN_CTRL, 9, ~0);
	}
}

int mtk_oddmr_dbi_init(struct mtk_ddp_comp *comp, struct mtk_drm_dbi_cfg_info *cfg_info)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_oddmr_panelid expect_panel_id = {0};
	struct mtk_drm_dbi_cfg_info *dbi_cfg_data;
	struct mtk_drm_dbi_cfg_info *dbi_cfg_data_tb1;
	void *data[34] = {0};
	unsigned int size;
	unsigned int index = 0;
	int i;

	ODDMRAPI_LOG("+\n");
	if (!oddmr_data->primary_data->dbi_support) {
		ODDMRFLOW_LOG("dbi is not support\n");
		return -1;
	}

	if (oddmr_data->primary_data->dbi_state != ODDMR_INVALID) {
		if(oddmr_data->primary_data->dbi_state >= ODDMR_INIT_DONE){
			DDPMSG("%s dbi already inited, state %d\n",__func__, oddmr_data->primary_data->dmr_state);
			return 0;
		}

		ODDMRFLOW_LOG("dbi can not init, state %d\n", oddmr_data->primary_data->dmr_state);
		return -1;
	}
	if (oddmr_data->dbi_enable > 0) {
		ODDMRFLOW_LOG("dbi can not init when running\n");
		return -1;
	}

	if(!cfg_info){
		ODDMRFLOW_LOG("dbi config info is NULL\n");
		return -1;
	}

	mutex_lock(&oddmr_data->primary_data->dbi_data_lock);
	dbi_cfg_data =	&oddmr_data->primary_data->dbi_cfg_info;
	dbi_cfg_data_tb1 = &oddmr_data->primary_data->dbi_cfg_info_tb1;
	memcpy(dbi_cfg_data, cfg_info, sizeof(struct mtk_drm_dbi_cfg_info));

	if (dbi_cfg_data->basic_info.panel_id_len > 16) {
		mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
		PCPR_ERR("panelid len %d invalid!\n", dbi_cfg_data->basic_info.panel_id_len);
		return -1;
	}
	/*match panel id */
	expect_panel_id.len = dbi_cfg_data->basic_info.panel_id_len;
	if(expect_panel_id.len)
		memcpy(expect_panel_id.data, dbi_cfg_data->basic_info.panel_id, expect_panel_id.len);
	if (!mtk_oddmr_match_panelid(&oddmr_data->primary_data->panelid, &expect_panel_id)) {
		mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
		ODDMRFLOW_LOG("panelid does not match\n");
		return -1;
	}

	dbi_cfg_data_tb1->static_cfg.reg_num = dbi_cfg_data->static_cfg.reg_num;
	dbi_cfg_data_tb1->fps_dbv_node.FPS_num = dbi_cfg_data->fps_dbv_node.FPS_num;
	dbi_cfg_data_tb1->fps_dbv_node.DBV_num = dbi_cfg_data->fps_dbv_node.DBV_num;
	dbi_cfg_data_tb1->fps_dbv_node.DC_flag = dbi_cfg_data->fps_dbv_node.DC_flag;
	dbi_cfg_data_tb1->fps_dbv_change_cfg.reg_num = dbi_cfg_data->fps_dbv_change_cfg.reg_num;

	if(dbi_cfg_data->static_cfg.reg_num) {
		size = sizeof(uint32_t) * dbi_cfg_data->static_cfg.reg_num;
		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
				__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data[index],
			dbi_cfg_data->static_cfg.reg_value, size)) {
			DDPINFO("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data->static_cfg.reg_value = (uint32_t *)data[index];
		index++;

		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data[index],
			dbi_cfg_data->static_cfg.reg_offset, size)) {
			DDPINFO("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data->static_cfg.reg_offset = (uint32_t *)data[index];
		index++;

		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data[index],
			dbi_cfg_data->static_cfg.reg_mask, size)) {
			DDPINFO("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data->static_cfg.reg_mask = (uint32_t *)data[index];
		index++;

		//for other table
		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data_tb1->static_cfg.reg_offset= (uint32_t *)data[index];
		index++;

		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data_tb1->static_cfg.reg_value= (uint32_t *)data[index];
		index++;

		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data_tb1->static_cfg.reg_mask= (uint32_t *)data[index];
		index++;
	}

	if(dbi_cfg_data->fps_dbv_node.DBV_num){
		ODDMRLOW_LOG("dbi copy dbv node: %d", dbi_cfg_data->fps_dbv_node.DBV_num);
		size = sizeof(uint32_t) * dbi_cfg_data->fps_dbv_node.DBV_num;
		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data[index],
			dbi_cfg_data->fps_dbv_node.DBV_node, size)) {
			DDPINFO("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data->fps_dbv_node.DBV_node = (uint32_t *)data[index];
		index++;

		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data_tb1->fps_dbv_node.DBV_node = (uint32_t *)data[index];
		index++;
		memcpy(dbi_cfg_data_tb1->fps_dbv_node.DBV_node,
			dbi_cfg_data->fps_dbv_node.DBV_node, size);
	}



	if(dbi_cfg_data->fps_dbv_node.FPS_num) {
		ODDMRLOW_LOG("dbi copy fps node: %d", dbi_cfg_data->fps_dbv_node.FPS_num);
		size = sizeof(uint32_t) * dbi_cfg_data->fps_dbv_node.FPS_num;
		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data[index],
			dbi_cfg_data->fps_dbv_node.FPS_node, size)) {
			DDPINFO("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data->fps_dbv_node.FPS_node = (uint32_t *)data[index];
		index++;

		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data_tb1->fps_dbv_node.FPS_node = (uint32_t *)data[index];
		index++;
		memcpy(dbi_cfg_data_tb1->fps_dbv_node.FPS_node,
			dbi_cfg_data->fps_dbv_node.FPS_node, size);
	}

	if(dbi_cfg_data->fps_dbv_node.remap_reduce_offset_num) {
		ODDMRLOW_LOG("dmr copy remap node: %d", dbi_cfg_data->fps_dbv_node.remap_reduce_offset_num);
		size = sizeof(uint32_t) * dbi_cfg_data->fps_dbv_node.remap_reduce_offset_num;
		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data[index],
			dbi_cfg_data->fps_dbv_node.remap_reduce_offset_node, size)) {
			DDPINFO("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data->fps_dbv_node.remap_reduce_offset_node = (uint32_t *)data[index];
		index++;
	}

	if(dbi_cfg_data->fps_dbv_node.remap_reduce_offset_num) {
		ODDMRLOW_LOG("dmr copy remap node: %d", dbi_cfg_data->fps_dbv_node.remap_reduce_offset_num);
		size = sizeof(uint32_t) * dbi_cfg_data->fps_dbv_node.remap_reduce_offset_num;
		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data[index],
			dbi_cfg_data->fps_dbv_node.remap_reduce_offset_value, size)) {
			DDPINFO("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data->fps_dbv_node.remap_reduce_offset_value = (uint32_t *)data[index];
		index++;
	}

	if(dbi_cfg_data->fps_dbv_node.remap_dbv_gain_num) {
		ODDMRLOW_LOG("dmr copy remap dbv node: %d", dbi_cfg_data->fps_dbv_node.remap_dbv_gain_num);
		size = sizeof(uint32_t) * dbi_cfg_data->fps_dbv_node.remap_dbv_gain_num;
		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data[index],
			dbi_cfg_data->fps_dbv_node.remap_dbv_gain_node, size)) {
			DDPINFO("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data->fps_dbv_node.remap_dbv_gain_node = (uint32_t *)data[index];
		index++;
	}

	if(dbi_cfg_data->fps_dbv_node.remap_dbv_gain_num) {
		ODDMRLOW_LOG("dmr copy remap dbv node: %d", dbi_cfg_data->fps_dbv_node.remap_dbv_gain_num);
		size = sizeof(uint32_t) * dbi_cfg_data->fps_dbv_node.remap_dbv_gain_num;
		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data[index],
			dbi_cfg_data->fps_dbv_node.remap_dbv_gain_value, size)) {
			DDPINFO("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data->fps_dbv_node.remap_dbv_gain_value = (uint32_t *)data[index];
		index++;
	}

	if(dbi_cfg_data->fps_dbv_change_cfg.reg_num){
		ODDMRLOW_LOG("dmr copy fps_dbv_change_cfg: %d", dbi_cfg_data->fps_dbv_change_cfg.reg_num);
		size = sizeof(uint32_t) * dbi_cfg_data->fps_dbv_change_cfg.reg_num;
		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data[index],
			dbi_cfg_data->fps_dbv_change_cfg.reg_offset, size)) {
			DDPINFO("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data->fps_dbv_change_cfg.reg_offset = (uint32_t *)data[index];
		index++;

		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data[index],
			dbi_cfg_data->fps_dbv_change_cfg.reg_mask, size)) {
			DDPINFO("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data->fps_dbv_change_cfg.reg_mask = (uint32_t *)data[index];
		index++;

		size = sizeof(uint32_t) * dbi_cfg_data->fps_dbv_node.FPS_num
			* dbi_cfg_data->fps_dbv_node.DBV_num * dbi_cfg_data->fps_dbv_change_cfg.reg_num;
		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}

		if (dbi_cfg_data->fps_dbv_node.DC_flag) {
			if (copy_from_user(data[index], dbi_cfg_data->fps_dbv_change_cfg.reg_DC_value, size)) {
				DDPINFO("%s:%d, copy_from_user fail\n", __func__, __LINE__);
				goto fail;
			}
			dbi_cfg_data->fps_dbv_change_cfg.reg_DC_value= (uint32_t *)data[index];
		}else{
			if (copy_from_user(data[index], dbi_cfg_data->fps_dbv_change_cfg.reg_value, size)) {
				DDPINFO("%s:%d, copy_from_user fail\n", __func__, __LINE__);
				goto fail;
			}
			dbi_cfg_data->fps_dbv_change_cfg.reg_value= (uint32_t *)data[index];
		}
		index++;

		//for other table
		size = sizeof(uint32_t) * dbi_cfg_data->fps_dbv_change_cfg.reg_num;
		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data_tb1->fps_dbv_change_cfg.reg_offset = (uint32_t *)data[index];
		index++;

		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data_tb1->fps_dbv_change_cfg.reg_mask= (uint32_t *)data[index];
		index++;

		size = sizeof(uint32_t) * dbi_cfg_data->fps_dbv_node.FPS_num
			* dbi_cfg_data->fps_dbv_node.DBV_num * dbi_cfg_data->fps_dbv_change_cfg.reg_num;
		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (dbi_cfg_data->fps_dbv_node.DC_flag)
			dbi_cfg_data_tb1->fps_dbv_change_cfg.reg_DC_value= (uint32_t *)data[index];
		else
			dbi_cfg_data_tb1->fps_dbv_change_cfg.reg_value= (uint32_t *)data[index];
		index++;

		size = sizeof(uint32_t) * dbi_cfg_data->dbv_change_cfg.reg_num;
		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
				__func__, __LINE__);
			goto fail;
		}
		memset(data[index], 0, size);
		oddmr_data->dbi_data.dbv_change_cfg_nomask.reg_offset = (uint32_t *)data[index];
		index++;
		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
				__func__, __LINE__);
			goto fail;
		}
		memset(data[index], 0, size);
		oddmr_data->dbi_data.dbv_change_cfg_nomask.reg_value = (uint32_t *)data[index];
		index++;
	}

	if(dbi_cfg_data->dbv_node.DBV_num) {
		ODDMRLOW_LOG("dbi copy dbv node: %d", dbi_cfg_data->dbv_node.DBV_num);
		size = sizeof(uint32_t) * dbi_cfg_data->dbv_node.DBV_num;
		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data[index],
			dbi_cfg_data->dbv_node.DBV_node, size)) {
			DDPINFO("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data->dbv_node.DBV_node= (uint32_t *)data[index];
		index++;
	}

	if(dbi_cfg_data->dbv_change_cfg.reg_num) {
		ODDMRLOW_LOG("dbi copy dbv chg cfg num: %d", dbi_cfg_data->dbv_change_cfg.reg_num);
		size = sizeof(uint32_t) * dbi_cfg_data->dbv_change_cfg.reg_num;
		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data[index],
			dbi_cfg_data->dbv_change_cfg.reg_offset, size)) {
			DDPINFO("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data->dbv_change_cfg.reg_offset= (uint32_t *)data[index];
		index++;

		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data[index],
			dbi_cfg_data->dbv_change_cfg.reg_mask, size)) {
			DDPINFO("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data->dbv_change_cfg.reg_mask= (uint32_t *)data[index];
		index++;

		size = sizeof(uint32_t) * dbi_cfg_data->dbv_change_cfg.reg_num * dbi_cfg_data->dbv_node.DBV_num;

		data[index] = vmalloc(size);
		if (!data[index]) {
			DDPINFO("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data[index],
			dbi_cfg_data->dbv_change_cfg.reg_value, size)) {
			DDPINFO("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data->dbv_change_cfg.reg_value= (uint32_t *)data[index];
		index++;
	}

	if(dbi_cfg_data->remap_param.remap_dbv_targetcode_curve.num) {
		size = sizeof(uint32_t) * dbi_cfg_data->remap_param.remap_dbv_targetcode_curve.num;
		data[index] = vmalloc(size);
		if (!data[index]) {
			PCPR_ERR("%s:%d dbi count init fail\n", __func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data[index],
			dbi_cfg_data->remap_param.remap_dbv_targetcode_curve.x, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data->remap_param.remap_dbv_targetcode_curve.x = (uint32_t *)data[index];
		index++;

		data[index] = vmalloc(size);
		if (!data[index]) {
			PCPR_ERR("%s:%d dbi count init fail\n", __func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data[index],
			dbi_cfg_data->remap_param.remap_dbv_targetcode_curve.y, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dbi_cfg_data->remap_param.remap_dbv_targetcode_curve.y = (uint32_t *)data[index];
		index++;
	}

	oddmr_data->dbi_data.min_block_v = dbi_cfg_data->basic_info.partial_update_scale_factor_v;
	oddmr_data->dbi_data.min_block_h = dbi_cfg_data->basic_info.partial_update_scale_factor_h;
	oddmr_data->primary_data->dbi_state = ODDMR_INIT_DONE;
	mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
	return 0;

fail:
	for (i = 0; i<ARRAY_SIZE(data); i++) {
		if (data[i])
			vfree(data[i]);

	}
	mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
	return -EFAULT;
}

int mtk_oddmr_dbi_enable(struct mtk_ddp_comp *comp, bool en)
{
	int ret = 0, enable = en;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRAPI_LOG("%d\n", enable);
	if (oddmr_data->primary_data->dbi_state < ODDMR_INIT_DONE) {
		ODDMRFLOW_LOG("can not enable, state %d\n", oddmr_data->primary_data->dbi_state);
		return -EFAULT;
	}
	if (en && oddmr_data->use_slc[DBI_SLC]) {
		int ret;

		ret = disp_oddmr_slc_request(comp, DBI_SLC);
		if (!ret)
			disp_oddmr_slc_valid(comp, DBI_SLC);
	}
	oddmr_data->dbi_enable_req = enable;
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;
		struct mtk_disp_oddmr *oddmr1_data = comp_to_oddmr(comp1);

		oddmr1_data->dbi_enable_req = enable;
	}
	atomic_set(&oddmr_data->primary_data->dbi_hrt_done, 2);
	drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, comp->mtk_crtc->base.dev);
	ret = wait_event_interruptible_timeout(g_oddmr_hrt_wq,
			atomic_read(&oddmr_data->primary_data->dbi_hrt_done) == 1, msecs_to_jiffies(200));
	if (ret <= 0) {
		atomic_set(&oddmr_data->primary_data->dbi_hrt_done, 0);
		ODDMRFLOW_LOG("enable %d repaint timeout %d\n", enable, ret);
		ret = -EAGAIN;
	}
	return ret;
}

static int mtk_dbi_scp_set_semaphore_noirq(struct mtk_ddp_comp *comp, bool lock)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	int i = 0;
	bool key = false;
	void __iomem *SPM_SEMA_AP = NULL, *SPM_SEMA_SCP = NULL;

	if (!oddmr_data->dbi_data.spm_base) {
		PCPR_ERR("%s, invalid spm base\n", __func__);
		goto fail;
	}

	SPM_SEMA_AP = oddmr_data->dbi_data.spm_base + OFST_M0_AP;
	SPM_SEMA_SCP = oddmr_data->dbi_data.spm_base + OFST_M1_SCP;

	key = ((readl(SPM_SEMA_AP) & KEY_HOLE) == KEY_HOLE);
	if (key == lock) {
		DDPINFO("%s, skip %s sema\n", __func__, lock ? "get" : "put");
		//mutex_unlock(&spm_sema_lock);
		return 1;
	}

	if (lock) {
		do {
			/* 40ms timeout */
			if (unlikely(++i > 4000))
				goto fail;
			writel(KEY_HOLE, SPM_SEMA_AP);
			udelay(10);
		} while ((readl(SPM_SEMA_AP) & KEY_HOLE) != KEY_HOLE);
	} else {
		writel(KEY_HOLE, SPM_SEMA_AP);
		do {
			/* 10ms timeout */
			if (unlikely(++i > 1000))
				goto fail;
			udelay(10);
		} while (readl(SPM_SEMA_AP) & KEY_HOLE);
	}

	return 1;
fail:
	PCPR_ERR("%s: %s sema:0x%lx/0x%lx fail(0x%x), retry:%d\n",
		__func__, lock ? "get" : "put", (unsigned long)SPM_SEMA_AP,
		(unsigned long)SPM_SEMA_SCP, readl(SPM_SEMA_AP), i);
	return 0;
}

unsigned int mtk_oddmr_get_dbi_hw_enable(struct mtk_drm_crtc *mtk_crtc)
{
	struct mtk_ddp_comp *comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ODDMR, 0);
	struct mtk_disp_oddmr *oddmr_data;

	if (!comp)
		return 0;
	oddmr_data = comp_to_oddmr(comp);
	return oddmr_data->dbi_enable;
}

unsigned int mtk_oddmr_get_dbi_init_done(struct mtk_drm_crtc *mtk_crtc)
{
	struct mtk_ddp_comp *comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ODDMR, 0);
	struct mtk_disp_oddmr *oddmr_data;

	if (!comp)
		return 0;
	oddmr_data = comp_to_oddmr(comp);
	return oddmr_data->primary_data->dbi_state >= ODDMR_INIT_DONE;
}

void mtk_oddmr_dbi_trigger_ir_drop(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, uint32_t height)
{
	cmdq_pkt_write(handle, comp->cmdq_base,
		comp->regs_pa + REG_DBI_IR_DROP_EN, 1, ~0);
	mtk_oddmr_write(comp, height + 1,
			MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_VSIZE, handle);
}

void mtk_oddmr_dbi_read_ir_drop(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle)
{
	uint32_t value = 0, mask = 0;

	GCE_COND_DECLARE;
	struct cmdq_operand lop, rop;
	const u16 var1 = CMDQ_THR_SPR_IDX2;
	const u16 var2 = 0;

	GCE_COND_ASSIGN(handle, CMDQ_THR_SPR_IDX1, CMDQ_GPR_R07);
	/* get dbi status */
	lop.reg = true;
	lop.idx = var1;
	rop.reg = false;
	rop.value = 1;

	cmdq_pkt_read(handle, NULL, comp->regs_pa + REG_DBI_IR_DROP_EN, var1);
	cmdq_pkt_logic_command(handle, CMDQ_LOGIC_AND, var1, &lop, &rop);
	lop.reg = true;
	lop.idx = var1;
	rop.reg = false;
	rop.idx = var2;
	rop.value = 1;
	GCE_IF(lop, R_CMDQ_EQUAL, rop);
	/* condition true: DBI enabled, enable dbi ddren */

	cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + REG_DBI_IR_DROP_STST_FORCE_UPDATE, 1, ~0);

	cmdq_pkt_mem_move(handle, NULL,
		comp->regs_pa + REG_DBI_IR_DROP_STST_ACC_R,
		mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_STAT_R),
		CMDQ_THR_SPR_IDX3);
	cmdq_pkt_mem_move(handle, NULL,
		comp->regs_pa + REG_DBI_IR_DROP_STST_ACC_G,
		mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_STAT_G),
		CMDQ_THR_SPR_IDX3);
	cmdq_pkt_mem_move(handle, NULL,
		comp->regs_pa + REG_DBI_IR_DROP_STST_ACC_B,
		mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_STAT_B),
		CMDQ_THR_SPR_IDX3);
	cmdq_pkt_mem_move(handle, NULL,
		comp->regs_pa + REG_DBI_IR_DROP_STST_SQUA_ACC_R_0,
		mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_SQUA_R_0),
		CMDQ_THR_SPR_IDX3);
	cmdq_pkt_mem_move(handle, NULL,
		comp->regs_pa + REG_DBI_IR_DROP_STST_SQUA_ACC_R_1,
		mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_SQUA_R_1),
		CMDQ_THR_SPR_IDX3);
	cmdq_pkt_mem_move(handle, NULL,
		comp->regs_pa + REG_DBI_IR_DROP_STST_SQUA_ACC_G_0,
		mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_SQUA_G_0),
		CMDQ_THR_SPR_IDX3);
	cmdq_pkt_mem_move(handle, NULL,
		comp->regs_pa + REG_DBI_IR_DROP_STST_SQUA_ACC_G_1,
		mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_SQUA_G_1),
		CMDQ_THR_SPR_IDX3);
	cmdq_pkt_mem_move(handle, NULL,
		comp->regs_pa + REG_DBI_IR_DROP_STST_SQUA_ACC_B_0,
		mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_SQUA_B_0),
		CMDQ_THR_SPR_IDX3);
	cmdq_pkt_mem_move(handle, NULL,
		comp->regs_pa + REG_DBI_IR_DROP_STST_SQUA_ACC_B_1,
		mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_SQUA_B_1),
		CMDQ_THR_SPR_IDX3);


	cmdq_pkt_read(handle, NULL, mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_STAT_R), var1);
	cmdq_pkt_read(handle, NULL, mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_STAT_G), CMDQ_THR_SPR_IDX3);
	lop.reg = true;
	lop.idx = var1;
	rop.reg = true;
	rop.value = CMDQ_THR_SPR_IDX3;
	cmdq_pkt_logic_command(handle, CMDQ_LOGIC_ADD, var1, &lop, &rop);
	cmdq_pkt_read(handle, NULL, mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_STAT_B), CMDQ_THR_SPR_IDX3);
	cmdq_pkt_logic_command(handle, CMDQ_LOGIC_ADD, var1, &lop, &rop);
	cmdq_pkt_read(handle, NULL, mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_SQUA_R_0), CMDQ_THR_SPR_IDX3);
	cmdq_pkt_logic_command(handle, CMDQ_LOGIC_ADD, var1, &lop, &rop);
	cmdq_pkt_read(handle, NULL, mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_SQUA_R_1), CMDQ_THR_SPR_IDX3);
	cmdq_pkt_logic_command(handle, CMDQ_LOGIC_ADD, var1, &lop, &rop);
	cmdq_pkt_read(handle, NULL, mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_SQUA_G_0), CMDQ_THR_SPR_IDX3);
	cmdq_pkt_logic_command(handle, CMDQ_LOGIC_ADD, var1, &lop, &rop);
	cmdq_pkt_read(handle, NULL, mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_SQUA_G_1), CMDQ_THR_SPR_IDX3);
	cmdq_pkt_logic_command(handle, CMDQ_LOGIC_ADD, var1, &lop, &rop);
	cmdq_pkt_read(handle, NULL, mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_SQUA_B_0), CMDQ_THR_SPR_IDX3);
	cmdq_pkt_logic_command(handle, CMDQ_LOGIC_ADD, var1, &lop, &rop);
	cmdq_pkt_read(handle, NULL, mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_SQUA_B_1), CMDQ_THR_SPR_IDX3);
	cmdq_pkt_logic_command(handle, CMDQ_LOGIC_ADD, var1, &lop, &rop);

	cmdq_pkt_write_indriect(handle, comp->cmdq_base,
		mtk_get_gce_backup_slot_pa(comp->mtk_crtc,
		DISP_SLOT_DBI_IR_DROP_CHECK_SUM), var1, ~0);

	cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + REG_DBI_IR_DROP_STST_CLEAR, 1, ~0);
	cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + REG_DBI_IR_DROP_EN, 0, ~0);

	lop.reg = true;
	lop.idx = var1;
	rop.reg = false;
	rop.value = 1;
	cmdq_pkt_read(handle, NULL, comp->regs_pa + MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_VSIZE, var1);
	cmdq_pkt_logic_command(handle, CMDQ_LOGIC_SUBTRACT, var1, &lop, &rop);
	cmdq_pkt_write_indriect(handle, comp->cmdq_base,
			comp->regs_pa + MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_VSIZE, var1, ~0);
	GCE_FI;
}

int mtk_oddmr_get_dbi_enable(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	ODDMRLOW_LOG("dbi_enable %d\n", oddmr_data->dbi_enable);
	return oddmr_data->dbi_enable;
}

static int mtk_oddmr_dbi_copy_static_cfg(struct mtk_drm_dbi_static_cfg *static_cfg,
	struct mtk_drm_dbi_cfg_info *dbi_bin_struct)
{
	int size = sizeof(uint32_t) * static_cfg->reg_num;

	if (copy_from_user(dbi_bin_struct->static_cfg.reg_value,
		static_cfg->reg_value, size)) {
		PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
		return -1;
	}
	if (copy_from_user(dbi_bin_struct->static_cfg.reg_offset,
		static_cfg->reg_offset, size)) {
		PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
		return -1;
	}
	if (copy_from_user(dbi_bin_struct->static_cfg.reg_mask,
		static_cfg->reg_mask, size)) {
		PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
		return -1;
	}
	return 0;
}

static int mtk_oddmr_dbi_copy_chg_cfg(struct mtk_drm_dbi_fps_dbv_change_cfg *change_cfg,
	struct mtk_drm_dbi_cfg_info *dbi_bin_struct)
{
	int size = sizeof(uint32_t) * change_cfg->reg_num;

	if (copy_from_user(dbi_bin_struct->fps_dbv_change_cfg.reg_value,
		change_cfg->reg_value, size)) {
		PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
		return -1;
	}
	if (copy_from_user(dbi_bin_struct->fps_dbv_change_cfg.reg_offset,
		change_cfg->reg_offset, size)) {
		PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
		return -1;
	}
	if (copy_from_user(dbi_bin_struct->fps_dbv_change_cfg.reg_mask,
		change_cfg->reg_mask, size)) {
		PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
		return -1;
	}

	size = sizeof(uint32_t) * dbi_bin_struct->fps_dbv_node.FPS_num
		* dbi_bin_struct->fps_dbv_node.DBV_num * dbi_bin_struct->fps_dbv_change_cfg.reg_num;

	if (dbi_bin_struct->fps_dbv_node.DC_flag) {
		if (copy_from_user(dbi_bin_struct->fps_dbv_change_cfg.reg_DC_value,
			change_cfg->reg_DC_value, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			return -1;
		}
	} else {
		if (copy_from_user(dbi_bin_struct->fps_dbv_change_cfg.reg_value,
			change_cfg->reg_value, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			return -1;
		}
	}
	return 0;
}

static unsigned int mtk_oddmr_dbi_block_v(struct mtk_drm_dbi_cfg_info *dbi_bin_struct)
{
	unsigned int ret = 0;
	int i;

	for (i = 0; i < dbi_bin_struct->static_cfg.reg_num; i++) {
		if((dbi_bin_struct->static_cfg.reg_offset[i] == 0x10714)
			&& (dbi_bin_struct->static_cfg.reg_mask[i] == 0xf))
			ret = dbi_bin_struct->static_cfg.reg_value[i];
	}
	return ret;
}

static unsigned int mtk_oddmr_dbi_block_h(struct mtk_drm_dbi_cfg_info *dbi_bin_struct)
{
	unsigned int ret = 0;
	int i;

	for (i = 0; i < dbi_bin_struct->static_cfg.reg_num; i++) {
		if((dbi_bin_struct->static_cfg.reg_offset[i] == 0x10710)
			&& (dbi_bin_struct->static_cfg.reg_mask[i] == 0xf))
			ret = dbi_bin_struct->static_cfg.reg_value[i];
	}
	return ret;
}

static inline struct mtk_drm_gem_obj *mtk_oddmr_dbi_load_buffer(struct drm_crtc *crtc,
	size_t size, size_t copy_size, void *addr, bool secu)
{
	struct mtk_drm_gem_obj *gem;
	char *ptr;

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
	DDPMSG("%s gem create %p iommu %llx buffer size %lu, copy size %lu\n", __func__,
		gem->kvaddr, gem->dma_addr, size, copy_size);

	if ((addr != NULL) && (!secu)) {
		memcpy(gem->kvaddr, addr, copy_size);
		ptr = (char *)gem->kvaddr;
		memset(ptr + copy_size, 0, size-copy_size);
	}

	/* if demura and dbi opened at the same time need combine */

	return gem;
}

void kernel_dbi_table_update(struct mtk_ddp_comp *comp, struct bitstream_buffer *ret_drm_data)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_dbi_cfg_info *dbi_bin_struct = &oddmr_data->primary_data->dbi_cfg_info;
	struct mtk_drm_dbi_cfg_info *dbi_bin_struct_tb1 = &oddmr_data->primary_data->dbi_cfg_info_tb1;
	int h_bit_cnt = ((dbi_bin_struct->basic_info.catch_bit + dbi_bin_struct->basic_info.blank_bit)
		* dbi_bin_struct->basic_info.h_num);
	int stuff_bit = 128 - (h_bit_cnt % 128);
	int use_byte = (h_bit_cnt + stuff_bit)*dbi_bin_struct->basic_info.v_num / 8;
	struct bitstream_buffer dbi_table_real;
	struct bitstream_buffer *dbi_table = &dbi_table_real;
	static int first_update;
	int line_stuff_bit;
	const int catch_once = 32;
	int catch_bit;

	init_buffer(dbi_table, use_byte);
	init_read(ret_drm_data);

	for (int y = 0; y < dbi_bin_struct->basic_info.v_num; y++) {
		for (int x = 0; x < dbi_bin_struct->basic_info.h_num; x++) {
			catch_bit = dbi_bin_struct->basic_info.catch_bit;
			while(catch_bit > 0) {
				if(catch_bit > catch_once)
					put_buffer(dbi_table, get_buffer(ret_drm_data, catch_once), catch_once);
				else
					put_buffer(dbi_table, get_buffer(ret_drm_data, catch_bit), catch_bit);
				catch_bit -= catch_once;
			}
			put_buffer(dbi_table, 0, dbi_bin_struct->basic_info.blank_bit);
		}
		line_stuff_bit = dbi_table->used_bit % 128;
		if (line_stuff_bit != 0)
			put_buffer(dbi_table, 0, (128-line_stuff_bit));
	}

	for (int i = 0; i < dbi_table->used_entry; i++)
		dbi_table->_buffer[i] = _reverse(dbi_table->_buffer[i]);

	if(!first_update) {
		first_update++;
		oddmr_data->dbi_data.dbi_table[0]=mtk_oddmr_load_buffer(
				&comp->mtk_crtc->base, dbi_table->used_entry, dbi_table->_buffer, false);
		oddmr_data->dbi_data.dbi_table[1]=mtk_oddmr_load_buffer(
				&comp->mtk_crtc->base, dbi_table->used_entry, dbi_table->_buffer, false);

		if(mtk_oddmr_dbi_copy_static_cfg(&ret_drm_data->static_cfg, dbi_bin_struct)) {
			DDPMSG("%s:%d,copy_from_user fail\n", __func__, __LINE__);
			goto final;
		}
		if(mtk_oddmr_dbi_copy_static_cfg(&ret_drm_data->static_cfg, dbi_bin_struct_tb1)) {
			DDPMSG("%s:%d,copy_from_user fail\n", __func__, __LINE__);
			goto final;
		}
		if(mtk_oddmr_dbi_copy_chg_cfg(&ret_drm_data->fps_dbv_change_cfg, dbi_bin_struct)) {
			DDPMSG("%s:%d,copy_from_user fail\n", __func__, __LINE__);
			goto final;
		}
		if(mtk_oddmr_dbi_copy_chg_cfg(&ret_drm_data->fps_dbv_change_cfg, dbi_bin_struct_tb1)) {
			DDPMSG("%s:%d,copy_from_user fail\n", __func__, __LINE__);
			goto final;
		}

		atomic_set(&oddmr_data->dbi_data.update_table_done, 1);
		atomic_set(&oddmr_data->dbi_data.cur_table_idx, 0);
		atomic_set(&oddmr_data->dbi_data.update_table_idx, 0);
		oddmr_data->dbi_data.table_size =  dbi_table->used_entry;

	} else {
		mutex_lock(&oddmr_data->primary_data->dbi_data_lock);
		if(atomic_read(&oddmr_data->dbi_data.cur_table_idx)) {
			if(mtk_oddmr_dbi_copy_static_cfg(&ret_drm_data->static_cfg, dbi_bin_struct)) {
				DDPMSG("%s:%d,copy_from_user fail\n", __func__, __LINE__);
				mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
				goto final;
			}
			if(mtk_oddmr_dbi_copy_chg_cfg(&ret_drm_data->fps_dbv_change_cfg, dbi_bin_struct)) {
				DDPMSG("%s:%d,copy_from_user fail\n", __func__, __LINE__);
				mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
				goto final;
			}
			memcpy(oddmr_data->dbi_data.dbi_table[0]->kvaddr, dbi_table->_buffer, dbi_table->used_entry);
			atomic_set(&oddmr_data->dbi_data.update_table_idx, 0);
		} else {
			if(mtk_oddmr_dbi_copy_static_cfg(&ret_drm_data->static_cfg, dbi_bin_struct_tb1)) {
				DDPMSG("%s:%d,copy_from_user fail\n", __func__, __LINE__);
				mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
				goto final;
			}
			if(mtk_oddmr_dbi_copy_chg_cfg(&ret_drm_data->fps_dbv_change_cfg, dbi_bin_struct_tb1)) {
				DDPMSG("%s:%d,copy_from_user fail\n", __func__, __LINE__);
				mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
				goto final;
			}
			memcpy(oddmr_data->dbi_data.dbi_table[1]->kvaddr, dbi_table->_buffer, dbi_table->used_entry);
			atomic_set(&oddmr_data->dbi_data.update_table_idx, 1);
		}
		mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
	}
final:
	free_buffer(dbi_table);
	return;
}

void kernel_dbi_table_update_V2(struct mtk_ddp_comp *comp, struct bitstream_buffer *ret_drm_data)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_dbi_cfg_info *dbi_bin_struct = &oddmr_data->primary_data->dbi_cfg_info;
	struct mtk_drm_dbi_cfg_info *dbi_bin_struct_tb1 = &oddmr_data->primary_data->dbi_cfg_info_tb1;
	static int first_update;
	unsigned int block_v, block_h;

	if(!first_update) {
		first_update++;
		oddmr_data->dbi_data.dbi_table[0]=mtk_oddmr_load_buffer(
			&comp->mtk_crtc->base, ret_drm_data->used_entry, ret_drm_data->_buffer, false);
		oddmr_data->dbi_data.dbi_table[1]=mtk_oddmr_load_buffer(
			&comp->mtk_crtc->base, ret_drm_data->used_entry, ret_drm_data->_buffer, false);

		if(mtk_oddmr_dbi_copy_static_cfg(&ret_drm_data->static_cfg, dbi_bin_struct)) {
			DDPMSG("%s:%d,copy_from_user fail\n", __func__, __LINE__);
			return;
		}
		if(mtk_oddmr_dbi_copy_static_cfg(&ret_drm_data->static_cfg, dbi_bin_struct_tb1)) {
			DDPMSG("%s:%d,copy_from_user fail\n", __func__, __LINE__);
			return;
		}
		if(mtk_oddmr_dbi_copy_chg_cfg(&ret_drm_data->fps_dbv_change_cfg, dbi_bin_struct)) {
			DDPMSG("%s:%d,copy_from_user fail\n", __func__, __LINE__);
			return;
		}
		if(mtk_oddmr_dbi_copy_chg_cfg(&ret_drm_data->fps_dbv_change_cfg, dbi_bin_struct_tb1)) {
			DDPMSG("%s:%d,copy_from_user fail\n", __func__, __LINE__);
			return;
		}

		block_h = mtk_oddmr_dbi_block_h(dbi_bin_struct);
		block_v = mtk_oddmr_dbi_block_v(dbi_bin_struct);

		atomic_set(&oddmr_data->dbi_data.update_table_done, 1);
		atomic_set(&oddmr_data->dbi_data.cur_table_idx, 0);
		atomic_set(&oddmr_data->dbi_data.update_table_idx, 0);
		oddmr_data->dbi_data.table_size =  ret_drm_data->used_entry;
		oddmr_data->dbi_data.dbi_table_size[0] = ret_drm_data->used_entry;
		oddmr_data->dbi_data.dbi_table_size[1] = ret_drm_data->used_entry;
		oddmr_data->dbi_data.dbi_table_block_h[0] = block_h;
		oddmr_data->dbi_data.dbi_table_block_h[1] = block_h;
		oddmr_data->dbi_data.dbi_table_block_v[0] = block_v;
		oddmr_data->dbi_data.dbi_table_block_v[1] = block_v;
		oddmr_data->primary_data->dbi_cfg_info.basic_info.partial_update_scale_factor_h = block_h;
		oddmr_data->primary_data->dbi_cfg_info.basic_info.partial_update_scale_factor_v = block_v;
	} else {
		mutex_lock(&oddmr_data->primary_data->dbi_data_lock);
		if(atomic_read(&oddmr_data->dbi_data.cur_table_idx)) {
			if(mtk_oddmr_dbi_copy_static_cfg(&ret_drm_data->static_cfg, dbi_bin_struct)) {
				DDPMSG("%s:%d,copy_from_user fail\n", __func__, __LINE__);
				mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
				return;
			}
			if(mtk_oddmr_dbi_copy_chg_cfg(&ret_drm_data->fps_dbv_change_cfg, dbi_bin_struct)) {
				DDPMSG("%s:%d,copy_from_user fail\n", __func__, __LINE__);
				mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
				return;
			}
			block_h = mtk_oddmr_dbi_block_h(dbi_bin_struct);
			block_v = mtk_oddmr_dbi_block_v(dbi_bin_struct);
			if (ret_drm_data->used_entry != oddmr_data->dbi_data.dbi_table_size[0]) {
				mtk_drm_gem_free_object(&oddmr_data->dbi_data.dbi_table[0]->base);
				oddmr_data->dbi_data.dbi_table[0]=mtk_oddmr_load_buffer(
					&comp->mtk_crtc->base, ret_drm_data->used_entry,
					ret_drm_data->_buffer, false);
				oddmr_data->dbi_data.dbi_table_block_h[0] = block_h;
				oddmr_data->dbi_data.dbi_table_block_v[0] = block_v;
				oddmr_data->dbi_data.dbi_table_size[0] = ret_drm_data->used_entry;
			} else
				memcpy(oddmr_data->dbi_data.dbi_table[0]->kvaddr,
					ret_drm_data->_buffer, ret_drm_data->used_entry);
			atomic_set(&oddmr_data->dbi_data.update_table_idx, 0);
		} else {
			if(mtk_oddmr_dbi_copy_static_cfg(&ret_drm_data->static_cfg, dbi_bin_struct_tb1)) {
				DDPMSG("%s:%d,copy_from_user fail\n", __func__, __LINE__);
				mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
				return;
			}
			if(mtk_oddmr_dbi_copy_chg_cfg(&ret_drm_data->fps_dbv_change_cfg, dbi_bin_struct_tb1)) {
				DDPMSG("%s:%d,copy_from_user fail\n", __func__, __LINE__);
				mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
				return;
			}
			block_h = mtk_oddmr_dbi_block_h(dbi_bin_struct_tb1);
			block_v = mtk_oddmr_dbi_block_v(dbi_bin_struct_tb1);

			if (ret_drm_data->used_entry != oddmr_data->dbi_data.dbi_table_size[1]) {
				mtk_drm_gem_free_object(&oddmr_data->dbi_data.dbi_table[1]->base);
				oddmr_data->dbi_data.dbi_table[1]=mtk_oddmr_load_buffer(
					&comp->mtk_crtc->base, ret_drm_data->used_entry,
					ret_drm_data->_buffer, false);
				oddmr_data->dbi_data.dbi_table_block_h[1] = block_h;
				oddmr_data->dbi_data.dbi_table_block_v[1] = block_v;
				oddmr_data->dbi_data.dbi_table_size[1] = ret_drm_data->used_entry;
			} else
				memcpy(oddmr_data->dbi_data.dbi_table[1]->kvaddr,
					ret_drm_data->_buffer, ret_drm_data->used_entry);
			atomic_set(&oddmr_data->dbi_data.update_table_idx, 1);
		}
		mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
	}
}

void kernel_dbi_table_update_V3(struct mtk_ddp_comp *comp, struct mtk_dbi_alg_comp_hw_param *data)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_dbi_cfg_info *dbi_bin_struct = &oddmr_data->primary_data->dbi_cfg_info;
	struct mtk_drm_dbi_cfg_info *dbi_bin_struct_tb1 = &oddmr_data->primary_data->dbi_cfg_info_tb1;
	static int first_update;
	unsigned int block_v, block_h;
	struct mtk_dbi_alg_comp_hw_param *hw_param = data;
	unsigned int size;
	void *ptr = NULL;
	void *ptr_t = NULL;
	unsigned int panel_height = dbi_bin_struct->basic_info.panel_height;

	size = hw_param->dram_table.used_entry;
	ptr = vmalloc(size);
	if (!ptr) {
		PCPR_ERR("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
		return;
	}

	if (copy_from_user(ptr,
		hw_param->dram_table._buffer, size)) {
		PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
		goto exit;
	}
	hw_param->dram_table._buffer = ptr;

	if(!first_update) {
		first_update++;
		if(hw_param->table_format == DBI_COMP_TABLE_COMPRESSION) {
			oddmr_data->dbi_data.used_entry[0] = hw_param->dram_table.used_entry;
			oddmr_data->dbi_data.used_entry[1] = hw_param->dram_table.used_entry;
			oddmr_data->dbi_data.curr_used_entry = hw_param->dram_table.used_entry;
			oddmr_data->dbi_data.dbi_table[0]=mtk_oddmr_dbi_load_buffer(
				&comp->mtk_crtc->base, hw_param->dram_table.used_entry+4096*2,
				hw_param->dram_table.used_entry,
				hw_param->dram_table._buffer, false);
			oddmr_data->dbi_data.dbi_table[1]=mtk_oddmr_dbi_load_buffer(
				&comp->mtk_crtc->base, hw_param->dram_table.used_entry+4096*2,
				hw_param->dram_table.used_entry,
				hw_param->dram_table._buffer, false);
		} else {
			oddmr_data->dbi_data.dbi_table[0]=mtk_oddmr_load_buffer(
				&comp->mtk_crtc->base,
				hw_param->dram_table.used_entry,
				hw_param->dram_table._buffer, false);
			oddmr_data->dbi_data.dbi_table[1]=mtk_oddmr_load_buffer(
				&comp->mtk_crtc->base,
				hw_param->dram_table.used_entry,
				hw_param->dram_table._buffer, false);
		}

		if(mtk_oddmr_dbi_copy_static_cfg(&hw_param->static_cfg, dbi_bin_struct)) {
			PCPR_ERR("%s:%d,copy_from_user fail\n", __func__, __LINE__);
			goto exit;
		}
		if(mtk_oddmr_dbi_copy_static_cfg(&hw_param->static_cfg, dbi_bin_struct_tb1)) {
			PCPR_ERR("%s:%d,copy_from_user fail\n", __func__, __LINE__);
			goto exit;
		}
		if(mtk_oddmr_dbi_copy_chg_cfg(&hw_param->fps_dbv_change_cfg, dbi_bin_struct)) {
			PCPR_ERR("%s:%d,copy_from_user fail\n", __func__, __LINE__);
			goto exit;
		}
		if(mtk_oddmr_dbi_copy_chg_cfg(&hw_param->fps_dbv_change_cfg, dbi_bin_struct_tb1)) {
			PCPR_ERR("%s:%d,copy_from_user fail\n", __func__, __LINE__);
			goto exit;
		}
		if(hw_param->table_format == DBI_COMP_TABLE_COMPRESSION) {
			block_h = 1;
			block_v = 4;

			size = hw_param->slice_num * sizeof(uint32_t);
			ptr_t = vmalloc(size);
			if (!ptr_t) {
				PCPR_ERR("%s:%d, param buffer alloc fail\n",
					__func__, __LINE__);
				goto exit;
			}

			if (copy_from_user(ptr_t, hw_param->slice_offset, size)) {
				PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
				vfree(ptr_t);
				goto exit;
			}
			oddmr_data->dbi_data.slice_offset[0] = ptr_t;

			ptr_t = vmalloc(size);
			if (!ptr_t) {
				PCPR_ERR("%s:%d, param buffer alloc fail\n",
					__func__, __LINE__);
				goto exit;
			}
			memcpy(ptr_t, oddmr_data->dbi_data.slice_offset[0], size);
			oddmr_data->dbi_data.slice_offset[1] = ptr_t;

			ptr_t = vmalloc(size);
			if (!ptr_t) {
				PCPR_ERR("%s:%d, param buffer alloc fail\n",
					__func__, __LINE__);
				goto exit;
			}
			memcpy(ptr_t, oddmr_data->dbi_data.slice_offset[0], size);
			oddmr_data->dbi_data.curr_slice_offset = ptr_t;

			oddmr_data->dbi_data.curr_slice_num = hw_param->slice_num;
			oddmr_data->dbi_data.slice_num[0] = hw_param->slice_num;
			oddmr_data->dbi_data.slice_num[1] = hw_param->slice_num;
			oddmr_data->dbi_data.table_size =  hw_param->max_line_size * panel_height;
			oddmr_data->dbi_data.slice_height[0] = hw_param->slice_height;
			oddmr_data->dbi_data.slice_height[1] = hw_param->slice_height;
			oddmr_data->dbi_data.curr_slice_height = hw_param->slice_height;
		} else  {
			block_h = mtk_oddmr_dbi_block_h(dbi_bin_struct);
			block_v = mtk_oddmr_dbi_block_v(dbi_bin_struct);
			oddmr_data->dbi_data.table_size =  hw_param->dram_table.used_entry;
		}
		atomic_set(&oddmr_data->dbi_data.cur_table_idx, 0);
		atomic_set(&oddmr_data->dbi_data.update_table_idx, 0);
		oddmr_data->dbi_data.dbi_table_size[0] = oddmr_data->dbi_data.table_size;
		oddmr_data->dbi_data.dbi_table_size[1] = oddmr_data->dbi_data.table_size;
		oddmr_data->dbi_data.dbi_table_block_h[0] = block_h;
		oddmr_data->dbi_data.dbi_table_block_h[1] = block_h;
		oddmr_data->dbi_data.dbi_table_block_v[0] = block_v;
		oddmr_data->dbi_data.dbi_table_block_v[1] = block_v;
		oddmr_data->dbi_data.table_format[0] = hw_param->table_format;
		oddmr_data->dbi_data.table_format[1] = hw_param->table_format;
		oddmr_data->dbi_data.curr_table_format = hw_param->table_format;
		oddmr_data->primary_data->dbi_cfg_info.basic_info.partial_update_scale_factor_h = block_h;
		oddmr_data->primary_data->dbi_cfg_info.basic_info.partial_update_scale_factor_v = block_v;
		atomic_set(&oddmr_data->dbi_data.update_table_done, 1);
	} else {
		mutex_lock(&oddmr_data->primary_data->dbi_data_lock);
		if(atomic_read(&oddmr_data->dbi_data.cur_table_idx)) {
			if(mtk_oddmr_dbi_copy_static_cfg(&hw_param->static_cfg, dbi_bin_struct)) {
				PCPR_ERR("%s:%d,copy_from_user fail\n", __func__, __LINE__);
				mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
				goto exit;
			}
			if(mtk_oddmr_dbi_copy_chg_cfg(&hw_param->fps_dbv_change_cfg, dbi_bin_struct)) {
				PCPR_ERR("%s:%d,copy_from_user fail\n", __func__, __LINE__);
				mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
				goto exit;
			}

			if(hw_param->table_format == DBI_COMP_TABLE_COMPRESSION) {
				if(hw_param->dram_table.used_entry != oddmr_data->dbi_data.used_entry[0]) {
					mtk_drm_gem_free_object(&oddmr_data->dbi_data.dbi_table[0]->base);
					oddmr_data->dbi_data.dbi_table[0]=mtk_oddmr_dbi_load_buffer(
						&comp->mtk_crtc->base, hw_param->dram_table.used_entry + 4096*2,
						hw_param->dram_table.used_entry,
						hw_param->dram_table._buffer, false);
				} else
					memcpy(oddmr_data->dbi_data.dbi_table[0]->kvaddr,
						hw_param->dram_table._buffer, hw_param->dram_table.used_entry);
				oddmr_data->dbi_data.used_entry[0] = hw_param->dram_table.used_entry;
			} else{
				if (hw_param->dram_table.used_entry != oddmr_data->dbi_data.dbi_table_size[0]) {
					mtk_drm_gem_free_object(&oddmr_data->dbi_data.dbi_table[0]->base);
					oddmr_data->dbi_data.dbi_table[0]=mtk_oddmr_load_buffer(
						&comp->mtk_crtc->base, hw_param->dram_table.used_entry,
						hw_param->dram_table._buffer, false);
				} else
					memcpy(oddmr_data->dbi_data.dbi_table[0]->kvaddr,
						hw_param->dram_table._buffer, hw_param->dram_table.used_entry);
			}
			if(hw_param->table_format == DBI_COMP_TABLE_COMPRESSION){
				block_h =1;
				block_v = 4;
				size = hw_param->slice_num * sizeof(uint32_t);
				if (hw_param->slice_num != oddmr_data->dbi_data.slice_num[0]) {
					oddmr_data->dbi_data.slice_num[0] = hw_param->slice_num;
					vfree(oddmr_data->dbi_data.slice_offset[0]);
					ptr_t = vmalloc(size);
					if (!ptr_t) {
						PCPR_ERR("%s:%d, param buffer alloc fail\n",
						__func__, __LINE__);
						mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
						goto exit;
					}
					if (copy_from_user(ptr_t, hw_param->slice_offset, size)) {
						PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
						mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
						goto exit;
					}
					oddmr_data->dbi_data.slice_offset[0] = ptr_t;
				} else {
					if (copy_from_user(oddmr_data->dbi_data.slice_offset[0],
						hw_param->slice_offset, size)) {
						PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
						mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
						goto exit;
					}
				}
				oddmr_data->dbi_data.slice_num[0] = hw_param->slice_num;
				oddmr_data->dbi_data.dbi_table_size[0] = hw_param->max_line_size * panel_height;
				oddmr_data->dbi_data.table_format[0] = hw_param->table_format;
				oddmr_data->dbi_data.slice_height[0] = hw_param->slice_height;
				oddmr_data->dbi_data.dbi_table_block_h[0] = block_h;
				oddmr_data->dbi_data.dbi_table_block_v[0] = block_v;
				atomic_set(&oddmr_data->dbi_data.update_table_idx, 0);
			}else {
				block_h = mtk_oddmr_dbi_block_h(dbi_bin_struct);
				block_v = mtk_oddmr_dbi_block_v(dbi_bin_struct);
				if (hw_param->dram_table.used_entry != oddmr_data->dbi_data.dbi_table_size[0]) {
					mtk_drm_gem_free_object(&oddmr_data->dbi_data.dbi_table[0]->base);
					oddmr_data->dbi_data.dbi_table[0]=mtk_oddmr_load_buffer(
						&comp->mtk_crtc->base, hw_param->dram_table.used_entry,
						hw_param->dram_table._buffer, false);
					oddmr_data->dbi_data.dbi_table_block_h[0] = block_h;
					oddmr_data->dbi_data.dbi_table_block_v[0] = block_v;
					oddmr_data->dbi_data.dbi_table_size[0] = hw_param->dram_table.used_entry;
				} else
					memcpy(oddmr_data->dbi_data.dbi_table[0]->kvaddr,
						hw_param->dram_table._buffer, hw_param->dram_table.used_entry);
				atomic_set(&oddmr_data->dbi_data.update_table_idx, 0);
			}
		} else {
			if(mtk_oddmr_dbi_copy_static_cfg(&hw_param->static_cfg, dbi_bin_struct_tb1)) {
				DDPMSG("%s:%d,copy_from_user fail\n", __func__, __LINE__);
				mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
				return;
			}
			if(mtk_oddmr_dbi_copy_chg_cfg(&hw_param->fps_dbv_change_cfg, dbi_bin_struct_tb1)) {
				DDPMSG("%s:%d,copy_from_user fail\n", __func__, __LINE__);
				mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
				return;
			}

			if(hw_param->table_format == DBI_COMP_TABLE_COMPRESSION) {
				if(hw_param->dram_table.used_entry != oddmr_data->dbi_data.used_entry[1]) {
					mtk_drm_gem_free_object(&oddmr_data->dbi_data.dbi_table[1]->base);
					oddmr_data->dbi_data.dbi_table[1]=mtk_oddmr_dbi_load_buffer(
						&comp->mtk_crtc->base, hw_param->dram_table.used_entry + 4096*2,
						hw_param->dram_table.used_entry,
						hw_param->dram_table._buffer, false);
				} else
					memcpy(oddmr_data->dbi_data.dbi_table[1]->kvaddr,
						hw_param->dram_table._buffer, hw_param->dram_table.used_entry);
				oddmr_data->dbi_data.used_entry[1] = hw_param->dram_table.used_entry;
			} else{
				if (hw_param->dram_table.used_entry != oddmr_data->dbi_data.dbi_table_size[1]) {
					mtk_drm_gem_free_object(&oddmr_data->dbi_data.dbi_table[1]->base);
					oddmr_data->dbi_data.dbi_table[1]=mtk_oddmr_load_buffer(
						&comp->mtk_crtc->base, hw_param->dram_table.used_entry,
						hw_param->dram_table._buffer, false);
				} else
					memcpy(oddmr_data->dbi_data.dbi_table[1]->kvaddr,
						hw_param->dram_table._buffer, hw_param->dram_table.used_entry);
			}
			if(hw_param->table_format == DBI_COMP_TABLE_COMPRESSION){
				block_h =1;
				block_v = 4;
				size = hw_param->slice_num * sizeof(uint32_t);
				if (hw_param->slice_num != oddmr_data->dbi_data.slice_num[1]) {
					oddmr_data->dbi_data.slice_num[1] = hw_param->slice_num;
					vfree(oddmr_data->dbi_data.slice_offset[1]);
					ptr_t = vmalloc(size);
					if (!ptr_t) {
						PCPR_ERR("%s:%d, param buffer alloc fail\n",
						__func__, __LINE__);
						mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
						goto exit;
					}
					if (copy_from_user(ptr_t, hw_param->slice_offset, size)) {
						PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
						mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
						goto exit;
					}
					oddmr_data->dbi_data.slice_offset[1] = ptr_t;
				} else {
					if (copy_from_user(oddmr_data->dbi_data.slice_offset[1],
						hw_param->slice_offset, size)) {
						PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
						mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
						goto exit;
					}
				}

				oddmr_data->dbi_data.slice_num[1] = hw_param->slice_num;
				oddmr_data->dbi_data.dbi_table_size[1] = hw_param->max_line_size * panel_height;
				oddmr_data->dbi_data.table_format[1] = hw_param->table_format;
				oddmr_data->dbi_data.slice_height[1] = hw_param->slice_height;
				oddmr_data->dbi_data.dbi_table_block_h[1] = block_h;
				oddmr_data->dbi_data.dbi_table_block_v[1] = block_v;

				atomic_set(&oddmr_data->dbi_data.update_table_idx, 1);
			} else  {
				block_h = mtk_oddmr_dbi_block_h(dbi_bin_struct_tb1);
				block_v = mtk_oddmr_dbi_block_v(dbi_bin_struct_tb1);

				if (hw_param->dram_table.used_entry != oddmr_data->dbi_data.dbi_table_size[1]) {
					mtk_drm_gem_free_object(&oddmr_data->dbi_data.dbi_table[1]->base);
					oddmr_data->dbi_data.dbi_table[1]=mtk_oddmr_load_buffer(
						&comp->mtk_crtc->base, hw_param->dram_table.used_entry,
						hw_param->dram_table._buffer, false);
					oddmr_data->dbi_data.dbi_table_block_h[1] = block_h;
					oddmr_data->dbi_data.dbi_table_block_v[1] = block_v;
					oddmr_data->dbi_data.dbi_table_size[1] =hw_param->dram_table.used_entry;
				} else
					memcpy(oddmr_data->dbi_data.dbi_table[1]->kvaddr,
						hw_param->dram_table._buffer, hw_param->dram_table.used_entry);
				atomic_set(&oddmr_data->dbi_data.update_table_idx, 1);
			}
		}
		mutex_unlock(&oddmr_data->primary_data->dbi_data_lock);
	}
exit:
	if (ptr)
		vfree(ptr);
}

int mtk_oddmr_dbi_get_scp_lifecycle(struct mtk_ddp_comp *comp, void *params)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

#if !IS_ENABLED(CONFIG_MTK_TINYSYS_SCP_CM4_SUPPORT)
	DDPMSG("%s, %lx\n", __func__, (unsigned long)(oddmr_data->dbi_data.spm_base));
	DDPMSG("%s, %lx\n", __func__, (unsigned long)(oddmr_data->dbi_data.scp_lifecycle));
	DDPMSG("%s, %lx\n", __func__, (unsigned long)(oddmr_data->dbi_data.scp_lifecycle_size));
	DDPMSG("%s, %lx\n", __func__, (unsigned long)(oddmr_data->dbi_data.support_scp));
	if(!oddmr_data->dbi_data.scp_lifecycle_size){
		DDPMSG("%s, scp_lifecycle_size is null\n", __func__);
		return -1;
	}
	if(!get_mem_virt) {
		DDPMSG("%s, get_mem_virt is null\n", __func__);
		return -1;
	}
	if(mtk_dbi_scp_set_semaphore_noirq(comp, 1)) {
		DDPMSG("%s, get semaphore\n", __func__);
		oddmr_data->dbi_data.scp_lifecycle =
			(void *)(share_lifecycle_offset + get_mem_virt(SCP_DBI_MEM_ID));
		DDPMSG("%s, get semaphore %lx\n", __func__, (unsigned long)(*((void **)params)));
		if (copy_to_user(*((void **)params),
			oddmr_data->dbi_data.scp_lifecycle, oddmr_data->dbi_data.scp_lifecycle_size)) {
			PCPR_ERR("%s:%d, copy_to_user fail\n", __func__, __LINE__);
			mtk_dbi_scp_set_semaphore_noirq(comp, 0);
			return -1;
		}
		memset(oddmr_data->dbi_data.scp_lifecycle, 0,oddmr_data->dbi_data.scp_lifecycle_size);
		mtk_dbi_scp_set_semaphore_noirq(comp, 0);
	} else {
		DDPMSG("%s, get semaphore fail\n", __func__);
		return -1;
	}
	return 0;
#else
	return -1;
#endif
}

bool mtk_drm_dbi_backup(struct drm_crtc *crtc, void *get_phys, void *get_virt,
	void *get_size, unsigned int curr_bl, unsigned int curr_fps, int curr_temp)
{
#if !IS_ENABLED(CONFIG_MTK_TINYSYS_SCP_CM4_SUPPORT)
	struct iommu_domain *domain;
	int ret = 0;
	get_mem_phys = get_phys;
	get_mem_virt = get_virt;
	get_mem_size = get_size;
	struct mtk_drm_dbi_share_info *share_mem;
	unsigned int width, height, scale_factor_h, scale_factor_v;
	unsigned int *tmp_addr;
	unsigned int *tmp_addr1;
	unsigned int i;
	static bool mem_maped;
	static bool mem_init;
	unsigned int map_size;
	struct mtk_drm_crtc *mtk_crtc = NULL;
	struct mtk_ddp_comp *comp = NULL;
	struct mtk_disp_oddmr *oddmr_data;
	struct dbi_count_block_info block;
	unsigned int size;

	if (!crtc)
		return false;
	mtk_crtc = to_mtk_crtc(crtc);
	comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ODDMR, 0);
	if (!comp)
		return false;
	oddmr_data = comp_to_oddmr(comp);
	if(!oddmr_data->dbi_data.support_scp)
		return false;

	DDPMSG("%s: dbi-scp :%d scp rsv mem 0x%llx(0x%llx), size 0x%llx\n", __func__, SCP_DBI_MEM_ID,
	get_mem_virt(SCP_DBI_MEM_ID), get_mem_phys(SCP_DBI_MEM_ID),
	get_mem_size(SCP_DBI_MEM_ID));

	if(!mem_init) {
		memset((void *)get_mem_virt(SCP_DBI_MEM_ID), 0, get_mem_size(SCP_DBI_MEM_ID));
		mem_init = true;
	}

	share_mem = (struct mtk_drm_dbi_share_info *)get_mem_virt(SCP_DBI_MEM_ID);
	share_mem->unused_offset = sizeof(struct mtk_drm_dbi_share_info);

	if (oddmr_data->primary_data->dbi_state >= ODDMR_INIT_DONE)
		share_mem->dbi_init_done = 1;
	else
		share_mem->dbi_init_done = 0;
	share_mem->dbi_hw_enable = oddmr_data->dbi_enable;

	share_mem->counting_info.size = 0;

	share_mem->curr_fps = curr_fps;
	share_mem->curr_bl = curr_bl;
	share_mem->curr_temp = curr_temp;
	share_mem->spr_format = mtk_spr_get_format(mtk_crtc);

	DDPMSG("dbi-scp %d/%d\n", share_mem->dbi_init_done, share_mem->dbi_hw_enable);

	if (share_mem->dbi_init_done) {
		width = oddmr_data->primary_data->dbi_cfg_info.basic_info.panel_width;
		height = oddmr_data->primary_data->dbi_cfg_info.basic_info.panel_height;
		scale_factor_h = oddmr_data->dbi_data.min_block_h;
		scale_factor_v = oddmr_data->dbi_data.min_block_v;
		DDPMSG("dbi-scp min block %d/%d\n", scale_factor_h, scale_factor_v);

		share_mem->panel_width = width;
		share_mem->panel_height = height;

		share_mem->lifecycle_addr_pa= share_lifecycle_offset + get_mem_phys(SCP_DBI_MEM_ID);
		share_mem->lifecycle_addr_va= share_lifecycle_offset + get_mem_virt(SCP_DBI_MEM_ID);

		if(oddmr_data->data->dbi_version == MTK_DBI_V3) {
			block = mtk_dbi_count_get_block_info(scale_factor_h, scale_factor_v);
			size = width * height * block.channel* sizeof(unsigned int) / block.block_h / block.block_v;
			oddmr_data->dbi_data.scp_lifecycle_size = size;
			share_mem->pic_addr_pa[0] = share_mem->lifecycle_addr_pa + (size + 4095)/4096*4096;
			share_mem->pic_addr_va[0] = share_mem->lifecycle_addr_va + (size + 4095)/4096*4096;
		} else {
			oddmr_data->dbi_data.scp_lifecycle_size
				= width*height*4*3/scale_factor_h/scale_factor_v;

			share_mem->pic_addr_pa[0] = share_mem->lifecycle_addr_pa +
				(width*height*4*3/scale_factor_h/scale_factor_v + 4095)/4096*4096;
			share_mem->pic_addr_va[0] = share_mem->lifecycle_addr_va +
				(width*height*4*3/scale_factor_h/scale_factor_v + 4095)/4096*4096;
		}

		share_mem->pic_addr_pa[1] = share_mem->pic_addr_pa[0] + (width*height*3 + 4095)/4096*4096;
		share_mem->pic_addr_va[1] = share_mem->pic_addr_va[0] + (width*height*3 + 4095)/4096*4096;

		share_mem->table_addr_pa = share_mem->pic_addr_pa[1] + (width*height*3 + 4095)/4096*4096;
		share_mem->table_addr_va = share_mem->pic_addr_va[1] + (width*height*3 + 4095)/4096*4096;

		map_size = get_mem_size(SCP_DBI_MEM_ID) - (share_mem->pic_addr_pa[0] - get_mem_phys(SCP_DBI_MEM_ID));
		if (!mem_maped) {
			domain = iommu_get_domain_for_dev(mtk_smmu_get_shared_device(comp->dev));
			if (domain == NULL) {
				PCPR_ERR("%s, iommu_get_domain fail\n", __func__);
				return false;
			}
			ret = iommu_map(domain, share_mem->pic_addr_pa[0], share_mem->pic_addr_pa[0],
				ROUNDUP(map_size, PAGE_SIZE),
				IOMMU_READ | IOMMU_WRITE, GFP_KERNEL);
			if (ret < 0) {
				PCPR_ERR("%s, iommu_map fail\n", __func__);
				return false;
			}
			mem_maped = true;
		}
	}

	share_mem->backup.backup_offset_pa = get_mem_phys(SCP_DBI_MEM_ID) + share_mem->unused_offset;
	tmp_addr = (unsigned int *)(get_mem_virt(SCP_DBI_MEM_ID) + share_mem->unused_offset);

	if (share_mem->dbi_hw_enable) {
		//top
		i = 0;
		*(tmp_addr+(i++)) = DISP_ODDMR_TOP_CTR_1;
		*(tmp_addr+(i++)) = DISP_ODDMR_TOP_CTR_2;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_TOP_CTR_3;

		*(tmp_addr+(i++)) = DISP_ODDMR_TOP_SHADOW_CTRL;
		*(tmp_addr+(i++)) = DISP_ODDMR_DMR_SHADOW_CTRL;
		*(tmp_addr+(i++)) = DISP_ODDMR_MURA_SHADOW_CTRL;
		*(tmp_addr+(i++)) = DISP_ODDMR_DBI_SHADOW_CTRL;
		*(tmp_addr+(i++)) = DISP_ODDMR_REG_DMR_REAL_FRAME_WIDTH;
		*(tmp_addr+(i++)) = DISP_ODDMR_REG_DMR_FRAME_WIDTH;
		*(tmp_addr+(i++)) = MT6993_DISP_ODDMR_DDREN_CTRL_DBI;
		*(tmp_addr+(i++)) = DISP_ODDMR_TOP_DBI_BYPASS;
		// *(tmp_addr+(i++)) = MT6993_DISP_ODDMR_REG_DMR_Y_INI;
		// *(tmp_addr+(i++)) = MT6991_DISP_ODDMR_UDMA_DBI_CTRL70;
		// *(tmp_addr+(i++)) = MT6991_DISP_ODDMR_UDMA_DBI_CTRL88;
		// *(tmp_addr+(i++)) = MT6991_DISP_ODDMR_UDMA_DBI_CTRL30;

		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_ODDMR_OUTP_EN;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_ODDMR_FRAME_WIDTH;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_ODDMR_FRAME_HEIGHT;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_HSIZE;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_VSIZE;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_HSIZE;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_ODDMR_OUTP_OUT_VSIZE;
		*(tmp_addr+(i++)) = DISP_ODDMR_TOP_CLK_GATING;
		//smi
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_SMI_SB_FLG_DBI;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_UDMA_DBI_CTRL21;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_UDMA_DBI_CTRL22;

		//static change config
		if (atomic_read(&oddmr_data->dbi_data.cur_table_idx)){
			memcpy(tmp_addr+i,
				oddmr_data->primary_data->dbi_cfg_info_tb1.static_cfg.reg_offset,
				oddmr_data->primary_data->dbi_cfg_info_tb1.static_cfg.reg_num * sizeof(unsigned int));
				i += oddmr_data->primary_data->dbi_cfg_info_tb1.static_cfg.reg_num;

			memcpy(tmp_addr+i,
				oddmr_data->primary_data->dbi_cfg_info_tb1.fps_dbv_change_cfg.reg_offset,
				oddmr_data->primary_data->dbi_cfg_info_tb1.fps_dbv_change_cfg.reg_num * sizeof(unsigned int));
				i += oddmr_data->primary_data->dbi_cfg_info_tb1.fps_dbv_change_cfg.reg_num;
		} else {
			memcpy(tmp_addr+i,
				oddmr_data->primary_data->dbi_cfg_info.static_cfg.reg_offset,
				oddmr_data->primary_data->dbi_cfg_info.static_cfg.reg_num * sizeof(unsigned int));
				i += oddmr_data->primary_data->dbi_cfg_info.static_cfg.reg_num;
			memcpy(tmp_addr+i,
				oddmr_data->primary_data->dbi_cfg_info.fps_dbv_change_cfg.reg_offset,
				oddmr_data->primary_data->dbi_cfg_info.fps_dbv_change_cfg.reg_num * sizeof(unsigned int));
				i += oddmr_data->primary_data->dbi_cfg_info.fps_dbv_change_cfg.reg_num;
		}

		//partiful update

		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_DMR_REAL_FRAME_WIDTH;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_DMR_FRAME_WIDTH;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_DBI_SCL_HSIZE;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_ODDMR_OUTP_IN_HSIZE;

		//dbv table
		memcpy(tmp_addr+i,
			oddmr_data->primary_data->dbi_cfg_info.dbv_change_cfg.reg_offset,
			oddmr_data->primary_data->dbi_cfg_info.dbv_change_cfg.reg_num * sizeof(unsigned int));
		i += oddmr_data->primary_data->dbi_cfg_info.dbv_change_cfg.reg_num;

		//dbi enable
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_DMR_EN;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_DMR_UDMA_EN;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_TOP_DMR_BYPASS;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_DBI_DDREN_CTRL;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_UDMA_DBI_CTRL30;

		//oddmr spr
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_SPR_COMP_EN;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_SPR_MASK_0;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_SPR_MASK_1;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_SPR_MASK_2;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_SPR_MASK_3;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_SPR_MASK_4;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_SPR_MASK_5;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_SPR_MASK_2X2;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_SPR_PANEL_WIDTH;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_SPR_X_INIT;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_SPR_REMAP_EN;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_SPR_REMAP_GAIN;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_SPR_SHADOW_CTRL;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_TOP_OD_S2R_BYPASS;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_DBI_UDMA_BASE_ADDR_0;
		*(tmp_addr+(i++)) = MT6991_DISP_ODDMR_REG_DBI_UDMA_BASE_ADDR_1;

		share_mem->backup.size = i;
		share_mem->unused_offset += i * sizeof(unsigned int);

		share_mem->backup.backup_value_pa = get_mem_phys(SCP_DBI_MEM_ID) + share_mem->unused_offset;
		tmp_addr1 = (unsigned int *)(get_mem_virt(SCP_DBI_MEM_ID) + share_mem->unused_offset);

		share_mem->unused_offset += share_mem->backup.size * sizeof(unsigned int);
		for(i = 0;i < share_mem->backup.size; i++) {
			*(tmp_addr1 + i) = mtk_oddmr_read(comp,*(tmp_addr + i));
			DDPMSG("dbi-scp rg backup 0x%x/0x%x\n", *(tmp_addr + i), *(tmp_addr1 + i));
		}
	}

	if (oddmr_data->dbi_data.load_scp_param) {
		DDPMSG("dbi-scp scp_param_size %d\n", oddmr_data->dbi_data.scp_param_size);
		share_mem->counting_info.size = oddmr_data->dbi_data.scp_param_size;
		share_mem->counting_info.addr_pa = get_mem_phys(SCP_DBI_MEM_ID) + share_mem->unused_offset;
		tmp_addr1 = (unsigned int *)(get_mem_virt(SCP_DBI_MEM_ID) + share_mem->unused_offset);
		memcpy(tmp_addr1,
			oddmr_data->dbi_data.scp_param,
			oddmr_data->dbi_data.scp_param_size);
		share_mem->unused_offset += oddmr_data->dbi_data.scp_param_size;
	}

	DDPMSG("dbi-scp hw enable %d/%d\n", share_mem->dbi_hw_enable, share_mem->unused_offset);
	return true;
#else
	return false;
#endif
}
EXPORT_SYMBOL(mtk_drm_dbi_backup);

