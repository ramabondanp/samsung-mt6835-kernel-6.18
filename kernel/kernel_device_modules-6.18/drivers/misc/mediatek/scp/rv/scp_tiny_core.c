// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2025 MediaTek Inc.
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/mutex.h>
#include <linux/wait.h>
#include <linux/sched.h>
#include <linux/atomic.h>
#include <linux/kthread.h>
#include <linux/timer.h>

#include "scp_tiny_core.h"

/* Include actual SCP IPI headers when integrating */
#include "scp_ipi.h"
#include "scp_helper.h"

/*
 * Shared Memory (Get from SCP reserved memory)
 */
static uint64_t scp_tiny_to_addr;
static uint64_t scp_tiny_to_size;
static uint64_t scp_tiny_from_addr;
static uint64_t scp_tiny_from_size;

/* IPI data buffers */
static uint32_t scp_tiny_ackdata[2];
static uint32_t scp_tiny_msgdata[2];

/* IPI receive thread */
static struct task_struct *scp_tiny_recv_task;

/*
 * Status
 */
static atomic_t scp_tiny_core_status = ATOMIC_INIT(SCP_TINY_CORE_UNINIT);

/*
 * Send mutex (protect shared memory)
 */
static DEFINE_MUTEX(scp_tiny_send_mutex);

/*
 * Kernel Callback Registry
 */
struct kernel_callback_entry {
	uint32_t msg_type;
	scp_tiny_kernel_cb callback;
	void *priv;
	char name[32];
	bool used;
};

static struct kernel_callback_entry kernel_callbacks[MAX_KERNEL_CALLBACKS];
static DEFINE_SPINLOCK(kernel_cb_lock);

/*
 * Userspace Endpoint Registry
 */
static struct scp_tiny_endpoint endpoints[MAX_USER_ENDPOINTS];
static DEFINE_MUTEX(endpoint_mutex);

/*
 * Kernel Callback Management
 */

int scp_tiny_register_kernel_callback(uint32_t msg_type,
				       scp_tiny_kernel_cb callback,
				       void *priv,
				       const char *name)
{
	int i, ret = -ENOMEM;
	unsigned long flags;
	int written;

	if (!callback)
		return -EINVAL;

	spin_lock_irqsave(&kernel_cb_lock, flags);

	/* Check if already registered */
	for (i = 0; i < MAX_KERNEL_CALLBACKS; i++) {
		if (kernel_callbacks[i].used &&
		    kernel_callbacks[i].msg_type == msg_type &&
		    kernel_callbacks[i].callback == callback) {
			pr_info("[TINY] Callback already registered for msg_type 0x%x\n",
				msg_type);
			ret = -EEXIST;
			goto out;
		}
	}

	/* Find free slot */
	for (i = 0; i < MAX_KERNEL_CALLBACKS; i++) {
		if (!kernel_callbacks[i].used) {
			kernel_callbacks[i].msg_type = msg_type;
			kernel_callbacks[i].callback = callback;
			kernel_callbacks[i].priv = priv;
			written = snprintf(kernel_callbacks[i].name,
				 sizeof(kernel_callbacks[i].name),
				 "%s", name ? name : "unknown");
			if (written < 0)
				pr_info("[TINY] registered failed (%d)\n", written);

			kernel_callbacks[i].used = true;
			pr_info("[TINY] Registered callback '%s' for msg_type 0x%x\n",
				kernel_callbacks[i].name, msg_type);
			ret = 0;
			break;
		}
	}

out:
	spin_unlock_irqrestore(&kernel_cb_lock, flags);

	if (ret == -ENOMEM)
		pr_err("[TINY] No free callback slot\n");

	return ret;
}
EXPORT_SYMBOL(scp_tiny_register_kernel_callback);

int scp_tiny_unregister_kernel_callback(uint32_t msg_type,
					 scp_tiny_kernel_cb callback)
{
	int i, found = 0;
	unsigned long flags;

	spin_lock_irqsave(&kernel_cb_lock, flags);

	for (i = 0; i < MAX_KERNEL_CALLBACKS; i++) {
		if (kernel_callbacks[i].used &&
		    kernel_callbacks[i].msg_type == msg_type &&
		    kernel_callbacks[i].callback == callback) {
			pr_info("[TINY] Unregistered callback '%s' for msg_type 0x%x\n",
				kernel_callbacks[i].name, msg_type);
			kernel_callbacks[i].used = false;
			found = 1;
			break;
		}
	}

	spin_unlock_irqrestore(&kernel_cb_lock, flags);

	return found ? 0 : -ENOENT;
}
EXPORT_SYMBOL(scp_tiny_unregister_kernel_callback);

/*
 * Endpoint Management
 */

/*
 * Construct endpoint_id:
 *   ┌──────────────┬─────────────┐
 *   │ Bits [31:8]  │ Bits [7:0]  │
 *   │ PID (24-bit) │ channel_id  │
 *   └──────────────┴─────────────┘
 *
 * - Bits [31:8]: From current->tgid (PID)
 * - Bits [7:0]:  Channel ID (0-255)
 */
uint32_t scp_tiny_alloc_endpoint(void)
{
	uint32_t endpoint_id = 0xFFFFFFFF;
	uint8_t channel_id = 0xFF;
	int i;

	mutex_lock(&endpoint_mutex);

	for (i = 0; i < MAX_USER_ENDPOINTS; i++) {
		if (!endpoints[i].used) {
			// Encode PID (tgid) to endpoint_id to enhance autorization
			channel_id = i;
			endpoint_id = ((current->tgid & 0xffffff) << 8) | ((channel_id & 0xff));

			endpoints[i].used = true;
			endpoints[i].endpoint_id = endpoint_id;
			endpoints[i].pid = current->tgid;
			endpoints[i].timeout_ms = 5000;  /* Default 5 second timeout */
			endpoints[i].msg_queue.head = 0;
			endpoints[i].msg_queue.tail = 0;
			endpoints[i].msg_queue.count = 0;
			init_waitqueue_head(&endpoints[i].wait_queue);
			mutex_init(&endpoints[i].lock);

			pr_info("[TINY] Allocated endpoint %u for PID %d\n",
				i, current->tgid);
			break;
		}
	}

	mutex_unlock(&endpoint_mutex);

	if (channel_id == 0xFF || endpoint_id == 0xFFFFFFFF)
		pr_err("[TINY] No free endpoint available\n");

	return endpoint_id;
}
EXPORT_SYMBOL(scp_tiny_alloc_endpoint);

void scp_tiny_free_endpoint(uint32_t endpoint_id)
{
	int i, idx;
	uint8_t channel_id = (endpoint_id & 0xFF);

	if (channel_id >= MAX_USER_ENDPOINTS)
		return;

	mutex_lock(&endpoint_mutex);

	if (endpoints[channel_id].used) {
		/* Free all pending messages */
		mutex_lock(&endpoints[channel_id].lock);
		for (i = 0; i < endpoints[channel_id].msg_queue.count; i++) {
			idx = (endpoints[channel_id].msg_queue.head + i) % 8;
			kfree(endpoints[channel_id].msg_queue.msgs[idx]);
		}
		mutex_unlock(&endpoints[channel_id].lock);

		endpoints[channel_id].used = false;
		pr_info("[TINY] Freed channel %u\n", channel_id);
	}

	mutex_unlock(&endpoint_mutex);
}
EXPORT_SYMBOL(scp_tiny_free_endpoint);

/*
 * Queue message to endpoint
 */
static int queue_msg_to_endpoint(uint32_t endpoint_id,
				  struct scp_tiny_payload *payload,
				  uint32_t size)
{
	struct scp_tiny_endpoint *ep;
	struct scp_tiny_payload *msg_copy;
	int ret = 0;

	uint8_t channel_id = (endpoint_id & 0xFF);

	if (channel_id >= MAX_USER_ENDPOINTS || !endpoints[channel_id].used)
		return -EINVAL;

	ep = &endpoints[channel_id];

	mutex_lock(&ep->lock);

	/* Re-check used under lock to close TOCTOU with scp_tiny_free_endpoint */
	if (!ep->used) {
		mutex_unlock(&ep->lock);
		return -EINVAL;
	}

	/* Check if queue is full */
	if (ep->msg_queue.count >= 8) {
		pr_info("[TINY] Endpoint %u queue full, dropping message\n",
			endpoint_id);
		ret = -ENOSPC;
		goto out;
	}

	/* Allocate and copy message */
	msg_copy = kmalloc(sizeof(*payload) + size, GFP_ATOMIC);
	if (!msg_copy) {
		ret = -ENOMEM;
		goto out;
	}

	memcpy(msg_copy, payload, sizeof(*payload) + size);

	/* Add to queue */
	ep->msg_queue.msgs[ep->msg_queue.tail] = msg_copy;
	ep->msg_queue.sizes[ep->msg_queue.tail] = size;
	ep->msg_queue.tail = (ep->msg_queue.tail + 1) % 8;
	ep->msg_queue.count++;

	/* Wake up waiting read() */
	wake_up_interruptible(&ep->wait_queue);

	pr_debug("[TINY] Queued message to endpoint %u (count=%u)\n",
		 endpoint_id, ep->msg_queue.count);

out:
	mutex_unlock(&ep->lock);
	return ret;
}

int scp_tiny_endpoint_wait_msg(uint32_t endpoint_id,
				struct scp_tiny_payload **msg,
				uint32_t *size,
				uint32_t timeout_ms)
{
	struct scp_tiny_endpoint *ep;
	int ret;
	uint8_t channel_id = (endpoint_id & 0xFF);

	if (channel_id >= MAX_USER_ENDPOINTS || !endpoints[channel_id].used)
		return -EINVAL;

	ep = &endpoints[channel_id];

	/* Wait for message */
	if (timeout_ms == 0) {
		/* Non-blocking */
		mutex_lock(&ep->lock);
		if (ep->msg_queue.count == 0) {
			mutex_unlock(&ep->lock);
			return -EAGAIN;
		}
	} else if (timeout_ms < 0xFFFFFFFF) {
		/* Blocking with timeout */
		ret = wait_event_interruptible_timeout(
			ep->wait_queue,
			ep->msg_queue.count > 0,
			msecs_to_jiffies(timeout_ms));
		if (ret == 0)
			return -ETIMEDOUT;
		if (ret < 0)
			return ret;

		mutex_lock(&ep->lock);
	} else {
		/* Infinite wait (0xFFFFFFFF) */
		ret = wait_event_interruptible(
			ep->wait_queue,
			ep->msg_queue.count > 0);
		if (ret < 0)
			return ret;

		mutex_lock(&ep->lock);
	}

	/* Dequeue message */
	*msg = ep->msg_queue.msgs[ep->msg_queue.head];
	*size = ep->msg_queue.sizes[ep->msg_queue.head];
	ep->msg_queue.head = (ep->msg_queue.head + 1) % 8;
	if (ep->msg_queue.count > 0)
		ep->msg_queue.count--;

	pr_debug("[TINY] Dequeued message from endpoint %u (count=%u, size=%u)\n",
		 endpoint_id, ep->msg_queue.count, *size);

	mutex_unlock(&ep->lock);

	return 0;
}
EXPORT_SYMBOL(scp_tiny_endpoint_wait_msg);

/*
 * Send Message to SCP (core implementation)
 */

int scp_tiny_send_msg(uint32_t endpoint_id, uint32_t msg_type,
		      const void *data, uint32_t size,
		      uint16_t flags, uint32_t msg_id)
{
	struct scp_tiny_ipi_msg ipi_msg;
	struct scp_tiny_payload *payload;
	int ret;

	if (!data || size == 0 ||
	    size > scp_tiny_to_size - sizeof(struct scp_tiny_payload)) {
		pr_err("[TINY] Invalid parameters: size=%u\n", size);
		return -EINVAL;
	}

	if (atomic_read(&scp_tiny_core_status) != SCP_TINY_CORE_START) {
		pr_err("[TINY] SCP not ready\n");
		return -ENODEV;
	}

	mutex_lock(&scp_tiny_send_mutex);

	/* Prepare payload in shared memory */
	payload = (struct scp_tiny_payload *)scp_tiny_to_addr;
	payload->msg_type = msg_type;
	payload->endpoint_id = endpoint_id;
	payload->flags = flags;
	payload->msg_id = msg_id;

	/* Copy data (kernel space to kernel space: use memcpy) */
	memcpy(payload->data, data, size);

	/* Prepare IPI message */
	ipi_msg.magic = SCP_TINY_MAGIC;
	ipi_msg.size = sizeof(*payload) + size;

	/* Send IPI with timeout (2s for up to 1MB shared memory) */
	ret = mtk_ipi_send_compl(&scp_ipidev,
				 IPI_OUT_HOST_SCP_TINY,
				 IPI_SEND_WAIT,
				 &ipi_msg,
				 PIN_OUT_SIZE_HOST_SCP_TINY,
				 2000);

	mutex_unlock(&scp_tiny_send_mutex);

	if (ret != IPI_ACTION_DONE) {
		pr_err("[TINY] IPI send failed: %d\n", ret);
		return -EIO;
	}

	pr_debug("[TINY] Sent endpoint=%u, msg_type=0x%x, size=%u\n",
		 endpoint_id, msg_type, size);

	return 0;
}
EXPORT_SYMBOL(scp_tiny_send_msg);

int scp_tiny_send_msg_from_kernel(uint32_t msg_type, const void *data,
				   uint32_t size)
{
	return scp_tiny_send_msg(SCP_TINY_ENDPOINT_KERNEL, msg_type,
				 data, size, 0, 0);
}
EXPORT_SYMBOL(scp_tiny_send_msg_from_kernel);

int scp_tiny_send_msg_from_endpoint(uint32_t endpoint_id, uint32_t msg_type,
				     const void *data, uint32_t size,
				     uint16_t flags, uint32_t msg_id)
{
	return scp_tiny_send_msg(endpoint_id, msg_type,
				 data, size, flags, msg_id);
}
EXPORT_SYMBOL(scp_tiny_send_msg_from_endpoint);

/*
 * IPI Receive Handler
 */

static int scp_tiny_ipi_recv_handler(unsigned int id, void *prdata,
				      void *data, unsigned int len)
{
	struct scp_tiny_ipi_msg *ipi_msg = (struct scp_tiny_ipi_msg *)data;
	struct scp_tiny_payload *payload;
	uint32_t data_size;
	int i, kernel_handled = 0;

	if (ipi_msg->magic != SCP_TINY_MAGIC) {
		pr_err("[TINY] Invalid magic: 0x%x\n", ipi_msg->magic);
		return -EINVAL;
	}

	if (ipi_msg->size < sizeof(struct scp_tiny_payload) ||
	    ipi_msg->size > scp_tiny_from_size) {
		pr_err("[TINY] Invalid IPI size: %u (from_buf_size=%llu)\n",
		       ipi_msg->size, scp_tiny_from_size);
		return -EINVAL;
	}

	payload = (struct scp_tiny_payload *)scp_tiny_from_addr;
	data_size = ipi_msg->size - sizeof(*payload);

	pr_debug("[TINY] Received: msg_type=0x%x, endpoint=%u, size=%u\n",
		 payload->msg_type, payload->endpoint_id, data_size);

	/*
	 * Priority 1: Dispatch to kernel callbacks (msg_type based)
	 * Copy matching callbacks under spinlock, then invoke outside lock
	 * to avoid deadlock and allow use in softirq/atomic context.
	 */
	{
		scp_tiny_kernel_cb cbs[MAX_KERNEL_CALLBACKS];
		void *privs[MAX_KERNEL_CALLBACKS];
		int cb_count = 0;
		unsigned long flags;

		spin_lock_irqsave(&kernel_cb_lock, flags);
		for (i = 0; i < MAX_KERNEL_CALLBACKS; i++) {
			if (kernel_callbacks[i].used &&
			    kernel_callbacks[i].msg_type == payload->msg_type) {
				cbs[cb_count] = kernel_callbacks[i].callback;
				privs[cb_count] = kernel_callbacks[i].priv;
				cb_count++;
			}
		}
		spin_unlock_irqrestore(&kernel_cb_lock, flags);

		for (i = 0; i < cb_count; i++) {
			pr_debug("[TINY] Calling kernel callback[%d]\n", i);
			cbs[i](payload->msg_type, payload->data,
			       data_size, privs[i]);
			kernel_handled++;
		}
	}

	uint8_t channel_id = (payload->endpoint_id & 0xFF);

	/* If handled by kernel and not broadcast, done */
	if (kernel_handled > 0 &&
	    payload->endpoint_id != SCP_TINY_ENDPOINT_BROADCAST) {
		pr_debug("[TINY] Handled by %d kernel callback(s)\n",
			 kernel_handled);
		return 0;
	}

	/*
	 * Priority 2: Dispatch to userspace endpoints
	 */
	if (channel_id < MAX_USER_ENDPOINTS) {
		/* Specific endpoint */
		pr_debug("[TINY] %s: wakeup endpoint: %u\n", __func__, payload->endpoint_id);
		queue_msg_to_endpoint(payload->endpoint_id, payload, data_size);
	} else if (payload->endpoint_id == SCP_TINY_ENDPOINT_BROADCAST) {
		/* Broadcast to all active endpoints */
		mutex_lock(&endpoint_mutex);
		pr_debug("[TINY] %s: broadcast endpoint:\n", __func__);
		for (i = 0; i < MAX_USER_ENDPOINTS; i++) {
			if (endpoints[i].used) {
				pr_debug("[TINY] broadcast to endpoint %u\n", i);
				queue_msg_to_endpoint(i, payload, data_size);
			}
		}
		mutex_unlock(&endpoint_mutex);
		pr_debug("[TINY] Broadcasted to all userspace endpoints\n");
	}

	return 0;
}

/*
 * IPI ACK Handler (for send)
 */

static int scp_tiny_ipi_ack_handler(unsigned int id, void *prdata,
				     void *data, unsigned int len)
{
	/* Nothing to do, just ACK */
	return 0;
}

/*
 * IPI Receive Thread
 * This thread continuously waits for IPI from SCP and replies to complete handshake
 */
static int scp_tiny_recv_thread(void *data)
{
	int ret;
	uint32_t reply_data[2] = {0, 0};

	pr_info("[TINY] Receive thread started\n");

	while (!kthread_should_stop()) {
		/* Wait for IPI from SCP and reply to complete handshake */
		ret = mtk_ipi_recv_reply(&scp_ipidev,
					 IPI_IN_SCP_HOST_TINY,
					 &reply_data[0],
					 PIN_IN_SIZE_SCP_HOST_TINY);

		if (ret != IPI_ACTION_DONE) {
			if (ret != -EINTR)
				pr_err("[TINY] IPI recv_reply failed: %d\n", ret);
		}
	}

	pr_info("[TINY] Receive thread stopped\n");
	return 0;
}

/*
 * Status Management
 */

int scp_tiny_core_get_status(void)
{
	return atomic_read(&scp_tiny_core_status);
}
EXPORT_SYMBOL(scp_tiny_core_get_status);

uint64_t scp_tiny_get_send_buf_size(void)
{
	return scp_tiny_to_size;
}
EXPORT_SYMBOL(scp_tiny_get_send_buf_size);

/*
 * Initialization and Cleanup
 */

int scp_tiny_core_init(void)
{
	int ret;
	int i;

	pr_info("[TINY] Core layer initializing...\n");

	/* Initialize callback registry */
	for (i = 0; i < MAX_KERNEL_CALLBACKS; i++)
		kernel_callbacks[i].used = false;

	/* Initialize endpoint registry */
	for (i = 0; i < MAX_USER_ENDPOINTS; i++)
		endpoints[i].used = false;

	/* Get shared memory from SCP reserved memory */
	scp_tiny_to_addr = (uint64_t)scp_get_reserve_mem_virt(SCP_TINY_TO_MEM_ID);
	scp_tiny_from_addr = (uint64_t)scp_get_reserve_mem_virt(SCP_TINY_FROM_MEM_ID);
	if (!scp_tiny_to_addr || !scp_tiny_from_addr) {
		pr_err("[TINY] Failed to allocate shared memory\n");
		ret = -ENOMEM;
		goto err_mem;
	}
	scp_tiny_to_size = (uint64_t)scp_get_reserve_mem_size(SCP_TINY_TO_MEM_ID);
	scp_tiny_from_size = (uint64_t)scp_get_reserve_mem_size(SCP_TINY_FROM_MEM_ID);

	/* Register IPI handlers */
	/* Register OUT IPI handler for receiving ACK from SCP */
	ret = mtk_ipi_register(&scp_ipidev, IPI_OUT_HOST_SCP_TINY,
			       NULL, scp_tiny_ipi_ack_handler,
			       &scp_tiny_ackdata);
	if (ret) {
		pr_err("[TINY] Failed to register OUT IPI (ACK): %d\n", ret);
		goto err_ipi;
	}

	/* Register IN IPI handler for receiving messages from SCP */
	ret = mtk_ipi_register(&scp_ipidev, IPI_IN_SCP_HOST_TINY,
			       scp_tiny_ipi_recv_handler, NULL,
			       &scp_tiny_msgdata);
	if (ret) {
		pr_err("[TINY] Failed to register IN IPI: %d\n", ret);
		goto err_ipi;
	}

	/* Create IPI receive thread to handle IPI handshake */
	scp_tiny_recv_task = kthread_run(scp_tiny_recv_thread, NULL,
					 "scp_tiny_recv");
	if (IS_ERR(scp_tiny_recv_task)) {
		ret = PTR_ERR(scp_tiny_recv_task);
		pr_err("[TINY] Failed to create receive thread: %d\n", ret);
		scp_tiny_recv_task = NULL;
		goto err_thread;
	}

	atomic_set(&scp_tiny_core_status, SCP_TINY_CORE_START);

	pr_info("[TINY] Core layer initialized successfully\n");
	return 0;

err_thread:
	mtk_ipi_unregister(&scp_ipidev, IPI_IN_SCP_HOST_TINY);
	mtk_ipi_unregister(&scp_ipidev, IPI_OUT_HOST_SCP_TINY);

err_ipi:
err_mem:
	return ret;
}

void scp_tiny_core_exit(void)
{
	int i;

	pr_info("[TINY] Core layer cleanup...\n");

	atomic_set(&scp_tiny_core_status, SCP_TINY_CORE_STOP);

	/* Stop IPI receive thread */
	if (scp_tiny_recv_task) {
		kthread_stop(scp_tiny_recv_task);
		scp_tiny_recv_task = NULL;
	}

	/* Free all endpoints */
	for (i = 0; i < MAX_USER_ENDPOINTS; i++)
		scp_tiny_free_endpoint(i);

	pr_info("[TINY] Core layer cleanup done\n");
}
