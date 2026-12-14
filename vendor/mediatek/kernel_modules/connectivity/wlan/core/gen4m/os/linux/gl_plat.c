// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#if CFG_MTK_ANDROID_WMT

#include "gl_plat.h"

#if KERNEL_VERSION(5, 4, 0) <= CFG80211_VERSION_CODE
#include <uapi/linux/sched/types.h>
#include <linux/sched/task.h>
#include <linux/cpufreq.h>
/* for dram boost */
#include "dvfsrc-exp.h"
#include <linux/interconnect.h>
#elif KERNEL_VERSION(4, 19, 0) <= CFG80211_VERSION_CODE
#include <cpu_ctrl.h>
#include <topo_ctrl.h>
#include <linux/soc/mediatek/mtk-pm-qos.h>
#include <helio-dvfsrc-opp.h>
#define pm_qos_add_request(_req, _class, _value) \
		mtk_pm_qos_add_request(_req, _class, _value)
#define pm_qos_update_request(_req, _value) \
		mtk_pm_qos_update_request(_req, _value)
#define pm_qos_remove_request(_req) \
		mtk_pm_qos_remove_request(_req)
#define pm_qos_request mtk_pm_qos_request
#define PM_QOS_DDR_OPP MTK_PM_QOS_DDR_OPP
#define ppm_limit_data cpu_ctrl_data
#else
#include <cpu_ctrl.h>
#include <topo_ctrl.h>
#include <linux/pm_qos.h>
#include <helio-dvfsrc-opp.h>
#include <helio-dvfsrc-opp-mt6885.h>
#endif

#define OPP_BW_MAX_NUM 9

static LIST_HEAD(wlan_policy_list);
struct wlan_policy {
	struct freq_qos_request	qos_req;
	struct list_head	list;
	int cpu;
};

void kalSetTaskUtilMinPct(int pid, unsigned int min)
{
#if KERNEL_VERSION(5, 4, 0) <= CFG80211_VERSION_CODE
	int ret = 0;
	unsigned int blc_1024;
	struct task_struct *p;
	struct sched_attr attr = {};

	if (pid < 0)
		return;

	/* Fill in sched_attr */
	attr.sched_policy = -1;
	attr.sched_flags =
		SCHED_FLAG_KEEP_ALL |
		SCHED_FLAG_UTIL_CLAMP |
		SCHED_FLAG_RESET_ON_FORK;

	if (min == 0) {
		attr.sched_util_min = -1;
		attr.sched_util_max = -1;
	} else {
		blc_1024 = (min << 10) / 100U;
		blc_1024 = clamp(blc_1024, 1U, 1024U);
		attr.sched_util_min = (blc_1024 << 10) / 1280;
		attr.sched_util_max = (blc_1024 << 10) / 1280;
	}

	/* get task_struct */
	rcu_read_lock();
	p = find_task_by_vpid(pid);
	if (likely(p))
		get_task_struct(p);
	rcu_read_unlock();

	/* sched_setattr_nocheck */
	if (likely(p)) {
		ret = sched_setattr_nocheck(p, &attr);
		if (ret < 0) {
			DBGLOG(INIT, ERROR,
				"sched_setattr_nocheck pid[%u] min[%u] fail\n",
				pid, min);
		}
		put_task_struct(p);
	}
#elif KERNEL_VERSION(4, 19, 0) <= CFG80211_VERSION_CODE
	/* TODO */
#else
	set_task_util_min_pct(pid, min);
#endif
}

void kalSetCpuFreq(int32_t freq, uint32_t set_mask)
{
#if KERNEL_VERSION(5, 4, 0) <= CFG80211_VERSION_CODE
	int cpu, ret;
	struct cpufreq_policy *policy;
	struct wlan_policy *wReq, *prNext;
	u_int8_t fgFail = FALSE;

	if (freq < 0)
		freq = AUTO_CPU_FREQ;

	if (list_empty(&wlan_policy_list)) {
		for_each_possible_cpu(cpu) {
			policy = cpufreq_cpu_get(cpu);
			if (!policy)
				continue;

			wReq = kzalloc(sizeof(struct wlan_policy), GFP_KERNEL);
			if (!wReq) {
				fgFail = TRUE;
				goto end;
			}
			wReq->cpu = cpu;

			ret = freq_qos_add_request(&policy->constraints,
				&wReq->qos_req, FREQ_QOS_MIN, AUTO_CPU_FREQ);
			if (ret < 0) {
				DBGLOG(INIT, DEBUG,
					"freq_qos_add_request fail cpu%d ret=%d\n",
					wReq->cpu, ret);
				kfree(wReq);
				fgFail = TRUE;
				goto end;
			}

			list_add_tail(&wReq->list, &wlan_policy_list);
end:
			cpufreq_cpu_put(policy);
			if (fgFail == TRUE)
				break;
		}

		if (fgFail == TRUE) {
			list_for_each_entry_safe(wReq, prNext,
				&wlan_policy_list, list) {
				freq_qos_remove_request(&wReq->qos_req);
				list_del(&wReq->list);
				kfree(wReq);
			}
		}
	}

	list_for_each_entry(wReq, &wlan_policy_list, list) {
		if (!((0x1 << wReq->cpu) & set_mask))
			continue;

		ret = freq_qos_update_request(&wReq->qos_req, freq);
		if (ret < 0) {
			DBGLOG(INIT, DEBUG,
				"freq_qos_update_request fail cpu%d freq=%d ret=%d\n",
				wReq->cpu, freq, ret);
		}
	}
#else
	int32_t i = 0;
	struct ppm_limit_data *freq_to_set;
	uint32_t u4ClusterNum = topo_ctrl_get_nr_clusters();

	freq_to_set = kmalloc_array(u4ClusterNum, sizeof(struct ppm_limit_data),
			GFP_KERNEL);
	if (!freq_to_set)
		return;

	for (i = 0; i < u4ClusterNum; i++) {
		freq_to_set[i].min = freq;
		freq_to_set[i].max = freq;
	}

	update_userlimit_cpu_freq(CPU_KIR_WIFI,
		u4ClusterNum, freq_to_set);

	kfree(freq_to_set);
#endif
}

uint32_t __weak kalGetDramBwMaxIdx(void)
{
	return 0;
}

void kalSetDramBoost(struct ADAPTER *prAdapter, int32_t iLv)
{
#if KERNEL_VERSION(5, 4, 0) <= CFG80211_VERSION_CODE
	struct platform_device *pdev;
#ifdef CONFIG_OF
	struct device_node *node;
	static struct icc_path *bw_path;
#endif /* CONFIG_OF */
	static unsigned int peak_bw[OPP_BW_MAX_NUM] = {0}, current_bw;
	unsigned int prev_bw = 0;
	uint32_t u4MaxIdx, i;

	u4MaxIdx = kalGetDramBwMaxIdx();
	if (u4MaxIdx == 0 || u4MaxIdx > OPP_BW_MAX_NUM)
		return;

	kalGetPlatDev(&pdev);
	if (!pdev) {
		DBGLOG(INIT, ERROR, "pdev is NULL\n");
		return;
	}

	if (!bw_path) {
#ifdef CONFIG_OF
		/* Update the peak bw of dram */
		node = pdev->dev.of_node;
		bw_path = of_icc_get(&pdev->dev, "wifi-perf-bw");
		if (IS_ERR(bw_path)) {
			DBGLOG(INIT, ERROR,
				"WLAN-OF: unable to get bw path!\n");
			return;
		}

#if IS_ENABLED(CONFIG_MTK_DVFSRC)
		for (i = 0; i < u4MaxIdx; i++) {
			peak_bw[i] = dvfsrc_get_required_opp_peak_bw(node, i);
			if (peak_bw[i] == 0) {
				DBGLOG(INIT, INFO, "i:%u bw:%u\n", i,
					peak_bw[i]);
				break;
			}
		}
#endif /* CONFIG_MTK_DVFSRC */
#endif /* CONFIG_OF */
	}

	if (!IS_ERR(bw_path)) {
		prev_bw = current_bw;

		if (iLv != -1 && iLv < u4MaxIdx)
			current_bw = peak_bw[iLv];
		else
			current_bw = 0;

		icc_set_bw(bw_path, 0, current_bw);
		DBGLOG(INIT, DEBUG, "[%d] bw %u => %u\n",
			iLv, prev_bw, current_bw);
	}
#else
	static struct pm_qos_request wifi_qos_request;

	KAL_ACQUIRE_MUTEX(prAdapter, MUTEX_BOOST_CPU);
	if (iLv != -1) {
		pr_info("Max Dram Freq start\n");
		pm_qos_add_request(&wifi_qos_request,
				   PM_QOS_DDR_OPP,
				   DDR_OPP_2);
		pm_qos_update_request(&wifi_qos_request, DDR_OPP_2);
	} else {
		pr_info("Max Dram Freq end\n");
		pm_qos_update_request(&wifi_qos_request, DDR_OPP_UNREQ);
		pm_qos_remove_request(&wifi_qos_request);
	}
	KAL_RELEASE_MUTEX(prAdapter, MUTEX_BOOST_CPU);
#endif
}

int kalSetCpuMask(struct task_struct *task, uint32_t set_mask)
{
	int r = -1;
#if CFG_SUPPORT_TPUT_ON_BIG_CORE
	struct cpumask cpu_mask;
	int i;

	if (task == NULL)
		return r;

	if (set_mask == CPU_ALL_CORE)
		r = set_cpus_allowed_ptr(task, cpu_all_mask);
	else {
		cpumask_clear(&cpu_mask);
		for (i = 0; i < num_possible_cpus(); i++)
			if ((0x1 << i) & set_mask)
				cpumask_or(&cpu_mask, &cpu_mask, cpumask_of(i));
		r = set_cpus_allowed_ptr(task, &cpu_mask);
	}
	DBGLOG(INIT, TRACE, "set_cpus_allowed_ptr()=%d", r);
#endif
	return r;
}
#endif /* CFG_MTK_ANDROID_WMT */


/* Print logs to buffer for kalSetCpuBoostInfo() */
static size_t wlanCatCpuInfo(struct BOOST_INFO *prBoostInfo,
			     char *pos, char * const end)
{
	char * const orig = pos;

	pos += kalSnprintf(pos, end - pos, "CPUInfo[%d:%d] ",
			   prBoostInfo->rCpuInfo.i4LittleCpuFreq,
			   prBoostInfo->rCpuInfo.i4BigCpuFreq);

	return pos - orig;
}

static size_t wlanCatThreadInfo(struct BOOST_INFO *prBoostInfo,
				char *pos, char * const end)
{
	char * const orig = pos;

	char aucRxNapiThreadInfoCpuMask[3] = "--";
	char aucRxNapiThreadInfoPriority[11] = "--";
	char aucHifRxNapiThreadInfoCpuMask[3] = "--";
	char aucHifRxNapiThreadInfoPriority[11] = "--";
	char aucHifTxNapiThreadInfoCpuMask[3] = "--";
	char aucHifTxNapiThreadInfoPriority[11] = "--";

#if CFG_SUPPORT_RX_NAPI_THREADED
	kalSnprintf(aucRxNapiThreadInfoCpuMask, 3, "%02x",
		   prBoostInfo->rRxNapiThreadInfo.u4CpuMask);
	kalSnprintf(aucRxNapiThreadInfoPriority, 11, "%u",
		   prBoostInfo->rRxNapiThreadInfo.u4Priority);
#endif

#if CFG_SUPPORT_HIF_RX_NAPI
	kalSnprintf(aucHifRxNapiThreadInfoCpuMask, 3, "%02x",
		   prBoostInfo->rHifRxNapiThreadInfo.u4CpuMask);
	kalSnprintf(aucHifRxNapiThreadInfoPriority, 11, "%u",
		   prBoostInfo->rHifRxNapiThreadInfo.u4Priority);
#endif

#if CFG_SUPPORT_HIF_TX_NAPI
	kalSnprintf(aucHifTxNapiThreadInfoCpuMask, 3, "%02x",
		   prBoostInfo->rHifTxNapiThreadInfo.u4CpuMask);
	kalSnprintf(aucHifTxNapiThreadInfoPriority, 11, "%u",
		   prBoostInfo->rHifTxNapiThreadInfo.u4Priority);
#endif

	pos += kalSnprintf(pos, end - pos,
			   "ThreadInfo:[%02x:%02x:%02x:%s:%s:%s][%u:%u:%u:%s:%s:%s] ",
			   prBoostInfo->rHifThreadInfo.u4CpuMask,
			   prBoostInfo->rMainThreadInfo.u4CpuMask,
			   prBoostInfo->rRxThreadInfo.u4CpuMask,
			   aucRxNapiThreadInfoCpuMask,
			   aucHifRxNapiThreadInfoCpuMask,
			   aucHifTxNapiThreadInfoCpuMask,
			   /* Priority */
			   prBoostInfo->rHifThreadInfo.u4Priority,
			   prBoostInfo->rMainThreadInfo.u4Priority,
			   prBoostInfo->rRxThreadInfo.u4Priority,
			   aucRxNapiThreadInfoPriority,
			   aucHifRxNapiThreadInfoPriority,
			   aucHifTxNapiThreadInfoPriority);

	return pos - orig;
}

static size_t wlanCatRpsIsrDramBoost(struct BOOST_INFO *prBoostInfo,
				     char *pos, char * const end)
{
	char * const orig = pos;

	pos += kalSnprintf(pos, end - pos, "Rps:[%02x] ISR:[%02x] D:[%d] ",
			   prBoostInfo->u4RpsMap,
			   prBoostInfo->u4ISRMask,
			   prBoostInfo->i4DramBoostLv);

	return pos - orig;
}

static size_t wlanCatPcie(struct BOOST_INFO *prBoostInfo,
			  char *pos, char * const end)
{
	char * const orig = pos;

#if defined(_HIF_PCIE)
	pos += kalSnprintf(pos, end - pos, "Pcie:[%u] ",
			   prBoostInfo->fgKeepPcieWakeup);
#endif

	return pos - orig;
}

static size_t wlanCatTxFreeMsduWork(struct BOOST_INFO *prBoostInfo,
				    char *pos, char * const end)
{
	char * const orig = pos;

#if CFG_SUPPORT_TX_FREE_MSDU_WORK
	pos += kalSnprintf(pos, end - pos, "TxFreeMsduWork:[%d] ",
			   prBoostInfo->i4TxFreeMsduWorkCpu);
#endif

	return pos - orig;
}

static size_t wlanCatRxRfbRetWork(struct BOOST_INFO *prBoostInfo,
				  char *pos, char * const end)
{
	char * const orig = pos;

#if CFG_SUPPORT_RETURN_WORK
	pos += kalSnprintf(pos, end - pos, "RxRfbRetWork:[%d] ",
			   prBoostInfo->i4RxRfbRetWorkCpu);
#endif

	return pos - orig;
}

static size_t wlanCatTxWork(struct BOOST_INFO *prBoostInfo,
			    char *pos, char * const end)
{
	char * const orig = pos;

#if CFG_SUPPORT_TX_WORK
	pos += kalSnprintf(pos, end - pos, "TxWork:[%d] ",
			   prBoostInfo->i4TxWorkCpu);
#endif

	return pos - orig;
}

static size_t wlanCatRxWork(struct BOOST_INFO *prBoostInfo,
			    char *pos, char * const end)
{
	char * const orig = pos;

#if CFG_SUPPORT_RX_WORK
	pos += kalSnprintf(pos, end - pos, "RxWork:[%d] ",
			   prBoostInfo->i4RxWorkCpu);
#endif

	return pos - orig;
}

static size_t wlanCatRxNapiWork(struct BOOST_INFO *prBoostInfo,
				char *pos, char * const end)
{
	char * const orig = pos;

#if CFG_SUPPORT_RX_NAPI_WORK
	pos += kalSnprintf(pos, end - pos, "RxNapiWork:[%d] ",
			   prBoostInfo->i4RxNapiWorkCpu);
#endif

	return pos - orig;
}

static size_t wlanCatSkbAllocWork(struct BOOST_INFO *prBoostInfo,
				  char *pos, char * const end)
{
	char * const orig = pos;

#if CFG_SUPPORT_SKB_ALLOC_WORK
	pos += kalSnprintf(pos, end - pos, "SkbAllocWork:[%u] ",
			   prBoostInfo->eSkbAllocWorkCoreType);
#endif

	return pos - orig;
}

static size_t wlanCatTxFreeSkbWork(struct BOOST_INFO *prBoostInfo,
				   char *pos, char * const end)
{
	char * const orig = pos;

#if CFG_SUPPORT_TX_FREE_SKB_WORK
	pos += kalSnprintf(pos, end - pos, "TxFreeSkbWork:[%u] ",
			   prBoostInfo->eTxFreeSkbWorkCoreType);
#endif

	return pos - orig;
}

/**
 * kalSetCpuBoostInfo() - Set CPU boost parameters
 * @prAdapter: pointer to Adapter
 * @prBoostInfo: pointer to Boost Info to retrieve how to boost cpu
 *
 * This function provides parameters configuration for each boost status.
 *
 * About RPS, the system default value of the rps_cpus file is zero.
 * This disables RPS, so the CPU that handles the network interrupt also
 * processes the packet.
 * To enable RPS, configure the appropriate RPS CPU mask with the CPUs that
 * should process packets from the specified network device and receive queue.
 * If the network interrupt rate is extremely high, excluding the CPU that
 * handles network interrupts may also improve performance.
 */
void kalSetCpuBoostInfo(struct GLUE_INFO *prGlueInfo,
			struct BOOST_INFO *prBoostInfo)
{
#if KERNEL_VERSION(5, 4, 0) <= CFG80211_VERSION_CODE
	char *buf;
	char *pos;
	char *end;
	uint32_t slen = 512;

	kalSetCpuMask(prGlueInfo->hif_thread,
			prBoostInfo->rHifThreadInfo.u4CpuMask);
	kalSetCpuMask(prGlueInfo->main_thread,
			prBoostInfo->rMainThreadInfo.u4CpuMask);
	kalSetCpuMask(prGlueInfo->rx_thread,
			prBoostInfo->rRxThreadInfo.u4CpuMask);

	kalSetTaskUtilMinPct(prGlueInfo->u4HifThreadPid,
			prBoostInfo->rHifThreadInfo.u4Priority);
	kalSetTaskUtilMinPct(prGlueInfo->u4TxThreadPid,
			prBoostInfo->rMainThreadInfo.u4Priority);
	kalSetTaskUtilMinPct(prGlueInfo->u4RxThreadPid,
			prBoostInfo->rRxThreadInfo.u4Priority);

#if CFG_SUPPORT_RX_NAPI_THREADED
	if (prGlueInfo->napi_thread) {
		kalSetCpuMask(prGlueInfo->napi_thread,
			prBoostInfo->rRxNapiThreadInfo.u4CpuMask);
		kalSetTaskUtilMinPct(prGlueInfo->u4RxNapiThreadPid,
			prBoostInfo->rRxNapiThreadInfo.u4Priority);
	}
#endif /* CFG_SUPPORT_RX_NAPI_THREADED */

#if CFG_SUPPORT_HIF_RX_NAPI
	if (prGlueInfo->rHifInfo.rRxNapiDev.napi_thread) {
		kalSetCpuMask(prGlueInfo->rHifInfo.rRxNapiDev.napi_thread,
			prBoostInfo->rHifRxNapiThreadInfo.u4CpuMask);
		kalSetTaskUtilMinPct(
			prGlueInfo->rHifInfo.rRxNapiDev.u4ThreadPid,
			prBoostInfo->rHifRxNapiThreadInfo.u4Priority);
	}
#endif /* CFG_SUPPORT_HIF_RX_NAPI */

#if CFG_SUPPORT_HIF_TX_NAPI
	if (prGlueInfo->rHifInfo.rTxNapiDev.napi_thread) {
		kalSetCpuMask(prGlueInfo->rHifInfo.rTxNapiDev.napi_thread,
			prBoostInfo->rHifTxNapiThreadInfo.u4CpuMask);
		kalSetTaskUtilMinPct(
			prGlueInfo->rHifInfo.rTxNapiDev.u4ThreadPid,
			prBoostInfo->rHifTxNapiThreadInfo.u4Priority);
	}
#endif /* CFG_SUPPORT_HIF_TX_NAPI */

	kalSetRpsMap(prGlueInfo, prBoostInfo->u4RpsMap);
	kalSetISRMask(prGlueInfo->prAdapter, prBoostInfo->u4ISRMask);

#if CFG_SUPPORT_TX_FREE_MSDU_WORK
	kalTxFreeMsduWorkSetCpu(prGlueInfo,
			prBoostInfo->i4TxFreeMsduWorkCpu);
#endif /* CFG_SUPPORT_TX_FREE_MSDU_WORK */

#if CFG_SUPPORT_TX_FREE_SKB_WORK
	kalTxFreeSkbWorkSetCpu(prGlueInfo,
			prBoostInfo->eTxFreeSkbWorkCoreType);
#endif /* CFG_SUPPORT_TX_FREE_SKB_WORK */

#if CFG_SUPPORT_RETURN_WORK
	kalRxRfbReturnWorkSetCpu(prGlueInfo,
			prBoostInfo->i4RxRfbRetWorkCpu);
#endif /* CFG_SUPPORT_RETURN_WORK */

#if CFG_SUPPORT_SKB_ALLOC_WORK
	kalSkbAllocWorkSetCpu(prGlueInfo,
			prBoostInfo->eSkbAllocWorkCoreType);
#endif /* CFG_SUPPORT_SKB_ALLOC_WORK */

#if CFG_SUPPORT_TX_WORK
	kalTxWorkSetCpu(prGlueInfo, prBoostInfo->i4TxWorkCpu);
#endif /* CFG_SUPPORT_TX_WORK */

#if CFG_SUPPORT_RX_WORK
	kalRxWorkSetCpu(prGlueInfo, prBoostInfo->i4RxWorkCpu);
#endif /* CFG_SUPPORT_RX_WORK */

#if CFG_SUPPORT_RX_NAPI_WORK
	kalRxNapiWorkSetCpu(prGlueInfo, prBoostInfo->i4RxNapiWorkCpu);
#endif /* CFG_SUPPORT_RX_NAPI_WORK */

#if CFG_SUPPORT_HIF_TX_NAPI
	kalHifTxWorkSetCpu(prGlueInfo, prBoostInfo->i4HifTxWorkCpu);
#endif /* CFG_SUPPORT_HIF_TX_NAPI */

#if defined(_HIF_PCIE)
	kalSetPcieKeepWakeup(prGlueInfo, prBoostInfo->fgKeepPcieWakeup);
	kalConfigWfdmaTh(prGlueInfo, prBoostInfo->u4WfdmaTh);
#endif

	kalSetDramBoost(prGlueInfo->prAdapter, prBoostInfo->i4DramBoostLv);

	pos = buf = kalMemZAlloc(slen, VIR_MEM_TYPE);
	if (buf == NULL) {
		DBGLOG(INIT, WARN, "Can't allocate memory\n");
		return;
	}
	end = buf + slen;

	/* Append logs to buf[] */
	pos += wlanCatCpuInfo(prBoostInfo, pos, end);
	pos += wlanCatThreadInfo(prBoostInfo, pos, end);
	pos += wlanCatRpsIsrDramBoost(prBoostInfo, pos, end);
	pos += wlanCatPcie(prBoostInfo, pos, end);

	pos += wlanCatTxFreeMsduWork(prBoostInfo, pos, end);
	pos += wlanCatRxRfbRetWork(prBoostInfo, pos, end);
	pos += wlanCatTxWork(prBoostInfo, pos, end);
	pos += wlanCatRxWork(prBoostInfo, pos, end);
	pos += wlanCatRxNapiWork(prBoostInfo, pos, end);
	pos += wlanCatSkbAllocWork(prBoostInfo, pos, end);
	pos += wlanCatTxFreeSkbWork(prBoostInfo, pos, end);

	DBGLOG(INIT, DEBUG, "%s", buf);

	kalMemFree(buf, VIR_MEM_TYPE, slen);
#endif
}
