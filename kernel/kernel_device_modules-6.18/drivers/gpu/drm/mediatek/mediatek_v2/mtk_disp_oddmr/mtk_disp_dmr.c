// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#define THIS_FILE_PHASE_OUT_MTKFB
#define __INCLUDE_MTK_LOG_H_FROM_C_FILE__
#include "../mtk_log.h"
#undef __INCLUDE_MTK_LOG_H_FROM_C_FILE__

#include <linux/io.h>
#include <linux/of_device.h>
#include <linux/platform_device.h>
#include <linux/module.h>
#include <linux/vmalloc.h>
#include <linux/soc/mediatek/mtk-cmdq-ext.h>

#include "../mtk_drm_crtc.h"
#include "../mtk_drm_ddp_comp.h"
#include "../mtk_drm_drv.h"
#include "../mtk_drm_mmp.h"
#include "../mtk_drm_gem.h"
#include "mtk_disp_oddmr.h"
#include "mtk_disp_dmr.h"
#include "scp.h"


/* DMR V0 register */
#define MT6991_DISP_ODDMR_REG_DMR_DDREN_CTRL	0x088
#define MT6991_DISP_ODDMR_REG_DMR_EN			0x10144
	#define MT6991_REG_DMR_EN					REG_FLD_MSB_LSB(0, 0)
//#define MT6991_DISP_ODDMR_TOP_CLK_GATING		0x1E0

/* DMR V1 register */
#define DISP_ODDMR_TOP_CTR_4					0x10
	#define REG_DMR_SW_RST						REG_FLD_MSB_LSB(1, 1)
#define DISP_ODDMR_SMI_SB_FLG_DMR				0x60
	#define REG_DMR_RE_ULTRA_MODE				REG_FLD_MSB_LSB(11, 8)
	#define REG_DMR_STASH_ULTRA_RE_FRCE			REG_FLD_MSB_LSB(19, 19)
#define DISP_ODDMR_DDREN_CTRL_DMR				0x78
	#define REG_DMR_DDREN_REQ_DISABLE			REG_FLD_MSB_LSB(0, 0)
	#define REG_DMR_USE_HRT_DDREN_REQ			REG_FLD_MSB_LSB(1, 1)
	#define REG_DMR_SRT_DDREN_REQ				REG_FLD_MSB_LSB(5, 5)
	#define REG_DMR_STASH_DDREN_REQ_DISABLE		REG_FLD_MSB_LSB(16, 16)
	#define REG_DMR_STASH_USE_HRT_DDREN_REQ		REG_FLD_MSB_LSB(17, 17)
	#define REG_DMR_STASH_SRT_DDREN_REQ			REG_FLD_MSB_LSB(21, 21)
#define DISP_ODDMR_REG_ODDMR_FRAME_HEIGHT		0x9C
#define DISP_ODDMR_REG_ODDMR_OUTP_IN_VSIZE		0xA4
#define DISP_ODDMR_REG_ODDMR_OUTP_OUT_VSIZE		0xAC
#define DISP_ODDMR_REG_DMR_Y_INI				0xB8
#define DISP_ODDMR_REG_DMR_FRAME_WIDTH			0xBC
#define DISP_ODDMR_REG_DMR_FRAME_HEIGHT			0xC0
#define DISP_ODDMR_REG_DMR_REAL_FRAME_WIDTH		0xC4
#define DISP_ODDMR_REG_DMR_REAL_FRAME_HEIGHT	0xC8
#define DISP_ODDMR_REG_DMR_UDMA_WIDTH_OUT		0x138
#define DISP_ODDMR_REG_DMR_UDMA_HEIGHT_OUT		0x13C
#define DISP_ODDMR_REG_DMR_UDMA_LN_OFFSET		0x140
#define DISP_ODDMR_REG_DMR_UDMA_BASE_ADDR_0		0x144
#define DISP_ODDMR_REG_DMR_UDMA_BASE_ADDR_1		0x148
#define DISP_ODDMR_REG_DMR_UDMA_X_INI			0x14C
#define DISP_ODDMR_REG_DMR_UDMA_Y_INI			0x150
#define DISP_ODDMR_TOP_DMR_BYPASS				0x1C4
	#define REG_DMR_BYPASS						REG_FLD_MSB_LSB(0, 0)
	#define REG_DMR_LIB_STG1_ALL_BYPASS			REG_FLD_MSB_LSB(1, 1)
	#define REG_DMR_LIB_STG2_ALL_BYPASS			REG_FLD_MSB_LSB(2, 2)
#define DISP_ODDMR_TOP_CLK_GATING				0x1E0
#define DISP_ODDMR_REG_DMR_UDMA_EN				0x1E4
	#define REG_DMR_UDMA_EN						REG_FLD_MSB_LSB(0, 0)
#define DISP_ODDMR_UDMA_DMR_CTRL70				0xD00
	#define REG_DMR_PRTCL_PROT_OFF				REG_FLD_MSB_LSB(7, 7)
#define DISP_ODDMR_UDMA_DMR_CTRL88				0xDC0
	#define REG_DMR_RB_EN						REG_FLD_MSB_LSB(0, 0)
#define DISP_ODDMR_UDMA_DMR_CTRL30				0xC6C
	#define REG_DMR_REQ_STASH_LEAD_CNT			REG_FLD_MSB_LSB(3, 0)
	#define REG_DMR_REQ_STASH_EN				REG_FLD_MSB_LSB(8, 8)
#define DISP_ODDMR_REG_DMR_CLK_EN				0x10140
	#define REG_DMR_CLK_EN						REG_FLD_MSB_LSB(0, 0)
#define DISP_ODDMR_REG_DMR_EN					0x10144
	#define REG_DMR_EN							REG_FLD_MSB_LSB(0, 0)
#define DISP_ODDMR_REG_H_CROP_EN_R				0x10A00
	#define REG_DMR_H_LENGTH_R					REG_FLD_MSB_LSB(13, 0)
	#define REG_DMR_H_ST_R						REG_FLD_MSB_LSB(29, 16)
	#define REG_DMR_H_CROP_EN_R					REG_FLD_MSB_LSB(31, 31)
#define DISP_ODDMR_REG_V_CROP_EN_R				0x10A04
	#define REG_DMR_V_LENGTH_R					REG_FLD_MSB_LSB(13, 0)
	#define REG_DMR_V_ST_R						REG_FLD_MSB_LSB(29, 16)
	#define REG_DMR_V_CROP_EN_R					REG_FLD_MSB_LSB(31, 31)
#define DISP_ODDMR_REG_H_CROP_EN_G				0x10A08
	#define REG_DMR_H_LENGTH_G					REG_FLD_MSB_LSB(13, 0)
	#define REG_DMR_H_ST_G						REG_FLD_MSB_LSB(29, 16)
	#define REG_DMR_H_CROP_EN_G					REG_FLD_MSB_LSB(31, 31)
#define DISP_ODDMR_REG_V_CROP_EN_G				0x10A0C
	#define REG_DMR_V_LENGTH_G					REG_FLD_MSB_LSB(13, 0)
	#define REG_DMR_V_ST_G						REG_FLD_MSB_LSB(29, 16)
	#define REG_DMR_V_CROP_EN_G					REG_FLD_MSB_LSB(31, 31)
#define DISP_ODDMR_REG_H_CROP_EN_B				0x10A10
	#define REG_DMR_H_LENGTH_B					REG_FLD_MSB_LSB(13, 0)
	#define REG_DMR_H_ST_B						REG_FLD_MSB_LSB(29, 16)
	#define REG_DMR_H_CROP_EN_B					REG_FLD_MSB_LSB(31, 31)
#define DISP_ODDMR_REG_V_CROP_EN_B				0x10A14
	#define REG_DMR_V_LENGTH_B					REG_FLD_MSB_LSB(13, 0)
	#define REG_DMR_V_ST_B						REG_FLD_MSB_LSB(29, 16)
	#define REG_DMR_V_CROP_EN_B					REG_FLD_MSB_LSB(31, 31)
#define DISP_ODDMR_REG_UDMA_X_INI0				0x100E4
	#define REG_UDMA_X_INI0						REG_FLD_MSB_LSB(15, 0)

/* SPR2RGB */
#define DISP_ODDMR_TOP_OD_S2R_BYPASS			0x1C8
	#define REG_OD_SPR2RGB_BYPASS				REG_FLD_MSB_LSB(0, 0)
	#define REG_SPR2RGB_BYPASS					REG_FLD_MSB_LSB(1, 1)
#define DISP_ODDMR_REG_DMR_SPR_MODE				0x154
	#define REG_DMR_SPR_MODE					REG_FLD_MSB_LSB(1, 0)
	#define REG_DMR_DELTA_MODE_EVEN				REG_FLD_MSB_LSB(4, 2)
	#define REG_DMR_DELTA_MODE_ODD				REG_FLD_MSB_LSB(7, 5)
#define DISP_ODDMR_REG_SPR_COMP_EN				0x10900
#define DISP_ODDMR_REG_SPR_MASK_0				0x10904
#define DISP_ODDMR_REG_SPR_MASK_1				0x10908
#define DISP_ODDMR_REG_SPR_MASK_2				0x1090C
#define DISP_ODDMR_REG_SPR_MASK_3				0x10910
#define DISP_ODDMR_REG_SPR_MASK_4				0x10914
#define DISP_ODDMR_REG_SPR_MASK_5				0x10918
#define DISP_ODDMR_REG_SPR_MASK_2X2				0x1091C
#define DISP_ODDMR_REG_SPR_PANEL_WIDTH			0x10920
#define DISP_ODDMR_REG_SPR_X_INIT				0x10924
#define DISP_ODDMR_REG_SPR_REMAP_EN				0x10928
#define DISP_ODDMR_REG_SPR_REMAP_GAIN			0x1092C
#define DISP_ODDMR_SPR_SHADOW_CTRL				0x10934
	#define SPR_BYPASS_SHADOW					REG_FLD_MSB_LSB(0, 0)
	#define SPR_FORCE_COMMIT					REG_FLD_MSB_LSB(1, 1)
	#define SPR_READ_WRK_REG					REG_FLD_MSB_LSB(2, 2)

/* BIGDMR */
#define DISP_ODDMR_REG_DMR_BIGDMR_HW_CTRL		0x20004
	#define REG_DMR_BIGDMR_EN					REG_FLD_MSB_LSB(0, 0)
#define DISP_ODDMR_REG_DMR_BIGDMR_SIZE_CTRL		0x2000C
	#define REG_DMR_BIGDMR_FRAME_HSIZE			REG_FLD_MSB_LSB(12, 0)
	#define REG_DMR_BIGDMR_FRAME_VSIZE			REG_FLD_MSB_LSB(28, 16)
#define DISP_ODDMR_REG_DMR_BIGDMR_UDMA_CTRL_0	0x20010
	#define REG_DMR_BIGDMR_TAB0_BASE_ADDR		REG_FLD_MSB_LSB(31, 0)
#define DISP_ODDMR_REG_DMR_BIGDMR_UDMA_CTRL_1	0x20014
	#define REG_DMR_BIGDMR_TAB1_BASE_ADDR		REG_FLD_MSB_LSB(31, 0)
#define DISP_ODDMR_REG_DMR_BIGDMR_Y_INI			0x20160
	#define REG_DMR_BIGDMR_Y_INI				REG_FLD_MSB_LSB(12, 0)

// for DX6 DeMura Scale
#define DISP_ODDMR_REG_SCALE_SIZE_V_00			0x10094
	#define REG_SCALE_SIZE_V_00					REG_FLD_MSB_LSB(12, 0)
	#define REG_SCALE_SIZE_V_01					REG_FLD_MSB_LSB(28, 16)
#define DISP_ODDMR_REG_SCALE_SIZE_V_02			0x10098
	#define REG_SCALE_SIZE_V_02					REG_FLD_MSB_LSB(12, 0)
	#define REG_SCALE_SIZE_V_03					REG_FLD_MSB_LSB(28, 16)
#define DISP_ODDMR_REG_SCALE_SIZE_V_04			0x1009C
	#define REG_SCALE_SIZE_V_04					REG_FLD_MSB_LSB(12, 0)
	#define REG_SCALE_SIZE_V_05					REG_FLD_MSB_LSB(28, 16)
#define DISP_ODDMR_REG_SCALE_SIZE_V_06			0x100A0
	#define REG_SCALE_SIZE_V_06					REG_FLD_MSB_LSB(12, 0)
	#define REG_SCALE_SIZE_V_07					REG_FLD_MSB_LSB(28, 16)
#define DISP_ODDMR_REG_SCALE_SIZE_V_08			0x100A4
	#define REG_SCALE_SIZE_V_08					REG_FLD_MSB_LSB(12, 0)
	#define REG_SCALE_SIZE_V_09					REG_FLD_MSB_LSB(28, 16)
#define DISP_ODDMR_REG_SCALE_SIZE_V_0A			0x100A8
	#define REG_SCALE_SIZE_V_0A					REG_FLD_MSB_LSB(12, 0)
	#define REG_SCALE_SIZE_V_0B					REG_FLD_MSB_LSB(28, 16)
#define DISP_ODDMR_REG_SCALE_SIZE_V_0C			0x100AC
	#define REG_SCALE_SIZE_V_0C					REG_FLD_MSB_LSB(12, 0)
	#define REG_SCALE_SIZE_V_0D					REG_FLD_MSB_LSB(28, 16)
#define DISP_ODDMR_REG_SCALE_SIZE_V_0E			0x100B0
	#define REG_SCALE_SIZE_V_0E					REG_FLD_MSB_LSB(12, 0)
	#define REG_SCALE_SIZE_V_0F					REG_FLD_MSB_LSB(28, 16)
#define DISP_ODDMR_REG_SCALE_SIZE_V_10			0x100B4
	#define REG_SCALE_SIZE_V_10					REG_FLD_MSB_LSB(12, 0)
	#define REG_SCALE_SIZE_V_11					REG_FLD_MSB_LSB(28, 16)
#define DISP_ODDMR_REG_SCALE_SIZE_V_12			0x100B8
	#define REG_SCALE_SIZE_V_12					REG_FLD_MSB_LSB(12, 0)
	#define REG_SCALE_SIZE_V_13					REG_FLD_MSB_LSB(28, 16)
#define DISP_ODDMR_REG_SCALE_SIZE_V_14			0x100BC
	#define REG_SCALE_SIZE_V_14					REG_FLD_MSB_LSB(12, 0)
	#define REG_SCALE_SIZE_V_15					REG_FLD_MSB_LSB(28, 16)
#define DISP_ODDMR_REG_SCALE_SIZE_V_16			0x100C0
	#define REG_SCALE_SIZE_V_16					REG_FLD_MSB_LSB(12, 0)
	#define REG_SCALE_SIZE_V_17					REG_FLD_MSB_LSB(28, 16)
#define DISP_ODDMR_REG_SCALE_SIZE_V_18			0x100C4
	#define REG_SCALE_SIZE_V_18					REG_FLD_MSB_LSB(12, 0)
	#define REG_SCALE_SIZE_V_19					REG_FLD_MSB_LSB(28, 16)
#define DISP_ODDMR_REG_SCALE_SIZE_V_1A			0x100C8
	#define REG_SCALE_SIZE_V_1A					REG_FLD_MSB_LSB(12, 0)
	#define REG_SCALE_SIZE_V_1B					REG_FLD_MSB_LSB(28, 16)
#define DISP_ODDMR_REG_SCALE_SIZE_V_1C			0x100CC
	#define REG_SCALE_SIZE_V_1C					REG_FLD_MSB_LSB(12, 0)
	#define REG_SCALE_SIZE_V_1D					REG_FLD_MSB_LSB(28, 16)
#define DISP_ODDMR_REG_SCALE_SIZE_V_1E			0x100D0
	#define REG_SCALE_SIZE_V_1E					REG_FLD_MSB_LSB(12, 0)
	#define REG_SCALE_SIZE_V_1F					REG_FLD_MSB_LSB(28, 16)
#define DISP_ODDMR_REG_SCL_VSIZE				0x1080C
	#define reg_scl_vsize						REG_FLD_MSB_LSB(12, 0)

#define DISP_ODDMR_REG_DMR_LAYER_WEIGHT_MODE		0x104B4
	#define REG_DMR_DBV_BLEND_WEIGHT				REG_FLD_MSB_LSB(27, 16)
#define DISP_ODDMR_REG_DMR_OFFSET_MASK_START_CASE	0x106CC
	#define REG_DMR_OFFSET_MASK_START_CASE_L		REG_FLD_MSB_LSB(7, 0)

#define DMR_LN_OFFSET 4096
static bool g_dmr_dump_en;

typedef phys_addr_t (*dmr_scp_get_reserve_mem_phys_by_id)(enum scp_reserve_mem_id_t id);
typedef phys_addr_t (*dmr_scp_get_reserve_mem_virt_by_id)(enum scp_reserve_mem_id_t id);
typedef phys_addr_t (*dmr_scp_get_reserve_mem_size_by_id)(enum scp_reserve_mem_id_t id);
dmr_scp_get_reserve_mem_phys_by_id dmr_get_mem_phys;
dmr_scp_get_reserve_mem_virt_by_id dmr_get_mem_virt;
dmr_scp_get_reserve_mem_size_by_id dmr_get_mem_size;

static inline void mtk_drm_oddmr_partial_update_params_cpy(
	struct mtk_drm_oddmr_partial_update_params *dst,
	struct mtk_drm_oddmr_partial_update_params *src, bool need_free)
{
	if (!dst || !src)
		return;

	if (need_free) {
		if (dst->slice_size)
			vfree(dst->slice_size);
		if (dst->slice_height)
			vfree(dst->slice_height);
	}

	*dst = *src;

	dst->slice_size = NULL;
	dst->slice_height = NULL;
}

static inline void mtk_drm_oddmr_partial_update_params_free(
	struct mtk_drm_oddmr_partial_update_params *data)
{
	if (!data)
		return;

	if (data->slice_size)
		vfree(data->slice_size);
	if (data->slice_height)
		vfree(data->slice_height);

	data->slice_size = NULL;
	data->slice_height = NULL;
}

static inline void mtk_drm_dmr_static_cfg_cpy(struct mtk_drm_dmr_static_cfg *dst,
	struct mtk_drm_dmr_static_cfg *src, bool need_free)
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

static inline void mtk_drm_dmr_static_cfg_free(struct mtk_drm_dmr_static_cfg *data)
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

static inline void mtk_drm_oddmr_reg_tuning_cpy(struct mtk_drm_oddmr_reg_tuning *dst,
	struct mtk_drm_oddmr_reg_tuning *src, bool need_free)
{
	if (!dst || !src)
		return;

	if (need_free) {
		if (dst->reg_addr)
			vfree(dst->reg_addr);
		if (dst->reg_mask)
			vfree(dst->reg_mask);
		if (dst->reg_value)
			vfree(dst->reg_value);
	}

	*dst = *src;

	dst->reg_addr = NULL;
	dst->reg_mask = NULL;
	dst->reg_value = NULL;
}

static inline void mtk_drm_oddmr_reg_tuning_free(struct mtk_drm_oddmr_reg_tuning *data)
{
	if (!data)
		return;

	if (data->reg_addr)
		vfree(data->reg_addr);
	if (data->reg_mask)
		vfree(data->reg_mask);
	if (data->reg_value)
		vfree(data->reg_value);

	data->reg_addr = NULL;
	data->reg_mask = NULL;
	data->reg_value = NULL;
}

static inline void mtk_drm_dmr_table_index_cpy(struct mtk_drm_dmr_table_index *dst,
	struct mtk_drm_dmr_table_index *src, bool need_free)
{
	if (!dst || !src)
		return;

	if (need_free) {
		if (dst->DBV_table_idx)
			vfree(dst->DBV_table_idx);
		if (dst->FPS_table_idx)
			vfree(dst->FPS_table_idx);
	}

	*dst = *src;

	dst->DBV_table_idx = NULL;
	dst->FPS_table_idx = NULL;
}

static inline void mtk_drm_dmr_table_index_free(struct mtk_drm_dmr_table_index *data)
{
	if (!data)
		return;

	if (data->DBV_table_idx)
		vfree(data->DBV_table_idx);
	if (data->FPS_table_idx)
		vfree(data->FPS_table_idx);

	data->DBV_table_idx = NULL;
	data->FPS_table_idx = NULL;
}

static inline void mtk_drm_dmr_table_content_cpy(struct mtk_drm_dmr_table_content *dst,
	struct mtk_drm_dmr_table_content *src, bool need_free)
{
	if (!dst || !src)
		return;

	if (need_free) {
		if (dst->table_single)
			vfree(dst->table_single);
		if (dst->table_single_DC)
			vfree(dst->table_single_DC);
		if (dst->table_L_single)
			vfree(dst->table_L_single);
		if (dst->table_L_single_DC)
			vfree(dst->table_L_single_DC);
		if (dst->table_R_single)
			vfree(dst->table_R_single);
		if (dst->table_R_single_DC)
			vfree(dst->table_R_single_DC);
	}

	*dst = *src;

	dst->table_single = NULL;
	dst->table_single_DC = NULL;
	dst->table_L_single = NULL;
	dst->table_L_single_DC = NULL;
	dst->table_R_single = NULL;
	dst->table_R_single_DC = NULL;
}

static inline void mtk_drm_dmr_table_content_free(struct mtk_drm_dmr_table_content *data)
{
	if (!data)
		return;

	if (data->table_single)
		vfree(data->table_single);
	if (data->table_single_DC)
		vfree(data->table_single_DC);
	if (data->table_L_single)
		vfree(data->table_L_single);
	if (data->table_L_single_DC)
		vfree(data->table_L_single_DC);
	if (data->table_R_single)
		vfree(data->table_R_single);
	if (data->table_R_single_DC)
		vfree(data->table_R_single_DC);

	data->table_single = NULL;
	data->table_single_DC = NULL;
	data->table_L_single = NULL;
	data->table_L_single_DC = NULL;
	data->table_R_single = NULL;
}

static inline void mtk_drm_dmr_fps_dbv_node_cpy(struct mtk_drm_dmr_fps_dbv_node *dst,
	struct mtk_drm_dmr_fps_dbv_node *src, bool need_free)
{
	if (!dst || !src)
		return;

	if (need_free) {
		if (dst->DBV_node)
			vfree(dst->DBV_node);
		if (dst->FPS_node)
			vfree(dst->FPS_node);
		if (dst->remap_reduce_offset_node)
			vfree(dst->remap_reduce_offset_node);
		if (dst->remap_reduce_offset_value)
			vfree(dst->remap_reduce_offset_value);
		if (dst->remap_dbv_gain_node)
			vfree(dst->remap_dbv_gain_node);
		if (dst->remap_dbv_gain_value)
			vfree(dst->remap_dbv_gain_value);
	}

	*dst = *src;

	dst->DBV_node = NULL;
	dst->FPS_node = NULL;
	dst->remap_reduce_offset_node = NULL;
	dst->remap_reduce_offset_value = NULL;
	dst->remap_dbv_gain_node = NULL;
	dst->remap_dbv_gain_value = NULL;
}

static inline void mtk_drm_dmr_fps_dbv_node_free(struct mtk_drm_dmr_fps_dbv_node *data)
{
	if (!data)
		return;

	if (data->DBV_node)
		vfree(data->DBV_node);
	if (data->FPS_node)
		vfree(data->FPS_node);
	if (data->remap_reduce_offset_node)
		vfree(data->remap_reduce_offset_node);
	if (data->remap_reduce_offset_value)
		vfree(data->remap_reduce_offset_value);
	if (data->remap_dbv_gain_node)
		vfree(data->remap_dbv_gain_node);
	if (data->remap_dbv_gain_value)
		vfree(data->remap_dbv_gain_value);

	data->DBV_node = NULL;
	data->FPS_node = NULL;
	data->remap_reduce_offset_node = NULL;
	data->remap_reduce_offset_value = NULL;
	data->remap_dbv_gain_node = NULL;
	data->remap_dbv_gain_value = NULL;
}

static inline void mtk_drm_dmr_fps_dbv_change_cfg_cpy(struct mtk_drm_dmr_fps_dbv_change_cfg *dst,
	struct mtk_drm_dmr_fps_dbv_change_cfg *src, bool need_free)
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
		if (dst->reg_DC_value)
			vfree(dst->reg_DC_value);
	}

	*dst = *src;

	dst->reg_offset = NULL;
	dst->reg_mask = NULL;
	dst->reg_value = NULL;
	dst->reg_DC_value = NULL;
}

static inline void mtk_drm_dmr_fps_dbv_change_cfg_free(struct mtk_drm_dmr_fps_dbv_change_cfg *data)
{
	if (!data)
		return;

	if (data->reg_offset)
		vfree(data->reg_offset);
	if (data->reg_mask)
		vfree(data->reg_mask);
	if (data->reg_value)
		vfree(data->reg_value);
	if (data->reg_DC_value)
		vfree(data->reg_DC_value);

	data->reg_offset = NULL;
	data->reg_mask = NULL;
	data->reg_value = NULL;
	data->reg_DC_value = NULL;
}

static inline void mtk_drm_oddmr_binset_info_cpy(struct mtk_drm_oddmr_binset_info *dst,
	struct mtk_drm_oddmr_binset_info *src, bool need_free)
{
	if (!dst || !src)
		return;

	if (need_free) {
		if (dst->dbv_interval_node)
			vfree(dst->dbv_interval_node);
		if (dst->dbv_interval_bin_idx)
			vfree(dst->dbv_interval_bin_idx);
	}

	*dst = *src;

	dst->dbv_interval_node = NULL;
	dst->dbv_interval_bin_idx = NULL;
}

static inline void mtk_drm_oddmr_binset_info_free(struct mtk_drm_oddmr_binset_info *data)
{
	if (!data)
		return;

	if (data->dbv_interval_node)
		vfree(data->dbv_interval_node);
	if (data->dbv_interval_bin_idx)
		vfree(data->dbv_interval_bin_idx);

	data->dbv_interval_node = NULL;
	data->dbv_interval_bin_idx = NULL;
}

static void mtk_drm_oddmr_binset_cfg_info_rst(struct mtk_drm_oddmr_binset_cfg_info *data)
{
	struct mtk_drm_dmr_fps_dbv_node *remap_params;
	int i;

	if (!data)
		return;

	remap_params = &data->remap_params;
	for (i = 0; i < MAX_BINSET_NUM; i++)
		mtk_drm_oddmr_binset_info_free(&data->binset_list[i]);

	mtk_drm_dmr_fps_dbv_node_free(remap_params);

	memset(data, 0, sizeof(struct mtk_drm_oddmr_binset_cfg_info));
}

static void mtk_drm_dmr_cfg_info_rst(struct mtk_drm_dmr_cfg_info *data)
{
	int i;

	if (!data)
		return;

	mtk_drm_dmr_static_cfg_free(&data->static_cfg);
	for (i = 0; i < DBV_FPS_TYPE_NUM; i++) {
		mtk_drm_dmr_fps_dbv_node_free(&data->fps_dbv_node[i]);
		mtk_drm_dmr_fps_dbv_change_cfg_free(&data->fps_dbv_change_cfg[i]);
	}
	mtk_drm_dmr_table_index_free(&data->table_index);
	mtk_drm_dmr_table_content_free(&data->table_content);
	mtk_drm_oddmr_partial_update_params_free(&data->dmr_pu_info);

	memset(data, 0, sizeof(struct mtk_drm_dmr_cfg_info));
}

static void mtk_drm_cus_setting_info_rst(struct mtk_drm_cus_setting_info *data)
{
	int i, j;

	if (!data)
		return;

	for (i = 0; i < MAX_DBV_MODE_NUM; i++) {
		for (j = 0; j < DBV_FPS_TYPE_NUM; j++) {
			mtk_drm_dmr_fps_dbv_node_free(&data->fps_dbv_node[i][j]);
			mtk_drm_dmr_fps_dbv_change_cfg_free(&data->fps_dbv_change_cfg[i][j]);
		}
	}
	memset(data, 0, sizeof(struct mtk_drm_cus_setting_info));
}

int mtk_oddmr_dmr_binset_init (struct mtk_ddp_comp *comp,
	struct mtk_drm_oddmr_binset_cfg_info *binset_cfg_info)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	void *data = NULL;
	uint64_t size;
	int i = 0, j = 0;
	struct mtk_drm_oddmr_binset_cfg_info *dmr_binset_cfg_info;

	ODDMRAPI_LOG("+\n");
	if (!oddmr_data->primary_data->dmr_support) {
		PCPR_ERR("dmr is not support\n");
		return -1;
	}
	if (oddmr_data->dmr_enable > 0) {
		PCPR_ERR("dmr can not init when running\n");
		return -1;
	}
	if (!binset_cfg_info) {
		PCPR_ERR("dmr binset config info is NULL\n");
		return -1;
	}
	if (binset_cfg_info->binset_num > MAX_BINSET_NUM) {
		PCPR_ERR("dmr binset num exceed %d\n", MAX_BINSET_NUM);
		return -1;
	}
	if (binset_cfg_info->binfile_num > MAX_BIN_NUM) {
		PCPR_ERR("dmr bin file num exceed %d\n", MAX_BIN_NUM);
		return -1;
	}

	mutex_lock(&oddmr_data->primary_data->dmr_data_lock);
	dmr_binset_cfg_info = &oddmr_data->primary_data->dmr_binset_cfg_info;
	mtk_drm_oddmr_binset_cfg_info_rst(dmr_binset_cfg_info);
	dmr_binset_cfg_info->binfile_num = binset_cfg_info->binfile_num;
	dmr_binset_cfg_info->binset_num = binset_cfg_info->binset_num;
	dmr_binset_cfg_info->basic_info = binset_cfg_info->basic_info;
	dmr_binset_cfg_info->panel_id = binset_cfg_info->panel_id;
	mtk_drm_dmr_fps_dbv_node_cpy(&dmr_binset_cfg_info->remap_params, &binset_cfg_info->remap_params, true);

	ODDMRLOW_LOG("binfile_num %d\n", dmr_binset_cfg_info->binfile_num);
	ODDMRLOW_LOG("binset_num %d\n", dmr_binset_cfg_info->binset_num);

	for (i = 0; i < dmr_binset_cfg_info->binset_num; i++) {
		mtk_drm_oddmr_binset_info_cpy(&dmr_binset_cfg_info->binset_list[i],
			&binset_cfg_info->binset_list[i], false);

		// DBV internal copy
		size = sizeof(uint32_t) * dmr_binset_cfg_info->binset_list[i].dbv_interval_num;

		data = vmalloc(size);
		if (!data) {
			PCPR_ERR("%s:%d, param buffer alloc fail\n",
				__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data,
			binset_cfg_info->binset_list[i].dbv_interval_node, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dmr_binset_cfg_info->binset_list[i].dbv_interval_node = (uint32_t *)data;

		// DBV internal bin mapping copy
		data = vmalloc(size);
		if (!data) {
			PCPR_ERR("%s:%d, param buffer alloc fail\n",
				__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data,
			binset_cfg_info->binset_list[i].dbv_interval_bin_idx, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dmr_binset_cfg_info->binset_list[i].dbv_interval_bin_idx = (uint32_t *)data;
		for (j = 0; j < dmr_binset_cfg_info->binset_list[i].dbv_interval_num; j++) {
			int idx = dmr_binset_cfg_info->binset_list[i].dbv_interval_bin_idx[j];

			if (idx < -1 || idx >=  MAX_BIN_NUM) {
				PCPR_ERR("%s:%d, found invalid idx [%d][%d] = %d\n", __func__, __LINE__, i, j, idx);
				goto fail;
			}
		}
	}

	if (dmr_binset_cfg_info->remap_params.remap_reduce_offset_num) {
		size = sizeof(uint32_t) * dmr_binset_cfg_info->remap_params.remap_reduce_offset_num;
		data = vmalloc(size);
		if (!data) {
			PCPR_ERR("%s:%d, param buffer alloc fail\n",
				__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data,
			binset_cfg_info->remap_params.remap_reduce_offset_node, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dmr_binset_cfg_info->remap_params.remap_reduce_offset_node = (uint32_t *)data;
	}

	if (dmr_binset_cfg_info->remap_params.remap_reduce_offset_num) {
		size = sizeof(uint32_t) * dmr_binset_cfg_info->remap_params.remap_reduce_offset_num;
		data = vmalloc(size);
		if (!data) {
			PCPR_ERR("%s:%d, param buffer alloc fail\n",
				__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data,
			binset_cfg_info->remap_params.remap_reduce_offset_value, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dmr_binset_cfg_info->remap_params.remap_reduce_offset_value = (uint32_t *)data;
	}

	if (dmr_binset_cfg_info->remap_params.remap_dbv_gain_num) {
		size = sizeof(uint32_t) * dmr_binset_cfg_info->remap_params.remap_dbv_gain_num;
		data = vmalloc(size);
		if (!data) {
			PCPR_ERR("%s:%d, param buffer alloc fail\n",
				__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data,
			binset_cfg_info->remap_params.remap_dbv_gain_node, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dmr_binset_cfg_info->remap_params.remap_dbv_gain_node = (uint32_t *)data;
	}

	if (dmr_binset_cfg_info->remap_params.remap_dbv_gain_num) {
		size = sizeof(uint32_t) * dmr_binset_cfg_info->remap_params.remap_dbv_gain_num;
		data = vmalloc(size);
		if (!data) {
			PCPR_ERR("%s:%d, param buffer alloc fail\n",
				__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data,
			binset_cfg_info->remap_params.remap_dbv_gain_value, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dmr_binset_cfg_info->remap_params.remap_dbv_gain_value = (uint32_t *)data;
	}

	if (oddmr_data->primary_data->dmr_state == ODDMR_INIT_DONE) {
		ODDMRFLOW_LOG("re-init dmr, state %d\n", oddmr_data->primary_data->dmr_state);
		oddmr_data->primary_data->dmr_state = ODDMR_RELOAD;
	}
	atomic_set(&oddmr_data->dmr_data.cur_binset_idx, 0);
	mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);
	return 0;

fail:
	mtk_drm_oddmr_binset_cfg_info_rst(dmr_binset_cfg_info);
	mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);
	return -1;
}

/* common API for dmr/bigdmr */
static void mtk_oddmr_dmr_free_table(
	struct mtk_drm_gem_obj *table[DMR_DBV_TABLE_MAX][DMR_FPS_TABLE_MAX])
{
	int i, j;

	ODDMRAPI_LOG("+\n");
	for(i = 0; i < DMR_DBV_TABLE_MAX; i++) {
		for(j = 0; j < DMR_FPS_TABLE_MAX; j++) {
			if (table[i][j] != NULL) {
				mtk_drm_gem_free_object(&table[i][j]->base);
				table[i][j] = NULL;
			}
		}
	}
}

/* common API for dmr/bigdmr */
static int mtk_oddmr_dmr_alloc_table(struct mtk_ddp_comp *comp,
	struct mtk_drm_gem_obj *table[DMR_DBV_TABLE_MAX][DMR_FPS_TABLE_MAX],
	struct mtk_drm_dmr_cfg_info *dmr_cfg_info)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	uint32_t size;
	void *addr ;
	int ret = -EFAULT;
	int i,j;
	struct mtk_drm_gem_obj *gem = NULL;
	unsigned int dmr_ln_offset = 2048;
	unsigned int dma_buffer_size = 0;

	ODDMRAPI_LOG("+\n");

	if(!dmr_cfg_info) {
		ODDMRFLOW_LOG("%s alloc dmr table fail\n", __func__);
		return ret;
	}

	size = dmr_cfg_info->table_index.table_byte_num;

	for(i=0;i < dmr_cfg_info->table_index.DBV_table_num ;i++) {
		for(j=0;j<dmr_cfg_info->table_index.FPS_table_num;j++) {
			if(dmr_cfg_info->table_index.DC_table_flag)
				addr = dmr_cfg_info->table_content.table_single_DC + i*j*size +j*size;
			else
				addr = dmr_cfg_info->table_content.table_single + i*j*size +j*size;
			ODDMRFLOW_LOG("load_buffer i:%d, j:%d\n", i,j);
			dmr_ln_offset = dmr_cfg_info->dmr_pu_info.compression_mode_ln_offset;
			dma_buffer_size = size;
			if (dmr_ln_offset != 0 && dma_buffer_size % dmr_ln_offset != 0) {
				dma_buffer_size =
					((dma_buffer_size + dmr_ln_offset -1) / dmr_ln_offset) * dmr_ln_offset;
				PCPR_ERR("%s dmr table size does not align to ln_offset\n", __func__);
			}
			gem = mtk_drm_gem_create(comp->mtk_crtc->base.dev,
				(dma_buffer_size + DMR_LN_OFFSET), true);
			if (!gem) {
				PCPR_ERR("%s gem create fail\n", __func__);
				return -EFAULT;
			}
			DDPMSG("%s gem create %p iommu %llx user_addr %p dma_buffer_size %u\n", __func__,
				gem->kvaddr, gem->dma_addr, addr, dma_buffer_size);
			if (addr != NULL)
				memcpy(gem->kvaddr, addr, size);
			table[i][j] = gem;
			if(!(table[i][j]))
				ODDMRFLOW_LOG("%s alloc dmr table fail dbv:%d,fps:%d\n", __func__, i,j);
		}
	}
	ret = 0;
	return ret;
}

/* common API for dmr/bigdmr */
static int mtk_oddmr_get_dmr_cfg_data(struct mtk_ddp_comp *comp,
	struct mtk_drm_dmr_cfg_info *cfg_info, struct mtk_drm_dmr_cfg_info *dmr_cfg_data,
	struct mtk_drm_gem_obj *table[DMR_DBV_TABLE_MAX][DMR_FPS_TABLE_MAX])
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	void *data = NULL;
	uint64_t size;
	int i, j;

	ODDMRAPI_LOG("+\n");

	dmr_cfg_data->basic_info = cfg_info->basic_info;
	dmr_cfg_data->dbv_fps_type_num = cfg_info->dbv_fps_type_num;
	mtk_drm_dmr_static_cfg_cpy(&dmr_cfg_data->static_cfg, &cfg_info->static_cfg, true);
	for (i = 0; i < dmr_cfg_data->dbv_fps_type_num; i++) {
		mtk_drm_dmr_fps_dbv_node_cpy(&dmr_cfg_data->fps_dbv_node[i],
			&cfg_info->fps_dbv_node[i], true);
		mtk_drm_dmr_fps_dbv_change_cfg_cpy(&dmr_cfg_data->fps_dbv_change_cfg[i],
			&cfg_info->fps_dbv_change_cfg[i], true);
	}
	mtk_drm_dmr_table_index_cpy(&dmr_cfg_data->table_index, &cfg_info->table_index, true);
	mtk_drm_dmr_table_content_cpy(&dmr_cfg_data->table_content, &cfg_info->table_content, true);
	mtk_drm_oddmr_partial_update_params_cpy(&dmr_cfg_data->dmr_pu_info, &cfg_info->dmr_pu_info, true);
	dmr_cfg_data->panel_id = cfg_info->panel_id;

	if (oddmr_data->dmr_data.max_table_size < dmr_cfg_data->table_index.table_byte_num)
		oddmr_data->dmr_data.max_table_size = dmr_cfg_data->table_index.table_byte_num;

	ODDMRLOW_LOG("basic_info.panel_id_len %d\n", dmr_cfg_data->basic_info.panel_id_len);
	ODDMRLOW_LOG("basic_info.panel_width %d\n", dmr_cfg_data->basic_info.panel_width);
	ODDMRLOW_LOG("basic_info.panel_height %d\n", dmr_cfg_data->basic_info.panel_height);
	ODDMRLOW_LOG("basic_info.catch_bit %d\n", dmr_cfg_data->basic_info.catch_bit);
	ODDMRLOW_LOG("basic_info.blank_bit %d\n", dmr_cfg_data->basic_info.blank_bit);
	ODDMRLOW_LOG("basic_info.zero_bit %d\n", dmr_cfg_data->basic_info.zero_bit);
	ODDMRLOW_LOG("basic_info.h_num %d\n", dmr_cfg_data->basic_info.h_num);
	ODDMRLOW_LOG("basic_info.v_num %d\n", dmr_cfg_data->basic_info.v_num);
	ODDMRLOW_LOG("dmr_pu_info.is_compression_mode %d\n",
		dmr_cfg_data->dmr_pu_info.is_compression_mode);
	ODDMRLOW_LOG("dmr_pu_info.compression_mode_ln_offset %d\n",
		dmr_cfg_data->dmr_pu_info.compression_mode_ln_offset);
	ODDMRLOW_LOG("dbv_fps_type_num:%d\n", dmr_cfg_data->dbv_fps_type_num);
	ODDMRLOW_LOG("table_byte_num %d\n", dmr_cfg_data->table_index.table_byte_num);
	ODDMRLOW_LOG("dmr_pu_info.slice_num %d\n", dmr_cfg_data->dmr_pu_info.slice_num);
	ODDMRLOW_LOG("table_byte_num %d\n", dmr_cfg_data->table_index.table_byte_num);
	ODDMRLOW_LOG("max table byte num %d\n", oddmr_data->dmr_data.max_table_size);

	if (dmr_cfg_data->static_cfg.reg_num > PQ_MAX_REG_NUM ||
		dmr_cfg_data->table_index.DBV_table_num > 1 ||
		dmr_cfg_data->table_index.FPS_table_num > 1) {
		PCPR_ERR("%s:%d, dmr_cfg_data data invalid\n", __func__, __LINE__);
		goto fail;
	}

	for (i = 0; i < dmr_cfg_data->dbv_fps_type_num; i++) {
		if (dmr_cfg_data->fps_dbv_change_cfg[i].reg_num > PQ_MAX_REG_NUM ||
		dmr_cfg_data->fps_dbv_node[i].DBV_num > CUS_MAX_DBV_NUM ||
		dmr_cfg_data->fps_dbv_node[i].FPS_num > CUS_MAX_FPS_NUM) {
			PCPR_ERR("%s:%d, dmr_cfg_data data invalid\n", __func__, __LINE__);
			goto fail;
		}
	}

	if(dmr_cfg_data->static_cfg.reg_num) {
		size = sizeof(uint32_t) * dmr_cfg_data->static_cfg.reg_num;
		data = vmalloc(size);
		if (!data) {
			PCPR_ERR("%s:%d, param buffer alloc fail\n",
				__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data,
			cfg_info->static_cfg.reg_value, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dmr_cfg_data->static_cfg.reg_value = (uint32_t *)data;

		data = vmalloc(size);
		if (!data) {
			PCPR_ERR("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data,
			cfg_info->static_cfg.reg_offset, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dmr_cfg_data->static_cfg.reg_offset = (uint32_t *)data;

		data = vmalloc(size);
		if (!data) {
			PCPR_ERR("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data,
			cfg_info->static_cfg.reg_mask, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dmr_cfg_data->static_cfg.reg_mask = (uint32_t *)data;
	}

	for (i = 0; i < dmr_cfg_data->dbv_fps_type_num; i++) {
		if(dmr_cfg_data->fps_dbv_node[i].DBV_num) {
			ODDMRLOW_LOG("dmr copy dbv node: %d", dmr_cfg_data->fps_dbv_node[i].DBV_num);
			size = sizeof(uint32_t) * dmr_cfg_data->fps_dbv_node[i].DBV_num;
			data = vmalloc(size);
			if (!data) {
				PCPR_ERR("%s:%d, param buffer alloc fail\n",
				__func__, __LINE__);
				goto fail;
			}
			if (copy_from_user(data,
				cfg_info->fps_dbv_node[i].DBV_node, size)) {
				PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
				goto fail;
			}
			dmr_cfg_data->fps_dbv_node[i].DBV_node = (uint32_t *)data;
		}

		if(dmr_cfg_data->fps_dbv_node[i].FPS_num) {
			ODDMRLOW_LOG("dmr copy fps node: %d", dmr_cfg_data->fps_dbv_node[i].FPS_num);
			size = sizeof(uint32_t) * dmr_cfg_data->fps_dbv_node[i].FPS_num;
			data = vmalloc(size);
			if (!data) {
				PCPR_ERR("%s:%d, param buffer alloc fail\n",
				__func__, __LINE__);
				goto fail;
			}
			if (copy_from_user(data,
				cfg_info->fps_dbv_node[i].FPS_node, size)) {
				PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
				goto fail;
			}
			dmr_cfg_data->fps_dbv_node[i].FPS_node = (uint32_t *)data;
		}

		if(dmr_cfg_data->fps_dbv_node[i].remap_reduce_offset_num) {
			ODDMRLOW_LOG("dmr copy remap node: %d", dmr_cfg_data->fps_dbv_node[i].remap_reduce_offset_num);
			size = sizeof(uint32_t) * dmr_cfg_data->fps_dbv_node[i].remap_reduce_offset_num;
			data = vmalloc(size);
			if (!data) {
				PCPR_ERR("%s:%d, param buffer alloc fail\n",
				__func__, __LINE__);
				goto fail;
			}
			if (copy_from_user(data,
				cfg_info->fps_dbv_node[i].remap_reduce_offset_node, size)) {
				PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
				goto fail;
			}
			dmr_cfg_data->fps_dbv_node[i].remap_reduce_offset_node = (uint32_t *)data;
		}

		if(dmr_cfg_data->fps_dbv_node[i].remap_reduce_offset_num) {
			ODDMRLOW_LOG("dmr copy remap node: %d", dmr_cfg_data->fps_dbv_node[i].remap_reduce_offset_num);
			size = sizeof(uint32_t) * dmr_cfg_data->fps_dbv_node[i].remap_reduce_offset_num;
			data = vmalloc(size);
			if (!data) {
				PCPR_ERR("%s:%d, param buffer alloc fail\n",
					__func__, __LINE__);
				goto fail;
			}
			if (copy_from_user(data,
				cfg_info->fps_dbv_node[i].remap_reduce_offset_value, size)) {
				PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
				goto fail;
			}
			dmr_cfg_data->fps_dbv_node[i].remap_reduce_offset_value = (uint32_t *)data;
		}

		if(dmr_cfg_data->fps_dbv_node[i].remap_dbv_gain_num) {
			ODDMRLOW_LOG("dmr copy remap dbv node: %d", dmr_cfg_data->fps_dbv_node[i].remap_dbv_gain_num);
			size = sizeof(uint32_t) * dmr_cfg_data->fps_dbv_node[i].remap_dbv_gain_num;
			data = vmalloc(size);
			if (!data) {
				PCPR_ERR("%s:%d, param buffer alloc fail\n",
					__func__, __LINE__);
				goto fail;
			}
			if (copy_from_user(data,
				cfg_info->fps_dbv_node[i].remap_dbv_gain_node, size)) {
				PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
				goto fail;
			}
			dmr_cfg_data->fps_dbv_node[i].remap_dbv_gain_node = (uint32_t *)data;
		}

		if(dmr_cfg_data->fps_dbv_node[i].remap_dbv_gain_num) {
			ODDMRLOW_LOG("dmr copy remap dbv node: %d", dmr_cfg_data->fps_dbv_node[i].remap_dbv_gain_num);
			size = sizeof(uint32_t) * dmr_cfg_data->fps_dbv_node[i].remap_dbv_gain_num;
			data = vmalloc(size);
			if (!data) {
				PCPR_ERR("%s:%d, param buffer alloc fail\n",
					__func__, __LINE__);
				goto fail;
			}
			if (copy_from_user(data,
				cfg_info->fps_dbv_node[i].remap_dbv_gain_value, size)) {
				PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
				goto fail;
			}
			dmr_cfg_data->fps_dbv_node[i].remap_dbv_gain_value = (uint32_t *)data;
		}

		if(dmr_cfg_data->fps_dbv_change_cfg[i].reg_num){
			size = sizeof(uint32_t) * dmr_cfg_data->fps_dbv_change_cfg[i].reg_num;
			data = vmalloc(size);
			if (!data) {
				PCPR_ERR("%s:%d, param buffer alloc fail\n",
				__func__, __LINE__);
				goto fail;
			}
			if (copy_from_user(data,
				cfg_info->fps_dbv_change_cfg[i].reg_offset, size)) {
				PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
				goto fail;
			}
			dmr_cfg_data->fps_dbv_change_cfg[i].reg_offset = (uint32_t *)data;

			data = vmalloc(size);
			if (!data) {
				PCPR_ERR("%s:%d, param buffer alloc fail\n",
				__func__, __LINE__);
				goto fail;
			}
			if (copy_from_user(data,
				cfg_info->fps_dbv_change_cfg[i].reg_mask, size)) {
				PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
				goto fail;
			}
			dmr_cfg_data->fps_dbv_change_cfg[i].reg_mask = (uint32_t *)data;

			size = sizeof(uint32_t) * dmr_cfg_data->fps_dbv_node[i].FPS_num
				* dmr_cfg_data->fps_dbv_node[i].DBV_num * dmr_cfg_data->fps_dbv_change_cfg[i].reg_num;
			data = vmalloc(size);
			if (!data) {
				PCPR_ERR("%s:%d, param buffer alloc fail\n",
				__func__, __LINE__);
				goto fail;
			}

			if (dmr_cfg_data->fps_dbv_node[i].DC_flag) {
				if (copy_from_user(data, cfg_info->fps_dbv_change_cfg[i].reg_DC_value, size)) {
					PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
					goto fail;
				}
				dmr_cfg_data->fps_dbv_change_cfg[i].reg_DC_value= (uint32_t *)data;
			} else{
				if (copy_from_user(data, cfg_info->fps_dbv_change_cfg[i].reg_value, size)) {
					PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
					goto fail;
				}
				dmr_cfg_data->fps_dbv_change_cfg[i].reg_value= (uint32_t *)data;
			}
		}
	}

	if(dmr_cfg_data->table_index.DBV_table_num){
		ODDMRLOW_LOG("dmr copy DBV table index: %d", dmr_cfg_data->table_index.DBV_table_num);
		size = sizeof(uint32_t) * dmr_cfg_data->table_index.DBV_table_num;
		data = vmalloc(size);
		if (!data) {
			PCPR_ERR("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data,
			cfg_info->table_index.DBV_table_idx, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dmr_cfg_data->table_index.DBV_table_idx = (uint32_t *)data;
	}

	if (dmr_cfg_data->table_index.FPS_table_num) {
		ODDMRLOW_LOG("dmr copy FPS table index: %d", dmr_cfg_data->table_index.FPS_table_num);
		size = sizeof(uint32_t) * dmr_cfg_data->table_index.FPS_table_num;
		data = vmalloc(size);
		if (!data) {
			PCPR_ERR("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data,
			cfg_info->table_index.FPS_table_idx, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dmr_cfg_data->table_index.FPS_table_idx = (uint32_t *)data;
	}
	if (dmr_cfg_data->table_index.table_byte_num) {
		unsigned int DBV_table_num = dmr_cfg_data->table_index.DBV_table_num;
		unsigned int FPS_table_num = dmr_cfg_data->table_index.FPS_table_num;
		unsigned int table_byte_num = dmr_cfg_data->table_index.table_byte_num;

		if (table_byte_num == 0 || DBV_table_num == 0 || FPS_table_num == 0 ||
			DBV_table_num > 1 || FPS_table_num > 1) {
			PCPR_ERR("%s:%d, table size invalid DBV_table_num=%d FPS_table_num=%d table_byte_num=%d\n",
				__func__, __LINE__, DBV_table_num, FPS_table_num, table_byte_num);
			goto fail;
		}
		size = table_byte_num * DBV_table_num * FPS_table_num;
		data = vmalloc(size);
		if (!data) {
			PCPR_ERR("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (dmr_cfg_data->table_index.DC_table_flag) {
			if (copy_from_user(data, cfg_info->table_content.table_single_DC, size)) {
				PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
				goto fail;
			}
			dmr_cfg_data->table_content.table_single_DC = (unsigned char *)data;
		}else{
			if (copy_from_user(data, cfg_info->table_content.table_single, size)) {
				PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
				goto fail;
			}
			dmr_cfg_data->table_content.table_single = (unsigned char *)data;
		}
		ODDMRLOW_LOG("%s DBV_table_num=%d FPS_table_num=%d table_byte_num=%d\n", __func__,
			DBV_table_num, FPS_table_num, table_byte_num);
		if (mtk_oddmr_dmr_alloc_table(comp, table, dmr_cfg_data)) {
			PCPR_ERR("dmr alloc table fail\n");
			goto fail;
		}
		if (dmr_cfg_data->table_index.DC_table_flag) {
			if (dmr_cfg_data->table_content.table_single_DC)
				vfree(dmr_cfg_data->table_content.table_single_DC);
			dmr_cfg_data->table_content.table_single_DC = NULL;
		} else {
			if (dmr_cfg_data->table_content.table_single)
				vfree(dmr_cfg_data->table_content.table_single);
			dmr_cfg_data->table_content.table_single = NULL;
		}
	}

	if(dmr_cfg_data->dmr_pu_info.slice_num) {
		size = sizeof(uint32_t) * dmr_cfg_data->dmr_pu_info.slice_num;
		data = vmalloc(size);
		if (!data) {
			PCPR_ERR("%s:%d, param buffer alloc fail\n",
				__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data,
			cfg_info->dmr_pu_info.slice_size, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dmr_cfg_data->dmr_pu_info.slice_size = (uint32_t *)data;

		data = vmalloc(size);
		if (!data) {
			PCPR_ERR("%s:%d, param buffer alloc fail\n",
			__func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data,
			cfg_info->dmr_pu_info.slice_height, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dmr_cfg_data->dmr_pu_info.slice_height = (uint32_t *)data;
	}
	return 0;

fail:
	mtk_drm_dmr_cfg_info_rst(dmr_cfg_data);
	return -EFAULT;
}

int mtk_oddmr_dmr_init(struct mtk_ddp_comp *comp, struct mtk_drm_dmr_cfg_info *cfg_info)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_dmr_cfg_info *dmr_cfg_data = NULL;
	int ret = 0;
	struct mtk_oddmr_panelid expect_panel_id = {0};
	struct mtk_drm_oddmr_binset_info *dmr_binset = NULL;
	unsigned int cur_dbv, cur_binset_idx;
	int i = 0, j = 0;
	static unsigned int load_bin_num;

	ODDMRAPI_LOG("+\n");
	oddmr_data = comp_to_oddmr(comp);
	if (!oddmr_data->primary_data->dmr_support) {
		PCPR_ERR("dmr is not support\n");
		return -1;
	}
	if (oddmr_data->dmr_enable > 0) {
		PCPR_ERR("dmr can not init when running\n");
		return -1;
	}
	if(!cfg_info){
		PCPR_ERR("dmr config info is NULL\n");
		return -1;
	}
	if (oddmr_data->primary_data->dmr_state == ODDMR_INIT_DONE) {
		PCPR_ERR("dmr bin can not load when dmr_state is ODDMR_INIT_DONE\n");
		return -1;
	}

	mutex_lock(&oddmr_data->primary_data->dmr_data_lock);
	if (oddmr_data->primary_data->dmr_state == ODDMR_RELOAD) {
		//need release previous bin info
		for (i = 0; i < MAX_BIN_NUM; i++) {
			dmr_cfg_data = &oddmr_data->primary_data->dmr_multi_bin[i];
			mtk_oddmr_dmr_free_table(oddmr_data->dmr_data.mura_table[i]);
			mtk_drm_dmr_cfg_info_rst(dmr_cfg_data);
			oddmr_data->dmr_data.dmr_lib_stg1_all_bypass[i] = 0;
		}
		load_bin_num = 0;
		oddmr_data->dmr_data.max_table_size = 0;
		oddmr_data->primary_data->dmr_state = ODDMR_INVALID;
		ODDMRFLOW_LOG("re-load dmr bin info, dmr_state:%d\n", oddmr_data->primary_data->dmr_state);
	}

	if (load_bin_num < oddmr_data->primary_data->dmr_binset_cfg_info.binfile_num) {
		load_bin_num ++;
		dmr_cfg_data = &oddmr_data->primary_data->dmr_multi_bin[load_bin_num - 1];
		if (mtk_oddmr_get_dmr_cfg_data(comp, cfg_info, dmr_cfg_data,
			oddmr_data->dmr_data.mura_table[load_bin_num - 1])) {
			load_bin_num --;
			mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);
			PCPR_ERR("get dmr config data fail\n");
			return -1;
		}
		ODDMRFLOW_LOG("load_bin_num=%d\n", load_bin_num);
		if (load_bin_num < oddmr_data->primary_data->dmr_binset_cfg_info.binfile_num) {
			mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);
			return 0;
		} else { // load_bin_num == oddmr_data->primary_data->dmr_binset_cfg_info.binfile_num
			mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);
			goto __load_done;
		}
	} else {
		mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);
		PCPR_ERR("load too many dmr bin files\n");
		return -1;
	}

__load_done:
	/* keep track of chg anytime */
	mutex_lock(&oddmr_data->primary_data->timing_lock);
	cur_dbv = oddmr_data->primary_data->current_timing.bl_level;
	mutex_unlock(&oddmr_data->primary_data->timing_lock);

	mutex_lock(&oddmr_data->primary_data->dmr_data_lock);
	cur_binset_idx = atomic_read(&oddmr_data->dmr_data.cur_binset_idx);
	dmr_binset = &oddmr_data->primary_data->dmr_binset_cfg_info.binset_list[cur_binset_idx];
	//dbv mode lookup
	for(i = 1; i < dmr_binset->dbv_interval_num; i++)
		if(cur_dbv <= dmr_binset->dbv_interval_node[i])
			break;
	i--;
	atomic_set(&oddmr_data->dmr_data.cur_bin_idx, dmr_binset->dbv_interval_bin_idx[i]);
	//DBV_internal_bin_mapping == -1: in current DBV, DMR should disable
	if (dmr_binset->dbv_interval_bin_idx[i] == -1) {
		oddmr_data->primary_data->dmr_state = ODDMR_INIT_DONE;
		mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);
		ODDMRFLOW_LOG("In current DBV range, DMR should off");
		return 0;
	}
	if (dmr_binset->dbv_interval_bin_idx[i] < 0 || dmr_binset->dbv_interval_bin_idx[i] >= MAX_BIN_NUM) {
		mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);
		PCPR_ERR("dbv_interval_bin_idx overflow!\n");
		return -1;
	}
	dmr_cfg_data =
		&oddmr_data->primary_data->dmr_multi_bin[dmr_binset->dbv_interval_bin_idx[i]];
	if (!dmr_cfg_data) {
		mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);
		PCPR_ERR("dmr_cfg_data null!\n");
		return -1;
	}

	if (dmr_cfg_data->basic_info.panel_id_len > 16) {
		mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);
		PCPR_ERR("panelid len %d invalid!\n", dmr_cfg_data->basic_info.panel_id_len);
		return -1;
	}
	expect_panel_id.len = dmr_cfg_data->basic_info.panel_id_len;
	memcpy(expect_panel_id.data, dmr_cfg_data->basic_info.panel_id, expect_panel_id.len);

	if (!mtk_oddmr_match_panelid(&oddmr_data->primary_data->panelid, &expect_panel_id)) {
		mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);
		PCPR_ERR("panelid does not match\n");
		return -1;
	}

	for (i = 0; i < oddmr_data->primary_data->dmr_binset_cfg_info.binfile_num; i++) {
		dmr_cfg_data = &oddmr_data->primary_data->dmr_multi_bin[i];
		for (j = 0; j < dmr_cfg_data->static_cfg.reg_num; j++) {
			if (dmr_cfg_data->static_cfg.reg_offset[j] == DISP_ODDMR_TOP_DMR_BYPASS) {
				oddmr_data->dmr_data.dmr_lib_stg1_all_bypass[i] =
					dmr_cfg_data->static_cfg.reg_value[j] >>
					REG_FLD_SHIFT(REG_DMR_LIB_STG1_ALL_BYPASS);
				break;
			}
		}
	}

	oddmr_data->primary_data->dmr_state = ODDMR_INIT_DONE;
	mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);

	return ret;
}

int mtk_oddmr_bigdmr_init(struct mtk_ddp_comp *comp,
	struct mtk_drm_oddmr_dmr_bin_wrap *bin_wrap)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_oddmr_dmr_bin_wrap *bigdmr_bin_wrap = NULL;
	unsigned int i = 0;

	ODDMRAPI_LOG("+\n");
	if (!oddmr_data->primary_data->dmr_support) {
		PCPR_ERR("dmr is not support\n");
		return -1;
	}
	if(!bin_wrap){
		PCPR_ERR("bigdmr bin_wrap info is NULL\n");
		return -1;
	}
	bigdmr_bin_wrap = &oddmr_data->primary_data->bigdmr_bin_wrap;
	if (oddmr_data->primary_data->bigdmr_state == ODDMR_INIT_DONE) {
		//need release previous bin info
		for (i = 0; i < MAX_BIN_NUM; i++) {
			mtk_oddmr_dmr_free_table(oddmr_data->dmr_data.bigdmr_mura_table[i]);
			mtk_drm_dmr_cfg_info_rst(&bigdmr_bin_wrap->cfg_info[i]);
		}
		oddmr_data->primary_data->bigdmr_state = ODDMR_INVALID;
		ODDMRFLOW_LOG("re-load bigdmr bin info, dmr_state:%d\n", oddmr_data->primary_data->bigdmr_state);
	}
	for (i = 0; i < oddmr_data->primary_data->dmr_binset_cfg_info.binfile_num; i++) {
		if (mtk_oddmr_get_dmr_cfg_data(comp, &bin_wrap->cfg_info[i],
			&bigdmr_bin_wrap->cfg_info[i], oddmr_data->dmr_data.bigdmr_mura_table[i])) {
			PCPR_ERR("get dmr config data fail\n");
			return -1;
		}
	}
	oddmr_data->primary_data->bigdmr_state = ODDMR_INIT_DONE;

	return 0;
}

int mtk_oddmr_dmr_cus_own_data_init(struct mtk_ddp_comp *comp,
	struct cus_own_data *dmr_cus_own_data)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct cus_own_data *cus_data = &oddmr_data->primary_data->dmr_cus_own_data;
	unsigned int cus_data_state = atomic_read(&oddmr_data->dmr_data.cus_own_data_state);
	void *data;
	int ret = 0;

	ODDMRAPI_LOG("+\n");
	if (!oddmr_data->primary_data->dmr_support) {
		PCPR_ERR("dmr is not support\n");
		goto fail;
	}
	if(!dmr_cus_own_data) {
		PCPR_ERR("dmr customer own data is NULL\n");
		goto fail;
	}

	mutex_lock(&oddmr_data->primary_data->dmr_cus_own_data_lock);
	/* reload customer setting info */
	if(cus_data_state) {
		/* 1.set customer own data to invalid */
		atomic_set(&oddmr_data->dmr_data.cus_own_data_state, 0);
		/* 2.free old customer own data */
		cus_data->size = 0;
		if(cus_data->data) {
			vfree(cus_data->data);
			cus_data->data = NULL;
		}
	}

	/* customer own data internal copy */
	cus_data->size = dmr_cus_own_data->size;

	if(cus_data->size){
		data = vmalloc(cus_data->size);
		if (!data) {
			PCPR_ERR("%s %d, param buffer alloc fail\n", __func__, __LINE__);
			goto fail;
		}
		ret = copy_from_user(data, dmr_cus_own_data->data, cus_data->size);
		if (ret) {
			PCPR_ERR("%s %d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		cus_data->data = data;
	}
	atomic_set(&oddmr_data->dmr_data.cus_own_data_state, 1);
	mutex_unlock(&oddmr_data->primary_data->dmr_cus_own_data_lock);
	return 0;

fail:
	if (cus_data->data) {
		vfree(cus_data->data);
		cus_data->data = NULL;
	}
	mutex_unlock(&oddmr_data->primary_data->dmr_cus_own_data_lock);

	return -1;
}

int mtk_oddmr_dmr_cus_binset_init(struct mtk_ddp_comp *comp,
	struct mtk_drm_oddmr_binset_cfg_info *cus_binset_info)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_oddmr_binset_cfg_info *dmr_cus_binset_info =
		&oddmr_data->primary_data->dmr_cus_binset_info;
	struct mtk_drm_oddmr_binset_info *dst_binset, *src_binset;
	struct mtk_drm_dmr_fps_dbv_node *remap_params = NULL;
	void *data;
	unsigned int i, j;
	unsigned int binset_state;
	int ret = 0;
	uint64_t size;

	ODDMRAPI_LOG("+\n");
	if (!oddmr_data->primary_data->dmr_support) {
		PCPR_ERR("dmr is not support\n");
		return -1;
	}
	if(!cus_binset_info) {
		PCPR_ERR("dmr customer binset info is NULL\n");
		return -1;
	}
	if(cus_binset_info->binset_num > MAX_BINSET_NUM){
		PCPR_ERR("dmr cus binset num exceed %d\n", MAX_BINSET_NUM);
		return -1;
	}
	if(cus_binset_info->binfile_num > MAX_BIN_NUM){
		PCPR_ERR("dmr cus bin file num exceed %d\n", MAX_BIN_NUM);
		return -1;
	}

	mutex_lock(&oddmr_data->primary_data->dmr_data_lock);
	/* reload customer setting info */
	binset_state = atomic_read(&oddmr_data->dmr_data.cus_binset_state);
	if(binset_state) {
		/* 1.set customer bisnet config info to invalid */
		atomic_set(&oddmr_data->dmr_data.cus_binset_state, 0);
		/* 2.free old customer bisnet cofig info */
		mtk_drm_oddmr_binset_cfg_info_rst(dmr_cus_binset_info);
	}
	/* customer binset config internal copy */
	dmr_cus_binset_info->binfile_num = cus_binset_info->binfile_num;
	dmr_cus_binset_info->binset_num = cus_binset_info->binset_num;
	dmr_cus_binset_info->basic_info = cus_binset_info->basic_info;
	dmr_cus_binset_info->panel_id = cus_binset_info->panel_id;
	mtk_drm_dmr_fps_dbv_node_cpy(&dmr_cus_binset_info->remap_params, &cus_binset_info->remap_params, true);

	for (i = 0; i < dmr_cus_binset_info->binset_num; i++) {
		dst_binset = &dmr_cus_binset_info->binset_list[i];
		mtk_drm_oddmr_binset_info_cpy(dst_binset, &cus_binset_info->binset_list[i], false);
		// DBV internal copy
		size = sizeof(uint32_t) * dst_binset->dbv_interval_num;
		data =  vmalloc(size);
		if (!data) {
			PCPR_ERR("%s %d, param buffer alloc fail\n", __func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data, cus_binset_info->binset_list[i].dbv_interval_node, size)) {
			PCPR_ERR("%s %d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dst_binset->dbv_interval_node = (uint32_t *)data;

		data =  vmalloc(size);
		if (!data) {
			PCPR_ERR("%s %d, param buffer alloc fail\n", __func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data, cus_binset_info->binset_list[i].dbv_interval_bin_idx, size)) {
			PCPR_ERR("%s %d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		dst_binset->dbv_interval_bin_idx = (uint32_t *)data;
		for (j = 0; j < dst_binset->dbv_interval_num; j++) {
			int idx = dst_binset->dbv_interval_bin_idx[j];

			if (idx < -1 || idx >=  MAX_BINSET_NUM) {
				PCPR_ERR("%s:%d, found invalid idx [%d][%d] = %d\n", __func__, __LINE__, i, j, idx);
				goto fail;
			}
		}
	}
	/* customer binset remap internal copy */
	remap_params = &dmr_cus_binset_info->remap_params;
	if (remap_params->remap_dbv_gain_num > 0) {
		size = sizeof(uint32_t) * remap_params->remap_dbv_gain_num;
		data =  vmalloc(size);
		if (!data) {
			PCPR_ERR("%s %d, param buffer alloc fail\n", __func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data,
			cus_binset_info->remap_params.remap_dbv_gain_node, size)) {
			PCPR_ERR("%s %d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		remap_params->remap_dbv_gain_node = (uint32_t *)data;

		data =  vmalloc(size);
		if (!data) {
			PCPR_ERR("%s %d, param buffer alloc fail\n", __func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data,
			cus_binset_info->remap_params.remap_dbv_gain_value, size)) {
			PCPR_ERR("%s %d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		remap_params->remap_dbv_gain_value = (uint32_t *)data;
	}
	if (remap_params->remap_reduce_offset_num > 0) {
		size = sizeof(uint32_t) * remap_params->remap_reduce_offset_num;
		data = vmalloc(size);
		if (!data) {
			PCPR_ERR("%s %d, param buffer alloc fail\n", __func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data,
			cus_binset_info->remap_params.remap_reduce_offset_node, size)) {
			PCPR_ERR("%s %d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		remap_params->remap_reduce_offset_node = (uint32_t *)data;

		data =  vmalloc(size);
		if (!data) {
			PCPR_ERR("%s %d, param buffer alloc fail\n", __func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data,
			cus_binset_info->remap_params.remap_reduce_offset_value, size)) {
			PCPR_ERR("%s %d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		remap_params->remap_reduce_offset_value = (uint32_t *)data;
	}
	atomic_set(&oddmr_data->dmr_data.cus_binset_state, 1);
	mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);

	atomic_set(&oddmr_data->dmr_data.dmr_timing_state, 1);
	return 0;

fail:
	mtk_drm_oddmr_binset_cfg_info_rst(dmr_cus_binset_info);
	mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);
	return -1;
}

int mtk_oddmr_dmr_cus_setting_init(struct mtk_ddp_comp *comp,
	struct mtk_drm_cus_setting_info *cus_setting_info)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_cus_setting_info *dmr_cus_setting_info = NULL;
	struct mtk_drm_dmr_fps_dbv_node *fps_dbv_node = NULL;
	struct mtk_drm_dmr_fps_dbv_change_cfg *fps_dbv_chg = NULL;
	void *data;
	int i, j;
	unsigned int setting_state;
	int ret = 0;
	uint64_t size;

	ODDMRAPI_LOG("+\n");
	oddmr_data = comp_to_oddmr(comp);
	if (!oddmr_data->primary_data->dmr_support) {
		PCPR_ERR("dmr is not support\n");
		return -1;
	}
	if(!cus_setting_info){
		PCPR_ERR("dmr customer setting info is NULL\n");
		return -1;
	}
	if (cus_setting_info->dbv_mode_num > MAX_DBV_MODE_NUM) {
		PCPR_ERR("dmr customer dbv_mode_num %d invalid\n", cus_setting_info->dbv_mode_num);
		return -1;
	}
	mutex_lock(&oddmr_data->primary_data->dmr_data_lock);
	dmr_cus_setting_info = &oddmr_data->primary_data->dmr_cus_setting_info;
	/* reload customer setting info */
	setting_state = atomic_read(&oddmr_data->dmr_data.cus_setting_state);
	if(setting_state) {
		/* 1.set customer bisnet config info to invalid */
		atomic_set(&oddmr_data->dmr_data.cus_setting_state, 0);
		/* 2.free old customer bisnet cofig info */
		mtk_drm_cus_setting_info_rst(dmr_cus_setting_info);
	}
	/* customer fps_dbv setting internal copy */
	dmr_cus_setting_info->dbv_mode_num = cus_setting_info->dbv_mode_num;
	dmr_cus_setting_info->default_dbv_mode = cus_setting_info->default_dbv_mode;
	dmr_cus_setting_info->dbv_fps_type_num = cus_setting_info->dbv_fps_type_num;
	for (i = 0; i < MAX_DBV_MODE_NUM; i++) {
		for (j = 0; j < DBV_FPS_TYPE_NUM; j++) {
			mtk_drm_dmr_fps_dbv_node_cpy(&dmr_cus_setting_info->fps_dbv_node[i][j],
				&cus_setting_info->fps_dbv_node[i][j], true);
			mtk_drm_dmr_fps_dbv_change_cfg_cpy(&dmr_cus_setting_info->fps_dbv_change_cfg[i][j],
				&cus_setting_info->fps_dbv_change_cfg[i][j], true);
		}
	}

	for (i = 0; i < dmr_cus_setting_info->dbv_mode_num; i++) {
		for (j = 0; j < dmr_cus_setting_info->dbv_fps_type_num; j++) {
			/* customer fps_dbv node copy */
			fps_dbv_node = &dmr_cus_setting_info->fps_dbv_node[i][j];
			/* DBV node copy */
			if(fps_dbv_node->DBV_num) {
				size = sizeof(uint32_t) * fps_dbv_node->DBV_num;
				data = vmalloc(size);
				if (!data) {
					PCPR_ERR("%s:%d, param buffer alloc fail\n", __func__, __LINE__);
					goto fail;
				}
				if (copy_from_user(data, cus_setting_info->fps_dbv_node[i][j].DBV_node, size)) {
					PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
					goto fail;
				}
				fps_dbv_node->DBV_node = (uint32_t *)data;
			}
			/* FPS node copy */
			if (fps_dbv_node->FPS_num) {
				size = sizeof(uint32_t) * fps_dbv_node->FPS_num;
				data = vmalloc(size);
				if (!data) {
					PCPR_ERR("%s:%d, param buffer alloc fail\n", __func__, __LINE__);
					goto fail;
				}
				if (copy_from_user(data, cus_setting_info->fps_dbv_node[i][j].FPS_node, size)) {
					PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
					goto fail;
				}
				fps_dbv_node->FPS_node = (uint32_t *)data;
			}
			/* remap reduce offset copy */
			if (fps_dbv_node->remap_reduce_offset_num) {
				size = sizeof(uint32_t) * fps_dbv_node->remap_reduce_offset_num;
				data = vmalloc(size);
				if (!data) {
					PCPR_ERR("%s:%d, param buffer alloc fail\n", __func__, __LINE__);
					goto fail;
				}
				if (copy_from_user(data,
					cus_setting_info->fps_dbv_node[i][j].remap_reduce_offset_node, size)) {
					PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
					goto fail;
				}
				fps_dbv_node->remap_reduce_offset_node = (uint32_t *)data;

				data = vmalloc(size);
				if (!data) {
					PCPR_ERR("%s:%d, param buffer alloc fail\n", __func__, __LINE__);
					goto fail;
				}
				if (copy_from_user(data,
					cus_setting_info->fps_dbv_node[i][j].remap_reduce_offset_value, size)) {
					PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
					goto fail;
				}
				fps_dbv_node->remap_reduce_offset_value = (uint32_t *)data;
			}
			/* remap dbv gain copy */
			if (fps_dbv_node->remap_dbv_gain_num) {
				size = sizeof(uint32_t) * fps_dbv_node->remap_dbv_gain_num;
				data = vmalloc(size);
				if (!data) {
					PCPR_ERR("%s:%d, param buffer alloc fail\n", __func__, __LINE__);
					goto fail;
				}
				if (copy_from_user(data,
					cus_setting_info->fps_dbv_node[i][j].remap_dbv_gain_node, size)) {
					PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
					goto fail;
				}
				fps_dbv_node->remap_dbv_gain_node = (uint32_t *)data;

				data = vmalloc(size);
				if (!data) {
					PCPR_ERR("%s:%d, param buffer alloc fail\n", __func__, __LINE__);
					goto fail;
				}
				if (copy_from_user(data,
					cus_setting_info->fps_dbv_node[i][j].remap_dbv_gain_value, size)) {
					PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
					goto fail;
				}
				fps_dbv_node->remap_dbv_gain_value = (uint32_t *)data;
			}
			/* dbv_fps change config copy */
			fps_dbv_chg = &dmr_cus_setting_info->fps_dbv_change_cfg[i][j];
			if(fps_dbv_chg->reg_num) {
				size = sizeof(uint32_t) * fps_dbv_chg->reg_num;
				data = vmalloc(size);
				if (!data) {
					PCPR_ERR("%s:%d, param buffer alloc fail\n", __func__, __LINE__);
					goto fail;
				}
				if (copy_from_user(data, cus_setting_info->fps_dbv_change_cfg[i][j].reg_offset, size)) {
					PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
					goto fail;
				}
				fps_dbv_chg->reg_offset = (uint32_t *)data;

				data = vmalloc(size);
				if (!data) {
					PCPR_ERR("%s:%d, param buffer alloc fail\n", __func__, __LINE__);
					goto fail;
				}
				if (copy_from_user(data, cus_setting_info->fps_dbv_change_cfg[i][j].reg_mask, size)) {
					PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
					goto fail;
				}
				fps_dbv_chg->reg_mask = (uint32_t *)data;

				size = sizeof(uint32_t) * fps_dbv_chg->reg_num *
					fps_dbv_node->DBV_num * fps_dbv_node->FPS_num;
				data = vmalloc(size);
				if (!data) {
					PCPR_ERR("%s:%d, param buffer alloc fail\n", __func__, __LINE__);
					goto fail;
				}
				if (copy_from_user(data, cus_setting_info->fps_dbv_change_cfg[i][j].reg_value, size)) {
					PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
					goto fail;
				}
				fps_dbv_chg->reg_value = (uint32_t *)data;
			}
		}
	}
	atomic_set(&oddmr_data->dmr_data.cus_setting_state, 1);
	mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);

	atomic_set(&oddmr_data->dmr_data.dmr_timing_state, 1);

	mutex_lock(&oddmr_data->primary_data->timing_lock);
	oddmr_data->primary_data->current_timing.dbv_mode = dmr_cus_setting_info->default_dbv_mode;
	mutex_unlock(&oddmr_data->primary_data->timing_lock);

	return 0;

fail:
	mtk_drm_cus_setting_info_rst(dmr_cus_setting_info);
	mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);

	return -1;
}

int mtk_oddmr_reg_tuning_init(struct mtk_ddp_comp *comp, struct mtk_drm_oddmr_reg_tuning *tuning_reg_info)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	void *data = NULL;
	int size;
	struct mtk_drm_oddmr_reg_tuning *reg_tuning_info = &oddmr_data->primary_data->oddmr_reg_tuning_info;
	unsigned int i = 0;
	int reg_num;

	ODDMRAPI_LOG("+\n");
	if (!oddmr_data->primary_data->dmr_support) {
		PCPR_ERR("dmr is not support\n");
		return -1;
	}
	if(!tuning_reg_info){
		PCPR_ERR("dmr gain config info is NULL\n");
		return -1;
	}

	mutex_lock(&oddmr_data->primary_data->dmr_data_lock);
	mtk_drm_oddmr_reg_tuning_cpy(reg_tuning_info, tuning_reg_info, true);
	reg_num = MIN(reg_tuning_info->reg_num, PQ_MAX_REG_NUM);
	ODDMRLOW_LOG("tuning register num %d\n", reg_tuning_info->reg_num);

	if(reg_num) {
		size = sizeof(uint32_t) * tuning_reg_info->reg_num;
		data = vmalloc(size);
		if (!data) {
			PCPR_ERR("%s:%d, param buffer alloc fail\n", __func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data, tuning_reg_info->reg_value, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		reg_tuning_info->reg_value = (uint32_t *)data;

		data = vmalloc(size);
		if (!data) {
			PCPR_ERR("%s:%d, param buffer alloc fail\n", __func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data, tuning_reg_info->reg_addr, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		reg_tuning_info->reg_addr = (uint32_t *)data;

		data = vmalloc(size);
		if (!data) {
			PCPR_ERR("%s:%d, param buffer alloc fail\n", __func__, __LINE__);
			goto fail;
		}
		if (copy_from_user(data, tuning_reg_info->reg_mask, size)) {
			PCPR_ERR("%s:%d, copy_from_user fail\n", __func__, __LINE__);
			goto fail;
		}
		reg_tuning_info->reg_mask = (uint32_t *)data;
	}
	atomic_set(&oddmr_data->dmr_data.reg_tuning_chg, 1);
	mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);

	return 0;

fail:
	mtk_drm_oddmr_reg_tuning_free(reg_tuning_info);
	memset(reg_tuning_info, 0, sizeof(struct mtk_drm_oddmr_reg_tuning));
	mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);
	return -1;
}

int mtk_oddmr_dmr_enable(struct mtk_ddp_comp *comp, bool en)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	int ret = 0, enable = en;

	ODDMRAPI_LOG("%d\n", enable);
	if (oddmr_data->primary_data->dmr_state < ODDMR_INIT_DONE &&
		oddmr_data->primary_data->bigdmr_state < ODDMR_INIT_DONE) {
		PCPR_ERR("can not enable, state %d\n", oddmr_data->primary_data->dmr_state);
		return -1;
	}
	if (oddmr_data->dmr_enable == en) {
		DDPMSG("dmr_enable:%d dmr already enable:%d\n", oddmr_data->dmr_enable, en);
		return 0;
	}
	if (atomic_read(&oddmr_data->primary_data->dmr_hrt_done) == 2) {
		PCPR_ERR("previous layering rule for dmr enable not finished\n");
		drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, comp->mtk_crtc->base.dev);
		ret = wait_event_interruptible_timeout(g_oddmr_hrt_wq,
			atomic_read(&oddmr_data->primary_data->dmr_hrt_done) == 1,
			msecs_to_jiffies(200));
		if (ret <= 0) {
			PCPR_ERR("previous dmr enable repaint timeout %d\n", ret);
			return -1;
		}
	}
	if (atomic_read(&oddmr_data->dmr_data.dmr_cfg_done) == 2) {
		PCPR_ERR("previous config for dmr enable not finished\n");
		drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, comp->mtk_crtc->base.dev);
		ret = wait_event_interruptible_timeout(oddmr_data->primary_data->dmr_enable_wq,
				atomic_read(&oddmr_data->dmr_data.dmr_cfg_done) == 1,
				msecs_to_jiffies(200));
		if (ret <= 0) {
			PCPR_ERR("previous dmr enable:%d timeout\n", ret);
			return -1;
		}
	}
	CRTC_MMP_EVENT_START(0, oddmr_dmr_enable, 0, en);
	if (en && oddmr_data->use_slc[DMR_SLC]) {
		int ret;

		ret = disp_oddmr_slc_request(comp, DMR_SLC);
		if (!ret)
			disp_oddmr_slc_valid(comp, DMR_SLC);
	}
	oddmr_data->dmr_enable_req = enable;
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;
		struct mtk_disp_oddmr *oddmr1_data = comp_to_oddmr(comp1);

		oddmr1_data->dmr_enable_req = enable;
	}
	atomic_set(&oddmr_data->primary_data->dmr_hrt_done, 2);
	atomic_set(&oddmr_data->dmr_data.dmr_cfg_done, 2);
	drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, comp->mtk_crtc->base.dev);
	if (oddmr_data->primary_data->dmr_first_en == 0) {
		oddmr_data->primary_data->dmr_first_en = 1;
		CRTC_MMP_MARK(0, oddmr_dmr_enable, 0, oddmr_data->primary_data->dmr_first_en);
		CRTC_MMP_EVENT_END(0, oddmr_dmr_enable, 0, en);
		return 0;
	}
	ret = wait_event_interruptible_timeout(g_oddmr_hrt_wq,
			atomic_read(&oddmr_data->primary_data->dmr_hrt_done) == 1,
			msecs_to_jiffies(200));
	if (ret <= 0) {
		PCPR_ERR("enable %d repaint timeout %d\n", enable, ret);
		CRTC_MMP_MARK(0, oddmr_dmr_enable, 9,
			atomic_read(&oddmr_data->primary_data->dmr_hrt_done));
		CRTC_MMP_EVENT_END(0, oddmr_dmr_enable, 9, en);
		return -1;
	}

	ret = wait_event_interruptible_timeout(oddmr_data->primary_data->dmr_enable_wq,
				atomic_read(&oddmr_data->dmr_data.dmr_cfg_done) == 1,
				msecs_to_jiffies(200));
	if (ret <= 0) {
		PCPR_ERR("dmr enable:%d timeout\n", en);
		CRTC_MMP_MARK(0, oddmr_dmr_enable, 10,
			atomic_read(&oddmr_data->dmr_data.dmr_cfg_done));
		CRTC_MMP_EVENT_END(0, oddmr_dmr_enable, 10, en);
		return -1;
	}
	CRTC_MMP_EVENT_END(0, oddmr_dmr_enable, 0, en);
	return 0;
}

/* DMR V0 DDREN workaround */
void mtk_oddmr_dmr_ddren_en(struct mtk_ddp_comp *comp,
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
		rop.value = 1;
		cmdq_pkt_read(handle, NULL,
			comp->regs_pa + MT6991_DISP_ODDMR_REG_DMR_EN, var1);
		cmdq_pkt_logic_command(handle, CMDQ_LOGIC_AND, var1, &lop, &rop);

		lop.reg = true;
		lop.idx = var1;
		rop.reg = false;
		rop.idx = var2;
		rop.value = 1;
		GCE_IF(lop, R_CMDQ_EQUAL, rop);
		/* condition true: DMR enabled, enable dmr ddren */
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + MT6991_DISP_ODDMR_REG_DMR_DDREN_CTRL, 4, ~0);
		GCE_FI;
	} else {
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + MT6991_DISP_ODDMR_REG_DMR_DDREN_CTRL, 9, ~0);
	}
}

/* return 100 x byte per pixel */
int mtk_oddmr_dmr_bpp(struct mtk_ddp_comp *comp, bool max)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	int ret = 0;
	unsigned long table_size = 0, layer_size = 1;
	struct mtk_drm_dmr_cfg_info *dmr_cfg_info;
	int cur_bin_idx;

	if (max) {
		table_size = oddmr_data->dmr_data.max_table_size + DMR_LN_OFFSET;
		dmr_cfg_info = &oddmr_data->primary_data->dmr_multi_bin[0];
		layer_size = dmr_cfg_info->basic_info.panel_width
			* dmr_cfg_info->basic_info.panel_height * 4;
	} else {
		cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);
		DDPINFO("cur_bin_idx %d\n", cur_bin_idx);
		if (cur_bin_idx == -1)
			return 0;
		if (cur_bin_idx < 0 || cur_bin_idx >= MAX_BIN_NUM) {
			PCPR_ERR("%s cur_bin_idx %d is out of range (0, %d)\n",
				__func__, cur_bin_idx, MAX_BIN_NUM);
			return 0;
		}
		dmr_cfg_info = &oddmr_data->primary_data->dmr_multi_bin[cur_bin_idx];
		table_size = dmr_cfg_info->table_index.table_byte_num + DMR_LN_OFFSET;
		layer_size = dmr_cfg_info->basic_info.panel_width
			* dmr_cfg_info->basic_info.panel_height * 4;
	}
	if (oddmr_data->data->dmr_version == MTK_DMR_V2 &&
		oddmr_data->primary_data->bigdmr_state == ODDMR_INIT_DONE)
		table_size +=
			oddmr_data->primary_data->bigdmr_bin_wrap.cfg_info[0].table_index.table_byte_num;
	ret = (400 * table_size + layer_size - 1) / layer_size;
	DDPINFO("dmr hrt %d\n", ret);

	return ret;
}

void mtk_oddmr_dmr_srt_cal(struct mtk_ddp_comp *comp, int en)
{
	struct mtk_disp_oddmr *oddmr_data;
	struct mtk_drm_crtc *mtk_crtc;
	unsigned int table_size;
	uint32_t vrefresh;
	uint32_t srt = 0;
	struct mtk_drm_dmr_cfg_info *dmr_cfg_data;
	int cur_bin_idx;
	unsigned int bigdmr_table_size = 0;

	if (comp == NULL)
		return;
	oddmr_data = comp_to_oddmr(comp);
	mtk_crtc = comp->mtk_crtc;
	if (oddmr_data->data->dmr_version == MTK_DMR_V2 &&
		oddmr_data->primary_data->bigdmr_state == ODDMR_INIT_DONE)
		bigdmr_table_size =
			oddmr_data->primary_data->bigdmr_bin_wrap.cfg_info[0].table_index.table_byte_num;
	cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);
	if (en && cur_bin_idx >= 0) {
		dmr_cfg_data = &oddmr_data->primary_data->dmr_multi_bin[cur_bin_idx];
		table_size = dmr_cfg_data->table_index.table_byte_num + DMR_LN_OFFSET;
		table_size += bigdmr_table_size;
		srt = table_size;
		vrefresh = oddmr_data->dmr_data.dmr_vrefresh;
		//blanking ratio
		srt = DO_COMMON_DIV(srt, 1000);
		srt *= 125;
		srt = DO_COMMON_DIV(srt, 100);
		srt = srt * vrefresh;
		srt = DO_COMMON_DIV(srt, 1000);
		oddmr_data->qos_srt_dmrr = srt;
	} else {
		oddmr_data->qos_srt_dmrr = 0;
	}
	DDPINFO("cal srt %d/%d en=%d\n", oddmr_data->qos_srt_dmrr,oddmr_data->last_qos_srt_dmrr, en);
}

//static void mtk_oddmr_dmr_common_init(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
//{
//
//	ODDMRAPI_LOG("+\n");
//	/* top */
//	mtk_oddmr_write(comp, 1, MT6991_DISP_ODDMR_TOP_CLK_GATING, pkg);
//}

//static void mtk_oddmr_dmr_common_init_dual(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
//{
//	ODDMRAPI_LOG("+\n");
//	mtk_oddmr_dmr_common_init(comp, pkg);
//	if (comp->mtk_crtc->is_dual_pipe) {
//		struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
//		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

//		mtk_oddmr_dmr_common_init(comp1, pkg);
//	}
//}

static void mtk_oddmr_dmr_smi(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg)
{
	uint32_t value, mask;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	/* dmr */
	value = 0; mask = 0;
	SET_VAL_MASK(value, mask, 2, REG_DMR_RE_ULTRA_MODE);
	SET_VAL_MASK(value, mask, 1, REG_DMR_STASH_ULTRA_RE_FRCE);
	mtk_oddmr_write_mask(comp, value, DISP_ODDMR_SMI_SB_FLG_DMR, mask, pkg);
	return;
}

static int mtk_oddmr_dmr_dbv_lookup(unsigned int dbv, struct mtk_drm_dmr_cfg_info *cfg_info,
	struct mtk_drm_dmr_fps_dbv_node *fps_dbv_node, unsigned int *dbv_table_idx,
	unsigned int *dbv_node)
{
	struct mtk_drm_dmr_table_index *table_index;
	unsigned int dbv_table_idx_tmp;
	unsigned int dbv_node_tmp;
	int i;

	ODDMRAPI_LOG("+\n");

	if(!cfg_info) {
		ODDMRFLOW_LOG("dmr config info is NULL\n");
		return -1;
	}

	if(!(cfg_info->table_index.DBV_table_idx)) {
		ODDMRFLOW_LOG("dmr config info:DBV_table_idx is NULL\n");
		return -1;
	}

	table_index = &cfg_info->table_index;
	if(table_index->DBV_table_num== 0) {
		ODDMRFLOW_LOG("dmr dbv table number is 0\n");
		return -1;
	}

	if(!fps_dbv_node) {
		ODDMRFLOW_LOG("fps_dbv_node is NULL\n");
		return -1;
	}

	if(!(fps_dbv_node->DBV_node)) {
		ODDMRFLOW_LOG("DBV_node is NULL\n");
		return -1;
	}

	if(fps_dbv_node->DBV_num == 0) {
		ODDMRFLOW_LOG("dmr dbv node number is 0\n");
		return -1;
	}

	//dbv node lookup
	for(i = 0; i < fps_dbv_node->DBV_num; i++) {
		if(dbv < fps_dbv_node->DBV_node[i])
			break;
	}

	if(i >= fps_dbv_node->DBV_num)
		dbv_node_tmp = fps_dbv_node->DBV_num -1;
	else
		dbv_node_tmp = (i>0)?(i-1):i;

	//dbv table lookup
	for(i = 0; i < table_index->DBV_table_num; i++) {
		if(dbv < table_index->DBV_table_idx[i])
			break;
	}

	if(i >= table_index->DBV_table_num)
		dbv_table_idx_tmp = table_index->DBV_table_num-1;
	else
		dbv_table_idx_tmp = (i>0)?(i-1):i;

	*dbv_node = dbv_node_tmp;
	*dbv_table_idx = dbv_table_idx_tmp;

	for(i = 0; i < fps_dbv_node->DBV_num; i++)
		ODDMRFLOW_MSG("node_num:%d, dbv_node%d:%d\n",
			fps_dbv_node->DBV_num, i, fps_dbv_node->DBV_node[i]);
	for(i = 0; i < table_index->DBV_table_num; i++)
		ODDMRFLOW_MSG("table_num:%d, table_idx%d:%d\n",
			table_index->DBV_table_num, i, table_index->DBV_table_idx[i]);
	ODDMRFLOW_MSG("current_dbv:%d,dbv_node:%d,dbv_table_idx:%d\n",
		dbv, *dbv_node, *dbv_table_idx);
	return 0;
}

static int mtk_oddmr_dmr_fps_lookup(unsigned int fps, struct mtk_drm_dmr_cfg_info *cfg_info,
	struct mtk_drm_dmr_fps_dbv_node *fps_dbv_node, unsigned int *fps_table_idx,
	unsigned int *fps_node)
{
	struct mtk_drm_dmr_table_index *table_index;
	unsigned int fps_table_idx_tmp;
	unsigned int fps_node_tmp;
	int i;

	ODDMRAPI_LOG("+\n");

	if(!cfg_info) {
		ODDMRFLOW_LOG("dmr config info is NULL\n");
		return -1;
	}

	if(!(cfg_info->table_index.FPS_table_idx)) {
		ODDMRFLOW_LOG("dmr config info:FPS_table_idx is NULL\n");
		return -1;
	}

	table_index = &cfg_info->table_index;
	if(table_index->FPS_table_num == 0) {
		ODDMRFLOW_LOG("dmr fps table number is 0\n");
		return -1;
	}

	if(!fps_dbv_node) {
		ODDMRFLOW_LOG("fps_dbv_node is NULL\n");
		return -1;
	}

	if(fps_dbv_node->FPS_num == 0) {
		ODDMRFLOW_LOG("dmr fps node number is 0\n");
		return -1;
	}

	if(!(fps_dbv_node->FPS_node)) {
		ODDMRFLOW_LOG("FPS_node is NULL\n");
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

	//dmr fps table lookup
	for(i = 0; i < table_index->FPS_table_num; i++) {
		if(fps < table_index->FPS_table_idx[i])
			break;
	}

	if(i >= table_index->FPS_table_num)
		fps_table_idx_tmp = table_index->FPS_table_num -1;
	else
		fps_table_idx_tmp = (i>0)?(i-1):i;

	*fps_node = fps_node_tmp;
	*fps_table_idx = fps_table_idx_tmp;

	for(i = 0; i < fps_dbv_node->FPS_num; i++)
		ODDMRFLOW_MSG("node_num:%d, fps_node%d:%d\n",
			fps_dbv_node->FPS_num, i, fps_dbv_node->FPS_node[i]);
	for(i = 0; i < table_index->FPS_table_num; i++)
		ODDMRFLOW_MSG("table_num:%d, table_idx%d:%d\n",
			table_index->FPS_table_num, i, table_index->FPS_table_idx[i]);
	ODDMRFLOW_MSG("current_fps:%d,fps_node:%d,fps_table_idx:%d\n",
		fps,*fps_node ,*fps_table_idx);

	return 0;
}

static void mtk_oddmr_dmr_static_cfg(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *pkg, struct mtk_drm_dmr_static_cfg *static_cfg_data)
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

/* common API for dmr/bigdmr */
static void mtk_oddmr_dmr_gain_cfg(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg,
	unsigned int dbv_node, unsigned int fps_node, struct mtk_drm_dmr_fps_dbv_node *fps_dbv_node,
	struct mtk_drm_dmr_fps_dbv_change_cfg *fps_dbv_change_cfg, enum mtk_dmr_dbv_fps_type dbv_fps_type)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	unsigned int cur_binset_idx = atomic_read(&oddmr_data->dmr_data.cur_binset_idx);
	int cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);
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
	unsigned int result_offset = 0;
	char result[512];
	unsigned int shift;

	ODDMRAPI_LOG("+\n");
	if ((fps_dbv_node == NULL) || (fps_dbv_change_cfg == NULL)) {
		ODDMRFLOW_LOG("fps_dbv setting node is NULL\n");
		return;
	}
	if (dbv_node >= fps_dbv_node->DBV_num) {
		ODDMRFLOW_LOG("dbv_node out of range\n");
		return;
	}
	if (fps_node >= fps_dbv_node->FPS_num) {
		ODDMRFLOW_LOG("fps_node out of range\n");
		return;
	}
	if (fps_dbv_change_cfg->reg_offset && fps_dbv_change_cfg->reg_value) {
		cnt = fps_dbv_change_cfg->reg_num;
		if(dbv_node < (fps_dbv_node->DBV_num - 1))
			dbv_node_add1 = dbv_node + 1;
		else
			dbv_node_add1 = dbv_node;
		if(fps_node < (fps_dbv_node->FPS_num- 1))
			fps_node_add1 = fps_node + 1;
		else
			fps_node_add1 = fps_node;
		if(g_dmr_dump_en) {
			DDPMSG("-- DeMura Current gain info dump --\n");
			DDPMSG("==>DBV MODE: %u\n", oddmr_data->dmr_data.dmr_dbv_mode);
			DDPMSG("==>BINSET IDX: %u\n", cur_binset_idx);
			DDPMSG("==>BIN IDX: %d\n", cur_bin_idx);
			DDPMSG("==>DBV: %u\n", oddmr_data->dmr_data.dmr_bl_level);
			DDPMSG("==>FPS: %u\n", oddmr_data->dmr_data.dmr_vrefresh);
			DDPMSG("==>dbv_node[%u]:%u\n", dbv_node, fps_dbv_node->DBV_node[dbv_node]);
			DDPMSG("==>fps_node[%u]:%u\n", fps_node, fps_dbv_node->FPS_node[fps_node]);
			switch (dbv_fps_type) {
			case GAIN_DBV_FPS_NODE:
				DDPMSG("===== GAIN_DBV_FPS_NODE Value(count:%u): =====\n", cnt);
				break;
			case RATIO_DBV_FPS_NODE:
				DDPMSG("===== RATIO_DBV_FPS_NODE Value(count:%u): =====\n", cnt);
				break;
			case MASK_DBV_FPS_NODE:
				DDPMSG("===== MASK_DBV_FPS_NODE Value(count:%u): =====\n", cnt);
				break;
			default:
				break;
			}
		}
		base_idx = dbv_node * fps_dbv_node->FPS_num * cnt + fps_node * cnt;
		base_idx_fps_add1 = dbv_node * fps_dbv_node->FPS_num * cnt + fps_node_add1 * cnt;
		base_idx_dbv_add1 = dbv_node_add1 * fps_dbv_node->FPS_num * cnt + fps_node * cnt;
		base_idx_dbv_fps_add1 = dbv_node_add1 * fps_dbv_node->FPS_num * cnt + fps_node_add1 * cnt;
		result_offset = 0;
		for(i = 0; i < cnt; i++) {
			value_interpolate_by_dbv = mtk_oddmr_linear_interpolation_round(
				oddmr_data->dmr_data.dmr_bl_level,
				fps_dbv_node->DBV_node[dbv_node],
				fps_dbv_change_cfg->reg_value[base_idx + i],
				fps_dbv_node->DBV_node[dbv_node_add1],
				fps_dbv_change_cfg->reg_value[base_idx_dbv_add1 + i]);
			value_interpolate_by_dbv1 = mtk_oddmr_linear_interpolation_round(
				oddmr_data->dmr_data.dmr_bl_level,
				fps_dbv_node->DBV_node[dbv_node],
				fps_dbv_change_cfg->reg_value[base_idx_fps_add1 + i],
				fps_dbv_node->DBV_node[dbv_node_add1],
				fps_dbv_change_cfg->reg_value[base_idx_dbv_fps_add1 + i]);
			value_interpolate_by_fps = mtk_oddmr_linear_interpolation_round(
				oddmr_data->dmr_data.dmr_vrefresh,
				fps_dbv_node->FPS_node[fps_node],
				value_interpolate_by_dbv,
				fps_dbv_node->FPS_node[fps_node_add1],
				value_interpolate_by_dbv1);
			/* shift value_interpolate_by_fps */
			shift = ((fps_dbv_change_cfg->reg_mask[i]^(fps_dbv_change_cfg->reg_mask[i] -1 )) + 1) >> 1;
			mtk_oddmr_write_mask(comp,
				(value_interpolate_by_fps * shift),
				fps_dbv_change_cfg->reg_offset[i],
				fps_dbv_change_cfg->reg_mask[i], pkg);
			if(g_dmr_dump_en) {
				result_offset += sprintf(result + result_offset, "%d ", value_interpolate_by_fps);
				if(((i + 1) % 7) == 0) {
					DDPMSG("    %s\n", result);
					result_offset = 0;
				}
			}
		}
		if(g_dmr_dump_en && (i % 7 != 0))
			DDPMSG("    %s\n", result);
	} else
		ODDMRFLOW_LOG("dmr static config data error\n");
}

static void mtk_oddmr_set_dmr_enable(struct mtk_ddp_comp *comp, uint32_t enable,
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
	bool dmr_support;
	int cur_bin_idx;
	unsigned int cur_binset_idx;

	ODDMRAPI_LOG("+\n");

	dmr_support = oddmr_data->primary_data->dmr_support;
	if(!dmr_support) {
		ODDMRAPI_LOG("%s: DeMura is not supported!\n", __func__);
		return;
	}
	if (oddmr_data->primary_data->dmr_state != ODDMR_INIT_DONE) {
		ODDMRFLOW_LOG("%s: dmr bin file loading not finished\n", __func__);
		return;
	}
	CRTC_MMP_MARK(0, oddmr_dmr_hw_enable, enable, 0);
	DDPINFO("oddmr_dmr_hw_enable:%d\n", enable);
	if (enable && oddmr_data->dmr_bypass == 0) {
		cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);
		//0.reg_dmr_swt_rst 1->0
		value = 0;mask = 0;
		SET_VAL_MASK(value, mask, 1, REG_DMR_SW_RST);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_TOP_CTR_4, mask, handle);

		value = 0;mask = 0;
		SET_VAL_MASK(value, mask, 0, REG_DMR_SW_RST);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_TOP_CTR_4, mask, handle);

		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 1, REG_DMR_CLK_EN);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_DMR_CLK_EN, mask, handle);

		//4.5 protocal protect off: reg_sw_rst_prtcl_prot
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 1, REG_DMR_PRTCL_PROT_OFF);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_UDMA_DMR_CTRL70, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 1, REG_DMR_RB_EN);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_UDMA_DMR_CTRL88, mask, handle);
		//5.dmr enable && udma control
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 1, REG_DMR_EN);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_DMR_EN, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 1, REG_DMR_UDMA_EN);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_DMR_UDMA_EN, mask, handle);
		//6.reg_dmr_bypass=0
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 0, REG_DMR_BYPASS);
		SET_VAL_MASK(value, mask, oddmr_data->dmr_data.dmr_lib_stg1_all_bypass[cur_bin_idx],
			REG_DMR_LIB_STG1_ALL_BYPASS);
		SET_VAL_MASK(value, mask, 0, REG_DMR_LIB_STG2_ALL_BYPASS);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_TOP_DMR_BYPASS, mask, handle);
		//7.dmr ddren ctrl
		value = 0; mask = 0;
		if (oddmr_data->data->dmr_version == MTK_DMR_V1) {
			SET_VAL_MASK(value, mask, 0, REG_DMR_DDREN_REQ_DISABLE);
			SET_VAL_MASK(value, mask, 0, REG_DMR_USE_HRT_DDREN_REQ);
			SET_VAL_MASK(value, mask, 1, REG_DMR_SRT_DDREN_REQ);
			SET_VAL_MASK(value, mask, 0, REG_DMR_STASH_DDREN_REQ_DISABLE);
			SET_VAL_MASK(value, mask, 0, REG_DMR_STASH_USE_HRT_DDREN_REQ);
			SET_VAL_MASK(value, mask, 1, REG_DMR_STASH_SRT_DDREN_REQ);
			mtk_oddmr_write_mask(comp, value, DISP_ODDMR_DDREN_CTRL_DMR, mask, handle);
		} else if (oddmr_data->data->dmr_version == MTK_DMR_V2) {
			SET_VAL_MASK(value, mask, 1, REG_DMR_DDREN_REQ_DISABLE);
			SET_VAL_MASK(value, mask, 1, REG_DMR_STASH_DDREN_REQ_DISABLE);
			mtk_oddmr_write_mask(comp, value, DISP_ODDMR_DDREN_CTRL_DMR, mask, handle);
		}
		//8.stash cmd
		/* stash_lead_cnt = stash_lead_time / dsi_line_time */
		if (oddmr_data->data->is_dmr_support_stash) {
			stash_lead_time = oddmr_data->data->stash_lead_time;
			output_comp = mtk_ddp_comp_request_output(mtk_crtc);
			if (output_comp && (mtk_ddp_comp_get_type(output_comp->id) == MTK_DSI))
				mtk_ddp_comp_io_cmd(output_comp, NULL,
					DSI_GET_LINE_TIME_NS, &dsi_line_time);
			dsi_line_time /= 1000;
			if (dsi_line_time > 0)
				stash_lead_cnt = (stash_lead_time + dsi_line_time - 1) / dsi_line_time;
			reg_val = (1 << 8) | stash_lead_cnt;
			mtk_oddmr_write(comp, reg_val, DISP_ODDMR_UDMA_DMR_CTRL30, handle);
		}
	} else {
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 0, REG_DMR_EN);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_DMR_EN, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 0, REG_DMR_UDMA_EN);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_DMR_UDMA_EN, mask, handle);

		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 1, REG_DMR_DDREN_REQ_DISABLE);
		SET_VAL_MASK(value, mask, 0, REG_DMR_USE_HRT_DDREN_REQ);
		SET_VAL_MASK(value, mask, 1, REG_DMR_STASH_DDREN_REQ_DISABLE);
		SET_VAL_MASK(value, mask, 0, REG_DMR_STASH_USE_HRT_DDREN_REQ);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_DDREN_CTRL_DMR, mask, handle);
		mtk_oddmr_write(comp, 0, DISP_ODDMR_UDMA_DMR_CTRL30, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 1, REG_DMR_BYPASS);
		SET_VAL_MASK(value, mask, 1, REG_DMR_LIB_STG1_ALL_BYPASS);
		SET_VAL_MASK(value, mask, 1, REG_DMR_LIB_STG2_ALL_BYPASS);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_TOP_DMR_BYPASS, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 0, REG_DMR_CLK_EN);
		mtk_oddmr_write(comp, 0, DISP_ODDMR_REG_DMR_CLK_EN, handle);

		/* DMR info dump when disabled */
		cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);
		if (g_dmr_dump_en && cur_bin_idx == -1) {
			cur_binset_idx = atomic_read(&oddmr_data->dmr_data.cur_binset_idx);
			DDPMSG("-- DeMura Current info dump --\n");
			DDPMSG("cur_binset_idx: %u\n", cur_binset_idx);
			DDPMSG("cur_bin_idx: %d\n", cur_bin_idx);
			DDPMSG("cur_dbv: %u\n", oddmr_data->dmr_data.dmr_bl_level);
			DDPMSG("cur_fps: %u\n", oddmr_data->dmr_data.dmr_vrefresh);
			DDPMSG("cur_dbv_mode: %u\n", oddmr_data->dmr_data.dmr_dbv_mode);
		}
	}
}

void mtk_oddmr_set_dmr_enable_dual(struct mtk_ddp_comp *comp, uint32_t enable,
		struct cmdq_pkt *handle)
{
	ODDMRFLOW_LOG("+\n");
	mtk_oddmr_set_dmr_enable(comp, enable, handle);
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
		struct mtk_ddp_comp *comp1 = oddmr_data->companion;

		mtk_oddmr_set_dmr_enable(comp1, enable, handle);
	}
}

void mtk_oddmr_tuning_cfg(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *pkg, struct mtk_drm_oddmr_reg_tuning *tuning_info)
{
	uint32_t cnt;
	int i;

	ODDMRAPI_LOG("+\n");
	if (tuning_info && tuning_info->reg_num && tuning_info->reg_addr
		&& tuning_info->reg_value && tuning_info->reg_mask) {
		cnt = tuning_info->reg_num;
		for (i = 0; i < cnt; i++) {
			if(tuning_info->reg_mask[i])
				mtk_oddmr_register_write_mask(comp, tuning_info->reg_addr[i],
					tuning_info->reg_value[i], tuning_info->reg_mask[i], pkg);
		}
	} else
		PCPR_ERR("oddmr tuning config error\n");
}

void mtk_bigdmr_set_partial_update(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *handle, struct mtk_rect partial_roi)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);

	/* bigdmr reg config */
	if(oddmr_data->set_partial_update == MTK_PARTIAL_UPDATE_SISO)
		mtk_oddmr_write(comp,
			(partial_roi.y - comp->mtk_crtc->tile_overhead_v.top_overhead_v),
			DISP_ODDMR_REG_DMR_BIGDMR_Y_INI, handle);
	else
		mtk_oddmr_write(comp, 0, DISP_ODDMR_REG_DMR_BIGDMR_Y_INI, handle);
}

void mtk_dmr_udma_set_partial_update(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *handle, struct mtk_rect partial_roi)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	unsigned int full_height = mtk_crtc_get_height_by_comp(__func__,
				&comp->mtk_crtc->base, comp, true);
	unsigned int crop_height;
	unsigned int top_overhead_v, bot_overhead_v;
	unsigned int top_comp_overhead_v, bot_comp_overhead_v;

	// DMR V1 partial update
	struct mtk_drm_dmr_cfg_info *dmr_cfg_data = NULL;
	unsigned int dmr_y_offset = 0;
	unsigned int dmr_input_height; //pixel base
	unsigned int is_compression_mode;
	int cur_bin_idx;

	unsigned int i = 0;
	unsigned int dmr_udma_height = 0; //byte base
	unsigned int dmr_udma_y_ini = 0; //byte base
	unsigned int dmr_udma_x_ini = 0; //byte base
	unsigned int slice_height_sum = 0;
	unsigned int slice_size_sum = 0;
	unsigned int dmr_ln_offset = 2048;

	unsigned int dmr_scale_y, dmr_scale_height;
	unsigned int scale_factor_v, dmr_scale_v[DMR_SCALE_FACTOR_SIZE];
	uint32_t value = 0, mask = 0;

	if (!oddmr_data->primary_data->dmr_support) {
		ODDMRFLOW_LOG("%s: dmr is not support\n", __func__);
		return;
	}

	if (oddmr_data->primary_data->dmr_state != ODDMR_INIT_DONE) {
		ODDMRFLOW_LOG("%s: dmr bin file loading not finished\n", __func__);
		return;
	}

	if (!oddmr_data->dmr_enable) {
		ODDMRFLOW_LOG("%s: dmr is disabled\n", __func__);
		return;
	}

	cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);
	if (cur_bin_idx == -1) {
		ODDMRFLOW_LOG("%s: dmr bin idx=%d\n", __func__, cur_bin_idx);
		return;
	}

	dmr_cfg_data = &oddmr_data->primary_data->dmr_multi_bin[cur_bin_idx];
	is_compression_mode = dmr_cfg_data->dmr_pu_info.is_compression_mode;
	if (!is_compression_mode) {
		ODDMRFLOW_LOG("%s: dmr partial update only support compression mode\n", __func__);
		return;
	}

	/* oddmr crop offset set*/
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
	crop_height = oddmr_data->roi_height +
					(top_overhead_v - top_comp_overhead_v) +
					(bot_overhead_v - bot_comp_overhead_v);
	dmr_input_height = partial_roi.height + top_overhead_v + bot_overhead_v;

	DDPDBG("%s, %s total overhead_v T:%d, oddmr overhead_v T:%d\n",
		__func__, mtk_dump_comp_str(comp), top_overhead_v, top_comp_overhead_v);
	DDPDBG("%s, %s total overhead_v T:%d, oddmr overhead_v B:%d\n",
		__func__, mtk_dump_comp_str(comp), bot_overhead_v, bot_comp_overhead_v);

	/* oddmr reg config */
	dmr_ln_offset = dmr_cfg_data->dmr_pu_info.compression_mode_ln_offset;

	if (oddmr_data->set_partial_update == MTK_PARTIAL_UPDATE_SISO) {
		// align dmr slice size
		for (i = 0; i < dmr_cfg_data->dmr_pu_info.slice_num; i++) {
			slice_size_sum += dmr_cfg_data->dmr_pu_info.slice_size[i];
			slice_height_sum += dmr_cfg_data->dmr_pu_info.slice_height[i];
			if (partial_roi.y - top_overhead_v >= slice_height_sum)
				continue;
			if (i == 0) {
				dmr_y_offset = partial_roi.y - top_overhead_v;
				dmr_udma_y_ini = 0;
				dmr_scale_y = 0;
			} else {
				dmr_y_offset = (partial_roi.y - top_overhead_v) -
					(slice_height_sum - dmr_cfg_data->dmr_pu_info.slice_height[i]);
				dmr_udma_y_ini = slice_size_sum - dmr_cfg_data->dmr_pu_info.slice_size[i];
				dmr_scale_y = slice_height_sum - dmr_cfg_data->dmr_pu_info.slice_height[i];
			}
			break;
		}
		slice_size_sum = 0;
		slice_height_sum = 0;
		for (i = 0; i < dmr_cfg_data->dmr_pu_info.slice_num; i++) {
			slice_size_sum += dmr_cfg_data->dmr_pu_info.slice_size[i];
			slice_height_sum += dmr_cfg_data->dmr_pu_info.slice_height[i];
			if (partial_roi.y - top_overhead_v + dmr_input_height <= slice_height_sum) {
				dmr_udma_height = slice_size_sum - dmr_udma_y_ini;
				dmr_input_height = slice_height_sum - dmr_y_offset;
				dmr_scale_height = slice_height_sum - dmr_scale_y;
				break;
			}
		}
		if (oddmr_data->data->dmr_version == MTK_DMR_V2) {
			dmr_udma_x_ini = dmr_udma_y_ini % dmr_ln_offset;
			dmr_udma_y_ini = dmr_udma_y_ini / dmr_ln_offset;
			dmr_udma_height = (dmr_udma_height + dmr_ln_offset -1) / dmr_ln_offset;
		}
	} else {
		dmr_input_height = full_height;
		for (i = 0; i < dmr_cfg_data->dmr_pu_info.slice_num; i++)
			dmr_udma_height += dmr_cfg_data->dmr_pu_info.slice_size[i];
		if (oddmr_data->data->dmr_version == MTK_DMR_V2)
			dmr_udma_height = (dmr_udma_height + dmr_ln_offset -1) / dmr_ln_offset;
		dmr_scale_y = 0;
		dmr_scale_height = full_height;
		dmr_udma_y_ini = 0;
		dmr_udma_x_ini = 0;
		dmr_y_offset = 0;
		crop_height = full_height;
	}
	/* DMR pu register config */
	mtk_oddmr_write(comp, dmr_ln_offset, DISP_ODDMR_REG_DMR_UDMA_LN_OFFSET, handle);
	if (oddmr_data->data->dmr_version == MTK_DMR_V2)
		mtk_oddmr_write(comp, dmr_ln_offset, DISP_ODDMR_REG_DMR_UDMA_WIDTH_OUT, handle);
	mtk_oddmr_write(comp, dmr_udma_height + 1, DISP_ODDMR_REG_DMR_UDMA_HEIGHT_OUT, handle);
	mtk_oddmr_write(comp, dmr_udma_y_ini, DISP_ODDMR_REG_DMR_UDMA_Y_INI, handle);
	mtk_oddmr_write(comp, dmr_udma_x_ini, DISP_ODDMR_REG_DMR_UDMA_X_INI, handle);
	if (oddmr_data->data->dmr_version == MTK_DMR_V2)
		mtk_oddmr_write(comp, dmr_udma_x_ini, DISP_ODDMR_REG_UDMA_X_INI0, handle);
	mtk_oddmr_write(comp, ((1 << 31) | (dmr_y_offset << 16) | crop_height),
		DISP_ODDMR_REG_V_CROP_EN_R, handle);
	mtk_oddmr_write(comp, ((1 << 31) | (dmr_y_offset << 16) | crop_height),
		DISP_ODDMR_REG_V_CROP_EN_G, handle);
	mtk_oddmr_write(comp, ((1 << 31) | (dmr_y_offset << 16) | crop_height),
		DISP_ODDMR_REG_V_CROP_EN_B, handle);

	/* scale factor_v size config*/
	if (oddmr_data->data->dmr_version == MTK_DMR_V2) {
		for (i = 0; i < DMR_SCALE_FACTOR_SIZE; i++) {
			scale_factor_v = dmr_cfg_data->dmr_pu_info.dmr_scale_factor_v[i];
			if (scale_factor_v == 0)
				dmr_scale_v[i] = dmr_scale_height;
			else
				dmr_scale_v[i] = (dmr_scale_height + scale_factor_v - 1) / scale_factor_v;
		}
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, dmr_scale_v[0], REG_SCALE_SIZE_V_00);
		SET_VAL_MASK(value, mask, dmr_scale_v[1], REG_SCALE_SIZE_V_01);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_SCALE_SIZE_V_00, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, dmr_scale_v[2], REG_SCALE_SIZE_V_02);
		SET_VAL_MASK(value, mask, dmr_scale_v[3], REG_SCALE_SIZE_V_03);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_SCALE_SIZE_V_02, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, dmr_scale_v[4], REG_SCALE_SIZE_V_04);
		SET_VAL_MASK(value, mask, dmr_scale_v[5], REG_SCALE_SIZE_V_05);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_SCALE_SIZE_V_04, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, dmr_scale_v[6], REG_SCALE_SIZE_V_06);
		SET_VAL_MASK(value, mask, dmr_scale_v[7], REG_SCALE_SIZE_V_07);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_SCALE_SIZE_V_06, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, dmr_scale_v[8], REG_SCALE_SIZE_V_08);
		SET_VAL_MASK(value, mask, dmr_scale_v[9], REG_SCALE_SIZE_V_09);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_SCALE_SIZE_V_08, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, dmr_scale_v[10], REG_SCALE_SIZE_V_0A);
		SET_VAL_MASK(value, mask, dmr_scale_v[11], REG_SCALE_SIZE_V_0B);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_SCALE_SIZE_V_0A, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, dmr_scale_v[12], REG_SCALE_SIZE_V_0C);
		SET_VAL_MASK(value, mask, dmr_scale_v[13], REG_SCALE_SIZE_V_0D);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_SCALE_SIZE_V_0C, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, dmr_scale_v[14], REG_SCALE_SIZE_V_0E);
		SET_VAL_MASK(value, mask, dmr_scale_v[15], REG_SCALE_SIZE_V_0F);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_SCALE_SIZE_V_0E, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, dmr_scale_v[16], REG_SCALE_SIZE_V_10);
		SET_VAL_MASK(value, mask, dmr_scale_v[17], REG_SCALE_SIZE_V_11);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_SCALE_SIZE_V_10, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, dmr_scale_v[18], REG_SCALE_SIZE_V_12);
		SET_VAL_MASK(value, mask, dmr_scale_v[19], REG_SCALE_SIZE_V_13);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_SCALE_SIZE_V_12, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, dmr_scale_v[20], REG_SCALE_SIZE_V_14);
		SET_VAL_MASK(value, mask, dmr_scale_v[21], REG_SCALE_SIZE_V_15);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_SCALE_SIZE_V_14, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, dmr_scale_v[22], REG_SCALE_SIZE_V_16);
		SET_VAL_MASK(value, mask, dmr_scale_v[23], REG_SCALE_SIZE_V_17);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_SCALE_SIZE_V_16, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, dmr_scale_v[24], REG_SCALE_SIZE_V_18);
		SET_VAL_MASK(value, mask, dmr_scale_v[25], REG_SCALE_SIZE_V_19);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_SCALE_SIZE_V_18, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, dmr_scale_v[26], REG_SCALE_SIZE_V_1A);
		SET_VAL_MASK(value, mask, dmr_scale_v[27], REG_SCALE_SIZE_V_1B);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_SCALE_SIZE_V_1A, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, dmr_scale_v[28], REG_SCALE_SIZE_V_1C);
		SET_VAL_MASK(value, mask, dmr_scale_v[29], REG_SCALE_SIZE_V_1D);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_SCALE_SIZE_V_1C, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, dmr_scale_v[30], REG_SCALE_SIZE_V_1E);
		SET_VAL_MASK(value, mask, dmr_scale_v[31], REG_SCALE_SIZE_V_1F);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_SCALE_SIZE_V_1E, mask, handle);
		mtk_oddmr_write(comp, dmr_scale_height, DISP_ODDMR_REG_SCL_VSIZE, handle);
	}
}

void mtk_oddmr_bigdmr_config(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_oddmr_dmr_bin_wrap *bin_wrap;
	unsigned int full_height =
		mtk_crtc_get_height_by_comp(__func__, &comp->mtk_crtc->base, comp, true);
	unsigned int full_width =
		mtk_crtc_get_width_by_comp(__func__, &comp->mtk_crtc->base, comp, true);
	int cur_bin_idx = 0;
	struct mtk_drm_dmr_fps_dbv_node *fps_dbv_node = NULL;
	unsigned int dbv_table_idx = 0;
	unsigned int dbv_node = 0;
	unsigned int fps_table_idx = 0;
	unsigned int fps_node = 0;
	dma_addr_t addr = 0;
	uint32_t value = 0, mask = 0;

	ODDMRAPI_LOG("+\n");
	if (!oddmr_data->primary_data->dmr_support) {
		ODDMRFLOW_LOG("%s: dmr is not support\n", __func__);
		return;
	}

	if (oddmr_data->primary_data->bigdmr_state != ODDMR_INIT_DONE) {
		ODDMRFLOW_LOG("%s: bigdmr bin file loading not finished\n", __func__);
		return;
	}

	/* DMR&DBI frame size config */
	SET_VAL_MASK(value, mask, full_width, REG_DMR_BIGDMR_FRAME_HSIZE);
	SET_VAL_MASK(value, mask, full_height, REG_DMR_BIGDMR_FRAME_VSIZE);
	mtk_oddmr_write_mask(comp, value,
		DISP_ODDMR_REG_DMR_BIGDMR_SIZE_CTRL, 0xffffffff, handle);
	if(oddmr_data->set_partial_update == MTK_PARTIAL_UPDATE_SISO)
		mtk_oddmr_write(comp,
			(oddmr_data->roi_y - comp->mtk_crtc->tile_overhead_v.top_overhead_v),
			DISP_ODDMR_REG_DMR_BIGDMR_Y_INI, handle);
	else
		mtk_oddmr_write(comp, 0, DISP_ODDMR_REG_DMR_BIGDMR_Y_INI, handle);
	cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);
	if (cur_bin_idx == -1) {
		mtk_oddmr_write(comp, 0, DISP_ODDMR_REG_DMR_BIGDMR_HW_CTRL, handle);
		return;
	}
	if(cur_bin_idx >= 0 && cur_bin_idx < MAX_BIN_NUM) {
		bin_wrap = &oddmr_data->primary_data->bigdmr_bin_wrap;
		fps_dbv_node = &bin_wrap->cfg_info[cur_bin_idx].fps_dbv_node[0];
		if(mtk_oddmr_dmr_dbv_lookup(oddmr_data->dmr_data.dmr_bl_level,
			&bin_wrap->cfg_info[cur_bin_idx], fps_dbv_node, &dbv_table_idx, &dbv_node)) {
			PCPR_ERR("dmr dbv lookup fail\n");
			return;
		}
		if(mtk_oddmr_dmr_fps_lookup(oddmr_data->dmr_data.dmr_vrefresh,
			&bin_wrap->cfg_info[cur_bin_idx], fps_dbv_node, &fps_table_idx, &fps_node)) {
			PCPR_ERR("dmr fps lookup fail\n");
			return;
		}
		mtk_oddmr_dmr_gain_cfg(comp, handle, dbv_node, fps_node, fps_dbv_node,
			&bin_wrap->cfg_info[cur_bin_idx].fps_dbv_change_cfg[0], GAIN_DBV_FPS_NODE);
		//set dmr table
		addr = oddmr_data->dmr_data.bigdmr_mura_table[cur_bin_idx][dbv_table_idx][fps_table_idx]->dma_addr;
		mtk_oddmr_write(comp, addr,
			DISP_ODDMR_REG_DMR_BIGDMR_UDMA_CTRL_0, handle);
		mtk_oddmr_write(comp, addr >> 2,
			DISP_ODDMR_REG_DMR_BIGDMR_UDMA_CTRL_1, handle);
		mtk_oddmr_write(comp, oddmr_data->dmr_enable,
			DISP_ODDMR_REG_DMR_BIGDMR_HW_CTRL, handle);
	}
}

/* for mt6995 A0 chip workaround */
void mtk_oddmr_top_dmr_cfg_per_frame(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	bool dmr_support, od_support, dbi_support;
	uint32_t value = 0, mask = 0;
	dma_addr_t addr = 0;
	unsigned int dbv_table_idx = 0;
	unsigned int fps_table_idx = 0;
	int cur_bin_idx;
	unsigned int full_height =
		mtk_crtc_get_height_by_comp(__func__, &comp->mtk_crtc->base, comp, true);
	unsigned int full_width =
		mtk_crtc_get_width_by_comp(__func__, &comp->mtk_crtc->base, comp, true);

	dmr_support = oddmr_data->primary_data->dmr_support;
	od_support = oddmr_data->primary_data->od_support;
	dbi_support = oddmr_data->primary_data->dbi_support;
	if (!(oddmr_data->spr_enable == 0 || oddmr_data->spr_relay == 1)) {
		SET_VAL_MASK(value, mask, 0, REG_DMR_SPR_MODE);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_DMR_SPR_MODE, mask, handle);
		if (dbi_support || dmr_support || od_support) {
			SET_VAL_MASK(value, mask, 0, REG_SPR2RGB_BYPASS);
			if (od_support)
				SET_VAL_MASK(value, mask, 0, REG_OD_SPR2RGB_BYPASS);
			mtk_oddmr_write_mask(comp, value, DISP_ODDMR_TOP_OD_S2R_BYPASS, mask, handle);
		}
	}

	mtk_oddmr_dmr_smi(comp, handle);
	/* DMR frame size config */
	mtk_oddmr_write(comp, full_width,
		DISP_ODDMR_REG_DMR_FRAME_WIDTH, handle);
	mtk_oddmr_write(comp, full_width,
		DISP_ODDMR_REG_DMR_REAL_FRAME_WIDTH, handle);
	mtk_oddmr_write(comp, full_height,
		DISP_ODDMR_REG_DMR_REAL_FRAME_HEIGHT, handle);

	cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);
	if (oddmr_data->dmr_enable && oddmr_data->dmr_bypass == 0 && cur_bin_idx != -1) {
		dbv_table_idx = atomic_read(&oddmr_data->dmr_data.cur_dbv_table_idx);
		fps_table_idx = atomic_read(&oddmr_data->dmr_data.cur_fps_table_idx);
		addr = oddmr_data->dmr_data.mura_table[cur_bin_idx][dbv_table_idx][fps_table_idx]->dma_addr;
		mtk_oddmr_write(comp, addr >> 4, DISP_ODDMR_REG_DMR_UDMA_BASE_ADDR_0, handle);
		mtk_oddmr_write(comp, addr >> 20, DISP_ODDMR_REG_DMR_UDMA_BASE_ADDR_1, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 1, REG_DMR_UDMA_EN);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_DMR_UDMA_EN, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 0, REG_DMR_BYPASS);
		SET_VAL_MASK(value, mask, oddmr_data->dmr_data.dmr_lib_stg1_all_bypass[cur_bin_idx],
			REG_DMR_LIB_STG1_ALL_BYPASS);
		SET_VAL_MASK(value, mask, 0, REG_DMR_LIB_STG2_ALL_BYPASS);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_TOP_DMR_BYPASS, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 1, REG_DMR_DDREN_REQ_DISABLE);
		SET_VAL_MASK(value, mask, 1, REG_DMR_STASH_DDREN_REQ_DISABLE);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_DDREN_CTRL_DMR, mask, handle);
	} else {
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 0, REG_DMR_UDMA_EN);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_REG_DMR_UDMA_EN, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 1, REG_DMR_DDREN_REQ_DISABLE);
		SET_VAL_MASK(value, mask, 1, REG_DMR_STASH_DDREN_REQ_DISABLE);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_DDREN_CTRL_DMR, mask, handle);
		value = 0; mask = 0;
		SET_VAL_MASK(value, mask, 1, REG_DMR_BYPASS);
		SET_VAL_MASK(value, mask, 1, REG_DMR_LIB_STG1_ALL_BYPASS);
		SET_VAL_MASK(value, mask, 1, REG_DMR_LIB_STG2_ALL_BYPASS);
		mtk_oddmr_write_mask(comp, value, DISP_ODDMR_TOP_DMR_BYPASS, mask, handle);
	}
}

void mtk_oddmr_dmr_config(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_dmr_cfg_info *dmr_cfg_data;
	struct mtk_drm_cus_setting_info *cus_setting_info = NULL;
	struct mtk_drm_dmr_fps_dbv_node *fps_dbv_node = NULL;
	struct mtk_drm_dmr_fps_dbv_change_cfg *fps_dbv_change_cfg = NULL;
	unsigned int cus_setting_state = 0;
	unsigned int dbv_fps_type_num;
	unsigned int dbv_tb_idx = 0;
	unsigned int dbv_node = 0;
	unsigned int fps_tb_idx = 0;
	unsigned int fps_node = 0;
	dma_addr_t addr = 0;
	uint32_t value = 0, mask = 0;

	// DMR V2 partial update
	unsigned int top_overhead_v, bot_overhead_v;
	unsigned int top_comp_overhead_v, bot_comp_overhead_v;
	unsigned int dmr_y_offset = 0;
	int cur_bin_idx;
	unsigned int reg_tuning_en = 0;
	unsigned int full_height = mtk_crtc_get_height_by_comp(__func__,
				&comp->mtk_crtc->base, comp, true);
	unsigned int full_width = mtk_crtc_get_width_by_comp(__func__,
				&comp->mtk_crtc->base, comp, true);
	struct mtk_ddp_comp *output_comp = mtk_ddp_comp_request_output(comp->mtk_crtc);
	struct mtk_dsi *dsi = container_of(output_comp, struct mtk_dsi, ddp_comp);

	unsigned int i = 0;
	unsigned int dmr_udma_height = 0; //byte base
	unsigned int dmr_udma_y_ini = 0; //byte base
	unsigned int slice_height_sum = 0;
	unsigned int slice_size_sum = 0;
	struct mtk_rect partial_roi;

	ODDMRAPI_LOG("+\n");
	if (!oddmr_data->primary_data->dmr_support) {
		ODDMRFLOW_LOG("%s: dmr is not support\n", __func__);
		return;
	}

	if (oddmr_data->primary_data->dmr_state != ODDMR_INIT_DONE) {
		ODDMRFLOW_LOG("%s: dmr bin file loading not finished\n", __func__);
		return;
	}

	mtk_oddmr_dmr_smi(comp, handle);
	/* config dmr register whitch from bin file */
	cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);
	if (cur_bin_idx != -1) {
		dmr_cfg_data = &oddmr_data->primary_data->dmr_multi_bin[cur_bin_idx];
		cus_setting_state = atomic_read(&oddmr_data->dmr_data.cus_setting_state);
		if (cus_setting_state == 1)
			dbv_fps_type_num = oddmr_data->primary_data->dmr_cus_setting_info.dbv_fps_type_num;
		else
			dbv_fps_type_num = dmr_cfg_data->dbv_fps_type_num;
		mtk_oddmr_dmr_static_cfg(comp, handle, &dmr_cfg_data->static_cfg);
		for (i = 0; i < dbv_fps_type_num; i++) {
			cus_setting_info = &oddmr_data->primary_data->dmr_cus_setting_info;
			if(cus_setting_state == 1 &&
				oddmr_data->dmr_data.dmr_dbv_mode < cus_setting_info->dbv_mode_num) {
				fps_dbv_node =
					&cus_setting_info->fps_dbv_node[oddmr_data->dmr_data.dmr_dbv_mode][i];
				fps_dbv_change_cfg =
					&cus_setting_info->fps_dbv_change_cfg[oddmr_data->dmr_data.dmr_dbv_mode][i];
			} else {
				fps_dbv_node = &dmr_cfg_data->fps_dbv_node[i];
				fps_dbv_change_cfg = &dmr_cfg_data->fps_dbv_change_cfg[i];
			}
			if(mtk_oddmr_dmr_dbv_lookup(oddmr_data->dmr_data.dmr_bl_level, dmr_cfg_data,
				fps_dbv_node, &dbv_tb_idx, &dbv_node)) {
				PCPR_ERR("dmr dbv lookup fail\n");
				return;
			}
			if(mtk_oddmr_dmr_fps_lookup(oddmr_data->dmr_data.dmr_vrefresh, dmr_cfg_data,
				fps_dbv_node, &fps_tb_idx, &fps_node)) {
				PCPR_ERR("dmr fps lookup fail\n");
				return;
			}
			if (i == GAIN_DBV_FPS_NODE) {
				atomic_set(&oddmr_data->dmr_data.cur_dbv_node, dbv_node);
				atomic_set(&oddmr_data->dmr_data.cur_dbv_table_idx, dbv_tb_idx);
				atomic_set(&oddmr_data->dmr_data.cur_fps_node, fps_node);
				atomic_set(&oddmr_data->dmr_data.cur_fps_table_idx, fps_tb_idx);
				//set dmr table
				addr = oddmr_data->dmr_data.mura_table[cur_bin_idx][dbv_tb_idx][fps_tb_idx]->dma_addr;
				mtk_oddmr_write(comp, addr >> 4,
					DISP_ODDMR_REG_DMR_UDMA_BASE_ADDR_0, handle);
				mtk_oddmr_write(comp, addr >> 20,
					DISP_ODDMR_REG_DMR_UDMA_BASE_ADDR_1, handle);
			}
			mtk_oddmr_dmr_gain_cfg(comp,
				handle, dbv_node, fps_node, fps_dbv_node, fps_dbv_change_cfg, i);
		}

		mtk_oddmr_write(comp, ((1 << 31) | (0 << 16) | full_width),
			DISP_ODDMR_REG_H_CROP_EN_R, handle);
		mtk_oddmr_write(comp, ((1 << 31) | (0 << 16) | full_width),
			DISP_ODDMR_REG_H_CROP_EN_G, handle);
		mtk_oddmr_write(comp, ((1 << 31) | (0 << 16) | full_width),
			DISP_ODDMR_REG_H_CROP_EN_B, handle);
	}

	/* DMR&DBI frame size config */
	mtk_oddmr_write(comp, full_width,
		DISP_ODDMR_REG_DMR_FRAME_WIDTH, handle);
	mtk_oddmr_write(comp, full_width,
		DISP_ODDMR_REG_DMR_REAL_FRAME_WIDTH, handle);
	mtk_oddmr_write(comp, full_height,
		DISP_ODDMR_REG_DMR_REAL_FRAME_HEIGHT, handle);

	/* dmr size config for partial update*/
	partial_roi.height = oddmr_data->roi_height;
	partial_roi.width = full_width;
	partial_roi.x = 0;
	partial_roi.y = oddmr_data->roi_y;
	if(oddmr_data->set_partial_update == MTK_PARTIAL_UPDATE_SISO) {
		top_overhead_v = (!comp->mtk_crtc->tile_overhead_v.top_overhead_v)
				? 0 : oddmr_data->tile_overhead_v.top_overhead_v;
		bot_overhead_v = (!comp->mtk_crtc->tile_overhead_v.bot_overhead_v)
				? 0 : oddmr_data->tile_overhead_v.bot_overhead_v;
		top_comp_overhead_v = (!top_overhead_v)
				? 0 : oddmr_data->tile_overhead_v.comp_overhead_v;
		bot_comp_overhead_v = (!bot_overhead_v)
				? 0 : oddmr_data->tile_overhead_v.comp_overhead_v;
		ODDMRAPI_LOG("log: %s %d overhead_v T:%d comp_overhead_v T:%d\n",
			__func__, __LINE__, top_overhead_v, top_comp_overhead_v);
		ODDMRAPI_LOG("log: %s %d overhead_v B:%d comp_overhead_v B:%d\n",
			__func__, __LINE__, bot_overhead_v, bot_comp_overhead_v);
		//ODDMR input size
		mtk_oddmr_write(comp, (oddmr_data->roi_height + top_overhead_v + bot_overhead_v),
			DISP_ODDMR_REG_ODDMR_FRAME_HEIGHT, handle);
		//DBI&DMR input size and pos
		mtk_oddmr_write(comp, (oddmr_data->roi_height + top_overhead_v + bot_overhead_v),
			DISP_ODDMR_REG_DMR_FRAME_HEIGHT, handle);
		mtk_oddmr_write(comp, (partial_roi.y - top_overhead_v),
			DISP_ODDMR_REG_DMR_Y_INI, handle);
		//DBI&DMR output size
		mtk_oddmr_write(comp, (oddmr_data->roi_height + top_overhead_v + bot_overhead_v),
			DISP_ODDMR_REG_ODDMR_OUTP_IN_VSIZE, handle);
		mtk_oddmr_write(comp, (oddmr_data->roi_height + top_overhead_v + bot_overhead_v),
			DISP_ODDMR_REG_ODDMR_OUTP_OUT_VSIZE, handle);
	} else {
		//ODDMR input size
		mtk_oddmr_write(comp, full_height, DISP_ODDMR_REG_ODDMR_FRAME_HEIGHT, handle);
		//DBI&DMR input size and pos
		mtk_oddmr_write(comp, full_height, DISP_ODDMR_REG_DMR_FRAME_HEIGHT, handle);
		mtk_oddmr_write(comp, 0, DISP_ODDMR_REG_DMR_Y_INI, handle);
		//DBI&DMR output size
		mtk_oddmr_write(comp, full_height, DISP_ODDMR_REG_ODDMR_OUTP_IN_VSIZE, handle);
		mtk_oddmr_write(comp, full_height, DISP_ODDMR_REG_ODDMR_OUTP_OUT_VSIZE, handle);
	}
	mtk_dmr_udma_set_partial_update(comp, handle, partial_roi);

	/* dmr clk enable */
	if (cur_bin_idx == -1)
		mtk_oddmr_set_dmr_enable(comp, 0, handle);
	else
		mtk_oddmr_set_dmr_enable(comp, oddmr_data->dmr_enable, handle);

	if (!dsi->output_en)
		oddmr_data->primary_data->slc_frame_cnt[DMR_SLC] = 0;
	ODDMRLOW_LOG("slc cnt %d\n", oddmr_data->primary_data->slc_frame_cnt[DMR_SLC]);
	if (!oddmr_data->primary_data->slc_frame_cnt[DMR_SLC])
		mtk_oddmr_dmr_set_slc(comp, handle, 6);
	else
		mtk_oddmr_dmr_set_slc(comp, handle, 2);

	/* dmr register tuning */
	reg_tuning_en = atomic_read(&oddmr_data->reg_tuning_en);
	if (reg_tuning_en == 1)
		mtk_oddmr_tuning_cfg(comp, handle, &oddmr_data->primary_data->oddmr_reg_tuning_info);
}

unsigned int mtk_oddmr_dmr_binset_check(struct mtk_ddp_comp *comp, unsigned int dmr_binset_idx,
	unsigned int dbv, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_dmr_cfg_info *dmr_cfg_data;
	struct mtk_drm_oddmr_binset_info *dmr_binset;
	unsigned int binset_state;
	unsigned int new_bin_idx;
	unsigned int cur_binset_idx;
	int cur_bin_idx;
	unsigned int dmr_ln_offset = 2048;
	unsigned int dma_buffer_size = 0;
	int i = 0, j = 0;
	unsigned int ret = 0;

	ODDMRAPI_LOG("+\n");
	if (oddmr_data->dmr_enable) {
		binset_state = atomic_read(&oddmr_data->dmr_data.cus_binset_state);
		cur_binset_idx = atomic_read(&oddmr_data->dmr_data.cur_binset_idx);
		ODDMRFLOW_LOG("cur binset:%d  new binset:%d\n", cur_binset_idx, dmr_binset_idx);
		if (binset_state) {
			if (dmr_binset_idx >= oddmr_data->primary_data->dmr_cus_binset_info.binset_num)
				ODDMRFLOW_LOG("new binset:%d is invalid!\n", dmr_binset_idx);
			else if (cur_binset_idx != dmr_binset_idx) {
				atomic_set(&oddmr_data->dmr_data.cur_binset_idx, dmr_binset_idx);
				cur_binset_idx = dmr_binset_idx;
			}
			dmr_binset =
				&oddmr_data->primary_data->dmr_cus_binset_info.binset_list[cur_binset_idx];
		} else {
			if (dmr_binset_idx >= oddmr_data->primary_data->dmr_binset_cfg_info.binset_num)
				ODDMRFLOW_LOG("new binset:%d is invalid!\n", dmr_binset_idx);
			else if (cur_binset_idx != dmr_binset_idx) {
				atomic_set(&oddmr_data->dmr_data.cur_binset_idx, dmr_binset_idx);
				cur_binset_idx = dmr_binset_idx;
			}
			dmr_binset =
				&oddmr_data->primary_data->dmr_binset_cfg_info.binset_list[cur_binset_idx];
		}

		cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);
		//dbv mode lookup
		for(i = 1; i < dmr_binset->dbv_interval_num; i++)
			if(dbv <= dmr_binset->dbv_interval_node[i])
				break;
		i--;
		new_bin_idx = dmr_binset->dbv_interval_bin_idx[i];
		ODDMRFLOW_LOG("old bin:%d, new bin:%d\n", cur_bin_idx, new_bin_idx);
		if (cur_bin_idx != -1) {
			dmr_cfg_data = &oddmr_data->primary_data->dmr_multi_bin[cur_bin_idx];
			ODDMRLOW_LOG("%s DBV_table_num:%d FPS_table_num:%d\n", __func__,
						dmr_cfg_data->table_index.DBV_table_num,
						dmr_cfg_data->table_index.FPS_table_num);
			for(i = 0; i < dmr_cfg_data->table_index.DBV_table_num; i++)
				for(j = 0; j < dmr_cfg_data->table_index.FPS_table_num; j++)
					ODDMRLOW_LOG("%s cur_bin_idx:%d i:%d j:%d kvaddr:%p dma_addr:%llx\n", __func__,
						cur_bin_idx, i, j,
						oddmr_data->dmr_data.mura_table[cur_bin_idx][i][j]->kvaddr,
						oddmr_data->dmr_data.mura_table[cur_bin_idx][i][j]->dma_addr);
		}
		if (new_bin_idx != -1) {
			dmr_cfg_data = &oddmr_data->primary_data->dmr_multi_bin[new_bin_idx];
			ODDMRLOW_LOG("%s DBV_table_num:%d FPS_table_num:%d\n", __func__,
						dmr_cfg_data->table_index.DBV_table_num,
						dmr_cfg_data->table_index.FPS_table_num);
			for(i = 0; i < dmr_cfg_data->table_index.DBV_table_num; i++)
				for(j = 0; j < dmr_cfg_data->table_index.FPS_table_num; j++)
					ODDMRLOW_LOG("%s cur_bin_idx:%d i:%d j:%d kvaddr:%p dma_addr:%llx\n", __func__,
						new_bin_idx, i, j,
						oddmr_data->dmr_data.mura_table[new_bin_idx][i][j]->kvaddr,
						oddmr_data->dmr_data.mura_table[new_bin_idx][i][j]->dma_addr);
		}

		// dbv in current bin dbv range, no need change bin
		if (cur_bin_idx == new_bin_idx) {
			ODDMRFLOW_LOG("The bin file has not been changed\n");
			return 0;
		}

		//record new bin index
		atomic_set(&oddmr_data->dmr_data.cur_bin_idx, new_bin_idx);

		//DBV_internal_bin_mapping == -1: in current DBV, DMR should disable
		if (new_bin_idx == -1) {
			ODDMRFLOW_LOG("in current DBV range of binset, DMR should disable");
			return -1;
		}

		dmr_cfg_data = &oddmr_data->primary_data->dmr_multi_bin[new_bin_idx];
		dmr_ln_offset = dmr_cfg_data->dmr_pu_info.compression_mode_ln_offset;
		dma_buffer_size = dmr_cfg_data->table_index.table_byte_num;
		if (dmr_ln_offset != 0 && dma_buffer_size % dmr_ln_offset != 0)
			PCPR_ERR("%s dmr table size does not align to ln_offset\n", __func__);
		ret = 1;
	}

	return ret;
}

static uint32_t mtk_oddmr_dmr_alpha_blend_int(uint32_t list_num, uint32_t *list_node,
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

void mtk_oddmr_dmr_change_remap_gain(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *pkg)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_cus_setting_info *cus_setting_info = NULL;
	struct mtk_drm_dmr_fps_dbv_node *fps_dbv_node = NULL;
	uint32_t frac_bit = 0;
	struct mtk_drm_dmr_cfg_info *dmr_cfg_data = NULL;
	unsigned int setting_state, binset_state;
	uint32_t cur_offset = 0;
	uint32_t cur_dbv_gain = 0;
	uint32_t remap_gain_target_code = 0;
	uint32_t dmr_remap_gain;
	int cur_bin_idx;
	enum mtk_oddmr_remap_ctrl remap_ctrl;
	struct mtk_oddmr_remap_user_info user_info;

	if (oddmr_data->primary_data->dmr_state < ODDMR_INIT_DONE &&
		oddmr_data->primary_data->bigdmr_state < ODDMR_INIT_DONE) {
		ODDMRFLOW_LOG("%s: dmr loading not finished\n", __func__);
		return;
	}

	setting_state = atomic_read(&oddmr_data->dmr_data.cus_setting_state);
	binset_state = atomic_read(&oddmr_data->dmr_data.cus_binset_state);
	cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);
	if (cur_bin_idx == -1) {
		if (binset_state == 1)
			fps_dbv_node = &oddmr_data->primary_data->dmr_cus_binset_info.remap_params;
		else
			fps_dbv_node = &oddmr_data->primary_data->dmr_binset_cfg_info.remap_params;
	} else {
		if (oddmr_data->primary_data->dmr_state >= ODDMR_INIT_DONE) {
			dmr_cfg_data = &oddmr_data->primary_data->dmr_multi_bin[cur_bin_idx];
			cus_setting_info = &oddmr_data->primary_data->dmr_cus_setting_info;
			if (setting_state == 1) {
				if(oddmr_data->dmr_data.dmr_dbv_mode >= cus_setting_info->dbv_mode_num) {
					ODDMRFLOW_LOG("dbv_mode out of range\n");
					return;
				}
				fps_dbv_node = &cus_setting_info->fps_dbv_node[oddmr_data->dmr_data.dmr_dbv_mode][0];
			} else {
				fps_dbv_node = &dmr_cfg_data->fps_dbv_node[0];
			}
		} else if (oddmr_data->primary_data->bigdmr_state >= ODDMR_INIT_DONE) {
			fps_dbv_node =
				&oddmr_data->primary_data->bigdmr_bin_wrap.cfg_info[cur_bin_idx].fps_dbv_node[0];
		}
	}
	if (fps_dbv_node == NULL) {
		ODDMRFLOW_LOG("%s: dmr fps_dbv_node is NULL\n", __func__);
		return;
	}

	if (fps_dbv_node->remap_reduce_offset_num == 0)
		cur_offset = 0;
	else
		cur_offset = fps_dbv_node->remap_reduce_offset_value[0];
	if (fps_dbv_node->remap_dbv_gain_num == 0)
		cur_dbv_gain = 0;
	else
		cur_dbv_gain = mtk_oddmr_dmr_alpha_blend_int(fps_dbv_node->remap_dbv_gain_num,
			fps_dbv_node->remap_dbv_gain_node, fps_dbv_node->remap_dbv_gain_value,
			oddmr_data->dmr_data.dmr_bl_level, frac_bit);
	remap_gain_target_code = (fps_dbv_node->remap_gain_target_code<<16);
	dmr_remap_gain = MIN((((remap_gain_target_code - (cur_offset * cur_dbv_gain)) / 255) >> 4), 4096);
	ODDMRLOW_LOG("dmr remap gain:0x%x, remap offset:0x%x, remap DBV gain:0x%x remap target code:0x%x\n",
		dmr_remap_gain, cur_offset, cur_dbv_gain, remap_gain_target_code);
	user_info.remap_gain = dmr_remap_gain;
	user_info.reduce_offset = 0;
	user_info.user = REMAP_USER_DMR;
	if (atomic_read(&oddmr_data->dmr_data.dmr_switch_event) == 1)
		remap_ctrl = (oddmr_data->dmr_enable == 1) ? USER_REGISTER : USER_UNREGISTER;
	else
		remap_ctrl = BL_CHG;
	mtk_oddmr_remap_gain_update(comp, remap_ctrl, user_info);
}

void mtk_oddmr_dmr_state_chg(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_dmr_cfg_info *dmr_cfg_data;
	struct mtk_drm_cus_setting_info *cus_setting_info = NULL;
	struct mtk_drm_dmr_fps_dbv_node *fps_dbv_node = NULL;
	struct mtk_drm_dmr_fps_dbv_change_cfg *fps_dbv_change_cfg = NULL;
	struct mtk_drm_oddmr_dmr_bin_wrap *bin_wrap;
	int cur_bin_idx;
	unsigned int cus_setting_state = 0;
	unsigned int dbv_fps_type_num;
	unsigned int dbv_tb_idx = 0;
	unsigned int dbv_node = 0;
	unsigned int fps_tb_idx = 0;
	unsigned int fps_node = 0;
	dma_addr_t addr = 0;
	unsigned int i = 0;

	if (atomic_read(&oddmr_data->dmr_data.dmr_bin_chg)) {
		/* update dmr table and hw settings */
		mtk_oddmr_dmr_srt_cal(comp, oddmr_data->dmr_enable);
		mtk_oddmr_dmr_config(comp, handle);
		if (oddmr_data->data->dmr_version == MTK_DMR_V2)
			mtk_oddmr_bigdmr_config(comp, handle);
		atomic_set(&oddmr_data->dmr_data.dmr_bin_chg, 0);
		return;
	}

	cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);
	if (cur_bin_idx == -1)
		return;

	/* update dmr gain config */
	if (oddmr_data->primary_data->dmr_state == ODDMR_INIT_DONE) {
		cus_setting_state = atomic_read(&oddmr_data->dmr_data.cus_setting_state);
		dmr_cfg_data = &oddmr_data->primary_data->dmr_multi_bin[cur_bin_idx];
		if (cus_setting_state == 1)
			dbv_fps_type_num = oddmr_data->primary_data->dmr_cus_setting_info.dbv_fps_type_num;
		else
			dbv_fps_type_num = dmr_cfg_data->dbv_fps_type_num;
		cus_setting_info = &oddmr_data->primary_data->dmr_cus_setting_info;
		for (i = 0; i < dbv_fps_type_num; i++) {
			if (cus_setting_state == 1) {
				if(oddmr_data->dmr_data.dmr_dbv_mode >= cus_setting_info->dbv_mode_num) {
					ODDMRFLOW_LOG("current dbv_mode:%d out of range\n",
						oddmr_data->dmr_data.dmr_dbv_mode);
					return;
				}
				fps_dbv_node =
					&cus_setting_info->fps_dbv_node[oddmr_data->dmr_data.dmr_dbv_mode][i];
				fps_dbv_change_cfg =
					&cus_setting_info->fps_dbv_change_cfg[oddmr_data->dmr_data.dmr_dbv_mode][i];
			} else {
				fps_dbv_node = &dmr_cfg_data->fps_dbv_node[i];
				fps_dbv_change_cfg = &dmr_cfg_data->fps_dbv_change_cfg[i];
			}
			if (mtk_oddmr_dmr_dbv_lookup(oddmr_data->dmr_data.dmr_bl_level, dmr_cfg_data,
				fps_dbv_node, &dbv_tb_idx, &dbv_node)) {
				PCPR_ERR("dmr dbv lookup fail\n");
				return;
			}
			if (mtk_oddmr_dmr_fps_lookup(oddmr_data->dmr_data.dmr_vrefresh, dmr_cfg_data,
				fps_dbv_node, &fps_tb_idx, &fps_node)) {
				PCPR_ERR("dmr fps lookup fail\n");
				return;
			}
			if (i == GAIN_DBV_FPS_NODE) {
				atomic_set(&oddmr_data->dmr_data.cur_dbv_node, dbv_node);
				atomic_set(&oddmr_data->dmr_data.cur_dbv_table_idx, dbv_tb_idx);
				atomic_set(&oddmr_data->dmr_data.cur_fps_node, fps_node);
				atomic_set(&oddmr_data->dmr_data.cur_fps_table_idx, fps_tb_idx);
				//set dmr table
				addr = oddmr_data->dmr_data.mura_table[cur_bin_idx][dbv_tb_idx][fps_tb_idx]->dma_addr;
				mtk_oddmr_write(comp, addr >> 4,
					DISP_ODDMR_REG_DMR_UDMA_BASE_ADDR_0, handle);
				mtk_oddmr_write(comp, addr >> 20,
					DISP_ODDMR_REG_DMR_UDMA_BASE_ADDR_1, handle);
			}
			mtk_oddmr_dmr_gain_cfg(comp, handle,
				dbv_node, fps_node, fps_dbv_node, fps_dbv_change_cfg, i);
		}
	}

	/* update bigdmr gain config */
	if (oddmr_data->primary_data->bigdmr_state == ODDMR_INIT_DONE) {
		bin_wrap = &oddmr_data->primary_data->bigdmr_bin_wrap;
		fps_dbv_node = &bin_wrap->cfg_info[cur_bin_idx].fps_dbv_node[0];
		fps_dbv_change_cfg = &bin_wrap->cfg_info[cur_bin_idx].fps_dbv_change_cfg[0];
		if(mtk_oddmr_dmr_dbv_lookup(oddmr_data->dmr_data.dmr_bl_level,
			&bin_wrap->cfg_info[cur_bin_idx], fps_dbv_node, &dbv_tb_idx, &dbv_node)) {
			PCPR_ERR("dmr dbv lookup fail\n");
			return;
		}
		if(mtk_oddmr_dmr_fps_lookup(oddmr_data->dmr_data.dmr_vrefresh,
			&bin_wrap->cfg_info[cur_bin_idx], fps_dbv_node, &fps_tb_idx, &fps_node)) {
			PCPR_ERR("dmr fps lookup fail\n");
			return;
		}
		mtk_oddmr_dmr_gain_cfg(comp, handle,
			dbv_node, fps_node, fps_dbv_node, fps_dbv_change_cfg, GAIN_DBV_FPS_NODE);
		//set dmr table
		addr = oddmr_data->dmr_data.bigdmr_mura_table[cur_bin_idx][dbv_tb_idx][fps_tb_idx]->dma_addr;
		mtk_oddmr_write(comp, addr,
			DISP_ODDMR_REG_DMR_BIGDMR_UDMA_CTRL_0, handle);
		mtk_oddmr_write(comp, addr >> 2,
			DISP_ODDMR_REG_DMR_BIGDMR_UDMA_CTRL_1, handle);
	}
}

void mtk_oddmr_dmr_bypass(struct mtk_ddp_comp *comp, int bypass,
		int caller, struct cmdq_pkt *handle)
{
	ODDMRAPI_LOG("+\n");
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	bool dmr_support = oddmr_data->primary_data->dbi_support;
	int cur_bin_idx;

	if (!(dmr_support && handle != NULL))
		return;

	mutex_lock(&oddmr_data->primary_data->dmr_data_lock);
	cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);
	if (oddmr_data->dmr_bypass != bypass) {
		oddmr_data->dmr_bypass = bypass;
		if (bypass == 1)
			mtk_oddmr_set_dmr_enable(comp, 0, handle);
		else if (oddmr_data->dmr_enable && cur_bin_idx >= 0)
			mtk_oddmr_set_dmr_enable(comp, 1, handle);
		DDPINFO("dmr_bypass %d, caller: 0x%x, dmr_enable %d, cur_bin_idx %d\n",
			oddmr_data->dmr_bypass, caller, oddmr_data->dmr_enable, cur_bin_idx);
	}
	mutex_unlock(&oddmr_data->primary_data->dmr_data_lock);
}

bool mtk_drm_dmr_backup(struct drm_crtc *crtc, void *get_phys,
	void *get_virt, unsigned int offset, unsigned int size)
{
#if !IS_ENABLED(CONFIG_MTK_TINYSYS_SCP_CM4_SUPPORT)
	struct mtk_drm_crtc *mtk_crtc = NULL;
	struct mtk_ddp_comp *comp = NULL;
	struct mtk_disp_oddmr *oddmr_data = NULL;
	struct mtk_drm_dmr_cfg_info *dmr_cfg_data = NULL;
	struct mtk_drm_dmr_share_info *share_info;
	unsigned int *reg_addr_backup;
	unsigned int *reg_value_backup;
	unsigned int i, j;
	int cur_bin_idx = 0;
	char *dmr_scp_sh_mem = NULL;

	if (!crtc)
		return false;

	mtk_crtc = to_mtk_crtc(crtc);
	comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_ODDMR, 0);
	if (!comp)
		return false;

	oddmr_data = comp_to_oddmr(comp);

	//memory init
	dmr_get_mem_phys = get_phys;
	dmr_get_mem_virt = get_virt;
	ODDMRFLOW_LOG("%s: scp-aod:%d scp rsv mem:0x%llx(0x%llx)\n", __func__,
		SCP_AOD_MEM_ID, dmr_get_mem_virt(SCP_AOD_MEM_ID), dmr_get_mem_phys(SCP_AOD_MEM_ID));
	dmr_scp_sh_mem = (char *)dmr_get_mem_virt(SCP_AOD_MEM_ID) + offset;
	if (!dmr_scp_sh_mem)
		return false;
	memset((void *)dmr_scp_sh_mem, 0, size);

	ODDMRFLOW_LOG("%s: scp dmr rsv mem:0x%s offset:0x%x size:0x%x\n",
		__func__, dmr_scp_sh_mem, offset, size);
	share_info = (struct mtk_drm_dmr_share_info *)dmr_scp_sh_mem;
	share_info->backup_reg_pa = dmr_get_mem_phys(SCP_AOD_MEM_ID) + offset +
		sizeof(struct mtk_drm_dmr_share_info);
	share_info->dmr_hw_enable = oddmr_data->dmr_enable;
	share_info->panel_width =
		mtk_crtc_get_width_by_comp(__func__, &comp->mtk_crtc->base, comp, true);
	share_info->panel_height =
		mtk_crtc_get_height_by_comp(__func__, &comp->mtk_crtc->base, comp, true);
	reg_addr_backup = (unsigned int *)(dmr_scp_sh_mem + sizeof(struct mtk_drm_dmr_share_info));
	if (oddmr_data->dmr_enable) {
		cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);
		i = 0;
		*(reg_addr_backup+(i++)) = DISP_ODDMR_TOP_CLK_GATING;
		/* spr2rgb */
		*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_DMR_SPR_MODE;
		*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SPR_MASK_2X2;
		*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SPR_MASK_0;
		*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SPR_MASK_1;
		*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SPR_MASK_2;
		*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SPR_MASK_3;
		*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SPR_MASK_4;
		*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SPR_MASK_5;
		*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SPR_X_INIT;
		*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SPR_PANEL_WIDTH;
		*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SPR_REMAP_GAIN;
		*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SPR_REMAP_EN;
		*(reg_addr_backup+(i++)) = DISP_ODDMR_TOP_OD_S2R_BYPASS;
		if (cur_bin_idx != -1) {
			/* static cfg */
			dmr_cfg_data = &oddmr_data->primary_data->dmr_multi_bin[cur_bin_idx];
			memcpy(reg_addr_backup + i,
				dmr_cfg_data->static_cfg.reg_offset,
				dmr_cfg_data->static_cfg.reg_num * sizeof(unsigned int));
				i += dmr_cfg_data->static_cfg.reg_num;
			/* dmr table which is decided by current fps and dbv */
			for (j = 0; j < dmr_cfg_data->dbv_fps_type_num; j++) {
				memcpy(reg_addr_backup + i,
					dmr_cfg_data->fps_dbv_change_cfg[j].reg_offset,
					dmr_cfg_data->fps_dbv_change_cfg[j].reg_num * sizeof(unsigned int));
				i += dmr_cfg_data->fps_dbv_change_cfg[j].reg_num;
			}
			/* dmr table address */
			*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_DMR_UDMA_BASE_ADDR_0;
			*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_DMR_UDMA_BASE_ADDR_1;
			/* DMR control */
			*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_DMR_CLK_EN;
			*(reg_addr_backup+(i++)) = DISP_ODDMR_UDMA_DMR_CTRL70;
			*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_DMR_EN;
			*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_DMR_UDMA_EN;
			*(reg_addr_backup+(i++)) = DISP_ODDMR_TOP_DMR_BYPASS;
			*(reg_addr_backup+(i++)) = DISP_ODDMR_DDREN_CTRL_DMR;
			*(reg_addr_backup+(i++)) = DISP_ODDMR_UDMA_DMR_CTRL30;
			*(reg_addr_backup+(i++)) = DISP_ODDMR_SMI_SB_FLG_DMR;
			if (oddmr_data->data->dmr_version == MTK_DMR_V2) {
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_H_CROP_EN_R;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_H_CROP_EN_G;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_H_CROP_EN_B;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_DMR_UDMA_LN_OFFSET;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_DMR_UDMA_WIDTH_OUT;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_DMR_UDMA_HEIGHT_OUT;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_UDMA_X_INI0;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SCALE_SIZE_V_00;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SCALE_SIZE_V_02;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SCALE_SIZE_V_04;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SCALE_SIZE_V_06;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SCALE_SIZE_V_08;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SCALE_SIZE_V_0A;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SCALE_SIZE_V_0C;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SCALE_SIZE_V_0E;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SCALE_SIZE_V_10;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SCALE_SIZE_V_12;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SCALE_SIZE_V_14;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SCALE_SIZE_V_16;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SCALE_SIZE_V_18;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SCALE_SIZE_V_1A;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SCALE_SIZE_V_1C;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SCALE_SIZE_V_1E;
				*(reg_addr_backup+(i++)) = DISP_ODDMR_REG_SCL_VSIZE;
			}
		}
		share_info->backup_reg_size = i;
		share_info->backup_value_pa = share_info->backup_reg_pa + i * sizeof(unsigned int);
		reg_value_backup = reg_addr_backup + i;
		/* copy dmr reg value to scp */
		for(j = 0; j < i; j++)
			*(reg_value_backup + j) = mtk_oddmr_read(comp, *(reg_addr_backup + j));
	}
#endif /* !CONFIG_MTK_TINYSYS_SCP_CM4_SUPPORT */
	return true;
}
EXPORT_SYMBOL(mtk_drm_dmr_backup);

int mtk_oddmr_get_dmr_enable(struct mtk_ddp_comp *comp)
{
	int en = 0;
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	int cur_bin_idx = atomic_read(&oddmr_data->dmr_data.cur_bin_idx);

	if (oddmr_data->primary_data->dmr_support == 0)
		return 0;
	if (oddmr_data->primary_data->dmr_state < ODDMR_INIT_DONE) {
		if (oddmr_data->data->dmr_version == MTK_DMR_V2 &&
			oddmr_data->primary_data->bigdmr_state < ODDMR_INIT_DONE)
			return 0;
	}
	if ((oddmr_data->dmr_enable == 1) && (cur_bin_idx != -1))
		en = 1;
	ODDMRLOW_LOG("en %d: dmr_enable %d, cur_bin_idx %d\n",
		en, oddmr_data->dmr_enable, cur_bin_idx);

	return en;
}

void mtk_oddmr_get_dmr_cus_own_data(struct mtk_ddp_comp *comp,
	struct cus_own_data *cus_data)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	bool dmr_support = oddmr_data->primary_data->dmr_support;
	unsigned int cus_data_state;
	unsigned int size = 0;

	ODDMRAPI_LOG("+\n");
	if (!dmr_support) {
		ODDMRFLOW_LOG("%s: dmr is not support\n", __func__);
		return;
	}
	if (oddmr_data->primary_data->dmr_state < ODDMR_INIT_DONE) {
		ODDMRFLOW_LOG("%s: dmr bin file loading not finished\n", __func__);
		return;
	}
	if (!oddmr_data->dmr_enable) {
		ODDMRFLOW_LOG("%s: dmr is disabled\n", __func__);
		return;
	}
	if(!cus_data_state) {
		ODDMRFLOW_LOG("%s: dmr customer own data not be loaded\n", __func__);
		return;
	}

	mutex_lock(&oddmr_data->primary_data->dmr_cus_own_data_lock);
	cus_data_state = atomic_read(&oddmr_data->dmr_data.cus_own_data_state);
	size = oddmr_data->primary_data->dmr_cus_own_data.size;
	if(size > 0 && cus_data && cus_data->data) {
		cus_data->size = size;
		memcpy(cus_data->data, oddmr_data->primary_data->dmr_cus_own_data.data, size);
	}
	mutex_unlock(&oddmr_data->primary_data->dmr_cus_own_data_lock);
}

void mtk_oddmr_dmr_set_dmr_dump_enable (struct mtk_ddp_comp *comp, unsigned int en)
{
	ODDMRFLOW_LOG("dmr_dump_en:%d\n", en);
	g_dmr_dump_en = en;
}

void mtk_oddmr_dmr_customize_info_dump(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_oddmr *oddmr_data = comp_to_oddmr(comp);
	struct mtk_drm_oddmr_binset_cfg_info *cus_binset = NULL;
	struct mtk_drm_cus_setting_info *cus_setting = NULL;
	unsigned int binset_state = 0;
	unsigned int setting_state = 0;
	unsigned int value, offset;
	unsigned int DBV_num, FPS_num;
	unsigned int i, j, k;
	unsigned int m, t; //dbv_mode, dbv_pfs_type
	unsigned int reg_cnt = 0;
	unsigned int dbv_idx, fps_idx;
	char result[512];
	unsigned int result_offset;

	binset_state = atomic_read(&oddmr_data->dmr_data.cus_binset_state);
	if(binset_state) {
		cus_binset = &oddmr_data->primary_data->dmr_cus_binset_info;
		DDPMSG("-- DeMura Customize binset info dump --\n");
		DDPMSG("==>binfile_num=%u binset_num=%u\n",
			cus_binset->binfile_num, cus_binset->binset_num);
		for(i = 0; i < cus_binset->binset_num; i++) {
			DDPMSG("==>binset%u\n", i);
			DDPMSG("==>dbv_interval_num: %u\n", cus_binset->binset_list[i].dbv_interval_num);
			result_offset = 0;
			for(j = 0; j < cus_binset->binset_list[i].dbv_interval_num; j++)
				result_offset += sprintf(result + result_offset, " %u",
					cus_binset->binset_list[i].dbv_interval_node[j]);
			DDPMSG("==>dbv_interval_bin_idx: %s\n", result);
			result_offset = 0;
			for(j = 0; j < cus_binset->binset_list[i].dbv_interval_num; j++)
				result_offset += sprintf(result + result_offset, " %d",
					cus_binset->binset_list[i].dbv_interval_bin_idx[j]);
			DDPMSG("==>dbv_interval_bin_idx: %s\n", result);
		}
		DDPMSG("==>binset remap_params:");
		DDPMSG("==>remap_gain_target_code=%u\n",
			cus_binset->remap_params.remap_gain_target_code);
		result_offset = 0;
		for(i = 0; i < cus_binset->remap_params.remap_reduce_offset_num; i++)
			result_offset += sprintf(result + result_offset, " %u",
					cus_binset->remap_params.remap_reduce_offset_node[i]);
		DDPMSG("==>remap_reduce_offset_node: %s\n", result);
		result_offset = 0;
		for(i = 0; i < cus_binset->remap_params.remap_reduce_offset_num; i++)
			result_offset += sprintf(result + result_offset, " %u",
					cus_binset->remap_params.remap_reduce_offset_value[i]);
		DDPMSG("==>remap_reduce_offset_value: %s\n", result);

		result_offset = 0;
		for(i = 0; i < cus_binset->remap_params.remap_dbv_gain_num; i++)
			result_offset += sprintf(result + result_offset, " %u",
					cus_binset->remap_params.remap_dbv_gain_node[i]);
		DDPMSG("==>remap_dbv_gain_node: %s\n", result);
		result_offset = 0;
		for(i = 0; i < cus_binset->remap_params.remap_dbv_gain_num; i++)
			result_offset += sprintf(result + result_offset, " %u",
					cus_binset->remap_params.remap_dbv_gain_value[i]);
		DDPMSG("==>remap_dbv_gain_value: %s\n", result);
		DDPMSG("-- DeMura Customize binset info dump End--");
	}

	setting_state = atomic_read(&oddmr_data->dmr_data.cus_setting_state);
	if (setting_state == 0) {
		DDPMSG("%s, Customer setting is disabled\n", __func__);
		return;
	}
	cus_setting = &oddmr_data->primary_data->dmr_cus_setting_info;
	DDPMSG("-- DeMura Customize setting info dump --\n");
	DDPMSG("==>dbv_mode_num=%u\n", cus_setting->dbv_mode_num);
	DDPMSG("==>default_dbv_mode=%u\n", cus_setting->default_dbv_mode);
	DDPMSG("==>dbv_fps_type_num=%d\n", cus_setting->dbv_fps_type_num);
	for(m = 0; m < cus_setting->dbv_mode_num; m++) {
		for (t = 0; t < DBV_FPS_TYPE_NUM; t++) {
			switch (t) {
			case GAIN_DBV_FPS_NODE:
				DDPMSG("===== dbv_mode:%u GAIN_DBV_FPS_NODE: =====\n", m);
				DDPMSG("==>remap_gain_target_code=%u\n",
					cus_setting->fps_dbv_node[m][t].remap_gain_target_code);
				result_offset = 0;
				for(i = 0; i < cus_setting->fps_dbv_node[m][t].remap_reduce_offset_num; i++)
					result_offset += sprintf(result + result_offset, " %u",
						cus_setting->fps_dbv_node[m][t].remap_reduce_offset_node[i]);
				DDPMSG("==>remap_reduce_offset_node:%s\n", result);
				result_offset = 0;
				for(i = 0; i < cus_setting->fps_dbv_node[m][t].remap_reduce_offset_num; i++)
					result_offset += sprintf(result + result_offset, " %u",
						cus_setting->fps_dbv_node[m][t].remap_reduce_offset_value[i]);
				DDPMSG("==>remap_reduce_offset_value:%s\n", result);

				result_offset = 0;
				for(i = 0; i < cus_setting->fps_dbv_node[m][t].remap_dbv_gain_num; i++)
					result_offset += sprintf(result + result_offset, " %u",
						cus_setting->fps_dbv_node[m][t].remap_dbv_gain_node[i]);
				DDPMSG("==>remap_dbv_gain_node:%s\n", result);
				result_offset = 0;
				for(i = 0; i < cus_setting->fps_dbv_node[m][t].remap_dbv_gain_num; i++)
					result_offset += sprintf(result + result_offset, " %u",
						cus_setting->fps_dbv_node[m][t].remap_dbv_gain_value[i]);
				DDPMSG("==>remap_dbv_gain_value:%s\n", result);
				break;
			case RATIO_DBV_FPS_NODE:
				DDPMSG("===== dbv_mode:%u RATIO_DBV_FPS_NODE: =====\n", m);
				break;
			case MASK_DBV_FPS_NODE:
				DDPMSG("===== dbv_mode:%u MASK_DBV_FPS_NODE: =====\n", m);
				break;
			default:
				break;
			}
			result_offset = 0;
			for(i = 0; i < cus_setting->fps_dbv_node[m][t].DBV_num; i++)
				result_offset += sprintf(result + result_offset, " %d",
					cus_setting->fps_dbv_node[m][t].DBV_node[i]);
			DDPMSG("==>DBV_node:%s\n", result);
			result_offset = 0;
			for(i = 0; i < cus_setting->fps_dbv_node[m][t].FPS_num; i++)
				result_offset += sprintf(result + result_offset, " %d",
					cus_setting->fps_dbv_node[m][t].FPS_node[i]);
			DDPMSG("==>FPS_node:%s\n", result);
			DDPMSG("==>reg_num=%u\n", cus_setting->fps_dbv_change_cfg[m][t].reg_num);
			DBV_num = cus_setting->fps_dbv_node[m][t].DBV_num;
			FPS_num = cus_setting->fps_dbv_node[m][t].FPS_num;
			for(i = 0; i < DBV_num * FPS_num; i++) {
				result_offset = 0;
				dbv_idx = i / FPS_num;
				fps_idx = i % FPS_num;
				DDPMSG("==>DBV_node[%u]=%u FPS_node[%u]=%u calculate_result:\n",
					dbv_idx, cus_setting->fps_dbv_node[m][t].DBV_node[dbv_idx],
					fps_idx, cus_setting->fps_dbv_node[m][t].FPS_node[fps_idx]);
				reg_cnt = 0;
				for(j = 0; j < cus_setting->fps_dbv_change_cfg[m][t].reg_num; j++) {
					reg_cnt++;
					offset = i * cus_setting->fps_dbv_change_cfg[m][t].reg_num + j;
					value = cus_setting->fps_dbv_change_cfg[m][t].reg_value[offset];
					result_offset += sprintf(result + result_offset, " %d", value);
					if(reg_cnt % 7 == 0) {
						DDPMSG("    %s\n", result);
						result_offset = 0;
					}
				}
				if(reg_cnt % 7 != 0)
					DDPMSG("    %s\n", result);
			}
		}
	}
	DDPMSG("-- DeMura Customize setting info dump End --\n");
}

