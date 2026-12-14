/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */
#ifndef MBRAINK_NPU_H
#define MBRAINK_NPU_H

#include <mbraink_ioctl_struct_def.h>

int mbraink_npu_init(void);
int mbraink_npu_deinit(void);

int mbraink_get_npu_np_micro_latency_info(struct mbraink_np_micro_latency_info *np_micro_latency_info);
int mbraink_get_npu_pwr_stts_info(struct mbraink_npu_pwr_stts_info *npu_pwr_stts_info);
#endif /*end of MBRAINK_NPU_H*/
