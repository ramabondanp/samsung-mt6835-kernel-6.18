/* SPDX-License-Identifier: GPL-2.0
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __MMEXT_API_H__
#define __MMEXT_API_H__

#include <linux/ioctl.h>
#include <linux/file.h>

struct mmext_client;

struct mmext_client_info {
	uint64_t id;
	uint32_t pid;
};

struct mmext_pd_capacity_tbl {
	uint32_t cpu;
	bool quant; // false: get gearless table, true: legacy
	uint32_t num_wl;
	uint32_t num_opp;
	uint32_t **capacity; // capacity[num_wl][num_opp]
	uint32_t **freqency; // freqency[num_wl][num_opp]
};

#define MMEXT_TYPE	'W'

#define MMEXT_NR_GET_CLIENT_INFO 0
#define MMEXT_NR_GET_PD_CAPACITY_TBL_HEADER 1
#define MMEXT_NR_GET_PD_CAPACITY_TBL_DATA 2

#define MMEXT_IOCTL_GET_CLIENT_INFO \
	_IOR(MMEXT_TYPE, MMEXT_NR_GET_CLIENT_INFO, struct mmext_client_info)

// MMEXT_IOCTL_GET_PD_CAPACITY_TBL_HEADER only fill
// mmext_pd_capacity_tbl.num_opp and mmext_pd_capacity_tbl.num_wl
// user should alloc mmext_pd_capacity_tbl.tbl and then
// use MMEXT_IOCTL_GET_PD_CAPACITY_TBL_DATA to fill the tbl.
#define MMEXT_IOCTL_GET_PD_CAPACITY_TBL_HEADER \
	_IOWR(MMEXT_TYPE, MMEXT_NR_GET_PD_CAPACITY_TBL_HEADER, struct mmext_pd_capacity_tbl)

#define MMEXT_IOCTL_GET_PD_CAPACITY_TBL_DATA \
	_IOWR(MMEXT_TYPE, MMEXT_NR_GET_PD_CAPACITY_TBL_DATA, struct mmext_pd_capacity_tbl)

int32_t mmext_ioctl_get_client_info_locked(
	struct mmext_client *client, void __user *arg);

int mmext_ioctl_get_pd_capacity_tbl_header_locked(
	struct mmext_client *client, void __user *arg);

int mmext_ioctl_get_pd_capacity_tbl_data_locked(
	struct mmext_client *client, void __user *arg);

#endif //__MMEXT_API_H__
