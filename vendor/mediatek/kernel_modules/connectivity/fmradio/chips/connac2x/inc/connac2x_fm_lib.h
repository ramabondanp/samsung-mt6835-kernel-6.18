/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2016 MediaTek Inc.
 */

#ifndef __CONNAC2X_FM_LIB_H__
#define __CONNAC2X_FM_LIB_H__

#include "fm_typedef.h"

signed int connac2x_fm_low_ops_register(struct fm_callback *cb,
	struct fm_basic_interface *bi);
signed int connac2x_fm_low_ops_unregister(struct fm_basic_interface *bi);

#endif
