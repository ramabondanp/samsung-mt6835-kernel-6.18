/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#ifndef __BTMTK_QUEUE_H__
#define __BTMTK_QUEUE_H__

#if (USE_DEVICE_NODE == 1)
/*******************************************************************************
*				  C O N S T A N T
********************************************************************************
*/
#define RING_BUFFER_SIZE		(98304)
#define DRIVER_CMD_CHECK		1

 /*******************************************************************************
 *			       D A T A	 T Y P E S
 ********************************************************************************
 */
typedef void (*BT_RX_EVENT_CB) (void);

struct bt_ring_buffer_mgmt {
	u8 buf[RING_BUFFER_SIZE];
	u32 write_idx;
	u32 read_idx;
	spinlock_t lock;
};

#if (DRIVER_CMD_CHECK == 1)
struct bt_cmd_node {
	u16 opcode;
	struct bt_cmd_node *next;
};

struct bt_cmd_queue {
	u8 size;
	struct bt_cmd_node *head, *tail;
	spinlock_t lock;
};

struct cmd_timeout_context {
	struct btmtk_dev *bdev;
	struct bt_cmd_queue cmd_queue;
	u8 cmd_timeout_count;
	bool cmd_timeout_check;
};
#endif

s32 rx_skb_enqueue(struct btmtk_dev *bdev, struct sk_buff *skb);
u8 btmtk_rx_data_valid(void);
void btmtk_register_rx_event_cb(BT_RX_EVENT_CB cb);

int32_t btmtk_receive_data(struct hci_dev *hdev, u8 *buf, u32 count);
int32_t btmtk_send_data(struct hci_dev *hdev, u8 *buf, u32 count);
void rx_queue_initialize(void);
void rx_queue_destroy(void);
u8 is_rx_queue_res_available(u32 length);
bool btmtk_is_skip_fwdl_wait_cmd(u8 opcode0, u8 opcode1, bool check_hci_reset);

#if (DRIVER_CMD_CHECK == 1)
void btmtk_enable_cmd_check(struct btmtk_dev *bdev, bool enable);
bool btmtk_check_event_timeout(struct sk_buff *skb);
void btmtk_add_cmd(u8 *cmd);
#endif // DRIVER_CMD_CHECK == 1
#endif // USE_DEVICE_NODE == 1
#endif /* __BTMTK_QUEUE_H__ */
