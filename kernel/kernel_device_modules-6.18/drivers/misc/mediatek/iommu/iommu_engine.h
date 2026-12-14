/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2023 MediaTek Inc.
 */
#ifndef IOMMU_ENGINE_H
#define IOMMU_ENGINE_H

#include <linux/iommu.h>
#include <linux/platform_device.h>

/*
 * If you need to use iommu_engine.ko, you must be
 * define "IOMMU_ENGINE_EN" as below.
 */
/* #define IOMMU_ENGINE_EN */

#define DMA_ENGINE_CQDMA		(0x0)
#define DMA_ENGINE_MMINFRA		(0x1)
#define DMA_ENGINE_NUM			(DMA_ENGINE_MMINFRA + 1)

struct dma_engine_data {
	int engine;
	struct device *dev;
	void __iomem *base;
};

struct dma_device_res {
	size_t		size;
	void		*vaddr;
	dma_addr_t	dma_addr;
	phys_addr_t	phys_addr;
	unsigned long	attrs;
};

#ifdef IOMMU_ENGINE_EN
int engine_init(int engine, struct device *dev);
int engine_access(int engine, struct device *dev, struct dma_device_res *res);
#else
static inline int engine_init(int engine, struct device *dev)
{
	return 0;
}

static inline int engine_access(int engine, struct device *dev, struct dma_device_res *res)
{
	return 0;
}
#endif

#endif /* IOMMU_ENGINE_H */
