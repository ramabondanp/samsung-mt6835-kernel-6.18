// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file   "aaa_fsm.c"
 *    \brief  This file defines the FSM for AAA MODULE.
 *
 *    This file defines the FSM for AAA MODULE.
 */

/******************************************************************************
 *                         C O M P I L E R   F L A G S
 ******************************************************************************
 */

/******************************************************************************
 *                    E X T E R N A L   R E F E R E N C E S
 ******************************************************************************
 */
#include "precomp.h"

/******************************************************************************
 *                              C O N S T A N T S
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
 *                                 M A C R O S
 ******************************************************************************
 */

/******************************************************************************
 *                   F U N C T I O N   D E C L A R A T I O N S
 ******************************************************************************
 */

/******************************************************************************
 *                              F U N C T I O N S
 ******************************************************************************
 */

#if CFG_SUPPORT_AAA

void aaaFsmRunEventTxReqTimeOut(struct ADAPTER *prAdapter,
		uintptr_t plParamPtr)
{
	struct STA_RECORD *prStaRec = (struct STA_RECORD *) plParamPtr;
	struct BSS_INFO *prBssInfo;

	if (!prStaRec)
		return;

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, prStaRec->ucBssIndex);
	if (!prBssInfo)
		return;

	DBGLOG(AAA, ERROR,
		"bss=%u sta=%u widx=%u state=%u\n",
		prBssInfo->ucBssIndex,
		prStaRec->ucIndex,
		prStaRec->ucWlanIndex,
		prStaRec->eAuthAssocState);

	switch (prStaRec->eAuthAssocState) {
	case AAA_STATE_SEND_AUTH2:
		prStaRec->eAuthAssocState = AA_STATE_IDLE;

		/* NOTE(Kevin): Change to STATE_1 */
		cnmStaRecChangeState(prAdapter, prStaRec, STA_STATE_1);

#if CFG_ENABLE_WIFI_DIRECT
			if (prBssInfo->eNetworkType == NETWORK_TYPE_P2P)
				p2pRoleFsmRunEventAAATxFail(prAdapter,
					prStaRec, prBssInfo);
#endif /* CFG_ENABLE_WIFI_DIRECT */
		break;

	default:
		return;
	}
}				/* end of saaFsmRunEventTxReqTimeOut() */

/*---------------------------------------------------------------------------*/
/*!
 * @brief This function will process the Rx Auth Request Frame and then
 *        trigger AAA FSM.
 *
 * @param[in] prAdapter          Pointer to the Adapter structure.
 * @param[in] prSwRfb            Pointer to the SW_RFB_T structure.
 *
 * @return (none)
 */
/*---------------------------------------------------------------------------*/
void aaaFsmRunEventRxAuth(struct ADAPTER *prAdapter,
		struct SW_RFB *prSwRfb)
{
	struct BSS_INFO *prBssInfo = (struct BSS_INFO *) NULL;
	struct STA_RECORD *prStaRec = (struct STA_RECORD *) NULL;
	uint16_t u2StatusCode;
	u_int8_t fgReplyAuth = FALSE;
	struct WLAN_AUTH_FRAME *prAuthFrame = (struct WLAN_AUTH_FRAME *) NULL;
	uint32_t rStatus;
	uint16_t u2MinPayloadLen;

	ASSERT(prAdapter);

	if (!prSwRfb || !prSwRfb->pvHeader) {
		DBGLOG(AAA, ERROR,
			"prSwRfb or prSwRfb->pvHeader is NULL!\n");
		return;
	}

	do {
		prAuthFrame = (struct WLAN_AUTH_FRAME *) prSwRfb->pvHeader;
		u2MinPayloadLen = (AUTH_ALGORITHM_NUM_FIELD_LEN +
				   AUTH_TRANSACTION_SEQENCE_NUM_FIELD_LEN +
				   STATUS_CODE_FIELD_LEN);
		if ((prSwRfb->u2PacketLen - prSwRfb->u2HeaderLen) <
			u2MinPayloadLen) {
			DBGLOG(AAA, WARN,
				"Rx Auth  len[%u] < min expected len[%u]\n",
				(prSwRfb->u2PacketLen -
				prSwRfb->u2HeaderLen),
				u2MinPayloadLen);
			DBGLOG(AAA, WARN, "=== Dump Rx Auth ===\n");
			DBGLOG_MEM8(AAA, WARN, prAuthFrame,
				   prSwRfb->u2PacketLen);
			return;
		}

		DBGLOG(AAA, INFO,
			"Rx Auth, DA: " MACSTR ", SA: " MACSTR ", bssid: "
			MACSTR", Seq:%d, Alg:%d, Sta:%d\n",
			MAC2STR(prAuthFrame->aucDestAddr),
			MAC2STR(prAuthFrame->aucSrcAddr),
			MAC2STR(prAuthFrame->aucBSSID),
			prAuthFrame->u2AuthTransSeqNo,
			prAuthFrame->u2AuthAlgNum,
			prSwRfb->ucStaRecIdx);

#if CFG_ENABLE_WIFI_DIRECT
		prBssInfo = p2pFuncBSSIDFindBssInfo(prAdapter,
			prAuthFrame->aucBSSID);

		/* 4 <1> Check P2P network conditions */

		/* if (prBssInfo && prAdapter->fgIsP2PRegistered) */
		/* modify coding sytle to reduce indent */

		if (!prAdapter->fgIsP2PRegistered)
			return;

		if (prBssInfo && prBssInfo->fgIsNetActive &&
		    IS_BSS_ALIVE(prAdapter, prBssInfo)) {

			/* 4 <1.1> Validate Auth Frame
			 * by Auth Algorithm/Transation Seq
			 */
			if (WLAN_STATUS_SUCCESS ==
				authProcessRxAuthFrame(prAdapter,
					prSwRfb,
					prBssInfo,
					&u2StatusCode)) {

				if (u2StatusCode == STATUS_CODE_SUCCESSFUL) {
					DBGLOG(AAA, TRACE,
						"process RxAuth status success\n");
					/* 4 <1.2> Validate Auth Frame
					 * for Network Specific Conditions
					 */
					fgReplyAuth = p2pFuncValidateAuth(
						prAdapter,
						prBssInfo,
						prSwRfb,
						&prStaRec,
						&u2StatusCode);

#if CFG_SUPPORT_802_11W
					if (rsnKeyMgmtSae(
					      prBssInfo->u4RsnSelectedAKMSuite))
						break;
					if (prBssInfo->u4RsnSelectedAKMSuite ==
						RSN_AKM_SUITE_OWE)
						break;

					if (prAdapter->rWifiVar
						.fgSapAuthPolicy ==
						P2P_AUTH_POLICY_RESET)
						DBGLOG(P2P, INFO,
							"Ignore PMF check\n");
					else if (rsnCheckBipKeyInstalled(
						prAdapter,
						prStaRec)) {
						break;
					}
#endif
				} else if (authFloodingCheck(
						prAdapter,
						prBssInfo,
						prSwRfb) == FALSE) {
					return;
				} else {
					fgReplyAuth = TRUE;
				}
				break;
			}
		}
#endif /* CFG_ENABLE_WIFI_DIRECT */

		return;
	} while (FALSE);

	if (prStaRec) {
#if ((CFG_SUPPORT_BALANCE_MLRV2 == 1) || (CFG_SUPPORT_BALANCE_MLRP_ALR == 1))
		/* update MLR/ALR/MLRP capability */
		uint8_t ucRxMode;

		ucRxMode = nicRxGetRxModeValueFromRxv(prAdapter, prSwRfb);

		if (ucRxMode == TX_RATE_MODE_PLR) {
			prStaRec->ucMlrSupportBitmap |=
				(MLR_MODE_MLR_V1 | MLR_MODE_MLR_V2);
		} else if (ucRxMode == TX_RATE_MODE_ALR) {
			prStaRec->ucMlrSupportBitmap |= MLR_MODE_ALR;
		} else if (ucRxMode == TX_RATE_MODE_MLRP) {
			prStaRec->ucMlrSupportBitmap |= MLR_MODE_MLR_PLUS;
		}
#endif
		/* update RCPI */
		ASSERT(prSwRfb->prRxStatusGroup3);
		prStaRec->ucRCPI = nicRxGetRcpiValueFromRxv(
			prAdapter,
			RCPI_MODE_MAX,
			prSwRfb);
	}

	if (!fgReplyAuth && prStaRec) {
		cnmStaRecFree(prAdapter, prStaRec);
		return;
	}

	if (!prStaRec) {
		/* NOTE(Kevin): We should have STA_RECORD_T
		 * if the status code was successful
		 */
		ASSERT(!(u2StatusCode == STATUS_CODE_SUCCESSFUL));
		return;
	}

	/* 4 <3> Update STA_RECORD_T and
	 * reply Auth_2(Response to Auth_1) Frame
	 */
#if CFG_SUPPORT_802_11W
	if (rsnCheckBipKeyInstalled(prAdapter, prStaRec)) {
		/* do nothing */
	} else
#endif
	{
		if (u2StatusCode == STATUS_CODE_SUCCESSFUL) {
			if (prStaRec->eAuthAssocState
				!= AA_STATE_IDLE) {
				DBGLOG(AAA, WARN,
					"Prev AAState (%d) != IDLE.\n",
					prStaRec->eAuthAssocState);

				if (IS_BSS_AP(prAdapter, prBssInfo) &&
					prAuthFrame
					->u2AuthTransSeqNo ==
					AUTH_TRANSACTION_SEQ_1 &&
					p2pFuncAuthTimeCheck(prAdapter,
						prSwRfb,
						prStaRec)
					) {
					DBGLOG(AAA, WARN,
						"dup auth 1 got.\n",
					prStaRec->eAuthAssocState);
					return;
				}
			}

			prStaRec->eAuthAssocState =
				AAA_STATE_SEND_AUTH2;
		} else {
			prStaRec->eAuthAssocState = AA_STATE_IDLE;

			/* NOTE(Kevin): Change to STATE_1 */
			cnmStaRecChangeState(prAdapter,
				prStaRec, STA_STATE_1);
		}

		/* Update the record join time. */
		GET_CURRENT_SYSTIME(&prStaRec->rUpdateTime);

		/* Update Station Record - Status/Reason Code */
		prStaRec->u2StatusCode = u2StatusCode;

		prStaRec->ucAuthAlgNum = prAuthFrame->u2AuthAlgNum;
	}

	DBGLOG(AAA, INFO,
		"u4RsnSelectedAKMSuite=%x, algo=%d\n",
		prBssInfo->u4RsnSelectedAKMSuite,
		prStaRec->ucAuthAlgNum);

	if (rsnKeyMgmtSae(prBssInfo->u4RsnSelectedAKMSuite) ||
#if CFG_SUPPORT_PASN
		prStaRec->ucAuthAlgNum == AUTH_ALGORITHM_NUM_PASN ||
#endif
		prBssInfo->u4RsnSelectedAKMSuite == RSN_AKM_SUITE_OWE) {
		kalP2PIndicateRxMgmtFrame(prAdapter,
			prAdapter->prGlueInfo,
			prSwRfb,
			FALSE,
			(uint8_t)prBssInfo->u4PrivateData,
			(uint32_t)prBssInfo->ucLinkId);
		DBGLOG(AAA, INFO, "Forward RxAuth Seq: %d\n",
			prAuthFrame->u2AuthTransSeqNo);

#if CFG_SUPPORT_PASN
		if (prStaRec->ucAuthAlgNum == AUTH_ALGORITHM_NUM_PASN &&
			prAuthFrame->u2AuthTransSeqNo ==
				AUTH_TRANSACTION_SEQ_3) {
			DBGLOG(AAA, INFO, "Receive PASN AUTH 3\n");
			prStaRec->eAuthAssocState =
				SAA_STATE_EXTERNAL_AUTH;
			cnmTimerStopTimer(prAdapter,
				&prStaRec->rTxReqDoneOrRxRespTimer);

			cnmStaRecChangeState(prAdapter, prStaRec,
				STA_STATE_3);

			return;
		}
#endif
		if (prStaRec && prStaRec->fgIsInUse) {
			cnmTimerStopTimer(prAdapter,
				&prStaRec->rTxReqDoneOrRxRespTimer);

			cnmTimerInitTimer(prAdapter,
				&prStaRec->rTxReqDoneOrRxRespTimer,
				aaaFsmRunEventTxReqTimeOut,
				(uintptr_t) prStaRec);

			cnmTimerStartTimer(prAdapter,
				&prStaRec->rTxReqDoneOrRxRespTimer,
				TU_TO_MSEC(
				DOT11_RSNA_SAE_RETRANS_PERIOD_TU));
		}
		return;
	}

	/* NOTE: Ignore the return status for AAA */
	/* 4 <4> Reply  Auth */
	rStatus = authSendAuthFrame(prAdapter,
				prStaRec,
				prBssInfo->ucBssIndex,
				prSwRfb,
				AUTH_TRANSACTION_SEQ_2,
				u2StatusCode);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		if (prStaRec)
			cnmStaRecFree(prAdapter, prStaRec);
		DBGLOG(AAA, WARN, "Send Auth Fail!\n");
		return;
	}

	/*sta_rec might be removed
	 * when client list full, skip timer setting
	 */
	/*
	 * check if prStaRec valid as authSendAuthFrame may free
	 * StaRec when TX resource is not enough
	 */
	if (prStaRec && prStaRec->fgIsInUse) {
		cnmTimerStopTimer(prAdapter,
			&prStaRec->rTxReqDoneOrRxRespTimer);
		/*ToDo:Init Timer to check get
		 * Auth Txdone avoid sta_rec not clear
		 */
		cnmTimerInitTimer(prAdapter,
			&prStaRec->rTxReqDoneOrRxRespTimer,
			aaaFsmRunEventTxReqTimeOut,
			(uintptr_t) prStaRec);

		cnmTimerStartTimer(prAdapter,
			&prStaRec->rTxReqDoneOrRxRespTimer,
			TU_TO_MSEC(
				TX_AUTHENTICATION_RESPONSE_TIMEOUT_TU));
	}
}				/* end of aaaFsmRunEventRxAuth() */

/*---------------------------------------------------------------------------*/
/*!
 * @brief This function will process
 *    the Rx (Re)Association Request Frame and then
 *    trigger AAA FSM.
 *
 * @param[in] prAdapter          Pointer to the Adapter structure.
 * @param[in] prSwRfb            Pointer to the SW_RFB_T structure.
 *
 * @retval WLAN_STATUS_SUCCESS           Always return success
 */
/*---------------------------------------------------------------------------*/
uint32_t aaaFsmRunEventRxAssoc(struct ADAPTER *prAdapter,
		struct SW_RFB *prSwRfb)
{
	struct BSS_INFO *prBssInfo = NULL;
	struct STA_RECORD *prStaRec = (struct STA_RECORD *) NULL;
	uint16_t u2StatusCode = STATUS_CODE_SUCCESSFUL;
	uint16_t u2RxFrameCtrl;
	u_int8_t fgReplyAssocResp = FALSE;
	u_int8_t fgSendSAQ = FALSE;
	struct WLAN_ASSOC_REQ_FRAME *prAssocReqFrame =
			(struct WLAN_ASSOC_REQ_FRAME *) NULL;

	ASSERT(prAdapter);
	ASSERT(prSwRfb);

	do {
		prAssocReqFrame =
			(struct WLAN_ASSOC_REQ_FRAME *) prSwRfb->pvHeader;

		/* 4 <1> Check if we have the STA_RECORD_T
		 * for incoming Assoc Req
		 */
		prStaRec = cnmGetStaRecByIndex(prAdapter, prSwRfb->ucStaRecIdx);

		/* No Wtbl handling */
		if (!prStaRec) {
			secHandleNoWtbl(prAdapter, prSwRfb);
			prStaRec = prSwRfb->prStaRec;
		}

		/* We should have the corresponding Sta Record. */
		if ((!prStaRec) || (!prStaRec->fgIsInUse)) {
			/* Not to reply association response
			 * with failure code due to lack of STA_REC
			 */
			DBGLOG(AAA, TRACE,
				"get sta fail, wlan idx: %d, sta index: %d\n",
				prSwRfb->ucWlanIdx,
				prSwRfb->ucStaRecIdx);
			break;
		}

		u2RxFrameCtrl = prAssocReqFrame->u2FrameCtrl & MASK_FRAME_TYPE;
		DBGLOG(AAA, INFO,
			"Rx %sAssoc Req, SA: " MACSTR ", bssid: " MACSTR
			", sta idx: %d\n",
			u2RxFrameCtrl == MAC_FRAME_REASSOC_REQ ? "Re" : "",
			MAC2STR(prAssocReqFrame->aucSrcAddr),
			MAC2STR(prAssocReqFrame->aucBSSID),
			prSwRfb->ucStaRecIdx);

		if (!IS_CLIENT_STA(prStaRec)) {
			DBGLOG(AAA, ERROR,
				"error sta type, skip process rx assoc\n");
			cnmDumpStaRec(prAdapter, prSwRfb->ucStaRecIdx);
			break;
		}

		DBGLOG(AAA, TRACE,
			"RxAssoc enter ucStaState:%d, eAuthassocState:%d\n",
			prStaRec->ucStaState, prStaRec->eAuthAssocState);

		if (prStaRec->ucStaState == STA_STATE_3) {
			/* Do Reassocation */
		} else if ((prStaRec->ucStaState == STA_STATE_2) &&
			(prStaRec->eAuthAssocState == AAA_STATE_SEND_AUTH2)) {
			/* Normal case */
		} else {
			DBGLOG(AAA, WARN,
				"Previous AuthAssocState (%d) != SEND_AUTH2.\n",
				prStaRec->eAuthAssocState);

			/* Maybe Auth Response TX fail,
			 * but actually it success.
			 */
			cnmStaRecChangeState(prAdapter, prStaRec, STA_STATE_2);
		}

		/* update RCPI */
		ASSERT(prSwRfb->prRxStatusGroup3);
		prStaRec->ucRCPI =
			nicRxGetRcpiValueFromRxv(
				prAdapter, RCPI_MODE_MAX, prSwRfb);

		/* 4 <2> Check P2P network conditions */
#if CFG_ENABLE_WIFI_DIRECT
		if ((prAdapter->fgIsP2PRegistered) &&
		    (IS_STA_IN_P2P(prAdapter, prStaRec))) {

			prBssInfo =
				GET_BSS_INFO_BY_INDEX(prAdapter,
					prStaRec->ucBssIndex);

			if (prBssInfo && prBssInfo->fgIsNetActive &&
			    IS_BSS_ALIVE(prAdapter, prBssInfo)) {
				/* 4 <2.1> Validate Assoc Req Frame and
				 * get Status Code
				 */
				/* Check if for this BSSID */
				if (WLAN_STATUS_SUCCESS ==
				    assocProcessRxAssocReqFrame(prAdapter,
						prSwRfb, &u2StatusCode)) {

					if (u2StatusCode
						== STATUS_CODE_SUCCESSFUL) {
						/* 4 <2.2>
						 * Validate Assoc Req Frame
						 * for Network Specific
						 * Conditions
						 */
						fgReplyAssocResp =
						    p2pFuncValidateAssocReq(
								prAdapter,
								prSwRfb,
								(uint16_t *)
								&u2StatusCode);
					} else {
						fgReplyAssocResp = TRUE;
					}

					break;
				}
			}
		}
#endif /* CFG_ENABLE_WIFI_DIRECT */

		return WLAN_STATUS_SUCCESS;	/* To release the SW_RFB_T */
	} while (FALSE);

	/* 4 <4> Update STA_RECORD_T and reply Assoc Resp Frame */
	if (fgReplyAssocResp) {
		uint16_t u2IELength;
		uint8_t *pucIE;

		cnmTimerStopTimer(prAdapter,
			&prStaRec->rTxReqDoneOrRxRespTimer);

		if ((((struct WLAN_ASSOC_REQ_FRAME *)
			(prSwRfb->pvHeader))->u2FrameCtrl & MASK_FRAME_TYPE) ==
		    MAC_FRAME_REASSOC_REQ) {

			u2IELength = prSwRfb->u2PacketLen -
			    (uint16_t)
			    OFFSET_OF(struct WLAN_REASSOC_REQ_FRAME,
			    aucInfoElem[0]);

			pucIE = ((struct WLAN_REASSOC_REQ_FRAME *)
				(prSwRfb->pvHeader))->aucInfoElem;
		} else {
			u2IELength = prSwRfb->u2PacketLen -
				(uint16_t)
				OFFSET_OF(struct WLAN_ASSOC_REQ_FRAME,
				aucInfoElem[0]);

			pucIE = ((struct WLAN_ASSOC_REQ_FRAME *)
				(prSwRfb->pvHeader))->aucInfoElem;
		}

		/* 4 <4.1> Assign Association ID */
		if (u2StatusCode == STATUS_CODE_SUCCESSFUL) {

#if CFG_ENABLE_WIFI_DIRECT
			if ((prAdapter->fgIsP2PRegistered) &&
			    (IS_STA_IN_P2P(prAdapter, prStaRec))) {
				prBssInfo =
					GET_BSS_INFO_BY_INDEX(prAdapter,
						prStaRec->ucBssIndex);
				if (p2pRoleFsmRunEventAAAComplete(prAdapter,
					prStaRec, prBssInfo)
					== WLAN_STATUS_SUCCESS) {
					prStaRec->u2AssocId =
						prBssInfo->u2P2pAssocIdCounter;
					/* prStaRec->eAuthAssocState
					 * = AA_STATE_IDLE;
					 */
					/* NOTE(Kevin): for TX done */
					prStaRec->eAuthAssocState =
						AAA_STATE_SEND_ASSOC2;
					/* NOTE(Kevin):
					 * Method A:
					 * Change to STATE_3
					 * before handle TX Done
					 */
					/* cnmStaRecChangeState(prAdapter,
					 * prStaRec, STA_STATE_3);
					 */
				} else {
					/* Client List FULL. */
					u2StatusCode = STATUS_CODE_REQ_DECLINED;

					/* Invalid Association ID */
					prStaRec->u2AssocId = 0;

					/* If(Re)association fail,
					 * remove sta record and
					 * use class error to handle sta
					 */
					prStaRec->eAuthAssocState =
						AA_STATE_IDLE;

					/* NOTE(Kevin):
					 * Better to change state here,
					 * not at TX Done
					 */
					cnmStaRecChangeState(prAdapter,
						prStaRec, STA_STATE_2);
				}
			}
#endif
		} else {

#if CFG_SUPPORT_802_11W
			/* AP PMF */
			/* don't change state,
			 * just send assoc resp
			 * (NO need TX done, TIE + code30)
			 * and then SAQ
			 */
			if (u2StatusCode
				== STATUS_CODE_ASSOC_REJECTED_TEMPORARILY) {
				DBGLOG(AAA, INFO, "AP send SAQ\n");
				fgSendSAQ = TRUE;
			} else
#endif
			{
				/* Invalid Association ID */
				prStaRec->u2AssocId = 0;

				/* If (Re)association fail, remove sta record
				 * and use class error to handle sta
				 */
				prStaRec->eAuthAssocState = AA_STATE_IDLE;
				/* Remove from client list if it was previously
				 * associated
				 */
				if ((prStaRec->ucStaState > STA_STATE_1) &&
				     prAdapter->fgIsP2PRegistered &&
				     (IS_STA_IN_P2P(prAdapter, prStaRec))) {
					struct BSS_INFO *prBssInfo = NULL;

					prBssInfo = GET_BSS_INFO_BY_INDEX(
					    prAdapter,
					    prStaRec->ucBssIndex);
					if (prBssInfo) {
						DBGLOG(AAA, INFO,
						    "Remove client\n");
						bssRemoveClient(
						    prAdapter,
						    prBssInfo,
						    prStaRec);
					}
				}

				/* NOTE(Kevin):
				 * Better to change state here, not at TX Done
				 */
				cnmStaRecChangeState(prAdapter,
					prStaRec, STA_STATE_2);
			}
		}

		/* Update the record join time. */
		GET_CURRENT_SYSTIME(&prStaRec->rUpdateTime);

		/* Update Station Record - Status/Reason Code */
		prStaRec->u2StatusCode = u2StatusCode;

		/* NOTE: Ignore the return status for AAA */
		/* 4 <4.2> Reply  Assoc Resp */
		if (prBssInfo->u4RsnSelectedAKMSuite == RSN_AKM_SUITE_OWE) {
#if (CFG_OWE_ASSOC_IN_HOSTAPD == 1)
			kalP2PIndicateRxMgmtFrame(prAdapter,
				prAdapter->prGlueInfo,
				prSwRfb,
				FALSE,
				(uint8_t)prBssInfo->u4PrivateData,
				(uint32_t)prBssInfo->ucLinkId);
			DBGLOG(AAA, INFO, "[OWE] Forward RxAssoc\n");
#else
#if (CFG_SUPPORT_802_11BE_MLO == 1)
			struct MLD_BSS_INFO *prMldBss;
			struct MLD_STA_RECORD *prMldSta;
#endif /* CFG_SUPPORT_802_11BE_MLO */
			uint8_t aucPeerMldAddr[MAC_ADDR_LEN];
			uint32_t u4LinkId = MLD_LINK_ID_NONE;

			kalMemZero(aucPeerMldAddr, sizeof(aucPeerMldAddr));

#if (CFG_SUPPORT_802_11BE_MLO == 1)
			prMldSta = mldStarecGetByStarec(prAdapter, prStaRec);
			if (prMldSta) {
				prMldBss = mldBssGetByBss(prAdapter, prBssInfo);
				COPY_MAC_ADDR(aucPeerMldAddr,
					      prMldSta->aucPeerMldAddr);
				u4LinkId = prBssInfo->ucLinkId;
			}
#endif /* CFG_SUPPORT_802_11BE_MLO */
			kalP2PIndicateOweInfo(prAdapter,
					      prBssInfo->ucBssIndex,
					      prStaRec->aucMacAddr,
					      pucIE, u2IELength,
					      u4LinkId, aucPeerMldAddr);
#endif /* CFG_OWE_ASSOC_IN_HOSTAPD */
		} else {
			assocSendReAssocRespFrame(prAdapter, prStaRec);
		}

#if CFG_SUPPORT_802_11W
		/* AP PMF */
		if (fgSendSAQ) {
			/* if PMF connection, and return code 30, send SAQ */
			rsnApStartSaQuery(prAdapter, prStaRec);
		}
#endif

	}

	return WLAN_STATUS_SUCCESS;

}				/* end of aaaFsmRunEventRxAssoc() */

/*---------------------------------------------------------------------------*/
/*!
 * @brief This function will handle TxDone(Auth2/AssocReq) Event of AAA FSM.
 *
 * @param[in] prAdapter      Pointer to the Adapter structure.
 * @param[in] prMsduInfo     Pointer to the MSDU_INFO_T.
 * @param[in] rTxDoneStatus  Return TX status of the Auth1/Auth3/AssocReq frame.
 *
 * @retval WLAN_STATUS_SUCCESS
 */
/*---------------------------------------------------------------------------*/
uint32_t
aaaFsmRunEventTxDone(struct ADAPTER *prAdapter,
		struct MSDU_INFO *prMsduInfo,
		enum ENUM_TX_RESULT_CODE rTxDoneStatus)
{
	struct STA_RECORD *prStaRec;
	struct BSS_INFO *prBssInfo;

	ASSERT(prAdapter);
	ASSERT(prMsduInfo);


	DBGLOG(AAA, INFO,
		"bss=%u sta=%u widx=%u status=%d seq=%d\n",
		prMsduInfo->ucBssIndex,
		prMsduInfo->ucStaRecIndex,
		prMsduInfo->ucWlanIndex,
		rTxDoneStatus,
		prMsduInfo->ucTxSeqNum);

	prStaRec = cnmGetStaRecByIndex(prAdapter, prMsduInfo->ucStaRecIndex);

	/* For the case of replying ERROR STATUS CODE */
	if ((!prStaRec) || (!prStaRec->fgIsInUse))
		return WLAN_STATUS_SUCCESS;

	ASSERT(prStaRec->ucBssIndex <= prAdapter->ucSwBssIdNum);

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, prStaRec->ucBssIndex);
	if (!prBssInfo)
		return WLAN_STATUS_NOT_ACCEPTED;

	DBGLOG(AAA, TRACE, "TxDone ucStaState:%d, eAuthAssocState:%d\n",
		prStaRec->ucStaState, prStaRec->eAuthAssocState);

	switch (prStaRec->eAuthAssocState) {
	case AAA_STATE_SEND_AUTH2:
		/* Strictly check the outgoing frame is matched
		 * with current AA STATE
		 */
		if (authCheckTxAuthFrame(prAdapter,
			prMsduInfo, AUTH_TRANSACTION_SEQ_2)
			!= WLAN_STATUS_SUCCESS)
			break;

		cnmTimerStopTimer(prAdapter,
			&prStaRec->rTxReqDoneOrRxRespTimer);

#if CFG_SUPPORT_802_11W
		if (rsnCheckBipKeyInstalled(prAdapter, prStaRec))
			break;
#endif

		if (prStaRec->u2StatusCode == STATUS_CODE_SUCCESSFUL) {
			if (rTxDoneStatus == TX_RESULT_SUCCESS) {

				/* NOTE(Kevin):
				 * Change to STATE_2 at TX Done
				 */
				cnmStaRecChangeState(prAdapter,
					prStaRec, STA_STATE_2);
				/* Error handle if can not
				 * complete the ASSOC flow
				 */
				cnmTimerStartTimer(prAdapter,
					&prStaRec->rTxReqDoneOrRxRespTimer,
					TU_TO_MSEC(TX_ASSOCIATE_TIMEOUT_TU));
			} else {

				prStaRec->eAuthAssocState =
					AA_STATE_IDLE;

				/* NOTE(Kevin): Change to STATE_1 */
				cnmStaRecChangeState(prAdapter,
					prStaRec, STA_STATE_1);

#if CFG_ENABLE_WIFI_DIRECT
				if (prBssInfo->eNetworkType
					== NETWORK_TYPE_P2P)
					p2pRoleFsmRunEventAAATxFail(
						prAdapter,
						prStaRec, prBssInfo);
#endif /* CFG_ENABLE_WIFI_DIRECT */

#if CFG_AP_80211KVR_INTERFACE
				aaaMulAPAgentStaEventNotify(prStaRec,
					prBssInfo->aucBSSID,
					prStaRec->fgIsInUse);
#endif /* CFG_AP_80211KVR_INTERFACE */
			}

		}
		/* NOTE(Kevin): Ignore the TX Done Event of
		 * Auth Frame with Error Status Code
		 */

		break;

	case AAA_STATE_SEND_ASSOC2:
		{
			/* Strictly check the outgoing frame is matched
			 * with current SAA STATE
			 */
			if (assocCheckTxReAssocRespFrame(prAdapter,
				prMsduInfo) != WLAN_STATUS_SUCCESS)
				break;
			if (prBssInfo && !prBssInfo->fgIsApGoStarted) {
				DBGLOG(AAA, WARN, "Skip if APGO not started\n");
				break;
			}

			if (prStaRec->u2StatusCode == STATUS_CODE_SUCCESSFUL) {
				if (rTxDoneStatus == TX_RESULT_SUCCESS) {

					prStaRec->eAuthAssocState =
						AA_STATE_IDLE;

					/* NOTE(Kevin):
					 * Change to STATE_3 at TX Done
					 */
#if CFG_ENABLE_WIFI_DIRECT
					if (prBssInfo->eNetworkType
						== NETWORK_TYPE_P2P)
						p2pRoleFsmRunEventAAASuccess(
							prAdapter,
							prStaRec,
							prBssInfo,
							prMsduInfo);
#endif /* CFG_ENABLE_WIFI_DIRECT */
				} else {

					prStaRec->eAuthAssocState =
						AAA_STATE_SEND_AUTH2;

					/* NOTE(Kevin): Change to STATE_2 */
					cnmStaRecChangeState(prAdapter,
						prStaRec, STA_STATE_2);

#if CFG_ENABLE_WIFI_DIRECT
					if (prBssInfo->eNetworkType
						== NETWORK_TYPE_P2P)
						p2pRoleFsmRunEventAAATxFail(
							prAdapter,
							prStaRec,
							prBssInfo);
#endif /* CFG_ENABLE_WIFI_DIRECT */
				}
			}
			/* NOTE(Kevin): Ignore the TX Done Event of
			 * Auth Frame with Error Status Code
			 */
		}
		break;

	case AA_STATE_IDLE:
		/* 2013-08-27 frog:  Do nothing.
		 * Somtimes we may send Assoc Resp twice.
		 * (Rx Assoc Req before the first Assoc TX Done)
		 * The AssocState is changed to IDLE after first TX done.
		 * Free station record when IDLE is seriously wrong.
		 */
		/* 2017-01-12 Do nothing only when STA is in state 3 */
		/* Free the StaRec if found any unexpected status */
		if (prStaRec->ucStaState != STA_STATE_3) {
#if (CFG_SUPPORT_802_11BE_MLO == 1)
			struct MLD_STA_RECORD *prMldSta;
#endif

#if (CFG_SUPPORT_802_11BE_MLO == 1)
			prMldSta = mldStarecGetByStarec(prAdapter, prStaRec);
			if (prMldSta) {
				struct LINK *prStarecList;
				struct STA_RECORD *prCurrStarec, *prNextStarec;

				prStarecList = &prMldSta->rStarecList;
				LINK_FOR_EACH_ENTRY_SAFE(prCurrStarec,
							 prNextStarec,
							 prStarecList,
							 rLinkEntryMld,
							 struct STA_RECORD) {
					cnmStaRecFree(prAdapter, prCurrStarec);
				}
			} else
#endif
			{
				cnmStaRecFree(prAdapter, prStaRec);
			}
		}
		break;

	default:
		break;		/* Ignore other cases */
	}

	DBGLOG(AAA, TRACE, "TxDone end ucStaState:%d, eAuthAssocState:%d\n",
		prStaRec->ucStaState, prStaRec->eAuthAssocState);

	return WLAN_STATUS_SUCCESS;

}				/* end of aaaFsmRunEventTxDone() */

#if CFG_AP_80211KVR_INTERFACE
#if CFG_SUPPORT_TRAFFIC_REPORT && CFG_WIFI_SUPPORT_NOISE_HISTOGRAM
uint32_t aaaMulAPAgentChanNoiseControl(
	struct GLUE_INFO *prGlueInfo,
	bool fgIsChanNoiseEnable)
{
	uint8_t ucBand = ENUM_BAND_0;
	uint32_t u4BufLen = 0;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct CMD_RLM_AIRTIME_MON *cmd_traffic = NULL;
	struct CMD_NOISE_HISTOGRAM_REPORT *cmd_noise = NULL;

	/* traffic report and noise histogram */
	cmd_traffic =
		(struct CMD_RLM_AIRTIME_MON *)
		kalMemAlloc(sizeof(*cmd_traffic), VIR_MEM_TYPE);
	if (!cmd_traffic)
		goto error;
	cmd_noise =
		(struct CMD_NOISE_HISTOGRAM_REPORT *)
		kalMemAlloc(sizeof(*cmd_noise), VIR_MEM_TYPE);
	if (!cmd_noise)
		goto error;

	/* set traffic report enable/disable */
	memset(cmd_traffic, 0, sizeof(*cmd_traffic));
	cmd_traffic->u2Type = CMD_GET_REPORT_TYPE;
	cmd_traffic->u2Len = sizeof(*cmd_traffic);
	cmd_traffic->ucBand = ucBand;

	if (fgIsChanNoiseEnable) {
		prGlueInfo->prAdapter->u4IsKeepFullPwrBitmap |=
			KEEP_FULL_PWR_TRAFFIC_REPORT_BIT;
		cmd_traffic->ucAction = CMD_GET_REPORT_ENABLE;
	} else {
		prGlueInfo->prAdapter->u4IsKeepFullPwrBitmap &=
			~KEEP_FULL_PWR_TRAFFIC_REPORT_BIT;
		cmd_traffic->ucAction = CMD_GET_REPORT_DISABLE;
	}
	cmd_traffic->u2Type |= CMD_ADV_CONTROL_SET;

	rStatus = kalIoctl(prGlueInfo,
				wlanoidAdvCtrl,
				cmd_traffic,
				sizeof(*cmd_traffic),
				&u4BufLen);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%x)\r\n", rStatus);
		goto error;
	}

	/* set noise histogram enable/disable */
	memset(cmd_noise, 0, sizeof(*cmd_noise));
	cmd_noise->u2Type = CMD_NOISE_HISTOGRAM_TYPE;
	cmd_noise->u2Len = sizeof(*cmd_noise);

	if (fgIsChanNoiseEnable) {
		prGlueInfo->prAdapter->u4IsKeepFullPwrBitmap |=
			KEEP_FULL_PWR_NOISE_HISTOGRAM_BIT;
		cmd_noise->ucAction = CMD_NOISE_HISTOGRAM_ENABLE;
	} else {
		prGlueInfo->prAdapter->u4IsKeepFullPwrBitmap &=
			~KEEP_FULL_PWR_NOISE_HISTOGRAM_BIT;
		cmd_noise->ucAction = CMD_NOISE_HISTOGRAM_DISABLE;
	}
	cmd_noise->u2Type |= CMD_ADV_CONTROL_SET;

	rStatus = kalIoctl(prGlueInfo,
				wlanoidAdvCtrl,
				cmd_noise,
				sizeof(*cmd_noise),
				&u4BufLen);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%x)\r\n", rStatus);
		goto error;
	}

	rStatus = WLAN_STATUS_SUCCESS;
error:
	if (cmd_traffic)
		kalMemFree(cmd_traffic, VIR_MEM_TYPE, sizeof(*cmd_traffic));
	if (cmd_noise)
		kalMemFree(cmd_noise, VIR_MEM_TYPE, sizeof(*cmd_noise));

	return rStatus;

}

void aaaMulAPAgentChanNoiseInitWorkHandler(
	struct work_struct *work)
{
	struct GLUE_INFO *prGlueInfo;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;

	prGlueInfo = CONTAINER_OF(work, struct GLUE_INFO,
				  rChanNoiseControlWork);

	/* Disable traffic report and noise histogram */
	rStatus = aaaMulAPAgentChanNoiseControl(prGlueInfo, FALSE);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(AAA, ERROR,
			"Disable traffic report and nose histogram fail\n");
		goto error;
	}

	/* Enable traffic report and noise histogram */
	rStatus = aaaMulAPAgentChanNoiseControl(prGlueInfo, TRUE);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(AAA, ERROR,
			"Enable traffic report and nose histogram fail\n");
		goto error;
	}

error:
	if (!rStatus)
		schedule_delayed_work(&prGlueInfo->rChanNoiseGetInfoWork,
			MSEC_TO_JIFFIES(SAP_CHAN_NOISE_GET_INFO_PERIOD));
	else
		schedule_delayed_work(&prGlueInfo->rChanNoiseControlWork, 0);
}

void  aaaMulAPAgentChanNoiseCollectionWorkHandler(
	struct work_struct *work)
{
	struct GLUE_INFO *prGlueInfo;
	uint32_t u4BufLen = 0;
	uint8_t ucRoleIdx = 0;
	uint8_t ucBssIdx = 0;
	uint32_t u4SampleDuration = 0;
	uint32_t u4NoiseTotalCnt = 0;
	uint8_t ucBand = ENUM_BAND_0;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	struct BSS_INFO *prBssInfo = NULL;
	struct CMD_RLM_AIRTIME_MON *cmd_traffic = NULL;
	struct CMD_NOISE_HISTOGRAM_REPORT *cmd_noise = NULL;
	struct T_MULTI_AP_BSS_METRICS_RESP *sBssMetricsResp = NULL;
	int32_t i4Ret = 0;

	prGlueInfo = CONTAINER_OF(work, struct GLUE_INFO,
				  rChanNoiseGetInfoWork);

	cmd_traffic = (struct CMD_RLM_AIRTIME_MON *)
		kalMemAlloc(sizeof(*cmd_traffic), VIR_MEM_TYPE);
	if (!cmd_traffic)
		goto error;
	cmd_noise = (struct CMD_NOISE_HISTOGRAM_REPORT *)
		kalMemAlloc(sizeof(*cmd_noise), VIR_MEM_TYPE);
	if (!cmd_noise)
		goto error;

	/* get Bss Index from ndev */
	if (mtk_Netdev_To_RoleIdx(prGlueInfo,
			kalGetP2pNetHdl(prGlueInfo, 1, FALSE),
			&ucRoleIdx) != 0)
		goto error;
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter,
			ucRoleIdx, &ucBssIdx) != WLAN_STATUS_SUCCESS)
		goto error;
	DBGLOG(REQ, TRACE, "ucRoleIdx = %d\n", ucRoleIdx);
	prBssInfo = GET_BSS_INFO_BY_INDEX(prGlueInfo->prAdapter, ucBssIdx);
	if (!prBssInfo) {
		DBGLOG(REQ, WARN, "bss is not active\n");
		goto error;
	}

	/* get traffic report */
	memset(cmd_traffic, 0, sizeof(*cmd_traffic));
	cmd_traffic->u2Type = CMD_GET_REPORT_TYPE;
	cmd_traffic->u2Len = sizeof(*cmd_traffic);
	cmd_traffic->ucBand = ucBand;
	cmd_traffic->ucAction = CMD_GET_REPORT_GET;

	rStatus = kalIoctl(prGlueInfo,
		wlanoidAdvCtrl,
		cmd_traffic,
		sizeof(*cmd_traffic),
		&u4BufLen);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%x)\r\n", rStatus);
		goto error;
	}

	u4SampleDuration = cmd_traffic->u4FetchEd - cmd_traffic->u4FetchSt;
	if (!u4SampleDuration)
		u4SampleDuration = 255;

	prBssInfo->u4ChanUtil = cmd_traffic->u4ChBusy
		/ (u4SampleDuration / 255);

	DBGLOG(AAA, TRACE,
		"[Traffic Report] u4ChBusy = %d Duration = %d\n",
		cmd_traffic->u4ChBusy,
		cmd_traffic->u4FetchEd - cmd_traffic->u4FetchSt);

	/* get noise histogram */
	memset(cmd_noise, 0, sizeof(*cmd_noise));
	cmd_noise->u2Type = CMD_NOISE_HISTOGRAM_TYPE;
	cmd_noise->u2Len = sizeof(*cmd_noise);
	cmd_noise->ucAction = CMD_NOISE_HISTOGRAM_GET;

	rStatus = kalIoctl(prGlueInfo,
		wlanoidAdvCtrl,
		cmd_noise,
		sizeof(*cmd_noise),
		&u4BufLen);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%x)\r\n", rStatus);
		goto error;
	}

	u4NoiseTotalCnt =
		cmd_noise->u4IPI0 + cmd_noise->u4IPI1
		+ cmd_noise->u4IPI2 + cmd_noise->u4IPI3
		+ cmd_noise->u4IPI4 + cmd_noise->u4IPI5
		+ cmd_noise->u4IPI6 + cmd_noise->u4IPI7
		+ cmd_noise->u4IPI8 + cmd_noise->u4IPI9
		+ cmd_noise->u4IPI10;
	if (!u4NoiseTotalCnt)
		u4NoiseTotalCnt = 1;

	prBssInfo->i4NoiseHistogram =
		((cmd_noise->u4IPI0 * (95) + cmd_noise->u4IPI1 * (90) +
		cmd_noise->u4IPI2 * (87) + cmd_noise->u4IPI3 * (84) +
		cmd_noise->u4IPI4 * (81) + cmd_noise->u4IPI5 * (77) +
		cmd_noise->u4IPI6 * (72) + cmd_noise->u4IPI7 * (67) +
		cmd_noise->u4IPI8 * (62) + cmd_noise->u4IPI9 * (57) +
		cmd_noise->u4IPI10 * (55)) / u4NoiseTotalCnt) * (-1);

	DBGLOG(AAA, TRACE,
		"[Noise Histogram] u4NoiseTotalCnt  = %d i4NoiseHistogram  = %d\n",
		u4NoiseTotalCnt, prBssInfo->i4NoiseHistogram);

	sBssMetricsResp = (struct T_MULTI_AP_BSS_METRICS_RESP *)
			kalMemAlloc(sizeof(struct T_MULTI_AP_BSS_METRICS_RESP),
			VIR_MEM_TYPE);
	if (sBssMetricsResp == NULL) {
		DBGLOG(INIT, ERROR, "alloc memory fail\n");
		goto error;
	}

	/* 1. BSS Measurement */
	/* Interface Index */
	i4Ret = kalGetMulAPIfIdx(prGlueInfo, 1,
				&sBssMetricsResp->uIfIndex);

	if (i4Ret != 1)
		DBGLOG(P2P, WARN, "read sap index fail: %d\n", i4Ret);

	COPY_MAC_ADDR(sBssMetricsResp->mBssid, prBssInfo->aucBSSID);
	sBssMetricsResp->u8Channel = prBssInfo->ucPrimaryChannel;
	sBssMetricsResp->u16AssocStaNum =
		bssGetClientCount(prGlueInfo->prAdapter, prBssInfo);
	sBssMetricsResp->u8ChanUtil = prBssInfo->u4ChanUtil;
	sBssMetricsResp->iChanNoise = prBssInfo->i4NoiseHistogram;

	DBGLOG(REQ, TRACE,
		"[SAP_Test] uIfIndex = %u mBssid = " MACSTR
		" u8Channel = %d u16AssocStaNum = %d u8ChanUtil = %d iChanNoise = %d",
		sBssMetricsResp->uIfIndex,
		MAC2STR(sBssMetricsResp->mBssid),
		sBssMetricsResp->u8Channel,
		sBssMetricsResp->u16AssocStaNum,
		sBssMetricsResp->u8ChanUtil,
		sBssMetricsResp->iChanNoise);

	i4Ret = MulAPAgentMontorSendMsg(EV_WLAN_MULTIAP_BSS_METRICS_RESPONSE,
		sBssMetricsResp, sizeof(*sBssMetricsResp));
	if (i4Ret < 0)
		DBGLOG(AAA, ERROR,
			"EV_WLAN_MULTIAP_BSS_METRICS_RESPONSE nl send msg failed!\n");

	kalMemFree(sBssMetricsResp, VIR_MEM_TYPE, sizeof(*sBssMetricsResp));

error:
	if (cmd_traffic)
		kalMemFree(cmd_traffic, VIR_MEM_TYPE, sizeof(*cmd_traffic));
	if (cmd_noise)
		kalMemFree(cmd_noise, VIR_MEM_TYPE, sizeof(*cmd_noise));

	aaaMulAPAgentChanNoiseControl(prGlueInfo, FALSE);
}
#endif /* #if CFG_SUPPORT_TRAFFIC_REPORT && CFG_WIFI_SUPPORT_NOISE_HISTOGRAM */

void aaaMulAPAgentStaEventNotify(
	struct STA_RECORD *prStaRec, unsigned char *pucAddr,
	unsigned char fgIsConnected)
{
	int32_t i4Ret = 0;
	struct T_MULTI_AP_STA_EVENT_NOTIFY *prStaEventNotify;

	/* STA Event notification */
	/* Multi-AP_Specification_v1.0 17.2.19 */
	if (prStaRec->u2AssocReqIeLen
		+ OFFSET_OF(struct T_MULTI_AP_STA_EVENT_NOTIFY, u8Cap)
		> sizeof(struct T_MULTI_AP_STA_EVENT_NOTIFY)) {
		DBGLOG(AAA, ERROR,
			"IE too large %d %d\n",
			prStaRec->u2AssocReqIeLen,
			sizeof(struct T_MULTI_AP_STA_EVENT_NOTIFY));
		return;
	}

	prStaEventNotify = kalMemAlloc(sizeof(*prStaEventNotify), VIR_MEM_TYPE);
	if (!prStaEventNotify) {
		DBGLOG(AAA, ERROR, "mem alloc fail\n");
		return;
	}

	COPY_MAC_ADDR(prStaEventNotify->mStaMac, prStaRec->aucMacAddr);
	COPY_MAC_ADDR(prStaEventNotify->mBssid, pucAddr);
	prStaEventNotify->u8Status = fgIsConnected;
	prStaEventNotify->uCapLen = 1 + 2 + 2 + prStaRec->u2AssocReqIeLen;
	prStaEventNotify->u8Cap[0] = 0; /* 0:Success 1:Fail */
	WLAN_SET_FIELD_16(prStaEventNotify->u8Cap + 1, prStaRec->u2CapInfo);
	WLAN_SET_FIELD_16(prStaEventNotify->u8Cap + 3,
		prStaRec->u2ListenInterval);
	if (prStaRec->u2AssocReqIeLen <= (STA_CAP_LEN_MAX - 5))
		kalMemCopy(prStaEventNotify->u8Cap + 5,
			prStaRec->pucAssocReqIe,
			prStaRec->u2AssocReqIeLen);
	else {
		prStaEventNotify->uCapLen = 6;
		prStaEventNotify->u8Cap[0] = 1;
	}

	DBGLOG(AAA, TRACE,
		"[SAP_Test] mStaMac=" MACSTR " mBssid=" MACSTR
		" u8Status=%d uCapLen=%d\n",
		MAC2STR(prStaEventNotify->mStaMac),
		MAC2STR(prStaEventNotify->mBssid),
		prStaEventNotify->u8Status,
		prStaEventNotify->uCapLen);
	DBGLOG_MEM8(AAA, LOUD,
		prStaEventNotify,
		offsetof(struct T_MULTI_AP_STA_EVENT_NOTIFY, u8Cap) + 5);
	DBGLOG_MEM8(AAA, LOUD,
		prStaEventNotify->u8Cap, prStaEventNotify->uCapLen);

	i4Ret = MulAPAgentMontorSendMsg(EV_WLAN_MULTIAP_STA_TOPOLOGY_NOTIFY,
		prStaEventNotify, sizeof(*prStaEventNotify));
	if (i4Ret < 0)
		DBGLOG(AAA, ERROR,
			"EV_WLAN_MULTIAP_STA_TOPOLOGY_NOTIFY nl send msg failed!\n");

	kalMemFree(prStaEventNotify, VIR_MEM_TYPE, sizeof(*prStaEventNotify));
}

void aaaMulAPAgentUnassocStaMeasureTimeout(
	struct ADAPTER *prAdapter, uintptr_t ulParamPtr)
{
	int32_t i4Ret = 0;
	uint8_t ucIndex = 0;
	struct BSS_INFO *prBssInfo = NULL;
	struct GLUE_INFO *prGlueInfo = NULL;
	uint8_t aucZeroMacAddr[] = NULL_MAC_ADDR;
	struct T_MULTI_AP_STA_UNASSOC_METRICS_RESP
		*sStaUnAssocMetricsResp = NULL;

	prGlueInfo = prAdapter->prGlueInfo;

	prBssInfo = (struct BSS_INFO *) ulParamPtr;
	if (!prBssInfo) {
		DBGLOG(REQ, WARN, "bss is not active\n");
		return;
	}

	sStaUnAssocMetricsResp =
		kalMemAlloc(sizeof(*sStaUnAssocMetricsResp), VIR_MEM_TYPE);
	if (!sStaUnAssocMetricsResp) {
		DBGLOG(INIT, ERROR, "mem alloc fail\n");
		return;
	}
	kalMemZero(sStaUnAssocMetricsResp,
		sizeof(struct T_MULTI_AP_STA_UNASSOC_METRICS_RESP));

	/* Interface Index */
	i4Ret = kalGetMulAPIfIdx(prGlueInfo, 1,
				&sStaUnAssocMetricsResp->uIfIndex);

	if (i4Ret != 1)
		DBGLOG(P2P, WARN, "read sap index fail: %d\n", i4Ret);

	COPY_MAC_ADDR(sStaUnAssocMetricsResp->mBssid, prBssInfo->aucBSSID);
	kalMemCopy(sStaUnAssocMetricsResp->tMetrics,
		prBssInfo->arUnAssocSTA,
		sizeof(struct T_MULTI_AP_STA_UNASSOC_METRICS)
		* SAP_UNASSOC_METRICS_STA_MAX);

	for (ucIndex = 0; ucIndex < SAP_UNASSOC_METRICS_STA_MAX; ucIndex++) {
		if (EQUAL_MAC_ADDR(aucZeroMacAddr,
			sStaUnAssocMetricsResp->tMetrics[ucIndex].mStaMac))
			continue;

		sStaUnAssocMetricsResp->u8StaNum++;
		if (sStaUnAssocMetricsResp->tMetrics[ucIndex].uTime != 0)
			sStaUnAssocMetricsResp->tMetrics[ucIndex].uTime =
				kalGetTimeTick()
				- sStaUnAssocMetricsResp
				->tMetrics[ucIndex].uTime;
	}

	for (ucIndex = 0; ucIndex < SAP_UNASSOC_METRICS_STA_MAX; ucIndex++) {
		DBGLOG(REQ, TRACE,
			"[SAP_Test] [Report] arUnAssocSTA[%d]="MACSTR
			",time=%u, RSSI=%d, ch=%d\n",
			ucIndex,
			MAC2STR(sStaUnAssocMetricsResp
				->tMetrics[ucIndex].mStaMac),
			sStaUnAssocMetricsResp->tMetrics[ucIndex].uTime,
			sStaUnAssocMetricsResp->tMetrics[ucIndex].iRssi,
			sStaUnAssocMetricsResp->tMetrics[ucIndex].u8Channel);
	}
	DBGLOG(REQ, TRACE,
		"[SAP_Test] uIfIndex = %u mBssid =" MACSTR
		" u8StaNum = %u",
		sStaUnAssocMetricsResp->uIfIndex,
		MAC2STR(sStaUnAssocMetricsResp->mBssid),
		sStaUnAssocMetricsResp->u8StaNum);

	i4Ret = MulAPAgentMontorSendMsg(
		EV_WLAN_MULTIAP_UNASSOC_STA_METRICS_RESPONSE,
		sStaUnAssocMetricsResp, sizeof(*sStaUnAssocMetricsResp));
	if (i4Ret < 0)
		DBGLOG(AAA, ERROR,
			"EV_WLAN_MULTIAP_UNASSOC_STA_METRICS_RESPONSE nl send msg failed!\n");

	kalMemFree(sStaUnAssocMetricsResp,
		VIR_MEM_TYPE,
		sizeof(struct T_MULTI_AP_STA_UNASSOC_METRICS_RESP));
}
#endif /* CFG_AP_80211KVR_INTERFACE */
#endif /* CFG_SUPPORT_AAA */

