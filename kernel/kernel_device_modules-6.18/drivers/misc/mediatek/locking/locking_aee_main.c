// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#undef pr_fmt
#define pr_fmt(fmt) KBUILD_MODNAME ": %s: " fmt, __func__

#include <linux/atomic.h>
#include <linux/debug_locks.h>
#include <linux/module.h>
#include <linux/workqueue.h>
#include <mt-plat/aee.h>

#include "lockdep_test.c"

static atomic_t warned;

static void check_debug_locks(struct work_struct *work)
{
	if (likely(debug_locks)) {
		queue_delayed_work(system_unbound_wq,
				   to_delayed_work(work), 2 * HZ);
		return;
	}
	if (atomic_xchg(&warned, 1))
		return;

	WARN_ON(debug_locks);

	pr_info("LockProve Warning, AEE!\n");
	aee_kernel_warning_api(__FILE__, __LINE__,
			       DB_OPT_DEFAULT | DB_OPT_FTRACE,
			       "[locking_aee]LockProve Warning",
			       "LockProve Debug\n");
}
static DECLARE_DELAYED_WORK(locking_aee_work, check_debug_locks);

static void ldt_disable_aee(void)
{
	atomic_set(&warned, 1);
}

static int __init locking_aee_init(void)
{
	monitor_hang_regist_ldt(ldt_disable_aee);
	queue_delayed_work(system_unbound_wq, &locking_aee_work, 0);
	lockdep_test_init();
	return 0;
}

module_init(locking_aee_init);
MODULE_DESCRIPTION("MEDIATEK LOCKING AEE TOOL");
MODULE_LICENSE("GPL v2");
