// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#include <linux/spinlock.h>
#include <linux/slab.h>
#include <linux/version.h>
#if (KERNEL_VERSION(6, 7, 0) >= LINUX_VERSION_CODE)
#include <linux/sched.h>
#else
#include <linux/pid.h>
#endif
#include <linux/random.h>
#include <linux/string.h>
#include <linux/vmalloc.h>
#include <linux/printk.h>
#include <linux/delay.h>
#include "afs_pi_utils.h"

#include <linux/io.h>

unsigned long long hd_readl(void* addr) { return readl((void __iomem *)(addr)); }
EXPORT_SYMBOL(hd_readl);
void* hd_ioremap(unsigned long long phy_addr, unsigned long long size) { return ioremap(phy_addr, size); }
EXPORT_SYMBOL(hd_ioremap);
void hd_iounmap(void* addr) { return iounmap((void __iomem *)(addr)); }
EXPORT_SYMBOL(hd_iounmap);
void *hd_addrshift(void *addr_ptr, unsigned long long shift) { return ((char __iomem *)(addr_ptr) + shift); }
EXPORT_SYMBOL(hd_addrshift);
void hd_usleep_range(int tmin, int tmax) {usleep_range(tmin, tmax); return;}
EXPORT_SYMBOL(hd_usleep_range);
// void hd_kfree(const void* ptr);
// void hd_kfree(const void* ptr) { kfree(ptr); }
// EXPORT_SYMBOL(hd_kfree);