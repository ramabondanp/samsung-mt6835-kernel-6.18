/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef _CAMSV_REGS_H
#define _CAMSV_REGS_H

#define REG_CAMSVCENTRAL_HOST_VM_MODE 0x000
union CAMSVCENTRAL_HOST_VM_MODE {
	struct {
		unsigned int CAMSVCENTRAL_HOST_MULTI_VM_MODE : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_CAMSV_SPARE0 0x004
union CAMSVCENTRAL_HOST_CAMSV_SPARE0 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_CAMSV_SPARE0 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_CAMSV_DCM_DIS 0x008
union CAMSVCENTRAL_HOST_CAMSV_DCM_DIS {
	struct {
		unsigned int CAMSVCENTRAL_HOST_DMA_DCM_DIS : 1;
		unsigned int CAMSVCENTRAL_HOST_DEBUG_DCM_DIS : 1;
		unsigned int CAMSVCENTRAL_HOST_FUNC_DCM_DIS : 1;
		unsigned int CAMSVCENTRAL_HOST_SPARE_DCM_DIS : 1;
		unsigned int CAMSVCENTRAL_HOST_FREE_RUN_DCM_DIS : 1;
		unsigned int rsv_5 : 27;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_CAMSV_DCM_STATUS 0x00C
union CAMSVCENTRAL_HOST_CAMSV_DCM_STATUS {
	struct {
		unsigned int CAMSVCENTRAL_HOST_DMA_DCM_STATUS : 1;
		unsigned int CAMSVCENTRAL_HOST_DEBUG_DCM_STATUS : 1;
		unsigned int CAMSVCENTRAL_HOST_FUNC_DCM_STATUS : 1;
		unsigned int CAMSVCENTRAL_HOST_SPARE_DCM_STATUS : 1;
		unsigned int CAMSVCENTRAL_HOST_FREE_RUN_DCM_STATUS : 1;
		unsigned int rsv_5 : 27;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_DBG_DATA_SENINF 0x010
union CAMSVCENTRAL_HOST_DBG_DATA_SENINF {
	struct {
		unsigned int CAMSVCENTRAL_HOST_DBG_DATA_SENINF : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_DBG_SEL_OUT_ARB 0x014
union CAMSVCENTRAL_HOST_DBG_SEL_OUT_ARB {
	struct {
		unsigned int CAMSVCENTRAL_HOST_DBG_SEL_OUT_ARB : 3;
		unsigned int rsv_3 : 29;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_DBG_DATA_OUT_ARB 0x018
union CAMSVCENTRAL_HOST_DBG_DATA_OUT_ARB {
	struct {
		unsigned int CAMSVCENTRAL_HOST_DBG_DATA_OUT_ARB : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_DBG_SEL_TILE 0x01C
union CAMSVCENTRAL_HOST_DBG_SEL_TILE {
	struct {
		unsigned int CAMSVCENTRAL_HOST_DBG_SEL_TILE : 3;
		unsigned int rsv_3 : 29;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_DBG_DATA_TILE 0x020
union CAMSVCENTRAL_HOST_DBG_DATA_TILE {
	struct {
		unsigned int CAMSVCENTRAL_HOST_DBG_DATA_TILE : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_DBG_SEL_TAG 0x024
union CAMSVCENTRAL_HOST_DBG_SEL_TAG {
	struct {
		unsigned int CAMSVCENTRAL_HOST_DBG_SEL_TAG : 3;
		unsigned int rsv_3 : 29;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_DBG_DATA_TAG 0x028
union CAMSVCENTRAL_HOST_DBG_DATA_TAG {
	struct {
		unsigned int CAMSVCENTRAL_HOST_DBG_DATA_TAG : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_DBG_SEL_CENTRAL 0x02C
union CAMSVCENTRAL_HOST_DBG_SEL_CENTRAL {
	struct {
		unsigned int CAMSVCENTRAL_HOST_DBG_SEL_CENTRAL : 3;
		unsigned int rsv_3 : 29;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_DBG_DATA_CENTRAL 0x030
union CAMSVCENTRAL_HOST_DBG_DATA_CENTRAL {
	struct {
		unsigned int CAMSVCENTRAL_HOST_DBG_DATA_CENTRAL : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_SEN_MODE 0x034
union CAMSVCENTRAL_HOST_SEN_MODE {
	struct {
		unsigned int CAMSVCENTRAL_HOST_CMOS_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_SAT_SWITCH_GROUP : 1;
		unsigned int CAMSVCENTRAL_HOST_SAT_DROP_EN : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVCENTRAL_HOST_SENINF_PIX_MODE : 1;
		unsigned int rsv_5 : 6;
		unsigned int CAMSVCENTRAL_HOST_TG_MODE_OFF : 1;
		unsigned int CAMSVCENTRAL_HOST_PXL_CNT_RST_SRC : 1;
		unsigned int CAMSVCENTRAL_HOST_FLUSH_ALL_SRC_DIS : 1;
		unsigned int CAMSVCENTRAL_HOST_CMOS_RDY_SEL : 1;
		unsigned int CAMSVCENTRAL_HOST_FIFO_FULL_SEL : 1;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVCENTRAL_HOST_VSYNC_INT_POL : 1;
		unsigned int rsv_25 : 1;
		unsigned int CAMSVCENTRAL_HOST_RGBW_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_LINE_OK_CHECK : 1;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_VF_CON 0x038
union CAMSVCENTRAL_HOST_VF_CON {
	struct {
		unsigned int rsv_0 : 1;
		unsigned int CAMSVCENTRAL_HOST_SINGLE_MODE : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_HOST_FR_CON : 3;
		unsigned int rsv_7 : 1;
		unsigned int CAMSVCENTRAL_HOST_SP_DELAY : 3;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_HOST_SPDELAY_MODE : 1;
		unsigned int CAMSVCENTRAL_HOST_VFDATA_EN_MUX_0_SEL : 1;
		unsigned int CAMSVCENTRAL_HOST_VFDATA_EN_MUX_1_SEL : 1;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_PATH_CFG 0x03C
union CAMSVCENTRAL_HOST_PATH_CFG {
	struct {
		unsigned int rsv_0 : 4;
		unsigned int CAMSVCENTRAL_HOST_JPGINF_EN : 1;
		unsigned int rsv_5 : 2;
		unsigned int CAMSVCENTRAL_HOST_JPG_LINEND_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_SYNC_VF_EN_DB_LOAD_DIS : 1;
		unsigned int rsv_9 : 10;
		unsigned int CAMSVCENTRAL_HOST_EXP_ESC : 1;
		unsigned int rsv_20 : 12;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_DDR_CFG 0x040
union CAMSVCENTRAL_HOST_DDR_CFG {
	struct {
		unsigned int CAMSVCENTRAL_HOST_DDR_TIMER_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_DDR_OR_CQ_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_DDR_MODE_SEL : 2;
		unsigned int CAMSVCENTRAL_HOST_DDR_SET : 1;
		unsigned int CAMSVCENTRAL_HOST_DDR_CLEAR : 1;
		unsigned int rsv_6 : 10;
		unsigned int CAMSVCENTRAL_HOST_DDREN_SW_R : 1;
		unsigned int rsv_17 : 3;
		unsigned int CAMSVCENTRAL_HOST_WLA2P0_EN : 1;
		unsigned int rsv_21 : 11;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_DDR_THRESHOLD 0x044
union CAMSVCENTRAL_HOST_DDR_THRESHOLD {
	struct {
		unsigned int CAMSVCENTRAL_HOST_DDR_THRESHOLD : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_BW_QOS_CFG 0x048
union CAMSVCENTRAL_HOST_BW_QOS_CFG {
	struct {
		unsigned int CAMSVCENTRAL_HOST_BW_QOS_TIMER_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_BW_QOS_OR_CQ_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_BW_QOS_MODE_SEL : 2;
		unsigned int CAMSVCENTRAL_HOST_BW_QOS_SET : 1;
		unsigned int CAMSVCENTRAL_HOST_BW_QOS_CLEAR : 1;
		unsigned int rsv_6 : 10;
		unsigned int CAMSVCENTRAL_HOST_BW_QOS_SW_R : 1;
		unsigned int rsv_17 : 15;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_BW_QOS_THRESHOLD 0x04C
union CAMSVCENTRAL_HOST_BW_QOS_THRESHOLD {
	struct {
		unsigned int CAMSVCENTRAL_HOST_BW_QOS_THRESHOLD : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_OPTION_CFG 0x050
union CAMSVCENTRAL_HOST_OPTION_CFG {
	struct {
		unsigned int CAMSVCENTRAL_HOST_OFF_KEEP_FLUSH : 1;
		unsigned int CAMSVCENTRAL_HOST_OFF_STOP_TILE : 1;
		unsigned int CAMSVCENTRAL_HOST_FLUSH_ALL_CLR_CNT : 1;
		unsigned int CAMSVCENTRAL_HOST_ON_START_CQ_BUSY : 1;
		unsigned int CAMSVCENTRAL_HOST_ON_START_ENQ_FAIL : 1;
		unsigned int CAMSVCENTRAL_HOST_ON_START_CNT : 1;
		unsigned int CAMSVCENTRAL_HOST_SAT_CASE3_CLR_FBC_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_VF_OFF_MASK_DB_LOAD : 1;
		unsigned int CAMSVCENTRAL_HOST_OPTION_M_DCIF_MASK : 1;
		unsigned int CAMSVCENTRAL_HOST_OPTION_ACTIVE_SRC : 1;
		unsigned int rsv_10 : 1;
		unsigned int CAMSVCENTRAL_HOST_MULTI_SUB_IRQ_MODE : 1;
		unsigned int rsv_12 : 1;
		unsigned int CAMSVCENTRAL_HOST_LEN_FULL_OPTION : 1;
		unsigned int rsv_14 : 1;
		unsigned int CAMSVCENTRAL_HOST_EN_LEGACY_MSTREAM_ERR : 1;
		unsigned int CAMSVCENTRAL_HOST_8S_DCIF_SKIP_SIGNAL_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_WLA_WITH_DDREN_MODE : 1;
		unsigned int CAMSVCENTRAL_HOST_MSTREAM_AFR_ERR_OPTION1 : 1;
		unsigned int CAMSVCENTRAL_HOST_FBC_CNT_LIMIT_2 : 1;
		unsigned int rsv_20 : 12;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_MULTI_THREAD_CFG 0x054
union CAMSVCENTRAL_HOST_MULTI_THREAD_CFG {
	struct {
		unsigned int CAMSVCENTRAL_HOST_MULTI_THREAD_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_MULTI_VF_MODE : 1;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_ERR_CTL 0x058
union CAMSVCENTRAL_HOST_ERR_CTL {
	struct {
		unsigned int CAMSVCENTRAL_HOST_GRAB_ERR_FLIMIT_NO : 4;
		unsigned int CAMSVCENTRAL_HOST_GRAB_ERR_FLIMIT_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_GRAB_ERR_EN : 1;
		unsigned int rsv_6 : 2;
		unsigned int CAMSVCENTRAL_HOST_REZ_OVRUN_FLIMIT_NO : 4;
		unsigned int CAMSVCENTRAL_HOST_REZ_OVRUN_FLIMIT_EN : 1;
		unsigned int rsv_13 : 3;
		unsigned int CAMSVCENTRAL_HOST_GROUP_PXL_ERR_EN : 1;
		unsigned int rsv_17 : 3;
		unsigned int CAMSVCENTRAL_HOST_DC_ERR_RECOVER_EN : 1;
		unsigned int rsv_21 : 1;
		unsigned int CAMSVCENTRAL_HOST_ERR_SKIP_MODE : 1;
		unsigned int rsv_23 : 9;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_TAG_R_SEL 0x05C
union CAMSVCENTRAL_HOST_TAG_R_SEL {
	struct {
		unsigned int rsv_0 : 22;
		unsigned int CAMSVCENTRAL_HOST_LATCH_SELECT : 5;
		unsigned int CAMSVCENTRAL_HOST_READ_SELECT : 5;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_DAT_NO_R 0x060
union CAMSVCENTRAL_HOST_DAT_NO_R {
	struct {
		unsigned int CAMSVCENTRAL_HOST_DAT_NO_R : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_FRM_CNT_ST_R 0x064
union CAMSVCENTRAL_HOST_FRM_CNT_ST_R {
	struct {
		unsigned int CAMSVCENTRAL_HOST_REZ_OVRUN_FCNT_R : 4;
		unsigned int rsv_4 : 4;
		unsigned int CAMSVCENTRAL_HOST_GRAB_ERR_FCNT_R : 4;
		unsigned int rsv_12 : 20;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_FRMSIZE_ST_R 0x068
union CAMSVCENTRAL_HOST_FRMSIZE_ST_R {
	struct {
		unsigned int CAMSVCENTRAL_HOST_LINE_CNT_R : 16;
		unsigned int CAMSVCENTRAL_HOST_PXL_CNT_R : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_DAT_NO 0x06C
union CAMSVCENTRAL_HOST_DAT_NO {
	struct {
		unsigned int CAMSVCENTRAL_HOST_DAT_NO : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_FRMSIZE_ST 0x070
union CAMSVCENTRAL_HOST_FRMSIZE_ST {
	struct {
		unsigned int CAMSVCENTRAL_HOST_LINE_CNT : 16;
		unsigned int CAMSVCENTRAL_HOST_PXL_CNT : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_TIME_STAMP_CTL 0x074
union CAMSVCENTRAL_HOST_TIME_STAMP_CTL {
	struct {
		unsigned int CAMSVCENTRAL_HOST_TIME_STAMP_SEL : 1;
		unsigned int CAMSVCENTRAL_HOST_TIME_STP_EN : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_HOST_TIME_STAMP_LOCK : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_HOST_TIME_STAMP_TIE_SPARE0 : 1;
		unsigned int rsv_9 : 23;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_TIME_STAMP_INC_CNT 0x078
union CAMSVCENTRAL_HOST_TIME_STAMP_INC_CNT {
	struct {
		unsigned int CAMSVCENTRAL_HOST_TIME_STAMP_INC_CNT : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_MODULE_DB 0x07C
union CAMSVCENTRAL_HOST_MODULE_DB {
	struct {
		unsigned int rsv_0 : 16;
		unsigned int CAMSVCENTRAL_HOST_SWITCH_FORCE_NEW_SETTING : 1;
		unsigned int rsv_17 : 9;
		unsigned int CAMSVCENTRAL_HOST_CAM_DB_LOAD_FORCE : 1;
		unsigned int rsv_27 : 3;
		unsigned int CAMSVCENTRAL_HOST_CAM_DB_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_CAM_DB_LOCK : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_GROUP_TAG0 0x080
union CAMSVCENTRAL_HOST_GROUP_TAG0 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_GROUP_TAG0 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_GROUP_TAG1 0x084
union CAMSVCENTRAL_HOST_GROUP_TAG1 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_GROUP_TAG1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_GROUP_TAG2 0x088
union CAMSVCENTRAL_HOST_GROUP_TAG2 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_GROUP_TAG2 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_GROUP_TAG3 0x08C
union CAMSVCENTRAL_HOST_GROUP_TAG3 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_GROUP_TAG3 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_VM1_LEGAL_GROUP 0x090
union CAMSVCENTRAL_HOST_VM1_LEGAL_GROUP {
	struct {
		unsigned int CAMSVCENTRAL_HOST_VM1_LEGAL_GROUP : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_VM2_LEGAL_GROUP 0x094
union CAMSVCENTRAL_HOST_VM2_LEGAL_GROUP {
	struct {
		unsigned int CAMSVCENTRAL_HOST_VM2_LEGAL_GROUP : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_VM3_LEGAL_GROUP 0x098
union CAMSVCENTRAL_HOST_VM3_LEGAL_GROUP {
	struct {
		unsigned int CAMSVCENTRAL_HOST_VM3_LEGAL_GROUP : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_VM4_LEGAL_GROUP 0x09C
union CAMSVCENTRAL_HOST_VM4_LEGAL_GROUP {
	struct {
		unsigned int CAMSVCENTRAL_HOST_VM4_LEGAL_GROUP : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_SW_CTL 0x0A0
union CAMSVCENTRAL_HOST_SW_CTL {
	struct {
		unsigned int CAMSVCENTRAL_HOST_CAM_SW_RST : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_DCIF_SET 0x0A4
union CAMSVCENTRAL_HOST_DCIF_SET {
	struct {
		unsigned int CAMSVCENTRAL_HOST_CAMSV_DCIF_CQ_START_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_CAMSV_DCIF_OUT_EN : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_HOST_DCIF_QUEUE_MODE : 1;
		unsigned int rsv_5 : 1;
		unsigned int CAMSVCENTRAL_HOST_DCIF_SDL_MODE : 1;
		unsigned int rsv_7 : 9;
		unsigned int CAMSVCENTRAL_HOST_DCIF_SOF_DELAY_EN : 4;
		unsigned int rsv_20 : 4;
		unsigned int CAMSVCENTRAL_HOST_DCIF_MASK_RAWA : 1;
		unsigned int CAMSVCENTRAL_HOST_DCIF_MASK_RAWB : 1;
		unsigned int CAMSVCENTRAL_HOST_DCIF_MASK_RAWC : 1;
		unsigned int rsv_27 : 5;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_DCIF_SEL 0x0A8
union CAMSVCENTRAL_HOST_DCIF_SEL {
	struct {
		unsigned int CAMSVCENTRAL_HOST_DCIF_SEL : 3;
		unsigned int rsv_3 : 29;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_SOF_DELAY_EN 0x0AC
union CAMSVCENTRAL_HOST_SOF_DELAY_EN {
	struct {
		unsigned int CAMSVCENTRAL_HOST_SOF_DELAY_EN : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_SHARE_SRAM_PORT1 0x0B0
union CAMSVCENTRAL_HOST_SHARE_SRAM_PORT1 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_SHARE_SRAM_PORT1_REQ : 1;
		unsigned int rsv_1 : 3;
		unsigned int CAMSVCENTRAL_HOST_SHARE_SRAM_PORT1_NUM : 5;
		unsigned int rsv_9 : 23;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_SHARE_SRAM_PORT2 0x0B4
union CAMSVCENTRAL_HOST_SHARE_SRAM_PORT2 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_SHARE_SRAM_PORT2_REQ : 1;
		unsigned int rsv_1 : 3;
		unsigned int CAMSVCENTRAL_HOST_SHARE_SRAM_PORT2_NUM : 5;
		unsigned int rsv_9 : 23;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_SHARE_SRAM_PORT3 0x0B8
union CAMSVCENTRAL_HOST_SHARE_SRAM_PORT3 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_SHARE_SRAM_PORT3_REQ : 1;
		unsigned int rsv_1 : 3;
		unsigned int CAMSVCENTRAL_HOST_SHARE_SRAM_PORT3_NUM : 5;
		unsigned int rsv_9 : 23;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_SHARE_SRAM_CTL 0x0BC
union CAMSVCENTRAL_HOST_SHARE_SRAM_CTL {
	struct {
		unsigned int CAMSVCENTRAL_HOST_SHARE_SRAM_SRST_TRIG : 1;
		unsigned int rsv_1 : 3;
		unsigned int CAMSVCENTRAL_HOST_SHARE_SRAM_SRST_ST : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_HOST_SHARE_SRAM_DEQ_GRP : 2;
		unsigned int rsv_10 : 2;
		unsigned int CAMSVCENTRAL_HOST_CHK_EXTRA_FIFO1_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_CHK_EXTRA_FIFO2_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_CHK_EXTRA_FIFO3_EN : 1;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_SHARE_SRAM_TIME_OUT 0x0C0
union CAMSVCENTRAL_HOST_SHARE_SRAM_TIME_OUT {
	struct {
		unsigned int CAMSVCENTRAL_HOST_SHARE_SRAM_TIME_OUT_CYC : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_CID_CHK_SENINF 0x0C4
union CAMSVCENTRAL_HOST_CID_CHK_SENINF {
	struct {
		unsigned int CAMSVCENTRAL_HOST_CAMSV_SENINF_CID_CHK_EN : 1;
		unsigned int rsv_1 : 3;
		unsigned int CAMSVCENTRAL_HOST_CAMSV_SENINF_VIO_CID : 5;
		unsigned int rsv_9 : 23;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_CID_CHK_RAW_DCIF 0x0C8
union CAMSVCENTRAL_HOST_CID_CHK_RAW_DCIF {
	struct {
		unsigned int CAMSVCENTRAL_HOST_RAWA_DCIF_CID_CHK_EN : 1;
		unsigned int rsv_1 : 3;
		unsigned int CAMSVCENTRAL_HOST_RAWA_DCIF_VIO_CID : 5;
		unsigned int rsv_9 : 1;
		unsigned int CAMSVCENTRAL_HOST_RAWB_DCIF_CID_CHK_EN : 1;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_HOST_RAWB_DCIF_VIO_CID : 5;
		unsigned int rsv_17 : 1;
		unsigned int CAMSVCENTRAL_HOST_RAWC_DCIF_CID_CHK_EN : 1;
		unsigned int rsv_19 : 1;
		unsigned int CAMSVCENTRAL_HOST_RAWC_DCIF_VIO_CID : 5;
		unsigned int rsv_25 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_CID_CHK_APB 0x0CC
union CAMSVCENTRAL_HOST_CID_CHK_APB {
	struct {
		unsigned int rsv_0 : 4;
		unsigned int CAMSVCENTRAL_HOST_APB_VIO_CID : 5;
		unsigned int rsv_9 : 23;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_CID_CHK_INT_STX 0x0D0
union CAMSVCENTRAL_HOST_CID_CHK_INT_STX {
	struct {
		unsigned int CAMSVCENTRAL_HOST_CHK_CID_SENINF_IRQ_STX : 1;
		unsigned int CAMSVCENTRAL_HOST_CHK_CID_RAWA_DCIF_IRQ_STX : 1;
		unsigned int CAMSVCENTRAL_HOST_CHK_CID_APB_IRQ_STX : 1;
		unsigned int CAMSVCENTRAL_HOST_CHK_CID_RAWB_DCIF_IRQ_STX : 1;
		unsigned int CAMSVCENTRAL_HOST_CHK_CID_RAWC_DCIF_IRQ_STX : 1;
		unsigned int CAMSVCENTRAL_HOST_CHK_CID_PDA0_DCIF_IRQ_STX : 1;
		unsigned int CAMSVCENTRAL_HOST_CHK_CID_PDA1_DCIF_IRQ_STX : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_CID_CHK_IRQ_TRIG 0x0D4
union CAMSVCENTRAL_HOST_CID_CHK_IRQ_TRIG {
	struct {
		unsigned int CAMSVCENTRAL_HOST_SENINF_CID_CHK_INT_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_RAWA_DCIF_CID_CHK_INT_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_APB_CID_CHK_INT_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_RAWB_DCIF_CID_CHK_INT_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_RAWC_DCIF_CID_CHK_INT_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_PDA0_DCIF_CID_CHK_INT_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_PDA1_DCIF_CID_CHK_INT_TRIG : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_PDA_DCIF_SET 0x0D8
union CAMSVCENTRAL_HOST_PDA_DCIF_SET {
	struct {
		unsigned int CAMSVCENTRAL_HOST_PDA_DCIF_OUT_EN : 1;
		unsigned int rsv_1 : 3;
		unsigned int CAMSVCENTRAL_HOST_PDA_DCIF_SEL : 2;
		unsigned int rsv_6 : 26;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_STG_TRIG_0 0x0DC
union CAMSVCENTRAL_HOST_STG_TRIG_0 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_STG_TRIG_OFST_0 : 28;
		unsigned int CAMSVCENTRAL_HOST_STG_TRIG_SRC_0 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_STG_TRIG_1 0x0E0
union CAMSVCENTRAL_HOST_STG_TRIG_1 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_STG_TRIG_OFST_1 : 28;
		unsigned int CAMSVCENTRAL_HOST_STG_TRIG_SRC_1 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_STG_TRIG_2 0x0E4
union CAMSVCENTRAL_HOST_STG_TRIG_2 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_STG_TRIG_OFST_2 : 28;
		unsigned int CAMSVCENTRAL_HOST_STG_TRIG_SRC_2 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_STG_TRIG_3 0x0E8
union CAMSVCENTRAL_HOST_STG_TRIG_3 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_STG_TRIG_OFST_3 : 28;
		unsigned int CAMSVCENTRAL_HOST_STG_TRIG_SRC_3 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_IRQ_CTL 0x0EC
union CAMSVCENTRAL_HOST_IRQ_CTL {
	struct {
		unsigned int rsv_0 : 16;
		unsigned int CAMSVCENTRAL_HOST_CAMSV_VERIFY_EN : 1;
		unsigned int rsv_17 : 13;
		unsigned int CAMSVCENTRAL_HOST_INT_WCLR_EN_CCU : 1;
		unsigned int CAMSVCENTRAL_HOST_INT_WCLR_EN : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_TOP_IRQ_TRIG 0x0F0
union CAMSVCENTRAL_HOST_TOP_IRQ_TRIG {
	struct {
		unsigned int rsv_0 : 10;
		unsigned int CAMSVCENTRAL_HOST_IMG1_SRAM_GET_DONE_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_SRAM_FREE_DONE_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_FREE_TIMEOUT_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_FAIL_REQ_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_DOUBLE_REQ_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_SRAM_GET_DONE_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_SRAM_FREE_DONE_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_FREE_TIMEOUT_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_FAIL_REQ_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_DOUBLE_REQ_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_SRAM_GET_DONE_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_SRAM_FREE_DONE_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_FREE_TIMEOUT_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_INT_FPGA_ERR_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_DMA_SRAM_FULL_ST_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_CQ_BUSY_DROP_ST_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_SAT_CASE2_ERR_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_SAT_CASE3_ERR_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_SAT_COMPLETE_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_SAT_PREVIOUS_INCOMP_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_MSTREAM_INCOMP_ERR_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_UFO_RUSH_ERR_IRQ_TRIG : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_TOP_STATUS_EN 0x0F4
union CAMSVCENTRAL_HOST_TOP_STATUS_EN {
	struct {
		unsigned int rsv_0 : 10;
		unsigned int CAMSVCENTRAL_HOST_IMG1_SRAM_GET_DONE_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_SRAM_FREE_DONE_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_FREE_TIMEOUT_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_FAIL_REQ_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_DOUBLE_REQ_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_SRAM_GET_DONE_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_SRAM_FREE_DONE_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_FREE_TIMEOUT_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_FAIL_REQ_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_DOUBLE_REQ_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_SRAM_GET_DONE_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_SRAM_FREE_DONE_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_FREE_TIMEOUT_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_FAIL_REQ_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_DOUBLE_REQ_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_INT_FPGA_ERR_EN : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_TOP_STATUS 0x0F8
union CAMSVCENTRAL_HOST_TOP_STATUS {
	struct {
		unsigned int rsv_0 : 10;
		unsigned int CAMSVCENTRAL_HOST_IMG1_SRAM_GET_DONE : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_SRAM_FREE_DONE : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_FREE_TIMEOUT : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_FAIL_REQ : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_DOUBLE_REQ : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_SRAM_GET_DONE : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_SRAM_FREE_DONE : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_FREE_TIMEOUT : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_FAIL_REQ : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_DOUBLE_REQ : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_SRAM_GET_DONE : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_SRAM_FREE_DONE : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_FREE_TIMEOUT : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_FAIL_REQ : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_DOUBLE_REQ : 1;
		unsigned int CAMSVCENTRAL_HOST_INT_FPGA_ERR : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_TOP_CCU_STATUS_EN 0x0FC
union CAMSVCENTRAL_HOST_TOP_CCU_STATUS_EN {
	struct {
		unsigned int rsv_0 : 10;
		unsigned int CAMSVCENTRAL_HOST_IMG1_SRAM_GET_DONE_CCU_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_SRAM_FREE_DONE_CCU_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_FREE_TIMEOUT_CCU_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_FAIL_REQ_CCU_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_DOUBLE_REQ_CCU_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_SRAM_GET_DONE_CCU_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_SRAM_FREE_DONE_CCU_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_FREE_TIMEOUT_CCU_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_FAIL_REQ_CCU_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_DOUBLE_REQ_CCU_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_SRAM_GET_DONE_CCU_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_SRAM_FREE_DONE_CCU_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_FREE_TIMEOUT_CCU_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_FAIL_REQ_CCU_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_DOUBLE_REQ_CCU_EN : 1;
		unsigned int CAMSVCENTRAL_HOST_INT_FPGA_ERR_CCU_EN : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_TOP_CCU_STATUS 0x100
union CAMSVCENTRAL_HOST_TOP_CCU_STATUS {
	struct {
		unsigned int rsv_0 : 10;
		unsigned int CAMSVCENTRAL_HOST_IMG1_SRAM_GET_DONE_CCU : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_SRAM_FREE_DONE_CCU : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_FREE_TIMEOUT_CCU : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_FAIL_REQ_CCU : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG1_DOUBLE_REQ_CCU : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_SRAM_GET_DONE_CCU : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_SRAM_FREE_DONE_CCU : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_FREE_TIMEOUT_CCU : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_FAIL_REQ_CCU : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG2_DOUBLE_REQ_CCU : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_SRAM_GET_DONE_CCU : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_SRAM_FREE_DONE_CCU : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_FREE_TIMEOUT_CCU : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_FAIL_REQ_CCU : 1;
		unsigned int CAMSVCENTRAL_HOST_IMG3_DOUBLE_REQ_CCU : 1;
		unsigned int CAMSVCENTRAL_HOST_INT_FPGA_ERR_CCU : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_STG_RST 0x180
union CAMSVCENTRAL_HOST_STG_RST {
	struct {
		unsigned int CAMSVCENTRAL_HOST_STG_SOFT_RST_TRIG : 1;
		unsigned int CAMSVCENTRAL_HOST_STG_SOFT_RST_STAT : 1;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_OBT_RST 0x184
union CAMSVCENTRAL_HOST_OBT_RST {
	struct {
		unsigned int rsv_0 : 8;
		unsigned int CAMSVCENTRAL_HOST_GLITCH_PROT_EN : 1;
		unsigned int rsv_9 : 23;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_SDL_GROUP0 0x190
union CAMSVCENTRAL_HOST_SDL_GROUP0 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_SDL_GROUP0 : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_SDL_GROUP1 0x194
union CAMSVCENTRAL_HOST_SDL_GROUP1 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_SDL_GROUP1 : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_SDL_GROUP2 0x198
union CAMSVCENTRAL_HOST_SDL_GROUP2 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_SDL_GROUP2 : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_SDL_GROUP3 0x19C
union CAMSVCENTRAL_HOST_SDL_GROUP3 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_SDL_GROUP3 : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_SDL_LAST_TAG_G0 0x1A0
union CAMSVCENTRAL_HOST_SDL_LAST_TAG_G0 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_SDL_LAST_TAG_G0 : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_SDL_LAST_TAG_G1 0x1A4
union CAMSVCENTRAL_HOST_SDL_LAST_TAG_G1 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_SDL_LAST_TAG_G1 : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_SDL_LAST_TAG_G2 0x1A8
union CAMSVCENTRAL_HOST_SDL_LAST_TAG_G2 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_SDL_LAST_TAG_G2 : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_SDL_LAST_TAG_G3 0x1AC
union CAMSVCENTRAL_HOST_SDL_LAST_TAG_G3 {
	struct {
		unsigned int CAMSVCENTRAL_HOST_SDL_LAST_TAG_G3 : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_SAT_INI 0x1B0
union CAMSVCENTRAL_HOST_SAT_INI {
	struct {
		unsigned int rsv_0 : 10;
		unsigned int CAMSVCENTRAL_HOST_SAT_INI_GLUE_CTL : 1;
		unsigned int rsv_11 : 21;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_CID_CHK_PDA_DCIF 0x1B4
union CAMSVCENTRAL_HOST_CID_CHK_PDA_DCIF {
	struct {
		unsigned int CAMSVCENTRAL_HOST_PDA0_DCIF_CID_CHK_EN : 1;
		unsigned int rsv_1 : 3;
		unsigned int CAMSVCENTRAL_HOST_PDA0_DCIF_VIO_CID : 5;
		unsigned int rsv_9 : 1;
		unsigned int CAMSVCENTRAL_HOST_PDA1_DCIF_CID_CHK_EN : 1;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_HOST_PDA1_DCIF_VIO_CID : 5;
		unsigned int rsv_17 : 15;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_HOST_SHARE_SRAM_INFO 0x1B8
union CAMSVCENTRAL_HOST_SHARE_SRAM_INFO {
	struct {
		unsigned int CAMSVCENTRAL_HOST_IMG1_OCCUPY_SNUM : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_HOST_IMG2_OCCUPY_SNUM : 5;
		unsigned int rsv_13 : 3;
		unsigned int CAMSVCENTRAL_HOST_IMG3_OCCUPY_SNUM : 5;
		unsigned int rsv_21 : 11;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON1_IMG_1 0x500
union CAMSVDMA_HOST_CON1_IMG_1 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_PRE_PRI_THRL_IMG_1 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_PRE_PRI_THRH_IMG_1 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON2_IMG_1 0x504
union CAMSVDMA_HOST_CON2_IMG_1 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_PRI_THRL_IMG_1 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_PRI_THRH_IMG_1 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON3_IMG_1 0x508
union CAMSVDMA_HOST_CON3_IMG_1 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_URGENT_THRL_IMG_1 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_URGENT_THRH_IMG_1 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON4_IMG_1 0x50C
union CAMSVDMA_HOST_CON4_IMG_1 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_DVFS_THRL_IMG_1 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_DVFS_THRH_IMG_1 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON1_LEN_1 0x510
union CAMSVDMA_HOST_CON1_LEN_1 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_PRE_PRI_THRL_LEN_1 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_PRE_PRI_THRH_LEN_1 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON2_LEN_1 0x514
union CAMSVDMA_HOST_CON2_LEN_1 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_PRI_THRL_LEN_1 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_PRI_THRH_LEN_1 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON3_LEN_1 0x518
union CAMSVDMA_HOST_CON3_LEN_1 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_URGENT_THRL_LEN_1 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_URGENT_THRH_LEN_1 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON4_LEN_1 0x51C
union CAMSVDMA_HOST_CON4_LEN_1 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_DVFS_THRL_LEN_1 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_DVFS_THRH_LEN_1 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_SW_RST_CTL 0x520
union CAMSVDMA_HOST_SW_RST_CTL {
	struct {
		unsigned int CAMSVDMA_HOST_DMA_SOFT_RST_TRIG : 1;
		unsigned int CAMSVDMA_HOST_DMA_SOFT_RST_STAT : 1;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CTL 0x524
union CAMSVDMA_HOST_CTL {
	struct {
		unsigned int CAMSVDMA_HOST_PSUEDO_MODE_EN : 1;
		unsigned int CAMSVDMA_HOST_DMA_INT_WCLR_EN : 1;
		unsigned int CAMSVDMA_HOST_CCU_DMA_INT_WCLR_EN : 1;
		unsigned int CAMSVDMA_HOST_SMI_ID_DISABLE : 1;
		unsigned int CAMSVDMA_HOST_FPGA_DV_EN : 1;
		unsigned int CAMSVDMA_HOST_EOT_FORCE_ULTRA : 1;
		unsigned int CAMSVDMA_HOST_DSPCH_PRI_EN : 3;
		unsigned int CAMSVDMA_HOST_SNGL_ROUND_ROBIN : 1;
		unsigned int rsv_10 : 6;
		unsigned int CAMSVDMA_HOST_RSV1 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_RSV2 0x528
union CAMSVDMA_HOST_RSV2 {
	struct {
		unsigned int CAMSVDMA_HOST_RSV2 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_SLC_CTRL 0x52C
union CAMSVDMA_HOST_SLC_CTRL {
	struct {
		unsigned int CAMSVDMA_HOST_AXSLC_CMD1 : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMA_HOST_AXSLC_CMD2 : 5;
		unsigned int rsv_13 : 3;
		unsigned int CAMSVDMA_HOST_SLC_BID : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVDMA_HOST_SLC_GID : 7;
		unsigned int rsv_31 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_QOS_EN_IMG_1 0x530
union CAMSVDMA_HOST_QOS_EN_IMG_1 {
	struct {
		unsigned int CAMSVDMA_HOST_LAST_PRE_ULTRA_EN_IMG_1 : 1;
		unsigned int CAMSVDMA_HOST_LAST_ULTRA_EN_IMG_1 : 1;
		unsigned int CAMSVDMA_HOST_FIFO_URGENT_EN_IMG_1 : 1;
		unsigned int CAMSVDMA_HOST_FIFO_DVFS_EN_IMG_1 : 1;
		unsigned int CAMSVDMA_HOST_FIFO_PREFILL_URGENT_EN_IMG_1 : 1;
		unsigned int rsv_5 : 27;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_QOS_EN_LEN_1 0x534
union CAMSVDMA_HOST_QOS_EN_LEN_1 {
	struct {
		unsigned int CAMSVDMA_HOST_LAST_PRE_ULTRA_EN_LEN_1 : 1;
		unsigned int CAMSVDMA_HOST_LAST_ULTRA_EN_LEN_1 : 1;
		unsigned int CAMSVDMA_HOST_FIFO_URGENT_EN_LEN_1 : 1;
		unsigned int CAMSVDMA_HOST_FIFO_DVFS_EN_LEN_1 : 1;
		unsigned int CAMSVDMA_HOST_FIFO_PREFILL_URGENT_EN_LEN_1 : 1;
		unsigned int rsv_5 : 27;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_DMA_INT_FIFO_EN 0x548
union CAMSVDMA_HOST_DMA_INT_FIFO_EN {
	struct {
		unsigned int CAMSVDMA_HOST_DMA_INT_FIFO_EN_CORE1_1 : 1;
		unsigned int CAMSVDMA_HOST_DMA_INT_FIFO_EN_CORE1_2 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVDMA_HOST_DMA_INT_FIFO_EN_CORE2_1 : 1;
		unsigned int CAMSVDMA_HOST_DMA_INT_FIFO_EN_CORE2_2 : 1;
		unsigned int rsv_6 : 2;
		unsigned int CAMSVDMA_HOST_DMA_INT_FIFO_EN_CORE3_1 : 1;
		unsigned int CAMSVDMA_HOST_DMA_INT_FIFO_EN_CORE3_2 : 1;
		unsigned int rsv_10 : 22;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_DMA_INT_FIFO_STAT 0x54C
union CAMSVDMA_HOST_DMA_INT_FIFO_STAT {
	struct {
		unsigned int CAMSVDMA_HOST_DMA_INT_FIFO_STATUS_CORE1_1 : 1;
		unsigned int CAMSVDMA_HOST_DMA_INT_FIFO_STATUS_CORE1_2 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVDMA_HOST_DMA_INT_FIFO_STATUS_CORE2_1 : 1;
		unsigned int CAMSVDMA_HOST_DMA_INT_FIFO_STATUS_CORE2_2 : 1;
		unsigned int rsv_6 : 2;
		unsigned int CAMSVDMA_HOST_DMA_INT_FIFO_STATUS_CORE3_1 : 1;
		unsigned int CAMSVDMA_HOST_DMA_INT_FIFO_STATUS_CORE3_2 : 1;
		unsigned int rsv_10 : 22;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CCU_DMA_INT_FIFO_EN 0x568
union CAMSVDMA_HOST_CCU_DMA_INT_FIFO_EN {
	struct {
		unsigned int CAMSVDMA_HOST_CCU_DMA_INT_FIFO_EN_CORE1_1 : 1;
		unsigned int CAMSVDMA_HOST_CCU_DMA_INT_FIFO_EN_CORE1_2 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVDMA_HOST_CCU_DMA_INT_FIFO_EN_CORE2_1 : 1;
		unsigned int CAMSVDMA_HOST_CCU_DMA_INT_FIFO_EN_CORE2_2 : 1;
		unsigned int rsv_6 : 2;
		unsigned int CAMSVDMA_HOST_CCU_DMA_INT_FIFO_EN_CORE3_1 : 1;
		unsigned int CAMSVDMA_HOST_CCU_DMA_INT_FIFO_EN_CORE3_2 : 1;
		unsigned int rsv_10 : 22;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CCU_DMA_INT_FIFO_STAT 0x56C
union CAMSVDMA_HOST_CCU_DMA_INT_FIFO_STAT {
	struct {
		unsigned int CAMSVDMA_HOST_CCU_DMA_INT_FIFO_STATUS_CORE1_1 : 1;
		unsigned int CAMSVDMA_HOST_CCU_DMA_INT_FIFO_STATUS_CORE1_2 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVDMA_HOST_CCU_DMA_INT_FIFO_STATUS_CORE2_1 : 1;
		unsigned int CAMSVDMA_HOST_CCU_DMA_INT_FIFO_STATUS_CORE2_2 : 1;
		unsigned int rsv_6 : 2;
		unsigned int CAMSVDMA_HOST_CCU_DMA_INT_FIFO_STATUS_CORE3_1 : 1;
		unsigned int CAMSVDMA_HOST_CCU_DMA_INT_FIFO_STATUS_CORE3_2 : 1;
		unsigned int rsv_10 : 22;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_DMA_INT_TRIG_FIFO 0x588
union CAMSVDMA_HOST_DMA_INT_TRIG_FIFO {
	struct {
		unsigned int CAMSVDMA_HOST_DMA_INT_TRIG_FIFO_CORE1_1 : 1;
		unsigned int CAMSVDMA_HOST_DMA_INT_TRIG_FIFO_CORE1_2 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVDMA_HOST_DMA_INT_TRIG_FIFO_CORE2_1 : 1;
		unsigned int CAMSVDMA_HOST_DMA_INT_TRIG_FIFO_CORE2_2 : 1;
		unsigned int rsv_6 : 2;
		unsigned int CAMSVDMA_HOST_DMA_INT_TRIG_FIFO_CORE3_1 : 1;
		unsigned int CAMSVDMA_HOST_DMA_INT_TRIG_FIFO_CORE3_2 : 1;
		unsigned int rsv_10 : 22;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_DBG_SEL 0x590
union CAMSVDMA_HOST_DBG_SEL {
	struct {
		unsigned int CAMSVDMA_HOST_DMA_TOP_SEL : 8;
		unsigned int CAMSVDMA_HOST_SUB_MODULE_SEL : 8;
		unsigned int CAMSVDMA_HOST_CRC_EN : 1;
		unsigned int rsv_17 : 15;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_DBG_PORT 0x594
union CAMSVDMA_HOST_DBG_PORT {
	struct {
		unsigned int CAMSVDMA_HOST_DMA_DBG_PORT : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_DBG_PORT1 0x598
union CAMSVDMA_HOST_DBG_PORT1 {
	struct {
		unsigned int CAMSVDMA_HOST_DMA_DBG_PORT1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_DBG_PORT2 0x59C
union CAMSVDMA_HOST_DBG_PORT2 {
	struct {
		unsigned int CAMSVDMA_HOST_DMA_DBG_PORT2 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_DBG_PORT3 0x5A0
union CAMSVDMA_HOST_DBG_PORT3 {
	struct {
		unsigned int CAMSVDMA_HOST_DMA_DBG_PORT3 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_DBG_PORT4 0x5A4
union CAMSVDMA_HOST_DBG_PORT4 {
	struct {
		unsigned int CAMSVDMA_HOST_DMA_DBG_PORT4 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_DBG_PORT5 0x5A8
union CAMSVDMA_HOST_DBG_PORT5 {
	struct {
		unsigned int CAMSVDMA_HOST_DMA_DBG_PORT5 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_DBG_PORT6 0x5AC
union CAMSVDMA_HOST_DBG_PORT6 {
	struct {
		unsigned int CAMSVDMA_HOST_DMA_DBG_PORT6 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_DBG_PORT7 0x5B0
union CAMSVDMA_HOST_DBG_PORT7 {
	struct {
		unsigned int CAMSVDMA_HOST_DMA_DBG_PORT7 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_DBG_PORT8 0x5B4
union CAMSVDMA_HOST_DBG_PORT8 {
	struct {
		unsigned int CAMSVDMA_HOST_DMA_DBG_PORT8 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_DBG_CLR 0x5C0
union CAMSVDMA_HOST_DBG_CLR {
	struct {
		unsigned int CAMSVDMA_HOST_DMA_DBG_CLR : 1;
		unsigned int CAMSVDMA_HOST_DMA_FIFO_MAX_DBG_CLR : 1;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_FIFO_INT_CORE1_THD 0x5C4
union CAMSVDMA_HOST_FIFO_INT_CORE1_THD {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_INT_CORE1_THD1 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_INT_CORE1_THD2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_FIFO_INT_CORE2_THD 0x5C8
union CAMSVDMA_HOST_FIFO_INT_CORE2_THD {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_INT_CORE2_THD1 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_INT_CORE2_THD2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_FIFO_INT_CORE3_THD 0x5CC
union CAMSVDMA_HOST_FIFO_INT_CORE3_THD {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_INT_CORE3_THD1 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_INT_CORE3_THD2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_FPGA_DV_START_ADDR_1 0x5D0
union CAMSVDMA_HOST_FPGA_DV_START_ADDR_1 {
	struct {
		unsigned int CAMSVDMA_HOST_FPGA_DV_START_ADDR_1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_FPGA_DV_END_ADDR_1 0x5D4
union CAMSVDMA_HOST_FPGA_DV_END_ADDR_1 {
	struct {
		unsigned int CAMSVDMA_HOST_FPGA_DV_END_ADDR_1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_FPGA_DV_START_ADDR_2 0x5D8
union CAMSVDMA_HOST_FPGA_DV_START_ADDR_2 {
	struct {
		unsigned int CAMSVDMA_HOST_FPGA_DV_START_ADDR_2 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_FPGA_DV_END_ADDR_2 0x5DC
union CAMSVDMA_HOST_FPGA_DV_END_ADDR_2 {
	struct {
		unsigned int CAMSVDMA_HOST_FPGA_DV_END_ADDR_2 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON1_IMG_2 0x5E0
union CAMSVDMA_HOST_CON1_IMG_2 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_PRE_PRI_THRL_IMG_2 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_PRE_PRI_THRH_IMG_2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON2_IMG_2 0x5E4
union CAMSVDMA_HOST_CON2_IMG_2 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_PRI_THRL_IMG_2 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_PRI_THRH_IMG_2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON3_IMG_2 0x5E8
union CAMSVDMA_HOST_CON3_IMG_2 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_URGENT_THRL_IMG_2 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_URGENT_THRH_IMG_2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON4_IMG_2 0x5EC
union CAMSVDMA_HOST_CON4_IMG_2 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_DVFS_THRL_IMG_2 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_DVFS_THRH_IMG_2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON1_LEN_2 0x5F0
union CAMSVDMA_HOST_CON1_LEN_2 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_PRE_PRI_THRL_LEN_2 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_PRE_PRI_THRH_LEN_2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON2_LEN_2 0x5F4
union CAMSVDMA_HOST_CON2_LEN_2 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_PRI_THRL_LEN_2 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_PRI_THRH_LEN_2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON3_LEN_2 0x5F8
union CAMSVDMA_HOST_CON3_LEN_2 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_URGENT_THRL_LEN_2 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_URGENT_THRH_LEN_2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON4_LEN_2 0x5FC
union CAMSVDMA_HOST_CON4_LEN_2 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_DVFS_THRL_LEN_2 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_DVFS_THRH_LEN_2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_QOS_EN_IMG_2 0x600
union CAMSVDMA_HOST_QOS_EN_IMG_2 {
	struct {
		unsigned int CAMSVDMA_HOST_LAST_PRE_ULTRA_EN_IMG_2 : 1;
		unsigned int CAMSVDMA_HOST_LAST_ULTRA_EN_IMG_2 : 1;
		unsigned int CAMSVDMA_HOST_FIFO_URGENT_EN_IMG_2 : 1;
		unsigned int CAMSVDMA_HOST_FIFO_DVFS_EN_IMG_2 : 1;
		unsigned int CAMSVDMA_HOST_FIFO_PREFILL_URGENT_EN_IMG_2 : 1;
		unsigned int rsv_5 : 27;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_QOS_EN_LEN_2 0x604
union CAMSVDMA_HOST_QOS_EN_LEN_2 {
	struct {
		unsigned int CAMSVDMA_HOST_LAST_PRE_ULTRA_EN_LEN_2 : 1;
		unsigned int CAMSVDMA_HOST_LAST_ULTRA_EN_LEN_2 : 1;
		unsigned int CAMSVDMA_HOST_FIFO_URGENT_EN_LEN_2 : 1;
		unsigned int CAMSVDMA_HOST_FIFO_DVFS_EN_LEN_2 : 1;
		unsigned int CAMSVDMA_HOST_FIFO_PREFILL_URGENT_EN_LEN_2 : 1;
		unsigned int rsv_5 : 27;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON1_IMG_3 0x620
union CAMSVDMA_HOST_CON1_IMG_3 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_PRE_PRI_THRL_IMG_3 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_PRE_PRI_THRH_IMG_3 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON2_IMG_3 0x624
union CAMSVDMA_HOST_CON2_IMG_3 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_PRI_THRL_IMG_3 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_PRI_THRH_IMG_3 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON3_IMG_3 0x628
union CAMSVDMA_HOST_CON3_IMG_3 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_URGENT_THRL_IMG_3 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_URGENT_THRH_IMG_3 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON4_IMG_3 0x62C
union CAMSVDMA_HOST_CON4_IMG_3 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_DVFS_THRL_IMG_3 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_DVFS_THRH_IMG_3 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON1_LEN_3 0x630
union CAMSVDMA_HOST_CON1_LEN_3 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_PRE_PRI_THRL_LEN_3 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_PRE_PRI_THRH_LEN_3 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON2_LEN_3 0x634
union CAMSVDMA_HOST_CON2_LEN_3 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_PRI_THRL_LEN_3 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_PRI_THRH_LEN_3 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON3_LEN_3 0x638
union CAMSVDMA_HOST_CON3_LEN_3 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_URGENT_THRL_LEN_3 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_URGENT_THRH_LEN_3 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON4_LEN_3 0x63C
union CAMSVDMA_HOST_CON4_LEN_3 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_DVFS_THRL_LEN_3 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_DVFS_THRH_LEN_3 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_QOS_EN_IMG_3 0x640
union CAMSVDMA_HOST_QOS_EN_IMG_3 {
	struct {
		unsigned int CAMSVDMA_HOST_LAST_PRE_ULTRA_EN_IMG_3 : 1;
		unsigned int CAMSVDMA_HOST_LAST_ULTRA_EN_IMG_3 : 1;
		unsigned int CAMSVDMA_HOST_FIFO_URGENT_EN_IMG_3 : 1;
		unsigned int CAMSVDMA_HOST_FIFO_DVFS_EN_IMG_3 : 1;
		unsigned int CAMSVDMA_HOST_FIFO_PREFILL_URGENT_EN_IMG_3 : 1;
		unsigned int rsv_5 : 27;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_QOS_EN_LEN_3 0x644
union CAMSVDMA_HOST_QOS_EN_LEN_3 {
	struct {
		unsigned int CAMSVDMA_HOST_LAST_PRE_ULTRA_EN_LEN_3 : 1;
		unsigned int CAMSVDMA_HOST_LAST_ULTRA_EN_LEN_3 : 1;
		unsigned int CAMSVDMA_HOST_FIFO_URGENT_EN_LEN_3 : 1;
		unsigned int CAMSVDMA_HOST_FIFO_DVFS_EN_LEN_3 : 1;
		unsigned int CAMSVDMA_HOST_FIFO_PREFILL_URGENT_EN_LEN_3 : 1;
		unsigned int rsv_5 : 27;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_WLA_IMG 0x6A0
union CAMSVDMA_HOST_WLA_IMG {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_WLA_THRL_IMG : 16;
		unsigned int CAMSVDMA_HOST_FIFO_WLA_THRH_IMG : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_WLA_LEN 0x6B0
union CAMSVDMA_HOST_WLA_LEN {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_WLA_THRL_LEN : 16;
		unsigned int CAMSVDMA_HOST_FIFO_WLA_THRH_LEN : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_WLA_OFST_IMG 0x6C0
union CAMSVDMA_HOST_WLA_OFST_IMG {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_WLA_OFST_IMG : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_WLA_OFST_LEN 0x6D0
union CAMSVDMA_HOST_WLA_OFST_LEN {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_WLA_OFST_LEN : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CORE_ISO 0x6E0
union CAMSVDMA_HOST_CORE_ISO {
	struct {
		unsigned int CAMSVDMA_HOST_CORE_ISO : 3;
		unsigned int rsv_3 : 29;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_ROUND_ROBIN_INIT 0x6E4
union CAMSVDMA_HOST_ROUND_ROBIN_INIT {
	struct {
		unsigned int CAMSVDMA_HOST_ROUND_ROBIN_INIT_1 : 2;
		unsigned int CAMSVDMA_HOST_ROUND_ROBIN_INIT_2 : 2;
		unsigned int CAMSVDMA_HOST_ROUND_ROBIN_INIT_3 : 2;
		unsigned int CAMSVDMA_HOST_ROUND_ROBIN_INIT_4 : 2;
		unsigned int CAMSVDMA_HOST_ROUND_ROBIN_INIT_5 : 2;
		unsigned int CAMSVDMA_HOST_ROUND_ROBIN_INIT_6 : 2;
		unsigned int CAMSVDMA_HOST_ROUND_ROBIN_INIT_7 : 2;
		unsigned int CAMSVDMA_HOST_ROUND_ROBIN_INIT_8 : 2;
		unsigned int CAMSVDMA_HOST_ROUND_ROBIN_INIT_9 : 2;
		unsigned int CAMSVDMA_HOST_ROUND_ROBIN_INIT_10 : 2;
		unsigned int CAMSVDMA_HOST_ROUND_ROBIN_INIT_11 : 2;
		unsigned int CAMSVDMA_HOST_ROUND_ROBIN_INIT_12 : 2;
		unsigned int CAMSVDMA_HOST_ROUND_ROBIN_INIT_13 : 2;
		unsigned int CAMSVDMA_HOST_ROUND_ROBIN_INIT_14 : 2;
		unsigned int CAMSVDMA_HOST_ROUND_ROBIN_INIT_15 : 2;
		unsigned int CAMSVDMA_HOST_ROUND_ROBIN_INIT_16 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_SRAM_SIZE_SW_MODE_1 0x6E8
union CAMSVDMA_HOST_SRAM_SIZE_SW_MODE_1 {
	struct {
		unsigned int CAMSVDMA_HOST_SRAM_SIZE_SW_MODE_EN : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVDMA_HOST_SRAM_SIZE_SW_MODE_1 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_SRAM_SIZE_SW_MODE_2 0x6EC
union CAMSVDMA_HOST_SRAM_SIZE_SW_MODE_2 {
	struct {
		unsigned int CAMSVDMA_HOST_SRAM_SIZE_SW_MODE_2 : 16;
		unsigned int CAMSVDMA_HOST_SRAM_SIZE_SW_MODE_3 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_EVS_FH_BUF_SIZE 0x6F0
union CAMSVDMA_HOST_EVS_FH_BUF_SIZE {
	struct {
		unsigned int CAMSVDMA_HOST_EVS_FH_BUF_SIZE : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON5_IMG_1 0x700
union CAMSVDMA_HOST_CON5_IMG_1 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_PREFILL_URGENT_THRL_IMG_1 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_PREFILL_URGENT_THRH_IMG_1 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON5_IMG_2 0x704
union CAMSVDMA_HOST_CON5_IMG_2 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_PREFILL_URGENT_THRL_IMG_2 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_PREFILL_URGENT_THRH_IMG_2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON5_IMG_3 0x708
union CAMSVDMA_HOST_CON5_IMG_3 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_PREFILL_URGENT_THRL_IMG_3 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_PREFILL_URGENT_THRH_IMG_3 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON5_LEN_1 0x710
union CAMSVDMA_HOST_CON5_LEN_1 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_PREFILL_URGENT_THRL_LEN_1 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_PREFILL_URGENT_THRH_LEN_1 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON5_LEN_2 0x714
union CAMSVDMA_HOST_CON5_LEN_2 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_PREFILL_URGENT_THRL_LEN_2 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_PREFILL_URGENT_THRH_LEN_2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_HOST_CON5_LEN_3 0x718
union CAMSVDMA_HOST_CON5_LEN_3 {
	struct {
		unsigned int CAMSVDMA_HOST_FIFO_PREFILL_URGENT_THRL_LEN_3 : 16;
		unsigned int CAMSVDMA_HOST_FIFO_PREFILL_URGENT_THRH_LEN_3 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSCQ_HOST_DEBUG 0x900
union CAMSVSCQ_HOST_DEBUG {
	struct {
		unsigned int CAMSVSCQ_HOST_DEBUG_DATA : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSCQ_HOST_DEBUG_SET 0x904
union CAMSVSCQ_HOST_DEBUG_SET {
	struct {
		unsigned int CAMSVSCQ_HOST_DEBUG_TOP_SEL : 8;
		unsigned int CAMSVSCQ_HOST_DEBUG_MOD_SEL : 8;
		unsigned int CAMSVSCQ_HOST_DEBUG_SEL : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSCQ_HOST_DCM_DIS 0x908
union CAMSVSCQ_HOST_DCM_DIS {
	struct {
		unsigned int CAMSVSCQ_HOST_CQI_0_DCM_DIS : 1;
		unsigned int CAMSVSCQ_HOST_CQI_1_DCM_DIS : 1;
		unsigned int CAMSVSCQ_HOST_CQ_DMATOP_DCM_DIS : 1;
		unsigned int rsv_3 : 13;
		unsigned int CAMSVSCQ_HOST_SCQ_APB_CLK_GATE_BYPASS : 1;
		unsigned int rsv_17 : 15;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSCQ_HOST_DCM_STATUS 0x90C
union CAMSVSCQ_HOST_DCM_STATUS {
	struct {
		unsigned int CAMSVSCQ_HOST_CQI_0_DCM_ST : 1;
		unsigned int CAMSVSCQ_HOST_CQI_1_DCM_ST : 1;
		unsigned int CAMSVSCQ_HOST_CQ_DMATOP_DCM_ST : 1;
		unsigned int rsv_3 : 29;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSCQ_HOST_SW_CTL 0x910
union CAMSVSCQ_HOST_SW_CTL {
	struct {
		unsigned int CAMSVSCQ_HOST_SW_RST_TRIG : 1;
		unsigned int CAMSVSCQ_HOST_SW_RST_ST : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVSCQ_HOST_CAMSVCQTOP_SW_RESET : 1;
		unsigned int rsv_5 : 27;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSCQ_HOST_INT_TRIG_0 0x914
union CAMSVSCQ_HOST_INT_TRIG_0 {
	struct {
		unsigned int CAMSVSCQ_HOST_THR1_SCQ_SUB_THR_DONE_TRIG : 1;
		unsigned int CAMSVSCQ_HOST_THR2_SCQ_SUB_THR_DONE_TRIG : 1;
		unsigned int CAMSVSCQ_HOST_THR3_SCQ_SUB_THR_DONE_TRIG : 1;
		unsigned int CAMSVSCQ_HOST_THR4_SCQ_SUB_THR_DONE_TRIG : 1;
		unsigned int rsv_4 : 1;
		unsigned int CAMSVSCQ_HOST_DMA_ERR_INT_TRIG : 1;
		unsigned int CAMSVSCQ_HOST_CQI_E1_DONE_INT_TRIG : 1;
		unsigned int CAMSVSCQ_HOST_CQI_E2_DONE_INT_TRIG : 1;
		unsigned int rsv_8 : 1;
		unsigned int CAMSVSCQ_HOST_CQI_E1_OTF_UNDERFLOW_INT_TRIG : 1;
		unsigned int CAMSVSCQ_HOST_CQI_E2_OTF_UNDERFLOW_INT_TRIG : 1;
		unsigned int rsv_11 : 20;
		unsigned int CAMSVSCQ_HOST_CAM_VERIF_EN : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSCQ_HOST_SPARE0 0x918
union CAMSVSCQ_HOST_SPARE0 {
	struct {
		unsigned int CAMSVSCQ_HOST_SPARE0_REG : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSCQ_HOST_SPARE1 0x91C
union CAMSVSCQ_HOST_SPARE1 {
	struct {
		unsigned int CAMSVSCQ_HOST_SPARE1_REG : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSCQ_HOST_SCQ_THR_START_ST 0x920
union CAMSVSCQ_HOST_SCQ_THR_START_ST {
	struct {
		unsigned int CAMSVSCQ_HOST_SCQ_SUB_THR_START_ST : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSCQ_HOST_CQ_APB_SELF_TRIG_CTL 0x924
union CAMSVSCQ_HOST_CQ_APB_SELF_TRIG_CTL {
	struct {
		unsigned int CAMSVSCQ_HOST_CQ_APB_SELF_TRIG_EN : 1;
		unsigned int rsv_1 : 3;
		unsigned int CAMSVSCQ_HOST_CQ_APB_SELF_TRIG : 1;
		unsigned int rsv_5 : 27;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSCQ_HOST_CQ_APB_SELF_TRIG_ADDR 0x928
union CAMSVSCQ_HOST_CQ_APB_SELF_TRIG_ADDR {
	struct {
		unsigned int CAMSVSCQ_HOST_CQ_APB_SELF_TRIG_ADDR : 24;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSCQ_HOST_CQ_APB_SELF_TRIG_DATA 0x92C
union CAMSVSCQ_HOST_CQ_APB_SELF_TRIG_DATA {
	struct {
		unsigned int CAMSVSCQ_HOST_CQ_APB_SELF_TRIG_DATA : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSCQ_HOST_CQ_SUB_EN 0x940
union CAMSVSCQ_HOST_CQ_SUB_EN {
	struct {
		unsigned int CAMSVSCQ_HOST_CQ_SUB_APB_2T : 1;
		unsigned int CAMSVSCQ_HOST_CQ_SUB_DROP_FRAME_EN : 1;
		unsigned int CAMSVSCQ_HOST_CQ_SUB_SOF_SEL : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVSCQ_HOST_CQ_SUB_DB_EN : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVSCQ_HOST_CQ_SUB_DB_LOAD_MODE : 1;
		unsigned int rsv_9 : 19;
		unsigned int CAMSVSCQ_HOST_CQ_SUB_DBG_SEL : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSCQ_HOST_SCQ_SUB_TRIG_TIME 0x944
union CAMSVSCQ_HOST_SCQ_SUB_TRIG_TIME {
	struct {
		unsigned int CAMSVSCQ_HOST_SCQ_SUB_TRIG_TIME : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSCQ_HOST_CQ_SUB_THR0_CTL 0x948
union CAMSVSCQ_HOST_CQ_SUB_THR0_CTL {
	struct {
		unsigned int CAMSVSCQ_HOST_CQ_SUB_THR0_EN : 1;
		unsigned int rsv_1 : 3;
		unsigned int CAMSVSCQ_HOST_CQ_SUB_THR0_MODE : 2;
		unsigned int rsv_6 : 2;
		unsigned int CAMSVSCQ_HOST_CQ_SUB_THR0_DONE_SEL : 1;
		unsigned int rsv_9 : 23;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSCQ_HOST_SCQ_SUB_MISC 0x94C
union CAMSVSCQ_HOST_SCQ_SUB_MISC {
	struct {
		unsigned int CAMSVSCQ_HOST_SCQ_SUB_LOCK_DONE : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_SPECIAL_FUN_EN 0xB00
union CAMSVCQDMATOP_SPECIAL_FUN_EN {
	struct {
		unsigned int rsv_0 : 20;
		unsigned int CAMSVCQDMATOP_CONTINUOUS_COM_CON : 2;
		unsigned int rsv_22 : 1;
		unsigned int CAMSVCQDMATOP_CONTINUOUS_COM_EN : 1;
		unsigned int rsv_24 : 1;
		unsigned int CAMSVCQDMATOP_GCLAST_EN : 1;
		unsigned int CAMSVCQDMATOP_DCM_MODE : 1;
		unsigned int rsv_27 : 3;
		unsigned int CAMSVCQDMATOP_CQ_ULTRA_CAMSVCQI_E2_EN : 1;
		unsigned int CAMSVCQDMATOP_CQ_ULTRA_CAMSVCQI_E1_EN : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_DMA_RSV1 0xB04
union CAMSVCQDMATOP_DMA_RSV1 {
	struct {
		unsigned int CAMSVCQDMATOP_RSV1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_DMA_RSV2 0xB08
union CAMSVCQDMATOP_DMA_RSV2 {
	struct {
		unsigned int CAMSVCQDMATOP_RSV2 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_DMA_RSV3 0xB0C
union CAMSVCQDMATOP_DMA_RSV3 {
	struct {
		unsigned int CAMSVCQDMATOP_RSV3 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_DMA_RSV4 0xB10
union CAMSVCQDMATOP_DMA_RSV4 {
	struct {
		unsigned int CAMSVCQDMATOP_RSV4 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_DMA_RSV5 0xB14
union CAMSVCQDMATOP_DMA_RSV5 {
	struct {
		unsigned int CAMSVCQDMATOP_RSV5 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_DMA_RSV6 0xB18
union CAMSVCQDMATOP_DMA_RSV6 {
	struct {
		unsigned int CAMSVCQDMATOP_RSV6 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_DMA_EXISTED_ECO 0xB1C
union CAMSVCQDMATOP_DMA_EXISTED_ECO {
	struct {
		unsigned int CAMSVCQDMATOP_MASK_REQ_EN : 1;
		unsigned int rsv_1 : 23;
		unsigned int CAMSVCQDMATOP_ECO_ORI_RDMA_INCOMP_UFD_1ST_RDY : 1;
		unsigned int CAMSVCQDMATOP_ECO_ORI_WDMA_INCOMP_DONE_TO_HEADER_CTL : 1;
		unsigned int CAMSVCQDMATOP_ECO_ORI_WDMA_INCOMP_1ST_WCS : 1;
		unsigned int CAMSVCQDMATOP_ECO_ORI_WDMA_INCOMP_RECOVER_MREQ : 1;
		unsigned int CAMSVCQDMATOP_ECO_CQ_UFO_IMGI_OFFSET_QUEUE_EMPTY_FINAL : 1;
		unsigned int CAMSVCQDMATOP_ECO_CQ_LAST_ONE_BURST_REQ : 1;
		unsigned int CAMSVCQDMATOP_ECO_RAWI_MOBILE_DC_LINE_CNT_UNDER_UFO_MODE : 1;
		unsigned int CAMSVCQDMATOP_ECO_CQ_UFO_DEC : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_ISC_GID9_REGISTER_0 0xB20
union CAMSVCQDMATOP_ISC_GID9_REGISTER_0 {
	struct {
		unsigned int CAMSVCQDMATOP_CAMSVCQI_E1_SLC_BID : 2;
		unsigned int CAMSVCQDMATOP_CAMSVCQI_E1_SLC_GID : 7;
		unsigned int CAMSVCQDMATOP_CAMSVCQI_E2_SLC_BID : 2;
		unsigned int CAMSVCQDMATOP_CAMSVCQI_E2_SLC_GID : 7;
		unsigned int rsv_18 : 14;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_DMA_ERR_CLR_MD 0xB60
union CAMSVCQDMATOP_DMA_ERR_CLR_MD {
	struct {
		unsigned int CAMSVCQDMATOP_ERR_CLR_MD : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_DMA_ERR_CTRL 0xB64
union CAMSVCQDMATOP_DMA_ERR_CTRL {
	struct {
		unsigned int CAMSVCQDMATOP_CAMSVCQI_E1_ERR : 1;
		unsigned int CAMSVCQDMATOP_CAMSVCQI_E2_ERR : 1;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_DMA_SOFT_RST_STAT 0xB68
union CAMSVCQDMATOP_DMA_SOFT_RST_STAT {
	struct {
		unsigned int CAMSVCQDMATOP_CAMSVCQI_E1_SOFT_RST_STAT : 1;
		unsigned int CAMSVCQDMATOP_CAMSVCQI_E2_SOFT_RST_STAT : 1;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_DMA_DBG_SEL 0xB70
union CAMSVCQDMATOP_DMA_DBG_SEL {
	struct {
		unsigned int CAMSVCQDMATOP_DMA_TOP_SEL : 8;
		unsigned int CAMSVCQDMATOP_R_W_DMA_TOP_SEL : 8;
		unsigned int CAMSVCQDMATOP_SUB_MODULE_SEL : 8;
		unsigned int CAMSVCQDMATOP_CRC_EN : 1;
		unsigned int CAMSVCQDMATOP_DMA_DBG_EN : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_DMA_DBG_PORT 0xB74
union CAMSVCQDMATOP_DMA_DBG_PORT {
	struct {
		unsigned int CAMSVCQDMATOP_DMA_DBG_PORT : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_SMI_LATENCY_MON_RST 0xB78
union CAMSVCQDMATOP_SMI_LATENCY_MON_RST {
	struct {
		unsigned int CAMSVCQDMATOP_SMI_LATENCY_MON_RST_CAMSVCQI_E1 : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_SMI_LATENCY_MON_EN 0xB7C
union CAMSVCQDMATOP_SMI_LATENCY_MON_EN {
	struct {
		unsigned int CAMSVCQDMATOP_SMI_LATENCY_MON_EN_CAMSVCQI_E1 : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_SMI_PORT_PSUEDO_MODE_EN 0xB80
union CAMSVCQDMATOP_SMI_PORT_PSUEDO_MODE_EN {
	struct {
		unsigned int CAMSVCQDMATOP_SMI_PORT_PSUEDO_MODE_EN_CAMSVCQI_E1 : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_SMI_PORT_PSUEDO_MODE_DLE_DELAY_CNT 0xB84
union CAMSVCQDMATOP_SMI_PORT_PSUEDO_MODE_DLE_DELAY_CNT {
	struct {
		unsigned int CAMSVCQDMATOP_SMI_PORT_PSUEDO_MODE_DLE_DELAY_CNT : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_SMI_PORT_PSUEDO_MODE_RAND_SEED 0xB8C
union CAMSVCQDMATOP_SMI_PORT_PSUEDO_MODE_RAND_SEED {
	struct {
		unsigned int CAMSVCQDMATOP_SMI_PORT_PSUEDO_MODE_RAND_SEED : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQDMATOP_AXSLC_REGISTER_0 0xBA0
union CAMSVCQDMATOP_AXSLC_REGISTER_0 {
	struct {
		unsigned int CAMSVCQDMATOP_CAMSVCQI_E1_AXSLC : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCQDMATOP_CAMSVCQI_E2_AXSLC : 5;
		unsigned int rsv_13 : 19;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E1_ORIRDMA_BASE_ADDR 0xD00
union CAMSVCQI_E1_ORIRDMA_BASE_ADDR {
	struct {
		unsigned int ORIRDMA_BASE_ADDR : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E1_ORIRDMA_BASE_ADDR_MSB 0xD04
union CAMSVCQI_E1_ORIRDMA_BASE_ADDR_MSB {
	struct {
		unsigned int ORIRDMA_BASE_ADDR_MSB : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E1_ORIRDMA_OFST_ADDR 0xD08
union CAMSVCQI_E1_ORIRDMA_OFST_ADDR {
	struct {
		unsigned int ORIRDMA_OFST_ADDR : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E1_ORIRDMA_OFST_ADDR_MSB 0xD0C
union CAMSVCQI_E1_ORIRDMA_OFST_ADDR_MSB {
	struct {
		unsigned int ORIRDMA_OFST_ADDR_MSB : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E1_ORIRDMA_XSIZE 0xD10
union CAMSVCQI_E1_ORIRDMA_XSIZE {
	struct {
		unsigned int ORIRDMA_XSIZE : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E1_ORIRDMA_YSIZE 0xD14
union CAMSVCQI_E1_ORIRDMA_YSIZE {
	struct {
		unsigned int ORIRDMA_YSIZE : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E1_ORIRDMA_STRIDE 0xD18
union CAMSVCQI_E1_ORIRDMA_STRIDE {
	struct {
		unsigned int ORIRDMA_STRIDE : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E1_ORIRDMA_BASIC 0xD1C
union CAMSVCQI_E1_ORIRDMA_BASIC {
	struct {
		unsigned int ORIRDMA_BUS_SIZE : 4;
		unsigned int rsv_4 : 4;
		unsigned int ORIRDMA_FORMAT : 6;
		unsigned int rsv_14 : 9;
		unsigned int ORIRDMA_EVEN_ODD_EN : 1;
		unsigned int ORIRDMA_SWAP : 2;
		unsigned int rsv_26 : 2;
		unsigned int ORIRDMA_BUS_SIZE_EN : 1;
		unsigned int ORIRDMA_FORMAT_EN : 1;
		unsigned int rsv_30 : 1;
		unsigned int ORIRDMA_EVEN_ODD_EN_EN : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E1_ORIRDMA_CON0 0xD20
union CAMSVCQI_E1_ORIRDMA_CON0 {
	struct {
		unsigned int ORIRDMA_FIFO_SIZE : 12;
		unsigned int rsv_12 : 12;
		unsigned int ORIRDMA_MAX_BURST_LEN : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E1_ORIRDMA_CON1 0xD24
union CAMSVCQI_E1_ORIRDMA_CON1 {
	struct {
		unsigned int ORIRDMA_FIFO_PRE_PRI_THRL : 12;
		unsigned int rsv_12 : 4;
		unsigned int ORIRDMA_FIFO_PRE_PRI_THRH : 12;
		unsigned int ORIRDMA_LAST_PRE_ULTRA_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E1_ORIRDMA_CON2 0xD28
union CAMSVCQI_E1_ORIRDMA_CON2 {
	struct {
		unsigned int ORIRDMA_FIFO_PRI_THRL : 12;
		unsigned int rsv_12 : 4;
		unsigned int ORIRDMA_FIFO_PRI_THRH : 12;
		unsigned int ORIRDMA_LAST_ULTRA_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E1_ORIRDMA_CON3 0xD2C
union CAMSVCQI_E1_ORIRDMA_CON3 {
	struct {
		unsigned int ORIRDMA_FIFO_URGENT_THRL : 12;
		unsigned int rsv_12 : 4;
		unsigned int ORIRDMA_FIFO_URGENT_THRH : 12;
		unsigned int rsv_28 : 3;
		unsigned int ORIRDMA_FIFO_URGENT_EN : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E1_ORIRDMA_CON4 0xD30
union CAMSVCQI_E1_ORIRDMA_CON4 {
	struct {
		unsigned int ORIRDMA_FIFO_DVFS_THRL : 12;
		unsigned int rsv_12 : 4;
		unsigned int ORIRDMA_FIFO_DVFS_THRH : 12;
		unsigned int rsv_28 : 3;
		unsigned int ORIRDMA_FIFO_DVFS_EN : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E1_ORIRDMA_CON5 0xD34
union CAMSVCQI_E1_ORIRDMA_CON5 {
	struct {
		unsigned int ORIRDMA_FIFO_PRE_FILL_URGENT_THRL : 12;
		unsigned int rsv_12 : 4;
		unsigned int ORIRDMA_FIFO_PRE_FILL_URGENT_THRH : 12;
		unsigned int rsv_28 : 3;
		unsigned int ORIRDMA_FIFO_PRE_FILL_URGENT_EN : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E1_ORIRDMA_ERR_STAT_EN 0xD38
union CAMSVCQI_E1_ORIRDMA_ERR_STAT_EN {
	struct {
		unsigned int ORIRDMA_TOP_FIFO_OVERFLOW_ERR_EN : 1;
		unsigned int ORIRDMA_TOP_FIFO_UNDERFLOW_ERR_EN : 1;
		unsigned int ORIRDMA_DATAGEN_SOF_ERR_EN : 1;
		unsigned int ORIRDMA_DATAGEN_EOT_ERR_EN : 1;
		unsigned int ORIRDMA_DATAGEN_XSIZE_ERR_EN : 1;
		unsigned int ORIRDMA_AFIFO_FIFO_SIZE_ERR_EN : 1;
		unsigned int ORIRDMA_SMICTL_SOF_ERR_EN : 1;
		unsigned int ORIRDMA_TOP_TS_SOF_ERR_EN : 1;
		unsigned int ORIRDMA_TOP_TS_ID_GRP_ERR_EN : 1;
		unsigned int ORIRDMA_DDREN_SMI_REQ_ERR_EN : 1;
		unsigned int ORIRDMA_DDREN_SMI_RSP_ERR_EN : 1;
		unsigned int rsv_11 : 5;
		unsigned int ORIRDMA_TOP_FIFO_OVERFLOW_N_ERR_EN : 1;
		unsigned int ORIRDMA_TOP_FIFO_UNDERFLOW_N_ERR_EN : 1;
		unsigned int ORIRDMA_DATAGEN_SOF_N_ERR_EN : 1;
		unsigned int ORIRDMA_DATAGEN_EOT_N_ERR_EN : 1;
		unsigned int ORIRDMA_DATAGEN_XSIZE_N_ERR_EN : 1;
		unsigned int ORIRDMA_AFIFO_FIFO_SIZE_N_ERR_EN : 1;
		unsigned int ORIRDMA_SMICTL_SOF_N_ERR_EN : 1;
		unsigned int ORIRDMA_TOP_TS_SOF_N_ERR_EN : 1;
		unsigned int ORIRDMA_TOP_TS_ID_GRP_N_ERR_EN : 1;
		unsigned int ORIRDMA_DDREN_SMI_REQ_N_ERR_EN : 1;
		unsigned int ORIRDMA_DDREN_SMI_RSP_N_ERR_EN : 1;
		unsigned int rsv_27 : 5;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E1_ORIRDMA_ERR_STAT 0xD3C
union CAMSVCQI_E1_ORIRDMA_ERR_STAT {
	struct {
		unsigned int ORIRDMA_TOP_FIFO_OVERFLOW_ERR : 1;
		unsigned int ORIRDMA_TOP_FIFO_UNDERFLOW_ERR : 1;
		unsigned int ORIRDMA_DATAGEN_SOF_ERR : 1;
		unsigned int ORIRDMA_DATAGEN_EOT_ERR : 1;
		unsigned int ORIRDMA_DATAGEN_XSIZE_ERR : 1;
		unsigned int ORIRDMA_AFIFO_FIFO_SIZE_ERR : 1;
		unsigned int ORIRDMA_SMICTL_SOF_ERR : 1;
		unsigned int ORIRDMA_TOP_TS_SOF_ERR : 1;
		unsigned int ORIRDMA_TOP_TS_ID_GRP_ERR : 1;
		unsigned int ORIRDMA_DDREN_SMI_REQ_ERR : 1;
		unsigned int ORIRDMA_DDREN_SMI_RSP_ERR : 1;
		unsigned int rsv_11 : 5;
		unsigned int ORIRDMA_TOP_FIFO_OVERFLOW_N_ERR : 1;
		unsigned int ORIRDMA_TOP_FIFO_UNDERFLOW_N_ERR : 1;
		unsigned int ORIRDMA_DATAGEN_SOF_N_ERR : 1;
		unsigned int ORIRDMA_DATAGEN_EOT_N_ERR : 1;
		unsigned int ORIRDMA_DATAGEN_XSIZE_N_ERR : 1;
		unsigned int ORIRDMA_AFIFO_FIFO_SIZE_N_ERR : 1;
		unsigned int ORIRDMA_SMICTL_SOF_N_ERR : 1;
		unsigned int ORIRDMA_TOP_TS_SOF_N_ERR : 1;
		unsigned int ORIRDMA_TOP_TS_ID_GRP_N_ERR : 1;
		unsigned int ORIRDMA_DDREN_SMI_REQ_N_ERR : 1;
		unsigned int ORIRDMA_DDREN_SMI_RSP_N_ERR : 1;
		unsigned int rsv_27 : 5;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E1_ORIRDMA_SPECIAL_EN 0xD40
union CAMSVCQI_E1_ORIRDMA_SPECIAL_EN {
	struct {
		unsigned int ORIRDMA_UFO_EN : 1;
		unsigned int ORIRDMA_UFD_ADDR_GEN_WAIT_FLAG : 1;
		unsigned int ORIRDMA_UFD_XSIZE_OFFSET_QUEUE_FULL : 1;
		unsigned int ORIRDMA_UFD_XSIZE_QUEUE_FULL : 1;
		unsigned int rsv_4 : 1;
		unsigned int ORIRDMA_N_UFD_ADDR_GEN_WAIT_FLAG : 1;
		unsigned int ORIRDMA_N_UFD_XSIZE_OFFSET_QUEUE_FULL : 1;
		unsigned int ORIRDMA_N_UFD_XSIZE_QUEUE_FULL : 1;
		unsigned int rsv_8 : 1;
		unsigned int ORIRDMA_RING_EN : 1;
		unsigned int rsv_10 : 3;
		unsigned int ORIRDMA_V_FLIP_EN : 1;
		unsigned int ORIRDMA_V_FLIP_X2_EN : 1;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E2_ORIRDMA_BASE_ADDR 0xD70
union CAMSVCQI_E2_ORIRDMA_BASE_ADDR {
	struct {
		unsigned int ORIRDMA_BASE_ADDR : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E2_ORIRDMA_BASE_ADDR_MSB 0xD74
union CAMSVCQI_E2_ORIRDMA_BASE_ADDR_MSB {
	struct {
		unsigned int ORIRDMA_BASE_ADDR_MSB : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E2_ORIRDMA_OFST_ADDR 0xD78
union CAMSVCQI_E2_ORIRDMA_OFST_ADDR {
	struct {
		unsigned int ORIRDMA_OFST_ADDR : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E2_ORIRDMA_OFST_ADDR_MSB 0xD7C
union CAMSVCQI_E2_ORIRDMA_OFST_ADDR_MSB {
	struct {
		unsigned int ORIRDMA_OFST_ADDR_MSB : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E2_ORIRDMA_XSIZE 0xD80
union CAMSVCQI_E2_ORIRDMA_XSIZE {
	struct {
		unsigned int ORIRDMA_XSIZE : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E2_ORIRDMA_YSIZE 0xD84
union CAMSVCQI_E2_ORIRDMA_YSIZE {
	struct {
		unsigned int ORIRDMA_YSIZE : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E2_ORIRDMA_STRIDE 0xD88
union CAMSVCQI_E2_ORIRDMA_STRIDE {
	struct {
		unsigned int ORIRDMA_STRIDE : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E2_ORIRDMA_BASIC 0xD8C
union CAMSVCQI_E2_ORIRDMA_BASIC {
	struct {
		unsigned int ORIRDMA_BUS_SIZE : 4;
		unsigned int rsv_4 : 4;
		unsigned int ORIRDMA_FORMAT : 6;
		unsigned int rsv_14 : 9;
		unsigned int ORIRDMA_EVEN_ODD_EN : 1;
		unsigned int ORIRDMA_SWAP : 2;
		unsigned int rsv_26 : 2;
		unsigned int ORIRDMA_BUS_SIZE_EN : 1;
		unsigned int ORIRDMA_FORMAT_EN : 1;
		unsigned int rsv_30 : 1;
		unsigned int ORIRDMA_EVEN_ODD_EN_EN : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E2_ORIRDMA_CON0 0xD90
union CAMSVCQI_E2_ORIRDMA_CON0 {
	struct {
		unsigned int ORIRDMA_FIFO_SIZE : 12;
		unsigned int rsv_12 : 12;
		unsigned int ORIRDMA_MAX_BURST_LEN : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E2_ORIRDMA_CON1 0xD94
union CAMSVCQI_E2_ORIRDMA_CON1 {
	struct {
		unsigned int ORIRDMA_FIFO_PRE_PRI_THRL : 12;
		unsigned int rsv_12 : 4;
		unsigned int ORIRDMA_FIFO_PRE_PRI_THRH : 12;
		unsigned int ORIRDMA_LAST_PRE_ULTRA_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E2_ORIRDMA_CON2 0xD98
union CAMSVCQI_E2_ORIRDMA_CON2 {
	struct {
		unsigned int ORIRDMA_FIFO_PRI_THRL : 12;
		unsigned int rsv_12 : 4;
		unsigned int ORIRDMA_FIFO_PRI_THRH : 12;
		unsigned int ORIRDMA_LAST_ULTRA_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E2_ORIRDMA_CON3 0xD9C
union CAMSVCQI_E2_ORIRDMA_CON3 {
	struct {
		unsigned int ORIRDMA_FIFO_URGENT_THRL : 12;
		unsigned int rsv_12 : 4;
		unsigned int ORIRDMA_FIFO_URGENT_THRH : 12;
		unsigned int rsv_28 : 3;
		unsigned int ORIRDMA_FIFO_URGENT_EN : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E2_ORIRDMA_CON4 0xDA0
union CAMSVCQI_E2_ORIRDMA_CON4 {
	struct {
		unsigned int ORIRDMA_FIFO_DVFS_THRL : 12;
		unsigned int rsv_12 : 4;
		unsigned int ORIRDMA_FIFO_DVFS_THRH : 12;
		unsigned int rsv_28 : 3;
		unsigned int ORIRDMA_FIFO_DVFS_EN : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E2_ORIRDMA_CON5 0xDA4
union CAMSVCQI_E2_ORIRDMA_CON5 {
	struct {
		unsigned int ORIRDMA_FIFO_PRE_FILL_URGENT_THRL : 12;
		unsigned int rsv_12 : 4;
		unsigned int ORIRDMA_FIFO_PRE_FILL_URGENT_THRH : 12;
		unsigned int rsv_28 : 3;
		unsigned int ORIRDMA_FIFO_PRE_FILL_URGENT_EN : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E2_ORIRDMA_ERR_STAT_EN 0xDA8
union CAMSVCQI_E2_ORIRDMA_ERR_STAT_EN {
	struct {
		unsigned int ORIRDMA_TOP_FIFO_OVERFLOW_ERR_EN : 1;
		unsigned int ORIRDMA_TOP_FIFO_UNDERFLOW_ERR_EN : 1;
		unsigned int ORIRDMA_DATAGEN_SOF_ERR_EN : 1;
		unsigned int ORIRDMA_DATAGEN_EOT_ERR_EN : 1;
		unsigned int ORIRDMA_DATAGEN_XSIZE_ERR_EN : 1;
		unsigned int ORIRDMA_AFIFO_FIFO_SIZE_ERR_EN : 1;
		unsigned int ORIRDMA_SMICTL_SOF_ERR_EN : 1;
		unsigned int ORIRDMA_TOP_TS_SOF_ERR_EN : 1;
		unsigned int ORIRDMA_TOP_TS_ID_GRP_ERR_EN : 1;
		unsigned int ORIRDMA_DDREN_SMI_REQ_ERR_EN : 1;
		unsigned int ORIRDMA_DDREN_SMI_RSP_ERR_EN : 1;
		unsigned int rsv_11 : 5;
		unsigned int ORIRDMA_TOP_FIFO_OVERFLOW_N_ERR_EN : 1;
		unsigned int ORIRDMA_TOP_FIFO_UNDERFLOW_N_ERR_EN : 1;
		unsigned int ORIRDMA_DATAGEN_SOF_N_ERR_EN : 1;
		unsigned int ORIRDMA_DATAGEN_EOT_N_ERR_EN : 1;
		unsigned int ORIRDMA_DATAGEN_XSIZE_N_ERR_EN : 1;
		unsigned int ORIRDMA_AFIFO_FIFO_SIZE_N_ERR_EN : 1;
		unsigned int ORIRDMA_SMICTL_SOF_N_ERR_EN : 1;
		unsigned int ORIRDMA_TOP_TS_SOF_N_ERR_EN : 1;
		unsigned int ORIRDMA_TOP_TS_ID_GRP_N_ERR_EN : 1;
		unsigned int ORIRDMA_DDREN_SMI_REQ_N_ERR_EN : 1;
		unsigned int ORIRDMA_DDREN_SMI_RSP_N_ERR_EN : 1;
		unsigned int rsv_27 : 5;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E2_ORIRDMA_ERR_STAT 0xDAC
union CAMSVCQI_E2_ORIRDMA_ERR_STAT {
	struct {
		unsigned int ORIRDMA_TOP_FIFO_OVERFLOW_ERR : 1;
		unsigned int ORIRDMA_TOP_FIFO_UNDERFLOW_ERR : 1;
		unsigned int ORIRDMA_DATAGEN_SOF_ERR : 1;
		unsigned int ORIRDMA_DATAGEN_EOT_ERR : 1;
		unsigned int ORIRDMA_DATAGEN_XSIZE_ERR : 1;
		unsigned int ORIRDMA_AFIFO_FIFO_SIZE_ERR : 1;
		unsigned int ORIRDMA_SMICTL_SOF_ERR : 1;
		unsigned int ORIRDMA_TOP_TS_SOF_ERR : 1;
		unsigned int ORIRDMA_TOP_TS_ID_GRP_ERR : 1;
		unsigned int ORIRDMA_DDREN_SMI_REQ_ERR : 1;
		unsigned int ORIRDMA_DDREN_SMI_RSP_ERR : 1;
		unsigned int rsv_11 : 5;
		unsigned int ORIRDMA_TOP_FIFO_OVERFLOW_N_ERR : 1;
		unsigned int ORIRDMA_TOP_FIFO_UNDERFLOW_N_ERR : 1;
		unsigned int ORIRDMA_DATAGEN_SOF_N_ERR : 1;
		unsigned int ORIRDMA_DATAGEN_EOT_N_ERR : 1;
		unsigned int ORIRDMA_DATAGEN_XSIZE_N_ERR : 1;
		unsigned int ORIRDMA_AFIFO_FIFO_SIZE_N_ERR : 1;
		unsigned int ORIRDMA_SMICTL_SOF_N_ERR : 1;
		unsigned int ORIRDMA_TOP_TS_SOF_N_ERR : 1;
		unsigned int ORIRDMA_TOP_TS_ID_GRP_N_ERR : 1;
		unsigned int ORIRDMA_DDREN_SMI_REQ_N_ERR : 1;
		unsigned int ORIRDMA_DDREN_SMI_RSP_N_ERR : 1;
		unsigned int rsv_27 : 5;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCQI_E2_ORIRDMA_SPECIAL_EN 0xDB0
union CAMSVCQI_E2_ORIRDMA_SPECIAL_EN {
	struct {
		unsigned int ORIRDMA_UFO_EN : 1;
		unsigned int ORIRDMA_UFD_ADDR_GEN_WAIT_FLAG : 1;
		unsigned int ORIRDMA_UFD_XSIZE_OFFSET_QUEUE_FULL : 1;
		unsigned int ORIRDMA_UFD_XSIZE_QUEUE_FULL : 1;
		unsigned int rsv_4 : 1;
		unsigned int ORIRDMA_N_UFD_ADDR_GEN_WAIT_FLAG : 1;
		unsigned int ORIRDMA_N_UFD_XSIZE_OFFSET_QUEUE_FULL : 1;
		unsigned int ORIRDMA_N_UFD_XSIZE_QUEUE_FULL : 1;
		unsigned int rsv_8 : 1;
		unsigned int ORIRDMA_RING_EN : 1;
		unsigned int rsv_10 : 3;
		unsigned int ORIRDMA_V_FLIP_EN : 1;
		unsigned int ORIRDMA_V_FLIP_X2_EN : 1;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM1_FRM_SPARE0 0x040
union CAMSVCENTRAL_VM1_FRM_SPARE0 {
	struct {
		unsigned int CAMSVCENTRAL_VM1_FRM_SPARE0 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM1_FRM_SPARE1 0x044
union CAMSVCENTRAL_VM1_FRM_SPARE1 {
	struct {
		unsigned int CAMSVCENTRAL_VM1_FRM_SPARE1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_EVS_CFG 0x048
union CAMSVCENTRAL_EVS_CFG {
	struct {
		unsigned int CAMSVCENTRAL_EVS_EN : 1;
		unsigned int CAMSVCENTRAL_EVS_VARIABLE_LINE_EN : 1;
		unsigned int CAMSVCENTRAL_EVS_VARIABLE_PXL_EN : 1;
		unsigned int CAMSVCENTRAL_EVS_TYPECD : 1;
		unsigned int CAMSVCENTRAL_EVS_TAG : 5;
		unsigned int rsv_9 : 3;
		unsigned int CAMSVCENTRAL_EVS_LINE_CNT_EN : 1;
		unsigned int CAMSVCENTRAL_EVS_STRIDE_EN : 1;
		unsigned int CAMSVCENTRAL_EVS_FH_EN : 1;
		unsigned int rsv_15 : 1;
		unsigned int CAMSVCENTRAL_EVS_TYPEB_FORCE_DB : 1;
		unsigned int CAMSVCENTRAL_EVS_TYPEB_DEQ_SRC : 1;
		unsigned int CAMSVCENTRAL_EVS_DB_EN : 1;
		unsigned int rsv_19 : 13;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_EVS_RING_BUFFER_YSIZE 0x04C
union CAMSVCENTRAL_EVS_RING_BUFFER_YSIZE {
	struct {
		unsigned int CAMSVCENTRAL_EVS_RING_BUFFER_YSIZE : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_EVS_COLLECT_LINE_THRESHOLD 0x050
union CAMSVCENTRAL_EVS_COLLECT_LINE_THRESHOLD {
	struct {
		unsigned int CAMSVCENTRAL_EVS_COLLECT_LINE_THRESHOLD : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_EVS_SUBSAMPLE 0x054
union CAMSVCENTRAL_EVS_SUBSAMPLE {
	struct {
		unsigned int CAMSVCENTRAL_EVS_SUB_EN : 1;
		unsigned int CAMSVCENTRAL_EVS_TYPEB : 1;
		unsigned int CAMSVCENTRAL_EVS_FH_SUB_EN : 1;
		unsigned int rsv_3 : 5;
		unsigned int CAMSVCENTRAL_EVS_SOF_SUB_PERIOD : 8;
		unsigned int CAMSVCENTRAL_EVS_DONE_SUB_PERIOD : 8;
		unsigned int CAMSVCENTRAL_EVS_FH_SUB_PERIOD : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_EVS_CUR_RING_ADDR 0x058
union CAMSVCENTRAL_EVS_CUR_RING_ADDR {
	struct {
		unsigned int CAMSVCENTRAL_EVS_CUR_RING_ADDR : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM1_CFG1 0x05C
union CAMSVCENTRAL_VM1_CFG1 {
	struct {
		unsigned int rsv_0 : 8;
		unsigned int CAMSVCENTRAL_MSTREAM_EN : 1;
		unsigned int rsv_9 : 7;
		unsigned int CAMSVCENTRAL_CAM_SUB_EN : 1;
		unsigned int CAMSVCENTRAL_VS_SUB_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_SUB_EN : 1;
		unsigned int CAMSVCENTRAL_DOWN_SAMPLE_EN : 1;
		unsigned int rsv_20 : 12;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM1_SUB_PERIOD 0x060
union CAMSVCENTRAL_VM1_SUB_PERIOD {
	struct {
		unsigned int CAMSVCENTRAL_VS_PERIOD : 8;
		unsigned int CAMSVCENTRAL_SOF_PERIOD : 8;
		unsigned int CAMSVCENTRAL_DOWN_SAMPLE_PERIOD : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_CON_MULTI1 0x064
union CAMSVCENTRAL_VF_CON_MULTI1 {
	struct {
		unsigned int CAMSVCENTRAL_VFDATA_EN : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM1_AFR_CFG 0x068
union CAMSVCENTRAL_VM1_AFR_CFG {
	struct {
		unsigned int CAMSVCENTRAL_AFR_EN : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM1_AFR_GROUP0 0x06C
union CAMSVCENTRAL_VM1_AFR_GROUP0 {
	struct {
		unsigned int CAMSVCENTRAL_AFR_GROUP0 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM1_LAST_TAG 0x070
union CAMSVCENTRAL_VM1_LAST_TAG {
	struct {
		unsigned int CAMSVCENTRAL_LAST_TAG : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM1_FIRST_TAG 0x074
union CAMSVCENTRAL_VM1_FIRST_TAG {
	struct {
		unsigned int CAMSVCENTRAL_FIRST_TAG : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_MSTREAM_SECURE_ON 0x078
union CAMSVCENTRAL_MSTREAM_SECURE_ON {
	struct {
		unsigned int CAMSVCENTRAL_MSTREAM_SECURE_ON : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_AFR_DCIF 0x07C
union CAMSVCENTRAL_AFR_DCIF {
	struct {
		unsigned int CAMSVCENTRAL_DCIF_DUPLICATE_1 : 3;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVCENTRAL_DCIF_DUPLICATE_2 : 3;
		unsigned int rsv_7 : 1;
		unsigned int CAMSVCENTRAL_DCIF_DUPLICATE_3 : 3;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_DCIF_DUPLICATE_4 : 3;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_AFR_FIRST_TAG 0x080
union CAMSVCENTRAL_AFR_FIRST_TAG {
	struct {
		unsigned int CAMSVCENTRAL_AFR_FIRST_TAG : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_AFR_LAST_TAG 0x084
union CAMSVCENTRAL_AFR_LAST_TAG {
	struct {
		unsigned int CAMSVCENTRAL_AFR_LAST_TAG : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_VM1 0x088
union CAMSVCENTRAL_IRQ_CTL_VM1 {
	struct {
		unsigned int rsv_0 : 22;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_0_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_0_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_0_EVENT_TRIG : 1;
		unsigned int CAMSVCENTRAL_EVS_DONE_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EVS_RING_LINE_END_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EVS_COLLECT_LINE_DONE_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EVS_FH_DONE_IRQ_TRIG : 1;
		unsigned int rsv_29 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_VM1 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_VM1 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_VM1 0x08C
union CAMSVCENTRAL_STATUS_EN_VM1 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DMA_SRAM_FULL_ST_VM1_EN : 1;
		unsigned int CAMSVCENTRAL_CQ_BUSY_DROP_ST_VM1_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE2_ERR_VM1_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE3_ERR_VM1_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_COMPLETE_VM1_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_PREVIOUS_INCOMP_VM1_EN : 1;
		unsigned int CAMSVCENTRAL_MSTREAM_INCOMP_ERR_VM1_EN : 1;
		unsigned int CAMSVCENTRAL_UFO_RUSH_ERR_VM1_EN : 1;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_0_ST_EN : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_0_ST_EN : 1;
		unsigned int rsv_24 : 1;
		unsigned int CAMSVCENTRAL_EVS_DONE_ST_EN : 1;
		unsigned int CAMSVCENTRAL_EVS_RING_LINE_END_EN : 1;
		unsigned int CAMSVCENTRAL_EVS_COLLECT_LINE_DONE_EN : 1;
		unsigned int CAMSVCENTRAL_EVS_FH_DONE_EN : 1;
		unsigned int CAMSVCENTRAL_GROUP0_SKIP_ERR_EN : 1;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_VM1 0x090
union CAMSVCENTRAL_STATUS_VM1 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DMA_SRAM_FULL_ST_VM1 : 1;
		unsigned int CAMSVCENTRAL_CQ_BUSY_DROP_ST_VM1 : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE2_ERR_VM1 : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE3_ERR_VM1 : 1;
		unsigned int CAMSVCENTRAL_SAT_COMPLETE_VM1 : 1;
		unsigned int CAMSVCENTRAL_SAT_PREVIOUS_INCOMP_VM1 : 1;
		unsigned int CAMSVCENTRAL_MSTREAM_INCOMP_ERR_VM1 : 1;
		unsigned int CAMSVCENTRAL_UFO_RUSH_ERR_VM1 : 1;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_0_ST : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_0_ST : 1;
		unsigned int rsv_24 : 1;
		unsigned int CAMSVCENTRAL_EVS_DONE_ST : 1;
		unsigned int CAMSVCENTRAL_EVS_RING_LINE_END : 1;
		unsigned int CAMSVCENTRAL_EVS_COLLECT_LINE_DONE : 1;
		unsigned int CAMSVCENTRAL_EVS_FH_DONE : 1;
		unsigned int CAMSVCENTRAL_GROUP0_SKIP_ERR : 1;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_VM1 0x094
union CAMSVCENTRAL_CCU_STATUS_EN_VM1 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DMA_SRAM_FULL_CCU_ST_VM1_EN : 1;
		unsigned int CAMSVCENTRAL_CQ_BUSY_DROP_CCU_ST_VM1_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE2_ERR_CCU_VM1_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE3_ERR_CCU_VM1_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_COMPLETE_CCU_VM1_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_PREVIOUS_INCOMP_CCU_VM1_EN : 1;
		unsigned int CAMSVCENTRAL_MSTREAM_INCOMP_ERR_CCU_VM1_EN : 1;
		unsigned int CAMSVCENTRAL_UFO_RUSH_ERR_CCU_VM1_EN : 1;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_0_CCU_ST_EN : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_0_CCU_ST_EN : 1;
		unsigned int rsv_24 : 1;
		unsigned int CAMSVCENTRAL_EVS_DONE_CCU_ST_EN : 1;
		unsigned int CAMSVCENTRAL_EVS_RING_LINE_END_CCU_EN : 1;
		unsigned int CAMSVCENTRAL_EVS_COLLECT_LINE_DONE_CCU_EN : 1;
		unsigned int CAMSVCENTRAL_EVS_FH_DONE_CCU_EN : 1;
		unsigned int CAMSVCENTRAL_GROUP0_SKIP_ERR_CCU_EN : 1;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_VM1 0x098
union CAMSVCENTRAL_CCU_STATUS_VM1 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DMA_SRAM_FULL_CCU_ST_VM1 : 1;
		unsigned int CAMSVCENTRAL_CQ_BUSY_DROP_CCU_ST_VM1 : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE2_ERR_CCU_VM1 : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE3_ERR_CCU_VM1 : 1;
		unsigned int CAMSVCENTRAL_SAT_COMPLETE_CCU_VM1 : 1;
		unsigned int CAMSVCENTRAL_SAT_PREVIOUS_INCOMP_CCU_VM1 : 1;
		unsigned int CAMSVCENTRAL_MSTREAM_INCOMP_ERR_CCU_VM1 : 1;
		unsigned int CAMSVCENTRAL_UFO_RUSH_ERR_CCU_VM1 : 1;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_0_CCU_ST : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_0_CCU_ST : 1;
		unsigned int rsv_24 : 1;
		unsigned int CAMSVCENTRAL_EVS_DONE_CCU_ST : 1;
		unsigned int CAMSVCENTRAL_EVS_RING_LINE_END_CCU : 1;
		unsigned int CAMSVCENTRAL_EVS_COLLECT_LINE_DONE_CCU : 1;
		unsigned int CAMSVCENTRAL_EVS_FH_DONE_CCU : 1;
		unsigned int CAMSVCENTRAL_GROUP0_SKIP_ERR_CCU : 1;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SKIP_LOG0_VM1 0x0A0
union CAMSVCENTRAL_SKIP_LOG0_VM1 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP0_SKIP_LOG0 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SKIP_LOG1_VM1 0x0A4
union CAMSVCENTRAL_SKIP_LOG1_VM1 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP0_SKIP_LOG1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SKIP_LOG2_VM1 0x0A8
union CAMSVCENTRAL_SKIP_LOG2_VM1 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP0_SKIP_LOG2 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SKIP_LOG3_VM1 0x0AC
union CAMSVCENTRAL_SKIP_LOG3_VM1 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP0_SKIP_LOG3 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM1_CTL 0x0B0
union CAMSVCENTRAL_VM1_CTL {
	struct {
		unsigned int CAMSVCENTRAL_VM1_RST_TRIG : 1;
		unsigned int CAMSVCENTRAL_VM1_RST_STAT : 1;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM1_INFO 0x0B4
union CAMSVCENTRAL_VM1_INFO {
	struct {
		unsigned int CAMSVCENTRAL_GROUP0_SW_PASS1_DONE_CNT : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM1_INFO2 0x0B8
union CAMSVCENTRAL_VM1_INFO2 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP0_SKIP_CNT : 2;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM2_FRM_SPARE0 0x0C0
union CAMSVCENTRAL_VM2_FRM_SPARE0 {
	struct {
		unsigned int CAMSVCENTRAL_VM2_FRM_SPARE0 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM2_FRM_SPARE1 0x0C4
union CAMSVCENTRAL_VM2_FRM_SPARE1 {
	struct {
		unsigned int CAMSVCENTRAL_VM2_FRM_SPARE1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_CON_MULTI2 0x0E4
union CAMSVCENTRAL_VF_CON_MULTI2 {
	struct {
		unsigned int CAMSVCENTRAL_VFDATA_EN_MULTI2 : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_VM2 0x108
union CAMSVCENTRAL_IRQ_CTL_VM2 {
	struct {
		unsigned int rsv_0 : 22;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_1_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_1_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_1_EVENT_TRIG : 1;
		unsigned int rsv_25 : 5;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_VM2 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_VM2 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_VM2 0x10C
union CAMSVCENTRAL_STATUS_EN_VM2 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DMA_SRAM_FULL_ST_VM2_EN : 1;
		unsigned int CAMSVCENTRAL_CQ_BUSY_DROP_ST_VM2_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE2_ERR_VM2_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE3_ERR_VM2_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_COMPLETE_VM2_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_PREVIOUS_INCOMP_VM2_EN : 1;
		unsigned int rsv_20 : 1;
		unsigned int CAMSVCENTRAL_UFO_RUSH_ERR_VM2_EN : 1;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_1_ST_EN : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_1_ST_EN : 1;
		unsigned int rsv_24 : 5;
		unsigned int CAMSVCENTRAL_GROUP1_SKIP_ERR_EN : 1;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_VM2 0x110
union CAMSVCENTRAL_STATUS_VM2 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DMA_SRAM_FULL_ST_VM2 : 1;
		unsigned int CAMSVCENTRAL_CQ_BUSY_DROP_ST_VM2 : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE2_ERR_VM2 : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE3_ERR_VM2 : 1;
		unsigned int CAMSVCENTRAL_SAT_COMPLETE_VM2 : 1;
		unsigned int CAMSVCENTRAL_SAT_PREVIOUS_INCOMP_VM2 : 1;
		unsigned int rsv_20 : 1;
		unsigned int CAMSVCENTRAL_UFO_RUSH_ERR_VM2 : 1;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_1_ST : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_1_ST : 1;
		unsigned int rsv_24 : 5;
		unsigned int CAMSVCENTRAL_GROUP1_SKIP_ERR : 1;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_VM2 0x114
union CAMSVCENTRAL_CCU_STATUS_EN_VM2 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DMA_SRAM_FULL_CCU_ST_VM2_EN : 1;
		unsigned int CAMSVCENTRAL_CQ_BUSY_DROP_CCU_ST_VM2_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE2_ERR_CCU_VM2_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE3_ERR_CCU_VM2_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_COMPLETE_CCU_VM2_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_PREVIOUS_INCOMP_CCU_VM2_EN : 1;
		unsigned int rsv_20 : 1;
		unsigned int CAMSVCENTRAL_UFO_RUSH_ERR_CCU_VM2_EN : 1;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_1_CCU_ST_EN : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_1_CCU_ST_EN : 1;
		unsigned int rsv_24 : 5;
		unsigned int CAMSVCENTRAL_GROUP1_SKIP_ERR_CCU_EN : 1;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_VM2 0x118
union CAMSVCENTRAL_CCU_STATUS_VM2 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DMA_SRAM_FULL_CCU_ST_VM2 : 1;
		unsigned int CAMSVCENTRAL_CQ_BUSY_DROP_CCU_ST_VM2 : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE2_ERR_CCU_VM2 : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE3_ERR_CCU_VM2 : 1;
		unsigned int CAMSVCENTRAL_SAT_COMPLETE_CCU_VM2 : 1;
		unsigned int CAMSVCENTRAL_SAT_PREVIOUS_INCOMP_CCU_VM2 : 1;
		unsigned int rsv_20 : 1;
		unsigned int CAMSVCENTRAL_UFO_RUSH_ERR_CCU_VM2 : 1;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_1_CCU_ST : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_1_CCU_ST : 1;
		unsigned int rsv_24 : 5;
		unsigned int CAMSVCENTRAL_GROUP1_SKIP_ERR_CCU : 1;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SKIP_LOG0_VM2 0x120
union CAMSVCENTRAL_SKIP_LOG0_VM2 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP1_SKIP_LOG0 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SKIP_LOG1_VM2 0x124
union CAMSVCENTRAL_SKIP_LOG1_VM2 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP1_SKIP_LOG1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SKIP_LOG2_VM2 0x128
union CAMSVCENTRAL_SKIP_LOG2_VM2 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP1_SKIP_LOG2 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SKIP_LOG3_VM2 0x12C
union CAMSVCENTRAL_SKIP_LOG3_VM2 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP1_SKIP_LOG3 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM2_CTL 0x130
union CAMSVCENTRAL_VM2_CTL {
	struct {
		unsigned int CAMSVCENTRAL_VM2_RST_TRIG : 1;
		unsigned int CAMSVCENTRAL_VM2_RST_STAT : 1;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM2_INFO 0x134
union CAMSVCENTRAL_VM2_INFO {
	struct {
		unsigned int CAMSVCENTRAL_GROUP1_SW_PASS1_DONE_CNT : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM2_INFO2 0x138
union CAMSVCENTRAL_VM2_INFO2 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP1_SKIP_CNT : 2;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM3_FRM_SPARE0 0x140
union CAMSVCENTRAL_VM3_FRM_SPARE0 {
	struct {
		unsigned int CAMSVCENTRAL_VM3_FRM_SPARE0 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM3_FRM_SPARE1 0x144
union CAMSVCENTRAL_VM3_FRM_SPARE1 {
	struct {
		unsigned int CAMSVCENTRAL_VM3_FRM_SPARE1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_CON_MULTI3 0x164
union CAMSVCENTRAL_VF_CON_MULTI3 {
	struct {
		unsigned int CAMSVCENTRAL_VFDATA_EN_MULTI3 : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_VM3 0x188
union CAMSVCENTRAL_IRQ_CTL_VM3 {
	struct {
		unsigned int rsv_0 : 22;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_2_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_2_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_2_EVENT_TRIG : 1;
		unsigned int rsv_25 : 5;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_VM3 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_VM3 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_VM3 0x18C
union CAMSVCENTRAL_STATUS_EN_VM3 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DMA_SRAM_FULL_ST_VM3_EN : 1;
		unsigned int CAMSVCENTRAL_CQ_BUSY_DROP_ST_VM3_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE2_ERR_VM3_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE3_ERR_VM3_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_COMPLETE_VM3_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_PREVIOUS_INCOMP_VM3_EN : 1;
		unsigned int rsv_20 : 1;
		unsigned int CAMSVCENTRAL_UFO_RUSH_ERR_VM3_EN : 1;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_2_ST_EN : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_2_ST_EN : 1;
		unsigned int rsv_24 : 5;
		unsigned int CAMSVCENTRAL_GROUP2_SKIP_ERR_EN : 1;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_VM3 0x190
union CAMSVCENTRAL_STATUS_VM3 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DMA_SRAM_FULL_ST_VM3 : 1;
		unsigned int CAMSVCENTRAL_CQ_BUSY_DROP_ST_VM3 : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE2_ERR_VM3 : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE3_ERR_VM3 : 1;
		unsigned int CAMSVCENTRAL_SAT_COMPLETE_VM3 : 1;
		unsigned int CAMSVCENTRAL_SAT_PREVIOUS_INCOMP_VM3 : 1;
		unsigned int rsv_20 : 1;
		unsigned int CAMSVCENTRAL_UFO_RUSH_ERR_VM3 : 1;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_2_ST : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_2_ST : 1;
		unsigned int rsv_24 : 5;
		unsigned int CAMSVCENTRAL_GROUP2_SKIP_ERR : 1;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_VM3 0x194
union CAMSVCENTRAL_CCU_STATUS_EN_VM3 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DMA_SRAM_FULL_CCU_ST_VM3_EN : 1;
		unsigned int CAMSVCENTRAL_CQ_BUSY_DROP_CCU_ST_VM3_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE2_ERR_CCU_VM3_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE3_ERR_CCU_VM3_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_COMPLETE_CCU_VM3_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_PREVIOUS_INCOMP_CCU_VM3_EN : 1;
		unsigned int rsv_20 : 1;
		unsigned int CAMSVCENTRAL_UFO_RUSH_ERR_CCU_VM3_EN : 1;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_2_CCU_ST_EN : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_2_CCU_ST_EN : 1;
		unsigned int rsv_24 : 5;
		unsigned int CAMSVCENTRAL_GROUP2_SKIP_ERR_CCU_EN : 1;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_VM3 0x198
union CAMSVCENTRAL_CCU_STATUS_VM3 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DMA_SRAM_FULL_CCU_ST_VM3 : 1;
		unsigned int CAMSVCENTRAL_CQ_BUSY_DROP_CCU_ST_VM3 : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE2_ERR_CCU_VM3 : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE3_ERR_CCU_VM3 : 1;
		unsigned int CAMSVCENTRAL_SAT_COMPLETE_CCU_VM3 : 1;
		unsigned int CAMSVCENTRAL_SAT_PREVIOUS_INCOMP_CCU_VM3 : 1;
		unsigned int rsv_20 : 1;
		unsigned int CAMSVCENTRAL_UFO_RUSH_ERR_CCU_VM3 : 1;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_2_CCU_ST : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_2_CCU_ST : 1;
		unsigned int rsv_24 : 5;
		unsigned int CAMSVCENTRAL_GROUP2_SKIP_ERR_CCU : 1;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SKIP_LOG0_VM3 0x1A0
union CAMSVCENTRAL_SKIP_LOG0_VM3 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP2_SKIP_LOG0 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SKIP_LOG1_VM3 0x1A4
union CAMSVCENTRAL_SKIP_LOG1_VM3 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP2_SKIP_LOG1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SKIP_LOG2_VM3 0x1A8
union CAMSVCENTRAL_SKIP_LOG2_VM3 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP2_SKIP_LOG2 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SKIP_LOG3_VM3 0x1AC
union CAMSVCENTRAL_SKIP_LOG3_VM3 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP2_SKIP_LOG3 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM3_CTL 0x1B0
union CAMSVCENTRAL_VM3_CTL {
	struct {
		unsigned int CAMSVCENTRAL_VM3_RST_TRIG : 1;
		unsigned int CAMSVCENTRAL_VM3_RST_STAT : 1;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM3_INFO 0x1B4
union CAMSVCENTRAL_VM3_INFO {
	struct {
		unsigned int CAMSVCENTRAL_GROUP2_SW_PASS1_DONE_CNT : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM3_INFO2 0x1B8
union CAMSVCENTRAL_VM3_INFO2 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP2_SKIP_CNT : 2;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM4_FRM_SPARE0 0x1C0
union CAMSVCENTRAL_VM4_FRM_SPARE0 {
	struct {
		unsigned int CAMSVCENTRAL_VM4_FRM_SPARE0 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM4_FRM_SPARE1 0x1C4
union CAMSVCENTRAL_VM4_FRM_SPARE1 {
	struct {
		unsigned int CAMSVCENTRAL_VM4_FRM_SPARE1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_CON_MULTI4 0x1E4
union CAMSVCENTRAL_VF_CON_MULTI4 {
	struct {
		unsigned int CAMSVCENTRAL_VFDATA_EN_MULTI4 : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_VM4 0x208
union CAMSVCENTRAL_IRQ_CTL_VM4 {
	struct {
		unsigned int rsv_0 : 22;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_3_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_3_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_3_EVENT_TRIG : 1;
		unsigned int rsv_25 : 5;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_VM4 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_VM4 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_VM4 0x20C
union CAMSVCENTRAL_STATUS_EN_VM4 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DMA_SRAM_FULL_ST_VM4_EN : 1;
		unsigned int CAMSVCENTRAL_CQ_BUSY_DROP_ST_VM4_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE2_ERR_VM4_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE3_ERR_VM4_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_COMPLETE_VM4_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_PREVIOUS_INCOMP_VM4_EN : 1;
		unsigned int rsv_20 : 1;
		unsigned int CAMSVCENTRAL_UFO_RUSH_ERR_VM4_EN : 1;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_3_ST_EN : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_3_ST_EN : 1;
		unsigned int rsv_24 : 5;
		unsigned int CAMSVCENTRAL_GROUP3_SKIP_ERR_EN : 1;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_VM4 0x210
union CAMSVCENTRAL_STATUS_VM4 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DMA_SRAM_FULL_ST_VM4 : 1;
		unsigned int CAMSVCENTRAL_CQ_BUSY_DROP_ST_VM4 : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE2_ERR_VM4 : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE3_ERR_VM4 : 1;
		unsigned int CAMSVCENTRAL_SAT_COMPLETE_VM4 : 1;
		unsigned int CAMSVCENTRAL_SAT_PREVIOUS_INCOMP_VM4 : 1;
		unsigned int rsv_20 : 1;
		unsigned int CAMSVCENTRAL_UFO_RUSH_ERR_VM4 : 1;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_3_ST : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_3_ST : 1;
		unsigned int rsv_24 : 5;
		unsigned int CAMSVCENTRAL_GROUP3_SKIP_ERR : 1;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_VM4 0x214
union CAMSVCENTRAL_CCU_STATUS_EN_VM4 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DMA_SRAM_FULL_CCU_ST_VM4_EN : 1;
		unsigned int CAMSVCENTRAL_CQ_BUSY_DROP_CCU_ST_VM4_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE2_ERR_CCU_VM4_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE3_ERR_CCU_VM4_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_COMPLETE_CCU_VM4_EN : 1;
		unsigned int CAMSVCENTRAL_SAT_PREVIOUS_INCOMP_CCU_VM4_EN : 1;
		unsigned int rsv_20 : 1;
		unsigned int CAMSVCENTRAL_UFO_RUSH_ERR_CCU_VM4_EN : 1;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_3_CCU_ST_EN : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_3_CCU_ST_EN : 1;
		unsigned int rsv_24 : 5;
		unsigned int CAMSVCENTRAL_GROUP3_SKIP_ERR_CCU_EN : 1;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_VM4 0x218
union CAMSVCENTRAL_CCU_STATUS_VM4 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DMA_SRAM_FULL_CCU_ST_VM4 : 1;
		unsigned int CAMSVCENTRAL_CQ_BUSY_DROP_CCU_ST_VM4 : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE2_ERR_CCU_VM4 : 1;
		unsigned int CAMSVCENTRAL_SAT_CASE3_ERR_CCU_VM4 : 1;
		unsigned int CAMSVCENTRAL_SAT_COMPLETE_CCU_VM4 : 1;
		unsigned int CAMSVCENTRAL_SAT_PREVIOUS_INCOMP_CCU_VM4 : 1;
		unsigned int rsv_20 : 1;
		unsigned int CAMSVCENTRAL_UFO_RUSH_ERR_CCU_VM4 : 1;
		unsigned int CAMSVCENTRAL_GP_PASS1_DONE_3_CCU_ST : 1;
		unsigned int CAMSVCENTRAL_SW_PASS1_DONE_3_CCU_ST : 1;
		unsigned int rsv_24 : 5;
		unsigned int CAMSVCENTRAL_GROUP3_SKIP_ERR_CCU : 1;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SKIP_LOG0_VM4 0x220
union CAMSVCENTRAL_SKIP_LOG0_VM4 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP3_SKIP_LOG0 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SKIP_LOG1_VM4 0x224
union CAMSVCENTRAL_SKIP_LOG1_VM4 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP3_SKIP_LOG1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SKIP_LOG2_VM4 0x228
union CAMSVCENTRAL_SKIP_LOG2_VM4 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP3_SKIP_LOG2 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SKIP_LOG3_VM4 0x22C
union CAMSVCENTRAL_SKIP_LOG3_VM4 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP3_SKIP_LOG3 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM4_CTL 0x230
union CAMSVCENTRAL_VM4_CTL {
	struct {
		unsigned int CAMSVCENTRAL_VM4_RST_TRIG : 1;
		unsigned int CAMSVCENTRAL_VM4_RST_STAT : 1;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM4_INFO 0x234
union CAMSVCENTRAL_VM4_INFO {
	struct {
		unsigned int CAMSVCENTRAL_GROUP3_SW_PASS1_DONE_CNT : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VM4_INFO2 0x238
union CAMSVCENTRAL_VM4_INFO2 {
	struct {
		unsigned int CAMSVCENTRAL_GROUP3_SKIP_CNT : 2;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC0_TAG1 0x240
union CAMSVCENTRAL_FBC0_TAG1 {
	struct {
		unsigned int rsv_0 : 7;
		unsigned int CAMSVCENTRAL_RCNT_INC_TAG1 : 1;
		unsigned int CAMSVCENTRAL_FBC_RESET_TAG1 : 1;
		unsigned int rsv_9 : 3;
		unsigned int CAMSVCENTRAL_FBC_LOCK_EN_TAG1 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_FBC_SUB_EN_TAG1 : 1;
		unsigned int CAMSVCENTRAL_FBC_EN_TAG1 : 1;
		unsigned int CAMSVCENTRAL_FBC_VALID_NUM_TAG1 : 8;
		unsigned int CAMSVCENTRAL_FBC_SUB_RATIO_TAG1 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC1_TAG1 0x244
union CAMSVCENTRAL_FBC1_TAG1 {
	struct {
		unsigned int CAMSVCENTRAL_RCNT_TAG1 : 8;
		unsigned int CAMSVCENTRAL_WCNT_TAG1 : 8;
		unsigned int CAMSVCENTRAL_FBC_CNT_TAG1 : 4;
		unsigned int rsv_20 : 5;
		unsigned int CAMSVCENTRAL_DROP_CNT_TAG1 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_PXL_TAG1 0x248
union CAMSVCENTRAL_GRAB_PXL_TAG1 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_S_TAG1 : 16;
		unsigned int CAMSVCENTRAL_PXL_E_TAG1 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_LIN_TAG1 0x24C
union CAMSVCENTRAL_GRAB_LIN_TAG1 {
	struct {
		unsigned int CAMSVCENTRAL_LIN_S_TAG1 : 16;
		unsigned int CAMSVCENTRAL_LIN_E_TAG1 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_ST_TAG1 0x250
union CAMSVCENTRAL_VF_ST_TAG1 {
	struct {
		unsigned int CAMSVCENTRAL_SYN_VF_DATA_EN_TAG1 : 1;
		unsigned int CAMSVCENTRAL_OUT_RDY_TAG1 : 1;
		unsigned int CAMSVCENTRAL_OUT_REQ_TAG1 : 1;
		unsigned int rsv_3 : 5;
		unsigned int CAMSVCENTRAL_CAM_CS_TAG1 : 6;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVCENTRAL_CAM_FRM_CNT_TAG1 : 8;
		unsigned int CAMSVCENTRAL_CAM_TOTAL_FRM_CNT_TAG1 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FORMAT_TAG1 0x254
union CAMSVCENTRAL_FORMAT_TAG1 {
	struct {
		unsigned int CAMSVCENTRAL_FMT_TAG1 : 5;
		unsigned int rsv_5 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MODE_TAG1 : 1;
		unsigned int CAMSVCENTRAL_MQE_MODE_TAG1 : 4;
		unsigned int CAMSVCENTRAL_MQE_EN_TAG1 : 1;
		unsigned int rsv_12 : 1;
		unsigned int CAMSVCENTRAL_YUV_U2S_DIS_TAG1 : 1;
		unsigned int CAMSVCENTRAL_DATA_SWAP_TAG1 : 2;
		unsigned int CAMSVCENTRAL_UFE_CODE_MODE_TAG1 : 2;
		unsigned int CAMSVCENTRAL_UFE_CELL_MODE_TAG1 : 2;
		unsigned int CAMSVCENTRAL_UFE_IS_LUMA_TAG1 : 1;
		unsigned int CAMSVCENTRAL_UFE_HIGH_BIT_MODE_TAG1 : 1;
		unsigned int rsv_22 : 2;
		unsigned int CAMSVCENTRAL_UFE_FORCE_PCM_TAG1 : 1;
		unsigned int CAMSVCENTRAL_UFE_TCCT_BYP_TAG1 : 1;
		unsigned int CAMSVCENTRAL_UFE_EN_TAG1 : 1;
		unsigned int CAMSVCENTRAL_QBN_RATIO_TAG1 : 2;
		unsigned int CAMSVCENTRAL_QBN_MODE_TAG1 : 2;
		unsigned int CAMSVCENTRAL_QBN_EN_TAG1 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG1 0x258
union CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG1 {
	struct {
		unsigned int CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CONFG_TAG1 0x25C
union CAMSVCENTRAL_CONFG_TAG1 {
	struct {
		unsigned int CAMSVCENTRAL_SMI_N_CFG_TAG1 : 3;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVCENTRAL_YUV420_EN_TAG1 : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_FH_EN_TAG1 : 1;
		unsigned int rsv_9 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MSB_EN_TAG1 : 1;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_MONO_BIN4_EN_TAG1 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_DUALIMG_EN_TAG1 : 1;
		unsigned int rsv_15 : 1;
		unsigned int CAMSVCENTRAL_UFO_1D_EN_TAG1 : 1;
		unsigned int rsv_17 : 1;
		unsigned int CAMSVCENTRAL_DISPATCH_SLB_EN_TAG1 : 1;
		unsigned int rsv_19 : 1;
		unsigned int CAMSVCENTRAL_PDP_EN_TAG1 : 1;
		unsigned int rsv_21 : 1;
		unsigned int CAMSVCENTRAL_TWIN_EN_TAG1 : 1;
		unsigned int CAMSVCENTRAL_TRIPLE_EN_TAG1 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_LEN_TAG1 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_IMG_TAG1 : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_PXL_SPLIT_TAG1 0x260
union CAMSVCENTRAL_PXL_SPLIT_TAG1 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_SPLIT_M1_TAG1 : 16;
		unsigned int CAMSVCENTRAL_PXL_SPLIT_M2_TAG1 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CBN_TAG1 0x264
union CAMSVCENTRAL_CBN_TAG1 {
	struct {
		unsigned int CAMSVCENTRAL_CBN_DIV_GAIN_TAG1 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVCENTRAL_CBN_DIV_SHIFT_TAG1 : 5;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_CBN_MODE_TAG1 : 2;
		unsigned int rsv_26 : 2;
		unsigned int CAMSVCENTRAL_CBN_EN_TAG1 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FH_SPARE_TAG1 0x268
union CAMSVCENTRAL_FH_SPARE_TAG1 {
	struct {
		unsigned int CAMSVCENTRAL_FH_SPARE_TAG1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_TAG1 0x26C
union CAMSVCENTRAL_IRQ_CTL_TAG1 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG1_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG1_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG1_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG1_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG1_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG1_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG1_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG1_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG1_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG1_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG1_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG1_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG1_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG1_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG1_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DMA_SLICE_DONE_TAG1_EVENT_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_TAG1 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_TAG1 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_TAG1 0x270
union CAMSVCENTRAL_STATUS_EN_TAG1 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG1_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_TAG1 0x274
union CAMSVCENTRAL_STATUS_TAG1 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG1 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG1 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG1 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG1 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG1 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG1 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_TAG1 0x278
union CAMSVCENTRAL_CCU_STATUS_EN_TAG1 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_CCU_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG1_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG1_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_TAG1 0x27C
union CAMSVCENTRAL_CCU_STATUS_TAG1 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_CCU_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG1 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG1 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG1 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG1 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG1 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG1 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG1 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_INT_EXP0_TAG1 0x280
union CAMSVCENTRAL_INT_EXP0_TAG1 {
	struct {
		unsigned int CAMSVCENTRAL_INT_LINENO_EXP0_TAG1 : 16;
		unsigned int CAMSVCENTRAL_INT_PXLNO_EXP0_TAG1 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_INT_EXP1_TAG1 0x284
union CAMSVCENTRAL_INT_EXP1_TAG1 {
	struct {
		unsigned int CAMSVCENTRAL_INT_LINENO_EXP1_TAG1 : 16;
		unsigned int CAMSVCENTRAL_INT_PXLNO_EXP1_TAG1 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_INT_EXP2_TAG1 0x288
union CAMSVCENTRAL_INT_EXP2_TAG1 {
	struct {
		unsigned int CAMSVCENTRAL_INT_LINENO_EXP2_TAG1 : 16;
		unsigned int CAMSVCENTRAL_INT_PXLNO_EXP2_TAG1 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_TIME_STAMP_MSB0 0x28C
union CAMSVCENTRAL_TIME_STAMP_MSB0 {
	struct {
		unsigned int CAMSVCENTRAL_TIME_STAMP_MSB0 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_TIME_STAMP0 0x290
union CAMSVCENTRAL_TIME_STAMP0 {
	struct {
		unsigned int CAMSVCENTRAL_TIME_STAMP0 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_DONE_TIMER0 0x294
union CAMSVCENTRAL_DONE_TIMER0 {
	struct {
		unsigned int CAMSVCENTRAL_DONE_TIMER0 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SLICE_TAG1 0x298
union CAMSVCENTRAL_SLICE_TAG1 {
	struct {
		unsigned int CAMSVCENTRAL_SLICE_LINE_N_TAG1 : 16;
		unsigned int CAMSVCENTRAL_SLICE_CNT_EN_TAG1 : 1;
		unsigned int rsv_17 : 3;
		unsigned int CAMSVCENTRAL_SLICE_MAGIC_TAG1 : 1;
		unsigned int CAMSVCENTRAL_FRAME_MAGIC_TAG1 : 1;
		unsigned int rsv_22 : 10;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_C20_TAG1 0x29C
union CAMSVCENTRAL_C20_TAG1 {
	struct {
		unsigned int CAMSVCENTRAL_C20_EN_TAG1 : 1;
		unsigned int CAMSVCENTRAL_C20_FILT_EN_TAG1 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_C20_ADDR_START_TAG1 : 11;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_YSKIP_TAG1 0x2A0
union CAMSVCENTRAL_YSKIP_TAG1 {
	struct {
		unsigned int CAMSVCENTRAL_YSKIP_EN_TAG1 : 1;
		unsigned int rsv_1 : 3;
		unsigned int CAMSVCENTRAL_YSKIP_PERIOD_TAG1 : 3;
		unsigned int rsv_7 : 1;
		unsigned int CAMSVCENTRAL_YSKIP_VALID_N_TAG1 : 3;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_YSKIP_CATCH_LINE_TAG1 : 8;
		unsigned int rsv_20 : 12;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC0_TAG2 0x2B0
union CAMSVCENTRAL_FBC0_TAG2 {
	struct {
		unsigned int rsv_0 : 7;
		unsigned int CAMSVCENTRAL_RCNT_INC_TAG2 : 1;
		unsigned int CAMSVCENTRAL_FBC_RESET_TAG2 : 1;
		unsigned int rsv_9 : 3;
		unsigned int CAMSVCENTRAL_FBC_LOCK_EN_TAG2 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_FBC_SUB_EN_TAG2 : 1;
		unsigned int CAMSVCENTRAL_FBC_EN_TAG2 : 1;
		unsigned int CAMSVCENTRAL_FBC_VALID_NUM_TAG2 : 8;
		unsigned int CAMSVCENTRAL_FBC_SUB_RATIO_TAG2 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC1_TAG2 0x2B4
union CAMSVCENTRAL_FBC1_TAG2 {
	struct {
		unsigned int CAMSVCENTRAL_RCNT_TAG2 : 8;
		unsigned int CAMSVCENTRAL_WCNT_TAG2 : 8;
		unsigned int CAMSVCENTRAL_FBC_CNT_TAG2 : 4;
		unsigned int rsv_20 : 5;
		unsigned int CAMSVCENTRAL_DROP_CNT_TAG2 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_PXL_TAG2 0x2B8
union CAMSVCENTRAL_GRAB_PXL_TAG2 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_S_TAG2 : 16;
		unsigned int CAMSVCENTRAL_PXL_E_TAG2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_LIN_TAG2 0x2BC
union CAMSVCENTRAL_GRAB_LIN_TAG2 {
	struct {
		unsigned int CAMSVCENTRAL_LIN_S_TAG2 : 16;
		unsigned int CAMSVCENTRAL_LIN_E_TAG2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_ST_TAG2 0x2C0
union CAMSVCENTRAL_VF_ST_TAG2 {
	struct {
		unsigned int CAMSVCENTRAL_SYN_VF_DATA_EN_TAG2 : 1;
		unsigned int CAMSVCENTRAL_OUT_RDY_TAG2 : 1;
		unsigned int CAMSVCENTRAL_OUT_REQ_TAG2 : 1;
		unsigned int rsv_3 : 5;
		unsigned int CAMSVCENTRAL_CAM_CS_TAG2 : 6;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVCENTRAL_CAM_FRM_CNT_TAG2 : 8;
		unsigned int CAMSVCENTRAL_CAM_TOTAL_FRM_CNT_TAG2 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FORMAT_TAG2 0x2C4
union CAMSVCENTRAL_FORMAT_TAG2 {
	struct {
		unsigned int CAMSVCENTRAL_FMT_TAG2 : 5;
		unsigned int rsv_5 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MODE_TAG2 : 1;
		unsigned int CAMSVCENTRAL_MQE_MODE_TAG2 : 4;
		unsigned int CAMSVCENTRAL_MQE_EN_TAG2 : 1;
		unsigned int rsv_12 : 1;
		unsigned int CAMSVCENTRAL_YUV_U2S_DIS_TAG2 : 1;
		unsigned int CAMSVCENTRAL_DATA_SWAP_TAG2 : 2;
		unsigned int CAMSVCENTRAL_UFE_CODE_MODE_TAG2 : 2;
		unsigned int CAMSVCENTRAL_UFE_CELL_MODE_TAG2 : 2;
		unsigned int CAMSVCENTRAL_UFE_IS_LUMA_TAG2 : 1;
		unsigned int CAMSVCENTRAL_UFE_HIGH_BIT_MODE_TAG2 : 1;
		unsigned int rsv_22 : 2;
		unsigned int CAMSVCENTRAL_UFE_FORCE_PCM_TAG2 : 1;
		unsigned int CAMSVCENTRAL_UFE_TCCT_BYP_TAG2 : 1;
		unsigned int CAMSVCENTRAL_UFE_EN_TAG2 : 1;
		unsigned int CAMSVCENTRAL_QBN_RATIO_TAG2 : 2;
		unsigned int CAMSVCENTRAL_QBN_MODE_TAG2 : 2;
		unsigned int CAMSVCENTRAL_QBN_EN_TAG2 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG2 0x2C8
union CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG2 {
	struct {
		unsigned int CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG2 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CONFG_TAG2 0x2CC
union CAMSVCENTRAL_CONFG_TAG2 {
	struct {
		unsigned int CAMSVCENTRAL_SMI_N_CFG_TAG2 : 3;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVCENTRAL_YUV420_EN_TAG2 : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_FH_EN_TAG2 : 1;
		unsigned int rsv_9 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MSB_EN_TAG2 : 1;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_MONO_BIN4_EN_TAG2 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_DUALIMG_EN_TAG2 : 1;
		unsigned int rsv_15 : 1;
		unsigned int CAMSVCENTRAL_UFO_1D_EN_TAG2 : 1;
		unsigned int rsv_17 : 1;
		unsigned int CAMSVCENTRAL_DISPATCH_SLB_EN_TAG2 : 1;
		unsigned int rsv_19 : 1;
		unsigned int CAMSVCENTRAL_PDP_EN_TAG2 : 1;
		unsigned int rsv_21 : 1;
		unsigned int CAMSVCENTRAL_TWIN_EN_TAG2 : 1;
		unsigned int CAMSVCENTRAL_TRIPLE_EN_TAG2 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_LEN_TAG2 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_IMG_TAG2 : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_PXL_SPLIT_TAG2 0x2D0
union CAMSVCENTRAL_PXL_SPLIT_TAG2 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_SPLIT_M1_TAG2 : 16;
		unsigned int CAMSVCENTRAL_PXL_SPLIT_M2_TAG2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CBN_TAG2 0x2D4
union CAMSVCENTRAL_CBN_TAG2 {
	struct {
		unsigned int CAMSVCENTRAL_CBN_DIV_GAIN_TAG2 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVCENTRAL_CBN_DIV_SHIFT_TAG2 : 5;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_CBN_MODE_TAG2 : 2;
		unsigned int rsv_26 : 2;
		unsigned int CAMSVCENTRAL_CBN_EN_TAG2 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FH_SPARE_TAG2 0x2D8
union CAMSVCENTRAL_FH_SPARE_TAG2 {
	struct {
		unsigned int CAMSVCENTRAL_FH_SPARE_TAG2 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_TAG2 0x2DC
union CAMSVCENTRAL_IRQ_CTL_TAG2 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG2_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG2_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG2_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG2_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG2_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG2_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG2_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG2_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG2_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG2_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG2_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG2_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG2_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG2_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG2_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DMA_SLICE_DONE_TAG2_EVENT_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_TAG2 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_TAG2 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_TAG2 0x2E0
union CAMSVCENTRAL_STATUS_EN_TAG2 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG2_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_TAG2 0x2E4
union CAMSVCENTRAL_STATUS_TAG2 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG2 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG2 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG2 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG2 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG2 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG2 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_TAG2 0x2E8
union CAMSVCENTRAL_CCU_STATUS_EN_TAG2 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_CCU_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG2_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG2_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_TAG2 0x2EC
union CAMSVCENTRAL_CCU_STATUS_TAG2 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_CCU_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG2 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG2 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG2 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG2 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG2 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG2 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG2 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_INT_EXP0_TAG2 0x2F0
union CAMSVCENTRAL_INT_EXP0_TAG2 {
	struct {
		unsigned int CAMSVCENTRAL_INT_LINENO_EXP0_TAG2 : 16;
		unsigned int CAMSVCENTRAL_INT_PXLNO_EXP0_TAG2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_INT_EXP1_TAG2 0x2F4
union CAMSVCENTRAL_INT_EXP1_TAG2 {
	struct {
		unsigned int CAMSVCENTRAL_INT_LINENO_EXP1_TAG2 : 16;
		unsigned int CAMSVCENTRAL_INT_PXLNO_EXP1_TAG2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_INT_EXP2_TAG2 0x2F8
union CAMSVCENTRAL_INT_EXP2_TAG2 {
	struct {
		unsigned int CAMSVCENTRAL_INT_LINENO_EXP2_TAG2 : 16;
		unsigned int CAMSVCENTRAL_INT_PXLNO_EXP2_TAG2 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_TIME_STAMP_MSB1 0x2FC
union CAMSVCENTRAL_TIME_STAMP_MSB1 {
	struct {
		unsigned int CAMSVCENTRAL_TIME_STAMP_MSB1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_TIME_STAMP1 0x300
union CAMSVCENTRAL_TIME_STAMP1 {
	struct {
		unsigned int CAMSVCENTRAL_TIME_STAMP1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_DONE_TIMER1 0x304
union CAMSVCENTRAL_DONE_TIMER1 {
	struct {
		unsigned int CAMSVCENTRAL_DONE_TIMER1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SLICE_TAG2 0x308
union CAMSVCENTRAL_SLICE_TAG2 {
	struct {
		unsigned int CAMSVCENTRAL_SLICE_LINE_N_TAG2 : 16;
		unsigned int CAMSVCENTRAL_SLICE_CNT_EN_TAG2 : 1;
		unsigned int rsv_17 : 3;
		unsigned int CAMSVCENTRAL_SLICE_MAGIC_TAG2 : 1;
		unsigned int CAMSVCENTRAL_FRAME_MAGIC_TAG2 : 1;
		unsigned int rsv_22 : 10;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_C20_TAG2 0x30C
union CAMSVCENTRAL_C20_TAG2 {
	struct {
		unsigned int CAMSVCENTRAL_C20_EN_TAG2 : 1;
		unsigned int CAMSVCENTRAL_C20_FILT_EN_TAG2 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_C20_ADDR_START_TAG2 : 11;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_YSKIP_TAG2 0x310
union CAMSVCENTRAL_YSKIP_TAG2 {
	struct {
		unsigned int CAMSVCENTRAL_YSKIP_EN_TAG2 : 1;
		unsigned int rsv_1 : 3;
		unsigned int CAMSVCENTRAL_YSKIP_PERIOD_TAG2 : 3;
		unsigned int rsv_7 : 1;
		unsigned int CAMSVCENTRAL_YSKIP_VALID_N_TAG2 : 3;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_YSKIP_CATCH_LINE_TAG2 : 8;
		unsigned int rsv_20 : 12;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC0_TAG3 0x320
union CAMSVCENTRAL_FBC0_TAG3 {
	struct {
		unsigned int rsv_0 : 7;
		unsigned int CAMSVCENTRAL_RCNT_INC_TAG3 : 1;
		unsigned int CAMSVCENTRAL_FBC_RESET_TAG3 : 1;
		unsigned int rsv_9 : 3;
		unsigned int CAMSVCENTRAL_FBC_LOCK_EN_TAG3 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_FBC_SUB_EN_TAG3 : 1;
		unsigned int CAMSVCENTRAL_FBC_EN_TAG3 : 1;
		unsigned int CAMSVCENTRAL_FBC_VALID_NUM_TAG3 : 8;
		unsigned int CAMSVCENTRAL_FBC_SUB_RATIO_TAG3 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC1_TAG3 0x324
union CAMSVCENTRAL_FBC1_TAG3 {
	struct {
		unsigned int CAMSVCENTRAL_RCNT_TAG3 : 8;
		unsigned int CAMSVCENTRAL_WCNT_TAG3 : 8;
		unsigned int CAMSVCENTRAL_FBC_CNT_TAG3 : 4;
		unsigned int rsv_20 : 5;
		unsigned int CAMSVCENTRAL_DROP_CNT_TAG3 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_PXL_TAG3 0x328
union CAMSVCENTRAL_GRAB_PXL_TAG3 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_S_TAG3 : 16;
		unsigned int CAMSVCENTRAL_PXL_E_TAG3 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_LIN_TAG3 0x32C
union CAMSVCENTRAL_GRAB_LIN_TAG3 {
	struct {
		unsigned int CAMSVCENTRAL_LIN_S_TAG3 : 16;
		unsigned int CAMSVCENTRAL_LIN_E_TAG3 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_ST_TAG3 0x330
union CAMSVCENTRAL_VF_ST_TAG3 {
	struct {
		unsigned int CAMSVCENTRAL_SYN_VF_DATA_EN_TAG3 : 1;
		unsigned int CAMSVCENTRAL_OUT_RDY_TAG3 : 1;
		unsigned int CAMSVCENTRAL_OUT_REQ_TAG3 : 1;
		unsigned int rsv_3 : 5;
		unsigned int CAMSVCENTRAL_CAM_CS_TAG3 : 6;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVCENTRAL_CAM_FRM_CNT_TAG3 : 8;
		unsigned int CAMSVCENTRAL_CAM_TOTAL_FRM_CNT_TAG3 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FORMAT_TAG3 0x334
union CAMSVCENTRAL_FORMAT_TAG3 {
	struct {
		unsigned int CAMSVCENTRAL_FMT_TAG3 : 5;
		unsigned int rsv_5 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MODE_TAG3 : 1;
		unsigned int CAMSVCENTRAL_MQE_MODE_TAG3 : 4;
		unsigned int CAMSVCENTRAL_MQE_EN_TAG3 : 1;
		unsigned int rsv_12 : 1;
		unsigned int CAMSVCENTRAL_YUV_U2S_DIS_TAG3 : 1;
		unsigned int CAMSVCENTRAL_DATA_SWAP_TAG3 : 2;
		unsigned int CAMSVCENTRAL_UFE_CODE_MODE_TAG3 : 2;
		unsigned int CAMSVCENTRAL_UFE_CELL_MODE_TAG3 : 2;
		unsigned int CAMSVCENTRAL_UFE_IS_LUMA_TAG3 : 1;
		unsigned int CAMSVCENTRAL_UFE_HIGH_BIT_MODE_TAG3 : 1;
		unsigned int rsv_22 : 2;
		unsigned int CAMSVCENTRAL_UFE_FORCE_PCM_TAG3 : 1;
		unsigned int CAMSVCENTRAL_UFE_TCCT_BYP_TAG3 : 1;
		unsigned int CAMSVCENTRAL_UFE_EN_TAG3 : 1;
		unsigned int CAMSVCENTRAL_QBN_RATIO_TAG3 : 2;
		unsigned int CAMSVCENTRAL_QBN_MODE_TAG3 : 2;
		unsigned int CAMSVCENTRAL_QBN_EN_TAG3 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG3 0x338
union CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG3 {
	struct {
		unsigned int CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG3 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CONFG_TAG3 0x33C
union CAMSVCENTRAL_CONFG_TAG3 {
	struct {
		unsigned int CAMSVCENTRAL_SMI_N_CFG_TAG3 : 3;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVCENTRAL_YUV420_EN_TAG3 : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_FH_EN_TAG3 : 1;
		unsigned int rsv_9 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MSB_EN_TAG3 : 1;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_MONO_BIN4_EN_TAG3 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_DUALIMG_EN_TAG3 : 1;
		unsigned int rsv_15 : 1;
		unsigned int CAMSVCENTRAL_UFO_1D_EN_TAG3 : 1;
		unsigned int rsv_17 : 1;
		unsigned int CAMSVCENTRAL_DISPATCH_SLB_EN_TAG3 : 1;
		unsigned int rsv_19 : 1;
		unsigned int CAMSVCENTRAL_PDP_EN_TAG3 : 1;
		unsigned int rsv_21 : 1;
		unsigned int CAMSVCENTRAL_TWIN_EN_TAG3 : 1;
		unsigned int CAMSVCENTRAL_TRIPLE_EN_TAG3 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_LEN_TAG3 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_IMG_TAG3 : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_PXL_SPLIT_TAG3 0x340
union CAMSVCENTRAL_PXL_SPLIT_TAG3 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_SPLIT_M1_TAG3 : 16;
		unsigned int CAMSVCENTRAL_PXL_SPLIT_M2_TAG3 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CBN_TAG3 0x344
union CAMSVCENTRAL_CBN_TAG3 {
	struct {
		unsigned int CAMSVCENTRAL_CBN_DIV_GAIN_TAG3 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVCENTRAL_CBN_DIV_SHIFT_TAG3 : 5;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_CBN_MODE_TAG3 : 2;
		unsigned int rsv_26 : 2;
		unsigned int CAMSVCENTRAL_CBN_EN_TAG3 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FH_SPARE_TAG3 0x348
union CAMSVCENTRAL_FH_SPARE_TAG3 {
	struct {
		unsigned int CAMSVCENTRAL_FH_SPARE_TAG3 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_TAG3 0x34C
union CAMSVCENTRAL_IRQ_CTL_TAG3 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG3_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG3_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG3_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG3_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG3_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG3_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG3_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG3_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG3_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG3_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG3_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG3_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG3_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG3_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG3_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DMA_SLICE_DONE_TAG3_EVENT_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_TAG3 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_TAG3 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_TAG3 0x350
union CAMSVCENTRAL_STATUS_EN_TAG3 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG3_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_TAG3 0x354
union CAMSVCENTRAL_STATUS_TAG3 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG3 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG3 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG3 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG3 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG3 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG3 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_TAG3 0x358
union CAMSVCENTRAL_CCU_STATUS_EN_TAG3 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_CCU_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG3_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG3_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_TAG3 0x35C
union CAMSVCENTRAL_CCU_STATUS_TAG3 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_CCU_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG3 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG3 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG3 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG3 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG3 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG3 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG3 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_INT_EXP0_TAG3 0x360
union CAMSVCENTRAL_INT_EXP0_TAG3 {
	struct {
		unsigned int CAMSVCENTRAL_INT_LINENO_EXP0_TAG3 : 16;
		unsigned int CAMSVCENTRAL_INT_PXLNO_EXP0_TAG3 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_INT_EXP1_TAG3 0x364
union CAMSVCENTRAL_INT_EXP1_TAG3 {
	struct {
		unsigned int CAMSVCENTRAL_INT_LINENO_EXP1_TAG3 : 16;
		unsigned int CAMSVCENTRAL_INT_PXLNO_EXP1_TAG3 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_INT_EXP2_TAG3 0x368
union CAMSVCENTRAL_INT_EXP2_TAG3 {
	struct {
		unsigned int CAMSVCENTRAL_INT_LINENO_EXP2_TAG3 : 16;
		unsigned int CAMSVCENTRAL_INT_PXLNO_EXP2_TAG3 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_TIME_STAMP_MSB2 0x36C
union CAMSVCENTRAL_TIME_STAMP_MSB2 {
	struct {
		unsigned int CAMSVCENTRAL_TIME_STAMP_MSB2 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_TIME_STAMP2 0x370
union CAMSVCENTRAL_TIME_STAMP2 {
	struct {
		unsigned int CAMSVCENTRAL_TIME_STAMP2 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_DONE_TIMER2 0x374
union CAMSVCENTRAL_DONE_TIMER2 {
	struct {
		unsigned int CAMSVCENTRAL_DONE_TIMER2 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SLICE_TAG3 0x378
union CAMSVCENTRAL_SLICE_TAG3 {
	struct {
		unsigned int CAMSVCENTRAL_SLICE_LINE_N_TAG3 : 16;
		unsigned int CAMSVCENTRAL_SLICE_CNT_EN_TAG3 : 1;
		unsigned int rsv_17 : 3;
		unsigned int CAMSVCENTRAL_SLICE_MAGIC_TAG3 : 1;
		unsigned int CAMSVCENTRAL_FRAME_MAGIC_TAG3 : 1;
		unsigned int rsv_22 : 10;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_C20_TAG3 0x37C
union CAMSVCENTRAL_C20_TAG3 {
	struct {
		unsigned int CAMSVCENTRAL_C20_EN_TAG3 : 1;
		unsigned int CAMSVCENTRAL_C20_FILT_EN_TAG3 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_C20_ADDR_START_TAG3 : 11;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_YSKIP_TAG3 0x380
union CAMSVCENTRAL_YSKIP_TAG3 {
	struct {
		unsigned int CAMSVCENTRAL_YSKIP_EN_TAG3 : 1;
		unsigned int rsv_1 : 3;
		unsigned int CAMSVCENTRAL_YSKIP_PERIOD_TAG3 : 3;
		unsigned int rsv_7 : 1;
		unsigned int CAMSVCENTRAL_YSKIP_VALID_N_TAG3 : 3;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_YSKIP_CATCH_LINE_TAG3 : 8;
		unsigned int rsv_20 : 12;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC0_TAG4 0x390
union CAMSVCENTRAL_FBC0_TAG4 {
	struct {
		unsigned int rsv_0 : 7;
		unsigned int CAMSVCENTRAL_RCNT_INC_TAG4 : 1;
		unsigned int CAMSVCENTRAL_FBC_RESET_TAG4 : 1;
		unsigned int rsv_9 : 3;
		unsigned int CAMSVCENTRAL_FBC_LOCK_EN_TAG4 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_FBC_SUB_EN_TAG4 : 1;
		unsigned int CAMSVCENTRAL_FBC_EN_TAG4 : 1;
		unsigned int CAMSVCENTRAL_FBC_VALID_NUM_TAG4 : 8;
		unsigned int CAMSVCENTRAL_FBC_SUB_RATIO_TAG4 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC1_TAG4 0x394
union CAMSVCENTRAL_FBC1_TAG4 {
	struct {
		unsigned int CAMSVCENTRAL_RCNT_TAG4 : 8;
		unsigned int CAMSVCENTRAL_WCNT_TAG4 : 8;
		unsigned int CAMSVCENTRAL_FBC_CNT_TAG4 : 4;
		unsigned int rsv_20 : 5;
		unsigned int CAMSVCENTRAL_DROP_CNT_TAG4 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_PXL_TAG4 0x398
union CAMSVCENTRAL_GRAB_PXL_TAG4 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_S_TAG4 : 16;
		unsigned int CAMSVCENTRAL_PXL_E_TAG4 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_LIN_TAG4 0x39C
union CAMSVCENTRAL_GRAB_LIN_TAG4 {
	struct {
		unsigned int CAMSVCENTRAL_LIN_S_TAG4 : 16;
		unsigned int CAMSVCENTRAL_LIN_E_TAG4 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_ST_TAG4 0x3A0
union CAMSVCENTRAL_VF_ST_TAG4 {
	struct {
		unsigned int CAMSVCENTRAL_SYN_VF_DATA_EN_TAG4 : 1;
		unsigned int CAMSVCENTRAL_OUT_RDY_TAG4 : 1;
		unsigned int CAMSVCENTRAL_OUT_REQ_TAG4 : 1;
		unsigned int rsv_3 : 5;
		unsigned int CAMSVCENTRAL_CAM_CS_TAG4 : 6;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVCENTRAL_CAM_FRM_CNT_TAG4 : 8;
		unsigned int CAMSVCENTRAL_CAM_TOTAL_FRM_CNT_TAG4 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FORMAT_TAG4 0x3A4
union CAMSVCENTRAL_FORMAT_TAG4 {
	struct {
		unsigned int CAMSVCENTRAL_FMT_TAG4 : 5;
		unsigned int rsv_5 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MODE_TAG4 : 1;
		unsigned int CAMSVCENTRAL_MQE_MODE_TAG4 : 4;
		unsigned int CAMSVCENTRAL_MQE_EN_TAG4 : 1;
		unsigned int rsv_12 : 1;
		unsigned int CAMSVCENTRAL_YUV_U2S_DIS_TAG4 : 1;
		unsigned int CAMSVCENTRAL_DATA_SWAP_TAG4 : 2;
		unsigned int CAMSVCENTRAL_UFE_CODE_MODE_TAG4 : 2;
		unsigned int CAMSVCENTRAL_UFE_CELL_MODE_TAG4 : 2;
		unsigned int CAMSVCENTRAL_UFE_IS_LUMA_TAG4 : 1;
		unsigned int CAMSVCENTRAL_UFE_HIGH_BIT_MODE_TAG4 : 1;
		unsigned int rsv_22 : 2;
		unsigned int CAMSVCENTRAL_UFE_FORCE_PCM_TAG4 : 1;
		unsigned int CAMSVCENTRAL_UFE_TCCT_BYP_TAG4 : 1;
		unsigned int CAMSVCENTRAL_UFE_EN_TAG4 : 1;
		unsigned int CAMSVCENTRAL_QBN_RATIO_TAG4 : 2;
		unsigned int CAMSVCENTRAL_QBN_MODE_TAG4 : 2;
		unsigned int CAMSVCENTRAL_QBN_EN_TAG4 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG4 0x3A8
union CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG4 {
	struct {
		unsigned int CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG4 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CONFG_TAG4 0x3AC
union CAMSVCENTRAL_CONFG_TAG4 {
	struct {
		unsigned int CAMSVCENTRAL_SMI_N_CFG_TAG4 : 3;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVCENTRAL_YUV420_EN_TAG4 : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_FH_EN_TAG4 : 1;
		unsigned int rsv_9 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MSB_EN_TAG4 : 1;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_MONO_BIN4_EN_TAG4 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_DUALIMG_EN_TAG4 : 1;
		unsigned int rsv_15 : 1;
		unsigned int CAMSVCENTRAL_UFO_1D_EN_TAG4 : 1;
		unsigned int rsv_17 : 1;
		unsigned int CAMSVCENTRAL_DISPATCH_SLB_EN_TAG4 : 1;
		unsigned int rsv_19 : 1;
		unsigned int CAMSVCENTRAL_PDP_EN_TAG4 : 1;
		unsigned int rsv_21 : 1;
		unsigned int CAMSVCENTRAL_TWIN_EN_TAG4 : 1;
		unsigned int rsv_23 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_LEN_TAG4 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_IMG_TAG4 : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_PXL_SPLIT_TAG4 0x3B0
union CAMSVCENTRAL_PXL_SPLIT_TAG4 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_SPLIT_M1_TAG4 : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CBN_TAG4 0x3B4
union CAMSVCENTRAL_CBN_TAG4 {
	struct {
		unsigned int CAMSVCENTRAL_CBN_DIV_GAIN_TAG4 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVCENTRAL_CBN_DIV_SHIFT_TAG4 : 5;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_CBN_MODE_TAG4 : 2;
		unsigned int rsv_26 : 2;
		unsigned int CAMSVCENTRAL_CBN_EN_TAG4 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FH_SPARE_TAG4 0x3B8
union CAMSVCENTRAL_FH_SPARE_TAG4 {
	struct {
		unsigned int CAMSVCENTRAL_FH_SPARE_TAG4 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_TAG4 0x3BC
union CAMSVCENTRAL_IRQ_CTL_TAG4 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG4_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG4_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG4_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG4_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG4_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG4_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG4_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG4_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG4_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG4_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG4_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG4_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG4_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG4_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG4_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DMA_SLICE_DONE_TAG4_EVENT_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_TAG4 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_TAG4 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_TAG4 0x3C0
union CAMSVCENTRAL_STATUS_EN_TAG4 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG4_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_TAG4 0x3C4
union CAMSVCENTRAL_STATUS_TAG4 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG4 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG4 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG4 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG4 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG4 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG4 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_TAG4 0x3C8
union CAMSVCENTRAL_CCU_STATUS_EN_TAG4 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_CCU_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG4_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG4_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_TAG4 0x3CC
union CAMSVCENTRAL_CCU_STATUS_TAG4 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_CCU_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG4 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG4 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG4 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG4 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG4 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG4 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG4 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_INT_EXP0_TAG4 0x3D0
union CAMSVCENTRAL_INT_EXP0_TAG4 {
	struct {
		unsigned int CAMSVCENTRAL_INT_LINENO_EXP0_TAG4 : 16;
		unsigned int CAMSVCENTRAL_INT_PXLNO_EXP0_TAG4 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_INT_EXP1_TAG4 0x3D4
union CAMSVCENTRAL_INT_EXP1_TAG4 {
	struct {
		unsigned int CAMSVCENTRAL_INT_LINENO_EXP1_TAG4 : 16;
		unsigned int CAMSVCENTRAL_INT_PXLNO_EXP1_TAG4 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_INT_EXP2_TAG4 0x3D8
union CAMSVCENTRAL_INT_EXP2_TAG4 {
	struct {
		unsigned int CAMSVCENTRAL_INT_LINENO_EXP2_TAG4 : 16;
		unsigned int CAMSVCENTRAL_INT_PXLNO_EXP2_TAG4 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_TIME_STAMP_MSB3 0x3DC
union CAMSVCENTRAL_TIME_STAMP_MSB3 {
	struct {
		unsigned int CAMSVCENTRAL_TIME_STAMP_MSB3 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_TIME_STAMP3 0x3E0
union CAMSVCENTRAL_TIME_STAMP3 {
	struct {
		unsigned int CAMSVCENTRAL_TIME_STAMP3 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_DONE_TIMER3 0x3E4
union CAMSVCENTRAL_DONE_TIMER3 {
	struct {
		unsigned int CAMSVCENTRAL_DONE_TIMER3 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SLICE_TAG4 0x3E8
union CAMSVCENTRAL_SLICE_TAG4 {
	struct {
		unsigned int CAMSVCENTRAL_SLICE_LINE_N_TAG4 : 16;
		unsigned int CAMSVCENTRAL_SLICE_CNT_EN_TAG4 : 1;
		unsigned int rsv_17 : 3;
		unsigned int CAMSVCENTRAL_SLICE_MAGIC_TAG4 : 1;
		unsigned int CAMSVCENTRAL_FRAME_MAGIC_TAG4 : 1;
		unsigned int rsv_22 : 10;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_C20_TAG4 0x3EC
union CAMSVCENTRAL_C20_TAG4 {
	struct {
		unsigned int CAMSVCENTRAL_C20_EN_TAG4 : 1;
		unsigned int CAMSVCENTRAL_C20_FILT_EN_TAG4 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_C20_ADDR_START_TAG4 : 11;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_YSKIP_TAG4 0x3F0
union CAMSVCENTRAL_YSKIP_TAG4 {
	struct {
		unsigned int CAMSVCENTRAL_YSKIP_EN_TAG4 : 1;
		unsigned int rsv_1 : 3;
		unsigned int CAMSVCENTRAL_YSKIP_PERIOD_TAG4 : 3;
		unsigned int rsv_7 : 1;
		unsigned int CAMSVCENTRAL_YSKIP_VALID_N_TAG4 : 3;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_YSKIP_CATCH_LINE_TAG4 : 8;
		unsigned int rsv_20 : 12;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC0_TAG5 0x400
union CAMSVCENTRAL_FBC0_TAG5 {
	struct {
		unsigned int rsv_0 : 7;
		unsigned int CAMSVCENTRAL_RCNT_INC_TAG5 : 1;
		unsigned int CAMSVCENTRAL_FBC_RESET_TAG5 : 1;
		unsigned int rsv_9 : 3;
		unsigned int CAMSVCENTRAL_FBC_LOCK_EN_TAG5 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_FBC_SUB_EN_TAG5 : 1;
		unsigned int CAMSVCENTRAL_FBC_EN_TAG5 : 1;
		unsigned int CAMSVCENTRAL_FBC_VALID_NUM_TAG5 : 8;
		unsigned int CAMSVCENTRAL_FBC_SUB_RATIO_TAG5 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC1_TAG5 0x404
union CAMSVCENTRAL_FBC1_TAG5 {
	struct {
		unsigned int CAMSVCENTRAL_RCNT_TAG5 : 8;
		unsigned int CAMSVCENTRAL_WCNT_TAG5 : 8;
		unsigned int CAMSVCENTRAL_FBC_CNT_TAG5 : 4;
		unsigned int rsv_20 : 5;
		unsigned int CAMSVCENTRAL_DROP_CNT_TAG5 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_PXL_TAG5 0x408
union CAMSVCENTRAL_GRAB_PXL_TAG5 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_S_TAG5 : 16;
		unsigned int CAMSVCENTRAL_PXL_E_TAG5 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_LIN_TAG5 0x40C
union CAMSVCENTRAL_GRAB_LIN_TAG5 {
	struct {
		unsigned int CAMSVCENTRAL_LIN_S_TAG5 : 16;
		unsigned int CAMSVCENTRAL_LIN_E_TAG5 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_ST_TAG5 0x410
union CAMSVCENTRAL_VF_ST_TAG5 {
	struct {
		unsigned int CAMSVCENTRAL_SYN_VF_DATA_EN_TAG5 : 1;
		unsigned int CAMSVCENTRAL_OUT_RDY_TAG5 : 1;
		unsigned int CAMSVCENTRAL_OUT_REQ_TAG5 : 1;
		unsigned int rsv_3 : 5;
		unsigned int CAMSVCENTRAL_CAM_CS_TAG5 : 6;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVCENTRAL_CAM_FRM_CNT_TAG5 : 8;
		unsigned int CAMSVCENTRAL_CAM_TOTAL_FRM_CNT_TAG5 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FORMAT_TAG5 0x414
union CAMSVCENTRAL_FORMAT_TAG5 {
	struct {
		unsigned int CAMSVCENTRAL_FMT_TAG5 : 5;
		unsigned int rsv_5 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MODE_TAG5 : 1;
		unsigned int CAMSVCENTRAL_MQE_MODE_TAG5 : 4;
		unsigned int CAMSVCENTRAL_MQE_EN_TAG5 : 1;
		unsigned int rsv_12 : 1;
		unsigned int CAMSVCENTRAL_YUV_U2S_DIS_TAG5 : 1;
		unsigned int CAMSVCENTRAL_DATA_SWAP_TAG5 : 2;
		unsigned int CAMSVCENTRAL_UFE_CODE_MODE_TAG5 : 2;
		unsigned int CAMSVCENTRAL_UFE_CELL_MODE_TAG5 : 2;
		unsigned int CAMSVCENTRAL_UFE_IS_LUMA_TAG5 : 1;
		unsigned int CAMSVCENTRAL_UFE_HIGH_BIT_MODE_TAG5 : 1;
		unsigned int rsv_22 : 2;
		unsigned int CAMSVCENTRAL_UFE_FORCE_PCM_TAG5 : 1;
		unsigned int CAMSVCENTRAL_UFE_TCCT_BYP_TAG5 : 1;
		unsigned int CAMSVCENTRAL_UFE_EN_TAG5 : 1;
		unsigned int CAMSVCENTRAL_QBN_RATIO_TAG5 : 2;
		unsigned int CAMSVCENTRAL_QBN_MODE_TAG5 : 2;
		unsigned int CAMSVCENTRAL_QBN_EN_TAG5 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG5 0x418
union CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG5 {
	struct {
		unsigned int CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG5 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CONFG_TAG5 0x41C
union CAMSVCENTRAL_CONFG_TAG5 {
	struct {
		unsigned int CAMSVCENTRAL_SMI_N_CFG_TAG5 : 3;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVCENTRAL_YUV420_EN_TAG5 : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_FH_EN_TAG5 : 1;
		unsigned int rsv_9 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MSB_EN_TAG5 : 1;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_MONO_BIN4_EN_TAG5 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_DUALIMG_EN_TAG5 : 1;
		unsigned int rsv_15 : 1;
		unsigned int CAMSVCENTRAL_UFO_1D_EN_TAG5 : 1;
		unsigned int rsv_17 : 1;
		unsigned int CAMSVCENTRAL_DISPATCH_SLB_EN_TAG5 : 1;
		unsigned int rsv_19 : 1;
		unsigned int CAMSVCENTRAL_PDP_EN_TAG5 : 1;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_DMA_EN_LEN_TAG5 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_IMG_TAG5 : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CBN_TAG5 0x424
union CAMSVCENTRAL_CBN_TAG5 {
	struct {
		unsigned int CAMSVCENTRAL_CBN_DIV_GAIN_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVCENTRAL_CBN_DIV_SHIFT_TAG5 : 5;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_CBN_MODE_TAG5 : 2;
		unsigned int rsv_26 : 2;
		unsigned int CAMSVCENTRAL_CBN_EN_TAG5 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FH_SPARE_TAG5 0x428
union CAMSVCENTRAL_FH_SPARE_TAG5 {
	struct {
		unsigned int CAMSVCENTRAL_FH_SPARE_TAG5 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_TAG5 0x42C
union CAMSVCENTRAL_IRQ_CTL_TAG5 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG5_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG5_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG5_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG5_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG5_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG5_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG5_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG5_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG5_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG5_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG5_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG5_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG5_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG5_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG5_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DMA_SLICE_DONE_TAG5_EVENT_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_TAG5 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_TAG5 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_TAG5 0x430
union CAMSVCENTRAL_STATUS_EN_TAG5 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG5_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_TAG5 0x434
union CAMSVCENTRAL_STATUS_TAG5 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG5 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG5 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG5 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG5 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG5 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG5 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_TAG5 0x438
union CAMSVCENTRAL_CCU_STATUS_EN_TAG5 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_CCU_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG5_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG5_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_TAG5 0x43C
union CAMSVCENTRAL_CCU_STATUS_TAG5 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_CCU_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG5 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG5 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG5 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG5 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG5 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG5 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG5 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SLICE_TAG5 0x458
union CAMSVCENTRAL_SLICE_TAG5 {
	struct {
		unsigned int CAMSVCENTRAL_SLICE_LINE_N_TAG5 : 16;
		unsigned int CAMSVCENTRAL_SLICE_CNT_EN_TAG5 : 1;
		unsigned int rsv_17 : 15;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_C20_TAG5 0x45C
union CAMSVCENTRAL_C20_TAG5 {
	struct {
		unsigned int CAMSVCENTRAL_C20_EN_TAG5 : 1;
		unsigned int CAMSVCENTRAL_C20_FILT_EN_TAG5 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_C20_ADDR_START_TAG5 : 11;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC0_TAG6 0x470
union CAMSVCENTRAL_FBC0_TAG6 {
	struct {
		unsigned int rsv_0 : 7;
		unsigned int CAMSVCENTRAL_RCNT_INC_TAG6 : 1;
		unsigned int CAMSVCENTRAL_FBC_RESET_TAG6 : 1;
		unsigned int rsv_9 : 3;
		unsigned int CAMSVCENTRAL_FBC_LOCK_EN_TAG6 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_FBC_SUB_EN_TAG6 : 1;
		unsigned int CAMSVCENTRAL_FBC_EN_TAG6 : 1;
		unsigned int CAMSVCENTRAL_FBC_VALID_NUM_TAG6 : 8;
		unsigned int CAMSVCENTRAL_FBC_SUB_RATIO_TAG6 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC1_TAG6 0x474
union CAMSVCENTRAL_FBC1_TAG6 {
	struct {
		unsigned int CAMSVCENTRAL_RCNT_TAG6 : 8;
		unsigned int CAMSVCENTRAL_WCNT_TAG6 : 8;
		unsigned int CAMSVCENTRAL_FBC_CNT_TAG6 : 4;
		unsigned int rsv_20 : 5;
		unsigned int CAMSVCENTRAL_DROP_CNT_TAG6 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_PXL_TAG6 0x478
union CAMSVCENTRAL_GRAB_PXL_TAG6 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_S_TAG6 : 16;
		unsigned int CAMSVCENTRAL_PXL_E_TAG6 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_LIN_TAG6 0x47C
union CAMSVCENTRAL_GRAB_LIN_TAG6 {
	struct {
		unsigned int CAMSVCENTRAL_LIN_S_TAG6 : 16;
		unsigned int CAMSVCENTRAL_LIN_E_TAG6 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_ST_TAG6 0x480
union CAMSVCENTRAL_VF_ST_TAG6 {
	struct {
		unsigned int CAMSVCENTRAL_SYN_VF_DATA_EN_TAG6 : 1;
		unsigned int CAMSVCENTRAL_OUT_RDY_TAG6 : 1;
		unsigned int CAMSVCENTRAL_OUT_REQ_TAG6 : 1;
		unsigned int rsv_3 : 5;
		unsigned int CAMSVCENTRAL_CAM_CS_TAG6 : 6;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVCENTRAL_CAM_FRM_CNT_TAG6 : 8;
		unsigned int CAMSVCENTRAL_CAM_TOTAL_FRM_CNT_TAG6 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FORMAT_TAG6 0x484
union CAMSVCENTRAL_FORMAT_TAG6 {
	struct {
		unsigned int CAMSVCENTRAL_FMT_TAG6 : 5;
		unsigned int rsv_5 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MODE_TAG6 : 1;
		unsigned int CAMSVCENTRAL_MQE_MODE_TAG6 : 4;
		unsigned int CAMSVCENTRAL_MQE_EN_TAG6 : 1;
		unsigned int rsv_12 : 1;
		unsigned int CAMSVCENTRAL_YUV_U2S_DIS_TAG6 : 1;
		unsigned int CAMSVCENTRAL_DATA_SWAP_TAG6 : 2;
		unsigned int CAMSVCENTRAL_UFE_CODE_MODE_TAG6 : 2;
		unsigned int CAMSVCENTRAL_UFE_CELL_MODE_TAG6 : 2;
		unsigned int CAMSVCENTRAL_UFE_IS_LUMA_TAG6 : 1;
		unsigned int CAMSVCENTRAL_UFE_HIGH_BIT_MODE_TAG6 : 1;
		unsigned int rsv_22 : 2;
		unsigned int CAMSVCENTRAL_UFE_FORCE_PCM_TAG6 : 1;
		unsigned int CAMSVCENTRAL_UFE_TCCT_BYP_TAG6 : 1;
		unsigned int CAMSVCENTRAL_UFE_EN_TAG6 : 1;
		unsigned int CAMSVCENTRAL_QBN_RATIO_TAG6 : 2;
		unsigned int CAMSVCENTRAL_QBN_MODE_TAG6 : 2;
		unsigned int CAMSVCENTRAL_QBN_EN_TAG6 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG6 0x488
union CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG6 {
	struct {
		unsigned int CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG6 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CONFG_TAG6 0x48C
union CAMSVCENTRAL_CONFG_TAG6 {
	struct {
		unsigned int CAMSVCENTRAL_SMI_N_CFG_TAG6 : 3;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVCENTRAL_YUV420_EN_TAG6 : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_FH_EN_TAG6 : 1;
		unsigned int rsv_9 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MSB_EN_TAG6 : 1;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_MONO_BIN4_EN_TAG6 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_DUALIMG_EN_TAG6 : 1;
		unsigned int rsv_15 : 1;
		unsigned int CAMSVCENTRAL_UFO_1D_EN_TAG6 : 1;
		unsigned int rsv_17 : 1;
		unsigned int CAMSVCENTRAL_DISPATCH_SLB_EN_TAG6 : 1;
		unsigned int rsv_19 : 1;
		unsigned int CAMSVCENTRAL_PDP_EN_TAG6 : 1;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_DMA_EN_LEN_TAG6 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_IMG_TAG6 : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CBN_TAG6 0x494
union CAMSVCENTRAL_CBN_TAG6 {
	struct {
		unsigned int CAMSVCENTRAL_CBN_DIV_GAIN_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVCENTRAL_CBN_DIV_SHIFT_TAG6 : 5;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_CBN_MODE_TAG6 : 2;
		unsigned int rsv_26 : 2;
		unsigned int CAMSVCENTRAL_CBN_EN_TAG6 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FH_SPARE_TAG6 0x498
union CAMSVCENTRAL_FH_SPARE_TAG6 {
	struct {
		unsigned int CAMSVCENTRAL_FH_SPARE_TAG6 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_TAG6 0x49C
union CAMSVCENTRAL_IRQ_CTL_TAG6 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG6_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG6_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG6_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG6_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG6_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG6_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG6_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG6_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG6_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG6_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG6_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG6_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG6_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG6_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG6_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DMA_SLICE_DONE_TAG6_EVENT_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_TAG6 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_TAG6 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_TAG6 0x4A0
union CAMSVCENTRAL_STATUS_EN_TAG6 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG6_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_TAG6 0x4A4
union CAMSVCENTRAL_STATUS_TAG6 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG6 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG6 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG6 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG6 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG6 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG6 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_TAG6 0x4A8
union CAMSVCENTRAL_CCU_STATUS_EN_TAG6 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_CCU_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG6_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG6_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_TAG6 0x4AC
union CAMSVCENTRAL_CCU_STATUS_TAG6 {
	struct {
		unsigned int rsv_0 : 13;
		unsigned int CAMSVCENTRAL_SLICE_DONE_CCU_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG6 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG6 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG6 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG6 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG6 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG6 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG6 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SLICE_TAG6 0x4C8
union CAMSVCENTRAL_SLICE_TAG6 {
	struct {
		unsigned int CAMSVCENTRAL_SLICE_LINE_N_TAG6 : 16;
		unsigned int CAMSVCENTRAL_SLICE_CNT_EN_TAG6 : 1;
		unsigned int rsv_17 : 15;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_C20_TAG6 0x4CC
union CAMSVCENTRAL_C20_TAG6 {
	struct {
		unsigned int CAMSVCENTRAL_C20_EN_TAG6 : 1;
		unsigned int CAMSVCENTRAL_C20_FILT_EN_TAG6 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_C20_ADDR_START_TAG6 : 11;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC0_TAG7 0x4E0
union CAMSVCENTRAL_FBC0_TAG7 {
	struct {
		unsigned int rsv_0 : 7;
		unsigned int CAMSVCENTRAL_RCNT_INC_TAG7 : 1;
		unsigned int CAMSVCENTRAL_FBC_RESET_TAG7 : 1;
		unsigned int rsv_9 : 3;
		unsigned int CAMSVCENTRAL_FBC_LOCK_EN_TAG7 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_FBC_SUB_EN_TAG7 : 1;
		unsigned int CAMSVCENTRAL_FBC_EN_TAG7 : 1;
		unsigned int CAMSVCENTRAL_FBC_VALID_NUM_TAG7 : 8;
		unsigned int CAMSVCENTRAL_FBC_SUB_RATIO_TAG7 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC1_TAG7 0x4E4
union CAMSVCENTRAL_FBC1_TAG7 {
	struct {
		unsigned int CAMSVCENTRAL_RCNT_TAG7 : 8;
		unsigned int CAMSVCENTRAL_WCNT_TAG7 : 8;
		unsigned int CAMSVCENTRAL_FBC_CNT_TAG7 : 4;
		unsigned int rsv_20 : 5;
		unsigned int CAMSVCENTRAL_DROP_CNT_TAG7 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_PXL_TAG7 0x4E8
union CAMSVCENTRAL_GRAB_PXL_TAG7 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_S_TAG7 : 16;
		unsigned int CAMSVCENTRAL_PXL_E_TAG7 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_LIN_TAG7 0x4EC
union CAMSVCENTRAL_GRAB_LIN_TAG7 {
	struct {
		unsigned int CAMSVCENTRAL_LIN_S_TAG7 : 16;
		unsigned int CAMSVCENTRAL_LIN_E_TAG7 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_ST_TAG7 0x4F0
union CAMSVCENTRAL_VF_ST_TAG7 {
	struct {
		unsigned int CAMSVCENTRAL_SYN_VF_DATA_EN_TAG7 : 1;
		unsigned int CAMSVCENTRAL_OUT_RDY_TAG7 : 1;
		unsigned int CAMSVCENTRAL_OUT_REQ_TAG7 : 1;
		unsigned int rsv_3 : 5;
		unsigned int CAMSVCENTRAL_CAM_CS_TAG7 : 6;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVCENTRAL_CAM_FRM_CNT_TAG7 : 8;
		unsigned int CAMSVCENTRAL_CAM_TOTAL_FRM_CNT_TAG7 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FORMAT_TAG7 0x4F4
union CAMSVCENTRAL_FORMAT_TAG7 {
	struct {
		unsigned int CAMSVCENTRAL_FMT_TAG7 : 5;
		unsigned int rsv_5 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MODE_TAG7 : 1;
		unsigned int CAMSVCENTRAL_MQE_MODE_TAG7 : 4;
		unsigned int CAMSVCENTRAL_MQE_EN_TAG7 : 1;
		unsigned int rsv_12 : 1;
		unsigned int CAMSVCENTRAL_YUV_U2S_DIS_TAG7 : 1;
		unsigned int CAMSVCENTRAL_DATA_SWAP_TAG7 : 2;
		unsigned int CAMSVCENTRAL_UFE_CODE_MODE_TAG7 : 2;
		unsigned int CAMSVCENTRAL_UFE_CELL_MODE_TAG7 : 2;
		unsigned int CAMSVCENTRAL_UFE_IS_LUMA_TAG7 : 1;
		unsigned int CAMSVCENTRAL_UFE_HIGH_BIT_MODE_TAG7 : 1;
		unsigned int rsv_22 : 2;
		unsigned int CAMSVCENTRAL_UFE_FORCE_PCM_TAG7 : 1;
		unsigned int CAMSVCENTRAL_UFE_TCCT_BYP_TAG7 : 1;
		unsigned int CAMSVCENTRAL_UFE_EN_TAG7 : 1;
		unsigned int CAMSVCENTRAL_QBN_RATIO_TAG7 : 2;
		unsigned int CAMSVCENTRAL_QBN_MODE_TAG7 : 2;
		unsigned int CAMSVCENTRAL_QBN_EN_TAG7 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG7 0x4F8
union CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG7 {
	struct {
		unsigned int CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG7 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CONFG_TAG7 0x4FC
union CAMSVCENTRAL_CONFG_TAG7 {
	struct {
		unsigned int CAMSVCENTRAL_SMI_N_CFG_TAG7 : 3;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVCENTRAL_YUV420_EN_TAG7 : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_FH_EN_TAG7 : 1;
		unsigned int rsv_9 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MSB_EN_TAG7 : 1;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_MONO_BIN4_EN_TAG7 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_DUALIMG_EN_TAG7 : 1;
		unsigned int rsv_15 : 1;
		unsigned int CAMSVCENTRAL_UFO_1D_EN_TAG7 : 1;
		unsigned int rsv_17 : 1;
		unsigned int CAMSVCENTRAL_DISPATCH_SLB_EN_TAG7 : 1;
		unsigned int rsv_19 : 1;
		unsigned int CAMSVCENTRAL_PDP_EN_TAG7 : 1;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_DMA_EN_LEN_TAG7 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_IMG_TAG7 : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CBN_TAG7 0x504
union CAMSVCENTRAL_CBN_TAG7 {
	struct {
		unsigned int CAMSVCENTRAL_CBN_DIV_GAIN_TAG7 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVCENTRAL_CBN_DIV_SHIFT_TAG7 : 5;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_CBN_MODE_TAG7 : 2;
		unsigned int rsv_26 : 2;
		unsigned int CAMSVCENTRAL_CBN_EN_TAG7 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FH_SPARE_TAG7 0x508
union CAMSVCENTRAL_FH_SPARE_TAG7 {
	struct {
		unsigned int CAMSVCENTRAL_FH_SPARE_TAG7 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_TAG7 0x50C
union CAMSVCENTRAL_IRQ_CTL_TAG7 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG7_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG7_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG7_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG7_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG7_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG7_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG7_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG7_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG7_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG7_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG7_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG7_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG7_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG7_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG7_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DMA_SLICE_DONE_TAG7_EVENT_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_TAG7 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_TAG7 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_TAG7 0x510
union CAMSVCENTRAL_STATUS_EN_TAG7 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG7_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_TAG7 0x514
union CAMSVCENTRAL_STATUS_TAG7 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG7 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG7 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG7 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG7 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG7 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG7 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG7 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG7 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG7 : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG7 : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG7 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG7 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG7 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG7 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG7 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_TAG7 0x518
union CAMSVCENTRAL_CCU_STATUS_EN_TAG7 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG7_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG7_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_TAG7 0x51C
union CAMSVCENTRAL_CCU_STATUS_TAG7 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG7 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG7 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG7 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG7 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG7 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG7 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG7 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG7 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG7 : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG7 : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG7 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG7 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG7 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG7 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG7 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_C20_TAG7 0x53C
union CAMSVCENTRAL_C20_TAG7 {
	struct {
		unsigned int CAMSVCENTRAL_C20_EN_TAG7 : 1;
		unsigned int CAMSVCENTRAL_C20_FILT_EN_TAG7 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_C20_ADDR_START_TAG7 : 11;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC0_TAG8 0x550
union CAMSVCENTRAL_FBC0_TAG8 {
	struct {
		unsigned int rsv_0 : 7;
		unsigned int CAMSVCENTRAL_RCNT_INC_TAG8 : 1;
		unsigned int CAMSVCENTRAL_FBC_RESET_TAG8 : 1;
		unsigned int rsv_9 : 3;
		unsigned int CAMSVCENTRAL_FBC_LOCK_EN_TAG8 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_FBC_SUB_EN_TAG8 : 1;
		unsigned int CAMSVCENTRAL_FBC_EN_TAG8 : 1;
		unsigned int CAMSVCENTRAL_FBC_VALID_NUM_TAG8 : 8;
		unsigned int CAMSVCENTRAL_FBC_SUB_RATIO_TAG8 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC1_TAG8 0x554
union CAMSVCENTRAL_FBC1_TAG8 {
	struct {
		unsigned int CAMSVCENTRAL_RCNT_TAG8 : 8;
		unsigned int CAMSVCENTRAL_WCNT_TAG8 : 8;
		unsigned int CAMSVCENTRAL_FBC_CNT_TAG8 : 4;
		unsigned int rsv_20 : 5;
		unsigned int CAMSVCENTRAL_DROP_CNT_TAG8 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_PXL_TAG8 0x558
union CAMSVCENTRAL_GRAB_PXL_TAG8 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_S_TAG8 : 16;
		unsigned int CAMSVCENTRAL_PXL_E_TAG8 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_LIN_TAG8 0x55C
union CAMSVCENTRAL_GRAB_LIN_TAG8 {
	struct {
		unsigned int CAMSVCENTRAL_LIN_S_TAG8 : 16;
		unsigned int CAMSVCENTRAL_LIN_E_TAG8 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_ST_TAG8 0x560
union CAMSVCENTRAL_VF_ST_TAG8 {
	struct {
		unsigned int CAMSVCENTRAL_SYN_VF_DATA_EN_TAG8 : 1;
		unsigned int CAMSVCENTRAL_OUT_RDY_TAG8 : 1;
		unsigned int CAMSVCENTRAL_OUT_REQ_TAG8 : 1;
		unsigned int rsv_3 : 5;
		unsigned int CAMSVCENTRAL_CAM_CS_TAG8 : 6;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVCENTRAL_CAM_FRM_CNT_TAG8 : 8;
		unsigned int CAMSVCENTRAL_CAM_TOTAL_FRM_CNT_TAG8 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FORMAT_TAG8 0x564
union CAMSVCENTRAL_FORMAT_TAG8 {
	struct {
		unsigned int CAMSVCENTRAL_FMT_TAG8 : 5;
		unsigned int rsv_5 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MODE_TAG8 : 1;
		unsigned int CAMSVCENTRAL_MQE_MODE_TAG8 : 4;
		unsigned int CAMSVCENTRAL_MQE_EN_TAG8 : 1;
		unsigned int rsv_12 : 1;
		unsigned int CAMSVCENTRAL_YUV_U2S_DIS_TAG8 : 1;
		unsigned int CAMSVCENTRAL_DATA_SWAP_TAG8 : 2;
		unsigned int CAMSVCENTRAL_UFE_CODE_MODE_TAG8 : 2;
		unsigned int CAMSVCENTRAL_UFE_CELL_MODE_TAG8 : 2;
		unsigned int CAMSVCENTRAL_UFE_IS_LUMA_TAG8 : 1;
		unsigned int CAMSVCENTRAL_UFE_HIGH_BIT_MODE_TAG8 : 1;
		unsigned int rsv_22 : 2;
		unsigned int CAMSVCENTRAL_UFE_FORCE_PCM_TAG8 : 1;
		unsigned int CAMSVCENTRAL_UFE_TCCT_BYP_TAG8 : 1;
		unsigned int CAMSVCENTRAL_UFE_EN_TAG8 : 1;
		unsigned int CAMSVCENTRAL_QBN_RATIO_TAG8 : 2;
		unsigned int CAMSVCENTRAL_QBN_MODE_TAG8 : 2;
		unsigned int CAMSVCENTRAL_QBN_EN_TAG8 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG8 0x568
union CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG8 {
	struct {
		unsigned int CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG8 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CONFG_TAG8 0x56C
union CAMSVCENTRAL_CONFG_TAG8 {
	struct {
		unsigned int CAMSVCENTRAL_SMI_N_CFG_TAG8 : 3;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVCENTRAL_YUV420_EN_TAG8 : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_FH_EN_TAG8 : 1;
		unsigned int rsv_9 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MSB_EN_TAG8 : 1;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_MONO_BIN4_EN_TAG8 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_DUALIMG_EN_TAG8 : 1;
		unsigned int rsv_15 : 1;
		unsigned int CAMSVCENTRAL_UFO_1D_EN_TAG8 : 1;
		unsigned int rsv_17 : 1;
		unsigned int CAMSVCENTRAL_DISPATCH_SLB_EN_TAG8 : 1;
		unsigned int rsv_19 : 1;
		unsigned int CAMSVCENTRAL_PDP_EN_TAG8 : 1;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_DMA_EN_LEN_TAG8 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_IMG_TAG8 : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CBN_TAG8 0x574
union CAMSVCENTRAL_CBN_TAG8 {
	struct {
		unsigned int CAMSVCENTRAL_CBN_DIV_GAIN_TAG8 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVCENTRAL_CBN_DIV_SHIFT_TAG8 : 5;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_CBN_MODE_TAG8 : 2;
		unsigned int rsv_26 : 2;
		unsigned int CAMSVCENTRAL_CBN_EN_TAG8 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FH_SPARE_TAG8 0x578
union CAMSVCENTRAL_FH_SPARE_TAG8 {
	struct {
		unsigned int CAMSVCENTRAL_FH_SPARE_TAG8 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_TAG8 0x57C
union CAMSVCENTRAL_IRQ_CTL_TAG8 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG8_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG8_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG8_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG8_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG8_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG8_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG8_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG8_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG8_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG8_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG8_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG8_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG8_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG8_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG8_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DMA_SLICE_DONE_TAG8_EVENT_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_TAG8 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_TAG8 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_TAG8 0x580
union CAMSVCENTRAL_STATUS_EN_TAG8 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG8_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_TAG8 0x584
union CAMSVCENTRAL_STATUS_TAG8 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG8 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG8 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG8 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG8 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG8 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG8 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG8 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG8 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG8 : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG8 : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG8 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG8 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG8 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG8 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG8 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_TAG8 0x588
union CAMSVCENTRAL_CCU_STATUS_EN_TAG8 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG8_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG8_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_TAG8 0x58C
union CAMSVCENTRAL_CCU_STATUS_TAG8 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG8 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG8 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG8 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG8 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG8 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG8 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG8 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG8 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG8 : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG8 : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG8 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG8 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG8 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG8 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG8 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_C20_TAG8 0x5AC
union CAMSVCENTRAL_C20_TAG8 {
	struct {
		unsigned int CAMSVCENTRAL_C20_EN_TAG8 : 1;
		unsigned int CAMSVCENTRAL_C20_FILT_EN_TAG8 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_C20_ADDR_START_TAG8 : 11;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC0_TAG9 0x5C0
union CAMSVCENTRAL_FBC0_TAG9 {
	struct {
		unsigned int rsv_0 : 7;
		unsigned int CAMSVCENTRAL_RCNT_INC_TAG9 : 1;
		unsigned int CAMSVCENTRAL_FBC_RESET_TAG9 : 1;
		unsigned int rsv_9 : 3;
		unsigned int CAMSVCENTRAL_FBC_LOCK_EN_TAG9 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_FBC_SUB_EN_TAG9 : 1;
		unsigned int CAMSVCENTRAL_FBC_EN_TAG9 : 1;
		unsigned int CAMSVCENTRAL_FBC_VALID_NUM_TAG9 : 8;
		unsigned int CAMSVCENTRAL_FBC_SUB_RATIO_TAG9 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC1_TAG9 0x5C4
union CAMSVCENTRAL_FBC1_TAG9 {
	struct {
		unsigned int CAMSVCENTRAL_RCNT_TAG9 : 8;
		unsigned int CAMSVCENTRAL_WCNT_TAG9 : 8;
		unsigned int CAMSVCENTRAL_FBC_CNT_TAG9 : 4;
		unsigned int rsv_20 : 5;
		unsigned int CAMSVCENTRAL_DROP_CNT_TAG9 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_PXL_TAG9 0x5C8
union CAMSVCENTRAL_GRAB_PXL_TAG9 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_S_TAG9 : 16;
		unsigned int CAMSVCENTRAL_PXL_E_TAG9 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_LIN_TAG9 0x5CC
union CAMSVCENTRAL_GRAB_LIN_TAG9 {
	struct {
		unsigned int CAMSVCENTRAL_LIN_S_TAG9 : 16;
		unsigned int CAMSVCENTRAL_LIN_E_TAG9 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_ST_TAG9 0x5D0
union CAMSVCENTRAL_VF_ST_TAG9 {
	struct {
		unsigned int CAMSVCENTRAL_SYN_VF_DATA_EN_TAG9 : 1;
		unsigned int CAMSVCENTRAL_OUT_RDY_TAG9 : 1;
		unsigned int CAMSVCENTRAL_OUT_REQ_TAG9 : 1;
		unsigned int rsv_3 : 5;
		unsigned int CAMSVCENTRAL_CAM_CS_TAG9 : 6;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVCENTRAL_CAM_FRM_CNT_TAG9 : 8;
		unsigned int CAMSVCENTRAL_CAM_TOTAL_FRM_CNT_TAG9 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FORMAT_TAG9 0x5D4
union CAMSVCENTRAL_FORMAT_TAG9 {
	struct {
		unsigned int CAMSVCENTRAL_FMT_TAG9 : 5;
		unsigned int rsv_5 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MODE_TAG9 : 1;
		unsigned int CAMSVCENTRAL_MQE_MODE_TAG9 : 4;
		unsigned int CAMSVCENTRAL_MQE_EN_TAG9 : 1;
		unsigned int rsv_12 : 1;
		unsigned int CAMSVCENTRAL_YUV_U2S_DIS_TAG9 : 1;
		unsigned int CAMSVCENTRAL_DATA_SWAP_TAG9 : 2;
		unsigned int CAMSVCENTRAL_UFE_CODE_MODE_TAG9 : 2;
		unsigned int CAMSVCENTRAL_UFE_CELL_MODE_TAG9 : 2;
		unsigned int CAMSVCENTRAL_UFE_IS_LUMA_TAG9 : 1;
		unsigned int CAMSVCENTRAL_UFE_HIGH_BIT_MODE_TAG9 : 1;
		unsigned int rsv_22 : 2;
		unsigned int CAMSVCENTRAL_UFE_FORCE_PCM_TAG9 : 1;
		unsigned int CAMSVCENTRAL_UFE_TCCT_BYP_TAG9 : 1;
		unsigned int CAMSVCENTRAL_UFE_EN_TAG9 : 1;
		unsigned int CAMSVCENTRAL_QBN_RATIO_TAG9 : 2;
		unsigned int CAMSVCENTRAL_QBN_MODE_TAG9 : 2;
		unsigned int CAMSVCENTRAL_QBN_EN_TAG9 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG9 0x5D8
union CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG9 {
	struct {
		unsigned int CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG9 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CONFG_TAG9 0x5DC
union CAMSVCENTRAL_CONFG_TAG9 {
	struct {
		unsigned int CAMSVCENTRAL_SMI_N_CFG_TAG9 : 3;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVCENTRAL_YUV420_EN_TAG9 : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_FH_EN_TAG9 : 1;
		unsigned int rsv_9 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MSB_EN_TAG9 : 1;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_MONO_BIN4_EN_TAG9 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_DUALIMG_EN_TAG9 : 1;
		unsigned int rsv_15 : 1;
		unsigned int CAMSVCENTRAL_UFO_1D_EN_TAG9 : 1;
		unsigned int rsv_17 : 1;
		unsigned int CAMSVCENTRAL_DISPATCH_SLB_EN_TAG9 : 1;
		unsigned int rsv_19 : 1;
		unsigned int CAMSVCENTRAL_PDP_EN_TAG9 : 1;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_DMA_EN_LEN_TAG9 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_IMG_TAG9 : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CBN_TAG9 0x5E4
union CAMSVCENTRAL_CBN_TAG9 {
	struct {
		unsigned int CAMSVCENTRAL_CBN_DIV_GAIN_TAG9 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVCENTRAL_CBN_DIV_SHIFT_TAG9 : 5;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_CBN_MODE_TAG9 : 2;
		unsigned int rsv_26 : 2;
		unsigned int CAMSVCENTRAL_CBN_EN_TAG9 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FH_SPARE_TAG9 0x5E8
union CAMSVCENTRAL_FH_SPARE_TAG9 {
	struct {
		unsigned int CAMSVCENTRAL_FH_SPARE_TAG9 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_TAG9 0x5EC
union CAMSVCENTRAL_IRQ_CTL_TAG9 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG9_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG9_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG9_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG9_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG9_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG9_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG9_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG9_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG9_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG9_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG9_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG9_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG9_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG9_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG9_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DMA_SLICE_DONE_TAG9_EVENT_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_TAG9 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_TAG9 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_TAG9 0x5F0
union CAMSVCENTRAL_STATUS_EN_TAG9 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG9_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_TAG9 0x5F4
union CAMSVCENTRAL_STATUS_TAG9 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG9 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG9 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG9 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG9 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG9 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG9 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG9 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG9 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG9 : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG9 : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG9 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG9 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG9 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG9 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG9 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_TAG9 0x5F8
union CAMSVCENTRAL_CCU_STATUS_EN_TAG9 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG9_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG9_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_TAG9 0x5FC
union CAMSVCENTRAL_CCU_STATUS_TAG9 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG9 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG9 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG9 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG9 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG9 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG9 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG9 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG9 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG9 : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG9 : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG9 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG9 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG9 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG9 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG9 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_C20_TAG9 0x61C
union CAMSVCENTRAL_C20_TAG9 {
	struct {
		unsigned int CAMSVCENTRAL_C20_EN_TAG9 : 1;
		unsigned int CAMSVCENTRAL_C20_FILT_EN_TAG9 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_C20_ADDR_START_TAG9 : 11;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC0_TAG10 0x630
union CAMSVCENTRAL_FBC0_TAG10 {
	struct {
		unsigned int rsv_0 : 7;
		unsigned int CAMSVCENTRAL_RCNT_INC_TAG10 : 1;
		unsigned int CAMSVCENTRAL_FBC_RESET_TAG10 : 1;
		unsigned int rsv_9 : 3;
		unsigned int CAMSVCENTRAL_FBC_LOCK_EN_TAG10 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_FBC_SUB_EN_TAG10 : 1;
		unsigned int CAMSVCENTRAL_FBC_EN_TAG10 : 1;
		unsigned int CAMSVCENTRAL_FBC_VALID_NUM_TAG10 : 8;
		unsigned int CAMSVCENTRAL_FBC_SUB_RATIO_TAG10 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC1_TAG10 0x634
union CAMSVCENTRAL_FBC1_TAG10 {
	struct {
		unsigned int CAMSVCENTRAL_RCNT_TAG10 : 8;
		unsigned int CAMSVCENTRAL_WCNT_TAG10 : 8;
		unsigned int CAMSVCENTRAL_FBC_CNT_TAG10 : 4;
		unsigned int rsv_20 : 5;
		unsigned int CAMSVCENTRAL_DROP_CNT_TAG10 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_PXL_TAG10 0x638
union CAMSVCENTRAL_GRAB_PXL_TAG10 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_S_TAG10 : 16;
		unsigned int CAMSVCENTRAL_PXL_E_TAG10 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_LIN_TAG10 0x63C
union CAMSVCENTRAL_GRAB_LIN_TAG10 {
	struct {
		unsigned int CAMSVCENTRAL_LIN_S_TAG10 : 16;
		unsigned int CAMSVCENTRAL_LIN_E_TAG10 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_ST_TAG10 0x640
union CAMSVCENTRAL_VF_ST_TAG10 {
	struct {
		unsigned int CAMSVCENTRAL_SYN_VF_DATA_EN_TAG10 : 1;
		unsigned int CAMSVCENTRAL_OUT_RDY_TAG10 : 1;
		unsigned int CAMSVCENTRAL_OUT_REQ_TAG10 : 1;
		unsigned int rsv_3 : 5;
		unsigned int CAMSVCENTRAL_CAM_CS_TAG10 : 6;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVCENTRAL_CAM_FRM_CNT_TAG10 : 8;
		unsigned int CAMSVCENTRAL_CAM_TOTAL_FRM_CNT_TAG10 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FORMAT_TAG10 0x644
union CAMSVCENTRAL_FORMAT_TAG10 {
	struct {
		unsigned int CAMSVCENTRAL_FMT_TAG10 : 5;
		unsigned int rsv_5 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MODE_TAG10 : 1;
		unsigned int CAMSVCENTRAL_MQE_MODE_TAG10 : 4;
		unsigned int CAMSVCENTRAL_MQE_EN_TAG10 : 1;
		unsigned int rsv_12 : 1;
		unsigned int CAMSVCENTRAL_YUV_U2S_DIS_TAG10 : 1;
		unsigned int CAMSVCENTRAL_DATA_SWAP_TAG10 : 2;
		unsigned int CAMSVCENTRAL_UFE_CODE_MODE_TAG10 : 2;
		unsigned int CAMSVCENTRAL_UFE_CELL_MODE_TAG10 : 2;
		unsigned int CAMSVCENTRAL_UFE_IS_LUMA_TAG10 : 1;
		unsigned int CAMSVCENTRAL_UFE_HIGH_BIT_MODE_TAG10 : 1;
		unsigned int rsv_22 : 2;
		unsigned int CAMSVCENTRAL_UFE_FORCE_PCM_TAG10 : 1;
		unsigned int CAMSVCENTRAL_UFE_TCCT_BYP_TAG10 : 1;
		unsigned int CAMSVCENTRAL_UFE_EN_TAG10 : 1;
		unsigned int CAMSVCENTRAL_QBN_RATIO_TAG10 : 2;
		unsigned int CAMSVCENTRAL_QBN_MODE_TAG10 : 2;
		unsigned int CAMSVCENTRAL_QBN_EN_TAG10 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG10 0x648
union CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG10 {
	struct {
		unsigned int CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG10 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CONFG_TAG10 0x64C
union CAMSVCENTRAL_CONFG_TAG10 {
	struct {
		unsigned int CAMSVCENTRAL_SMI_N_CFG_TAG10 : 3;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVCENTRAL_YUV420_EN_TAG10 : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_FH_EN_TAG10 : 1;
		unsigned int rsv_9 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MSB_EN_TAG10 : 1;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_MONO_BIN4_EN_TAG10 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_DUALIMG_EN_TAG10 : 1;
		unsigned int rsv_15 : 1;
		unsigned int CAMSVCENTRAL_UFO_1D_EN_TAG10 : 1;
		unsigned int rsv_17 : 1;
		unsigned int CAMSVCENTRAL_DISPATCH_SLB_EN_TAG10 : 1;
		unsigned int rsv_19 : 1;
		unsigned int CAMSVCENTRAL_PDP_EN_TAG10 : 1;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_DMA_EN_LEN_TAG10 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_IMG_TAG10 : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CBN_TAG10 0x654
union CAMSVCENTRAL_CBN_TAG10 {
	struct {
		unsigned int CAMSVCENTRAL_CBN_DIV_GAIN_TAG10 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVCENTRAL_CBN_DIV_SHIFT_TAG10 : 5;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_CBN_MODE_TAG10 : 2;
		unsigned int rsv_26 : 2;
		unsigned int CAMSVCENTRAL_CBN_EN_TAG10 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FH_SPARE_TAG10 0x658
union CAMSVCENTRAL_FH_SPARE_TAG10 {
	struct {
		unsigned int CAMSVCENTRAL_FH_SPARE_TAG10 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_TAG10 0x65C
union CAMSVCENTRAL_IRQ_CTL_TAG10 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG10_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG10_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG10_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG10_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG10_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG10_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG10_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG10_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG10_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG10_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG10_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG10_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG10_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG10_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG10_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DMA_SLICE_DONE_TAG10_EVENT_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_TAG10 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_TAG10 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_TAG10 0x660
union CAMSVCENTRAL_STATUS_EN_TAG10 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG10_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_TAG10 0x664
union CAMSVCENTRAL_STATUS_TAG10 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG10 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG10 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG10 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG10 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG10 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG10 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG10 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG10 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG10 : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG10 : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG10 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG10 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG10 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG10 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG10 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_TAG10 0x668
union CAMSVCENTRAL_CCU_STATUS_EN_TAG10 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG10_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG10_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_TAG10 0x66C
union CAMSVCENTRAL_CCU_STATUS_TAG10 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG10 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG10 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG10 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG10 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG10 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG10 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG10 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG10 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG10 : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG10 : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG10 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG10 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG10 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG10 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG10 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_C20_TAG10 0x68C
union CAMSVCENTRAL_C20_TAG10 {
	struct {
		unsigned int CAMSVCENTRAL_C20_EN_TAG10 : 1;
		unsigned int CAMSVCENTRAL_C20_FILT_EN_TAG10 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_C20_ADDR_START_TAG10 : 11;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC0_TAG11 0x6A0
union CAMSVCENTRAL_FBC0_TAG11 {
	struct {
		unsigned int rsv_0 : 7;
		unsigned int CAMSVCENTRAL_RCNT_INC_TAG11 : 1;
		unsigned int CAMSVCENTRAL_FBC_RESET_TAG11 : 1;
		unsigned int rsv_9 : 3;
		unsigned int CAMSVCENTRAL_FBC_LOCK_EN_TAG11 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_FBC_SUB_EN_TAG11 : 1;
		unsigned int CAMSVCENTRAL_FBC_EN_TAG11 : 1;
		unsigned int CAMSVCENTRAL_FBC_VALID_NUM_TAG11 : 8;
		unsigned int CAMSVCENTRAL_FBC_SUB_RATIO_TAG11 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC1_TAG11 0x6A4
union CAMSVCENTRAL_FBC1_TAG11 {
	struct {
		unsigned int CAMSVCENTRAL_RCNT_TAG11 : 8;
		unsigned int CAMSVCENTRAL_WCNT_TAG11 : 8;
		unsigned int CAMSVCENTRAL_FBC_CNT_TAG11 : 4;
		unsigned int rsv_20 : 5;
		unsigned int CAMSVCENTRAL_DROP_CNT_TAG11 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_PXL_TAG11 0x6A8
union CAMSVCENTRAL_GRAB_PXL_TAG11 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_S_TAG11 : 16;
		unsigned int CAMSVCENTRAL_PXL_E_TAG11 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_LIN_TAG11 0x6AC
union CAMSVCENTRAL_GRAB_LIN_TAG11 {
	struct {
		unsigned int CAMSVCENTRAL_LIN_S_TAG11 : 16;
		unsigned int CAMSVCENTRAL_LIN_E_TAG11 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_ST_TAG11 0x6B0
union CAMSVCENTRAL_VF_ST_TAG11 {
	struct {
		unsigned int CAMSVCENTRAL_SYN_VF_DATA_EN_TAG11 : 1;
		unsigned int CAMSVCENTRAL_OUT_RDY_TAG11 : 1;
		unsigned int CAMSVCENTRAL_OUT_REQ_TAG11 : 1;
		unsigned int rsv_3 : 5;
		unsigned int CAMSVCENTRAL_CAM_CS_TAG11 : 6;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVCENTRAL_CAM_FRM_CNT_TAG11 : 8;
		unsigned int CAMSVCENTRAL_CAM_TOTAL_FRM_CNT_TAG11 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FORMAT_TAG11 0x6B4
union CAMSVCENTRAL_FORMAT_TAG11 {
	struct {
		unsigned int CAMSVCENTRAL_FMT_TAG11 : 5;
		unsigned int rsv_5 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MODE_TAG11 : 1;
		unsigned int CAMSVCENTRAL_MQE_MODE_TAG11 : 4;
		unsigned int CAMSVCENTRAL_MQE_EN_TAG11 : 1;
		unsigned int rsv_12 : 1;
		unsigned int CAMSVCENTRAL_YUV_U2S_DIS_TAG11 : 1;
		unsigned int CAMSVCENTRAL_DATA_SWAP_TAG11 : 2;
		unsigned int CAMSVCENTRAL_UFE_CODE_MODE_TAG11 : 2;
		unsigned int CAMSVCENTRAL_UFE_CELL_MODE_TAG11 : 2;
		unsigned int CAMSVCENTRAL_UFE_IS_LUMA_TAG11 : 1;
		unsigned int CAMSVCENTRAL_UFE_HIGH_BIT_MODE_TAG11 : 1;
		unsigned int rsv_22 : 2;
		unsigned int CAMSVCENTRAL_UFE_FORCE_PCM_TAG11 : 1;
		unsigned int CAMSVCENTRAL_UFE_TCCT_BYP_TAG11 : 1;
		unsigned int CAMSVCENTRAL_UFE_EN_TAG11 : 1;
		unsigned int CAMSVCENTRAL_QBN_RATIO_TAG11 : 2;
		unsigned int CAMSVCENTRAL_QBN_MODE_TAG11 : 2;
		unsigned int CAMSVCENTRAL_QBN_EN_TAG11 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG11 0x6B8
union CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG11 {
	struct {
		unsigned int CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG11 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CONFG_TAG11 0x6BC
union CAMSVCENTRAL_CONFG_TAG11 {
	struct {
		unsigned int CAMSVCENTRAL_SMI_N_CFG_TAG11 : 3;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVCENTRAL_YUV420_EN_TAG11 : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_FH_EN_TAG11 : 1;
		unsigned int rsv_9 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MSB_EN_TAG11 : 1;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_MONO_BIN4_EN_TAG11 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_DUALIMG_EN_TAG11 : 1;
		unsigned int rsv_15 : 1;
		unsigned int CAMSVCENTRAL_UFO_1D_EN_TAG11 : 1;
		unsigned int rsv_17 : 1;
		unsigned int CAMSVCENTRAL_DISPATCH_SLB_EN_TAG11 : 1;
		unsigned int rsv_19 : 1;
		unsigned int CAMSVCENTRAL_PDP_EN_TAG11 : 1;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_DMA_EN_LEN_TAG11 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_IMG_TAG11 : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CBN_TAG11 0x6C4
union CAMSVCENTRAL_CBN_TAG11 {
	struct {
		unsigned int CAMSVCENTRAL_CBN_DIV_GAIN_TAG11 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVCENTRAL_CBN_DIV_SHIFT_TAG11 : 5;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_CBN_MODE_TAG11 : 2;
		unsigned int rsv_26 : 2;
		unsigned int CAMSVCENTRAL_CBN_EN_TAG11 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FH_SPARE_TAG11 0x6C8
union CAMSVCENTRAL_FH_SPARE_TAG11 {
	struct {
		unsigned int CAMSVCENTRAL_FH_SPARE_TAG11 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_TAG11 0x6CC
union CAMSVCENTRAL_IRQ_CTL_TAG11 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG11_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG11_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG11_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG11_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG11_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG11_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG11_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG11_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG11_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG11_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG11_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG11_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG11_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG11_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG11_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DMA_SLICE_DONE_TAG11_EVENT_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_TAG11 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_TAG11 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_TAG11 0x6D0
union CAMSVCENTRAL_STATUS_EN_TAG11 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG11_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_TAG11 0x6D4
union CAMSVCENTRAL_STATUS_TAG11 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG11 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG11 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG11 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG11 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG11 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG11 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG11 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG11 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG11 : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG11 : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG11 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG11 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG11 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG11 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG11 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_TAG11 0x6D8
union CAMSVCENTRAL_CCU_STATUS_EN_TAG11 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG11_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG11_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_TAG11 0x6DC
union CAMSVCENTRAL_CCU_STATUS_TAG11 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG11 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG11 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG11 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG11 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG11 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG11 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG11 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG11 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG11 : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG11 : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG11 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG11 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG11 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG11 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG11 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_C20_TAG11 0x6FC
union CAMSVCENTRAL_C20_TAG11 {
	struct {
		unsigned int CAMSVCENTRAL_C20_EN_TAG11 : 1;
		unsigned int CAMSVCENTRAL_C20_FILT_EN_TAG11 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_C20_ADDR_START_TAG11 : 11;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC0_TAG12 0x710
union CAMSVCENTRAL_FBC0_TAG12 {
	struct {
		unsigned int rsv_0 : 7;
		unsigned int CAMSVCENTRAL_RCNT_INC_TAG12 : 1;
		unsigned int CAMSVCENTRAL_FBC_RESET_TAG12 : 1;
		unsigned int rsv_9 : 3;
		unsigned int CAMSVCENTRAL_FBC_LOCK_EN_TAG12 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_FBC_SUB_EN_TAG12 : 1;
		unsigned int CAMSVCENTRAL_FBC_EN_TAG12 : 1;
		unsigned int CAMSVCENTRAL_FBC_VALID_NUM_TAG12 : 8;
		unsigned int CAMSVCENTRAL_FBC_SUB_RATIO_TAG12 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC1_TAG12 0x714
union CAMSVCENTRAL_FBC1_TAG12 {
	struct {
		unsigned int CAMSVCENTRAL_RCNT_TAG12 : 8;
		unsigned int CAMSVCENTRAL_WCNT_TAG12 : 8;
		unsigned int CAMSVCENTRAL_FBC_CNT_TAG12 : 4;
		unsigned int rsv_20 : 5;
		unsigned int CAMSVCENTRAL_DROP_CNT_TAG12 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_PXL_TAG12 0x718
union CAMSVCENTRAL_GRAB_PXL_TAG12 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_S_TAG12 : 16;
		unsigned int CAMSVCENTRAL_PXL_E_TAG12 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_LIN_TAG12 0x71C
union CAMSVCENTRAL_GRAB_LIN_TAG12 {
	struct {
		unsigned int CAMSVCENTRAL_LIN_S_TAG12 : 16;
		unsigned int CAMSVCENTRAL_LIN_E_TAG12 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_ST_TAG12 0x720
union CAMSVCENTRAL_VF_ST_TAG12 {
	struct {
		unsigned int CAMSVCENTRAL_SYN_VF_DATA_EN_TAG12 : 1;
		unsigned int CAMSVCENTRAL_OUT_RDY_TAG12 : 1;
		unsigned int CAMSVCENTRAL_OUT_REQ_TAG12 : 1;
		unsigned int rsv_3 : 5;
		unsigned int CAMSVCENTRAL_CAM_CS_TAG12 : 6;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVCENTRAL_CAM_FRM_CNT_TAG12 : 8;
		unsigned int CAMSVCENTRAL_CAM_TOTAL_FRM_CNT_TAG12 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FORMAT_TAG12 0x724
union CAMSVCENTRAL_FORMAT_TAG12 {
	struct {
		unsigned int CAMSVCENTRAL_FMT_TAG12 : 5;
		unsigned int rsv_5 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MODE_TAG12 : 1;
		unsigned int CAMSVCENTRAL_MQE_MODE_TAG12 : 4;
		unsigned int CAMSVCENTRAL_MQE_EN_TAG12 : 1;
		unsigned int rsv_12 : 1;
		unsigned int CAMSVCENTRAL_YUV_U2S_DIS_TAG12 : 1;
		unsigned int CAMSVCENTRAL_DATA_SWAP_TAG12 : 2;
		unsigned int CAMSVCENTRAL_UFE_CODE_MODE_TAG12 : 2;
		unsigned int CAMSVCENTRAL_UFE_CELL_MODE_TAG12 : 2;
		unsigned int CAMSVCENTRAL_UFE_IS_LUMA_TAG12 : 1;
		unsigned int CAMSVCENTRAL_UFE_HIGH_BIT_MODE_TAG12 : 1;
		unsigned int rsv_22 : 2;
		unsigned int CAMSVCENTRAL_UFE_FORCE_PCM_TAG12 : 1;
		unsigned int CAMSVCENTRAL_UFE_TCCT_BYP_TAG12 : 1;
		unsigned int CAMSVCENTRAL_UFE_EN_TAG12 : 1;
		unsigned int CAMSVCENTRAL_QBN_RATIO_TAG12 : 2;
		unsigned int CAMSVCENTRAL_QBN_MODE_TAG12 : 2;
		unsigned int CAMSVCENTRAL_QBN_EN_TAG12 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG12 0x728
union CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG12 {
	struct {
		unsigned int CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG12 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CONFG_TAG12 0x72C
union CAMSVCENTRAL_CONFG_TAG12 {
	struct {
		unsigned int CAMSVCENTRAL_SMI_N_CFG_TAG12 : 3;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVCENTRAL_YUV420_EN_TAG12 : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_FH_EN_TAG12 : 1;
		unsigned int rsv_9 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MSB_EN_TAG12 : 1;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_MONO_BIN4_EN_TAG12 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_DUALIMG_EN_TAG12 : 1;
		unsigned int rsv_15 : 1;
		unsigned int CAMSVCENTRAL_UFO_1D_EN_TAG12 : 1;
		unsigned int rsv_17 : 1;
		unsigned int CAMSVCENTRAL_DISPATCH_SLB_EN_TAG12 : 1;
		unsigned int rsv_19 : 1;
		unsigned int CAMSVCENTRAL_PDP_EN_TAG12 : 1;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_DMA_EN_LEN_TAG12 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_IMG_TAG12 : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CBN_TAG12 0x734
union CAMSVCENTRAL_CBN_TAG12 {
	struct {
		unsigned int CAMSVCENTRAL_CBN_DIV_GAIN_TAG12 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVCENTRAL_CBN_DIV_SHIFT_TAG12 : 5;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_CBN_MODE_TAG12 : 2;
		unsigned int rsv_26 : 2;
		unsigned int CAMSVCENTRAL_CBN_EN_TAG12 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FH_SPARE_TAG12 0x738
union CAMSVCENTRAL_FH_SPARE_TAG12 {
	struct {
		unsigned int CAMSVCENTRAL_FH_SPARE_TAG12 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_TAG12 0x73C
union CAMSVCENTRAL_IRQ_CTL_TAG12 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG12_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG12_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG12_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG12_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG12_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG12_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG12_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG12_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG12_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG12_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG12_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG12_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG12_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG12_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG12_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DMA_SLICE_DONE_TAG12_EVENT_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_TAG12 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_TAG12 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_TAG12 0x740
union CAMSVCENTRAL_STATUS_EN_TAG12 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG12_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_TAG12 0x744
union CAMSVCENTRAL_STATUS_TAG12 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG12 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG12 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG12 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG12 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG12 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG12 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG12 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG12 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG12 : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG12 : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG12 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG12 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG12 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG12 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG12 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_TAG12 0x748
union CAMSVCENTRAL_CCU_STATUS_EN_TAG12 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG12_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG12_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_TAG12 0x74C
union CAMSVCENTRAL_CCU_STATUS_TAG12 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG12 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG12 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG12 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG12 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG12 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG12 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG12 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG12 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG12 : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG12 : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG12 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG12 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG12 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG12 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG12 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_C20_TAG12 0x76C
union CAMSVCENTRAL_C20_TAG12 {
	struct {
		unsigned int CAMSVCENTRAL_C20_EN_TAG12 : 1;
		unsigned int CAMSVCENTRAL_C20_FILT_EN_TAG12 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_C20_ADDR_START_TAG12 : 11;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC0_TAG13 0x780
union CAMSVCENTRAL_FBC0_TAG13 {
	struct {
		unsigned int rsv_0 : 7;
		unsigned int CAMSVCENTRAL_RCNT_INC_TAG13 : 1;
		unsigned int CAMSVCENTRAL_FBC_RESET_TAG13 : 1;
		unsigned int rsv_9 : 3;
		unsigned int CAMSVCENTRAL_FBC_LOCK_EN_TAG13 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_FBC_SUB_EN_TAG13 : 1;
		unsigned int CAMSVCENTRAL_FBC_EN_TAG13 : 1;
		unsigned int CAMSVCENTRAL_FBC_VALID_NUM_TAG13 : 8;
		unsigned int CAMSVCENTRAL_FBC_SUB_RATIO_TAG13 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC1_TAG13 0x784
union CAMSVCENTRAL_FBC1_TAG13 {
	struct {
		unsigned int CAMSVCENTRAL_RCNT_TAG13 : 8;
		unsigned int CAMSVCENTRAL_WCNT_TAG13 : 8;
		unsigned int CAMSVCENTRAL_FBC_CNT_TAG13 : 4;
		unsigned int rsv_20 : 5;
		unsigned int CAMSVCENTRAL_DROP_CNT_TAG13 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_PXL_TAG13 0x788
union CAMSVCENTRAL_GRAB_PXL_TAG13 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_S_TAG13 : 16;
		unsigned int CAMSVCENTRAL_PXL_E_TAG13 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_LIN_TAG13 0x78C
union CAMSVCENTRAL_GRAB_LIN_TAG13 {
	struct {
		unsigned int CAMSVCENTRAL_LIN_S_TAG13 : 16;
		unsigned int CAMSVCENTRAL_LIN_E_TAG13 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_ST_TAG13 0x790
union CAMSVCENTRAL_VF_ST_TAG13 {
	struct {
		unsigned int CAMSVCENTRAL_SYN_VF_DATA_EN_TAG13 : 1;
		unsigned int CAMSVCENTRAL_OUT_RDY_TAG13 : 1;
		unsigned int CAMSVCENTRAL_OUT_REQ_TAG13 : 1;
		unsigned int rsv_3 : 5;
		unsigned int CAMSVCENTRAL_CAM_CS_TAG13 : 6;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVCENTRAL_CAM_FRM_CNT_TAG13 : 8;
		unsigned int CAMSVCENTRAL_CAM_TOTAL_FRM_CNT_TAG13 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FORMAT_TAG13 0x794
union CAMSVCENTRAL_FORMAT_TAG13 {
	struct {
		unsigned int CAMSVCENTRAL_FMT_TAG13 : 5;
		unsigned int rsv_5 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MODE_TAG13 : 1;
		unsigned int CAMSVCENTRAL_MQE_MODE_TAG13 : 4;
		unsigned int CAMSVCENTRAL_MQE_EN_TAG13 : 1;
		unsigned int rsv_12 : 1;
		unsigned int CAMSVCENTRAL_YUV_U2S_DIS_TAG13 : 1;
		unsigned int CAMSVCENTRAL_DATA_SWAP_TAG13 : 2;
		unsigned int CAMSVCENTRAL_UFE_CODE_MODE_TAG13 : 2;
		unsigned int CAMSVCENTRAL_UFE_CELL_MODE_TAG13 : 2;
		unsigned int CAMSVCENTRAL_UFE_IS_LUMA_TAG13 : 1;
		unsigned int CAMSVCENTRAL_UFE_HIGH_BIT_MODE_TAG13 : 1;
		unsigned int rsv_22 : 2;
		unsigned int CAMSVCENTRAL_UFE_FORCE_PCM_TAG13 : 1;
		unsigned int CAMSVCENTRAL_UFE_TCCT_BYP_TAG13 : 1;
		unsigned int CAMSVCENTRAL_UFE_EN_TAG13 : 1;
		unsigned int CAMSVCENTRAL_QBN_RATIO_TAG13 : 2;
		unsigned int CAMSVCENTRAL_QBN_MODE_TAG13 : 2;
		unsigned int CAMSVCENTRAL_QBN_EN_TAG13 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG13 0x798
union CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG13 {
	struct {
		unsigned int CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG13 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CONFG_TAG13 0x79C
union CAMSVCENTRAL_CONFG_TAG13 {
	struct {
		unsigned int CAMSVCENTRAL_SMI_N_CFG_TAG13 : 3;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVCENTRAL_YUV420_EN_TAG13 : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_FH_EN_TAG13 : 1;
		unsigned int rsv_9 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MSB_EN_TAG13 : 1;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_MONO_BIN4_EN_TAG13 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_DUALIMG_EN_TAG13 : 1;
		unsigned int rsv_15 : 1;
		unsigned int CAMSVCENTRAL_UFO_1D_EN_TAG13 : 1;
		unsigned int rsv_17 : 1;
		unsigned int CAMSVCENTRAL_DISPATCH_SLB_EN_TAG13 : 1;
		unsigned int rsv_19 : 1;
		unsigned int CAMSVCENTRAL_PDP_EN_TAG13 : 1;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_DMA_EN_LEN_TAG13 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_IMG_TAG13 : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CBN_TAG13 0x7A4
union CAMSVCENTRAL_CBN_TAG13 {
	struct {
		unsigned int CAMSVCENTRAL_CBN_DIV_GAIN_TAG13 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVCENTRAL_CBN_DIV_SHIFT_TAG13 : 5;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_CBN_MODE_TAG13 : 2;
		unsigned int rsv_26 : 2;
		unsigned int CAMSVCENTRAL_CBN_EN_TAG13 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FH_SPARE_TAG13 0x7A8
union CAMSVCENTRAL_FH_SPARE_TAG13 {
	struct {
		unsigned int CAMSVCENTRAL_FH_SPARE_TAG13 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_TAG13 0x7AC
union CAMSVCENTRAL_IRQ_CTL_TAG13 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG13_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG13_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG13_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG13_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG13_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG13_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG13_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG13_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG13_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG13_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG13_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG13_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG13_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG13_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG13_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DMA_SLICE_DONE_TAG13_EVENT_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_TAG13 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_TAG13 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_TAG13 0x7B0
union CAMSVCENTRAL_STATUS_EN_TAG13 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG13_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_TAG13 0x7B4
union CAMSVCENTRAL_STATUS_TAG13 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG13 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG13 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG13 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG13 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG13 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG13 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG13 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG13 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG13 : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG13 : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG13 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG13 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG13 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG13 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG13 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_TAG13 0x7B8
union CAMSVCENTRAL_CCU_STATUS_EN_TAG13 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG13_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG13_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_TAG13 0x7BC
union CAMSVCENTRAL_CCU_STATUS_TAG13 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG13 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG13 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG13 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG13 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG13 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG13 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG13 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG13 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG13 : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG13 : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG13 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG13 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG13 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG13 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG13 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_C20_TAG13 0x7DC
union CAMSVCENTRAL_C20_TAG13 {
	struct {
		unsigned int CAMSVCENTRAL_C20_EN_TAG13 : 1;
		unsigned int CAMSVCENTRAL_C20_FILT_EN_TAG13 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_C20_ADDR_START_TAG13 : 11;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC0_TAG14 0x7F0
union CAMSVCENTRAL_FBC0_TAG14 {
	struct {
		unsigned int rsv_0 : 7;
		unsigned int CAMSVCENTRAL_RCNT_INC_TAG14 : 1;
		unsigned int CAMSVCENTRAL_FBC_RESET_TAG14 : 1;
		unsigned int rsv_9 : 3;
		unsigned int CAMSVCENTRAL_FBC_LOCK_EN_TAG14 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_FBC_SUB_EN_TAG14 : 1;
		unsigned int CAMSVCENTRAL_FBC_EN_TAG14 : 1;
		unsigned int CAMSVCENTRAL_FBC_VALID_NUM_TAG14 : 8;
		unsigned int CAMSVCENTRAL_FBC_SUB_RATIO_TAG14 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC1_TAG14 0x7F4
union CAMSVCENTRAL_FBC1_TAG14 {
	struct {
		unsigned int CAMSVCENTRAL_RCNT_TAG14 : 8;
		unsigned int CAMSVCENTRAL_WCNT_TAG14 : 8;
		unsigned int CAMSVCENTRAL_FBC_CNT_TAG14 : 4;
		unsigned int rsv_20 : 5;
		unsigned int CAMSVCENTRAL_DROP_CNT_TAG14 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_PXL_TAG14 0x7F8
union CAMSVCENTRAL_GRAB_PXL_TAG14 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_S_TAG14 : 16;
		unsigned int CAMSVCENTRAL_PXL_E_TAG14 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_LIN_TAG14 0x7FC
union CAMSVCENTRAL_GRAB_LIN_TAG14 {
	struct {
		unsigned int CAMSVCENTRAL_LIN_S_TAG14 : 16;
		unsigned int CAMSVCENTRAL_LIN_E_TAG14 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_ST_TAG14 0x800
union CAMSVCENTRAL_VF_ST_TAG14 {
	struct {
		unsigned int CAMSVCENTRAL_SYN_VF_DATA_EN_TAG14 : 1;
		unsigned int CAMSVCENTRAL_OUT_RDY_TAG14 : 1;
		unsigned int CAMSVCENTRAL_OUT_REQ_TAG14 : 1;
		unsigned int rsv_3 : 5;
		unsigned int CAMSVCENTRAL_CAM_CS_TAG14 : 6;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVCENTRAL_CAM_FRM_CNT_TAG14 : 8;
		unsigned int CAMSVCENTRAL_CAM_TOTAL_FRM_CNT_TAG14 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FORMAT_TAG14 0x804
union CAMSVCENTRAL_FORMAT_TAG14 {
	struct {
		unsigned int CAMSVCENTRAL_FMT_TAG14 : 5;
		unsigned int rsv_5 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MODE_TAG14 : 1;
		unsigned int CAMSVCENTRAL_MQE_MODE_TAG14 : 4;
		unsigned int CAMSVCENTRAL_MQE_EN_TAG14 : 1;
		unsigned int rsv_12 : 1;
		unsigned int CAMSVCENTRAL_YUV_U2S_DIS_TAG14 : 1;
		unsigned int CAMSVCENTRAL_DATA_SWAP_TAG14 : 2;
		unsigned int CAMSVCENTRAL_UFE_CODE_MODE_TAG14 : 2;
		unsigned int CAMSVCENTRAL_UFE_CELL_MODE_TAG14 : 2;
		unsigned int CAMSVCENTRAL_UFE_IS_LUMA_TAG14 : 1;
		unsigned int CAMSVCENTRAL_UFE_HIGH_BIT_MODE_TAG14 : 1;
		unsigned int rsv_22 : 2;
		unsigned int CAMSVCENTRAL_UFE_FORCE_PCM_TAG14 : 1;
		unsigned int CAMSVCENTRAL_UFE_TCCT_BYP_TAG14 : 1;
		unsigned int CAMSVCENTRAL_UFE_EN_TAG14 : 1;
		unsigned int CAMSVCENTRAL_QBN_RATIO_TAG14 : 2;
		unsigned int CAMSVCENTRAL_QBN_MODE_TAG14 : 2;
		unsigned int CAMSVCENTRAL_QBN_EN_TAG14 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG14 0x808
union CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG14 {
	struct {
		unsigned int CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG14 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CONFG_TAG14 0x80C
union CAMSVCENTRAL_CONFG_TAG14 {
	struct {
		unsigned int CAMSVCENTRAL_SMI_N_CFG_TAG14 : 3;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVCENTRAL_YUV420_EN_TAG14 : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_FH_EN_TAG14 : 1;
		unsigned int rsv_9 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MSB_EN_TAG14 : 1;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_MONO_BIN4_EN_TAG14 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_DUALIMG_EN_TAG14 : 1;
		unsigned int rsv_15 : 1;
		unsigned int CAMSVCENTRAL_UFO_1D_EN_TAG14 : 1;
		unsigned int rsv_17 : 1;
		unsigned int CAMSVCENTRAL_DISPATCH_SLB_EN_TAG14 : 1;
		unsigned int rsv_19 : 1;
		unsigned int CAMSVCENTRAL_PDP_EN_TAG14 : 1;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_DMA_EN_LEN_TAG14 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_IMG_TAG14 : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CBN_TAG14 0x814
union CAMSVCENTRAL_CBN_TAG14 {
	struct {
		unsigned int CAMSVCENTRAL_CBN_DIV_GAIN_TAG14 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVCENTRAL_CBN_DIV_SHIFT_TAG14 : 5;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_CBN_MODE_TAG14 : 2;
		unsigned int rsv_26 : 2;
		unsigned int CAMSVCENTRAL_CBN_EN_TAG14 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FH_SPARE_TAG14 0x818
union CAMSVCENTRAL_FH_SPARE_TAG14 {
	struct {
		unsigned int CAMSVCENTRAL_FH_SPARE_TAG14 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_TAG14 0x81C
union CAMSVCENTRAL_IRQ_CTL_TAG14 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG14_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG14_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG14_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG14_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG14_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG14_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG14_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG14_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG14_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG14_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG14_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG14_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG14_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG14_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG14_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DMA_SLICE_DONE_TAG14_EVENT_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_TAG14 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_TAG14 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_TAG14 0x820
union CAMSVCENTRAL_STATUS_EN_TAG14 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG14_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_TAG14 0x824
union CAMSVCENTRAL_STATUS_TAG14 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG14 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG14 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG14 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG14 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG14 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG14 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG14 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG14 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG14 : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG14 : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG14 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG14 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG14 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG14 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG14 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_TAG14 0x828
union CAMSVCENTRAL_CCU_STATUS_EN_TAG14 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG14_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG14_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_TAG14 0x82C
union CAMSVCENTRAL_CCU_STATUS_TAG14 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG14 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG14 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG14 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG14 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG14 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG14 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG14 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG14 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG14 : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG14 : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG14 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG14 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG14 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG14 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG14 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_C20_TAG14 0x84C
union CAMSVCENTRAL_C20_TAG14 {
	struct {
		unsigned int CAMSVCENTRAL_C20_EN_TAG14 : 1;
		unsigned int CAMSVCENTRAL_C20_FILT_EN_TAG14 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_C20_ADDR_START_TAG14 : 11;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC0_TAG15 0x860
union CAMSVCENTRAL_FBC0_TAG15 {
	struct {
		unsigned int rsv_0 : 7;
		unsigned int CAMSVCENTRAL_RCNT_INC_TAG15 : 1;
		unsigned int CAMSVCENTRAL_FBC_RESET_TAG15 : 1;
		unsigned int rsv_9 : 3;
		unsigned int CAMSVCENTRAL_FBC_LOCK_EN_TAG15 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_FBC_SUB_EN_TAG15 : 1;
		unsigned int CAMSVCENTRAL_FBC_EN_TAG15 : 1;
		unsigned int CAMSVCENTRAL_FBC_VALID_NUM_TAG15 : 8;
		unsigned int CAMSVCENTRAL_FBC_SUB_RATIO_TAG15 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC1_TAG15 0x864
union CAMSVCENTRAL_FBC1_TAG15 {
	struct {
		unsigned int CAMSVCENTRAL_RCNT_TAG15 : 8;
		unsigned int CAMSVCENTRAL_WCNT_TAG15 : 8;
		unsigned int CAMSVCENTRAL_FBC_CNT_TAG15 : 4;
		unsigned int rsv_20 : 5;
		unsigned int CAMSVCENTRAL_DROP_CNT_TAG15 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_PXL_TAG15 0x868
union CAMSVCENTRAL_GRAB_PXL_TAG15 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_S_TAG15 : 16;
		unsigned int CAMSVCENTRAL_PXL_E_TAG15 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_LIN_TAG15 0x86C
union CAMSVCENTRAL_GRAB_LIN_TAG15 {
	struct {
		unsigned int CAMSVCENTRAL_LIN_S_TAG15 : 16;
		unsigned int CAMSVCENTRAL_LIN_E_TAG15 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_ST_TAG15 0x870
union CAMSVCENTRAL_VF_ST_TAG15 {
	struct {
		unsigned int CAMSVCENTRAL_SYN_VF_DATA_EN_TAG15 : 1;
		unsigned int CAMSVCENTRAL_OUT_RDY_TAG15 : 1;
		unsigned int CAMSVCENTRAL_OUT_REQ_TAG15 : 1;
		unsigned int rsv_3 : 5;
		unsigned int CAMSVCENTRAL_CAM_CS_TAG15 : 6;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVCENTRAL_CAM_FRM_CNT_TAG15 : 8;
		unsigned int CAMSVCENTRAL_CAM_TOTAL_FRM_CNT_TAG15 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FORMAT_TAG15 0x874
union CAMSVCENTRAL_FORMAT_TAG15 {
	struct {
		unsigned int CAMSVCENTRAL_FMT_TAG15 : 5;
		unsigned int rsv_5 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MODE_TAG15 : 1;
		unsigned int CAMSVCENTRAL_MQE_MODE_TAG15 : 4;
		unsigned int CAMSVCENTRAL_MQE_EN_TAG15 : 1;
		unsigned int rsv_12 : 1;
		unsigned int CAMSVCENTRAL_YUV_U2S_DIS_TAG15 : 1;
		unsigned int CAMSVCENTRAL_DATA_SWAP_TAG15 : 2;
		unsigned int CAMSVCENTRAL_UFE_CODE_MODE_TAG15 : 2;
		unsigned int CAMSVCENTRAL_UFE_CELL_MODE_TAG15 : 2;
		unsigned int CAMSVCENTRAL_UFE_IS_LUMA_TAG15 : 1;
		unsigned int CAMSVCENTRAL_UFE_HIGH_BIT_MODE_TAG15 : 1;
		unsigned int rsv_22 : 2;
		unsigned int CAMSVCENTRAL_UFE_FORCE_PCM_TAG15 : 1;
		unsigned int CAMSVCENTRAL_UFE_TCCT_BYP_TAG15 : 1;
		unsigned int CAMSVCENTRAL_UFE_EN_TAG15 : 1;
		unsigned int CAMSVCENTRAL_QBN_RATIO_TAG15 : 2;
		unsigned int CAMSVCENTRAL_QBN_MODE_TAG15 : 2;
		unsigned int CAMSVCENTRAL_QBN_EN_TAG15 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG15 0x878
union CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG15 {
	struct {
		unsigned int CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG15 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CONFG_TAG15 0x87C
union CAMSVCENTRAL_CONFG_TAG15 {
	struct {
		unsigned int CAMSVCENTRAL_SMI_N_CFG_TAG15 : 3;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVCENTRAL_YUV420_EN_TAG15 : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_FH_EN_TAG15 : 1;
		unsigned int rsv_9 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MSB_EN_TAG15 : 1;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_MONO_BIN4_EN_TAG15 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_DUALIMG_EN_TAG15 : 1;
		unsigned int rsv_15 : 1;
		unsigned int CAMSVCENTRAL_UFO_1D_EN_TAG15 : 1;
		unsigned int rsv_17 : 1;
		unsigned int CAMSVCENTRAL_DISPATCH_SLB_EN_TAG15 : 1;
		unsigned int rsv_19 : 1;
		unsigned int CAMSVCENTRAL_PDP_EN_TAG15 : 1;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_DMA_EN_LEN_TAG15 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_IMG_TAG15 : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CBN_TAG15 0x884
union CAMSVCENTRAL_CBN_TAG15 {
	struct {
		unsigned int CAMSVCENTRAL_CBN_DIV_GAIN_TAG15 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVCENTRAL_CBN_DIV_SHIFT_TAG15 : 5;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_CBN_MODE_TAG15 : 2;
		unsigned int rsv_26 : 2;
		unsigned int CAMSVCENTRAL_CBN_EN_TAG15 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FH_SPARE_TAG15 0x888
union CAMSVCENTRAL_FH_SPARE_TAG15 {
	struct {
		unsigned int CAMSVCENTRAL_FH_SPARE_TAG15 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_TAG15 0x88C
union CAMSVCENTRAL_IRQ_CTL_TAG15 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG15_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG15_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG15_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG15_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG15_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG15_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG15_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG15_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG15_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG15_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG15_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG15_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG15_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG15_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG15_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DMA_SLICE_DONE_TAG15_EVENT_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_TAG15 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_TAG15 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_TAG15 0x890
union CAMSVCENTRAL_STATUS_EN_TAG15 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG15_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_TAG15 0x894
union CAMSVCENTRAL_STATUS_TAG15 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG15 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG15 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG15 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG15 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG15 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG15 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG15 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG15 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG15 : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG15 : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG15 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG15 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG15 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG15 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG15 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_TAG15 0x898
union CAMSVCENTRAL_CCU_STATUS_EN_TAG15 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG15_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG15_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_TAG15 0x89C
union CAMSVCENTRAL_CCU_STATUS_TAG15 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG15 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG15 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG15 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG15 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG15 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG15 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG15 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG15 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG15 : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG15 : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG15 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG15 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG15 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG15 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG15 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_C20_TAG15 0x8BC
union CAMSVCENTRAL_C20_TAG15 {
	struct {
		unsigned int CAMSVCENTRAL_C20_EN_TAG15 : 1;
		unsigned int CAMSVCENTRAL_C20_FILT_EN_TAG15 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_C20_ADDR_START_TAG15 : 11;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC0_TAG16 0x8D0
union CAMSVCENTRAL_FBC0_TAG16 {
	struct {
		unsigned int rsv_0 : 7;
		unsigned int CAMSVCENTRAL_RCNT_INC_TAG16 : 1;
		unsigned int CAMSVCENTRAL_FBC_RESET_TAG16 : 1;
		unsigned int rsv_9 : 3;
		unsigned int CAMSVCENTRAL_FBC_LOCK_EN_TAG16 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_FBC_SUB_EN_TAG16 : 1;
		unsigned int CAMSVCENTRAL_FBC_EN_TAG16 : 1;
		unsigned int CAMSVCENTRAL_FBC_VALID_NUM_TAG16 : 8;
		unsigned int CAMSVCENTRAL_FBC_SUB_RATIO_TAG16 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FBC1_TAG16 0x8D4
union CAMSVCENTRAL_FBC1_TAG16 {
	struct {
		unsigned int CAMSVCENTRAL_RCNT_TAG16 : 8;
		unsigned int CAMSVCENTRAL_WCNT_TAG16 : 8;
		unsigned int CAMSVCENTRAL_FBC_CNT_TAG16 : 4;
		unsigned int rsv_20 : 5;
		unsigned int CAMSVCENTRAL_DROP_CNT_TAG16 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_PXL_TAG16 0x8D8
union CAMSVCENTRAL_GRAB_PXL_TAG16 {
	struct {
		unsigned int CAMSVCENTRAL_PXL_S_TAG16 : 16;
		unsigned int CAMSVCENTRAL_PXL_E_TAG16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_GRAB_LIN_TAG16 0x8DC
union CAMSVCENTRAL_GRAB_LIN_TAG16 {
	struct {
		unsigned int CAMSVCENTRAL_LIN_S_TAG16 : 16;
		unsigned int CAMSVCENTRAL_LIN_E_TAG16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_VF_ST_TAG16 0x8E0
union CAMSVCENTRAL_VF_ST_TAG16 {
	struct {
		unsigned int CAMSVCENTRAL_SYN_VF_DATA_EN_TAG16 : 1;
		unsigned int CAMSVCENTRAL_OUT_RDY_TAG16 : 1;
		unsigned int CAMSVCENTRAL_OUT_REQ_TAG16 : 1;
		unsigned int rsv_3 : 5;
		unsigned int CAMSVCENTRAL_CAM_CS_TAG16 : 6;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVCENTRAL_CAM_FRM_CNT_TAG16 : 8;
		unsigned int CAMSVCENTRAL_CAM_TOTAL_FRM_CNT_TAG16 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FORMAT_TAG16 0x8E4
union CAMSVCENTRAL_FORMAT_TAG16 {
	struct {
		unsigned int CAMSVCENTRAL_FMT_TAG16 : 5;
		unsigned int rsv_5 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MODE_TAG16 : 1;
		unsigned int CAMSVCENTRAL_MQE_MODE_TAG16 : 4;
		unsigned int CAMSVCENTRAL_MQE_EN_TAG16 : 1;
		unsigned int rsv_12 : 1;
		unsigned int CAMSVCENTRAL_YUV_U2S_DIS_TAG16 : 1;
		unsigned int CAMSVCENTRAL_DATA_SWAP_TAG16 : 2;
		unsigned int CAMSVCENTRAL_UFE_CODE_MODE_TAG16 : 2;
		unsigned int CAMSVCENTRAL_UFE_CELL_MODE_TAG16 : 2;
		unsigned int CAMSVCENTRAL_UFE_IS_LUMA_TAG16 : 1;
		unsigned int CAMSVCENTRAL_UFE_HIGH_BIT_MODE_TAG16 : 1;
		unsigned int rsv_22 : 2;
		unsigned int CAMSVCENTRAL_UFE_FORCE_PCM_TAG16 : 1;
		unsigned int CAMSVCENTRAL_UFE_TCCT_BYP_TAG16 : 1;
		unsigned int CAMSVCENTRAL_UFE_EN_TAG16 : 1;
		unsigned int CAMSVCENTRAL_QBN_RATIO_TAG16 : 2;
		unsigned int CAMSVCENTRAL_QBN_MODE_TAG16 : 2;
		unsigned int CAMSVCENTRAL_QBN_EN_TAG16 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG16 0x8E8
union CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG16 {
	struct {
		unsigned int CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG16 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CONFG_TAG16 0x8EC
union CAMSVCENTRAL_CONFG_TAG16 {
	struct {
		unsigned int CAMSVCENTRAL_SMI_N_CFG_TAG16 : 3;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVCENTRAL_YUV420_EN_TAG16 : 1;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVCENTRAL_FH_EN_TAG16 : 1;
		unsigned int rsv_9 : 1;
		unsigned int CAMSVCENTRAL_UNPACK_MSB_EN_TAG16 : 1;
		unsigned int rsv_11 : 1;
		unsigned int CAMSVCENTRAL_MONO_BIN4_EN_TAG16 : 1;
		unsigned int rsv_13 : 1;
		unsigned int CAMSVCENTRAL_DUALIMG_EN_TAG16 : 1;
		unsigned int rsv_15 : 1;
		unsigned int CAMSVCENTRAL_UFO_1D_EN_TAG16 : 1;
		unsigned int rsv_17 : 1;
		unsigned int CAMSVCENTRAL_DISPATCH_SLB_EN_TAG16 : 1;
		unsigned int rsv_19 : 1;
		unsigned int CAMSVCENTRAL_PDP_EN_TAG16 : 1;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_DMA_EN_LEN_TAG16 : 1;
		unsigned int CAMSVCENTRAL_DMA_EN_IMG_TAG16 : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CBN_TAG16 0x8F4
union CAMSVCENTRAL_CBN_TAG16 {
	struct {
		unsigned int CAMSVCENTRAL_CBN_DIV_GAIN_TAG16 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVCENTRAL_CBN_DIV_SHIFT_TAG16 : 5;
		unsigned int rsv_21 : 3;
		unsigned int CAMSVCENTRAL_CBN_MODE_TAG16 : 2;
		unsigned int rsv_26 : 2;
		unsigned int CAMSVCENTRAL_CBN_EN_TAG16 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_FH_SPARE_TAG16 0x8F8
union CAMSVCENTRAL_FH_SPARE_TAG16 {
	struct {
		unsigned int CAMSVCENTRAL_FH_SPARE_TAG16 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_IRQ_CTL_TAG16 0x8FC
union CAMSVCENTRAL_IRQ_CTL_TAG16 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG16_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG16_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG16_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG16_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG16_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG16_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG16_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG16_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG16_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG16_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG16_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG16_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG16_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG16_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG16_IRQ_TRIG : 1;
		unsigned int CAMSVCENTRAL_DMA_SLICE_DONE_TAG16_EVENT_TRIG : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_CCU_TAG16 : 1;
		unsigned int CAMSVCENTRAL_INT_WCLR_EN_TAG16 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_EN_TAG16 0x900
union CAMSVCENTRAL_STATUS_EN_TAG16 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG16_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_STATUS_TAG16 0x904
union CAMSVCENTRAL_STATUS_TAG16 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_TAG16 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_TAG16 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_ST_TAG16 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_ST_TAG16 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_ST_TAG16 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_ST_TAG16 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_ST_TAG16 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_ST_TAG16 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_ST_TAG16 : 1;
		unsigned int CAMSVCENTRAL_VS_ST_TAG16 : 1;
		unsigned int CAMSVCENTRAL_SOF_ST_TAG16 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_TAG16 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_TAG16 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_TAG16 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_TAG16 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_EN_TAG16 0x908
union CAMSVCENTRAL_CCU_STATUS_EN_TAG16 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG16_EN : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG16_EN : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_CCU_STATUS_TAG16 0x90C
union CAMSVCENTRAL_CCU_STATUS_TAG16 {
	struct {
		unsigned int rsv_0 : 14;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q0_IRQ_CCU_TAG16 : 1;
		unsigned int CAMSVCENTRAL_DCIF_SDL_OVERWRITE_Q1_IRQ_CCU_TAG16 : 1;
		unsigned int CAMSVCENTRAL_SW_ENQ_ERR_CCU_ST_TAG16 : 1;
		unsigned int CAMSVCENTRAL_EXP_DONE_CCU_ST_TAG16 : 1;
		unsigned int CAMSVCENTRAL_TAG_DMA_DONE_CCU_ST_TAG16 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP0_CCU_ST_TAG16 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP1_CCU_ST_TAG16 : 1;
		unsigned int CAMSVCENTRAL_INT_EXP2_CCU_ST_TAG16 : 1;
		unsigned int CAMSVCENTRAL_VS_ORG_CCU_ST_TAG16 : 1;
		unsigned int CAMSVCENTRAL_VS_CCU_ST_TAG16 : 1;
		unsigned int CAMSVCENTRAL_SOF_CCU_ST_TAG16 : 1;
		unsigned int CAMSVCENTRAL_SOF_DELAY_ERR_CCU_TAG16 : 1;
		unsigned int CAMSVCENTRAL_GRAB_ERR_CCU_TAG16 : 1;
		unsigned int CAMSVCENTRAL_OVRUN_ERR_CCU_TAG16 : 1;
		unsigned int CAMSVCENTRAL_DB_LOAD_ERR_CCU_TAG16 : 1;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_C20_TAG16 0x92C
union CAMSVCENTRAL_C20_TAG16 {
	struct {
		unsigned int CAMSVCENTRAL_C20_EN_TAG16 : 1;
		unsigned int CAMSVCENTRAL_C20_FILT_EN_TAG16 : 1;
		unsigned int rsv_2 : 2;
		unsigned int CAMSVCENTRAL_C20_ADDR_START_TAG16 : 11;
		unsigned int rsv_15 : 17;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG5C 0x000
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG5C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG5C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG5C 0x004
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG5C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG5C : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG5C 0x010
union CAMSVDMATOP_WDMA_BASIC_IMG5C {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG5C : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG5C : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG5C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG5C 0x018
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG5C {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG5C : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG5C : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG5C : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG5C : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG5C 0x01C
union CAMSVDMATOP_WDMA_RING_IMG5C {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG5C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG5C 0x020
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG5C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG5C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG5C 0x024
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG5C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG5C : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG5C : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG5C 0x028
union CAMSVDMATOP_WDMA_RING_LINE_IMG5C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG5C : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG5C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG6C 0x040
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG6C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG6C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG6C 0x044
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG6C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG6C : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG6C 0x050
union CAMSVDMATOP_WDMA_BASIC_IMG6C {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG6C : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG6C : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG6C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG6C 0x058
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG6C {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG6C : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG6C : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG6C : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG6C : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG6C 0x05C
union CAMSVDMATOP_WDMA_RING_IMG6C {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG6C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG6C 0x060
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG6C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG6C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG6C 0x064
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG6C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG6C : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG6C : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG6C 0x068
union CAMSVDMATOP_WDMA_RING_LINE_IMG6C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG6C : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG6C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG5D 0x080
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG5D {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG5D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG5D 0x084
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG5D {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG5D : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG5D 0x090
union CAMSVDMATOP_WDMA_BASIC_IMG5D {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG5D : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG5D : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG5D : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG5D 0x098
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG5D {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG5D : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG5D : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG5D : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG5D : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG5D 0x09C
union CAMSVDMATOP_WDMA_RING_IMG5D {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG5D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG5D 0x0A0
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG5D {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG5D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG5D 0x0A4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG5D {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG5D : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG5D : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG5D 0x0A8
union CAMSVDMATOP_WDMA_RING_LINE_IMG5D {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG5D : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG5D : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG6D 0x0C0
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG6D {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG6D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG6D 0x0C4
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG6D {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG6D : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG6D 0x0D0
union CAMSVDMATOP_WDMA_BASIC_IMG6D {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG6D : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG6D : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG6D : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG6D 0x0D8
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG6D {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG6D : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG6D : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG6D : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG6D : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG6D 0x0DC
union CAMSVDMATOP_WDMA_RING_IMG6D {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG6D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG6D 0x0E0
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG6D {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG6D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG6D 0x0E4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG6D {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG6D : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG6D : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG6D 0x0E8
union CAMSVDMATOP_WDMA_RING_LINE_IMG6D {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG6D : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG6D : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN5C 0x100
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN5C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN5C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN5C 0x104
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN5C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN5C : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN5C 0x110
union CAMSVDMATOP_WDMA_BASIC_LEN5C {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN5C : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN5C : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN5C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN5C 0x118
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN5C {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN5C : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN5C : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN5C : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN5C : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN5C 0x11C
union CAMSVDMATOP_WDMA_RING_LEN5C {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN5C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN5C 0x120
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN5C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN5C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN5C 0x124
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN5C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN5C : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN5C : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN5C 0x128
union CAMSVDMATOP_WDMA_RING_LINE_LEN5C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN5C : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN5C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN6C 0x140
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN6C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN6C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN6C 0x144
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN6C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN6C : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN6C 0x150
union CAMSVDMATOP_WDMA_BASIC_LEN6C {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN6C : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN6C : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN6C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN6C 0x158
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN6C {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN6C : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN6C : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN6C : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN6C : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN6C 0x15C
union CAMSVDMATOP_WDMA_RING_LEN6C {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN6C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN6C 0x160
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN6C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN6C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN6C 0x164
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN6C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN6C : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN6C : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN6C 0x168
union CAMSVDMATOP_WDMA_RING_LINE_LEN6C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN6C : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN6C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN5D 0x180
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN5D {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN5D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN5D 0x184
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN5D {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN5D : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN5D 0x190
union CAMSVDMATOP_WDMA_BASIC_LEN5D {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN5D : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN5D : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN5D : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN5D 0x198
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN5D {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN5D : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN5D : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN5D : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN5D : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN5D 0x19C
union CAMSVDMATOP_WDMA_RING_LEN5D {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN5D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN5D 0x1A0
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN5D {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN5D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN5D 0x1A4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN5D {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN5D : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN5D : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN5D 0x1A8
union CAMSVDMATOP_WDMA_RING_LINE_LEN5D {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN5D : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN5D : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN6D 0x1C0
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN6D {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN6D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN6D 0x1C4
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN6D {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN6D : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN6D 0x1D0
union CAMSVDMATOP_WDMA_BASIC_LEN6D {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN6D : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN6D : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN6D : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN6D 0x1D8
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN6D {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN6D : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN6D : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN6D : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN6D : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN6D 0x1DC
union CAMSVDMATOP_WDMA_RING_LEN6D {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN6D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN6D 0x1E0
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN6D {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN6D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN6D 0x1E4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN6D {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN6D : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN6D : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN6D 0x1E8
union CAMSVDMATOP_WDMA_RING_LINE_LEN6D {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN6D : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN6D : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG1A 0x200
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG1A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG1A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG1A 0x204
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG1A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG1A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_EN_TAG1 0x208
union CAMSVDMATOP_DMA_INT_EN_TAG1 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_IMG1 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_LEN1 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_FH1 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_IMG1 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_LEN1 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_FH1 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_EN_TAG1 0x20C
union CAMSVDMATOP_CCU_DMA_INT_EN_TAG1 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_IMG1 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_LEN1 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_FH1 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_IMG1 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_LEN1 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_FH1 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG1A 0x210
union CAMSVDMATOP_WDMA_BASIC_IMG1A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG1A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG1A : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG1A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG1A 0x218
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG1A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG1A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG1A : 8;
		unsigned int CAMSVDMATOP_AXSLC_EN_IMG1A : 1;
		unsigned int rsv_17 : 7;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG1A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG1A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG1A 0x21C
union CAMSVDMATOP_WDMA_RING_IMG1A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG1A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG1A 0x220
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG1A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG1A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG1A 0x224
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG1A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG1A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG1A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG1A 0x228
union CAMSVDMATOP_WDMA_RING_LINE_IMG1A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG1A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG1A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_STAT_TAG1 0x22C
union CAMSVDMATOP_DMA_INT_STAT_TAG1 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_IMG1 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_LEN1 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_FH1 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_IMG1 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_LEN1 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_FH1 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_STAT_TAG1 0x230
union CAMSVDMATOP_CCU_DMA_INT_STAT_TAG1 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_IMG1 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_LEN1 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_FH1 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_IMG1 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_LEN1 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_FH1 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG1A 0x234
union CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG1A {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_VLD_SIZE_IMG1A : 16;
		unsigned int CAMSVDMATOP_AXSLC_PERIOD_IMG1A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_TRIG_TAG1 0x238
union CAMSVDMATOP_DMA_INT_TRIG_TAG1 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_IMG1 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_LEN1 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_FH1 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_IMG1 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_LEN1 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_FH1 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SLC_CTRL_IMG1A 0x23C
union CAMSVDMATOP_WDMA_SLC_CTRL_IMG1A {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_CMD1_IMG1A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_AXSLC_CMD2_IMG1A : 5;
		unsigned int rsv_13 : 3;
		unsigned int CAMSVDMATOP_SLC_BID_IMG1A : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVDMATOP_SLC_GID_IMG1A : 7;
		unsigned int rsv_31 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG2A 0x240
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG2A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG2A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG2A 0x244
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG2A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG2A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_EN_TAG2 0x248
union CAMSVDMATOP_DMA_INT_EN_TAG2 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_IMG2 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_LEN2 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_FH2 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_IMG2 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_LEN2 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_FH2 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_EN_TAG2 0x24C
union CAMSVDMATOP_CCU_DMA_INT_EN_TAG2 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_IMG2 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_LEN2 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_FH2 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_IMG2 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_LEN2 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_FH2 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG2A 0x250
union CAMSVDMATOP_WDMA_BASIC_IMG2A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG2A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG2A : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG2A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG2A 0x258
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG2A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG2A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG2A : 8;
		unsigned int CAMSVDMATOP_AXSLC_EN_IMG2A : 1;
		unsigned int rsv_17 : 7;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG2A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG2A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG2A 0x25C
union CAMSVDMATOP_WDMA_RING_IMG2A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG2A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG2A 0x260
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG2A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG2A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG2A 0x264
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG2A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG2A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG2A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG2A 0x268
union CAMSVDMATOP_WDMA_RING_LINE_IMG2A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG2A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG2A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_STAT_TAG2 0x26C
union CAMSVDMATOP_DMA_INT_STAT_TAG2 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_IMG2 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_LEN2 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_FH2 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_IMG2 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_LEN2 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_FH2 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_STAT_TAG2 0x270
union CAMSVDMATOP_CCU_DMA_INT_STAT_TAG2 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_IMG2 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_LEN2 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_FH2 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_IMG2 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_LEN2 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_FH2 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG2A 0x274
union CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG2A {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_VLD_SIZE_IMG2A : 16;
		unsigned int CAMSVDMATOP_AXSLC_PERIOD_IMG2A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_TRIG_TAG2 0x278
union CAMSVDMATOP_DMA_INT_TRIG_TAG2 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_IMG2 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_LEN2 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_FH2 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_IMG2 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_LEN2 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_FH2 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SLC_CTRL_IMG2A 0x27C
union CAMSVDMATOP_WDMA_SLC_CTRL_IMG2A {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_CMD1_IMG2A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_AXSLC_CMD2_IMG2A : 5;
		unsigned int rsv_13 : 3;
		unsigned int CAMSVDMATOP_SLC_BID_IMG2A : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVDMATOP_SLC_GID_IMG2A : 7;
		unsigned int rsv_31 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG3A 0x280
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG3A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG3A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG3A 0x284
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG3A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG3A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_EN_TAG3 0x288
union CAMSVDMATOP_DMA_INT_EN_TAG3 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_IMG3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_LEN3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_FH3 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_IMG3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_LEN3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_FH3 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_EN_TAG3 0x28C
union CAMSVDMATOP_CCU_DMA_INT_EN_TAG3 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_IMG3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_LEN3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_FH3 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_IMG3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_LEN3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_FH3 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG3A 0x290
union CAMSVDMATOP_WDMA_BASIC_IMG3A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG3A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG3A : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG3A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG3A 0x298
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG3A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG3A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG3A : 8;
		unsigned int CAMSVDMATOP_AXSLC_EN_IMG3A : 1;
		unsigned int rsv_17 : 7;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG3A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG3A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG3A 0x29C
union CAMSVDMATOP_WDMA_RING_IMG3A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG3A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG3A 0x2A0
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG3A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG3A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG3A 0x2A4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG3A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG3A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG3A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG3A 0x2A8
union CAMSVDMATOP_WDMA_RING_LINE_IMG3A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG3A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG3A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_STAT_TAG3 0x2AC
union CAMSVDMATOP_DMA_INT_STAT_TAG3 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_IMG3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_LEN3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_FH3 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_IMG3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_LEN3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_FH3 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_STAT_TAG3 0x2B0
union CAMSVDMATOP_CCU_DMA_INT_STAT_TAG3 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_IMG3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_LEN3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_FH3 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_IMG3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_LEN3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_FH3 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG3A 0x2B4
union CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG3A {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_VLD_SIZE_IMG3A : 16;
		unsigned int CAMSVDMATOP_AXSLC_PERIOD_IMG3A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_TRIG_TAG3 0x2B8
union CAMSVDMATOP_DMA_INT_TRIG_TAG3 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_IMG3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_LEN3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_FH3 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_IMG3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_LEN3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_FH3 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SLC_CTRL_IMG3A 0x2BC
union CAMSVDMATOP_WDMA_SLC_CTRL_IMG3A {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_CMD1_IMG3A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_AXSLC_CMD2_IMG3A : 5;
		unsigned int rsv_13 : 3;
		unsigned int CAMSVDMATOP_SLC_BID_IMG3A : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVDMATOP_SLC_GID_IMG3A : 7;
		unsigned int rsv_31 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG4A 0x2C0
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG4A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG4A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG4A 0x2C4
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG4A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG4A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_EN_TAG4 0x2C8
union CAMSVDMATOP_DMA_INT_EN_TAG4 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_IMG4 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_LEN4 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_FH4 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_IMG4 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_LEN4 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_FH4 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_EN_TAG4 0x2CC
union CAMSVDMATOP_CCU_DMA_INT_EN_TAG4 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_IMG4 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_LEN4 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_FH4 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_IMG4 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_LEN4 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_FH4 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG4A 0x2D0
union CAMSVDMATOP_WDMA_BASIC_IMG4A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG4A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG4A : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG4A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG4A 0x2D8
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG4A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG4A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG4A : 8;
		unsigned int CAMSVDMATOP_AXSLC_EN_IMG4A : 1;
		unsigned int rsv_17 : 7;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG4A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG4A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG4A 0x2DC
union CAMSVDMATOP_WDMA_RING_IMG4A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG4A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG4A 0x2E0
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG4A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG4A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG4A 0x2E4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG4A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG4A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG4A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG4A 0x2E8
union CAMSVDMATOP_WDMA_RING_LINE_IMG4A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG4A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG4A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_STAT_TAG4 0x2EC
union CAMSVDMATOP_DMA_INT_STAT_TAG4 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_IMG4 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_LEN4 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_FH4 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_IMG4 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_LEN4 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_FH4 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_STAT_TAG4 0x2F0
union CAMSVDMATOP_CCU_DMA_INT_STAT_TAG4 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_IMG4 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_LEN4 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_FH4 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_IMG4 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_LEN4 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_FH4 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG4A 0x2F4
union CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG4A {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_VLD_SIZE_IMG4A : 16;
		unsigned int CAMSVDMATOP_AXSLC_PERIOD_IMG4A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_TRIG_TAG4 0x2F8
union CAMSVDMATOP_DMA_INT_TRIG_TAG4 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_IMG4 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_LEN4 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_FH4 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_IMG4 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_LEN4 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_FH4 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SLC_CTRL_IMG4A 0x2FC
union CAMSVDMATOP_WDMA_SLC_CTRL_IMG4A {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_CMD1_IMG4A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_AXSLC_CMD2_IMG4A : 5;
		unsigned int rsv_13 : 3;
		unsigned int CAMSVDMATOP_SLC_BID_IMG4A : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVDMATOP_SLC_GID_IMG4A : 7;
		unsigned int rsv_31 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG5A 0x300
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG5A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG5A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG5A 0x304
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG5A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG5A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_EN_TAG5 0x308
union CAMSVDMATOP_DMA_INT_EN_TAG5 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_IMG5 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_LEN5 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_FH5 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_IMG5 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_LEN5 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_FH5 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_EN_TAG5 0x30C
union CAMSVDMATOP_CCU_DMA_INT_EN_TAG5 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_IMG5 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_LEN5 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_FH5 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_IMG5 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_LEN5 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_FH5 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG5A 0x310
union CAMSVDMATOP_WDMA_BASIC_IMG5A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG5A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG5A : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG5A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG5A 0x318
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG5A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG5A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG5A : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG5A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG5A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG5A 0x31C
union CAMSVDMATOP_WDMA_RING_IMG5A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG5A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG5A 0x320
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG5A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG5A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG5A 0x324
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG5A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG5A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG5A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG5A 0x328
union CAMSVDMATOP_WDMA_RING_LINE_IMG5A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG5A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG5A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_STAT_TAG5 0x32C
union CAMSVDMATOP_DMA_INT_STAT_TAG5 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_IMG5 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_LEN5 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_FH5 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_IMG5 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_LEN5 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_FH5 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_STAT_TAG5 0x330
union CAMSVDMATOP_CCU_DMA_INT_STAT_TAG5 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_IMG5 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_LEN5 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_FH5 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_IMG5 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_LEN5 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_FH5 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_TRIG_TAG5 0x338
union CAMSVDMATOP_DMA_INT_TRIG_TAG5 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_IMG5 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_LEN5 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_FH5 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_IMG5 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_LEN5 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_FH5 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG6A 0x340
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG6A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG6A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG6A 0x344
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG6A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG6A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_EN_TAG6 0x348
union CAMSVDMATOP_DMA_INT_EN_TAG6 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_IMG6 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_LEN6 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_FH6 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_IMG6 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_LEN6 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_FH6 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_EN_TAG6 0x34C
union CAMSVDMATOP_CCU_DMA_INT_EN_TAG6 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_IMG6 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_LEN6 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_FH6 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_IMG6 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_LEN6 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_FH6 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG6A 0x350
union CAMSVDMATOP_WDMA_BASIC_IMG6A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG6A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG6A : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG6A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG6A 0x358
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG6A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG6A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG6A : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG6A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG6A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG6A 0x35C
union CAMSVDMATOP_WDMA_RING_IMG6A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG6A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG6A 0x360
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG6A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG6A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG6A 0x364
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG6A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG6A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG6A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG6A 0x368
union CAMSVDMATOP_WDMA_RING_LINE_IMG6A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG6A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG6A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_STAT_TAG6 0x36C
union CAMSVDMATOP_DMA_INT_STAT_TAG6 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_IMG6 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_LEN6 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_FH6 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_IMG6 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_LEN6 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_FH6 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_STAT_TAG6 0x370
union CAMSVDMATOP_CCU_DMA_INT_STAT_TAG6 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_IMG6 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_LEN6 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_FH6 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_IMG6 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_LEN6 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_FH6 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_TRIG_TAG6 0x378
union CAMSVDMATOP_DMA_INT_TRIG_TAG6 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_IMG6 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_LEN6 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_FH6 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_IMG6 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_LEN6 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_FH6 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG7A 0x380
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG7A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG7A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG7A 0x384
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG7A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG7A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_EN_TAG7 0x388
union CAMSVDMATOP_DMA_INT_EN_TAG7 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_IMG7 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_LEN7 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_FH7 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_IMG7 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_LEN7 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_FH7 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_EN_TAG7 0x38C
union CAMSVDMATOP_CCU_DMA_INT_EN_TAG7 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_IMG7 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_LEN7 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_FH7 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_IMG7 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_LEN7 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_FH7 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG7A 0x390
union CAMSVDMATOP_WDMA_BASIC_IMG7A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG7A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG7A : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG7A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG7A 0x398
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG7A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG7A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG7A : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG7A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG7A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG7A 0x39C
union CAMSVDMATOP_WDMA_RING_IMG7A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG7A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG7A 0x3A0
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG7A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG7A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG7A 0x3A4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG7A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG7A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG7A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG7A 0x3A8
union CAMSVDMATOP_WDMA_RING_LINE_IMG7A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG7A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG7A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_STAT_TAG7 0x3AC
union CAMSVDMATOP_DMA_INT_STAT_TAG7 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_IMG7 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_LEN7 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_FH7 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_IMG7 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_LEN7 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_FH7 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_STAT_TAG7 0x3B0
union CAMSVDMATOP_CCU_DMA_INT_STAT_TAG7 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_IMG7 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_LEN7 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_FH7 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_IMG7 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_LEN7 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_FH7 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_TRIG_TAG7 0x3B8
union CAMSVDMATOP_DMA_INT_TRIG_TAG7 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_IMG7 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_LEN7 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_FH7 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_IMG7 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_LEN7 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_FH7 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG8A 0x3C0
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG8A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG8A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG8A 0x3C4
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG8A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG8A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_EN_TAG8 0x3C8
union CAMSVDMATOP_DMA_INT_EN_TAG8 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_IMG8 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_LEN8 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_FH8 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_IMG8 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_LEN8 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_FH8 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_EN_TAG8 0x3CC
union CAMSVDMATOP_CCU_DMA_INT_EN_TAG8 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_IMG8 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_LEN8 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_FH8 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_IMG8 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_LEN8 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_FH8 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG8A 0x3D0
union CAMSVDMATOP_WDMA_BASIC_IMG8A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG8A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG8A : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG8A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG8A 0x3D8
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG8A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG8A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG8A : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG8A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG8A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG8A 0x3DC
union CAMSVDMATOP_WDMA_RING_IMG8A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG8A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG8A 0x3E0
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG8A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG8A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG8A 0x3E4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG8A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG8A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG8A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG8A 0x3E8
union CAMSVDMATOP_WDMA_RING_LINE_IMG8A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG8A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG8A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_STAT_TAG8 0x3EC
union CAMSVDMATOP_DMA_INT_STAT_TAG8 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_IMG8 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_LEN8 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_FH8 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_IMG8 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_LEN8 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_FH8 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_STAT_TAG8 0x3F0
union CAMSVDMATOP_CCU_DMA_INT_STAT_TAG8 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_IMG8 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_LEN8 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_FH8 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_IMG8 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_LEN8 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_FH8 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_TRIG_TAG8 0x3F8
union CAMSVDMATOP_DMA_INT_TRIG_TAG8 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_IMG8 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_LEN8 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_FH8 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_IMG8 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_LEN8 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_FH8 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG9A 0x400
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG9A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG9A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG9A 0x404
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG9A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG9A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_EN_TAG9 0x408
union CAMSVDMATOP_DMA_INT_EN_TAG9 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_IMG9 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_LEN9 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_FH9 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_IMG9 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_LEN9 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_FH9 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_EN_TAG9 0x40C
union CAMSVDMATOP_CCU_DMA_INT_EN_TAG9 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_IMG9 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_LEN9 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_FH9 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_IMG9 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_LEN9 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_FH9 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG9A 0x410
union CAMSVDMATOP_WDMA_BASIC_IMG9A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG9A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG9A : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG9A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG9A 0x418
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG9A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG9A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG9A : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG9A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG9A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG9A 0x41C
union CAMSVDMATOP_WDMA_RING_IMG9A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG9A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG9A 0x420
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG9A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG9A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG9A 0x424
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG9A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG9A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG9A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG9A 0x428
union CAMSVDMATOP_WDMA_RING_LINE_IMG9A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG9A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG9A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_STAT_TAG9 0x42C
union CAMSVDMATOP_DMA_INT_STAT_TAG9 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_IMG9 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_LEN9 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_FH9 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_IMG9 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_LEN9 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_FH9 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_STAT_TAG9 0x430
union CAMSVDMATOP_CCU_DMA_INT_STAT_TAG9 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_IMG9 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_LEN9 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_FH9 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_IMG9 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_LEN9 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_FH9 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_TRIG_TAG9 0x438
union CAMSVDMATOP_DMA_INT_TRIG_TAG9 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_IMG9 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_LEN9 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_FH9 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_IMG9 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_LEN9 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_FH9 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG10A 0x440
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG10A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG10A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG10A 0x444
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG10A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG10A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_EN_TAG10 0x448
union CAMSVDMATOP_DMA_INT_EN_TAG10 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_IMG10 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_LEN10 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_FH10 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_IMG10 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_LEN10 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_FH10 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_EN_TAG10 0x44C
union CAMSVDMATOP_CCU_DMA_INT_EN_TAG10 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_IMG10 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_LEN10 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_FH10 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_IMG10 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_LEN10 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_FH10 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG10A 0x450
union CAMSVDMATOP_WDMA_BASIC_IMG10A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG10A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG10A : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG10A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG10A 0x458
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG10A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG10A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG10A : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG10A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG10A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG10A 0x45C
union CAMSVDMATOP_WDMA_RING_IMG10A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG10A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG10A 0x460
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG10A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG10A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG10A 0x464
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG10A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG10A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG10A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG10A 0x468
union CAMSVDMATOP_WDMA_RING_LINE_IMG10A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG10A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG10A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_STAT_TAG10 0x46C
union CAMSVDMATOP_DMA_INT_STAT_TAG10 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_IMG10 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_LEN10 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_FH10 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_IMG10 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_LEN10 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_FH10 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_STAT_TAG10 0x470
union CAMSVDMATOP_CCU_DMA_INT_STAT_TAG10 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_IMG10 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_LEN10 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_FH10 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_IMG10 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_LEN10 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_FH10 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_TRIG_TAG10 0x478
union CAMSVDMATOP_DMA_INT_TRIG_TAG10 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_IMG10 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_LEN10 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_FH10 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_IMG10 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_LEN10 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_FH10 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG11A 0x480
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG11A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG11A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG11A 0x484
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG11A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG11A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_EN_TAG11 0x488
union CAMSVDMATOP_DMA_INT_EN_TAG11 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_IMG11 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_LEN11 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_FH11 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_IMG11 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_LEN11 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_FH11 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_EN_TAG11 0x48C
union CAMSVDMATOP_CCU_DMA_INT_EN_TAG11 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_IMG11 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_LEN11 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_FH11 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_IMG11 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_LEN11 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_FH11 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG11A 0x490
union CAMSVDMATOP_WDMA_BASIC_IMG11A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG11A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG11A : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG11A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG11A 0x498
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG11A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG11A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG11A : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG11A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG11A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG11A 0x49C
union CAMSVDMATOP_WDMA_RING_IMG11A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG11A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG11A 0x4A0
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG11A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG11A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG11A 0x4A4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG11A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG11A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG11A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG11A 0x4A8
union CAMSVDMATOP_WDMA_RING_LINE_IMG11A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG11A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG11A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_STAT_TAG11 0x4AC
union CAMSVDMATOP_DMA_INT_STAT_TAG11 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_IMG11 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_LEN11 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_FH11 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_IMG11 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_LEN11 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_FH11 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_STAT_TAG11 0x4B0
union CAMSVDMATOP_CCU_DMA_INT_STAT_TAG11 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_IMG11 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_LEN11 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_FH11 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_IMG11 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_LEN11 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_FH11 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_TRIG_TAG11 0x4B8
union CAMSVDMATOP_DMA_INT_TRIG_TAG11 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_IMG11 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_LEN11 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_FH11 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_IMG11 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_LEN11 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_FH11 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG12A 0x4C0
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG12A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG12A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG12A 0x4C4
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG12A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG12A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_EN_TAG12 0x4C8
union CAMSVDMATOP_DMA_INT_EN_TAG12 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_IMG12 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_LEN12 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_FH12 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_IMG12 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_LEN12 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_FH12 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_EN_TAG12 0x4CC
union CAMSVDMATOP_CCU_DMA_INT_EN_TAG12 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_IMG12 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_LEN12 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_FH12 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_IMG12 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_LEN12 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_FH12 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG12A 0x4D0
union CAMSVDMATOP_WDMA_BASIC_IMG12A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG12A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG12A : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG12A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG12A 0x4D8
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG12A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG12A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG12A : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG12A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG12A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG12A 0x4DC
union CAMSVDMATOP_WDMA_RING_IMG12A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG12A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG12A 0x4E0
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG12A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG12A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG12A 0x4E4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG12A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG12A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG12A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG12A 0x4E8
union CAMSVDMATOP_WDMA_RING_LINE_IMG12A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG12A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG12A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_STAT_TAG12 0x4EC
union CAMSVDMATOP_DMA_INT_STAT_TAG12 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_IMG12 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_LEN12 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_FH12 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_IMG12 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_LEN12 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_FH12 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_STAT_TAG12 0x4F0
union CAMSVDMATOP_CCU_DMA_INT_STAT_TAG12 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_IMG12 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_LEN12 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_FH12 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_IMG12 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_LEN12 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_FH12 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_TRIG_TAG12 0x4F8
union CAMSVDMATOP_DMA_INT_TRIG_TAG12 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_IMG12 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_LEN12 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_FH12 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_IMG12 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_LEN12 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_FH12 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG13A 0x500
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG13A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG13A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG13A 0x504
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG13A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG13A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_EN_TAG13 0x508
union CAMSVDMATOP_DMA_INT_EN_TAG13 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_IMG13 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_LEN13 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_FH13 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_IMG13 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_LEN13 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_FH13 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_EN_TAG13 0x50C
union CAMSVDMATOP_CCU_DMA_INT_EN_TAG13 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_IMG13 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_LEN13 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_FH13 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_IMG13 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_LEN13 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_FH13 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG13A 0x510
union CAMSVDMATOP_WDMA_BASIC_IMG13A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG13A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG13A : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG13A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG13A 0x518
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG13A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG13A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG13A : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG13A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG13A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG13A 0x51C
union CAMSVDMATOP_WDMA_RING_IMG13A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG13A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG13A 0x520
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG13A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG13A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG13A 0x524
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG13A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG13A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG13A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG13A 0x528
union CAMSVDMATOP_WDMA_RING_LINE_IMG13A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG13A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG13A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_STAT_TAG13 0x52C
union CAMSVDMATOP_DMA_INT_STAT_TAG13 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_IMG13 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_LEN13 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_FH13 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_IMG13 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_LEN13 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_FH13 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_STAT_TAG13 0x530
union CAMSVDMATOP_CCU_DMA_INT_STAT_TAG13 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_IMG13 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_LEN13 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_FH13 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_IMG13 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_LEN13 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_FH13 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_TRIG_TAG13 0x538
union CAMSVDMATOP_DMA_INT_TRIG_TAG13 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_IMG13 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_LEN13 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_FH13 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_IMG13 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_LEN13 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_FH13 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG14A 0x540
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG14A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG14A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG14A 0x544
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG14A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG14A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_EN_TAG14 0x548
union CAMSVDMATOP_DMA_INT_EN_TAG14 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_IMG14 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_LEN14 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_FH14 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_IMG14 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_LEN14 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_FH14 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_EN_TAG14 0x54C
union CAMSVDMATOP_CCU_DMA_INT_EN_TAG14 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_IMG14 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_LEN14 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_FH14 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_IMG14 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_LEN14 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_FH14 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG14A 0x550
union CAMSVDMATOP_WDMA_BASIC_IMG14A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG14A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG14A : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG14A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG14A 0x558
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG14A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG14A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG14A : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG14A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG14A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG14A 0x55C
union CAMSVDMATOP_WDMA_RING_IMG14A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG14A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG14A 0x560
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG14A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG14A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG14A 0x564
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG14A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG14A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG14A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG14A 0x568
union CAMSVDMATOP_WDMA_RING_LINE_IMG14A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG14A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG14A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_STAT_TAG14 0x56C
union CAMSVDMATOP_DMA_INT_STAT_TAG14 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_IMG14 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_LEN14 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_FH14 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_IMG14 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_LEN14 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_FH14 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_STAT_TAG14 0x570
union CAMSVDMATOP_CCU_DMA_INT_STAT_TAG14 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_IMG14 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_LEN14 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_FH14 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_IMG14 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_LEN14 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_FH14 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_TRIG_TAG14 0x578
union CAMSVDMATOP_DMA_INT_TRIG_TAG14 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_IMG14 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_LEN14 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_FH14 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_IMG14 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_LEN14 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_FH14 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG15A 0x580
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG15A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG15A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG15A 0x584
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG15A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG15A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_EN_TAG15 0x588
union CAMSVDMATOP_DMA_INT_EN_TAG15 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_IMG15 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_LEN15 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_FH15 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_IMG15 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_LEN15 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_FH15 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_EN_TAG15 0x58C
union CAMSVDMATOP_CCU_DMA_INT_EN_TAG15 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_IMG15 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_LEN15 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_FH15 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_IMG15 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_LEN15 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_FH15 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG15A 0x590
union CAMSVDMATOP_WDMA_BASIC_IMG15A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG15A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG15A : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG15A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG15A 0x598
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG15A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG15A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG15A : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG15A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG15A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG15A 0x59C
union CAMSVDMATOP_WDMA_RING_IMG15A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG15A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG15A 0x5A0
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG15A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG15A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG15A 0x5A4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG15A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG15A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG15A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG15A 0x5A8
union CAMSVDMATOP_WDMA_RING_LINE_IMG15A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG15A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG15A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_STAT_TAG15 0x5AC
union CAMSVDMATOP_DMA_INT_STAT_TAG15 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_IMG15 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_LEN15 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_FH15 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_IMG15 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_LEN15 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_FH15 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_STAT_TAG15 0x5B0
union CAMSVDMATOP_CCU_DMA_INT_STAT_TAG15 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_IMG15 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_LEN15 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_FH15 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_IMG15 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_LEN15 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_FH15 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_TRIG_TAG15 0x5B8
union CAMSVDMATOP_DMA_INT_TRIG_TAG15 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_IMG15 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_LEN15 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_FH15 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_IMG15 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_LEN15 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_FH15 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG16A 0x5C0
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG16A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG16A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG16A 0x5C4
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG16A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG16A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_EN_TAG16 0x5C8
union CAMSVDMATOP_DMA_INT_EN_TAG16 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_IMG16 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_LEN16 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_EN_FH16 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_IMG16 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_LEN16 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_EN_FH16 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_EN_TAG16 0x5CC
union CAMSVDMATOP_CCU_DMA_INT_EN_TAG16 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_IMG16 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_LEN16 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_EN_FH16 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_IMG16 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_LEN16 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_EN_FH16 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG16A 0x5D0
union CAMSVDMATOP_WDMA_BASIC_IMG16A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG16A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG16A : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG16A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG16A 0x5D8
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG16A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG16A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG16A : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG16A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG16A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG16A 0x5DC
union CAMSVDMATOP_WDMA_RING_IMG16A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG16A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG16A 0x5E0
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG16A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG16A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG16A 0x5E4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG16A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG16A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG16A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG16A 0x5E8
union CAMSVDMATOP_WDMA_RING_LINE_IMG16A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG16A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG16A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_STAT_TAG16 0x5EC
union CAMSVDMATOP_DMA_INT_STAT_TAG16 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_IMG16 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_LEN16 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_DONE_STAT_FH16 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_IMG16 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_LEN16 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_ERR_STAT_FH16 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_CCU_DMA_INT_STAT_TAG16 0x5F0
union CAMSVDMATOP_CCU_DMA_INT_STAT_TAG16 {
	struct {
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_IMG16 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_LEN16 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_DONE_STAT_FH16 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_IMG16 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_LEN16 : 1;
		unsigned int CAMSVDMATOP_CCU_DMA_INT_ERR_STAT_FH16 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_DMA_INT_TRIG_TAG16 0x5F8
union CAMSVDMATOP_DMA_INT_TRIG_TAG16 {
	struct {
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_IMG16 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_LEN16 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_DONE_FH16 : 1;
		unsigned int rsv_3 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_IMG16 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_LEN16 : 1;
		unsigned int CAMSVDMATOP_DMA_INT_TRIG_ERR_FH16 : 1;
		unsigned int rsv_7 : 25;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG1B 0x600
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG1B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG1B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG1B 0x604
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG1B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG1B : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG1B 0x610
union CAMSVDMATOP_WDMA_BASIC_IMG1B {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG1B : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG1B : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG1B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG1B 0x618
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG1B {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG1B : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG1B : 8;
		unsigned int CAMSVDMATOP_AXSLC_EN_IMG1B : 1;
		unsigned int rsv_17 : 7;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG1B : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG1B : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG1B 0x61C
union CAMSVDMATOP_WDMA_RING_IMG1B {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG1B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG1B 0x620
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG1B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG1B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG1B 0x624
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG1B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG1B : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG1B : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG1B 0x628
union CAMSVDMATOP_WDMA_RING_LINE_IMG1B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG1B : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG1B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG1B 0x634
union CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG1B {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_VLD_SIZE_IMG1B : 16;
		unsigned int CAMSVDMATOP_AXSLC_PERIOD_IMG1B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SLC_CTRL_IMG1B 0x63C
union CAMSVDMATOP_WDMA_SLC_CTRL_IMG1B {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_CMD1_IMG1B : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_AXSLC_CMD2_IMG1B : 5;
		unsigned int rsv_13 : 3;
		unsigned int CAMSVDMATOP_SLC_BID_IMG1B : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVDMATOP_SLC_GID_IMG1B : 7;
		unsigned int rsv_31 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG2B 0x640
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG2B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG2B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG2B 0x644
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG2B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG2B : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG2B 0x650
union CAMSVDMATOP_WDMA_BASIC_IMG2B {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG2B : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG2B : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG2B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG2B 0x658
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG2B {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG2B : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG2B : 8;
		unsigned int CAMSVDMATOP_AXSLC_EN_IMG2B : 1;
		unsigned int rsv_17 : 7;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG2B : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG2B : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG2B 0x65C
union CAMSVDMATOP_WDMA_RING_IMG2B {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG2B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG2B 0x660
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG2B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG2B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG2B 0x664
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG2B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG2B : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG2B : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG2B 0x668
union CAMSVDMATOP_WDMA_RING_LINE_IMG2B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG2B : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG2B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG2B 0x674
union CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG2B {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_VLD_SIZE_IMG2B : 16;
		unsigned int CAMSVDMATOP_AXSLC_PERIOD_IMG2B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SLC_CTRL_IMG2B 0x67C
union CAMSVDMATOP_WDMA_SLC_CTRL_IMG2B {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_CMD1_IMG2B : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_AXSLC_CMD2_IMG2B : 5;
		unsigned int rsv_13 : 3;
		unsigned int CAMSVDMATOP_SLC_BID_IMG2B : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVDMATOP_SLC_GID_IMG2B : 7;
		unsigned int rsv_31 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG3B 0x680
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG3B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG3B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG3B 0x684
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG3B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG3B : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG3B 0x690
union CAMSVDMATOP_WDMA_BASIC_IMG3B {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG3B : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG3B : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG3B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG3B 0x698
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG3B {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG3B : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG3B : 8;
		unsigned int CAMSVDMATOP_AXSLC_EN_IMG3B : 1;
		unsigned int rsv_17 : 7;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG3B : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG3B : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG3B 0x69C
union CAMSVDMATOP_WDMA_RING_IMG3B {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG3B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG3B 0x6A0
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG3B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG3B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG3B 0x6A4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG3B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG3B : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG3B : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG3B 0x6A8
union CAMSVDMATOP_WDMA_RING_LINE_IMG3B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG3B : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG3B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG3B 0x6B4
union CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG3B {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_VLD_SIZE_IMG3B : 16;
		unsigned int CAMSVDMATOP_AXSLC_PERIOD_IMG3B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SLC_CTRL_IMG3B 0x6BC
union CAMSVDMATOP_WDMA_SLC_CTRL_IMG3B {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_CMD1_IMG3B : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_AXSLC_CMD2_IMG3B : 5;
		unsigned int rsv_13 : 3;
		unsigned int CAMSVDMATOP_SLC_BID_IMG3B : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVDMATOP_SLC_GID_IMG3B : 7;
		unsigned int rsv_31 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG4B 0x6C0
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG4B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG4B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG4B 0x6C4
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG4B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG4B : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG4B 0x6D0
union CAMSVDMATOP_WDMA_BASIC_IMG4B {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG4B : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG4B : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG4B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG4B 0x6D8
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG4B {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG4B : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG4B : 8;
		unsigned int CAMSVDMATOP_AXSLC_EN_IMG4B : 1;
		unsigned int rsv_17 : 7;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG4B : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG4B : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG4B 0x6DC
union CAMSVDMATOP_WDMA_RING_IMG4B {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG4B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG4B 0x6E0
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG4B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG4B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG4B 0x6E4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG4B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG4B : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG4B : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG4B 0x6E8
union CAMSVDMATOP_WDMA_RING_LINE_IMG4B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG4B : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG4B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG4B 0x6F4
union CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG4B {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_VLD_SIZE_IMG4B : 16;
		unsigned int CAMSVDMATOP_AXSLC_PERIOD_IMG4B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SLC_CTRL_IMG4B 0x6FC
union CAMSVDMATOP_WDMA_SLC_CTRL_IMG4B {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_CMD1_IMG4B : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_AXSLC_CMD2_IMG4B : 5;
		unsigned int rsv_13 : 3;
		unsigned int CAMSVDMATOP_SLC_BID_IMG4B : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVDMATOP_SLC_GID_IMG4B : 7;
		unsigned int rsv_31 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG5B 0x700
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG5B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG5B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG5B 0x704
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG5B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG5B : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG5B 0x710
union CAMSVDMATOP_WDMA_BASIC_IMG5B {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG5B : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG5B : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG5B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG5B 0x718
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG5B {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG5B : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG5B : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG5B : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG5B : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG5B 0x71C
union CAMSVDMATOP_WDMA_RING_IMG5B {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG5B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG5B 0x720
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG5B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG5B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG5B 0x724
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG5B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG5B : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG5B : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG5B 0x728
union CAMSVDMATOP_WDMA_RING_LINE_IMG5B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG5B : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG5B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG6B 0x740
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG6B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG6B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG6B 0x744
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG6B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG6B : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG6B 0x750
union CAMSVDMATOP_WDMA_BASIC_IMG6B {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG6B : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG6B : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG6B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG6B 0x758
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG6B {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG6B : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG6B : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG6B : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG6B : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG6B 0x75C
union CAMSVDMATOP_WDMA_RING_IMG6B {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG6B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG6B 0x760
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG6B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG6B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG6B 0x764
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG6B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG6B : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG6B : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG6B 0x768
union CAMSVDMATOP_WDMA_RING_LINE_IMG6B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG6B : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG6B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG1C 0x800
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG1C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG1C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG1C 0x804
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG1C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG1C : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG1C 0x810
union CAMSVDMATOP_WDMA_BASIC_IMG1C {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG1C : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG1C : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG1C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG1C 0x818
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG1C {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG1C : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG1C : 8;
		unsigned int CAMSVDMATOP_AXSLC_EN_IMG1C : 1;
		unsigned int rsv_17 : 7;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG1C : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG1C : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG1C 0x81C
union CAMSVDMATOP_WDMA_RING_IMG1C {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG1C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG1C 0x820
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG1C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG1C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG1C 0x824
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG1C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG1C : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG1C : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG1C 0x828
union CAMSVDMATOP_WDMA_RING_LINE_IMG1C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG1C : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG1C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG1C 0x834
union CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG1C {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_VLD_SIZE_IMG1C : 16;
		unsigned int CAMSVDMATOP_AXSLC_PERIOD_IMG1C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SLC_CTRL_IMG1C 0x83C
union CAMSVDMATOP_WDMA_SLC_CTRL_IMG1C {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_CMD1_IMG1C : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_AXSLC_CMD2_IMG1C : 5;
		unsigned int rsv_13 : 3;
		unsigned int CAMSVDMATOP_SLC_BID_IMG1C : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVDMATOP_SLC_GID_IMG1C : 7;
		unsigned int rsv_31 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG2C 0x840
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG2C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG2C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG2C 0x844
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG2C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG2C : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG2C 0x850
union CAMSVDMATOP_WDMA_BASIC_IMG2C {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG2C : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG2C : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG2C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG2C 0x858
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG2C {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG2C : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG2C : 8;
		unsigned int CAMSVDMATOP_AXSLC_EN_IMG2C : 1;
		unsigned int rsv_17 : 7;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG2C : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG2C : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG2C 0x85C
union CAMSVDMATOP_WDMA_RING_IMG2C {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG2C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG2C 0x860
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG2C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG2C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG2C 0x864
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG2C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG2C : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG2C : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG2C 0x868
union CAMSVDMATOP_WDMA_RING_LINE_IMG2C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG2C : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG2C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG2C 0x874
union CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG2C {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_VLD_SIZE_IMG2C : 16;
		unsigned int CAMSVDMATOP_AXSLC_PERIOD_IMG2C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SLC_CTRL_IMG2C 0x87C
union CAMSVDMATOP_WDMA_SLC_CTRL_IMG2C {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_CMD1_IMG2C : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_AXSLC_CMD2_IMG2C : 5;
		unsigned int rsv_13 : 3;
		unsigned int CAMSVDMATOP_SLC_BID_IMG2C : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVDMATOP_SLC_GID_IMG2C : 7;
		unsigned int rsv_31 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG3C 0x880
union CAMSVDMATOP_WDMA_BASE_ADDR_IMG3C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_IMG3C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG3C 0x884
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG3C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_IMG3C : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_IMG3C 0x890
union CAMSVDMATOP_WDMA_BASIC_IMG3C {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_IMG3C : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_IMG3C : 8;
		unsigned int CAMSVDMATOP_STRIDE_IMG3C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG3C 0x898
union CAMSVDMATOP_WDMA_SPECIAL_EN_IMG3C {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_IMG3C : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_IMG3C : 8;
		unsigned int CAMSVDMATOP_AXSLC_EN_IMG3C : 1;
		unsigned int rsv_17 : 7;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_IMG3C : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_IMG3C : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_IMG3C 0x89C
union CAMSVDMATOP_WDMA_RING_IMG3C {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_IMG3C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_IMG3C 0x8A0
union CAMSVDMATOP_WDMA_RING_START_ADDR_IMG3C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_IMG3C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG3C 0x8A4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_IMG3C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_IMG3C : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_IMG3C : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_IMG3C 0x8A8
union CAMSVDMATOP_WDMA_RING_LINE_IMG3C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_IMG3C : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_IMG3C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG3C 0x8B4
union CAMSVDMATOP_WDMA_AXSLC_SIZE_IMG3C {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_VLD_SIZE_IMG3C : 16;
		unsigned int CAMSVDMATOP_AXSLC_PERIOD_IMG3C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SLC_CTRL_IMG3C 0x8BC
union CAMSVDMATOP_WDMA_SLC_CTRL_IMG3C {
	struct {
		unsigned int CAMSVDMATOP_AXSLC_CMD1_IMG3C : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_AXSLC_CMD2_IMG3C : 5;
		unsigned int rsv_13 : 3;
		unsigned int CAMSVDMATOP_SLC_BID_IMG3C : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVDMATOP_SLC_GID_IMG3C : 7;
		unsigned int rsv_31 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN1A 0x900
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN1A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN1A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN1A 0x904
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN1A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN1A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN1A 0x910
union CAMSVDMATOP_WDMA_BASIC_LEN1A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN1A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN1A : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN1A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN1A 0x918
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN1A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN1A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN1A : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN1A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN1A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN1A 0x91C
union CAMSVDMATOP_WDMA_RING_LEN1A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN1A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN1A 0x920
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN1A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN1A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN1A 0x924
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN1A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN1A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN1A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN1A 0x928
union CAMSVDMATOP_WDMA_RING_LINE_LEN1A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN1A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN1A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN2A 0x940
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN2A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN2A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN2A 0x944
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN2A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN2A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN2A 0x950
union CAMSVDMATOP_WDMA_BASIC_LEN2A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN2A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN2A : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN2A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN2A 0x958
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN2A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN2A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN2A : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN2A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN2A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN2A 0x95C
union CAMSVDMATOP_WDMA_RING_LEN2A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN2A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN2A 0x960
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN2A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN2A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN2A 0x964
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN2A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN2A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN2A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN2A 0x968
union CAMSVDMATOP_WDMA_RING_LINE_LEN2A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN2A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN2A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN3A 0x980
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN3A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN3A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN3A 0x984
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN3A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN3A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN3A 0x990
union CAMSVDMATOP_WDMA_BASIC_LEN3A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN3A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN3A : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN3A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN3A 0x998
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN3A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN3A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN3A : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN3A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN3A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN3A 0x99C
union CAMSVDMATOP_WDMA_RING_LEN3A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN3A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN3A 0x9A0
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN3A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN3A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN3A 0x9A4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN3A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN3A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN3A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN3A 0x9A8
union CAMSVDMATOP_WDMA_RING_LINE_LEN3A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN3A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN3A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN4A 0x9C0
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN4A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN4A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN4A 0x9C4
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN4A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN4A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN4A 0x9D0
union CAMSVDMATOP_WDMA_BASIC_LEN4A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN4A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN4A : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN4A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN4A 0x9D8
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN4A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN4A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN4A : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN4A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN4A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN4A 0x9DC
union CAMSVDMATOP_WDMA_RING_LEN4A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN4A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN4A 0x9E0
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN4A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN4A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN4A 0x9E4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN4A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN4A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN4A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN4A 0x9E8
union CAMSVDMATOP_WDMA_RING_LINE_LEN4A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN4A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN4A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN5A 0xA00
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN5A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN5A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN5A 0xA04
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN5A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN5A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN5A 0xA10
union CAMSVDMATOP_WDMA_BASIC_LEN5A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN5A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN5A : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN5A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN5A 0xA18
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN5A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN5A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN5A : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN5A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN5A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN5A 0xA1C
union CAMSVDMATOP_WDMA_RING_LEN5A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN5A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN5A 0xA20
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN5A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN5A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN5A 0xA24
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN5A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN5A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN5A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN5A 0xA28
union CAMSVDMATOP_WDMA_RING_LINE_LEN5A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN5A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN5A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN6A 0xA40
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN6A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN6A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN6A 0xA44
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN6A {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN6A : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN6A 0xA50
union CAMSVDMATOP_WDMA_BASIC_LEN6A {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN6A : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN6A : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN6A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN6A 0xA58
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN6A {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN6A : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN6A : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN6A : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN6A : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN6A 0xA5C
union CAMSVDMATOP_WDMA_RING_LEN6A {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN6A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN6A 0xA60
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN6A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN6A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN6A 0xA64
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN6A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN6A : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN6A : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN6A 0xA68
union CAMSVDMATOP_WDMA_RING_LINE_LEN6A {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN6A : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN6A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN1B 0xB00
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN1B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN1B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN1B 0xB04
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN1B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN1B : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN1B 0xB10
union CAMSVDMATOP_WDMA_BASIC_LEN1B {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN1B : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN1B : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN1B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN1B 0xB18
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN1B {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN1B : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN1B : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN1B : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN1B : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN1B 0xB1C
union CAMSVDMATOP_WDMA_RING_LEN1B {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN1B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN1B 0xB20
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN1B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN1B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN1B 0xB24
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN1B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN1B : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN1B : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN1B 0xB28
union CAMSVDMATOP_WDMA_RING_LINE_LEN1B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN1B : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN1B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN2B 0xB40
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN2B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN2B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN2B 0xB44
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN2B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN2B : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN2B 0xB50
union CAMSVDMATOP_WDMA_BASIC_LEN2B {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN2B : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN2B : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN2B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN2B 0xB58
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN2B {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN2B : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN2B : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN2B : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN2B : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN2B 0xB5C
union CAMSVDMATOP_WDMA_RING_LEN2B {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN2B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN2B 0xB60
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN2B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN2B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN2B 0xB64
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN2B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN2B : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN2B : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN2B 0xB68
union CAMSVDMATOP_WDMA_RING_LINE_LEN2B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN2B : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN2B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN3B 0xB80
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN3B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN3B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN3B 0xB84
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN3B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN3B : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN3B 0xB90
union CAMSVDMATOP_WDMA_BASIC_LEN3B {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN3B : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN3B : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN3B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN3B 0xB98
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN3B {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN3B : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN3B : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN3B : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN3B : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN3B 0xB9C
union CAMSVDMATOP_WDMA_RING_LEN3B {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN3B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN3B 0xBA0
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN3B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN3B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN3B 0xBA4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN3B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN3B : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN3B : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN3B 0xBA8
union CAMSVDMATOP_WDMA_RING_LINE_LEN3B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN3B : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN3B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN4B 0xBC0
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN4B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN4B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN4B 0xBC4
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN4B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN4B : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN4B 0xBD0
union CAMSVDMATOP_WDMA_BASIC_LEN4B {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN4B : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN4B : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN4B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN4B 0xBD8
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN4B {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN4B : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN4B : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN4B : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN4B : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN4B 0xBDC
union CAMSVDMATOP_WDMA_RING_LEN4B {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN4B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN4B 0xBE0
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN4B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN4B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN4B 0xBE4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN4B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN4B : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN4B : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN4B 0xBE8
union CAMSVDMATOP_WDMA_RING_LINE_LEN4B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN4B : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN4B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN5B 0xC00
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN5B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN5B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN5B 0xC04
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN5B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN5B : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN5B 0xC10
union CAMSVDMATOP_WDMA_BASIC_LEN5B {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN5B : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN5B : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN5B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN5B 0xC18
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN5B {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN5B : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN5B : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN5B : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN5B : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN5B 0xC1C
union CAMSVDMATOP_WDMA_RING_LEN5B {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN5B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN5B 0xC20
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN5B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN5B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN5B 0xC24
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN5B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN5B : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN5B : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN5B 0xC28
union CAMSVDMATOP_WDMA_RING_LINE_LEN5B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN5B : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN5B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN6B 0xC40
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN6B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN6B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN6B 0xC44
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN6B {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN6B : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN6B 0xC50
union CAMSVDMATOP_WDMA_BASIC_LEN6B {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN6B : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN6B : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN6B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN6B 0xC58
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN6B {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN6B : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN6B : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN6B : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN6B : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN6B 0xC5C
union CAMSVDMATOP_WDMA_RING_LEN6B {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN6B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN6B 0xC60
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN6B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN6B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN6B 0xC64
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN6B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN6B : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN6B : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN6B 0xC68
union CAMSVDMATOP_WDMA_RING_LINE_LEN6B {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN6B : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN6B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN1C 0xD00
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN1C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN1C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN1C 0xD04
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN1C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN1C : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN1C 0xD10
union CAMSVDMATOP_WDMA_BASIC_LEN1C {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN1C : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN1C : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN1C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN1C 0xD18
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN1C {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN1C : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN1C : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN1C : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN1C : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN1C 0xD1C
union CAMSVDMATOP_WDMA_RING_LEN1C {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN1C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN1C 0xD20
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN1C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN1C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN1C 0xD24
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN1C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN1C : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN1C : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN1C 0xD28
union CAMSVDMATOP_WDMA_RING_LINE_LEN1C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN1C : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN1C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN2C 0xD40
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN2C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN2C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN2C 0xD44
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN2C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN2C : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN2C 0xD50
union CAMSVDMATOP_WDMA_BASIC_LEN2C {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN2C : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN2C : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN2C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN2C 0xD58
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN2C {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN2C : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN2C : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN2C : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN2C : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN2C 0xD5C
union CAMSVDMATOP_WDMA_RING_LEN2C {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN2C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN2C 0xD60
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN2C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN2C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN2C 0xD64
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN2C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN2C : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN2C : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN2C 0xD68
union CAMSVDMATOP_WDMA_RING_LINE_LEN2C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN2C : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN2C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN3C 0xD80
union CAMSVDMATOP_WDMA_BASE_ADDR_LEN3C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_LEN3C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN3C 0xD84
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN3C {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_LEN3C : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_LEN3C 0xD90
union CAMSVDMATOP_WDMA_BASIC_LEN3C {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_LEN3C : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_LEN3C : 8;
		unsigned int CAMSVDMATOP_STRIDE_LEN3C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_LEN3C 0xD98
union CAMSVDMATOP_WDMA_SPECIAL_EN_LEN3C {
	struct {
		unsigned int CAMSVDMATOP_RING_EN_LEN3C : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_LEN3C : 8;
		unsigned int rsv_16 : 8;
		unsigned int CAMSVDMATOP_ALIGN_32BYTE_LEN3C : 1;
		unsigned int CAMSVDMATOP_ALIGN_64BYTE_LEN3C : 1;
		unsigned int rsv_26 : 6;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LEN3C 0xD9C
union CAMSVDMATOP_WDMA_RING_LEN3C {
	struct {
		unsigned int CAMSVDMATOP_RING_BUFFER_BYTE_SIZE_LEN3C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_LEN3C 0xDA0
union CAMSVDMATOP_WDMA_RING_START_ADDR_LEN3C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_LEN3C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN3C 0xDA4
union CAMSVDMATOP_WDMA_RING_START_ADDR_MSB_LEN3C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_MSB_LEN3C : 4;
		unsigned int rsv_4 : 27;
		unsigned int CAMSVDMATOP_RING_START_LINE_ADDR_EN_LEN3C : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_RING_LINE_LEN3C 0xDA8
union CAMSVDMATOP_WDMA_RING_LINE_LEN3C {
	struct {
		unsigned int CAMSVDMATOP_RING_START_LINE_LEN3C : 16;
		unsigned int CAMSVDMATOP_RING_BUFFER_LINE_SIZE_LEN3C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_FH1 0xE00
union CAMSVDMATOP_WDMA_BASE_ADDR_FH1 {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_FH1 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_FH1 0xE04
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_FH1 {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_FH1 : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_FH1 0xE10
union CAMSVDMATOP_WDMA_BASIC_FH1 {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_FH1 : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_FH1 : 8;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_FH1 0xE18
union CAMSVDMATOP_WDMA_SPECIAL_EN_FH1 {
	struct {
		unsigned int CAMSVDMATOP_WDMA_RSV2_FH1 : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_FH1 : 8;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_FH2 0xE20
union CAMSVDMATOP_WDMA_BASE_ADDR_FH2 {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_FH2 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_FH2 0xE24
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_FH2 {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_FH2 : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_FH2 0xE30
union CAMSVDMATOP_WDMA_BASIC_FH2 {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_FH2 : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_FH2 : 8;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_FH2 0xE38
union CAMSVDMATOP_WDMA_SPECIAL_EN_FH2 {
	struct {
		unsigned int CAMSVDMATOP_WDMA_RSV2_FH2 : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_FH2 : 8;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_FH3 0xE40
union CAMSVDMATOP_WDMA_BASE_ADDR_FH3 {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_FH3 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_FH3 0xE44
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_FH3 {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_FH3 : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_FH3 0xE50
union CAMSVDMATOP_WDMA_BASIC_FH3 {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_FH3 : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_FH3 : 8;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_FH3 0xE58
union CAMSVDMATOP_WDMA_SPECIAL_EN_FH3 {
	struct {
		unsigned int CAMSVDMATOP_WDMA_RSV2_FH3 : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_FH3 : 8;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_FH4 0xE60
union CAMSVDMATOP_WDMA_BASE_ADDR_FH4 {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_FH4 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_FH4 0xE64
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_FH4 {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_FH4 : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_FH4 0xE70
union CAMSVDMATOP_WDMA_BASIC_FH4 {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_FH4 : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_FH4 : 8;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_FH4 0xE78
union CAMSVDMATOP_WDMA_SPECIAL_EN_FH4 {
	struct {
		unsigned int CAMSVDMATOP_WDMA_RSV2_FH4 : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_FH4 : 8;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_FH5 0xE80
union CAMSVDMATOP_WDMA_BASE_ADDR_FH5 {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_FH5 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_FH5 0xE84
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_FH5 {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_FH5 : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_FH5 0xE90
union CAMSVDMATOP_WDMA_BASIC_FH5 {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_FH5 : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_FH5 : 8;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_FH5 0xE98
union CAMSVDMATOP_WDMA_SPECIAL_EN_FH5 {
	struct {
		unsigned int CAMSVDMATOP_WDMA_RSV2_FH5 : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_FH5 : 8;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_FH6 0xEA0
union CAMSVDMATOP_WDMA_BASE_ADDR_FH6 {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_FH6 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_FH6 0xEA4
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_FH6 {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_FH6 : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_FH6 0xEB0
union CAMSVDMATOP_WDMA_BASIC_FH6 {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_FH6 : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_FH6 : 8;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_FH6 0xEB8
union CAMSVDMATOP_WDMA_SPECIAL_EN_FH6 {
	struct {
		unsigned int CAMSVDMATOP_WDMA_RSV2_FH6 : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_FH6 : 8;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_FH7 0xEC0
union CAMSVDMATOP_WDMA_BASE_ADDR_FH7 {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_FH7 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_FH7 0xEC4
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_FH7 {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_FH7 : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_FH7 0xED0
union CAMSVDMATOP_WDMA_BASIC_FH7 {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_FH7 : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_FH7 : 8;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_FH7 0xED8
union CAMSVDMATOP_WDMA_SPECIAL_EN_FH7 {
	struct {
		unsigned int CAMSVDMATOP_WDMA_RSV2_FH7 : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_FH7 : 8;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_FH8 0xEE0
union CAMSVDMATOP_WDMA_BASE_ADDR_FH8 {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_FH8 : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_FH8 0xEE4
union CAMSVDMATOP_WDMA_BASE_ADDR_MSB_FH8 {
	struct {
		unsigned int CAMSVDMATOP_BASE_ADDR_MSB_FH8 : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_BASIC_FH8 0xEF0
union CAMSVDMATOP_WDMA_BASIC_FH8 {
	struct {
		unsigned int CAMSVDMATOP_MAX_BURST_LEN_FH8 : 5;
		unsigned int rsv_5 : 3;
		unsigned int CAMSVDMATOP_WDMA_RSV_FH8 : 8;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SPECIAL_EN_FH8 0xEF8
union CAMSVDMATOP_WDMA_SPECIAL_EN_FH8 {
	struct {
		unsigned int CAMSVDMATOP_WDMA_RSV2_FH8 : 1;
		unsigned int rsv_1 : 7;
		unsigned int CAMSVDMATOP_WDMA_RSV1_FH8 : 8;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG1A 0xF00
union CAMSVDMATOP_WDMA_SIZE_IMG1A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG1A : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG1A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG2A 0xF04
union CAMSVDMATOP_WDMA_SIZE_IMG2A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG2A : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG2A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG3A 0xF08
union CAMSVDMATOP_WDMA_SIZE_IMG3A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG3A : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG3A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG4A 0xF0C
union CAMSVDMATOP_WDMA_SIZE_IMG4A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG4A : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG4A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG5A 0xF10
union CAMSVDMATOP_WDMA_SIZE_IMG5A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG5A : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG5A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG6A 0xF14
union CAMSVDMATOP_WDMA_SIZE_IMG6A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG6A : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG6A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG7A 0xF18
union CAMSVDMATOP_WDMA_SIZE_IMG7A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG7A : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG7A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG8A 0xF1C
union CAMSVDMATOP_WDMA_SIZE_IMG8A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG8A : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG8A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG9A 0xF20
union CAMSVDMATOP_WDMA_SIZE_IMG9A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG9A : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG9A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG10A 0xF24
union CAMSVDMATOP_WDMA_SIZE_IMG10A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG10A : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG10A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG11A 0xF28
union CAMSVDMATOP_WDMA_SIZE_IMG11A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG11A : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG11A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG12A 0xF2C
union CAMSVDMATOP_WDMA_SIZE_IMG12A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG12A : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG12A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG13A 0xF30
union CAMSVDMATOP_WDMA_SIZE_IMG13A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG13A : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG13A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG14A 0xF34
union CAMSVDMATOP_WDMA_SIZE_IMG14A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG14A : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG14A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG15A 0xF38
union CAMSVDMATOP_WDMA_SIZE_IMG15A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG15A : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG15A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG16A 0xF3C
union CAMSVDMATOP_WDMA_SIZE_IMG16A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG16A : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG16A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN1A 0xF40
union CAMSVDMATOP_WDMA_SIZE_LEN1A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN1A : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN1A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN2A 0xF44
union CAMSVDMATOP_WDMA_SIZE_LEN2A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN2A : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN2A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN3A 0xF48
union CAMSVDMATOP_WDMA_SIZE_LEN3A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN3A : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN3A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN4A 0xF4C
union CAMSVDMATOP_WDMA_SIZE_LEN4A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN4A : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN4A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN5A 0xF50
union CAMSVDMATOP_WDMA_SIZE_LEN5A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN5A : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN5A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN6A 0xF54
union CAMSVDMATOP_WDMA_SIZE_LEN6A {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN6A : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN6A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG1B 0xF60
union CAMSVDMATOP_WDMA_SIZE_IMG1B {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG1B : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG1B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG2B 0xF64
union CAMSVDMATOP_WDMA_SIZE_IMG2B {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG2B : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG2B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG3B 0xF68
union CAMSVDMATOP_WDMA_SIZE_IMG3B {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG3B : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG3B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG4B 0xF6C
union CAMSVDMATOP_WDMA_SIZE_IMG4B {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG4B : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG4B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG5B 0xF70
union CAMSVDMATOP_WDMA_SIZE_IMG5B {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG5B : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG5B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG6B 0xF74
union CAMSVDMATOP_WDMA_SIZE_IMG6B {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG6B : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG6B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN1B 0xF80
union CAMSVDMATOP_WDMA_SIZE_LEN1B {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN1B : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN1B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN2B 0xF84
union CAMSVDMATOP_WDMA_SIZE_LEN2B {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN2B : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN2B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN3B 0xF88
union CAMSVDMATOP_WDMA_SIZE_LEN3B {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN3B : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN3B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN4B 0xF8C
union CAMSVDMATOP_WDMA_SIZE_LEN4B {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN4B : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN4B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN5B 0xF90
union CAMSVDMATOP_WDMA_SIZE_LEN5B {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN5B : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN5B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN6B 0xF94
union CAMSVDMATOP_WDMA_SIZE_LEN6B {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN6B : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN6B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG1C 0xFA0
union CAMSVDMATOP_WDMA_SIZE_IMG1C {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG1C : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG1C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG2C 0xFA4
union CAMSVDMATOP_WDMA_SIZE_IMG2C {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG2C : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG2C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG3C 0xFA8
union CAMSVDMATOP_WDMA_SIZE_IMG3C {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG3C : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG3C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG5C 0xFB0
union CAMSVDMATOP_WDMA_SIZE_IMG5C {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG5C : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG5C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG6C 0xFB4
union CAMSVDMATOP_WDMA_SIZE_IMG6C {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG6C : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG6C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN1C 0xFC0
union CAMSVDMATOP_WDMA_SIZE_LEN1C {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN1C : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN1C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN2C 0xFC4
union CAMSVDMATOP_WDMA_SIZE_LEN2C {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN2C : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN2C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN3C 0xFC8
union CAMSVDMATOP_WDMA_SIZE_LEN3C {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN3C : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN3C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN5C 0xFD0
union CAMSVDMATOP_WDMA_SIZE_LEN5C {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN5C : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN5C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN6C 0xFD4
union CAMSVDMATOP_WDMA_SIZE_LEN6C {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN6C : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN6C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG5D 0xFE0
union CAMSVDMATOP_WDMA_SIZE_IMG5D {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG5D : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG5D : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_IMG6D 0xFE4
union CAMSVDMATOP_WDMA_SIZE_IMG6D {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_IMG6D : 16;
		unsigned int CAMSVDMATOP_YSIZE_IMG6D : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN5D 0xFE8
union CAMSVDMATOP_WDMA_SIZE_LEN5D {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN5D : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN5D : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMATOP_WDMA_SIZE_LEN6D 0xFEC
union CAMSVDMATOP_WDMA_SIZE_LEN6D {
	struct {
		unsigned int CAMSVDMATOP_XSIZE_LEN6D : 16;
		unsigned int CAMSVDMATOP_YSIZE_LEN6D : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR1_BASEADDR_SUB 0x800
union CAMSV_MULTI_THREAD_CQ_MULTI_THR1_BASEADDR_SUB {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR1_BASEADDR_SUB : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR1_BASEADDR_SUB_MSB 0x804
union CAMSV_MULTI_THREAD_CQ_MULTI_THR1_BASEADDR_SUB_MSB {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR1_BASEADDR_SUB_MSB : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR1_BASEADDR_MAIN 0x808
union CAMSV_MULTI_THREAD_CQ_MULTI_THR1_BASEADDR_MAIN {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR1_BASEADDR_MAIN : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR1_BASEADDR_MAIN_MSB 0x80C
union CAMSV_MULTI_THREAD_CQ_MULTI_THR1_BASEADDR_MAIN_MSB {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR1_BASEADDR_MAIN_MSB : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR1_DESC_SIZE_SUB 0x810
union CAMSV_MULTI_THREAD_CQ_MULTI_THR1_DESC_SIZE_SUB {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR1_DESC_SIZE_SUB : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR1_DESC_SIZE_MAIN 0x814
union CAMSV_MULTI_THREAD_CQ_MULTI_THR1_DESC_SIZE_MAIN {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR1_DESC_SIZE_MAIN : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD1_FIRST_TAG 0x81C
union CAMSV_MULTI_THREAD_CQ_THREAD1_FIRST_TAG {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD1_FIRST_TAG : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD1_THR 0x820
union CAMSV_MULTI_THREAD_CQ_THREAD1_THR {
	struct {
		unsigned int rsv_0 : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD1_SUBSAMPLE_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD1_STAGGER_MODE : 1;
		unsigned int rsv_3 : 29;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD1_THR_CTL 0x824
union CAMSV_MULTI_THREAD_CQ_THREAD1_THR_CTL {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD1_THR_START : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD1_START_PERIOD 0x828
union CAMSV_MULTI_THREAD_CQ_THREAD1_START_PERIOD {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD1_START_PERIOD : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THR1_IRQ_CTL 0x898
union CAMSV_MULTI_THREAD_CQ_THR1_IRQ_CTL {
	struct {
		unsigned int rsv_0 : 30;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_INT_WCLR_EN_CCU : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_INT_WCLR_EN : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THR1_STATUS_EN 0x8A0
union CAMSV_MULTI_THREAD_CQ_THR1_STATUS_EN {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_THR_DONE_ST_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_SCQ_MAX_START_DLY_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_SCQ_SUB_CODE_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_SCQ_SUB_VB_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_SCQ_TRIG_DLY_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_DMA_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_CQI_E1_DONE_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_CQI_E2_DONE_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_SCQ_MAX_START_DLY_SMALL_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_CQI_E1_OTF_UNDERFLOW_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_CQI_E2_OTF_UNDERFLOW_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_QUEUE_FAIL_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_THREAD_CONFLICT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_REPEAT_TRIGGER_ERR_EN : 1;
		unsigned int rsv_14 : 18;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THR1_STATUS 0x8A4
union CAMSV_MULTI_THREAD_CQ_THR1_STATUS {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_THR_DONE_ST : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_SCQ_MAX_START_DLY_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_SCQ_SUB_CODE_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_SCQ_SUB_VB_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_SCQ_TRIG_DLY_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_DMA_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_CQI_E1_DONE_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_CQI_E2_DONE_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_SCQ_MAX_START_DLY_SMALL_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_CQI_E1_OTF_UNDERFLOW_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_CQI_E2_OTF_UNDERFLOW_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_QUEUE_FAIL : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_THREAD_CONFLICT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR1_REPEAT_TRIGGER_ERR : 1;
		unsigned int rsv_14 : 18;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_CCU_THR1_STATUS_EN 0x8A8
union CAMSV_MULTI_THREAD_CQ_CCU_THR1_STATUS_EN {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_THR_DONE_ST_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_SCQ_MAX_START_DLY_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_SCQ_SUB_CODE_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_SCQ_SUB_VB_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_SCQ_TRIG_DLY_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_DMA_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_CQI_E1_DONE_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_CQI_E2_DONE_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_SCQ_MAX_START_DLY_SMALL_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_CQI_E1_OTF_UNDERFLOW_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_CQI_E2_OTF_UNDERFLOW_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_QUEUE_FAIL_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_THREAD_CONFLICT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_REPEAT_TRIGGER_ERR_EN : 1;
		unsigned int rsv_14 : 18;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_CCU_THR1_STATUS 0x8AC
union CAMSV_MULTI_THREAD_CQ_CCU_THR1_STATUS {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_THR_DONE_ST : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_SCQ_MAX_START_DLY_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_SCQ_SUB_CODE_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_SCQ_SUB_VB_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_SCQ_TRIG_DLY_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_DMA_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_CQI_E1_DONE_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_CQI_E2_DONE_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_SCQ_MAX_START_DLY_SMALL_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_CQI_E1_OTF_UNDERFLOW_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_CQI_E2_OTF_UNDERFLOW_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_QUEUE_FAIL : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_THREAD_CONFLICT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR1_REPEAT_TRIGGER_ERR : 1;
		unsigned int rsv_14 : 18;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR2_BASEADDR_SUB 0x900
union CAMSV_MULTI_THREAD_CQ_MULTI_THR2_BASEADDR_SUB {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR2_BASEADDR_SUB : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR2_BASEADDR_SUB_MSB 0x904
union CAMSV_MULTI_THREAD_CQ_MULTI_THR2_BASEADDR_SUB_MSB {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR2_BASEADDR_SUB_MSB : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR2_BASEADDR_MAIN 0x908
union CAMSV_MULTI_THREAD_CQ_MULTI_THR2_BASEADDR_MAIN {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR2_BASEADDR_MAIN : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR2_BASEADDR_MAIN_MSB 0x90C
union CAMSV_MULTI_THREAD_CQ_MULTI_THR2_BASEADDR_MAIN_MSB {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR2_BASEADDR_MAIN_MSB : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR2_DESC_SIZE_SUB 0x910
union CAMSV_MULTI_THREAD_CQ_MULTI_THR2_DESC_SIZE_SUB {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR2_DESC_SIZE_SUB : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR2_DESC_SIZE_MAIN 0x914
union CAMSV_MULTI_THREAD_CQ_MULTI_THR2_DESC_SIZE_MAIN {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR2_DESC_SIZE_MAIN : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD2_LAST_TAG 0x918
union CAMSV_MULTI_THREAD_CQ_THREAD2_LAST_TAG {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD2_LAST_TAG : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD2_FIRST_TAG 0x91C
union CAMSV_MULTI_THREAD_CQ_THREAD2_FIRST_TAG {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD2_FIRST_TAG : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD2_THR 0x920
union CAMSV_MULTI_THREAD_CQ_THREAD2_THR {
	struct {
		unsigned int rsv_0 : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD2_SUBSAMPLE_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD2_STAGGER_MODE : 1;
		unsigned int rsv_3 : 13;
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD2_SUBSAMPLE_PERIOD : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD2_THR_CTL 0x924
union CAMSV_MULTI_THREAD_CQ_THREAD2_THR_CTL {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD2_THR_START : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD2_START_PERIOD 0x928
union CAMSV_MULTI_THREAD_CQ_THREAD2_START_PERIOD {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD2_START_PERIOD : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THR2_IRQ_CTL 0x998
union CAMSV_MULTI_THREAD_CQ_THR2_IRQ_CTL {
	struct {
		unsigned int rsv_0 : 30;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_INT_WCLR_EN_CCU : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_INT_WCLR_EN : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THR2_STATUS_EN 0x9A0
union CAMSV_MULTI_THREAD_CQ_THR2_STATUS_EN {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_THR_DONE_ST_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_SCQ_MAX_START_DLY_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_SCQ_SUB_CODE_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_SCQ_SUB_VB_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_SCQ_TRIG_DLY_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_DMA_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_CQI_E1_DONE_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_CQI_E2_DONE_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_SCQ_MAX_START_DLY_SMALL_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_CQI_E1_OTF_UNDERFLOW_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_CQI_E2_OTF_UNDERFLOW_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_QUEUE_FAIL_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_THREAD_CONFLICT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_REPEAT_TRIGGER_ERR_EN : 1;
		unsigned int rsv_14 : 18;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THR2_STATUS 0x9A4
union CAMSV_MULTI_THREAD_CQ_THR2_STATUS {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_THR_DONE_ST : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_SCQ_MAX_START_DLY_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_SCQ_SUB_CODE_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_SCQ_SUB_VB_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_SCQ_TRIG_DLY_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_DMA_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_CQI_E1_DONE_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_CQI_E2_DONE_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_SCQ_MAX_START_DLY_SMALL_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_CQI_E1_OTF_UNDERFLOW_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_CQI_E2_OTF_UNDERFLOW_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_QUEUE_FAIL : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_THREAD_CONFLICT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR2_REPEAT_TRIGGER_ERR : 1;
		unsigned int rsv_14 : 18;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_CCU_THR2_STATUS_EN 0x9A8
union CAMSV_MULTI_THREAD_CQ_CCU_THR2_STATUS_EN {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_THR_DONE_ST_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_SCQ_MAX_START_DLY_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_SCQ_SUB_CODE_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_SCQ_SUB_VB_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_SCQ_TRIG_DLY_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_DMA_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_CQI_E1_DONE_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_CQI_E2_DONE_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_SCQ_MAX_START_DLY_SMALL_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_CQI_E1_OTF_UNDERFLOW_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_CQI_E2_OTF_UNDERFLOW_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_QUEUE_FAIL_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_THREAD_CONFLICT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_REPEAT_TRIGGER_ERR_EN : 1;
		unsigned int rsv_14 : 18;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_CCU_THR2_STATUS 0x9AC
union CAMSV_MULTI_THREAD_CQ_CCU_THR2_STATUS {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_THR_DONE_ST : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_SCQ_MAX_START_DLY_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_SCQ_SUB_CODE_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_SCQ_SUB_VB_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_SCQ_TRIG_DLY_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_DMA_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_CQI_E1_DONE_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_CQI_E2_DONE_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_SCQ_MAX_START_DLY_SMALL_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_CQI_E1_OTF_UNDERFLOW_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_CQI_E2_OTF_UNDERFLOW_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_QUEUE_FAIL : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_THREAD_CONFLICT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR2_REPEAT_TRIGGER_ERR : 1;
		unsigned int rsv_14 : 18;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR3_BASEADDR_SUB 0xA00
union CAMSV_MULTI_THREAD_CQ_MULTI_THR3_BASEADDR_SUB {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR3_BASEADDR_SUB : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR3_BASEADDR_SUB_MSB 0xA04
union CAMSV_MULTI_THREAD_CQ_MULTI_THR3_BASEADDR_SUB_MSB {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR3_BASEADDR_SUB_MSB : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR3_BASEADDR_MAIN 0xA08
union CAMSV_MULTI_THREAD_CQ_MULTI_THR3_BASEADDR_MAIN {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR3_BASEADDR_MAIN : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR3_BASEADDR_MAIN_MSB 0xA0C
union CAMSV_MULTI_THREAD_CQ_MULTI_THR3_BASEADDR_MAIN_MSB {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR3_BASEADDR_MAIN_MSB : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR3_DESC_SIZE_SUB 0xA10
union CAMSV_MULTI_THREAD_CQ_MULTI_THR3_DESC_SIZE_SUB {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR3_DESC_SIZE_SUB : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR3_DESC_SIZE_MAIN 0xA14
union CAMSV_MULTI_THREAD_CQ_MULTI_THR3_DESC_SIZE_MAIN {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR3_DESC_SIZE_MAIN : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD3_LAST_TAG 0xA18
union CAMSV_MULTI_THREAD_CQ_THREAD3_LAST_TAG {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD3_LAST_TAG : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD3_FIRST_TAG 0xA1C
union CAMSV_MULTI_THREAD_CQ_THREAD3_FIRST_TAG {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD3_FIRST_TAG : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD3_THR 0xA20
union CAMSV_MULTI_THREAD_CQ_THREAD3_THR {
	struct {
		unsigned int rsv_0 : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD3_SUBSAMPLE_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD3_STAGGER_MODE : 1;
		unsigned int rsv_3 : 13;
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD3_SUBSAMPLE_PERIOD : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD3_THR_CTL 0xA24
union CAMSV_MULTI_THREAD_CQ_THREAD3_THR_CTL {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD3_THR_START : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD3_START_PERIOD 0xA28
union CAMSV_MULTI_THREAD_CQ_THREAD3_START_PERIOD {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD3_START_PERIOD : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THR3_IRQ_CTL 0xA98
union CAMSV_MULTI_THREAD_CQ_THR3_IRQ_CTL {
	struct {
		unsigned int rsv_0 : 30;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_INT_WCLR_EN_CCU : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_INT_WCLR_EN : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THR3_STATUS_EN 0xAA0
union CAMSV_MULTI_THREAD_CQ_THR3_STATUS_EN {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_THR_DONE_ST_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_SCQ_MAX_START_DLY_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_SCQ_SUB_CODE_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_SCQ_SUB_VB_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_SCQ_TRIG_DLY_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_DMA_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_CQI_E1_DONE_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_CQI_E2_DONE_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_SCQ_MAX_START_DLY_SMALL_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_CQI_E1_OTF_UNDERFLOW_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_CQI_E2_OTF_UNDERFLOW_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_QUEUE_FAIL_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_THREAD_CONFLICT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_REPEAT_TRIGGER_ERR_EN : 1;
		unsigned int rsv_14 : 18;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THR3_STATUS 0xAA4
union CAMSV_MULTI_THREAD_CQ_THR3_STATUS {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_THR_DONE_ST : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_SCQ_MAX_START_DLY_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_SCQ_SUB_CODE_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_SCQ_SUB_VB_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_SCQ_TRIG_DLY_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_DMA_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_CQI_E1_DONE_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_CQI_E2_DONE_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_SCQ_MAX_START_DLY_SMALL_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_CQI_E1_OTF_UNDERFLOW_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_CQI_E2_OTF_UNDERFLOW_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_QUEUE_FAIL : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_THREAD_CONFLICT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR3_REPEAT_TRIGGER_ERR : 1;
		unsigned int rsv_14 : 18;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_CCU_THR3_STATUS_EN 0xAA8
union CAMSV_MULTI_THREAD_CQ_CCU_THR3_STATUS_EN {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_THR_DONE_ST_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_SCQ_MAX_START_DLY_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_SCQ_SUB_CODE_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_SCQ_SUB_VB_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_SCQ_TRIG_DLY_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_DMA_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_CQI_E1_DONE_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_CQI_E2_DONE_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_SCQ_MAX_START_DLY_SMALL_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_CQI_E1_OTF_UNDERFLOW_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_CQI_E2_OTF_UNDERFLOW_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_QUEUE_FAIL_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_THREAD_CONFLICT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_REPEAT_TRIGGER_ERR_EN : 1;
		unsigned int rsv_14 : 18;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_CCU_THR3_STATUS 0xAAC
union CAMSV_MULTI_THREAD_CQ_CCU_THR3_STATUS {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_THR_DONE_ST : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_SCQ_MAX_START_DLY_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_SCQ_SUB_CODE_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_SCQ_SUB_VB_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_SCQ_TRIG_DLY_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_DMA_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_CQI_E1_DONE_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_CQI_E2_DONE_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_SCQ_MAX_START_DLY_SMALL_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_CQI_E1_OTF_UNDERFLOW_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_CQI_E2_OTF_UNDERFLOW_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_QUEUE_FAIL : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_THREAD_CONFLICT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR3_REPEAT_TRIGGER_ERR : 1;
		unsigned int rsv_14 : 18;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR4_BASEADDR_SUB 0xB00
union CAMSV_MULTI_THREAD_CQ_MULTI_THR4_BASEADDR_SUB {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR4_BASEADDR_SUB : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR4_BASEADDR_SUB_MSB 0xB04
union CAMSV_MULTI_THREAD_CQ_MULTI_THR4_BASEADDR_SUB_MSB {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR4_BASEADDR_SUB_MSB : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR4_BASEADDR_MAIN 0xB08
union CAMSV_MULTI_THREAD_CQ_MULTI_THR4_BASEADDR_MAIN {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR4_BASEADDR_MAIN : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR4_BASEADDR_MAIN_MSB 0xB0C
union CAMSV_MULTI_THREAD_CQ_MULTI_THR4_BASEADDR_MAIN_MSB {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR4_BASEADDR_MAIN_MSB : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR4_DESC_SIZE_SUB 0xB10
union CAMSV_MULTI_THREAD_CQ_MULTI_THR4_DESC_SIZE_SUB {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR4_DESC_SIZE_SUB : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_MULTI_THR4_DESC_SIZE_MAIN 0xB14
union CAMSV_MULTI_THREAD_CQ_MULTI_THR4_DESC_SIZE_MAIN {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_MULTI_THR4_DESC_SIZE_MAIN : 16;
		unsigned int rsv_16 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD4_LAST_TAG 0xB18
union CAMSV_MULTI_THREAD_CQ_THREAD4_LAST_TAG {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD4_LAST_TAG : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD4_FIRST_TAG 0xB1C
union CAMSV_MULTI_THREAD_CQ_THREAD4_FIRST_TAG {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD4_FIRST_TAG : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD4_THR 0xB20
union CAMSV_MULTI_THREAD_CQ_THREAD4_THR {
	struct {
		unsigned int rsv_0 : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD4_SUBSAMPLE_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD4_STAGGER_MODE : 1;
		unsigned int rsv_3 : 13;
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD4_SUBSAMPLE_PERIOD : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD4_THR_CTL 0xB24
union CAMSV_MULTI_THREAD_CQ_THREAD4_THR_CTL {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD4_THR_START : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THREAD4_START_PERIOD 0xB28
union CAMSV_MULTI_THREAD_CQ_THREAD4_START_PERIOD {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THREAD4_START_PERIOD : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THR4_IRQ_CTL 0xB98
union CAMSV_MULTI_THREAD_CQ_THR4_IRQ_CTL {
	struct {
		unsigned int rsv_0 : 30;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_INT_WCLR_EN_CCU : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_INT_WCLR_EN : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THR4_STATUS_EN 0xBA0
union CAMSV_MULTI_THREAD_CQ_THR4_STATUS_EN {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_THR_DONE_ST_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_SCQ_MAX_START_DLY_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_SCQ_SUB_CODE_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_SCQ_SUB_VB_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_SCQ_TRIG_DLY_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_DMA_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_CQI_E1_DONE_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_CQI_E2_DONE_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_SCQ_MAX_START_DLY_SMALL_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_CQI_E1_OTF_UNDERFLOW_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_CQI_E2_OTF_UNDERFLOW_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_QUEUE_FAIL_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_THREAD_CONFLICT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_REPEAT_TRIGGER_ERR_EN : 1;
		unsigned int rsv_14 : 18;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_THR4_STATUS 0xBA4
union CAMSV_MULTI_THREAD_CQ_THR4_STATUS {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_THR_DONE_ST : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_SCQ_MAX_START_DLY_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_SCQ_SUB_CODE_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_SCQ_SUB_VB_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_SCQ_TRIG_DLY_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_DMA_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_CQI_E1_DONE_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_CQI_E2_DONE_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_SCQ_MAX_START_DLY_SMALL_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_CQI_E1_OTF_UNDERFLOW_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_CQI_E2_OTF_UNDERFLOW_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_QUEUE_FAIL : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_THREAD_CONFLICT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_THR4_REPEAT_TRIGGER_ERR : 1;
		unsigned int rsv_14 : 18;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_CCU_THR4_STATUS_EN 0xBA8
union CAMSV_MULTI_THREAD_CQ_CCU_THR4_STATUS_EN {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_THR_DONE_ST_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_SCQ_MAX_START_DLY_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_SCQ_SUB_CODE_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_SCQ_SUB_VB_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_SCQ_TRIG_DLY_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_DMA_ERR_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_CQI_E1_DONE_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_CQI_E2_DONE_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_SCQ_MAX_START_DLY_SMALL_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_CQI_E1_OTF_UNDERFLOW_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_CQI_E2_OTF_UNDERFLOW_INT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_QUEUE_FAIL_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_THREAD_CONFLICT_EN : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_REPEAT_TRIGGER_ERR_EN : 1;
		unsigned int rsv_14 : 18;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSV_MULTI_THREAD_CQ_CCU_THR4_STATUS 0xBAC
union CAMSV_MULTI_THREAD_CQ_CCU_THR4_STATUS {
	struct {
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_THR_DONE_ST : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_SCQ_MAX_START_DLY_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_SCQ_SUB_CODE_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_SCQ_SUB_VB_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_SCQ_TRIG_DLY_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_DMA_ERR_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_CQI_E1_DONE_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_CQI_E2_DONE_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_SCQ_MAX_START_DLY_SMALL_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_CQI_E1_OTF_UNDERFLOW_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_CQI_E2_OTF_UNDERFLOW_INT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_QUEUE_FAIL : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_THREAD_CONFLICT : 1;
		unsigned int CAMSV_MULTI_THREAD_CQ_CCU_THR4_REPEAT_TRIGGER_ERR : 1;
		unsigned int rsv_14 : 18;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PDP_MODE 0x000
union CAMSVPDP_PDP_MODE {
	struct {
		unsigned int CAMSVPDP_PDP_MRG_LINE : 4;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PDP_FUNC_TAG5 0x100
union CAMSVPDP_PDP_FUNC_TAG5 {
	struct {
		unsigned int CAMSVPDP_MOBC_EN_TAG5 : 1;
		unsigned int CAMSVPDP_SGG_EN_TAG5 : 1;
		unsigned int CAMSVPDP_MBN_EN_TAG5 : 1;
		unsigned int CAMSVPDP_PLSC_EN_TAG5 : 1;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_MOBC1_TAG5 0x104
union CAMSVPDP_MOBC1_TAG5 {
	struct {
		unsigned int CAMSVPDP_MOBC_OFST_0_TAG5 : 14;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVPDP_MOBC_OFST_1_TAG5 : 14;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_MOBC2_TAG5 0x108
union CAMSVPDP_MOBC2_TAG5 {
	struct {
		unsigned int CAMSVPDP_MOBC_OFST_2_TAG5 : 14;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVPDP_MOBC_OFST_3_TAG5 : 14;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_MOBC3_TAG5 0x10C
union CAMSVPDP_MOBC3_TAG5 {
	struct {
		unsigned int CAMSVPDP_MOBC_GAIN_0_TAG5 : 13;
		unsigned int rsv_13 : 3;
		unsigned int CAMSVPDP_MOBC_GAIN_1_TAG5 : 13;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_MOBC4_TAG5 0x110
union CAMSVPDP_MOBC4_TAG5 {
	struct {
		unsigned int CAMSVPDP_MOBC_GAIN_2_TAG5 : 13;
		unsigned int rsv_13 : 3;
		unsigned int CAMSVPDP_MOBC_GAIN_3_TAG5 : 13;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_SGG1_TAG5 0x118
union CAMSVPDP_SGG1_TAG5 {
	struct {
		unsigned int CAMSVPDP_SGG_GAIN_TAG5 : 11;
		unsigned int CAMSVPDP_SGG_GMR1_TAG5 : 10;
		unsigned int CAMSVPDP_SGG_GMR2_TAG5 : 10;
		unsigned int rsv_31 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_SGG2_TAG5 0x11C
union CAMSVPDP_SGG2_TAG5 {
	struct {
		unsigned int CAMSVPDP_SGG_GMR3_TAG5 : 10;
		unsigned int CAMSVPDP_SGG_GMR4_TAG5 : 10;
		unsigned int CAMSVPDP_SGG_GMR5_TAG5 : 10;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_SGG3_TAG5 0x120
union CAMSVPDP_SGG3_TAG5 {
	struct {
		unsigned int CAMSVPDP_SGG_GMR6_TAG5 : 10;
		unsigned int CAMSVPDP_SGG_GMR7_TAG5 : 10;
		unsigned int CAMSVPDP_SGG_GMR8_TAG5 : 10;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_SGG4_TAG5 0x124
union CAMSVPDP_SGG4_TAG5 {
	struct {
		unsigned int CAMSVPDP_SGG_GMR9_TAG5 : 10;
		unsigned int rsv_10 : 22;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_MBN1_TAG5 0x128
union CAMSVPDP_MBN1_TAG5 {
	struct {
		unsigned int rsv_0 : 18;
		unsigned int CAMSVPDP_MBN_DIR_TAG5 : 3;
		unsigned int CAMSVPDP_MBN_POW_TAG5 : 2;
		unsigned int rsv_23 : 1;
		unsigned int CAMSVPDP_MBN_SPAR_FAC_TAG5 : 5;
		unsigned int CAMSVPDP_MBN_POW_TB_TAG5 : 2;
		unsigned int rsv_31 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_MBN2_TAG5 0x12C
union CAMSVPDP_MBN2_TAG5 {
	struct {
		unsigned int CAMSVPDP_MBN_SPAR_HEI_TAG5 : 5;
		unsigned int CAMSVPDP_MBN_SPAR_CON0_TAG5 : 16;
		unsigned int rsv_21 : 11;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_MBN_CTL_TAG5 0x130
union CAMSVPDP_MBN_CTL_TAG5 {
	struct {
		unsigned int CAMSVPDP_PD_SRAM_OFST_TAG5 : 16;
		unsigned int CAMSVPDP_PD_SRAM_SIZE_TAG5 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_CPI1_TAG5 0x140
union CAMSVPDP_CPI1_TAG5 {
	struct {
		unsigned int CAMSVPDP_CPI_TH_TAG5 : 10;
		unsigned int rsv_10 : 22;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC1_TAG5 0x148
union CAMSVPDP_PLSC1_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GRID_XNUM_TAG5 : 6;
		unsigned int rsv_6 : 2;
		unsigned int CAMSVPDP_PLSC_INTL_MODE_TAG5 : 2;
		unsigned int rsv_10 : 22;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC2_TAG5 0x14C
union CAMSVPDP_PLSC2_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_INTV_X_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_INTV_Y_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC3_TAG5 0x150
union CAMSVPDP_PLSC3_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_00_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_01_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC4_TAG5 0x154
union CAMSVPDP_PLSC4_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_02_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_03_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC5_TAG5 0x158
union CAMSVPDP_PLSC5_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_04_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_05_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC6_TAG5 0x15C
union CAMSVPDP_PLSC6_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_06_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_07_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC7_TAG5 0x160
union CAMSVPDP_PLSC7_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_08_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_09_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC8_TAG5 0x164
union CAMSVPDP_PLSC8_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_10_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_11_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC9_TAG5 0x168
union CAMSVPDP_PLSC9_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_12_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_13_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC10_TAG5 0x16C
union CAMSVPDP_PLSC10_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_14_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_15_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC11_TAG5 0x170
union CAMSVPDP_PLSC11_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_16_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_17_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC12_TAG5 0x174
union CAMSVPDP_PLSC12_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_18_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_19_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC13_TAG5 0x178
union CAMSVPDP_PLSC13_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_20_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_21_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC14_TAG5 0x17C
union CAMSVPDP_PLSC14_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_22_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_23_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC15_TAG5 0x180
union CAMSVPDP_PLSC15_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_24_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_25_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC16_TAG5 0x184
union CAMSVPDP_PLSC16_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_26_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_27_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC17_TAG5 0x188
union CAMSVPDP_PLSC17_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_28_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_29_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC18_TAG5 0x18C
union CAMSVPDP_PLSC18_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_30_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_31_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC19_TAG5 0x190
union CAMSVPDP_PLSC19_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_32_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_33_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC20_TAG5 0x194
union CAMSVPDP_PLSC20_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_34_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_35_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC21_TAG5 0x198
union CAMSVPDP_PLSC21_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_36_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_37_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC22_TAG5 0x19C
union CAMSVPDP_PLSC22_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_38_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_39_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC23_TAG5 0x1A0
union CAMSVPDP_PLSC23_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_40_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_41_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC24_TAG5 0x1A4
union CAMSVPDP_PLSC24_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_42_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_43_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC25_TAG5 0x1A8
union CAMSVPDP_PLSC25_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_44_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_45_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC26_TAG5 0x1AC
union CAMSVPDP_PLSC26_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_46_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_47_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC27_TAG5 0x1B0
union CAMSVPDP_PLSC27_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_48_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_49_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC28_TAG5 0x1B4
union CAMSVPDP_PLSC28_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_50_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_51_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC29_TAG5 0x1B8
union CAMSVPDP_PLSC29_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_52_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_53_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC30_TAG5 0x1BC
union CAMSVPDP_PLSC30_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_54_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_55_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC31_TAG5 0x1C0
union CAMSVPDP_PLSC31_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_56_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_57_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC32_TAG5 0x1C4
union CAMSVPDP_PLSC32_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_58_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_59_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC33_TAG5 0x1C8
union CAMSVPDP_PLSC33_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_60_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_61_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC34_TAG5 0x1CC
union CAMSVPDP_PLSC34_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_62_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_63_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC35_TAG5 0x1D0
union CAMSVPDP_PLSC35_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_64_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_65_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC36_TAG5 0x1D4
union CAMSVPDP_PLSC36_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_66_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_67_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC37_TAG5 0x1D8
union CAMSVPDP_PLSC37_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_68_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_69_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC38_TAG5 0x1DC
union CAMSVPDP_PLSC38_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_70_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_71_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC39_TAG5 0x1E0
union CAMSVPDP_PLSC39_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_72_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_73_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC40_TAG5 0x1E4
union CAMSVPDP_PLSC40_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_74_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_75_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC41_TAG5 0x1E8
union CAMSVPDP_PLSC41_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_76_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_77_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC42_TAG5 0x1EC
union CAMSVPDP_PLSC42_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_78_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_79_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC43_TAG5 0x1F0
union CAMSVPDP_PLSC43_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_80_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_81_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC44_TAG5 0x1F4
union CAMSVPDP_PLSC44_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_82_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_83_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC45_TAG5 0x1F8
union CAMSVPDP_PLSC45_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_84_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_85_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC46_TAG5 0x1FC
union CAMSVPDP_PLSC46_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_86_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_87_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC47_TAG5 0x200
union CAMSVPDP_PLSC47_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_88_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_89_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC48_TAG5 0x204
union CAMSVPDP_PLSC48_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_90_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_91_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC49_TAG5 0x208
union CAMSVPDP_PLSC49_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_92_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_93_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC50_TAG5 0x20C
union CAMSVPDP_PLSC50_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_94_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_95_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC51_TAG5 0x210
union CAMSVPDP_PLSC51_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_96_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_97_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC52_TAG5 0x214
union CAMSVPDP_PLSC52_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_98_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_99_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC53_TAG5 0x218
union CAMSVPDP_PLSC53_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_100_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_101_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC54_TAG5 0x21C
union CAMSVPDP_PLSC54_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_102_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_103_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC55_TAG5 0x220
union CAMSVPDP_PLSC55_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_104_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_105_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC56_TAG5 0x224
union CAMSVPDP_PLSC56_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_106_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_107_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC57_TAG5 0x228
union CAMSVPDP_PLSC57_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_108_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_109_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC58_TAG5 0x22C
union CAMSVPDP_PLSC58_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_110_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_111_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC59_TAG5 0x230
union CAMSVPDP_PLSC59_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_112_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_113_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC60_TAG5 0x234
union CAMSVPDP_PLSC60_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_114_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_115_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC61_TAG5 0x238
union CAMSVPDP_PLSC61_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_116_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_117_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC62_TAG5 0x23C
union CAMSVPDP_PLSC62_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_118_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_119_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC63_TAG5 0x240
union CAMSVPDP_PLSC63_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_120_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_121_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC64_TAG5 0x244
union CAMSVPDP_PLSC64_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_122_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_123_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC65_TAG5 0x248
union CAMSVPDP_PLSC65_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_124_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_125_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC66_TAG5 0x24C
union CAMSVPDP_PLSC66_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_126_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_127_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC67_TAG5 0x250
union CAMSVPDP_PLSC67_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_128_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_129_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC68_TAG5 0x254
union CAMSVPDP_PLSC68_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_130_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_131_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC69_TAG5 0x258
union CAMSVPDP_PLSC69_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_132_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_133_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC70_TAG5 0x25C
union CAMSVPDP_PLSC70_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_134_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_135_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC71_TAG5 0x260
union CAMSVPDP_PLSC71_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_136_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_137_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC72_TAG5 0x264
union CAMSVPDP_PLSC72_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_138_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_139_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC73_TAG5 0x268
union CAMSVPDP_PLSC73_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_140_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_141_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC74_TAG5 0x26C
union CAMSVPDP_PLSC74_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_142_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_143_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC75_TAG5 0x270
union CAMSVPDP_PLSC75_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_144_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_145_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC76_TAG5 0x274
union CAMSVPDP_PLSC76_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_146_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_147_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC77_TAG5 0x278
union CAMSVPDP_PLSC77_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_148_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_149_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC78_TAG5 0x27C
union CAMSVPDP_PLSC78_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_150_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_151_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC79_TAG5 0x280
union CAMSVPDP_PLSC79_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_152_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_153_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC80_TAG5 0x284
union CAMSVPDP_PLSC80_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_154_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_155_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC81_TAG5 0x288
union CAMSVPDP_PLSC81_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_156_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_157_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC82_TAG5 0x28C
union CAMSVPDP_PLSC82_TAG5 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_158_TAG5 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_159_TAG5 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PDP_FUNC_TAG6 0x400
union CAMSVPDP_PDP_FUNC_TAG6 {
	struct {
		unsigned int CAMSVPDP_MOBC_EN_TAG6 : 1;
		unsigned int CAMSVPDP_SGG_EN_TAG6 : 1;
		unsigned int CAMSVPDP_MBN_EN_TAG6 : 1;
		unsigned int CAMSVPDP_PLSC_EN_TAG6 : 1;
		unsigned int rsv_4 : 28;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_MOBC1_TAG6 0x404
union CAMSVPDP_MOBC1_TAG6 {
	struct {
		unsigned int CAMSVPDP_MOBC_OFST_0_TAG6 : 14;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVPDP_MOBC_OFST_1_TAG6 : 14;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_MOBC2_TAG6 0x408
union CAMSVPDP_MOBC2_TAG6 {
	struct {
		unsigned int CAMSVPDP_MOBC_OFST_2_TAG6 : 14;
		unsigned int rsv_14 : 2;
		unsigned int CAMSVPDP_MOBC_OFST_3_TAG6 : 14;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_MOBC3_TAG6 0x40C
union CAMSVPDP_MOBC3_TAG6 {
	struct {
		unsigned int CAMSVPDP_MOBC_GAIN_0_TAG6 : 13;
		unsigned int rsv_13 : 3;
		unsigned int CAMSVPDP_MOBC_GAIN_1_TAG6 : 13;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_MOBC4_TAG6 0x410
union CAMSVPDP_MOBC4_TAG6 {
	struct {
		unsigned int CAMSVPDP_MOBC_GAIN_2_TAG6 : 13;
		unsigned int rsv_13 : 3;
		unsigned int CAMSVPDP_MOBC_GAIN_3_TAG6 : 13;
		unsigned int rsv_29 : 3;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_SGG1_TAG6 0x418
union CAMSVPDP_SGG1_TAG6 {
	struct {
		unsigned int CAMSVPDP_SGG_GAIN_TAG6 : 11;
		unsigned int CAMSVPDP_SGG_GMR1_TAG6 : 10;
		unsigned int CAMSVPDP_SGG_GMR2_TAG6 : 10;
		unsigned int rsv_31 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_SGG2_TAG6 0x41C
union CAMSVPDP_SGG2_TAG6 {
	struct {
		unsigned int CAMSVPDP_SGG_GMR3_TAG6 : 10;
		unsigned int CAMSVPDP_SGG_GMR4_TAG6 : 10;
		unsigned int CAMSVPDP_SGG_GMR5_TAG6 : 10;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_SGG3_TAG6 0x420
union CAMSVPDP_SGG3_TAG6 {
	struct {
		unsigned int CAMSVPDP_SGG_GMR6_TAG6 : 10;
		unsigned int CAMSVPDP_SGG_GMR7_TAG6 : 10;
		unsigned int CAMSVPDP_SGG_GMR8_TAG6 : 10;
		unsigned int rsv_30 : 2;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_SGG4_TAG6 0x424
union CAMSVPDP_SGG4_TAG6 {
	struct {
		unsigned int CAMSVPDP_SGG_GMR9_TAG6 : 10;
		unsigned int rsv_10 : 22;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_MBN1_TAG6 0x428
union CAMSVPDP_MBN1_TAG6 {
	struct {
		unsigned int rsv_0 : 18;
		unsigned int CAMSVPDP_MBN_DIR_TAG6 : 3;
		unsigned int CAMSVPDP_MBN_POW_TAG6 : 2;
		unsigned int rsv_23 : 1;
		unsigned int CAMSVPDP_MBN_SPAR_FAC_TAG6 : 5;
		unsigned int CAMSVPDP_MBN_POW_TB_TAG6 : 2;
		unsigned int rsv_31 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_MBN2_TAG6 0x42C
union CAMSVPDP_MBN2_TAG6 {
	struct {
		unsigned int CAMSVPDP_MBN_SPAR_HEI_TAG6 : 5;
		unsigned int CAMSVPDP_MBN_SPAR_CON0_TAG6 : 16;
		unsigned int rsv_21 : 11;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_MBN_CTL_TAG6 0x430
union CAMSVPDP_MBN_CTL_TAG6 {
	struct {
		unsigned int CAMSVPDP_PD_SRAM_OFST_TAG6 : 16;
		unsigned int CAMSVPDP_PD_SRAM_SIZE_TAG6 : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_CPI1_TAG6 0x440
union CAMSVPDP_CPI1_TAG6 {
	struct {
		unsigned int CAMSVPDP_CPI_TH_TAG6 : 10;
		unsigned int rsv_10 : 22;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC1_TAG6 0x448
union CAMSVPDP_PLSC1_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GRID_XNUM_TAG6 : 6;
		unsigned int rsv_6 : 2;
		unsigned int CAMSVPDP_PLSC_INTL_MODE_TAG6 : 2;
		unsigned int rsv_10 : 22;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC2_TAG6 0x44C
union CAMSVPDP_PLSC2_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_INTV_X_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_INTV_Y_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC3_TAG6 0x450
union CAMSVPDP_PLSC3_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_00_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_01_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC4_TAG6 0x454
union CAMSVPDP_PLSC4_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_02_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_03_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC5_TAG6 0x458
union CAMSVPDP_PLSC5_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_04_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_05_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC6_TAG6 0x45C
union CAMSVPDP_PLSC6_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_06_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_07_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC7_TAG6 0x460
union CAMSVPDP_PLSC7_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_08_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_09_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC8_TAG6 0x464
union CAMSVPDP_PLSC8_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_10_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_11_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC9_TAG6 0x468
union CAMSVPDP_PLSC9_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_12_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_13_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC10_TAG6 0x46C
union CAMSVPDP_PLSC10_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_14_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_15_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC11_TAG6 0x470
union CAMSVPDP_PLSC11_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_16_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_17_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC12_TAG6 0x474
union CAMSVPDP_PLSC12_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_18_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_19_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC13_TAG6 0x478
union CAMSVPDP_PLSC13_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_20_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_21_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC14_TAG6 0x47C
union CAMSVPDP_PLSC14_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_22_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_23_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC15_TAG6 0x480
union CAMSVPDP_PLSC15_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_24_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_25_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC16_TAG6 0x484
union CAMSVPDP_PLSC16_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_26_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_27_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC17_TAG6 0x488
union CAMSVPDP_PLSC17_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_28_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_29_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC18_TAG6 0x48C
union CAMSVPDP_PLSC18_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_30_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_31_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC19_TAG6 0x490
union CAMSVPDP_PLSC19_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_32_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_33_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC20_TAG6 0x494
union CAMSVPDP_PLSC20_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_34_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_35_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC21_TAG6 0x498
union CAMSVPDP_PLSC21_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_36_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_37_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC22_TAG6 0x49C
union CAMSVPDP_PLSC22_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_38_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_39_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC23_TAG6 0x4A0
union CAMSVPDP_PLSC23_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_40_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_41_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC24_TAG6 0x4A4
union CAMSVPDP_PLSC24_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_42_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_43_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC25_TAG6 0x4A8
union CAMSVPDP_PLSC25_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_44_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_45_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC26_TAG6 0x4AC
union CAMSVPDP_PLSC26_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_46_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_47_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC27_TAG6 0x4B0
union CAMSVPDP_PLSC27_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_48_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_49_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC28_TAG6 0x4B4
union CAMSVPDP_PLSC28_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_50_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_51_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC29_TAG6 0x4B8
union CAMSVPDP_PLSC29_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_52_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_53_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC30_TAG6 0x4BC
union CAMSVPDP_PLSC30_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_54_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_55_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC31_TAG6 0x4C0
union CAMSVPDP_PLSC31_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_56_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_57_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC32_TAG6 0x4C4
union CAMSVPDP_PLSC32_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_58_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_59_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC33_TAG6 0x4C8
union CAMSVPDP_PLSC33_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_60_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_61_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC34_TAG6 0x4CC
union CAMSVPDP_PLSC34_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_62_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_63_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC35_TAG6 0x4D0
union CAMSVPDP_PLSC35_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_64_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_65_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC36_TAG6 0x4D4
union CAMSVPDP_PLSC36_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_66_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_67_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC37_TAG6 0x4D8
union CAMSVPDP_PLSC37_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_68_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_69_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC38_TAG6 0x4DC
union CAMSVPDP_PLSC38_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_70_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_71_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC39_TAG6 0x4E0
union CAMSVPDP_PLSC39_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_72_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_73_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC40_TAG6 0x4E4
union CAMSVPDP_PLSC40_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_74_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_75_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC41_TAG6 0x4E8
union CAMSVPDP_PLSC41_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_76_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_77_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC42_TAG6 0x4EC
union CAMSVPDP_PLSC42_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_78_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_79_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC43_TAG6 0x4F0
union CAMSVPDP_PLSC43_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_80_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_81_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC44_TAG6 0x4F4
union CAMSVPDP_PLSC44_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_82_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_83_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC45_TAG6 0x4F8
union CAMSVPDP_PLSC45_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_84_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_85_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC46_TAG6 0x4FC
union CAMSVPDP_PLSC46_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_86_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_87_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC47_TAG6 0x500
union CAMSVPDP_PLSC47_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_88_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_89_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC48_TAG6 0x504
union CAMSVPDP_PLSC48_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_90_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_91_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC49_TAG6 0x508
union CAMSVPDP_PLSC49_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_92_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_93_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC50_TAG6 0x50C
union CAMSVPDP_PLSC50_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_94_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_95_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC51_TAG6 0x510
union CAMSVPDP_PLSC51_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_96_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_97_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC52_TAG6 0x514
union CAMSVPDP_PLSC52_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_98_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_99_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC53_TAG6 0x518
union CAMSVPDP_PLSC53_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_100_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_101_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC54_TAG6 0x51C
union CAMSVPDP_PLSC54_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_102_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_103_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC55_TAG6 0x520
union CAMSVPDP_PLSC55_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_104_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_105_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC56_TAG6 0x524
union CAMSVPDP_PLSC56_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_106_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_107_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC57_TAG6 0x528
union CAMSVPDP_PLSC57_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_108_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_109_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC58_TAG6 0x52C
union CAMSVPDP_PLSC58_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_110_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_111_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC59_TAG6 0x530
union CAMSVPDP_PLSC59_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_112_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_113_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC60_TAG6 0x534
union CAMSVPDP_PLSC60_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_114_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_115_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC61_TAG6 0x538
union CAMSVPDP_PLSC61_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_116_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_117_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC62_TAG6 0x53C
union CAMSVPDP_PLSC62_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_118_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_119_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC63_TAG6 0x540
union CAMSVPDP_PLSC63_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_120_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_121_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC64_TAG6 0x544
union CAMSVPDP_PLSC64_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_122_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_123_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC65_TAG6 0x548
union CAMSVPDP_PLSC65_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_124_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_125_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC66_TAG6 0x54C
union CAMSVPDP_PLSC66_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_126_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_127_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC67_TAG6 0x550
union CAMSVPDP_PLSC67_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_128_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_129_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC68_TAG6 0x554
union CAMSVPDP_PLSC68_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_130_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_131_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC69_TAG6 0x558
union CAMSVPDP_PLSC69_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_132_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_133_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC70_TAG6 0x55C
union CAMSVPDP_PLSC70_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_134_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_135_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC71_TAG6 0x560
union CAMSVPDP_PLSC71_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_136_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_137_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC72_TAG6 0x564
union CAMSVPDP_PLSC72_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_138_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_139_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC73_TAG6 0x568
union CAMSVPDP_PLSC73_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_140_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_141_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC74_TAG6 0x56C
union CAMSVPDP_PLSC74_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_142_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_143_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC75_TAG6 0x570
union CAMSVPDP_PLSC75_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_144_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_145_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC76_TAG6 0x574
union CAMSVPDP_PLSC76_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_146_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_147_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC77_TAG6 0x578
union CAMSVPDP_PLSC77_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_148_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_149_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC78_TAG6 0x57C
union CAMSVPDP_PLSC78_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_150_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_151_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC79_TAG6 0x580
union CAMSVPDP_PLSC79_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_152_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_153_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC80_TAG6 0x584
union CAMSVPDP_PLSC80_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_154_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_155_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC81_TAG6 0x588
union CAMSVPDP_PLSC81_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_156_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_157_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVPDP_PLSC82_TAG6 0x58C
union CAMSVPDP_PLSC82_TAG6 {
	struct {
		unsigned int CAMSVPDP_PLSC_GAIN_158_TAG6 : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVPDP_PLSC_GAIN_159_TAG6 : 12;
		unsigned int rsv_28 : 4;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_STG_QOS 0x008
union CAMSVSTG_STG_QOS {
	struct {
		unsigned int CAMSVSTG_QOS_ULTRA_SMI0 : 1;
		unsigned int CAMSVSTG_QOS_URGENT_SMI0 : 1;
		unsigned int rsv_2 : 6;
		unsigned int CAMSVSTG_QOS_ULTRA_SMI1 : 1;
		unsigned int CAMSVSTG_QOS_URGENT_SMI1 : 1;
		unsigned int rsv_10 : 6;
		unsigned int CAMSVSTG_QOS_ULTRA_SMI2 : 1;
		unsigned int CAMSVSTG_QOS_URGENT_SMI2 : 1;
		unsigned int rsv_18 : 14;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_STG_DEBUG_SEL 0x010
union CAMSVSTG_STG_DEBUG_SEL {
	struct {
		unsigned int CAMSVSTG_STG_DEBUG_SEL : 11;
		unsigned int rsv_11 : 21;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_STG_DEBUG_DATA 0x014
union CAMSVSTG_STG_DEBUG_DATA {
	struct {
		unsigned int CAMSVSTG_STG_DEBUG_DATA : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1A_CTL0 0x028
union CAMSVSTG_IMG_1A_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_1A : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_1A : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVSTG_IMG_SIDE_BY_SIDE_1 : 1;
		unsigned int rsv_25 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1A_CTL1 0x02C
union CAMSVSTG_IMG_1A_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_1A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1A_CTL2 0x030
union CAMSVSTG_IMG_1A_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_1A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1A_CTL3 0x034
union CAMSVSTG_IMG_1A_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_1A : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_1A : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1A_CTL4 0x038
union CAMSVSTG_IMG_1A_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_1A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1A_CTL5 0x03C
union CAMSVSTG_IMG_1A_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_1A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1A_CTL6 0x040
union CAMSVSTG_IMG_1A_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_1A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1A_CTL7 0x044
union CAMSVSTG_IMG_1A_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_1A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1A_CTL8 0x048
union CAMSVSTG_IMG_1A_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_1A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1A_TRIG 0x04C
union CAMSVSTG_IMG_1A_TRIG {
	struct {
		unsigned int CAMSVSTG_TRIG_SEL_1 : 2;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2A_CTL0 0x05C
union CAMSVSTG_IMG_2A_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_2A : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_2A : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVSTG_IMG_SIDE_BY_SIDE_2 : 1;
		unsigned int rsv_25 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2A_CTL1 0x060
union CAMSVSTG_IMG_2A_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_2A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2A_CTL2 0x064
union CAMSVSTG_IMG_2A_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_2A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2A_CTL3 0x068
union CAMSVSTG_IMG_2A_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_2A : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_2A : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2A_CTL4 0x06C
union CAMSVSTG_IMG_2A_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_2A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2A_CTL5 0x070
union CAMSVSTG_IMG_2A_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_2A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2A_CTL6 0x074
union CAMSVSTG_IMG_2A_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_2A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2A_CTL7 0x078
union CAMSVSTG_IMG_2A_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_2A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2A_CTL8 0x07C
union CAMSVSTG_IMG_2A_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_2A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2A_TRIG 0x080
union CAMSVSTG_IMG_2A_TRIG {
	struct {
		unsigned int CAMSVSTG_TRIG_SEL_2 : 2;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3A_CTL0 0x090
union CAMSVSTG_IMG_3A_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_3A : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_3A : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVSTG_IMG_SIDE_BY_SIDE_3 : 1;
		unsigned int rsv_25 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3A_CTL1 0x094
union CAMSVSTG_IMG_3A_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_3A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3A_CTL2 0x098
union CAMSVSTG_IMG_3A_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_3A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3A_CTL3 0x09C
union CAMSVSTG_IMG_3A_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_3A : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_3A : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3A_CTL4 0x0A0
union CAMSVSTG_IMG_3A_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_3A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3A_CTL5 0x0A4
union CAMSVSTG_IMG_3A_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_3A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3A_CTL6 0x0A8
union CAMSVSTG_IMG_3A_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_3A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3A_CTL7 0x0AC
union CAMSVSTG_IMG_3A_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_3A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3A_CTL8 0x0B0
union CAMSVSTG_IMG_3A_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_3A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3A_TRIG 0x0B4
union CAMSVSTG_IMG_3A_TRIG {
	struct {
		unsigned int CAMSVSTG_TRIG_SEL_3 : 2;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4A_CTL0 0x0C4
union CAMSVSTG_IMG_4A_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_4A : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_4A : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVSTG_IMG_SIDE_BY_SIDE_4 : 1;
		unsigned int rsv_25 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4A_CTL1 0x0C8
union CAMSVSTG_IMG_4A_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_4A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4A_CTL2 0x0CC
union CAMSVSTG_IMG_4A_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_4A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4A_CTL3 0x0D0
union CAMSVSTG_IMG_4A_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_4A : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_4A : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4A_CTL4 0x0D4
union CAMSVSTG_IMG_4A_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_4A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4A_CTL5 0x0D8
union CAMSVSTG_IMG_4A_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_4A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4A_CTL6 0x0DC
union CAMSVSTG_IMG_4A_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_4A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4A_CTL7 0x0E0
union CAMSVSTG_IMG_4A_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_4A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4A_CTL8 0x0E4
union CAMSVSTG_IMG_4A_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_4A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4A_TRIG 0x0E8
union CAMSVSTG_IMG_4A_TRIG {
	struct {
		unsigned int CAMSVSTG_TRIG_SEL_4 : 2;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5A_CTL0 0x0F8
union CAMSVSTG_IMG_5A_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_5A : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_5A : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVSTG_IMG_SIDE_BY_SIDE_5 : 1;
		unsigned int rsv_25 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5A_CTL1 0x0FC
union CAMSVSTG_IMG_5A_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_5A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5A_CTL2 0x100
union CAMSVSTG_IMG_5A_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_5A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5A_CTL3 0x104
union CAMSVSTG_IMG_5A_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_5A : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_5A : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5A_CTL4 0x108
union CAMSVSTG_IMG_5A_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_5A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5A_CTL5 0x10C
union CAMSVSTG_IMG_5A_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_5A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5A_CTL6 0x110
union CAMSVSTG_IMG_5A_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_5A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5A_CTL7 0x114
union CAMSVSTG_IMG_5A_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_5A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5A_CTL8 0x118
union CAMSVSTG_IMG_5A_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_5A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5A_TRIG 0x11C
union CAMSVSTG_IMG_5A_TRIG {
	struct {
		unsigned int CAMSVSTG_TRIG_SEL_5 : 2;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6A_CTL0 0x12C
union CAMSVSTG_IMG_6A_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_6A : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_6A : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVSTG_IMG_SIDE_BY_SIDE_6 : 1;
		unsigned int rsv_25 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6A_CTL1 0x130
union CAMSVSTG_IMG_6A_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_6A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6A_CTL2 0x134
union CAMSVSTG_IMG_6A_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_6A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6A_CTL3 0x138
union CAMSVSTG_IMG_6A_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_6A : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_6A : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6A_CTL4 0x13C
union CAMSVSTG_IMG_6A_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_6A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6A_CTL5 0x140
union CAMSVSTG_IMG_6A_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_6A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6A_CTL6 0x144
union CAMSVSTG_IMG_6A_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_6A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6A_CTL7 0x148
union CAMSVSTG_IMG_6A_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_6A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6A_CTL8 0x14C
union CAMSVSTG_IMG_6A_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_6A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6A_TRIG 0x150
union CAMSVSTG_IMG_6A_TRIG {
	struct {
		unsigned int CAMSVSTG_TRIG_SEL_6 : 2;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_7A_CTL0 0x160
union CAMSVSTG_IMG_7A_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_7A : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_7A : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVSTG_IMG_SIDE_BY_SIDE_7 : 1;
		unsigned int rsv_25 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_7A_CTL1 0x164
union CAMSVSTG_IMG_7A_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_7A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_7A_CTL2 0x168
union CAMSVSTG_IMG_7A_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_7A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_7A_CTL3 0x16C
union CAMSVSTG_IMG_7A_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_7A : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_7A : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_7A_CTL4 0x170
union CAMSVSTG_IMG_7A_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_7A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_7A_CTL5 0x174
union CAMSVSTG_IMG_7A_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_7A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_7A_CTL6 0x178
union CAMSVSTG_IMG_7A_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_7A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_7A_CTL7 0x17C
union CAMSVSTG_IMG_7A_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_7A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_7A_CTL8 0x180
union CAMSVSTG_IMG_7A_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_7A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_7A_TRIG 0x184
union CAMSVSTG_IMG_7A_TRIG {
	struct {
		unsigned int CAMSVSTG_TRIG_SEL_7 : 2;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_8A_CTL0 0x194
union CAMSVSTG_IMG_8A_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_8A : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_8A : 2;
		unsigned int rsv_18 : 6;
		unsigned int CAMSVSTG_IMG_SIDE_BY_SIDE_8 : 1;
		unsigned int rsv_25 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_8A_CTL1 0x198
union CAMSVSTG_IMG_8A_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_8A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_8A_CTL2 0x19C
union CAMSVSTG_IMG_8A_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_8A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_8A_CTL3 0x1A0
union CAMSVSTG_IMG_8A_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_8A : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_8A : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_8A_CTL4 0x1A4
union CAMSVSTG_IMG_8A_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_8A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_8A_CTL5 0x1A8
union CAMSVSTG_IMG_8A_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_8A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_8A_CTL6 0x1AC
union CAMSVSTG_IMG_8A_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_8A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_8A_CTL7 0x1B0
union CAMSVSTG_IMG_8A_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_8A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_8A_CTL8 0x1B4
union CAMSVSTG_IMG_8A_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_8A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_8A_TRIG 0x1B8
union CAMSVSTG_IMG_8A_TRIG {
	struct {
		unsigned int CAMSVSTG_TRIG_SEL_8 : 2;
		unsigned int rsv_2 : 30;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1B_CTL0 0x368
union CAMSVSTG_IMG_1B_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_1B : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_1B : 2;
		unsigned int rsv_18 : 14;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1B_CTL1 0x36C
union CAMSVSTG_IMG_1B_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_1B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1B_CTL2 0x370
union CAMSVSTG_IMG_1B_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_1B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1B_CTL3 0x374
union CAMSVSTG_IMG_1B_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_1B : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_1B : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1B_CTL4 0x378
union CAMSVSTG_IMG_1B_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_1B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1B_CTL5 0x37C
union CAMSVSTG_IMG_1B_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_1B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1B_CTL6 0x380
union CAMSVSTG_IMG_1B_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_1B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1B_CTL7 0x384
union CAMSVSTG_IMG_1B_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_1B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1B_CTL8 0x388
union CAMSVSTG_IMG_1B_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_1B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2B_CTL0 0x39C
union CAMSVSTG_IMG_2B_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_2B : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_2B : 2;
		unsigned int rsv_18 : 14;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2B_CTL1 0x3A0
union CAMSVSTG_IMG_2B_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_2B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2B_CTL2 0x3A4
union CAMSVSTG_IMG_2B_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_2B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2B_CTL3 0x3A8
union CAMSVSTG_IMG_2B_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_2B : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_2B : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2B_CTL4 0x3AC
union CAMSVSTG_IMG_2B_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_2B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2B_CTL5 0x3B0
union CAMSVSTG_IMG_2B_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_2B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2B_CTL6 0x3B4
union CAMSVSTG_IMG_2B_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_2B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2B_CTL7 0x3B8
union CAMSVSTG_IMG_2B_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_2B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2B_CTL8 0x3BC
union CAMSVSTG_IMG_2B_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_2B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3B_CTL0 0x3D0
union CAMSVSTG_IMG_3B_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_3B : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_3B : 2;
		unsigned int rsv_18 : 14;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3B_CTL1 0x3D4
union CAMSVSTG_IMG_3B_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_3B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3B_CTL2 0x3D8
union CAMSVSTG_IMG_3B_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_3B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3B_CTL3 0x3DC
union CAMSVSTG_IMG_3B_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_3B : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_3B : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3B_CTL4 0x3E0
union CAMSVSTG_IMG_3B_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_3B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3B_CTL5 0x3E4
union CAMSVSTG_IMG_3B_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_3B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3B_CTL6 0x3E8
union CAMSVSTG_IMG_3B_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_3B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3B_CTL7 0x3EC
union CAMSVSTG_IMG_3B_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_3B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3B_CTL8 0x3F0
union CAMSVSTG_IMG_3B_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_3B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4B_CTL0 0x404
union CAMSVSTG_IMG_4B_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_4B : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_4B : 2;
		unsigned int rsv_18 : 14;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4B_CTL1 0x408
union CAMSVSTG_IMG_4B_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_4B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4B_CTL2 0x40C
union CAMSVSTG_IMG_4B_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_4B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4B_CTL3 0x410
union CAMSVSTG_IMG_4B_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_4B : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_4B : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4B_CTL4 0x414
union CAMSVSTG_IMG_4B_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_4B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4B_CTL5 0x418
union CAMSVSTG_IMG_4B_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_4B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4B_CTL6 0x41C
union CAMSVSTG_IMG_4B_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_4B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4B_CTL7 0x420
union CAMSVSTG_IMG_4B_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_4B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_4B_CTL8 0x424
union CAMSVSTG_IMG_4B_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_4B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5B_CTL0 0x438
union CAMSVSTG_IMG_5B_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_5B : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_5B : 2;
		unsigned int rsv_18 : 14;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5B_CTL1 0x43C
union CAMSVSTG_IMG_5B_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_5B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5B_CTL2 0x440
union CAMSVSTG_IMG_5B_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_5B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5B_CTL3 0x444
union CAMSVSTG_IMG_5B_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_5B : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_5B : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5B_CTL4 0x448
union CAMSVSTG_IMG_5B_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_5B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5B_CTL5 0x44C
union CAMSVSTG_IMG_5B_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_5B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5B_CTL6 0x450
union CAMSVSTG_IMG_5B_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_5B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5B_CTL7 0x454
union CAMSVSTG_IMG_5B_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_5B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5B_CTL8 0x458
union CAMSVSTG_IMG_5B_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_5B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6B_CTL0 0x46C
union CAMSVSTG_IMG_6B_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_6B : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_6B : 2;
		unsigned int rsv_18 : 14;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6B_CTL1 0x470
union CAMSVSTG_IMG_6B_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_6B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6B_CTL2 0x474
union CAMSVSTG_IMG_6B_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_6B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6B_CTL3 0x478
union CAMSVSTG_IMG_6B_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_6B : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_6B : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6B_CTL4 0x47C
union CAMSVSTG_IMG_6B_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_6B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6B_CTL5 0x480
union CAMSVSTG_IMG_6B_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_6B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6B_CTL6 0x484
union CAMSVSTG_IMG_6B_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_6B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6B_CTL7 0x488
union CAMSVSTG_IMG_6B_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_6B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6B_CTL8 0x48C
union CAMSVSTG_IMG_6B_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_6B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1C_CTL0 0x508
union CAMSVSTG_IMG_1C_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_1C : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_1C : 2;
		unsigned int rsv_18 : 14;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1C_CTL1 0x50C
union CAMSVSTG_IMG_1C_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_1C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1C_CTL2 0x510
union CAMSVSTG_IMG_1C_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_1C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1C_CTL3 0x514
union CAMSVSTG_IMG_1C_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_1C : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_1C : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1C_CTL4 0x518
union CAMSVSTG_IMG_1C_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_1C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1C_CTL5 0x51C
union CAMSVSTG_IMG_1C_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_1C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1C_CTL6 0x520
union CAMSVSTG_IMG_1C_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_1C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1C_CTL7 0x524
union CAMSVSTG_IMG_1C_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_1C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_1C_CTL8 0x528
union CAMSVSTG_IMG_1C_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_1C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2C_CTL0 0x53C
union CAMSVSTG_IMG_2C_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_2C : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_2C : 2;
		unsigned int rsv_18 : 14;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2C_CTL1 0x540
union CAMSVSTG_IMG_2C_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_2C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2C_CTL2 0x544
union CAMSVSTG_IMG_2C_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_2C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2C_CTL3 0x548
union CAMSVSTG_IMG_2C_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_2C : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_2C : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2C_CTL4 0x54C
union CAMSVSTG_IMG_2C_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_2C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2C_CTL5 0x550
union CAMSVSTG_IMG_2C_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_2C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2C_CTL6 0x554
union CAMSVSTG_IMG_2C_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_2C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2C_CTL7 0x558
union CAMSVSTG_IMG_2C_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_2C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_2C_CTL8 0x55C
union CAMSVSTG_IMG_2C_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_2C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3C_CTL0 0x570
union CAMSVSTG_IMG_3C_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_3C : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_3C : 2;
		unsigned int rsv_18 : 14;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3C_CTL1 0x574
union CAMSVSTG_IMG_3C_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_3C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3C_CTL2 0x578
union CAMSVSTG_IMG_3C_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_3C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3C_CTL3 0x57C
union CAMSVSTG_IMG_3C_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_3C : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_3C : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3C_CTL4 0x580
union CAMSVSTG_IMG_3C_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_3C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3C_CTL5 0x584
union CAMSVSTG_IMG_3C_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_3C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3C_CTL6 0x588
union CAMSVSTG_IMG_3C_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_3C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3C_CTL7 0x58C
union CAMSVSTG_IMG_3C_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_3C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_3C_CTL8 0x590
union CAMSVSTG_IMG_3C_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_3C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5C_CTL0 0x5D8
union CAMSVSTG_IMG_5C_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_5C : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_5C : 2;
		unsigned int rsv_18 : 14;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5C_CTL1 0x5DC
union CAMSVSTG_IMG_5C_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_5C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5C_CTL2 0x5E0
union CAMSVSTG_IMG_5C_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_5C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5C_CTL3 0x5E4
union CAMSVSTG_IMG_5C_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_5C : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_5C : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5C_CTL4 0x5E8
union CAMSVSTG_IMG_5C_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_5C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5C_CTL5 0x5EC
union CAMSVSTG_IMG_5C_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_5C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5C_CTL6 0x5F0
union CAMSVSTG_IMG_5C_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_5C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5C_CTL7 0x5F4
union CAMSVSTG_IMG_5C_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_5C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5C_CTL8 0x5F8
union CAMSVSTG_IMG_5C_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_5C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6C_CTL0 0x60C
union CAMSVSTG_IMG_6C_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_6C : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_6C : 2;
		unsigned int rsv_18 : 14;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6C_CTL1 0x610
union CAMSVSTG_IMG_6C_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_6C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6C_CTL2 0x614
union CAMSVSTG_IMG_6C_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_6C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6C_CTL3 0x618
union CAMSVSTG_IMG_6C_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_6C : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_6C : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6C_CTL4 0x61C
union CAMSVSTG_IMG_6C_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_6C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6C_CTL5 0x620
union CAMSVSTG_IMG_6C_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_6C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6C_CTL6 0x624
union CAMSVSTG_IMG_6C_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_6C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6C_CTL7 0x628
union CAMSVSTG_IMG_6C_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_6C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6C_CTL8 0x62C
union CAMSVSTG_IMG_6C_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_6C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5D_CTL0 0x778
union CAMSVSTG_IMG_5D_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_5D : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_5D : 2;
		unsigned int rsv_18 : 14;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5D_CTL1 0x77C
union CAMSVSTG_IMG_5D_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_5D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5D_CTL2 0x780
union CAMSVSTG_IMG_5D_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_5D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5D_CTL3 0x784
union CAMSVSTG_IMG_5D_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_5D : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_5D : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5D_CTL4 0x788
union CAMSVSTG_IMG_5D_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_5D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5D_CTL5 0x78C
union CAMSVSTG_IMG_5D_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_5D : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5D_CTL6 0x790
union CAMSVSTG_IMG_5D_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_5D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5D_CTL7 0x794
union CAMSVSTG_IMG_5D_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_5D : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_5D_CTL8 0x798
union CAMSVSTG_IMG_5D_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_5D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6D_CTL0 0x7AC
union CAMSVSTG_IMG_6D_CTL0 {
	struct {
		unsigned int CAMSVSTG_IMG_EN_6D : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_IMG_OFST_6D : 2;
		unsigned int rsv_18 : 14;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6D_CTL1 0x7B0
union CAMSVSTG_IMG_6D_CTL1 {
	struct {
		unsigned int CAMSVSTG_IMG_DIST_6D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6D_CTL2 0x7B4
union CAMSVSTG_IMG_6D_CTL2 {
	struct {
		unsigned int CAMSVSTG_IMG_MIN_DIST_6D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6D_CTL3 0x7B8
union CAMSVSTG_IMG_6D_CTL3 {
	struct {
		unsigned int CAMSVSTG_IMG_STRIDE_6D : 16;
		unsigned int CAMSVSTG_IMG_INIT_NUM_6D : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6D_CTL4 0x7BC
union CAMSVSTG_IMG_6D_CTL4 {
	struct {
		unsigned int CAMSVSTG_IMG_INIT_DELAY_6D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6D_CTL5 0x7C0
union CAMSVSTG_IMG_6D_CTL5 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_MSB_6D : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6D_CTL6 0x7C4
union CAMSVSTG_IMG_6D_CTL6 {
	struct {
		unsigned int CAMSVSTG_IMG_BASE_6D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6D_CTL7 0x7C8
union CAMSVSTG_IMG_6D_CTL7 {
	struct {
		unsigned int CAMSVSTG_IMG_END_MSB_6D : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_IMG_6D_CTL8 0x7CC
union CAMSVSTG_IMG_6D_CTL8 {
	struct {
		unsigned int CAMSVSTG_IMG_END_6D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_1A_CTL0 0x848
union CAMSVSTG_LEN_1A_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_1A : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_1A : 8;
		unsigned int CAMSVSTG_LEN_SIDE_BY_SIDE_1 : 1;
		unsigned int rsv_25 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_1A_CTL1 0x84C
union CAMSVSTG_LEN_1A_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_1A : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_1A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_1A_CTL2 0x850
union CAMSVSTG_LEN_1A_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_1A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_1A_CTL3 0x854
union CAMSVSTG_LEN_1A_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_1A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_1A_CTL4 0x858
union CAMSVSTG_LEN_1A_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_1A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_1A_CTL5 0x85C
union CAMSVSTG_LEN_1A_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_1A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_2A_CTL0 0x87C
union CAMSVSTG_LEN_2A_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_2A : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_2A : 8;
		unsigned int CAMSVSTG_LEN_SIDE_BY_SIDE_2 : 1;
		unsigned int rsv_25 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_2A_CTL1 0x880
union CAMSVSTG_LEN_2A_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_2A : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_2A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_2A_CTL2 0x884
union CAMSVSTG_LEN_2A_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_2A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_2A_CTL3 0x888
union CAMSVSTG_LEN_2A_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_2A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_2A_CTL4 0x88C
union CAMSVSTG_LEN_2A_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_2A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_2A_CTL5 0x890
union CAMSVSTG_LEN_2A_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_2A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_3A_CTL0 0x8B0
union CAMSVSTG_LEN_3A_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_3A : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_3A : 8;
		unsigned int CAMSVSTG_LEN_SIDE_BY_SIDE_3 : 1;
		unsigned int rsv_25 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_3A_CTL1 0x8B4
union CAMSVSTG_LEN_3A_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_3A : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_3A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_3A_CTL2 0x8B8
union CAMSVSTG_LEN_3A_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_3A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_3A_CTL3 0x8BC
union CAMSVSTG_LEN_3A_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_3A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_3A_CTL4 0x8C0
union CAMSVSTG_LEN_3A_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_3A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_3A_CTL5 0x8C4
union CAMSVSTG_LEN_3A_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_3A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_4A_CTL0 0x8E4
union CAMSVSTG_LEN_4A_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_4A : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_4A : 8;
		unsigned int CAMSVSTG_LEN_SIDE_BY_SIDE_4 : 1;
		unsigned int rsv_25 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_4A_CTL1 0x8E8
union CAMSVSTG_LEN_4A_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_4A : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_4A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_4A_CTL2 0x8EC
union CAMSVSTG_LEN_4A_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_4A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_4A_CTL3 0x8F0
union CAMSVSTG_LEN_4A_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_4A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_4A_CTL4 0x8F4
union CAMSVSTG_LEN_4A_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_4A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_4A_CTL5 0x8F8
union CAMSVSTG_LEN_4A_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_4A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5A_CTL0 0x918
union CAMSVSTG_LEN_5A_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_5A : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_5A : 8;
		unsigned int CAMSVSTG_LEN_SIDE_BY_SIDE_5 : 1;
		unsigned int rsv_25 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5A_CTL1 0x91C
union CAMSVSTG_LEN_5A_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_5A : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_5A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5A_CTL2 0x920
union CAMSVSTG_LEN_5A_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_5A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5A_CTL3 0x924
union CAMSVSTG_LEN_5A_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_5A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5A_CTL4 0x928
union CAMSVSTG_LEN_5A_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_5A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5A_CTL5 0x92C
union CAMSVSTG_LEN_5A_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_5A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6A_CTL0 0x94C
union CAMSVSTG_LEN_6A_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_6A : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_6A : 8;
		unsigned int CAMSVSTG_LEN_SIDE_BY_SIDE_6 : 1;
		unsigned int rsv_25 : 7;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6A_CTL1 0x950
union CAMSVSTG_LEN_6A_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_6A : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_6A : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6A_CTL2 0x954
union CAMSVSTG_LEN_6A_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_6A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6A_CTL3 0x958
union CAMSVSTG_LEN_6A_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_6A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6A_CTL4 0x95C
union CAMSVSTG_LEN_6A_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_6A : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6A_CTL5 0x960
union CAMSVSTG_LEN_6A_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_6A : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_1B_CTL0 0x9E8
union CAMSVSTG_LEN_1B_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_1B : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_1B : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_1B_CTL1 0x9EC
union CAMSVSTG_LEN_1B_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_1B : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_1B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_1B_CTL2 0x9F0
union CAMSVSTG_LEN_1B_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_1B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_1B_CTL3 0x9F4
union CAMSVSTG_LEN_1B_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_1B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_1B_CTL4 0x9F8
union CAMSVSTG_LEN_1B_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_1B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_1B_CTL5 0x9FC
union CAMSVSTG_LEN_1B_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_1B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_2B_CTL0 0xA1C
union CAMSVSTG_LEN_2B_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_2B : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_2B : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_2B_CTL1 0xA20
union CAMSVSTG_LEN_2B_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_2B : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_2B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_2B_CTL2 0xA24
union CAMSVSTG_LEN_2B_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_2B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_2B_CTL3 0xA28
union CAMSVSTG_LEN_2B_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_2B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_2B_CTL4 0xA2C
union CAMSVSTG_LEN_2B_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_2B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_2B_CTL5 0xA30
union CAMSVSTG_LEN_2B_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_2B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_3B_CTL0 0xA50
union CAMSVSTG_LEN_3B_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_3B : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_3B : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_3B_CTL1 0xA54
union CAMSVSTG_LEN_3B_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_3B : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_3B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_3B_CTL2 0xA58
union CAMSVSTG_LEN_3B_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_3B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_3B_CTL3 0xA5C
union CAMSVSTG_LEN_3B_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_3B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_3B_CTL4 0xA60
union CAMSVSTG_LEN_3B_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_3B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_3B_CTL5 0xA64
union CAMSVSTG_LEN_3B_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_3B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_4B_CTL0 0xA84
union CAMSVSTG_LEN_4B_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_4B : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_4B : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_4B_CTL1 0xA88
union CAMSVSTG_LEN_4B_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_4B : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_4B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_4B_CTL2 0xA8C
union CAMSVSTG_LEN_4B_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_4B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_4B_CTL3 0xA90
union CAMSVSTG_LEN_4B_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_4B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_4B_CTL4 0xA94
union CAMSVSTG_LEN_4B_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_4B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_4B_CTL5 0xA98
union CAMSVSTG_LEN_4B_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_4B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5B_CTL0 0xAB8
union CAMSVSTG_LEN_5B_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_5B : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_5B : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5B_CTL1 0xABC
union CAMSVSTG_LEN_5B_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_5B : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_5B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5B_CTL2 0xAC0
union CAMSVSTG_LEN_5B_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_5B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5B_CTL3 0xAC4
union CAMSVSTG_LEN_5B_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_5B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5B_CTL4 0xAC8
union CAMSVSTG_LEN_5B_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_5B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5B_CTL5 0xACC
union CAMSVSTG_LEN_5B_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_5B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6B_CTL0 0xAEC
union CAMSVSTG_LEN_6B_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_6B : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_6B : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6B_CTL1 0xAF0
union CAMSVSTG_LEN_6B_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_6B : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_6B : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6B_CTL2 0xAF4
union CAMSVSTG_LEN_6B_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_6B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6B_CTL3 0xAF8
union CAMSVSTG_LEN_6B_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_6B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6B_CTL4 0xAFC
union CAMSVSTG_LEN_6B_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_6B : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6B_CTL5 0xB00
union CAMSVSTG_LEN_6B_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_6B : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_1C_CTL0 0xB88
union CAMSVSTG_LEN_1C_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_1C : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_1C : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_1C_CTL1 0xB8C
union CAMSVSTG_LEN_1C_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_1C : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_1C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_1C_CTL2 0xB90
union CAMSVSTG_LEN_1C_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_1C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_1C_CTL3 0xB94
union CAMSVSTG_LEN_1C_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_1C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_1C_CTL4 0xB98
union CAMSVSTG_LEN_1C_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_1C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_1C_CTL5 0xB9C
union CAMSVSTG_LEN_1C_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_1C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_2C_CTL0 0xBBC
union CAMSVSTG_LEN_2C_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_2C : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_2C : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_2C_CTL1 0xBC0
union CAMSVSTG_LEN_2C_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_2C : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_2C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_2C_CTL2 0xBC4
union CAMSVSTG_LEN_2C_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_2C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_2C_CTL3 0xBC8
union CAMSVSTG_LEN_2C_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_2C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_2C_CTL4 0xBCC
union CAMSVSTG_LEN_2C_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_2C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_2C_CTL5 0xBD0
union CAMSVSTG_LEN_2C_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_2C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_3C_CTL0 0xBF0
union CAMSVSTG_LEN_3C_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_3C : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_3C : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_3C_CTL1 0xBF4
union CAMSVSTG_LEN_3C_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_3C : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_3C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_3C_CTL2 0xBF8
union CAMSVSTG_LEN_3C_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_3C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_3C_CTL3 0xBFC
union CAMSVSTG_LEN_3C_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_3C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_3C_CTL4 0xC00
union CAMSVSTG_LEN_3C_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_3C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_3C_CTL5 0xC04
union CAMSVSTG_LEN_3C_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_3C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5C_CTL0 0xC58
union CAMSVSTG_LEN_5C_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_5C : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_5C : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5C_CTL1 0xC5C
union CAMSVSTG_LEN_5C_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_5C : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_5C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5C_CTL2 0xC60
union CAMSVSTG_LEN_5C_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_5C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5C_CTL3 0xC64
union CAMSVSTG_LEN_5C_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_5C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5C_CTL4 0xC68
union CAMSVSTG_LEN_5C_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_5C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5C_CTL5 0xC6C
union CAMSVSTG_LEN_5C_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_5C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6C_CTL0 0xC8C
union CAMSVSTG_LEN_6C_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_6C : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_6C : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6C_CTL1 0xC90
union CAMSVSTG_LEN_6C_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_6C : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_6C : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6C_CTL2 0xC94
union CAMSVSTG_LEN_6C_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_6C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6C_CTL3 0xC98
union CAMSVSTG_LEN_6C_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_6C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6C_CTL4 0xC9C
union CAMSVSTG_LEN_6C_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_6C : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6C_CTL5 0xCA0
union CAMSVSTG_LEN_6C_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_6C : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5D_CTL0 0xDF8
union CAMSVSTG_LEN_5D_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_5D : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_5D : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5D_CTL1 0xDFC
union CAMSVSTG_LEN_5D_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_5D : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_5D : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5D_CTL2 0xE00
union CAMSVSTG_LEN_5D_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_5D : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5D_CTL3 0xE04
union CAMSVSTG_LEN_5D_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_5D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5D_CTL4 0xE08
union CAMSVSTG_LEN_5D_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_5D : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_5D_CTL5 0xE0C
union CAMSVSTG_LEN_5D_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_5D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6D_CTL0 0xE2C
union CAMSVSTG_LEN_6D_CTL0 {
	struct {
		unsigned int CAMSVSTG_LEN_EN_6D : 1;
		unsigned int rsv_1 : 15;
		unsigned int CAMSVSTG_LEN_LINE_6D : 8;
		unsigned int rsv_24 : 8;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6D_CTL1 0xE30
union CAMSVSTG_LEN_6D_CTL1 {
	struct {
		unsigned int CAMSVSTG_LEN_ADDR_OFST_6D : 12;
		unsigned int rsv_12 : 4;
		unsigned int CAMSVSTG_LEN_STRIDE_6D : 16;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6D_CTL2 0xE34
union CAMSVSTG_LEN_6D_CTL2 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_MSB_6D : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6D_CTL3 0xE38
union CAMSVSTG_LEN_6D_CTL3 {
	struct {
		unsigned int CAMSVSTG_LEN_BASE_6D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6D_CTL4 0xE3C
union CAMSVSTG_LEN_6D_CTL4 {
	struct {
		unsigned int CAMSVSTG_LEN_END_MSB_6D : 8;
		unsigned int rsv_8 : 24;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVSTG_LEN_6D_CTL5 0xE40
union CAMSVSTG_LEN_6D_CTL5 {
	struct {
		unsigned int CAMSVSTG_LEN_END_6D : 32;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_ROOT_SECURE_CTRL 0x000
union CAMSVCENTRAL_ROOT_SECURE_CTRL {
	struct {
		unsigned int rsv_0 : 16;
		unsigned int CAMSVCENTRAL_ROOT_UID_SEL : 1;
		unsigned int rsv_17 : 15;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_ROOT_CAMSV_CID 0x004
union CAMSVCENTRAL_ROOT_CAMSV_CID {
	struct {
		unsigned int CAMSVCENTRAL_ROOT_CAMSV_CID : 5;
		unsigned int rsv_5 : 27;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_ROOT_CID_CHK_IRQ_TRIG 0x008
union CAMSVCENTRAL_ROOT_CID_CHK_IRQ_TRIG {
	struct {
		unsigned int CAMSVCENTRAL_ROOT_CID_CHK_VERIFY_EN : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_ROOT_SECURE_MODE_8S 0x00C
union CAMSVCENTRAL_ROOT_SECURE_MODE_8S {
	struct {
		unsigned int CAMSVCENTRAL_ROOT_ROOT_MSTREAM_EN : 1;
		unsigned int CAMSVCENTRAL_ROOT_CAMSYS_SECURE_EN : 1;
		unsigned int rsv_2 : 29;
		unsigned int CAMSVCENTRAL_ROOT_SWITCH_TO_8S_SECURE : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_ROOT_SECURE_CTRL_CQI 0x010
union CAMSVCENTRAL_ROOT_SECURE_CTRL_CQI {
	struct {
		unsigned int rsv_0 : 16;
		unsigned int CAMSVCENTRAL_ROOT_UID_SEL_CQI : 1;
		unsigned int rsv_17 : 15;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_ROOT_SECURE_REGISTER_CQI1 0x014
union CAMSVCENTRAL_ROOT_SECURE_REGISTER_CQI1 {
	struct {
		unsigned int CAMSVCENTRAL_ROOT_GDOMAIN_CQI_E1 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVCENTRAL_ROOT_GSECURE_CQI_E1 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_ROOT_SECURE_REGISTER_CQI2 0x018
union CAMSVCENTRAL_ROOT_SECURE_REGISTER_CQI2 {
	struct {
		unsigned int CAMSVCENTRAL_ROOT_GDOMAIN_CQI_E2 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVCENTRAL_ROOT_GSECURE_CQI_E2 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_ROOT_OBT_MODE 0x030
union CAMSVCENTRAL_ROOT_OBT_MODE {
	struct {
		unsigned int CAMSVCENTRAL_ROOT_RST_SEL : 1;
		unsigned int rsv_1 : 31;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_ROOT_RAWA_CID 0x034
union CAMSVCENTRAL_ROOT_RAWA_CID {
	struct {
		unsigned int CAMSVCENTRAL_ROOT_RAWA_CID : 5;
		unsigned int rsv_5 : 27;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_ROOT_RAWB_CID 0x038
union CAMSVCENTRAL_ROOT_RAWB_CID {
	struct {
		unsigned int CAMSVCENTRAL_ROOT_RAWB_CID : 5;
		unsigned int rsv_5 : 27;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_ROOT_RAWC_CID 0x03C
union CAMSVCENTRAL_ROOT_RAWC_CID {
	struct {
		unsigned int CAMSVCENTRAL_ROOT_RAWC_CID : 5;
		unsigned int rsv_5 : 27;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_ROOT_PDA0_CID 0x040
union CAMSVCENTRAL_ROOT_PDA0_CID {
	struct {
		unsigned int CAMSVCENTRAL_ROOT_PDA0_CID : 5;
		unsigned int rsv_5 : 27;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVCENTRAL_ROOT_PDA1_CID 0x044
union CAMSVCENTRAL_ROOT_PDA1_CID {
	struct {
		unsigned int CAMSVCENTRAL_ROOT_PDA1_CID : 5;
		unsigned int rsv_5 : 27;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_IMG1 0x100
union CAMSVDMA_ROOT_SECURE_REGISTER_IMG1 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_IMG1 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_IMG1 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_IMG2 0x104
union CAMSVDMA_ROOT_SECURE_REGISTER_IMG2 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_IMG2 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_IMG2 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_IMG3 0x108
union CAMSVDMA_ROOT_SECURE_REGISTER_IMG3 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_IMG3 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_IMG3 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_IMG4 0x10C
union CAMSVDMA_ROOT_SECURE_REGISTER_IMG4 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_IMG4 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_IMG4 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_IMG5 0x110
union CAMSVDMA_ROOT_SECURE_REGISTER_IMG5 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_IMG5 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_IMG5 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_IMG6 0x114
union CAMSVDMA_ROOT_SECURE_REGISTER_IMG6 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_IMG6 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_IMG6 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_IMG7 0x118
union CAMSVDMA_ROOT_SECURE_REGISTER_IMG7 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_IMG7 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_IMG7 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_IMG8 0x11C
union CAMSVDMA_ROOT_SECURE_REGISTER_IMG8 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_IMG8 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_IMG8 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_IMG9 0x120
union CAMSVDMA_ROOT_SECURE_REGISTER_IMG9 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_IMG9 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_IMG9 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_IMG10 0x124
union CAMSVDMA_ROOT_SECURE_REGISTER_IMG10 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_IMG10 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_IMG10 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_IMG11 0x128
union CAMSVDMA_ROOT_SECURE_REGISTER_IMG11 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_IMG11 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_IMG11 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_IMG12 0x12C
union CAMSVDMA_ROOT_SECURE_REGISTER_IMG12 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_IMG12 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_IMG12 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_IMG13 0x130
union CAMSVDMA_ROOT_SECURE_REGISTER_IMG13 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_IMG13 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_IMG13 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_IMG14 0x134
union CAMSVDMA_ROOT_SECURE_REGISTER_IMG14 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_IMG14 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_IMG14 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_IMG15 0x138
union CAMSVDMA_ROOT_SECURE_REGISTER_IMG15 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_IMG15 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_IMG15 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_IMG16 0x13C
union CAMSVDMA_ROOT_SECURE_REGISTER_IMG16 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_IMG16 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_IMG16 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_LEN1 0x140
union CAMSVDMA_ROOT_SECURE_REGISTER_LEN1 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_LEN1 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_LEN1 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_LEN2 0x144
union CAMSVDMA_ROOT_SECURE_REGISTER_LEN2 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_LEN2 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_LEN2 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_LEN3 0x148
union CAMSVDMA_ROOT_SECURE_REGISTER_LEN3 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_LEN3 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_LEN3 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_LEN4 0x14C
union CAMSVDMA_ROOT_SECURE_REGISTER_LEN4 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_LEN4 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_LEN4 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_LEN5 0x150
union CAMSVDMA_ROOT_SECURE_REGISTER_LEN5 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_LEN5 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_LEN5 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_LEN6 0x154
union CAMSVDMA_ROOT_SECURE_REGISTER_LEN6 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_LEN6 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_LEN6 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_FH1 0x160
union CAMSVDMA_ROOT_SECURE_REGISTER_FH1 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_FH1 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_FH1 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_FH2 0x164
union CAMSVDMA_ROOT_SECURE_REGISTER_FH2 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_FH2 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_FH2 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_FH3 0x168
union CAMSVDMA_ROOT_SECURE_REGISTER_FH3 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_FH3 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_FH3 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_FH4 0x16C
union CAMSVDMA_ROOT_SECURE_REGISTER_FH4 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_FH4 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_FH4 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_FH5 0x170
union CAMSVDMA_ROOT_SECURE_REGISTER_FH5 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_FH5 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_FH5 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_FH6 0x174
union CAMSVDMA_ROOT_SECURE_REGISTER_FH6 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_FH6 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_FH6 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_FH7 0x178
union CAMSVDMA_ROOT_SECURE_REGISTER_FH7 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_FH7 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_FH7 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_SECURE_REGISTER_FH8 0x17C
union CAMSVDMA_ROOT_SECURE_REGISTER_FH8 {
	struct {
		unsigned int CAMSVDMA_ROOT_GDOMAIN_FH8 : 8;
		unsigned int rsv_8 : 23;
		unsigned int CAMSVDMA_ROOT_GSECURE_FH8 : 1;
	} Bits;
	unsigned int Raw;
};

#define REG_CAMSVDMA_ROOT_RSV_ROOT 0x1A0
union CAMSVDMA_ROOT_RSV_ROOT {
	struct {
		unsigned int CAMSVDMA_ROOT_RSV_ROOT : 32;
	} Bits;
	unsigned int Raw;
};

/* define shift */
#define CAMSVCENTRAL_FBC0_TAG_SHIFT \
	(REG_CAMSVCENTRAL_FBC0_TAG2 - REG_CAMSVCENTRAL_FBC0_TAG1)
#define CAMSVCENTRAL_FBC1_TAG_SHIFT \
	(REG_CAMSVCENTRAL_FBC1_TAG2 - REG_CAMSVCENTRAL_FBC1_TAG1)
#define CAMSVCENTRAL_GROUP_TAG_SHIFT \
	(REG_CAMSVCENTRAL_HOST_GROUP_TAG1 - REG_CAMSVCENTRAL_HOST_GROUP_TAG0)
#define CAMSVCENTRAL_GRAB_PXL_TAG_SHIFT \
	(REG_CAMSVCENTRAL_GRAB_PXL_TAG2 - REG_CAMSVCENTRAL_GRAB_PXL_TAG1)
#define CAMSVCENTRAL_GRAB_LIN_TAG_SHIFT \
	(REG_CAMSVCENTRAL_GRAB_LIN_TAG2 - REG_CAMSVCENTRAL_GRAB_LIN_TAG1)
#define CAMSVCENTRAL_VF_ST_TAG_SHIFT \
	(REG_CAMSVCENTRAL_VF_ST_TAG2 - REG_CAMSVCENTRAL_VF_ST_TAG1)
#define CAMSVCENTRAL_FORMAT_TAG_SHIFT \
	(REG_CAMSVCENTRAL_FORMAT_TAG2 - REG_CAMSVCENTRAL_FORMAT_TAG1)
#define CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG_SHIFT \
	(REG_CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG2 - REG_CAMSVCENTRAL_SOF_DELAY_PERIOD_TAG1)
#define CAMSVCENTRAL_CONFG_TAG_SHIFT \
	(REG_CAMSVCENTRAL_CONFG_TAG2 - REG_CAMSVCENTRAL_CONFG_TAG1)
#define CAMSVCENTRAL_INT_EXP0_TAG_SHIFT \
	(REG_CAMSVCENTRAL_INT_EXP0_TAG2 - REG_CAMSVCENTRAL_INT_EXP0_TAG1)
#define CAMSVCENTRAL_INT_EXP1_TAG_SHIFT \
	(REG_CAMSVCENTRAL_INT_EXP1_TAG2 - REG_CAMSVCENTRAL_INT_EXP1_TAG1)
#define CAMSVCENTRAL_FH_SPARE_SHIFT \
	(REG_CAMSVCENTRAL_FH_SPARE_TAG2 - REG_CAMSVCENTRAL_FH_SPARE_TAG1)

#define CAMSVCENTRAL_STATUS_EN_TAG_SHIFT \
	(REG_CAMSVCENTRAL_STATUS_EN_TAG2 - REG_CAMSVCENTRAL_STATUS_EN_TAG1)
#define CAMSVCENTRAL_STATUS_TAG_SHIFT \
	(REG_CAMSVCENTRAL_STATUS_TAG2 - REG_CAMSVCENTRAL_STATUS_TAG1)

#define CAMSVCENTRAL_STATUS_VM_SHIFT \
	(REG_CAMSVCENTRAL_STATUS_VM2 - REG_CAMSVCENTRAL_STATUS_VM1)
#define CAMSVDMATOP_WDMA_BASE_ADDR_IMG_SHIFT \
	(REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG2A - REG_CAMSVDMATOP_WDMA_BASE_ADDR_IMG1A)
#define CAMSVDMATOP_WDMA_BASE_ADDR_LEN_SHIFT \
	(REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN2A - REG_CAMSVDMATOP_WDMA_BASE_ADDR_LEN1A)

#define CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG_SHIFT \
	(REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG2A - REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_IMG1A)
#define CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN_SHIFT \
	(REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN2A - REG_CAMSVDMATOP_WDMA_BASE_ADDR_MSB_LEN1A)

#define CAMSVDMATOP_WDMA_BASIC_IMG_SHIFT \
	(REG_CAMSVDMATOP_WDMA_BASIC_IMG2A - REG_CAMSVDMATOP_WDMA_BASIC_IMG1A)
#define CAMSVDMATOP_WDMA_BASIC_LEN_SHIFT \
	(REG_CAMSVDMATOP_WDMA_BASIC_LEN2A - REG_CAMSVDMATOP_WDMA_BASIC_LEN1A)

#define CAMSVSTG_TAG_IMG_SHIFT \
	(REG_CAMSVSTG_IMG_2A_CTL0 - REG_CAMSVSTG_IMG_1A_CTL0)
#define CAMSVSTG_TAG_LEN_SHIFT \
	(REG_CAMSVSTG_LEN_2A_CTL0 - REG_CAMSVSTG_LEN_1A_CTL0)

#define CAMSVDMATOP_WDMA_SPECIAL_EN_SHIFT \
	(REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG2A - REG_CAMSVDMATOP_WDMA_SPECIAL_EN_IMG1A)
#define CAMSVDMATOP_WDMA_SLC_CTRL_IMG_SHIFT \
	(REG_CAMSVDMATOP_WDMA_SLC_CTRL_IMG2A - REG_CAMSVDMATOP_WDMA_SLC_CTRL_IMG1A)

#define CAMSVCENTRAL_SKIP_LOG_SHIFT \
	(REG_CAMSVCENTRAL_SKIP_LOG0_VM2 - REG_CAMSVCENTRAL_SKIP_LOG0_VM1)

/* this need check */

/* cam mraw */
#define REG_CAMSYS_MRAW						0x3a680000
#define REG_CAMSV_ROOT						0x3a699000

/* urgent / ultra / pre-ultra normal bit */

#define pre_ultra_en			BIT(0)
#define ultra_en				BIT(1)
#define urgent_en				BIT(2)
#define normal_en				BIT(3)
#define prefill_urgent_en		BIT(4)

#define cqi_urgent_en			BIT(31)
#define cqi_ultra_en			BIT(28)
#define cqi_pre_ultra_en		BIT(28)
#define cqi_normal_en			BIT(31)

#define CAMSV_MULTI_THREAD_CQ_THR1_THR_DONE_ST_MASK (1U << 0)

#define CAMSVCENTRAL_SLICE_DONE_ST_MASK (1U << 13)
#define CAMSVCENTRAL_DMA_SRAM_FULL_ST_VM1_MASK (1U << 14)
#define CAMSVCENTRAL_SW_PASS1_DONE_0_ST_MASK (1U << 23)
#define CAMSVCENTRAL_SOF_ST_TAG_MASK (1U << 24)
#define CAMSVCENTRAL_GRAB_ERR_TAG_MASK (1U << 26)
#define CAMSVCENTRAL_OVRUN_ERR_TAG_MASK (1U << 27)
#define CAMSVCENTRAL_DB_LOAD_ERR_MASK (1U << 28)
#define CAMSVCENTRAL_GROUP0_SKIP_ERR_MASK (1U << 29)
#define exp_0_bid (19)
#define exp_1_bid (20)
#define CAMSVCENTRAL_SW_ENQ_ERR_ST (1U << 16)

#endif	/* _CAMSV_REGS_H */
