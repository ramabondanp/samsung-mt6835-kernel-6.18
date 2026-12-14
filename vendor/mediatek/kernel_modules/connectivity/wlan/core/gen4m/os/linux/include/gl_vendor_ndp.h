/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*
 * Log: gl_vendor_ndp.h
 *
 *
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
#include "gl_wext.h"
#include "wlan_lib.h"
#include <linux/can/netlink.h>
#include <linux/ieee80211.h>
#include <linux/kernel.h>
#include <linux/netdevice.h>
#include <linux/wireless.h>
#include <net/cfg80211.h>
#include <net/netlink.h>

#ifndef _GL_VENDOR_NDP_H_
#define _GL_VENDOR_NDP_N

#if CFG_SUPPORT_NAN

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
 *				P R I V A T E   D A T A
 *******************************************************************************
 */

/*******************************************************************************
 *                                 M A C R O S
 *******************************************************************************
 */
/* NAN Social channels */
#define NAN_SOCIAL_CHANNEL_2_4GHZ 6
#define NAN_SOCIAL_CHANNEL_5GHZ_LOWER_BAND 44
#define NAN_SOCIAL_CHANNEL_5GHZ_UPPER_BAND 149

#define NDP_APP_INFO_LEN 255
#define NDP_PMK_LEN 32
#define NDP_SCID_BUF_LEN 256
#define NDP_NUM_INSTANCE_ID 255

#define NAN_MAX_SERVICE_NAME_LEN 255
#define NAN_PASSPHRASE_MIN_LEN 8
#define NAN_PASSPHRASE_MAX_LEN 63

#define PACKED __packed

/* NDI Interface Create */
struct NdiIfaceCreate {
	uint16_t u2NdpTransactionId;
	char *pucIfaceName;
} PACKED;

/* NDI Interface Delete */
struct NdiIfaceDelete {
	uint16_t u2NdpTransactionId;
	char *pucIfaceName;
} PACKED;

extern struct NanDataPathInitiatorNDPE g_ndpReqNDPE;
extern uint8_t g_aucNanServiceName[NAN_MAX_SERVICE_NAME_LEN];
extern uint8_t g_aucNanServiceId[6];
extern uint8_t g_ucNanLowPowerMode;

extern const struct nla_policy
	mtk_wlan_vendor_ndp_policy[MTK_WLAN_VENDOR_ATTR_NDP_PARAMS_MAX + 1];

/*******************************************************************************
 *                  F U N C T I O N   D E C L A R A T I O N S
 *******************************************************************************
 */
uint32_t nanNdiCreateRspEvent(struct ADAPTER *prAdapter,
				struct NdiIfaceCreate rNdiInterfaceCreate);

uint32_t nanNdiDeleteRspEvent(struct ADAPTER *prAdapter,
				struct NdiIfaceDelete rNdiInterfaceDelete);

uint32_t nanNdpInitiatorRspEvent(struct ADAPTER *prAdapter,
				 struct _NAN_NDP_INSTANCE_T *prNDP,
				 uint32_t rTxDoneStatus);

uint32_t nanNdpResponderUserTimeoutEvent(struct ADAPTER *prAdapter,
					 uint32_t ndp_instance_id,
					 uint16_t u2TransId);

uint32_t nanNdpResponderRspEvent(struct ADAPTER *prAdapter,
				 struct _NAN_NDP_INSTANCE_T *prNDP,
				 uint32_t rTxDoneStatus);

uint32_t nanNdpEndRspEvent(struct ADAPTER *prAdapter,
				 enum _ENUM_DP_PROTOCOL_REASON_CODE_T eReason,
				 uint16_t u2TransId,
				 uint32_t rTxDoneStatus);

int32_t nanNdiCreateHandler(struct GLUE_INFO *prGlueInfo, struct nlattr **tb);

int32_t nanNdiDeleteHandler(struct GLUE_INFO *prGlueInfo, struct nlattr **tb);

int32_t nanNdpInitiatorReqHandler(struct GLUE_INFO *prGlueInfo,
				   struct nlattr **tb);

int32_t nanNdpResponderReqHandler(struct GLUE_INFO *prGlueInfo,
				   struct nlattr **tb);

int32_t nanNdpEndReqHandler(struct GLUE_INFO *prGlueInfo, struct nlattr **tb);

uint32_t nanNdpDataIndEvent(struct ADAPTER *prAdapter,
			    struct _NAN_NDP_INSTANCE_T *prNDP,
			    struct _NAN_NDL_INSTANCE_T *prNDL);

uint32_t nanNdpDataConfirmEvent(struct ADAPTER *prAdapter,
				struct _NAN_NDP_INSTANCE_T *prNDP);

uint32_t nanNdpDataTerminationEvent(struct ADAPTER *prAdapter,
				    struct _NAN_NDP_INSTANCE_T *prNDP);

int mtk_cfg80211_vendor_ndp(struct wiphy *wiphy, struct wireless_dev *wdev,
			    const void *data, int data_len);

int mtk_cfg80211_vendor_ndp_qca(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	const void *data,
	int data_len);

#endif /* CFG_SUPPORT_NAN */
#endif /* _GL_VENDOR_NDP_H_ */
