// SPDX-License-Identifier: GPL-2.0
// Copyright (c) 2024 MediaTek Inc.

#include <linux/module.h>
#include <linux/printk.h>

#include "adaptor-plat.h"

static const struct adaptor_plat_ops *g_plat_ops;

int adaptor_plat_register_ops(const struct adaptor_plat_ops *ops)
{
	if (!ops) {
		pr_err("[%s] ops is NULL\n", __func__);
		return -EINVAL;
	}

	if (g_plat_ops)
		pr_warn("[%s] ops already registered, overwriting\n", __func__);

	g_plat_ops = ops;
	pr_info("[%s] platform ops registered\n", __func__);

	return 0;
}
EXPORT_SYMBOL(adaptor_plat_register_ops);

const struct adaptor_plat_ops *adaptor_plat_get_ops(void)
{
	return g_plat_ops;
}
EXPORT_SYMBOL(adaptor_plat_get_ops);

static int __init adaptor_plat_init(void)
{
	pr_info("[%s] ++\n", __func__);
	return 0;
}

static void __exit adaptor_plat_exit(void)
{
	g_plat_ops = NULL;
	pr_info("[%s] ++\n", __func__);
}

subsys_initcall(adaptor_plat_init);
module_exit(adaptor_plat_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("imgsensor platform ops registry");
