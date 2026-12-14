/* SPDX-License-Identifier: GPL-2.0 or MIT */
/* Copyright 2026 ARM Limited. All rights reserved. */

#ifndef __PANTHOR_SYSTEM_DRV_H__
#define __PANTHOR_SYSTEM_DRV_H__

#define AM_IRQ_RAWSTAT				0x40
#define AM_IRQ_CLEAR				0x4C
#define AM_IRQ_MASK				0x58
#define AM_IRQ_STATUS				0x70
#define   AM_IRQ_RESET_COMPLETED		BIT(1)
#define   AM_IRQ_INVALID_COMMAND		BIT(2)
#define   AM_IRQ_INVALID_ACCESS_MASK		GENMASK(31, 16)
#define   AM_IRQ_INVALID_ACCESS(x)		FIELD_GET(AM_IRQ_INVALID_ACCESS_MASK, x)

#define AM_SYSTEM_STATUS			0xC0
#define AM_SYSTEM_COMMAND			0xC4
#define   CMD_INDEX(x)				FIELD_PREP(GENMASK(11, 8), x)
#define   CMD_SOFT_RESET			0x10
#define   CMD_HARD_RESET			0x11
#define   CMD_AW_RESET				0x12


#define AMBA_ENABLE				0x300
#define   AMBA_COHERENCY_PROTOCOL_MASK		GENMASK(4, 0)
#define   AMBA_COHERENCY_PROTOCOL_SET(x)	FIELD_PREP(AMBA_COHERENCY_PROTOCOL_MASK, x)
#define   AMBA_COHERENCY_PROTOCOL_GET(x)	FIELD_GET(AMBA_COHERENCY_PROTOCOL_MASK, x)
#define     AMBA_COHERENCY_ACE_LITE		0
#define     AMBA_COHERENCY_NONE			31
#define   AMBA_SHAREABLE_CACHE_SUPPORT		BIT(5)
#define L2_CONFIG				0x304
#define   L2_CONFIG_PBHA_HWU_MASK		GENMASK(15, 12)
#define   L2_CONFIG_PBHA_HWU_SET(x)		FIELD_PREP(L2_CONFIG_PBHA_HWU_MASK, x)
#define   L2_CONFIG_PBHA_HWU_GET(x)		FIELD_GET(L2_CONFIG_PBHA_HWU_MASK, x)
#define   L2C_SLICE_HASH_ENABLE			BIT(24)
#define L2C_SLICE_HASH(n)			(0x310 + (0x4 * n))
#define   L2C_SLICE_HASH_COUNT			3
#define AM_CONFIG				0x400
#define CSF_CONFIG				0x410
#define SHADER_CONFIG				0x420
#define   SHADER_CONFIG_DISABLE_CRC_AFBC_COMPRESSED	BIT(1)
#define TILER_CONFIG				0x430
#define L2_MMU_CONFIG				0x440
#define NEURAL_CONFIG				0x450

#if IS_ENABLED(CONFIG_MALI_MTK_CORE_MASK_SET)
#define CSF_CONFIG_0_CHECK_BIT      (1 << 15)
#endif /* CONFIG_MALI_MTK_CORE_MASK_SET */

#define AM_IRQ_DEFAULT_MASK \
	(AM_IRQ_RESET_COMPLETED | AM_IRQ_INVALID_COMMAND | AM_IRQ_INVALID_ACCESS_MASK)

#define REG_POLL_SLEEP_US 1
#ifdef CONFIG_DRM_PANTHOR_AM_RESET_TIMEOUT_US
#define AM_RESET_TIMEOUT_US CONFIG_DRM_PANTHOR_AM_RESET_TIMEOUT_US
#else
#define AM_RESET_TIMEOUT_US 20000
#endif

#if IS_ENABLED(CONFIG_MALI_MTK_PWR_CTRL)
#include "am/panthor_am_discover.h"

union panthor_l2c_slice_hash {
	u32 v15[L2C_SLICE_HASH_COUNT];
};

struct panthor_system_config_regs {
	u32 amba_enable;
	u32 l2_config;
	u64 csf_config[2];
	u64 shader_config[2];
	u64 tiler_config[2];
	u64 l2_mmu_config[2];
	u64 neural_config[2];
	union panthor_l2c_slice_hash l2c_slice_hash;
};

struct panthor_system_regs {
	u64 am_config[2];
	u32 config_reg_count;
	struct panthor_system_config_regs *config_regs;
};

struct panthor_system_dt_config {
	u32 base_addr;
	u8 coherency_protocol;
	bool write_no_snoop_full_transaction;
	u8 pbha_propagate_bits;
	bool l2c_slice_hash_enable;
	union panthor_l2c_slice_hash l2c_slice_hash;
};

struct panthor_system {
	struct device *dev;
	void __iomem *iomem;
	struct panthor_am_discover props;

	atomic_t initialized;

	struct {
		int num;
		int flags;
		u64 mask;
		spinlock_t mask_lock;
		atomic_t state;
	} irq;
#if IS_ENABLED(CONFIG_MALI_MTK_PWR_CTRL)
	struct {
		/** Callback for when the GPU is idle and the power to it can be switched off.
		 *
		 * The system integrator can decide whether to either do nothing, just switch off
		 * the clocks to the GPU, or to completely power down the GPU.
		 * The platform specific private pointer kbase_device::platform_context can be
		 * accessed and modified in here. It is the platform \em callbacks responsibility
		 * to initialize and terminate this pointer if used (see @ref kbase_platform_funcs_conf).
		 *
		 * If runtime PM is enabled and @power_runtime_gpu_idle_callback is used
		 * then this callback should power off the GPU (or switch off the clocks
		 * to GPU) immediately. If @power_runtime_gpu_idle_callback is not used,
		 * then this callback can set the autosuspend timeout (if desired) and
		 * let the GPU be powered down later.
		 */
		void (*power_off_callback)(struct device *dev);

		/** Callback for when the GPU is about to become active and power must be supplied.
		 *
		 * This function must not return until the GPU is powered and clocked sufficiently
		 * for register access to succeed. The return value specifies whether the GPU was
		 * powered down since the call to power_off_callback.
		 * If the GPU is in reset state it should return 2, if the GPU state has been lost
		 * then this function must return 1, otherwise it should return 0.
		 * The platform specific private pointer kbase_device::platform_context can be
		 * accessed and modified in here. It is the platform \em callbacks responsibility
		 * to initialize and terminate this pointer if used (see @ref kbase_platform_funcs_conf).
		 *
		 * The return value of the first call to this function is ignored.
		 *
		 * @return 2 if GPU in reset state, 1 if the GPU state may have been lost, 0 otherwise.
		 */
		int (*power_on_callback)(struct device *dev);

		/** Callback for when the system is requesting a suspend and GPU power
		 * must be switched off.
		 *
		 * Note that if this callback is present, then this may be called
		 * without a preceding call to power_off_callback. Therefore this
		 * callback must be able to take any action that might otherwise happen
		 * in power_off_callback.
		 *
		 * The platform specific private pointer kbase_device::platform_context
		 * can be accessed and modified in here. It is the platform \em
		 * callbacks responsibility to initialize and terminate this pointer if
		 * used (see @ref kbase_platform_funcs_conf).
		 */
		void (*power_suspend_callback)(struct device *dev);

		/** Callback for when the system is resuming from a suspend and GPU
		 * power must be switched on.
		 *
		 * Note that if this callback is present, then this may be called
		 * without a following call to power_on_callback. Therefore this
		 * callback must be able to take any action that might otherwise happen
		 * in power_on_callback.
		 *
		 * The platform specific private pointer kbase_device::platform_context
		 * can be accessed and modified in here. It is the platform \em
		 * callbacks responsibility to initialize and terminate this pointer if
		 * used (see @ref kbase_platform_funcs_conf).
		 */
		void (*power_resume_callback)(struct device *dev);
	} pm;
#endif /* CONFIG_MALI_MTK_PWR_CTRL */
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
	struct regulator *regulator;
	struct clk *clk;
#endif /*CONFIG_MALI_MTK_DISABLE_REGULATOR*/
	u32 config_count;
	struct panthor_system_dt_config *configs;

	struct panthor_system_regs regs;

};

int panthor_mtk_platform_pm_init(struct panthor_system *ptdev);

#endif /* CONFIG_MALI_MTK_PWR_CTRL */

#endif
