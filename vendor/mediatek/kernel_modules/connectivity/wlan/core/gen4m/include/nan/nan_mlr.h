/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#ifndef _NAN_MLR_H_
#define _NAN_MLR_H_

#if (CFG_SUPPORT_NAN_OVER_MLR == 1)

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
/* sync with FW (nan_mlr.h) */
enum ENUM_NAN_MLR_POLICY {
	NAN_MLR_POLICY_NOT_SUPPORT = 0,
	NAN_MLR_POLICY_CAP = BIT(0),
	NAN_MLR_POLICY_DISC_BCN = BIT(1),
	NAN_MLR_POLICY_SYNC_BCN = BIT(2),
	NAN_MLR_POLICY_SDF = BIT(3),
	NAN_MLR_POLICY_NDP = BIT(4),
	NAN_MLR_POLICY_DATA = BIT(5)
};

/*******************************************************************************
 *                            P U B L I C   D A T A
 *******************************************************************************
 */

/*******************************************************************************
 *                           P R I V A T E   D A T A
 *******************************************************************************
 */

/*******************************************************************************
 *                                 M A C R O S
 *******************************************************************************
 */
#define NAN_MLR_POLICY_IS_SUPPORT(prAdapter, u4PolicyBit) \
		(MLR_BIT_V1_V2_SUPPORT(prAdapter->u4MlrSupportBitmap) && \
		 ((prAdapter->rWifiVar.ucNanMlrPolicy & (u4PolicyBit)) != 0) \
		 ? TRUE : FALSE)

#define NAN_MLR_CHECK_IF_RCPI_IS_LOW(prAdapter, ucRCPI) \
	(ucRCPI < prAdapter->rWifiVar.ucNanMlrLrRcpiThr)

/*******************************************************************************
 *                              F U N C T I O N S
 *******************************************************************************
 */
void nanMlrUpdatePeerSchDescFromRxDp(struct ADAPTER *prAdapter,
	struct SW_RFB *prSwRfb,
	struct _NAN_ACTION_FRAME_T *prNaf,
	struct _NAN_NDL_INSTANCE_T *prNDL,
	struct _NAN_NDP_INSTANCE_T *prNDP);

void nanMlrTxNafGetRateCode(struct ADAPTER *prAdapter,
	struct BSS_INFO *prBssInfo,
	struct MSDU_INFO *prMsduInfo,
	uint16_t *pu2RateCode);

void nanMlrVendorSpecificAttrHandler(struct ADAPTER *prAdapter,
	enum _NAN_ACTION_T eNanAction,
	struct _NAN_ATTR_VENDOR_SPECIFIC_T *prAttrVendorSpecific,
	struct _NAN_NDL_INSTANCE_T *prNDL);

uint32_t nanMlrGetVendorMlrCapAttr(struct ADAPTER *prAdapter,
	uint8_t **ppucVendorAttr,
	uint32_t *pu4VendorAttrLength);

uint16_t
nanMlrVendorMlrCapAttrLength(struct ADAPTER *prAdapter,
	struct _NAN_NDL_INSTANCE_T *prNDL,
	struct _NAN_NDP_INSTANCE_T *prNDP);

void
nanMlrVendorMlrCapAttrAppend(struct ADAPTER *prAdapter,
	struct MSDU_INFO *prMsduInfo,
	struct _NAN_NDL_INSTANCE_T *prNDL,
	struct _NAN_NDP_INSTANCE_T *prNDP);

uint8_t nanMlrGetPeerMlrCap(struct ADAPTER *prAdapter,
	uint8_t *pucNmiAddr);

uint8_t nanMlrGetPeerRcpi(struct ADAPTER *prAdapter,
	uint8_t *pucNmiAddr);

uint32_t nanMlrUpdatePeerMlrCapRcpi(struct ADAPTER *prAdapter,
	uint8_t *pucNmiAddr,
	uint8_t *pucVendorSpecificAttr,
	uint8_t ucRcpi);

void nanMlrSetupStaRec(struct ADAPTER *prAdapter,
	struct _NAN_NDL_INSTANCE_T *prNDL,
	struct STA_RECORD *prStaRec);

#endif
#endif /*_NAN_MLR_H_ */
