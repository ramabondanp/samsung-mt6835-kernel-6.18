// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file   "roaming_fsm.c"
 *    \brief  This file defines the FSM for Roaming MODULE.
 *
 *    This file defines the FSM for Roaming MODULE.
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

#if CFG_SUPPORT_ROAMING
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

/*******************************************************************************
 *                           P R I V A T E   D A T A
 *******************************************************************************
 */
static const char * const apucDebugRoamingState[ROAMING_STATE_NUM] = {
	"IDLE",
	"DECISION",
	"DISCOVERY",
	"ROAM",
	"SEND_LR_REQUEST",
	"WAIT_LR_RESPONSE",
};

static const char * const apucEvent[ROAMING_EVENT_NUM + 1] = {
	"START",
	"DISCOVERY",
	"ROAM",
	"FAIL",
	"ABORT",
	"THRESHOLD_UPDATE",
	"NUM",
};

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

#if (CFG_SUPPORT_LINK_RECONFIG_OP == 1)
uint32_t roamingFsmCheckTxLRActionFrame(struct ADAPTER *prAdapter,
			struct MSDU_INFO *prMsduInfo)
{
	struct ACTION_LR_REQ_ACTION_FRAME *prTxFrame;
	struct STA_RECORD *prStaRec;
	uint16_t u2TxFrameCtrl;

	prTxFrame = (struct ACTION_LR_REQ_ACTION_FRAME *)(prMsduInfo->prPacket);
	prStaRec = cnmGetStaRecByIndex(prAdapter, prMsduInfo->ucStaRecIndex);

	if (!prStaRec)
		return WLAN_STATUS_INVALID_PACKET;

	u2TxFrameCtrl = prTxFrame->u2FrameCtrl;
	u2TxFrameCtrl &= MASK_FRAME_TYPE;
	if (u2TxFrameCtrl != MAC_FRAME_ACTION ||
	    prTxFrame->ucCategory != CATEGORY_PROTECTED_EHT_ACTION ||
	    prTxFrame->ucAction != ACTION_LR_REQUEST) {
		DBGLOG(ROAMING, INFO,
			"LR: Check fail ctrl=0x%x category=%d action=%d\n",
			u2TxFrameCtrl, prTxFrame->ucCategory,
			prTxFrame->ucAction);
		return WLAN_STATUS_FAILURE;
	}

	return WLAN_STATUS_SUCCESS;
}

static uint32_t roamingLRActionTxDone(struct ADAPTER *prAdapter,
				     struct MSDU_INFO *prMsduInfo,
				     enum ENUM_TX_RESULT_CODE rTxDoneStatus)
{
	struct ROAMING_INFO *prRoam;
	uint8_t ucBssIndex;
	enum ENUM_ROAMING_STATE eNextState;

	DBGLOG(ROAMING, INFO, "LR: action Tx Done Status %d\n", rTxDoneStatus);
	ucBssIndex = prMsduInfo->ucBssIndex;
	prRoam = aisGetRoamingInfo(prAdapter, ucBssIndex);
	eNextState = prRoam->eCurrentState;

	switch (prRoam->eCurrentState) {
	case ROAMING_STATE_SEND_LR_REQUEST:
		if (roamingFsmCheckTxLRActionFrame(prAdapter, prMsduInfo) !=
					 WLAN_STATUS_SUCCESS)
			break;

		if (rTxDoneStatus == TX_RESULT_SUCCESS) {
			eNextState = ROAMING_STATE_WAIT_LR_RESPONSE;
			cnmTimerStopTimer(prAdapter,
				&prRoam->rTxReqDoneRxRespTimer);
			cnmTimerStartTimer(prAdapter,
			    &prRoam->rTxReqDoneRxRespTimer,
			    TU_TO_MSEC(
			    TX_ACTION_RESPONSE_TIMEOUT_TU));
		}

		/* if TX was successful, change to next state.
		 * if TX was failed, do retry if possible.
		 */
		roamingFsmSteps(prAdapter, eNextState, ucBssIndex);
		break;
	default:
		break;
	}

	return WLAN_STATUS_SUCCESS;
}

uint32_t roamingFsmSendLRActionFrame(struct ADAPTER *prAdapter,
	struct STA_RECORD *prStaRec)
{
	struct MLRC_INFO *prMlrc;
	struct MSDU_INFO *prMsduInfo;
	struct BSS_INFO *prBssInfo;
	struct ACTION_LR_REQ_ACTION_FRAME *prTxFrame;

	if (!prStaRec) {
		DBGLOG(ROAMING, INFO, "LR: No station record found\n");
		return WLAN_STATUS_NOT_ACCEPTED;
	}

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, prStaRec->ucBssIndex);
	if (!prBssInfo) {
		DBGLOG(ROAMING, INFO,
			"LR: invalid BSS_INFO %d\n", prStaRec->ucBssIndex);
		return WLAN_STATUS_NOT_ACCEPTED;
	}

	prMlrc = aisGetMlrcInfo(prAdapter, prStaRec->ucBssIndex);

	/* 1 Allocate MSDU Info, reserved for ML IE */
	prMsduInfo = (struct MSDU_INFO *)cnmMgtPktAlloc(prAdapter,
		MAC_TX_RESERVED_FIELD + 1500);
	if (!prMsduInfo)
		return WLAN_STATUS_RESOURCES;

	prTxFrame = (struct ACTION_LR_REQ_ACTION_FRAME *)
		((uintptr_t)(prMsduInfo->prPacket) + MAC_TX_RESERVED_FIELD);

	/* 2 Compose The Mac Header. */
	prTxFrame->u2FrameCtrl = MAC_FRAME_ACTION;

	COPY_MAC_ADDR(prTxFrame->aucDestAddr, prStaRec->aucMacAddr);
	COPY_MAC_ADDR(prTxFrame->aucSrcAddr, prBssInfo->aucOwnMacAddr);
	COPY_MAC_ADDR(prTxFrame->aucBSSID, prBssInfo->aucBSSID);

	prTxFrame->ucCategory = CATEGORY_PROTECTED_EHT_ACTION;
	prTxFrame->ucAction = ACTION_LR_REQUEST;
	prTxFrame->ucDialogToken = ++prMlrc->ucDialogToken;

	nicTxSetPktLifeTime(prAdapter, prMsduInfo, 100);
	nicTxSetPktRetryLimit(prMsduInfo, TX_DESC_TX_COUNT_NO_LIMIT);
	nicTxSetForceRts(prMsduInfo, TRUE);

	/* 4 Update information of MSDU_INFO_T */
	TX_SET_MMPDU(prAdapter, prMsduInfo, prStaRec->ucBssIndex,
		     prStaRec->ucIndex, WLAN_MAC_MGMT_HEADER_LEN,
		     sizeof(struct ACTION_LR_REQ_ACTION_FRAME),
		     roamingLRActionTxDone, MSDU_RATE_MODE_AUTO);

	mldGenerateReconfigMlIE(prAdapter, prStaRec, prMsduInfo,
			assocComposeReAssocReqFrame);

	DBGLOG(ROAMING, INFO,
		"LR: send LR request dialogToken=%d\n",
		prTxFrame->ucDialogToken);
	DBGDUMP_MEM8(ROAMING, INFO, "LR request\n",
		prMsduInfo->prPacket, prMsduInfo->u2FrameLength);

	/* use HW MAT so don't set force_tx/force_link */

	/* 5 Enqueue the frame to send this action frame. */
	nicTxEnqueueMsdu(prAdapter, prMsduInfo);

	return WLAN_STATUS_SUCCESS;
}

uint32_t roamingFsmCheckRxLRActionFrameStatus(struct ADAPTER *prAdapter,
			   struct SW_RFB *prSwRfb)
{
	struct MLRC_INFO *prMlrc;
	struct ACTION_LR_RESP_ACTION_FRAME *prRxFrame;
	uint8_t ucBssIndex = secGetBssIdxByRfb(prAdapter, prSwRfb);


	prMlrc = aisGetMlrcInfo(prAdapter, ucBssIndex);
	prRxFrame = (struct ACTION_LR_RESP_ACTION_FRAME *)prSwRfb->pvHeader;

	if (prSwRfb->u2PacketLen < sizeof(struct ACTION_LR_RESP_ACTION_FRAME) +
		prRxFrame->ucCount * sizeof(struct RECONFIG_STATUS) ||
	    prRxFrame->ucCategory != CATEGORY_PROTECTED_EHT_ACTION ||
	    prRxFrame->ucAction != ACTION_LR_RESPONSE ||
	    prRxFrame->ucDialogToken != prMlrc->ucDialogToken) {
		DBGLOG(ROAMING, WARN,
		       "LR: Discard frame(cat=%d, action=%d)\n",
		       prRxFrame->ucCategory, prRxFrame->ucAction);
		return WLAN_STATUS_NOT_ACCEPTED;
	}

	return WLAN_STATUS_SUCCESS;
}

uint32_t roamingFsmProcessRxLRResponse(struct ADAPTER *prAdapter,
				       struct SW_RFB *prSwRfb)
{
	struct AIS_FSM_INFO *prAisFsmInfo;
	struct MLRC_INFO *prMlrc;
	struct LR_RESP_INFO *prInfo = NULL;
	uint8_t ucBssIndex = secGetBssIdxByRfb(prAdapter, prSwRfb);
	uint8_t i;
	uint32_t u4Status = WLAN_STATUS_NOT_ACCEPTED;

	ucBssIndex =  secGetBssIdxByRfb(prAdapter, prSwRfb);
	prAisFsmInfo = aisGetAisFsmInfo(prAdapter, ucBssIndex);
	prMlrc = aisGetMlrcInfo(prAdapter, ucBssIndex);
	prInfo = kalMemAlloc(sizeof(struct LR_RESP_INFO), VIR_MEM_TYPE);
	if (!prInfo)
		goto done;

	u4Status = mldParseLRRespActionFrame(prAdapter,
		prSwRfb, prInfo, ucBssIndex);

	for (i = 0; i < MLD_LINK_MAX; i++) {
		struct BSS_INFO *prBssInfo =
			aisGetLinkBssInfo(prAisFsmInfo, i);
		struct STA_RECORD *prStaRec =
			aisGetLinkStaRec(prAisFsmInfo, i);

		if (!prBssInfo ||
		    !(prInfo->u2ValidReconfigStatus &
			BIT(prBssInfo->ucLinkId)) ||
		    prInfo->u2Status[prBssInfo->ucLinkId] ==
		    STATUS_CODE_SUCCESSFUL)
			continue;

		DBGLOG(AIS, INFO,
			"LR: #%d ACTION=%s LinkID=%d rejected status=%d\n",
			i, apucMlrcActionStr[prMlrc->aeMlrcAction[i]],
			prBssInfo->ucLinkId,
			prInfo->u2Status[prBssInfo->ucLinkId]);

		if (prMlrc->aeMlrcAction[i] ==
			MLRC_ACTION_ADD_DEPAUSE) {
			prStaRec->fgApRemoval = TRUE;
			prMlrc->aeMlrcAction[i] = MLRC_ACTION_NONE;
		} else if (prMlrc->aeMlrcAction[i] ==
			MLRC_ACTION_DELETE_PAUSE) {
			prStaRec->fgApRemoval = FALSE;
			prMlrc->aeMlrcAction[i] = MLRC_ACTION_NONE;
		}
	}

done:
	if (u4Status == WLAN_STATUS_SUCCESS) {
		prMlrc->prLRResponseSwRfb = prSwRfb;
		aisSetMlrcState(prAdapter, MLRC_STATE_RECONFIG, ucBssIndex);
	} else {
		nicRxReturnRFB(prAdapter, prSwRfb);
		aisSetMlrcState(prAdapter, MLRC_STATE_NEGO_FAIL, ucBssIndex);
	}

	if (prInfo)
		kalMemFree(prInfo, VIR_MEM_TYPE, sizeof(struct LR_RESP_INFO));

	return WLAN_STATUS_SUCCESS;
}

void roamingFsmRunEventRxLRAction(struct ADAPTER *prAdapter,
			  struct SW_RFB *prSwRfb)
{
	struct ROAMING_INFO *prRoamingFsmInfo;
	struct ACTION_LR_RESP_ACTION_FRAME *prRxFrame;
	uint8_t ucBssIndex;

	ASSERT(prAdapter);
	ASSERT(prSwRfb);

	prRxFrame = (struct ACTION_LR_RESP_ACTION_FRAME *)prSwRfb->pvHeader;
	ucBssIndex =  secGetBssIdxByRfb(prAdapter, prSwRfb);
	prRoamingFsmInfo = aisGetRoamingInfo(prAdapter, ucBssIndex);

	DBGLOG(ROAMING, INFO, "LR: receive LR response dialogToken=%d\n",
		prRxFrame->ucDialogToken);

	switch (prRoamingFsmInfo->eCurrentState) {
	case ROAMING_STATE_SEND_LR_REQUEST:
	case ROAMING_STATE_WAIT_LR_RESPONSE:
		/* Check if the incoming frame is what we are waiting for */
		if (roamingFsmCheckRxLRActionFrameStatus(prAdapter, prSwRfb) !=
			WLAN_STATUS_SUCCESS)
			break;

		roamingFsmProcessRxLRResponse(prAdapter, prSwRfb);

		cnmTimerStopTimer(prAdapter,
				&prRoamingFsmInfo->rTxReqDoneRxRespTimer);

		/* Reset Send Auth/(Re)Assoc Frame Count */
		prRoamingFsmInfo->ucTxActionRetryCount = 0;

		roamingFsmSteps(prAdapter,
			ROAMING_STATE_HANDLE_NEW_CANDIDATE,
			ucBssIndex);
		break;
	default:
		nicRxReturnRFB(prAdapter, prSwRfb);
		break;
	}
}

#endif /* CFG_SUPPORT_LINK_RECONFIG_OP */

/*----------------------------------------------------------------------------*/
/*!
 * @brief Initialize the value in ROAMING_FSM_INFO_T for ROAMING FSM operation
 *
 * @param [IN P_ADAPTER_T] prAdapter
 *
 * @return (none)
 */
/*----------------------------------------------------------------------------*/
void roamingFsmInit(struct ADAPTER *prAdapter, uint8_t ucBssIndex)
{
	struct ROAMING_INFO *prRoamingFsmInfo;
	uint8_t i;
	struct ROAMING_REPORT_INFO *prReportInfo;
	const uint8_t aucZeroMacAddr[] = NULL_MAC_ADDR;

	DBGLOG(ROAMING, LOUD,
	       "[%d]->Init: Current Time = %u\n",
	       ucBssIndex,
	       kalGetTimeTick());

	prRoamingFsmInfo = aisGetRoamingInfo(prAdapter, ucBssIndex);
	prReportInfo = &prRoamingFsmInfo->rReportInfo;

	/* 4 <1> Initiate FSM */
	prRoamingFsmInfo->eCurrentState = ROAMING_STATE_IDLE;
	prRoamingFsmInfo->u4BssIdxBmap = 0;
	prRoamingFsmInfo->eReason = ROAMING_REASON_POOR_RCPI;
	prRoamingFsmInfo->fgIsAggressive = FALSE;
	prRoamingFsmInfo->rRoamScanParam.ucScanType = ROAMING_SCAN_TYPE_NORMAL;
	prRoamingFsmInfo->rRoamScanParam.ucScanCount = 0;
	prRoamingFsmInfo->rRoamScanParam.ucScanMode = ROAMING_SCAN_MODE_NORMAL;
	prRoamingFsmInfo->rRoamScanParam.fgSpecifyBssid = FALSE;
	COPY_MAC_ADDR(prRoamingFsmInfo->rRoamScanParam.aucBssid,
		aucZeroMacAddr);

	for (i = 0; i < MAX_BSSID_NUM; i++)
		prRoamingFsmInfo->eCurrentEvent[i] = ROAMING_EVENT_NUM;

#if (CFG_EXT_ROAMING == 1)
	cnmTimerInitTimer(prAdapter,
		&prRoamingFsmInfo->rScanCadence.rScanTimer,
		roamingFsmRunScanTimerTimeout,
		(uintptr_t)ucBssIndex);
#endif /* CFG_EXT_ROAMING == 1 */

	/* Initialize roaming report variables */
	prReportInfo->rRoamingStartTime = 0;
	COPY_MAC_ADDR(prReportInfo->aucPrevBssid, aucZeroMacAddr);
	COPY_MAC_ADDR(prReportInfo->aucCandBssid, aucZeroMacAddr);
	prReportInfo->cPrevRssi = 0;
	prReportInfo->cCandRssi = 0;
	prReportInfo->ucPrevChannel = 0;
	prReportInfo->ucCandChannel = 0;
	prReportInfo->eFailReason = ROAMING_FAIL_REASON_NOCANDIDATE;
}				/* end of roamingFsmInit() */

/*----------------------------------------------------------------------------*/
/*!
 * @brief Uninitialize the value in AIS_FSM_INFO_T for AIS FSM operation
 *
 * @param [IN P_ADAPTER_T] prAdapter
 *
 * @return (none)
 */
/*----------------------------------------------------------------------------*/
void roamingFsmUninit(struct ADAPTER *prAdapter, uint8_t ucBssIndex)
{
	struct ROAMING_INFO *prRoamingFsmInfo;

	DBGLOG(ROAMING, LOUD,
	       "[%d]->Uninit: Current Time = %u\n",
	       ucBssIndex,
	       kalGetTimeTick());

	prRoamingFsmInfo =
		aisGetRoamingInfo(prAdapter, ucBssIndex);

	prRoamingFsmInfo->eCurrentState = ROAMING_STATE_IDLE;

#if (CFG_EXT_ROAMING == 1)
	cnmTimerStopTimer(prAdapter,
			  &prRoamingFsmInfo->rScanCadence.rScanTimer);
#endif /* CFG_EXT_ROAMING == 1 */
} /* end of roamingFsmUninit() */

/*----------------------------------------------------------------------------*/
/*!
 * @brief Send commands to firmware
 *
 * @param [IN P_ADAPTER_T]       prAdapter
 *        [IN P_ROAMING_PARAM_T] prParam
 *
 * @return (none)
 */
/*----------------------------------------------------------------------------*/
void roamingFsmSendCmd(struct ADAPTER *prAdapter,
	struct CMD_ROAMING_TRANSIT *prTransit)
{
	uint32_t rStatus;
	uint8_t ucBssIndex = prTransit->ucBssidx;
	struct CONNECTION_SETTINGS *prConnSettings;
	struct ROAMING_INFO *prRoamingFsmInfo;

	prConnSettings = aisGetConnSettings(prAdapter, ucBssIndex);
	prRoamingFsmInfo = aisGetRoamingInfo(prAdapter, ucBssIndex);

	/* Check Roaming Conditions */
	if (prConnSettings->eConnectionPolicy == CONNECT_BY_BSSID ||
	    prAdapter->rWifiVar.fgDisRoaming) {
		DBGLOG(ROAMING, INFO,
			"Ignore [%d]->Send(%s): Policy=%d, DisRoam=%d Current Time = %u\n",
			ucBssIndex, apucEvent[prTransit->u2Event],
			prConnSettings->eConnectionPolicy,
			prAdapter->rWifiVar.fgDisRoaming,
			kalGetTimeTick());
		return;
	}

	if (prTransit->u2Event != ROAMING_EVENT_START &&
	    prRoamingFsmInfo->eCurrentEvent[ucBssIndex] == prTransit->u2Event) {
		DBGLOG(ROAMING, INFO,
			"Ignore [%d](%s)->Send(%s): Current Time = %u\n",
			ucBssIndex,
			apucEvent[prRoamingFsmInfo->eCurrentEvent[ucBssIndex]],
			apucEvent[prTransit->u2Event],
			kalGetTimeTick());
		return;
	}

	DBGLOG(ROAMING, INFO,
		"[%d](%s)->Send(%s): Current Time = %u\n",
		ucBssIndex,
		apucEvent[prRoamingFsmInfo->eCurrentEvent[ucBssIndex]],
		apucEvent[prTransit->u2Event],
		kalGetTimeTick());

	prRoamingFsmInfo->eCurrentEvent[ucBssIndex] = prTransit->u2Event;

	if (prRoamingFsmInfo->eReason == ROAMING_REASON_SCAN_SINGLE_TIMER &&
	    prTransit->u2Event == ROAMING_EVENT_FAIL)
		prTransit->u2Data = ROAMING_FAIL_REASON_TIMER_TIMEOUT;

	rStatus = wlanSendSetQueryCmd(prAdapter,	/* prAdapter */
				      CMD_ID_ROAMING_TRANSIT,	/* ucCID */
				      TRUE,	/* fgSetQuery */
				      FALSE,	/* fgNeedResp */
				      FALSE,	/* fgIsOid */
				      NULL,	/* pfCmdDoneHandler */
				      NULL,	/* pfCmdTimeoutHandler */
				      sizeof(struct CMD_ROAMING_TRANSIT),
				      /* u4SetQueryInfoLen */
				      (uint8_t *)prTransit, /* pucInfoBuffer */
				      NULL,	/* pvSetQueryBuffer */
				      0	/* u4SetQueryBufferLen */
				     );

	/* ASSERT(rStatus == WLAN_STATUS_PENDING); */
}				/* end of roamingFsmSendCmd() */

void roamingFsmSendStartCmd(struct ADAPTER *prAdapter, uint8_t ucBssIndex)
{
	struct ROAMING_INFO *prRoamingFsmInfo;
	uint8_t i, ucCmdTriggerType = 0;
	uint32_t u4TriggerType;

	prRoamingFsmInfo = aisGetRoamingInfo(prAdapter, ucBssIndex);
	u4TriggerType = prAdapter->rWifiVar.u4RoamTriggerBitmap;

	if (u4TriggerType & BIT(ROAMING_REASON_POOR_RCPI))
		ucCmdTriggerType |= CMD_ROAMING_ALLOWED_RSSI;
	if (u4TriggerType & BIT(ROAMING_REASON_HIGH_CU))
		ucCmdTriggerType |= CMD_ROAMING_ALLOWED_CU;
	if (u4TriggerType & BIT(ROAMING_REASON_IDLE))
		ucCmdTriggerType |= CMD_ROAMING_ALLOWED_IDLE;
	if (u4TriggerType & BIT(ROAMING_REASON_BT_COEX))
		ucCmdTriggerType |= CMD_ROAMING_ALLOWED_BT_COEX;

	/* start to monitor all links */
	for (i = 0; i < MAX_BSSID_NUM; i++) {
		struct CMD_ROAMING_TRANSIT rTransit = {0};

		if (prRoamingFsmInfo->u4BssIdxBmap & BIT(i)) {
			rTransit.u2Event = ROAMING_EVENT_START;
			rTransit.u2Data = i;
			rTransit.ucBssidx = i;
			rTransit.fgIsAggressive =
				prRoamingFsmInfo->fgIsAggressive;
			rTransit.ucAllowedRoamBitmap = ucCmdTriggerType;

			roamingFsmSendCmd(prAdapter,
				(struct CMD_ROAMING_TRANSIT *) &rTransit);
		}
	}
}

void roamingFsmSendAbortCmd(struct ADAPTER *prAdapter, uint8_t ucBssIndex)
{
	struct ROAMING_INFO *prRoamingFsmInfo;
	uint8_t i;

	prRoamingFsmInfo = aisGetRoamingInfo(prAdapter, ucBssIndex);

	/* abort all started links */
	for (i = 0; i < MAX_BSSID_NUM; i++) {
		struct CMD_ROAMING_TRANSIT rTransit = {0};

		if (prRoamingFsmInfo->u4BssIdxBmap & BIT(i)) {
			rTransit.u2Event = ROAMING_EVENT_ABORT;
			rTransit.ucBssidx = i;
			roamingFsmSendCmd(prAdapter,
				(struct CMD_ROAMING_TRANSIT *) &rTransit);
		}
	}
}

/*----------------------------------------------------------------------------*/

/*
 * @brief Check if need to do scan for roaming
 *
 * @param[out] fgIsNeedScan Set to TRUE if need to scan since
 *		there is roaming candidate in current scan result
 *		or skip roaming times > limit times
 * @return
 */
/*----------------------------------------------------------------------------*/
static u_int8_t roamingFsmIsNeedScan(
	struct ADAPTER *prAdapter,
	uint8_t ucBssIndex)
{
	struct ROAMING_INFO *prRoam;
	struct AIS_SPECIFIC_BSS_INFO *asbi = NULL;
	struct LINK *prEssLink = NULL;
	u_int8_t fgIsNeedScan = TRUE;

	asbi = aisGetAisSpecBssInfo(prAdapter, ucBssIndex);
	prRoam = aisGetRoamingInfo(prAdapter, ucBssIndex);
	if (asbi == NULL) {
		DBGLOG(ROAMING, WARN, "ais specific bss info is NULL\n");
		return TRUE;
	}

	prEssLink = &asbi->rCurEssLink;

#if (CFG_SUPPORT_ROAMING_SKIP_ONE_AP == 1)
	/*
	 * Start skip roaming scan mechanism if only one ESSID AP
	 */
	if (prEssLink->u4NumElem == 1) {
		struct BSS_DESC *prBssDesc;

		/* Get current BssDesc */
		prBssDesc = aisGetTargetBssDesc(prAdapter, ucBssIndex);
		if (prBssDesc) {
			DBGLOG(ROAMING, INFO,
				"roamingFsmSteps: RCPI:%d RoamSkipTimes:%d\n",
				prBssDesc->ucRCPI, asbi->ucRoamSkipTimes);
			if (prBssDesc->ucRCPI > 90) {
				/* Set parameters related to Good Area */
				asbi->ucRoamSkipTimes = 3;
				asbi->fgGoodRcpiArea = TRUE;
				asbi->fgPoorRcpiArea = FALSE;
			} else {
				if (asbi->fgGoodRcpiArea) {
					asbi->ucRoamSkipTimes--;
				} else if (prBssDesc->ucRCPI > 67) {
					/*Set parameters related to Poor Area*/
					if (!asbi->fgPoorRcpiArea) {
						asbi->ucRoamSkipTimes = 2;
						asbi->fgPoorRcpiArea = TRUE;
						asbi->fgGoodRcpiArea = FALSE;
					} else {
						asbi->ucRoamSkipTimes--;
					}
				} else {
					asbi->fgPoorRcpiArea = FALSE;
					asbi->fgGoodRcpiArea = FALSE;
					asbi->ucRoamSkipTimes--;
				}
			}

			if (asbi->ucRoamSkipTimes == 0) {
				asbi->ucRoamSkipTimes = 3;
				asbi->fgPoorRcpiArea = FALSE;
				asbi->fgGoodRcpiArea = FALSE;
				DBGLOG(ROAMING, INFO, "Need Scan\n");
			} else {
				struct CMD_ROAMING_SKIP_ONE_AP cmd = {0};

				cmd.fgIsRoamingSkipOneAP = 1;

				wlanSendSetQueryCmd(prAdapter,
				    CMD_ID_SET_ROAMING_SKIP,
				    TRUE,
				    FALSE,
				    FALSE, NULL, NULL,
				    sizeof(struct CMD_ROAMING_SKIP_ONE_AP),
				    (uint8_t *)&cmd, NULL, 0);

				fgIsNeedScan = FALSE;
			}
		} else {
			DBGLOG(ROAMING, WARN, "Target BssDesc is NULL\n");
		}
	}
#endif

#if (CFG_EXT_ROAMING == 1 && CFG_SUPPORT_NAN == 1)
	if (nanGetActiveNdlNum(prAdapter) > 0) {
		DBGLOG(ROAMING, INFO, "Skip roaming scan due to NDL num = %u\n",
			nanGetActiveNdlNum(prAdapter));
		fgIsNeedScan = FALSE;
	}
#endif /* CFG_EXT_ROAMING && CFG_SUPPORT_NAN */

	return fgIsNeedScan;
}

/*----------------------------------------------------------------------------*/
/*!
 * @brief The Core FSM engine of ROAMING for AIS Infra.
 *
 * @param [IN P_ADAPTER_T]          prAdapter
 *        [ENUM_ROAMING_STATE_T] eNextState Enum value of next AIS STATE
 *
 * @return (none)
 */
/*----------------------------------------------------------------------------*/
void roamingFsmSteps(struct ADAPTER *prAdapter,
	enum ENUM_ROAMING_STATE eNextState,
	uint8_t ucBssIndex)
{
	struct AIS_FSM_INFO *ais;
	struct ROAMING_INFO *prRoam;
	u_int8_t fgIsTransition = (u_int8_t) FALSE;
	u_int32_t u4DiscoverTimeout = prAdapter->rWifiVar.u4DiscoverTimeout;
	struct BSS_INFO *prBssInfo;

	/* Change the BssIndex to trigger roaming for the main link */
	ucBssIndex = AIS_MAIN_BSS_INDEX(prAdapter,
			AIS_INDEX(prAdapter, ucBssIndex));

	ais = aisGetAisFsmInfo(prAdapter, ucBssIndex);
	prRoam = aisGetRoamingInfo(prAdapter, ucBssIndex);
	prBssInfo = aisGetAisBssInfo(prAdapter, ucBssIndex);

	do {
		if (prRoam->eCurrentState < 0 ||
		    prRoam->eCurrentState >= ROAMING_STATE_NUM ||
		    eNextState < 0 || eNextState >= ROAMING_STATE_NUM) {
			DBGLOG(ROAMING, STATE, "Invalid stat eNextState[%d]\n",
				eNextState);
			return;
		}
		/* Do entering Next State */
		DBGLOG(ROAMING, STATE,
		       "[ROAMING%d] TRANSITION: [%s] -> [%s]\n",
		       ucBssIndex,
		       apucDebugRoamingState[prRoam->eCurrentState],
		       apucDebugRoamingState[eNextState]);

		/* NOTE(Kevin): This is the only place to
		 *    change the eCurrentState(except initial)
		 */
		prRoam->eCurrentState = eNextState;

		fgIsTransition = (u_int8_t) FALSE;

		/* Do tasks of the State that we just entered */
		switch (prRoam->eCurrentState) {
		case ROAMING_STATE_IDLE:
			roamingResetRoamParameters(prAdapter, ucBssIndex);
#if (CFG_EXT_ROAMING == 1)
			roamingFsmInitScanTimer(prAdapter, ucBssIndex);
#endif
			break;
		case ROAMING_STATE_DECISION:
#if CFG_SUPPORT_DRIVER_ROAMING
			GET_CURRENT_SYSTIME(
				&prRoam->rRoamingLastDecisionTime);
#endif
			roamingResetRoamParameters(prAdapter, ucBssIndex);
			prRoam->rReportInfo.rRoamingStartTime = 0;
			prRoam->eReason = ROAMING_REASON_POOR_RCPI;
			prRoam->rReportInfo.eFailReason =
				ROAMING_FAIL_REASON_NOCANDIDATE;
			break;

		case ROAMING_STATE_DISCOVERY: {
			u_int8_t fgIsNeedScan = roamingFsmIsNeedScan(
					prAdapter, ucBssIndex);
			OS_SYSTIME rCurrentTime;

			GET_CURRENT_SYSTIME(&rCurrentTime);

			switch (prRoam->eReason) {
			case ROAMING_REASON_UPPER_LAYER_TRIGGER:
				if (ais->ucReasonOfDisconnect ==
				    DISCONNECT_REASON_CODE_ROAMING)
					fgIsNeedScan = FALSE;
				break;
			case ROAMING_REASON_INACTIVE:
				fgIsNeedScan = FALSE;
				break;
			case ROAMING_REASON_BEACON_TIMEOUT:
				break;
			default:
				if (!CHECK_FOR_TIMEOUT(rCurrentTime,
					ais->rScanDoneTime,
					SEC_TO_SYSTIME(u4DiscoverTimeout))) {
					DBGLOG(ROAMING, INFO,
						"DiscoveryUpdateTime<%ds not timeout\n",
						u4DiscoverTimeout);
					fgIsNeedScan = FALSE;
				}
				break;
			}

			aisFsmRunEventRoamingDiscovery(
				prAdapter, fgIsNeedScan, ucBssIndex);
		}
		break;

		case ROAMING_STATE_ROAM:
			break;

#if (CFG_SUPPORT_LINK_RECONFIG_OP == 1)
		case ROAMING_STATE_SEND_LR_REQUEST: {
			/* Do tasks in INIT STATE */
			if (prRoam->ucTxActionRetryCount >=
					TX_ACTION_RETRY_LIMIT) {
				aisSetMlrcState(prAdapter,
					MLRC_STATE_NEGO_FAIL, ucBssIndex);
				eNextState = ROAMING_STATE_HANDLE_NEW_CANDIDATE;
				fgIsTransition = TRUE;
			} else {
				prRoam->ucTxActionRetryCount++;

				rStatus = roamingFsmSendLRActionFrame(
					prAdapter, prBssInfo->prStaRecOfAP);

				if (rStatus == WLAN_STATUS_SUCCESS) {
					cnmTimerStopTimer(prAdapter,
					   &prRoam->rTxReqDoneRxRespTimer);
					cnmTimerStartTimer(prAdapter,
					   &prRoam->rTxReqDoneRxRespTimer,
					   TU_TO_MSEC(
					   TX_ACTION_RETRY_TIMEOUT_TU));
				} else {
					aisSetMlrcState(prAdapter,
					      MLRC_STATE_NEGO_FAIL, ucBssIndex);
					eNextState =
					     ROAMING_STATE_HANDLE_NEW_CANDIDATE;
					fgIsTransition = TRUE;
				}
			}
		}
			break;
		case ROAMING_STATE_WAIT_LR_RESPONSE: {
		}
			break;
#endif /* CFG_SUPPORT_LINK_RECONFIG_OP */

		default:
			ASSERT(0); /* Make sure we have handle all STATEs */
		}
	} while (fgIsTransition);

	return;

}				/* end of roamingFsmSteps() */

/*----------------------------------------------------------------------------*/
/*!
 * @brief Transit to Decision state after join completion
 *
 * @param [IN P_ADAPTER_T] prAdapter
 *
 * @return none
 */
/*----------------------------------------------------------------------------*/
void roamingFsmRunEventStart(struct ADAPTER *prAdapter,
	uint8_t ucBssIndex)
{
	struct ROAMING_INFO *prRoamingFsmInfo;
	enum ENUM_ROAMING_STATE eNextState;
	struct BSS_INFO *prAisBssInfo;
	struct AIS_FSM_INFO *prAisFsmInfo;
	uint8_t i;

	prAisFsmInfo = aisGetAisFsmInfo(prAdapter, ucBssIndex);
	prRoamingFsmInfo = aisGetRoamingInfo(prAdapter, ucBssIndex);
	prAisBssInfo = aisGetAisBssInfo(prAdapter, ucBssIndex);
	if (prAisBssInfo->eCurrentOPMode != OP_MODE_INFRASTRUCTURE)
		return;

	DBGLOG(ROAMING, EVENT,
	       "[%d] EVENT-ROAMING START: Current Time = %u\n",
	       ucBssIndex,
	       kalGetTimeTick());

	if (prRoamingFsmInfo->eCurrentState != ROAMING_STATE_IDLE)
		return;

	/* start to monitor all links */
	for (i = 0; i < MLD_LINK_MAX; i++) {
		struct BSS_INFO *bss = aisGetLinkBssInfo(prAisFsmInfo, i);

		if (!bss ||
		     bss->eConnectionState != MEDIA_STATE_CONNECTED)
			continue;

		if (prRoamingFsmInfo->u4BssIdxBmap & BIT(bss->ucBssIndex))
			DBGLOG(ROAMING, WARN,
				"Bss%d start roaming fsm again\n",
				bss->ucBssIndex);

		prRoamingFsmInfo->u4BssIdxBmap |= BIT(bss->ucBssIndex);
	}

	eNextState = ROAMING_STATE_DECISION;
	if (eNextState != prRoamingFsmInfo->eCurrentState) {
		roamingFsmSendStartCmd(prAdapter, ucBssIndex);

		/* Step to next state */
		roamingFsmSteps(prAdapter, eNextState, ucBssIndex);
	}

#if (CFG_EXT_ROAMING == 1)
	/* Dump configurations */
	roamingDumpConfig(prAdapter, ucBssIndex);
#endif /* CFG_EXT_ROAMING == 1 */
}				/* end of roamingFsmRunEventStart() */

/*----------------------------------------------------------------------------*/
/*!
 * @brief Transit to Discovery state when deciding to find a candidate
 *
 * @param [IN P_ADAPTER_T] prAdapter
 *
 * @return none
 */
/*----------------------------------------------------------------------------*/
void roamingFsmRunEventDiscovery(struct ADAPTER *prAdapter,
	struct CMD_ROAMING_TRANSIT *prTransit)
{
	struct ROAMING_INFO *prRoamingFsmInfo;
	enum ENUM_ROAMING_STATE eNextState;
	uint8_t ucBssIndex = prTransit->ucBssidx;
	struct STA_RECORD *prStaRec;
	int i4TotalLen = 500, i4BytesWritten = 0;
	uint8_t *pcCommand;

	prRoamingFsmInfo = aisGetRoamingInfo(prAdapter, ucBssIndex);
	prRoamingFsmInfo->ucRspBssIndex = ucBssIndex;

	DBGLOG(ROAMING, EVENT,
	       "[AIS%d][%d] <CONN> ROAM_DISCOVERY reason=%s rssi=%d time=%u\n",
	       AIS_INDEX(prAdapter, ucBssIndex), ucBssIndex,
	       prTransit->eReason < ROAMING_REASON_NUM ?
	       apucRoamingReasonStr[prTransit->eReason] : "UNKNOWN",
	       RCPI_TO_dBm((uint8_t)(prTransit->u2Data & 0xff)),
	       kalGetTimeTick());

	/*
	 * wifi.cfg:
	 * [1]AisConnTrialLimit		[2]AisBssTrialLimit
	 * [3]DiscoverTimeout		[4]RoamLlmScanChnlNum
	 * [5]ScanLLmTputTh		[6]ScanRoamingLlmDwellTime
	 * [7]ScanLiveStreamDwellTime   [8]ScanCallDwellTime
	 * [9]ScanGameDwellTime		[10]ScanWfdDwellTime
	 * [11]ScanIcmpDwellTime	[12]ScanTputDwellTime
	 * [13]AisMldTrialLimit		[14]MldLinkMax
	 * [15]StaMldLinkMax		[16]EnableMlo
	 * [17]EnableMlc		[18*]ucMlcSupportCap
	 * [19]NonApMldEML		[20*]u2NonApMldEMLCap
	 * [21]EmlsrLinkWeight		[22]MlsrLinkWeight
	 * [23]EnTiMonitor		[24*]ucTiFWVer
	 * [25]EnZeroHandoff		[26]EnReliable11r
	 * [27]EnBtmAssurance
	 *
	 * (*): no wifi.cfg
	 */
	pcCommand = (uint8_t *)	kalMemAlloc(i4TotalLen, VIR_MEM_TYPE);
	if (pcCommand) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"1[%d]2[%d]3[%d]4[%d]5[%d]6[%d]",
			prAdapter->rWifiVar.ucAisConnTrialLimit,
			prAdapter->rWifiVar.ucAisBssTrialLimit,
			prAdapter->rWifiVar.u4DiscoverTimeout,
			prAdapter->rWifiVar.ucRoamLlmScanChnlNum,
			prAdapter->rWifiVar.ucScanLlmTputTh,
			prAdapter->rWifiVar.u2ScanRoamingLlmDwellTime);

#if (CFG_SUPPORT_LLW_SCAN == 1)
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"7[%d]8[%d]9[%d]10[%d]11[%d]12[%d]",
			prAdapter->rWifiVar.u2ScanLiveStreamDwellTime,
			prAdapter->rWifiVar.u2ScanCallDwellTime,
			prAdapter->rWifiVar.u2ScanGameDwellTime,
			prAdapter->rWifiVar.u2ScanWfdDwellTime,
			prAdapter->rWifiVar.u2ScanIcmpDwellTime,
			prAdapter->rWifiVar.u2ScanTputDwellTime);
#endif

#if (CFG_SUPPORT_802_11BE_MLO == 1)
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"13[%d]14[%d]15[%d]16[%d]17[%d]18[0x%x]19[%d]20[0x%x]21[%d]22[%d]",
			prAdapter->rWifiVar.ucAisMldTrialLimit,
			prAdapter->rWifiVar.ucMldLinkMax,
			prAdapter->rWifiVar.ucStaMldLinkMax,
			prAdapter->rWifiVar.ucEnableMlo,
			prAdapter->rWifiVar.fgMlcSupport,
			prAdapter->rWifiVar.ucMlcSupportCap,
			prAdapter->rWifiVar.ucNonApMldEMLSupport,
			prAdapter->rWifiVar.u2NonApMldEMLCap,
			prAdapter->rWifiVar.ucEmlsrLinkWeight,
			prAdapter->rWifiVar.ucMlsrLinkWeight);
#endif

#if (CFG_SUPPORT_TRAFFIC_IDENTIFIER == 1)
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"23[%d]24[%d]",
			prAdapter->rWifiVar.fgEnTiMonitor,
			prAdapter->rWifiVar.ucTiFWVer);
#endif /* CFG_SUPPORT_TRAFFIC_IDENTIFIER */

#if (CFG_SUPPORT_MSR == 1)
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"25[%d]26[%d]27[%d]",
			prAdapter->rWifiVar.fgEnZeroHandoff,
			prAdapter->rWifiVar.fgEnReliable11r,
			prAdapter->rWifiVar.fgEnBtmAssurance);
#endif /* CFG_SUPPORT_MSR */

		DBGLOG(ROAMING, INFO, "%s\n", pcCommand);
		kalMemFree(pcCommand, i4TotalLen, VIR_MEM_TYPE);
	}

	/* DECISION -> DISCOVERY */
	/* Errors as IDLE, DISCOVERY, ROAM -> DISCOVERY */
	if (prRoamingFsmInfo->eCurrentState != ROAMING_STATE_DECISION) {
		DBGLOG(ROAMING, INFO,
			"Current State = %d, Ignore discovery\n",
			prRoamingFsmInfo->eCurrentState);
		return;
	}

	/* The STA is about to disconnect, e.g., receiving deauthentication */
	prStaRec = aisGetTargetStaRec(prAdapter, ucBssIndex);
	if (!prStaRec || prStaRec->ucStaState < STA_STATE_3) {
		DBGLOG(ROAMING, INFO,
			"prStaRec State < STATE3, Ignore roaming request.\n");
		return;
	}

	eNextState = ROAMING_STATE_DISCOVERY;
	/* DECISION -> DISCOVERY */
	if (eNextState != prRoamingFsmInfo->eCurrentState) {
		struct BSS_DESC *prBssDesc;

		/* sync. rcpi with firmware */
		prRoamingFsmInfo->ucRcpi = (uint8_t)(prTransit->u2Data & 0xff);
		prRoamingFsmInfo->ucThreshold = prTransit->u2RcpiLowThreshold;
		prRoamingFsmInfo->u4RoamingFwTime =
					prTransit->u4RoamingTriggerTime;

		prBssDesc = aisGetTargetBssDesc(prAdapter, ucBssIndex);
		if (prBssDesc) {
			prBssDesc->ucRCPI = prRoamingFsmInfo->ucRcpi;
			DBGLOG(ROAMING, INFO, "RCPI %u(%d)\n",
			     prBssDesc->ucRCPI, RCPI_TO_dBm(prBssDesc->ucRCPI));
		}

		/* Save roaming reason code and PER value for AP selection */
		prRoamingFsmInfo->eReason = prTransit->eReason;
		if (prTransit->eReason == ROAMING_REASON_TX_ERR) {
			prRoamingFsmInfo->ucPER =
				(prTransit->u2Data >> 8) & 0xff;
			DBGLOG(ROAMING, INFO, "ucPER %u\n",
				prRoamingFsmInfo->ucPER);
		} else {
			prRoamingFsmInfo->ucPER = 0;
		}

		if (prTransit->eReason == ROAMING_REASON_HIGH_CU) {
			prRoamingFsmInfo->ucCU =
				(prTransit->u2Data >> 8) & 0xff;
			DBGLOG(ROAMING, INFO, "ucCU %u\n",
				prRoamingFsmInfo->ucCU);
		} else {
			prRoamingFsmInfo->ucCU = 0;
		}

#if CFG_SUPPORT_NCHO
		if (prRoamingFsmInfo->eReason == ROAMING_REASON_RETRY)
			DBGLOG(ROAMING, INFO,
				"NCHO enable=%d,trigger=%d,delta=%d,period=%d\n",
				prAdapter->rNchoInfo.fgNCHOEnabled,
				prAdapter->rNchoInfo.i4RoamTrigger,
				prAdapter->rNchoInfo.i4RoamDelta,
				prAdapter->rNchoInfo.u4RoamScanPeriod);
#endif

#if (CFG_EXT_ROAMING == 1)
		cnmTimerStopTimer(prAdapter,
			&prRoamingFsmInfo->rScanCadence.rScanTimer);
#endif /* CFG_EXT_ROAMING == 1 */

		/* Triggered by Driver/BTM/low RSSI/high PER/BTO */
		roamingRecordCurrentStatus(prAdapter, ucBssIndex);

		roamingFsmSteps(prAdapter, eNextState, ucBssIndex);
	}
}				/* end of roamingFsmRunEventDiscovery() */

/*----------------------------------------------------------------------------*/
/*!
 * @brief Transit to Roam state after Scan Done
 *
 * @param [IN P_ADAPTER_T] prAdapter
 *
 * @return none
 */
/*----------------------------------------------------------------------------*/
void roamingFsmRunEventRoam(struct ADAPTER *prAdapter,
	uint8_t ucBssIndex)
{
	struct ROAMING_INFO *prRoamingFsmInfo;
	enum ENUM_ROAMING_STATE eNextState;
	struct CMD_ROAMING_TRANSIT rTransit;

	prRoamingFsmInfo =
		aisGetRoamingInfo(prAdapter, ucBssIndex);
	kalMemZero(&rTransit, sizeof(struct CMD_ROAMING_TRANSIT));

	DBGLOG(ROAMING, EVENT,
	       "[%d] EVENT-ROAMING ROAM: Current Time = %u\n",
	       ucBssIndex,
	       kalGetTimeTick());

	/* IDLE, ROAM -> DECISION */
	/* Errors as IDLE, DECISION, ROAM -> ROAM */
	if (prRoamingFsmInfo->eCurrentState != ROAMING_STATE_DISCOVERY)
		return;

	eNextState = ROAMING_STATE_ROAM;
	/* DISCOVERY -> ROAM */
	if (eNextState != prRoamingFsmInfo->eCurrentState) {
		rTransit.u2Event = ROAMING_EVENT_ROAM;
		rTransit.ucBssidx = prRoamingFsmInfo->ucRspBssIndex;
		roamingFsmSendCmd(prAdapter,
			(struct CMD_ROAMING_TRANSIT *) &rTransit);

		/* Step to next state */
		roamingFsmSteps(prAdapter, eNextState, ucBssIndex);
	}
}				/* end of roamingFsmRunEventRoam() */
/*----------------------------------------------------------------------------*/
/*!
 * @brief Transit to Decision state as being failed to find out any candidate
 *
 * @param [IN P_ADAPTER_T] prAdapter
 *
 * @return none
 */
/*----------------------------------------------------------------------------*/
void roamingFsmRunEventFail(struct ADAPTER *prAdapter,
	uint8_t ucReason, uint8_t ucBssIndex)
{
	struct ROAMING_INFO *prRoamingFsmInfo;
	enum ENUM_ROAMING_STATE eNextState;
	struct CMD_ROAMING_TRANSIT rTransit;

	prRoamingFsmInfo =
		aisGetRoamingInfo(prAdapter, ucBssIndex);
	kalMemZero(&rTransit, sizeof(struct CMD_ROAMING_TRANSIT));

	DBGLOG(ROAMING, STATE,
	       "[%d] EVENT-ROAMING FAIL: reason %x Current Time = %u\n",
	       ucBssIndex,
	       ucReason, kalGetTimeTick());

	kalRoamingReport(prAdapter, ucBssIndex, FALSE);

	if (prRoamingFsmInfo->eCurrentState == ROAMING_STATE_IDLE) {
		DBGLOG(ROAMING, INFO,
			"Current State = %d, Ignore fail\n",
			prRoamingFsmInfo->eCurrentState);
		return;
	}

	eNextState = ROAMING_STATE_DECISION;
	/* ROAM -> DECISION */
	if (eNextState != prRoamingFsmInfo->eCurrentState) {
		rTransit.u2Event = ROAMING_EVENT_FAIL;
		rTransit.u2Data = (uint16_t) (ucReason & 0xffff);
		rTransit.ucBssidx = prRoamingFsmInfo->ucRspBssIndex;
		roamingFsmSendCmd(prAdapter,
			(struct CMD_ROAMING_TRANSIT *) &rTransit);

		/* Step to next state */
		roamingFsmSteps(prAdapter, eNextState, ucBssIndex);
	}
}				/* end of roamingFsmRunEventFail() */

/*----------------------------------------------------------------------------*/
/*!
 * @brief Transit to Idle state as beging aborted by other moduels, AIS
 *
 * @param [IN P_ADAPTER_T] prAdapter
 *
 * @return none
 */
/*----------------------------------------------------------------------------*/
void roamingFsmRunEventAbort(struct ADAPTER *prAdapter,
	uint8_t ucBssIndex)
{
	struct ROAMING_INFO *prRoamingFsmInfo;
	enum ENUM_ROAMING_STATE eNextState;

	prRoamingFsmInfo = aisGetRoamingInfo(prAdapter, ucBssIndex);

	DBGLOG(ROAMING, EVENT,
	       "[%d] EVENT-ROAMING ABORT: Current Time = %u\n",
	       ucBssIndex,
	       kalGetTimeTick());

	eNextState = ROAMING_STATE_IDLE;
	/* IDLE, DECISION, DISCOVERY, ROAM -> IDLE */
	if (eNextState != prRoamingFsmInfo->eCurrentState) {
		roamingFsmSendAbortCmd(prAdapter, ucBssIndex);

		/* Step to next state */
		roamingFsmSteps(prAdapter, eNextState, ucBssIndex);
	}

	/* abort all started links */
	prRoamingFsmInfo->u4BssIdxBmap = 0;

#if (CFG_EXT_ROAMING == 1)
	cnmTimerStopTimer(prAdapter,
		&prRoamingFsmInfo->rScanCadence.rScanTimer);
#endif /* CFG_EXT_ROAMING == 1 */
}				/* end of roamingFsmRunEventAbort() */

/*----------------------------------------------------------------------------*/
/*!
 * @brief Process events from firmware
 *
 * @param [IN P_ADAPTER_T]       prAdapter
 *        [IN P_ROAMING_PARAM_T] prParam
 *
 * @return none
 */
/*----------------------------------------------------------------------------*/
uint32_t roamingFsmProcessEvent(struct ADAPTER *prAdapter,
	struct CMD_ROAMING_TRANSIT *prTransit)
{
	uint8_t ucBssIndex = prTransit->ucBssidx;
	struct ROAMING_INFO *prRoamingFsmInfo;
#if (CFG_EXT_ROAMING == 1)
	struct ROAMING_SCAN_CADENCE *prScanCadence = NULL;
#endif /* (CFG_EXT_ROAMING == 1) */

	if (ucBssIndex >= MAX_BSSID_NUM) {
		DBGLOG(ROAMING, ERROR, "ucBssIndex [%d] out of range!\n",
			ucBssIndex);
		return WLAN_STATUS_FAILURE;
	}

	DBGLOG(ROAMING, LOUD,
	       "[%d] ROAMING Process Events: Current Time = %u\n",
	       ucBssIndex,
	       kalGetTimeTick());

	prRoamingFsmInfo = aisGetRoamingInfo(prAdapter, ucBssIndex);
#if (CFG_EXT_ROAMING == 1)
	prScanCadence = &prRoamingFsmInfo->rScanCadence;
#endif /* (CFG_EXT_ROAMING == 1) */

	if (prTransit->u2Event == ROAMING_EVENT_DISCOVERY) {
		DBGLOG(ROAMING, INFO,
			"ROAMING_EVENT_DISCOVERY Data[%u] RCPI[%u(%d)] PER[%u] Thr[%u(%d)] Reason[%d] Time[%u]\n",
			prTransit->u2Data,
			(prTransit->u2Data) & 0xff,      /* L[8], RCPI */
			RCPI_TO_dBm((prTransit->u2Data) & 0xff),
			(prTransit->u2Data >> 8) & 0xff, /* H[8], PER */
			prTransit->u2RcpiLowThreshold,
			RCPI_TO_dBm(prTransit->u2RcpiLowThreshold),
			prTransit->eReason,
			prTransit->u4RoamingTriggerTime);
#if (CFG_EXT_ROAMING == 1)
		/*
		 * When the Period timer is running,
		 * do not trigger the next low RSSI roaming.
		 */
		if (prTransit->eReason == ROAMING_REASON_POOR_RCPI &&
		    timerPendingTimer(&prScanCadence->rScanTimer) &&
		    prScanCadence->ucScanSource == ROAMING_SCAN_PERIOD_TIMER) {
			struct CMD_ROAMING_TRANSIT rTransit = {0};

			DBGLOG(ROAMING, EVENT,
				"There's ongoing period timer - ignore bssidx:%d\n",
				ucBssIndex);

			rTransit.u2Event = ROAMING_EVENT_FAIL;
			rTransit.u2Data = ROAMING_FAIL_REASON_NOCANDIDATE;
			rTransit.ucBssidx = ucBssIndex;
			roamingFsmSendCmd(prAdapter,
				(struct CMD_ROAMING_TRANSIT *) &rTransit);

			return WLAN_STATUS_SUCCESS;
		}
#endif /* (CFG_EXT_ROAMING == 1) */

		/* fail when roaming is ongoing or during CSA*/
		if (!roamingFsmInDecision(prAdapter, FALSE, ucBssIndex)) {
			struct CMD_ROAMING_TRANSIT rTransit = {0};

			DBGLOG(ROAMING, EVENT,
				"There's ongoing roaming/CSA - ignore bssidx:%d\n",
				ucBssIndex);

			rTransit.u2Event = ROAMING_EVENT_FAIL;
			rTransit.u2Data = ROAMING_FAIL_REASON_NOCANDIDATE;
			rTransit.ucBssidx = ucBssIndex;
			roamingFsmSendCmd(prAdapter,
				(struct CMD_ROAMING_TRANSIT *) &rTransit);

			return WLAN_STATUS_SUCCESS;
		}

		roamingFsmRunEventDiscovery(prAdapter, prTransit);
	} else if (prTransit->u2Event == ROAMING_EVENT_THRESHOLD_UPDATE) {
		DBGLOG(ROAMING, INFO,
			"ROAMING_EVENT_THRESHOLD_UPDATE RCPI H[%d(%d)] L[%d(%d)] Time[%u]\n",
			prTransit->u2RcpiHighThreshold,
			RCPI_TO_dBm(prTransit->u2RcpiHighThreshold),
			prTransit->u2RcpiLowThreshold,
			RCPI_TO_dBm(prTransit->u2RcpiLowThreshold),
			prTransit->u4RoamingTriggerTime);

		prRoamingFsmInfo->ucThreshold = prTransit->u2RcpiLowThreshold;
		prRoamingFsmInfo->ucPER = 0;
		prRoamingFsmInfo->ucCU = 0;

#if (CFG_EXT_ROAMING == 1)
		if (prTransit->u2RcpiHighThreshold == RCPI_HIGH_BOUND)
			roamingFsmInitScanTimer(prAdapter, ucBssIndex);
#endif /* CFG_EXT_ROAMING == 1 */
	}

	return WLAN_STATUS_SUCCESS;
}

uint8_t roamingFsmInDecision(struct ADAPTER *prAdapter,
	u_int8_t fgIgnorePolicy, uint8_t ucBssIndex)
{
	struct AIS_FSM_INFO *ais;
	struct ROAMING_INFO *roam;
	enum ENUM_PARAM_CONNECTION_POLICY policy;
	struct CONNECTION_SETTINGS *setting;
#if CFG_SUPPORT_DFS
	struct BSS_INFO *prBssInfo;

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIndex);
#endif
	roam = aisGetRoamingInfo(prAdapter, ucBssIndex);
	setting = aisGetConnSettings(prAdapter, ucBssIndex);
	ais = aisGetAisFsmInfo(prAdapter, ucBssIndex);
	policy = setting->eConnectionPolicy;

	return IS_BSS_INDEX_AIS(prAdapter, ucBssIndex) &&
	       roam->eCurrentState == ROAMING_STATE_DECISION &&
#if CFG_SUPPORT_DFS
	       !aisFsmIsSwitchChannel(prAdapter, ais) &&
#endif
	       !prAdapter->rWifiVar.fgDisRoaming &&
	       (policy != CONNECT_BY_BSSID || fgIgnorePolicy);
}

u_int8_t roamingFsmCheckIfRoaming(struct ADAPTER *prAdapter,
	uint8_t ucBssIndex)
{
	struct BSS_INFO *prBssInfo;
	struct AIS_FSM_INFO *prAisFsmInfo;
	struct ROAMING_INFO *prRoamingFsmInfo;

	if (IS_BSS_INDEX_AIS(prAdapter, ucBssIndex) == FALSE)
		return FALSE;

	prBssInfo = aisGetAisBssInfo(prAdapter, ucBssIndex);
	prAisFsmInfo = aisGetAisFsmInfo(prAdapter, ucBssIndex);
	prRoamingFsmInfo = aisGetRoamingInfo(prAdapter, ucBssIndex);

	DBGLOG(INIT, DEBUG,
		"BSSID[%d] C[%d] R[%d] A[%d] IsInPostpone[%d]\n",
		ucBssIndex,
		prBssInfo->eConnectionState,
		prRoamingFsmInfo->eCurrentState,
		prAisFsmInfo->eCurrentState,
		aisFsmIsInProcessPostpone(prAdapter, ucBssIndex));

	/* check if processing BTO */
	if (aisFsmIsInProcessPostpone(prAdapter, ucBssIndex))
		return TRUE;

	/* check if under roaming state */
	if ((prBssInfo->eConnectionState == MEDIA_STATE_CONNECTED) &&
		((prRoamingFsmInfo->eCurrentState == ROAMING_STATE_ROAM ||
		prRoamingFsmInfo->eCurrentState == ROAMING_STATE_DISCOVERY)
		|| (prAisFsmInfo->eCurrentState == AIS_STATE_JOIN ||
		prAisFsmInfo->eCurrentState == AIS_STATE_SEARCH ||
		prAisFsmInfo->eCurrentState == AIS_STATE_FT_OVER_DS ||
		prAisFsmInfo->eCurrentState == AIS_STATE_LINK_RECONFIG ||
		prAisFsmInfo->eCurrentState == AIS_STATE_REQ_CHANNEL_JOIN)))
		return TRUE;

	return FALSE;
}

void roamingResetRoamParameters(struct ADAPTER *prAdapter,
	uint8_t ucBssIndex)
{
	struct ROAMING_INFO *prRoamingFsmInfo;

	if (IS_BSS_INDEX_AIS(prAdapter, ucBssIndex) == FALSE)
		return;

	prRoamingFsmInfo = aisGetRoamingInfo(prAdapter, ucBssIndex);

	prRoamingFsmInfo->rRoamScanParam.ucScanType =
			ROAMING_SCAN_TYPE_NORMAL;
	prRoamingFsmInfo->rRoamScanParam.ucScanCount = 0;
	prRoamingFsmInfo->rRoamScanParam.ucScanMode =
			ROAMING_SCAN_MODE_NORMAL;
	prRoamingFsmInfo->rRoamScanParam.fgSpecifyBssid = FALSE;
}

void roamingRecordCurrentStatus(struct ADAPTER *prAdapter,
	uint8_t ucBssIndex)
{
	struct ROAMING_REPORT_INFO *prReportInfo =
		aisGetRoamingReport(prAdapter, ucBssIndex);
	struct BSS_INFO *prAisBssInfo =
		aisGetAisBssInfo(prAdapter, ucBssIndex);
	const uint8_t aucZeroMacAddr[] = NULL_MAC_ADDR;
	struct ROAMING_INFO *prRoamFsmInfo =
		aisGetRoamingInfo(prAdapter, ucBssIndex);

	/* Record current status */
	COPY_MAC_ADDR(prReportInfo->aucPrevBssid,
		      prAisBssInfo->aucBSSID);
	prReportInfo->cPrevRssi =
		prAdapter->rLinkQuality.rLq[ucBssIndex].cRssi;
	prReportInfo->ucPrevChannel = prAisBssInfo->ucPrimaryChannel;
	if (prRoamFsmInfo->eReason != ROAMING_REASON_POOR_RCPI)
		prRoamFsmInfo->ucRcpi = dBm_TO_RCPI(prReportInfo->cPrevRssi);

	/* Reset candidate status */
	COPY_MAC_ADDR(prReportInfo->aucCandBssid, aucZeroMacAddr);
	prReportInfo->cCandRssi = 0;
	prReportInfo->ucCandChannel = 0;

	GET_CURRENT_SYSTIME(&prReportInfo->rRoamingStartTime);
	DBGLOG(AIS, INFO, "Start roaming: %u\n",
			prReportInfo->rRoamingStartTime);
}

void roamingRecordCandiStatus(struct ADAPTER *prAdapter,
	uint8_t ucBssIndex, struct BSS_DESC *prBssDesc)
{
	struct ROAMING_REPORT_INFO *prReportInfo =
			aisGetRoamingReport(prAdapter, ucBssIndex);

	COPY_MAC_ADDR(prReportInfo->aucCandBssid, prBssDesc->aucBSSID);
	prReportInfo->cCandRssi = RCPI_TO_dBm(prBssDesc->ucRCPI);
	prReportInfo->ucCandChannel = prBssDesc->ucChannelNum;
}

void roamingUpdateSaaFailReason(struct ADAPTER *prAdapter,
	uint8_t ucBssIndex, enum ENUM_AA_STATE eAuthAssocState)
{
	struct ROAMING_REPORT_INFO *prReportInfo =
			aisGetRoamingReport(prAdapter, ucBssIndex);

	if (eAuthAssocState >= SAA_STATE_SEND_AUTH1 &&
	    eAuthAssocState <= SAA_STATE_EXTERNAL_AUTH)
		prReportInfo->eFailReason = ROAMING_FAIL_REASON_AUTH_FAIL;
	else if (eAuthAssocState >= SAA_STATE_SEND_ASSOC1 &&
		 eAuthAssocState <= SAA_STATE_WAIT_ASSOC2)
		prReportInfo->eFailReason = ROAMING_FAIL_REASON_ASSOC_FAIL;
	else
		DBGLOG(AIS, ERROR, "Invalid AuthAssocState [%d]\n",
				    eAuthAssocState);
}
#endif
