/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*
 ** Id: @(#) uhr_rlm.c@@
 */

/*! \file   "uhr_rlm.c"
 *    \brief This file contains UHR Phy processing routines.
 *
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

#if (CFG_SUPPORT_802_11BN == 1)
#include "uhr_rlm.h"

uint32_t uhrRlmCalculateCapIELen(struct ADAPTER *prAdapter,
	uint8_t ucBssIndex, struct STA_RECORD *prStaRec)
{
	struct BSS_INFO *prBssInfo;
	uint8_t ucMaxBw;
	uint32_t u4OverallLen;

	if (!prAdapter) {
		DBGLOG(RLM, ERROR, "prAdapter is NULL\n");
		return 0;
	}

	u4OverallLen = OFFSET_OF(struct IE_UHR_CAP, aucVarInfo[0]);
	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIndex);
	if (!prBssInfo) {
		DBGLOG(RLM, ERROR, "prBssInfo is null\n");
		return 0;
	}

	ucMaxBw = cnmGetBssMaxBw(prAdapter, prBssInfo->ucBssIndex);

	return u4OverallLen;
}

uint32_t uhrRlmCalculateOpIELen(struct ADAPTER *prAdapter,
	uint8_t ucBssIndex, struct STA_RECORD *prStaRec)
{
	/* struct BSS_INFO *prBssInfo = (struct BSS_INFO *) NULL; */
	uint32_t u4OverallLen = 0;
	//uint32_t u4OverallLen = OFFSET_OF(struct IE_UHR_OP, aucVarInfo[0]);

	if (!prAdapter) {
		DBGLOG(RLM, ERROR, "prAdapter is NULL\n");
		return 0;
	}

	if (!prStaRec) {
		DBGLOG(RLM, ERROR, "prStaRec is NULL\n");
		return 0;
	}

	//u4OverallLen += sizeof(struct UHR_OP_INFO);

	return u4OverallLen;
}

void uhrRlmFillCapIE(struct ADAPTER *prAdapter,
	struct BSS_INFO *prBssInfo, struct MSDU_INFO *prMsduInfo)
{
	//struct WIFI_VAR *prWifiVar = &prAdapter->rWifiVar;
	struct IE_UHR_CAP *prUhrCap;
	uint32_t u4OverallLen = OFFSET_OF(struct IE_UHR_CAP, aucVarInfo[0]);

	if (!prAdapter) {
		DBGLOG(RLM, ERROR, "prAdapter is NULL\n");
		return;
	}

	if (!prBssInfo) {
		DBGLOG(RLM, ERROR, "prBssInfo is NULL\n");
		return;
	}

	if (!prMsduInfo) {
		DBGLOG(RLM, ERROR, "prMsduInfo is NULL\n");
		return;
	}

	prUhrCap = (struct IE_UHR_CAP *)
		(((uint8_t *)prMsduInfo->prPacket)+prMsduInfo->u2FrameLength);

	prUhrCap->ucId = ELEM_ID_RESERVED;
	prUhrCap->ucExtId = ELEM_EXT_ID_UHR_CAPS;

	/* MAC capabilities */
	UHR_RESET_MAC_CAP(prUhrCap->ucUhrMacCap);
	//SET_UHR_MAC_CAP_DPS_SUPPORT(prUhrCap->ucUhrMacCap);
	//SET_UHR_MAC_CAP_DPS_ASSIST(prUhrCap->ucUhrMacCap);
	//SET_UHR_MAC_CAP_ML_PWR_MANAGEMENT(prUhrCap->ucUhrMacCap);

	UHR_RESET_PHY_CAP(prUhrCap->ucUhrPhyCap);

	prUhrCap->ucLength = u4OverallLen - ELEM_HDR_LEN;
	prMsduInfo->u2FrameLength += IE_SIZE(prUhrCap);

	DBGLOG_MEM8(RLM, LOUD, prUhrCap, IE_SIZE(prUhrCap));

}

static void uhrRlmFillOpIE(
	struct ADAPTER *prAdapter,
	struct BSS_INFO *prBssInfo,
	struct MSDU_INFO *prMsduInfo)
{
	struct IE_UHR_OP *prUhrOp;
	/* struct IE_UHR_OP is packed,
	 * save to use sizeof instead of
	 * using OFFSET_OF with ZERO array at end
	 */
	//uint32_t u4OverallLen = sizeof(struct IE_UHR_OP);
	//struct UHR_OP_INFO *prUhrOpInfo;
	//struct UHR_SUPPORTED_MCS_BW20_FIELD *prEhtMcsSet;

	if (!prAdapter) {
		DBGLOG(RLM, ERROR, "prAdapter is NULL\n");
		return;
	}

	if (!prBssInfo) {
		DBGLOG(RLM, ERROR, "prBssInfo is NULL\n");
		return;
	}

	if (!prMsduInfo) {
		DBGLOG(RLM, ERROR, "prMsduInfo is NULL\n");
		return;
	}

	prUhrOp = (struct IE_UHR_OP *)
		(((uint8_t *)prMsduInfo->prPacket)+prMsduInfo->u2FrameLength);

	prUhrOp->ucId = ELEM_ID_RESERVED;
	prUhrOp->ucExtId = ELEM_EXT_ID_UHR_OP;

	/* MAC capabilities */
	UHR_RESET_OP(prUhrOp->u2UhrOpParams);

}

void uhrRlmReqGenerateCapIE(
	struct ADAPTER *prAdapter,
	struct MSDU_INFO *prMsduInfo)
{
	struct BSS_INFO *prBssInfo;
	struct STA_RECORD *prStaRec;

	if (!prAdapter) {
		DBGLOG(RLM, ERROR, "prAdapter is NULL\n");
		return;
	}

	if (!prMsduInfo) {
		DBGLOG(RLM, ERROR, "prMsduInfo is NULL\n");
		return;
	}

	if (prMsduInfo->ucBssIndex >= MAX_BSSID_NUM) {
		DBGLOG(RLM, ERROR, "ucBssIndex invalid\n");
		return;
	}

	prBssInfo = prAdapter->aprBssInfo[prMsduInfo->ucBssIndex];
	if (!prBssInfo) {
		DBGLOG(RLM, ERROR, "prBssInfo is NULL\n");
		return;
	}

	prStaRec = cnmGetStaRecByIndex(prAdapter, prMsduInfo->ucStaRecIndex);

	if ((prAdapter->rWifiVar.u4AvailablePhyTypeSet & PHY_TYPE_SET_802_11BN)
	    && (!prStaRec || (prStaRec->u4PhyTypeSet & PHY_TYPE_SET_802_11BN)))
		uhrRlmFillCapIE(prAdapter, prBssInfo, prMsduInfo);
}

void uhrRlmRecOperation(struct ADAPTER *prAdapter,
	struct STA_RECORD *prStaRec, struct BSS_INFO *prBssInfo,
	const uint8_t *pucIE)
{
	struct IE_UHR_OP *prUhrOp = (struct IE_UHR_OP *) pucIE;
	//struct UHR_OP_INFO *prUhrOpInfo;
	//uint8_t ucVhtOpBw = 0;

	if (!prAdapter) {
		DBGLOG(RLM, ERROR, "prAdapter is NULL\n");
		return;
	}

	if (!prBssInfo) {
		DBGLOG(RLM, ERROR, "prBssInfo is NULL\n");
		return;
	}

	if (!prStaRec) {
		DBGLOG(RLM, ERROR, "prStaRec is NULL\n");
		return;
	}

	if (!(prStaRec->u4DesiredPhyTypeSet & PHY_TYPE_BIT_UHR))
		return;

	/* if payload not contain any aucVarInfo,
	 * IE size = sizeof(struct IE_UHR_OP)
	 */
	if (IE_SIZE(prUhrOp) < (sizeof(struct IE_UHR_OP))) {
		DBGLOG(SCN, WARN,
			"UHR_OP IE_SIZE err(%d)!\n", IE_SIZE(prUhrOp));
		return;
	}

	prBssInfo->u2UhrOpParams = prUhrOp->u2UhrOpParams;
	prBssInfo->u4UhrBasicMcsNssSet = prUhrOp->u4UhrBasicMcsNssSet;

}

void uhrRlmRecCapInfo(struct ADAPTER *prAdapter, struct STA_RECORD *prStaRec,
	const uint8_t *pucIE)
{
	struct IE_UHR_CAP *prUhrCap = (struct IE_UHR_CAP *) pucIE;

	if (!(prStaRec->u4DesiredPhyTypeSet & PHY_TYPE_BIT_UHR))
		return;

	/* if payload not contain any aucVarInfo,
	 * IE size = sizeof(struct IE_UHR_CAP)
	 */
	if (IE_SIZE(prUhrCap) < (sizeof(struct IE_UHR_CAP))) {
		DBGLOG(SCN, WARN,
			"UHR_CAP IE_SIZE err(%d)!\n", IE_SIZE(prUhrCap));
		return;
	}

	memcpy(prStaRec->ucUhrMacCapInfo, prUhrCap->ucUhrMacCap,
		UHR_MAC_CAP_BYTE_NUM);
	memcpy(prStaRec->ucUhrPhyCapInfo, prUhrCap->ucUhrPhyCap,
		UHR_PHY_CAP_BYTE_NUM);
	//uhrRlmRecMcsMap(prAdapter, prStaRec, prUhrCap);
}

void uhrRlmRspGenerateOpIE(
	struct ADAPTER *prAdapter,
	struct MSDU_INFO *prMsduInfo)
{
	if (prMsduInfo->ucControlFlag & MSDU_CONTROL_FLAG_HIDE_INFO)
		return;

	uhrRlmRspGenerateOpIEImpl(prAdapter, prMsduInfo);
}

void uhrRlmRspGenerateOpIEImpl(
	struct ADAPTER *prAdapter,
	struct MSDU_INFO *prMsduInfo)
{
	struct BSS_INFO *prBssInfo;
	struct STA_RECORD *prStaRec;
	uint32_t u4PhyTypeSet;

	if (!prAdapter) {
		DBGLOG(RLM, ERROR, "prAdapter is NULL\n");
		return;
	}

	if (!prMsduInfo) {
		DBGLOG(RLM, ERROR, "prMsduInfo is NULL\n");
		return;
	}

	if (prMsduInfo->ucBssIndex >= MAX_BSSID_NUM) {
		DBGLOG(RLM, ERROR, "ucBssIndex invalid\n");
		return;
	}

	prBssInfo = prAdapter->aprBssInfo[prMsduInfo->ucBssIndex];
	if (!prBssInfo) {
		DBGLOG(RLM, ERROR, "prBssInfo is NULL\n");
		return;
	}

	if (!IS_BSS_ACTIVE(prBssInfo))
		return;

	prStaRec = cnmGetStaRecByIndex(prAdapter, prMsduInfo->ucStaRecIndex);

	/* Decide PHY type set source */
	if (prStaRec) {
		/* Get PHY type set from target STA */
		u4PhyTypeSet = prStaRec->u4PhyTypeSet;
	} else {
		/* Get PHY type set from current BSS */
		u4PhyTypeSet = prBssInfo->u4PhyTypeSet;
	}

	if (RLM_NET_IS_11BN(prBssInfo) &&
	    (u4PhyTypeSet & PHY_TYPE_SET_802_11BN))
		uhrRlmFillOpIE(prAdapter, prBssInfo, prMsduInfo);

}

#endif /* CFG_SUPPORT_802_11BN */
