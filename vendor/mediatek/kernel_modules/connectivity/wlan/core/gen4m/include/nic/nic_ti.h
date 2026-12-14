/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file   "mscs.h"
 *    \brief  The declaration of MSCS functions
 *
 *    Interfaces for MSCS related handling functions
 */


#ifndef _NIC_TI_H
#define _NIC_TI_H

#include "nic.h"

/*******************************************************************************
 *                         C O M P I L E R   F L A G S
 *******************************************************************************
 */

/*******************************************************************************
 *                              C O N S T A N T S
 *******************************************************************************
 */

/* traffic monitor feature */
#define TI_MON_INIT_BIT		(0)
#define TI_MON_DISABLE_BIT	(1)
#define TI_MON_STOP_BIT		(2)
#define TI_MON_RUNNING_BIT	(3)

#define TI_MON_UPDATE_INTERVAL  (1000)
#define TI_MON_DATA_FLUSH_INTERVAL  (30000)

#define TI_MAX_PKT_BUF_SIZE 200

#define TI_MAX_AGENT_NUM	1
#define TI_MAX_FLOW_NUM		1

#define TI_INVALID_FLOW_ID	0xff

/* must sync with WIFI_MISC_MEM_BLOCK_WF_TI */
#define TI_EMI_BLOCK_SIZE	256

/*******************************************************************************
 *                                 M A C R O S
 *******************************************************************************
 */

#define IS_TI_ENABLED(__ad) \
	((IS_FEATURE_ENABLED(__ad->rWifiVar.fgEnTiMonitor) && \
	 __ad->rWifiVar.ucTiMaxAgentNumCap > 0) || \
	 IS_FEATURE_FORCE_ENABLED(__ad->rWifiVar.fgEnTiMonitor))

/*******************************************************************************
 *                             D A T A   T Y P E S
 *******************************************************************************
 */

/*******************************************************************************
 *                    E X T E R N A L   R E F E R E N C E S
 *******************************************************************************
 */

/*******************************************************************************
 *                            P U B L I C   D A T A
 *******************************************************************************
 */

struct PKT_RECORD {
	uint32_t u4PktSize;
	uint64_t u8ArriveTime; /* us */
};

struct TRAFFIC_INFO {
	uint16_t u2CurPktIdx;
	struct PKT_RECORD arPktBuf[TI_MAX_PKT_BUF_SIZE];
};

/* Flow info to sync with FW by EMI, must 4bytes alignment */
struct TI_INFO {
	uint8_t ucIndex; /* Flow Id */
	uint8_t ucBssIndex;
	uint16_t u2Reserved;
	uint32_t u4Throughput; /* KBps */
	uint32_t u4TxPktByteRate; /* per sec */
	uint32_t u4TxPktCntRate; /* per sec */
	uint32_t u4TxPktSzMean;
	uint32_t u4TxPktSzVar;
	uint32_t u4TxPktSz25th;
	uint32_t u4TxPktSz50th;
	uint32_t u4TxPktSz75th;
	uint32_t u4TxPktSz100th;
	uint32_t u4TxPktIntMean;
	uint32_t u4TxPktInt25th;
	uint32_t u4TxPktInt50th;
	uint32_t u4TxPktInt75th;
	uint32_t u4TxPktInt95th;
	uint32_t u4RxPktByteRate; /* per sec */
	uint32_t u4RxPktCntRate; /* per sec */
	uint32_t u4RxPktSzMean;
	uint32_t u4RxPktSzVar;
	uint32_t u4RxPktSz25th;
	uint32_t u4RxPktSz50th;
	uint32_t u4RxPktSz75th;
	uint32_t u4RxPktSz100th;
	uint32_t u4RxPktIntMean;
	uint32_t u4RxPktInt25th;
	uint32_t u4RxPktInt50th;
	uint32_t u4RxPktInt75th;
	uint32_t u4RxPktInt95th;
	uint32_t u4Duration;
};

struct TI_FLOW {
	u_int8_t fgIsInUse;	/* Indicate if this entry is in use or not */
	enum ENUM_TRAFFIC_CATEGORY eTrafficCategory;

	struct TRAFFIC_INFO rTxTrafficInfo;
	struct TRAFFIC_INFO rRxTrafficInfo;

	struct TI_INFO rTiInfo;
};

struct TI_AGENT {
	uint8_t ucIndex;	/* Not modify it except initializing */
	u_int8_t fgIsInUse;	/* Indicate if this entry is in use or not */

	uint8_t ucBssIndex;

	struct TI_FLOW arFlow[TI_MAX_FLOW_NUM];
};

struct TI_MONITOR {
	struct TI_AGENT arAgent[TI_MAX_AGENT_NUM];

	struct TIMER rTiMonTimer;
	uint32_t u4UpdatePeriod; /* in ms */
	OS_SYSTIME rLastUpdateTime;
	unsigned long ulTiMonFlag;
	u_int8_t fgIsIdle;
};

struct TI_REQUEST {
	uint8_t ucBssIndex;
	uint8_t ucFlowId;
	uint8_t fgStartAgent;
	uint8_t fgAbortAgent;
	uint8_t fgAddFlow;
	uint8_t fgDeleteFlow;
};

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

int32_t nicTiMonInit(struct GLUE_INFO *prGlueInfo);
int32_t nicTiMonDisable(struct GLUE_INFO *prGlueInfo);
int32_t nicTiMonEnable(struct GLUE_INFO *prGlueInfo);
int32_t nicTiMonStart(struct GLUE_INFO *prGlueInfo);
int32_t nicTiMonStop(struct GLUE_INFO *prGlueInfo);
int32_t nicTiMonDestroy(struct GLUE_INFO *prGlueInfo);
void nicTiMonitor(struct ADAPTER *prAdapter);
struct TI_AGENT *nicTiMonGetAgent(struct ADAPTER *prAdapter,
	uint8_t ucBssIndex);
struct TI_FLOW *nicTiMonGetFlow(struct ADAPTER *prAdapter,
	uint8_t ucFlowId, uint8_t ucBssIndex);
void nicTiInsertPktRec(struct ADAPTER *prAdapter, uint8_t ucEventType,
	void *data);

struct TI_AGENT *nicTiAgentAlloc(struct ADAPTER *prAdapter, uint8_t ucBssIndex);
void nicTiAgentFree(struct ADAPTER *prAdapter, struct TI_AGENT *prTiAgent);
uint8_t nicTiAgentAddFlow(struct ADAPTER *prAdapter,
	struct TI_AGENT *prTiAgent);
void nicTiAgentDeleteFlow(struct ADAPTER *prAdapter,
	struct TI_AGENT *prTiAgent, uint8_t ucFlowId);
enum ENUM_TRAFFIC_CATEGORY nicTiGetTrafficCategory(
	struct ADAPTER *prAdapter, struct TI_AGENT *prTiAgent,
	uint8_t ucFlowId);
#endif /* _NIC_TI_H */
