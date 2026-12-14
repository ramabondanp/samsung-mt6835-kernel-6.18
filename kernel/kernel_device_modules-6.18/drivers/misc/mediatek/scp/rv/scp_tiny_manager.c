// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2025 MediaTek Inc.
 */

#include <linux/module.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/uaccess.h>
#include <linux/slab.h>
#include <linux/mutex.h>

#include "scp_tiny_core.h"
#include "scp_tiny_manager.h"
#include "scp_helper.h"
#include "scp_reservedmem_define.h"

/* for tiny manager check scp status */
static atomic_t scp_tiny_manager_stat = ATOMIC_INIT(SCP_TINY_MANAGER_UNINIT);

/* Cached DRAM region info for model I/O (initialized once at init) */
static phys_addr_t g_npmicro_dram_phys;
static phys_addr_t g_npmicro_dram_virt;
static phys_addr_t g_npmicro_dram_size;

#define AUTH_TABLE_ENTRY_NUM    (128)
#define AUTH_TABLE_SIZE         (AUTH_TABLE_ENTRY_NUM * sizeof(struct auth_table_entry))

struct auth_table_hdr {
	uint32_t timestamp;
	uint32_t table_addr;
};

struct auth_table_entry {
	uint8_t idx;
	uint8_t is_valid;
	uint8_t reserved[2];
	uint32_t endpoint_id;
	int32_t fd;
	uint32_t offset;
	uint32_t size;
};

static struct auth_table_hdr *auth_table_hdr;
static struct auth_table_entry *auth_table;
static uint32_t auth_table_timestamp_last;

static struct auth_table_entry *get_auth_table(void)
{
	if (auth_table_timestamp_last == 0) {
		auth_table_timestamp_last = auth_table_hdr->timestamp;
	} else if (auth_table_timestamp_last < auth_table_hdr->timestamp) {
		pr_info("[enpu-auth] SCP auth table update, timestamp:%u\n", auth_table_hdr->timestamp);
		auth_table_timestamp_last = auth_table_hdr->timestamp;
	} else {
	}

	uint32_t table_phys = auth_table_hdr->table_addr;
	int32_t offset = table_phys - (u32)g_npmicro_dram_phys;

	if (offset < 0) {
		pr_err("[enpu-auth] Error: Invalid table address: %x\n", table_phys);
		return NULL;
	}
	return (struct auth_table_entry *)(g_npmicro_dram_virt + offset);
}

static struct auth_table_entry *query_entry_from_fd(int32_t fd)
{
	uint8_t idx = (((fd >> 24) & 0x1) << 6) | (fd & 0x3f);

	auth_table = get_auth_table();
	if (!auth_table) {
		pr_err("[enpu-auth] Error: failed to get auth table\n");
		return NULL;
	}

	if (auth_table[idx].is_valid != 1) {
		pr_err("[enpu-auth] Error: entry idx: %x for fd: %x is not valid\n", idx, fd);
		return NULL;
	}

	return &auth_table[idx];
}

__maybe_unused
static void dump_auth_table(void)
{
	auth_table = get_auth_table();
	if (!auth_table) {
		pr_err("[enpu-auth] Error: failed to get auth table\n");
		return;
	}

	pr_info("=======================================================================================\n");
	pr_info("| Idx  | Valid |  Endpoint ID  |     FD     |   Offset   |    Size    |\n");
	pr_info("=======================================================================================\n");
	for (int i=0 ; i<AUTH_TABLE_ENTRY_NUM; i++) {
		if (auth_table[i].is_valid) {
			pr_info("| %-4u | %-5u | 0x%010x | 0x%08x | 0x%08x | %-10u |\n",
				auth_table[i].idx,
				auth_table[i].is_valid,
				auth_table[i].endpoint_id,
				auth_table[i].fd,
				auth_table[i].offset,
				auth_table[i].size);
		}
	}
	pr_info("=======================================================================================\n");
}

/* Per-file private data */
struct tiny_file_priv {
	uint32_t endpoint_id;
	uint32_t subscribed_events[8];
	uint32_t event_count;
	bool subscribed;
};

/*
 * File Operations
 */

static int scp_tiny_manager_open(struct inode *inode, struct file *filp)
{
	struct tiny_file_priv *priv;
	uint32_t endpoint_id;

	/* Allocate endpoint */
	endpoint_id = scp_tiny_alloc_endpoint();
	if (endpoint_id == 0xFFFFFFFF) {
		pr_err("[TINY] Failed to allocate endpoint\n");
		return -ENOMEM;
	}

	/* Allocate private data */
	priv = kzalloc(sizeof(*priv), GFP_KERNEL);
	if (!priv) {
		scp_tiny_free_endpoint(endpoint_id);
		return -ENOMEM;
	}

	priv->endpoint_id = endpoint_id;
	priv->subscribed = false;
	priv->event_count = 0;

	filp->private_data = priv;

	pr_info("[TINY] open: allocated endpoint %u for PID %d\n",
		endpoint_id, current->tgid);

	return 0;
}

static int scp_tiny_manager_release(struct inode *inode, struct file *filp)
{
	struct tiny_file_priv *priv = filp->private_data;
	uint32_t endpoint_id = 0xFFFFFFFF;

	if (priv) {
		endpoint_id = priv->endpoint_id;

		/* Send unsubscribe if subscribed */
		if (priv->subscribed) {

			/* Send to SCP (best effort) */
			scp_tiny_send_msg_from_kernel(MSG_TYPE_UNSUBSCRIBE,
							  &endpoint_id, sizeof(endpoint_id));
		}

		/* Free endpoint */
		pr_info("[TINY] release: freeing endpoint %u\n",
			endpoint_id);
		scp_tiny_free_endpoint(endpoint_id);

		kfree(priv);
	}

	return 0;
}

static ssize_t scp_tiny_manager_read(struct file *filp, char __user *buf,
					  size_t count, loff_t *f_pos)
{
	struct tiny_file_priv *priv = filp->private_data;
	struct scp_tiny_payload *msg;
	uint32_t data_size;
	uint32_t total_size;
	int ret;
	uint32_t endpoint_id;

	if (!priv) {
		pr_err("[TINY] null priv, command abort\n");
		return -EINVAL;
	}

	if (count < sizeof(struct scp_tiny_payload)) {
		pr_info("[TINY] Buffer too small: %zu\n", count);
		return -EINVAL;
	}

	/* Wait for message with configured timeout */
	pr_debug("[TINY] scp_tiny_manager_reading wait...\n");
	endpoint_id = priv->endpoint_id;
	ret = scp_tiny_endpoint_wait_msg(endpoint_id, &msg, &data_size, 0xffffffff);
	if (ret < 0) {
		if (ret == -ETIMEDOUT)
			pr_debug("[TINY] read timeout on endpoint %u\n",
				 endpoint_id);
		return ret;
	}

	/* Calculate total size (header + data) */
	total_size = sizeof(*msg) + data_size;

	if (count < total_size) {
		pr_info("[TINY] Buffer too small for message: need %u, got %zu\n",
			   total_size, count);
		kfree(msg);
		return -EINVAL;
	}

	/* Copy to userspace */
	if (copy_to_user(buf, msg, total_size)) {
		pr_err("[TINY] copy_to_user failed\n");
		kfree(msg);
		return -EFAULT;
	}

	pr_debug("[TINY] read: endpoint %u received msg_type=0x%x, data_size=%u\n",
		 endpoint_id, msg->msg_type, data_size);

	kfree(msg);
	return total_size;
}

static ssize_t scp_tiny_manager_write(struct file *filp,
					   const char __user *buf,
					   size_t count, loff_t *f_pos)
{
	struct tiny_file_priv *priv = filp->private_data;
	struct scp_tiny_payload *payload;
	uint32_t data_size;
	uint32_t endpoint_id;
	int ret;

	if (!priv)
		return -EINVAL;

	if (count < sizeof(struct scp_tiny_payload) ||
		count > scp_tiny_get_send_buf_size()) {
		pr_err("[TINY] Invalid write size: %zu\n", count);
		return -EINVAL;
	}

	/* Allocate buffer */
	payload = kmalloc(count, GFP_KERNEL);
	if (!payload)
		return -ENOMEM;

	/* Copy from userspace */
	if (copy_from_user(payload, buf, count)) {
		pr_err("[TINY] copy_from_user failed\n");
		kfree(payload);
		return -EFAULT;
	}

	endpoint_id = priv->endpoint_id;

	/* Always use the fd-allocated endpoint_id for routing */
	if (payload->endpoint_id != endpoint_id)
		pr_info("[TINY] endpoint_id mismatch: payload=%u, fd=%u, overriding\n",
			   payload->endpoint_id, endpoint_id);
	payload->endpoint_id = endpoint_id;

	/* Calculate data size */
	data_size = count - sizeof(struct scp_tiny_payload);

	/* Send to SCP with userspace endpoint_id preserved */
	ret = scp_tiny_send_msg_from_endpoint(payload->endpoint_id,
						   payload->msg_type,
						   payload->data,
						   data_size,
						   payload->flags,
						   payload->msg_id);

	pr_debug("[TINY] write: endpoint %u sent msg_type=0x%x, size=%u\n",
		 payload->endpoint_id, payload->msg_type, data_size);

	kfree(payload);

	if (ret < 0) {
		pr_err("[TINY] write failed: %d\n", ret);
		return ret;
	}

	return count;
}

static int validate_auth_entry(struct auth_table_entry *entry)
{
	if (!g_npmicro_dram_virt || !g_npmicro_dram_size) {
		pr_err("[TINY] NP_MICRO region not available\n");
		return -ENOMEM;
	}

	if (entry->size > g_npmicro_dram_size ||
		entry->offset > g_npmicro_dram_size - entry->size) {
		pr_info("[TINY] Model I/O out of range: offset=%u, size=%u, dram_size=%llu\n",
			   entry->offset, entry->size, (u64)g_npmicro_dram_size);
		return -EINVAL;
	}

	return 0;
}

static long scp_tiny_manager_ioctl(struct file *filp, unsigned int cmd,
					unsigned long arg)
{
	struct tiny_file_priv *priv = filp->private_data;
	int ret = 0;
	uint32_t status = 0;

	if (!priv)
		return -EINVAL;

	switch (cmd) {
	case TINY_IOCTL_GET_ENDPOINT_ID:
		if (copy_to_user((void __user *)arg, &priv->endpoint_id,
				 sizeof(priv->endpoint_id))) {
			ret = -EFAULT;
		}
		break;

	case TINY_IOCTL_SUBSCRIBE: {
		struct tiny_subscribe_req sub_req;

		if (copy_from_user(&sub_req, (void __user *)arg,
				   sizeof(sub_req))) {
			ret = -EFAULT;
			break;
		}

		if (sub_req.count > 8) {
			pr_info("[TINY] Too many event types: %u\n",
				   sub_req.count);
			ret = -EINVAL;
			break;
		}

		/* Record subscribed events */
		memcpy(priv->subscribed_events, sub_req.event_types,
			   sizeof(priv->subscribed_events));
		priv->event_count = sub_req.count;

		/* Send subscribe message to SCP */
		ret = scp_tiny_send_msg_from_kernel(MSG_TYPE_SUBSCRIBE,
							&sub_req, sizeof(sub_req));

		if (ret == 0) {
			priv->subscribed = true;
			pr_info("[TINY] Endpoint %u subscribed to %u events\n",
				priv->endpoint_id, sub_req.count);
		} else {
			pr_err("[TINY] Subscribe failed: %d\n", ret);
		}
		break;
	}

	case TINY_IOCTL_GET_STATUS: {
		status = (scp_tiny_core_get_status() == SCP_TINY_CORE_START) &&
			 (atomic_read(&scp_tiny_manager_stat) == SCP_TINY_MANAGER_START);
		if (copy_to_user((void __user *)arg, &status, sizeof(status)))
			ret = -EFAULT;

		break;
	}

	case TINY_IOCTL_UPDATE_MODEL_INPUT: {
		// dump_auth_table();

		struct tiny_model_io_req io_req;

		if (copy_from_user(&io_req, (void __user *)arg, sizeof(io_req)))
			break;

		// Get fd from user
		int32_t npu_fd = io_req.fd;

		// Get entry by fd from auth table
		struct auth_table_entry *entry = query_entry_from_fd(npu_fd);

		if (!entry) {
			pr_err("[TINY] Entry not found for fd %d\n", npu_fd);
			return -EINVAL;
		}

		// Validate entry
		ret = validate_auth_entry(entry);
		if (ret)
			break;

		if (copy_from_user((void *)(g_npmicro_dram_virt + entry->offset),
				   io_req.data, entry->size)) {
			pr_err("[TINY] Failed to copy input data from user\n");
			ret = -EFAULT;
			break;
		}

		pr_debug("[TINY] Updated model input: offset=%u, size=%u\n",
			 entry->offset, entry->size);
		break;
	}

	case TINY_IOCTL_GET_MODEL_OUTPUT: {
		// dump_auth_table();

		struct tiny_model_io_req io_req;

		if (copy_from_user(&io_req, (void __user *)arg, sizeof(io_req)))
			break;

		// Get fd from user
		int32_t npu_fd = io_req.fd;

		// Get entry by fd from auth table
		struct auth_table_entry *entry = query_entry_from_fd(npu_fd);

		if (!entry) {
			pr_err("[TINY] Entry not found for fd %d\n", npu_fd);
			return -EINVAL;
		}

		// Validate entry
		ret = validate_auth_entry(entry);
		if (ret)
			break;

		if (copy_to_user(io_req.data,
				 (void *)(g_npmicro_dram_virt + entry->offset),
				 entry->size)) {
			pr_err("[TINY] Failed to copy output data to user\n");
			ret = -EFAULT;
			break;
		}

		pr_debug("[TINY] Retrieved model output: offset=%u, size=%u\n",
			 entry->offset, entry->size);
		break;
	}

	case TINY_IOCTL_GET_BUFFER_SIZE: {
		/* Return max data size (total buffer minus payload header) */
		uint32_t sz = (uint32_t)(scp_tiny_get_send_buf_size()
					 - sizeof(struct scp_tiny_payload));

		if (copy_to_user((void __user *)arg, &sz, sizeof(sz)))
			ret = -EFAULT;
		break;
	}

	case TINY_IOCTL_GET_MODEL_IO_SIZE: {
		uint32_t sz = (uint32_t)g_npmicro_dram_size;

		if (copy_to_user((void __user *)arg, &sz, sizeof(sz)))
			ret = -EFAULT;
		break;
	}

	default:
		ret = -ENOTTY;
		break;
	}

	return ret;
}

static const struct file_operations scp_tiny_manager_fops = {
	.owner = THIS_MODULE,
	.open = scp_tiny_manager_open,
	.release = scp_tiny_manager_release,
	.read = scp_tiny_manager_read,
	.write = scp_tiny_manager_write,
	.unlocked_ioctl = scp_tiny_manager_ioctl,
	.compat_ioctl = scp_tiny_manager_ioctl,
};

static struct miscdevice scp_tiny_device = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = "scp_tiny_manager",
	.fops = &scp_tiny_manager_fops,
};

static int scp_tiny_recover_event(struct notifier_block *this,
				unsigned long event, void *ptr)
{
	switch (event) {
	case SCP_EVENT_READY:
		atomic_set(&scp_tiny_manager_stat, SCP_TINY_MANAGER_START);
		break;
	case SCP_EVENT_STOP:
		atomic_set(&scp_tiny_manager_stat, SCP_TINY_MANAGER_STOP);
		break;
	}

	return NOTIFY_DONE;
}

static struct notifier_block scp_tiny_recover_notifier = {
	.notifier_call = scp_tiny_recover_event,
};

/*
 * Module Init/Exit
 */

int scp_tiny_manager_init(void)
{
	int ret;

	pr_info("[TINY] Manager initializing...\n");

	/* Initialize core layer */
	ret = scp_tiny_core_init();
	if (ret) {
		pr_err("[TINY] Core init failed: %d\n", ret);
		return ret;
	}

	/* Cache NP_MICRO DRAM region info for model I/O */
	g_npmicro_dram_phys = scp_get_reserve_mem_phys(SCP_NP_MICRO_IN_OUT_MEM_ID);
	g_npmicro_dram_virt = scp_get_reserve_mem_virt(SCP_NP_MICRO_IN_OUT_MEM_ID);
	g_npmicro_dram_size = scp_get_reserve_mem_size(SCP_NP_MICRO_IN_OUT_MEM_ID);

	if (!g_npmicro_dram_virt || !g_npmicro_dram_size) {
		pr_warn("[TINY] NP_MICRO DRAM region not available (phys=0x%llx, virt=0x%llx, size=%llu)\n",
			(u64)g_npmicro_dram_phys, (u64)g_npmicro_dram_virt, (u64)g_npmicro_dram_size);
		pr_warn("[TINY] Model I/O ioctls will not work\n");
	} else {
		pr_info("[TINY] NP_MICRO DRAM region cached: phys=0x%llx, virt=0x%llx, size=%llu\n",
			(u64)g_npmicro_dram_phys, (u64)g_npmicro_dram_virt, (u64)g_npmicro_dram_size);
	}

	/* Acquire auth table */
	auth_table_hdr = (struct auth_table_hdr *) g_npmicro_dram_virt;
	if (!auth_table_hdr) {
		pr_err("[TINY] Failed to get auth table header\n");
		return -EINVAL;
	}

	auth_table_timestamp_last = 0;

	/* Register character device */
	ret = misc_register(&scp_tiny_device);
	if (ret) {
		pr_err("[TINY] Failed to register misc device: %d\n", ret);
		scp_tiny_core_exit();
		return ret;
	}

	scp_A_register_notify(&scp_tiny_recover_notifier);

	pr_info("[TINY] Manager initialized successfully\n");
	pr_info("[TINY] Device: /dev/scp_tiny_manager\n");

	return 0;
}

void scp_tiny_manager_exit(void)
{
	pr_info("[TINY] Manager cleanup...\n");

	misc_deregister(&scp_tiny_device);
	scp_tiny_core_exit();

	pr_info("[TINY] Manager cleanup done\n");
}

