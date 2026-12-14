// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2019 MediaTek Inc.
 */


#include <linux/module.h>
#include <linux/kernel.h>
#include <mbraink_modules_ops_def.h>
#include <np_micro_mbrain.h>
#include <mt6995_npupw_stts.h>

#include "mbraink_v6995_npu.h"
#define NPU_NP_MICRO_LATENCY_MIN_INTERVAL_MS (1000)

struct np_micro_mbrain g_np_micro_data;
static DEFINE_MUTEX(g_np_micro_data_lock);
long long g_np_micro_last_timestamp;

static int mbraink_v6995_npu_get_np_micro_latency_info(struct mbraink_np_micro_latency_info *np_micro_latency_info)
{
	if (np_micro_latency_info == NULL)
		return -1;

	mutex_lock(&g_np_micro_data_lock);
	np_micro_latency_info->header.sys_ver = g_np_micro_data.header.sys_ver;
	np_micro_latency_info->header.model_cnt = g_np_micro_data.header.model_cnt;
	for (int i = 0; i < NP_MICRO_LATENCY_MAX_MODEL_COUNT; i++) {
		memcpy(&np_micro_latency_info->data[i].model_name,
			&g_np_micro_data.data[i].model_name,
			NP_MICRO_LATENCY_MAX_NAME_LEN);
		np_micro_latency_info->data[i].model_id = g_np_micro_data.data[i].model_id;
		np_micro_latency_info->data[i].curr_idx = g_np_micro_data.data[i].curr_idx;
		for (int j = 0; j < NP_MICRO_LATENCY_MAX_TIMESLOT; j++) {
			np_micro_latency_info->data[i].timestamps[j] = g_np_micro_data.data[i].timestamps[j];
			np_micro_latency_info->data[i].lat_hist_us[j] = g_np_micro_data.data[i].lat_hist_us[j];
			np_micro_latency_info->data[i].opp_hist[j] = g_np_micro_data.data[i].opp_hist[j];
		}
		np_micro_latency_info->data[i].std_dev_us = g_np_micro_data.data[i].std_dev_us;
		np_micro_latency_info->data[i].lat_avg_us = g_np_micro_data.data[i].lat_avg_us;
	}
	mutex_unlock(&g_np_micro_data_lock);
	return 0;
}

int mbraink_v6995_npu_notify_latency_info(struct np_micro_mbrain *np_micro_data);
int mbraink_v6995_npu_notify_latency_info(struct np_micro_mbrain *np_micro_data)
{
	long long timestamp = 0;
	struct timespec64 tv = { 0 };

	if (np_micro_data == NULL)
		return -1;

	ktime_get_real_ts64(&tv);
	timestamp = (tv.tv_sec*1000)+(tv.tv_nsec/1000000);
	if (timestamp - g_np_micro_last_timestamp < NPU_NP_MICRO_LATENCY_MIN_INTERVAL_MS)
		return -1;

	g_np_micro_last_timestamp = timestamp;

	mutex_lock(&g_np_micro_data_lock);
	memcpy(&g_np_micro_data, np_micro_data, sizeof(struct np_micro_mbrain));
	mutex_unlock(&g_np_micro_data_lock);

	char netlink_buf[NETLINK_EVENT_MESSAGE_SIZE] = {'\0'};
	int n = 0;
	int pos = 0;

	n = snprintf(netlink_buf + pos,
			NETLINK_EVENT_MESSAGE_SIZE - pos,
			"%s:%llu",
			NETLINK_EVENT_NPMICRO_LATENCY_INFO,
			timestamp);

	if (n < 0 || n >= NETLINK_EVENT_MESSAGE_SIZE - pos)
		return 0;
	mbraink_netlink_send_msg(netlink_buf);

	return 0;
}

static int mbraink_v6995_get_npu_pwr_stts_info(struct mbraink_npu_pwr_stts_info *npu_pwr_stts_info)
{
	struct npupw_stts stts;
	int ret = 0;
	int i = 0;

	if (npu_pwr_stts_info == NULL)
		return -1;

	ret = mt6995_request_npu_pwr_stats(NPU_STTS_ALL, REQUEST_ONLY, &stts);
	if (ret != 0) {
		pr_info("%s: mt6995_request_npu_pwr_stats failed: %d\n", __func__, ret);
		return ret;
	}

	npu_pwr_stts_info->npu_on_time_ms = stts.npu_on_time_ms;

	for (i = 0; i < MBRAINK_NPU_OPP_TABLE_SIZE; i++)
		npu_pwr_stts_info->time_in_states_ms[i] = stts.time_in_states_ms[i];

	for (i = 0; i < MBRAINK_NPU_ENGINES_MAX; i++)
		npu_pwr_stts_info->engine_on_time_ms[i] = stts.engine_on_time_ms[i];

	return 0;
}

static struct mbraink_npu_ops mbraink_v6995_npu_ops = {
	.get_np_micro_latency_info = mbraink_v6995_npu_get_np_micro_latency_info,
	.get_npu_pwr_stts_info = mbraink_v6995_get_npu_pwr_stts_info,
};

int mbraink_v6995_npu_init(void)
{
	int ret = 0;

	ret = register_mbraink_npu_ops(&mbraink_v6995_npu_ops);
	ret = register_np_micro_mbrain_cb(mbraink_v6995_npu_notify_latency_info);
	if (ret != 0) {
		pr_info("register np micro callback failed by: %d", ret);
		return ret;
	}
	return ret;
}

int mbraink_v6995_npu_deinit(void)
{
	int ret = 0;

	unregister_np_micro_mbrain_cb();
	return ret;
}
