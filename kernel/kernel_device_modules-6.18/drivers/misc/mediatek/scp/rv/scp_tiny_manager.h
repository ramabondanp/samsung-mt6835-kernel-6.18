/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2025 MediaTek Inc.
 *
 * tinySDK Character Device Driver Header
 */

#ifndef __SCP_TINY_MANAGER_H__
#define __SCP_TINY_MANAGER_H__

#include <linux/ioctl.h>
#include <linux/types.h>

/* IOCTL commands */
#define TINY_IOCTL_MAGIC 'T'

/* Get endpoint ID */
#define TINY_IOCTL_GET_ENDPOINT_ID	_IOR(TINY_IOCTL_MAGIC, 0x01, uint32_t)

#define	SCP_TINY_MANAGER_UNINIT 0 /* b00 */
#define	SCP_TINY_MANAGER_STOP   1 /* b01 */
#define	SCP_TINY_MANAGER_START  3 /* b11 */

/* Subscribe to event types */
struct tiny_subscribe_req {
	uint32_t event_types[8];
	uint32_t count;
};
#define TINY_IOCTL_SUBSCRIBE		_IOW(TINY_IOCTL_MAGIC, 0x02, struct tiny_subscribe_req)

/* Get SCP status */
#define TINY_IOCTL_GET_STATUS		_IOR(TINY_IOCTL_MAGIC, 0x03, uint32_t)

/* Update model input data */
struct tiny_model_io_req {
	void __user *data;       /* User buffer pointer */
	int32_t fd;              /* NPU fd allocated by eNPU server */
};
#define TINY_IOCTL_UPDATE_MODEL_INPUT	_IOW(TINY_IOCTL_MAGIC, 0x04, struct tiny_model_io_req)

/* Get model output data */
#define TINY_IOCTL_GET_MODEL_OUTPUT	_IOWR(TINY_IOCTL_MAGIC, 0x05, struct tiny_model_io_req)

/* Get msg channel buffer size (from DTS SCP_TINY_TO_MEM_ID) */
#define TINY_IOCTL_GET_BUFFER_SIZE	_IOR(TINY_IOCTL_MAGIC, 0x06, uint32_t)

/* Get NP-MICRO IO buffer size (from DTS SCP_NP_MICRO_IN_OUT_MEM_ID) */
#define TINY_IOCTL_GET_MODEL_IO_SIZE	_IOR(TINY_IOCTL_MAGIC, 0x07, uint32_t)

int scp_tiny_manager_init(void);
void scp_tiny_manager_exit(void);
#endif /* __SCP_TINY_MANAGER_H__ */
