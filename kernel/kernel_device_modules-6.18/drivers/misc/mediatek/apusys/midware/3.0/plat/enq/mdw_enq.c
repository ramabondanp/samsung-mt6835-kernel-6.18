// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#include "mdw.h"
#include "mdw_enq_export.h"

extern struct mdw_device *mdw_dev;

void mdw_enq_lock(void)
{
	mutex_lock(&mdw_dev->enq_apu_mtx);
}

void mdw_enq_unlock(void)
{
	mutex_unlock(&mdw_dev->enq_apu_mtx);
}
