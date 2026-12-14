// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2024 MediaTek Inc.
 * virt-utils: Virtio utils device
 */

#include <linux/slab.h>
#include <asm/arch_timer.h>
#include <linux/sched/clock.h>
#include "virt_utils.h"

#define LATENCY_DB_DATA_SIZE 40
#define LATENCY_DB_BUFFER_SIZE (5 * LATENCY_DB_DATA_SIZE * 6 * 14)
#define NOISE_DB_DATA_SIZE 32
#define NOISE_DB_BUFFER_SIZE (20 * NOISE_DB_DATA_SIZE * 6 * 14)

static bool _mbrain_audio_enable = true;
static struct db_buffer latency_db;
static struct db_buffer noise_db;
static void (*virtsnd_notify_callback)(uint64_t id, uint64_t stime, uint64_t etime, uint64_t level);

uint64_t  get_time_ns(void)
{
	uint64_t cntvct = 0;
	uint64_t cntfrq = 0;
	uint64_t time_ns = 0;

	if (!_mbrain_audio_enable)
		return 0;

	cntvct = __arch_counter_get_cntvct();
	cntfrq = arch_timer_get_cntfrq();
	time_ns = cntvct * 1000ULL / (cntfrq / 1000000ULL);

	return time_ns;
}

int virtsnd_mbrain_init(void)
{
	int ret = 0;

	latency_db.buffer = kmalloc(LATENCY_DB_BUFFER_SIZE, GFP_KERNEL);
	if (!latency_db.buffer) {
		ret = -1;
		pr_info("%s allocate latency buffer fail\n", __func__);
	} else {
		memset(latency_db.buffer, 0, LATENCY_DB_BUFFER_SIZE);
	}
	latency_db.size = LATENCY_DB_BUFFER_SIZE;
	latency_db.write_pos = 0;
	spin_lock_init(&latency_db.lock);

	noise_db.buffer = kmalloc(NOISE_DB_BUFFER_SIZE, GFP_KERNEL);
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

	return ret;
}
EXPORT_SYMBOL(virtsnd_mbrain_init);

void virtsnd_mbrain_uninit(void)
{
	kfree(latency_db.buffer);
	kfree(noise_db.buffer);
}
EXPORT_SYMBOL(virtsnd_mbrain_uninit);

int virtsnd_mbrain_enable(bool mbrain_audio_enable)
{
	int ret = 0;

	pr_info("%s mbrain_enable %d->%d",  __func__, _mbrain_audio_enable, mbrain_audio_enable);
	if (_mbrain_audio_enable == mbrain_audio_enable)
		return ret;

	_mbrain_audio_enable = mbrain_audio_enable;
	return ret;
}
EXPORT_SYMBOL(virtsnd_mbrain_enable);

int virtsnd_mbrain_write_noise_data(bool is_pcm, uint32_t id,
		uint32_t pos, uint64_t stime, uint64_t etime, uint64_t count)
{
	struct db_buffer *current_data = NULL;
	size_t write_pos = 0;
	size_t buffer_size = 0;
	void *data_buf = NULL;
	struct noise_db_data tmp_data;
	int pcm_bit = is_pcm ? 0 : 1;
	unsigned long flags;

	if (!_mbrain_audio_enable)
		return 0;

	tmp_data.index = (((id & 0xff) << 1) | pcm_bit | (pos << 9)) & 0xffff;
	tmp_data.stime = stime;
	tmp_data.etime = etime;
	tmp_data.count = count;

	current_data = &noise_db;
	if (current_data->buffer == NULL) {
		pr_info("[Mbrain] %s noise buffer is NULL", __func__);
		return 0;
	}

	spin_lock_irqsave(&current_data->lock, flags);
	write_pos = current_data->write_pos;
	buffer_size = current_data->size;
	data_buf = current_data->buffer;

	if (write_pos + NOISE_DB_DATA_SIZE >= buffer_size) {
		memcpy(data_buf + write_pos, (void *)&tmp_data, buffer_size - write_pos);
		memcpy(data_buf, (void *)((uint64_t)&tmp_data + buffer_size - write_pos),
				NOISE_DB_DATA_SIZE - (buffer_size - write_pos));
		current_data->write_pos = NOISE_DB_DATA_SIZE - (buffer_size -write_pos);

	} else {
		memcpy(data_buf + write_pos, (void *)&tmp_data, NOISE_DB_DATA_SIZE);
		current_data->write_pos = write_pos + NOISE_DB_DATA_SIZE;
	}
	current_data->data_size += NOISE_DB_DATA_SIZE;
	if (current_data->data_size > buffer_size)
		current_data->data_size = buffer_size;

	spin_unlock_irqrestore(&current_data->lock, flags);

	return 0;
}
EXPORT_SYMBOL(virtsnd_mbrain_write_noise_data);

int virtsnd_mbrain_write_latency_data(uint32_t id, uint32_t pos,
		uint64_t stime1, uint64_t etime1, uint64_t stime2, uint64_t etime2)
{
	struct db_buffer *current_data = NULL;
	size_t write_pos = 0;
	size_t buffer_size = 0;
	void *data_buf = NULL;
	struct latency_db_data tmp_data;
	unsigned long flags;
	unsigned int msg_id = 0;
	unsigned int msg_type = 0;

	if (!_mbrain_audio_enable)
		return 0;

	if (pos == VIRTSND_CONTROL_MSG_DURATION) {
		msg_id = (id >> 16) & 0xffff;
		msg_type = id & 0xffff;
		id = 0xfe;
	}

	tmp_data.index = ((((uint64_t)id & 0xff) << 1)
		| 0x0 | ((uint64_t)pos << 9) | ((uint64_t)msg_id << 16)
		| ((uint64_t)msg_type << 32)) & 0xffffffffffff;
	tmp_data.stime1 = stime1;
	tmp_data.etime1 = etime1;
	tmp_data.stime2 = stime2;
	tmp_data.etime2 = etime2;

	current_data = &latency_db;
	if (current_data->buffer == NULL) {
		pr_info("[Mbrain] %s latency buffer is NULL", __func__);
		return 0;
	}

	spin_lock_irqsave(&current_data->lock, flags);
	write_pos = current_data->write_pos;
	buffer_size = current_data->size;
	data_buf = current_data->buffer;

	if (write_pos + LATENCY_DB_DATA_SIZE >= buffer_size) {
		memcpy(data_buf + write_pos, (void *)&tmp_data, buffer_size - write_pos);
		memcpy(data_buf, (void *)((uint64_t)&tmp_data + buffer_size - write_pos),
				LATENCY_DB_DATA_SIZE - (buffer_size - write_pos));
		current_data->write_pos = LATENCY_DB_DATA_SIZE - (buffer_size -write_pos);

	} else {
		memcpy(data_buf + write_pos, (void *)&tmp_data, LATENCY_DB_DATA_SIZE);
		current_data->write_pos = write_pos + LATENCY_DB_DATA_SIZE;
	}
	current_data->data_size += LATENCY_DB_DATA_SIZE;
	if (current_data->data_size > buffer_size)
		current_data->data_size = buffer_size;
	spin_unlock_irqrestore(&current_data->lock, flags);

	return 0;
}
EXPORT_SYMBOL(virtsnd_mbrain_write_latency_data);

void virtsnd_mbrain_get_db_data(int data_type, uint64_t *db_data_addr, uint32_t *db_data_size)
{
	switch (data_type) {
	case VIRTSND_LATENCY_DATA:
		*db_data_addr = (uint64_t)latency_db.buffer;
		*db_data_size = latency_db.data_size;
		break;
	case VIRTSND_NOISE_DATA:
	case VIRTSND_TIMESTAMP_DATA:
		*db_data_addr = (uint64_t)noise_db.buffer;
		*db_data_size = noise_db.data_size;
		break;
	default:
		pr_info("unsupported type %d", data_type);
		break;
	}
}
EXPORT_SYMBOL(virtsnd_mbrain_get_db_data);

void virtsnd_kctrl_guest_set(struct virtio_snd_ctl_info *kinfo,
		struct snd_ctl_elem_value *uvalue)
{
	if (strcmp(kinfo->name, "audio_mbrain_enable") == 0) {
		bool mbrain_enable = (bool)cpu_to_le32(uvalue->value.integer.value[0]);

		virtsnd_mbrain_enable(mbrain_enable);
	}
}
EXPORT_SYMBOL(virtsnd_kctrl_guest_set);

int virtsnd_mbrain_register(void (*callback)(uint64_t id, uint64_t stime, uint64_t etime, uint64_t level))
{
	virtsnd_notify_callback = callback;
	pr_info("MBrain Audio %s", __func__);

	return 0;
}
EXPORT_SYMBOL(virtsnd_mbrain_register);

int virtsnd_mbrain_unregister(void)
{
	pr_info("MBrain Audio %s", __func__);

	return 0;
}
EXPORT_SYMBOL(virtsnd_mbrain_unregister);

int virtsnd_mbrain_event_trigger(uint64_t id, uint64_t stime, uint64_t etime, uint64_t level)
{
	pr_info("%s Mbrain Audio trigger msg timeout event level=%llu\n", __func__, level);
	if (virtsnd_notify_callback)
		virtsnd_notify_callback(id, stime, etime, level);
	else
		pr_info("%s MBrain Audio not register", __func__);

	return 0;
}
