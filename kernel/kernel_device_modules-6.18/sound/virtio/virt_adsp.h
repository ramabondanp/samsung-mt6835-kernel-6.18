/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2024 MediaTek Inc.
 * virt-adsp: Virtio adsp device
 */
#ifndef VIRT_ADSP_H
#define VIRT_ADSP_H
#include <sound/control.h>

#define VIRT_ADSP_REG_FEATURE_KCTL "audio dsp reg feature"
#define VIRT_ADSP_QUERY_STATUS_KCTL "audio dsp query status"

void virt_adsp_set_reg_feature_kctl(struct snd_kcontrol *kctl);
void virt_adsp_set_query_status_kctl(struct snd_kcontrol *kctl);
int create_virt_adsp_device(void);
void send_adsp_recovery_event_to_hal(uint32_t cmd_type);
void virt_adsp_clear_reg_feature_kctl(void);
void virt_adsp_clear_query_status_kctl(void);
#endif

