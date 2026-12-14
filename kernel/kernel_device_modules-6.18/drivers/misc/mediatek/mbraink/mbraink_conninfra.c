// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include "mbraink_modules_ops_def.h"
#include "mbraink_conninfra.h"

static struct mbraink_conninfra_ops _mbraink_conninfra_ops;

int mbraink_conninfra_init(void)
{
	_mbraink_conninfra_ops.get_conninfra_sleep_data = NULL;

	return 0;
}

int mbraink_conninfra_deinit(void)
{
	_mbraink_conninfra_ops.get_conninfra_sleep_data = NULL;

	return 0;
}

int register_mbraink_conninfra_ops(struct mbraink_conninfra_ops *ops)
{
	if (!ops)
		return -1;

	pr_info("%s: register.\n", __func__);

	_mbraink_conninfra_ops.get_conninfra_sleep_data = ops->get_conninfra_sleep_data;

	return 0;
}
EXPORT_SYMBOL(register_mbraink_conninfra_ops);

int unregister_mbraink_conninfra_ops(void)
{
	pr_info("%s: unregister.\n", __func__);

	_mbraink_conninfra_ops.get_conninfra_sleep_data = NULL;

	return 0;
}
EXPORT_SYMBOL(unregister_mbraink_conninfra_ops);

void mbraink_get_conninfra_sleep_data(u32 *conninfra_sleep_buffer)
{
	if (_mbraink_conninfra_ops.get_conninfra_sleep_data)
		_mbraink_conninfra_ops.get_conninfra_sleep_data(conninfra_sleep_buffer);
	else
		pr_info("%s: Do not support ioctl get_conninfra_sleep_data.\n", __func__);
}


