/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2018 MediaTek Inc.
 *
 * Author: Frederic Chen <frederic.chen@mediatek.com>
 *
 */

#ifndef _MTK_DIP_DIP_H_
#define _MTK_DIP_DIP_H_

// Standard C header file

// kernel header file

// mtk imgsys local header file
#include "./../mtk_imgsys-dev.h"


// Local header file
#include "./../mtk_imgsys-engine-isp66.h"
#include "./../mtk_imgsys-debug.h"

#include <mtk_imgsys-cmdq.h>


/********************************************************************
 * Global Define
 ********************************************************************/
/* DIP */
#define DIP_TOP_ADDR	0x34120000
#define DIP_TOP_ADDR_P	0x15120000//YWTBD
#define IMGSYS_DIP_BASE		(0x34100000)//YWTBDX
#define IMGSYS_DIP_BASE_P	(0x15100000)//YWTBD

#define DIPNR2_CINE_SEL		0x0070//bit16
//
#define DIP_DBG_SEL		0x210
#define DIP_DBG_OUT		0x214
#define DIP_DMATOP_DBG_SEL	0x1028
#define DIP_DMATOP_DBG_PORT	0x102C
#define DIP_DMANR2_DBG_SEL	0x1030
#define DIP_DMANR2_DBG_PORT	0x1034

#define DIP_NR3D_DBG_SEL	0x101C
#define DIP_NR3D_DBG_CNT	0x1020
#define DIP_NR3D_DBG_ST		0x1024
#define DIP_NR3D_DBG_POINTS	52

#define DIP_YUFD_DBG_SEL	0x41B0
#define DIP_YUFD_DBG_OUT	0x41B4
#define DIP_URZ6T4T1_DBG_SEL	0x5030
#define DIP_URZ6T4T1_DBG_OUT	0x5034
#define DIP_EE2_DBG_SEL	0x5168
#define DIP_EE2_DBG_OUT	0x516C
#define DIP_ANS2_DBG_SEL	0x5248
#define DIP_ANS2_DBG_OUT	0x524C
#define DIP_YUFE2_DBG_SEL	0x5428
#define DIP_YUFE2_DBG_OUT	0x542C
#define DIP_YUFE3_DBG_SEL	0x67A8
#define DIP_YUFE3_DBG_OUT	0x67AC
#define DIP2_EECNR_DBG_SEL	0x226C
#define DIP2_EECNR_DBG_OUT	0x2270
#define DIP2_ANS_DBG_SEL	0x30C8
#define DIP2_ANS_DBG_OUT	0x30CC
#define DIP2_CSMC_DBG_SEL	0x3534
#define DIP2_CSMC_DBG_OUT	0x3538
#define DIP1_SNRS_DBG_SEL	0x3A14
#define DIP1_SNRS_DBG_OUT	0x3A18
#define DIP2_DWG_DBG_SEL	0x45F4
#define DIP2_DWG_DBG_OUT	0x45F8
#define DIP2_RAC_DBG_SEL	0x4678
#define DIP2_RAC_DBG_OUT	0x467C
#define DIP2_CSMCS2_DBG_SEL	0x49A0
#define DIP2_CSMCS2_DBG_OUT	0x49A4
#define DIP3_TNC_DBG_SEL	0x2A34
#define DIP3_TNC_DBG_OUT	0x2A38
#define DIP4_CSMCS1_DBG_SEL	0x5660
#define DIP4_CSMCS1_DBG_OUT	0x5664
#define DIP4_YUFE1_DBG_SEL	0x58E8
#define DIP4_YUFE1_DBG_OUT	0x58EC
#define DIP4_VDCE_DBG_SEL	0x5F48
#define DIP4_VDCE_DBG_OUT	0x5F4C
#define DIP5_SNR_DBG_SEL	0x178C
#define DIP5_SNR_DBG_OUT	0x1790
#define DIP7_BOK_DBG_SEL	0x17C8
#define DIP7_BOK_DBG_OUT	0x17CC

/* DIP NR3D */
#define DIP_NR3D_ADDR		0x34130000
#define DIP_NR3D_ADDR_P		0x15130000

/* DIP NR1 */
#define DIP_NR1_ADDR		0x34140000
#define DIP_NR1_ADDR_P		0x15140000

/* DIP TNC */
#define DIP_TNC_ADDR		0x34150000
#define DIP_TNC_ADDR_P		0x15150000

/* DIP NR2 */
#define DIP_NR2_ADDR		0x34160000
#define DIP_NR2_ADDR_P		0x15160000

/* DIP SNR */
#define DIP_SNR_ADDR		0x34170000
#define DIP_SNR_ADDR_P		0x15170000

/* DIP CINE */
#define DIP_CINE_ADDR		0x34180000
#define DIP_CINE_ADDR_P		0x15180000

/* DIP BOK */
#define DIP_BOK_ADDR		0x34190000
#define DIP_BOK_ADDR_P		0x15190000

#define DIP_DMA_NAME_MAX_SIZE	20

#define DIP_IMGI_STATE_CHECKSUM		(0x00100) //YWTBD
#define DIP_IMGI_LINE_PIX_CNT_TMP	(0x00200)
#define DIP_IMGI_LINE_PIX_CNT		(0x00300)
#define DIP_IMGI_IMPORTANT_STATUS	(0x00400)
#define DIP_IMGI_SMI_DEBUG_DATA_CASE0	(0x00500)
#define DIP_IMGI_TILEX_BYTE_CNT		(0x00600)
#define DIP_IMGI_TILEY_CNT			(0x00700)
#define DIP_IMGI_BURST_LINE_CNT		(0x00800)
#define DIP_IMGI_XFER_Y_CNT			(0x00900)
#define DIP_IMGI_UFO_STATE_CHECKSUM		(0x00A00)
#define DIP_IMGI_UFO_LINE_PIX_CNT_TMP	(0x00B00)
#define DIP_IMGI_UFO_LINE_PIX_CNT		(0x00C00)
#define DIP_IMGI_FIFO_DEBUG_DATA_CASE1		(0x10600)
#define DIP_IMGI_FIFO_DEBUG_DATA_CASE3		(0x30600)
#define DIP_YUVO_T1_FIFO_DEBUG_DATA_CASE1	(0x10700)
#define DIP_YUVO_T1_FIFO_DEBUG_DATA_CASE3	(0x30700)

#define DIP_CQ_DESC_NUM		380 // align with userspace
#define DIP_REG_SIZE		(0x31000) // align with userspace
#define DIP_TDR_BUF_MAXSZ 163840 // align with userspace //YWTBD
#define DIP_CQ_DESC_SIZE		(0x11DC) //align with userspace
#define DIP_CINE_SEL_VA_OFST		(DIP_CQ_DESC_SIZE + 0x1C070)
#define DIP_CINE_SEL_SHIFT		(16)
/********************************************************************
 * Enum Define
 ********************************************************************/
enum DIPDmaDebugType {
	DIP_ORI_RDMA_DEBUG,
	DIP_ORI_RDMA_UFO_DEBUG,
	DIP_ORI_WDMA_DEBUG,
	DIP_ULC_RDMA_DEBUG,
	DIP_ULC_WDMA_DEBUG,
};

/********************************************************************
 * Structure Define
 ********************************************************************/
struct DIPRegDumpInfo {
	unsigned int oft;
	unsigned int end;
};

struct DIPDmaDebugInfo {
	char DMAName[DIP_DMA_NAME_MAX_SIZE];
	enum DIPDmaDebugType DMADebugType;
	unsigned int DMAIdx;
};

//+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
// Public Functions
//+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
void imgsys_dip_set_initial_value(struct mtk_imgsys_dev *imgsys_dev);
void imgsys_dip_set_hw_initial_value(struct mtk_imgsys_dev *imgsys_dev);
void imgsys_dip_cmdq_set_hw_initial_value(struct mtk_imgsys_dev *imgsys_dev,
		void *pkt, int hw_idx);
void imgsys_dip_debug_dump(struct mtk_imgsys_dev *imgsys_dev,
							unsigned int engine);

void imgsys_dip_uninit(struct mtk_imgsys_dev *imgsys_dev);
void imgsys_dip_updatecq(struct mtk_imgsys_dev *imgsys_dev,
			 struct img_swfrm_info *user_info,
			 struct private_data *priv_data,
			 int req_fd,
			 u64 tuning_iova,
			 unsigned int mode);
int imgsys_dip_tfault_callback(int port,
			dma_addr_t mva, void *data);
bool imgsys_dip_done_chk(struct mtk_imgsys_dev *imgsys_dev, uint32_t engine);
int imgsys_dip_check_power_domain(struct mtk_imgsys_dev *imgsys_dev,
				  struct img_swfrm_info *user_info,
				  struct private_data *priv_data,
				  unsigned int mode);
#endif /* _MTK_DIP_DIP_H_ */
