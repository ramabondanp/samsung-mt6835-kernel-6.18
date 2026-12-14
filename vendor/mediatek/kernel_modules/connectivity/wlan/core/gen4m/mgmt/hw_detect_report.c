// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file   "hw_detect_report.c"
 *    \brief  HW Detect Report module implementation.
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
#include "hw_detect_report.h"
#if (CFG_HW_DETECT_REPORT == 1)
#include "conn_dbg.h"
#endif

#if (CFG_HW_DETECT_REPORT == 1)
/*******************************************************************************
 *                              C O N S T A N T S
 *******************************************************************************
 */
#define HW_DETECT_RPT_MSG_MATCH(entry, module, errtype) \
	((entry).eModule == (module) && (entry).ucErrType == (errtype))
/*******************************************************************************
 *                             D A T A   T Y P E S
 *******************************************************************************
 */

/*******************************************************************************
 *                            P U B L I C   D A T A
 *******************************************************************************
 */

struct HW_DETECT_RPT_MSG_INFO {
	enum ENUM_HW_DETECT_MODULE_TYPE eModule;
	uint8_t ucErrType;
	const char *pcModuleMsg;
	const char *pcErrMsg;
};

struct HW_DETECT_RPT_MSG_PAIR {
	const char *pcModuleMsg;
	const char *pcErrMsg;
};
/*******************************************************************************
 *                           P R I V A T E   D A T A
 *******************************************************************************
 */

/**
 * Table mapping module and error types to their string messages.
 */
struct HW_DETECT_RPT_MSG_INFO arHwDetectRptMsgTbl[] = {
	{
		HW_DETECT_MODULE_TXPWR,
		HW_DETECT_TXPWR_HW_LIMITER_OFF,
		"eTSSI",
		"HW Limiter Off"
	},
	{
		HW_DETECT_MODULE_TXPWR,
		HW_DETECT_TXPWR_HW_LIMITER_FAIL,
		"eTSSI",
		"HW Limiter Fail"
	},
	{
		HW_DETECT_MODULE_TXPWR,
		HW_DETECT_TXPWR_TX_GAIN_OVER_LIMIT,
		"eTSSI",
		"Tx Gain Over Limit"
	},
	{
		HW_DETECT_MODULE_TXPWR,
		HW_DETECT_TXPOWER_ADIE_STAUTS_FAIL,
		"eTSSI",
		"A die Status Fail"
	},
	{
		HW_DETECT_MODULE_TXPWR,
		HW_DETECT_TXPWR_ETSSI_IN_OUT_OF_RANGE,
		"eTSSI",
		"Etssi In Out Of Range"
	},
	{
		HW_DETECT_MODULE_TXPWR,
		HW_DETECT_TXPWR_UNEXPECTED_TX,
		"Tx",
		"Unexpected Tx"
	},
	{
		HW_DETECT_MODULE_TXPWR,
		HW_DETECT_TXPWR_HW_LIMITER_INVALID,
		"eTSSI",
		"HW Limiter Invalid"
	},
	{
		HW_DETECT_MODULE_CAL,
		HW_DETECT_CAL_DPD_FAIL,
		"DPD",
		"DPD Fail"
	},
	{
		HW_DETECT_MODULE_CAL,
		HW_DETECT_CAL_TSSI_DNL_NO_FEEDBACK_SIG,
		"eTSSI",
		"TSSI DNL no feedback signal received"
	},
	{
		HW_DETECT_MODULE_TXPWR,
		HW_DETECT_TXPWR_POST_GT_EQUAL_HW_LIMITER,
		"eTSSI",
		"Post GT equal HW Limiter"
	},
	{
		HW_DETECT_MODULE_TXPWR,
		HW_DETECT_TXPWR_TSSI_OFFSET_OVERCOMPENSATED,
		"eTSSI",
		"TSSI Offset Overcompensated"
	},
	{
		HW_DETECT_MODULE_DSP,
		HW_DETECT_DSP_HWLMT_OFF,
		"DSP",
		"HW Limiter Off"
	},
	{
		HW_DETECT_MODULE_DSP,
		HW_DETECT_DSP_HWLMT_INVALID,
		"DSP",
		"HW Limiter Invalid"
	},
	{
		HW_DETECT_MODULE_DSP,
		HW_DETECT_DSP_POSTGT_HWLMT_DELTA_1,
		"DSP",
		"HW Limiter - Post GT <= Delta 1"
	},
	{
		HW_DETECT_MODULE_DSP,
		HW_DETECT_DSP_POSTGT_HWLMT_DELTA_2,
		"DSP",
		"HW Limiter - Post GT <= Delta 2"
	},
	{
		HW_DETECT_MODULE_DSP,
		HW_DETECT_DSP_TSSI_OFST_OVER_THR_1,
		"DSP",
		"TSSI Offset Overcompensated threshold 1"
	},
	{
		HW_DETECT_MODULE_DSP,
		HW_DETECT_DSP_TSSI_OFST_OVER_THR_2,
		"DSP",
		"TSSI Offset Overcompensated threshold 2"
	},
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
/*----------------------------------------------------------------------------*/
/*!
 * \brief Get the corresponding report module and error message string.
 *
 * \param[in] eModule    Error module type.
 * \param[in] ucErrType  Error type.
 * \param[out] prResult  Pointer to receive module & error message string.
 *
 * \return TRUE if found and filled, otherwise FALSE.
 */
/*----------------------------------------------------------------------------*/
static bool HwDetectRptMsgInfoGet(
	enum ENUM_HW_DETECT_MODULE_TYPE eModule,
	uint8_t ucType,
	struct HW_DETECT_RPT_MSG_PAIR *prResult)
{
	uint8_t i;
	uint8_t ucTblNum = sizeof(arHwDetectRptMsgTbl) /
				sizeof(struct HW_DETECT_RPT_MSG_INFO);

	for (i = 0; i < ucTblNum; i++) {
		if (HW_DETECT_RPT_MSG_MATCH(
			arHwDetectRptMsgTbl[i], eModule, ucType)) {
			prResult->pcModuleMsg =
				arHwDetectRptMsgTbl[i].pcModuleMsg;
			prResult->pcErrMsg =
				arHwDetectRptMsgTbl[i].pcErrMsg;
			return TRUE;
		}
	}

	return FALSE;
}
/*----------------------------------------------------------------------------*/
/*!
 * \brief Fill the error report message according to the band/antenna mask and
 *        index.
 *
 * \param[in]  ucBandMask:   Bitmask of bands to use.
 * \param[in]  ucAntMask:    Bitmask of antennas to use.
 * \param[in]  ucBandIdx:    Band index.
 * \param[in]  ucAntIdx:     Antenna index.
 * \param[in]  prMsg:        Module & error message string pair.
 * \param[in]  u4BufSize:    Size of output buffer.
 * \param[out] pStrBuf:      Buffer to store the formatted message.
 *
 * \return value: The number of characters written to buffer, or -1 on error.
 */
/*----------------------------------------------------------------------------*/
static int32_t HwDetectRptMsgFill(
	uint8_t ucBandMask,
	uint8_t ucAntMask,
	uint8_t ucBandIdx,
	uint8_t ucAntIdx,
	const struct HW_DETECT_RPT_MSG_PAIR *prMsg,
	uint32_t u4BufSize,
	char *pStrBuf
)
{
	/*
	 * Formats output string according to mask and indices:
	 * - If both band/antenna masks are zero, show module & err msg only.
	 * - If only antenna mask set, show module & err msg by antenna index.
	 * - If only band mask set, show module & err msg by band index.
	 * - If both set, show all indices.
	 */
	if (ucBandMask == 0 && ucAntMask == 0) {
		return snprintf(pStrBuf, u4BufSize,
			"[wlan][%s] %s",
			prMsg->pcModuleMsg,
			prMsg->pcErrMsg);
	} else if (ucBandMask == 0 && ucAntMask != 0) {
		return snprintf(pStrBuf, u4BufSize,
			"[wlan][%s WF%d] %s",
			prMsg->pcModuleMsg,
			ucAntIdx,
			prMsg->pcErrMsg);
	} else if (ucBandMask != 0 && ucAntMask == 0) {
		return snprintf(pStrBuf, u4BufSize,
			"[wlan][%s band%d] %s",
			prMsg->pcModuleMsg,
			ucBandIdx,
			prMsg->pcErrMsg);
	} else {
		return snprintf(pStrBuf, u4BufSize,
			"[wlan][%s band%d WF%d] %s",
			prMsg->pcModuleMsg,
			ucBandIdx,
			ucAntIdx,
			prMsg->pcErrMsg);
	}

	return -1;
}
/*----------------------------------------------------------------------------*/
/*!
 * \brief Get the start and count of error types for a given error module.
 *
 * \param[in]  eModule:   The error module type.
 * \param[out] pucStart:  Location to store starting error type value.
 * \param[out] pucNum:    Location to store the number of error types.
 *
 * \return value:     TRUE if the module is found and values are filled,
 *                    FALSE otherwise.
 */
/*----------------------------------------------------------------------------*/
static bool HwDetectRptErrTypeRangeGet(
	enum ENUM_HW_DETECT_MODULE_TYPE eModule,
	uint8_t *pucStart,
	uint8_t *pucNum)
{
	switch (eModule) {
	case HW_DETECT_MODULE_TXPWR:
		*pucStart = HW_DETECT_TXPWR_HW_LIMITER_OFF;
		*pucNum = HW_DETECT_TXPWR_ERROR_TYPE_NUM;
		return TRUE;
	case HW_DETECT_MODULE_CAL:
		*pucStart = HW_DETECT_CAL_DPD_FAIL;
		*pucNum = HW_DETECT_CAL_ERROR_TYPE_NUM;
		return TRUE;
	case HW_DETECT_MODULE_DSP:
		*pucStart = HW_DETECT_DSP_HWLMT_OFF;
		*pucNum = HW_DETECT_DSP_ERROR_TYPE_NUM;
		return TRUE;
	default:
		return FALSE;
	}
}
/*----------------------------------------------------------------------------*/
/*!
 * \brief Handle and report error messages to:
 *        (1) the conninfra kernel node;
 *        (2) optionally, trigger a kernel warning.
 *
 * \param[in] prAdapter   Pointer to the adapter structure.
 * \param[in] prPara   Pointer to error information parameters.
 *
 * \return value: WLAN_STATUS_SUCCESS       On success.
 * \return value: WLAN_STATUS_INVALID_DATA  On invalid para. or processing fail.
 * \return value: WLAN_STATUS_NOT_SUPPORTED On unsupported module or error type.
 */
/*----------------------------------------------------------------------------*/
uint32_t HwDetectRptByErrorInfoHdlr(struct ADAPTER *prAdapter,
	struct HW_DETECT_RPT_BY_ERR_INFO_PARAM *prPara)
{
	struct HW_DETECT_RPT_MSG_PAIR rMsgPair;
	uint8_t str_buf[HW_DETECT_REPORT_STR_TO_NODE_MAX_LEN] = {0};
	uint8_t ucBandIdx, ucAntIdx;
	uint8_t ucBandNum, ucAntNum;
	uint8_t ucBandMask, ucAntMask;
	uint8_t ucErrStart = 0, ucErrNum = 0;
	uint8_t ucErrType = 0xFF;
	uint8_t i = 0;
	uint32_t u4ErrMask;
	int32_t i4BytesWritten = -1;
	enum ENUM_HW_DETECT_MODULE_TYPE eModule;
	bool fgFound = FALSE;
	uint8_t ucHwDetectReportEn = 0;
	char aucAeeKey[64];

	if (!prAdapter || !prPara) {
		DBGLOG(RLM, ERROR, "prAdapter or prPara is null");
		return WLAN_STATUS_INVALID_DATA;
	}

	ucHwDetectReportEn = prAdapter->rWifiVar.ucHwDetectReportEn;
	DBGLOG(RLM, INFO, "HW Detect Report En[%d]\n", ucHwDetectReportEn);

	if (ucHwDetectReportEn == 0)
		return WLAN_STATUS_SUCCESS;

	if (prPara->ucBandNum > ENUM_BAND_NUM ||
		prPara->ucAntNum > MAX_ANTENNA_NUM) {
		DBGLOG(RLM, ERROR, "Band_num[%d], Ant_num[%d] is invalid",
		prPara->ucBandNum,
		prPara->ucAntNum);
		return WLAN_STATUS_INVALID_DATA;
	}

	u4ErrMask = prPara->u4ErrMask;
	ucBandNum = prPara->ucBandNum;
	ucAntNum = prPara->ucAntNum;
	ucBandMask = prPara->ucBandMask;
	ucAntMask = prPara->ucAntMask;
	eModule = prPara->eModule;

	DBGLOG(RLM, INFO,
		"RptNode[%d]BandNum[%d]AntNum[%d]BandMask[0x%X]AntMask[0x%X]Module[%d]ErrMask[0x%X]\n",
				prPara->fgIsReportNode,
				ucBandNum, ucAntNum,
				ucBandMask, ucAntMask,
				eModule, u4ErrMask);

	/* Obtain error type range for the specific module */
	if (!HwDetectRptErrTypeRangeGet(eModule, &ucErrStart, &ucErrNum)) {
		DBGLOG(RLM, ERROR, "Unsupported module [%d]\n", eModule);
		return WLAN_STATUS_NOT_SUPPORTED;
	}

	/* Find error type in mask; only one type is supported per event */
	for (i = ucErrStart; i < ucErrNum; i++) {
		if (u4ErrMask & BIT(i)) {
			ucErrType = i;
			break;
		}
	}

	if (ucErrType == 0xFF) {
		DBGLOG(RLM, ERROR,
			"No supported ErrType: start[%d] num[%d] mask[0x%X]\n",
			ucErrStart, ucErrNum, u4ErrMask);
		return WLAN_STATUS_NOT_SUPPORTED;
	}

	/* Retrieve the corresponding string messages */
	if (!HwDetectRptMsgInfoGet(eModule, ucErrType, &rMsgPair)) {
		DBGLOG(RLM, ERROR, "Error module & type not found!\n");
		return WLAN_STATUS_NOT_SUPPORTED;
	}

	/* Output report string for each band/antenna combination,
	 * filtered by masks.
	 * If both masks are zero, only [0][0] will be executed and
	 * then break/exit.
	 */
	for (ucBandIdx = 0; ucBandIdx < ucBandNum; ucBandIdx++) {
		if (ucBandMask != 0 && (ucBandMask & BIT(ucBandIdx)) == 0)
			continue;
		for (ucAntIdx = 0; ucAntIdx < ucAntNum; ucAntIdx++) {
			if (ucAntMask != 0 && (ucAntMask & BIT(ucAntIdx)) == 0)
				continue;

			i4BytesWritten = HwDetectRptMsgFill(
				ucBandMask, ucAntMask,
				ucBandIdx, ucAntIdx,
				&rMsgPair,
				sizeof(str_buf),
				(char *)str_buf);

			if (i4BytesWritten > 0) {
				fgFound = TRUE;
				DBGLOG(RLM, INFO, "%s\n", str_buf);

				if (prPara->fgIsReportNode) {
					/* Report to conninfra node */
					conn_dbg_add_log(
						CONN_DBG_LOG_TYPE_HW_ERR,
						str_buf);
				}

				if (ucHwDetectReportEn == 2) {
					i4BytesWritten = snprintf(aucAeeKey,
						sizeof(aucAeeKey),
						"CRDISPATCH_KEY:HW DETECT WLAN b:%01d wf:%01d m:%01d e:%02d",
						ucBandIdx,
						ucAntIdx,
						eModule,
						ucErrType);

					if (i4BytesWritten > 0) {
						kalSendAeeWarning(
						aucAeeKey,
						"HW Detect Report: %s\n",
						str_buf);
					} else {
						DBGLOG(RLM, ERROR,
						"Write Msg fail[%d] bandIdx[%d]antIdx[%d]\n",
						i4BytesWritten,
						ucBandIdx,
						ucAntIdx);
					}
				}

				/* exit early.
				 * If masks are zero, only report once for
				 * per-band or per ant no need to check
				 * all indices;
				 */
				if (ucBandMask == 0 || ucAntMask == 0)
					goto exit_report;
			} else {
				DBGLOG(RLM, ERROR,
				"Write fail[%d] bandIdx[%d]antIdx[%d]\n",
					i4BytesWritten,
					ucBandIdx,
					ucAntIdx);
			}
		}
	}
exit_report:
	if (!fgFound) {
		DBGLOG(RLM, ERROR,
			"No valid band/ant combination found or write fail\n");
		return WLAN_STATUS_INVALID_DATA;
	}
	return WLAN_STATUS_SUCCESS;
}
EXPORT_SYMBOL(HwDetectRptByErrorInfoHdlr);

#endif /* CFG_HW_DETECT_REPORT == 1 */
