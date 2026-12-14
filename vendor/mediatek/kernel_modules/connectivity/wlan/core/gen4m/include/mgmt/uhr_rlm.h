// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file   "uhr_rlm.h"
 *  \brief
 */

#ifndef _UHR_RLM_H
#define _UHR_RLM_H

#if (CFG_SUPPORT_802_11BN == 1)


/******************************************************************************
 *                         C O M P I L E R   F L A G S
 ******************************************************************************
 */

/******************************************************************************
 *                    E X T E R N A L   R E F E R E N C E S
 ******************************************************************************
 */

/******************************************************************************
 *                              C O N S T A N T S
 ******************************************************************************
 */

/******************************************************************************
 *                                 M A C R O S
 ******************************************************************************
 */

/******************************************************************************
 *                             D A T A   T Y P E S
 ******************************************************************************
 */

/******************************************************************************
 *                            P U B L I C   D A T A
 ******************************************************************************
 */

/******************************************************************************
 *                           P R I V A T E   D A T A
 ******************************************************************************
 */

/******************************************************************************
 *                  F U N C T I O N   D E C L A R A T I O N S
 ******************************************************************************
 */
uint32_t uhrRlmCalculateCapIELen(struct ADAPTER *prAdapter,
		uint8_t ucBssIndex, struct STA_RECORD *prStaRec);
uint32_t uhrRlmCalculateOpIELen(struct ADAPTER *prAdapter,
	uint8_t ucBssIndex, struct STA_RECORD *prStaRec);
void uhrRlmFillCapIE(struct ADAPTER *prAdapter,
	struct BSS_INFO *prBssInfo, struct MSDU_INFO *prMsduInfo);
void uhrRlmReqGenerateCapIE(
	struct ADAPTER *prAdapter,
	struct MSDU_INFO *prMsduInfo);
void uhrRlmRspGenerateOpIE(
	struct ADAPTER *prAdapter,
	struct MSDU_INFO *prMsduInfo);
void uhrRlmRspGenerateOpIEImpl(
	struct ADAPTER *prAdapter,
	struct MSDU_INFO *prMsduInfo);
void uhrRlmRecOperation(struct ADAPTER *prAdapter, struct STA_RECORD *prStaRec,
	struct BSS_INFO *prBssInfo, const uint8_t *pucIE);
void uhrRlmRecCapInfo(struct ADAPTER *prAdapter, struct STA_RECORD *prStaRec,
	const uint8_t *pucIE);

#endif /* CFG_SUPPORT_802_11BN */
#endif /* !_UHR_RLM_H */
