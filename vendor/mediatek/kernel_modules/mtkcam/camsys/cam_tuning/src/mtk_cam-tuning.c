// SPDX-License-Identifier: GPL-2.0
//
// Copyright (c) 2025 MediaTek Inc.

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/file.h>
#include <linux/uaccess.h>
#include <linux/types.h>

#include "mtk_cam-tuning.h"
#include "mtk_cam-tuning-util.h"
#include "mtk_cam-tuning-debug.h"


static int ois_x[1]={2048}, ois_y[1]={2048}, ois_vector_size=1;
static int threshold = 3000000;//ns
static struct tuning_debug dbg;


void mtk_cam_tuning_init(struct mtk_cam_tuning *param)
{
	if (!param) {
		pr_warn("%s: param is Null", __func__);
		return;
	}
	if (debug_opt)
		pr_info("%s: sensor_idx(%d)\n", __func__, param->sensor_idx);
	mtk_cam_tuning_util_init(param);
}
EXPORT_SYMBOL(mtk_cam_tuning_init);

void mtk_cam_tuning_probe(void)
{
}
EXPORT_SYMBOL(mtk_cam_tuning_probe);

void mtk_cam_tuning_uninit(int sensor_idx)
{
	if (debug_opt)
		pr_info("%s: sensor_idx(%d)\n", __func__, sensor_idx);
	mtk_cam_tuning_util_uninit(sensor_idx);
}
EXPORT_SYMBOL(mtk_cam_tuning_uninit);

static struct ois_code calc_read_ois(struct mtk_cam_tuning *param)
{
	u64 start = 0;
	u64 end = 0;

	if(param->exp_time_ns >= threshold) {
		start = (param->sof_boottime_ns - param->exp_time_ns
				+ (param->readout_ns / 2));
		end = start + param->exp_time_ns;
	} else if(param->readout_ns / 2 >= threshold) {
		start = (param->sof_boottime_ns - param->exp_time_ns)
			+((param->readout_ns / 2)
				- (threshold - param->exp_time_ns));
		end = start + threshold;
	} else {
		start = (param->sof_boottime_ns - param->exp_time_ns);
		end = start + (param->readout_ns / 2);
	}
	return get_ois_mean(start, end, param->sensor_idx);
}

static void print_buffer_head(const char *name, const void *buf,
			      size_t buf_size)
{
	const uint32_t *u32buf = (const uint32_t *)(buf);

	if (!u32buf)
		return;
	pr_info("%s: %zu bytes\n", name, buf_size);
	if (buf_size >= 16) {
		pr_info("%s: first 16 bytes: %#0x %#0x %#0x %#0x\n", name,
		u32buf[0], u32buf[1], u32buf[2], u32buf[3]);
	}
}

static void mtk_cam_tuning_print_param(struct mtk_cam_tuning *param)
{
	struct tuning_sensor_winsize_info *crop_info = NULL;
	if (!param) {
		pr_warn("param is NULL");
		return;
	}
	pr_info("(%d) param(%p) sensor_mode(%u) width(%u) height(%u)",
		param->sensor_idx, param, param->sensor_mode,
		param->width, param->height);
	pr_info("(%d) sof_boottime_ns(%llu) ois_time_ns(%llu)",
		param->sensor_idx, param->sof_boottime_ns, param->ois_time_ns);
	pr_info("(%d) exp_time_ns(%llu) readout_ns(%llu)",
		param->sensor_idx, param->exp_time_ns, param->readout_ns);
	pr_info("(%d) lsc_param ptr(%p) size(%zu) db_param ptr(%p) size(%zu)",
		param->sensor_idx, param->lsc_param.ptr, param->lsc_param.size,
		param->db_param.ptr, param->db_param.size);
	pr_info("(%d) ois_param ptr(%p) size(%zu)",
		param->sensor_idx, param->ois_param.ptr, param->ois_param.size);
	print_buffer_head("lsc_param", param->lsc_param.ptr,
			param->lsc_param.size);
	print_buffer_head("db_param", param->db_param.ptr,
			param->db_param.size);
	print_buffer_head("ois_param", param->ois_param.ptr,
			param->ois_param.size);
	pr_info("(%d) seq_num(%d) normal_dump_enabled(%d)",
		param->sensor_idx, param->seq_num,
		(int)(param->normal_dump_enabled));
	pr_info("(%d) begin_ts_ns(%llu) end_ts_ns(%llu)",
		param->sensor_idx, param->begin_ts_ns, param->end_ts_ns);
	if (param->crop_info) {
		crop_info = (struct tuning_sensor_winsize_info *)(
				param->crop_info);
		pr_info("(%d) crop_info full_w:%u full_h:%u x0_offset:%u",
			param->sensor_idx, crop_info->full_w,
			crop_info->full_h, crop_info->x0_offset);
		pr_info("(%d) crop_info y0_offset:%u w0_size:%u h0_size:%u",
			param->sensor_idx, crop_info->y0_offset,
			crop_info->w0_size, crop_info->h0_size);
		pr_info("(%d) crop_info scale_w:%u scale_h:%u x1_offset:%u",
			param->sensor_idx, crop_info->scale_w,
			crop_info->scale_h, crop_info->x1_offset);
		pr_info("(%d) crop_info y1_offset:%u w1_size:%u h1_size:%u",
			param->sensor_idx, crop_info->y1_offset,
			crop_info->w1_size, crop_info->h1_size);
		pr_info("(%d) crop_info x2_tg_offset:%u y2_tg_offset:%u",
			param->sensor_idx, crop_info->x2_tg_offset,
			crop_info->y2_tg_offset);
		pr_info("(%d) crop_info w2_tg_size:%u h2_tg_size:%u",
			param->sensor_idx, crop_info->w2_tg_size,
			crop_info->h2_tg_size);
	} else {
		pr_info("(%d) crop_info: NULL", param->sensor_idx);
	}
}

static void debug_dump(struct mtk_cam_tuning *param, struct ois_code *ois_data)
{
	struct tuning_dump_param dump_param = {0};

	if (!param->ois_param.ptr ||
		param->ois_param.size < sizeof(uint64_t)) {
		pr_warn("%s: sensor(%d) bad ois_param (%p, %zu), skip dump",
			__func__, param->sensor_idx,
			param->ois_param.ptr, param->ois_param.size);
		return;
	}
	dump_param.p_ois_buf = get_ois_data(param->sensor_idx);
	if (!dump_param.p_ois_buf) {
		pr_warn("%s: sensor(%d) p_ois_buf is null, skip dump",
			__func__, param->sensor_idx);
		return;
	}
	dump_param.p_cam_tuning = param;
	dump_param.frame_id = ((uint64_t *)param->ois_param.ptr)[0];
	dump_param.ois_x = ois_data->ois_x;
	dump_param.ois_y = ois_data->ois_y;
	dump_param.avaliable_data = ois_data->avaliable_data;
	tuning_debug_dump(&dbg, param->sensor_idx, &dump_param);
}

void mtk_cam_tuning_update(struct mtk_cam_tuning *param)
{
	struct ois_code ois_data;

	if (!param) {
		pr_warn("%s: param is null", __func__);
		return;
	}
	param->ois_time_ns = ktime_get_boottime_ns();
	if (debug_opt) {
		pr_info("%s: sensor_idx(%d)", __func__, param->sensor_idx);
		mtk_cam_tuning_print_param(param);
	}
	ois_data = calc_read_ois(param);
	ois_x[0] = ois_data.ois_x;
	ois_y[0] = ois_data.ois_y;
	pr_info("algo input ois_x = %d , ois_y = %d, ois_vector_size = %d\n",
		ois_x[0], ois_y[0], ois_vector_size);
	if (param->normal_dump_enabled)
		debug_dump(param, &ois_data);
	//mtk_ois_comp_core(param, ois_x, ois_y, &ois_vector_size);
}
EXPORT_SYMBOL(mtk_cam_tuning_update);

static int __init mtk_cam_tuning_module_init(void)
{
	pr_info("camera tuning module initialized\n");
	tuning_debug_init(&dbg);
	return 0;
}

static void __exit mtk_cam_tuning_module_exit(void)
{
	mtk_cam_tuning_util_clean_up();
	tuning_debug_deinit(&dbg);
	pr_info("camera tuning module exited\n");
}

module_init(mtk_cam_tuning_module_init);
module_exit(mtk_cam_tuning_module_exit);
MODULE_DESCRIPTION("Camera Tuning Driver");
MODULE_LICENSE("GPL");
