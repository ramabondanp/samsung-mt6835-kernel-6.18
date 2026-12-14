// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <hds.h>
#include <hds_plat_1_0.h>

struct hds_plat_func hds_hw_plat_func_1_1 = {
	.plat_init = hds_1_0_plat_init,
	.plat_deinit = hds_1_0_plat_deinit,
	.cmd_postprocess_late = hds_1_0_cmd_postprocess_late,
};
