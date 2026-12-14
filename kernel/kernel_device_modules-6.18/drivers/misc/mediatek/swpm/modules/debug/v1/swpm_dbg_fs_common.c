// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#include <linux/console.h>
#include <linux/fs.h>
#include <linux/module.h>
#include <linux/of_device.h>
#include <linux/proc_fs.h>

#include <swpm_dbg_common_v1.h>
#include <swpm_dbg_fs_common.h>
#include <swpm_module.h>


#define SWPM_DGB_ENABLE_NODE	"/proc/swpm/enable"

#undef swpm_dbg_log
#define swpm_dbg_log(fmt, args...) \
	do { \
		int l = scnprintf(p, sz, fmt, ##args); \
		p += l; \
		sz -= l; \
	} while (0)

/* TODO: TBD swpm_status */
unsigned int swpm_status;
EXPORT_SYMBOL(swpm_status);
# define GPU_DBG_ENABLE 1
# if GPU_DBG_ENABLE
unsigned int swpm_gpu_debug;
EXPORT_SYMBOL(swpm_gpu_debug);

static ssize_t gpu_debug_read(char *ToUser, size_t sz, void *priv)
{
	char *p = ToUser;

	if (!ToUser)
		return -EINVAL;

	swpm_dbg_log("SWPM gpu_debug is %s\n",
		(swpm_gpu_debug == true) ? "enabled" : "disabled");

	if (swpm_gpu_debug == true) {
		/* TODO: */
		/* TBD */
	}
	return p - ToUser;
}

static ssize_t gpu_debug_write(char *FromUser, size_t sz, void *priv)
{
	int enable_time;
	int ret;

	ret = -EINVAL;

	if (!FromUser)
		goto out;

	if (sz >= MTK_SWPM_SYSFS_BUF_WRITESZ)
		goto out;

	ret = -EPERM;
	if (!kstrtouint(FromUser, 0, &enable_time)) {
		if (enable_time > 0) {
			mtk_gpueb_power_modle_cmd(1);
			mtk_swpm_gpu_pm_start();
		} else {
			mtk_gpueb_power_modle_cmd(0);
			mtk_ltr_gpu_pmu_stop();
		}
		swpm_gpu_debug = (enable_time) ? true : false;
		ret = sz;
	}

out:
	return ret;
}

static const struct mtk_swpm_sysfs_op gpu_debug_fops = {
	.fs_read = gpu_debug_read,
	.fs_write = gpu_debug_write,
};
# endif

static void swpm_dbg_fs_init(void)
{
	/* mtk_swpm_sysfs_root_entry_create(); */
# if GPU_DBG_ENABLE
	mtk_swpm_sysfs_entry_func_node_add("gpu_debug"
			, 0644, &gpu_debug_fops, NULL, NULL);
#endif
}

void  swpm_dbg_common_fs_exit(void)
{
}
EXPORT_SYMBOL(swpm_dbg_common_fs_exit);

int  swpm_dbg_common_fs_init(void)
{
	swpm_dbg_fs_init();

	return 0;
}
EXPORT_SYMBOL(swpm_dbg_common_fs_init);
MODULE_LICENSE("GPL");
