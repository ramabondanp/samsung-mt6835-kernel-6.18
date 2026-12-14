/* SPDX-License-Identifier: GPL-2.0
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __MMEXT_DEV_H__
#define __MMEXT_DEV_H__

#include <linux/mutex.h>
#include <linux/list.h>
#include <linux/miscdevice.h>

struct mmext_device;

struct mmext_client {
	// lock for protect mmext_client struct
	struct mutex lock;
	uint64_t id;
	uint32_t pid;
	struct mmext_device *dev;
	struct list_head list_link;
};

struct mmext_device {
	// lock for protect mmext_client struct
	struct mutex lock;

	// linux miscdevice
	struct miscdevice dev;

	// mmext_client info
	uint64_t client_id_max;
	uint32_t client_num;
	struct list_head client_list;
};

int32_t mmext_dev_init(void);

int32_t mmext_dev_dump(char *buf, size_t size);

#endif //__MMEXT_DEV_H__
