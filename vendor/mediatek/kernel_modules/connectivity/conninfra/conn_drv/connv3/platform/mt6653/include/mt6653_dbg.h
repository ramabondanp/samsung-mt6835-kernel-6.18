/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#ifndef _PLATFORM_MT6653_DBG_H_
#define _PLATFORM_MT6653_DBG_H_

#include "connv3_hw_dbg.h"

int get_mt6653_power_state_dump_data(uint32_t *buf, unsigned int size, unsigned int *used);

#endif
