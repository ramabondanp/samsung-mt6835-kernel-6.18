/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#include <linux/rtc.h>

#include "btmtk_chip_if.h"
#include "btmtk_main.h"
#include "btmtk_queue.h"

/*
 *******************************************************************************
 *				  C O N S T A N T
 *******************************************************************************
 */

/*
 *******************************************************************************
 *			       D A T A	 T Y P E S
 *******************************************************************************
 */

/*
 *******************************************************************************
 *			      P U B L I C   D A T A
 *******************************************************************************
 */


/*
 *******************************************************************************
 *			     P R I V A T E   D A T A
 *******************************************************************************
 */
//extern struct bt_dbg_st g_bt_dbg_st;

static struct bt_ring_buffer_mgmt g_rx_buffer;
static BT_RX_EVENT_CB g_rx_event_cb;

#if (DRIVER_CMD_CHECK == 1)
#define CMD_TIMEOUT_INTERVAL	(HZ * 10)

static struct workqueue_struct *workqueue_task;
static struct delayed_work work;
static DEFINE_SEMAPHORE(cmd_tout_sem, 1);
//static struct semaphore cmd_tout_sem;

/* command response queue */
static struct cmd_timeout_context cmd_timeout_ctx;
#endif

/*
 *******************************************************************************
 *                  F U N C T I O N   D E C L A R A T I O N S
 *******************************************************************************
 */
#if (USE_DEVICE_NODE == 1)
static u8 is_rx_queue_empty(void)
{
	struct bt_ring_buffer_mgmt *p_ring = &g_rx_buffer;

	spin_lock(&p_ring->lock);
	if (p_ring->read_idx == p_ring->write_idx) {
		spin_unlock(&p_ring->lock);
		return TRUE;
	}

	spin_unlock(&p_ring->lock);
	return FALSE;
}

u8 is_rx_queue_res_available(u32 length)
{
	u32 room_left = 0;
	struct bt_ring_buffer_mgmt *p_ring = &g_rx_buffer;

	/*
	 * Get available space of RX Queue
	 */
	spin_lock(&p_ring->lock);
	if (p_ring->read_idx <= p_ring->write_idx)
		room_left = RING_BUFFER_SIZE - p_ring->write_idx + p_ring->read_idx - 1;
	else
		room_left = p_ring->read_idx - p_ring->write_idx - 1;
	spin_unlock(&p_ring->lock);

	if (room_left < length) {
		BTMTK_WARN_LIMITTED("RX queue room left (%u) < required (%u)", room_left, length);
		return FALSE;
	}
	return TRUE;
}

static s32 rx_pkt_enqueue(u8 *buffer, u32 length)
{
	s32 tail_len = 0;
	struct bt_ring_buffer_mgmt *p_ring = &g_rx_buffer;

#if 0
	/*
	 * Remove this check since VTS will test ACL with 4096
	 * payload from Android V
	 */
	if (length > BT_HCI_MAX_FRAME_SIZE) {
		BTMTK_ERR("Abnormal packet length %u, not enqueue!", length);
		return -EINVAL;
	}
#endif

	spin_lock(&p_ring->lock);
	if (p_ring->write_idx + length < RING_BUFFER_SIZE) {
		memcpy(p_ring->buf + p_ring->write_idx, buffer, length);
		p_ring->write_idx += length;
	} else {
		tail_len = RING_BUFFER_SIZE - p_ring->write_idx;
		memcpy(p_ring->buf + p_ring->write_idx, buffer, tail_len);
		memcpy(p_ring->buf, buffer + tail_len, length - tail_len);
		p_ring->write_idx = length - tail_len;
	}
	spin_unlock(&p_ring->lock);

	return 0;

}

s32 rx_skb_enqueue(struct btmtk_dev *bdev, struct sk_buff *skb)
{
	s32 ret = 0;

	if (!skb || skb->len == 0) {
		BTMTK_WARN("Inavlid data event, skip, skb = NULL or skb len = 0");
		ret = -1;
		goto end;
	}

	if (!is_rx_queue_res_available(skb->len + 1)) {
		if (bdev)
			BTMTK_INFO_RAW(bdev, skb->data, skb->len, "%s: rx packet drop!!! len[%d] %02x", __func__,
						skb->len + 1, hci_skb_pkt_type(skb));
		ret = -1;
		goto end;
	}

	memcpy(skb_push(skb, 1), &bt_cb(skb)->pkt_type, 1);
	ret = rx_pkt_enqueue(skb->data, skb->len);

	if (!is_rx_queue_empty() && g_rx_event_cb)
		g_rx_event_cb();

end:
	if (skb) {
		kfree_skb(skb);
		skb = NULL;
	}
	return ret;
}

static void rx_dequeue(struct hci_dev *hdev, u8 *buffer, u32 size, u32 *plen)
{
	u32 copy_len = 0, tail_len;
	struct bt_ring_buffer_mgmt *p_ring = &g_rx_buffer;

	spin_lock(&p_ring->lock);
	if (p_ring->read_idx != p_ring->write_idx) {
		/*
		 * RX Queue not empty,
		 * fill out the retrieving buffer untill it is full, or we have no data.
		 */
		if (p_ring->read_idx < p_ring->write_idx) {
			copy_len = p_ring->write_idx - p_ring->read_idx;
			if (copy_len > size)
				copy_len = size;
			memcpy(buffer, p_ring->buf + p_ring->read_idx, copy_len);
			p_ring->read_idx += copy_len;
		} else { /* read_idx > write_idx */
			tail_len = RING_BUFFER_SIZE - p_ring->read_idx;
			if (tail_len > size) { /* exclude equal case to skip wrap check */
				copy_len = size;
				memcpy(buffer, p_ring->buf + p_ring->read_idx, copy_len);
				p_ring->read_idx += copy_len;
			} else {
				/* 1. copy tail */
				memcpy(buffer, p_ring->buf + p_ring->read_idx, tail_len);
				/* 2. check if head length is enough */
				copy_len = (p_ring->write_idx < (size - tail_len))
					   ? p_ring->write_idx : (size - tail_len);
				/* 3. copy header */
				memcpy(buffer + tail_len, p_ring->buf, copy_len);
				p_ring->read_idx = copy_len;
				/* 4. update copy length: head + tail */
				copy_len += tail_len;
			}
		}
	}
	spin_unlock(&p_ring->lock);

	*plen = copy_len;
}

static void rx_queue_flush(void)
{
	struct bt_ring_buffer_mgmt *p_ring = &g_rx_buffer;

	p_ring->read_idx = p_ring->write_idx = 0;
}

void rx_queue_initialize(void)
{
	struct bt_ring_buffer_mgmt *p_ring = &g_rx_buffer;

	p_ring->read_idx = p_ring->write_idx = 0;
	spin_lock_init(&p_ring->lock);
}

void rx_queue_destroy(void)
{
	rx_queue_flush();
}

/* Interface for device node mechanism */
void btmtk_rx_flush(void);
void btmtk_rx_flush(void)
{
	rx_queue_flush();
}

uint8_t btmtk_rx_data_valid(void)
{
	return !is_rx_queue_empty();
}

void btmtk_register_rx_event_cb(BT_RX_EVENT_CB cb)
{
	g_rx_event_cb = cb;
	btmtk_rx_flush();
}

int32_t btmtk_receive_data(struct hci_dev *hdev, u8 *buf, u32 count)
{
	u32 read_bytes = 0;

	rx_dequeue(hdev, buf, count, &read_bytes);
	//BTMTK_DBG_RAW(bdev, buf, read_bytes, "%s, len[%d]", __func__, read_bytes);
	/* TODO: disable quick PS mode by traffic density */
	return read_bytes;
}

int32_t btmtk_send_data(struct hci_dev *hdev, u8 *buf, u32 count)
{
	struct sk_buff *skb = NULL;
	int ret = 0;

	if (hdev == NULL) {
		BTMTK_ERR("%s hdev is NULL", __func__);
		return -1;
	}

	if (count <= 0 || buf == NULL) {
		BTMTK_ERR("%s: error input length (%d) or buffer (%p)", __func__, count, buf);
		return -1;
	}

	skb = alloc_skb(count + BT_SKB_RESERVE, GFP_KERNEL);
	if (skb == NULL) {
		BTMTK_ERR("%s allocate skb failed!!", __func__);
		return -1;
	}

#if (DRIVER_CMD_CHECK == 1)
	if (buf[0] == HCI_COMMAND_PKT)
		btmtk_add_cmd(buf);
#endif

	/* Reserv for core and drivers use */
	skb_reserve(skb, BT_SKB_RESERVE);
	bt_cb(skb)->pkt_type = buf[0];
	memcpy(skb->data, buf + 1, count - 1);
	skb->len = count - 1;

	ret = bt_send_frame(hdev, skb);
	if (ret < 0) {
		BTMTK_ERR_LIMITTED("%s send fail, ret[%d]", __func__, ret);
		/* ERRNUM is used to handle when skb has been sent successful,
		 * but wait related event failed, in this case, we don't need to free skb here,
		 * otherwise, it will be double free.
		 */
		if (ret != -ERRNUM && skb) {
			kfree_skb(skb);
			skb = NULL;
		}
		return -1;
	}

	return count;
}

/* Check if a command opcode is one that may be skipped during fwdl
 * These commands are allowed during dynamic firmware download and may cause orphan events:
 * - HCI reset (0x03 0x0C): Used to trigger re-download in test mode
 * - Blank cmd (0x5D 0xFC): Used in test mode
 * - TASAR cmd (0x2D 0xFC): May be skipped during fwdl
 *
 * @param opcode0: First byte of opcode
 * @param opcode1: Second byte of opcode
 * @param check_hci_reset: If true, include HCI reset (0x03 0x0C) in the check;
 *                         If false, exclude HCI reset to allow its events through
 */
bool btmtk_is_skip_fwdl_wait_cmd(u8 opcode0, u8 opcode1, bool check_hci_reset)
{
	static const struct {
		u8 opcode0;
		u8 opcode1;
	} skip_cmds[] = {
		{0x03, 0x0C},  /* HCI reset */
		{0x5D, 0xFC},  /* Blank command (test mode) */
		{0x2D, 0xFC},  /* TASAR command */
	};
	int i;

	for (i = 0; i < ARRAY_SIZE(skip_cmds); i++) {
		/* Skip HCI reset check if check_hci_reset is false.
		 * Reason: HCI reset cmd uses send_and_recv without btmtk_add_cmd,
		 * so cmd_list_check returns false. We need to allow its event through
		 * in btmtk_check_event_timeout to prevent legitimate events from being dropped. */
		if (!check_hci_reset && skip_cmds[i].opcode0 == 0x03 && skip_cmds[i].opcode1 == 0x0C)
			continue;

		if (opcode0 == skip_cmds[i].opcode0 &&
		    opcode1 == skip_cmds[i].opcode1)
			return true;
	}

	return false;
}

#endif // (USE_DEVICE_NODE == 1)

#if (DRIVER_CMD_CHECK == 1)
static void cmd_list_initialize(void)
{
	struct bt_cmd_queue *p_queue = &cmd_timeout_ctx.cmd_queue;

	BTMTK_DBG("%s", __func__);

	p_queue->head = NULL;
	p_queue->tail = NULL;
	p_queue->size = 0;
	spin_lock_init(&p_queue->lock);
}

static struct bt_cmd_node *cmd_free_node(struct bt_cmd_node *node)
{
	struct bt_cmd_queue *p_queue = &cmd_timeout_ctx.cmd_queue;
	struct bt_cmd_node *next = node->next;

	kfree(node);
	p_queue->size--;

	return next;
}

static bool cmd_list_append(uint16_t opcode)
{
	struct bt_cmd_queue *p_queue = &cmd_timeout_ctx.cmd_queue;
	struct bt_cmd_node *node = kzalloc(sizeof(struct bt_cmd_node), GFP_KERNEL);

	if (!node) {
		BTMTK_ERR("%s create node fail", __func__);
		return FALSE;
	}
	spin_lock(&p_queue->lock);
	node->next = NULL;
	node->opcode = opcode;

	if (p_queue->tail == NULL) {
		p_queue->head = node;
		p_queue->tail = node;
	} else {
		p_queue->tail->next = node;
		p_queue->tail = node;
	}
	p_queue->size++;

	spin_unlock(&p_queue->lock);

	return TRUE;
}

static bool cmd_list_check(uint16_t opcode)
{
	struct bt_cmd_queue *p_queue = &cmd_timeout_ctx.cmd_queue;
	struct bt_cmd_node *curr = NULL;

	spin_lock(&p_queue->lock);
	if (p_queue->size == 0) {
		spin_unlock(&p_queue->lock);
		return FALSE;
	}
	curr = p_queue->head;

	while (curr) {
		if (curr->opcode == opcode) {
			spin_unlock(&p_queue->lock);
			return TRUE;
		}
		curr = curr->next;
	}
	spin_unlock(&p_queue->lock);

	return FALSE;
}

static bool cmd_list_remove(uint16_t opcode)
{
	struct bt_cmd_queue *p_queue = &cmd_timeout_ctx.cmd_queue;
	struct bt_cmd_node *prev = NULL;
	struct bt_cmd_node *curr = NULL;

	spin_lock(&p_queue->lock);
	if (p_queue->size == 0) {
		spin_unlock(&p_queue->lock);
		return FALSE;
	}

	if (p_queue->head->opcode == opcode) {
		struct bt_cmd_node *next = cmd_free_node(p_queue->head);

		if (p_queue->head == p_queue->tail)
			p_queue->tail = NULL;

		p_queue->head = next;
		spin_unlock(&p_queue->lock);
		return TRUE;
	}

	prev = p_queue->head;
	curr = p_queue->head->next;

	while (curr) {
		if (curr->opcode == opcode) {
			prev->next = cmd_free_node(curr);
			if (p_queue->tail == curr)
				p_queue->tail = prev;

			spin_unlock(&p_queue->lock);
			return TRUE;
		}
		prev = curr;
		curr = curr->next;
	}
	BTMTK_ERR("%s No match opcode: %4X", __func__, opcode);
	spin_unlock(&p_queue->lock);
	return FALSE;
}

static void cmd_list_destroy(void)
{
	struct bt_cmd_queue *p_queue = &cmd_timeout_ctx.cmd_queue;
	struct bt_cmd_node *curr = NULL;

	BTMTK_DBG("%s", __func__);
	spin_lock(&p_queue->lock);
	curr = p_queue->head;
	while (curr)
		curr = cmd_free_node(curr);

	p_queue->head = NULL;
	p_queue->tail = NULL;
	p_queue->size = 0;
	spin_unlock(&p_queue->lock);
}

static void command_response_timeout(struct work_struct *pwork)
{
	struct bt_cmd_queue *p_queue = &cmd_timeout_ctx.cmd_queue;
	struct btmtk_dev *bdev = cmd_timeout_ctx.bdev;

	if (p_queue->size != 0) {
		spin_lock(&p_queue->lock);
		if (p_queue->head)
			BTMTK_ERR("%s,  !!!! Command Timeout !!!!  opcode 0x%04X",
					  __func__, p_queue->head->opcode);
		else
			BTMTK_ERR("%s,  p_queue head is NULL", __func__);
		spin_unlock(&p_queue->lock);
		// To-do : Need to consider if it has any condition to check
		if (bdev->main_info.hif_hook.trigger_assert) {
			if (bdev->assert_reason[0] == '\0') {
				memset(bdev->assert_reason, 0, ASSERT_REASON_SIZE);
				strncpy(bdev->assert_reason, "stack hci command timeout",
					    strlen("sstack hci command timeout") + 1);
			}
			bdev->main_info.hif_hook.trigger_assert(bdev);
		}
	}
}

static bool cmd_workqueue_init(void)
{
	BTMTK_INFO("init workqueue");
	workqueue_task = create_singlethread_workqueue("workqueue_task");
	if (!workqueue_task) {
		BTMTK_ERR("fail to init workqueue");
		return FALSE;
	}
	INIT_DELAYED_WORK(&work, command_response_timeout);
	cmd_timeout_ctx.cmd_timeout_count = 0;
	return TRUE;
}

static void update_command_response_workqueue(void)
{
	struct bt_cmd_queue *p_queue = &cmd_timeout_ctx.cmd_queue;

	if (p_queue->size == 0) {
		BTMTK_DBG("command queue size = 0");
		if (workqueue_task != NULL)
			cancel_delayed_work(&work);
	} else {
		spin_lock(&p_queue->lock);
		if (p_queue->head) {
			BTMTK_DBG("update new command queue : 0x%04X", p_queue->head->opcode);
		} else
			BTMTK_ERR("%s,  p_queue head is NULL", __func__);
		spin_unlock(&p_queue->lock);
		if (workqueue_task != NULL)
			cancel_delayed_work(&work);
		down(&cmd_tout_sem);
		if (workqueue_task != NULL)
			queue_delayed_work(workqueue_task, &work, CMD_TIMEOUT_INTERVAL);

		up(&cmd_tout_sem);
	}
}

static void cmd_workqueue_exit(void)
{
	int ret_a = 0, ret_b = 0;

	if (workqueue_task != NULL) {
		ret_b = cancel_delayed_work(&work);
		flush_workqueue(workqueue_task);
		ret_a = cancel_delayed_work(&work);
		BTMTK_INFO("cancel workqueue before[%d] after[%d] flush", ret_b, ret_a);
		down(&cmd_tout_sem);
		destroy_workqueue(workqueue_task);
		workqueue_task = NULL;
		up(&cmd_tout_sem);
	}
}

static void cmd_timeout_check_init(struct btmtk_dev *bdev)
{
	cmd_list_initialize();
	cmd_workqueue_init();
	cmd_timeout_ctx.cmd_timeout_check = TRUE;
	cmd_timeout_ctx.bdev = bdev;
}

static void cmd_timeout_check_deinit(void)
{
	cmd_workqueue_exit();
	cmd_list_destroy();
	cmd_timeout_ctx.cmd_timeout_check = FALSE;
	cmd_timeout_ctx.bdev = NULL;
}

void btmtk_enable_cmd_check(struct btmtk_dev *bdev, bool enable)
{
	if (enable)
		cmd_timeout_check_init(bdev);
	else
		cmd_timeout_check_deinit();
}

bool btmtk_check_event_timeout(struct sk_buff *skb)
{
	u8 event_code = skb->data[0];
	u16 cmd_opcode;

	/* Only process events if timeout checking is enabled */
	if (!cmd_timeout_ctx.cmd_timeout_check)
		return true;

	if (event_code == HCI_EVT_COMPLETE_EVT) {
		cmd_opcode = (skb->data[3] << 8) | skb->data[4];

		if (cmd_list_check(cmd_opcode) == FALSE) {
			/* Only drop events for fwdl skip commands to prevent orphan responses causing upper layer NE.
			 * For other unmatched commands, log warning but continue processing.
			 * Note: HCI reset (0x03 0x0C) events are allowed through (check_hci_reset=false)
			 * because HCI reset cmd uses send_and_recv without btmtk_add_cmd, causing cmd_list_check to return false. */
			if (btmtk_is_skip_fwdl_wait_cmd(skb->data[3], skb->data[4], false)) {
				BTMTK_WARN("%s Orphan fwdl skip cmd 0x%04X event, dropped to prevent upper layer NE", __func__, cmd_opcode);
				return false;
			}
			BTMTK_WARN("%s No match command 0x%04X, but continue processing", __func__, cmd_opcode);
		} else {
			BTMTK_DBG("%s: Remove command 0x%04X from list", __func__, cmd_opcode);
			cmd_list_remove(cmd_opcode);
			update_command_response_workqueue();
		}
	} else if (event_code == HCI_EVT_STATUS_EVT) {
		cmd_opcode = (skb->data[4] << 8) | skb->data[5];

		if (cmd_list_check(cmd_opcode) == FALSE) {
			/* Only drop events for fwdl skip commands to prevent orphan responses causing upper layer NE.
			 * For other unmatched commands, log warning but continue processing.
			 * Note: HCI reset (0x03 0x0C) events are allowed through (check_hci_reset=false)
			 * because HCI reset cmd uses send_and_recv without btmtk_add_cmd, causing cmd_list_check to return false. */
			if (btmtk_is_skip_fwdl_wait_cmd(skb->data[4], skb->data[5], false)) {
				BTMTK_WARN("%s Orphan fwdl skip cmd 0x%04X event, dropped to prevent upper layer NE", __func__, cmd_opcode);
				return false;
			}
			BTMTK_WARN("%s No match command 0x%04X, but continue processing", __func__, cmd_opcode);
		} else {
			BTMTK_DBG("%s: Remove command 0x%04X from list", __func__, cmd_opcode);
			cmd_list_remove(cmd_opcode);
			update_command_response_workqueue();
		}
	}
	return true;
}

void btmtk_add_cmd(u8 *cmd)
{
	u16 cmd_opcode = (cmd[1] << 8) | cmd[2];

	/* Only track commands if timeout checking is enabled */
	if (!cmd_timeout_ctx.cmd_timeout_check) {
		BTMTK_DBG("%s: cmd timeout check not enabled, skip opcode 0x%04X", __func__, cmd_opcode);
		return;
	}

	BTMTK_DBG("%s add opcode 0x%04X in cmd queue", __func__, cmd_opcode);
	cmd_list_append(cmd_opcode);
	update_command_response_workqueue();
}
#endif // (DRIVER_CMD_CHECK == 1)
