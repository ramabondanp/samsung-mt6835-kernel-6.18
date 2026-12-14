/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file   "mddp.h"
 *    \brief  The declaration of nic functions
 *
 *    Detail description.
 */


#ifndef _MDDP_H
#define _MDDP_H

#if CFG_MTK_MDDP_SUPPORT

#if (CFG_MTK_SUPPORT_LIGHT_MDDP == 0)
#include "mddp_export.h"
#endif /* CFG_MTK_SUPPORT_LIGHT_MDDP == 0 */

#if CFG_MTK_CCCI_SUPPORT
#include "mtk_ccci_common.h"
#endif

/*******************************************************************************
 *                         C O M P I L E R   F L A G S
 *******************************************************************************
 */

/*******************************************************************************
 *                              C O N S T A N T S
 *******************************************************************************
 */
#define MD_ON_OFF_TIMEOUT			1000
#define MD_ON_OFF_TIMEOUT_CASAN		3000
#if (CFG_SUPPORT_CONNAC3X == 1)
#define MD_STATUS_SYNC_CR 0
#elif (CFG_SUPPORT_CONNAC2X == 1)
#define MD_STATUS_SYNC_CR 0x180600F4
#define MD_LPCTL_ADDR 0x7C060050
#else
#define MD_STATUS_SYNC_CR 0x1800701C
#define MD_LPCTL_ADDR 0x7030
#endif
#define MD_STATUS_INIT_SYNC_BIT BIT(0)
#define MD_STATUS_OFF_SYNC_BIT  BIT(1)
#define MD_STATUS_ON_SYNC_BIT   BIT(2)

#define MD_AOR_SET_CR_ADDR 0x10001BEC
#define MD_AOR_CLR_CR_ADDR 0x10001BF0
#define MD_AOR_RD_CR_ADDR  0x10001BF4
#define MD_AOR_MD_INIT_BIT BIT(8)
#define MD_AOR_MD_OFF_BIT  BIT(9)
#define MD_AOR_MD_ON_BIT   BIT(10)
#define MD_AOR_WIFI_ON_BIT BIT(11)

#define MD_SHM_AP_STAT_BIT BIT(4)
#define MD_SHM_MD_INIT_BIT BIT(8) /* md_stat */
#define MD_SHM_MD_OFF_BIT  BIT(9)
#define MD_SHM_MD_ON_BIT   BIT(10)
#define MD_SHM_WIFI_ON_BIT (BIT(11) | MD_SHM_AP_STAT_BIT) /* ap_stat */

#if (CFG_SUPPORT_CONNAC2X == 0 && CFG_SUPPORT_CONNAC3X == 0)
/* Use SER dummy register for mddp support flag */
#define MDDP_SUPPORT_CR 0x820600d0
#define MDDP_SUPPORT_CR_BIT BIT(23)
#endif

#define MDDP_LPCR_MD_SET_FW_OWN BIT(0)

#if (CFG_PCIE_GEN_SWITCH == 1)
#define MDDP_GEN_SWITCH_MSG_TIMEOUT	100 /* msec */
#endif /* CFG_PCIE_GET_SWITCH */

#define MDDP_EXP_RST_STR	"RST_MDDP_EXCEPTION:%u"
#define MDDP_EXP_RSN_SIZE	50

#define MDDP_HIF_MD_SER			5
#define MDDP_HIF_MD_SYNC_WRAP_NOTIFY	6
/* Bit 8/9 for BA notifications */
#define MDDP_HIF_MD_ADDBA_NOTIFY	8
#define MDDP_HIF_MD_DELBA_NOTIFY	9

/* Bits for MHRO action flags (g_ulMhroActionFlag) */
#define MHRO_HIF_RE_SEND_BA_STA_BIT    0
#define MHRO_HIF_BA_DONE_BIT           1
#define MHRO_HIF_SYNC_WRAP_BIT         2

/*******************************************************************************
 *                             D A T A   T Y P E S
 *******************************************************************************
 */
struct MDDP_SETTINGS;

enum ENUM_MDDP_SUPPORT_MODE {
	MDDP_SUPPORT_SHM = 0,
	MDDP_SUPPORT_AOP,
	MDDP_SUPPORT_NUM
};

enum ENUM_MDDP_EXCEPTION {
	MDDP_EXP_RX_STALL = 10,
	MDDP_EXP_NUM
};

struct MDDP_STATUS_SYNC_OPS {
	void (*rd)(struct MDDP_SETTINGS *prSettings, uint32_t *pu4Val);
	void (*set)(struct MDDP_SETTINGS *prSettings, uint32_t u4Bit);
	void (*clr)(struct MDDP_SETTINGS *prSettings, uint32_t u4Bit);
};

#if (CFG_MTK_SUPPORT_LIGHT_MDDP == 1)
#define SEND_SIG_SRC_KERNEL 1
#define MDFPM_TTY_BUF_SZ            256

struct mdfpm_ctrl_msg_t {
	uint32_t                        dest_user_id;
	uint32_t                        msg_id;
	uint32_t                        buf_len;
	uint8_t	                        buf[MDFPM_TTY_BUF_SZ];
} __packed;
#endif /* CFG_MTK_SUPPORT_LIGHT_MDDP */

struct MDDP_SETTINGS {
	struct MDDP_STATUS_SYNC_OPS rOps;
	uint32_t u4SyncAddr;
	uint32_t u4SyncSetAddr;
	uint32_t u4SyncClrAddr;
	uint32_t u4MdInitBit;
	uint32_t u4MdOnBit;
	uint32_t u4MdOffBit;
	uint32_t u4WifiOnBit;
	enum ENUM_MDDP_SUPPORT_MODE u4MDDPSupportMode;
	uint32_t u4MdDrvOwnTimeoutTime;
#if (CFG_MTK_SUPPORT_LIGHT_MDDP == 1)
	atomic_t seq;
	int i4PortIdx;
	struct task_struct *notify_md_thread;
	struct mdfpm_ctrl_msg_t ctrl_msg;
	atomic_t md_status;
	uint32_t recv_seq;
	uint8_t drv_own_seq;
	uint8_t is_resp_drv_own;
	uint8_t is_port_open;
	uint8_t is_drv_own_acquired;
	uint8_t is_connsys_write_emi;
#endif /* CFG_MTK_SUPPORT_LIGHT_MDDP */
};

#if (CFG_PCIE_GEN_SWITCH == 1)
struct mddpw_drv_info_genswitch {
	uint16_t u2Seq;
	uint16_t u2Result;
};


enum ENUM_MDDP_GEN_SWITCH_STATE {
	MDDP_GEN_SWITCH_NORMAL_STATE = 0,
	MDDP_GEN_SWITCH_START_BEGIN_STATE,
	MDDP_GEN_SWITCH_START_END_STATE,
	MDDP_GEN_SWITCH_START_END_SKIP_MD_STATE,
	MDDP_GEN_SWITCH_END_STATE,
	MDDP_GEN_SWITCH_BYPASS_STATE,
	MDDP_GEN_SWITCH_START_ACK_TIMEOUT_STATE
};
#endif /* CFG_PCIE_GET_SWITCH */

#if CFG_SUPPORT_LLS
#define MDDP_LLS_BSS_NUM_V1		4
#define MDDP_LLS_BSS_NUM_V2		6
#endif /* CFG_SUPPORT_LLS */

#define MDDP_AP_LAYOUT_VER_V2		2

#if (CFG_MTK_SUPPORT_LIGHT_MDDP == 1)
/* copy from mddp */
enum mddpw_drv_info_id {
	MDDPW_DRV_INFO_NONE       = 0,
	MDDPW_DRV_INFO_DEVICE_MAC = 1,
	MDDPW_DRV_INFO_NOTIFY_WIFI_ONOFF = 2,
};

struct mddpw_drv_own_t {
	uint8_t         version;
	uint8_t         resource;
	uint8_t         buf_len;
	uint8_t         buf[];
};

struct mddpw_drv_own_info_t {
	uint8_t         device_id;
	uint8_t         seq_num;
	uint8_t         status;
};

struct mddpw_coex_intf_info_t {
	uint8_t status; //intf status
	uint8_t ringNum; //useless, follow gen4m
	uint32_t seq; //packet sequence number
	uint8_t id; // pcie port
} __packed __aligned(1);

#define WIFI_ONOFF_NOTIFICATION_LEN 1

#define MAX_STAREC_NUM          32 // Max driver support station records
#define MAX_CLIENT_NUM          16 // AP client only support 16 station records
#define VIRTUAL_BUF_SIZE        512 // 4096 bits
#define TID_SIZE                8

typedef int32_t (*drv_cbf_notify_md_info_t) (
		struct mddpw_md_notify_info_t *);

typedef int32_t (*mddpw_cbf_add_txd_t)(struct mddpw_txd_t *);
typedef int32_t (*mddpw_cbf_get_net_stat_t)(struct mddpw_net_stat_t *);
typedef int32_t (*mddpw_cbf_get_ap_rx_reorder_buf_t)(
		struct mddpw_ap_reorder_sync_table_t **);
typedef int32_t (*mddpw_cbf_get_md_rx_reorder_buf_t)(
		struct mddpw_md_reorder_sync_table_t **);
typedef int32_t (*mddpw_cbf_notify_drv_info_t)(
		struct mddpw_drv_notify_info_t *);
typedef int32_t (*mddpw_cbf_get_net_stat_ext_t)(struct mddpw_net_stat_ext_t *);
typedef int32_t (*mddpw_cbf_get_sys_stat_t)(struct mddpw_sys_stat_t **);
typedef int32_t (*mddpw_cbf_get_mddp_feature_t)(void);
typedef int32_t (*mddpw_cbf_get_multi_host_rx_reorder_t)(
		struct ap_md_shm_reorder_tbl *);

enum mddp_app_type_e {
	MDDP_APP_TYPE_RESERVED_1 = 0,
	MDDP_APP_TYPE_WH,

	MDDP_APP_TYPE_CNT,

	MDDP_APP_TYPE_ALL = 0xff,
	MDDP_APP_TYPE_DUMMY = 0x7fff /* Mark it a 2-byte enum. */
};
struct mddp_drv_conf_t {
	enum mddp_app_type_e app_type;
};

enum mddp_state_e {
	MDDP_STATE_UNINIT = 0,
	MDDP_STATE_ENABLING,
	MDDP_STATE_DEACTIVATED,
	MDDP_STATE_ACTIVATING,
	MDDP_STATE_ACTIVATED,
	MDDP_STATE_DEACTIVATING,
	MDDP_STATE_DISABLING,
	MDDP_STATE_DISABLED,

	MDDP_STATE_CNT,
	MDDP_STATE_DUMMY = 0x7fff /* Make it a 2-byte enum. */
};

enum md_notify_info_type {
	MD_NOTIFY_INFO_ONOFF = 5, //recv seq from MD
	MD_NOTIFY_INFO_DRV_OWN_RELEASE = 6,
	MD_NOTIFY_INFO_INVAILD
};

typedef int32_t (*drv_cbf_change_state_t)(
	enum mddp_state_e state, void *buf, uint32_t *buf_len);

struct mddp_drv_handle_t {
	/* MDDP invokes these APIs provided by driver. */
	drv_cbf_change_state_t          change_state;

	/* Application layer handler. */
	union {
		struct mddpw_drv_handle_t     *wifi_handle;
	};
};

#define MDDP_FEATURE_MCIF_WIFI (1<<1)
#define MDDP_FEATURE_MDDP_WH   (1<<2)

#define COEX_NOTIFY_MAX_SEQ 0x1FF
#define CHECK_MD_STATUS_TIME 50 //unit:ms
#define CHECK_MD_STATUS_MAX_COUNT 5 //unit:ms

#define STATUS_SUCCESS 0x00
#define STATUS_FAILURE 0x01
#define STATUS_TIMEOUT 0x02

enum ccci_user_id {
	CCCI_USER_ID_RESERVED,
	CCCI_USER_ID_COEX,
	CCCI_USER_ID_MDFPM = 3,
	CCCI_USER_ID_MAX
};

enum ccci_msg_id {
	CCCI_MSG_ID_COEX_NOTIFY = 15,
	CCCI_MSG_ID_MD_NOTIFY = 16,
	CCCI_MSG_ID_RESET_IND = 17,
	CCCI_MSG_FEATURE_REQ = 41,
	CCCI_MSG_FEATURE_RSP = 42,
	CCCI_MSG_ID_MD_REQ = 48,
	CCCI_MSG_ID_DRV_RSP = 49,
};

struct wfpm_drv_info_pcie_mmio_t {
	uint8_t version;
	uint8_t reserved[7];
	uint64_t base;
};

struct mddpw_drv_info_connsys_t {
	uint8_t version : 4;
	uint8_t sys_type : 4;
	uint8_t id;
	uint8_t interface;
	uint8_t chip_type;
	uint32_t reserved;
	uint8_t if_info[];
};

struct mddpw_connsys_pcie_info_t {
	uint64_t rb_addr;
	uint64_t tx_irq_reg;
	uint64_t ack_reg;
	uint32_t tx_irq_val;
	uint32_t ack_val;
	uint32_t rb_size;
	uint32_t flags;
};

struct check_feature_req_k66 {
	uint16_t android_version;
	uint16_t minor_version;
	uint32_t wifi_feature;
	uint32_t kernel_version;
};

enum mddp_vc_mf_id_e {
	MF_ID_COMMON,
	MF_ID_WFC,
	MF_ID_MDDP_WH,
	MF_ID_NUM,
}; // mddp version control main feature enum.

struct feature_set {
	enum mddp_vc_mf_id_e type;
	uint32_t bm;
};

struct check_feature_rsp {
	uint16_t major_version;
	uint16_t minor_version;
	uint32_t num;
	struct feature_set fs[];
};
#endif /* CFG_MTK_SUPPORT_LIGHT_MDDP */

/*******************************************************************************
 *                    E X T E R N A L   R E F E R E N C E S
 *******************************************************************************
 */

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
 *                   F U N C T I O N   D E C L A R A T I O N S
 *******************************************************************************
 */
void mddpInit(int bootmode);
void mddpUninit(void);
void mddpNotifyMdCrash(struct ADAPTER *prAdapter);
void mddpInHifThread(struct ADAPTER *prAdapter);
void mddpTriggerMdFwOwnByFw(struct ADAPTER *prAdapter);
void mddpTriggerMdSerRecovery(struct ADAPTER *prAdapter);
void mddpTriggerReset(struct ADAPTER *prAdapter,
	uint32_t u4RstFlag, uint32_t u4Reason);
void mddpTriggerMdSer(struct ADAPTER *prAdapter);
int32_t mddpMdNotifyInfo(struct mddpw_md_notify_info_t *prMdInfo);
int32_t mddpChangeState(enum mddp_state_e event, void *buf, uint32_t *buf_len);
int32_t mddpGetMdStats(struct net_device *prDev);
#if CFG_SUPPORT_LLS && CFG_SUPPORT_LLS_MDDP
int32_t mddpGetMdLlsStats(struct ADAPTER *prAdapter);
#endif
void mddpUpdateReorderQueParm(struct ADAPTER *prAdapter,
			      struct RX_BA_ENTRY *prReorderQueParm,
			      struct SW_RFB *prSwRfb);
int32_t mddpNotifyDrvTxd(struct ADAPTER *prAdapter,
	struct STA_RECORD *prStaRec,
	uint8_t fgActivate);
int32_t mddpNotifyDrvQoSMap(struct STA_RECORD *prStaRec);
int32_t mddpNotifyCheckSer(uint32_t u4Status);
int32_t mddpNotifyAPLayoutVer(struct QUE *prQue);
int32_t mddpNotifyStaTxd(struct ADAPTER *prAdapter);

#if CFG_MDDP_SUPPORT_MHRO == 1
/* BA session status */
enum ENUM_MDDP_BA_STATE {
	BA_TRACK_DISABLED = 0,	/* BA is disabled / not existing   */
	BA_TRACK_CREATING,	/* ADDBA sent, waiting for completion */
	BA_TRACK_CREATED,	/* BA session established          */
	BA_TRACK_DELETING	/* DELBA sent, waiting for flush   */
};

struct MDDP_BA_TRACK {
	uint16_t u2WinStart;        /* Current reorder window start SN  */
	uint16_t u2WinSize;         /* Current reorder window size      */
	enum ENUM_MDDP_BA_STATE eState; /* BA session state     */
	u_int8_t fgFlushToHost;     /* DELBA-flush flag for this BA      */
};

struct MDDP_BA_NOTIFY_INFO {
	struct QUE_ENTRY rQueEntry;
	uint8_t ucStaIdx;
	uint8_t ucTid;
	enum ENUM_MDDP_BA_STATE eState;
	uint16_t u2WinStart;
	uint16_t u2WinSize;
	u_int8_t fgFlushToHost;
};

/* -------------------------------------------- */
/*  Multi-host RX reorder helper APIs                     */
/* ------------------------------------------- */
#define MDDP_SN_LEN							12
#define MDDP_SN_MASK						0x0FFF
#define MAX_WRAP_CNT						((1 << 20) - 1)
#define HALF_WRAP_CNT						(1 << 19)
#define QUARTER_WRAP_CNT					(1 << 18)

#define MDDP_GET_WRAP(_pair)				((_pair) >> MDDP_SN_LEN)
#define MDDP_GET_SN(_pair) \
	((uint16_t)((_pair) & MDDP_SN_MASK))
#define MDDP_MAKE_PAIR(_w, _s) \
	((((uint32_t)(_w) & MAX_WRAP_CNT) << MDDP_SN_LEN) | \
	 ((uint32_t)(_s) & MDDP_SN_MASK))

#define WRAP_CNT_ADD(SEQ, INC) \
	(((SEQ) + (INC)) & MAX_WRAP_CNT)
#define WRAP_CNT_INC(SEQ) \
	((SEQ) = WRAP_CNT_ADD(SEQ, 1))
#define WRAP_CNT_DIFF(SEQ1, SEQ2) \
	(((SEQ2) - (SEQ1)) & MAX_WRAP_CNT)
#define WRAP_CNT_LESSTHAN(SEQ1, SEQ2) \
	((((SEQ1) - (SEQ2)) & (MAX_WRAP_CNT)) > HALF_WRAP_CNT)

#define MDDP_INVALID_WRAP 0xFFFFFFFF
#define MDDP_INVALID_SN   0xFFFF

#define MDDP_IS_SN_VALID(_rSn) \
	((_rSn).u4Wrap != MDDP_INVALID_WRAP && \
	 (_rSn).u2Sn   != MDDP_INVALID_SN)

#define MDDP_IS_PROGRESS_AHEAD(_rCurr, _rNew) \
	(WRAP_CNT_LESSTHAN((_rCurr).u4Wrap, (_rNew).u4Wrap) || \
	(((_rCurr).u4Wrap == (_rNew).u4Wrap) && ((_rCurr).u2Sn < (_rNew).u2Sn)))

#define MDDP_IS_SN_WRAPPED(_sOld, _sNew) \
	((uint16_t)(_sNew) < (uint16_t)(_sOld))

#define MDDP_WRAP_INC(_w, _sOld, _sNew) \
	do { if (MDDP_IS_SN_WRAPPED(_sOld, _sNew)) WRAP_CNT_INC(_w); } while (0)

struct MDDP_LAST_POP_SN {
	uint32_t u4Wrap; /* Upper 20-bit wrap counter; */
	uint16_t u2Sn;   /* Lower 12-bit sequence number;*/
};

/* Read last-pop SN (wrap + SN) recorded by MD */
struct MDDP_LAST_POP_SN mddpGetMDLastPopSn(
	struct ADAPTER *prAdapter,
	uint8_t ucStaRecIdx,
	uint8_t ucTid);

/* Update last-pop SN (wrap + SN) to shared memory */
int32_t mddpSetAPLastPopSn(
	struct ADAPTER *prAdapter,
	uint8_t ucStaRecIdx, uint8_t ucTid,
	uint32_t u4Wrap, uint16_t u2Sn);

void mddpMarkResendBA(struct ADAPTER *prAdapter, uint8_t ucStaIdx);

void mddpTriggerResendBA(struct ADAPTER *prAdapter);

/* Reset modem SHM = 0 to prevent old modem can't update SHM*/
/* Notify AddBa information to MD (info_id = 11) */
int32_t mddpNotifyAddBa(struct ADAPTER *prAdapter,
			uint8_t ucStaRecIdx, uint8_t ucTid,
			uint16_t u2WinStart, uint16_t u2WinSize);

/* Notify DelBa information to MD (info_id = 12) */
int32_t mddpNotifyDelBa(struct ADAPTER *prAdapter,
			uint8_t ucStaRecIdx, uint8_t ucTid,
			u_int8_t fgFlushToHost);

/* Notify MD to synchronize wrap counter (info_id = 13) */
int32_t mddpNotifySyncWrapCnt(struct ADAPTER *prAdapter);

/* Trigger MD-side notification for BA add/delete asynchronously.            */
/* These APIs only set flags & wake up MDDP handler thread. Actual           */
/* WSVC_DRVINFO_ADDBA / DELBA TLVs will be sent in mddpInHifThread().        */
void mddpAsyncNotifyAddBa(struct ADAPTER *prAdapter, uint8_t ucStaRecIdx,
			  uint8_t ucTid, uint16_t u2WinStart,
			  uint16_t u2WinSize);

void mddpAsyncNotifyDelBa(struct ADAPTER *prAdapter, uint8_t ucStaRecIdx,
			  uint8_t ucTid, u_int8_t fgFlushToHost);

void mddpAsyncNotifySyncWrapCnt(struct ADAPTER *prAdapter);

void mddpHandleBaDoneQueue(struct ADAPTER *prAdapter);

void mddpHandleReSendBaStaQueue(struct ADAPTER *prAdapter);

void mddpHandleMhroTasks(struct ADAPTER *prAdapter);
#endif /* CFG_MDDP_SUPPORT_MHRO == 1 */
void mddpNotifyWifiOnStart(u_int8_t fgIsForce);
int32_t mddpNotifyWifiOnEnd(u_int8_t fgIsForce);
void mddpNotifyWifiOffStart(void);
void mddpNotifyWifiOffEnd(void);
void mddpUnregisterMdStateCB(void);
void mddpNotifyWifiReset(void);
void setMddpSupportRegister(struct ADAPTER *prAdapter);
#if CFG_MTK_CCCI_SUPPORT
void mddpMdStateChangedCb(enum MD_STATE old_state,
		enum MD_STATE new_state);
#endif
void mddpSetMDFwOwn(void);
void mddpEnableMddpSupport(void);
void mddpDisableMddpSupport(void);
bool mddpIsSupportMcifWifi(void);
bool mddpIsSupportMddpWh(void);
void mddpSetPFUsing(u_int8_t fgIsUsing);
u_int8_t mddpGetPFUsing(void);

#if (CFG_PCIE_GEN_SWITCH == 1)
#if KERNEL_VERSION(4, 15, 0) <= LINUX_VERSION_CODE
void mddpGenSwitchMsgTimeout(struct timer_list *timer);
#else
void mddpGenSwitchMsgTimeout(unsigned long arg);
#endif
int32_t mddpNotifyMDGenSwitchStart(struct ADAPTER *prAdapter);
int32_t mddpNotifyMDGenSwitchEnd(struct ADAPTER *prAdapter);
int32_t mddpMdNotifyInfoHandleGenSwitchByPassStart(
	struct ADAPTER *prAdapter,
	struct mddpw_md_notify_info_t *prMdInfo);
int32_t mddpMdNotifyInfoHandleGenSwitchByPassEnd(
	struct ADAPTER *prAdapter,
	struct mddpw_md_notify_info_t *prMdInfo);
uint32_t mddpGetGenSwitchState(struct ADAPTER *prAdapter);
#endif /* CFG_PCIE_GEN_SWITCH */

#if defined(_HIF_PCIE)
#if CFG_SUPPORT_PCIE_ASPM
int32_t mddpNotifyMDPCIeL12Status(uint8_t fgEnable, uint32_t u4Status);
#endif
#endif

#if (CFG_MTK_SUPPORT_LIGHT_MDDP == 1)
/* add for mddp light */
void mddpStartMdRxThread(void);
void mddpStopMdRxThread(void);
int32_t mddpDrvNotifyInfo(struct mddpw_drv_notify_info_t *prDrvInfo);
bool mddpIsSupportCcci(void);
extern int mtk_ccci_open_port(char *port_name); /* return fd/index */
extern int mtk_ccci_read_data(int index, char *buf, size_t count);
extern int mtk_ccci_write_data(int index, char *buf, int size);
extern int mtk_ccci_close_port(int index);
extern enum MD_STATE ccci_fsm_get_md_state(int md_id);
int md_rx_handler(void *data);
void mddpNotifyDrvOwn(uint32_t u4Status);
bool mddpIsMdDrvOwnAcquired(void);
void mddpCheckFeatureReq(void);
bool mddpIsConnsysWriteEmi(void);
#endif /* CFG_MTK_SUPPORT_LIGHT_MDDP */
#endif /* CFG_MTK_MDDP_SUPPORT */

#endif /* _MDDP_H */
