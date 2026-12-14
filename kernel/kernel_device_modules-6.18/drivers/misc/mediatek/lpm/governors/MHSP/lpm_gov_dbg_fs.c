// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include <linux/cpuidle.h>
#include <linux/module.h>

#include <mtk_gov_sysfs.h>

#include "lpm_gov_dbg_fs.h"
#include "lpm-mhsp.h"

int lpm_gov_fs_init(void)
{
	mtk_gov_sysfs_root_entry_create();

	return 0;
}
