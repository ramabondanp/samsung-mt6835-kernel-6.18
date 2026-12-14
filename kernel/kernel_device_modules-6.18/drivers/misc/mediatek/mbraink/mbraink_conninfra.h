/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */
#ifndef MBRAINK_CONNINFRA_H
#define MBRAINK_CONNINFRA_H

#include <mbraink_ioctl_struct_def.h>

int mbraink_conninfra_init(void);
int mbraink_conninfra_deinit(void);

void mbraink_get_conninfra_sleep_data(u32 *conninfra_sleep_buffer);

#endif

