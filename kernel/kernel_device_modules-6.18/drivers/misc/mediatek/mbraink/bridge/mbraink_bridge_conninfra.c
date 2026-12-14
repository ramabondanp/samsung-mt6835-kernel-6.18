// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include <linux/mutex.h>

#include "mbraink_bridge_conninfra.h"

static struct mbraink2conninfra_ops g_mbraink2conninfra_ops;
static DEFINE_MUTEX(bridge_conninfra_lock);

void mbraink_bridge_conninfra_init(void)
{
	mutex_lock(&bridge_conninfra_lock);

	g_mbraink2conninfra_ops.get_sleep_data = NULL;

	mutex_unlock(&bridge_conninfra_lock);
}

void mbraink_bridge_conninfra_deinit(void)
{
	mutex_lock(&bridge_conninfra_lock);

	g_mbraink2conninfra_ops.get_sleep_data = NULL;

	mutex_unlock(&bridge_conninfra_lock);
}

void register_conninfra2mbraink_ops(struct mbraink2conninfra_ops *ops)
{
	if (!ops)
		return;

	pr_info("%s successfully\n", __func__);

	mutex_lock(&bridge_conninfra_lock);

	g_mbraink2conninfra_ops.get_sleep_data = ops->get_sleep_data;

	mutex_unlock(&bridge_conninfra_lock);
}
EXPORT_SYMBOL_GPL(register_conninfra2mbraink_ops);

void unregister_conninfra2mbraink_ops(void)
{
	pr_info("%s successfully\n", __func__);

	mutex_lock(&bridge_conninfra_lock);

	g_mbraink2conninfra_ops.get_sleep_data = NULL;

	mutex_unlock(&bridge_conninfra_lock);
}
EXPORT_SYMBOL_GPL(unregister_conninfra2mbraink_ops);

enum conninfra2mbr_status mbraink_bridge_conninfra_get_sleep_data(enum mbr2conninfra_reason reason,
						u32 *sleep_data, size_t dest_size)
{
	enum conninfra2mbr_status ret = CONNINFRA2MBR_NOT_SUPPORT;

	mutex_lock(&bridge_conninfra_lock);

	if (!g_mbraink2conninfra_ops.get_sleep_data)
		pr_info("%s: get_sleep_data is NULL\n", __func__);
	else
		ret = g_mbraink2conninfra_ops.get_sleep_data(reason, sleep_data, dest_size);

	mutex_unlock(&bridge_conninfra_lock);

	return ret;
}
EXPORT_SYMBOL_GPL(mbraink_bridge_conninfra_get_sleep_data);



