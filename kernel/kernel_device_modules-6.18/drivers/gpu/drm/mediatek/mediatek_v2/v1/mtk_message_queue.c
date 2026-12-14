// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#include <linux/err.h>

#define THIS_FILE_PHASE_OUT_MTKFB
#define __INCLUDE_MTK_LOG_H_FROM_C_FILE__
#include "mtk_log.h"
#undef __INCLUDE_MTK_LOG_H_FROM_C_FILE__
#include "mtk_drm_mmp.h"
#include "mtk_drm_drv.h"

#include "mtk_message_queue.h"

enum MQ_ACTION {
	MQ_INSERT = 0,
	MQ_DEQUEUE = 1,
	MQ_QUEUE = 2,
	MQ_ACUIRE = 3,
	MQ_RELEASE = 4,
};

static struct mtk_mq_job *mtk_mq_insert_locked(struct mtk_mq *mq,
	unsigned int crtc_idx)
{
	struct mtk_mq_job *job = kzalloc(sizeof(struct mtk_mq_job), GFP_KERNEL);

	if (IS_ERR_OR_NULL(job)) {
		DDPPR_ERR("%s: get alloc job failed\n", __func__);
		return NULL;
	}

	INIT_LIST_HEAD(&job->list);
	list_add_tail(&job->list, &mq->list);
	job->id = mq->list_size;
	mq->list_size++;
	drm_msg_queue_trace_tag_value_state_byid("mq_list_size", mq->list_size, crtc_idx);
	MSG_QUEUE_MMP_MARK(crtc_idx, mq, MQ_INSERT, mq->list_size);
	INIT_LIST_HEAD(&job->link);
	init_waitqueue_head(&job->rx_ret);
	return job;
}

static struct mtk_mq_job *mtk_mq_dequeue_locked(struct mtk_mq *mq,
	unsigned int crtc_idx)
{
	struct mtk_mq_job *job;

	if (!list_empty(&mq->pool)) {
		job = list_first_entry(&mq->pool, struct mtk_mq_job, link);
		list_del_init(&job->link);
		mq->pool_size--;
		drm_msg_queue_trace_tag_value_state_byid("mq_pool_size", mq->pool_size, crtc_idx);
		MSG_QUEUE_MMP_MARK(crtc_idx, mq, MQ_DEQUEUE, mq->pool_size);
	} else {
		job = mtk_mq_insert_locked(mq, crtc_idx);
		if (!job) {
			DDPPR_ERR("%s: get mtk_mq_insert_locked failed\n", __func__);
			return NULL;
		}
	}
	job->state = MQ_JOB_DEQUEUED;
	return job;
}

static void mtk_mq_queue_locked(struct mtk_mq *mq, struct mtk_mq_job *job,
	unsigned int crtc_idx)
{
	list_add_tail(&job->link, &mq->queue);
	mq->queue_size++;
	drm_msg_queue_trace_tag_value_state_byid("mq_queue_size", mq->queue_size, crtc_idx);
	MSG_QUEUE_MMP_MARK(crtc_idx, mq, MQ_QUEUE, mq->queue_size);
	job->state = MQ_JOB_QUEUED;
}

static struct mtk_mq_job *mtk_mq_acquire_locked(struct mtk_mq *mq,
	unsigned int crtc_idx)
{
	struct mtk_mq_job *job;

	if (list_empty(&mq->queue)) {
		DDPPR_ERR("%s: get mq->queue failed\n", __func__);
		return NULL;
	}

	job = list_first_entry(&mq->queue, struct mtk_mq_job, link);
	list_del_init(&job->link);
	mq->queue_size--;
	drm_msg_queue_trace_tag_value_state_byid("mq_queue_size", mq->queue_size, crtc_idx);
	MSG_QUEUE_MMP_MARK(crtc_idx, mq, MQ_ACUIRE, mq->queue_size);
	job->state = MQ_JOB_ACUIRED;
	return job;
}

static void mtk_mq_release_locked(struct mtk_mq *mq, struct mtk_mq_job *job,
	unsigned int crtc_idx)
{
	list_add_tail(&job->link, &mq->pool);
	mq->pool_size++;
	drm_msg_queue_trace_tag_value_state_byid("mq_pool_size", mq->pool_size, crtc_idx);
	MSG_QUEUE_MMP_MARK(crtc_idx, mq, MQ_RELEASE, mq->pool_size);

	job->state = MQ_JOB_FREE;
	job->msg.drv_msg_type = MTK_DRV_MSG_NONE;
	job->timeout = 0;
}

struct mtk_mq *mtk_create_mq(void)
{
	struct mtk_mq *mq;

	mq = kzalloc(sizeof(struct mtk_mq), GFP_KERNEL);
	if (!mq) {
		DDPPR_ERR("%s: alloc mq failed\n", __func__);
		return NULL;
	}

	mutex_init(&mq->lock);
	init_waitqueue_head(&mq->wq);
	INIT_LIST_HEAD(&mq->list);
	INIT_LIST_HEAD(&mq->queue);
	INIT_LIST_HEAD(&mq->pool);

	return mq;
}

void dump_mq(struct mtk_mq *mq)
{
	struct mtk_mq_job *job;

	if (!mq) {
		DDPPR_ERR("%s: get mq failed\n", __func__);
		return;
	}

	mutex_lock(&mq->lock);

	DDPMSG("[MQ] mq_list_size: %d\n", mq->list_size);
	DDPMSG("[MQ] mq_queue_size: %d\n", mq->queue_size);
	DDPMSG("[MQ] mq_pool_size: %d\n", mq->pool_size);

	if (!list_empty(&mq->list)) {
		DDPMSG("[MQ] mq->list:\n");
		list_for_each_entry(job, &mq->list, list) {
			DDPMSG("[MQ]   job(id:%d, state:%u, msg_type:%u, timeout:%u)\n",
				job->id, job->state, job->msg.drv_msg_type, job->timeout);
		}
	}

	if (!list_empty(&mq->queue)) {
		DDPMSG("[MQ] mq->queue:\n");
		list_for_each_entry(job, &mq->queue, link) {
			DDPMSG("[MQ]   job(id:%d, state:%u, msg_type:%u, timeout:%u)\n",
				job->id, job->state, job->msg.drv_msg_type, job->timeout);
		}
	}

	if (!list_empty(&mq->pool)) {
		DDPMSG("[MQ] mq->pool:\n");
		list_for_each_entry(job, &mq->pool, link) {
			DDPMSG("[MQ]   job(id:%d, state:%u, msg_type:%u, timeout:%u)\n",
				job->id, job->state, job->msg.drv_msg_type, job->timeout);
		}
	}

	mutex_unlock(&mq->lock);
}

int32_t mtk_msg_tx(struct mtk_mq *mq, struct mtk_msg *in_msg,
	uint32_t timeout, unsigned int crtc_idx)
{
	int ret = 0;
	struct mtk_mq_job *job;

	if (!mq) {
		DDPPR_ERR("%s: get mq failed\n", __func__);
		return -EFAULT;
	}

	if (!in_msg) {
		DDPPR_ERR("%s: get in_msg failed\n", __func__);
		return -EFAULT;
	}

	mutex_lock(&mq->lock);

	// dequeue job
	job = mtk_mq_dequeue_locked(mq, crtc_idx);
	if (!job) {
		DDPPR_ERR("%s: get job failed\n", __func__);
		mutex_unlock(&mq->lock);
		return -EFAULT;
	}

	// fill job data
	memcpy(&job->msg, in_msg, sizeof(struct mtk_msg));
	if (timeout > msecs_to_jiffies(1000))
		job->timeout = msecs_to_jiffies(1000);
	else
		job->timeout = timeout;

	if (job->timeout > 0)
		atomic_set(&job->is_rx_ret, 0);

	mtk_drm_trace_begin("msg_tx %d %u %u", job->id, job->msg.drv_msg_type, job->timeout);
	DDPINFO("[MQ] msg_tx %d %u %u\n", job->id, job->msg.drv_msg_type, job->timeout);
	MSG_QUEUE_MMP_EVENT_START(crtc_idx, msg_tx, job->id, job->msg.drv_msg_type);

	// queue job
	mtk_mq_queue_locked(mq, job, crtc_idx);

	mutex_unlock(&mq->lock);

	// wake up msg_rx
	wake_up_interruptible(&mq->wq);

	// wait msg_rx response
	if (job->timeout > 0) {
		mtk_drm_trace_begin("wait msg_rx");
		ret = wait_event_interruptible_timeout(
			job->rx_ret, atomic_read(&job->is_rx_ret), job->timeout);
		mtk_drm_trace_end();
	}

	mtk_drm_trace_end();
	MSG_QUEUE_MMP_EVENT_END(crtc_idx, msg_tx, job->timeout, 0);

	return ret;
}

int32_t mtk_msg_rx(struct mtk_mq *mq, struct mtk_msg *out_msg,
	unsigned int crtc_idx)
{
	int ret = 0;
	struct mtk_mq_job *job;

	if (!mq) {
		DDPPR_ERR("%s: get mq failed\n", __func__);
		return -EFAULT;
	}

	if (!out_msg) {
		DDPPR_ERR("%s: get out_msg failed\n", __func__);
		return -EFAULT;
	}

	// if msg_rx looper call next mtk_msg_rx, means previous job is done
	mutex_lock(&mq->lock);

	job = mq->prev_job;
	if (job != NULL && job->timeout > 0) {
		mtk_drm_trace_begin("msg_rx_ret %d %u %u", job->id, job->msg.drv_msg_type, job->timeout);
		DDPINFO("[MQ] msg_rx_ret %d %u %u\n", job->id, job->msg.drv_msg_type, job->timeout);
		MSG_QUEUE_MMP_EVENT_START(crtc_idx, msg_rx_ret, job->id, job->msg.drv_msg_type);
		atomic_set(&job->is_rx_ret, 1);
		wake_up_interruptible(&job->rx_ret);
		// release job after rx response if need
		mtk_mq_release_locked(mq, job, crtc_idx);
		mtk_drm_trace_end();
		MSG_QUEUE_MMP_EVENT_END(crtc_idx, msg_rx_ret, job->timeout, 0);
	}
	job = NULL;
	mq->prev_job = NULL;

	mutex_unlock(&mq->lock);

	// wait for msg_tx
	ret = wait_event_interruptible(mq->wq, !list_empty(&mq->queue));

	if (ret >= 0) {
		mutex_lock(&mq->lock);

		job = mtk_mq_acquire_locked(mq, crtc_idx);
		if (!job) {
			DDPPR_ERR("%s: get mtk_mq_acquire_locked failed\n", __func__);
			out_msg->drv_msg_type = MTK_DRV_MSG_NONE;
			mutex_unlock(&mq->lock);
			return 0;
		}

		mtk_drm_trace_begin("msg_rx %d %u %u", job->id, job->msg.drv_msg_type, job->timeout);
		DDPINFO("[MQ] msg_rx %d %u %u\n", job->id, job->msg.drv_msg_type, job->timeout);
		MSG_QUEUE_MMP_EVENT_START(crtc_idx, msg_rx, job->id, job->msg.drv_msg_type);

		// return msg
		memcpy(out_msg, &job->msg, sizeof(struct mtk_msg));

		// release job immediately when no need rx response
		if (job->timeout == 0)
			mtk_mq_release_locked(mq, job, crtc_idx);

		mq->prev_job = job;

		mtk_drm_trace_end();
		MSG_QUEUE_MMP_EVENT_END(crtc_idx, msg_rx, job->timeout, 0);

		mutex_unlock(&mq->lock);
	} else {
		out_msg->drv_msg_type = MTK_DRV_MSG_NONE;
		DDPMSG("[MQ] msg_rx interrupted unexpected\n");
		return 0;
	}

	return 0;
}

int32_t mtk_msg_queue_transfer_ioctl(struct drm_device *dev, void *data, struct drm_file *file_priv)
{
	struct mtk_drm_private *priv = NULL;
	struct drm_crtc *crtc = NULL;
	struct mtk_drm_crtc *mtk_crtc = NULL;
	struct mtk_mq *mq = NULL;
	struct mtk_msg *msg = NULL;
	unsigned int crtc_idx = 0;

	if (!dev) {
		DDPPR_ERR("%s: get dev failed\n", __func__);
		return -EFAULT;
	}

	priv = dev->dev_private;
	if (!priv) {
		DDPPR_ERR("%s: get priv failed\n", __func__);
		return -EFAULT;
	}

	if (!mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_MSG_QUEUE)) {
		DDPDBG("%s: not support message queue\n", __func__);
		return 0;
	}

	if (!mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_MSG_QUEUE)) {
		DDPDBG("%s: not support message queue\n", __func__);
		return 0;
	}

	if (!data) {
		DDPPR_ERR("%s: get data failed\n", __func__);
		return -EFAULT;
	}
	msg = data;

	crtc = drm_crtc_find(dev, file_priv, msg->crtc_id);
	if (!crtc) {
		DDPPR_ERR("%s: get drm_crtc %d failed\n", __func__, msg->crtc_id);
		return -ENOENT;
	}

	crtc_idx = drm_crtc_index(crtc);
	mtk_crtc = to_mtk_crtc(crtc);
	if (!mtk_crtc) {
		DDPPR_ERR("%s: get mtk_drm_crtc %d failed\n", __func__, msg->crtc_id);
		return -ENOENT;
	}

	mq = mtk_crtc->msg_queue;
	if (!mq) {
		DDPPR_ERR("%s: get mq failed\n", __func__);
		return -EFAULT;
	}

	if (msg->hwc_msg_type == MTK_HWC_MSG_WAIT_ACK)
		return mtk_msg_rx(mq, msg, crtc_idx);
	else if (msg->hwc_msg_type == MTK_HWC_MSG_ABORT_WAIT_ACK)
		return mtk_msg_tx(mq, msg, 0, crtc_idx);

	DDPPR_ERR("%s: hwc msg type %d error\n", __func__, msg->hwc_msg_type);
	return -EFAULT;
}
