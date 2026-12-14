/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

/*
 ** Id: /os/linux/gl_wext_priv_ext.c
 */

/*! \file   "gl_wext_priv_ext.c"
 *  \brief This file includes private ioctl support.
 *    Detail description.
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
#include "gl_kal.h"
#include "gl_wext_priv.h"
#include "gl_cmd_validate.h"
#if CFG_ENABLE_WIFI_DIRECT
#include "gl_p2p_os.h"
#endif
#if CFG_SUPPORT_NAN
#if CFG_SUPPORT_NAN_EXT
#include "nan_ext_eht.h"
#endif
#endif
#include "gl_wext_priv_ext.h"

/*******************************************************************************
 *                              C O N S T A N T S
 *******************************************************************************
 */

#define CMD_GET_STA_DUMP		"GET_STA_DUMP"

/* SAP Command */
#define CMD_SET_HAPD_AXMODE        "HAPD_SET_AX_MODE"
#define CMD_SET_SOFTAP_ELNA_BYPASS "SET_SOFTAP_ELNA_BYPASS"
#define GET_HOTSPOT_ANTENNA_MODE   "GET_HOTSPOT_ANTENNA_MODE"
#define SET_HOTSPOT_ANTENNA_MODE   "SET_HOTSPOT_ANTENNA_MODE"
#define CMD_FORCE_SAP_RPS       "FORCE_SAP_RPS"
#define CMD_FORCE_SAP_SUS       "FORCE_SAP_SUS"
#define CMD_SET_SAP_SUS       "SET_AP_SUSPEND"
#define CMD_ENABLE_SAP_RPS      "SET_AP_RPS"
#define CMD_SET_SAP_RPS_PARAM   "SET_AP_RPS_PARAMS"
#define CMD_QUERY_RPS	"QUERY_RPS"

#define SAP_RPS_PHASE_MIN		(1)
#define SAP_RPS_PHASE_MAX		(10)
#define SAP_RPS_STATUS_TRUE		(1)
#define SAP_RPS_STATUS_FALSE		(0)
#define SAP_RPS_IPKT_MAX		(1000)
#define SAP_RPS_THREHOLD_MAX		(120)
#define SAP_RPS_ENABLE_TRUE		(1)

#define ALLOW_ROAM_2G           BIT(0)
#define ALLOW_ROAM_5G           BIT(1)
#define ALLOW_ROAM_6G           BIT(2)

#define ROAMING_ALLOWED_RSSI		BIT(0)
#define ROAMING_ALLOWED_CU		BIT(1)
#define ROAMING_ALLOWED_BTO		BIT(2)
#define ROAMING_ALLOWED_EMERGENCY	BIT(3)
#define ROAMING_ALLOWED_BTM		BIT(4)
#define ROAMING_ALLOWED_IDLE		BIT(5)
#define ROAMING_ALLOWED_WTC		BIT(6)
#define ROAMING_ALLOWED_BT_COEX		BIT(7)

/* P2P Command */
#define CMD_ECSA			"ECSA"

/* TDLS Command */
#define CMD_GET_TDLS_AVAILABLE "GET_TDLS_AVAILABLE"
#define CMD_GET_TDLS_WIDER_BW "GET_TDLS_WIDER_BW"
#define CMD_GET_TDLS_MAX_SESSION "GET_TDLS_MAX_SESSION"
#define CMD_GET_TDLS_NUM_OF_SESSION "GET_TDLS_NUM_OF_SESSION"
#define CMD_SET_TDLS_ENABLED "SET_TDLS_ENABLED"

/* IDC Command */
#if CFG_SUPPORT_IDC_CH_SWITCH
#define CMD_SET_IDC_RIL		"SET_RIL_BRIDGE"
#endif

/* UWB Command */
#define CMD_SET_UWBCX_ENABLE	"SET_UWBCX_ENABLE"
#define CMD_GET_UWBCX_ENABLE	"GET_UWBCX_ENABLE"
#define CMD_SET_UWBCX_PREPARE_TIME		"SET_UWBCX_PREPARE_TIME"
#define CMD_GET_UWBCX_PREPARE_TIME		"GET_UWBCX_PREPARE_TIME"

/* LLW Command */
#define CMD_SET_INDOOR_CHANNELS		"SET_INDOOR_CHANNELS"
#define CMD_LATENCY_CRT_DATA_SET		"SET_LATENCY_CRT_DATA"
#define CMD_DWELL_TIME_SET			"SET_DWELL_TIME"
#if CFG_SUPPORT_MANIPULATE_TID
#define CMD_MANIPULATE_TID_SET			"SET_TID"
#endif

/* Log Command */
#define CMD_DEBUG_LEVEL_SET			"SET_DEBUG_LEVEL"
#define CMD_BCN_RECV_START "BEACON_RECV start"
#define CMD_BCN_RECV_STOP "BEACON_RECV stop"

/* Bigdata Command */
#define CMD_GET_BSSINFO "GETBSSINFO"
#define CMD_GET_STAINFO "GETSTAINFO"
#define CMD_GET_STA_TRX_INFO "GETSTAINFO"
#define CMD_GET_CONN_REJECT_INFO "GETASSOCREJECTINFO"

#if CFG_SUPPORT_BW_SELECT
#define CMD_SET_MAX_BW "SET_MAX_BW"
#define CMD_GET_MAX_BW "GET_MAX_BW"
#define LEAKY_AP_DETECT 1
#endif

/* TWT Command */
#define CMD_TWT_SETUP "TWT_SETUP"
#define CMD_TWT_TEARDOWN "TWT_TEARDOWN"
#define CMD_GET_TWT_CAP "GET_TWT_CAP"
#define CMD_GET_TWT_STATUS "GET_TWT_STATUS"

#define CMD_SCHED_PM_SETUP "SCHED_PM_SETUP"
#define CMD_SCHED_PM_TEARDOWN "SCHED_PM_TEARDOWN"
#define CMD_GET_SCHED_PM_STATUS "GET_SCHED_PM_STATUS"
#define CMD_LEAKY_AP_ACTIVE_DETECT "LEAKY_AP_ACTIVE_DETECTION"
#define CMD_LEAKY_AP_PASSIVE_DETECT_START "LEAKY_AP_PASSIVE_DETECTION_START"
#define CMD_LEAKY_AP_PASSIVE_DETECT_END "LEAKY_AP_PASSIVE_DETECTION_END"
#define CMD_LEAKY_AP_GRACE_PERIOD "SET_GRACE_PERIOD"

#define CMD_SET_DELAYED_WAKEUP "SET_DELAYED_WAKEUP"
#define CMD_SET_DELAYED_WAKEUP_TYPE "SET_DELAYED_WAKEUP_TYPE"

/* NCHO related command definition. Setting by supplicant */
#define CMD_NCHO_ROAM_TRIGGER_GET		"GETROAMTRIGGER"
#define CMD_NCHO_ROAM_TRIGGER_SET		"SETROAMTRIGGER"
#define CMD_NCHO_ROAM_DELTA_GET			"GETROAMDELTA"
#define CMD_NCHO_ROAM_DELTA_SET			"SETROAMDELTA"
#define CMD_NCHO_ROAM_SCAN_PERIOD_GET		"GETROAMSCANPERIOD"
#define CMD_NCHO_ROAM_SCAN_PERIOD_SET		"SETROAMSCANPERIOD"
#define CMD_NCHO_ROAM_SCAN_CHANNELS_GET		"GETROAMSCANCHANNELS"
#define CMD_NCHO_ROAM_SCAN_CHANNELS_SET		"SETROAMSCANCHANNELS"
#define CMD_NCHO_ROAM_SCAN_CHANNELS_ADD		"ADDROAMSCANCHANNELS"
#define CMD_NCHO_ROAM_SCAN_CONTROL_GET		"GETROAMSCANCONTROL"
#define CMD_NCHO_ROAM_SCAN_CONTROL_SET		"SETROAMSCANCONTROL"
#define CMD_NCHO_MODE_SET			"SETNCHOMODE"
#define CMD_NCHO_MODE_GET			"GETNCHOMODE"
#define CMD_NCHO_ROAM_SCAN_FREQS_GET		"GETROAMSCANFREQUENCIES"
#define CMD_NCHO_ROAM_SCAN_FREQS_SET		"SETROAMSCANFREQUENCIES"
#define CMD_NCHO_ROAM_SCAN_FREQS_ADD		"ADDROAMSCANFREQUENCIES"
#define CMD_NCHO_ROAM_BAND_GET			"GETROAMBAND"
#define CMD_NCHO_ROAM_BAND_SET			"SETROAMBAND"
#define CMD_GET_CU "GET_CU"
#define CMD_SET_DISCONNECT_IES "SET_DISCONNECT_IES"
#define CMD_GET_ROAMING_REASON_ENABLED "GET_ROAMING_REASON_ENABLED"
#define CMD_SET_ROAMING_REASON_ENABLED "SET_ROAMING_REASON_ENABLED"
#define CMD_GET_BR_ERR_REASON_ENABLED "GET_BR_ERR_REASON_ENABLED"
#define CMD_SET_BR_ERR_REASON_ENABLED "SET_BR_ERR_REASON_ENABLED"
#define CMD_GETBAND		"GETBAND"
#define CMD_DISABLE_BTM_LEGACY "DISABLE_BTM_LEGACY"

#define CMD_ADDROAMSCANCHANNELS_LEGACY "ADDROAMSCANCHANNELS_LEGACY"
#define CMD_GETROAMSCANCHANNELS_LEGACY "GETROAMSCANCHANNELS_LEGACY"
#define CMD_GETROAMSCANFREQUENCIES_LEGACY	"GETROAMSCANFREQUENCIES_LEGACY"
#define CMD_ADDROAMSCANFREQUENCIES_LEGACY	"ADDROAMSCANFREQUENCIES_LEGACY"
#define CMD_SETROAMSCANFREQUENCIES_LEGACY	"SETROAMSCANFREQUENCIES_LEGACY"

#define CMD_REASSOC_FREQUENCY_LEGACY "REASSOC_FREQUENCY_LEGACY"
#define CMD_REASSOC_FREQUENCY "REASSOC_FREQUENCY"
#define CMD_REASSOC_LEGACY "REASSOC_LEGACY"
#define CMD_REASSOC2 "REASSOC"

#define CMD_SETROAMTRIGGER_LEGACY "SETROAMTRIGGER_LEGACY"
#define CMD_GETROAMTRIGGER_LEGACY "GETROAMTRIGGER_LEGACY"
#define CMD_SET_KEEP_ALIVE_INTERVAL "SET_KEEP_ALIVE_INTERVAL_LEGACY"

#define CMD_SET_WTC_MODE			"SETWTCMODE"

#define CMD_SETWSECINFO "SETWSECINFO"
#define CMD_SET_FCC_CHANNEL "SET_FCC_CHANNEL"

#if (CFG_SUPPORT_802_11BE_MLO == 1)
#define CMD_SET_ML "ML_LINK_STATE_CONTROL"
#define CMD_GET_ML "GET_ML_LINK_STATE"
#define CMD_SET_WIFI7_ENABLE "SET_WIFI7_ENABLE"
#define CMD_SET_NUM_ALLOWED_MLO_LINK "SET_NUM_ALLOWED_MLO_LINK"
#define CMD_MEASURE_ML_CHANNEL "MEASURE_ML_CHANNEL_CONDITION"
#endif /* CFG_SUPPORT_802_11BE_MLO */
#define CMD_SET_TX_ANT_MODE			"SET_STA_TX_ANTENNA_MODE"
#define CMD_GET_TX_ANT_MODE			"GET_STA_TX_ANTENNA_MODE"

/* Roaming KV PRD 4.3.1 */
#define CMD_SETROAMTRIGGERTYPE "SET_ENABLED_ROAM_TRIGGER_TYPE"
#define CMD_SETROAMSCOREBANDWEIGHT "SET_ROAM_BAND_WEIGHT"
#define CMD_SETROAMSCANPERIOD_LEGACY "SETROAMSCANPERIOD_LEGACY"
#define CMD_GETROAMSCANPERIOD_LEGACY "GETROAMSCANPERIOD_LEGACY"
#define CMD_SETROAMBAND_LEGACY "SETROAMBAND_LEGACY"
#define CMD_GETROAMBAND_LEGACY "GETROAMBAND_LEGACY"
#define CMD_SETROAMDELTA_LEGACY "SETROAMDELTA_LEGACY"
#define CMD_GETROAMDELTA_LEGACY "GETROAMDELTA_LEGACY"
#define CMD_SETMINROAMDELTA "SET_MIN_ROAM_DELTA"
#define CMD_SETROAMSTEPRSSI "SET_ROAM_STEP_RSSI"
#define CMD_SETRECONNTOSAMEBSSID "SET_RECONNECT_TO_SAME_BSSID"

/*******************************************************************************
 *                             D A T A   T Y P E S
 *******************************************************************************
 */


/*******************************************************************************
 *                            P U B L I C   D A T A
 *******************************************************************************
 */

/*******************************************************************************
 *                   F U N C T I O N   D E C L A R A T I O N S
 *******************************************************************************
 */

/*******************************************************************************
 *                           P R I V A T E   D A T A
 *******************************************************************************
 */

/* SAP Command Policy */
struct CMD_VALIDATE_POLICY set_ext_policy[COMMON_CMD_SET_ARG_NUM(3)] = {
	[COMMON_CMD_ATTR_IDX(1)] = {.type = NLA_U8, .min = 0, .max = 8},
};
struct CMD_VALIDATE_POLICY set_ant_policy[COMMON_CMD_SET_ARG_NUM(3)] = {
	[COMMON_CMD_ATTR_IDX(1)] =
		{.type = NLA_STRING, .min = 5, .max = 6},
	[COMMON_CMD_ATTR_IDX(2)] = {.type = NLA_U8, .min = 0, .max = 8},
};
struct CMD_VALIDATE_POLICY get_ant_policy[COMMON_CMD_SET_ARG_NUM(2)] = {
	[COMMON_CMD_ATTR_IDX(1)] =
		{.type = NLA_STRING, .min = 5, .max = 6},
};
struct CMD_VALIDATE_POLICY set_elna_policy[COMMON_CMD_SET_ARG_NUM(3)] = {
	[COMMON_CMD_ATTR_IDX(1)] =
		{.type = NLA_STRING, .min = 5, .max = 6},
	[COMMON_CMD_ATTR_IDX(2)] =
		{.type = NLA_S8, .min = -1, .max = 1}
};
#if CFG_SAP_RPS_SUPPORT
struct CMD_VALIDATE_POLICY
	rps_enable_policy[COMMON_CMD_SET_ARG_NUM(3)] = {
	[COMMON_CMD_ATTR_IDX(1)] =
		{.type = NLA_U8, .min = 0, .max = SAP_RPS_ENABLE_TRUE},
	[COMMON_CMD_ATTR_IDX(2)] =
		{.type = NLA_STRING, .min = 5, .max = 6}
};
struct CMD_VALIDATE_POLICY
	rps_param_policy[COMMON_CMD_SET_ARG_NUM(6)] = {
	[COMMON_CMD_ATTR_IDX(1)] =
		{.type = NLA_U32, .min = 0, .max = SAP_RPS_IPKT_MAX},
	[COMMON_CMD_ATTR_IDX(2)] =
		{.type = NLA_U8, .min = SAP_RPS_PHASE_MIN, .max = SAP_RPS_PHASE_MAX},
	[COMMON_CMD_ATTR_IDX(3)] =
		{.type = NLA_U32, .min = 0, .max = SAP_RPS_THREHOLD_MAX},
	[COMMON_CMD_ATTR_IDX(4)] =
		{.type = NLA_U8, .min = 0, .max = SAP_RPS_ENABLE_TRUE},
	[COMMON_CMD_ATTR_IDX(5)] =
		{.type = NLA_STRING, .min = 5, .max = 6}
};

struct CMD_VALIDATE_POLICY
	rps_force_set_policy[COMMON_CMD_SET_ARG_NUM(3)] = {
	[COMMON_CMD_ATTR_IDX(1)] =
		{.type = NLA_U8, .min = 0, .max = SAP_RPS_ENABLE_TRUE},
	[COMMON_CMD_ATTR_IDX(2)] =
		{.type = NLA_U8, .min = SAP_RPS_PHASE_MIN, .max = SAP_RPS_PHASE_MAX}
};
#endif
#if CFG_SAP_SUS_SUPPORT
struct CMD_VALIDATE_POLICY sap_sus_policy[COMMON_CMD_SET_ARG_NUM(3)] = {
	[COMMON_CMD_ATTR_IDX(1)] =
		{.type = NLA_U8, .min = 0, .max = SAP_RPS_ENABLE_TRUE},
	[COMMON_CMD_ATTR_IDX(2)] =
		{.type = NLA_STRING, .min = 5, .max = 6}
};
#endif

/* P2P Command Policy */
struct CMD_VALIDATE_POLICY set_ecsa_policy[COMMON_CMD_SET_ARG_NUM(3)] = {
	[COMMON_CMD_ATTR_IDX(1)] = {.type = NLA_U8, .min = 0, .max = U8_MAX},
	[COMMON_CMD_ATTR_IDX(2)] = {.type = NLA_U8, .min = 0, .max = U32_MAX}
};

struct CMD_VALIDATE_POLICY u32_ext_policy[COMMON_CMD_SET_ARG_NUM(7)] = {
	[COMMON_CMD_ATTR_IDX(1)] = {.type = NLA_U32, .min = 0, .max = U32_MAX},
	[COMMON_CMD_ATTR_IDX(2)] = {.type = NLA_U32, .min = 0, .max = U32_MAX},
	[COMMON_CMD_ATTR_IDX(3)] = {.type = NLA_U32, .min = 0, .max = U32_MAX},
	[COMMON_CMD_ATTR_IDX(4)] = {.type = NLA_U32, .min = 0, .max = U32_MAX},
	[COMMON_CMD_ATTR_IDX(5)] = {.type = NLA_U32, .min = 0, .max = U32_MAX},
	[COMMON_CMD_ATTR_IDX(6)] = {.type = NLA_U32, .min = 0, .max = U32_MAX}
};

struct CMD_VALIDATE_POLICY u8_ext_policy[COMMON_CMD_SET_ARG_NUM(7)] = {
	[COMMON_CMD_ATTR_IDX(1)] = {.type = NLA_U8, .min = 0, .max = U8_MAX},
	[COMMON_CMD_ATTR_IDX(2)] = {.type = NLA_U8, .min = 0, .max = U8_MAX},
	[COMMON_CMD_ATTR_IDX(3)] = {.type = NLA_U8, .min = 0, .max = U8_MAX},
	[COMMON_CMD_ATTR_IDX(4)] = {.type = NLA_U8, .min = 0, .max = U8_MAX},
	[COMMON_CMD_ATTR_IDX(5)] = {.type = NLA_U8, .min = 0, .max = U8_MAX},
	[COMMON_CMD_ATTR_IDX(6)] = {.type = NLA_U8, .min = 0, .max = U8_MAX}
};

struct CMD_VALIDATE_POLICY set_roam_type_policy[COMMON_CMD_SET_ARG_NUM(2)] = {
	[COMMON_CMD_ATTR_IDX(1)] = {.type = NLA_STRING, .min = 2, .max = 8}
};

#if CFG_STAINFO_FEATURE
struct CMD_VALIDATE_POLICY sta_info_policy[COMMON_CMD_SET_ARG_NUM(2)] = {
	[COMMON_CMD_ATTR_IDX(1)] = {.type = NLA_STRING, .min = 3, .max = 17}
};
#endif

#if CFG_SUPPORT_BW_SELECT
struct CMD_VALIDATE_POLICY set_max_bw_policy[COMMON_CMD_SET_ARG_NUM(3)] = {
	[COMMON_CMD_ATTR_IDX(1)] = {.type = NLA_U8, .min = 1, .max = 1},
	[COMMON_CMD_ATTR_IDX(2)] = {.type = NLA_U8, .min = 0, .max = 5}
};
#endif

struct CMD_VALIDATE_POLICY reassoc_ext_policy[COMMON_CMD_SET_ARG_NUM(4)] = {
	[COMMON_CMD_ATTR_IDX(1)] = {.type = NLA_STRING, .len = 17},
	[COMMON_CMD_ATTR_IDX(2)] = {.type = NLA_U32, .min = 0, .max = U32_MAX},
	[COMMON_CMD_ATTR_IDX(3)] = {.type = NLA_U16, .min = 0, .max = U16_MAX}
};

struct CMD_VALIDATE_POLICY set_roam_trigger_ext_policy[COMMON_CMD_SET_ARG_NUM(2)] = {
	[COMMON_CMD_ATTR_IDX(1)] = {.type = NLA_S8, .min = -100, .max = -50},
};

struct CMD_VALIDATE_POLICY set_wtc_mode_policy[COMMON_CMD_SET_ARG_NUM(7)] = {
	[COMMON_CMD_ATTR_IDX(1)] = {.type = NLA_U8, .min = 0, .max = U8_MAX},
	[COMMON_CMD_ATTR_IDX(2)] = {.type = NLA_U8, .min = 0, .max = 2},
	[COMMON_CMD_ATTR_IDX(3)] = {.type = NLA_S16, .min = -90, .max = 0},
	[COMMON_CMD_ATTR_IDX(4)] = {.type = NLA_S16, .min = -90, .max = 0},
	[COMMON_CMD_ATTR_IDX(5)] = {.type = NLA_S16, .min = -90, .max = 0},
	[COMMON_CMD_ATTR_IDX(6)] = {.type = NLA_S16, .min = -90, .max = 0}
};

#if CFG_SUPPORT_NCHO
static struct CFG_NCHO_SCAN_CHNL rRoamScnChnl;
#endif

static const uint32_t arBwCfg80211Table[] = {
	RATE_INFO_BW_20,
	RATE_INFO_BW_40,
	RATE_INFO_BW_80,
	RATE_INFO_BW_160,
#if (CFG_MTK_ANDROID_WMT == 1 && \
		KERNEL_VERSION(5, 15, 0) <= CFG80211_VERSION_CODE) || \
	KERNEL_VERSION(5, 18, 0) <= CFG80211_VERSION_CODE
	RATE_INFO_BW_320
#endif
};

/*******************************************************************************
 *                                 M A C R O S
 *******************************************************************************
 */

/*******************************************************************************
 *                              F U N C T I O N S
 *******************************************************************************
 */

#ifdef CFG_EXT_FEATURE
#if CFG_EXT_FEATURE

#if CFG_STAINFO_FEATURE
#if (CFG_EXT_VERSION > 2)
#if CFG_SUPPORT_STAINFO_LLS
static void _updateApRec(struct ADAPTER *prAdapter,
			struct STATS_LLS_PEER_INFO *dst_peer)
{
	struct STATS_LLS_PEER_AP_REC *prPeerApRec = NULL;
	uint8_t i;
	uint8_t j;

	for (i = 0; i < KAL_AIS_NUM; i++) {
		for (j = 0; j < MLD_LINK_MAX; j++) {
			prPeerApRec = &prAdapter->rPeerApRec[i][j];

			if (UNEQUAL_MAC_ADDR(dst_peer->peer_mac_address,
					     prPeerApRec->mac_addr))
				continue;
			dst_peer->bssload.sta_count = prPeerApRec->sta_count;
			dst_peer->bssload.chan_util = prPeerApRec->chan_util;
		}
	}
}
#endif
#endif

int32_t mtk_cfg80211_inspect_mac_addr(char *pcMacAddr)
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

#if CFG_SUPPORT_STAINFO_LLS
uint8_t p2pFuncIsValidRate(struct STATS_LLS_RATE_STAT *rate_stats,
			   uint32_t ofdm_idx, uint32_t cck_idx)
{
	struct STATS_LLS_WIFI_RATE *rate = &rate_stats->rate;

	switch (rate->preamble) {
	case LLS_MODE_OFDM:
		if (rate->nss >= 1 ||
		    rate->bw >= STATS_LLS_MAX_OFDM_BW_NUM ||
		    ofdm_idx >= STATS_LLS_OFDM_NUM ||
		    rate->rateMcsIdx >= STATS_LLS_HT_NUM)
			goto invalid_rate;
		break;
	case LLS_MODE_CCK:
		if (rate->nss >= 1 ||
		    rate->bw >= STATS_LLS_MAX_CCK_BW_NUM ||
		    cck_idx >= STATS_LLS_CCK_NUM ||
		    rate->rateMcsIdx >= STATS_LLS_HT_NUM)
			goto invalid_rate;
		break;
	case LLS_MODE_HT:
		if (rate->nss >= 1 ||
		    rate->bw >= STATS_LLS_MAX_HT_BW_NUM ||
		    rate->rateMcsIdx >= STATS_LLS_HT_NUM)
			goto invalid_rate;
		break;
	case LLS_MODE_VHT:
		if (rate->nss >= STATS_LLS_MAX_NSS_NUM ||
		    rate->bw >= STATS_LLS_MAX_VHT_BW_NUM ||
		    rate->rateMcsIdx >= STATS_LLS_VHT_NUM)
			goto invalid_rate;
		break;
	case LLS_MODE_HE:
		if (rate->nss >= STATS_LLS_MAX_NSS_NUM ||
		    rate->bw >= STATS_LLS_MAX_HE_BW_NUM ||
		    rate->rateMcsIdx >= STATS_LLS_HE_NUM)
			goto invalid_rate;
		break;
	case LLS_MODE_EHT:
		if (rate->nss >= STATS_LLS_MAX_NSS_NUM ||
		    rate->bw >= STATS_LLS_MAX_EHT_BW_NUM ||
		    rate->rateMcsIdx >= STATS_LLS_EHT_NUM)
			goto invalid_rate;
		break;
	default:
		goto invalid_rate;
	}

	return TRUE;

invalid_rate:
	DBGLOG(REQ, ERROR, "BAD:preamble=%u nss=%u bw=%u mcs=%u ofdm=%u cck=%u\n",
		rate->preamble, rate->nss, rate->bw, rate->rateMcsIdx,
		ofdm_idx, cck_idx);

	return FALSE;
}

uint32_t p2pFuncReceivedMpduCount(struct STA_RECORD *sta_rec,
		struct STATS_LLS_RATE_STAT *rate_stats,
		uint32_t ofdm_idx, uint32_t cck_idx)
{
	struct STATS_LLS_WIFI_RATE *rate = &rate_stats->rate;
	uint32_t n = 0;
	uint32_t mcsIdx;

	if (!sta_rec)
		return 0;

	mcsIdx = rate->rateMcsIdx;
	if (rate->preamble == LLS_MODE_OFDM)
		n = sta_rec->u4RxMpduOFDM[rate->nss][rate->bw][ofdm_idx];
	else if (rate->preamble == LLS_MODE_CCK)
		n = sta_rec->u4RxMpduCCK[rate->nss][rate->bw][cck_idx];
	else if (rate->preamble == LLS_MODE_HT)
		n = sta_rec->u4RxMpduHT[rate->nss][rate->bw][mcsIdx];
	else if (rate->preamble == LLS_MODE_VHT)
		n = sta_rec->u4RxMpduVHT[rate->nss][rate->bw][mcsIdx];
	else if (rate->preamble == LLS_MODE_HE)
		n = sta_rec->u4RxMpduHE[rate->nss][rate->bw][mcsIdx];
	else if (rate->preamble == LLS_MODE_EHT)
		n = sta_rec->u4RxMpduEHT[rate->nss][rate->bw][mcsIdx];

	return n;
}


struct STA_RECORD *p2pFuncFindPeerStarec(struct ADAPTER *prAdapter,
					 struct STATS_LLS_PEER_INFO *peer_info)
{
	struct STA_RECORD *prStaRec;
	uint8_t pucIndex;
	uint8_t ucIdx;

	if (!wlanGetWlanIdxByAddress(prAdapter, peer_info->peer_mac_address,
				     &pucIndex))
		return NULL;

	for (ucIdx = 0; ucIdx < CFG_STA_REC_NUM; ucIdx++) {
		prStaRec = cnmGetStaRecByIndex(prAdapter, ucIdx);

		if (prStaRec && prStaRec->ucWlanIndex == pucIndex)
			break;
	}

	if (ucIdx == CFG_STA_REC_NUM)
		return NULL;

	return prStaRec;
}

uint32_t p2pFuncFillPeerInfo(uint8_t *dst,
			     uint32_t *num_peers, struct ADAPTER *prAdapter,
			     struct BSS_INFO *prBssInfo,
			     uint8_t *aucTargetMac)
{
	struct PEER_INFO_RATE_STAT *prPeer = prAdapter->prLinkStatsPeerInfo;
	struct STATS_LLS_PEER_INFO *dst_peer;
	struct STATS_LLS_PEER_INFO *src_peer;
	struct STATS_LLS_RATE_STAT *dst_rate;
	struct STATS_LLS_RATE_STAT *src_rate;
	struct STATS_LLS_RATE_STAT temp_state;
	const uint8_t aucZeroMacAddr[] = NULL_MAC_ADDR;
	struct STA_RECORD *sta_rec;
	struct WIFI_VAR *prWifiVar = &prAdapter->rWifiVar;
	uint32_t i;
	uint32_t j;
	uint8_t *orig = dst;
	int32_t ofdm_idx;
	int32_t cck_idx;

	*num_peers = 0;
	kalMemZero(prAdapter->rQueryStaInfo.u2TxRate,
		   sizeof(prAdapter->rQueryStaInfo.u2TxRate));
	prAdapter->rQueryStaInfo.u2TxPkts = 0;
	prAdapter->rQueryStaInfo.u2TxFailPkts = 0;
	prAdapter->rQueryStaInfo.u2TxRetryPkts = 0;
	kalMemZero(prAdapter->rQueryStaInfo.u2RxRate,
		   sizeof(prAdapter->rQueryStaInfo.u2RxRate));
	prAdapter->rQueryStaInfo.u2RxPkts = 0;
	prAdapter->rQueryStaInfo.u2RxFailPkts = 0;
	prAdapter->rQueryStaInfo.u2RxRetryPkts = 0;

	for (i = 0; i < CFG_STA_REC_NUM; i++, prPeer++) {
		src_peer = &prPeer->peer;
		if (src_peer->type >= STATS_LLS_WIFI_PEER_INVALID)
			continue;

		if (prWifiVar->fgLinkStatsDump)
			DBGLOG(REQ, INFO, "Peer=%u type=%u\n", i, src_peer->type);

		(*num_peers)++;
		dst_peer = (struct STATS_LLS_PEER_INFO *)dst;

		kalMemCopyFromIo(dst_peer, src_peer,
				sizeof(struct STATS_LLS_PEER_INFO));

		DBGLOG(REQ, WARN, "Peer MAC: " MACSTR "\n",
				MAC2STR(dst_peer->peer_mac_address));
		DBGLOG(REQ, WARN, "src_peer rate_num %u\n", src_peer->num_rate);
		sta_rec = p2pFuncFindPeerStarec(prAdapter, dst_peer);
		if (sta_rec == NULL) {
			DBGLOG(REQ, WARN, "MAC not found: " MACSTR "\n",
					MAC2STR(dst_peer->peer_mac_address));
			continue;
		}
		if (!EQUAL_MAC_ADDR(dst_peer->peer_mac_address,
			aucTargetMac) &&
			!EQUAL_MAC_ADDR(aucZeroMacAddr, aucTargetMac))
			continue;

		if (prBssInfo->ucBssIndex !=
			sta_rec->ucBssIndex)
			continue;

		if (src_peer->type == STATS_LLS_WIFI_PEER_AP) {
#if (CFG_EXT_VERSION > 2)
			_updateApRec(prAdapter, dst_peer);
#else
			struct STATS_LLS_PEER_AP_REC *prPeerApRec = NULL;

			for (j = 0, prPeerApRec = prAdapter->rPeerApRec;
					j < KAL_AIS_NUM; j++, prPeerApRec++) {
				if (UNEQUAL_MAC_ADDR(dst_peer->peer_mac_address,
						     prPeerApRec->mac_addr))
					continue;
				dst_peer->bssload.sta_count =
							prPeerApRec->sta_count;
				dst_peer->bssload.chan_util =
							prPeerApRec->chan_util;
			}
#endif
		}

		dst += sizeof(struct STATS_LLS_PEER_INFO);

		dst_peer->num_rate = 0;
		dst_rate = (struct STATS_LLS_RATE_STAT *)dst;
		src_rate = prPeer->rate;
		ofdm_idx = -1;
		cck_idx = -1;

		for (j = 0; j < STATS_LLS_RATE_NUM; j++, src_rate++) {
			if (unlikely(src_rate->rate.preamble == LLS_MODE_OFDM))
				ofdm_idx++;
			if (unlikely(src_rate->rate.preamble == LLS_MODE_CCK))
				cck_idx++;

			if (!p2pFuncIsValidRate(src_rate, ofdm_idx, cck_idx))
				continue;

			if (src_rate->rate.preamble < LLS_MODE_HT ||
			    src_rate->rate.preamble > LLS_MODE_EHT)
				continue;

			if (src_rate->tx_mpdu || src_rate->mpdu_lost ||
			    src_rate->retries ) {
				dst_peer->num_rate++;
				DBGLOG(REQ, WARN,
					"preamble=%u rateMcsIdx=%u tx_mpdu=%u mpdu_lost=%u retries=%u\n",
					src_rate->rate.preamble,
					src_rate->rate.rateMcsIdx,
					src_rate->tx_mpdu,
					src_rate->mpdu_lost,
					src_rate->retries);

				prAdapter->rQueryStaInfo.u2TxRate[src_rate->rate.rateMcsIdx] +=
					(src_rate->tx_mpdu + src_rate->retries);
				prAdapter->rQueryStaInfo.u2RxRate[src_rate->rate.rateMcsIdx] +=
					p2pFuncReceivedMpduCount(sta_rec, src_rate,
								 ofdm_idx >= 0 ? ofdm_idx : 0,
								 cck_idx >= 0 ? cck_idx : 0);
				DBGLOG(REQ, WARN, "tx_count[%u]=%u, rx_count[%u]=%u\n",
					src_rate->rate.rateMcsIdx,
					prAdapter->rQueryStaInfo.u2TxRate[src_rate->rate.rateMcsIdx],
					src_rate->rate.rateMcsIdx,
					prAdapter->rQueryStaInfo.u2RxRate[src_rate->rate.rateMcsIdx]);

				prAdapter->rQueryStaInfo.u2TxPkts +=
					(src_rate->tx_mpdu + src_rate->retries);
				prAdapter->rQueryStaInfo.u2TxFailPkts +=
					src_rate->mpdu_lost;
				prAdapter->rQueryStaInfo.u2TxRetryPkts +=
					src_rate->retries;
				prAdapter->rQueryStaInfo.u2RxPkts +=
					prAdapter->rQueryStaInfo.u2RxRate[src_rate->rate.rateMcsIdx];
				DBGLOG(REQ, WARN, "tx_pkts=%u tx_fails=%u tx_retries=%u rx_pkts=%u\n",
					prAdapter->rQueryStaInfo.u2TxPkts,
					prAdapter->rQueryStaInfo.u2TxFailPkts,
					prAdapter->rQueryStaInfo.u2TxRetryPkts,
					prAdapter->rQueryStaInfo.u2RxPkts);

				kalMemCopyFromIo(&temp_state, src_rate,
					sizeof(struct STATS_LLS_RATE_STAT));

				dst_rate++;
			}
		}
		dst += sizeof(struct STATS_LLS_RATE_STAT) * dst_peer->num_rate;
		DBGLOG(REQ, WARN, "peer[%u] contains %u rates\n",
				i, dst_peer->num_rate);

	}

	DBGLOG(REQ, TRACE, "advanced %lu bytes\n", (dst - orig));
	return dst - orig;
}

uint32_t p2pFuncFillIface(struct ADAPTER *prAdapter,
			  uint8_t *dst,
			  uint8_t ucBssIndex,
			  uint8_t *aucTargetMac)
{
	struct STATS_LLS_WIFI_IFACE_STAT *iface;
	uint8_t *orig = dst;
	struct BSS_INFO *prBssInfo = NULL;
	uint8_t iface_offset = ucBssIndex;

	if (prAdapter->ucLinkStatsBssNum == 1)
		iface_offset = 0;

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIndex);
	if (!prBssInfo)
		return 0;

	kalMemCopyFromIo(dst, &prAdapter->prLinkStatsIface[iface_offset],
			sizeof(struct STATS_LLS_WIFI_IFACE_STAT));
	iface = (struct STATS_LLS_WIFI_IFACE_STAT *)dst;
#if CFG_SUPPORT_LLS
	iface->ac[STATS_LLS_WIFI_AC_VO].rx_mpdu =
		prBssInfo->u4RxMpduAc[STATS_LLS_WIFI_AC_VO];
	iface->ac[STATS_LLS_WIFI_AC_VI].rx_mpdu =
		prBssInfo->u4RxMpduAc[STATS_LLS_WIFI_AC_VI];
	iface->ac[STATS_LLS_WIFI_AC_BE].rx_mpdu =
		prBssInfo->u4RxMpduAc[STATS_LLS_WIFI_AC_BE];
	iface->ac[STATS_LLS_WIFI_AC_BK].rx_mpdu =
		prBssInfo->u4RxMpduAc[STATS_LLS_WIFI_AC_BK];
#endif
	dst += sizeof(struct STATS_LLS_WIFI_IFACE_STAT);

	dst += p2pFuncFillPeerInfo(dst,
				   &iface->num_peers,
				   prAdapter,
				   prBssInfo,
				   aucTargetMac);

	DBGLOG(REQ, TRACE, "advanced %lu bytes, %u peers\n",
		dst - orig, iface->num_peers);

	return dst - orig;
}

/**
 * STATS_LLS_WIFI_RADIO_STAT[] <-- 2
 *     ...
 *     num_channels
 *     STATS_LLS_CHANNEL_STAT[] <-- up to 46 (2.4 + 5G; 6G will be more)
 */
uint32_t p2pFuncFillRadio(struct ADAPTER *prAdapter,
			  uint8_t *dst,
			  uint32_t num_radio)
{
	struct WIFI_RADIO_CHANNEL_STAT *prRadio;
	struct STATS_LLS_WIFI_RADIO_STAT *radio;
	struct STATS_LLS_CHANNEL_STAT *src_ch;
	struct STATS_LLS_CHANNEL_STAT *dst_ch;
	struct STATS_LLS_CHANNEL_STAT temp_ch;
	uint8_t *orig = dst;
	uint32_t i, j;
	struct BSS_INFO *prBssInfo = NULL;

	prRadio = prAdapter->prLinkStatsRadioInfo;
	prBssInfo = cnmGetSapBssInfo(prAdapter);
	if (!prBssInfo)
		return 0;

	for (i = 0; i < num_radio; i++, prRadio++) {
		kalMemCopyFromIo(dst, prRadio,
				sizeof(struct STATS_LLS_WIFI_RADIO_STAT));
		radio = (struct STATS_LLS_WIFI_RADIO_STAT *)dst;
		dst += sizeof(struct STATS_LLS_WIFI_RADIO_STAT);

		radio->num_channels = 0;
		src_ch = prRadio->channel;
		dst_ch = (struct STATS_LLS_CHANNEL_STAT *)dst;
		for (j = 0; j < STATS_LLS_CH_NUM; j++, src_ch++) {
			if (!src_ch->channel.center_freq ||
				(!src_ch->on_time && !src_ch->cca_busy_time))
				continue;
			radio->num_channels++;
			kalMemCopyFromIo(&temp_ch, src_ch, sizeof(*dst_ch));

			DBGLOG(REQ, WARN, "freq:%d, on_time:%u, busy_time:%u\n",
				temp_ch.channel.center_freq,
				temp_ch.on_time, src_ch->cca_busy_time);

			dst_ch++;
		}

		dst += sizeof(struct STATS_LLS_CHANNEL_STAT) *
			radio->num_channels;

		DBGLOG(REQ, TRACE, "radio[%u] contains %u channels\n",
				i, radio->num_channels);
	}

	DBGLOG(REQ, TRACE, "advanced %lu bytes\n", dst - orig);

	return dst - orig;
}
#endif

uint32_t wlanoidGetStaInfo(struct ADAPTER *prAdapter,
			void *pvSetBuffer,
			uint32_t u4SetBufferLen,
			uint32_t *pu4SetInfoLen)
{
	char separator[] = "\0";
	char cmd[] = "GETSTAINFO";
	char retryDefault[] = "Rx_Retry_Pkts=";
	char packetsDefault[] = "Rx_BcMc_Pkts=";
	char capDefault[] = "CAP=-1";
	char error[] = "Not in SAP";
	char error2[] = "No connection on SAP";
	struct BSS_INFO *prBssInfo;
	struct LINK *prClientList;
	struct STA_RECORD *prStaRec;
	uint16_t index = 0;
	uint8_t j = 0;
	uint32_t tempout;
	uint8_t ucVhtOpModeChannelWidth = 0;
	uint8_t ucVhtOpModeRxNss = 0;
	struct GLUE_INFO *prGlueInfo = prAdapter->prGlueInfo;
	struct net_device *pvDevHandler = NULL;

	prBssInfo = prAdapter->prBssInfoForQuery;

	if (prBssInfo == NULL) {
		index += kalSprintf(pvSetBuffer + index, "%s\0", error);
		*pu4SetInfoLen = index;
		DBGLOG(OID, WARN, "No hotspot is found\n");
		return WLAN_STATUS_SUCCESS;
	}
	prClientList = &prBssInfo->rStaRecOfClientList;
	prStaRec = &prAdapter->rSapLastStaRec;

	if (prAdapter->fgSapLastStaRecSet == 0) {
		index += kalSprintf(pvSetBuffer + index, "%s\0", error2);
		*pu4SetInfoLen = index;
		DBGLOG(OID, WARN, "prStaRec is null\n");
		return WLAN_STATUS_SUCCESS;
	}
	/* CMD */
	index += kalSprintf(pvSetBuffer + index, "%s ", cmd);

	/* remote Device Address MAC */
	index += kalSprintf(pvSetBuffer + index, "%x:%x:%x:%x:%x:%x ",
		prStaRec->aucMacAddr[0],
		prStaRec->aucMacAddr[1],
		prStaRec->aucMacAddr[2],
		prStaRec->aucMacAddr[3],
		prStaRec->aucMacAddr[4],
		prStaRec->aucMacAddr[5]);

	DBGLOG(OID, TRACE, "OUI =%x:%x:%x:%x:%x:%x\n",
		prStaRec->aucMacAddr[0],
		prStaRec->aucMacAddr[1],
		prStaRec->aucMacAddr[2],
		prStaRec->aucMacAddr[3],
		prStaRec->aucMacAddr[4],
		prStaRec->aucMacAddr[5]);

	/* Rx retry packets : */
	index += kalSprintf(pvSetBuffer + index, "%s", retryDefault);

	tempout = prAdapter->rQueryStaInfo.u4RxRetryPkts;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);
	/* Rx broadcast multicast packets : */
	index += kalSprintf(pvSetBuffer + index, "%s", packetsDefault);

	tempout =prAdapter->rQueryStaInfo.u4RxBcMcPkts;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	/* Capability */
	index += kalSprintf(pvSetBuffer + index, "%s ", capDefault);

	/* OUI */
	index += kalSprintf(pvSetBuffer + index, "%x:%x:%x ",
		prStaRec->aucMacAddr[0],
		prStaRec->aucMacAddr[1],
		prStaRec->aucMacAddr[2]);

	DBGLOG(OID, TRACE, "OUI =%x:%x:%x\n",
		prStaRec->aucMacAddr[0],
		prStaRec->aucMacAddr[1],
		prStaRec->aucMacAddr[2]);
	DBGLOG(OID, INFO, "output %s \n", (char *)pvSetBuffer);

	/* Channel */
	tempout = prBssInfo->ucPrimaryChannel;
	tempout = nicChannelNum2Freq(tempout, prBssInfo->eBand)/1000;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	DBGLOG(OID, TRACE, "Channel =%d\n", tempout);

	/* BW */
	ucVhtOpModeChannelWidth = (prStaRec->ucVhtOpMode &
					VHT_OP_MODE_CHANNEL_WIDTH);

	switch (ucVhtOpModeChannelWidth) {
	case VHT_OP_MODE_CHANNEL_WIDTH_20:
		tempout = 20;
		break;
	case VHT_OP_MODE_CHANNEL_WIDTH_40:
		tempout = 40;
		break;
	case VHT_OP_MODE_CHANNEL_WIDTH_80:
		tempout = 80;
		break;
	case VHT_OP_MODE_CHANNEL_WIDTH_160_80P80:
		tempout = 160;
		break;
	}
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	DBGLOG(OID, TRACE, "BW =%d\n", tempout);

	/* RSSI */
	tempout = prAdapter->rQueryStaInfo.rRssi;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	DBGLOG(OID, TRACE, "RSSI =%d\n", tempout);

	/* Data rate */

	tempout = prGlueInfo
		->u4TxLinkSpeedCache[prBssInfo->ucBssIndex]/2;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	DBGLOG(OID, TRACE, "Data rate =%d\n", tempout);

	/* 802.11 mode */
	tempout = 0;
	if (prStaRec->u4PhyTypeSet & PHY_TYPE_SET_802_11BG ||
		prStaRec->u4PhyTypeSet & PHY_TYPE_SET_802_11ABG ||
		prStaRec->u4PhyTypeSet & PHY_TYPE_SET_802_11ABGN) {
		tempout |= BIT(0);
	}
	if (prStaRec->u4PhyTypeSet & PHY_TYPE_SET_802_11AC)
		tempout |= BIT(1);
	if (prStaRec->u4PhyTypeSet & PHY_TYPE_SET_802_11AX)
		tempout |= BIT(2);
	if (prStaRec->u4PhyTypeSet & PHY_TYPE_SET_802_11BE)
		tempout |= BIT(4);

	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	/* Antenna mode */
	ucVhtOpModeRxNss = (prStaRec->ucVhtOpMode & VHT_OP_MODE_RX_NSS) >>
		VHT_OP_MODE_RX_NSS_OFFSET;
	tempout = ucVhtOpModeRxNss + 1;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	/* MU-MIMO : return 0 */
	tempout = 0;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	/* WFA reason */
	tempout = prBssInfo->u2DeauthReason;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	DBGLOG(OID, INFO, "WFA reason =%d\n", tempout);

	/* Supported band */
	switch (prBssInfo->eBand) {
	case BAND_2G4:
		tempout = 0;
		break;
	case BAND_5G:
		tempout = 1;
		break;
#if (CFG_SUPPORT_WIFI_6G == 1)
	case BAND_6G:
		tempout = 2;
		break;
#endif
	default:
		tempout = 0;
		break;
	}
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	/* ARSSI */
	tempout = prAdapter->rQueryStaInfo.rRssi;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	DBGLOG(OID, TRACE, "ARSSI =%d\n", tempout);

	/* tx rate*/
	for (j = (MAX_STA_INFO_MCS_NUM/2);	j > 0; j--) {
		tempout = prAdapter->rQueryStaInfo.u2TxRate[j-1] +
			prAdapter->rQueryStaInfo.u2TxRate[j-1 +
				(MAX_STA_INFO_MCS_NUM/2)];
		if (j == 1)
			index += kalSprintf(pvSetBuffer + index, "%d=%d ",j-1, tempout);
		else
			index += kalSprintf(pvSetBuffer + index, "%d=%d,",j-1, tempout);
	}

	pvDevHandler =
		wlanGetNetDev(prGlueInfo, prBssInfo->ucBssIndex);
	if (!pvDevHandler) {
		DBGLOG(QM, WARN, "pvDevHandler NULL\n");
		return WLAN_STATUS_SUCCESS;
	}
	/* tx packet*/
	tempout = pvDevHandler->stats.tx_packets;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	DBGLOG(OID, TRACE, "tx packet =%d\n", tempout);

	/* tx failure*/
	tempout = prAdapter->rQueryStaInfo.u2TxFailPkts;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	DBGLOG(OID, TRACE, "tx FailPkts =%d\n", tempout);

	/* tx retry*/
	tempout = prAdapter->rQueryStaInfo.u2TxRetryPkts;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	DBGLOG(OID, TRACE, "tx RetryPkts =%d\n", tempout);

	for (j = (MAX_STA_INFO_MCS_NUM/2);	j > 0; j--) {
		tempout = prAdapter->rQueryStaInfo.u2RxRate[j-1] +
			prAdapter->rQueryStaInfo.u2RxRate[j-1 +
				(MAX_STA_INFO_MCS_NUM/2)];
		if (j == 1)
			index += kalSprintf(pvSetBuffer + index, "%d=%d ",j-1, tempout);
		else
			index += kalSprintf(pvSetBuffer + index, "%d=%d,",j-1, tempout);
	}

	/* rx packet*/
	tempout = pvDevHandler->stats.rx_packets;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	DBGLOG(OID, TRACE, "rx packet =%d\n", tempout);

	/* rx failure*/
	tempout = prAdapter->rQueryStaInfo.u2RxFailPkts;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	DBGLOG(OID, TRACE, "rx FailPkts =%d\n", tempout);

	/* rx retry*/
	tempout = prAdapter->rQueryStaInfo.u2RxRetryPkts;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	DBGLOG(OID, TRACE, "rx RetryPkts =%d\n", tempout);

	kalMemCopy(pvSetBuffer + index, separator, 1);
	index++;
	*pu4SetInfoLen = index;

	DBGLOG(OID, INFO, "index=%d\n", index);
	DBGLOG(OID, INFO, "output %s \n", (char *)pvSetBuffer);
	return WLAN_STATUS_SUCCESS;
}

static uint32_t __get_sta_trx_info_query_bss(struct ADAPTER *prAdapter,
					     void *pvSetBuffer,
					     uint32_t u4SetBufferLen,
					     uint32_t *pu4SetInfoLen)
{
	struct PARAM_GET_STA_TRX_INFO *prParam =
		(struct PARAM_GET_STA_TRX_INFO *)pvSetBuffer;
	struct BSS_INFO *prBssInfo;
	struct STA_RECORD *prStaRec;
	struct LINK *prClientList;
	const uint8_t aucZeroMacAddr[] = NULL_MAC_ADDR;

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, prParam->ucBssidx);
	if (!prBssInfo) {
		DBGLOG(REQ, ERROR, "Null bss by idx(%u)\n",
			prParam->ucBssidx);
		return WLAN_STATUS_INVALID_DATA;
	}

	prParam->u4BssPhyTypeSet = prBssInfo->u4PhyTypeSet;

	prClientList = &prBssInfo->rStaRecOfClientList;
	if (EQUAL_MAC_ADDR(aucZeroMacAddr, prParam->aucTargetMac)) {
		LINK_FOR_EACH_ENTRY(prStaRec, prClientList, rLinkEntry,
				struct STA_RECORD) {
			COPY_MAC_ADDR(prParam->rInfo.aucMacAddr,
				prStaRec->aucMacAddr);
			prParam->ucQueryCount++;
		}

		return WLAN_STATUS_SUCCESS;
	} else {
		LINK_FOR_EACH_ENTRY(prStaRec, prClientList, rLinkEntry,
				    struct STA_RECORD) {
			if (UNEQUAL_MAC_ADDR(prParam->aucTargetMac,
					     prStaRec->aucMacAddr))
				continue;
			COPY_MAC_ADDR(prParam->rInfo.aucMacAddr,
				prStaRec->aucMacAddr);
			prParam->rInfo.ucWlanIndex =
				prStaRec->ucWlanIndex;
			prParam->ucQueryCount++;
			return WLAN_STATUS_SUCCESS;
		}

		DBGLOG(REQ, ERROR, "Invalid mac addr"MACSTR" by bss(%u)\n",
			MAC2STR(prParam->aucTargetMac),
			prParam->ucBssidx);
		return WLAN_STATUS_FAILURE;
	}
}

static uint32_t __get_sta_trx_info_query_stats(struct ADAPTER *prAdapter,
					       struct PARAM_GET_STA_TRX_INFO *prParam)
{
	uint32_t u4Status = WLAN_STATUS_SUCCESS;
	struct PARAM_LINK_SPEED_EX rLinkSpeed;
	uint32_t u4Rate = 0;
	uint32_t u4BufLen = 0;

	kalMemSet(&rLinkSpeed, 0, sizeof(rLinkSpeed));
	kalIoctlByBssIdx(prAdapter->prGlueInfo,
		wlanoidQueryLinkSpeed, &rLinkSpeed,
		sizeof(rLinkSpeed), &u4BufLen, prParam->ucBssidx);
	u4Rate = rLinkSpeed.rLq[prParam->ucBssidx].u2TxLinkSpeed;
	prParam->rInfo.u4DataRate = u4Rate / 10000;

#if CFG_SUPPORT_STAINFO_LLS
	do {
		union {
			struct CMD_GET_STATS_LLS cmd;
#ifdef CFG_SUPPORT_UNIFIED_COMMAND
			struct UNI_EVENT_LINK_LAYER_STATS rtlv;
#else
			struct EVENT_STATS_LLS_DATA data;
#endif
		} query = {0};

		uint8_t *buf, *ptr;
		uint32_t u4QueryBufLen = sizeof(query);
		uint32_t u4QueryInfoLen = sizeof(query.cmd);

		if (!prAdapter->pucLinkStatsSrcBufAddr) {
			DBGLOG(REQ, ERROR, "EMI mapping not done");
			u4Status = WLAN_STATUS_FAILURE;
			break;
		}

#if (CFG_EXT_VERSION >= 2)
		buf = (uint8_t *)&prAdapter->rLinkStatsDestBuffer;
		kalMemZero(buf, sizeof(prAdapter->rLinkStatsDestBuffer));
#else
		buf = (uint8_t *)&prAdapter->rSapLinkStatsDestBuffer;
		kalMemZero(buf, sizeof(prAdapter->rSapLinkStatsDestBuffer));
#endif
		query.cmd.u4Tag = STATS_LLS_TAG_LLS_DATA;
		if (kalIoctlByBssIdx(prAdapter->prGlueInfo, wlanQueryLinkStats,
			     &query, u4QueryBufLen,
			     &u4QueryInfoLen,
			     prParam->ucBssidx) != WLAN_STATUS_SUCCESS) {
			DBGLOG(REQ, WARN, "wlanQueryLinkStats failed\n");
			u4Status = WLAN_STATUS_FAILURE;
			break;
		} else if (
#ifdef CFG_SUPPORT_UNIFIED_COMMAND
			u4QueryInfoLen !=
				sizeof(struct UNI_EVENT_LINK_LAYER_STATS) ||
			query.rtlv.u2Tag !=
				UNI_EVENT_STATISTICS_TAG_LINK_LAYER_STATS ||
			query.rtlv.u2Length !=
				sizeof(struct UNI_EVENT_LINK_LAYER_STATS) ||
			query.rtlv.data.eUpdateStatus !=
				STATS_LLS_UPDATE_STATUS_SUCCESS
#else
			u4QueryInfoLen !=
				sizeof(struct EVENT_STATS_LLS_DATA) ||
			query.data.eUpdateStatus !=
				STATS_LLS_UPDATE_STATUS_SUCCESS
#endif
		) {
			enum ENUM_STATS_LLS_UPDATE_STATUS eUpdateStatus;
#ifdef CFG_SUPPORT_UNIFIED_COMMAND
			eUpdateStatus = query.rtlv.data.eUpdateStatus;
#else
			eUpdateStatus = query.data.eUpdateStatus;
#endif
			DBGLOG(REQ, WARN, "kalIoctl=%x, %u bytes, status=%u",
				   u4Status, u4QueryInfoLen, eUpdateStatus);
			u4Status = WLAN_STATUS_FAILURE;
			break;
		}
		ptr = buf;
		ptr += p2pFuncFillIface(prAdapter, ptr,
			prParam->ucBssidx,
			prParam->aucTargetMac);
	} while (0);
#endif

	return u4Status;
}

static uint32_t __get_sta_trx_info_collect_stats(struct ADAPTER *prAdapter,
						 void *pvSetBuffer,
						 uint32_t u4SetBufferLen,
						 uint32_t *pu4SetInfoLen)
{
	struct PARAM_GET_STA_TRX_INFO *prParam =
		(struct PARAM_GET_STA_TRX_INFO *)pvSetBuffer;
	struct BSS_INFO *prBssInfo;
	struct STA_RECORD *prStaRec;
	struct PARAM_GET_STA_TRX_INFO_RESULT *prInfo;
	struct net_device *prNetDev;

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, prParam->ucBssidx);
	if (!prBssInfo) {
		DBGLOG(REQ, ERROR, "Null bss by idx(%u)\n",
			prParam->ucBssidx);
		return WLAN_STATUS_INVALID_DATA;
	}

	prNetDev = wlanGetNetDev(prAdapter->prGlueInfo, prParam->ucBssidx);
	if (!prNetDev) {
		DBGLOG(REQ, ERROR, "Null netdev by idx(%u)\n",
			prParam->ucBssidx);
		return WLAN_STATUS_INVALID_DATA;
	}


	prInfo = &prParam->rInfo;
	prStaRec =
		cnmGetStaRecByAddress(prAdapter,
				      prParam->ucBssidx,
				      prInfo->aucMacAddr);
	if (!prStaRec) {
		DBGLOG(REQ, ERROR, "Null sta by mac"MACSTR"\n",
			MAC2STR(prInfo->aucMacAddr));
		return WLAN_STATUS_INVALID_DATA;
	}
	prInfo->u4RxRetryPkts = prStaRec->u4RxRetryCnt;
	prInfo->u4RxBMCPkts = prStaRec->u4RxBmcCnt;
	prInfo->u2CapInfo = prStaRec->u2CapInfo;
	kalMemCopy(prInfo->aucOui, prStaRec->aucMacAddr,
		   sizeof(prInfo->aucOui));
	prInfo->u4Freq =
		nicChannelNum2Freq(prBssInfo->ucPrimaryChannel,
				   prBssInfo->eBand) / 1000;
	switch ((prStaRec->ucVhtOpMode)) {
	case VHT_OP_MODE_CHANNEL_WIDTH_20:
		prInfo->ucBandwidth = 20;
		break;
	case VHT_OP_MODE_CHANNEL_WIDTH_40:
		prInfo->ucBandwidth = 40;
		break;
	case VHT_OP_MODE_CHANNEL_WIDTH_80:
		prInfo->ucBandwidth = 80;
		break;
	case VHT_OP_MODE_CHANNEL_WIDTH_160_80P80:
		prInfo->ucBandwidth = 160;
		break;
	default:
		prInfo->ucBandwidth = 20;
		break;
	}

	if (prStaRec->u4PhyTypeSet & PHY_TYPE_SET_802_11BG ||
	    prStaRec->u4PhyTypeSet & PHY_TYPE_SET_802_11ABG ||
	    prStaRec->u4PhyTypeSet & PHY_TYPE_SET_802_11ABGN) {
		prInfo->u4Mode |= BIT(0);
	}
	if (prStaRec->u4PhyTypeSet & PHY_TYPE_SET_802_11AC)
		prInfo->u4Mode |= BIT(1);
	if (prStaRec->u4PhyTypeSet & PHY_TYPE_SET_802_11AX)
		prInfo->u4Mode |= BIT(2);
	if (prStaRec->u4PhyTypeSet & PHY_TYPE_SET_802_11BE)
		prInfo->u4Mode |= BIT(4);
	prInfo->ucAntenna = ((prStaRec->ucVhtOpMode & VHT_OP_MODE_RX_NSS) >>
			      VHT_OP_MODE_RX_NSS_OFFSET) + 1;
	prInfo->u4MuMimo = 0;
	prInfo->u2DeauthReason = prBssInfo->u2DeauthReason;
	prInfo->ucSupportedBands = prStaRec->ucSupportedBand;
	prInfo->i4AvgRssi = prAdapter->rQueryStaInfo.rRssi;
	kalMemCopy(prInfo->u4TxPktsPerRate,
		   prAdapter->rQueryStaInfo.u2TxRate,
		   sizeof(prInfo->u4TxPktsPerRate));
	prInfo->u4TxPkts = prNetDev->stats.tx_packets;
	prInfo->u4TxFails = prAdapter->rQueryStaInfo.u2TxFailPkts;
	prInfo->u4TxPktsRetried =
		prAdapter->rQueryStaInfo.u2TxRetryPkts;
	kalMemCopy(prInfo->u4RxPktsPerRate,
		   prAdapter->rQueryStaInfo.u2RxRate,
		   sizeof(prInfo->u4RxPktsPerRate));
	prInfo->u4RxPkts = prNetDev->stats.rx_packets;
	prInfo->u4RxFails = prAdapter->rQueryStaInfo.u2RxFailPkts;
	prInfo->u4RxPktsRetried =
		prAdapter->rQueryStaInfo.u2RxRetryPkts;


	return WLAN_STATUS_SUCCESS;
}

static int32_t __get_sta_trx_info_str(struct PARAM_GET_STA_TRX_INFO *prParam,
				      uint8_t ucMaxRateIdx, uint8_t *prRespBuf,
				      uint32_t u4RespBufSz)
{
#define PREFIX			"GETSTAINFO"
#define ALL_CLIENTS		"ALL"
#define RX_RETRY_PKTS		"Rx_Retry_Pkts"
#define RX_BMC_PKTS		"Rx_BcMc_Pkts"
#define CAP			"CAP"
#define ERROR_NOT_SAP_BSS	"Not in SAP"
#define ERROR_NO_SAP_CLIENTS	"No connection on SAP"

	struct PARAM_GET_STA_TRX_INFO_RESULT *prInfo;
	uint32_t u4RxRetryPkts = 0, u4RxBMCPkts = 0;
	uint32_t u4TxPkts = 0, u4TxFails = 0, u4TxPktsRetried = 0;
	uint32_t u4RxPkts = 0, u4RxFails = 0, u4RxPktsRetried = 0;
	int32_t i4Written = 0;
	const uint8_t aucZeroMacAddr[] = NULL_MAC_ADDR;
	uint8_t i = 0;

	if (!prParam || !prRespBuf || !u4RespBufSz)
		return -1;

	prInfo = &prParam->rInfo;

	/* prefix */
	i4Written += kalSnprintf(prRespBuf + i4Written,
				 u4RespBufSz - i4Written,
				"%s ", PREFIX);
	/* mac */
	if (EQUAL_MAC_ADDR(aucZeroMacAddr, prParam->aucTargetMac))
		i4Written += kalSnprintf(prRespBuf + i4Written,
					 u4RespBufSz - i4Written,
					 "%s ", ALL_CLIENTS);
	else
		i4Written += kalSnprintf(prRespBuf + i4Written,
					 u4RespBufSz - i4Written,
					 "%x:%x:%x:%x:%x:%x ",
					 prInfo->aucMacAddr[0],
					 prInfo->aucMacAddr[1],
					 prInfo->aucMacAddr[2],
					 prInfo->aucMacAddr[3],
					 prInfo->aucMacAddr[4],
					 prInfo->aucMacAddr[5]);
	/* rx_retry_pkts, rx_bmc_pkts */
	u4RxRetryPkts += prParam->rInfo.u4RxRetryPkts;
	u4RxBMCPkts += prParam->rInfo.u4RxBMCPkts;

	i4Written += kalSnprintf(prRespBuf + i4Written,
				 u4RespBufSz - i4Written,
				 "%s=%d %s=%d ",
				 RX_RETRY_PKTS, u4RxRetryPkts,
				 RX_BMC_PKTS, u4RxBMCPkts);
	if (UNEQUAL_MAC_ADDR(aucZeroMacAddr, prParam->aucTargetMac))
		/* cap, oui, frequency, bandwidth, rssi, data_rate, 11_mode, antenna, mu_mimo, reason, supported_band, avg_rssi */
		i4Written += kalSnprintf(prRespBuf + i4Written,
					 u4RespBufSz - i4Written,
					 "%s=%04x %x:%x:%x %d %d %d %d %d %d %d %d %d %d ",
					 CAP, prInfo->u2CapInfo,
					 prInfo->aucMacAddr[0],
					 prInfo->aucMacAddr[1],
					 prInfo->aucMacAddr[2],
					 prInfo->u4Freq,
					 prInfo->ucBandwidth,
					 prInfo->i4Rssi,
					 prInfo->u4DataRate,
					 prInfo->u4Mode,
					 prInfo->ucAntenna,
					 prInfo->u4MuMimo,
					 prInfo->u2DeauthReason,
					 prInfo->ucSupportedBands,
					 prInfo->i4AvgRssi);
	else
		/* cap, oui, frequency, bandwidth, rssi, data_rate, 11_mode, antenna, mu_mimo, reason, supported_band, avg_rssi */
		i4Written += kalSnprintf(prRespBuf + i4Written,
					 u4RespBufSz - i4Written,
					 "%s=-1 -1 -1 -1 -1 -1 -1 -1 -1 -1 -1 -1 ",
					 CAP);
	/* tx_rate */
	for (i = (MAX_STA_INFO_MCS_NUM / 2); i > 0; i--) {
		uint32_t u4Pkts = 0;

		if ((i - 1) > ucMaxRateIdx)
			continue;

		u4Pkts += prParam->rInfo.u4TxPktsPerRate[i - 1] +
			prParam->rInfo.u4TxPktsPerRate[
			(i - 1 + (MAX_STA_INFO_MCS_NUM / 2))];

		i4Written += kalSnprintf(prRespBuf + i4Written,
					 u4RespBufSz - i4Written,
					 "%d=%d%s",
					 (i - 1),
					 u4Pkts,
					 (i == 1) ? " " : ",");
	}
	/* tx_pkts, tx_fails, tx_pkts_retried */
	u4TxPkts += prParam->rInfo.u4TxPkts;
	u4TxFails += prParam->rInfo.u4TxFails;
	u4TxPktsRetried += prParam->rInfo.u4TxPktsRetried;
	i4Written += kalSnprintf(prRespBuf + i4Written,
				 u4RespBufSz - i4Written,
				 "%d %d %d ",
				 u4TxPkts,
				 u4TxFails,
				 u4TxPktsRetried);
	/* rx_rate */
	for (i = (MAX_STA_INFO_MCS_NUM / 2); i > 0; i--) {
		uint16_t u4Pkts = 0;

		if ((i - 1) > ucMaxRateIdx)
			continue;

		u4Pkts += prParam->rInfo.u4RxPktsPerRate[i - 1] +
			prParam->rInfo.u4RxPktsPerRate[
			(i - 1 + (MAX_STA_INFO_MCS_NUM / 2))];

		i4Written += kalSnprintf(prRespBuf + i4Written,
					 u4RespBufSz - i4Written,
					 "%d=%d%s",
					 (i - 1),
					 u4Pkts,
					 (i == 1) ? " " : ",");
	}
	/* rx_pkts, rx_fails, rx_pkts_retried */
	u4RxPkts += prParam->rInfo.u4RxPkts;
	u4RxFails += prParam->rInfo.u4RxFails;
	u4RxPktsRetried += prParam->rInfo.u4RxPktsRetried;

	i4Written += kalSnprintf(prRespBuf + i4Written,
				 u4RespBufSz - i4Written,
				 "%d %d %d",
				 u4RxPkts,
				 u4RxFails,
				 u4RxPktsRetried);

	return i4Written;
}

int __priv_driver_get_sta_trx_info(struct net_device *prNetDev,
				   char *pcCommand, int i4TotalLen, u_int8_t fgReply)
{
#define RESP_BUFFER_SZ		1024

	struct NETDEV_PRIVATE_GLUE_INFO *prNetDevPriv;
	struct GLUE_INFO *prGlueInfo;
	struct ADAPTER *prAdapter;
	struct PARAM_GET_STA_TRX_INFO *prParam = NULL;
	uint32_t u4Status = WLAN_STATUS_SUCCESS, u4SetInfoLen = 0;
	int32_t i4BytesWritten = -1, i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint8_t ucMaxRateIdx = 7;
	struct CHIP_DBG_OPS *prChipDbg = NULL;
	int32_t i4Rssi0= 0, i4Rssi1 = 0, i4RssiR;
	const uint8_t aucZeroMacAddr[] = NULL_MAC_ADDR;

	DBGLOG(REQ, INFO, "command is [%d] [%s] [%d]\n",
		i4TotalLen, pcCommand, fgReply);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE) {
		DBGLOG(REQ, ERROR, "GLUE_CHK_PR2 failed\n");
		u4Status = WLAN_STATUS_INVALID_DATA;
		goto exit;
	} else if (prNetDev->ieee80211_ptr->iftype != NL80211_IFTYPE_AP) {
		DBGLOG(REQ, ERROR, "unexpected type %d\n",
			prNetDev->ieee80211_ptr->iftype);
		u4Status = WLAN_STATUS_NOT_SUPPORTED;
		goto exit;
	}

	prNetDevPriv = (struct NETDEV_PRIVATE_GLUE_INFO *)
		netdev_priv(prNetDev);
	prGlueInfo = prNetDevPriv->prGlueInfo;
	if (!prGlueInfo || prGlueInfo->u4ReadyFlag == 0) {
		DBGLOG(REQ, WARN, "driver is not ready.\n");
		u4Status = WLAN_STATUS_NOT_ACCEPTED;
		goto exit;
	}

	prAdapter = prGlueInfo->prAdapter;
	if (!prAdapter) {
		DBGLOG(REQ, WARN, "Adapter is not ready.\n");
		u4Status = WLAN_STATUS_NOT_ACCEPTED;
		goto exit;
	}

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	prParam = (struct PARAM_GET_STA_TRX_INFO *)
		kalMemAlloc(sizeof(*prParam), VIR_MEM_TYPE);
	if (!prParam) {
		DBGLOG(REQ, WARN, "Alloc prParam (%zu) failed.\n",
			sizeof(*prParam));
		u4Status = WLAN_STATUS_RESOURCES;
		goto exit;
	}

	kalMemZero(prParam, sizeof(*prParam));
	prParam->ucBssidx = prNetDevPriv->ucBssIdx;
	prParam->prRespBuf = kalMemAlloc(RESP_BUFFER_SZ, VIR_MEM_TYPE);
	if (!prParam->prRespBuf) {
		DBGLOG(REQ, WARN, "Alloc resp buffer (%u) failed.\n",
			RESP_BUFFER_SZ);
		u4Status = WLAN_STATUS_RESOURCES;
		goto exit;
	}
	prParam->u4RespBufSz = RESP_BUFFER_SZ;
	if (kalStrnCmp(apcArgv[1], "ALL", 3) == 0) {
		/* do nothing */
	} else if (wlanHwAddrToBin(apcArgv[1], prParam->aucTargetMac) < 0) {
		DBGLOG(REQ, ERROR, "Invalid mac.\n");
		u4Status = WLAN_STATUS_INVALID_DATA;
		goto exit;
	}

	if (kalIoctl(prGlueInfo, __get_sta_trx_info_query_bss, prParam,
		     sizeof(*prParam), &u4SetInfoLen) != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR,
			"__get_sta_trx_info_query_bss failed.\n");
		u4Status = WLAN_STATUS_FAILURE;
		goto exit;
	} else if (prParam->ucQueryCount == 0) {
		DBGLOG(INIT, WARN, "No clients.\n");
		u4Status = WLAN_STATUS_NOT_SUPPORTED;
		goto exit;
	}

	prChipDbg = prAdapter->chip_info->prDebugOps;
	if (prChipDbg && prChipDbg->get_rssi_from_wtbl &&
		!EQUAL_MAC_ADDR(aucZeroMacAddr,
			prParam->aucTargetMac)) {
		prChipDbg->get_rssi_from_wtbl(prAdapter,
		prParam->rInfo.ucWlanIndex, &i4Rssi0, &i4Rssi1,
		&i4RssiR, &i4RssiR);
		DBGLOG(REQ, ERROR, "i4Rssi0: %d and i4Rssi0: %d",
				i4Rssi0, i4Rssi1);
		prParam->rInfo.i4Rssi = (i4Rssi0 + i4Rssi1 ) / 2;
		prParam->rInfo.i4AvgRssi = i4RssiR;
	}

	if (__get_sta_trx_info_query_stats(prAdapter, prParam) !=
	    WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR,
			"__get_sta_trx_info_query_stats failed.\n");
		u4Status = WLAN_STATUS_FAILURE;
		goto exit;
	}

	if (kalIoctl(prGlueInfo, __get_sta_trx_info_collect_stats, prParam,
		     sizeof(*prParam), &u4SetInfoLen) != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR,
			"__get_sta_trx_info_collect_stats failed.\n");
		u4Status = WLAN_STATUS_FAILURE;
		goto exit;
	}

	if (prParam->u4BssPhyTypeSet & PHY_TYPE_SET_802_11AC)
		ucMaxRateIdx = 9;
#if (CFG_SUPPORT_802_11AX == 1)
	else if (prParam->u4BssPhyTypeSet & PHY_TYPE_SET_802_11AX)
		ucMaxRateIdx = 11;
#endif /* CFG_SUPPORT_802_11AX */
#if (CFG_SUPPORT_802_11BE == 1)
	else if (prParam->u4BssPhyTypeSet & PHY_TYPE_SET_802_11BE)
		ucMaxRateIdx = 13;
#endif /* CFG_SUPPORT_802_11BE */

	i4BytesWritten =
		__get_sta_trx_info_str(prParam, ucMaxRateIdx,
				       prParam->prRespBuf,
				       prParam->u4RespBufSz);
	if (i4BytesWritten < 0){
		DBGLOG(REQ, ERROR, "__get_sta_trx_info_str failed.\n");
		u4Status = WLAN_STATUS_FAILURE;
		goto exit;
	}

	u4Status = WLAN_STATUS_SUCCESS;

exit:
	if (u4Status == WLAN_STATUS_SUCCESS) {
		if (fgReply)
			mtk_cfg80211_process_str_cmd_reply(
				prNetDev->ieee80211_ptr->wiphy,
				prParam->prRespBuf,
				i4BytesWritten + 1);

		kalSnprintf(pcCommand, i4BytesWritten, "%s", prParam->prRespBuf);
		DBGLOG(REQ, INFO, "output=[%d] [%s]\n", i4BytesWritten, pcCommand);
	} else {
		DBGLOG(REQ, ERROR, "status=0x%x\n", u4Status);
	}

	if (prParam) {
		if (prParam->prRespBuf && prParam->u4RespBufSz)
			kalMemFree(prParam->prRespBuf,
				   VIR_MEM_TYPE,
				   prParam->u4RespBufSz);

		kalMemFree(prParam, VIR_MEM_TYPE, sizeof(*prParam));
	}
	return i4BytesWritten;
}

int priv_driver_get_sta_trx_info(struct net_device *prNetDev,
				 char *pcCommand, int i4TotalLen)
{
	return __priv_driver_get_sta_trx_info(prNetDev, pcCommand, i4TotalLen,
					      FALSE);
}

#endif

uint32_t wlanoidGetBssInfo(struct ADAPTER *prAdapter,
			void *pvSetBuffer,
			uint32_t u4SetBufferLen,
			uint32_t *pu4SetInfoLen)
{
	char separator[] = "\0";
	struct BSS_INFO *prBssInfo;
	uint8_t index = 0;
	uint32_t tempout;
	struct GLUE_INFO *prGlueInfo = prAdapter->prGlueInfo;
	struct BSS_DESC *prBssDesc;
	struct STA_RECORD *prStaRec;
	struct AIS_FSM_INFO *prAisFsmInfo;
	struct AIS_EXT_INFO *prAisExtInfo;
	/* STA only */
	uint8_t ucBssIndex = 0;
	u_int32_t ucConnectedBandwidth = 0;

#ifndef AUTH_ALGORITHM_NUM_FAST_BSS_TRANSITION
#define AUTH_ALGORITHM_NUM_FAST_BSS_TRANSITION 	2
#endif
#ifndef AUTH_TYPE_FAST_BSS_TRANSITION
#define AUTH_TYPE_FAST_BSS_TRANSITION \
	BIT(AUTH_ALGORITHM_NUM_FAST_BSS_TRANSITION)
#endif

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIndex);
	prBssDesc = aisGetTargetBssDesc(prAdapter, ucBssIndex);
	prStaRec = aisGetStaRecOfAP(prAdapter, ucBssIndex);
	prAisFsmInfo = aisGetAisFsmInfo(prAdapter, ucBssIndex);
	prAisExtInfo = aisGetAisExtInfo(prAdapter, ucBssIndex);

	if (!prBssInfo || !prBssDesc || !prStaRec) {
		index += kalSprintf(pvSetBuffer + index, "%02x:%02x:%02x ",
			prAisExtInfo->rBssInfoBackup.OUI[0],
			prAisExtInfo->rBssInfoBackup.OUI[1],
			prAisExtInfo->rBssInfoBackup.OUI[2]);
		index += kalSprintf(pvSetBuffer + index, "%d ",
			prAisExtInfo->rBssInfoBackup.channel_freq);
		index += kalSprintf(pvSetBuffer + index, "%d ",
			prAisExtInfo->rBssInfoBackup.channel_bw);
		index += kalSprintf(pvSetBuffer + index, "%d ",
			prAisExtInfo->rBssInfoBackup.rssi);
		index += kalSprintf(pvSetBuffer + index, "%d ",
			prAisExtInfo->rBssInfoBackup.datarate);
		index += kalSprintf(pvSetBuffer + index, "%d ",
			prAisExtInfo->rBssInfoBackup.phy_mode);
		index += kalSprintf(pvSetBuffer + index, "%d ",
			prAisExtInfo->rBssInfoBackup.ant_mode);
		index += kalSprintf(pvSetBuffer + index, "%d ", 0);
		index += kalSprintf(pvSetBuffer + index, "%d ", 0);
		index += kalSprintf(pvSetBuffer + index, "%d ", 0);
		index += kalSprintf(pvSetBuffer + index, "%d ", 0);
		index += kalSprintf(pvSetBuffer + index, "%d ",
			prAisExtInfo->rBssInfoBackup.AKM);
		index += kalSprintf(pvSetBuffer + index, "%d ",
			prAisExtInfo->rBssInfoBackup.Roaming_count);
		index += kalSprintf(pvSetBuffer + index, "%d ",
			prAisExtInfo->rBssInfoBackup.KV);
		index += kalSprintf(pvSetBuffer + index, "%d",
			prAisExtInfo->rBssInfoBackup.KVIE);
		kalMemCopy(pvSetBuffer + index, separator, 1);
		index++;
		*pu4SetInfoLen = index;

		return WLAN_STATUS_SUCCESS;
	}

	/* OUI */
	index += kalSprintf(pvSetBuffer + index, "%02x:%02x:%02x ",
		prBssInfo->aucBSSID[0],
		prBssInfo->aucBSSID[1],
		prBssInfo->aucBSSID[2]);

	DBGLOG(OID, TRACE, "OUI =%02x:%02x:%02x\n",
		prBssInfo->aucBSSID[0],
		prBssInfo->aucBSSID[1],
		prBssInfo->aucBSSID[2]);

	/* Channel ex 2412 */
	tempout = nicChannelNum2Freq(prBssInfo->ucPrimaryChannel,
				prBssInfo->eBand) / 1000;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	DBGLOG(OID, TRACE, "Channel =%d\n", tempout);

	/* BW */
	if (IS_BSS_AIS(prBssInfo)) {
		if (prBssInfo->eBssSCO == CHNL_EXT_SCN) {
			ucConnectedBandwidth = 20;
		} else if (prBssInfo->eBssSCO != CHNL_EXT_SCN) {
			switch (prBssInfo->ucVhtChannelWidth) {
			case CW_20_40MHZ:
				ucConnectedBandwidth = 40;
				break;
			case CW_80MHZ:
				ucConnectedBandwidth = 80;
				break;
			case CW_160MHZ:
				ucConnectedBandwidth = 160;
				break;
			case CW_80P80MHZ:
				ucConnectedBandwidth = 160;
				break;
			case CW_320_1MHZ:
				ucConnectedBandwidth = 320;
				break;
			case CW_320_2MHZ:
				ucConnectedBandwidth = 320;
				break;
			}
		}
		DBGLOG(RLM, INFO, "AIS connected bandwidth=%d\n",
				ucConnectedBandwidth);
	}

	tempout = ucConnectedBandwidth;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	DBGLOG(OID, TRACE, "BW =%d\n", tempout);

	/* RSSI */
	tempout = prGlueInfo->i4RssiCache[ucBssIndex];
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	DBGLOG(OID, TRACE, "RSSI =%d\n", tempout);

	/* Data rate */
	tempout = prGlueInfo->u4TxLinkSpeedCache[ucBssIndex];
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	DBGLOG(OID, TRACE, "Data rate =%d\n", tempout);

	/* 802.11 mode */
	tempout = 0;
	if (prBssInfo->u4PhyTypeSet & PHY_TYPE_SET_802_11BE)
		tempout = 6;
	else if (prBssInfo->u4PhyTypeSet & PHY_TYPE_SET_802_11AX)
		tempout = 5;
	else if (prBssInfo->u4PhyTypeSet & PHY_TYPE_SET_802_11AC)
		tempout = 4;
	else if (prBssInfo->u4PhyTypeSet & PHY_TYPE_SET_802_11A)
		tempout = 3;
	else if (prBssInfo->u4PhyTypeSet & PHY_TYPE_SET_802_11N)
		tempout = 2;
	else if (prBssInfo->u4PhyTypeSet & PHY_TYPE_SET_802_11G)
		tempout = 1;
	else if (prBssInfo->u4PhyTypeSet & PHY_TYPE_SET_802_11B)
		tempout = 0;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	/* Antenna mode */
	tempout = prBssInfo->ucOpTxNss - 1;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	/* MU-MIMO : return 0 */
	tempout = 0;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	/* Passpoint : return 0 */
	tempout = 0;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	/* SNR : not support return 0 */
	tempout = 0;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	/* Nosie : not support return 0 */
	tempout = 0;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	/* AKM */
	if (prBssInfo->u4RsnSelectedAKMSuite == RSN_AKM_SUITE_FT_OVER_SAE)
		tempout = 5;
	else if (prBssDesc->ucIsAdaptive11r)
		tempout = 4;
	else if (prAisFsmInfo->u4AvailableAuthTypes ==
			AUTH_TYPE_FAST_BSS_TRANSITION)
		tempout = 2;
	else if (rsnSearchPmkidEntry(prAdapter,
			prBssDesc->aucBSSID, ucBssIndex))
		tempout = 1;
	else
		tempout = 0;

	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	/* Roaming */
	tempout = prAisExtInfo->u2ConnectedCount;
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	/* 11KV static */
	tempout = 0;
	/* 11K */
	if (prBssDesc->aucRrmCap[0] &
		    BIT(RRM_CAP_INFO_NEIGHBOR_REPORT_BIT))
		tempout |= BIT(0);
	/* 11V */
#if (CFG_EXT_VERSION == 1)
	if (prStaRec->fgSupportBTM)
#else
	if (prBssDesc->fgSupportBTM)
#endif
		tempout |= BIT(1);
	index += kalSprintf(pvSetBuffer + index, "%d ", tempout);

	/* KEIE supported */
	tempout = 0;
	if (*(uint32_t *)prBssDesc->aucRrmCap &
		    BIT(RRM_CAP_INFO_CHANNEL_LOAD_MEASURE_BIT))
		tempout |= BIT(0);
	if (prStaRec->fgSupportProxyARP)
		tempout |= BIT(1);
	if (prStaRec->fgSupportTFS)
		tempout |= BIT(2);
	if (prStaRec->fgSupportWNMSleep)
		tempout |= BIT(3);
	if (prStaRec->fgSupportTIMBcast)
		tempout |= BIT(4);
#if (CFG_EXT_VERSION == 1)
	if (prStaRec->fgSupportBTM)
#else
	if (prBssDesc->fgSupportBTM)
#endif
		tempout |= BIT(5);
	if (prStaRec->fgSupportDMS)
		tempout |= BIT(6);
	if (*(uint32_t *)prBssDesc->aucRrmCap &
		    BIT(RRM_CAP_INFO_LINK_MEASURE_BIT))
		tempout |= BIT(7);
	if (*(uint32_t *)prBssDesc->aucRrmCap &
		    BIT(RRM_CAP_INFO_NEIGHBOR_REPORT_BIT))
		tempout |= BIT(8);
	if (*(uint32_t *)prBssDesc->aucRrmCap &
		    BIT(RRM_CAP_INFO_BEACON_PASSIVE_MEASURE_BIT))
		tempout |= BIT(9);
	if (*(uint32_t *)prBssDesc->aucRrmCap &
		    BIT(RRM_CAP_INFO_BEACON_ACTIVE_MEASURE_BIT))
		tempout |= BIT(10);
	if (*(uint32_t *)prBssDesc->aucRrmCap &
		    BIT(RRM_CAP_INFO_BEACON_TABLE_BIT))
		tempout |= BIT(11);
	if (*(uint32_t *)prBssDesc->aucRrmCap &
		    BIT(RRM_CAP_INFO_BSS_AVG_DELAY_BIT))
		tempout |= BIT(12);

	index += kalSprintf(pvSetBuffer + index, "%d", tempout);

	kalMemCopy(pvSetBuffer + index, separator, 1);
	index++;
	*pu4SetInfoLen = index;

	DBGLOG(OID, DEBUG, "index=%d\n", index);
	return WLAN_STATUS_SUCCESS;
}

int testmode_get_bssinfo(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	uint32_t u4SetInfoLen = 0;
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t u4Len = 0;
	uint8_t rsp[200];
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);

	WIPHY_PRIV(wiphy, prGlueInfo);

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc > 2) {
		DBGLOG(REQ, ERROR,
			"Error input parameters(%d):%s\n",
			i4Argc,
			pcCommand);
		return WLAN_STATUS_INVALID_DATA;
	}

	kalMemZero(rsp, sizeof(rsp));
	rStatus = kalIoctlByBssIdx(prGlueInfo,
			   wlanoidGetBssInfo,
			   (void *)rsp, u4Len,
			   &u4SetInfoLen,
			   ucBssIndex);

	return mtk_cfg80211_process_str_cmd_reply(wiphy,
					rsp, u4SetInfoLen + 1);
}

#if CFG_STAINFO_FEATURE
int testmode_get_sta_info(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t u4Len = 0;
	uint8_t rsp[500];
	uint8_t aucMacAddr[MAC_ADDR_LEN] = {0};
	int32_t i4Argc = 0, i4Ret = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	struct BSS_INFO *prBssInfo;
	struct STA_RECORD *prStaRec;
	struct PARAM_GET_STA_STATISTICS rQueryStaStatistics;
	u_int32_t u4BufLen = 0;
	struct CHIP_DBG_OPS *prChipDbg = NULL;
	int32_t i4Rssi0, i4Rssi1, i4RssiR;
	uint32_t u4SetInfoLen = 0;
	uint8_t ucWlanIndex;
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);

#if CFG_SUPPORT_STAINFO_LLS
	union {
		struct CMD_GET_STATS_LLS cmd;
		struct EVENT_STATS_LLS_DATA data;
	} query = {0};
	uint32_t u4QueryBufLen = sizeof(query);
	uint32_t u4QueryInfoLen = sizeof(query.cmd);
	uint8_t *buf = NULL;
	uint8_t *ptr = NULL;
#endif
	uint32_t rStatus = WLAN_STATUS_SUCCESS;

	WIPHY_PRIV(wiphy, prGlueInfo);

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (!prGlueInfo || i4Argc < 3)
		return -EOPNOTSUPP;

	if (i4Argc < 2 ||
		kalStrLen(apcArgv[1]) != 17)
		return -EOPNOTSUPP;
	i4Ret = mtk_cfg80211_inspect_mac_addr(apcArgv[1]);
	if (i4Ret) {
	DBGLOG(REQ, ERROR,
		"inspect mac format error u4Ret=%d\n", i4Ret);
		return -EOPNOTSUPP;
	}
	i4Ret = sscanf(apcArgv[1], "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx",
		&aucMacAddr[0], &aucMacAddr[1], &aucMacAddr[2],
		&aucMacAddr[3], &aucMacAddr[4], &aucMacAddr[5]);
	if (i4Ret != MAC_ADDR_LEN) {
		DBGLOG(REQ, ERROR, "sscanf mac format fail u4Ret=%d\n",
			i4Ret);
		return -EOPNOTSUPP;
	}
	prBssInfo = GET_BSS_INFO_BY_INDEX(prGlueInfo->prAdapter, ucBssIndex);
	if (prBssInfo == NULL) {
		DBGLOG(REQ, WARN, "No hotspot is found\n");
		return -EOPNOTSUPP;
	}
	prStaRec = bssGetClientByMac(prGlueInfo->prAdapter,
		prBssInfo,
		aucMacAddr);

	if (prStaRec == NULL) {
		prGlueInfo->prAdapter->fgSapLastStaRecSet = 0;
		DBGLOG(REQ, WARN, "can't find station\n");
		return -EOPNOTSUPP;
	} else {
		prGlueInfo->prAdapter->fgSapLastStaRecSet = 1;
		kalMemCopy(&prGlueInfo->prAdapter->rSapLastStaRec,
			prStaRec, sizeof(struct STA_RECORD));
	}

	/* Get Statistics info */
	COPY_MAC_ADDR(&rQueryStaStatistics.aucMacAddr, aucMacAddr);
	DBGLOG(REQ, INFO,
		"Query "MACSTR"\n", MAC2STR(rQueryStaStatistics.aucMacAddr));

	kalMemZero(&rQueryStaStatistics, sizeof(rQueryStaStatistics));
	rQueryStaStatistics.ucReadClear = TRUE;

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidQueryStaStatistics,
			   &rQueryStaStatistics,
			   sizeof(rQueryStaStatistics), &u4BufLen,
			   ucBssIndex);
	if(!prGlueInfo->prAdapter)
		return -EOPNOTSUPP;

	prGlueInfo->prAdapter->rQueryStaInfo.u4RxRetryPkts =
		prStaRec->u4RxRetryCnt;
	prGlueInfo->prAdapter->rQueryStaInfo.u4RxBcMcPkts =
		prStaRec->u4RxBmcCnt;
	DBGLOG(REQ, ERROR, "u4RxRetryPkts: %u\n",
		prGlueInfo->prAdapter->rQueryStaInfo.u4RxRetryPkts);
	DBGLOG(REQ, ERROR, "u4RxBcMcPktsa: %u\n",
		prGlueInfo->prAdapter->rQueryStaInfo.u4RxBcMcPkts);

	if (!wlanGetWlanIdxByAddress(prGlueInfo->prAdapter,
		&aucMacAddr[0], &ucWlanIndex))
		return -EOPNOTSUPP;

	prChipDbg = prGlueInfo->prAdapter->chip_info->prDebugOps;
	if (prChipDbg && prChipDbg->get_rssi_from_wtbl) {
		prChipDbg->get_rssi_from_wtbl(prGlueInfo->prAdapter,
		ucWlanIndex, &i4Rssi0, &i4Rssi1,
		&i4RssiR, &i4RssiR);
		DBGLOG(REQ, ERROR, "i4Rssi0: %d and i4Rssi0: %d",
				i4Rssi0, i4Rssi1);
	}

#if CFG_SUPPORT_STAINFO_LLS
	do {
		if (!prGlueInfo->prAdapter->pucLinkStatsSrcBufAddr) {
			DBGLOG(REQ, ERROR, "EMI mapping not done\n");
			rStatus = -EFAULT;
			break;
		}

		buf = (uint8_t *)&prGlueInfo->prAdapter->rLinkStatsDestBuffer;
		kalMemZero(buf,
			sizeof(prGlueInfo->prAdapter->rLinkStatsDestBuffer));

		query.cmd.u4Tag = STATS_LLS_TAG_LLS_DATA;
		rStatus = kalIoctlByBssIdx(prGlueInfo,
			   wlanQueryLinkStats,
			   &query, /* pvInfoBuf */
			   u4QueryBufLen, /* u4InfoBufLen */
			   &u4QueryInfoLen,
			   ucBssIndex); /* pu4QryInfoLen */

		DBGLOG(REQ, WARN, "kalIoctl=%x, %u bytes, status=%u\n",
					rStatus, u4QueryInfoLen,
					query.data.eUpdateStatus);

		if (rStatus != WLAN_STATUS_SUCCESS ||
			u4QueryInfoLen !=
				sizeof(struct EVENT_STATS_LLS_DATA) ||
			query.data.eUpdateStatus !=
				STATS_LLS_UPDATE_STATUS_SUCCESS) {
			DBGLOG(REQ, WARN, "kalIoctl=%x, %u bytes, status=%u\n",
					rStatus, u4QueryInfoLen,
					query.data.eUpdateStatus);
			rStatus = -EFAULT;
			break;
		}

			/* Fill returning buffer */

		ptr = buf;
		ptr += p2pFuncFillIface(prGlueInfo->prAdapter, ptr,
					ucBssIndex, aucMacAddr);

		*(uint32_t *)ptr = ENUM_BAND_NUM;
		ptr += sizeof(uint32_t);
		ptr += p2pFuncFillRadio(prGlueInfo->prAdapter, ptr,
					ENUM_BAND_NUM);

		DBGLOG(REQ, TRACE, "Collected %lu bytes for LLS\n",
			(ptr - buf));

		return rStatus;
	} while (0);
#endif

	kalMemZero(rsp, sizeof(rsp));
	rStatus = kalIoctlByBssIdx(prGlueInfo,
		wlanoidGetStaInfo,
		(void *)rsp, u4Len, &u4SetInfoLen,
		ucBssIndex);
	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		rsp, u4SetInfoLen + 1);
}

int testmode_get_conn_reject_info(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	uint8_t rsp[200];
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);
	struct AIS_EXT_INFO *prAisExtInfo;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo == NULL || prGlueInfo->prAdapter == NULL)
		return -EINVAL;

	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIndex)) {
		DBGLOG(REQ, ERROR, "invalid BssIndex %d\n", ucBssIndex);
		return -EINVAL;
	}

	if (!wlanIsDriverReady(prGlueInfo, WLAN_DRV_READY_CHECK_WLAN_ON |
					WLAN_DRV_READY_CHECK_RESET)) {
		DBGLOG(REQ, WARN, "driver is not ready\n");
		return WLAN_STATUS_FAILURE;
	}

	prAdapter = prGlueInfo->prAdapter;
	prAisExtInfo = aisGetAisExtInfo(prAdapter, ucBssIndex);

	i4BytesWritten = kalSprintf(
		rsp, "assoc_reject.status %d",
		prAisExtInfo->u2ConnRejectStatus);

	DBGLOG(REQ, DEBUG,
		"command result is %d:%s\n", i4BytesWritten, rsp);

	return mtk_cfg80211_process_str_cmd_reply(wiphy,
					rsp, i4BytesWritten + 1);
}

#endif

uint32_t wlanoidGetStaDump(struct ADAPTER *prAdapter,
			void *pvSetBuffer,
			uint32_t u4SetBufferLen,
			uint32_t *pu4SetInfoLen)
{
	struct BSS_INFO *prBssInfo;
	uint8_t index = 0;
	char tmpbuf[5];
	/* STA only */
	uint8_t ucBssIndex;
	uint32_t u4TxRate = 0;
	uint32_t u4TxNss = 0;
#if !(CFG_SUPPORT_STATS_ONE_CMD == 1 && CFG_SUPPORT_LLS)
	uint32_t u4TxBw = 20;
#endif

#if (CFG_SUPPORT_STATS_ONE_CMD == 1 && CFG_SUPPORT_LLS)
	struct _STATS_LLS_TX_RATE_INFO *prLlsRateInfo;
#endif
	struct RxRateInfo rRxRateInfo = {0};
	uint32_t u4CurRxRate, u4MaxRxRate;
	int rxRateStatus = -1;

	ucBssIndex = GET_IOCTL_BSSIDX(prAdapter);
	if (unlikely(ucBssIndex >= BSSID_NUM))
		return WLAN_STATUS_INVALID_DATA;

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIndex);

	/* bitrate */
	rxRateStatus = wlanGetRxRateByBssid(prAdapter->prGlueInfo, ucBssIndex,
			&u4CurRxRate, &u4MaxRxRate, &rRxRateInfo);
	if (rxRateStatus == 0) {
		index += kalSprintf(pvSetBuffer + index, " rxbitrate:%u.%uMbps",
			u4CurRxRate / 10,
			u4CurRxRate % 10);
		DBGLOG(OID, TRACE, "rxbitrate:%u.%uMbps\n",
			u4CurRxRate / 10,
			u4CurRxRate % 10);
	}

	u4TxRate = prAdapter->prGlueInfo->u4TxLinkSpeedCache[ucBssIndex];

	index += kalSprintf(pvSetBuffer + index, " txbitrate:%u.%uMbps",
		u4TxRate / 10, u4TxRate % 10);
	DBGLOG(OID, TRACE, "txbitrate:%u.%uMbps\n",
		u4TxRate / 10, u4TxRate % 10);

	/* MCS */
	if (rxRateStatus == 0 &&
		rRxRateInfo.u4Mode != TX_RATE_MODE_CCK &&
		rRxRateInfo.u4Mode != TX_RATE_MODE_OFDM) {
		index += kalSprintf(pvSetBuffer + index, " rxmcs:%u",
			rRxRateInfo.u4Rate);
		DBGLOG(OID, TRACE, "rxmcs:%u\n", rRxRateInfo.u4Rate);
	}

#if (CFG_SUPPORT_STATS_ONE_CMD == 1 && CFG_SUPPORT_LLS)
	prLlsRateInfo = &(
		prAdapter->prStatsAllRegStat->rLlsRateInfo.arTxRateInfo[
		ucBssIndex]);
	if (prLlsRateInfo->mode != TX_RATE_MODE_CCK &&
		prLlsRateInfo->mode != TX_RATE_MODE_OFDM) {
		index += kalSprintf(pvSetBuffer + index, " txmcs:%u",
			prLlsRateInfo->rate);
		DBGLOG(OID, TRACE, "txmcs:%u\n", prLlsRateInfo->rate);
	}
#endif

	/* BW */
	if (rxRateStatus == 0) {
		kalMemZero(tmpbuf, sizeof(tmpbuf));
		kalSnprintf(tmpbuf, 3, HW_TX_RATE_BW[rRxRateInfo.u4Bw] + 2);
		index += kalSprintf(pvSetBuffer + index, " rxbandwidth:%sMHz",
			tmpbuf);
		DBGLOG(OID, TRACE, "rxbandwidth:%sMHz\n", tmpbuf);
	}

	kalMemZero(tmpbuf, sizeof(tmpbuf));
#if (CFG_SUPPORT_STATS_ONE_CMD == 1 && CFG_SUPPORT_LLS)
	kalSnprintf(tmpbuf, 3, HW_TX_RATE_BW[prLlsRateInfo->bw] + 2);
#else
	switch (prBssInfo->ucVhtChannelWidth) {
	case CW_20_40MHZ:
		u4TxBw = (prBssInfo->eBssSCO == CHNL_EXT_SCN) ? 20 : 40;
		break;
	case CW_80MHZ:
		u4TxBw = 80;
		break;
	case CW_160MHZ:
	case CW_80P80MHZ:
		u4TxBw = 160;
		break;
	case CW_320_1MHZ:
	case CW_320_2MHZ:
		u4TxBw = 320;
		break;
	default:
		DBGLOG(OID, WARN, "unexpected channel width: %d\n",
			prBssInfo->ucVhtChannelWidth);
		break;
	}
	kalSnprintf(tmpbuf, sizeof(tmpbuf), "%u", u4TxBw);
#endif
	index += kalSprintf(pvSetBuffer + index, " txbandwidth:%sMHz",
		tmpbuf);
	DBGLOG(OID, TRACE, "txbandwidth:%sMHz\n", tmpbuf);

	/* nss */
	if (rxRateStatus == 0) {
		index += kalSprintf(pvSetBuffer + index, " rxnss:%u",
			rRxRateInfo.u4Nss);
		DBGLOG(OID, TRACE, "rxnss:%u\n", rRxRateInfo.u4Nss);
	}

#if (CFG_SUPPORT_STATS_ONE_CMD == 1 && CFG_SUPPORT_LLS)
	if (prLlsRateInfo->nsts == 1)
		u4TxNss = prLlsRateInfo->nsts;
	else
		u4TxNss = prLlsRateInfo->stbc ?
			(prLlsRateInfo->nsts >> 1)
			: prLlsRateInfo->nsts;
#elif (CFG_SUPPORT_CONNAC1X == 1)
	u4TxNss = 0;
#endif
	index += kalSprintf(pvSetBuffer + index, " txnss:%u",
		u4TxNss + 1);
	DBGLOG(OID, TRACE, "txnss:%u\n", u4TxNss + 1);

	/* 802.11 mode */
	if (prBssInfo->u4PhyTypeSet & PHY_TYPE_SET_802_11BE)
		index += kalSprintf(pvSetBuffer + index, " mode:%s", "11be");
	else if (prBssInfo->u4PhyTypeSet & PHY_TYPE_SET_802_11AX)
		index += kalSprintf(pvSetBuffer + index, " mode:%s", "11ax");
	else if (prBssInfo->u4PhyTypeSet & PHY_TYPE_SET_802_11AC)
		index += kalSprintf(pvSetBuffer + index, " mode:%s", "11ac");
	else if (prBssInfo->u4PhyTypeSet & PHY_TYPE_SET_802_11A)
		index += kalSprintf(pvSetBuffer + index, " mode:%s", "11a");
	else if (prBssInfo->u4PhyTypeSet & PHY_TYPE_SET_802_11N)
		index += kalSprintf(pvSetBuffer + index, " mode:%s", "11n");
	else if (prBssInfo->u4PhyTypeSet & PHY_TYPE_SET_802_11G)
		index += kalSprintf(pvSetBuffer + index, " mode:%s", "11g");
	else if (prBssInfo->u4PhyTypeSet & PHY_TYPE_SET_802_11B)
		index += kalSprintf(pvSetBuffer + index, " mode:%s", "11b");

	kalMemCopy(pvSetBuffer + index, "\0", 1);
	index++;
	*pu4SetInfoLen = index;

	DBGLOG(OID, DEBUG, "index=%d\n", index);
	return WLAN_STATUS_SUCCESS;
}

int priv_driver_get_sta_dump(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter;
	struct net_device_stats *prDevStats = NULL;
	uint32_t index = 0;
	uint32_t u4BufLen = 0;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint8_t ucBssIdx = 0;
	char rsp[512] = {0};
#if (CFG_SUPPORT_STATS_ONE_CMD == 1)
	struct PARAM_GET_STATS_ONE_CMD rParam;
#endif
	struct CHIP_DBG_OPS *prChipDbg = NULL;
	struct STA_RECORD *prStaRec;
	int32_t i4Rssi0, i4Rssi1, i4BytesWritten;

	if (!prNetDev)
		return -1;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	if (!prGlueInfo)
		return -1;

	prAdapter = prGlueInfo->prAdapter;

	if (!prAdapter)
		return -1;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

	ucBssIdx = wlanGetBssIdx(prNetDev);
	if (!IS_BSS_INDEX_AIS(prAdapter, ucBssIdx))
		return -EINVAL;

	if (kalGetMediaStateIndicated(prGlueInfo, ucBssIdx) !=
	    MEDIA_STATE_CONNECTED) {
		/* not connected */
		DBGLOG(REQ, WARN, "not yet connected\n");
		return -EINVAL;
	}

#if (CFG_SUPPORT_STATS_ONE_CMD == 1)
	rParam.u4Period = SEC_TO_MSEC(CFG_LQ_MONITOR_FREQUENCY);
	rStatus = kalIoctlByBssIdx(prGlueInfo,
		   wlanoidQueryStatsOneCmd, &rParam,
		   sizeof(rParam), &u4BufLen, ucBssIdx);
	DBGLOG(REQ, TRACE,
			"rStatus=%u", rStatus);
#endif

	kalMemZero(rsp, sizeof(rsp));

	/* RSSI */
	index += kalSprintf(rsp + index, "rssi:%ddBm",
		prGlueInfo->i4RssiCache[ucBssIdx]);
	DBGLOG(OID, TRACE, "RSSI =%d\n", prGlueInfo->i4RssiCache[ucBssIdx]);

	prChipDbg = prAdapter->chip_info->prDebugOps;
	if (prChipDbg && prChipDbg->get_rssi_from_wtbl) {
		prStaRec = aisGetStaRecOfAP(prAdapter, ucBssIdx);
		if (prStaRec) {
			prChipDbg->get_rssi_from_wtbl(prAdapter,
				prStaRec->ucWlanIndex, &i4Rssi0, &i4Rssi1,
				NULL, NULL);
			index += kalSprintf(rsp + index,
				" ant1rssi:%ddBm ant2rssi:%ddBm",
				i4Rssi0, i4Rssi1);
			DBGLOG(REQ, ERROR, "ant1rssi:%ddBm ant2rssi:%ddB",
					i4Rssi0, i4Rssi1);
		}
	}

    /* packets and bytes*/
	prDevStats = (struct net_device_stats *)kalGetStats(prNetDev);

	if (prDevStats) {
		index += kalSprintf(rsp + index,
			" rxpackets:%lu txpackets:%lu",
			prDevStats->rx_packets, prDevStats->tx_packets);
		DBGLOG(OID, TRACE, "rxpackets:%u txpackets:%u\n",
			prDevStats->rx_packets, prDevStats->tx_packets);

		index += kalSprintf(rsp + index,
			" rxbytes:%lu txbytes:%lu",
			prDevStats->rx_bytes, prDevStats->tx_bytes);
		DBGLOG(OID, TRACE, "rxbytes:%lu txbytes:%lu\n",
			prDevStats->rx_bytes, prDevStats->tx_bytes);
	}

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidGetStaDump,
			(void *)(rsp + index), 0, &u4BufLen, ucBssIdx);

	if (rStatus != WLAN_STATUS_SUCCESS)
		return -1;

	DBGLOG(REQ, DEBUG, "idx:%u buflen:%u\n", index, u4BufLen);
	i4BytesWritten = kalSnprintf(
		pcCommand, u4BufLen + index, "%s", rsp);

	DBGLOG(REQ, DEBUG,
		"command result is %s\n", pcCommand);

	return i4BytesWritten;
}

#if CFG_SUPPORT_BW_SELECT
int testmode_set_max_bw(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Argc = 0;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t u4BufLen;
	int32_t i4Ret = -1;
	uint32_t u4LeakyAP = 0;
	uint32_t u4MaxBw = 0;
	struct PARAM_CUSTOM_CHIP_CONFIG_STRUCT rConfig = {0};
	uint8_t cmd[128] = {0};
	uint8_t strLen = 0;
	uint8_t ucBssIdx = wlanGetBssIdxByWdev(wdev);


	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo)
		prAdapter = prGlueInfo->prAdapter;
	if (prAdapter == NULL)
		return -EINVAL;
	if (!IS_BSS_INDEX_VALID(ucBssIdx))
		return -EINVAL;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	i4Ret = kalkStrtou32(apcArgv[1], 0, &u4LeakyAP);
	if (i4Ret) {
		DBGLOG(REQ, ERROR, "parse u4LeakyAP error %d\n", i4Ret);
		return WLAN_STATUS_INVALID_DATA;
	}

	i4Ret = kalkStrtou32(apcArgv[2], 0, &u4MaxBw);
	if (i4Ret) {
		DBGLOG(REQ, ERROR, "parse u4MaxBw error %d\n", i4Ret);
		return WLAN_STATUS_INVALID_DATA;
	}

	if (i4Argc > 3) {
		DBGLOG(REQ, ERROR, "Error input parameters(%d):%s\n", i4Argc, pcCommand);
		return WLAN_STATUS_INVALID_DATA;
	}

	strLen = kalSnprintf(cmd, sizeof(cmd), "setMaxBw %d", u4MaxBw);

	DBGLOG(REQ, TRACE, "set_chip to FW %s strlen=%d\n", cmd, strLen);

	rConfig.ucType = CHIP_CONFIG_TYPE_WO_RESPONSE;
	rConfig.u2MsgSize = strLen;
	kalStrnCpy(rConfig.aucCmd, cmd, strLen);

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSetChipConfig,
		(void *)&rConfig,
		sizeof(struct PARAM_CUSTOM_CHIP_CONFIG_STRUCT), &u4BufLen,
		ucBssIdx);

	return rStatus;

}


int testmode_get_max_bw(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)

{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Argc = 0;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t u4BufLen;
	struct PARAM_CUSTOM_CHIP_CONFIG_STRUCT rConfig = {0};
	uint8_t cmd[128] = {0};
	uint8_t strLen = 0;
	uint8_t ucBssIdx = wlanGetBssIdxByWdev(wdev);
	uint8_t strEventLen = 0;
	uint8_t returnevent[128] = {0};
	uint32_t u4MaxBw = 0, u4Ret = 0;

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo)
		prAdapter = prGlueInfo->prAdapter;
	if (prAdapter == NULL)
		return -EINVAL;
	if (!IS_BSS_INDEX_VALID(ucBssIdx))
		return -EINVAL;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	strLen = kalSnprintf(cmd, sizeof(cmd), "TxMaxBw");

	rConfig.ucType = CHIP_CONFIG_TYPE_ASCII;
	rConfig.u2MsgSize = strLen;
	kalStrnCpy(rConfig.aucCmd, cmd, strLen);

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidQueryChipConfig,
		(void *)&rConfig,
		sizeof(struct PARAM_CUSTOM_CHIP_CONFIG_STRUCT), &u4BufLen,
		ucBssIdx);

	if (rStatus != WLAN_STATUS_SUCCESS)
	{
		DBGLOG(REQ, ERROR, "ioctrl failed=%d\n", rStatus);
		return -1;
	}

	kalMemZero(cmd, sizeof(cmd));
	strLen = kalSnprintf(cmd, sizeof(cmd), "TxMaxBw = ");

	if (kalStrnCmp(rConfig.aucCmd, cmd, strLen) == 0) {
		u4Ret = kalkStrtou32(rConfig.aucCmd + strLen, 0, &u4MaxBw);
		if (u4Ret)
			DBGLOG(REQ, TRACE, "in str cmp: %d\n", u4MaxBw);
	}

	strEventLen = kalSnprintf(returnevent, sizeof(returnevent), "%d %d\n",
		LEAKY_AP_DETECT, u4MaxBw);
	/* only support leaky AP detect equal to 1, should not send OMN */

	DBGLOG(REQ, TRACE, "get_chip from FW %s strlen=%d\n", returnevent, strEventLen);

	return mtk_cfg80211_process_str_cmd_reply(wiphy, returnevent, strEventLen);

}
#endif

int priv_driver_get_ap_maxnss(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	uint8_t ucNssNum = 0;
	uint8_t ucBssIndex = 0;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto error;

	ucBssIndex = wlanGetBssIdx(prNetDev);
	if (!IS_BSS_INDEX_VALID(ucBssIndex)) {
		DBGLOG(REQ, WARN,
			"bss [%d] is invalid!\n", ucBssIndex);
		goto error;
	}

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	if (prAdapter->rWifiVar.ucAp6gNSS == 1 ||
		prAdapter->rWifiVar.ucAp5gNSS == 1 ||
		prAdapter->rWifiVar.ucAp2gNSS == 1)
		ucNssNum = 2;
	else
		ucNssNum = 1;

	i4BytesWritten = kalSnprintf(
		pcCommand, i4TotalLen, "%d", ucNssNum);
	DBGLOG(REQ, DEBUG,
		"command result is %s\n", pcCommand);

	return i4BytesWritten;
error:
	return -1;

}

int priv_driver_set_ap_maxnss(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint8_t ucNSS = 0;
	uint8_t ucConfig = 0;
	uint8_t ucBssIndex = 0;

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
	if (ucBssIndex >= BSSID_NUM)
		return -EFAULT;

	prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIndex);
	if (!prBssInfo)
		return -EFAULT;

	if (i4Argc >= 1) {
		u4Ret = kalkStrtou32(apcArgv[i4Argc - 1], 0, &u4Parse);
		if (u4Ret) {
			DBGLOG(REQ, WARN, "parse apcArgv error u4Ret=%d\n",
				u4Ret);
			goto error;
		}
		ucConfig= (uint8_t) u4Parse;

		if (ucConfig == 1)
			ucNSS = 2;
		else if (ucConfig == 2)
			ucNSS = 1;

		if ((ucNSS > 0) &&
			(ucNSS <= prAdapter->rWifiVar.ucNSS)) {

			prAdapter->rWifiVar.ucAp6gNSS = ucNSS;
			prAdapter->rWifiVar.ucAp5gNSS = ucNSS;
			prAdapter->rWifiVar.ucAp2gNSS = ucNSS;
			DBGLOG(REQ, STATE,
				"ApNSS = %d\n",
				prAdapter->rWifiVar.ucAp2gNSS);
	} else
		DBGLOG(REQ, WARN, "Invalid nss=%d\n",
			ucNSS);
	} else {
		DBGLOG(INIT, ERROR,
			"iwpriv wlanXX AP_SET_NSS <value>\n");
	}

	return i4BytesWritten;
error:
	return -1;

}

int priv_driver_set_ap_elna(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};


	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (prAdapter && (i4Argc >= 2)) {
		DBGLOG(REQ, STATE, "SET_SOFTAP_ELNA_BYPASS\n");
	}

	return i4BytesWritten;

}

int priv_driver_set_ap_axmode(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
#if (CFG_SUPPORT_802_11AX == 1)
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint8_t ucMode;
	uint8_t ucApHe;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (prAdapter && (i4Argc >= 1)) {
		u4Ret = kalkStrtou32(apcArgv[i4Argc - 1], 0, &u4Parse);
		if (u4Ret) {
			DBGLOG(REQ, WARN, "parse apcArgv error u4Ret=%d\n",
				u4Ret);
			goto error;
		}
		ucMode = (uint8_t) u4Parse;

		ucApHe = ucMode;
		if (ucApHe > FEATURE_DISABLED)
			ucApHe = FEATURE_FORCE_ENABLED;

		DBGLOG(REQ, STATE, "ucApHe:%d\n", ucApHe);

		prAdapter->rWifiVar.ucApHe = ucApHe;
	} else {
		DBGLOG(INIT, ERROR,
		  "iwpriv apx HAPD_SET_AX_MODE <value>\n");
	}

	return i4BytesWritten;
error:
#endif

	return -1;
}

#if CFG_SUPPORT_P2P_ECSA
uint8_t _getBwForInt(uint32_t ch_bw)
{
	uint8_t bw = 0;

	switch (ch_bw) {
	case 20:
		bw = MAX_BW_20MHZ;
		break;
	case 40:
		bw = MAX_BW_40MHZ;
		break;
	case 80:
		bw = MAX_BW_80MHZ;
		break;
	default:
		bw = MAX_BW_UNKNOWN;
		break;
	}

	return bw;
}

int priv_driver_set_ecsa(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t ch = 0;
	uint32_t bw = 0;
	uint32_t u4Ret = 0;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;
	enum ENUM_BAND eBand = BAND_NULL;
	struct BSS_INFO *bss = NULL;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0)
		return -1;
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter,
		ucRoleIdx, &ucBssIdx) !=
		WLAN_STATUS_SUCCESS)
		return -1;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);

	if (i4Argc < 3) {
		DBGLOG(REQ, DEBUG, "Input insufficient\n");
		return -1;
	}

	bss =
		GET_BSS_INFO_BY_INDEX(
		prGlueInfo->prAdapter,
		ucBssIdx);
	if (bss == NULL)
		return -1;

	u4Ret = kalkStrtou32(apcArgv[1], 0, &ch);
	if (u4Ret) {
		DBGLOG(REQ, LOUD,
			"parse ch error u4Ret=%d\n",
			u4Ret);
		return -1;
	}
	u4Ret = kalkStrtou32(apcArgv[2], 0, &bw);
	if (u4Ret) {
		DBGLOG(REQ, WARN,
			"parse ch_bw error u4Ret=%d\n",
			u4Ret);
		return -1;
	} else if (bw != 20 && bw != 40 && bw != 80) {
		DBGLOG(REQ, WARN, "Incorrect bw\n");
		return -1;
	}

	eBand = (ch <= 14) ? BAND_2G4 : BAND_5G;

	bw = _getBwForInt(bw);
	if (bw != MAX_BW_UNKNOWN) {
		prGlueInfo->prAdapter
			->rWifiVar.prP2pSpecificBssInfo[ucRoleIdx]
			->ucEcsaBw = bw;
		prGlueInfo->prAdapter
			->rWifiVar.prP2pSpecificBssInfo[ucRoleIdx]
			->fgEcsa = TRUE;
	}

	if (IS_BSS_APGO(bss))
		u4Ret = cnmIdcCsaReq(prGlueInfo->prAdapter,
			eBand, ch, MODE_DISALLOW_TX, MAX_BW_NUM,
			DEFAULT_CHANNEL_SWITCH_COUNT_BLOCK_TX, ucRoleIdx);
	else
		DBGLOG(REQ, WARN, "Incorrect bss opmode\n");

	DBGLOG(REQ, DEBUG, "u4Ret is %d\n", u4Ret);

	return 0;
}
#endif

#if CFG_SUPPORT_TDLS
static int priv_driver_get_tdls_available(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	uint8_t fgAvailable = TRUE;
	uint8_t ucBssIndex = 0;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto error;

	ucBssIndex = wlanGetBssIdx(prNetDev);
	if (!IS_BSS_INDEX_VALID(ucBssIndex)) {
		DBGLOG(REQ, WARN,
			"bss [%d] is invalid!\n", ucBssIndex);
		goto error;
	}

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	fgAvailable =
		TdlsEnabled(prAdapter) &&
		TdlsAllowed(prAdapter, ucBssIndex);

	i4BytesWritten = kalSnprintf(
		pcCommand, i4TotalLen, "%d", fgAvailable);

	DBGLOG(REQ, DEBUG,
		"command result is %s\n", pcCommand);

	return i4BytesWritten;

error:
	return -1;
}

static int priv_driver_get_tdls_wider_bw(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;
	uint8_t fgEnable = FALSE;
	uint8_t ucBssIndex = 0;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto error;

	ucBssIndex = wlanGetBssIdx(prNetDev);
	if (!IS_BSS_INDEX_VALID(ucBssIndex)) {
		DBGLOG(REQ, WARN,
			"bss [%d] is invalid!\n", ucBssIndex);
		goto error;
	}

	prGlueInfo = *((struct GLUE_INFO **)
		netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	fgEnable =
		TdlsEnabled(prAdapter) &&
		TdlsNeedAdjustBw(prAdapter, ucBssIndex);

	i4BytesWritten = kalSnprintf(
		pcCommand, i4TotalLen, "%d", fgEnable);

	DBGLOG(REQ, DEBUG,
		"command result is %s\n", pcCommand);

	return i4BytesWritten;

error:
	return -1;
}

static int priv_driver_get_tdls_max_session(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	int32_t i4BytesWritten = 0;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto error;

	i4BytesWritten = kalSnprintf(
		pcCommand, i4TotalLen, "%d", MAXNUM_TDLS_PEER);

	DBGLOG(REQ, DEBUG,
		"command result is %s\n", pcCommand);

	return i4BytesWritten;

error:
	return -1;
}

static int priv_driver_get_tdls_num_of_session(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = 0;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		goto error;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	if (!prAdapter)
		goto error;

	i4BytesWritten = kalSnprintf(
		pcCommand, i4TotalLen, "%d",
		prAdapter->u4TdlsLinkCount);

	DBGLOG(REQ, DEBUG,
		"command result is %s\n", pcCommand);

	return i4BytesWritten;

error:
	return -1;
}

static int priv_driver_set_tdls_enabled(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Ret, u4Parse = 0;
	uint8_t ucEnabled;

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
		ucEnabled = (uint8_t) u4Parse;

		if (ucEnabled)
			prGlueInfo->prAdapter->rWifiVar.fgTdlsDisable = 0;
		else
			prGlueInfo->prAdapter->rWifiVar.fgTdlsDisable = 1;

		DBGLOG(REQ, STATE,
			"fgTdlsDisable = %d\n",
			prGlueInfo->prAdapter->rWifiVar.fgTdlsDisable);
	} else {
		DBGLOG(INIT, ERROR,
		  "iwpriv apx SET_TDLS_ENABLED <value>\n");
	}

	return i4BytesWritten;

error:
	return -1;
}
#endif

#if CFG_SUPPORT_IDC_CH_SWITCH
int priv_driver_set_idc_ril_bridge(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Channel = 0;
	uint32_t u4Band = 0;
	uint32_t u4Ret = 0;
	uint32_t ucRat = 0;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, prNetDev, &ucRoleIdx) != 0)
		return -1;
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter,
		ucRoleIdx, &ucBssIdx) !=
		WLAN_STATUS_SUCCESS)
		return -1;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);

	if (i4Argc >= 4) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &ucRat);
		u4Ret = kalkStrtou32(apcArgv[2], 0, &u4Band);
		u4Ret = kalkStrtou32(apcArgv[3], 0, &u4Channel);

		DBGLOG(REQ, DEBUG, "u4Ret is %d\n", u4Ret);
		DBGLOG(REQ, DEBUG,
			"Update CP channel info [%d,%d,%d]\n",
			ucRat,
			u4Band,
			u4Channel);

#if CFG_SUPPORT_IDC_RIL_BRIDGE
		kalSetRilBridgeChannelInfo(
			prGlueInfo->prAdapter,
			ucRat,
			u4Band,
			u4Channel);
#endif
	} else {
		DBGLOG(REQ, DEBUG, "Input insufficient\n");
	}

	return 0;
}
#endif

#ifdef CFG_SUPPORT_UWB_COEX
#if CFG_SUPPORT_UWB_COEX
static uint32_t g_uwbcx_enable;
static uint32_t g_uwbcx_startch;
static uint32_t g_uwbcx_endch;
static uint32_t g_uwbcx_prepare = 10;

static void _setUwbCoexEnable(
	struct ADAPTER *prAdapter,
	uint32_t u4Enable,
	uint32_t u4StartCh,
	uint32_t u4EndCh)
{
	struct CMD_SET_UWB_COEX_ENABLE *prCmd;
	uint16_t u2CmdBufLen = 0;

	do {
		if (!prAdapter)
			break;

		u2CmdBufLen =
			sizeof(struct CMD_SET_UWB_COEX_ENABLE);

		prCmd = (struct CMD_SET_UWB_COEX_ENABLE *)
			cnmMemAlloc(prAdapter, RAM_TYPE_MSG,
			u2CmdBufLen);
		if (!prCmd) {
			DBGLOG(P2P, ERROR,
				"cnmMemAlloc for prCmd failed!\n");
			break;
		}

		g_uwbcx_enable = u4Enable;
		g_uwbcx_startch = u4StartCh;
		g_uwbcx_endch = u4EndCh;

		prCmd->u4Enable = u4Enable;
		prCmd->u4StartCh = u4StartCh;
		prCmd->u4EndCh = u4EndCh;

		DBGLOG(REQ, DEBUG,
			"Enable, startch, endch = [%d,%d,%d]\n",
			u4Enable,
			u4StartCh,
			u4EndCh);

		wlanSendSetQueryCmd(prAdapter,
			CMD_ID_SET_UWB_COEX_ENABLE,
			TRUE,
			FALSE,
			FALSE,
			NULL,
			NULL,
			u2CmdBufLen,
			(uint8_t *) prCmd,
			NULL,
			0);

		cnmMemFree(prAdapter, prCmd);
	} while (FALSE);
}

static void _setUwbCoexPrepare(
	struct ADAPTER *prAdapter,
	uint32_t u4Time)
{
	struct CMD_SET_UWB_COEX_PREPARE *prCmd;
	uint16_t u2CmdBufLen = 0;

	do {
		if (!prAdapter)
			break;

		u2CmdBufLen =
			sizeof(struct CMD_SET_UWB_COEX_PREPARE);

		prCmd = (struct CMD_SET_UWB_COEX_PREPARE *)
			cnmMemAlloc(prAdapter, RAM_TYPE_MSG,
			u2CmdBufLen);
		if (!prCmd) {
			DBGLOG(P2P, ERROR,
				"cnmMemAlloc for prCmd failed!\n");
			break;
		}

		g_uwbcx_prepare = u4Time;

		prCmd->u4Time = u4Time;

		DBGLOG(REQ, DEBUG, "Prepare time = %d\n", u4Time);

		wlanSendSetQueryCmd(prAdapter,
			CMD_ID_SET_UWB_COEX_PREPARE,
			TRUE,
			FALSE,
			FALSE,
			NULL,
			NULL,
			u2CmdBufLen,
			(uint8_t *) prCmd,
			NULL,
			0);

		cnmMemFree(prAdapter, prCmd);
	} while (FALSE);

}

int priv_driver_set_uwbcx_enable(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t enable = 0;
	uint32_t startch = 0;
	uint32_t endch = 0;
	uint32_t u4Ret = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo)
		return -1;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);

	if (i4Argc >= 4) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &enable);
		u4Ret = kalkStrtou32(apcArgv[2], 0, &startch);
		u4Ret = kalkStrtou32(apcArgv[3], 0, &endch);

		DBGLOG(REQ, LOUD, "u4Ret is %d\n", u4Ret);

		_setUwbCoexEnable(
			prGlueInfo->prAdapter,
			enable,
			startch,
			endch);
	} else {
		DBGLOG(REQ, DEBUG, "Input insufficient\n");
	}

	return 0;
}

int priv_driver_set_uwbcx_prepare(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t t = 0;
	uint32_t u4Ret = 0;

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	if (!prGlueInfo)
		return -1;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "argc is %i\n", i4Argc);

	if (i4Argc >= 2) {
		u4Ret = kalkStrtou32(apcArgv[1], 0, &t);

		DBGLOG(REQ, LOUD, "u4Ret is %d\n", u4Ret);

		_setUwbCoexPrepare(
			prGlueInfo->prAdapter, t);
	} else {
		DBGLOG(REQ, DEBUG, "Input insufficient\n");
	}

	return 0;
}

int priv_driver_get_uwbcx_enable(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t i4BytesWritten = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

	if (!prGlueInfo) {
		LOGBUF(pcCommand, i4TotalLen,
			i4BytesWritten, "Not Supported.");
		return i4BytesWritten;
	}

	LOGBUF(pcCommand,
		i4TotalLen,
		i4BytesWritten,
		"\n%d %d %d",
		g_uwbcx_enable,
		g_uwbcx_startch,
		g_uwbcx_endch);

	return	i4BytesWritten;
}

int priv_driver_get_uwbcx_prepare(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t i4BytesWritten = 0;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);

	if (!prGlueInfo) {
		LOGBUF(pcCommand, i4TotalLen,
			i4BytesWritten, "Not Supported.");
		return i4BytesWritten;
	}

	LOGBUF(pcCommand,
		i4TotalLen,
		i4BytesWritten,
		"\n%d",
		g_uwbcx_prepare);

	return	i4BytesWritten;
}
#endif
#endif

#if CFG_SAP_RPS_SUPPORT
int priv_driver_enable_sap_rps(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Argc = 0, i4BytesWritten = 0;
	uint8_t ucRet = 0;
	u_int8_t fgSetSapRps = 0;

	DBGLOG(REQ, ERROR, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, ERROR, "argc is %i\n", i4Argc);

	if (i4Argc < 2)
		return -1;

	ucRet = kalkStrtou8(apcArgv[1], 0, &fgSetSapRps);
	if (ucRet)
		DBGLOG(REQ, LOUD, "parse fgSetSapRps error ucRet=%d\n", ucRet);

	if (fgSetSapRps > SAP_RPS_ENABLE_TRUE)
		return -1;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **)
		netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	prAdapter->rWifiVar.fgSapRpsEnable = fgSetSapRps;
	prAdapter->rWifiVar.u4RpsMeetTime = 0;

	DBGLOG(REQ, LOUD, "fgSapRpsEnable %u\n",
		prAdapter->rWifiVar.fgSapRpsEnable);


	return i4BytesWritten;
}

int priv_driver_query_rps(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;

	int32_t i4BytesWritten = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);


	i4BytesWritten += kalSnprintf(
		pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"\n[RPS Info]\n");
	i4BytesWritten += kalSnprintf(
		pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"RpsInpktThresh : %u\n",
		prAdapter->rWifiVar.u4RpsInpktThresh);
	i4BytesWritten += kalSnprintf(
		pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"SapRpsPhase : %u\n",
		prAdapter->rWifiVar.ucSapRpsPhase);
	i4BytesWritten += kalSnprintf(
		pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"RpsTriggerTime : %u\n",
		prAdapter->rWifiVar.u4RpsTriggerTime);
	i4BytesWritten += kalSnprintf(
		pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"SapRpsStatus : %u\n",
		prAdapter->rWifiVar.ucSapRpsStatus);
	i4BytesWritten += kalSnprintf(
		pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"SapRpsEnable : %u\n",
		prAdapter->rWifiVar.fgSapRpsEnable);
	i4BytesWritten += kalSnprintf(
		pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"SapRpsSwitch : %u\n",
		prAdapter->rWifiVar.fgSapRpsSwitch);
	i4BytesWritten += kalSnprintf(
		pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"RpsMeetTime : %u\n",
		prAdapter->rWifiVar.u4RpsMeetTime);
	i4BytesWritten += kalSnprintf(
		pcCommand + i4BytesWritten,
		i4TotalLen - i4BytesWritten,
		"SapRpsForceOn : %u\n",
		prAdapter->rWifiVar.fgSapRpsForceOn);

	return i4BytesWritten;
}

/*----------------------------------------------------------------------------*/
/*
 * @ The function will force enable/ disable SAP RPS functionality.
 *  example: iwpriv ap0 driver "SET_SAP_RPS 1 1"
 */
/*----------------------------------------------------------------------------*/
static int priv_driver_set_sap_rps(struct net_device *prNetDev,
				     char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct BSS_INFO *prBssInfo = NULL;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Argc = 0, i4BytesWritten = 0;
	uint8_t ucRoleIdx = 0, ucBssIdx = 0;
	u_int8_t fgSetSapRps;
	uint8_t  ucSapRpsPhase;


	DBGLOG(REQ, ERROR, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, ERROR, "argc is %i\n", i4Argc);

	if (i4Argc < 3)
		return -1;

	kalkStrtou8(apcArgv[1], 0, &fgSetSapRps);
	kalkStrtou8(apcArgv[2], 0, &ucSapRpsPhase);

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

	DBGLOG(REQ, LOUD, "ucRoleIdx %hhu ucBssIdx %hhu\n", ucRoleIdx,
	       ucBssIdx);
	prAdapter->rWifiVar.fgSapRpsForceOn = fgSetSapRps;

	p2pSetSapRps(prAdapter, fgSetSapRps, ucSapRpsPhase, ucBssIdx);

	return i4BytesWritten;
} /* priv_driver_add_acl_entry */

#endif

#if CFG_SAP_SUS_SUPPORT
/*----------------------------------------------------------------------------*/
/*
 * @ The function will force enable/ disable SAP RPS functionality.
 *  example: iwpriv ap0 driver "SET_SAP_RPS 1 1"
 */
/*----------------------------------------------------------------------------*/
static int priv_driver_set_sap_sus(struct net_device *prNetDev,
				     char *pcCommand, int i4TotalLen)
{
	struct NETDEV_PRIVATE_GLUE_INFO *prNetDevPriv;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Argc = 0;
	u_int8_t fgSetSapSus = 0;

	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;

	prNetDevPriv = (struct NETDEV_PRIVATE_GLUE_INFO *)
		netdev_priv(prNetDev);

	prGlueInfo = prNetDevPriv->prGlueInfo;
	if (prGlueInfo->u4ReadyFlag == 0)
		return -1;

	prAdapter = prGlueInfo->prAdapter;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	kalkStrtou8(apcArgv[1], 0, &fgSetSapSus);

	prAdapter->rWifiVar.fgSapRpsForceOn = 0;
	p2pSetSapRps(prAdapter, 0, SAP_RPS_PHASE_MIN, prNetDevPriv->ucBssIdx);

	prAdapter->rWifiVar.fgSapSuspendOn = fgSetSapSus;
	p2pSetSapSus(prAdapter, prNetDevPriv->ucBssIdx, fgSetSapSus);

	return 0;
} /* priv_driver_set_sap_sus */
#endif

#if CFG_SUPPORT_NCHO
int priv_driver_get_band(
	struct net_device *prNetDev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t i4BytesWritten = 0;
	uint32_t u4Band = 0;
	uint32_t u4BufLen = 0;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;

	ASSERT(prNetDev);
	if (GLUE_CHK_PR2(prNetDev, pcCommand) == FALSE)
		return -1;
	prGlueInfo = *((struct GLUE_INFO **) netdev_priv(prNetDev));

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	rStatus = kalIoctl(prGlueInfo,
			   wlanoidQueryNchoBand,
			   &u4Band, sizeof(u4Band), &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS)
		return -1;

	i4BytesWritten = kalSnprintf(pcCommand,
				     i4TotalLen,
				     CMD_GETBAND" %u",
				     u4Band);

	return i4BytesWritten;
}
#endif

struct PRIV_CMD_HANDLER priv_cmd_ext_handlers[] = {
	{
		.pcCmdStr  = CMD_SET_HAPD_AXMODE,
		.pfHandler = priv_driver_set_ap_axmode,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = set_ext_policy,
		.u4PolicySize = ARRAY_SIZE(set_ext_policy)
	},
	{
		.pcCmdStr  = GET_HOTSPOT_ANTENNA_MODE,
		.pfHandler = priv_driver_get_ap_maxnss,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(2),
		.policy    = get_ant_policy,
		.u4PolicySize = ARRAY_SIZE(get_ant_policy)
	},
	{
		.pcCmdStr  = SET_HOTSPOT_ANTENNA_MODE,
		.pfHandler = priv_driver_set_ap_maxnss,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(3),
		.policy    = set_ant_policy,
		.u4PolicySize = ARRAY_SIZE(set_ant_policy)
	},
	{
		.pcCmdStr  = SET_HOTSPOT_ANTENNA_MODE,
		.pfHandler = priv_driver_set_ap_maxnss,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = set_ext_policy,
		.u4PolicySize = ARRAY_SIZE(set_ext_policy)
	},
#if CFG_SUPPORT_P2P_ECSA
	{
		.pcCmdStr  = CMD_ECSA,
		.pfHandler = priv_driver_set_ecsa,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(3),
		.policy    = set_ecsa_policy,
		.u4PolicySize = ARRAY_SIZE(set_ecsa_policy)
	},
#endif
#if CFG_SUPPORT_TDLS
	{
		.pcCmdStr  = CMD_GET_TDLS_AVAILABLE,
		.pfHandler = priv_driver_get_tdls_available,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_GET_TDLS_WIDER_BW,
		.pfHandler = priv_driver_get_tdls_wider_bw,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_GET_TDLS_MAX_SESSION,
		.pfHandler = priv_driver_get_tdls_max_session,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_GET_TDLS_NUM_OF_SESSION,
		.pfHandler = priv_driver_get_tdls_num_of_session,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_SET_TDLS_ENABLED,
		.pfHandler = priv_driver_set_tdls_enabled,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
#endif

#if CFG_SUPPORT_IDC_CH_SWITCH
	{
		.pcCmdStr  = CMD_SET_IDC_RIL,
		.pfHandler = priv_driver_set_idc_ril_bridge,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(4),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
#endif
#ifdef CFG_SUPPORT_UWB_COEX
#if CFG_SUPPORT_UWB_COEX
	{
		.pcCmdStr  = CMD_SET_UWBCX_ENABLE,
		.pfHandler = priv_driver_set_uwbcx_enable,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(4),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
	{
		.pcCmdStr  = CMD_SET_UWBCX_PREPARE_TIME,
		.pfHandler = priv_driver_set_uwbcx_prepare,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
	{
		.pcCmdStr  = CMD_GET_UWBCX_ENABLE,
		.pfHandler = priv_driver_get_uwbcx_enable,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_GET_UWBCX_PREPARE_TIME,
		.pfHandler = priv_driver_get_uwbcx_prepare,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
#endif
#endif
#if CFG_SAP_RPS_SUPPORT
	{
		.pcCmdStr  = CMD_ENABLE_SAP_RPS,
		.pfHandler = priv_driver_enable_sap_rps,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(3),
		.policy    = rps_enable_policy
	},
	{
		.pcCmdStr  = CMD_QUERY_RPS,
		.pfHandler = priv_driver_query_rps,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL
	},
	{
		.pcCmdStr  = CMD_FORCE_SAP_RPS,
		.pfHandler = priv_driver_set_sap_rps,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(3),
		.policy    = rps_force_set_policy
	},
#endif
#if CFG_SAP_SUS_SUPPORT
	{
		.pcCmdStr  = CMD_FORCE_SAP_SUS,
		.pfHandler = priv_driver_set_sap_sus,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(3),
		.policy    = sap_sus_policy
	},
#endif
#if CFG_STAINFO_FEATURE
	{
		.pcCmdStr  = CMD_GET_STA_TRX_INFO,
		.pfHandler = priv_driver_get_sta_trx_info,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = sta_info_policy,
		.u4PolicySize = ARRAY_SIZE(sta_info_policy)
	},
#endif
	{
		.pcCmdStr  = CMD_GET_STA_DUMP,
		.pfHandler = priv_driver_get_sta_dump,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
#if CFG_SUPPORT_NCHO
	{
		.pcCmdStr  = CMD_GETBAND,
		.pfHandler = priv_driver_get_band,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
#endif
};

#if WLAN_INCLUDE_SYS
int testmode_wifi_fcc_channel(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	struct ADAPTER *prAdapter;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	int32_t i4BytesWritten = -1;
	int32_t i4Type = 0;
	uint8_t ucBssIndex __maybe_unused = wlanGetBssIdxByWdev(wdev);

	WIPHY_PRIV(wiphy, prGlueInfo);

	if (!wlanIsDriverReady(prGlueInfo, WLAN_DRV_READY_CHECK_WLAN_ON |
				WLAN_DRV_READY_CHECK_RESET)) {
		DBGLOG(REQ, WARN, "driver is not ready\n");
		return WLAN_STATUS_FAILURE;
	}

	DBGLOG(INIT, TRACE, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	prAdapter = prGlueInfo->prAdapter;
	if (i4Argc >= 2) {
		DBGLOG(REQ, TRACE, "argc %i, cmd [%s]\n", i4Argc, apcArgv[1]);
		i4BytesWritten = kstrtos32(apcArgv[1], 0, &i4Type);

		if (i4BytesWritten)
			DBGLOG(REQ, ERROR, "parse i4Type error %d\n",
					i4BytesWritten);

#if (CFG_SUPPORT_WIFI_6G == 1)
		if (i4Type == -1 || i4Type == 1) {
			DBGLOG(REQ, DEBUG,
				"Enanble 6G cap, i4Type: %d , 6g disallow option: %d\n",
				i4Type, prAdapter->fgIsHwSupport6G);
			prAdapter->fgIsHwSupport6G = TRUE;
#if CFG_SUPPORT_NAN
			prAdapter->rWifiVar.ucNanEnable6g = 1;
			wlanCfgSetUint32(prAdapter, "NanEnable6g", 1);
			wlanCfgSetUint32(prAdapter, "NanUseR4Avail",
				prAdapter->rWifiVar.ucNanUseR4AvailAttr);
			wlanCfgSetUint32(prAdapter, "NanEnableSS6g", 1);
#if CFG_SUPPORT_NAN_EXT
			nanSet6gConfig(prAdapter);
#endif
			rStatus = WLAN_STATUS_SUCCESS;
#endif
		} else if (i4Type == 0 &&
			prAdapter->ucRfTestMode == FALSE) {
			DBGLOG(REQ, DEBUG,
				"Disable 6G cap, i4Type: %d, 6g disallow option: %d\n",
				i4Type, prAdapter->fgIsHwSupport6G);
			prAdapter->fgIsHwSupport6G = FALSE;
#if CFG_SUPPORT_NAN
			prAdapter->rWifiVar.ucNanEnable6g = 0;
			wlanCfgSetUint32(prAdapter, "NanEnable6g", 0);
			wlanCfgSetUint32(prAdapter, "NanUseR4Avail",
				prAdapter->rWifiVar.ucNanUseR4AvailAttr);
#if CFG_SUPPORT_NAN_EXT
			nanSet6gConfig(prAdapter);
#endif
			rStatus = WLAN_STATUS_SUCCESS;
#endif
		}

		if (i4Type == 2 || i4Type == -1) {
			/* Disable */
			kalSetPowerLimitByIoCtrl(prGlueInfo, 0,
						 "FCC_CHANNEL", NULL);
		} else if (i4Type == 1 || i4Type == 0) {
			/* Enable */
			kalSetPowerLimitByIoCtrl(prGlueInfo, 1,
						 "FCC_CHANNEL", NULL);
		}

		/* Update supported channel list in channel table based on current
		 * country domain
		 */
		rlmDomainSendCmd(prAdapter, TRUE);
		wlanUpdateChannelTable(prGlueInfo);
		if (IS_BSS_INDEX_AIS(prAdapter, ucBssIndex))
			aisFsmUpdateChnlList(prAdapter, ucBssIndex);

		if (rStatus != WLAN_STATUS_SUCCESS)
			DBGLOG(INIT, ERROR, "fail 0x%x\n", rStatus);
#else
		DBGLOG(REQ, ERROR, "invalid cmd due to no support for 6G\n");
			return WLAN_STATUS_FAILURE;
#endif
	} else {
		DBGLOG(REQ, ERROR, "fail invalid data\n");
		rStatus = WLAN_STATUS_INVALID_DATA;
	}
	return rStatus;
}

int testmode_wifi_safe_mode(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	int32_t i4BytesWritten = -1;
	uint8_t ucType = 0;

	WIPHY_PRIV(wiphy, prGlueInfo);

	if (!wlanIsDriverReady(prGlueInfo, WLAN_DRV_READY_CHECK_WLAN_ON |
				WLAN_DRV_READY_CHECK_RESET)) {
		DBGLOG(REQ, WARN, "driver is not ready\n");
		return WLAN_STATUS_FAILURE;
	}

	DBGLOG(INIT, TRACE, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc >= 2) {
		DBGLOG(REQ, TRACE, "argc %i, cmd [%s]\n", i4Argc, apcArgv[1]);
		i4BytesWritten = kalkStrtou8(apcArgv[1], 0, &ucType);
		if (i4BytesWritten)
			DBGLOG(REQ, ERROR, "parse ucType error %d\n",
					i4BytesWritten);

#if (CFG_SUPPORT_WIFI_6G == 1)
		/* SETWSECINFO 1 or 0 */
		if (ucType == 1) {
			prGlueInfo->prAdapter->fgEn6eSafeMode = TRUE;
			prGlueInfo->prAdapter->fg6eOffSpecNotShow = FALSE;
			rStatus = rsnSetCountryCodefor6g(prGlueInfo->prAdapter, 1);
		} else if (ucType == 0) {
			prGlueInfo->prAdapter->fgEn6eSafeMode = FALSE;
			rStatus = rsnSetCountryCodefor6g(prGlueInfo->prAdapter, 0);

			if (prGlueInfo->prAdapter->ucRfTestMode == FALSE) {
				prGlueInfo->prAdapter->fg6eOffSpecNotShow = TRUE;
				DBGLOG(RSN, INFO, "Filter out out-of-spec 6G AP\n");
			}
		}

		if (rStatus != WLAN_STATUS_SUCCESS)
			DBGLOG(INIT, ERROR, "fail 0x%x\n", rStatus);
#else
		DBGLOG(REQ, ERROR, "invalid cmd due to no support for 6G\n");
		return WLAN_STATUS_FAILURE;
#endif
	} else {
		DBGLOG(REQ, ERROR, "fail invalid data\n");
		rStatus = WLAN_STATUS_INVALID_DATA;
	}
	return rStatus;
}
#endif

#if CFG_SUPPORT_SCAN_LOG

int
priv_driver_set_beacon_recv(struct wiphy *wiphy, uint8_t enable)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	uint8_t reportBeaconEn;
	uint32_t u4BufLen;

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (!prGlueInfo) {
		DBGLOG(INIT, ERROR,
			"[SWIPS] Failed to get prGlueInfo from wiphy\n");
		return -EINVAL;
	}

	reportBeaconEn = enable;

	return kalIoctl(prGlueInfo,
		wlanoidSetBeaconRecv,
		&reportBeaconEn, sizeof(uint8_t),
		&u4BufLen);
}

int testmode_set_bcn_recv_start(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct AIS_FSM_INFO *prAisFsmInfo;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo == NULL || prGlueInfo->prAdapter == NULL)
		return -EINVAL;

	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIndex)) {
		DBGLOG(REQ, ERROR, "invalid BssIndex %d\n", ucBssIndex);
		return -EINVAL;
	}

	prAisFsmInfo = aisGetAisFsmInfo(
		prGlueInfo->prAdapter,
		ucBssIndex);

	/* return abort reason if connecting */
	if (prAisFsmInfo->eCurrentState == AIS_STATE_SEARCH ||
		prAisFsmInfo->eCurrentState == AIS_STATE_REQ_CHANNEL_JOIN ||
		prAisFsmInfo->eCurrentState == AIS_STATE_JOIN) {
		DBGLOG(INIT, WARN,
			   "Dont start SWIPS when connecting\n");

		return mtk_cfg80211_process_str_cmd_reply(
			wiphy, "FAIL_CONNECT_STARTS",
			strlen("FAIL_CONNECT_STARTS") + 1);
	}

	/* return abort reason if connecting */
	if (prAisFsmInfo->eCurrentState == AIS_STATE_SCAN ||
		prAisFsmInfo->eCurrentState == AIS_STATE_ONLINE_SCAN ||
		prAisFsmInfo->eCurrentState == AIS_STATE_LOOKING_FOR) {
		DBGLOG(INIT, WARN,
			"Dont start SWIPS when scanning\n");

		return mtk_cfg80211_process_str_cmd_reply(
			wiphy, "FAIL_SCAN_STARTS",
			strlen("FAIL_SCAN_STARTS") + 1);
	}

	rStatus = priv_driver_set_beacon_recv(wiphy, TRUE);

	DBGLOG(REQ, DEBUG, "rStatus=%d\n", rStatus);

	return rStatus;
}

int testmode_set_bcn_recv_stop(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	return priv_driver_set_beacon_recv(wiphy, FALSE);
}
#endif

#ifdef CFG_MTK_CONNSYS_DEDICATED_LOG_PATH
int testmode_set_debug_level(struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	struct GLUE_INFO *prGlueInfo = NULL;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct CMD_CONNSYS_FW_LOG rFwLogCmd;
	uint32_t u4BufLen = 0;
	int32_t u4LogLevel = ENUM_WIFI_LOG_LEVEL_DEFAULT;
	uint8_t ucInput = 0;

	WIPHY_PRIV(wiphy, prGlueInfo);

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(INIT, TRACE, "Set log level: %d\n", *apcArgv[1]);

	kalkStrtou8(apcArgv[1], 0, &ucInput);

	kalMemZero(&rFwLogCmd, sizeof(rFwLogCmd));
	rFwLogCmd.fgEarlySet = FALSE;

	switch (ucInput) {
	case 1:
		DBGLOG(REQ, DEBUG, "DRV log: Default, FW log: OFF\n");

		u4LogLevel = ENUM_WIFI_LOG_LEVEL_DEFAULT;
		wlanDbgSetLogLevelImpl(prGlueInfo->prAdapter,
			   ENUM_WIFI_LOG_LEVEL_VERSION_V1,
			   ENUM_WIFI_LOG_MODULE_DRIVER,
			   u4LogLevel);

		rFwLogCmd.fgCmd = FW_LOG_CMD_SET_LEVEL;
		rFwLogCmd.fgValue = u4LogLevel;
		kalIoctl(prGlueInfo,
			connsysFwLogControl,
			&rFwLogCmd,
			sizeof(struct CMD_CONNSYS_FW_LOG),
			&u4BufLen);

		rFwLogCmd.fgCmd = FW_LOG_CMD_ON_OFF;
		rFwLogCmd.fgValue = 0; /* OFF */
		kalIoctl(prGlueInfo,
			connsysFwLogControl,
			&rFwLogCmd,
			sizeof(struct CMD_CONNSYS_FW_LOG),
			&u4BufLen);

		rStatus = WLAN_STATUS_SUCCESS;

		break;
	case 2:
		DBGLOG(REQ, DEBUG, "DRV log: Default, FW log: Default\n");

		u4LogLevel = ENUM_WIFI_LOG_LEVEL_DEFAULT;
		wlanDbgSetLogLevelImpl(prGlueInfo->prAdapter,
			   ENUM_WIFI_LOG_LEVEL_VERSION_V1,
			   ENUM_WIFI_LOG_MODULE_DRIVER,
			   u4LogLevel);

		rFwLogCmd.fgCmd = FW_LOG_CMD_ON_OFF;
		rFwLogCmd.fgValue = 1; /* ON */
		kalIoctl(prGlueInfo,
			connsysFwLogControl,
			&rFwLogCmd,
			sizeof(struct CMD_CONNSYS_FW_LOG),
			&u4BufLen);

		rFwLogCmd.fgCmd = FW_LOG_CMD_SET_LEVEL;
		rFwLogCmd.fgValue = u4LogLevel;
		kalIoctl(prGlueInfo,
			connsysFwLogControl,
			&rFwLogCmd,
			sizeof(struct CMD_CONNSYS_FW_LOG),
			&u4BufLen);

		rStatus = WLAN_STATUS_SUCCESS;

		break;
	case 3:
		DBGLOG(REQ, DEBUG, "DRV log: More, FW log: More\n");

		u4LogLevel = ENUM_WIFI_LOG_LEVEL_MORE;
		wlanDbgSetLogLevelImpl(prGlueInfo->prAdapter,
			   ENUM_WIFI_LOG_LEVEL_VERSION_V1,
			   ENUM_WIFI_LOG_MODULE_DRIVER,
			   u4LogLevel);

		rFwLogCmd.fgCmd = FW_LOG_CMD_ON_OFF;
		rFwLogCmd.fgValue = 1; /* ON */
		kalIoctl(prGlueInfo,
			connsysFwLogControl,
			&rFwLogCmd,
			sizeof(struct CMD_CONNSYS_FW_LOG),
			&u4BufLen);

		rFwLogCmd.fgCmd = FW_LOG_CMD_SET_LEVEL;
		rFwLogCmd.fgValue = u4LogLevel;
		kalIoctl(prGlueInfo,
			connsysFwLogControl,
			&rFwLogCmd,
			sizeof(struct CMD_CONNSYS_FW_LOG),
			&u4BufLen);

		 rStatus = WLAN_STATUS_SUCCESS;

		break;
	default:
		DBGLOG(REQ, WARN, "Invalid log level.\n");
		rStatus =  -EOPNOTSUPP;
		break;
	}

	return rStatus;
}
#endif

/*----------------------------------------------------------------------------*/
/*!
 * \brief This routine is called to set Domain Info with blocked channels.
 *        wpa_supplicant uses SET_INDOOR_CHANNELS <channel num> <channels ...>
 *        to send channels it wants to block. After receiving these channels,
 *        we copy current domain info into blockedDomain and revise it. In our
 *        design, we update 6 sub domains to FW. Since the number of sub
 *        domains is only 6, we can only trim each sub domain from the begin or
 *        the end but divide one sub domain into two. For example, if we want
 *        to block <40> in sub domain <36,40,44,48>, it results in <36> because
 *        we don't have another sub domain to keep <44,48>.
 *
 * \param[in] prAdapter Pointer to the Adapter structure.
 * \param[in] pvSetBuffer A pointer to the buffer of blocked channels.
 * \param[in] u4SetBufferLen The length of the set buffer.
 * \param[out] pu4SetInfoLen If the call is successful, returns the number of
 *                           bytes read from the set buffer. If the call failed
 *                           due to invalid length of the set buffer, returns
 *                           the amount of storage needed.
 *
 * \retval WLAN_STATUS_SUCCESS
 * \retval WLAN_STATUS_FAILURE
 */
/*----------------------------------------------------------------------------*/
uint32_t
wlanoidSetBlockIndoorChs(struct ADAPTER *prAdapter,
			 void *pvSetBuffer, uint32_t u4SetBufferLen,
			 uint32_t *pu4SetInfoLen)
{
	struct DOMAIN_INFO_ENTRY *prBlockedDomain;
	struct DOMAIN_SUBBAND_INFO *prSubBand;
	uint8_t *blocked, numBlocked;
	uint8_t newFirstCh, numNewDomain;
	uint8_t i, j, k, ch, isBlocked;

	prBlockedDomain = &prAdapter->rBlockedDomainInfo;

	/* Copy current domain info to modify */
	if (prAdapter->prDomainInfo == NULL) {
		DBGLOG(REQ, WARN,
		       "Cant block channels due to NULL prDomainInfo\n");
		return WLAN_STATUS_INVALID_DATA;
	}
	kalMemCopy(prBlockedDomain, prAdapter->prDomainInfo,
		   sizeof(struct DOMAIN_INFO_ENTRY));

	numBlocked = u4SetBufferLen;
	blocked = (uint8_t *) pvSetBuffer;

	for (i = 0; i < MAX_SUBBAND_NUM; i++) {
		numNewDomain = 0;
		newFirstCh = 0;
		prSubBand = &prBlockedDomain->rSubBand[i];
		if (prSubBand->ucBand != BAND_5G)
			continue;

		for (j = 0; j < prSubBand->ucNumChannels; j++) {
			ch = prSubBand->ucFirstChannelNum + 4 * j;
			isBlocked = FALSE;
			for (k = 0; k < numBlocked; k++) {
				if (ch == blocked[k]) {
					isBlocked = TRUE;
					break;
				}
			}
			if (isBlocked == FALSE && newFirstCh == 0) {
				newFirstCh = ch;
				numNewDomain++;
			} else if (isBlocked == FALSE)
				numNewDomain++;
			else if (isBlocked == TRUE && newFirstCh == 0)
				continue;
			else if (isBlocked == TRUE)
				break;
		}

		prSubBand->ucFirstChannelNum = newFirstCh;
		prSubBand->ucNumChannels = numNewDomain;
		DBGLOG(REQ, TRACE, "Set First ch = %d and num = %d\n",
		       prSubBand->ucFirstChannelNum, prSubBand->ucNumChannels);
	}

	rlmDomainSendDomainInfoCmd(prAdapter);
	wlanUpdateChannelTable(prAdapter->prGlueInfo);
	return WLAN_STATUS_SUCCESS;
}

int
testmode_set_indoor_ch(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t *blockedChs;
	uint8_t numBlockedChs = 0;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter;
	struct REG_INFO *prRegInfo;
	uint32_t u4BufLen;
	int i, j;

	DBGLOG(INIT, TRACE, "SET_INDOOR_CHANNELS with cmd: %s\n", pcCommand);

	WIPHY_PRIV(wiphy, prGlueInfo);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (!prGlueInfo) {
		DBGLOG(INIT, ERROR,
		       "Failed to get prGlueInfo from wiphy\n");
		return -EINVAL;
	}
	prAdapter = prGlueInfo->prAdapter;
	prRegInfo = &prGlueInfo->rRegInfo;

	if (kalkStrtou8(apcArgv[1], 0, &numBlockedChs))
		DBGLOG(REQ, LOUD, "parse %s error\n", apcArgv[1]);

	/* Reset domain info to country code default */
	if (numBlockedChs == 0) {
		uint8_t country[2] = {0};

		prRegInfo->eRegChannelListMap = REG_CH_MAP_COUNTRY_CODE;
		country[0] = (prAdapter->rWifiVar.u2CountryCode
				& 0xff00) >> 8;
		country[1] = prAdapter->rWifiVar.u2CountryCode
				& 0x00ff;

		return kalIoctl(prGlueInfo, wlanoidSetCountryCode,
				country, 2, &u4BufLen);
	}

	blockedChs = kalMemAlloc(sizeof(int8_t) * numBlockedChs,
				 VIR_MEM_TYPE);
	prRegInfo->eRegChannelListMap = REG_CH_MAP_BLOCK_INDOOR;
	for (i = 0, j = 0; i < numBlockedChs; i++) {
		if (kalkStrtou8(apcArgv[i + 2], 0, &(blockedChs[j])))
			DBGLOG(REQ, LOUD, "err parse ch %s\n", apcArgv[i + 2]);

		if (!kalIsValidChnl(prGlueInfo, blockedChs[j], BAND_5G)) {
			DBGLOG(INIT, DEBUG, "Skip blocked CH: %d\n",
				blockedChs[j]);
			continue;
		}

		j++;
	}
	numBlockedChs = j;

	return kalIoctl(prGlueInfo, wlanoidSetBlockIndoorChs,
			blockedChs, numBlockedChs, &u4BufLen);
}

#if CFG_SUPPORT_LLW_SCAN && (CFG_EXT_VERSION < 3)
uint32_t wlanoidSetScanParam(struct ADAPTER *prAdapter,
			    void *pvSetBuffer,
			    uint32_t u4SetBufferLen,
			    uint32_t *pu4SetInfoLen)
{
	struct PARAM_SCAN *param;
	struct AIS_FSM_INFO *ais;
	uint8_t ucBssIndex = 0;

	if (!prAdapter) {
		DBGLOG(REQ, ERROR, "prAdapter is NULL\n");
		return WLAN_STATUS_ADAPTER_NOT_READY;
	}

	if (!pvSetBuffer) {
		DBGLOG(REQ, ERROR, "pvGetBuffer is NULL\n");
		return WLAN_STATUS_INVALID_DATA;
	}

	ucBssIndex = GET_IOCTL_BSSIDX(prAdapter);
	if (!IS_BSS_INDEX_AIS(prAdapter, ucBssIndex)) {
		DBGLOG(REQ, ERROR, "invalid BssIndex %d\n", ucBssIndex);
		return WLAN_STATUS_INVALID_DATA;
	}

	ais = aisGetAisFsmInfo(prAdapter, ucBssIndex);
	param = (struct PARAM_SCAN *) pvSetBuffer;

	if (ais->ucLatencyMode == 3) {
		DBGLOG(OID, DEBUG,
			"LATENCY_CRT_DATA = 3, not apply SET_DWELL_TIME\n");
		return WLAN_STATUS_SUCCESS;
	}

	if (param->ucDfsChDwellTimeMs != 0)
		ais->ucDfsChDwellTimeMs = param->ucDfsChDwellTimeMs;
	else
		ais->ucDfsChDwellTimeMs = 0;

	if (param->ucNonDfsChDwellTimeMs != 0)
		ais->ucNonDfsChDwellTimeMs = param->ucNonDfsChDwellTimeMs;
	else
		ais->ucNonDfsChDwellTimeMs = 0;

	ais->u2OpChStayTimeMs = param->u2OpChStayTimeMs;

	if (param->ucNonDfsChDwellTimeMs != 0) {
		ais->ucPerScanChannelCnt =
			param->u2OpChAwayTimeMs / param->ucNonDfsChDwellTimeMs;
	} else
		ais->ucPerScanChannelCnt = 0;

	DBGLOG(OID, DEBUG,
		"DFS(%d->%d), non-DFS(%d->%d), OpChTime(%d %d), PerScanCh(%d)\n",
		param->ucDfsChDwellTimeMs,
		ais->ucDfsChDwellTimeMs,
		param->ucNonDfsChDwellTimeMs,
		ais->ucNonDfsChDwellTimeMs,
		ais->u2OpChStayTimeMs,
		param->u2OpChAwayTimeMs,
		ais->ucPerScanChannelCnt);

	return WLAN_STATUS_SUCCESS;
}

uint32_t wlanoidSetLatencyCrtData(struct ADAPTER *prAdapter,
			    void *pvSetBuffer,
			    uint32_t u4SetBufferLen,
			    uint32_t *pu4SetInfoLen)
{
	uint32_t *pu4Mode;
	struct AIS_FSM_INFO *ais;
	uint8_t ucBssIndex = 0;

	if (!prAdapter) {
		DBGLOG(REQ, ERROR, "prAdapter is NULL\n");
		return WLAN_STATUS_ADAPTER_NOT_READY;
	}

	if (!pvSetBuffer) {
		DBGLOG(REQ, ERROR, "pvGetBuffer is NULL\n");
		return WLAN_STATUS_INVALID_DATA;
	}

	ucBssIndex = GET_IOCTL_BSSIDX(prAdapter);
	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIndex)) {
		DBGLOG(REQ, ERROR, "invalid BssIndex %d\n", ucBssIndex);
		return WLAN_STATUS_INVALID_DATA;
	}

	ais = aisGetAisFsmInfo(prAdapter, ucBssIndex);
	pu4Mode = (uint32_t *) pvSetBuffer;

	/* Mode 2: Restrict full roam scan triggered by Firmware
	*          due to low RSSI.
	*  Mode 3: Restrict off channel time due to full scan to < 40ms
	*/

	if (ais->ucLatencyCrtDataMode == WIFI_LATENCY_MODE_SCAN) {
		ais->ucDfsChDwellTimeMs = 60;
		ais->ucNonDfsChDwellTimeMs = 40;
		ais->u2OpChStayTimeMs = 100;
		
		ais->ucPerScanChannelCnt = 1;
	} else if (ais->ucLatencyMode == 0) {
		ais->ucDfsChDwellTimeMs = 0;
		ais->ucNonDfsChDwellTimeMs = 0;
		ais->u2OpChStayTimeMs = 0;
		ais->ucPerScanChannelCnt = 0;
	}

	DBGLOG(REQ, INFO,
		"Latency Mode[%d][%d],(dfs,non-dfs,Op,PerCh)=(%d,%d,%d,%d)\n",
		ais->ucLatencyMode,
		ais->ucLatencyCrtDataMode,
		ais->ucDfsChDwellTimeMs,
		ais->ucNonDfsChDwellTimeMs,
		ais->u2OpChStayTimeMs,
		ais->ucPerScanChannelCnt);
		
	return WLAN_STATUS_SUCCESS;
}

int testmode_set_scan_param(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	uint32_t u4SetInfoLen = 0;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct PARAM_SCAN param;
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);

	WIPHY_PRIV(wiphy, prGlueInfo);

	/*ex: wpa_cli driver SET_DWELL_TIME W X Y Z*/
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc != 5) {
		DBGLOG(REQ, ERROR,
			"Error input parameters(%d):%s\n", i4Argc, pcCommand);
		return WLAN_STATUS_INVALID_DATA;
	}

	kalMemZero(&param, sizeof(struct PARAM_SCAN));

	if (kalkStrtou8(apcArgv[1], 0, &param.ucDfsChDwellTimeMs)) {
		DBGLOG(REQ, LOUD, "DfsDwellTime parse %s err\n", apcArgv[1]);
		return WLAN_STATUS_INVALID_DATA;
	}

	if (kalkStrtou16(apcArgv[2], 0, &param.u2OpChStayTimeMs)) {
		DBGLOG(REQ, LOUD, "OpChStayTimeMs parse %s err\n", apcArgv[2]);
		return WLAN_STATUS_INVALID_DATA;
	}

	if (kalkStrtou8(apcArgv[3], 0, &param.ucNonDfsChDwellTimeMs)) {
		DBGLOG(REQ, LOUD,
			"NonDfsDwellTimeMs parse %s err\n", apcArgv[3]);
		return WLAN_STATUS_INVALID_DATA;
	}

	if (kalkStrtou16(apcArgv[4], 0, &param.u2OpChAwayTimeMs)) {
		DBGLOG(REQ, LOUD, "OpChAwayTimeMs parse %s err\n", apcArgv[4]);
		return WLAN_STATUS_INVALID_DATA;
	}

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSetScanParam,
			&param, sizeof(struct PARAM_SCAN),
			&u4SetInfoLen, ucBssIndex);

	if (rStatus != WLAN_STATUS_SUCCESS)
		DBGLOG(INIT, ERROR,
		       "SET_SCAN_PARAM fail 0x%x\n", rStatus);
	else
		DBGLOG(INIT, TRACE,
		       "SET_SCAN_PARAM successed\n");

	return rStatus;
}

int testmode_set_latency_crt_data(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0, i4Ret = -1, i4CmdLen = 0;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint32_t u4SetInfoLen = 0, u4Mode = 0;
	int8_t *pcmd = NULL;
	struct GLUE_INFO *prGlueInfo = NULL;
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);
	struct AIS_FSM_INFO *ais;
	uint8_t ucBssIndex = 0;
	WIPHY_PRIV(wiphy, prGlueInfo);

	/* Since the pcCommand would be seperated by
	 * wlanCfgParseArgument, we should copy original pcCommand first.
	 */
	i4CmdLen = i4TotalLen + 1;
	pcmd = (int8_t*) kalMemAlloc(i4CmdLen, VIR_MEM_TYPE);
	if (!pcmd) {
		DBGLOG(REQ, ERROR, "kalMemAlloc failed!\n");
		return WLAN_STATUS_FAILURE;
	}

	ais = aisGetAisFsmInfo(prGlueInfo->prAdapter, ucBssIndex);
	if (!ais) {
		DBGLOG(REQ, ERROR, "ais failed!\n");
		kalMemFree(pcmd, VIR_MEM_TYPE, i4CmdLen);
		return WLAN_STATUS_FAILURE;
	}

	kalMemZero(pcmd, i4CmdLen);
	kalMemCopy(pcmd, pcCommand, i4TotalLen);
	pcmd[i4CmdLen - 1] = '\0';

	/*ex: wpa_cli driver SET_LATENCY_CRT_DATA X */
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc != 2) {
		DBGLOG(REQ, ERROR,
			"Error input parameters(%d):%s\n", i4Argc, pcCommand);
		if (pcmd)
			kalMemFree(pcmd, VIR_MEM_TYPE, i4CmdLen);
		return WLAN_STATUS_INVALID_DATA;
	}

	i4Ret = kalkStrtou32(apcArgv[1], 0, &u4Mode);
	if (i4Ret) {
		DBGLOG(REQ, ERROR, "Set Latency crt mode parse error %d\n",
			i4Ret);
		if (pcmd)
			kalMemFree(pcmd, VIR_MEM_TYPE, i4CmdLen);
		return WLAN_STATUS_FAILURE;
	}

	/* Check whether current latency mode is in higher level */
	ais->ucLatencyCrtDataMode = u4Mode;
	ais->ucLatencyMode = ais->ucLatencyWifiMode > ais->ucLatencyCrtDataMode?
		ais->ucLatencyWifiMode : ais->ucLatencyCrtDataMode;

	if (ais->ucLatencyMode != ais->ucLatencyCrtDataMode) {
		DBGLOG(INIT, INFO,
			"Latency Mode didn't change[%d][%d]!\n",
			ais->ucLatencyMode, ais->ucLatencyCrtDataMode);
		goto exit;
	}

	/* Do further scan handling for mode 2 and mode 3,
	 * reset if u4Mode == 0
	 */
	if (u4Mode >= 2 || u4Mode == 0) {
		wlanChipConfigWithType(prGlueInfo->prAdapter,
			pcmd, 22, CHIP_CONFIG_TYPE_WO_RESPONSE);

		rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSetLatencyCrtData,
			&u4Mode, sizeof(uint32_t),
			&u4SetInfoLen, ucBssIndex);

		if (rStatus != WLAN_STATUS_SUCCESS)
			DBGLOG(INIT, ERROR,
				"SET_CRT_DATA fail 0x%x\n", rStatus);
		else
			DBGLOG(INIT, TRACE,
				"SET_CRT_DATA successed\n");
	} else {
		/* for mode 1 */
		wlanChipConfigWithType(prGlueInfo->prAdapter,
			pcmd, 22, CHIP_CONFIG_TYPE_WO_RESPONSE);
		rStatus = WLAN_STATUS_SUCCESS;
	}
exit:
	if (pcmd)
		kalMemFree(pcmd, VIR_MEM_TYPE, i4CmdLen);

	return rStatus;
}
#endif

int testmode_set_ap_sus(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
#if CFG_SAP_SUS_SUPPORT
	if (!wiphy || !wdev)
		return -EINVAL;

	return priv_driver_set_sap_sus(wdev->netdev, pcCommand, i4TotalLen);
#else
	DBGLOG(REQ, WARN, "not support\n");
	return -EOPNOTSUPP;
#endif
}

int testmode_get_sta_trx_info(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
#if CFG_STAINFO_FEATURE
	int i4ReturnValue;
	if (!wiphy || !wdev)
		return -EINVAL;
	i4ReturnValue =
		__priv_driver_get_sta_trx_info(wdev->netdev, pcCommand,
					i4TotalLen, TRUE);
	if (i4ReturnValue >= 0)
		return 0;
	else
		return i4ReturnValue;
#else
	DBGLOG(REQ, WARN, "not support\n");
	return -EOPNOTSUPP;
#endif
}

int testmode_set_ap_rps(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
#if CFG_SAP_RPS_SUPPORT
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	struct ADAPTER *prAdapter = NULL;
	u_int8_t fgSetSapRps = 0;
	u_int8_t ucBssIdx, ucRoleIdx;
	OS_SYSTIME now;
	OS_SYSTIME period;
	struct BSS_INFO *prP2pBssInfo = (struct BSS_INFO *) NULL;

	WIPHY_PRIV(wiphy, prGlueInfo);

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (!prGlueInfo)
		return -EOPNOTSUPP;

	DBGLOG(REQ, WARN, "SET_AP_RPS cmd check ok\n");
	kalkStrtou8(apcArgv[1], 0, &fgSetSapRps);

	prAdapter = prGlueInfo->prAdapter;
	if (!prAdapter ||
		prAdapter->rWifiVar.fgSapSuspendOn == 1)
		return -EOPNOTSUPP;

	GET_BOOT_SYSTIME(&now);
	period = now;

	/* get Bss Index from ndev */
	if (mtk_Netdev_To_RoleIdx(prGlueInfo, wdev->netdev, &ucRoleIdx) != 0)
		return -1;
	if (p2pFuncRoleToBssIdx(prGlueInfo->prAdapter, ucRoleIdx, &ucBssIdx) !=
		WLAN_STATUS_SUCCESS)
		return -1;
	prP2pBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter, ucBssIdx);
	prAdapter->rWifiVar.fgSapRpsEnable = fgSetSapRps;
	if (fgSetSapRps == 0) {
		prAdapter->rWifiVar.u4RpsStopTime = now;
		p2pSetSapRps(prAdapter, fgSetSapRps, 3, ucBssIdx);
	} else if (fgSetSapRps == 1) {
		period =
			(period -
			prAdapter->rWifiVar.u4RpsStopTime) *
			MSEC_PER_SEC / KAL_HZ;
		DBGLOG(REQ, LOUD, "rps stop period %u and ap state %u\n",
			period, prP2pBssInfo->eConnectionState);
		if ((period <= 5000 &&
			(prAdapter->rWifiVar.u4RpsMeetTime >=
			prAdapter->rWifiVar.u4RpsTriggerTime)) ||
			(prP2pBssInfo->eConnectionState ==
			MEDIA_STATE_DISCONNECTED))
			p2pSetSapRps(prAdapter, TRUE,
				prAdapter->rWifiVar.ucSapRpsPhase,
				ucBssIdx);
		else
			prAdapter->rWifiVar.u4RpsMeetTime = 0;
	}

	DBGLOG(REQ, LOUD, "fgSapRpsEnable %u\n",
		prAdapter->rWifiVar.fgSapRpsEnable);
	return WLAN_STATUS_SUCCESS;
#else
	DBGLOG(REQ, WARN, "not support GETSTAINFO\n");
	return -EOPNOTSUPP;
#endif
}

int testmode_set_rps_param(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
#if CFG_SAP_RPS_SUPPORT
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	struct ADAPTER *prAdapter = NULL;
	uint32_t u4SetSapIps = 0, u4SapThreshldTime = 0, u4Ret = 0;
	uint8_t  ucSapPhase = 0, ucSapStatus = 0;

	WIPHY_PRIV(wiphy, prGlueInfo);

	DBGLOG(REQ, LOUD, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, LOUD, "argc is %i\n", i4Argc);

	if (!prGlueInfo)
		return -EOPNOTSUPP;

	DBGLOG(REQ, WARN, "SET_AP_RPS cmd check ok\n");

	u4Ret = kalkStrtou32(apcArgv[1], 0, &u4SetSapIps);
	if (u4Ret)
		DBGLOG(REQ, LOUD, "parse u4SetSapIps error u4Ret=%d\n", u4Ret);
	u4Ret = kalkStrtou8(apcArgv[2], 0, &ucSapPhase);
	if (u4Ret)
		DBGLOG(REQ, LOUD, "parse ucSapPhase error u4Ret=%d\n", u4Ret);
	u4Ret = kalkStrtou32(apcArgv[3], 0, &u4SapThreshldTime);
	if (u4Ret)
		DBGLOG(REQ, LOUD, "parse u4SapThreshldTime error u4Ret=%d\n", u4Ret);
	u4Ret = kalkStrtou8(apcArgv[4], 0, &ucSapStatus);
	if (u4Ret)
		DBGLOG(REQ, LOUD, "parse ucSapStatus error u4Ret=%d\n", u4Ret);

	prAdapter = prGlueInfo->prAdapter;
	if (!prAdapter)
		return -EOPNOTSUPP;

	prAdapter->rWifiVar.u4RpsInpktThresh = u4SetSapIps;
	prAdapter->rWifiVar.ucSapRpsPhase = ucSapPhase;
	prAdapter->rWifiVar.u4RpsTriggerTime = u4SapThreshldTime* 1000;
	prAdapter->rWifiVar.ucSapRpsStatus = ucSapStatus;

	DBGLOG(REQ, LOUD, "fgSapRpsEnable %u\n",
		prAdapter->rWifiVar.fgSapRpsEnable);
	return WLAN_STATUS_SUCCESS;
#else
	DBGLOG(REQ, WARN, "not support GETSTAINFO\n");
	return -EOPNOTSUPP;
#endif
}

#if CFG_SUPPORT_MANIPULATE_TID
int testmode_manipulate_tid(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	uint32_t u4SetInfoLen = 0;
	struct GLUE_INFO *prGlueInfo;
	struct PARAM_MANIUPLATE_TID param = { 0 };

	WIPHY_PRIV(wiphy, prGlueInfo);

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc != 4) {
		DBGLOG(REQ, ERROR,
			"Error input parameters(%d):%s\n", i4Argc, pcCommand);
		return WLAN_STATUS_INVALID_DATA;
	}

	if (kalkStrtou8(apcArgv[1], 0, &param.ucMode))
		DBGLOG(REQ, LOUD, "Mode parse %s error\n", apcArgv[1]);

	if (kalkStrtou8(apcArgv[3], 0, &param.ucTid))
		DBGLOG(REQ, LOUD, "Tid parse %s error\n", apcArgv[3]);

	rStatus = kalIoctl(prGlueInfo, wlanoidManipulateTid,
			&param, sizeof(struct PARAM_MANIUPLATE_TID),
			&u4SetInfoLen);

	if (rStatus != WLAN_STATUS_SUCCESS)
		DBGLOG(INIT, ERROR,
		       "SET_TID fail 0x%x\n", rStatus);
	else
		DBGLOG(INIT, TRACE,
		       "SET_TID successed\n");

	return rStatus;
}
#endif /* CFG_SUPPORT_MANIPULATE_TID */

#if CFG_SUPPORT_NCHO
int testmode_set_ncho_roam_trigger(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	int32_t i4Param = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Ret = -1;
	uint32_t u4SetInfoLen = 0;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;

	WIPHY_PRIV(wiphy, prGlueInfo);

	DBGLOG(INIT, TRACE, "NCHO command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc >= 2) {
		DBGLOG(REQ, TRACE, "NCHO argc is %i, %s\n", i4Argc, apcArgv[1]);
		i4Ret = kalkStrtos32(apcArgv[1], 0, &i4Param);
		if (i4Ret) {
			DBGLOG(REQ, ERROR, "NCHO parse u4Param error %d\n",
			       i4Ret);
			return WLAN_STATUS_INVALID_DATA;
		}

		DBGLOG(INIT, TRACE, "NCHO set roam trigger cmd %d\n", i4Param);
		rStatus = kalIoctl(prGlueInfo, wlanoidSetNchoRoamTrigger,
				   &i4Param, sizeof(int32_t), &u4SetInfoLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			DBGLOG(INIT, ERROR, "NCHO set roam trigger fail 0x%x\n",
			       rStatus);
		else
			DBGLOG(INIT, TRACE,
			       "NCHO set roam trigger successed\n");
	} else {
		DBGLOG(REQ, ERROR, "NCHO set failed\n");
		rStatus = WLAN_STATUS_INVALID_DATA;
	}
	return rStatus;
}

int testmode_get_ncho_roam_trigger(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	int32_t i4BytesWritten = -1;
	int32_t i4Param = 0;
	uint32_t u4BufLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct CMD_HEADER cmdV1Header;
	struct GLUE_INFO *prGlueInfo = NULL;
	char buf[512];
	WIPHY_PRIV(wiphy, prGlueInfo);

	DBGLOG(INIT, TRACE, "NCHO command is %s\n", pcCommand);

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc >= 2) {
		DBGLOG(REQ, ERROR, "NCHO error input parameter %d\n", i4Argc);
		return rStatus;
	}

	rStatus = kalIoctl(prGlueInfo, wlanoidQueryNchoRoamTrigger,
			   &cmdV1Header, sizeof(cmdV1Header), &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(INIT, ERROR,
		       "NCHO wlanoidQueryNchoRoamTrigger fail 0x%x\n", rStatus);
		return rStatus;
	}

	i4BytesWritten = kalkStrtou32(cmdV1Header.buffer, 0, &i4Param);
	if (i4BytesWritten) {
		DBGLOG(REQ, ERROR, "NCHO parse u4Param error %d!\n",
		       i4BytesWritten);
		return WLAN_STATUS_NOT_INDICATING;
	}

	i4Param = RCPI_TO_dBm(i4Param);		/* RCPI to DB */
	i4BytesWritten = snprintf(buf, 512,
		CMD_NCHO_ROAM_TRIGGER_GET" %d", i4Param);
	if (i4BytesWritten < 0) {
		DBGLOG(INIT, ERROR, "Error writing to buffer\n");
		return WLAN_STATUS_FAILURE;
	} else if (i4BytesWritten >= 512) {
		DBGLOG(INIT, ERROR, "Buffer too small\n");
		return WLAN_STATUS_BUFFER_TOO_SHORT;
	}

	DBGLOG(INIT, DEBUG, "NCHO query RoamTrigger is [%s][%s]\n",
		cmdV1Header.buffer, pcCommand);

	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		buf, i4BytesWritten + 1);
}

int testmode_set_ncho_roam_delta(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	int32_t i4Param = 0;
	uint32_t u4SetInfoLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Ret = -1;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;

	WIPHY_PRIV(wiphy, prGlueInfo);

	DBGLOG(INIT, TRACE, "NCHO command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc >= 2) {
		DBGLOG(REQ, TRACE, "NCHO argc is %i, %s\n", i4Argc, apcArgv[1]);
		i4Ret = kalkStrtos32(apcArgv[1], 0, &i4Param);
		if (i4Ret) {
			DBGLOG(REQ, ERROR,
			       "NCHO parse u4Param error %d\n", i4Ret);
			return WLAN_STATUS_INVALID_DATA;
		}

		DBGLOG(INIT, TRACE, "NCHO set roam delta cmd %d\n", i4Param);
		rStatus = kalIoctl(prGlueInfo, wlanoidSetNchoRoamDelta,
				   &i4Param, sizeof(int32_t), &u4SetInfoLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			DBGLOG(INIT, ERROR,
			       "NCHO set roam delta fail 0x%x\n", rStatus);
		else
			DBGLOG(INIT, TRACE, "NCHO set roam delta successed\n");
	} else {
		DBGLOG(REQ, ERROR, "NCHO set failed\n");
		rStatus = WLAN_STATUS_INVALID_DATA;
	}
	return rStatus;
}

int testmode_get_ncho_roam_delta(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	int32_t i4BytesWritten = -1;
	int32_t i4Param = 0;
	uint32_t u4BufLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;
	char buf[512];
	WIPHY_PRIV(wiphy, prGlueInfo);

	DBGLOG(INIT, TRACE, "NCHO command is %s\n", pcCommand);

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc >= 2) {
		DBGLOG(REQ, ERROR, "NCHO error input parameter %d\n", i4Argc);
		return rStatus;
	}

	rStatus = kalIoctl(prGlueInfo, wlanoidQueryNchoRoamDelta,
			   &i4Param, sizeof(int32_t), &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(INIT, ERROR,
		       "NCHO wlanoidQueryNchoRoamDelta fail 0x%x\n", rStatus);
		return rStatus;
	}

	i4BytesWritten = snprintf(buf, 512,
		CMD_NCHO_ROAM_DELTA_GET" %d", i4Param);
	if (i4BytesWritten < 0) {
		DBGLOG(INIT, ERROR, "Error writing to buffer\n");
		return WLAN_STATUS_FAILURE;
	} else if (i4BytesWritten >= 512) {
		DBGLOG(INIT, ERROR, "Buffer too small\n");
		return WLAN_STATUS_BUFFER_TOO_SHORT;
	}
	DBGLOG(REQ, TRACE, "NCHO query ok and ret is [%d][%s]\n",
		i4Param, buf);

	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		buf, i4BytesWritten + 1);
}

int testmode_set_ncho_roam_scn_period(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	uint32_t u4Param = 0;
	uint32_t u4SetInfoLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Ret = -1;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;

	WIPHY_PRIV(wiphy, prGlueInfo);

	DBGLOG(INIT, TRACE, "NCHO command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc >= 2) {
		DBGLOG(REQ, TRACE, "NCHO argc is %i, %s\n", i4Argc, apcArgv[1]);
		i4Ret = kalkStrtou32(apcArgv[1], 0, &u4Param);
		if (i4Ret) {
			DBGLOG(REQ, ERROR, "NCHO parse u4Param error %d\n",
			       i4Ret);
			return -1;
		}

		DBGLOG(INIT, TRACE, "NCHO set roam period cmd %d\n", u4Param);
		rStatus = kalIoctl(prGlueInfo, wlanoidSetNchoRoamScnPeriod,
				   &u4Param, sizeof(uint32_t), &u4SetInfoLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			DBGLOG(INIT, ERROR, "NCHO set roam period fail 0x%x\n",
			       rStatus);
		else
			DBGLOG(INIT, TRACE, "NCHO set roam period successed\n");
	} else {
		DBGLOG(REQ, ERROR, "NCHO set failed\n");
		rStatus = WLAN_STATUS_INVALID_DATA;
	}
	return rStatus;
}

int testmode_get_ncho_roam_scn_period(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	int32_t i4BytesWritten = -1;
	int32_t i4Param = 0;
	uint32_t u4BufLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct CMD_HEADER cmdV1Header;
	struct GLUE_INFO *prGlueInfo = NULL;
	char buf[512];
	WIPHY_PRIV(wiphy, prGlueInfo);

	DBGLOG(INIT, TRACE, "NCHO command is %s\n", pcCommand);

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc >= 2) {
		DBGLOG(REQ, ERROR, "NCHO error input parameter %d\n", i4Argc);
		return rStatus;
	}

	rStatus = kalIoctl(prGlueInfo, wlanoidQueryNchoRoamScnPeriod,
			   &cmdV1Header, sizeof(cmdV1Header), &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(INIT, ERROR,
		       "NCHO wlanoidQueryNchoRoamTrigger fail 0x%x\n", rStatus);
		return rStatus;
	}

	i4BytesWritten = kalkStrtou32(cmdV1Header.buffer, 0, &i4Param);
	if (i4BytesWritten) {
		DBGLOG(REQ, ERROR, "NCHO parse u4Param error %d!\n",
		       i4BytesWritten);
		return WLAN_STATUS_NOT_INDICATING;
	}

	i4BytesWritten = snprintf(buf, 512,
		CMD_NCHO_ROAM_SCAN_PERIOD_GET" %d", i4Param);
	if (i4BytesWritten < 0) {
		DBGLOG(INIT, ERROR, "Error writing to buffer\n");
		return WLAN_STATUS_FAILURE;
	} else if (i4BytesWritten >= 512) {
		DBGLOG(INIT, ERROR,	"Buffer too small\n");
		return WLAN_STATUS_BUFFER_TOO_SHORT;
	}
	DBGLOG(INIT, DEBUG, "NCHO query Roam Period is [%s][%s]\n",
		cmdV1Header.buffer, buf);

	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		buf, i4BytesWritten + 1);
}

int testmode_set_ncho_roam_scn_chnl_impl(
	struct wiphy *wiphy,
	char *pcCommand,
	int i4TotalLen,
	uint8_t changeMode)
{
	uint32_t u4ChnlInfo = 0;
	uint8_t i = 1;
	uint8_t t = 0;
	uint32_t u4SetInfoLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Ret = -1;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct CFG_NCHO_SCAN_CHNL *prExistingRoamScnChnl;
	struct GLUE_INFO *prGlueInfo = NULL;

	WIPHY_PRIV(wiphy, prGlueInfo);

	DBGLOG(INIT, TRACE, "NCHO command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	prExistingRoamScnChnl =
		&prGlueInfo->prAdapter->rNchoInfo.rAddRoamScnChnl;

	if (i4Argc >= 2) {
		DBGLOG(REQ, TRACE, "NCHO argc is %i, cmd is %s\n", i4Argc,
		       apcArgv[1]);
		i4Ret = kalkStrtou32(apcArgv[1], 0, &u4ChnlInfo);
		if (i4Ret) {
			DBGLOG(REQ, ERROR, "NCHO parse u4Param error %d\n",
			       i4Ret);
			return WLAN_STATUS_INVALID_DATA;
		}

		rRoamScnChnl.ucChannelListNum = u4ChnlInfo;
		DBGLOG(REQ, DEBUG, "NCHO ChannelListNum is %d\n", u4ChnlInfo);
		if (i4Argc != u4ChnlInfo + 2) {
			DBGLOG(REQ, ERROR, "NCHO param mismatch %d\n",
			       u4ChnlInfo);
			return WLAN_STATUS_INVALID_DATA;
		}
		for (i = 2; i < i4Argc; i++) {
			i4Ret = kalkStrtou32(apcArgv[i], 0, &u4ChnlInfo);
			if (i4Ret) {
				while (i != 2) {
					rRoamScnChnl.arChnlInfoList[i]
					.ucChannelNum = 0;
					i--;
				}
				DBGLOG(REQ, ERROR,
				       "NCHO parse chnl num error %d\n", i4Ret);
				return -1;
			}
			if (u4ChnlInfo != 0) {
				DBGLOG(INIT, TRACE,
				       "NCHO t = %d, channel value=%d\n",
				       t, u4ChnlInfo);
				if ((u4ChnlInfo >= 1) && (u4ChnlInfo <= 14))
					rRoamScnChnl.arChnlInfoList[t].eBand =
								BAND_2G4;
				else
					rRoamScnChnl.arChnlInfoList[t].eBand =
								BAND_5G;

				rRoamScnChnl.arChnlInfoList[t].ucChannelNum =
								u4ChnlInfo;
				t++;
			}
		}

		/* Add existing roam settings */
		for (i = 0; t < MAXIMUM_OPERATION_CHANNEL_LIST &&
			i < prExistingRoamScnChnl->ucChannelListNum; i++, t++) {
			rRoamScnChnl.arChnlInfoList[t].eBand =
				prExistingRoamScnChnl->arChnlInfoList[i].eBand;
			rRoamScnChnl.arChnlInfoList[t].ucChannelNum =
				prExistingRoamScnChnl->arChnlInfoList[
					i].ucChannelNum;
			rRoamScnChnl.arChnlInfoList[t].u2PriChnlFreq =
				prExistingRoamScnChnl->arChnlInfoList[
					i].u2PriChnlFreq;
			rRoamScnChnl.ucChannelListNum++;
		}

		/* Add existing roam settings */
		for (i = 0; t < MAXIMUM_OPERATION_CHANNEL_LIST &&
			i < prExistingRoamScnChnl->ucChannelListNum; i++, t++) {
			rRoamScnChnl.arChnlInfoList[t].eBand =
				prExistingRoamScnChnl->arChnlInfoList[i].eBand;
			rRoamScnChnl.arChnlInfoList[t].ucChannelNum =
				prExistingRoamScnChnl->arChnlInfoList[
					i].ucChannelNum;
			rRoamScnChnl.arChnlInfoList[t].u2PriChnlFreq =
				prExistingRoamScnChnl->arChnlInfoList[
					i].u2PriChnlFreq;
			rRoamScnChnl.ucChannelListNum++;
		}

		DBGLOG(INIT, TRACE, "NCHO %s roam scan channel cmd\n",
			changeMode ? "set" : "add");
		if (changeMode)
			rStatus = kalIoctl(prGlueInfo,
				wlanoidSetNchoRoamScnChnl, &rRoamScnChnl,
				sizeof(struct CFG_NCHO_SCAN_CHNL),
				&u4SetInfoLen);
		else
			rStatus = kalIoctl(prGlueInfo,
				wlanoidAddNchoRoamScnChnl, &rRoamScnChnl,
				sizeof(struct CFG_NCHO_SCAN_CHNL),
				&u4SetInfoLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			DBGLOG(INIT, ERROR,
			       "NCHO set roam scan channel fail 0x%x\n",
			       rStatus);
		else
			DBGLOG(INIT, TRACE,
			       "NCHO set roam scan channel successed\n");
	} else {
		DBGLOG(REQ, ERROR, "NCHO set failed\n");
		rStatus = WLAN_STATUS_INVALID_DATA;
	}
	return rStatus;
}

int testmode_set_ncho_roam_scn_chnl_set(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	return testmode_set_ncho_roam_scn_chnl_impl(
		wiphy,
		pcCommand,
		i4TotalLen,
		1);
}

int testmode_set_ncho_roam_scn_chnl_add(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	return testmode_set_ncho_roam_scn_chnl_impl(
		wiphy,
		pcCommand,
		i4TotalLen,
		0);
}

int testmode_get_ncho_roam_scn_chnl(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	uint8_t i = 0;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = -1;
	int32_t i4Argc = 0;
	uint32_t u4ChnlInfo = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;
	char buf[512];

	WIPHY_PRIV(wiphy, prGlueInfo);

	DBGLOG(INIT, TRACE, "NCHO command is %s\n", pcCommand);

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc >= 2) {
		DBGLOG(REQ, ERROR, "NCHO error input parameter %d\n", i4Argc);
		return rStatus;
	}

	rStatus = kalIoctl(prGlueInfo, wlanoidQueryNchoRoamScnChnl,
			   &rRoamScnChnl, sizeof(struct CFG_NCHO_SCAN_CHNL),
			   &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(INIT, ERROR,
		       "NCHO wlanoidQueryNchoRoamScnChnl fail 0x%x\n", rStatus);
		return rStatus;
	}

	DBGLOG(REQ, TRACE, "NCHO query ok and ret is %d\n",
	       rRoamScnChnl.ucChannelListNum);
	u4ChnlInfo = rRoamScnChnl.ucChannelListNum;
	i4BytesWritten = 0;
	i4BytesWritten += snprintf(buf + i4BytesWritten,
				   512 - i4BytesWritten,
				   CMD_NCHO_ROAM_SCAN_CHANNELS_GET" %u",
				   u4ChnlInfo);
	for (i = 0; i < rRoamScnChnl.ucChannelListNum; i++) {
		u4ChnlInfo =
			rRoamScnChnl.arChnlInfoList[i].ucChannelNum;
		i4BytesWritten += snprintf(buf + i4BytesWritten,
				       512 - i4BytesWritten,
				       " %u", u4ChnlInfo);
	}

	DBGLOG(REQ, DEBUG, "NCHO get scn chl list num is [%d][%s]\n",
	       rRoamScnChnl.ucChannelListNum, buf);

	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		buf, i4BytesWritten + 1);
}

int testmode_set_ncho_roam_scn_ctrl(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	uint32_t u4Param = 0;
	uint32_t u4SetInfoLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Ret = -1;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;

	WIPHY_PRIV(wiphy, prGlueInfo);

	DBGLOG(INIT, TRACE, "NCHO command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc >= 2) {
		DBGLOG(REQ, TRACE, "NCHO argc is %i, %s\n", i4Argc, apcArgv[1]);
		i4Ret = kalkStrtou32(apcArgv[1], 0, &u4Param);
		if (i4Ret) {
			DBGLOG(REQ, ERROR, "NCHO parse u4Param error %d\n",
			       i4Ret);
			return -1;
		}

		DBGLOG(INIT, TRACE, "NCHO set roam scan control cmd %d\n",
		       u4Param);
		rStatus = kalIoctl(prGlueInfo, wlanoidSetNchoRoamScnCtrl,
				   &u4Param, sizeof(uint32_t), &u4SetInfoLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			DBGLOG(INIT, ERROR,
			       "NCHO set roam scan control fail 0x%x\n",
			       rStatus);
		else
			DBGLOG(INIT, TRACE,
			       "NCHO set roam scan control successed\n");
	} else {
		DBGLOG(REQ, ERROR, "NCHO set failed\n");
		rStatus = WLAN_STATUS_INVALID_DATA;
	}
	return rStatus;
}

int testmode_get_ncho_roam_scn_ctrl(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	int32_t i4BytesWritten = -1;
	uint32_t u4Param = 0;
	uint32_t u4BufLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;
	char buf[512];
	WIPHY_PRIV(wiphy, prGlueInfo);

	DBGLOG(INIT, TRACE, "NCHO command is %s\n", pcCommand);

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc >= 2) {
		DBGLOG(REQ, ERROR, "NCHO error input parameter %d\n", i4Argc);
		return WLAN_STATUS_INVALID_DATA;
	}

	rStatus = kalIoctl(prGlueInfo, wlanoidQueryNchoRoamScnCtrl,
			   &u4Param, sizeof(uint32_t), &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(INIT, ERROR,
		       "NCHO wlanoidQueryNchoRoamScnCtrl fail 0x%x\n", rStatus);
		return rStatus;
	}

	i4BytesWritten = snprintf(buf, 512,
		CMD_NCHO_ROAM_SCAN_CONTROL_GET" %u", u4Param);
	if (i4BytesWritten < 0) {
		DBGLOG(REQ, ERROR, "Error writing to buffer\n");
		return WLAN_STATUS_FAILURE;
	} else if (i4BytesWritten >= 512) {
		DBGLOG(REQ, ERROR, "Buffer too small\n");
		return WLAN_STATUS_BUFFER_TOO_SHORT;
	}
	DBGLOG(REQ, DEBUG, "NCHO query ok and ret is [%u][%s]\n",
		u4Param, buf);
	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		buf, i4BytesWritten + 1);
}

int testmode_set_ncho_mode_impl(
	struct wiphy *wiphy,
	char *pcCommand,
	int i4TotalLen,
	uint8_t ucBssIndex)

{
	uint32_t u4Param = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4BytesWritten = -1;
	uint32_t u4SetInfoLen = 0;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;

	WIPHY_PRIV(wiphy, prGlueInfo);

	DBGLOG(INIT, TRACE, "NCHO command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc >= 2) {
		DBGLOG(REQ, TRACE, "NCHO argc is %i, %s\n", i4Argc,
		       apcArgv[1]);
		i4BytesWritten = kalkStrtou32(apcArgv[1], 0, &u4Param);
		if (i4BytesWritten) {
			DBGLOG(REQ, ERROR, "NCHO parse u4Param error %d\n",
			       i4BytesWritten);
			i4BytesWritten = -1;
		} else {
			DBGLOG(INIT, TRACE, "NCHO set enable cmd %d\n",
			       u4Param);
			rStatus = kalIoctlByBssIdx(prGlueInfo,
				wlanoidSetNchoEnable, &u4Param,
				sizeof(uint32_t), &u4SetInfoLen,
				ucBssIndex);

			if (rStatus != WLAN_STATUS_SUCCESS)
				DBGLOG(INIT, ERROR,
				       "NCHO set enable fail 0x%x\n", rStatus);
			else
				DBGLOG(INIT, TRACE,
				       "NCHO set enable successed\n");
		}
	} else {
		DBGLOG(REQ, ERROR, "NCHO set failed\n");
		rStatus = WLAN_STATUS_INVALID_DATA;
	}

	return rStatus;
}

int testmode_set_ncho_mode(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo == NULL || prGlueInfo->prAdapter == NULL)
		return -EINVAL;

	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIndex)) {
		DBGLOG(REQ, ERROR, "invalid BssIndex %d\n", ucBssIndex);
		return -EINVAL;
	}

	return testmode_set_ncho_mode_impl(wiphy,
		pcCommand,
		i4TotalLen,
		ucBssIndex);
}

int testmode_get_ncho_mode(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	int32_t i4BytesWritten = -1;
	uint32_t u4Param = 0;
	uint32_t u4BufLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct CMD_HEADER cmdV1Header;
	struct GLUE_INFO *prGlueInfo = NULL;
	char buf[512];
	WIPHY_PRIV(wiphy, prGlueInfo);

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc >= 2) {
		DBGLOG(REQ, ERROR, "NCHO error input parameter %d\n", i4Argc);
		return WLAN_STATUS_INVALID_DATA;
	}

	/*<2> Query NCHOEnable Satus*/
	rStatus = kalIoctl(prGlueInfo, wlanoidQueryNchoEnable,
			   &cmdV1Header, sizeof(cmdV1Header), &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(INIT, ERROR, "NCHO wlanoidQueryNchoEnable fail 0x%x\n",
		       rStatus);
		return rStatus;
	}

	i4BytesWritten = kalkStrtou32(cmdV1Header.buffer, 0, &u4Param);
	if (i4BytesWritten) {
		DBGLOG(REQ, ERROR, "NCHO parse u4Param error %d!\n",
		       i4BytesWritten);
		return WLAN_STATUS_INVALID_DATA;
	}

	i4BytesWritten = snprintf(buf, 512, CMD_NCHO_MODE_GET" %u", u4Param);
	if (i4BytesWritten < 0) {
		DBGLOG(INIT, ERROR, "Error writing to buffer\n");
		return WLAN_STATUS_FAILURE;
	} else if (i4BytesWritten >= 512) {
		DBGLOG(INIT, ERROR,	"Buffer too small\n");
		return WLAN_STATUS_BUFFER_TOO_SHORT;
	}
	DBGLOG(REQ, DEBUG, "NCHO query ok and ret is [%u][%s]\n",
		u4Param, buf);

	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		buf, i4BytesWritten + 1);
}

int testmode_set_ncho_roam_scn_freq_impl(
	struct wiphy *wiphy,
	char *pcCommand,
	int i4TotalLen,
	uint8_t changeMode)
{
	uint32_t u4ChnlInfo = 0, u4FreqInfo = 0;
	uint8_t i = 1;
	uint8_t t = 0;
	uint32_t u4SetInfoLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Ret = -1;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;

	WIPHY_PRIV(wiphy, prGlueInfo);

	DBGLOG(INIT, TRACE, "NCHO command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc >= 2) {
		DBGLOG(REQ, TRACE, "NCHO argc is %i, cmd is %s\n", i4Argc,
		       apcArgv[1]);
		i4Ret = kalkStrtou32(apcArgv[1], 0, &u4ChnlInfo);
		if (i4Ret) {
			DBGLOG(REQ, ERROR, "NCHO parse u4Param error %d\n",
			       i4Ret);
			return WLAN_STATUS_INVALID_DATA;
		}

		rRoamScnChnl.ucChannelListNum = u4ChnlInfo;
		DBGLOG(REQ, DEBUG, "NCHO ChannelListNum is %d\n", u4ChnlInfo);
		if (i4Argc != u4ChnlInfo + 2) {
			DBGLOG(REQ, ERROR, "NCHO param mismatch %d\n",
			       u4ChnlInfo);
			return WLAN_STATUS_INVALID_DATA;
		}
		for (i = 2; i < i4Argc; i++) {
			i4Ret = kalkStrtou32(apcArgv[i], 0, &u4FreqInfo);
			if (i4Ret) {
				while (i != 2) {
					rRoamScnChnl.arChnlInfoList[i]
					.ucChannelNum = 0;
					i--;
				}
				DBGLOG(REQ, ERROR,
				       "NCHO parse chnl num error %d\n", i4Ret);
				return -1;
			}
			if (u4FreqInfo != 0) {
				DBGLOG(INIT, TRACE,
				       "NCHO t = %d, Freq=%d\n", t, u4FreqInfo);
				/* Input freq unit should be kHz */
				u4ChnlInfo = nicFreq2ChannelNum(
					u4FreqInfo * 1000);
				if (u4FreqInfo >= 2412 && u4FreqInfo <= 2484)
					rRoamScnChnl.arChnlInfoList[t].eBand =
						BAND_2G4;
				else if (u4FreqInfo >= 5180 &&
					u4FreqInfo <= 5900)
					rRoamScnChnl.arChnlInfoList[t].eBand =
						BAND_5G;
#if (CFG_SUPPORT_WIFI_6G == 1)
				else if (u4FreqInfo >= 5955 &&
					u4FreqInfo <= 7115)
					rRoamScnChnl.arChnlInfoList[t].eBand =
						BAND_6G;
#endif

				rRoamScnChnl.arChnlInfoList[t].ucChannelNum =
								u4ChnlInfo;
				rRoamScnChnl.arChnlInfoList[t].u2PriChnlFreq =
								u4FreqInfo;
				t++;
			}
		}

		DBGLOG(INIT, TRACE, "NCHO %s roam scan channel cmd\n",
			changeMode ? "set" : "add");
		if (changeMode)
			rStatus = kalIoctl(prGlueInfo,
				wlanoidSetNchoRoamScnChnl, &rRoamScnChnl,
				sizeof(struct CFG_NCHO_SCAN_CHNL),
				&u4SetInfoLen);
		else
			rStatus = kalIoctl(prGlueInfo,
				wlanoidAddNchoRoamScnChnl, &rRoamScnChnl,
				sizeof(struct CFG_NCHO_SCAN_CHNL),
				&u4SetInfoLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			DBGLOG(INIT, ERROR,
			       "NCHO set roam scan channel fail 0x%x\n",
			       rStatus);
		else
			DBGLOG(INIT, TRACE,
			       "NCHO set roam scan channel successed\n");
	} else {
		DBGLOG(REQ, ERROR, "NCHO set failed\n");
		rStatus = WLAN_STATUS_INVALID_DATA;
	}
	return rStatus;
}

int testmode_set_ncho_roam_scn_freq_set(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	return testmode_set_ncho_roam_scn_freq_impl(
		wiphy,
		pcCommand,
		i4TotalLen,
		1);
}

int testmode_set_ncho_roam_scn_freq_add(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	return testmode_set_ncho_roam_scn_freq_impl(
		wiphy,
		pcCommand,
		i4TotalLen,
		0);
}

int testmode_get_ncho_roam_scn_freq(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	uint8_t i = 0;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = -1;
	int32_t i4Argc = 0;
	uint32_t u4ChnlInfo = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;
	char buf[512];

	WIPHY_PRIV(wiphy, prGlueInfo);

	DBGLOG(INIT, TRACE, "NCHO command is %s\n", pcCommand);

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc >= 2) {
		DBGLOG(REQ, ERROR, "NCHO error input parameter %d\n", i4Argc);
		return rStatus;
	}

	rStatus = kalIoctl(prGlueInfo, wlanoidQueryNchoRoamScnChnl,
			   &rRoamScnChnl, sizeof(struct CFG_NCHO_SCAN_CHNL),
			   &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(INIT, ERROR,
		       "NCHO wlanoidQueryNchoRoamScnChnl fail 0x%x\n", rStatus);
		return rStatus;
	}

	DBGLOG(REQ, TRACE, "NCHO query ok and ret is %d\n",
	       rRoamScnChnl.ucChannelListNum);
	u4ChnlInfo = rRoamScnChnl.ucChannelListNum;
	i4BytesWritten = 0;
	i4BytesWritten += snprintf(buf + i4BytesWritten,
				   512 - i4BytesWritten,
				   "%s %u",
				   apcArgv[0], u4ChnlInfo);
	for (i = 0; i < rRoamScnChnl.ucChannelListNum; i++) {
		u4ChnlInfo =
			rRoamScnChnl.arChnlInfoList[i].u2PriChnlFreq;
		i4BytesWritten += snprintf(buf + i4BytesWritten,
				       512 - i4BytesWritten,
				       " %u", u4ChnlInfo);
	}

	DBGLOG(REQ, DEBUG, "NCHO get scn freq list num is [%d][%s]\n",
	       rRoamScnChnl.ucChannelListNum, buf);

	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		buf, i4BytesWritten + 1);
}

int testmode_get_cu_impl(
	struct wiphy *wiphy,
	char *pcCommand,
	int i4TotalLen,
	uint8_t ucBssIndex)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter;
	struct AIS_FSM_INFO *prAisFsmInfo;
	struct BSS_INFO *prBssInfo;
	struct BSS_DESC *prBssDesc;
#if (CFG_SUPPORT_802_11BE_MLO == 1)
	struct STA_RECORD *prStaRec;
	struct MLD_STA_RECORD *prMldStaRec;
	uint8_t i = 0, linkID[16] = {0};
	int32_t linkCU[16] = {0};
#endif
	int32_t i4RetValue = -1;
	char buf[64] = {0};

	WIPHY_PRIV(wiphy, prGlueInfo);
	prAdapter = prGlueInfo->prAdapter;

	prBssInfo = aisGetAisBssInfo(prAdapter, ucBssIndex);
	prBssDesc = aisGetTargetBssDesc(prAdapter, ucBssIndex);

	/* Disconnected case */
	if (prBssInfo->eConnectionState != MEDIA_STATE_CONNECTED ||
	    !prBssDesc) {
		snprintf(buf, sizeof(buf), "%d", i4RetValue);
		DBGLOG(REQ, TRACE, "Disconnected: %s\n", buf);

		goto reply_command;
	}

	prAisFsmInfo = aisGetAisFsmInfo(prAdapter, ucBssIndex);

	/* MLO case */
#if (CFG_SUPPORT_802_11BE_MLO == 1)
	prStaRec = aisGetLinkStaRec(prAisFsmInfo, 0);

	if (prStaRec && mldStarecGetByStarec(prAdapter, prStaRec)) {
		for (i = 0; i < MLD_LINK_MAX; i++) {
			prBssDesc = aisGetLinkBssDesc(prAisFsmInfo, i);
			prStaRec = aisGetLinkStaRec(prAisFsmInfo, i);
			prMldStaRec = mldStarecGetByStarec(prAdapter, prStaRec);

			if (!prBssDesc || !prStaRec || !prMldStaRec ||
			    prStaRec->ucLinkId >= MAX_NUM_MLO_LINKS)
				continue;

			/* Connected link from this link ID */
			linkID[prStaRec->ucLinkId] = 1;

			if ((prMldStaRec->u8ActiveStaBitmap &
					BIT(prStaRec->ucIndex)) &&
			    prBssDesc->fgExistBssLoadIE)
				linkCU[prStaRec->ucLinkId] =
					(int32_t) prBssDesc->ucChnlUtilization;
			else
				linkCU[prStaRec->ucLinkId] = -1;
		}

		/* Sort by Link ID */
		for (i = 0; i < 16; i++) {
			if (linkID[i] && strlen(buf) == 0)
				snprintf(buf + strlen(buf),
				    sizeof(buf) - strlen(buf),
				    "%d:%d", i, linkCU[i]);
			else if (linkID[i] && strlen(buf) > 0)
				snprintf(buf + strlen(buf),
				    sizeof(buf) - strlen(buf),
				    " %d:%d", i, linkCU[i]);
		}

		DBGLOG(REQ, TRACE, "Current MLO CU: %s\n", buf);

	} else
#endif
	/* Leagcy case */
	{
		if (prBssDesc->fgExistBssLoadIE)
			i4RetValue = (int32_t) prBssDesc->ucChnlUtilization;

		snprintf(buf, sizeof(buf), "%d", i4RetValue);
		DBGLOG(REQ, TRACE, "Current CU: %s\n", buf);
	}

reply_command:
	return mtk_cfg80211_process_str_cmd_reply(wiphy, buf, strlen(buf) + 1);
}

int testmode_get_cu(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo == NULL || prGlueInfo->prAdapter == NULL)
		return -EINVAL;

	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIndex)) {
		DBGLOG(REQ, ERROR, "invalid BssIndex %d\n", ucBssIndex);
		return -EINVAL;
	}

	return testmode_get_cu_impl(wiphy,
		pcCommand,
		i4TotalLen,
		ucBssIndex);
}

int testmode_get_ncho_roam_band(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	int32_t i4BytesWritten = -1;
	int32_t i4Param = 0;
	uint32_t u4BufLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;
	char buf[512];

	DBGLOG(INIT, TRACE, "NCHO command is %s\n", pcCommand);

	WIPHY_PRIV(wiphy, prGlueInfo);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc >= 2) {
		DBGLOG(REQ, ERROR, "NCHO error input parameter %d\n", i4Argc);
		return rStatus;
	}

	rStatus = kalIoctl(prGlueInfo, wlanoidQueryNchoRoamBand,
			   &i4Param, sizeof(int32_t), &u4BufLen);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(INIT, ERROR,
		       "NCHO wlanoidQueryNchoRoamDelta fail 0x%x\n", rStatus);
		return rStatus;
	}

	i4BytesWritten = snprintf(buf, 512,
		CMD_NCHO_ROAM_BAND_GET" %d", i4Param);
	if (i4BytesWritten < 0) {
		DBGLOG(REQ, ERROR, "Error writing to buffer\n");
		return WLAN_STATUS_FAILURE;
	} else if (i4BytesWritten >= 512) {
		DBGLOG(REQ, ERROR, "Buffer too small\n");
		return WLAN_STATUS_BUFFER_TOO_SHORT;
	}
	DBGLOG(REQ, TRACE, "NCHO query ok and ret is [%d][%s]\n",
		i4Param, buf);

	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		buf, i4BytesWritten + 1);
}

int testmode_set_ncho_roam_band(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	uint32_t u4Param = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4BytesWritten = -1;
	uint32_t u4SetInfoLen = 0;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter;

	WIPHY_PRIV(wiphy, prGlueInfo);
	prAdapter = prGlueInfo->prAdapter;

	DBGLOG(INIT, TRACE, "NCHO command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc >= 2) {
		DBGLOG(REQ, TRACE, "NCHO argc is %i, %s\n", i4Argc,
		       apcArgv[1]);
		i4BytesWritten = kalkStrtou32(apcArgv[1], 0, &u4Param);
		if (i4BytesWritten) {
			DBGLOG(REQ, ERROR, "NCHO parse u4Param error %d\n",
			       i4BytesWritten);
			i4BytesWritten = -1;
		} else {
			DBGLOG(INIT, TRACE, "NCHO set roam band:%d\n", u4Param);

			if (u4Param >= NCHO_ROAM_BAND_MAX)
				return WLAN_STATUS_INVALID_DATA;

			rStatus = kalIoctl(prGlueInfo, wlanoidSetNchoRoamBand,
				&u4Param, sizeof(uint32_t), &u4SetInfoLen);

			if (rStatus != WLAN_STATUS_SUCCESS)
				DBGLOG(INIT, ERROR,
				       "NCHO set roam band fail 0x%x\n",
				       rStatus);
			else
				DBGLOG(INIT, TRACE,
				       "NCHO set roam band successed\n");
		}
	} else {
		DBGLOG(REQ, ERROR, "NCHO set roam band failed\n");
		rStatus = WLAN_STATUS_INVALID_DATA;
	}

	return rStatus;
}

int testmode_reassoc_impl(
	struct wiphy *wiphy,
	char *pcCommand,
	int i4TotalLen,
	uint8_t ucBssIndex,
	uint8_t reassocWithChl,
	uint8_t isLegacyCmd)
{
	uint32_t u4InputInfo = 0;
	uint32_t u4SetInfoLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Ret = -1;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct PARAM_CONNECT rNewSsid;
	struct CONNECTION_SETTINGS *prConnSettings = NULL;
	uint8_t bssid[MAC_ADDR_LEN];
	uint8_t ucSSIDLen;
	uint8_t aucSSID[ELEM_MAX_LEN_SSID] = {0};
	uint16_t u2LinkIdBitmap = 0xFFFF;
	struct ADAPTER *prAdapter;
	struct AIS_FSM_INFO *prAisFsmInfo;
	struct BSS_DESC *prBssDesc = NULL;

	DBGLOG(INIT, DEBUG, "command is %s\n", pcCommand);
	DBGLOG(INIT, DEBUG, "reassoc with %s (%s mode)\n",
		reassocWithChl ? "channel" : "frequency",
		isLegacyCmd ? "legacy" : "NCHO");
	WIPHY_PRIV(wiphy, prGlueInfo);
	prConnSettings = aisGetConnSettings(prGlueInfo->prAdapter, ucBssIndex);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	prAdapter = prGlueInfo->prAdapter;

	if (!(isLegacyCmd ^ prGlueInfo->prAdapter->rNchoInfo.fgNCHOEnabled)) {
		DBGLOG(REQ, ERROR,
			"Command(%s) doesn't match current mode(%s)\n",
			isLegacyCmd ? "-legacy" : "-NCHO",
			prGlueInfo->prAdapter->rNchoInfo.fgNCHOEnabled ?
			"-NCHO" : "-legacy");
		return WLAN_STATUS_INVALID_DATA;
	}

	if (i4Argc >= 3) {
		DBGLOG(REQ, TRACE, "argc is %i, cmd is %s, %s\n", i4Argc,
		       apcArgv[1], apcArgv[2]);
		i4Ret = kalkStrtou32(apcArgv[2], 0, &u4InputInfo);
		if (i4Ret) {
			DBGLOG(REQ, ERROR, "parse u4Param error %d\n", i4Ret);
			return WLAN_STATUS_INVALID_DATA;
		}
		/* copy ssd to local instead of assigning
		 * prConnSettings->aucSSID to rNewSsid.pucSsid because
		 * wlanoidSetConnect will copy ssid from rNewSsid again
		 */
		COPY_SSID(aucSSID, ucSSIDLen,
			prConnSettings->aucSSID, prConnSettings->ucSSIDLen);

		wlanHwAddrToBin(apcArgv[1], bssid);
		prBssDesc = scanSearchBssDescByBssid(prAdapter, bssid);
		prAisFsmInfo = aisGetAisFsmInfo(prAdapter, ucBssIndex);
		if (prBssDesc && IS_AIS_CONN_BSSDESC(prAisFsmInfo, prBssDesc)) {
			DBGLOG(REQ, ERROR, MACSTR
				" was already associated\n", MAC2STR(bssid));
			return WLAN_STATUS_FAILURE;
		}

		if (i4Argc >= 4)
			i4Ret = kalkStrtou16(apcArgv[3], 0, &u2LinkIdBitmap);
		if (i4Ret) {
			DBGLOG(REQ, ERROR,
				"parse u2LinkIdBitmap error %d\n", i4Ret);
			return WLAN_STATUS_INVALID_DATA;
		}

		kalMemZero(&rNewSsid, sizeof(rNewSsid));
		rNewSsid.u4CenterFreq = reassocWithChl ?
			(nicChannelNum2Freq(u4InputInfo, BAND_NULL) / 1000) :
			u4InputInfo;
		rNewSsid.pucBssid = NULL;
		rNewSsid.pucBssidHint = bssid;
		rNewSsid.pucSsid = aucSSID;
		rNewSsid.u4SsidLen = ucSSIDLen;
		rNewSsid.ucBssIdx = ucBssIndex;
		rNewSsid.fgTestMode = TRUE;
		rNewSsid.u2LinkIdBitmap = u2LinkIdBitmap;

		DBGLOG(INIT, DEBUG,
		       "Reassoc ssid=%s(%d) bssid=" MACSTR
		       " freq=%d LinkIdBitmap=%d\n",
		       rNewSsid.pucSsid, rNewSsid.u4SsidLen,
		       MAC2STR(bssid), rNewSsid.u4CenterFreq, u2LinkIdBitmap);

		rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSetConnect,
			   (void *)&rNewSsid, sizeof(struct PARAM_CONNECT),
			   &u4SetInfoLen, ucBssIndex);

		if (rStatus != WLAN_STATUS_SUCCESS)
			DBGLOG(INIT, ERROR,
			       "reassoc fail 0x%x\n", rStatus);
		else
			DBGLOG(INIT, TRACE,
			       "reassoc successed\n");
	} else {
		DBGLOG(REQ, ERROR, "reassoc failed\n");
		rStatus = WLAN_STATUS_INVALID_DATA;
	}

	return rStatus;
}

int testmode_reassoc0(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo == NULL || prGlueInfo->prAdapter == NULL)
		return -EINVAL;

	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIndex)) {
		DBGLOG(REQ, ERROR, "invalid BssIndex %d\n", ucBssIndex);
		return -EINVAL;
	}

	return testmode_reassoc_impl(wiphy,
		pcCommand,
		i4TotalLen,
		ucBssIndex,
		0, 0);
}

int testmode_reassoc1(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo == NULL || prGlueInfo->prAdapter == NULL)
		return -EINVAL;

	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIndex)) {
		DBGLOG(REQ, ERROR, "invalid BssIndex %d\n", ucBssIndex);
		return -EINVAL;
	}

	return testmode_reassoc_impl(wiphy,
		pcCommand,
		i4TotalLen,
		ucBssIndex,
		0, 1);
}

int testmode_reassoc2(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo == NULL || prGlueInfo->prAdapter == NULL)
		return -EINVAL;

	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIndex)) {
		DBGLOG(REQ, ERROR, "invalid BssIndex %d\n", ucBssIndex);
		return -EINVAL;
	}

	return testmode_reassoc_impl(wiphy,
		pcCommand,
		i4TotalLen,
		ucBssIndex,
		1, 0);
}

int testmode_reassoc3(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo == NULL || prGlueInfo->prAdapter == NULL)
		return -EINVAL;

	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIndex)) {
		DBGLOG(REQ, ERROR, "invalid BssIndex %d\n", ucBssIndex);
		return -EINVAL;
	}

	return testmode_reassoc_impl(wiphy,
		pcCommand,
		i4TotalLen,
		ucBssIndex,
		1, 1);
}

int testmode_add_roam_scn_chnl(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	uint32_t u4ChnlInfo = 0;
	uint8_t i = 1, t = 0;
	uint32_t u4SetInfoLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Ret = -1;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct CFG_NCHO_SCAN_CHNL *prRoamScnChnl;
	struct GLUE_INFO *prGlueInfo;
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo == NULL || prGlueInfo->prAdapter == NULL)
		return -EINVAL;

	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIndex)) {
		DBGLOG(REQ, ERROR, "invalid BssIndex %d\n", ucBssIndex);
		return -EINVAL;
	}

	DBGLOG(INIT, TRACE, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	prRoamScnChnl = kalMemAlloc(sizeof(struct CFG_NCHO_SCAN_CHNL), VIR_MEM_TYPE);
	if (prRoamScnChnl == NULL) {
		DBGLOG(REQ, ERROR, "alloc roaming scan channel fail\n");
		return WLAN_STATUS_RESOURCES;
	}
	kalMemZero(prRoamScnChnl, sizeof(struct CFG_NCHO_SCAN_CHNL));

	if (i4Argc >= 2) {
		DBGLOG(REQ, TRACE, "argc is %i, cmd is %s\n", i4Argc,
		       apcArgv[1]);
		i4Ret = kalkStrtou32(apcArgv[1], 0, &u4ChnlInfo);
		if (i4Ret) {
			DBGLOG(REQ, ERROR, "parse u4Param error %d\n",
			       i4Ret);
			rStatus = WLAN_STATUS_INVALID_DATA;
			goto label_exit;
		}

		prRoamScnChnl->ucChannelListNum = u4ChnlInfo;
		DBGLOG(REQ, DEBUG, "ChannelListNum is %d\n", u4ChnlInfo);
		if (i4Argc != u4ChnlInfo + 2) {
			DBGLOG(REQ, ERROR, "param mismatch %d\n",
			       u4ChnlInfo);
			rStatus = WLAN_STATUS_INVALID_DATA;
			goto label_exit;

		}
		for (i = 2; i < i4Argc; i++) {
			i4Ret = kalkStrtou32(apcArgv[i], 0, &u4ChnlInfo);
			if (i4Ret) {
				while (i != 2) {
					prRoamScnChnl->arChnlInfoList[i]
					.ucChannelNum = 0;
					i--;
				}
				DBGLOG(REQ, ERROR,
				       "parse chnl num error %d\n", i4Ret);
				rStatus = WLAN_STATUS_FAILURE;
				goto label_exit;
			}
			if (u4ChnlInfo != 0) {
				DBGLOG(INIT, TRACE,
				       "t = %d, channel value=%d\n",
				       t, u4ChnlInfo);
				if ((u4ChnlInfo >= 1) && (u4ChnlInfo <= 14))
					prRoamScnChnl->arChnlInfoList[t].eBand =
								BAND_2G4;
				else
					prRoamScnChnl->arChnlInfoList[t].eBand =
								BAND_5G;

				prRoamScnChnl->arChnlInfoList[t].ucChannelNum =
								u4ChnlInfo;
				t++;
			}
		}

		/* Add existing roam settings */
		prRoamScnChnl->fgIsSetMode = FALSE;

		rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidAddRoamScnChnl,
			prRoamScnChnl,
			sizeof(struct CFG_NCHO_SCAN_CHNL),
			&u4SetInfoLen,
			ucBssIndex);

		if (rStatus != WLAN_STATUS_SUCCESS)
			DBGLOG(INIT, ERROR,
			       "add roam scan channel fail 0x%x\n",
			       rStatus);
		else
			DBGLOG(INIT, TRACE,
			       "add roam scan channel successed\n");
		goto label_exit;
	} else {
		DBGLOG(REQ, ERROR, "add failed\n");
		rStatus = WLAN_STATUS_INVALID_DATA;
		goto label_exit;
	}

label_exit:
	kalMemFree(prRoamScnChnl,
		sizeof(struct CFG_NCHO_SCAN_CHNL),
		VIR_MEM_TYPE);
	return rStatus;
}

int testmode_get_roam_scn_chnl_impl(
	struct wiphy *wiphy,
	char *pcCommand,
	int i4TotalLen,
	uint8_t ucBssIndex)
{
	uint8_t i = 0;
	uint32_t u4BufLen = 0;
	int32_t i4BytesWritten = -1;
	int32_t i4Argc = 0;
	uint32_t u4ChnlInfo = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;
	char buf[512];

	DBGLOG(INIT, TRACE, "command is %s\n", pcCommand);

	WIPHY_PRIV(wiphy, prGlueInfo);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc >= 2) {
		DBGLOG(REQ, ERROR, "wrong input parameter %d\n", i4Argc);
		return rStatus;
	}

	rStatus = kalIoctlByBssIdx(prGlueInfo,
		wlanoidQueryRoamScnChnl,
		&rRoamScnChnl,
		sizeof(struct CFG_NCHO_SCAN_CHNL),
		&u4BufLen,
		ucBssIndex);

	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(INIT, ERROR,
		       "wlanoidQueryRoamScnChnl fail 0x%x\n", rStatus);
		return rStatus;
	}

	DBGLOG(REQ, TRACE, "query ok and ret is %d\n",
	       rRoamScnChnl.ucChannelListNum);
	i4BytesWritten = 0;
	i4BytesWritten += snprintf(buf + i4BytesWritten,
				   512 - i4BytesWritten,
				   "GETROAMSCANCHANNELS_LEGACY %u",
				   rRoamScnChnl.ucChannelListNum);
	for (i = 0; i < rRoamScnChnl.ucChannelListNum; i++) {
		u4ChnlInfo = rRoamScnChnl.arChnlInfoList[i].ucChannelNum;
		i4BytesWritten += snprintf(buf + i4BytesWritten,
				       512 - i4BytesWritten,
				       " %u", u4ChnlInfo);
	}

	DBGLOG(REQ, DEBUG, "Get roam scn chl list num is [%d][%s]\n",
	       rRoamScnChnl.ucChannelListNum, buf);

	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		buf, i4BytesWritten + 1);
}

int testmode_get_roam_scn_chnl(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo;
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo == NULL || prGlueInfo->prAdapter == NULL)
		return -EINVAL;

	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIndex)) {
		DBGLOG(REQ, ERROR, "invalid BssIndex %d\n", ucBssIndex);
		return -EINVAL;
	}

	return testmode_get_roam_scn_chnl_impl(
		wiphy,
		pcCommand,
		i4TotalLen,
		ucBssIndex);
}

int testmode_get_roam_trigger(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	int32_t i4BytesWritten = 0;
	int32_t i4Param = 0;
	uint32_t u4BufLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct CMD_HEADER cmdV1Header;
	struct GLUE_INFO *prGlueInfo = NULL;
	char buf[512] = { 0 };
	char *pucBuf = buf;
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);
	struct BSS_INFO *prBssInfo;
	struct ROAMING_INFO *prRoamingFsmInfo;

	DBGLOG(INIT, TRACE, "command is %s\n", pcCommand);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo == NULL || prGlueInfo->prAdapter == NULL)
		return -EINVAL;

	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIndex)) {
		DBGLOG(REQ, ERROR, "invalid BssIndex %d\n", ucBssIndex);
		return -EINVAL;
	}

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc >= 2) {
		DBGLOG(REQ, ERROR, "error input parameter %d\n", i4Argc);
		return rStatus;
	}

	prBssInfo = aisGetAisBssInfo(prGlueInfo->prAdapter, ucBssIndex);
	prRoamingFsmInfo = aisGetRoamingInfo(prGlueInfo->prAdapter, ucBssIndex);

	if (prBssInfo->eConnectionState == MEDIA_STATE_CONNECTED &&
	    prRoamingFsmInfo->ucThreshold) {
		i4Param = prRoamingFsmInfo->ucThreshold;
	} else {
		rStatus = kalIoctl(prGlueInfo, wlanoidQueryRoamTrigger,
					   &cmdV1Header, sizeof(cmdV1Header),
					   &u4BufLen);

		if (rStatus != WLAN_STATUS_SUCCESS) {
			DBGLOG(INIT, ERROR,
			       "wlanoidQueryRoamTrigger fail 0x%x\n", rStatus);
			return rStatus;
		}

		DBGLOG(INIT, INFO, "query RoamTrigger is [%s][%s]\n",
					cmdV1Header.buffer, pcCommand);

		i4BytesWritten = kalkStrtou32(cmdV1Header.buffer, 0, &i4Param);
		if (i4BytesWritten) {
			DBGLOG(REQ, ERROR, "parse u4Param error %d!\n",
			       i4BytesWritten);
			return WLAN_STATUS_NOT_INDICATING;
		}
	}

	i4Param = RCPI_TO_dBm(i4Param);		/* RCPI to DB */
	LOGBUF(pucBuf, sizeof(buf), i4BytesWritten,
		"GETROAMTRIGGER_LEGACY %d", i4Param);

	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		buf, i4BytesWritten + 1);
}

int testmode_set_roam_trigger(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	int32_t i4Param = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Ret = -1;
	uint32_t u4SetInfoLen = 0;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;

	DBGLOG(INIT, TRACE, "command is %s\n", pcCommand);
	WIPHY_PRIV(wiphy, prGlueInfo);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc >= 2) {
		DBGLOG(REQ, TRACE, "argc is %i, %s\n", i4Argc, apcArgv[1]);
		i4Ret = kalkStrtos32(apcArgv[1], 0, &i4Param);
		if (i4Ret) {
			DBGLOG(REQ, ERROR, "NCHO parse u4Param error %d\n",
			       i4Ret);
			return WLAN_STATUS_INVALID_DATA;
		}

		DBGLOG(INIT, TRACE, "set roam trigger cmd %d\n", i4Param);
		rStatus = kalIoctl(prGlueInfo, wlanoidSetRoamTrigger,
				   &i4Param, sizeof(int32_t), &u4SetInfoLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			DBGLOG(INIT, ERROR, "set roam trigger fail 0x%x\n",
			       rStatus);
		else
			DBGLOG(INIT, TRACE,
			       "set roam trigger successed\n");
	} else {
		DBGLOG(REQ, ERROR, "set failed\n");
		rStatus = WLAN_STATUS_INVALID_DATA;
	}
	return rStatus;
}

#if (CFG_EXT_ROAMING_WTC == 1)
int testmode_set_wtc_mode(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Argc = 0, i4Ret = 0;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct WIFI_VAR *prWifiVar = NULL;

	DBGLOG(INIT, TRACE, "command is %s\n", pcCommand);
	WIPHY_PRIV(wiphy, prGlueInfo);
	prAdapter = prGlueInfo->prAdapter;
	prWifiVar = &prAdapter->rWifiVar;
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc <= 7) {
		/* WTC mode */
		if (i4Argc >= 2) {
			i4Ret = kalkStrtou8(apcArgv[1], 0,
					&prAdapter->rWtcModeInfo.ucWtcMode);

			if (i4Ret) {
				DBGLOG(REQ, ERROR,
					"WTC mode parse %s err\n", apcArgv[1]);
				return WLAN_STATUS_INVALID_DATA;
			}
		}

		/* scan mode */
		if (i4Argc >= 3) {
			i4Ret = kalkStrtou8(apcArgv[2], 0,
					&prAdapter->rWtcModeInfo.ucScanMode);

			if (i4Ret) {
				DBGLOG(REQ, ERROR,
					"scan mode parse %s err\n", apcArgv[2]);
				return WLAN_STATUS_INVALID_DATA;
			}
		} else {
			prAdapter->rWtcModeInfo.ucScanMode = prWifiVar->ucScanMode;
		}

		/* rssi threshold */
		if (i4Argc >= 4) {
			i4Ret = kalStrtoint(apcArgv[3], 0,
					&prAdapter->rWtcModeInfo.cRssiThreshold);

 			if (i4Ret) {
				DBGLOG(REQ, ERROR,
					"rssi threshold %s err\n", apcArgv[3]);
				return WLAN_STATUS_INVALID_DATA;
 			}
		} else {
			prAdapter->rWtcModeInfo.cRssiThreshold = prWifiVar->cRssiThreshold;
		}

		/* candidate 2.4G rssi threshold */
		if (i4Argc >= 5) {
			i4Ret = kalStrtoint(apcArgv[4], 0,
				&prAdapter->rWtcModeInfo.cRssiThreshold_24G);

			if (i4Ret) {
				DBGLOG(REQ, ERROR,
					"2.4G threshold %s err\n", apcArgv[4]);
				return WLAN_STATUS_INVALID_DATA;
			}
		} else {
			prAdapter->rWtcModeInfo.cRssiThreshold_24G = prWifiVar->cRssiThreshold_24G;
		}

		/* candidate 5G rssi threshold */
		if (i4Argc >= 6) {
			i4Ret = kalStrtoint(apcArgv[5], 0,
				&prAdapter->rWtcModeInfo.cRssiThreshold_5G);

			if (i4Ret) {
				DBGLOG(REQ, ERROR,
					"5G threshold %s err\n", apcArgv[5]);
				return WLAN_STATUS_INVALID_DATA;
			}
		} else {
			prAdapter->rWtcModeInfo.cRssiThreshold_5G = prWifiVar->cRssiThreshold_5G;
		}

#if (CFG_SUPPORT_WIFI_6G == 1)
		/* candidate 6G rssi threshold */
		if (i4Argc >= 7) {
			i4Ret = kalStrtoint(apcArgv[6], 0,
				&prAdapter->rWtcModeInfo.cRssiThreshold_6G);

			if (i4Ret) {
				DBGLOG(REQ, ERROR,
					"6G threshold %s err\n", apcArgv[6]);
				return WLAN_STATUS_INVALID_DATA;
			}
		} else {
			prAdapter->rWtcModeInfo.cRssiThreshold_6G = prWifiVar->cRssiThreshold_6G;
		}
#endif
	} else {
		DBGLOG(REQ, ERROR, "set WTC mode failed\n");
		rStatus = WLAN_STATUS_INVALID_DATA;
	}

	return rStatus;
}
#endif /* CFG_EXT_ROAMING_WTC == 1 */
#endif /* CFG_SUPPORT_NCHO */

#if CFG_SUPPORT_ASSURANCE
int testmode_set_disconnect_ies(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	uint32_t u4SetInfoLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;
	uint16_t hexLength = (uint16_t)i4TotalLen - 20;
	uint8_t *asciiArray = NULL;
	uint8_t IEs[CFG_CFG80211_IE_BUF_LEN];
	uint16_t ieLength = 0;

	DBGLOG(INIT, TRACE, "command is %s\n", pcCommand);
	WIPHY_PRIV(wiphy, prGlueInfo);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc >= 2) {
		DBGLOG(REQ, TRACE, "argc %i, cmd [%s]\n", i4Argc, apcArgv[1]);
		asciiArray = apcArgv[1];
		if (asciiArray == NULL) {
			DBGLOG(REQ, ERROR, "asciiArray is NULL\n");
			return rStatus;
		}
		wlanHexStrToByteArray(asciiArray, IEs, CFG_CFG80211_IE_BUF_LEN);
		DBGLOG(REQ, DEBUG,
		       "ielen:%d, hexlen:%d\n", ieLength, hexLength);

		rStatus = kalIoctl(prGlueInfo, wlanoidSetDisconnectIes,
			IEs, ieLength, &u4SetInfoLen);

		if (rStatus != WLAN_STATUS_SUCCESS)
			DBGLOG(INIT, ERROR, "fail 0x%x\n", rStatus);
	} else {
		DBGLOG(REQ, ERROR, "fail invalid data\n");
		rStatus = WLAN_STATUS_INVALID_DATA;
	}

	return rStatus;
}

int testmode_get_roaming_reason_enabled(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	int32_t i4BytesWritten = -1;
	uint32_t u4Param = 0;
	uint32_t u4BufLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;
	char buf[512];
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo == NULL || prGlueInfo->prAdapter == NULL)
		return -EINVAL;

	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIndex)) {
		DBGLOG(REQ, ERROR, "invalid BssIndex %d\n", ucBssIndex);
		return -EINVAL;
	}

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc >= 2) {
		DBGLOG(REQ, ERROR, "NCHO error input parameter %d\n", i4Argc);
		return WLAN_STATUS_INVALID_DATA;
	}

	/*<2> Query NCHOEnable Satus*/
	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidGetRoamingReasonEnable,
			   &u4Param, sizeof(u4Param), &u4BufLen, ucBssIndex);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(INIT, ERROR, "fail 0x%x\n", rStatus);
		return rStatus;
	}

	i4BytesWritten = snprintf(buf, 512, "%u", u4Param);
	if (i4BytesWritten < 0)
		return WLAN_STATUS_FAILURE;
	DBGLOG(REQ, INFO, "ret is %d\n", u4Param);
	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		buf, i4BytesWritten + 1);
}

int testmode_set_roaming_reason_enabled(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	uint32_t u4Param = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4BytesWritten = -1;
	uint32_t u4SetInfoLen = 0;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);

	DBGLOG(INIT, TRACE, "command is %s\n", pcCommand);
	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo == NULL || prGlueInfo->prAdapter == NULL)
		return -EINVAL;

	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIndex)) {
		DBGLOG(REQ, ERROR, "invalid BssIndex %d\n", ucBssIndex);
		return -EINVAL;
	}

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc >= 2) {
		DBGLOG(REQ, TRACE, "argc %i, %s\n", i4Argc, apcArgv[1]);
		i4BytesWritten = kalkStrtou32(apcArgv[1], 0, &u4Param);
		if (i4BytesWritten) {
			DBGLOG(REQ, ERROR, "parse u4Param error %d\n",
			       i4BytesWritten);
			i4BytesWritten = -1;
		} else {
			DBGLOG(INIT, TRACE, "set enable cmd %d\n", u4Param);
			rStatus = kalIoctlByBssIdx(prGlueInfo,
				wlanoidSetRoamingReasonEnable,
				&u4Param, sizeof(uint32_t), &u4SetInfoLen,
				ucBssIndex);
			if (rStatus != WLAN_STATUS_SUCCESS)
				DBGLOG(INIT, ERROR, "fail 0x%x\n", rStatus);
		}
	} else {
		DBGLOG(REQ, ERROR, "set failed\n");
		rStatus = WLAN_STATUS_INVALID_DATA;
	}
	if (i4BytesWritten < 0)
		return WLAN_STATUS_FAILURE;

	return rStatus;
}

int testmode_get_br_err_reason_enabled(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	int32_t i4BytesWritten = -1;
	uint32_t u4Param = 0;
	uint32_t u4BufLen = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);
	char buf[512];

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo == NULL || prGlueInfo->prAdapter == NULL)
		return -EINVAL;

	if (!IS_BSS_INDEX_AIS(prGlueInfo->prAdapter, ucBssIndex)) {
		DBGLOG(REQ, ERROR, "invalid BssIndex %d\n", ucBssIndex);
		return -EINVAL;
	}

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc >= 2) {
		DBGLOG(REQ, ERROR, "NCHO error input parameter %d\n", i4Argc);
		return WLAN_STATUS_INVALID_DATA;
	}

	/*<2> Query NCHOEnable Satus*/
	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidGetBrErrReasonEnable,
			   &u4Param, sizeof(u4Param), &u4BufLen, ucBssIndex);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(INIT, ERROR, "fail 0x%x\n", rStatus);
		return rStatus;
	}

	i4BytesWritten = snprintf(buf, 512, "%u", u4Param);
	DBGLOG(REQ, DEBUG, "ret is %d\n", u4Param);

	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		buf, i4BytesWritten + 1);
}

int testmode_set_br_err_reason_enabled(
	struct wiphy *wiphy,
	struct wireless_dev *wdev,
	char *pcCommand,
	int i4TotalLen)
{
	uint32_t u4Param = 0;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4BytesWritten = -1;
	uint32_t u4SetInfoLen = 0;
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	struct GLUE_INFO *prGlueInfo = NULL;
	uint8_t ucBssIndex = wlanGetBssIdxByWdev(wdev);

	DBGLOG(INIT, TRACE, "command is %s\n", pcCommand);
	WIPHY_PRIV(wiphy, prGlueInfo);

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	if (i4Argc >= 2) {
		DBGLOG(REQ, TRACE, "argc %i, %s\n", i4Argc, apcArgv[1]);
		i4BytesWritten = kalkStrtou32(apcArgv[1], 0, &u4Param);
		if (i4BytesWritten) {
			DBGLOG(REQ, ERROR, "parse u4Param error %d\n",
			       i4BytesWritten);
			i4BytesWritten = -1;
		} else {
			DBGLOG(INIT, TRACE, "set enable cmd %d\n", u4Param);
			rStatus = kalIoctlByBssIdx(prGlueInfo,
				wlanoidSetBrErrReasonEnable,
				&u4Param, sizeof(uint32_t), &u4SetInfoLen,
				ucBssIndex);
			if (rStatus != WLAN_STATUS_SUCCESS)
				DBGLOG(INIT, ERROR, "fail 0x%x\n", rStatus);
		}
	} else {
		DBGLOG(REQ, ERROR, "set failed\n");
		rStatus = WLAN_STATUS_INVALID_DATA;
	}

	return rStatus;
}
#endif

#if (CFG_SUPPORT_802_11BE_MLO == 1)
enum ENUM_BE_REASON {
	BE_REASON_SUCCESS = 0,
	BE_REASON_TEMP_ERROR = -1,
	BE_REASON_INVALID_ARGUMENT = -2,
	BE_REASON_TEMP_BUSY = -3,
	BE_REASON_NOT_SUPPORTED = -4,
	BE_REASON_NOT_AVAILABLE = -5,
};

int wlanStatus2Reason(uint32_t u4Status)
{
	switch (u4Status) {
	case WLAN_STATUS_SUCCESS:
		return BE_REASON_SUCCESS;
	case WLAN_STATUS_FAILURE:
		return BE_REASON_TEMP_ERROR;
	case WLAN_STATUS_INVALID_DATA:
		return BE_REASON_INVALID_ARGUMENT;
	case WLAN_STATUS_RESOURCES:
		return BE_REASON_TEMP_BUSY;
	case WLAN_STATUS_NOT_SUPPORTED:
		return BE_REASON_NOT_SUPPORTED;
	case WLAN_STATUS_NOT_ACCEPTED:
		return BE_REASON_NOT_AVAILABLE;
	default:
		return BE_REASON_TEMP_ERROR;
	}
};

#if (CFG_SUPPORT_MLC == 1)
int testmode_set_ml(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t u4Status = 0;
	int reason = 0;
	int32_t i4BytesWritten = -1;
	char buf[512];

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo)
		prAdapter = prGlueInfo->prAdapter;
	if (prAdapter == NULL)
		return -EINVAL;
	if (!glIsWiFi7CfgFile())
		return -EINVAL;

	if (prAdapter->rWifiVar.ucDisableFwkMlc) {
		DBGLOG(INIT, WARN, "Framework MLC cmd is disabled (%d)\n",
			prAdapter->rWifiVar.ucDisableFwkMlc);
		u4Status = WLAN_STATUS_NOT_ACCEPTED;
	} else {

		u4Status = priv_driver_set_ml_link_state(
			wdev->netdev, pcCommand, i4TotalLen);
	}

	reason = wlanStatus2Reason(u4Status);
	i4BytesWritten = 0;
	i4BytesWritten += snprintf(buf + i4BytesWritten,
		512 - i4BytesWritten, "%d\n", reason);
	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		buf, i4BytesWritten + 1);
}

int testmode_get_ml(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4BytesWritten = -1;

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo)
		prAdapter = prGlueInfo->prAdapter;
	if (prAdapter == NULL)
		return -EINVAL;
	if (!glIsWiFi7CfgFile())
		return -EINVAL;

	if (prAdapter->rWifiVar.ucDisableFwkMlc) {
		DBGLOG(INIT, WARN, "Framework MLC cmd is disabled (%d)\n",
			prAdapter->rWifiVar.ucDisableFwkMlc);
		return WLAN_STATUS_NOT_ACCEPTED;

	} else {
		i4BytesWritten = priv_driver_get_ml_link_state(
			wdev->netdev, pcCommand, i4TotalLen);
		if (i4BytesWritten < 0)
			return i4BytesWritten;
	}

	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		pcCommand, i4BytesWritten + 1);
}
#endif /* CFG_SUPPORT_MLC == 1 */

int testmode_set_wifi7_enable(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0;
	int32_t i4BytesWritten = -1;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t u4Enable = 0;

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo)
		prAdapter = prGlueInfo->prAdapter;
	if (prAdapter == NULL)
		return -EINVAL;
	if (!glIsWiFi7CfgFile())
		return -EINVAL;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	if (i4Argc < 1) {
		DBGLOG(REQ, ERROR, "wrong input parameter %d\n", i4Argc);
		return -1;
	}

	DBGLOG(REQ, TRACE, "argc is %i, %s\n", i4Argc, apcArgv[1]);
	i4BytesWritten = kalkStrtou32(apcArgv[1], 0, &u4Enable);
	if (i4BytesWritten) {
		DBGLOG(REQ, ERROR, "parse u4Param error %d\n",
		       i4BytesWritten);
		return -1;
	}

	if (u4Enable) {
		prAdapter->rWifiVar.ucStaEht = FEATURE_ENABLED;
		prAdapter->rWifiVar.ucSta6gBandwidth = MAX_BW_320_2MHZ;
	} else {
		prAdapter->rWifiVar.ucStaEht = FEATURE_DISABLED;
		prAdapter->rWifiVar.ucSta6gBandwidth = MAX_BW_160MHZ;
	}

	return WLAN_STATUS_SUCCESS;
}

int testmode_set_num_allowed_mlo_link(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = { 0 };
	int32_t i4Argc = 0;
	int32_t i4BytesWritten = -1;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint32_t u4Num = 0;

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo)
		prAdapter = prGlueInfo->prAdapter;
	if (prAdapter == NULL)
		return -EINVAL;
	if (!glIsWiFi7CfgFile())
		return -EINVAL;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	if (i4Argc < 1) {
		DBGLOG(REQ, ERROR, "wrong input parameter %d\n", i4Argc);
		return -1;
	}

	DBGLOG(REQ, TRACE, "argc is %i, %s\n", i4Argc, apcArgv[1]);
	i4BytesWritten = kalkStrtou32(apcArgv[1], 0, &u4Num);
	if (i4BytesWritten) {
		DBGLOG(REQ, ERROR, "parse u4Param error %d\n",
		       i4BytesWritten);
		return -1;
	}

	if (u4Num > MLD_LINK_MAX) {
		DBGLOG(REQ, ERROR, "num_allowed_mlo_link %d > max %d\n",
		       u4Num, MLD_LINK_MAX);
		return -1;
	}

	if (u4Num == 0)
		prAdapter->rWifiVar.ucMldLinkMax = MLD_LINK_MAX;
	else
		prAdapter->rWifiVar.ucMldLinkMax = u4Num;

	return WLAN_STATUS_SUCCESS;
}

int testmode_measure_ml_chnl_condition(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
#if (CFG_SUPPORT_ML_CHNL_CONDITION == 1)
	uint32_t u4Status = 0;
	int reason = 0;
	int32_t i4BytesWritten = -1;
	char buf[512];

	u4Status = testmode_get_ml_chnl_condition(wiphy,
		wdev, pcCommand, i4TotalLen);
	reason = wlanStatus2Reason(u4Status);

	i4BytesWritten = 0;
	i4BytesWritten += snprintf(buf + i4BytesWritten,
		512 - i4BytesWritten, "%d\n", reason);
	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		buf, i4BytesWritten + 1);
#else /* CFG_SUPPORT_ML_CHNL_CONDITION */
	return WLAN_STATUS_NOT_SUPPORTED;
#endif /* CFG_SUPPORT_ML_CHNL_CONDITION */
}
#endif /* CFG_SUPPORT_802_11BE_MLO */

#if CFG_SUPPORT_TX_ANT_CTRL
int testmode_set_tx_ant_mode(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	uint32_t u4BufLen, rStatus, u4AntId = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Argc = 0;
	int32_t i4Ret = -1;
	uint8_t ucBssIdx = wlanGetBssIdxByWdev(wdev);
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	struct PARAM_CUSTOM_CHIP_CONFIG_STRUCT rConfig = {0};
	uint8_t cmd[128] = {0};
	uint8_t strLen = 0;

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo)
		prAdapter = prGlueInfo->prAdapter;
	if (prAdapter == NULL)
		return -EINVAL;
	if (!IS_BSS_INDEX_VALID(ucBssIdx))
		return -EINVAL;

	DBGLOG(REQ, TRACE, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc != 2) {
		DBGLOG(REQ, ERROR, "wrong input parameter %d\n", i4Argc);
		return WLAN_STATUS_INVALID_DATA;
	}
	DBGLOG(REQ, TRACE, "argc is %i, %s\n", i4Argc, apcArgv[1]);

	i4Ret = kalkStrtou32(apcArgv[1], 0, &u4AntId);
	if (i4Ret) {
		DBGLOG(REQ, ERROR, "parse u4AntId error %d\n", i4Ret);
		return WLAN_STATUS_INVALID_DATA;
	}
	if (u4AntId > 3) {
		DBGLOG(REQ, ERROR, "Ant_id unexpected %u\n", u4AntId);
		return WLAN_STATUS_INVALID_DATA;
	}

	/* Ant_id mapping to ucAntMode
	 * 0: both Ant_1 & Ant_2 are active --> 3: ANT_MODE_2T2R
	 * 1: only Ant_1 is active for Tx --> 4: ANT_MODE_1T_CHAIN0_2R
	 * 2: only Ant_2 is active for Tx --> 5: ANT_MODE_1T_CHAIN1_2R
	 * 3: only the better Ant is active for Tx
	 *      --> 6: ANT_MODE_1T_BETTER_RSSI_2R
	 */
	strLen = kalSnprintf(cmd, sizeof(cmd), "AntControl %d %d",
			     EVENT_OPMODE_CHANGE_REASON_TX_ANT_CTRL,
			     u4AntId + 3);

	DBGLOG(REQ, DEBUG,
		"set_chip to FW %s, strlen=%d",
		cmd, strLen);
	rConfig.ucType = CHIP_CONFIG_TYPE_WO_RESPONSE;
	rConfig.u2MsgSize = strLen;
	kalStrnCpy(rConfig.aucCmd, cmd, strLen);
	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSetChipConfig,
		(void *)&rConfig,
		sizeof(struct PARAM_CUSTOM_CHIP_CONFIG_STRUCT), &u4BufLen,
		ucBssIdx);
	return rStatus;
}
int testmode_get_tx_ant_mode(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	int32_t i4Argc = 0;
	int32_t i4BytesWritten = -1;
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint8_t ucBssIdx = wlanGetBssIdxByWdev(wdev);
	uint32_t u4BufLen, rStatus;
	uint8_t cmd[128] = {0};
	uint8_t strLen = 0;
	char buf[512];
	struct PARAM_CUSTOM_CHIP_CONFIG_STRUCT rConfig = {0};
	uint32_t u4AntMode = ENUM_WF_NON_FAVOR, u4Ret = 0;
	uint8_t ucAntIdx = 0;

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (prGlueInfo)
		prAdapter = prGlueInfo->prAdapter;
	if (prAdapter == NULL)
		return -EINVAL;
	if (!IS_BSS_INDEX_VALID(ucBssIdx))
		return -EINVAL;

	DBGLOG(REQ, DEBUG, "command is %s\n", pcCommand);
	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc != 1) {
		DBGLOG(REQ, ERROR, "wrong input parameter %d\n", i4Argc);
		return WLAN_STATUS_INVALID_DATA;
	}

	strLen = kalSnprintf(cmd, sizeof(cmd), "TxAntCtrl");

	rConfig.ucType = CHIP_CONFIG_TYPE_ASCII;
	rConfig.u2MsgSize = strLen;
	kalStrnCpy(rConfig.aucCmd, cmd, strLen);
	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidQueryChipConfig,
		(void *)&rConfig,
		sizeof(struct PARAM_CUSTOM_CHIP_CONFIG_STRUCT), &u4BufLen,
		ucBssIdx);
	if (rStatus != WLAN_STATUS_SUCCESS) {
		DBGLOG(REQ, ERROR, "ioctrl failed, %u", rStatus);
		return rStatus;
	}

	DBGLOG(REQ, TRACE, "return buf %s, length %lu\n",
		rConfig.aucCmd, kalStrLen(rConfig.aucCmd));

	kalMemZero(cmd, sizeof(cmd));
	strLen = kalSnprintf(cmd, sizeof(cmd), "TxAntCtrl = ");

	if (kalStrnCmp(rConfig.aucCmd, cmd, strLen) == 0) {
		u4Ret = kalkStrtou32(rConfig.aucCmd + strLen, 0, &u4AntMode);
		if (u4Ret)
			DBGLOG(REQ, TRACE, "in str cmp: %d", u4AntMode);
	}

	if (u4AntMode == ENUM_WF_0_ONE_STREAM_PATH_FAVOR)
		ucAntIdx = 1;
	else if (u4AntMode == ENUM_WF_1_ONE_STREAM_PATH_FAVOR)
		ucAntIdx = 2;

	DBGLOG(REQ, TRACE, "final u4AntMode %u, ucAntIdx %d", u4AntMode,
	       ucAntIdx);

	i4BytesWritten = 0;
	i4BytesWritten += kalSnprintf(buf + i4BytesWritten,
		sizeof(buf) - i4BytesWritten, "%d\n", ucAntIdx);
	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		buf, i4BytesWritten + 1);
}
#endif /* CFG_SUPPORT_TX_ANT_CTRL */

int testmode_set_enable_roam_trigger_type(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0, i4Ret = -1;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t rStatus = WLAN_STATUS_FAILURE;
	uint32_t u4CusTriggerType, u4TriggerType = 0, u4SetInfoLen = 0;
	uint8_t ucBssIndex;

	DBGLOG(REQ, TRACE, "command is %s\n", pcCommand);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (!prGlueInfo || !prGlueInfo->prAdapter)
		return WLAN_STATUS_FAILURE;

	prAdapter = prGlueInfo->prAdapter;
	ucBssIndex = wlanGetBssIdx(wdev->netdev);

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc != 2) {
		DBGLOG(REQ, ERROR, "wrong input parameter %d\n", i4Argc);
		return WLAN_STATUS_INVALID_DATA;
	}
	DBGLOG(REQ, TRACE, "argc is %i, %s\n", i4Argc, apcArgv[1]);

	i4Ret = kalkStrtou32(apcArgv[1], 16, &u4CusTriggerType);
	if (i4Ret) {
		DBGLOG(REQ, ERROR, "parse u4TriggerType error %d\n", i4Ret);
		return WLAN_STATUS_INVALID_DATA;
	}

	DBGLOG(REQ, DEBUG, "Custom allowed roam trigger type [%X]",
		u4CusTriggerType);

	if (u4CusTriggerType & ROAMING_ALLOWED_RSSI)
		u4TriggerType |= BIT(ROAMING_REASON_POOR_RCPI);
	if (u4CusTriggerType & ROAMING_ALLOWED_CU)
		u4TriggerType |= BIT(ROAMING_REASON_HIGH_CU);
	if (u4CusTriggerType & ROAMING_ALLOWED_BTO)
		u4TriggerType |= BIT(ROAMING_REASON_BEACON_TIMEOUT);
	if (u4CusTriggerType & ROAMING_ALLOWED_EMERGENCY)
		u4TriggerType |= BIT(ROAMING_REASON_SAA_FAIL);
	if (u4CusTriggerType & ROAMING_ALLOWED_BTM)
		u4TriggerType |= BIT(ROAMING_REASON_BTM);
	if (u4CusTriggerType & ROAMING_ALLOWED_IDLE)
		u4TriggerType |= BIT(ROAMING_REASON_IDLE);
	if (u4CusTriggerType & ROAMING_ALLOWED_WTC)
		u4TriggerType |= BIT(ROAMING_REASON_WTC);
	if (u4CusTriggerType & ROAMING_ALLOWED_BT_COEX)
		u4TriggerType |= BIT(ROAMING_REASON_BT_COEX);

	rStatus = kalIoctlByBssIdx(prGlueInfo, wlanoidSetRoamTriggerEnabledType,
		&u4TriggerType, sizeof(uint32_t),
		&u4SetInfoLen, ucBssIndex);

	return rStatus;
}

int testmode_set_roam_score_band_weight(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0, i4Ret = -1;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t ucCount = 0, ucWeight = 0;

	DBGLOG(REQ, TRACE, "command is %s\n", pcCommand);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (!prGlueInfo || !prGlueInfo->prAdapter)
		return WLAN_STATUS_FAILURE;

	prAdapter = prGlueInfo->prAdapter;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);

	i4Ret = kalkStrtou8(apcArgv[1], 0, &ucCount);
	if (i4Ret) {
		DBGLOG(REQ, ERROR, "parse ucCount error %d\n", i4Ret);
		return WLAN_STATUS_INVALID_DATA;
	}

	if (ucCount + 2 != i4Argc) {
		DBGLOG(REQ, ERROR, "wrong input parameter %d\n", i4Argc);
		return WLAN_STATUS_INVALID_DATA;
	}

	if (ucCount >= 1) {
		i4Ret = kalkStrtou8(apcArgv[2], 0, &ucWeight);
		if (i4Ret) {
			DBGLOG(REQ, ERROR, "parse 2GWeight error %d\n", i4Ret);
			return WLAN_STATUS_INVALID_DATA;
		}
		prAdapter->rWifiVar.uc2GWeight = ucWeight;
	}

	if (ucCount >= 2) {
		i4Ret = kalkStrtou8(apcArgv[3], 0, &ucWeight);
		if (i4Ret) {
			DBGLOG(REQ, ERROR, "parse 5GWeight error %d\n", i4Ret);
			return WLAN_STATUS_INVALID_DATA;
		}
		prAdapter->rWifiVar.uc5GWeight = ucWeight;
	}

	if (ucCount >= 3) {
		i4Ret = kalkStrtou8(apcArgv[4], 0, &ucWeight);
		if (i4Ret) {
			DBGLOG(REQ, ERROR, "parse 6GWeight error %d\n", i4Ret);
			return WLAN_STATUS_INVALID_DATA;
		}
		prAdapter->rWifiVar.uc6GWeight = ucWeight;
	}

	DBGLOG(REQ, DEBUG, "set roam band weight [%d, %d, %d]",
			prAdapter->rWifiVar.uc2GWeight,
			prAdapter->rWifiVar.uc5GWeight,
			prAdapter->rWifiVar.uc6GWeight);

	return WLAN_STATUS_SUCCESS;
}

int testmode_set_roam_scan_period(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0, i4Ret = -1;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t ucPeriod = 0;

	DBGLOG(REQ, TRACE, "command is %s\n", pcCommand);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (!prGlueInfo || !prGlueInfo->prAdapter)
		return WLAN_STATUS_FAILURE;

	prAdapter = prGlueInfo->prAdapter;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc != 2) {
		DBGLOG(REQ, ERROR, "wrong input parameter %d\n", i4Argc);
		return WLAN_STATUS_INVALID_DATA;
	}
	DBGLOG(REQ, TRACE, "argc is %i, %s\n", i4Argc, apcArgv[1]);

	i4Ret = kalkStrtou8(apcArgv[1], 0, &ucPeriod);
	if (i4Ret) {
		DBGLOG(REQ, ERROR, "parse ucPeriod error %d\n", i4Ret);
		return WLAN_STATUS_INVALID_DATA;
	}

	prAdapter->rWifiVar.ucRSPeriod = ucPeriod;
	DBGLOG(REQ, DEBUG, "set roam scan period to %d", ucPeriod);

	return WLAN_STATUS_SUCCESS;
}

int testmode_get_roam_scan_period(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	char buf[512] = { 0 };
	char *pucBuf = buf;

	DBGLOG(INIT, TRACE, "command is %s\n", pcCommand);

	WIPHY_PRIV(wiphy, prGlueInfo);

	if ((prGlueInfo == NULL) || (prGlueInfo->prAdapter == NULL))
		return WLAN_STATUS_FAILURE;

	LOGBUF(pucBuf, sizeof(buf), i4BytesWritten,
		"GETROAMSCANPERIOD_LEGACY %d\n",
		prGlueInfo->prAdapter->rWifiVar.ucRSPeriod);

	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		buf, i4BytesWritten + 1);
}

int testmode_set_roam_band(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0, i4Ret = -1;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t ucAllowBand = 0;

	DBGLOG(REQ, TRACE, "command is %s\n", pcCommand);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (!prGlueInfo || !prGlueInfo->prAdapter)
		return WLAN_STATUS_FAILURE;

	prAdapter = prGlueInfo->prAdapter;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc != 2) {
		DBGLOG(REQ, ERROR, "wrong input parameter %d\n", i4Argc);
		return WLAN_STATUS_INVALID_DATA;
	}
	DBGLOG(REQ, TRACE, "argc is %i, %s\n", i4Argc, apcArgv[1]);

	i4Ret = kalkStrtou8(apcArgv[1], 0, &ucAllowBand);
	if (i4Ret) {
		DBGLOG(REQ, ERROR, "parse ucPeriod error %d\n", i4Ret);
		return WLAN_STATUS_INVALID_DATA;
	}

	if (!ucAllowBand) {
		prAdapter->rWifiVar.ucDisallowBand2G = FALSE;
		prAdapter->rWifiVar.ucDisallowBand5G = FALSE;
#if (CFG_SUPPORT_WIFI_6G == 1)
		prAdapter->rWifiVar.ucDisallowBand6G = FALSE;
#endif
	} else {
		if (!(ucAllowBand & ALLOW_ROAM_2G))
			prAdapter->rWifiVar.ucDisallowBand2G = TRUE;
		if (!(ucAllowBand & ALLOW_ROAM_5G))
			prAdapter->rWifiVar.ucDisallowBand5G = TRUE;
#if (CFG_SUPPORT_WIFI_6G == 1)
		if (!(ucAllowBand & ALLOW_ROAM_6G))
			prAdapter->rWifiVar.ucDisallowBand6G = TRUE;
#endif
	}

	DBGLOG(REQ, DEBUG, "Set allowed roam band %d", ucAllowBand);

	return WLAN_STATUS_SUCCESS;
}

int testmode_get_roam_band(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	uint8_t ucAllowBandBitmap = 0;
	int32_t i4BytesWritten = 0;
	char buf[512] = { 0 };
	char *pucBuf = buf;

	DBGLOG(INIT, TRACE, "command is %s\n", pcCommand);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (!prGlueInfo || !prGlueInfo->prAdapter)
		return WLAN_STATUS_FAILURE;

	prAdapter = prGlueInfo->prAdapter;

	if (!prAdapter->rWifiVar.ucDisallowBand2G)
		ucAllowBandBitmap |= ALLOW_ROAM_2G;
	if (!prAdapter->rWifiVar.ucDisallowBand5G)
		ucAllowBandBitmap |= ALLOW_ROAM_5G;
#if (CFG_SUPPORT_WIFI_6G == 1)
	if (!prAdapter->rWifiVar.ucDisallowBand6G)
		ucAllowBandBitmap |= ALLOW_ROAM_6G;
#endif

	LOGBUF(pucBuf, sizeof(buf), i4BytesWritten,
		"GETROAMBAND_LEGACY %d\n",
		ucAllowBandBitmap);

	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		buf, i4BytesWritten + 1);
}

int testmode_set_roam_delta(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0, i4Ret = -1;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t ucDelta = 0;

	DBGLOG(REQ, TRACE, "command is %s\n", pcCommand);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (!prGlueInfo || !prGlueInfo->prAdapter)
		return WLAN_STATUS_FAILURE;

	prAdapter = prGlueInfo->prAdapter;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc != 2) {
		DBGLOG(REQ, ERROR, "wrong input parameter %d\n", i4Argc);
		return WLAN_STATUS_INVALID_DATA;
	}
	DBGLOG(REQ, TRACE, "argc is %i, %s\n", i4Argc, apcArgv[1]);

	i4Ret = kalkStrtou8(apcArgv[1], 0, &ucDelta);
	if (i4Ret) {
		DBGLOG(REQ, ERROR, "parse delta error %d\n", i4Ret);
		return WLAN_STATUS_INVALID_DATA;
	}

	prAdapter->rWifiVar.ucRCDelta = ucDelta;
	DBGLOG(REQ, DEBUG, "Set Roam delta %d", ucDelta);

	return WLAN_STATUS_SUCCESS;
}

int testmode_get_roam_delta(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4BytesWritten = 0;
	char buf[512] = { 0 };
	char *pucBuf = buf;

	DBGLOG(INIT, TRACE, "command is %s\n", pcCommand);

	WIPHY_PRIV(wiphy, prGlueInfo);

	if ((prGlueInfo == NULL) || (prGlueInfo->prAdapter == NULL))
		return WLAN_STATUS_FAILURE;

	LOGBUF(pucBuf, sizeof(buf), i4BytesWritten,
		"GETROAMDELTA_LEGACY %d\n",
		prGlueInfo->prAdapter->rWifiVar.ucRCDelta);

	return mtk_cfg80211_process_str_cmd_reply(wiphy,
		buf, i4BytesWritten + 1);
}

int testmode_set_min_roam_delta(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0, i4Ret = -1;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t ucMinDelta = 0;

	DBGLOG(REQ, TRACE, "command is %s\n", pcCommand);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (!prGlueInfo || !prGlueInfo->prAdapter)
		return WLAN_STATUS_FAILURE;

	prAdapter = prGlueInfo->prAdapter;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc != 2) {
		DBGLOG(REQ, ERROR, "wrong input parameter %d\n", i4Argc);
		return WLAN_STATUS_INVALID_DATA;
	}
	DBGLOG(REQ, TRACE, "argc is %i, %s\n", i4Argc, apcArgv[1]);

	i4Ret = kalkStrtou8(apcArgv[1], 0, &ucMinDelta);
	if (i4Ret) {
		DBGLOG(REQ, ERROR, "parse minimum delta error %d\n", i4Ret);
		return WLAN_STATUS_INVALID_DATA;
	}

	prAdapter->rWifiVar.ucRCMinRoamDelta = ucMinDelta;
	DBGLOG(REQ, DEBUG, "Set Roam minimum delta %d", ucMinDelta);

	return WLAN_STATUS_SUCCESS;
}

int testmode_set_roam_step_rssi(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	int32_t i4Argc = 0;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint8_t aucCmd[30] = {0};

	DBGLOG(REQ, TRACE, "command is %s\n", pcCommand);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (!prGlueInfo || !prGlueInfo->prAdapter)
		return WLAN_STATUS_FAILURE;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc != 2) {
		DBGLOG(REQ, ERROR, "wrong input parameter %d\n", i4Argc);
		return WLAN_STATUS_INVALID_DATA;
	}
	DBGLOG(REQ, TRACE, "argc is %i, %s\n", i4Argc, apcArgv[1]);

	kalSnprintf(aucCmd, sizeof(aucCmd),
			"%s %s", "RoamScan_StepRSSI", apcArgv[1]);

	return aisSendChipConfigCmd(prGlueInfo->prAdapter, aucCmd, TRUE);
}

int testmode_set_reconn_to_same_bssid(struct wiphy *wiphy,
	struct wireless_dev *wdev, char *pcCommand, int i4TotalLen)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	struct ADAPTER *prAdapter = NULL;
	int32_t i4Argc = 0, i4Ret = -1;
	int8_t *apcArgv[WLAN_CFG_ARGV_MAX] = {0};
	uint32_t u4Timeout = 0;

	DBGLOG(REQ, TRACE, "command is %s\n", pcCommand);

	WIPHY_PRIV(wiphy, prGlueInfo);
	if (!prGlueInfo || !prGlueInfo->prAdapter)
		return WLAN_STATUS_FAILURE;

	prAdapter = prGlueInfo->prAdapter;

	wlanCfgParseArgument(pcCommand, &i4Argc, apcArgv);
	if (i4Argc != 2) {
		DBGLOG(REQ, ERROR, "wrong input parameter %d\n", i4Argc);
		return WLAN_STATUS_INVALID_DATA;
	}
	DBGLOG(REQ, TRACE, "argc is %i, %s\n", i4Argc, apcArgv[1]);

	i4Ret = kalkStrtou32(apcArgv[1], 0, &u4Timeout);
	if (i4Ret) {
		DBGLOG(REQ, ERROR, "parse u4Timeout error %d\n", i4Ret);
		return WLAN_STATUS_INVALID_DATA;
	}

	prAdapter->rWifiVar.u2AisDeauthBlocklistTimeout = u4Timeout;
	DBGLOG(REQ, DEBUG, "Set u2AisDeauthBlocklistTimeout %d", u4Timeout);

	return WLAN_STATUS_SUCCESS;
}

struct STR_CMD_HANDLER str_cmd_ext_handlers[] = {
#if WLAN_INCLUDE_SYS
	{
		.pcCmdStr  = CMD_SETWSECINFO,
		.pfHandler = testmode_wifi_safe_mode,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
	{
		.pcCmdStr  = CMD_SET_FCC_CHANNEL,
		.pfHandler = testmode_wifi_fcc_channel,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = NULL,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
#endif
	{
		.pcCmdStr  = CMD_SET_INDOOR_CHANNELS,
		.pfHandler = testmode_set_indoor_ch,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
#if CFG_SUPPORT_LLW_SCAN && (CFG_EXT_VERSION < 3)
	{
		.pcCmdStr  = CMD_LATENCY_CRT_DATA_SET,
		.pfHandler = testmode_set_latency_crt_data,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
	{
		.pcCmdStr  = CMD_DWELL_TIME_SET,
		.pfHandler = testmode_set_scan_param,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(5),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
#endif
#if CFG_SUPPORT_SCAN_LOG
	{
		.pcCmdStr  = CMD_BCN_RECV_START,
		.pfHandler = testmode_set_bcn_recv_start,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_BCN_RECV_STOP,
		.pfHandler = testmode_set_bcn_recv_stop,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = NULL,
		.u4PolicySize = 0
	},
#endif
#ifdef CFG_MTK_CONNSYS_DEDICATED_LOG_PATH
	{
		.pcCmdStr  = CMD_DEBUG_LEVEL_SET,
		.pfHandler = testmode_set_debug_level,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u8_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u8_ext_policy)
	},
#endif
#if CFG_SAP_RPS_SUPPORT
	{
		.pcCmdStr  = CMD_ENABLE_SAP_RPS,
		.pfHandler = testmode_set_ap_rps,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(3),
		.policy    = rps_force_set_policy
	},
	{
		.pcCmdStr  = CMD_SET_SAP_RPS_PARAM,
		.pfHandler = testmode_set_rps_param,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(6),
		.policy    = rps_param_policy
	},
#endif
#if CFG_SAP_SUS_SUPPORT
	{
		.pcCmdStr  = CMD_SET_SAP_SUS,
		.pfHandler = testmode_set_ap_sus,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(3),
		.policy    = sap_sus_policy
	},
#endif
#if CFG_STAINFO_FEATURE
	{
		.pcCmdStr  = CMD_GET_STA_TRX_INFO,
		.pfHandler = testmode_get_sta_trx_info,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = sta_info_policy,
		.u4PolicySize = ARRAY_SIZE(sta_info_policy)
	},
#endif
#if CFG_SUPPORT_MANIPULATE_TID
	{
		.pcCmdStr  = CMD_MANIPULATE_TID_SET,
		.pfHandler = testmode_manipulate_tid,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(4),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
#endif
	{
		.pcCmdStr  = CMD_GET_BSSINFO,
		.pfHandler = testmode_get_bssinfo,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(1),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
#if CFG_STAINFO_FEATURE
	{
		.pcCmdStr  = CMD_GET_STAINFO,
		.pfHandler = testmode_get_sta_info,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = sta_info_policy,
		.u4PolicySize = ARRAY_SIZE(sta_info_policy)
	},
	{
		.pcCmdStr  = CMD_GET_CONN_REJECT_INFO,
		.pfHandler = testmode_get_conn_reject_info,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
#endif
#if CFG_SUPPORT_BW_SELECT
	{
		.pcCmdStr  = CMD_SET_MAX_BW,
		.pfHandler = testmode_set_max_bw,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(3),
		.policy    = set_max_bw_policy,
		.u4PolicySize = ARRAY_SIZE(set_max_bw_policy)
	},
	{
		.pcCmdStr  = CMD_GET_MAX_BW,
		.pfHandler = testmode_get_max_bw,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
#endif
#ifdef CFG_SUPPORT_TWT_EXT
	{
		.pcCmdStr  = CMD_TWT_SETUP,
		.pfHandler = twt_set_para,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_TWT_TEARDOWN,
		.pfHandler = twt_set_para,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_GET_TWT_CAP,
		.pfHandler = twt_set_para,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_GET_TWT_STATUS,
		.pfHandler = twt_set_para,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_SCHED_PM_SETUP,
		.pfHandler = scheduledpm_set_para,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_SCHED_PM_TEARDOWN,
		.pfHandler = scheduledpm_set_para,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_GET_SCHED_PM_STATUS,
		.pfHandler = scheduledpm_set_para,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_LEAKY_AP_ACTIVE_DETECT,
		.pfHandler = scheduledpm_set_para,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_LEAKY_AP_PASSIVE_DETECT_START,
		.pfHandler = scheduledpm_set_para,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_LEAKY_AP_PASSIVE_DETECT_END,
		.pfHandler = scheduledpm_set_para,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_LEAKY_AP_GRACE_PERIOD,
		.pfHandler = scheduledpm_set_para,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_SET_DELAYED_WAKEUP,
		.pfHandler = delay_wakeup_set_para,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_SET_DELAYED_WAKEUP_TYPE,
		.pfHandler = delay_wakeup_set_para,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
#endif
#if CFG_SUPPORT_NCHO
	{
		.pcCmdStr  = CMD_NCHO_ROAM_TRIGGER_SET,
		.pfHandler = testmode_set_ncho_roam_trigger,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = set_roam_trigger_ext_policy,
		.u4PolicySize = ARRAY_SIZE(set_roam_trigger_ext_policy)
	},
	{
		.pcCmdStr  = CMD_NCHO_ROAM_TRIGGER_GET,
		.pfHandler = testmode_get_ncho_roam_trigger,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_NCHO_ROAM_DELTA_SET,
		.pfHandler = testmode_set_ncho_roam_delta,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
	{
		.pcCmdStr  = CMD_NCHO_ROAM_DELTA_GET,
		.pfHandler = testmode_get_ncho_roam_delta,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_NCHO_ROAM_SCAN_PERIOD_SET,
		.pfHandler = testmode_set_ncho_roam_scn_period,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
	{
		.pcCmdStr  = CMD_NCHO_ROAM_SCAN_PERIOD_GET,
		.pfHandler = testmode_get_ncho_roam_scn_period,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_NCHO_ROAM_SCAN_CHANNELS_SET,
		.pfHandler = testmode_set_ncho_roam_scn_chnl_set,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
	{
		.pcCmdStr  = CMD_NCHO_ROAM_SCAN_CHANNELS_ADD,
		.pfHandler = testmode_set_ncho_roam_scn_chnl_add,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
	{
		.pcCmdStr  = CMD_NCHO_ROAM_SCAN_CHANNELS_GET,
		.pfHandler = testmode_get_ncho_roam_scn_chnl,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_NCHO_ROAM_SCAN_CONTROL_SET,
		.pfHandler = testmode_set_ncho_roam_scn_ctrl,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
	{
		.pcCmdStr  = CMD_NCHO_ROAM_SCAN_CONTROL_GET,
		.pfHandler = testmode_get_ncho_roam_scn_ctrl,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_NCHO_MODE_SET,
		.pfHandler = testmode_set_ncho_mode,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
	{
		.pcCmdStr  = CMD_NCHO_MODE_GET,
		.pfHandler = testmode_get_ncho_mode,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_NCHO_ROAM_SCAN_FREQS_GET,
		.pfHandler = testmode_get_ncho_roam_scn_freq,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_NCHO_ROAM_SCAN_FREQS_SET,
		.pfHandler = testmode_set_ncho_roam_scn_freq_set,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
	{
		.pcCmdStr  = CMD_NCHO_ROAM_SCAN_FREQS_ADD,
		.pfHandler = testmode_set_ncho_roam_scn_freq_add,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
	{
		.pcCmdStr  = CMD_NCHO_ROAM_BAND_GET,
		.pfHandler = testmode_get_ncho_roam_band,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_NCHO_ROAM_BAND_SET,
		.pfHandler = testmode_set_ncho_roam_band,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
	{
		.pcCmdStr  = CMD_GET_CU,
		.pfHandler = testmode_get_cu,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_REASSOC_FREQUENCY_LEGACY,
		.pfHandler = testmode_reassoc1,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(3),
		.policy    = reassoc_ext_policy,
		.u4PolicySize = ARRAY_SIZE(reassoc_ext_policy)
	},
	{
		.pcCmdStr  = CMD_REASSOC_FREQUENCY,
		.pfHandler = testmode_reassoc0,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(3),
		.policy    = reassoc_ext_policy,
		.u4PolicySize = ARRAY_SIZE(reassoc_ext_policy)
	},
	{
		.pcCmdStr  = CMD_REASSOC_LEGACY,
		.pfHandler = testmode_reassoc3,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(3),
		.policy    = reassoc_ext_policy,
		.u4PolicySize = ARRAY_SIZE(reassoc_ext_policy)
	},
	{
		.pcCmdStr  = CMD_REASSOC2,
		.pfHandler = testmode_reassoc2,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(3),
		.policy    = reassoc_ext_policy,
		.u4PolicySize = ARRAY_SIZE(reassoc_ext_policy)
	},
	{
		.pcCmdStr  = CMD_ADDROAMSCANCHANNELS_LEGACY,
		.pfHandler = testmode_add_roam_scn_chnl,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
	{
		.pcCmdStr  = CMD_GETROAMSCANCHANNELS_LEGACY,
		.pfHandler = testmode_get_roam_scn_chnl,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_GETROAMSCANFREQUENCIES_LEGACY,
		.pfHandler = testmode_get_roam_scn_freq,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_ADDROAMSCANFREQUENCIES_LEGACY,
		.pfHandler = testmode_add_roam_scn_freq,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
	{
		.pcCmdStr  = CMD_SETROAMSCANFREQUENCIES_LEGACY,
		.pfHandler = testmode_set_roam_scn_freq,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
	{
		.pcCmdStr  = CMD_SETROAMTRIGGER_LEGACY,
		.pfHandler = testmode_set_roam_trigger,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = set_roam_trigger_ext_policy,
		.u4PolicySize = ARRAY_SIZE(set_roam_trigger_ext_policy)
	},
	{
		.pcCmdStr  = CMD_GETROAMTRIGGER_LEGACY,
		.pfHandler = testmode_get_roam_trigger,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
#endif
#if (CFG_EXT_ROAMING_WTC == 1)
	{
		.pcCmdStr  = CMD_SET_WTC_MODE,
		.pfHandler = testmode_set_wtc_mode,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(7),
		.policy    = set_wtc_mode_policy,
		.u4PolicySize = ARRAY_SIZE(set_wtc_mode_policy)
	},
#endif /* CFG_EXT_ROAMING_WTC == 1 */
	{
		.pcCmdStr  = CMD_DISABLE_BTM_LEGACY,
		.pfHandler = testmode_set_disable_btm,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_SET_KEEP_ALIVE_INTERVAL,
		.pfHandler = testmode_set_keep_alive_interval,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u8_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u8_ext_policy)
	},
#if CFG_SUPPORT_ASSURANCE
	{
		.pcCmdStr  = CMD_SET_DISCONNECT_IES,
		.pfHandler = testmode_set_disconnect_ies,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
	{
		.pcCmdStr  = CMD_GET_ROAMING_REASON_ENABLED,
		.pfHandler = testmode_get_roaming_reason_enabled,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_SET_ROAMING_REASON_ENABLED,
		.pfHandler = testmode_set_roaming_reason_enabled,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
	{
		.pcCmdStr  = CMD_GET_BR_ERR_REASON_ENABLED,
		.pfHandler = testmode_get_br_err_reason_enabled,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_SET_BR_ERR_REASON_ENABLED,
		.pfHandler = testmode_set_br_err_reason_enabled,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
#endif
#if (CFG_SUPPORT_802_11BE_MLO == 1)
#if (CFG_SUPPORT_MLC == 1)
	{
		.pcCmdStr  = CMD_SET_ML,
		.pfHandler = testmode_set_ml,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = NULL
	},
	{
		.pcCmdStr  = CMD_GET_ML,
		.pfHandler = testmode_get_ml,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL
	},
#endif /* CFG_SUPPORT_MLC == 1 */
	{
		.pcCmdStr  = CMD_SET_WIFI7_ENABLE,
		.pfHandler = testmode_set_wifi7_enable,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(2),
		.policy    = NULL
	},
	{
		.pcCmdStr  = CMD_SET_NUM_ALLOWED_MLO_LINK,
		.pfHandler = testmode_set_num_allowed_mlo_link,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(2),
		.policy    = NULL
	},
#if (CFG_SUPPORT_ML_CHNL_CONDITION == 1)
	{
		.pcCmdStr  = CMD_MEASURE_ML_CHANNEL,
		.pfHandler = testmode_measure_ml_chnl_condition,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL
	},
#endif /* CFG_SUPPORT_ML_CHNL_CONDITION */
#endif /* CFG_SUPPORT_802_11BE_MLO */
#if CFG_SUPPORT_TX_ANT_CTRL
	{
		.pcCmdStr  = CMD_SET_TX_ANT_MODE,
		.pfHandler = testmode_set_tx_ant_mode,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = NULL
	},
	{
		.pcCmdStr  = CMD_GET_TX_ANT_MODE,
		.pfHandler = testmode_get_tx_ant_mode,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL
	},
#endif /* CFG_SUPPORT_TX_ANT_CTRL */
	{
		.pcCmdStr  = CMD_SETROAMTRIGGERTYPE,
 		.pfHandler = testmode_set_enable_roam_trigger_type,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = set_roam_type_policy,
		.u4PolicySize = ARRAY_SIZE(set_roam_type_policy)
	},
	{
		.pcCmdStr  = CMD_SETROAMSCOREBANDWEIGHT,
		.pfHandler = testmode_set_roam_score_band_weight,
		.argPolicy = VERIFY_MIN_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u8_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u8_ext_policy)
	},
	{
		.pcCmdStr  = CMD_SETROAMSCANPERIOD_LEGACY,
		.pfHandler = testmode_set_roam_scan_period,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u8_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u8_ext_policy)
	},
	{
		.pcCmdStr  = CMD_GETROAMSCANPERIOD_LEGACY,
		.pfHandler = testmode_get_roam_scan_period,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_SETROAMBAND_LEGACY,
		.pfHandler = testmode_set_roam_band,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u8_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u8_ext_policy)
	},
	{
		.pcCmdStr  = CMD_GETROAMBAND_LEGACY,
		.pfHandler = testmode_get_roam_band,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_SETROAMDELTA_LEGACY,
		.pfHandler = testmode_set_roam_delta,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u8_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u8_ext_policy)
	},
	{
		.pcCmdStr  = CMD_GETROAMDELTA_LEGACY,
		.pfHandler = testmode_get_roam_delta,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_GET_ARG_NUM(1),
		.policy    = NULL,
		.u4PolicySize = 0
	},
	{
		.pcCmdStr  = CMD_SETMINROAMDELTA,
		.pfHandler = testmode_set_min_roam_delta,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u8_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u8_ext_policy)
	},
	{
		.pcCmdStr  = CMD_SETROAMSTEPRSSI,
		.pfHandler = testmode_set_roam_step_rssi,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u8_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u8_ext_policy)
	},
	{
		.pcCmdStr  = CMD_SETRECONNTOSAMEBSSID,
		.pfHandler = testmode_set_reconn_to_same_bssid,
		.argPolicy = VERIFY_EXACT_ARG_NUM,
		.ucArgNum  = COMMON_CMD_SET_ARG_NUM(2),
		.policy    = u32_ext_policy,
		.u4PolicySize = ARRAY_SIZE(u32_ext_policy)
	},
};

PRIV_CMD_FUNCTION get_priv_cmd_ext_handler(uint8_t *cmd, int32_t len)
{
	uint8_t ucIdx = 0;
	uint32_t ret = WLAN_STATUS_FAILURE;
	int8_t *pcCmd;
	int32_t i4CmdSize;
	uint32_t cmdLen;

	for (ucIdx = 0; ucIdx < sizeof(priv_cmd_ext_handlers) / sizeof(struct
				PRIV_CMD_HANDLER); ucIdx++) {
		cmdLen = strlen(priv_cmd_ext_handlers[ucIdx].pcCmdStr);
		if (len >= cmdLen &&
			strnicmp(cmd, priv_cmd_ext_handlers[ucIdx].pcCmdStr,
			     cmdLen) == 0) {
			/* skip the pcCmdStr without cmd postfix */
			if (cmd[cmdLen] != '\0' && cmd[cmdLen] != '\n' &&
				cmd[cmdLen] != ' ')
				continue;

			i4CmdSize = len + 1;
			pcCmd = (int8_t *) kalMemAlloc(i4CmdSize, VIR_MEM_TYPE);
			if (!pcCmd) {
				DBGLOG(REQ, WARN, "alloc mem failed\n");
				return 0;
			}
			kalMemZero(pcCmd, i4CmdSize);
			kalMemCopy(pcCmd, cmd, len);
			pcCmd[i4CmdSize - 1] = '\0';

			DBGLOG(REQ, LOUD,
				"ioctl priv command is [%s], argPolicy[%d] argNum[%d] u4PolicySize[%d]\n",
				pcCmd,
				priv_cmd_ext_handlers[ucIdx].argPolicy,
				priv_cmd_ext_handlers[ucIdx].ucArgNum,
				priv_cmd_ext_handlers[ucIdx].u4PolicySize);

			ret = cmd_validate(pcCmd,
				priv_cmd_ext_handlers[ucIdx].argPolicy,
				priv_cmd_ext_handlers[ucIdx].ucArgNum,
				priv_cmd_ext_handlers[ucIdx].policy,
				priv_cmd_ext_handlers[ucIdx].u4PolicySize);

			if (pcCmd)
				kalMemFree(pcCmd, VIR_MEM_TYPE, i4CmdSize);

			if (ret != WLAN_STATUS_SUCCESS) {
				DBGLOG(REQ, WARN, "Command validate fail\n");
				return NULL;
			}
			return priv_cmd_ext_handlers[ucIdx].pfHandler;
		}
	}
	return NULL;
}

STR_CMD_FUNCTION get_str_cmd_ext_handler(uint8_t *cmd, int32_t len)
{
	uint8_t ucIdx = 0;
	uint32_t ret = WLAN_STATUS_FAILURE;
	int8_t *pcCmd;
	int32_t i4CmdSize;
	uint32_t cmdLen;

	for (ucIdx = 0; ucIdx < sizeof(str_cmd_ext_handlers) / sizeof(struct
				STR_CMD_HANDLER); ucIdx++) {
		cmdLen = strlen(str_cmd_ext_handlers[ucIdx].pcCmdStr);
		if (len >= cmdLen &&
			strnicmp(cmd, str_cmd_ext_handlers[ucIdx].pcCmdStr,
				 cmdLen) == 0) {
			/* skip the pcCmdStr without cmd postfix */
			if (cmd[cmdLen] != '\0' && cmd[cmdLen] != ' ')
				continue;

			i4CmdSize = len + 1;
			pcCmd = (int8_t *) kalMemAlloc(i4CmdSize, VIR_MEM_TYPE);
			if (!pcCmd) {
				DBGLOG(REQ, WARN, "alloc mem failed\n");
				return 0;
			}
			kalMemZero(pcCmd, i4CmdSize);
			kalMemCopy(pcCmd, cmd, len);
			pcCmd[i4CmdSize - 1] = '\0';

			DBGLOG(REQ, LOUD,
				"vendor str command is [%s], argPolicy[%d] argNum[%d] u4PolicySize[%d]\n",
				pcCmd,
				str_cmd_ext_handlers[ucIdx].argPolicy,
				str_cmd_ext_handlers[ucIdx].ucArgNum,
				str_cmd_ext_handlers[ucIdx].u4PolicySize);

			ret = cmd_validate(pcCmd,
				str_cmd_ext_handlers[ucIdx].argPolicy,
				str_cmd_ext_handlers[ucIdx].ucArgNum,
				str_cmd_ext_handlers[ucIdx].policy,
				str_cmd_ext_handlers[ucIdx].u4PolicySize);

			if (pcCmd)
				kalMemFree(pcCmd, VIR_MEM_TYPE, i4CmdSize);

			if (ret != WLAN_STATUS_SUCCESS) {
				DBGLOG(REQ, WARN, "Command validate fail\n");
				return NULL;
			}
			return str_cmd_ext_handlers[ucIdx].pfHandler;
		}
	}
	return NULL;
}
#endif
#endif
