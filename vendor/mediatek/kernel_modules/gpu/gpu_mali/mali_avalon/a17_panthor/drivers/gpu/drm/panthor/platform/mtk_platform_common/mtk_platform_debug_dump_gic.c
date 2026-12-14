// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */
#include <linux/of_irq.h>
#include <linux/platform_device.h>

#include "panthor_device.h"
#include "panthor_hw.h"
#include "panthor_regs.h"

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
#include "mtk_platform_logbuffer.h"
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER_REDIRECT)
#include <platform/mtk_platform_common/mtk_platform_logbuffer_redirect.h>
#endif /* CONFIG_MALI_MTK_LOG_BUFFER_REDIRECT */

extern void mt_irq_dump_status(unsigned int irq);

void mtk_debug_dump_gic_status(struct panthor_device *ptdev)
{
	int i = 0;
	int irq = 0;
	unsigned long flags;
	unsigned int dump_irq_num = 0;

	/* Dump gic information mmu, gpu, pwr, job share the same rawirq */
	irq = platform_get_irq_byname(to_platform_device(ptdev->base.dev),
					  ptdev->hw->map.gpu_irq.name);

	if (irq < 0) {
		drm_err(&ptdev->base, "Bypass IRQ dump because IRQ not found");
		return;
	}

	mt_irq_dump_status(irq);

	/* Get further debug information for each IRQ */
	if (!panthor_has_gpu_access(ptdev)) {
		drm_err(&ptdev->base, "Bypass IRQ register dump because GPU is power off");
	} else {
		drm_err(&ptdev->base, "GPU_IRQ_RAWSTAT=0x%08x, GPU_IRQ_MASK=0x%08x, GPU_IRQ_STATUS=0x%08x",
			gpu_read(ptdev, GPU_IRQ_REG(ptdev, GPU_INT_RAWSTAT)),
			gpu_read(ptdev, GPU_IRQ_REG(ptdev, GPU_INT_MASK)),
			gpu_read(ptdev, GPU_IRQ_REG(ptdev, GPU_INT_STAT)));
		drm_err(&ptdev->base, "JOB_IRQ_RAWSTAT=0x%08x, JOB_IRQ_MASK=0x%08x, JOB_IRQ_STATUS=0x%08x",
			gpu_read(ptdev, JOB_IRQ_REG(ptdev, JOB_INT_RAWSTAT)),
			gpu_read(ptdev, JOB_IRQ_REG(ptdev, JOB_INT_MASK)),
			gpu_read(ptdev, JOB_IRQ_REG(ptdev, JOB_INT_STAT)));
		drm_err(&ptdev->base, "MMU_IRQ_RAWSTAT=0x%08x, MMU_IRQ_MASK=0x%08x, MMU_IRQ_STATUS=0x%08x",
			gpu_read(ptdev, MMU_IRQ_REG(ptdev, MMU_INT_RAWSTAT)),
			gpu_read(ptdev, MMU_IRQ_REG(ptdev, MMU_INT_MASK)),
			gpu_read(ptdev, MMU_IRQ_REG(ptdev, MMU_INT_STAT)));
		drm_err(&ptdev->base, "PWR_IRQ_RAWSTAT=0x%08x, PWR_IRQ_MASK=0x%08x, PWR_IRQ_STATUS=0x%08x\n",
			gpu_read(ptdev, PWR_CTRL_REG(ptdev, PWR_INT_RAWSTAT)),
			gpu_read(ptdev, PWR_CTRL_REG(ptdev, PWR_INT_MASK)),
			gpu_read(ptdev, PWR_CTRL_REG(ptdev, PWR_INT_STAT)));
	}
}
