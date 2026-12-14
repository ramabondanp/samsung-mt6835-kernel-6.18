// SPDX-License-Identifier: GPL-2.0
/*
 *  vow_scp.c  --  VoW SCP
 *
 *  Copyright (c) 2020 MediaTek Inc.
 *  Author: Michael HSiao <michael.hsiao@mediatek.com>
 */

/*****************************************************************************
 * Header Files
 *****************************************************************************/
#include <linux/delay.h>
#include "vow_scp.h"
#include "vow.h"
#include "vow_assert.h"
#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCP_SUPPORT)
#include "scp.h"
#endif

#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCP_SUPPORT)
static int vow_ipi_recv_handler(unsigned int id,
				void *prdata,
				void *data,
				unsigned int len);
static int vow_ipi_ack_handler(unsigned int id,
			       void *prdata,
			       void *data,
			       unsigned int len);
#endif

/* Thread-safe IPI ACK context */
static struct vow_ipi_ack_context g_vow_ipi_ack_ctx;
static DEFINE_SPINLOCK(vow_ipi_ack_lock);  /* Protects g_vow_ipi_ack_ctx */
static DEFINE_MUTEX(vow_ipi_send_mutex);

struct vow_ipi_receive_info vow_ipi_receive;
struct vow_ipi_ack_info vow_ipi_send_ack;
void (*ipi_rx_handle)(unsigned int a, void *b);
bool (*ipi_tx_ack_handle)(unsigned int a, unsigned int b);

/*****************************************************************************
 * Function
 ****************************************************************************/
unsigned int vow_check_scp_status(void)
{
#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCP_SUPPORT)
	return is_scp_ready(SCP_A_ID);
#else
	return 0;
#endif
}

void vow_ipi_register(void (*ipi_rx_call)(unsigned int, void *),
		      bool (*ipi_tx_ack_call)(unsigned int, unsigned int))
{
#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCP_SUPPORT)
	mtk_ipi_register(&scp_ipidev, IPI_IN_AUDIO_VOW_1,
			(void *)vow_ipi_recv_handler, NULL,
			 &vow_ipi_receive);
	mtk_ipi_register(&scp_ipidev, IPI_IN_AUDIO_VOW_ACK_1,
			(void *)vow_ipi_ack_handler, NULL,
			 &vow_ipi_send_ack);
#endif
	ipi_rx_handle = ipi_rx_call;
	ipi_tx_ack_handle = ipi_tx_ack_call;

	/* Initialize ACK context */
	init_completion(&g_vow_ipi_ack_ctx.ack_comp);
	g_vow_ipi_ack_ctx.ack_msg_id = 0xFF;
	g_vow_ipi_ack_ctx.ack_data = 0;
	g_vow_ipi_ack_ctx.ack_received = false;
}

#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCP_SUPPORT)
static int vow_ipi_recv_handler(unsigned int id,
				void *prdata,
				void *data,
				unsigned int len)
{
	struct vow_ipi_receive_info *ipi_info =
		(struct vow_ipi_receive_info *)data;

	/* check magic num */
	if (ipi_info->param2 != VOW_IPI_MAGIC_NUM)
		return 0;

	ipi_rx_handle(ipi_info->msg_id, (void *)ipi_info->msg_data);
	return 0;
}

static int vow_ipi_ack_handler(unsigned int id,
			       void *prdata,
			       void *data,
			       unsigned int len)
{
	struct vow_ipi_ack_info *ipi_info =
		(struct vow_ipi_ack_info *)data;
	unsigned long flags;
	bool ack_received_local;

	/* check magic num */
	if (ipi_info->param2 != VOW_IPI_MAGIC_NUM)
		return 0;

	ipi_tx_ack_handle(ipi_info->msg_id, ipi_info->msg_data);

	/* Update ACK context and wake up waiting thread */
	spin_lock_irqsave(&vow_ipi_ack_lock, flags);
	g_vow_ipi_ack_ctx.ack_msg_id = ipi_info->msg_id;
	g_vow_ipi_ack_ctx.ack_data = ipi_info->msg_data;
	g_vow_ipi_ack_ctx.ack_received = (ipi_info->msg_need_ack == VOW_IPI_ACK_BACK);
	ack_received_local = g_vow_ipi_ack_ctx.ack_received;
	spin_unlock_irqrestore(&vow_ipi_ack_lock, flags);

	if (ack_received_local) {
		/*VOWDRV_DEBUG("%s(), ACK received: msg_id=%d, data=0x%x\n",*/
		/*	     __func__, ipi_info->msg_id, ipi_info->msg_data);*/
		complete(&g_vow_ipi_ack_ctx.ack_comp);
	}

	return 0;
}
#endif

int vow_ipi_send(unsigned int msg_id,
		  unsigned int payload_len,
		  unsigned int *payload,
		  unsigned int need_ack)
{
#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCP_SUPPORT)
	int ret = IPI_SCP_SEND_FAIL;
	int ipi_result = -1;
	unsigned int retry_time = VOW_IPI_SEND_CNT_TIMEOUT;
	unsigned int retry_cnt = 0;
	unsigned int msg_need_ack = 0;
	unsigned int resend_cnt = 0;
	unsigned long timeout_jiffies;
	unsigned long ret_wait;
	unsigned long flags;
	unsigned int ack_msg_id_local;
	bool ack_received_local;
	struct vow_ipi_send_info ipi_data;

	if (!vow_check_scp_status()) {
		VOWDRV_DEBUG("SCP is off, bypass send ipi id(%d)\n", msg_id);
		return IPI_SCP_DIE;
	}
	if (vow_service_GetScpRecoverStatus() == true) {
		VOWDRV_DEBUG("scp is recovering, then break, ipi id(%d)\n", msg_id);
		return IPI_SCP_RECOVERING;
	}

	/* Acquire mutex for thread-safe IPI sending */
	mutex_lock(&vow_ipi_send_mutex);

	/* clear send buffer */
	memset(&ipi_data.payload[0], 0,
		sizeof(unsigned int) * VOW_IPI_SEND_BUFFER_LENGTH);

	resend_cnt = 0;
	msg_need_ack = need_ack;
	ipi_data.msg_id = msg_id;
	ipi_data.msg_need_ack = msg_need_ack;
	ipi_data.param1 = 0;
	ipi_data.param2 = VOW_IPI_MAGIC_NUM;
	ipi_data.msg_length = payload_len;
	if (payload > 0) {
		/* have payload */
		memcpy(&ipi_data.payload[0], payload,
		       sizeof(unsigned int) * payload_len);
	}

RESEND_IPI:
	if (resend_cnt == VOW_IPI_RESEND_TIMES) {
		VOWDRV_DEBUG("%s(), resend over time, drop ipi id:%d\n",
			__func__, msg_id);
		mutex_unlock(&vow_ipi_send_mutex);
		return IPI_SCP_SEND_FAIL;
	}
	/* Reinitialize completion for ACK waiting */
	spin_lock_irqsave(&vow_ipi_ack_lock, flags);
	reinit_completion(&g_vow_ipi_ack_ctx.ack_comp);
	g_vow_ipi_ack_ctx.ack_msg_id = 0xFF;
	g_vow_ipi_ack_ctx.ack_data = 0;
	g_vow_ipi_ack_ctx.ack_received = false;
	spin_unlock_irqrestore(&vow_ipi_ack_lock, flags);

	for (retry_cnt = 0; retry_cnt <= retry_time; retry_cnt++) {
		if (!vow_check_scp_status()) {
			VOWDRV_DEBUG("SCP is off, bypass send ipi id(%d)\n", msg_id);
			mutex_unlock(&vow_ipi_send_mutex);
			return IPI_SCP_DIE;
		}
		ipi_result = mtk_ipi_send(&scp_ipidev,
					  IPI_OUT_AUDIO_VOW_1,
					  0,
					  &ipi_data,
					  PIN_OUT_SIZE_AUDIO_VOW_1,
					  0);
		if (ipi_result == IPI_ACTION_DONE) {
			if (retry_cnt != 0) {
				VOWDRV_DEBUG("%s(), ipi_id(%d) succeed after retry cnt =%d\n",
						 __func__,
						 msg_id,
						 retry_cnt);
			}
			break;
		} else {
			if (retry_cnt == retry_time) { // already retry max times
				VOWDRV_DEBUG("%s() ERROR, ipi_id(%d) Fail %d after retry cnt =%d\n",
						 __func__,
						 msg_id,
						 ipi_result,
						 retry_cnt);
			}
		}
		if (vow_service_GetScpRecoverStatus() == true) {
			VOWDRV_DEBUG("scp is recovering, then break, ipi id(%d)\n", msg_id);
			ret = IPI_SCP_RECOVERING;
			break;
		}
		msleep(VOW_WAITCHECK_INTERVAL_MS);
	}

	if (ipi_result == IPI_ACTION_DONE) {
		if (need_ack == VOW_IPI_NEED_ACK) {
			/* Wait for ACK using completion with timeout */
			timeout_jiffies = msecs_to_jiffies(VOW_IPI_WAIT_ACK_TIMEOUT_MS);

			ret_wait = wait_for_completion_timeout(&g_vow_ipi_ack_ctx.ack_comp,
							       timeout_jiffies);
			if (ret_wait == 0) {
				/* Timeout - no ACK received */
				VOWDRV_DEBUG("%s(), no ack, timeout after %dms (msg_id=%d, resend=%d/%d)\n",
					     __func__, VOW_IPI_WAIT_ACK_TIMEOUT_MS,
					     msg_id, resend_cnt, VOW_IPI_RESEND_TIMES);
				resend_cnt++;
				goto RESEND_IPI;
			}

			/* Read ACK context with proper synchronization */
			spin_lock_irqsave(&vow_ipi_ack_lock, flags);
			ack_msg_id_local = g_vow_ipi_ack_ctx.ack_msg_id;
			ack_received_local = g_vow_ipi_ack_ctx.ack_received;
			spin_unlock_irqrestore(&vow_ipi_ack_lock, flags);

			/* Validate ACK */
			if (!ack_received_local || ack_msg_id_local != msg_id) {
				VOWDRV_DEBUG("%s(), ack failed: exp_id=%d, got_id=%d, ack=%d, resend=%d/%d\n",
					     __func__, msg_id, ack_msg_id_local,
					     ack_received_local, resend_cnt,
					     VOW_IPI_RESEND_TIMES);
				resend_cnt++;
				goto RESEND_IPI;
			}
		}
		VOWDRV_DEBUG("%s(), ipi_id(%d) pass\n", __func__, msg_id);
		ret = IPI_SCP_SEND_PASS;
	} else {
		// IPI fail log
		VOWDRV_DEBUG("%s(), ipi_id(%d) fail, ipi_res=%d, res=%d\n",
			     __func__, msg_id, ipi_result, ret);
	}

	mutex_unlock(&vow_ipi_send_mutex);
	return ret;
#else
	(void) msg_id;
	(void) payload_len;
	(void) payload;
	(void) need_ack;
	VOWDRV_DEBUG("%s(), vow: SCP no support\n\r", __func__);
	return IPI_SCP_NO_SUPPORT;
#endif
}
EXPORT_SYMBOL_GPL(vow_ipi_send);

