/* SPDX-License-Identifier: GPL-2.0 */
/*
 * MTK USB Offload HID v2
 * *
 * Copyright (c) 2026 MediaTek Inc.
 * Author: Yu-Chen.Liu <ui-chen.liu@mediatek.com>
 */

#include <linux/usb.h>
#include <linux/mutex.h>
#include <linux/workqueue.h>
#include <linux/hid.h>
#include <linux/dma-mapping.h>

/* iofl flags */
#define HID_IN_RUNNING      3
#define HID_DISCONNECTED    7
#define HID_NO_BANDWIDTH    11
#define HID_IN_POLLING      14

enum hid_ofv2_bit {
	/* flow bit (0-7) */
	HID_OFv2_PREPARED = 0,
	HID_OFv2_READY,
	HID_OFv2_DSPIRQ,
	HID_OFv2_ON_PREPARE,

	/* urb bit (8-15) */
	HID_OFv2_ENQUEUED = 8,
	HID_OFv2_KILLED,

	HID_OFv2_NONE = 31,
};

struct usbhid_device {
	struct hid_device *hid;
	struct usb_interface *intf;
	int ifnum;
	unsigned int bufsize;
	struct urb *urbin;
	char *inbuf;
	dma_addr_t inbuf_dma;
	struct urb *urbctrl;
	struct usb_ctrlrequest *cr;
	struct hid_control_fifo ctrl[HID_CONTROL_FIFO_SIZE];
	unsigned char ctrlhead, ctrltail;
	char *ctrlbuf;
	dma_addr_t ctrlbuf_dma;
	unsigned long last_ctrl;
	struct urb *urbout;
	struct hid_output_fifo out[HID_CONTROL_FIFO_SIZE];
	unsigned char outhead, outtail;
	char *outbuf;
	dma_addr_t outbuf_dma;
	unsigned long last_out;
	struct mutex mutex;
	spinlock_t lock;
	unsigned long iofl;
	struct timer_list io_retry;
	unsigned long stop_retry;
	unsigned int retry_delay;
	struct work_struct reset_work;
	wait_queue_head_t wait;
};

#define	hid_to_usb_dev(hid_dev) to_usb_device(hid_dev->dev.parent->parent)
