/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*
 * Log: gl_vendor_hal.h
 *
 * 2025/10/22
 * MTK defines that common with hal. To prevent driver and hal mismatch.
 */

#ifndef _GL_VENDOR_HAL_H
#define _GL_VENDOR_HAL_H

#define OUI_MTK 0x000CE7

/* MTK subcmds should be here */
enum MTK_WIFI_VENDOR_SUB_COMMAND {
	MTK_SUBCMD_TRIGGER_RESET = 1,
	MTK_SUBCMD_GET_RADIO_COMBO_MATRIX = 2,
	MTK_SUBCMD_NAN = 12,
	MTK_SUBCMD_SET_SCAN_PARAM = 13,
	MTK_SUBCMD_GET_APF_CAPABILITIES = 14,
	MTK_SUBCMD_SET_PACKET_FILTER = 15,
	MTK_SUBCMD_READ_PACKET_FILTER = 16,
	MTK_SUBCMD_CSI = 17,
	MTK_SUBCMD_GET_TRX_STATS = 48,
	MTK_SUBCMD_SET_TX_LAT_MONTR_PARAM = 49,
	MTK_SUBCMD_GET_WFD_PRED_TX_BR = 50,
	MTK_SUBCMD_SET_WFD_TX_BR_MONTR = 51,
	MTK_SUBCMD_NDP = 81,
	MTK_SUBCMD_GET_USABLE_CHANNEL = 82,
	MTK_SUBCMD_GET_CHIP_CAPABILITIES = 83,
	MTK_SUBCMD_GET_CHIP_CONCURRENCY_MATRIX = 84,
#if CFG_SUPPORT_WIFI_ADJUST_DTIM
	MTK_SUBCMD_SET_CHIP_DTIM_PERIOD = 85,
#endif
	MTK_SUBCMD_SET_MLO_MODE = 86,
	MTK_SUBCMD_NAN_EXT = 92,
#if CFG_SUPPORT_NAN_R4_PAIRING
	MTK_SUBCMD_NAN_PASN_RSP = 96,
	MTK_SUBCMD_NAN_PASN_SETKEY = 97,
	MTK_SUBCMD_NAN_PASN_CONFIRM = 98,
#endif /* CFG_SUPPORT_NAN_R4_PAIRING */

	MTK_SUBCMD_STRING_CMD = 0x2454,
	MTK_SUBCMD_IW_CMD = 0x2455,
	MTK_SUBCMD_IW_CMD_DRIVER = 0x2456,
};

enum ANDROID_VENDOR_SUB_COMMAND {
	/* Don't use 0 as a valid subcommand */
	ANDROID_NL80211_SUBCMD_UNSPECIFIED,

	/* Define all vendor startup commands between 0x0 and 0x0FFF */
	ANDROID_NL80211_SUBCMD_WIFI_RANGE_START = 0x0001,
	ANDROID_NL80211_SUBCMD_WIFI_RANGE_END	= 0x0FFF,

	/* Define all GScan related commands between 0x1000 and 0x10FF */
	ANDROID_NL80211_SUBCMD_GSCAN_RANGE_START = 0x1000,
	ANDROID_NL80211_SUBCMD_GSCAN_RANGE_END	 = 0x10FF,

	/* Define all RTT related commands between 0x1100 and 0x11FF */
	ANDROID_NL80211_SUBCMD_RTT_RANGE_START = 0x1100,
	ANDROID_NL80211_SUBCMD_RTT_RANGE_END   = 0x11FF,

	ANDROID_NL80211_SUBCMD_LSTATS_RANGE_START = 0x1200,
	ANDROID_NL80211_SUBCMD_LSTATS_RANGE_END   = 0x12FF,

	/* Define all Logger related commands between 0x1400 and 0x14FF */
	ANDROID_NL80211_SUBCMD_DEBUG_RANGE_START = 0x1400,
	ANDROID_NL80211_SUBCMD_DEBUG_RANGE_END	 = 0x14FF,

	/* Define all wifi offload related commands between 0x1600 and 0x16FF */
	ANDROID_NL80211_SUBCMD_WIFI_OFFLOAD_RANGE_START = 0x1600,
	ANDROID_NL80211_SUBCMD_WIFI_OFFLOAD_RANGE_END	= 0x16FF,

	/* This is reserved for future usage */

};

enum GOOGLE_WIFI_VENDOR_SUB_COMMAND {
	WIFI_SUBCMD_GET_CHANNEL_LIST = ANDROID_NL80211_SUBCMD_WIFI_RANGE_START,

	WIFI_SUBCMD_GET_FEATURE_SET = 0x2,
	WIFI_SUBCMD_GET_FEATURE_SET_MATRIX = 0x3,
	WIFI_SUBCMD_SET_PNO_RANDOM_MAC_OUI = 0x4,
	WIFI_SUBCMD_NODFS_SET = 0x5,
	WIFI_SUBCMD_SET_COUNTRY_CODE = 0x6,
	WIFI_SUBCMD_SET_RSSI_MONITOR = 0x7,

	/* Add more sub commands here */
	WIFI_SUBCMD_GET_ROAMING_CAPABILITIES = 0x8,
	WIFI_SUBCMD_SET_ROAMING = 0x9,
	WIFI_SUBCMD_CONFIG_ROAMING = 0xa,
	WIFI_SUBCMD_ENABLE_ROAMING = 0xb,
	WIFI_SUBCMD_SELECT_TX_POWER_SCENARIO = 0xc,
	WIFI_SUBCMD_SET_MULTISTA_PRIMARY_CONNECTION = 0xd,
	WIFI_SUBCMD_SET_MULTISTA_USE_CASE = 0xe,
	WIFI_SUBCMD_CHANNEL_POLICY = 0x10,
	WIFI_SUBCMD_SET_LATENCY_MODE = 0x11,
};

/* MTK events should be here */
enum MTK_WIFI_VENDOR_EVENT {
	MTK_EVENT_DRIVER_ERROR = 8,
	MTK_EVENT_GENERIC_RESPONSE = 10,
	MTK_EVENT_BIGDATA_PIP = 11,
	MTK_EVENT_NAN = 12,
	MTK_EVENT_OP_MODE_CHANGE = 14,
	MTK_EVENT_TRIGGER_RESET = 15,
	MTK_EVENT_CSI = 17,
	MTK_EVENT_RING_EVENT = 26,
	MTK_EVENT_NDP = 81,
	MTK_EVENT_NAN_EXT = 92,
#if CFG_SUPPORT_NAN_R4_PAIRING
	MTK_EVENT_NAN_PASN = 95,
#endif /* CFG_SUPPORT_NAN_R4_PAIRING */
};

enum NL80211_VENDOR_CHIP_CAPABILITIES {
	MAX_MLO_ASSOCIATION_LINK_COUNT         = 1,
	MAX_MLO_STR_LINK_COUNT                 = 2,
	MAX_CONCURRENT_TDLS_SESSION_COUNT      = 3,

	NUM_CHIP_CAPABILITIES /* keep last */
};

enum WIFI_APF_ATTRIBUTE {
	APF_ATTRIBUTE_INVALID = 0,
	APF_ATTRIBUTE_VERSION,
	APF_ATTRIBUTE_MAX_LEN,
	APF_ATTRIBUTE_PROGRAM,
	APF_ATTRIBUTE_PROGRAM_LEN,
	APF_ATTRIBUTE_MAX
};

#if CFG_SUPPORT_NAN
enum WIFI_VENDOR_NAN {
	MTK_WLAN_VENDOR_ATTR_INVALID = 0,
	MTK_WLAN_VENDOR_ATTR_NAN = 2,
	MTK_WLAN_VENDOR_ATTR_NAN_PASN_STATE = 12,
	MTK_WLAN_VENDOR_ATTR_NAN_PASN_M1_REQ_PARAM = 13,
	MTK_WLAN_VENDOR_ATTR_NAN_PASN_M1_IND_PARAM = 14,
	MTK_WLAN_VENDOR_ATTR_NAN_PASN_M2_REQ_PARAM = 15,
	MTK_WLAN_VENDOR_ATTR_NAN_PASN_M2_IND_PARAM = 16,
	MTK_WLAN_VENDOR_ATTR_NAN_PASN_M3_REQ_PARAM = 17,
	MTK_WLAN_VENDOR_ATTR_NAN_PASN_M3_IND_PARAM = 18,
	MTK_WLAN_VENDOR_ATTR_NAN_PASN_RAW_FRAME = 19,
	MTK_WLAN_VENDOR_ATTR_NAN_PASN_SET_KEY = 20,
	/* keep last */
	MTK_WLAN_VENDOR_ATTR_AFTER_LAST,
	MTK_WLAN_VENDOR_ATTR_MAX = MTK_WLAN_VENDOR_ATTR_AFTER_LAST - 1,
};
#endif /* CFG_SUPPORT_NAN */

#if CFG_SUPPORT_WIFI_ADJUST_DTIM
enum WIFI_SET_DTIM_PARAMS_ATTRIBUTE {
	WIFI_ATTR_SET_DTIM_PARAMS = 1,
	WIFI_ATTR_SET_DTIM_MAX
};
#endif

enum WIFI_RESET_TRIGGERED_ATTRIBUTE {
	WIFI_ATTRIBUTE_RESET_REASON = 1,
};

#if CFG_SUPPORT_CSI
enum WIFI_VENDOR_CSI {
	MTK_WLAN_VENDOR_ATTR_CSI = 5,
};
#endif

enum WIFI_MLO_MODE_ATTRIBUTE {
	MTK_MLO_MODE_ATTRIBUTE_INVALID,
	MTK_MLO_MODE_ATTRIBUTE_MLO_MODE,
	MTK_MLO_MODE_ATTRIBUTE_MAX
};

enum mtk_wlan_ndp_sub_cmd {
	MTK_WLAN_VENDOR_ATTR_NDP_INVALID = 0,
	/* Command to create a NAN data path interface */
	MTK_WLAN_VENDOR_ATTR_NDP_INTERFACE_CREATE = 1,
	/* Command to delete a NAN data path interface */
	MTK_WLAN_VENDOR_ATTR_NDP_INTERFACE_DELETE = 2,
	/* Command to initiate a NAN data path session */
	MTK_WLAN_VENDOR_ATTR_NDP_INITIATOR_REQUEST = 3,
	/* Command to notify if the NAN data path session was sent */
	MTK_WLAN_VENDOR_ATTR_NDP_INITIATOR_RESPONSE = 4,
	/* Command to respond to NAN data path session */
	MTK_WLAN_VENDOR_ATTR_NDP_RESPONDER_REQUEST = 5,
	/* Command to notify on the responder about the response */
	MTK_WLAN_VENDOR_ATTR_NDP_RESPONDER_RESPONSE = 6,
	/* Command to initiate a NAN data path end */
	MTK_WLAN_VENDOR_ATTR_NDP_END_REQUEST = 7,
	/* Command to notify the if end request was sent */
	MTK_WLAN_VENDOR_ATTR_NDP_END_RESPONSE = 8,
	/* Command to notify the peer about the end request */
	MTK_WLAN_VENDOR_ATTR_NDP_REQUEST_IND = 9,
	/* Command to confirm the NAN data path session is complete */
	MTK_WLAN_VENDOR_ATTR_NDP_CONFIRM_IND = 10,
	/* Command to indicate the peer about the end request being received */
	MTK_WLAN_VENDOR_ATTR_NDP_END_IND = 11,
	/* Command to indicate the peer of schedule update */
	MTK_WLAN_VENDOR_ATTR_NDP_SCHEDULE_UPDATE_IND = 12,
	/* Command to transmit Out-of-bound action frame for keep-alive */
	MTK_WLAN_VENDOR_ATTR_NDP_OOB_ACTION_TX = 13,
	/* Command to set power save mode by NDP */
	MTK_WLAN_VENDOR_ATTR_NDP_POWERSAVE_MODE = 13,
	/* Command to transmit Out-of-bound action frame was sent */
	MTK_WLAN_VENDOR_ATTR_NDP_OOB_ACTION_TX_STATUS = 14,
};


enum mtk_wlan_vendor_attr_ndp_params {
	MTK_WLAN_VENDOR_ATTR_NDP_PARAM_INVALID = 0,
	/* Unsigned 32-bit value */
	MTK_WLAN_VENDOR_ATTR_NDP_SUBCMD,
	/* Unsigned 16-bit value */
	MTK_WLAN_VENDOR_ATTR_NDP_TRANSACTION_ID,
	/* NL attributes for data used NDP SUB cmds
	 * Unsigned 32-bit value indicating a service info
	 */
	MTK_WLAN_VENDOR_ATTR_NDP_SERVICE_INSTANCE_ID,
	/* Unsigned 32-bit value; channel frequency in MHz */
	MTK_WLAN_VENDOR_ATTR_NDP_CHANNEL,
	/* Interface Discovery MAC address. An array of 6 Unsigned int8 */
	MTK_WLAN_VENDOR_ATTR_NDP_PEER_DISCOVERY_MAC_ADDR,
	/* Interface name on which NDP is being created */
	MTK_WLAN_VENDOR_ATTR_NDP_IFACE_STR,
	/* Unsigned 32-bit value for security */
	MTK_WLAN_VENDOR_ATTR_NDP_CONFIG_SECURITY,
	/* Unsigned 32-bit value for QoS */
	MTK_WLAN_VENDOR_ATTR_NDP_CONFIG_QOS,
	/* Array of u8 */
	MTK_WLAN_VENDOR_ATTR_NDP_APP_INFO,
	/* Unsigned 32-bit value for NDP instance Id */
	MTK_WLAN_VENDOR_ATTR_NDP_INSTANCE_ID,
	/* Array of instance Ids */
	MTK_WLAN_VENDOR_ATTR_NDP_INSTANCE_ID_ARRAY,
	/* Unsigned 32-bit value for initiator/responder NDP response code */
	MTK_WLAN_VENDOR_ATTR_NDP_RESPONSE_CODE,
	/* NDI MAC address. An array of 6 Unsigned int8 */
	MTK_WLAN_VENDOR_ATTR_NDP_NDI_MAC_ADDR,
	/* Unsigned 32-bit value errors types returned by driver
	 * wifi_nan.h in AOSP project platform/hardware/libhardware_legacy
	 * NanStatusType includes these values.
	 */
	MTK_WLAN_VENDOR_ATTR_NDP_DRV_RESPONSE_STATUS_TYPE,
	/* Unsigned 32-bit value error values returned by driver */
	MTK_WLAN_VENDOR_ATTR_NDP_DRV_RETURN_VALUE,
	/* Unsigned 32-bit value for Channel setup configuration
	 * The wifi_nan.h in AOSP project platform/hardware/
	 * libhardware_legacy
	 * NanDataPathChannelCfg includes these values.
	 */
	MTK_WLAN_VENDOR_ATTR_NDP_CHANNEL_CONFIG,

	/* Unsigned 32-bit value for Cipher Suite Shared Key Type */
	MTK_WLAN_VENDOR_ATTR_NDP_CSID,
	/* Array of u8: len = NAN_PMK_INFO_LEN 32 bytes */
	MTK_WLAN_VENDOR_ATTR_NDP_PMK,
	/* Security Context Identifier that contains the PMKID
	 * Array of u8: len = NAN_SCID_BUF_LEN 1024 bytes
	 */
	MTK_WLAN_VENDOR_ATTR_NDP_SCID,
	/* Array of u8: len = NAN_SECURITY_MAX_PASSPHRASE_LEN 63 bytes */
	MTK_WLAN_VENDOR_ATTR_NDP_PASSPHRASE,
	/* Array of u8: len = NAN_MAX_SERVICE_NAME_LEN 255 bytes */
	MTK_WLAN_VENDOR_ATTR_NDP_SERVICE_NAME,
	/* Unsigned 32-bit bitmap indicating schedule update
	 * BIT_0: NSS Update
	 * BIT_1: Channel list update
	 */
	MTK_WLAN_VENDOR_ATTR_NDP_SCHEDULE_UPDATE_REASON,
	/* Unsigned 32-bit value for NSS */
	MTK_WLAN_VENDOR_ATTR_NDP_NSS,
	/* Unsigned 32-bit value for NUMBER NDP CHANNEL */
	MTK_WLAN_VENDOR_ATTR_NDP_NUM_CHANNELS,
	/* Unsigned 32-bit value for CHANNEL BANDWIDTH
	 * 0:20 MHz, 1:40 MHz, 2:80 MHz, 3:160 MHz
	 */
	MTK_WLAN_VENDOR_ATTR_NDP_CHANNEL_WIDTH,
	/* Array of channel/band width */
	MTK_WLAN_VENDOR_ATTR_NDP_CHANNEL_INFO,
	/* IPv6 address used by NDP (in network byte order), 16 bytes array.
	 * This attribute is used and optional for ndp request, ndp response,
	 * ndp indication, and ndp confirm.
	 */
	MTK_WLAN_VENDOR_ATTR_NDP_IPV6_ADDR = 27,
	/* Unsigned 16-bit value indicating transport port used by NDP.
	 * This attribute is used and optional for ndp response, ndp indication,
	 * and ndp confirm.
	 */
	MTK_WLAN_VENDOR_ATTR_NDP_TRANSPORT_PORT = 28,
	/* Unsigned 8-bit value indicating protocol used by NDP and assigned by
	 * the Internet Assigned Numbers Authority (IANA) as per:
	 * https://www.iana.org/assignments/protocol-numbers/
	 * protocol-numbers.xhtml
	 * This attribute is used and optional for ndp response, ndp indication,
	 * and ndp confirm.
	 */
	MTK_WLAN_VENDOR_ATTR_NDP_TRANSPORT_PROTOCOL = 29,

	/* Unsigned 32-bit value in order to choose NDP NDI */
	MTK_WLAN_VENDOR_ATTR_NDP_DATA_INTERFACE = 30,
	/* Initiator MAC address. An array of 6 Unsigned int8 */
	MTK_WLAN_VENDOR_ATTR_NDP_INITIATOR_MAC_ADDRESS = 31,
	/* Multicast address. An array of 6 Unsigned int8 */
	MTK_WLAN_VENDOR_ATTR_NDP_MULTICAST_ADDR = 32,
	MTK_WLAN_VENDOR_ATTR_NDP_UPDATE_CONFIG = 33,
	MTK_WLAN_VENDOR_ATTR_NDP_LATENCY = 34,
	MTK_WLAN_VENDOR_ATTR_NDP_TPUT = 35,

	/* R4 security */
	MTK_WLAN_VENDOR_ATTR_NDP_CSIA = 40,
	MTK_WLAN_VENDOR_ATTR_NDP_GTK_PROTECTION = 41,
	/* keep last */
	MTK_WLAN_VENDOR_ATTR_NDP_PARAMS_AFTER_LAST,
	MTK_WLAN_VENDOR_ATTR_NDP_PARAMS_MAX =
		MTK_WLAN_VENDOR_ATTR_NDP_PARAMS_AFTER_LAST - 1,
};

enum mtk_wlan_vendor_attr_ndp_cfg_security {
	/* Security info will be added when proposed in the specification */
	MTK_WLAN_VENDOR_ATTR_NDP_SECURITY_TYPE = 1,
};
#endif /* _GL_VENDOR_HAL_H */
