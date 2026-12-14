// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#include "precomp.h"
#include "nan_mlr.h"

#if (CFG_SUPPORT_NAN_OVER_MLR == 1)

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

/*******************************************************************************
 *                   F U N C T I O N   D E C L A R A T I O N S
 *******************************************************************************
 */

/*******************************************************************************
 *                              F U N C T I O N S
 *******************************************************************************
 */

/*----------------------------------------------------------------------------*/
/*!
 * \brief Incoming frame handlers for NAN Action Frame - Data Request/
 * Data Response/Data Confirm/Data KeyInstall/Data Termination
 *
 * \param[in]
 *
 * \return Status
 */
/*----------------------------------------------------------------------------*/
void nanMlrUpdatePeerSchDescFromRxDp(struct ADAPTER *prAdapter,
	struct SW_RFB *prSwRfb,
	struct _NAN_ACTION_FRAME_T *prNaf,
	struct _NAN_NDL_INSTANCE_T *prNDL,
	struct _NAN_NDP_INSTANCE_T *prNDP)
{
	struct _NAN_PEER_SCH_DESC_T *prPeerSchDesc = NULL;
	uint8_t ucRxMode;
	uint8_t ucRxRcpi;

	if (prNaf == NULL || prNDL == NULL || prNDP == NULL) {
		DBGLOG(NAN, WARN, "NANMLR prNaf, prNDL or prNDP is NULL\n");
		return;
	}

	DBGLOG(NAN, TRACE, "NANMLR NDP=%d\n",
		NAN_MLR_POLICY_IS_SUPPORT(prAdapter, NAN_MLR_POLICY_NDP));
	if (NAN_MLR_POLICY_IS_SUPPORT(prAdapter, NAN_MLR_POLICY_NDP)) {
		ucRxMode = nicRxGetRxModeValueFromRxv(prAdapter, prSwRfb);
		ucRxRcpi = nicRxGetRcpiValueFromRxv(prAdapter, RCPI_MODE_WF0,
			prSwRfb);
		prPeerSchDesc = nanSchedSearchPeerSchDescByNmi(
				prAdapter, prNaf->aucSrcAddr);
		if (prPeerSchDesc != NULL) {
			DBGLOG(NAN, DEBUG,
				"NANMLR: Fill prPeerSchDesc->ucNanMlrCap=0x%02x->0x%02x(from NDL=%p) and ucRCPI=%d->%d(by NDP action=%d) ucRxMode=%d\n",
				prPeerSchDesc->ucNanMlrCap,
				prNDL->ucNanLRBitMap,
				prNDL,
				prPeerSchDesc->ucRcpi,
				ucRxRcpi,
				prNaf->ucOUISubtype,
				ucRxMode);
			prPeerSchDesc->ucNanMlrCap = prNDL->ucNanLRBitMap;
			prPeerSchDesc->ucRcpi = ucRxRcpi;
		} else
			DBGLOG(NAN, DEBUG,
				"NANMLR prNDL->ucNanLRBitMap=0x%02x(prNDL=%p) ucRCPI=%d(by NDP action=%d) ucRxMode=%d, Cannot find peer schedule desc\n",
				prNDL->ucNanLRBitMap, prNDL, ucRxRcpi,
				prNaf->ucOUISubtype, ucRxMode);
	}
}

void nanMlrTxNafGetRateCode(struct ADAPTER *prAdapter,
	struct BSS_INFO *prBssInfo,
	struct MSDU_INFO *prMsduInfo,
	uint16_t *pu2RateCode)
{
	struct WIFI_VAR *prWifiVar = &prAdapter->rWifiVar;
	struct STA_RECORD *prStaRec = NULL;

	if (prAdapter == NULL || prBssInfo == NULL
		|| prMsduInfo == NULL) {
		DBGLOG(NAN, WARN, "NANMLR Any parameter is NULL\n");
		return;
	}

	DBGLOG(NAN, TRACE, "NANMLR NDP=%d NAN=%d MGMT=%d\n",
		NAN_MLR_POLICY_IS_SUPPORT(prAdapter, NAN_MLR_POLICY_NDP),
		prBssInfo->eCurrentOPMode == OP_MODE_NAN,
		prMsduInfo->ucPacketType == TX_PACKET_TYPE_MGMT);

	if (NAN_MLR_POLICY_IS_SUPPORT(prAdapter, NAN_MLR_POLICY_NDP)
		&& prBssInfo->eCurrentOPMode == OP_MODE_NAN
		&& prMsduInfo->ucPacketType == TX_PACKET_TYPE_MGMT) {
		struct _NAN_ACTION_FRAME_T *prNaf;

		prNaf = (struct _NAN_ACTION_FRAME_T *)prMsduInfo->prPacket;
		if (prNaf
			&& prNaf->ucAction == ACTION_PUBLIC_VENDOR_SPECIFIC
			&& prNaf->ucOUItype == VENDOR_OUI_TYPE_NAN_NAF
			&& prNaf->ucOUISubtype >= NAN_ACTION_DATA_PATH_REQUEST
			&& prNaf->ucOUISubtype
				<= NAN_ACTION_SCHEDULE_UPDATE_NOTIFICATION) {
			struct _NAN_PEER_SCH_DESC_T *prPeerSchDesc = NULL;

			prPeerSchDesc = nanSchedSearchPeerSchDescByNmi(
					prAdapter, prNaf->aucDestAddr);

			if (prPeerSchDesc != NULL) {
				if (MLR_BIT_V1_V2_SUPPORT(
					prPeerSchDesc->ucNanMlrCap)
					&& prPeerSchDesc->ucRcpi
					< prWifiVar->ucNanMlrLrRcpiThr)
					*pu2RateCode = RATE_MLR_1_5M;

				DBGLOG(NAN, DEBUG,
					"NANMLR prNaf->aucDestAddr=" MACSTR
					", TxNaf action=%d w/ RateCode=0x%02x, ucNanMlrCap=0x%02x, ucRcpi=%d(vs. %d)\n",
					MAC2STR(prNaf->aucDestAddr),
					prNaf->ucOUISubtype,
					*pu2RateCode,
					prPeerSchDesc->ucNanMlrCap,
					prPeerSchDesc->ucRcpi,
					prWifiVar->ucNanMlrLrRcpiThr);

			} else
				DBGLOG(NAN, DEBUG,
					"NANMLR prNaf->aucDestAddr=" MACSTR
					", TxNaf action=%d w/ RateCode=0x%02x, Cannot find peer schedule desc\n",
					MAC2STR(prNaf->aucDestAddr),
					prNaf->ucOUISubtype,
					*pu2RateCode);

			prStaRec = cnmGetStaRecByIndex(prAdapter,
				prMsduInfo->ucStaRecIndex);
			if (prStaRec != NULL) {
				DBGLOG(NAN, DEBUG,
					"NANMLR prNaf->aucDestAddr=" MACSTR
					", TxNaf action=%d prStaRec->ucRCPI=%d, prStaRec->ucMlrSupportBitmap=0x%02x\n",
					MAC2STR(prNaf->aucDestAddr),
					prNaf->ucOUISubtype,
					prStaRec->ucRCPI,
					prStaRec->ucMlrSupportBitmap);
			}
		}
	}
}

void nanMlrVendorSpecificAttrHandler(struct ADAPTER *prAdapter,
	enum _NAN_ACTION_T eNanAction,
	struct _NAN_ATTR_VENDOR_SPECIFIC_T *prAttrVendorSpecific,
	struct _NAN_NDL_INSTANCE_T *prNDL)
{
	uint8_t aucMtkOui[] = VENDOR_OUI_MTK;

	DBGLOG(NAN, DEBUG,
		"NANMLR Rx NDP[action=%d] w/ Vendor Specific IsMtkOui=%d MtkOuiType=%d\n",
		eNanAction,
		!kalMemCmp(prAttrVendorSpecific->aucOui, aucMtkOui,
			sizeof(aucMtkOui)),
		prAttrVendorSpecific->ucVendorSpecificOuiType);

	if (NAN_MLR_POLICY_IS_SUPPORT(prAdapter, NAN_MLR_POLICY_NDP)
		&& (eNanAction >= NAN_ACTION_DATA_PATH_REQUEST
			&& eNanAction <= NAN_ACTION_DATA_PATH_TERMINATION)
		&& !kalMemCmp(prAttrVendorSpecific->aucOui, aucMtkOui, 3)
		&& prAttrVendorSpecific->ucVendorSpecificOuiType
			== MTK_OUI_ID_MLR
		&& prNDL) {
		DBGLOG(NAN, DEBUG,
			"NANMLR Fill prNDL->ucNanLRBitMap=0x%02x->0x%02x(prNDL=%p eNDLRole=%d) due to Rx NDP[action=%d] w/ Vendor Specific\n",
			prNDL->ucNanLRBitMap,
			prAttrVendorSpecific->aucVendorSpecificOuiData[2],
			prNDL,
			prNDL->eNDLRole,
			eNanAction);
		prNDL->ucNanLRBitMap =
			prAttrVendorSpecific->aucVendorSpecificOuiData[2];
	}
}

uint32_t nanMlrGetVendorMlrCapAttr(struct ADAPTER *prAdapter,
			       uint8_t **ppucVendorAttr,
			       uint32_t *pu4VendorAttrLength)
{
	uint8_t aucMtkOui[] = VENDOR_OUI_MTK;
	struct _NAN_ATTR_VENDOR_SPECIFIC_T *prAttrVendor;
	struct IE_MTK_MLR *prMLR;
	uint8_t *pucPos;
	uint8_t *pucNanIEBuffer = nanGetNanIEBuffer();

	prAttrVendor =
		(struct _NAN_ATTR_VENDOR_SPECIFIC_T *)
		pucNanIEBuffer;
	kalMemZero(pucNanIEBuffer, NAN_IE_BUF_MAX_SIZE);

	prAttrVendor->ucAttrId = NAN_ATTR_ID_VENDOR_SPECIFIC;
	prAttrVendor->u2Length = 9;
	kalMemCopy(prAttrVendor->aucOui, aucMtkOui, sizeof(aucMtkOui));
	prAttrVendor->ucVendorSpecificOuiType = MTK_OUI_ID_MLR; /* MLR type */
	prAttrVendor->u2SubAttrLength = sizeof(struct IE_MTK_MLR);
	pucPos = prAttrVendor->aucVendorSpecificOuiData;

	prMLR = (struct IE_MTK_MLR *)pucPos;
	kalMemZero(prMLR, sizeof(struct IE_MTK_MLR));
	prMLR->ucId = MTK_OUI_ID_MLR; /* MLR type */
	prMLR->ucLength = sizeof(struct IE_MTK_MLR) - 2; /* MLR length */
	prMLR->ucLRBitMap =	(uint8_t) (prAdapter->u4MlrSupportBitmap);

	DBGLOG(NAN, TRACE,
		"NANMLR Id:%d, Length:%d LRBitmap: 0x%02x\n",
		prMLR->ucId,
		prMLR->ucLength,
		prMLR->ucLRBitMap);

	pucPos += sizeof(struct IE_MTK_MLR);

	if (ppucVendorAttr)
		*ppucVendorAttr = pucNanIEBuffer;
	if (pu4VendorAttrLength)
		*pu4VendorAttrLength = (pucPos - pucNanIEBuffer);

	return WLAN_STATUS_SUCCESS;
}


/*----------------------------------------------------------------------------*/
/*!
 * \brief            NAN Attribute Length Estimation - Vendor
 *
 * \param[in]
 *
 * \return Status
 */
/*----------------------------------------------------------------------------*/
uint16_t
nanMlrVendorMlrCapAttrLength(struct ADAPTER *prAdapter,
			      struct _NAN_NDL_INSTANCE_T *prNDL,
			      struct _NAN_NDP_INSTANCE_T *prNDP)
{
	uint8_t *pucVendorAttr = NULL;
	uint32_t u4VendorAttrLength = 0;

#if (ENABLE_NDP_UT_LOG == 1)
	TRACE_FUNC(NAN, TRACE, "NANMLR [%s] Enter\n");
#endif

	if (!prAdapter) {
		DBGLOG(NAN, ERROR, "NANMLR prAdapter error\n");
		return 0;
	}

	if ((prNDL == NULL) || (prNDP == NULL)) {
		DBGLOG(NAN, ERROR, "NANMLR prNDL or prNDP is NULL\n");
		return 0;
	}

	if (!NAN_MLR_POLICY_IS_SUPPORT(prAdapter, NAN_MLR_POLICY_CAP)) {
		DBGLOG(NAN, TRACE,
			"NANMLR NAN_MLR_POLICY_CAP is not enabled\n");
		return 0;
	}

	nanMlrGetVendorMlrCapAttr(prAdapter, &pucVendorAttr,
				     &u4VendorAttrLength);

	return u4VendorAttrLength;
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief            NAN Attribute Length Generation - Vendor
 *
 * \param[in]
 *
 * \return Status
 */
/*----------------------------------------------------------------------------*/
void
nanMlrVendorMlrCapAttrAppend(struct ADAPTER *prAdapter,
			      struct MSDU_INFO *prMsduInfo,
			      struct _NAN_NDL_INSTANCE_T *prNDL,
			      struct _NAN_NDP_INSTANCE_T *prNDP)
{
	uint8_t *pucVendorAttr = NULL;
	uint32_t u4VendorAttrLength = 0;

#if (ENABLE_NDP_UT_LOG == 1)
	TRACE_FUNC(NAN, DEBUG, "NANMLR [%s] Enter\n");
#endif

	if (!prAdapter) {
		DBGLOG(NAN, ERROR, "NANMLR prAdapter error\n");
		return;
	}

	if ((prNDL == NULL) || (prNDP == NULL)) {
		DBGLOG(NAN, ERROR, "NANMLR prNDL or prNDP is NULL\n");
		return;
	}

	if (!NAN_MLR_POLICY_IS_SUPPORT(prAdapter, NAN_MLR_POLICY_CAP)) {
		DBGLOG(NAN, TRACE,
			"NANMLR NAN_MLR_POLICY_CAP is not enabled\n");
		return;
	}

	nanMlrGetVendorMlrCapAttr(prAdapter, &pucVendorAttr,
				     &u4VendorAttrLength);

	if ((pucVendorAttr != NULL) && (u4VendorAttrLength != 0)) {
		kalMemCopy(((uint8_t *)prMsduInfo->prPacket) +
				   prMsduInfo->u2FrameLength,
			   pucVendorAttr, u4VendorAttrLength);
		prMsduInfo->u2FrameLength += u4VendorAttrLength;
	}
}

uint8_t
nanMlrGetPeerMlrCap(struct ADAPTER *prAdapter, uint8_t *pucNmiAddr)
{
	struct _NAN_PEER_SCH_DESC_T *prPeerSchDesc;
	uint8_t ucNanMlrCap = 0x00;

	do {
		prPeerSchDesc =
			nanSchedSearchPeerSchDescByNmi(prAdapter, pucNmiAddr);
		if (prPeerSchDesc == NULL) {
			DBGLOG(NAN, DEBUG,
				"NANMLR Cannot find peer schedule desc\n");
			break;
		}
		ucNanMlrCap = prPeerSchDesc->ucNanMlrCap;
	} while (FALSE);

	DBGLOG(NAN, TRACE, "NANMLR ucNanMlrCap 0x%02x\n", ucNanMlrCap);
	return ucNanMlrCap;
}

uint8_t
nanMlrGetPeerRcpi(struct ADAPTER *prAdapter, uint8_t *pucNmiAddr)
{
	struct _NAN_PEER_SCH_DESC_T *prPeerSchDesc = NULL;
	uint8_t ucRcpi = RCPI_HIGH_BOUND;

	do {
		prPeerSchDesc =
			nanSchedSearchPeerSchDescByNmi(prAdapter, pucNmiAddr);
		if (prPeerSchDesc == NULL) {
			DBGLOG(NAN, DEBUG,
				"NANMLR Cannot find peer schedule desc\n");
			break;
		}
		ucRcpi = prPeerSchDesc->ucRcpi;
	} while (FALSE);

	DBGLOG(NAN, TRACE, "NANMLR ucRcpi=%d\n", ucRcpi);
	return ucRcpi;
}

uint32_t
nanMlrUpdatePeerMlrCapRcpi(struct ADAPTER *prAdapter,
	uint8_t *pucNmiAddr,
	uint8_t *pucVendorSpecificAttr,
	uint8_t ucRcpi)
{
	struct _NAN_ATTR_VENDOR_SPECIFIC_T *prAttrVendorSpecific;
	uint32_t rRetStatus = WLAN_STATUS_SUCCESS;
	struct _NAN_PEER_SCH_DESC_T *prPeerSchDesc;
	uint8_t aucMtkOui[] = VENDOR_OUI_MTK;

	do {
		if (!NAN_MLR_POLICY_IS_SUPPORT(prAdapter, NAN_MLR_POLICY_NDP))
			break;

		prAttrVendorSpecific = (struct _NAN_ATTR_VENDOR_SPECIFIC_T *)
			pucVendorSpecificAttr;

		prPeerSchDesc =
			nanSchedAcquirePeerSchDescByNmi(prAdapter, pucNmiAddr);
		if (prPeerSchDesc == NULL) {
			rRetStatus = WLAN_STATUS_FAILURE;
			DBGLOG(NAN, DEBUG, "NANMLR prPeerSchDesc is NULL\n");
			break;
		}

		/* Check if VSA meets MTK OUI and MLR OUI Type*/
		if (!kalMemCmp(prAttrVendorSpecific->aucOui,
			aucMtkOui, sizeof(aucMtkOui))
			&& prAttrVendorSpecific->ucVendorSpecificOuiType
			== MTK_OUI_ID_MLR) {
			prPeerSchDesc->ucNanMlrCap =
				prAttrVendorSpecific
				->aucVendorSpecificOuiData[2];
			prPeerSchDesc->ucRcpi = ucRcpi;
			DBGLOG(NAN, TRACE,
				"NANMLR MlrCap:0x%02x Rcpi:%d (by SDF)\n",
				prPeerSchDesc->ucNanMlrCap,
				prPeerSchDesc->ucRcpi);
		} else
			DBGLOG(NAN, TRACE,
				"NANMLR MlrCap:0x%02x Rcpi:%d (by SDF)\n",
				prPeerSchDesc->ucNanMlrCap,
				prPeerSchDesc->ucRcpi);
	} while (FALSE);

	return rRetStatus;
}

void nanMlrSetupStaRec(struct ADAPTER *prAdapter,
		       struct _NAN_NDL_INSTANCE_T *prNDL,
		       struct STA_RECORD *prStaRec)
{
	uint8_t ucNanMlrCap;

	DBGLOG(NAN, TRACE, "NANMLR CAP=%d\n",
		NAN_MLR_POLICY_IS_SUPPORT(prAdapter, NAN_MLR_POLICY_CAP));
	if (NAN_MLR_POLICY_IS_SUPPORT(prAdapter, NAN_MLR_POLICY_CAP)) {
		/* Fill prStaRec MLR Cap and Rcpi by SDF frame */
		ucNanMlrCap = nanMlrGetPeerMlrCap(prAdapter,
			prNDL->aucPeerMacAddr);
		if (MLR_BIT_V1_V2_SUPPORT(ucNanMlrCap)) {
			prStaRec->ucMlrSupportBitmap = ucNanMlrCap;
			prStaRec->ucRCPI = nanMlrGetPeerRcpi(prAdapter,
				prNDL->aucPeerMacAddr);
			DBGLOG(NAN, DEBUG, "NANMLR peer("
				MACSTR") w/ MLR 0x%02x Rcpi=%d (by SDF)\n",
				MAC2STR(prNDL->aucPeerMacAddr),
				ucNanMlrCap, prStaRec->ucRCPI);
		}

		/* Fill prStaRec MLR Cap by DP frame */
		if (MLR_BIT_V1_V2_SUPPORT(prNDL->ucNanLRBitMap)) {
			prStaRec->ucMlrSupportBitmap = prNDL->ucNanLRBitMap;
			DBGLOG(NAN, DEBUG, "NANMLR peer("
				MACSTR") w/ MLR 0x%02x (by DP)\n",
				MAC2STR(prNDL->aucPeerMacAddr),
				prNDL->ucNanLRBitMap);
		}
	}
}

#endif /* CFG_SUPPORT_NAN_OVER_MLR */
