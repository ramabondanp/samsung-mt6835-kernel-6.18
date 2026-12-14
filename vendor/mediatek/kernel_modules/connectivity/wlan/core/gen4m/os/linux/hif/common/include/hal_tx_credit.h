/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file   "hal_tx_credit.h"
 *  \brief  This file contains the declairation of tx credit module
 */

#ifndef __HAL_TX_CREDIT_H__
#define __HAL_TX_CREDIT_H__

#include "mt66xx_reg.h"
#include "hal_dmashdl_common.h"
#include "privacy.h"

/*******************************************************************************
 *                              C O N S T A N T S
 *******************************************************************************
 */

#if (CFG_TX_HIF_CREDIT_FEATURE == 1)
#define TX_FAIRNESS_UPDATE_PERIOD_MS 2000
#if (CFG_TX_HIF_CREDIT_TXS_BASED == 1)
#define TX_CREDIT_TXS_INTERVAL 10
#endif

#define HIF_TX_CREDIT_HIGH_USAGE	70
#define HIF_TX_CREDIT_LOW_USAGE		30

#define TX_FAIRNESS_STOP_RATIO 300
#define TX_FAIRNESS_START_RATIO 10

#if (CFG_SUPPORT_TX_RES_FAIRNESS_LAG_TEST == 1)
#define LAG_TEST_CNT_TH 3
#endif

#if (CFG_SUPPORT_TX_RES_FAIRNESS == 1)
#if defined(_HIF_PCIE)
#define HAL_MAX_TX_PORT_NUM NUM_OF_TX_RING
#define HAL_IS_VALID_DATA_PORT(prAdapter, u4PortIdx) \
	halIsGeneralDataTxRing(prAdapter, u4PortIdx)
#define HAL_GET_PORT_MAPPING_BY_WMM(prAdapter, ucWmmQueSet) \
	halRingDataSelectByWmmIndex(prAdapter, ucWmmQueSet)
#elif defined(_HIF_USB)
#define HAL_MAX_TX_PORT_NUM USB_TC_NUM
#define HAL_IS_VALID_DATA_PORT(prAdapter, u4PortIdx) TRUE
#define HAL_GET_PORT_MAPPING_BY_WMM(prAdapter, ucWmmQueSet) \
	((ucWmmQueSet) ? \
	USB_DMASHDL_DATA_GROUP_DBDC : USB_DMASHDL_DATA_GROUP_TC0)
#endif
#endif /* CFG_SUPPORT_TX_RES_FAIRNESS */
#endif /* CFG_TX_HIF_CREDIT_FEATURE */

#define HIF_TX_GET_BSS_CNT(_prHifTxInfo, _u4BssIdx) \
	(_prHifTxInfo->u4TxBssCnt[_u4BssIdx])
#define HIF_TX_GET_STA_REC_CNT(_prHifTxInfo, _u4StaRecIdx) \
	(_prHifTxInfo->u4TxStaRecCnt[_u4StaRecIdx])
#define HIF_TX_GET_LAST_BSS_CNT(_prHifTxInfo, _u4BssIdx) \
	(_prHifTxInfo->u4LastTxBssCnt[_u4BssIdx])
#define HIF_TX_GET_LAST_STA_REC_CNT(_prHifTxInfo, _u4StaRecIdx) \
	(_prHifTxInfo->u4LastTxStaRecCnt[_u4StaRecIdx])

#define HIF_TX_CLR_BSS_CNT(_prHifTxInfo, _u4BssIdx) \
	(GLUE_SET_REF_CNT(0, _prHifTxInfo->u4TxBssCnt[_u4BssIdx]))
#define HIF_TX_CLR_STA_REC_CNT(_prHifTxInfo, _u4StaRecIdx) \
	(GLUE_SET_REF_CNT(0, _prHifTxInfo->u4TxStaRecCnt[_u4StaRecIdx]))
#define HIF_TX_CLR_LAST_BSS_CNT(_prHifTxInfo, _u4BssIdx) \
	(GLUE_SET_REF_CNT(0, _prHifTxInfo->u4LastTxBssCnt[_u4BssIdx]))
#define HIF_TX_CLR_LAST_STA_REC_CNT(_prHifTxInfo, _u4StaRecIdx) \
	(GLUE_SET_REF_CNT(0, _prHifTxInfo->u4LastTxStaRecCnt[_u4StaRecIdx]))
#define HIF_TX_UPDATE_LAST_BSS_CNT(_prHifTxInfo, _u4BssIdx) \
	(_prHifTxInfo->u4LastTxBssCnt[_u4BssIdx] = \
		_prHifTxInfo->u4TxBssCnt[_u4BssIdx])
#define HIF_TX_UPDATE_LAST_STA_REC_CNT(_prHifTxInfo, _u4StaRecIdx) \
	(_prHifTxInfo->u4LastTxStaRecCnt[_u4StaRecIdx] = \
		_prHifTxInfo->u4TxStaRecCnt[_u4StaRecIdx])

/*******************************************************************************
 *                             D A T A   T Y P E S
 *******************************************************************************
 */

#if (CFG_TX_HIF_CREDIT_FEATURE == 1)
enum ENUM_FAIR_ADJUST_ACTION {
	FAIR_ADJ_ACTION_NO_ACTION,
	FAIR_ADJ_ACTION_ADJUST,
	FAIR_ADJ_ACTION_RESET,
	FAIR_ADJ_ACTION_NUM
};

#if (CFG_WFD_SCC_BALANCE_SUPPORT == 1)
enum ENUM_WFD_BSS_BALANCE_STATE {
	WFD_BSS_BALANCE_NO_LIMIT_STATE = 0,
	WFD_BSS_BALANCE_QUICK_STATE,
	WFD_BSS_BALANCE_MAIN_STATE,
	WFD_BSS_BALANCE_STEP_STATE,
	WFD_BSS_BALANCE_FORCE_STATE
};
#endif

enum ENUM_CREDIT_ADJUST_CTRL_MODE {
	CREDIT_DEFAULT_MODE = 0,
	CREDIT_WFD_SCC_BALANCE_MODE,
	CREDIT_RES_FAIRNESS_MODE
};

enum TX_CREDIT_CLASS {
	TX_CREDIT_CLASS_BSS	= 0,
	TX_CREDIT_CLASS_STAREC	= 1,
	MAX_TX_CREDIT_CLASS_NUM
};

#if (CFG_SUPPORT_TX_RES_FAIRNESS_LAG_TEST == 1)
enum ENUM_LAG_TEST_STATE {
	LAG_TEST_IDLE = 0,
	LAG_TEST_READY = 1,
	LAG_TEST_RUNNING = 2,
	LAG_TEST_WAIT_RECOVERY = 3,
};
#endif

#if (CFG_WFD_SCC_BALANCE_SUPPORT == 1)
struct WFD_LLS_TX_BIT_RATE {
	uint32_t au4CurrentBitrate[BSSID_NUM];
	uint32_t au4PredictBitrate[BSSID_NUM];
};
#endif
#endif /* CFG_TX_HIF_CREDIT_FEATURE */

struct HIF_TX_INFO {
	/* control bss index packet number */
	uint32_t u4TxBssCnt[MAX_BSSID_NUM];
	uint32_t u4TxStaRecCnt[CFG_STA_REC_NUM + 1];
	uint32_t u4MaxBssFreeCnt;
#if (CFG_TX_HIF_CREDIT_FEATURE == 1)
	enum ENUM_CREDIT_ADJUST_CTRL_MODE u4EnAdjustCtrlMode;
	bool fgEnAdjustCtrl;
	bool fgEnTxCredit[MAX_TGROUP_NUM];
	uint32_t u4TxCredit[MAX_TGROUP_NUM];
	uint32_t u4RunTxCredit[MAX_TGROUP_NUM];
	uint32_t u4LastTxBssCnt[MAX_BSSID_NUM];
	uint32_t u4LastTxStaRecCnt[CFG_STA_REC_NUM + 1];
	uint32_t u4MaxTxCredit[MAX_TX_CREDIT_CLASS_NUM];
	uint32_t u4MinTxCredit[MAX_TX_CREDIT_CLASS_NUM];
#if (CFG_WFD_SCC_BALANCE_SUPPORT == 1)
	enum ENUM_WFD_BSS_BALANCE_STATE u4WFDBssBalanceState;
	uint32_t u4MaxBssBalanceTxCredit;
	uint32_t u4MinBssBalanceTxCredit;
	uint32_t u4DataMsduRptCountPerBss[MAX_BSSID_NUM]; /* HIF_STATS */
	signed long u4TxDiffBytes[MAX_BSSID_NUM]; /* kalPerMonUpdate */
	signed long u4RxDiffBytes[MAX_BSSID_NUM]; /* kalPerMonUpdate */
	struct WFD_LLS_TX_BIT_RATE bitrate;
#endif /* CFG_SUPPORT_TX_RES_FAIRNESS */
#if (CFG_SUPPORT_TX_RES_FAIRNESS == 1)
	unsigned long last_update_jiffies;
	unsigned long last_reset_jiffies;
	uint32_t u4MinTxFairCredit[MAX_TX_CREDIT_CLASS_NUM];
	uint32_t u4TGroupTxHifCnt[MAX_TGROUP_NUM];
	uint32_t u4TGroupTxDoneCnt[MAX_TGROUP_NUM];
	uint32_t u4TGroupTxDoneCntAll[ENUM_DMASHDL_GROUP_NUM];
	uint8_t ucPrevTrafficTxNum[ENUM_DMASHDL_GROUP_NUM];
	uint32_t u4TxTrafficBitmap;
	uint32_t u4PrevTxTrafficBitmap;
#if (CFG_SUPPORT_TX_RES_FAIRNESS_LAG_TEST == 1)
	uint32_t u4TGroupTxDoneCntAllAvg[ENUM_DMASHDL_GROUP_NUM];
	uint32_t u4LagTestTH[ENUM_DMASHDL_GROUP_NUM];
	uint32_t u4LagTesteeBitmap;
	uint32_t u4LagTestBlockBitmap;
	uint32_t u4LagTestServiceIdx;
	enum ENUM_LAG_TEST_STATE u4LagTestState;
	uint32_t u4LagTestCnt;
#endif
#endif /* CFG_SUPPORT_TX_RES_FAIRNESS */
#if (CFG_TX_HIF_CREDIT_TXS_BASED == 1)
	uint32_t u4LastTxsPID[WTBL_SIZE];
	uint32_t u4LastTxsSN[WTBL_SIZE];
	uint32_t u4PidWrapCnt[WTBL_SIZE];
	uint32_t u4PidWrapCntSN[WTBL_SIZE][10];
	uint32_t u4TxsInterval[WTBL_SIZE];
	uint32_t u4TxsPacketSeq[WTBL_SIZE];
	uint8_t fgIsNoTxDone[MAX_TGROUP_NUM];
#endif
#endif /* CFG_TX_HIF_CREDIT_FEATURE */
};
/*******************************************************************************
 *                              F U N C T I O N S
 *******************************************************************************
 */
#if (CFG_TX_HIF_CREDIT_FEATURE == 1)
void halRefillRunTxCredit(struct ADAPTER *prAdapter);
uint32_t halGetTxCredit(struct ADAPTER *prAdapter, uint8_t ucIndex);
u_int8_t halTxIsCreditCntFull(uint32_t u4TxCredit);
void halAdjustTxCredit(struct ADAPTER *prAdapter, uint8_t ucTxCreditClass);

void halSetAdjustCtrl(struct ADAPTER *prAdapter, bool fgEn);
void halSetAdjustCtrlMode(struct ADAPTER *prAdapter,
	enum ENUM_CREDIT_ADJUST_CTRL_MODE u4Mode);
void halClearAdjustCtrlMode(struct ADAPTER *prAdapter,
	enum ENUM_CREDIT_ADJUST_CTRL_MODE u4Mode);
u_int8_t halGetHifPortMapping(struct ADAPTER *prAdapter,
	uint32_t u4TgroupIdx);
#if (CFG_WFD_SCC_BALANCE_SUPPORT == 1)
int32_t halWFDBssBalanceGetBssCntCfg(struct ADAPTER *prAdapter);
#endif
uint32_t halTxCheckCreditAndConsume(struct ADAPTER *prAdapter,
	struct MSDU_INFO *prMsduInfo);
#endif /* CFG_TX_HIF_CREDIT_FEATURE */

u_int8_t halInitHifTxInfo(struct ADAPTER *prAdapter);
void halUninitHifTxInfo(struct ADAPTER *prAdapter);

void halTxCreditDecCnt(struct ADAPTER *prAdapter,
	uint8_t ucBssIndex, uint8_t ucStaRecIdx,
	uint32_t u4Cnt,
	bool fgIsHifTxFailed);

#endif /* __HAL_TX_CREDIT_H__ */
