/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file   rsn.h
 *  \brief  The wpa/rsn related define, macro and structure are described here.
 */

#ifndef _RTT_H
#define _RTT_H

#if CFG_SUPPORT_RTT
/*******************************************************************************
 *                         C O M P I L E R   F L A G S
 *******************************************************************************
 */

/*******************************************************************************
 *                    E X T E R N A L   R E F E R E N C E S
 *******************************************************************************
 */
#include "wlan_lib.h"

#if CFG_SUPPORT_PASN
#include "pasn.h"
#endif

/*******************************************************************************
 *                              C O N S T A N T S
 *******************************************************************************
 */
#define RTT_DUMP_RESULT_LAYOUT 0

/*******************************************************************************
 *                             D A T A   T Y P E S
 *******************************************************************************
 */

/* Ranging status (wifi_rtt_status) */
enum ENUM_RTT_STATUS {
	RTT_STATUS_SUCCESS = 0,
	/* general failure status */
	RTT_STATUS_FAILURE = 1,
	/* target STA does not respond to request */
	RTT_STATUS_FAIL_NO_RSP = 2,
	/* request rejected. Applies to 2-sided RTT only */
	RTT_STATUS_FAIL_REJECTED = 3,
	RTT_STATUS_FAIL_NOT_SCHEDULED_YET = 4,
	/* timing measurement times out */
	RTT_STATUS_FAIL_TM_TIMEOUT = 5,
	/* Target on different channel, cannot range */
	RTT_STATUS_FAIL_AP_ON_DIFF_CHANNEL = 6,
	/* ranging not supported */
	RTT_STATUS_FAIL_NO_CAPABILITY = 7,
	/* request aborted for unknown reason */
	RTT_STATUS_ABORTED = 8,
	/* Invalid T1-T4 timestamp */
	RTT_STATUS_FAIL_INVALID_TS = 9,
	/* 11mc protocol failed */
	RTT_STATUS_FAIL_PROTOCOL = 10,
	/* request could not be scheduled */
	RTT_STATUS_FAIL_SCHEDULE = 11,
	/* responder cannot collaborate at time of request */
	RTT_STATUS_FAIL_BUSY_TRY_LATER = 12,
	/* bad request args */
	RTT_STATUS_INVALID_REQ = 13,
	/* WiFi not enabled */
	RTT_STATUS_NO_WIFI = 14,
	/* Responder overrides param info, cannot range with new params */
	RTT_STATUS_FAIL_FTM_PARAM_OVERRIDE = 15,
	/* Negotiation failure */
	RTT_STATUS_NAN_RANGING_PROTOCOL_FAILURE = 16,
	/* concurrency not supported (NDP+RTT) */
	RTT_STATUS_NAN_RANGING_CONCURRENCY_NOT_SUPPORTED = 17,
	/* Secure Ranging failed due to invalid AKM */
	/* (Authentication and Key Management) */
	RTT_STATUS_SECURE_RANGING_FAILURE_INVALID_AKM = 18,
	/* Secure Ranging failed due to invalid Cipher */
	RTT_STATUS_SECURE_RANGING_FAILURE_INVALID_CIPHER = 19,
	/* Secure Ranging failed due to invalid configuration */
	RTT_STATUS_SECURE_RANGING_FAILURE_INVALID_CONFIG = 20,
	/* Secure ranging rejected by the AP.2 */
	RTT_STATUS_SECURE_RANGING_FAILURE_REJECTED = 21,
	/* Secure ranging failure unknown */
	RTT_STATUS_SECURE_RANGING_FAILURE_UNKNOWN = 22,
};

/* RTT peer type (rtt_peer_type) */
enum ENUM_RTT_PEER_TYPE {
	RTT_PEER_AP         = 0x1,
	RTT_PEER_STA        = 0x2,
	RTT_PEER_P2P_GO     = 0x3,
	RTT_PEER_P2P_CLIENT = 0x4,
	RTT_PEER_NAN_RSTA   = 0x5,
	RTT_PEER_NAN_ISTA   = 0x6
};

/* RTT Measurement Bandwidth (wifi_rtt_bw) */
enum ENUM_WIFI_RTT_BW {
	WIFI_RTT_BW_5   = 0x01,
	WIFI_RTT_BW_10  = 0x02,
	WIFI_RTT_BW_20  = 0x04,
	WIFI_RTT_BW_40  = 0x08,
	WIFI_RTT_BW_80  = 0x10,
	WIFI_RTT_BW_160 = 0x20,
	WIFI_RTT_BW_320 = 0x40
};

/* RTT Measurement Preamble (wifi_rtt_preamble) */
enum ENUM_WIFI_RTT_PREAMBLE {
	WIFI_RTT_PREAMBLE_INVALID = 0x0,
	WIFI_RTT_PREAMBLE_LEGACY  = 0x1,
	WIFI_RTT_PREAMBLE_HT      = 0x2,
	WIFI_RTT_PREAMBLE_VHT     = 0x4,
	WIFI_RTT_PREAMBLE_HE      = 0x8,
	WIFI_RTT_PREAMBLE_EHT     = 0x10
};

/* RTT Type (wifi_rtt_type) */
enum ENUM_RTT_TYPE {
	RTT_TYPE_1_SIDED = 0x1,
	RTT_TYPE_2_SIDED = 0x2, /* Deprecated. Use RTT_TYPE_11MC instead. */
	RTT_TYPE_11MC = RTT_TYPE_2_SIDED,
	RTT_TYPE_11AZ_NTB = 0x3,
	RTT_TYPE_11AZ_NTB_SECURE = 0x4,
};

/* RTT AKM type (wifi_rtt_akm) */
enum ENUM_RTT_WPA_AKM_TYPE {
	RTT_WPA_KEY_MGMT_NONE = 0x0,
	RTT_WPA_KEY_MGMT_PASN = 0x1,
	RTT_WPA_KEY_MGMT_SAE = 0x2,
	RTT_WPA_KEY_MGMT_EAP_FT_SHA256 = 0x4,
	RTT_WPA_KEY_MGMT_FT_PSK_SHA256 = 0x8,
	RTT_WPA_KEY_MGMT_EAP_FT_SHA384 = 0x10,
	RTT_WPA_KEY_MGMT_FT_PSK_SHA384 = 0x20,
	RTT_WPA_KEY_MGMT_EAP_FILS_SHA256 = 0x40,
	RTT_WPA_KEY_MGMT_EAP_FILS_SHA384 = 0x80
};

/* RTT cipher suite (wifi_rtt_cipher_suite) */
enum ENUM_RTT_WPA_CIPHER_SUITE {
	RTT_WPA_CIPHER_NONE = 0x0,
	RTT_WPA_CIPHER_CCMP_128 = 0x1,
	RTT_WPA_CIPHER_CCMP_256 = 0x2,
	RTT_WPA_CIPHER_GCMP_128 = 0x4,
	RTT_WPA_CIPHER_GCMP_256 = 0x8,
};

#define RTT_SECURITY_MAX_PASSPHRASE_LEN 63
#define PMKID_LEN 16
#define RTT_MAX_COOKIE_LEN 255

/* wifi_rtt_pasn_config */
struct RTT_PASN_CONFIG {
	/* Base Authentication and Key Management (AKM) protocol used for PASN
	 * -> ENUM_RTT_AKM_TYPE
	 */
	uint32_t u4BaseAkm;
	/* Pairwise cipher suite used for the PTKSA (Pairwise Transient Key
	 * Security Association) -> ENUM_RTT_CIPHER_SUITE
	 */
	uint32_t u4CipherSuite;
	uint8_t ucPassphraseLen;
	/* Passphrase for the base AKM. This can be empty based on the AKM
	 * type.
	 */
	uint8_t aucPassphrase[RTT_SECURITY_MAX_PASSPHRASE_LEN];
	uint8_t ucPmkidLen;
	/* PMKID corresponding to the cached PMK from the base AKM. PMKID can
	 * be null if no cached PMK is present.
	 */
	uint8_t aucPmkid[PMKID_LEN];
	/* Comeback cookie length. If the length is 0, it indicates there is
	 * no cookie.
	 */
	uint8_t ucComebackCookieLen;
	/* Comeback cookie indicated over wifi_rtt_result_v4 */
	uint8_t aucComebackCookie[RTT_MAX_COOKIE_LEN];
};

struct RTT_SECURE_CONFIG {
	struct RTT_PASN_CONFIG rPasnCfg;
	uint8_t fgEnableSecureHeLtf;
	uint8_t fgEnableFtmProtection;
};

/* RTT state */
enum ENUM_RTT_STATE {
	RTT_STATE_IDLE,
	RTT_STATE_START,
#if CFG_SUPPORT_PASN
	RTT_STATE_PASN,
#endif
	RTT_STATE_NUM
};

enum ENUM_RTT_DONE_REASON {
	RTT_DONE_REASON_SUCCESS,
	RTT_DONE_REASON_REQUEST_FAILED,
	RTT_DONE_REASON_REQUEST_CANCEL,
	RTT_DONE_REASON_REQUEST_TIMEOUT,
#if CFG_SUPPORT_PASN
	RTT_DONE_REASON_PASN_FAILED,
#endif
	RTT_DONE_REASON_NUM
};

enum ENUM_RTT_BIAS_GROUP {
	RTT_BIAS_5G_GROUP1,
	RTT_BIAS_5G_GROUP2,
	RTT_BIAS_5G_GROUP3,
	RTT_BIAS_NUM
};

struct RTT_CAL_INFO {
	/* Config Setting, sync with Location IP */
	/*	Byte 0: Version (default: 1, 1: V1.0, 2: +bw320)
	 *	Byte 1: Scale (default : ps, 1: 1ps, 2:256ps)
	 *	Byte 2: WFx Enable (bit 0: wf0, b1:wf1…)
	 *	+ phy indicator(b4: phy0,b5:phy1) 多phy, in-order
	 *	Byte 3~7: Reserved byte
	 */
	uint8_t ucVersion;
	uint8_t ucScale;
	uint8_t ucWF0Enable: 1;
	uint8_t ucWF1Enable: 1;
	uint8_t ucWF2Enable: 1;
	uint8_t ucWF3Enable: 1;
	uint8_t ucWFxReserved: 4;
	uint8_t ucReserved[5];
};

struct RTT_BIAS_2G {
	uint32_t u4CBW20DBW20;
	uint32_t u4CBW40DBW20;
	uint32_t u4CBW40DBW40;
};

struct RTT_BIAS_56G {
	uint32_t u4CBW20DBW20;
	uint32_t u4CBW40DBW20;
	uint32_t u4CBW40DBW40;
	uint32_t u4CBW80DBW20;
	uint32_t u4CBW80DBW40;
	uint32_t u4CBW80DBW80;
	uint32_t u4CBW160DBW20;
	uint32_t u4CBW160DBW40;
	uint32_t u4CBW160DBW80;
	uint32_t u4CBW160DBW160;
};

struct RTT_BIAS_TABLE {
	struct RTT_CAL_INFO rttCalInfo;
	struct RTT_BIAS_2G  rttBias2G[2][14]; /* [WF][2G CH] */
	struct RTT_BIAS_56G rttBias5G[2][3];  /* [WF][5G Low/Medium/High]*/
	struct RTT_BIAS_56G rttBias6G[2][7];  /* [WF][6G BW160 CH] */
};

enum ENUM_RTT_RESPONDER_REQ_TYPE {
	RTT_RESPONDER_REQ_GET_INFO,
	RTT_RESPONDER_REQ_ENABLE_RESPONDER,
	RTT_RESPONDER_REQ_CANCEL_RESPONDER,
	RTT_RESPONDER_REQ_NUM
};

struct PARAM_RTT_REQUEST {
	uint8_t fgEnable;
	uint8_t ucConfigNum;
	struct RTT_CONFIG arRttConfigs[RTT_MAX_CANDIDATES];
};

struct PARAM_RTT_RESPONDER_REQ {
	enum ENUM_RTT_RESPONDER_REQ_TYPE eReqType;
	struct RTT_RESPONDER_INFO rResponderInfo;
};

struct RTT_RESULT_ENTRY {
	struct LINK_ENTRY rLinkEntry;
	struct RTT_RESULT rResult;
	uint16_t u2IELen;
	/* Keep it last */
	uint8_t aucIE[];
};

struct RTT_CLIENT_ENTRY {
	struct LINK_ENTRY rLinkEntry;
	enum ENUM_STA_TYPE eStaType;
	uint8_t aucMacAddr[MAC_ADDR_LEN];
	uint8_t ucSeqNum;
};

struct RTT_INFO {
	uint8_t ucBssIndex;
	uint8_t fgIsActive;
	uint8_t fgIsContRunning;
	uint8_t fgIsResponderEnabled;
	uint8_t ucSeqNum;
	uint8_t ucState; /* ENUM_RTT_STATE */
	enum ENUM_RTT_PEER_TYPE eRttPeerType;
	struct LINK rResultList;
	struct LINK rClientList;
	struct TIMER rRttDoneTimer;
	struct TIMER rRttContTimer; /* Continuous RTT requests */
	struct RTT_CAPABILITIES rRttCapabilities;
	struct RTT_CONFIG rRttConfig; /* Keep first config for terminate */

#if CFG_SUPPORT_PASN
	struct CMD_RTT_REQUEST *prRttReq;
	uint8_t ucNumPeers;
	struct PASN_PEER arPeer[PASN_MAX_PEERS];
	uint8_t ucOldBssColorInfo; /* Original bss color in BSSInfo */
	uint32_t u4OldPhyTypSet; /* Original PhyTypeSet in BSSInfo */
#endif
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

/*******************************************************************************
 *                  F U N C T I O N   D E C L A R A T I O N S
 *******************************************************************************
 */

/*******************************************************************************
 *                              F U N C T I O N S
 *******************************************************************************
 */

void rttInit(struct ADAPTER *prAdapter);

uint8_t rttBssBwToRttBw(uint8_t ucBssBw);

void rttUninit(struct ADAPTER *prAdapter);

uint8_t rttIsActive(struct ADAPTER *prAdapter);

uint8_t rttIsRunning(struct ADAPTER *prAdapter);

uint8_t rttIsSupport(struct ADAPTER *prAdapter);

uint8_t rttIsSupportResponder(struct ADAPTER *prAdapter);

uint8_t rttIsSupportAz(struct ADAPTER *prAdapter);

u_int8_t rttIsRSTAActive(struct ADAPTER *prAdapter);

uint32_t rttHandleRttRequest(struct ADAPTER *prAdapter,
	struct PARAM_RTT_REQUEST *prRequest,
	uint8_t ucBssIndex);

uint32_t rttHandleRttResponderReq(struct ADAPTER *prAdapter,
	struct PARAM_RTT_RESPONDER_REQ *prRequest,
	uint8_t ucBssIndex);

uint32_t rttHandleDeauth(struct ADAPTER *prAdapter,
	struct STA_RECORD *prStaRec);

void rttEventDone(struct ADAPTER *prAdapter,
	struct EVENT_RTT_DONE *prEvent,
	enum ENUM_RTT_DONE_REASON eDoneReason);

void rttEventResult(struct ADAPTER *prAdapter,
	struct EVENT_RTT_RESULT *prEvent);

uint8_t rttBssBwToRttBw(uint8_t ucBssBw);

uint8_t rttBwToBssBw(uint8_t eRttBw);

void rttProcessActionFrame(struct ADAPTER *prAdapter,
		struct SW_RFB *prSwRfb);

uint8_t rttBlockScan(struct ADAPTER *prAdapter);

uint32_t rttGetResponderInfo(struct ADAPTER *prAdapter,
	uint8_t *pucHwSupported, uint8_t *pucSwEnabled);

uint32_t rttEnableResponder(struct ADAPTER *prAdapter, uint8_t ucEnable);

struct RTT_BIAS_TABLE *rttGetBias(struct ADAPTER *prAdapter);

#if CFG_SUPPORT_PASN
uint32_t rttDoPasn(struct ADAPTER *prAdapter,
			struct PARAM_RTT_REQUEST *prRequest,
			uint8_t ucBssIndex);

uint32_t rttCancelPasn(struct ADAPTER *prAdapter,
			uint8_t ucBssIndex);

uint32_t rttDeleteSecureCtx(struct ADAPTER *prAdapter,
			struct STA_RECORD *prStaRec,
			uint8_t ucBssIndex);
#endif /* CFG_SUPPORT_PASN */
#endif /* CFG_SUPPORT_RTT */
#endif /* _RTT_H */
