// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file   "auth.c"
 *    \brief  This file includes the authentication-related functions.
 *
 *   This file includes the authentication-related functions.
 */

/*******************************************************************************
 *                         C O M P I L E R   F L A G S
 *******************************************************************************
 */

/*******************************************************************************
 *                    E X T E R N A L   R E F E R E N C E S
 *******************************************************************************
 */
#include "precomp.h"

/*******************************************************************************
 *                              C O N S T A N T S
 *******************************************************************************
 */

/*******************************************************************************
 *                             D A T A   T Y P E S
 *******************************************************************************
 */

/*******************************************************************************
 *                            P U B L I C   D A T A
 *******************************************************************************
 */

#if (CFG_AXIDMA_MANAGEMENT == 1)
struct AXIDMA_ALLOC_INFO g_AllocInfo = {0};
struct AXIDMA_GET_INFO
	g_arGetInfo[UNI_CMD_SEND_AXIDMA_INFO_MAXNUM] = {0};
#endif /* CFG_AXIDMA_MANAGEMENT */

/*******************************************************************************
 *                           P R I V A T E   D A T A
 *******************************************************************************
 */

/*******************************************************************************
 *                                 M A C R O S
 *******************************************************************************
 */

/*******************************************************************************
 *                   F U N C T I O N   D E C L A R A T I O N S
 *******************************************************************************
 */

/*******************************************************************************
 *                              F U N C T I O N S
 *******************************************************************************
 */

#if (CFG_AXIDMA_MANAGEMENT == 1)
uint32_t axidmaCalculateMemorySize(
	struct AXIDMA_INFO_SIZE *prSize,
	struct ADAPTER *prAdapter)
{
	uint32_t u4TotalSize = 0;
	uint32_t u4FactCalSize = 0;
	uint32_t u4SerSize = 0;

#if (CFG_SUPPORT_FACT_CAL_AXIDMA_MAPPING_TBL == 1)
	u4FactCalSize =
		sizeof(struct FACT_CAL_COMMON_LOOKUP_TABLE) +
		sizeof(struct FACT_CAL_GROUP_LOOKUP_TABLE) +
		sizeof(struct FACT_CAL_CHANNEL_LOOKUP_TABLE) +
		sizeof(struct FACT_CAL_MAPPING_TABLE);
#endif /* CFG_SUPPORT_FACT_CAL_AXIDMA_MAPPING_TBL */

	if (prAdapter->rWifiVar.eEnableSerL1 == FEATURE_OPT_SER_ENABLE)
		u4SerSize = 2 * sizeof(uint32_t);

	prSize->u4FactCalSize = u4FactCalSize;
	prSize->u4SerSize = u4SerSize;

	u4TotalSize = u4FactCalSize + u4SerSize;

	return u4TotalSize;
}

uint32_t axidmaAllocate(struct GL_HIF_INFO *prHifInfo,
		uint32_t u4AllocSize, u_int8_t bAtResetFlow)
{
	if (!bAtResetFlow) {
		dma_addr_t rAddr = 0;
		phys_addr_t AllocPa = 0;
		void *AllocVa = 0;

		/* allocate a block of continuous memory space */
		AllocVa = KAL_DMA_ALLOC_COHERENT(
			prHifInfo->prDmaDev, u4AllocSize, &rAddr);
		AllocPa = (phys_addr_t)rAddr;

		if (AllocVa)
			memset(AllocVa, 0x0, u4AllocSize);
		else {
			DBGLOG(HAL, ERROR,
				"[AXIDMA] Virtual Addr is NULL!\n");
			return 0;
		}

		g_AllocInfo.u4AllocSize = u4AllocSize;
		g_AllocInfo.AllocVa = AllocVa;
		g_AllocInfo.u4AllocPa = (uint32_t)(AllocPa & 0xFFFFFFFF);
		g_AllocInfo.u4AllocPaHigh =
			(uint32_t)((AllocPa >> 32) & 0xFFFFFFFF);
	}

	return (g_AllocInfo.u4AllocPa);
}

void axidmaFree(
	struct GL_HIF_INFO *prHifInfo)
{
	dma_addr_t rAddr;

	/* Combine high and low parts to get full 64-bit PA */
	rAddr = ((dma_addr_t)g_AllocInfo.u4AllocPaHigh << 32) |
		g_AllocInfo.u4AllocPa;

	KAL_DMA_FREE_COHERENT(
		prHifInfo->prDmaDev,
		g_AllocInfo.u4AllocSize,
		g_AllocInfo.AllocVa,
		rAddr);
}

void axidmaSetSendInfo(struct AXIDMA_SEND_INFO arSendInfo[],
	uint32_t u4AllocPa,
	struct AXIDMA_INFO_SIZE *prSize)
{
	uint32_t u4AllocPaOffset = (u4AllocPa & 0xFFFF);
	/* use this local variable ucFactCalTag
	 * to meet coding style rules
	 */
	uint8_t ucFactCalTag = UNI_CMD_SEND_AXIDMA_INFO_TAG_FACT_CAL;
	uint32_t u4RemapBase;

	/* Calculate Remap Base = PA[47:16] =
	 *	(PA_HIGH << 16) | (PA_LOW >> 16)
	 */
	u4RemapBase = (g_AllocInfo.u4AllocPaHigh << 16) |
		      (g_AllocInfo.u4AllocPa >> 16);

	/* TAG_REMAP: Send calculated remap base (already PA[47:16]) */
	arSendInfo[UNI_CMD_SNED_AXIDMA_INFO_TAG_REMAP].u4HostAddrOffset
		= u4RemapBase;

	DBGLOG(HAL, ERROR,
		"[AXIDMA] RemapBase=0x%08x (from PA 0x%08x_%08x)\n",
		u4RemapBase,
		g_AllocInfo.u4AllocPaHigh,
		g_AllocInfo.u4AllocPa);

	if (prSize->u4FactCalSize) {
		arSendInfo[ucFactCalTag].u4HostAddrOffset
			= u4AllocPaOffset;
		arSendInfo[ucFactCalTag].u4Size
			= prSize->u4FactCalSize;
		arSendInfo[ucFactCalTag].u4Bound
			= u4AllocPaOffset + prSize->u4FactCalSize - 1;
	}

	if (prSize->u4SerSize) {
		arSendInfo[UNI_CMD_SEND_AXIDMA_INFO_TAG_SER].u4HostAddrOffset
			= u4AllocPaOffset + prSize->u4FactCalSize;
		arSendInfo[UNI_CMD_SEND_AXIDMA_INFO_TAG_SER].u4Size
			= prSize->u4SerSize;
		arSendInfo[UNI_CMD_SEND_AXIDMA_INFO_TAG_SER].u4Bound
			= u4AllocPaOffset + prSize->u4FactCalSize +
			prSize->u4SerSize - 1;
	}
}

void axidmaSetGetInfo(struct AXIDMA_INFO_SIZE *prSize)
{
	uint64_t u8BaseAddr;
	uint64_t u8FactCalStart, u8FactCalEnd;
	uint64_t u8SerStart, u8SerEnd;

	/* Combine high and low parts to get full 64-bit base address */
	u8BaseAddr = ((uint64_t)g_AllocInfo.u4AllocPaHigh << 32) |
		     g_AllocInfo.u4AllocPa;

	/* FactCal block - use 64-bit calculation to avoid overflow */
	u8FactCalStart = u8BaseAddr;
	u8FactCalEnd = u8BaseAddr + prSize->u4FactCalSize - 1;

	g_arGetInfo[UNI_CMD_SEND_AXIDMA_INFO_TAG_FACT_CAL].u4Size
		= prSize->u4FactCalSize;
	g_arGetInfo[UNI_CMD_SEND_AXIDMA_INFO_TAG_FACT_CAL].u4AllocPaStart
		= (uint32_t)(u8FactCalStart & 0xFFFFFFFF);
	g_arGetInfo[UNI_CMD_SEND_AXIDMA_INFO_TAG_FACT_CAL].u4AllocPaStartHigh
		= (uint32_t)((u8FactCalStart >> 32) & 0xFFFFFFFF);
	g_arGetInfo[UNI_CMD_SEND_AXIDMA_INFO_TAG_FACT_CAL].u4AllocPaEnd
		= (uint32_t)(u8FactCalEnd & 0xFFFFFFFF);
	g_arGetInfo[UNI_CMD_SEND_AXIDMA_INFO_TAG_FACT_CAL].u4AllocPaEndHigh
		= (uint32_t)((u8FactCalEnd >> 32) & 0xFFFFFFFF);
	g_arGetInfo[UNI_CMD_SEND_AXIDMA_INFO_TAG_FACT_CAL].AllocVaStart
		= g_AllocInfo.AllocVa;
	g_arGetInfo[UNI_CMD_SEND_AXIDMA_INFO_TAG_FACT_CAL].AllocVaEnd
		= g_AllocInfo.AllocVa + prSize->u4FactCalSize - 1;

	/* SER block - use 64-bit calculation to avoid overflow */
	u8SerStart = u8BaseAddr + prSize->u4FactCalSize;
	u8SerEnd = u8BaseAddr + prSize->u4FactCalSize + prSize->u4SerSize - 1;

	g_arGetInfo[UNI_CMD_SEND_AXIDMA_INFO_TAG_SER].u4Size
		= prSize->u4SerSize;
	g_arGetInfo[UNI_CMD_SEND_AXIDMA_INFO_TAG_SER].u4AllocPaStart
		= (uint32_t)(u8SerStart & 0xFFFFFFFF);
	g_arGetInfo[UNI_CMD_SEND_AXIDMA_INFO_TAG_SER].u4AllocPaStartHigh
		= (uint32_t)((u8SerStart >> 32) & 0xFFFFFFFF);
	g_arGetInfo[UNI_CMD_SEND_AXIDMA_INFO_TAG_SER].u4AllocPaEnd
		= (uint32_t)(u8SerEnd & 0xFFFFFFFF);
	g_arGetInfo[UNI_CMD_SEND_AXIDMA_INFO_TAG_SER].u4AllocPaEndHigh
		= (uint32_t)((u8SerEnd >> 32) & 0xFFFFFFFF);
	g_arGetInfo[UNI_CMD_SEND_AXIDMA_INFO_TAG_SER].AllocVaStart
		= g_AllocInfo.AllocVa + prSize->u4FactCalSize;
	g_arGetInfo[UNI_CMD_SEND_AXIDMA_INFO_TAG_SER].AllocVaEnd
		= g_AllocInfo.AllocVa + prSize->u4FactCalSize +
		prSize->u4SerSize - 1;
}

struct AXIDMA_GET_INFO *axidmaGetInfo(
	enum AXIDMA_INFO axidmaInfo)
{
	if (axidmaInfo >= AXIDMA_INFO_NUM) {
		DBGLOG(HAL, ERROR,
			"[AXIDMA] arr index out of bound: %d >= %d\n",
			axidmaInfo, AXIDMA_INFO_NUM);
		return NULL;
	}

	return &g_arGetInfo[axidmaInfo];
}
#endif /* CFG_AXIDMA_MANAGEMENT */
