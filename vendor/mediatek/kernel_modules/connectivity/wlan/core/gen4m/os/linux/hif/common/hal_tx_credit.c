// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#include "precomp.h"
#include "mt66xx_reg.h"
#include "hal_dmashdl_common.h"
#include "hal_tx_credit.h"

#if (CFG_TX_HIF_CREDIT_FEATURE == 1)
void halRefillRunTxCredit(struct ADAPTER *prAdapter)
{
	struct GL_HIF_INFO *prHifInfo = NULL;
	struct HIF_TX_INFO *prHifTxInfo;
	uint32_t u4Idx;
	uint32_t u4MaxNum = MAX_BSSID_NUM;
	prHifInfo = &prAdapter->prGlueInfo->rHifInfo;
	prHifTxInfo = &prHifInfo->rHifTxInfo;

#if (CFG_SUPPORT_TX_PATH_GROUP_MODE == 1)
	u4MaxNum = GET_TGROUP_MAX_NUM(prAdapter);

	if (u4MaxNum != (CFG_STA_REC_NUM + 1) &&
		u4MaxNum != MAX_BSSID_NUM)
		return;
#endif

	for (u4Idx = 0; u4Idx < u4MaxNum; u4Idx++) {
#if (CFG_SUPPORT_TX_PATH_GROUP_MODE == 1)
		if (GET_TGROUP_MODE(prAdapter) == TGROUP_STAREC) {
			if (!cnmGetStaRecByIndex(prAdapter, u4Idx) &&
				(u4Idx != BMC_STA_REC_QUE_IDX))
				continue;
		}
#endif
		prHifTxInfo->u4RunTxCredit[u4Idx] =
			halGetTxCredit(prAdapter, u4Idx);
	}

}

uint32_t halGetTxCredit(struct ADAPTER *prAdapter, uint8_t ucIndex)
{
	struct GL_HIF_INFO *prHifInfo = NULL;
	struct HIF_TX_INFO *prHifTxInfo;
	uint8_t ucTxPathGroupMode = TGROUP_BSS;
	uint32_t u4TxGroupCnt = 0;

	prHifInfo = &prAdapter->prGlueInfo->rHifInfo;
	prHifTxInfo = &prHifInfo->rHifTxInfo;

	ucTxPathGroupMode = prAdapter->rTxPathConfig.ucTxPathGroupMode;

	if (!prHifTxInfo->fgEnAdjustCtrl) {
		if (ucTxPathGroupMode == TGROUP_BSS)
			return prHifTxInfo->u4MaxTxCredit[
					TX_CREDIT_CLASS_BSS];
		else if (ucTxPathGroupMode == TGROUP_STAREC)
			return prHifTxInfo->u4MaxTxCredit[
					TX_CREDIT_CLASS_STAREC];
		else
			return 0;
	}

	if (ucTxPathGroupMode == TGROUP_BSS) {
		if (ucIndex >= MAX_TGROUP_NUM ||
			ucIndex >= MAX_BSSID_NUM)
			return 0;

		u4TxGroupCnt =
		HIF_TX_GET_BSS_CNT(prHifTxInfo, ucIndex);

		if (u4TxGroupCnt >
			prHifTxInfo->u4TxCredit[ucIndex])
			return 0;

		return prHifTxInfo->u4TxCredit[ucIndex] -
			u4TxGroupCnt;
	} else if (ucTxPathGroupMode == TGROUP_STAREC) {
		if (ucIndex >= MAX_TGROUP_NUM ||
			ucIndex >= (CFG_STA_REC_NUM + 1))
			return 0;

		u4TxGroupCnt =
		HIF_TX_GET_STA_REC_CNT(prHifTxInfo, ucIndex);

		if (u4TxGroupCnt >
			prHifTxInfo->u4TxCredit[ucIndex])
			return 0;

		return prHifTxInfo->u4TxCredit[ucIndex] -
			u4TxGroupCnt;
	} else
		return 0;
}

void halSetAdjustCtrlMode(struct ADAPTER *prAdapter,
	enum ENUM_CREDIT_ADJUST_CTRL_MODE u4Mode)
{
	struct GL_HIF_INFO *prHifInfo = NULL;
	struct HIF_TX_INFO *prHifTxInfo;
	uint32_t u4EnAdjustCtrlMode = 0;

	prHifInfo = &prAdapter->prGlueInfo->rHifInfo;
	prHifTxInfo = &prHifInfo->rHifTxInfo;

	u4EnAdjustCtrlMode = prHifTxInfo->u4EnAdjustCtrlMode;

	u4EnAdjustCtrlMode |= BIT(u4Mode);

	if (prHifTxInfo->u4EnAdjustCtrlMode != u4EnAdjustCtrlMode)
		DBGLOG(HAL, DEBUG, "u4EnAdjustCtrlMode[%u].\n",
				u4EnAdjustCtrlMode);

	prHifTxInfo->u4EnAdjustCtrlMode = u4EnAdjustCtrlMode;
}

void halClearAdjustCtrlMode(struct ADAPTER *prAdapter,
	enum ENUM_CREDIT_ADJUST_CTRL_MODE u4Mode)
{
	struct GL_HIF_INFO *prHifInfo = NULL;
	struct HIF_TX_INFO *prHifTxInfo;
	uint32_t u4EnAdjustCtrlMode = 0;

	prHifInfo = &prAdapter->prGlueInfo->rHifInfo;
	prHifTxInfo = &prHifInfo->rHifTxInfo;

	u4EnAdjustCtrlMode = prHifTxInfo->u4EnAdjustCtrlMode;

	u4EnAdjustCtrlMode &= ~BIT(u4Mode);

	if (prHifTxInfo->u4EnAdjustCtrlMode != u4EnAdjustCtrlMode)
		DBGLOG(HAL, DEBUG, "u4EnAdjustCtrlMode[%u].\n",
				u4EnAdjustCtrlMode);

	prHifTxInfo->u4EnAdjustCtrlMode = u4EnAdjustCtrlMode;
}

uint8_t halGetAdjustCtrlMode(struct ADAPTER *prAdapter,
	enum ENUM_CREDIT_ADJUST_CTRL_MODE u4Mode)
{
	struct GL_HIF_INFO *prHifInfo = NULL;
	struct HIF_TX_INFO *prHifTxInfo;
	uint32_t u4EnAdjustCtrlMode = 0;
	uint32_t u4ModeEnabled = 0;

	prHifInfo = &prAdapter->prGlueInfo->rHifInfo;
	prHifTxInfo = &prHifInfo->rHifTxInfo;

	u4EnAdjustCtrlMode = prHifTxInfo->u4EnAdjustCtrlMode;

	u4ModeEnabled = (u4EnAdjustCtrlMode & BIT(u4Mode)) >> u4Mode;

	return u4ModeEnabled;
}

void halSetAdjustCtrl(struct ADAPTER *prAdapter, bool fgEn)
{
	struct GL_HIF_INFO *prHifInfo = NULL;
	struct HIF_TX_INFO *prHifTxInfo;

	prHifInfo = &prAdapter->prGlueInfo->rHifInfo;
	prHifTxInfo = &prHifInfo->rHifTxInfo;

	if (prHifTxInfo->fgEnAdjustCtrl != fgEn)
		DBGLOG(HAL, DEBUG, "fgEnAdjustCtrl[%u].\n", fgEn);

	prHifTxInfo->fgEnAdjustCtrl = fgEn;
}

static bool halIsHighCreditUsage(uint32_t u4Credit, uint32_t u4Used)
{
	if (u4Credit == 0)
		return FALSE;

	return (u4Used * 100 / u4Credit) > HIF_TX_CREDIT_HIGH_USAGE;
}

static bool halIsLowCreditUsage(uint32_t u4Credit, uint32_t u4Used)
{
	if (u4Credit == 0)
		return FALSE;

	return (u4Used * 100 / u4Credit) < HIF_TX_CREDIT_LOW_USAGE;
}

static bool halIsUsageGreater(uint32_t u4Denom,
		uint32_t u4Nume, uint32_t u4Existe)
{
	if (u4Denom  == 0)
		return FALSE;

	return (u4Nume * 1000 / u4Denom) > u4Existe;
}

static bool halIsUsageLess(uint32_t u4Denom,
		uint32_t u4Nume, uint32_t u4Existe)
{
	if (u4Denom  == 0)
		return FALSE;

	return (u4Nume * 1000 / u4Denom) < u4Existe;
}

u_int8_t halTxIsCreditCntFull(uint32_t u4TxCredit)
{
	if (u4TxCredit == 0)
		return TRUE;
	else
		return FALSE;
}

uint32_t halTxCheckCreditAndConsume(
	struct ADAPTER *prAdapter,
	struct MSDU_INFO *prMsduInfo)
{
	uint8_t ucTxPathGroupIdx;
	struct GL_HIF_INFO *prHifInfo;
	struct HIF_TX_INFO *prHifTxInfo;

	if (!prAdapter || !prMsduInfo)
		return WLAN_STATUS_FAILURE;

	ucTxPathGroupIdx = nicTxGetTxPathGroupIdx(prAdapter, prMsduInfo);
	prHifInfo = &prAdapter->prGlueInfo->rHifInfo;
	prHifTxInfo = &prHifInfo->rHifTxInfo;

#if (CFG_SUPPORT_TX_RES_FAIRNESS == 1)
#if (CFG_SUPPORT_TX_PATH_GROUP_MODE == 1)
	if ((GET_TGROUP_MODE(prAdapter) == TGROUP_STAREC) &&
		(ucTxPathGroupIdx == BMC_STA_REC_QUE_IDX)) {
		prHifTxInfo->u4TGroupTxHifCnt[ucTxPathGroupIdx]++;
		return WLAN_STATUS_SUCCESS;
	}
#endif
	if (!prHifTxInfo->fgEnTxCredit[ucTxPathGroupIdx]) {
		prHifTxInfo->u4TGroupTxHifCnt[ucTxPathGroupIdx]++;
		return WLAN_STATUS_SUCCESS;
	}
#endif

	if (ucTxPathGroupIdx < MAX_TGROUP_NUM) {
		if (halTxIsCreditCntFull(
			prHifTxInfo->u4RunTxCredit[ucTxPathGroupIdx])) {
			return WLAN_STATUS_FAILURE;
		}

		prHifTxInfo->u4RunTxCredit[ucTxPathGroupIdx]--;
#if (CFG_SUPPORT_TX_RES_FAIRNESS == 1)
		prHifTxInfo->u4TGroupTxHifCnt[ucTxPathGroupIdx]++;
#endif
	}
	return WLAN_STATUS_SUCCESS;
}

#if (CFG_WFD_SCC_BALANCE_SUPPORT == 1)
int32_t halWFDBssBalanceGetBssCntCfg(struct ADAPTER *prAdapter)
{
	return prAdapter->rWifiVar.i4BssCount[0];
}
#endif

#if (CFG_SUPPORT_TX_RES_FAIRNESS == 1)
u_int8_t halGetHifPortMapping(struct ADAPTER *prAdapter,
	uint32_t u4TgroupIdx)
{
	struct TX_PATH_CONFIG *prTxPathConfig = &prAdapter->rTxPathConfig;
	struct STA_RECORD *prStaRec;
	struct BSS_INFO *prBssInfo;
	uint8_t ucBssIdx = 0;

	if (prTxPathConfig->ucTxPathGroupMode == TGROUP_STAREC) {
		/* Tx Group Index is STAREC index */
		prStaRec = cnmGetStaRecByIndex(prAdapter, u4TgroupIdx);
		if (!prStaRec)
			return ENUM_DMASHDL_GROUP_NUM;
		ucBssIdx = prStaRec->ucBssIndex;
	} else {
		/* Tx Group Index is BSS index */
		ucBssIdx = (uint8_t) u4TgroupIdx;
	}

	if (IS_BSS_INDEX_VALID(ucBssIdx)) {
		prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIdx);
		/* only support PCIe for now*/
		return HAL_GET_PORT_MAPPING_BY_WMM(prAdapter,
					prBssInfo->ucWmmQueSet);
	}

	return ENUM_DMASHDL_GROUP_NUM;
}

void halUpdateTrafficCounters(struct ADAPTER *prAdapter,
	uint8_t *ucAdjustAction, uint8_t *ucTrafficTxNum)
{
	struct GL_HIF_INFO *prHifInfo = NULL;
	struct HIF_TX_INFO *prHifTxInfo;
	uint32_t u4Idx;
	uint8_t ucPortIdx;
	uint32_t u4MaxNum = MAX_BSSID_NUM;

#if (CFG_SUPPORT_TX_PATH_GROUP_MODE == 1)
	u4MaxNum = GET_TGROUP_MAX_NUM(prAdapter);

	if (u4MaxNum != (CFG_STA_REC_NUM + 1) &&
		u4MaxNum != MAX_BSSID_NUM)
		return;
#endif

	prHifInfo = &prAdapter->prGlueInfo->rHifInfo;
	prHifTxInfo = &prHifInfo->rHifTxInfo;

	for (u4Idx = 0; u4Idx < u4MaxNum; u4Idx++) {

		ucPortIdx = halGetHifPortMapping(prAdapter, u4Idx);

		if (ucPortIdx >= ENUM_DMASHDL_GROUP_NUM)
			continue;

		if (ucAdjustAction[ucPortIdx] == FAIR_ADJ_ACTION_ADJUST)
			prHifTxInfo->last_update_jiffies = jiffies;
		else if (ucAdjustAction[ucPortIdx] == FAIR_ADJ_ACTION_RESET)
			prHifTxInfo->last_reset_jiffies = jiffies;

		if ((ucAdjustAction[ucPortIdx] == FAIR_ADJ_ACTION_ADJUST) ||
			(ucAdjustAction[ucPortIdx] == FAIR_ADJ_ACTION_RESET)) {
			prHifTxInfo->u4TGroupTxHifCnt[u4Idx] = 0;
			prHifTxInfo->u4TGroupTxDoneCnt[u4Idx] = 0;
			prHifTxInfo->u4TGroupTxDoneCntAll[ucPortIdx] = 0;
#if (CFG_TX_HIF_CREDIT_TXS_BASED == 1)
			prHifTxInfo->fgIsNoTxDone[u4Idx] = TRUE;
#endif
		}
	}

	for (u4Idx = 0; u4Idx < HAL_MAX_TX_PORT_NUM; u4Idx++) {
		if (!HAL_IS_VALID_DATA_PORT(prAdapter, u4Idx))
			continue;
		prHifTxInfo->ucPrevTrafficTxNum[u4Idx] = ucTrafficTxNum[u4Idx];
#if (CFG_SUPPORT_TX_RES_FAIRNESS_LAG_TEST == 1)
		if (ucAdjustAction[u4Idx] != FAIR_ADJ_ACTION_NO_ACTION) {
			prHifTxInfo->u4TGroupTxDoneCntAllAvg[u4Idx] =
			(prHifTxInfo->u4TGroupTxDoneCntAllAvg[u4Idx] +
			prHifTxInfo->u4TGroupTxDoneCntAll[u4Idx]) / 2;
		}
#endif
	}

}

void halUpdateTxDoneCount(struct HIF_TX_INFO *prHifTxInfo,
	uint32_t u4Idx, uint8_t ucPathTxPortIdx, uint32_t u4Delta)
{
	prHifTxInfo->u4TGroupTxDoneCnt[u4Idx] += u4Delta;
	prHifTxInfo->u4TGroupTxDoneCntAll[ucPathTxPortIdx] += u4Delta;
}

uint32_t halTxResFairnessCredit(struct HIF_TX_INFO *prHifTxInfo,
	uint8_t ucTrafficTxNum, uint32_t u4GroupIdx, uint32_t u4RingIdx,
	uint32_t u4DmaGroupMaxQuota, uint32_t u4MinCredit,
	uint8_t fgResetCredit)
{
	uint32_t u4NewTxCredit = 0;
	uint32_t u4RemainGroupQuota = 0;
	uint8_t fgReserveMinQuota = TRUE;

	if (!prHifTxInfo)
		return u4NewTxCredit;

	if (u4GroupIdx >= MAX_TGROUP_NUM ||
		u4RingIdx >= ENUM_DMASHDL_GROUP_NUM)
		return u4NewTxCredit;

	if (ucTrafficTxNum == 0)
		return u4MinCredit;

	if (u4DmaGroupMaxQuota >= u4MinCredit * ucTrafficTxNum)
		fgReserveMinQuota = TRUE;
	else
		fgReserveMinQuota = FALSE;

	if (fgReserveMinQuota)
		u4RemainGroupQuota = u4DmaGroupMaxQuota -
			(u4MinCredit * ucTrafficTxNum);
	else
		u4RemainGroupQuota = u4DmaGroupMaxQuota;

	if (fgResetCredit ||
		!fgReserveMinQuota ||
		prHifTxInfo->u4TGroupTxDoneCntAll[u4RingIdx] == 0) {
		u4NewTxCredit = u4RemainGroupQuota / ucTrafficTxNum;
	} else {
		u4NewTxCredit = (uint32_t)(
		(uint64_t) u4RemainGroupQuota *
		(uint64_t) prHifTxInfo->u4TGroupTxDoneCnt[u4GroupIdx] /
		(uint64_t) prHifTxInfo->u4TGroupTxDoneCntAll[u4RingIdx]);
	}

	if (fgReserveMinQuota)
		u4NewTxCredit += u4MinCredit;

	if (u4NewTxCredit < u4MinCredit)
		u4NewTxCredit = u4MinCredit;

	return u4NewTxCredit;
}

void halCalcFairnessTxCredit(struct ADAPTER *prAdapter,
	struct HIF_TX_INFO *prHifTxInfo, uint8_t ucTrafficTxNum,
	uint8_t ucAdjustAction, uint32_t u4Idx, uint8_t ucPathTxPortIdx,
	uint8_t ucTxCreditClass, uint16_t u2DmaGroupMaxQuota,
	uint8_t fgTrafficControl,
	uint32_t *pu4Credit, uint8_t *pfgEnableTxCredit, uint8_t *pfgAdjustDone)
{
	if (ucTrafficTxNum > 1 && prAdapter->rWifiVar.fgTxFairness) {
		if (ucAdjustAction != FAIR_ADJ_ACTION_NO_ACTION) {
			*pu4Credit = halTxResFairnessCredit(
				prHifTxInfo,
				ucTrafficTxNum,
				u4Idx,
				ucPathTxPortIdx,
				u2DmaGroupMaxQuota,
				prHifTxInfo->u4MinTxFairCredit[ucTxCreditClass],
				ucAdjustAction >> 1);
		}
		if (fgTrafficControl)
			*pfgEnableTxCredit = TRUE;
		else
			*pfgEnableTxCredit = FALSE;
		*pfgAdjustDone = TRUE;
	} else {
		if (*pu4Credit == 0)
			*pu4Credit =
			prHifTxInfo->u4MaxTxCredit[ucTxCreditClass];
		*pfgEnableTxCredit = FALSE;
		*pfgAdjustDone = TRUE;
	}
}
#endif /* CFG_SUPPORT_TX_RES_FAIRNESS */

bool halCalcBssDeltaCount(struct ADAPTER *prAdapter,
	struct HIF_TX_INFO *prHifTxInfo, uint32_t u4Idx,
	uint32_t *pu4Used, uint32_t *pu4Delta)
{
	uint8_t ucBssIndex;

	ucBssIndex = nicTxGetBssIndexByTxPathGroupIdx(prAdapter, u4Idx);
	if (ucBssIndex >= MAX_BSSID_NUM)
		return false;

	*pu4Used = HIF_TX_GET_BSS_CNT(prHifTxInfo, ucBssIndex);
	*pu4Delta = 0;

	if (HIF_TX_GET_LAST_BSS_CNT(prHifTxInfo, ucBssIndex) >
		*pu4Used)
		*pu4Delta =
		(HIF_TX_GET_LAST_BSS_CNT(prHifTxInfo, ucBssIndex) -
		*pu4Used);

	return true;
}

bool halCalcStaRecDeltaCount(struct ADAPTER *prAdapter,
	struct HIF_TX_INFO *prHifTxInfo, uint32_t u4Idx,
	uint32_t *pu4Used, uint32_t *pu4Delta)
{
	uint8_t ucStaRecIndex;

	ucStaRecIndex = nicTxGetStarecIndexByTxPathGroupIdx(prAdapter, u4Idx);
	if (ucStaRecIndex >= CFG_STA_REC_NUM)
		return false;

	*pu4Used = HIF_TX_GET_STA_REC_CNT(prHifTxInfo, ucStaRecIndex);
	*pu4Delta = 0;

	if (HIF_TX_GET_LAST_STA_REC_CNT(prHifTxInfo, ucStaRecIndex) >
		*pu4Used)
		*pu4Delta =
		(HIF_TX_GET_LAST_STA_REC_CNT(prHifTxInfo, ucStaRecIndex) -
		*pu4Used);

	return true;
}

bool halCalcCreditClassDelta(struct ADAPTER *prAdapter,
	struct HIF_TX_INFO *prHifTxInfo, uint32_t u4Idx,
	uint8_t ucTxCreditClass, uint32_t *pu4Used, uint32_t *pu4Delta)
{
	if (ucTxCreditClass == TX_CREDIT_CLASS_BSS) {
		return halCalcBssDeltaCount(prAdapter, prHifTxInfo, u4Idx,
			pu4Used, pu4Delta);
	} else if (ucTxCreditClass == TX_CREDIT_CLASS_STAREC) {
		return halCalcStaRecDeltaCount(prAdapter, prHifTxInfo, u4Idx,
			pu4Used, pu4Delta);
	}
	return false;
}

#if (CFG_SUPPORT_TX_RES_FAIRNESS == 1)

void halCountBssTrafficTxNum(struct ADAPTER *prAdapter,
	uint8_t *ucTrafficTxNum)
{
	struct HIF_TX_INFO *prHifTxInfo =
		&prAdapter->prGlueInfo->rHifInfo.rHifTxInfo;
	uint32_t u4Idx;
	uint8_t ucPathTxPortIdx;

	for (u4Idx = 0; u4Idx < MAX_BSSID_NUM; u4Idx++) {
		if (HIF_TX_GET_BSS_CNT(
				prHifTxInfo, u4Idx) > 0) {
			ucPathTxPortIdx =
				halGetHifPortMapping(prAdapter, u4Idx);
			if (ucPathTxPortIdx != ENUM_DMASHDL_GROUP_NUM)
				ucTrafficTxNum[ucPathTxPortIdx]++;
		}
	}
}

void halCountStaRecTrafficTxNum(struct ADAPTER *prAdapter,
	uint8_t *ucTrafficTxNum)
{
	struct HIF_TX_INFO *prHifTxInfo =
		&prAdapter->prGlueInfo->rHifInfo.rHifTxInfo;
	uint32_t u4Idx;
	uint8_t ucPathTxPortIdx;

	GLUE_SET_REF_CNT(prHifTxInfo->u4TxTrafficBitmap,
		prHifTxInfo->u4PrevTxTrafficBitmap);

	for (u4Idx = 0; u4Idx < CFG_STA_REC_NUM; u4Idx++) {
#if (CFG_SUPPORT_TX_RES_FAIRNESS_LAG_TEST == 1)
		if (HIF_TX_GET_LAST_STA_REC_CNT(
				prHifTxInfo, u4Idx) > 0 ||
			GLUE_GET_REF_CNT(
			prHifTxInfo->u4TGroupTxDoneCnt[u4Idx]) > 0) {
#else
		if (HIF_TX_GET_STA_REC_CNT(
				prHifTxInfo, u4Idx) > 0) {
#endif
			ucPathTxPortIdx =
				halGetHifPortMapping(prAdapter, u4Idx);
			if (ucPathTxPortIdx != ENUM_DMASHDL_GROUP_NUM)
				ucTrafficTxNum[ucPathTxPortIdx]++;
			GLUE_SET_REF_CNT(
			prHifTxInfo->u4TxTrafficBitmap | BIT(u4Idx),
			prHifTxInfo->u4TxTrafficBitmap);
		} else {
			GLUE_SET_REF_CNT(
			prHifTxInfo->u4TxTrafficBitmap & ~BIT(u4Idx),
			prHifTxInfo->u4TxTrafficBitmap);
		}
	}
}

void halDeterminePortAdjustAction(struct ADAPTER *prAdapter,
	struct HIF_TX_INFO *prHifTxInfo,
	uint8_t *ucTrafficTxNum, uint8_t *ucAdjustAction)
{
	uint32_t u4Idx;

	for (u4Idx = 0; u4Idx < HAL_MAX_TX_PORT_NUM; u4Idx++) {
		if (!HAL_IS_VALID_DATA_PORT(prAdapter, u4Idx))
			continue;

		if ((prHifTxInfo->ucPrevTrafficTxNum[u4Idx] !=
			ucTrafficTxNum[u4Idx]) &&
			(time_after(jiffies,
			prHifTxInfo->last_reset_jiffies +
			msecs_to_jiffies(TX_FAIRNESS_UPDATE_PERIOD_MS))))
			ucAdjustAction[u4Idx] = FAIR_ADJ_ACTION_RESET;
		else if (time_after(jiffies,
			prHifTxInfo->last_update_jiffies +
			msecs_to_jiffies(TX_FAIRNESS_UPDATE_PERIOD_MS)))
			ucAdjustAction[u4Idx] = FAIR_ADJ_ACTION_ADJUST;
		else
			ucAdjustAction[u4Idx] = FAIR_ADJ_ACTION_NO_ACTION;
	}
}

void halUpdatePortTrafficCount(struct ADAPTER *prAdapter,
	struct HIF_TX_INFO *prHifTxInfo, uint8_t ucTxCreditClass,
	uint8_t *ucTrafficTxNum, uint8_t *ucAdjustAction)
{
	uint32_t u4Idx;

	for (u4Idx = 0; u4Idx < ENUM_DMASHDL_GROUP_NUM; u4Idx++) {
		ucTrafficTxNum[u4Idx] = 0;
		ucAdjustAction[u4Idx] = FAIR_ADJ_ACTION_NO_ACTION;
	}

	if (ucTxCreditClass == TX_CREDIT_CLASS_BSS)
		halCountBssTrafficTxNum(prAdapter, ucTrafficTxNum);
	else if (ucTxCreditClass == TX_CREDIT_CLASS_STAREC)
		halCountStaRecTrafficTxNum(prAdapter, ucTrafficTxNum);
	else
		return;

	if (halGetAdjustCtrlMode(prAdapter, CREDIT_RES_FAIRNESS_MODE)) {
		halDeterminePortAdjustAction(prAdapter,
			prHifTxInfo, ucTrafficTxNum,
			ucAdjustAction);
	}
}

#if (CFG_SUPPORT_TX_RES_FAIRNESS_LAG_TEST == 1)
static void halTxCreditLagTestUpdateIdx(struct HIF_TX_INFO *prHifTxInfo,
	uint32_t u4MaxNum)
{
	uint32_t u4Idx, i;

	if (prHifTxInfo->u4TxTrafficBitmap !=
		prHifTxInfo->u4PrevTxTrafficBitmap) {
		prHifTxInfo->u4LagTesteeBitmap = 0;
		prHifTxInfo->u4LagTestState = LAG_TEST_IDLE;
	} else if (prHifTxInfo->u4LagTesteeBitmap == 0 &&
		prHifTxInfo->u4LagTestState == LAG_TEST_IDLE) {
		u4Idx = prHifTxInfo->u4LagTestServiceIdx;
		u4Idx = (u4Idx + 1) % u4MaxNum;

		for (i = 0; i < u4MaxNum; i++) {
			if ((prHifTxInfo->u4TxTrafficBitmap & BIT(u4Idx)) == 0)
				u4Idx = (u4Idx + 1) % u4MaxNum;
			else
				break;
		}
		if ((prHifTxInfo->u4TxTrafficBitmap & BIT(u4Idx)) != 0) {
			prHifTxInfo->u4LagTestServiceIdx = u4Idx;
			prHifTxInfo->u4LagTestState = LAG_TEST_READY;
			DBGLOG(HAL, STATE,
			"[LAG_TEST] update service IDX : %u\n",
			prHifTxInfo->u4LagTestServiceIdx);
		}
	}
}

void halTxCreditLagTest(struct HIF_TX_INFO *prHifTxInfo,
	uint32_t u4Idx, uint8_t ucPathTxPortIdx,
	uint8_t fgEnableTxCredit, uint8_t *pfgTrafficControl)
{
	uint8_t fgTrafficControl = *pfgTrafficControl;
	uint32_t u4Avg = 0;
	uint32_t u4TH = 0;

	if (u4Idx != prHifTxInfo->u4LagTestServiceIdx) {
		*pfgTrafficControl = fgTrafficControl;
		return;
	}

	u4Avg = prHifTxInfo->u4TGroupTxDoneCntAllAvg[ucPathTxPortIdx];
	u4TH = prHifTxInfo->u4LagTestTH[ucPathTxPortIdx];

	if (prHifTxInfo->u4LagTestState == LAG_TEST_READY) {
		if (prHifTxInfo->u4LagTesteeBitmap == 0) {
			prHifTxInfo->u4LagTesteeBitmap |= BIT(u4Idx);
			prHifTxInfo->u4LagTestTH[ucPathTxPortIdx] = u4Avg;
			fgTrafficControl = fgEnableTxCredit ? FALSE : TRUE;
			prHifTxInfo->u4LagTestState = LAG_TEST_RUNNING;
			prHifTxInfo->u4LagTestCnt = 0;
			DBGLOG(HAL, STATE,
"[LAG_TEST] IDX[%u] (READY->RUNNING) TrafficCtrl[%d->%d]\n",
				u4Idx, ~fgTrafficControl, fgTrafficControl);
		}
	} else if (prHifTxInfo->u4LagTestState == LAG_TEST_RUNNING) {
		if (prHifTxInfo->u4LagTesteeBitmap & BIT(u4Idx)) {
			if (prHifTxInfo->u4LagTestCnt > LAG_TEST_CNT_TH) {
				if (u4Avg > (u4TH * 95 / 100)) {
					fgTrafficControl = fgEnableTxCredit;
					DBGLOG(HAL, STATE,
"[LAG_TEST] IDX[%u] (RUNNING->DONE) TEST DONE, TrafficCtrl[%d] (Avg[%u] > TH[%u])\n",
						u4Idx, fgTrafficControl,
						u4Avg, u4TH);

				prHifTxInfo->u4LagTesteeBitmap &= ~BIT(u4Idx);
				prHifTxInfo->u4LagTestTH[ucPathTxPortIdx] = 0;
				prHifTxInfo->u4LagTestState = LAG_TEST_IDLE;
				prHifTxInfo->u4LagTestCnt = 0;
				} else {
					fgTrafficControl = fgEnableTxCredit ?
						FALSE : TRUE;
					prHifTxInfo->u4LagTestState =
						LAG_TEST_WAIT_RECOVERY;
					prHifTxInfo->u4LagTestCnt = 0;
					DBGLOG(HAL, STATE,
"[LAG_TEST] IDX[%u] (RUNNING->RECOVERY) TEST FAIL, TrafficCtrl[%d->%d] (Avg[%u] < TH[%u])\n",
						u4Idx, ~fgTrafficControl,
						fgTrafficControl,
						u4Avg, u4TH);
				}
			} else {
				fgTrafficControl = fgEnableTxCredit;
				prHifTxInfo->u4LagTestCnt++;
				DBGLOG(HAL, STATE,
"[LAG_TEST] IDX[%u] (RUNNING) TESTING(%d), TrafficCtrl[%d]\n",
					u4Idx,
					(LAG_TEST_CNT_TH -
					prHifTxInfo->u4LagTestCnt),
					fgTrafficControl);
			}
		} else {
			prHifTxInfo->u4LagTestTH[ucPathTxPortIdx] = 0;
			prHifTxInfo->u4LagTestState = LAG_TEST_IDLE;
			fgTrafficControl = fgEnableTxCredit;
			DBGLOG(HAL, STATE,
"[LAG_TEST] IDX[%u] (IDLE) NOT TESTEE, TrafficCtrl[%d]\n",
				u4Idx, fgTrafficControl);
		}
	} else if (prHifTxInfo->u4LagTestState == LAG_TEST_WAIT_RECOVERY) {
		if (prHifTxInfo->u4LagTesteeBitmap & BIT(u4Idx)) {
			if (prHifTxInfo->u4LagTestCnt > LAG_TEST_CNT_TH) {
				DBGLOG(HAL, STATE,
"[LAG_TEST] IDX[%u] (RECOVERY->IDLE) RECOVERY END, TrafficCtrl[%d] (Avg[%u],TH[%u])\n",
					u4Idx, fgEnableTxCredit,
					u4Avg, u4TH);

				prHifTxInfo->u4LagTesteeBitmap &= ~BIT(u4Idx);
				prHifTxInfo->u4LagTestTH[ucPathTxPortIdx] = 0;
				prHifTxInfo->u4LagTestState = LAG_TEST_IDLE;
			} else {
				prHifTxInfo->u4LagTestCnt++;
				DBGLOG(HAL, STATE,
"[LAG_TEST] IDX[%u] (RECOVERY) TESTING(%d), TrafficCtrl[%d]\n",
					u4Idx,
					(LAG_TEST_CNT_TH -
					prHifTxInfo->u4LagTestCnt),
					fgTrafficControl);
			}
		}
	}

	*pfgTrafficControl = fgTrafficControl;
}
#endif /* CFG_SUPPORT_TX_RES_FAIRNESS_LAG_TEST */

#endif  /* CFG_SUPPORT_TX_RES_FAIRNESS */

void halAdjustTxCredit(struct ADAPTER *prAdapter, uint8_t ucTxCreditClass)
{
	struct GL_HIF_INFO *prHifInfo = NULL;
	struct HIF_TX_INFO *prHifTxInfo;
	uint8_t ucBssIndex = 0;
	uint32_t u4Credit, u4Used, u4Delta = 0;
	uint32_t u4Idx;
	uint8_t fgEnableTxCredit = TRUE;
	uint8_t fgAdjustDone = FALSE;
#if (CFG_SUPPORT_TX_RES_FAIRNESS == 1)
#if (CFG_TX_HIF_CREDIT_TXS_BASED == 1)
	struct BSS_INFO *prBssInfo;
#endif
	struct mt66xx_chip_info *prChipInfo;
	struct BUS_INFO *prBusInfo;
	struct DMASHDL_CFG *prCfg;
	uint16_t u2DmaGroupMaxQuota = 0;
	uint8_t ucTrafficTxNum[ENUM_DMASHDL_GROUP_NUM];
	uint8_t ucPathTxPortIdx = ENUM_DMASHDL_GROUP_NUM;
	uint8_t ucAdjustAction[ENUM_DMASHDL_GROUP_NUM];
	uint8_t fgTrafficControl = FALSE;
#endif
	uint32_t u4MaxNum = MAX_BSSID_NUM;

	prHifInfo = &prAdapter->prGlueInfo->rHifInfo;
	prHifTxInfo = &prHifInfo->rHifTxInfo;
#if (CFG_SUPPORT_TX_RES_FAIRNESS == 1)
	prChipInfo = prAdapter->chip_info;
	prBusInfo = prChipInfo->bus_info;
	prCfg = prBusInfo->prDmashdlCfg;
#endif

	if (!prHifTxInfo->fgEnAdjustCtrl)
		return;

#if (CFG_SUPPORT_TX_RES_FAIRNESS == 1)
	halUpdatePortTrafficCount(prAdapter, prHifTxInfo, ucTxCreditClass,
		ucTrafficTxNum, ucAdjustAction);
#endif

#if (CFG_SUPPORT_TX_PATH_GROUP_MODE == 1)
	u4MaxNum = GET_TGROUP_MAX_NUM(prAdapter);

	if (u4MaxNum != (CFG_STA_REC_NUM + 1) &&
		u4MaxNum != MAX_BSSID_NUM)
		return;
#endif

#if (CFG_SUPPORT_TX_RES_FAIRNESS_LAG_TEST == 1)
	/* update next service idx*/
	halTxCreditLagTestUpdateIdx(prHifTxInfo, u4MaxNum);
#endif

	for (u4Idx = 0; u4Idx < u4MaxNum; u4Idx++) {
		u4Credit = prHifTxInfo->u4TxCredit[u4Idx];
		u4Used = 0;
		u4Delta = 0;
		fgEnableTxCredit = prHifTxInfo->fgEnTxCredit[u4Idx];
		fgAdjustDone = FALSE;

#if (CFG_SUPPORT_TX_PATH_GROUP_MODE == 1)
		if (GET_TGROUP_MODE(prAdapter) == TGROUP_STAREC) {
			if (!cnmGetStaRecByIndex(prAdapter, u4Idx) &&
				(u4Idx != BMC_STA_REC_QUE_IDX))
				continue;
		}
#endif

		ucBssIndex =
		nicTxGetBssIndexByTxPathGroupIdx(prAdapter, u4Idx);
#if (CFG_SUPPORT_TX_RES_FAIRNESS == 1)
#if (CFG_TX_HIF_CREDIT_TXS_BASED == 1)
		prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIndex);

		if (!prBssInfo || !IS_BSS_ACTIVE(prBssInfo))
			continue;

		if (prBssInfo->rStaRecOfClientList.u4NumElem <= 1 ||
			prBssInfo->eConnectionState != MEDIA_STATE_CONNECTED ||
			prBssInfo->eCurrentOPMode != OP_MODE_ACCESS_POINT) {
			prHifTxInfo->fgEnTxCredit[u4Idx] = FALSE;
			continue;
		}
#endif /* CFG_TX_HIF_CREDIT_TXS_BASED */

		ucPathTxPortIdx = halGetHifPortMapping(prAdapter, u4Idx);

		if (ucPathTxPortIdx >= ENUM_DMASHDL_GROUP_NUM)
			continue;

		u2DmaGroupMaxQuota = prCfg->au2MaxQuota[ucPathTxPortIdx];

#if defined(_HIF_USB)
		if (u2DmaGroupMaxQuota == 0)
			continue;
		else if (u2DmaGroupMaxQuota == 0xFFF) {
			if (prChipInfo->dmashdlGetMaxQuota)
				u2DmaGroupMaxQuota =
				prChipInfo->dmashdlGetMaxQuota(prAdapter);
			else
				/* Unexpected behavior */
				continue;
		}
#endif /* _HIF_USB */
#endif

		if (!halCalcCreditClassDelta(prAdapter, prHifTxInfo, u4Idx,
				ucTxCreditClass, &u4Used, &u4Delta))
			continue;

#if (CFG_SUPPORT_TX_RES_FAIRNESS == 1)
		if (halGetAdjustCtrlMode(prAdapter, CREDIT_RES_FAIRNESS_MODE)) {

#if (CFG_TX_HIF_CREDIT_TXS_BASED == 1)
			if (prHifTxInfo->u4TGroupTxDoneCnt[u4Idx] != 0)
				prHifTxInfo->fgIsNoTxDone[u4Idx] = FALSE;
#endif
#if (CFG_SUPPORT_TX_RES_FAIRNESS_LAG_TEST == 1)
			fgTrafficControl = fgEnableTxCredit;

			if ((ucAdjustAction[ucPathTxPortIdx] !=
					FAIR_ADJ_ACTION_NO_ACTION)) {
				halTxCreditLagTest(prHifTxInfo,
					u4Idx,
					ucPathTxPortIdx,
					fgEnableTxCredit,
					&fgTrafficControl);
			}
#else
			if (u4Delta != 0) {
				if (fgEnableTxCredit)
					fgTrafficControl =
						!halIsUsageGreater(
						u4Used + u4Delta, u4Delta,
						TX_FAIRNESS_STOP_RATIO);
				else
					fgTrafficControl =
						halIsUsageLess(
						u4Used + u4Delta, u4Delta,
						TX_FAIRNESS_START_RATIO);
			} else
				fgTrafficControl = fgEnableTxCredit;
#endif
			halCalcFairnessTxCredit(prAdapter, prHifTxInfo,
				ucTrafficTxNum[ucPathTxPortIdx],
				ucAdjustAction[ucPathTxPortIdx],
				u4Idx, ucPathTxPortIdx, ucTxCreditClass,
				u2DmaGroupMaxQuota, fgTrafficControl,
				&u4Credit, &fgEnableTxCredit, &fgAdjustDone);
			halUpdateTxDoneCount(prHifTxInfo, u4Idx,
				ucPathTxPortIdx, u4Delta);
		}
#endif /* CFG_SUPPORT_TX_RES_FAIRNESS */

#if (CFG_WFD_SCC_BALANCE_SUPPORT == 1)
		if (!fgAdjustDone &&
			halGetAdjustCtrlMode(
			prAdapter, CREDIT_WFD_SCC_BALANCE_MODE) &&
			prAdapter->rWifiVar.u4WfdSccBalanceEnable) {
			if (halWFDBssBalanceGetBssCntCfg(prAdapter))
				u4Credit =
				halWFDBssBalanceGetBssCntCfg(prAdapter);
			fgAdjustDone = TRUE;
		}
#endif
		if (!fgAdjustDone) {
			if (halIsLowCreditUsage(u4Credit, u4Used) &&
				halIsHighCreditUsage(u4Credit, u4Delta)) {
				u4Credit += HIF_TX_CREDIT_STEP_COUNT;
			} else {
				if (u4Credit > HIF_TX_CREDIT_STEP_COUNT)
					u4Credit -= HIF_TX_CREDIT_STEP_COUNT;
			}
		}

		if (halGetAdjustCtrlMode(prAdapter, CREDIT_DEFAULT_MODE) &&
			!halGetAdjustCtrlMode(
				prAdapter, CREDIT_RES_FAIRNESS_MODE)) {
			if (u4Credit >
				prHifTxInfo->u4MaxTxCredit[ucTxCreditClass])
				u4Credit =
				prHifTxInfo->u4MaxTxCredit[ucTxCreditClass];

			if (u4Credit <
				prHifTxInfo->u4MinTxCredit[ucTxCreditClass])
				u4Credit =
				prHifTxInfo->u4MinTxCredit[ucTxCreditClass];
		}

		if (u4Credit != prHifTxInfo->u4TxCredit[u4Idx]) {
			DBGLOG(HAL,
#if (CFG_WFD_SCC_BALANCE_SUPPORT == 1)
				DEBUG,
#else
				TRACE,
#endif
				"adjust tx credit Class[%d] Index[%u], [%u]->[%u], used[%u], delta[%u]\n",
				ucTxCreditClass,
				u4Idx,
				prHifTxInfo->u4TxCredit[u4Idx],
				u4Credit,
				u4Used, u4Delta);

			prHifTxInfo->u4TxCredit[u4Idx] = u4Credit;
		}

		if (fgEnableTxCredit != prHifTxInfo->fgEnTxCredit[u4Idx])
			prHifTxInfo->fgEnTxCredit[u4Idx] = fgEnableTxCredit;

#if (CFG_TX_HIF_CREDIT_TXS_BASED == 1)
		if (ucAdjustAction[ucPathTxPortIdx] !=
				FAIR_ADJ_ACTION_NO_ACTION) {
			if (prHifTxInfo->fgIsNoTxDone[u4Idx] == TRUE) {
				/* No Tx Done (TxS) returned, reset counter */
				if (ucTxCreditClass ==
						TX_CREDIT_CLASS_BSS) {
					/* Not Support */
				} else if (ucTxCreditClass ==
						TX_CREDIT_CLASS_STAREC) {
					halTxCreditDecCnt(
						prAdapter,
						ucBssIndex,
						u4Idx,
				HIF_TX_GET_STA_REC_CNT(prHifTxInfo, u4Idx),
						FALSE
					);
				}
			}
		}
#endif
	}

	for (u4Idx = 0; u4Idx < MAX_BSSID_NUM; u4Idx++)
		HIF_TX_UPDATE_LAST_BSS_CNT(prHifTxInfo, u4Idx);

	for (u4Idx = 0; u4Idx <= CFG_STA_REC_NUM; u4Idx++)
		HIF_TX_UPDATE_LAST_STA_REC_CNT(prHifTxInfo, u4Idx);

#if (CFG_SUPPORT_TX_RES_FAIRNESS == 1)
	if (halGetAdjustCtrlMode(prAdapter, CREDIT_RES_FAIRNESS_MODE)) {
		halUpdateTrafficCounters(prAdapter,
			ucAdjustAction, ucTrafficTxNum);
	}
#endif
}

#endif


u_int8_t halInitHifTxInfo(struct ADAPTER *prAdapter)
{
	struct GL_HIF_INFO *prHifInfo;
	struct HIF_TX_INFO *prHifTxInfo;
#if (CFG_TX_HIF_CREDIT_FEATURE == 0)
#if defined(_HIF_PCIE)
	struct MSDU_TOKEN_INFO *prTokenInfo;
#endif
#endif
	uint32_t u4Idx = 0;
#if (CFG_TX_HIF_CREDIT_TXS_BASED == 1)
	uint32_t u4Idx2 = 0;
#endif

#if (CFG_TX_HIF_CREDIT_FEATURE == 1)
	uint8_t ucTxCreditClass = TX_CREDIT_CLASS_BSS;
#endif

	prHifInfo = &prAdapter->prGlueInfo->rHifInfo;
	prHifTxInfo = &prHifInfo->rHifTxInfo;
#if (CFG_TX_HIF_CREDIT_FEATURE == 0)
#if defined(_HIF_PCIE)
	prTokenInfo = &prHifInfo->rTokenInfo;
#endif
#endif

#if (CFG_TX_HIF_CREDIT_FEATURE == 1)
	prHifTxInfo->fgEnAdjustCtrl = false;
	prHifTxInfo->u4MinTxCredit[TX_CREDIT_CLASS_BSS] =
		HIF_DEFAULT_MIN_BSS_TX_CREDIT;
	prHifTxInfo->u4MaxTxCredit[TX_CREDIT_CLASS_BSS] =
		HIF_DEFAULT_MAX_BSS_TX_CREDIT;
	prHifTxInfo->u4MinTxCredit[TX_CREDIT_CLASS_STAREC] =
		HIF_DEFAULT_MIN_STAREC_TX_CREDIT;
	prHifTxInfo->u4MaxTxCredit[TX_CREDIT_CLASS_STAREC] =
		HIF_DEFAULT_MAX_STAREC_TX_CREDIT;
#if (CFG_WFD_SCC_BALANCE_SUPPORT == 1)
	prHifTxInfo->u4MinBssBalanceTxCredit =
		HIF_DEFAULT_MIN_BSS_BALANCE_TX_CREDIT;
	prHifTxInfo->u4MaxBssBalanceTxCredit =
		HIF_DEFAULT_MAX_BSS_BALANCE_TX_CREDIT;
	prHifTxInfo->u4WFDBssBalanceState = WFD_BSS_BALANCE_NO_LIMIT_STATE;
#endif
#if (CFG_SUPPORT_TX_RES_FAIRNESS == 1)
	prHifTxInfo->u4MinTxFairCredit[TX_CREDIT_CLASS_BSS] =
		HIF_DEFAULT_MIN_BSS_FAIR_TX_CREDIT;
	prHifTxInfo->u4MinTxFairCredit[TX_CREDIT_CLASS_STAREC] =
		HIF_DEFAULT_MIN_STAREC_FAIR_TX_CREDIT;
#endif

	for (u4Idx = 0; u4Idx < MAX_BSSID_NUM; u4Idx++) {
		HIF_TX_CLR_BSS_CNT(prHifTxInfo, u4Idx);
		HIF_TX_CLR_LAST_BSS_CNT(prHifTxInfo, u4Idx);
	}
	for (u4Idx = 0; u4Idx <= CFG_STA_REC_NUM; u4Idx++) {
		HIF_TX_CLR_STA_REC_CNT(prHifTxInfo, u4Idx);
		HIF_TX_CLR_LAST_STA_REC_CNT(prHifTxInfo, u4Idx);
	}

	for (u4Idx = 0; u4Idx < MAX_TGROUP_NUM; u4Idx++) {

		prHifTxInfo->fgEnTxCredit[u4Idx] = TRUE;

#if (CFG_SUPPORT_TX_PATH_GROUP_MODE == 0)
		ucTxCreditClass = TX_CREDIT_CLASS_BSS;
#elif(CFG_SUPPORT_TX_PATH_GROUP_MODE == 1)
		ucTxCreditClass = TX_CREDIT_CLASS_STAREC;
#endif
#if (CFG_SUPPORT_TX_RES_FAIRNESS == 0)
		prHifTxInfo->u4TxCredit[u4Idx] =
			prHifTxInfo->u4MinTxCredit[ucTxCreditClass];
#else
		prHifTxInfo->u4TxCredit[u4Idx] =
			prHifTxInfo->u4MinTxFairCredit[ucTxCreditClass];
#endif
	}
#if (CFG_SUPPORT_TX_RES_FAIRNESS == 1)
	prHifTxInfo->last_update_jiffies = jiffies;
	prHifTxInfo->last_reset_jiffies = jiffies;
	for (u4Idx = 0; u4Idx < ENUM_DMASHDL_GROUP_NUM; u4Idx++)
		prHifTxInfo->ucPrevTrafficTxNum[u4Idx] = 0;
#endif
#if (CFG_TX_HIF_CREDIT_TXS_BASED == 1)
	for (u4Idx = 0; u4Idx < WTBL_SIZE; u4Idx++) {
		prHifTxInfo->u4LastTxsPID[u4Idx] = 0;
		prHifTxInfo->u4LastTxsSN[u4Idx] = 0;
		prHifTxInfo->u4PidWrapCnt[u4Idx] = 0;
		prHifTxInfo->u4TxsInterval[u4Idx] = 0;
		prHifTxInfo->u4TxsPacketSeq[u4Idx] = 0;
		for (u4Idx2 = 0; u4Idx2 < 10; u4Idx2++)
			prHifTxInfo->u4PidWrapCntSN[u4Idx][u4Idx2] = 0;
	}
#endif
#if (CFG_SUPPORT_TX_RES_FAIRNESS_LAG_TEST == 1)
	prHifTxInfo->u4LagTesteeBitmap = 0;
	prHifTxInfo->u4LagTestBlockBitmap = 0;
	prHifTxInfo->u4LagTestServiceIdx = 0;
	prHifTxInfo->u4LagTestState = LAG_TEST_IDLE;
	for (u4Idx = 0; u4Idx < ENUM_DMASHDL_GROUP_NUM; u4Idx++)
		prHifTxInfo->u4LagTestTH[u4Idx] = 0;
#endif

#else /*(CFG_TX_HIF_CREDIT_FEATURE != 1) */
#if defined(_HIF_PCIE)
	prHifTxInfo->u4MaxBssFreeCnt = prTokenInfo->u4TokenNum;
#else
	prHifTxInfo->u4MaxBssFreeCnt = HIF_DEFAULT_BSS_FREE_CNT;
#endif
	for (u4Idx = 0; u4Idx < MAX_BSSID_NUM; u4Idx++)
		HIF_TX_CLR_BSS_CNT(prHifTxInfo, u4Idx);
#endif
	return TRUE;
}

void halUninitHifTxInfo(struct ADAPTER *prAdapter)
{
	struct GL_HIF_INFO *prHifInfo;
	struct HIF_TX_INFO *prHifTxInfo;
	uint32_t u4Idx;
#if (CFG_TX_HIF_CREDIT_TXS_BASED == 1)
	uint32_t u4Idx2;
#endif

	prHifInfo = &prAdapter->prGlueInfo->rHifInfo;
	prHifTxInfo = &prHifInfo->rHifTxInfo;

#if (CFG_TX_HIF_CREDIT_FEATURE == 1)
	prHifTxInfo->u4MinTxCredit[TX_CREDIT_CLASS_BSS] =
		HIF_DEFAULT_MIN_BSS_TX_CREDIT;
	prHifTxInfo->u4MaxTxCredit[TX_CREDIT_CLASS_BSS] =
		HIF_DEFAULT_MAX_BSS_TX_CREDIT;
	prHifTxInfo->u4MinTxCredit[TX_CREDIT_CLASS_STAREC] =
		HIF_DEFAULT_MIN_STAREC_TX_CREDIT;
	prHifTxInfo->u4MaxTxCredit[TX_CREDIT_CLASS_STAREC] =
		HIF_DEFAULT_MAX_STAREC_TX_CREDIT;
#if (CFG_WFD_SCC_BALANCE_SUPPORT == 1)
	prHifTxInfo->u4MinBssBalanceTxCredit =
		HIF_DEFAULT_MIN_BSS_BALANCE_TX_CREDIT;
	prHifTxInfo->u4MaxBssBalanceTxCredit =
		HIF_DEFAULT_MAX_BSS_BALANCE_TX_CREDIT;
	prHifTxInfo->u4WFDBssBalanceState =
		WFD_BSS_BALANCE_NO_LIMIT_STATE;
#endif
#if (CFG_SUPPORT_TX_RES_FAIRNESS == 1)
	prHifTxInfo->u4MinTxFairCredit[TX_CREDIT_CLASS_BSS] =
		HIF_DEFAULT_MIN_BSS_FAIR_TX_CREDIT;
	prHifTxInfo->u4MinTxFairCredit[TX_CREDIT_CLASS_STAREC] =
		HIF_DEFAULT_MIN_STAREC_FAIR_TX_CREDIT;
#endif
	for (u4Idx = 0; u4Idx < MAX_BSSID_NUM; u4Idx++) {
		HIF_TX_CLR_BSS_CNT(prHifTxInfo, u4Idx);
		HIF_TX_CLR_LAST_BSS_CNT(prHifTxInfo, u4Idx);
		prHifTxInfo->u4TxCredit[u4Idx] =
			prHifTxInfo->u4MinTxCredit[TX_CREDIT_CLASS_BSS];
	}
	for (u4Idx = 0; u4Idx <= CFG_STA_REC_NUM; u4Idx++) {
		HIF_TX_CLR_STA_REC_CNT(prHifTxInfo, u4Idx);
		HIF_TX_CLR_LAST_STA_REC_CNT(prHifTxInfo, u4Idx);
	}
#if (CFG_TX_HIF_CREDIT_TXS_BASED == 1)
	for (u4Idx = 0; u4Idx < WTBL_SIZE; u4Idx++) {
		prHifTxInfo->u4LastTxsPID[u4Idx] = 0;
		prHifTxInfo->u4LastTxsSN[u4Idx] = 0;
		prHifTxInfo->u4PidWrapCnt[u4Idx] = 0;
		prHifTxInfo->u4TxsInterval[u4Idx] = 0;
		prHifTxInfo->u4TxsPacketSeq[u4Idx] = 0;
		for (u4Idx2 = 0; u4Idx2 < 10; u4Idx2++)
			prHifTxInfo->u4PidWrapCntSN[u4Idx][u4Idx2] = 0;
	}
#endif
#else
	prHifTxInfo->u4MaxBssFreeCnt = HIF_DEFAULT_BSS_FREE_CNT;
	for (u4Idx = 0; u4Idx < MAX_BSSID_NUM; u4Idx++)
		HIF_TX_CLR_BSS_CNT(prHifTxInfo, u4Idx);
#endif
}

void halTxCreditDecCnt(struct ADAPTER *prAdapter,
	uint8_t ucBssIndex, uint8_t ucStaRecIdx,
	uint32_t u4Cnt,
	bool fgIsHifTxFailed)
{
	struct GL_HIF_INFO *prHifInfo;
	struct HIF_TX_INFO *prHifTxInfo;
#if (CFG_SUPPORT_TX_PATH_GROUP_MODE == 1)
	uint8_t ucStaRecCntIdx = 0;
#endif

	prHifInfo = &prAdapter->prGlueInfo->rHifInfo;
	prHifTxInfo = &prHifInfo->rHifTxInfo;

	if (ucBssIndex < MAX_BSSID_NUM) {
		if (GLUE_GET_REF_CNT(HIF_TX_GET_BSS_CNT(
				prHifTxInfo, ucBssIndex)) < u4Cnt) {
			DBGLOG(HAL, TRACE,
				"TxBssCnt is zero[%u]\n", ucBssIndex);
			GLUE_SET_REF_CNT(0, HIF_TX_GET_BSS_CNT(
				prHifTxInfo, ucBssIndex));
		} else
			GLUE_SUB_REF_CNT(u4Cnt, HIF_TX_GET_BSS_CNT(
				prHifTxInfo, ucBssIndex));
#if (CFG_TX_HIF_CREDIT_FEATURE == 1)
		if (fgIsHifTxFailed) {
			if (GLUE_GET_REF_CNT(HIF_TX_GET_LAST_BSS_CNT(
				prHifTxInfo, ucBssIndex)) < u4Cnt) {
				DBGLOG(HAL, TRACE,
				"LastTxBssCnt is zero[%u]\n", ucBssIndex);
				GLUE_SET_REF_CNT(0, HIF_TX_GET_LAST_BSS_CNT(
				prHifTxInfo, ucBssIndex));
			} else
				GLUE_SUB_REF_CNT(u4Cnt, HIF_TX_GET_LAST_BSS_CNT(
				prHifTxInfo, ucBssIndex));
		}
#endif
	}

#if (CFG_SUPPORT_TX_PATH_GROUP_MODE == 1)
	if (GET_TGROUP_MODE(prAdapter) == TGROUP_STAREC) {
		if (ucStaRecIdx < CFG_STA_REC_NUM)
			ucStaRecCntIdx = ucStaRecIdx;
		else if (ucStaRecIdx == STA_REC_INDEX_BMCAST)
			ucStaRecCntIdx = CFG_STA_REC_NUM;

		if (ucStaRecCntIdx <= CFG_STA_REC_NUM) {
			if (GLUE_GET_REF_CNT(
				HIF_TX_GET_STA_REC_CNT(
				prHifTxInfo, ucStaRecCntIdx)) < u4Cnt) {
				DBGLOG(HAL, TRACE,
				"TxStaRecCnt is zero[%u]\n", ucStaRecCntIdx);
				GLUE_SET_REF_CNT(0, HIF_TX_GET_STA_REC_CNT(
				prHifTxInfo, ucStaRecCntIdx));
			} else
				GLUE_SUB_REF_CNT(u4Cnt, HIF_TX_GET_STA_REC_CNT(
				prHifTxInfo, ucStaRecCntIdx));

#if (CFG_TX_HIF_CREDIT_FEATURE == 1)
			if (fgIsHifTxFailed) {
				if (GLUE_GET_REF_CNT(
					HIF_TX_GET_LAST_STA_REC_CNT(
					prHifTxInfo, ucStaRecCntIdx)) < u4Cnt) {

					DBGLOG(HAL, TRACE,
					"TxLastStaRecCnt is zero[%u]\n",
					ucStaRecCntIdx);

					GLUE_SET_REF_CNT(0,
					HIF_TX_GET_STA_REC_CNT(
					prHifTxInfo, ucStaRecCntIdx));
				} else
					GLUE_SUB_REF_CNT(u4Cnt,
					HIF_TX_GET_LAST_STA_REC_CNT(
					prHifTxInfo, ucStaRecCntIdx));
			}
#endif
		}
	}
#endif
}
