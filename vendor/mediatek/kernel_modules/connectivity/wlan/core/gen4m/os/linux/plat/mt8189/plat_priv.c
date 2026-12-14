// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#include "gl_os.h"

#include <uapi/linux/sched/types.h>
#include <linux/sched/task.h>
#include <linux/cpufreq.h>
#include <linux/pm_qos.h>

#include <linux/rcupdate.h>
#if KERNEL_VERSION(6, 9, 0) <= LINUX_VERSION_CODE
#include <net/rps.h>
#endif
#include <linux/netdevice.h>
#if KERNEL_VERSION(6, 6, 0) <= LINUX_VERSION_CODE
#include <net/netdev_rx_queue.h>
#endif

#include "precomp.h"

#define MAX_CPU_FREQ_BIG_CORE (2600 * 1000) /* in kHZ */
#define MAX_CPU_FREQ_LITTLE_CORE (2000 * 1000) /* in kHZ */
#define DEFAULT_CPU_FREQ (0)
#define CPU_ALL_CORE (0xff)
#define CPU_BIG_CORE (0xc0)
#define CPU_X_CORE (0x80)
#define CPU_HP_CORE (CPU_BIG_CORE - CPU_X_CORE)
#define CPU_LITTLE_CORE (CPU_ALL_CORE - CPU_BIG_CORE)


#define RPS_ENABLED_CORE (CPU_ALL_CORE - CPU_X_CORE)
#define RPS_DEFAULT_CORE (CPU_LITTLE_CORE)

#define CPU_LATENCY_VALUE (0)

enum ENUM_CPU_BOOST_STATUS {
	ENUM_CPU_BOOST_STATUS_INIT = 0,
	ENUM_CPU_BOOST_STATUS_START_ALL,
	ENUM_CPU_BOOST_STATUS_STOP,
	ENUM_CPU_BOOST_STATUS_NUM
};

static struct pm_qos_request wifi_latency_qos_request;
static bool wifi_latency_qos_request_init;


void kalSetTaskUtilMinPct(int pid, unsigned int min)
{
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

	/* sched_setattr */
	if (likely(p)) {
		ret = sched_setattr(p, &attr);
		put_task_struct(p);
	}
}

static LIST_HEAD(wlan_policy_list);
struct wlan_policy {
	struct freq_qos_request	qos_req;
	struct list_head	list;
	int cpu;
};

void kalBoostCpuUnInit(void)
{
	struct wlan_policy *wReq, *tmp;

	TRACE_FUNC(INIT, INFO, "enter %s\n");
	/* Remove all cpu_qos_request for */
	if (cpu_latency_qos_request_active(&wifi_latency_qos_request)) {
		DBGLOG(INIT, INFO,
		"remove cpu qos request when rmmod wlan ko\n");
		cpu_latency_qos_remove_request(&wifi_latency_qos_request);
		wifi_latency_qos_request_init = false;
	}

	/* Remove all freq_qos_request for each CPU */
	list_for_each_entry_safe(wReq, tmp, &wlan_policy_list, list) {
		freq_qos_remove_request(&wReq->qos_req);
		list_del(&wReq->list);
		kfree(wReq);
	}
}

void kalSetCpuIdle(int32_t enable)
{
	int32_t latency_value = CPU_LATENCY_VALUE;

	if (enable) {
		latency_value = PM_QOS_CPU_LATENCY_DEFAULT_VALUE;
		DBGLOG(INIT, INFO, "enable CPU Idle state\n");
	} else {
		DBGLOG(INIT, INFO, "disable CPU Idle state\n");
	}

	if (!wifi_latency_qos_request_init &&
		!cpu_latency_qos_request_active(&wifi_latency_qos_request)) {
		DBGLOG(INIT, INFO, "register cpu latency qos request\n");
		cpu_latency_qos_add_request(&wifi_latency_qos_request,
			PM_QOS_CPU_LATENCY_DEFAULT_VALUE);
		wifi_latency_qos_request_init = true;
	}

	if (cpu_latency_qos_request_active(&wifi_latency_qos_request)) {
		DBGLOG(INIT, INFO, "update cpu latency qos request\n");
		cpu_latency_qos_update_request(&wifi_latency_qos_request,
			latency_value);
	}
}

void kalSetCpuFreq(int32_t freq, uint32_t set_mask)
{
	int cpu, ret;
	struct cpufreq_policy *policy;
	struct wlan_policy *wReq;

	if (list_empty(&wlan_policy_list)) {
		for_each_possible_cpu(cpu) {
			policy = cpufreq_cpu_get(cpu);
			if (!policy)
				continue;

			wReq = kzalloc(sizeof(struct wlan_policy), GFP_KERNEL);
			if (!wReq)
				break;
			wReq->cpu = cpu;

			ret = freq_qos_add_request(&policy->constraints,
				&wReq->qos_req, FREQ_QOS_MIN, DEFAULT_CPU_FREQ);
			if (ret < 0) {
				DBGLOG(INIT, INFO,
					"freq_qos_add_request fail cpu%d ret=%d\n",
					wReq->cpu, ret);
				kfree(wReq);
				break;
			}

			list_add_tail(&wReq->list, &wlan_policy_list);
			cpufreq_cpu_put(policy);
		}
	}

	list_for_each_entry(wReq, &wlan_policy_list, list) {
		if (!((0x1 << wReq->cpu) & set_mask))
			continue;

		ret = freq_qos_update_request(&wReq->qos_req, freq);
		if (ret < 0) {
			DBGLOG(INIT, INFO,
				"freq_qos_update_request fail cpu%d freq=%d ret=%d\n",
				wReq->cpu, freq, ret);
		}
	}
}

static int kalSetCpuMask(struct task_struct *task, uint32_t set_mask)
{
	int r = -1;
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
	DBGLOG(INIT, INFO, "set_cpus_allowed_ptr()=%d", r);
	return r;
}


int32_t kalBoostCpu(struct ADAPTER *prAdapter,
		    uint32_t u4TarPerfLevel,
		    uint32_t u4BoostCpuTh)
{
	struct GLUE_INFO *prGlueInfo = NULL;
	static u_int8_t fgRequested = ENUM_CPU_BOOST_STATUS_INIT;

	if (prAdapter == NULL || prAdapter->prGlueInfo == NULL)
		return -1;

	prGlueInfo = prAdapter->prGlueInfo;

	if (fgRequested == ENUM_CPU_BOOST_STATUS_INIT) {
		/* initially enable rps working at small cores */
		kalSetRpsMap(prGlueInfo, RPS_DEFAULT_CORE);
		fgRequested = ENUM_CPU_BOOST_STATUS_STOP;
	}

	if (u4TarPerfLevel >= u4BoostCpuTh &&
		fgRequested == ENUM_CPU_BOOST_STATUS_STOP) {

		pr_info("%s start (%d>=%d)\n",
		__func__, u4TarPerfLevel, u4BoostCpuTh);
		fgRequested = ENUM_CPU_BOOST_STATUS_START_ALL;

		kalSetCpuFreq(MAX_CPU_FREQ_BIG_CORE, CPU_BIG_CORE);
		kalSetCpuMask(prGlueInfo->hif_thread, CPU_X_CORE);
		kalSetCpuMask(prGlueInfo->main_thread, CPU_HP_CORE);
		kalSetCpuMask(prGlueInfo->rx_thread, CPU_HP_CORE);
		kalSetCpuFreq(MAX_CPU_FREQ_LITTLE_CORE, CPU_LITTLE_CORE);

		kalSetTaskUtilMinPct(prGlueInfo->u4TxThreadPid, 100);
		kalSetTaskUtilMinPct(prGlueInfo->u4RxThreadPid, 100);
		kalSetTaskUtilMinPct(prGlueInfo->u4HifThreadPid, 100);
		kalSetRpsMap(prGlueInfo, RPS_ENABLED_CORE);

		kalSetCpuIdle(0);
	} else if (u4TarPerfLevel < u4BoostCpuTh &&
		fgRequested == ENUM_CPU_BOOST_STATUS_START_ALL) {
		pr_info("%s stop all (%u<%u)\n",
		__func__, u4TarPerfLevel, u4BoostCpuTh);
		fgRequested = ENUM_CPU_BOOST_STATUS_STOP;

		kalSetCpuMask(prGlueInfo->hif_thread, CPU_LITTLE_CORE);
		kalSetCpuMask(prGlueInfo->main_thread, CPU_LITTLE_CORE);
		kalSetCpuMask(prGlueInfo->rx_thread, CPU_LITTLE_CORE);

		kalSetTaskUtilMinPct(prGlueInfo->u4TxThreadPid, 0);
		kalSetTaskUtilMinPct(prGlueInfo->u4RxThreadPid, 0);
		kalSetTaskUtilMinPct(prGlueInfo->u4HifThreadPid, 0);
		kalSetRpsMap(prGlueInfo, RPS_DEFAULT_CORE);
		kalSetCpuFreq(DEFAULT_CPU_FREQ, CPU_ALL_CORE);

		kalSetCpuIdle(1);
	}
	return 0;
}
