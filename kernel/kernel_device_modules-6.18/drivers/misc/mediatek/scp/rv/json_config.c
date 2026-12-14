// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2025 MediaTek Inc.
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>           /* needed by file_operations* */
#include <linux/miscdevice.h>   /* needed by miscdevice* */
#include <linux/uaccess.h>      /* needed by copy_to_user */
#include <linux/ioctl.h>
#include <linux/slab.h>         /* needed by kmalloc */
#include <linux/wait.h>
#include <linux/sched.h>
#include <linux/spinlock.h>
#include <linux/io.h>
#include <linux/of.h>
#include <linux/of_address.h>

/* scp mbox/ipi related */
#include <linux/soc/mediatek/mtk-mbox.h>
#include <linux/soc/mediatek/mtk_tinysys_ipi.h>
#include "scp_ipi.h"

#include "scp_feature_define.h"
#include "scp_helper.h"
#include "scp.h"
#include "sap.h"
#include "json_config.h"
#include "json_config_ioctl.h"
#include "json_config_api.h"

#define TAG "json_config "

// Shared memory
static void __iomem *shared_mem_vaddr;
static void __iomem *shared_mem_paddr;
static uint64_t shared_mem_size;
static struct shared_buffer_header *header;
static void __iomem *data_region_vaddr;

// Daemon communication
static DECLARE_WAIT_QUEUE_HEAD(daemon_wait_queue);
static struct json_config_update_req current_update_req;

// Queue for async write-back requests from SCP/SAP
struct json_config_update_entry {
	struct list_head list;
	char name[MAX_FILENAME_LEN];
	enum json_config_proc proc_id;
};

static LIST_HEAD(update_queue);
static DEFINE_SPINLOCK(update_queue_lock);

// Mailbox
/* message buffer for IPI slots */
struct json_config_mbox json_config_msgdata;

static uint32_t json_config_state;
static uint32_t json_config_file_cnt;

// IPI table
struct json_config_ipi_info {
	int ipi_id;
	int ipi_pin_size;
	struct mtk_ipi_device *ipidev;
	enum json_config_proc proc_id;
	const char *name;
	struct work_struct buffer_check_work;
	struct json_config_mbox pending_resp;
	bool work_pending;
};

static struct json_config_ipi_info json_config_ipi_table[] = {
	{
		.proc_id = JSON_CONFIG_SCP,
		.name = "SCP",
		.ipi_id = 0,
		.ipi_pin_size = 0,
		.ipidev = NULL,
		.work_pending = false,
	},
	{
		.proc_id = JSON_CONFIG_SAP,
		.name = "SAP",
		.ipi_id = 0,
		.ipi_pin_size = 0,
		.ipidev = NULL,
		.work_pending = false,
	}
};

// Find file entry by name and target processor
static struct file_entry *find_file_entry(const char *name, enum json_config_proc proc_id)
{
	int i;

	if (proc_id >= MAX_PROC)
		return NULL;

	for (i = 0; i < header->proc_file_count[proc_id]; ++i) {
		if (strncmp(header->proc_files[proc_id][i].filename, name, MAX_FILENAME_LEN) == 0)
			return &header->proc_files[proc_id][i];
	}
	return NULL;
}

/*
 * Work handler for BUFFER_CHECK response
 * Executes in process context to avoid blocking in IRQ handler
 */
static void json_config_buffer_check_work(struct work_struct *work)
{
	struct json_config_ipi_info *ipi_info;
	int ret;

	ipi_info = container_of(work, struct json_config_ipi_info, buffer_check_work);

	if (!ipi_info->work_pending) {
		pr_notice(TAG "%s: work called but not pending\n", __func__);
		return;
	}

	ret = mtk_ipi_send(ipi_info->ipidev, ipi_info->ipi_id, IPI_SEND_POLLING,
			   &ipi_info->pending_resp, ipi_info->ipi_pin_size, 100);
	if (ret != IPI_ACTION_DONE)
		pr_notice(TAG "%s: [%s] ipi send failed. %d\n", __func__, ipi_info->name, ret);

	ipi_info->work_pending = false;
}

/*
 * IPI for json config (generic handler for both SCP and SAP)
 * @param id:   IPI id
 * @param prdata: json_config_ipi_info pointer passed during registration
 * @param data:  IPI data
 * @param len: IPI data length
 */
static int json_config_ipi_handler(unsigned int id, void *prdata, void *data,
				   unsigned int len)
{
	struct json_config_mbox msg = *(struct json_config_mbox *)data;
	uint32_t cmd = msg.cmd;
	struct json_config_ipi_info *ipi_info = (struct json_config_ipi_info *)prdata;

	if (!ipi_info) {
		pr_notice(TAG "%s: NULL ipi_info, IPI id=%d\n", __func__, id);
		return -EINVAL;
	}

	// pr_info(TAG "%s: MBOX [%s] received cmd=0x%x\n", __func__, ipi_info->name, cmd);

	if (cmd == MP_TO_AP_CMD_BUFFER_CHECK) {
		/* Prepare response data in IRQ context */
		memset(&ipi_info->pending_resp, 0, sizeof(ipi_info->pending_resp));
		ipi_info->pending_resp.cmd = AP_TO_MP_CMD_BUFFER_DONE;
		ipi_info->pending_resp.opt = (json_config_state == JSON_CONFIG_READY) ? RESP_OPT_OK : RESP_OPT_ERR;
		ipi_info->pending_resp.data = json_config_file_cnt;

		/* Schedule work to send IPI response in process context */
		ipi_info->work_pending = true;
		schedule_work(&ipi_info->buffer_check_work);
	} else if (cmd == MP_TO_AP_CMD_WRITE_REQ) {
		struct file_entry *entry = NULL;
		int file_id = msg.data;
		int proc_id = ipi_info->proc_id;

		// Validate file_id and get entry from proc_files array
		if (proc_id < MAX_PROC && file_id < header->proc_file_count[proc_id]) {
			struct json_config_update_entry *ue;

			entry = &header->proc_files[proc_id][file_id];
			entry->status |= JSON_ENTRY_STATE_WRITING;

			ue = kmalloc(sizeof(*ue), GFP_ATOMIC);
			if (ue) {
				strscpy(ue->name, entry->filename, MAX_FILENAME_LEN);
				ue->proc_id = proc_id;
				spin_lock(&update_queue_lock);
				list_add_tail(&ue->list, &update_queue);
				spin_unlock(&update_queue_lock);
				pr_debug(TAG "%s: [%s] queued update file = %s\n",
					 __func__, ipi_info->name, ue->name);
				wake_up_interruptible(&daemon_wait_queue);
			} else {
				pr_notice(TAG "%s: failed to alloc update entry\n",
					  __func__);
			}
		}
	}
	return 0;
}

// IOCTL implementation
static long json_config_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	int ret = 0;
	struct file_entry *entry;

	// pr_info(TAG "%s: cmd 0x%x\n", __func__, cmd);
	switch (cmd) {
	case JSON_CONFIG_IOCTL_REGISTER_FILES: {
		struct json_config_register_files_req req;

		if (copy_from_user(&req, (void __user *)arg, sizeof(req)))
			return -EFAULT;
		if (req.magic != MAGIC_VAL)
			return -EPERM;
		if (json_config_state != JSON_CONFIG_INITED && json_config_state != JSON_CONFIG_READY)
			pr_notice(TAG "%s: request restart at %d\n", __func__, json_config_state);

		json_config_state = JSON_CONFIG_REGISTERING;

		header->proc_file_count[JSON_CONFIG_SCP] = 0;
		header->proc_file_count[JSON_CONFIG_SAP] = 0;

		// Process each processor group
		for (enum json_config_proc proc_id = JSON_CONFIG_SCP; proc_id < MAX_PROC; proc_id++) {
			if (req.proc_file_count[proc_id] > MAX_PROC_FILES) {
				pr_notice(TAG "%s: proc_file_count[%d]=%zu exceeds MAX_PROC_FILES=%d\n",
					  __func__, proc_id, req.proc_file_count[proc_id], MAX_PROC_FILES);
				return -EINVAL;
			}

			for (size_t i = 0; i < req.proc_file_count[proc_id]; ++i) {
				struct file_entry *entry = &header->proc_files[proc_id][i];

				req.proc_files[proc_id][i].name[MAX_FILENAME_LEN - 1] = '\0';
				strscpy(entry->filename, req.proc_files[proc_id][i].name, MAX_FILENAME_LEN);
				entry->status = JSON_ENTRY_STATE_NOT_READY;
				// Dynamic allocation: will be allocated during WRITE_FILE_DATA
				entry->offset = 0;
				entry->capacity = 0;
				entry->size = 0;
				header->proc_file_count[proc_id]++;
			}
		}
		header->magic = SHARED_BUFFER_MAGIC;
		header->version = SHARED_BUFFER_VERSION;
		header->next_free_offset = 0;  // Initialize free space tracker for dynamic allocation
		break;
	}
	case JSON_CONFIG_IOCTL_WRITE_FILE_DATA: {
		struct json_config_file_content req;
		uint64_t data_region_size;

		if (copy_from_user(&req, (void __user *)arg, sizeof(req)))
			return -EFAULT;
		/* Only allow writing during registration phase */
		if (req.magic != MAGIC_VAL || json_config_state != JSON_CONFIG_REGISTERING)
			return -EPERM;

		entry = find_file_entry(req.name, req.proc_id);
		if (!entry)
			return -EINVAL;

		// Dynamic space allocation
		if (req.size > JSON_FILE_CAPACITY) {
			pr_notice(TAG "%s: size %zu exceeds limit %d\n",
				  req.name, req.size, JSON_FILE_CAPACITY);
			return -ENOMEM;
		}

		// Calculate data region size
		data_region_size = shared_mem_size - sizeof(struct shared_buffer_header);

		// Check available space
		if (header->next_free_offset + req.size > data_region_size) {
			pr_notice(TAG "%s: buffer full (need %zu, available %llu)\n",
				  req.name, req.size, data_region_size - header->next_free_offset);
			return -ENOMEM;
		}

		// Allocate exactly what's needed
		entry->offset = header->next_free_offset;
		entry->capacity = req.size;
		header->next_free_offset += req.size;

		pr_info(TAG "Allocated %s: offset=%u, capacity=%zu, next_free=%u\n",
			req.name, entry->offset, req.size, header->next_free_offset);

		if (copy_from_user(data_region_vaddr + entry->offset, req.data, req.size))
			return -EFAULT;

		// Add null terminator
		iowrite8(0, data_region_vaddr + entry->offset + req.size);
		entry->size = req.size;
		entry->status = JSON_ENTRY_STATE_READY;

		break;
	}
	case JSON_CONFIG_IOCTL_FINISH_REGISTER: {
		struct json_config_finish_register req;

		if (copy_from_user(&req, (void __user *)arg, sizeof(req)))
			return -EFAULT;
		/* Only allow finishing from REGISTERING state */
		if (req.magic != MAGIC_VAL || json_config_state != JSON_CONFIG_REGISTERING)
			return -EPERM;

		json_config_state = JSON_CONFIG_READY;
		json_config_file_cnt = req.proc_file_count[JSON_CONFIG_SCP] + req.proc_file_count[JSON_CONFIG_SAP];
		break;
	}
	case JSON_CONFIG_IOCTL_GET_UPDATE_REQ: {
		struct json_config_update_req req;
		struct json_config_update_entry *ue;
		int wait_ret;

		if (copy_from_user(&req, (void __user *)arg, sizeof(req)))
			return -EFAULT;
		/* Only allow getting updates when in READY state */
		if (req.magic != MAGIC_VAL || json_config_state != JSON_CONFIG_READY)
			return -EPERM;

		/* wait for queued update req from mbox */
		wait_ret = wait_event_interruptible(daemon_wait_queue,
						    !list_empty(&update_queue));

		/* Check if wait was interrupted by signal (e.g., during suspend/resume) */
		if (wait_ret != 0) {
			pr_info(TAG "wait_event_interruptible interrupted: %d\n", wait_ret);
			return wait_ret;  /* Typically -ERESTARTSYS */
		}

		/* Dequeue first pending request */
		spin_lock(&update_queue_lock);
		ue = list_first_entry(&update_queue,
				      struct json_config_update_entry, list);
		list_del(&ue->list);
		spin_unlock(&update_queue_lock);

		/* Save as current update for FINISH_UPDATE reference */
		memset(&current_update_req, 0, sizeof(current_update_req));
		current_update_req.magic = MAGIC_VAL;
		strscpy(current_update_req.name, ue->name, MAX_FILENAME_LEN);
		current_update_req.proc_id = ue->proc_id;
		kfree(ue);

		if (copy_to_user((void __user *)arg, &current_update_req,
				 sizeof(current_update_req)))
			return -EFAULT;

		/* Transition to UPDATING state */
		json_config_state = JSON_CONFIG_UPDATING;
		break;
	}
	case JSON_CONFIG_IOCTL_READ_FILE_DATA: {
		struct json_config_file_content req;
		size_t size_to_copy;

		if (copy_from_user(&req, (void __user *)arg, sizeof(req)))
			return -EFAULT;
		/* Only allow reading during update phase */
		if (req.magic != MAGIC_VAL || json_config_state != JSON_CONFIG_UPDATING)
			return -EPERM;

		entry = find_file_entry(req.name, req.proc_id);
		if (!entry)
			return -EINVAL;

		size_to_copy = min_t(size_t, entry->size, req.size);
		if (copy_to_user(req.data, data_region_vaddr + entry->offset, size_to_copy))
			return -EFAULT;

		// Return the actual size
		req.size = entry->size;
		if (copy_to_user((void __user *)arg, &req, sizeof(req)))
			return -EFAULT;
		break;
	}
	case JSON_CONFIG_IOCTL_FINISH_UPDATE: {
		struct json_config_finish_update req;
		struct json_config_mbox resp;
		struct json_config_ipi_info *ipi_info;
		u32 file_id;
		enum json_config_proc proc_id;

		if (copy_from_user(&req, (void __user *)arg, sizeof(req)))
			return -EFAULT;
		/* Only allow finishing update when in UPDATING state */
		if (req.magic != MAGIC_VAL || json_config_state != JSON_CONFIG_UPDATING)
			return -EPERM;

		proc_id = current_update_req.proc_id;
		entry = find_file_entry(req.name, proc_id);
		if (!entry)
			return -EINVAL;

		// Prepare response
		memset(&resp, 0, sizeof(resp));
		resp.cmd = AP_TO_MP_CMD_WRITE_DONE;
		if (req.success) {
			entry->status &= ~(JSON_ENTRY_STATE_DIRTY | JSON_ENTRY_STATE_WRITING);
			resp.opt = RESP_OPT_OK;
		} else {
			entry->status &= ~JSON_ENTRY_STATE_WRITING;
			resp.opt = RESP_OPT_ERR;
		}

		// Get json_config_ipi info and calculate file ID based on target processor
		if (proc_id >= ARRAY_SIZE(json_config_ipi_table)) {
			pr_notice(TAG "%s: Invalid processor %d\n", __func__, proc_id);
			return -EINVAL;
		}

		ipi_info = &json_config_ipi_table[proc_id];
		file_id = entry - &header->proc_files[proc_id][0];
		resp.data = file_id;

		ret = mtk_ipi_send(ipi_info->ipidev, ipi_info->ipi_id, IPI_SEND_WAIT,
				   &resp, ipi_info->ipi_pin_size, 100);
		if (ret != IPI_ACTION_DONE)
			pr_notice(TAG "%s: [%s] ipi failed, ret = %d\n", __func__, ipi_info->name, ret);

		/* Transition back to READY state after update completes */
		json_config_state = JSON_CONFIG_READY;
		break;
	}
	default:
		return -ENOTTY;
	}

	return ret;
}

static const struct file_operations fops = {
	.owner = THIS_MODULE,
	.unlocked_ioctl = json_config_ioctl,
};

static struct miscdevice json_config_device = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = "json_config",
	.fops = &fops
};

/*
 * Initialize json_config for specific processor
 * @param proc_id: JSON_CONFIG_SCP or JSON_CONFIG_SAP
 * @param ipidev: Pointer to the processor's IPI device
 * @param ipi_id: IPI ID for this processor
 * @param ipi_pin_size: IPI pin size for this processor
 *
 * First call (from SCP) sets up shared memory, misc device, and registers SCP IPI
 * Subsequent calls (from SAP) only register their IPI handlers
 */
void json_config_init(enum json_config_proc proc_id, struct mtk_ipi_device *ipidev,
		      int ipi_id, int ipi_pin_size)
{
	int ret = 0;
	struct json_config_ipi_info *ipi_info;

	if (proc_id >= ARRAY_SIZE(json_config_ipi_table)) {
		pr_notice(TAG "%s: Invalid processor %d\n", __func__, proc_id);
		return;
	}

	if (!ipidev) {
		pr_notice(TAG "%s: NULL ipidev for processor %d\n", __func__, proc_id);
		return;
	}

	// SCP starts first, sets up env.
	if (proc_id == JSON_CONFIG_SCP) {
		// 1. Get reserved memory
		shared_mem_vaddr = (void __iomem *)(uint64_t)scp_get_reserve_mem_virt(SCP_JSON_CONFIG_MEM_ID);
		shared_mem_paddr = (void __iomem *)(uint64_t)scp_get_reserve_mem_phys(SCP_JSON_CONFIG_MEM_ID);
		shared_mem_size = (uint64_t)scp_get_reserve_mem_size(SCP_JSON_CONFIG_MEM_ID);

		if (!shared_mem_vaddr || !shared_mem_size) {
			pr_notice(TAG "memory reserve fail\n");
			return;
		}

		header = (struct shared_buffer_header *)shared_mem_vaddr;
		data_region_vaddr = shared_mem_vaddr + sizeof(struct shared_buffer_header);

		memset_io(shared_mem_vaddr, 0, shared_mem_size);

		// Create misc device
		ret = misc_register(&json_config_device);
		if (unlikely(ret != 0))
			pr_notice(TAG "misc register failed(%d)\n", ret);

		json_config_state = JSON_CONFIG_INITED;
	} else {
		// Other processor: verify shared memory was set up
		if (!shared_mem_vaddr || !shared_mem_size) {
			pr_notice(TAG "unable get reserve memory at proc. %d\n", proc_id);
			return;
		}
	}

	// Store the ipidev and IPI configuration in json_config_ipi_table
	ipi_info = &json_config_ipi_table[proc_id];
	ipi_info->ipidev = ipidev;
	ipi_info->ipi_id = ipi_id;
	ipi_info->ipi_pin_size = ipi_pin_size;

	// Initialize work queue for BUFFER_CHECK response
	INIT_WORK(&ipi_info->buffer_check_work, json_config_buffer_check_work);
	ipi_info->work_pending = false;

	// Register IPI handler, passing ipi_info as prdata
	ret = mtk_ipi_register(
			ipi_info->ipidev,
			ipi_info->ipi_id,
			(void *)json_config_ipi_handler,
			ipi_info,
			(void *)&json_config_msgdata);
	if (ret) {
		pr_notice(TAG "[%s] IPI register failed %d\n", ipi_info->name, ret);
		return;
	}

	pr_info(TAG "[%s] initialized\n", ipi_info->name);
}

/*
 * Cleanup json_config for specific processor
 * @param proc_id: JSON_CONFIG_SCP or JSON_CONFIG_SAP
 *
 * Unregisters IPI handler for the processor
 * Last call (from SCP) also cleans up misc device
 */
void json_config_exit(enum json_config_proc proc_id)
{
	struct json_config_ipi_info *ipi_info;

	if (proc_id >= ARRAY_SIZE(json_config_ipi_table)) {
		pr_notice(TAG "%s: Invalid processor %d\n", __func__, proc_id);
		return;
	}

	ipi_info = &json_config_ipi_table[proc_id];

	// Cancel any pending work before unregistering
	cancel_work_sync(&ipi_info->buffer_check_work);

	// Unregister IPI handler
	mtk_ipi_unregister(ipi_info->ipidev, ipi_info->ipi_id);

	// Last cleanup (SCP) removes misc device
	if (proc_id == JSON_CONFIG_SCP)
		misc_deregister(&json_config_device);

	pr_info(TAG "%s: [%s] unloaded\n", __func__, ipi_info->name);
}

bool scp_json_config_ready(void)
{
	return json_config_state == JSON_CONFIG_READY;
}
EXPORT_SYMBOL_GPL(scp_json_config_ready);
