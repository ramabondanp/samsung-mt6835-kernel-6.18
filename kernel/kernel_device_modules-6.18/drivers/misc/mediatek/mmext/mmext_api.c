// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include <linux/uaccess.h>
#include <sugov/cpufreq.h>

#include "mmext_utils.h"
#include "mmext_dev.h"
#include "mmext_api.h"

int32_t mmext_ioctl_get_client_info_locked(
	struct mmext_client *client, void __user *arg)
{
	int32_t ret;
	struct mmext_client_info user_client_info;

	user_client_info.id = client->id;
	user_client_info.pid = client->pid;

	ret = copy_to_user(arg, &user_client_info, sizeof(user_client_info));
	if (ret != 0) {
		MMEXT_ERR("copy_to_user failed, err %d", ret);
		return ret;
	}

	return ret;
}

int mmext_ioctl_get_pd_capacity_tbl_header_locked(
	struct mmext_client *client, void __user *arg)
{
	int32_t ret;
	uint32_t cpu;
	bool quant;
	struct mmext_pd_capacity_tbl user_tbl;

	ret = copy_from_user(&user_tbl, arg, sizeof(user_tbl));
	if (ret != 0) {
		MMEXT_ERR("copy_from_user failed, err %d", ret);
		return ret;
	}

	cpu = user_tbl.cpu;
	if (cpu >= MAX_NR_CPUS) {
		MMEXT_ERR("%s: err, get invalid cpu %u (MAX_NR_CPUS=%u)\n",
			__func__, cpu, MAX_NR_CPUS);
		return -EINVAL;
	}

	quant = user_tbl.quant;
	user_tbl.num_wl = get_nr_wl();
	user_tbl.num_opp = pd_util2opp(cpu, 0, quant, 0) + 1;

	ret = copy_to_user(arg, &user_tbl, sizeof(user_tbl));
	if (ret != 0) {
		MMEXT_ERR("copy_to_user failed, err %d", ret);
		return ret;
	}

	return ret;
}

int mmext_ioctl_get_pd_capacity_tbl_data_locked(
	struct mmext_client *client, void __user *arg)
{
	int wl, opp, ret = 0;
	uint32_t cpu;
	bool quant;
	uint32_t num_wl;
	uint32_t num_opp;
	struct mmext_pd_capacity_tbl user_tbl;
	uint32_t L1_array_size;
	uint32_t L2_array_size;
	uint32_t **user_capacity = NULL;
	uint32_t **temp_capacity = NULL;
	uint32_t **user_freqency = NULL;
	uint32_t **temp_freqency = NULL;

	ret = copy_from_user(&user_tbl, arg, sizeof(user_tbl));
	if (ret != 0) {
		MMEXT_ERR("copy_from_user failed, err %d", ret);
		goto end_get_tbl_data;
	}

	cpu = user_tbl.cpu;
	if (cpu >= MAX_NR_CPUS) {
		MMEXT_ERR("%s: err, get invalid cpu %u (MAX_NR_CPUS=%u)\n",
			__func__, cpu, MAX_NR_CPUS);
		ret = -EINVAL;
		goto end_get_tbl_data;
	}

	quant = user_tbl.quant;
	num_wl = get_nr_wl();
	if (user_tbl.num_wl != num_wl) {
		MMEXT_ERR("err, user_tbl.num_wl %u not match %u", user_tbl.num_wl, num_wl);
		ret = -EINVAL;
		goto end_get_tbl_data;
	}
	L1_array_size = sizeof(uint32_t *) * num_wl;

	num_opp = pd_util2opp(cpu, 0, quant, 0) + 1;
	if (user_tbl.num_opp != num_opp) {
		MMEXT_ERR("err, user_tbl.num_opp %u not match %u", user_tbl.num_opp, num_opp);
		ret = -EINVAL;
		goto end_get_tbl_data;
	}
	L2_array_size = sizeof(uint32_t) * num_opp;

	user_capacity = kzalloc(L1_array_size, GFP_KERNEL);
	if (user_capacity == NULL) {
		MMEXT_ERR("alloc user_capacity failed");
		ret = -ENOMEM;
		goto end_get_tbl_data;
	}
	ret = copy_from_user(user_capacity, user_tbl.capacity, L1_array_size);
	if (ret != 0) {
		MMEXT_ERR("copy_from_user failed, err %d", ret);
		ret = -EINVAL;
		goto end_get_tbl_data;
	}

	user_freqency = kzalloc(L1_array_size, GFP_KERNEL);
	if (user_freqency == NULL) {
		MMEXT_ERR("alloc user_freqency failed");
		ret = -ENOMEM;
		goto end_get_tbl_data;
	}
	ret = copy_from_user(user_freqency, user_tbl.freqency, L1_array_size);
	if (ret != 0) {
		MMEXT_ERR("copy_from_user failed, err %d", ret);
		ret = -EINVAL;
		goto end_get_tbl_data;
	}

	temp_capacity = kzalloc(L1_array_size, GFP_KERNEL);
	if (temp_capacity == NULL) {
		MMEXT_ERR("alloc temp_capacity failed");
		ret = -ENOMEM;
		goto end_get_tbl_data;
	}

	temp_freqency = kzalloc(L1_array_size, GFP_KERNEL);
	if (temp_freqency == NULL) {
		MMEXT_ERR("alloc temp_freqency failed");
		ret = -ENOMEM;
		goto end_get_tbl_data;
	}

	for (wl = 0; wl < num_wl; ++wl) {
		temp_capacity[wl] = kzalloc(L2_array_size, GFP_KERNEL);
		if (temp_capacity[wl] == NULL) {
			MMEXT_ERR("alloc temp_capacity[wl] failed");
			ret = -ENOMEM;
			goto end_get_tbl_data;
		}
		temp_freqency[wl] = kzalloc(L2_array_size, GFP_KERNEL);
		if (temp_freqency[wl] == NULL) {
			MMEXT_ERR("alloc temp_freqency[wl] failed");
			ret = -ENOMEM;
			goto end_get_tbl_data;
		}
		for (opp = 0; opp < num_opp; ++opp) {
			temp_capacity[wl][opp] = pd_opp2cap(cpu, opp, quant, wl);
			temp_freqency[wl][opp] = pd_opp2freq(cpu, opp, quant, wl);
		}
		ret = copy_to_user(user_capacity[wl], temp_capacity[wl], L2_array_size);
		if (ret != 0) {
			MMEXT_ERR("copy_to_user failed, err %d", ret);
			goto end_get_tbl_data;
		}
		ret = copy_to_user(user_freqency[wl], temp_freqency[wl], L2_array_size);
		if (ret != 0) {
			MMEXT_ERR("copy_to_user failed, err %d", ret);
			goto end_get_tbl_data;
		}
	}

	ret = copy_to_user(arg, &user_tbl, sizeof(user_tbl));
	if (ret != 0) {
		MMEXT_ERR("copy_to_user failed, err %d", ret);
		goto end_get_tbl_data;
	}

end_get_tbl_data:
	if (user_capacity != NULL)
		kfree(user_capacity);
	if (user_freqency != NULL)
		kfree(user_freqency);
	if (temp_capacity != NULL) {
		for (wl = 0; wl < num_wl; ++wl) {
			if (temp_capacity[wl] != NULL)
				kfree(temp_capacity[wl]);
		}
		kfree(temp_capacity);
	}
	if (temp_freqency != NULL) {
		for (wl = 0; wl < num_wl; ++wl) {
			if (temp_freqency[wl] != NULL)
				kfree(temp_freqency[wl]);
		}
		kfree(temp_freqency);
	}
	return ret;
}
