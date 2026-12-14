/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

unsigned long long hd_readl(void* addr);
void* hd_ioremap(unsigned long long phy_addr, unsigned long long size);
void hd_iounmap(void* addr);
void *hd_addrshift(void *addr_ptr, unsigned long long shift);
void hd_printk(const char *fmt);
void hd_printklluMsg(unsigned long long addr);
void hd_printklluVal(unsigned long long val);
void hd_usleep_range(int tmin, int tmax);
