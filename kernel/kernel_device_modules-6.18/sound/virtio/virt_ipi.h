/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2024 MediaTek Inc.
 * virt-ipi: Virtio ipi device
 */
#ifndef VIRT_IPI_H
#define VIRT_IPI_H
#include <sound/control.h>
#include <linux/device.h>
#include <linux/kfifo.h>
#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
#include "virtio-adsp.h"
#endif

#define VIRT_IPI_KCTL "audio ipi"
#define MAX_VADSP_DUMP_QUEUE_SIZE 16
#define VADSP_DUMP_RINGBUFFER_INFO_SIZE 16

void virt_ipi_set_kctl(struct snd_kcontrol *kctl);
int create_virt_ipi_device(void);
int virt_ipi_alloc_dram(struct device *dev);
void virt_ipi_dma_msg_write(struct adsp_ipi_event *dump_info);

void virt_ipi_clear_kctl(void);
#endif

