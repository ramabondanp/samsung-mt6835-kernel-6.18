// SPDX-License-Identifier: GPL-2.0+
// Copyright (c) 2024 MediaTek Inc.
// mtk-dsp-utils: auto adsp path mbrain functions

#include <linux/slab.h>
#include <asm/arch_timer.h>
#include <linux/sched/clock.h>
#include "mtk-dsp-utils-auto.h"
#include <linux/kthread.h>
#include <linux/kfifo.h>

#define MBRAIN_ADSPA_DB_SIZE 0x9000
#define MBRAIN_ADSPB_DB_SIZE 0x3000
#define DB_DATA_SIZE sizeof(struct db_data)
#define NOISE_DB_BUFFER_SIZE (20 * sizeof(struct db_data) * 6 * 6)
#define MAX_AUDIO_EVENT_COUNT 16

static struct db_buffer noise_db;
static bool _mbrain_audio_enable = true;
static struct dsp_buffer dsp_mbrain_buffer[ADSP_CORE_TOTAL];
static void (*mtksnd_notify_callback)(int type, uint64_t stime, uint64_t etime);
struct task_struct *mbran_audio_task;
struct completion wait_info_completion;
DECLARE_KFIFO(audio_event_queue, struct mbrain_audio_queue, MAX_AUDIO_EVENT_COUNT);

static int mbrain_audio_task_loop(void *arg)
{
	int ret = 0;
	uint64_t trigger_time = 0;
	uint64_t notify_time = 0;
	struct mbrain_audio_queue audio_event;

	while (!kthread_should_stop())  {
		//wait here;
		ret = wait_for_completion_interruptible(&wait_info_completion);
		if (ret != 0) {
			pr_info("[MbAudio]%s() wait_for_completion_interruptible ret:%d\n",
					__func__, ret);
			continue;
		}
		ret = kfifo_get(&audio_event_queue, &audio_event);
		if (ret != 0) {
			trigger_time = audio_event.time;
			notify_time = get_time_ns();
			if (mtksnd_notify_callback)
				mtksnd_notify_callback(audio_event.event_type, trigger_time, notify_time);
		}
	}
	return 0;
}

int mtksnd_mbrain_init(void)
{
	int ret = 0;

	noise_db.buffer = kmalloc(NOISE_DB_BUFFER_SIZE + MBRAIN_ADSPA_DB_SIZE + MBRAIN_ADSPB_DB_SIZE,
		GFP_KERNEL);
	if (!noise_db.buffer) {
		ret = -1;
		pr_info("%s allocate noise buffer fail\n", __func__);
	} else {
		memset(noise_db.buffer, 0, NOISE_DB_BUFFER_SIZE);
	}
	noise_db.size = NOISE_DB_BUFFER_SIZE;
	noise_db.write_pos = 0;
	noise_db.data_size = 0;

	spin_lock_init(&noise_db.lock);
	INIT_KFIFO(audio_event_queue);
	init_completion(&wait_info_completion);
	mbran_audio_task = kthread_create(mbrain_audio_task_loop, NULL, "mbrain_audio_task");
	ret = PTR_ERR_OR_ZERO(mbran_audio_task);
	if (ret) {
		pr_info("%s create mbrain_audio_task_loop fail\n", __func__);
		return ret;
	}

	wake_up_process(mbran_audio_task);
	return ret;
}
EXPORT_SYMBOL(mtksnd_mbrain_init);

void mtksnd_mbrain_uninit(void)
{
	if (mbran_audio_task)
		kthread_stop(mbran_audio_task);
	kfree(noise_db.buffer);
}
EXPORT_SYMBOL(mtksnd_mbrain_uninit);

int mtksnd_mbrain_enable(bool mbrain_audio_enable)
{
	int ret = 0;

	if (_mbrain_audio_enable == mbrain_audio_enable)
		return ret;

	_mbrain_audio_enable = mbrain_audio_enable;
	return ret;
}
EXPORT_SYMBOL(mtksnd_mbrain_enable);

bool mtksnd_mbrain_enable_get(void)
{
	return _mbrain_audio_enable;
}
EXPORT_SYMBOL(mtksnd_mbrain_enable_get);

uint64_t get_time_ns(void)
{
	uint64_t cntvct;
	uint64_t cntfrq;
	uint64_t time_ns;

	if (!_mbrain_audio_enable)
		return 0;

	cntvct = __arch_counter_get_cntvct();
	cntfrq = arch_timer_get_cntfrq();
	time_ns = cntvct * 1000ULL / (cntfrq / 1000000ULL);

	return time_ns;
}
EXPORT_SYMBOL(get_time_ns);

int mtksnd_mbrain_write_db_data(uint32_t id, uint32_t pos,
	uint64_t stime, uint64_t etime, uint64_t count)
{
	struct db_buffer *current_data = NULL;
	size_t write_pos = 0;
	size_t buffer_size = 0;
	void *data_buf = NULL;
	struct db_data tmp_data = {0};
	size_t one_db_size = sizeof(struct db_data);
	unsigned long flags;

	if (!_mbrain_audio_enable)
		return 0;

	tmp_data.index = (((id & 0xff) << 1) | 0x1 | (pos << 9)) & 0xffff;
	tmp_data.stime = stime;
	tmp_data.etime = etime;
	tmp_data.count = count;

	current_data = &noise_db;
	if (current_data->buffer == NULL) {
		pr_info("[Mbrain]%s noise buffer is NULL", __func__);
		return 0;
	}

	spin_lock_irqsave(&current_data->lock, flags);
	write_pos = current_data->write_pos;
	buffer_size = current_data->size;
	data_buf = current_data->buffer;
	if (write_pos + one_db_size >= buffer_size) {
		memcpy(data_buf + write_pos, (void *)&tmp_data, buffer_size - write_pos);
		memcpy(data_buf, (void *)((uint32_t)&tmp_data + buffer_size - write_pos),
			one_db_size - (buffer_size - write_pos));
		current_data->write_pos = one_db_size - (buffer_size - write_pos);

	} else {
		memcpy(data_buf + write_pos, (void *)&tmp_data, one_db_size);
		current_data->write_pos = write_pos + one_db_size;
	}
	current_data->data_size += one_db_size;
	if (current_data->data_size > buffer_size)
		current_data->data_size = buffer_size;

	spin_unlock_irqrestore(&current_data->lock, flags);

	return 0;
}
EXPORT_SYMBOL(mtksnd_mbrain_write_db_data);

static uint32_t mtksnd_mbrain_copy_dspbuffer_to_mbrain(void)
{
	int i;
	unsigned char *DestAddr;
	unsigned char *SrcAddr;
	uint32_t total_copy_size = 0;

	for (i = 0; i < ADSP_CORE_TOTAL; i++) {
		SrcAddr = dsp_mbrain_buffer[i].dsp_vir_addr;
		DestAddr = noise_db.buffer + NOISE_DB_BUFFER_SIZE +  MBRAIN_ADSPA_DB_SIZE * i;
		memcpy(DestAddr, SrcAddr, dsp_mbrain_buffer[i].db_data_size);
		total_copy_size += dsp_mbrain_buffer[i].db_data_size;
		pr_info("%s core:%d src:%p, dest:%p\n",
			__func__, i, SrcAddr, DestAddr);
	}
	return total_copy_size;
}

void mtksnd_mbrain_get_db_data(int data_type, uint64_t *db_data_addr, uint32_t *db_data_size)
{
	uint32_t dsp_copy_size = 0;

	switch (data_type) {
	case VIRTSND_NOISE_DATA:
	case VIRTSND_TIMESTAMP_DATA:
		dsp_copy_size = mtksnd_mbrain_copy_dspbuffer_to_mbrain();
		*db_data_addr = (uint64_t)noise_db.buffer;
		*db_data_size = NOISE_DB_BUFFER_SIZE + dsp_copy_size;
		break;
	default:
		pr_info("unsupported type %d", data_type);
		break;
	}
}
EXPORT_SYMBOL(mtksnd_mbrain_get_db_data);

void mtksnd_mbrain_set_dsp_buffer_info(uint32_t core_id,
	unsigned char *dsp_vir_addr, uint64_t db_data_size)
{
	if (dsp_vir_addr == NULL) {
		pr_info("%s dsp vir addr is invalid\n", __func__);
		return;
	}

	if (core_id >= ADSP_CORE_TOTAL) {
		pr_info("%s error core_id: %d\n", __func__, core_id);
		return;
	}
	dsp_mbrain_buffer[core_id].dsp_vir_addr = dsp_vir_addr;
	dsp_mbrain_buffer[core_id].db_data_size = db_data_size;

	pr_info("%s core_id=%d, dsp_vir_addr %p,  db_data_size %llu\n",
		__func__, core_id, dsp_vir_addr, db_data_size);
	if (core_id == 0 && db_data_size > MBRAIN_ADSPA_DB_SIZE) {
		pr_info("%s core_id=%d, db_data_size  is over limit %llu\n",
			__func__, core_id, db_data_size);
		dsp_mbrain_buffer[core_id].db_data_size = MBRAIN_ADSPA_DB_SIZE;
	}

	if (core_id == 1 && db_data_size > MBRAIN_ADSPB_DB_SIZE) {
		pr_info("%s core_id=%d, db_data_size  is over limit %llu\n",
			__func__, core_id, db_data_size);
		dsp_mbrain_buffer[core_id].db_data_size = MBRAIN_ADSPB_DB_SIZE;
	}
}
EXPORT_SYMBOL(mtksnd_mbrain_set_dsp_buffer_info);

int mtksnd_mbrain_register(void (*callback)(int type, uint64_t stime, uint64_t etime))
{
	mtksnd_notify_callback = callback;
	pr_info("MBrain Audio %s", __func__);

	return 0;
}
EXPORT_SYMBOL(mtksnd_mbrain_register);

int mtksnd_mbrain_unregister(void)
{
	pr_info("MBrain Audio %s", __func__);
	mtksnd_notify_callback = NULL;
	return 0;
}
EXPORT_SYMBOL(mtksnd_mbrain_unregister);

int mtksnd_mbrain_event_trigger(int event_type)
{
	uint64_t trigger_time = 0;
	int ret = 0;
	struct mbrain_audio_queue audio_event;

	pr_info("%s Mbrain Audio trigger hfp fail event\n", __func__);
	trigger_time = get_time_ns();
	audio_event.event_type = event_type;
	audio_event.time = trigger_time;
	ret = kfifo_put(&audio_event_queue, audio_event);
	if (ret == 0)
		pr_info("[MbAudio]%s() kfifo full\n", __func__);
	else
		complete(&wait_info_completion);
	return 0;
}
EXPORT_SYMBOL(mtksnd_mbrain_event_trigger);
