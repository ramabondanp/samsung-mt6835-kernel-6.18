// SPDX-License-Identifier: GPL-2.0
//
// Copyright (c) 2025 MediaTek Inc.

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <linux/fs.h>
#include <linux/file.h>
#include <linux/uaccess.h>
#include <linux/kthread.h>

#include "mtk_cam-tuning.h"
#include "mtk_cam-tuning-util.h"

#ifdef ENABLE_READ_OIS
#include "hf_manager.h"
#endif

#define UTIL_MANAGER_MAX_COUNT 2
#define CAM_SENSOR_IDX_WIDE 2
#define CAM_SENSOR_IDX_TELE 4
#define MAX_READ_SIZE 5
#define IDX_HALL_X 4
#define IDX_HALL_Y 5

int debug_opt;
module_param(debug_opt, int, 0644);
MODULE_PARM_DESC(debug_opt, "debug log flag for tuning module");

struct tuning_util {
	int cam_sensor_idx;
	int ois_sensor_type;
	struct ois_ring_buffer ois_data_buffer;
#ifdef ENABLE_READ_OIS
	struct task_struct *read_ois_task;
	struct hf_manager_event thread_read_data[MAX_READ_SIZE];
	struct hf_client *client;
	struct sensor_info info;
#endif
};

struct tuning_util_manager {
	struct tuning_util *object[UTIL_MANAGER_MAX_COUNT];
} util_manager;

static int sensor_idx_to_util_idx(int sensor_idx)
{
	switch(sensor_idx) {
	case CAM_SENSOR_IDX_WIDE:
		return 0;
	case CAM_SENSOR_IDX_TELE:
		return 1;
	default:
		pr_warn("%s: mapping to util for id(%d) is not implemented",
			__func__, sensor_idx);
		return -EINVAL;
	}
}

#ifdef ENABLE_READ_OIS
static int sensor_idx_to_hf_ois_type(int sensor_idx)
{
	switch (sensor_idx) {
	case CAM_SENSOR_IDX_WIDE:
		return SENSOR_TYPE_OIS;
	case CAM_SENSOR_IDX_TELE:
		return SENSOR_TYPE_OIS1;
	default:
		pr_warn("%s: mapping to ois for id(%d) is not implemented",
			__func__, sensor_idx);
		return -EINVAL;
	}
}
#endif

static struct tuning_util *get_util_instance(int sensor_idx)
{
	int util_idx = sensor_idx_to_util_idx(sensor_idx);

	if (util_idx < 0 || util_idx >= UTIL_MANAGER_MAX_COUNT) {
		pr_warn("%s: Invalid id(%d) get idx(%d)\n",
			__func__, sensor_idx, util_idx);
		return NULL;
	}
	if (util_manager.object[util_idx] == NULL) {
		util_manager.object[util_idx] =
			kzalloc(sizeof(struct tuning_util), GFP_KERNEL);
		if (!util_manager.object[util_idx]) {
			pr_err("%s: failed to kzalloc", __func__);
			return NULL;
		}
		util_manager.object[util_idx]->cam_sensor_idx = sensor_idx;
	}
	if (util_manager.object[util_idx]->cam_sensor_idx != sensor_idx) {
		pr_err("%s: id(%d) and id(%d), is mapped to the same util\n",
			__func__, util_manager.object[util_idx]->cam_sensor_idx,
			sensor_idx);
		return NULL;
	}
	return util_manager.object[util_idx];
}

static void release_util_instance(int sensor_idx)
{
	int util_idx = sensor_idx_to_util_idx(sensor_idx);

	if (util_idx < 0 || util_idx >= UTIL_MANAGER_MAX_COUNT) {
		pr_warn("%s: Invalid id(%d) get idx(%d)\n",
			__func__, sensor_idx, util_idx);
		return;
	}
	kfree(util_manager.object[util_idx]);
	util_manager.object[util_idx] = NULL;
}

void mtk_cam_tuning_util_clean_up(void)
{
	int i = 0;

	for (i = 0; i < UTIL_MANAGER_MAX_COUNT; i++)
		if (util_manager.object[i] != NULL) {
			kfree(util_manager.object[i]);
			util_manager.object[i] = NULL;
		}
}

static void init_ring_buffer(struct ois_ring_buffer *pBuf)
{
	pBuf->data_count = 0;
	pBuf->cur_idx = 0;
	pBuf->head = 0;
	pBuf->tail = MTK_OIS_RING_BUF_PREV_IDX(0);
}

#ifdef ENABLE_READ_OIS
/* dequeue / enqueue no full/empty check for performance */
static void dequeue(struct ois_ring_buffer *pBuf)
{
	pBuf->data_count--;
	pBuf->head = MTK_OIS_RING_BUF_NEXT_IDX(pBuf->head);
}

static void enqueue(struct ois_ring_buffer *pBuf, struct ois_data *ent)
{
	pBuf->data[pBuf->cur_idx] = *ent;
	pBuf->tail = pBuf->cur_idx;
	pBuf->cur_idx = MTK_OIS_RING_BUF_NEXT_IDX(pBuf->cur_idx);
	pBuf->data_count++;
}

static void enqueue_sensor_data(struct ois_ring_buffer *pBuf,
				struct ois_data *ent)
{
	if (ois_ring_buffer_is_full(pBuf))
		dequeue(pBuf);
	enqueue(pBuf, ent);
}

static void
event_to_ois_data(struct ois_data *data, struct hf_manager_event *event)
{
	data->timestamp = event->timestamp;
	data->x = event->word[IDX_HALL_X];
	data->y = event->word[IDX_HALL_Y];
}

static int read_ois(void *arg)
{
	int i = 0;
	int size = 0;
	struct ois_data ent;
	struct tuning_util *util = (struct tuning_util *)arg;

	if (!util) {
		pr_err("%s: util is NULL\n", __func__);
		return -EINVAL;
	}
	if (!util->client) {
		pr_err("%s: NULL client\n", __func__);
		return -EINVAL;
	}

	while (!kthread_should_stop()) {
		size = hf_client_poll_sensor_timeout(util->client,
				util->thread_read_data,
				ARRAY_SIZE(util->thread_read_data),
				msecs_to_jiffies(500));
		if (size <= 0){
			pr_info("%s: id(%d) type(%d) poll sensor ret (%d)\n",
				__func__, util->cam_sensor_idx,
				util->ois_sensor_type,
				size);
			continue;
		}

		for (i = 0; i < size; i++) {
			event_to_ois_data(&ent, &util->thread_read_data[i]);
			enqueue_sensor_data(&(util->ois_data_buffer), &ent);
			if (!debug_opt)
				continue;
			pr_debug("(%d)origin thread read data[%d,%lld,%d,%d]\n",
				util->cam_sensor_idx,
				util->thread_read_data[i].sensor_type,
				util->thread_read_data[i].timestamp,
				util->thread_read_data[i].word[IDX_HALL_X],
				util->thread_read_data[i].word[IDX_HALL_Y]);
		}
	}
	return 0;
}
#endif

void mtk_cam_tuning_util_init(struct mtk_cam_tuning *param)
{
	struct tuning_util *util = get_util_instance(param->sensor_idx);
#ifdef ENABLE_READ_OIS
	int ret = 0;
	struct hf_manager_cmd cmd;
	struct hf_manager_batch *batch = NULL;
#endif

	if (!util) {
		pr_warn("%s: id(%d) get_util_instance fail\n",
			__func__, param->sensor_idx);
		return;
	}
#ifdef ENABLE_READ_OIS
	util->ois_sensor_type = sensor_idx_to_hf_ois_type(util->cam_sensor_idx);
	if (util->ois_sensor_type < 0) {
		pr_warn("%s: id(%d) sensor_idx_to_hf_ois_type fail, ret(%d)\n",
			__func__, util->cam_sensor_idx, util->ois_sensor_type);
		return;
	}
#endif
	init_ring_buffer(&(util->ois_data_buffer));
#ifdef ENABLE_READ_OIS
	if (util->client) {
		hf_client_destroy(util->client);
		util->client = NULL;
	}
	util->client = hf_client_create();
	if (!util->client) {
		pr_warn("%s: id(%d) type(%d) hf_client_create fail\n",
			__func__, util->cam_sensor_idx, util->ois_sensor_type);
		return;
	}
	ret = hf_client_find_sensor(util->client,
		(uint8_t)util->ois_sensor_type);
	if (ret < 0) {
		pr_warn("%s: id(%d) type(%d) hf_client_find_sensor fail\n",
			__func__, util->cam_sensor_idx, util->ois_sensor_type);
		return;
	}
	memset(&cmd, 0, sizeof(cmd));
	cmd.sensor_type = util->ois_sensor_type;
	cmd.action = HF_MANAGER_SENSOR_ENABLE;
	batch = (struct hf_manager_batch *)cmd.data;
	batch->delay = 1000000;//1ms
	batch->latency = 0;
	ret = hf_client_control_sensor(util->client, &cmd);
	if (ret < 0) {
		pr_warn("%s: (%d)(%d) hf_client_control_sensor fail ret(%d)\n",
			__func__, util->cam_sensor_idx, util->ois_sensor_type,
			ret);
		return;
	}
	ret = hf_client_get_sensor_info(util->client, util->ois_sensor_type,
		&(util->info));
	if (ret < 0) {
		pr_warn("%s: (%d)(%d) hf_client_get_sensor_info fail ret(%d)\n",
			__func__, util->cam_sensor_idx, util->ois_sensor_type,
			ret);
		return;
	}
	util->ois_data_buffer.gain = util->info.gain;
	if (debug_opt)
		pr_info("%s: id(%d) type(%d) gain(%u)",
			__func__, util->cam_sensor_idx, util->ois_sensor_type,
			util->ois_data_buffer.gain);
	if (util->read_ois_task) {
		kthread_stop(util->read_ois_task);
		util->read_ois_task = NULL;
	}
	util->read_ois_task =
		kthread_run(read_ois, util, "tuning_read_ois");
	if (IS_ERR(util->read_ois_task)) {
		pr_err("%s: id(%d) type(%d) Failed to create read_ois_task\n",
			__func__, util->cam_sensor_idx, util->ois_sensor_type);
		return;
	}
#endif
}

void mtk_cam_tuning_util_uninit(int sensor_idx)
{
	struct tuning_util *util = get_util_instance(sensor_idx);

	if (!util) {
		pr_warn("%s: id(%d) get_util_instance fail\n",
			__func__, sensor_idx);
		return;
	}
#ifdef ENABLE_READ_OIS
	if (util->read_ois_task) {
		kthread_stop(util->read_ois_task);
		util->read_ois_task = NULL;
	}
	if (util->client) {
		hf_client_destroy(util->client);
		util->client = NULL;
	}
#endif
	release_util_instance(sensor_idx);
}

struct ois_ring_buffer *get_ois_data(int sensor_idx)
{
	struct tuning_util *util = get_util_instance(sensor_idx);

	if (!util) {
		pr_warn("%s: id(%d) get_util_instance fail\n",
			__func__, sensor_idx);
		return NULL;
	}
	return &(util->ois_data_buffer);
}

static void print_buffer(struct ois_ring_buffer *pBuf, int sensor_idx)
{
	int i = 0;

	ois_ring_buffer_for_each(*pBuf, i) {
		pr_debug("(%d)[i = %d], ts(%lld), x(%d), y(%d)",
		sensor_idx, i, pBuf->data[i].timestamp,
		pBuf->data[i].x, pBuf->data[i].y);
	}
}

struct ois_code get_ois_mean(u64 start, u64 end, int sensor_idx)
{
	int count = 0;
	long long x = 0;
	long long y = 0;
	struct ois_code ois_data = {0};
	unsigned int i = 0;
	struct ois_ring_buffer *pBuf = get_ois_data(sensor_idx);

	if (!pBuf) {
		pr_warn("%s: id(%d) get_ois_data fail\n",
			__func__, sensor_idx);
		return ois_data;
	}

	if (debug_opt) {
		pr_info("(%d) start(%lld) end(%lld)\n", sensor_idx, start, end);
		print_buffer(pBuf, sensor_idx);
	}

	if (pBuf->data_count) {
		i = pBuf->cur_idx;
		do {
			i = MTK_OIS_RING_BUF_PREV_IDX(i);
			if (pBuf->data[i].timestamp < end) {
				count++;
				x += pBuf->data[i].x;
				y += pBuf->data[i].y;
			}
		} while (i != pBuf->head && pBuf->data[i].timestamp > start);
	}

	if (count == 0 && pBuf->data_count) {
		i = pBuf->cur_idx;
		do {
			i = MTK_OIS_RING_BUF_PREV_IDX(i);
			if (debug_opt)
				pr_debug("(%d)[%d] count(%d) ts(%lld)\n",
					sensor_idx, count,
					i, pBuf->data[i].timestamp);
			count++;
			x += pBuf->data[i].x;
			y += pBuf->data[i].y;
		} while (i != pBuf->head && count < 3);
	}

	if (count) {
		ois_data.ois_x = (x + count/2) / count;
		ois_data.ois_y = (y + count/2) / count;
	}
	ois_data.avaliable_data = count;

	if (debug_opt)
		pr_info("available data : %d\n", count);
	return ois_data;
}
