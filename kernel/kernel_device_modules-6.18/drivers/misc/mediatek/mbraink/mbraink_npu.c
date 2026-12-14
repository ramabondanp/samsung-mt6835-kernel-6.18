// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <mbraink_modules_ops_def.h>

#include "mbraink_npu.h"

static struct mbraink_npu_ops _mbraink_npu_ops;

int mbraink_npu_init(void)
{
	_mbraink_npu_ops.get_np_micro_latency_info = NULL;
	_mbraink_npu_ops.get_npu_pwr_stts_info = NULL;
	return 0;
}

int mbraink_npu_deinit(void)
{
	_mbraink_npu_ops.get_np_micro_latency_info = NULL;
	_mbraink_npu_ops.get_npu_pwr_stts_info = NULL;
	return 0;
}

int register_mbraink_npu_ops(struct mbraink_npu_ops *ops)
{
	if (!ops)
		return -1;

	pr_info("%s: register.\n", __func__);

	_mbraink_npu_ops.get_np_micro_latency_info = ops->get_np_micro_latency_info;
	_mbraink_npu_ops.get_npu_pwr_stts_info = ops->get_npu_pwr_stts_info;

	return 0;
}
EXPORT_SYMBOL(register_mbraink_npu_ops);

int unregister_mbraink_npu_ops(void)
{
	pr_info("%s: unregister.\n", __func__);

	_mbraink_npu_ops.get_np_micro_latency_info = NULL;
	_mbraink_npu_ops.get_npu_pwr_stts_info = NULL;
	return 0;
}
EXPORT_SYMBOL(unregister_mbraink_npu_ops);

int mbraink_get_npu_np_micro_latency_info(struct mbraink_np_micro_latency_info *np_micro_latency_info)
{
	int ret = 0;

	if (_mbraink_npu_ops.get_np_micro_latency_info)
		ret = _mbraink_npu_ops.get_np_micro_latency_info(np_micro_latency_info);
	else
		pr_info("%s: Do not support np micro latency query.\n", __func__);
	return ret;
}

int mbraink_get_npu_pwr_stts_info(struct mbraink_npu_pwr_stts_info *npu_pwr_stts_info)
{
	int ret = 0;

	if (npu_pwr_stts_info == NULL)
		return -1;

	if (_mbraink_npu_ops.get_npu_pwr_stts_info)
		ret = _mbraink_npu_ops.get_npu_pwr_stts_info(npu_pwr_stts_info);
	else
		pr_info("%s: Do not support npu pwr stts query.\n", __func__);
	return ret;
}
