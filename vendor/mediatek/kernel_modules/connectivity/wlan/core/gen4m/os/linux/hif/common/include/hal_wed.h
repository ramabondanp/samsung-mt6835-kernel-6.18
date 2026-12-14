/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

/*! \file   "hal_wed.h"
 *  \brief
 *
 */

#ifndef _HAL_WED_H
#define _HAL_WED_H

#include "gen4m_warp_proxy.h"
/*******************************************************************************
 *                         C O M P I L E R   F L A G S
 *******************************************************************************
 */

/*******************************************************************************
 *                    E X T E R N A L   R E F E R E N C E S
 *******************************************************************************
 */

/*******************************************************************************
 *                              C O N S T A N T S
 *******************************************************************************
 */
#define WARP_PROXY_NAME_MAX 128
#define TX_RING_DATA_NUM	2
#define RX_RING_DATA_NUM	2
#define WARP_RXBM_CB_NUM 12288

#if (CFG_SUPPORT_BYPASS_KERNEL_NAT == 0)
#define FOE_INFO_LEN	12 /* hwnat dependency */
#endif
#define MAX_RXD_SIZE	0x60
#define WED_SET_PPE_TYPE(_p, _idx)   GLUE_RX_SET_PKT_PPE_TYPE(_p, _idx)
#define WED_GET_PPE_TYPE(_p)         GLUE_RX_GET_PKT_PPE_TYPE(_p)

	/* RxDmad DW1 */
#define RXDMAD_TO_HOST (1 << 8)
#define RXDMAD_RING_INFO (1 << 9)
#define RXDMAD_TO_HOST_A (1 << 12)
#define RXDMAD_RXD_ERR (1 << 13)
#define RXDMAD_RXD_DROP (1 << 14)
#define RXDMAD_M_DONE (1 << 15)

	/* RxDmad DW2 */
#define RXDMAD_CSRN_EXT_SHIFT 11
#define RXDMAD_CSRN_EXT_MASK (0x1 << 11)

	/* RxDmad DW3 */
#define RXDMAD_PPE_VLD 31
#define RXDMAD_CSRN_MASK (0x1f << 11)
#define RXDMAD_CSRN_SHIFT 11
#define RXDMAD_PPE_ENTRY_MASK (0x7fff << 16)
#define RXDMAD_PPE_ENTRY_SHIFT 16
#define RXDMAD_TOKEN_ID_MASK (0xffff << 16)
#define RXDMAD_TOKEN_ID_SHIFT 16
#define WPDMA_OFFSET	0xd4000

#define WIFI_RING_OFFSET    0x10

#define WF_WFDMA_HOST_DMA0_PCI_BASE(addr)  \
	(addr - WF_WFDMA_HOST_DMA0_BASE + WPDMA_OFFSET)
#define WF_WFDMA_HOST_DMA1_PCI_BASE(addr)  \
	(addr - WF_WFDMA_HOST_DMA1_BASE + 0xd5000)

/*WFDMA EXT_CR*/
#define WIFI_INT_STA  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(WF_WFDMA_HOST_DMA0_HOST_INT_STA_ADDR)
#define WIFI_INT_MSK  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(WF_WFDMA_HOST_DMA0_HOST_INT_ENA_ADDR)

#define WIFI_HOST_DMA0_WPDMA_GLO_CFG  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(WF_WFDMA_HOST_DMA0_WPDMA_GLO_CFG_ADDR)

#define WIFI_TX_RING0_BASE  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_TX_RING0_CTRL0_ADDR)
#define WIFI_TX_RING0_CNT   \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_TX_RING0_CTRL1_ADDR)
#define WIFI_TX_RING0_CIDX  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_TX_RING0_CTRL2_ADDR)
#define WIFI_TX_RING0_DIDX  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_TX_RING0_CTRL3_ADDR)

#define WIFI_TX_RING1_BASE  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_TX_RING1_CTRL0_ADDR)
#define WIFI_TX_RING1_CNT   \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_TX_RING1_CTRL1_ADDR)
#define WIFI_TX_RING1_CIDX  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_TX_RING1_CTRL2_ADDR)
#define WIFI_TX_RING1_DIDX  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_TX_RING1_CTRL3_ADDR)

#define WIFI_RX_RING2_BASE  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING2_CTRL0_ADDR)
#define WIFI_RX_RING2_CNT   \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING2_CTRL1_ADDR)
#define WIFI_RX_RING2_CIDX  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING2_CTRL2_ADDR)
#define WIFI_RX_RING2_DIDX  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING2_CTRL3_ADDR)

#define WIFI_RX_RING3_BASE  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING3_CTRL0_ADDR)
#define WIFI_RX_RING3_CNT   \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING3_CTRL1_ADDR)
#define WIFI_RX_RING3_CIDX  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING3_CTRL2_ADDR)
#define WIFI_RX_RING3_DIDX  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING3_CTRL3_ADDR)

#define WIFI_RX_RING4_BASE  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING4_CTRL0_ADDR)
#define WIFI_RX_RING4_CNT   \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING4_CTRL1_ADDR)
#define WIFI_RX_RING4_CIDX  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING4_CTRL2_ADDR)
#define WIFI_RX_RING4_DIDX  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING4_CTRL3_ADDR)

#define WIFI_RX_RING5_BASE  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING5_CTRL0_ADDR)
#define WIFI_RX_RING5_CNT   \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING5_CTRL1_ADDR)
#define WIFI_RX_RING5_CIDX  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING5_CTRL2_ADDR)
#define WIFI_RX_RING5_DIDX  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING5_CTRL3_ADDR)

#define WIFI_RX_RING6_BASE  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING6_CTRL0_ADDR)
#define WIFI_RX_RING6_CNT   \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING6_CTRL1_ADDR)
#define WIFI_RX_RING6_CIDX  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING6_CTRL2_ADDR)
#define WIFI_RX_RING6_DIDX  \
	WF_WFDMA_HOST_DMA0_PCI_BASE(\
	WF_WFDMA_HOST_DMA0_WPDMA_RX_RING6_CTRL3_ADDR)

/* WED SER status */
#define WIFI_ERR_RECOV_HIF_INIT			0x04
#define WIFI_ERR_RECOV_DETACH			0x10
#define WIFI_ERR_RECOV_ATTACH			0x11
/*******************************************************************************
 *                             D A T A   T Y P E S
 *******************************************************************************
 */
enum BA_SESSION_TYPE {
	BA_SESSION_INV = 0,
	BA_SESSION_ORI = 1,
	BA_SESSION_RECP = 2,
};

/* PPE Valid type */
enum PPE_VLD_TYPE {
	RX_PPE_UNVALID,
	RX_PPE_VALID,
	PACKET_TYPE_NUM,
};

struct WED_DMABUF {
	uint8_t fgIsSKB;
	unsigned long AllocSize;
	void *pkt;            /* RxBuf virtual address */
	void *AllocVa;        /* RxBuf virtual address + headroom offset */
	phys_addr_t AllocPa;  /* RxBuf physical address */
};

struct dma_token_que {
	uint32_t u4MaxSize;
	uint32_t u4FreeIdx;
	struct WED_DMABUF *pkt_token;
};

struct CMD_STAREC_UPDATE_WO {
	uint8_t	ucBssIndex;
	uint8_t	ucWlanIdx;
	uint16_t u2TotalElementNum;
	uint8_t	ucAppendCmdTLV;
	uint8_t ucMuarIdx;
	uint8_t ucWlanIdxHnVer;
	uint8_t	aucReserve;
	uint8_t	aucBuffer[];
} __KAL_ATTRIB_PACKED__;

struct STAREC_COMMON_WO {
	/* Basic STA record (Group0) */
	uint16_t u2Tag;		/* Tag = 0x00 */
	uint16_t u2Length;
	uint32_t u4ConnectionType;
	uint8_t	ucConnectionState;
	uint8_t	ucIsQBSS;
	uint16_t u2AID;
	uint8_t	aucPeerMacAddr[6];
	uint16_t u2ExtraInfo;
} __KAL_ATTRIB_PACKED__;

struct STAREC_BA_WO {
	uint16_t u2Tag;       /* Tag = 0x06 */
	uint16_t u2Length;
	uint8_t  ucTid;
	uint8_t  ucBaDirection;
	uint8_t  ucAmsduCap;
	uint8_t  ucBaEenable;
	uint16_t u2BaStartSeq;
	uint16_t u2BaWinSize;
} __KAL_ATTRIB_PACKED__;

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
#define WARP_PROXY_IO_WRITE32(_G, _R, _V)\
{\
	wedProxyIoWrite(_G, _R, _V);\
}
#define WARP_PROXY_IO_READ32(_G, _R, _V)\
{\
	wedProxyIoRead(_G, _R, _V);\
}

#define WARP_TOKEN_TO_OFFSET(_prToken, _offset)\
{\
	(_prToken)->u4Token += (_prToken)->u4Token < \
	(_offset) ? (_offset) : 0;\
}
#define WARP_OFFSET_TO_TOKEN(_u4Token, _offset)\
{\
	(_u4Token) -= (_offset);\
}

#define INC_CNT(_idx)\
{\
	(_idx) = (_idx+1);\
}

/*******************************************************************************
 *                  F U N C T I O N   D E C L A R A T I O N S
 *******************************************************************************
 */
int wedInitial(void);
int wedInitAdapterInfo(struct ADAPTER *prAdapter);
int wedProxyHookRegister(struct proxy_wlan_hook_ops *ops);
int wedProxyHookUnregister(struct proxy_wlan_hook_ops *ops);
void wedProxyIoRead(struct GLUE_INFO *prGlueInfo,
	uint32_t u4BusAddr, uint32_t *pu4Value);
void wedProxyIoWrite(struct GLUE_INFO *prGlueInfo,
	uint32_t u4BusAddr, uint32_t u4Value);
void wedAttachDetach(struct ADAPTER *prAdapter,
			struct net_device *prNetDev,
			u_int8_t fgIsAttach);
void wedSuspendResume(u_int8_t fgIsSuspend);
uint32_t wedMirrorRevert(void);
bool wedDevReadData(struct GLUE_INFO *prGlueInfo,
	uint16_t u2Port, struct SW_RFB *prSwRfb);
uint32_t wedHwTxRequest(struct ADAPTER *prAdapter,
	struct MSDU_INFO *prMsduInfo);
uint32_t wedStaRecUpdate(struct ADAPTER *prAdapter,
	struct STA_RECORD *pStaRecCfg);
uint32_t wedStaRecRxAddBaUpdate(struct ADAPTER *prAdapter, void *ba);
void wedHwRxInfoFree(struct SW_RFB *prSwRfb);
uint32_t wedHwRxInfoWrapper(struct SW_RFB *prSwRfb);
uint32_t wedHwRxRequest(void *prSkb);
void wedSuspendTrigger(void);
void wedResumeTrigger(void);
bool IsWedAttached(void);
void wedHwRecoveryFromError(struct ADAPTER *prAdapter, uint32_t status);
int wedProxyHookCall(uint16_t hook, void *priv);
int wedShowDebugInfo(void);
uint32_t wedMirrorAddrCheck(uint32_t u4BusAddr);
int wedInfoSetup(struct ADAPTER *prAdapter);
int wedRxTokenInfoSetup(struct ADAPTER *prAdapter);

uint32_t wedRxTokenInit(void *priv, uint8_t fgIsSKB, void *pkt,
		unsigned long alloc_size, void *alloc_va, phys_addr_t alloc_pa);
struct WED_DMABUF *wedRxtokenGet(void *priv, uint32_t u4token_id);
bool wedRxBufferSwap(struct GLUE_INFO *prGlueInfo, uint32_t u4tokeID,
	struct WED_DMABUF *prWedDmaBuf, uint16_t u2Port,
	struct RTMP_RX_RING *prRxRing, struct RXD_STRUCT *pRxD,
	struct RTMP_DMABUF *prDmaBuf, struct SW_RFB *prSwRfb);
bool wedRxSkbGen(struct GLUE_INFO *prGlueInfo,
	struct WED_DMABUF *prWedDmaBuf, void **prPacket);
void wedUpdateIntMask(uint32_t mask);
#if WARP_VERSION(3, 2) <= WARP_VERSION_CODE
void wedFeRegisterNetdevNotifier(void);
void wedFeUnregisterNetdevNotifier(void);
#endif

/*******************************************************************************
 *                              F U N C T I O N S
 *******************************************************************************
 */

#if (CFG_SUPPORT_BYPASS_KERNEL_NAT == 0)
extern void (*ppe_dev_register_hook)(void *dev);
extern void (*ppe_dev_unregister_hook)(void *dev);
#endif
extern int (*ra_sw_nat_hook_rx)(struct sk_buff *skb);

#endif /* _HAL_WED_H */
