// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <linux/types.h>
#include <linux/slab.h>
#include <linux/kthread.h>
#include <linux/hrtimer.h>
#include <linux/io.h>
#include <uapi/asm-generic/errno-base.h>
#include "hal_trace.h"
#include "hal_cpu.h"
#include "hal_usedext.h"
#include "hal_base.h"

void hal_printk(const char *fmt, ...)
{
	char log[LOG_BUFFER_SIZE];
	va_list args;
	int len;

	va_start(args, fmt);
	len = vsnprintf(log, sizeof(log), fmt, args);

	if (unlikely(len == LOG_BUFFER_SIZE))
		log[LOG_BUFFER_SIZE - 1] = '\0';
	va_end(args);
	pr_info("%s", log);
}
EXPORT_SYMBOL(hal_printk);

int __init hal_base_init(void) { return 0; }

void __exit hal_base_exit(void) { }
