/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#ifndef __MTK_MESSAGE_QUEUE_H__
#define __MTK_MESSAGE_QUEUE_H__

#include <linux/list.h>
#include <linux/mutex.h>
#include <linux/atomic.h>
#include <linux/wait.h>

#include <drm/drm_drv.h>

#include <uapi/drm/mediatek_drm.h>

enum MQ_JOB_STATE {
	MQ_JOB_FREE = 0,
	MQ_JOB_DEQUEUED = 1,
	MQ_JOB_QUEUED = 2,
	MQ_JOB_ACUIRED = 3,
};

struct mtk_mq_job {
	// link to mq->list
	struct list_head list;
	// link to mq->queue or mq->pool
	struct list_head link;

	int32_t id;
	enum MQ_JOB_STATE state;
	struct mtk_msg msg;
	uint32_t timeout; // Unit: jiffies
	atomic_t is_rx_ret;
	wait_queue_head_t rx_ret;
};

struct mtk_mq {
	struct mutex lock;
	wait_queue_head_t wq;

	// list of all inserted jobs
	int32_t list_size;
	struct list_head list;

	// list of queued jobs
	int32_t queue_size;
	struct list_head queue;

	// list of free jobs
	int32_t pool_size;
	struct list_head pool;

	struct mtk_mq_job *prev_job;
};

struct mtk_mq *mtk_create_mq(void);
void dump_mq(struct mtk_mq *mq);

// Unit of timeout is jiffies.
//
// if timeout_jiffies == 0:
//   means tx do not wait rx response
// else
//   means tx will wait rx response until timeout
int32_t mtk_msg_tx(struct mtk_mq *mq, struct mtk_msg *in_msg,
	uint32_t timeout, unsigned int crtc_idx);
int32_t mtk_msg_rx(struct mtk_mq *mq, struct mtk_msg *out_msg,
	unsigned int crtc_idx);

// ioctl call from msg_rx looper
int32_t mtk_msg_queue_transfer_ioctl(struct drm_device *dev, void *data, struct drm_file *file_priv);

#endif //__MTK_MESSAGE_QUEUE_H__
