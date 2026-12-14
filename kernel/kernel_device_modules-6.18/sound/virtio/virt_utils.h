/* SPDX-License-Identifier: GPL-2.0+
 * Copyright (c) 2024 MediaTek Inc.
 * virt-adsp: Virtio adsp device
 */
#ifndef VIRT_UTILS_H
#define VIRT_UTILS_H
#include <sound/control.h>
#include "virtio_card.h"

enum {
	VIRTSND_LATENCY_DATA,
	VIRTSND_NOISE_DATA,
	VIRTSND_TIMESTAMP_DATA,
};


enum {
	VIRTSND_PCM_OPEN = 1,
	VIRTSND_PCM_HW_PARAMS = 2,
	VIRTSND_PCM_PREPARE = 3,
	VIRTSND_PCM_TRIGGER = 4,
	VIRTSND_PCM_COPY_USER = 12,
	VIRTSND_IRQ_HANDLER = 13,
	ADSP_EVENT_DONE = 14,
	VADSP_IRQ_EVENT_HANDLER = 15,
	ELAPSE_TASK_LOOP = 16,
	VIRTIO_ADSP_COPY_PCM_DL = 17,
	VIRTIO_ADSP_COPY_PCM_UL = 18,
	VIRTSND_TIMER_IRQ_HANDLER = 26,
	VIRTSND_TIMER_WORK_FUNCTION = 27,
	VIRTSND_CONTROL_MSG_DURATION = 41,
	ADSP_REQUEST_DONE = 42
};

struct db_buffer {
	void *buffer;
	size_t write_pos;
	size_t size;
	size_t data_size;
	spinlock_t lock;
};

struct noise_db_data {
	uint64_t index;
	uint64_t stime;
	uint64_t etime;
	uint64_t count;
};

struct latency_db_data {
	uint64_t index;
	uint64_t stime1;
	uint64_t etime1;
	uint64_t stime2;
	uint64_t etime2;
};

int virtsnd_mbrain_init(void);
void virtsnd_mbrain_uninit(void);
int virtsnd_mbrain_enable(bool mbrain_audio_enable);
int virtsnd_mbrain_write_noise_data(bool is_pcm, uint32_t id,
		uint32_t pos, uint64_t stime, uint64_t etime, uint64_t count);
int virtsnd_mbrain_write_latency_data(uint32_t id, uint32_t pos,
		uint64_t stime1, uint64_t etime1, uint64_t stime2, uint64_t etime2);
void virtsnd_mbrain_get_db_data(int data_type,
		uint64_t *db_data_addr, uint32_t *db_data_size);
uint64_t get_time_ns(void);
void virtsnd_kctrl_guest_set(struct virtio_snd_ctl_info *kinfo,
		struct snd_ctl_elem_value *uvalue);
int virtsnd_mbrain_register(void (*callback)(uint64_t id, uint64_t stime, uint64_t etime, uint64_t level));
int virtsnd_mbrain_unregister(void);
int virtsnd_mbrain_event_trigger(uint64_t id, uint64_t stime, uint64_t etime, uint64_t level);
#endif

