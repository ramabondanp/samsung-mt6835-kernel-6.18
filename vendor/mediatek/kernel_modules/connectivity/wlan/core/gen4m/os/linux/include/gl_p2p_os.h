/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file   gl_p2p_os.h
 *    \brief  List the external reference to OS for p2p GLUE Layer.
 *
 *    In this file we define the data structure - GLUE_INFO_T to
 *    store those objects we acquired from OS -
 *    e.g. TIMER, SPINLOCK, NET DEVICE ... . And all the
 *    external reference (header file, extern func() ..) to OS
 *    for GLUE Layer should also list down here.
 */

#ifndef _GL_P2P_OS_H
#define _GL_P2P_OS_H

#define VENDOR_SPECIFIC_IE_LENGTH 400
/******************************************************************************
 *                         C O M P I L E R   F L A G S
 ******************************************************************************
 */

/******************************************************************************
 *                    E X T E R N A L   R E F E R E N C E S
 ******************************************************************************
 */

/******************************************************************************
 *                    E X T E R N A L   V A R I A B L E
 ******************************************************************************
 */
#if CFG_ENABLE_WIFI_DIRECT && CFG_ENABLE_WIFI_DIRECT_CFG_80211
extern const struct net_device_ops p2p_netdev_ops;
#endif

/******************************************************************************
 *                              C O N S T A N T S
 ******************************************************************************
 */

/******************************************************************************
 *                                 M A C R O S
 ******************************************************************************
 */
#define MAX_P2P_IE_SIZE	5

#ifdef CFG_P2P_MAXIMUM_CLIENT_COUNT
#define P2P_MAXIMUM_CLIENT_COUNT                    CFG_P2P_MAXIMUM_CLIENT_COUNT
#else
#define P2P_MAXIMUM_CLIENT_COUNT                    10
#endif

#define P2P_DEFAULT_CLIENT_COUNT 4

#if (CFG_SUPPORT_SUSPEND_NOTIFY_APGO_STOP == 1)
#define SUSPEND_STOP_APGO_WAITING_0 (0)
#endif

/******************************************************************************
 *                             D A T A   T Y P E S
 ******************************************************************************
 */

/******************************************************************************
 *                            P U B L I C   D A T A
 ******************************************************************************
 */

/******************************************************************************
 *                           P R I V A T E   D A T A
 ******************************************************************************
 */

/******************************************************************************
 *                  F U N C T I O N   D E C L A R A T I O N S
 ******************************************************************************
 */

/* For P2P Role */
struct GL_P2P_INFO {
	/* P2P Device interface handle */
	/*only first p2p have this devhandler*/
	struct net_device *prDevHandler;
	struct net_device *aprRoleHandler;

#if CFG_ENABLE_WIFI_DIRECT_CFG_80211
	/* cfg80211 */
	struct wireless_dev *prWdev;

	/* Generation for station list update. */
	int32_t i4Generation;

#endif
	/* 0: P2P Device, 1: Group Client, 2: Group Owner */
	uint8_t ucRole;

	uint32_t u4CipherPairwise;
	/*UINT_8 ucWSCRunning;*//* TH3 multiple P2P */

	/* 0: beacon, 1: probe req, 2:probe response, 3: assoc response */
	uint8_t aucWSCIE[4][VENDOR_SPECIFIC_IE_LENGTH];
	uint16_t u2WSCIELen[4];

	uint8_t aucP2PIE[MAX_P2P_IE_SIZE][VENDOR_SPECIFIC_IE_LENGTH];
	uint16_t u2P2PIELen[MAX_P2P_IE_SIZE];

#if (CFG_P2P2_SUPPORT == 1)
	uint16_t u2P2p2IeLen;
	uint8_t aucP2p2IeBuffer[ELEM_HDR_LEN + ELEM_MAX_LEN_P2P2];
#endif /* CFG_P2P2_SUPPORT */

#if CFG_SUPPORT_WFD
	/* 0 for beacon, 1 for probe req, 2 for probe response */
	uint8_t aucWFDIE[VENDOR_SPECIFIC_IE_LENGTH];
	uint16_t u2WFDIELen;
	/* Save the other IE for probe resp */
#endif
#if CFG_SUPPORT_CUSTOM_VENDOR_IE
	uint8_t aucVenderIE[1024];
	uint16_t u2VenderIELen;
#endif

#if (CFG_SUPPORT_802_11BE_MLO == 1)
	uint8_t aucMlIE[ELEM_HDR_LEN + MAX_LEN_OF_MLIE];
	uint16_t u2MlIELen;
#endif

	struct cfg80211_chan_def chandefCsa;
	struct ieee80211_channel chanCsa;
#if (CFG_SUPPORT_DFS_MASTER == 1)
	uint32_t cac_time_ms;
#endif

#if CFG_SUPPORT_HOTSPOT_WPS_MANAGER
	uint8_t aucBlockMACList[P2P_MAXIMUM_CLIENT_COUNT][PARAM_MAC_ADDR_LEN];
	uint8_t ucMaxClients;
#endif

#if CFG_SUPPORT_HOTSPOT_OPTIMIZATION
	/*BOOLEAN fgEnableHotspotOptimization;*//* TH3 multiple P2P */
	/*UINT_32 u4PsLevel;*//* TH3 multiple P2P */
#endif

	/* indicate caller thread for stop ap complete */
	struct completion rStopApComp;
	/* indicate caller thread for disconnection complete */
	struct completion rDisconnComp;
	/* indicate caller thread for delete sta complete */
	struct completion rDelStaComp;

#if (CFG_SUPPORT_SUSPEND_NOTIFY_APGO_STOP == 1)
	struct completion rSuspendStopApComp;
	unsigned long ulSuspendStopAp;
#endif

	struct LINK rMgmtTxList;

	enum ENUM_CHNL_SWITCH_POLICY eChnlSwitchPolicy;
	u_int8_t fgChannelSwitchReq;

	uint32_t u4LinkId;
};

#if CFG_ENABLE_WIFI_DIRECT_CFG_80211
struct cfg80211_p2p_roc_request {
	struct wireless_dev *wdev;
	uint64_t u8Cookie;
	uint8_t ucReqChnlNum;
	enum ENUM_BAND eBand;
	enum ENUM_CHNL_EXT eChnlSco;
	uint32_t u4MaxInterval;
};
#endif

/* For P2P Dev */
struct GL_P2P_DEV_INFO {
#if CFG_ENABLE_WIFI_DIRECT_CFG_80211
	struct cfg80211_scan_request *prScanRequest;
	uint8_t fgScanSpecificSSID;
	struct cfg80211_p2p_roc_request rP2pRocRequest;
	uint64_t u8Cookie;
	uint32_t u4OsMgmtFrameFilter;
#endif
	uint32_t u4PacketFilter;
	uint8_t ucWSCRunning;
};

#ifdef CONFIG_NL80211_TESTMODE
struct NL80211_DRIVER_TEST_PRE_PARAMS {
	uint16_t idx_mode;
	uint16_t idx;
	uint32_t value;
};

struct NL80211_DRIVER_TEST_PARAMS {
	uint32_t index;
	uint32_t buflen;
};

/* P2P Sigma*/
struct NL80211_DRIVER_P2P_SIGMA_PARAMS {
	struct NL80211_DRIVER_TEST_PARAMS hdr;
	uint32_t idx;
	uint32_t value;
};

/* Hotspot Client Management */
struct NL80211_DRIVER_hotspot_block_PARAMS {
	struct NL80211_DRIVER_TEST_PARAMS hdr;
	uint8_t ucblocked;
	uint8_t aucBssid[MAC_ADDR_LEN];
};

/* Hotspot Management set config */
struct NL80211_DRIVER_HOTSPOT_CONFIG_PARAMS {
	struct NL80211_DRIVER_TEST_PARAMS hdr;
	uint32_t idx;
	uint32_t value;
};

#if CFG_SUPPORT_WFD
struct NL80211_DRIVER_WFD_PARAMS {
	struct NL80211_DRIVER_TEST_PARAMS hdr;
	uint32_t WfdCmdType;
	uint8_t WfdEnable;
	uint8_t WfdCoupleSinkStatus;
	uint8_t WfdSessionAvailable;
	uint8_t WfdSigmaMode;
	uint16_t WfdDevInfo;
	uint16_t WfdControlPort;
	uint16_t WfdMaximumTp;
	uint16_t WfdExtendCap;
	uint8_t WfdCoupleSinkAddress[MAC_ADDR_LEN];
	uint8_t WfdAssociatedBssid[MAC_ADDR_LEN];
	uint8_t WfdVideoIp[4];
	uint8_t WfdAudioIp[4];
	uint16_t WfdVideoPort;
	uint16_t WfdAudioPort;
	uint32_t WfdFlag;
	uint32_t WfdPolicy;
	uint32_t WfdState;
	/* Include Subelement ID, length */
	uint8_t WfdSessionInformationIE[24 * 8];
	uint16_t WfdSessionInformationIELen;
	uint8_t aucReserved1[2];
	uint8_t aucWfdPrimarySinkMac[MAC_ADDR_LEN];
	uint8_t aucWfdSecondarySinkMac[MAC_ADDR_LEN];
	uint32_t WfdAdvanceFlag;
	/* Group 1 64 bytes */
	uint8_t aucWfdLocalIp[4];
	uint16_t WfdLifetimeAc2;	/* Unit is 2 TU */
	uint16_t WfdLifetimeAc3;	/* Unit is 2 TU */
	uint16_t WfdCounterThreshold;	/* Unit is ms */
	uint8_t aucReserved2[54];
	/* Group 3 64 bytes */
	uint8_t aucReserved3[64];
	/* Group 3 64 bytes */
	uint8_t aucReserved4[64];
};
#endif

struct NL80211_DRIVER_UPDATE_STA_PMKID_PARAMS {
	struct NL80211_DRIVER_TEST_PARAMS hdr;
	uint8_t aucBssid[MAC_ADDR_LEN];
	uint8_t aucSta[MAC_ADDR_LEN];
	uint8_t aucPmkid[IW_PMKID_LEN];
	uint8_t ucAddRemove;	/*1- ADD, 0- Remove*/
};
#endif

/******************************************************************************
 *                            P U B L I C   D A T A
 ******************************************************************************
 */

/******************************************************************************
 *                           P R I V A T E   D A T A
 ******************************************************************************
 */
u_int8_t p2pLaunch(struct GLUE_INFO *prGlueInfo);

u_int8_t p2pRemove(struct GLUE_INFO *prGlueInfo,
	uint8_t fgIsRtnlLockAcquired);

void p2pSetMode(uint8_t ucAPMode);

uint8_t p2pGetMode(void);

u_int8_t glRegisterP2P(struct GLUE_INFO *prGlueInfo,
		const char *prDevName,
		const char *prDevName2,
		uint8_t ucApMode);

int glSetupP2P(struct GLUE_INFO *prGlueInfo, struct wireless_dev *prP2pWdev,
	struct net_device *prP2pDev, uint8_t u4Idx, u_int8_t fgIsApMode,
	u_int8_t fgSkipRole, uint8_t aucIntfMac[]);

u_int8_t glUnregisterP2P(struct GLUE_INFO *prGlueInfo, uint8_t ucIdx,
	uint8_t fgIsRtnlLockAcquired);

u_int8_t p2pNetRegister(struct GLUE_INFO *prGlueInfo,
		uint8_t fgIsRtnlLockAcquired);

u_int8_t p2pNetUnregister(struct GLUE_INFO *prGlueInfo,
		uint8_t fgIsRtnlLockAcquired,
		u_int8_t fgIsWiphyLockHeld);


u_int8_t p2PAllocInfo(struct GLUE_INFO *prGlueInfo, uint8_t ucIdex);
u_int8_t p2PFreeInfo(struct GLUE_INFO *prGlueInfo, uint8_t ucIdx);
void p2pFreeMemSafe(struct GLUE_INFO *prGlueInfo,
		void **pprMemInfo, uint32_t size);

void p2pSetSuspendMode(struct GLUE_INFO *prGlueInfo, u_int8_t fgEnable);
#if CFG_ENABLE_PER_STA_STATISTICS_LOG
void p2pResumeStatisticsTimer(struct GLUE_INFO *prGlueInfo,
	struct net_device *prNetDev);
#endif
u_int8_t glP2pCreateWirelessDevice(struct GLUE_INFO *prGlueInfo);
void glP2pDestroyWirelessDevice(void);
#endif
