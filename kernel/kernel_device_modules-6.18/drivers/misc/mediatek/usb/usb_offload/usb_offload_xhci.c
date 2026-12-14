// SPDX-License-Identifier: GPL-2.0
/*
 * MTK xHCI Service for Secondary Interrupter
 * *
 * Copyright (c) 2025 MediaTek Inc.
 * Author: Yu-chen.Liu <yu-chen.liu@mediatek.com>
 */

#include <linux/completion.h>
#include <linux/timekeeping.h>
#include "usb_offload.h"
#include "audio_task_usb_msg_id.h"
#include "audio_task_manager.h"
#include "../usb_xhci/xhci.h"
#include "../usb_xhci/xhci-mtk.h"

struct mtk_dsp_xhci_cmd {
	u32 slot_id;
	u32 ep_id;
	u16 event_cc;
	u64 error_trb;
	u64 deq_ptr_sw;
	u8 cmd;
	u8 result;
};

static union xhci_trb *xhci_mtk_dma_to_virt(struct xhci_ring *ring,
	struct xhci_segment **seg, dma_addr_t suspect);
static bool trb_is_link(union xhci_trb *trb);
static bool link_trb_toggles_cycle(union xhci_trb *trb);
static void next_trb(struct xhci_hcd *xhci,
	struct xhci_ring *ring,
	struct xhci_segment **seg,
	union xhci_trb **trb);
static dma_addr_t get_hw_dequeue_ptr(struct xhci_hcd *xhci, struct xhci_virt_ep *ep);
static void xhci_mtk_cmd_ack_responder(struct mtk_dsp_xhci_cmd *cmd_ack, bool need_ack);

static struct completion dsp_cmd_sync[DSP_XHCI_CMD_NUM];

void xhci_cmd_service_probe(void)
{
	int i;

	for (i = 0; i < DSP_XHCI_CMD_NUM; i++)
		init_completion(&dsp_cmd_sync[i]);
}

static int xhci_mtk_queue_reset_ep(struct xhci_hcd *xhci, struct xhci_command *command,
	u32 slot_id, u32 ep_index, enum xhci_ep_reset_type reset_type)
{
	u32 trb_slot_id = SLOT_ID_FOR_TRB(slot_id);
	u32 trb_ep_index = EP_INDEX_FOR_TRB(ep_index);
	u32 type = TRB_TYPE(TRB_RESET_EP);
	int retval;

	if (reset_type == EP_SOFT_RESET)
		type |= TRB_TSP;

	retval = xhci_vendor_queue_command_(xhci, command, 0, 0, 0,
		trb_slot_id | trb_ep_index | type, false);

	if (retval < 0)
		USB_OFFLOAD_ERR("ERROR queuing reset endpoint for slot %d ep_index %d, %d\n",
			slot_id, ep_index, retval);

	return retval;
}

static int xhci_mtk_queue_set_deq_ptr(struct xhci_hcd *xhci, struct xhci_command *command,
	u32 slot_id, u32 ep_index, dma_addr_t new_deq, int new_cycle)
{
	u32 stream_id = 0; /* WA: force it to 0 */
	u32 trb_sct = 0;
	int retval;

	/* in case we need stream_id someday */
	/*if (stream_id)
		trb_sct = SCT_FOR_TRB(SCT_PRI_TR);*/

	retval = xhci_vendor_queue_command_(xhci, command,
		lower_32_bits(new_deq) | trb_sct | new_cycle,
		upper_32_bits(new_deq),
		STREAM_ID_FOR_TRB(stream_id), SLOT_ID_FOR_TRB(slot_id) |
		EP_INDEX_FOR_TRB(ep_index) | TRB_TYPE(TRB_SET_DEQ), false);

	if (retval < 0)
		USB_OFFLOAD_ERR("ERROR queuing set TR Deq Ptr for slot %d ep_index %d, %d\n",
			slot_id, ep_index, retval);

	return retval;
}

static int xhci_mtk_move_deq(struct xhci_hcd *xhci, struct xhci_virt_ep *ep,
	struct xhci_ring *ep_ring, dma_addr_t last_trb_on_td, dma_addr_t deq_ptr_sw)
{
	struct xhci_command *command = NULL;
	union xhci_trb *new_deq;
	struct xhci_segment *new_seg;
	dma_addr_t hw_dequeue;
	dma_addr_t finial_deq_addr;
	u32 slot_id = ep->vdev->slot_id;
	bool td_last_trb_found = false;
	bool cycle_found = false;
	unsigned long flags;
	int new_cycle;
	int ret;

	/* get current hw dequeu pointer */
	hw_dequeue = get_hw_dequeue_ptr(xhci, ep);
	new_cycle = (get_hw_dequeue_ptr(xhci, ep) & 0x1);

	/* new dequeue pointer from dsp */
	new_deq = xhci_mtk_dma_to_virt(ep_ring, &new_seg, deq_ptr_sw);
	if (!new_deq) {
		USB_OFFLOAD_ERR("deq_ptr_sw:0x%llx wasn't under ring\n", deq_ptr_sw);
		ret = -EINVAL;
		goto done;
	}

	USB_OFFLOAD_INFO("hw_dequeue:%llx new_cycle:%d last_trb_on_td:%llx deq_ptr_sw:%llx\n",
		hw_dequeue, new_cycle, last_trb_on_td, deq_ptr_sw);

	/* which segment does new dequeue pointer belong to */
	do {
		dma_addr_t dma;

		dma = xhci_trb_virt_to_dma_(new_seg, new_deq);
		if (!cycle_found || dma == (hw_dequeue & ~0xf))
			cycle_found = true;

		if (dma == last_trb_on_td)
			td_last_trb_found = true;

		if (cycle_found && trb_is_link(new_deq) && link_trb_toggles_cycle(new_deq))
			new_cycle ^= 0x1;

		next_trb(xhci, ep_ring, &new_seg, &new_deq);

	} while (!cycle_found || !td_last_trb_found);

	finial_deq_addr = xhci_trb_virt_to_dma_(new_seg, new_deq);
	if (finial_deq_addr == 0) {
		USB_OFFLOAD_ERR("Can't find dma of new dequeue ptr (deq_seg:0x%p deq_ptr:0x%p)\n",
			new_seg, new_deq);
		return -EINVAL;
	}

	USB_OFFLOAD_INFO("cycle_found:%d td_last_trb_found:%d\n", cycle_found, td_last_trb_found);
	USB_OFFLOAD_INFO("New TR dequeue ptr:(virt:0x%p dma:0x%llx) dcs:%d\n", new_deq, finial_deq_addr, new_cycle);

	if ((ep->ep_state & SET_DEQ_PENDING)) {
		USB_OFFLOAD_ERR("Set TR Deq already pending\n");
		return -EBUSY;
	}

	command = xhci_alloc_command_(xhci, true, GFP_ATOMIC);
	if (!command) {
		USB_OFFLOAD_ERR("Can't alloc Set TR Deq cmd\n");
		ret = -ENOMEM;
		goto done;
	}

	/* queue SET_TR_DEQ_PTR cmd to xHC */
	spin_lock_irqsave(&xhci->lock, flags);
	ret = xhci_mtk_queue_set_deq_ptr(xhci, command, slot_id, ep->ep_index, finial_deq_addr, new_cycle);
	if (ret < 0) {
		spin_unlock_irqrestore(&xhci->lock, flags);
		goto done;
	}
	ep->queued_deq_seg = new_seg;
	ep->queued_deq_ptr = new_deq;
	ep->ep_state |= SET_DEQ_PENDING; /* would be cleared upon SET_TR_DEQ_PTR done */
	xhci_ring_cmd_db_(xhci);
	spin_unlock_irqrestore(&xhci->lock, flags);

	/* wait SET_TR_DEQ_PTR done */
	wait_for_completion(command->completion);
	if (command->status == COMP_COMMAND_ABORTED ||
		command->status == COMP_COMMAND_RING_STOPPED) {
		USB_OFFLOAD_ERR("Timeout while waiting for setting TR Deq Ptr command\n");
		ret = -ETIME;
	}

done:
	if (command)
		xhci_free_command_(xhci, command);

	if (ret < 0)
		USB_OFFLOAD_ERR("ERROR setting TR Deq Ptr for slot %d ep_index %d, %d\n",
			slot_id, ep->ep_index, ret);

	return ret;
}


static int xhci_mtk_reset_halted_endpoint_sync(struct xhci_hcd *xhci, struct xhci_virt_ep *ep,
	enum xhci_ep_reset_type reset_type)
{
	struct xhci_command *command = NULL;
	u32 slot_id = ep->vdev->slot_id;
	unsigned long flags;
	int ret;

	if (ep->vdev->flags & VDEV_PORT_ERROR)
		return -ENODEV;

	if (ep->ep_state & EP_HALTED) {
		USB_OFFLOAD_ERR("Reset ep command for ep_index %d already pending\n", ep->ep_index);
		return 0;
	}

	command = xhci_alloc_command_(xhci, true, GFP_ATOMIC);
	if (!command) {
		ret = -ENOMEM;
		goto done;
	}

	/* queue RESET_ENDPOINT cmd to xHC */
	spin_lock_irqsave(&xhci->lock, flags);
	ret = xhci_mtk_queue_reset_ep(xhci, command, slot_id, ep->ep_index, reset_type);
	if (ret < 0) {
		spin_unlock_irqrestore(&xhci->lock, flags);
		goto done;
	}
	ep->ep_state |= EP_HALTED; /* would be cleared upon RESET_ENDPOINT done*/
	xhci_ring_cmd_db_(xhci);
	spin_unlock_irqrestore(&xhci->lock, flags);

	/* wait RESET_ENDPOINT done */
	wait_for_completion(command->completion);
	if (command->status == COMP_COMMAND_ABORTED ||
		command->status == COMP_COMMAND_RING_STOPPED) {
		USB_OFFLOAD_ERR("Timeout while waiting for reset endpoint command\n");
		ret = -ETIME;
	}

done:
	if (command)
		xhci_free_command_(xhci, command);

	if (ret < 0)
		USB_OFFLOAD_ERR("ERROR resetting halted endpoint for slot %d ep_index %d, %d\n",
			slot_id, ep->ep_index, ret);

	return ret;
}

static char *xhci_cmd_name[DSP_XHCI_CMD_NUM] = {
	"RESET HALTED EP",
	"SET TR DEQ"
};

int xhci_cmd_service_wait(int cmd, u32 timeout_ms)
{
	struct completion *cmd_sync;
	uint64_t t_start = ktime_get_ns();
	int retval;

	if (cmd < 0 || cmd >= DSP_XHCI_CMD_NUM) {
		USB_OFFLOAD_ERR("invalid cmd:%d\n", cmd);
		return -EINVAL;
	}

	cmd_sync = &dsp_cmd_sync[cmd];
	retval = !wait_for_completion_timeout(cmd_sync, msecs_to_jiffies(timeout_ms)) ?
		-ETIMEDOUT : 0;

	USB_OFFLOAD_INFO("%s to wait %lldns for %s\n", !retval ? "Success" : "Fail",
		ktime_get_ns() - t_start, xhci_cmd_name[cmd]);

	return retval;
}

static void xhci_mtk_cmd_req_handler(struct mtk_dsp_xhci_cmd *cmd_req)
{
	u32 slot = cmd_req->slot_id;
	u32 ep_index = cmd_req->ep_id - 1;
	u16 cc = cmd_req->event_cc;
	dma_addr_t last_trb_on_td = cmd_req->error_trb;
	dma_addr_t deq_ptr_sw = cmd_req->deq_ptr_sw;
	struct xhci_hcd *xhci = uodev->xhci;
	struct xhci_virt_device *vdev;
	struct xhci_virt_ep *ep;
	struct xhci_ep_ctx *ep_ctx;
	struct xhci_ring *ring;
	int retval = -EINVAL;
	char *cmd_name;
	bool need_ack = false;

	if (cmd_req->cmd >= DSP_XHCI_CMD_NUM) {
		USB_OFFLOAD_ERR("invalid cmd: %d\n", cmd_req->cmd);
		return;
	}
	cmd_name = xhci_cmd_name[cmd_req->cmd];
	reinit_completion(&dsp_cmd_sync[cmd_req->cmd]);

	USB_OFFLOAD_DBG("++ [%s] slot:%d ep:%d cc:0x%x last_trb_on_td:0x%llx deq_ptr_sw:0x%llx\n",
		cmd_name, slot, ep_index, cc, last_trb_on_td, deq_ptr_sw);

	if (!xhci_mtk_hcd_working(xhci)) {
		USB_OFFLOAD_INFO("Out of Service (xhc_state:0x%x)\n", xhci->xhc_state);
		goto respond;
	}

	if (unlikely(!xhci->devs[slot])) {
		USB_OFFLOAD_ERR("(slot:%u) virtual device is NULL\n", slot);
		goto respond;
	}

	vdev = xhci->devs[slot];
	ep = &xhci->devs[slot]->eps[ep_index];
	ep_ctx = xhci_get_ep_ctx__(xhci, vdev->out_ctx, ep_index);
	if (unlikely(!ep_ctx)) {
		USB_OFFLOAD_ERR("(slot:%u ep:%u) context is NULL\n", slot, ep_index);
		goto respond;
	}
	ring = xhci->devs[slot]->eps[ep_index].ring;

	USB_OFFLOAD_INFO("++ Start Handle [%s] for slot %d ep %d (ep_state:%d)\n",
		cmd_name, slot, ep_index, GET_EP_CTX_STATE(ep_ctx));

	switch (cmd_req->cmd) {
	case DSP_XHCI_CMD_RESET_HALTED_EP:
	{
		need_ack = true;
		if (GET_EP_CTX_STATE(ep_ctx) == EP_STATE_HALTED) {
			/* reset the halted endpoint */
			retval = xhci_mtk_reset_halted_endpoint_sync(xhci, ep, EP_HARD_RESET);
			if (retval < 0) {
				USB_OFFLOAD_ERR("Fail to reset halted endpoint (ep_state:%d)\n",
					GET_EP_CTX_STATE(ep_ctx));
				goto respond;
			}
			/* move dequeue pointer to pass error trb*/
			retval = xhci_mtk_move_deq(xhci, ep, ring, last_trb_on_td, deq_ptr_sw);
			if (retval < 0) {
				USB_OFFLOAD_ERR("Fail to move dequeue ptr (deq_ptr:0x%llx ep_state:%d)\n",
					le64_to_cpu(ep_ctx->deq) & ~0xf, GET_EP_CTX_STATE(ep_ctx));
				goto respond;
			}
		}
		break;
	}
	case DSP_XHCI_CMD_SET_TR_DEQ_PTR:
	{
		retval = xhci_mtk_move_deq(xhci, ep, ring, last_trb_on_td, deq_ptr_sw);
		if (retval < 0) {
			USB_OFFLOAD_ERR("Fail to move dequeue ptr (deq_ptr:0x%llx ep_state:%d)\n",
				le64_to_cpu(ep_ctx->deq) & ~0xf, GET_EP_CTX_STATE(ep_ctx));
			goto respond;
		}
		break;
	}
	default:
		USB_OFFLOAD_ERR("unknown cmd:%d!!\n", cmd_req->cmd);
		goto respond;
	}

	USB_OFFLOAD_INFO("-- Finish Handle [%s] for slot %d ep %d (ep_state:%d)\n",
		cmd_name, slot, ep_index, GET_EP_CTX_STATE(ep_ctx));

respond:
	cmd_req->result = retval < 0 ? 0xff : 0;
	xhci_mtk_cmd_ack_responder(cmd_req, need_ack);
	complete(&dsp_cmd_sync[cmd_req->cmd]);
	USB_OFFLOAD_DBG("--\n");
}

static union xhci_trb *xhci_mtk_dma_to_virt(struct xhci_ring *ring,
	struct xhci_segment **seg, dma_addr_t suspect)
{
	dma_addr_t seg_start, seg_end;
	u64 dma_offset, virt_offset;

	(*seg) = ring->first_seg;
	do {
		seg_start = (*seg)->dma;
		seg_end = (*seg)->dma + (USB_OFFLOAD_TRBS_PER_SEGMENT * sizeof(union xhci_trb));
		if (suspect >= seg_start && suspect < seg_end) {
			dma_offset = (u64)(suspect - seg_start);
			if ((dma_offset % sizeof(union xhci_trb)) == 0) {
				virt_offset = (dma_offset / sizeof(union xhci_trb));
				return &((*seg)->trbs[virt_offset]);
			}
		}
		(*seg) = (*seg)->next;
	} while ((*seg) && (*seg) != ring->first_seg);

	return NULL;
}

static bool trb_is_link(union xhci_trb *trb)
{
	return TRB_TYPE_LINK_LE32(trb->link.control);
}

static bool link_trb_toggles_cycle(union xhci_trb *trb)
{
	return le32_to_cpu(trb->link.control) & LINK_TOGGLE;
}

static bool last_trb_on_seg(struct xhci_segment *seg, union xhci_trb *trb)
{
	return trb == &seg->trbs[USB_OFFLOAD_TRBS_PER_SEGMENT - 1];
}

static void next_trb(struct xhci_hcd *xhci,
	struct xhci_ring *ring,
	struct xhci_segment **seg,
	union xhci_trb **trb)
{
	if (trb_is_link(*trb) || last_trb_on_seg(*seg, *trb)) {
		*seg = (*seg)->next;
		*trb = ((*seg)->trbs);
	} else {
		(*trb)++;
	}
}

static dma_addr_t get_hw_dequeue_ptr(struct xhci_hcd *xhci, struct xhci_virt_ep *ep)
{
	struct xhci_ep_ctx *ep_ctx;
	int ep_index = ep->ep_index;

	ep_ctx = xhci_get_ep_ctx__(xhci, ep->vdev->out_ctx, ep_index);
	if (unlikely(!ep_ctx)) {
		USB_OFFLOAD_ERR("(ep:%d) context is NULL\n", ep_index);
		return 0;
	}
	return le64_to_cpu(ep_ctx->deq);
}

void usb_offload_option_cmd_receiver(struct dsp_xhci_option *op)
{
	struct mtk_dsp_xhci_cmd cmd_req;

	cmd_req.cmd = PARSE_CMD_OPTION_CMD(op);
	cmd_req.slot_id = PARSE_CMD_OPTION_SLOT(op);
	cmd_req.ep_id = PARSE_CMD_OPTION_EP(op);
	cmd_req.event_cc = PARSE_CMD_OPTION_CC(op);
	cmd_req.error_trb = PARSE_CMD_OPTION_TRB(op);
	cmd_req.deq_ptr_sw = PAESE_CMD_OPRION_DEQ_PTR(op);

	if (cmd_req.slot_id >=  MAX_HC_SLOTS) {
		USB_OFFLOAD_ERR("invalid slot_id %d (max:%d)\n", cmd_req.slot_id, MAX_HC_SLOTS);
		return;
	}

	if (cmd_req.ep_id >= EP_CTX_PER_DEV) {
		USB_OFFLOAD_ERR("invalid ep_id %d (max:%d)\n", cmd_req.ep_id, EP_CTX_PER_DEV);
		return;
	}

	xhci_mtk_cmd_req_handler(&cmd_req);
}

static void xhci_mtk_cmd_ack_responder(struct mtk_dsp_xhci_cmd *cmd_ack, bool need_ack)
{
	struct dsp_xhci_option op = {
		.cmd = DSP_XHCI_A2D_CMD_ACK,
	};

	op.sub_cmd = FORMAT_CMD_OPTION_SUB_CMD(cmd_ack);
	op.param1 = FORMAT_CMD_OPTION_PARAM1(cmd_ack);
	op.param2 = FORMAT_CMD_OPTION_PARAM2(cmd_ack);

	if (usb_offload_sned_ipi_option(&op, need_ack) < 0)
		USB_OFFLOAD_ERR("Fail sending xHCI CMD ACK\n");
}

u32 xhci_mtk_ep_state(u32 slot, u32 ep)
{
	struct xhci_hcd *xhci = uodev->xhci;
	struct xhci_virt_device *virt_dev;
	struct xhci_ep_ctx *out_ep_ctx;

	virt_dev = xhci->devs[slot];
	if (!virt_dev)
		return 0xffff;

	out_ep_ctx = xhci_get_ep_ctx__(xhci, virt_dev->out_ctx, ep);
	if (!out_ep_ctx)
		return 0xffff;

	return GET_EP_CTX_STATE(out_ep_ctx);
}

int xhci_mtk_stop_endpoint(u32 slot, u32 ep)
{
	struct xhci_hcd *xhci = uodev->xhci;
	struct xhci_ep_ctx *out_ep_ctx;
	struct xhci_virt_device *virt_dev;
	int retval;

	if (!xhci_mtk_hcd_working(xhci)) {
		USB_OFFLOAD_INFO("Don't queue STOP_ENDPOINT, xhc_state:0x%x\n", xhci->xhc_state);
		return 0;
	}

	virt_dev = xhci->devs[slot];
	if (!virt_dev)
		return -EINVAL;

	out_ep_ctx = xhci_get_ep_ctx__(xhci, virt_dev->out_ctx, ep);
	if (out_ep_ctx == NULL || GET_EP_CTX_STATE(out_ep_ctx) != EP_STATE_RUNNING)
		return 0;

	retval = xhci_stop_endpoint_sync_(xhci, &virt_dev->eps[ep], 0, GFP_ATOMIC);
	if (!retval)
		USB_OFFLOAD_INFO("(slot%d ep%d)(ep_state:%d) Endpoint Stopped\n",
			slot, ep, xhci_mtk_ep_state(slot, ep));
	return retval;
}

bool xhci_mtk_hcd_working(struct xhci_hcd *xhci)
{
	return xhci->xhc_state & (XHCI_STATE_DYING | XHCI_STATE_HALTED | XHCI_STATE_REMOVING) ? false : true;
}
