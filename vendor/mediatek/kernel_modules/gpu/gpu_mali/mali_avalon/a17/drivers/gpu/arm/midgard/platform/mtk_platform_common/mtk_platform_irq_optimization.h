/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __MTK_PLATFORM_IRQ_OPTIMIZATION_H__
#define __MTK_PLATFORM_IRQ_OPTIMIZATION_H__

unsigned int mtk_irq_optimization_enable(void);
int mtk_irq_optimization_debugfs_init(struct kbase_device *kbdev);
int mtk_irq_optimization_init(void);


#endif /* __MTK_PLATFORM_IRQ_OPTIMIZATION_H__ */