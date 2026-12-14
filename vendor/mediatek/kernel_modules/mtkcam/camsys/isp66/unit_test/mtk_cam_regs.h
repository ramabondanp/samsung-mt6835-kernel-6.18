/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2024 MediaTek Inc.
 * Author: Kuan-Yu Su <kuan-yu.su@mediatek.com>
 */

/* normal siganl */
#define VS_INT_ST			(1L << 0)
#define TG_INT1_ST			(1L << 1)
#define TG_INT2_ST			(1L << 2)
#define EXPDON_ST			(1L << 5)
#define SOF_INT_ST			(1L << 8)
#define HW_PASS1_DON_ST			(1L << 1)
#define SW_PASS1_DON_ST			(1L << 2)

/* YUV siganl */
#define YUV_PASS1_DON_ST		(1L << 0)
#define YUV_DON_ST			(1L << 1)
#define YUV_DMA_ERR_ST			(1L << 2)

/* err status */
#define TG_OVRUN_ST			(1L << 6)
#define TG_GBERR_ST			(1L << 7)
//#define CQ_DB_LOAD_ERR_ST		(1L << 12)
#define CQ_MAIN_CODE_ERR_ST		(1L << 19)
#define CQ_MAIN_VS_ERR_ST		(1L << 20)
#define CQ_MAIN_TRIG_DLY_ST		(1L << 21)
#define SW_ENQUE_ERR_ST		(1L << 5)
#define DMA_ERR_ST			(1L << 4)

/* CAM DMA done status */
#define IMGO_DONE_ST			(1L << 0)
//#define CQI_R1_DONE_ST			(1L << 8)

#define DCIF_LAST_SOF_INT_ST		(1L << 5)
#define DCIF_LAST_CQ_START_INT_ST	(1L << 7)

enum topdebug_event {
	ALL_THE_TIME	= 1 << 0,
	TG_OVERRUN	= 1 << 1,
	CQ_MAIN_VS_ERR	= 1 << 2,
	CQ_SUB_VS_ERR	= 1 << 3,
	RAW_DMA_ERR	= 1 << 4,
	YUV_DMA_ERR	= 1 << 5,
};

/* IRQ signal mask */
#define INT_ST_MASK_CAM (VS_INT_ST	 |\
			 TG_INT1_ST	 |\
			 TG_INT2_ST	 |\
			 EXPDON_ST       |\
			 SOF_INT_ST)

#define INT17_ST_MASK_CAM ( |\
			 HW_PASS1_DON_ST |\
			 SW_PASS1_DON_ST)


/* IRQ Error Mask */
#define INT18_ST_MASK_CAM_ERR (TG_OVRUN_ST	 |\
			     TG_GBERR_ST)

#define INT17_ST_MASK_CAM_ERR (DMA_ERR_ST)

#define INT21_ST_MASK_CAM_ERR (CQ_MAIN_CODE_ERR_ST	 |\
					 CQ_MAIN_VS_ERR_S)

/* SENINF PART */
#define ISP_SENINF_CG_ASYNC_CG(regs)			(regs + 0x0000)
#define ISP_SENINF_CG_OUTMUX_CG(regs)			(regs + 0x0004)
#define ISP_SENINF_CG_ASYNC_CG_CON(regs)			(regs + 0x0010)
#define ISP_SENINF_CG_OUTMUX_CG_CON(regs)			(regs + 0x0014)
#define ISP_SENINF_TOP_CTL(regs)			(regs + 0x0018)

#define ISP_SENINF_TOP_SENINF_ASYNC_CFG(regs)			(regs + 0x0000)

#define ISP_SENINF_TM_BASE_BY_ID(base, id)			(base + 0x200 * id)
#define ISP_SENINF_TM_CORE0_CTL(regs)			(regs + 0x0010)
#define ISP_SENINF_TM_SIZE(regs)			(regs + 0x0018)
#define ISP_SENINF_TM_DUM(regs)				(regs + 0x001C)
#define ISP_SENINF_TM_CON0(regs)			(regs + 0x0024)
#define ISP_SENINF_TM_CON1(regs)			(regs + 0x0028)
#define ISP_SENINF_TM_CON2(regs)			(regs + 0x002C)
#define ISP_SENINF_TM_CON3(regs)			(regs + 0x0030)
#define ISP_SENINF_TM_BIT(regs)				(regs + 0x0080)

#define ISP_SENINF_TM_EXP1_CTRL(regs)			(regs + 0x0044)
#define ISP_SENINF_TM_EXP2_CTRL(regs)			(regs + 0x0048)
#define ISP_SENINF_TM_EXP3_CTRL(regs)			(regs + 0x004C)

#define ISP_SENINF_OUTMUX_PIX_MODE(regs)		(regs + 0x0008)
#define ISP_SENINF_OUTMUX_SOURCE_CFG0(regs)		(regs + 0x000C)
#define ISP_SENINF_OUTMUX_SOURCE_CFG1(regs)		(regs + 0x0010)
#define ISP_SENINF_OUTMUX_SOURCE_CFG2(regs)		(regs + 0x0014)
#define ISP_SENINF_OUTMUX_SRC_SEL(regs)			(regs + 0x0018)
#define ISP_SENINF_OUTMUX_CFG_DONE(regs)		(regs + 0x001C)
#define ISP_SENINF_OUTMUX_CFG_CTRL(regs)		(regs + 0x0020)
#define ISP_SENINF_OUTMUX_CFG_RDY(regs)			(regs + 0x002C)
#define ISP_SENINF_OUTMUX_SW_RST(regs)			(regs + 0x0034)
#define ISP_SENINF_OUTMUX_IRQ_EN(regs)			(regs + 0x0040)

#define ISP_SENINF_OUTMUX_TAG_VCDT(regs, tag)		(regs + 0x0100 + (tag * 0x1c))
#define ISP_SENINF_OUTMUX_TAG_EXP_SIZE(regs, tag)	(regs + 0x0104 + (tag * 0x1c))
#define ISP_SENINF_OUTMUX_TAG_EXP_BYTE_2_PIX(regs, tag)	(regs + 0x0114 + (tag * 0x1c))

/* CAM IRQ */
#define CAM_REG_CTL_RAW_INT17_EN(regs)			(regs + 0x0900)
#define CAM_REG_CTL_RAW_INT17_STATUS(regs)		(regs + 0x0904)
#define CAM_REG_CTL_RAW_INT18_EN(regs)			(regs + 0x0910)
#define CAM_REG_CTL_RAW_INT18_STATUS(regs)		(regs + 0x0914)
#define CAM_REG_CTL_RAW_INT21_EN(regs)			(regs + 0x0940)
#define CAM_REG_CTL_RAW_INT21_STATUS(regs)		(regs + 0x0944)
#define CAM_REG_CTL_RAW_INT20_EN(regs)			(regs + 0x0930)
#define CAM_REG_CTL_RAW_INT20_STATUS(regs)		(regs + 0x0934)

#define CAM_REG_CTL_RAW_INT2_EN(regs)			(regs + 0x0810) //raw dmao done
#define CAM_REG_CTL_RAW_INT2_STATUS(regs)		(regs + 0x0814)
#define CAM_REG_CTL_RAW_INT3_EN(regs)			(regs + 0x0820) //raw dmai done
#define CAM_REG_CTL_RAW_INT3_STATUS(regs)		(regs + 0x0824)
#define CAM_REG_CTL_RAW_INT5_EN(regs)			(regs + 0x0840)
#define CAM_REG_CTL_RAW_INT5_STATUS(regs)		(regs + 0x0844)

#define CAM_REG_CTL_RAW_INT17_STATUSX(regs)		(regs + 0x0908)
#define CAM_REG_CTL_RAW_INT18_STATUSX(regs)		(regs + 0x0918)
#define CAM_REG_CTL_RAW_INT21_STATUSX(regs)		(regs + 0x0948)
#define CAM_REG_CTL_RAW_INT20_STATUSX(regs)		(regs + 0x0938)
#define CAM_REG_CTL_RAW_INT2_STATUSX(regs)		(regs + 0x0818)
#define CAM_REG_CTL_RAW_INT3_STATUSX(regs)		(regs + 0x0828)
#define CAM_REG_CTL_RAW_INT5_STATUSX(regs)		(regs + 0x0848)
#define CTL_CQ_THR0_DONE_ST				BIT(0)
#define CTL_CQ_THRSUB_DONE_ST				BIT(4)


#define CAM_REG_CTL2_RAW_INT17_EN(regs)			(regs + 0x0900)
#define CAM_REG_CTL2_RAW_INT2_EN(regs)			(regs + 0x0810)
#define CAM_REG_CTL2_RAW_INT5_EN(regs)			(regs + 0x0840)

#define CAM_REG_CTL2_RAW_INT17_STATUS(regs)		(regs + 0x0904)
#define CAM_REG_CTL2_RAW_INT2_STATUS(regs)		(regs + 0x0814)
#define CAM_REG_CTL2_RAW_INT5_STATUS(regs)		(regs + 0x0844)

#define CAM_REG_CTL2_RAW_INT17_STATUSX(regs)		(regs + 0x0908)
#define CAM_REG_CTL2_RAW_INT2_STATUSX(regs)		    (regs + 0x0818)
#define CAM_REG_CTL2_RAW_INT5_STATUSX(regs)		    (regs + 0x0848)

#define CAM_REG_CTL5_RAW_INT2_STATUS(regs)		(regs + 0x0814)
#define CAM_REG_CTL5_RAW_INT5_STATUS(regs)		(regs + 0x0844)

#define CAM_REG_CTL5_RAW_INT2_STATUSX(regs)		(regs + 0x0818)
#define CAM_REG_CTL5_RAW_INT5_STATUSX(regs)		(regs + 0x0848)

#define CAM_REG_CTL_RAW_MOD5_DCM_DIS			0x0D10
#define CAM_REG_CTL_RAW_MOD6_DCM_DIS			0x0D14

#define CAM_REG_CTL_RFBC_EN				    0x0100
#define CAM_REG_CTL_RFBC_INC				0x0110

#define CAM_REG_CTL_WFBC_EN				    0x0108
#define CAM_REG_CTL_WFBC_INC				0x0118

#define CAM_REG_CQ_THR0_CTL(regs)			    (regs + 0x1010)
#define CAM_REG_CQ_THR0_BASEADDR(regs)			(regs + 0x1014)
#define CAM_REG_CQ_THR0_DESC_SIZE(regs)			(regs + 0x101C)

#define CAM_REG_TG_SEN_MODE(regs)			(regs + 0x1100)
#define TG_CMOS_RDY_SEL					    BIT(14)
#define CAM_REG_TG_SEN_GRAB_PXL(regs)			(regs + 0x1108)
#define CAM_REG_TG_SEN_GRAB_LIN(regs)			(regs + 0x110C)
#define CAM_REG_TG_PATH_CFG(regs)			(regs + 0x1110)
#define TG_FULL_SEL							BIT(15)
#define CAM_REG_TG_FRMSIZE_ST(regs)			(regs + 0x1138)
#define CAM_REG_TG_VSEOL_SUB_CTL(regs)			(regs + 0x1160)
#define CAM_REG_TG_FRMSIZE_ST_R(regs)			(regs + 0x116C)

#define REG_CQI_R1A_CON0					0x2220
#define REG_CQI_R1A_CON1					0x2224
#define REG_CQI_R1A_CON2					0x2228
#define REG_CQI_R1A_CON3					0x222c
#define REG_CQI_R1A_CON4					0x2230

/* RAW_DMA_TOP_ERR_STAT */
#define REG_RAWI_R2_ERR_STAT				0x0238
#define REG_UFDI_R2_ERR_STAT				0x02b8
#define REG_RAWI_R5_ERR_STAT				0x0438
#define REG_UFDI_R5_ERR_STAT				0x04b8
#define REG_LSCI_R1_ERR_STAT				0x0678
#define REG_BPCI_R1_ERR_STAT				0x0538
#define REG_BPCI_R2_ERR_STAT				0x0588
#define REG_BPCI_R3_ERR_STAT				0x05d8
#define REG_PDI_R1_ERR_STAT					0x06c8
#define REG_AEI_R1_ERR_STAT					0x0718
#define REG_CACI_R1_ERR_STAT				0x0948
#define REG_IMGO_R1_ERR_STAT				0x1038
#define REG_UFEO_R1_ERR_STAT				0x10f8
#define REG_PDO_R1_ERR_STAT					0x1278
#define REG_FHO_R1_ERR_STAT					0x1338
#define REG_FLKO_R1_ERR_STAT				0x1398
#define REG_DRZB2NO_R1_ERR_STAT				0x15d8


/* YUV_DMA_TOP_ERR_STAT */
#define REG_YUVO_R1_ERR_STAT				0x1038
#define REG_YUVBO_R1_ERR_STAT				0x10f8
#define REG_YUVCO_R1_ERR_STAT				0x11b8
#define REG_YUVDO_R1_ERR_STAT				0x1278
#define REG_YUVO_R3_ERR_STAT				0x1338
#define REG_YUVBO_R3_ERR_STAT				0x13f8
#define REG_YUVCO_R3_ERR_STAT				0x14b8
#define REG_YUVDO_R3_ERR_STAT				0x1578
#define REG_YUVO_R2_ERR_STAT				0x1638
#define REG_YUVBO_R2_ERR_STAT				0x1698
#define REG_YUVO_R4_ERR_STAT				0x16f8
#define REG_YUVBO_R4_ERR_STAT				0x1758
#define REG_TCYSO_R1_ERR_STAT				0x17b8
#define REG_RZH1N2TO_R2_ERR_STAT			0x1818
#define REG_DRZH2NO_R1_ERR_STAT				0x1878
#define REG_DRZH2NO_R8_ERR_STAT				0x18d8
#define REG_DRZS4NO_R3_ERR_STAT				0x1938
#define REG_DRZH1NO_R1_ERR_STAT				0x1998
#define REG_DRZH1NBO_R1_ERR_STAT			0x19f8

/* YUV_DMA_TOP_ERR_STAT (From RAW to YUV) */
#define REG_LTMSBO_R1_ERR_STAT				0x20f8
#define REG_LTMSGO_R1_ERR_STAT				0x2158
#define REG_AEO_R1_ERR_STAT					0x2278
#define REG_AEHO_R1_ERR_STAT				0x2338
#define REG_AFO_R1_ERR_STAT					0x2458
#define REG_TSFSO_R1_ERR_STAT				0x24b8

#define REG_CTL_DBG_SET					0x0F00
#define REG_CTL_DBG_SET2				0x0F04
#define REG_CTL_DBG_SET3				0x0F08
#define REG_CTL_DBG_PORT				0x0F0C
#define REG_MOD_REQ_STATUS		0x0D80
#define REG_MOD_RDY_STATUS		0x0DC0

#define REG_DMA_DBG_SEL					0x0094
#define REG_DMA_DBG_PORT				0x0098
#define REG_YUV_DMA_DBG_SEL				0x0074
#define REG_YUV_DMA_DBG_PORT			0x0078

/*  related */
#define REG_CQ_EN							0x1000
#define REG_SCQ_START_PERIOD				0x1008

#define REG_CQ_THR0_CTL						0x1010
#define REG_CQ_THR0_BASEADDR				0x1014
#define REG_CQ_THR0_BASEADDR_MSB			0x1018
#define REG_CQ_THR0_DESC_SIZE				0x101C
#define REG_CQ_SUB_CQ_EN			        0x1038
#define REG_CQ_SUB_THR0_CTL					0x1044
#define REG_CQ_SUB_THR0_BASEADDR_1			0x1048
#define REG_CQ_SUB_THR0_BASEADDR_MSB_1		0x104c
#define REG_CQ_SUB_THR0_BASEADDR_2			0x1050
#define REG_CQ_SUB_THR0_BASEADDR_MSB_2		0x1054
#define REG_CQ_SUB_THR0_DESC_SIZE_1			0x1058
#define REG_CQ_SUB_THR0_DESC_SIZE_2			0x105c
#define REG_CAMCTL_CQ_START					0x01c8

#define CQ_DB_EN						BIT(4)
#define CQ_DB_LOAD_MODE					BIT(8)
#define CQ_RESET						BIT(16)
#define CTL_CQ_THR0_START				BIT(0)
#define CQ_THR0_MODE_IMMEDIATE			BIT(4)
#define CQ_THR0_MODE_CONTINUOUS			BIT(5)
#define CQ_THR0_DONE_SEL				BIT(8)
#define SCQ_SUBSAMPLE_EN				BIT(21)
#define SCQ_SUB_RESET					BIT(16)

#define CQ_THR0_EN						BIT(0)

/* camsys */
#define REG_CAMSYS_CG_SET				0x0004
#define REG_CAMSYS_CG_CLR				0x0008

/* camctl */
#define REG_CTL_SW_SUB_PERIOD_CTL		0x0150
#define REG_CTL_SW_SUB_CTL				0x0154
#define REG_CTL_SW_RST_CTL				0x0158
#define REG_CTL_SW_RST_ST				0x015c
#define REG_CTL_RAWI_TRIG				0x01c4
#define REG_CTL_DB_LOAD_CTL1			0x01d8
#define CAM_REG_CTL_MISC				0x0200
#define REG_CTL_DDREN_CTL				0x0228
#define REG_CTL_DDREN_ST				0x022c

/* TG */
#define REG_TG_SEN_MODE					0x1100
#define TG_SEN_MODE_CMOS_EN				BIT(0)

#define REG_TG_VF_CON					0x1104
#define TG_VFDATA_EN					BIT(0)
#define REG_TG_INTER_ST					0x113C
#define TG_CAM_CS_MASK					0x3f00
#define TG_IDLE_ST						BIT(8)
