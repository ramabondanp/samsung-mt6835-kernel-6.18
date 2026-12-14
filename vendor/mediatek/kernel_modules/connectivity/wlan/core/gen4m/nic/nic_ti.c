// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file   nic_ti.c
 *    \brief  Functions for processing traffic identifier.
 *
 *    Functions for processing traffic identifier.
 */

/*******************************************************************************
 *                        C O M P I L E R   F L A G S
 *******************************************************************************
 */

/*******************************************************************************
 *                   E X T E R N A L   R E F E R E N C E S
 *******************************************************************************
 */

#include "precomp.h"

#if (CFG_SUPPORT_TRAFFIC_IDENTIFIER == 1)

/*******************************************************************************
 *                              C O N S T A N T S
 *******************************************************************************
 */

/*******************************************************************************
 *                  F U N C T I O N   D E C L A R A T I O N S
 *******************************************************************************
 */

static void nicTiUpdateStatistic(struct ADAPTER *prAdapter,
	struct TI_FLOW *prTiFlow);

/*******************************************************************************
 *                           P U B L I C   D A T A
 *******************************************************************************
 */

/*******************************************************************************
 *                           P R I V A T E   D A T A
 *******************************************************************************
 */

/*******************************************************************************
 *                              F U N C T I O N S
 *******************************************************************************
 */

int32_t nicTiMonInit(struct GLUE_INFO *prGlueInfo)
{
	struct ADAPTER *prAdapter = prGlueInfo->prAdapter;
	struct TI_MONITOR *prTiMonitor;
	struct TI_AGENT *prTiAgent;
	uint8_t i;

	if (!prAdapter)
		return 0;

	prTiMonitor = &prAdapter->rTiMonitor;
	TRACE_FUNC(NIC, TRACE, "enter %s\n");

	if (KAL_TEST_BIT(TI_MON_RUNNING_BIT, prTiMonitor->ulTiMonFlag))
		DBGLOG(NIC, WARN,
		       "abnormal, Traffic monitor already running\n");
	KAL_CLR_BIT(TI_MON_RUNNING_BIT, prTiMonitor->ulTiMonFlag);
	KAL_CLR_BIT(TI_MON_DISABLE_BIT, prTiMonitor->ulTiMonFlag);
	KAL_SET_BIT(TI_MON_STOP_BIT, prTiMonitor->ulTiMonFlag);

	prTiMonitor->u4UpdatePeriod = prAdapter->rWifiVar.u4TiMonPeriod;
	prTiMonitor->fgIsIdle = TRUE;

	for (i = 0; i < TI_MAX_AGENT_NUM; i++) {
		prTiAgent = &prTiMonitor->arAgent[i];

		prTiAgent->ucIndex = i;
		prTiAgent->fgIsInUse = FALSE;
	}

	KAL_SET_BIT(TI_MON_INIT_BIT, prTiMonitor->ulTiMonFlag);
	TRACE_FUNC(NIC, TRACE, "exit %s\n");
	return 0;
}

int32_t nicTiMonEnable(struct GLUE_INFO *prGlueInfo)
{
	struct ADAPTER *prAdapter = prGlueInfo->prAdapter;
	struct TI_MONITOR *prTiMonitor;

	if (!prAdapter)
		return 0;

	prTiMonitor = &prAdapter->rTiMonitor;

	TRACE_FUNC(NIC, TRACE, "enter %s\n");
	KAL_CLR_BIT(TI_MON_DISABLE_BIT, prTiMonitor->ulTiMonFlag);
	TRACE_FUNC(NIC, TRACE, "exit %s\n");
	return 0;
}

int32_t nicTiMonDisable(struct GLUE_INFO *prGlueInfo)
{
	struct ADAPTER *prAdapter = prGlueInfo->prAdapter;
	struct TI_MONITOR *prTiMonitor;

	if (!prAdapter)
		return 0;

	prTiMonitor = &prAdapter->rTiMonitor;

	TRACE_FUNC(NIC, TRACE, "enter %s\n");
	if (KAL_TEST_BIT(TI_MON_RUNNING_BIT,
			 prTiMonitor->ulTiMonFlag)) {
		DBGLOG(NIC, TRACE, "need to stop before disable\n");
		nicTiMonStop(prGlueInfo);
	}
	KAL_SET_BIT(TI_MON_DISABLE_BIT, prTiMonitor->ulTiMonFlag);
	TRACE_FUNC(NIC, TRACE, "exit %s\n");
	return 0;
}

int32_t nicTiMonDestroy(struct GLUE_INFO *prGlueInfo)
{
	struct ADAPTER *prAdapter = prGlueInfo->prAdapter;
	struct TI_MONITOR *prTiMonitor;

	if (!prAdapter)
		goto end;

	prTiMonitor = &prAdapter->rTiMonitor;
	nicTiMonDisable(prGlueInfo);
	KAL_CLR_BIT(TI_MON_INIT_BIT, prTiMonitor->ulTiMonFlag);
	TRACE_FUNC(NIC, TRACE, "exit %s\n");

end:
	return 0;
}

int32_t nicTiMonStart(struct GLUE_INFO *prGlueInfo)
{
	struct ADAPTER *prAdapter = prGlueInfo->prAdapter;
	struct TI_MONITOR *prTiMonitor;

	prTiMonitor = &prAdapter->rTiMonitor;
	TRACE_FUNC(NIC, TEMP, "enter %s\n");

	if (prGlueInfo->wlan_fb_power_down || prGlueInfo->fgIsInSuspendMode)
		return 0;

	if (KAL_TEST_BIT(TI_MON_DISABLE_BIT, prTiMonitor->ulTiMonFlag) ||
	    KAL_TEST_BIT(TI_MON_RUNNING_BIT, prTiMonitor->ulTiMonFlag))
		return 0;

	prTiMonitor->u4UpdatePeriod = prAdapter->rWifiVar.u4TiMonPeriod;

	KAL_SET_BIT(TI_MON_RUNNING_BIT, prTiMonitor->ulTiMonFlag);
	KAL_CLR_BIT(TI_MON_STOP_BIT, prTiMonitor->ulTiMonFlag);
	DBGLOG(NIC, TRACE, "Traffic monitor started\n");
	return 0;
}

int32_t nicTiMonStop(struct GLUE_INFO *prGlueInfo)
{
	struct ADAPTER *prAdapter = prGlueInfo->prAdapter;
	struct TI_MONITOR *prTiMonitor;

	if (!prAdapter)
		return 0;

	prTiMonitor = &prAdapter->rTiMonitor;
	TRACE_FUNC(NIC, TRACE, "enter %s\n");

	if (KAL_TEST_BIT(TI_MON_DISABLE_BIT, prTiMonitor->ulTiMonFlag)) {
		DBGLOG(NIC, TRACE, "Traffic monitor disabled\n");
		return 0;
	}

	if (KAL_TEST_BIT(TI_MON_STOP_BIT, prTiMonitor->ulTiMonFlag)) {
		DBGLOG(NIC, TRACE, "Traffic monitor already stopped\n");
		return 0;
	}

	KAL_SET_BIT(TI_MON_STOP_BIT, prTiMonitor->ulTiMonFlag);
	if (KAL_TEST_BIT(TI_MON_RUNNING_BIT, prTiMonitor->ulTiMonFlag)) {
		KAL_CLR_BIT(PERF_MON_RUNNING_BIT, prTiMonitor->ulTiMonFlag);
	}
	DBGLOG(NIC, TRACE, "Traffic monitor stopped\n");
	return 0;
}
void nicTiMonitor(struct ADAPTER *prAdapter)
{
	struct GLUE_INFO *prGlueInfo;
	struct TI_MONITOR *prTiMonitor;
	struct TI_AGENT *prTiAgent;
	struct TI_FLOW *prTiFlow;
#if defined(_HIF_PCIE) || defined(_HIF_AXI)
	struct GL_HIF_INFO *prHifInfo;
	struct mt66xx_chip_info *prChipInfo;
	struct HIF_MEM_OPS *prMemOps;
	struct HIF_MEM *prMem = NULL;
	uint8_t *prTiMonitorEmiAddress = NULL;
	uint32_t left = 0;
#endif /* _HIF_PCIE || _HIF_AXI */
	bool keep_alive = FALSE;
	uint8_t i, j;

	if (!prAdapter)
		return;

	prGlueInfo = prAdapter->prGlueInfo;
	if (!prGlueInfo)
		return;

	prTiMonitor = &prAdapter->rTiMonitor;
#if defined(_HIF_PCIE) || defined(_HIF_AXI)
	prHifInfo = &prAdapter->prGlueInfo->rHifInfo;
	prChipInfo = prAdapter->chip_info;
	prMemOps = &prHifInfo->rMemOps;
	if (prMemOps->getWifiMiscRsvEmi) {
		prMem = prMemOps->getWifiMiscRsvEmi(prChipInfo,
			WIFI_MISC_MEM_BLOCK_WF_TI);
		if (prMem) {
			prTiMonitorEmiAddress =	(uint8_t *)prMem->va;
			left = TI_EMI_BLOCK_SIZE;
		}
	}
#endif /* _HIF_PCIE || _HIF_AXI */

	for (i = 0; i < TI_MAX_AGENT_NUM; i++) {
		struct BSS_INFO *prBssInfo;

		prTiAgent = &prTiMonitor->arAgent[i];
		if (!prTiAgent->fgIsInUse)
			continue;

		prBssInfo = GET_BSS_INFO_BY_INDEX(prAdapter,
			prTiAgent->ucBssIndex);
		if (!IS_BSS_ALIVE(prAdapter, prBssInfo))
			continue;

		keep_alive = TRUE;

		for (j = 0; j < TI_MAX_FLOW_NUM; j++) {
			prTiFlow = &prTiAgent->arFlow[j];

			if (!prTiFlow->fgIsInUse)
				continue;

			nicTiUpdateStatistic(
				prAdapter, prTiFlow);

#if defined(_HIF_PCIE) || defined(_HIF_AXI)
			if (prTiMonitorEmiAddress &&
			    left >= sizeof(struct TI_INFO)) {
				kalMemCopy(prTiMonitorEmiAddress,
					&prTiFlow->rTiInfo,
					sizeof(struct TI_INFO));
				prTiMonitorEmiAddress += sizeof(struct TI_INFO);
				left -= sizeof(struct TI_INFO);
			}
#endif /* _HIF_PCIE || _HIF_AXI */
		}
	}
}

struct TI_AGENT *nicTiMonGetAgent(struct ADAPTER *prAdapter,
	uint8_t ucBssIndex)
{
	struct TI_MONITOR *prTiMonitor;
	struct TI_AGENT *prTiAgent;
	uint8_t i;

	if (!IS_TI_ENABLED(prAdapter))
		return NULL;

	prTiMonitor = &prAdapter->rTiMonitor;

	for (i = 0; i < TI_MAX_AGENT_NUM; i++) {
		prTiAgent = &prTiMonitor->arAgent[i];

		if (prTiAgent->fgIsInUse &&
		    prTiAgent->ucBssIndex == ucBssIndex)
			return prTiAgent;
	}

	return NULL;
}

struct TI_FLOW *nicTiMonGetFlow(struct ADAPTER *prAdapter,
	uint8_t ucFlowId, uint8_t ucBssIndex)
{
	struct TI_AGENT *prTiAgent;
	struct TI_FLOW *prTiFlow;
	uint8_t i;

	if (!IS_TI_ENABLED(prAdapter))
		return NULL;

	prTiAgent = nicTiMonGetAgent(prAdapter, ucBssIndex);
	if (!prTiAgent)
		return NULL;

	for (i = 0; i < TI_MAX_FLOW_NUM; i++) {
		prTiFlow = &prTiAgent->arFlow[i];
		if (prTiFlow->fgIsInUse &&
		    prTiFlow->rTiInfo.ucIndex == ucFlowId) {
			return prTiFlow;
		}
	}

	return NULL;
}

int nicTiCompar(const void *a, const void *b)
{
	if (a && b)
		return *(uint32_t *)a - *(uint32_t *)b;
	return 0;
}

void nicTiSwap(void *a, void *b, int size)
{
	uint32_t *pa = a, *pb = b, tmp;

	tmp = *pa;
	*pa = *pb;
	*pb = tmp;
}

static void nicTiUpdateStatistic(struct ADAPTER *prAdapter,
	struct TI_FLOW *prTiFlow)
{
#define TI_IDX(_x) (((_x) + TI_MAX_PKT_BUF_SIZE) % TI_MAX_PKT_BUF_SIZE)
	struct TI_INFO *ti = &prTiFlow->rTiInfo;
	struct TRAFFIC_INFO *prTxTrafficInfo;
	struct TRAFFIC_INFO *prRxTrafficInfo;
	uint32_t u4TxPktCnt = 0, u4RxPktCnt = 0;
	uint32_t *arTxPktSz = NULL, *arTxPktInt = NULL;
	uint32_t *arRxPktSz = NULL, *arRxPktInt = NULL;
	uint32_t u4TxPktIntVar, u4RxPktIntVar;
	uint16_t u2MemSz, write_cnt = 0;
	uint16_t tx_write_idx, tx_read_idx, tx_head_idx, tx_left_cnt;
	uint16_t rx_write_idx, rx_read_idx, rx_head_idx, rx_left_cnt;
	struct PKT_RECORD *tx_buf, *rx_buf;
	uint64_t first_arrive_time, latest_arrive_time;
	struct PERF_MONITOR *prPerfMonitor = &prAdapter->rPerMonitor;
	unsigned long ulTp = 0;

	u2MemSz = sizeof(uint32_t) * TI_MAX_PKT_BUF_SIZE;

	arTxPktSz = kalMemZAlloc(u2MemSz, VIR_MEM_TYPE);
	arTxPktInt = kalMemZAlloc(u2MemSz, VIR_MEM_TYPE);
	arRxPktSz = kalMemZAlloc(u2MemSz, VIR_MEM_TYPE);
	arRxPktInt = kalMemZAlloc(u2MemSz, VIR_MEM_TYPE);

	if (!arTxPktSz || !arTxPktInt || !arRxPktSz || !arRxPktInt) {
		DBGLOG(NIC, INFO, "Go to done\n");
		goto done;
	}

	prTxTrafficInfo = &prTiFlow->rTxTrafficInfo;
	prRxTrafficInfo = &prTiFlow->rRxTrafficInfo;

	tx_buf = prTxTrafficInfo->arPktBuf;
	rx_buf = prRxTrafficInfo->arPktBuf;
	tx_head_idx = prTxTrafficInfo->u2CurPktIdx;
	rx_head_idx = prRxTrafficInfo->u2CurPktIdx;

	tx_write_idx = 0;
	rx_write_idx = 0;

	tx_left_cnt = tx_buf[tx_head_idx].u8ArriveTime != 0 ?
		TI_MAX_PKT_BUF_SIZE : tx_head_idx;
	tx_read_idx = TI_IDX(tx_head_idx - 1);

	rx_left_cnt = rx_buf[rx_head_idx].u8ArriveTime != 0 ?
		TI_MAX_PKT_BUF_SIZE : rx_head_idx;
	rx_read_idx = TI_IDX(rx_head_idx - 1);

	DBGLOG(NIC, LOUD,
		"TI: tx_left_cnt=%d, tx_read_idx=%d, rx_left_cnt=%d, rx_read_idx=%d\n",
		tx_left_cnt, tx_read_idx, rx_left_cnt, rx_read_idx);

	while (tx_write_idx + rx_write_idx < TI_MAX_PKT_BUF_SIZE &&
	       (tx_left_cnt > 0 || rx_left_cnt > 0)) {
		uint64_t tx_arrive_time, tx_last_arrive_time, tx_interval;
		uint64_t rx_arrive_time, rx_last_arrive_time, rx_interval;
		uint32_t tx_size = 0;
		uint32_t rx_size = 0;
		uint16_t tx_read_last_idx;
		uint16_t rx_read_last_idx;

		if (tx_left_cnt > 0) {
			tx_read_last_idx = TI_IDX(tx_read_idx - 1);
			tx_size = tx_buf[tx_read_idx].u4PktSize;
			tx_arrive_time = tx_buf[tx_read_idx].u8ArriveTime;
			tx_last_arrive_time =
				tx_buf[tx_read_last_idx].u8ArriveTime;
			tx_interval = tx_last_arrive_time > 0 ?
			      tx_arrive_time - tx_last_arrive_time : 0;
		}
		if (rx_left_cnt > 0) {
			rx_read_last_idx = TI_IDX(rx_read_idx - 1);
			rx_size = rx_buf[rx_read_idx].u4PktSize;
			rx_arrive_time = rx_buf[rx_read_idx].u8ArriveTime;
			rx_last_arrive_time =
				rx_buf[rx_read_last_idx].u8ArriveTime;
			rx_interval =
			      rx_last_arrive_time > 0 ?
			      rx_arrive_time - rx_last_arrive_time : 0;
		}

		if (tx_left_cnt > 0 && (rx_left_cnt == 0 ||
			tx_arrive_time > rx_arrive_time)) {
			DBGLOG(NIC, LOUD,
				"TI: TX #%d idx=%d size=%u interval=%u arrive_time=%llu\n",
				write_cnt, tx_read_idx, tx_size,
				tx_interval, tx_arrive_time);
			if (tx_write_idx == 0 && rx_write_idx == 0)
				latest_arrive_time = tx_arrive_time;
			first_arrive_time = tx_arrive_time;
			arTxPktSz[tx_write_idx] = tx_size;
			arTxPktInt[tx_write_idx] = tx_interval;
			tx_read_idx = tx_read_last_idx;
			tx_write_idx++;
			tx_left_cnt--;
		} else if (rx_left_cnt > 0 && (tx_left_cnt == 0 ||
			rx_arrive_time >= tx_arrive_time)) {
			/* rx first when arrive at the same time */
			DBGLOG(NIC, LOUD,
				"TI: RX #%d idx=%d size=%u interval=%u arrive_time=%llu\n",
				write_cnt, rx_read_idx, rx_size,
				rx_interval, rx_arrive_time);
			if (tx_write_idx == 0 && rx_write_idx == 0)
				latest_arrive_time = rx_arrive_time;
			first_arrive_time = rx_arrive_time;
			arRxPktSz[rx_write_idx] = rx_size;
			arRxPktInt[rx_write_idx] = rx_interval;
			rx_read_idx = rx_read_last_idx;
			rx_write_idx++;
			rx_left_cnt--;
		}
		write_cnt++;
	}

	ti->u4Duration = latest_arrive_time - first_arrive_time;

	DBGLOG(NIC, LOUD,
		"TI: duration=%u, tx_write_idx=%u, rx_write_idx=%u\n",
		ti->u4Duration, tx_write_idx, rx_write_idx);

	if (ti->u4Duration == 0) {
		DBGLOG(NIC, INFO, "TI: skip because duration=0\n");
		goto done;
	}

	u4TxPktCnt = tx_write_idx;
	u4RxPktCnt = rx_write_idx;

	kal_sort(arTxPktSz, u4TxPktCnt,
		sizeof(uint32_t), nicTiCompar, nicTiSwap);
	kal_sort(arRxPktSz, u4RxPktCnt,
		sizeof(uint32_t), nicTiCompar, nicTiSwap);
	kal_sort(arTxPktInt, u4TxPktCnt,
		sizeof(uint32_t), nicTiCompar, nicTiSwap);
	kal_sort(arRxPktInt, u4RxPktCnt,
		sizeof(uint32_t), nicTiCompar, nicTiSwap);
	ulTp = prPerfMonitor->u8TxTp[prTiFlow->rTiInfo.ucBssIndex] +
	       prPerfMonitor->u8RxTp[prTiFlow->rTiInfo.ucBssIndex];
	ti->u4Throughput = (uint32_t)(ulTp / 1000);
	ti->u4TxPktByteRate =
	  (uint32_t)(wlanSum(arTxPktSz, u4TxPktCnt) * 1000000 / ti->u4Duration);
	ti->u4TxPktCntRate = u4TxPktCnt * 1000000 / ti->u4Duration;
	ti->u4TxPktSzMean = wlanMean(arTxPktSz, u4TxPktCnt);
	ti->u4TxPktSzVar = wlanVariance(arTxPktSz, u4TxPktCnt);
	ti->u4TxPktSz25th = wlanPercentile(arTxPktSz, u4TxPktCnt, 25);
	ti->u4TxPktSz50th = wlanPercentile(arTxPktSz, u4TxPktCnt, 50);
	ti->u4TxPktSz75th = wlanPercentile(arTxPktSz, u4TxPktCnt, 75);
	ti->u4TxPktSz100th = wlanPercentile(arTxPktSz, u4TxPktCnt, 95);
	ti->u4TxPktIntMean = wlanMean(arTxPktInt, u4TxPktCnt);
	u4TxPktIntVar = wlanVariance(arTxPktInt, u4TxPktCnt);
	ti->u4TxPktInt25th = wlanPercentile(arTxPktInt, u4TxPktCnt, 25);
	ti->u4TxPktInt50th = wlanPercentile(arTxPktInt, u4TxPktCnt, 50);
	ti->u4TxPktInt75th = wlanPercentile(arTxPktInt, u4TxPktCnt, 75);
	ti->u4TxPktInt95th = wlanPercentile(arTxPktInt, u4TxPktCnt, 95);

	ti->u4RxPktByteRate =
	  (uint32_t)(wlanSum(arRxPktSz, u4RxPktCnt) * 1000000 / ti->u4Duration);
	ti->u4RxPktCntRate = u4RxPktCnt * 1000000 / ti->u4Duration;
	ti->u4RxPktSzMean = wlanMean(arRxPktSz, u4RxPktCnt);
	ti->u4RxPktSzVar = wlanVariance(arRxPktSz, u4RxPktCnt);
	ti->u4RxPktSz25th = wlanPercentile(arRxPktSz, u4RxPktCnt, 25);
	ti->u4RxPktSz50th = wlanPercentile(arRxPktSz, u4RxPktCnt, 50);
	ti->u4RxPktSz75th = wlanPercentile(arRxPktSz, u4RxPktCnt, 75);
	ti->u4RxPktSz100th = wlanPercentile(arRxPktSz, u4RxPktCnt, 95);
	ti->u4RxPktIntMean = wlanMean(arRxPktInt, u4RxPktCnt);
	u4RxPktIntVar = wlanVariance(arRxPktInt, u4RxPktCnt);
	ti->u4RxPktInt25th = wlanPercentile(arRxPktInt, u4RxPktCnt, 25);
	ti->u4RxPktInt50th = wlanPercentile(arRxPktInt, u4RxPktCnt, 50);
	ti->u4RxPktInt75th = wlanPercentile(arRxPktInt, u4RxPktCnt, 75);
	ti->u4RxPktInt95th = wlanPercentile(arRxPktInt, u4RxPktCnt, 95);

	DBGLOG(NIC, LOUD,
		"TI: TX ByteRate=%u,CntRate=%u,SIZE:M=%u,V=%u,25=%u,50=%u,75=%u,100=%u,INT:M=%u,V=%u,25=%u,50=%u,75=%u,95=%u\n",
		ti->u4TxPktByteRate, ti->u4TxPktCntRate,
		ti->u4TxPktSzMean, ti->u4TxPktSzVar,
		ti->u4TxPktSz25th, ti->u4TxPktSz50th,
		ti->u4TxPktSz75th, ti->u4TxPktSz100th,
		ti->u4TxPktIntMean, u4TxPktIntVar,
		ti->u4TxPktInt25th, ti->u4TxPktInt50th,
		ti->u4TxPktInt75th, ti->u4TxPktInt95th);

	DBGLOG(NIC, LOUD,
		"TI: RX ByteRate=%u,CntRate=%u,SIZE:M=%u,V=%u,25=%u,50=%u,75=%u,100=%u,INT:M=%u,V=%u,25=%u,50=%u,75=%u,95=%u\n",
		ti->u4RxPktByteRate, ti->u4RxPktCntRate,
		ti->u4RxPktSzMean, ti->u4RxPktSzVar,
		ti->u4RxPktSz25th, ti->u4RxPktSz50th,
		ti->u4RxPktSz75th, ti->u4RxPktSz100th,
		ti->u4RxPktIntMean, u4RxPktIntVar,
		ti->u4RxPktInt25th, ti->u4RxPktInt50th,
		ti->u4RxPktInt75th, ti->u4RxPktInt95th);

done:
	kalMemFree(arTxPktSz, VIR_MEM_TYPE, u2MemSz);
	kalMemFree(arTxPktInt, VIR_MEM_TYPE, u2MemSz);
	kalMemFree(arRxPktSz, VIR_MEM_TYPE, u2MemSz);
	kalMemFree(arRxPktInt, VIR_MEM_TYPE, u2MemSz);
}

void nicTiInsertPktRec(struct ADAPTER *prAdapter, uint8_t ucEventType,
	void *data)
{
	struct TI_FLOW *prTiFlow;
	struct TRAFFIC_INFO *prTrafficInfo;
	uint32_t u4PktSize;
	uint64_t u8ArriveTime;
	uint16_t u2CurPktIdx, u2EtherType;
	uint8_t *pucPkt, *pucEthBody, *pucUdpBody, *pucSrcIp, *pucDstIp;
	uint32_t u4SrcIp, u4DestIp;
	uint64_t u8V6SrcIp, u8V6DestIp;
	uint16_t u2SrcPort, u2DestPort;
	uint8_t ucProtocol;
	uint8_t ucBssIndex;

	if (!prAdapter || !data)
		return;

	if (!IS_TI_ENABLED(prAdapter))
		return;

	if (ucEventType == EVENT_RX) {
		struct SW_RFB *prSwRfb = data;

		if (!prSwRfb->pvHeader)
			return;

		pucPkt = prSwRfb->pvHeader;
		u8ArriveTime = prSwRfb->u8ArriveTime;
		u4PktSize = prSwRfb->u2PacketLen;
		ucBssIndex = secGetBssIdxByWlanIdx(prAdapter,
			prSwRfb->ucWlanIdx);
	} else {
		struct MSDU_INFO *prMsduInfo = data;

		if (!prMsduInfo->prPacket)
			return;

		kalGetPacketBuf(prMsduInfo->prPacket, &pucPkt);
		if (pucPkt == NULL)
			return;

		u8ArriveTime = GLUE_GET_PKT_XTIME(prMsduInfo->prPacket);
		u4PktSize = prMsduInfo->u2FrameLength;
		ucBssIndex = prMsduInfo->ucBssIndex;
	}

	prTiFlow = nicTiMonGetFlow(prAdapter, 0, ucBssIndex);
	if (!prTiFlow)
		return;

	if (ucEventType == EVENT_RX)
		prTrafficInfo = &prTiFlow->rRxTrafficInfo;
	else
		prTrafficInfo = &prTiFlow->rTxTrafficInfo;

	pucEthBody = &pucPkt[ETH_HLEN];
	u2EtherType = (pucPkt[ETH_TYPE_LEN_OFFSET] << 8) |
			(pucPkt[ETH_TYPE_LEN_OFFSET + 1]);

	if (u2EtherType == ETH_P_IPV4) {
		ucProtocol = pucEthBody[IPV4_HDR_IP_PROTOCOL_OFFSET];
		if (ucProtocol != IP_PRO_TCP && ucProtocol != IP_PRO_UDP)
			return;
	} else if (u2EtherType == ETH_P_IPV6) {
		ucProtocol = pucEthBody[IPV6_HDR_PROTOCOL_OFFSET];
		if (ucProtocol != IP_PRO_TCP && ucProtocol != IP_PRO_UDP)
			return;
	}

	u2CurPktIdx = prTrafficInfo->u2CurPktIdx;
	prTrafficInfo->u2CurPktIdx = (prTrafficInfo->u2CurPktIdx + 1) %
		TI_MAX_PKT_BUF_SIZE;

	prTrafficInfo->arPktBuf[u2CurPktIdx].u4PktSize = u4PktSize;
	prTrafficInfo->arPktBuf[u2CurPktIdx].u8ArriveTime =
		NSEC_TO_USEC(u8ArriveTime);

	if (u2EtherType == ETH_P_IPV4) {
		pucUdpBody = &pucEthBody[IP_HEADER_LEN];

		pucSrcIp = &pucEthBody[IPV4_HDR_IP_SRC_ADDR_OFFSET];
		u4SrcIp = *(uint32_t *) pucSrcIp;
		pucDstIp = &pucEthBody[IPV4_HDR_IP_DST_ADDR_OFFSET];
		u4DestIp = *(uint32_t *) pucDstIp;
		u2SrcPort = *(uint16_t *) &pucUdpBody[UDP_HDR_SRC_PORT_OFFSET];
		u2DestPort = *(uint16_t *) &pucUdpBody[UDP_HDR_DST_PORT_OFFSET];

		DBGLOG(NIC, LOUD,
			"TI: %s IDX[%d] Type[%u] Time[%llu] Size[%u] Prot[%d] SrcIP["
			IPV4STR"] DstIP["IPV4STR
			"] SrcPort[%u] DstPort[%u]\n",
			ucEventType ? "TX" : "RX",
			u2CurPktIdx, u2EtherType, u8ArriveTime,
			u4PktSize, ucProtocol, IPV4TOSTR(pucSrcIp),
			IPV4TOSTR(pucDstIp), u2SrcPort, u2DestPort);
	} else if (u2EtherType == ETH_P_IPV6) {
		pucUdpBody = &pucEthBody[IPV6_HDR_LEN];

		pucSrcIp = &pucEthBody[IPV6_HDR_IP_SRC_ADDR_OFFSET];
		u8V6SrcIp = *(uint64_t *) pucSrcIp;
		pucDstIp = &pucEthBody[IPV6_HDR_IP_DST_ADDR_OFFSET];
		u8V6DestIp = *(uint64_t *) pucDstIp;
		u2SrcPort = *(uint16_t *) &pucUdpBody[UDP_HDR_SRC_PORT_OFFSET];
		u2DestPort = *(uint16_t *) &pucUdpBody[UDP_HDR_DST_PORT_OFFSET];

		DBGLOG(NIC, LOUD,
			"TI: %s IDX[%d] Type[%u] Time[%llu] Size[%u] Prot[%d] SrcIP["
			IPV6STR"] DstIP["IPV6STR
			"] SrcPort[%u] DstPort[%u]\n",
			ucEventType ? "TX" : "RX",
			u2CurPktIdx, u2EtherType, u8ArriveTime,
			u4PktSize, ucProtocol, IPV6TOSTR(pucSrcIp),
			IPV6TOSTR(pucDstIp), u2SrcPort, u2DestPort);
	} else {
		DBGLOG(NIC, LOUD,
			"TI: %s IDX[%d] Type[%u] Time[%llu] Size[%u] Prot[x] SrcIP[x] DstIP[x] SrcPort[x] DstPort[x]\n",
			ucEventType ? "TX" : "RX",
			u2CurPktIdx, u2EtherType,
			u8ArriveTime, u4PktSize);
	}
}

struct TI_AGENT *nicTiAgentAlloc(struct ADAPTER *prAdapter, uint8_t ucBssIndex)
{
	struct TI_MONITOR *prTiMonitor;
	struct TI_AGENT *prTiAgent;
	struct TI_REQUEST rTiReq = {0};
	struct WIFI_VAR *prWifiVar;
	uint8_t i;
	uint8_t ucMaxTiAgentNum;

	if (!IS_TI_ENABLED(prAdapter))
		return NULL;

	prTiMonitor = &prAdapter->rTiMonitor;
	prWifiVar = &prAdapter->rWifiVar;
	ucMaxTiAgentNum = kal_min_t(uint8_t,
				    prWifiVar->ucTiMaxAgentNumCap,
				    TI_MAX_AGENT_NUM);

	for (i = 0; i < ucMaxTiAgentNum; i++) {
		prTiAgent = &prTiMonitor->arAgent[i];

		if (!prTiAgent->fgIsInUse) {
			kalMemZero(prTiAgent, sizeof(struct TI_AGENT));
			prTiAgent->ucIndex = i;
			prTiAgent->ucBssIndex = ucBssIndex;
			prTiAgent->fgIsInUse = TRUE;

			rTiReq.ucBssIndex = ucBssIndex;
			rTiReq.fgStartAgent = TRUE;
			nicUniCmdTiRequest(prAdapter, &rTiReq);

			return prTiAgent;
		}
	}

	return NULL;
}

void nicTiAgentFree(struct ADAPTER *prAdapter, struct TI_AGENT *prTiAgent)
{
	struct TI_FLOW *prTiFlow;
	struct TI_REQUEST rTiReq = {0};
	uint8_t i;

	if (!prTiAgent)
		return;

	DBGLOG(NIC, INFO, "BssIdx=%d, TiAgent=%d, InUse=%d\n",
		prTiAgent->ucBssIndex, prTiAgent->ucIndex,
		prTiAgent->fgIsInUse);

	if (prTiAgent->fgIsInUse) {
		rTiReq.ucBssIndex =  prTiAgent->ucBssIndex;
		rTiReq.fgAbortAgent = TRUE;
		nicUniCmdTiRequest(prAdapter, &rTiReq);

		/* delete all flow */
		for (i = 0; i < TI_MAX_FLOW_NUM; i++) {
			prTiFlow = &prTiAgent->arFlow[i];
			if (prTiFlow->fgIsInUse)
				prTiFlow->fgIsInUse = FALSE;
		}

		prTiAgent->fgIsInUse = FALSE;
	} else {
		DBGLOG(NIC, INFO, "prTiAgent is not in use\n");
	}
}

uint8_t nicTiAgentAddFlow(struct ADAPTER *prAdapter,
	struct TI_AGENT *prTiAgent)
{
	struct TI_FLOW *prTiFlow;
	struct TI_REQUEST rTiReq = {0};
	struct WIFI_VAR *prWifiVar;
	uint8_t i;
	uint8_t ucMaxFlowNum;

	if (!prTiAgent)
		return TI_INVALID_FLOW_ID;

	prWifiVar = &prAdapter->rWifiVar;
	ucMaxFlowNum = kal_min_t(uint8_t,
				 prWifiVar->ucTiMaxFlowNumCap,
				 TI_MAX_FLOW_NUM);

	for (i = 0; i < ucMaxFlowNum; i++) {
		prTiFlow = &prTiAgent->arFlow[i];
		if (!prTiFlow->fgIsInUse) {
			kalMemZero(prTiFlow, sizeof(struct TI_FLOW));
			prTiFlow->rTiInfo.ucIndex = i; /* flow id */
			prTiFlow->rTiInfo.ucBssIndex = prTiAgent->ucBssIndex;
			prTiFlow->fgIsInUse = TRUE;

			rTiReq.ucBssIndex = prTiAgent->ucBssIndex;
			rTiReq.ucFlowId = i;
			rTiReq.fgAddFlow = TRUE;
			nicUniCmdTiRequest(prAdapter, &rTiReq);

			DBGLOG(NIC, INFO, "BssIdx=%d, TiAgent=%d, Flow=%d\n",
				prTiAgent->ucBssIndex, prTiAgent->ucIndex, i);
			return i;
		}
	}

	return TI_INVALID_FLOW_ID;
}

void nicTiAgentDeleteFlow(struct ADAPTER *prAdapter,
	struct TI_AGENT *prTiAgent, uint8_t ucFlowId)
{
	struct TI_FLOW *prTiFlow;
	struct TI_REQUEST rTiReq = {0};
	uint8_t i;

	if (!prTiAgent)
		return;

	for (i = 0; i < TI_MAX_FLOW_NUM; i++) {
		prTiFlow = &prTiAgent->arFlow[i];
		if (prTiFlow->fgIsInUse &&
		    prTiFlow->rTiInfo.ucIndex == ucFlowId) {
			DBGLOG(NIC, INFO, "BssIdx=%d, TiAgent=%d, Flow=%d\n",
				prTiAgent->ucBssIndex, prTiAgent->ucIndex,
				ucFlowId);

			rTiReq.ucBssIndex = prTiAgent->ucBssIndex;
			rTiReq.ucFlowId = ucFlowId;
			rTiReq.fgDeleteFlow = TRUE;
			nicUniCmdTiRequest(prAdapter, &rTiReq);

			prTiFlow->fgIsInUse = FALSE;
			break;
		}
	}
}

void nicTiAgentResetFlow(struct ADAPTER *prAdapter,
	struct TI_AGENT *prTiAgent, uint8_t ucFlowId)
{
	struct TI_FLOW *prTiFlow;
	uint8_t i;

	if (!prTiAgent)
		return;

	for (i = 0; i < TI_MAX_FLOW_NUM; i++) {
		prTiFlow = &prTiAgent->arFlow[i];
		if (prTiFlow->fgIsInUse &&
		    prTiFlow->rTiInfo.ucIndex == ucFlowId) {
			kalMemZero(prTiFlow, sizeof(*prTiFlow));
			prTiFlow->fgIsInUse = TRUE;
			prTiFlow->rTiInfo.ucBssIndex = prTiAgent->ucBssIndex;
			prTiFlow->rTiInfo.ucIndex = ucFlowId;

			DBGLOG(NIC, INFO, "BssIdx=%d, TiAgent=%d, Flow=%d\n",
				prTiAgent->ucBssIndex, prTiAgent->ucIndex,
				prTiAgent->fgIsInUse, ucFlowId);
			break;
		}
	}
}

enum ENUM_TRAFFIC_CATEGORY nicTiGetTrafficCategory(
	struct ADAPTER *prAdapter, struct TI_AGENT *prTiAgent, uint8_t ucFlowId)
{
	struct TI_FLOW *prTiFlow;
	uint8_t i;

	if (!prTiAgent)
		return TRAFFIC_CATEGORY_OTHERS;

	for (i = 0; i < TI_MAX_FLOW_NUM; i++) {
		prTiFlow = &prTiAgent->arFlow[i];
		if (prTiFlow->fgIsInUse &&
		    prTiFlow->rTiInfo.ucIndex == ucFlowId)
			return prTiFlow->eTrafficCategory;
	}

	return TRAFFIC_CATEGORY_OTHERS;
}
#endif /* CFG_SUPPORT_TRAFFIC_IDENTIFIER */
