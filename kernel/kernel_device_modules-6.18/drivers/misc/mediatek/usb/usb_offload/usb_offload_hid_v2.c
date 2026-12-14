// SPDX-License-Identifier: GPL-2.0
/*
 * MTK USB Offload HID v2
 * *
 * Copyright (c) 2026 MediaTek Inc.
 * Author: Yu-Chen.Liu <ui-chen.liu@mediatek.com>
 */

#include <linux/mutex.h>
#include <linux/preempt.h>
#include <linux/workqueue.h>
#include <linux/jiffies.h>
#include "usb_offload_hid_v2.h"
#include "usb_offload.h"
#include "../usb_xhci/xhci.h"
#include "../usb_xhci/xhci-mtk.h"

#define hid_ofv2_info(fmt, args...) \
	pr_info("UHIDv2, %s(%d) " fmt, __func__, __LINE__, ## args)

#define hid_ofv2_warn(fmt, args...) \
	pr_info("UHIDv2, %s(%d) [WARNNING]" fmt, __func__, __LINE__, ## args)

struct hid_ofv2 {
	struct work_struct work;
	struct dsp_xhci_option option;
	bool plug_out;
};

static void init_option(struct dsp_xhci_option *option, u8 sub_cmd,
	struct urb *urb, struct uo_buffer *_payload)
{
	u32 slot = urb->dev->slot_id;
	u32 ep = xhci_get_endpoint_index_(&urb->ep->desc);

	option->cmd = DSP_XHCI_A2D_HID_OFv2;
	option->sub_cmd = sub_cmd;
	option->param1 = FORMAT_HID_OFv2_PARAM1(_payload->phys);
	option->param2 = FORMAT_HID_OFv2_PARAM2(_payload->size);
	option->param3 = FORAMT_HID_OFv2_PARAM3(slot, ep);
	option->param4 = 0;
}

static void hid_ofv2_set_status(struct usb_audio_dev *dev, enum hid_ofv2_bit bit);
static void hid_ofv2_clear_status(struct usb_audio_dev *dev, enum hid_ofv2_bit bit);
static bool hid_ofv2_check_status(struct usb_audio_dev *dev, enum hid_ofv2_bit bit);

static inline void lock_usbhid(struct usbhid_device *usbhid);
static inline void unlock_usbhid(struct usbhid_device *usbhid);
#define dump_urb_info(tag, urb) \
	hid_ofv2_info("%s urb:%p (use_cnt:%d reject:%d enabled:%d can_submit:%d unlinked:%d)\n", \
		tag, urb, atomic_read(&urb->use_count), atomic_read(&urb->reject), urb->ep->enabled, \
		urb->dev->can_submit, urb->unlinked)

static int hid_dev_urb_prepare(struct usb_audio_dev *dev, struct urb *urb);
static void hid_dev_urb_lift(struct usb_audio_dev *dev);
static int hid_dev_ring_prepare(struct urb *urb);
static void hid_dev_ring_lift(struct urb *urb);
static struct usb_host_endpoint *hid_find_in_ep(struct usb_host_interface *interface);

 #define hid_ofv2_dsp_start(dev) \
	hid_ofv2_on_off(dev, true)
#define hid_ofv2_dsp_end(dev) \
	hid_ofv2_on_off(dev, false)
static int hid_ofv2_on_off(struct usb_audio_dev *dev, bool on);
static int hid_ofv2_offloading(struct usb_audio_dev *dev, struct urb *urb);
static int hid_ofv2_de_offloading(struct usb_audio_dev *dev, struct urb *urb, bool plug_out);

/* URB Manage */
static void hid_ofv2_restore_urbin(struct usb_audio_dev *dev, struct usbhid_device *usbhid);
static void hid_ofv2_kill_urbin(struct usb_audio_dev *dev, struct usbhid_device *usbhid);
static void hid_ofv2_giebavk_urb(struct urb *urb, int actual_length, int status);

static void hid_ofv2_lift(struct usb_audio_dev *dev, bool hid_disconnected)
{
	struct hid_device *hid;
	struct usbhid_device *usbhid;

	if (!hid_ofv2_check_status(dev, HID_OFv2_PREPARED))
		return;

	hid = dev->hid;
	usbhid = hid->driver_data;

	hid_ofv2_info("[HID LIFT++] status:%lx iofl:%lx\n",
		dev->hid_status, usbhid->iofl);

	hid_ofv2_clear_status(dev, HID_OFv2_PREPARED);

	/* if we directly plug-out, it's unncessary to move xfer ring back */
	if (!dev->plug_out) {
		if (!hid_disconnected)
			hid_dev_ring_lift(usbhid->urbin);
		/*
		 * usb_offload_put() takes device_lock(udev). The caller
		 * (hid_ofv2_finish) still holds usbhid->mutex here, and
		 * usb_disconnect() takes locks in the opposite order
		 * (device_lock -> usbhid->mutex for HID intf .disconnect),
		 * which would deadlock. Defer the put to the caller after
		 * unlock_usbhid().
		 */
	}

	if (!hid_disconnected) {
		hid_dev_urb_lift(dev);
		hid_ofv2_restore_urbin(dev, usbhid);
	}

	hid_ofv2_info("[HID LIFT--] status:%lx iofl:%lx\n",
		dev->hid_status, usbhid->iofl);

	if (dev->keymedia_intf)
		dev->keymedia_intf = NULL;
	if (dev->keymedia_ep)
		dev->keymedia_ep = NULL;

	rcu_assign_pointer(dev->hid, NULL);
	synchronize_rcu();
}

int hid_ofv2_prepare(struct usb_audio_dev *dev)
{
	struct xhci_hcd *xhci = uodev->xhci;
	struct hid_device *hid;
	struct usbhid_device *usbhid;
	unsigned long flags;
	unsigned int slot, ep;

	dev->keymedia_intf = hid_scan_comsumer_usage(dev->udev);
	if (!dev->keymedia_intf)
		goto not_support;
	dev->keymedia_ep = hid_find_in_ep(dev->keymedia_intf->cur_altsetting);
	if (!dev->keymedia_ep)
		goto not_support;
	hid = usb_get_intfdata(dev->keymedia_intf);
	if (!hid)
		goto not_support;
	usbhid = hid->driver_data;
	if (!usbhid)
		goto not_support;

	/* not handle it if no IN urb was on bus */
	if (!usbhid->urbin || !test_bit(HID_IN_POLLING, &usbhid->iofl))
		goto not_support;

	if (usb_offload_get(hid_to_usb_dev(hid)) < 0) {
		hid_ofv2_info("usb_offload_get() fail\n");
		goto not_support;
	}

	/* we hold this lock until hid_ofv2_start() */
	lock_usbhid(usbhid);
	dev->hid = hid;
	slot = dev->slot_id;
	ep = xhci_get_endpoint_index_(&dev->keymedia_ep->desc);

	hid_ofv2_info("[HID PREPARE++] status:%lx iofl:%lx\n",
		dev->hid_status, usbhid->iofl);

	spin_lock_irqsave(&xhci->lock, flags);
	xhci->devs[dev->slot_id]->eps[ep].ep_state |= EP_GETTING_STREAMS;
	spin_unlock_irqrestore(&xhci->lock, flags);

	hid_ofv2_kill_urbin(dev, usbhid);
	if (hid_dev_ring_prepare(usbhid->urbin) < 0)
		goto error1;

	spin_lock_irqsave(&xhci->lock, flags);
	xhci->devs[dev->slot_id]->eps[ep].ep_state  &= ~EP_GETTING_STREAMS;
	spin_unlock_irqrestore(&xhci->lock, flags);

	if (hid_dev_urb_prepare(dev, usbhid->urbin) < 0)
		goto error2;

	/* all resources were ready */
	hid_ofv2_set_status(dev, HID_OFv2_PREPARED);
	init_completion(&dev->dsp_irq_done);

	hid_ofv2_info("[HID PREPARE--] status:%lx iofl:%lx\n",
		dev->hid_status, usbhid->iofl);

	return 0;

error2:
	hid_dev_ring_lift(usbhid->urbin);
error1:
	hid_ofv2_restore_urbin(dev, usbhid);
	spin_lock_irqsave(&xhci->lock, flags);
	xhci->devs[dev->slot_id]->eps[ep].ep_state &= ~EP_GETTING_STREAMS;
	spin_unlock_irqrestore(&xhci->lock, flags);
	unlock_usbhid(usbhid);
not_support:
	if (dev->keymedia_intf)
		dev->keymedia_intf = NULL;
	if (dev->keymedia_ep)
		dev->keymedia_ep = NULL;
	if (dev->hid)
		dev->hid = NULL;
	return -ENODEV;
}

static void hid_ofv2_end(struct usb_audio_dev *dev, bool hid_disconnected)
{
	struct usbhid_device *usbhid;

	if (!test_bit(HID_OFv2_READY, &dev->hid_status))
		return;

	usbhid = dev->hid->driver_data;
	hid_ofv2_info("[HID End++] status:%lx iofl:%lx\n",
		dev->hid_status, usbhid->iofl);

	hid_ofv2_clear_status(dev, HID_OFv2_READY);

	if (test_bit(HID_OFv2_DSPIRQ, &dev->hid_status) &&
		!wait_for_completion_timeout(&dev->dsp_irq_done,
			msecs_to_jiffies(1000))) {
		hid_ofv2_warn("fail waiting dsp irq done\n");
		goto abnormal;
	}

	mdelay(10);

	if (!hid_disconnected) {
		if (dev->plug_out)
			/* don't kill urb while directly plug-out */
			hid_ofv2_de_offloading(dev, usbhid->urbin, true);
		else
			hid_ofv2_kill_urbin(dev, usbhid);
	}

abnormal:
	/*
	 * Ensure the HID endpoint is stopped before notifying DSP.
	 * When plug_out=true, hid_ofv2_de_offloading() skips STOP_ENDPOINT,
	 * leaving the HID EP in RUNNING state with a pending interrupt TRB.
	 * If the device responds before the next stream open, xHCI generates
	 * a transfer event on the secondary interrupter, setting the IP bit.
	 * The next xhci_isr_recovery then hangs writing ERDP with EHB set.
	 * xhci_mtk_stop_endpoint() is safe here: it returns immediately if
	 * xHCI is halted, the EP is already stopped, or virt_dev is NULL.
	 */
	if (dev->keymedia_ep) {
		u32 slot = dev->slot_id;
		u32 ep = xhci_get_endpoint_index_(&dev->keymedia_ep->desc);

		xhci_mtk_stop_endpoint(slot, ep);
	}

	hid_ofv2_dsp_end(dev);
	hid_ofv2_info("[HID End--] status:%lx iofl:%lx\n",
		dev->hid_status, usbhid->iofl);
}

int hid_ofv2_start(struct usb_audio_dev *dev)
{
	struct usbhid_device *usbhid;
	int retval = 0;

	if (!test_bit(HID_OFv2_PREPARED, &dev->hid_status))
		return 0;

	usbhid = dev->hid->driver_data;

	hid_ofv2_info("[HID START++] status:%lx iofl:%lx\n",
		dev->hid_status, usbhid->iofl);

	/* notify dsp driver to init hid endpoint */
	retval = hid_ofv2_dsp_start(dev);
	if (retval < 0)
		goto error1;

	/* now, we're ready to offload hid urb */
	hid_ofv2_set_status(dev, HID_OFv2_READY);

	hid_ofv2_restore_urbin(dev, usbhid);

	unlock_usbhid(usbhid);

	hid_ofv2_info("[HID START--] status:%lx iofl:%lx\n",
		dev->hid_status, usbhid->iofl);

	return 0;

error1:
	/*
	 * Stash the udev reference in dev->deferred_put_udev so the caller
	 * (usb_offload_ioctl) can call usb_offload_put() AFTER stage_vacate().
	 * This prevents sound_usb_disconnect() from waiting up to 1 second for
	 * DRV_STAGE_FILE_OPS while usb_offload_put() is blocked on device_lock.
	 */
	if (!dev->plug_out)
		dev->deferred_put_udev = usb_get_dev(hid_to_usb_dev(dev->hid));
	hid_ofv2_lift(dev, false);
	unlock_usbhid(usbhid);
	return -ENODEV;
}

void hid_ofv2_finish(struct usb_audio_dev *dev)
{
	struct usbhid_device *usbhid;
	bool hid_disconnected;
	unsigned long flags;

	if (!dev->keymedia_intf || !dev->keymedia_ep || !dev->hid)
		return;

	usbhid = dev->hid->driver_data;
	if (!usbhid) {
		hid_ofv2_warn("usbhid was empty\n");
		return;
	}

	spin_lock_irqsave(&usbhid->lock, flags);
	hid_disconnected = !!test_bit(HID_DISCONNECTED, &usbhid->iofl);
	spin_unlock_irqrestore(&usbhid->lock, flags);

	lock_usbhid(usbhid);
	if (hid_disconnected)
		hid_ofv2_warn("usbhid disconnected\n");
	if (test_bit(HID_OFv2_READY, &dev->hid_status))
		hid_ofv2_end(dev, hid_disconnected);
	if (test_bit(HID_OFv2_PREPARED, &dev->hid_status)) {
		/*
		 * Capture dev->hid before hid_ofv2_lift() clears it via
		 * rcu_assign_pointer(NULL). Store in dev->deferred_put_udev so
		 * usb_offload_ioctl() can call usb_offload_put() AFTER
		 * stage_vacate(FILE_OPS). This lets sound_usb_disconnect()
		 * acquire DRV_STAGE_ALSA_OPS immediately instead of waiting up
		 * to 1 second while usb_offload_put() blocks on device_lock.
		 */
		if (!dev->plug_out)
			dev->deferred_put_udev = usb_get_dev(hid_to_usb_dev(dev->hid));
		hid_ofv2_lift(dev, hid_disconnected);
	}
	unlock_usbhid(usbhid);
}

static void hid_ofv2_restore_urbin(struct usb_audio_dev *dev, struct usbhid_device *usbhid)
{
	char *tag;
	int retval;

	if (!test_bit(HID_OFv2_KILLED, &dev->hid_status))
		return;

	hid_ofv2_clear_status(dev, HID_OFv2_KILLED);

	if (dev->plug_out) {
		tag = "[Ignore Restore]";
	} else {
		tag = "[Restore URB]";
		retval = usb_submit_urb(usbhid->urbin, GFP_ATOMIC);
		if (retval != 0) {
			clear_bit(HID_IN_RUNNING, &usbhid->iofl);
			if (retval == -ENOSPC)
				set_bit(HID_NO_BANDWIDTH, &usbhid->iofl);
			hid_ofv2_info("fail to submit urb\n");
		} else {
			clear_bit(HID_NO_BANDWIDTH, &usbhid->iofl);
			set_bit(HID_IN_RUNNING, &usbhid->iofl);
		}
	}

	dump_urb_info(tag, usbhid->urbin);
}

static void hid_ofv2_kill_urbin(struct usb_audio_dev *dev, struct usbhid_device *usbhid)
{
	char *tag;

	if (!test_bit(HID_IN_RUNNING, &usbhid->iofl))
		tag = "[Ignore Kill]";
	else {
		tag = "[Kill URB]";
		hid_ofv2_info("Kill urb:%p\n", usbhid->urbin);
		usb_kill_urb(usbhid->urbin);
		hid_ofv2_set_status(dev, HID_OFv2_KILLED);
	}

	dump_urb_info(tag, usbhid->urbin);
}

/* called in atomic context after giveback to upper layer */
bool hid_ofv2_trace_enqueue(struct xhci_hcd *xhci, struct urb *urb)
{
	struct usb_audio_dev *audio_dev;
	struct usbhid_device *usbhid;
	char *tag;
	bool skip;

	audio_dev = usb_offload_get_uadev(urb->dev->slot_id);
	if (audio_dev == NULL || audio_dev->hid == NULL)
		return false;

	usbhid = audio_dev->hid->driver_data;
	if (urb != usbhid->urbin)
		return false;

	skip = hid_ofv2_offloading(audio_dev, urb) < 0 ? false : true;
	tag = skip ? "[DSP Enqueue]" : "[AP Enqueue]";
	dump_urb_info(tag, urb);
	return skip;
}

bool hid_ofv2_trace_dequeue(struct xhci_hcd *xhci, struct urb *urb)
{
	struct usb_audio_dev *audio_dev;
	struct usbhid_device *usbhid;
	char *tag;
	bool skip;

	audio_dev = usb_offload_get_uadev(urb->dev->slot_id);
	if (audio_dev == NULL || audio_dev->hid == NULL)
		return false;

	usbhid = audio_dev->hid->driver_data;
	if (urb != usbhid->urbin)
		return false;

	skip = hid_ofv2_de_offloading(audio_dev, urb, false) < 0 ? false : true;
	tag = skip ? "[DSP Dequeue]" : "[AP Dequeue]";
	dump_urb_info(tag, urb);
	return skip;
}

static void hid_ofv2_giebavk_urb(struct urb *urb, int actual_length, int status)
{
	struct usb_hcd *hcd = bus_to_hcd(urb->dev->bus);
	char *tag = "[Giveback URB]";

	hid_ofv2_info("actual_length:%d status:%d\n", actual_length, status);
	urb->actual_length = actual_length;
	usb_hcd_unlink_urb_from_ep(hcd, urb);
	usb_hcd_giveback_urb(hcd, urb, status);
	dump_urb_info(tag, urb);
}


static void hid_ofv2_dsp_isr(struct dsp_xhci_option *option)
{
	struct usb_audio_dev *audio_dev;
	struct usbhid_device *usbhid;
	struct hid_device *hid;
	struct uo_buffer *payload;
	struct urb *urb;
	unsigned long flags;
	dma_addr_t addr = PARSE_HID_OFv2_URB(option);
	u32 actual_length = PARSE_HID_OFv2_SZ(option);
	u32 slot = PARSE_HID_OFv2_SLOT(option);
	u32 ep = PARSE_HID_OFv2_EP(option) - 1;

	if (slot >= MAX_HC_SLOTS)
		return;

	audio_dev = usb_offload_get_uadev(slot);
	if (!audio_dev || !audio_dev->hid || !audio_dev->keymedia_payload) {
		hid_ofv2_warn("can't find audio device\n");
		return;
	}

	rcu_read_lock();
	hid = rcu_dereference(audio_dev->hid);
	if (!hid) {
		rcu_read_unlock();
		return;
	}

	if (!hid_ofv2_check_status(audio_dev, HID_OFv2_READY)) {
		hid_ofv2_info("ofv2 wasn't ready, ignore dsp irq\n");
		goto ignore;
	}

	reinit_completion(&audio_dev->dsp_irq_done);
	hid_ofv2_set_status(audio_dev, HID_OFv2_DSPIRQ);
	usbhid = audio_dev->hid->driver_data;
	hid_ofv2_info("[DSP IRQ++] status:%lx\n", audio_dev->hid_status);
	hid_ofv2_info("(slot%d ep%d)(ep_state:%d) addr:0x%llx sz:%d\n",
		slot, ep, xhci_mtk_ep_state(slot, ep), addr, actual_length);

	spin_lock_irqsave(&usbhid->lock, flags);
	if (test_bit(HID_DISCONNECTED, &usbhid->iofl)) {
		hid_ofv2_warn("Drop!! usbhid disconnected\n");
		spin_unlock_irqrestore(&usbhid->lock, flags);
		goto ignore;
	}
	if (!usbhid->urbin) {
		hid_ofv2_warn("Drop!! urbin was empty\n");
		spin_unlock_irqrestore(&usbhid->lock, flags);
		goto ignore;
	}
	if (atomic_read(&usbhid->urbin->reject)) {
		hid_ofv2_warn("Drop!! urbin was in killed\n");
		spin_unlock_irqrestore(&usbhid->lock, flags);
		goto ignore;
	}
	spin_unlock_irqrestore(&usbhid->lock, flags);

	payload = audio_dev->keymedia_payload;
	urb = usbhid->urbin;

	if (slot != audio_dev->slot_id ||
		ep != xhci_get_endpoint_index_(&audio_dev->keymedia_ep->desc)) {
		hid_ofv2_warn("Drop!! slot:%d ep:%d\n", slot, ep);
		goto ignore;
	}

	if (payload->phys != addr || payload->size < actual_length || actual_length == 0) {
		hid_ofv2_warn("Drop!! addr:0x%llx length:%d\n", addr, actual_length);
		goto ignore;
	}

	if (!hid_ofv2_check_status(audio_dev, HID_OFv2_ENQUEUED)) {
		hid_ofv2_warn("Drop!! urb wasn't enqueued in dsp\n");
		goto ignore;
	}

	memcpy(urb->transfer_buffer, payload->virt, actual_length);
	hid_ofv2_giebavk_urb(urb, actual_length, 0);
ignore:
	rcu_read_unlock();
	hid_ofv2_clear_status(audio_dev, HID_OFv2_DSPIRQ);
	hid_ofv2_info("[DSP IRQ--] status:%lx\n", audio_dev->hid_status);
	complete(&audio_dev->dsp_irq_done);
}

void hid_ofv2_option_receiver(struct dsp_xhci_option *option)
{
	if (!option)
		return;

	switch (option->sub_cmd) {
	case DSP_HID_OFv2_IRQ:
		hid_ofv2_dsp_isr(option);
		break;
	default:
		hid_ofv2_warn("invalid sub_cmd:%d\n", option->sub_cmd);
		break;
	}
}

static int hid_dev_urb_prepare(struct usb_audio_dev *dev, struct urb *urb)
{
	dev->keymedia_payload = uob_get_empty(UO_STRUCT_URB);
	if (!dev->keymedia_payload)
		return -ENOMEM;
	if (mtk_offload_alloc_mem(dev->keymedia_payload,
			(unsigned int)urb->transfer_buffer_length,
			USB_OFFLOAD_TRB_SEGMENT_SIZE, ID_HID_URB) < 0)
		return -ENOMEM;

	return 0;
}

static void hid_dev_urb_lift(struct usb_audio_dev *dev)
{
	if (mtk_offload_free_mem(dev->keymedia_payload) < 0)
		hid_ofv2_warn("fail to release hid payload\n");
}

static int hid_dev_ring_prepare(struct urb *urb)
{
	u32 slot = urb->dev->slot_id;
	u32 ep = xhci_get_endpoint_index_(&urb->ep->desc);

	return xhci_mtk_realloc_transfer_ring(slot, ep, ID_HID_TRRING);
}

static void hid_dev_ring_lift(struct urb *urb)
{
	u32 slot = urb->dev->slot_id;
	u32 ep = xhci_get_endpoint_index_(&urb->ep->desc);

	if (xhci_mtk_realloc_transfer_ring(slot, ep, ID_NUM) < 0)
		hid_ofv2_warn("fail to move hid ring back\n");
}

static int hid_ofv2_on_off(struct usb_audio_dev *dev, bool on)
{
	struct usb_offload_urb_msg msg = {
		.flag = (dev->plug_out ? HID_FLAG_XHCI_HALT : 0) | HID_FLAG_V2,
		.enable = on ? true : false,
		.slot_id = dev->slot_id,

		/* unsed in hid_ofv2 */
		.direction = 0,
		.urb_start_addr = 0,
		.urb_size = 0,
		.cycle_state = 0,
	};

	memcpy(&msg.intf_desc, &dev->keymedia_intf->cur_altsetting->desc, sizeof(msg.intf_desc));
	memcpy(&msg.ep_desc, &dev->keymedia_ep->desc, sizeof(msg.ep_desc));

	return usb_offload_send_ipi_msg(on ? UOI_ENABLE_HID : UOI_DISABLE_HID,
		&msg, sizeof(struct usb_offload_urb_msg), true);
}

static int hid_ofv2_offloading(struct usb_audio_dev *dev, struct urb *urb)
{
	struct dsp_xhci_option option;
	int retval = 0;

	if (!hid_ofv2_check_status(dev, HID_OFv2_READY))
		return -EOPNOTSUPP;

	if (hid_ofv2_check_status(dev, HID_OFv2_ENQUEUED)) {
		/* we'll keep submitting urb on dsp side */
		hid_ofv2_info("Keep Offloading urb:%p unlinked:%d\n", urb, urb->unlinked);
		goto done;
	}

	if (usb_hcd_link_urb_to_ep(bus_to_hcd(urb->dev->bus), urb) < 0) {
		hid_ofv2_info("fail to link urb:%p (reject:%d enabled:%d can_submit:%d)\n",
			urb, atomic_read(&urb->reject), urb->ep->enabled, urb->dev->can_submit);
		retval = -ENODEV;
		goto done;
	}

	hid_ofv2_info("Start Offloading urb:%p unlinked:%d\n", urb, urb->unlinked);
	hid_ofv2_set_status(dev, HID_OFv2_ENQUEUED);

	init_option(&option, DSP_HID_OFv2_ENQUEUE, urb, dev->keymedia_payload);
	if (usb_offload_sned_ipi_option(&option, true) < 0)
		hid_ofv2_info("fail enqueue to dsp\n");

done:
	return retval;
}

static int hid_ofv2_de_offloading(struct usb_audio_dev *dev, struct urb *urb, bool plug_out)
{
	struct dsp_xhci_option option;
	u32 slot, ep;

	if (!hid_ofv2_check_status(dev, HID_OFv2_ENQUEUED))
		return -EOPNOTSUPP;

	hid_ofv2_info("Start De-Offloading urb:%p unlinked:%d plug_out:%d\n",
		urb, urb->unlinked, plug_out);
	hid_ofv2_clear_status(dev, HID_OFv2_ENQUEUED);

	init_option(&option, DSP_HID_OFv2_DEQUEUE, urb, dev->keymedia_payload);
	slot = urb->dev->slot_id;
	ep = xhci_get_endpoint_index_(&urb->ep->desc);
	if (!plug_out) {
		if (xhci_mtk_stop_endpoint(slot, ep) < 0)
			hid_ofv2_info("fial to stop endpoint\n");

		if (usb_offload_sned_ipi_option(&option, false) < 0)
			hid_ofv2_info("fail to dequeue to dsp\n");

		if (xhci_cmd_service_wait(DSP_XHCI_CMD_SET_TR_DEQ_PTR, 2000) < 0)
			hid_ofv2_warn("fail to sync with SET_TR_DEQ_PTR\n");
	}

	hid_ofv2_giebavk_urb(urb, 0, plug_out ? -ESHUTDOWN : -ENOENT);

	return 0;
}

static struct usb_host_endpoint *hid_find_in_ep(struct usb_host_interface *interface)
{
	struct usb_host_endpoint *endpoint;
	struct usb_endpoint_descriptor *ep_desc;
	int n;

	for (n = 0; n < interface->desc.bNumEndpoints; n++) {
		endpoint = &interface->endpoint[n];
		ep_desc = &endpoint->desc;
		if (!usb_endpoint_xfer_int(ep_desc))
			continue;
		if (usb_endpoint_dir_in(ep_desc))
			return endpoint;
	}
	return NULL;
}

void hid_ofv2_probe(void)
{
}

static void hid_ofv2_set_status(struct usb_audio_dev *dev, enum hid_ofv2_bit bit)
{
	if (bit >= HID_OFv2_NONE)
		return;
	set_bit(bit, &dev->hid_status);

	/* ensure all saw same value of hid_status */
	smp_wmb();
}

static void hid_ofv2_clear_status(struct usb_audio_dev *dev, enum hid_ofv2_bit bit)
{
	if (bit >= HID_OFv2_NONE)
		return;
	clear_bit(bit, &dev->hid_status);

	/* ensure all saw same value of hid_status */
	smp_wmb();
}

static bool hid_ofv2_check_status(struct usb_audio_dev *dev, enum hid_ofv2_bit bit)
{
	if (bit >= HID_OFv2_NONE)
		return false;

	/* ensure no one updateing hid_status */
	smp_rmb();
	return !!test_bit(bit, &dev->hid_status);
}

static inline void lock_usbhid(struct usbhid_device *usbhid)
{
	mutex_lock(&usbhid->mutex);
}

static inline void unlock_usbhid(struct usbhid_device *usbhid)
{
	mutex_unlock(&usbhid->mutex);
}
