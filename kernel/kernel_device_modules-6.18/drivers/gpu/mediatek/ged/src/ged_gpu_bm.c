// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include <linux/module.h>
#include <linux/init.h>
#include <linux/of.h>
#include <linux/of_device.h>
#include <linux/of_address.h>

#include <ged_gpu_bm.h>
#include <ged_base.h>
#include <ged_type.h>

#if defined(MTK_GPU_BM_2)
#include <gpu_bm.h>

static int sf_pid;
static int is_gpu_bm_inited;

static unsigned int qos_frame_nr;
#endif /* MTK_GPU_BM_2 */

#if defined(MTK_GPU_BM_2)

static int add_check_ovf(int v1, int v2)
{
	if (v1 > INT_MAX - v2)
		return 1;
	else
		return v1 + v2;
}

/**
 * mtk_bandwidth_resource_init: init gpu bm.
 */
int mtk_bandwidth_resource_init(void)
{
	int err = 0;
	err = MTKGPUQoS_init_callback(1);
	if (err == 0)
		is_gpu_bm_inited = 1;
	return err;
}
EXPORT_SYMBOL(mtk_bandwidth_resource_init);

/**
 * mtk_bandwidth_update_info: update gpu info per frame.
 */
void mtk_bandwidth_update_info(int pid, int frame_nr, int job_id)
{
	if (pid == sf_pid || !is_gpu_bm_inited)
		return;
	if (ged_get_segment_id() == MT6985W_TCZA_SEGMENT)
		MTKGPUQoS_bandwidth_update_info(pid, frame_nr, job_id, 1);
	else
		MTKGPUQoS_bandwidth_update_info(pid, frame_nr, job_id, 0);
	return;
}

void mtk_bandwidth_check_SF(int pid, int isSF)
{
	if (isSF == 1 && pid != sf_pid)
		sf_pid = pid;
}

u32 qos_inc_frame_nr(void)
{
	qos_frame_nr = add_check_ovf(qos_frame_nr, 1);
	return qos_frame_nr;
}

u32 qos_get_frame_nr(void)
{
	return qos_frame_nr;
}
EXPORT_SYMBOL(qos_get_frame_nr);
#endif /* MTK_GPU_BM_2 */
