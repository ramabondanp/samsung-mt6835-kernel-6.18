// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2020 MediaTek Inc.
 */
#include "mvpu_plat.h"
#include "mvpu31_ipi.h"
#include "mvpu31_handler.h"
#include "mvpu31_sec.h"

struct mvpu_sec_ops mvpu31_sec_ops = {
	.mvpu_sec_init = mvpu31_sec_init,
	.mvpu_load_img = mvpu31_load_img,
	.mvpu_sec_sysfs_init = mvpu31_sec_sysfs_init
};

struct mvpu_ops mvpu31_ops = {
	.mvpu_ipi_init = mvpu31_ipi_init,
	.mvpu_ipi_deinit = mvpu31_ipi_deinit,
	.mvpu_ipi_send = mvpu31_ipi_send,
	.mvpu_handler_lite_init = mvpu31_handler_lite_init,
	.mvpu_handler_lite = mvpu31_handler_lite,
};

struct mvpu_platdata mvpu_mt6995_platdata = {
	.sw_preemption_level = 1,
	.sw_ver = MVPU_SW_VER_MVPU31,
	.ops = &mvpu31_ops,
	.sec_ops = &mvpu31_sec_ops
};
