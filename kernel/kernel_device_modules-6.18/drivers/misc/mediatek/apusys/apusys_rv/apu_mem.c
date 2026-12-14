// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#include <linux/of_device.h>
#include <linux/dma-mapping.h>

#include "apu.h"

void apu_mem_remove(struct mtk_apu *apu)
{
	if (apu->platdata->flags & F_DEBUG_MEM_SUPPORT)
		dma_free_coherent(apu->dev, DEBUG_MEMORY_SIZE, apu->debug_memory, apu->debug_memory_iova);
}

int apu_mem_init(struct mtk_apu *apu)
{
	struct device *dev = apu->dev;
	int ret;

	if ((apu->platdata->flags & F_BYPASS_IOMMU) == 0) {
		ret = dma_set_mask_and_coherent(dev, DMA_BIT_MASK(34));
		if (ret) {
			dev_info(dev, "%s: dma_set_mask_and_coherent fail(%d)\n", __func__, ret);
			return -ENOMEM;
		}
	}

	if (apu->platdata->flags & F_DEBUG_MEM_SUPPORT) {
		apu->debug_memory = dma_alloc_coherent(apu->dev, DEBUG_MEMORY_SIZE,
				&apu->debug_memory_iova, GFP_KERNEL);

		if (apu->debug_memory == NULL || apu->debug_memory_iova == 0) {
			dev_info(dev, "%s: dma_alloc_coherent fail\n", __func__);
			return -ENOMEM;
		}

		memset(apu->debug_memory, 0, DEBUG_MEMORY_SIZE);

		dev_info(dev, "%s: debug_memory = %p, debug_memory_iova = %#llx\n",
			__func__, apu->debug_memory, apu->debug_memory_iova);
	}

	return 0;
}
