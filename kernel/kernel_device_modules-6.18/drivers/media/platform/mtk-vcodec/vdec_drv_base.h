/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2016 MediaTek Inc.
 * Author: PC Chen <pc.chen@mediatek.com>
 */

#ifndef _VDEC_DRV_BASE_
#define _VDEC_DRV_BASE_

#include "mtk_vcodec_drv.h"

#include "vdec_drv_if.h"

struct vdec_common_if {
	/**
	 * (*init)() - initialize decode driver
	 * @ctx     : [in] mtk v4l2 context
	 * @h_vdec  : [out] driver handle
	 */
	int (*init)(struct mtk_vcodec_ctx *ctx, unsigned long *h_vdec);

	/**
	 * (*decode)() - trigger decode
	 * @h_vdec  : [in] driver handle
	 * @bs      : [in] input bitstream
	 * @fb      : [in] frame buffer to store decoded frame
	 * @src_chg : [out] some changed flags
	 */
	int (*decode)(unsigned long h_vdec,
		struct mtk_vcodec_mem **bs, unsigned int bs_cnt, unsigned int *bs_used_cnt,
		struct vdec_fb **fb, unsigned int fb_cnt, unsigned int *fb_used_cnt,
		unsigned int *src_chg);

	/**
	 * (*get_param)() - get driver's parameter
	 * @h_vdec : [in] driver handle
	 * @type   : [in] input parameter type
	 * @out    : [out] buffer to store query result
	 */
	int (*get_param)(unsigned long h_vdec, enum vdec_get_param_type type,
					 void *out);

	/**
	 * (*set_param)() - set driver's parameter
	 * @h_vdec : [in] driver handle
	 * @type   : [in] input parameter type
	 * @in     : [in] buffer to store query
	 */
	int (*set_param)(unsigned long h_vdec, enum vdec_set_param_type type,
					 void *in);
	/**
	 * (*deinit)() - deinitialize driver.
	 * @h_vdec : [in] driver handle to be deinit
	 */
	void (*deinit)(unsigned long h_vdec);

	/**
	 * (*flush)() - flush driver.
	 * @h_vdec : [in] driver handle to be deinit
	 * @fb      : [in] frame buffer to store decoded frame
	 * @type   : [in] input flushes type
	 */
	 int (*flush)(unsigned long h_vdec, struct vdec_fb *fb,
		enum vdec_flush_type type);
};

#if IS_ENABLED(CONFIG_VIDEO_MEDIATEK_VCU)
const struct vdec_common_if *get_dec_vcu_if(void);
#endif

#if IS_ENABLED(CONFIG_MTK_TINYSYS_VCP_SUPPORT)
struct vdec_common_if *get_dec_vcp_if(void);
#endif

#endif
