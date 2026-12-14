/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file   "rlm_tasar.h"
 *    \brief
 */


#ifndef _HW_DETECT_RPT_H
#define _HW_DETECT_RPT_H

#if (CFG_HW_DETECT_REPORT == 1)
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
enum ENUM_HW_DETECT_MODULE_TYPE {
	HW_DETECT_MODULE_TXPWR = 0,
	HW_DETECT_MODULE_CAL,
	HW_DETECT_MODULE_DSP,
	HW_DETECT_MODULE_TYPE_NUM
};

enum ENUM_HW_DETECT_TXPWR_ERROR_TYPE {
	HW_DETECT_TXPWR_HW_LIMITER_OFF = 0,
	HW_DETECT_TXPWR_HW_LIMITER_FAIL,
	HW_DETECT_TXPWR_TX_GAIN_OVER_LIMIT,
	HW_DETECT_TXPOWER_ADIE_STAUTS_FAIL,
	HW_DETECT_TXPWR_ETSSI_IN_OUT_OF_RANGE,
	HW_DETECT_TXPWR_UNEXPECTED_TX,
	HW_DETECT_TXPWR_HW_LIMITER_INVALID,
	HW_DETECT_TXPWR_POST_GT_EQUAL_HW_LIMITER,
	HW_DETECT_TXPWR_TSSI_OFFSET_OVERCOMPENSATED,
	HW_DETECT_TXPWR_ERROR_TYPE_NUM
};

enum ENUM_HW_DETECT_CAL_ERROR_TYPE {
	HW_DETECT_CAL_DPD_FAIL = 0,
	HW_DETECT_CAL_TSSI_DNL_NO_FEEDBACK_SIG,
	HW_DETECT_CAL_ERROR_TYPE_NUM
};

enum ENUM_HW_DETECT_DSP_ERROR_TYPE {
	HW_DETECT_DSP_HWLMT_OFF = 0,
	HW_DETECT_DSP_HWLMT_INVALID,
	HW_DETECT_DSP_POSTGT_HWLMT_DELTA_1,
	HW_DETECT_DSP_POSTGT_HWLMT_DELTA_2,
	HW_DETECT_DSP_TSSI_OFST_OVER_THR_1,
	HW_DETECT_DSP_TSSI_OFST_OVER_THR_2,
	HW_DETECT_DSP_ERROR_TYPE_NUM
};
/******************************************************************************
 *                             D A T A   T Y P E S
 ******************************************************************************
 */
struct HW_DETECT_RPT_BY_ERR_INFO_PARAM {
	bool fgIsReportNode;
	uint8_t  aucReserved[7];
	uint32_t u4ErrMask;
	uint8_t ucBandNum;
	uint8_t ucAntNum;
	uint8_t ucBandMask;
	uint8_t ucAntMask;
	enum ENUM_HW_DETECT_MODULE_TYPE eModule;
	uint8_t  u1Reserved[3];
};
/******************************************************************************
 *                            P U B L I C   D A T A
 ******************************************************************************
 */

/******************************************************************************
 *                           P R I V A T E   D A T A
 ******************************************************************************s
 */

/******************************************************************************
 *                                 M A C R O S
 ******************************************************************************
 */
#define HW_DETECT_REPORT_STR_MAX_LEN          64
#define HW_DETECT_REPORT_STR_TO_NODE_MAX_LEN  (HW_DETECT_REPORT_STR_MAX_LEN + 7)
/******************************************************************************
 *                  F U N C T I O N   D E C L A R A T I O N S
 ******************************************************************************
 */
/*----------------------------------------------------------------------------*/
/*!
 * \brief Handle and report error messages to:
 *        (1) the conninfra kernel node;
 *        (2) optionally, trigger a kernel warning.
 *
 * \param[in] prAdapter   Pointer to the adapter structure.
 * \param[in] prErrPara   Pointer to error information parameters.
 *
 * \return value: WLAN_STATUS_SUCCESS       On success.
 * \return value: WLAN_STATUS_INVALID_DATA  On invalid para. or processing fail.
 * \return value: WLAN_STATUS_NOT_SUPPORTED On unsupported module or error type.
 */
/*----------------------------------------------------------------------------*/
uint32_t HwDetectRptByErrorInfoHdlr(struct ADAPTER *prAdapter,
	struct HW_DETECT_RPT_BY_ERR_INFO_PARAM *prErrPara);

#endif /* CFG_HW_DETECT_REPORT == 1 */
#endif /* _HW_DETECT_RPT_H */
