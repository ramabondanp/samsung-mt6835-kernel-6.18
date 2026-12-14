/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2018 MediaTek Inc.
 *
 * Author: Frederic Chen <frederic.chen@mediatek.com>
 *         Holmes Chiou <holmes.chiou@mediatek.com>
 *
 */

#ifndef _MTK_IMGSYS_DATA_H_
#define _MTK_IMGSYS_DATA_H_

#include "mtk_imgsys-of.h"
/* For ISP 7 */
#include "mtk_imgsys-modops.h"
#include "mtk_imgsys-plat.h"
#include "mtk_imgsys_v4l2_vnode.h"
#include "mtk_imgsys-debug.h"
#include "mtk_imgsys-port.h"

/* imgsys_data is a keyword, please don't rename */
const struct cust_data imgsys_data_mt6995[] = {
	[0] = {
	.clks = imgsys_isp66_clks_mt6995,
	.clk_num = MTK_IMGSYS_CLK_NUM_MT6995,
	.module_pipes = NULL,
	.mod_num = 0,
	.pipe_settings = pipe_settings_isp66,
	.pipe_num = ARRAY_SIZE(pipe_settings_isp66),
	.imgsys_modules = imgsys_isp66_modules,
	.imgsys_modules_num = MTK_IMGSYS_MODULE_NUM,
	.dump = imgsys_debug_dump_routine,
#ifdef IMGSYS_TF_DUMP_9_L
	.imgsys_ports = imgsys_dma_port_mt6995,
	.imgsys_ports_num = ARRAY_SIZE(imgsys_dma_port_mt6995),
#else
	.imgsys_ports_num = 0,
#endif
	},
};

const struct cust_data imgsys_data_mt6953[] = {
	[0] = {
	.clks = imgsys_isp66_clks_mt6953,
	.clk_num = MTK_IMGSYS_CLK_NUM_MT6953,
	.module_pipes = NULL,
	.mod_num = 0,
	.pipe_settings = pipe_settings_isp66,
	.pipe_num = ARRAY_SIZE(pipe_settings_isp66),
	.imgsys_modules = imgsys_isp66_modules,
	.imgsys_modules_num = MTK_IMGSYS_MODULE_NUM,
	.dump = imgsys_debug_dump_routine,
#ifdef IMGSYS_TF_DUMP_9_P
	.imgsys_ports = imgsys_dma_port_mt6953,
	.imgsys_ports_num = ARRAY_SIZE(imgsys_dma_port_mt6953),
#else
	.imgsys_ports_num = 0,
#endif
	},
};
#endif /* _MTK_IMGSYS_DATA_H_ */

