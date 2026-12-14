// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <linux/module.h>
#include "np_micro_mbrain.h"
static np_micro_mbrain_cb _np_micro_mbrain_cb;

np_micro_mbrain_cb get_np_micro_mbrain_cb(void)
{
	return _np_micro_mbrain_cb;
}
EXPORT_SYMBOL(get_np_micro_mbrain_cb);

int register_np_micro_mbrain_cb(np_micro_mbrain_cb np_micro_mbrain_cb)
{
	if (!np_micro_mbrain_cb)
		return -EINVAL;
	_np_micro_mbrain_cb = np_micro_mbrain_cb;
	return 0;
}
EXPORT_SYMBOL(register_np_micro_mbrain_cb);

void unregister_np_micro_mbrain_cb(void)
{
	_np_micro_mbrain_cb = NULL;
}
EXPORT_SYMBOL(unregister_np_micro_mbrain_cb);
