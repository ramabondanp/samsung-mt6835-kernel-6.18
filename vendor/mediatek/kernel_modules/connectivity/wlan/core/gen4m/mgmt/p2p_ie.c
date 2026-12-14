// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#include "precomp.h"

#if CFG_ENABLE_WIFI_DIRECT

uint32_t p2pCalculate_IEForAssocReq(struct ADAPTER *prAdapter,
		uint8_t ucBssIndex,
		struct STA_RECORD *prStaRec)
{
	struct P2P_ROLE_FSM_INFO *prP2pRoleFsmInfo =
		(struct P2P_ROLE_FSM_INFO *) NULL;
	struct BSS_INFO *prP2pBssInfo = (struct BSS_INFO *) NULL;
	struct P2P_CONNECTION_REQ_INFO *prConnReqInfo =
		(struct P2P_CONNECTION_REQ_INFO *) NULL;
	uint32_t u4RetValue = 0;

	do {
		ASSERT_BREAK((prStaRec != NULL) && (prAdapter != NULL));

		prP2pBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIndex);
		if (!prP2pBssInfo)
			break;
		prP2pRoleFsmInfo =
			P2P_ROLE_INDEX_2_ROLE_FSM_INFO(prAdapter,
				(uint8_t) prP2pBssInfo->u4PrivateData);

		prConnReqInfo = &(prP2pRoleFsmInfo->rConnReqInfo);

		u4RetValue = prConnReqInfo->u4BufLength;

		/* ADD WMM Information Element */
		u4RetValue += (ELEM_HDR_LEN + ELEM_MAX_LEN_WMM_INFO);

		/* ADD HT Capability */
		if ((prAdapter->rWifiVar.u4AvailablePhyTypeSet
			& PHY_TYPE_SET_802_11N)
			&& (prStaRec->u4PhyTypeSet & PHY_TYPE_SET_802_11N)) {
			u4RetValue += (ELEM_HDR_LEN + ELEM_MAX_LEN_HT_CAP);
		}
#if CFG_SUPPORT_802_11AC
		/* ADD VHT Capability */
		if ((prAdapter->rWifiVar.u4AvailablePhyTypeSet
			& PHY_TYPE_SET_802_11AC)
			&& (prStaRec->u4PhyTypeSet & PHY_TYPE_SET_802_11AC)) {
			u4RetValue += (ELEM_HDR_LEN + ELEM_MAX_LEN_VHT_CAP);
			u4RetValue += (ELEM_HDR_LEN +
				ELEM_MAX_LEN_VHT_OP_MODE_NOTIFICATION);
		}
#endif

#if CFG_SUPPORT_802_11AX
		/* ADD HE Capability */
		if ((prAdapter->rWifiVar.u4AvailablePhyTypeSet
			& PHY_TYPE_SET_802_11AX)
			&& (prStaRec->u4PhyTypeSet & PHY_TYPE_SET_802_11AX)) {
			u4RetValue += heRlmCalculateHeCapIELen(prAdapter,
				 prStaRec->ucBssIndex, prStaRec);
#if (CFG_SUPPORT_WIFI_6G == 1)
			/* Add HE 6G Band Cap IE */
			u4RetValue += (ELEM_HDR_LEN + ELEM_MAX_LEN_HE_6G_CAP);
#endif
		}
#endif
#if CFG_SUPPORT_802_11BE
		/* ADD EHT Capability */
		if ((prAdapter->rWifiVar.u4AvailablePhyTypeSet
			& PHY_TYPE_SET_802_11BE)
			&& (prStaRec->u4PhyTypeSet & PHY_TYPE_SET_802_11BE)) {
			u4RetValue += ehtRlmCalculateCapIELen(prAdapter,
				 prStaRec->ucBssIndex, prStaRec);
		}
#endif

#if CFG_SUPPORT_MTK_SYNERGY
		if (prAdapter->rWifiVar.ucMtkOui == FEATURE_ENABLED) {
			u4RetValue += rlmCalculateMTKOuiIELen(prAdapter,
				 prStaRec->ucBssIndex, prStaRec);
		}
#endif

		u4RetValue += (ELEM_HDR_LEN + ELEM_MAX_LEN_EXT_CAP);
	} while (FALSE);

	return u4RetValue;
}				/* p2pCalculate_IEForAssocReq */

/*----------------------------------------------------------------------------*/
/*!
 * @brief This function is used to generate P2P IE for Beacon frame.
 *
 * @param[in] prMsduInfo             Pointer to the composed MSDU_INFO_T.
 *
 * @return none
 */
/*----------------------------------------------------------------------------*/
void p2pGenerate_IEForAssocReq(struct ADAPTER *prAdapter,
			       struct MSDU_INFO *prMsduInfo,
			       uint16_t u2TotalLen)
{
	struct BSS_INFO *prBssInfo = (struct BSS_INFO *) NULL;
	struct STA_RECORD *prStaRec;
	struct P2P_ROLE_FSM_INFO *prP2pRoleFsmInfo =
		(struct P2P_ROLE_FSM_INFO *) NULL;
	struct P2P_CONNECTION_REQ_INFO *prConnReqInfo =
		(struct P2P_CONNECTION_REQ_INFO *) NULL;
	uint8_t *pucIEBuf, *pucBuf;
	uint16_t u2IELength, u2IEOffset;
	u_int8_t fgIsReAssoc = FALSE;
	uint16_t u2RestLen;

	do {
		ASSERT_BREAK((prAdapter != NULL) && (prMsduInfo != NULL));
		prBssInfo =
			GET_BSS_INFO_BY_INDEX(prAdapter,
				prMsduInfo->ucBssIndex);
		if (!prBssInfo)
			break;
		prP2pRoleFsmInfo =
			P2P_ROLE_INDEX_2_ROLE_FSM_INFO(prAdapter,
				(uint8_t) prBssInfo->u4PrivateData);
		prStaRec = cnmGetStaRecByIndex(prAdapter,
					       prMsduInfo->ucStaRecIndex);
		if (prStaRec)
			fgIsReAssoc = prStaRec->fgIsReAssoc;

		/* Add WMM IE */
		mqmGenerateWmmInfoIE(prAdapter, prMsduInfo);

		/* Add HT IE */
		rlmReqGenerateHtCapIE(prAdapter, prMsduInfo);

#if (CFG_P2P2_SUPPORT == 1)
		rsnGenerateRSNIE(prAdapter, prMsduInfo);
#endif /* CFG_P2P2_SUPPORT */

#if CFG_SUPPORT_802_11AC
		/* Add VHT IE */
		rlmReqGenerateVhtCapIE(prAdapter, prMsduInfo);
		rlmReqGenerateVhtOpNotificationIE(prAdapter, prMsduInfo);
#endif

#if CFG_SUPPORT_802_11AX
		/* Add HE IE */
		heRlmReqGenerateHeCapIE(prAdapter, prMsduInfo);
#if (CFG_SUPPORT_WIFI_6G == 1)
		/* Add HE 6G Band Cap IE */
		heRlmReqGenerateHe6gBandCapIE(prAdapter, prMsduInfo);
#endif
#endif

#if CFG_SUPPORT_802_11BE
		/* Add EHT IE */
		ehtRlmReqGenerateCapIE(prAdapter, prMsduInfo);
#endif

#if CFG_SUPPORT_MTK_SYNERGY
		rlmGenerateMTKOuiIE(prAdapter, prMsduInfo);
#endif

		rlmReqGenerateExtCapIE(prAdapter, prMsduInfo);

		/* merge supplicant & driver assoc req buffer */
		prConnReqInfo = &(prP2pRoleFsmInfo->rConnReqInfo);
		if (fgIsReAssoc)
			u2IEOffset = OFFSET_OF(struct WLAN_REASSOC_REQ_FRAME,
					       aucInfoElem);
		else
			u2IEOffset = OFFSET_OF(struct WLAN_ASSOC_REQ_FRAME,
					       aucInfoElem);
		pucIEBuf = (uint8_t *)
			((uintptr_t) prMsduInfo->prPacket +
				     u2IEOffset);
		u2IELength = prMsduInfo->u2FrameLength -
			     u2IEOffset;
		pucBuf = (uint8_t *)
			((uintptr_t) prMsduInfo->prPacket +
				     prMsduInfo->u2FrameLength);
		u2RestLen = u2TotalLen - prMsduInfo->u2FrameLength;
		prMsduInfo->u2FrameLength +=
			p2pIeMergeIeBuffers(prConnReqInfo->aucIEBuf,
					    prConnReqInfo->u4BufLength,
					    pucIEBuf, u2IELength,
					    pucBuf, u2RestLen);
	} while (FALSE);

	return;
}				/* p2pGenerate_IEForAssocReq */
#if CFG_SUPPORT_WFD
uint32_t
wfdFuncAppendAttriDevInfo(struct ADAPTER *prAdapter,
		u_int8_t fgIsAssocFrame,
		uint16_t *pu2Offset,
		uint8_t *pucBuf,
		uint16_t u2BufSize)
{
	uint32_t u4AttriLen = 0;
	uint8_t *pucBuffer = NULL;
	struct WFD_DEVICE_INFORMATION_IE *prWfdDevInfo =
		(struct WFD_DEVICE_INFORMATION_IE *) NULL;
	struct WFD_CFG_SETTINGS *prWfdCfgSettings =
		(struct WFD_CFG_SETTINGS *) NULL;

	do {
		ASSERT_BREAK((prAdapter != NULL)
			&& (pucBuf != NULL) && (pu2Offset != NULL));

		prWfdCfgSettings = &(prAdapter->rWifiVar.rWfdConfigureSettings);

		ASSERT_BREAK((prWfdCfgSettings != NULL));

		if ((prWfdCfgSettings->ucWfdEnable == 0) ||
			((prWfdCfgSettings->u4WfdFlag
			& WFD_FLAGS_DEV_INFO_VALID) == 0)) {
			break;
		}

		pucBuffer = (uint8_t *) ((uintptr_t) pucBuf
			+ *pu2Offset);

		ASSERT_BREAK(pucBuffer != NULL);

		prWfdDevInfo = (struct WFD_DEVICE_INFORMATION_IE *) pucBuffer;

		prWfdDevInfo->ucElemID = WFD_ATTRI_ID_DEV_INFO;

		WLAN_SET_FIELD_BE16(&prWfdDevInfo->u2WfdDevInfo,
			prWfdCfgSettings->u2WfdDevInfo);

		WLAN_SET_FIELD_BE16(&prWfdDevInfo->u2SessionMgmtCtrlPort,
			prWfdCfgSettings->u2WfdControlPort);

		WLAN_SET_FIELD_BE16(&prWfdDevInfo->u2WfdDevMaxSpeed,
			prWfdCfgSettings->u2WfdMaximumTp);

		WLAN_SET_FIELD_BE16(&prWfdDevInfo->u2Length,
			WFD_ATTRI_MAX_LEN_DEV_INFO);

		u4AttriLen = WFD_ATTRI_MAX_LEN_DEV_INFO + WFD_ATTRI_HDR_LEN;

	} while (FALSE);

	(*pu2Offset) += (uint16_t) u4AttriLen;

	return u4AttriLen;
}

/* wfdFuncAppendAttriDevInfo */
#endif

/*---------------------------------------------------------------------------*/
/*!
 * \brief This function is used to merge two IE buffers, copy IE from the
 * Source IE buffer to Output buffer if the IE exist in Source IE buffer, but
 * not exist in the Target IE buffer.
 *
 * \param[pucIE1] Source IE buffer to be checked whether in target IE buffer.
 * \param[u2IELength1] Source IE buffer size.
 * \param[pucIE2] Target IE buffer to be compared with source buffer.
 * \param[u2IELength2] Target IE buffer size.
 * \param[pucOutBuf] Output buffer.
 * \param[u2OutBufLength] Total output buffer size.
 *
 * \retval Total append length in output buffer.
 */
/*---------------------------------------------------------------------------*/
uint32_t p2pIeMergeIeBuffers(uint8_t *pucIE1, uint16_t u2IELength1,
			     uint8_t *pucIE2, uint16_t u2IELength2,
			     uint8_t *pucOutBuf, uint16_t u2OutBufLength)
{
	uint32_t u4AppendLen = 0;
	uint16_t u2Offset1, u2Offset2;

	IE_FOR_EACH(pucIE1, u2IELength1, u2Offset1) {
		u_int8_t fgAppend = TRUE;
		uint8_t *pucIE = pucIE2;

		IE_FOR_EACH(pucIE, u2IELength2, u2Offset2) {
			if (rlmIsSameElement(pucIE1, pucIE)) {
				fgAppend = FALSE;
				break;
			}
		}

		if (!fgAppend)
			continue;

		if (IE_SIZE(pucIE1) > u2OutBufLength) {
			DBGLOG(P2P, WARN,
				"buffer size %u not enough\n",
				u2OutBufLength);
			DBGLOG_MEM8(P2P, WARN, pucIE1, IE_SIZE(pucIE1));
			break;
		}

		u2OutBufLength -= IE_SIZE(pucIE1);
		kalMemCopy(pucOutBuf, pucIE1, IE_SIZE(pucIE1));
		pucOutBuf += IE_SIZE(pucIE1);
		u4AppendLen += IE_SIZE(pucIE1);
	}

	return u4AppendLen;
}
#endif /* CFG_ENABLE_WIFI_DIRECT */
