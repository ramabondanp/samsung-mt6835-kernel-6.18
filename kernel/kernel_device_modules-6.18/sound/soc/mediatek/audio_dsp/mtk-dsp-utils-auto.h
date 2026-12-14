/* SPDX-License-Identifier: GPL-2.0+
 * Copyright (c) 2024 MediaTek Inc.
 * mtk-dsp-utils: auto adsp path mbrain functions
 */
#ifndef MTK_DSP_UTILS_AUTO_H
#define MTK_DSP_UTILS_AUTO_H
#include <sound/control.h>
#include <adsp_helper.h>

enum {
	HFP_UNDERFLOW,
	AUDIO_ABNORMAL
};

enum {
	VIRTSND_LATENCY_DATA,
	VIRTSND_NOISE_DATA,
	VIRTSND_TIMESTAMP_DATA,
};

enum {
	AUDIO_IRQ_HANDLER = 19,
	NOTIFY_ADSP_EVENT_BY_WORKER = 20,
	VHOST_ADSP_HANDLE_HOST_KICK = 21,
	HANDLE_ADSP_REQUEST_GET_PTR = 22,
	HANDLE_ADSP_REQUEST_DL_COPY = 23,
	HANDLE_ADSP_REQUEST_UL_COPY = 24,
	NOTIFY_ADSP_EVENT_RECOVERY = 43,
	NOTIFY_ADSP_EVENT_DUMP = 51
};

struct db_buffer {
	void *buffer;
	size_t write_pos;
	size_t size;
	size_t data_size;
	spinlock_t lock;
};

struct db_data {
	uint64_t index;
	uint64_t stime;
	uint64_t etime;
	uint64_t count;
};

struct dsp_buffer {
	unsigned char *dsp_vir_addr;
	uint64_t db_data_size;
};

struct mbrain_audio_queue {
	int event_type;
	unsigned long long time;
};

int mtksnd_mbrain_enable(bool mbrain_audio_enable);
bool mtksnd_mbrain_enable_get(void);
int mtksnd_mbrain_write_db_data(uint32_t id, uint32_t pos, uint64_t stime,
	uint64_t etime, uint64_t count);
void mtksnd_mbrain_get_db_data(int data_type, uint64_t *db_data_addr, uint32_t *db_data_size);
uint64_t get_time_ns(void);
int mtksnd_mbrain_init(void);
void mtksnd_mbrain_uninit(void);
void mtksnd_mbrain_set_dsp_buffer_info(uint32_t core_id, unsigned char *dsp_vir_addr, uint64_t db_data_size);
int mtksnd_mbrain_register(void (*callback)(int type, uint64_t stime, uint64_t etime));
int mtksnd_mbrain_unregister(void);
int mtksnd_mbrain_event_trigger(int event_type);
#endif
