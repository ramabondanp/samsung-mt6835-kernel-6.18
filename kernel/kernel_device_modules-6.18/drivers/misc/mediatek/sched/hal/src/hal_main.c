// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <linux/types.h>
#include <linux/slab.h>
#include <linux/module.h>
#include <linux/kthread.h>
#include <linux/hrtimer.h>
#include "hal_sysfs.h"
#include "hal_cpu.h"
#include "hal_usedext.h"
#include "hal_base.h"

#ifndef CREATE_TRACE_POINTS
#define CREATE_TRACE_POINTS
#endif
#include "hal_trace.h"

static int __init mtk_sched_hal_init(void)
{
	int ret = 0;

	hal_sysfs_init();
	ret += !!hal_cpu_init();
	ret += !!hal_base_init();

	return -ret;
}

static void __exit mtk_sched_hal_exit(void)
{
	hal_base_exit();
	hal_cpu_exit();
	hal_sysfs_exit();
}

module_init(mtk_sched_hal_init);
module_exit(mtk_sched_hal_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("MediaTek Scheduler HAL");
MODULE_AUTHOR("MediaTek Inc.");
