/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __HAL_BASE_H__
#define __HAL_BASE_H__

#define LOG_BUFFER_SIZE 256

void hal_printk(const char *fmt, ...);
unsigned int hal_readl(const void __iomem *addr);
unsigned int hal_readl_relaxed(const void __iomem *addr);
unsigned int hal_ioread(int num, const void __iomem *addr);

int __init hal_base_init(void);
void __exit hal_base_exit(void);

#endif /* __HAL_BASE_H__ */
