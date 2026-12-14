/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file  auth.h
 *    \brief This file contains the authentication REQ/RESP of
 *	   IEEE 802.11 family for MediaTek 802.11 Wireless LAN Adapters.
 */


#ifndef _AXIDMA_H
#define _AXIDMA_H

/*******************************************************************************
 *                         C O M P I L E R   F L A G S
 *******************************************************************************
 */

/*******************************************************************************
 *                    E X T E R N A L   R E F E R E N C E S
 *******************************************************************************
 */

/*******************************************************************************
 *                              C O N S T A N T S
 *******************************************************************************
 */

/*******************************************************************************
 *                         D A T A   T Y P E S
 *******************************************************************************
 */

#if (CFG_AXIDMA_MANAGEMENT == 1)
struct AXIDMA_SEND_INFO {
	uint32_t u4HostAddrOffset;
	uint32_t u4Size;
	uint32_t u4Bound;
};

struct AXIDMA_ALLOC_INFO {
	uint32_t u4AllocSize;
	void *AllocVa;
	uint32_t u4AllocPa;
	uint32_t u4AllocPaHigh;
};

struct AXIDMA_GET_INFO {
	uint32_t u4Size;
	void *AllocVaStart;
	uint32_t u4AllocPaStart;
	uint32_t u4AllocPaStartHigh;
	void *AllocVaEnd;
	uint32_t u4AllocPaEnd;
	uint32_t u4AllocPaEndHigh;
};

enum AXIDMA_INFO {
	AXIDMA_INFO_REMAP = 0,
	AXIDMA_INFO_FACT_CAL = 1,
	AXIDMA_INFO_SER = 2,
	AXIDMA_INFO_NUM
};

struct AXIDMA_INFO_SIZE {
	uint32_t u4FactCalSize;
	uint32_t u4SerSize;
};
#endif /* CFG_AXIDMA_MANAGEMENT */

/*******************************************************************************
 *                            P U B L I C   D A T A
 *******************************************************************************
 */

/*******************************************************************************
 *                           P R I V A T E   D A T A
 *******************************************************************************
 */

/*******************************************************************************
 *                                 M A C R O S
 *******************************************************************************
 */

/*******************************************************************************
 *                  F U N C T I O N   D E C L A R A T I O N S
 *******************************************************************************
 */

#if (CFG_AXIDMA_MANAGEMENT == 1)
uint32_t axidmaCalculateMemorySize(
	struct AXIDMA_INFO_SIZE *prSize,
	struct ADAPTER *prAdapter);

uint32_t axidmaAllocate(struct GL_HIF_INFO *prHifInfo,
		uint32_t u4AllocSize, u_int8_t bAtResetFlow);

void axidmaFree(
	struct GL_HIF_INFO *prHifInfo);

void axidmaSetSendInfo(struct AXIDMA_SEND_INFO arSendInfo[],
	uint32_t u4AllocPa,
	struct AXIDMA_INFO_SIZE *prSize);

void axidmaSetGetInfo(struct AXIDMA_INFO_SIZE *prSize);

struct AXIDMA_GET_INFO *axidmaGetInfo(
	enum AXIDMA_INFO axidmaInfo);
#endif /* CFG_AXIDMA_MANAGEMENT */

#endif /* _AXIDMA_H */
