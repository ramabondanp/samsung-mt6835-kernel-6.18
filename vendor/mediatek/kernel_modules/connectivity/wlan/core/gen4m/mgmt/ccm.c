// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2021 MediaTek Inc.
 */
#include "precomp.h"

/*******************************************************************************
 *                                 CCM Related
 *******************************************************************************
 */
#if CFG_SUPPORT_CCM
struct P2P_CCM_CSA_ENTRY {
	struct LINK_ENTRY rLinkEntry;
	struct BSS_INFO *prBssInfo;
	uint32_t u4TargetCh;
	enum ENUM_MBMC_BN eTargetHwBandIdx;
	enum ENUM_BAND eTargetBand;
	uint8_t ucTargetBw;
	u_int8_t fgIsForceCsa;	/* Leaving DFS should always CSA */
};

struct CCM_STABLE_CB_ENTRY {
	struct LINK_ENTRY rLinkEntry;
	CCM_CALLBACK_FUNC pfCcmStableCb;
	const char *pCcmStableCbStr;
};

#if CFG_SUPPORT_MULTI_CARD
static void ccmTriggerAnotherCard(struct ADAPTER *prAdapter);
#endif /* CFG_SUPPORT_MULTI_CARD */

void ccmInit(struct ADAPTER *prAdapter)
{
	LINK_INITIALIZE(&prAdapter->rCcmCheckCsList);
	LINK_INITIALIZE(&prAdapter->rCcmStableCbList);
	prAdapter->ucCcmSwitchingCnt = 0;
	prAdapter->fgIsCcmStable = TRUE;
#if CFG_SUPPORT_MULTI_CARD
	if (IS_FEATURE_ENABLED(prAdapter->rWifiVar.fgMultiCardScc))
		ccmRegisterStableCb(prAdapter, ccmTriggerAnotherCard);
#endif /* CFG_SUPPORT_MULTI_CARD */
}

void ccmUninit(struct ADAPTER *prAdapter)
{
	struct LINK *prCcmStableCbList = &prAdapter->rCcmStableCbList;
	struct CCM_STABLE_CB_ENTRY *prCcmCbEntry;
	struct CCM_STABLE_CB_ENTRY *prCcmCbEntryNext;

#if CFG_SUPPORT_MULTI_CARD
	if (IS_FEATURE_ENABLED(prAdapter->rWifiVar.fgMultiCardScc))
		ccmUnregisterStableCb(prAdapter, ccmTriggerAnotherCard);
#endif /* CFG_SUPPORT_MULTI_CARD */

	if (!LINK_IS_EMPTY(prCcmStableCbList)) {
		LINK_FOR_EACH_ENTRY_SAFE(prCcmCbEntry, prCcmCbEntryNext,
				 prCcmStableCbList, rLinkEntry,
				 struct CCM_STABLE_CB_ENTRY) {
			LINK_REMOVE_KNOWN_ENTRY(prCcmStableCbList,
						prCcmCbEntry);
			cnmMemFree(prAdapter, prCcmCbEntry);
		}
	}
}

void __ccmRegisterStableCb(struct ADAPTER *prAdapter,
			 CCM_CALLBACK_FUNC func,
			 const char *funcStr)
{
	struct LINK *prCcmStableCbList = &prAdapter->rCcmStableCbList;
	struct CCM_STABLE_CB_ENTRY *prCcmCbEntry;

	LINK_FOR_EACH_ENTRY(prCcmCbEntry, prCcmStableCbList, rLinkEntry,
			    struct CCM_STABLE_CB_ENTRY) {
		if (prCcmCbEntry->pfCcmStableCb == func)
			return;
	}

	prCcmCbEntry = cnmMemAlloc(prAdapter,
		RAM_TYPE_MSG, sizeof(struct CCM_STABLE_CB_ENTRY));
	if (!prCcmCbEntry) {
		DBGLOG(CCM, ERROR, "mem alloc failed\n");
		return;
	}
	prCcmCbEntry->pfCcmStableCb = func;
	prCcmCbEntry->pCcmStableCbStr = funcStr;
	LINK_INSERT_TAIL(prCcmStableCbList, &prCcmCbEntry->rLinkEntry);
	DBGLOG(CCM, TRACE, "Register callback func=%s[%u]\n", funcStr,
	       prCcmStableCbList->u4NumElem);
}

void __ccmUnregisterStableCb(struct ADAPTER *prAdapter,
			   CCM_CALLBACK_FUNC func,
			   const char *funcStr)
{
	struct LINK *prCcmStableCbList = &prAdapter->rCcmStableCbList;
	struct CCM_STABLE_CB_ENTRY *prCcmCbEntry;
	struct CCM_STABLE_CB_ENTRY *prCcmCbEntryNext;

	if (LINK_IS_EMPTY(prCcmStableCbList))
		return;

	LINK_FOR_EACH_ENTRY_SAFE(prCcmCbEntry, prCcmCbEntryNext,
				 prCcmStableCbList, rLinkEntry,
				 struct CCM_STABLE_CB_ENTRY) {
		if (prCcmCbEntry->pfCcmStableCb == func) {
			LINK_REMOVE_KNOWN_ENTRY(prCcmStableCbList,
						prCcmCbEntry);
			cnmMemFree(prAdapter, prCcmCbEntry);
			DBGLOG(CCM, TRACE, "Unregister func=%s[%u]\n", funcStr,
			       prCcmStableCbList->u4NumElem);
			break;
		}
	}
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief Prevent to access the old connection info.
 */
/*----------------------------------------------------------------------------*/
void ccmRemoveBssPendingEntry(struct ADAPTER *prAdapter,
			      struct BSS_INFO *prBssInfo)
{
	struct LINK *prCcmCheckCsList = &prAdapter->rCcmCheckCsList;
	struct P2P_CCM_CSA_ENTRY *prCcmCsaEntry;
	struct P2P_CCM_CSA_ENTRY *prCcmCsaEntryNext;

	LINK_FOR_EACH_ENTRY_SAFE(prCcmCsaEntry, prCcmCsaEntryNext,
				 prCcmCheckCsList, rLinkEntry,
				 struct P2P_CCM_CSA_ENTRY) {
		if (prCcmCsaEntry->prBssInfo != prBssInfo)
			continue;
		DBGLOG(CCM, INFO, "bss=%u free, remove pending entry\n",
		       prBssInfo->ucBssIndex);
		LINK_REMOVE_KNOWN_ENTRY(prCcmCheckCsList, prCcmCsaEntry);
		cnmMemFree(prAdapter, prCcmCsaEntry);
	}
}

static void ccmPendingEventTimeout(struct ADAPTER *prAdapter,
				   uintptr_t ulParamPtr)
{
	struct BSS_INFO *targetBss = (struct BSS_INFO *) ulParamPtr;

	prAdapter->fgIsCcmPending = FALSE;
	ccmChannelSwitchProducer(prAdapter, targetBss, __func__);
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief Check if channel switch allowed and prepare to switchh to A+A channel
 *        or original input target channel.
 *
 * \param[in] u4TargetCh  Point to target channel we want to switch to,
 *                        may be modified for A+A.
 *            eTargetBand Point to target band we want to switch to,
 *                        may be modified for A+A.
 *
 * \return TRUE, ready to channel switch.
 *         FALSE, not alloed to channel switch.
 */
/*----------------------------------------------------------------------------*/
static u_int8_t ccmCheckAndPrepareChannelSwitch(struct ADAPTER *prAdapter,
			    struct BSS_INFO *prBssInfo,
			    uint32_t *u4TargetCh,
			    enum ENUM_MBMC_BN eTargetHwBandIdx,
			    enum ENUM_BAND *eTargetBand)
{
#if (CFG_SUPPORT_WIFI_6G == 1)
	uint32_t freqList[MAX_5G_BAND_CHN_NUM + MAX_6G_BAND_CHN_NUM] = {};
#else
	uint32_t freqList[MAX_5G_BAND_CHN_NUM] = {};
#endif
	uint32_t u4FreqListNum;
	uint32_t u4Idx;
	uint32_t u4ChForAa;
	enum ENUM_BAND eBandForAa = BAND_NULL;
	uint32_t u4Freq;

#if CFG_SUPPORT_MULTI_CARD
	if (IS_FEATURE_ENABLED(prAdapter->rWifiVar.fgMultiCardScc) &&
		eTargetHwBandIdx == ENUM_BAND_NUM &&
		prBssInfo->eBand == *eTargetBand) {
		eTargetHwBandIdx = prBssInfo->eHwBandIdx;
	}
#endif

	/* pass for MCC only */
	if (prBssInfo->eHwBandIdx != eTargetHwBandIdx ||
	    prBssInfo->ucPrimaryChannel == *u4TargetCh) {
		DBGLOG(CCM, INFO,
		       "do not trigger CSA, [%s]Bss%u, ch=%u, hwBand=%u, rfBand=%u [Target]ch=%u, hwBand=%u, rfBand=%u\n",
		       bssGetRoleTypeString(prAdapter, prBssInfo),
		       prBssInfo->ucBssIndex, prBssInfo->ucPrimaryChannel,
		       prBssInfo->eHwBandIdx, prBssInfo->eBand,
		       *u4TargetCh, eTargetHwBandIdx, *eTargetBand);
		return FALSE;
	}

	if (p2pFuncIsCsaAllowed(prAdapter, prBssInfo, *u4TargetCh,
				 *eTargetBand) == CSA_STATUS_SUCCESS) {
		/* SCC */
		return TRUE;
	} else if ((prBssInfo->eBand == BAND_5G
#if (CFG_SUPPORT_WIFI_6G == 1)
		    || prBssInfo->eBand == BAND_6G
#endif
		    ) && p2pFuncIsPreferWfdAa(prAdapter)) {
		/* A+A */
		u4FreqListNum = p2pFuncAppendAaFreq(prAdapter, prBssInfo,
						     freqList);
		for (u4Idx = 0; u4Idx < u4FreqListNum; u4Idx++) {
			u4Freq = freqList[u4Idx];
			u4ChForAa = nicFreq2ChannelNum(u4Freq * 1000);
			if (u4Freq >= 2412 && u4Freq <= 2484)
				eBandForAa = BAND_2G4;
			else if (u4Freq >= 5180 && u4Freq <= 5900)
				eBandForAa = BAND_5G;
#if (CFG_SUPPORT_WIFI_6G == 1)
			else if (u4Freq >= 5955 && u4Freq <= 7115)
				eBandForAa = BAND_6G;
#endif
			if (p2pFuncIsCsaAllowed(prAdapter, prBssInfo,
				u4ChForAa, eBandForAa) == CSA_STATUS_SUCCESS) {
				/* modify the input ch and band! */
				*u4TargetCh = u4ChForAa;
				*eTargetBand = eBandForAa;
				return TRUE;
			}
		}
	}

	return FALSE;
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief Check if CCM need to pending until ch grant timeout.
 *        Only pending when a GO want to CSA.
 *
 * \param[in] pvAdapter Pointer to the adapter descriptor.
 *            u4TargetCh Target BSS channel.
 *            eTargetHwBandIdx Target BSS HW band.
 *            eTargetBand Target BSS RF band.
 *
 * \return status
 */
/*----------------------------------------------------------------------------*/
void ccmPendingCheck(struct ADAPTER *prAdapter,
		     struct BSS_INFO *prTargetBss,
		     uint32_t u4GrantInterval)
{
	uint8_t i;
	struct BSS_INFO *bss;
	uint32_t u4TargetCh;
	enum ENUM_BAND eTargetBand;
	u_int8_t fgIsTargetMlo = FALSE;
#if (CFG_SUPPORT_802_11BE_MLO == 1)
	struct MLD_BSS_INFO *prMldBss = mldBssGetByBss(prAdapter, prTargetBss);

	fgIsTargetMlo = IS_MLD_BSSINFO_MULTI(prMldBss);
#endif

	if (prAdapter->fgIsCcmPending) {
		DBGLOG(CCM, WARN,
		       "skip pending check due to previous check not done\n");
		return;
	}
	prAdapter->fgIsCcmPending = FALSE;

	for (i = 0; i < MAX_BSSID_NUM && !prAdapter->fgIsCcmPending; ++i) {
		bss = GET_BSS_INFO_BY_INDEX(prAdapter, i);

		/* skip target bss itself */
		if (!fgIsTargetMlo && bss == prTargetBss)
			continue;
#if (CFG_SUPPORT_802_11BE_MLO == 1) || defined(CFG_SUPPORT_UNIFIED_COMMAND)
		else if (bss->ucGroupMldId == prTargetBss->ucGroupMldId)
			continue;
#endif

		/* Only check GO, because only GO has NoA */
		if (!IS_BSS_ALIVE(prAdapter, bss) || !IS_BSS_GO(prAdapter, bss))
			continue;

		/* Must copy, because
		 * ccmCheckAndPrepareChannelSwitch may modify it.
		 */
		u4TargetCh = prTargetBss->ucPrimaryChannel;
		eTargetBand = prTargetBss->eBand;

#if (CFG_SUPPORT_802_11BE_MLO == 1)
		/* MLO GC/STA only ch req once */
		if (IS_BSS_GC(prTargetBss) || IS_BSS_AIS(prTargetBss)) {
			struct BSS_INFO *mldTargetbss;

			if (prMldBss) {
				LINK_FOR_EACH_ENTRY(mldTargetbss,
						    &prMldBss->rBssList,
						    rLinkEntryMld,
						    struct BSS_INFO) {
					u4TargetCh =
						mldTargetbss->ucPrimaryChannel;
					eTargetBand = mldTargetbss->eBand;

					DBGLOG(CCM, INFO,
					       "checking [%s]bss=%u ch=%u, hwBand=%u, rfBand=%u [Target]ch=%u, hwBand=%u, rfBand=%u\n",
					       bssGetRoleTypeString(prAdapter,
								    bss),
					       bss->ucBssIndex,
					       bss->ucPrimaryChannel,
					       bss->eHwBandIdx, bss->eBand,
					       u4TargetCh,
					       mldTargetbss->eHwBandIdx,
					       eTargetBand);

					if (!ccmCheckAndPrepareChannelSwitch(
						prAdapter, bss, &u4TargetCh,
						mldTargetbss->eHwBandIdx,
						&eTargetBand))
						continue;

					prAdapter->fgIsCcmPending = TRUE;
					break;
				}
			} else if (ccmCheckAndPrepareChannelSwitch(prAdapter,
					bss, &u4TargetCh,
					prTargetBss->eHwBandIdx, &eTargetBand))
				prAdapter->fgIsCcmPending = TRUE;
		} else if (IS_BSS_APGO(prTargetBss))
#endif /* CFG_SUPPORT_802_11BE_MLO == 1 */
			if (ccmCheckAndPrepareChannelSwitch(prAdapter, bss,
					 &u4TargetCh, prTargetBss->eHwBandIdx,
					 &eTargetBand))
				prAdapter->fgIsCcmPending = TRUE;
	}

	if (prAdapter->fgIsCcmPending) {
		/* New connect ch req will make GO NoA for 4~5s,
		 * which may cause GC absent and not receive beacon.
		 */
		DBGLOG(CCM, INFO,
		       "pending CCM for %ums because a GO wants to CSA\n",
		       u4GrantInterval);
		cnmTimerInitTimer(prAdapter, &prAdapter->rCcmPendingTimer,
			ccmPendingEventTimeout,
			(uintptr_t) prTargetBss);
		cnmTimerStartTimer(prAdapter, &prAdapter->rCcmPendingTimer,
				   u4GrantInterval);
	}
}

static void ccmGetOtherAliveBssHwBitmap(struct ADAPTER *prAdapter,
				 uint32_t *pau4Bitmap,
				 struct BSS_INFO *prBssInfo)
{
	struct BSS_INFO *bss;
	uint8_t i;

	BSS_FOR_EACH_ALIVE(prAdapter, bss, i) {
		if (bss == prBssInfo || bss->eHwBandIdx >= AA_HW_BAND_NUM)
			continue;

		pau4Bitmap[bss->eHwBandIdx] |= BIT(i);
	}
	DBGLOG(CCM, TRACE,
	       "alive BSS hw bitmap [bn0:bn1:bn2]=[0x%x:0x%x:0x%x]\n",
	       pau4Bitmap[AA_HW_BAND_0], pau4Bitmap[AA_HW_BAND_1],
	       pau4Bitmap[AA_HW_BAND_2]);
}

#if CFG_SUPPORT_MULTI_CARD
static void ccmTriggerAnotherCard(struct ADAPTER *prAdapter)
{
	struct ADAPTER *prOtherAdapter = NULL;
	uint8_t ucDevIdx;
	uint32_t u4BufLen = 0;

	if (IS_FEATURE_DISABLED(prAdapter->rWifiVar.fgMultiCardScc))
		return;

	for (ucDevIdx = 0; ucDevIdx < CFG_MAX_WLAN_DEVICES; ucDevIdx++) {
		prOtherAdapter = wlanGetAdapterByDevNum(ucDevIdx);

		if (!prOtherAdapter || prOtherAdapter == prAdapter)
			continue;

		if (prOtherAdapter->fgIsCcmStable)
			continue;

		DBGLOG(CCM, INFO,
			"Trigger another card#%d\n", ucDevIdx);

		kalIoctl(prOtherAdapter->prGlueInfo,
			wlanoidCcmRetrigger,
			NULL,
			0,
			&u4BufLen);

	}

}
#endif /* CFG_SUPPORT_MULTI_CARD */

/*----------------------------------------------------------------------------*/
/*!
 * \brief Produce the BSS CS check event, and consumer will check whether it
 *        needs to CS to SCC with prTargetBss.
 *
 * \param[in] pvAdapter Pointer to the adapter descriptor.
 * \param[in] prTargetBss The target BSS, MLO should call twice.
 * \param[in] pucSrcFunc Source function that trigger the CSA.
 *
 * \return status
 */
/*----------------------------------------------------------------------------*/
static void __ccmChannelSwitchProducer(struct ADAPTER *prAdapter,
				struct BSS_INFO *prTargetBss,
				const char *pucSrcFunc,
				uint8_t ucNetTypeBits)
{
	struct BSS_INFO *bss;
	uint8_t i;
	uint8_t ucDevIdx;
	struct LINK *prCcmCheckCsList;
	u_int8_t fgIsTargetMlo = FALSE;
	struct P2P_CCM_CSA_ENTRY *prCcmCsaEntry;
	struct P2P_CCM_CSA_ENTRY *prFirstSap = NULL;
	struct WIFI_VAR *prWifiVar = NULL;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prOtherAdapter = NULL;

#if (CFG_SUPPORT_802_11BE_MLO == 1)
	fgIsTargetMlo = IS_MLD_BSSINFO_MULTI(
				mldBssGetByBss(prAdapter, prTargetBss));
#endif

	DBGLOG(CCM, INFO,
	       "%s: bss=%u, role=%s, is_mlo=%u notify other GO/SAP to CSA\n",
	       pucSrcFunc, prTargetBss->ucBssIndex,
	       bssGetRoleTypeString(prAdapter, prTargetBss), fgIsTargetMlo);

	prAdapter->fgIsCcmStable = FALSE;

	/* In a dual card scenario, CCM will add a CSA entry to the checkCslist
	 * on both adapters. Once CCM on the current card is stable, CSA will
	 * then be triggered on the other card.
	 */
	for (ucDevIdx = 0; ucDevIdx < CFG_MAX_WLAN_DEVICES; ucDevIdx++) {
		prGlueInfo = aprGlueInfo[ucDevIdx];

		if (!prGlueInfo)
			continue;

		prOtherAdapter = prGlueInfo->prAdapter;

		if (!prOtherAdapter)
			continue;

#if CFG_SUPPORT_MULTI_CARD
		if (IS_FEATURE_ENABLED(prAdapter->rWifiVar.fgMultiCardScc))
			prOtherAdapter->fgIsCcmStable = FALSE;
#endif

		prCcmCheckCsList = &prOtherAdapter->rCcmCheckCsList;
		prWifiVar = &prOtherAdapter->rWifiVar;
		prFirstSap = NULL;

		/* find the first SAP entry in list */
		LINK_FOR_EACH_ENTRY(prCcmCsaEntry, prCcmCheckCsList, rLinkEntry,
				struct P2P_CCM_CSA_ENTRY) {
			if (IS_BSS_AP(prOtherAdapter,
				prCcmCsaEntry->prBssInfo)) {
				prFirstSap = prCcmCsaEntry;
				DBGLOG(CCM, TRACE,
					"first SAP in list is bss=%u\n",
					prFirstSap->prBssInfo->ucBssIndex);
				break;
			}
		}

		/* enqueue GO before the first SAP first */
		if (prWifiVar->eP2pCcmMode != P2P_CCM_MODE_DISABLE) {
			BSS_FOR_EACH_ALIVE(prOtherAdapter, bss, i) {
#if (CFG_P2P2_SUPPORT_GC_REQ_CSA == 1)
				if (!IS_BSS_GO(prOtherAdapter, bss) &&
					!IS_BSS_GC(bss))
#else
				if (!IS_BSS_GO(prOtherAdapter, bss))
#endif /* CFG_P2P2_SUPPORT_GC_REQ_CSA */
					continue;

				/* check if net type specified */
				if (IS_BSS_GO(prOtherAdapter, bss) &&
				!(ucNetTypeBits & CCM_GO_BIT))
					continue;
				else if (IS_BSS_GC(bss) &&
					!(ucNetTypeBits & CCM_GC_BIT))
					continue;

				/* skip target bss itself */
				if (!fgIsTargetMlo && bss == prTargetBss)
					continue;
#if (CFG_SUPPORT_802_11BE_MLO == 1) || defined(CFG_SUPPORT_UNIFIED_COMMAND)
				else if (prOtherAdapter == prAdapter &&
					bss->ucGroupMldId ==
					prTargetBss->ucGroupMldId)
					continue;
#endif

				prCcmCsaEntry = cnmMemAlloc(prOtherAdapter,
					RAM_TYPE_MSG,
					sizeof(struct P2P_CCM_CSA_ENTRY));
				if (!prCcmCsaEntry) {
					DBGLOG(CCM, ERROR, "Alloc mem fail\n");
					return;
				}

				prCcmCsaEntry->prBssInfo = bss;
				prCcmCsaEntry->u4TargetCh =
					prTargetBss->ucPrimaryChannel;
				prCcmCsaEntry->eTargetHwBandIdx =
					prTargetBss->eHwBandIdx;
				prCcmCsaEntry->eTargetBand = prTargetBss->eBand;
				prCcmCsaEntry->ucTargetBw = MAX_BW_NUM;
				prCcmCsaEntry->fgIsForceCsa = FALSE;

				/* 2 cards may have different dbdc status */
				if (prOtherAdapter != prAdapter) {
					prCcmCsaEntry->eTargetHwBandIdx =
						ENUM_BAND_NUM;
				}

				if (prFirstSap) {
					LINK_INSERT_BEFORE(prCcmCheckCsList,
						&prFirstSap->rLinkEntry,
						&prCcmCsaEntry->rLinkEntry);
				} else {
					LINK_INSERT_TAIL(prCcmCheckCsList,
						&prCcmCsaEntry->rLinkEntry);
				}

				DBGLOG(CCM, TRACE,
					"insert %s bss=%u waiting to check\n",
					bssGetRoleTypeString(
						prOtherAdapter, bss),
					bss->ucBssIndex);
			}
		} else {
			/* we should still notify SAP even
			 * if P2P CCM is disabled
			 */
			DBGLOG(CCM, WARN,
				"CCM is disabled, skip to check GO\n");
		}

		/* SAP must do CSA last, enqueue SAP at the end */
		BSS_FOR_EACH_ALIVE_AP(prOtherAdapter, bss, i) {
			if (!(ucNetTypeBits & CCM_SAP_BIT))
				continue;

			/* skip target bss itself */
			if (!fgIsTargetMlo && bss == prTargetBss)
				continue;
#if (CFG_SUPPORT_802_11BE_MLO == 1) || defined(CFG_SUPPORT_UNIFIED_COMMAND)
			else if (prOtherAdapter == prAdapter &&
				bss->ucGroupMldId == prTargetBss->ucGroupMldId)
				continue;
#endif

			prCcmCsaEntry = cnmMemAlloc(prOtherAdapter,
				RAM_TYPE_MSG, sizeof(struct P2P_CCM_CSA_ENTRY));
			if (!prCcmCsaEntry) {
				DBGLOG(CCM, ERROR, "Alloc mem fail\n");
				return;
			}

			prCcmCsaEntry->prBssInfo = bss;
			prCcmCsaEntry->u4TargetCh =
				prTargetBss->ucPrimaryChannel;
			prCcmCsaEntry->eTargetHwBandIdx =
				prTargetBss->eHwBandIdx;
			prCcmCsaEntry->eTargetBand = prTargetBss->eBand;
			prCcmCsaEntry->ucTargetBw = MAX_BW_NUM;
			prCcmCsaEntry->fgIsForceCsa = FALSE;

			/* 2 cards may have different dbdc status */
			if (prOtherAdapter != prAdapter)
				prCcmCsaEntry->eTargetHwBandIdx = ENUM_BAND_NUM;

			LINK_INSERT_TAIL(prCcmCheckCsList,
					&prCcmCsaEntry->rLinkEntry);

			DBGLOG(CCM, TRACE,
				"insert SAP bss=%u waiting to check\n",
				bss->ucBssIndex);
		}

	}
	ccmChannelSwitchConsumer(prAdapter);
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief Entry Point of CCM, other modules should call this.
 */
/*----------------------------------------------------------------------------*/
void ccmChannelSwitchProducer(struct ADAPTER *prAdapter,
			      struct BSS_INFO *prTargetBss,
			      const char *pucSrcFunc)
{
	if (!prAdapter->fgIsP2PRegistered)
		return;

	if (!prTargetBss) {
		DBGLOG(CCM, INFO, "null target Bss\n");
		return;
	}

	if (prAdapter->fgIsCcmPending) {
		DBGLOG(CCM, INFO, "skip CCM due to pending");
		return;
	}

#if (CFG_SUPPORT_802_11BE_MLO == 1)
	if (IS_BSS_GC(prTargetBss) || IS_BSS_AIS(prTargetBss)) {
		struct BSS_INFO *bss;
		struct MLD_BSS_INFO *prMldBss = mldBssGetByBss(prAdapter,
							       prTargetBss);

		if (prMldBss) {
			/* MLO GC/STA only ch abort once */
			LINK_FOR_EACH_ENTRY(bss, &prMldBss->rBssList,
					    rLinkEntryMld, struct BSS_INFO) {
				if (!IS_BSS_ACTIVE_LINK(prAdapter, bss))
					continue;

				__ccmChannelSwitchProducer(prAdapter, bss,
							   pucSrcFunc,
							   CCM_ALL_NET_BITS);
			}
		} else
			__ccmChannelSwitchProducer(prAdapter, prTargetBss,
						   pucSrcFunc,
						   CCM_ALL_NET_BITS);
	} else if (IS_BSS_APGO(prTargetBss) || IS_BSS_NAN(prTargetBss))
#endif /* CFG_SUPPORT_802_11BE_MLO == 1 */
		__ccmChannelSwitchProducer(prAdapter, prTargetBss, pucSrcFunc,
					   CCM_ALL_NET_BITS);
}

void ccmChannelSwitchProducerByNetType(struct ADAPTER *prAdapter,
			      struct BSS_INFO *prTargetBss,
			      const char *pucSrcFunc,
			      uint8_t ucNetTypeBits)
{
	if (!prAdapter->fgIsP2PRegistered)
		return;

	if (!prTargetBss) {
		DBGLOG(CCM, INFO, "null target Bss\n");
		return;
	}

	if (prAdapter->fgIsCcmPending) {
		DBGLOG(CCM, INFO, "skip CCM due to pending");
		return;
	}

#if (CFG_SUPPORT_802_11BE_MLO == 1)
	if (IS_BSS_GC(prTargetBss) || IS_BSS_AIS(prTargetBss)) {
		struct BSS_INFO *bss;
		struct MLD_BSS_INFO *prMldBss = mldBssGetByBss(prAdapter,
							       prTargetBss);

		if (prMldBss) {
			/* MLO GC/STA only ch abort once */
			LINK_FOR_EACH_ENTRY(bss, &prMldBss->rBssList,
					    rLinkEntryMld, struct BSS_INFO) {
				if (!IS_BSS_ACTIVE_LINK(prAdapter, bss))
					continue;

				__ccmChannelSwitchProducer(prAdapter, bss,
							   pucSrcFunc,
							   ucNetTypeBits);
			}
		} else
			__ccmChannelSwitchProducer(prAdapter, prTargetBss,
						   pucSrcFunc,
						   ucNetTypeBits);
	} else if (IS_BSS_APGO(prTargetBss) || IS_BSS_NAN(prTargetBss))
#endif /* CFG_SUPPORT_802_11BE_MLO == 1 */
		__ccmChannelSwitchProducer(prAdapter, prTargetBss, pucSrcFunc,
					   ucNetTypeBits);
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief CSA leave DFS freq.
 *
 * \param[in] prDisconnDfsBss The disconnecting BSS, typically DFS STA.
 *            Keep NULL for radar detect.
 */
/*----------------------------------------------------------------------------*/
void ccmChannelSwitchProducerDfs(struct ADAPTER *prAdapter,
				 struct BSS_INFO *prDisconnDfsBss)
{
	struct LINK *list = &prAdapter->rCcmCheckCsList;
	struct BSS_INFO *bss;
	struct P2P_CCM_CSA_ENTRY *entry;
	uint8_t i;
	u_int8_t fgNewReqs = FALSE;
	uint32_t au4FreqList[MAX_5G_BAND_CHN_NUM];
	uint32_t u4FreqListNum;

	/* Is STA in DFS range? */
	if (prDisconnDfsBss &&
	    !wlanIsChannelInDfsRange(prAdapter,
			prDisconnDfsBss->ucPrimaryChannel,
			rlmVhtBw2OpBw(prDisconnDfsBss->ucVhtChannelWidth,
				      prDisconnDfsBss->eBssSCO),
			prDisconnDfsBss->eBssSCO,
			prDisconnDfsBss->eBand)) {
		DBGLOG(CCM, WARN, "disconnecting bss not in DFS\n");
		return;
	}

	/* Get CSA target ch */
	u4FreqListNum = p2pFunGetTopPreferFreqByBand(prAdapter, BAND_5G,
				MAX_5G_BAND_CHN_NUM, au4FreqList, TRUE,
				FALSE	/* fgIsAp no matter for 5G */);
	if (u4FreqListNum == 0) {
		DBGLOG(P2P, ERROR, "No available channel\n");
		return;
	}

	/* The order of SAP/GO does not matter for fgIsForceCsa == TRUE */
	BSS_FOR_EACH_ALIVE_APGO(prAdapter, bss, i) {
		if (bss->eBand != BAND_5G)
			continue;

		/* Is bss in DFS range? */
		if (!wlanIsChannelInDfsRange(prAdapter,
			     bss->ucPrimaryChannel,
			     rlmVhtBw2OpBw(bss->ucVhtChannelWidth,
					   bss->eBssSCO),
			     bss->eBssSCO,
			     bss->eBand))
			continue;

		/* Is DFS STA disconnecting */
		if (prDisconnDfsBss) {
			/* Skip if bss not SCC with DFS STA */
			if (bss->ucPrimaryChannel !=
			    prDisconnDfsBss->ucPrimaryChannel)
				continue;

			/* Skip if bss is DFS owner */
			if (prAdapter->rRddInfo.u2RddBssBitMap & BIT(i)) {
				DBGLOG(CCM, INFO,
				       "Bss%u %s is DFS Owner, no need to leave DFS, RddBssBitmap=%x\n",
				       i, bssGetRoleTypeString(prAdapter, bss),
				       prAdapter->rRddInfo.u2RddBssBitMap);
				continue;
			}
		}

		entry = cnmMemAlloc(prAdapter, RAM_TYPE_MSG, sizeof(*entry));
		if (!entry) {
			DBGLOG(CCM, ERROR, "Alloc mem fail\n");
			return;
		}

		entry->prBssInfo = bss;
		entry->u4TargetCh = nicFreq2ChannelNum(au4FreqList[0] * 1000);
		entry->eTargetHwBandIdx = bss->eHwBandIdx;
		entry->eTargetBand = bss->eBand;
		entry->ucTargetBw = MAX_BW_80MHZ;
		entry->fgIsForceCsa = TRUE;

		LINK_INSERT_TAIL(list, &entry->rLinkEntry);

		fgNewReqs = TRUE;

		DBGLOG(CCM, INFO, "insert %s bss=%u waiting to check\n",
		       bssGetRoleTypeString(prAdapter, bss), bss->ucBssIndex);
	}


	if (fgNewReqs)
		ccmChannelSwitchConsumer(prAdapter);
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief Each time consume one entry in queue to check whether it needs to CS.
 *        Only trigger by __ccmChannelSwitchProducer,
 *        p2pRoleStateAbort_SWITCH_CHANNEL and itself.
 *
 * \param[in] pvAdapter Pointer to the adapter descriptor.
 *
 * \return status
 */
/*----------------------------------------------------------------------------*/
void ccmChannelSwitchConsumer(struct ADAPTER *prAdapter)
{
	struct LINK *prCcmCheckCsList = &prAdapter->rCcmCheckCsList;
	struct P2P_CCM_CSA_ENTRY *prCcmCsaEntry;
	struct BSS_INFO *bss = NULL;
	uint32_t u4TargetCh;
	enum ENUM_MBMC_BN eTargetHwBandIdx;
	enum ENUM_BAND eTargetBand;
	uint8_t ucTargetBw;
	u_int8_t fgIsForceCsa;
	u_int8_t fgIsSwitching = FALSE;
	u_int8_t fgIsMlo = FALSE;

	if (!p2pFuncIsChSwitchAvailable(prAdapter))
		return;

	if (!LINK_IS_EMPTY(prCcmCheckCsList)) {
		LINK_REMOVE_HEAD(prCcmCheckCsList, prCcmCsaEntry,
			struct P2P_CCM_CSA_ENTRY *);
		bss = prCcmCsaEntry->prBssInfo;
		u4TargetCh = prCcmCsaEntry->u4TargetCh;
		eTargetHwBandIdx = prCcmCsaEntry->eTargetHwBandIdx;
		eTargetBand = prCcmCsaEntry->eTargetBand;
		ucTargetBw = prCcmCsaEntry->ucTargetBw;
		fgIsForceCsa = prCcmCsaEntry->fgIsForceCsa;

#if (CFG_P2P2_SUPPORT_GC_REQ_CSA == 1)
		if (!IS_BSS_P2P(bss))
#else
		if (!IS_BSS_APGO(bss))
#endif /* CFG_P2P2_SUPPORT_GC_REQ_CSA */
			return;

		cnmMemFree(prAdapter, prCcmCsaEntry);
	} else {
		struct LINK *prCcmStableCbList = &prAdapter->rCcmStableCbList;
		struct CCM_STABLE_CB_ENTRY *prCcmCbEntry;

		/* CCM stable only means not trigger new CSA any more,
		 * but someone may still in CSA progress, which not means net is
		 * stable.
		 */
		DBGLOG(CCM, INFO,
		       "CCM is stable, switching cnt = %u, cb Num=%u\n",
		       prAdapter->ucCcmSwitchingCnt,
		       prCcmStableCbList->u4NumElem);

		prAdapter->fgIsCcmStable = TRUE;

		/* This means net is stable */
		if (prAdapter->ucCcmSwitchingCnt == 0 &&
		    !LINK_IS_EMPTY(prCcmStableCbList)) {
			LINK_FOR_EACH_ENTRY(prCcmCbEntry, prCcmStableCbList,
					    rLinkEntry,
					    struct CCM_STABLE_CB_ENTRY) {
				DBGLOG(CCM, TRACE, "enter stable cb:%s\n",
				       prCcmCbEntry->pCcmStableCbStr);
				prCcmCbEntry->pfCcmStableCb(prAdapter);
			}
		}
		return;
	}

#if (CFG_SUPPORT_802_11BE_MLO == 1)
	fgIsMlo = IS_MLD_BSSINFO_MULTI(mldBssGetByBss(prAdapter, bss));
#endif

	DBGLOG(CCM, INFO,
	       "checking [%s]bss=%u ch=%u, hwBand=%u, rfBand=%u, is_mlo=%u, [Target]ch=%u, hwBand=%u, rfBand=%u, Bw=%u, IsForceCsa=%u\n",
	       bssGetRoleTypeString(prAdapter, bss),
	       bss->ucBssIndex, bss->ucPrimaryChannel,
	       bss->eHwBandIdx, bss->eBand, fgIsMlo,
	       u4TargetCh, eTargetHwBandIdx, eTargetBand, ucTargetBw,
	       fgIsForceCsa);

	/* Legacy SAP */
	if (IS_BSS_AP(prAdapter, bss) && !fgIsMlo && !fgIsForceCsa) {
		fgIsSwitching = p2pFuncSwitchSapChannel(prAdapter,
					P2P_DEFAULT_SCENARIO, bss);
	/* GO/GC/MLO SAP */
	} else if (fgIsForceCsa ||
		   ccmCheckAndPrepareChannelSwitch(prAdapter, bss, &u4TargetCh,
				      eTargetHwBandIdx, &eTargetBand)) {
		if (IS_BSS_APGO(bss)) {
			cnmIdcCsaReq(prAdapter, eTargetBand, u4TargetCh,
				     MODE_DISALLOW_TX,
				     (ucTargetBw < MAX_BW_NUM) ?
					     ucTargetBw : MAX_BW_NUM,
				     DEFAULT_CHANNEL_SWITCH_COUNT_BLOCK_TX,
				     bss->u4PrivateData);
			fgIsSwitching = TRUE;
		}
#if (CFG_P2P2_SUPPORT_GC_REQ_CSA == 1)
		else { /* GC */
			struct MSG_P2P_GC_CSA_REQUEST *prGcCsaParam;
			enum ENUM_CHNL_EXT eSco =
				nicGetSco(prAdapter, eTargetBand, u4TargetCh);
			uint8_t ucBw = p2pFuncGetMaxBw(prAdapter, eTargetBand,
						       FALSE);
			struct RF_CHANNEL_INFO rRfChnlInfo = {
				.eBand = eTargetBand,
				.u4CenterFreq1 = nicGetS1Freq(eTargetBand,
							      u4TargetCh,
							      eSco,
							      ucBw),
				.u4CenterFreq2 = nicGetS2Freq(eTargetBand,
							      u4TargetCh,
							      ucBw),
				.u2PriChnlFreq = nicGetCenterChFreq(eTargetBand,
							u4TargetCh, eSco, ucBw),
				.ucChnlBw = ucBw,
				.eSco = eSco,
				.ucChannelNum = u4TargetCh,
				.fgDFS = (eTargetBand == BAND_5G) ?
					rlmDomainIsDfsChnls(prAdapter,
						     u4TargetCh) : FALSE,
#if (CFG_SUPPORT_SAP_PUNCTURE == 1)
				.u2PunctBitmap = 0,
#endif
			};

#if (CFG_SUPPORT_WFD == 1 && CFG_SUPPORT_WFD_1NSS_BW40_CONFIG == 1)
			if (((eTargetBand == BAND_5G)
#if (CFG_SUPPORT_WIFI_6G == 1)
			|| (eTargetBand == BAND_6G)
#endif
			) &&
			(p2pFuncIsFixWfd1NssBw40(prAdapter,
				bss))) {
				rRfChnlInfo.ucChnlBw =
				((ucBw > MAX_BW_40MHZ) ?
				MAX_BW_40MHZ : ucBw);
			}
#endif
			prGcCsaParam = (struct MSG_P2P_GC_CSA_REQUEST *)
				cnmMemAlloc(prAdapter, RAM_TYPE_MSG,
					    sizeof(*prGcCsaParam));
			if (!prGcCsaParam) {
				DBGLOG(CCM, WARN, "Alloc msg %zu failed.\n",
					sizeof(*prGcCsaParam));
				goto exit;
			}
			prGcCsaParam->rMsgHdr.eMsgId =
				MID_MNY_P2P_GC_CSA_REQ;
			prGcCsaParam->ucBssIndex = bss->ucBssIndex;
			prGcCsaParam->fgBypassGcCsaCheck = FALSE;
			kalMemCopy(&prGcCsaParam->rRfChnlInfo, &rRfChnlInfo,
				   sizeof(rRfChnlInfo));

			mboxSendMsg(prAdapter, MBOX_ID_0,
				    (struct MSG_HDR *)prGcCsaParam,
				    MSG_SEND_METHOD_UNBUF);
		}
#endif /* CFG_P2P2_SUPPORT_GC_REQ_CSA */
	}

#if (CFG_P2P2_SUPPORT_GC_REQ_CSA == 1)
exit:
#endif /* CFG_P2P2_SUPPORT_GC_REQ_CSA */
	if (!fgIsSwitching)
		ccmChannelSwitchConsumer(prAdapter);
	else if (IS_BSS_APGO(bss)) {
		prAdapter->ucCcmSwitchingCnt++;
		DBGLOG(CCM, INFO, "switching channel triggered, count=%u\n",
		       prAdapter->ucCcmSwitchingCnt);
	}
}

void ccmChannelSwitchRetrigger(struct ADAPTER *prAdapter,
			       struct BSS_INFO *prBssInfo)
{
	if (prAdapter->ucCcmSwitchingCnt > 0)
		prAdapter->ucCcmSwitchingCnt--;

	/* do not support CSA by upper layer within CCM */
	if (LINK_IS_EMPTY(&prAdapter->rCcmCheckCsList))
		ccmChannelSwitchProducer(prAdapter, prBssInfo, __func__);
	else
		ccmChannelSwitchConsumer(prAdapter);
}

void ccmChannelSwitchMboxRetrigger(struct ADAPTER *prAdapter,
				   struct MSG_HDR *prMsgHdr)
{
	struct MSG_CCM_REQ *prMsg = (struct MSG_CCM_REQ *)prMsgHdr;

	ccmChannelSwitchRetrigger(prAdapter, prMsg->prBssInfo);

	cnmMemFree(prAdapter, prMsgHdr);
}

u_int8_t ccmIsGcCsaReqChanAcceptable(struct ADAPTER *prAdapter,
				     struct BSS_INFO *prBssInfo,
				     struct RF_CHANNEL_INFO *prTargetChnlInfo)
{
#if (CFG_P2P2_SUPPORT_GC_REQ_CSA == 1)
	struct WIFI_VAR *prWifiVar = &prAdapter->rWifiVar;
	struct BSS_INFO *aprOtherAliveBss[MAX_BSSID_NUM] = { 0 };
	uint8_t i, j = 0, num_2g = 0, num_5g = 0, num_6g = 0;
	u_int8_t fgMlo = FALSE, fgAccept;
	struct BSS_INFO *bss;

	if (prWifiVar->eP2pCcmMode == P2P_CCM_MODE_DISABLE)
		return FALSE;

	if (prTargetChnlInfo->eBand == prBssInfo->eBand &&
	    prTargetChnlInfo->ucChannelNum == prBssInfo->ucPrimaryChannel) {
		DBGLOG(CCM, WARN, "same band:%u ch %u, no need to CSA\n",
			prTargetChnlInfo->eBand,
			prTargetChnlInfo->ucChannelNum);
		return FALSE;
	}

	/* GC trigger GO CSA condition check:
	 *     1. Avoid ping-pong effect from different clients,
	 *        restrict to only 1 clients.
	 *     2. Check whether target band/channel is valid.
	 */
	if (prBssInfo->rStaRecOfClientList.u4NumElem > 1 ||
	    p2pFuncIsCsaAllowed(prAdapter, prBssInfo,
				prTargetChnlInfo->ucChannelNum,
				prTargetChnlInfo->eBand) != CSA_STATUS_SUCCESS)
		return FALSE;

#if (CFG_SUPPORT_802_11BE_MLO == 1)
	fgMlo = IS_MLD_BSSINFO_MULTI(mldBssGetByBss(prAdapter, prBssInfo));
#endif /* CFG_SUPPORT_802_11BE_MLO */

	/* Do NOT break MLO A+G rule, 2+5 & 2+6 */
	if (fgMlo) {
		if (prBssInfo->eBand == BAND_2G4 &&
		    prTargetChnlInfo->eBand != BAND_2G4) {
			fgAccept = FALSE;
			goto exit;
		} else if (prBssInfo->eBand != BAND_2G4 &&
			   prTargetChnlInfo->eBand == BAND_2G4) {
			fgAccept = FALSE;
			goto exit;
		}
	}

	BSS_FOR_EACH_ALIVE(prAdapter, bss, i) {
		if (bss == prBssInfo)
			continue;
		if (bss->eBand == BAND_2G4)
			num_2g++;
		else if (bss->eBand == BAND_5G)
			num_5g++;
#if (CFG_SUPPORT_WIFI_6G == 1)
		else if (bss->eBand == BAND_6G)
			num_6g++;
#endif /* CFG_SUPPORT_WIFI_6G */

		aprOtherAliveBss[j++] = bss;
	}

	if (j == 0) {
		fgAccept = TRUE;
		goto exit;
	} else {
		if (prTargetChnlInfo->eBand == BAND_2G4) {
			if (num_2g == 0) {
				fgAccept = TRUE;
				goto exit;
			}
		} else {
			if (num_5g == 0 && num_6g == 0) {
				fgAccept = TRUE;
				goto exit;
			}
		}
	}

	fgAccept = FALSE;
	for (i = 0; i < j; i++) {
		bss = aprOtherAliveBss[i];

		if (fgMlo) {
			if (bss->eHwBandIdx == prBssInfo->eHwBandIdx &&
			    bss->eBand == prTargetChnlInfo->eBand &&
			    bss->ucPrimaryChannel ==
			    prTargetChnlInfo->ucChannelNum) {
				fgAccept = TRUE;
				break;
			}
		} else {
			if (bss->eBand == prTargetChnlInfo->eBand &&
			    bss->ucPrimaryChannel ==
			    prTargetChnlInfo->ucChannelNum) {
				fgAccept = TRUE;
				break;
			}
		}
	}

exit:
	return fgAccept;
#else
	return FALSE;
#endif /* CFG_P2P2_SUPPORT_GC_REQ_CSA */
}

/*******************************************************************************
 *                                A + A Related
 *******************************************************************************
 */
uint32_t ccmAABwEnumToValue(uint8_t ucInputChnlBw)
{
	uint32_t u4OutputBw;

	if (ucInputChnlBw > MAX_BW_320_2MHZ)
		return 0;

	if (ucInputChnlBw == MAX_BW_320_1MHZ ||
		ucInputChnlBw == MAX_BW_320_2MHZ)
		u4OutputBw = 20 * BIT(4);
	else
		u4OutputBw = 20 * BIT(ucInputChnlBw);

	return u4OutputBw;
}

void ccmAAForbiddenRegionCal(struct ADAPTER *prAdapter,
			     struct RF_CHANNEL_INFO *rChnlInfo,
			     uint8_t *prForbiddenListLen,
			     uint16_t *prTargetBw,
			     struct CCM_AA_FOBIDEN_REGION_UNIT *arRegionOutput)
{
	uint32_t u4InputBw, u4TargetBw, u4RegionBw;
	uint32_t u4Freq = rChnlInfo->u4CenterFreq1;
	uint8_t  i;

	if (rChnlInfo->ucChnlBw == MAX_BW_320_1MHZ ||
	    rChnlInfo->ucChnlBw == MAX_BW_320_2MHZ)
		u4InputBw = 20 * BIT(4);
	else
		u4InputBw = 20 * BIT(rChnlInfo->ucChnlBw);

	DBGLOG(CCM, TRACE, "input: fc %u, bw %u, target: bw1 %u bw2 %u\n",
	       u4Freq, u4InputBw, prTargetBw[0], prTargetBw[1]);

	*prForbiddenListLen = 1;

	if (u4Freq <= CCM_5G_L_UPPER_BOUND) {
		u4TargetBw = prTargetBw[0];
		u4RegionBw = (u4InputBw + u4TargetBw) / 2;

		arRegionOutput[0].u4BoundForward1 =
			u4Freq + (4 * u4InputBw) + u4RegionBw;
		arRegionOutput[0].u4BoundIsolate =
			u4Freq + CCM_5G_L_H_ISOLATION_WIDTH + u4RegionBw;
		arRegionOutput[0].u4BoundForward2 =
			u4Freq + (4 * u4InputBw) - u4RegionBw;
		arRegionOutput[0].u4BoundInverse1 =
			u4Freq + (4 * u4TargetBw) + u4RegionBw;
		arRegionOutput[0].u4BoundInverse2 =
			u4Freq + (4 * u4TargetBw) - u4RegionBw;

		u4TargetBw = prTargetBw[1];
		if (u4TargetBw) {
			u4RegionBw = (u4InputBw + u4TargetBw) / 2;

			arRegionOutput[1].u4BoundForward1 =
				u4Freq + (4 * u4InputBw) + u4RegionBw;
			arRegionOutput[1].u4BoundIsolate =
				u4Freq + CCM_5G_6G_ISOLATION_WIDTH + u4RegionBw;
			arRegionOutput[1].u4BoundForward2 =
				u4Freq + (4 * u4InputBw) - u4RegionBw;
			arRegionOutput[1].u4BoundInverse1 =
				u4Freq + (4 * u4TargetBw) + u4RegionBw;
			arRegionOutput[1].u4BoundInverse2 =
				u4Freq + (4 * u4TargetBw) - u4RegionBw;

			(*prForbiddenListLen)++;
		}
	} else if (u4Freq <= CCM_5G_H_UPPER_BOUND) {
		u4TargetBw = prTargetBw[0];
		u4RegionBw = (u4InputBw + u4TargetBw) / 2;

		arRegionOutput[0].u4BoundForward1 =
			u4Freq - (4 * u4InputBw) + u4RegionBw;
		arRegionOutput[0].u4BoundForward2 =
			u4Freq - (4 * u4InputBw) - u4RegionBw;
		arRegionOutput[0].u4BoundIsolate =
			u4Freq - CCM_5G_L_H_ISOLATION_WIDTH - u4RegionBw;
		arRegionOutput[0].u4BoundInverse1 =
			u4Freq - (4 * u4TargetBw) + u4RegionBw;
		arRegionOutput[0].u4BoundInverse2 =
			u4Freq - (4 * u4TargetBw) - u4RegionBw;

		u4TargetBw = prTargetBw[1];
		if (u4TargetBw) {
			u4RegionBw = (u4InputBw + u4TargetBw) / 2;

			arRegionOutput[1].u4BoundForward1 =
				u4Freq + (4 * u4InputBw) + u4RegionBw;
			arRegionOutput[1].u4BoundIsolate =
				u4Freq + CCM_5G_6G_ISOLATION_WIDTH + u4RegionBw;
			arRegionOutput[1].u4BoundForward2 =
				u4Freq + (4 * u4InputBw) - u4RegionBw;
			arRegionOutput[1].u4BoundInverse1 =
				u4Freq + (4 * u4TargetBw) + u4RegionBw;
			arRegionOutput[1].u4BoundInverse2 =
				u4Freq + (4 * u4TargetBw) - u4RegionBw;

			(*prForbiddenListLen)++;
		}
	} else {
		u4TargetBw = prTargetBw[0];
		u4RegionBw = (u4InputBw + u4TargetBw) / 2;

		arRegionOutput[0].u4BoundForward1 =
			u4Freq - (4 * u4InputBw) + u4RegionBw;
		arRegionOutput[0].u4BoundForward2 =
			u4Freq - (4 * u4InputBw) - u4RegionBw;
		arRegionOutput[0].u4BoundIsolate =
			u4Freq - CCM_5G_6G_ISOLATION_WIDTH - u4RegionBw;
		arRegionOutput[0].u4BoundInverse1 =
			u4Freq - (4 * u4TargetBw) + u4RegionBw;
		arRegionOutput[0].u4BoundInverse2 =
			u4Freq - (4 * u4TargetBw) - u4RegionBw;
	}

	for (i = 0; i < *prForbiddenListLen; ++i) {
		DBGLOG(CCM, TRACE, "fw1:%u, fw2:%u, inv1:%u, inv2:%u, iso:%u\n",
			arRegionOutput[i].u4BoundForward1,
			arRegionOutput[i].u4BoundForward2,
			arRegionOutput[i].u4BoundInverse1,
			arRegionOutput[i].u4BoundInverse2,
			arRegionOutput[i].u4BoundIsolate);
	}
}

void ccmAAFillRangeInfo(struct RF_CHANNEL_INFO *prChnlInfo,
			struct CCM_AA_RANGE_INFO *prRange)
{
	prRange->u4CF = prChnlInfo->u4CenterFreq1;
	prRange->u2BwVal = ccmAABwEnumToValue(prChnlInfo->ucChnlBw);
	prRange->u4LB = prRange->u4CF - prRange->u2BwVal / 2;
	prRange->u4UB = prRange->u4CF + prRange->u2BwVal / 2;
	if (prRange->u4CF >= CCM_6G_LOWER_BOUND &&
	    prRange->u4CF <= CCM_6G_UPPER_BOUND)
		prRange->fgIs6g = TRUE;
	else
		prRange->fgIs6g = FALSE;
}

u_int8_t ccmAAAliasingCheck(struct CCM_AA_RANGE_INFO *prRangeDut,
			     struct CCM_AA_RANGE_INFO *prRangeRef)
{
	/* Dynamic Adjust Sample Rate */
#if (CFG_TBTC_DASR_MODE == 2) /* connac 5 */
	uint16_t u2DASRTable[] = { 40, 80, 160 };
#elif (CFG_TBTC_DASR_MODE == 1) /* DX5/DX6 */
	uint16_t u2DASRTable[] = { 40, 80 };
#else
	uint16_t u2DASRTable[1] = { 0 };
#endif
	uint8_t i, ucRateNum = 1;
	uint8_t ucDASRNum = sizeof(u2DASRTable) / sizeof(uint16_t);
	uint32_t u4LowLB, u4LowUB, u4HighLB, u4HighUB;
	uint32_t u4RefLB = prRangeRef->u4LB, u4RefUB = prRangeRef->u4UB;

	if (prRangeDut->u2BwVal == 20) /* BW20 has no aliasing limitation */
		return TRUE;

	for (i = 0; i < ucDASRNum; ++i) {
		if (u2DASRTable[i] == 0)	/* not support DASR */
			break;

		if (prRangeDut->u2BwVal == u2DASRTable[i])
			ucRateNum = 2;
	}

	for (i = 1; i <= ucRateNum; ++i) {
		u4LowLB = prRangeDut->u4LB - prRangeDut->u2BwVal * 4 * i;
		u4LowUB = prRangeDut->u4UB - prRangeDut->u2BwVal * 4 * i;
		u4HighLB = prRangeDut->u4LB + prRangeDut->u2BwVal * 4 * i;
		u4HighUB = prRangeDut->u4UB + prRangeDut->u2BwVal * 4 * i;

		if (!RANGE_OVERLAP(u4LowLB, u4LowUB, u4RefLB, u4RefUB) &&
		    !RANGE_OVERLAP(u4HighLB, u4HighUB, u4RefLB, u4RefUB))
			return TRUE;
	}

	return FALSE;
}

u_int8_t ccmAAIsolationCheck(struct CCM_AA_RANGE_INFO *prRange_l,
			     struct CCM_AA_RANGE_INFO *prRange_h)
{
	int16_t i2Iso;
	int32_t i4Diff;

	if (prRange_l->fgIs6g || prRange_h->fgIs6g)
		i2Iso = CCM_5G_6G_ISOLATION_WIDTH;
	else
		i2Iso = CCM_5G_L_H_ISOLATION_WIDTH;

	i4Diff = prRange_h->u4LB - prRange_l->u4UB;
	if (i4Diff > 0 && i4Diff >= i2Iso)
		return TRUE;
	else
		return FALSE;
}

u_int8_t ccmIsPreferAA(struct ADAPTER *prAdapter)
{
#if (CONFIG_BAND_NUM > 2)
	struct mt66xx_chip_info *prChipInfo = prAdapter->chip_info;
	u_int8_t fgIsAaDbdcEnable = prChipInfo->isAaDbdcEnable;

	if (ENUM_BAND_NUM > 2 &&
	    /* skyhawk sku1 */
	    fgIsAaDbdcEnable)
		return TRUE;
#endif
	return FALSE;
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief Check if the chnl can form A+A.
 */
/*----------------------------------------------------------------------------*/
u_int8_t ccmAAAvailableCheck(struct ADAPTER *prAdapter,
			     struct RF_CHANNEL_INFO *prChnlInfo1,
			     struct RF_CHANNEL_INFO *prChnlInfo2)
{
	struct CCM_AA_RANGE_INFO rRange_l, rRange_h;
	struct CCM_AA_RANGE_INFO *prRange_l = &rRange_l, *prRange_h = &rRange_h;
	u_int8_t fgIsoCheck, fgAliasingCheck_l, fgAliasingCheck_h;
	u_int8_t fgIsSkipAliasing = prAdapter->rWifiVar.fgEnMspBw320;
	u_int8_t ret = FALSE;

	/* 1. Check if A+A enabled and preferred */
	if (!ccmIsPreferAA(prAdapter))
		return FALSE;

	/* 2. Prepare data and find out the higher and lower range */
	ccmAAFillRangeInfo(prChnlInfo1, prRange_l);
	ccmAAFillRangeInfo(prChnlInfo2, prRange_h);

	if (prRange_l->u4UB > prRange_h->u4UB) {
		struct CCM_AA_RANGE_INFO *prRange_Tmp;

		prRange_Tmp = prRange_l;
		prRange_l = prRange_h;
		prRange_h = prRange_Tmp;
	}

	/* 3. Check A+A rules */
	/* 3.1 Isolation Channel Spacing */
	fgIsoCheck = ccmAAIsolationCheck(prRange_l, prRange_h);
	/* 3.2 ADC Aliasing Forbidden Spacing */
	fgAliasingCheck_l = ccmAAAliasingCheck(prRange_l, prRange_h);
	fgAliasingCheck_h = ccmAAAliasingCheck(prRange_h, prRange_l);

	if (fgIsSkipAliasing && fgIsoCheck)
		ret = TRUE;
	else if (!fgIsSkipAliasing &&
		 fgIsoCheck && fgAliasingCheck_l && fgAliasingCheck_h)
		ret = TRUE;

	if (!ret)
		DBGLOG(CCM, LOUD,
		       "AA check fail, iso=%u, alias_l=%u, alias_h=%u [Lower] FC=%u, BW=%u, LB=%u, UB=%u [Upper] FC=%u, BW=%u, LB=%u, UB=%u\n",
		       fgIsoCheck, fgAliasingCheck_l, fgAliasingCheck_h,
		       prRange_l->u4CF, prRange_l->u2BwVal,
		       prRange_l->u4LB, prRange_l->u4UB,
		       prRange_h->u4CF, prRange_h->u2BwVal,
		       prRange_h->u4LB, prRange_h->u4UB);

	return ret;
}

#endif /* CFG_SUPPORT_CCM */
