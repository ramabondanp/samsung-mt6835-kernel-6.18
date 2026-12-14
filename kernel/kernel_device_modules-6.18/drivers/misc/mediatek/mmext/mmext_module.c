// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include <linux/module.h>

#include "mmext_utils.h"
#include "mmext_fs.h"
#include "mmext_dev.h"
#include "mmext_module.h"

static int32_t __init mmext_module_init(void)
{
	int32_t ret = 0;

	ret = mmext_utils_init();
	if (ret != 0) {
		MMEXT_ERR("mmext_utils_init failed, err %d", ret);
		return ret;
	}

	ret = mmext_fs_init();
	if (ret != 0) {
		MMEXT_ERR("mmext_fs_init failed, err %d", ret);
		return ret;
	}

	ret = mmext_dev_init();
	if (ret != 0) {
		MMEXT_ERR("mmext_dev_probe failed, err %d", ret);
		return ret;
	}

	return ret;
}

static void __exit mmext_module_exit(void)
{
}

module_init(mmext_module_init);
module_exit(mmext_module_exit);
MODULE_AUTHOR("Josh Chien <Josh.Chien@mediatek.com>");
MODULE_DESCRIPTION("MMEXT Driver");
MODULE_LICENSE("GPL");
