// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file gl_wext_priv.c
 *    \brief This file includes private ioctl support.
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
#include "gl_os.h"
#include "gl_wext_priv.h"
#include "gl_cmd_validate.h"
#include "gl_hook_api.h"
#include "wlan_lib.h"

#if CFG_SUPPORT_QA_TOOL
#include "gl_ate_agent.h"
#include "gl_qa_agent.h"
#endif

#if CFG_SUPPORT_WAPI
#include "gl_sec.h"
#endif
#if CFG_ENABLE_WIFI_DIRECT
#include "gl_p2p_os.h"
#endif

#if CFG_SUPPORT_MET_LOG
#include "gl_met_log.h"
#endif

#if CFG_SUPPORT_NAN
#include "nan_data_engine.h"
#include "nan_sec.h"
#include "nanScheduler.h"
#include "nanRescheduler.h"
#include "nanReg.h"
#include "../../include/wpa_supp/src/ap/wpa_auth_i.h"
#include "../../include/wpa_supp/src/common/wpa_common.h"
#include "../../include/wpa_supp/src/rsn_supp/wpa_i.h"
#if CFG_SUPPORT_NAN_R4_PAIRING
#include "nan_pairing.h"
#endif /* CFG_SUPPORT_NAN_R4_PAIRING */
#endif

#if CFG_SUPPORT_RTT
#include "rtt.h"
#endif

#if CFG_SUPPORT_CSI
#include "gl_csi.h"
#endif

#if (CFG_MTK_SUPPORT_LIGHT_MDDP == 1)
#include "mddp.h"
#endif /* CFG_MTK_SUPPORT_LIGHT_MDDP */
/*
 * #if CFG_SUPPORT_QA_TOOL
 * extern UINT_16 g_u2DumpIndex;
 * #endif
 */

#include "rlm_tasar.h"

/*******************************************************************************
 *                              C O N S T A N T S
 *******************************************************************************
 */
#define	NUM_SUPPORTED_OIDS      ARRAY_SIZE(arWlanOidReqTable)
#if CFG_SUPPORT_NAN
#define CMD_OID_BUF_LENGTH 8000
#else
#define	CMD_OID_BUF_LENGTH	4096
#endif

#if (CFG_SUPPORT_TWT == 1)
#define CMD_TWT_ACTION_SIXTEEN_PARAMS  16
#define CMD_TWT_ACTION_FIFTEEN_PARAMS  15
#define CMD_TWT_ACTION_TWELVE_PARAMS   12
#define CMD_TWT_ACTION_TEN_PARAMS      10
#define CMD_TWT_ACTION_NINE_PARAMS     9
#define CMD_TWT_ACTION_SIX_PARAMS      6
#define CMD_TWT_ACTION_FIVE_PARAMS     5
#define CMD_TWT_ACTION_FOUR_PARAMS     4
#define CMD_TWT_ACTION_THREE_PARAMS    3
#define CMD_TWT_MAX_PARAMS CMD_TWT_ACTION_FIFTEEN_PARAMS
#endif

#define TO_STR(value) #value
#define INT_TO_STR(value) TO_STR(value)

#define CMD_SMPS_ACTION_FOUR_PARAMS       4
#define CMD_SMPS_ACTION_THREE_PARAMS      3
#define CMD_SMPS_ACTION_TWO_PARAMS        2
#define CMD_SMPS_MAX_PARAMS CMD_SMPS_ACTION_FOUR_PARAMS

#if CFG_SUPPORT_PCIE_GEN_SWITCH
#define MAX_PCIE_SPEED		3
#endif

/*******************************************************************************
 *                  F U N C T I O N   D E C L A R A T I O N S
 *******************************************************************************
 */

static int
priv_get_ndis(struct net_device *prNetDev,
	      struct NDIS_TRANSPORT_STRUCT *prNdisReq,
	      uint32_t *pu4OutputLen);

static int
priv_set_ndis(struct net_device *prNetDev,
	      struct NDIS_TRANSPORT_STRUCT *prNdisReq,
	      uint32_t *pu4OutputLen);

static u_int8_t reqSearchSupportedOidEntry(uint32_t rOid,
		struct WLAN_REQ_ENTRY **ppWlanReqEntry);

static uint32_t
reqExtSetAcpiDevicePowerState(struct ADAPTER *prAdapter,
			      void *pvSetBuffer, uint32_t u4SetBufferLen,
			      uint32_t *pu4SetInfoLen);

static uint32_t glWextRfTestSetTestMode(struct ADAPTER *prAdapter,
		void *pvSetBuffer,
		uint32_t u4SetBufferLen,
		uint32_t *pu4SetInfoLen);

static uint32_t glWextRfTestSetAbortTestMode(struct ADAPTER *prAdapter,
		void *pvSetBuffer,
		uint32_t u4SetBufferLen,
		uint32_t *pu4SetInfoLen);

#if (CFG_WIFI_ISO_DETECT == 1)
static int priv_driver_iso_detect(struct GLUE_INFO *prGlueInfo,
				struct COEX_CMD_HANDLER *prCoexCmdHandler,
				signed char *argv[]);
#endif

/*******************************************************************************
 *                       P R I V A T E   D A T A
 *******************************************************************************
 */
static uint8_t aucOidBuf[CMD_OID_BUF_LENGTH] = { 0 };

/* OID processing table */
/* Order is important here because the OIDs should be in order of
 *  increasing value for binary searching.
 */
static struct WLAN_REQ_ENTRY arWlanOidReqTable[] = {
	/* General Operational Characteristics */

	/* Ethernet Operational Characteristics */
	{
		OID_802_3_CURRENT_ADDRESS,
		"OID_802_3_CURRENT_ADDRESS",
		TRUE, TRUE, ENUM_OID_DRIVER_CORE, 6,
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidQueryCurrentAddr,
		"wlanoidQueryCurrentAddr",
		NULL, NULL,
	},
	/* OID_802_3_MULTICAST_LIST */
	/* OID_802_3_MAXIMUM_LIST_SIZE */
	/* Ethernet Statistics */

	/* NDIS 802.11 Wireless LAN OIDs */
	{
		OID_802_11_SUPPORTED_RATES,
		"OID_802_11_SUPPORTED_RATES",
		TRUE, FALSE, ENUM_OID_DRIVER_CORE,
		(sizeof(uint8_t) * PARAM_MAX_LEN_RATES_EX),
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidQuerySupportedRates,
		"wlanoidQuerySupportedRates",
		NULL, NULL,
	},
	/*
	 *  {OID_802_11_CONFIGURATION,
	 *  "OID_802_11_CONFIGURATION",
	 *  TRUE, TRUE, ENUM_OID_GLUE_EXTENSION,
	 *  sizeof(struct PARAM_802_11_CONFIG),
	 *  (PFN_OID_HANDLER_FUNC_REQ)reqExtQueryConfiguration,
	 *  "reqExtQueryConfiguration",
	 *  (PFN_OID_HANDLER_FUNC_REQ)reqExtSetConfiguration,
	 *  "reqExtSetConfiguration",},
	 */
	{
		OID_PNP_SET_POWER,
		"OID_PNP_SET_POWER",
		TRUE, FALSE, ENUM_OID_GLUE_EXTENSION,
		sizeof(enum PARAM_DEVICE_POWER_STATE),
		NULL, NULL,
		(PFN_OID_HANDLER_FUNC_REQ) reqExtSetAcpiDevicePowerState,
		"reqExtSetAcpiDevicePowerState",
	},

	/* Custom OIDs */
	{
		OID_CUSTOM_OID_INTERFACE_VERSION,
		"OID_CUSTOM_OID_INTERFACE_VERSION",
		TRUE, FALSE, ENUM_OID_DRIVER_CORE, 4,
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidQueryOidInterfaceVersion,
		"wlanoidQueryOidInterfaceVersion",
		NULL, NULL,
	},
#if BUILD_QA_DBG
	{
		OID_CUSTOM_MCR_RW,
		"OID_CUSTOM_MCR_RW",
		TRUE, TRUE, ENUM_OID_DRIVER_CORE,
		sizeof(struct PARAM_CUSTOM_MCR_RW_STRUCT),
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidQueryMcrRead,
		"wlanoidQueryMcrRead",
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidSetMcrWrite,
		"wlanoidSetMcrWrite",
	},
	{
		OID_CUSTOM_EEPROM_RW,
		"OID_CUSTOM_EEPROM_RW",
		TRUE, TRUE, ENUM_OID_DRIVER_CORE,
		sizeof(struct PARAM_CUSTOM_EEPROM_RW_STRUCT),
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidQueryEepromRead,
		"wlanoidQueryEepromRead",
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidSetEepromWrite,
		"wlanoidSetEepromWrite",
	},
	{
		OID_CUSTOM_SW_CTRL,
		"OID_CUSTOM_SW_CTRL",
		TRUE, TRUE, ENUM_OID_DRIVER_CORE,
		sizeof(struct PARAM_CUSTOM_SW_CTRL_STRUCT),
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidQuerySwCtrlRead,
		"wlanoidQuerySwCtrlRead",
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidSetSwCtrlWrite,
		"wlanoidSetSwCtrlWrite",
	},
#endif /* BUILD_QA_DBG */
#if CFG_SUPPORT_QA_TOOL
	{
		OID_CUSTOM_TEST_MODE,
		"OID_CUSTOM_TEST_MODE",
		FALSE, FALSE, ENUM_OID_GLUE_EXTENSION, 0,
		NULL, NULL,
		(PFN_OID_HANDLER_FUNC_REQ) glWextRfTestSetTestMode,
		"glWextRfTestSetTestMode",
	},
	{
		OID_CUSTOM_ABORT_TEST_MODE,
		"OID_CUSTOM_ABORT_TEST_MODE",
		FALSE, FALSE, ENUM_OID_GLUE_EXTENSION, 0,
		NULL, NULL,
		(PFN_OID_HANDLER_FUNC_REQ) glWextRfTestSetAbortTestMode,
		"glWextRfTestSetAbortTestMode",
	},
	{
		OID_CUSTOM_MTK_WIFI_TEST,
		"OID_CUSTOM_MTK_WIFI_TEST",
		/* PeiHsuan Temp Remove this check for workaround Gen2/Gen3 EM
		 * Mode Modification
		 */
		/* TRUE, TRUE, ENUM_OID_DRIVER_CORE,
		 * sizeof(PARAM_MTK_WIFI_TEST_STRUCT_T),
		 */
		FALSE, FALSE, ENUM_OID_DRIVER_CORE, 0,
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidRftestQueryAutoTest,
		"wlanoidRftestQueryAutoTest",
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidRftestSetAutoTest,
		"wlanoidRftestSetAutoTest",
	},
	{
		OID_CUSTOM_TEST_ICAP_MODE,
		"OID_CUSTOM_TEST_ICAP_MODE",
		FALSE, FALSE, ENUM_OID_DRIVER_CORE, 0,
		NULL, NULL,
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidRftestSetTestIcapMode,
		"wlanoidRftestSetTestIcapMode",
	},
#endif
	/* OID_CUSTOM_EMULATION_VERSION_CONTROL */

	/* BWCS */
#if CFG_SUPPORT_BCM && CFG_SUPPORT_BCM_BWCS
	{
		OID_CUSTOM_BWCS_CMD,
		"OID_CUSTOM_BWCS_CMD",
		FALSE, FALSE, ENUM_OID_DRIVER_CORE, sizeof(struct PTA_IPC),
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidQueryBT,
		"wlanoidQueryBT",
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidSetBT,
		"wlanoidSetBT"
	},
#endif
#if BUILD_QA_DBG
	{
		OID_CUSTOM_MTK_NVRAM_RW,
		"OID_CUSTOM_MTK_NVRAM_RW",
		TRUE, TRUE, ENUM_OID_DRIVER_CORE,
		sizeof(struct PARAM_CUSTOM_EEPROM_RW_STRUCT),
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidQueryNvramRead,
		"wlanoidQueryNvramRead",
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidSetNvramWrite,
		"wlanoidSetNvramWrite",
	},
#endif
	{
		OID_CUSTOM_CFG_SRC_TYPE,
		"OID_CUSTOM_CFG_SRC_TYPE",
		TRUE, FALSE, ENUM_OID_DRIVER_CORE,
		sizeof(enum ENUM_CFG_SRC_TYPE),
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidQueryCfgSrcType,
		"wlanoidQueryCfgSrcType",
		NULL, NULL,
	},
	{
		OID_CUSTOM_EEPROM_TYPE,
		"OID_CUSTOM_EEPROM_TYPE",
		TRUE, FALSE, ENUM_OID_DRIVER_CORE,
		sizeof(enum ENUM_EEPROM_TYPE),
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidQueryEepromType,
		"wlanoidQueryEepromType",
		NULL, NULL,
	},
#if CFG_SUPPORT_WAPI
	{
		OID_802_11_WAPI_MODE,
		"OID_802_11_WAPI_MODE",
		FALSE, TRUE, ENUM_OID_DRIVER_CORE, 4,
		NULL, NULL,
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidSetWapiMode,
		"wlanoidSetWapiMode"
	},
	{
		OID_802_11_WAPI_ASSOC_INFO,
		"OID_802_11_WAPI_ASSOC_INFO",
		FALSE, FALSE, ENUM_OID_DRIVER_CORE, 0,
		NULL, NULL,
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidSetWapiAssocInfo,
		"wlanoidSetWapiAssocInfo",
	},
	{
		OID_802_11_SET_WAPI_KEY,
		"OID_802_11_SET_WAPI_KEY",
		FALSE, FALSE, ENUM_OID_DRIVER_CORE,
		sizeof(struct PARAM_WPI_KEY),
		NULL, NULL,
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidSetWapiKey,
		"wlanoidSetWapiKey",
	},
#endif
#if CFG_SUPPORT_LOWLATENCY_MODE
	/* Note: we should put following code in order */
	{
		OID_CUSTOM_LOWLATENCY_MODE,	/* 0xFFA0CC00 */
		"OID_CUSTOM_LOWLATENCY_MODE",
		FALSE, FALSE, ENUM_OID_DRIVER_CORE, sizeof(uint32_t) * 7,
		NULL, NULL,
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidSetLowLatencyMode,
		"wlanoidSetLowLatencyMode",
	},
#endif /* CFG_SUPPORT_LOWLATENCY_MODE */
	{
		OID_IPC_WIFI_LOG_UI,
		"OID_IPC_WIFI_LOG_UI",
		TRUE, FALSE, ENUM_OID_DRIVER_CORE,
		sizeof(struct PARAM_WIFI_LOG_LEVEL_UI),
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidQueryWifiLogLevelSupport,
		"wlanoidQueryWifiLogLevelSupport",
		NULL, NULL,
	},
	{
		OID_IPC_WIFI_LOG_LEVEL,
		"OID_IPC_WIFI_LOG_LEVEL",
		TRUE, FALSE, ENUM_OID_DRIVER_CORE,
		sizeof(struct PARAM_WIFI_LOG_LEVEL),
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidQueryWifiLogLevel,
		"wlanoidQueryWifiLogLevel",
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidSetWifiLogLevel,
		"wlanoidSetWifiLogLevel"
	},
#if CFG_SUPPORT_ANT_SWAP
	{
		OID_CUSTOM_QUERY_ANT_SWAP_CAPABILITY,	/* 0xFFA0CD00 */
		"OID_CUSTOM_QUERY_ANT_SWAP_CAPABILITY",
		TRUE, FALSE, ENUM_OID_DRIVER_CORE, sizeof(uint32_t),
		(PFN_OID_HANDLER_FUNC_REQ) wlanoidQueryAntennaSwap,
		"wlanoidQueryAntennaSwap",
		NULL, NULL,
	},
#endif
};

/*******************************************************************************
 *                              F U N C T I O N S
 *******************************************************************************
 */

static int compat_priv(struct net_device *prNetDev,
	     struct iw_request_info *prIwReqInfo,
		 union iwreq_data *prIwReqData, char *pcExtra,
	     int (*priv_func)(struct net_device *prNetDev,
	     struct iw_request_info *prIwReqInfo,
		 union iwreq_data *prIwReqData, char *pcExtra))
{
	struct iw_point *prIwp;
	int ret = 0;
#ifdef CONFIG_COMPAT
	struct compat_iw_point *iwp_compat = NULL;
	struct iw_point iwp = {0};
#endif

	if (!prIwReqData)
		return -EINVAL;

#ifdef CONFIG_COMPAT
	if (prIwReqInfo->flags & IW_REQUEST_FLAG_COMPAT) {
		iwp_compat = (struct compat_iw_point *) &prIwReqData->data;
		iwp.pointer = compat_ptr(iwp_compat->pointer);
		iwp.length = iwp_compat->length;
		iwp.flags = iwp_compat->flags;
		prIwp = &iwp;
	} else
#endif
	prIwp = &prIwReqData->data;


	ret = priv_func(prNetDev, prIwReqInfo,
				(union iwreq_data *)prIwp, pcExtra);

#ifdef CONFIG_COMPAT
	if (prIwReqInfo->flags & IW_REQUEST_FLAG_COMPAT) {
		iwp_compat->pointer = ptr_to_compat(iwp.pointer);
		iwp_compat->length = iwp.length;
		iwp_compat->flags = iwp.flags;
	}
#endif
	return ret;
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief Dispatching function for private ioctl region (SIOCIWFIRSTPRIV ~
 *   SIOCIWLASTPRIV).
 *
 * \param[in] prNetDev Net device requested.
 * \param[in] prIfReq Pointer to ifreq structure.
 * \param[in] i4Cmd Command ID between SIOCIWFIRSTPRIV and SIOCIWLASTPRIV.
 *
 * \retval 0 for success.
 * \retval -EOPNOTSUPP If cmd is not supported.
 * \retval -EFAULT For fail.
 *
 */
/*----------------------------------------------------------------------------*/
int priv_support_ioctl(struct net_device *prNetDev,
		       struct ifreq *prIfReq, int i4Cmd)
{
	/* prIfReq is verified in the caller function wlanDoIOCTL() */
	struct iwreq *prIwReq = (struct iwreq *)prIfReq;
	struct iw_request_info rIwReqInfo;

	/* prNetDev is verified in the caller function wlanDoIOCTL() */

	/* Prepare the call */
	rIwReqInfo.cmd = (__u16) i4Cmd;
	rIwReqInfo.flags = 0;

	switch (i4Cmd) {
	case IOCTL_SET_INT:
		/* NOTE(Kevin): 1/3 INT Type <= IFNAMSIZ, so we don't need
		 *              copy_from/to_user()
		 */
		return priv_set_int(prNetDev, &rIwReqInfo, &(prIwReq->u),
				    (char *) &(prIwReq->u));

	case IOCTL_GET_INT:
		/* NOTE(Kevin): 1/3 INT Type <= IFNAMSIZ, so we don't need
		 *              copy_from/to_user()
		 */
		return priv_get_int(prNetDev, &rIwReqInfo, &(prIwReq->u),
				    (char *) &(prIwReq->u));

	case IOCTL_SET_STRUCT:
	case IOCTL_SET_STRUCT_FOR_EM:
		return priv_set_struct(prNetDev, &rIwReqInfo, &prIwReq->u,
				       (char *) &(prIwReq->u));

	case IOCTL_GET_STRUCT:
		return priv_get_struct(prNetDev, &rIwReqInfo, &prIwReq->u,
				       (char *) &(prIwReq->u));

#if (CFG_SUPPORT_QA_TOOL)
	case IOCTL_QA_TOOL_DAEMON:
	case SIOCDEVPRIVATE+2:
		return priv_qa_agent(prNetDev, &rIwReqInfo, &(prIwReq->u),
				     (char *) &(prIwReq->u));
#endif

#if CFG_SUPPORT_NAN_PRIV
	case IOCTL_NAN_STRUCT:
		return priv_nan_struct(prNetDev, &rIwReqInfo, &(prIwReq->u),
				       (char *)&(prIwReq->u));
#endif

#if CFG_ENABLE_WIFI_DIRECT
	/* This case need to fall through */
	case IOC_AP_GET_STA_LIST:
	/* This case need to fall through */
	case IOC_AP_SET_MAC_FLTR:
	/* This case need to fall through */
	case IOC_AP_SET_CFG:
	/* This case need to fall through */
	case IOC_AP_STA_DISASSOC:
	/* This case need to fall through */
	case IOC_AP_SET_NSS:
	/* This case need to fall through */
	case IOC_AP_SET_BW:
		return priv_set_ap(prNetDev, &rIwReqInfo, &(prIwReq->u),
				     (char *) &(prIwReq->u));
#endif
	case IOCTL_GET_STR:

	default:
		return -EOPNOTSUPP;

	}			/* end of switch */

}				/* priv_support_ioctl */

/*----------------------------------------------------------------------------*/
/*!
 * \brief Private ioctl set int handler.
 *
 * \param[in] prNetDev Net device requested.
 * \param[in] prIwReqInfo Pointer to iwreq structure.
 * \param[in] prIwReqData The ioctl data structure, use the field of
 *            sub-command.
 * \param[in] pcExtra The buffer with input value
 *
 * \retval 0 For success.
 * \retval -EOPNOTSUPP If cmd is not supported.
 * \retval -EINVAL If a value is out of range.
 *
 */
/*----------------------------------------------------------------------------*/
int
__priv_set_int(struct net_device *prNetDev,
	     struct iw_request_info *prIwReqInfo,
	     union iwreq_data *prIwReqData, char *pcExtra)
{
	uint32_t u4SubCmd;
	uint32_t *pu4IntBuf;
	struct NDIS_TRANSPORT_STRUCT *prNdisReq;
	struct GLUE_INFO *prGlueInfo;
	uint32_t u4BufLen = 0;
	int status = 0;
	struct PTA_IPC *prPtaIpc;

	ASSERT(prNetDev);
	ASSERT(prIwReqInfo);
	ASSERT(prIwReqData);
	ASSERT(pcExtra);

	if (GLUE_CHK_PR3(prNetDev, prIwReqData, pcExtra) == FALSE)
		return -EINVAL;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	u4SubCmd = (uint32_t) prIwReqData->mode;
	pu4IntBuf = (uint32_t *) pcExtra;

	switch (u4SubCmd) {
	case PRIV_CMD_TEST_MODE:
		prNdisReq = (struct NDIS_TRANSPORT_STRUCT *) &aucOidBuf[0];

		if (pu4IntBuf[1] == PRIV_CMD_TEST_MAGIC_KEY) {
			prNdisReq->ndisOidCmd = OID_CUSTOM_TEST_MODE;
		} else if (pu4IntBuf[1] == 0) {
			prNdisReq->ndisOidCmd = OID_CUSTOM_ABORT_TEST_MODE;
		} else if (pu4IntBuf[1] == PRIV_CMD_TEST_MAGIC_KEY_ICAP) {
			prNdisReq->ndisOidCmd = OID_CUSTOM_TEST_ICAP_MODE;
		} else {
			status = 0;
			break;
		}
		prNdisReq->inNdisOidlength = 0;
		prNdisReq->outNdisOidLength = 0;

		/* Execute this OID */
		status = priv_set_ndis(prNetDev, prNdisReq, &u4BufLen);
		break;

	case PRIV_CMD_TEST_CMD:
		prNdisReq = (struct NDIS_TRANSPORT_STRUCT *) &aucOidBuf[0];

		kalMemCopy(&prNdisReq->ndisOidContent[0], &pu4IntBuf[1], 8);

		prNdisReq->ndisOidCmd = OID_CUSTOM_MTK_WIFI_TEST;
		prNdisReq->inNdisOidlength = 8;
		prNdisReq->outNdisOidLength = 8;

		/* Execute this OID */
		status = priv_set_ndis(prNetDev, prNdisReq, &u4BufLen);
		break;

#if BUILD_QA_DBG
#if CFG_SUPPORT_PRIV_MCR_RW
	case PRIV_CMD_ACCESS_MCR:
		prNdisReq = (struct NDIS_TRANSPORT_STRUCT *) &aucOidBuf[0];

		if (!prGlueInfo->fgMcrAccessAllowed) {
			if (pu4IntBuf[1] == PRIV_CMD_TEST_MAGIC_KEY
			    && pu4IntBuf[2] == PRIV_CMD_TEST_MAGIC_KEY)
				prGlueInfo->fgMcrAccessAllowed = TRUE;
			status = 0;
			break;
		}

		if (pu4IntBuf[1] == PRIV_CMD_TEST_MAGIC_KEY
		    && pu4IntBuf[2] == PRIV_CMD_TEST_MAGIC_KEY) {
			status = 0;
			break;
		}

		kalMemCopy(&prNdisReq->ndisOidContent[0], &pu4IntBuf[1], 8);

		prNdisReq->ndisOidCmd = OID_CUSTOM_MCR_RW;
		prNdisReq->inNdisOidlength = 8;
		prNdisReq->outNdisOidLength = 8;

		/* Execute this OID */
		status = priv_set_ndis(prNetDev, prNdisReq, &u4BufLen);
		break;
#endif
#endif

	case PRIV_CMD_SW_CTRL:
		prNdisReq = (struct NDIS_TRANSPORT_STRUCT *) &aucOidBuf[0];

		kalMemCopy(&prNdisReq->ndisOidContent[0], &pu4IntBuf[1], 8);

		prNdisReq->ndisOidCmd = OID_CUSTOM_SW_CTRL;
		prNdisReq->inNdisOidlength = 8;
		prNdisReq->outNdisOidLength = 8;

		/* Execute this OID */
		status = priv_set_ndis(prNetDev, prNdisReq, &u4BufLen);
		break;

#if CFG_TCP_IP_CHKSUM_OFFLOAD
	case PRIV_CMD_CSUM_OFFLOAD: {
		uint32_t u4CSUMFlags;

		if (pu4IntBuf[1] == 1)
			u4CSUMFlags = CSUM_OFFLOAD_EN_ALL;
		else if (pu4IntBuf[1] == 0)
			u4CSUMFlags = 0;
		else
			return -EINVAL;

		if (kalIoctl(prGlueInfo, wlanoidSetCSUMOffload,
		    (void *)&u4CSUMFlags, sizeof(uint32_t),
		    &u4BufLen) == WLAN_STATUS_SUCCESS) {
			if (pu4IntBuf[1] == 1)
				prNetDev->features |= NETIF_F_IP_CSUM |
						      NETIF_F_IPV6_CSUM |
						      NETIF_F_RXCSUM;
			else if (pu4IntBuf[1] == 0)
				prNetDev->features &= ~(NETIF_F_IP_CSUM |
							NETIF_F_IPV6_CSUM |
							NETIF_F_RXCSUM);
		}
	}
	break;
#endif /* CFG_TCP_IP_CHKSUM_OFFLOAD */

	case PRIV_CMD_POWER_MODE: {
		struct PARAM_POWER_MODE_ rPowerMode;

		rPowerMode.ePowerMode = (enum PARAM_POWER_MODE)
					pu4IntBuf[1];
		rPowerMode.ucBssIdx = wlanGetBssIdx(prNetDev);

		/* pu4IntBuf[0] is used as input SubCmd */
		kalIoctl(prGlueInfo, wlanoidSet802dot11PowerSaveProfile,
			 &rPowerMode, sizeof(struct PARAM_POWER_MODE_),
			 &u4BufLen);
	}
	break;

	case PRIV_CMD_WMM_PS: {
		struct PARAM_CUSTOM_WMM_PS_TEST_STRUCT rWmmPsTest;

		rWmmPsTest.bmfgApsdEnAc = (uint8_t) pu4IntBuf[1];
		rWmmPsTest.ucIsEnterPsAtOnce = (uint8_t) pu4IntBuf[2];
		rWmmPsTest.ucIsDisableUcTrigger = (uint8_t) pu4IntBuf[3];
		rWmmPsTest.reserved = 0;
		rWmmPsTest.ucBssIdx = wlanGetBssIdx(prNetDev);
		kalIoctl(prGlueInfo, wlanoidSetWiFiWmmPsTest,
			 (void *)&rWmmPsTest,
			 sizeof(struct PARAM_CUSTOM_WMM_PS_TEST_STRUCT),
			 &u4BufLen);
	}
	break;

	case PRIV_CUSTOM_BWCS_CMD:

		DBGLOG(REQ, DEBUG,
		       "pu4IntBuf[1] = %x, size of struct PTA_IPC = %d.\n",
		       pu4IntBuf[1], (uint32_t) sizeof(struct PTA_IPC));

		prPtaIpc = (struct PTA_IPC *) aucOidBuf;
		prPtaIpc->u.aucBTPParams[0] = (uint8_t) (pu4IntBuf[1] >>
					      24);
		prPtaIpc->u.aucBTPParams[1] = (uint8_t) (pu4IntBuf[1] >>
					      16);
		prPtaIpc->u.aucBTPParams[2] = (uint8_t) (pu4IntBuf[1] >> 8);
		prPtaIpc->u.aucBTPParams[3] = (uint8_t) (pu4IntBuf[1]);

		DBGLOG(REQ, DEBUG,
		       "BCM BWCS CMD : PRIV_CUSTOM_BWCS_CMD : aucBTPParams[0] = %02x, aucBTPParams[1] = %02x.\n",
		       prPtaIpc->u.aucBTPParams[0],
		       prPtaIpc->u.aucBTPParams[1]);
		DBGLOG(REQ, DEBUG,
		       "BCM BWCS CMD : PRIV_CUSTOM_BWCS_CMD : aucBTPParams[2] = %02x, aucBTPParams[3] = %02x.\n",
		       prPtaIpc->u.aucBTPParams[2],
		       prPtaIpc->u.aucBTPParams[3]);

		status = wlanoidSetBT(prGlueInfo->prAdapter,
				(void *)&aucOidBuf[0], sizeof(struct PTA_IPC),
				&u4BufLen);

		if (status != WLAN_STATUS_SUCCESS)
			status = -EFAULT;

		break;

	case PRIV_CMD_BAND_CONFIG: {
		DBGLOG(INIT, DEBUG, "CMD set_band = %u\n",
		       (uint32_t) pu4IntBuf[1]);
	}
	break;

#if CFG_ENABLE_WIFI_DIRECT
	case PRIV_CMD_P2P_MODE: {
		struct PARAM_CUSTOM_P2P_SET_WITH_LOCK_STRUCT rSetP2P;
		uint32_t rWlanStatus = WLAN_STATUS_SUCCESS;

		kalMemSet(&rSetP2P, 0, sizeof(rSetP2P));
		rSetP2P.u4Enable = pu4IntBuf[1];
		rSetP2P.u4Mode = pu4IntBuf[2];
		rSetP2P.fgIsRtnlLockAcquired = TRUE;
#if 1
		if (!rSetP2P.u4Enable)
			p2pNetUnregister(prGlueInfo, TRUE, FALSE);

		/* pu4IntBuf[0] is used as input SubCmd */
		rWlanStatus = kalIoctl(prGlueInfo, wlanoidSetP2pMode,
			(void *)&rSetP2P,
			sizeof(struct PARAM_CUSTOM_P2P_SET_WITH_LOCK_STRUCT),
			&u4BufLen);

		if ((rSetP2P.u4Enable)
		    && (rWlanStatus == WLAN_STATUS_SUCCESS))
			p2pNetRegister(prGlueInfo, TRUE);
#endif

	}
	break;
#endif

	case PRIV_CMD_SET_SER:
		kalIoctl(prGlueInfo, wlanoidSetSer, (void *)&pu4IntBuf[1],
			 sizeof(uint32_t), &u4BufLen);
		break;

	default:
		return -EOPNOTSUPP;
	}

	return status;
}				/* __priv_set_int */

int
priv_set_int(struct net_device *prNetDev,
	     struct iw_request_info *prIwReqInfo,
	     union iwreq_data *prIwReqData, char *pcExtra)
{
#if BUILD_QA_DBG
	DBGLOG(REQ, LOUD, "cmd=%x, flags=%x\n",
	     prIwReqInfo->cmd, prIwReqInfo->flags);
	DBGLOG(REQ, LOUD, "mode=%x, flags=%x\n",
	     prIwReqData->mode, prIwReqData->data.flags);

	return compat_priv(prNetDev, prIwReqInfo,
	     prIwReqData, pcExtra, __priv_set_int);
#else
	DBGLOG(REQ, WARN, "not support in user load");
	return 0;
#endif
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief Private ioctl get int handler.
 *
 * \param[in] pDev Net device requested.
 * \param[out] pIwReq Pointer to iwreq structure.
 * \param[in] prIwReqData The ioctl req structure, use the field of sub-command.
 * \param[out] pcExtra The buffer with put the return value
 *
 * \retval 0 For success.
 * \retval -EOPNOTSUPP If cmd is not supported.
 * \retval -EFAULT For fail.
 *
 */
/*----------------------------------------------------------------------------*/
int
__priv_get_int(struct net_device *prNetDev,
	     struct iw_request_info *prIwReqInfo,
	     union iwreq_data *prIwReqData, char *pcExtra)
{
	uint32_t u4SubCmd;
	uint32_t *pu4IntBuf;
	struct GLUE_INFO *prGlueInfo;
	uint32_t u4BufLen = 0;
	int status = 0;
	struct NDIS_TRANSPORT_STRUCT *prNdisReq;
	int32_t ch[50] = {0};
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	ASSERT(prNetDev);
	ASSERT(prIwReqInfo);
	ASSERT(prIwReqData);
	ASSERT(pcExtra);
	if (GLUE_CHK_PR3(prNetDev, prIwReqData, pcExtra) == FALSE)
		return -EINVAL;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	u4SubCmd = (uint32_t) prIwReqData->mode;
	pu4IntBuf = (uint32_t *) pcExtra;

	switch (u4SubCmd) {
	case PRIV_CMD_TEST_CMD:
		prNdisReq = (struct NDIS_TRANSPORT_STRUCT *) &aucOidBuf[0];

		kalMemCopy(&prNdisReq->ndisOidContent[0], &pu4IntBuf[1], 8);

		prNdisReq->ndisOidCmd = OID_CUSTOM_MTK_WIFI_TEST;
		prNdisReq->inNdisOidlength = 8;
		prNdisReq->outNdisOidLength = 8;

		status = priv_get_ndis(prNetDev, prNdisReq, &u4BufLen);
		if (status == 0) {
			prIwReqData->mode = *(uint32_t *)
					    &prNdisReq->ndisOidContent[4];

		}
		return status;

#if BUILD_QA_DBG
#if CFG_SUPPORT_PRIV_MCR_RW
	case PRIV_CMD_ACCESS_MCR:
		prNdisReq = (struct NDIS_TRANSPORT_STRUCT *) &aucOidBuf[0];

		if (!prGlueInfo->fgMcrAccessAllowed) {
			status = 0;
			return status;
		}

		kalMemCopy(&prNdisReq->ndisOidContent[0], &pu4IntBuf[1], 8);

		prNdisReq->ndisOidCmd = OID_CUSTOM_MCR_RW;
		prNdisReq->inNdisOidlength = 8;
		prNdisReq->outNdisOidLength = 8;

		status = priv_get_ndis(prNetDev, prNdisReq, &u4BufLen);
		if (status == 0) {
			prIwReqData->mode = *(uint32_t *)
					    &prNdisReq->ndisOidContent[4];
		}
		return status;
#endif
#endif

	case PRIV_CMD_DUMP_MEM:
		DBGLOG(INIT, DEBUG, "No support dump memory\n");
		prIwReqData->mode = 0;

		return status;

	case PRIV_CMD_SW_CTRL:
		prNdisReq = (struct NDIS_TRANSPORT_STRUCT *) &aucOidBuf[0];

		kalMemCopy(&prNdisReq->ndisOidContent[0], &pu4IntBuf[1], 8);

		prNdisReq->ndisOidCmd = OID_CUSTOM_SW_CTRL;
		prNdisReq->inNdisOidlength = 8;
		prNdisReq->outNdisOidLength = 8;

		status = priv_get_ndis(prNetDev, prNdisReq, &u4BufLen);
		if (status == 0) {
			prIwReqData->mode = *(uint32_t *)
					    &prNdisReq->ndisOidContent[4];
		}
		return status;

/* fos_change begin */
	case PRIV_CMD_SHOW_CHANNEL:
	{
		uint32_t freq = 0;
		uint32_t u4Status;

		u4Status = kalIoctlByBssIdx(prGlueInfo,
			wlanoidQueryFrequency, &freq,
			sizeof(uint32_t), &u4BufLen, ucBssIndex);
		if (u4Status == WLAN_STATUS_SUCCESS)
			prIwReqData->mode = freq/1000; /* Hz->MHz */

		return u4Status == WLAN_STATUS_SUCCESS ? 0 : -EFAULT;
	}

	case PRIV_CMD_BAND_CONFIG:
		DBGLOG(INIT, DEBUG, "CMD get_band=\n");
		prIwReqData->mode = 0;
		return status;

	default:
		break;
	}

	u4SubCmd = (uint32_t) prIwReqData->data.flags;

	switch (u4SubCmd) {
	case PRIV_CMD_GET_CH_LIST: {
		uint16_t i, j = 0;
		uint8_t NumOfChannel = 50;
		uint8_t ucMaxChannelNum = 50;
		struct RF_CHANNEL_INFO *aucChannelList;

		DBGLOG(RLM, INFO, "Domain: Query Channel List.\n");
		aucChannelList = (struct RF_CHANNEL_INFO *)
			kalMemAlloc(sizeof(struct RF_CHANNEL_INFO)
				*ucMaxChannelNum, VIR_MEM_TYPE);
		if (!aucChannelList) {
			DBGLOG(REQ, ERROR,
				"Can not alloc memory for rf channel info\n");
			return -ENOMEM;
		}
		kalMemZero(aucChannelList,
			sizeof(struct RF_CHANNEL_INFO)*ucMaxChannelNum);

		kalGetChannelList(prGlueInfo, BAND_NULL, ucMaxChannelNum,
				  &NumOfChannel, aucChannelList);
		if (NumOfChannel > ucMaxChannelNum)
			NumOfChannel = ucMaxChannelNum;

		if (kalIsAPmode(prGlueInfo)) {
			for (i = 0; i < NumOfChannel; i++) {
				if ((aucChannelList[i].ucChannelNum <= 13) ||
				    (aucChannelList[i].ucChannelNum == 36
				     || aucChannelList[i].ucChannelNum == 40
				     || aucChannelList[i].ucChannelNum == 44
				     || aucChannelList[i].ucChannelNum == 48)) {
					ch[j] = (int32_t) aucChannelList[i]
								.ucChannelNum;
					j++;
				}
			}
		} else {
			for (j = 0; j < NumOfChannel; j++)
				ch[j] = (int32_t)aucChannelList[j].ucChannelNum;
		}
		kalMemFree(aucChannelList, VIR_MEM_TYPE,
			sizeof(struct RF_CHANNEL_INFO)*ucMaxChannelNum);

		prIwReqData->data.length = j;
		if (copy_to_user(prIwReqData->data.pointer, ch,
				 NumOfChannel * sizeof(int32_t)))
			return -EFAULT;
		else
			return status;
	}
	case PRIV_CMD_GET_FW_VERSION: {
			uint16_t u2Len = 0;
			struct ADAPTER *prAdapter;

			prAdapter = prGlueInfo->prAdapter;
			if (prAdapter) {
				u2Len = kalStrLen(
					prAdapter->rVerInfo.aucReleaseManifest);
				DBGLOG(REQ, DEBUG,
					"Get FW manifest version: %d\n", u2Len);
				prIwReqData->data.length = u2Len;
				if (copy_to_user(prIwReqData->data.pointer,
					prAdapter->rVerInfo.aucReleaseManifest,
					u2Len * sizeof(uint8_t)))
					return -EFAULT;
				else
					return status;
			}
			DBGLOG(REQ, WARN, "Fail to get FW manifest version\n");
			return status;
		}
	default:
		return -EOPNOTSUPP;
	}

	return status;
}				/* __priv_get_int */

int
priv_get_int(struct net_device *prNetDev,
	     struct iw_request_info *prIwReqInfo,
	     union iwreq_data *prIwReqData, char *pcExtra)
{
#if BUILD_QA_DBG
	DBGLOG(REQ, LOUD, "cmd=%x, flags=%x\n",
	     prIwReqInfo->cmd, prIwReqInfo->flags);
	DBGLOG(REQ, LOUD, "mode=%x, flags=%x\n",
	     prIwReqData->mode, prIwReqData->data.flags);

	return compat_priv(prNetDev, prIwReqInfo,
	     prIwReqData, pcExtra, __priv_get_int);
#else
	DBGLOG(REQ, WARN, "not support in user load");
	return 0;
#endif
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief Private ioctl get int array handler.
 *
 * \param[in] pDev Net device requested.
 * \param[out] pIwReq Pointer to iwreq structure.
 * \param[in] prIwReqData The ioctl req structure, use the field of sub-command.
 * \param[out] pcExtra The buffer with put the return value
 *
 * \retval 0 For success.
 * \retval -EOPNOTSUPP If cmd is not supported.
 * \retval -EFAULT For fail.
 *
 */
/*----------------------------------------------------------------------------*/
int
__priv_get_ints(struct net_device *prNetDev,
	      struct iw_request_info *prIwReqInfo,
	      union iwreq_data *prIwReqData, char *pcExtra)
{
	uint32_t u4SubCmd;
	struct GLUE_INFO *prGlueInfo;
	int status = 0;
	int32_t ch[50];

	ASSERT(prNetDev);
	ASSERT(prIwReqInfo);
	ASSERT(prIwReqData);
	ASSERT(pcExtra);
	if (GLUE_CHK_PR3(prNetDev, prIwReqData, pcExtra) == FALSE)
		return -EINVAL;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	u4SubCmd = (uint32_t) prIwReqData->data.flags;

	switch (u4SubCmd) {
	case PRIV_CMD_GET_CH_LIST: {
		uint16_t i;
		uint8_t NumOfChannel = 50;
		uint8_t ucMaxChannelNum = 50;
		struct RF_CHANNEL_INFO *aucChannelList;

		aucChannelList = (struct RF_CHANNEL_INFO *)
			kalMemAlloc(sizeof(struct RF_CHANNEL_INFO)
				*ucMaxChannelNum, VIR_MEM_TYPE);
		if (!aucChannelList) {
			DBGLOG(REQ, ERROR,
				"Can not alloc memory for rf channel info\n");
			return -ENOMEM;
		}
		kalMemZero(aucChannelList,
			sizeof(struct RF_CHANNEL_INFO)*ucMaxChannelNum);

		kalGetChannelList(prGlueInfo, BAND_NULL, ucMaxChannelNum,
				  &NumOfChannel, aucChannelList);
		if (NumOfChannel > ucMaxChannelNum)
			NumOfChannel = ucMaxChannelNum;

		for (i = 0; i < NumOfChannel; i++)
			ch[i] = (int32_t) aucChannelList[i].ucChannelNum;

		kalMemFree(aucChannelList, VIR_MEM_TYPE,
			sizeof(struct RF_CHANNEL_INFO)*ucMaxChannelNum);

		prIwReqData->data.length = NumOfChannel;
		if (copy_to_user(prIwReqData->data.pointer, ch,
				 NumOfChannel * sizeof(int32_t)))
			return -EFAULT;
		else
			return status;
	}
	default:
		break;
	}

	return status;
}				/* __priv_get_ints */

int
priv_get_ints(struct net_device *prNetDev,
	     struct iw_request_info *prIwReqInfo,
	     union iwreq_data *prIwReqData, char *pcExtra)
{
#if BUILD_QA_DBG
	DBGLOG(REQ, LOUD, "cmd=%x, flags=%x\n",
	     prIwReqInfo->cmd, prIwReqInfo->flags);
	DBGLOG(REQ, LOUD, "mode=%x, flags=%x\n",
	     prIwReqData->mode, prIwReqData->data.flags);

	return compat_priv(prNetDev, prIwReqInfo,
	    prIwReqData, pcExtra, __priv_get_ints);
#else
	DBGLOG(REQ, WARN, "not support in user load");
	return 0;
#endif
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief Private ioctl set structure handler.
 *
 * \param[in] pDev Net device requested.
 * \param[in] prIwReqData Pointer to iwreq_data structure.
 *
 * \retval 0 For success.
 * \retval -EOPNOTSUPP If cmd is not supported.
 * \retval -EINVAL If a value is out of range.
 *
 */
/*----------------------------------------------------------------------------*/
int
__priv_set_struct(struct net_device *prNetDev,
		struct iw_request_info *prIwReqInfo,
		union iwreq_data *prIwReqData, char *pcExtra)
{
	uint32_t u4SubCmd = 0;
	int status = 0;
	/* WLAN_STATUS rStatus = WLAN_STATUS_SUCCESS; */
	uint32_t u4CmdLen = 0;
	struct NDIS_TRANSPORT_STRUCT *prNdisReq;

	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t u4BufLen = 0;
#if CFG_SUPPORT_WPS2
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);
#endif

	/* ASSERT(prIwReqInfo); */
	/* ASSERT(pcExtra); */
	if (prNetDev == NULL) {
		DBGLOG(REQ, ERROR, "prNetDev is NULL\n");
		return -EINVAL;
	}
	if (prIwReqData == NULL) {
		DBGLOG(REQ, ERROR, "prIwReqData is NULL\n");
		return -EINVAL;
	}

	kalMemZero(&aucOidBuf[0], sizeof(aucOidBuf));

	if (GLUE_CHK_PR2(prNetDev, prIwReqData) == FALSE)
		return -EINVAL;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	u4SubCmd = (uint32_t) prIwReqData->data.flags;

	switch (u4SubCmd) {

	case PRIV_CUSTOM_BWCS_CMD:
		u4CmdLen = prIwReqData->data.length * sizeof(uint32_t);
		if (sizeof(struct PTA_IPC) < u4CmdLen) {
			DBGLOG(REQ, ERROR,
			       "u4CmdLen: %d > sizeof(struct PTA_IPC): %d\n",
			       u4CmdLen, sizeof(struct PTA_IPC));
			return -EFAULT;
		}
#if CFG_SUPPORT_BCM && CFG_SUPPORT_BCM_BWCS && CFG_SUPPORT_BCM_BWCS_DEBUG
		DBGLOG(REQ, DEBUG,
		       "ucCmdLen = %d, size of struct PTA_IPC = %d, prIwReqData->data = 0x%x.\n",
		       u4CmdLen, sizeof(struct PTA_IPC), prIwReqData->data);

		DBGLOG(REQ, DEBUG,
		       "priv_set_struct(): prIwReqInfo->cmd(0x%X), u4SubCmd(%ld)\n",
		       prIwReqInfo->cmd,
		       u4SubCmd);
		DBGLOG(REQ, DEBUG, "*pcExtra = 0x%x\n", *pcExtra);
#endif

		if (copy_from_user(&aucOidBuf[0], prIwReqData->data.pointer,
				   u4CmdLen)) {
			status = -EFAULT;	/* return -EFAULT; */
			break;
		}
#if CFG_SUPPORT_BCM && CFG_SUPPORT_BCM_BWCS && CFG_SUPPORT_BCM_BWCS_DEBUG
		DBGLOG(REQ, DEBUG,
		       "priv_set_struct(): BWCS CMD = %02x%02x%02x%02x\n",
		       aucOidBuf[2], aucOidBuf[3],
		       aucOidBuf[4], aucOidBuf[5]);
#endif
		status = wlanoidSetBT(prGlueInfo->prAdapter,
				(void *)&aucOidBuf[0], u4CmdLen, &u4BufLen);

		if (status != WLAN_STATUS_SUCCESS)
			status = -EFAULT;

		break;

#if CFG_SUPPORT_WPS2
	case PRIV_CMD_WSC_PROBE_REQ: {
		struct CONNECTION_SETTINGS *prConnSettings =
			aisGetConnSettings(prGlueInfo->prAdapter,
			ucBssIndex);

		/* retrieve IE for Probe Request */
		u4CmdLen = prIwReqData->data.length;
		if (u4CmdLen > GLUE_INFO_WSCIE_LENGTH) {
			DBGLOG(REQ, ERROR, "Input data length is invalid %u\n",
			       u4CmdLen);
			return -EINVAL;
		}

		if (prIwReqData->data.length > 0) {
			if (copy_from_user(prConnSettings->aucWSCIE,
					   prIwReqData->data.pointer,
					   u4CmdLen)) {
				status = -EFAULT;
				break;
			}
			prConnSettings->u2WSCIELen = u4CmdLen;
		} else {
			prConnSettings->u2WSCIELen = 0;
		}
	}
	break;
#endif
	case PRIV_CMD_OID:
		u4CmdLen = prIwReqData->data.length;
		if (u4CmdLen > CMD_OID_BUF_LENGTH) {
			DBGLOG(REQ, ERROR, "Input data length is invalid %u\n",
			       u4CmdLen);
			return -EINVAL;
		}
		if (copy_from_user(&aucOidBuf[0], prIwReqData->data.pointer,
				   u4CmdLen)) {
			status = -EFAULT;
			break;
		}
		if (!kalMemCmp(&aucOidBuf[0], pcExtra, u4CmdLen)) {
			/* ToDo:: DBGLOG */
			DBGLOG(REQ, DEBUG, "pcExtra buffer is valid\n");
		} else {
			DBGLOG(REQ, DEBUG, "pcExtra 0x%p\n", pcExtra);
		}
		/* Execute this OID */
		status = priv_set_ndis(prNetDev,
				(struct NDIS_TRANSPORT_STRUCT *) &aucOidBuf[0],
				&u4BufLen);
		/* Copy result to user space */
		((struct NDIS_TRANSPORT_STRUCT *)
		 &aucOidBuf[0])->outNdisOidLength = u4BufLen;

		if (copy_to_user(prIwReqData->data.pointer, &aucOidBuf[0],
		    OFFSET_OF(struct NDIS_TRANSPORT_STRUCT, ndisOidContent))) {
			DBGLOG(REQ, DEBUG, "copy_to_user oidBuf fail\n");
			status = -EFAULT;
		}

		break;

	case PRIV_CMD_SW_CTRL:
		u4CmdLen = prIwReqData->data.length;
		prNdisReq = (struct NDIS_TRANSPORT_STRUCT *) &aucOidBuf[0];

		if (u4CmdLen > sizeof(prNdisReq->ndisOidContent)) {
			DBGLOG(REQ, ERROR, "Input data length is invalid %u\n",
			       u4CmdLen);
			return -EINVAL;
		}

		if (copy_from_user(&prNdisReq->ndisOidContent[0],
				   prIwReqData->data.pointer, u4CmdLen)) {
			status = -EFAULT;
			break;
		}
		prNdisReq->ndisOidCmd = OID_CUSTOM_SW_CTRL;
		prNdisReq->inNdisOidlength = 8;
		prNdisReq->outNdisOidLength = 8;

		/* Execute this OID */
		status = priv_set_ndis(prNetDev, prNdisReq, &u4BufLen);
		break;

	case PRIV_CMD_GET_WIFI_TYPE:
		{
			int32_t i4ResultLen;

			u4CmdLen = prIwReqData->data.length;
			if (u4CmdLen >= CMD_OID_BUF_LENGTH) {
				DBGLOG(REQ, ERROR,
				       "u4CmdLen:%u >= CMD_OID_BUF_LENGTH:%d\n",
				       u4CmdLen, CMD_OID_BUF_LENGTH);
				return -EINVAL;
			}
			if (copy_from_user(&aucOidBuf[0],
					   prIwReqData->data.pointer,
					   u4CmdLen)) {
				DBGLOG(REQ, ERROR, "copy_from_user fail\n");
				return -EFAULT;
			}
			aucOidBuf[u4CmdLen] = 0;
			i4ResultLen = priv_driver_cmds(prGlueInfo,
						       prNetDev, aucOidBuf,
						       u4CmdLen);
			if (i4ResultLen > 1) {
				if (copy_to_user(prIwReqData->data.pointer,
						 &aucOidBuf[0], i4ResultLen)) {
					DBGLOG(REQ, ERROR,
					       "copy_to_user fail\n");
					return -EFAULT;
				}
				prIwReqData->data.length = i4ResultLen;
			} else {
				DBGLOG(REQ, ERROR,
				       "i4ResultLen:%d <= 1\n", i4ResultLen);
				return -EFAULT;
			}
		}
		break; /* case PRIV_CMD_GET_WIFI_TYPE: */

	/* dynamic tx power control */
	case PRIV_CMD_SET_PWR_CTRL:
		{
			char *pCommand = NULL;

			u4CmdLen = prIwReqData->data.length;
			if (u4CmdLen >= CMD_OID_BUF_LENGTH)
				return -EINVAL;
			if (copy_from_user(&aucOidBuf[0],
					   prIwReqData->data.pointer,
					   u4CmdLen)) {
				status = -EFAULT;
				break;
			}
			aucOidBuf[u4CmdLen] = 0;
			if (strnlen(aucOidBuf, u4CmdLen) <= 0) {
				status = -EFAULT;
				break;
			}
			pCommand = kalMemAlloc(u4CmdLen + 1, VIR_MEM_TYPE);
			if (pCommand == NULL) {
				DBGLOG(REQ, DEBUG, "alloc fail\n");
				return -EINVAL;
			}
			kalMemZero(pCommand, u4CmdLen + 1);
			kalMemCopy(pCommand, aucOidBuf, u4CmdLen);
			pCommand[u4CmdLen] = '\0';
			priv_driver_cmds(prGlueInfo,
					prNetDev, pCommand, u4CmdLen);
			kalMemFree(pCommand, VIR_MEM_TYPE, i4TotalLen);
		}
		break;

	default:
		return -EOPNOTSUPP;
	}

	return status;
}				/* __priv_set_struct */

int
priv_set_struct(struct net_device *prNetDev,
	     struct iw_request_info *prIwReqInfo,
	     union iwreq_data *prIwReqData, char *pcExtra)
{
	DBGLOG(REQ, LOUD, "cmd=%x, flags=%x\n",
	     prIwReqInfo->cmd, prIwReqInfo->flags);
	DBGLOG(REQ, LOUD, "mode=%x, flags=%x\n",
	     prIwReqData->mode, prIwReqData->data.flags);

	return compat_priv(prNetDev, prIwReqInfo,
	     prIwReqData, pcExtra, __priv_set_struct);
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief Private ioctl get struct handler.
 *
 * \param[in] pDev Net device requested.
 * \param[out] pIwReq Pointer to iwreq structure.
 * \param[in] cmd Private sub-command.
 *
 * \retval 0 For success.
 * \retval -EFAULT If copy from user space buffer fail.
 * \retval -EOPNOTSUPP Parameter "cmd" not recognized.
 *
 */
/*----------------------------------------------------------------------------*/
int
__priv_get_struct(struct net_device *prNetDev,
		struct iw_request_info *prIwReqInfo,
		union iwreq_data *prIwReqData, char *pcExtra)
{
	uint32_t u4SubCmd = 0;
	struct NDIS_TRANSPORT_STRUCT *prNdisReq = NULL;

	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t u4BufLen = 0;
	uint32_t u4DataLen = 0;
	/* uint32_t *pu4IntBuf = NULL; */
	int status = 0;

	kalMemZero(&aucOidBuf[0], sizeof(aucOidBuf));

	ASSERT(prNetDev);
	ASSERT(prIwReqData);
	if (!prNetDev || !prIwReqData) {
		DBGLOG(REQ, DEBUG,
		       "priv_get_struct(): invalid param(0x%p, 0x%p)\n",
		       prNetDev, prIwReqData);
		return -EINVAL;
	}

	u4SubCmd = (uint32_t) prIwReqData->data.flags;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	ASSERT(prGlueInfo);
	if (!prGlueInfo) {
		DBGLOG(REQ, DEBUG,
		       "priv_get_struct(): invalid prGlueInfo(0x%p, 0x%p)\n",
		       prNetDev,
		       *((struct GLUE_INFO **) netdev_priv(prNetDev)));
		return -EINVAL;
	}
#if 0
	DBGLOG(INIT, DEBUG,
	       "priv_get_struct(): prIwReqInfo->cmd(0x%X), u4SubCmd(%ld)\n",
	       prIwReqInfo->cmd, u4SubCmd);
#endif
	memset(aucOidBuf, 0, sizeof(aucOidBuf));

	switch (u4SubCmd) {
	case PRIV_CMD_OID:
		if (prIwReqData->data.length >
			sizeof(struct NDIS_TRANSPORT_STRUCT))
			u4DataLen = sizeof(struct NDIS_TRANSPORT_STRUCT);
		else
			u4DataLen = prIwReqData->data.length;
		if (copy_from_user(&aucOidBuf[0], prIwReqData->data.pointer,
				   u4DataLen)) {
			DBGLOG(REQ, DEBUG,
			       "priv_get_struct() copy_from_user oidBuf fail\n");
			return -EFAULT;
		}

		prNdisReq = (struct NDIS_TRANSPORT_STRUCT *) &aucOidBuf[0];
#if 0
		DBGLOG(INIT, DEBUG,
		       "\n priv_get_struct cmd 0x%02x len:%d OID:0x%08x OID Len:%d\n",
		       cmd,
		       pIwReq->u.data.length, ndisReq->ndisOidCmd,
		       ndisReq->inNdisOidlength);
#endif
		if (priv_get_ndis(prNetDev, prNdisReq, &u4BufLen) == 0) {
			prNdisReq->outNdisOidLength = u4BufLen;
			if (copy_to_user(prIwReqData->data.pointer,
			    &aucOidBuf[0], u4BufLen +
			    sizeof(struct NDIS_TRANSPORT_STRUCT) -
			    sizeof(prNdisReq->ndisOidContent))) {
				DBGLOG(REQ, DEBUG,
				       "priv_get_struct() copy_to_user oidBuf fail(1)\n"
				       );
				return -EFAULT;
			}
			return 0;
		}
		prNdisReq->outNdisOidLength = u4BufLen;
		if (copy_to_user(prIwReqData->data.pointer,
		    &aucOidBuf[0], OFFSET_OF(struct NDIS_TRANSPORT_STRUCT,
						 ndisOidContent))) {
			DBGLOG(REQ, DEBUG,
			       "priv_get_struct() copy_to_user oidBuf fail(2)\n"
			       );
		}
		return -EFAULT;

	case PRIV_CMD_SW_CTRL:
		/* pu4IntBuf = (uint32_t *) prIwReqData->data.pointer; */
		prNdisReq = (struct NDIS_TRANSPORT_STRUCT *) &aucOidBuf[0];

		if (prIwReqData->data.length > (sizeof(aucOidBuf) -
		    OFFSET_OF(struct NDIS_TRANSPORT_STRUCT, ndisOidContent))) {
			DBGLOG(REQ, DEBUG,
			       "priv_get_struct() exceeds length limit\n");
			return -EFAULT;
		}

		/* if (copy_from_user(&prNdisReq->ndisOidContent[0],
		 *     prIwReqData->data.pointer,
		 */
		/* Coverity uanble to detect real size of ndisOidContent,
		 * it's 4084 bytes instead of 16 bytes
		 */
		if (copy_from_user(&aucOidBuf[OFFSET_OF(struct
		    NDIS_TRANSPORT_STRUCT, ndisOidContent)],
				   prIwReqData->data.pointer,
				   prIwReqData->data.length)) {
			DBGLOG(REQ, DEBUG,
			       "priv_get_struct() copy_from_user oidBuf fail\n");
			return -EFAULT;
		}

		prNdisReq->ndisOidCmd = OID_CUSTOM_SW_CTRL;
		prNdisReq->inNdisOidlength = 8;
		prNdisReq->outNdisOidLength = 8;

		status = priv_get_ndis(prNetDev, prNdisReq, &u4BufLen);
		if (status == 0) {
			prNdisReq->outNdisOidLength = u4BufLen;

			if (copy_to_user(prIwReqData->data.pointer,
					 &prNdisReq->ndisOidContent[4], 4))
				DBGLOG(REQ, DEBUG,
				       "priv_get_struct() copy_to_user oidBuf fail(2)\n"
				       );
		}
		return 0;
	default:
		DBGLOG(REQ, WARN, "get struct cmd:0x%x\n", u4SubCmd);
		return -EOPNOTSUPP;
	}
}				/* __priv_get_struct */

int
priv_get_struct(struct net_device *prNetDev,
	     struct iw_request_info *prIwReqInfo,
	     union iwreq_data *prIwReqData, char *pcExtra)
{
	DBGLOG(REQ, LOUD, "cmd=%x, flags=%x\n",
	     prIwReqInfo->cmd, prIwReqInfo->flags);
	DBGLOG(REQ, LOUD, "mode=%x, flags=%x\n",
	     prIwReqData->mode, prIwReqData->data.flags);

	return compat_priv(prNetDev, prIwReqInfo,
	     prIwReqData, pcExtra, __priv_get_struct);
}

#if CFG_SUPPORT_NAN_PRIV
int __priv_nan_struct(struct net_device *prNetDev,
		  struct iw_request_info *prIwReqInfo,
		  union iwreq_data *prIwReqData, char *pcExtra)
{
	uint32_t u4SubCmd = 0;
	int status = 0;
	struct GLUE_INFO *prGlueInfo = NULL;

	if (!prNetDev) {
		DBGLOG(NAN, ERROR, "prNetDev error!\n");
		return -EFAULT;
	}
	if (!prIwReqData) {
		DBGLOG(NAN, ERROR, "prIwReqData error!\n");
		return -EFAULT;
	}

	kalMemZero(&aucOidBuf[0], sizeof(aucOidBuf));

	if (GLUE_CHK_PR2(prNetDev, prIwReqData) == FALSE)
		return -EINVAL;
	prGlueInfo = *((struct GLUE_INFO **)netdev_priv(prNetDev));

	prGlueInfo->prAdapter->fgIsNANfromHAL = FALSE;
	DBGLOG(NAN, LOUD, "NAN fgIsNANfromHAL set %u\n",
	       prGlueInfo->prAdapter->fgIsNANfromHAL);

	u4SubCmd = (uint32_t)prIwReqData->data.flags;
	DBGLOG(INIT, DEBUG,
	       "DATA len from user %d\n", prIwReqData->data.length);
	if (prIwReqData->data.length > CMD_OID_BUF_LENGTH)
		return -EFAULT;
	if (copy_from_user(&aucOidBuf[0], prIwReqData->data.pointer,
			   prIwReqData->data.length))
		status = -EFAULT; /* return -EFAULT; */

	switch (u4SubCmd) {
	case ENUM_NAN_PUBLISH: {
		uint16_t pid = 0;
#if 0
		UINT_8  *pu1DummyAttrBuf = NULL;
		UINT_32 u4DummyAttrLen = 0;
#endif
		uint8_t ucCipherType;

		struct NanPublishRequest *publishReq =
			(struct NanPublishRequest *)&aucOidBuf[0];

		if (prIwReqData->data.length <
			sizeof(struct NanPublishRequest)) {
			DBGLOG(INIT, DEBUG,
				"ENUM_NAN_PUBLISH not have enough length(%d)\n",
				prIwReqData->data.length);
			return -EFAULT;
		}

		DBGLOG(NAN, DEBUG, "[Publish Request]\n");
		DBGLOG(NAN, DEBUG, "Type: %d\n", publishReq->publish_type);
		DBGLOG(NAN, DEBUG, "TTL: %d\n", publishReq->ttl);
		DBGLOG(NAN, DEBUG, "Service Specific Info: %s\n",
		       publishReq->service_specific_info);
		DBGLOG(NAN, DEBUG, "Period: %d\n", publishReq->period);
		DBGLOG(NAN, DEBUG, "Publish Count: %d\n",
		       publishReq->publish_count);
		DBGLOG(NAN, DEBUG, "Match Indicator: %d\n",
		       publishReq->publish_match_indicator);
		DBGLOG(NAN, DEBUG, "Service Name: %s\n",
		       publishReq->service_name);
		DBGLOG(NAN, DEBUG, "Rssi threshold: %d\n",
		       publishReq->rssi_threshold_flag);
		DBGLOG(NAN, DEBUG, "Recv Indication: %d\n",
		       publishReq->recv_indication_cfg);
		DBGLOG(NAN, DEBUG, "Rx Match Filter: %s\n",
		       publishReq->rx_match_filter);
		DBGLOG(NAN, DEBUG, "Rx Match Filter len: %u\n",
		       publishReq->rx_match_filter_len);
		DBGLOG(NAN, DEBUG, "Tx Match Filter: %s\n",
		       publishReq->tx_match_filter);
		DBGLOG(NAN, DEBUG, "Tx Match Filter len: %u\n",
		       publishReq->tx_match_filter_len);
		DBGLOG(NAN, DEBUG, "Config Data Path: %d\n",
		       publishReq->sdea_params.config_nan_data_path);
		DBGLOG(NAN, DEBUG, "NDP Type: %d\n",
		       publishReq->sdea_params.ndp_type);
		DBGLOG(NAN, DEBUG, "Security Flag: %d\n",
		       publishReq->sdea_params.security_cfg);
		DBGLOG(NAN, DEBUG, "Ranging State: %d\n",
		       publishReq->sdea_params.ranging_state);
		DBGLOG(NAN, DEBUG,
		       "Cipher Type: %d\n", publishReq->cipher_type);
		DBGLOG(NAN, DEBUG, "Key: %s\n",
		       publishReq->key_info.body.passphrase_info.passphrase);

		if (publishReq->scid_len > NAN_SCID_DEFAULT_LEN)
			publishReq->scid_len = NAN_SCID_DEFAULT_LEN;

		DBGDUMP_HEX(NAN, INFO, "Publish SCID",
			    publishReq->scid, publishReq->scid_len);

		pid = (uint16_t)nanPublishRequest(prGlueInfo->prAdapter,
						 publishReq);

		DBGLOG(NAN, DEBUG, "publish PID: %d\n", pid);

		if (publishReq->sdea_params.security_cfg) {
			/* Fixme: supply a cipher suite list */
			ucCipherType = publishReq->cipher_type;
			nanCmdAddCsid(prGlueInfo->prAdapter, pid, 1,
				      &ucCipherType);

			if (publishReq->scid_len) {
				if (publishReq->scid_len > NAN_SCID_DEFAULT_LEN)
					publishReq->scid_len =
						NAN_SCID_DEFAULT_LEN;

				nanCmdManageScid(prGlueInfo->prAdapter, TRUE,
						 pid, publishReq->scid);
			}
		}

		if (copy_to_user(prIwReqData->data.pointer, &pid,
				 sizeof(signed char))) {
			DBGLOG(REQ, DEBUG, "copy_to_user oidBuf fail\n");
			status = -EFAULT;
		}
		break;
	}
	case ENUM_CANCEL_PUBLISH: {
		uint32_t rStatus;
		struct NanPublishCancelRequest *cslPublish =
			(struct NanPublishCancelRequest *)&aucOidBuf[0];

		if (prIwReqData->data.length <
			sizeof(struct NanPublishCancelRequest)) {
			DBGLOG(INIT, DEBUG,
				"ENUM_CANCEL_PUBLISH not have enough length(%d)\n",
				prIwReqData->data.length);
			return -EFAULT;
		}

		DBGLOG(NAN, DEBUG, "CANCEL Publish Enter\n");
		DBGLOG(NAN, DEBUG, "PID %d\n", cslPublish->publish_id);
		rStatus = nanCancelPublishRequest(prGlueInfo->prAdapter,
						  cslPublish);
		if (rStatus != WLAN_STATUS_SUCCESS)
			DBGLOG(NAN, DEBUG,
			       "CANCEL Publish Error %X\n", rStatus);
		break;
	}
	case ENUM_NAN_SUBSCIRBE: {
		struct NanSubscribeRequest *subReq =
			(struct NanSubscribeRequest *)&aucOidBuf[0];
		signed char subid = 25;
#if 0
		UINT_8  *pu1DummyAttrBuf = NULL;
		UINT_32 u4DummyAttrLen = 0;
#endif
		if (prIwReqData->data.length <
			sizeof(struct NanSubscribeRequest)) {
			DBGLOG(INIT, DEBUG,
				"ENUM_NAN_SUBSCIRBE not have enough length(%d)\n",
				prIwReqData->data.length);
			return -EFAULT;
		}

		DBGLOG(NAN, DEBUG, "subReq->ttl %d\n", subReq->ttl);
		DBGLOG(NAN, DEBUG, "subReq->period  %d\n", subReq->period);
		DBGLOG(NAN, DEBUG, "subReq->subscribe_type %d\n",
		       subReq->subscribe_type);
		DBGLOG(NAN, DEBUG, "subReq->serviceResponseFilter %d\n",
		       subReq->serviceResponseFilter);
		DBGLOG(NAN, DEBUG, "subReq->serviceResponseInclude %d\n",
		       subReq->serviceResponseInclude);
		DBGLOG(NAN, DEBUG, "subReq->useServiceResponseFilter %d\n",
		       subReq->useServiceResponseFilter);
		DBGLOG(NAN, DEBUG, "subReq->ssiRequiredForMatchIndication %d\n",
		       subReq->ssiRequiredForMatchIndication);
		DBGLOG(NAN, DEBUG, "subReq->subscribe_match_indicator %d\n",
		       subReq->subscribe_match_indicator);
		DBGLOG(NAN, DEBUG, "subReq->subscribe_count %d\n",
		       subReq->subscribe_count);
		DBGLOG(NAN, DEBUG, "subReq->service_name  %s\n",
		       subReq->service_name);
		DBGLOG(NAN, DEBUG, "subReq->service_specific_info %s\n",
		       subReq->service_specific_info);
		DBGLOG(NAN, DEBUG, "subReq->rssi_threshold_flag %d\n",
		       subReq->rssi_threshold_flag);
		DBGLOG(NAN, DEBUG, "subReq->recv_indication_cfg %d\n",
		       subReq->recv_indication_cfg);
		DBGLOG(NAN, DEBUG,
		       "subReq->sdea_params.config_nan_data_path %d\n",
		       subReq->sdea_params.config_nan_data_path);
		DBGLOG(NAN, DEBUG, "subReq->sdea_params.ndp_type  %d\n",
		       subReq->sdea_params.ndp_type);
		DBGLOG(NAN, DEBUG, "subReq->sdea_params.security_cfg %d\n",
		       subReq->sdea_params.security_cfg);
		DBGLOG(NAN, DEBUG, "subReq->sdea_params.ranging_state %d\n",
		       subReq->sdea_params.ranging_state);
		DBGLOG(NAN, DEBUG, "subReq->cipher_type %d\n",
		       subReq->cipher_type);
		DBGLOG(NAN, DEBUG, "subReq->key_info.key_type %d\n",
		       subReq->key_info.key_type);
		DBGLOG(NAN, DEBUG, "subReq->rx_match_filter %s\n",
		       subReq->rx_match_filter);
		DBGLOG(NAN, DEBUG, "subReq->tx_match_filter %s\n",
		       subReq->tx_match_filter);

		subid = nanSubscribeRequest(prGlueInfo->prAdapter, subReq);
#ifdef NAN_TODO /* T.B.D Unify NAN-Display */
		if (subid != 0) {
			nanDiscInstanceAdd(prGlueInfo->prAdapter,
				(uint8_t)subid,
				NAN_SUBSCRIBE,
				subReq->aucServiceHash,
				subReq->service_name,
				subReq->service_name_len);
		}
#endif
		if (copy_to_user(prIwReqData->data.pointer, &subid,
				 sizeof(subid))) {
			DBGLOG(REQ, DEBUG, "copy_to_user oidBuf fail\n");
			status = -EFAULT;
		}
		break;
	}
	case EMUM_NAN_CANCEL_SUBSCRIBE: {
		uint32_t rStatus;
		struct NanSubscribeCancelRequest *cslsubreq =
			(struct NanSubscribeCancelRequest *)&aucOidBuf[0];

		if (prIwReqData->data.length <
			sizeof(struct NanSubscribeCancelRequest)) {
			DBGLOG(INIT, DEBUG,
				"EMUM_NAN_CANCEL_SUBSCRIBE no enough length(%d)",
				prIwReqData->data.length);
			return -EFAULT;
		}

		DBGLOG(NAN, DEBUG, "Cancel Subscribe Enter\n");
		DBGLOG(NAN, DEBUG, "subid %d\n", cslsubreq->subscribe_id);

		rStatus = nanCancelSubscribeRequest(prGlueInfo->prAdapter,
						    cslsubreq);
		if (rStatus != WLAN_STATUS_SUCCESS) {
			DBGLOG(NAN, DEBUG, "CANCEL Subscribe Error %X\n",
			       rStatus);
		}
		break;
	}
	case ENUM_NAN_TRANSMIT: {
		struct NanTransmitFollowupRequest *followupreq =
			(struct NanTransmitFollowupRequest *)&aucOidBuf[0];

		DBGLOG(NAN, DEBUG, "Transmit Enter\n");
		if (prIwReqData->data.length <
			sizeof(struct NanTransmitFollowupRequest)) {
			DBGLOG(INIT, DEBUG,
				"ENUM_NAN_TRANSMIT not have enough length(%d)\n",
				prIwReqData->data.length);
			return -EFAULT;
		}

		nanTransmitRequest(prGlueInfo->prAdapter, followupreq);
		break;
	}
	case ENUM_NAN_UPDATE_PUBLISH: {
		struct NanPublishRequest *publishReq =
			(struct NanPublishRequest *)&aucOidBuf[0];

		DBGLOG(NAN, DEBUG, "Update Publish\n");
		if (prIwReqData->data.length <
			sizeof(struct NanPublishRequest)) {
			DBGLOG(INIT, DEBUG,
				"ENUM_NAN_UPDATE_PUBLISH no enough length(%d)\n",
				prIwReqData->data.length);
			return -EFAULT;
		}
		nanUpdatePublishRequest(prGlueInfo->prAdapter, publishReq);
	} break;
	case ENUM_NAN_GAS_SCHEDULE_REQ:
		DBGLOG(NAN, DEBUG, "ENUM_NAN_GAS_SCHEDULE_REQ Enter\n");
		break;
	case ENUM_NAN_DATA_REQ: {
		struct NanDataPathInitiatorRequest *prDataReq =
			(struct NanDataPathInitiatorRequest *)&aucOidBuf[0];
		struct NanDataReqReceive rDataRcv;
		struct _NAN_CMD_DATA_REQUEST rNanCmdDataRequest;
		uint32_t rStatus;

		if (prIwReqData->data.length <
			sizeof(struct NanDataPathInitiatorRequest)) {
			DBGLOG(INIT, DEBUG,
				"ENUM_NAN_DATA_REQ no enough length(%d)\n",
				prIwReqData->data.length);
			return -EFAULT;
		}

		kalMemZero(&rNanCmdDataRequest, sizeof(rNanCmdDataRequest));

		/* Retrieve to NDP */
		rNanCmdDataRequest.ucType = prDataReq->type;

		DBGLOG(NAN, DEBUG, "[Data Req] ReqID:%d\n",
		       prDataReq->requestor_instance_id);
		rNanCmdDataRequest.ucPublishID =
			prDataReq->requestor_instance_id;
		if (rNanCmdDataRequest.ucPublishID == 0)
			rNanCmdDataRequest.ucPublishID = g_u2IndPubId;

		rNanCmdDataRequest.ucSecurity =
			prDataReq->cipher_type; /*chiper type*/
		if (rNanCmdDataRequest.ucSecurity) {
			if (prDataReq->scid_len != NAN_SCID_DEFAULT_LEN) {
				DBGLOG(NAN, ERROR,
					"prDataReq->scid_len != NAN_SCID_DEFAULT_LEN!\n");
				return -EFAULT;
			}
			kalMemCopy(rNanCmdDataRequest.aucScid, prDataReq->scid,
				   NAN_SCID_DEFAULT_LEN);
			if (prDataReq->key_info.body.pmk_info.pmk_len >
				NAN_PMK_INFO_LEN)
				prDataReq->key_info.body.pmk_info.pmk_len =
				NAN_PMK_INFO_LEN;
			kalMemCopy(rNanCmdDataRequest.aucPMK,
				   prDataReq->key_info.body.pmk_info.pmk,
				   prDataReq->key_info.body.pmk_info.pmk_len);
#if (ENABLE_SEC_UT_LOG == 1)
			DBGLOG(NAN, DEBUG, "PMK from APP\n");
			dumpMemory8(prDataReq->key_info.body.pmk_info.pmk,
				    prDataReq->key_info.body.pmk_info.pmk_len);
#endif
		}

		rNanCmdDataRequest.ucRequireQOS = prDataReq->ndp_cfg.qos_cfg;
		rNanCmdDataRequest.ucMinTimeSlot = prDataReq->ucMinTimeSlot;
		rNanCmdDataRequest.u2MaxLatency = prDataReq->u2MaxLatency;

		COPY_MAC_ADDR(rNanCmdDataRequest.aucResponderDataAddress,
			      prDataReq->peer_disc_mac_addr);

		rNanCmdDataRequest.fgCarryIpv6 = prDataReq->fgCarryIpv6;
		if (rNanCmdDataRequest.fgCarryIpv6 == TRUE)
			kalMemCopy(rNanCmdDataRequest.aucIPv6Addr,
				   prDataReq->aucIPv6Addr, IPV6MACLEN);

		if (prDataReq->app_info.ndp_app_info_len >
			NAN_DP_MAX_APP_INFO_LEN) {
			prDataReq->app_info.ndp_app_info_len =
				NAN_DP_MAX_APP_INFO_LEN;
		}
		rNanCmdDataRequest.u2SpecificInfoLength =
			prDataReq->app_info.ndp_app_info_len;
		if (rNanCmdDataRequest.u2SpecificInfoLength >
			NAN_DP_MAX_APP_INFO_LEN)
			rNanCmdDataRequest.u2SpecificInfoLength =
			NAN_DP_MAX_APP_INFO_LEN;
		kalMemCopy(rNanCmdDataRequest.aucSpecificInfo,
			   prDataReq->app_info.ndp_app_info,
			   prDataReq->app_info.ndp_app_info_len);

		rStatus = nanCmdDataRequest(
			prGlueInfo->prAdapter, &rNanCmdDataRequest,
			&rDataRcv.ndpid, rDataRcv.initiator_data_addr);

		/* Return to APP */
		if (rStatus == WLAN_STATUS_SUCCESS) {
			if (copy_to_user(prIwReqData->data.pointer, &rDataRcv,
					 sizeof(struct NanDataReqReceive))) {
				DBGLOG(NAN, WARN, "copy_to_user oidBuf fail\n");
				status = -EFAULT;
			}
		}
		break;
	}
	case ENUM_NAN_DATA_RESP: {
		struct NanDataPathIndicationResponse *prDataRes =
			(struct NanDataPathIndicationResponse *)&aucOidBuf[0];
		struct _NAN_CMD_DATA_RESPONSE rNanCmdDataResponse;
		int32_t rStatus;

		if (prIwReqData->data.length <
			sizeof(struct NanDataPathIndicationResponse)) {
			DBGLOG(INIT, DEBUG,
				"ENUM_NAN_DATA_RESP no enough length(%d)\n",
				prIwReqData->data.length);
			return -EFAULT;
		}

		rNanCmdDataResponse.ucType = prDataRes->type;
		rNanCmdDataResponse.ucDecisionStatus = NAN_DP_REQUEST_ACCEPT;
		rNanCmdDataResponse.ucNDPId = prDataRes->ndp_instance_id;
		rNanCmdDataResponse.ucRequireQOS = prDataRes->ndp_cfg.qos_cfg;
		rNanCmdDataResponse.ucSecurity = prDataRes->cipher_type;

		if (prDataRes->app_info.ndp_app_info_len >
			NAN_DP_MAX_APP_INFO_LEN) {
			prDataRes->app_info.ndp_app_info_len =
				NAN_DP_MAX_APP_INFO_LEN;
		}

		rNanCmdDataResponse.u2SpecificInfoLength =
			prDataRes->app_info.ndp_app_info_len;
		rNanCmdDataResponse.fgCarryIpv6 = prDataRes->fgCarryIpv6;
		rNanCmdDataResponse.u2PortNum = prDataRes->u2PortNum;
		rNanCmdDataResponse.ucServiceProtocolType =
			prDataRes->ucServiceProtocolType;
		rNanCmdDataResponse.ucMinTimeSlot = prDataRes->ucMinTimeSlot;
		rNanCmdDataResponse.u2MaxLatency = prDataRes->u2MaxLatency;
		rNanCmdDataResponse.u2NdpTransactionId = 0;

		COPY_MAC_ADDR(rNanCmdDataResponse.aucInitiatorDataAddress,
			      prDataRes->initiator_mac_addr);
		if (prDataRes->key_info.body.pmk_info.pmk_len >
			NAN_PMK_INFO_LEN)
			prDataRes->key_info.body.pmk_info.pmk_len =
			NAN_PMK_INFO_LEN;
		kalMemCopy(rNanCmdDataResponse.aucPMK,
			   prDataRes->key_info.body.pmk_info.pmk,
			   prDataRes->key_info.body.pmk_info.pmk_len);

		if (rNanCmdDataResponse.u2SpecificInfoLength >
			NAN_DP_MAX_APP_INFO_LEN)
			rNanCmdDataResponse.u2SpecificInfoLength =
			NAN_DP_MAX_APP_INFO_LEN;
		kalMemCopy(rNanCmdDataResponse.aucSpecificInfo,
			   prDataRes->app_info.ndp_app_info,
			   prDataRes->app_info.ndp_app_info_len);
		if (rNanCmdDataResponse.fgCarryIpv6 == TRUE)
			kalMemCopy(rNanCmdDataResponse.aucIPv6Addr,
				   prDataRes->aucIPv6Addr, IPV6MACLEN);
#if (ENABLE_SEC_UT_LOG == 1)
		DBGLOG(NAN, DEBUG, "PMK from APP\n");
		dumpMemory8(prDataRes->key_info.body.pmk_info.pmk,
			    prDataRes->key_info.body.pmk_info.pmk_len);
#endif

		rStatus = nanCmdDataResponse(prGlueInfo->prAdapter,
					     &rNanCmdDataResponse);
		break;
	}
	case ENUM_NAN_DATA_END: {
		struct NanDataPathEndRequest *prDataEnd =
			(struct NanDataPathEndRequest *)&aucOidBuf[0];
		struct _NAN_CMD_DATA_END rNanCmdDataEnd;
		uint32_t rStatus;

		if (prIwReqData->data.length <
			sizeof(struct NanDataPathEndRequest)) {
			DBGLOG(INIT, DEBUG,
				"ENUM_NAN_DATA_END not enough length(%d)",
				prIwReqData->data.length);
			return -EFAULT;
		}

		rNanCmdDataEnd.ucType = prDataEnd->type;
		rNanCmdDataEnd.ucNDPId = prDataEnd->ndp_instance_id;
		COPY_MAC_ADDR(rNanCmdDataEnd.aucInitiatorDataAddress,
			      prDataEnd->initiator_mac_addr);

		rStatus = nanCmdDataEnd(prGlueInfo->prAdapter, &rNanCmdDataEnd);

		break;
	}
	case ENUM_NAN_DATA_UPDTAE: {
		/* Android struct is not defined */
		struct NanDataPathInitiatorRequest *prDataUpd =
			(struct NanDataPathInitiatorRequest *)&aucOidBuf[0];
		struct _NAN_PARAMETER_NDL_SCH rNanUpdateSchParam;
		uint32_t rStatus;

		if (prIwReqData->data.length <
			sizeof(struct NanDataPathInitiatorRequest)) {
			DBGLOG(INIT, DEBUG,
				"ENUM_NAN_DATA_UPDTAE no enough length(%d)\n",
				prIwReqData->data.length);
			return -EFAULT;
		}

		rNanUpdateSchParam.ucType = prDataUpd->type;
		rNanUpdateSchParam.ucRequireQOS = prDataUpd->ndp_cfg.qos_cfg;
		rNanUpdateSchParam.ucNDPId = prDataUpd->requestor_instance_id;
		rNanUpdateSchParam.ucMinTimeSlot = prDataUpd->ucMinTimeSlot;
		rNanUpdateSchParam.u2MaxLatency = prDataUpd->u2MaxLatency;
		COPY_MAC_ADDR(rNanUpdateSchParam.aucPeerDataAddress,
			      prDataUpd->peer_disc_mac_addr);
		rStatus = nanCmdDataUpdate(prGlueInfo->prAdapter,
					   &rNanUpdateSchParam);

		break;
	}
	case ENUM_NAN_RG_REQ: {
		struct NanRangeRequest *rgreq =
			(struct NanRangeRequest *)&aucOidBuf[0];
		uint16_t rgId = 0;
		uint32_t rStatus;

		if (prIwReqData->data.length <
			sizeof(struct NanRangeRequest)) {
			DBGLOG(INIT, DEBUG,
				"ENUM_NAN_RG_REQ not enough length(%d)",
				prIwReqData->data.length);
			return -EFAULT;
		}

		DBGLOG(NAN, DEBUG, MACSTR
		       " reso %d intev %d indicat %d ING CM %d ENG CM %d\n",
		       MAC2STR(rgreq->peer_addr),
		       rgreq->ranging_cfg.ranging_resolution,
		       rgreq->ranging_cfg.ranging_interval_msec,
		       rgreq->ranging_cfg.config_ranging_indications,
		       rgreq->ranging_cfg.distance_ingress_cm,
		       rgreq->ranging_cfg.distance_egress_cm);

		rStatus =
			nanRangingRequest(prGlueInfo->prAdapter, &rgId, rgreq);

		if (rStatus == WLAN_STATUS_SUCCESS) {
			if (copy_to_user(prIwReqData->data.pointer, &rgId,
					 sizeof(uint16_t))) {
				DBGLOG(NAN, WARN, "copy_to_user oidBuf fail\n");
				status = -EFAULT;
			}
		}
		break;
	}
	case ENUM_NAN_RG_CANCEL: {
		struct NanRangeCancelRequest *rgend =
			(struct NanRangeCancelRequest *)&aucOidBuf[0];
		uint32_t rStatus;

		if (prIwReqData->data.length <
			sizeof(struct NanRangeCancelRequest)) {
			DBGLOG(INIT, DEBUG,
				"ENUM_NAN_RG_CANCEL not enough length(%d)",
				prIwReqData->data.length);
			return -EFAULT;
		}

		rStatus = nanRangingCancel(prGlueInfo->prAdapter, rgend);

		DBGLOG(NAN, DEBUG, "ret %d " MACSTR "\n", rStatus,
		       MAC2STR(rgend->peer_addr));
		break;
	}
	case ENUM_NAN_RG_RESP: {
		struct NanRangeResponse *rgrsp =
			(struct NanRangeResponse *)&aucOidBuf[0];
		uint32_t rStatus;

		if (prIwReqData->data.length <
			sizeof(struct NanRangeResponse)) {
			DBGLOG(INIT, DEBUG,
				"ENUM_NAN_RG_RESP not enough length(%d)",
				prIwReqData->data.length);
			return -EFAULT;
		}

		DBGLOG(NAN, DEBUG, "rgId %d alt %d rpt %d rsp %d\n",
		       rgrsp->range_id,
		       rgrsp->response_ctl.ranging_auto_response,
		       rgrsp->response_ctl.range_report,
		       rgrsp->response_ctl.ranging_response_code);

		DBGLOG(NAN, DEBUG,
		       "reso %d intev %d indicat %d ING CM %d ENG CM %d\n",
		       rgrsp->ranging_cfg.ranging_resolution,
		       rgrsp->ranging_cfg.ranging_interval_msec,
		       rgrsp->ranging_cfg.config_ranging_indications,
		       rgrsp->ranging_cfg.distance_ingress_cm,
		       rgrsp->ranging_cfg.distance_egress_cm);

		rStatus = nanRangingResponse(prGlueInfo->prAdapter, rgrsp);

		break;
	}
	case ENUM_NAN_ENABLE_REQ: {
		struct NanEnableRequest *prEnableReq =
			(struct NanEnableRequest *)&aucOidBuf[0];
		enum NanStatusType nanRetStatus;

		if (prIwReqData->data.length <
			sizeof(struct NanEnableRequest)) {
			DBGLOG(INIT, DEBUG,
				"ENUM_NAN_ENABLE_REQ not enough length(%d)",
				prIwReqData->data.length);
			return -EFAULT;
		}

		nanRetStatus =
			nanDevEnableRequest(prGlueInfo->prAdapter, prEnableReq);
		if (copy_to_user(prIwReqData->data.pointer, &nanRetStatus,
				 sizeof(enum NanStatusType))) {
			DBGLOG(REQ, DEBUG, "copy_to_user oidBuf fail\n");
			status = -EFAULT;
		}
		break;
	}
	case ENUM_NAN_DISABLE_REQ: {
		enum NanStatusType nanRetStatus;

		nanRetStatus = nanDevDisableRequest(prGlueInfo->prAdapter);
		if (copy_to_user(prIwReqData->data.pointer, &nanRetStatus,
				 sizeof(enum NanStatusType))) {
			DBGLOG(REQ, DEBUG, "copy_to_user oidBuf fail\n");
			status = -EFAULT;
		}
		break;
	}
	case ENUM_NAN_CONFIG_MP: {
		uint8_t *prMasterPref = (uint8_t *)&aucOidBuf[0];

		nanDevSetMasterPreference(prGlueInfo->prAdapter, *prMasterPref);
		break;
	}
	case ENUM_NAN_CONFIG_HC: {
		break;
	}
	case ENUM_NAN_CONFIG_RANFAC: {
		break;
	}
	default:
		return -EOPNOTSUPP;
	}

	return status;
}

int
priv_nan_struct(struct net_device *prNetDev,
		struct iw_request_info *prIwReqInfo,
		union iwreq_data *prIwReqData, char *pcExtra)
{
	DBGLOG(REQ, DEBUG, "cmd=%x, flags=%x\n", prIwReqInfo->cmd,
	       prIwReqInfo->flags);
	DBGLOG(REQ, DEBUG, "mode=%x, flags=%x\n", prIwReqData->mode,
	       prIwReqData->data.flags);

	return compat_priv(prNetDev, prIwReqInfo, prIwReqData, pcExtra,
			   __priv_nan_struct);
}

#endif

/*----------------------------------------------------------------------------*/
/*!
 * \brief The routine handles a set operation for a single OID.
 *
 * \param[in] pDev Net device requested.
 * \param[in] ndisReq Ndis request OID information copy from user.
 * \param[out] outputLen_p If the call is successful, returns the number of
 *                         bytes written into the query buffer. If the
 *                         call failed due to invalid length of the query
 *                         buffer, returns the amount of storage needed..
 *
 * \retval 0 On success.
 * \retval -EOPNOTSUPP If cmd is not supported.
 *
 */
/*----------------------------------------------------------------------------*/
static int
priv_set_ndis(struct net_device *prNetDev,
	      struct NDIS_TRANSPORT_STRUCT *prNdisReq,
	      uint32_t *pu4OutputLen)
{
	struct WLAN_REQ_ENTRY *prWlanReqEntry = NULL;
	uint32_t status = WLAN_STATUS_SUCCESS;
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t u4SetInfoLen = 0;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	ASSERT(prNetDev);
	ASSERT(prNdisReq);
	ASSERT(pu4OutputLen);

	if (!prNetDev || !prNdisReq || !pu4OutputLen) {
		DBGLOG(REQ, DEBUG,
		       "priv_set_ndis(): invalid param(0x%p, 0x%p, 0x%p)\n",
		       prNetDev, prNdisReq, pu4OutputLen);
		return -EINVAL;
	}

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	ASSERT(prGlueInfo);
	if (!prGlueInfo) {
		DBGLOG(REQ, DEBUG,
		       "priv_set_ndis(): invalid prGlueInfo(0x%p, 0x%p)\n",
		       prNetDev,
		       *((struct GLUE_INFO **) netdev_priv(prNetDev)));
		return -EINVAL;
	}
#if 0
	DBGLOG(INIT, DEBUG,
	       "priv_set_ndis(): prNdisReq->ndisOidCmd(0x%lX)\n",
	       prNdisReq->ndisOidCmd);
#endif

	if (reqSearchSupportedOidEntry(prNdisReq->ndisOidCmd,
				       &prWlanReqEntry) == FALSE) {
		/* WARNLOG(
		 *         ("Set OID: 0x%08lx (unknown)\n",
		 *         prNdisReq->ndisOidCmd));
		 */
		return -EOPNOTSUPP;
	}

	if (prWlanReqEntry->pfOidSetHandler == NULL) {
		/* WARNLOG(
		 *         ("Set %s: Null set handler\n",
		 *         prWlanReqEntry->pucOidName));
		 */
		return -EOPNOTSUPP;
	}
#if 0
	DBGLOG(INIT, DEBUG, "%s(): %s\n", __func__,
	       prWlanReqEntry->pucOidName);
#endif

	if (prWlanReqEntry->fgSetBufLenChecking) {
		if (prNdisReq->inNdisOidlength !=
		    prWlanReqEntry->u4InfoBufLen) {
			DBGLOG(REQ, WARN,
			       "Set %s: Invalid length (current=%d, needed=%d)\n",
			       prWlanReqEntry->pucOidName,
			       prNdisReq->inNdisOidlength,
			       prWlanReqEntry->u4InfoBufLen);

			*pu4OutputLen = prWlanReqEntry->u4InfoBufLen;
			return -EINVAL;
		}
	}

	if (prWlanReqEntry->eOidMethod == ENUM_OID_GLUE_ONLY) {
		/* GLUE sw info only */
		status = prWlanReqEntry->pfOidSetHandler(prGlueInfo->prAdapter,
				prNdisReq->ndisOidContent,
				prNdisReq->inNdisOidlength, &u4SetInfoLen);
	} else if (prWlanReqEntry->eOidMethod ==
		   ENUM_OID_GLUE_EXTENSION) {
		/* multiple sw operations */
		status = prWlanReqEntry->pfOidSetHandler(prGlueInfo->prAdapter,
				prNdisReq->ndisOidContent,
				prNdisReq->inNdisOidlength, &u4SetInfoLen);
	} else if (prWlanReqEntry->eOidMethod ==
		   ENUM_OID_DRIVER_CORE) {
		/* driver core */

		status = __kalIoctlByBssIdx(prGlueInfo,
			(PFN_OID_HANDLER_FUNC) prWlanReqEntry->pfOidSetHandler,
			prWlanReqEntry->pOidSetHandlerStr,
			prNdisReq->ndisOidContent,
			prNdisReq->inNdisOidlength, &u4SetInfoLen, ucBssIndex);
	} else {
		DBGLOG(REQ, DEBUG,
		       "priv_set_ndis(): unsupported OID method:0x%x\n",
		       prWlanReqEntry->eOidMethod);
		return -EOPNOTSUPP;
	}

	*pu4OutputLen = u4SetInfoLen;

	switch (status) {
	case WLAN_STATUS_SUCCESS:
		break;

	case WLAN_STATUS_INVALID_LENGTH:
		/* WARNLOG(
		 * ("Set %s: Invalid length (current=%ld, needed=%ld)\n",
		 * prWlanReqEntry->pucOidName,
		 * prNdisReq->inNdisOidlength,
		 * u4SetInfoLen));
		 */
		break;
	}

	if (status != WLAN_STATUS_SUCCESS)
		return -EFAULT;

	return 0;
}				/* priv_set_ndis */

/*----------------------------------------------------------------------------*/
/*!
 * \brief The routine handles a query operation for a single OID. Basically we
 *   return information about the current state of the OID in question.
 *
 * \param[in] pDev Net device requested.
 * \param[in] ndisReq Ndis request OID information copy from user.
 * \param[out] outputLen_p If the call is successful, returns the number of
 *                        bytes written into the query buffer. If the
 *                        call failed due to invalid length of the query
 *                        buffer, returns the amount of storage needed..
 *
 * \retval 0 On success.
 * \retval -EOPNOTSUPP If cmd is not supported.
 * \retval -EINVAL invalid input parameters
 *
 */
/*----------------------------------------------------------------------------*/
static int
priv_get_ndis(struct net_device *prNetDev,
	      struct NDIS_TRANSPORT_STRUCT *prNdisReq,
	      uint32_t *pu4OutputLen)
{
	struct WLAN_REQ_ENTRY *prWlanReqEntry = NULL;
	uint32_t u4BufLen = 0;
	uint32_t status = WLAN_STATUS_SUCCESS;
	struct GLUE_INFO *prGlueInfo = NULL;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	ASSERT(prNetDev);
	ASSERT(prNdisReq);
	ASSERT(pu4OutputLen);

	if (!prNetDev || !prNdisReq || !pu4OutputLen) {
		DBGLOG(REQ, DEBUG,
		       "priv_get_ndis(): invalid param(0x%p, 0x%p, 0x%p)\n",
		       prNetDev, prNdisReq, pu4OutputLen);
		return -EINVAL;
	}

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	ASSERT(prGlueInfo);
	if (!prGlueInfo) {
		DBGLOG(REQ, DEBUG,
		       "priv_get_ndis(): invalid prGlueInfo(0x%p, 0x%p)\n",
		       prNetDev,
		       *((struct GLUE_INFO **) netdev_priv(prNetDev)));
		return -EINVAL;
	}
#if 0
	DBGLOG(INIT, DEBUG,
	       "priv_get_ndis(): prNdisReq->ndisOidCmd(0x%lX)\n",
	       prNdisReq->ndisOidCmd);
#endif

	if (reqSearchSupportedOidEntry(prNdisReq->ndisOidCmd,
				       &prWlanReqEntry) == FALSE) {
		/* WARNLOG(
		 *         ("Query OID: 0x%08lx (unknown)\n",
		 *         prNdisReq->ndisOidCmd));
		 */
		return -EOPNOTSUPP;
	}

	if (prWlanReqEntry->pfOidQueryHandler == NULL) {
		/* WARNLOG(
		 *         ("Query %s: Null query handler\n",
		 *         prWlanReqEntry->pucOidName));
		 */
		return -EOPNOTSUPP;
	}
#if 0
	DBGLOG(INIT, DEBUG, "%s(): %s\n", __func__,
	       prWlanReqEntry->pucOidName);
#endif

	if (prWlanReqEntry->fgQryBufLenChecking) {
		if (prNdisReq->inNdisOidlength <
		    prWlanReqEntry->u4InfoBufLen) {
			/* Not enough room in InformationBuffer. Punt */
			/* WARNLOG(
			 * ("Query %s: Buffer too short (current=%ld,
			 * needed=%ld)\n",
			 * prWlanReqEntry->pucOidName,
			 * prNdisReq->inNdisOidlength,
			 * prWlanReqEntry->u4InfoBufLen));
			 */

			*pu4OutputLen = prWlanReqEntry->u4InfoBufLen;

			status = WLAN_STATUS_INVALID_LENGTH;
			return -EINVAL;
		}
	}

	if (prWlanReqEntry->eOidMethod == ENUM_OID_GLUE_ONLY) {
		/* GLUE sw info only */
		status = prWlanReqEntry->pfOidQueryHandler(
				prGlueInfo->prAdapter,
				prNdisReq->ndisOidContent,
				prNdisReq->inNdisOidlength, &u4BufLen);
	} else if (prWlanReqEntry->eOidMethod ==
		   ENUM_OID_GLUE_EXTENSION) {
		/* multiple sw operations */
		status = prWlanReqEntry->pfOidQueryHandler(
				prGlueInfo->prAdapter,
				prNdisReq->ndisOidContent,
				prNdisReq->inNdisOidlength, &u4BufLen);
	} else if (prWlanReqEntry->eOidMethod ==
		   ENUM_OID_DRIVER_CORE) {
		/* driver core */

		status = __kalIoctlByBssIdx(prGlueInfo,
		    (PFN_OID_HANDLER_FUNC)prWlanReqEntry->pfOidQueryHandler,
		    prWlanReqEntry->pOidQueryHandlerStr,
		    prNdisReq->ndisOidContent, prNdisReq->inNdisOidlength,
		    &u4BufLen, ucBssIndex);
	} else {
		DBGLOG(REQ, DEBUG,
		       "priv_set_ndis(): unsupported OID method:0x%x\n",
		       prWlanReqEntry->eOidMethod);
		return -EOPNOTSUPP;
	}

	*pu4OutputLen = u4BufLen;

	switch (status) {
	case WLAN_STATUS_SUCCESS:
		break;

	case WLAN_STATUS_INVALID_LENGTH:
		/* WARNLOG(
		 * ("Set %s: Invalid length (current=%ld, needed=%ld)\n",
		 *  prWlanReqEntry->pucOidName,
		 *  prNdisReq->inNdisOidlength,
		 *  u4BufLen));
		 */
		break;
	}

	if (status != WLAN_STATUS_SUCCESS)
		return -EOPNOTSUPP;

	return 0;
}				/* priv_get_ndis */

#if CFG_SUPPORT_QA_TOOL
/*----------------------------------------------------------------------------*/
/*!
 * \brief The routine handles ATE set operation.
 *
 * \param[in] pDev Net device requested.
 * \param[in] prIwReqInfo Pointer to iwreq structure.
 * \param[in] prIwReqData The ioctl data structure, use the field of
 *            sub-command.
 * \param[in] pcExtra The buffer with input value
 *
 *
 * \retval 0 On success.
 * \retval -EOPNOTSUPP If cmd is not supported.
 * \retval -EFAULT If copy from user space buffer fail.
 *
 */
/*----------------------------------------------------------------------------*/
int
__priv_ate_set(struct net_device *prNetDev,
	     struct iw_request_info *prIwReqInfo,
	     union iwreq_data *prIwReqData,
	     char *pcExtra)
{
	int32_t i4Status;
	/* uint8_t *InBuf;
	 * uint8_t *addr_str, *value_str;
	 * uint32_t InBufLen;
	 */
	uint32_t u4SubCmd;
	/* u_int8_t isWrite = 0;
	 * uint32_t u4BufLen = 0;
	 * struct NDIS_TRANSPORT_STRUCT *prNdisReq;
	 * uint32_t pu4IntBuf[2];
	 */
	uint32_t u4CopySize = sizeof(aucOidBuf);

	/* sanity check */
	ASSERT(prNetDev);
	ASSERT(prIwReqInfo);
	ASSERT(prIwReqData);
	ASSERT(pcExtra);

	if (GLUE_CHK_PR3(prNetDev, prIwReqData, pcExtra) == FALSE)
		return -EINVAL;

	u4SubCmd = (uint32_t) prIwReqData->data.flags;
	DBGLOG(REQ, DEBUG, "MT6632: u4SubCmd=%d mode=%d\n",
	       u4SubCmd, (uint32_t) prIwReqData->mode);

	switch (u4SubCmd) {
	case PRIV_QACMD_SET:
		u4CopySize = (prIwReqData->data.length < u4CopySize)
			     ? prIwReqData->data.length : (u4CopySize - 1);
		if (copy_from_user(&aucOidBuf[0], prIwReqData->data.pointer,
				   u4CopySize))
			return -EFAULT;
		aucOidBuf[u4CopySize] = '\0';
		DBGLOG(REQ, DEBUG,
		       "PRIV_QACMD_SET: priv_set_string=(%s)(%u,%d)\n",
		       aucOidBuf, u4CopySize,
		       (int32_t)prIwReqData->data.length);
		i4Status = AteCmdSetHandle(prNetDev, &aucOidBuf[0],
					   u4CopySize);
		break;
	default:
		return -EOPNOTSUPP;
	}
	return 0;
}

int
priv_ate_set(struct net_device *prNetDev,
	     struct iw_request_info *prIwReqInfo,
	     union iwreq_data *prIwReqData, char *pcExtra)
{
#if BUILD_QA_DBG
	DBGLOG(REQ, LOUD, "cmd=%x, flags=%x\n",
	     prIwReqInfo->cmd, prIwReqInfo->flags);
	DBGLOG(REQ, LOUD, "mode=%x, flags=%x\n",
	     prIwReqData->mode, prIwReqData->data.flags);

	return compat_priv(prNetDev, prIwReqInfo,
	     prIwReqData, pcExtra, __priv_ate_set);
#else
	DBGLOG(REQ, WARN, "not support in user load");
	return 0;
#endif
}
#endif

/*----------------------------------------------------------------------------*/
/*!
 * \brief This routine is called to search desired OID.
 *
 * \param rOid[in]               Desired NDIS_OID
 * \param ppWlanReqEntry[out]    Found registered OID entry
 *
 * \retval TRUE: Matched OID is found
 * \retval FALSE: No matched OID is found
 */
/*----------------------------------------------------------------------------*/
static u_int8_t reqSearchSupportedOidEntry(uint32_t rOid,
		struct WLAN_REQ_ENTRY **ppWlanReqEntry)
{
	uint32_t i, j, k;

	i = 0;
	j = NUM_SUPPORTED_OIDS - 1;

	while (i <= j) {
		k = i + (j - i) / 2;

		if (rOid == arWlanOidReqTable[k].rOid) {
			*ppWlanReqEntry = &arWlanOidReqTable[k];
			return TRUE;
		} else if (rOid < arWlanOidReqTable[k].rOid) {
			j = SUB_SAFE(k, 1);
		} else {
			i = k + 1;
		}

		if (k == 0)
			break;
	}

	return FALSE;
}				/* reqSearchSupportedOidEntry */
/* fos_change begin */
int
priv_get_string(struct net_device *prNetDev,
		struct iw_request_info *prIwReqInfo,
		union iwreq_data *prIwReqData, char *pcExtra)
{
#if BUILD_QA_DBG
	uint32_t u4SubCmd = 0;
	uint32_t u4TotalLen = 2000;
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t u4BufLen = 0;
	int32_t i, pos = 0;
	char *buf = pcExtra;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	if (!prNetDev || !prIwReqData) {
		DBGLOG(REQ, DEBUG,
			"priv_get_string(): invalid param(0x%p, 0x%p)\n",
			prNetDev, prIwReqData);
		return -EINVAL;
	}


	u4SubCmd = (uint32_t) prIwReqData->data.flags;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo) {
		DBGLOG(REQ, DEBUG,
			"priv_get_string(): invalid prGlueInfo(0x%p, 0x%p)\n",
			prNetDev,
			*((struct GLUE_INFO **) netdev_priv(prNetDev)));
		return -EINVAL;
	}

	if (pcExtra)
		pcExtra[u4TotalLen-1] = '\0';

	pos += kalScnprintf(buf + pos, u4TotalLen - pos, "\n");

	switch (u4SubCmd) {
	case PRIV_CMD_CONNSTATUS:
	{
		uint8_t arBssid[PARAM_MAC_ADDR_LEN];
		struct PARAM_SSID rSsid = {0};

		kalMemZero(arBssid, PARAM_MAC_ADDR_LEN);
		rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidQueryBssid,
			&arBssid[0], sizeof(arBssid), &u4BufLen, ucBssIndex);
		if (rStatus == WLAN_STATUS_SUCCESS) {
			kalIoctlByBssIdx(prGlueInfo, wlanoidQuerySsid,
				 &rSsid, sizeof(rSsid), &u4BufLen, ucBssIndex);

			pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"connStatus: Connected (AP: %s ",
				rSsid.aucSsid);

			for (i = 0; i < PARAM_MAC_ADDR_LEN; i++) {
				pos += kalScnprintf(buf + pos,
					u4TotalLen - pos, "%02x", arBssid[i]);
				if (i != PARAM_MAC_ADDR_LEN - 1)
					pos += kalScnprintf(buf + pos,
						u4TotalLen - pos, ":");
			}
			pos += kalScnprintf(buf + pos, u4TotalLen - pos, ")");
		} else {
			pos += kalScnprintf(buf + pos,
				u4TotalLen - pos,
				"connStatus: Not connected");
		}
	}
	break;
#if CFG_SUPPORT_STAT_STATISTICS
	case PRIV_CMD_STAT:
	{
		static uint8_t aucBuffer[512];
		struct CMD_SW_DBG_CTRL *pSwDbgCtrl = NULL;
		int32_t i4Rssi = -127;
		uint32_t u4Rate = 0;
		int8_t ucAvgNoise = 0;
		uint8_t arBssid[PARAM_MAC_ADDR_LEN];
		struct BSS_INFO *prBssInfo = NULL;
		struct STA_RECORD *prStaRec = NULL;
		struct RX_CTRL *prRxCtrl = NULL;
		struct PARAM_GET_STA_STATISTICS rQueryStaStatistics;
		struct ADAPTER *prAdapter = prGlueInfo->prAdapter;
#ifdef CFG_SUPPORT_UNIFIED_COMMAND
		struct MIB_STATS *prMibStats = prAdapter->rMibStats;
#endif
		struct PARAM_HW_MIB_INFO *prHwMibInfo;
		struct PARAM_LINK_SPEED_EX rLinkSpeed;

		pSwDbgCtrl = (struct CMD_SW_DBG_CTRL *)aucBuffer;
		prRxCtrl = &prAdapter->rRxCtrl;

		prHwMibInfo = (struct PARAM_HW_MIB_INFO *)kalMemAlloc(
			sizeof(struct PARAM_HW_MIB_INFO), VIR_MEM_TYPE);
		if (!prHwMibInfo)
			return -1;
		kalMemZero(prHwMibInfo, sizeof(struct PARAM_HW_MIB_INFO));
#ifdef CFG_SUPPORT_UNIFIED_COMMAND
		prHwMibInfo->u2Index = 0;
		prHwMibInfo->u2TagCount = (
			(UNI_CMD_MIB_CNT_RX_FIFO_OVERFLOW -
				UNI_CMD_MIB_CNT_RX_FCS_ERR + 1) +
			(UNI_CMD_MIB_CNT_S_CCA_TIME -
				UNI_CMD_MIB_CNT_P_CCA_TIME + 1) +
			1 /* UNI_CMD_MIB_CNT_BSS1_FRAME_RETRY */
		);

		/* 0~1, 17~18 */
		SET_BITMAP_RANGE(prHwMibInfo->au4TagBitmap,
			UNI_CMD_MIB_CNT_RX_FCS_ERR,
			UNI_CMD_MIB_CNT_RX_FIFO_OVERFLOW);
		SET_BITMAP_RANGE(prHwMibInfo->au4TagBitmap,
			UNI_CMD_MIB_CNT_P_CCA_TIME, UNI_CMD_MIB_CNT_S_CCA_TIME);
		/* 74 */
		SET_BITMAP(prHwMibInfo->au4TagBitmap,
			UNI_CMD_MIB_CNT_BSS1_FRAME_RETRY);
#else
		prHwMibInfo->u4Index = 0;
#endif

		kalMemZero(arBssid, MAC_ADDR_LEN);
		kalMemZero(&rQueryStaStatistics, sizeof(rQueryStaStatistics));

		if (kalIoctlByBssIdx(prGlueInfo, wlanoidQueryBssid,
			 &arBssid[0], sizeof(arBssid),
			 &u4BufLen, ucBssIndex) == WLAN_STATUS_SUCCESS) {

			COPY_MAC_ADDR(rQueryStaStatistics.aucMacAddr, arBssid);
			rQueryStaStatistics.ucReadClear = TRUE;

			rStatus = kalIoctlByBssIdx(prGlueInfo,
				wlanoidQueryStaStatistics,
				&rQueryStaStatistics,
				sizeof(rQueryStaStatistics), &u4BufLen,
				ucBssIndex);
		}

		if (kalIoctlByBssIdx(prGlueInfo, wlanoidQueryMibInfo,
			prHwMibInfo, sizeof(struct PARAM_HW_MIB_INFO),
			&u4BufLen, ucBssIndex) == WLAN_STATUS_SUCCESS) {
			if (prHwMibInfo != NULL && prRxCtrl != NULL) {
				if (pSwDbgCtrl->u4Data == SWCR_DBG_TYPE_ALL) {
					pos += kalScnprintf(buf + pos,
					u4TotalLen - pos,
					"Tx success = %d\n",
					rQueryStaStatistics
					.u4TransmitCount);

					pos += kalScnprintf(buf + pos,
					u4TotalLen - pos,
					"Tx retry count = %d\n",
#ifdef CFG_SUPPORT_UNIFIED_COMMAND
					prMibStats->au4FrameRetryCnt[BSSID_1]
#else
					prHwMibInfo->rHwMibCnt
					.au4FrameRetryCnt[BSSID_1]
#endif
					);

					pos += kalScnprintf(buf + pos,
					u4TotalLen - pos,
					"Tx fail to Rcv ACK after retry = %d\n",
					rQueryStaStatistics
					.u4TxFailCount +
					rQueryStaStatistics
					.u4TxLifeTimeoutCount);

					pos += kalScnprintf(buf + pos,
					u4TotalLen - pos,
					"Rx success = %d\n",
					RX_GET_CNT(prRxCtrl,
					RX_MPDU_TOTAL_COUNT));

					pos += kalScnprintf(buf + pos,
					u4TotalLen - pos,
					"Rx with CRC = %d\n",
#ifdef CFG_SUPPORT_UNIFIED_COMMAND
					prMibStats->u4RxFcsErrCnt
#else
					prHwMibInfo->rHwMibCnt
					.u4RxFcsErrCnt
#endif
					);

					pos += kalScnprintf(buf + pos,
					u4TotalLen - pos,
					"Rx drop due to out of resource = %d\n",
#ifdef CFG_SUPPORT_UNIFIED_COMMAND
					prMibStats->u4RxFifoFullCnt
#else
					prHwMibInfo->rHwMibCnt
					.u4RxFifoFullCnt
#endif
					);

					pos += kalScnprintf(buf + pos,
					u4TotalLen - pos,
					"Rx duplicate frame = %d\n",
					RX_GET_CNT(prRxCtrl,
					SWCR_DBG_ALL_RX_DUP_DROP_CNT));

					pos += kalScnprintf(buf + pos,
					u4TotalLen - pos,
					"False CCA(total) =%d\n",
#ifdef CFG_SUPPORT_UNIFIED_COMMAND
					prMibStats->u4PCcaTime
#else
					prHwMibInfo->rHwMibCnt
					.u4PCcaTime
#endif
					);

					pos += kalScnprintf(buf + pos,
					u4TotalLen - pos,
					"False CCA(one-second) =%d\n",
#ifdef CFG_SUPPORT_UNIFIED_COMMAND
					prMibStats->u4SCcaTime
#else
					prHwMibInfo->rHwMibCnt
					.u4SCcaTime
#endif
					);
				}
			}
		}

		if (kalIoctlByBssIdx(prGlueInfo, wlanoidQueryRssi,
				&rLinkSpeed, sizeof(rLinkSpeed),
				&u4BufLen, ucBssIndex) == WLAN_STATUS_SUCCESS) {
			i4Rssi = rLinkSpeed.rLq[ucBssIndex].cRssi;
			prStaRec = aisGetDefaultLink(prGlueInfo->prAdapter)
					->prTargetStaRec;
			if (prStaRec)
				ucAvgNoise = prStaRec->ucNoise_avg - 127;

			pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"RSSI = %d\n", i4Rssi);

			pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"P2P GO RSSI =\n");

			pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"SNR-A =\n");

			pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"SNR-B (if available) =\n");

			pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"NoiseLevel-A = %d\n", ucAvgNoise);

			pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"NoiseLevel-B =\n");
		}

		kalIoctlByBssIdx(prGlueInfo, wlanoidQueryLinkSpeed, &rLinkSpeed,
			sizeof(rLinkSpeed), &u4BufLen, ucBssIndex);
		u4Rate = rLinkSpeed.rLq[ucBssIndex].u2LinkSpeed;

		/* STA stats */
		if (kalIoctlByBssIdx(prGlueInfo, wlanoidQueryBssid,
			 &arBssid[0], sizeof(arBssid),
			 &u4BufLen, ucBssIndex) == WLAN_STATUS_SUCCESS) {

			prBssInfo =
				&(prGlueInfo->prAdapter->rWifiVar
				.arBssInfoPool[KAL_NETWORK_TYPE_AIS_INDEX]);

			pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"\n(STA) connected AP MAC Address = ");

			for (i = 0; i < PARAM_MAC_ADDR_LEN; i++) {

				pos += kalScnprintf(buf + pos,
					u4TotalLen - pos, "%02x", arBssid[i]);
				if (i != PARAM_MAC_ADDR_LEN - 1)
					pos += kalScnprintf(buf + pos,
						u4TotalLen - pos, ":");
			}
			pos += kalScnprintf(buf + pos, u4TotalLen - pos, "\n");

			pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"PhyMode:");
			switch (prBssInfo->u4PhyTypeSet) {
			case PHY_TYPE_SET_802_11B:
				pos += kalScnprintf(buf + pos, u4TotalLen - pos,
					"802.11b\n");
				break;
			case PHY_TYPE_SET_802_11ABG:
			case PHY_TYPE_SET_802_11BG:
				pos += kalScnprintf(buf + pos, u4TotalLen - pos,
					"802.11g\n");
				break;
			case PHY_TYPE_SET_802_11A:
				pos += kalScnprintf(buf + pos, u4TotalLen - pos,
					"802.11a\n");
				break;
			case PHY_TYPE_SET_802_11ABGN:
			case PHY_TYPE_SET_802_11BGN:
			case PHY_TYPE_SET_802_11AN:
			case PHY_TYPE_SET_802_11GN:
				pos += kalScnprintf(buf + pos, u4TotalLen - pos,
					"802.11n\n");
				break;
			case PHY_TYPE_SET_802_11ABGNAC:
			case PHY_TYPE_SET_802_11ANAC:
			case PHY_TYPE_SET_802_11AC:
				pos += kalScnprintf(buf + pos, u4TotalLen - pos,
					"802.11ac\n");
				break;
			default:
				break;
			}

			pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"RSSI =\n");

			pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"Last TX Rate = %d\n", u4Rate*100);


			if (prStaRec) {
				pos += kalScnprintf(buf + pos, u4TotalLen - pos,
					"Last RX Rate = %d\n",
					prStaRec->u4LastPhyRate * 100000);
			} else {
				pos += kalScnprintf(buf + pos, u4TotalLen - pos,
					"Last RX Rate =\n");
			}
		} else {
			pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"\n(STA) Not connected\n");
		}
		kalMemFree(prHwMibInfo, VIR_MEM_TYPE,
			sizeof(struct PARAM_HW_MIB_INFO));
	}
	break;
#endif
#if CFG_SUPPORT_WAKEUP_STATISTICS
	case PRIV_CMD_INT_STAT:
	{
		struct WAKEUP_STATISTIC *prWakeupSta = NULL;

		prWakeupSta = prGlueInfo->prAdapter->arWakeupStatistic;
		pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"Abnormal Interrupt:%d\n"
				"Software Interrupt:%d\n"
				"TX Interrupt:%d\n"
				"RX data:%d\n"
				"RX Event:%d\n"
				"RX mgmt:%d\n"
				"RX others:%d\n",
				prWakeupSta[0].u2Count,
				prWakeupSta[1].u2Count,
				prWakeupSta[2].u2Count,
				prWakeupSta[3].u2Count,
				prWakeupSta[4].u2Count,
				prWakeupSta[5].u2Count,
				prWakeupSta[6].u2Count);
		for (i = 0; i < EVENT_ID_END; i++) {
			if (prGlueInfo->prAdapter->wake_event_count[i] > 0)
				pos += kalScnprintf(buf + pos, u4TotalLen - pos,
						"RX EVENT(0x%0x):%d\n", i,
						prGlueInfo->prAdapter
						->wake_event_count[i]);
		}
	}
	break;
#endif
#if CFG_SUPPORT_EXCEPTION_STATISTICS
	case PRIV_CMD_EXCEPTION_STAT:
	{
		pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"TotalBeaconTimeout:%d\n",
				prGlueInfo->prAdapter
				->total_beacon_timeout_count);
#ifdef CFG_SUPPORT_UNIFIED_COMMAND
		for (i = 0; i < UNI_ENUM_BCN_TIMEOUT_REASON_MAX_NUM; i++)
#else
		for (i = 0; i < BEACON_TIMEOUT_REASON_NUM; i++)
#endif
			if (prGlueInfo->prAdapter->beacon_timeout_count[i] > 0)
				pos += kalScnprintf(buf + pos, u4TotalLen - pos,
					"BeaconTimeout Reason(0x%0x):%d\n", i,
					prGlueInfo->prAdapter
					->beacon_timeout_count[i]);


		pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"TotalTxDoneFail:%d\n",
				prGlueInfo->prAdapter
				->total_tx_done_fail_count);
		for (i = 0; i < TX_RESULT_NUM; i++) {
			if (prGlueInfo->prAdapter->tx_done_fail_count[i] > 0)
				pos += kalScnprintf(buf + pos, u4TotalLen - pos,
					"TxDoneFail Reason(0x%0x):%d\n", i,
					prGlueInfo->prAdapter
					->tx_done_fail_count[i]);
		}
		pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"TotalRxDeauth:%d\n",
				prGlueInfo->prAdapter->total_deauth_rx_count);
		for (i = 0; i < (REASON_CODE_BEACON_TIMEOUT + 1); i++) {
			if (prGlueInfo->prAdapter->deauth_rx_count[i] > 0)
				pos += kalScnprintf(buf + pos, u4TotalLen - pos,
					"RxDeauth Reason(0x%0x):%d\n", i,
					prGlueInfo->prAdapter
					->deauth_rx_count[i]);
		}
		pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"TotalScanDoneTimeout:%d\n",
				prGlueInfo->prAdapter
				->total_scandone_timeout_count);
		pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"TotalTxMgmtTimeout:%d\n",
				prGlueInfo->prAdapter
				->total_mgmtTX_timeout_count);
		pos += kalScnprintf(buf + pos, u4TotalLen - pos,
				"TotalRxMgmtTimeout:%d\n",
				prGlueInfo->prAdapter
				->total_mgmtRX_timeout_count);
	}
	break;
#endif
	default:
		DBGLOG(REQ, WARN, "get string cmd:0x%x\n", u4SubCmd);
		break;
	}

	DBGLOG(REQ, DEBUG, "i4BytesWritten = %d\n", pos);
	if (pos > 0) {

		if (pos > 2000)
			pos = 2000;
		prIwReqData->data.length = pos;

	} else if (pos == 0) {
		prIwReqData->data.length = pos;
	}
#else
	DBGLOG(REQ, WARN, "not support in user load");
#endif
	return 0;

}


/*----------------------------------------------------------------------------*/
/*!
 * \brief Private ioctl driver handler.
 *
 * \param[in] pDev Net device requested.
 * \param[out] pIwReq Pointer to iwreq structure.
 * \param[in] cmd Private sub-command.
 *
 * \retval 0 For success.
 * \retval -EFAULT If copy from user space buffer fail.
 * \retval -EOPNOTSUPP Parameter "cmd" not recognized.
 *
 */
/*----------------------------------------------------------------------------*/
int
priv_set_driver(struct net_device *prNetDev,
		struct iw_request_info *prIwReqInfo,
		union iwreq_data *prIwReqData, char *pcExtra)
{
	uint32_t u4SubCmd = 0;
	uint16_t u2Cmd = 0;

	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);
	ASSERT(prIwReqData);
	if (!prNetDev || !prIwReqData) {
		DBGLOG(REQ, DEBUG,
		       "priv_set_driver(): invalid param(0x%p, 0x%p)\n",
		       prNetDev, prIwReqData);
		return -EINVAL;
	}

	u2Cmd = prIwReqInfo->cmd;
	DBGLOG(REQ, DEBUG, "prIwReqInfo->cmd %u\n", u2Cmd);

	u4SubCmd = (uint32_t) prIwReqData->data.flags;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	ASSERT(prGlueInfo);
	if (!prGlueInfo) {
		DBGLOG(REQ, DEBUG,
		       "priv_set_driver(): invalid prGlueInfo(0x%p, 0x%p)\n",
		       prNetDev,
		       *((struct GLUE_INFO **) netdev_priv(prNetDev)));
		return -EINVAL;
	}

	/* trick,hack in ./net/wireless/wext-priv.c ioctl_private_iw_point */
	/* because the cmd number is odd (get), the input string will not be
	 * copy_to_user
	 */

	DBGLOG(REQ, DEBUG, "prIwReqData->data.length %u\n",
	       prIwReqData->data.length);

	/* Use GET type becauase large data by iwpriv. */

	ASSERT(IW_IS_GET(u2Cmd));
	if (prIwReqData->data.length != 0) {
		if (!kal_access_ok(VERIFY_READ, prIwReqData->data.pointer,
			       prIwReqData->data.length)) {
			DBGLOG(REQ, DEBUG, "access_ok Read fail written = %d\n",
			       i4BytesWritten);
			return -EFAULT;
		}
		if (prIwReqData->data.length >= IW_PRIV_SET_BUF_SIZE)
			return -EFAULT;
		if (copy_from_user(pcExtra, prIwReqData->data.pointer,
				   prIwReqData->data.length)) {
			DBGLOG(REQ, DEBUG, "copy_form_user fail written = %d\n",
			       prIwReqData->data.length);
			return -EFAULT;
		}
		/* prIwReqData->data.length include the terminate '\0' */
		pcExtra[prIwReqData->data.length] = 0;
	}

	if (pcExtra) {
		DBGLOG(REQ, DEBUG, "pcExtra %s\n", pcExtra);
		/* Please check max length in rIwPrivTable */
		DBGLOG(REQ, DEBUG, "prIwReqData->data.length = %d\n",
		       prIwReqData->data.length);
		i4BytesWritten = priv_driver_cmds(prGlueInfo,
			prNetDev, pcExtra,
			IW_PRIV_GET_BUF_SIZE /*prIwReqData->data.length */);
		DBGLOG(REQ, DEBUG, "i4BytesWritten = %d\n", i4BytesWritten);
	}

	DBGLOG(REQ, DEBUG, "pcExtra done\n");

	if (i4BytesWritten > 0) {

		if (i4BytesWritten > IW_PRIV_GET_BUF_SIZE)
			i4BytesWritten = IW_PRIV_GET_BUF_SIZE;
		prIwReqData->data.length =
			i4BytesWritten;	/* the iwpriv will use the length */

	} else if (i4BytesWritten == 0) {
		prIwReqData->data.length = i4BytesWritten;
	}

	return 0;

}				/* priv_set_driver */

/*----------------------------------------------------------------------------*/
/*!
 * \brief This routine is called to set beacon detection function enable/disable
 *        state.
 *        This is mainly designed for usage under BT inquiry state
 *        (disable function).
 *
 * \param[in] pvAdapter Pointer to the Adapter structure
 * \param[in] pvSetBuffer A pointer to the buffer that holds the data to be set
 * \param[in] u4SetBufferLen The length of the set buffer
 * \param[out] pu4SetInfoLen If the call is successful, returns the number of
 *   bytes read from the set buffer. If the call failed due to invalid length of
 *   the set buffer, returns the amount of storage needed.
 *
 * \retval WLAN_STATUS_SUCCESS
 * \retval WLAN_STATUS_INVALID_DATA If new setting value is wrong.
 * \retval WLAN_STATUS_INVALID_LENGTH
 *
 */
/*----------------------------------------------------------------------------*/
static uint32_t
reqExtSetAcpiDevicePowerState(struct ADAPTER *prAdapter,
			      void *pvSetBuffer, uint32_t u4SetBufferLen,
			      uint32_t *pu4SetInfoLen)
{
	uint32_t rStatus = WLAN_STATUS_SUCCESS;

	ASSERT(prAdapter);
	ASSERT(prAdapter->prGlueInfo);
	ASSERT(pvSetBuffer);
	ASSERT(pu4SetInfoLen);

	/* WIFI is enabled, when ACPI is
	 * D0 (ParamDeviceStateD0 = 1). And vice versa
	 */

	return rStatus;
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief glue layer set test mode function via switch mode for private ioctl
 *
 * \param[in] ptr  - void pointer to the GLUE_INFO structure
 * \param[in] pvSetBuffer - dont care
 * \param[in] u4SetBufferLen - dont care
 * \param[out] pu4SetInfoLen If the call is successful, returns the number of
 *   bytes read from the set buffer. If the call failed due to invalid length of
 *   the set buffer, returns the amount of storage needed.
 *
 * \retval WLAN_STATUS_SUCCESS
 * \retval WLAN_STATUS_FAILURE
 *
 */
/*----------------------------------------------------------------------------*/
static uint32_t
glWextRfTestSetTestMode(struct ADAPTER *prAdapter,
		void *pvSetBuffer,
		uint32_t u4SetBufferLen,
		uint32_t *pu4SetInfoLen)
{
	uint32_t rStatus;
	struct GLUE_INFO *prGlueInfo = NULL;

	if (!prAdapter)
		return WLAN_STATUS_FAILURE;
	prGlueInfo = prAdapter->prGlueInfo;

	if (!prGlueInfo)
		return WLAN_STATUS_FAILURE;

	rStatus = glSetRFTestMode(prGlueInfo, 1);

	return rStatus;
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief glue layer abort test mode function via switch mode for private ioctl
 *
 * \param[in] ptr  - void pointer to the GLUE_INFO structure
 * \param[in] pvSetBuffer - dont care
 * \param[in] u4SetBufferLen - dont care
 * \param[out] pu4SetInfoLen If the call is successful, returns the number of
 *   bytes read from the set buffer. If the call failed due to invalid length of
 *   the set buffer, returns the amount of storage needed.
 *
 * \retval WLAN_STATUS_SUCCESS
 * \retval WLAN_STATUS_FAILURE
 *
 */
/*----------------------------------------------------------------------------*/
static uint32_t
glWextRfTestSetAbortTestMode(struct ADAPTER *prAdapter,
		void *pvSetBuffer,
		uint32_t u4SetBufferLen,
		uint32_t *pu4SetInfoLen)
{
	uint32_t rStatus;
	struct GLUE_INFO *prGlueInfo = NULL;

	if (!pu4SetInfoLen || !prAdapter)
		return WLAN_STATUS_FAILURE;

	*pu4SetInfoLen = 0;

	prGlueInfo = prAdapter->prGlueInfo;

	if (!prGlueInfo)
		return WLAN_STATUS_FAILURE;

	rStatus = glSetRFTestMode(prGlueInfo, 0);

	return rStatus;
}

#define CMD_START		"START"
#define CMD_STOP		"STOP"
#define CMD_SCAN_ACTIVE		"SCAN-ACTIVE"
#define CMD_SCAN_PASSIVE	"SCAN-PASSIVE"
#define CMD_RXFILTER_START	"RXFILTER-START"
#define CMD_RXFILTER_STOP	"RXFILTER-STOP"
#define CMD_RXFILTER_ADD	"RXFILTER-ADD"
#define CMD_RXFILTER_REMOVE	"RXFILTER-REMOVE"
#define CMD_BTCOEXSCAN_START	"BTCOEXSCAN-START"
#define CMD_BTCOEXSCAN_STOP	"BTCOEXSCAN-STOP"
#define CMD_BTCOEXMODE		"BTCOEXMODE"
#define CMD_P2P_DEV_ADDR	"P2P_DEV_ADDR"
#define CMD_SETFWPATH		"SETFWPATH"
#define CMD_GET_STAT		"GET_STAT"
#define CMD_GET_STA_KEEP_CNT    "KEEPCOUNTER"
#define CMD_STAT_RESET_CNT      "RESETCOUNTER"
#define CMD_STAT_NOISE_SEL      "NOISESELECT"
#define CMD_STAT_GROUP_SEL      "GROUP"
#define CMD_SET_TXPOWER			"SET_TXPOWER"
#define CMD_SET_AP_WPS_P2P_IE		"SET_AP_WPS_P2P_IE"
#define CMD_SETROAMMODE			"SETROAMMODE"
#define CMD_PNODEBUG_SET	"PNODEBUG"
#define CMD_WLS_BATCHING	"WLS_BATCHING"

#define CMD_OKC_SET_PMK		"SET_PMK"
#define CMD_OKC_ENABLE		"OKC_ENABLE"

#define CMD_SETMONITOR		"MONITOR"

/* miracast related definition */
#ifndef MIRACAST_AMPDU_SIZE
#define MIRACAST_AMPDU_SIZE	8
#endif

#ifndef MIRACAST_MCHAN_ALGO
#define MIRACAST_MCHAN_ALGO     1
#endif

#ifndef MIRACAST_MCHAN_BW
#define MIRACAST_MCHAN_BW       25
#endif

/* Mediatek private command */
#define CMD_SET_DBG_LEVEL       "SET_DBG_LEVEL"
#define CMD_GET_DBG_LEVEL       "GET_DBG_LEVEL"
#define PRIV_CMD_SIZE 512

#if CFG_SUPPORT_WFD
static uint8_t g_ucMiracastMode = MIRACAST_MODE_OFF;
#endif

struct cmd_tlv {
	char prefix;
	char version;
	char subver;
	char reserved;
};

struct priv_driver_cmd_s {
	char buf[PRIV_CMD_SIZE];
	int used_len;
	int total_len;
};

#ifdef CFG_ANDROID_AOSP_PRIV_CMD
struct android_wifi_priv_cmd {
	char *buf;
	int used_len;
	int total_len;
};
#endif /* CFG_ANDROID_AOSP_PRIV_CMD */

int priv_driver_get_dbg_level(struct net_device
			      *prNetDev, char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4DbgIdx = DBG_MODULE_NUM, u4DbgMask = 0;
	u_int8_t fgIsCmdAccept = FALSE;
	int32_t u4Ret = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= 2) {
		/* u4DbgIdx = kalStrtoul(apcArgv[1], NULL, 0); */
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4DbgIdx);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		if (wlanGetDriverDbgLevel(u4DbgIdx, &u4DbgMask) ==
		    WLAN_STATUS_SUCCESS) {
			fgIsCmdAccept = TRUE;
			i4BytesWritten =
				kalSnprintf(pcCommand, i4TotalLen,
					 "Get DBG module[%u] log level => [0x%03x]!",
					 u4DbgIdx,
					 (uint16_t) u4DbgMask);
		}
	}

	if (!fgIsCmdAccept)
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
					  "Get DBG module log level failed!");

	return i4BytesWritten;

}				/* priv_driver_get_sw_ctrl */

static int priv_cmd_not_support(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	DBGLOG(REQ, WARN, "not support priv command: %s\n", pcCommand);

	return -EOPNOTSUPP;
}

#if CFG_SUPPORT_QA_TOOL
int priv_driver_get_rx_statistics(struct net_device *prNetDev,
					 char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t u4Ret = 0;
	struct PARAM_CUSTOM_ACCESS_RX_STAT rRxStatisticsTest;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	DBGLOG(INIT, ERROR,
	       "MT6632 : priv_driver_get_rx_statistics\n");

	if (i4Argc >= 2) {
		kalMemSet(&rRxStatisticsTest, 0, sizeof(rRxStatisticsTest));
#if (CFG_SUPPORT_CONNAC3X == 0) && (CFG_SUPPORT_CONNAC5X == 0)
		u4Ret = kalkStrtou32(apcArgv[1], 0,
				     &(rRxStatisticsTest.u4SeqNum));
#else
		u4Ret = kalkStrtou16(apcArgv[1], 0,
				     &(rRxStatisticsTest.u2SeqNum));
#endif
		rRxStatisticsTest.u4TotalNum = sizeof(struct
						      PARAM_RX_STAT) / 4;

		rStatus = kalIoctl(prGlueInfo, wlanoidQueryRxStatistics,
				&rRxStatisticsTest, sizeof(rRxStatisticsTest),
				&u4BufLen);

		DBGLOG(REQ, LOUD, "rStatus %u\n", rStatus);
		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;
	}

	return i4BytesWritten;
}
#endif /* CFG_SUPPORT_QA_TOOL */

#if CFG_SUPPORT_MSP
int priv_driver_get_sta_statistics(
	struct net_device *prNetDev, char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4ArgNum = 3;
	struct PARAM_GET_STA_STATISTICS rQueryStaStatistics;
	int32_t rRssi;
	uint16_t u2LinkSpeed;
	uint32_t u4Per;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	kalMemZero(&rQueryStaStatistics,
		   sizeof(rQueryStaStatistics));
	rQueryStaStatistics.ucReadClear = TRUE;

	if (i4Argc >= i4ArgNum) {
		if (strnicmp(apcArgv[1], CMD_GET_STA_KEEP_CNT,
			     strlen(CMD_GET_STA_KEEP_CNT)) == 0) {
			wlanHwAddrToBin(apcArgv[2],
					&rQueryStaStatistics.aucMacAddr[0]);
			rQueryStaStatistics.ucReadClear = FALSE;
		} else if (strnicmp(apcArgv[2], CMD_GET_STA_KEEP_CNT,
				    strlen(CMD_GET_STA_KEEP_CNT)) == 0) {
			wlanHwAddrToBin(apcArgv[1],
					&rQueryStaStatistics.aucMacAddr[0]);
			rQueryStaStatistics.ucReadClear = FALSE;
		}
	} else {
		struct BSS_INFO *prAisBssInfo =   aisGetAisBssInfo(
			prGlueInfo->prAdapter, wlanGetBssIdx(prNetDev));

		/* Get AIS AP address for no argument */
		if (prAisBssInfo->prStaRecOfAP) {
			COPY_MAC_ADDR(rQueryStaStatistics.aucMacAddr,
				prAisBssInfo
				->prStaRecOfAP->aucMacAddr);
			DBGLOG(RSN, INFO, "use ais ap "MACSTR"\n",
			       MAC2STR(prAisBssInfo
			       ->prStaRecOfAP->aucMacAddr));
		} else {
			DBGLOG(RSN, INFO, "not connect to ais ap %p\n",
			       prAisBssInfo
			       ->prStaRecOfAP);
			i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
				"%s", "\n\nNo STA Stat:\n");
			return i4BytesWritten;
		}

		if (i4Argc == 2) {
			if (strnicmp(apcArgv[1], CMD_GET_STA_KEEP_CNT,
				     strlen(CMD_GET_STA_KEEP_CNT)) == 0)
				rQueryStaStatistics.ucReadClear = FALSE;
		}
	}

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidQueryStaStatistics,
			   &rQueryStaStatistics, sizeof(rQueryStaStatistics),
			   &u4BufLen, ucBssIndex);

	if (rStatus == WLAN_STATUS_SUCCESS) {
		rRssi = RCPI_TO_dBm(rQueryStaStatistics.ucRcpi);
		u2LinkSpeed = rQueryStaStatistics.u2LinkSpeed == 0 ? 0 :
			      rQueryStaStatistics.u2LinkSpeed / 2;

		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "%s",
					     "\n\nSTA Stat:\n");

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"Tx total cnt           = %d\n",
			rQueryStaStatistics.u4TransmitCount);

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"Tx success	       = %d\n",
			rQueryStaStatistics.u4TransmitCount -
			rQueryStaStatistics.u4TransmitFailCount);

		u4Per = rQueryStaStatistics.u4TransmitCount == 0 ? 0 :
			(1000 * (rQueryStaStatistics.u4TransmitFailCount)) /
			rQueryStaStatistics.u4TransmitCount;
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"Tx fail count	       = %d, PER=%d.%d%%\n",
			rQueryStaStatistics.u4TransmitFailCount, u4Per / 10,
			u4Per % 10);

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"RSSI		       = %d\n", rRssi);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"LinkSpeed	       = %d\n", u2LinkSpeed);

	} else
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "%s",
					     "\n\nNo STA Stat:\n");

	return i4BytesWritten;

}


int priv_driver_get_bss_statistics(
	struct net_device *prNetDev, char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus;
	uint32_t u4BufLen;
	struct PARAM_LINK_SPEED_EX *prLinkSpeed = NULL;
	struct PARAM_GET_BSS_STATISTICS rQueryBssStatistics;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);
	int32_t i4BytesWritten = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	ASSERT(prGlueInfo);

	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIndex))
		return WLAN_STATUS_FAILURE;

	/* 2. fill RSSI */
	if (kalGetMediaStateIndicated(prGlueInfo,
		ucBssIndex) !=
	    MEDIA_STATE_CONNECTED) {
		/* not connected */
		DBGLOG(REQ, WARN, "not yet connected\n");
		return WLAN_STATUS_SUCCESS;
	}
	rStatus = kalIoctlByBssIdx(prGlueInfo,
				   wlanoidQueryRssi,
				   &prLinkSpeed, sizeof(prLinkSpeed),
				   &u4BufLen, ucBssIndex);
	if (rStatus != WLAN_STATUS_SUCCESS)
		DBGLOG(REQ, WARN, "unable to retrieve rssi\n");


	/* 3 get per-BSS link statistics */
	if (rStatus == WLAN_STATUS_SUCCESS) {
		kalMemZero(&rQueryBssStatistics,
			   sizeof(rQueryBssStatistics));
		rQueryBssStatistics.ucBssIndex = ucBssIndex;

		rQueryBssStatistics.ucReadClear = TRUE;

		rStatus = kalIoctl(prGlueInfo, wlanoidQueryBssStatistics,
				   &rQueryBssStatistics,
				   sizeof(rQueryBssStatistics), &u4BufLen);

		if (rStatus == WLAN_STATUS_SUCCESS) {
			i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
				"%s", "\n\nStat:\n");
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"%s", "CurrentTemperature    = -\n");
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"Tx success	       = %d\n",
				rQueryBssStatistics.u4TransmitCount -
				rQueryBssStatistics.u4TransmitFailCount);
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"Tx fail count	       = %d\n",
				rQueryBssStatistics.u4TransmitFailCount);
		}

	} else {
		DBGLOG(REQ, WARN,
		       "unable to retrieve per-BSS link statistics\n");
	}


	DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);

	return i4BytesWritten;

}

static u_int8_t priv_driver_get_sgi_info(
					struct PARAM_PEER_CAP *prWtblPeerCap)
{
	if (!prWtblPeerCap)
		return FALSE;

	switch (prWtblPeerCap->ucFrequencyCapability) {
	case BW_20:
		return prWtblPeerCap->fgG2;
	case BW_40:
		return prWtblPeerCap->fgG4;
	case BW_80:
		return prWtblPeerCap->fgG8;
	case BW_160:
		return prWtblPeerCap->fgG16;
	default:
		return FALSE;
	}
}

static u_int8_t priv_driver_get_ldpc_info(
	struct PARAM_TX_CONFIG *prWtblTxConfig)
{
	if (!prWtblTxConfig)
		return FALSE;

	if (prWtblTxConfig->fgIsVHT)
		return prWtblTxConfig->fgVhtLDPC;
	else
		return prWtblTxConfig->fgLDPC;
}

int32_t priv_driver_rate_to_string(char *pcCommand,
				   int i4TotalLen, uint8_t TxRx,
				   struct PARAM_HW_WLAN_INFO *prHwWlanInfo)
{
	uint8_t i, txmode, rate, stbc;
	uint8_t nss;
	int32_t i4BytesWritten = 0;

	for (i = 0; i < AUTO_RATE_NUM; i++) {

		txmode = HW_TX_RATE_TO_MODE(
				 prHwWlanInfo->rWtblRateInfo.au2RateCode[i]);
#if (CFG_SUPPORT_802_11BE == 0)
		if (txmode >= ENUM_TX_MODE_NUM)
			txmode = ENUM_TX_MODE_NUM - 1;
#endif
		rate = HW_TX_RATE_TO_MCS(
			       prHwWlanInfo->rWtblRateInfo.au2RateCode[i]);
		nss = HW_TX_RATE_TO_NSS(
			      prHwWlanInfo->rWtblRateInfo.au2RateCode[i]) + 1;
		stbc = HW_TX_RATE_TO_STBC(
			       prHwWlanInfo->rWtblRateInfo.au2RateCode[i]);

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
					      i4TotalLen - i4BytesWritten,
					      "\tRate index[%d] ", i);

		if (prHwWlanInfo->rWtblRateInfo.ucRateIdx == i) {
			if (TxRx == 0)
				i4BytesWritten += kalSnprintf(
					pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten,
					"%s", "[Last RX Rate] ");
			else
				i4BytesWritten += kalSnprintf(
					pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten,
					"%s", "[Last TX Rate] ");
		} else
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"%s", "               ");

		if (txmode == TX_RATE_MODE_CCK)
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten, "%s, ",
				rate < 4 ? HW_TX_RATE_CCK_STR[rate] :
					   HW_TX_RATE_CCK_STR[4]);
		else if (txmode == TX_RATE_MODE_OFDM)
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten, "%s, ",
				nicHwRateOfdmStr(rate));
		else {
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"NSS%d_MCS%d, ", nss, rate);
		}

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "%s, ", HW_TX_RATE_BW[
			prHwWlanInfo->rWtblPeerCap.ucFrequencyCapability]);

		if (txmode == TX_RATE_MODE_CCK)
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten, "%s, ",
				rate < 4 ? "LP" : "SP");
		else if (txmode == TX_RATE_MODE_OFDM)
			;
		else
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten, "%s, ",
				priv_driver_get_sgi_info(
					&prHwWlanInfo->rWtblPeerCap) == 0 ?
					"LGI" : "SGI");
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "%s%s %s\n",
			HW_TX_MODE_STR[txmode], stbc ? "STBC" : " ",
			priv_driver_get_ldpc_info(&prHwWlanInfo->rWtblTxConfig)
			== 0 ? "BCC" : "LDPC");
	}

	return i4BytesWritten;
}

static int32_t priv_driver_dump_helper_wtbl_info(char *pcCommand,
		int i4TotalLen, struct PARAM_HW_WLAN_INFO *prHwWlanInfo)
{
	uint8_t i;
	int32_t i4BytesWritten = 0;

	if (!pcCommand) {
		DBGLOG(HAL, ERROR, "pcCommand is NULL.\n");
		return i4BytesWritten;
	}

	i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "%s",
		"\n\nwtbl:\n");
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"Dump WTBL info of WLAN_IDX	    = %d\n",
		prHwWlanInfo->u4Index);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten, "\tAddr="MACSTR"\n",
		MAC2STR(prHwWlanInfo->rWtblTxConfig.aucPA));
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten, "\tMUAR_Idx	 = %d\n",
		prHwWlanInfo->rWtblSecConfig.ucMUARIdx);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten, "\trc_a1/rc_a2:%d/%d\n",
		prHwWlanInfo->rWtblSecConfig.fgRCA1,
		prHwWlanInfo->rWtblSecConfig.fgRCA2);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"\tKID:%d/RCID:%d/RKV:%d/RV:%d/IKV:%d/WPI_FLAG:%d\n",
		prHwWlanInfo->rWtblSecConfig.ucKeyID,
		prHwWlanInfo->rWtblSecConfig.fgRCID,
		prHwWlanInfo->rWtblSecConfig.fgRKV,
		prHwWlanInfo->rWtblSecConfig.fgRV,
		prHwWlanInfo->rWtblSecConfig.fgIKV,
		prHwWlanInfo->rWtblSecConfig.fgEvenPN);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten, "%s", "\tGID_SU:NA");
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten, "\tsw/DIS_RHTR:%d/%d\n",
		prHwWlanInfo->rWtblTxConfig.fgSW,
		prHwWlanInfo->rWtblTxConfig.fgDisRxHdrTran);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"\tHT/VHT/HT-LDPC/VHT-LDPC/DYN_BW/MMSS:%d/%d/%d/%d/%d/%d\n",
		prHwWlanInfo->rWtblTxConfig.fgIsHT,
		prHwWlanInfo->rWtblTxConfig.fgIsVHT,
		prHwWlanInfo->rWtblTxConfig.fgLDPC,
		prHwWlanInfo->rWtblTxConfig.fgVhtLDPC,
		prHwWlanInfo->rWtblTxConfig.fgDynBw,
		prHwWlanInfo->rWtblPeerCap.ucMMSS);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"\tFCAP/G2/G4/G8/G16/CBRN:%d/%d/%d/%d/%d/%d\n",
		prHwWlanInfo->rWtblPeerCap.ucFrequencyCapability,
		prHwWlanInfo->rWtblPeerCap.fgG2,
		prHwWlanInfo->rWtblPeerCap.fgG4,
		prHwWlanInfo->rWtblPeerCap.fgG8,
		prHwWlanInfo->rWtblPeerCap.fgG16,
		prHwWlanInfo->rWtblPeerCap.ucChangeBWAfterRateN);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"\tHT-TxBF(tibf/tebf):%d/%d, VHT-TxBF(tibf/tebf):%d/%d, PFMU_IDX=%d\n",
		prHwWlanInfo->rWtblTxConfig.fgTIBF,
		prHwWlanInfo->rWtblTxConfig.fgTEBF,
		prHwWlanInfo->rWtblTxConfig.fgVhtTIBF,
		prHwWlanInfo->rWtblTxConfig.fgVhtTEBF,
		prHwWlanInfo->rWtblTxConfig.ucPFMUIdx);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten, "%s", "\tSPE_IDX=NA\n");
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"\tBA Enable:0x%x, BAFail Enable:%d\n",
		prHwWlanInfo->rWtblBaConfig.ucBaEn,
		prHwWlanInfo->rWtblTxConfig.fgBAFEn);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"\tQoS Enable:%d\n", prHwWlanInfo->rWtblTxConfig.fgIsQoS);
	if (prHwWlanInfo->rWtblTxConfig.fgIsQoS) {
		for (i = 0; i < 8; i += 2) {
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\t\tBA WinSize: TID 0 - %d, TID 1 - %d\n",
				(uint32_t)
				    ((prHwWlanInfo->rWtblBaConfig.u4BaWinSize >>
				    (i * 3)) & BITS(0, 2)),
				(uint32_t)
				    ((prHwWlanInfo->rWtblBaConfig.u4BaWinSize >>
				    ((i + 1) * 3)) & BITS(0, 2)));
		}
	}

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten, "\tpartial_aid:%d\n",
		prHwWlanInfo->rWtblTxConfig.u2PartialAID);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten, "\twpi_even:%d\n",
		prHwWlanInfo->rWtblSecConfig.fgEvenPN);
	i4BytesWritten += scnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten, "\tAAD_OM/CipherSuit:%d/%d\n",
		prHwWlanInfo->rWtblTxConfig.fgAADOM,
		prHwWlanInfo->rWtblSecConfig.ucCipherSuit);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten, "\taf:%d\n",
		prHwWlanInfo->rWtblPeerCap.ucAmpduFactor);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten, "\trdg_ba:%d/rdg capability:%d\n",
		prHwWlanInfo->rWtblTxConfig.fgRdgBA,
		prHwWlanInfo->rWtblTxConfig.fgRDG);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten, "\tcipher_suit:%d\n",
		prHwWlanInfo->rWtblSecConfig.ucCipherSuit);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten, "\tFromDS:%d\n",
		prHwWlanInfo->rWtblTxConfig.fgIsFromDS);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten, "\tToDS:%d\n",
		prHwWlanInfo->rWtblTxConfig.fgIsToDS);
#if 0
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"\tRCPI = %d %d %d %d\n",
		prHwWlanInfo->rWtblRxCounter.ucRxRcpi0,
		prHwWlanInfo->rWtblRxCounter.ucRxRcpi1,
		prHwWlanInfo->rWtblRxCounter.ucRxRcpi2,
		prHwWlanInfo->rWtblRxCounter.ucRxRcpi3);
#endif
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"\tRSSI = %d %d %d %d\n",
		RCPI_TO_dBm(prHwWlanInfo->rWtblRxCounter.ucRxRcpi0),
		RCPI_TO_dBm(prHwWlanInfo->rWtblRxCounter.ucRxRcpi1),
		RCPI_TO_dBm(prHwWlanInfo->rWtblRxCounter.ucRxRcpi2),
		RCPI_TO_dBm(prHwWlanInfo->rWtblRxCounter.ucRxRcpi3));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten, "%s", "\tRate Info\n");

	i4BytesWritten += priv_driver_rate_to_string(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten, 1, prHwWlanInfo);

#if 0
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten, i4TotalLen -
				      i4BytesWritten,
		"%s", "\t===Key======\n");
	for (i = 0; i < 32; i += 8) {
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\t0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x\n",
			prHwWlanInfo->rWtblKeyConfig.aucKey[i + 0],
			prHwWlanInfo->rWtblKeyConfig.aucKey[i + 1],
			prHwWlanInfo->rWtblKeyConfig.aucKey[i + 2],
			prHwWlanInfo->rWtblKeyConfig.aucKey[i + 3],
			prHwWlanInfo->rWtblKeyConfig.aucKey[i + 4],
			prHwWlanInfo->rWtblKeyConfig.aucKey[i + 5],
			prHwWlanInfo->rWtblKeyConfig.aucKey[i + 6],
			prHwWlanInfo->rWtblKeyConfig.aucKey[i + 7]);
	}
#endif

	return i4BytesWritten;
}

static int priv_driver_get_wtbl_info_default(
	struct GLUE_INFO *prGlueInfo,
	uint32_t u4Index,
	char *pcCommand,
	int i4TotalLen)
{
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	struct PARAM_HW_WLAN_INFO *prHwWlanInfo;

	prHwWlanInfo = (struct PARAM_HW_WLAN_INFO *)kalMemAlloc(
			sizeof(struct PARAM_HW_WLAN_INFO), VIR_MEM_TYPE);
	if (!prHwWlanInfo)
		return i4BytesWritten;

	prHwWlanInfo->u4Index = u4Index;
	DBGLOG(REQ, DEBUG, "%s : index = %d\n",
		__func__,
		prHwWlanInfo->u4Index);

	rStatus = kalIoctl(prGlueInfo, wlanoidQueryWlanInfo, prHwWlanInfo,
		sizeof(struct PARAM_HW_WLAN_INFO), &u4BufLen);

	DBGLOG(REQ, DEBUG, "rStatus %u u4BufLen = %d\n", rStatus, u4BufLen);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		kalMemFree(prHwWlanInfo, VIR_MEM_TYPE,
		sizeof(struct PARAM_HW_WLAN_INFO));
		return i4BytesWritten;
	}
	i4BytesWritten = priv_driver_dump_helper_wtbl_info(
		pcCommand,
		i4TotalLen,
		prHwWlanInfo);

	DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);

	kalMemFree(prHwWlanInfo, VIR_MEM_TYPE,
		   sizeof(struct PARAM_HW_WLAN_INFO));

	return i4BytesWritten;
}

int priv_driver_get_wtbl_info(struct net_device *prNetDev,
				     char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int32_t u4Ret = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Index = 0;
	struct CHIP_DBG_OPS *prDbgOps;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= 2)
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Index);

	if (u4Ret)
		return -1;

	prDbgOps = prGlueInfo->prAdapter->chip_info->prDebugOps;

	if (prDbgOps->showWtblInfo)
		return prDbgOps->showWtblInfo(
			prGlueInfo->prAdapter, u4Index, pcCommand, i4TotalLen);
	else
		return priv_driver_get_wtbl_info_default(
			prGlueInfo, u4Index, pcCommand, i4TotalLen);
}

int priv_driver_get_sta_info(struct net_device *prNetDev,
				    char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t aucMacAddr[MAC_ADDR_LEN] = {0};
	uint8_t ucWlanIndex = 0;
	uint8_t *pucMacAddr = NULL;
	struct PARAM_HW_WLAN_INFO *prHwWlanInfo;
	struct PARAM_GET_STA_STATISTICS rQueryStaStatistics;
	int32_t rRssi;
	uint16_t u2LinkSpeed;
	uint32_t u4Per;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	kalMemZero(&rQueryStaStatistics, sizeof(rQueryStaStatistics));
	rQueryStaStatistics.ucReadClear = TRUE;

	/* DBGLOG(RSN, INFO, "MT6632 : priv_driver_get_sta_info\n"); */
	if (i4Argc >= 3) {
		if (strnicmp(apcArgv[1], CMD_GET_STA_KEEP_CNT,
		    strlen(CMD_GET_STA_KEEP_CNT)) == 0) {
			wlanHwAddrToBin(apcArgv[2], &aucMacAddr[0]);
			rQueryStaStatistics.ucReadClear = FALSE;
		} else if (strnicmp(apcArgv[2], CMD_GET_STA_KEEP_CNT,
		    strlen(CMD_GET_STA_KEEP_CNT)) == 0) {
			wlanHwAddrToBin(apcArgv[1], &aucMacAddr[0]);
			rQueryStaStatistics.ucReadClear = FALSE;
		}

		if (!wlanGetWlanIdxByAddress(prGlueInfo->prAdapter,
		    &aucMacAddr[0], &ucWlanIndex))
			return i4BytesWritten;
	} else {
		struct BSS_INFO *prAisBssInfo =   aisGetAisBssInfo(
			prGlueInfo->prAdapter, wlanGetBssIdx(prNetDev));

		/* Get AIS AP address for no argument */
		if (prAisBssInfo->prStaRecOfAP)
			ucWlanIndex = prAisBssInfo
					->prStaRecOfAP->ucWlanIndex;
		else if (!wlanGetWlanIdxByAddress(prGlueInfo->prAdapter, NULL,
		    &ucWlanIndex)) /* try get a peer */
			return i4BytesWritten;

		if (i4Argc == 2) {
			if (strnicmp(apcArgv[1], CMD_GET_STA_KEEP_CNT,
			    strlen(CMD_GET_STA_KEEP_CNT)) == 0)
				rQueryStaStatistics.ucReadClear = FALSE;
		}
	}

	prHwWlanInfo = (struct PARAM_HW_WLAN_INFO *)kalMemAlloc(
			sizeof(struct PARAM_HW_WLAN_INFO), VIR_MEM_TYPE);
	if (prHwWlanInfo == NULL) {
		DBGLOG(REQ, DEBUG, "prHwWlanInfo is null\n");
		return -1;
	}

	prHwWlanInfo->u4Index = ucWlanIndex;

	DBGLOG(REQ, DEBUG, "MT6632 : index = %d i4TotalLen = %d\n",
	       prHwWlanInfo->u4Index, i4TotalLen);

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidQueryWlanInfo,
		prHwWlanInfo, sizeof(struct PARAM_HW_WLAN_INFO),
		&u4BufLen, ucBssIndex);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		kalMemFree(prHwWlanInfo, VIR_MEM_TYPE,
			   sizeof(struct PARAM_HW_WLAN_INFO));
		return -1;
	}

	i4BytesWritten = priv_driver_dump_helper_wtbl_info(pcCommand,
						i4TotalLen, prHwWlanInfo);

	pucMacAddr = wlanGetStaAddrByWlanIdx(prGlueInfo->prAdapter,
					     ucWlanIndex);
	if (pucMacAddr) {
		COPY_MAC_ADDR(rQueryStaStatistics.aucMacAddr, pucMacAddr);
		/* i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		 *      i4TotalLen - i4BytesWritten,
		 *      "\tAddr="MACSTR"\n",
		 *      MAC2STR(rQueryStaStatistics.aucMacAddr));
		 */

		rStatus = kalIoctlByBssIdx(prGlueInfo,
				wlanoidQueryStaStatistics,
				&rQueryStaStatistics,
				sizeof(rQueryStaStatistics),
				&u4BufLen, ucBssIndex);

		if (rStatus == WLAN_STATUS_SUCCESS) {
			rRssi = RCPI_TO_dBm(rQueryStaStatistics.ucRcpi);
			u2LinkSpeed = rQueryStaStatistics.u2LinkSpeed == 0 ?
				0 : rQueryStaStatistics.u2LinkSpeed/2;

			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"%s", "\n\nSTA Stat:\n");

			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"Tx total cnt           = %d\n",
				rQueryStaStatistics.u4TransmitCount);

			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"Tx success	       = %d\n",
				rQueryStaStatistics.u4TransmitCount -
				rQueryStaStatistics.u4TransmitFailCount);

			u4Per = rQueryStaStatistics.u4TransmitCount == 0 ? 0 :
				(1000 *
				(rQueryStaStatistics.u4TransmitFailCount)) /
				rQueryStaStatistics.u4TransmitCount;
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"Tx fail count	       = %d, PER=%d.%1d%%\n",
				rQueryStaStatistics.u4TransmitFailCount,
				u4Per/10, u4Per%10);

			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"RSSI		       = %d\n", rRssi);
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"LinkSpeed	       = %d\n", u2LinkSpeed);
		}
	}
	DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);

	kalMemFree(prHwWlanInfo, VIR_MEM_TYPE,
		   sizeof(struct PARAM_HW_WLAN_INFO));

	return i4BytesWritten;
}

#ifdef CFG_SUPPORT_UNIFIED_COMMAND
static int priv_driver_get_mib_info_uni(struct ADAPTER *prAdapter,
	uint32_t u4BandIdx,
	char *pcCommand,
	int32_t i4TotalLen)
{
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	struct PARAM_HW_MIB_INFO *prParamMibInfo;
	uint8_t idx;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	struct RX_CTRL *prRxCtrl;
	struct MIB_STATS *prMibStats = &prAdapter->rMibStats[u4BandIdx];
	uint64_t u4TxAmpdu, u4TxAmpduMpdu, u4TxAmpduAcked;
	uint64_t per;
	uint32_t per_rem;

	_Static_assert(MAX_UNI_CMD_MIB_NUM >= UNI_CMD_MIB_CNT_MAX_NUM,
		"MAX_UNI_CMD_MIB_NUM should >= UNI_CMD_MIB_CNT_MAX_NUM");

	DBGLOG(REQ, DEBUG, "Band index = %d\n", u4BandIdx);

	prRxCtrl = &prAdapter->rRxCtrl;

	/* make sure prParamMibInfo->au4TagBitmap is enough
	 * to present all mib idx
	 */
	prParamMibInfo = (struct PARAM_HW_MIB_INFO *)kalMemAlloc(
		sizeof(struct PARAM_HW_MIB_INFO), VIR_MEM_TYPE);
	if (!prParamMibInfo)
		return -1;

	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen,
		i4BytesWritten,
		"Dump MIB info of IDX         = %d\n",
		u4BandIdx);

	kalMemZero(prParamMibInfo, sizeof(struct PARAM_HW_MIB_INFO));

	prParamMibInfo->u2Index = (uint16_t)u4BandIdx;
	prParamMibInfo->u2TagCount = (
		(UNI_CMD_MIB_CNT_BCN_TX -
			UNI_CMD_MIB_CNT_LEN_MISMATCH + 1) +
		(UNI_CMD_MIB_CNT_TX_BW_160MHZ -
			UNI_CMD_MIB_CNT_TX_BW_40MHZ + 1) +
		(UNI_CMD_MIB_CNT_BSS3_FRAME_RETRY_2 -
			UNI_CMD_MIB_CNT_BSS0_RTS_TX_CNT + 1) +
		((UNI_CMD_MIB_CNT_BSS0_TX_DATA + 2) -
			UNI_CMD_MIB_CNT_TX_BW_320MHZ + 1) +
		(UNI_CMD_MIB_CNT_AMPDU_ACKED -
			(UNI_CMD_MIB_CNT_RX_BYTE_MBSS0 - 1) + 1)
	);

	/* 16~21, 23~25 */
	SET_BITMAP_RANGE(prParamMibInfo->au4TagBitmap,
		UNI_CMD_MIB_CNT_LEN_MISMATCH,
		UNI_CMD_MIB_CNT_BCN_TX);
	SET_BITMAP_RANGE(prParamMibInfo->au4TagBitmap,
		UNI_CMD_MIB_CNT_TX_BW_40MHZ,
		UNI_CMD_MIB_CNT_TX_BW_160MHZ);
	/* 57~80 */
	SET_BITMAP_RANGE(prParamMibInfo->au4TagBitmap,
		UNI_CMD_MIB_CNT_BSS0_RTS_TX_CNT,
		UNI_CMD_MIB_CNT_BSS3_FRAME_RETRY_2);
	/* 111~127 */
	SET_BITMAP_RANGE(prParamMibInfo->au4TagBitmap,
		UNI_CMD_MIB_CNT_TX_BW_320MHZ,
		(UNI_CMD_MIB_CNT_BSS0_TX_DATA + 2));
	/* 192~211 */
	SET_BITMAP_RANGE(prParamMibInfo->au4TagBitmap,
		(UNI_CMD_MIB_CNT_RX_BYTE_MBSS0 - 1),
		UNI_CMD_MIB_CNT_AMPDU_ACKED);

	rStatus = kalIoctl(prAdapter->prGlueInfo, wlanoidQueryMibInfo,
		prParamMibInfo, sizeof(struct PARAM_HW_MIB_INFO), &u4BufLen);

	DBGLOG(REQ, LOUD, "rStatus %u\n", rStatus);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		kalMemFree(prParamMibInfo, VIR_MEM_TYPE,
			   sizeof(struct PARAM_HW_MIB_INFO));
		return -1;
	}

	kalMemZero(prParamMibInfo, sizeof(struct PARAM_HW_MIB_INFO));

	prParamMibInfo->u2Index = (uint16_t)u4BandIdx;
	prParamMibInfo->u2TagCount = (
		(UNI_CMD_MIB_CNT_AMDPU_RX_COUNT -
			UNI_CMD_MIB_CNT_RX_FCS_ERR + 1) +
		1 /* UNI_CMD_MIB_CNT_CHANNEL_IDLE */ +
		(UNI_CMD_MIB_CNT_RX_OFDM_GREEN_MDRDY_TIME -
			UNI_CMD_MIB_CNT_VEC_MISMATCH + 1) +
		((UNI_CMD_MIB_CNT_RX_BYTE_MBSS0 - 2) -
			(UNI_CMD_MIB_CNT_BSS0_TX_DATA + 3) + 1)
	);

	/* 0~3, 7, 10~14 */
	SET_BITMAP_RANGE(prParamMibInfo->au4TagBitmap,
		UNI_CMD_MIB_CNT_RX_FCS_ERR,
		UNI_CMD_MIB_CNT_AMDPU_RX_COUNT);
	SET_BITMAP(prParamMibInfo->au4TagBitmap,
		UNI_CMD_MIB_CNT_CHANNEL_IDLE);
	SET_BITMAP_RANGE(prParamMibInfo->au4TagBitmap,
		UNI_CMD_MIB_CNT_VEC_MISMATCH,
		UNI_CMD_MIB_CNT_RX_OFDM_GREEN_MDRDY_TIME);

	/* 128 ~ 191 */
	SET_BITMAP_RANGE(prParamMibInfo->au4TagBitmap,
		(UNI_CMD_MIB_CNT_BSS0_TX_DATA + 3),
		(UNI_CMD_MIB_CNT_RX_BYTE_MBSS0 - 2));

	rStatus = kalIoctl(prAdapter->prGlueInfo, wlanoidQueryMibInfo,
		prParamMibInfo, sizeof(struct PARAM_HW_MIB_INFO), &u4BufLen);

	DBGLOG(REQ, LOUD, "rStatus %u\n", rStatus);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		kalMemFree(prParamMibInfo, VIR_MEM_TYPE,
			   sizeof(struct PARAM_HW_MIB_INFO));
		return -1;
	}

	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"%s", "===Rx Related Counters===\n");
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx with CRC=%llu\n", prMibStats->u4RxFcsErrCnt);
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx drop due to out of resource=%llu\n",
		prMibStats->u4RxFifoFullCnt);
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx Mpdu=%llu\n", prMibStats->u4RxMpduCnt);

	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx AMpdu=%llu\n", prMibStats->u4RxAMPDUCnt);
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx Vec Q Mismatch=%llu\n",
		prMibStats->u4RxVectorMismatchCnt);
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx Len Mismatch=%llu\n",
		prMibStats->u4RxLenMismatchCnt);

	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx data indicate total=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_DATA_INDICATION_COUNT));
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx data retain total=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_DATA_RETAINED_COUNT));
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx drop by SW total=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_DROP_TOTAL_COUNT));
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx reorder miss=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_DATA_REORDER_MISS_COUNT));
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx reorder within=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_DATA_REORDER_WITHIN_COUNT));
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx reorder ahead=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_DATA_REORDER_AHEAD_COUNT));
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx reorder behind=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_DATA_REORDER_BEHIND_COUNT));

	do {
		uint32_t u4AmsduCntx100 = 0;

		if (RX_GET_CNT(prRxCtrl, RX_DATA_AMSDU_COUNT))
			u4AmsduCntx100 = (uint32_t)div64_u64(
				RX_GET_CNT(prRxCtrl,
					RX_DATA_MSDU_IN_AMSDU_COUNT) * 100,
				RX_GET_CNT(prRxCtrl, RX_DATA_AMSDU_COUNT));
		i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen,
			i4BytesWritten,
			"\tRx avg MSDU in AMSDU=%1d.%02d\n",
			u4AmsduCntx100 / 100, u4AmsduCntx100 % 100);

	} while (FALSE);

	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx total MSDU in AMSDU=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_DATA_MSDU_IN_AMSDU_COUNT));
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx AMSDU=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_DATA_AMSDU_COUNT));
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx AMSDU miss=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_DATA_AMSDU_MISS_COUNT));
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx no StaRec drop=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_NO_STA_DROP_COUNT));
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx inactive BSS drop=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_INACTIVE_BSS_DROP_COUNT));
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx HS20 drop=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_HS20_DROP_COUNT));
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx low SwRfb drop=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_LESS_SW_RFB_DROP_COUNT));
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx dupicate drop=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_DUPICATE_DROP_COUNT));
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx MIC err drop=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_MIC_ERROR_DROP_COUNT));
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx BAR handle=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_BAR_DROP_COUNT));
#if CFG_SUPPORT_BAR_DELAY_INDICATION
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx BAR delayed=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_BAR_DELAY_COUNT));
#endif /* CFG_SUPPORT_BAR_DELAY_INDICATION */
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx non-interest drop=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_NO_INTEREST_DROP_COUNT));
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx type err drop=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_TYPE_ERR_DROP_COUNT));
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx pointer err drop=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_POINTER_ERR_DROP_COUNT));
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx class err drop=%llu\n",
		RX_GET_CNT(prRxCtrl, RX_CLASS_ERR_DROP_COUNT));

#if 0
#if defined(BELLWETHER) || defined(MT7990)
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
	"%s", "===MU TX Counters===\n");
	HAL_MCR_RD(prAdapter, BN0_WF_MIB_TOP_BSCR2_ADDR + band_offset,
	&mu_cnt[0]);
	HAL_MCR_RD(prAdapter, BN0_WF_MIB_TOP_TSCR5_ADDR + band_offset,
	&mu_cnt[1]);
	HAL_MCR_RD(prAdapter, BN0_WF_MIB_TOP_TSCR6_ADDR + band_offset,
	&mu_cnt[2]);
	HAL_MCR_RD(prAdapter, BN0_WF_MIB_TOP_TSCR8_ADDR + band_offset,
	&mu_cnt[3]);
	HAL_MCR_RD(prAdapter, BN0_WF_MIB_TOP_TSCR7_ADDR + band_offset,
	&mu_cnt[4]);

	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
	"\tMUBF=%u, MuToMuFail=%u (PPDU)\n",
	mu_cnt[0] & BN0_WF_MIB_TOP_BSCR2_MUBF_TX_COUNT_MASK,
	mu_cnt[3]);
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
	"\tMuTotal=%u, MuOK=%u, SU_OK=%u (MPDU)\n",
	mu_cnt[1],
	mu_cnt[2],
	mu_cnt[4]);
#endif
#endif
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"%s", "===Phy/Timing Related Counters===\n");
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tChannelIdleCnt=%llu\n",
		prMibStats->u4ChannelIdleCnt);
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tCCA_NAV_Tx_Time=%llu\n",
		prMibStats->u4CcaNavTx);
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tRx_MDRDY_CNT=%llu\n",
		prMibStats->u4MdrdyCnt);
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tMdrdyTime CCK=%llu, OFDM=0x%lx, OFDM_GREEN=0x%lx\n",
		prMibStats->u4CCKMdrdyCnt,
		prMibStats->u4OFDMLGMixMdrdy,
		prMibStats->u4OFDMGreenMdrdy);
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tPrim CCA Time=%llu\n",
		prMibStats->u4PCcaTime);
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tSec CCA Time=%llu\n",
		prMibStats->u4SCcaTime);
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tPrim ED Time=%llu\n",
		prMibStats->u4PEDTime);

	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"%s", "===Tx Related Counters(Generic)===\n");
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tBeaconTxCnt=%llu\n",
		prMibStats->u4BeaconTxCnt);
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tTx 40MHz Cnt=%llu\n",
		prMibStats->u4Tx40MHzCnt);
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tTx 80MHz Cnt=%llu\n",
		prMibStats->u4Tx80MHzCnt);
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tTx 160MHz Cnt=%llu\n",
		prMibStats->u4Tx160MHzCnt);
	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tTx 320MHz Cnt=%llu\n",
		prMibStats->u4Tx320MHzCnt);

	u4TxAmpdu = prMibStats->u4TxAmpdu;
	u4TxAmpduMpdu = prMibStats->u4TxAmpduMpdu;
	u4TxAmpduAcked = prMibStats->u4TxAmpduAcked;
	per = (u4TxAmpduMpdu == 0 ?
		0 : 1000 * (u4TxAmpduMpdu - u4TxAmpduAcked) / u4TxAmpduMpdu);
	per_rem = do_div(per, 10);

	i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen, i4BytesWritten,
		"\tAMPDU[Cnt:MpduCnt:MpduAckCnt:MpduPER]=[%lu:%lu:%lu:%lu.%1u%%]\n",
		u4TxAmpdu, u4TxAmpduMpdu, u4TxAmpduAcked,
		per, per_rem);

	for (idx = 0; idx < BSSID_NUM; idx++) {
		i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen,
			i4BytesWritten,
			"===BSSID[%d] Related Counters===\n", idx);
		i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen,
			i4BytesWritten,
			"\tBA Miss Cnt=%llu\n",
			prMibStats->au4BaMissedCnt[idx]);
		i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen,
			i4BytesWritten,
			"\tRTS Tx Cnt=%llu\n",
			prMibStats->au4RtsTxCnt[idx]);
		i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen,
			i4BytesWritten,
			"\tFrame Retry Cnt=%llu\n",
			prMibStats->au4FrameRetryCnt[idx]);
		i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen,
			i4BytesWritten,
			"\tFrame Retry >2 Cnt=%llu\n",
			prMibStats->au4FrameRetry2Cnt[idx]);
		i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen,
			i4BytesWritten,
			"\tFrame Retry >3 Cnt=%llu\n",
			prMibStats->au4FrameRetry3Cnt[idx]);
		i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen,
			i4BytesWritten,
			"\tRTS Retry Cnt=%llu\n",
			prMibStats->au4RtsRetryCnt[idx]);
		i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen,
			i4BytesWritten,
			"\tAck Failed Cnt=%llu\n",
			prMibStats->au4AckFailedCnt[idx]);
		i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen,
			i4BytesWritten,
			"\tTxOk=%llu, TxData=%llu, TxByte=%llu\n",
			prMibStats->au4TxCnt[idx],
			prMibStats->au4TxData[idx],
			prMibStats->au4TxByte[idx]);
		i4BytesWritten = SHOW_DBGLOG(pcCommand, i4TotalLen,
			i4BytesWritten,
			"\tRxOk=%llu, RxData=%llu, RxByte=%llu\n",
			prMibStats->au4RxOk[idx],
			prMibStats->au4RxData[idx],
			prMibStats->au4RxByte[idx]);
	}

	/* Delimiter insertion result */
	DBGLOG(HAL, DEBUG, "===Delimiter insertion result===\n");
	DBGLOG(HAL, DEBUG, "\tRange[0:1:2:3:4]=[%llu:%llu:%llu:%llu:%llu]\n",
		prMibStats->au4TxDdlmtRng[0],
		prMibStats->au4TxDdlmtRng[1],
		prMibStats->au4TxDdlmtRng[2],
		prMibStats->au4TxDdlmtRng[3],
		prMibStats->au4TxDdlmtRng[4]);

	/* Per-MBSS T/RX Counters */
	DBGLOG(HAL, DEBUG, "===MBSSID Related Counters===\n");
	for (idx = 0; idx < 16; idx++) {
		DBGLOG(HAL, DEBUG,
			"\tID[%d] TxOk=%llu TxByte=%llu RxOk=%llu RxByte=%llu\n",
			idx, prMibStats->au4MbssTxOk[idx],
			prMibStats->au4MbssTxByte[idx],
			prMibStats->au4MbssRxOk[idx],
			prMibStats->au4MbssRxByte[idx]);
	}

	kalMemFree(prParamMibInfo, VIR_MEM_TYPE,
		sizeof(struct PARAM_HW_MIB_INFO));

	return i4BytesWritten;
}

#else
static int priv_driver_get_mib_info_default(struct ADAPTER *prAdapter,
	uint32_t u4BandIdx,
	char *pcCommand,
	int32_t i4TotalLen)
{
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	struct PARAM_HW_MIB_INFO *prHwMibInfo;
	uint8_t i;
	uint32_t u4Per;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	struct RX_CTRL *prRxCtrl;

	DBGLOG(REQ, DEBUG, "Band index = %d\n", u4BandIdx);

	prRxCtrl = &prAdapter->rRxCtrl;

	prHwMibInfo = (struct PARAM_HW_MIB_INFO *)kalMemAlloc(
		sizeof(struct PARAM_HW_MIB_INFO), VIR_MEM_TYPE);
	if (!prHwMibInfo)
		return -1;

	prHwMibInfo->u4Index = u4BandIdx;

	rStatus = kalIoctl(prAdapter->prGlueInfo, wlanoidQueryMibInfo, prHwMibInfo,
			   sizeof(struct PARAM_HW_MIB_INFO), &u4BufLen);

	DBGLOG(REQ, LOUD, "rStatus %u\n", rStatus);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		kalMemFree(prHwMibInfo, VIR_MEM_TYPE,
			   sizeof(struct PARAM_HW_MIB_INFO));
		return -1;
	}

	if (prHwMibInfo->u4Index < 2) {
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "%s",
			"\n\nmib state:\n");
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"Dump MIB info of IDX         = %d\n",
			prHwMibInfo->u4Index);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%s", "===Rx Related Counters===\n");
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tRx with CRC=%d\n",
			prHwMibInfo->rHwMibCnt.u4RxFcsErrCnt);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx drop due to out of resource=%d\n",
			prHwMibInfo->rHwMibCnt.u4RxFifoFullCnt);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tRx Mpdu=%d\n",
			prHwMibInfo->rHwMibCnt.u4RxMpduCnt);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tRx AMpdu=%d\n",
			prHwMibInfo->rHwMibCnt.u4RxAMPDUCnt);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tRx PF Drop=%d\n",
			prHwMibInfo->rHwMibCnt.u4PFDropCnt);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx Len Mismatch=%d\n",
			prHwMibInfo->rHwMibCnt.u4RxLenMismatchCnt);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx data indicate total=%llu\n",
			RX_GET_CNT(prRxCtrl, RX_DATA_INDICATION_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx data retain total=%llu\n",
			RX_GET_CNT(prRxCtrl, RX_DATA_RETAINED_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx drop by SW total=%llu\n",
			RX_GET_CNT(prRxCtrl, RX_DROP_TOTAL_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tRx reorder miss=%llu\n",
			RX_GET_CNT(prRxCtrl, RX_DATA_REORDER_MISS_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx reorder within=%llu\n",
			RX_GET_CNT(prRxCtrl, RX_DATA_REORDER_WITHIN_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx reorder ahead=%llu\n",
			RX_GET_CNT(prRxCtrl, RX_DATA_REORDER_AHEAD_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx reorder behind=%llu\n", RX_GET_CNT(prRxCtrl,
			RX_DATA_REORDER_BEHIND_COUNT));

		do {
			uint32_t u4AmsduCntx100 = 0;

			if (RX_GET_CNT(prRxCtrl, RX_DATA_AMSDU_COUNT))
				u4AmsduCntx100 =
					(uint32_t)div64_u64(RX_GET_CNT(prRxCtrl,
					    RX_DATA_MSDU_IN_AMSDU_COUNT) * 100,
					    RX_GET_CNT(prRxCtrl,
					    RX_DATA_AMSDU_COUNT));

			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\tRx avg MSDU in AMSDU=%1d.%02d\n",
				u4AmsduCntx100 / 100, u4AmsduCntx100 % 100);
		} while (FALSE);

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx total MSDU in AMSDU=%llu\n", RX_GET_CNT(prRxCtrl,
			RX_DATA_MSDU_IN_AMSDU_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx AMSDU=%llu\n", RX_GET_CNT(prRxCtrl,
			RX_DATA_AMSDU_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tRx AMSDU miss=%llu\n",
			RX_GET_CNT(prRxCtrl, RX_DATA_AMSDU_MISS_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx no StaRec drop=%llu\n",
			RX_GET_CNT(prRxCtrl, RX_NO_STA_DROP_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx inactive BSS drop=%llu\n",
			RX_GET_CNT(prRxCtrl, RX_INACTIVE_BSS_DROP_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx HS20 drop=%llu\n",
			RX_GET_CNT(prRxCtrl, RX_HS20_DROP_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx low SwRfb drop=%llu\n", RX_GET_CNT(prRxCtrl,
			RX_LESS_SW_RFB_DROP_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx dupicate drop=%llu\n",
			RX_GET_CNT(prRxCtrl, RX_DUPICATE_DROP_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tRx MIC err drop=%llu\n",
			RX_GET_CNT(prRxCtrl, RX_MIC_ERROR_DROP_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tRx BAR handle=%llu\n",
			RX_GET_CNT(prRxCtrl, RX_BAR_DROP_COUNT));
#if CFG_SUPPORT_BAR_DELAY_INDICATION
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tRx BAR delayed=%llu\n",
			RX_GET_CNT(prRxCtrl, RX_BAR_DELAY_COUNT));
#endif /* CFG_SUPPORT_BAR_DELAY_INDICATION */
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx non-interest drop=%llu\n", RX_GET_CNT(prRxCtrl,
			RX_NO_INTEREST_DROP_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx type err drop=%llu\n",
			RX_GET_CNT(prRxCtrl, RX_TYPE_ERR_DROP_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx pointer err drop=%llu\n",
			RX_GET_CNT(prRxCtrl, RX_POINTER_ERR_DROP_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tRx class err drop=%llu\n", RX_GET_CNT(prRxCtrl,
			RX_CLASS_ERR_DROP_COUNT));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%s", "===Phy/Timing Related Counters===\n");
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tChannelIdleCnt=%d\n",
			prHwMibInfo->rHwMibCnt.u4ChannelIdleCnt);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tCCA_NAV_Tx_Time=%d\n",
			prHwMibInfo->rHwMibCnt.u4CcaNavTx);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tRx_MDRDY_CNT=%d\n",
			prHwMibInfo->rHwMibCnt.u4MdrdyCnt);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tCCK_MDRDY=%d, OFDM_MDRDY=0x%x, OFDM_GREEN_MDRDY=0x%x\n",
			prHwMibInfo->rHwMibCnt.u4CCKMdrdyCnt,
			prHwMibInfo->rHwMibCnt.u4OFDMLGMixMdrdy,
			prHwMibInfo->rHwMibCnt.u4OFDMGreenMdrdy);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tPrim CCA Time=%d\n",
			prHwMibInfo->rHwMibCnt.u4PCcaTime);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tSec CCA Time=%d\n",
			prHwMibInfo->rHwMibCnt.u4SCcaTime);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tPrim ED Time=%d\n",
			prHwMibInfo->rHwMibCnt.u4PEDTime);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "%s",
			"===Tx Related Counters(Generic)===\n");
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tBeaconTxCnt=%d\n",
			prHwMibInfo->rHwMibCnt.u4BeaconTxCnt);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tTx 40MHz Cnt=%d\n",
			prHwMibInfo->rHwMib2Cnt.u4Tx40MHzCnt);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tTx 80MHz Cnt=%d\n",
			prHwMibInfo->rHwMib2Cnt.u4Tx80MHzCnt);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tTx 160MHz Cnt=%d\n",
			prHwMibInfo->rHwMib2Cnt.u4Tx160MHzCnt);
		for (i = 0; i < BSSID_NUM; i++) {
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\t===BSSID[%d] Related Counters===\n", i);
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\tBA Miss Cnt=%d\n",
				prHwMibInfo->rHwMibCnt.au4BaMissedCnt[i]);
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\tRTS Tx Cnt=%d\n",
				prHwMibInfo->rHwMibCnt.au4RtsTxCnt[i]);
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\tFrame Retry Cnt=%d\n",
				prHwMibInfo->rHwMibCnt.au4FrameRetryCnt[i]);
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\tFrame Retry 2 Cnt=%d\n",
				prHwMibInfo->rHwMibCnt.au4FrameRetry2Cnt[i]);
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\tRTS Retry Cnt=%d\n",
				prHwMibInfo->rHwMibCnt.au4RtsRetryCnt[i]);
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\tAck Failed Cnt=%d\n",
				prHwMibInfo->rHwMibCnt.au4AckFailedCnt[i]);
		}

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%s", "===AMPDU Related Counters===\n");
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tTx AMPDU_Pkt_Cnt=%d\n",
			prHwMibInfo->rHwTxAmpduMts.u2TxAmpduCnt);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tTx AMPDU_MPDU_Pkt_Cnt=%d\n",
			prHwMibInfo->rHwTxAmpduMts.u4TxSfCnt);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\tAMPDU SuccessCnt=%d\n",
			prHwMibInfo->rHwTxAmpduMts.u4TxAckSfCnt);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tAMPDU Tx success      = %d\n",
			prHwMibInfo->rHwTxAmpduMts.u4TxAckSfCnt);

		u4Per = prHwMibInfo->rHwTxAmpduMts.u4TxSfCnt == 0 ? 0 :
			(1000 * (prHwMibInfo->rHwTxAmpduMts.u4TxSfCnt -
			prHwMibInfo->rHwTxAmpduMts.u4TxAckSfCnt)) /
			prHwMibInfo->rHwTxAmpduMts.u4TxSfCnt;
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tAMPDU Tx fail count   = %d, PER=%d.%1d%%\n",
			prHwMibInfo->rHwTxAmpduMts.u4TxSfCnt -
			prHwMibInfo->rHwTxAmpduMts.u4TxAckSfCnt,
			u4Per/10, u4Per%10);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "%s", "\tTx Agg\n");
#if (CFG_SUPPORT_802_11AX == 1)
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%s", "\tRange:  1    2~9   10~18    19~27   ");
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%s", "28~36    37~45    46~54    55~78\n");
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\t\t%d \t%d \t%d \t%d \t%d \t%d \t%d \t%d\n",
			prHwMibInfo->rHwTxAmpduMts.u2TxRange1AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange2AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange3AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange4AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange5AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange6AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange7AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange8AmpduCnt);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%s", "\tRange: 79~102 103~126 127~150 151~174 ");
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%s", "174~198 199~222 223~246 247~255\n");
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\t\t%d \t%d \t%d \t%d \t%d \t%d \t%d \t%d\n",
			prHwMibInfo->rHwTxAmpduMts.u2TxRange9AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange10AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange11AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange12AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange13AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange14AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange15AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange16AmpduCnt);
#else
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "%s",
			"\tRange:  1    2~5   6~15    16~22   23~33    34~49    50~57    58~64\n"
			);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\t\t%d \t%d \t%d \t%d \t%d \t%d \t%d \t%d\n",
			prHwMibInfo->rHwTxAmpduMts.u2TxRange1AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange2AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange3AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange4AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange5AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange6AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange7AmpduCnt,
			prHwMibInfo->rHwTxAmpduMts.u2TxRange8AmpduCnt);
#endif
	} else
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "%s",
					     "\nClear All Statistics\n");

	DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);

	kalMemFree(prHwMibInfo, VIR_MEM_TYPE, sizeof(struct PARAM_HW_MIB_INFO));

	nicRxClearStatistics(prAdapter);

	return i4BytesWritten;
}
#endif

int priv_driver_get_mib_info(struct net_device *prNetDev,
				    char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	struct CHIP_DBG_OPS *prDbgOps;
	int32_t u4Ret = 0;
	uint32_t u4BandIdx = 0;

	DBGLOG(REQ, DEBUG, "\n");

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prDbgOps = prGlueInfo->prAdapter->chip_info->prDebugOps;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc == 1)
		u4BandIdx = 0;
	else if (i4Argc >= 2)
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4BandIdx);

	if (u4BandIdx >= ENUM_BAND_NUM)
		return -1;

#ifdef CFG_SUPPORT_UNIFIED_COMMAND
	return priv_driver_get_mib_info_uni(
		prGlueInfo->prAdapter, u4BandIdx, pcCommand, i4TotalLen);
#else
	return priv_driver_get_mib_info_default(
		prGlueInfo->prAdapter, u4BandIdx, pcCommand, i4TotalLen);
#endif
}

int priv_driver_set_fw_log(struct net_device *prNetDev,
				  char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4McuDest = 0;
	uint32_t u4LogType = 0;
	struct CMD_FW_LOG_2_HOST_CTRL *prFwLog2HostCtrl;
	uint32_t u4Ret = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(RSN, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	DBGLOG(RSN, INFO, "MT6632 : priv_driver_set_fw_log\n");

	prFwLog2HostCtrl = (struct CMD_FW_LOG_2_HOST_CTRL *)kalMemAlloc(
			sizeof(struct CMD_FW_LOG_2_HOST_CTRL), VIR_MEM_TYPE);
	if (!prFwLog2HostCtrl)
		return -1;

	if (i4Argc == 3) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4McuDest);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse u4McuDest error u4Ret=%d\n",
			       u4Ret);

		u4Ret = kalkStrtou32(apcArgv[2], 0, &u4LogType);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse u4LogType error u4Ret=%d\n",
			       u4Ret);

		prFwLog2HostCtrl->ucMcuDest = (uint8_t)u4McuDest;
		prFwLog2HostCtrl->ucFwLog2HostCtrl = (uint8_t)u4LogType;

		rStatus = kalIoctl(prGlueInfo, wlanoidSetFwLog2Host,
				   prFwLog2HostCtrl,
				   sizeof(struct CMD_FW_LOG_2_HOST_CTRL),
				   &u4BufLen);

		DBGLOG(REQ, DEBUG, "command result is %s (%d %d)\n",
		       pcCommand, u4McuDest, u4LogType);
		DBGLOG(REQ, LOUD, "rStatus %u\n", rStatus);

		if (rStatus != WLAN_STATUS_SUCCESS) {
			kalMemFree(prFwLog2HostCtrl, VIR_MEM_TYPE,
				   sizeof(struct CMD_FW_LOG_2_HOST_CTRL));
			return -1;
		}
	} else {
		DBGLOG(REQ, ERROR, "argc %i is not equal to 3 or 4\n", i4Argc);
		i4BytesWritten = -1;
	}

	kalMemFree(prFwLog2HostCtrl, VIR_MEM_TYPE,
		   sizeof(struct CMD_FW_LOG_2_HOST_CTRL));
	return i4BytesWritten;
}
#endif

#ifdef CFG_SUPPORT_UNIFIED_COMMAND
int priv_driver_phy_ctrl(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0, u4Parse = 0;
	uint8_t uParse = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret;
	struct UNI_CMD_PHY_CTRL_LIST_DUMP *prPhyCtrlList;
	struct UNI_CMD_PHY_LIST_DUMP_CR rDumpList = {0};

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc != 4)
		return 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	prPhyCtrlList = kalMemAlloc(
		(sizeof(struct UNI_CMD_PHY_CTRL_LIST_DUMP) +
		sizeof(struct UNI_CMD_PHY_LIST_DUMP_CR)),
		VIR_MEM_TYPE);

	if (!prPhyCtrlList)
		return 0;

	u4Ret = kalkStrtou8(apcArgv[1], 0, &uParse);
	prPhyCtrlList->ucAction = uParse;
	u4Ret = kalkStrtou8(apcArgv[2], 0, &uParse);
	rDumpList.u2Tag = (uint16_t)uParse;
	u4Ret = kalkStrtou32(apcArgv[3], 0, &u4Parse);
	rDumpList.u4Stamp = u4Parse;

	memcpy(prPhyCtrlList->aucTlvBuffer, &rDumpList,
		sizeof(struct UNI_CMD_PHY_LIST_DUMP_CR));

	DBGLOG(REQ, TRACE, "ucAction[%d]u2Tag[%d]u4Stamp[%d]\n",
		prPhyCtrlList->ucAction,
		rDumpList.u2Tag,
		rDumpList.u4Stamp);

	rStatus = kalIoctl(prGlueInfo, wlanoidSetPhyCtrl,
				prPhyCtrlList,
				(sizeof(struct UNI_CMD_PHY_CTRL_LIST_DUMP) +
				sizeof(struct UNI_CMD_PHY_LIST_DUMP_CR)),
				&u4BufLen);

	kalMemFree(prPhyCtrlList, VIR_MEM_TYPE,
			(sizeof(struct UNI_CMD_PHY_CTRL_LIST_DUMP) +
			sizeof(struct UNI_CMD_PHY_LIST_DUMP_CR)));

	return 1;

}				/* priv_driver_get_phycr */
#endif

int priv_driver_get_mcr(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret;
	int32_t i4ArgNum = 2;
	struct CMD_ACCESS_REG rCmdAccessReg;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= i4ArgNum) {
		rCmdAccessReg.u4Address = 0;
		u4Ret = kalkStrtou32(apcArgv[1], 0, &(rCmdAccessReg.u4Address));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse get_mcr error (Address) u4Ret=%d\n",
			       u4Ret);

		/* rCmdAccessReg.u4Address = kalStrtoul(apcArgv[1], NULL, 0); */
		rCmdAccessReg.u4Data = 0;

		DBGLOG(REQ, LOUD, "address is %x\n", rCmdAccessReg.u4Address);

		rStatus = kalIoctl(prGlueInfo, wlanoidQueryMcrRead,
				   &rCmdAccessReg, sizeof(rCmdAccessReg),
				   &u4BufLen);

		DBGLOG(REQ, LOUD, "rStatus %u\n", rStatus);
		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;

		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "0x%08x",
					  (unsigned int)rCmdAccessReg.u4Data);
		DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);
	}

	return i4BytesWritten;

}				/* priv_driver_get_mcr */

#if (CFG_SUPPORT_TSF_SYNC == 1)
int priv_driver_get_tsf_value(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	int32_t i4BytesWritten = 0;
	uint32_t u4BufLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t status = 0;
	struct CMD_TSF_SYNC rTsfSync;
	uint8_t ucBssIdx = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc != 2) {
		DBGLOG(REQ, ERROR, "argc(%d) is error\n", i4Argc);
		return -1;
	}

	status = kalkStrtou8(apcArgv[1], 0, &ucBssIdx);
	if (status) {
		DBGLOG(REQ, ERROR, "parse ucBssIdx error u4Ret=%d\n", status);
		return -1;
	}

	if (ucBssIdx >= MAX_BSSID_NUM) {
		DBGLOG(REQ, ERROR, "invalid bss index %d\n", ucBssIdx);
		return -1;
	}

	/* get the tsf value and to pull the tsf gpio */
	kalMemZero(&rTsfSync, sizeof(struct CMD_TSF_SYNC));
	rTsfSync.ucCmdVer = 0;
	rTsfSync.u2CmdLen = sizeof(struct CMD_TSF_SYNC);
	rTsfSync.fgIsLatch = 1;
	rTsfSync.ucBssIndex = ucBssIdx;
	rStatus = kalIoctl(prGlueInfo, wlanoidLatchTSF, &rTsfSync,
		sizeof(rTsfSync), &u4BufLen);
	if (rStatus != WLAN_STATUS_SUCCESS)
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "Fail");
	else {
		DBGLOG(REQ, DEBUG, "tsfvaluse: %llu\n", rTsfSync.u8TsfValue);
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "%llu",
			rTsfSync.u8TsfValue);
	}

	/* get the tsf value and to release the tsf gpio */
	kalMemZero(&rTsfSync, sizeof(struct CMD_TSF_SYNC));
	rTsfSync.ucCmdVer = 0;
	rTsfSync.u2CmdLen = sizeof(struct CMD_TSF_SYNC);
	rTsfSync.fgIsLatch = 0;
	rStatus = kalIoctl(prGlueInfo, wlanoidLatchTSF, &rTsfSync,
		sizeof(rTsfSync), &u4BufLen);
	if (rStatus != WLAN_STATUS_SUCCESS)
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "Fail");
	else
		DBGLOG(REQ, DEBUG, "tsfvaluse: %llu\n", rTsfSync.u8TsfValue);

	return i4BytesWritten;
}
#endif

int priv_driver_set_mcr(struct net_device *prNetDev, char *pcCommand,
			int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret;
	int32_t i4ArgNum = 3;
	struct CMD_ACCESS_REG rCmdAccessReg;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);
	kalMemSet(&rCmdAccessReg, 0, sizeof(rCmdAccessReg));

	if (i4Argc >= i4ArgNum) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &(rCmdAccessReg.u4Address));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse get_mcr error (Address) u4Ret=%d\n",
			       u4Ret);

		u4Ret = kalkStrtou32(apcArgv[2], 0, &(rCmdAccessReg.u4Data));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse get_mcr error (Data) u4Ret=%d\n", u4Ret);

		/* rCmdAccessReg.u4Address = kalStrtoul(apcArgv[1], NULL, 0); */
		/* rCmdAccessReg.u4Data = kalStrtoul(apcArgv[2], NULL, 0); */

		rStatus = kalIoctl(prGlueInfo, wlanoidSetMcrWrite,
				   &rCmdAccessReg, sizeof(rCmdAccessReg),
				   &u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;

	}

	return i4BytesWritten;

}

#if CFG_SUPPORT_WIFI_POWER_METRICS
int priv_driver_set_pwr_met(struct net_device *prNetDev, char *pcCommand,
			int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret;
	int32_t i4ArgNum = 3;
	struct CMD_POWER_METRICS_INFO_T rCmdPowerMetrics;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	kalMemSet(&rCmdPowerMetrics, 0, sizeof(rCmdPowerMetrics));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= i4ArgNum) {
		u4Ret =
			kalkStrtou32(apcArgv[1], 0,
				&(rCmdPowerMetrics.u4Enable));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse pwr_met error (Enable) u4Ret=%d\n",
			       u4Ret);

		u4Ret =
			kalkStrtou32(apcArgv[2], 0,
				&(rCmdPowerMetrics.u4Value));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse pwr_met error (Value) u4Ret=%d\n", u4Ret);

		rStatus = kalIoctl(prGlueInfo, wlanoidSetPowerMetrics,
				   &rCmdPowerMetrics, sizeof(rCmdPowerMetrics),
				   &u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;

	}

	return i4BytesWritten;
}
#endif

int priv_driver_set_atxop(struct net_device *prNetDev, char *pcCommand,
			int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int i4Ret;
	uint32_t u4Cmd = 0;
	uint32_t au4Param[32] = {0};
	struct CMD_ATXOP_CFG rCmdATXOPCfg;

	if ((prNetDev == NULL) || (pcCommand == NULL))
		return -1;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	i4Ret = kalkStrtou32(apcArgv[1], 0, &u4Cmd);
	if (i4Ret) {
		DBGLOG(REQ, LOUD,
		       "parse get_mcr error (Address) i4Ret=%d\n", i4Ret);
		rStatus = WLAN_STATUS_FAILURE;
		goto err;
	}

	i4Ret = kalkStrtou32(apcArgv[2], 0, &au4Param[0]);
	if (i4Ret) {
		DBGLOG(REQ, LOUD,
			"parse get_mcr error (Data) i4Ret=%d\n", i4Ret);
		rStatus = WLAN_STATUS_FAILURE;
		goto err;
	}

	i4Ret = kalkStrtou32(apcArgv[3], 0, &au4Param[1]);
	if (i4Ret) {
		DBGLOG(REQ, LOUD,
			"parse get_mcr error (Data) i4Ret=%d\n", i4Ret);
		rStatus = WLAN_STATUS_FAILURE;
		goto err;
	}

	i4Ret = kalkStrtou32(apcArgv[4], 0, &au4Param[2]);
	if (i4Ret) {
		DBGLOG(REQ, LOUD,
			"parse get_mcr error (Data) i4Ret=%d\n", i4Ret);
		rStatus = WLAN_STATUS_FAILURE;
		goto err;
	}

	rCmdATXOPCfg.u4Cmd = u4Cmd;

	memcpy(&rCmdATXOPCfg.au4Param[0], &au4Param[0],
		sizeof(uint32_t)*MAX_ATXOP_PARAM_NUM);

	rStatus = kalIoctl(prGlueInfo, wlanoidSetATXOP,
		   &rCmdATXOPCfg, sizeof(rCmdATXOPCfg),
			   &u4BufLen);
err:
	if (rStatus != WLAN_STATUS_SUCCESS)
		return -1;

	return i4BytesWritten;
}

int priv_driver_set_mdvt(struct net_device *prNetDev, char *pcCommand,
			int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret;
	int32_t i4ArgNum = 4;
	struct CMD_MDVT_CFG rCmdMdvtCfg;
#if (CFG_SUPPORT_WIFI_SYSDVT == 1)
	uint16_t u2ModuleNum;
	uint16_t u2ShowCmdIdList = 0xFF;  /* 0xFF=255 */
#endif

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	kalMemSet(&rCmdMdvtCfg, 0, sizeof(rCmdMdvtCfg));

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= i4ArgNum) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &(rCmdMdvtCfg.u4ModuleId));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse u4ModuleId error u4Ret=%d\n",
			       u4Ret);

		u4Ret = kalkStrtou32(apcArgv[2], 0, &(rCmdMdvtCfg.u4CaseId));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse u4CaseId error u4Ret=%d\n", u4Ret);

		u4Ret = kalkStrtou8(apcArgv[3], 0, &(rCmdMdvtCfg.ucCapId));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse ucCapId error u4Ret=%d\n", u4Ret);

#if (CFG_SUPPORT_WIFI_SYSDVT == 1)
		if (rCmdMdvtCfg.u4ModuleId == MDVT_MODULE_PH_TPUT)
			dvtSetupPhTput(prNetDev, rCmdMdvtCfg.u4CaseId);

		if (rCmdMdvtCfg.u4ModuleId == u2ShowCmdIdList) {
			for (u2ModuleNum = 0;
				u2ModuleNum < u4MdvtTableSize;
				u2ModuleNum++) {
				DBGLOG(REQ, DEBUG, "Module Name %s = %d\n",
				arMdvtModuleTable[u2ModuleNum].pucParserStr,
				arMdvtModuleTable[u2ModuleNum].eModuleId);
			}
		} else
#endif
		{
			rStatus = kalIoctl(prGlueInfo, wlanoidSetMdvt,
				   &rCmdMdvtCfg, sizeof(rCmdMdvtCfg),
				   &u4BufLen);

			if (rStatus != WLAN_STATUS_SUCCESS)
				return -1;
		}
	}

	return i4BytesWritten;
}

#if (CFG_SUPPORT_802_11BE_MLO == 1)
int priv_driver_dump_mld(struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int32_t u4Ret = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Index = MLD_GROUP_NONE;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= 2)
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Index);

	if (u4Ret)
		return -1;

	return mldDump(prGlueInfo->prAdapter, u4Index, pcCommand, i4TotalLen);
}

int priv_driver_dump_mld_bss(struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	if (!prGlueInfo->u4ReadyFlag)
		return i4BytesWritten;

	mldBssDump(prGlueInfo->prAdapter);

	return i4BytesWritten;
}

int priv_driver_dump_mld_sta(struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	if (!prGlueInfo->u4ReadyFlag)
		return i4BytesWritten;

	mldStarecDump(prGlueInfo->prAdapter);

	return i4BytesWritten;
}
int priv_driver_dump_eml(struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus;
	struct PARAM_EML_DEBUG_INFO rQueryEmlInfo;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	uint8_t ucLinkIdx = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo->u4ReadyFlag)
		return i4BytesWritten;

	kalMemZero(&rQueryEmlInfo, sizeof(rQueryEmlInfo));

	rStatus = kalIoctl(prGlueInfo, wlanoidQueryEmlInfo,
		&rQueryEmlInfo, sizeof(struct PARAM_EML_DEBUG_INFO),
		&u4BufLen);
	if (rStatus == WLAN_STATUS_SUCCESS) {
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "%s",
					     "\n\nEML Info:\n");

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"Transition Timeout(ms)	= %d\n",
			rQueryEmlInfo.u4TimeoutMs);

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"MLD STAREC Index	= %d\n",
			rQueryEmlInfo.u2StaRecMldIdx);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"EMLSR bitmap		= 0x%x\n",
			rQueryEmlInfo.ucEmlsrBitMap);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"Current State		= %d\n",
			rQueryEmlInfo.ucCurrentState);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"EML Negotiated		= %d\n",
			rQueryEmlInfo.ucEmlNegotiated);
		for (ucLinkIdx = 0; ucLinkIdx < 3; ucLinkIdx++) {
			if (rQueryEmlInfo.auMldLinkIdx[ucLinkIdx] != 0xff)
				i4BytesWritten += kalSnprintf(
					pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten,
					"LinkId to Band%d [%d]\n",
					ucLinkIdx,
					rQueryEmlInfo.auMldLinkIdx[ucLinkIdx]);
		}

	} else
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "%s",
					     "\n\nNo EML Info:\n");
	return i4BytesWritten;
}

#if (CFG_SUPPORT_MLC == 1)
int priv_driver_dump_mlc(struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus;
	struct PARAM_MLC_QUERY_INFO rQueryMlcInfo;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo->u4ReadyFlag)
		return i4BytesWritten;

	kalMemZero(&rQueryMlcInfo, sizeof(rQueryMlcInfo));

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidQueryMlcInfo,
		&rQueryMlcInfo, sizeof(struct PARAM_MLC_QUERY_INFO),
		&u4BufLen, ucBssIndex);
	if (rStatus == WLAN_STATUS_SUCCESS) {
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "%s",
					     "\n\nMLC Info:\n");

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"Available Plan Bmap	= 0x%x\n",
			rQueryMlcInfo.u4AvailablePlanBmap);

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"Current Plan		= %d\n",
			rQueryMlcInfo.ucCurrentPlan);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"Current User		= 0x%x\n",
			rQueryMlcInfo.ucCurrentUser);
	} else
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "%s",
					     "\n\nNo MLC Info:\n");
	return i4BytesWritten;
}
#endif /* CFG_SUPPORT_MLC */
#endif /* CFG_SUPPORT_802_11BE_MLO */

int priv_driver_get_bainfo(struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	uint8_t ucBaIdx = 0;
	struct ADAPTER *prAdapter = NULL;
	struct QUE_MGT *prQM = NULL;

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;
	prQM = &prAdapter->rQM;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

	i4BytesWritten += kalSnprintf(
		pcCommand + i4BytesWritten, i4TotalLen - i4BytesWritten,
		(prQM->ucRxBaCount ?
		"\n---------- Valid BA entry ----------\n" :
		"\n---------- NO valid BA entry ----------\n"));

	for (ucBaIdx = 0; ucBaIdx < CFG_NUM_OF_RX_BA_AGREEMENTS; ucBaIdx++) {
		struct RX_BA_ENTRY *prRxBaEntry = &prQM->arRxBaTable[ucBaIdx];

		if (prRxBaEntry && prRxBaEntry->fgIsValid) {
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"WlanIdx[%d] TID[%d]\n",
				secGetWlanIdxByStaIdx(prAdapter,
				prRxBaEntry->ucStaRecIdx),
				prRxBaEntry->ucTid);
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\t- Window start[%d]\n",
				prRxBaEntry->u2WinStart);
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\t- Window end[%d]\n",
				prRxBaEntry->u2WinEnd);
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\t- Window size[%d]\n",
				prRxBaEntry->u2WinSize);
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\t- BAR SSN[%d]\n",
				prRxBaEntry->u2BarSSN);
		}
	}
	return i4BytesWritten;
}

#if (CFG_SUPPORT_802_11BE_MLO == 1)
int priv_driver_preset_linkid(struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	uint32_t u4Param = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4BytesWritten = -1;
	uint32_t u4SetInfoLen = 0;
	uint32_t rStatus;
	struct GLUE_INFO *prGlueInfo = NULL;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(INIT, TRACE, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc >= 2) {
		DBGLOG(REQ, TRACE, "argc is %i, %s\n", i4Argc,
		       apcArgv[1]);
		i4BytesWritten = kalkStrtou32(apcArgv[1], 0, &u4Param);
		if (i4BytesWritten) {
			DBGLOG(REQ, ERROR, "parse u4Param error %d\n",
			       i4BytesWritten);
			i4BytesWritten = -1;
		} else {
			DBGLOG(INIT, TRACE, "set link id %d\n", u4Param);
			rStatus = kalIoctl(prGlueInfo,
				wlanoidPresetLinkId,
				&u4Param, sizeof(uint32_t),
				&u4SetInfoLen);

			if (rStatus != WLAN_STATUS_SUCCESS) {
				i4BytesWritten = -1;
				DBGLOG(INIT, ERROR,
				       "set link id fail 0x%x\n", rStatus);
			} else {
				DBGLOG(INIT, TRACE,
				       "set link id successed\n");
			}
		}
	} else {
		DBGLOG(REQ, ERROR, "set link id failed\n");
	}

	return i4BytesWritten;
}

int priv_driver_set_ml_probereq(struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0;
	int32_t i4BytesWritten = -1;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct PARAM_SCAN_REQUEST_ADV *prScanRequest;
	uint8_t aucMacAddr[MAC_ADDR_LEN] = {0};
	uint32_t u4BufLen, rStatus, u4Freq, u4PerSta, u4MldId;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(INIT, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	/* check if there is any pending scan/sched_scan not yet finished */
	if (prGlueInfo->prScanRequest != NULL) {
		DBGLOG(REQ, ERROR, "prGlueInfo->prScanRequest != NULL\n");
		return -EINVAL;
	}

	if (i4Argc >= 5) {
		struct BSS_DESC *prBssDesc;
		uint32_t u4SsidNum = 0;
		struct PARAM_SSID rSsid;

		DBGLOG(REQ, DEBUG, "argc %i, cmd [%s]\n", i4Argc, apcArgv[1]);
		wlanHwAddrToBin(apcArgv[1], &aucMacAddr[0]);

		i4BytesWritten = kalkStrtou32(apcArgv[2], 0, &u4Freq);
		if (i4BytesWritten) {
			DBGLOG(REQ, ERROR, "parse ucType error %d\n",
					i4BytesWritten);
			return -1;
		}
		i4BytesWritten = kalkStrtou32(apcArgv[3], 0, &u4PerSta);
		if (i4BytesWritten) {
			DBGLOG(REQ, ERROR, "parse ucType error %d\n",
					i4BytesWritten);
			return -1;
		}
		i4BytesWritten = kalkStrtou32(apcArgv[4], 0, &u4MldId);
		if (i4BytesWritten) {
			DBGLOG(REQ, ERROR, "parse ucType error %d\n",
					i4BytesWritten);
			return -1;
		}

		if (i4Argc >= 6) {
			u4SsidNum = 1;
			COPY_SSID(rSsid.aucSsid, rSsid.u4SsidLen,
				  apcArgv[5], strlen(apcArgv[5]));
		}

		prBssDesc = scanSearchBssDescByBssid(prAdapter, aucMacAddr);
		if (!prBssDesc) {
			DBGLOG(REQ, ERROR, "Can't find "MACSTR"\n",
					MAC2STR(aucMacAddr));
			return -1;
		}

		prScanRequest =	kalMemAlloc(
			sizeof(struct PARAM_SCAN_REQUEST_ADV), VIR_MEM_TYPE);

		if (prScanRequest == NULL) {
			DBGLOG(REQ, ERROR, "alloc scan request fail\n");
			return -ENOMEM;
		}
		kalMemZero(prScanRequest,
			   sizeof(struct PARAM_SCAN_REQUEST_ADV));
		prScanRequest->ucScanType = SCAN_TYPE_ACTIVE_SCAN;
		prScanRequest->u4IELength = mldFillScanIE(prAdapter,
			prBssDesc, prScanRequest->aucIEBuf,
			sizeof(prScanRequest->aucIEBuf), u4PerSta, u4MldId);
		prScanRequest->arChannel[0].ucChannelNum =
					nicFreq2ChannelNum(u4Freq * 1000);
		prScanRequest->ucBssidMatchCh[0] =
					nicFreq2ChannelNum(u4Freq * 1000);
		if (u4Freq >= 2412 && u4Freq <= 2484)
			prScanRequest->arChannel[0].eBand = BAND_2G4;
		else if (u4Freq >= 5180 && u4Freq <= 5900)
			prScanRequest->arChannel[0].eBand = BAND_5G;
#if (CFG_SUPPORT_WIFI_6G == 1)
		else if (u4Freq >= 5955 && u4Freq <= 7115)
			prScanRequest->arChannel[0].eBand = BAND_6G;
#endif
		prScanRequest->u4ChannelNum = 1;
		prScanRequest->ucBssIndex = wlanGetBssIdx(prNetDev);
		prScanRequest->ucScnFuncMask |= ENUM_SCN_USE_PADDING_AS_BSSID;
		prScanRequest->u4ScnFuncMaskExtend |= ENUM_SCN_ML_PROBE;
		prScanRequest->fgOobRnrParseEn = FALSE;
		COPY_MAC_ADDR(prScanRequest->aucExtBssid[0], aucMacAddr);
		kalMemSet(prScanRequest->ucBssidMatchSsidInd,
				CFG_SCAN_OOB_MAX_NUM,
				sizeof(prScanRequest->ucBssidMatchSsidInd));
		if (u4SsidNum) {
			prScanRequest->u4SsidNum = 1;
			kalMemCopy(prScanRequest->rSsid, &rSsid, sizeof(rSsid));
			prScanRequest->ucSSIDType =
				SCAN_REQ_SSID_SPECIFIED_ONLY;
			/* notify fw that bssid 0 match SSID 0 */
			prScanRequest->ucBssidMatchSsidInd[0] = 0;
		}

		rStatus = kalIoctl(prGlueInfo, wlanoidSetBssidListScanAdv,
			prScanRequest, sizeof(struct PARAM_SCAN_REQUEST_ADV),
			&u4BufLen);
		if (rStatus != WLAN_STATUS_SUCCESS) {
			DBGLOG(INIT, ERROR, "fail 0x%x\n", rStatus);
			return -1;
		}
	} else {
		DBGLOG(REQ, ERROR, "fail invalid data\n");
	}
	return i4BytesWritten;
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief This routine is called to set p2p GO mlo link number except
 *        the main link.
 *
 * \param[in] pcCommand Store ucMldBssLinkNum, which means the remaining
 *                      mlo link number except the main link.
 *
 */
/*----------------------------------------------------------------------------*/
int priv_driver_set_ml_bss_num(struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0;
	int32_t i4Ret = -1;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	struct MLD_BSS_INFO *prMldBssInfo = NULL;
	uint8_t ucBssIdx = 0;
	uint8_t ucRemainMldBssLinkNum;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	ucBssIdx = wlanGetBssIdx(prNetDev);
	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIdx);
	prMldBssInfo = mldBssGetByBss(prAdapter, prBssInfo);

	DBGLOG(INIT, DEBUG, "command is %s\n", pcCommand);

	if (i4Argc == 2) {
		DBGLOG(REQ, TRACE, "argc is %i, %s\n", i4Argc, apcArgv[1]);
		i4Ret = kalkStrtou8(apcArgv[1], 0, &ucRemainMldBssLinkNum);
		if (i4Ret) {
			DBGLOG(REQ, ERROR, "parse u4Param error %d\n", i4Ret);
			i4Ret = -1;
		} else {
			gucRemainMldBssLinkNum = ucRemainMldBssLinkNum;
			if (!mldIsMultiLinkEnabled(prAdapter,
				NETWORK_TYPE_P2P, FALSE) ||
			    !mldBssAllowReconfig(prAdapter, prMldBssInfo))
				gucRemainMldBssLinkNum = 0;
		}
	} else {
		DBGLOG(REQ, ERROR, "invalid data\n");
	}

	return i4Ret;
}

int priv_driver_get_ml_capa(struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0;
	int32_t i4BytesWritten = -1;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAd = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	struct MLD_BSS_INFO *prMldBssInfo = NULL;
	uint8_t ucBssIdx = 0;
	uint8_t ucCapa = 0;
	uint32_t u4Param = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAd = prGlueInfo->prAdapter;
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	ucBssIdx = wlanGetBssIdx(prNetDev);
	prBssInfo = GET_BSS_INFO_BY_INDEX(prAd, ucBssIdx);
	prMldBssInfo = mldBssGetByBss(prAd, prBssInfo);

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);

	if (i4Argc >= 2) {
		DBGLOG(REQ, TRACE, "argc is %i, %s\n", i4Argc,
		       apcArgv[1]);
		i4BytesWritten = kalkStrtou32(apcArgv[1], 0, &u4Param);
		if (i4BytesWritten) {
			DBGLOG(REQ, ERROR, "parse u4Param error %d\n",
			       i4BytesWritten);
			i4BytesWritten = -1;
		} else {
			/* u4Param: 1: p2p, 0: AP */
			if (mldIsMultiLinkEnabled(prAd,
				NETWORK_TYPE_P2P, !u4Param) &&
			    mldBssAllowReconfig(prAd, prMldBssInfo))
				ucCapa = 1;

			i4BytesWritten = kalSnprintf(
				pcCommand, i4TotalLen, "%d", ucCapa);

			DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);
		}
	} else {
		DBGLOG(REQ, ERROR, "get ml cap failed\n");
	}

	return i4BytesWritten;
}

#if (CFG_SUPPORT_802_11BE_T2LM_NEGO == 1)
int priv_driver_t2lm_request(struct net_device *prNetDev, char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int8_t *this_char = NULL;
	int32_t i4Argc = 0;
	int32_t i4Recv = 0;
	int32_t i4Ret = 0;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	uint8_t ucBssIndex = 0;
	uint8_t ucIdx = 0;
	uint8_t ucBand = 0;
	uint16_t au2BandLinkIdx[3] = {0};
	uint32_t au4ULTidBitmap[3] = {0};
	uint32_t au4DLTidBitmap[3] = {0};
	struct T2LM_INFO *prT2LMParams = NULL;
	struct STA_RECORD *prStaRec = NULL;
	struct MLD_STA_RECORD *prMldStaRec = NULL;
	uint16_t u2ValidLinks;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE) {
		i4Ret = -1;
		goto exit;
	}

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo) {
		i4Ret = -1;
		goto exit;
	}

	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char) {
		i4Ret = -1;
		goto exit;
	}
	this_char++;

	ucBssIndex = wlanGetBssIdx(prNetDev);
	if (!IS_BSS_INDEX_VALID(ucBssIndex)) {
		DBGLOG(REQ, ERROR, "Invalid ucBssIndex = %d\n", ucBssIndex);
		i4Ret = -1;
		goto exit;
	}

	prStaRec = aisGetStaRecOfAP(prAdapter, ucBssIndex);
	if (!prStaRec) {
		DBGLOG(REQ, ERROR, "prStaRec is NULL\n");
		i4Ret = -1;
		goto exit;

	}

	prMldStaRec = mldStarecGetByStarec(prAdapter, prStaRec);
	if (!prMldStaRec) {
		DBGLOG(REQ, ERROR, "prMldStaRec is NULL\n");
		i4Ret = -1;
		goto exit;

	}

	u2ValidLinks = mldStarecGetValidLinks(prAdapter, prMldStaRec);

	DBGLOG(REQ, INFO, "ucBssIndex = %d\n", ucBssIndex);

	prT2LMParams = (struct T2LM_INFO *)
		kalMemAlloc(sizeof(struct T2LM_INFO), VIR_MEM_TYPE);
	if (prT2LMParams == NULL) {
		DBGLOG(REQ, ERROR, "alloc memory fail\n");
		i4Ret = -1;
		goto exit;
	}

	kalMemZero(prT2LMParams, sizeof(struct T2LM_INFO));
	prT2LMParams->ucDirection = 2;
	prT2LMParams->ucDefaultLM = 0;
	prT2LMParams->ucLMSize = 1;
	prT2LMParams->ucLMIndicator = 255;

	i4Recv = sscanf(this_char,
		"%5hu-%02x-%02x-%5hu-%02x-%02x-%5hu-%02x-%02x-%10u-%10u",
		&au2BandLinkIdx[0],
		&au4ULTidBitmap[0],
		&au4DLTidBitmap[0],
		&au2BandLinkIdx[1],
		&au4ULTidBitmap[1],
		&au4DLTidBitmap[1],
		&au2BandLinkIdx[2],
		&au4ULTidBitmap[2],
		&au4DLTidBitmap[2],
		&prT2LMParams->u4SwitchDelayMs,
		&prT2LMParams->u4ExpectedDuration);
	if (i4Recv < 10) {
		DBGLOG(REQ, ERROR,
			"T2LM REQ CMD Number of PARAMETERS:[%d] is WRONG\n",
			i4Recv);
		i4Ret = -1;
		goto exit;
	}

	for (ucIdx = 0; ucIdx < MAX_NUM_T2LM_TIDS; ucIdx++) {
		for (ucBand = 0; ucBand < 3; ucBand++) {
			if (!(u2ValidLinks & BIT(au2BandLinkIdx[ucBand])))
				continue;

			if (au4ULTidBitmap[ucBand] & BIT(ucIdx))
				prT2LMParams->au2LMTid[ucIdx] |=
					BIT(au2BandLinkIdx[ucBand]);

			DBGLOG(REQ, LOUD,
				"Idx[%u] B[%u] ULBmap[0x%02x] Tid[0x%02x] VL[0x%02x] BNLK[%u]\n",
				ucIdx, ucBand,
				au4ULTidBitmap[ucBand],
				prT2LMParams->au2LMTid[ucIdx],
				u2ValidLinks,
				au2BandLinkIdx[ucBand]);
		}
	}

	prT2LMParams->u4SwitchDelayMs = 0;

	if (prT2LMParams->u4ExpectedDuration) {
		prT2LMParams->ucDurationPresent = 1;
		prT2LMParams->u4T2lmDurationMs =
			TU_TO_MSEC(prT2LMParams->u4ExpectedDuration) +
				2 * prAdapter->rWifiVar.u4T2LMMarginMs;
	}


	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSendT2LMRequest,
			prT2LMParams, sizeof(struct T2LM_INFO),
			&u4BufLen, ucBssIndex);
	DBGLOG(REQ, TRACE, "kalIoctlByBssIdx()=%u, prGlueInfo=%p, u4BufLen=%u",
		rStatus, prGlueInfo, u4BufLen);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%d)\r\n", rStatus);
		i4Ret = -1;
		goto exit;
	}
exit:
	if (prT2LMParams)
		kalMemFree(prT2LMParams, VIR_MEM_TYPE,
			sizeof(struct T2LM_INFO));

	return i4Ret;
}

int priv_driver_t2lm_teardown(struct net_device *prNetDev, char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0;
	int32_t i4Ret = 0;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	uint8_t ucBssIndex = 0;
	struct T2LM_INFO *prT2LMParams = NULL;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE) {
		i4Ret = -1;
		goto exit;
	}

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo) {
		i4Ret = -1;
		goto exit;
	}

	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	ucBssIndex = wlanGetBssIdx(prNetDev);
	if (!IS_BSS_INDEX_VALID(ucBssIndex)) {
		DBGLOG(REQ, ERROR, "Invalid ucBssIndex = %d\n", ucBssIndex);
		i4Ret = -1;
		goto exit;
	}

	DBGLOG(REQ, INFO, "ucBssIndex = %d\n", ucBssIndex);

	prT2LMParams = (struct T2LM_INFO *)
		kalMemAlloc(sizeof(struct T2LM_INFO), VIR_MEM_TYPE);
	if (prT2LMParams == NULL) {
		DBGLOG(REQ, ERROR, "alloc memory fail\n");
		i4Ret = -1;
		goto exit;
	}

	kalMemZero(prT2LMParams, sizeof(struct T2LM_INFO));

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSendT2LMTeardown,
			prT2LMParams, sizeof(struct T2LM_INFO),
			&u4BufLen, ucBssIndex);
	DBGLOG(REQ, TRACE, "kalIoctlByBssIdx()=%u, prGlueInfo=%p, u4BufLen=%u",
		rStatus, prGlueInfo, u4BufLen);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%d)\r\n", rStatus);
		i4Ret = -1;
		goto exit;
	}
exit:
	if (prT2LMParams)
		kalMemFree(prT2LMParams, VIR_MEM_TYPE,
			sizeof(struct T2LM_INFO));

	return i4Ret;
}
#endif /* CFG_SUPPORT_802_11BE_T2LM_NEGO */

#if CFG_ENABLE_WIFI_DIRECT
int priv_driver_get_ml_2nd_freq(struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0;
	int32_t i4BytesWritten = 0;
	uint32_t u4PreferFreq = 0, u4MainLinkFreq = 0, u4PeerFreq = 0;
	enum ENUM_BAND eMainLinkBand;
	u_int8_t fgIsApMode = FALSE;

	DBGLOG(REQ, TRACE, "[%s] command is %s\n", prNetDev->name, pcCommand);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;
	if (!prAdapter)
		return -1;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc < 2) {
		DBGLOG(REQ, LOUD, "Incorrect argc %i\n", i4Argc);
		return -1;
	}

	if (kalkStrtou32(apcArgv[1], 0, &u4MainLinkFreq) ||
	    kalkStrtou32(apcArgv[2], 0, &u4PeerFreq)) {
		DBGLOG(REQ, ERROR, "Integer format error\n");
		return -1;
	}

	fgIsApMode = prNetDev->ieee80211_ptr->iftype == NL80211_IFTYPE_AP ?
		TRUE : FALSE;
	eMainLinkBand = cnmGetBandByFreq(u4MainLinkFreq);

	if (eMainLinkBand == BAND_NULL) {
		DBGLOG(REQ, ERROR, "Invalid band\n");
		return -1;
	}

	p2pLinkGet2ndLinkFreq(prAdapter, fgIsApMode, eMainLinkBand,
			      u4MainLinkFreq, u4PeerFreq, &u4PreferFreq);

	i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "%d",
		u4PreferFreq);

	return i4BytesWritten;
}

int priv_driver_get_ml_prefer_freqlist(struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAd = NULL;
	struct BSS_INFO *bss = NULL;
	int32_t i4BytesWritten = 0;

	DBGLOG(REQ, TRACE, "command is %s\n", pcCommand);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAd = prGlueInfo->prAdapter;
	if (!prAd)
		return -1;

	bss = aisGetConnectedBssInfo(prGlueInfo->prAdapter);

	i4BytesWritten = kalSnprintf(
		pcCommand, i4TotalLen, "%d",
		(bss) ? nicChannelNum2Freq(
			bss->ucPrimaryChannel,
			bss->eBand) / 1000 : 0);

	DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);

	return i4BytesWritten;
}

#endif /* CFG_ENABLE_WIFI_DIRECT */
#endif

#if CFG_SUPPORT_QA_TOOL
int priv_driver_set_test_mode(struct net_device *prNetDev,
				     char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret;
	int32_t u4MagicKey = -1;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	u4Ret = kalkStrtou32(apcArgv[1], 0, &(u4MagicKey));
	if (u4Ret)
		DBGLOG(REQ, LOUD, "parse Magic Key error u4Ret=%d\n", u4Ret);

	DBGLOG(REQ, LOUD, "The Set Test Mode Magic Key is %d\n", u4MagicKey);

	if (u4MagicKey == PRIV_CMD_TEST_MAGIC_KEY) {
		rStatus = glSetRFTestMode(prGlueInfo, 1);
	} else if (u4MagicKey == 0) {
		rStatus = glSetRFTestMode(prGlueInfo, 0);
	}

	DBGLOG(REQ, LOUD, "rStatus %u\n", rStatus);

	if (rStatus != WLAN_STATUS_SUCCESS)
		return -1;

	return i4BytesWritten;

}				/* priv_driver_set_test_mode */

int priv_driver_get_test_mode(struct net_device *prNetDev,
				     char *pcCommand, int i4TotalLen)
{
	int32_t i4BytesWritten = 0;
	uint32_t ret = 0;

	if (!prNetDev)
		return i4BytesWritten;

	ret = glIsWifiInTestMode(prNetDev);

	if (ret == TRUE) {
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
						"Wifi In Test Mode\n");
	} else {
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
						"Wifi In Normal Mode\n");
	}

	return i4BytesWritten;

}				/* priv_driver_get_test_mode */

int priv_driver_set_test_cmd(struct net_device *prNetDev,
				    char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret;
	int32_t i4ArgNum = 3;
	struct PARAM_MTK_WIFI_TEST_STRUCT rRfATInfo;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= i4ArgNum) {
		rRfATInfo.u4FuncIndex = 0;
		u4Ret = kalkStrtou32(apcArgv[1], 0, &(rRfATInfo.u4FuncIndex));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "Parse Test CMD Index error u4Ret=%d\n", u4Ret);

		rRfATInfo.u4FuncData = 0;
		u4Ret = kalkStrtou32(apcArgv[2], 0, &(rRfATInfo.u4FuncData));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "Parse Test CMD Data error u4Ret=%d\n", u4Ret);

		DBGLOG(REQ, LOUD,
		       "Set Test CMD FuncIndex = %d, FuncData = %d\n",
		       rRfATInfo.u4FuncIndex, rRfATInfo.u4FuncData);

		rStatus = kalIoctl(prGlueInfo, wlanoidRftestSetAutoTest,
				   &rRfATInfo, sizeof(rRfATInfo), &u4BufLen);

		DBGLOG(REQ, LOUD, "rStatus %u\n", rStatus);
		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;
	}

	return i4BytesWritten;

}				/* priv_driver_set_test_cmd */

int priv_driver_get_test_result(struct net_device *prNetDev,
				       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret;
	uint32_t u4Data = 0;
	struct PARAM_MTK_WIFI_TEST_STRUCT rRfATInfo;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	rRfATInfo.u4FuncIndex = 0;
	u4Ret = kalkStrtou32(apcArgv[1], 0, &(rRfATInfo.u4FuncIndex));
	if (u4Ret)
		DBGLOG(REQ, LOUD,
		       "Parse Test CMD Index error u4Ret=%d\n", u4Ret);

	rRfATInfo.u4FuncData = 0;
	u4Ret = kalkStrtou32(apcArgv[2], 0, &(rRfATInfo.u4FuncData));
	if (u4Ret)
		DBGLOG(REQ, LOUD,
		       "Parse Test CMD Data error u4Ret=%d\n", u4Ret);

	DBGLOG(REQ, LOUD,
	       "Get Test CMD FuncIndex = %d, FuncData = %d\n",
	       rRfATInfo.u4FuncIndex, rRfATInfo.u4FuncData);

	rStatus = kalIoctl(prGlueInfo, wlanoidRftestQueryAutoTest,
			   &rRfATInfo, sizeof(rRfATInfo), &u4BufLen);

	DBGLOG(REQ, LOUD, "rStatus %u\n", rStatus);
	if (rStatus != WLAN_STATUS_SUCCESS)
		return -1;
	u4Data = (unsigned int)rRfATInfo.u4FuncData;
	i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
					"%d[0x%08x]", u4Data, u4Data);
	DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);

	return i4BytesWritten;

}				/* priv_driver_get_test_result */
#endif /* #CFG_SUPPORT_QA_TOOL */

#if (CFG_SUPPORT_RA_GEN == 1)
int32_t priv_driver_set_ra_debug_proc(struct net_device *prNetDev,
					char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int8_t *this_char = NULL;
	int32_t i4Recv = 0;
	uint32_t u4WCID = 0, u4DebugType = 0;
	uint32_t u4Id = 0xa0650000;
	struct PARAM_CUSTOM_SW_CTRL_STRUCT *prSwCtrlInfo;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		return -1;
	this_char++;

	DBGLOG(REQ, LOUD, "string = %s\n", this_char);

	i4Recv = sscanf(this_char, "%10u:%10u", &u4WCID, &u4DebugType);
	if (i4Recv < 0)
		return -1;

	prSwCtrlInfo =
		(struct PARAM_CUSTOM_SW_CTRL_STRUCT *)kalMemAlloc(
				sizeof(struct PARAM_CUSTOM_SW_CTRL_STRUCT),
				VIR_MEM_TYPE);
	if (!prSwCtrlInfo)
		return -1;

	if (i4Recv == 2) {
		prSwCtrlInfo->u4Id = u4Id;
		prSwCtrlInfo->u4Data = u4WCID |
					((u4DebugType & BITS(0, 15)) << 16);

		rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSetSwCtrlWrite,
				   prSwCtrlInfo,
				   sizeof(struct PARAM_CUSTOM_SW_CTRL_STRUCT),
				   &u4BufLen,
				   ucBssIndex);

		if (rStatus != WLAN_STATUS_SUCCESS) {
			kalMemFree(prSwCtrlInfo, VIR_MEM_TYPE,
				   sizeof(struct PARAM_CUSTOM_SW_CTRL_STRUCT));
			return -1;
		}

		DBGLOG(REQ, LOUD, "WlanIdx=%d\nDebugType=%d\nu4Data=0x%08x\n",
			u4WCID, u4DebugType, prSwCtrlInfo->u4Data);
	} else {
		DBGLOG(INIT, ERROR,
		       "iwpriv wlanXX driver RaDebug=[wlanIdx]:[debugType]\n");
	}

	kalMemFree(prSwCtrlInfo, VIR_MEM_TYPE,
		   sizeof(struct PARAM_CUSTOM_SW_CTRL_STRUCT));

	return i4BytesWritten;
}

int priv_driver_set_fixed_fallback(struct net_device *prNetDev,
				   char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	/* INT_32 u4Ret = 0; */
	uint32_t u4WCID = 0;
	uint32_t u4Mode = 0, u4Bw = 0, u4Mcs = 0, u4VhtNss = 0, u4Band = 0;
	uint32_t u4SGI = 0, u4Preamble = 0, u4STBC = 0, u4LDPC = 0, u4SpeEn = 0;
	int32_t i4Recv = 0;
	int8_t *this_char = NULL;
	uint32_t u4Id = 0xa0660000;
	uint32_t u4Data = 0x80000000;
	uint32_t u4Id2 = 0xa0600000;
	uint8_t u4Nsts = 1;
	u_int8_t fgStatus = TRUE;
	static uint8_t fgIsUseWCID = FALSE;
	struct PARAM_CUSTOM_SW_CTRL_STRUCT rSwCtrlInfo;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		return -1;
	this_char++;

	DBGLOG(REQ, LOUD, "string = %s\n", this_char);

	if (strnicmp(this_char, "auto", strlen("auto")) == 0) {
		i4Recv = 1;
	} else if (strnicmp(this_char, "UseWCID", strlen("UseWCID")) == 0) {
		i4Recv = 2;
		fgIsUseWCID = TRUE;
	} else if (strnicmp(this_char, "ApplyAll", strlen("ApplyAll")) == 0) {
		i4Recv = 3;
		fgIsUseWCID = FALSE;
	} else {
		i4Recv = sscanf(this_char,
				"%10u-%10u-%10u-%10u-%10u-%10u-%10u-%10u-%10u-%10u-%10u",
				&u4WCID, &u4Mode, &u4Bw, &u4Mcs,
				&u4VhtNss, &u4SGI, &u4Preamble, &u4STBC,
				&u4LDPC, &u4SpeEn, &u4Band);

		DBGLOG(REQ, LOUD, "u4WCID=%d\nu4Mode=%d\nu4Bw=%d\n",
		       u4WCID, u4Mode, u4Bw);
		DBGLOG(REQ, LOUD, "u4Mcs=%d\nu4VhtNss=%d\nu4SGI=%d\n",
		       u4Mcs, u4VhtNss, u4SGI);
		DBGLOG(REQ, LOUD, "u4Preamble=%d\nu4STBC=%d\n",
		       u4Preamble, u4STBC);
		DBGLOG(REQ, LOUD, "u4LDPC=%d\nu4SpeEn=%d\nu4Band=%d\n",
		       u4LDPC, u4SpeEn, u4Band);
		DBGLOG(REQ, LOUD, "fgIsUseWCID=%d\n\n",
		       fgIsUseWCID);
	}

	if (i4Recv == 1) {
		rSwCtrlInfo.u4Id = u4Id2;
		rSwCtrlInfo.u4Data = 0;

		rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSetSwCtrlWrite,
				   &rSwCtrlInfo, sizeof(rSwCtrlInfo),
				   &u4BufLen, ucBssIndex);

		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;
	} else if (i4Recv == 2 || i4Recv == 3) {
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
			"Update fgIsUseWCID %d\n", fgIsUseWCID);
	} else if (i4Recv == 11) {
		rSwCtrlInfo.u4Id = u4Id;
		rSwCtrlInfo.u4Data = u4Data;
		if (fgIsUseWCID && u4WCID < WTBL_SIZE &&
			prAdapter->rWifiVar.arWtbl[u4WCID].ucUsed) {
			rSwCtrlInfo.u4Id |= u4WCID;
			rSwCtrlInfo.u4Id |= BIT(8);
			i4BytesWritten = kalSnprintf(
				pcCommand, i4TotalLen,
				"Apply WCID %d\n", u4WCID);
		} else {
			i4BytesWritten = kalSnprintf(
				pcCommand, i4TotalLen, "Apply All\n");
		}

		if (u4SGI)
			rSwCtrlInfo.u4Data |= BIT(30);
		if (u4LDPC)
			rSwCtrlInfo.u4Data |= BIT(29);
		if (u4SpeEn)
			rSwCtrlInfo.u4Data |= BIT(28);
		if (u4Band)
			rSwCtrlInfo.u4Data |= BIT(25);
		if (u4STBC)
			rSwCtrlInfo.u4Data |= BIT(11);

		if (u4Bw <= 3)
			rSwCtrlInfo.u4Data |= ((u4Bw << 26) & BITS(26, 27));
		else {
			fgStatus = FALSE;
			DBGLOG(INIT, ERROR,
			       "Wrong BW! BW20=0, BW40=1, BW80=2,BW160=3\n");
		}
		if (u4Mode <= 4) {
			rSwCtrlInfo.u4Data |= ((u4Mode << 6) & BITS(6, 8));

			switch (u4Mode) {
			case 0:
				if (u4Mcs <= 3)
					rSwCtrlInfo.u4Data |= u4Mcs;
				else {
					fgStatus = FALSE;
					DBGLOG(INIT, ERROR,
					       "CCK mode but wrong MCS!\n");
				}

				if (u4Preamble)
					rSwCtrlInfo.u4Data |= BIT(2);
				else
					rSwCtrlInfo.u4Data &= ~BIT(2);
			break;
			case 1:
				switch (u4Mcs) {
				case 0:
					/* 6'b001011 */
					rSwCtrlInfo.u4Data |= 11;
					break;
				case 1:
					/* 6'b001111 */
					rSwCtrlInfo.u4Data |= 15;
					break;
				case 2:
					/* 6'b001010 */
					rSwCtrlInfo.u4Data |= 10;
					break;
				case 3:
					/* 6'b001110 */
					rSwCtrlInfo.u4Data |= 14;
					break;
				case 4:
					/* 6'b001001 */
					rSwCtrlInfo.u4Data |= 9;
					break;
				case 5:
					/* 6'b001101 */
					rSwCtrlInfo.u4Data |= 13;
					break;
				case 6:
					/* 6'b001000 */
					rSwCtrlInfo.u4Data |= 8;
					break;
				case 7:
					/* 6'b001100 */
					rSwCtrlInfo.u4Data |= 12;
					break;
				default:
					fgStatus = FALSE;
					DBGLOG(INIT, ERROR,
					       "OFDM mode but wrong MCS!\n");
				break;
				}
			break;
			case 2:
			case 3:
				if (u4Mcs <= 32)
					rSwCtrlInfo.u4Data |= u4Mcs;
				else {
					fgStatus = FALSE;
					DBGLOG(INIT, ERROR,
					       "HT mode but wrong MCS!\n");
				}

				if (u4Mcs != 32) {
					u4Nsts += (u4Mcs >> 3);
					if (u4STBC && (u4Nsts == 1))
						u4Nsts++;
				}
				break;
			case 4:
				if (u4Mcs <= 9)
					rSwCtrlInfo.u4Data |= u4Mcs;
				else {
				    fgStatus = FALSE;
				    DBGLOG(INIT, ERROR,
					"VHT mode but wrong MCS!\n");
				}
				if (u4STBC && (u4VhtNss == 1))
					u4Nsts++;
				else if (u4VhtNss >= 1 && u4VhtNss <= 8)
					u4Nsts = u4VhtNss;
			break;
			default:
				break;
			}
		} else {
			fgStatus = FALSE;
			DBGLOG(INIT, ERROR,
			       "Wrong TxMode! CCK=0, OFDM=1, HT=2, GF=3, VHT=4\n");
		}

		rSwCtrlInfo.u4Data |= (((u4Nsts - 1) << 9) & BITS(9, 10));

		if (fgStatus) {
			rStatus = kalIoctlByBssIdx(prGlueInfo,
					   wlanoidSetSwCtrlWrite,
					   &rSwCtrlInfo, sizeof(rSwCtrlInfo),
					   &u4BufLen, ucBssIndex);
		}

		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;
	} else {
		DBGLOG(INIT, ERROR, "iwpriv wlanXX driver FixedRate=Option\n");
		DBGLOG(INIT, ERROR,
		       "Option:[WCID]-[Mode]-[BW]-[MCS]-[VhtNss]-[SGI]-[Preamble]-[STBC]-[LDPC]-[SPE_EN]-[BAND]\n");
		DBGLOG(INIT, ERROR, "[WCID]Wireless Client ID\n");
		DBGLOG(INIT, ERROR, "[Mode]CCK=0, OFDM=1, HT=2, GF=3, VHT=4\n");
		DBGLOG(INIT, ERROR, "[BW]BW20=0, BW40=1, BW80=2,BW160=3\n");
		DBGLOG(INIT, ERROR,
		       "[MCS]CCK=0~3, OFDM=0~7, HT=0~32, VHT=0~9\n");
		DBGLOG(INIT, ERROR, "[VhtNss]VHT=1~4, Other=ignore\n");
		DBGLOG(INIT, ERROR, "[Preamble]Long=0, Other=Short\n");
		DBGLOG(INIT, ERROR, "[BAND]2G=0, Other=5G\n");
	}

	return i4BytesWritten;
}
#endif

#if (CFG_SUPPORT_TXPOWER_INFO == 1)
static int32_t priv_driver_dump_txpower_info(struct ADAPTER *prAdapter,
		char *pcCommand, int i4TotalLen,
		struct PARAM_TXPOWER_ALL_RATE_POWER_INFO_T *prTxPowerInfo,
		uint32_t u4DumpType)
{
	int32_t i4BytesWritten = 0;

	if (prTxPowerInfo->ucTxPowerCategory ==
	    TXPOWER_EVENT_SHOW_ALL_RATE_TXPOWER_INFO) {
		uint8_t ucTxPwrIdx = 0, ucTxPwrType = 0;
		uint16_t u2Idx = 0, u2IdxOffset = 0;

		char *rateStr = NULL;
		struct FRAME_POWER_CONFIG_INFO_T rRatePowerInfo;
		char *cckRateStr[MODULATION_SYSTEM_CCK_NUM] = {
			"1M", "2M", "5M", "11M"};
		char *ofdmRateStr[MODULATION_SYSTEM_OFDM_NUM] = {
			"6M", "9M", "12M", "18M", "24M", "36M", "48M", "54M" };
		char *ht40RateStr[MODULATION_SYSTEM_HT40_NUM] = {
			"M0", "M1", "M2", "M3", "M4", "M5", "M6",
			"M7", "M32" };
		char *allRateStr[MODULATION_SYSTEM_EHT_MCS_NUM] = {
			"M0", "M1", "M2", "M3", "M4", "M5", "M6", "M7",
			"M8", "M9", "M10", "M11", "M12", "M13", "M14", "M15"};

		uint8_t *pucStr = NULL;
		uint8_t *POWER_TYPE_STR[] = {
			"CCK", "OFDM", "HT20", "HT40",
			"VHT20", "VHT40", "VHT80",
			"VHT160", "HE26", "HE52", "HE106",
			"HE242", "HE484", "HE996", "HE996x2",
			"EHT26", "EHT52", "EHT106", "EHT242",
			"EHT484", "EHT996", "EHT996X2", "EHT996X4",
			"EHT26_52", "EHT26_106", "EHT484_242",
			"EHT996_484", "EHT996_484_242", "EHT996X2_484",
			"EHT_996X3", "EHT996X3_484"};
		uint8_t ucPwrIdxLen[] = {
			MODULATION_SYSTEM_CCK_NUM,
			MODULATION_SYSTEM_OFDM_NUM,
			MODULATION_SYSTEM_HT20_NUM,
			MODULATION_SYSTEM_HT40_NUM,
			MODULATION_SYSTEM_VHT20_NUM,
			MODULATION_SYSTEM_VHT40_NUM,
			MODULATION_SYSTEM_VHT80_NUM,
			MODULATION_SYSTEM_VHT160_NUM,
			MODULATION_SYSTEM_HE_26_MCS_NUM,
			MODULATION_SYSTEM_HE_52_MCS_NUM,
			MODULATION_SYSTEM_HE_106_MCS_NUM,
			MODULATION_SYSTEM_HE_242_MCS_NUM,
			MODULATION_SYSTEM_HE_484_MCS_NUM,
			MODULATION_SYSTEM_HE_996_MCS_NUM,
			MODULATION_SYSTEM_HE_996X2_MCS_NUM,
			MODULATION_SYSTEM_EHT_26_MCS_NUM,
			MODULATION_SYSTEM_EHT_52_MCS_NUM,
			MODULATION_SYSTEM_EHT_106_MCS_NUM,
			MODULATION_SYSTEM_EHT_242_MCS_NUM,
			MODULATION_SYSTEM_EHT_484_MCS_NUM,
			MODULATION_SYSTEM_EHT_996_MCS_NUM,
			MODULATION_SYSTEM_EHT_996X2_MCS_NUM,
			MODULATION_SYSTEM_EHT_996X4_MCS_NUM,
			MODULATION_SYSTEM_EHT_26_52_MCS_NUM,
			MODULATION_SYSTEM_EHT_26_106_MCS_NUM,
			MODULATION_SYSTEM_EHT_484_242_MCS_NUM,
			MODULATION_SYSTEM_EHT_996_484_MCS_NUM,
			MODULATION_SYSTEM_EHT_996_484_242_MCS_NUM,
			MODULATION_SYSTEM_EHT_996X2_484_MCS_NUM,
			MODULATION_SYSTEM_EHT_996X3_MCS_NUM,
			MODULATION_SYSTEM_EHT_996X3_484_MCS_NUM};

		uint8_t ucBandIdx;
		uint8_t ucFormat;

		if (ARRAY_SIZE(POWER_TYPE_STR) != ARRAY_SIZE(ucPwrIdxLen))
			return i4BytesWritten;

		ucBandIdx = prTxPowerInfo->ucBandIdx;
		ucFormat = prTxPowerInfo->u1Format;

		i4BytesWritten += kalScnprintf(pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten, "%s",
					"\n====== TX POWER INFO ======\n");
		i4BytesWritten += kalScnprintf(pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten,
					"DBDC Index: %d, Channel Band: %s\n",
					ucBandIdx,
					(prTxPowerInfo->ucChBand) ?
						("5G") : ("2G"));
		i4BytesWritten += kalScnprintf(pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten,
					"%s", "===========================\n");

		rRatePowerInfo =
			prTxPowerInfo->rRatePowerInfo;

		if (u4DumpType == 1) {
			/* EHT */
			i4BytesWritten += kalScnprintf(
				 pcCommand + i4BytesWritten,
				 i4TotalLen - i4BytesWritten,
				 "%17s", "");

			for (ucTxPwrIdx = 0;
			     ucTxPwrIdx < MODULATION_SYSTEM_EHT_MCS_NUM;
			     ucTxPwrIdx++) {
				i4BytesWritten += kalScnprintf(
					pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten,
					"%5s", allRateStr[ucTxPwrIdx]);
			}

			i4BytesWritten += kalScnprintf(
				 pcCommand + i4BytesWritten,
				 i4TotalLen - i4BytesWritten,
				 "\n");
		}

		for (ucTxPwrType = 0; ucTxPwrType < ARRAY_SIZE(POWER_TYPE_STR);
		     ucTxPwrType++) {

			pucStr = POWER_TYPE_STR[ucTxPwrType];

			if (u4DumpType == 0) {
				/* LG, HT, VHT, HE */
				if (kalStrnCmp(pucStr, "EHT", 3) == 0) {
					u2IdxOffset += ucPwrIdxLen[ucTxPwrType];
					continue;
				} else
					i4BytesWritten += kalScnprintf(
						pcCommand + i4BytesWritten,
						i4TotalLen - i4BytesWritten,
						"[%7s] > ", pucStr);
			} else if (u4DumpType == 1) {
				/* EHT */
				if (kalStrnCmp(pucStr, "EHT", 3) != 0) {
					u2IdxOffset += ucPwrIdxLen[ucTxPwrType];
					continue;
				} else
					i4BytesWritten += kalScnprintf(
						pcCommand + i4BytesWritten,
						i4TotalLen - i4BytesWritten,
						"[%14s] > ", pucStr);
			}

			for (ucTxPwrIdx = 0;
			     ucTxPwrIdx < ucPwrIdxLen[ucTxPwrType];
			     ucTxPwrIdx++) {
				/*Legcay format*/
				if (kalStrCmp(pucStr, "CCK") == 0)
					rateStr = cckRateStr[ucTxPwrIdx];
				else if (kalStrCmp(pucStr, "OFDM") == 0)
					rateStr = ofdmRateStr[ucTxPwrIdx];
				else if (kalStrCmp(pucStr, "HT20") == 0)
					rateStr = allRateStr[ucTxPwrIdx];
				else if (kalStrCmp(pucStr, "HT40") == 0)
					rateStr = ht40RateStr[ucTxPwrIdx];
				else if (kalStrnCmp(pucStr, "VHT", 3) == 0)
					rateStr = allRateStr[ucTxPwrIdx];
				/*HE format*/
				else if ((kalStrnCmp(pucStr, "HE", 2) == 0)
					&& (ucFormat == TXPOWER_FORMAT_HE))
					rateStr = allRateStr[ucTxPwrIdx];
				else if (kalStrnCmp(pucStr, "EHT", 3) == 0)
					rateStr = allRateStr[ucTxPwrIdx];
				else
					continue;

				u2Idx = ucTxPwrIdx + u2IdxOffset;

				if (u4DumpType == 0)
					i4BytesWritten += kalScnprintf(
					pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten,
					"%3s:%03d, ",
					rateStr,
					rRatePowerInfo.
					aicFramePowerConfig[u2Idx][ucBandIdx].
					icFramePowerDbm);
				else if (u4DumpType == 1)
					i4BytesWritten += kalScnprintf(
					pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten,
					"%03d, ",
					rRatePowerInfo.
					aicFramePowerConfig[u2Idx][ucBandIdx].
					icFramePowerDbm);
			}
			 i4BytesWritten += kalScnprintf(
				 pcCommand + i4BytesWritten,
				 i4TotalLen - i4BytesWritten,
				 "\n");

			u2IdxOffset += ucPwrIdxLen[ucTxPwrType];
		}

		i4BytesWritten += kalScnprintf(pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"[MAX][Bound]: 0x%02x (%03d)\n",
				prTxPowerInfo->icPwrMaxBnd,
				prTxPowerInfo->icPwrMaxBnd);

		i4BytesWritten += kalScnprintf(pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"[MIN][Bound]: 0x%02x (%03d)\n",
				prTxPowerInfo->icPwrMinBnd,
				prTxPowerInfo->icPwrMinBnd);
	}

	return i4BytesWritten;
}

int32_t priv_driver_get_txpower_info(struct net_device *prNetDev,
					char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0, u4Size = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int8_t *this_char = NULL;
	uint32_t u4ParamNum = 0;
	uint8_t ucParam = 0;
	uint8_t ucBandIdx = 0;
	struct PARAM_TXPOWER_ALL_RATE_POWER_INFO_T *prTxPowerInfo = NULL;
	uint32_t u4DumpType = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		return -1;
	this_char++;

	DBGLOG(REQ, DEBUG, "string = %s\n", this_char);

	u4ParamNum = sscanf(this_char, "%3hhu:%3hhu:%10u",
		&ucParam, &ucBandIdx, &u4DumpType);
	if ((u4ParamNum != 2) && (u4ParamNum != 3))
		return -1;
	DBGLOG(REQ, DEBUG, "ParamNum=%u,Param=%u,Band=%u,DumpType=%u\n",
		u4ParamNum, ucParam, ucBandIdx, u4DumpType);

	u4Size = sizeof(struct PARAM_TXPOWER_ALL_RATE_POWER_INFO_T);

	prTxPowerInfo =
		(struct PARAM_TXPOWER_ALL_RATE_POWER_INFO_T *)kalMemAlloc(
							u4Size, VIR_MEM_TYPE);
	if (!prTxPowerInfo)
		return -1;

	if (u4ParamNum >= TXPOWER_INFO_INPUT_ARG_NUM) {
		prTxPowerInfo->ucTxPowerCategory = ucParam;
		prTxPowerInfo->ucBandIdx = ucBandIdx;

		rStatus = kalIoctl(prGlueInfo, wlanoidQueryTxPowerInfo,
			prTxPowerInfo,
			sizeof(struct PARAM_TXPOWER_ALL_RATE_POWER_INFO_T),
			&u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS) {
			kalMemFree(prTxPowerInfo, VIR_MEM_TYPE,
			    sizeof(struct PARAM_TXPOWER_ALL_RATE_POWER_INFO_T));
			return -1;
		}

		i4BytesWritten = priv_driver_dump_txpower_info(prAdapter,
					pcCommand, i4TotalLen, prTxPowerInfo,
					u4DumpType);
	} else {
		DBGLOG(INIT, ERROR,
		       "[Error]iwpriv wlanXX driver TxPowerInfo=[Param]:[BandIdx]\n");
	}

	kalMemFree(prTxPowerInfo, VIR_MEM_TYPE,
		   sizeof(struct PARAM_TXPOWER_ALL_RATE_POWER_INFO_T));

	return i4BytesWritten;
}
#endif
int32_t priv_driver_txpower_man_set(struct net_device *prNetDev,
					char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0, u4Size = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int8_t *this_char = NULL;
	uint32_t u4ParamNum = 0;
	uint8_t ucPhyMode = 0;
	uint8_t ucTxRate = 0;
	uint8_t ucBw = 0;
	int8_t iTargetPwr = 0;
	struct PARAM_TXPOWER_BY_RATE_SET_T *prPwrCtl = NULL;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		return -1;
	this_char++;

	DBGLOG(REQ, DEBUG, "string = %s\n", this_char);

	u4ParamNum = sscanf(this_char, "%3hhu:%3hhu:%3hhu:%4hhd",
		&ucPhyMode, &ucTxRate, &ucBw, &iTargetPwr);
	if (u4ParamNum != 4)
		return -1;

	if (u4ParamNum != 4) {
		DBGLOG(REQ, WARN, "sscanf input fail\n");
		return -1;
	}

	DBGLOG(REQ, DEBUG, "ParamNum=%d,PhyMod=%d,Rate=%d,Bw=%d,Pwr=%d\n",
		u4ParamNum, ucPhyMode, ucTxRate, ucBw, iTargetPwr);

	u4Size = sizeof(struct PARAM_TXPOWER_BY_RATE_SET_T);

	prPwrCtl =
		(struct PARAM_TXPOWER_BY_RATE_SET_T *)kalMemAlloc(
							u4Size, VIR_MEM_TYPE);
	if (!prPwrCtl)
		return -1;

	if (u4ParamNum == TXPOWER_MAN_SET_INPUT_ARG_NUM) {
		prPwrCtl->u1PhyMode = ucPhyMode;
		prPwrCtl->u1TxRate = ucTxRate;
		prPwrCtl->u1BW = ucBw;
		prPwrCtl->i1TxPower = iTargetPwr;

		rStatus = kalIoctl(prGlueInfo, wlanoidSetTxPowerByRateManual,
			prPwrCtl, sizeof(struct PARAM_TXPOWER_BY_RATE_SET_T),
			&u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS) {
			kalMemFree(prPwrCtl, VIR_MEM_TYPE,
			    sizeof(struct PARAM_TXPOWER_BY_RATE_SET_T));
			return -1;
		}

	} else {
		DBGLOG(INIT, ERROR,
			"[Error]iwpriv wlanXX driver TxPwrManualSet=PhyMode:Rate:Bw:Pwr\n");
	}

	kalMemFree(prPwrCtl, VIR_MEM_TYPE,
		   sizeof(struct PARAM_TXPOWER_BY_RATE_SET_T));

	return i4BytesWritten;
}

int priv_driver_get_sta_stat(struct net_device *prNetDev,
				    char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0, u4Ret, u4StatGroup = 0xFFFFFFFF;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t aucMacAddr[MAC_ADDR_LEN] = {0};
	uint8_t ucWlanIndex = 0;
	uint8_t *pucMacAddr = NULL;
	struct PARAM_HW_WLAN_INFO *prHwWlanInfo = NULL;
	struct PARAM_GET_STA_STATISTICS *prQueryStaStatistics = NULL;
#if (CFG_SUPPORT_STAT_FW_WTBL == 1)
	struct PARAM_STAT_WTBL rQueryStatWtbl;
#endif /* CFG_SUPPORT_STAT_FW_WTBL */
	u_int8_t fgResetCnt = FALSE;
	u_int8_t fgRxCCSel = FALSE;
	u_int8_t fgSearchMacAddr = FALSE;
	struct BSS_INFO *prBssInfo = NULL;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

#if CFG_SUPPORT_LINK_QUALITY_MONITOR
	prAdapter->u4LastLinkQuality =
		kalGetTimeTick() -
		MSEC_TO_SYSTIME(SEC_TO_MSEC(CFG_LQ_MONITOR_FREQUENCY));
#endif

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIndex);

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= 4) {
		if (strnicmp(apcArgv[2], CMD_STAT_GROUP_SEL,
		    strlen(CMD_STAT_GROUP_SEL)) == 0) {
			u4Ret = kalkStrtou32(apcArgv[3], 0, &(u4StatGroup));

			if (u4Ret)
				DBGLOG(REQ, LOUD,
				       "parse get_sta_stat error (Group) u4Ret=%d\n",
				       u4Ret);
			if (u4StatGroup == 0)
				u4StatGroup = 0xFFFFFFFF;

			wlanHwAddrToBin(apcArgv[1], &aucMacAddr[0]);

			if (!wlanGetWlanIdxByAddress(prAdapter, &aucMacAddr[0],
						     &ucWlanIndex)) {
				DBGLOG(REQ, DEBUG,
				      "wlan index of "MACSTR" is not found!\n",
				      MAC2STR(aucMacAddr));
				goto out;
			}
		} else {
			goto out;
		}
	} else if (i4Argc >= 3) {
		if (strnicmp(apcArgv[1], CMD_STAT_GROUP_SEL,
		    strlen(CMD_STAT_GROUP_SEL)) == 0) {
			u4Ret = kalkStrtou32(apcArgv[2], 0, &(u4StatGroup));

			if (u4Ret)
				DBGLOG(REQ, LOUD,
				       "parse get_sta_stat error (Group) u4Ret=%d\n",
				       u4Ret);
			if (u4StatGroup == 0)
				u4StatGroup = 0xFFFFFFFF;

			if ((IS_BSS_AIS(prBssInfo) || IS_BSS_GC(prBssInfo)) &&
			    prBssInfo->prStaRecOfAP) {
				ucWlanIndex = prBssInfo->prStaRecOfAP
						->ucWlanIndex;
			} else if (!wlanGetFirstWlanIdxByBssIdx(prAdapter,
					ucBssIndex, &ucWlanIndex)) {
				DBGLOG(REQ, DEBUG,
				       "No connected peer found with bssIdx %u!\n",
				       ucBssIndex);
				goto out;
			}
		} else {
			if (strnicmp(apcArgv[1], CMD_STAT_RESET_CNT,
			    strlen(CMD_STAT_RESET_CNT)) == 0) {
				wlanHwAddrToBin(apcArgv[2], &aucMacAddr[0]);
				fgResetCnt = TRUE;
			} else if (strnicmp(apcArgv[2], CMD_STAT_RESET_CNT,
			    strlen(CMD_STAT_RESET_CNT)) == 0) {
				wlanHwAddrToBin(apcArgv[1], &aucMacAddr[0]);
				fgResetCnt = TRUE;
			} else {
				wlanHwAddrToBin(apcArgv[1], &aucMacAddr[0]);
				fgResetCnt = FALSE;
			}

			if (!wlanGetWlanIdxByAddress(prAdapter, &aucMacAddr[0],
						     &ucWlanIndex)) {
				DBGLOG(REQ, DEBUG,
				      "wlan index of "MACSTR" is not found!\n",
				      MAC2STR(aucMacAddr));
				goto out;
			}
		}
	} else {
		if (i4Argc == 1) {
			fgSearchMacAddr = TRUE;
		} else if (i4Argc == 2) {
			if (strnicmp(apcArgv[1], CMD_STAT_RESET_CNT,
			    strlen(CMD_STAT_RESET_CNT)) == 0) {
				fgResetCnt = TRUE;
				fgSearchMacAddr = TRUE;
			} else if (strnicmp(apcArgv[1], CMD_STAT_NOISE_SEL,
			    strlen(CMD_STAT_NOISE_SEL)) == 0) {
				fgRxCCSel = TRUE;
				fgSearchMacAddr = TRUE;
			} else {
				wlanHwAddrToBin(apcArgv[1], &aucMacAddr[0]);

				if (!wlanGetWlanIdxByAddress(prAdapter,
						&aucMacAddr[0], &ucWlanIndex)) {
					DBGLOG(REQ, DEBUG,
						"No connected peer found!\n");
					goto out;
				}
			}
		}

		if (fgSearchMacAddr) {
			/* Get AIS/GC AP address for no argument */
			if ((IS_BSS_AIS(prBssInfo) || IS_BSS_GC(prBssInfo)) &&
			    prBssInfo->prStaRecOfAP) {
				ucWlanIndex = prBssInfo->prStaRecOfAP
					->ucWlanIndex;
			/* GC/SAP should know peer MAC by wpa_cli list_sta or
			 * something else first.
			 */
			} else if (!wlanGetFirstWlanIdxByBssIdx(prAdapter,
						ucBssIndex, &ucWlanIndex)) {
				DBGLOG(REQ, DEBUG,
				       "No connected peer found with bssIdx %u!\n",
				       ucBssIndex);
				goto out;
			}
		}
	}

	prHwWlanInfo = (struct PARAM_HW_WLAN_INFO *)kalMemAlloc(
			sizeof(struct PARAM_HW_WLAN_INFO), VIR_MEM_TYPE);
	if (!prHwWlanInfo) {
		DBGLOG(REQ, ERROR,
			"Allocate prHwWlanInfo failed!\n");
		i4BytesWritten = -1;
		goto out;
	}

	prHwWlanInfo->u4Index = ucWlanIndex;
	if (fgRxCCSel == TRUE)
		prHwWlanInfo->rWtblRxCounter.fgRxCCSel = TRUE;
	else
		prHwWlanInfo->rWtblRxCounter.fgRxCCSel = FALSE;

	DBGLOG(REQ, DEBUG, "index = %d i4TotalLen = %d\n",
	       prHwWlanInfo->u4Index, i4TotalLen);

	/* Get WTBL info */
	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidQueryWlanInfo,
		prHwWlanInfo, sizeof(struct PARAM_HW_WLAN_INFO),
		&u4BufLen, ucBssIndex);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "Query prHwWlanInfo failed!\n");
		i4BytesWritten = -1;
		goto out;
	}

#if CFG_SUPPORT_STAT_FW_WTBL == 1
	/* Get WTBL from Fw */
	kalMemZero(&rQueryStatWtbl, sizeof(rQueryStatWtbl));
	rQueryStatWtbl.u2WlanIdx = ucWlanIndex;
	rStatus = kalIoctl(prGlueInfo, wlanoidGetStatWtbl,
			&rQueryStatWtbl, sizeof(struct PARAM_STAT_WTBL),
			&u4BufLen);
#endif

	/* Get Statistics info */
	prQueryStaStatistics =
		(struct PARAM_GET_STA_STATISTICS *)kalMemAlloc(
			sizeof(struct PARAM_GET_STA_STATISTICS), VIR_MEM_TYPE);
	if (!prQueryStaStatistics) {
		DBGLOG(REQ, ERROR,
			"Allocate prQueryStaStatistics failed!\n");
		i4BytesWritten = -1;
		goto out;
	}

	kalMemZero(prQueryStaStatistics,
		sizeof(struct PARAM_GET_STA_STATISTICS));

	prQueryStaStatistics->ucResetCounter = fgResetCnt;

	pucMacAddr = wlanGetStaAddrByWlanIdx(prGlueInfo->prAdapter,
					     ucWlanIndex);

	if (!pucMacAddr) {
		DBGLOG(REQ, ERROR, "Addr of WlanIndex %d is not found!\n",
			ucWlanIndex);
		i4BytesWritten = -1;
		goto out;
	}
	COPY_MAC_ADDR(prQueryStaStatistics->aucMacAddr, pucMacAddr);

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidQueryStaStatistics,
			   prQueryStaStatistics,
			   sizeof(struct PARAM_GET_STA_STATISTICS), &u4BufLen,
			   ucBssIndex);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "Query prQueryStaStatistics failed!\n");
		i4BytesWritten = -1;
		goto out;
	}

	if (pucMacAddr) {
		struct CHIP_DBG_OPS *prChipDbg;

		prChipDbg = prAdapter->chip_info->prDebugOps;

		if (prChipDbg && prChipDbg->show_stat_info)
			i4BytesWritten = prChipDbg->show_stat_info(prAdapter,
				pcCommand, i4TotalLen, prHwWlanInfo,
				prQueryStaStatistics, fgResetCnt, u4StatGroup);
	}
	DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);

out:
	if (prHwWlanInfo)
		kalMemFree(prHwWlanInfo, VIR_MEM_TYPE,
			sizeof(struct PARAM_HW_WLAN_INFO));

	if (prQueryStaStatistics)
		kalMemFree(prQueryStaStatistics, VIR_MEM_TYPE,
			sizeof(struct PARAM_GET_STA_STATISTICS));


	if (fgResetCnt)
		nicRxClearStatistics(prGlueInfo->prAdapter);

	return i4BytesWritten;
}

int priv_driver_show_tx_stat(struct net_device *prNetDev,
				    char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t i, j;

	if (!prNetDev)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	i4BytesWritten += kalScnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\n%s\n", "----- TX Stat -----");

	i4BytesWritten += kalScnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%s\n", "TX packet pending cnt:");

	i4BytesWritten += kalScnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-7s%-5s%-7s%-7s%-7s%s\n",
			"AC", ":", "BE", "BK", "VI", "VO");

	for (i = 0; i < MAX_BSSID_NUM; i++) {
		i4BytesWritten += kalScnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"BSS [%u]:", i);
		for (j = 0; j < AC_NUM - 1; ++j) {
			i4BytesWritten += kalScnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%6u,",
			prGlueInfo->ai4TxPendingNumPerAC[i][j]);
		}
		i4BytesWritten += kalScnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%6u\n",
			prGlueInfo->ai4TxPendingNumPerAC[i][j]);
	}

	DBGLOG(REQ, TRACE, "show tx stat: %s\n", pcCommand);

	return i4BytesWritten;
}

#if CFG_SUPPORT_QA_TOOL
#if (CFG_SUPPORT_CONNAC3X == 0) && (CFG_SUPPORT_CONNAC5X == 0)
static int32_t priv_driver_dump_rx_stat_info(struct ADAPTER *prAdapter,
					struct net_device *prNetDev,
					char *pcCommand, int i4TotalLen,
					u_int8_t fgResetCnt)
{
	int32_t i4BytesWritten = 0;
	uint32_t au4RxV[5] = {0};
	uint32_t *prRxV = NULL;
	uint8_t ucStaIdx, ucWlanIndex = 0, cbw;
	u_int8_t fgWlanIdxFound = TRUE, fgSkipRxV = FALSE;
	uint32_t u4FAGCRssiWBR0, u4FAGCRssiIBR0;
	uint32_t u4Value, u4Foe, foe_const;
	static uint32_t au4MacMdrdy[ENUM_BAND_NUM] = {0};
	static uint32_t au4FcsError[ENUM_BAND_NUM] = {0};
	static uint32_t au4OutOfResource[ENUM_BAND_NUM] = {0};
	static uint32_t au4LengthMismatch[ENUM_BAND_NUM] = {0};
	struct STA_RECORD *prStaRecOfAP;

	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);
	if (ucBssIndex >= MAX_BSSID_NUM) {
		DBGLOG(REQ, ERROR, "ucBssIndex out of range!\n");
		return -1;
	}

	prStaRecOfAP =
		aisGetStaRecOfAP(prAdapter, ucBssIndex);

	au4MacMdrdy[ENUM_BAND_0] += htonl(g_HqaRxStat.MAC_Mdrdy);
	au4MacMdrdy[ENUM_BAND_1] += htonl(g_HqaRxStat.MAC_Mdrdy1);
	au4FcsError[ENUM_BAND_0] += htonl(g_HqaRxStat.MAC_FCS_Err);
	au4FcsError[ENUM_BAND_1] += htonl(g_HqaRxStat.MAC_FCS_Err1);
	au4OutOfResource[ENUM_BAND_0] += htonl(g_HqaRxStat.OutOfResource);
	au4OutOfResource[ENUM_BAND_1] += htonl(g_HqaRxStat.OutOfResource1);
	au4LengthMismatch[ENUM_BAND_0] += htonl(
					g_HqaRxStat.LengthMismatchCount_B0);
	au4LengthMismatch[ENUM_BAND_1] += htonl(
					g_HqaRxStat.LengthMismatchCount_B1);

	DBGLOG(INIT, DEBUG, "fgResetCnt = %d\n", fgResetCnt);
	if (fgResetCnt) {
		kalMemZero(au4MacMdrdy, sizeof(au4MacMdrdy));
		kalMemZero(au4FcsError, sizeof(au4FcsError));
		kalMemZero(au4OutOfResource, sizeof(au4OutOfResource));
		kalMemZero(au4LengthMismatch, sizeof(au4LengthMismatch));
	}

	if (prStaRecOfAP)
		ucWlanIndex =
			prStaRecOfAP->ucWlanIndex;
	else if (!wlanGetWlanIdxByAddress(prAdapter, NULL, &ucWlanIndex))
		fgWlanIdxFound = FALSE;

	if (fgWlanIdxFound) {
		if (wlanGetStaIdxByWlanIdx(prAdapter, ucWlanIndex, &ucStaIdx)
		    == WLAN_STATUS_SUCCESS) {
			prRxV = prAdapter->arStaRec[ucStaIdx].au4RxV;
			au4RxV[0] = prRxV[0];
			au4RxV[2] = prRxV[2];
			au4RxV[3] = prRxV[3];
			au4RxV[4] = prRxV[4];
		} else{
			fgSkipRxV = TRUE;
		}
	} else{
		fgSkipRxV = TRUE;
	}
	DBGLOG(INIT, DEBUG, "g_HqaRxStat.MAC_Mdrdy = %d\n",
		htonl(g_HqaRxStat.MAC_Mdrdy));
	DBGLOG(INIT, DEBUG, "au4MacMdrdy[ENUM_BAND_0] = %d\n",
		au4MacMdrdy[ENUM_BAND_0]);
	DBGLOG(INIT, DEBUG, "g_HqaRxStat.PhyMdrdyOFDM = %d\n",
		htonl(g_HqaRxStat.PhyMdrdyOFDM));
	DBGLOG(INIT, DEBUG, "g_HqaRxStat.MAC_FCS_Err= %d\n",
		htonl(g_HqaRxStat.MAC_FCS_Err));
	DBGLOG(INIT, DEBUG, "au4FcsError[ENUM_BAND_0]= %d\n",
		au4FcsError[ENUM_BAND_0]);
	DBGLOG(INIT, DEBUG, "g_HqaRxStat.FCSErr_OFDM = %d\n",
		htonl(g_HqaRxStat.FCSErr_OFDM));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%s", "\n\nRX Stat:\n");
#if 1
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "PER0", " = ",
			htonl(g_HqaRxStat.PER0));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "PER1", " = ",
			htonl(g_HqaRxStat.PER1));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "RX OK0", " = ",
			au4MacMdrdy[ENUM_BAND_0] - au4FcsError[ENUM_BAND_0]);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "RX OK1", " = ",
			au4MacMdrdy[ENUM_BAND_1] - au4FcsError[ENUM_BAND_1]);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "RCPI0", " = ",
			htonl(g_HqaRxStat.RCPI0));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "RCPI1", " = ",
			htonl(g_HqaRxStat.RCPI1));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "MuRxCnt", " = ",
			htonl(g_HqaRxStat.MRURxCount));
#endif
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "MAC Mdrdy0 diff", " = ",
			htonl(g_HqaRxStat.MAC_Mdrdy));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "MAC Mdrdy0", " = ",
			au4MacMdrdy[ENUM_BAND_0]);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "MAC Mdrdy1 diff", " = ",
			htonl(g_HqaRxStat.MAC_Mdrdy1));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "MAC Mdrdy1", " = ",
			au4MacMdrdy[ENUM_BAND_1]);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "FCS Err0", " = ",
			au4FcsError[ENUM_BAND_0]);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "FCS Err1", " = ",
			au4FcsError[ENUM_BAND_1]);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK PD Cnt B0", " = ",
			htonl(g_HqaRxStat.CCK_PD));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK PD Cnt B1", " = ",
			htonl(g_HqaRxStat.CCK_PD_Band1));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK SIG Err B0", " = ",
			htonl(g_HqaRxStat.CCK_SIG_Err));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK SIG Err B1", " = ",
			htonl(g_HqaRxStat.CCK_SIG_Err_Band1));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
	i4TotalLen - i4BytesWritten,
		"%-20s%s%d\n", "OFDM PD Cnt B0", " = ",
		htonl(g_HqaRxStat.OFDM_PD));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "OFDM PD Cnt B1", " = ",
			htonl(g_HqaRxStat.OFDM_PD_Band1));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "OFDM TAG Error", " = ",
			htonl(g_HqaRxStat.OFDM_TAG_Err));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK SFD Err B0", " = ",
			htonl(g_HqaRxStat.CCK_SFD_Err));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK SFD Err B1", " = ",
			htonl(g_HqaRxStat.CCK_SFD_Err_Band1));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "OFDM SIG Err B0", " = ",
			htonl(g_HqaRxStat.OFDM_SIG_Err));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "OFDM SIG Err B1", " = ",
			htonl(g_HqaRxStat.OFDM_SIG_Err_Band1));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK FCS Err B0", " = ",
			htonl(g_HqaRxStat.FCSErr_CCK));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK FCS Err B1", " = ",
			htonl(g_HqaRxStat.CCK_FCS_Err_Band1));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "OFDM FCS Err B0", " = ",
			htonl(g_HqaRxStat.FCSErr_OFDM));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "OFDM FCS Err B1", " = ",
			htonl(g_HqaRxStat.OFDM_FCS_Err_Band1));

	if (!fgSkipRxV) {
		u4FAGCRssiIBR0 = (au4RxV[2] & BITS(16, 23)) >> 16;
		u4FAGCRssiWBR0 = (au4RxV[2] & BITS(24, 31)) >> 24;

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "FAGC RSSI W", " = ",
			(u4FAGCRssiWBR0 >= 128) ? (u4FAGCRssiWBR0 - 256) :
				(u4FAGCRssiWBR0));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "FAGC RSSI I", " = ",
			(u4FAGCRssiIBR0 >= 128) ? (u4FAGCRssiIBR0 - 256) :
				(u4FAGCRssiIBR0));
	} else{
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "FAGC RSSI W", " = ",
			htonl(g_HqaRxStat.FAGCRssiWBR0));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "FAGC RSSI I", " = ",
			htonl(g_HqaRxStat.FAGCRssiIBR0));
	}

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK MDRDY B0", " = ",
			htonl(g_HqaRxStat.PhyMdrdyCCK));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK MDRDY B1", " = ",
			htonl(g_HqaRxStat.PHY_CCK_MDRDY_Band1));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "OFDM MDRDY B0", " = ",
			htonl(g_HqaRxStat.PhyMdrdyOFDM));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "OFDM MDRDY B1", " = ",
			htonl(g_HqaRxStat.PHY_OFDM_MDRDY_Band1));

	if (!fgSkipRxV) {
#if 0
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "Driver RX Cnt0", " = ",
			htonl(g_HqaRxStat.DriverRxCount));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "Driver RX Cnt1", " = ",
			htonl(g_HqaRxStat.DriverRxCount1));
#endif
		u4Value = (au4RxV[0] & BITS(12, 14)) >> 12;
		if (u4Value == 0) {
			u4Foe = ((au4RxV[4] & BITS(7, 31)) >> 7) & 0x7ff;
			u4Foe = (u4Foe * 1000) >> 11;
		} else{
			cbw = (au4RxV[0] & BITS(15, 16)) >> 15;
			foe_const = ((1 << (cbw + 1)) & 0xf) * 10000;
			u4Foe = ((au4RxV[4] & BITS(7, 31)) >> 7) & 0xfff;
			u4Foe = (u4Foe * foe_const) >> 15;
		}

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "Freq Offset From RX", " = ", u4Foe);

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "RX SNR (dB)", " = ",
			(uint32_t)(((au4RxV[4] & BITS(26, 31)) >> 26) - 16));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "uint8_t RX0", " = ",
			(uint32_t)(au4RxV[3] & BITS(0, 7)));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "uint8_t RX1", " = ",
			(uint32_t)((au4RxV[3] & BITS(8, 15)) >> 8));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "uint8_t RX2", " = ",
			((au4RxV[3] & BITS(16, 23)) >> 16) == 0xFF ?
			(0) : ((uint32_t)(au4RxV[3] & BITS(16, 23)) >> 16));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "uint8_t RX3", " = ",
			((au4RxV[3] & BITS(24, 31)) >> 24) == 0xFF ?
			(0) : ((uint32_t)(au4RxV[3] & BITS(24, 31)) >> 24));
	} else{
#if 1
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
					      i4TotalLen - i4BytesWritten,
					      "%-20s%s%d\n", "Driver RX Cnt0",
					      " = ",
					      htonl(g_HqaRxStat.DriverRxCount));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
					      i4TotalLen - i4BytesWritten,
					      "%-20s%s%d\n", "Driver RX Cnt1",
					      " = ",
					     htonl(g_HqaRxStat.DriverRxCount1));
#endif
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
					      i4TotalLen - i4BytesWritten,
					      "%-20s%s%d\n",
					      "Freq Offset From RX",
					      " = ",
					   htonl(g_HqaRxStat.FreqOffsetFromRX));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
					      i4TotalLen - i4BytesWritten,
					      "%-20s%s%s\n", "RX SNR (dB)",
					      " = ", "N/A");

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
					      i4TotalLen - i4BytesWritten,
					      "%-20s%s%s\n", "uint8_t RX0",
					      " = ", "N/A");

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
					      i4TotalLen - i4BytesWritten,
					      "%-20s%s%s\n", "uint8_t RX1",
					      " = ", "N/A");

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
					      i4TotalLen - i4BytesWritten,
					      "%-20s%s%s\n", "uint8_t RX2",
					      " = ", "N/A");

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
					      i4TotalLen - i4BytesWritten,
					      "%-20s%s%s\n", "uint8_t RX3",
					      " = ", "N/A");
	}

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "%-20s%s%d\n", "Inst RSSI IB R0", " = ",
				      htonl(g_HqaRxStat.InstRssiIBR0));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "%-20s%s%d\n", "Inst RSSI WB R0", " = ",
				      htonl(g_HqaRxStat.InstRssiWBR0));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "%-20s%s%d\n", "Inst RSSI IB R1", " = ",
				      htonl(g_HqaRxStat.InstRssiIBR1));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "%-20s%s%d\n", "Inst RSSI WB R1", " = ",
				      htonl(g_HqaRxStat.InstRssiWBR1));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "%-20s%s%d\n", "Inst RSSI IB R2", " = ",
				      htonl(g_HqaRxStat.InstRssiIBR2));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "%-20s%s%d\n", "Inst RSSI WB R2", " = ",
				      htonl(g_HqaRxStat.InstRssiWBR2));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "%-20s%s%d\n", "Inst RSSI IB R3", " = ",
				      htonl(g_HqaRxStat.InstRssiIBR3));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "%-20s%s%d\n", "Inst RSSI WB R3", " = ",
				      htonl(g_HqaRxStat.InstRssiWBR3));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "%-20s%s%d\n", "ACI Hit Lower", " = ",
				      htonl(g_HqaRxStat.ACIHitLower));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "%-20s%s%d\n", "ACI Hit Higher",
				      " = ", htonl(g_HqaRxStat.ACIHitUpper));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "%-20s%s%d\n", "OutOf Resource Pkt0",
				      " = ", au4OutOfResource[ENUM_BAND_0]);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "%-20s%s%d\n", "OutOf Resource Pkt1",
				      " = ", au4OutOfResource[ENUM_BAND_1]);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "%-20s%s%d\n", "Len Mismatch Cnt B0",
				      " = ", au4LengthMismatch[ENUM_BAND_0]);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "%-20s%s%d\n", "Len Mismatch Cnt B1",
				      " = ", au4LengthMismatch[ENUM_BAND_1]);
#if 0
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "%-20s%s%d\n", "MU RX Cnt", " = ",
		htonl(g_HqaRxStat.MRURxCount));
#endif
	return i4BytesWritten;
}
#else
static int32_t priv_driver_dump_rx_stat_info_con3(struct ADAPTER *prAdapter,
					struct net_device *prNetDev,
					char *pcCommand, int i4TotalLen,
					u_int8_t fgResetCnt)
{
	int32_t i4BytesWritten = 0;
	uint32_t au4RxV[5] = {0};
	uint32_t *prRxV = NULL;
	uint8_t ucStaIdx, ucWlanIndex = 0, cbw;
	u_int8_t fgWlanIdxFound = TRUE, fgSkipRxV = FALSE;
	uint32_t u4FAGCRssiWBR0, u4FAGCRssiIBR0;
	uint32_t u4Value, u4Foe, foe_const;
	static uint32_t au4MacMdrdy[ENUM_BAND_NUM] = {0};
	static uint32_t au4FcsError[ENUM_BAND_NUM] = {0};
	static uint32_t au4OutOfResource[ENUM_BAND_NUM] = {0};
	static uint32_t au4LengthMismatch[ENUM_BAND_NUM] = {0};
	struct STA_RECORD *prStaRecOfAP;

	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);
	if (ucBssIndex >= MAX_BSSID_NUM) {
		DBGLOG(REQ, ERROR, "ucBssIndex out of range!\n");
		return -1;
	}

	prStaRecOfAP =
		aisGetStaRecOfAP(prAdapter, ucBssIndex);

	au4MacMdrdy[ENUM_BAND_0] += htonl(
		g_HqaRxStat.rInfoBand[0].u4MacRxMdrdyCnt);
	au4MacMdrdy[ENUM_BAND_1] += htonl(
		g_HqaRxStat.rInfoBand[1].u4MacRxMdrdyCnt);
	au4FcsError[ENUM_BAND_0] += htonl(
		g_HqaRxStat.rInfoBand[0].u4MacRxFcsErrCnt);
	au4FcsError[ENUM_BAND_1] += htonl(
		g_HqaRxStat.rInfoBand[1].u4MacRxFcsErrCnt);
	au4OutOfResource[ENUM_BAND_0] += 0;
	au4OutOfResource[ENUM_BAND_1] += 0;
	au4LengthMismatch[ENUM_BAND_0] += htonl(
		g_HqaRxStat.rInfoBand[0].u4MacRxLenMisMatch);
	au4LengthMismatch[ENUM_BAND_1] += htonl(
		g_HqaRxStat.rInfoBand[1].u4MacRxLenMisMatch);

	DBGLOG(INIT, DEBUG, "fgResetCnt = %d\n", fgResetCnt);
	if (fgResetCnt) {
		kalMemZero(au4MacMdrdy, sizeof(au4MacMdrdy));
		kalMemZero(au4FcsError, sizeof(au4FcsError));
		kalMemZero(au4OutOfResource, sizeof(au4OutOfResource));
		kalMemZero(au4LengthMismatch, sizeof(au4LengthMismatch));
	}

	if (prStaRecOfAP)
		ucWlanIndex =
			prStaRecOfAP->ucWlanIndex;
	else if (!wlanGetWlanIdxByAddress(prAdapter, NULL, &ucWlanIndex))
		fgWlanIdxFound = FALSE;

	if (fgWlanIdxFound) {
		if (wlanGetStaIdxByWlanIdx(prAdapter, ucWlanIndex, &ucStaIdx)
		    == WLAN_STATUS_SUCCESS) {
			prRxV = prAdapter->arStaRec[ucStaIdx].au4RxV;
			au4RxV[0] = prRxV[0];
			au4RxV[2] = prRxV[2];
			au4RxV[3] = prRxV[3];
			au4RxV[4] = prRxV[4];
		} else{
			fgSkipRxV = TRUE;
		}
	} else{
		fgSkipRxV = TRUE;
	}

	DBGLOG(INIT, DEBUG, "g_HqaRxStat.MAC_Mdrdy = %d\n",
		htonl(g_HqaRxStat.rInfoBand[0].u4MacRxMdrdyCnt));
	DBGLOG(INIT, DEBUG, "au4MacMdrdy[ENUM_BAND_0] = %d\n",
		au4MacMdrdy[ENUM_BAND_0]);
	DBGLOG(INIT, DEBUG, "g_HqaRxStat.PhyMdrdyOFDM = %d\n",
		htonl(g_HqaRxStat.rInfoBand[0].u4PhyRxMdrdyCntOfdm));
	DBGLOG(INIT, DEBUG, "g_HqaRxStat.MAC_FCS_Err= %d\n",
		htonl(g_HqaRxStat.rInfoBand[0].u4MacRxFcsErrCnt));
	DBGLOG(INIT, DEBUG, "au4FcsError[ENUM_BAND_0]= %d\n",
		au4FcsError[ENUM_BAND_0]);
	DBGLOG(INIT, DEBUG, "g_HqaRxStat.FCSErr_OFDM = %d\n",
		htonl(g_HqaRxStat.rInfoBand[0].u4PhyRxFcsErrCntOfdm));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%s", "\n\nRX Stat:\n");

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "PER0", " = ",
			0);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "PER1", " = ",
			0);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "RX OK0", " = ",
			au4MacMdrdy[ENUM_BAND_0] - au4FcsError[ENUM_BAND_0]);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "RX OK1", " = ",
			au4MacMdrdy[ENUM_BAND_1] - au4FcsError[ENUM_BAND_1]);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "RCPI0", " = ",
			htonl(g_HqaRxStat.rInfoRXV[0].u4Rcpi));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "RCPI1", " = ",
			htonl(g_HqaRxStat.rInfoRXV[1].u4Rcpi));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "MuRxCnt", " = ",
			htonl(g_HqaRxStat.rInfoCommExt1[0].u4MuRxCnt));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "MAC Mdrdy0 diff", " = ",
			htonl(g_HqaRxStat.rInfoBand[0].u4MacRxMdrdyCnt));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "MAC Mdrdy0", " = ",
			au4MacMdrdy[ENUM_BAND_0]);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "MAC Mdrdy1 diff", " = ",
			htonl(g_HqaRxStat.rInfoBand[1].u4MacRxMdrdyCnt));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "MAC Mdrdy1", " = ",
			au4MacMdrdy[ENUM_BAND_1]);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "FCS Err0", " = ",
			au4FcsError[ENUM_BAND_0]);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "FCS Err1", " = ",
			au4FcsError[ENUM_BAND_1]);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK PD Cnt B0", " = ",
			htonl(g_HqaRxStat.rInfoBand[0].u4PhyRxPdCck));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK PD Cnt B1", " = ",
			htonl(g_HqaRxStat.rInfoBand[1].u4PhyRxPdCck));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK SIG Err B0", " = ",
			htonl(g_HqaRxStat.rInfoBand[0].u4PhyRxSigErrCck));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK SIG Err B1", " = ",
			htonl(g_HqaRxStat.rInfoBand[1].u4PhyRxSigErrCck));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
	i4TotalLen - i4BytesWritten,
		"%-20s%s%d\n", "OFDM PD Cnt B0", " = ",
		htonl(g_HqaRxStat.rInfoBand[0].u4PhyRxPdOfdm));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "OFDM PD Cnt B1", " = ",
			htonl(g_HqaRxStat.rInfoBand[1].u4PhyRxPdOfdm));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "OFDM TAG Error", " = ",
			htonl(g_HqaRxStat.rInfoBand[0].u4PhyRxTagErrOfdm));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK SFD Err B0", " = ",
			htonl(g_HqaRxStat.rInfoBand[0].u4PhyRxSfdErrCck));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK SFD Err B1", " = ",
			htonl(g_HqaRxStat.rInfoBand[1].u4PhyRxSfdErrCck));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "OFDM SIG Err B0", " = ",
			htonl(g_HqaRxStat.rInfoBand[0].u4PhyRxSigErrOfdm));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "OFDM SIG Err B1", " = ",
			htonl(g_HqaRxStat.rInfoBand[1].u4PhyRxSigErrOfdm));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK FCS Err B0", " = ",
			htonl(g_HqaRxStat.rInfoBand[0].u4PhyRxFcsErrCntCck));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK FCS Err B1", " = ",
			htonl(g_HqaRxStat.rInfoBand[1].u4PhyRxFcsErrCntCck));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "OFDM FCS Err B0", " = ",
			htonl(g_HqaRxStat.rInfoBand[0].u4PhyRxFcsErrCntOfdm));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "OFDM FCS Err B1", " = ",
			htonl(g_HqaRxStat.rInfoBand[1].u4PhyRxFcsErrCntOfdm));

	if (!fgSkipRxV) {
		u4FAGCRssiIBR0 = (au4RxV[2] & BITS(16, 23)) >> 16;
		u4FAGCRssiWBR0 = (au4RxV[2] & BITS(24, 31)) >> 24;

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "FAGC RSSI W", " = ",
			(u4FAGCRssiWBR0 >= 128) ? (u4FAGCRssiWBR0 - 256) :
				(u4FAGCRssiWBR0));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "FAGC RSSI I", " = ",
			(u4FAGCRssiIBR0 >= 128) ? (u4FAGCRssiIBR0 - 256) :
				(u4FAGCRssiIBR0));
	} else{
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "FAGC RSSI W", " = ",
			htonl(g_HqaRxStat.rInfoFagc[0].u4RssiWb));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "FAGC RSSI I", " = ",
			htonl(g_HqaRxStat.rInfoFagc[0].u4RssiIb));
	}

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK MDRDY B0", " = ",
			htonl(g_HqaRxStat.rInfoBand[0].u4PhyRxMdrdyCntCck));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CCK MDRDY B1", " = ",
			htonl(g_HqaRxStat.rInfoBand[1].u4PhyRxMdrdyCntCck));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "OFDM MDRDY B0", " = ",
			htonl(g_HqaRxStat.rInfoBand[0].u4PhyRxMdrdyCntOfdm));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "OFDM MDRDY B1", " = ",
			htonl(g_HqaRxStat.rInfoBand[1].u4PhyRxMdrdyCntOfdm));

	if (!fgSkipRxV) {
		u4Value = (au4RxV[0] & BITS(12, 14)) >> 12;
		if (u4Value == 0) {
			u4Foe = ((au4RxV[4] & BITS(7, 31)) >> 7) & 0x7ff;
			u4Foe = (u4Foe * 1000)>>11;
		} else{
			cbw = (au4RxV[0] & BITS(15, 16)) >> 15;
			foe_const = ((1 << (cbw + 1)) & 0xf) * 10000;
			u4Foe = ((au4RxV[4] & BITS(7, 31)) >> 7) & 0xfff;
			u4Foe = (u4Foe * foe_const) >> 15;
		}

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "Freq Offset From RX", " = ", u4Foe);

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "RX SNR (dB)", " = ",
			(uint32_t)(((au4RxV[4] & BITS(26, 31)) >> 26) - 16));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "uint8_t RX0", " = ",
			(uint32_t)(au4RxV[3] & BITS(0, 7)));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "uint8_t RX1", " = ",
			(uint32_t)((au4RxV[3] & BITS(8, 15)) >> 8));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "uint8_t RX2", " = ",
			((au4RxV[3] & BITS(16, 23)) >> 16) == 0xFF ?
			(0) : ((uint32_t)(au4RxV[3] & BITS(16, 23)) >> 16));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "uint8_t RX3", " = ",
			((au4RxV[3] & BITS(24, 31)) >> 24) == 0xFF ?
			(0) : ((uint32_t)(au4RxV[3] & BITS(24, 31)) >> 24));
	} else{

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "Driver RX Cnt0",
			" = ",
			htonl(g_HqaRxStat.rInfoCommExt1[0].u4DrvRxCnt));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "Driver RX Cnt1",
			" = ",
			htonl(g_HqaRxStat.rInfoCommExt1[1].u4DrvRxCnt));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n",
			  "Freq Offset From RX",
			  " = ",
			htonl(g_HqaRxStat.rInfoUser[0].u4FreqOffsetFromRx));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
					      i4TotalLen - i4BytesWritten,
					      "%-20s%s%s\n", "RX SNR (dB)",
					      " = ", "N/A");

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
					      i4TotalLen - i4BytesWritten,
					      "%-20s%s%s\n", "uint8_t RX0",
					      " = ", "N/A");

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
					      i4TotalLen - i4BytesWritten,
					      "%-20s%s%s\n", "uint8_t RX1",
					      " = ", "N/A");

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
					      i4TotalLen - i4BytesWritten,
					      "%-20s%s%s\n", "uint8_t RX2",
					      " = ", "N/A");

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
					      i4TotalLen - i4BytesWritten,
					      "%-20s%s%s\n", "uint8_t RX3",
					      " = ", "N/A");
	}

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
	      i4TotalLen - i4BytesWritten,
	      "%-20s%s%d\n", "Inst RSSI IB R0", " = ",
	      htonl(g_HqaRxStat.rInfoInst[0].u4RssiIb));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
	      i4TotalLen - i4BytesWritten,
	      "%-20s%s%d\n", "Inst RSSI WB R0", " = ",
	      htonl(g_HqaRxStat.rInfoInst[0].u4RssiWb));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
	      i4TotalLen - i4BytesWritten,
	      "%-20s%s%d\n", "Inst RSSI IB R1", " = ",
	      htonl(g_HqaRxStat.rInfoInst[1].u4RssiIb));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
	      i4TotalLen - i4BytesWritten,
	      "%-20s%s%d\n", "Inst RSSI WB R1", " = ",
	      htonl(g_HqaRxStat.rInfoInst[1].u4RssiWb));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
	      i4TotalLen - i4BytesWritten,
	      "%-20s%s%d\n", "Inst RSSI IB R2", " = ",
	      htonl(g_HqaRxStat.rInfoInst[2].u4RssiIb));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
	      i4TotalLen - i4BytesWritten,
	      "%-20s%s%d\n", "Inst RSSI WB R2", " = ",
	      htonl(g_HqaRxStat.rInfoInst[2].u4RssiWb));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
	      i4TotalLen - i4BytesWritten,
	      "%-20s%s%d\n", "Inst RSSI IB R3", " = ",
	      htonl(g_HqaRxStat.rInfoInst[3].u4RssiIb));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
	      i4TotalLen - i4BytesWritten,
	      "%-20s%s%d\n", "Inst RSSI WB R3", " = ",
	      htonl(g_HqaRxStat.rInfoInst[3].u4RssiWb));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
	      i4TotalLen - i4BytesWritten,
	      "%-20s%s%d\n", "ACI Hit Lower", " = ",
	      htonl(g_HqaRxStat.rInfoComm[0].u4AciHitLow));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
	      i4TotalLen - i4BytesWritten,
	      "%-20s%s%d\n", "ACI Hit Higher",
	      " = ", htonl(g_HqaRxStat.rInfoComm[0].u4AciHitHigh));

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
	      i4TotalLen - i4BytesWritten,
	      "%-20s%s%d\n", "OutOf Resource Pkt0",
	      " = ", au4OutOfResource[ENUM_BAND_0]);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
	      i4TotalLen - i4BytesWritten,
	      "%-20s%s%d\n", "OutOf Resource Pkt1",
	      " = ", au4OutOfResource[ENUM_BAND_1]);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
	      i4TotalLen - i4BytesWritten,
	      "%-20s%s%d\n", "Len Mismatch Cnt B0",
	      " = ", au4LengthMismatch[ENUM_BAND_0]);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
	      i4TotalLen - i4BytesWritten,
	      "%-20s%s%d\n", "Len Mismatch Cnt B1",
	      " = ", au4LengthMismatch[ENUM_BAND_1]);

	return i4BytesWritten;
}
#endif

int priv_driver_show_rx_stat(struct net_device *prNetDev,
				    char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	struct PARAM_CUSTOM_ACCESS_RX_STAT *prRxStatisticsTest;
	u_int8_t fgResetCnt = FALSE;
	struct PARAM_CUSTOM_SW_CTRL_STRUCT rSwCtrlInfo;
	uint32_t u4Id = 0x99980000;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	DBGLOG(INIT, ERROR,
		"MT6632 : priv_driver_show_rx_stat %s, i4Argc[%d]\n",
		pcCommand, i4Argc);

	if (i4Argc >= 2) {
		if (strnicmp(apcArgv[1], CMD_STAT_RESET_CNT,
		    strlen(CMD_STAT_RESET_CNT)) == 0)
			fgResetCnt = TRUE;
	}

	if (i4Argc >= 1) {
		if (fgResetCnt) {
			rSwCtrlInfo.u4Id = u4Id;
			rSwCtrlInfo.u4Data = 0;

			rStatus = kalIoctlByBssIdx(prGlueInfo,
					   wlanoidSetSwCtrlWrite,
					   &rSwCtrlInfo, sizeof(rSwCtrlInfo),
					   &u4BufLen, ucBssIndex);

			if (rStatus != WLAN_STATUS_SUCCESS)
				return -1;
		}

		prRxStatisticsTest =
			(struct PARAM_CUSTOM_ACCESS_RX_STAT *)kalMemAlloc(
			sizeof(struct PARAM_CUSTOM_ACCESS_RX_STAT),
			VIR_MEM_TYPE);
		if (!prRxStatisticsTest)
			return -1;
#if (CFG_SUPPORT_CONNAC3X == 0) && (CFG_SUPPORT_CONNAC5X == 0)
		prRxStatisticsTest->u4SeqNum = u4RxStatSeqNum;
#else
		prRxStatisticsTest->u2SeqNum = u2RxStatSeqNum;
#endif
		prRxStatisticsTest->u4TotalNum =
					sizeof(struct PARAM_RX_STAT) / 4;

		rStatus = kalIoctl(prGlueInfo, wlanoidQueryRxStatistics,
				   prRxStatisticsTest,
				   sizeof(struct PARAM_CUSTOM_ACCESS_RX_STAT),
				   &u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS) {
			kalMemFree(prRxStatisticsTest, VIR_MEM_TYPE,
				   sizeof(struct PARAM_CUSTOM_ACCESS_RX_STAT));
			return -1;
		}

#if (CFG_SUPPORT_CONNAC3X == 0) && (CFG_SUPPORT_CONNAC5X == 0)
		i4BytesWritten = priv_driver_dump_rx_stat_info(prAdapter,
			prNetDev, pcCommand, i4TotalLen, fgResetCnt);
#else
		i4BytesWritten = priv_driver_dump_rx_stat_info_con3(prAdapter,
			prNetDev, pcCommand, i4TotalLen, fgResetCnt);
#endif

		kalMemFree(prRxStatisticsTest, VIR_MEM_TYPE,
			   sizeof(struct PARAM_CUSTOM_ACCESS_RX_STAT));
	}

	return i4BytesWritten;
}
#endif

#if CFG_ENABLE_WIFI_DIRECT
/*----------------------------------------------------------------------------*/
/*
 * @ The function will set policy of ACL.
 *  0: disable ACL
 *  1: enable accept list
 *  2: enable deny list
 * example: iwpriv p2p0 driver "set_acl_policy 1"
 */
/*----------------------------------------------------------------------------*/
int priv_driver_set_acl_policy(struct net_device *prNetDev,
				      char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Argc = 0, i4BytesWritten = 0, i4Ret = 0, i4Policy = 0;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	/* get Bss Index from ndev */
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0)
		return -1;
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter, ucRoleIdx, &ucBssIdx) !=
		WLAN_STATUS_SUCCESS)
		return -1;

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIdx);
	if (!prBssInfo)
		return -1;

	DBGLOG(REQ, LOUD, "ucRoleIdx %hhu ucBssIdx %hhu\n", ucRoleIdx,
	       ucBssIdx);
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc < 2)
		return -1;

	i4Ret = kalkStrtou32(apcArgv[1], 0, &i4Policy);
	if (i4Ret) {
		DBGLOG(REQ, ERROR, "integer format error i4Ret=%d\n", i4Ret);
		return -1;
	}

	switch (i4Policy) {
	case PARAM_CUSTOM_ACL_POLICY_DISABLE:
	case PARAM_CUSTOM_ACL_POLICY_ACCEPT:
	case PARAM_CUSTOM_ACL_POLICY_DENY:
		prBssInfo->rACL.ePolicy = i4Policy;
		break;
	default: /*Invalid argument */
		DBGLOG(REQ, ERROR, "Invalid ACL Policy=%d\n", i4Policy);
		return -1;
	}

	DBGLOG(REQ, TRACE, "ucBssIdx[%hhu] ACL Policy=%d\n", ucBssIdx,
	       prBssInfo->rACL.ePolicy);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "ucBssIdx[%hhu] ACL Policy=%d\n",
				      ucBssIdx, prBssInfo->rACL.ePolicy);

	/* check if the change in ACL affects any existent association */
	if (prBssInfo->rACL.ePolicy != PARAM_CUSTOM_ACL_POLICY_DISABLE)
		p2pRoleUpdateACLEntry(prAdapter, ucBssIdx);

	DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);

	p2pFuncSetAclPolicy(prAdapter,
		ucBssIdx,
		prBssInfo->rACL.ePolicy,
		NULL);

	return i4BytesWritten;
} /* priv_driver_set_acl_policy */

static int32_t priv_driver_inspect_mac_addr(char *pcMacAddr)
{
	int32_t i = 0;

	if (pcMacAddr == NULL)
		return -1;

	for (i = 0; i < 17; i++) {
		if ((i % 3 != 2) && (!kalIsXdigit(pcMacAddr[i]))) {
			DBGLOG(REQ, ERROR, "[%c] is not hex digit\n",
			       pcMacAddr[i]);
			return -1;
		}
		if ((i % 3 == 2) && (pcMacAddr[i] != ':')) {
			DBGLOG(REQ, ERROR, "[%c]separate symbol is error\n",
			       pcMacAddr[i]);
			return -1;
		}
	}

	if (pcMacAddr[17] != '\0') {
		DBGLOG(REQ, ERROR, "no null-terminated character\n");
		return -1;
	}

	return 0;
}

/*----------------------------------------------------------------------------*/
/*
 * @ The function will add entry to ACL for accept or deny list.
 *  example: iwpriv p2p0 driver "add_acl_entry 01:02:03:04:05:06"
 */
/*----------------------------------------------------------------------------*/
int priv_driver_add_acl_entry(struct net_device *prNetDev,
				     char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t aucMacAddr[MAC_ADDR_LEN] = {0};
	int32_t i = 0, i4Argc = 0, i4BytesWritten = 0, i4Ret = 0;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	/* get Bss Index from ndev */
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0)
		return -1;
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter, ucRoleIdx, &ucBssIdx) !=
		WLAN_STATUS_SUCCESS)
		return -1;

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIdx);
	if (!prBssInfo)
		return -1;

	DBGLOG(REQ, LOUD, "ucRoleIdx %hhu ucBssIdx %hhu\n", ucRoleIdx,
	       ucBssIdx);
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc < 2)
		return -1;

	i4Ret = priv_driver_inspect_mac_addr(apcArgv[1]);
	if (i4Ret) {
		DBGLOG(REQ, ERROR, "inspect mac format error u4Ret=%d\n",
		       i4Ret);
		return -1;
	}

	i4Ret = sscanf(apcArgv[1], "%2hhx:%2hhx:%2hhx:%2hhx:%2hhx:%2hhx",
		&aucMacAddr[0], &aucMacAddr[1], &aucMacAddr[2],
		&aucMacAddr[3], &aucMacAddr[4], &aucMacAddr[5]);

	if (i4Ret != MAC_ADDR_LEN) {
		DBGLOG(REQ, ERROR, "sscanf mac format fail u4Ret=%d\n", i4Ret);
		return -1;
	}

	for (i = 1; i <= prBssInfo->rACL.u4Num; i++) {
		if (EQUAL_MAC_ADDR(prBssInfo->rACL.rEntry[i-1].aucAddr,
				   &aucMacAddr)) {
			DBGLOG(REQ, ERROR, "add this mac [" MACSTR
			       "] is duplicate.\n", MAC2STR(aucMacAddr));
			return -1;
		}
	}

	if (i > MAX_NUMBER_OF_ACL) {
		DBGLOG(REQ, ERROR, "idx[%d] error or ACL is full.\n", i);
		return -1;
	}

	COPY_MAC_ADDR(prBssInfo->rACL.rEntry[i-1].aucAddr, &aucMacAddr);
	prBssInfo->rACL.u4Num = i;
	DBGLOG(REQ, TRACE, "add mac addr [" MACSTR "] to ACL(%d).\n",
		MAC2STR(prBssInfo->rACL.rEntry[i-1].aucAddr), i);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"add mac addr [" MACSTR "] to ACL(%d)\n",
				MAC2STR(prBssInfo->rACL.rEntry[i-1].aucAddr),
				i);

	/* Check if the change in ACL affects any existent association. */
	if (prBssInfo->rACL.ePolicy == PARAM_CUSTOM_ACL_POLICY_DENY)
		p2pRoleUpdateACLEntry(prAdapter, ucBssIdx);

	DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);

	p2pFuncSetAclPolicy(prAdapter,
		ucBssIdx,
		PARAM_CUSTOM_ACL_POLICY_ADD,
		aucMacAddr);

	return i4BytesWritten;
} /* priv_driver_add_acl_entry */

/*----------------------------------------------------------------------------*/
/*
 * @ The function will delete entry to ACL for accept or deny list.
 *  example: iwpriv p2p0 driver "add_del_entry 01:02:03:04:05:06"
 */
/*----------------------------------------------------------------------------*/
int priv_driver_del_acl_entry(struct net_device *prNetDev,
				     char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t aucMacAddr[MAC_ADDR_LEN] = {0};
	int32_t i = 0, j = 0, i4Argc = 0, i4BytesWritten = 0, i4Ret = 0;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	/* get Bss Index from ndev */
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0)
		return -1;
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter, ucRoleIdx, &ucBssIdx) !=
		WLAN_STATUS_SUCCESS)
		return -1;

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIdx);
	if (!prBssInfo)
		return -1;

	DBGLOG(REQ, LOUD, "ucRoleIdx %hhu ucBssIdx %hhu\n", ucRoleIdx,
	       ucBssIdx);
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc < 2)
		return -1;

	i4Ret = priv_driver_inspect_mac_addr(apcArgv[1]);
	if (i4Ret) {
		DBGLOG(REQ, ERROR, "inspect mac format error u4Ret=%d\n",
		       i4Ret);
		return -1;
	}

	i4Ret = sscanf(apcArgv[1], "%2hhx:%2hhx:%2hhx:%2hhx:%2hhx:%2hhx",
		&aucMacAddr[0], &aucMacAddr[1], &aucMacAddr[2],
		&aucMacAddr[3], &aucMacAddr[4], &aucMacAddr[5]);

	if (i4Ret != MAC_ADDR_LEN) {
		DBGLOG(REQ, ERROR, "sscanf mac format fail u4Ret=%d\n", i4Ret);
		return -1;
	}

	for (i = 0; i < prBssInfo->rACL.u4Num; i++) {
		if (EQUAL_MAC_ADDR(prBssInfo->rACL.rEntry[i].aucAddr,
				   &aucMacAddr)) {
			memset(&prBssInfo->rACL.rEntry[i], 0x00,
			       sizeof(struct PARAM_CUSTOM_ACL_ENTRY));
			DBGLOG(REQ, TRACE, "delete this mac [" MACSTR "]\n",
			       MAC2STR(aucMacAddr));

			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"delete this mac [" MACSTR "] from ACL(%d)\n",
				MAC2STR(aucMacAddr), i+1);
			break;
		}
	}

	if ((prBssInfo->rACL.u4Num == 0) || (i == MAX_NUMBER_OF_ACL)) {
		DBGLOG(REQ, ERROR, "delete entry fail, num of entries=%d\n", i);
		return -1;
	}

	for (j = i+1; j < prBssInfo->rACL.u4Num; j++)
		COPY_MAC_ADDR(prBssInfo->rACL.rEntry[j-1].aucAddr,
			      prBssInfo->rACL.rEntry[j].aucAddr);

	prBssInfo->rACL.u4Num = j-1;
	memset(prBssInfo->rACL.rEntry[j-1].aucAddr, 0x00, MAC_ADDR_LEN);

	/* check if the change in ACL affects any existent association */
	if (prBssInfo->rACL.ePolicy == PARAM_CUSTOM_ACL_POLICY_ACCEPT)
		p2pRoleUpdateACLEntry(prAdapter, ucBssIdx);

	DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);

	p2pFuncSetAclPolicy(prAdapter,
		ucBssIdx,
		PARAM_CUSTOM_ACL_POLICY_REMOVE,
		aucMacAddr);

	return i4BytesWritten;
} /* priv_driver_del_acl_entry */

/*----------------------------------------------------------------------------*/
/*
 * @ The function will show all entries to ACL for accept or deny list.
 *  example: iwpriv p2p0 driver "show_acl_entry"
 */
/*----------------------------------------------------------------------------*/
int priv_driver_show_acl_entry(struct net_device *prNetDev,
				      char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	int32_t i = 0, i4BytesWritten = 0;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;

	ASSERT(prNetDev);
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	/* get Bss Index from ndev */
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0)
		return -1;
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter, ucRoleIdx, &ucBssIdx) !=
	    WLAN_STATUS_SUCCESS)
		return -1;

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIdx);
	if (!prBssInfo)
		return -1;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	DBGLOG(REQ, TRACE, "ACL Policy = %d\n", prBssInfo->rACL.ePolicy);
	DBGLOG(REQ, TRACE, "Total ACLs = %d\n", prBssInfo->rACL.u4Num);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "ACL Policy = %d, Total ACLs = %d\n",
				      prBssInfo->rACL.ePolicy,
				      prBssInfo->rACL.u4Num);

	for (i = 0; i < prBssInfo->rACL.u4Num; i++) {
		DBGLOG(REQ, TRACE, "ACL(%d): [" MACSTR "]\n", i+1,
		       MAC2STR(prBssInfo->rACL.rEntry[i].aucAddr));

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "ACL(%d): [" MACSTR
			"]\n", i+1, MAC2STR(prBssInfo->rACL.rEntry[i].aucAddr));
	}

	return i4BytesWritten;
} /* priv_driver_show_acl_entry */

/*----------------------------------------------------------------------------*/
/*
 * @ The function will clear all entries to ACL for accept or deny list.
 *  example: iwpriv p2p0 driver "clear_acl_entry"
 */
/*----------------------------------------------------------------------------*/
int priv_driver_clear_acl_entry(struct net_device *prNetDev,
				       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	int32_t i4BytesWritten = 0;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	/* get Bss Index from ndev */
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0)
		return -1;
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter, ucRoleIdx, &ucBssIdx) !=
		WLAN_STATUS_SUCCESS)
		return -1;

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIdx);
	if (!prBssInfo)
		return -1;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

	if (prBssInfo->rACL.u4Num) {
		memset(&prBssInfo->rACL.rEntry[0], 0x00,
		       sizeof(struct PARAM_CUSTOM_ACL_ENTRY) * MAC_ADDR_LEN);
		prBssInfo->rACL.u4Num = 0;
	}

	DBGLOG(REQ, TRACE, "ACL Policy = %d\n", prBssInfo->rACL.ePolicy);
	DBGLOG(REQ, TRACE, "Total ACLs = %d\n", prBssInfo->rACL.u4Num);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "ACL Policy = %d, Total ACLs = %d\n",
				      prBssInfo->rACL.ePolicy,
				      prBssInfo->rACL.u4Num);

	/* check if the change in ACL affects any existent association */
	if (prBssInfo->rACL.ePolicy == PARAM_CUSTOM_ACL_POLICY_ACCEPT)
		p2pRoleUpdateACLEntry(prAdapter, ucBssIdx);

	p2pFuncSetAclPolicy(prAdapter,
		ucBssIdx,
		PARAM_CUSTOM_ACL_POLICY_CLEAR,
		NULL);

	return i4BytesWritten;
} /* priv_driver_clear_acl_entry */

#endif /* CFG_ENABLE_WIFI_DIRECT */

int priv_driver_get_drv_mcr(struct net_device *prNetDev,
				   char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret;

	/* Add Antenna Selection Input */
	/* INT_32 i4ArgNum_with_ant_sel = 3; */

	int32_t i4ArgNum = 2;

	struct CMD_ACCESS_REG rCmdAccessReg;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= i4ArgNum) {
		rCmdAccessReg.u4Address = 0;
		u4Ret = kalkStrtou32(apcArgv[1], 0, &(rCmdAccessReg.u4Address));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse get_drv_mcr error (Address) u4Ret=%d\n",
			       u4Ret);

		/* rCmdAccessReg.u4Address = kalStrtoul(apcArgv[1], NULL, 0); */
		rCmdAccessReg.u4Data = 0;

		DBGLOG(REQ, LOUD, "address is %x\n", rCmdAccessReg.u4Address);

		rStatus = kalIoctl(prGlueInfo, wlanoidQueryDrvMcrRead,
				   &rCmdAccessReg, sizeof(rCmdAccessReg),
				   &u4BufLen);

		DBGLOG(REQ, LOUD, "rStatus %u\n", rStatus);
		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;

		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "0x%08x",
					  (unsigned int)rCmdAccessReg.u4Data);
		DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);
	}

	return i4BytesWritten;

}				/* priv_driver_get_drv_mcr */

int priv_driver_set_drv_mcr(struct net_device *prNetDev, char *pcCommand,
			    int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret;

	/* Add Antenna Selection Input */
	/* INT_32 i4ArgNum_with_ant_sel = 4; */

	int32_t i4ArgNum = 3;

	struct CMD_ACCESS_REG rCmdAccessReg;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	kalMemSet(&rCmdAccessReg, 0, sizeof(rCmdAccessReg));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= i4ArgNum) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &(rCmdAccessReg.u4Address));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse get_drv_mcr error (Address) u4Ret=%d\n",
			       u4Ret);

		u4Ret = kalkStrtou32(apcArgv[2], 0, &(rCmdAccessReg.u4Data));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse get_drv_mcr error (Data) u4Ret=%d\n",
			       u4Ret);

		rStatus = kalIoctl(prGlueInfo, wlanoidSetDrvMcrWrite,
				   &rCmdAccessReg, sizeof(rCmdAccessReg),
				   &u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;

	}

	return i4BytesWritten;

}

#if CFG_MTK_WIFI_SW_EMI_RING
int priv_driver_get_emi_mcr(struct net_device *prNetDev,
			    char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret;

	/* Add Antenna Selection Input */
	/* INT_32 i4ArgNum_with_ant_sel = 3; */

	int32_t i4ArgNum = 2;

	struct CMD_ACCESS_REG rCmdAccessReg;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= i4ArgNum) {
		rCmdAccessReg.u4Address = 0;
		u4Ret = kalkStrtou32(apcArgv[1], 0, &(rCmdAccessReg.u4Address));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse get_drv_mcr error (Address) u4Ret=%d\n",
			       u4Ret);

		/* rCmdAccessReg.u4Address = kalStrtoul(apcArgv[1], NULL, 0); */
		rCmdAccessReg.u4Data = 0;

		DBGLOG(REQ, LOUD, "address is %x\n", rCmdAccessReg.u4Address);

		rStatus = kalIoctl(prGlueInfo, wlanoidQueryEmiMcrRead,
				   &rCmdAccessReg, sizeof(rCmdAccessReg),
				   &u4BufLen);

		DBGLOG(REQ, LOUD, "rStatus %u\n", rStatus);
		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;

		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "0x%08x",
					  (unsigned int)rCmdAccessReg.u4Data);
		DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);
	}

	return i4BytesWritten;
}
#endif /* CFG_MTK_WIFI_SW_EMI_RING */

int priv_driver_get_uhw_mcr(struct net_device *prNetDev,
				   char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret;

	/* Add Antenna Selection Input */
	/* INT_32 i4ArgNum_with_ant_sel = 3; */

	int32_t i4ArgNum = 2;

	struct CMD_ACCESS_REG rCmdAccessReg;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);
	kalMemSet(&rCmdAccessReg, 0, sizeof(rCmdAccessReg));

	if (i4Argc >= i4ArgNum) {

		u4Ret = kalkStrtou32(apcArgv[1], 0, &(rCmdAccessReg.u4Address));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse get_drv_mcr error (Address) u4Ret=%d\n",
			       u4Ret);

		/* rCmdAccessReg.u4Address = kalStrtoul(apcArgv[1], NULL, 0); */
		rCmdAccessReg.u4Data = 0;

		DBGLOG(REQ, LOUD, "address is %x\n", rCmdAccessReg.u4Address);

		rStatus = kalIoctl(prGlueInfo, wlanoidQueryUhwMcrRead,
				   &rCmdAccessReg, sizeof(rCmdAccessReg),
				   &u4BufLen);

		DBGLOG(REQ, LOUD, "rStatus %u\n", rStatus);

		if (rStatus != WLAN_STATUS_SUCCESS)
			i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
						  "IO FAIL");
		else
			i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
						  "0x%08x",
					    (unsigned int)rCmdAccessReg.u4Data);

		DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);
	}

	return i4BytesWritten;

}

int priv_driver_set_uhw_mcr(struct net_device *prNetDev, char *pcCommand,
			    int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret;

	/* Add Antenna Selection Input */
	/* INT_32 i4ArgNum_with_ant_sel = 4; */

	int32_t i4ArgNum = 3;

	struct CMD_ACCESS_REG rCmdAccessReg;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);
	kalMemSet(&rCmdAccessReg, 0, sizeof(rCmdAccessReg));

	if (i4Argc >= i4ArgNum) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &(rCmdAccessReg.u4Address));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse get_drv_mcr error (Address) u4Ret=%d\n",
			       u4Ret);

		u4Ret = kalkStrtou32(apcArgv[2], 0, &(rCmdAccessReg.u4Data));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse get_drv_mcr error (Data) u4Ret=%d\n",
			       u4Ret);

		rStatus = kalIoctl(prGlueInfo, wlanoidSetUhwMcrWrite,
				   &rCmdAccessReg, sizeof(rCmdAccessReg),
				   &u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
						  "IO FAIL");
	}

	return i4BytesWritten;

}

int priv_driver_get_sw_ctrl(struct net_device *prNetDev,
				   char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t u4Ret = 0;

	struct PARAM_CUSTOM_SW_CTRL_STRUCT rSwCtrlInfo;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= 2) {
		rSwCtrlInfo.u4Id = 0;
		rSwCtrlInfo.u4Data = 0;
		u4Ret = kalkStrtou32(apcArgv[1], 0, &(rSwCtrlInfo.u4Id));
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse rSwCtrlInfo error u4Ret=%d\n",
			       u4Ret);

		DBGLOG(REQ, LOUD, "id is %x\n", rSwCtrlInfo.u4Id);

		rStatus = kalIoctl(prGlueInfo, wlanoidQuerySwCtrlRead,
				   &rSwCtrlInfo, sizeof(rSwCtrlInfo),
				   &u4BufLen);

		DBGLOG(REQ, LOUD, "rStatus %u\n", rStatus);
		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;

		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "0x%08x",
					  (unsigned int)rSwCtrlInfo.u4Data);
		DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);
	}

	return i4BytesWritten;

}				/* priv_driver_get_sw_ctrl */

int priv_driver_set_sw_ctrl(struct net_device *prNetDev, char *pcCommand,
			    int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t u4Ret = 0;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	struct PARAM_CUSTOM_SW_CTRL_STRUCT rSwCtrlInfo;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);
	kalMemSet(&rSwCtrlInfo, 0, sizeof(rSwCtrlInfo));

	u4Ret = kalkStrtou32(apcArgv[1], 0, &(rSwCtrlInfo.u4Id));
	if (u4Ret)
		DBGLOG(REQ, LOUD, "parse rSwCtrlInfo error u4Ret=%d\n",
		       u4Ret);
	u4Ret = kalkStrtou32(apcArgv[2], 0, &(rSwCtrlInfo.u4Data));
	if (u4Ret)
		DBGLOG(REQ, LOUD, "parse rSwCtrlInfo error u4Ret=%d\n",
		       u4Ret);

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSetSwCtrlWrite,
			   &rSwCtrlInfo, sizeof(rSwCtrlInfo),
			   &u4BufLen, ucBssIndex);

	if (rStatus != WLAN_STATUS_SUCCESS)
		return -1;

	return i4BytesWritten;

}				/* priv_driver_set_sw_ctrl */

int priv_driver_boostcpu(struct net_device *prNetDev,
				  char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Recv = 0;
	int8_t *this_char = NULL;
	struct BOOST_INFO rBoostInfo;
	uint32_t u4SkbAllocWorkCoreType = 0;
	uint32_t u4TxFreeSkbWorkCoreType = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		return -1;
	this_char++;

	kalMemZero(&rBoostInfo, sizeof(struct BOOST_INFO));
	i4Recv = sscanf(this_char,
		"%11d-%11d-%02x-%02x-%02x-%02x-%02x-%02x-%10u-%10u-%10u-%10u-%10u-%10u-%8x-%8x-%11d-%11d-%11d-%11d-%11d-%11d-%3hhu-%10u-%11d-%3hhu-%10u-%10u",
		&(rBoostInfo.rCpuInfo.i4LittleCpuFreq),
		&(rBoostInfo.rCpuInfo.i4BigCpuFreq),
		&(rBoostInfo.rHifThreadInfo.u4CpuMask),
		&(rBoostInfo.rMainThreadInfo.u4CpuMask),
		&(rBoostInfo.rRxThreadInfo.u4CpuMask),
		&(rBoostInfo.rRxNapiThreadInfo.u4CpuMask),
		&(rBoostInfo.rHifRxNapiThreadInfo.u4CpuMask),
		&(rBoostInfo.rHifTxNapiThreadInfo.u4CpuMask),
		&(rBoostInfo.rHifThreadInfo.u4Priority),
		&(rBoostInfo.rMainThreadInfo.u4Priority),
		&(rBoostInfo.rRxThreadInfo.u4Priority),
		&(rBoostInfo.rRxNapiThreadInfo.u4Priority),
		&(rBoostInfo.rHifRxNapiThreadInfo.u4Priority),
		&(rBoostInfo.rHifTxNapiThreadInfo.u4Priority),
		&(rBoostInfo.u4RpsMap),
		&(rBoostInfo.u4ISRMask),
		&(rBoostInfo.i4DramBoostLv),
		&(rBoostInfo.i4TxFreeMsduWorkCpu),
		&(rBoostInfo.i4RxRfbRetWorkCpu),
		&(rBoostInfo.i4TxWorkCpu),
		&(rBoostInfo.i4RxWorkCpu),
		&(rBoostInfo.i4HifTxWorkCpu),
		&(rBoostInfo.fgKeepPcieWakeup),
		&(rBoostInfo.u4WfdmaTh),
		&(rBoostInfo.i4RxNapiWorkCpu),
		&(rBoostInfo.fgWifiNappingForceDis),
		&u4SkbAllocWorkCoreType,
		&u4TxFreeSkbWorkCoreType);

	if (i4Recv == 28) {
		/* Disable BoostCpu by PerMon */
		prAdapter->rWifiVar.fgBoostCpuEn = FEATURE_DISABLED;
		prAdapter->rWifiVar.fgBoostCpuPolicyEn
			= FEATURE_DISABLED;

		/* Manually BoostCpu */
		if (rBoostInfo.rCpuInfo.i4LittleCpuFreq != 0)
			rBoostInfo.rCpuInfo.i4LittleCpuFreq *= 1000;
		else
			rBoostInfo.rCpuInfo.i4LittleCpuFreq = -1;
		if (rBoostInfo.rCpuInfo.i4BigCpuFreq != 0)
			rBoostInfo.rCpuInfo.i4BigCpuFreq *= 1000;
		else
			rBoostInfo.rCpuInfo.i4BigCpuFreq = -1;

		if (u4SkbAllocWorkCoreType > CPU_CORE_BIG)
			u4SkbAllocWorkCoreType = CPU_CORE_BIG;
		rBoostInfo.eSkbAllocWorkCoreType = u4SkbAllocWorkCoreType;

		if (u4TxFreeSkbWorkCoreType > CPU_CORE_BIG)
			u4TxFreeSkbWorkCoreType = CPU_CORE_BIG;
		rBoostInfo.eTxFreeSkbWorkCoreType = u4TxFreeSkbWorkCoreType;

		kalSetCpuBoost(prAdapter, &rBoostInfo);
	} else {
		prAdapter->rWifiVar.fgBoostCpuEn = FEATURE_ENABLED;
		prAdapter->rWifiVar.fgBoostCpuPolicyEn = FEATURE_ENABLED;
		kalBoostCpuInit(prAdapter);
		DBGLOG(REQ, ERROR,
			"BoostCpu CMD: Number of PARAMETERS is WRONG\n");
	}
	return i4BytesWritten;
}

#if ((CFG_SUPPORT_ICS == 1) || (CFG_SUPPORT_PHY_ICS == 1))
int priv_driver_sniffer(struct net_device *prNetDev,
				  char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Recv = 0;
	int8_t *this_char = NULL;
	struct PARAM_CUSTOM_ICS_SNIFFER_INFO_STRUCT rSniffer;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		return -1;
	this_char++;

	kalMemZero(&rSniffer,
		sizeof(struct PARAM_CUSTOM_ICS_SNIFFER_INFO_STRUCT));
	i4Recv = sscanf(this_char,
		"%3hhu-%3hhu-%3hhu-%3hhu-%4hx-%5hu-%5hu-%4hx-%4hx-%4hx-%5hu",
		&(rSniffer.ucModule),
		&(rSniffer.ucAction),
		&(rSniffer.ucFilter),
		&(rSniffer.ucOperation),
		&(rSniffer.u2Condition[0]),
		&(rSniffer.u2Condition[1]),
		&(rSniffer.u2Condition[2]),
		&(rSniffer.u2Condition[3]),
		&(rSniffer.u2Condition[4]),
		&(rSniffer.u2Condition[5]),
		&(rSniffer.u2Condition[6]));

	if (i4Recv == 10) {
		if (rSniffer.ucModule == MAC_ICS_MODE) {
			DBGLOG(REQ, DEBUG, "An ICS cmd");
			rStatus = kalIoctl(prGlueInfo, wlanoidSetIcsSniffer,
				&rSniffer, sizeof(rSniffer), &u4BufLen);
			if (rStatus != WLAN_STATUS_SUCCESS)
				return -1;
		} else {
			/* reserve for PSS sniffer and system overall setting*/
			DBGLOG(REQ, ERROR, "Not an ICS cmd");
		}
	} else if (i4Recv == 11) {
#if ((CFG_SUPPORT_ICS == 1) || (CFG_SUPPORT_PHY_ICS == 1))
		if (rSniffer.ucModule == PHY_ICS_MODE) {
			DBGLOG(REQ, DEBUG, "An PHY ICS cmd");
			if (rSniffer.u2Condition[3] < 256) {
				prAdapter->fgEnPhyICS = TRUE;
				rStatus = kalIoctl(prGlueInfo,
					wlanoidSetIcsSniffer,
					&rSniffer, sizeof(rSniffer),
					&u4BufLen);
				if (rStatus != WLAN_STATUS_SUCCESS)
					return -1;
			} else {
				DBGLOG(REQ, ERROR,
				"PHY ICS partition must less than 0xff");
			}
		}
#endif /* #if CFG_SUPPORT_PHY_ICS */
	} else {
		DBGLOG(REQ, ERROR,
			"SNIFFER CMD: Number of PARAMETERS is WRONG\n");
	}
	return i4BytesWritten;
}
#endif /* #if ((CFG_SUPPORT_ICS == 1) || (CFG_SUPPORT_PHY_ICS == 1)) */
#if (CFG_SUPPORT_PHY_ICS == 1)
int priv_driver_phyics_eventon(struct net_device *prNetDev,
				  char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Recv = 0;
	int8_t *this_char = NULL;
	struct PARAM_CUSTOM_PHYICS_EVENT_STRUCT rPhyicsEvent;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		return -1;
	this_char++;

	kalMemZero(&rPhyicsEvent,
		sizeof(struct PARAM_CUSTOM_PHYICS_EVENT_STRUCT));
	i4Recv = sscanf(this_char,
		"%3hhu-%3hhu-%4hx-%8x",
		&(rPhyicsEvent.ucBandIdx),
		&(rPhyicsEvent.ucPartition),
		&(rPhyicsEvent.u2EventGroup),
		&(rPhyicsEvent.u4EventID));

	if (i4Recv == 4) {
		DBGLOG(REQ, DEBUG, "An PHY ICS event on cmd");
		if (rPhyicsEvent.u2EventGroup < 256) {
			rStatus = kalIoctl(prGlueInfo,
				wlanoidSetPhyIcsEventOn,
				&rPhyicsEvent, sizeof(rPhyicsEvent),
				&u4BufLen);
			if (rStatus != WLAN_STATUS_SUCCESS)
				return -1;
		} else {
			DBGLOG(REQ, ERROR,
			"PHY ICS Event Group must less than 0xff");
		}
	} else {
		DBGLOG(REQ, ERROR,
			"PHY ICS CMD: Number of PARAMETERS is WRONG\n");
	}
	return i4BytesWritten;
}
int priv_driver_phyics_start(struct net_device *prNetDev,
				  char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Recv = 0;
	int8_t *this_char = NULL;
	struct PARAM_CUSTOM_PHYICS_START_STRUCT rPhyicsStart;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		return -1;
	this_char++;

	kalMemZero(&rPhyicsStart,
		sizeof(struct PARAM_CUSTOM_PHYICS_START_STRUCT));
	i4Recv = sscanf(this_char,
		"%5hu-%5hu",
		&(rPhyicsStart.u2Action),
		&(rPhyicsStart.u2Timer));

	if (i4Recv == 2) {
		DBGLOG(REQ, DEBUG, "An PHY ICS start cmd");
		if (rPhyicsStart.u2Action < 2) {
			rStatus = kalIoctl(prGlueInfo,
				wlanoidSetPhyIcsStart,
				&rPhyicsStart, sizeof(rPhyicsStart),
				&u4BufLen);
			if (rStatus != WLAN_STATUS_SUCCESS)
				return -1;
		} else {
			DBGLOG(REQ, ERROR,
			"PHY ICS Action must less than 2");
		}
	} else {
		DBGLOG(REQ, ERROR,
			"PHY ICS CMD: Number of PARAMETERS is WRONG\n");
	}
	return i4BytesWritten;
}

#endif /* CFG_SUPPORT_PHY_ICS */

#ifdef CFG_SUPPORT_SNIFFER_RADIOTAP
int priv_driver_set_monitor(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Recv = 0;
	int8_t *this_char = NULL;
	uint8_t ucBandIdx, ucBand, ucPriChannel, ucChannelWidth;
	uint8_t ucChannelS1, ucChannelS2, ucSco, fgDropFcsErrorFrame;
	uint16_t u2Aid;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		return -1;
	this_char++;

	DBGLOG(REQ, LOUD, "string = %s\n", this_char);

	i4Recv = sscanf(this_char,
			"%3hhu-%3hhu-%3hhu-%3hhu-%3hhu-%3hhu-%3hhu-%3hhu-%5hu",
			&ucBandIdx, &ucBand, &ucPriChannel,
			&ucChannelWidth, &ucChannelS1, &ucChannelS2,
			&ucSco, &fgDropFcsErrorFrame, &u2Aid);

	if (i4Recv == 9) {
		prGlueInfo->ucBandIdx = ucBandIdx;
		prGlueInfo->ucBand = ucBand;
		prGlueInfo->ucPriChannel = ucPriChannel;
		prGlueInfo->ucChannelWidth = ucChannelWidth;
		prGlueInfo->ucChannelS1 = ucChannelS1;
		prGlueInfo->ucChannelS2 = ucChannelS2;
		prGlueInfo->ucSco = ucSco;
		prGlueInfo->fgDropFcsErrorFrame = fgDropFcsErrorFrame;
		prGlueInfo->u2Aid = u2Aid;

		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
			"Apply BnIdx %d\n", prGlueInfo->ucBandIdx);

		rStatus = kalIoctl(prGlueInfo, wlanoidSetMonitor,
			NULL, 0, &u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;
	} else {
		DBGLOG(REQ, ERROR, "iwpriv wlanXX driver monitor=Option\n");
		DBGLOG(REQ, ERROR,
			"Option:[BnIdx]-[Bn]-[ChP]-[BW]-[ChS1]-[ChS2]-[Sco]-[dropFcsErr]-[AID]\n");
		DBGLOG(REQ, ERROR, "[BnIdx]Band Index\n");
		DBGLOG(REQ, ERROR, "[Bn]2G=1, 5G=2, 6G=3\n");
		DBGLOG(REQ, ERROR, "[ChP]Primary Channel\n");
		DBGLOG(REQ, ERROR, "[BW]BW20=0, BW40=0, BW80=1, BW160=2, BW80P80=3, BW320=6\n");
		DBGLOG(REQ, ERROR, "[ChS1]Center1 Channel\n");
		DBGLOG(REQ, ERROR, "[ChS2]Center2 Channel\n");
		DBGLOG(REQ, ERROR, "[Sco]Secondary Channel Offset\n");
		DBGLOG(REQ, ERROR, "[dropFcsErr]Drop FCS Error\n");
		DBGLOG(REQ, ERROR, "[AID]OFDMA AID\n");

		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
					"Wrong param\n");
	}

	return i4BytesWritten;
}
#endif

#ifdef CFG_SUPPORT_UNIFIED_COMMAND
int priv_driver_set_unified_fixed_rate(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4WCID = 0;
	uint32_t u4Mode = 0, u4Bw = 0, u4Mcs = 0, u4Nss = 0;
	uint16_t u2HeLtf = 0;
	uint32_t u4SGI = 0, u4Preamble = 0, u4STBC = 0, u4LDPC = 0, u4SpeEn = 0;
	int32_t i4Recv = 0;
	int8_t *this_char = NULL;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		return -1;
	this_char++;

	DBGLOG(REQ, LOUD, "string = %s\n", this_char);

	i4Recv = sscanf(this_char,
			"%10u-%10u-%10u-%10u-%10u-%10u-%10u-%10u-%10u-%10u-%5hu",
			&u4WCID, &u4Mode, &u4Bw, &u4Mcs,
			&u4Nss, &u4SGI, &u4Preamble, &u4STBC,
			&u4LDPC, &u4SpeEn, &u2HeLtf);

	DBGLOG(REQ, LOUD, "u4WCID=%d\nu4Mode=%d\nu4Bw=%d\n",
	       u4WCID, u4Mode, u4Bw);
	DBGLOG(REQ, LOUD, "u4Mcs=%d\nu4Nss=%d\nu4SGI=%d\n",
	       u4Mcs, u4Nss, u4SGI);
	DBGLOG(REQ, LOUD, "u4Preamble=%d\nu4STBC=%d\n",
	       u4Preamble, u4STBC);
	DBGLOG(REQ, LOUD, "u4LDPC=%d\nu4SpeEn=%d\nu2HeLtf=%d\n",
	       u4LDPC, u4SpeEn, (u2HeLtf));

	if (i4Recv == 11) {
		struct UNI_CMD_RA_SET_FIXED_RATE_V1 rate;

		kalMemSet(&rate, 0, sizeof(rate));

#define HT_LDPC BIT(0)
#define VHT_LDPC BIT(1)
#define HE_LDPC BIT(2)

		rate.u2WlanIdx = u4WCID;
		rate.u2HeLtf = u2HeLtf;
		rate.u2ShortGi = u4SGI;
		rate.u1PhyMode = u4Mode;
		rate.u1Stbc = u4STBC;
		rate.u1Bw = u4Bw;
		if (u4LDPC)
			rate.u1Ecc = HT_LDPC | VHT_LDPC | HE_LDPC;
		else
			rate.u1Ecc = 0;
		rate.u1Mcs = u4Mcs;
		rate.u1Nss = u4Nss;
		rate.u1Spe = u4SpeEn;
		rate.u1ShortPreamble = u4Preamble;

		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
			"Apply WCID %d\n", u4WCID);

		rStatus = kalIoctl(prGlueInfo, wlanoidSetFixRate,
					   &rate, sizeof(rate), &u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;
	} else {
		DBGLOG(REQ, ERROR, "iwpriv wlanXX driver FixedRate=Option\n");
		DBGLOG(REQ, ERROR,
			"Option:[WCID]-[Mode]-[BW]-[MCS]-[Nss]-[SGI]-[Preamble]-[STBC]-[LDPC]-[SPE_EN]-[HeLtf]\n");
		DBGLOG(REQ, ERROR, "[WCID]Wireless Client ID\n");
		DBGLOG(REQ, ERROR,
			"[Mode]CCK=0, OFDM=1, HT=2, GF=3, VHT=4, PLR=5, HE_SU=8, HE_ER_SU=9, HE_TRIG=10, HE_MU=11, EHT_ER=13, EHT_TB=14, EHT_SU and EHT_MU=15\n");
		DBGLOG(REQ, ERROR, "[BW]BW20=0, BW40=1, BW80=2,BW160=3 BW320=4\n");
		DBGLOG(REQ, ERROR,
		       "[MCS]CCK=0~3, OFDM=0~7, HT=0~32, VHT=0~9 HE=0~11 EHT=0~13 EHT_ER=14~15\n");
		DBGLOG(REQ, ERROR, "[Nss]1~8\n");
		DBGLOG(REQ, ERROR, "[GI]HT/VHT: 0:Long, 1:Short, ");
		DBGLOG(REQ, ERROR,
			"HE: SGI=0(0.8us), MGI=1(1.6us), LGI=2(3.2us)\n");
		DBGLOG(REQ, ERROR, "[Preamble]Long=0, Other=Short\n");
		DBGLOG(REQ, ERROR, "[STBC]Enable=1, Disable=0\n");
		DBGLOG(REQ, ERROR, "[LDPC]BCC=0, LDPC=1\n");
		DBGLOG(REQ, ERROR, "[HE-LTF]1X=0, 2X=1, 4X=2\n");
		DBGLOG(REQ, ERROR, "[HE-ER-DCM]Enable=1, Disable=0\n");
		DBGLOG(REQ, ERROR, "[HE-ER-106]106-tone=1\n");

		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
					"Wrong param\n");
	}

	return i4BytesWritten;
}

int priv_driver_set_unified_auto_rate(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4WCID = 0;
	uint8_t ucAutoRateEn = 0, ucMode = 0;
	int32_t i4Recv = 0;
	int8_t *this_char = NULL;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		return -1;
	this_char++;

	DBGLOG(REQ, LOUD, "string = %s\n", this_char);

	i4Recv = sscanf(this_char, "%10u-%3hhu-%3hhu",
			&u4WCID, &ucAutoRateEn, &ucMode);

	DBGLOG(REQ, LOUD, "u4WCID=%d\nucAutoRateEn=%d\nucMode=%d\n",
	       u4WCID, ucAutoRateEn, ucMode);


	if (i4Recv == 3) {
		struct UNI_CMD_RA_SET_AUTO_RATE rate;

		kalMemSet(&rate, 0, sizeof(rate));
		rate.u2WlanIdx = u4WCID;
		rate.u1AutoRateEn = ucAutoRateEn;
		rate.u1Mode = ucMode;

		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
			"Apply WCID %d\n", u4WCID);

		rStatus = kalIoctl(prGlueInfo, wlanoidSetAutoRate,
					   &rate, sizeof(rate), &u4BufLen);
		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;
	} else {
		DBGLOG(INIT, ERROR, "iwpriv wlanXX driver AutoRate=Option\n");
		DBGLOG(INIT, ERROR,
			"Option:[WCID]-[AutoRateEn]-[Mode]\n");
		DBGLOG(INIT, ERROR, "[WCID]Wireless Client ID\n");
		DBGLOG(INIT, ERROR, "[AutoRateEn]\n");
		DBGLOG(INIT, ERROR, "[Mode]\n");

		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
					"Wrong param\n");
	}

	return i4BytesWritten;
}

#if (CFG_SUPPORT_802_11BE_MLO == 1)
int priv_driver_set_unified_mlo_agc_tx(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int8_t *this_char = NULL;
	int32_t i4Recv = 0;
	uint32_t u4MldRecIdx = 0, u4MldRecLinkIdx = 0, u4AcIdx = 0;
	uint32_t u4DispPolTx = 0, u4DispRatioTx = 0, u4DispOrderTx = 0;
	uint32_t u4DispMgfTx = 0;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	struct UNI_CMD_MLO_MLD_REC_LINK_AGC_TX mlo;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	kalMemSet(&mlo, 0, sizeof(mlo));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		return -1;
	this_char++;

	DBGLOG(REQ, LOUD, "string = %s\n", this_char);

	i4Recv = sscanf(this_char, "%10u:%10u:%10u:%10u:%10u:%10u:%10u",
			&u4MldRecIdx, &u4MldRecLinkIdx, &u4AcIdx,
			&u4DispPolTx, &u4DispMgfTx, &u4DispRatioTx,
			&u4DispOrderTx);

	DBGLOG(REQ, ERROR, "MldRecIdx=%d,LinkIdx=%d,AcIdx=%d\n",
	       u4MldRecIdx, u4MldRecLinkIdx, u4AcIdx);
	DBGLOG(REQ, ERROR, "Pol=%d,Mgf=%d,Ratio=%d,Order=%d\n",
	       u4DispPolTx, u4DispMgfTx, u4DispRatioTx, u4DispOrderTx);

	if (i4Recv == 7) {
		if (u4MldRecIdx >= MAX_MLO_MGMT_SUPPORT_MLD_NUM) {
			DBGLOG(REQ, ERROR, "MldIdx should be less than %u\n",
				MAX_MLO_MGMT_SUPPORT_MLD_NUM);
			return -1;
		}
		if (u4MldRecLinkIdx >= MLD_LINK_MAX) {
			DBGLOG(REQ, ERROR, "Link should be less than %u\n",
				MLD_LINK_MAX);
			return -1;
		}
		if (u4AcIdx >= MAX_MLO_MGMT_SUPPORT_AC_NUM) {
			DBGLOG(REQ, ERROR, "Ac should less be than %u\n",
				MAX_MLO_MGMT_SUPPORT_AC_NUM);
			return -1;
		}
		mlo.u1MldRecIdx = (uint8_t)u4MldRecIdx;
		mlo.u1MldRecLinkIdx = (uint8_t)u4MldRecLinkIdx;
		mlo.u1AcIdx = (uint8_t)u4AcIdx;
		mlo.u1DispPolTx = (uint8_t)u4DispPolTx;
		mlo.u1DispRatioTx = (uint8_t)u4DispRatioTx;
		mlo.u1DispOrderTx = (uint8_t)u4DispOrderTx;
		mlo.u2DispMgfTx = (uint16_t)u4DispMgfTx;

		rStatus = kalIoctl(prGlueInfo, wlanoidSetMloAgcTx,
					&mlo, sizeof(mlo), &u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;
	} else {
		DBGLOG(REQ, ERROR, "iwpriv wlanX driver mloagctx=Option\n");
		DBGLOG(REQ, ERROR,
		"Option=[MldRec]:[Link]:[Ac]:[Pol]:[Ratio]:[Order]:[Mgf]\n");
	}

	return i4BytesWritten;
}	/* priv_driver_set_unified_mlo_agc_tx */

int priv_driver_get_unified_mld_rec(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int8_t *this_char = NULL;
	struct PARAM_MLD_REC mld;
	uint32_t u4MldRecIdx = 0;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	struct CHIP_DBG_OPS *prChipDbg;
	uint32_t *pu4Handle;
	int rc;

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;
	ASSERT(prAdapter);

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		return -1;
	this_char++;

	DBGLOG(REQ, LOUD, "string = %s\n", this_char);

	rc = kstrtou32(this_char, 0, &(u4MldRecIdx));

	if (rc)
		return -1;

	DBGLOG(REQ, ERROR, "MldRecIdx=%d\n", u4MldRecIdx);

	if (u4MldRecIdx >= MAX_MLO_MGMT_SUPPORT_MLD_NUM) {
		DBGLOG(REQ, ERROR, "MldIdx should be less than %u\n",
			MAX_MLO_MGMT_SUPPORT_MLD_NUM);
		return -1;
	}

	mld.u1MldRecIdx = (uint8_t)u4MldRecIdx;

	rStatus = kalIoctl(prGlueInfo, wlanoidGetMldRec,
				&mld, sizeof(mld), &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS)
		return -1;

	wlanGetChipDbgOps(prAdapter, &pu4Handle);
	prChipDbg = (struct CHIP_DBG_OPS *)pu4Handle;

	if (prChipDbg && prChipDbg->show_mld_info)
		i4BytesWritten = prChipDbg->show_mld_info(
			prAdapter, pcCommand, i4TotalLen, &mld);

	return i4BytesWritten;
} /* priv_driver_get_unified_mld_rec */

#if (CFG_MLO_DUPTX_EN == 1)
int priv_driver_set_unified_mlo_duptx(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	uint8_t ucDuptxEn = 0;
	int32_t u4Ret = 0;
	uint8_t ucBssIndex;
	struct ADAPTER *prAdapter = NULL;
	struct STA_RECORD *prStaRec = NULL;
	struct MLD_STA_RECORD *prMldStaRec = NULL;
	struct UNI_CMD_MLD_DUP_TX_EN mlo;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	kalMemSet(&mlo, 0, sizeof(mlo));

	prAdapter = prGlueInfo->prAdapter;
	ucBssIndex = wlanGetBssIdx(prNetDev);

	prStaRec = aisGetStaRecOfAP(prAdapter, ucBssIndex);
	if (!prStaRec) {
		DBGLOG(REQ, ERROR, "prStaRec is NULL\n");
		return -1;
	}

	prMldStaRec = mldStarecGetByStarec(prAdapter, prStaRec);
	if (!prMldStaRec) {
		DBGLOG(REQ, ERROR, "prMldStaRec is NULL\n");
		return -1;
	}

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);

	if (i4Argc >= 2) {
		u4Ret = kalkStrtou8(apcArgv[1], 0, &ucDuptxEn);
		if (u4Ret != 0) {
			DBGLOG(REQ, ERROR,
				"Invalid duptx val:%s\n", apcArgv[1]);
			return -1;
		}
		if (ucDuptxEn == 0 || ucDuptxEn == 1) {
			//Enable DupTx
			mlo.ucOperation = 0;
			mlo.ucPleDupTxEn = ucDuptxEn;
			mlo.u2MldIdx = prMldStaRec->u2PrimaryMldId;
			mlo.ucAcIdx = 0;
			mlo.ucAcEn = 0;
		} else {
			DBGLOG(REQ, ERROR, "duptx value must be 0 or 1\n");
			return -1;
		}
		rStatus = kalIoctl(prGlueInfo, wlanoidSetMloDupTx,
					&mlo, sizeof(mlo), &u4BufLen);
		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;
	} else {
		DBGLOG(REQ, ERROR, "iwpriv wlanX driver mloduptx 0/1\n");
	}

	return 0;
}	/* priv_driver_set_unified_mlo_duptx */

int priv_driver_set_unified_mlo_duptx_config(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t u4Ret = 0;
	uint8_t ucTidIdx;
	uint8_t ucAcEn;
	uint8_t ucBssIndex;
	struct UNI_CMD_MLD_DUP_TX_EN mlo;
	struct ADAPTER *prAdapter = NULL;
	struct STA_RECORD *prStaRec = NULL;
	struct MLD_STA_RECORD *prMldStaRec = NULL;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	kalMemSet(&mlo, 0, sizeof(mlo));

	prAdapter = prGlueInfo->prAdapter;
	ucBssIndex = wlanGetBssIdx(prNetDev);

	prStaRec = aisGetStaRecOfAP(prAdapter, ucBssIndex);
	if (!prStaRec) {
		DBGLOG(REQ, ERROR, "prStaRec is NULL\n");
		return -1;
	}

	prMldStaRec = mldStarecGetByStarec(prAdapter, prStaRec);
	if (!prMldStaRec) {
		DBGLOG(REQ, ERROR, "prMldStaRec is NULL\n");
		return -1;
	}

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);

	if (i4Argc >= 3) {
		u4Ret = kalkStrtou8(apcArgv[1], 0, &ucTidIdx);
		if (u4Ret != 0) {
			DBGLOG(REQ, ERROR, "Invalid ucTidIdx: %s/AC is %i\n"
				, apcArgv[2], aucTid2ACI[ucTidIdx]);
			return -1;
		}
		u4Ret = kalkStrtou8(apcArgv[2], 0, &ucAcEn);
		if (u4Ret != 0) {
			DBGLOG(REQ, ERROR, "Invalid AcEn: %s\n", apcArgv[3]);
			return -1;
		}
		// Set per peer config
		mlo.ucOperation = 1;
		mlo.ucPleDupTxEn = 0;
		mlo.u2MldIdx = prMldStaRec->u2PrimaryMldId;
		mlo.ucAcIdx = aucTid2ACI[ucTidIdx];
		mlo.ucAcEn = ucAcEn;

		rStatus = kalIoctl(prGlueInfo, wlanoidSetMloDupTx,
						 &mlo, sizeof(mlo), &u4BufLen);
		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;
	} else {
		DBGLOG(REQ, ERROR,
			"Usage: iwpriv wlanX driver mloduptx_config <MldIdx> <AcIdx> <AcEn>\n");
		return -1;
	}
	return 0;
}	/* priv_driver_set_unified_mlo_duptx */

int priv_driver_get_unified_mlo_duptx_info(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	uint8_t ucBssIndex;
	struct UNI_EVENT_SHOW_DUPTX_INFO mlo;
	struct ADAPTER *prAdapter = NULL;
	struct STA_RECORD *prStaRec = NULL;
	struct MLD_STA_RECORD *prMldStaRec = NULL;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	kalMemSet(&mlo, 0, sizeof(mlo));

	prAdapter = prGlueInfo->prAdapter;
	ucBssIndex = wlanGetBssIdx(prNetDev);

	prStaRec = aisGetStaRecOfAP(prAdapter, ucBssIndex);
	if (!prStaRec) {
		DBGLOG(REQ, ERROR, "prStaRec is NULL\n");
		return -1;
	}

	prMldStaRec = mldStarecGetByStarec(prAdapter, prStaRec);
	if (!prMldStaRec) {
		DBGLOG(REQ, ERROR, "prMldStaRec is NULL\n");
		return -1;
	}

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);

	// Set per peer config
	mlo.u2MldIdx = prMldStaRec->u2PrimaryMldId;

	rStatus = kalIoctl(prGlueInfo, wlanoidGetMloDupTxInfo,
						&mlo, sizeof(mlo), &u4BufLen);
	if (rStatus != WLAN_STATUS_SUCCESS)
		return -1;

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"\nMLO DupTx Info\n");
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"DupTx    : %u\n", mlo.ucPleDupTxEn);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"MLDIDX   : %u\n", mlo.u2MldIdx);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"TID [0/1/2/3] : %u/%u/%u/%u\n",
		mlo.ucAc1En, mlo.ucAc0En, mlo.ucAc0En, mlo.ucAc1En);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"TID [4/5/6/7] : %u/%u/%u/%u\n",
		mlo.ucAc2En, mlo.ucAc2En, mlo.ucAc3En, mlo.ucAc3En);

	return i4BytesWritten;
}	/* priv_driver_get_unified_mlo_duptx_info */
#endif /* CFG_MLO_DUPTX_EN */
#endif

#else
int priv_driver_set_fixed_rate(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	/* INT_32 u4Ret = 0; */
	uint32_t u4WCID = 0;
	int32_t i4Recv = 0;
	int8_t *this_char = NULL;
	uint32_t u4Id = 0xa0610000;
	uint32_t u4Id2 = 0xa0600000;
	static uint8_t fgIsUseWCID = FALSE;
	struct FIXED_RATE_INFO rFixedRate;
	struct PARAM_CUSTOM_SW_CTRL_STRUCT rSwCtrlInfo;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		return -1;
	this_char++;
	kalMemZero(&rFixedRate, sizeof(struct FIXED_RATE_INFO));
	DBGLOG(REQ, LOUD, "string = %s\n", this_char);

	if (strnicmp(this_char, "auto", strlen("auto")) == 0) {
		i4Recv = 1;
	} else if (strnicmp(this_char, "UseWCID", strlen("UseWCID")) == 0) {
		i4Recv = 2;
		fgIsUseWCID = TRUE;
	} else if (strnicmp(this_char, "ApplyAll", strlen("ApplyAll")) == 0) {
		i4Recv = 3;
		fgIsUseWCID = FALSE;
	} else {
		i4Recv = sscanf(this_char,
			"%10u-%10u-%10u-%10u-%10u-%10u-%10u-%10u-%10u-%10u-%10u-%10u-%10u",
			&(u4WCID),
			&(rFixedRate.u4Mode),
			&(rFixedRate.u4Bw),
			&(rFixedRate.u4Mcs),
			&(rFixedRate.u4VhtNss),
			&(rFixedRate.u4SGI),
			&(rFixedRate.u4Preamble),
			&(rFixedRate.u4STBC),
			&(rFixedRate.u4LDPC),
			&(rFixedRate.u4SpeEn),
			&(rFixedRate.u4HeLTF),
			&(rFixedRate.u4HeErDCM),
			&(rFixedRate.u4HeEr106t));

		DBGLOG(REQ, LOUD, "u4WCID=%d\nu4Mode=%d\nu4Bw=%d\n", u4WCID,
			rFixedRate.u4Mode, rFixedRate.u4Bw);
		DBGLOG(REQ, LOUD, "u4Mcs=%d\nu4VhtNss=%d\nu4GI=%d\n",
			rFixedRate.u4Mcs,
			rFixedRate.u4VhtNss, rFixedRate.u4SGI);
		DBGLOG(REQ, LOUD, "u4Preamble=%d\nu4STBC=%d\n",
			rFixedRate.u4Preamble,
			rFixedRate.u4STBC);
		DBGLOG(REQ, LOUD, "u4LDPC=%d\nu4SpeEn=%d\nu4HeLTF=%d\n",
			rFixedRate.u4LDPC, rFixedRate.u4SpeEn,
			rFixedRate.u4HeLTF);
		DBGLOG(REQ, LOUD, "u4HeErDCM=%d\nu4HeEr106t=%d\n",
			rFixedRate.u4HeErDCM, rFixedRate.u4HeEr106t);
		DBGLOG(REQ, LOUD, "fgIsUseWCID=%d\n", fgIsUseWCID);
	}

	if (i4Recv == 1) {
		rSwCtrlInfo.u4Id = u4Id2;
		rSwCtrlInfo.u4Data = 0;

		rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSetSwCtrlWrite,
				   &rSwCtrlInfo, sizeof(rSwCtrlInfo),
				   &u4BufLen, ucBssIndex);

		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;
	} else if (i4Recv == 2 || i4Recv == 3) {
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
			"Update fgIsUseWCID %d\n", fgIsUseWCID);
	} else if (i4Recv == 10 || i4Recv == 13) {
		rSwCtrlInfo.u4Id = u4Id;
		if (fgIsUseWCID && u4WCID < prAdapter->ucWtblEntryNum &&
			prAdapter->rWifiVar.arWtbl[u4WCID].ucUsed) {
			rSwCtrlInfo.u4Id |= u4WCID;
			rSwCtrlInfo.u4Id |= BIT(8);
			i4BytesWritten = kalSnprintf(
				pcCommand, i4TotalLen,
				"Apply WCID %d\n", u4WCID);
		} else {
			i4BytesWritten = kalSnprintf(
				pcCommand, i4TotalLen, "Apply All\n");
		}

		if (rFixedRate.u4Mode >= TX_RATE_MODE_HE_SU) {
			if (i4Recv == 10) {
				/* Give default value */
				rFixedRate.u4HeLTF = HE_LTF_2X;
				rFixedRate.u4HeErDCM = 0;
				rFixedRate.u4HeEr106t = 0;
			}
			/* check HE-LTF and HE GI combinations */
			if (WLAN_STATUS_SUCCESS !=
				nicRateHeLtfCheckGi(&rFixedRate))
				return -1;

			/* check DCM limitation */
			if (rFixedRate.u4HeErDCM) {
				if ((rFixedRate.u4STBC) ||
					(rFixedRate.u4VhtNss > 2))
					return -1;

				if ((rFixedRate.u4Mcs > 4) ||
					(rFixedRate.u4Mcs == 2))
					return -1;
			}

			/* check ER_SU limitation */
			if (rFixedRate.u4Mode == TX_RATE_MODE_HE_ER) {
				if ((rFixedRate.u4Bw > 0) ||
					(rFixedRate.u4VhtNss > 1))
					return -1;

				if (rFixedRate.u4HeEr106t) {
					if (rFixedRate.u4Mcs > 0)
						return -1;
				} else {
					if (rFixedRate.u4Mcs > 2)
						return -1;
				}
			}
		}

		rStatus = nicSetFixedRateData(&rFixedRate, &rSwCtrlInfo.u4Data);

		if (rStatus == WLAN_STATUS_SUCCESS) {
			rStatus = kalIoctlByBssIdx(prGlueInfo,
					   wlanoidSetSwCtrlWrite,
					   &rSwCtrlInfo, sizeof(rSwCtrlInfo),
					   &u4BufLen, ucBssIndex);
		}

		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;
	} else {
		DBGLOG(REQ, ERROR, "iwpriv wlanXX driver FixedRate=Option\n");
		DBGLOG(REQ, ERROR, "Option support 10 or 13 parameters\n");
		DBGLOG(REQ, ERROR,
		       "Option:[WCID]-[Mode]-[BW]-[MCS]-[VhtHeNss]-[GI]-[Preamble]-[STBC]-[LDPC]-[SPE_EN]\n");
		DBGLOG(REQ, ERROR,
			"13 param support another [HE-LTF]-[HE-ER-DCM]-[HE-ER-106]\n");
		DBGLOG(REQ, ERROR, "[WCID]Wireless Client ID\n");
		DBGLOG(REQ, ERROR, "[Mode]CCK=0, OFDM=1, HT=2, GF=3, VHT=4");
		DBGLOG(REQ, ERROR,
			"PLR=5, HE_SU=8, HE_ER_SU=9, HE_TRIG=10, HE_MU=11\n");
		DBGLOG(REQ, ERROR, "[BW]BW20=0, BW40=1, BW80=2,BW160=3\n");
		DBGLOG(REQ, ERROR,
		       "[MCS]CCK=0~3, OFDM=0~7, HT=0~32, VHT=0~9, HE=0~11\n");
		DBGLOG(REQ, ERROR, "[VhtHeNss]1~8, Other=ignore\n");
		DBGLOG(REQ, ERROR, "[GI]HT/VHT: 0:Long, 1:Short, ");
		DBGLOG(REQ, ERROR,
			"HE: SGI=0(0.8us), MGI=1(1.6us), LGI=2(3.2us)\n");
		DBGLOG(REQ, ERROR, "[Preamble]Long=0, Other=Short\n");
		DBGLOG(REQ, ERROR, "[STBC]Enable=1, Disable=0\n");
		DBGLOG(REQ, ERROR, "[LDPC]BCC=0, LDPC=1\n");
		DBGLOG(REQ, ERROR, "[HE-LTF]1X=0, 2X=1, 4X=2\n");
		DBGLOG(REQ, ERROR, "[HE-ER-DCM]Enable=1, Disable=0\n");
		DBGLOG(REQ, ERROR, "[HE-ER-106]106-tone=1\n");
	}

	return i4BytesWritten;
}
#endif

#if (CFG_GET_CCA_CMD == 1)
int priv_driver_get_edcca_time(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct PARAM_HW_MIB_INFO *prParamMibInfo;
	uint32_t u4BandIdx = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4BytesWritten = 0;
	uint32_t u4BufLen = 0;
	int32_t u4Ret = 0;
	struct ADAPTER *prAdapter = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	struct MIB_STATS *prMibStats = NULL;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc == 1)
		u4BandIdx = 0;
	else if (i4Argc >= 2)
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4BandIdx);

	if (u4BandIdx >= ENUM_BAND_NUM)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo)
		return -1;

	prAdapter = prGlueInfo->prAdapter;
	if (!prAdapter)
		return -1;

	prMibStats = &prAdapter->rMibStats[u4BandIdx];
	if (!prMibStats)
		return -1;

	prParamMibInfo = (struct PARAM_HW_MIB_INFO *)kalMemAlloc(
		sizeof(struct PARAM_HW_MIB_INFO), VIR_MEM_TYPE);
	if (!prParamMibInfo)
		return -1;

	prParamMibInfo->u2Index = (uint16_t)u4BandIdx;
	prParamMibInfo->u2TagCount = 1;

	SET_BITMAP(prParamMibInfo->au4TagBitmap, UNI_CMD_MIB_CNT_P_CCA_TIME);

	rStatus = kalIoctl(prAdapter->prGlueInfo, wlanoidQueryMibInfo,
		prParamMibInfo, sizeof(struct PARAM_HW_MIB_INFO), &u4BufLen);

	DBGLOG(REQ, LOUD, "rStatus %u\n", rStatus);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		kalMemFree(prParamMibInfo, VIR_MEM_TYPE,
			   sizeof(struct PARAM_HW_MIB_INFO));
		return -1;
	}

	i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
				"%u\n", (uint32_t) prMibStats->u4PCcaTime);

	kalMemFree(prParamMibInfo, VIR_MEM_TYPE,
		sizeof(struct PARAM_HW_MIB_INFO));

	return i4BytesWritten;
}
#endif /* CFG_GET_CCA_CMD */

#ifdef CFG_SUPPORT_UNIFIED_COMMAND
int priv_driver_set_pp_cap_ctrl(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4pp_mgmt_en = 0, u4pp_ctrl = 0;
	uint32_t u4pp_bitmap = 0, u4pp_mgmt = 0;
	int32_t i4Recv = 0;
	int8_t *this_char = NULL;
	uint8_t u1DbdcIdx = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		return -1;
	this_char++;

	DBGLOG(REQ, LOUD, "string = %s\n", this_char);

	i4Recv = sscanf(this_char, "%3hhu-%10u-%10u-%8x-%10u",
			&u1DbdcIdx,
			&u4pp_mgmt_en,
			&u4pp_ctrl,
			&u4pp_bitmap,
			&u4pp_mgmt);
	if (i4Recv == 5) {
		struct UNI_CMD_PP_EN_CTRL_T pp_cap_ctrl;

		kalMemSet(&pp_cap_ctrl, 0, sizeof(pp_cap_ctrl));
		pp_cap_ctrl.u1PpMgmtMode = (uint8_t)u4pp_mgmt;
		pp_cap_ctrl.u1PpCtrl     = (uint8_t)u4pp_ctrl;
		pp_cap_ctrl.u1PpBitMap   = (uint16_t)u4pp_bitmap;
		pp_cap_ctrl.u1DbdcIdx    = (uint8_t)u1DbdcIdx;
		pp_cap_ctrl.u1PpMgmtEn = (uint8_t)u4pp_mgmt_en;

		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
			"pp_mgmt_en=%d\npp_ctrl=%d\npp_bitmap=0x%x\npp_mgmt=%d\n",
			u4pp_mgmt_en, u4pp_ctrl, u4pp_bitmap, u4pp_mgmt);

		rStatus = kalIoctl(prGlueInfo, wlanoidSetPpCap,
					   &pp_cap_ctrl, sizeof(pp_cap_ctrl),
					   &u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;
	} else {
		DBGLOG(REQ, ERROR, "iwpriv wlanXX driver ppcapctrl=Option\n");
		DBGLOG(REQ, ERROR,
			"Option:[automod]-[pp_ctrl]-[pp_bitmap]-[pp_mgmt]\n");

		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
					"Wrong param\n");
	}

	return i4BytesWritten;
}

int priv_driver_set_pp_alg_ctrl(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS, u4BufLen = 0;
	int32_t i4BytesWritten = 0, i4Argc = 0, i4Recv0 = 0, i4Recv1 = 0;
	uint32_t u4PpTimerIntv = 0, u4PpThrX2Val = 0, u4PpThrX2Shf = 0;
	uint32_t u4PpThrX3Val = 0, u4PpThrX3Shf = 0, u4PpThrX4Val = 0;
	uint32_t u4PpThrX4Shf = 0, u4PpThrX5Val = 0, u4PpThrX5Shf = 0;
	uint32_t u4PpThrX6Val = 0, u4PpThrX6Shf = 0, u4PpThrX7Val = 0;
	uint32_t u4PpThrX7Shf = 0, u4PpThrX8Val = 0, u4PpThrX8Shf = 0;
	uint8_t u1PpAction = 0, u1DbdcIdx = 0, u1Reset = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int8_t *this_char = NULL;
	struct UNI_CMD_PP_ALG_CTRL rPpAlgCtrl;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "\x1b[32m command is %s\x1b[m\n"
		, pcCommand);
	DBGLOG(REQ, DEBUG, "\x1b[32m argc is %d, apcArgv[0] = %s\x1b[m\n"
		, i4Argc, *apcArgv);

	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		return -1;

	this_char++;
	DBGLOG(REQ, DEBUG, "\x1b[32m string = %s\x1b[m\n"
		, this_char);

	i4Recv0 = sscanf(this_char, "%3hhu:", &u1PpAction);
	this_char += 2;
	DBGLOG(REQ, DEBUG, "\x1b[32m u1PpAction = %d, i4Recv0 = %d\x1b[m\n"
		, u1PpAction, i4Recv0);

	if (i4Recv0 != 1)
		goto error;

	kalMemZero(&rPpAlgCtrl, sizeof(struct UNI_CMD_PP_ALG_CTRL));
	rPpAlgCtrl.u1PpAction = u1PpAction;

	switch (u1PpAction) {
	case UNI_CMD_PP_ALG_SET_TIMER:
		i4Recv1 = sscanf(this_char, "%3hhu:%10u",
			&u1DbdcIdx,
			&u4PpTimerIntv);

		rPpAlgCtrl.u1DbdcIdx = u1DbdcIdx;
		rPpAlgCtrl.u4PpTimerIntv = u4PpTimerIntv;
		DBGLOG(REQ, DEBUG, "\x1b[32m u1PpAction = %d\x1b[m\n"
			, rPpAlgCtrl.u1PpAction);
		DBGLOG(REQ, DEBUG, "\x1b[32m u4PpTimerIntv = %d\x1b[m\n"
			, rPpAlgCtrl.u4PpTimerIntv);
		DBGLOG(REQ, DEBUG, "\x1b[32m i4Recv1 = %d\x1b[m\n"
			, i4Recv1);

		if (i4Recv1 != 2)
			goto error;

		break;
	case UNI_CMD_PP_ALG_SET_THR:
		i4Recv1 = sscanf(this_char,
			"%3hhu:%10u:%10u:%10u:%10u:%10u:%10u:%10u:%10u:%10u:%10u:%10u:%10u:%10u:%10u",
			&u1DbdcIdx,
			&u4PpThrX2Val,
			&u4PpThrX2Shf,
			&u4PpThrX3Val,
			&u4PpThrX3Shf,
			&u4PpThrX4Val,
			&u4PpThrX4Shf,
			&u4PpThrX5Val,
			&u4PpThrX5Shf,
			&u4PpThrX6Val,
			&u4PpThrX6Shf,
			&u4PpThrX7Val,
			&u4PpThrX7Shf,
			&u4PpThrX8Val,
			&u4PpThrX8Shf);

		rPpAlgCtrl.u1DbdcIdx = u1DbdcIdx;
		rPpAlgCtrl.u4ThrX2_Value = u4PpThrX2Val;
		rPpAlgCtrl.u4ThrX2_Shift = u4PpThrX2Shf;
		rPpAlgCtrl.u4ThrX3_Value = u4PpThrX3Val;
		rPpAlgCtrl.u4ThrX3_Shift = u4PpThrX3Shf;
		rPpAlgCtrl.u4ThrX4_Value = u4PpThrX4Val;
		rPpAlgCtrl.u4ThrX4_Shift = u4PpThrX4Shf;
		rPpAlgCtrl.u4ThrX5_Value = u4PpThrX5Val;
		rPpAlgCtrl.u4ThrX5_Shift = u4PpThrX5Shf;
		rPpAlgCtrl.u4ThrX6_Value = u4PpThrX6Val;
		rPpAlgCtrl.u4ThrX6_Shift = u4PpThrX6Shf;
		rPpAlgCtrl.u4ThrX7_Value = u4PpThrX7Val;
		rPpAlgCtrl.u4ThrX7_Shift = u4PpThrX7Shf;
		rPpAlgCtrl.u4ThrX8_Value = u4PpThrX8Val;
		rPpAlgCtrl.u4ThrX8_Shift = u4PpThrX8Shf;


		DBGLOG(REQ, DEBUG, "\x1b[32m u4PpAction = %d\x1b[m\n"
			, rPpAlgCtrl.u1PpAction);
		DBGLOG(REQ, DEBUG, "\x1b[32m u1DbdcIdx = %d\x1b[m\n"
			, rPpAlgCtrl.u1DbdcIdx);
		DBGLOG(REQ, DEBUG, "\x1b[32m u4ThrX2_Value = %d\x1b[m\n"
			, rPpAlgCtrl.u4ThrX2_Value);
		DBGLOG(REQ, DEBUG, "\x1b[32m u4ThrX2_Shift = %d\x1b[m\n"
			, rPpAlgCtrl.u4ThrX2_Shift);
		DBGLOG(REQ, DEBUG, "\x1b[32m u4ThrX3_Value = %d\x1b[m\n"
			, rPpAlgCtrl.u4ThrX3_Value);
		DBGLOG(REQ, DEBUG, "\x1b[32m u4ThrX3_Shift = %d\x1b[m\n"
			, rPpAlgCtrl.u4ThrX3_Shift);
		DBGLOG(REQ, DEBUG, "\x1b[32m u4ThrX4_Value = %d\x1b[m\n"
			, rPpAlgCtrl.u4ThrX4_Value);
		DBGLOG(REQ, DEBUG, "\x1b[32m u4ThrX4_Shift = %d\x1b[m\n"
			, rPpAlgCtrl.u4ThrX4_Shift);
		DBGLOG(REQ, DEBUG, "\x1b[32m u4ThrX5_Value = %d\x1b[m\n"
			, rPpAlgCtrl.u4ThrX5_Value);
		DBGLOG(REQ, DEBUG, "\x1b[32m u4ThrX5_Shift = %d\x1b[m\n"
			, rPpAlgCtrl.u4ThrX5_Shift);
		DBGLOG(REQ, DEBUG, "\x1b[32m u4ThrX6_Value = %d\x1b[m\n"
			, rPpAlgCtrl.u4ThrX6_Value);
		DBGLOG(REQ, DEBUG, "\x1b[32m u4ThrX6_Shift = %d\x1b[m\n"
			, rPpAlgCtrl.u4ThrX6_Shift);
		DBGLOG(REQ, DEBUG, "\x1b[32m u4ThrX7_Value = %d\x1b[m\n"
			, rPpAlgCtrl.u4ThrX7_Value);
		DBGLOG(REQ, DEBUG, "\x1b[32m u4ThrX7_Shift = %d\x1b[m\n"
			, rPpAlgCtrl.u4ThrX7_Shift);
		DBGLOG(REQ, DEBUG, "\x1b[32m u4ThrX8_Value = %d\x1b[m\n"
			, rPpAlgCtrl.u4ThrX8_Value);
		DBGLOG(REQ, DEBUG, "\x1b[32m u4ThrX8_Shift = %d\x1b[m\n"
			, rPpAlgCtrl.u4ThrX8_Shift);
		DBGLOG(REQ, DEBUG, "\x1b[32m i4Recv1 = %d\x1b[m\n"
			, i4Recv1);

		if (i4Recv1 != 15)
			goto error;

		break;

	case UNI_CMD_PP_ALG_GET_STATISTICS:
		i4Recv1 = sscanf(this_char, "%3hhu:%3hhu",
			&u1DbdcIdx,
			&u1Reset);
		rPpAlgCtrl.u1DbdcIdx = u1DbdcIdx;
		rPpAlgCtrl.u1Reset = u1Reset;

		DBGLOG(REQ, DEBUG, "\x1b[32m u4PpAction = %d\x1b[m\n"
			, rPpAlgCtrl.u1PpAction);
		DBGLOG(REQ, DEBUG, "\x1b[32m u1DbdcIdx = %d\x1b[m\n"
			, rPpAlgCtrl.u1DbdcIdx);
		DBGLOG(REQ, DEBUG, "\x1b[32m u1Reset = %d\x1b[m\n"
			, rPpAlgCtrl.u1Reset);
		DBGLOG(REQ, DEBUG, "\x1b[32m i4Recv1 = %d\x1b[m\n"
			, i4Recv1);

		if (i4Recv1 != 2)
			goto error;

		break;

	default:
		DBGLOG(REQ, ERROR,
			"\x1b[31m u4PpAction = %d is not supported !!\x1b[m\n"
			, rPpAlgCtrl.u1PpAction);
		goto error;

		break;
	}

	i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
	"PpAction=%d\n", rPpAlgCtrl.u1PpAction);

	rStatus = kalIoctl(prGlueInfo, wlanoidSetPpAlgCtrl,
		&rPpAlgCtrl, sizeof(struct UNI_CMD_PP_ALG_CTRL),
		&u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS)
		return -1;
	else
		return i4BytesWritten;

error:
DBGLOG(REQ, ERROR, "\x1b[31m iwpriv wlanXX driver %s \x1b[m\n"
	, pcCommand);
i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "Wrong param\n");

	return i4BytesWritten;
}

int priv_driver_set_hm_alg_ctrl(struct net_device *prNetDev,
					   char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};

	uint8_t u1HmManualModeEn;
	uint8_t u1ForceObss;
	uint8_t u1ForceBT;
	uint8_t u1HmForcePlan;
	uint8_t u1ObssTimePercntg;
	uint8_t u1BTPercntg;

	int32_t i4Recv = 0;
	int8_t *this_char = NULL;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		return -1;
	this_char++;

	DBGLOG(REQ, LOUD, "string = %s\n", this_char);

	i4Recv = sscanf(this_char, "%3hhu-%3hhu-%3hhu-%3hhu-%3hhu-%3hhu",
			&u1HmManualModeEn, &u1ForceObss, &u1ForceBT,
			&u1HmForcePlan, &u1ObssTimePercntg, &u1BTPercntg);
	if (i4Recv == 6) {
		struct UNI_CMD_HM_ALG_CTRL_T hm_alg_ctrl;

		kalMemSet(&hm_alg_ctrl, 0, sizeof(hm_alg_ctrl));
		hm_alg_ctrl.u1HmManualModeEn = u1HmManualModeEn;
		hm_alg_ctrl.u1ForceObss = u1ForceObss;
		hm_alg_ctrl.u1ForceBT = u1ForceBT;
		hm_alg_ctrl.u1HmForcePlan = u1HmForcePlan;
		hm_alg_ctrl.u1ObssTimePercntg = u1ObssTimePercntg;
		hm_alg_ctrl.u1BTPercntg = u1BTPercntg;

		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
			"u1HmManualModeEn=%d\nu1ForceObss=%d\nu1ForceBT=%d\nu1HmForcePlan=%d\nu1ObssTimePercntg=%d\nu1BTPercntg=%d\n",
			u1HmManualModeEn, u1ForceObss, u1ForceBT,
			u1HmForcePlan, u1ObssTimePercntg, u1BTPercntg);

		rStatus = kalIoctl(prGlueInfo, wlanoidSetHmAlg,
					   &hm_alg_ctrl, sizeof(hm_alg_ctrl),
					   &u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;
	} else {
		DBGLOG(REQ, ERROR, "iwpriv wlanXX driver hmcapctrl=Option\n");
		DBGLOG(REQ, ERROR,
			"Option:[ManualMode]-[ForceObss]-[ForceBT]-[u1HmForcePlan]-[u1ObssTimePercntg]-[u1BTPercntg]\n");

		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
					"Wrong param\n");
	}

	return i4BytesWritten;
}

#endif

int priv_driver_set_em_cfg(struct net_device *prNetDev, char *pcCommand,
			int i4TotalLen)
{
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t u4CfgSetNum = 0, u4Ret = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4BufLen;

	struct PARAM_CUSTOM_KEY_CFG_STRUCT rKeyCfgInfo;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);
	prAdapter = prGlueInfo->prAdapter;
	if (prAdapter == NULL)
		return -1; /* WLAN_STATUS_ADAPTER_NOT_READY */

	kalMemZero(&rKeyCfgInfo, sizeof(rKeyCfgInfo));

	wlanCleanAllEmCfgSetting(prAdapter);

	if (i4Argc >= 3) {
		uint8_t	i = 0;

		u4Ret = kalkStrtou32(apcArgv[1], 10, &u4CfgSetNum);

		if (u4Ret != 0) {
			DBGLOG(REQ, ERROR,
			       "apcArgv[2] format fail erro code:%d\n",
			       u4Ret);
			return -1;
		}

		/* set_em_cfg n key_1 value_1 key_2 value_2 ... key_n value_n*/
		if (checkMulOverflow(u4CfgSetNum, 2)) {
			DBGLOG(REQ, ERROR,
				"Set Num(%d) with input arg num(%d) has overflow!\n",
				u4CfgSetNum, i4Argc);
		} else if (u4CfgSetNum * 2 > (i4Argc - 2)) {
			DBGLOG(REQ, ERROR,
			       "Set Num(%d) over input arg num(%d)\n",
			       u4CfgSetNum, i4Argc);
			return -1;
		}

		DBGLOG(REQ, DEBUG, "Total Cfg Num=%d\n", u4CfgSetNum);

		for (i = 0; i < (u4CfgSetNum * 2); i += 2) {

			kalStrnCpy(rKeyCfgInfo.aucKey, apcArgv[2 + i],
				   WLAN_CFG_KEY_LEN_MAX - 1);
			kalStrnCpy(rKeyCfgInfo.aucValue, apcArgv[2 + (i + 1)],
				   WLAN_CFG_VALUE_LEN_MAX - 1);
			rKeyCfgInfo.u4Flag = WLAN_CFG_EM;

			DBGLOG(REQ, DEBUG,
				"Update to driver EM CFG [%s]:[%s],OP:%d\n",
				rKeyCfgInfo.aucKey,
				rKeyCfgInfo.aucValue,
				rKeyCfgInfo.u4Flag);

			rStatus = kalIoctl(prGlueInfo,
				wlanoidSetKeyCfg,
				&rKeyCfgInfo,
				sizeof(rKeyCfgInfo),
				&u4BufLen);

			if (rStatus != WLAN_STATUS_SUCCESS)
				return -1;
		}
	}

	return i4BytesWritten;

}				/* priv_driver_set_cfg_em  */

int priv_driver_get_em_cfg(struct net_device *prNetDev, char *pcCommand,
			int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	struct WLAN_CFG_ENTRY *prWlanCfgEntry;
	int32_t i = 0;
	uint32_t u4Offset = 0;
	uint32_t u4CfgNum = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, DEBUG,
		"command is %s, i4TotalLen=%d\n",
		pcCommand,
		i4TotalLen);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);
	prAdapter = prGlueInfo->prAdapter;

	if (i4Argc >= 1) {

		u4CfgNum = wlanCfgGetTotalCfgNum(prAdapter, WLAN_CFG_EM);

		DBGLOG(REQ, DEBUG,
			   "Total cfg Num:%d\n", u4CfgNum);

		u4Offset += snprintf(pcCommand + u4Offset,
			(i4TotalLen - u4Offset),
			"%d,",
			u4CfgNum);

		for (i = 0; i < u4CfgNum; i++) {
			prWlanCfgEntry = wlanCfgGetEntryByIndex(
				prAdapter,
				i,
				WLAN_CFG_EM);

			if ((!prWlanCfgEntry)
				|| (prWlanCfgEntry->aucKey[0] == '\0'))
				break;

			DBGLOG(REQ, DEBUG,
				"cfg dump:(%s,%s)\n",
				prWlanCfgEntry->aucKey,
				prWlanCfgEntry->aucValue);

			if (u4Offset >= i4TotalLen) {
				DBGLOG(REQ, ERROR,
					"out of bound\n");
				break;
			}

			u4Offset += snprintf(pcCommand + u4Offset,
				(i4TotalLen - u4Offset),
				"%s,%s,",
				prWlanCfgEntry->aucKey,
				prWlanCfgEntry->aucValue);

		}

		pcCommand[u4Offset-1] = '\n';
		pcCommand[u4Offset] = '\0';

	}

	return (int32_t)u4Offset;

}				/* priv_driver_get_cfg_em  */

/*----------------------------------------------------------------------------*/
/*!
 * \brief Supported command format example:
 *	    1. iwpriv wlan0 driver 'set_cfg key val'
 *	    2. iwpriv wlan0 driver 'set_cfg key val1 val2 | key val'
 *	    3. iwpriv wlan0 driver 'set_cfg key val|key val1 val2 val3'
 */
/*----------------------------------------------------------------------------*/
int priv_driver_set_cfg(struct net_device *prNetDev, char *pcCommand,
			int i4TotalLen)
{
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	struct PARAM_CUSTOM_KEY_CFG_STRUCT rKeyCfgInfo;
	char *pucSavedPtr = NULL;
	uint8_t *pucItem = NULL;
	char *delim = "|";

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	prAdapter = prGlueInfo->prAdapter;
	if (prAdapter == NULL)
		return -1; /* WLAN_STATUS_ADAPTER_NOT_READY */

	pcCommand += kalStrLen(CMD_SET_CFG) + 1; /* skip "set_cfg" */
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

	pucItem = kalStrtokR(pcCommand, delim, &pucSavedPtr);
	while (pucItem) {
		int8_t ucValTmp[WLAN_CFG_VALUE_LEN_MAX];
		uint8_t *pucCurrBuf = ucValTmp;
		uint32_t i;
		uint32_t offset = 0;

		wlanCfgParseArgumentWithDelim(pucItem, &i4Argc, apcArgv,
					      *delim);
		if (i4Argc < 2) {
			DBGLOG(REQ, WARN, "Too few arguments %u\n", i4Argc);
			return -1;
		}

		kalMemZero(&rKeyCfgInfo, sizeof(rKeyCfgInfo));
		kalMemZero(ucValTmp, WLAN_CFG_VALUE_LEN_MAX);

		for (i = 1; i < i4Argc; i++) {
			u4BufLen = kalStrLen(apcArgv[i]);
			if (offset + u4BufLen >= WLAN_CFG_VALUE_LEN_MAX - 1) {
				DBGLOG(INIT, WARN,
				       "apcArgv[%u] length [%u] overrun\n",
				       i, u4BufLen);
				return -1;
			}

			kalStrnCpy(pucCurrBuf + offset, apcArgv[i], u4BufLen);
			offset += u4BufLen;

			if (offset + 1 < WLAN_CFG_VALUE_LEN_MAX - 1 &&
			    i != i4Argc - 1) {
				/* cpy size 2 for coverity */
				kalStrnCpy(pucCurrBuf + offset, " ", 2);
				offset += 1;
			}
		}

		if (kalStrLen(apcArgv[0]) > WLAN_CFG_KEY_LEN_MAX - 1) {
			DBGLOG(INIT, WARN, "apcArgv[0] length [%lu] overrun\n",
			       kalStrLen(apcArgv[0]));
			return -1;
		}

		kalStrnCpy(rKeyCfgInfo.aucKey, apcArgv[0],
			   WLAN_CFG_KEY_LEN_MAX - 1);
		kalStrnCpy(rKeyCfgInfo.aucValue, ucValTmp,
			   WLAN_CFG_VALUE_LEN_MAX - 1);
		DBGLOG(INIT, TRACE, "cfg [%s:%s]\n", rKeyCfgInfo.aucKey,
		       rKeyCfgInfo.aucValue);

		rKeyCfgInfo.u4Flag = WLAN_CFG_DEFAULT;
		rStatus = kalIoctl(prGlueInfo, wlanoidSetKeyCfg, &rKeyCfgInfo,
				   sizeof(rKeyCfgInfo), &u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;

#if (CFG_SUPPORT_MLR == 1)
		mlrUpdateBySetCfg(prAdapter, prNetDev, &rKeyCfgInfo);
#endif
		pucItem = kalStrtokR(NULL, delim, &pucSavedPtr);
	}

	return i4BytesWritten;

}				/* priv_driver_set_cfg  */

int priv_driver_get_cfg(struct net_device *prNetDev, char *pcCommand,
			int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4CopyLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int8_t aucValue[WLAN_CFG_VALUE_LEN_MAX];

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);
	prAdapter = prGlueInfo->prAdapter;

	if (i4Argc >= 2) {
		if (i4TotalLen < WLAN_CFG_VALUE_LEN_MAX)
			i4CopyLen = i4TotalLen;
		else
			i4CopyLen = WLAN_CFG_VALUE_LEN_MAX;

		/* by wlanoid ? */
		if (wlanCfgGet(prAdapter, apcArgv[1], aucValue, NULL,
			       WLAN_CFG_DEFAULT, FEATURE_TO_CUSTOMER)
					== WLAN_STATUS_SUCCESS) {
			kalStrnCpy(pcCommand, aucValue, i4CopyLen);
			i4BytesWritten = kalStrnLen(pcCommand, i4CopyLen);
		} else if (wlanCfgGet(prAdapter, apcArgv[1], aucValue, NULL,
				      WLAN_CFG_REC, FEATURE_TO_CUSTOMER)
						== WLAN_STATUS_SUCCESS) {
			kalStrnCpy(pcCommand, aucValue, i4CopyLen);
			i4BytesWritten = kalStrnLen(pcCommand, i4CopyLen);
		}
	}

	return i4BytesWritten;

}				/* priv_driver_get_cfg  */

int priv_driver_set_chip_config(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	uint32_t u4CmdLen = 0;
	uint32_t u4PrefixLen = 0;
	struct PARAM_CUSTOM_CHIP_CONFIG_STRUCT rChipConfigInfo = {0};
#if CFG_SUPPORT_MET_LOG
	int32_t i4Ret = 0;
	uint32_t u4EmiMetOffset = 0;
#endif

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if ((!prGlueInfo) ||
	    (prGlueInfo->u4ReadyFlag == 0) ||
	    kalIsResetting(prGlueInfo)) {
		DBGLOG(REQ, WARN, "driver is not ready\n");
		return -1;
	}

	prAdapter = prGlueInfo->prAdapter;
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

	u4CmdLen = kalStrnLen(pcCommand, i4TotalLen);
	u4PrefixLen = kalStrLen(CMD_SET_CHIP) + 1 /* space */;

	kalMemZero(&rChipConfigInfo, sizeof(rChipConfigInfo));

	if (u4CmdLen > u4PrefixLen) {
		rChipConfigInfo.ucType = CHIP_CONFIG_TYPE_WO_RESPONSE;
		/* rChipConfigInfo.u2MsgSize = kalStrnLen(apcArgv[1],
		 *					CHIP_CONFIG_RESP_SIZE);
		 */
		rChipConfigInfo.u2MsgSize = u4CmdLen - u4PrefixLen;
		/* kalStrnCpy(rChipConfigInfo.aucCmd, apcArgv[1],
		 *	      CHIP_CONFIG_RESP_SIZE);
		 */
		kalStrnCpy(rChipConfigInfo.aucCmd, pcCommand + u4PrefixLen,
			   CHIP_CONFIG_RESP_SIZE - 1);
		rChipConfigInfo.aucCmd[CHIP_CONFIG_RESP_SIZE - 1] = '\0';

#if CFG_SUPPORT_MET_LOG
		if (kalStrnCmp(rChipConfigInfo.aucCmd, "Wf_MET 3", 8) == 0) {
			i4Ret = kstrtouint(rChipConfigInfo.aucCmd + 9, 16,
							&u4EmiMetOffset);
			if (i4Ret) {
				DBGLOG(REQ, ERROR,
					"Convert Emi Met Offset error, ret: %d\n",
					i4Ret);
			} else {
				DBGLOG(REQ, DEBUG,
					"Set Emi Met Offset: 0x%x\n",
					u4EmiMetOffset);
				kalSetEmiMetOffset(u4EmiMetOffset);
			}
		}
		if (kalStrnCmp(rChipConfigInfo.aucCmd, "Wf_MET 2", 8) == 0) {
			i4Ret = met_log_stop(prGlueInfo);
			if (i4Ret != 0)
				DBGLOG(REQ, ERROR,
					"met_log_stop() error, ret: %d\n",
					i4Ret);
		}
#endif

#if (CFG_SUPPORT_802_11AX == 1)
		if (kalStrnCmp(rChipConfigInfo.aucCmd, "FrdHeTrig2Host",
			       kalStrLen("FrdHeTrig2Host")) == 0) {
			uint32_t idx = kalStrLen("set_chip FrdHeTrig2Host ");

			prAdapter->fgEnShowHETrigger = pcCommand[idx] - 0x30;
			DBGLOG(REQ, STATE, "set flag fgEnShowHETrigger:%x\n",
			prAdapter->fgEnShowHETrigger);
		}
#endif /* CFG_SUPPORT_802_11AX  == 1 */

		rStatus = kalIoctl(prGlueInfo, wlanoidSetChipConfig,
				   &rChipConfigInfo, sizeof(rChipConfigInfo),
				   &u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS) {
			DBGLOG(REQ, DEBUG, "kalIoctl ret=%d\n", rStatus);
			i4BytesWritten = -1;
		}

		if (kalStrnCmp(rChipConfigInfo.aucCmd, "EnCnmPnoa", 9) == 0) {
			char *buf;

			if (prAdapter->rP2pChipCap.bPnoa)
				buf = "Chip support";
			else
				buf = "Chip unsupport";
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			       "%s\n", buf);
		}

#if CFG_SUPPORT_MET_LOG
		if (kalStrnCmp(rChipConfigInfo.aucCmd, "Wf_MET 1", 8) == 0) {
			i4Ret = met_log_start(prGlueInfo);
			if (i4Ret != 0)
				DBGLOG(REQ, ERROR,
					"met_log_start() error, ret: %d\n",
					i4Ret);
		}
#endif
	}

	return i4BytesWritten;

}				/* priv_driver_set_chip_config  */

void
priv_driver_get_chip_config_16(uint8_t *pucStartAddr, uint32_t u4Length,
			       uint32_t u4Line, int i4TotalLen,
			       int32_t i4BytesWritten, char *pcCommand)
{

	while (u4Length >= 16) {
		if (i4TotalLen > i4BytesWritten) {
			i4BytesWritten +=
			    kalSnprintf(pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten,
					"%04x %02x %02x %02x %02x  %02x %02x %02x %02x - %02x %02x %02x %02x  %02x %02x %02x %02x\n",
					u4Line, pucStartAddr[0],
					pucStartAddr[1], pucStartAddr[2],
					pucStartAddr[3], pucStartAddr[4],
					pucStartAddr[5], pucStartAddr[6],
					pucStartAddr[7], pucStartAddr[8],
					pucStartAddr[9], pucStartAddr[10],
					pucStartAddr[11], pucStartAddr[12],
					pucStartAddr[13], pucStartAddr[14],
					pucStartAddr[15]);
		}

		pucStartAddr += 16;
		u4Length -= 16;
		u4Line += 16;
	}			/* u4Length */
}


void
priv_driver_get_chip_config_4(uint32_t *pu4StartAddr, uint32_t u4Length,
			      uint32_t u4Line, int i4TotalLen,
			      int32_t i4BytesWritten, char *pcCommand)
{
	while (u4Length >= 16) {
		if (i4TotalLen > i4BytesWritten) {
			i4BytesWritten +=
			    kalSnprintf(pcCommand + i4BytesWritten,
				     i4TotalLen - i4BytesWritten,
				     "%04x %08x %08x %08x %08x\n", u4Line,
				     pu4StartAddr[0], pu4StartAddr[1],
				     pu4StartAddr[2], pu4StartAddr[3]);
		}

		pu4StartAddr += 4;
		u4Length -= 16;
		u4Line += 4;
	}			/* u4Length */
}

int priv_driver_get_chip_config(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	uint32_t u4BufLen = 0;
	uint32_t u2MsgSize = 0;
	uint32_t u4CmdLen = 0;
	uint32_t u4PrefixLen = 0;

	struct PARAM_CUSTOM_CHIP_CONFIG_STRUCT rChipConfigInfo = {0};

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

	u4CmdLen = kalStrnLen(pcCommand, i4TotalLen);
	u4PrefixLen = kalStrLen(CMD_GET_CHIP) + 1 /*space */;

	if (u4CmdLen > u4PrefixLen) {
		rChipConfigInfo.ucType = CHIP_CONFIG_TYPE_ASCII;
		/* rChipConfigInfo.u2MsgSize = kalStrnLen(apcArgv[1],
		 *                             CHIP_CONFIG_RESP_SIZE);
		 */
		rChipConfigInfo.u2MsgSize = u4CmdLen - u4PrefixLen;
		/* kalStrnCpy(rChipConfigInfo.aucCmd, apcArgv[1],
		 *            CHIP_CONFIG_RESP_SIZE);
		 */
		kalStrnCpy(rChipConfigInfo.aucCmd, pcCommand + u4PrefixLen,
			   CHIP_CONFIG_RESP_SIZE - 1);
		rChipConfigInfo.aucCmd[CHIP_CONFIG_RESP_SIZE - 1] = '\0';
		rStatus = kalIoctl(prGlueInfo, wlanoidQueryChipConfig,
				   &rChipConfigInfo, sizeof(rChipConfigInfo),
				   &u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS) {
			DBGLOG(REQ, DEBUG, "kalIoctl ret=%d\n", rStatus);
			return -1;
		}

		/* Check respType */
		u2MsgSize = rChipConfigInfo.u2MsgSize;
		DBGLOG(REQ, DEBUG, "RespTyep  %u\n",
		       rChipConfigInfo.ucRespType);
		DBGLOG(REQ, DEBUG, "u2MsgSize %u\n",
		       rChipConfigInfo.u2MsgSize);

		if (u2MsgSize > sizeof(rChipConfigInfo.aucCmd)) {
			DBGLOG(REQ, DEBUG, "u2MsgSize error ret=%u\n",
			       rChipConfigInfo.u2MsgSize);
			return -1;
		}

		if (u2MsgSize > 0) {

			if (rChipConfigInfo.ucRespType ==
			    CHIP_CONFIG_TYPE_ASCII) {
				i4BytesWritten =
				    kalSnprintf(pcCommand + i4BytesWritten,
					     i4TotalLen, "%s",
					     rChipConfigInfo.aucCmd);
			} else {
				uint32_t u4Length;
				uint32_t u4Line;

				if (rChipConfigInfo.ucRespType ==
				    CHIP_CONFIG_TYPE_MEM8) {
					uint8_t *pucStartAddr = NULL;

					pucStartAddr = (uint8_t *)
							rChipConfigInfo.aucCmd;
					/* align 16 bytes because one print line
					 * is 16 bytes
					 */
					u4Length = (((u2MsgSize + 15) >> 4))
									<< 4;
					u4Line = 0;
					priv_driver_get_chip_config_16(
						pucStartAddr, u4Length, u4Line,
						i4TotalLen, i4BytesWritten,
						pcCommand);
				} else {
					uint32_t *pu4StartAddr = NULL;

					pu4StartAddr = (uint32_t *)
							rChipConfigInfo.aucCmd;
					/* align 16 bytes because one print line
					 * is 16 bytes
					 */
					u4Length = (((u2MsgSize + 15) >> 4))
									<< 4;
					u4Line = 0;

					if (IS_ALIGN_4(
					    (unsigned long) pu4StartAddr)) {
						priv_driver_get_chip_config_4(
							pu4StartAddr, u4Length,
							u4Line, i4TotalLen,
							i4BytesWritten,
							pcCommand);
					} else {
						DBGLOG(REQ, DEBUG,
							"%s: rChipConfigInfo.aucCmd is not 4 bytes alignment %p\n",
							__func__,
							rChipConfigInfo.aucCmd);
					}
				}	/* ChipConfigInfo.ucRespType */
			}
		}
		/* u2MsgSize > 0 */
		DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);
	}
	/* i4Argc */
	return i4BytesWritten;

}				/* priv_driver_get_chip_config  */


#if CFG_ENABLE_WIFI_DIRECT
int priv_driver_set_ap_start_impl(struct net_device *prNetDev, char *pcCommand,
	int i4TotalLen, uint8_t fgIsRtnlLockAcquired)
{
	struct PARAM_CUSTOM_P2P_SET_WITH_LOCK_STRUCT rSetP2P;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Ret = 0;
	int32_t i4ArgNum = 2;

	ASSERT(prNetDev);

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= i4ArgNum) {
		i4Ret = kalkStrtou32(apcArgv[1], 0, &(rSetP2P.u4Mode));
		if (i4Ret) {
			DBGLOG(REQ, ERROR,
			       "parse ap-start error (u4Enable) i4Ret=%d\n",
			       i4Ret);
			return -EINVAL;
		}

		if (rSetP2P.u4Mode >= RUNNING_P2P_MODE_NUM) {
			rSetP2P.u4Mode = 0;
			rSetP2P.u4Enable = 0;
		} else
			rSetP2P.u4Enable = 1;

		rSetP2P.fgIsRtnlLockAcquired = fgIsRtnlLockAcquired;
		rSetP2P.fgIsWiphyLockHeld = FALSE;

		set_p2p_mode_handler(prNetDev, rSetP2P);
	}

	return i4Ret;
}

int priv_driver_set_ap_start(struct net_device *prNetDev, char *pcCommand,
	int i4TotalLen)
{
	return priv_driver_set_ap_start_impl(prNetDev, pcCommand, i4TotalLen,
		TRUE);
}

int priv_driver_proc_set_ap_start(struct net_device *prNetDev, char *pcCommand,
	int i4TotalLen)
{
	return priv_driver_set_ap_start_impl(prNetDev, pcCommand, i4TotalLen,
		FALSE);
}
#endif

#if CFG_SUPPORT_NAN
int
priv_driver_set_nan_start(struct net_device *prNetDev, char *pcCommand,
			  int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret;
	uint32_t u4Enable = 0;

	if (!prNetDev) {
		DBGLOG(NAN, ERROR, "prNetDev error!\n");
		return -1;
	}

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **)netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	u4Ret = kalkStrtou32(apcArgv[1], 0, &(u4Enable));
	if (u4Ret)
		DBGLOG(REQ, LOUD,
		       "parse ap-start error (u4Enable) u4Ret=%d\n",
		       u4Ret);

	set_nan_handler(prNetDev, u4Enable, FALSE);

	return 0;
}

int
priv_driver_get_master_ind(struct net_device *prNetDev, char *pcCommand,
			   int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t i4BytesWritten = 0;
	struct _NAN_SPECIFIC_BSS_INFO_T *prNANSpecInfo =
		(struct _NAN_SPECIFIC_BSS_INFO_T *)NULL;
	uint8_t ucMasterPreference = 0;
	uint8_t ucRandomFactor = 0;

	if (!prNetDev) {
		DBGLOG(NAN, ERROR, "prNetDev error!\n");
		return -1;
	}

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **)netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	prAdapter = prGlueInfo->prAdapter;
	prNANSpecInfo = nanGetSpecificBssInfo(prAdapter, NAN_BSS_INDEX_BAND0);

	if (prNANSpecInfo == NULL) {
		i4BytesWritten = -1;
		return i4BytesWritten;
	}

	prNANSpecInfo = nanGetSpecificBssInfo(prAdapter, NAN_BSS_INDEX_BAND0);

	ucMasterPreference = prNANSpecInfo->rMasterIndAttr.ucMasterPreference;
	ucRandomFactor = prNANSpecInfo->rMasterIndAttr.ucRandomFactor;

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\nMasterPreference: %d\n", ucMasterPreference);
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten, "RandomFactor: %d\n",
	       ucRandomFactor);

	return i4BytesWritten;
}

int
priv_driver_get_range(struct net_device *prNetDev, char *pcCommand,
		      int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t i4BytesWritten = 0;
	struct _NAN_SPECIFIC_BSS_INFO_T *prNANSpecInfo =
		(struct _NAN_SPECIFIC_BSS_INFO_T *)NULL;
	struct dl_list *ranging_list;
	struct _NAN_RANGING_INSTANCE_T *prRanging = NULL;
	int32_t range_measurement_cm;

	if (!prNetDev) {
		DBGLOG(NAN, ERROR, "prNetDev error!\n");
		return -1;
	}

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **)netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	prAdapter = prGlueInfo->prAdapter;
	prNANSpecInfo = nanGetSpecificBssInfo(prAdapter, NAN_BSS_INDEX_BAND0);

	if (prNANSpecInfo == NULL) {
		i4BytesWritten = -1;
		return i4BytesWritten;
	}

	ranging_list = &prAdapter->rRangingInfo.ranging_list;

	dl_list_for_each(prRanging, ranging_list,
			 struct _NAN_RANGING_INSTANCE_T, list) {
		if (prRanging == NULL)
			return -1;

		range_measurement_cm =
			prRanging->ranging_ctrl.range_measurement_cm;

		if (range_measurement_cm) {
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			       "\nPeer Addr: " MACSTR
			       ", Range: %d cm\n",
			       MAC2STR(prRanging->ranging_ctrl
					       .aucPeerAddr),
			       range_measurement_cm);
		} else {
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			       "\nPeer Addr: " MACSTR
			       ", No valid range\n",
			       MAC2STR(prRanging->ranging_ctrl
					       .aucPeerAddr));
		}

	}

	return i4BytesWritten;
}

int
priv_driver_set_faw_config(struct net_device *prNetDev, char *pcCommand,
			   int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret;
	int32_t i4ArgNum = 3;
	uint8_t ucChnl = 0;
	uint32_t u4SlotBitmap = 0;
	enum ENUM_BAND eBand;

	if (!prNetDev) {
		DBGLOG(NAN, ERROR, "prNetDev error!\n");
		return -1;
	}

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **)netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= i4ArgNum) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &(eBand));
		if (u4Ret) {
			DBGLOG(REQ, LOUD,
			       "parse FAW CONFIG band error u4Ret=%d\n",
			       u4Ret);
			return -1;
		}

		u4Ret = kalkStrtou8(apcArgv[2], 0, &(ucChnl));
		if (u4Ret) {
			DBGLOG(REQ, LOUD,
			       "parse FAW CONFIG channel error u4Ret=%d\n",
			       u4Ret);
			return -1;
		}

		u4Ret = kalkStrtou32(apcArgv[3], 0, &(u4SlotBitmap));
		if (u4Ret) {
			DBGLOG(REQ, LOUD,
			       "parse FAW CONFIG slotBitmap error u4Ret=%d\n",
			       u4Ret);
			return -1;
		}

		nanSchedNegoCustFawConfigCmd(prGlueInfo->prAdapter,
			ucChnl, eBand,
			u4SlotBitmap);
	}

	return 0;
}

int
priv_driver_set_faw_reset(struct net_device *prNetDev, char *pcCommand,
			  int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;

	prGlueInfo = *((struct GLUE_INFO **)netdev_priv(prNetDev));

	nanSchedNegoCustFawResetCmd(prGlueInfo->prAdapter);

	return 0;
}

int
priv_driver_set_faw_apply(struct net_device *prNetDev, char *pcCommand,
			  int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;

	prGlueInfo = *((struct GLUE_INFO **)netdev_priv(prNetDev));

	nanSchedNegoCustFawApplyCmd(prGlueInfo->prAdapter);

	return 0;
}

int
priv_driver_get_nan_stat(struct net_device *prNetDev, char *pcCommand,
		int i4TotalLen)
{
	struct ADAPTER *prAdapter = NULL;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct _NAN_SPECIFIC_BSS_INFO_T *prNANSpecInfo =
		(struct _NAN_SPECIFIC_BSS_INFO_T *)NULL;
	struct BSS_INFO *prBssInfo = (struct BSS_INFO *)NULL;
	struct _NAN_DATA_PATH_INFO_T *prDataPathInfo;
	struct _NAN_NDL_INSTANCE_T *prNDL = NULL;
	struct _NAN_NDP_INSTANCE_T *prNDP = NULL;
	struct dl_list *ranging_list = NULL;
	struct _NAN_RANGING_INSTANCE_T *prRanging = NULL;
	struct _NAN_RANGING_CTRL_T *prRangingCtrl = NULL;
	int32_t i4Argc = 0, i4BytesWritten = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	size_t szTimeLineIdx = 0;
	size_t szNanActiveTimelineNum;
	size_t i, j, k;
	uint32_t u4Length = 0;
	uint8_t *pucContent = NULL;
	uint32_t u4Size = sizeof(struct _NAN_EVENT_DEVICE_INFO);
	uint32_t u4BufLen = 0;
	struct _NAN_TIMELINE_MGMT_T *prNanTimelineMgmt = NULL;
	struct _NAN_CHANNEL_TIMELINE_T *prChnlTimeline = NULL;
	struct _NAN_SCHEDULER_T *prNanScheduler = NULL;
	struct _NAN_PEER_SCH_DESC_T *prPeerSchDesc = NULL;
	struct _NAN_AVAILABILITY_DB_T *prAvailAttr = NULL;
	struct _NAN_AVAILABILITY_TIMELINE_T *prNanAvailEntry;
	struct LINK *prPeerSchDescList = NULL;
	struct _NAN_EVENT_DEVICE_INFO *prEventDeviceInfo = NULL;
	union _NAN_BAND_CHNL_CTRL *prChnlInfo;
	size_t szTimeline;
	uint32_t u4OpClass = 0;
	uint8_t channel[NAN_TIMELINE_MGMT_SIZE][NAN_SLOTS_PER_DW_INTERVAL] = {
		0};
#if (CFG_NAN_SUPPORT_R4_GROUP_ADDR_FRAME_PROT == 1)
	uint8_t aucLocalGtk[32] = {0};
	uint8_t aucPeerGtk[32] = {0};
	uint8_t aucLocalIgtk[32] = {0};
	uint8_t aucPeerIgtk[32] = {0};
	uint8_t aucLocalBigtk[32] = {0};
	uint8_t aucPeerBigtk[32] = {0};
#endif /* CFG_NAN_SUPPORT_R4_GROUP_ADDR_FRAME_PROT */
	static const char * const aucRole[] = {
		"ROLE_NONE",
		"ANCHOR_MASTER",
		"ROLE_MASTER",
		"ROLE_NON_MASTER",
		"ROLE_NUM"
	};
	static const char * const aucState[] = {
		"STATE_NONE",
		"NON_MASTER_SYNC",
		"NON_MASTER_NON_SYNC",
		"STATE_NUM"
	};
	static const char * const aucNdpState[] = {
		"NDP_IDLE",
		"NDP_INITIATOR_TX_DP_REQUEST",
		"NDP_INITIATOR_RX_DP_RESPONSE",
		"NDP_INITIATOR_TX_DP_CONFIRM",
		"NDP_INITIATOR_RX_DP_SECURITY_INSTALL",
		"NDP_RESPONDER_WAIT_DATA_RSP",
		"NDP_RESPONDER_TX_DP_RESPONSE",
		"NDP_RESPONDER_RX_DP_CONFIRM",
		"NDP_RESPONDER_TX_DP_SECURITY_INSTALL",
		"NDP_NORMAL_TR",
		"NDP_TX_DP_TERMINATION",
		"NDP_DISCONNECT",
		"NDP_PROTOCOL_STATE_NUM"
	};

	if (!prNetDev) {
		DBGLOG(NAN, ERROR, "prNetDev error!\n");
		return -1;
	}

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **)netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	if (!prAdapter) {
		DBGLOG(REQ, ERROR, "prAdapter error\n");
		return -1;
	}

	prNANSpecInfo = nanGetSpecificBssInfo(prAdapter, NAN_BSS_INDEX_BAND0);

	if (prNANSpecInfo == NULL) {
		DBGLOG(NAN, ERROR, "prNANSpecInfo is NULL\n");
		return 0;
	}
	prBssInfo =
		GET_BSS_INFO_BY_INDEX(prAdapter, prNANSpecInfo->ucBssIndex);

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	/* Get NAN Command*/
	prEventDeviceInfo = (struct _NAN_EVENT_DEVICE_INFO *)
		   kalMemAlloc(u4Size, VIR_MEM_TYPE);

	if (!prEventDeviceInfo) {
		DBGLOG(NAN, ERROR, "Memory allocation fail\n");
		return -1;
	}
	kalMemZero(prEventDeviceInfo, u4Size);
	kalIoctl(prGlueInfo,
			wlanoidGetNanDeviceInfo,
			prEventDeviceInfo,
			u4Size,
			&u4BufLen);

	if (prEventDeviceInfo->ucIsEnabled == FALSE) {
		DBGLOG(NAN, ERROR, "NAN isn't enabled\n");
		return -1;
	}

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	    "\n\n=============================[NAN Info]=============================\n");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "NAN Mode : %s, Hop Count = %u\n",
	       prEventDeviceInfo->ucIsEnabled & TRUE ? "Enabled" : "Disabled",
	       prEventDeviceInfo->ucHopCount);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"Role = %s, State : %s\n",
		aucRole[prEventDeviceInfo->u4NanDeviceRole],
	    aucState[prEventDeviceInfo->u4NanDeviceState]);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "AMBTT = 0x%08x, TSF = 0x%08x%08x\n",
	       prEventDeviceInfo->u4AMBTT,
		   prEventDeviceInfo->au4Tsf[1],
	       prEventDeviceInfo->au4Tsf[0]);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"Cluster["MACSTR"] [NSS:%u] %s %s [2G_BW:%u] [5G_BW:%u]\n\n",
		MAC2STR(prEventDeviceInfo->aucClusterID),
		prAdapter->rWifiVar.ucNSS,
		prBssInfo->u4PhyTypeSet & PHY_TYPE_BIT_HT ? "[HT]" : "",
		prBssInfo->u4PhyTypeSet & PHY_TYPE_BIT_VHT ? "[VHT]" : "",
		prAdapter->rWifiVar.ucNan2gBandwidth,
		prAdapter->rWifiVar.ucNan5gBandwidth);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"This Device["MACSTR"]\n",
			MAC2STR(prEventDeviceInfo->aucSelfMacAddr));

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "Master Preference    = %3u, Random Factor    = %3u\n",
	       prEventDeviceInfo->ucMasterPreference,
	       prEventDeviceInfo->ucRandomFactor);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"\nAnchor Master["MACSTR"]\n",
		MAC2STR(prEventDeviceInfo->aucAnchorMasterMacAddr));
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "AM Master Preference = %3u, AM Random Factor = %3u\n",
	       prEventDeviceInfo->ucAmMasterPreference,
	       prEventDeviceInfo->ucAmRandomFactor);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"\nParent["MACSTR"]\n",
		MAC2STR(prEventDeviceInfo->aucParentMacAddr));
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "Parent Master Preference = %3u, Parent Random Factor = %3u\n",
	       prEventDeviceInfo->ucParentMasterPreference,
	       prEventDeviceInfo->ucParentRandomFactor);
#if (CFG_NAN_SUPPORT_R4_GROUP_ADDR_FRAME_PROT == 1)
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		   "IGTK Packet Number = %02x %02x %02x %02x %02x %02x\n",
		   prEventDeviceInfo->aucIgtkPn[0],
		   prEventDeviceInfo->aucIgtkPn[1],
		   prEventDeviceInfo->aucIgtkPn[2],
		   prEventDeviceInfo->aucIgtkPn[3],
		   prEventDeviceInfo->aucIgtkPn[4],
		   prEventDeviceInfo->aucIgtkPn[5]);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		   "BIGTK Packet Number = %02x %02x %02x %02x %02x %02x\n",
		   prEventDeviceInfo->aucBigtkPn[0],
		   prEventDeviceInfo->aucBigtkPn[1],
		   prEventDeviceInfo->aucBigtkPn[2],
		   prEventDeviceInfo->aucBigtkPn[3],
		   prEventDeviceInfo->aucBigtkPn[4],
		   prEventDeviceInfo->aucBigtkPn[5]);
#endif /* CFG_NAN_SUPPORT_R4_GROUP_ADDR_FRAME_PROT */
	/* Data Path */
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	    "\n=============================[NDL Info]=============================\n");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"Max NDL Size : %d\n", NAN_MAX_SUPPORT_NDL_NUM);
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"Max NDP Size : %d\n", NAN_MAX_SUPPORT_NDP_NUM);

	prDataPathInfo = &(prAdapter->rDataPathInfo);
	for (i = 0; i < NAN_MAX_SUPPORT_NDL_NUM; i++) {
		prNDL = &(prDataPathInfo->arNDL[i]);
		if (prNDL->fgNDLValid == FALSE)
			continue;
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"*****************************[NDL #%zu]*******************************\n",
			i);
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"Peer[" MACSTR "], %s\n",
			MAC2STR(prNDL->aucPeerMacAddr),
			prNDL->eNDLRole == NAN_PROTOCOL_INITIATOR ?
				"[INITIATOR]" : "[RESPONDER]");
		for (j = 0; j < NAN_MAX_SUPPORT_NDP_NUM; j++) {
			prNDP  = &(prNDL->arNDP[j]);
			if (prNDP->fgNDPValid == FALSE)
				continue;
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				"*****************************[NDP #%zu]*******************************\n",
				j);
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				"[" MACSTR "], %s %s - NdpID:%u, PubID:%u\n",
				MAC2STR(prNDP->aucPeerNDIAddr),
				prNDP->fgNDPActive ? "[ACTIVE]" : "[INACTIVE]",
				prNDP->eNDPRole == NAN_PROTOCOL_INITIATOR ?
					"[INITIATOR]" : "[RESPONDER]",
				prNDP->ucNDPID,
				prNDP->ucPublishId);
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				"FSM:[%s]->[%s]\n",
				aucNdpState[prNDP->eLastNDPProtocolState],
				aucNdpState[prNDP->eCurrentNDPProtocolState]);
#if (CFG_NAN_SUPPORT_R4_GROUP_ADDR_FRAME_PROT == 1)
			if (prNDP->eCurrentNDPProtocolState != NDP_NORMAL_TR ||
				prNDP->fgSecurityRequired != TRUE ||
				prNDP->fgTxGtkRequired != TRUE)
				continue;
			kalMemCopy(aucLocalGtk,
				   prNDP->prInitiatorSecSmInfo->group->GTK[0],
				   16);
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				"Local GTK: %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x\n",
				aucLocalGtk[0], aucLocalGtk[1],
				aucLocalGtk[2], aucLocalGtk[3],
				aucLocalGtk[4], aucLocalGtk[5],
				aucLocalGtk[6], aucLocalGtk[7],
				aucLocalGtk[8], aucLocalGtk[9],
				aucLocalGtk[10], aucLocalGtk[11],
				aucLocalGtk[12], aucLocalGtk[13],
				aucLocalGtk[14], aucLocalGtk[15]);
			kalMemCopy(aucLocalIgtk,
				   prNDP->prInitiatorSecSmInfo->group->IGTK[0],
				   16);
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				"Local IGTK: %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x\n",
				aucLocalIgtk[0], aucLocalIgtk[1],
				aucLocalIgtk[2], aucLocalIgtk[3],
				aucLocalIgtk[4], aucLocalIgtk[5],
				aucLocalIgtk[6], aucLocalIgtk[7],
				aucLocalIgtk[8], aucLocalIgtk[9],
				aucLocalIgtk[10], aucLocalIgtk[11],
				aucLocalIgtk[12], aucLocalIgtk[13],
				aucLocalIgtk[14], aucLocalIgtk[15]);
			kalMemCopy(aucLocalBigtk,
				   prNDP->prInitiatorSecSmInfo->group->BIGTK[0],
				   16);
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				"Local BIGTK: %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x\n",
				aucLocalBigtk[0], aucLocalBigtk[1],
				aucLocalBigtk[2], aucLocalBigtk[3],
				aucLocalBigtk[4], aucLocalBigtk[5],
				aucLocalBigtk[6], aucLocalBigtk[7],
				aucLocalBigtk[8], aucLocalBigtk[9],
				aucLocalBigtk[10], aucLocalBigtk[11],
				aucLocalBigtk[12], aucLocalBigtk[13],
				aucLocalBigtk[14], aucLocalBigtk[15]);

			if (prNDP->eCurrentNDPProtocolState != NDP_NORMAL_TR)
				continue;

			kalMemCopy(aucPeerGtk,
				   prNDP->prResponderSecSmInfo->gtk.gtk,
				   16);
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				"Peer GTK: %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x\n",
				aucPeerGtk[0], aucPeerGtk[1],
				aucPeerGtk[2], aucPeerGtk[3],
				aucPeerGtk[4], aucPeerGtk[5],
				aucPeerGtk[6], aucPeerGtk[7],
				aucPeerGtk[8], aucPeerGtk[9],
				aucPeerGtk[10], aucPeerGtk[11],
				aucPeerGtk[12], aucPeerGtk[13],
				aucPeerGtk[14], aucPeerGtk[15]);

			kalMemCopy(aucPeerIgtk,
				   prNDP->prResponderSecSmInfo->igtk.igtk,
				   16);
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				"Peer IGTK: %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x\n",
				aucPeerIgtk[0], aucPeerIgtk[1],
				aucPeerIgtk[2], aucPeerIgtk[3],
				aucPeerIgtk[4], aucPeerIgtk[5],
				aucPeerIgtk[6], aucPeerIgtk[7],
				aucPeerIgtk[8], aucPeerIgtk[9],
				aucPeerIgtk[10], aucPeerIgtk[11],
				aucPeerIgtk[12], aucPeerIgtk[13],
				aucPeerIgtk[14], aucPeerIgtk[15]);
			kalMemCopy(aucPeerBigtk,
				   prNDP->prResponderSecSmInfo->bigtk.bigtk,
				   16);
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				"Peer BIGTK: %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x\n",
				aucPeerBigtk[0], aucPeerBigtk[1],
				aucPeerBigtk[2], aucPeerBigtk[3],
				aucPeerBigtk[4], aucPeerBigtk[5],
				aucPeerBigtk[6], aucPeerBigtk[7],
				aucPeerBigtk[8], aucPeerBigtk[9],
				aucPeerBigtk[10], aucPeerBigtk[11],
				aucPeerBigtk[12], aucPeerBigtk[13],
				aucPeerBigtk[14], aucPeerBigtk[15]);
#endif /* CFG_NAN_SUPPORT_R4_GROUP_ADDR_FRAME_PROT */
		}
	}

	/* nanSchedDbgDumpTimelineDb */
	prNanScheduler = nanGetScheduler(prAdapter);
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	    "\n=========================[Scheduler Info]===========================\n");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "Country: %c%c (%c %c%c%c %c) ",
	       kalIsPrint(prAdapter->rWifiVar.CountryCode[1]) ?
		       prAdapter->rWifiVar.CountryCode[1] : '-',
	       kalIsPrint(prAdapter->rWifiVar.CountryCode[0]) ?
		       prAdapter->rWifiVar.CountryCode[0] : '-',
	       prNanScheduler->fgEn6g ? '6' : ' ',
	       prNanScheduler->fgEn5gH || prNanScheduler->fgEn5gL ? '5' : ' ',
	       prNanScheduler->fgEn5gH ? 'H' : ' ',
	       prNanScheduler->fgEn5gL ? 'L' : ' ',
	       prNanScheduler->fgEn2g ? '2' : ' ');

	szNanActiveTimelineNum = nanGetActiveTimelineMgmtNum(prAdapter);
	for (szTimeline = 0; szTimeline < szNanActiveTimelineNum;
	     szTimeline++) {
		uint32_t u4SlotBitmap;
		union _NAN_BAND_CHNL_CTRL rAisChnlInfo;
		union _NAN_BAND_CHNL_CTRL rP2pChnlInfo;
		uint32_t u4PhyTypeSet;

		nanSchedGetConnChnlUsageByTimeline(prAdapter, NETWORK_TYPE_AIS,
						   szTimeline, &rAisChnlInfo,
						   &u4SlotBitmap,
						   &u4PhyTypeSet);
		nanSchedGetConnChnlUsageByTimeline(prAdapter, NETWORK_TYPE_P2P,
						   szTimeline, &rP2pChnlInfo,
						   &u4SlotBitmap,
						   &u4PhyTypeSet);

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "T[%zu] p2p=%u, ais=%u%s", szTimeline,
		       rP2pChnlInfo.u4PrimaryChnl, rAisChnlInfo.u4PrimaryChnl,
		       szTimeline == szNanActiveTimelineNum - 1 ? "" : "; ");
	}

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten, "\n");

	for (szTimeLineIdx = 0; szTimeLineIdx < NAN_TIMELINE_MGMT_SIZE;
	     szTimeLineIdx++) {

		prNanTimelineMgmt =
			nanGetTimelineMgmt(prAdapter, szTimeLineIdx);

		for (i = 0; i < ARRAY_SIZE(prNanTimelineMgmt->arChnlList);
		     i++) {
			prChnlTimeline = &prNanTimelineMgmt->arChnlList[i];
			if (prChnlTimeline->fgValid == FALSE)
				continue;

			prChnlInfo = &prChnlTimeline->rChnlInfo;
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				"[%zu][%zu] MapId:%d, Class:%u, Bw:%d, Commit Chnl:%u ",
				szTimeLineIdx, i,
				prNanTimelineMgmt->ucMapId,
				prChnlInfo->u4OperatingClass,
				nanRegGetBw(prChnlInfo->u4OperatingClass),
				prChnlInfo->u4PrimaryChnl);

			u4Length = sizeof(prChnlTimeline->au4AvailMap);
			for (j = 0; j < NAN_SLOTS_PER_DW_INTERVAL; j++) {
				if (prChnlTimeline->au4AvailMap[0] & BIT(j))
					channel[szTimeLineIdx][j] =
						prChnlInfo->u4PrimaryChnl;
			}

			pucContent = (uint8_t *)prChnlTimeline->au4AvailMap;
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
					"%02x-%02x-%02x-%02x\n",
					pucContent[0], pucContent[1],
					pucContent[2], pucContent[3]);
		}

		for (i = 0; i < ARRAY_SIZE(prNanTimelineMgmt->arCondChnlList);
		     i++) {
			if (prNanTimelineMgmt->fgChkCondAvailability == FALSE)
				break;

			prChnlTimeline = &prNanTimelineMgmt->arCondChnlList[i];
			if (prChnlTimeline->fgValid == FALSE)
				continue;

			prChnlInfo = &prChnlTimeline->rChnlInfo;
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				"[%zu][%zu] MapId:%d, Cond Chnl:%u, Class:%u, Bw:%d ",
				szTimeLineIdx, i,
				prNanTimelineMgmt->ucMapId,
				prChnlInfo->u4PrimaryChnl,
				prChnlInfo->u4OperatingClass,
				nanRegGetBw(prChnlInfo->u4OperatingClass));

			u4Length = sizeof(prChnlTimeline->au4AvailMap);
			pucContent = (uint8_t *)prChnlTimeline->au4AvailMap;
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				"%02x-%02x-%02x-%02x\n",
				pucContent[0], pucContent[1],
				pucContent[2], pucContent[3]);
		}
	}

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten, "\n");
	for (szTimeLineIdx = 0; szTimeLineIdx < NAN_TIMELINE_MGMT_SIZE;
	     szTimeLineIdx++) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "[%zu] %u-%u-%u-%u-%u-%u-%u-%u %u-%u-%u-%u-%u-%u-%u-%u %u-%u-%u-%u-%u-%u-%u-%u %u-%u-%u-%u-%u-%u-%u-%u\n",
		       szTimeLineIdx,
		       channel[szTimeLineIdx][0], channel[szTimeLineIdx][1],
		       channel[szTimeLineIdx][2], channel[szTimeLineIdx][3],
		       channel[szTimeLineIdx][4], channel[szTimeLineIdx][5],
		       channel[szTimeLineIdx][6], channel[szTimeLineIdx][7],
		       channel[szTimeLineIdx][8], channel[szTimeLineIdx][9],
		       channel[szTimeLineIdx][10], channel[szTimeLineIdx][11],
		       channel[szTimeLineIdx][12], channel[szTimeLineIdx][13],
		       channel[szTimeLineIdx][14], channel[szTimeLineIdx][15],
		       channel[szTimeLineIdx][16], channel[szTimeLineIdx][17],
		       channel[szTimeLineIdx][18], channel[szTimeLineIdx][19],
		       channel[szTimeLineIdx][20], channel[szTimeLineIdx][21],
		       channel[szTimeLineIdx][22], channel[szTimeLineIdx][23],
		       channel[szTimeLineIdx][24], channel[szTimeLineIdx][25],
		       channel[szTimeLineIdx][26], channel[szTimeLineIdx][27],
		       channel[szTimeLineIdx][28], channel[szTimeLineIdx][29],
		       channel[szTimeLineIdx][30], channel[szTimeLineIdx][31]);
	}

	/* ULW */
	for (i = 0; i < ARRAY_SIZE(prNanScheduler->arNanLocalUlw); i++) {
		struct _NAN_ULW_RECORD_T *prUlw;

		prUlw = &prNanScheduler->arNanLocalUlw[i];
		if (prUlw->ucCountDown != 255)
			continue;

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "ULW[%zu] Start=%u, Period=%u, Duration=%u, OC=%u, Ch=%u\n",
		       i, prUlw->u4StartTime, prUlw->u4Period,
		       prUlw->u4Duration,
		       prUlw->rBandChnlInfo.u4OperatingClass,
		       prUlw->rBandChnlInfo.u4PrimaryChnl);
	}

	/* nanSchedDbgDumpPeerAvailability */
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"\n[PeerAvailability]\n");

	prPeerSchDescList = &prNanScheduler->rPeerSchDescList;

	LINK_FOR_EACH_ENTRY(prPeerSchDesc, prPeerSchDescList, rLinkEntry,
		struct _NAN_PEER_SCH_DESC_T) {
		if (prPeerSchDesc == NULL) {
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				"Can't find peer schedule desc\n");
			break;
		}

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"Peer %02x:%02x:%02x:%02x:%02x:%02x\n",
			prPeerSchDesc->aucNmiAddr[0],
			prPeerSchDesc->aucNmiAddr[1],
			prPeerSchDesc->aucNmiAddr[2],
			prPeerSchDesc->aucNmiAddr[3],
			prPeerSchDesc->aucNmiAddr[4],
			prPeerSchDesc->aucNmiAddr[5]);

		for (i = 0; i < NAN_NUM_AVAIL_DB; i++) {
			prAvailAttr = &prPeerSchDesc->arAvailAttr[i];
			if (prAvailAttr->ucMapId == NAN_INVALID_MAP_ID)
				continue;

			for (j = 0;
				j < NAN_NUM_AVAIL_TIMELINE;
				j++) {
				prNanAvailEntry =
					&prAvailAttr->arAvailEntryList[j];
				if (prNanAvailEntry->fgActive == FALSE)
					continue;

				if (prNanAvailEntry->arBandChnlCtrl[0].u4Type ==
					NAN_BAND_CH_ENTRY_LIST_TYPE_BAND)
					continue;

				prChnlInfo = prNanAvailEntry->arBandChnlCtrl;
				u4OpClass = prChnlInfo->u4OperatingClass;
				pucContent =
					(uint8_t *)prNanAvailEntry->au4AvailMap;
				LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
					"[%zu][%zu] MapID:%d, Ctrl:0x%x, Class:%u, Bw:%d %02x-%02x-%02x-%02x\n",
					i, j, prAvailAttr->ucMapId,
					prNanAvailEntry->rEntryCtrl.u2RawData,
					prChnlInfo->u4OperatingClass,
					nanRegGetBw(u4OpClass),
					pucContent[0], pucContent[1],
					pucContent[2], pucContent[3]);

				for (k = 0;
					k < prNanAvailEntry->ucNumBandChnlCtrl;
					k++, prChnlInfo++) {
					LOGBUF(pcCommand, i4TotalLen,
						i4BytesWritten,
						"[%zu] PriChnl:%u\n",
						k, prChnlInfo->u4PrimaryChnl);
				}

				u4Length = sizeof(prNanAvailEntry->au4AvailMap);
			}
		}
	} /* LINK_FOR_EACH_ENTRY */

	/* Ranging */
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	    "\n===========================[Ranging Info]===========================\n");

	ranging_list = &prAdapter->rRangingInfo.ranging_list;
	dl_list_for_each(prRanging, ranging_list,
			 struct _NAN_RANGING_INSTANCE_T, list) {
		prRangingCtrl = &prRanging->ranging_ctrl;
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"\nPeer[" MACSTR "] %s State:[%u] Range: %u cm\n",
			MAC2STR(prRanging->ranging_ctrl.aucPeerAddr),
			prRangingCtrl->ucRole == NAN_PROTOCOL_INITIATOR ?
				"[INITIATOR]" : "[RESPONDER]",
			prRangingCtrl->eCurrentState,
			prRangingCtrl->range_measurement_cm ?
				prRangingCtrl->range_measurement_cm : 0);

	}

	return i4BytesWritten;
}

int
priv_driver_set_nan_5g_160(struct net_device *prNetDev, char *pcCommand,
			  int i4TotalLen)
{
	struct ADAPTER *prAdapter = NULL;
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret;
	uint32_t u4Enable = 0;

	prGlueInfo = *((struct GLUE_INFO **)netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	u4Ret = kalkStrtou32(apcArgv[1], 0, &(u4Enable));
	if (u4Ret) {
		DBGLOG(REQ, WARN,
		       "parse nan-5g-160 error (u4Enable) u4Ret=%d\n",
		       u4Ret);
		return -1;
	}

	if (!prAdapter) {
		DBGLOG(REQ, WARN, "adapter null\n");
		return -1;
	}

	prAdapter->rWifiVar.ucNan5gBandwidth =
		u4Enable ? NAN_CHNL_BW_160 : NAN_CHNL_BW_80;

	return 0;
}

#if CFG_SUPPORT_NAN_R4_PAIRING
int
priv_driver_set_sendnik(struct net_device *prNetDev, char *pcCommand,
		int i4TotalLen)
{
	struct ADAPTER *prAdapter = NULL;
	struct GLUE_INFO *prGlueInfo = NULL;

	if (!prNetDev) {
		DBGLOG(NAN, ERROR, "prNetDev error!\n");
		return -1;
	}

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **)netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	if (!prAdapter) {
		DBGLOG(REQ, ERROR, "prAdapter error\n");
		return -1;
	}

	if (nanGetFeatureIsSigma(prAdapter)) {
		sigma_nik_exchange_run = true;
		DBGLOG(NAN, INFO,
			"[pairing-keyEx] sigma trigger nik exchange\n");
	}

	return 0;
}
#endif /* CFG_SUPPORT_NAN_R4_PAIRING */
#if CFG_SUPPORT_NAN_FAST_DISC
int priv_driver_set_nan_fast_discovery(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct _NAN_CMD_EVENT_SET_DISC_BCN_T rNanSetDiscBcn = {};
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t u4Ret = 0, u4Slot = 0;
	uint32_t rStatus = 0;
	int8_t i = 0, j = 0;

	prGlueInfo = *((struct GLUE_INFO **)netdev_priv(prNetDev));
	if (!prGlueInfo) {
		DBGLOG(NAN, ERROR, "prGlueInfo is NULL");
		return -1;
	}

	prAdapter = prGlueInfo->prAdapter;
	if (prAdapter == NULL) {
		DBGLOG(NAN, ERROR, "prGlueInfo->prAdapter is NULL");
		return -1;
	}

	DBGLOG(NAN, INFO, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(NAN, INFO, "argc is %i\n", i4Argc);

	if (i4Argc >= 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Slot);
		if (u4Ret)
			DBGLOG(NAN, INFO, "parse apcArgv error u4Ret=%d\n",
				u4Ret);

		DBGLOG(NAN, INFO,
			"set_fast_discovery %d\n",
			u4Slot);
	} else {
		DBGLOG(NAN, ERROR, "Argc %d < 2", i4Argc);
		return -1;
	}

	kalMemZero(&rNanSetDiscBcn,
		sizeof(struct _NAN_CMD_EVENT_SET_DISC_BCN_T));

	if (u4Slot == 0) {
		DBGLOG(NAN, INFO, "[FastDisc] Periodic based\n");

		rNanSetDiscBcn.ucDiscBcnType = ENUM_DISC_BCN_PERIOD;
		rNanSetDiscBcn.ucDiscBcnPeriod = 100;
	} else {
		DBGLOG(NAN, INFO, "[FastDisc] Slot based\n");
		rNanSetDiscBcn.ucDiscBcnType = ENUM_DISC_BCN_SLOT;
		rNanSetDiscBcn.ucDiscBcnPeriod = 0;
		for (i = 0; i < NAN_TIMELINE_MGMT_SIZE; i++) {
			rNanSetDiscBcn.rDiscBcnTimeline[i].ucMapId = i;
			for (j = 0; j < NAN_TOTAL_DW; j++)
				rNanSetDiscBcn.rDiscBcnTimeline[i]
					.au4AvailMap[j] = 0xFFFF;
		}
	}
	rStatus = nanDevSetDiscBcn(prAdapter, &rNanSetDiscBcn);

	if (rStatus != NAN_STATUS_SUCCESS) {
		DBGLOG(NAN, ERROR, "Set Disc Bcn Period error!!\n");
		return -1;
	}

	return 0;
}
#endif

#if (CFG_SUPPORT_NAN_OVER_MLR == 1)
int priv_driver_set_nan_mlr_policy(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Ret = 0;
	uint8_t ucNanMlrPolicy = 0;

	prGlueInfo = *((struct GLUE_INFO **)netdev_priv(prNetDev));
	if (!prGlueInfo) {
		DBGLOG(NAN, ERROR, "NANMLR prGlueInfo is NULL");
		return -1;
	}

	prAdapter = prGlueInfo->prAdapter;
	if (prAdapter == NULL) {
		DBGLOG(NAN, ERROR, "NANMLR prGlueInfo->prAdapter is NULL");
		return -1;
	}

	DBGLOG(NAN, DEBUG, "NANMLR command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(NAN, DEBUG, "NANMLR argc is %i\n", i4Argc);

	if (i4Argc >= 2) {
		i4Ret = kalkStrtou8(apcArgv[1], 0, &ucNanMlrPolicy);
		if (i4Ret) {
			DBGLOG(NAN, ERROR,
				"NANMLR parse apcArgv error u4Ret=%d\n",
				i4Ret);
			return -1;
		}

		DBGLOG(NAN, DEBUG,
			"NANMLR set_nan_mlr_policy 0x%x->0x%x\n",
			prAdapter->rWifiVar.ucNanMlrPolicy,
			ucNanMlrPolicy);
		prAdapter->rWifiVar.ucNanMlrPolicy = ucNanMlrPolicy;
	} else {
		DBGLOG(NAN, ERROR, "NANMLR Argc %d < 2", i4Argc);
		return -1;
	}

	/* Send COMMAND TO FW */
	nanDevSetMlrPolicy(prAdapter, ucNanMlrPolicy);

	return 0;
}
#endif

static void
set_mocked_nan_concurrent_channel(struct ADAPTER *prAdapter,
				      enum ENUM_NETWORK_TYPE eNetworkType,
				      enum ENUM_BAND eBand,
				      uint8_t ucPrimaryChannel)
{
	struct WIFI_VAR *prWifiVar;

	prWifiVar = &prAdapter->rWifiVar;
	prWifiVar->aucNanMockedChannel[eNetworkType][eBand] = ucPrimaryChannel;

	DBGLOG(REQ, INFO, "Customize net=%u, band=%u, channel=%u",
	       eNetworkType, eBand, ucPrimaryChannel);
}

static int nan_set_mocked_channels(struct ADAPTER *prAdapter,
				   char *pcCommand, int i4TotalLen)
{
	enum ENUM_NETWORK_TYPE eNetworkType;
	enum ENUM_BAND eBand;
	uint8_t ucPrimaryChannel;
	char *token;
	char *networkTypeStr;
	char *bandStr;
	char *saveptr;
	int ret;

	/* Skip the "nan_setch " prefix */
	token = strtok_r(pcCommand, " ", &saveptr);
	if (token == NULL ||
	    kalStrniCmp(token, "nan_setch", kalStrLen("nan_setch")) != 0)
		return -1;

	/* Get the network type */
	networkTypeStr = strtok_r(NULL, "_", &saveptr);
	if (networkTypeStr == NULL)
		return -1;

	/* Get the band */
	bandStr = strtok_r(NULL, "_", &saveptr);
	if (bandStr == NULL)
		return -1;

	/* Get the primary channel */
	token = strtok_r(NULL, "_", &saveptr);
	if (token == NULL)
		return -1;
	ret = kstrtou8(token, 10, &ucPrimaryChannel);
	if (ret)
		return -1;

	if (kalStrniCmp(networkTypeStr, "AIS", kalStrLen("AIS")) == 0 ||
	    kalStrniCmp(networkTypeStr, "STA", kalStrLen("STA")) == 0)
		eNetworkType = NETWORK_TYPE_AIS;
	else if (kalStrniCmp(networkTypeStr, "P2P", kalStrLen("P2P")) == 0 ||
		 kalStrniCmp(networkTypeStr, "SAP", kalStrLen("SAP")) == 0)
		eNetworkType = NETWORK_TYPE_P2P;
	else
		return -1;

	if (kalStrniCmp(bandStr, "2G", kalStrLen("2G")) == 0)
		eBand = BAND_2G4;
	else if (kalStrniCmp(bandStr, "5G", kalStrLen("5G")) == 0)
		eBand = BAND_5G;
#if (CFG_SUPPORT_WIFI_6G == 1)
	else if (kalStrniCmp(bandStr, "6G", kalStrLen("6G")) == 0)
		eBand = BAND_6G;
#endif
	else
		return -1;

	set_mocked_nan_concurrent_channel(prAdapter, eNetworkType,
					  eBand, ucPrimaryChannel);

	nanSchedUpdateP2pAisMcc(prAdapter);
	if (eNetworkType == NETWORK_TYPE_P2P && ucPrimaryChannel)
		nanRescheduleNdlIfNeeded(prAdapter, P2P_CONNECTED, NULL);

	return 0;
}

/**
 * The string in pcCommand could be these types:
 * iwpriv wlan0 driver "nan_setch AIS_6G_5"
 * iwpriv wlan0 driver "nan_setch AIS_5G_149"
 * iwpriv wlan0 driver "nan_setch AIS_2G_1"
 * iwpriv wlan0 driver "nan_setch P2P_6G_5"
 * iwpriv wlan0 driver "nan_setch P2P_5G_36"
 * iwpriv wlan0 driver "nan_setch P2P_2G_11"
 */
int priv_driver_nan_setch(struct net_device *prNetDev,
			  char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	struct ADAPTER *prAdapter;

	if (!prNetDev || GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo || !prGlueInfo->u4ReadyFlag ||
	    kalIsResetting(prGlueInfo)) {
		DBGLOG(REQ, WARN, "driver is not ready\n");
		return -1;
	}

	prAdapter = prGlueInfo->prAdapter;
	DBGLOG(REQ, INFO, "command is %s\n", pcCommand);

	return nan_set_mocked_channels(prAdapter, pcCommand, i4TotalLen);
}


/**
 * The string in pcCommand could be these types:
 * iwpriv wlan0 driver "nan_setps enterApNAN"
 * iwpriv wlan0 driver "nan_setps enterFrPs"
 * iwpriv wlan0 driver "nan_setps terminate"
 */
int priv_driver_nan_set_powersave(struct net_device *prNetDev,
				  char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	struct ADAPTER *prAdapter;

	if (!prNetDev || GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo || !prGlueInfo->u4ReadyFlag ||
	    kalIsResetting(prGlueInfo)) {
		DBGLOG(REQ, WARN, "driver is not ready\n");
		return -1;
	}

	prAdapter = prGlueInfo->prAdapter;
	DBGLOG(REQ, INFO, "command is %s\n", pcCommand);

	return nan_ext_set_powersave(prAdapter, pcCommand, i4TotalLen);
}

/* Sample command:
 * nan_set_prefer_ch 5 44
 * nan_set_prefer_ch 6 37
 */
int priv_driver_set_nan_prefer_channel(struct net_device *prNetDev,
				       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	struct ADAPTER *prAdapter;
	uint32_t rStatus;

	if (!prNetDev || GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo || !prGlueInfo->u4ReadyFlag ||
	    kalIsResetting(prGlueInfo)) {
		DBGLOG(REQ, WARN, "driver is not ready\n");
		return -1;
	}

	prAdapter = prGlueInfo->prAdapter;

	rStatus = nanSchedSetPreferChannel(prAdapter, pcCommand, i4TotalLen);

	return (rStatus == WLAN_STATUS_SUCCESS) ? 0 : -1;
}
#endif

int priv_driver_get_linkspeed(struct net_device *prNetDev,
			      char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct PARAM_LINK_SPEED_EX rLinkSpeed;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	uint32_t u4Rate = 0;
	int32_t i4BytesWritten = 0;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	if (!netif_carrier_ok(prNetDev))
		return -1;

	if (ucBssIndex >= MAX_BSSID_NUM)
		return -EFAULT;

	kalMemSet(&rLinkSpeed, 0, sizeof(rLinkSpeed));
	DBGLOG(REQ, TRACE, "&rLinkSpeed=%p, sizeof=%zu, &u4BufLen=%p",
		&rLinkSpeed, sizeof(rLinkSpeed), &u4BufLen);
	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidQueryLinkSpeed,
			   &rLinkSpeed, sizeof(rLinkSpeed), &u4BufLen,
			   ucBssIndex);
	DBGLOG(REQ, TRACE, "kalIoctlByBssIdx()=%u, prGlueInfo=%p, u4BufLen=%u",
		rStatus, prGlueInfo, u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS)
		return -1;
	u4Rate = rLinkSpeed.rLq[ucBssIndex].u2TxLinkSpeed;
	i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "TxLinkSpeed %u",
				  (unsigned int)(u4Rate * 100));
	DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);
	return i4BytesWritten;

}				/* priv_driver_get_linkspeed */

int priv_driver_ap_get_sta_linkspeed(struct net_device *prNetDev,
			      char *pcCommand, int i4TotalLen)
{
#if CFG_SUPPORT_MBRAIN_BIGDATA
	struct GLUE_INFO *prGlueInfo = NULL;
	struct PARAM_QUERY_STA_BIG_DATA rTxBigData;
	struct PARAM_QUERY_STA_RX_INFO rRxBigData;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	uint32_t u4Rate = 0;
	int32_t i4BytesWritten = 0;
	uint8_t ucBssIndex;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t aucMacAddr[MAC_ADDR_LEN] = {0};
	int32_t i4Argc = 0, i4Ret = 0;
	struct BSS_INFO *prBssInfo = NULL;
	struct STA_RECORD *prStaRec = NULL;
	uint32_t u4CurRxRate, u4MaxRxRate;
	struct RxRateInfo rRxRateInfo = {0};
	int32_t ai4Rssi[4] = {0};

	if (!prNetDev)
		return -1;

	ucBssIndex = wlanGetBssIdx(prNetDev);
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	if (!netif_carrier_ok(prNetDev))
		return -1;

	if (ucBssIndex >= MAX_BSSID_NUM)
		return -EFAULT;

	DBGLOG(REQ, LOUD, "ucBssIdx %u\n",
	       ucBssIndex);
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc < 2)
		return -1;

	i4Ret = priv_driver_inspect_mac_addr(apcArgv[1]);
	if (i4Ret) {
		DBGLOG(REQ, ERROR, "inspect mac format error u4Ret=%d\n",
		       i4Ret);
		return -1;
	}

	i4Ret = sscanf(apcArgv[1], "%02x:%02x:%02x:%02x:%02x:%02x",
		&aucMacAddr[0], &aucMacAddr[1], &aucMacAddr[2],
		&aucMacAddr[3], &aucMacAddr[4], &aucMacAddr[5]);

	if (i4Ret < 0) {
		DBGLOG(INIT, ERROR,
				"incorrect mac\n");
		return -1;
	}
	prBssInfo = GET_BSS_INFO_BY_INDEX(prGlueInfo->prAdapter,
		ucBssIndex);

	/* get Station Record */
	prStaRec = bssGetClientByMac(prGlueInfo->prAdapter,
		prBssInfo, aucMacAddr);
	if (prStaRec == NULL) {
		DBGLOG(REQ, WARN, "can't find station\n");
		i4BytesWritten = -1;
		return -1;
	}

	kalMemSet(&rTxBigData, 0, sizeof(rTxBigData));
	kalMemSet(&rRxBigData, 0, sizeof(rRxBigData));

	rTxBigData.ucWlanIdx = prStaRec->ucWlanIndex;
	COPY_MAC_ADDR(rTxBigData.aucMacAddr, aucMacAddr);

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidQueryStaBigDataByWidx,
			   &rTxBigData, sizeof(rTxBigData), &u4BufLen,
			   ucBssIndex);

	if (rStatus != WLAN_STATUS_SUCCESS)
		return -1;

	DBGLOG(REQ, TRACE, "kalIoctlByBssIdx()=%u, prGlueInfo=%p, u4BufLen=%u",
		rStatus, prGlueInfo, u4BufLen);
	DBGLOG(REQ, TRACE,
		"snr:%u/%u and TxLinkSpeed:%u\n",
		rTxBigData.aucSnr[0],
		rTxBigData.aucSnr[1],
		rTxBigData.u2TxLinkSpeed);
	rRxBigData.prStaRec = prStaRec;
	rRxBigData.pu4CurRate = &u4CurRxRate;
	rRxBigData.pu4MaxRate = &u4MaxRxRate;
	rRxBigData.prRxRateInfo = &rRxRateInfo;
	rRxBigData.pu4Rssi = ai4Rssi;

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidQueryStaLastRxRssi,
			   &rRxBigData, sizeof(rRxBigData), &u4BufLen,
			   ucBssIndex);

	if (rStatus != WLAN_STATUS_SUCCESS)
		return -1;

	DBGLOG(SW4, INFO,
		"Sta_idx[%u] Rx_rate[%u] Rssi[%d, %d, %d, %d]\n",
		prStaRec->ucIndex,
		u4CurRxRate,
		ai4Rssi[0], ai4Rssi[1],
		ai4Rssi[2], ai4Rssi[3]);

	u4Rate = rTxBigData.u2TxLinkSpeed;
	i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "TxLinkSpeed:%u",
				  (unsigned int)u4Rate);
	i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				",RxLinkSpeed=%u,Rssi:%d,%d\n",
				u4CurRxRate,
				ai4Rssi[0], ai4Rssi[1]);
	return i4BytesWritten;
#else
	return -1;
#endif
}				/* priv_driver_ap_get_sta_linkspeed */

int priv_driver_ap_set_ant_nss(struct net_device *prNetDev,
			      char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t u4Parse;
	int32_t i4BytesWritten = 0;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t ucNSS;
	int32_t i4Argc = 0, i4Ret = 0;
	struct BSS_INFO *prBssInfo = NULL;

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	if (!netif_carrier_ok(prNetDev))
		return -1;

	if (ucBssIndex >= MAX_BSSID_NUM)
		return -EFAULT;

	DBGLOG(REQ, LOUD, "ucBssIdx %hhu\n",
	       ucBssIndex);
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc < 2)
		return -1;

	i4Ret = kalkStrtou32(apcArgv[i4Argc - 1], 0, &u4Parse);
	if (i4Ret) {
		DBGLOG(REQ, WARN, "parse apcArgv error u4Ret=%d\n",
			i4Ret);
		return -1;
	}
	ucNSS = (uint8_t) u4Parse;

	prBssInfo = GET_BSS_INFO_BY_INDEX(prGlueInfo->prAdapter,
		ucBssIndex);

	rlmSyncSapAntCtrl(prGlueInfo->prAdapter, ucNSS, ucBssIndex);

	DBGLOG(REQ, INFO, "command result is %s\n", pcCommand);
	return i4BytesWritten;

}				/* priv_driver_ap_get_sta_linkspeed */

int priv_driver_set_band(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct ADAPTER *prAdapter = NULL;
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	uint32_t ucBand = 0;
	enum ENUM_BAND eBand = BAND_NULL;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t u4Ret = 0;
#if CFG_SUPPORT_NCHO
	uint32_t u4BufLen = 0;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
#endif

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	prAdapter = prGlueInfo->prAdapter;
	if (i4Argc >= 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &ucBand);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse ucBand error u4Ret=%d\n",
			       u4Ret);

		eBand = BAND_NULL;
		if (ucBand == CMD_BAND_TYPE_5G)
			eBand = BAND_5G;
		else if (ucBand == CMD_BAND_TYPE_2G)
			eBand = BAND_2G4;

		prAdapter->aePreferBand[KAL_NETWORK_TYPE_AIS_INDEX] = eBand;

#if CFG_SUPPORT_NCHO
		/* Handle NCHO setband */
		rStatus = kalIoctl(prGlueInfo,
			wlanoidSetNchoBand,
			&ucBand, sizeof(ucBand), &u4BufLen);
		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;
#endif
	}

	return 0;
}

int priv_driver_set_country(struct net_device *prNetDev,
			    char *pcCommand, int i4TotalLen)
{

	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t aucCountry[2];

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (regd_is_single_sku_en(prAdapter)) {
		uint8_t i, count;
		struct COUNTRY_CODE_SETTING prCountrySetting = {0};

		/* command like "COUNTRY US", "COUNTRY US1" and
		 * "COUNTRY US01"
		 */
		count = kalStrnLen(apcArgv[1],
		sizeof(((struct COUNTRY_CODE_SETTING *)0)->aucCountryCode));

		for (i = 0; i < count; i++)
			prCountrySetting.aucCountryCode[i] = apcArgv[1][i];

		prCountrySetting.ucCountryLength = count;
		prCountrySetting.fgNeedHoldRtnlLock = 0;
		rStatus = kalIoctl(prGlueInfo,
					wlanoidSetCountryCode,
					&prCountrySetting,
					sizeof(struct COUNTRY_CODE_SETTING),
					&u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;

		return 0;
	}

	/* command like "COUNTRY US", "COUNTRY EU" and "COUNTRY JP" */
	aucCountry[0] = apcArgv[1][0];
	aucCountry[1] = apcArgv[1][1];

	rStatus = kalIoctl(prGlueInfo, wlanoidSetCountryCode,
			   &aucCountry[0], 2, &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS)
		return -1;

	return 0;
}

#if CFG_ENABLE_WIFI_DIRECT
int priv_driver_set_csa_ex(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	struct PARAM_CHAN_SWITCH_INFO rChanSwitchInfo = {0};
	uint32_t u4Ret = 0;
	uint32_t u4SetInfoLen;
	uint8_t ucChannelSwitchCount, ucCount = 0;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;
	int32_t i4BytesWritten = 0;
	enum ENUM_CSA_STATUS rStatus;
	struct BSS_INFO *bss;
	uint32_t u4Idx;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto error;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0 ||
	    p2pFuncRoleToBssIdx(prGlueInfo->prAdapter, ucRoleIdx,
				&ucBssIdx) != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, WARN, "Invalid interface\n");
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "Invalid interface\n");
		goto error;
	}

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);

	bss = GET_BSS_INFO_BY_INDEX(prGlueInfo->prAdapter, ucBssIdx);
	if (!IS_BSS_APGO(bss)) {
		DBGLOG(REQ, WARN, "Incorrect bss opmode\n");
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "Incorrect bss opmode\n");
		goto error;
	}

	rChanSwitchInfo.ucBw = MAX_BW_NUM;
	rChanSwitchInfo.ucMode = MODE_DISALLOW_TX;

	if (kalkStrtou8(apcArgv[1], 0,
		(uint8_t *)&rChanSwitchInfo.eBand) ||
	    kalkStrtou8(apcArgv[2], 0,
	    &rChanSwitchInfo.ucChNum))
		goto error;

	for (u4Idx = 3; u4Idx < i4Argc; u4Idx++) {
		if (kalStrStr(apcArgv[u4Idx], "mode=")) {
			if (kalkStrtou8(apcArgv[u4Idx] + 5, 0,
				&rChanSwitchInfo.ucMode) != 0 ||
			    rChanSwitchInfo.ucMode >= MODE_NUM)
				goto error;
		} else if (kalStrStr(apcArgv[u4Idx], "bw=")) {
			if (kalkStrtou8(apcArgv[u4Idx] + 3, 0,
				&rChanSwitchInfo.ucBw) != 0 ||
			    rChanSwitchInfo.ucBw >= MAX_BW_NUM)
				goto error;
		} else if (kalStrStr(apcArgv[u4Idx], "count=")) {
			if (kalkStrtou8(apcArgv[u4Idx] + 6, 0,
					&ucCount))
				goto error;
		}
	}

	if (ucCount != 0) {
		ucChannelSwitchCount = ucCount;
	} else if (rChanSwitchInfo.ucMode == MODE_ALLOW_TX &&
		prNetDev->ieee80211_ptr->iftype == NL80211_IFTYPE_P2P_GO) {
		ucChannelSwitchCount = DEFAULT_CHANNEL_SWITCH_COUNT;
	} else {
		ucChannelSwitchCount = DEFAULT_CHANNEL_SWITCH_COUNT_BLOCK_TX;
	}
	rChanSwitchInfo.ucChannelSwitchCount =
		ucChannelSwitchCount;
#if CFG_SUPPORT_IDC_CH_SWITCH
	rStatus = p2pFuncIsCsaAllowed(prGlueInfo->prAdapter,
				      bss, rChanSwitchInfo.ucChNum,
				      rChanSwitchInfo.eBand);
	if (rStatus == CSA_STATUS_DFS_NOT_SUP) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "\nNOT support DFS CH.\n");
	} else if (rStatus == CSA_STATUS_NON_PSC_NOT_SUP) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "\nNOT support 6G non-PSC CH.\n");
	} else if (rStatus == CSA_STATUS_NON_WPA3_NOT_SUP) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "\nNOT support 6G non WPA3 Authentication.\n");
	} else if (rStatus == CSA_STATUS_CHNL_ILLEGAL) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "\nIllegal channel.\n");
	} else if (rStatus == CSA_STATUS_PEER_NOT_SUP_CSA) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "\nPeer NOT support CSA.\n");
	} else if (rStatus == CSA_STATUS_PEER_NOT_SUP_CH) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "\nPeer NOT support CH.\n");
	}

	if (rStatus != CSA_STATUS_SUCCESS)
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "\nRunning CSA, but NOT RECOMMENDED\n"
		       "which may cause to disconnect or violate regulations.\n");

#if CFG_SUPPORT_P2P_ECSA
	if (rChanSwitchInfo.ucBw < MAX_BW_NUM) {
		prGlueInfo->prAdapter->rWifiVar
			.prP2pSpecificBssInfo[ucRoleIdx]
			->ucEcsaBw = rChanSwitchInfo.ucBw;
		prGlueInfo->prAdapter->rWifiVar
			.prP2pSpecificBssInfo[ucRoleIdx]
			->fgEcsa = TRUE;
	}
#endif

	u4Ret = kalIoctlByBssIdx(prGlueInfo,
				wlanoidP2pChanSwitch,
				(void *)&rChanSwitchInfo,
				sizeof(struct PARAM_CHAN_SWITCH_INFO),
				&u4SetInfoLen, ucBssIdx);

#else
	DBGLOG(REQ, WARN, "Not support SAP/GO, do nothing!\n");
#endif

	DBGLOG(REQ, DEBUG, "u4Ret is %d\n", u4Ret);

	return i4BytesWritten;

error:
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "FAILED\n");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "Command template:\n");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "iwpriv <interface> driver 'csa_ex <band> <channel> [mode=<mode>] [bw=<bandwidth>] [count=<count>]'\n");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "    <band> - 1: 2.4G, 2: 5G, 3: 6G\n");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "    <mode> - 0: non-blocking TX mode, 1: blocking TX mode\n");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "    <bandwidth> - 0: BW20, 1: BW40, 2: BW80, 3: BW160, 4: BW80+80, 5: BW320-1, 6: BW320-2\n");

	return i4BytesWritten;
}
#endif /* CFG_ENABLE_WIFI_DIRECT */

int priv_driver_get_country(struct net_device *prNetDev,
			    char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t i4BytesWritten = 0;
	uint32_t country = 0;
	char acCountryStr[MAX_COUNTRY_CODE_LEN + 1] = {0};

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

	if (!regd_is_single_sku_en(prAdapter)) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten, "Not Supported.");
		return i4BytesWritten;
	}

	country = rlmDomainGetCountryCode(prAdapter);
	rlmDomainU32ToAlpha(country, acCountryStr);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"\nCountry Code: %s (0x%x)", acCountryStr, country);

	return	i4BytesWritten;
}

int priv_driver_get_channels(struct net_device *prNetDev,
			     char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAd = NULL;
	uint32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
#if (CFG_SUPPORT_SINGLE_SKU == 1)
	uint32_t ch_idx, start_idx, end_idx;
	struct CMD_DOMAIN_CHANNEL *pCh;
	uint32_t ch_num = 0;
	uint8_t maxbw = 160;
	uint32_t u4Ret = 0;
#endif

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	if (!prGlueInfo) {
		DBGLOG(REQ, ERROR, "NULL prGlueInfo\n");
		return -1;
	}
	prAd = prGlueInfo->prAdapter;

	if (!regd_is_single_sku_en(prAd)) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten, "Not Supported.");
		return i4BytesWritten;
	}

#if (CFG_SUPPORT_SINGLE_SKU == 1)
	/**
	 * Usage: iwpriv wlan0 driver "get_channels [2g |5g |ch_num]"
	 **/
	if (i4Argc >= 2 && (apcArgv[1][0] == '2') && (apcArgv[1][1] == 'g')) {
		start_idx = 0;
		end_idx = rlmDomainGetActiveChannelCount(prAd, KAL_BAND_2GHZ);
	} else if (i4Argc >= 2 && (apcArgv[1][0] == '5') &&
	    (apcArgv[1][1] == 'g')) {
		start_idx = rlmDomainGetActiveChannelCount(prAd, KAL_BAND_2GHZ);
		end_idx = rlmDomainGetActiveChannelCount(prAd, KAL_BAND_2GHZ)
			+ rlmDomainGetActiveChannelCount(prAd, KAL_BAND_5GHZ);
	}
#if (CFG_SUPPORT_WIFI_6G == 1)
	else if (i4Argc >= 2 && (apcArgv[1][0] == '6') &&
	    (apcArgv[1][1] == 'g')) {
		start_idx = rlmDomainGetActiveChannelCount(prAd, KAL_BAND_2GHZ)
			+ rlmDomainGetActiveChannelCount(prAd, KAL_BAND_5GHZ);
		end_idx = rlmDomainGetActiveChannelCount(prAd, KAL_BAND_2GHZ)
			+ rlmDomainGetActiveChannelCount(prAd, KAL_BAND_5GHZ)
			+ rlmDomainGetActiveChannelCount(prAd, KAL_BAND_6GHZ);
	}
#endif
	else {
		start_idx = 0;
		end_idx = rlmDomainGetActiveChannelCount(prAd, KAL_BAND_2GHZ)
			+ rlmDomainGetActiveChannelCount(prAd, KAL_BAND_5GHZ)
#if (CFG_SUPPORT_WIFI_6G == 1)
			+ rlmDomainGetActiveChannelCount(prAd, KAL_BAND_6GHZ)
#endif
			;
		if (i4Argc >= 2)
			/* Dump only specified channel */
			u4Ret = kalkStrtou32(apcArgv[1], 0, &ch_num);
	}

	if (regd_is_single_sku_en(prAd)) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten, "\n");

		for (ch_idx = start_idx; ch_idx < end_idx; ch_idx++) {

			pCh = (rlmDomainGetActiveChannels(prAd) + ch_idx);
			maxbw = 160;

			if (ch_num && (ch_num != pCh->u2ChNum))
				continue; /*show specific channel information*/

			/* Channel number */
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten, "CH-%d:",
					pCh->u2ChNum);

			/* Active/Passive */
			if (pCh->eFlags & IEEE80211_CHAN_PASSIVE_FLAG) {
				/* passive channel */
				LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				       " " IEEE80211_CHAN_PASSIVE_STR);
			} else
				LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				       " ACTIVE");

			/* Max BW */
			if (kalIsChFlagMatch(pCh->eFlags, CHAN_NO_160MHZ))
				maxbw = 80;
			if (kalIsChFlagMatch(pCh->eFlags, CHAN_NO_80MHZ))
				maxbw = 40;
			if (kalIsChFlagMatch(pCh->eFlags, CHAN_NO_HT40))
				maxbw = 20;

			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			       " BW_%dMHz", maxbw);

			/* Channel flags */
			if (pCh->eFlags & IEEE80211_CHAN_RADAR)
				LOGBUF(pcCommand, i4TotalLen,
					i4BytesWritten, ", DFS");
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			       "  (flags=0x%x)\n", pCh->eFlags);
		}
	}
#endif

	return i4BytesWritten;
}
#if (CFG_SUPPORT_TRX_LIMITED_CONFIG == 1)
int priv_driver_set_sap_force_trx_config(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	int32_t i4BytesWritten = 0;
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t ucScenarioConfig = 0;
	uint32_t u4Ret = 0;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo)
		return -1;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);

	u4Ret = kalkStrtou8(apcArgv[1], 0, &ucScenarioConfig);

	if (!netif_carrier_ok(prNetDev) &&
		ucScenarioConfig ==
		P2P_FORCE_TRX_CONFIG_1NSS_LOW_POWER) {
		prGlueInfo->prAdapter->rWifiVar.ucSap1NssCfg =
			FEATURE_ENABLED;
	} else if (netif_carrier_ok(prNetDev) &&
		ucScenarioConfig ==
		P2P_FORCE_TRX_CONFIG_1NSS_LOW_POWER) {
		if (mtk_Netdev_To_RoleIdx(
			prGlueInfo, prNetDev, &ucRoleIdx) != 0)
			goto error;
		if (p2pFuncRoleToBssIdx(
			prGlueInfo->prAdapter,
			ucRoleIdx, &ucBssIdx) !=
			WLAN_STATUS_SUCCESS)
			goto error;

		p2pFuncSapNssSwitch(
			prGlueInfo->prAdapter,
			ucBssIdx, 1, 1, 0);

	}
	return i4BytesWritten;
error:
	return -1;
}

int priv_driver_get_force_trx_support(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				   i4TotalLen - i4BytesWritten,
				   "command is GET_TRX_LIMIT_SUPPORT\n\n");

	return i4BytesWritten;
}

#endif

#if CFG_SUPPORT_RADAR_SENSING
static int32_t priv_set_fmcw_radar_settings(
	struct GLUE_INFO *prGlueInfo,
	char *pcFreq,
	char *pcBandWidth,
	char *pcCTSNAV,
	char *pcCBPEnable,
	struct RADAR_SENSING_CTRL_SETTING *prRadarSetting,
	uint32_t u4InfoBufLen,
	uint32_t *pu4BufLen)
{
	struct ADAPTER *prAdapter = prGlueInfo->prAdapter;
	uint32_t u4Freq = 0;
	uint32_t u4BandWidth = 0;
	uint16_t u2CTSNAV = 0;
	uint8_t ucCBPEnable = 0;
	int32_t rStatus = 0;
	bool fgIsFreqVaild = FALSE;
	uint32_t au4BandWidthTable[] = {120, 130, 140, 141, 150, 160, 320};
	uint8_t ucCount = 0;

	if (!prAdapter) {
		DBGLOG(REQ, ERROR, "prAdapter is NULL\n");
		return -1;
	}

	rStatus = kalkStrtou32(pcFreq, 0, &u4Freq);
	fgIsFreqVaild =
		rlmDomainCheckRadarCountryCode(prAdapter, u4Freq);
	if (rStatus || !fgIsFreqVaild) {
		DBGLOG(REQ, ERROR, "invalid Freq = %d\n", u4Freq);
		return -1;
	}

	prRadarSetting->u.rFmcwSetting.u4Freg = u4Freq;
	prAdapter->rFmcwRadarVar.u4Freq = u4Freq;

	rStatus = kalkStrtou32(pcBandWidth, 0, &u4BandWidth);

	for (ucCount = 0;
		ucCount < ARRAY_SIZE(au4BandWidthTable);
		ucCount++) {
		if (u4BandWidth == au4BandWidthTable[ucCount]) {
			prRadarSetting->u.rFmcwSetting.u4BandWidth
				 = u4BandWidth;
			prAdapter->rFmcwRadarVar.u4BandWidth =
				u4BandWidth;
			rStatus = WLAN_STATUS_SUCCESS;
			break;
		}
		rStatus = WLAN_STATUS_FAILURE;
	}

	if (rStatus) {
		DBGLOG(REQ, ERROR, "invalid BandWidth = %d\n"
				, u4BandWidth);
		return -1;
	}

	rStatus = kalkStrtou16(pcCTSNAV, 0, &u2CTSNAV);
	if (rStatus || (u2CTSNAV > 0x7FFF)) {
		DBGLOG(REQ, ERROR, "invalid CTSNAV = %d\n"
					, u2CTSNAV);
		return -1;
	} else if ((u4Freq == 6095000 && u2CTSNAV != 0)) {
		DBGLOG(REQ, ERROR, "6G no support CTSNAV\n");
		return -1;
	}

	prRadarSetting->u.rFmcwSetting.u2CTSNAV = u2CTSNAV;
	prAdapter->rFmcwRadarVar.u2CTSNAV = u2CTSNAV;


	rStatus = kalkStrtou8(pcCBPEnable, 0, &ucCBPEnable);
	if (rStatus || (ucCBPEnable > 2)) {
		DBGLOG(REQ, ERROR, "invalid CBPEnable = %d\n"
					, ucCBPEnable);
		return -1;
	}

	prRadarSetting->u.rFmcwSetting.ucCBPEnable = ucCBPEnable;
	prAdapter->rFmcwRadarVar.ucCBPEnable = ucCBPEnable;
	rStatus = kalIoctl(prGlueInfo,
		wlanoidRadarSensingSetCtrlSetting,
		prRadarSetting,
		u4InfoBufLen,
		pu4BufLen);

	return rStatus;
}

static int32_t priv_set_fmcw_radar_enable(
	struct GLUE_INFO *prGlueInfo,
	char *pcRadarEnable,
	char *pcFpsCnt,
	char *pcBurstCnt,
	struct RADAR_SENSING_CTRL_ENABLE *prRadarEnable,
	uint32_t u4InfoBufLen,
	uint32_t *pu4BufLen)
{
	struct ADAPTER *prAdapter = prGlueInfo->prAdapter;
	uint8_t ucRadarEnable = 0;
	uint8_t ucFpsCnt = 0;
	uint8_t ucBurstCnt = 0;
	uint32_t u4KalStatus = 0;
	int32_t rStatus = 0;

	if (!prAdapter) {
		DBGLOG(REQ, ERROR, "prAdapter is NULL\n");
		return -1;
	}

	prRadarEnable->u.rFmcwEnableCfg.ucFpsCnt = 2;

	rStatus = kalkStrtou8(pcRadarEnable, 0, &ucRadarEnable);

	if (rStatus || (ucRadarEnable > 1)) {
		DBGLOG(REQ, ERROR, "invalid RadarEnable = %d\n"
				, ucRadarEnable);
		return -1;
	}

	prRadarEnable->ucRadarEnable = ucRadarEnable;
	prAdapter->rFmcwRadarVar.ucRadarEnable = ucRadarEnable;

	rStatus = kalkStrtou8(pcFpsCnt, 0, &ucFpsCnt);

	if (rStatus || (ucFpsCnt < 1) || (ucFpsCnt > 10)) {
		DBGLOG(REQ, ERROR,
		"invalid FpsCnt = %d\n", ucFpsCnt);
		return -1;
	}

	prRadarEnable->u.rFmcwEnableCfg.ucFpsCnt = ucFpsCnt;
	prAdapter->rFmcwRadarVar.ucFpsCnt = ucFpsCnt;

	rStatus = kalkStrtou8(pcBurstCnt, 0, &ucBurstCnt);

	if (rStatus || (ucBurstCnt < 1) || (ucBurstCnt > 10)) {
		DBGLOG(REQ, ERROR, "invalid BurstCnt = %d\n"
				, ucBurstCnt);
		return -1;
	}

	prRadarEnable->u.rFmcwEnableCfg.ucBurstCnt = ucBurstCnt;
	prAdapter->rFmcwRadarVar.ucBurstCnt = ucBurstCnt;

	u4KalStatus = kalIoctl(prGlueInfo,
		wlanoidRadarSensingSetEnable,
		prRadarEnable,
		u4InfoBufLen,
		pu4BufLen);

	if (u4KalStatus != WLAN_STATUS_SUCCESS)
		return -1;

	return 0;
}

int priv_driver_set_radar_params(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct RADAR_SENSING_CTRL_SETTING *prRadarSetting = NULL;
	struct RADAR_SENSING_CTRL_ENABLE *prRadarEnable = NULL;
	struct RADAR_CMD_RESP_REPORT *prRadarReport = NULL;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	uint32_t u4BufLen = 0;
	uint32_t u4InfoBufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Offset = 0;
	uint32_t u4RadarType = 0;
	uint8_t ucSubCmdId = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (prGlueInfo == NULL)	{
		DBGLOG(REQ, ERROR, "prGlueInfo is NULL\n");
		return -1;
	}

	prAdapter = prGlueInfo->prAdapter;
	if (prAdapter == NULL) {
		DBGLOG(REQ, ERROR, "prAdapter is NULL\n");
		return -1;
	}

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc < 2)
		goto cmd_invalid;

	rStatus = kalkStrtou8(apcArgv[1], 0, &ucSubCmdId);

	if (rStatus) {
		DBGLOG(REQ, ERROR, "kalkStrtou8 fail.\n");
		u4Offset = -1;
		goto end;
	}

	switch (ucSubCmdId) {
	case ENUM_RADAR_CTRL_SET_RADAR:
		u4InfoBufLen = sizeof(struct RADAR_SENSING_CTRL_SETTING);
		prRadarSetting = kalMemAlloc(u4InfoBufLen, VIR_MEM_TYPE);
		if (prRadarSetting == NULL) {
			DBGLOG(REQ, ERROR, "request RadarCtrl Mem fail.\n");
			u4Offset = -1;
			goto end;
		}

		rStatus = kalkStrtou32(apcArgv[2], 0, &u4RadarType);
		if (rStatus) {
			DBGLOG(REQ, ERROR,
				"invalid RadarType = %d\n",
				u4RadarType);
			goto cmd_invalid;
		}
		prRadarSetting->u4RadarType = u4RadarType;
		prAdapter->rRadarSensingVar.u4RadarType = u4RadarType;

		if (u4RadarType == FMCW_RADAR_SENSING) {

			if (i4Argc != 7) {
				DBGLOG(REQ, ERROR, "invalid params num.\n");
				goto cmd_invalid;
			}

			rStatus = priv_set_fmcw_radar_settings(prGlueInfo,
					apcArgv[3], /* Freq */
					apcArgv[4], /* BandWidth */
					apcArgv[5], /* CTSNAV */
					apcArgv[6], /* CBPEnable */
					prRadarSetting,
					u4InfoBufLen,
					&u4BufLen);
		}

		if (rStatus != WLAN_STATUS_SUCCESS)
			goto cmd_invalid;

		if (rStatus == WLAN_STATUS_SUCCESS) {
			/* Read back the event data from prRadarSetting */
			prRadarReport =
				(struct RADAR_CMD_RESP_REPORT *)prRadarSetting;
			DBGLOG(REQ, INFO,
				"Radar Enable Response: ucStatus=%d\n",
				prRadarReport->ucStatus);
		}

		break;
	case ENUM_RADAR_CTRL_SET_ENABLE_RADAR:
		u4InfoBufLen = sizeof(struct RADAR_SENSING_CTRL_ENABLE);
		prRadarEnable = kalMemAlloc(u4InfoBufLen, VIR_MEM_TYPE);
		if (prRadarEnable == NULL) {
			DBGLOG(REQ, ERROR,
			"request RadarCtrl Mem fail.\n");
			u4Offset = -1;
			goto end;
		}

		u4RadarType = prAdapter->rRadarSensingVar.u4RadarType;

		if (u4RadarType == FMCW_RADAR_SENSING) {
			if (i4Argc != 5) {
				DBGLOG(REQ, ERROR, "invalid params num.\n");
				goto cmd_invalid;
			}

			rStatus = priv_set_fmcw_radar_enable(prGlueInfo,
					apcArgv[2], /* RadarEnable */
					apcArgv[3], /* FpsCnt */
					apcArgv[4], /* BurstCnt */
					prRadarEnable,
					u4InfoBufLen,
					&u4BufLen);

			if (rStatus != WLAN_STATUS_SUCCESS)
				goto cmd_invalid;
		}

		if (rStatus == WLAN_STATUS_SUCCESS) {
			/* Read back the event data from prRadarEnable */
			prRadarReport =
				(struct RADAR_CMD_RESP_REPORT *)prRadarEnable;
			DBGLOG(REQ, INFO,
				"Radar Enable Response: ucStatus=%d\n",
				prRadarReport->ucStatus);
		}

		break;

	default:
		DBGLOG(REQ, ERROR, "invalid Sub-cmd ID = %d.\n", ucSubCmdId);
		goto cmd_invalid;
	}

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "rStatus 0x%8X\n", rStatus);
		u4Offset = -1;
		goto end;
	}

	if (prRadarReport->ucStatus == RADAR_SENSING_CTRL_RESULT_SUCCESS) {
		u4Offset += kalSnprintf(pcCommand + u4Offset,
			i4TotalLen - u4Offset, "SUCCESS\n");
	} else {
		u4Offset += kalSnprintf(pcCommand + u4Offset,
			i4TotalLen - u4Offset, "FAIL\n");
	}

	goto end;

cmd_invalid:

	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
			"\nHelp Menu\n");
	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
			"\tSet Radar: SET_RADAR_PARAMS 0 [Freq] [BW] [CTSNAV] [CBP]\n");
	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
			"\t[Freq]: 5787500, 5800000\n");
	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
			"\t[BW]: 150\n");
	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
			"\t[CTSNAV]: 0 ~ 32767\n");
	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
			"\t[CBP]: 0(off), 1(on), 2(5G off, 6G on)\n\n");
	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
			"\tEnable Radar: SET_RADAR_PARAMS 1 [Control] [FPS] [BurstCnt]\n");
	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
			"\t[Control]: 0(Start), 1(Stop)\n");
	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
			"\t[FPS]: 1 ~ 10\n");
	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
			"\t[BurstCnt]: 1 ~ 10\n");

end:

	if (prRadarSetting != NULL)
		kalMemFree(prRadarSetting, VIR_MEM_TYPE, u4InfoBufLen);
	if (prRadarEnable != NULL)
		kalMemFree(prRadarEnable, VIR_MEM_TYPE, u4InfoBufLen);

	i4BytesWritten = (int32_t)u4Offset;

	return i4BytesWritten;

}

int priv_driver_get_radar_traffic_report(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct WIFI_VAR *prWifiVar = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4RadarType = 0;
	struct RADAR_SENSING_TRAFFIC_INFO_T *prTrafficInfo = NULL;
	struct FMCW_RADAR_TRAFFIC_INFO *prFmcwTrafficInfo;
	uint32_t u4SetBufSize = 0;

	if (!prNetDev) {
		DBGLOG(REQ, ERROR, "prNetDev error!\n");
		goto get_report_invalid;
	}

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (prGlueInfo == NULL)	{
		DBGLOG(REQ, ERROR, "prGlueInfo is NULL\n");
		return -1;
	}

	prAdapter = prGlueInfo->prAdapter;

	if (prAdapter == NULL) {
		DBGLOG(REQ, ERROR, "prAdapter is NULL\n");
		return -1;
	}

	prWifiVar = &prAdapter->rWifiVar;
	u4RadarType = prAdapter->rRadarSensingVar.u4RadarType;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto get_report_invalid;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

	u4SetBufSize =
		sizeof(struct RADAR_SENSING_TRAFFIC_INFO_T);

	prTrafficInfo = kalMemAlloc(u4SetBufSize, VIR_MEM_TYPE);

	if (prTrafficInfo == NULL)
		goto get_report_invalid;

	if (i4Argc != 2) {
		DBGLOG(REQ, ERROR, "%s %d\n", __func__, __LINE__);
		goto get_report_invalid;
	}

	kalMemSet(prTrafficInfo, 0, u4SetBufSize);

	if (strnicmp(apcArgv[1], "GET", strlen("GET")) == 0) {
		prTrafficInfo->ucAction = RADAR_SENSING_REPORT_GET;
	} else if (strnicmp(apcArgv[1], "RESET", strlen("RESET")) == 0) {
		prTrafficInfo->ucAction = RADAR_SENSING_REPORT_RESET;
	} else {
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\nformat:antenna_report [get|reset]");
		kalMemFree(prTrafficInfo, VIR_MEM_TYPE, sizeof(*prTrafficInfo));
		return i4BytesWritten;
	}

	DBGLOG(REQ, LOUD, "rStatus %u\n", rStatus);

	rStatus = kalIoctl(
		prGlueInfo,
		wlanoidRadarSensingGetTrafficReport,
		prTrafficInfo,
		u4SetBufSize, &u4SetBufSize);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		kalMemFree(prTrafficInfo, VIR_MEM_TYPE, sizeof(*prTrafficInfo));
		return -1;
	} else if (prTrafficInfo->ucAction == RADAR_SENSING_REPORT_GET &&
			prAdapter->rFmcwRadarVar.ucRadarEnable) {
		switch (u4RadarType) {
		case FMCW_RADAR_SENSING:
			prFmcwTrafficInfo =
				&prTrafficInfo->u.rFmcwTrafficInfo;
			i4BytesWritten +=
			kalSnprintf(pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"%s\n", "\n");

			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"%s\n",
				"----- Radar Operation Parameters -----");

			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"%-20s%s%d%s\n", "Frequency", " = ",
				prAdapter->rFmcwRadarVar.u4Freq, " Hz");

			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"%-20s%s%d\n", "Bandwidth", " = ",
				prAdapter->rFmcwRadarVar.u4BandWidth);

			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"%-20s%s%d%s\n", "CTS2SELF NAV", " = ",
				prAdapter->rFmcwRadarVar.u2CTSNAV, " us");

			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"%-20s%s%d\n", "CBP Mode", " = ",
				prAdapter->rFmcwRadarVar.ucCBPEnable);

			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"%-20s%s%d\n", "Frame Per Second", " = ",
				prAdapter->rFmcwRadarVar.ucFpsCnt);

			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"%-20s%s%d\n", "Tx Burst Count", " = ",
				prAdapter->rFmcwRadarVar.ucBurstCnt);

			i4BytesWritten += kalSnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d%s\n", "Tx Sample Per Frame", " = ",
			(IS_FEATURE_ENABLED(prWifiVar->fgRadarCoupling)) ?
			100 : 50, "\n");

			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"%s\n", "----- CBP Count -----");

			i4BytesWritten += kalSnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%s\n", "Force CBP Tx", " = ",
			(IS_FEATURE_ENABLED(prWifiVar->fgRadarForceCBPTx)) ?
			"Enable" : "Disable");

			i4BytesWritten += kalSnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "Channel Idle Count", " = ",
			prFmcwTrafficInfo->u4CbpChIdle);

			i4BytesWritten += kalSnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d%s\n", "Channel Busy Count", " = ",
			prFmcwTrafficInfo->u4CbpChBusy,
			"\n");

			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"%s\n", "----- Reason Counter -----");

			i4BytesWritten += kalSnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "CORRECT_DATA", " = ",
			prFmcwTrafficInfo->u4ReasonCode[ENUM_CORRECT_DATA]);

			i4BytesWritten += kalSnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "FAIL_PS_FRAME", " = ",
			prFmcwTrafficInfo->u4ReasonCode[
				ENUM_FAIL_ERROR_CENTRAL_FREQ]);

			i4BytesWritten += kalSnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "FAIL_CHANNEL_BUSY", " = ",
			prFmcwTrafficInfo->u4ReasonCode[
				ENUM_FAIL_CHANNEL_BUSY]);

			i4BytesWritten += kalSnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "FAIL_CTS_FAIL", " = ",
			prFmcwTrafficInfo->u4ReasonCode[ENUM_FAIL_CTS_FAIL]);

			i4BytesWritten += kalSnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "TSSI_CALIBRATION", " = ",
			prFmcwTrafficInfo->u4ReasonCode[ENUM_TSSI_CALIBRATION]);

			i4BytesWritten += kalSnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "DUMP_ACC_DATA", " = ",
			prFmcwTrafficInfo->u4ReasonCode[ENUM_DUMP_ACC_DATA]);

			i4BytesWritten += kalSnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "FAIL_PHASE_CAL", " = ",
			prFmcwTrafficInfo->u4ReasonCode[ENUM_FAIL_PHASE_CAL]);

			i4BytesWritten += kalSnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "FORCE_CBP_TX", " = ",
			prFmcwTrafficInfo->u4ReasonCode[ENUM_FORCE_CBP_TX]);

			i4BytesWritten += kalSnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "MOVE_DATA_FAIL", " = ",
			prFmcwTrafficInfo->u4ReasonCode[ENUM_MOVE_DATA_FAIL]);

			i4BytesWritten += kalSnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%-20s%s%d\n", "SKIP_FOR_SCAN", " = ",
			prFmcwTrafficInfo->u4ReasonCode[ENUM_SKIP_FOR_SCAN]);
			break;
		default:
			break;
		}
	}

	return i4BytesWritten;

get_report_invalid:
	if (prTrafficInfo)
		kalMemFree(prTrafficInfo, VIR_MEM_TYPE, sizeof(*prTrafficInfo));
	if (pcCommand == NULL ||
		i4BytesWritten < 0 ||
		i4TotalLen - i4BytesWritten <= 0) {
		return i4BytesWritten;
	}
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"\nformat:radar_traffic_report [get|reset]");
	return i4BytesWritten;
}

#endif

#if (CFG_SUPPORT_DFS_MASTER == 1)
int priv_driver_set_rdd_op_mode(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct WIFI_EVENT *pEvent = NULL;
	struct EVENT_RDD_OPMODE_CHANGE *prEventBody;
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo)
		goto error;
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0)
		goto error;
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter, ucRoleIdx, &ucBssIdx) !=
		WLAN_STATUS_SUCCESS)
		goto error;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	pEvent = (struct WIFI_EVENT *) kalMemAlloc(sizeof(struct WIFI_EVENT)+
		sizeof(struct EVENT_RDD_OPMODE_CHANGE), VIR_MEM_TYPE);
	if (!pEvent)
		goto error;

	prEventBody = (struct EVENT_RDD_OPMODE_CHANGE *)
		&(pEvent->aucBuffer[0]);
	prEventBody->u2Tag = 2;
	prEventBody->u2EvtLen = 0;
	prEventBody->ucBssBitmap = BIT(3);
	prEventBody->ucEnable = 1;
	prEventBody->ucOpTxNss = 1;
	prEventBody->ucOpRxNss = 1;
	prEventBody->ucAction = 0;

	prEventBody->ucReason = 0;
	prEventBody->ucPriChannel = 36;
	prEventBody->ucChBw = 2;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);

	u4Ret = kalkStrtou8(apcArgv[1], 0, &prEventBody->ucPriChannel);
	u4Ret = kalkStrtou8(apcArgv[2], 0, &prEventBody->ucChBw);
	u4Ret = kalkStrtou8(apcArgv[3], 0, &prEventBody->ucOpTxNss);
	u4Ret = kalkStrtou8(apcArgv[4], 0, &prEventBody->ucOpRxNss);
	u4Ret = kalkStrtou8(apcArgv[5], 0, &prEventBody->ucAction);

	DBGLOG(P2P, INFO,
		"prEventBody.ucVersion = %d\n",
		prEventBody->u2Tag);

	cnmRddOpmodeEventHandler(prGlueInfo->prAdapter,
		(struct WIFI_EVENT *) pEvent);
	kalMemFree(pEvent,
		VIR_MEM_TYPE, sizeof(struct WIFI_EVENT)+
		sizeof(struct EVENT_RDD_OPMODE_CHANGE));

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"\n rdd op change event 1");

	return i4BytesWritten;
error:
	if (pEvent) {
		kalMemFree(pEvent,
			VIR_MEM_TYPE, sizeof(struct WIFI_EVENT)+
			sizeof(struct EVENT_RDD_OPMODE_CHANGE));
	}
	return -1;
}

int priv_driver_set_dfs_channel_available(
				struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t u4Ret = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4BytesWritten = 0;
	uint8_t ucChannel = 0;
	uint8_t ucBw = 0;
	uint8_t ucAvailable = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));


	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc >= 4) {
		u4Ret = kalkStrtou8(apcArgv[1], 0, &ucAvailable);
		if (u4Ret) {
			DBGLOG(REQ, ERROR, "parse argc[1] error u4Ret=%d\n",
			       u4Ret);
			return -1;
		}

		u4Ret = kalkStrtou8(apcArgv[2], 0, &ucChannel);
		if (u4Ret) {
			DBGLOG(REQ, ERROR, "parse argc[2] error u4Ret=%d\n",
			       u4Ret);
			return -1;
		}

		u4Ret = kalkStrtou8(apcArgv[3], 0, &ucBw);
		if (u4Ret) {
			DBGLOG(REQ, ERROR, "parse argc[3] error u4Ret=%d\n",
			       u4Ret);
			return -1;
		}

		p2pFuncSetDfsChannelAvailable(prGlueInfo->prAdapter,
			ucAvailable, ucChannel, ucBw);
	} else if (i4Argc >= 3) {
		u4Ret = kalkStrtou8(apcArgv[1], 0, &ucChannel);
		if (u4Ret) {
			DBGLOG(REQ, ERROR, "parse argc[1] error u4Ret=%d\n",
			       u4Ret);
			return -1;
		}

		u4Ret = kalkStrtou8(apcArgv[2], 0, &ucAvailable);
		if (u4Ret) {
			DBGLOG(REQ, ERROR, "parse argc[2] error u4Ret=%d\n",
			       u4Ret);
			return -1;
		}

		p2pFuncSetDfsChannelAvailable(prGlueInfo->prAdapter,
			ucAvailable, ucChannel, MAX_BW_20MHZ);
	}

	return	i4BytesWritten;
}

int priv_driver_show_dfs_state(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten, "\nDFS State: \"%s\"",
			p2pFuncShowDfsState(prGlueInfo->prAdapter));

	return	i4BytesWritten;
}

int priv_driver_show_dfs_help(struct net_device *prNetDev,
			      char *pcCommand, int i4TotalLen)
{
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);


	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\n--iwpriv wlanX driver \"show_dfs_state\"\n");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\nINACTIVE: RDD disable or temporary RDD disable");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\nCHECKING: During CAC time");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\nACTIVE  : In-serive monitoring");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\nDETECTED: Has detected radar but hasn't moved to new channel\n");

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\n--iwpriv wlanX driver \"show_dfs_cac_time\"\n");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\nShow the remaining time of CAC\n");

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\n--iwpriv wlanX set ByPassCac=yy\n");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\nValue yy: set the time of CAC\n");

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\n--iwpriv wlanX set RDDReport=yy\n");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\nValue yy is \"0\" or \"1\"");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\n\"0\": Emulate RDD0 manual radar event");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\n\"1\": Emulate RDD1 manual radar event\n");

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\n--iwpriv wlanX set RadarDetectMode=yy\n");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\nValue yy is \"0\" or \"1\"");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\n\"0\": Switch channel when radar detected (default)");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\n\"1\": Do not switch channel when radar detected");

	return	i4BytesWritten;
}

int priv_driver_show_dfs_cac_time(struct net_device *prNetDev,
				  char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (p2pFuncGetDfsState(prGlueInfo->prAdapter) != DFS_STATE_CHECKING) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "\nNot in CAC period");
		return i4BytesWritten;
	}

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\nRemaining time of CAC: %dsec, detect cnt: %d",
	       p2pFuncGetCacRemainingTime(),
	       p2pFuncGetRadarDetectCnt());

	return	i4BytesWritten;
}

int priv_driver_dfs_cac_start(struct net_device *prNetDev,
				  char *pcCommand, int i4TotalLen)
{
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4BytesWritten = 0;
	uint32_t u4Ret = 0;
	uint32_t ucBw = 0;
	uint32_t ucBwVht = 0;
	uint32_t ucCh = 0;
	struct GLUE_INFO *prGlueInfo = NULL;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;
	struct RF_CHANNEL_INFO rRfChnlInfo;
	struct MSG_P2P_DFS_CAC *prP2pStartCacMsg =
		(struct MSG_P2P_DFS_CAC *) NULL;
	struct P2P_ROLE_FSM_INFO *prP2pRoleFsmInfo =
			(struct P2P_ROLE_FSM_INFO *) NULL;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0)
		return -1;

	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter, ucRoleIdx, &ucBssIdx) !=
	    WLAN_STATUS_SUCCESS)
		return -1;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);


	if (i4Argc >= 3) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &ucBw);
		u4Ret = kalkStrtou32(apcArgv[2], 0, &ucCh);
	}
	DBGLOG(REQ, DEBUG, "u4Ret is %d\n", u4Ret);

	kalMemZero(&rRfChnlInfo, sizeof(struct RF_CHANNEL_INFO));

	rRfChnlInfo.ucChannelNum = ucCh;
	rRfChnlInfo.ucChnlBw = ucBw;
	rRfChnlInfo.u2PriChnlFreq = nicChannelNum2Freq(ucCh, BAND_5G) / 1000;
	/* 5G sco no matter */
	rRfChnlInfo.u4CenterFreq1 = nicGetS1Freq(BAND_5G, ucCh, CHNL_EXT_RES,
						 ucBw);
	rRfChnlInfo.u4CenterFreq2 = 0;

	prP2pRoleFsmInfo = P2P_ROLE_INDEX_2_ROLE_FSM_INFO(
				prGlueInfo->prAdapter, ucRoleIdx);
	if (prP2pRoleFsmInfo)
		prP2pRoleFsmInfo->eDfsChnlBw = ucBw;

	p2pFuncSetChannel(prGlueInfo->prAdapter, ucRoleIdx, &rRfChnlInfo);

	if (rRfChnlInfo.eBand == BAND_5G &&
	    p2pFuncGetDfsState(prGlueInfo->prAdapter) == DFS_STATE_DETECTED)
		p2pFuncSetDfsState(prGlueInfo->prAdapter, DFS_STATE_INACTIVE);

	prP2pStartCacMsg = (struct MSG_P2P_DFS_CAC *)
		cnmMemAlloc(prGlueInfo->prAdapter,
			RAM_TYPE_MSG, sizeof(struct MSG_P2P_DFS_CAC));
	if (prP2pStartCacMsg == NULL)
		return	i4BytesWritten;

	if (ucBw > 1)
		ucBwVht = (enum ENUM_CHANNEL_WIDTH)ucBw-1;
	else
		ucBwVht = CW_20_40MHZ;

	prP2pStartCacMsg->rMsgHdr.eMsgId = MID_MNY_P2P_START_CAC;
	prP2pStartCacMsg->eChannelWidth = (ucBwVht);
	prP2pStartCacMsg->ucRoleIdx = ucRoleIdx;

	mboxSendMsg(prGlueInfo->prAdapter,
		MBOX_ID_0,
		(struct MSG_HDR *) prP2pStartCacMsg,
		MSG_SEND_METHOD_BUF);

	DBGLOG(P2P, INFO, "start cac with ch %d and bw %d\n", ucCh, ucBw);

	return	i4BytesWritten;
}

int priv_driver_dfs_cac_stop(struct net_device *prNetDev,
				  char *pcCommand, int i4TotalLen)
{
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4BytesWritten = 0;
	struct GLUE_INFO *prGlueInfo = NULL;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;
	struct MSG_P2P_DFS_CAC *prP2pStopCacMsg =
		(struct MSG_P2P_DFS_CAC *) NULL;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0)
		return -1;

	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter,
		ucRoleIdx, &ucBssIdx) !=
		WLAN_STATUS_SUCCESS)
		return -1;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	prP2pStopCacMsg = (struct MSG_P2P_DFS_CAC *)
		cnmMemAlloc(prGlueInfo->prAdapter,
			RAM_TYPE_MSG, sizeof(struct MSG_P2P_DFS_CAC));
	if (prP2pStopCacMsg == NULL)
		return i4BytesWritten;

	prP2pStopCacMsg->rMsgHdr.eMsgId = MID_MNY_P2P_STOP_CAC;
	prP2pStopCacMsg->ucRoleIdx = ucRoleIdx;

	mboxSendMsg(prGlueInfo->prAdapter,
		MBOX_ID_0,
		(struct MSG_HDR *) prP2pStopCacMsg,
		MSG_SEND_METHOD_BUF);

	return	i4BytesWritten;
}

int priv_driver_dfs_zerowait_stop(struct net_device *prNetDev,
				  char *pcCommand, int i4TotalLen)
{
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	struct GLUE_INFO *prGlueInfo = NULL;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;
	struct WIFI_VAR *prWifiVar;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0)
		return -1;

	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter,
		ucRoleIdx, &ucBssIdx) !=
		WLAN_STATUS_SUCCESS)
		return -1;
	prWifiVar = &prGlueInfo->prAdapter->rWifiVar;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	p2pFuncStopZerowait(prGlueInfo->prAdapter, ucBssIdx);


	return 0;
}

int32_t _SetRddReport(struct net_device *prNetDev,
	uint8_t ucDbdcIdx)
{
	uint32_t u4BufLen = 0;
	struct PARAM_CUSTOM_SET_RDD_REPORT rSetRddReport;
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t i4Status = WLAN_STATUS_SUCCESS;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	kalMemSet(&rSetRddReport, 0,
		sizeof(struct PARAM_CUSTOM_SET_RDD_REPORT));

	/* Set Rdd Report */
	DBGLOG(INIT, DEBUG, "Set RDD Report - Band: %d\n",
		 ucDbdcIdx);
	rSetRddReport.ucDbdcIdx = ucDbdcIdx;

	i4Status = kalIoctl(prGlueInfo,
		wlanoidQuerySetRddReport, &rSetRddReport,
		sizeof(struct PARAM_CUSTOM_SET_RDD_REPORT), &u4BufLen);

	if (i4Status != WLAN_STATUS_SUCCESS)
		return -EFAULT;

	return i4Status;
}

int priv_driver_rddreport(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret = 0;
	uint8_t ucDbdcIdx = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);

	if (p2pFuncGetDfsState(prGlueInfo->prAdapter) == DFS_STATE_INACTIVE ||
	    p2pFuncGetDfsState(prGlueInfo->prAdapter) == DFS_STATE_DETECTED) {
		DBGLOG(REQ, ERROR,
			"RDD Report is not supported in this DFS state (inactive or deteted)\n");
		return -1;
	}

	if (i4Argc >= 2) {
		u4Ret = kalkStrtou8(apcArgv[1], 0, &ucDbdcIdx);
		if (u4Ret)
			DBGLOG(REQ, ERROR, "parse error u4Ret = %d\n", u4Ret);

		if (ucDbdcIdx > 1)
			ucDbdcIdx = 0;

		_SetRddReport(prNetDev, ucDbdcIdx);
	} else {
		DBGLOG(REQ, DEBUG, "Input insufficient\n");
	}

	return 0;
}

int32_t _SetRadarDetectMode(
	struct net_device *prNetDev,
	uint8_t ucRadarDetectMode)
{
	uint32_t u4BufLen = 0;
	struct PARAM_CUSTOM_SET_RADAR_DETECT_MODE
		rSetRadarDetectMode;
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t i4Status = WLAN_STATUS_SUCCESS;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	kalMemSet(&rSetRadarDetectMode, 0,
		  sizeof(struct PARAM_CUSTOM_SET_RADAR_DETECT_MODE));

	/* Set Rdd Report */
	DBGLOG(INIT, DEBUG, "Set Radar Detect Mode: %d\n",
		   ucRadarDetectMode);
	rSetRadarDetectMode.ucRadarDetectMode = ucRadarDetectMode;

	i4Status = kalIoctl(prGlueInfo,
		wlanoidQuerySetRadarDetectMode, &rSetRadarDetectMode,
		sizeof(struct PARAM_CUSTOM_SET_RADAR_DETECT_MODE), &u4BufLen);

	if (i4Status != WLAN_STATUS_SUCCESS)
		return -EFAULT;

	return i4Status;
}

int priv_driver_radarmode(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret = 0;
	uint8_t ucRadarDetectMode = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);

	if (p2pFuncGetDfsState(prGlueInfo->prAdapter) == DFS_STATE_INACTIVE ||
	    p2pFuncGetDfsState(prGlueInfo->prAdapter) == DFS_STATE_DETECTED) {
		DBGLOG(REQ, ERROR,
			"RDD Report is not supported in this DFS state (inactive or deteted)\n");
		return -1;
	}

	u4Ret = kalkStrtou8(apcArgv[1], 0, &ucRadarDetectMode);
	if (u4Ret)
		DBGLOG(REQ, ERROR, "parse error u4Ret = %d\n", u4Ret);

	if (ucRadarDetectMode >= 1)
		ucRadarDetectMode = 1;

	_SetRadarDetectMode(prNetDev, ucRadarDetectMode);

	return 0;
}

int priv_driver_radarevent(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct EVENT_RDD_REPORT rEventBody;
	int32_t i4BytesWritten = 0;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo)
		goto error;
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0)
		goto error;
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter, ucRoleIdx, &ucBssIdx) !=
		WLAN_STATUS_SUCCESS)
		goto error;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

	if (p2pFuncGetDfsState(prGlueInfo->prAdapter) != DFS_STATE_CHECKING) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"\nNot in CAC period");
	}

	cnmRadarDetectEvent(prGlueInfo->prAdapter,
		(struct WIFI_EVENT *) &rEventBody);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"\nRemaining time of CAC: %dsec",
		p2pFuncGetCacRemainingTime());

	return	i4BytesWritten;

error:

	return -1;
}
#endif

#if CFG_SUPPORT_IDC_CH_SWITCH
int priv_driver_set_idc_bmp(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct WIFI_EVENT *pEvent;
	struct EVENT_LTE_SAFE_CHN *prEventBody;
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;
	uint8_t ucIdx;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret = 0;
	uint8_t ucIdcBmpIdx[ENUM_SAFE_CH_MASK_MAX_NUM] = {0};

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo)
		goto error;
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0)
		goto error;
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter, ucRoleIdx, &ucBssIdx) !=
		WLAN_STATUS_SUCCESS)
		goto error;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	pEvent = (struct WIFI_EVENT *) kalMemAlloc(sizeof(struct WIFI_EVENT)+
		sizeof(struct EVENT_LTE_SAFE_CHN), VIR_MEM_TYPE);
	if (!pEvent)
		return -1;

	prEventBody = (struct EVENT_LTE_SAFE_CHN *) &(pEvent->aucBuffer[0]);
	prEventBody->ucVersion = 2;
	prEventBody->u4Flags = BIT(0);
	DBGLOG(P2P, INFO,
		"prEventBody.ucVersion = %d\n",
		prEventBody->ucVersion);
	DBGLOG(P2P, INFO,
		"prEventBody.u4Flags = 0x%08x\n",
		prEventBody->u4Flags);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);

	u4Ret = kalkStrtou8(apcArgv[1], 0, &ucIdcBmpIdx[0]);
	u4Ret = kalkStrtou8(apcArgv[2], 0, &ucIdcBmpIdx[1]);
	u4Ret = kalkStrtou8(apcArgv[3], 0, &ucIdcBmpIdx[2]);
	u4Ret = kalkStrtou8(apcArgv[4], 0, &ucIdcBmpIdx[3]);
	DBGLOG(REQ, ERROR, "ucIdcBmpIdx = (%d,%d,%d,%d)\n",
		ucIdcBmpIdx[0],
		ucIdcBmpIdx[1],
		ucIdcBmpIdx[2],
		ucIdcBmpIdx[3]);

	/* Statistics from FW is valid */
	for (ucIdx = 0;
		ucIdx < ENUM_SAFE_CH_MASK_MAX_NUM;
		ucIdx++) {
		prEventBody->rLteSafeChn.
		au4SafeChannelBitmask[ucIdx] = BIT(ucIdcBmpIdx[ucIdx]);
		DBGLOG(P2P, INFO,
			"[CSA]LTE safe channels[%d]=0x%08x\n",
			ucIdx,
			prEventBody->rLteSafeChn.
			au4SafeChannelBitmask[ucIdx]);
	}
	cnmIdcDetectHandler(prGlueInfo->prAdapter,
		(struct WIFI_EVENT *) pEvent);
	kalMemFree(pEvent,
		VIR_MEM_TYPE, sizeof(struct WIFI_EVENT)+
		sizeof(struct EVENT_LTE_SAFE_CHN));

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"\n idv event 1");

	return i4BytesWritten;
error:

	return -1;
}
#endif

#if CFG_SUPPORT_WFD
int priv_driver_set_miracast(struct net_device *prNetDev,
			     char *pcCommand, int i4TotalLen)
{

	struct ADAPTER *prAdapter = NULL;
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t i4BytesWritten = 0;
	/* WLAN_STATUS rStatus = WLAN_STATUS_SUCCESS; */
	/* UINT_32 u4BufLen = 0; */
	int32_t i4Argc = 0;
	uint32_t ucMode = 0;
	struct WFD_CFG_SETTINGS *prWfdCfgSettings =
				(struct WFD_CFG_SETTINGS *) NULL;
	struct MSG_WFD_CONFIG_SETTINGS_CHANGED *prMsgWfdCfgUpdate =
				(struct MSG_WFD_CONFIG_SETTINGS_CHANGED *) NULL;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t u4Ret = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	prAdapter = prGlueInfo->prAdapter;
	if (i4Argc >= 2) {
		/* ucMode = kalStrtoul(apcArgv[1], NULL, 0); */
		u4Ret = kalkStrtou32(apcArgv[1], 0, &ucMode);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse ucMode error u4Ret=%d\n",
			       u4Ret);

		if (g_ucMiracastMode == (uint8_t) ucMode) {
			/* XXX: continue or skip */
			/* XXX: continue or skip */
		}

		g_ucMiracastMode = (uint8_t) ucMode;
		prMsgWfdCfgUpdate = cnmMemAlloc(prAdapter, RAM_TYPE_MSG,
				sizeof(struct MSG_WFD_CONFIG_SETTINGS_CHANGED));

		if (prMsgWfdCfgUpdate != NULL) {

			prWfdCfgSettings =
				&(prAdapter->rWifiVar.rWfdConfigureSettings);
			prMsgWfdCfgUpdate->rMsgHdr.eMsgId =
						MID_MNY_P2P_WFD_CFG_UPDATE;
			prMsgWfdCfgUpdate->prWfdCfgSettings = prWfdCfgSettings;

			if (ucMode == MIRACAST_MODE_OFF) {
				prWfdCfgSettings->ucWfdEnable = 0;
				kalSnprintf(pcCommand, i4TotalLen,
					 CMD_SET_CHIP " mira 0");
			} else if (ucMode == MIRACAST_MODE_SOURCE) {
				prWfdCfgSettings->ucWfdEnable = 1;
				kalSnprintf(pcCommand, i4TotalLen,
					 CMD_SET_CHIP " mira 1");
			} else if (ucMode == MIRACAST_MODE_SINK) {
				prWfdCfgSettings->ucWfdEnable = 2;
				kalSnprintf(pcCommand, i4TotalLen,
					 CMD_SET_CHIP " mira 2");
			} else {
				prWfdCfgSettings->ucWfdEnable = 0;
				kalSnprintf(pcCommand, i4TotalLen,
					 CMD_SET_CHIP " mira 0");
			}
			/* Customer request: Only scan active channels in
			 * WFD scenario
			*/
			if (prWfdCfgSettings->ucWfdEnable > 0) {
				DBGLOG(REQ, DEBUG,
					"[mtk] enable Mira, set SkipDFS\n");
				prAdapter->rWifiVar.rScanInfo.fgSkipDFS = 1;
			} else {
				DBGLOG(REQ, DEBUG,
					"[mtk] Disable Mira, unset SkipDFS\n");
				prAdapter->rWifiVar.rScanInfo.fgSkipDFS = 0;
			}

			/* Set mira mode to FW first */
			priv_driver_set_chip_config(prNetDev, pcCommand,
						    i4TotalLen);

			/* Update WFD settings including WMM parameters */
			mboxSendMsg(prAdapter, MBOX_ID_0, (struct MSG_HDR *)
				    prMsgWfdCfgUpdate, MSG_SEND_METHOD_BUF);
		} /* prMsgWfdCfgUpdate */
		else {
			ASSERT(FALSE);
			i4BytesWritten = -1;
		}
	}

	/* i4Argc */
	return i4BytesWritten;
}
#endif

int parseValueInString(
	char **pcCommand,
	const char *acDelim,
	void *aucValue,
	int u4MaxLen)
{
	uint8_t *pcPtr;
	uint32_t u4Len;
	uint8_t *pucValueHead = NULL;
	uint8_t *pucValueTail = NULL;

	if (*pcCommand
		&& !kalStrnCmp(*pcCommand, acDelim, kalStrLen(acDelim))) {
		pcPtr = kalStrSep(pcCommand, "=,");
		pucValueHead = *pcCommand;
		pcPtr = kalStrSep(pcCommand, "=,");
		DBGLOG(REQ, TRACE, "pucValueHead = %s\n", pucValueHead);
		if (pucValueHead) {
			u4Len = kalStrLen(pucValueHead);
			if (*pcCommand) {
				pucValueTail = *pcCommand - 1;
				u4Len = pucValueTail - pucValueHead;
			}
			if (u4Len > u4MaxLen)
				u4Len = u4MaxLen;

			/* MAC */
			if (!kalStrnCmp(acDelim, "MAC=", kalStrLen(acDelim))) {
				u8 *addr = aucValue;

				wlanHwAddrToBin(pucValueHead, addr);
				DBGLOG(REQ, TRACE, "MAC type");
			} else {
				u8 *addr = aucValue;

				kalStrnCpy(addr, pucValueHead, u4Len);
				*((char *)aucValue + u4Len) = '\0';
				DBGLOG(REQ, TRACE,
					"STR type = %s\n", (char *)aucValue);
			}
			return 0;
		}
	}

	return -1;
}

#if CFG_ENABLE_WIFI_DIRECT
int priv_driver_set_ap_set_mac_acl(struct net_device *prNetDev,
		char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	uint8_t aucValue[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Count = 0, i4Mode = 0;
	int i = 0;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto error;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	/* get Bss Index from ndev */
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0)
		goto error;
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter, ucRoleIdx, &ucBssIdx) !=
		WLAN_STATUS_SUCCESS)
		goto error;

	DBGLOG(REQ, DEBUG, "ucRoleIdx = %d\n", ucRoleIdx);
	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIdx);
	if (!prBssInfo) {
		DBGLOG(REQ, WARN, "bss is not active\n");
		goto error;
	}

	/* Mode */
	if (parseValueInString(&pcCommand,
		"MAC_MODE=", &aucValue, WLAN_CFG_ARGV_MAX)) {
		DBGLOG(REQ, ERROR, "[MODE] parse error\n");
		goto error;
	}
	if (kalkStrtou32(aucValue, 0, &i4Mode)) {
		DBGLOG(REQ, ERROR, "[MODE] convert to int error\n");
		goto error;
	}
	if (i4Mode == 0)
		prBssInfo->rACL.ePolicy = PARAM_CUSTOM_ACL_POLICY_DISABLE;
	else if (i4Mode == 1)
		prBssInfo->rACL.ePolicy = PARAM_CUSTOM_ACL_POLICY_DENY;
	else if (i4Mode == 2)
		prBssInfo->rACL.ePolicy = PARAM_CUSTOM_ACL_POLICY_ACCEPT;
	else {
		DBGLOG(REQ, ERROR, "[MODE] invalid ACL policy= %d\n", i4Mode);
		goto error;
	}

	/* Count */
	/* No need to parse count for diabled mode */
	if (prBssInfo->rACL.ePolicy != PARAM_CUSTOM_ACL_POLICY_DISABLE) {
		if (parseValueInString(&pcCommand,
			"MAC_CNT=", &aucValue, WLAN_CFG_ARGV_MAX)) {
			DBGLOG(REQ, ERROR, "[CNT] parse count error\n");
			goto error;
		}
		if (kalkStrtou32(aucValue, 0, &i4Count)) {
			DBGLOG(REQ, ERROR, "[CNT] convert to int error\n");
			goto error;
		}
		if (i4Count > MAX_NUMBER_OF_ACL) {
			DBGLOG(REQ, ERROR, "[CNT] invalid count > max ACL\n");
			goto error;
		}
	}

	/* MAC */
	if (prBssInfo->rACL.u4Num) {
		/* Clear */
		kalMemZero(&prBssInfo->rACL.rEntry[0],
			sizeof(struct PARAM_CUSTOM_ACL_ENTRY) * MAC_ADDR_LEN);
		prBssInfo->rACL.u4Num = 0;
	}

	if (prBssInfo->rACL.ePolicy != PARAM_CUSTOM_ACL_POLICY_DISABLE) {
		for (i = 0; i < i4Count; i++) {
			/* Add */
			if (parseValueInString(&pcCommand,
				"MAC=", &aucValue, WLAN_CFG_ARGV_MAX))
				break;
			COPY_MAC_ADDR(prBssInfo->rACL.rEntry[i].aucAddr,
				      &aucValue);
			DBGLOG(REQ, DEBUG,
				"[MAC] add mac addr " MACSTR " to ACL(%d).\n",
				MAC2STR(prBssInfo->rACL.rEntry[i].aucAddr), i);
		}

		prBssInfo->rACL.u4Num = i;
		/* check ACL affects any existent association */
		p2pRoleUpdateACLEntry(prAdapter, ucBssIdx);
		DBGLOG(REQ, DEBUG,
			"[MAC] Mode = %d, #ACL = %d, count = %d\n",
			i4Mode, i, i4Count);
	}

	return i4BytesWritten;

error:
	return -1;
}

int priv_driver_set_ap_set_cfg(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct WIFI_VAR *prWifiVar = NULL;
	uint8_t aucValue[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t ucRoleIdx = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4MaxCount = 0, i4Channel = 0;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto error;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;
	prWifiVar = &prAdapter->rWifiVar;

	/* get role index from ndev */
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0)
		goto error;

	DBGLOG(REQ, DEBUG, "ucRoleIdx = %d\n", ucRoleIdx);

	/* Cfg */
	if (parseValueInString(&pcCommand, "ASCII_CMD=",
		&aucValue, WLAN_CFG_ARGV_MAX)) {
		DBGLOG(REQ, ERROR, "[CFG] cmd parse error\n");
		goto error;
	}
	if (kalStrnCmp(aucValue, "AP_CFG", 6)) {
		DBGLOG(REQ, ERROR, "[CFG] sub cmd parse error\n");
		goto error;
	}

	/* Channel */
	if (parseValueInString(&pcCommand, "CHANNEL=",
		&aucValue, WLAN_CFG_ARGV_MAX)) {
		DBGLOG(REQ, ERROR, "[CH] parse error\n");
		goto error;
	}
	if (kalkStrtou32(aucValue, 0, &i4Channel)) {
		DBGLOG(REQ, ERROR, "[CH] convert to int error\n");
		goto error;
	}

	/* Max SCB */
	if (parseValueInString(&pcCommand, "MAX_SCB=",
		&aucValue, WLAN_CFG_ARGV_MAX)) {
		DBGLOG(REQ, ERROR, "[MAX_SCB] parse error\n");
		goto error;
	}
	if (kalkStrtou32(aucValue, 0, &i4MaxCount)) {
		DBGLOG(REQ, ERROR, "[MAX_SCB] convert to int error\n");
		goto error;
	}

	/* Overwrite AP channel */
	prWifiVar->ucApChannel = i4Channel;

	/* Set max clients of Hotspot */
	kalP2PSetMaxClients(prGlueInfo, i4MaxCount, ucRoleIdx);

	DBGLOG(REQ, DEBUG,
		"[CFG] CH = %d, MAX_SCB = %d\n",
		i4Channel, i4MaxCount);

	return i4BytesWritten;

error:
	return -1;
}

int priv_driver_set_ap_get_sta_list(struct net_device *prNetDev,
		char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	struct LINK *prClientList;
	struct STA_RECORD *prCurrStaRec, *prNextStaRec;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;
	int32_t i4BytesWritten = 0;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto error;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	/* get Bss Index from ndev */
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0)
		goto error;
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter, ucRoleIdx, &ucBssIdx) !=
		WLAN_STATUS_SUCCESS)
		goto error;

	DBGLOG(REQ, DEBUG, "ucRoleIdx = %d\n", ucRoleIdx);
	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIdx);
	if (!prBssInfo) {
		DBGLOG(REQ, WARN, "bss is not active\n");
		goto error;
	}

	prClientList = &prBssInfo->rStaRecOfClientList;
	LINK_FOR_EACH_ENTRY_SAFE(prCurrStaRec,
		prNextStaRec, prClientList, rLinkEntry, struct STA_RECORD) {
		if (!prCurrStaRec) {
			DBGLOG(REQ, WARN, "NULL STA_REC\n");
			break;
		}
		DBGLOG(SW4, DEBUG, "STA[%u] [" MACSTR "]\n",
			prCurrStaRec->ucIndex,
			MAC2STR(prCurrStaRec->aucMacAddr));
		i4BytesWritten += kalSnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			""MACSTR"\n",
			MAC2STR(prCurrStaRec->aucMacAddr));
	}

	return i4BytesWritten;

error:
	return -1;
}

int priv_driver_set_ap_sta_disassoc(struct net_device *prNetDev,
				  char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint8_t aucValue[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t ucRoleIdx = 0;
	int32_t i4BytesWritten = 0;
	struct MSG_P2P_CONNECTION_ABORT *prDisconnectMsg =
		(struct MSG_P2P_CONNECTION_ABORT *) NULL;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto error;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	/* get role index from ndev */
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0)
		goto error;

	DBGLOG(REQ, DEBUG, "ucRoleIdx = %d\n", ucRoleIdx);

	if (parseValueInString(&pcCommand, "MAC=",
		&aucValue, WLAN_CFG_ARGV_MAX)) {
		DBGLOG(REQ, ERROR, "[MAC] parse error\n");
		goto error;
	}

	prDisconnectMsg =
		(struct MSG_P2P_CONNECTION_ABORT *)
		cnmMemAlloc(prGlueInfo->prAdapter, RAM_TYPE_MSG,
			sizeof(struct MSG_P2P_CONNECTION_ABORT));
	if (prDisconnectMsg == NULL) {
		ASSERT(FALSE);
		goto error;
	}

	prDisconnectMsg->rMsgHdr.eMsgId = MID_MNY_P2P_CONNECTION_ABORT;
	prDisconnectMsg->ucRoleIdx = ucRoleIdx;
	COPY_MAC_ADDR(prDisconnectMsg->aucTargetID, aucValue);
	prDisconnectMsg->u2ReasonCode = REASON_CODE_UNSPECIFIED;
	prDisconnectMsg->fgSendDeauth = TRUE;

	mboxSendMsg(prGlueInfo->prAdapter,
		MBOX_ID_0,
		(struct MSG_HDR *) prDisconnectMsg,
		MSG_SEND_METHOD_BUF);

	return i4BytesWritten;

error:
	return -1;
}
int priv_driver_set_ap_nss(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret = 0;
	uint8_t ucTxNss = 0;
	uint8_t ucRxNss = 0;
	uint8_t ucBssIndex = 0;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto error;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo)
		goto error;
	prAdapter = prGlueInfo->prAdapter;
	if (!prAdapter)
		goto error;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	ucBssIndex = wlanGetBssIdx(prNetDev);
	if (ucBssIndex >= MAX_BSSID_NUM)
		goto error;

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIndex);
	if (!prBssInfo)
		goto error;


	u4Ret = kalkStrtou8(apcArgv[1], 0, &ucTxNss);
	u4Ret = kalkStrtou8(apcArgv[2], 0, &ucRxNss);

	if (u4Ret) {
		DBGLOG(REQ, WARN, "parse apcArgv error u4Ret=%d\n",
			u4Ret);
		goto error;
	}
	DBGLOG(P2P, INFO,
		"BssIndex: %u, TxNss: %u, RxNss: %u\n",
		ucBssIndex,
		ucTxNss, ucRxNss);

	if (!p2pFuncSapNssSwitch(prAdapter,
		ucBssIndex,
		ucTxNss, ucRxNss, 1))
		goto error;



	return 0;

error:
	return -EFAULT;
}
#if (CFG_SUPPORT_TRX_LIMITED_CONFIG == 1)
int priv_driver_try_set_ap_trx_nss(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret = 0;
	uint8_t ucTxNss = 0;
	uint8_t ucRxNss = 0;
	uint8_t ucBssIndex = 0;
	uint8_t ucParse = 0;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto error;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo)
		goto error;
	prAdapter = prGlueInfo->prAdapter;
	if (!prAdapter)
		goto error;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	ucBssIndex = wlanGetBssIdx(prNetDev);
	if (ucBssIndex >= MAX_BSSID_NUM)
		goto error;

	prBssInfo = prAdapter->aprBssInfo[ucBssIndex];
	if (!prBssInfo)
		goto error;

	if (i4Argc >= 3) {
		u4Ret = kalkStrtou8(apcArgv[1], 0, &ucParse);
		if (u4Ret) {
			DBGLOG(REQ, WARN, "parse apcArgv error u4Ret=%d\n",
				u4Ret);
			goto error;
		}
		ucTxNss = ucParse;

		u4Ret = kalkStrtou8(apcArgv[2], 0, &ucParse);
		if (u4Ret) {
			DBGLOG(REQ, WARN, "parse apcArgv error u4Ret=%d\n",
				u4Ret);
			goto error;
		}
		ucRxNss = ucParse;

		if (!p2pFuncSapTryNssSwitch(prAdapter,
			ucBssIndex,
			ucTxNss, ucRxNss))
			goto error;
	} else {
		DBGLOG(REQ, WARN, "Invalid Nss Config\n");
	}


	return 0;

error:
	return -EFAULT;
}

int priv_driver_sap_trx_nss_mon_trigger(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret = 0;
	uint8_t ucPeriod = 0;
	uint8_t ucBssIndex = 0;
	uint8_t ucParse = 0;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto error;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo)
		goto error;
	prAdapter = prGlueInfo->prAdapter;
	if (!prAdapter)
		goto error;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	ucBssIndex = wlanGetBssIdx(prNetDev);
	if (ucBssIndex >= MAX_BSSID_NUM)
		goto error;

	prBssInfo = prAdapter->aprBssInfo[ucBssIndex];
	if (!prBssInfo)
		goto error;

	if (i4Argc >= 1) {
		u4Ret = kalkStrtou8(apcArgv[i4Argc - 1], 0, &ucParse);
		if (u4Ret) {
			DBGLOG(REQ, WARN, "parse apcArgv error u4Ret=%d\n",
				u4Ret);
			goto error;
		}
		ucPeriod = ucParse;

		if (!p2pFuncSapNssMon(prAdapter,
			ucBssIndex,	ucPeriod))
			goto error;
	} else {
		DBGLOG(REQ, WARN, "Invalid Nss Config=%d\n",
			ucPeriod);
	}


	return 0;

error:
	return -EFAULT;
}

int priv_driver_sap_trx_nss_mon_get(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t ucBssIndex = 0;
	struct P2P_ROLE_FSM_INFO *prP2pRoleFsmInfo =
			(struct P2P_ROLE_FSM_INFO *) NULL;
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto error;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo)
		goto error;
	prAdapter = prGlueInfo->prAdapter;
	if (!prAdapter)
		goto error;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	ucBssIndex = wlanGetBssIdx(prNetDev);
	if (ucBssIndex >= MAX_BSSID_NUM)
		goto error;

	prBssInfo = prAdapter->aprBssInfo[ucBssIndex];
	if (!prBssInfo)
		goto error;

	prP2pRoleFsmInfo =
			P2P_ROLE_INDEX_2_ROLE_FSM_INFO(
			prGlueInfo->prAdapter,
			prBssInfo->u4PrivateData);
	if (!prP2pRoleFsmInfo)
		goto error;

	DBGLOG(REQ, INFO, "(1R, 2R)Nss = (%u, %u)\n",
			prP2pRoleFsmInfo->uc1NssRxCount,
			prP2pRoleFsmInfo->uc2NssRxCount);

	i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
		"(1R, 2R)Nss = (%u, %u)\n",
		prP2pRoleFsmInfo->uc1NssRxCount,
		prP2pRoleFsmInfo->uc2NssRxCount);
	DBGLOG(REQ, DEBUG, "%s: command result is %s\n", __func__, pcCommand);

	return i4BytesWritten;

error:
	return -EFAULT;
}
#endif
int priv_driver_set_ap_bw(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint8_t ucBw;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc >= 1) {
		u4Ret = kalkStrtou32(apcArgv[i4Argc - 1], 0, &u4Parse);
		if (u4Ret) {
			DBGLOG(REQ, WARN, "parse apcArgv error u4Ret=%d\n",
				u4Ret);
			goto error;
		}
		ucBw = (uint8_t) u4Parse;

		if (ucBw < MAX_BW_UNKNOWN) {
			prGlueInfo->prAdapter->rWifiVar.ucAp5gBandwidth = ucBw;

			DBGLOG(REQ, STATE,
				"ApBW = %d\n", ucBw);
	} else
			DBGLOG(REQ, WARN, "Invalid bw=%d\n",
				ucBw);
	} else {
		DBGLOG(INIT, ERROR,
		  "iwpriv apx SET_AP_BW <value>\n");
	}

	return i4BytesWritten;

error:
	return -1;
}

int
__priv_set_ap(struct net_device *prNetDev,
	struct iw_request_info *prIwReqInfo,
	union iwreq_data *prIwReqData, char *pcExtra)
{
	uint32_t u4SubCmd = 0;
	uint16_t u2Cmd = 0;
	int32_t i4TotalFixLen = 1024;
	int32_t i4CmdFound = 0;
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);
	ASSERT(prIwReqData);
	if (!prNetDev || !prIwReqData) {
		DBGLOG(REQ, DEBUG,
			"invalid param(0x%p, 0x%p)\n",
		prNetDev, prIwReqData);
		return -EINVAL;
	}

	u2Cmd = prIwReqInfo->cmd;
	DBGLOG(REQ, DEBUG, "prIwReqInfo->cmd %x\n", u2Cmd);

	u4SubCmd = (uint32_t) prIwReqData->data.flags;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	ASSERT(prGlueInfo);
	if (!prGlueInfo) {
		DBGLOG(REQ, DEBUG,
			"invalid prGlueInfo(0x%p, 0x%p)\n",
			prNetDev,
			*((struct GLUE_INFO **) netdev_priv(prNetDev)));
		return -EINVAL;
	}

	DBGLOG(REQ, DEBUG, "prIwReqData->data.length %u\n",
		prIwReqData->data.length);

	ASSERT(IW_IS_GET(u2Cmd));
	if (prIwReqData->data.length != 0) {
		if (!kal_access_ok(VERIFY_READ, prIwReqData->data.pointer,
			prIwReqData->data.length)) {
			DBGLOG(REQ, DEBUG, "access_ok Read fail written = %d\n",
				i4BytesWritten);
			return -EFAULT;
		}
		if (prIwReqData->data.length >
			CMD_OID_BUF_LENGTH) {
			DBGLOG(REQ, DEBUG,
				"illegal cmd length\n");
			return -EFAULT;
		}
		if (copy_from_user(aucOidBuf,
			prIwReqData->data.pointer,
			prIwReqData->data.length)) {
			DBGLOG(REQ, DEBUG,
				"%s copy_form_user fail written = %d\n",
				__func__,
				prIwReqData->data.length);
				return -EFAULT;
		}
		/* prIwReqData->data.length include the terminate '\0' */
		aucOidBuf[prIwReqData->data.length - 1] = 0;
	}

	DBGLOG(REQ, DEBUG, "aucBuf %s\n", aucOidBuf);

	if (!pcExtra)
		goto exit;

	i4CmdFound = 1;
	switch (u2Cmd) {
	case IOC_AP_GET_STA_LIST:
	i4BytesWritten =
		priv_driver_set_ap_get_sta_list(
		prNetDev,
		pcExtra,
		i4TotalFixLen);
		break;
	case IOC_AP_SET_MAC_FLTR:
	i4BytesWritten =
		priv_driver_set_ap_set_mac_acl(
		prNetDev,
		aucOidBuf,
		i4TotalFixLen);
	  break;
	case IOC_AP_SET_CFG:
	i4BytesWritten =
		priv_driver_set_ap_set_cfg(
		prNetDev,
		aucOidBuf,
		i4TotalFixLen);
	  break;
	case IOC_AP_STA_DISASSOC:
	i4BytesWritten =
		priv_driver_set_ap_sta_disassoc(
		prNetDev,
		aucOidBuf,
		i4TotalFixLen);
	  break;
	case IOC_AP_SET_NSS:
	i4BytesWritten =
		priv_driver_set_ap_nss(
		prNetDev,
		aucOidBuf,
		i4TotalFixLen);
	  break;
	case IOC_AP_SET_BW:
	i4BytesWritten =
		priv_driver_set_ap_bw(
		prNetDev,
		aucOidBuf,
		i4TotalFixLen);
	  break;
	default:
		i4CmdFound = 0;
		break;
	}

	if (i4CmdFound == 0)
		DBGLOG(REQ, DEBUG,
			"Unknown driver command\n");

	if (i4BytesWritten >= 0) {
		if ((i4BytesWritten == 0) && (i4TotalFixLen > 0)) {
			/* reset the command buffer */
			pcExtra[0] = '\0';
		} else if (i4BytesWritten >= i4TotalFixLen) {
			DBGLOG(REQ, DEBUG,
			       "i4BytesWritten %d > i4TotalFixLen < %d\n",
			       i4BytesWritten, i4TotalFixLen);
			i4BytesWritten = i4TotalFixLen;
		} else {
			pcExtra[i4BytesWritten] = '\0';
			i4BytesWritten++;
		}
	}

	DBGLOG(REQ, DEBUG, "i4BytesWritten = %d\n", i4BytesWritten);

exit:

	DBGLOG(REQ, DEBUG, "pcExtra done\n");

	if (i4BytesWritten >= 0)
		prIwReqData->data.length = i4BytesWritten;

	return 0;
}

int
priv_set_ap(struct net_device *prNetDev,
	struct iw_request_info *prIwReqInfo,
	union iwreq_data *prIwReqData, char *pcExtra)
{
#if BUILD_QA_DBG
	return __priv_set_ap(prNetDev, prIwReqInfo,
		prIwReqData, pcExtra);
#else
	DBGLOG(REQ, WARN, "not support in user load");
	return 0;
#endif
}
#endif /* CFG_ENABLE_WIFI_DIRECT */

#if CFG_WOW_SUPPORT
int priv_driver_set_wow(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct WOW_CTRL *pWOW_CTRL = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret = 0;
	uint32_t Enable = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	pWOW_CTRL = &prGlueInfo->prAdapter->rWowCtrl;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	u4Ret = kalkStrtou32(apcArgv[1], 0, &Enable);

	if (u4Ret) {
		DBGLOG(REQ, LOUD, "parse bEnable error u4Ret=%d\n", u4Ret);
		return -EINVAL;
	}

	DBGLOG(INIT, DEBUG, "CMD set_wow_enable = %d\n", Enable);
	DBGLOG(INIT, DEBUG, "Scenario ID %d\n", pWOW_CTRL->ucScenarioId);
	DBGLOG(INIT, DEBUG, "ucBlockCount %d\n",
	       pWOW_CTRL->ucBlockCount);
	DBGLOG(INIT, DEBUG, "interface %d\n",
	       pWOW_CTRL->astWakeHif[0].ucWakeupHif);
	DBGLOG(INIT, DEBUG, "gpio_pin %d\n",
	       pWOW_CTRL->astWakeHif[0].ucGpioPin);
	DBGLOG(INIT, DEBUG, "gpio_level 0x%x\n",
	       pWOW_CTRL->astWakeHif[0].ucTriggerLvl);
	DBGLOG(INIT, DEBUG, "gpio_timer %d\n",
	       pWOW_CTRL->astWakeHif[0].u4GpioInterval);
	kalWowProcess(prGlueInfo, Enable);

	return 0;
}

int priv_driver_set_wow_enable(struct net_device *prNetDev,
				      char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct WOW_CTRL *pWOW_CTRL = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret = 0;
	uint8_t ucEnable = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	pWOW_CTRL = &prGlueInfo->prAdapter->rWowCtrl;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= 2) {
		u4Ret = kalkStrtou8(apcArgv[1], 0, &ucEnable);

		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse bEnable error u4Ret=%d\n",
				u4Ret);

		pWOW_CTRL->fgWowEnable = ucEnable;

		DBGLOG(PF, DEBUG, "WOW enable %d\n", pWOW_CTRL->fgWowEnable);

		return 0;
	} else
		return -1;
}

int priv_driver_set_wow_par(struct net_device *prNetDev,
				   char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct WOW_CTRL *pWOW_CTRL = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t u4Ret = 0;
	uint8_t	ucWakeupHif = 0, GpioPin = 0, ucGpioLevel = 0, ucBlockCount = 0,
		ucScenario = 0;
	uint32_t u4GpioTimer = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	pWOW_CTRL = &prGlueInfo->prAdapter->rWowCtrl;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= 7) {

		u4Ret = kalkStrtou8(apcArgv[1], 0, &ucWakeupHif);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse ucWakeupHif error u4Ret=%d\n",
			       u4Ret);
		pWOW_CTRL->astWakeHif[0].ucWakeupHif = ucWakeupHif;

		u4Ret = kalkStrtou8(apcArgv[2], 0, &GpioPin);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse GpioPin error u4Ret=%d\n",
			       u4Ret);
		pWOW_CTRL->astWakeHif[0].ucGpioPin = GpioPin;

		u4Ret = kalkStrtou8(apcArgv[3], 0, &ucGpioLevel);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse Gpio level error u4Ret=%d\n",
			       u4Ret);
		pWOW_CTRL->astWakeHif[0].ucTriggerLvl = ucGpioLevel;

		u4Ret = kalkStrtou32(apcArgv[4], 0, &u4GpioTimer);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse u4GpioTimer error u4Ret=%d\n",
			       u4Ret);
		pWOW_CTRL->astWakeHif[0].u4GpioInterval = u4GpioTimer;

		u4Ret = kalkStrtou8(apcArgv[5], 0, &ucScenario);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse ucScenario error u4Ret=%d\n",
			       u4Ret);
		pWOW_CTRL->ucScenarioId = ucScenario;

		u4Ret = kalkStrtou8(apcArgv[6], 0, &ucBlockCount);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse ucBlockCnt error u4Ret=%d\n",
			       u4Ret);
		pWOW_CTRL->ucBlockCount = ucBlockCount;

		DBGLOG(INIT, DEBUG, "gpio_scenario%d\n",
		       pWOW_CTRL->ucScenarioId);
		DBGLOG(INIT, DEBUG, "interface %d\n",
		       pWOW_CTRL->astWakeHif[0].ucWakeupHif);
		DBGLOG(INIT, DEBUG, "gpio_pin %d\n",
		       pWOW_CTRL->astWakeHif[0].ucGpioPin);
		DBGLOG(INIT, DEBUG, "gpio_level %d\n",
		       pWOW_CTRL->astWakeHif[0].ucTriggerLvl);
		DBGLOG(INIT, DEBUG, "gpio_timer %d\n",
		       pWOW_CTRL->astWakeHif[0].u4GpioInterval);

		return 0;
	} else
		return -1;


}

int priv_driver_set_wow_udpport(struct net_device *prNetDev,
				       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct WOW_CTRL *pWOW_CTRL = NULL;
	int32_t i4Argc = 0;
	int8_t *apcPortArgv[WLAN_CFG_ARGV_MAX_LONG] = { 0 }; /* to input 20 port
							      */
	int32_t u4Ret = 0, ii;
	uint8_t	ucVer = 0, ucCount;
	uint16_t u2Port = 0;
	uint16_t *pausPortArry;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	pWOW_CTRL = &prGlueInfo->prAdapter->rWowCtrl;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgumentLong(pcCommand, &i4Argc, apcPortArgv);
	DBGLOG(REQ, WARN, "argc is %i\n", i4Argc);

	/* example: set_wow_udp 0 5353,8080 (set) */
	/* example: set_wow_udp 1 (clear) */

	if (i4Argc >= 3) {

		/* Pick Max */
#if CFG_ANV_OR_LATER == 1
#define MAX_PORT_LIMIT (MAX_TCP_UDP_PORT - 1)
#else
#define MAX_PORT_LIMIT MAX_TCP_UDP_PORT
#endif
		if (i4Argc - 2 > MAX_PORT_LIMIT) {
			DBGLOG(PF, ERROR, "ucCount=%d out of size\n",
				i4Argc - 2);
			return -1;
		}
		ucCount = i4Argc - 2;
		DBGLOG(PF, DEBUG, "UDP ucCount=%d\n", ucCount);

		u4Ret = kalkStrtou8(apcPortArgv[1], 0, &ucVer);
		if (u4Ret) {
			DBGLOG(REQ, LOUD, "parse ucWakeupHif error u4Ret=%d\n",
			       u4Ret);
			return -1;
		}

		/* IPv4/IPv6 */
		DBGLOG(PF, DEBUG, "ucVer=%d\n", ucVer);
		if (ucVer == 0) {
			pWOW_CTRL->stWowPort.ucIPv4UdpPortCnt = ucCount;
			pausPortArry = pWOW_CTRL->stWowPort.ausIPv4UdpPort;
		} else {
			pWOW_CTRL->stWowPort.ucIPv6UdpPortCnt = ucCount;
			pausPortArry = pWOW_CTRL->stWowPort.ausIPv6UdpPort;
		}

		/* Port */
		for (ii = 0; ii < ucCount; ii++) {
			u4Ret = kalkStrtou16(apcPortArgv[ii+2], 0, &u2Port);
			if (u4Ret) {
				DBGLOG(PF, ERROR,
				       "parse u2Port error u4Ret=%d\n", u4Ret);
				return -1;
			}

			pausPortArry[ii] = u2Port;
			DBGLOG(PF, DEBUG, "ucPort=%d, idx=%d\n", u2Port, ii);
		}

		return 0;
	} else if (i4Argc == 2) {

		u4Ret = kalkStrtou8(apcPortArgv[1], 0, &ucVer);
		if (u4Ret) {
			DBGLOG(REQ, LOUD, "parse ucWakeupHif error u4Ret=%d\n",
			       u4Ret);
			return -1;
		}

		if (ucVer == 0) {
			kalMemZero(prGlueInfo->prAdapter->rWowCtrl.stWowPort
				.ausIPv4UdpPort,
				sizeof(uint16_t) * MAX_TCP_UDP_PORT);
			prGlueInfo->prAdapter->rWowCtrl.stWowPort
				.ucIPv4UdpPortCnt = 0;
		} else {
			kalMemZero(prGlueInfo->prAdapter->rWowCtrl.stWowPort
				.ausIPv6UdpPort,
				sizeof(uint16_t) * MAX_TCP_UDP_PORT);
			prGlueInfo->prAdapter->rWowCtrl.stWowPort
				.ucIPv6UdpPortCnt = 0;
		}

		return 0;
	} else
		return -1;

}

int priv_driver_set_wow_tcpport(struct net_device *prNetDev,
				       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct WOW_CTRL *pWOW_CTRL = NULL;
	int32_t i4Argc = 0;
	int8_t *apcPortArgv[WLAN_CFG_ARGV_MAX_LONG] = { 0 }; /* to input 20 port
							      */
	int32_t u4Ret = 0, ii;
	uint8_t	ucVer = 0, ucCount;
	uint16_t u2Port = 0;
	uint16_t *pausPortArry;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	pWOW_CTRL = &prGlueInfo->prAdapter->rWowCtrl;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgumentLong(pcCommand, &i4Argc, apcPortArgv);
	DBGLOG(REQ, WARN, "argc is %i\n", i4Argc);

	/* example: set_wow_tcp 0 5353,8080 (Set) */
	/* example: set_wow_tcp 1 (clear) */

	if (i4Argc >= 3) {

		/* Pick Max */
		ucCount = ((i4Argc - 2) > MAX_TCP_UDP_PORT) ? MAX_TCP_UDP_PORT :
			  (i4Argc - 2);
		DBGLOG(PF, DEBUG, "TCP ucCount=%d\n", ucCount);

		u4Ret = kalkStrtou8(apcPortArgv[1], 0, &ucVer);
		if (u4Ret) {
			DBGLOG(REQ, LOUD, "parse ucWakeupHif error u4Ret=%d\n",
			       u4Ret);
			return -1;
		}

		/* IPv4/IPv6 */
		DBGLOG(PF, DEBUG, "Ver=%d\n", ucVer);
		if (ucVer == 0) {
			pWOW_CTRL->stWowPort.ucIPv4TcpPortCnt = ucCount;
			pausPortArry = pWOW_CTRL->stWowPort.ausIPv4TcpPort;
		} else {
			pWOW_CTRL->stWowPort.ucIPv6TcpPortCnt = ucCount;
			pausPortArry = pWOW_CTRL->stWowPort.ausIPv6TcpPort;
		}

		/* Port */
		for (ii = 0; ii < ucCount; ii++) {
			u4Ret = kalkStrtou16(apcPortArgv[ii+2], 0, &u2Port);
			if (u4Ret) {
				DBGLOG(PF, ERROR,
				       "parse u2Port error u4Ret=%d\n", u4Ret);
				return -1;
			}

			pausPortArry[ii] = u2Port;
			DBGLOG(PF, DEBUG, "ucPort=%d, idx=%d\n", u2Port, ii);
		}

		return 0;
	} else if (i4Argc == 2) {

		u4Ret = kalkStrtou8(apcPortArgv[1], 0, &ucVer);
		if (u4Ret) {
			DBGLOG(REQ, LOUD, "parse ucWakeupHif error u4Ret=%d\n",
			       u4Ret);
			return -1;
		}

		if (ucVer == 0) {
			kalMemZero(
				prGlueInfo->prAdapter->rWowCtrl.stWowPort
				.ausIPv4TcpPort,
				sizeof(uint16_t) * MAX_TCP_UDP_PORT);
			prGlueInfo->prAdapter->rWowCtrl.stWowPort
				.ucIPv4TcpPortCnt = 0;
		} else {
			kalMemZero(
				prGlueInfo->prAdapter->rWowCtrl.stWowPort
				.ausIPv6TcpPort,
				sizeof(uint16_t) * MAX_TCP_UDP_PORT);
			prGlueInfo->prAdapter->rWowCtrl.stWowPort
				.ucIPv6TcpPortCnt = 0;
		}

		return 0;
	} else
		return -1;

}

int priv_driver_get_wow_port(struct net_device *prNetDev,
				    char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct WOW_CTRL *pWOW_CTRL = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t u4Ret = 0, ii;
	uint8_t	ucVer = 0, ucProto = 0;
	uint16_t ucCount;
	uint16_t *pausPortArry;
	int8_t *aucIp[2] = {"IPv4", "IPv6"};
	int8_t *aucProto[2] = {"UDP", "TCP"};

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	pWOW_CTRL = &prGlueInfo->prAdapter->rWowCtrl;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	/* example: get_wow_port 0 0 (ipv4-udp) */
	/* example: get_wow_port 0 1 (ipv4-tcp) */
	/* example: get_wow_port 1 0 (ipv6-udp) */
	/* example: get_wow_port 1 1 (ipv6-tcp) */

	if (i4Argc >= 3) {

		/* 0=IPv4, 1=IPv6 */
		u4Ret = kalkStrtou8(apcArgv[1], 0, &ucVer);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse argc[1] error u4Ret=%d\n",
			       u4Ret);

		/* 0=UDP, 1=TCP */
		u4Ret = kalkStrtou8(apcArgv[2], 0, &ucProto);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse argc[2] error u4Ret=%d\n",
			       u4Ret);

		if (ucVer > 1)
			ucVer = 0;

		if (ucProto > 1)
			ucProto = 0;

		if (ucVer == 0) {
			if (ucProto == 0) {
				/* IPv4/UDP */
				ucCount = pWOW_CTRL->stWowPort.ucIPv4UdpPortCnt;
				pausPortArry =
					pWOW_CTRL->stWowPort.ausIPv4UdpPort;
			} else {
				/* IPv4/TCP */
				ucCount = pWOW_CTRL->stWowPort.ucIPv4TcpPortCnt;
				pausPortArry =
					pWOW_CTRL->stWowPort.ausIPv4TcpPort;
			}
		} else {
			if (ucProto == 0) {
				/* IPv6/UDP */
				ucCount = pWOW_CTRL->stWowPort.ucIPv6UdpPortCnt;
				pausPortArry =
					pWOW_CTRL->stWowPort.ausIPv6UdpPort;
			} else {
				/* IPv6/TCP */
				ucCount = pWOW_CTRL->stWowPort.ucIPv6TcpPortCnt;
				pausPortArry =
					pWOW_CTRL->stWowPort.ausIPv6TcpPort;
			}
		}

		/* Dunp Port */
		for (ii = 0; ii < ucCount; ii++)
			DBGLOG(PF, DEBUG, "ucPort=%d, idx=%d\n",
			       pausPortArry[ii], ii);


		DBGLOG(PF, DEBUG, "[%s/%s] count:%d\n", aucIp[ucVer],
		       aucProto[ucProto], ucCount);

		return 0;
	} else
		return -1;

}

int priv_driver_get_wow_reason(struct net_device *prNetDev,
				   char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int32_t i4BytesWritten = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	struct WOW_CTRL *pWOW_CTRL = NULL;

	if (prNetDev == NULL)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	pWOW_CTRL = &prGlueInfo->prAdapter->rWowCtrl;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (pWOW_CTRL->ucReason != INVALID_WOW_WAKE_UP_REASON)
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"\nwakeup_reason:%d", pWOW_CTRL->ucReason);

	return i4BytesWritten;
}

int priv_driver_get_dongle_type(struct net_device *prNetDev,
				   char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct mt66xx_chip_info *prChipInfo = NULL;
	int32_t i4Argc = 0;
	int32_t i4BytesWritten = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };

	if (prNetDev == NULL)
		return -1;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (prGlueInfo == NULL) {
		DBGLOG(REQ, ERROR, " prGlueInfo is NULL\n");
		return -1;
	}

	prAdapter = prGlueInfo->prAdapter;
	if (prAdapter == NULL) {
		DBGLOG(REQ, ERROR, " prAdapter is NULL\n");
		return -1;
	}

	prChipInfo = prAdapter->chip_info;
	if (prChipInfo == NULL) {
		DBGLOG(REQ, ERROR, " prChipInfo is NULL\n");
		return -1;
	}

	i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "0x%08x",
			(unsigned int)prChipInfo->chip_id);

	DBGLOG(REQ, INFO, "command result is %s\n", pcCommand);

	return i4BytesWritten;
}


#if (CFG_SUPPORT_MDNS_OFFLOAD && CFG_SUPPORT_MDNS_OFFLOAD_TV)
int priv_support_mdns_offload(struct net_device *prNetDev,
		 struct ifreq *prReq,  int i4Cmd)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct MDNS_INFO_UPLAYER_T *prMdnsUplayerInfo = NULL;
	int ret = 0;
	uint32_t u4ret = 0;
	struct MDNS_PARAM_T *prMdnsParam = NULL;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	if (!prReq->ifr_data) {
		DBGLOG(REQ, ERROR, "prReq->ifr_data is NULL.\n");
		return -EINVAL;
	}

	prMdnsUplayerInfo = kzalloc(sizeof(struct MDNS_INFO_UPLAYER_T),
				GFP_KERNEL);
	if (!prMdnsUplayerInfo) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	if (copy_from_user(prMdnsUplayerInfo,
		prReq->ifr_data, sizeof(struct MDNS_INFO_UPLAYER_T))) {
		DBGLOG(REQ, ERROR, "copy_from_user fail\n");
		ret = -EFAULT;
		goto exit;
	}

	prMdnsParam = &prMdnsUplayerInfo->mdns_param;

	if ((prMdnsUplayerInfo->ucCmd < MDNS_CMD_ENABLE)
		|| (prMdnsUplayerInfo->ucCmd > MDNS_CMD_SET_WAKEUP_FLAG)) {
		DBGLOG(REQ, ERROR, "%s: mdns cmd error!\n", __func__);
		ret = -EFAULT;
		goto exit;
	}

	if (prMdnsUplayerInfo->ucCmd == MDNS_CMD_ADD_RECORD) {
		if (!prMdnsParam
		|| (prMdnsParam->query[0].name_length == 0x0)
		|| (prMdnsParam->response_len > MDNS_RESPONSE_RECORD_MAX_LEN)
		|| (prMdnsParam->response_len == 0)) {
			DBGLOG(REQ, ERROR, "mdns param check failed!\n");
			ret = -EFAULT;
			goto exit;
		}
	} else {
		if (!prMdnsParam) {
			DBGLOG(REQ, ERROR, "mdns param is NULL!\n");
			ret = -EFAULT;
			goto exit;
		}
	}

	u4ret = kalMdnsProcess(prGlueInfo, prMdnsUplayerInfo);
	if (u4ret == WLAN_STATUS_SUCCESS)
		ret = 0;
	else if (u4ret == WLAN_STATUS_FAILURE)
		ret = -1;
exit:
	kfree(prMdnsUplayerInfo);
	return ret;
}
#endif


#if CFG_SUPPORT_MDNS_OFFLOAD

#if TEST_CODE_FOR_MDNS
/* test code for mdns offload */

/* _googlecast.tcp.local */
uint8_t ptr_name[100] = {
			0x0b, 0x5f, 0x67, 0x6f, 0x6f, 0x67, 0x6c, 0x65,
			0x63, 0x61, 0x73, 0x74, 0x04, 0x5f, 0x74, 0x63,
			0x70, 0x05, 0x6c, 0x6f, 0x63, 0x61, 0x6c, 0x00};

/* _googlezone._tcp.local */
uint8_t ptr_name2[100] = {
			0x0b, 0x5f, 0x67, 0x6f, 0x6f, 0x67, 0x6c, 0x65,
			0x7a, 0x6f, 0x6e, 0x65, 0x04, 0x5f, 0x74, 0x63,
			0x70, 0x05, 0x6c, 0x6f, 0x63, 0x61, 0x6c, 0x00};

uint8_t response[500] = {
		0x00, 0x00, 0x84, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
		0x00, 0x02, 0x0b, 0x5f, 0x67, 0x6f, 0x6f, 0x67, 0x6c, 0x65,
		0x63, 0x61, 0x73, 0x74, 0x04, 0x5f, 0x74, 0x63, 0x70, 0x05,
		0x6c, 0x6f, 0x63, 0x61, 0x6c, 0x00, 0x00, 0x0c, 0x00, 0x01,
		0x00, 0x00, 0x00, 0x78, 0x00, 0x18, 0x15, 0x69, 0x73, 0x74,
		0x6f, 0x2d, 0x38, 0x61, 0x61, 0x30, 0x31, 0x38, 0x66, 0x63,
		0x34, 0x30, 0x37, 0x63, 0x64, 0x66, 0x65, 0x64, 0xc0, 0x0c,
		0xc0, 0x2e, 0x00, 0x21, 0x80, 0x01, 0x00, 0x00, 0x00, 0x78,
		0x00, 0x1f, 0x00, 0x00, 0x00, 0x00, 0x1f, 0x49, 0x10, 0x38,
		0x61, 0x61, 0x30, 0x31, 0x38, 0x66, 0x63, 0x34, 0x30, 0x37,
		0x63, 0x64, 0x66, 0x65, 0x64, 0x05, 0x6c, 0x6f, 0x63, 0x61,
		0x6c, 0xc0, 0x1d, 0xc0, 0x2e, 0x00, 0x21, 0x80, 0x01, 0x00,
		0x00, 0x00, 0x78, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x1f,
		0x49, 0xc0, 0x58};

uint8_t response2[500] = {
		0x00, 0x00, 0x84, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
		0x00, 0x03, 0x0b, 0x5f, 0x67, 0x6f, 0x6f, 0x67, 0x6c, 0x65,
		0x7a, 0x6f, 0x6e, 0x65, 0x04, 0x5f, 0x74, 0x63, 0x70, 0x05,
		0x6c, 0x6f, 0x63, 0x61, 0x6c, 0x00, 0x00, 0x0c, 0x00, 0x01,
		0x00, 0x00, 0x00, 0x78, 0x00, 0x27, 0x24, 0x61, 0x31, 0x33,
		0x39, 0x36, 0x63, 0x32, 0x66, 0x2d, 0x38, 0x66, 0x30, 0x32,
		0x2d, 0x39, 0x35, 0x33, 0x65, 0x2d, 0x30, 0x31, 0x61, 0x64,
		0x2d, 0x30, 0x61, 0x64, 0x31, 0x33, 0x31, 0x30, 0x64, 0x65,
		0x63, 0x65, 0x32, 0xc0, 0x0c, 0xc0, 0x2e, 0x00, 0x10, 0x80,
		0x01, 0x00, 0x00, 0x11, 0x94, 0x00, 0x38, 0x23, 0x69, 0x64,
		0x3d, 0x35, 0x31, 0x31, 0x32, 0x32, 0x43, 0x34, 0x38, 0x41,
		0x39, 0x38, 0x33, 0x30, 0x33, 0x30, 0x38, 0x30, 0x46, 0x32,
		0x46, 0x44, 0x32, 0x44, 0x43, 0x30, 0x36, 0x34, 0x36, 0x35,
		0x35, 0x37, 0x46, 0x13, 0x5f, 0x5f, 0x63, 0x6f, 0x6d, 0x6d,
		0x6f, 0x6e, 0x5f, 0x74, 0x69, 0x6d, 0x65, 0x5f, 0x5f, 0x3d,
		0x30, 0x7c, 0x30, 0xc0, 0x2e, 0x00, 0x21, 0x80, 0x01, 0x00,
		0x00, 0x00, 0x78, 0x00, 0x2d, 0x00, 0x00, 0x00, 0x00, 0x27,
		0x11, 0x24, 0x61, 0x31, 0x33, 0x39, 0x36, 0x63, 0x32, 0x66,
		0x2d, 0x38, 0x66, 0x30, 0x32, 0x2d, 0x39, 0x35, 0x33, 0x65,
		0x2d, 0x30, 0x31, 0x61, 0x64, 0x2d, 0x30, 0x61, 0x64, 0x31,
		0x33, 0x31, 0x30, 0x64, 0x65, 0x63, 0x65, 0x32, 0xc0, 0x1d,
		0xc0, 0xab, 0x00, 0x01, 0x80, 0x01, 0x00, 0x00, 0x00, 0x78,
		0x00, 0x04, 0xc0, 0xab, 0x1f, 0x44};

uint8_t response3[500] = {
		0x03, 0x00, 0x84, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
		0x00, 0x03, 0x0b, 0x5f, 0x67, 0x6f, 0x6f, 0x67, 0x6c, 0x65,
		0x7a, 0x6f, 0x6e, 0x65, 0x04, 0x5f, 0x74, 0x63, 0x70, 0x05,
		0x6c, 0x6f, 0x63, 0x61, 0x6c, 0x00, 0x00, 0x0c, 0x00, 0x01,
		0x00, 0x00, 0x00, 0x78, 0x00, 0x27, 0x24, 0x61, 0x31, 0x33,
		0x39, 0x36, 0x63, 0x32, 0x66, 0x2d, 0x38, 0x66, 0x30, 0x32,
		0x2d, 0x39, 0x35, 0x33, 0x65, 0x2d, 0x30, 0x31, 0x61, 0x64,
		0x2d, 0x30, 0x61, 0x64, 0x31, 0x33, 0x31, 0x30, 0x64, 0x65,
		0x63, 0x65, 0x32, 0xc0, 0x0c, 0xc0, 0x2e, 0x00, 0x10, 0x80,
		0x01, 0x00, 0x00, 0x11, 0x94, 0x00, 0x38, 0x23, 0x69, 0x64,
		0x3d, 0x35, 0x31, 0x31, 0x32, 0x32, 0x43, 0x34, 0x38, 0x41,
		0x39, 0x38, 0x33, 0x30, 0x33, 0x30, 0x38, 0x30, 0x46, 0x32,
		0x46, 0x44, 0x32, 0x44, 0x43, 0x30, 0x36, 0x34, 0x36, 0x35,
		0x35, 0x37, 0x46, 0x13, 0x5f, 0x5f, 0x63, 0x6f, 0x6d, 0x6d,
		0x6f, 0x6e, 0x5f, 0x74, 0x69, 0x6d, 0x65, 0x5f, 0x5f, 0x3d,
		0x30, 0x7c, 0x30, 0xc0, 0x2e, 0x00, 0x21, 0x80, 0x01, 0x00,
		0x00, 0x00, 0x78, 0x00, 0x2d, 0x00, 0x00, 0x00, 0x00, 0x27,
		0x11, 0x24, 0x61, 0x31, 0x33, 0x39, 0x36, 0x63, 0x32, 0x66,
		0x2d, 0x38, 0x66, 0x30, 0x32, 0x2d, 0x39, 0x35, 0x33, 0x65,
		0x2d, 0x30, 0x31, 0x61, 0x64, 0x2d, 0x30, 0x61, 0x64, 0x31,
		0x33, 0x31, 0x30, 0x64, 0x65, 0x63, 0x65, 0x32, 0xc0, 0x1d,
		0xc0, 0xab, 0x00, 0x01, 0x80, 0x01, 0x00, 0x00, 0x00, 0x78,
		0x00, 0x04, 0xc0, 0xab, 0x1f, 0x03};

uint8_t response4[500] = {
		0x04, 0x00, 0x84, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
		0x00, 0x03, 0x0b, 0x5f, 0x67, 0x6f, 0x6f, 0x67, 0x6c, 0x65,
		0x7a, 0x6f, 0x6e, 0x65, 0x04, 0x5f, 0x74, 0x63, 0x70, 0x05,
		0x6c, 0x6f, 0x63, 0x61, 0x6c, 0x00, 0x00, 0x0c, 0x00, 0x01,
		0x00, 0x00, 0x00, 0x78, 0x00, 0x27, 0x24, 0x61, 0x31, 0x33,
		0x39, 0x36, 0x63, 0x32, 0x66, 0x2d, 0x38, 0x66, 0x30, 0x32,
		0x2d, 0x39, 0x35, 0x33, 0x65, 0x2d, 0x30, 0x31, 0x61, 0x64,
		0x2d, 0x30, 0x61, 0x64, 0x31, 0x33, 0x31, 0x30, 0x64, 0x65,
		0x63, 0x65, 0x32, 0xc0, 0x0c, 0xc0, 0x2e, 0x00, 0x10, 0x80,
		0x01, 0x00, 0x00, 0x11, 0x94, 0x00, 0x38, 0x23, 0x69, 0x64,
		0x3d, 0x35, 0x31, 0x31, 0x32, 0x32, 0x43, 0x34, 0x38, 0x41,
		0x39, 0x38, 0x33, 0x30, 0x33, 0x30, 0x38, 0x30, 0x46, 0x32,
		0x46, 0x44, 0x32, 0x44, 0x43, 0x30, 0x36, 0x34, 0x36, 0x35,
		0x35, 0x37, 0x46, 0x13, 0x5f, 0x5f, 0x63, 0x6f, 0x6d, 0x6d,
		0x6f, 0x6e, 0x5f, 0x74, 0x69, 0x6d, 0x65, 0x5f, 0x5f, 0x3d,
		0x30, 0x7c, 0x30, 0xc0, 0x2e, 0x00, 0x21, 0x80, 0x01, 0x00,
		0x00, 0x00, 0x78, 0x00, 0x2d, 0x00, 0x00, 0x00, 0x00, 0x27,
		0x11, 0x24, 0x61, 0x31, 0x33, 0x39, 0x36, 0x63, 0x32, 0x66,
		0x2d, 0x38, 0x66, 0x30, 0x32, 0x2d, 0x39, 0x35, 0x33, 0x65,
		0x2d, 0x30, 0x31, 0x61, 0x64, 0x2d, 0x30, 0x61, 0x64, 0x31,
		0x33, 0x31, 0x30, 0x64, 0x65, 0x63, 0x65, 0x32, 0xc0, 0x1d,
		0xc0, 0xab, 0x00, 0x01, 0x80, 0x01, 0x00, 0x00, 0x00, 0x78,
		0x00, 0x04, 0xc0, 0xab, 0x1f, 0x04};
uint8_t test_passthrough[5][100] = {
	/*_googlecast.tcp.local1 */
	{0x0b, 0x5f, 0x67, 0x6f, 0x6f, 0x67, 0x6c, 0x65,
	 0x63, 0x61, 0x73, 0x74, 0x03, 0x74, 0x63, 0x70,
	 0x06, 0x6c, 0x6f, 0x63, 0x61, 0x6c, 0x31, 0x00},
	/*_googlecast.tcp.local2 */
	{0x0b, 0x5f, 0x67, 0x6f, 0x6f, 0x67, 0x6c, 0x65,
	 0x63, 0x61, 0x73, 0x74, 0x03, 0x74, 0x63, 0x70,
	 0x06, 0x6c, 0x6f, 0x63, 0x61, 0x6c, 0x32, 0x00},

	/*_googlecast.tcp.local3 */
	{0x0b, 0x5f, 0x67, 0x6f, 0x6f, 0x67, 0x6c, 0x65,
	 0x63, 0x61, 0x73, 0x74, 0x03, 0x74, 0x63, 0x70,
	 0x06, 0x6c, 0x6f, 0x63, 0x61, 0x6c, 0x33, 0x00},

	/*_googlezone._tcp.local4 */
	{0x0b, 0x5f, 0x67, 0x6f, 0x6f, 0x67, 0x6c, 0x65,
	 0x7a, 0x6f, 0x6e, 0x65, 0x04, 0x5f, 0x74, 0x63,
	 0x70, 0x06, 0x6c, 0x6f, 0x63, 0x61, 0x6c, 0x34, 0x00},
	/*_googlezone._tcp.local5 */
	{0x0b, 0x5f, 0x67, 0x6f, 0x6f, 0x67, 0x6c, 0x65,
	 0x7a, 0x6f, 0x6e, 0x65, 0x04, 0x5f, 0x74, 0x63,
	 0x70, 0x06, 0x6c, 0x6f, 0x63, 0x61, 0x6c, 0x35, 0x00}
};
int priv_driver_test_add_mdns_record(struct net_device *prNetDev,
		 char *pcCommand,  int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct MDNS_INFO_UPLAYER_T *prMdnsUplayerInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret = 0;
	uint8_t ucIndex = 0;
	int j;
	uint8_t *p_name = ptr_name;
	unsigned int len = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prMdnsUplayerInfo =
		kalMemAlloc(sizeof(struct MDNS_INFO_UPLAYER_T), PHY_MEM_TYPE);
	if (!prMdnsUplayerInfo) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	/* add record 2 */
	kalMemZero(prMdnsUplayerInfo, sizeof(struct MDNS_INFO_UPLAYER_T));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);
	if (i4Argc == 2) {

		u4Ret = kalkStrtou8(apcArgv[1], 0, &ucIndex);
		if (u4Ret) {
			DBGLOG(REQ, LOUD,
			"parse apcArgv error u4Ret=%d ucIndex= %d\n",
			u4Ret, ucIndex);
		}
		DBGLOG(REQ, DEBUG, "test add mdns rcord! [%d]\n", ucIndex);
		/*ucIndex == 0, ptr_name is _googlecast.tcp.local[Idx]  */
		/*  3 + '0' : 0x30 + 3 = '0x33'*/
		p_name[23] = (uint8_t)ucIndex + '0';
		p_name[17] = 0x06;
		p_name[24] = 0x00;
	} else if (i4Argc == 1) {
		DBGLOG(INIT, DEBUG, "argc = 1, do nothing!\n");
	} else {
		DBGLOG(INIT, ERROR, "iwpriv wlanX test_add_mdns_record xxx\n");
		kalMemFree(prMdnsUplayerInfo, PHY_MEM_TYPE,
			sizeof(struct MDNS_INFO_UPLAYER_T));
		return -ENOMEM;
	}
	for (j = 0; j < 100; j++) {
		if (ptr_name[j] == 0x00)
			break;
	}
	/* The len is unlikely bigger than 99*/
	len = (j >= 100) ? 100 : (j+1);
	/* add record 1 */
	prMdnsUplayerInfo->ucCmd = MDNS_CMD_ADD_RECORD;
	prMdnsUplayerInfo->mdns_param.query[0].type = 12;
	prMdnsUplayerInfo->mdns_param.query[0].class = 1;
	prMdnsUplayerInfo->mdns_param.query[0].name_length = len;
	kalMemCopy(prMdnsUplayerInfo->mdns_param.query[0].name,
		ptr_name, len);
	prMdnsUplayerInfo->mdns_param.response_len = 133;
	kalMemCopy(prMdnsUplayerInfo->mdns_param.response,
		response, 133);
	kalMdnsProcess(prGlueInfo, prMdnsUplayerInfo);

	kalMemFree(prMdnsUplayerInfo, PHY_MEM_TYPE,
		sizeof(struct MDNS_INFO_UPLAYER_T));

	return 0;
}

int priv_driver_add_mdns_record(struct net_device *prNetDev,
		char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct MDNS_INFO_UPLAYER_T *prMdnsUplayerInfo = NULL;
	int j;
	unsigned int len = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	prMdnsUplayerInfo =
		kalMemAlloc(sizeof(struct MDNS_INFO_UPLAYER_T), PHY_MEM_TYPE);
	if (!prMdnsUplayerInfo) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	/* add record 2 */
	kalMemZero(prMdnsUplayerInfo, sizeof(struct MDNS_INFO_UPLAYER_T));

	prMdnsUplayerInfo->ucCmd = MDNS_CMD_ADD_RECORD;
	prMdnsUplayerInfo->mdns_param.query[0].type = 12;
	prMdnsUplayerInfo->mdns_param.query[0].class = 1;
	for (j = 0; j < 100; j++) {
		if (ptr_name2[j] == 0x00)
			break;
	}
	len = (j >= 100) ? 100 : (j+1);
	prMdnsUplayerInfo->mdns_param.query[0].name_length = len;
	kalMemCopy(prMdnsUplayerInfo->mdns_param.query[0].name,
		ptr_name2, len);
	prMdnsUplayerInfo->mdns_param.response_len = 226;
	kalMemCopy(prMdnsUplayerInfo->mdns_param.response,
		response2, 226);
	kalMdnsProcess(prGlueInfo, prMdnsUplayerInfo);

	kalMemZero(prMdnsUplayerInfo, sizeof(struct MDNS_INFO_UPLAYER_T));

	/* add record 1 */
	prMdnsUplayerInfo->ucCmd = MDNS_CMD_ADD_RECORD;
	prMdnsUplayerInfo->mdns_param.query[0].type = 12;
	prMdnsUplayerInfo->mdns_param.query[0].class = 1;
	for (j = 0; j < 100; j++) {
		if (ptr_name[j] == 0x00)
			break;
	}
	len = (j >= 100) ? 100 : (j+1);
	prMdnsUplayerInfo->mdns_param.query[0].name_length = len;
	kalMemCopy(prMdnsUplayerInfo->mdns_param.query[0].name,
		ptr_name, len);
	prMdnsUplayerInfo->mdns_param.response_len = 133;
	kalMemCopy(prMdnsUplayerInfo->mdns_param.response,
		response, 133);
	kalMdnsProcess(prGlueInfo, prMdnsUplayerInfo);

	kalMemZero(prMdnsUplayerInfo, sizeof(struct MDNS_INFO_UPLAYER_T));

	/* add record 3 */
	prMdnsUplayerInfo->ucCmd = MDNS_CMD_ADD_RECORD;
	prMdnsUplayerInfo->mdns_param.query[0].type = 12;
	prMdnsUplayerInfo->mdns_param.query[0].class = 1;
	for (j = 0; j < 100; j++) {
		if (ptr_name2[j] == 0x00)
			break;
	}
	len = (j >= 100) ? 100 : (j+1);
	prMdnsUplayerInfo->mdns_param.query[0].name_length = len;
	kalMemCopy(prMdnsUplayerInfo->mdns_param.query[0].name,
		ptr_name2, len);
	prMdnsUplayerInfo->mdns_param.response_len = 226;
	kalMemCopy(prMdnsUplayerInfo->mdns_param.response,
		response3, 226);
	kalMdnsProcess(prGlueInfo, prMdnsUplayerInfo);

	kalMemZero(prMdnsUplayerInfo, sizeof(struct MDNS_INFO_UPLAYER_T));

	/* add record 4 */
	prMdnsUplayerInfo->ucCmd = MDNS_CMD_ADD_RECORD;
	prMdnsUplayerInfo->mdns_param.query[0].type = 12;
	prMdnsUplayerInfo->mdns_param.query[0].class = 1;
	for (j = 0; j < 100; j++) {
		if (ptr_name2[j] == 0x00)
			break;
	}
	/* The len is unlikely bigger than 99*/
	len = (j >= 100) ? 100 : (j+1);
	prMdnsUplayerInfo->mdns_param.query[0].name_length = len;
	kalMemCopy(prMdnsUplayerInfo->mdns_param.query[0].name,
		ptr_name, len);
	prMdnsUplayerInfo->mdns_param.response_len = 226;
	kalMemCopy(prMdnsUplayerInfo->mdns_param.response,
		response4, 226);
	kalMdnsProcess(prGlueInfo, prMdnsUplayerInfo);

	kalMemFree(prMdnsUplayerInfo, PHY_MEM_TYPE,
		sizeof(struct MDNS_INFO_UPLAYER_T));

	return 0;
}

int priv_driver_set_passthtough_forward_all(
	 struct net_device *prNetDev,
	 char *pcCommand,  int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct MDNS_INFO_UPLAYER_T *prMdnsUplayerInfo = NULL;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	prMdnsUplayerInfo =
		kalMemAlloc(sizeof(struct MDNS_INFO_UPLAYER_T), PHY_MEM_TYPE);
	if (!prMdnsUplayerInfo) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	/* reset to zero */
	kalMemZero(prMdnsUplayerInfo, sizeof(struct MDNS_INFO_UPLAYER_T));

	prMdnsUplayerInfo->ucCmd = MDNS_CMD_SET_PASSTHTOUGH;
	prMdnsUplayerInfo->passthroughBehavior = MDNS_PASSTHROUGH_FORWARD_ALL;
	kalMdnsProcess(prGlueInfo, prMdnsUplayerInfo);

	kalMemFree(prMdnsUplayerInfo, PHY_MEM_TYPE,
		sizeof(struct MDNS_INFO_UPLAYER_T));

	return 0;
}

int priv_driver_set_passthtough_drop_all(struct net_device *prNetDev,
		 char *pcCommand,  int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct MDNS_INFO_UPLAYER_T *prMdnsUplayerInfo = NULL;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	prMdnsUplayerInfo =
		kalMemAlloc(sizeof(struct MDNS_INFO_UPLAYER_T), PHY_MEM_TYPE);
	if (!prMdnsUplayerInfo) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	/* reset to zero */
	kalMemZero(prMdnsUplayerInfo, sizeof(struct MDNS_INFO_UPLAYER_T));

	prMdnsUplayerInfo->ucCmd = MDNS_CMD_SET_PASSTHTOUGH;
	prMdnsUplayerInfo->passthroughBehavior = MDNS_PASSTHROUGH_DROP_ALL;
	kalMdnsProcess(prGlueInfo, prMdnsUplayerInfo);

	kalMemFree(prMdnsUplayerInfo, PHY_MEM_TYPE,
		sizeof(struct MDNS_INFO_UPLAYER_T));

	return 0;
}

int priv_driver_set_passthtough_list(struct net_device *prNetDev,
		 char *pcCommand,  int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct MDNS_INFO_UPLAYER_T *prMdnsUplayerInfo = NULL;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	prMdnsUplayerInfo =
		kalMemAlloc(sizeof(struct MDNS_INFO_UPLAYER_T), PHY_MEM_TYPE);
	if (!prMdnsUplayerInfo) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	/* reset to zero */
	kalMemZero(prMdnsUplayerInfo, sizeof(struct MDNS_INFO_UPLAYER_T));

	prMdnsUplayerInfo->ucCmd = MDNS_CMD_SET_PASSTHTOUGH;
	prMdnsUplayerInfo->passthroughBehavior = MDNS_PASSTHROUGH_LIST;
	kalMdnsProcess(prGlueInfo, prMdnsUplayerInfo);

	kalMemFree(prMdnsUplayerInfo, PHY_MEM_TYPE,
		sizeof(struct MDNS_INFO_UPLAYER_T));

	return 0;
}

int priv_driver_add_passthtough(struct net_device *prNetDev,
		 char *pcCommand,  int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct MDNS_INFO_UPLAYER_T *prMdnsUplayerInfo = NULL;
	int i;
	int j;
	unsigned int len = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	prMdnsUplayerInfo =
		kalMemAlloc(sizeof(struct MDNS_INFO_UPLAYER_T), PHY_MEM_TYPE);
	if (!prMdnsUplayerInfo) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	kalMemZero(prMdnsUplayerInfo, sizeof(struct MDNS_INFO_UPLAYER_T));

	prMdnsUplayerInfo->ucCmd = MDNS_CMD_ADD_PASSTHTOUGH;

	for (i = 0; i < 5; i++) {
		for (j = 0; j < 100; j++) {
			DBGLOG(REQ, DEBUG, "[0x%x]", test_passthrough[i][j]);
			if (test_passthrough[i][j] == 0x00) {
				DBGLOG(REQ, DEBUG, "\n");
				break;
			}
		}
		len = (j >= 100) ? 100 : (j+1);
		DBGLOG(REQ, DEBUG, "add passthrough[%d]!\n", len);
		kalMemCopy(prMdnsUplayerInfo->name, test_passthrough[i],
			len);
		kalMdnsProcess(prGlueInfo, prMdnsUplayerInfo);
	}

	kalMemFree(prMdnsUplayerInfo, PHY_MEM_TYPE,
		sizeof(struct MDNS_INFO_UPLAYER_T));
	return 0;
}

int priv_driver_del_passthtough(struct net_device *prNetDev,
		 char *pcCommand,  int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct MDNS_INFO_UPLAYER_T *prMdnsUplayerInfo = NULL;
	int i;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	prMdnsUplayerInfo =
		kalMemAlloc(sizeof(struct MDNS_INFO_UPLAYER_T), PHY_MEM_TYPE);
	if (!prMdnsUplayerInfo) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	kalMemZero(prMdnsUplayerInfo, sizeof(struct MDNS_INFO_UPLAYER_T));

	prMdnsUplayerInfo->ucCmd = MDNS_CMD_DEL_PASSTHTOUGH;

	for (i = 0; i < 5; i++) {
		kalMemCopy(prMdnsUplayerInfo->name, test_passthrough[i],
			sizeof(test_passthrough[i]));
		kalMdnsProcess(prGlueInfo, prMdnsUplayerInfo);
	}

	kalMemFree(prMdnsUplayerInfo, PHY_MEM_TYPE,
		sizeof(struct MDNS_INFO_UPLAYER_T));

	return 0;
}

int priv_driver_get_hitcounter(struct net_device *prNetDev,
		 char *pcCommand,  int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct MDNS_INFO_UPLAYER_T *prMdnsUplayerInfo = NULL;
	int hit = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	prMdnsUplayerInfo =
		kalMemAlloc(sizeof(struct MDNS_INFO_UPLAYER_T), PHY_MEM_TYPE);
	if (!prMdnsUplayerInfo) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	/* reset to zero */
	kalMemZero(prMdnsUplayerInfo, sizeof(struct MDNS_INFO_UPLAYER_T));

	prMdnsUplayerInfo->ucCmd = MDNS_CMD_GET_HITCOUNTER;
	prMdnsUplayerInfo->recordKey = 255;
	hit = kalMdnsProcess(prGlueInfo, prMdnsUplayerInfo);

	DBGLOG(REQ, WARN, "hit= %d\n", hit);

	kalMemFree(prMdnsUplayerInfo, PHY_MEM_TYPE,
		sizeof(struct MDNS_INFO_UPLAYER_T));

	return hit;
}

int priv_driver_get_misscounter(struct net_device *prNetDev,
		 char *pcCommand,  int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct MDNS_INFO_UPLAYER_T *prMdnsUplayerInfo = NULL;
	int miss = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	prMdnsUplayerInfo =
		kalMemAlloc(sizeof(struct MDNS_INFO_UPLAYER_T), PHY_MEM_TYPE);
	if (!prMdnsUplayerInfo) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	/* reset to zero */
	kalMemZero(prMdnsUplayerInfo, sizeof(struct MDNS_INFO_UPLAYER_T));

	prMdnsUplayerInfo->ucCmd = MDNS_CMD_GET_MISSCOUNTER;
	miss = kalMdnsProcess(prGlueInfo, prMdnsUplayerInfo);

	DBGLOG(REQ, WARN, "miss= %d\n", miss);

	kalMemFree(prMdnsUplayerInfo, PHY_MEM_TYPE,
		sizeof(struct MDNS_INFO_UPLAYER_T));

	return miss;
}

int priv_driver_resetall_passthrough(struct net_device *prNetDev,
		 char *pcCommand,  int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct MDNS_INFO_UPLAYER_T *prMdnsUplayerInfo = NULL;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	prMdnsUplayerInfo =
		kalMemAlloc(sizeof(struct MDNS_INFO_UPLAYER_T), PHY_MEM_TYPE);
	if (!prMdnsUplayerInfo) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	/* reset to zero */
	kalMemZero(prMdnsUplayerInfo, sizeof(struct MDNS_INFO_UPLAYER_T));

	prMdnsUplayerInfo->ucCmd = MDNS_CMD_RESETALL;
	kalMdnsProcess(prGlueInfo, prMdnsUplayerInfo);

	kalMemFree(prMdnsUplayerInfo, PHY_MEM_TYPE,
		sizeof(struct MDNS_INFO_UPLAYER_T));

	return 0;
}

int priv_driver_show_mdns_passthrough(struct net_device *prNetDev,
		 char *pcCommand,  int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	kalShowMdnsPassthrough(prGlueInfo);

	return 0;
}
#endif

int priv_driver_show_mdns_record(struct net_device *prNetDev,
		char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	kalShowMdnsRecord(prGlueInfo);

	return 0;
}

int priv_driver_enable_mdns_offload(struct net_device *prNetDev,
			char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct MDNS_INFO_UPLAYER_T *prMdnsUplayerInfo;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	prMdnsUplayerInfo =
		kalMemAlloc(sizeof(struct MDNS_INFO_UPLAYER_T), PHY_MEM_TYPE);
	if (!prMdnsUplayerInfo) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	kalMemZero(prMdnsUplayerInfo, sizeof(struct MDNS_INFO_UPLAYER_T));

	prMdnsUplayerInfo->ucCmd = MDNS_CMD_ENABLE;

	kalMdnsProcess(prGlueInfo, prMdnsUplayerInfo);

	kalMemFree(prMdnsUplayerInfo, PHY_MEM_TYPE,
		sizeof(struct MDNS_INFO_UPLAYER_T));

	return 0;
}

int priv_driver_disable_mdns_offload(struct net_device *prNetDev,
			char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct MDNS_INFO_UPLAYER_T *prMdnsUplayerInfo;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	prMdnsUplayerInfo =
		kalMemAlloc(sizeof(struct MDNS_INFO_UPLAYER_T), PHY_MEM_TYPE);
	if (!prMdnsUplayerInfo) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	kalMemZero(prMdnsUplayerInfo, sizeof(struct MDNS_INFO_UPLAYER_T));

	prMdnsUplayerInfo->ucCmd = MDNS_CMD_DISABLE;

	kalMdnsProcess(prGlueInfo, prMdnsUplayerInfo);

	kalMemFree(prMdnsUplayerInfo, PHY_MEM_TYPE,
		sizeof(struct MDNS_INFO_UPLAYER_T));

	return 0;

}

int priv_driver_set_mdns_wake_flag(struct net_device *prNetDev,
		char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret = 0;
	uint8_t ucWakeFlag = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	u4Ret = kalkStrtou8(apcArgv[1], 0, &ucWakeFlag);

	if (u4Ret)
		DBGLOG(REQ, LOUD, "parse ucWakeFlag error u4Ret=%u\n", u4Ret);

	prGlueInfo->prAdapter->mdns_wake_flag = ucWakeFlag;

	DBGLOG(REQ, STATE, "set mdns wake flag %u\n", ucWakeFlag);

	return 0;
}

int priv_driver_enable_mdns_ipv6_wakeup(struct net_device *prNetDev,
		 char *pcCommand,  int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct MDNS_INFO_UPLAYER_T *prMdnsUplayerInfo;
	uint32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret = 0;
	uint8_t ucWakeFlag = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	prMdnsUplayerInfo =
		kalMemAlloc(sizeof(struct MDNS_INFO_UPLAYER_T), PHY_MEM_TYPE);
	if (!prMdnsUplayerInfo) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	kalMemZero(prMdnsUplayerInfo, sizeof(struct MDNS_INFO_UPLAYER_T));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	u4Ret = kalkStrtou8(apcArgv[1], 0, &ucWakeFlag);

	if (u4Ret)
		DBGLOG(REQ, LOUD, "ipv6 ucWakeFlag error u4Ret=%u\n", u4Ret);

	prMdnsUplayerInfo->ucCmd = MDNS_CMD_SET_IPV6_WAKEUP_FLAG;
	prMdnsUplayerInfo->ucIPV6WakeupFlag = ucWakeFlag;

	kalMdnsProcess(prGlueInfo, prMdnsUplayerInfo);

	kalMemFree(prMdnsUplayerInfo, PHY_MEM_TYPE,
		sizeof(struct MDNS_INFO_UPLAYER_T));

	return 0;

}

#endif /* #if CFG_SUPPORT_MDNS_OFFLOAD */
#endif /* #if CFG_WOW_SUPPORT */

int priv_driver_set_adv_pws(struct net_device *prNetDev,
				   char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret = 0;
	uint8_t ucAdvPws = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= 2) {

		u4Ret = kalkStrtou8(apcArgv[1], 0, &ucAdvPws);

		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse bEnable error u4Ret=%d\n",
			       u4Ret);

		prGlueInfo->prAdapter->rWifiVar.ucAdvPws = ucAdvPws;

		DBGLOG(INIT, DEBUG, "AdvPws:%d\n",
		       prGlueInfo->prAdapter->rWifiVar.ucAdvPws);

		return 0;
	} else
		return -1;
}

int priv_driver_set_mdtim(struct net_device *prNetDev,
				 char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret = 0;
	uint8_t ucMultiDtim = 0, ucVer = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	/* iwpriv wlan0 driver "set_mdtim 1 3 */
	if (i4Argc >= 3) {

		u4Ret = kalkStrtou8(apcArgv[1], 0, &ucVer);
		if (u4Ret) {
			DBGLOG(REQ, ERROR, "parse apcArgv1 error u4Ret=%d\n",
			       u4Ret);
			return -1;
		}

		u4Ret = kalkStrtou8(apcArgv[2], 0, &ucMultiDtim);
		if (u4Ret) {
			DBGLOG(REQ, ERROR, "parse apcArgv2 error u4Ret=%d\n",
			       u4Ret);
			return -1;
		}

		if (ucVer == 0) {
			prGlueInfo->prAdapter->rWifiVar.ucWowOnMdtim =
								ucMultiDtim;
			DBGLOG(REQ, DEBUG, "WOW On MDTIM:%d\n",
			       prGlueInfo->prAdapter->rWifiVar.ucWowOnMdtim);
		} else {
			prGlueInfo->prAdapter->rWifiVar.ucWowOffMdtim =
								ucMultiDtim;
			DBGLOG(REQ, DEBUG, "WOW Off MDTIM:%d\n",
			       prGlueInfo->prAdapter->rWifiVar.ucWowOffMdtim);
		}
	}

	return 0;

}

int priv_driver_set_disablepartial(struct net_device *prNetDev,
				 char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	u_int8_t fgDisable = 0;
	int32_t i4Ret = 0;

	if (!prNetDev) {
		DBGLOG(REQ, ERROR, "prNetDev is NULL\n");
		return -1;
	}

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= 2) {
		i4Ret = kalkStrtou8(apcArgv[1], 0, &fgDisable);
		if (i4Ret) {
			DBGLOG(REQ, LOUD, "parse fgDisable error i4Ret=%d\n",
			       i4Ret);
			return -1;
		}
		if (fgDisable == 0 || fgDisable == 1)
			prAdapter->rWifiVar.fgDisablePartialScan = fgDisable;
		else {
			DBGLOG(REQ, ERROR,
				"Invalid Value for DisablePartialScan[%u]\n",
				fgDisable);
			return -1;
		}
		DBGLOG(REQ, DEBUG, "Set DisablePartialScan mode [%u]\n",
			prAdapter->rWifiVar.fgDisablePartialScan);
	}

	return 0;
}
#if (CFG_SUPPORT_PERIODIC_PS == 1)
int priv_driver_get_power_mode(struct net_device *prNetDev,
		char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint8_t  ucBssIndex = 0;
	int32_t  i4BytesWritten = 0;
	uint16_t ucEnforcePowerMode;
	uint16_t ePowerModeFromUser;

	struct   BSS_INFO *prBssInfo;
	struct   WIFI_VAR *prWifiVar;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo)
		return -EFAULT;

	prWifiVar = &prGlueInfo->prAdapter->rWifiVar;

	ucBssIndex = wlanGetBssIdx(prNetDev);
	if (!IS_BSS_INDEX_VALID(ucBssIndex))
		return -EINVAL;

	prBssInfo = GET_BSS_INFO_BY_INDEX(prGlueInfo->prAdapter,
			ucBssIndex);
	if (!prBssInfo)
		return -EINVAL;

	if (prBssInfo->eBand == BAND_2G4) {
		ucEnforcePowerMode = prWifiVar->ucEnforce2G;
		ePowerModeFromUser = prBssInfo->ePowerModeFromUser2G;
	} else if (prBssInfo->eBand == BAND_5G) {
		ucEnforcePowerMode = prWifiVar->ucEnforce5G;
		ePowerModeFromUser = prBssInfo->ePowerModeFromUser5G;
#if (CFG_SUPPORT_WIFI_6G == 1)
	} else if (prBssInfo->eBand == BAND_6G) {
		ucEnforcePowerMode = prWifiVar->ucEnforce6G;
		ePowerModeFromUser = prBssInfo->ePowerModeFromUser6G;
#endif
	} else {
		DBGLOG(REQ, ERROR, "prBssInfo->eBand wrong band\n");
		return -EFAULT;
	}

	if (ucEnforcePowerMode < Param_PowerModeMax) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"\n enforce power mode %d\n", ucEnforcePowerMode);
	} else {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"\n enforce power mode: disabled\n");
	}
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       " system power mode: %d\n", ePowerModeFromUser);

	return i4BytesWritten;
}

int priv_driver_enforce_power_mode(struct net_device *prNetDev,
		char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rWlanStatus;
	int32_t  i4Argc = 0;
	int8_t   *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t  ucBssIndex = 0;
	int32_t  i4Ret = 0;
	uint32_t u4BufLen = 0;
	int32_t  i4BytesWritten = 0;
	uint16_t ucEnforcePowerMode;

	struct   BSS_INFO *prBssInfo;
	struct   WIFI_VAR *prWifiVar;
	struct   PARAM_POWER_MODE_ rPowerMode;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo)
		return -EFAULT;

	prWifiVar = &prGlueInfo->prAdapter->rWifiVar;

	ucBssIndex = wlanGetBssIdx(prNetDev);
	if (!IS_BSS_INDEX_VALID(ucBssIndex))
		return -EINVAL;

	prBssInfo = GET_BSS_INFO_BY_INDEX(prGlueInfo->prAdapter,
			ucBssIndex);
	if (!prBssInfo)
		return -EINVAL;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc < 2 || i4Argc > 3) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
#if (CFG_SUPPORT_PERIODIC_PS == 1)
		"\n format:enforce_power_mode [0|1|2|3|4|5] [band]\n"
#else /* CFG_SUPPORT_PERIODIC_PS */
		"\n format:enforce_power_mode [0|1|2|3] [band]\n"
#endif /* CFG_SUPPORT_PERIODIC_PS */
		);
		return i4BytesWritten;
	}

	i4Ret = kalkStrtou16(apcArgv[1], 0, &ucEnforcePowerMode);
	if (i4Ret) {
		DBGLOG(REQ, ERROR,
			"parse enforce_power_mode error i4Ret=%d\n", i4Ret);
		return -EFAULT;
	}

	if (i4Argc == 3) {
		uint16_t band;

		i4Ret = kalkStrtou16(apcArgv[2], 0, &band);
		if (i4Ret) {
			DBGLOG(REQ, ERROR,
				"parse band error i4Ret=%d\n", i4Ret);
			return -EFAULT;
		}

		if (band == BAND_2G4) {
			prWifiVar->ucEnforce2G = ucEnforcePowerMode;
		} else if (band == BAND_5G) {
			prWifiVar->ucEnforce5G = ucEnforcePowerMode;
#if (CFG_SUPPORT_WIFI_6G == 1)
		} else if (band == BAND_6G) {
			prWifiVar->ucEnforce6G = ucEnforcePowerMode;
#endif
		} else {
			DBGLOG(REQ, ERROR, "wrong band\n");
			return -EFAULT;
		}

		if (prBssInfo->eBand != band) {
			DBGLOG(REQ, ERROR,
			"mismatched band, saved but without apply\n");
			return 0;
		}
	} else { //for both 2.4G and 5G band
		prWifiVar->ucEnforce2G = ucEnforcePowerMode;
		prWifiVar->ucEnforce5G = ucEnforcePowerMode;
#if (CFG_SUPPORT_WIFI_6G == 1)
		prWifiVar->ucEnforce6G = ucEnforcePowerMode;
#endif
	}

	rPowerMode.ucBssIdx = ucBssIndex;
	rPowerMode.ePowerMode = (enum PARAM_POWER_MODE) ucEnforcePowerMode;

	/* Restore Android's power mode setting
	 *  if we do not enforce power mode.
	 */
	if (rPowerMode.ePowerMode >= Param_PowerModeMax) {
		if (prBssInfo->eBand == BAND_2G4)
			rPowerMode.ePowerMode = prBssInfo->ePowerModeFromUser2G;
		else if (prBssInfo->eBand == BAND_5G)
			rPowerMode.ePowerMode = prBssInfo->ePowerModeFromUser5G;
#if (CFG_SUPPORT_WIFI_6G == 1)
		else if (prBssInfo->eBand == BAND_6G)
			rPowerMode.ePowerMode = prBssInfo->ePowerModeFromUser6G;
#endif
		else {
			DBGLOG(REQ, ERROR, "prBssInfo->eBand wrong band\n");
			return -EFAULT;
		}
	}

	rWlanStatus = kalIoctl(prGlueInfo,
			wlanoidSet802dot11PowerSaveProfile,
			&rPowerMode,
			sizeof(struct PARAM_POWER_MODE_),
			 &u4BufLen);

	if (rWlanStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%d)\n", rWlanStatus);
		return -1;
	}
	return i4BytesWritten;
}
#endif

int priv_driver_set_suspend_mode(struct net_device *prNetDev,
				 char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	u_int8_t fgEnable;
	uint32_t u4Enable = 0;
	int32_t u4Ret = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= 2) {
		/* fgEnable = (kalStrtoul(apcArgv[1], NULL, 0) == 1) ? TRUE :
		 *            FALSE;
		 */
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Enable);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse u4Enable error u4Ret=%d\n",
			       u4Ret);
		if (u4Enable == 1)
			fgEnable = TRUE;
		else
			fgEnable = FALSE;

		if (prGlueInfo->fgIsInSuspendMode == fgEnable) {
			DBGLOG(REQ, INFO, "Already in suspend mode [%u], SKIP!",
			       fgEnable);
			return 0;
		}

		DBGLOG(REQ, TRACE, "Set suspend mode [%u]\n", fgEnable);

		prGlueInfo->fgIsInSuspendMode = fgEnable;

		wlanSetSuspendMode(prGlueInfo, fgEnable);
#if CFG_ENABLE_WIFI_DIRECT
		p2pSetSuspendMode(prGlueInfo, fgEnable);
#endif
	}

	return 0;
}

int priv_driver_set_bf(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint8_t ucBfEnable;
	/*UINT_8 ucBssIndex;*/
	/*P_BSS_INFO_T prBssInfo;*/


	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
	if (u4Ret)
		DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
		       u4Ret);

	ucBfEnable = (uint8_t) u4Parse;
	prGlueInfo->prAdapter->rWifiVar.ucStaHtBfee = ucBfEnable;
	prGlueInfo->prAdapter->rWifiVar.ucStaVhtBfee = ucBfEnable;
#if (CFG_SUPPORT_802_11AX == 1)
	prGlueInfo->prAdapter->rWifiVar.ucStaHeBfee = ucBfEnable;
#endif /* CFG_SUPPORT_802_11AX == 1 */
#if (CFG_SUPPORT_802_11BE == 1)
	prGlueInfo->prAdapter->rWifiVar.ucStaEhtBfee = ucBfEnable;
#endif /* CFG_SUPPORT_802_11BE == 1 */
	prGlueInfo->prAdapter->rWifiVar.ucStaVhtMuBfee = ucBfEnable;
	DBGLOG(REQ, ERROR, "ucBfEnable = %d\n", ucBfEnable);

	return i4BytesWritten;
}

int priv_driver_set_nss(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint8_t ucNSS;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		ucNSS = (uint8_t) u4Parse;
		prGlueInfo->prAdapter->rWifiVar.ucNSS = ucNSS;
		DBGLOG(REQ, LOUD, "ucNSS = %d\n", ucNSS);
	} else {
		DBGLOG(INIT, ERROR, "iwpriv wlanXX driver SET_NSS <nss>\n");
	}

	return i4BytesWritten;
}

int priv_driver_set_p2p_ap_bw(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret;
	uint8_t ucParse = 0;
	uint32_t ucBw = 0;
	uint8_t ucBssIndex = 0;
	struct MSG_SET_P2P_SAP_BW *prP2pSetBwMsg =
		(struct MSG_SET_P2P_SAP_BW *) NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo)
		return -1;
	prAdapter = prGlueInfo->prAdapter;
	if (!prAdapter)
		return -1;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	ucBssIndex = wlanGetBssIdx(prNetDev);
	if (ucBssIndex >= MAX_BSSID_NUM)
		return -EFAULT;

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIndex);
	if (!prBssInfo)
		return -EFAULT;

	if (i4Argc >= 1) {
		u4Ret = kalkStrtou8(apcArgv[i4Argc - 1], 0, &ucParse);
		if (u4Ret) {
			DBGLOG(REQ, WARN, "parse apcArgv error u4Ret=%d\n",
				u4Ret);
			goto error;
		}
		ucBw = ucParse;
		prP2pSetBwMsg = (struct MSG_SET_P2P_SAP_BW *)
			cnmMemAlloc(prGlueInfo->prAdapter,
				RAM_TYPE_MSG,
				sizeof(struct MSG_SET_P2P_SAP_BW));
		if (prP2pSetBwMsg == NULL)
			return	i4BytesWritten;

		prP2pSetBwMsg->rMsgHdr.eMsgId = MID_MNY_P2P_SAP_CHANGE_BW;
		prP2pSetBwMsg->ucChannelWidth = ucBw;
		prP2pSetBwMsg->ucBssIndex = ucBssIndex;

		mboxSendMsg(prGlueInfo->prAdapter,
			MBOX_ID_0,
			(struct MSG_HDR *) prP2pSetBwMsg,
			MSG_SEND_METHOD_BUF);

	} else {
		DBGLOG(REQ, WARN, "Invalid bw=%d\n",
			ucBw);
	}

	return i4BytesWritten;

error:
	return -1;
}

int priv_driver_set_sta_bw(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret = 0;
	uint8_t ucBssIndex = 0;
	uint8_t ucBw = 0;
	struct MSG_SET_STA_BW *prSetBwMsg =
		(struct MSG_SET_STA_BW *) NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo)
		return -1;
	prAdapter = prGlueInfo->prAdapter;
	if (!prAdapter)
		return -1;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	ucBssIndex = wlanGetBssIdx(prNetDev);
	if (ucBssIndex >= MAX_BSSID_NUM)
		return -EFAULT;

	/* AIS only command */
	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIndex))
		return ENUM_SET_BW_NOT_STA_ROLE;

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIndex);
	if (!prBssInfo)
		return -EFAULT;

	/* chekc AIS connected */
	if (prBssInfo->eConnectionState != MEDIA_STATE_CONNECTED) {
		DBGLOG(REQ, WARN,
			"Bss=%u, don't set STA BW for disconnected state\n",
			ucBssIndex);
		return ENUM_STA_NOT_CONNECTED;
	}

	/* check not Wifi7 MLO connection */
	if (prBssInfo->u4PhyTypeSet & PHY_TYPE_BIT_EHT) {
		DBGLOG(REQ, WARN,
			"Bss=%u, don't set STA BW for wifi7 connection\n",
			ucBssIndex);
		return ENUM_STA_MLO_CONNECTED;
	}

	if (i4Argc >= 1) {
		/* Get STA BW */
		u4Ret = kalkStrtou8(apcArgv[i4Argc - 1], 0, &ucBw);
		if (u4Ret) {
			DBGLOG(REQ, WARN,
				"parse apcArgv error u4Ret=%d\n", u4Ret);
			return -1;
		}

		/*
		 *  bw(0): bw20, bw(1): bw40, bw(2): bw80, bw(3): bw160,
		 *  bw(4): bw80+80, bw(5): bw320-1, bw(6): bw320-2
		 */
		if (ucBw <= 6) {
			struct BSS_DESC *prTargetBssDesc = NULL;

			prTargetBssDesc =
				aisGetTargetBssDesc(prAdapter, ucBssIndex);
			/* check change BW does not exceed AP's BW */
			if (prTargetBssDesc &&
				(ucBw > rlmGetBssOpBwByChannelWidth(
					prTargetBssDesc->eSco,
					prTargetBssDesc->eChannelWidth))) {
				DBGLOG(REQ, WARN,
					"Bss=%u, set STA BW = %u > AP BW %u\n",
					ucBssIndex, ucBw,
					prTargetBssDesc->eChannelWidth);
				return ENUM_SET_BW_OVER_AP;
			}

			prSetBwMsg = (struct MSG_SET_STA_BW *)
				cnmMemAlloc(prGlueInfo->prAdapter,
					RAM_TYPE_MSG,
					sizeof(struct MSG_SET_STA_BW));
			if (prSetBwMsg == NULL)
				return i4BytesWritten;

			prSetBwMsg->rMsgHdr.eMsgId = MID_MNY_STA_CHANGE_BW;
			prSetBwMsg->ucChannelWidth = ucBw;
			prSetBwMsg->ucBssIndex = ucBssIndex;

			mboxSendMsg(prGlueInfo->prAdapter,
				MBOX_ID_0,
				(struct MSG_HDR *) prSetBwMsg,
				MSG_SEND_METHOD_BUF);

			prBssInfo->eLastOpModeStatus =
				CNM_SET_BW_STATUS_IDLE;

			DBGLOG(REQ, INFO,
				"Bss=%u, set STA BW = %u (range: 0~6)\n",
				ucBssIndex, ucBw);
		} else {
			DBGLOG(REQ, WARN,
				"Bss=%u, Invalid bw=%u (only allow 0~6)\n",
				ucBssIndex, ucBw);
			return ENUM_SET_BW_OUT_OF_RANGE;
		}
	} else {
		DBGLOG(INIT, ERROR,
			"invalid input for iwpriv wlanXX SET_STA_BW <bw>\n");
	}

	return i4BytesWritten;
}

static const char * const
	apucCnmSetBwStatus[CNM_SET_BW_STATUS_NUM+1] = {
	"IDLE",
	"INVALID PARAM",
	"PARAM NO CHANGE",
	"OP ACTION SEND DONE",
	"OP ACTION SEND FAIL",
	"SUCCESS",
	"RUNNING",
	"DEFER",
	"N/A",
};

int priv_driver_get_sta_bw(struct net_device *prNetDev,
			   char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	struct ADAPTER *prAdapter;
	struct BSS_INFO *prBssInfo;
	int32_t i4BytesWritten = 0;
	uint8_t ucBssIndex = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	if (prGlueInfo->u4ReadyFlag == 0 || kalIsResetting(prGlueInfo)) {
		DBGLOG(REQ, WARN, "driver is not ready\n");
		return -1;
	}

	prAdapter = prGlueInfo->prAdapter;
	if (!prAdapter) {
		DBGLOG(REQ, ERROR, "prAdapter error\n");
		return -1;
	}

	ucBssIndex = wlanGetBssIdx(prNetDev);
	if (ucBssIndex >= MAX_BSSID_NUM)
		return -EFAULT;

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten, "\n[STA BW Info]\n");
	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIndex);

	if (!prBssInfo) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"\nBssinfo null\n");
		goto end;
	}

	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIndex)) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"\nBss not STA\n");
		goto end;
	}

	if (prBssInfo->eConnectionState != MEDIA_STATE_CONNECTED) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"\nSTA Bss not connected\n");
		goto end;
	}

	DBGLOG(REQ, INFO,
		"Bss=%u, ch=%u, STA BW=%s, op mode status=%s\n",
		ucBssIndex,
		prBssInfo->ucPrimaryChannel,
		apucOpBw[rlmGetBssOpBwByChannelWidth(prBssInfo->eBssSCO,
				prBssInfo->ucVhtChannelWidth)],
		apucCnmSetBwStatus[cnmGetBssOpModeStatus(prAdapter,
				ucBssIndex)]);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"Bss=%u, ch=%u, STA BW=%s, op mode status=%s\n",
		ucBssIndex,
		prBssInfo->ucPrimaryChannel,
		apucOpBw[rlmGetBssOpBwByChannelWidth(prBssInfo->eBssSCO,
				prBssInfo->ucVhtChannelWidth)],
		apucCnmSetBwStatus[cnmGetBssOpModeStatus(prAdapter,
				ucBssIndex)]);

end:
	return i4BytesWritten;
}

int priv_driver_set_amsdu_tx(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint8_t ucAmsduTx;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		ucAmsduTx = (uint8_t) u4Parse;
		prGlueInfo->prAdapter->rWifiVar.ucAmsduInAmpduTx = ucAmsduTx;
		prGlueInfo->prAdapter->rWifiVar.ucHtAmsduInAmpduTx = ucAmsduTx;
		prGlueInfo->prAdapter->rWifiVar.ucVhtAmsduInAmpduTx = ucAmsduTx;
#if (CFG_SUPPORT_802_11AX == 1)
		prGlueInfo->prAdapter->rWifiVar.ucHeAmsduInAmpduTx = ucAmsduTx;
#endif
#if (CFG_SUPPORT_802_11BE == 1)
		prGlueInfo->prAdapter->rWifiVar.ucEhtAmsduInAmpduTx = ucAmsduTx;
#endif
		DBGLOG(REQ, LOUD, "ucAmsduTx = %d\n", ucAmsduTx);
	} else {
		DBGLOG(INIT, ERROR, "iwpriv wlanXX driver SET_NSS <nss>\n");
	}

	return i4BytesWritten;
}


int priv_driver_set_amsdu_rx(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint8_t ucAmsduRx;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		ucAmsduRx = (uint8_t) u4Parse;
		prGlueInfo->prAdapter->rWifiVar.ucAmsduInAmpduRx = ucAmsduRx;
		prGlueInfo->prAdapter->rWifiVar.ucHtAmsduInAmpduRx = ucAmsduRx;
		prGlueInfo->prAdapter->rWifiVar.ucVhtAmsduInAmpduRx = ucAmsduRx;
#if (CFG_SUPPORT_802_11AX == 1)
		prGlueInfo->prAdapter->rWifiVar.ucHeAmsduInAmpduRx = ucAmsduRx;
#endif
#if (CFG_SUPPORT_802_11BE == 1)
		prGlueInfo->prAdapter->rWifiVar.ucEhtAmsduInAmpduRx = ucAmsduRx;
#endif
		DBGLOG(REQ, LOUD, "ucAmsduRx = %d\n", ucAmsduRx);
	} else {
		DBGLOG(INIT, ERROR, "iwpriv wlanXX driver SET_NSS <nss>\n");
	}

	return i4BytesWritten;
}

int priv_driver_set_ampdu_tx(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint8_t ucAmpduEnable;
	/*UINT_8 ucBssIndex;*/
	/*P_BSS_INFO_T prBssInfo;*/


	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));



	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {

		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		ucAmpduEnable = (uint8_t) u4Parse;
		prGlueInfo->prAdapter->rWifiVar.ucAmpduTx = ucAmpduEnable;
		DBGLOG(REQ, ERROR, "ucAmpduTx = %d\n", ucAmpduEnable);
	} else {
		DBGLOG(INIT, ERROR, "iwpriv wlan0 driver SET_AMPDU_TX <en>\n");
		DBGLOG(INIT, ERROR, "<en> 1: enable. 0: disable.\n");
	}

	return i4BytesWritten;
}

int priv_driver_set_ampdu_rx(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint8_t ucAmpduEnable;
	/*UINT_8 ucBssIndex;*/
	/*P_BSS_INFO_T prBssInfo;*/


	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		ucAmpduEnable = (uint8_t) u4Parse;
		prGlueInfo->prAdapter->rWifiVar.ucAmpduRx = ucAmpduEnable;
		DBGLOG(REQ, ERROR, "ucAmpduRx = %d\n",
			prGlueInfo->prAdapter->rWifiVar.ucAmpduRx);
	} else {
		DBGLOG(INIT, ERROR, "iwpriv wlan0 driver SET_AMPDU_RX <en>\n");
		DBGLOG(INIT, ERROR, "<en> 1: enable. 0: disable.\n");
	}

	return i4BytesWritten;
}

int priv_driver_set_tx_ampdu_num(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = -1;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint8_t ucBssIndex;
	struct PARAM_SET_TX_AGG_LIMIT_INFO rParam;
	uint32_t u4BufLen = 0;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4AmpduCap;

	if (!prNetDev || GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	ucBssIndex = wlanGetBssIdx(prNetDev);

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);


	if (i4Argc != 3) {
		DBGLOG(INIT, ERROR,
			"iwpriv wlan0 driver SET_TX_AMPDU_NUM <set> <num>\n");
		DBGLOG(INIT, ERROR,
			"<set> 1: set ampdu num. 0: reset to default value.\n");
		DBGLOG(INIT, ERROR, "<num> AMPDU num.\n");
		return -1;
	}

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
	if (u4Ret) {
		DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
				u4Ret);
		return -1;
	}

	rParam.ucSet = (uint8_t) u4Parse;
	u4Ret = kalkStrtou32(apcArgv[2], 0, &u4Parse);
	if (u4Ret) {
		DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
				u4Ret);
		return -1;
	}

	rParam.u2TxAmpduNum = (uint16_t) u4Parse;
#if CFG_SUPPORT_CONNAC3X
	u4AmpduCap = WLAN_EHT_MAX_BA_SIZE;
#elif CFG_SUPPORT_CONNAC2X
	u4AmpduCap = WLAN_HE_MAX_BA_SIZE;
#else
	u4AmpduCap = WLAN_LEGACY_MAX_BA_SIZE;
#endif
	if (rParam.u2TxAmpduNum > u4AmpduCap)
		return -EINVAL;
	else if (rParam.u2TxAmpduNum == u4AmpduCap)
		rParam.u2TxAmpduNum = 0;

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSetTxAggLimit,
		&rParam, sizeof(rParam), &u4BufLen, ucBssIndex);
	if (rStatus == WLAN_STATUS_SUCCESS)
		i4BytesWritten = 0;

	return i4BytesWritten;
}

int priv_driver_set_tx_amsdu_num(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = -1;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint8_t ucBssIndex;
	struct PARAM_SET_TX_AMSDU_NUM_LIMIT_INFO rParam;
	uint32_t u4BufLen = 0;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;

	if (!prNetDev || GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	ucBssIndex = wlanGetBssIdx(prNetDev);

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);


	if (i4Argc != 3) {
		DBGLOG(INIT, ERROR,
			"iwpriv wlan0 driver SET_TX_AMSDU_NUM <set> <num>\n");
		DBGLOG(INIT, ERROR,
			"<set> 1: set amsdu num. 0: reset to default value.\n");
		DBGLOG(INIT, ERROR, "<num> AMSDU num.\n");
		return -1;
	}

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
	if (u4Ret) {
		DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
				u4Ret);
		return -1;
	}

	rParam.ucSet = (uint8_t) u4Parse;
	u4Ret = kalkStrtou32(apcArgv[2], 0, &u4Parse);
	if (u4Ret) {
		DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
				u4Ret);
		return -1;
	}

	rParam.ucTxAmsduNum = (uint8_t) u4Parse;

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSetTxAmsduNumLimit,
		&rParam, sizeof(rParam), &u4BufLen, ucBssIndex);
	if (rStatus == WLAN_STATUS_SUCCESS)
		i4BytesWritten = 0;

	return i4BytesWritten;
}

int priv_driver_set_qos(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint8_t ucQoSEnable;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
				u4Ret);

		ucQoSEnable = (uint8_t) u4Parse;
		prGlueInfo->prAdapter->rWifiVar.ucQoS = ucQoSEnable;
		DBGLOG(REQ, ERROR, "ucQoS = %d\n",
			prGlueInfo->prAdapter->rWifiVar.ucQoS);
	} else {
		DBGLOG(INIT, ERROR, "iwpriv wlanXX driver SET_QOS <enable>\n");
		DBGLOG(INIT, ERROR, "<enable> 1: enable. 0: disable.\n");
	}

	return i4BytesWritten;
}

#if (CFG_SUPPORT_802_11AX == 1)
int priv_driver_muedca_override(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint8_t ucMuEdcaOverride;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		ucMuEdcaOverride = (uint8_t) u4Parse;
#if (CFG_SUPPORT_802_11AX == 1)
		prGlueInfo->prAdapter->fgMuEdcaOverride = ucMuEdcaOverride;
#endif
		DBGLOG(REQ, LOUD, "ucMuEdcaOverride = %d\n", ucMuEdcaOverride);
	} else {
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX driver MUEDCA_OVERRIDE <val>\n");
	}

	return i4BytesWritten;
}

int priv_driver_set_ehtmcsmap(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0, u4ParseBW = 0;
	struct ADAPTER *prAdapter = NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 3) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		u4Ret = kalkStrtou32(apcArgv[2], 0, &u4ParseBW);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);
#if (CFG_SUPPORT_802_11BE == 1)
		/* Figure 9-778ex-EHT-MCS Map (20 MHz-Only STA)
		 * Figure 9-788ey-EHT-MCS Map (BW<=80MHz,Except 20MHz)
		 * Default value: 20MHz: 0x22222222
		 *                80MHz: 0x222222
		 */
		if (u4Parse == 0) {
			prAdapter->fgMcsMapBeenSet &=
				(~(SET_EHT_BW20_MCS_MAP |
					SET_EHT_BW80_MCS_MAP));
			DBGLOG(REQ, DEBUG,
				"fgMcsMapBeenSet: %d\n",
				prAdapter->fgMcsMapBeenSet);
		} else if (u4Parse == 1) {
			prAdapter->fgMcsMapBeenSet |= SET_EHT_BW20_MCS_MAP;
			prAdapter->u4EhtMcsMap20MHzSetFromSigma = u4ParseBW;
			DBGLOG(REQ, DEBUG, "Set EhtMcsMap BW20 = 0x%X\n",
				prAdapter->u4EhtMcsMap20MHzSetFromSigma);
		} else if (u4Parse == 2) {
			prAdapter->fgMcsMapBeenSet |= SET_EHT_BW80_MCS_MAP;
			prAdapter->u4EhtMcsMap80MHzSetFromSigma = u4ParseBW;
			DBGLOG(REQ, DEBUG, "Set EhtMcsMap BW80 = 0x%X\n",
				prAdapter->u4EhtMcsMap80MHzSetFromSigma);
		}
#endif
	} else {
		DBGLOG(REQ, ERROR,
			"iwpriv wlan0 driver SET_TX_EHTMCSMAP:<BW> <Value>\n");
		prAdapter->fgMcsMapBeenSet &=
			(~(SET_EHT_BW20_MCS_MAP | SET_EHT_BW80_MCS_MAP));
	}

	return i4BytesWritten;
}

int priv_driver_set_mcsmap(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint8_t ucTxMcsMap;
	struct ADAPTER *prAdapter = NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		ucTxMcsMap = (uint8_t) u4Parse;
#if (CFG_SUPPORT_802_11AX == 1)
		if (ucTxMcsMap == 255) {
			prGlueInfo->prAdapter->fgMcsMapBeenSet &=
				(~SET_HE_MCS_MAP);
		} else {
			prAdapter = prGlueInfo->prAdapter;
			prAdapter->ucMcsMapSetFromSigma = ucTxMcsMap;

			DBGLOG(REQ, ERROR, "ucMcsMapSetFromSigma = %d\n",
				prGlueInfo->prAdapter->ucMcsMapSetFromSigma);

			prGlueInfo->prAdapter->fgMcsMapBeenSet |=
				SET_HE_MCS_MAP;
		}
#endif
	} else {
		DBGLOG(INIT, ERROR, "iwpriv wlan0 driver SET_TX_MCSMAP <en>\n");
		DBGLOG(INIT, ERROR, "<en> 1: enable. 0: disable.\n");
	}

	return i4BytesWritten;
}

int priv_driver_set_ba_size(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint16_t u2BaSize;
	/*UINT_8 ucBssIndex;*/
	/*P_BSS_INFO_T prBssInfo;*/


	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		u2BaSize = (uint16_t) u4Parse;

		prGlueInfo->prAdapter->rWifiVar.u2TxHeBaSize =
			u2BaSize > WLAN_HE_MAX_BA_SIZE ?
			WLAN_HE_MAX_BA_SIZE : u2BaSize;
		prGlueInfo->prAdapter->rWifiVar.u2RxHeBaSize =
			u2BaSize > WLAN_HE_MAX_BA_SIZE ?
			WLAN_HE_MAX_BA_SIZE : u2BaSize;
#if (CFG_SUPPORT_802_11BE == 1)
		prGlueInfo->prAdapter->rWifiVar.u2TxEhtBaSize =
			u2BaSize > WLAN_EHT_MAX_BA_SIZE ?
			WLAN_EHT_MAX_BA_SIZE : u2BaSize;
		prGlueInfo->prAdapter->rWifiVar.u2RxEhtBaSize =
			u2BaSize > WLAN_EHT_MAX_BA_SIZE ?
			WLAN_EHT_MAX_BA_SIZE : u2BaSize;
#endif
	} else {
		DBGLOG(INIT, ERROR, "iwpriv wlanXX driver SET_BA_SIZE\n");
		DBGLOG(INIT, ERROR, "<enable> 1: enable. 0: disable.\n");
	}

	return i4BytesWritten;
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief This routine is called to process the SET_RX_BA_SIZE or SET_TX_BA_SIZE
 *
 * \param[in]  fgIsTx		when fgIsTx is 1, process SET_TX_BA_SIZE
 *
 * \retval WLAN_STATUS_SUCCESS
 */
/*----------------------------------------------------------------------------*/
int priv_driver_set_trx_ba_size(struct net_device *prNetDev,
		char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint16_t u2BaSize;
	int8_t i4Type = WLAN_TYPE_UNKNOWN;
	uint8_t fgIsTx = FALSE;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	fgIsTx = (strnicmp(pcCommand, CMD_SET_RX_BA_SIZE,
			strlen(CMD_SET_RX_BA_SIZE)) == 0) ? FALSE : TRUE;

	if (i4Argc == 3) {
		if (strnicmp(apcArgv[1], "LEGACY", strlen("LEGACY")) == 0)
			i4Type = WLAN_TYPE_LEGACY;
		else if (strnicmp(apcArgv[1], "HE", strlen("HE")) == 0)
			i4Type = WLAN_TYPE_HE;
		else if (strnicmp(apcArgv[1], "EHT", strlen("EHT")) == 0)
			i4Type = WLAN_TYPE_EHT;

		if (i4Type != WLAN_TYPE_UNKNOWN) {
			u4Ret = kalkStrtou32(apcArgv[2], 0, &u4Parse);
			if (u4Ret)
				DBGLOG(REQ, LOUD,
				       "parse apcArgv error u4Ret=%d\n",
				       u4Ret);

			u2BaSize = (uint16_t) u4Parse;

			if (i4Type == WLAN_TYPE_LEGACY &&
			    u2BaSize <= WLAN_LEGACY_MAX_BA_SIZE ||
			    i4Type == WLAN_TYPE_HE &&
			    u2BaSize <= WLAN_HE_MAX_BA_SIZE ||
			    i4Type == WLAN_TYPE_EHT &&
			    u2BaSize <= WLAN_EHT_MAX_BA_SIZE) {
				/* only with valid ba size enter here */
				if (fgIsTx == 0)
					wlanSetRxBaSize(prGlueInfo,
						i4Type, u2BaSize);
				else
					wlanSetTxBaSize(prGlueInfo,
						i4Type, u2BaSize);

				return i4BytesWritten;
			}
		}
	}

	if (fgIsTx == FALSE)
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX driver SET_RX_BA_SIZE <type> <number>\n");
	else
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX driver SET_TX_BA_SIZE <type> <number>\n");

	DBGLOG(INIT, ERROR, "<type> LEGACY or HE\n");
	DBGLOG(INIT, ERROR,
		"<number> the number of ba size, max(Legacy):%d max(HE):%d\n",
		WLAN_LEGACY_MAX_BA_SIZE, WLAN_HE_MAX_BA_SIZE);

	return i4BytesWritten;
}

/* This command is for sigma to disable TpTestMode. */
int priv_driver_set_tp_test_mode(struct net_device *prNetDev,
				 char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint8_t ucTpTestMode;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		ucTpTestMode = (uint8_t) u4Parse;

		prGlueInfo->prAdapter->rWifiVar.ucTpTestMode = ucTpTestMode;
	} else {
		DBGLOG(INIT, ERROR, "iwpriv wlanXX driver SET_TP_TEST_MODE\n");
		DBGLOG(INIT, ERROR, "<enable> 1: enable. 0: disable.\n");
	}

	return i4BytesWritten;
}

/* This command is for sigma to disable TxPPDU. */
int priv_driver_set_tx_ppdu(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	struct ADAPTER *prAdapter = NULL;
	struct STA_RECORD *prStaRec;
	uint32_t u4BufLen = 0;
	struct CMD_ACCESS_REG rCmdAccessReg;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;
	prStaRec = cnmGetStaRecByIndex(prAdapter, 0);

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {

		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);
		rCmdAccessReg.u4Address =
			prAdapter->chip_info->arb_ac_mode_addr;

		if (u4Parse) {
			/* HE_SU is allowed. */
			prAdapter->fgTxPPDU = TRUE;
			rCmdAccessReg.u4Data = 0x0;
			u4Ret = kalIoctl(prGlueInfo, wlanoidSetMcrWrite,
					&rCmdAccessReg, sizeof(rCmdAccessReg),
					&u4BufLen);
			if (u4Ret != WLAN_STATUS_SUCCESS)
				return -1;
		} else {
			/* HE_SU is not allowed. */
			prAdapter->fgTxPPDU = FALSE;
			rCmdAccessReg.u4Data = 0xFFFF;
			if (prStaRec && prStaRec->fgIsTxAllowed) {
				u4Ret = kalIoctl(prGlueInfo, wlanoidSetMcrWrite,
					&rCmdAccessReg, sizeof(rCmdAccessReg),
					&u4BufLen);
				if (u4Ret != WLAN_STATUS_SUCCESS)
					return -1;
			}
		}

		DBGLOG(REQ, STATE, "fgTxPPDU is %d\n", prAdapter->fgTxPPDU);
	} else {
		DBGLOG(INIT, ERROR, "iwpriv wlanXX driver TX_PPDU\n");
		DBGLOG(INIT, ERROR, "<enable> 1: enable. 0: disable.\n");
	}

	return i4BytesWritten;
}

/* This command is for sigma to disable LDPC capability. */
int priv_driver_set_ldpc(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	struct ADAPTER *prAdapter = NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);
		if (u4Parse) {
			/* LDPC is enabled. */
			prAdapter->rWifiVar.ucTxLdpc = TRUE;
			prAdapter->rWifiVar.ucRxLdpc = TRUE;
		} else {
			/* LDPC is disabled. */
			prAdapter->rWifiVar.ucTxLdpc = FALSE;
			prAdapter->rWifiVar.ucRxLdpc = FALSE;
		}

		DBGLOG(REQ, STATE, "prAdapter->rWifiVar.ucTxLdpc is %d\n",
			prAdapter->rWifiVar.ucTxLdpc);
		DBGLOG(REQ, STATE, "prAdapter->rWifiVar.ucRxLdpc is %d\n",
			prAdapter->rWifiVar.ucRxLdpc);
	} else {
		DBGLOG(INIT, ERROR, "iwpriv wlanXX driver TX_PPDU\n");
		DBGLOG(INIT, ERROR, "<enable> 1: enable. 0: disable.\n");
	}

	return i4BytesWritten;
}

/* This command is for sigma to force tx amsdu. */
int priv_driver_set_tx_force_amsdu(struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	struct ADAPTER *prAdapter = NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;


	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);
		if (u4Parse) {
			/* forceAmsdu is enabled. */
			prAdapter->rWifiVar.ucHeCertForceAmsdu = TRUE;
		} else {
			/* forceAmsdu is disabled. */
			prAdapter->rWifiVar.ucHeCertForceAmsdu = FALSE;
		}

		DBGLOG(REQ, STATE,
			"prAdapter->rWifiVar.ucHeCertForceAmsdu is %d\n",
			prAdapter->rWifiVar.ucHeCertForceAmsdu);
	} else {
		DBGLOG(INIT, ERROR, "iwpriv wlanXX driver FORCE_AMSDU_TX\n");
		DBGLOG(INIT, ERROR, "<enable> 1: enable. 0: disable.\n");
	}

	return i4BytesWritten;
}

/* This command is for sigma to change OM CH BW. */
int priv_driver_set_om_ch_bw(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	struct ADAPTER *prAdapter = NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		DBGLOG(REQ, STATE,
			"priv_driver_set_om_ch_bw:: ch bw = %d\n", u4Parse);
		if (u4Parse <= CH_BW_160) {
#if (CFG_SUPPORT_802_11BE == 1)
			if (prAdapter->fgEhtHtcOM) {
				EHT_SET_HTC_HE_OM_CH_WIDTH(
					prAdapter->u4HeHtcOM, u4Parse);
			} else
#endif
				HE_SET_HTC_HE_OM_CH_WIDTH(
					prAdapter->u4HeHtcOM, u4Parse);
		}
	} else {
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX driver TX_ACTION <number>\n");
		DBGLOG(INIT, ERROR, "<number> action frame count.\n");
	}

	return i4BytesWritten;
}

/* This command is for sigma to change OM RX NSS. */
int priv_driver_set_om_rx_nss(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	struct ADAPTER *prAdapter = NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;


	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		DBGLOG(REQ, STATE,
			"priv_driver_set_om_rx_nss:: rx nss = %d\n", u4Parse);
#if (CFG_SUPPORT_802_11BE == 1)
		if (prAdapter->fgEhtHtcOM) {
			EHT_SET_HTC_HE_OM_RX_NSS(prAdapter->u4HeHtcOM, u4Parse);
		} else
#endif
			HE_SET_HTC_HE_OM_RX_NSS(prAdapter->u4HeHtcOM, u4Parse);
	} else {
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX driver TX_ACTION <number>\n");
		DBGLOG(INIT, ERROR, "<number> action frame count.\n");
	}

	return i4BytesWritten;
}

int priv_driver_set_om_tx_nss(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	struct ADAPTER *prAdapter = NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;


	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		DBGLOG(REQ, STATE,
			"priv_driver_set_om_tx_nss:: tx nss = %d\n", u4Parse);
#if (CFG_SUPPORT_802_11BE == 1)
		if (prAdapter->fgEhtHtcOM) {
			EHT_SET_HTC_HE_OM_TX_NSTS(prAdapter->u4HeHtcOM,
						u4Parse);
		} else
#endif
			HE_SET_HTC_HE_OM_TX_NSTS(prAdapter->u4HeHtcOM, u4Parse);
	} else {
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX driver SET_OM_TXNSTS <number>\n");
		DBGLOG(INIT, ERROR, "<number> action frame count.\n");
	}

	return i4BytesWritten;
}

int priv_driver_set_om_mu_dis(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	struct ADAPTER *prAdapter = NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		DBGLOG(REQ, STATE,
			"priv_driver_set_om_mu_dis:: disable = %d\n", u4Parse);
#if (CFG_SUPPORT_802_11BE == 1)
		if (prAdapter->fgEhtHtcOM) {
			EHT_SET_HTC_HE_OM_UL_MU_DISABLE(prAdapter->u4HeHtcOM,
							u4Parse);
		} else
#endif
			HE_SET_HTC_HE_OM_UL_MU_DISABLE(prAdapter->u4HeHtcOM,
							u4Parse);
	} else {
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX driver SET_OM_MU_DISABLE <number>\n");
		DBGLOG(INIT, ERROR, "<number> action frame count.\n");
	}

	return i4BytesWritten;
}

int priv_driver_set_om_mu_data_dis(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	struct ADAPTER *prAdapter = NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;


	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		DBGLOG(REQ, STATE,
			"priv_driver_set_om_mu_data_dis:: disable = %d\n",
			u4Parse);
		HE_SET_HTC_HE_OM_UL_MU_DATA_DISABLE(prAdapter->u4HeHtcOM,
			u4Parse);
	} else {
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX driver SET_OM_MU_DATA_DISABLE <number>\n");
		DBGLOG(INIT, ERROR, "<number> action frame count.\n");
	}

	return i4BytesWritten;
}

#if (CFG_SUPPORT_802_11BE == 1)
int priv_driver_set_eht_om(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	struct ADAPTER *prAdapter = NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc < 2) {
		DBGLOG(REQ, STATE, "priv_driver_set_eht_om\n");
		ehtRlmInitHtcACtrlOM(prAdapter);
	} else {
		DBGLOG(INIT, ERROR, "iwpriv wlanXX driver SET_EHT_OM %d\n",
			i4Argc);
	}

	return i4BytesWritten;
}


int priv_driver_set_eht_om_rx_nss_ext(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	struct ADAPTER *prAdapter = NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		DBGLOG(REQ, STATE,
			"priv_driver_set_eht_om_rx_nss_ext: %d\n", u4Parse);
		EHT_SET_HTC_EHT_OM_RX_NSS_EXT(prAdapter->u4HeHtcOM, u4Parse);
	} else {
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX driver SET_EHT_OM_RXNSS_EXT <number>\n");
	}

	return i4BytesWritten;
}
int priv_driver_set_eht_om_ch_bw_ext(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	struct ADAPTER *prAdapter = NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		DBGLOG(REQ, STATE,
			"priv_driver_set_eht_om_ch_bw_ext: %d\n", u4Parse);
		EHT_SET_HTC_EHT_OM_CH_WIDTH_EXT(prAdapter->u4HeHtcOM, u4Parse);
	} else {
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX driver SET_EHT_OM_CHBW_EXT <number>\n");
	}

	return i4BytesWritten;
}

int priv_driver_set_eht_om_tx_nsts_ext(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	struct ADAPTER *prAdapter = NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		DBGLOG(REQ, STATE,
			"priv_driver_set_eht_om_tx_nsts_ext: %d\n", u4Parse);
		EHT_SET_HTC_EHT_OM_TX_NSTS_EXT(prAdapter->u4HeHtcOM, u4Parse);
	} else {
		DBGLOG(INIT, ERROR,
			"iwpriv wlanX driver SET_EHT_OM_TXNSTS_EXT <number>\n");
	}

	return i4BytesWritten;
}

#endif

int priv_driver_set_tx_om_packet(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	struct ADAPTER *prAdapter = NULL;
	int32_t index;
	struct STA_RECORD *prStaRec = NULL;
	uint8_t ucBssIndex;
	struct BSS_INFO *prBssInfo;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;
	ucBssIndex = wlanGetBssIdx(prNetDev);
	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIndex);

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);
		/* Null frame MAX number limit to 10. */
		if (u4Parse > 10)
			u4Parse = 10;

		DBGLOG(REQ, STATE,
			"tx om packet:: Send %d htc null frame\n",
			u4Parse);
		if (u4Parse) {
			if (prBssInfo && IS_BSS_AIS(prBssInfo)
				&& prBssInfo->prStaRecOfAP)
				prStaRec = prBssInfo->prStaRecOfAP;
			if (prStaRec != NULL) {
				for (index = 0; index < u4Parse; index++)
					heRlmSendHtcNullFrame(prAdapter,
						prStaRec, 7, NULL);
			}
		}
	} else {
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX driver TX_ACTION <number>\n");
		DBGLOG(INIT, ERROR, "<number> action frame count.\n");
	}

	/* Clear EHT setting, reset to HE setting. */
#if (CFG_SUPPORT_802_11BE == 1)
	prAdapter->fgEhtHtcOM = FALSE;
	heRlmInitHeHtcACtrlOMAndUPH(prAdapter);
#endif

	return i4BytesWritten;
}

int priv_driver_set_tx_cck_1m_pwr(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	struct ADAPTER *prAdapter = NULL;
	uint8_t pwr;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;


	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		DBGLOG(REQ, STATE,
			"priv_driver_set_tx_cck_1m_pwr:: set cck pwr %d\n",
			u4Parse);

		if (u4Parse) {
			pwr = u4Parse;

			wlanSendSetQueryCmd(prAdapter,
			CMD_ID_SET_CCK_1M_PWR,
			TRUE,
			FALSE,
			FALSE,
			NULL,
			NULL,
			sizeof(uint8_t),
			(uint8_t *)&pwr, NULL, 0);
		}
	} else {
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX driver TX_CCK_1M_PWR <pwr>\n");
		DBGLOG(INIT, ERROR, "<pwr> power of CCK 1M.\n");
	}

	return i4BytesWritten;
}

int priv_driver_set_sr_enable(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	struct ADAPTER *prAdapter = NULL;
	struct _SR_CMD_SR_CAP_T *prCmdSrCap = NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	prCmdSrCap = (struct _SR_CMD_SR_CAP_T *)
		kalMemAlloc(sizeof(struct _SR_CMD_SR_CAP_T),
			    VIR_MEM_TYPE);

	if (!prCmdSrCap) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		DBGLOG(REQ, STATE, "set_sr_enable %d\n", u4Parse);

		prCmdSrCap->rSrCmd.u1CmdSubId = SR_CMD_SET_SR_CAP_SREN_CTRL;
		prCmdSrCap->rSrCmd.u1DbdcIdx = 0;
		prCmdSrCap->rSrCap.fgSrEn = u4Parse;

		wlanSendSetQueryExtCmd(prAdapter,
			CMD_ID_LAYER_0_EXT_MAGIC_NUM,
			EXT_CMD_ID_SR_CTRL,
			TRUE,
			FALSE,
			TRUE,
			NULL,
			nicOidCmdTimeoutCommon,
			sizeof(struct _SR_CMD_SR_CAP_T),
			(uint8_t *) (prCmdSrCap),
			NULL, 0);

	} else {
		DBGLOG(INIT, ERROR, "iwpriv wlanXX driver SET_SR_ENABLE\n");
		DBGLOG(INIT, ERROR, "<enable> 1: enable. 0: disable.\n");
	}

	kalMemFree(prCmdSrCap, VIR_MEM_TYPE,
		   sizeof(struct _SR_CMD_SR_CAP_T));

	return i4BytesWritten;
}

int priv_driver_get_sr_cap(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	struct ADAPTER *prAdapter = NULL;
	struct _SR_CMD_SR_CAP_T *prCmdSrCap = NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	prCmdSrCap = (struct _SR_CMD_SR_CAP_T *)
		kalMemAlloc(sizeof(struct _SR_CMD_SR_CAP_T),
			    VIR_MEM_TYPE);

	if (!prCmdSrCap) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

#ifdef CFG_SUPPORT_UNIFIED_COMMAND
	if (i4Argc == 2) {
		uint32_t u4Ret = 0, u4Parse = 0;

		prCmdSrCap->rSrCmd.u1CmdSubId = SR_CMD_GET_SR_CAP_ALL_INFO;
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
					       u4Ret);
		prCmdSrCap->rSrCmd.u1DbdcIdx = (uint8_t) u4Parse;

		wlanSendSetQueryExtCmd(prAdapter,
			CMD_ID_LAYER_0_EXT_MAGIC_NUM,
			EXT_CMD_ID_SR_CTRL,
			FALSE,
			FALSE,
			TRUE,
			NULL,
			nicOidCmdTimeoutCommon,
			sizeof(struct _SR_CMD_SR_CAP_T),
			(uint8_t *) (prCmdSrCap),
			NULL, 0);
	} else
		DBGLOG(INIT, ERROR, "iwpriv wlanXX driver GET_SR_CAP\n");
#else
	if (i4Argc == 1) {

		prCmdSrCap->rSrCmd.u1CmdSubId = SR_CMD_GET_SR_CAP_ALL_INFO;
		prCmdSrCap->rSrCmd.u1DbdcIdx = 0;

		wlanSendSetQueryExtCmd(prAdapter,
			CMD_ID_LAYER_0_EXT_MAGIC_NUM,
			EXT_CMD_ID_SR_CTRL,
			TRUE,
			FALSE,
			TRUE,
			NULL,
			nicOidCmdTimeoutCommon,
			sizeof(struct _SR_CMD_SR_CAP_T),
			(uint8_t *) (prCmdSrCap),
			NULL, 0);

	} else
		DBGLOG(INIT, ERROR, "iwpriv wlanXX driver GET_SR_CAP\n");
#endif
	kalMemFree(prCmdSrCap, VIR_MEM_TYPE,
		   sizeof(struct _SR_CMD_SR_CAP_T));

	return i4BytesWritten;
}

int priv_driver_get_sr_ind(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	struct ADAPTER *prAdapter = NULL;
	struct _SR_CMD_SR_IND_T *prCmdSrInd = NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	prCmdSrInd = (struct _SR_CMD_SR_IND_T *)
		kalMemAlloc(sizeof(struct _SR_CMD_SR_IND_T),
			    VIR_MEM_TYPE);

	if (!prCmdSrInd) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

#ifdef CFG_SUPPORT_UNIFIED_COMMAND
	if (i4Argc == 2) {
		uint32_t u4Ret = 0, u4Parse = 0;

		prCmdSrInd->rSrCmd.u1CmdSubId = SR_CMD_GET_SR_IND_ALL_INFO;
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
					       u4Ret);
		prCmdSrInd->rSrCmd.u1DbdcIdx = (uint8_t) u4Parse;
		wlanSendSetQueryExtCmd(prAdapter,
			CMD_ID_LAYER_0_EXT_MAGIC_NUM,
			EXT_CMD_ID_SR_CTRL,
			FALSE,
			FALSE,
			TRUE,
			NULL,
			nicOidCmdTimeoutCommon,
			sizeof(struct _SR_CMD_SR_IND_T),
			(uint8_t *) (prCmdSrInd),
			NULL, 0);
	} else
		DBGLOG(INIT, ERROR, "iwpriv wlanXX driver GET_SR_IND\n");
#else
	if (i4Argc == 1) {
		prCmdSrInd->rSrCmd.u1CmdSubId = SR_CMD_GET_SR_IND_ALL_INFO;
		prCmdSrInd->rSrCmd.u1DbdcIdx = 0;

		wlanSendSetQueryExtCmd(prAdapter,
			CMD_ID_LAYER_0_EXT_MAGIC_NUM,
			EXT_CMD_ID_SR_CTRL,
			TRUE,
			FALSE,
			TRUE,
			NULL,
			nicOidCmdTimeoutCommon,
			sizeof(struct _SR_CMD_SR_IND_T),
			(uint8_t *) (prCmdSrInd),
			NULL, 0);
	} else
		DBGLOG(INIT, ERROR, "iwpriv wlanXX driver GET_SR_IND\n");
#endif
	kalMemFree(prCmdSrInd, VIR_MEM_TYPE,
		   sizeof(struct _SR_CMD_SR_IND_T));

	return i4BytesWritten;
}

int priv_driver_set_pp_rx(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret = 0, u4Parse = 0;
	uint8_t ucPpRxCap;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		ucPpRxCap = (uint8_t) u4Parse;
		if (ucPpRxCap) {
			/* enable */
			prGlueInfo->prAdapter->rWifiVar.ucStaHePpRx = TRUE;
		} else {
			/* disable */
			prGlueInfo->prAdapter->rWifiVar.ucStaHePpRx = FALSE;
		}

		DBGLOG(REQ, ERROR, "ucPpRxCap = %d\n",
			prGlueInfo->prAdapter->rWifiVar.ucStaHePpRx);
	} else {
		DBGLOG(INIT, ERROR, "iwpriv wlan0 driver SET_PP_RX_CAP <en>\n");
		DBGLOG(INIT, ERROR, "<en> 1: enable. 0: disable.\n");
	}

	return i4BytesWritten;
}

int priv_driver_set_rx_ctrl_to_muti_bss(struct net_device *prNetDev,
		char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	struct ADAPTER *prAdapter = NULL;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;


	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);
		if (u4Parse) {
			/* RxCtrlToMutiBss is enabled. */
			prAdapter->rWifiVar.ucRxCtrlToMutiBss = TRUE;
		} else {
			/* RxCtrlToMutiBss is disabled. */
			prAdapter->rWifiVar.ucRxCtrlToMutiBss = FALSE;
		}

		DBGLOG(REQ, STATE, "RxCtrlToMutiBss is %d\n",
			prAdapter->rWifiVar.ucRxCtrlToMutiBss);
	} else {
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX driver SET_RX_CTRL_TO_MUTI_BSS <number>\n");
		DBGLOG(INIT, ERROR, "<enable> 1: enable. 0: disable.\n");
	}

	return i4BytesWritten;
}

#endif /* CFG_SUPPORT_802_11AX == 1 */


int priv_driver_get_sta_index(struct net_device *prNetDev,
				     char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter;
	int32_t i4BytesWritten = 0, i4Argc = 0;
	uint8_t ucStaIdx, ucWlanIndex = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t aucMacAddr[MAC_ADDR_LEN] = {0};

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= 2) {
		wlanHwAddrToBin(apcArgv[1], &aucMacAddr[0]);

		if (!wlanGetWlanIdxByAddress(prGlueInfo->prAdapter,
		    &aucMacAddr[0], &ucWlanIndex))
			return i4BytesWritten;

		if (wlanGetStaIdxByWlanIdx(prAdapter, ucWlanIndex, &ucStaIdx)
		    != WLAN_STATUS_SUCCESS)
			return i4BytesWritten;

		i4BytesWritten += kalScnprintf(pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"StaIdx = %d, WlanIdx = %d\n", ucStaIdx,
				ucWlanIndex);
	}

	return i4BytesWritten;
}

int priv_driver_get_version(struct net_device *prNetDev,
				   char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter;
	struct mt66xx_chip_info *prChipInfo;
	struct FWDL_OPS_T *prFwdlOps;
	int32_t i4BytesWritten = 0;
	uint32_t u4Offset = 0;

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **)netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;
	prChipInfo = prAdapter->chip_info;
	prFwdlOps = prChipInfo ? prChipInfo->fw_dl_ops : NULL;

#if (CFG_SUPPORT_UNI_FWDL == 1)
	if (prFwdlOps && prFwdlOps->getFwVerInfo) {
		uint8_t aucManifestBuffer[256];
		uint32_t u4ManifestSize;

		kalMemZero(aucManifestBuffer, sizeof(aucManifestBuffer));
		prFwdlOps->getFwVerInfo(prGlueInfo,
					aucManifestBuffer,
					&u4ManifestSize,
					sizeof(aucManifestBuffer));
		u4Offset += kalSnprintf(pcCommand + u4Offset,
					i4TotalLen - u4Offset,
					"WiFi FW Version %s\n",
					aucManifestBuffer);
	} else {
		DBGLOG(REQ, ERROR, "CHIP NOT support getFwVerInfo callback\n");
	}
#else
	u4Offset += fwDlGetFwdlInfo(prAdapter, pcCommand, i4TotalLen);
#endif
	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
		"WiFi Driver Version %u.%u.%u-%x %s\n",
		NIC_DRIVER_MAJOR_VERSION,
		NIC_DRIVER_MINOR_VERSION,
		NIC_DRIVER_SERIAL_VERSION,
		prAdapter->rWifiVar.u4SwTestMode,
		DRIVER_BUILD_DATE);

	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
		"WiFi Operation Mode: %s\n",
		prAdapter->fgTestMode == 0 ? "MP Mode" : "Test Mode");

	i4BytesWritten = (int32_t)u4Offset;

	return i4BytesWritten;
}

#if CFG_SUPPORT_DBDC
int priv_driver_set_dbdc(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint8_t ucDBDCEnable;

	ASSERT(prNetDev);
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	if (prGlueInfo->prAdapter->rWifiVar.eDbdcMode !=
	    ENUM_DBDC_MODE_DYNAMIC) {
		DBGLOG(REQ, LOUD,
		       "Current DBDC mode %u cannot enable/disable DBDC!!\n",
		       prGlueInfo->prAdapter->rWifiVar.eDbdcMode);
		return -1;
	}

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
	if (u4Ret)
		DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
		       u4Ret);

	ucDBDCEnable = (uint8_t) u4Parse;
	if ((!prGlueInfo->prAdapter->rWifiVar.fgDbDcModeEn &&
	     !ucDBDCEnable) ||
	    (prGlueInfo->prAdapter->rWifiVar.fgDbDcModeEn &&
	     ucDBDCEnable))
		return i4BytesWritten;

	rStatus = kalIoctl(prGlueInfo, wlanoidSetDbdcEnable,
			   &ucDBDCEnable, 1, &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS)
		return -1;

	return i4BytesWritten;
}

int priv_driver_set_sta1ss(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
	if (u4Ret)
		DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
		       u4Ret);

	prGlueInfo->prAdapter->rWifiVar.fgSta1NSS = (uint8_t) u4Parse;

	return i4BytesWritten;
}

#endif /*CFG_SUPPORT_DBDC*/

int priv_driver_get_mcu_info(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct CHIP_DBG_OPS *prChipDbg = NULL;
	uint32_t i4BytesWritten = 0;
	uint8_t result = 0;

	ASSERT(prNetDev);
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prChipDbg = prGlueInfo->prAdapter->chip_info->prDebugOps;

	if (prChipDbg->show_mcu_debug_info) {
		result = prChipDbg->show_mcu_debug_info(prGlueInfo->prAdapter,
			pcCommand, i4TotalLen, DBG_MCU_DBG_ALL,
			&i4BytesWritten);
		if (!result)
			DBGLOG(INIT, WARN,
				"show_mcu_debug_info fail!\n");
	} else {
		DBGLOG(INIT, WARN,
			"Function not defined or not support!\n");
	}

	return i4BytesWritten;
}

#if (CFG_SUPPORT_DEBUG_SOP == 1)
int priv_driver_get_sleep_dbg_info(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct CHIP_DBG_OPS *prChipDbg = NULL;
	uint32_t i4BytesWritten = 0;
	uint8_t result = 0;

	if (prNetDev == NULL) {
		DBGLOG(INIT, WARN, "prNetDev is NULL!\n");

		return i4BytesWritten;
	}

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prChipDbg = prGlueInfo->prAdapter->chip_info->prDebugOps;

	if (prChipDbg->show_debug_sop_info) {
		result = prChipDbg->show_debug_sop_info(prGlueInfo->prAdapter,
			SLEEP);
		if (!result)
			DBGLOG(INIT, WARN,
				"show_debug_sop_info fail!\n");
	} else {
		DBGLOG(INIT, WARN,
			"Function not defined or not support!\n");
	}

	return i4BytesWritten;
}
#if defined(_HIF_SDIO)
int priv_driver_SHW_read_reg(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	struct CHIP_DBG_OPS *prChipDbg;
	struct ADAPTER *prAd;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret;
	int32_t i4ArgNum = 2;
	int32_t i4Ret = 0;
	uint32_t u4Value = 0;
	uint32_t u4addr = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo || !prGlueInfo->prAdapter ||
		!prGlueInfo->prAdapter->chip_info) {
		DBGLOG(INIT, WARN, "GLUE_INFO or chip_info is NULL!\n");
		return -1;
	}
	prAd = prGlueInfo->prAdapter;
	prChipDbg = prAd->chip_info->prDebugOps;
	if (!prChipDbg) {
		DBGLOG(INIT, WARN, "prChipDbg is NULL!\n");
		return -1;
	}

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc < i4ArgNum) {
		DBGLOG(INIT, WARN, "Argument number error: need %d, got %d\n",
			i4ArgNum, i4Argc);
		return -1;
	}

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4addr);
	if (u4Ret) {
		DBGLOG(REQ, LOUD,
			"parse get_mcr error (Address) u4Ret=%d\n",
			u4Ret);
		return -1;
	}

	DBGLOG(REQ, LOUD, "address is %x\n", u4addr);

	if (prChipDbg->shw_read) {
		i4Ret = prChipDbg->shw_read(prAd, u4addr, &u4Value);
		if (i4Ret != 0) {
			DBGLOG(INIT, WARN, "shw read fail!\n");
			return -1;
		}
	} else {
		DBGLOG(INIT, WARN,
			"Function not defined or not support!\n");
		return -1;
	}

	i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
				"0x%08x", u4Value);
	DBGLOG(REQ, INFO, "%s: command result is %s\n",
			__func__, pcCommand);

	return i4BytesWritten;
}

int priv_driver_SHW_write_reg(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	struct CHIP_DBG_OPS *prChipDbg;
	struct ADAPTER *prAd;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret;
	int32_t i4ArgNum = 3;
	int32_t i4Ret = 0;
	uint32_t u4Value = 0;
	uint32_t u4addr = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo || !prGlueInfo->prAdapter ||
		!prGlueInfo->prAdapter->chip_info) {
		DBGLOG(INIT, WARN, "GLUE_INFO or chip_info is NULL!\n");
		return -1;
	}
	prAd = prGlueInfo->prAdapter;
	prChipDbg = prAd->chip_info->prDebugOps;
	if (!prChipDbg) {
		DBGLOG(INIT, WARN, "prChipDbg is NULL!\n");
		return -1;
	}

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc < i4ArgNum) {
		DBGLOG(INIT, WARN,
			"Argument number error: need %d, got %d\n",
			i4ArgNum, i4Argc);
		return -1;
	}

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4addr);
	if (u4Ret) {
		DBGLOG(REQ, LOUD,
			"parse get_mcr error (Address) u4Ret=%d\n",
			u4Ret);
		return -1;
	}

	u4Ret = kalkStrtou32(apcArgv[2], 0, &u4Value);
	if (u4Ret) {
		DBGLOG(REQ, LOUD,
			"parse get_mcr error (Value) u4Ret=%d\n",
			u4Ret);
		return -1;
	}

	DBGLOG(REQ, INFO, "address is %x: 0x%x\n", u4addr, u4Value);
	if (prChipDbg->shw_write) {
		i4Ret = prChipDbg->shw_write(prAd, u4addr, u4Value);
		if (i4Ret != 0) {
			DBGLOG(INIT, WARN, "shw write fail!\n");
			return -1;
		}
	} else {
		DBGLOG(INIT, WARN,
			"Function not defined or not support!\n");
		return -1;
	}

	return i4BytesWritten;
}
#endif /*_HIF_SDIO */
#endif

/*----------------------------------------------------------------------------*/
/*!
* \brief    The function for command "iwpriv wlan0 driver get_ser".
*
* \param[in] prNetDev
* \param[in/out] pcCommand   input as pointer to command arguments and
*                            output as pointer to command result
* \param[in] i4TotalLen   the maximum length allowed for command result
*
* \return the actual length of command result
*/
/*----------------------------------------------------------------------------*/
int priv_driver_get_ser_info(struct net_device *prNetDev,
				    char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Offset = 0;
	struct PARAM_SER_INFO_T rQuerySerInfo;
	uint16_t i, j;

	ASSERT(prNetDev);
	kalMemSet(&rQuerySerInfo, 0, sizeof(rQuerySerInfo));

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	ASSERT(prGlueInfo);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	rStatus = kalIoctl(prGlueInfo, wlanoidQuerySerInfo,
			   &rQuerySerInfo, sizeof(rQuerySerInfo), &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "rStatus 0x%8X\n", rStatus);

		return -1;
	}

#if (CFG_CHIP_RESET_SUPPORT == 1)

	if (prGlueInfo->prAdapter->chip_info->fgIsSupportL0p5Reset) {
		u4Offset += kalSnprintf(pcCommand + u4Offset,
					i4TotalLen - u4Offset,
				    "\n======== SER L0.5 reset cnt  ========\n"
			    "== empty result means NO L0.5 reset happens ==\n");

		if (prGlueInfo->prAdapter->u2WfsysResetCnt != 0)
			u4Offset += kalSnprintf(pcCommand + u4Offset,
						i4TotalLen - u4Offset,
						"L0.5 reset cnt %d\n",
					prGlueInfo->prAdapter->u2WfsysResetCnt);
	}

#endif /* CFG_CHIP_RESET_SUPPORT */

	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"\n======== SER L1~L4 Enable bits ========\n");

	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"BIT[0]:SER_ENABLE_TRACKING\n");

	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"BIT[1]:SER_ENABLE_L1_RECOVER\n");

	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"BIT[2]:SER_ENABLE_L2_RECOVER\n");

	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"BIT[3]:SER_ENABLE_L3_RX_ABORT\n");

	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"BIT[4]:SER_ENABLE_L3_TX_ABORT\n");

	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"BIT[5]:SER_ENABLE_L3_TX_DISABLE\n");

	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"BIT[6]:SER_ENABLE_L3_BF_RECOVER\n");

	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"BIT[7]:SER_ENABLE_L4_MDP_RECOVER\n");

	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"ucEnableSER=0x%08X\n",
				rQuerySerInfo.ucEnableSER);

	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"\n======== SER L1~L4 reset cnt ========\n"
			    "== empty result mean NO L1~L4 reset happens ==\n");

	if (rQuerySerInfo.ucSerL1RecoverCnt != 0)
		u4Offset += kalSnprintf(pcCommand + u4Offset,
					i4TotalLen - u4Offset,
					"L1 reset cnt %d\n",
					rQuerySerInfo.ucSerL1RecoverCnt);

	if (rQuerySerInfo.ucSerL2RecoverCnt != 0)
		u4Offset += kalSnprintf(pcCommand + u4Offset,
					i4TotalLen - u4Offset,
					"L2 reset cnt %d\n",
					rQuerySerInfo.ucSerL2RecoverCnt);

	if (rQuerySerInfo.ucSerL3BfRecoverCnt != 0)
		u4Offset += kalSnprintf(pcCommand + u4Offset,
					i4TotalLen - u4Offset,
					"L3 BF reset cnt %d\n",
					rQuerySerInfo.ucSerL3BfRecoverCnt);

	for (i = 0; i < EXT_EVENT_SER_RAM_BAND_NUM; i++) {
		if (rQuerySerInfo.ucSerL3RxAbortCnt[i] != 0)
			u4Offset += kalSnprintf(pcCommand + u4Offset,
						i4TotalLen - u4Offset,
					    "[BN%d] L3 RX ABORT reset cnt %d\n",
						i,
					    rQuerySerInfo.ucSerL3RxAbortCnt[i]);

		if (rQuerySerInfo.ucSerL3TxAbortCnt[i] != 0)
			u4Offset += kalSnprintf(pcCommand + u4Offset,
						i4TotalLen - u4Offset,
					    "[BN%d] L3 TX ABORT reset cnt %d\n",
						i,
					    rQuerySerInfo.ucSerL3TxAbortCnt[i]);

		if (rQuerySerInfo.ucSerL3TxDisableCnt[i] != 0)
			u4Offset += kalSnprintf(pcCommand + u4Offset,
						i4TotalLen - u4Offset,
					  "[BN%d] L3 TX DISABLE reset cnt %d\n",
						i,
					  rQuerySerInfo.ucSerL3TxDisableCnt[i]);

		if (rQuerySerInfo.ucSerL4RecoverCnt[i] != 0)
			u4Offset += kalSnprintf(pcCommand + u4Offset,
						i4TotalLen - u4Offset,
						"[BN%d] L4 reset cnt %d\n",
						i,
					    rQuerySerInfo.ucSerL4RecoverCnt[i]);
	}

	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"\n======== SER HW ERR cnt ========\n"
				"== empty result mean NO HW ERR happens ==\n");

	for (i = 0; i < EXT_EVENT_SER_RAM_BAND_NUM; i++) {
		for (j = 0; j < EXT_EVENT_SER_MAX_HW_ERROR_INT_NUMBER; j++) {
			if (rQuerySerInfo.u2LMACError6Cnt[i][j] != 0)
				u4Offset += kalSnprintf(pcCommand + u4Offset,
							i4TotalLen - u4Offset,
					    "[BN%d] LMAC ERR6 bit[%d] cnt %d\n",
							i, j,
					   rQuerySerInfo.u2LMACError6Cnt[i][j]);
		}

		for (j = 0; j < EXT_EVENT_SER_MAX_HW_ERROR_INT_NUMBER; j++) {
			if (rQuerySerInfo.u2LMACError7Cnt[i][j] != 0)
				u4Offset += kalSnprintf(pcCommand + u4Offset,
							i4TotalLen - u4Offset,
					    "[BN%d] LMAC ERR7 bit[%d] cnt %d\n",
							i, j,
					   rQuerySerInfo.u2LMACError7Cnt[i][j]);
		}
	}

	for (j = 0; j < EXT_EVENT_SER_MAX_HW_ERROR_INT_NUMBER; j++) {
		if (rQuerySerInfo.u2PSEErrorCnt[j] != 0)
			u4Offset += kalSnprintf(pcCommand + u4Offset,
						i4TotalLen - u4Offset,
						"PSE ERR bit[%d] cnt %d\n",
						j,
						rQuerySerInfo.u2PSEErrorCnt[j]);
	}

	for (j = 0; j < EXT_EVENT_SER_MAX_HW_ERROR_INT_NUMBER; j++) {
		if (rQuerySerInfo.u2PSEError1Cnt[j] != 0)
			u4Offset += kalSnprintf(pcCommand + u4Offset,
						i4TotalLen - u4Offset,
						"PSE ERR1 bit[%d] cnt %d\n",
						j,
					       rQuerySerInfo.u2PSEError1Cnt[j]);
	}

	for (j = 0; j < EXT_EVENT_SER_MAX_HW_ERROR_INT_NUMBER; j++) {
		if (rQuerySerInfo.u2PLEErrorCnt[j] != 0)
			u4Offset += kalSnprintf(pcCommand + u4Offset,
						i4TotalLen - u4Offset,
						"PLE ERR bit[%d] cnt %d\n",
						j,
						rQuerySerInfo.u2PLEErrorCnt[j]);
	}

	for (j = 0; j < EXT_EVENT_SER_MAX_HW_ERROR_INT_NUMBER; j++) {
		if (rQuerySerInfo.u2PLEError1Cnt[j] != 0)
			u4Offset += kalSnprintf(pcCommand + u4Offset,
						i4TotalLen - u4Offset,
						"PLE ERR1 bit[%d] cnt %d\n",
						j,
					       rQuerySerInfo.u2PLEError1Cnt[j]);
	}

	for (j = 0; j < EXT_EVENT_SER_MAX_HW_ERROR_INT_NUMBER; j++) {
		if (rQuerySerInfo.u2PLEErrorAmsduCnt[j] != 0)
			u4Offset += kalSnprintf(pcCommand + u4Offset,
						i4TotalLen - u4Offset,
					       "PLE ERR AMSDU bit[%d] cnt %d\n",
						j,
					   rQuerySerInfo.u2PLEErrorAmsduCnt[j]);
	}

	if (rQuerySerInfo.ucEvtVer == 0)
		goto end;

	/* for rQuerySerInfo.ucEvtVer == 1 kalSnprintf implementation ...
	 *
	 *	if (rQuerySerInfo.ucEvtVer == 1)
	 *		goto end;
	 *
	 *      ...
	 */

end:
	i4BytesWritten = (int32_t)u4Offset;

	return i4BytesWritten;

} /* priv_driver_get_ser_info */

int priv_driver_set_emi_info(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t u4Offset = 0, u4Value = 0;
	int32_t i4BytesWritten = -1;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret = 0;

	if (!prNetDev)
		goto exit;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto exit;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	if (prGlueInfo->u4ReadyFlag == 0 || kalIsResetting(prGlueInfo)) {
		DBGLOG(REQ, WARN, "driver is not ready\n");
		goto exit;
	}

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Offset);
	if (u4Ret) {
		DBGLOG(REQ, LOUD, "parse apcArgv[1] error u4Ret=%d\n", u4Ret);
		goto exit;
	}

	u4Ret = kalkStrtou32(apcArgv[2], 0, &u4Value);
	if (u4Ret) {
		DBGLOG(REQ, LOUD, "parse apcArgv[2] error u4Ret=%d\n", u4Ret);
		goto exit;
	}

	DBGLOG(REQ, INFO, "offset: 0x%x, value: 0x%x\n",
		u4Offset, u4Value);

	if (emi_mem_write(prGlueInfo->prAdapter->chip_info, u4Offset, &u4Value,
			  sizeof(u4Value))) {
		DBGLOG(REQ, ERROR, "emi_mem_write failed.\n");
		goto exit;
	}

	i4BytesWritten = 0;
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "OK");

exit:
	return i4BytesWritten;
}

int priv_driver_get_emi_info(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint8_t *buf = NULL;
	uint32_t offset = 0, size = 0, idx = 0;
	int32_t i4BytesWritten = -1;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4ArgNum = 3;
	uint32_t u4Ret = 0;

	if (!prNetDev)
		goto exit;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto exit;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	if (prGlueInfo->u4ReadyFlag == 0 || kalIsResetting(prGlueInfo)) {
		DBGLOG(REQ, WARN, "driver is not ready\n");
		goto exit;
	}

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc < i4ArgNum) {
		DBGLOG(REQ, ERROR, "Expect arg num %d but %d\n",
			i4ArgNum, i4Argc);
		goto exit;
	}

	u4Ret = kalkStrtou32(apcArgv[1], 0, &offset);
	if (u4Ret)
		DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n", u4Ret);
	u4Ret = kalkStrtou32(apcArgv[2], 0, &size);
	if (u4Ret)
		DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n", u4Ret);

	DBGLOG(REQ, DEBUG, "offset: 0x%x, size: 0x%x\n",
		offset, size);

	if (size == 0)
		goto exit;

	buf = kalMemAlloc(size, VIR_MEM_TYPE);
	if (!buf)
		goto exit;
	kalMemZero(buf, size);

	if (emi_mem_read(prGlueInfo->prAdapter->chip_info, offset, buf,
			 size)) {
		DBGLOG(REQ, ERROR, "emi_mem_read failed.\n");
		goto exit;
	}
	DBGLOG_MEM32(REQ, DEBUG, buf, size);
	i4BytesWritten = 0;
	while (idx < size) {
		if ((idx % 16) == 0)
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\n");
		else if ((idx % 8) == 0)
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"  ");
		else if ((idx % 4) == 0)
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				" ");

		i4BytesWritten += kalSnprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"%02x",
			buf[idx]);

		idx++;
	}

exit:
	if (buf)
		kalMemFree(buf, VIR_MEM_TYPE, size);

	return i4BytesWritten;
}

int priv_driver_query_thermal_temp(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *glue = NULL;
	struct ADAPTER *ad = NULL;
	struct mt66xx_chip_info *chip_info = NULL;
	struct thermal_info *thermal_info = NULL;
	struct THERMAL_TEMP_DATA data;
	uint32_t status = WLAN_STATUS_SUCCESS;
	uint8_t idx = 0;
	int32_t written = 0;

	if (!prNetDev)
		goto exit;

	glue = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (glue->u4ReadyFlag == 0) {
		DBGLOG(REQ, DEBUG, "Skip due to driver NOT ready.\n");
		goto exit;
	}

	ad = glue->prAdapter;
	chip_info = ad->chip_info;
	thermal_info = &chip_info->thermal_info;

	if (thermal_info == NULL) {
		DBGLOG(REQ, DEBUG, "Skip due to chip NOT supported.\n");
		goto exit;
	}

	written += kalSnprintf(pcCommand + written,
			       i4TotalLen - written,
			       "\n");
	for (idx = 0; idx < thermal_info->sensor_num; idx++) {
		struct thermal_sensor_info *sensor =
			&thermal_info->sensor_info[idx];

		data.eType = sensor->type;
		data.ucIdx = sensor->sendor_idx;

		status = wlanQueryThermalTemp(ad, &data);
		if (status != WLAN_STATUS_SUCCESS)
			break;

		written += kalSnprintf(pcCommand + written,
				       i4TotalLen - written,
				       "[%d][%s] temp=%d\n",
				       idx,
				       sensor->name,
				       data.u4Temperature);
	}

exit:

	return written;
}

int priv_driver_get_que_info(struct net_device *prNetDev,
				    char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;

	ASSERT(prNetDev);
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	return qmDumpQueueStatus(prGlueInfo->prAdapter, pcCommand, i4TotalLen);
}

int priv_driver_get_mem_info(struct net_device *prNetDev,
				    char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;

	ASSERT(prNetDev);
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	return cnmDumpMemoryStatus(prGlueInfo->prAdapter, pcCommand,
				   i4TotalLen);
}

int priv_driver_get_hif_info(struct net_device *prNetDev,
				    char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;

	ASSERT(prNetDev);
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	return halDumpHifStatus(prGlueInfo->prAdapter, pcCommand, i4TotalLen);
}

int priv_driver_get_capab_rsdb(struct net_device *prNetDev,
				 char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	uint32_t u4Offset = 0;
	u_int8_t fgDbDcModeEn = FALSE;

	if (!prNetDev) {
		DBGLOG(REQ, WARN, "prNetDev is NULL\n");
		return -EFAULT;
	}

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo) {
		DBGLOG(REQ, WARN, "prGlueInfo is NULL\n");
		return -EFAULT;
	}
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

#if CFG_SUPPORT_DBDC
	if (prGlueInfo->prAdapter->rWifiVar.eDbdcMode !=
	    ENUM_DBDC_MODE_DISABLED)
		fgDbDcModeEn = TRUE;

	if (prGlueInfo->prAdapter->rWifiFemCfg.u2WifiPath ==
	    (WLAN_FLAG_2G4_WF0 | WLAN_FLAG_5G_WF1))
		fgDbDcModeEn = TRUE;
#endif

	DBGLOG(REQ, DEBUG, "RSDB:%d\n", fgDbDcModeEn);

	u4Offset += kalScnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
			     "RSDB:%d",
			     fgDbDcModeEn);

	i4BytesWritten = (int32_t)u4Offset;

	return i4BytesWritten;

}

int priv_driver_get_cnm(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	struct PARAM_GET_CNM_T *prCnmInfo = NULL;
	u_int8_t fgIsApMode = false;

	enum ENUM_MBMC_BN	eDbdcIdx, eDbdcIdxMax;
	uint8_t ucBssIdx;
	struct BSS_INFO *prBssInfo;
	enum ENUM_CNM_NETWORK_TYPE_T eNetworkType;
	uint8_t ucOpRxNss, ucOpTxNss;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

	prCnmInfo = (struct PARAM_GET_CNM_T *)kalMemAlloc(
				sizeof(struct PARAM_GET_CNM_T), VIR_MEM_TYPE);
	if (prCnmInfo == NULL)
		return -1;

	kalMemZero(prCnmInfo, sizeof(struct PARAM_GET_CNM_T));

	rStatus = kalIoctl(prGlueInfo, wlanoidQueryCnm, prCnmInfo,
			   sizeof(struct PARAM_GET_CNM_T), &u4BufLen);

	if (prGlueInfo->prAdapter->rWifiVar.eDbdcMode == ENUM_DBDC_MODE_STATIC)
		prCnmInfo->fgIsDbdcEnable = TRUE;

	DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		kalMemFree(prCnmInfo,
			VIR_MEM_TYPE, sizeof(struct PARAM_GET_CNM_T));
		return -1;
	}

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				   i4TotalLen - i4BytesWritten,
				   "\n[CNM Info]\n");
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				   i4TotalLen - i4BytesWritten,
				   "MBMC Mode : %s\n\n",
				   (prCnmInfo->fgIsDbdcEnable) ?
				   "Enable" : "Disable");

	eDbdcIdxMax = ENUM_BAND_NUM;
	for (eDbdcIdx = ENUM_BAND_0; eDbdcIdx < eDbdcIdxMax; eDbdcIdx++) {
		/* Do not clean history information */
		/* if argc is bigger than 1 */
		if (i4Argc < 2) {
			if (prCnmInfo->ucOpChNum[eDbdcIdx] < 3)
				prCnmInfo->ucChList[eDbdcIdx][2] = 0;
			if (prCnmInfo->ucOpChNum[eDbdcIdx] < 2)
				prCnmInfo->ucChList[eDbdcIdx][1] = 0;
			if (prCnmInfo->ucOpChNum[eDbdcIdx] < 1)
				prCnmInfo->ucChList[eDbdcIdx][0] = 0;
		}

#if (CFG_GET_CNM_INFO_BC == 1)
		/* backward compatible for 7668 format */
		i4BytesWritten += snprintf(pcCommand + i4BytesWritten,
					   i4TotalLen - i4BytesWritten,
					   "BAND %u channels : %u %u %u\n",
					   eDbdcIdx,
					   prCnmInfo->ucChList[eDbdcIdx][0],
					   prCnmInfo->ucChList[eDbdcIdx][1],
					   prCnmInfo->ucChList[eDbdcIdx][2]);
#endif

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
					   i4TotalLen - i4BytesWritten,
					   "Band %u OPCH %d [%u, %u, %u]\n",
					   eDbdcIdx,
					   prCnmInfo->ucOpChNum[eDbdcIdx],
					   prCnmInfo->ucChList[eDbdcIdx][0],
					   prCnmInfo->ucChList[eDbdcIdx][1],
					   prCnmInfo->ucChList[eDbdcIdx][2]);
	}
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				   i4TotalLen - i4BytesWritten, "\n");

	for (ucBssIdx = 0; ucBssIdx < (MAX_BSSID_NUM + 1); ucBssIdx++) {
		prBssInfo = GET_BSS_INFO_BY_INDEX(
			prGlueInfo->prAdapter, ucBssIdx);
		if (!prBssInfo)
			continue;

		eNetworkType = cnmGetBssNetworkType(prBssInfo);
		if (prCnmInfo->ucBssInuse[ucBssIdx] &&
		    prCnmInfo->ucBssActive[ucBssIdx] &&
		    ((eNetworkType == ENUM_CNM_NETWORK_TYPE_P2P_GO) ||
		     ((eNetworkType == ENUM_CNM_NETWORK_TYPE_AIS ||
		       eNetworkType == ENUM_CNM_NETWORK_TYPE_P2P_GC ||
		       eNetworkType == ENUM_CNM_NETWORK_TYPE_NAN) &&
		      (prCnmInfo->ucBssConnectState[ucBssIdx] ==
		       MEDIA_STATE_CONNECTED)))) {
			ucOpRxNss = prBssInfo->ucOpRxNss;
			if (eNetworkType == ENUM_CNM_NETWORK_TYPE_P2P_GO) {
				struct STA_RECORD *prCurrStaRec =
						(struct STA_RECORD *) NULL;

				prCurrStaRec = LINK_PEEK_HEAD(
						&prBssInfo->rStaRecOfClientList,
						struct STA_RECORD, rLinkEntry);

				if (prCurrStaRec != NULL &&
				    IS_CONNECTION_NSS2(prBssInfo,
				    prCurrStaRec)) {
					ucOpTxNss = 2;
				} else
					ucOpTxNss = 1;

				ucOpRxNss = prBssInfo->ucOpRxNss;
			} else if (prBssInfo->prStaRecOfAP != NULL &&
				   IS_CONNECTION_NSS2(prBssInfo,
				   prBssInfo->prStaRecOfAP)) {
				ucOpTxNss = 2;
			} else
				ucOpTxNss = 1;
		} else {
			eNetworkType = ENUM_CNM_NETWORK_TYPE_OTHER;
			ucOpTxNss = prBssInfo->ucOpTxNss;
			ucOpRxNss = prBssInfo->ucOpRxNss;
			/* Do not show history information */
			/* if argc is 1 */
			if (i4Argc < 2)
				continue;
		}

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"BSS%u Inuse%u Act%u ConnStat%u",
			ucBssIdx,
			prCnmInfo->ucBssInuse[ucBssIdx],
			prCnmInfo->ucBssActive[ucBssIdx],
			prCnmInfo->ucBssConnectState[ucBssIdx]);

		if (eNetworkType == ENUM_CNM_NETWORK_TYPE_P2P_GO)
			fgIsApMode = IS_BSS_AP(prGlueInfo->prAdapter,
					       prBssInfo);

		switch (eNetworkType) {
		case ENUM_CNM_NETWORK_TYPE_OTHER:
			i4BytesWritten +=
			    kalSnprintf(pcCommand + i4BytesWritten,
			    i4TotalLen - i4BytesWritten, " [NetType Other]");
			break;
		case ENUM_CNM_NETWORK_TYPE_AIS:
			i4BytesWritten +=
			    kalSnprintf(pcCommand + i4BytesWritten,
			    i4TotalLen - i4BytesWritten, " [NetType STA]");
			break;
		case ENUM_CNM_NETWORK_TYPE_P2P_GC:
			i4BytesWritten +=
			    kalSnprintf(pcCommand + i4BytesWritten,
			    i4TotalLen - i4BytesWritten, " [NetType GC]");
			break;
		case ENUM_CNM_NETWORK_TYPE_P2P_GO:
			if (fgIsApMode) {
				i4BytesWritten +=
				    kalSnprintf(pcCommand + i4BytesWritten,
				    i4TotalLen - i4BytesWritten,
				    " [NetType SAP]");
			} else {
				i4BytesWritten +=
				    kalSnprintf(pcCommand + i4BytesWritten,
				    i4TotalLen - i4BytesWritten,
				    " [NetType GO]");
			}
			break;
		case ENUM_CNM_NETWORK_TYPE_NAN:
			i4BytesWritten +=
			    kalSnprintf(pcCommand + i4BytesWritten,
			    i4TotalLen - i4BytesWritten, " [NetType NAN]");
			break;
		default:
			break;
		}

		switch (prBssInfo->eBand) {
		case BAND_2G4:
			i4BytesWritten +=
			    kalSnprintf(pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten,
					"[2G]");
			break;
		case BAND_5G:
			i4BytesWritten +=
			    kalSnprintf(pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten,
					"[5G]");
			break;
#if (CFG_SUPPORT_WIFI_6G == 1)
		case BAND_6G:
			i4BytesWritten +=
			    kalSnprintf(pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten,
					"[6G]");
			break;
#endif
		default:
			break;
		}

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"[CH%3u][Band%u][BW%s][WMM%u][TxNSS%u][RxNss%u]",
			prCnmInfo->ucBssCh[ucBssIdx],
			prCnmInfo->ucBssDBDCBand[ucBssIdx],
			bssOpBw2Str(prBssInfo),
			prBssInfo->ucWmmQueSet,
#ifdef CFG_SUPPORT_UNIFIED_COMMAND
			prCnmInfo->ucBssOpTxNss[ucBssIdx],
			prCnmInfo->ucBssOpRxNss[ucBssIdx]);
#else
			ucOpTxNss,
			ucOpRxNss);
#endif

#if (CFG_SUPPORT_802_11BE_MLO == 1)
		if (eNetworkType == ENUM_CNM_NETWORK_TYPE_AIS &&
			prBssInfo->prStaRecOfAP) {
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"[MLD Group %d][#%d MLO LinkId %d][LINK_STATE %s]",
				prBssInfo->ucGroupMldId,
				prCnmInfo->ucBssLinkIdx[ucBssIdx],
				prBssInfo->ucLinkId,
				cnmStaRecIsActive(prGlueInfo->prAdapter,
				prBssInfo->prStaRecOfAP) ?
				"ACTIVE" : "INACTIVE");
		} else {
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"[MLD Group %d][#%d MLO LinkId %d][LINK_STATE ACTIVE]",
				prBssInfo->ucGroupMldId,
				prCnmInfo->ucBssLinkIdx[ucBssIdx],
				prBssInfo->ucLinkId);
		}
#endif

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\n");

		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "[OMAC_ADDR "MACSTR"]\n",
			MAC2STR(prBssInfo->aucOwnMacAddr));
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "[BSSID "MACSTR"]\n\n",
			MAC2STR(prBssInfo->aucBSSID));
	}

	kalMemFree(prCnmInfo, VIR_MEM_TYPE, sizeof(struct PARAM_GET_CNM_T));
	return i4BytesWritten;
}				/* priv_driver_get_sw_ctrl */

int priv_driver_get_ais(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
#define MAX_BSS_DUMP_NUM 20
	struct ADAPTER *prAdapter = NULL;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct AIS_FSM_INFO *prAisFsmInfo;
	struct BSS_INFO *prAisBssInfo;
	struct BSS_DESC *aprBssDesc2G[MAX_BSS_DUMP_NUM] = {0};
	struct BSS_DESC *aprBssDesc5G[MAX_BSS_DUMP_NUM] = {0};
#if (CFG_SUPPORT_WIFI_6G == 1)
	struct BSS_DESC *aprBssDesc6G[MAX_BSS_DUMP_NUM] = {0};
	uint16_t u2Bss6GNum = 0;
#endif
	struct BSS_DESC *prBssDesc = NULL;
	struct LINK *prBSSDescList;
#if (CFG_SUPPORT_802_11BE_MLO == 1)
	struct MLD_BSS_INFO *prMldBssInfo;
	struct MLD_STA_RECORD *prMldStarec;
	uint8_t j;
#endif
	OS_SYSTIME rCurrTime;
	uint16_t u2ApNum = 0;
	uint16_t u2Bss2GNum = 0, u2Bss5GNum = 0;
	int32_t i4Argc = 0, i4BytesWritten = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t ucBssIndex, i, fgFoundMldAp = FALSE;
#if (CFG_SUPPORT_TRAFFIC_IDENTIFIER == 1)
	enum ENUM_TRAFFIC_CATEGORY eTrafficCategory;
	const char * const apucTiCategory[UNI_EVENT_TRAFFIC_CATEGORY_NUM] = {
		"OTHERS",
		"CALL",
		"GAME",
		"LIVE_STREAM",
	};
#endif /* CFG_SUPPORT_TRAFFIC_IDENTIFIER */

	if (!prNetDev) {
		DBGLOG(NAN, ERROR, "prNetDev error!\n");
		return -1;
	}

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **)netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	if (!prAdapter) {
		DBGLOG(REQ, ERROR, "prAdapter error\n");
		return -1;
	}

	ucBssIndex = wlanGetBssIdx(prNetDev);
	prAisFsmInfo = aisGetAisFsmInfo(prAdapter, ucBssIndex);
	prAisBssInfo = aisGetAisBssInfo(prAdapter, ucBssIndex);
	prBSSDescList =	&prAdapter->rWifiVar.rScanInfo.rBSSDescList;

	if (!prAisBssInfo || !prAisFsmInfo) {
		DBGLOG(REQ, ERROR, "prAisBssInfo or prAisFsmInfo error\n");
		return -1;
	}

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"\n[CONFIG]\n");

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"AisConnTrialLimit:%d\nAisBssTrialLimit:%d\n",
		prAdapter->rWifiVar.ucAisConnTrialLimit,
		prAdapter->rWifiVar.ucAisBssTrialLimit);

#if (CFG_SUPPORT_802_11BE_MLO == 1)
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"AisMldTrialLimit:%d\nMldLinkMax:%d\nStaMldLinkMax:%d\n",
		prAdapter->rWifiVar.ucAisMldTrialLimit,
		prAdapter->rWifiVar.ucMldLinkMax,
		prAdapter->rWifiVar.ucStaMldLinkMax);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"EnableMlo:%d\nEnableMlc:%d (Cap=0x%x)\nNonApMldEML:%d (Cap=0x%x)\n(E)mlsrLinkWeight:(%d)%d\n",
		prAdapter->rWifiVar.ucEnableMlo,
		prAdapter->rWifiVar.fgMlcSupport,
		prAdapter->rWifiVar.ucMlcSupportCap,
		prAdapter->rWifiVar.ucNonApMldEMLSupport,
		prAdapter->rWifiVar.u2NonApMldEMLCap,
		prAdapter->rWifiVar.ucEmlsrLinkWeight,
		prAdapter->rWifiVar.ucMlsrLinkWeight);
#endif

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"\n[CONNECTION]\n");

	if (prAisBssInfo->eConnectionState == MEDIA_STATE_CONNECTED) {
		if (prAisFsmInfo->ucIsStaRoaming) {
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				"STATE=ROAMING\n");
		} else {
			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				"STATE=CONNECTED\nSSID=%s\nBSSID="MACSTR"\n",
				prAisBssInfo->aucSSID,
				MAC2STR(prAisBssInfo->aucBSSID));
		}
	} else {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"STATE=%s\n",
			aisFsmIsInProcessPostpone(prAdapter, ucBssIndex) ?
			"BTO" : "DISCONNECTED");
	}

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"MAC_ADDR="MACSTR"\n",
		MAC2STR(prAisBssInfo->aucOwnMacAddr));

#if (CFG_SUPPORT_TRAFFIC_IDENTIFIER == 1)
	eTrafficCategory = nicTiGetTrafficCategory(prAdapter,
						   prAisFsmInfo->prTiAgent, 0);
	if (eTrafficCategory < TRAFFIC_CATEGORY_NUM) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"TI:%s\n\n",
			apucTiCategory[eTrafficCategory]);
	}
#endif /* CFG_SUPPORT_TRAFFIC_IDENTIFIER */

	/* ais bssinfo */
	for (i = 0; i < MLD_LINK_MAX; i++) {
		struct BSS_INFO *prBssInfo =
			aisGetLinkBssInfo(prAisFsmInfo, i);

		if (!prBssInfo)
			break;

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"#%d BSS=%d:\n",
			i, prBssInfo->ucBssIndex);

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"\tBAND=%s CHNL=%u BW=%s RSSI=LQ:%d/SCN:%d OMAC="
			MACSTR"\n",
			apucBandStr[prBssInfo->eBand],
			prBssInfo->ucPrimaryChannel,
			bssOpBw2Str(prBssInfo),
			prAdapter->rLinkQuality.rLq[
				prBssInfo->ucBssIndex].cRssi,
			aisGetTargetRssi(prAdapter, prBssInfo->ucBssIndex),
			MAC2STR(prBssInfo->aucOwnMacAddr));

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			 "\tOM_IDX=%u HW_BAND=%u BMC=%u WMM=%u VHT(W=%u %s/S1=%u/S2=%u) NAF=%s\n",
			prBssInfo->ucOwnMacIndex,
			prBssInfo->eHwBandIdx,
			prBssInfo->ucBMCWlanIndex,
			prBssInfo->ucWmmQueSet,
			prBssInfo->ucVhtChannelWidth,
			apucVhtOpBw[prBssInfo->ucVhtChannelWidth],
			prBssInfo->ucVhtChannelFrequencyS1,
			prBssInfo->ucVhtChannelFrequencyS2,
			prBssInfo->fgIsNetAbsent ? "ABSENT" : "PRESENT");

#if (CFG_SUPPORT_802_11BE_MLO == 1)
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"\tLINK_ID=%u OWN_MLD_ID=%u\n",
			prBssInfo->ucLinkId,
			prBssInfo->ucOwnMldId);
#endif

#if (CFG_SUPPORT_MSR == 1)
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"\tZH=%d,"MACSTR"\n",
			prBssInfo->ucZhOwnMacIndex,
			MAC2STR(prBssInfo->aucZhCoBSSID));
#endif /* CFG_SUPPORT_MSR */
	}

	for (i = 0; i < MLD_LINK_MAX; i++) {
		struct STA_RECORD *prStaRec =
			aisGetLinkStaRec(prAisFsmInfo, i);

		if (!prStaRec)
			break;

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"#%d STA=%d:\n",
			i, prStaRec->ucIndex);

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"\tWIDX=%d BSS_IDX=%d MAC="MACSTR"\n",
			prStaRec->ucWlanIndex,
			prStaRec->ucBssIndex,
			MAC2STR(prStaRec->aucMacAddr));

#if (CFG_SUPPORT_802_11BE_MLO == 1)
		i4BytesWritten += kalSnprintf(
			pcCommand + i4BytesWritten, i4TotalLen - i4BytesWritten,
			"\tLINK_ID=%u TID_BMAP=UL:0x%x/DL:0x%x AP_RM:%d LINK_STATE=%s\n",
			prStaRec->ucLinkId,
			prStaRec->ucULTidBitmap,
			prStaRec->ucDLTidBitmap,
			prStaRec->fgApRemoval,
			cnmStaRecIsActive(prAdapter, prStaRec) ?
			"ACTIVE" : "INACTIVE");
#endif
	}

#if (CFG_SUPPORT_802_11BE_MLO == 1)
	prMldBssInfo = aisGetMldBssInfo(prAdapter, ucBssIndex);
	prMldStarec = aisGetMldStaRec(prAdapter, ucBssIndex);
	if (!prMldBssInfo || !prMldStarec)
		goto skip_mld_info;

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"\n[MLD INFO]\n");

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"MLD_ADDR="MACSTR"\n\n",
		prMldBssInfo->aucOwnMldAddr);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"MldBssInfo=%d:\n",
		prMldBssInfo->ucGroupMldId);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"\tOMAC_ID=%u OM_REMAP_ID=%u MAX_SIMU=%u OWN_EML_CAP=0x%x EML_EN=%u\n",
		prMldBssInfo->ucOmacIdx,
		prMldBssInfo->ucOmRemapIdx,
		prMldBssInfo->ucMaxSimuLinks,
		prMldBssInfo->u2EMLCap,
		prMldBssInfo->ucEmlEnabled);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"\tBSS_BMAP=0x%02x HWBN_BMAP=0x%0x2 OWN_MLD_ADDR=" MACSTR "\n",
		prMldBssInfo->ucBssBitmap,
		prMldBssInfo->ucHwBandBitmap,
		MAC2STR(prMldBssInfo->aucOwnMldAddr));

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"MldStaRec=%d:\n",
		prMldStarec->ucIdx);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"\tPRI=%d SEC=%d SETUP=%d PEER_MLD="MACSTR" TYPE=%d\n",
		prMldStarec->u2PrimaryMldId,
		prMldStarec->u2SecondMldId,
		prMldStarec->u2SetupWlanId,
		MAC2STR(prMldStarec->aucPeerMldAddr),
		prMldStarec->fgMldType);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"\tSTA_BMAP=0x%llx ACT_BMP=0x%llx VALID_LINKS=0x%x EML_CAP=0x%04x STR=0x%02x%04x EML_EN=%u MAX_SIMU=%u\n",
		prMldStarec->u8StaBitmap,
		prMldStarec->u8ActiveStaBitmap,
		mldStarecGetValidLinks(prAdapter, prMldStarec),
		prMldStarec->u2EmlCap,
		*(uint8_t *)(prMldStarec->aucStrBitmap + 2),
		*(uint16_t *)(prMldStarec->aucStrBitmap),
		prMldStarec->ucEmlEnabled,
		prMldStarec->ucMaxSimuLinks);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"RX_PKT_COUNT:\n");

	for (i = 0; i < ARRAY_SIZE(prMldStarec->aucRxPktCnt); i++)
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"\tBAND%d:0x%llx\n",
			i, prMldStarec->aucRxPktCnt[i]);

skip_mld_info:
#endif

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten, "\n[ESS]\n");

	LINK_FOR_EACH_ENTRY(prBssDesc, prBSSDescList, rLinkEntry,
		struct BSS_DESC) {
		struct BSS_DESC **aprBssDesc = NULL;
		uint16_t *pu2BssNum = NULL;

		if (prBssDesc->ucChannelNum > 233)
			continue;

		if (!EQUAL_SSID(prAisBssInfo->aucSSID,
			prAisBssInfo->ucSSIDLen,
			prBssDesc->aucSSID, prBssDesc->ucSSIDLen) ||
			prBssDesc->eBSSType != BSS_TYPE_INFRASTRUCTURE)
			continue;

		u2ApNum++;

		if (prBssDesc->eBand == BAND_2G4 &&
		    u2Bss2GNum < MAX_BSS_DUMP_NUM) {
			pu2BssNum = &u2Bss2GNum;
			aprBssDesc = aprBssDesc2G;
		}
		if (prBssDesc->eBand == BAND_5G &&
		    u2Bss5GNum < MAX_BSS_DUMP_NUM) {
			pu2BssNum = &u2Bss5GNum;
			aprBssDesc = aprBssDesc5G;
		}

#if (CFG_SUPPORT_WIFI_6G == 1)
		if (prBssDesc->eBand == BAND_6G &&
		    u2Bss6GNum < MAX_BSS_DUMP_NUM) {
			pu2BssNum = &u2Bss6GNum;
			aprBssDesc = aprBssDesc6G;
		}
#endif

#if (CFG_SUPPORT_802_11BE_MLO == 1)
		if (prBssDesc->rMlInfo.fgValid)
			fgFoundMldAp = TRUE;
#endif

		if (!pu2BssNum || !aprBssDesc)
			continue;

		for (i = *pu2BssNum; i > 0; i--) {
			if (prBssDesc->ucRCPI < aprBssDesc[i - 1]->ucRCPI)
				break;

			aprBssDesc[i] = aprBssDesc[i - 1];
		}

		aprBssDesc[i] = prBssDesc;
		(*pu2BssNum)++;
	}

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		"BSS_NUM=%d\n", u2ApNum);

	GET_CURRENT_SYSTIME(&rCurrTime);

#if (CFG_SUPPORT_802_11BE_MLO == 1)
	if (fgFoundMldAp)
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"\nBSSID / Freq / RSSI / Age / LinkId / MLD_ADDR\n");

	/* 2+5, 2+6, 2+5+6, 2+5+5, 2+6+6 */
	for (i = 0; i < u2Bss2GNum; i++) {
		uint8_t *pucMldAddr;

		prBssDesc = aprBssDesc2G[i];
		if (!prBssDesc || !prBssDesc->rMlInfo.fgValid)
			continue;
		aprBssDesc2G[i] = NULL;
		pucMldAddr = prBssDesc->rMlInfo.aucMldAddr;

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			""MACSTR"%s\t%d\t%d\t%ds\t%d\tMLD["MACSTR"]\n",
			MAC2STR(prBssDesc->aucBSSID),
			IS_AIS_CONN_BSSDESC(prAisFsmInfo, prBssDesc) ? "*" : "",
			nicChannelNum2Freq(prBssDesc->ucChannelNum,
				   prBssDesc->eBand) / 1000,
			RCPI_TO_dBm(prBssDesc->ucRCPI),
			SYSTIME_TO_SEC(rCurrTime - prBssDesc->rUpdateTime),
			prBssDesc->rMlInfo.ucLinkId,
			MAC2STR(prBssDesc->rMlInfo.aucMldAddr));

		for (j = 0; j < u2Bss5GNum; j++) {
			prBssDesc = aprBssDesc5G[j];
			if (!prBssDesc || !prBssDesc->rMlInfo.fgValid ||
			    UNEQUAL_MAC_ADDR(prBssDesc->rMlInfo.aucMldAddr,
					     pucMldAddr))
				continue;
			aprBssDesc5G[j] = NULL;

			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				""MACSTR"%s\t%d\t%d\t%ds\t%d\n",
				MAC2STR(prBssDesc->aucBSSID),
				IS_AIS_CONN_BSSDESC(prAisFsmInfo, prBssDesc) ?
				"*" : "",
				nicChannelNum2Freq(prBssDesc->ucChannelNum,
					   prBssDesc->eBand) / 1000,
				RCPI_TO_dBm(prBssDesc->ucRCPI),
				SYSTIME_TO_SEC(rCurrTime -
					prBssDesc->rUpdateTime),
				prBssDesc->rMlInfo.ucLinkId);
		}

#if (CFG_SUPPORT_WIFI_6G == 1)
		for (j = 0; j < u2Bss6GNum; j++) {
			prBssDesc = aprBssDesc6G[j];
			if (!prBssDesc || !prBssDesc->rMlInfo.fgValid ||
			    UNEQUAL_MAC_ADDR(prBssDesc->rMlInfo.aucMldAddr,
					     pucMldAddr))
				continue;
			aprBssDesc6G[j] = NULL;

			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				""MACSTR"%s\t%d\t%d\t%ds\t%d\n",
				MAC2STR(prBssDesc->aucBSSID),
				IS_AIS_CONN_BSSDESC(prAisFsmInfo, prBssDesc) ?
				"*" : "",
				nicChannelNum2Freq(prBssDesc->ucChannelNum,
					   prBssDesc->eBand) / 1000,
				RCPI_TO_dBm(prBssDesc->ucRCPI),
				SYSTIME_TO_SEC(rCurrTime -
					prBssDesc->rUpdateTime),
				prBssDesc->rMlInfo.ucLinkId);
		}
#endif

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten, "--\n");
	}

	/* 5+5, 5+6 */
	for (i = 0; i < u2Bss5GNum; i++) {
		uint8_t *pucMldAddr;

		prBssDesc = aprBssDesc5G[i];
		if (!prBssDesc || !prBssDesc->rMlInfo.fgValid)
			continue;
		aprBssDesc5G[i] = NULL;
		pucMldAddr = prBssDesc->rMlInfo.aucMldAddr;

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			""MACSTR"%s\t%d\t%d\t%ds\t%d\tMLD["MACSTR"]\n",
			MAC2STR(prBssDesc->aucBSSID),
			IS_AIS_CONN_BSSDESC(prAisFsmInfo, prBssDesc) ? "*" : "",
			nicChannelNum2Freq(prBssDesc->ucChannelNum,
				   prBssDesc->eBand) / 1000,
			RCPI_TO_dBm(prBssDesc->ucRCPI),
			SYSTIME_TO_SEC(rCurrTime - prBssDesc->rUpdateTime),
			prBssDesc->rMlInfo.ucLinkId,
			MAC2STR(prBssDesc->rMlInfo.aucMldAddr));

		for (j = 0; j < u2Bss5GNum; j++) {
			prBssDesc = aprBssDesc5G[j];
			if (!prBssDesc || !prBssDesc->rMlInfo.fgValid ||
			    UNEQUAL_MAC_ADDR(prBssDesc->rMlInfo.aucMldAddr,
					     pucMldAddr))
				continue;
			aprBssDesc5G[j] = NULL;

			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				""MACSTR"%s\t%d\t%d\t%ds\t%d\n",
				MAC2STR(prBssDesc->aucBSSID),
				IS_AIS_CONN_BSSDESC(prAisFsmInfo, prBssDesc) ?
				"*" : "",
				nicChannelNum2Freq(prBssDesc->ucChannelNum,
					   prBssDesc->eBand) / 1000,
				RCPI_TO_dBm(prBssDesc->ucRCPI),
				SYSTIME_TO_SEC(rCurrTime -
					prBssDesc->rUpdateTime),
				prBssDesc->rMlInfo.ucLinkId);
		}

#if (CFG_SUPPORT_WIFI_6G == 1)
		for (j = 0; j < u2Bss6GNum; j++) {
			prBssDesc = aprBssDesc6G[j];
			if (!prBssDesc || !prBssDesc->rMlInfo.fgValid ||
			    UNEQUAL_MAC_ADDR(prBssDesc->rMlInfo.aucMldAddr,
					     pucMldAddr))
				continue;
			aprBssDesc6G[j] = NULL;

			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				""MACSTR"%s\t%d\t%d\t%ds\t%d\n",
				MAC2STR(prBssDesc->aucBSSID),
				IS_AIS_CONN_BSSDESC(prAisFsmInfo, prBssDesc) ?
				"*" : "",
				nicChannelNum2Freq(prBssDesc->ucChannelNum,
					   prBssDesc->eBand) / 1000,
				RCPI_TO_dBm(prBssDesc->ucRCPI),
				SYSTIME_TO_SEC(rCurrTime -
					prBssDesc->rUpdateTime),
				prBssDesc->rMlInfo.ucLinkId);
		}
#endif

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten, "--\n");
	}

#if (CFG_SUPPORT_WIFI_6G == 1)
	/* 6+6 */
	for (i = 0; i < u2Bss6GNum; i++) {
		uint8_t *pucMldAddr;

		prBssDesc = aprBssDesc6G[i];
		if (!prBssDesc || !prBssDesc->rMlInfo.fgValid)
			continue;
		aprBssDesc6G[i] = NULL;
		pucMldAddr = prBssDesc->rMlInfo.aucMldAddr;

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			""MACSTR"%s\t%d\t%d\t%ds\t%d\tMLD["MACSTR"]\n",
			MAC2STR(prBssDesc->aucBSSID),
			IS_AIS_CONN_BSSDESC(prAisFsmInfo, prBssDesc) ? "*" : "",
			nicChannelNum2Freq(prBssDesc->ucChannelNum,
				   prBssDesc->eBand) / 1000,
			RCPI_TO_dBm(prBssDesc->ucRCPI),
			SYSTIME_TO_SEC(rCurrTime - prBssDesc->rUpdateTime),
			prBssDesc->rMlInfo.ucLinkId,
			MAC2STR(prBssDesc->rMlInfo.aucMldAddr));

		for (j = 0; j < u2Bss6GNum; j++) {
			prBssDesc = aprBssDesc6G[j];
			if (!prBssDesc || !prBssDesc->rMlInfo.fgValid ||
			    UNEQUAL_MAC_ADDR(prBssDesc->rMlInfo.aucMldAddr,
					     pucMldAddr))
				continue;
			aprBssDesc6G[j] = NULL;

			LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
				""MACSTR"%s\t%d\t%d\t%ds\t%d\n",
				MAC2STR(prBssDesc->aucBSSID),
				IS_AIS_CONN_BSSDESC(prAisFsmInfo, prBssDesc) ?
				"*" : "",
				nicChannelNum2Freq(prBssDesc->ucChannelNum,
					   prBssDesc->eBand) / 1000,
				RCPI_TO_dBm(prBssDesc->ucRCPI),
				SYSTIME_TO_SEC(rCurrTime -
					prBssDesc->rUpdateTime),
				prBssDesc->rMlInfo.ucLinkId);
		}

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten, "--\n");
	}
#endif
#endif /* CFG_SUPPORT_802_11BE_MLO */

	if (!fgFoundMldAp)
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"\nBSSID / Freq / RSSI / Age\n");

	/* 2 */
	for (i = 0; i < u2Bss2GNum; i++) {
		prBssDesc = aprBssDesc2G[i];
		if (!prBssDesc)
			continue;
		aprBssDesc2G[i] = NULL;

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			""MACSTR"%s\t%d\t%d\t%ds\n",
			MAC2STR(prBssDesc->aucBSSID),
			IS_AIS_CONN_BSSDESC(prAisFsmInfo, prBssDesc) ? "*" : "",
			nicChannelNum2Freq(prBssDesc->ucChannelNum,
				   prBssDesc->eBand) / 1000,
			RCPI_TO_dBm(prBssDesc->ucRCPI),
			SYSTIME_TO_SEC(rCurrTime - prBssDesc->rUpdateTime));
	}

	/* 5 */
	for (i = 0; i < u2Bss5GNum; i++) {
		prBssDesc = aprBssDesc5G[i];
		if (!prBssDesc)
			continue;
		aprBssDesc5G[i] = NULL;

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			""MACSTR"%s\t%d\t%d\t%ds\n",
			MAC2STR(prBssDesc->aucBSSID),
			IS_AIS_CONN_BSSDESC(prAisFsmInfo, prBssDesc) ? "*" : "",
			nicChannelNum2Freq(prBssDesc->ucChannelNum,
				   prBssDesc->eBand) / 1000,
			RCPI_TO_dBm(prBssDesc->ucRCPI),
			SYSTIME_TO_SEC(rCurrTime - prBssDesc->rUpdateTime));
	}

#if (CFG_SUPPORT_WIFI_6G == 1)
	/* 6 */
	for (i = 0; i < u2Bss6GNum; i++) {
		prBssDesc = aprBssDesc6G[i];
		if (!prBssDesc)
			continue;
		aprBssDesc6G[i] = NULL;

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			""MACSTR"%s\t%d\t%d\t%ds\n",
			MAC2STR(prBssDesc->aucBSSID),
			IS_AIS_CONN_BSSDESC(prAisFsmInfo, prBssDesc) ? "*" : "",
			nicChannelNum2Freq(prBssDesc->ucChannelNum,
				   prBssDesc->eBand) / 1000,
			RCPI_TO_dBm(prBssDesc->ucRCPI),
			SYSTIME_TO_SEC(rCurrTime - prBssDesc->rUpdateTime));
	}
#endif

	return i4BytesWritten;
} /* priv_driver_get_ais */

int priv_driver_get_ch_rank_list(struct net_device *prNetDev,
					char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t i4BytesWritten = 0;
	struct PARAM_GET_CHN_INFO *prChnLoadInfo = NULL;
	struct RF_CHANNEL_INFO aucChannelList[MAX_PER_BAND_CHN_NUM];
	uint8_t i = 0, ucBandIdx = 0, ucChnIdx = 0, ucNumOfChannel = 0;

	ASSERT(prNetDev);
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prChnLoadInfo = &(prGlueInfo->prAdapter->rWifiVar.rChnLoadInfo);
	kalMemZero(pcCommand, i4TotalLen);
	kalMemZero(aucChannelList, sizeof(aucChannelList));

	for (ucBandIdx = BAND_2G4; ucBandIdx < BAND_NUM; ucBandIdx++) {
		rlmDomainGetChnlList(prGlueInfo->prAdapter, ucBandIdx,
			TRUE, MAX_PER_BAND_CHN_NUM,
			&ucNumOfChannel, aucChannelList);

		for (i = 0; i < ucNumOfChannel; i++) {
			ucChnIdx = wlanGetChannelIndex(
				aucChannelList[i].eBand,
				aucChannelList[i].ucChannelNum);

			pcCommand[i4BytesWritten++] =
				prChnLoadInfo->rChnRankList[ucChnIdx].ucChannel;

			DBGLOG(SCN, TRACE, "band %u, ch %u, dirtiness %d\n",
				prChnLoadInfo->rChnRankList[ucChnIdx].eBand,
				prChnLoadInfo->rChnRankList[ucChnIdx].ucChannel,
				prChnLoadInfo->rChnRankList[ucChnIdx]
					.u4Dirtiness);
		}
	}

	return i4BytesWritten;
}

int priv_driver_get_ch_dirtiness(struct net_device *prNetDev,
					char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t i4BytesWritten = 0, u4Offset = 0;
	struct PARAM_GET_CHN_INFO *prChnLoadInfo = NULL;
	struct RF_CHANNEL_INFO aucChannelList[MAX_PER_BAND_CHN_NUM];
	uint8_t i = 0, ucBandIdx = 0, ucChnIdx = 0, ucNumOfChannel = 0;

	ASSERT(prNetDev);
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prChnLoadInfo = &(prGlueInfo->prAdapter->rWifiVar.rChnLoadInfo);
	kalMemZero(pcCommand, i4TotalLen);
	kalMemZero(aucChannelList, sizeof(aucChannelList));

	for (ucBandIdx = BAND_2G4; ucBandIdx < BAND_NUM; ucBandIdx++) {
		rlmDomainGetChnlList(prGlueInfo->prAdapter, ucBandIdx,
			TRUE, MAX_PER_BAND_CHN_NUM,
			&ucNumOfChannel, aucChannelList);

		for (i = 0; i < ucNumOfChannel; i++) {
			ucChnIdx = wlanGetChannelIndex(
				aucChannelList[i].eBand,
				aucChannelList[i].ucChannelNum);

			u4Offset = kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\nband %u ch %03u -> dirtiness %u",
				prChnLoadInfo->rChnRankList[ucChnIdx].eBand,
				prChnLoadInfo->rChnRankList[ucChnIdx].ucChannel,
				prChnLoadInfo->rChnRankList[ucChnIdx]
					.u4Dirtiness);

			i4BytesWritten += u4Offset;
		}
	}

	return i4BytesWritten;
}

int priv_driver_efuse_ops(struct net_device *prNetDev,
				 char *pcCommand, int i4TotalLen)
{
	enum EFUSE_OP_MODE {
		EFUSE_READ,
		EFUSE_WRITE,
		EFUSE_FREE,
		EFUSE_INVALID,
	};
	uint8_t ucOpMode = EFUSE_INVALID;
	uint8_t ucOpChar;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret;
	int32_t i4Parameter = 0;
	uint32_t u4Efuse_addr = 0;
	uint8_t ucEfuse_value = 0;
	uint32_t u4Offset = 0;
#if  (CFG_EEPROM_PAGE_ACCESS == 1)
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	uint8_t  u4Index = 0;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct PARAM_CUSTOM_ACCESS_EFUSE rAccessEfuseInfo;
#endif
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	/* Sanity check */
	if (i4Argc < 2)
		goto efuse_op_invalid;

	ucOpChar = (uint8_t)apcArgv[1][0];
	if ((i4Argc == 3) && (ucOpChar == 'r' || ucOpChar == 'R'))
		ucOpMode = EFUSE_READ;
	else if ((i4Argc == 4) && (ucOpChar == 'w' || ucOpChar == 'W'))
		ucOpMode = EFUSE_WRITE;
	else if ((ucOpChar == 'f' || ucOpChar == 'F'))
		ucOpMode = EFUSE_FREE;

	/* Print out help if input format is wrong */
	if (ucOpMode == EFUSE_INVALID)
		goto efuse_op_invalid;

	/* convert address */
	if (ucOpMode == EFUSE_READ || ucOpMode == EFUSE_WRITE) {
		u4Ret = kalkStrtos32(apcArgv[2], 16, &i4Parameter);
		u4Efuse_addr = (uint32_t)i4Parameter;
	}

	/* convert value */
	if (ucOpMode == EFUSE_WRITE) {
		u4Ret = kalkStrtos32(apcArgv[3], 16, &i4Parameter);
		ucEfuse_value = (uint8_t)i4Parameter;
	}

	/* Start operation */
#if  (CFG_EEPROM_PAGE_ACCESS == 1)
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (prGlueInfo == NULL || !prGlueInfo->prAdapter) {
		DBGLOG(REQ, ERROR, "prGlueInfo is null\n");
		goto efuse_op_invalid;
	}

	if (prGlueInfo->prAdapter->chip_info &&
	    !prGlueInfo->prAdapter->chip_info->is_support_efuse) {
		u4Offset += kalSnprintf(pcCommand + u4Offset,
				     i4TotalLen - u4Offset,
				     "efuse ops is invalid\n");
		return (int32_t)u4Offset;
	}

	kalMemSet(&rAccessEfuseInfo, 0,
		  sizeof(struct PARAM_CUSTOM_ACCESS_EFUSE));
	rAccessEfuseInfo.u4Address = (u4Efuse_addr / EFUSE_BLOCK_SIZE)
				     * EFUSE_BLOCK_SIZE;

	u4Index = u4Efuse_addr % EFUSE_BLOCK_SIZE;

	if (ucOpMode == EFUSE_READ) {
		rStatus = kalIoctl(prGlueInfo,
				   wlanoidQueryProcessAccessEfuseRead,
				   &rAccessEfuseInfo,
				   sizeof(struct PARAM_CUSTOM_ACCESS_EFUSE),
				   &u4BufLen);

		if (rStatus == WLAN_STATUS_SUCCESS) {
#ifdef CFG_SUPPORT_UNIFIED_COMMAND
			u4Offset += kalSnprintf(pcCommand + u4Offset,
			     i4TotalLen - u4Offset,
			     "Read success 0x%X = 0x%X\n", u4Efuse_addr,
			     rAccessEfuseInfo.aucData[u4Index]);
#else
			u4Offset += kalSnprintf(pcCommand + u4Offset,
			     i4TotalLen - u4Offset,
			     "Read success 0x%X = 0x%X\n", u4Efuse_addr,
			     prGlueInfo->prAdapter->aucEepromVaule[u4Index]);
#endif
		}
	} else if (ucOpMode == EFUSE_WRITE) {

#ifdef CFG_SUPPORT_UNIFIED_COMMAND
		/* update write buffer first */
		rStatus = kalIoctl(prGlueInfo,
				   wlanoidQueryProcessAccessEfuseRead,
				   &rAccessEfuseInfo,
				   sizeof(struct PARAM_CUSTOM_ACCESS_EFUSE),
				   &u4BufLen);
		if (rStatus != WLAN_STATUS_SUCCESS)
			goto efuse_op_invalid;


		rAccessEfuseInfo.aucData[u4Index] = ucEfuse_value;
#else
		prGlueInfo->prAdapter->aucEepromVaule[u4Index] = ucEfuse_value;

		kalMemCopy(rAccessEfuseInfo.aucData,
			   prGlueInfo->prAdapter->aucEepromVaule, 16);
#endif

		rStatus = kalIoctl(prGlueInfo,
				   wlanoidQueryProcessAccessEfuseWrite,
				   &rAccessEfuseInfo,
				   sizeof(struct PARAM_CUSTOM_ACCESS_EFUSE),
				   &u4BufLen);
		if (rStatus == WLAN_STATUS_SUCCESS) {
			u4Offset += kalSnprintf(pcCommand + u4Offset,
					     i4TotalLen - u4Offset,
					     "Write success 0x%X = 0x%X\n",
					     u4Efuse_addr, ucEfuse_value);
		}
	} else if (ucOpMode == EFUSE_FREE) {
		struct PARAM_CUSTOM_EFUSE_FREE_BLOCK rEfuseFreeBlock = {};

		if (prGlueInfo->prAdapter->fgIsSupportGetFreeEfuseBlockCount
		    == FALSE) {
			u4Offset += kalSnprintf(pcCommand + u4Offset,
					     i4TotalLen - u4Offset,
					     "Cannot read free block size\n");
			return (int32_t)u4Offset;
		}
		rStatus = kalIoctl(prGlueInfo, wlanoidQueryEfuseFreeBlock,
				   &rEfuseFreeBlock,
				   sizeof(struct PARAM_CUSTOM_EFUSE_FREE_BLOCK),
				   &u4BufLen);
		if (rStatus == WLAN_STATUS_SUCCESS) {
			u4Offset += kalSnprintf(pcCommand + u4Offset,
				     i4TotalLen - u4Offset,
				     "Free block size 0x%X, Total block 0x%X\n",
				     rEfuseFreeBlock.ucGetFreeBlock,
				     rEfuseFreeBlock.ucGetTotalBlock);
		}
	}
#else
	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
					"efuse ops is invalid\n");
#endif

	return (int32_t)u4Offset;

efuse_op_invalid:

#if CFG_SUPPORT_TPENHANCE_MODE
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
#endif /* CFG_SUPPORT_TPENHANCE_MODE */

	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"\nHelp menu\n");
	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"\tRead:\t\"efuse read addr_hex\"\n");
	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"\tWrite:\t\"efuse write addr_hex val_hex\"\n");
	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"\tFree Blocks:\t\"efuse free\"\n");
	return (int32_t)u4Offset;
}

#if defined(_HIF_SDIO) && (MTK_WCN_HIF_SDIO == 0)
int priv_driver_cccr_ops(struct net_device *prNetDev,
				 char *pcCommand, int i4TotalLen)
{
	enum CCCR_OP_MODE {
		CCCR_READ,
		CCCR_WRITE,
		CCCR_FREE,
		CCCR_INVALID,
	};
	uint8_t ucOpMode = CCCR_INVALID;
	uint8_t ucOpChar;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Ret;
	int32_t i4Parameter;
	uint32_t u4CCCR_addr = 0;
	uint8_t ucCCCR_value = 0;

	int32_t rStatus = 0;
	uint32_t u4Offset = 0;
	struct GLUE_INFO *prGlueInfo = NULL;

	struct sdio_func *func;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	ASSERT(prGlueInfo);

	if (!IS_SDIO_INF(prGlueInfo)) {
		u4Offset += kalSnprintf(pcCommand + u4Offset,
				     i4TotalLen - u4Offset,
				     "Not SDIO bus(%d)\n",
				     prGlueInfo->u4InfType);
		return (int32_t)u4Offset;
	}

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	/* Sanity check */
	if (i4Argc < 2)
		goto cccr_op_invalid;

	ucOpChar = (uint8_t)apcArgv[1][0];
	if ((i4Argc == 3) && (ucOpChar == 'r' || ucOpChar == 'R'))
		ucOpMode = CCCR_READ;
	else if ((i4Argc == 4) && (ucOpChar == 'w' || ucOpChar == 'W'))
		ucOpMode = CCCR_WRITE;

	/* Print out help if input format is wrong */
	if (ucOpMode == CCCR_INVALID)
		goto cccr_op_invalid;

	/* convert address */
	if (ucOpMode == CCCR_READ || ucOpMode == CCCR_WRITE) {
		i4Ret = kalkStrtos32(apcArgv[2], 16, &i4Parameter);
		/* Valid address 0x0~0xFF */
		u4CCCR_addr = (uint32_t)(i4Parameter & 0xFF);
	}

	/* convert value */
	if (ucOpMode == CCCR_WRITE) {
		i4Ret = kalkStrtos32(apcArgv[3], 16, &i4Parameter);
		ucCCCR_value = (uint8_t)i4Parameter;
	}

	/* Set SDIO host reference */
	func = prGlueInfo->rHifInfo.func;

	/* Start operation */
	if (ucOpMode == CCCR_READ) {
		sdio_claim_host(func);
		ucCCCR_value = sdio_f0_readb(func, u4CCCR_addr, &rStatus);
		sdio_release_host(func);

		if (rStatus) /* Fail case */
			u4Offset += kalSnprintf(pcCommand + u4Offset,
					     i4TotalLen - u4Offset,
					     "Read Fail 0x%X (ret=%d)\n",
					     u4CCCR_addr, rStatus);
		else
			u4Offset += kalSnprintf(pcCommand + u4Offset,
					     i4TotalLen - u4Offset,
					     "Read success 0x%X = 0x%X\n",
					     u4CCCR_addr, ucCCCR_value);
	} else if (ucOpMode == CCCR_WRITE) {
		uint32_t quirks_bak;

		sdio_claim_host(func);
		/* Enable capability to write CCCR */
		quirks_bak = func->card->quirks;
		func->card->quirks |= MMC_QUIRK_LENIENT_FN0;
		/* Write CCCR into card */
		sdio_f0_writeb(func, ucCCCR_value, u4CCCR_addr, &rStatus);
		func->card->quirks = quirks_bak;
		sdio_release_host(func);

		if (rStatus) /* Fail case */
			u4Offset += kalSnprintf(pcCommand + u4Offset,
					     i4TotalLen - u4Offset,
					     "Write Fail 0x%X (ret=%d)\n",
					     u4CCCR_addr, rStatus);
		else
			u4Offset += kalSnprintf(pcCommand + u4Offset,
					     i4TotalLen - u4Offset,
					     "Write success 0x%X = 0x%X\n",
					     u4CCCR_addr, ucCCCR_value);
	}

	return (int32_t)u4Offset;

cccr_op_invalid:

	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"\nHelp menu\n");
	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"\tRead:\t\"cccr read addr_hex\"\n");
	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
				"\tWrite:\t\"cccr write addr_hex val_hex\"\n");
	return (int32_t)u4Offset;
}
#endif /* _HIF_SDIO && (MTK_WCN_HIF_SDIO == 0) */

#if CFG_SUPPORT_ADVANCE_CONTROL
int priv_driver_set_noise(struct net_device *prNetDev,
				 char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t u4Ret = 0;
	uint32_t u4Id = CMD_SW_DBGCTL_ADVCTL_SET_ID + 1;
	uint32_t u4Sel = 0;
	struct PARAM_CUSTOM_SW_CTRL_STRUCT rSwCtrlInfo;

	if (prNetDev == NULL ||
		GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	rSwCtrlInfo.u4Id = u4Id;

	if (i4Argc <= 1) {
		DBGLOG(REQ, ERROR, "Argc(%d) ERR: SET_NOISE <Sel>\n", i4Argc);
		return -1;
	}

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Sel);
	if (u4Ret) {
		DBGLOG(REQ, ERROR, "parse u4Sel error u4Ret=%d\n", u4Ret);
		return -1;
	}

	rSwCtrlInfo.u4Data = u4Sel << 30;
	DBGLOG(REQ, LOUD, "u4Sel=%d u4Data=0x%x,\n", u4Sel, rSwCtrlInfo.u4Data);
	rStatus = kalIoctl(prGlueInfo, wlanoidSetSwCtrlWrite, &rSwCtrlInfo,
			   sizeof(rSwCtrlInfo), &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%d)\n", rStatus);
		return -1;
	}

	return i4BytesWritten;

}

int priv_driver_get_noise(struct net_device *prNetDev,
				 char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Id = CMD_SW_DBGCTL_ADVCTL_GET_ID + 1;
	uint32_t u4Offset = 0;
	struct PARAM_CUSTOM_SW_CTRL_STRUCT rSwCtrlInfo;
	int16_t u2Wf0AvgPwr, u2Wf1AvgPwr;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	rSwCtrlInfo.u4Data = 0;
	rSwCtrlInfo.u4Id = u4Id;

	rStatus = kalIoctl(prGlueInfo, wlanoidQuerySwCtrlRead, &rSwCtrlInfo,
			   sizeof(rSwCtrlInfo), &u4BufLen);

	DBGLOG(REQ, LOUD, "rStatus %u\n", rStatus);
	if (rStatus != WLAN_STATUS_SUCCESS)
		return -1;

	u2Wf0AvgPwr = rSwCtrlInfo.u4Data & 0xFFFF;
	u2Wf1AvgPwr = (rSwCtrlInfo.u4Data >> 16) & 0xFFFF;

	u4Offset += kalSnprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
			     "Noise Idle Avg. Power: WF0:%ddB WF1:%ddB\n",
			     u2Wf0AvgPwr, u2Wf1AvgPwr);

	i4BytesWritten = (int32_t)u4Offset;

	return i4BytesWritten;

}				/* priv_driver_get_sw_ctrl */

int priv_driver_set_pop(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t u4Ret = 0;
	uint32_t u4Id = CMD_SW_DBGCTL_ADVCTL_SET_ID + 2;
	uint32_t u4Sel = 0, u4CckTh = 0, u4OfdmTh = 0;
	struct PARAM_CUSTOM_SW_CTRL_STRUCT rSwCtrlInfo;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	rSwCtrlInfo.u4Id = u4Id;

	if (i4Argc <= 3) {
		DBGLOG(REQ, ERROR,
		       "Argc(%d) ERR: SET_POP <Sel> <CCK TH> <OFDM TH>\n",
		       i4Argc);
		return -1;
	}

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Sel);
	if (u4Ret)
		DBGLOG(REQ, ERROR, "parse rSwCtrlInfo error u4Ret=%d\n", u4Ret);
	u4Ret = kalkStrtou32(apcArgv[2], 0, &u4CckTh);
	if (u4Ret)
		DBGLOG(REQ, ERROR, "parse rSwCtrlInfo error u4Ret=%d\n", u4Ret);
	u4Ret = kalkStrtou32(apcArgv[3], 0, &u4OfdmTh);
	if (u4Ret)
		DBGLOG(REQ, ERROR, "parse rSwCtrlInfo error u4Ret=%d\n", u4Ret);

	rSwCtrlInfo.u4Data = (u4CckTh | (u4OfdmTh<<8) | (u4Sel<<30));
	DBGLOG(REQ, LOUD, "u4Sel=%d u4CckTh=%d u4OfdmTh=%d, u4Data=0x%x,\n",
		u4Sel, u4CckTh, u4OfdmTh, rSwCtrlInfo.u4Data);
	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSetSwCtrlWrite,
		&rSwCtrlInfo, sizeof(rSwCtrlInfo), &u4BufLen, ucBssIndex);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%d)\n", rStatus);
		return -1;
	}

	return i4BytesWritten;

}

#if (CFG_SUPPORT_DYNAMIC_EDCCA == 1)
int priv_driver_set_ed(struct net_device *prNetDev,
			      char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t u4Status = WLAN_STATUS_SUCCESS;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Ret = 0;
	uint32_t u4Sel = 0;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4EdVal[2] = { 0 };

	if (!prNetDev) {
		DBGLOG(REQ, ERROR, "prNetDev is NULL\n");
		return WLAN_STATUS_FAILURE;
	}

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return WLAN_STATUS_FAILURE;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	prAdapter = prGlueInfo->prAdapter;
	if (!prAdapter) {
		DBGLOG(REQ, LOUD, "Adapter is NULL!\n");
		return WLAN_STATUS_FAILURE;
	}

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc <= 2) {
		DBGLOG(REQ, ERROR, "Argc(%d) ERR! Parameters for SET_ED:\n",
			i4Argc);
		DBGLOG(REQ, ERROR,
			"<Sel> <2.4G & 5G ED(-49~-81dBm)> or\n");
		DBGLOG(REQ, ERROR,
			"<Sel> <2.4G ED(-49~-81dBm)> <5G ED(-49~-81dBm)>\n");
		return WLAN_STATUS_FAILURE;
	}

	i4Ret = kalkStrtou32(apcArgv[1], 0, &u4Sel);
	if (i4Ret)
		DBGLOG(REQ, ERROR, "parse u4Sel error i4Ret=%d\n", i4Ret);

	i4Ret = kalkStrtos32(apcArgv[2], 0, &i4EdVal[0]);
	if (i4Ret)
		DBGLOG(REQ, ERROR,
			"parse i4EdVal(2.4G) error i4Ret=%d\n", i4Ret);

	i4Ret = kalkStrtos32(apcArgv[3], 0, &i4EdVal[1]);
	if (i4Ret)
		DBGLOG(REQ, ERROR,
			"parse i4EdVal(5G) error u4Ret=%d\n", i4Ret);

	/* Set the 2G & 5G ED with different value */
	u4Status = wlanSetEd(prAdapter, i4EdVal[0], i4EdVal[1], u4Sel);

	if (u4Status != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%d)\n", u4Status);
		return WLAN_STATUS_FAILURE;
	}

	return i4BytesWritten;

}

int priv_driver_get_ed(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t u4Status = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Id = CMD_SW_DBGCTL_ADVCTL_GET_ID + CMD_ADVCTL_ED_ID;
	uint32_t u4Offset = 0;
	struct PARAM_CUSTOM_SW_CTRL_STRUCT rSwCtrlInfo;
	int8_t iEdVal[2] = { 0 };

	if (!prNetDev) {
		DBGLOG(REQ, ERROR, "prNetDev is NULL\n");
		return WLAN_STATUS_FAILURE;
	}

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return WLAN_STATUS_FAILURE;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	rSwCtrlInfo.u4Data = 0;
	rSwCtrlInfo.u4Id = u4Id;

	u4Status = kalIoctl(prGlueInfo, wlanoidQuerySwCtrlRead,
			&rSwCtrlInfo, sizeof(rSwCtrlInfo), &u4BufLen);

	DBGLOG(REQ, LOUD, "Status %u\n", u4Status);
	if (u4Status != WLAN_STATUS_SUCCESS)
		return WLAN_STATUS_FAILURE;

	iEdVal[0] = rSwCtrlInfo.u4Data & 0xFF;
	iEdVal[1] = (rSwCtrlInfo.u4Data >> 16) & 0xFF;

	u4Offset += snprintf(pcCommand + u4Offset, i4TotalLen - u4Offset,
			"ED: 2.4G(%ddB), 5G(%ddB)\n", iEdVal[0], iEdVal[1]);

	i4BytesWritten = (int32_t)u4Offset;

	return i4BytesWritten;
}
#endif /* CFG_SUPPORT_DYNAMIC_EDCCA */

int priv_driver_set_pd(struct net_device *prNetDev,
			      char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t u4Ret = 0;
	uint32_t u4Id = CMD_SW_DBGCTL_ADVCTL_SET_ID + 4;
	uint32_t u4Sel = 0;
	int32_t u4CckTh = 0, u4OfdmTh = 0;
	struct PARAM_CUSTOM_SW_CTRL_STRUCT rSwCtrlInfo;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	rSwCtrlInfo.u4Id = u4Id;

	if (i4Argc <= 1) {
		DBGLOG(REQ, ERROR,
		       "Argc(%d) ERR: SET_PD <Sel> [CCK TH] [OFDM TH]\n",
		       i4Argc);
		return -1;
	}

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Sel);
	if (u4Ret)
		DBGLOG(REQ, ERROR, "parse rSwCtrlInfo error u4Ret=%d\n", u4Ret);

	if (u4Sel == 1) {
		if (i4Argc <= 3) {
			DBGLOG(REQ, ERROR,
			       "Argc(%d) ERR: SET_PD 1 <CCK TH> <OFDM CH>\n",
			       i4Argc);
			return -1;
		}
		u4Ret = kalkStrtos32(apcArgv[2], 0, &u4CckTh);
		if (u4Ret)
			DBGLOG(REQ, ERROR, "parse rSwCtrlInfo error u4Ret=%d\n",
			       u4Ret);
		u4Ret = kalkStrtos32(apcArgv[3], 0, &u4OfdmTh);
		if (u4Ret)
			DBGLOG(REQ, ERROR, "parse rSwCtrlInfo error u4Ret=%d\n",
			       u4Ret);
	}

	rSwCtrlInfo.u4Data = ((u4OfdmTh & 0xFFFF) | ((u4CckTh & 0xFF) << 16) |
			      (u4Sel << 30));
	DBGLOG(REQ, LOUD, "u4Sel=%d u4OfdmTh=%d, u4CckTh=%d, u4Data=0x%x,\n",
		u4Sel, u4OfdmTh, u4CckTh, rSwCtrlInfo.u4Data);

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSetSwCtrlWrite,
		&rSwCtrlInfo, sizeof(rSwCtrlInfo), &u4BufLen, ucBssIndex);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%d)\n", rStatus);
		return -1;
	}

	return i4BytesWritten;
}

int priv_driver_set_maxrfgain(struct net_device *prNetDev,
				     char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t u4Ret = 0;
	uint32_t u4Id = CMD_SW_DBGCTL_ADVCTL_SET_ID + 5;
	uint32_t u4Sel = 0;
	int32_t u4Wf0Gain = 0, u4Wf1Gain = 0;
	struct PARAM_CUSTOM_SW_CTRL_STRUCT rSwCtrlInfo;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	rSwCtrlInfo.u4Id = u4Id;

	if (i4Argc <= 1) {
		DBGLOG(REQ, ERROR,
		       "Argc(%d) ERR: SET_RFGAIN <Sel> <WF0 Gain> <WF1 Gain>\n",
		       i4Argc);
		return -1;
	}

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Sel);
	if (u4Ret)
		DBGLOG(REQ, ERROR, "parse rSwCtrlInfo error u4Ret=%d\n", u4Ret);

	if (u4Sel == 1) {
		if (i4Argc <= 3) {
			DBGLOG(REQ, ERROR,
			       "Argc(%d) ERR: SET_RFGAIN 1 <WF0 Gain> <WF1 Gain>\n",
			       i4Argc);
			return -1;
		}
		u4Ret = kalkStrtos32(apcArgv[2], 0, &u4Wf0Gain);
		if (u4Ret)
			DBGLOG(REQ, ERROR, "parse rSwCtrlInfo error u4Ret=%d\n",
			       u4Ret);
		u4Ret = kalkStrtos32(apcArgv[3], 0, &u4Wf1Gain);
		if (u4Ret)
			DBGLOG(REQ, ERROR, "parse rSwCtrlInfo error u4Ret=%d\n",
			       u4Ret);
	}

	rSwCtrlInfo.u4Data = ((u4Wf0Gain & 0xFF) | ((u4Wf1Gain & 0xFF) << 8) |
			      (u4Sel << 31));
	DBGLOG(REQ, LOUD, "u4Sel=%d u4Wf0Gain=%d, u4Wf1Gain=%d, u4Data=0x%x,\n",
		u4Sel, u4Wf0Gain, u4Wf1Gain, rSwCtrlInfo.u4Data);

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSetSwCtrlWrite,
		&rSwCtrlInfo, sizeof(rSwCtrlInfo), &u4BufLen, ucBssIndex);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%d)\n", rStatus);
		return -1;
	}

	return i4BytesWritten;
}

#endif

#if (CFG_SURVEY_DUMP_FULL_CHANNEL == 1)
int priv_driver_get_survey_dump(struct net_device *prNetDev,
				    char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	struct ADAPTER *prAdapter;
	int32_t i4BytesWritten = 0;
	uint32_t u4ChIdx, u4StartIdx, u4EndIdx;
	u_int8_t ucChannelNum;
	struct ieee80211_channel *pChannel;
	struct CMD_DOMAIN_CHANNEL *pCh;

	struct PARAM_CUSTOM_SW_CTRL_STRUCT rSwCtrlInfo;
	uint32_t u4Id;
	int16_t u2Wf0AvgPwr;
	int8_t i1Noise;
	uint32_t u4BufLen = 0;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;

	prGlueInfo = *((struct GLUE_INFO **)netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);

	ucChannelNum = 0;
	u4StartIdx = 0;
	u4EndIdx = rlmDomainGetActiveChannelCount(prAdapter, KAL_BAND_2GHZ)
		+ rlmDomainGetActiveChannelCount(prAdapter, KAL_BAND_5GHZ);

	u4StartIdx = 0;
	for (u4ChIdx = u4StartIdx; u4ChIdx < u4EndIdx; u4ChIdx++) {
		pCh = (rlmDomainGetActiveChannels(prAdapter) + u4ChIdx);
		ucChannelNum = pCh->u2ChNum;

		if (ucChannelNum <= 14) {
			pChannel = ieee80211_get_channel(
				GLUE_GET_WIPHY(prGlueInfo),
				ieee80211_channel_to_frequency
				(ucChannelNum, KAL_BAND_2GHZ));
		} else {
			pChannel = ieee80211_get_channel(
				GLUE_GET_WIPHY(prGlueInfo),
				ieee80211_channel_to_frequency(ucChannelNum,
				KAL_BAND_5GHZ));
		}

		if (pChannel == NULL)
			return -1;

		u4Id = CMD_SW_DBGCTL_ADVCTL_GET_ID + CMD_ADVCTL_NOISE_ID;
		rSwCtrlInfo.u4Id = u4Id;
		rSwCtrlInfo.u4Data = 0;
		rStatus = kalIoctl(prGlueInfo, wlanoidQuerySwCtrlRead,
				  &rSwCtrlInfo, sizeof(rSwCtrlInfo), &u4BufLen);
		u2Wf0AvgPwr = rSwCtrlInfo.u4Data & 0xFFFF;
		i1Noise = u2Wf0AvgPwr;
		prGlueInfo->u1NoiseLevel = u2Wf0AvgPwr;

		DBGLOG(REQ, DEBUG, "\tfrequency:\t\t\t%u MHz\n",
			pChannel->center_freq);
		DBGLOG(REQ, DEBUG, "\tnoise:\t\t\t\t%d dBm\n",
			i1Noise);
		DBGLOG(REQ, DEBUG, "\tactive_time:\t\t\t %d ms\n",
			prGlueInfo->rChanTimeRecord[u4ChIdx].u4ActiveTime);
		DBGLOG(REQ, DEBUG, "\tbusy_time:\t\t\t %d us\n",
			prGlueInfo->rChanTimeRecord[u4ChIdx].u4BusyTime);
		DBGLOG(REQ, DEBUG, "\ttx_time:\t\t\t %d us\n",
			prGlueInfo->rChanTimeRecord[u4ChIdx].u4TxTime);
		DBGLOG(REQ, DEBUG, "\tchannel_num:\t\t\t %d\n\n",
			prGlueInfo->rChanTimeRecord[u4ChIdx].u2ChannelNum);
		DBGLOG(REQ, DEBUG, "\t\n\n");

	}

	return i4BytesWritten;
}
#endif

int priv_driver_get_tp_info(struct net_device *prNetDev,
				   char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;

	ASSERT(prNetDev);
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	return kalPerMonGetInfo(prGlueInfo->prAdapter, pcCommand, i4TotalLen);
}


#if (CFG_SUPPORT_TWT == 1)
int priv_driver_set_twtparams(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct ADAPTER *prAdapter = NULL;
	struct WIFI_VAR *prWifiVar = NULL;
#if (CFG_SUPPORT_802_11BE_ML_TWT == 1) || (CFG_SUPPORT_RTWT == 1)
	struct BSS_INFO *prBssInfo = NULL;
	struct MLD_BSS_INFO *prMldBssInfo = NULL;
#endif
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX_LONG] = { 0 };
	struct _TWT_CTRL_T rTWTCtrl = {0};
	struct _TWT_PARAMS_T *prTWTParams;
	uint16_t i;
	int32_t u4Ret = 0;
	uint32_t au4Setting[CMD_TWT_MAX_PARAMS] = {0};
	struct NETDEV_PRIVATE_GLUE_INFO *prNetDevPrivate = NULL;
	struct _MSG_TWT_PARAMS_SET_T *prTWTParamSetMsg;
	uint64_t u8Val = 0x0;
#ifdef CFG_SUPPORT_TWT_EXT
#if (CFG_SUPPORT_802_11BE_MLO == 1)
	struct STA_RECORD *prStaRec = NULL;
#endif
#endif

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prNetDevPrivate =
		(struct NETDEV_PRIVATE_GLUE_INFO *) netdev_priv(prNetDev);

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);

	prAdapter = prNetDevPrivate->prGlueInfo->prAdapter;

	/* Check param number and convert TWT params to integer type */
	if ((i4Argc == CMD_TWT_ACTION_TEN_PARAMS) ||
		(i4Argc == CMD_TWT_ACTION_THREE_PARAMS) ||
		(i4Argc == CMD_TWT_ACTION_FIVE_PARAMS) ||
		(i4Argc == CMD_TWT_ACTION_SIX_PARAMS) ||
		(i4Argc == CMD_TWT_ACTION_NINE_PARAMS) ||
		(i4Argc == CMD_TWT_ACTION_TWELVE_PARAMS) ||
#ifdef CFG_SUPPORT_TWT_EXT
		(i4Argc == CMD_TWT_ACTION_FIFTEEN_PARAMS) ||
#endif
		(i4Argc == CMD_TWT_ACTION_SIXTEEN_PARAMS)) {
		for (i = 0; i < (i4Argc - 1); i++) {
			u4Ret = kalkStrtou32(apcArgv[i + 1],
				0, &(au4Setting[i]));

			if (u4Ret)
				DBGLOG(REQ, ERROR, "Argv error %d\n", u4Ret);
		}
	} else {
		DBGLOG(REQ, ERROR, "set_twtparams wrong argc : %d\n", i4Argc);
		return -1;
	}

	prWifiVar = &prAdapter->rWifiVar;

	if (IS_TWT_PARAM_ACTION_RESUME(au4Setting[0]) &&
		(i4Argc == CMD_TWT_ACTION_SIX_PARAMS)) {
		DBGLOG(REQ, DEBUG, "Action=%d\n", au4Setting[0]);
		DBGLOG(REQ, DEBUG, "TWT Flow ID=%d\n", au4Setting[1]);
		DBGLOG(REQ, DEBUG, "Next TWT size=%d\n", au4Setting[2]);
		DBGLOG(REQ, DEBUG, "Next TWT=%x %x\n",
			au4Setting[4], au4Setting[3]);

		if (au4Setting[1] >= TWT_MAX_FLOW_NUM) {
			/* Simple sanity check failure */
			DBGLOG(REQ, ERROR, "Invalid TWT Params\n");
			return -1;
		}

		rTWTCtrl.ucBssIdx = prNetDevPrivate->ucBssIdx;
		rTWTCtrl.ucCtrlAction = (uint8_t)au4Setting[0];
		rTWTCtrl.ucTWTFlowId = (uint8_t)au4Setting[1];
		rTWTCtrl.rNextTWT.ucNextTWTSize = au4Setting[2];
		rTWTCtrl.rNextTWT.u8NextTWT = (uint64_t)
			(((((uint64_t)au4Setting[4])<<32) &
			0xFFFFFFFF00000000)|au4Setting[3]);

		u8Val = rTWTCtrl.rNextTWT.u8NextTWT * 1000000;

		if ((u8Val & 0xFFFFFFFF00000000) != 0)
			rTWTCtrl.rNextTWT.ucNextTWTSize = 3;

		rTWTCtrl.rNextTWT.u8NextTWT = u8Val;
	} else if (IS_TWT_PARAM_ACTION_TESTBED_CONFIG(au4Setting[0]) &&
		(i4Argc == CMD_TWT_ACTION_THREE_PARAMS)) {
		DBGLOG(REQ, DEBUG, "Action=%d\n", au4Setting[0]);
		DBGLOG(REQ, DEBUG, "IsTestBed=%d\n", au4Setting[1]);

		g_IsWfaTestBed = (uint8_t)au4Setting[1];

		g_IsTwtLogo = 1;

		return 0;
	} else if ((IS_TWT_PARAM_ACTION_DEL(au4Setting[0]) ||
		IS_TWT_PARAM_ACTION_SUSPEND(au4Setting[0]) ||
		IS_TWT_PARAM_ACTION_ADD_BTWT(au4Setting[0]))
		&& (i4Argc == CMD_TWT_ACTION_THREE_PARAMS)) {

		DBGLOG(REQ, DEBUG, "Action=%d\n", au4Setting[0]);
		DBGLOG(REQ, DEBUG, "TWT Flow ID=%d\n", au4Setting[1]);

		if (au4Setting[1] >= TWT_MAX_FLOW_NUM) {
			/* Simple sanity check failure */
			DBGLOG(REQ, ERROR, "Invalid TWT Params\n");
			return -1;
		}

		rTWTCtrl.ucBssIdx = prNetDevPrivate->ucBssIdx;
		rTWTCtrl.ucCtrlAction = (uint8_t)au4Setting[0];
		rTWTCtrl.ucTWTFlowId = (uint8_t)au4Setting[1];

#ifdef CFG_SUPPORT_TWT_EXT
#if (CFG_SUPPORT_802_11BE_MLO == 1)
		if (IS_TWT_PARAM_ACTION_DEL(au4Setting[0])) {
			prStaRec = twtmldGetActiveStaRec(prAdapter,
				prNetDevPrivate->ucBssIdx);
			if (prStaRec)
				rTWTCtrl.ucBssIdx = prStaRec->ucBssIndex;
		}
#endif
#endif

	}
#if (CFG_SUPPORT_802_11BE_ML_TWT == 1)
	else if (IS_TWT_PARAM_ACTION_ADD_ML_TWT_ALL_LINKS(au4Setting[0])
		&& (i4Argc == CMD_TWT_ACTION_TEN_PARAMS)) {
		/* Add ML-TWT all links sharing the same TWT param */
		/* Get BSSINFO of ML setup link */
		prBssInfo = GET_BSS_INFO_BY_INDEX(
						prAdapter,
						prNetDevPrivate->ucBssIdx);

		if (!prBssInfo) {
			DBGLOG(REQ, ERROR, "MLTWT Invalid BSS_INFO\n");

			return -1;
		}

		prMldBssInfo = mldBssGetByBss(prAdapter, prBssInfo);

		if (!prMldBssInfo) {
			DBGLOG(REQ, ERROR, "MLTWT Invalid MLD_BSS_INFO\n");

			return -1;
		}

		prBssInfo = mldGetBssInfoByLinkID(
						prAdapter,
						prMldBssInfo,
						0,
						TRUE);

		if (!prBssInfo) {
			DBGLOG(REQ, ERROR, "Find no MLTWT setup link\n");

			return -1;
		}

		DBGLOG(REQ, DEBUG, "MLTWT Action =%d\n", au4Setting[0]);
		DBGLOG(REQ, DEBUG,
			"MLTWT Flow ID=%d Setup Command=%d Trig enabled=%d\n",
			au4Setting[1], au4Setting[2], au4Setting[3]);
		DBGLOG(REQ, DEBUG,
			"MLTWT Unannounced enabled=%d Wake Interval Exponent=%d\n",
			au4Setting[4], au4Setting[5]);
		DBGLOG(REQ, DEBUG, "MLTWT Protection enabled=%d Duration=%d\n",
			au4Setting[6], au4Setting[7]);
		DBGLOG(REQ, DEBUG, "MLTWT Wake Interval Mantissa=%d\n",
					au4Setting[8]);
		/*
		 *	au2Setting[0]: MLTWT all in one command
		 *	au2Setting[1]: TWT Flow ID
		 *	au2Setting[2]: TWT Setup Command
		 *	au2Setting[3]: Trigger enabled
		 *	au2Setting[4]: Unannounced enabled
		 *	au2Setting[5]: TWT Wake Interval Exponent
		 *	au2Setting[6]: TWT Protection enabled
		 *	au2Setting[7]: Nominal Minimum TWT Wake Duration
		 *	au2Setting[8]: TWT Wake Interval Mantissa
		 */
		if (au4Setting[1] >= TWT_MAX_FLOW_NUM ||
			au4Setting[2] > TWT_SETUP_CMD_ID_DEMAND ||
			au4Setting[5] > TWT_MAX_WAKE_INTVAL_EXP) {
			/* Simple sanity check failure */
			DBGLOG(REQ, ERROR, "Invalid ML-TWT Params\n");

			return -1;
		}

		prTWTParams = &(rTWTCtrl.rTWTParams);
		kalMemSet(prTWTParams, 0, sizeof(struct _TWT_PARAMS_T));
		prTWTParams->fgReq = TRUE;
		prTWTParams->ucSetupCmd = (uint8_t) au4Setting[2];
		prTWTParams->fgTrigger = (au4Setting[3]) ? TRUE : FALSE;
		prTWTParams->fgUnannounced = (au4Setting[4]) ? TRUE : FALSE;
		prTWTParams->ucWakeIntvalExponent = (uint8_t) au4Setting[5];
		prTWTParams->fgProtect = (au4Setting[6]) ? TRUE : FALSE;
		prTWTParams->ucMinWakeDur = (uint8_t) au4Setting[7];
		prTWTParams->u2WakeIntvalMantiss = au4Setting[8];
		prTWTParams->fgByPassNego = FALSE;

		rTWTCtrl.ucBssIdx = prBssInfo->ucBssIndex;
		rTWTCtrl.ucCtrlAction = au4Setting[0];
		rTWTCtrl.ucTWTFlowId = au4Setting[1];
	} else if (IS_TWT_PARAM_ACTION_ADD_ML_TWT_ONE_BY_ONE(au4Setting[0])
		&& (i4Argc == CMD_TWT_ACTION_TWELVE_PARAMS)) {
		/* Add ML-TWT distinct link one by one */
		/* Get BSSINFO of ML setup link */
		prBssInfo = GET_BSS_INFO_BY_INDEX(
						prAdapter,
						prNetDevPrivate->ucBssIdx);

		if (!prBssInfo) {
			DBGLOG(REQ, ERROR, "MLTWT Invalid BSS_INFO\n");

			return -1;
		}

		prMldBssInfo = mldBssGetByBss(prAdapter, prBssInfo);

		if (!prMldBssInfo) {
			DBGLOG(REQ, ERROR, "MLTWT Invalid MLD_BSS_INFO\n");

			return -1;
		}

		prBssInfo = mldGetBssInfoByLinkID(
						prAdapter,
						prMldBssInfo,
						au4Setting[9],
						TRUE);

		if (!prBssInfo) {
			DBGLOG(REQ, ERROR,
				"Find no MLTWT target link %d\n",
				au4Setting[9]);

			return -1;
		}

		DBGLOG(REQ, DEBUG, "MLTWT Action =%d\n", au4Setting[0]);
		DBGLOG(REQ, DEBUG,
			"MLTWT Flow ID=%d Setup Command=%d Trig enabled=%d\n",
			au4Setting[1], au4Setting[2], au4Setting[3]);
		DBGLOG(REQ, DEBUG,
			"MLTWT Unannounced enabled=%d Wake Interval Exponent=%d\n",
			au4Setting[4], au4Setting[5]);
		DBGLOG(REQ, DEBUG, "ML Protection enabled=%d Duration=%d\n",
			au4Setting[6], au4Setting[7]);
		DBGLOG(REQ, DEBUG, "MLTWT Wake Interval Mantissa=%d\n",
					au4Setting[8]);
		DBGLOG(REQ, DEBUG, "MLTWT target link ID=%d\n", au4Setting[9]);
		DBGLOG(REQ, DEBUG, "MLTWT param last=%d\n", au4Setting[10]);
		/*
		 *	au2Setting[0]: MLTWT one by one command
		 *	au2Setting[1]: TWT Flow ID
		 *	au2Setting[2]: TWT Setup Command
		 *	au2Setting[3]: Trigger enabled
		 *	au2Setting[4]: Unannounced enabled
		 *	au2Setting[5]: TWT Wake Interval Exponent
		 *	au2Setting[6]: TWT Protection enabled
		 *	au2Setting[7]: Nominal Minimum TWT Wake Duration
		 *	au2Setting[8]: TWT Wake Interval Mantissa
		 *	au2Setting[9]: MLTWT link ID
		 *	au2Setting[10]: MLTWT param last: 0(No)|1(Yes)
		 */
		if (au4Setting[1] >= TWT_MAX_FLOW_NUM ||
			au4Setting[2] > TWT_SETUP_CMD_ID_DEMAND ||
			au4Setting[5] > TWT_MAX_WAKE_INTVAL_EXP) {
			/* Simple sanity check failure */
			DBGLOG(REQ, ERROR, "Invalid ML-TWT Params\n");

			return -1;
		}

		prTWTParams = &(rTWTCtrl.rTWTParams);
		kalMemSet(prTWTParams, 0, sizeof(struct _TWT_PARAMS_T));
		prTWTParams->fgReq = TRUE;
		prTWTParams->ucSetupCmd = (uint8_t) au4Setting[2];
		prTWTParams->fgTrigger = (au4Setting[3]) ? TRUE : FALSE;
		prTWTParams->fgUnannounced = (au4Setting[4]) ? TRUE : FALSE;
		prTWTParams->ucWakeIntvalExponent = (uint8_t) au4Setting[5];
		prTWTParams->fgProtect = (au4Setting[6]) ? TRUE : FALSE;
		prTWTParams->ucMinWakeDur = (uint8_t) au4Setting[7];
		prTWTParams->u2WakeIntvalMantiss = au4Setting[8];
		prTWTParams->fgByPassNego = FALSE;

		rTWTCtrl.ucBssIdx = prBssInfo->ucBssIndex;
		rTWTCtrl.ucCtrlAction = au4Setting[0];
		rTWTCtrl.ucTWTFlowId = au4Setting[1];
		rTWTCtrl.ucMLTWT_Param_Last = au4Setting[10];
	}
#endif
#if (CFG_SUPPORT_RTWT == 1)
	else if ((i4Argc == CMD_TWT_ACTION_SIXTEEN_PARAMS) &&
			IS_TWT_PARAM_ACTION_ADD_RTWT(au4Setting[0])) {
		DBGLOG(REQ, DEBUG, "RTWT Action=%d\n", au4Setting[0]);
		DBGLOG(REQ, DEBUG,
			"RTWT Flow ID=%d Setup Command=%d Trig enabled=%d\n",
			au4Setting[1], au4Setting[2], au4Setting[3]);
		DBGLOG(REQ, DEBUG,
			"RTWT Unannounced enabled=%d Wake Interval Exponent=%d\n",
			au4Setting[4], au4Setting[5]);
		DBGLOG(REQ, DEBUG, "RTWT Protection enabled=%d Duration=%d\n",
			au4Setting[6], au4Setting[7]);
		DBGLOG(REQ, DEBUG,
		       "RTWT Interval Mantissa=%d\n", au4Setting[8]);
		DBGLOG(REQ, DEBUG, "RTWT Target Wake Time=%d\n", au4Setting[9]);
		DBGLOG(REQ, DEBUG, "RTWT traffic info=%d\n", au4Setting[10]);
		DBGLOG(REQ, DEBUG,
		       "RTWT TID Bitmap Valid=%d\n", au4Setting[11]);
		DBGLOG(REQ, DEBUG, "RTWT DL TID Bitmap=%d\n", au4Setting[12]);
		DBGLOG(REQ, DEBUG, "RTWT UL TID Bitmap=%d\n", au4Setting[13]);
		DBGLOG(REQ, DEBUG, "RTWT target link ID=%d\n", au4Setting[14]);

		/*
		 * au4Setting[0]: ADD RTWT command
		 * au4Setting[1]: RTWT Flow ID
		 * au4Setting[2]: RTWT Setup Command
		 * au4Setting[3]: RTWT Trigger enabled
		 * au4Setting[4]: RTWT Unannounced enabled
		 * au4Setting[5]: RTWT Wake Interval Exponent
		 * au4Setting[6]: RTWT Protection enabled
		 * au4Setting[7]: RTWT Nominal Minimum TWT Wake Duration
		 * au4Setting[8]: RTWT Wake Interval Mantissa
		 * au4Setting[9]: RTWT Target Wake Time
		 * au4Setting[10]: RTWT traffic info present
		 * au4Setting[11]: RTWT DL/UL TID Bitmap Valid
		 * au4Setting[12]: RTWT DL TID Bitmap
		 * au4Setting[13]: RTWT UL TID Bitmap
		 * au4Setting[14]: RTWT target link ID
		 * , whereas au4Setting[14] = 0 also indicates single link MLD
		 * , since MLO link ID is assigned from AP MLD, for single link
		 * , single link MLD case, link ID 0 implicitly refers to
		 * prNetDevPrivate->ucBssIdx, the BSS_INFO[0] by most default.
		 */

		if (au4Setting[1] >= RTWT_MAX_FLOW_NUM ||
			au4Setting[2] > TWT_SETUP_CMD_ID_DEMAND ||
			au4Setting[5] > TWT_MAX_WAKE_INTVAL_EXP) {
			/* Simple sanity check failure */
			DBGLOG(REQ, DEBUG, "Invalid RTWT Params\n");

			return -1;
		}

		prBssInfo = GET_BSS_INFO_BY_INDEX(
						prAdapter,
						prNetDevPrivate->ucBssIdx);

		if (!prBssInfo) {
			DBGLOG(REQ, ERROR, "RTWT Invalid BSS_INFO\n");

			return -1;
		}

		prMldBssInfo = mldBssGetByBss(prAdapter, prBssInfo);

		if (!prMldBssInfo) {
			DBGLOG(REQ, ERROR, "RTWT Invalid MLD_BSS_INFO\n");

			return -1;
		}

		prBssInfo = mldGetBssInfoByLinkID(
						prAdapter,
						prMldBssInfo,
						au4Setting[14],
						TRUE);

		if (!prBssInfo) {
			if (au4Setting[14] > 0) {
				DBGLOG(REQ, ERROR,
					"Find no RTWT target link %d\n",
					au4Setting[14]);

				return -1;
			}

			/*
			 * au4Setting[14]: RTWT target link ID
			 * , whereas au4Setting[14] = 0 also indicates
			 * single link MLD, since MLO link ID is assigned
			 * from AP MLD, for single link, single link MLD
			 * case, link ID 0 implicitly refers to
			 * prNetDevPrivate->ucBssIdx, the BSS_INFO[0] by
			 * most default.
			 */
			prBssInfo = GET_BSS_INFO_BY_INDEX(
					prAdapter,
					prNetDevPrivate->ucBssIdx);

			if (!prBssInfo) {
				DBGLOG(REQ, ERROR,
					"RTWT Invalid BSS_INFO add\n");

				return -1;
			}

			DBGLOG(REQ, ERROR,
				"Single link MLD RTWT %d\n", au4Setting[14]);
		}

		DBGLOG(REQ, WARN, "BSS[%d] of RTWT target link ID %d\n",
			prBssInfo->ucBssIndex, au4Setting[14]);

		prTWTParams = &(rTWTCtrl.rTWTParams);
		kalMemSet(prTWTParams, 0, sizeof(struct _TWT_PARAMS_T));
		prTWTParams->fgReq = TRUE;
		prTWTParams->ucSetupCmd = (uint8_t) au4Setting[2];
		prTWTParams->fgTrigger = (au4Setting[3]) ? TRUE : FALSE;
		prTWTParams->fgUnannounced = (au4Setting[4]) ? TRUE : FALSE;
		prTWTParams->ucWakeIntvalExponent = (uint8_t) au4Setting[5];
		prTWTParams->fgProtect = (au4Setting[6]) ? TRUE : FALSE;
		prTWTParams->ucMinWakeDur = (uint8_t) au4Setting[7];
		prTWTParams->u2WakeIntvalMantiss = (uint16_t)au4Setting[8];
		prTWTParams->fgByPassNego = FALSE;
		prTWTParams->u2TWT = (uint16_t)au4Setting[9];
		prTWTParams->u8TWT = 0;
		prTWTParams->ucTrafficInfoPresent = (uint8_t) au4Setting[10];
		prTWTParams->ucDlUlBmpValid = (uint8_t) au4Setting[11];
		prTWTParams->ucDlBmp = (uint8_t) au4Setting[12];
		prTWTParams->ucUlBmp = (uint8_t) au4Setting[13];

		rTWTCtrl.ucBssIdx = prBssInfo->ucBssIndex;
		rTWTCtrl.ucCtrlAction = au4Setting[0];
		rTWTCtrl.ucTWTFlowId = au4Setting[1];
	} else if (
		IS_TWT_PARAM_ACTION_JOIN_RTWT(au4Setting[0])
		&& (i4Argc == CMD_TWT_ACTION_NINE_PARAMS)) {
		/*
		 * au4Setting[0]: RTWT Join command
		 * au4Setting[1]: RTWT Flow ID
		 * au4Setting[2]: RTWT Setup Command
		 * au4Setting[3]: RTWT traffic info present
		 * au4Setting[4]: RTWT DL/UL TID Bitmap Valid
		 * au4Setting[5]: RTWT DL TID Bitmap
		 * au4Setting[6]: RTWT UL TID Bitmap
		 * au4Setting[7]: RTWT target link ID
		 * , whereas au4Setting[7] = 0 also indicates single link MLD
		 * , since MLO link ID is assigned from AP MLD, for single link
		 * , single link MLD case, link ID 0 implicitly refers to
		 * prNetDevPrivate->ucBssIdx, the BSS_INFO[0] by most default.
		 */

		DBGLOG(REQ, DEBUG, "Action=%d\n", au4Setting[0]);
		DBGLOG(REQ, DEBUG, "RTWT Flow ID=%d\n", au4Setting[1]);
		DBGLOG(REQ, DEBUG, "Setup Command=%d\n", au4Setting[2]);
		DBGLOG(REQ, DEBUG, "RTWT traffic info=%d\n", au4Setting[3]);
		DBGLOG(REQ, DEBUG, "RTWT TID Bitmap Valid=%d\n", au4Setting[4]);
		DBGLOG(REQ, DEBUG, "RTWT DL TID Bitmap=%d\n", au4Setting[5]);
		DBGLOG(REQ, DEBUG, "RTWT UL TID Bitmap=%d\n", au4Setting[6]);
		DBGLOG(REQ, DEBUG, "RTWT target link ID=%d\n", au4Setting[7]);

		if (au4Setting[1] >= RTWT_MAX_FLOW_NUM) {
			/* Simple sanity check failure */
			DBGLOG(REQ, ERROR, "Invalid RTWT flow ID\n");

			return -1;
		}

		/* Get BSSINFO of ML setup link */
		prBssInfo = GET_BSS_INFO_BY_INDEX(
						prAdapter,
						prNetDevPrivate->ucBssIdx);

		if (!prBssInfo) {
			DBGLOG(REQ, ERROR, "RTWT Invalid BSS_INFO\n");

			return -1;
		}

		prMldBssInfo = mldBssGetByBss(prAdapter, prBssInfo);

		if (!prMldBssInfo) {
			DBGLOG(REQ, ERROR, "RTWT Invalid MLD_BSS_INFO\n");

			return -1;
		}

		prBssInfo = mldGetBssInfoByLinkID(
						prAdapter,
						prMldBssInfo,
						au4Setting[7],
						TRUE);

		if (!prBssInfo) {
			if (au4Setting[7] > 0) {
				DBGLOG(REQ, ERROR,
					"Find no RTWT target link %d\n",
					au4Setting[7]);

				return -1;
			}

			/*
			 * au4Setting[7]: RTWT target link ID
			 * , whereas au4Setting[7] = 0 also indicates
			 * single link MLD, since MLO link ID is assigned
			 * from AP MLD, for single link, single link MLD
			 * case, link ID 0 implicitly refers to
			 * prNetDevPrivate->ucBssIdx, the BSS_INFO[0] by
			 * most default.
			 */
			prBssInfo = GET_BSS_INFO_BY_INDEX(
						prAdapter,
						prNetDevPrivate->ucBssIdx);

			if (!prBssInfo) {
				DBGLOG(REQ, ERROR,
					"RTWT Invalid BSS_INFO join\n");

				return -1;
			}

			DBGLOG(REQ, DEBUG,
				"Single link MLD RTWT %d\n", au4Setting[7]);
		}

		DBGLOG(REQ, DEBUG, "BSS[%d] of RTWT target link ID %d\n",
			prBssInfo->ucBssIndex, au4Setting[7]);

		/*
		 * We only need these, as to the left parameters should
		 * be picked up from beacon IE
		 */
		prTWTParams = &(rTWTCtrl.rTWTParams);
		kalMemSet(prTWTParams, 0, sizeof(struct _TWT_PARAMS_T));
		prTWTParams->fgReq = TRUE;
		prTWTParams->ucSetupCmd = (uint8_t) au4Setting[2];
		prTWTParams->fgByPassNego = FALSE;
		prTWTParams->u2TWT = 0;
		prTWTParams->u8TWT = 0;
		prTWTParams->ucTrafficInfoPresent = (uint8_t) au4Setting[3];
		prTWTParams->ucDlUlBmpValid = (uint8_t) au4Setting[4];
		prTWTParams->ucDlBmp = (uint8_t) au4Setting[5];
		prTWTParams->ucUlBmp = (uint8_t) au4Setting[6];

		rTWTCtrl.ucBssIdx = prBssInfo->ucBssIndex;
		rTWTCtrl.ucCtrlAction = (uint8_t)au4Setting[0];
		rTWTCtrl.ucTWTFlowId = (uint8_t)au4Setting[1];
	} else if (IS_TWT_PARAM_ACTION_DEL(au4Setting[0])
		&& (i4Argc == CMD_TWT_ACTION_FIVE_PARAMS)) {
		/*
		 * au4Setting[0]: RTWT teardown command
		 * au4Setting[1]: RTWT Flow ID
		 * au4Setting[2]: RTWT teardown all = 0|1
		 * au4Setting[3]: RTWT target link ID
		 * , whereas au4Setting[3] = 0 also indicates single link MLD
		 * , since MLO link ID is assigned from AP MLD, for single link
		 * , single link MLD case, link ID 0 implicitly refers to
		 * prNetDevPrivate->ucBssIdx, the BSS_INFO[0] by most default.
		 */
		DBGLOG(REQ, DEBUG, "Action=%d\n", au4Setting[0]);
		DBGLOG(REQ, DEBUG, "RTWT Flow ID=%d\n", au4Setting[1]);
		DBGLOG(REQ, DEBUG, "Teardown all=%d\n", au4Setting[2]);
		DBGLOG(REQ, DEBUG, "RTWT target link ID=%d\n", au4Setting[3]);

		if (au4Setting[1] >= RTWT_MAX_FLOW_NUM) {
			/* Simple sanity check failure */
			DBGLOG(REQ, ERROR, "Invalid RTWT Params\n");

			return -1;
		}

		/* Get BSSINFO of ML setup link */
		prBssInfo = GET_BSS_INFO_BY_INDEX(
						prAdapter,
						prNetDevPrivate->ucBssIdx);

		if (!prBssInfo) {
			DBGLOG(REQ, ERROR, "RTWT Invalid BSS_INFO\n");

			return -1;
		}

		prMldBssInfo = mldBssGetByBss(prAdapter, prBssInfo);

		if (!prMldBssInfo) {
			DBGLOG(REQ, ERROR, "RTWT Invalid MLD_BSS_INFO\n");

			return -1;
		}

		prBssInfo = mldGetBssInfoByLinkID(
						prAdapter,
						prMldBssInfo,
						au4Setting[3],
						TRUE);

		if (!prBssInfo) {
			if (au4Setting[3] > 0) {
				DBGLOG(REQ, ERROR,
					"Find no RTWT target link %d\n",
					au4Setting[3]);

				return -1;
			}

			/*
			 * au4Setting[3]: RTWT target link ID
			 * , whereas au4Setting[3] = 0 also indicates
			 * single link MLD, since MLO link ID is assigned
			 * from AP MLD, for single link, single link MLD
			 * case, link ID 0 implicitly refers to
			 * prNetDevPrivate->ucBssIdx, the BSS_INFO[0] by
			 * most default.
			 */
			prBssInfo = GET_BSS_INFO_BY_INDEX(
						prAdapter,
						prNetDevPrivate->ucBssIdx);

			if (!prBssInfo) {
				DBGLOG(REQ, ERROR,
					"RTWT Invalid BSS_INFO teardown\n");

				return -1;
			}

			DBGLOG(REQ, DEBUG,
				"Single link MLD RTWT %d\n", au4Setting[3]);
		}

		DBGLOG(REQ, DEBUG, "BSS[%d] of RTWT target link ID %d\n",
			prBssInfo->ucBssIndex, au4Setting[3]);

		rTWTCtrl.ucBssIdx = prBssInfo->ucBssIndex;
		rTWTCtrl.ucCtrlAction = (uint8_t)au4Setting[0];
		rTWTCtrl.ucTWTFlowId = (uint8_t)au4Setting[1];
		rTWTCtrl.fgTeardownAll = (u_int8_t)au4Setting[2];
	}
#endif
	else if ((IS_TWT_PARAM_ACTION_ENABLE_ITWT(au4Setting[0]) ||
			IS_TWT_PARAM_ACTION_ENABLE_INF_FRAME(au4Setting[0]))
			&& (i4Argc == CMD_TWT_ACTION_THREE_PARAMS)) {
		DBGLOG(REQ, DEBUG, "iTWT=%d\n", au4Setting[0]);
		DBGLOG(REQ, DEBUG, "en=%d\n", au4Setting[1]);

		prWifiVar->ucTWTRequester = (uint8_t)au4Setting[1];

		return 0;
	} else if (IS_TWT_PARAM_ACTION_ENABLE_BTWT(au4Setting[0])
			&& (i4Argc == CMD_TWT_ACTION_THREE_PARAMS)) {
		DBGLOG(REQ, DEBUG, "BTWT=%d\n", au4Setting[0]);
		DBGLOG(REQ, DEBUG, "en=%d\n", au4Setting[1]);

#if (CFG_SUPPORT_BTWT == 1)
		prWifiVar->ucBTWTSupport = (uint8_t)au4Setting[1];
#endif

		return 0;
	} else if (IS_TWT_PARAM_ACTION_ENABLE_RTWT(au4Setting[0])
			&& (i4Argc == CMD_TWT_ACTION_THREE_PARAMS)) {
		DBGLOG(REQ, DEBUG, "RTWT=%d\n", au4Setting[0]);
		DBGLOG(REQ, DEBUG, "en=%d\n", au4Setting[1]);

#if (CFG_SUPPORT_RTWT == 1)
		prWifiVar->ucRTWTSupport = (uint8_t)(au4Setting[1]&0x1);
		prWifiVar->ucRTWTStautProtect = (uint8_t)(au4Setting[1]&0x2);
#endif

		return 0;
	} else if ((i4Argc == CMD_TWT_ACTION_TEN_PARAMS) &&
			(IS_TWT_PARAM_ACTION_ADD_BYPASS(au4Setting[0]) ||
			IS_TWT_PARAM_ACTION_ADD(au4Setting[0]))) {
		DBGLOG(REQ, DEBUG, "Action bitmap=%d\n", au4Setting[0]);
		DBGLOG(REQ, DEBUG,
			"TWT Flow ID=%d Setup Command=%d Trig enabled=%d\n",
			au4Setting[1], au4Setting[2], au4Setting[3]);
		DBGLOG(REQ, DEBUG,
			"Unannounced enabled=%d Wake Interval Exponent=%d\n",
			au4Setting[4], au4Setting[5]);
		DBGLOG(REQ, DEBUG, "Protection enabled=%d Duration=%d\n",
			au4Setting[6], au4Setting[7]);
		DBGLOG(REQ, DEBUG,
		       "Wake Interval Mantissa=%d\n", au4Setting[8]);
		/*
		 *  au2Setting[0]: Whether bypassing nego or not
		 *  au2Setting[1]: TWT Flow ID
		 *  au2Setting[2]: TWT Setup Command
		 *  au2Setting[3]: Trigger enabled
		 *  au2Setting[4]: Unannounced enabled
		 *  au2Setting[5]: TWT Wake Interval Exponent
		 *  au2Setting[6]: TWT Protection enabled
		 *  au2Setting[7]: Nominal Minimum TWT Wake Duration
		 *  au2Setting[8]: TWT Wake Interval Mantissa
		 */
		if (au4Setting[1] >= TWT_MAX_FLOW_NUM ||
			au4Setting[2] > TWT_SETUP_CMD_ID_DEMAND ||
			au4Setting[5] > TWT_MAX_WAKE_INTVAL_EXP) {
			/* Simple sanity check failure */
			DBGLOG(REQ, ERROR, "Invalid TWT Params\n");
			return -1;
		}

		prTWTParams = &(rTWTCtrl.rTWTParams);
		kalMemSet(prTWTParams, 0, sizeof(struct _TWT_PARAMS_T));
		prTWTParams->fgReq = TRUE;
		prTWTParams->ucSetupCmd = (uint8_t) au4Setting[2];
		prTWTParams->fgTrigger = (au4Setting[3]) ? TRUE : FALSE;
		prTWTParams->fgUnannounced = (au4Setting[4]) ? TRUE : FALSE;
		prTWTParams->ucWakeIntvalExponent = (uint8_t) au4Setting[5];
		prTWTParams->fgProtect = (au4Setting[6]) ? TRUE : FALSE;
		prTWTParams->ucMinWakeDur = (uint8_t) au4Setting[7];
		prTWTParams->u2WakeIntvalMantiss = au4Setting[8];
		prTWTParams->fgByPassNego =
			IS_TWT_PARAM_ACTION_ADD_BYPASS(au4Setting[0])
				? TRUE : FALSE;

		rTWTCtrl.ucBssIdx = prNetDevPrivate->ucBssIdx;
		rTWTCtrl.ucCtrlAction = au4Setting[0];
		rTWTCtrl.ucTWTFlowId = au4Setting[1];
	}
#ifdef CFG_SUPPORT_TWT_EXT
	else if ((i4Argc == CMD_TWT_ACTION_FIFTEEN_PARAMS) &&
		(IS_TWT_PARAM_ACTION_ADD(au4Setting[0])
			|| IS_TWT_PARAM_ACTION_ADD_BYPASS(au4Setting[0]))) {
		DBGLOG(REQ, DEBUG, "Action bitmap=%d\n", au4Setting[0]);
		DBGLOG(REQ, DEBUG,
			"TWT Flow ID=%d Setup Command=%d Trig enabled=%d\n",
			au4Setting[1], au4Setting[2], au4Setting[3]);
		DBGLOG(REQ, DEBUG,
			"Unannounced enabled=%d Wake Interval Exponent=%d\n",
			au4Setting[4], au4Setting[5]);
		DBGLOG(REQ, DEBUG, "Protection enabled=%d Duration=%d\n",
			au4Setting[6], au4Setting[7]);
		DBGLOG(REQ, DEBUG,
		       "Wake Interval Mantissa=%d\n", au4Setting[8]);
		DBGLOG(REQ, DEBUG, "Desired wake time=%d\n", au4Setting[9]);
		/*
		*  au2Setting[0]: Whether bypassing nego or not
		*  au2Setting[1]: TWT Flow ID
		*  au2Setting[2]: TWT Setup Command
		*  au2Setting[3]: Trigger enabled
		*  au2Setting[4]: Unannounced enabled
		*  au2Setting[5]: TWT Wake Interval Exponent
		*  au2Setting[6]: TWT Protection enabled
		*  au2Setting[7]: Nominal Minimum TWT Wake Duration
		*  au2Setting[8]: TWT Wake Interval Mantissa
		*  au2Setting[9]: Desired wake time:
		*                 This specify when the first TWT starts
		*/
		if (au4Setting[1] >= TWT_MAX_FLOW_NUM ||
			au4Setting[2] > TWT_SETUP_CMD_ID_DEMAND ||
			au4Setting[5] > TWT_MAX_WAKE_INTVAL_EXP) {
			/* Simple sanity check failure */
			DBGLOG(REQ, DEBUG, "Invalid TWT Params\n");
			return -1;
		}

		prTWTParams = &(rTWTCtrl.rTWTParams);
		kalMemSet(prTWTParams, 0, sizeof(struct _TWT_PARAMS_T));
		prTWTParams->fgReq = TRUE;
		prTWTParams->ucSetupCmd = (uint8_t) au4Setting[2];
		prTWTParams->fgTrigger = (au4Setting[3]) ? TRUE : FALSE;
		prTWTParams->fgUnannounced = (au4Setting[4]) ? TRUE : FALSE;
		prTWTParams->ucWakeIntvalExponent = (uint8_t) au4Setting[5];
		prTWTParams->fgProtect = (au4Setting[6]) ? TRUE : FALSE;
		prTWTParams->ucMinWakeDur = (uint8_t) au4Setting[7];
		prTWTParams->u2WakeIntvalMantiss = au4Setting[8];
		prTWTParams->u4DesiredWakeTime = au4Setting[9];
		prTWTParams->u4WakeIntvalMin = au4Setting[10];
		prTWTParams->u4WakeIntvalMax = au4Setting[11];
		prTWTParams->ucWakeDurMin = (uint8_t) au4Setting[12];
		prTWTParams->ucWakeDurMax = (uint8_t) au4Setting[13];

		prTWTParams->fgByPassNego =
			IS_TWT_PARAM_ACTION_ADD_BYPASS(au4Setting[0])
				? TRUE : FALSE;

#if (CFG_SUPPORT_802_11BE_MLO == 1)
		prStaRec = twtmldGetActiveStaRec(prAdapter,
			prNetDevPrivate->ucBssIdx);
		if (prStaRec)
			rTWTCtrl.ucBssIdx = prStaRec->ucBssIndex;
		else
			rTWTCtrl.ucBssIdx = prNetDevPrivate->ucBssIdx;
#else
		rTWTCtrl.ucBssIdx = prNetDevPrivate->ucBssIdx;
#endif
		rTWTCtrl.ucCtrlAction = au4Setting[0];
		rTWTCtrl.ucTWTFlowId = au4Setting[1];
	}
#endif
	else {
		DBGLOG(REQ, DEBUG, "wrong argc for update agrt: %d\n", i4Argc);

		return -1;
	}

#if (CFG_SUPPORT_RTWT == 1)
	/* Wifi7R2PF5 : 5.57.1 Workaround Tput Stream Starts Slow.
	 *	Possibly fail criteria time from TWTsetup -> Tput Start.
	 *	Therefore delay Sending Join action to meet the criteria time.
	 */
	if (IS_TWT_PARAM_ACTION_JOIN_RTWT(au4Setting[0])
		&& (i4Argc == CMD_TWT_ACTION_NINE_PARAMS)) {

		DBGLOG(TWT_REQUESTER, ERROR,
		"[RTWT] DELAY JOIN RTWT.\n");

		kalMemCopy(&prAdapter->rTWTNegoCtrl,
			&rTWTCtrl, sizeof(rTWTCtrl));

		cnmTimerInitTimer(
			prAdapter,
			&prAdapter->rTwtJoinDelayTimer,
			rtwtPlannerDelayJoin,
			(uintptr_t)NULL);

		cnmTimerStartTimer(
			prAdapter,
			&prAdapter->rTwtJoinDelayTimer,
			3700 /* Magic parameter */);

		return 0;
	}
#endif /* CFG_SUPPORT_RTWT */
	prTWTParamSetMsg = cnmMemAlloc(prAdapter, RAM_TYPE_MSG,
		sizeof(struct _MSG_TWT_REQFSM_RESUME_T));
	if (prTWTParamSetMsg) {
		prTWTParamSetMsg->rMsgHdr.eMsgId =
			MID_TWT_PARAMS_SET;
		kalMemCopy(&prTWTParamSetMsg->rTWTCtrl,
			&rTWTCtrl, sizeof(rTWTCtrl));

		mboxSendMsg(prAdapter, MBOX_ID_0,
			(struct MSG_HDR *) prTWTParamSetMsg,
			MSG_SEND_METHOD_BUF);
	} else
		return -1;

	return 0;
}
#endif

#if (CFG_SUPPORT_802_11AX == 1)
int priv_driver_set_smpsparams(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX_LONG] = { 0 };
	struct _SMPS_CTRL_T rSMPSCtrl = { 0x00 };
	struct _SMPS_PARAMS_T *prSMPSParams = NULL;
	uint16_t i;
	int32_t u4Ret = 0;
	uint32_t au4Setting[CMD_SMPS_MAX_PARAMS] = { 0 };
	struct NETDEV_PRIVATE_GLUE_INFO *prNetDevPrivate = NULL;
	struct _MSG_SMPS_PARAMS_SET_T *prSMPSParamSetMsg;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prNetDevPrivate =
		(struct NETDEV_PRIVATE_GLUE_INFO *) netdev_priv(prNetDev);

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);

	prAdapter = prNetDevPrivate->prGlueInfo->prAdapter;

	/* Check param number and convert SMPS params to integer type */
	if (i4Argc == CMD_SMPS_ACTION_FOUR_PARAMS) {
		for (i = 0; i < (i4Argc - 1); i++) {

			u4Ret = kalkStrtou32(apcArgv[i + 1],
				0, &(au4Setting[i]));

			if (u4Ret)
				DBGLOG(REQ, DEBUG,
				       "Argv error ret=%d\n", u4Ret);
		}
	} else if (i4Argc == CMD_SMPS_ACTION_THREE_PARAMS) {
		for (i = 0; i < (i4Argc - 1); i++) {

			u4Ret = kalkStrtou32(apcArgv[i + 1],
				0, &(au4Setting[i]));

			if (u4Ret)
				DBGLOG(REQ, DEBUG,
				       "Argv error ret=%d\n", u4Ret);
		}
	} else if (i4Argc == CMD_SMPS_ACTION_TWO_PARAMS) {
		for (i = 0; i < (i4Argc - 1); i++) {

			u4Ret = kalkStrtou32(apcArgv[i + 1],
				0, &(au4Setting[i]));

			if (u4Ret)
				DBGLOG(REQ, DEBUG,
				       "Argv error ret=%d\n", u4Ret);
		}
	} else {
		DBGLOG(REQ, DEBUG, "set_smpsparams wrong argc : %d\n", i4Argc);
		return -1;
	}

	if ((i4Argc == CMD_SMPS_ACTION_FOUR_PARAMS) ||
			(i4Argc == CMD_SMPS_ACTION_THREE_PARAMS)) {
		prSMPSParams = &(rSMPSCtrl.rSMPSParams);
		kalMemSet(prSMPSParams, 0, sizeof(struct _SMPS_PARAMS_T));
		prSMPSParams->ucHtHeCap = (uint8_t) au4Setting[1];
		rSMPSCtrl.ucBssIdx = prNetDevPrivate->ucBssIdx;
		rSMPSCtrl.ucCtrlAction = au4Setting[0];
		if (au4Setting[0] == 0)
			g_fgHTSMPSEnabled =  (uint8_t) au4Setting[1];
	} else if (i4Argc == CMD_SMPS_ACTION_TWO_PARAMS) {
		if (au4Setting[0]) {
			/* HE Dynamic SMPS is enabled */
			prAdapter->rWifiVar.ucHeDynamicSMPS = TRUE;
		} else {
			/* HE Dynamic SMPS is disabled */
			prAdapter->rWifiVar.ucHeDynamicSMPS = FALSE;
		}

		DBGLOG(REQ, STATE, "HE Dynamic SMPS is %d\n",
				prAdapter->rWifiVar.ucHeDynamicSMPS);
	} else {
		DBGLOG(REQ, DEBUG, "wrong argc for update agrt: %d\n", i4Argc);
		return -1;
	}

	prSMPSParamSetMsg = cnmMemAlloc(prAdapter, RAM_TYPE_MSG,
		sizeof(struct _MSG_SMPS_PARAMS_SET_T));

	if (prSMPSParamSetMsg) {

		prSMPSParamSetMsg->rMsgHdr.eMsgId =
			MID_SMPS_ACTION_SET;
		kalMemCopy(&prSMPSParamSetMsg->rSMPSCtrl,
			&rSMPSCtrl, sizeof(rSMPSCtrl));

		mboxSendMsg(prAdapter, MBOX_ID_0,
			(struct MSG_HDR *) prSMPSParamSetMsg,
			MSG_SEND_METHOD_BUF);
	} else
		return -1;

	return 0;
}
#endif

#if (CFG_SUPPORT_802_11AX == 1)
int priv_driver_set_pad_dur(struct net_device *prNetDev, char *pcCommand,
			 int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint8_t u1HePadDur;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		u1HePadDur = (uint8_t) u4Parse;

		if (u1HePadDur == 0 || u1HePadDur == 8 ||
			u1HePadDur == 16) {
			prGlueInfo->prAdapter->rWifiVar.ucTrigMacPadDur
				= u1HePadDur/8;
		} else {
			DBGLOG(INIT, ERROR,
				"iwpriv wlanXX driver SET_PAD_DUR <0,1,2>\n");
		}
	} else {
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX driver SET_PAD_DUR <0,1,2>\n");
	}

	return i4BytesWritten;
}
#endif


int priv_driver_get_wifi_type(struct net_device *prNetDev,
				     char *pcCommand, int i4TotalLen)
{
	struct PARAM_GET_WIFI_TYPE rParamGetWifiType;
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus;
	uint32_t u4BytesWritten = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE) {
		DBGLOG(REQ, ERROR, "GLUE_CHK_PR2 fail\n");
		return -1;
	}
	kalMemSet(&rParamGetWifiType, 0, sizeof(rParamGetWifiType));

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	rParamGetWifiType.prNetDev = prNetDev;
	rStatus = kalIoctl(prGlueInfo, wlanoidGetWifiType,
			   (void *)&rParamGetWifiType,
			   sizeof(struct PARAM_GET_WIFI_TYPE),
			   &u4BytesWritten);
	if (rStatus == WLAN_STATUS_SUCCESS) {
		if (u4BytesWritten > 0) {
			if (u4BytesWritten > i4TotalLen)
				u4BytesWritten = i4TotalLen;
			kalMemCopy(pcCommand, rParamGetWifiType.arWifiTypeName,
				   u4BytesWritten);
		}
	} else {
		DBGLOG(REQ, ERROR, "rStatus=%x\n", rStatus);
		u4BytesWritten = 0;
	}

	return (int)u4BytesWritten;
}

#if (CFG_WIFI_GET_MCS_INFO == 1)
static int32_t priv_driver_last_sec_mcs_info(struct ADAPTER *prAdapter,
			char *pcCommand, int i4TotalLen,
			struct PARAM_TX_MCS_INFO *prTxMcsInfo)
{
	uint8_t ucBssIdx = 0, i = 0, j = 0, ucCnt = 0, ucPerSum = 0;
#if (CFG_SUPPORT_CONNAC2X == 1)
	uint8_t dcm = 0, ersu106t = 0;
#endif
	uint16_t u2RateCode = 0;
	uint32_t au4RxV0[MCS_INFO_SAMPLE_CNT], au4RxV1[MCS_INFO_SAMPLE_CNT],
		au4RxV2[MCS_INFO_SAMPLE_CNT];
	uint32_t txmode = 0, rate = 0, frmode = 0, sgi = 0,
		nsts = 0, ldpc = 0, stbc = 0, groupid = 0, mu = 0, bw = 0;
	uint32_t u4RxV0 = 0, u4RxV1 = 0, u4RxV2 = 0;
	int32_t i4BytesWritten = 0;
	struct STA_RECORD *prStaRec = NULL;
	struct CHIP_DBG_OPS *prChipDbg;

	ucBssIdx = GET_IOCTL_BSSIDX(prAdapter);
	prStaRec = aisGetTargetStaRec(prAdapter, ucBssIdx);

	if (prStaRec != NULL && prStaRec->fgIsValid && prStaRec->fgIsInUse) {
		kalMemCopy(au4RxV0, prStaRec->au4RxV0, sizeof(au4RxV0));
		kalMemCopy(au4RxV1, prStaRec->au4RxV1, sizeof(au4RxV1));
		kalMemCopy(au4RxV2, prStaRec->au4RxV2, sizeof(au4RxV2));
	} else {
		i4BytesWritten += kalScnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"Not Connect to AP\n");
		return i4BytesWritten;
	}


	/* Output the TX MCS Info */
	i4BytesWritten += kalScnprintf(pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten, "\nTx MCS:\n");

	for (i = 0; i < MCS_INFO_SAMPLE_CNT; i++) {
		if (prTxMcsInfo->au2TxRateCode[i] == 0xFFFF)
			continue;

		txmode = HW_TX_RATE_TO_MODE(prTxMcsInfo->au2TxRateCode[i]);
		if (txmode >= ENUM_TX_MODE_NUM)
			txmode = ENUM_TX_MODE_NUM - 1;

		rate = HW_TX_RATE_TO_MCS(prTxMcsInfo->au2TxRateCode[i]);
		nsts = HW_TX_RATE_TO_NSS(prTxMcsInfo->au2TxRateCode[i]) + 1;
		stbc = HW_TX_RATE_TO_STBC(prTxMcsInfo->au2TxRateCode[i]);
		bw = prTxMcsInfo->aucTxBw[i];
		sgi = prTxMcsInfo->aucTxSgi[i];
		ldpc = prTxMcsInfo->aucTxLdpc[i];

#if (CFG_SUPPORT_CONNAC2X == 1)
		dcm = HW_TX_RATE_TO_DCM(prTxMcsInfo->au2TxRateCode[i]);
		ersu106t = HW_TX_RATE_TO_106T(prTxMcsInfo->au2TxRateCode[i]);

		if (dcm)
			rate = CONNAC2X_HW_TX_RATE_UNMASK_DCM(rate);
		if (ersu106t)
			rate = CONNAC2X_HW_TX_RATE_UNMASK_106T(rate);
#endif

		ucCnt = 0;
		ucPerSum = 0;
		u2RateCode = prTxMcsInfo->au2TxRateCode[i];
		for (j = 0; j < MCS_INFO_SAMPLE_CNT; j++) {
			if (u2RateCode == prTxMcsInfo->au2TxRateCode[j]) {
				ucPerSum += prTxMcsInfo->aucTxRatePer[j];
				ucCnt++;
				prTxMcsInfo->au2TxRateCode[j] = 0xFFFF;
				prTxMcsInfo->aucTxBw[j] = 0xFF;
				prTxMcsInfo->aucTxSgi[j] = 0xFF;
				prTxMcsInfo->aucTxLdpc[j] = 0xFF;
			}
		}

		if (txmode == TX_RATE_MODE_CCK)
			i4BytesWritten += kalScnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"%s, ", HW_TX_RATE_CCK_STR[rate & 0x3]);
		else if (txmode == TX_RATE_MODE_OFDM)
			i4BytesWritten += kalScnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"%s, ", nicHwRateOfdmStr(rate));
		else if ((txmode == TX_RATE_MODE_HTMIX) ||
			 (txmode == TX_RATE_MODE_HTGF))
			i4BytesWritten += kalScnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"MCS%d, ", rate);
		else
			i4BytesWritten += kalScnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"NSS%d_MCS%d, ", nsts, rate);

		i4BytesWritten += kalScnprintf(
		    pcCommand + i4BytesWritten,
		    i4TotalLen - i4BytesWritten,
		    "%s, ", (bw < 4) ? HW_TX_RATE_BW[bw] : HW_TX_RATE_BW[4]);

		if (txmode == TX_RATE_MODE_CCK)
			i4BytesWritten += kalScnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"%s, ", (rate < 4) ? "LP" : "SP");
		else if (txmode == TX_RATE_MODE_OFDM)
			;
		else if ((txmode == TX_RATE_MODE_HTMIX) ||
				(txmode == TX_RATE_MODE_HTGF) ||
				(txmode == TX_RATE_MODE_VHT) ||
				(txmode == TX_RATE_MODE_PLR))
			i4BytesWritten += kalScnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"%s, ", (sgi == 0) ? "LGI" : "SGI");
		else
			i4BytesWritten += kalScnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"%s, ",
				(sgi == 0) ?
				"SGI" : (sgi == 1 ? "MGI" : "LGI"));

		i4BytesWritten += kalScnprintf(
			pcCommand + i4BytesWritten, i4TotalLen - i4BytesWritten,
			"%s%s%s%s%s [PER: %02d%%]\t",
			(txmode <= ENUM_TX_MODE_NUM) ?
			HW_TX_MODE_STR[txmode] : "N/A",
#if (CFG_SUPPORT_CONNAC2X == 1)
			dcm ? ", DCM" : "", ersu106t ? ", 106t" : "",
#else
			"", "",
#endif
			stbc ? ", STBC, " : ", ",
			((ldpc == 0) ||
				(txmode == TX_RATE_MODE_CCK) ||
				(txmode == TX_RATE_MODE_OFDM)) ?
			"BCC" : "LDPC", ucPerSum/ucCnt);

		for (j = 0; j < ucCnt; j++)
			i4BytesWritten += kalScnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten, "*");

		i4BytesWritten += kalScnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten, "\n");

	}


	/* Output the RX MCS info */
	i4BytesWritten += kalScnprintf(pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten, "\nRx MCS:\n");

	/* connac2x_show_rx_rate_info() */
	prChipDbg = prAdapter->chip_info->prDebugOps;

	for (i = 0; i < MCS_INFO_SAMPLE_CNT; i++) {
		if (au4RxV0[i] == 0xFFFFFFFF)
			continue;

		u4RxV0 = au4RxV0[i];
		u4RxV1 = au4RxV1[i];
		u4RxV2 = au4RxV2[i];

		if (prChipDbg &&
			prChipDbg->show_rx_rate_info ==
			connac2x_show_rx_rate_info) {

			if (CONNAC2X_RX_DBG_INFO_GRP3(prAdapter)) {
				/* Rx DBG info from group 3 */
				goto GET_MCS_INFO_BIT_MASK_G3;
			} else {
				/* Rx DBG info from group 3 and group 5 */
				goto GET_MCS_INFO_BIT_MASK_G3_G5;
			}

		} else {
			goto GET_MCS_INFO_BIT_MASK_LEGACY;
		}


GET_MCS_INFO_BIT_MASK_G3:
		/* u4RxV0: Group3 PRXV0[0:31] */
		/* P-RXV0 */
		rate = (u4RxV0 & CONNAC2X_RX_VT_RX_RATE_MASK)
				>> CONNAC2X_RX_VT_RX_RATE_OFFSET;
		nsts = ((u4RxV0 & CONNAC2X_RX_VT_NSTS_MASK)
				>> CONNAC2X_RX_VT_NSTS_OFFSET);
		ldpc = u4RxV0 & CONNAC2X_RX_VT_LDPC;
		frmode =
			(u4RxV0 & CONNAC2X_RX_VT_FR_MODE_MASK_V2)
				>> CONNAC2X_RX_VT_FR_MODE_OFFSET_V2;
		sgi = (u4RxV0 & CONNAC2X_RX_VT_SHORT_GI_MASK_V2)
				>> CONNAC2X_RX_VT_SHORT_GI_OFFSET_V2;
		stbc = (u4RxV0 & CONNAC2X_RX_VT_STBC_MASK_V2)
				>> CONNAC2X_RX_VT_STBC_OFFSET_V2;
		txmode =
			(u4RxV0 & CONNAC2X_RX_VT_RX_MODE_MASK_V2)
				>> CONNAC2X_RX_VT_RX_MODE_OFFSET_V2;
		mu = (u4RxV0 & CONNAC2X_RX_VT_MU);
		dcm = (u4RxV0 & CONNAC2X_RX_VT_DCM);

		if (mu == 0)
			nsts += 1;

		goto GET_MCS_INFO_OUTPUT_RX;


GET_MCS_INFO_BIT_MASK_G3_G5:
		/* u4RxV0: Group3 PRXV0[0:31] */
		/* u4RxV1: Group5 C-B-0[0:31] */
		/* u4RxV2: Group5 C-B-1[0:31] */

		/* P-RXV0 */
		rate = (u4RxV0 & CONNAC2X_RX_VT_RX_RATE_MASK)
				>> CONNAC2X_RX_VT_RX_RATE_OFFSET;
		nsts = ((u4RxV0 & CONNAC2X_RX_VT_NSTS_MASK)
				>> CONNAC2X_RX_VT_NSTS_OFFSET);
		ldpc = u4RxV0 & CONNAC2X_RX_VT_LDPC;

		/* C-B-0 */
		stbc = (u4RxV1 & CONNAC2X_RX_VT_STBC_MASK)
				>> CONNAC2X_RX_VT_STBC_OFFSET;
		txmode =
			(u4RxV1 & CONNAC2X_RX_VT_RX_MODE_MASK)
				>> CONNAC2X_RX_VT_RX_MODE_OFFSET;
		frmode =
			(u4RxV1 & CONNAC2X_RX_VT_FR_MODE_MASK)
				>> CONNAC2X_RX_VT_FR_MODE_OFFSET;
		sgi = (u4RxV1 & CONNAC2X_RX_VT_SHORT_GI_MASK)
				>> CONNAC2X_RX_VT_SHORT_GI_OFFSET;
		/* C-B-1 */
		groupid =
			(u4RxV2 & CONNAC2X_RX_VT_GROUP_ID_MASK)
				>> CONNAC2X_RX_VT_GROUP_ID_OFFSET;

		if (groupid && groupid != 63) {
			mu = 1;
		} else {
			mu = 0;
			nsts += 1;
		}

		goto GET_MCS_INFO_OUTPUT_RX;


GET_MCS_INFO_BIT_MASK_LEGACY:
		/* 1st Cycle RX_VT_RX_MODE : bit 12 - 14 */
		txmode = (u4RxV0 & RX_VT_RX_MODE_MASK)
			>> RX_VT_RX_MODE_OFFSET;

		/* 1st Cycle RX_VT_RX_RATE: bit 0 - 6 */
		rate = (u4RxV0 & RX_VT_RX_RATE_MASK)
			>> RX_VT_RX_RATE_OFFSET;

		/* 1st Cycle RX_VT_RX_FR_MODE: bit 15 - 16 */
		frmode = (u4RxV0 & RX_VT_FR_MODE_MASK)
			>> RX_VT_FR_MODE_OFFSET;

		/* 2nd Cycle RX_VT_NSTS: bit 27 - 29 */
		nsts = ((u4RxV1 & RX_VT_NSTS_MASK)
			>> RX_VT_NSTS_OFFSET);

		/* 1st Cycle RX_VT_STBC: bit 7 - 8 */
		stbc = (u4RxV0 & RX_VT_STBC_MASK)
			>> RX_VT_STBC_OFFSET;

		/* 1st Cycle RX_VT_SHORT_GI: bit 19 */
		sgi = u4RxV0 & RX_VT_SHORT_GI;

		/* 1st Cycle RX_VT_LDPC: bit 9 */
		ldpc = u4RxV0 & RX_VT_LDPC;

		/* 2nd Cycle RX_VT_GROUP_ID_MASK: bit 21 - 26 */
		groupid =
			(u4RxV1 & RX_VT_GROUP_ID_MASK)
				>> RX_VT_GROUP_ID_OFFSET;

		if (groupid && groupid != 63) {
			mu = 1;
		} else {
			mu = 0;
			nsts += 1;
		}

		goto GET_MCS_INFO_OUTPUT_RX;


GET_MCS_INFO_OUTPUT_RX:

		/* Distribution Calculation clear the same sample content */
		ucCnt = 0;
		for (j = 0; j < MCS_INFO_SAMPLE_CNT; j++) {
			if ((u4RxV0 & RX_MCS_INFO_MASK) ==
			    (au4RxV0[j] & RX_MCS_INFO_MASK)) {
				au4RxV0[j] = 0xFFFFFFFF;
				ucCnt++;
			}
		}

		if (prChipDbg &&
			prChipDbg->show_rx_rate_info ==
				connac2x_show_rx_rate_info) {

			if (txmode == TX_RATE_MODE_CCK)
				i4BytesWritten +=
					kalScnprintf(pcCommand + i4BytesWritten,
						i4TotalLen - i4BytesWritten,
						"%s, ", (rate < 4) ?
						HW_TX_RATE_CCK_STR[rate] :
						((rate < 8) ?
						HW_TX_RATE_CCK_STR[rate - 4] :
						HW_TX_RATE_CCK_STR[4]));
			else if (txmode == TX_RATE_MODE_OFDM)
				i4BytesWritten +=
					kalScnprintf(pcCommand + i4BytesWritten,
						i4TotalLen - i4BytesWritten,
						"%s, ",
						nicHwRateOfdmStr(rate));
			else if ((txmode == TX_RATE_MODE_HTMIX) ||
				 (txmode == TX_RATE_MODE_HTGF))
				i4BytesWritten +=
					kalScnprintf(pcCommand + i4BytesWritten,
						i4TotalLen - i4BytesWritten,
						"MCS%d, ", rate);
			else
				i4BytesWritten +=
					kalScnprintf(pcCommand + i4BytesWritten,
						i4TotalLen - i4BytesWritten,
						"%s%d_MCS%d, ",
						(stbc == 1) ? "NSTS" : "NSS",
						nsts, rate);

		} else {

			if (txmode == TX_RATE_MODE_CCK)
				i4BytesWritten += kalScnprintf(
					pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten, "%s, ",
					(rate < 4) ?
						HW_TX_RATE_CCK_STR[rate] :
						HW_TX_RATE_CCK_STR[4]);
			else if (txmode == TX_RATE_MODE_OFDM)
				i4BytesWritten += kalScnprintf(
					pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten, "%s, ",
					nicHwRateOfdmStr(rate));
			else if ((txmode == TX_RATE_MODE_HTMIX) ||
				 (txmode == TX_RATE_MODE_HTGF))
				i4BytesWritten += kalScnprintf(
					pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten,
					"MCS%d, ", rate);
			else
				i4BytesWritten += kalScnprintf(
					pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten,
					"NSS%d_MCS%d, ",
					nsts, rate);
		}

		i4BytesWritten +=
			kalScnprintf(pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten, "%s, ",
				(frmode < 4) ?
				HW_TX_RATE_BW[frmode] : HW_TX_RATE_BW[4]);

		if (txmode == TX_RATE_MODE_CCK)
			i4BytesWritten += kalScnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten, "%s, ",
				(rate < 4) ? "LP" : "SP");
		else if (txmode == TX_RATE_MODE_OFDM)
			;
		else if (txmode == TX_RATE_MODE_HTMIX ||
			 txmode == TX_RATE_MODE_HTGF ||
			 txmode == TX_RATE_MODE_VHT)
			i4BytesWritten += kalScnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten, "%s, ",
				(sgi == 0) ? "LGI" : "SGI");
		else
			i4BytesWritten +=
				kalScnprintf(pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten, "%s, ",
					(sgi == 0) ? "SGI" :
						(sgi == 1 ? "MGI" : "LGI"));

		i4BytesWritten +=
			kalScnprintf(pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten, "%s",
				(stbc == 0) ? "" : "STBC, ");

		if (prChipDbg &&
			prChipDbg->show_rx_rate_info ==
			connac2x_show_rx_rate_info) {

			if (CONNAC2X_RX_DBG_INFO_GRP3(prAdapter))
				i4BytesWritten +=
					kalScnprintf(pcCommand + i4BytesWritten,
						i4TotalLen - i4BytesWritten,
						"%s",
						(dcm == 0) ? "" : "DCM, ");

			if (mu) {
				if (CONNAC2X_RX_DBG_INFO_GRP3(prAdapter))
					i4BytesWritten += kalScnprintf(
						pcCommand + i4BytesWritten,
						i4TotalLen - i4BytesWritten,
						"%s, %s, %s\t",
						(txmode < ENUM_TX_MODE_NUM) ?
							HW_TX_MODE_STR[txmode] :
							"N/A",
						(ldpc == 0) ? "BCC" : "LDPC",
						"MU");
				else
					i4BytesWritten += kalScnprintf(
						pcCommand + i4BytesWritten,
						i4TotalLen - i4BytesWritten,
						"%s, %s, %s (%d)\t",
						(txmode < ENUM_TX_MODE_NUM) ?
						HW_TX_MODE_STR[txmode] : "N/A",
						(ldpc == 0) ?
							"BCC" : "LDPC",
						"MU", groupid);
			} else {
				i4BytesWritten +=
					kalScnprintf(pcCommand + i4BytesWritten,
						i4TotalLen - i4BytesWritten,
						"%s, %s\t",
						(txmode < ENUM_TX_MODE_NUM) ?
							HW_TX_MODE_STR[txmode] :
							"N/A",
						(ldpc == 0) ? "BCC" : "LDPC");
			}

		} else {

			if (mu) {
				i4BytesWritten += kalScnprintf(
					pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten,
					"%s, %s, %s (%d)\t",
					(txmode < ENUM_TX_MODE_NUM) ?
						HW_TX_MODE_STR[txmode] : "N/A",
					(ldpc == 0) ? "BCC" : "LDPC",
					"MU", groupid);
			} else {
				i4BytesWritten += kalScnprintf(
					pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten, "%s, %s\t",
					(txmode < ENUM_TX_MODE_NUM) ?
						HW_TX_MODE_STR[txmode] : "N/A",
					(ldpc == 0) ? "BCC" : "LDPC");
			}

		}

		/* Output the using times of this data rate */
		for (j = 0; j < ucCnt; j++)
			i4BytesWritten += kalScnprintf(
					pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten, "*");

		i4BytesWritten +=
			kalScnprintf(pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten, "\n");
	}

	return i4BytesWritten;
}

int32_t priv_driver_get_mcs_info(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4BytesWritten = 0, i4Argc = 0;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct PARAM_TX_MCS_INFO *prTxMcsInfo = NULL;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (prAdapter->rRxMcsInfoTimer.pfMgmtTimeOutFunc == NULL) {
		cnmTimerInitTimer(prAdapter,
			&prAdapter->rRxMcsInfoTimer,
			wlanRxMcsInfoMonitor,
			(unsigned long)NULL);
	}

	if (i4Argc >= 2) {

		if (strnicmp(apcArgv[1], "START", strlen("START")) == 0) {
			cnmTimerStartTimer(prAdapter,
			&prAdapter->rRxMcsInfoTimer, MCS_INFO_SAMPLE_PERIOD);
			prAdapter->fgIsMcsInfoValid = TRUE;

			i4BytesWritten += kalScnprintf(
					pcCommand + i4BytesWritten,
					i4TotalLen - i4BytesWritten,
					"\nStart the MCS Info Function\n");
			return i4BytesWritten;

		} else if (strnicmp(apcArgv[1], "STOP", strlen("STOP")) == 0) {
			cnmTimerStopTimer(prAdapter,
				&prAdapter->rRxMcsInfoTimer);
			prAdapter->fgIsMcsInfoValid = FALSE;

			i4BytesWritten += kalScnprintf(
					pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\nStop the MCS Info Function\n");
			return i4BytesWritten;

		} else
			goto warning;
	}

	if (prGlueInfo->prAdapter->fgIsMcsInfoValid != TRUE)
		goto warning;

	prTxMcsInfo = (struct PARAM_TX_MCS_INFO *)kalMemAlloc(
			sizeof(struct PARAM_TX_MCS_INFO), VIR_MEM_TYPE);
	if (!prTxMcsInfo) {
		DBGLOG(REQ, ERROR, "Allocate prTxMcsInfo failed!\n");
		i4BytesWritten = -1;
		goto out;
	}

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidTxQueryMcsInfo,
		prTxMcsInfo, sizeof(struct PARAM_TX_MCS_INFO),
		&u4BufLen, ucBssIndex);

	if (rStatus != WLAN_STATUS_SUCCESS)
		goto out;

	i4BytesWritten = priv_driver_last_sec_mcs_info(prGlueInfo->prAdapter,
			pcCommand, i4TotalLen, prTxMcsInfo);

	DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);

	goto out;

warning:

	i4BytesWritten += kalScnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"\nWARNING: Use GET_MCS_INFO [START/STOP]\n");

out:

	if (prTxMcsInfo)
		kalMemFree(prTxMcsInfo, VIR_MEM_TYPE,
			sizeof(struct PARAM_TX_MCS_INFO));

	return i4BytesWritten;
}
#endif /* CFG_WIFI_GET_MCS_INFO */

#if CFG_ENABLE_WIFI_DIRECT
int priv_driver_set_p2p_ps(struct net_device *prNetDev,
				  char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t ucRoleIdx;
	uint8_t ucBssIdx;
	uint32_t u4CTwindowMs;
	struct P2P_SPECIFIC_BSS_INFO *prP2pSpecBssInfo = NULL;
	struct PARAM_CUSTOM_OPPPS_PARAM_STRUCT *rOppPsParam = NULL;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc <= 2) {
		DBGLOG(REQ, ERROR,
		 "Expect param: <role_idx> <CTW>. argc=%d now\n", i4Argc);
		return -1;
	}

	if (kalkStrtou32(apcArgv[1], 0, &ucRoleIdx)) {
		DBGLOG(REQ, ERROR, "parse ucRoleIdx error\n");
		return -1;
	}

	if (kalkStrtou32(apcArgv[2], 0, &u4CTwindowMs)) {
		DBGLOG(REQ, ERROR, "parse u4CTwindowMs error\n");
		return -1;
	}

	/* get Bss Index from ndev */
	if (p2pFuncRoleToBssIdx(prAdapter, ucRoleIdx, &ucBssIdx) !=
		WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "can't find ucBssIdx\n");
		return -1;
	}

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIdx);
	if (!prBssInfo) {
		DBGLOG(REQ, ERROR, "can't find BssInfo %d\n", ucBssIdx);
		return -1;
	}

	if (!(prBssInfo->fgIsInUse) || (prBssInfo->eIftype != IFTYPE_P2P_GO)) {
		DBGLOG(REQ, ERROR, "wrong bss InUse=%d, iftype=%d\n",
			prBssInfo->fgIsInUse, prBssInfo->eIftype);
		return -1;
	}

	DBGLOG(REQ, DEBUG, "ucRoleIdx=%d, ucBssIdx=%d, u4CTwindowMs=%d\n",
		ucRoleIdx, ucBssIdx, u4CTwindowMs);

	if (u4CTwindowMs > 0)
		u4CTwindowMs |= BIT(7);	/* FW checks BIT(7) for enable */

	prP2pSpecBssInfo = prAdapter->rWifiVar.prP2pSpecificBssInfo[ucRoleIdx];
	rOppPsParam = &prP2pSpecBssInfo->rOppPsParam;
	rOppPsParam->u4CTwindowMs = u4CTwindowMs;
	rOppPsParam->ucBssIdx = ucBssIdx;

	rStatus = kalIoctl(prGlueInfo, wlanoidSetOppPsParam, rOppPsParam,
			sizeof(struct PARAM_CUSTOM_OPPPS_PARAM_STRUCT),
			&u4BufLen);

	return !(rStatus == WLAN_STATUS_SUCCESS);
}

int priv_driver_set_p2p_noa(struct net_device *prNetDev,
				   char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint8_t ucBssIdx;
	uint32_t ucRoleIdx;
	uint32_t u4NoaDurationMs;
	uint32_t u4NoaIntervalMs;
	uint32_t u4NoaCount;
	struct P2P_SPECIFIC_BSS_INFO *prP2pSpecBssInfo = NULL;
	struct PARAM_CUSTOM_NOA_PARAM_STRUCT *rNoaParam = NULL;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc <= 4) {
		DBGLOG(REQ, ERROR,
		  "SET_P2P_NOA <role_idx> <count> <interval> <duration>\n");
		return -1;
	}

	if (kalkStrtou32(apcArgv[1], 0, &ucRoleIdx)) {
		DBGLOG(REQ, ERROR, "parse ucRoleIdx error\n");
		return -1;
	}

	if (kalkStrtou32(apcArgv[2], 0, &u4NoaCount)) {
		DBGLOG(REQ, ERROR, "parse u4NoaCount error\n");
		return -1;
	}

	if (kalkStrtou32(apcArgv[3], 0, &u4NoaIntervalMs)) {
		DBGLOG(REQ, ERROR, "parse u4NoaIntervalMs error\n");
		return -1;
	}

	if (kalkStrtou32(apcArgv[4], 0, &u4NoaDurationMs)) {
		DBGLOG(REQ, ERROR, "parse u4NoaDurationMs error\n");
		return -1;
	}

	/* get Bss Index from ndev */
	if (p2pFuncRoleToBssIdx(prAdapter, ucRoleIdx, &ucBssIdx) !=
		WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "can't find ucBssIdx\n");
		return -1;
	}

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIdx);
	if (!prBssInfo) {
		DBGLOG(REQ, ERROR, "can't find BssInfo %d\n", ucBssIdx);
		return -1;
	}

	if (!(prBssInfo->fgIsInUse) || (prBssInfo->eIftype != IFTYPE_P2P_GO)) {
		DBGLOG(REQ, ERROR, "wrong bss InUse=%d, iftype=%d\n",
			prBssInfo->fgIsInUse, prBssInfo->eIftype);
		return -1;
	}

	DBGLOG(REQ, DEBUG,
		"RoleIdx=%d, BssIdx=%d, count=%d, interval=%d, duration=%d\n",
		ucRoleIdx, ucBssIdx, u4NoaCount, u4NoaIntervalMs,
		u4NoaDurationMs);

	prP2pSpecBssInfo = prAdapter->rWifiVar.prP2pSpecificBssInfo[ucRoleIdx];
	rNoaParam = &prP2pSpecBssInfo->rNoaParam;
	rNoaParam->u4NoaCount = u4NoaCount;
	rNoaParam->u4NoaIntervalMs = u4NoaIntervalMs;
	rNoaParam->u4NoaDurationMs = u4NoaDurationMs;
	rNoaParam->ucBssIdx = ucBssIdx;

	rStatus = kalIoctl(prGlueInfo, wlanoidSetNoaParam, rNoaParam,
			sizeof(struct PARAM_CUSTOM_NOA_PARAM_STRUCT),
			&u4BufLen);

	return !(rStatus == WLAN_STATUS_SUCCESS);
}
#endif /* CFG_ENABLE_WIFI_DIRECT */

int priv_driver_set_drv_ser(struct net_device *prNetDev,
				   char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0;
	int32_t i4BytesWritten = 0;
	uint32_t u4Num = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc <= 0) {
		DBGLOG(REQ, ERROR, "Argc(%d) ERR: Set driver SER\n", i4Argc);
		return -1;
	}

	rStatus = kalIoctl(prGlueInfo, wlanoidSetDrvSer,
			   (void *)&u4Num, sizeof(uint32_t), &u4BufLen);

	i4BytesWritten += kalSnprintf(pcCommand, i4TotalLen,
				   "trigger driver SER\n");
	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%d)\n", rStatus);
		return -1;
	}

	return i4BytesWritten;
}

#ifdef UT_TEST_MODE
int priv_driver_run_ut(struct net_device *prNetDev,
		       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t  *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t u4Ret = 0;
	uint32_t u4Input = 0;

	ASSERT(prNetDev);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo || !prGlueInfo->prAdapter) {
		DBGLOG(REQ, ERROR, "prGlueInfo or prAdapter is NULL\n");
		return -1;
	}

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc < 2) {
		DBGLOG(REQ, ERROR, "Argc(%d) ERR: RUN_UT COMMAND\n", i4Argc);
		return -1;
	}

	if (strlen(apcArgv[1]) == strlen("all") &&
		   strnicmp(apcArgv[1], "all", strlen("all")) == 0)
		testRunAllTestCases(prGlueInfo->prAdapter);
	else if (i4Argc >= 3) {
		if (strlen(apcArgv[1]) == strlen("tc") &&
		    strnicmp(apcArgv[1], "tc", strlen("tc")) == 0) {
			u4Ret = kalkStrtou32(apcArgv[2], 0, &u4Input);
			if (u4Ret) {
				DBGLOG(REQ, ERROR, "parse error u4Ret=%d\n",
				       u4Ret);
				return -1;
			}
			testRunTestCase(prGlueInfo->prAdapter, u4Input);

		} else if (strlen(apcArgv[1]) == strlen("group") &&
			   strnicmp(apcArgv[1], "group",
				    strlen("group")) == 0) {
			testRunGroupTestCases(prGlueInfo->prAdapter,
					      apcArgv[2]);

		} else if (strlen(apcArgv[1]) == strlen("list") &&
			   strnicmp(apcArgv[1], "list", strlen("list")) == 0) {
			if (strlen(apcArgv[2]) == strlen("all") &&
			    strnicmp(apcArgv[2], "all", strlen("all")) == 0) {
				testRunAllTestCaseLists(prGlueInfo->prAdapter);
			} else {
				u4Ret = kalkStrtou32(apcArgv[2], 0, &u4Input);
				if (u4Ret) {
					DBGLOG(REQ, ERROR,
					       "parse error u4Ret=%d\n", u4Ret);
					return -1;
				}
				testRunTestCaseList(prGlueInfo->prAdapter,
						    u4Input);
			}
		}
	}

	return 0;
}
#endif /* UT_TEST_MODE */

int priv_driver_set_amsdu_num(struct net_device *prNetDev,
				     char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0;
	int32_t i4BytesWritten = 0;
	int32_t u4Ret = 0;
	uint32_t u4Num = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc <= 1) {
		DBGLOG(REQ, ERROR, "Argc(%d) ERR: Sw Amsdu Num\n", i4Argc);
		return -1;
	}

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Num);
	if (u4Ret)
		DBGLOG(REQ, ERROR, "parse amsdu num error u4Ret=%d\n", u4Ret);

	rStatus = kalIoctl(prGlueInfo, wlanoidSetAmsduNum,
			   (void *)&u4Num, sizeof(uint32_t), &u4BufLen);

	i4BytesWritten += kalSnprintf(pcCommand, i4TotalLen,
				   "Set Sw Amsdu Num:%u\n", u4Num);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%d)\n", rStatus);
		return -1;
	}

	return i4BytesWritten;

}

int priv_driver_set_amsdu_size(struct net_device *prNetDev,
				      char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0;
	int32_t i4BytesWritten = 0;
	int32_t u4Ret = 0;
	uint32_t u4Size = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc <= 1) {
		DBGLOG(REQ, ERROR, "Argc(%d) ERR: Sw Amsdu Max Size\n", i4Argc);
		return -1;
	}

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Size);
	if (u4Ret)
		DBGLOG(REQ, ERROR, "parse amsdu size error u4Ret=%d\n", u4Ret);

	rStatus = kalIoctl(prGlueInfo, wlanoidSetAmsduSize,
			   (void *)&u4Size, sizeof(uint32_t), &u4BufLen);

	i4BytesWritten += kalSnprintf(pcCommand, i4TotalLen,
				   "Set Sw Amsdu Max Size:%u\n", u4Size);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%d)\n", rStatus);
		return -1;
	}

	return i4BytesWritten;

}

#if CFG_WMT_RESET_API_SUPPORT
int priv_driver_trigger_whole_chip_reset(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

#if CFG_MTK_ANDROID_WMT && !CFG_SUPPORT_CONNAC1X
	if (get_wifi_process_status()) {
		DBGLOG(REQ, WARN, "wifi on/off is ongoing, skip reset cmd\n");
		return -1;
	}
#endif

	if (!wlanIsDriverReady(prGlueInfo,
			       WLAN_DRV_READY_CHECK_WLAN_ON |
			       WLAN_DRV_READY_CHECK_RESET |
			       WLAN_DRV_READY_CHECK_FAST_ON_OFF) ||
	    kalIsResetOnEnd()) {
		DBGLOG(REQ, WARN, "driver is not ready\n");
		return -1;
	}

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	glSetRstReason(prGlueInfo->prAdapter, RST_CMD_TRIGGER);
#if CFG_SUPPORT_CONNAC1X
	GL_USER_DEFINE_RESET_TRIGGER(prGlueInfo->prAdapter,
			RST_CMD_TRIGGER, RST_FLAG_CHIP_RESET);
#else
	glSetRstReasonString(
		"cmd test trigger whole chip reset");
	glResetWholeChipResetTrigger(g_reason);
#endif

	return i4BytesWritten;
}

int priv_driver_trigger_wfsys_reset(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

#if CFG_MTK_ANDROID_WMT && !CFG_SUPPORT_CONNAC1X
	if (get_wifi_process_status()) {
		DBGLOG(REQ, WARN, "wifi on/off is ongoing, skip reset cmd\n");
		return -1;
	}
#endif

	if (!wlanIsDriverReady(prGlueInfo,
			       WLAN_DRV_READY_CHECK_WLAN_ON |
			       WLAN_DRV_READY_CHECK_RESET |
			       WLAN_DRV_READY_CHECK_FAST_ON_OFF) ||
	    kalIsResetOnEnd()) {
		DBGLOG(REQ, WARN, "driver is not ready\n");
		return -1;
	}

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

#if CFG_SUPPORT_CONNAC1X
	GL_USER_DEFINE_RESET_TRIGGER(prGlueInfo->prAdapter,
			RST_CMD_TRIGGER, RST_FLAG_CHIP_RESET);
#else
	GL_USER_DEFINE_RESET_TRIGGER(prGlueInfo->prAdapter,
			RST_CMD_TRIGGER, RST_FLAG_WF_RESET);
#endif

	return i4BytesWritten;
}
#endif

#if (CFG_SUPPORT_CONNAC2X == 1 || CFG_SUPPORT_CONNAC3X == 1)
int priv_driver_get_uwtbl(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int32_t u4Ret = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Index = 0;
	struct CHIP_DBG_OPS *prDbgOps;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Index);

	if (u4Ret)
		return -1;

	prDbgOps = prGlueInfo->prAdapter->chip_info->prDebugOps;

	if (prDbgOps->showUmacWtblInfo)
		return prDbgOps->showUmacWtblInfo(
			prGlueInfo->prAdapter, u4Index, pcCommand, i4TotalLen);
	else
		return -1;
}
#endif /* CFG_SUPPORT_CONNAC2X == 1 */

int priv_driver_show_txd_info(
		struct net_device *prNetDev,
		char *pcCommand,
		int i4TotalLen
)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t u4Ret = -1;
	int32_t idx = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	struct CHIP_DBG_OPS *prDbgOps;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prDbgOps = prGlueInfo->prAdapter->chip_info->prDebugOps;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	u4Ret = kalkStrtos32(apcArgv[1], 16, &idx);

	if (!u4Ret && prDbgOps && prDbgOps->showTxdInfo) {
		DBGLOG(HAL, DEBUG, "idx = %d 0x%x\n", idx, idx);
		prDbgOps->showTxdInfo(prGlueInfo->prAdapter, idx);
	}
	return i4BytesWritten;
}
#if (CONFIG_WLAN_SERVICE == 1)
int8_t *RxStatCommonUser[] = {
	/* common user stat info */
	"RxFifoFull:0x%08x\n",
#if (CFG_SUPPORT_CONNAC3X == 0) && (CFG_SUPPORT_CONNAC5X == 0)
	"AciHitLow:0x%08x\n",
	"AciHitHigh:0x%08x\n",
#endif
	"MuPktCnt:0x%08x\n",
	"SigMcs:0x%08x\n",
	"Sinr:0x%08x\n",
	"DrvRxCnt:0x%08x\n",
#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)
	"NeVarDb:0x%08x\n"
#endif
};

int8_t *RxStatPerUser[] = {
   /* per user stat info */
	"FreqOfstFromRx:0x%08x\n",
	"Snr:0x%08x\n",
	"FcsErrCnt:0x%08x\n"
};

int8_t *RxStatPerAnt[] = {
	/* per anternna stat info */
	"Rcpi:%d\n",
	"Rssi:%d\n",
	"FagcIbRssi:%d\n",
	"FagcWbRssi:%d\n",
	"InstIbRssi:%d\n",
	"InstWbRssi:%d\n",
#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)
	"AdcRssi:%d\n",
	"CcaIP:%d\n"
#endif
};

int8_t *RxStatPerBand[] = {
	/* per band stat info */
	"MacFcsErr:0x%08x\n",
	"MacMdy:0x%08x\n",
	"MacLenMis:0x%08x\n",
	"MacFcsOk:0x%08x\n",
	"PhyFcsErrCck:0x%08x\n",
	"PhyFcsErrOfdm:0x%08x\n",
	"PhyPdCck:0x%08x\n",
	"PhyPdOfdm:0x%08x\n",
	"PhySigErrCck:0x%08x\n",
	"PhySfdErrCck:0x%08x\n",
	"PhySigErrOfdm:0x%08x\n",
	"PhyTagErrOfdm:0x%08x\n",
	"PhyMdyCck:0x%08x\n",
	"PhyMdyOfdm:0x%08x\n",
#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1) /* band info v1*/
	"AciHitLow:0x%08x\n",
	"AciHitHigh:0x%08x\n",
	"PhyPdAlr:0x%08x\n",	/* band info v2*/
	"MacU2mMpdu:0x%08x\n"	/* band info v2*/
#endif
};

int32_t priv_driver_rx_stat_parser(
	uint8_t *dataptr,
	int i4TotalLen,
	char *pcCommand
)
{
#define	RX_STAT_TYPE_LEN_MAX	1000

	int32_t i4BytesWritten = 0;
	int32_t i4tmpContent = 0;
	int32_t i4TypeNum = 0, i4Type = 0, i4Version = 0;
	int32_t i = 0, j = 0, i4ItemMask = 0, i4TypeLen = 0, i4SubLen = 0;
	/*Get type num*/
	i4TypeNum = NTOHL(dataptr[3] << 24 | dataptr[2] << 16 |
	dataptr[1] << 8 | dataptr[0]);
	dataptr += 4;
	DBGLOG(REQ, LOUD, "i4TypeNum is %x\n", i4TypeNum);
	while (i4TypeNum) {
		i4TypeNum--;
		/*Get type*/
		i4Type = NTOHL(dataptr[3] << 24 | dataptr[2] << 16 |
		dataptr[1] << 8 | dataptr[0]);
		dataptr += 4;
		DBGLOG(REQ, LOUD, "i4Type is %x\n", i4Type);

		/*Get Version*/
		i4Version = NTOHL(dataptr[3] << 24 | dataptr[2] << 16 |
		dataptr[1] << 8 | dataptr[0]);
		dataptr += 4;
		DBGLOG(REQ, LOUD, "i4Version is %x\n", i4Version);

		/*Get Item Mask*/
		i4ItemMask = NTOHL(dataptr[3] << 24 | dataptr[2] << 16 |
		dataptr[1] << 8 | dataptr[0]);
		j = i4ItemMask;
		dataptr += 4;
		DBGLOG(REQ, LOUD, "i4ItemMask is %x\n", i4ItemMask);

		/*Get Len*/
		i4TypeLen = NTOHL(dataptr[3] << 24 | dataptr[2] << 16 |
		dataptr[1] << 8 | dataptr[0]);
		dataptr += 4;
		DBGLOG(REQ, LOUD, "i4TypeLen is %x\n", i4TypeLen);

		/* SANITY CHECK */
		if (i4TypeLen > RX_STAT_TYPE_LEN_MAX)
			return 0;

		/*Get Sub Len*/
		if (i4Type != 0) {
			while (j) {
				i++;
				j = j >> 1;
			}

			if (i != 0)
				i4SubLen = i4TypeLen / i;
		} else
			i4SubLen = i4TypeLen;

		i = 0;
		DBGLOG(REQ, LOUD, "i4SubLen is %x\n", i4SubLen);

		while (i4TypeLen) {
			while (i < i4SubLen) {
				/*Get Content*/
				i4tmpContent = NTOHL(dataptr[3] << 24 |
				dataptr[2] << 16 | dataptr[1] << 8 |
				dataptr[0]);
				DBGLOG(REQ, LOUD,
				"i4tmpContent is %x\n", i4tmpContent);

				/*log boundary is 0x7ff*/
				if (i4BytesWritten > 0x7B0) {
					DBGLOG(REQ, WARN,
						"%s:i4BytesWritten is 0x%x, limit is 0x%x\n",
						__func__,
						i4BytesWritten,
						IW_PRIV_GET_BUF_SIZE);
				}

				if (i4Type == 0) {
					if ((i/4) >=
						(sizeof(RxStatPerBand)/
						sizeof(int8_t *)))
						return 0;

					i4BytesWritten += kalSnprintf(
						pcCommand + i4BytesWritten,
						i4TotalLen, RxStatPerBand[i/4],
						i4tmpContent);
				} else if (i4Type == 1) {
					if ((i/4) >=
						(sizeof(RxStatPerAnt)/
						sizeof(int8_t *)))
						return 0;

					i4BytesWritten += kalSnprintf(
						pcCommand + i4BytesWritten,
						i4TotalLen, RxStatPerAnt[i/4],
						i4tmpContent);
				} else if (i4Type == 2) {
					if ((i/4) >=
						(sizeof(RxStatPerUser)/
						sizeof(int8_t *)))
						return 0;

					i4BytesWritten += kalSnprintf(
						pcCommand + i4BytesWritten,
						i4TotalLen, RxStatPerUser[i/4],
						i4tmpContent);
				} else {
					if ((i/4) >=
						(sizeof(RxStatCommonUser)/
						sizeof(int8_t *)))
						return 0;

					i4BytesWritten += kalSnprintf(
						pcCommand + i4BytesWritten,
						i4TotalLen,
						RxStatCommonUser[i/4],
						i4tmpContent);
				}
				i += 4;
				dataptr += 4;
			}
			i = 0;
			i4TypeLen -= i4SubLen;
		}
	}
	return i4BytesWritten;
}
#endif

int priv_driver_run_hqa(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int8_t *this_char = NULL;
#if (CONFIG_WLAN_SERVICE == 1)
	struct hqa_frame_ctrl local_hqa;
	bool IsShowRxStat = FALSE;
	bool IsAtCmd = FALSE;
	uint8_t *dataptr = NULL;
	uint8_t *oridataptr = NULL;
	int32_t datalen = 0;
	int32_t oridatalen = 0;
	int32_t ret = WLAN_STATUS_FAILURE;
	int16_t i2tmpVal = 0;
	int32_t i4tmpVal = 0;
#endif
	int32_t i = 0;

	ASSERT(prNetDev);
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo || !prGlueInfo->prAdapter) {
		DBGLOG(REQ, ERROR, "prGlueInfo or prAdapter is NULL\n");
		return -1;
	}
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

	/*Roll over "HQA ", handle xxx=y,y,y,y,y,y....*/
	/* iwpriv wlan0 driver HQA xxx=y,y,y,y,y,y.....*/
	this_char = kalStrStr(pcCommand, "HQA ");
	if (!this_char)
		return -1;
	this_char += strlen("HQA ");

	/*handle white space*/
	i = strspn(this_char, " ");
	this_char += i;

	DBGLOG(REQ, LOUD, "this_char is %s\n", this_char);
#if (CONFIG_WLAN_SERVICE == 1)
	if (this_char) {
		if (strncasecmp(this_char,
			"GetRXStatisticsAllNew",
			strlen("GetRXStatisticsAllNew")) == 0)
			IsShowRxStat = TRUE;

		if (strncasecmp(this_char,
			"AtCmd",
			strlen("AtCmd")) == 0)
			IsAtCmd = TRUE;

		local_hqa.type = 1;
		local_hqa.hqa_frame_comm.hqa_frame_string = this_char;

		KAL_ACQUIRE_MUTEX(prGlueInfo->prAdapter, MUTEX_HQA_TEST);
		ret = mt_agent_hqa_cmd_handler(&prGlueInfo->rService,
		&local_hqa);
		KAL_RELEASE_MUTEX(prGlueInfo->prAdapter, MUTEX_HQA_TEST);
	}

	if (ret != WLAN_STATUS_SUCCESS)
		return -1;

	datalen = NTOHS(local_hqa.hqa_frame_comm.hqa_frame_eth->length);

	if (datalen > SERV_IOCTLBUFF)
		datalen = SERV_IOCTLBUFF;

	dataptr = kalMemAlloc(datalen, VIR_MEM_TYPE);
	if (dataptr == NULL)
		return -1;

	/* Backup Original Ptr /Len for mem Free */
	oridataptr = dataptr;
	oridatalen = datalen;
	kalMemCopy(dataptr,
	local_hqa.hqa_frame_comm.hqa_frame_eth->data, datalen);

	DBGLOG(REQ, LOUD,
	"priv_driver_run_hqa datalen is %d\n", datalen);
	DBGLOG_MEM8(REQ, LOUD, dataptr, datalen);

	/*parsing ret 2 bytes*/
	if ((dataptr) && (datalen)) {
		i2tmpVal = dataptr[1] << 8 | dataptr[0];
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
		"Return : 0x%04x\n", i2tmpVal);

		datalen -= 2;
		dataptr += 2;
	} else {
		DBGLOG(REQ, ERROR,
		"priv_driver_run_hqa not support\n");
		kalMemFree(oridataptr, VIR_MEM_TYPE, oridatalen);
		return -1;
	}

	/*parsing remaining data n bytes ( 4 bytes per parameter)*/
	for (i = 0; i < datalen ; i += 4, dataptr += 4) {
		if ((dataptr) && (datalen)) {
			i4tmpVal = dataptr[3] << 24 | dataptr[2] << 16 |
			dataptr[1] << 8 | dataptr[0];
			if (IsAtCmd) {
				i4BytesWritten +=
				kalSnprintf(pcCommand + i4BytesWritten,
				i4TotalLen, "Parameter%d : 0x%08x\n",
				i/4,
				NTOHL(i4tmpVal));
			} else if (datalen == 4) {
				i4BytesWritten +=
				kalSnprintf(pcCommand + i4BytesWritten,
				i4TotalLen, "ExtId : 0x%08x\n", i4tmpVal);
			} else if (datalen == 8) {
				i4BytesWritten +=
				kalSnprintf(pcCommand + i4BytesWritten,
				i4TotalLen, "Band%d TX : 0x%08x\n", i/4,
				NTOHL(i4tmpVal));
			} else {
				if (IsShowRxStat) {
				i += datalen;
				i4BytesWritten +=
				priv_driver_rx_stat_parser(dataptr,
				i4TotalLen, pcCommand + i4BytesWritten);
				} else {
				i4BytesWritten +=
				kalSnprintf(pcCommand + i4BytesWritten,
				i4TotalLen, "id%d : 0x%08x\n", i/4,
				NTOHL(i4tmpVal));
				}
			}
		}
	}

	kalMemFree(oridataptr, VIR_MEM_TYPE, oridatalen);
#else
	DBGLOG(REQ, ERROR,
	"wlan_service not support\n");
#endif
	return i4BytesWritten;

}

#if (CFG_WLAN_ASSISTANT_NVRAM == 1)
int priv_driver_get_nvram(struct net_device *prNetDev,
			       char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret;
	int32_t i4ArgNum = 2;
	uint32_t u4Offset = 0;
	uint16_t u2Index = 0;
	struct PARAM_CUSTOM_EEPROM_RW_STRUCT rNvrRwInfo;
	struct WIFI_CFG_PARAM_STRUCT *prNvSet;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	kalMemZero(&rNvrRwInfo, sizeof(rNvrRwInfo));

	prNvSet = prGlueInfo->rRegInfo.prNvramSettings;
	ASSERT(prNvSet);


	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);


	if (i4Argc == i4ArgNum) {
		u4Ret = kalkStrtou16(apcArgv[1], 0, &u2Index);

		if (u4Ret)
			DBGLOG(REQ, DEBUG,
			       "parse get_nvram error (Index) u4Ret=%d\n",
			       u4Ret);


		DBGLOG(REQ, DEBUG, "Index is 0x%x\n", u2Index);

		/* NVRAM Check */
		if (prGlueInfo->fgNvramAvailable == TRUE)
			u4Offset += snprintf(pcCommand + u4Offset,
				(i4TotalLen - u4Offset),
				"NVRAM Version is[%d.%d.%d]\n",
				(prNvSet->u2Part1OwnVersion & 0x00FF),
				(prNvSet->u2Part1OwnVersion & 0xFF00) >> 8,
				(prNvSet->u2Part1PeerVersion & 0xFF));
		else {
			u4Offset += snprintf(pcCommand + u4Offset,
				i4TotalLen - u4Offset,
				"[WARNING] NVRAM is unavailable!\n");

			return (int32_t) u4Offset;
		}

		rNvrRwInfo.ucMethod = PARAM_EEPROM_READ_NVRAM;
		rNvrRwInfo.info.rNvram.u2NvIndex = u2Index;

		rStatus = kalIoctl(prGlueInfo, wlanoidQueryNvramRead,
				   &rNvrRwInfo, sizeof(rNvrRwInfo), &u4BufLen);

		DBGLOG(REQ, DEBUG, "rStatus %u\n", rStatus);
		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;

		u4Offset += snprintf(pcCommand + u4Offset,
			(i4TotalLen - u4Offset),
			"NVRAM [0x%02X] = %d (0x%02X)\n",
			(unsigned int)rNvrRwInfo.info.rNvram.u2NvIndex,
			(unsigned int)rNvrRwInfo.info.rNvram.u2NvData,
			(unsigned int)rNvrRwInfo.info.rNvram.u2NvData);

		DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);
	}

	return (int32_t)u4Offset;

}				/* priv_driver_get_nvram */

int priv_driver_set_nvram(struct net_device *prNetDev, char *pcCommand,
			int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret;
	int32_t i4ArgNum = 3;

	struct PARAM_CUSTOM_EEPROM_RW_STRUCT rNvRwInfo;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);

	kalMemZero(&rNvRwInfo, sizeof(rNvRwInfo));

	if (i4Argc >= i4ArgNum) {

		rNvRwInfo.ucMethod = PARAM_EEPROM_WRITE_NVRAM;

		u4Ret = kalkStrtou16(apcArgv[1], 0,
			&(rNvRwInfo.info.rNvram.u2NvIndex));
		if (u4Ret)
			DBGLOG(REQ, ERROR,
			       "parse set_nvram error (Add) Ret=%d\n",
			       u4Ret);

		u4Ret = kalkStrtou16(apcArgv[2], 0,
			&(rNvRwInfo.info.rNvram.u2NvData));
		if (u4Ret)
			DBGLOG(REQ, ERROR,
				"parse set_nvram error (Data) Ret=%d\n",
				u4Ret);

		rStatus = kalIoctl(prGlueInfo, wlanoidSetNvramWrite,
				   &rNvRwInfo, sizeof(rNvRwInfo), &u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;

	} else
		DBGLOG(INIT, ERROR,
					   "[Error]iwpriv wlanXX driver set_nvram [addr] [value]\n");


	return i4BytesWritten;

}
#endif

int priv_driver_support_nvram(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct WIFI_CFG_PARAM_STRUCT *prNvSet;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Argc = 0;
	int32_t i4ArgNum = 1;
	uint32_t u4Offset = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);

	if (i4Argc == i4ArgNum) {
		u4Offset += snprintf(pcCommand + u4Offset,
				(i4TotalLen - u4Offset),
				 "%d\n",
				prGlueInfo->fgNvramAvailable);

		if (prGlueInfo->fgNvramAvailable == TRUE) {
			prNvSet = prGlueInfo->rRegInfo.prNvramSettings;
			u4Offset += snprintf(pcCommand + u4Offset,
				(i4TotalLen - u4Offset),
				"NVRAM Version is[%d.%d.%d]\n",
				(prNvSet->u2Part1OwnVersion & 0x00FF),
				(prNvSet->u2Part1OwnVersion & 0xFF00) >> 8,
				(prNvSet->u2Part1PeerVersion & 0xFF));
		} else {
			u4Offset += snprintf(pcCommand + u4Offset,
					(i4TotalLen - u4Offset),
					"NVRAM nonsupport!\n");
		}
		DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);
	}
	return (int32_t)u4Offset;
}

int priv_driver_thermal_protect_enable(struct net_device *prNetDev,
		char *pcCommand, int i4TotalLen)
{

	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	uint8_t uParse = 0;
	uint32_t u4Parse = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret;
	struct EXT_CMD_THERMAL_PROTECT_ENABLE *ext_cmd_buf;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc != 7)
		return 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	ext_cmd_buf = kalMemAlloc(
			sizeof(struct EXT_CMD_THERMAL_PROTECT_ENABLE),
			VIR_MEM_TYPE);

	if (!ext_cmd_buf)
		return 0;

	u4Ret = kalkStrtou8(apcArgv[1], 0, &uParse);
	ext_cmd_buf->band_idx = uParse;
	u4Ret = kalkStrtou8(apcArgv[2], 0, &uParse);
	ext_cmd_buf->protection_type = uParse;
	u4Ret = kalkStrtou8(apcArgv[3], 0, &uParse);
	ext_cmd_buf->trigger_type = uParse;
	u4Ret = kalkStrtou32(apcArgv[4], 0, &u4Parse);
	ext_cmd_buf->trigger_temp = u4Parse;
	u4Ret = kalkStrtou32(apcArgv[5], 0, &u4Parse);
	ext_cmd_buf->restore_temp = u4Parse;
	u4Ret = kalkStrtou32(apcArgv[6], 0, &u4Parse);
	ext_cmd_buf->recheck_time = u4Parse;
	ext_cmd_buf->sub_cmd_id = THERMAL_PROTECT_ENABLE;

	rStatus = kalIoctl(prGlueInfo, wlanoidThermalProtectAct,
				ext_cmd_buf,
				sizeof(struct EXT_CMD_THERMAL_PROTECT_ENABLE),
				&u4BufLen);

	kalMemFree(ext_cmd_buf, VIR_MEM_TYPE,
				sizeof(struct EXT_CMD_THERMAL_PROTECT_ENABLE));
	return 1;
}

int priv_driver_thermal_protect_disable(struct net_device *prNetDev,
		char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	uint8_t uParse = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret;
	struct EXT_CMD_THERMAL_PROTECT_DISABLE *ext_cmd_buf;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc != 4)
		return 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	ext_cmd_buf = kalMemAlloc(
			sizeof(struct EXT_CMD_THERMAL_PROTECT_DISABLE),
			VIR_MEM_TYPE);

	if (!ext_cmd_buf)
		return 0;

	u4Ret = kalkStrtou8(apcArgv[1], 0, &uParse);
	ext_cmd_buf->band_idx = uParse;
	u4Ret = kalkStrtou8(apcArgv[2], 0, &uParse);
	ext_cmd_buf->protection_type = uParse;
	u4Ret = kalkStrtou8(apcArgv[3], 0, &uParse);
	ext_cmd_buf->trigger_type = uParse;
	ext_cmd_buf->sub_cmd_id = THERMAL_PROTECT_DISABLE;

	rStatus = kalIoctl(prGlueInfo, wlanoidThermalProtectAct, ext_cmd_buf,
		sizeof(struct EXT_CMD_THERMAL_PROTECT_DISABLE), &u4BufLen);

	kalMemFree(ext_cmd_buf, VIR_MEM_TYPE,
		sizeof(struct EXT_CMD_THERMAL_PROTECT_DISABLE));

	return 1;
}

int priv_driver_thermal_protect_duty_cfg(struct net_device *prNetDev,
		char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	uint8_t uParse = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret;
	struct EXT_CMD_THERMAL_PROTECT_DUTY_CFG *ext_cmd_buf;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc != 4)
		return 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	ext_cmd_buf = kalMemAlloc(
			sizeof(struct EXT_CMD_THERMAL_PROTECT_DUTY_CFG),
			VIR_MEM_TYPE);

	if (!ext_cmd_buf)
		return 0;

	u4Ret = kalkStrtou8(apcArgv[1], 0, &uParse);
	ext_cmd_buf->band_idx = uParse;
	u4Ret = kalkStrtou8(apcArgv[2], 0, &uParse);
	ext_cmd_buf->level_idx = uParse;
	u4Ret = kalkStrtou8(apcArgv[3], 0, &uParse);
	ext_cmd_buf->duty = uParse;

	ext_cmd_buf->sub_cmd_id = THERMAL_PROTECT_DUTY_CONFIG;

	rStatus = kalIoctl(prGlueInfo, wlanoidThermalProtectAct, ext_cmd_buf,
				sizeof(struct EXT_CMD_THERMAL_PROTECT_DUTY_CFG),
				&u4BufLen);

	kalMemFree(ext_cmd_buf, VIR_MEM_TYPE,
			sizeof(struct EXT_CMD_THERMAL_PROTECT_DUTY_CFG));
	return 1;
}

int priv_driver_thermal_protect_info(struct net_device *prNetDev,
		char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	uint8_t uParse = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret;
	struct EXT_CMD_THERMAL_PROTECT_INFO *ext_cmd_buf;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc != 2)
		return 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	ext_cmd_buf = kalMemAlloc(
			sizeof(struct EXT_CMD_THERMAL_PROTECT_INFO),
			VIR_MEM_TYPE);

	if (!ext_cmd_buf)
		return 0;

	u4Ret = kalkStrtou8(apcArgv[1], 0, &uParse);
	ext_cmd_buf->band_idx = uParse;

	ext_cmd_buf->sub_cmd_id = THERMAL_PROTECT_MECH_INFO;

	rStatus = kalIoctl(prGlueInfo, wlanoidThermalProtectAct, ext_cmd_buf,
				sizeof(struct EXT_CMD_THERMAL_PROTECT_INFO),
				&u4BufLen);

	kalMemFree(ext_cmd_buf, VIR_MEM_TYPE,
			sizeof(struct EXT_CMD_THERMAL_PROTECT_INFO));
	return 1;
}

int priv_driver_thermal_protect_duty_info(struct net_device *prNetDev,
		char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	uint8_t uParse = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret;
	struct EXT_CMD_THERMAL_PROTECT_DUTY_INFO *ext_cmd_buf;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc %d\n", i4Argc);

	if (i4Argc != 2)
		return 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	ext_cmd_buf = kalMemAlloc(
			sizeof(struct EXT_CMD_THERMAL_PROTECT_DUTY_INFO),
			VIR_MEM_TYPE);

	if (!ext_cmd_buf)
		return 0;

	u4Ret = kalkStrtou8(apcArgv[1], 0, &uParse);
	ext_cmd_buf->band_idx = uParse;

	ext_cmd_buf->sub_cmd_id = THERMAL_PROTECT_DUTY_INFO;

	rStatus = kalIoctl(prGlueInfo, wlanoidThermalProtectAct, ext_cmd_buf,
			sizeof(struct EXT_CMD_THERMAL_PROTECT_DUTY_INFO),
			&u4BufLen);

	kalMemFree(ext_cmd_buf, VIR_MEM_TYPE,
			sizeof(struct EXT_CMD_THERMAL_PROTECT_DUTY_INFO));
	return 1;
}

int priv_driver_thermal_protect_state_act(struct net_device *prNetDev,
		char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	uint8_t uParse = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret;
	struct EXT_CMD_THERMAL_PROTECT_STATE_ACT *ext_cmd_buf;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc != 5)
		return 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	ext_cmd_buf = kalMemAlloc(
			sizeof(struct EXT_CMD_THERMAL_PROTECT_STATE_ACT),
			VIR_MEM_TYPE);

	if (!ext_cmd_buf)
		return 0;

	u4Ret = kalkStrtou8(apcArgv[1], 0, &uParse);
	ext_cmd_buf->band_idx = uParse;
	u4Ret = kalkStrtou8(apcArgv[2], 0, &uParse);
	ext_cmd_buf->protect_type = uParse;
	u4Ret = kalkStrtou8(apcArgv[3], 0, &uParse);
	ext_cmd_buf->trig_type = uParse;
	u4Ret = kalkStrtou8(apcArgv[4], 0, &uParse);
	ext_cmd_buf->state = uParse;

	ext_cmd_buf->sub_cmd_id = THERMAL_PROTECT_STATE_ACT;

	rStatus = kalIoctl(prGlueInfo, wlanoidThermalProtectAct, ext_cmd_buf,
			sizeof(struct EXT_CMD_THERMAL_PROTECT_STATE_ACT),
			&u4BufLen);

	kalMemFree(ext_cmd_buf, VIR_MEM_TYPE,
			sizeof(struct EXT_CMD_THERMAL_PROTECT_STATE_ACT));
	return 1;
}

int priv_driver_get_hapd_channel(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct BSS_INFO *prAisBssInfo = NULL;
	int32_t i4BytesWritten = 0;
	uint8_t ucChannel;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto error;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	prAisBssInfo = aisGetConnectedBssInfo(prAdapter);
	if (!prAisBssInfo) {
		DBGLOG(REQ, WARN, "bss is not active\n");
		/* AUTO */
		ucChannel = 0;
	} else {
		DBGLOG(REQ, DEBUG,
			"STA operating channel: %d, band: %d, conn state: %d",
			prAisBssInfo->ucPrimaryChannel,
			prAisBssInfo->eBand,
			prAisBssInfo->eConnectionState);
		ucChannel = prAisBssInfo->ucPrimaryChannel;
	}

	i4BytesWritten = kalSnprintf(
		pcCommand, i4TotalLen, "%d", ucChannel);

	DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);

	return i4BytesWritten;

error:
	return -1;
}

#if (CFG_SUPPORT_802_11BE_EPCS == 1)
int priv_driver_epcs_send(struct net_device *prNetDev, char *pcCommand,
		int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	uint8_t *pucType = NULL;
	uint8_t ucBssIndex = 0;

	if ((kalStrnLen(pcCommand, i4TotalLen) > kalStrLen(CMD_EPCS_SEND))
		&& (strnicmp(pcCommand + kalStrLen(CMD_EPCS_SEND),
		" type=", 6) == 0)) {
		pucType = pcCommand + kalStrLen(CMD_EPCS_SEND) + 6;
		DBGLOG(REQ, DEBUG,
			"SEND_EPCS, type=%s\r\n", pucType);
	} else {
		DBGLOG(REQ, DEBUG,
			"wrong format! expected foramt: EPCS_SEND type=3");
		return -EFAULT;
	}

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo)
		return -EFAULT;

	ucBssIndex = wlanGetBssIdx(prNetDev);
	if (!IS_BSS_INDEX_VALID(ucBssIndex))
		return -EINVAL;

	DBGLOG(REQ, DEBUG, "ucBssIndex = %d\n", ucBssIndex);

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSendEpcs,
			pucType, kalStrLen(pucType), &u4BufLen, ucBssIndex);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%d)\r\n", rStatus);
		return -1;
	}

	return i4BytesWritten;

}
#endif /* CFG_SUPPORT_802_11BE_EPCS */

#if CFG_AP_80211KVR_INTERFACE
int32_t MulAPAgentMontorSendMsg(uint16_t msgtype,
	void *pvmsgbuf, int32_t i4TotalLen)
{
	struct sk_buff *skb;
	struct nlmsghdr *nlh;
	int32_t i4Ret = 0;

	DBGLOG(REQ, LOUD, "send netlink msg start\n");
	DBGLOG(INIT, TRACE, "msg len == %d", i4TotalLen);
	skb = nlmsg_new(i4TotalLen, 0);
	if (!skb) {
		DBGLOG(REQ, ERROR, "netlink alloc failed\n");
		return -1;
	}

	nlh = nlmsg_put(skb, 0, 0, NLMSG_DONE, i4TotalLen, 0);
	if (nlh == NULL) {
		DBGLOG(REQ, ERROR, "netlink msg put failed!\n");
		kfree_skb(skb);
		return -1;
	}

	NETLINK_CB(skb).dst_group = 5;
	NETLINK_CB(skb).portid = 0;
	nlh->nlmsg_type = msgtype;
	memcpy(NLMSG_DATA(nlh), pvmsgbuf, i4TotalLen);
	i4Ret = netlink_broadcast(nl_sk, skb, 0, 5, GFP_KERNEL);

	if (i4Ret < 0) {
		DBGLOG(REQ, ERROR,
			"netlink sendmsg failed,msgtype is %x, ret is %d\n",
			msgtype, i4Ret);
		return i4Ret;
	}

	DBGLOG(REQ, LOUD, "send netlink msg success!\n");
	return i4Ret;
}

int32_t priv_driver_MulAPAgent_bss_status_report(
					struct net_device *prNetDev,
					char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int8_t *this_char = NULL;
	uint32_t u4Ret = 0;
	uint8_t ucParam = 0;
	uint8_t ucRoleIdx = 0;
	uint8_t ucBssIdx = 0;
	struct BSS_INFO *prBssInfo = NULL;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	/* get command */
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	/* get param */
	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		goto error;
	this_char++;
	DBGLOG(REQ, LOUD, "string = %s\n", this_char);
	u4Ret = kalkStrtou8(this_char, 0, &ucParam);
	DBGLOG(REQ, LOUD, "u4Ret = %d, ucParam = %d\n", u4Ret, ucParam);
	if (u4Ret != 0) {
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX driver %s=[0|1]\n", CMD_BSS_REPORT_INFO);
		goto error;
	}
	/* get Bss Index from ndev */
	if (mtk_Netdev_To_RoleIdx(prGlueInfo,
			prGlueInfo->prP2PInfo[1]->prDevHandler,
			&ucRoleIdx) != 0)
		goto error;
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter,
			ucRoleIdx, &ucBssIdx) != WLAN_STATUS_SUCCESS)
		goto error;
	DBGLOG(REQ, DEBUG, "ucRoleIdx = %d\n", ucRoleIdx);
	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIdx);
	if (!prBssInfo) {
		DBGLOG(REQ, WARN, "bss is not active\n");
		goto error;
	}
	p2pFunMulAPAgentBssStatusNotification(prAdapter, prBssInfo);

	return i4BytesWritten;
error:
	return -1;
}

int32_t priv_driver_MulAPAgent_bss_report_info(
					struct net_device *prNetDev,
					char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int8_t *this_char = NULL;
	uint32_t u4Ret = 0;
	uint8_t ucParam = 0;
	uint8_t ucRoleIdx = 0;
	uint8_t ucBssIdx = 0;
	int32_t i4Ret = 0;
	struct BSS_INFO *prBssInfo = NULL;
	struct T_MULTI_AP_BSS_METRICS_RESP sBssMetricsResp;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto error;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	/* get command */
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	/* get param */
	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		goto error;
	this_char++;
	DBGLOG(REQ, LOUD, "string = %s\n", this_char);
	u4Ret = kalkStrtou8(this_char, 0, &ucParam);
	DBGLOG(REQ, LOUD, "u4Ret = %d, ucParam = %d\n", u4Ret, ucParam);
	if (u4Ret != 0) {
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX driver %s=[0|1]\n", CMD_BSS_REPORT_INFO);
		goto error;
	}

	/* get Bss Index from ndev */
	if (mtk_Netdev_To_RoleIdx(prGlueInfo,
			prGlueInfo->prP2PInfo[1]->prDevHandler,
			&ucRoleIdx) != 0)
		goto error;
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter,
			ucRoleIdx, &ucBssIdx) != WLAN_STATUS_SUCCESS)
		goto error;
	DBGLOG(REQ, TRACE, "ucRoleIdx = %d\n", ucRoleIdx);

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIdx);
	if (!prBssInfo) {
		DBGLOG(REQ, WARN, "bss is not active\n");
		goto error;
	}
#if CFG_SUPPORT_TRAFFIC_REPORT && CFG_WIFI_SUPPORT_NOISE_HISTOGRAM
	schedule_delayed_work(
		&prAdapter->prGlueInfo->rChanNoiseControlWork, 0);
#endif

	/* 1. BSS Measurement */
	/* Interface Index */
	i4Ret = sscanf(prGlueInfo->prP2PInfo[1]->prDevHandler->name,
		"ap%u", &sBssMetricsResp.uIfIndex);
	if (i4Ret != 1)
		DBGLOG(P2P, WARN, "read sap index fail: %d\n", i4Ret);

	COPY_MAC_ADDR(sBssMetricsResp.mBssid, prBssInfo->aucBSSID);
	sBssMetricsResp.u8Channel = prBssInfo->ucPrimaryChannel;
	sBssMetricsResp.u16AssocStaNum =
		bssGetClientCount(prAdapter, prBssInfo);
	sBssMetricsResp.u8ChanUtil = prBssInfo->u4ChanUtil;
	sBssMetricsResp.iChanNoise = prBssInfo->i4NoiseHistogram;

	DBGLOG(REQ, TRACE,
		"[SAP_Test] uIfIndex = %u\n", sBssMetricsResp.uIfIndex);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] mBssid = " MACSTR "\n",
		MAC2STR(sBssMetricsResp.mBssid));
	DBGLOG(REQ, TRACE,
		"[SAP_Test] u8Channel = %d\n", sBssMetricsResp.u8Channel);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] u16AssocStaNum = %d\n",
		sBssMetricsResp.u16AssocStaNum);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] u8ChanUtil = %d\n", sBssMetricsResp.u8ChanUtil);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] iChanNoise = %d\n", sBssMetricsResp.iChanNoise);

	i4Ret = MulAPAgentMontorSendMsg(
		EV_WLAN_MULTIAP_BSS_METRICS_RESPONSE,
		&sBssMetricsResp, sizeof(sBssMetricsResp));
	if (i4Ret < 0) {
		DBGLOG(AAA, ERROR,
			"EV_WLAN_MULTIAP_BSS_METRICS_RESPONSE nl send msg failed!\n");
		return i4Ret;
	}

	return i4BytesWritten;

error:
	return -1;
}

int32_t priv_driver_MulAPAgent_sta_report_info(
					struct net_device *prNetDev,
					char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int32_t i4Ret = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int8_t *this_char = NULL;
	uint8_t aucMacAddr[MAC_ADDR_LEN];
	uint8_t ucRoleIdx = 0;
	uint8_t ucBssIdx = 0;
	struct BSS_INFO *prBssInfo = NULL;
	struct STA_RECORD *prStaRec = NULL;
	u_int32_t txmode, rate, frmode, sgi, nsts, groupid;
	uint32_t *au4RxV;
	u_int16_t u2RateCode = 0;
	u_int32_t u4BufLen = 0;
	u_int8_t ucWlanIndex, i;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	struct PARAM_GET_STA_STATISTICS *prQueryStaStatistics = NULL;
	struct PARAM_HW_WLAN_INFO *prHwWlanInfo = NULL;
	struct T_MULTI_AP_STA_ASSOC_METRICS_RESP *sStaAssocMetricsResp = NULL;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE) {
		i4BytesWritten = -1;
		goto exit;
	}
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	/* get command */
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD,
		"argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	/* get param */
	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char) {
		i4BytesWritten = -1;
		goto exit;
	}
	this_char++;
	DBGLOG(REQ, LOUD, "string = %s\n", this_char);
	i4Ret = wlanHwAddrToBin(this_char, &aucMacAddr[0]);
	if (i4Ret < 0) {
		DBGLOG(INIT, ERROR,
				"iwpriv wlanXX driver %s=STA_MAC\n",
				CMD_STA_REPORT_INFO);
		i4BytesWritten = -1;
		goto exit;
	}

	/* get Bss Index from ndev */
	if (mtk_Netdev_To_RoleIdx(prGlueInfo,
			prGlueInfo->prP2PInfo[1]->prDevHandler,
			&ucRoleIdx) != 0) {
		i4BytesWritten = -1;
		goto exit;
	}
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter,
			ucRoleIdx, &ucBssIdx) != WLAN_STATUS_SUCCESS) {
		i4BytesWritten = -1;
		goto exit;
	}
	DBGLOG(REQ, DEBUG, "ucRoleIdx = %d\n", ucRoleIdx);
	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIdx);
	if (!prBssInfo) {
		DBGLOG(REQ, WARN, "bss is not active\n");
		i4BytesWritten = -1;
		goto exit;
	}

	/* get Station Record */
	prStaRec = bssGetClientByMac(prGlueInfo->prAdapter,
		prBssInfo, aucMacAddr);
	if (prStaRec == NULL) {
		DBGLOG(REQ, WARN, "can't find station\n");
		i4BytesWritten = -1;
		goto exit;
	}

	/* Get WTBL info */
	prHwWlanInfo = (struct PARAM_HW_WLAN_INFO *)
		kalMemAlloc(sizeof(struct PARAM_HW_WLAN_INFO),
		VIR_MEM_TYPE);
	if (!prHwWlanInfo) {
		DBGLOG(REQ, ERROR,
			"Allocate memory for prHwWlanInfo failed!\n");
		i4BytesWritten = -1;
		goto exit;
	}

	prHwWlanInfo->u4Index = prStaRec->ucWlanIndex;
	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidQueryWlanInfo,
		prHwWlanInfo, sizeof(struct PARAM_HW_WLAN_INFO),
		&u4BufLen, ucBssIdx);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "Query prHwWlanInfo failed!\n");
		i4BytesWritten = -1;
		goto exit;
	}

	/* Get Statistics info */
	prQueryStaStatistics = (struct PARAM_GET_STA_STATISTICS *)
		kalMemAlloc(sizeof(struct PARAM_GET_STA_STATISTICS),
		VIR_MEM_TYPE);
	if (!prQueryStaStatistics) {
		DBGLOG(REQ, ERROR,
			"Allocate memory for prQueryStaStatistics failed!\n");
		i4BytesWritten = -1;
		goto exit;
	}

	ucWlanIndex = prStaRec->ucWlanIndex;
	COPY_MAC_ADDR(prQueryStaStatistics->aucMacAddr, aucMacAddr);

	DBGLOG(REQ, DEBUG, "ucWlanIndex = %d\n", ucWlanIndex);
	DBGLOG(REQ, DEBUG,
		"Query "MACSTR"\n", MAC2STR(prQueryStaStatistics->aucMacAddr));
	rStatus = kalIoctlByBssIdx(prGlueInfo,
				wlanoidQueryStaStatistics, prQueryStaStatistics,
				sizeof(struct PARAM_GET_STA_STATISTICS),
				&u4BufLen, ucBssIdx);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "Query prQueryStaStatistics failed!\n");
		i4BytesWritten = -1;
		goto exit;
	}

	sStaAssocMetricsResp = (struct T_MULTI_AP_STA_ASSOC_METRICS_RESP *)
			kalMemAlloc(sizeof(
				struct T_MULTI_AP_STA_ASSOC_METRICS_RESP),
			VIR_MEM_TYPE);
	if (sStaAssocMetricsResp == NULL) {
		DBGLOG(INIT, ERROR, "alloc memory fail\n");
		i4BytesWritten = -1;
		goto exit;
	}

	/*2. Associated STA Measurement */
	/* Interface Index */
	i4Ret = sscanf(prGlueInfo->prP2PInfo[1]->prDevHandler->name,
		"ap%u", &sStaAssocMetricsResp->uIfIndex);
	if (i4Ret != 1)
		DBGLOG(P2P, WARN, "read sap index fail: %d\n", i4Ret);

	au4RxV = prStaRec->au4RxV;
	COPY_MAC_ADDR(sStaAssocMetricsResp->mBssid, prBssInfo->aucBSSID);
	COPY_MAC_ADDR(sStaAssocMetricsResp->mStaMac, prStaRec->aucMacAddr);
	sStaAssocMetricsResp->uBytesSent = prStaRec->u8TotalTxBytes;
	sStaAssocMetricsResp->uBytesRecv = prStaRec->u8TotalRxBytes;
	sStaAssocMetricsResp->uPktsSent =
		prQueryStaStatistics->u4TransmitCount;
	sStaAssocMetricsResp->uPktsRecv = prStaRec->u8TotalRxPkts;
	sStaAssocMetricsResp->uPktsTxError =
		prQueryStaStatistics->u4TransmitFailCount;
	sStaAssocMetricsResp->uPktsRxError = 0;
	sStaAssocMetricsResp->uRetransCnt = 0;
	sStaAssocMetricsResp->iRssi =
		RCPI_TO_dBm((au4RxV[3] & RX_VT_RCPI0_MASK)
		>> RX_VT_RCPI0_OFFSET);

	/* TxPhyRate */
	for (i = 0; i < AUTO_RATE_NUM; i++) {
		txmode =
			HW_TX_RATE_TO_MODE(
			prHwWlanInfo->rWtblRateInfo.au2RateCode[i]);
		if (txmode >= ENUM_TX_MODE_NUM)
			txmode = ENUM_TX_MODE_NUM - 1;

		rate =
			HW_TX_RATE_TO_MCS(
			prHwWlanInfo->rWtblRateInfo.au2RateCode[i]);
		nsts =
			HW_TX_RATE_TO_NSS(
			prHwWlanInfo->rWtblRateInfo.au2RateCode[i]) + 1;
		frmode = prHwWlanInfo->rWtblPeerCap.ucFrequencyCapability;
		sgi = priv_driver_get_sgi_info(&prHwWlanInfo->rWtblPeerCap);

		if (prHwWlanInfo->rWtblRateInfo.ucRateIdx != i)
			continue;
		else {
			u2RateCode = nicRateInfo2RateCode(txmode, rate);
			if (u2RateCode > 0) {
				sStaAssocMetricsResp->uPhyTxRate =
				nicRateCode2PhyRate(u2RateCode,
					frmode + 4, sgi,
					nsts - 1) / 10;
			} else {
				DBGLOG(REQ, WARN, "convert RateInfo fail\n");
				sStaAssocMetricsResp->uPhyTxRate = 0;
			}
		}
	}

	txmode = (au4RxV[0] & RX_VT_RX_MODE_MASK) >> RX_VT_RX_MODE_OFFSET;
	rate = (au4RxV[0] & RX_VT_RX_RATE_MASK) >> RX_VT_RX_RATE_OFFSET;
	frmode = (au4RxV[0] & RX_VT_FR_MODE_MASK) >> RX_VT_FR_MODE_OFFSET;
	nsts = (au4RxV[1] & RX_VT_NSTS_MASK) >> RX_VT_NSTS_OFFSET;
	sgi = (au4RxV[0] & RX_VT_SHORT_GI) >> 19;
	groupid = (au4RxV[1] & RX_VT_GROUP_ID_MASK) >> RX_VT_GROUP_ID_OFFSET;

	if (!(groupid && groupid != 63))
		nsts += 1;

	u2RateCode = nicRateInfo2RateCode(txmode, rate);
	if (u2RateCode > 0) {
		sStaAssocMetricsResp->uPhyRxRate =
			nicRateCode2PhyRate(u2RateCode,
			frmode + 4, sgi, nsts - 1) / 10;
	} else {
		DBGLOG(REQ, WARN, "convert RateInfo fail\n");
		sStaAssocMetricsResp->uPhyRxRate = 0;
	}

	sStaAssocMetricsResp->uAssocRate = 0;
	sStaAssocMetricsResp->uDeltaTime = kalGetTimeTick()
		- prStaRec->u8GetDataRateTime;

	DBGLOG(REQ, TRACE,
		"[SAP_Test] uIfIndex = %u\n",
		sStaAssocMetricsResp->uIfIndex);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] mBssid = " MACSTR "\n",
		MAC2STR(sStaAssocMetricsResp->mBssid));
	DBGLOG(REQ, TRACE,
		"[SAP_Test] mStaMac = " MACSTR "\n",
		MAC2STR(sStaAssocMetricsResp->mStaMac));
	DBGLOG(REQ, TRACE,
		"[SAP_Test] uBytesSent = %llu\n",
		sStaAssocMetricsResp->uBytesSent);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] uBytesRecv = %llu\n",
		sStaAssocMetricsResp->uBytesRecv);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] uPktsSent = %llu\n",
		sStaAssocMetricsResp->uPktsSent);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] uPktsRecv = %llu\n",
		sStaAssocMetricsResp->uPktsRecv);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] uPktsTxError = %llu\n",
		sStaAssocMetricsResp->uPktsTxError);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] uPktsRxError = %u\n",
		sStaAssocMetricsResp->uPktsRxError);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] uRetransCnt = %u\n",
		sStaAssocMetricsResp->uRetransCnt);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] iRssi = %d\n",
		sStaAssocMetricsResp->iRssi);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] uPhyTxRate = %u\n",
		sStaAssocMetricsResp->uPhyTxRate);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] uPhyRxRate = %u\n",
		sStaAssocMetricsResp->uPhyRxRate);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] uAssocRate = %u\n",
		sStaAssocMetricsResp->uAssocRate);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] uDeltaTime = %u\n",
		sStaAssocMetricsResp->uDeltaTime);

	i4Ret = MulAPAgentMontorSendMsg(
		EV_WLAN_MULTIAP_ASSOC_STA_METRICS_RESPONSE,
		sStaAssocMetricsResp, sizeof(*sStaAssocMetricsResp));
	if (i4Ret < 0) {
		DBGLOG(AAA, ERROR,
			"EV_WLAN_MULTIAP_ASSOC_STA_METRICS_RESPONSE nl send msg failed!\n");
		return i4Ret;
	}
	kalMemFree(sStaAssocMetricsResp,
		VIR_MEM_TYPE,
		sizeof(struct T_MULTI_AP_STA_ASSOC_METRICS_RESP));

exit:
	if (prHwWlanInfo)
		kalMemFree(prHwWlanInfo,
			VIR_MEM_TYPE,
			sizeof(PARAM_HW_WLAN_INFO));

	if (prQueryStaStatistics)
		kalMemFree(prQueryStaStatistics,
			VIR_MEM_TYPE,
			sizeof(PARAM_GET_STA_STATISTICS));

	return i4BytesWritten;
}

int32_t priv_driver_MulAPAgent_sta_measurement_control(
					struct net_device *prNetDev,
					char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int8_t *this_char = NULL;
	uint32_t u4Ret = 0;
	uint8_t ucParam = 0;
	uint8_t ucRoleIdx = 0;
	uint8_t ucBssIdx = 0;
	struct BSS_INFO *prBssInfo = NULL;
	uint16_t ucMeasureDuration = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto error;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	/* get command */
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	/* get param */
	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char)
		goto error;
	this_char++;
	DBGLOG(REQ, LOUD, "string = %s\n", this_char);
	u4Ret = kalkStrtou8(this_char, 0, &ucParam);
	DBGLOG(REQ, LOUD, "u4Ret = %d, ucParam = %d\n", u4Ret, ucParam);
	if (u4Ret != 0) {
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX driver %s=[0|1] duration(ms)\n",
			CMD_STA_MEASUREMENT_ENABLE);
		goto error;
	}

	if (ucParam) {
		if (apcArgv[1]) {
			u4Ret = kalkStrtou16(apcArgv[1], 0, &ucMeasureDuration);
			if (u4Ret != 0) {
				DBGLOG(REQ, ERROR,
					"parse ucMeasureDuration error u4Ret=%d\n",
					u4Ret);
				goto error;
			}
		} else {
			DBGLOG(REQ, ERROR, "ucMeasureDuration is NULL\n");
			goto error;
		}
	}

	/* get Bss Index from ndev */
	if (mtk_Netdev_To_RoleIdx(prGlueInfo,
			prGlueInfo->prP2PInfo[1]->prDevHandler,
			&ucRoleIdx) != 0)
		goto error;
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter,
			ucRoleIdx, &ucBssIdx) != WLAN_STATUS_SUCCESS)
		goto error;
	DBGLOG(REQ, DEBUG, "ucRoleIdx = %d\n", ucRoleIdx);
	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIdx);
	if (!prBssInfo) {
		DBGLOG(REQ, WARN, "bss is not active\n");
		goto error;
	}

	/* direct probe req to host or FW */
	snprintf(pcCommand, i4TotalLen, "%s %s %d",
		CMD_SET_CHIP, "N9ProbReq2Host", ucParam);
	priv_driver_set_chip_config(prNetDev, pcCommand, i4TotalLen);

	if (ucParam) {
		DBGLOG(REQ, DEBUG, "Unassociated STA Measurement start...\n");

		if (timerPendingTimer(&prBssInfo->rUnassocStaMeasureTimer)) {
			cnmTimerStopTimer(prAdapter,
				&prBssInfo->rUnassocStaMeasureTimer);
			DBGLOG(REQ, DEBUG,
				"update UnassocStaMeasureTimer\n");
		}

		cnmTimerInitTimer(prAdapter,
			&prBssInfo->rUnassocStaMeasureTimer,
			aaaMulAPAgentUnassocStaMeasureTimeout,
			(unsigned long)prBssInfo);

		cnmTimerStartTimer(prAdapter,
			&prBssInfo->rUnassocStaMeasureTimer, ucMeasureDuration);
		DBGLOG(REQ, DEBUG,
			"ucMeasureDuration = %d ms\n", ucMeasureDuration);

	} else {
		/* reset Rx filter */
		nicUpdateBss(prAdapter, prBssInfo->ucBssIndex);

		kalMemZero(prBssInfo->arUnAssocSTA,
			sizeof(struct T_MULTI_AP_STA_UNASSOC_METRICS)
			* SAP_UNASSOC_METRICS_STA_MAX);
		DBGLOG(REQ, DEBUG, "Unassociated STA Measurement stop...\n");
	}

	return i4BytesWritten;

error:
	return -1;
}

int32_t priv_driver_MulAPAgent_sta_measurement_info(
					struct net_device *prNetDev,
					char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int32_t i4Ret = 0;
	uint32_t u4Ret = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int8_t *this_char = NULL;
	uint8_t aucMacAddr[MAC_ADDR_LEN];
	uint8_t ucRoleIdx = 0;
	uint8_t ucBssIdx = 0;
	uint8_t ucMeasureIdx = 0;
	struct BSS_INFO *prBssInfo = NULL;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE) {
		i4BytesWritten = -1;
		goto exit;
	}
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	/* get command */
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD,
		"argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	if (i4Argc != 2) {
		DBGLOG(REQ, ERROR,
			"argc %i is not equal to 2\n", i4Argc);
		i4BytesWritten = -1;
		goto exit;
	}

	/* get param */
	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char) {
		i4BytesWritten = -1;
		goto exit;
	}
	this_char++;
	DBGLOG(REQ, LOUD, "string = %s\n", this_char);
	i4Ret = wlanHwAddrToBin(this_char, &aucMacAddr[0]);
	if (i4Ret < 0) {
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX driver %s=STA_MAC [IDX]\n",
			CMD_STA_MEASUREMENT_INFO);
		i4BytesWritten = -1;
		goto exit;
	}

	u4Ret = kalkStrtou8(apcArgv[1], 0, &ucMeasureIdx);
	if (u4Ret != 0) {
		DBGLOG(REQ, LOUD,
			"parse ucMeasureIdx error u4Ret=%d\n", u4Ret);
		i4BytesWritten = -1;
		goto exit;
	}

	if (ucMeasureIdx > 15) {
		DBGLOG(REQ, ERROR, "ucMeasureIdx number error\n");
		i4BytesWritten = -1;
		goto exit;
	}

	/* get Bss Index from ndev */
	if (mtk_Netdev_To_RoleIdx(prGlueInfo,
			prGlueInfo->prP2PInfo[1]->prDevHandler,
			&ucRoleIdx) != 0) {
		i4BytesWritten = -1;
		goto exit;
	}
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter,
			ucRoleIdx, &ucBssIdx) != WLAN_STATUS_SUCCESS) {
		i4BytesWritten = -1;
		goto exit;
	}
	DBGLOG(REQ, DEBUG, "ucRoleIdx = %d\n", ucRoleIdx);
	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIdx);
	if (!prBssInfo) {
		DBGLOG(REQ, WARN, "bss is not active\n");
		i4BytesWritten = -1;
		goto exit;
	}

	COPY_MAC_ADDR(prBssInfo->arUnAssocSTA[ucMeasureIdx].mStaMac,
		aucMacAddr);
	DBGLOG(REQ, DEBUG,
		"[SAP_Test] "MACSTR" IDX = %d\n",
		MAC2STR(aucMacAddr), ucMeasureIdx);

exit:
	return i4BytesWritten;
}

int32_t priv_driver_MulAPAgent_set_allow_sta(
					struct net_device *prNetDev,
					char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Ret = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t *this_char = NULL;
	int i = 0;
	uint8_t aucMacAddr[MAC_ADDR_LEN];

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE) {
		i4Ret = -1;
		goto exit;
	}
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	/* get command */
	DBGLOG(INIT, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(INIT, DEBUG,
		"argc is %d, apcArgv[0] = %s\n\n",
		i4Argc, *apcArgv);

	/* get param */
	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char) {
		i4Ret = -1;
		goto exit;
	}

	this_char++;
	i4Ret = sscanf(this_char,
		"%hhx:%hhx:%hhx:%hhx:%hhx:%hhx",
		&aucMacAddr[0], &aucMacAddr[1],
		&aucMacAddr[2], &aucMacAddr[3],
		&aucMacAddr[4], &aucMacAddr[5]);
	if (i4Ret != 6) {
		DBGLOG(INIT, ERROR, "sscanf failed, i4Ret=%d, thisChar=%s\n",
		       i4Ret, this_char);
		i4Ret = -1;
		goto exit;
	}
	DBGLOG(INIT, DEBUG, "thisChar=%s\n", this_char);
	DBGLOG(INIT, DEBUG,
		"Removing MAC="MACSTR" from BlockList !!\n",
		MAC2STR(aucMacAddr));
	for (i = 0; i < KAL_P2P_NUM; i++) {
		DBGLOG(INIT, DEBUG,
			"Removing MAC="MACSTR
			" from BlockList !! P2P NUM=%d\n",
			MAC2STR(aucMacAddr), i);
		i4Ret |= kalP2PSetBlockList(prGlueInfo,
			aucMacAddr, 0, i);
	}
exit:
	return i4Ret;
}

int32_t priv_driver_MulAPAgent_set_block_sta(
					struct net_device *prNetDev,
					char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Ret = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t *this_char = NULL;
	int i = 0;
	uint8_t aucMacAddr[MAC_ADDR_LEN];
	struct ADAPTER *prAdapter = NULL;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE) {
		i4Ret = -1;
		goto exit;
	}
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	/* get command */
	DBGLOG(INIT, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(INIT, DEBUG, "argc is %d, apcArgv[0] = %s\n", i4Argc, *apcArgv);

	/* get param */
	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char) {
		i4Ret = -1;
		goto exit;
	}
	this_char++;

	i4Ret = sscanf(this_char,
		"%hhx:%hhx:%hhx:%hhx:%hhx:%hhx",
		&aucMacAddr[0], &aucMacAddr[1],
		&aucMacAddr[2], &aucMacAddr[3],
		&aucMacAddr[4], &aucMacAddr[5]);
	if (i4Ret != 6) {
		DBGLOG(INIT, ERROR,
		       "sscanf failed to parse MAC address. thisChar=%s\n",
		       this_char);
		i4Ret = -1;
		goto exit;
	}
	DBGLOG(INIT, DEBUG, "thisChar=%s\n", this_char);
	DBGLOG(INIT, DEBUG,
		"Adding MAC="MACSTR" to BlockList !!\n",
		MAC2STR(aucMacAddr));

	for (i = 0; i < KAL_P2P_NUM; i++) {
		DBGLOG(INIT, DEBUG,
			"Adding MAC="MACSTR" to BlockList !! P2P NUM=%d\n",
			MAC2STR(aucMacAddr), i);
		i4Ret |= kalP2PSetBlockList(prGlueInfo, aucMacAddr, 1, i);
	}
exit:
	return i4Ret;
}
#endif /* CFG_AP_80211KVR_INTERFACE */

#if CFG_AP_80211K_SUPPORT
int32_t priv_driver_MulAPAgent_beacon_report_request(
					struct net_device *prNetDev,
					char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	uint32_t u4Ret = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int8_t *this_char = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint8_t i;
	uint8_t ucTmpReqElemNum = 0;
	struct PARAM_CUSTOM_BCN_REP_REQ_STRUCT *prSetBcnRepReqInfo = NULL;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE) {
		i4BytesWritten = -1;
		goto exit;
	}
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	/* get command */
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD,
		"argc is %d, apcArgv[0] = %s\n",
		i4Argc, *apcArgv);

	/* get param */
	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char) {
		i4BytesWritten = -1;
		goto exit;
	}
	this_char++;
	DBGLOG(REQ, LOUD, "string = %s\n", this_char);
	prSetBcnRepReqInfo = (struct PARAM_CUSTOM_BCN_REP_REQ_STRUCT *)
			kalMemAlloc(sizeof(
			struct PARAM_CUSTOM_BCN_REP_REQ_STRUCT),
			VIR_MEM_TYPE);
	if (prSetBcnRepReqInfo == NULL) {
		DBGLOG(INIT, ERROR, "alloc memory fail\n");
		i4BytesWritten = -1;
		goto exit;
	}
	kalMemZero(prSetBcnRepReqInfo,
		sizeof(struct PARAM_CUSTOM_BCN_REP_REQ_STRUCT));
#define TEMP_TEMPLATE \
	"%02x:%02x:%02x:%02x:%02x:%02x-%5u-%5u-%3u-"\
	"%02x:%02x:%02x:%02x:%02x:%02x-%3u-%5u-%3u-%3u-%3u-%3u-%3u-%3u"\
	"-%" INT_TO_STR(PARAM_MAX_LEN_SSID) "s"

	i4BytesWritten = sscanf(this_char, TEMP_TEMPLATE,
			&prSetBcnRepReqInfo->aucPeerMac[0],
			&prSetBcnRepReqInfo->aucPeerMac[1],
			&prSetBcnRepReqInfo->aucPeerMac[2],
			&prSetBcnRepReqInfo->aucPeerMac[3],
			&prSetBcnRepReqInfo->aucPeerMac[4],
			&prSetBcnRepReqInfo->aucPeerMac[5],
			&prSetBcnRepReqInfo->u2Repetition,
			&prSetBcnRepReqInfo->u2MeasureDuration,
			&prSetBcnRepReqInfo->ucOperClass,
			&prSetBcnRepReqInfo->aucBssid[0],
			&prSetBcnRepReqInfo->aucBssid[1],
			&prSetBcnRepReqInfo->aucBssid[2],
			&prSetBcnRepReqInfo->aucBssid[3],
			&prSetBcnRepReqInfo->aucBssid[4],
			&prSetBcnRepReqInfo->aucBssid[5],
			&prSetBcnRepReqInfo->ucChannel,
			&prSetBcnRepReqInfo->u2RandomInterval,
			&prSetBcnRepReqInfo->ucMeasurementMode,
			&prSetBcnRepReqInfo->ucReportCondition,
			&prSetBcnRepReqInfo->ucReportReference,
			&prSetBcnRepReqInfo->ucReportingDetail,
			&prSetBcnRepReqInfo->ucNumberOfRequest,
			&prSetBcnRepReqInfo->ucNumberOfAPChanReport,
			&prSetBcnRepReqInfo->aucSsid);

	if (!i4BytesWritten) {
		DBGLOG(INIT, ERROR,
			"cmd parsing error!\n");
		i4BytesWritten = -1;
		goto exit;
	}
#undef TEMP_TEMPLATE

	DBGLOG(REQ, TRACE,
		"[SAP_Test] aucPeerMac = " MACSTR"\n",
		MAC2STR(prSetBcnRepReqInfo->aucPeerMac));
	DBGLOG(REQ, TRACE,
		"[SAP_Test] u2Repetition = %u\n",
		prSetBcnRepReqInfo->u2Repetition);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] u2MeasureDuration = %u\n",
		prSetBcnRepReqInfo->u2MeasureDuration);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] ucOperClass = %u\n",
		prSetBcnRepReqInfo->ucOperClass);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] aucBssid = " MACSTR "\n",
		MAC2STR(prSetBcnRepReqInfo->aucBssid));
	DBGLOG(REQ, TRACE,
		"[SAP_Test] ucChannel = %u\n",
		prSetBcnRepReqInfo->ucChannel);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] u2RandomInterval = %u\n",
		prSetBcnRepReqInfo->u2RandomInterval);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] ucMeasurementMode = %u\n",
		prSetBcnRepReqInfo->ucMeasurementMode);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] ucReportCondition = %u\n",
		prSetBcnRepReqInfo->ucReportCondition);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] ucReportReference = %u\n",
		prSetBcnRepReqInfo->ucReportReference);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] ucReportingDetail = %u\n",
		prSetBcnRepReqInfo->ucReportingDetail);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] ucNumberOfRequest = %u\n",
		prSetBcnRepReqInfo->ucNumberOfRequest);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] ucNumberOfAPChanReport = %u\n",
		prSetBcnRepReqInfo->ucNumberOfAPChanReport);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] aucSsid = %s\n", prSetBcnRepReqInfo->aucSsid);

	if (i4Argc != prSetBcnRepReqInfo->ucNumberOfRequest +
		prSetBcnRepReqInfo->ucNumberOfAPChanReport + 1) {
		DBGLOG(INIT, ERROR,
			"read Request Element and AP Channel List fail !!\n");
		i4BytesWritten = -1;
		goto exit;
	}

	ucTmpReqElemNum = prSetBcnRepReqInfo->ucNumberOfRequest;

	if (prSetBcnRepReqInfo->ucReportingDetail != 1) {
		prSetBcnRepReqInfo->ucNumberOfRequest = 0;
		kalMemZero(prSetBcnRepReqInfo->ucRequestElemList,
			sizeof(uint8_t) * ELEM_LEN_MAX);
	} else {
		for (i = 1;
			i < prSetBcnRepReqInfo->ucNumberOfRequest + 1;
			i++) {
			u4Ret = kalkStrtou8(apcArgv[i],
				0, &prSetBcnRepReqInfo->ucRequestElemList[i-1]);
			if (u4Ret != 0) {
				DBGLOG(INIT, ERROR,
					"parse Request Element List fail\n");
				i4BytesWritten = -1;
				goto exit;
			}
			DBGLOG(REQ, TRACE,
				"[SAP_Test] ucRequestElemList[%d] = %u\n", i-1,
				prSetBcnRepReqInfo->ucRequestElemList[i-1]);
		}
	}

	if (prSetBcnRepReqInfo->ucChannel != 255) {
		prSetBcnRepReqInfo->ucNumberOfAPChanReport = 0;
		kalMemZero(prSetBcnRepReqInfo->ucChanList,
			sizeof(uint8_t) * MAX_CHN_NUM);
	} else {
		for (i = ucTmpReqElemNum + 1; i < i4Argc; i++) {
			u4Ret = kalkStrtou8(apcArgv[i], 0,
				&prSetBcnRepReqInfo
				->ucChanList[i-(ucTmpReqElemNum + 1)]);
			if (u4Ret != 0) {
				DBGLOG(INIT, ERROR,
					"parse AP Channel List fail\n");
				i4BytesWritten = -1;
				goto exit;
			}
			DBGLOG(REQ, TRACE,
				"[SAP_Test] ucChanList[%d] = %u\n",
				i-(ucTmpReqElemNum + 1),
				prSetBcnRepReqInfo
				->ucChanList[i-(ucTmpReqElemNum + 1)]);
		}
	}

	/*4. Beacon Report */
	rStatus = kalIoctl(prGlueInfo, wlanoidSendBeaconReportRequest,
				prSetBcnRepReqInfo,
				sizeof(struct PARAM_CUSTOM_BCN_REP_REQ_STRUCT),
				&i4BytesWritten);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%d)\r\n", rStatus);
		i4BytesWritten = -1;
		goto exit;
	}

exit:
	if (prSetBcnRepReqInfo)
		kalMemFree(prSetBcnRepReqInfo,
		VIR_MEM_TYPE,
		sizeof(struct PARAM_CUSTOM_BCN_REP_REQ_STRUCT));
	return i4BytesWritten;
}

int32_t priv_driver_MulAPAgent_cu_report_request(
					struct net_device *prNetDev,
					char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int8_t *this_char = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	struct PARAM_CUSTOM_CU_REP_REQ_STRUCT *prSetCuRepReqInfo = NULL;
	uint32_t u4MemSize = 0;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE) {
		i4BytesWritten = -1;
		goto exit;
	}
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0) {
		i4BytesWritten = -1;
		goto exit;
	}
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter, ucRoleIdx,
				&ucBssIdx) != WLAN_STATUS_SUCCESS) {
		DBGLOG(RSN, ERROR, "Get bss failed by role=%u\n",
			ucRoleIdx);
		i4BytesWritten = -1;
		goto exit;
	}

	/* get command */
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD,
		"argc is %d, apcArgv[0] = %s\n",
		i4Argc, *apcArgv);

	/* get param */
	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char) {
		i4BytesWritten = -1;
		goto exit;
	}
	this_char++;
	DBGLOG(REQ, LOUD, "string = %s\n", this_char);
	u4MemSize = sizeof(struct PARAM_CUSTOM_CU_REP_REQ_STRUCT);
	prSetCuRepReqInfo = (struct PARAM_CUSTOM_CU_REP_REQ_STRUCT *)
			kalMemZAlloc(u4MemSize, VIR_MEM_TYPE);

	if (prSetCuRepReqInfo == NULL) {
		DBGLOG(INIT, ERROR, "alloc memory fail\n");
		i4BytesWritten = -1;
		goto exit;
	}

	i4BytesWritten = sscanf(this_char,
				"%3hhu-%2hhx:%2hhx:%2hhx:%2hhx:%2hhx:%2hhx-%2hhu-%3hhu-%3hhu-%3hhu",
				&prSetCuRepReqInfo->ucUnitNum,
				&prSetCuRepReqInfo->aucPeerMac[0],
				&prSetCuRepReqInfo->aucPeerMac[1],
				&prSetCuRepReqInfo->aucPeerMac[2],
				&prSetCuRepReqInfo->aucPeerMac[3],
				&prSetCuRepReqInfo->aucPeerMac[4],
				&prSetCuRepReqInfo->aucPeerMac[5],
				&prSetCuRepReqInfo->eBand,
				&prSetCuRepReqInfo->ucChanList[0],
				&prSetCuRepReqInfo->ucChanList[1],
				&prSetCuRepReqInfo->ucChanList[2]);

	if (!i4BytesWritten) {
		DBGLOG(INIT, ERROR,
			"cmd parsing error!\n");
		i4BytesWritten = -1;
		goto exit;
	}

	prSetCuRepReqInfo->u2MeasureDuration = 80;
	prSetCuRepReqInfo->u2RandomInterval = 10;

	DBGLOG(REQ, TRACE,
		"[SAP_Test] aucPeerMac = " MACSTR
		" Rep:%u, Meas:%u, Rand:%u Ch[0]:%u, Ch[1]:%u, Ch[2]:%u\n",
		MAC2STR(prSetCuRepReqInfo->aucPeerMac),
		prSetCuRepReqInfo->u2Repetition,
		prSetCuRepReqInfo->u2MeasureDuration,
		prSetCuRepReqInfo->u2RandomInterval,
		prSetCuRepReqInfo->ucChanList[0],
		prSetCuRepReqInfo->ucChanList[1],
		prSetCuRepReqInfo->ucChanList[2]);
	prSetCuRepReqInfo->ucBssIdx = ucBssIdx;

	/*4. Channel load request */
	rStatus = kalIoctl(prGlueInfo, wlanoidSendCuReportRequest,
			   prSetCuRepReqInfo,
			   u4MemSize,
			   &i4BytesWritten);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%d)\r\n", rStatus);
		i4BytesWritten = -1;
		goto exit;
	}

exit:
	if (prSetCuRepReqInfo)
		kalMemFree(prSetCuRepReqInfo,
			   VIR_MEM_TYPE,
			   u4MemSize);
	return i4BytesWritten;
}

#endif /* CFG_AP_80211K_SUPPORT */
#if CFG_AP_80211V_SUPPORT
int32_t priv_driver_MulAPAgent_BTM_request(
					struct net_device *prNetDev,
					char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Ret = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int8_t *this_char = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint8_t i;
	struct PARAM_CUSTOM_BTM_REQ_STRUCT *prSetBtmReqInfo = NULL;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE) {
		i4Ret = -1;
		goto exit;
	}
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	/* get command */
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD,
		"argc is %d, apcArgv[0] = %s\n\n", i4Argc, *apcArgv);

	/* get param */
	this_char = kalStrStr(*apcArgv, "=");
	if (!this_char) {
		i4Ret = -1;
		goto exit;
	}
	this_char++;
	DBGLOG(REQ, LOUD, "string = %s\n", this_char);
	prSetBtmReqInfo = (struct PARAM_CUSTOM_BTM_REQ_STRUCT *)
			kalMemAlloc(sizeof(struct PARAM_CUSTOM_BTM_REQ_STRUCT),
			VIR_MEM_TYPE);
	if (prSetBtmReqInfo == NULL) {
		DBGLOG(INIT, ERROR, "alloc memory fail\n");
		i4Ret = -1;
		goto exit;
	}
	kalMemZero(prSetBtmReqInfo, sizeof(struct PARAM_CUSTOM_BTM_REQ_STRUCT));

#define TEMP_TEMPLATE \
	"%hhx:%hhx:%hhx:%hhx:%hhx:%hhx-%u-%u-%u-%u-%u-%255s"

	i4Ret = sscanf(this_char, TEMP_TEMPLATE,
		&prSetBtmReqInfo->aucPeerMac[0],
		&prSetBtmReqInfo->aucPeerMac[1],
		&prSetBtmReqInfo->aucPeerMac[2],
		&prSetBtmReqInfo->aucPeerMac[3],
		&prSetBtmReqInfo->aucPeerMac[4],
		&prSetBtmReqInfo->aucPeerMac[5],
		&prSetBtmReqInfo->ucEssImm,
		&prSetBtmReqInfo->u2DisassocTimer,
		&prSetBtmReqInfo->ucAbridged,
		&prSetBtmReqInfo->ucValidityInterval,
		&prSetBtmReqInfo->ucTargetBSSIDCnt,
		(char *) &prSetBtmReqInfo->aucSessionUrl);
	if (i4Ret != 12) {
		DBGLOG(REQ, ERROR,
			"sscanf failed or did not match all fields, i4Ret = %d\n",
			i4Ret);
		i4Ret = -1;
		goto exit;
	}
#undef TEMP_TEMPLATE

	DBGLOG(REQ, TRACE,
		"[SAP_Test] aucPeerMac = " MACSTR "\n",
		MAC2STR(prSetBtmReqInfo->aucPeerMac));
	DBGLOG(REQ, TRACE,
		"[SAP_Test] u4EssImm = %u\n",
		prSetBtmReqInfo->ucEssImm);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] u2DisassocTimer = %u\n",
		prSetBtmReqInfo->u2DisassocTimer);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] ucAbridged = %u\n",
		prSetBtmReqInfo->ucAbridged);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] ucValidityInterval = %u\n",
		prSetBtmReqInfo->ucValidityInterval);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] ucTargetBSSIDCnt = %u\n",
		prSetBtmReqInfo->ucTargetBSSIDCnt);
	DBGLOG(REQ, TRACE,
		"[SAP_Test] aucSessionUrl = %s\n",
		prSetBtmReqInfo->aucSessionUrl);

	if (prSetBtmReqInfo->ucTargetBSSIDCnt < 1
		|| prSetBtmReqInfo->ucTargetBSSIDCnt > DEST_BSSID_NUM_MAX) {
		DBGLOG(INIT, ERROR,
			"Candidate BSSID number invalid, skip send BTM Req\n");
		i4Ret = -1;
		goto exit;
	}

	if (i4Argc != prSetBtmReqInfo->ucTargetBSSIDCnt + 1) {
		DBGLOG(INIT, ERROR,
			"Read Candicate BSSID List Fail, count(%d) not match !!!\n",
			prSetBtmReqInfo->ucTargetBSSIDCnt);
		i4Ret = -1;
		goto exit;
	}

	for (i = 1; i < i4Argc; i++) {
		i4Ret = sscanf(apcArgv[i],
			"%hhx:%hhx:%hhx:%hhx:%hhx:%hhx-%x-%u-%u-%x-%u",
			&prSetBtmReqInfo->ucTargetBSSIDList[i-1].mMac[0],
			&prSetBtmReqInfo->ucTargetBSSIDList[i-1].mMac[1],
			&prSetBtmReqInfo->ucTargetBSSIDList[i-1].mMac[2],
			&prSetBtmReqInfo->ucTargetBSSIDList[i-1].mMac[3],
			&prSetBtmReqInfo->ucTargetBSSIDList[i-1].mMac[4],
			&prSetBtmReqInfo->ucTargetBSSIDList[i-1].mMac[5],
			&prSetBtmReqInfo->ucTargetBSSIDList[i-1].u4BSSIDInfo,
			&prSetBtmReqInfo->ucTargetBSSIDList[i-1].ucOperClass,
			&prSetBtmReqInfo->ucTargetBSSIDList[i-1].ucChannel,
			&prSetBtmReqInfo->ucTargetBSSIDList[i-1].ucPhyType,
			&prSetBtmReqInfo->ucTargetBSSIDList[i-1].ucPreference);
		if (i4Ret != 11) {
			DBGLOG(INIT, ERROR, "parse Target BSSID List fail\n");
			i4Ret = -1;
			goto exit;
		}

		DBGLOG(REQ, TRACE,
			"[SAP_Test] TargetBSSIDList[%u] = " MACSTR"\n",
			i-1,
			MAC2STR(prSetBtmReqInfo->ucTargetBSSIDList[i-1].mMac));
		DBGLOG(REQ, TRACE, "[SAP_Test] u4BSSIDInfo = %x\n",
			prSetBtmReqInfo->ucTargetBSSIDList[i-1].u4BSSIDInfo);
		DBGLOG(REQ, TRACE, "[SAP_Test] ucOperClass = %u\n",
			prSetBtmReqInfo->ucTargetBSSIDList[i-1].ucOperClass);
		DBGLOG(REQ, TRACE, "[SAP_Test] ucChannel = %u\n",
			prSetBtmReqInfo->ucTargetBSSIDList[i-1].ucChannel);
		DBGLOG(REQ, TRACE, "[SAP_Test] ucPhyType = %x\n",
			prSetBtmReqInfo->ucTargetBSSIDList[i-1].ucPhyType);
		DBGLOG(REQ, TRACE, "[SAP_Test] ucPreference = %u\n",
			prSetBtmReqInfo->ucTargetBSSIDList[i-1].ucPreference);
	}

	/*5. BTM Request */
	rStatus = kalIoctl(prGlueInfo, wlanoidSendBTMRequest, prSetBtmReqInfo,
				sizeof(struct PARAM_CUSTOM_BTM_REQ_STRUCT),
				&i4Ret);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ERR: kalIoctl fail (%d)\r\n", rStatus);
		i4Ret = -1;
		goto exit;
	}

exit:
	if (prSetBtmReqInfo)
		kalMemFree(prSetBtmReqInfo,
		VIR_MEM_TYPE,
		sizeof(struct PARAM_CUSTOM_BTM_REQ_STRUCT));
	return i4Ret;
}
#endif /* CFG_AP_80211V_SUPPORT */

int priv_driver_get_sleep_cnt_info(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	struct PARAM_SLEEP_CNT_INFO *prSlpCntInfo;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	prSlpCntInfo = (struct PARAM_SLEEP_CNT_INFO *)kalMemAlloc(
			sizeof(struct PARAM_SLEEP_CNT_INFO), VIR_MEM_TYPE);

	if (!prSlpCntInfo) {
		DBGLOG(REQ, ERROR, "mem is null\n");
		return -1;
	}

	rStatus = kalIoctl(prGlueInfo, wlanoidGetSleepCntInfo, prSlpCntInfo,
			  sizeof(struct PARAM_SLEEP_CNT_INFO), &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "rStatus 0x%8X\n", rStatus);
		i4BytesWritten = -1;
		goto end;
	}

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\n======== Low Power Sleep Count ========\n");
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"Band0 LMAC Sleep Count \t= %d\n",
				prSlpCntInfo->au4LmacSlpCnt[ENUM_BAND_0]);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"Band1 LMAC Sleep Count \t= %d\n",
				prSlpCntInfo->au4LmacSlpCnt[ENUM_BAND_1]);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"WFSYS Sleep Count \t= %d\n",
				prSlpCntInfo->u4WfsysSlpCnt);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"CBINFRA Sleep Count \t= %d\n",
				prSlpCntInfo->u4CbinfraSlpCnt);
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"Whole Chip Sleep Count \t= %d\n",
				prSlpCntInfo->u4ChipSlpCnt);

end:
	kalMemFree(prSlpCntInfo, VIR_MEM_TYPE,
		   sizeof(struct PARAM_SLEEP_CNT_INFO));

	return i4BytesWritten;
}

int priv_driver_set_lp_keep_pwr_ctrl(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	struct CMD_LP_DBG_CTRL rCmdLp = {0};
	int32_t u4BandIdx;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc < 3)
		goto op_invalid;
	else if (i4Argc == 3) {
		rStatus = kalkStrtos32(apcArgv[1], 0, &u4BandIdx);

		if (rStatus ||
		    (u4BandIdx != ENUM_BAND_0 && u4BandIdx != ENUM_BAND_1)) {
			DBGLOG(REQ, ERROR, "invalid band index, u4Ret=%d\n",
				rStatus);
			i4BytesWritten = -1;
			goto op_invalid;
		}
		rCmdLp.ucBandIdx = u4BandIdx;

		if (strnicmp(apcArgv[2], "PHY+LMAC", strlen("PHY+LMAC")) == 0) {
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\nKEEP PHY+LMAC\n");
			rCmdLp.ucKeepPwr = ENUM_KEEP_PWR_PHY_LMAC;
		} else if (strnicmp(apcArgv[2], "PHY", strlen("PHY")) == 0) {
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\nKEEP PHY\n");
			rCmdLp.ucKeepPwr = ENUM_KEEP_PWR_PHY;
		} else if (strnicmp(apcArgv[2], "LMAC", strlen("LMAC")) == 0) {
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\nKEEP LMAC\n");
			rCmdLp.ucKeepPwr = ENUM_KEEP_PWR_LMAC;
		} else if (strnicmp(apcArgv[2], "RFDIG",
				strlen("RFDIG")) == 0) {
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
				"\nKEEP RFDIG\n");
			rCmdLp.ucKeepPwr = ENUM_KEEP_PWR_RFDIG;
		} else
			goto op_invalid;
	} else
		goto op_invalid;

	rStatus = kalIoctl(prGlueInfo, wlanoidSetLpKeepPwrCtrl, &rCmdLp,
			  sizeof(struct CMD_LP_DBG_CTRL), &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "rStatus 0x%8X\n", rStatus);
		i4BytesWritten = -1;
		goto end;
	}

	if (rCmdLp.ucKeepPwr == ENUM_KEEP_PWR_RFDIG) {
		if (rCmdLp.ucRfdigStatus == 0)
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten, "SUCCESS\n");
		else
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten, "FAIL\n");
	} else
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten, "SUCCESS\n");

	return i4BytesWritten;

op_invalid:
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\nHelp menu [Band0/Band1]\n");
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tkeep PHY+LMAC:\t\"set_lp_keep_pwr_ctrl [0/1] PHY+LMAC\"\n");
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tkeep PHY:\t\"set_lp_keep_pwr_ctrl [0/1] PHY\"\n");
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tkeep LMAC:\t\"set_lp_keep_pwr_ctrl [0/1] LMAC\"\n");
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"\tkeep RFDIG:\t\"set_lp_keep_pwr_ctrl [0/1] RFDIG\"\n");

end:

	return i4BytesWritten;
}

#if CFG_SUPPORT_TX_RES_FAIRNESS
int priv_driver_set_tx_fairness(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct GL_HIF_INFO *prHifInfo = NULL;
	struct HIF_TX_INFO *prHifTxInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret = 0, u4Parse = 0;
	uint8_t fgEnable = FALSE;
	uint32_t u4Idx = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;
	prHifInfo = &prGlueInfo->rHifInfo;
	prHifTxInfo = &prHifInfo->rHifTxInfo;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4Parse);
		if (u4Ret)
			DBGLOG(REQ, LOUD, "parse apcArgv error u4Ret=%d\n",
			       u4Ret);

		fgEnable = (uint8_t) u4Parse;
		if (fgEnable) {
			for (u4Idx = 0; u4Idx < MAX_BSSID_NUM; u4Idx++)
				HIF_TX_CLR_BSS_CNT(prHifTxInfo, u4Idx);

			for (u4Idx = 0; u4Idx < CFG_STA_REC_NUM; u4Idx++)
				HIF_TX_CLR_STA_REC_CNT(prHifTxInfo, u4Idx);
		}
		prAdapter->rWifiVar.fgTxFairness =
			(fgEnable ? TRUE : FALSE);

		DBGLOG(REQ, LOUD,
			"fgTxFairness = %u\n",
			prAdapter->rWifiVar.fgTxFairness);
	} else {
		DBGLOG(INIT, LOUD,
			"iwpriv <interface> driver SET_TX_FAIRNESS <en>\n");
		DBGLOG(INIT, LOUD, "<en> 1: enable, 0: disable.\n");
	}

	return i4BytesWritten;
}

int priv_driver_get_tx_fairness(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct GL_HIF_INFO *prHifInfo = NULL;
	struct HIF_TX_INFO *prHifTxInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Idx = 0;
	uint8_t ucBssIndex = 0;
	uint8_t ucStaRecIndex = 0;
	uint8_t fgEnAdjustCtrlRecord = FALSE;
	uint8_t ucPortIdx = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;
	prHifInfo = &prGlueInfo->rHifInfo;
	prHifTxInfo = &prHifInfo->rHifTxInfo;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc == 1) {
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"TxFairness[%u], AdjustCtrl[%u]\n",
			prAdapter->rWifiVar.fgTxFairness,
			prHifTxInfo->fgEnAdjustCtrl);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"Tx Path Group Mode (0:BSS, 1:STAREC) = %u\n",
			prAdapter->rTxPathConfig.ucTxPathGroupMode);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"TxTrafficBitmap prev: 0x%08X   curr: 0x%08X\n",
			prHifTxInfo->u4PrevTxTrafficBitmap,
			prHifTxInfo->u4TxTrafficBitmap);
#if (CFG_SUPPORT_TX_RES_FAIRNESS_LAG_TEST == 1)
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"LagTesteeBitmap: 0x%08X\n",
			prHifTxInfo->u4LagTesteeBitmap);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"u4LagTestServiceIdx: %u\n",
			prHifTxInfo->u4LagTestServiceIdx);
		i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"u4LagTestState: %u\n",
			prHifTxInfo->u4LagTestState);
#endif

		fgEnAdjustCtrlRecord = prHifTxInfo->fgEnAdjustCtrl;
		prHifTxInfo->fgEnAdjustCtrl = FALSE;
		for (u4Idx = 0; u4Idx < MAX_TGROUP_NUM; u4Idx++) {
			ucBssIndex =
				nicTxGetBssIndexByTxPathGroupIdx(prAdapter,
				u4Idx);
			if (ucBssIndex >= MAX_BSSID_NUM)
				continue;

			ucStaRecIndex =
				nicTxGetStarecIndexByTxPathGroupIdx(prAdapter,
				u4Idx);
			if (ucStaRecIndex >= CFG_STA_REC_NUM)
				continue;

			ucPortIdx = halGetHifPortMapping(prAdapter, u4Idx);
			i4BytesWritten += kalSnprintf(
				pcCommand + i4BytesWritten,
				i4TotalLen - i4BytesWritten,
#if (CFG_SUPPORT_TX_RES_FAIRNESS_LAG_TEST == 1)
				"Index[%u], PORT[%u], BSS[%u]-CNT[%u], STA[%u]-CNT[%u], Avg/TH[%u/%u], Credit[%u], En[%d]\n",
#else
				"Index[%u], PORT[%u], BSS[%u]-CNT[%u], STA[%u]-CNT[%u], Credit[%u], En[%d]\n",
#endif
				u4Idx,
				ucPortIdx,
				ucBssIndex,
				HIF_TX_GET_BSS_CNT(prHifTxInfo, ucBssIndex),
				ucStaRecIndex,
				HIF_TX_GET_STA_REC_CNT(prHifTxInfo,
					ucStaRecIndex),
#if (CFG_SUPPORT_TX_RES_FAIRNESS_LAG_TEST == 1)
			prHifTxInfo->u4TGroupTxDoneCntAllAvg[ucPortIdx],
			prHifTxInfo->u4LagTestTH[ucPortIdx],
#endif
				prHifTxInfo->u4TxCredit[u4Idx],
				prHifTxInfo->fgEnTxCredit[u4Idx]
			);

		}
		prHifTxInfo->fgEnAdjustCtrl = fgEnAdjustCtrlRecord;
	} else {
		DBGLOG(INIT, LOUD,
			"iwpriv <interface> driver GET_TX_FAIRNESS\n");
	}

	return i4BytesWritten;
}
#endif /* CFG_SUPPORT_TX_FAIRNESS */

#if (CFG_SUPPORT_VIRTUAL_EFUSE == 1)
int priv_driver_read_bin_file_by_type(struct net_device *prNetDev,
			char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct PARAM_CUSTOM_BIN_FILE_RD_T *prBinFileRDInfo = NULL;
	uint32_t u4Type = 0;
	uint32_t u4QryInfoLen = 0;
	int32_t i4BytesWritten = 0;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	int8_t *pcPtr = NULL;

	/* Special handling for type = 0 */
	const struct firmware *prFirmware = NULL;
	uint32_t u4ChipId = 0;
	char aucFileName[64];
	uint32_t u4FileSize = 0;
	uint32_t u4CurrentOffset = 0;
	uint8_t *pucFullBinContent = NULL;
	int ret = 0;

	ASSERT(prNetDev);
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	if (!prGlueInfo) {
		DBGLOG(REQ, ERROR, "prGlueInfo is NULL\n");
		return -EFAULT;
	}

	if (!prGlueInfo->prAdapter) {
		DBGLOG(REQ, ERROR, "prAdapter is NULL\n");
		return -EFAULT;
	}

	/* Parse command: read_bin_file_by_type <file_type> */
	pcPtr = pcCommand + strlen(CMD_READ_BIN_FILE_BY_TYPE);
	while (*pcPtr == ' ')
		pcPtr++;

	if (kstrtou32(pcPtr, 0, &u4Type) != 0) {
		DBGLOG(REQ, ERROR, "Invalid file type parameter\n");
		return -EINVAL;
	}

	DBGLOG(REQ, INFO, "%s(): u4Type %d\n", __func__, u4Type);

	/* Special case: type = 0, use request_firmware to read Extend file */
	if (u4Type == 0) {
		/* Get chip ID */
		u4ChipId = prGlueInfo->prAdapter->chip_info->chip_id;

		/* Generate filename: Extend_MT[chip_id].bin */
		ret = kalSnprintf(aucFileName, sizeof(aucFileName),
				  "Extend_MT%x.bin", u4ChipId);
		if (ret < 0 || ret >= sizeof(aucFileName)) {
			DBGLOG(REQ, ERROR, "Failed to generate filename\n");
			return -EINVAL;
		}

		/* Request firmware */
		ret =
			REQUEST_FIRMWARE(&prFirmware,
			aucFileName, prGlueInfo->prDev);
		if (ret != 0) {
			DBGLOG(REQ, ERROR,
				"Failed to load firmware %s, error=%d\n",
			       aucFileName, ret);
			i4BytesWritten =
				kalScnprintf(pcCommand, i4TotalLen,
					"Failed to load firmware %s, error=%d\n",
					aucFileName, ret);
			return i4BytesWritten;
		}

		u4FileSize = prFirmware->size;
		DBGLOG(REQ, INFO, "Firmware %s loaded, size=%d bytes\n",
		       aucFileName, u4FileSize);

		/* Allocate memory for full binary content */
		pucFullBinContent = kalMemAlloc(u4FileSize, VIR_MEM_TYPE);
		if (pucFullBinContent == NULL) {
			DBGLOG(REQ, ERROR,
				"Failed to allocate memory for full content\n");
			release_firmware(prFirmware);
			return -ENOMEM;
		}

		/* Allocate memory for bin file read info */
		prBinFileRDInfo = (struct PARAM_CUSTOM_BIN_FILE_RD_T *)
			kalMemAlloc(sizeof(struct PARAM_CUSTOM_BIN_FILE_RD_T),
				    VIR_MEM_TYPE);

		if (prBinFileRDInfo == NULL) {
			DBGLOG(REQ, ERROR,
				"Failed to allocate memory for read info\n");
			kalMemFree(pucFullBinContent, VIR_MEM_TYPE, u4FileSize);
			release_firmware(prFirmware);
			return -ENOMEM;
		}

		/* Read firmware content in 16-byte chunks */
		for (u4CurrentOffset = 0;
			u4CurrentOffset < u4FileSize;
			u4CurrentOffset += 16) {
			uint32_t u4ChunkSize =
			(u4FileSize - u4CurrentOffset > 16) ?
			16 : (u4FileSize - u4CurrentOffset);

			kalMemZero(prBinFileRDInfo,
				sizeof(struct PARAM_CUSTOM_BIN_FILE_RD_T));

			prBinFileRDInfo->u4Offset = u4CurrentOffset;
			prBinFileRDInfo->u4Length = u4ChunkSize;
			prBinFileRDInfo->u4Type = u4Type;

			rStatus =
			kalIoctl(prGlueInfo,
				wlanoidQueryProcessAccessBinFileReadByType,
				prBinFileRDInfo,
				sizeof(struct PARAM_CUSTOM_BIN_FILE_RD_T),
				&u4QryInfoLen);

			if (rStatus != WLAN_STATUS_SUCCESS) {
				DBGLOG(REQ, ERROR,
					"kalIoctl failed at offset %d, status=0x%x\n",
					u4CurrentOffset, rStatus);
				break;
			}

			/* Copy chunk to full content buffer */
			kalMemCopy(pucFullBinContent + u4CurrentOffset,
				prBinFileRDInfo->aBinContent, u4ChunkSize);
		}

		/* Print complete binary content to kernel log */
		if (rStatus == WLAN_STATUS_SUCCESS) {
			DBGLOG_MEM32(REQ, INFO, pucFullBinContent, u4FileSize);
			i4BytesWritten =
				kalScnprintf(pcCommand, i4TotalLen,
				"VEEPROM file %s read successfully, length=%d bytes\n",
				aucFileName, u4FileSize);
		} else {
			i4BytesWritten = kalScnprintf(pcCommand, i4TotalLen,
						      "Failed to read VEEPROM file %s, status=0x%x\n",
						      aucFileName, rStatus);
		}

		/* Cleanup */
		if (pucFullBinContent)
			kalMemFree(pucFullBinContent, VIR_MEM_TYPE, u4FileSize);
		if (prBinFileRDInfo)
			kalMemFree(prBinFileRDInfo, VIR_MEM_TYPE,
				   sizeof(struct PARAM_CUSTOM_BIN_FILE_RD_T));
		release_firmware(prFirmware);

		return i4BytesWritten;
	}

	DBGLOG(REQ, ERROR,
			"Not support type %d!\n", u4Type);
	return i4BytesWritten;
}
#endif

int32_t priv_driver_cmds(struct GLUE_INFO *prGlueInfo,
			 struct net_device *prNetDev, int8_t *pcCommand,
			 int32_t i4TotalLen)
{
	int32_t i4BytesWritten = 0;
	uint8_t ucCmdFound = FALSE;
	PRIV_CMD_FUNCTION pfHandler = NULL;
	int8_t *pcTempCmd;
	int32_t i4CmdSize = i4TotalLen + 1;

	if (!prGlueInfo) {
		DBGLOG(REQ, WARN, "argument is NULL\n");
		return -1;
	}

	if (prGlueInfo->u4HaltFlag) {
		DBGLOG(REQ, WARN, "wlan is halt, skip priv_driver_cmds\n");
		return -1;
	}

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	pcTempCmd = (int8_t *) kalMemZAlloc(i4CmdSize, VIR_MEM_TYPE);
	if (!pcTempCmd) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return 0;
	}
	kalMemCopy(pcTempCmd, pcCommand, i4TotalLen);
	pcTempCmd[i4TotalLen] = '\0';

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	pfHandler = get_priv_cmd_handler(pcCommand, i4TotalLen);
	if (pfHandler != NULL) {
		i4BytesWritten = pfHandler(prNetDev, pcCommand, i4TotalLen);
		ucCmdFound = TRUE;
	}

#if CFG_EXT_FEATURE
	if (!ucCmdFound) {
		pfHandler = get_priv_cmd_ext_handler(
			pcCommand, i4TotalLen);
		if (pfHandler != NULL) {
			i4BytesWritten = pfHandler(prNetDev,
				pcCommand, i4TotalLen);
			ucCmdFound = TRUE;
		}
	}
#endif

	/* Can't find suitable command handler function */
	if (ucCmdFound == FALSE)
		i4BytesWritten = priv_cmd_not_support(prNetDev, pcCommand,
						      i4TotalLen);

	if (i4BytesWritten >= 0) {
		if (i4BytesWritten >= i4TotalLen) {
			DBGLOG(REQ, WARN,
			       "i4BytesWritten %d >= i4TotalLen %d\n",
			       i4BytesWritten, i4TotalLen);
			i4BytesWritten = i4TotalLen - 1;
		}
		DBGLOG(REQ, LOUD, "success, i4BytesWritten:%d, i4TotalLen:%d\n",
		       i4BytesWritten, i4TotalLen);

		pcCommand[i4BytesWritten] = '\0';
		i4BytesWritten++;
	} else {
		DBGLOG(REQ, WARN, "Cmd failed, status:%d\n", i4BytesWritten);
		i4BytesWritten = kalScnprintf(pcCommand, i4TotalLen,
		      "\nError executing command \"%s\", status: %d\n",
		      pcTempCmd, i4BytesWritten);
	}

	if (pcTempCmd)
		kalMemFree(pcTempCmd, VIR_MEM_TYPE, i4CmdSize);

	return i4BytesWritten;

} /* priv_driver_cmds */

#ifdef CFG_ANDROID_AOSP_PRIV_CMD
int android_private_support_driver_cmd(struct net_device *prNetDev,
	struct ifreq *prReq, int i4Cmd)
{
	struct android_wifi_priv_cmd priv_cmd;
	char *command = NULL;
	int ret = 0, bytes_written = 0;
	struct GLUE_INFO *prGlueInfo = NULL;

	if (!prReq->ifr_data)
		return -EINVAL;

	if (copy_from_user(&priv_cmd, prReq->ifr_data, sizeof(priv_cmd)))
		return -EFAULT;
	/* total_len is controlled by the user. need check length */
	if (priv_cmd.total_len <= 0)
		return -EINVAL;

	command = kzalloc(priv_cmd.total_len, GFP_KERNEL);
	if (!command) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	if (copy_from_user(command, priv_cmd.buf, priv_cmd.total_len)) {
		ret = -EFAULT;
		goto FREE;
	}

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	bytes_written = priv_driver_cmds(prGlueInfo, prNetDev,
						command, priv_cmd.total_len);

	if (bytes_written == -EOPNOTSUPP) {
		/* Report positive status */
		bytes_written = kalSnprintf(command, priv_cmd.total_len,
						"%s", "NotSupport");
	}

	if (bytes_written >= 0) {
		/* priv_cmd in but no response */
		if ((bytes_written == 0) && (priv_cmd.total_len > 0))
			command[0] = '\0';

		if (bytes_written >= priv_cmd.total_len)
			bytes_written = priv_cmd.total_len;
		else
			bytes_written++;

		priv_cmd.used_len = bytes_written;

		if (copy_to_user(priv_cmd.buf, command, bytes_written))
			ret = -EFAULT;
	} else
		ret = bytes_written;

FREE:
		kfree(command);

	return ret;
}
#endif /* CFG_ANDROID_AOSP_PRIV_CMD */

int priv_support_driver_cmd(struct net_device *prNetDev,
			    struct ifreq *prReq, int i4Cmd)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int ret = 0;
	char *pcCommand = NULL;
	struct priv_driver_cmd_s *priv_cmd = NULL;
	int i4BytesWritten = 0;
	int i4TotalLen = 0;
	struct ifreq *prOriprReq = NULL;
	uint8_t *prOriprReqData = NULL;

	if (!prReq->ifr_data) {
		ret = -EINVAL;
		goto exit;
	}

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prOriprReq = prReq;
	prOriprReqData = prReq->ifr_data;
	if (!prGlueInfo) {
		DBGLOG(REQ, WARN, "No glue info\n");
		ret = -EFAULT;
		goto exit;
	}
	if (prGlueInfo->u4ReadyFlag == 0) {
		ret = -EINVAL;
		goto exit;
	}

	priv_cmd = kzalloc(sizeof(struct priv_driver_cmd_s), GFP_KERNEL);
	if (!priv_cmd) {
		DBGLOG(REQ, WARN, "alloc mem failed\n");
		return -ENOMEM;
	}

	if (copy_from_user(priv_cmd, prReq->ifr_data,
	    sizeof(struct priv_driver_cmd_s))) {
		DBGLOG(REQ, DEBUG, "copy_from_user fail\n");
		ret = -EFAULT;
		goto exit;
	}

	i4TotalLen = priv_cmd->total_len;

	if (i4TotalLen <= 0 || i4TotalLen > PRIV_CMD_SIZE) {
		ret = -EINVAL;
		DBGLOG(REQ, DEBUG, "i4TotalLen invalid\n");
		goto exit;
	}
	priv_cmd->buf[PRIV_CMD_SIZE - 1] = '\0';
	pcCommand = priv_cmd->buf;

	DBGLOG(REQ, DEBUG, "driver cmd \"%s\" on %s,(%p,%p)\n",
		pcCommand, prReq->ifr_name, prReq, prReq->ifr_data);

	i4BytesWritten = priv_driver_cmds(prGlueInfo, prNetDev,
						pcCommand, i4TotalLen);

	if (i4BytesWritten == -EOPNOTSUPP) {
		/* Report positive status */
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
					    "%s", "UNSUPPORTED");
		i4BytesWritten++;
	}
	if ((prOriprReq != prReq) || (prOriprReqData != prReq->ifr_data)) {
		DBGLOG(REQ, WARN, "Err!!prReq(%p,%p) prReq->ifr_data(%p,%p)\n",
			prReq, prOriprReq, prReq->ifr_data, prOriprReqData);
		ret = -EFAULT;
		goto exit;
	}

	if (i4BytesWritten >= 0) {
		priv_cmd->used_len = i4BytesWritten;
		if ((i4BytesWritten == 0) && (priv_cmd->total_len > 0))
			pcCommand[0] = '\0';
		if (i4BytesWritten >= priv_cmd->total_len)
			i4BytesWritten = priv_cmd->total_len;
		else
			i4BytesWritten++;
		priv_cmd->used_len = i4BytesWritten;
		if (copy_to_user(prReq->ifr_data, priv_cmd,
				i4BytesWritten)) {
			ret = -EFAULT;
			DBGLOG(REQ, DEBUG, "copy fail");
		}
	} else
		ret = i4BytesWritten;

exit:
	kfree(priv_cmd);

	return ret;
}				/* priv_support_driver_cmd */

#if CFG_SUPPORT_DYNAMIC_PWR_LIMIT
/* dynamic tx power control */
int priv_driver_set_power_control(struct net_device *prNetDev,
				  char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct PARAM_TX_PWR_CTRL_IOCTL rPwrCtrlParam = { 0 };
	u_int8_t fgIndex = FALSE;
	char *ptr = pcCommand, *ptr2 = NULL;
	char *str = NULL, *cmd = NULL, *name = NULL, *setting = NULL;
	uint8_t index = 0;
	uint32_t u4SetInfoLen = 0;

	while ((str = strsep(&ptr, " ")) != NULL) {
		if (kalStrLen(str) <= 0)
			continue;
		if (cmd == NULL)
			cmd = str;
		else if (name == NULL)
			name = str;
		else if (fgIndex == FALSE) {
			ptr2 = str;
			if (kalkStrtou8(str, 0, &index) != 0) {
				DBGLOG(REQ, DEBUG,
				       "index is wrong: %s\n", ptr2);
				return -1;
			}
			fgIndex = TRUE;
		} else if (setting == NULL) {
			setting = str;
			break;
		}
	}

	if ((name == NULL) || (fgIndex == FALSE)) {
		DBGLOG(REQ, DEBUG, "name(%s) or fgIndex(%d) is wrong\n",
		       name, fgIndex);
		return -1;
	}

	rPwrCtrlParam.fgApplied = (index == 0) ? FALSE : TRUE;
	rPwrCtrlParam.name = name;
	rPwrCtrlParam.index = index;
	rPwrCtrlParam.newSetting = setting;

	DBGLOG(REQ, DEBUG,
	       "applied=[%d], name=[%s], index=[%u], setting=[%s]\n",
	       rPwrCtrlParam.fgApplied,
	       rPwrCtrlParam.name,
	       rPwrCtrlParam.index,
	       rPwrCtrlParam.newSetting);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	kalIoctl(prGlueInfo,
		 wlanoidTxPowerControl,
		 (void *)&rPwrCtrlParam,
		 sizeof(struct PARAM_TX_PWR_CTRL_IOCTL),
		 &u4SetInfoLen);

	return 0;
}
#endif

#if CFG_MTK_WIFI_SW_WFDMA
int priv_driver_set_sw_wfdma(
	struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct mt66xx_chip_info *prChipInfo;
	struct BUS_INFO *prBusInfo;
	struct SW_WFDMA_INFO *prSwWfdmaInfo;
	uint32_t u4CfgSetNum = 0, u4Ret = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };

	struct PARAM_CUSTOM_KEY_CFG_STRUCT rKeyCfgInfo;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);
	prAdapter = prGlueInfo->prAdapter;
	if (prAdapter == NULL)
		return -1; /* WLAN_STATUS_ADAPTER_NOT_READY */

	prChipInfo = prAdapter->chip_info;
	prBusInfo = prChipInfo->bus_info;
	prSwWfdmaInfo = &prBusInfo->rSwWfdmaInfo;

	kalMemZero(&rKeyCfgInfo, sizeof(rKeyCfgInfo));

	wlanCleanAllEmCfgSetting(prAdapter);


	if (i4Argc >= 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 10, &u4CfgSetNum);
		if (u4Ret != 0) {
			DBGLOG(REQ, ERROR,
			       "apcArgv[2] format fail erro code:%d\n",
			       u4Ret);
			return -1;
		}

		DBGLOG(REQ, DEBUG, "SwWfdma=%d\n", u4CfgSetNum);
		if (prSwWfdmaInfo->rOps.enable)
			prSwWfdmaInfo->rOps.enable(
				prGlueInfo, u4CfgSetNum != 0);
	}
	return i4BytesWritten;
}				/* priv_driver_set_sw_wfdma */
#endif

#if CFG_SUPPORT_CSI
int priv_driver_set_csi(struct net_device *prNetDev,
			char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	int32_t i4Ret = 0;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	signed char *apcArgv[WLAN_CFG_ARGV_MAX] = {NULL};
	uint8_t aucMacAddr[MAC_ADDR_LEN] = {0};
	struct CMD_CSI_CONTROL_T *prCSICtrl = NULL;
	struct CSI_INFO_T *prCSIInfo = NULL;
	enum CSI_OUTPUT_METHOND_COMMAND eOutPut;
	enum CSI_STA_MAC_MODE_T eStaMode;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, DEBUG, "[CSI] command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "[CSI] argc is %i\n", i4Argc);

	prCSIInfo = glCsiGetCSIInfo(prGlueInfo);

	prCSICtrl = (struct CMD_CSI_CONTROL_T *) kalMemAlloc(
			sizeof(struct CMD_CSI_CONTROL_T), VIR_MEM_TYPE);
	if (!prCSICtrl) {
		DBGLOG(REQ, LOUD,
			"[CSI] allocate memory for prCSICtrl failed\n");
		i4BytesWritten = -1;
		goto out;
	}

	if (i4Argc < CSI_OPT_1 || i4Argc > CSI_OPT_7) {
		DBGLOG(REQ, ERROR, "[CSI] argc %i is invalid\n", i4Argc);
		i4BytesWritten = -1;
		goto out;
	}

	i4Ret = kalkStrtou8(apcArgv[1], 0, &(prCSICtrl->ucMode));
	if (i4Ret) {
		DBGLOG(REQ, LOUD,
			"[CSI] parse csi mode error u4Ret=%d\n", i4Ret);
		i4BytesWritten = -1;
		goto out;
	}

	if (prCSICtrl->ucMode >= CSI_CONTROL_MODE_NUM) {
		DBGLOG(REQ, ERROR, "[CSI] Invalid csi mode %d\n",
				prCSICtrl->ucMode);
		i4BytesWritten = -1;
		goto out;
	}
	prCSIInfo->ucMode = prCSICtrl->ucMode;
	prCSICtrl->ucBandIdx = glCsiGetBandIdx(prGlueInfo);

#if CFG_SUPPORT_CSI_ACTIVE
	if ((prCSIInfo->ucIsInActiveCSI) &&
		(prCSICtrl->ucMode != CSI_CONTROL_MODE_STOP)) {
		DBGLOG(REQ, ERROR,
			"[CSI] In Active TX CSI mode, cannot start/setting. Need STOP first\n");
		goto out;
	}
#endif /* CFG_SUPPORT_CSI_ACTIVE */

#if CFG_SUPPORT_CSI_VNI
	if ((prCSICtrl->ucMode == CSI_CONTROL_MODE_START) &&
		(prCSIInfo->eCSIOutput != CSI_OUTPUT_VNI) &&
		(glCsiAllocDynamicBuffer(prGlueInfo) != TRUE)) {
		DBGLOG(REQ, ERROR,
			"[CSI] allocate memory for dynamic buffer failed\n");
		i4BytesWritten = -1;
		goto out;
	}
#endif /* CFG_SUPPORT_CSI_VNI */

	if (prCSICtrl->ucMode == CSI_CONTROL_MODE_STOP ||
		prCSICtrl->ucMode == CSI_CONTROL_MODE_START) {
		glCsiSetEnable(prGlueInfo,
			       prCSIInfo,
			       prCSICtrl->ucMode == CSI_CONTROL_MODE_START);

		if (prCSICtrl->ucMode == CSI_CONTROL_MODE_STOP) {
			glCsiFreeStaList(prGlueInfo);
#if CFG_SUPPORT_CSI_MONITOR_MODE
			glCsiFreeMonitorInfo(prGlueInfo);
			prCSIInfo->ucMonitorNumber = 0;
#endif /* CFG_SUPPORT_CSI_MONITOR_MODE */
		}

#if CFG_SUPPORT_CSI_FORCE_LATCH_CE1
		prCSICtrl->ucIsForceLatchCE1 = prCSIInfo->ucIsForceLatchCE1;
#endif /* CFG_SUPPORT_CSI_FORCE_LATCH_CE1 */

		goto send_cmd;
	}

#if CFG_SUPPORT_CSI_MONITOR_MODE
	if (prCSICtrl->ucMode == CSI_CONTROL_MODE_STOP_MONITOR_MODE) {
		prCSIInfo->ucMonitorNumber = 0;
		glCsiFreeMonitorInfo(prGlueInfo);
		goto send_cmd;
	}

	if (prCSICtrl->ucMode == CSI_CONTROL_MODE_START_MONITOR_MODE) {
		i4Ret = kalkStrtou8(apcArgv[2], 0, &(prCSICtrl->ucCfgItem));
		if (i4Ret) {
			DBGLOG(REQ, LOUD,
				"[CSI] parse cfg item error i4Ret=%d\n", i4Ret);
			i4BytesWritten = -1;
			goto out;
		}
		prCSIInfo->ucEnTMR = prCSICtrl->ucCfgItem;
		goto send_cmd;
	}
#endif /* CFG_SUPPORT_CSI_MONITOR_MODE */

	if (i4Argc < CSI_OPT_3) {
		DBGLOG(REQ, ERROR, "[CSI] argc %i is invalid\n", i4Argc);
		i4BytesWritten = -1;
		goto out;
	}

	i4Ret = kalkStrtou8(apcArgv[2], 0, &(prCSICtrl->ucCfgItem));
	if (i4Ret) {
		DBGLOG(REQ, LOUD,
			"[CSI] parse cfg item error i4Ret=%d\n", i4Ret);
		i4BytesWritten = -1;
		goto out;
	}

	if (prCSICtrl->ucCfgItem >= CSI_CONFIG_ITEM_NUM) {
		DBGLOG(REQ, ERROR, "[CSI] Invalid csi cfg_item %u\n",
			prCSICtrl->ucCfgItem);
		i4BytesWritten = -1;
		goto out;
	}

	i4Ret = kalkStrtou8(apcArgv[3], 0, &(prCSICtrl->ucValue1));
	if (i4Ret) {
		DBGLOG(REQ, LOUD,
			"[CSI] parse csi cfg value1 error i4Ret=%d\n", i4Ret);
		i4BytesWritten = -1;
		goto out;
	}
	prCSIInfo->ucValue1[prCSICtrl->ucCfgItem] = prCSICtrl->ucValue1;

#if CFG_SUPPORT_CSI_FORCE_LATCH_CE1
	if (prCSICtrl->ucMode == CSI_CONTROL_MODE_SET &&
		prCSICtrl->ucCfgItem == CSI_CONFIG_FORCE_LATCH_CE1) {
		prCSIInfo->ucIsForceLatchCE1 = prCSICtrl->ucValue1;
		goto out;
	}
#endif /* CFG_SUPPORT_CSI_FORCE_LATCH_CE1 */

#if CFG_SUPPORT_CSI_MONITOR_MODE
	if (prCSICtrl->ucMode == CSI_CONTROL_MODE_SET &&
		prCSICtrl->ucCfgItem == CSI_CONFIG_MONITOR_MODE_TA_RA) {

		switch (prCSICtrl->ucValue1) {
		case CSI_MONITOR_MODE_REMOVE_TA_RA:
		case CSI_MONITOR_MODE_ADD_TA_RA:
			if (i4Argc < CSI_OPT_7) {
				DBGLOG(REQ, ERROR,
					"[CSI] Monitor mode argc num invalid\n");
				i4BytesWritten = -1;
				goto out;
			}

			i4Ret = kalkStrtou8(apcArgv[4], 0,
				&(prCSICtrl->ucEnableTA));
			if (i4Ret < 0) {
				i4BytesWritten = -1;
				goto out;
			}

			i4Ret = wlanHwAddrToBin(apcArgv[5],
				prCSICtrl->aucTA);
			if (i4Ret < 0) {
				DBGLOG(REQ, ERROR,
					"[CSI] Check your TA mac addr format: xx:xx:xx:xx:xx:xx!! i4Ret=%d\n",
					i4Ret);
				i4BytesWritten = -1;
				goto out;
			}

			i4Ret = kalkStrtou8(apcArgv[6], 0,
				&(prCSICtrl->ucEnableRA));
			if (i4Ret < 0) {
				i4BytesWritten = -1;
				goto out;
			}

			i4Ret = wlanHwAddrToBin(apcArgv[7],
				prCSICtrl->aucRA);
			if (i4Ret < 0) {
				DBGLOG(REQ, ERROR,
					"[CSI] Check your RA mac addr format: xx:xx:xx:xx:xx:xx!! i4Ret=%d\n",
					i4Ret);
				i4BytesWritten = -1;
				goto out;
			}

			/* Add/Remove in global array */
			if (!glCsiMoniterTableAddRemove(prGlueInfo,
				prCSICtrl)) {
				DBGLOG(REQ, ERROR,
					"[CSI] Monitor mode table add/remove fail!\n");
				i4BytesWritten = -1;
				goto out;
			}

			break;

		case CSI_MONITOR_MODE_GET_TA_RA:
			/* global table dump */
			i4BytesWritten = glCsiMoniterTableDump(prGlueInfo,
				pcCommand,
				i4TotalLen);

			break;

		}

		goto out;
	}
#endif /* CFG_SUPPORT_CSI_MONITOR_MODE */

	if (prCSICtrl->ucCfgItem == CSI_CONFIG_OUTPUT_METHOD) {
		eOutPut = (enum CSI_OUTPUT_METHOND_COMMAND) prCSICtrl->ucValue1;
		if (eOutPut == CSI_PROC_FILE_COMMAND) {
			prCSIInfo->eCSIOutput = CSI_OUTPUT_PROC_FILE;
			DBGLOG(REQ, DEBUG,
				"[CSI] Set CSI data output to proc file\n");
		} else if (eOutPut == CSI_VENDOR_EVENT_COMMAND) {
			prCSIInfo->eCSIOutput = CSI_OUTPUT_VENDOR_EVENT;
			DBGLOG(REQ, DEBUG,
				"[CSI] Set CSI data output to vendor event\n");
#if CFG_SUPPORT_CSI_VNI
		} else if (eOutPut == CSI_VNI_COMMAND) {
			prCSIInfo->eCSIOutput = CSI_OUTPUT_VNI;
			DBGLOG(REQ, DEBUG,
				"[CSI] Set CSI data output to Virtuall Network Interface\n");
#endif /* CFG_SUPPORT_CSI_VNI */
		} else {
			DBGLOG(REQ, ERROR,
				"[CSI] Invalid csi output method %d\n",
				eOutPut);
			i4BytesWritten = -1;
		}
		goto out;
	}

	if (i4Argc >= CSI_OPT_4) {
		i4Ret = kalkStrtou32(apcArgv[4], 0, &(prCSICtrl->u4Value2));
		if (i4Ret) {
			DBGLOG(REQ, LOUD,
				"[CSI] parse csi cfg value2 error i4Ret=%d\n",
				i4Ret);
			i4BytesWritten = -1;
			goto out;
		}
		prCSIInfo->u4Value2[prCSICtrl->ucCfgItem] = prCSICtrl->u4Value2;
	}

#if CFG_SUPPORT_CSI_ACTIVE
	if (prCSICtrl->ucMode == CSI_CONTROL_MODE_START_ACTIVE) {
		i4Ret = kalkStrtou16(apcArgv[5], 0, &(prCSICtrl->u2WlanIdx));
		if (i4Ret) {
			DBGLOG(REQ, LOUD,
				"[CSI] parse csi cfg value3 error i4Ret=%d\n",
				i4Ret);
			i4BytesWritten = -1;
			goto out;
		}
		prCSIInfo->u2WlanIdx = prCSICtrl->u2WlanIdx;
		prCSIInfo->ucIsInActiveCSI = TRUE;
		goto send_cmd;
	}
#endif /* CFG_SUPPORT_CSI_ACTIVE */

	if (i4Argc == CSI_OPT_5) {
		i4Ret = wlanHwAddrToBin(apcArgv[5], &aucMacAddr[0]);
		if (i4Ret < 0) {
			DBGLOG(REQ, ERROR,
				"[CSI] Check your mac addr format: xx:xx:xx:xx:xx:xx!! i4Ret=%d\n",
				i4Ret);
			i4BytesWritten = -1;
			goto out;
		}
		COPY_MAC_ADDR(prCSICtrl->aucMacAddr, aucMacAddr);
	}

	/* Check invalid chain number 1~16 */
	if ((prCSICtrl->ucCfgItem == CSI_CONFIG_CHAIN_NUMBER) &&
		  ((prCSICtrl->ucValue1 > 16) || (prCSICtrl->ucValue1 < 1))) {
		DBGLOG(REQ, ERROR,
			"[CSI] Invalid chain number: %d\n",
			prCSICtrl->ucValue1);
		i4BytesWritten = -1;
		goto out;
	}

	if (prCSICtrl->ucCfgItem == CSI_CONFIG_BAND) {
		enum ENUM_MBMC_BN eBand = 0;

		eBand = (enum ENUM_MBMC_BN) prCSICtrl->ucValue1;
		if (eBand < ENUM_BAND_NUM) {
			DBGLOG(REQ, DEBUG, "[CSI] set band: %d\n", eBand);
			glCsiSetBandIdx(prGlueInfo, eBand);
			i4BytesWritten = 0;
			goto out;
		} else {
			DBGLOG(REQ, ERROR, "[CSI] Invalid band: %d\n", eBand);
			i4BytesWritten = -1;
			goto out;
		}
	}

	if (prCSICtrl->ucCfgItem == CSI_CONFIG_FILTER_MODE) {
		eStaMode = (enum CSI_STA_MAC_MODE_T) prCSICtrl->ucValue1;
		if (eStaMode == CSI_STA_MAC_ADD) {
			switch (prCSICtrl->u4Value2) {
			case CSI_STA_MAC_ADD:
				i4Ret = glCsiAddSta(prGlueInfo, prCSICtrl);
				if (i4Ret < 0) {
					i4BytesWritten = -1;
					goto out;
				}

				break;
			case CSI_STA_MAC_DEL:
				i4Ret = glCsiDelSta(prGlueInfo, prCSICtrl);
				if (i4Ret < 0) {
					i4BytesWritten = -1;
					goto out;
				}

				break;
			default:
				DBGLOG(REQ, ERROR,
					"[CSI] Invalid STA MAC mode: %d\n",
					prCSICtrl->u4Value2);
				break;
			}
		}
	}

send_cmd:
	DBGLOG(REQ, STATE,
	   "[CSI] Set band idx %d, mode %d, csi cfg item %d, value1 %d, value2 %d",
		prCSICtrl->ucBandIdx,
		prCSICtrl->ucMode, prCSICtrl->ucCfgItem,
		prCSICtrl->ucValue1, prCSICtrl->u4Value2);

	rStatus = kalIoctl(prGlueInfo, wlanoidSetCSIControl, prCSICtrl,
		sizeof(struct CMD_CSI_CONTROL_T), &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR,
			"[CSI] send CSI control cmd failed, rStatus %u\n",
			rStatus);
		i4BytesWritten = -1;
	}
#if CFG_SUPPORT_CSI_VNI
	else if ((prCSICtrl->ucMode == CSI_CONTROL_MODE_STOP) &&
		glCsiFreeDynamicBuffer(prGlueInfo) != TRUE) {
		DBGLOG(REQ, ERROR,
			"[CSI] free memory for dynamic buffer failed\n");
	}
#endif /* CFG_SUPPORT_CSI_VNI */

out:
	if (prCSICtrl)
		kalMemFree(prCSICtrl, VIR_MEM_TYPE,
				sizeof(struct CMD_CSI_CONTROL_T));

	return i4BytesWritten;
}
#endif

#if CFG_SUPPORT_RTT
int priv_driver_set_rtt(struct net_device *prNetDev,
			char *pcCommand, int i4TotalLen)
{
	uint32_t u4Ret;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint8_t aucTestMacAddr[] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66};
	struct GLUE_INFO *prGlueInfo = NULL;
	struct RTT_CAPABILITIES rRttCapabilities;
	struct PARAM_RTT_REQUEST *rttReq = NULL;
	struct PARAM_RTT_RESPONDER_REQ rttResponderReq;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);
	uint32_t u4BufLen;
	uint8_t ucType = 0;
	uint32_t u4Freq = 0;
	uint8_t ucWidth = WIFI_CHAN_WIDTH_80;

	prGlueInfo = *((struct GLUE_INFO **)netdev_priv(prNetDev));

	DBGLOG(REQ, TRACE, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc < 2)
		goto out;

	u4Ret = kalkStrtou8(apcArgv[1], 0, &ucType);
	if (u4Ret) {
		DBGLOG(REQ, ERROR, "parse ucType error %d\n", u4Ret);
		goto out;
	}

	/* test CMD_ID_RTT_GET_CAPABILITIES */
	if (ucType == 0) {
		kalMemZero(&rRttCapabilities, sizeof(rRttCapabilities));
		rStatus = kalIoctlByBssIdx(prGlueInfo,
				wlanoidGetRttCapabilities,
				&rRttCapabilities,
				sizeof(struct RTT_CAPABILITIES),
				&u4BufLen,
				ucBssIndex);
	}

	rttReq = kalMemAlloc(sizeof(struct PARAM_RTT_REQUEST), VIR_MEM_TYPE);
	if (!rttReq) {
		DBGLOG(RTT, ERROR, "fail to alloc memory for rttReq.\n");
		return -1;
	}
	/* test CMD_ID_RTT_RANGE_REQUEST: 11mc/11az ranging */
	if (ucType == 1 /* mc */ || ucType == 2 /* az */) {
		kalMemZero(rttReq, sizeof(struct PARAM_RTT_REQUEST));
		rttReq->fgEnable = true;
		rttReq->ucConfigNum = 1;

		/* Peer mac */
		if (i4Argc > 2)
			wlanHwAddrToBin(apcArgv[2], aucTestMacAddr);

		/* Peer frequency */
		if (i4Argc > 3)
			u4Ret = kalkStrtou32(apcArgv[3], 0, &u4Freq);

		/* Channel width */
		if (i4Argc > 4)
			u4Ret = kalkStrtou8(apcArgv[4], 0, &ucWidth);

		COPY_MAC_ADDR(rttReq->arRttConfigs[0].aucAddr, aucTestMacAddr);
		rttReq->arRttConfigs[0].eType = (ucType == 1) ?
			RTT_TYPE_11MC : RTT_TYPE_11AZ_NTB;
		rttReq->arRttConfigs[0].ePeer = RTT_PEER_AP;
		rttReq->arRttConfigs[0].rChannel.width =
			(enum WIFI_CHANNEL_WIDTH) ucWidth;
		rttReq->arRttConfigs[0].rChannel.center_freq =
			u4Freq ? u4Freq : 5180;
		rttReq->arRttConfigs[0].rChannel.center_freq0 = 0;
		rttReq->arRttConfigs[0].rChannel.center_freq1 = 0;
		rttReq->arRttConfigs[0].u2BurstPeriod = 0;
		rttReq->arRttConfigs[0].u2NumBurstExponent = 0;
		rttReq->arRttConfigs[0].u2PreferencePartialTsfTimer = 0;
		rttReq->arRttConfigs[0].ucNumFramesPerBurst = 14;
		rttReq->arRttConfigs[0].ucNumRetriesPerRttFrame = 3;
		rttReq->arRttConfigs[0].ucNumRetriesPerFtmr = 0;
		rttReq->arRttConfigs[0].ucLciRequest = 0;
		rttReq->arRttConfigs[0].ucLcrRequest = 0;
		rttReq->arRttConfigs[0].ucBurstDuration = 11;
		rttReq->arRttConfigs[0].ePreamble = (ucType == 1) ?
			WIFI_RTT_PREAMBLE_VHT : WIFI_RTT_PREAMBLE_HE;
		rttReq->arRttConfigs[0].eBw = rttBssBwToRttBw(ucWidth);
		rttReq->arRttConfigs[0].ucASAP = 1;
		rttReq->arRttConfigs[0].ucFtmMinDeltaTime = 40;

		rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidHandleRttRequest,
				rttReq,
				sizeof(struct PARAM_RTT_REQUEST),
				&u4BufLen,
				ucBssIndex);
	}

	/* test CMD_ID_RTT_RANGE_REQUEST: cancel ranging */
	if (ucType == 3) {
		kalMemZero(rttReq, sizeof(struct PARAM_RTT_REQUEST));
		rttReq->fgEnable = false;

		rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidHandleRttRequest,
				rttReq,
				sizeof(struct PARAM_RTT_REQUEST),
				&u4BufLen,
				ucBssIndex);
	}

	/* test enable/disable responder */
	if (ucType == 4 || ucType == 5) {
		kalMemZero(&rttResponderReq,
			sizeof(struct PARAM_RTT_RESPONDER_REQ));

		rttResponderReq.eReqType = (ucType == 4) ?
				RTT_RESPONDER_REQ_ENABLE_RESPONDER :
				RTT_RESPONDER_REQ_CANCEL_RESPONDER;

		rStatus = kalIoctlByBssIdx(prGlueInfo,
				wlanoidHandleRttResponderReq,
				&rttResponderReq,
				sizeof(struct PARAM_RTT_RESPONDER_REQ),
				&u4BufLen,
				ucBssIndex);
	}

out:
	kalMemFree(rttReq, VIR_MEM_TYPE, sizeof(struct PARAM_RTT_REQUEST));
	return (rStatus == WLAN_STATUS_SUCCESS) ? 0 : -1;
}
#endif

#if (CFG_SUPPORT_MSR == 1)
int priv_driver_set_zero_handoff(struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0;
	int32_t i4BytesWritten = -1;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint8_t aucMacAddr[MAC_ADDR_LEN] = {0};
	uint8_t ucBssIndex, ucZhHwBssIdx;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(INIT, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	/*  format: set_zh Bssidx ZhHwBssIdx CoLocBssid'
	 *  1. iwpriv wlan0 driver 'set_zh 0 1 aa:bb:cc:dd:ee:ff' (enable)
	 *  2. iwpriv wlan0 driver 'set_zh 0 255' (disable)
	 */
	if (i4Argc >= 3) {
		struct BSS_INFO *prBssInfo;

		i4BytesWritten = kalkStrtou8(apcArgv[1], 0, &ucBssIndex);
		if (i4BytesWritten) {
			DBGLOG(REQ, ERROR, "parse ucBssIndex error %d\n",
					i4BytesWritten);
			return -1;
		}

		if (!IS_BSS_INDEX_AIS(prAdapter, ucBssIndex)) {
			DBGLOG(REQ, ERROR, "ucBssIndex %d is not STA\n",
					ucBssIndex);
			return -1;
		}

		i4BytesWritten = kalkStrtou8(apcArgv[2], 0, &ucZhHwBssIdx);
		if (i4BytesWritten) {
			DBGLOG(REQ, ERROR, "parse ucZhHwBssIdx error %d\n",
					i4BytesWritten);
			return -1;
		}

		if (i4Argc >= 4)
			wlanHwAddrToBin(apcArgv[3], &aucMacAddr[0]);

		DBGLOG(INIT, DEBUG,
		     "ZH: Bss%d ZhOM=%d co-located BSSID " MACSTR"\n",
		     ucBssIndex, ucZhHwBssIdx, aucMacAddr);

		prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIndex);

		if (ucZhHwBssIdx < HW_BSSID_NUM) {
			if (!kalIsZeroEtherAddr(aucMacAddr)) {
				prBssInfo->ucZhOwnMacIndex = ucZhHwBssIdx;
				COPY_MAC_ADDR(prBssInfo->aucZhCoBSSID,
					     aucMacAddr);
				nicUniCmdZeroHandoff(prAdapter, ucBssIndex);
				roamingFsmRunEventAbort(prAdapter, ucBssIndex);
				roamingFsmRunEventStart(prAdapter, ucBssIndex);
			} else {
				DBGLOG(REQ, ERROR,
					"parse CoLocBssid error %d\n",
					i4BytesWritten);
				return -1;
			}
		} else {
			/* clear ZhCoBSSID before update to notify FW */
			kalMemZero(prBssInfo->aucZhCoBSSID, MAC_ADDR_LEN);

			nicUniCmdZeroHandoff(prAdapter, ucBssIndex);

			/* reset ucZhOwnMacIndex after updated */
			prBssInfo->ucZhOwnMacIndex = INVALID_OMAC_IDX;
		}
	} else {
		DBGLOG(REQ, ERROR, "fail invalid data\n");
	}
	return i4BytesWritten;
}
#endif /* CFG_SUPPORT_MSR */

#if (CFG_SUPPORT_POWER_THROTTLING == 1)
int priv_driver_set_pwr_level(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret;
	int level = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	u4Ret = kalkStrtou32(apcArgv[1], 0, &level);
	if (u4Ret)
		DBGLOG(REQ, LOUD,
		       "parse get_mcr error (Address) u4Ret=%d\n",
		       u4Ret);

	prAdapter->u4PwrLevel = level;

	connsysPowerLevelNotify(prGlueInfo->prAdapter);

	return i4BytesWritten;
}

int priv_driver_set_pwr_temp(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret;
	int32_t i4ArgNum = 3;
	uint32_t u4MaxTemp = 0;
	uint32_t u4RecoveryTemp = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= i4ArgNum) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &u4MaxTemp);
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse get_mcr error (Address) u4Ret=%d\n",
			       u4Ret);

		u4Ret = kalkStrtou32(apcArgv[2], 0, &u4RecoveryTemp);
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse get_mcr error (Address) u4Ret=%d\n",
			       u4Ret);

		(prAdapter->rTempInfo).max_temp = u4MaxTemp;
		(prAdapter->rTempInfo).recovery_temp = u4RecoveryTemp;

		connsysPowerTempNotify(prGlueInfo->prAdapter);
	}

	return i4BytesWritten;
}
#endif

#if (CFG_WIFI_ISO_DETECT == 1)
/* Private Coex Ctrl Subcmd for Isolation Detection */
static int priv_driver_iso_detect(struct GLUE_INFO *prGlueInfo,
				struct COEX_CMD_HANDLER *prCoexCmdHandler,
				signed char *argv[])
{
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	uint32_t u4Ret = 0;
	uint32_t u4Data = 0;

	struct COEX_CMD_ISO_DETECT rCoexCmdIsoDetect;

	rCoexCmdIsoDetect.u4Isolation = 0;

	u4Ret = kalkStrtou32(argv[2], 0, &(rCoexCmdIsoDetect.u4IsoPath));
	if (u4Ret) {
		DBGLOG(REQ, LOUD,
		"Parse Iso Path failed u4Ret=%d\n", u4Ret);
		return WLAN_STATUS_INVALID_DATA;
	}

	u4Ret = kalkStrtou32(argv[3], 0, &(rCoexCmdIsoDetect.u4Channel));
	if (u4Ret) {
		DBGLOG(REQ, LOUD,
		"Parse channel failed u4Ret = %d\n", u4Ret);
		return WLAN_STATUS_INVALID_DATA;
	}

	u4Ret = kalkStrtou32(argv[4], 0, &u4Data);
	if (u4Ret) {
		DBGLOG(REQ, LOUD,
		"Parse channel failed u4Ret = %d\n", u4Ret);
		return WLAN_STATUS_INVALID_DATA;
	}

	rCoexCmdIsoDetect.u4IsoPath |= ((u4Data << 8) & BITS(8, 15));

	/* Copy Memory */
	kalMemCopy(prCoexCmdHandler->aucBuffer,
			&rCoexCmdIsoDetect,
			sizeof(struct COEX_CMD_ISO_DETECT));

	/* Ioctl Isolation Detect */
	rStatus = kalIoctl(prGlueInfo,
			wlanoidQueryCoexIso,
			prCoexCmdHandler,
			sizeof(struct COEX_CMD_HANDLER),
			&u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS)
		return WLAN_STATUS_FAILURE;

	/* If all pass, return u4Ret to 0 */
	return u4Ret;
}
#endif

/* Private Command for Coex Ctrl */
int priv_driver_coex_ctrl(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int32_t i4ArgNum = 2;
	signed char *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret = 0;
	int i4Offset = 0;
	enum ENUM_COEX_CMD_CTRL CoexCmdCtrl;
	struct COEX_CMD_HANDLER rCoexCmdHandler;

	if (!prNetDev) {
		DBGLOG(REQ, ERROR, "null prNetDev\n");
		return WLAN_STATUS_INVALID_DATA;
	}

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return WLAN_STATUS_FAILURE;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	/* Prevent Kernel Panic, set default i4ArgNum to 2 */
	if (i4Argc >= i4ArgNum) {

		/* Parse Coex SubCmd */
		u4Ret = kalkStrtou32(apcArgv[1], 0, &rCoexCmdHandler.u4SubCmd);
		if (u4Ret)
			return WLAN_STATUS_INVALID_DATA;

		CoexCmdCtrl =
			(enum ENUM_COEX_CMD_CTRL)rCoexCmdHandler.u4SubCmd;

		switch (CoexCmdCtrl) {
		case COEX_CMD_SET_RX_DATA_INFO:
			break;

		/* Isolation Detection */
		case COEX_CMD_GET_INFO:
			break;

		case COEX_CMD_GET_ISO_DETECT:
		{
#if (CFG_WIFI_ISO_DETECT == 1)
			struct COEX_CMD_ISO_DETECT *prCoexCmdIsoDetect;
			int32_t i4SubArgNum = 5;

			DBGLOG(REQ, ERROR,
			"COEX_CMD_GET_ISO_DETECT : i4Argc not match %d\n",
			i4Argc);

			/* Safely dereference "argv[3]".*/
			if (i4Argc != i4SubArgNum)
				break;

			/* Isolation Detection Method */
			u4Ret = priv_driver_iso_detect(prGlueInfo,
							&rCoexCmdHandler,
							apcArgv);
			if (u4Ret)
				return -1;

			/* Get Isolation value */
			prCoexCmdIsoDetect =
				(struct COEX_CMD_ISO_DETECT *)
						rCoexCmdHandler.aucBuffer;

			/* Set Return i4BytesWritten Value */
			i4Offset = snprintf(pcCommand, i4TotalLen, "%d",
				(prCoexCmdIsoDetect->u4Isolation / 2));
			if (i4Offset < 0) {
				DBGLOG(REQ, ERROR, "snprintf returns fail %d\n",
				       i4Offset);
				break;
			}

			DBGLOG(REQ, DEBUG, "Isolation: %d\n",
				(prCoexCmdIsoDetect->u4Isolation / 2));
#endif
			break;
		}
		/* Default Coex Cmd */
		default:
			break;
		}

		/* Set Return i4BytesWritten Value */
		i4BytesWritten = (int32_t)i4Offset;
	}
	return i4BytesWritten;
}

#if (CFG_WIFI_GET_DPD_CACHE == 1)
int priv_driver_get_dpd_cache(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4BytesWritten = 0, i4Argc = 0;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct PARAM_GET_DPD_CACHE *prDpdCache = NULL;
	uint8_t idx = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	prDpdCache = (struct PARAM_GET_DPD_CACHE *)kalMemAlloc(
			sizeof(struct PARAM_GET_DPD_CACHE), VIR_MEM_TYPE);
	if (!prDpdCache) {
		DBGLOG(REQ, ERROR, "Allocate prDpdCache failed!\n");
		i4BytesWritten = -1;
		goto out;
	}

	rStatus = kalIoctl(prGlueInfo, wlanoidQueryDpdCache, prDpdCache,
			   sizeof(struct PARAM_GET_DPD_CACHE), &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS)
		goto out;

	i4BytesWritten += kalScnprintf(pcCommand + i4BytesWritten,
		   i4TotalLen - i4BytesWritten,
		   "\nCurrent DPD Cache:\n");

	for (idx = 0; idx < prDpdCache->ucDpdCacheNum; idx++) {
		i4BytesWritten += kalScnprintf(pcCommand + i4BytesWritten,
		   i4TotalLen - i4BytesWritten,
		   "Cache[%u] = WF%u ch%u\n",
		   idx,
		   prDpdCache->ucDpdCachePath[idx],
		   prDpdCache->u4DpdCacheCh[idx]);
	}

	DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);

out:

	if (prDpdCache)
		kalMemFree(prDpdCache, VIR_MEM_TYPE,
			sizeof(struct PARAM_GET_DPD_CACHE));

	return i4BytesWritten;
}
#endif /* CFG_WIFI_GET_DPD_CACHE */

#if CFG_SUPPORT_PCIE_GEN_SWITCH
int priv_driver_set_pcie_speed(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct mt66xx_chip_info *prChipInfo;
	struct BUS_INFO *prBusInfo;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t status = 0;
	uint8_t ucPcieSpeed = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc != 2) {
		DBGLOG(REQ, ERROR, "argc(%d) is error\n", i4Argc);
		return -1;
	}

	status = kalkStrtou8(apcArgv[1], 0, &ucPcieSpeed);
	if (status) {
		DBGLOG(REQ, ERROR, "parse ucPcieSpeed error u4Ret=%d\n",
			status);
		ucPcieSpeed = 0;
	}

	if (ucPcieSpeed > MAX_PCIE_SPEED) {
		DBGLOG(REQ, ERROR, "invalid pcie speed %d\n", ucPcieSpeed);
		return -1;
	}

	prAdapter = prGlueInfo->prAdapter;
	if (prAdapter == NULL)
		return -1; /* WLAN_STATUS_ADAPTER_NOT_READY */

	prChipInfo = prAdapter->chip_info;
	prBusInfo = prChipInfo->bus_info;
	if (prBusInfo->setPcieSpeed)
		prBusInfo->setPcieSpeed(prGlueInfo, ucPcieSpeed);

	return i4Argc;
}
#endif
#if (CFG_EAP_PCIE_GEN_SWITCH == 1)
int priv_driver_set_pcie_mode(struct net_device *prNetDev,
			 char *pcCommand, int i4TotalLen)
{
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Ret = -1;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint8_t ucGen = 3;
	uint8_t ucLane = 1;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct CMD_UPDATE_PCIE_PARAM *prCmdPcieStatus;
	uint32_t u4SetInfoLen = 0;

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(INIT, TRACE, "[GEN_SWITCH] command is %s\n", pcCommand);

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	i4Ret = kalkStrtou8(apcArgv[1], 0, &ucGen);
	if (i4Ret) {
		DBGLOG(REQ, ERROR, "[GEN_SWITCH] ucGen %d\n", i4Ret);
		return WLAN_STATUS_INVALID_DATA;
	}
	i4Ret = kalkStrtou8(apcArgv[2], 0, &ucLane);
	if (i4Ret) {
		DBGLOG(REQ, ERROR, "[GEN_SWITCH] ucLane %d\n", i4Ret);
		return WLAN_STATUS_INVALID_DATA;
	}

	DBGLOG(REQ, TRACE, "[GEN_SWITCH] ucGen=%d, ucLane=%d\n", ucGen, ucLane);

	prCmdPcieStatus = (struct CMD_UPDATE_PCIE_PARAM *) kalMemAlloc(
			sizeof(struct CMD_UPDATE_PCIE_PARAM), VIR_MEM_TYPE);
	if (!prCmdPcieStatus) {
		DBGLOG(REQ, TRACE,
			"[GEN_SWITCH] allocate memory for failed\n");
		return rStatus;
	}
	prCmdPcieStatus->ucGen = ucGen;
	prCmdPcieStatus->ucLane = ucLane;

	rStatus = kalIoctl(prGlueInfo,
		wlanoidSetPcieMode,
		prCmdPcieStatus,
		sizeof(struct CMD_UPDATE_PCIE_PARAM),
		&u4SetInfoLen);

	if (prCmdPcieStatus)
		kalMemFree(prCmdPcieStatus, VIR_MEM_TYPE,
		sizeof(struct CMD_UPDATE_PCIE_PARAM));

	return rStatus;
}
int priv_driver_get_pcie_mode(struct net_device *prNetDev,
			 char *pcCommand, int i4TotalLen)
{
	int32_t i4BytesWritten = 0, i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	struct GLUE_INFO *prGlueInfo = NULL;
	struct pci_dev *pci_dev = NULL;
	struct GL_HIF_INFO *prHifInfo = NULL;
	uint8_t ucGen = 0, ucLane = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo)
		return i4BytesWritten;

	prHifInfo = &prGlueInfo->rHifInfo;
	if (prHifInfo)
		pci_dev = prHifInfo->pdev;
	else
		return i4BytesWritten;

	pcie_gen_switch_get_pcie_mode(pci_dev, &ucGen, &ucLane);
	i4BytesWritten += kalScnprintf(pcCommand + i4BytesWritten,
		   i4TotalLen - i4BytesWritten,
		   "\n%d %d\n", ucGen, ucLane);

	DBGLOG(REQ, INFO, "command is %s\n", pcCommand);
	return i4BytesWritten;
}

#endif /* CFG_EAP_PCIE_GEN_SWITCH */

#if (CFG_SUPPORT_WIFI_6G_PWR_MODE == 1)
int priv_driver_set_6g_pwr_mode(struct net_device *prNetDev, char *pcCommand,
			int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS, u4BufLen = 0;
	int32_t i4BytesWritten = 0, i4Argc = 0, u4Ret = 0;
	uint8_t ucMode = 0, c = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);

	for (c = 0; (c < i4Argc) && (c + 1 < i4Argc); c++) {
		if (kalStrCmp(apcArgv[c], "mode") == 0) {
			u4Ret = kalkStrtou8(apcArgv[c+1], 0, &ucMode);
			if (u4Ret) {
				DBGLOG(REQ, ERROR,
					"parse set_6g_pwr_mode error Ret=%d\n",
					u4Ret);
				return WLAN_STATUS_INVALID_DATA;
			}
			rStatus = kalIoctl(prGlueInfo, wlanoidSet6GPwrMode,
				   &ucMode, sizeof(uint8_t), &u4BufLen);

			if (rStatus != WLAN_STATUS_SUCCESS)
				return WLAN_STATUS_FAILURE;
		}
	}

	i4BytesWritten += kalScnprintf(pcCommand + i4BytesWritten,
		   i4TotalLen - i4BytesWritten,
		   "Set 6G Power Mode = [%u] success\n", ucMode);

	return i4BytesWritten;

}
#endif

#if CFG_SUPPORT_WED_PROXY
int priv_driver_set_wed_enable(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t u4Ret = 0;
	int32_t Enable = -1;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE) {
		DBGLOG(REQ, ERROR, "input arg is null.\n");
		return -1;
	}

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	u4Ret = kalkStrtos32(apcArgv[1], 0, &Enable);
	if (u4Ret) {
		DBGLOG(REQ, ERROR, "kalkStrtos32 error %d\n", u4Ret);
		return -1;
	}

	if (Enable)
		kalIoctlByBssIdx(prGlueInfo, wlanoidWedAttachWarp,
				prNetDev, sizeof(struct net_device),
				&Enable, wlanGetBssIdx(prNetDev));
	else
		kalIoctlByBssIdx(prGlueInfo, wlanoidWedDetachWarp,
				prNetDev, sizeof(struct net_device),
				&Enable, wlanGetBssIdx(prNetDev));

	return 0;
}

int priv_driver_get_drv_mcr_directly(struct net_device *prNetDev,
				   char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret;

	/* Add Antenna Selection Input */
	/* INT_32 i4ArgNum_with_ant_sel = 3; */

	int32_t i4ArgNum = 2;

	struct CMD_ACCESS_REG rCmdAccessReg;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= i4ArgNum) {
		rCmdAccessReg.u4Address = 0;
		u4Ret = kalkStrtou32(apcArgv[1], 0, &(rCmdAccessReg.u4Address));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse get_drv_mcr error (Address) u4Ret=%d\n",
			       u4Ret);

		/* rCmdAccessReg.u4Address = kalStrtoul(apcArgv[1], NULL, 0); */
		rCmdAccessReg.u4Data = 0;

		DBGLOG(REQ, LOUD, "address is %x\n", rCmdAccessReg.u4Address);

		rStatus = kalIoctl(prGlueInfo, wlanoidQueryDrvMcrReadDirectly,
				   &rCmdAccessReg, sizeof(rCmdAccessReg),
				   &u4BufLen);

		DBGLOG(REQ, LOUD, "rStatus %u\n", rStatus);
		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;

		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen, "0x%08x",
					  (unsigned int)rCmdAccessReg.u4Data);
		DBGLOG(REQ, DEBUG, "command result is %s\n", pcCommand);
	}

	return i4BytesWritten;

}				/* priv_driver_get_drv_mcr */

int priv_driver_set_drv_mcr_directly(struct net_device *prNetDev,
				char *pcCommand,
				int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t u4Ret;

	/* Add Antenna Selection Input */
	/* INT_32 i4ArgNum_with_ant_sel = 4; */

	int32_t i4ArgNum = 3;

	struct CMD_ACCESS_REG rCmdAccessReg;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc >= i4ArgNum) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &(rCmdAccessReg.u4Address));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse get_drv_mcr error (Address) u4Ret=%d\n",
			       u4Ret);

		u4Ret = kalkStrtou32(apcArgv[2], 0, &(rCmdAccessReg.u4Data));
		if (u4Ret)
			DBGLOG(REQ, LOUD,
			       "parse get_drv_mcr error (Data) u4Ret=%d\n",
			       u4Ret);

		rStatus = kalIoctl(prGlueInfo, wlanoidSetDrvMcrWriteDirectly,
				   &rCmdAccessReg, sizeof(rCmdAccessReg),
				   &u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			return -1;

	}

	return i4BytesWritten;

}
#endif /* CFG_SUPPORT_WED_PROXY */

#if (CFG_SUPPORT_PWR_LMT_EMI == 1)
int priv_driver_get_power_limit_emi_data(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
#define PARSE_POWER_LIMIT_AGRC_NUM 3

	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4BytesWritten = 0, i4Argc = 0;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t u4RFBand, u4Channel;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);


	if (i4Argc != PARSE_POWER_LIMIT_AGRC_NUM) {
		DBGLOG(REQ, ERROR, "argc(%d) is error\n", i4Argc);
		return -1;
	}

	if (kalkStrtou32(apcArgv[1], 0, &u4RFBand)
		|| kalkStrtou32(apcArgv[2], 0, &u4Channel)) {
		DBGLOG(REQ, ERROR, "Parse error\n");
		return -1;
	}

	DBGLOG(REQ, STATE, "u4RFBand :%d, u4Channel :%d\n",
		u4RFBand, u4Channel);

	i4BytesWritten = rlmDomainReadPwrLimitEmiData(prAdapter,
		pcCommand,
		i4TotalLen,
		u4RFBand,
		u4Channel);

	return i4BytesWritten;
}
#endif /* CFG_SUPPORT_PWR_LMT_EMI == 1 */

#if (CFG_SUPPORT_TAS_HOST_CONTROL == 1)
int priv_driver_set_tasar(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4BytesWritten = 0, i4Argc = 0;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct tasar_scenrio_ctrl rScenrio = {0};

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "[TAS] command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "[TAS] argc is %i\n", i4Argc);

	if (kalStrLen(apcArgv[1]) != 2)
		return i4BytesWritten;

	/* Country Code */
	rScenrio.eMethod = TASAR_CONTROL_METHOD_COUNTRY;
	rScenrio.u4RegTblIndex = 0; /* not use */
	rScenrio.u2CountryCode += (uint16_t) apcArgv[1][0] << 8;
	rScenrio.u2CountryCode += (uint16_t) apcArgv[1][1];
	DBGLOG(REQ, LOUD, "[TAS] CC:%d\n", rScenrio.u2CountryCode);

	/* ECI */
	if (kalkStrtou32(apcArgv[2], 0, &rScenrio.u4Eci)) {
		DBGLOG(REQ, ERROR, "[TAS] u4Eci parse error\n");
		return i4BytesWritten;
	}

	tasarUpdateScenrio(prAdapter, rScenrio, FALSE);
	return i4BytesWritten;
}

int priv_driver_get_tasar(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4BytesWritten = 0, i4Argc = 0;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	char aucCountry[3];

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (prGlueInfo == NULL)
		return i4BytesWritten;

	prAdapter = prGlueInfo->prAdapter;
	if (prAdapter == NULL)
		return i4BytesWritten;

	DBGLOG(REQ, LOUD, "[TAS] command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "[TAS] argc is %i\n", i4Argc);

	aucCountry[0] = (char)((g_rTasarScenrio.u2CountryCode & 0xFF00) >> 8);
	aucCountry[1] = (char)(g_rTasarScenrio.u2CountryCode & 0x00FF);
	aucCountry[2] = '\0';

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"Get TASAR = Current Country Code :%s REG:%d ECI:%d\n",
			aucCountry,
			g_rTasarScenrio.u4RegTblIndex,
			g_rTasarScenrio.u4Eci);

	return i4BytesWritten;
}
#endif /* CFG_SUPPORT_TAS_HOST_CONTROL == 1 */

int priv_driver_show_tr_info(struct net_device *prNetDev,
			     char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	kalIoctl(prGlueInfo, wlanoidShowPdmaInfo, (void *) pcCommand,
		 i4TotalLen, &i4BytesWritten);

	return i4BytesWritten;
}

int priv_driver_show_ple_info(struct net_device *prNetDev,
			      char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	kalIoctl(prGlueInfo, wlanoidShowPleInfo, (void *) pcCommand,
		 i4TotalLen, &i4BytesWritten);

	return i4BytesWritten;
}

int priv_driver_show_pse_info(struct net_device *prNetDev,
			      char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	kalIoctl(prGlueInfo, wlanoidShowPseInfo, (void *) pcCommand,
		 i4TotalLen, &i4BytesWritten);

	return i4BytesWritten;
}

int priv_driver_show_csr_info(struct net_device *prNetDev,
			      char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	kalIoctl(prGlueInfo, wlanoidShowCsrInfo, (void *) pcCommand,
		 i4TotalLen, &i4BytesWritten);

	return i4BytesWritten;
}

int priv_driver_show_dmasch_info(struct net_device *prNetDev,
				 char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	kalIoctl(prGlueInfo, wlanoidShowDmaschInfo, (void *) pcCommand,
		 i4TotalLen, &i4BytesWritten);

	return i4BytesWritten;
}

#if CFG_SUPPORT_EASY_DEBUG
int priv_driver_fw_param(struct net_device *prNetDev,
			 char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	kalIoctl(prGlueInfo, wlanoidSetFwParam, (void *) (pcCommand + 13),
		 i4TotalLen - 13, &i4BytesWritten);

	return i4BytesWritten;
}
#endif /* CFG_SUPPORT_EASY_DEBUG */

#if (CFG_PCIE_GEN_SWITCH == 1)
int priv_driver_set_genswitch(struct net_device *prNetDev,
			 char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	if (!netif_carrier_ok(prNetDev))
		return -1;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	kalIoctl(prGlueInfo, wlanoidSetMddpGenSwitch, (void *) pcCommand,
		 i4TotalLen, &i4BytesWritten);

	return i4BytesWritten;
}
#endif /* CFG_PCIE_GEN_SWITCH */

int priv_driver_tspec_operation(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	kalIoctlByBssIdx(prGlueInfo, wlanoidTspecOperation, (void *) pcCommand,
		 i4TotalLen, &i4BytesWritten, ucBssIndex);

	return i4BytesWritten;
}

int priv_driver_it_operation(struct net_device *prNetDev,
			     char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	kalIoctlByBssIdx(prGlueInfo, wlanoidPktProcessIT, (void *) pcCommand,
		 i4TotalLen, &i4BytesWritten, ucBssIndex);

	return i4BytesWritten;
}

#if (CFG_SUPPORT_ROAMING == 1)
int priv_driver_roaming_policy(struct net_device *prNetDev,
			 char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	uint32_t u4RoamingMode = 0;
	int32_t i4BytesWritten = 0, u4Ret = 0;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	u4Ret = kalkStrtou32((pcCommand + 15), 0, &u4RoamingMode);
	if (u4Ret)
		DBGLOG(REQ, LOUD, "parse roaming policy error, u4Ret = %d\n",
					u4Ret);

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	kalIoctlByBssIdx(prGlueInfo, wlanoidSetDrvRoamingPolicy,
		&u4RoamingMode, sizeof(uint32_t),
		&i4BytesWritten, ucBssIndex);

	return i4BytesWritten;
}

int priv_driver_reassoc(struct net_device *prNetDev,
			 char *pcCommand, int i4TotalLen)
{
	uint32_t u4FreqInfo = 0;
	uint32_t u4SetInfoLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Ret = -1;
	uint32_t rStatus;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct PARAM_CONNECT rNewSsid;
	struct CONNECTION_SETTINGS *prConnSettings = NULL;
	uint8_t bssid[MAC_ADDR_LEN] = {0};
	uint8_t ucSSIDLen;
	uint8_t aucSSID[ELEM_MAX_LEN_SSID] = {0};
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);
	uint16_t u2LinkIdBitmap = 0xFFFF;
	struct ADAPTER *prAdapter;
	struct AIS_FSM_INFO *prAisFsmInfo;
	struct BSS_DESC *prBssDesc = NULL;

	DBGLOG(REQ, TRACE, "command is %s\n", pcCommand);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;
	if (!IS_BSS_INDEX_AIS(prAdapter, ucBssIndex))
		return -EINVAL;

	prConnSettings = aisGetConnSettings(prAdapter, ucBssIndex);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc >= 2) {
		DBGLOG(REQ, TRACE, "argc is %i, cmd is %s, %s\n", i4Argc,
		       apcArgv[1]);

		wlanHwAddrToBin(apcArgv[1], bssid);

		prBssDesc = scanSearchBssDescByBssid(prAdapter, bssid);
		prAisFsmInfo = aisGetAisFsmInfo(prAdapter, ucBssIndex);
		if (prAisFsmInfo && prBssDesc &&
		    IS_AIS_CONN_BSSDESC(prAisFsmInfo, prBssDesc)) {
			DBGLOG(REQ, ERROR, MACSTR
				" was already associated\n", MAC2STR(bssid));
			return WLAN_STATUS_FAILURE;
		}

		/* copy ssd to local instead of assigning
		 * prConnSettings->aucSSID to rNewSsid.pucSsid because
		 * wlanoidSetConnect will copy ssid from rNewSsid again
		 */
		COPY_SSID(aucSSID, ucSSIDLen,
			prConnSettings->aucSSID, prConnSettings->ucSSIDLen);

		if (i4Argc >= 3) {
			i4Ret = kalkStrtou32(apcArgv[2], 0, &u4FreqInfo);
			if (i4Ret) {
				DBGLOG(REQ, ERROR,
					"parse u4Param error %d\n",
					i4Ret);
				return WLAN_STATUS_INVALID_DATA;
			}
		}
		if (i4Argc >= 4) {
			i4Ret = kalkStrtou16(apcArgv[3], 0, &u2LinkIdBitmap);
			if (i4Ret) {
				DBGLOG(REQ, ERROR,
					"parse u2LinkIdBitmap error %d\n",
					i4Ret);
				return WLAN_STATUS_INVALID_DATA;
			}
		}

		kalMemZero(&rNewSsid, sizeof(rNewSsid));
		rNewSsid.u4CenterFreq = u4FreqInfo;
		rNewSsid.pucBssid = NULL;
		rNewSsid.pucBssidHint = bssid;
		rNewSsid.pucSsid = aucSSID;
		rNewSsid.u4SsidLen = ucSSIDLen;
		rNewSsid.ucBssIdx = ucBssIndex;
		rNewSsid.fgTestMode = TRUE;
		rNewSsid.u2LinkIdBitmap = u2LinkIdBitmap;

		DBGLOG(REQ, DEBUG,
		   "Reassoc ssid=%s(%d) bssid= " MACSTR
		   " freq=%d LinkIdBitmap=%d\n",
		   rNewSsid.pucSsid, rNewSsid.u4SsidLen,
		   MAC2STR(bssid), u4FreqInfo, u2LinkIdBitmap);

		rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSetConnect,
			   (void *)&rNewSsid, sizeof(struct PARAM_CONNECT),
			   &u4SetInfoLen, ucBssIndex);

		if (rStatus != WLAN_STATUS_SUCCESS)
			DBGLOG(REQ, ERROR,
			       "reassoc fail 0x%x\n", rStatus);
		else
			DBGLOG(INIT, TRACE,
			       "reassoc succeeded\n");
	} else {
		DBGLOG(REQ, ERROR, "reassoc failed\n");
		rStatus = WLAN_STATUS_INVALID_DATA;
	}

	return rStatus;
}


#endif

int priv_driver_fw_event(struct net_device *prNetDev,
			 char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	int32_t i4BytesWritten = 0;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	kalIoctlByBssIdx(prGlueInfo, wlanoidFwEventIT, (void *) (pcCommand + 9),
		i4TotalLen - 9, &i4BytesWritten, ucBssIndex);

	return i4BytesWritten;
}

#if (CFG_SUPPORT_MLC == 1)
int priv_driver_set_ml_link_state(struct net_device *prNetDev,
			 char *pcCommand, int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0;
	int32_t i4BytesWritten = -1;
	struct GLUE_INFO *prGlueInfo = NULL;
	union PARAM_MLC rMlcParam = {0};
	uint8_t ucBssIdx = wlanGetBssIdx(prNetDev);
	uint32_t u4BufLen, rStatus, u4Mode = 0, u4Param = 0;
	uint8_t i;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIdx))
		return -EINVAL;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	if (i4Argc < 2) {
		DBGLOG(REQ, ERROR, "wrong input parameter %d\n", i4Argc);
		return WLAN_STATUS_INVALID_DATA;
	}

	DBGLOG(REQ, TRACE, "argc is %i, %s\n", i4Argc, apcArgv[1]);
	i4BytesWritten = kalkStrtou32(apcArgv[1], 0, &u4Mode);
	if (i4BytesWritten) {
		DBGLOG(REQ, ERROR, "parse u4Param error %d\n",
		       i4BytesWritten);
		return WLAN_STATUS_INVALID_DATA;
	}

	if (u4Mode == MLC_MODE_DEFAULT) { /* default */
		rMlcParam.rReq.eMlcMode = MLC_MODE_DEFAULT;
	} else if (u4Mode == MLC_MODE_USER_CONFIG) { /* per-link contrl */
		rMlcParam.rReq.eMlcMode = MLC_MODE_USER_CONFIG;
		i = 2;
		while (i + 1 < i4Argc) {
			uint32_t u4LinkId, u4State;

			i4BytesWritten = kalkStrtou32(apcArgv[i],
				0, &u4LinkId);
			if (i4BytesWritten) {
				DBGLOG(REQ, ERROR,
				       "parse u4Param error %d\n",
				       i4BytesWritten);
				return WLAN_STATUS_INVALID_DATA;
			}

			i4BytesWritten = kalkStrtou32(apcArgv[i + 1],
				0, &u4State);
			if (i4BytesWritten) {
				DBGLOG(REQ, ERROR,
				       "parse u4Param error %d\n",
				       i4BytesWritten);
				return WLAN_STATUS_INVALID_DATA;
			}

			if (u4LinkId < MAX_NUM_MLO_LINKS) {
				rMlcParam.rReq.u4Data1 |= BIT(u4LinkId);

				if (u4State)
					rMlcParam.rReq.u4Data2 |=
						BIT(u4LinkId);
			}

			i += 2;
		}
	} else if (u4Mode == MLC_MODE_ACTIVE_NUM) {
		if (i4Argc < 3)
			return WLAN_STATUS_INVALID_DATA;

		i4BytesWritten = kalkStrtou32(apcArgv[2], 0, &u4Param);
		if (i4BytesWritten) {
			DBGLOG(REQ, ERROR, "parse u4Param error %d\n",
			       i4BytesWritten);
			return WLAN_STATUS_INVALID_DATA;
		}

		rMlcParam.rReq.eMlcMode = MLC_MODE_ACTIVE_NUM;
		rMlcParam.rReq.u4Data1 = u4Param;
	} else if (u4Mode == MLC_MODE_LOW_POWER) {
		rMlcParam.rReq.eMlcMode = MLC_MODE_LOW_POWER;
	} else if (u4Mode == MLC_MODE_LOW_LATENCY) {
		rMlcParam.rReq.eMlcMode = MLC_MODE_LOW_LATENCY;
	} else if (u4Mode == MLC_MODE_HIGH_TPUT) {
		rMlcParam.rReq.eMlcMode = MLC_MODE_HIGH_TPUT;
	} else {
		DBGLOG(REQ, ERROR, "mlc wrong mode=%d\n", u4Mode);
		return WLAN_STATUS_INVALID_DATA;
	}

	DBGLOG(REQ, DEBUG, "mlcReq=%d, data1=0x%x data2=0x%x\n",
		rMlcParam.rReq.eMlcMode, rMlcParam.rReq.u4Data1,
		rMlcParam.rReq.u4Data2);

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSetMlcMode,
		(void *)&rMlcParam, sizeof(struct PARAM_MLC_REQ),
		&u4BufLen, ucBssIdx);

	if (rStatus != WLAN_STATUS_SUCCESS)
		DBGLOG(INIT, ERROR, "fail 0x%x\n", rStatus);

	return rStatus;
}

int priv_driver_get_ml_link_state(struct net_device *prNetDev,
			 char *pcCommand, int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0;
	int32_t i4BytesWritten = 0;
	struct GLUE_INFO *prGlueInfo = NULL;
	union PARAM_MLC rMlcParam = {0};
	uint8_t ucBssIdx = wlanGetBssIdx(prNetDev);
	uint32_t u4BufLen, rStatus;
	uint8_t i;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIdx))
		return -EINVAL;

	if (!IS_BSS_INDEX_VALID(ucBssIdx))
		return -EINVAL;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	if (i4Argc >= 2) {
		DBGLOG(REQ, ERROR, "wrong input parameter %d\n", i4Argc);
		return -EINVAL;
	}

	rStatus = kalIoctlByBssIdx(prGlueInfo,
		wlanoidQueryMlcLinkState,
		&rMlcParam,
		sizeof(union PARAM_MLC),
		&u4BufLen,
		ucBssIdx);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "Get Mlc mode fail 0x%x\n", rStatus);
		return rStatus;
	}

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten, "%d\n%d\n",
		rMlcParam.rQueryLinkState.ucLinkNum,
		rMlcParam.rQueryLinkState.eMlcMode);
	for (i = 0; i < rMlcParam.rQueryLinkState.ucLinkNum; i++) {
		struct PARAM_MLC_LINK_INFO *prLinkInfo =
			 &rMlcParam.rQueryLinkState.arLinkInfo[i];

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten, "%d %d %d\n",
			prLinkInfo->ucLinkId,
			prLinkInfo->ucLinkState == MLO_LINK_STATE_ACTIVE,
			prLinkInfo->u4FreqInMHz);
	}

	DBGLOG(REQ, DEBUG, "Get Mlc mode [Num=%d][Mode=%d]\n",
	       rMlcParam.rQueryLinkState.ucLinkNum,
	       rMlcParam.rQueryLinkState.eMlcMode);

	return i4BytesWritten;
}
#endif /* CFG_SUPPORT_MLC */

int priv_driver_uapsd(struct net_device *prNetDev,
		      char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	int32_t i4BytesWritten = 0;
	uint8_t ucBssIndex = wlanGetBssIdx(prNetDev);

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	kalIoctlByBssIdx(prGlueInfo, wlanoidDumpUapsdSetting,
		(void *) pcCommand, i4TotalLen, &i4BytesWritten, ucBssIndex);

	return i4BytesWritten;
}

int priv_driver_show_ahdbg(struct net_device *prNetDev,
			   char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	int32_t i4BytesWritten = 0;

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	kalIoctl(prGlueInfo, wlanoidShowAhdbgInfo, (void *) pcCommand,
		 i4TotalLen, &i4BytesWritten);

	return i4BytesWritten;
}

#if (CFG_MTK_SUPPORT_LIGHT_MDDP == 1)
void mddp_test_ch_switch_event(struct ADAPTER *prAd, char *pcCmd, int tLen,
						  int32_t argc, int8_t *argv[])
{
	uint8_t ucIdx = 0;
	struct WIFI_EVENT *prWifiEvt = NULL;
	struct EVENT_LTE_SAFE_CHN *prLteSafeChnEvt = NULL;

	uint8_t ucVersion = 2;
	uint32_t u4Flags = 0x1;
	uint32_t aucSafeChnl[4] = {0x2, 0xfffffff, 0x1ff, 0x3fff};

	if (argc >= 8) {
		if (kalkStrtou8(argv[2], 0, &ucVersion))
			return;

		if (kalkStrtou32(argv[3], 0, &u4Flags))
			return;

		for (ucIdx = 0; ucIdx < ENUM_SAFE_CH_MASK_MAX_NUM; ucIdx++) {
			if (kalkStrtou32(argv[ucIdx + 4], 0,
					&aucSafeChnl[ucIdx]))
				return;
		}

		DBGLOG(INIT, DEBUG,
			"Ver:%u Flag:%u SafeCh:[0x%x, 0x%x, 0x%x, 0x%x]\n",
			ucVersion, u4Flags, aucSafeChnl[0],
			aucSafeChnl[1], aucSafeChnl[2], aucSafeChnl[3]);
	}

	prWifiEvt = kalMemAlloc(sizeof(struct WIFI_EVENT) +
		sizeof(struct EVENT_LTE_SAFE_CHN), VIR_MEM_TYPE);
	if (!prWifiEvt) {
		DBGLOG(INIT, ERROR, "Alloc prWifiEvt fail\n");
		return;
	}

	kalMemZero(prWifiEvt, sizeof(struct WIFI_EVENT) +
		sizeof(struct EVENT_LTE_SAFE_CHN));

	prLteSafeChnEvt = (struct EVENT_LTE_SAFE_CHN *)
		&prWifiEvt->aucBuffer[0];

	if (!prLteSafeChnEvt) {
		kalMemFree(prWifiEvt, VIR_MEM_TYPE, sizeof(struct WIFI_EVENT) +
			sizeof(struct EVENT_LTE_SAFE_CHN));
		DBGLOG(INIT, ERROR, "Alloc prLteSafeChnEvt fail\n");
		return;
	}

	prLteSafeChnEvt->ucVersion = ucVersion;
	prLteSafeChnEvt->u4Flags = u4Flags;
	for (ucIdx = 0; ucIdx < ENUM_SAFE_CH_MASK_MAX_NUM; ucIdx++) {
		prLteSafeChnEvt->rLteSafeChn.au4SafeChannelBitmask[ucIdx]
			= aucSafeChnl[ucIdx];
	}

	cnmIdcDetectHandler(prAd, prWifiEvt);

	kalMemFree(prWifiEvt, VIR_MEM_TYPE, sizeof(struct WIFI_EVENT) +
		sizeof(struct EVENT_LTE_SAFE_CHN));
}

void mddp_test_get_acs_best_ch(struct ADAPTER *prAd, char *pcCmd, int tLen)
{
	uint8_t ucRet = 0;
	int32_t i4BytesWritten = 0;

	ucRet = p2pFunGetAcsBestCh(prAd, BAND_2G4, MAX_BW_80MHZ,
		0x2, 0xfffffff, 0x1ff, 0x3fff);

	i4BytesWritten += kalScnprintf(pcCmd + i4BytesWritten,
		tLen - i4BytesWritten,
		"[TestCase 8: %s] Assert Channel (%u == 1)\n",
		ucRet == 1 ? "PASS" : "FAILED", ucRet);
}

int priv_driver_set_mddp_test(struct net_device *prNetDev,
			char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAd = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t u4Ret = 0;
	uint32_t u4TestCase = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE) {
		DBGLOG(INIT, ERROR, "input arg is null.\n");
		return -1;
	}

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAd = prGlueInfo->prAdapter;

	DBGLOG(INIT, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(INIT, LOUD, "argc is %i\n", i4Argc);

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4TestCase);

	switch (u4TestCase) {
	case 0: /* mddpInit */
		mddpInit(NORMAL_BOOT);
		break;
	case 1: /* mddpUninit */
		mddpUninit();
		break;
	case 2: /* pccciOn */
		if (prAd->chip_info->coexpccifon)
			prAd->chip_info->coexpccifon(prAd);
		break;
	case 3: /* pccciOff */
		if (prAd->chip_info->coexpccifoff)
			prAd->chip_info->coexpccifoff(prAd);
		break;
	case 4:
		mddpNotifyWifiOnStart(FALSE);
		break;
	case 5:
		mddpNotifyWifiOnEnd(FALSE);
		break;
	case 6:
		mddpNotifyWifiOffStart();
		break;
	case 7:
		mddpNotifyWifiOffEnd();
		break;
	case 8:
		mddp_test_get_acs_best_ch(prAd, pcCommand,
			i4TotalLen);
		break;
	case 9:
		mddp_test_ch_switch_event(prAd, pcCommand,
			i4TotalLen, i4Argc, apcArgv);
		break;
	default:
		DBGLOG(INIT, ERROR, "unplement testcase(%u)!\n",
			u4TestCase);
		break;
	}
	return 0;
}
#endif /* CFG_MTK_SUPPORT_LIGHT_MDDP */

int priv_driver_dump_wfsys_cpupcr(struct net_device *prNetDev,
				  char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	struct ADAPTER *prAdapter;
	struct mt66xx_chip_info *chip_info;
	struct CHIP_DBG_OPS *debug_ops;
	int32_t i4BytesWritten = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (prGlueInfo->u4ReadyFlag == 0 || kalIsResetting(prGlueInfo)) {
		DBGLOG(REQ, WARN, "driver is not ready\n");
		return -1;
	}

	prAdapter = prGlueInfo->prAdapter;
	chip_info = prAdapter->chip_info;
	debug_ops = chip_info->prDebugOps;

	ACQUIRE_POWER_CONTROL_FROM_PM(prAdapter,
		DRV_OWN_SRC_DUMP_WFSYS_CPUPCR);

	if (!prAdapter->fgIsFwOwn) {
		if (debug_ops && debug_ops->dumpwfsyscpupcr)
			debug_ops->dumpwfsyscpupcr(prAdapter);
		else
			DBGLOG(REQ, WARN,
				"dumpwfsyscpupcr cb is NOT supported.\n");
	} else {
		DBGLOG(REQ, WARN, "driver own failed.\n");
	}
	RECLAIM_POWER_CONTROL_TO_PM(prAdapter, FALSE,
		DRV_OWN_SRC_DUMP_WFSYS_CPUPCR);
	return i4BytesWritten;
}

#if CFG_ENABLE_WIFI_DIRECT
int priv_driver_update_wmm_params(struct net_device *prNetDev,
				  char *pcCommand, int i4TotalLen)
{
	struct NETDEV_PRIVATE_GLUE_INFO *prNetDevPriv;
	struct GLUE_INFO *prGlueInfo;
	struct ADAPTER *prAdapter;
	struct MSG_P2P_UPDATE_WMM_PARAMS *prWmmParam = NULL;
	int32_t i4Argc = 0;
	uint32_t u4Idx, u4Value;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};

	prNetDevPriv = (struct NETDEV_PRIVATE_GLUE_INFO *)
		netdev_priv(prNetDev);
	prGlueInfo = prNetDevPriv->prGlueInfo;
	if (prGlueInfo->u4ReadyFlag == 0 || kalIsResetting(prGlueInfo)) {
		DBGLOG(REQ, ERROR, "driver is not ready\n");
		goto error;
	} else if (prNetDev->ieee80211_ptr->iftype != NL80211_IFTYPE_AP &&
		   prNetDev->ieee80211_ptr->iftype != NL80211_IFTYPE_P2P_GO) {
		DBGLOG(REQ, WARN, "Not support for iftype(%d)\n",
			prNetDev->ieee80211_ptr->iftype);
		goto error;
	}

	prAdapter = prGlueInfo->prAdapter;
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc < 2) {
		DBGLOG(REQ, ERROR, "min argc is 2\n");
		goto error;
	}

	prWmmParam = (struct MSG_P2P_UPDATE_WMM_PARAMS *)
		cnmMemAlloc(prAdapter, RAM_TYPE_MSG, sizeof(*prWmmParam));
	if (!prWmmParam) {
		DBGLOG(REQ, ERROR, "Alloc mem(%zu) failed\n",
			sizeof(*prWmmParam));
		goto error;
	}

	kalMemZero(prWmmParam, sizeof(*prWmmParam));
	prWmmParam->rMsgHdr.eMsgId =
		MID_MNY_P2P_UPDATE_WMM_PARAMS;
	prWmmParam->ucBssIdx = prNetDevPriv->ucBssIdx;

	prWmmParam->ucAc = WMM_AC_INDEX_NUM;
	for (u4Idx = 1; u4Idx < i4Argc; u4Idx++) {
		if (kalStrStr(apcArgv[u4Idx], "ac=")) {
			if (kalkStrtou32(apcArgv[u4Idx] + 3, 0,
					 &u4Value) == 0 &&
			    u4Value < WMM_AC_INDEX_NUM) {
				prWmmParam->ucAc = (uint8_t)u4Value;
			}
		} else if (kalStrStr(apcArgv[u4Idx], "aifs=")) {
			if (kalkStrtou32(apcArgv[u4Idx] + 5, 0,
					 &u4Value) == 0 &&
			    u4Value >= 1 && u4Value <= 255) {
				prWmmParam->ucUpdateBitmap |=
					BIT(ENUM_WMM_UPDATE_AIFS);
				prWmmParam->u2Aifsn = (uint16_t)u4Value;
			}
		} else if (kalStrStr(apcArgv[u4Idx], "cwmin=")) {
			if (kalkStrtou32(apcArgv[u4Idx] + 6, 0,
					 &u4Value) == 0 &&
			    u4Value <= 15) {
				prWmmParam->ucUpdateBitmap |=
					BIT(ENUM_WMM_UPDATE_CWMIN);
				prWmmParam->u2CWmin = (uint16_t)u4Value;
			}
		} else if (kalStrStr(apcArgv[u4Idx], "cwmax=")) {
			if (kalkStrtou32(apcArgv[u4Idx] + 6, 0,
					 &u4Value) == 0 &&
			    u4Value <= 15) {
				prWmmParam->ucUpdateBitmap |=
					BIT(ENUM_WMM_UPDATE_CWMAX);
				prWmmParam->u2CWmax = (uint16_t)u4Value;
			}
		} else if (kalStrStr(apcArgv[u4Idx], "txop=")) {
			if (kalkStrtou32(apcArgv[u4Idx] + 5, 0,
					 &u4Value) == 0 &&
			    u4Value <= 0xffff) {
				prWmmParam->ucUpdateBitmap |=
					BIT(ENUM_WMM_UPDATE_TXOP_LIMIT);
				prWmmParam->u2TxopLimit = (uint16_t)u4Value;
			}
		} else if (kalStrStr(apcArgv[u4Idx], "acm=")) {
			if (kalkStrtou32(apcArgv[u4Idx] + 4, 0,
					 &u4Value) == 0 &&
			    u4Value <= 1) {
				prWmmParam->ucUpdateBitmap |=
					BIT(ENUM_WMM_UPDATE_ACM);
				prWmmParam->fgIsACMSet = (uint8_t)u4Value;
			}
		}
#if (CFG_SUPPORT_802_11BE_MLO == 1)
		else if (kalStrStr(apcArgv[u4Idx], "link=")) {
			if (kalkStrtou32(apcArgv[u4Idx] + 4, 0,
					 &u4Value) == 0 &&
			    u4Value <= MLD_LINK_MAX) {
				struct MLD_BSS_INFO *prMldBss;
				struct BSS_INFO *prBss;

				prMldBss = mldBssGetByIdx(prAdapter,
					prNetDevPriv->ucMldBssIdx);
				prBss = mldGetBssInfoByLinkID(prAdapter,
							      prMldBss,
							      u4Value,
							      FALSE);
				if (prBss) {
					prWmmParam->ucBssIdx =
						prBss->ucBssIndex;
				} else {
					DBGLOG(REQ, ERROR,
						"search bss failed.\n");
					goto error;
				}
			}
		}
#endif /* CFG_SUPPORT_802_11BE_MLO */
	}

	if (prWmmParam->ucAc >= WMM_AC_INDEX_NUM) {
		DBGLOG(REQ, ERROR, "ac is a valid value\n");
		goto error;
	} else if (prWmmParam->ucUpdateBitmap == 0) {
		DBGLOG(REQ, ERROR, "no update attribute\n");
		goto error;
	}

	mboxSendMsg(prAdapter, MBOX_ID_0, (struct MSG_HDR *)prWmmParam,
		    MSG_SEND_METHOD_BUF);

	return kalSnprintf(pcCommand, i4TotalLen, "OK");

error:
	if (prWmmParam)
		cnmMemFree(prAdapter, prWmmParam);

	return kalSnprintf(pcCommand, i4TotalLen, "FAILED");
}

#if (CFG_SUPPORT_SAP_BCN_CRI_UPD == 1)
int priv_driver_trigger_critical_update(struct net_device *prNetDev,
					char *pcCommand, int i4TotalLen)
{
	struct NETDEV_PRIVATE_GLUE_INFO *prNetDevPriv;
	struct GLUE_INFO *prGlueInfo;
	struct ADAPTER *prAdapter;
	struct MSG_P2P_BCN_CRI_UPD *prMsgBcnCriUpd;

	prNetDevPriv = (struct NETDEV_PRIVATE_GLUE_INFO *)
		netdev_priv(prNetDev);
	prGlueInfo = prNetDevPriv->prGlueInfo;
	if (prGlueInfo->u4ReadyFlag == 0 || kalIsResetting(prGlueInfo)) {
		DBGLOG(REQ, ERROR, "driver is not ready\n");
		goto error;
	} else if (prNetDev->ieee80211_ptr->iftype != NL80211_IFTYPE_AP &&
		   prNetDev->ieee80211_ptr->iftype != NL80211_IFTYPE_P2P_GO) {
		DBGLOG(REQ, WARN, "Not support for iftype(%d)\n",
			prNetDev->ieee80211_ptr->iftype);
		goto error;
	}

	prAdapter = prGlueInfo->prAdapter;

	prMsgBcnCriUpd = (struct MSG_P2P_BCN_CRI_UPD *)
		cnmMemAlloc(prAdapter, RAM_TYPE_MSG,
			    sizeof(*prMsgBcnCriUpd));
	if (!prMsgBcnCriUpd) {
		DBGLOG(REQ, ERROR, "Alloc mem(%zu) failed\n",
			sizeof(*prMsgBcnCriUpd));
		goto error;
	}

	kalMemZero(prMsgBcnCriUpd, sizeof(*prMsgBcnCriUpd));
	prMsgBcnCriUpd->rMsgHdr.eMsgId = MID_MNY_P2P_BCN_CRI_UPD;
	prMsgBcnCriUpd->ucBssIdx = prNetDevPriv->ucBssIdx;

	mboxSendMsg(prAdapter, MBOX_ID_0, (struct MSG_HDR *)prMsgBcnCriUpd,
		    MSG_SEND_METHOD_BUF);

	return kalSnprintf(pcCommand, i4TotalLen, "OK");

error:
	return kalSnprintf(pcCommand, i4TotalLen, "FAILED");
}
#endif /* CFG_SUPPORT_SAP_BCN_CRI_UPD */


int32_t priv_driver_get_bw160_capa(struct net_device *prNetDev, char *pcCommand,
				  int32_t i4TotalLen)
{
	int32_t i4BytesWritten = 0, i4Argc = 0, status;
	uint8_t ucRole;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int8_t icRet = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	DBGLOG(REQ, INFO, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, INFO, "argc is %i\n", i4Argc);

	status = kalkStrtou8(apcArgv[1], 0, &ucRole);
	if (status) {
		DBGLOG(REQ, ERROR, "paese role failed, status=%d\n", status);
		return WLAN_STATUS_INVALID_DATA;
	}

	/* [ucRole] 0: P2P, 1: SAP
	 * [icRet]
	 * 0 for not chip not support bw160,
	 * 1 for chip supported bw160,
	 * -1 for cmd error.
	 */
	if (ucRole == 0 || ucRole == 1) {
#if (CFG_SUPPORT_BW320 == 1) || (CFG_SUPPORT_BW160 == 1)
		icRet = 1;
#endif
	} else
		icRet = -1;

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten, "%d\n", icRet);

	return i4BytesWritten;
}

#if (CFG_P2P2_SUPPORT_GC_REQ_CSA == 1)
int priv_driver_set_p2p2_gc_csa(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct NETDEV_PRIVATE_GLUE_INFO *prNetDevPriv;
	struct GLUE_INFO *prGlueInfo;
	struct ADAPTER *prAdapter;
	struct WIFI_VAR *prWifiVar;
	struct MSG_P2P_GC_CSA_REQUEST *prGcCsaParam = NULL;
	struct RF_CHANNEL_INFO *prRfChnlInfo;
	int32_t i4Argc = 0, i4BytesWritten = 0;
	uint32_t u4Idx, u4Value;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t ucMaxBw, ucBw = MAX_BW_UNKNOWN;
#if (CFG_SUPPORT_WFD == 1 && CFG_SUPPORT_WFD_1NSS_BW40_CONFIG == 1)
	struct BSS_INFO *bss;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;
#endif

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prNetDevPriv = (struct NETDEV_PRIVATE_GLUE_INFO *)
		netdev_priv(prNetDev);
	prGlueInfo = prNetDevPriv->prGlueInfo;
	if (prGlueInfo->u4ReadyFlag == 0 || kalIsResetting(prGlueInfo)) {
		DBGLOG(REQ, ERROR, "driver is not ready\n");
		goto error;
	} else if (prNetDev->ieee80211_ptr->iftype !=
		   NL80211_IFTYPE_P2P_CLIENT) {
		DBGLOG(REQ, WARN, "Not support for iftype(%d)\n",
			prNetDev->ieee80211_ptr->iftype);
		goto error;
	}
#if KERNEL_VERSION(5, 19, 2) <= CFG80211_VERSION_CODE
	else if (!prNetDev->ieee80211_ptr->connected) {
		DBGLOG(REQ, WARN, "Not connected\n");
		goto error;
	}
#endif

#if (CFG_SUPPORT_WFD == 1 && CFG_SUPPORT_WFD_1NSS_BW40_CONFIG == 1)
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0 ||
	    p2pFuncRoleToBssIdx(prGlueInfo->prAdapter, ucRoleIdx,
				&ucBssIdx) != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, WARN, "Invalid interface\n");
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "Invalid interface\n");
		goto error;
	}
#endif

	prAdapter = prGlueInfo->prAdapter;
	prWifiVar = &prAdapter->rWifiVar;
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	prGcCsaParam = (struct MSG_P2P_GC_CSA_REQUEST *)
		cnmMemAlloc(prAdapter, RAM_TYPE_MSG, sizeof(*prGcCsaParam));
	if (!prGcCsaParam) {
		DBGLOG(REQ, ERROR, "Alloc mem(%zu) failed\n",
			sizeof(*prGcCsaParam));
		goto error;
	}

#if (CFG_SUPPORT_WFD == 1 && CFG_SUPPORT_WFD_1NSS_BW40_CONFIG == 1)
	bss = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIdx);
#endif

	kalMemZero(prGcCsaParam, sizeof(*prGcCsaParam));
	prGcCsaParam->rMsgHdr.eMsgId =
		MID_MNY_P2P_GC_CSA_REQ;
	prGcCsaParam->ucBssIndex = prNetDevPriv->ucBssIdx;
	prGcCsaParam->fgBypassGcCsaCheck = TRUE;
	prRfChnlInfo = &prGcCsaParam->rRfChnlInfo;

	for (u4Idx = 1; u4Idx < i4Argc; u4Idx++) {
		if (kalStrStr(apcArgv[u4Idx], "band=")) {
			if (kalkStrtou32(apcArgv[u4Idx] + 5, 0,
					 &u4Value) != 0)
				goto error;
			else if (u4Value <= BAND_NULL ||
				 u4Value >= BAND_NUM)
				goto error;

			prRfChnlInfo->eBand = (enum ENUM_BAND)u4Value;
		} else if (kalStrStr(apcArgv[u4Idx], "channel=")) {
			if (kalkStrtou32(apcArgv[u4Idx] + 8, 0,
					 &u4Value) != 0)
				goto error;

			prRfChnlInfo->ucChannelNum = (uint8_t)u4Value;
		} else if (kalStrStr(apcArgv[u4Idx], "bw=")) {
			if (kalkStrtou32(apcArgv[u4Idx] + 3, 0,
					 &u4Value) != 0)
				goto error;

			ucBw = (uint8_t)u4Value;
		}
#if (CFG_SUPPORT_802_11BE_MLO == 1)
		else if (kalStrStr(apcArgv[u4Idx], "link=")) {
			struct MLD_BSS_INFO *prMldBss;
			struct BSS_INFO *prBss;

			if (kalkStrtou32(apcArgv[u4Idx] + 5, 0,
					 &u4Value) != 0)
				goto error;
			else if (u4Value >= prWifiVar->ucP2pMldLinkMax)
				goto error;

			prMldBss = mldBssGetByIdx(prAdapter,
				prNetDevPriv->ucMldBssIdx);
			prBss = mldGetBssInfoByLinkID(prAdapter,
						      prMldBss,
						      u4Value,
						      FALSE);
			if (!prBss) {
				DBGLOG(REQ, ERROR,
					"search bss failed.\n");
				goto error;
			}

			prGcCsaParam->ucBssIndex = prBss->ucBssIndex;
		}
#endif /* CFG_SUPPORT_802_11BE_MLO */
	}

	if (!rlmDomainIsLegalChannel(prAdapter,
				     prRfChnlInfo->eBand,
				     prRfChnlInfo->ucChannelNum)) {
		DBGLOG(REQ, ERROR,
			"Illegal channel, band=%d channel=%u\n",
			prRfChnlInfo->eBand,
			prRfChnlInfo->ucChannelNum);
		goto error;
	}

	ucMaxBw = p2pFuncGetMaxBw(prAdapter,
				  prRfChnlInfo->eBand,
				  FALSE);

#if (CFG_SUPPORT_WFD == 1 && CFG_SUPPORT_WFD_1NSS_BW40_CONFIG == 1)
	if (((prRfChnlInfo->eBand == BAND_5G)
#if (CFG_SUPPORT_WIFI_6G == 1)
	|| (prRfChnlInfo->eBand == BAND_6G)
#endif
	) && (p2pFuncIsFixWfd1NssBw40(prAdapter, bss))) {
		ucMaxBw =
		((ucMaxBw > MAX_BW_40MHZ) ?
		MAX_BW_40MHZ : ucMaxBw);
	}
#endif

	prRfChnlInfo->u2PriChnlFreq =
		nicChannelNum2Freq(prRfChnlInfo->ucChannelNum,
				   prRfChnlInfo->eBand) / 1000;
	if (ucBw != MAX_BW_UNKNOWN && ucBw < ucMaxBw)
		prRfChnlInfo->ucChnlBw = ucBw;
	else
		prRfChnlInfo->ucChnlBw = ucMaxBw;
	if (prRfChnlInfo->ucChnlBw > MAX_BW_20MHZ)
		prRfChnlInfo->eSco =
			nicGetSco(prAdapter,
				  prRfChnlInfo->eBand,
				  prRfChnlInfo->ucChannelNum);
	prRfChnlInfo->u4CenterFreq1 =
		nicGetS1Freq(prRfChnlInfo->eBand,
			     prRfChnlInfo->ucChannelNum,
			     prRfChnlInfo->eSco,
			     prRfChnlInfo->ucChnlBw);
	prRfChnlInfo->u4CenterFreq2 = 0;
	prRfChnlInfo->fgDFS =
		(prRfChnlInfo->eBand == BAND_5G) ?
		rlmDomainIsDfsChnls(prAdapter,
			prRfChnlInfo->ucChannelNum) : FALSE;
#if (CFG_SUPPORT_SAP_PUNCTURE == 1)
	prRfChnlInfo->u2PunctBitmap = 0,
#endif

	nicReviseBwByCh(prAdapter, prRfChnlInfo->eBand,
			prRfChnlInfo->ucChannelNum,
			prRfChnlInfo->eSco,
			&prRfChnlInfo->ucChnlBw);

	mboxSendMsg(prAdapter, MBOX_ID_0, (struct MSG_HDR *)prGcCsaParam,
		    MSG_SEND_METHOD_BUF);

	return kalSnprintf(pcCommand, i4TotalLen, "OK");

error:
	if (prGcCsaParam)
		cnmMemFree(prAdapter, prGcCsaParam);

	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "FAILED\n");
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "Command template\n");
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "iwpriv <interface> driver 'p2p2_gc_csa band=<band> channel=<channel> [bw=<bandwidth>] [link=<link>]'\n");
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "    <band> - 1: 2.4G, 2: 5G, 3: 6G\n");
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
				      i4TotalLen - i4BytesWritten,
				      "    <bandwidth> - 0: BW20, 1: BW40, 2: BW80, 3: BW160, 4: BW80+80, 5: BW320-1, 6: BW320-2\n");

	return i4BytesWritten;
}
#endif /* CFG_P2P2_SUPPORT_GC_REQ_CSA */

int priv_driver_get_rdd_status(struct net_device *prNetDev,
			  char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	struct ADAPTER *prAdapter;
	struct BSS_INFO *prBssInfo;
	struct GL_P2P_INFO *prP2pInfo;
	struct net_device *prP2pNetDev;
	struct RDD_INFO *prRddInfo;
	int32_t i4BytesWritten = 0;
	uint8_t i;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (prGlueInfo->u4ReadyFlag == 0 || kalIsResetting(prGlueInfo)) {
		DBGLOG(REQ, WARN, "driver is not ready\n");
		return -1;
	}
	prAdapter = prGlueInfo->prAdapter;
	prRddInfo = &prAdapter->rRddInfo;

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten, "\n[Rdd Info]\n");
	if (prRddInfo->u2RddBssBitMap) {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "Dfs State=%s\n",
		       p2pFuncShowDfsState(prAdapter));
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "Rdd Bss BitMap=0x%x\n", prRddInfo->u2RddBssBitMap);
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "Rdd Channel=%u\n", prRddInfo->ucRddCh);
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "Rdd Bw=%u\n", prRddInfo->ucRddMaxBw);
	} else {
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "No active DFS owner\n");
	}

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\nActive SAP/GO dump:\n");

	BSS_FOR_EACH_ALIVE_APGO(prAdapter, prBssInfo, i) {
		char *aucBand = "Unknown";

		prP2pInfo = prGlueInfo->prP2PInfo[prBssInfo->u4PrivateData];
		if (!prP2pInfo)
			continue;
		prP2pNetDev = prP2pInfo->aprRoleHandler;
		if (!prP2pNetDev)
			continue;

		if (prBssInfo->eBand == BAND_2G4)
			aucBand = "2G";
		else if (prBssInfo->eBand == BAND_5G)
			aucBand = "5G";
#if (CFG_SUPPORT_WIFI_6G == 1)
		else if (prBssInfo->eBand == BAND_6G)
			aucBand = "6G";
#endif
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
		       "%s: Bss=%u, type=%s, rdd=%u, band=%s, ch=%u, bw=%sMHz\n",
		       prP2pNetDev->name,
		       prBssInfo->ucBssIndex,
		       bssGetRoleTypeString(prAdapter, prBssInfo),
		       !!(prAdapter->rRddInfo.u2RddBssBitMap & BIT(i)),
		       aucBand,
		       prBssInfo->ucPrimaryChannel,
		       bssOpBw2Str(prBssInfo));
	}

	return i4BytesWritten;
}
#endif /* CFG_ENABLE_WIFI_DIRECT */

#if (CFG_SUPPORT_FACT_CAL == 1)
int priv_driver_fact_cal(struct net_device *prNetDev,
		char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t u4Offset = 0, u4Ret = 0;
	uint8_t fgStart = TRUE;
	uint32_t u4Action = 0, u4CalType = 0;
	uint32_t u4CalParam = 0;
	uint32_t u4Band = 0, u4Channel = 0;
	uint8_t u1Band = 0, u1Channel = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;
	DBGLOG(INIT, INFO, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	/*
	 * argv[0] = "fact_cal"
	 * argv[1] = "get/set/dump/load/save"
	 *
	 * get/set:
	 * argv[2] = "POWERON/SETCHANNEL/SETMAPPINGTBL"
	 *
	 * SETCHANNEL:
	 *     argv[3] = "ALL/BAND/CHANNEL"
	 *     argv[4] = "band(0, 1, 2)"
	 *     argv[5] = "channel"
	 */

	/* Parse the parameters */
	if (i4Argc >= 2) {
		if (!strnicmp(apcArgv[1], "set", strlen("set")))
			u4Action = FACT_CAL_ACTION_SET;
		else if (!strnicmp(apcArgv[1], "get", strlen("get")))
			u4Action = FACT_CAL_ACTION_GET;
		else if (!strnicmp(apcArgv[1], "dump", strlen("dump")))
			u4Action = FACT_CAL_ACTION_DUMP;
		else if (!strnicmp(apcArgv[1], "load", strlen("load")))
			u4Action = FACT_CAL_ACTION_LOAD_FILE;
		else if (!strnicmp(apcArgv[1], "save", strlen("save")))
			u4Action = FACT_CAL_ACTION_SAVE_FILE;
		else
			fgStart = FALSE;

		switch (u4Action) {
		case FACT_CAL_ACTION_GET:
		case FACT_CAL_ACTION_SET:
			if (!strnicmp(apcArgv[2],
				"SETCHANNEL", strlen("SETCHANNEL"))) {
				if (i4Argc >= 4) {
					if (!strnicmp(apcArgv[3],
						"ALL", strlen("ALL")))
						u4CalType =
							FACT_CAL_TYPE_GET_ALL;

					if ((i4Argc >= 5)
						&& (!strnicmp(apcArgv[3],
						"BAND", strlen("BAND")))) {
						u4CalType = FACT_CAL_TYPE_BAND;
						kalkStrtou32(
							apcArgv[4],
							0, &u4Band);
						u1Band = u4Band;
					}
					if ((i4Argc >= 6)
						&& (!strnicmp(apcArgv[3],
						"CHANNEL",
						strlen("CHANNEL")))) {
						u4CalType =
						FACT_CAL_TYPE_SETCHANNEL;
						kalkStrtou32(apcArgv[4],
							0, &u4Band);
						kalkStrtou32(apcArgv[5],
							0, &u4Channel);
						u1Band = u4Band;
						u1Channel = u4Channel;
					}
					u4CalParam =
					(u4Band & FACT_CAL_PARAM_COMMON_MASK);
				} else {
					DBGLOG(REQ, ERROR,
						"Too less argument\n");
					LOGBUF(
						pcCommand,
						i4TotalLen,
						u4Offset,
						"Too less argument\n");
					fgStart = FALSE;
				}
				break;
			} else if (!strnicmp(apcArgv[2],
				"POWERON", strlen("POWERON"))) {
				u4CalType = FACT_CAL_TYPE_POWERON;
			} else if (!strnicmp(apcArgv[2],
				"SETMAPPINGTBL", strlen("SETMAPPINGTBL"))) {
#if (CFG_SUPPORT_FACT_CAL_AXIDMA_MAPPING_TBL == 1)
				rlmFactCalSetMappingTable(prAdapter);
				LOGBUF(
					pcCommand,
					i4TotalLen,
					u4Offset,
					"Set Mapping Tbl Done\n");
#else
				LOGBUF(
					pcCommand,
					i4TotalLen,
					u4Offset,
					"Set Mapping Tbl Not Support!\n");
#endif
				return u4Offset;
			}
			break;
		case FACT_CAL_ACTION_DUMP:
			if (!strnicmp(apcArgv[2], "common", strlen("common")))
				u4CalType = FACT_CAL_TYPE_COMMON;
			else if (!strnicmp(apcArgv[2],
				"group", strlen("group")))
				u4CalType = FACT_CAL_TYPE_GROUP;
			else if (!strnicmp(apcArgv[2],
				"channel", strlen("channel")))
				u4CalType = FACT_CAL_TYPE_CHANNEL;
			break;
		case FACT_CAL_ACTION_LOAD_FILE:
			rlmFactCalFileHandler(prAdapter, u4CalType, FALSE);
			break;
		case FACT_CAL_ACTION_SAVE_FILE:
			rlmFactCalFileHandler(prAdapter, u4CalType, TRUE);
			break;
		default:
			DBGLOG(REQ, ERROR, "Error Type=%d\n", u4CalType);
			LOGBUF(
				pcCommand,
				i4TotalLen,
				u4Offset,
				"Error Type=%d\n", u4CalType);
			fgStart = FALSE;
		}
	} else {
		LOGBUF(
			pcCommand,
			i4TotalLen,
			u4Offset,
			"Invalid Command\n");
		DBGLOG(REQ, ERROR, "Invalid Command\n");
	}

	/* Start Fact cal */
	if (fgStart) {
		DBGLOG(REQ, INFO, "FACTORY-K iwpriv u4CalType: %d", u4CalType);

		if (u4Action == FACT_CAL_ACTION_GET)
			u4Ret =
				rlmFactCalGet(
					prAdapter,
					u4CalType,
					u1Band,
					u1Channel);
#if (CFG_SUPPORT_FACT_CAL_VERIFY_AXIDMA_MAPPING_TBL == 1)
		else if (u4Action == FACT_CAL_ACTION_DUMP) {
			rlmFactCalDump(prAdapter, u4CalType);
			u4Ret = WLAN_STATUS_SUCCESS;
		}
#endif /* #if (CFG_SUPPORT_FACT_CAL_VERIFY_AXIDMA_MAPPING_TBL == 1) */
		else
			u4Ret =
				rlmFactCalSet(
					prAdapter,
					u4CalType,
					u1Band,
					u1Channel);

		switch (u4Ret) {
		case WLAN_STATUS_SUCCESS:
			LOGBUF(pcCommand,
				i4TotalLen,
				u4Offset, "OK\n");
			break;
		case WLAN_STATUS_PENDING:
			LOGBUF(pcCommand,
				i4TotalLen,
				u4Offset,
				"Fact Cal Pending\n");
			DBGLOG(REQ, STATE,
			"Fact Cal Pending. There are still ongoing commands.\n");
			break;
		case WLAN_STATUS_INVALID_LENGTH:
			LOGBUF(pcCommand,
				i4TotalLen,
				u4Offset,
				"Invalid length\n");
			break;
		case WLAN_STATUS_NOT_SUPPORTED:
			LOGBUF(pcCommand,
				i4TotalLen,
				u4Offset,
				"Unsupported Cal Param\n");
			break;
		case WLAN_STATUS_FAILURE:
			DBGLOG(REQ, ERROR, "rlmFactCalHandler Fail\n");
			LOGBUF(pcCommand,
				i4TotalLen,
				u4Offset, "Fail\n");
			return (int32_t)u4Offset;
		default:
			LOGBUF(pcCommand,
				i4TotalLen,
				u4Offset,
				"Start fail\n");
			DBGLOG(REQ, ERROR, "Start fail\n");
			break;
		}
	} else {
		LOGBUF(pcCommand,
			i4TotalLen,
			u4Offset,
			"Fail to start\n");
	}

	return u4Offset;
}
#endif /* #if CFG_SUPPORT_FACT_CAL */

int priv_driver_get_bf_cn(struct net_device *prNetDev,
				    char *pcCommand, int i4TotalLen)
{
#if CFG_SUPPORT_BF_CN_PRIV_CMD && CFG_SUPPORT_TX_BF
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = 0;
	union PARAM_CUSTOM_TXBF_ACTION_STRUCT rTxBfActionInfo = {0};
	struct BSS_INFO *prBssInfo;
	uint8_t ucSnr0, ucSnr1;
	union PFMU_PROFILE_TAG1 *prPfmuTag1;

	if (!prNetDev || !GLUE_CHK_PR2(prNetDev, pcCommand))
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter,
		wlanGetBssIdx(prNetDev));
	if (!prBssInfo)
		return -1;

	rTxBfActionInfo.rProfileTagRead.ucTxBfCategory =
		BF_PFMU_TAG_READ;
	rTxBfActionInfo.rProfileTagRead.ucProfileIdx = 0;
	rTxBfActionInfo.rProfileTagRead.fgBfer = FALSE;
	rTxBfActionInfo.rProfileTagRead.ucBandIdx = prBssInfo->eHwBandIdx;

	rStatus = kalIoctl(prGlueInfo, wlanoidTxBfAction, &rTxBfActionInfo,
			    sizeof(union PARAM_CUSTOM_TXBF_ACTION_STRUCT),
				&u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS)
		return -1;

	prPfmuTag1 = &prAdapter->rPfmuTag1;
	if (prPfmuTag1->rFieldv2.ucLM == PFMU_EHT) {
		ucSnr0 = prPfmuTag1->rFieldv2.ucSNR_STS0;
		ucSnr1 = prPfmuTag1->rFieldv2.ucSNR_STS1;
	} else {
		ucSnr0 = prPfmuTag1->rFieldv3.ucSNR_STS0;
		ucSnr1 = prPfmuTag1->rFieldv3.ucSNR_STS1;
	}
	i4BytesWritten += kalSnprintf(pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"CN=%u\n", (ucSnr0 > ucSnr1 ?
		ucSnr0 - ucSnr1 : ucSnr1 - ucSnr0));

	return i4BytesWritten;

#else /* CFG_SUPPORT_BF_CN_PRIV_CMD && CFG_SUPPORT_TX_BF */
	return -EOPNOTSUPP;
#endif /* CFG_SUPPORT_BF_CN_PRIV_CMD && CFG_SUPPORT_TX_BF */
}

#if CFG_SUPPORT_FIPS
int priv_driver_fips_test(struct net_device *prNetDev,
			  char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	struct ADAPTER *prAdapter;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4BytesWritten = 0;
	uint8_t *pucTestCaseBuf = NULL;
	uint32_t u4TestCaseBufLen;
	struct FIPS_PARAM rFipsParam;
	struct FIPS_PARAM *prFipsParam = &rFipsParam;
	uint32_t u4BufLen = 0;
	struct file *fp;
	char pucOutPath[256] = { 0 };
	uint8_t ucOutFileLen;
	loff_t offset = 0;
	uint8_t ucRetryCount = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (prGlueInfo->u4ReadyFlag == 0 || kalIsResetting(prGlueInfo)) {
		DBGLOG(REQ, WARN, "driver is not ready\n");
		return -1;
	}

	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, INFO, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, INFO, "argc is %i\n", i4Argc);

	if (i4Argc != 2)
		return -1;

	/* 1. Read TC input file */
	DBGLOG(REQ, INFO, "Read %s", apcArgv[1]);
	if (kalRequestFirmware(apcArgv[1], &pucTestCaseBuf,
		   &u4TestCaseBufLen, TRUE,
		   prAdapter->prGlueInfo->prDev) != 0)
		return -1;

	/* 2. Send TC data */
	kalIoctl(prGlueInfo, wlanoidFipsTc,
		 pucTestCaseBuf, u4TestCaseBufLen, &u4BufLen);

	/* 3. Get status */
	kalMemZero(prFipsParam, sizeof(*prFipsParam));
	do {
		kalIoctl(prGlueInfo, wlanoidFipsGetStatus,
			 prFipsParam, u4TestCaseBufLen, &u4BufLen);
		DBGLOG(REQ, INFO, "status:%u, totalFragNum:%u",
		       prFipsParam->ucStatus, prFipsParam->ucFragTotal);
		if (prFipsParam->ucStatus != FIPS_STATUS_SEC_FINISH) {
			ucRetryCount++;
			kalMsleep(500);
		}
	} while (prFipsParam->ucStatus != FIPS_STATUS_SEC_FINISH &&
		 ucRetryCount < 100);

	/* 4. Get and save result to output file */
	*(apcArgv[1] + kalStrLen(apcArgv[1]) - 3) = '\0'; /* skip .in */
	ucOutFileLen = kalSnprintf(pucOutPath, 256,
				   "/vendor/firmware/%s.out", apcArgv[1]);
	pucOutPath[ucOutFileLen] = '\0';
	DBGLOG(REQ, INFO, "outPath:%s\n", pucOutPath);

	fp = filp_open(pucOutPath, O_CREAT | O_WRONLY, 0666);
	if (!fp)
		return -1;

	prFipsParam->ucFragNum = 0;
	do {
		uint8_t *pucResBuf;

		prFipsParam->ucFragNum++;
		kalIoctl(prGlueInfo, wlanoidFipsGetResult,
			 prFipsParam, u4BufLen, &u4BufLen);
		pucResBuf = prFipsParam->aucTRBuffer;
		DBGLOG(NIC, INFO, "dump result\n");
		DBGLOG_MEM8(NIC, INFO, pucResBuf, prFipsParam->u2TRBufferLen);

		kernel_write(fp, pucResBuf, prFipsParam->u2TRBufferLen,
			     &offset);
		DBGLOG(REQ, INFO, "[%u/%u] buf len:%u, offset:%u, totalLen:%u",
		       prFipsParam->ucFragNum, prFipsParam->ucFragTotal,
		       prFipsParam->u2TRBufferLen, offset,
		       prFipsParam->u2TRTotalLen);
	} while (prFipsParam->ucFragNum < prFipsParam->ucFragTotal);

	filp_close(fp, NULL);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	       "\nWrite result to %s done\n", pucOutPath);

	return i4BytesWritten;
}
#endif /* CFG_SUPPORT_FIPS */

#if CFG_SUPPORT_MULTI_CARD
int priv_driver_show_card_info(struct net_device *prNetDev,
				    char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct wiphy *wiphy = NULL;
	struct net_device *prCurrDev = NULL;
	int32_t i4Argc = 0, i4BytesWritten = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t i;

	if (!prNetDev || !GLUE_CHK_PR2(prNetDev, pcCommand))
		return -1;

	prGlueInfo = *((struct GLUE_INFO **)netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	    "\n[Multi Card Summary Info]\n");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	    "Multi Card Feature : %s\n",
		(CFG_SUPPORT_MULTI_CARD) ? "Enabled" : "Disabled");
	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	    "Multi Card Strategy : %s\n\n",
		(g_fgMultiCardEnable) ? "Active" : "Inactive");

	LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
	    "\n[Card Info]\n");
	for (i = 0; i < CFG_MAX_WLAN_DEVICES; i++) {
		if (!arWlanDevInfo[i].prDev)
			continue;

		prCurrDev = arWlanDevInfo[i].prDev;
		prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prCurrDev));
		wiphy = GLUE_GET_WIPHY(prGlueInfo);

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"Card %u :\n", i);
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"wiphy_name %s, net_device_name %s %s\n",
			wiphy_name(wiphy), prGlueInfo->prDevHandler->name,
			(prCurrDev == prNetDev) ? "[Current]" : "");
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"proc dir name : %s\n", prGlueInfo->aucProcRootName);

		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"physical path : ");
#if defined(_HIF_USB)
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"USB bus %u, port %u\n\n",
			prGlueInfo->rHifInfo.udev->bus->busnum,
			prGlueInfo->rHifInfo.udev->portnum);
#elif defined(_HIF_PCIE)
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"PCI domain %u, bus %u, dev %u, func %u\n\n",
			pci_domain_nr(prGlueInfo->rHifInfo.pdev->bus) & 0xFFFF,
			(prGlueInfo->rHifInfo.pdev->bus->number) & 0xFF,
			PCI_SLOT(prGlueInfo->rHifInfo.pdev->devfn) & 0x1F,
			PCI_FUNC(prGlueInfo->rHifInfo.pdev->devfn) & 0x07);
#else
		LOGBUF(pcCommand, i4TotalLen, i4BytesWritten,
			"N/A\n\n");
#endif
	}

	return i4BytesWritten;
}
#endif /* CFG_SUPPORT_MULTI_CARD */

#if (CFG_STR_DHCP_RENEW_OFFLOAD == 1)
int priv_driver_set_dhcp_info(struct net_device *prNetDev,
		char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct BSS_INFO *prBssInfo;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint8_t aucIpAddr[4];
	uint8_t i = 0;
	bool fgIsIpInvalid = FALSE;
	uint32_t u4Ret = 0;
	uint32_t u4RenewIntv = 0, u4Value = 0;
	uint8_t ucLength = 0, ucNum = 0;
	char *pcTmp, *pcStart;
	char CurrChar;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	DBGLOG(REQ, LOUD, "MT7935 : %s\n", __func__);

	if (i4Argc != 3) {
		DBGLOG(REQ, ERROR, "argc %i is not equal to 3\n", i4Argc);
		goto out;
	}

	pcStart = apcArgv[1];
	pcTmp = pcStart;
	ucLength = strlen(apcArgv[1]);

	while (i < 4) {
		u4Value = 0;

		while (1) {
			CurrChar = *pcTmp;

			pcTmp++;

			if (pcTmp > (pcStart + ucLength)) {
				if (ucNum != 3 && !isdigit(CurrChar)) {
					DBGLOG(REQ, WARN,
						"Invalid: Num=%d\n", ucNum+1);
					fgIsIpInvalid = TRUE;
				}
				break;
			}

			if (CurrChar >= '0' && CurrChar <= '9') {
				u4Value *= 10;
				u4Value += CurrChar - '0';
				continue;
			}

			if (i < 3 && CurrChar == '.') {
				ucNum++;
				break;
			}

			if (i != 3 || !isdigit(CurrChar)) {
				DBGLOG(REQ, WARN, "Invalid\n");
				fgIsIpInvalid = TRUE;
			}
			break;
		}

		if (u4Value >= 256) {
			DBGLOG(REQ, WARN, "Number is larger than 255\n");
			fgIsIpInvalid = TRUE;
			break;
		}

		aucIpAddr[i] = (uint8_t)u4Value;
		i++;
	}

	if (fgIsIpInvalid) {
		i4BytesWritten += snprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"Dhcp Server IP is invalid");
		return i4BytesWritten;
	}

	u4Ret = kalkStrtou32(apcArgv[2], 0, &u4RenewIntv);
	if (u4Ret) {
		DBGLOG(REQ, WARN, "parse u4LogType error u4Ret=%d\n", u4Ret);
		goto out;
	}

	/* TODO: Only support AIS for now */
	prBssInfo = aisGetConnectedBssInfo(prGlueInfo->prAdapter);
	if (prBssInfo)
		DBGLOG(REQ, INFO, "prBssInfo->ucBssIndex = %d\n",
			 prBssInfo->ucBssIndex);

	if (prBssInfo && prBssInfo->fgIsNetActive) {
		if (u4RenewIntv != 0) {
			prBssInfo->fgIsDhcpAcked = TRUE;
			prBssInfo->u4DhcpRenewIntv = u4RenewIntv;

			for (i = 0; i < 4; i++) {
				prBssInfo->aucDhcpServerIpAddr[i] =
				aucIpAddr[i];
			}
				DBGLOG(REQ, EVENT,
				"Store DHCP Renew info: ServerIP= %d.%d.%d.%d ,RenewIntv= %d seconds\n",
				prBssInfo->aucDhcpServerIpAddr[0],
				prBssInfo->aucDhcpServerIpAddr[1],
				prBssInfo->aucDhcpServerIpAddr[2],
				prBssInfo->aucDhcpServerIpAddr[3],
				prBssInfo->u4DhcpRenewIntv);
		} else {
			/* disable dhcp offload if lease time is set to 0 */
			prBssInfo->fgIsDhcpAcked = FALSE;
			prBssInfo->u4DhcpRenewIntv = 0;
			kalMemZero(prBssInfo->aucDhcpServerIpAddr,
					sizeof(prBssInfo->aucDhcpServerIpAddr));
			DBGLOG(REQ, EVENT, "Disable Dhcp Offload during STR\n");
		}
	} else {
		DBGLOG(REQ, ERROR, "Cannot set_dhcp when disconnected\n");
		i4BytesWritten += snprintf(
			pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"set_dhcp failed due to wifi is disconnected");
		return i4BytesWritten;
	}

	i4BytesWritten += snprintf(
		pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"set_dhcp success");
	return i4BytesWritten;

out:
	i4BytesWritten += snprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"format:set_dhcp [Dhcp Server IP] [Renew interval]");
	return i4BytesWritten;
}
#endif

#if CFG_SUPPORT_MCAFE
int priv_driver_mcafe_cmd(struct net_device *prNetDev,
	char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *glue = NULL;
	struct ADAPTER *ad = NULL;
	struct MCAFE_DATA *data;
	uint32_t status = WLAN_STATUS_SUCCESS;
	int32_t written = 0;
	char *cmd;

	if (!prNetDev || !pcCommand)
		goto exit;

	cmd = strchr(pcCommand, ' ');
	if (cmd == NULL || strlen(pcCommand) <= strlen("mcafe ")) {
		DBGLOG(REQ, ERROR, "Skip due to invalid command %s\n",
			pcCommand);
		goto exit;
	}

	glue = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (glue->u4ReadyFlag == 0) {
		DBGLOG(REQ, INFO, "Skip due to driver NOT ready.\n");
		goto exit;
	}

	ad = glue->prAdapter;

	data = (struct MCAFE_DATA *)kalMemAlloc(sizeof(struct MCAFE_DATA),
							VIR_MEM_TYPE);
	if (data == NULL) {
		DBGLOG(REQ, ERROR, "Skip due to kalMemAlloc failed.\n");
		goto exit;
	}

	kalSnprintf(data->cmd, sizeof(data->cmd), "%s", cmd + 1);
	status = wlanMcafe(ad, data);
	if (status == WLAN_STATUS_SUCCESS) {
		written = kalSnprintf(pcCommand, i4TotalLen, "%s\n",
					data->result);
		DBGLOG(REQ, INFO, "result = %s\n", data->result);
	} else
		DBGLOG(REQ, ERROR, "wlanMcafe ret = %u\n", status);

	kalMemFree(data, VIR_MEM_TYPE, sizeof(struct MCAFE_DATA));
exit:
	return written;
}
#endif

int priv_driver_get_regulatory_category(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct DOMAIN_INFO_ENTRY *prDomainInfo;
	enum ENUM_REGULATORY_CATEGORY eReg2g, eReg5g, eReg6g;
	uint32_t u4RegCatInfo = 0;
	int32_t i4BytesWritten = 0;
	uint16_t u2CountryCode = 0;
	uint8_t fgCcNull = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	prDomainInfo = rlmDomainGetDomainInfo(prAdapter);

	if (!prDomainInfo) {
		DBGLOG(REQ, DEBUG, "prDomainInfo is NULL!\n");
		return -1;
	}

	u4RegCatInfo = prDomainInfo->u4RegCat;

	if (!IS_REG_CAT_BY_BAND(u4RegCatInfo)) {
		eReg2g = (enum ENUM_REGULATORY_CATEGORY)u4RegCatInfo;
		eReg5g = (enum ENUM_REGULATORY_CATEGORY)u4RegCatInfo;
		eReg6g = (enum ENUM_REGULATORY_CATEGORY)u4RegCatInfo;
	} else {
		eReg2g = GET_REG_CAT_BY_BAND_2G(u4RegCatInfo);
		eReg5g = GET_REG_CAT_BY_BAND_5G(u4RegCatInfo);
		eReg6g = GET_REG_CAT_BY_BAND_6G(u4RegCatInfo);
	}

	u2CountryCode = prAdapter->rWifiVar.u2CountryCode;
	fgCcNull = (u2CountryCode == COUNTRY_CODE_NULL) ? TRUE : FALSE;

	i4BytesWritten += kalScnprintf(pcCommand + i4BytesWritten,
			i4TotalLen - i4BytesWritten,
			"Country[%c%c]RegInfo[0x%X]2G[%d]5G[%d]6G[%d]\n",
			fgCcNull ? '0' : ((u2CountryCode & 0xff00) >> 8),
			fgCcNull ? '0' : ((u2CountryCode & 0x00ff)),
			u4RegCatInfo,
			eReg2g,
			eReg5g,
			eReg6g);

	return i4BytesWritten;
}

int priv_driver_set_power_mode(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	struct PARAM_POWER_MODE_ rPowerMode;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0, i4BytesWritten = 0;
	uint32_t u4PowerMode = 0, u4Ret = 0;

	ASSERT(prNetDev);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4PowerMode);

	if (u4Ret)
		DBGLOG(REQ, LOUD, "parse arg error u4Ret=%d\n", u4Ret);

	rPowerMode.ePowerMode = (enum PARAM_POWER_MODE)u4PowerMode;
	rPowerMode.ucBssIdx = wlanGetBssIdx(prNetDev);

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	/* apcArgv[0] is used as input SubCmd */
	kalIoctl(prGlueInfo, wlanoidSet802dot11PowerSaveProfile,
			 &rPowerMode, sizeof(struct PARAM_POWER_MODE_),
			 &i4BytesWritten);

	return i4BytesWritten;
}

#if CFG_SUPPORT_TRX_SCP_OFLD
int priv_driver_set_trx_scp_ofld(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4BytesWritten = 0;
	uint32_t u4BufLen, rStatus = WLAN_STATUS_SUCCESS, u4Ret;
	uint8_t ucEn = 0xff;
	struct PARAM_SET_TRX_SCP_OFLD rParam = {0};

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (i4Argc != 2) {
		DBGLOG(REQ, ERROR, "argc %i is not equal to 2\n", i4Argc);
		return -EINVAL;
	}

	u4Ret = kalkStrtou8(apcArgv[1], 0, &ucEn);

	if (ucEn != 0) {
		DBGLOG(REQ, ERROR, "only support disable ofld from ap side\n");
		return -EINVAL;
	}

	rParam.ucSet = 1;

	rStatus = kalIoctl(prGlueInfo, wlanoidSetTrxScpOfld,
			 &rParam, sizeof(struct PARAM_SET_TRX_SCP_OFLD),
			 &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS)
		return -EFAULT;

	i4BytesWritten += kalScnprintf(pcCommand, i4TotalLen,
			"%u\n", rParam.ucState);

	return i4BytesWritten;
}

int priv_driver_get_trx_scp_ofld(struct net_device *prNetDev,
				char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	uint32_t u4BufLen, rStatus = WLAN_STATUS_SUCCESS;
	struct PARAM_SET_TRX_SCP_OFLD rParam = {0};

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	rParam.ucSet = 0;

	rStatus = kalIoctl(prGlueInfo, wlanoidSetTrxScpOfld,
			 &rParam, sizeof(struct PARAM_SET_TRX_SCP_OFLD),
			 &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS)
		return -EFAULT;

	i4BytesWritten += kalScnprintf(pcCommand, i4TotalLen,
			"%u\n", rParam.ucState);

	return i4BytesWritten;
}
#endif /* CFG_SUPPORT_TRX_SCP_OFLD */

int priv_driver_set_ser(struct net_device *prNetDev,
			char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0, i4BytesWritten = 0;
	uint32_t u4CmdId = 0, u4Ret = 0, u4BufLen = 0;

	if (!prNetDev || !pcCommand)
		return -EINVAL;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	DBGLOG(REQ, DEBUG, "command is %s, argc=%d\n", pcCommand, i4Argc);

	if (i4Argc < 2) {
		DBGLOG(REQ, ERROR, "argc too small\n");
		return -EINVAL;
	}

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4CmdId);

	if (u4Ret) {
		DBGLOG(REQ, ERROR, "parse arg error u4Ret=%d\n", u4Ret);
		return -EINVAL;
	}

	DBGLOG(REQ, DEBUG, "SER Cmd = %u\n", u4CmdId);

	if (kalIoctl(prGlueInfo, wlanoidSetSer, (void *)&u4CmdId,
		sizeof(uint32_t), &u4BufLen) != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "kalIoctl wlanoidSetSer failed\n");
		return -EFAULT;
	}

	return i4BytesWritten;
}

#if (CFG_SUPPORT_NAN_R5 == 1)
int priv_driver_set_proxy(struct net_device *prNetDev,
			char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint8_t aucMacAddr[MAC_ADDR_LEN] = {0};
	int32_t i4Ret = 0;

	if (!prNetDev)
		return -EINVAL;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, INFO, "command is %s, argc=%d\n", pcCommand, i4Argc);

	if (i4Argc >= 2) {
		i4Ret = wlanHwAddrToBin(apcArgv[1], &aucMacAddr[0]);
		if (i4Ret < 0) {
			DBGLOG(REQ, ERROR, "Invalid MAC address\n");
			return -EINVAL;
		}
		DBGLOG(REQ, INFO,
			"Set Proxy Origin NMI: "MACSTR"\n",
			MAC2STR(aucMacAddr));
		nanSetProxyConfig(prGlueInfo->prAdapter,
			aucMacAddr, NULL, 0);
	} else {
		DBGLOG(REQ, ERROR, "Missing Origin NMI parameter\n");
		return -EINVAL;
	}

	return i4BytesWritten;
}

int priv_driver_get_proxy(struct net_device *prNetDev,
			char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	struct proxy_configuration_parameters rProxyConfig;

	if (!prNetDev)
		return -EINVAL;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	nanGetProxyConfig(prGlueInfo->prAdapter, &rProxyConfig);
	if (rProxyConfig.fgProxyMetaPresent) {
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
			"Proxy Origin NMI: "MACSTR,
			MAC2STR(rProxyConfig.aucOriginDeviceNMI));
	} else {
		i4BytesWritten = kalSnprintf(pcCommand, i4TotalLen,
			"No Proxy Info Available");
	}

	return i4BytesWritten;
}
#endif /* CFG_SUPPORT_NAN_R5 */
