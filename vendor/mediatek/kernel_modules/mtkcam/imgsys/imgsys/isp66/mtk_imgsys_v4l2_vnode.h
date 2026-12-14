/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2018 MediaTek Inc.
 *
 * Author: Frederic Chen <frederic.chen@mediatek.com>
 *
 */
#ifndef _MTK_IMGSYS_V4L2_VNODE_H_
#define _MTK_IMGSYS_V4L2_VNODE_H_

#include <mtk_imgsys-of.h>
#include <mtk_imgsys-dev.h>
#include <mtk_imgsys-vnode_id.h>
#include <mtk_imgsys-engine-isp66.h>

#define defaultdesc 0

static const struct mtk_imgsys_dev_format fw_param_fmts[] = {
	{
		.format = V4L2_META_FMT_MTISP_PARAMS,
		.buffer_size = DIP_TUNING_SZ,
	},
	{
		.format = V4L2_META_FMT_MTISP_PARAMS,
		.buffer_size = sizeof(struct dip_param),
	},
	{	// Must have for SMVR/Multis-cale for every video_device nodes
		.format = V4L2_META_FMT_MTISP_DESC,
		.num_planes = 1,
#if defaultdesc
		.depth = { 8 },
		.row_depth = { 8 },
		.num_cplanes = 1,
#endif
		.buffer_size = sizeof(struct header_desc),
	},
	{
		.format = V4L2_META_FMT_MTISP_DESC_NORM,
		.num_planes = 1,
		.buffer_size = sizeof(struct header_desc_norm),
	},
};

static const struct mtk_imgsys_dev_format sd_fmts[] = {
	{
		.format = V4L2_META_FMT_MTISP_SD,
		.num_planes = 1,
#if defaultdesc
		.depth = { 8 },
		.row_depth = { 8 },
		.num_cplanes = 1,
#endif
#if defined (IMGSYS_SINGLE_NODE_DESC_V2)
		.buffer_size = sizeof(struct singlenode_desc_smvr),
#else
		.buffer_size = sizeof(struct singlenode_desc),
#endif
	},
	{
		.format = V4L2_META_FMT_MTISP_SDNORM,
		.num_planes = 1,
#if defined (IMGSYS_SINGLE_NODE_DESC_V2)
		.buffer_size = sizeof(struct singlenode_desc_normal),
#else
		.buffer_size = sizeof(struct singlenode_desc_norm),
#endif
	},
};

static const struct v4l2_frmsizeenum dip_in_frmsizeenum = {
	.type = V4L2_FRMSIZE_TYPE_CONTINUOUS,
	.stepwise.max_width = MTK_DIP_CAPTURE_MAX_WIDTH,
	.stepwise.min_width = MTK_DIP_CAPTURE_MIN_WIDTH,
	.stepwise.max_height = MTK_DIP_CAPTURE_MAX_HEIGHT,
	.stepwise.min_height = MTK_DIP_CAPTURE_MIN_HEIGHT,
	.stepwise.step_height = 1,
	.stepwise.step_width = 1,
};

static const struct v4l2_frmsizeenum dip_out_frmsizeenum = {
	.type = V4L2_FRMSIZE_TYPE_CONTINUOUS,
	.stepwise.max_width = MTK_DIP_OUTPUT_MAX_WIDTH,
	.stepwise.min_width = MTK_DIP_OUTPUT_MIN_WIDTH,
	.stepwise.max_height = MTK_DIP_OUTPUT_MAX_HEIGHT,
	.stepwise.min_height = MTK_DIP_OUTPUT_MIN_HEIGHT,
	.stepwise.step_height = 1,
	.stepwise.step_width = 1,
};

static struct mtk_imgsys_video_device_desc
queues_setting[] = {
	[MTK_IMGSYS_VIDEO_NODE_ID_SIGDEV_OUT] = {
		.id = MTK_IMGSYS_VIDEO_NODE_ID_SIGDEV_OUT,
		.name = "Single Device",
		.cap = V4L2_CAP_VIDEO_CAPTURE_MPLANE | V4L2_CAP_STREAMING,
		.buf_type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE,
		.smem_alloc = 0,
		.flags = MEDIA_LNK_FL_DYNAMIC,
		.fmts = sd_fmts,
		.num_fmts = ARRAY_SIZE(sd_fmts),
		.default_fmt_idx = 0,
		.default_width = MTK_DIP_OUTPUT_MAX_WIDTH,
		.default_height = MTK_DIP_OUTPUT_MAX_HEIGHT,
		.dma_port = 0,
		.frmsizeenum = &dip_in_frmsizeenum,
		.description = "Single Device Node",
	},
	[MTK_IMGSYS_VIDEO_NODE_ID_SIGDEV_NORM_OUT] = {
		.id = MTK_IMGSYS_VIDEO_NODE_ID_SIGDEV_NORM_OUT,
		.name = "SIGDEVN",
		.cap = V4L2_CAP_VIDEO_OUTPUT_MPLANE | V4L2_CAP_STREAMING,
		.buf_type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE,
		.smem_alloc = 0,
		.flags = MEDIA_LNK_FL_DYNAMIC,
		.fmts = sd_fmts,
		.num_fmts = ARRAY_SIZE(sd_fmts),
		.default_fmt_idx = 1,
		.default_width = MTK_DIP_OUTPUT_MAX_WIDTH,
		.default_height = MTK_DIP_OUTPUT_MAX_HEIGHT,
		.dma_port = 0,
		.frmsizeenum = &dip_in_frmsizeenum,
		.description = "Single Device Norm",
	},
};
#ifdef MULTI_PIPE_SUPPORT
static struct mtk_imgsys_video_device_desc
reprocess_queues_setting[MTK_IMGSYS_VIDEO_NODE_ID_TOTAL_NUM];
#endif

static const struct mtk_imgsys_pipe_desc
pipe_settings_isp66[MTK_IMGSYS_PIPE_ID_TOTAL_NUM] = {
	{
		.name = MTK_DIP_DEV_DIP_PREVIEW_NAME,
		.id = MTK_IMGSYS_PIPE_ID_PREVIEW,
		.queue_descs = queues_setting,
		.total_queues = ARRAY_SIZE(queues_setting),
	},
#ifdef MULTI_PIPE_SUPPORT
	{
		.name = MTK_DIP_DEV_DIP_CAPTURE_NAME,
		.id = MTK_IMGSYS_PIPE_ID_CAPTURE,
		.queue_descs = queues_setting,
		.total_queues = ARRAY_SIZE(queues_setting),

	},
	{
		.name = MTK_DIP_DEV_DIP_REPROCESS_NAME,
		.id = MTK_IMGSYS_PIPE_ID_REPROCESS,
		.queue_descs = reprocess_queues_setting,
		.total_queues = ARRAY_SIZE(reprocess_queues_setting),
	},
#endif
};
#endif
