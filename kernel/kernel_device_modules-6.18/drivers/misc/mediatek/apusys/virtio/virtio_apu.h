/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#ifndef __VIRTIO_APU_PROTO_H__
#define __VIRTIO_APU_PROTO_H__

#include "apu.h"
#include "apu_mbox.h"

typedef void (*virtio_apu_ipi_int_handler_ptr)(struct apu_mbox_hdr hdr);
struct virtio_apu_platform_fp {
	virtio_apu_ipi_int_handler_ptr virtio_apu_handler;
};

void virtio_apu_set_fp(struct virtio_apu_platform_fp *apu_platform);
int virtio_apu_ipi_send(struct apu_mbox_hdr hdr);

#endif
