// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */
#include <linux/mutex.h>
#include <linux/kfifo.h>
#include <linux/wait.h>

#include "videogo_service_utils.h"

static DEFINE_MUTEX(service_mutex);
static DEFINE_KFIFO(service_fifo, struct vgo_powerhal_msg, 32);
static DECLARE_WAIT_QUEUE_HEAD(service_wq);

int videogo_service_put(struct vgo_powerhal_msg *msg)
{
	mutex_lock(&service_mutex);
	if (kfifo_avail(&service_fifo) == 0) {
		mutex_unlock(&service_mutex);
		return -ENOSPC;
	}
	kfifo_in(&service_fifo, msg, 1);
	mutex_unlock(&service_mutex);
	wake_up_interruptible(&service_wq);
	return 0;
}

int videogo_service_get(struct vgo_powerhal_msg *msg)
{
	int ret;

	wait_event_interruptible(service_wq, !kfifo_is_empty(&service_fifo));

	mutex_lock(&service_mutex);
	ret = kfifo_out(&service_fifo, msg, 1);
	mutex_unlock(&service_mutex);

	if (ret != 1) {
		mtk_vgo_err("kfifo_out is abnormal: %d", ret);
		return -EFAULT;
	}
	return 0;
}
