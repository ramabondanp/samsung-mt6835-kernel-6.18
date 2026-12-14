/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#ifndef VIDEOGO_SERVICE_UTILS_H
#define VIDEOGO_SERVICE_UTILS_H

#include "videogo_utils.h"
#include "videogo_policy_table.h"

int videogo_service_put(struct vgo_powerhal_msg *msg);
int videogo_service_get(struct vgo_powerhal_msg *msg);
#endif // VIDEOGO_SERVICE_UTILS_H

