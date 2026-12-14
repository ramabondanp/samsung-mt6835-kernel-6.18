/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __MTK_APU_HDS_1_0_H__
#define __MTK_APU_HDS_1_0_H__

#include <hds.h>

int hds_1_0_plat_init(struct apu_hds_device *hdev);
void hds_1_0_plat_deinit(struct apu_hds_device *hdev);
int hds_1_0_cmd_postprocess_late(struct apu_hds_device *hdev, void *va, uint32_t size,
	uint32_t power_plcy);

#endif
