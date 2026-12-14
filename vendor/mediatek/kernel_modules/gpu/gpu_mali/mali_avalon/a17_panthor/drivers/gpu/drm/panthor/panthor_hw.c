// SPDX-License-Identifier: GPL-2.0 or MIT
/* Copyright 2024 ARM Limited. All rights reserved. */

#include <linux/types.h>

#include <drm/drm_managed.h>

#include "panthor_device.h"
#include "panthor_gpu.h"
#include "panthor_hw.h"
#include "panthor_props.h"
#include "panthor_regs.h"
#include "panthor_pwr.h"

#include "csf/panthor_fw.h"
#include "am/panthor_fw.h"

static int hw_ctrls_init(struct panthor_device *ptdev);
static void hw_ctrls_apply(struct panthor_device *ptdev);

enum {
	PANTHOR_ARCH_10_X = 0,
	PANTHOR_ARCH_11_8,
	PANTHOR_ARCH_12_8,
	PANTHOR_ARCH_13_8,
	PANTHOR_ARCH_14_8,
	PANTHOR_ARCH_15_8,
	PANTHOR_ARCH_COUNT
};

static struct panthor_hw panthor_hw_devices[] = {
/* Offsets from GPU Architectures 10.x */
#define MMU_AS_BASE				0x2400
#define MMU_AS_STRIDE				0x40
#define MCU_CONTROL_BASE			0x700
#define GPU_CONTROL_BASE			0x0
	/* Applies to: 10.8, 10.10, 10.12 */
	[PANTHOR_ARCH_10_X] = {
		.arch_id = GPU_ARCH_ID_MAKE(10, 0, 0),
		.arch_mask = GPU_ARCH_ID_MAKE(0xFF, 0, 0),
		.issues = {
			BIT(PANTHOR_HW_ISSUE_3886865) |
			BIT(PANTHOR_HW_ISSUE_2425029) |
			BIT(PANTHOR_HW_ISSUE_3973992) |
			BIT(PANTHOR_HW_ISSUE_4112260)
		},
		.map = {
			.mmu_as_base = MMU_AS_BASE,
			.mmu_as_stride = MMU_AS_STRIDE,
			.mcu_control_base = MCU_CONTROL_BASE,
			.gpu_control_base = GPU_CONTROL_BASE,
			.gpu_irq = {
				.name = "gpu",
				.base = GPU_CONTROL_BASE,
			},
			.job_irq = {
				.name = "job",
				.base = JOB_CONTROL_BASE,
			},
			.mmu_irq = {
				.name = "mmu",
				.base = MMU_CONTROL_BASE,
			}
		},
		.ops = {
			.soft_reset = panthor_gpu_soft_reset,
			.l2_power_off = panthor_gpu_l2_power_off,
			.l2_power_on = panthor_gpu_l2_power_on,
			.fault_source_show = panthor_device_fault_source_show_10,
		}
	},
	[PANTHOR_ARCH_11_8] = {
		.arch_id = GPU_ARCH_ID_MAKE(11, 8, 0),
		.arch_mask = GPU_ARCH_ID_MAKE(0xFF, 0xFF, 0),
		.features = {
			BIT(PANTHOR_HW_FEATURE_PRFCNT_FEATURES)
		},
		.issues = {
			BIT(PANTHOR_HW_ISSUE_3886865) |
			BIT(PANTHOR_HW_ISSUE_2425029) |
			BIT(PANTHOR_HW_ISSUE_3973992) |
			BIT(PANTHOR_HW_ISSUE_4112260)
		},
		.map = {
			.mmu_as_base = MMU_AS_BASE,
			.mmu_as_stride = MMU_AS_STRIDE,
			.mcu_control_base = MCU_CONTROL_BASE,
			.gpu_control_base = GPU_CONTROL_BASE,
			.gpu_irq = {
				.name = "gpu",
				.base = GPU_CONTROL_BASE,
			},
			.job_irq = {
				.name = "job",
				.base = JOB_CONTROL_BASE,
			},
			.mmu_irq = {
				.name = "mmu",
				.base = MMU_CONTROL_BASE,
			}
		},
		.ops = {
			.soft_reset = panthor_gpu_soft_reset,
			.l2_power_off = panthor_gpu_l2_power_off,
			.l2_power_on = panthor_gpu_l2_power_on,
			.fault_source_show = panthor_device_fault_source_show_10,
		}
	},
	[PANTHOR_ARCH_12_8] = {
		.arch_id = GPU_ARCH_ID_MAKE(12, 8, 0),
		.arch_mask = GPU_ARCH_ID_MAKE(0xFF, 0xFF, 0),
		.features = {
			BIT(PANTHOR_HW_FEATURE_GPU_CTRL_CACHE_FLUSH_PA_RANGE) |
			BIT(PANTHOR_HW_FEATURE_PRFCNT_FEATURES)
		},
		.issues = {
			BIT(PANTHOR_HW_ISSUE_3886865) |
			BIT(PANTHOR_HW_ISSUE_3973992) |
			BIT(PANTHOR_HW_ISSUE_4112260)
		},
		.map = {
			.mmu_as_base = MMU_AS_BASE,
			.mmu_as_stride = MMU_AS_STRIDE,
			.mcu_control_base = MCU_CONTROL_BASE,
			.gpu_control_base = GPU_CONTROL_BASE,
			.gpu_irq = {
				.name = "gpu",
				.base = GPU_CONTROL_BASE,
			},
			.job_irq = {
				.name = "job",
				.base = JOB_CONTROL_BASE,
			},
			.mmu_irq = {
				.name = "mmu",
				.base = MMU_CONTROL_BASE,
			}
		},
		.ops = {
			.soft_reset = panthor_gpu_soft_reset,
			.l2_power_off = panthor_gpu_l2_power_off,
			.l2_power_on = panthor_gpu_l2_power_on,
			.fault_source_show = panthor_device_fault_source_show_10,
		}
	},
	[PANTHOR_ARCH_13_8] = {
		.arch_id = GPU_ARCH_ID_MAKE(13, 8, 0),
		.arch_mask = GPU_ARCH_ID_MAKE(0xFF, 0xFF, 0),
		.features = {
			BIT(PANTHOR_HW_FEATURE_GPU_CTRL_CACHE_FLUSH_PA_RANGE) |
			BIT(PANTHOR_HW_FEATURE_PRFCNT_FEATURES)
		},
		.issues = {
			BIT(PANTHOR_HW_ISSUE_3886865) |
			BIT(PANTHOR_HW_ISSUE_3973992) |
			BIT(PANTHOR_HW_ISSUE_4112260)
		},
		.map = {
			.mmu_as_base = MMU_AS_BASE,
			.mmu_as_stride = MMU_AS_STRIDE,
			.mcu_control_base = MCU_CONTROL_BASE,
			.gpu_control_base = GPU_CONTROL_BASE,
			.gpu_irq = {
				.name = "gpu",
				.base = GPU_CONTROL_BASE,
			},
			.job_irq = {
				.name = "job",
				.base = JOB_CONTROL_BASE,
			},
			.mmu_irq = {
				.name = "mmu",
				.base = MMU_CONTROL_BASE,
			}
		},
		.ops = {
			.soft_reset = panthor_gpu_soft_reset,
			.l2_power_off = panthor_gpu_l2_power_off,
			.l2_power_on = panthor_gpu_l2_power_on,
			.fault_source_show = panthor_device_fault_source_show_10,
		}
	},
#define PWR_CONTROL_BASE			0x800
	[PANTHOR_ARCH_14_8] = {
		.arch_id = GPU_ARCH_ID_MAKE(14, 8, 0),
		.arch_mask = GPU_ARCH_ID_MAKE(0xFF, 0xFF, 0),
		.features = {
			BIT(PANTHOR_HW_FEATURE_GPU_DISCOVER) |
			BIT(PANTHOR_HW_FEATURE_GPU_CTRL_CACHE_FLUSH_PA_RANGE) |
			BIT(PANTHOR_HW_FEATURE_PRFCNT_FEATURES) |
			BIT(PANTHOR_HW_FEATURE_NX) |
			BIT(PANTHOR_HW_FEATURE_PWR_CONTROL)
		},
		.issues = {
			BIT(PANTHOR_HW_ISSUE_3886865) |
			BIT(PANTHOR_HW_ISSUE_3973992) |
			BIT(PANTHOR_HW_ISSUE_4275983) |
			BIT(PANTHOR_HW_ISSUE_4112260)
		},
		.map = {
			.mmu_as_base = MMU_AS_BASE,
			.mmu_as_stride = MMU_AS_STRIDE,
			.mcu_control_base = MCU_CONTROL_BASE,
			.gpu_control_base = GPU_CONTROL_BASE,
			.pwr_control_base = PWR_CONTROL_BASE,
			.gpu_irq = {
				.name = "IRQAW",
				.base = GPU_CONTROL_BASE,
			},
			.job_irq = {
				.name = "IRQAW",
				.base = JOB_CONTROL_BASE,
			},
			.mmu_irq = {
				.name = "IRQAW",
				.base = MMU_CONTROL_BASE,
			},
			.pwr_irq = {
				.name = "IRQAW",
				.base = PWR_CONTROL_BASE,
			}
		},
		.ops = {
			.soft_reset = panthor_gpu_soft_reset,
			.l2_power_off = panthor_pwr_l2_power_off,
			.l2_power_on = panthor_pwr_l2_power_on,
			.fault_source_show = panthor_device_fault_source_show_14,
		}
	},
#undef GPU_CONTROL_BASE
#undef MCU_CONTROL_BASE
#undef MMU_AS_STRIDE
#undef MMU_AS_BASE
#undef PWR_CONTROL_BASE

/* Offsets from GPU Architectures 15.x */
#define MMU_AS_BASE				0x2800
#define MMU_AS_STRIDE				0x80
#define MCU_CONTROL_BASE			0x3100
#define GPU_CONTROL_BASE			0x3000
#define PWR_CONTROL_BASE			0x3800
	[PANTHOR_ARCH_15_8] = {
		.arch_id = GPU_ARCH_ID_MAKE(15, 8, 0),
		.arch_mask = GPU_ARCH_ID_MAKE(0xFF, 0xFF, 0),
		.features = {
			BIT(PANTHOR_HW_FEATURE_GPU_DISCOVER) |
			BIT(PANTHOR_HW_FEATURE_GPU_CTRL_CACHE_FLUSH_PA_RANGE) |
			BIT(PANTHOR_HW_FEATURE_PRFCNT_FEATURES) |
			BIT(PANTHOR_HW_FEATURE_PWR_CONTROL) |
			BIT(PANTHOR_HW_FEATURE_NX) |
			BIT(PANTHOR_HW_FEATURE_YIELD) |
			BIT(PANTHOR_HW_FEATURE_SOI) |
			BIT(PANTHOR_HW_FEATURE_FW_SCHED)
		},
		.issues = {
			BIT(PANTHOR_HW_ISSUE_3886865) |
			BIT(PANTHOR_HW_ISSUE_3935038) |
			BIT(PANTHOR_HW_ISSUE_3973992) |
			BIT(PANTHOR_HW_ISSUE_4275983)
		},
		.map = {
			.mmu_as_base = MMU_AS_BASE,
			.mmu_as_stride = MMU_AS_STRIDE,
			.mcu_control_base = MCU_CONTROL_BASE,
			.gpu_control_base = GPU_CONTROL_BASE,
			.pwr_control_base = PWR_CONTROL_BASE,
			.gpu_irq = {
				.name = "IRQAW",
				.base = GPU_CONTROL_BASE,
			},
			.job_irq = {
				.name = "IRQAW",
				.base = JOB_CONTROL_BASE,
			},
			.mmu_irq = {
				.name = "IRQAW",
				.base = MMU_CONTROL_BASE,
			},
			.pwr_irq = {
				.name = "IRQAW",
				.base = PWR_CONTROL_BASE,
			}
		},
		.ops = {
			.soft_reset = panthor_pwr_reset_soft,
			.l2_power_off = panthor_pwr_l2_power_off,
			.l2_power_on = panthor_pwr_l2_power_on,
			.hw_ctrls_init = hw_ctrls_init,
			.hw_ctrls_apply = hw_ctrls_apply,
			.fault_source_show = panthor_device_fault_source_show_14,
		},
	},
};

static int bind_hw_device(struct panthor_device *ptdev)
{
	struct panthor_gpu_id *gpu_id = &ptdev->gpu_id;
	struct panthor_hw *hdev = NULL;
	int i;

	for (i = 0; i < ARRAY_SIZE(panthor_hw_devices); i++) {
		u32 mask = panthor_hw_devices[i].arch_mask;
		u32 arch_id = panthor_hw_devices[i].arch_id;

		if ((gpu_id->arch_id & mask) == (arch_id & mask)) {
			hdev = &panthor_hw_devices[i];
			break;
		}
	}

	if (!hdev)
		return -ENODEV;

	ptdev->hw = hdev;

	return 0;
}

void panthor_hw_gpu_parse_gpu_id(struct panthor_device *ptdev, u64 gpu_id64)
{
	struct panthor_gpu_id *gpu_id = &ptdev->gpu_id;
	struct drm_panthor_gpu_info *info = &ptdev->gpu_info;

	info->gpu_id = lower_32_bits(gpu_id64);
	gpu_id->arch_major = GPU_ARCH_MAJOR(info->gpu_id);

	if (gpu_id->arch_major == GPU2_COMPAT) {
		info->gpu_id_hi = upper_32_bits(gpu_id64);

		gpu_id->arch_major = GPU2_ARCH_MAJOR(gpu_id64);
		gpu_id->arch_minor = GPU2_ARCH_MINOR(gpu_id64);
		gpu_id->arch_rev = GPU2_ARCH_REV(gpu_id64);
		gpu_id->product_major = GPU2_PROD_MAJOR(gpu_id64);
		gpu_id->version_major = GPU2_VER_MAJOR(gpu_id64);
		gpu_id->version_minor = GPU2_VER_MINOR(gpu_id64);
		gpu_id->version_status = GPU2_VER_STATUS(gpu_id64);
	} else {
		gpu_id->arch_minor = GPU_ARCH_MINOR(info->gpu_id);
		gpu_id->arch_rev = GPU_ARCH_REV(info->gpu_id);
		gpu_id->product_major = GPU_PROD_MAJOR(info->gpu_id);
		gpu_id->version_major = GPU_VER_MAJOR(info->gpu_id);
		gpu_id->version_minor = GPU_VER_MINOR(info->gpu_id);
		gpu_id->version_status = GPU_VER_STATUS(info->gpu_id);
	}

	gpu_id->arch_id =
		GPU_ARCH_ID_MAKE(gpu_id->arch_major, gpu_id->arch_minor, gpu_id->arch_rev);
	gpu_id->product_id = GPU_PRODUCT_ID_MAKE(gpu_id->arch_major, gpu_id->product_major);
}

static int panthor_hw_gpu_id_init(struct panthor_device *ptdev)
{
	u64 gpu_id64 = gpu_read(ptdev, GPU_ID);

	if (!gpu_id64)
		return -ENXIO;

	if (GPU_ARCH_MAJOR(lower_32_bits(gpu_id64)) == GPU2_COMPAT)
		gpu_id64 = gpu_read64(ptdev, GPU_ID);

	panthor_hw_gpu_parse_gpu_id(ptdev, gpu_id64);

	return 0;
}

static int hw_ctrls_init(struct panthor_device *ptdev)
{
	struct device_node *np = ptdev->base.dev->of_node;
#if IS_ENABLED(CONFIG_MALI_MTK_COMMON)
	int sleep_mode_enable = 0;
#endif /* CONFIG_MALI_MTK_COMMON */
	int err;

	err = of_property_read_u64(np, "neural-control", &ptdev->hw->ctrls.nx_ctrl);
	if (err && err != -EINVAL) {
		dev_warn(ptdev->base.dev, "Invalid DT entry found: neural-control");
		return err;
	}

	drm_dbg(&ptdev->base, "Reading: NEURAL_CONTROL=0x%llX",
		 ptdev->hw->ctrls.nx_ctrl);
#if IS_ENABLED(CONFIG_MALI_MTK_COMMON)
	if (!of_property_read_u32(np, "sleep-mode-enable", &sleep_mode_enable)) {
		dev_info(ptdev->base.dev, "Sleep mode %s", (sleep_mode_enable)? "enabled": "disabled");
		if (sleep_mode_enable == 0) {
			panthor_hw_disable_feature(ptdev, PANTHOR_HW_FEATURE_SOI);
		}
	} else {
		dev_info(ptdev->base.dev, "Sleep mode: No dts property setting, default enabled");
	}
#endif /* CONFIG_MALI_MTK_COMMON */
	return 0;
}

static void hw_ctrls_apply(struct panthor_device *ptdev)
{
	if (ptdev->gpu_id.arch_id == GPU_ARCH_ID_MAKE(14, 8, 0)) {
		gpu_write(ptdev, GPU_CTRL_REG(ptdev, NEURAL_CONTROL_14_8),
			  (u32)ptdev->hw->ctrls.nx_ctrl);
	} else {
		gpu_write64(ptdev, GPU_CTRL_REG(ptdev, NEURAL_CONTROL),
			  ptdev->hw->ctrls.nx_ctrl);
	}

	drm_dbg(&ptdev->base, "Writing: NEURAL_CONTROL=0x%llX",
		 ptdev->hw->ctrls.nx_ctrl);

	if (panthor_hw_has_issue(ptdev, PANTHOR_HW_ISSUE_4112260)) {
		u32 shader_config = gpu_read(ptdev, GPU_CTRL_REG(ptdev, SHADER_CONFIG));

		shader_config |= SHADER_CONFIG_DISABLE_CRC_AFBC_COMPRESSED;
		gpu_write(ptdev, GPU_CTRL_REG(ptdev, SHADER_CONFIG), shader_config);

		drm_dbg(&ptdev->base, "Writing: SHADER_CONFIG=0x%X", shader_config);
	}
}

static inline void panthor_hw_ctrls_apply(struct panthor_device *ptdev)
{
	if (ptdev->hw->ops.hw_ctrls_apply)
		ptdev->hw->ops.hw_ctrls_apply(ptdev);
}

static inline int panthor_hw_ctrls_init(struct panthor_device *ptdev)
{
	int err = 0;

	if (ptdev->hw->ops.hw_ctrls_init) {
		err = ptdev->hw->ops.hw_ctrls_init(ptdev);
		if (err)
			return err;

		panthor_hw_ctrls_apply(ptdev);
	}

	return err;
}

int panthor_hw_init(struct panthor_device *ptdev)
{
	int err;

	err = panthor_hw_gpu_id_init(ptdev);
	if (err)
		return err;

	return bind_hw_device(ptdev);
}

int panthor_hw_late_init(struct panthor_device *ptdev)
{
	int err;

	err = panthor_hw_ctrls_init(ptdev);
	if (err)
		return err;

	return panthor_props_init(ptdev);
}

void panthor_hw_resume(struct panthor_device *ptdev)
{
	panthor_hw_ctrls_apply(ptdev);
}

void panthor_hw_post_reset(struct panthor_device *ptdev)
{
	panthor_hw_ctrls_apply(ptdev);
}

bool panthor_hw_has_feature(struct panthor_device *ptdev,
			 enum panthor_hw_feature feature)
{
	return test_bit(feature, ptdev->hw->features);
}

void panthor_hw_disable_feature(struct panthor_device *ptdev,
				enum panthor_hw_feature feature)
{
	clear_bit(feature, ptdev->hw->features);
}

bool panthor_hw_has_issue(struct panthor_device *ptdev,
			  enum panthor_hw_issue hw_issue)
{
	return test_bit(hw_issue, ptdev->hw->issues);
}

#if IS_ENABLED(CONFIG_DRM_PANTHOR_KUNIT_TEST)
#include "tests/mocks/panthor_mock_hw.c"
#include "tests/panthor_hw.c"
#endif
