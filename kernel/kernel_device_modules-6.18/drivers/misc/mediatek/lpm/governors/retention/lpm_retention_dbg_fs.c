// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include <linux/cpuidle.h>
#include <linux/module.h>

#include <mtk_gov_sysfs.h>

#include "lpm-retention.h"
#include "lpm_retention_dbg_fs.h"

#if IS_ENABLED(CONFIG_MTK_CPU_RETENTION_SUPPORT)
struct mtk_lp_sysfs_handle reten_gov;

static ssize_t reten_status_read(char *ToUserBuf, size_t sz, void *priv)
{
	char *p = ToUserBuf;

	if (!p)
		return -EINVAL;

	mtk_dbg_gov_log("\nretention enable: %u\n\n", reten_get_status());

	return p - ToUserBuf;
}

static ssize_t reten_status_write(char *FromUserBuf, size_t sz, void *priv)
{
	uint32_t val;

	if (!FromUserBuf)
		return -EINVAL;

	if (!kstrtouint(FromUserBuf, 10, &val)) {
		reten_set_status(val);
		return sz;
	}

	return -EINVAL;
}

static const struct mtk_lp_sysfs_op reten_status_fops = {
	.fs_read = reten_status_read,
	.fs_write = reten_status_write,
};
#endif

int reten_gov_fs_init(void)
{
#if IS_ENABLED(CONFIG_MTK_CPU_RETENTION_SUPPORT)
	mtk_gov_sysfs_sub_entry_add("reten", MTK_GOV_SYS_FS_MODE,
				    NULL, &reten_gov);
	mtk_gov_sysfs_sub_entry_node_add("enable", MTK_GOV_SYS_FS_MODE,
					 &reten_status_fops, &reten_gov, NULL);
	pr_info("[mtk-gov] %s done\n", __func__);
#endif

	return 0;
}
