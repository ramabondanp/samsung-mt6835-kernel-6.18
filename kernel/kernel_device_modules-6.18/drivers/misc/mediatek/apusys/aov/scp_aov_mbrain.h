/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#ifndef __SCP_AOV_MBRAIN_H__
#define __SCP_AOV_MBRAIN_H__

#include "np_micro_mbrain.h"
#include "scp_helper.h"
#include "npu_scp_ipi.h"

int scp_aov_mbrain_notify(void);
int scp_aov_mbrain_report(struct npu_scp_ipi_param *param);
int scp_aov_mbrain_init(void);
int scp_aov_mbrain_deinit(void);

#endif
