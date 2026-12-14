/* SPDX-License-Identifier: GPL-2.0 or MIT */
/* Copyright 2024 ARM Limited. All rights reserved. */

/*
 * This is the Arbiter - VM protocol header.
 * It is a single source of implementation of the Arbiter - VM protocol and it
 * should be used by the modules implementing the communication channel between
 * the arbiter and the VM.
 */

#ifndef _PANTHOR_ARB_VM_PROTOCOL_H_
#define _PANTHOR_ARB_VM_PROTOCOL_H_

#include <linux/errno.h>
#include <linux/types.h>

/*
 * Protocol versioning
 */
#define MIN_SUPPORTED_VERSION 0x1
#define CURRENT_VERSION 0x1

/*
 * Arbiter to VM message IDs
 */
#define ARB_VM_GPU_STOP 0x01
#define ARB_VM_INIT 0x04

/*
 * VM to Arbiter message IDs
 */
#define VM_ARB_INIT 0x05
#define VM_ARB_GPU_REQUEST 0x08
#define VM_ARB_GPU_STOPPED 0x09

/*
 * Messages fields masks
 */
#define MESSAGE_ID_MASK 0xFF
#define ACK_MASK 0x1
#define VERSION_MASK 0x7F
#define REQUEST_MASK 0x1
#define PRIORITY_MASK 0x3
#define MAX_L2_SLICES_MASK 0xFF
#define MAX_CORE_MASK_MASK 0xFFFFFFFF

/*
 * Message field offsets
 */
#define FREQUENCY_OFFSET 8
#define VERSION_OFFSET 9
#define MAX_L2_SLICES_OFFSET 24
#define MAX_CORE_MASK_OFFSET 32
#define PRIORITY_OFFSET 8
#define ACK_OFFSET 8
#define REQUEST_OFFSET 16

/**
 * arb_vm_gpu_stop_build_msg() - Builds the ARB_VM_GPU_STOP message.
 * @payload:	Pointer to return the built message payload.
 *
 * Builds the ARB_VM_GPU_STOP message according to the definitions of the
 * VM-Arbiter protocol.
 *
 * Return: 0 if successful, otherwise a negative error code.
 */
static inline int arb_vm_gpu_stop_build_msg(u64 *payload)
{
	u8 msg_id = ARB_VM_GPU_STOP;

	if (!payload)
		return -EINVAL;

	*payload = msg_id;

	return 0;
}

/**
 * arb_vm_init_build_msg() - Builds the ARB_VM_INIT message.
 * @max_l2_slices:	Max of L2 slices that can be assigned to a partition.
 * @max_core_mask:	Largest core mask that can be assigned to a partition.
 * @payload:		Pointer to return the built message payload.
 * @ack:		True if this in response to receiving a VM_ARB_INIT
 *				message.
 * @version:		Protocol version to use.
 *
 * Builds the ARB_VM_INIT message according to the definitions of the
 * VM-Arbiter protocol.
 *
 * Return: 0 if successful, otherwise a negative error code.
 */
static inline int arb_vm_init_build_msg(u8 max_l2_slices, u32 max_core_mask, u8 ack,
					u8 version, u64 *payload)
{
	u8 msg_id = ARB_VM_INIT;
	u64 enc_msg;

	if (!payload)
		return -EINVAL;

	enc_msg = msg_id;
	enc_msg |= ((u64)ack & ACK_MASK) << ACK_OFFSET;
	enc_msg |= ((u64)version & VERSION_MASK) << VERSION_OFFSET;
	enc_msg |= ((u64)max_l2_slices & MAX_L2_SLICES_MASK) << MAX_L2_SLICES_OFFSET;
	enc_msg |= ((u64)max_core_mask & MAX_CORE_MASK_MASK) << MAX_CORE_MASK_OFFSET;

	*payload = enc_msg;

	return 0;
}

/**
 * vm_arb_init_build_msg() - Builds the VM_ARB_INIT message.
 * @payload:	Pointer to return the built message payload.
 * @ack:	True if this in response to receiving a ARB_VM_INIT
 *			message.
 * @version:	Protocol version to use.
 * @request:	True if requesting GPU access as a part of the handshake
 *
 * Builds the VM_ARB_INIT message according to the definitions of the
 * VM-Arbiter protocol.
 *
 * Return: 0 if successful, otherwise a negative error code.
 */
static inline int vm_arb_init_build_msg(u8 ack, u8 version, u8 request,
					u64 *payload)
{
	u8 msg_id = VM_ARB_INIT;
	u64 enc_msg;

	if (!payload)
		return -EINVAL;

	enc_msg = msg_id;
	enc_msg |= ((u64)ack & ACK_MASK) << ACK_OFFSET;
	enc_msg |= ((u64)version & VERSION_MASK) << VERSION_OFFSET;
	enc_msg |= ((u64)request & REQUEST_MASK) << REQUEST_OFFSET;

	*payload = enc_msg;

	return 0;
}

/**
 * vm_arb_gpu_request_build_msg() - Builds the VM_ARB_GPU_REQUEST message.
 * @priority:	The priority value that is part of the GPU_REQUEST message.
 * @payload:	Pointer to return the built message payload.
 *
 * Builds the VM_ARB_GPU_REQUEST message according to the definitions of the
 * VM-Arbiter protocol.
 *
 * Return: 0 if successful, otherwise a negative error code.
 */
static inline int vm_arb_gpu_request_build_msg(u8 priority, u64 *payload)
{
	u8 msg_id = VM_ARB_GPU_REQUEST;
	u64 enc_msg;

	if (!payload)
		return -EINVAL;

	enc_msg = msg_id;
	enc_msg |= ((u64)priority & PRIORITY_MASK) << PRIORITY_OFFSET;

	*payload = enc_msg;

	return 0;
}

/**
 * vm_arb_gpu_stopped_build_msg() - Builds the VM_ARB_GPU_STOPPED message.
 * @priority:	The priority value that is part of the GPU_STOPPED message.
 * @payload:	Pointer to return the built message payload.
 *
 * Builds the VM_ARB_GPU_STOPPED message according to the definitions of the
 * VM-Arbiter protocol.
 *
 * Return: 0 if successful, otherwise a negative error code.
 */
static inline int vm_arb_gpu_stopped_build_msg(u8 priority, u64 *payload)
{
	u8 msg_id = VM_ARB_GPU_STOPPED;
	u64 enc_msg;

	if (!payload)
		return -EINVAL;

	enc_msg = msg_id;
	enc_msg |= ((u64)priority & PRIORITY_MASK) << PRIORITY_OFFSET;

	*payload = enc_msg;

	return 0;
}

/**
 * get_msg_id() - Gets the message ID from the payload.
 * @payload:	Message payload.
 * @msg_id:	The pointer to return the message ID from the payload.
 *
 * Gets the message ID from the payload according to the definitions of the
 * VM-Arbiter protocol.
 *
 * Return: 0 if successful, otherwise a negative error code.
 */
static inline int get_msg_id(u64 *payload, u8 *msg_id)
{
	if (!payload || !msg_id)
		return -EINVAL;

	*msg_id = (u8)(*payload & MESSAGE_ID_MASK);

	return 0;
}

/**
 * get_msg_max_config() - Gets the message max config fields from the payload.
 * @payload:		Message payload.
 * @max_l2_slices:	Pointer to return the maximum number of L2 slices.
 * @max_core_mask:	Pointer to return the largest core mask.
 *
 * Gets the max config fields from the payload according to the definitions of
 * the VM-Arbiter protocol.
 *
 * Return: 0 if successful, otherwise a negative error code.
 */
static inline int get_msg_max_config(u64 *payload, u8 *max_l2_slices,
				     u32 *max_core_mask)
{
	if (!payload || !max_l2_slices || !max_core_mask)
		return -EINVAL;

	*max_l2_slices = (u8)((*payload >> MAX_L2_SLICES_OFFSET) & MAX_L2_SLICES_MASK);
	*max_core_mask = (u32)((*payload >> MAX_CORE_MASK_OFFSET) & MAX_CORE_MASK_MASK);

	return 0;
}

/**
 * get_msg_protocol_version() - Gets the protocol version field from the
 *                              payload.
 * @payload: Message payload.
 * @version: Pointer to return the message's protocol version.
 *
 * Gets the protocol version field from the payload according to the definitions
 * of the VM-Arbiter protocol. The result is undefined if the message is not a
 * ARB_VM_INIT or VM_ARB_INIT.
 *
 * Return: 0 if successful, otherwise a negative error code.
 */
static inline int get_msg_protocol_version(u64 *payload, u8 *version)
{
	if (!payload || !version)
		return -EINVAL;

	*version = (u8)((*payload >> VERSION_OFFSET) & VERSION_MASK);
	return 0;
}

/**
 * get_msg_init_ack() - Gets the ACK field from the payload.
 * @payload: Message payload.
 * @ack:     Pointer to return the message's ACK state.
 *
 * Gets the ACK field from the payload according to the definitions of the
 * VM-Arbiter protocol. The result is undefined if the message is not a
 * ARB_VM_INIT or VM_ARB_INIT.
 *
 * Return: 0 if successful, otherwise a negative error code.
 */
static inline int get_msg_init_ack(u64 *payload, u8 *ack)
{
	if (!payload || !ack)
		return -EINVAL;

	*ack = (u8)((*payload >> ACK_OFFSET) & ACK_MASK);
	return 0;
}

#endif /* _PANTHOR_ARB_VM_PROTOCOL_ */
