// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <mali_kbase.h>
#include <mali_kbase_defs.h>
#include <mali_kbase_reset_gpu.h>
#include <backend/gpu/mali_kbase_pm_defs.h>
#include <backend/gpu/mali_kbase_pm_internal.h>
#include <backend/gpu/mali_kbase_irq_internal.h>
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
#include <platform/mtk_platform_common/mtk_platform_logbuffer.h>
#endif
#if IS_ENABLED(CONFIG_MALI_MTK_MFGSYS_FEATURES)
#include <platform/mtk_platform_common/mtk_platform_mfgsys.h>
#endif
#if IS_ENABLED(CONFIG_MALI_MTK_GHPM_STAGE1_ENABLE)
#include <gpueb_debug.h>
#include <ghpm_wrapper.h>
#include <ged_notify_sw_vsync.h>
#endif
#if IS_ENABLED(CONFIG_MALI_MTK_MFG_GPUEB_IRQ)
#include <gpueb_ipi.h>
#endif
#if IS_ENABLED(CONFIG_MTK_GPUFREQ_V2)
#include <mtk_gpufreq.h>
#endif
#if IS_ENABLED(CONFIG_MALI_MTK_MBRAIN_SUPPORT)
#include <ged_mali_event.h>
#include <platform/mtk_platform_common/mtk_platform_mali_event.h>
#endif /* CONFIG_MALI_MTK_MBRAIN_SUPPORT */

static irqreturn_t mtk_mfgsys_gpueb_irq_handler(int irq, void *data);

#if IS_ENABLED(CONFIG_MTK_GPUFREQ_V2)
void mtk_mfgsys_power_reset(struct kbase_device *kbdev, enum mtk_mfgsys_reset_type type)
{
#if IS_ENABLED(CONFIG_MALI_MTK_MFG1_POWER_RESET)
	unsigned long irq_flags = 0;

	spin_lock_irqsave(&kbdev->hwaccess_lock, irq_flags);

	mtk_mfgsys_power_reset_no_lock(kbdev, type);

	spin_unlock_irqrestore(&kbdev->hwaccess_lock, irq_flags);
#endif /* CONFIG_MALI_MTK_MFG1_POWER_RESET */
}

void mtk_mfgsys_power_reset_no_lock(struct kbase_device *kbdev, enum mtk_mfgsys_reset_type type)
{
#if IS_ENABLED(CONFIG_MALI_MTK_MFG1_POWER_RESET)
	/* power off and on once to reset MFG1 */
	gpufreq_power_control(GPU_PWR_OFF);

#if IS_ENABLED(CONFIG_MALI_MTK_GHPM_STAGE1_ENABLE) && IS_ENABLED(CONFIG_MALI_MTK_MFG0_POWER_RESET)
	/* power off and on once to reset MFG0 */
	gpueb_ctrl(GHPM_OFF, 0, SUSPEND_POWER_OFF);
	gpueb_ctrl(GHPM_ON, 0, SUSPEND_POWER_ON);
#endif /* CONFIG_MALI_MTK_GHPM_STAGE1_ENABLE && CONFIG_MALI_MTK_MFG0_POWER_RESET */

#if IS_ENABLED(CONFIG_MALI_MTK_MFG_DARK_RESET)
	/* recover dark level */
	gpufreq_set_mfgsys_config(CONFIG_PTP3, DATA_LEVEL_RECOVERY);
#endif /* CONFIG_MALI_MTK_MFG_DARK_RESET */

	gpufreq_power_control(GPU_PWR_ON);

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
	mtk_logbuffer_type_print(kbdev,
		MTK_LOGBUFFER_TYPE_EXCEPTION | MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_DEFERRED_WHEN_RESET,
		"MFG power reset (%s) completed\n", MTK_MFGSYS_RESET_TYPE_STRING(type));
#else
	dev_info(kbdev->dev, "MFG power reset (%s) completed", MTK_MFGSYS_RESET_TYPE_STRING(type));
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
#endif /* CONFIG_MALI_MTK_MFG1_POWER_RESET */
}

void mtk_mfgsys_after_reset(struct kbase_device *kbdev, enum mtk_mfgsys_reset_type type) {
#if IS_ENABLED(CONFIG_MALI_MTK_MFG_AFTER_RESET)
	gpufreq_set_mfgsys_config(CONFIG_AFTER_RESET, CONFIG_VAL_IGNORE);

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
	mtk_logbuffer_type_print(kbdev,
		MTK_LOGBUFFER_TYPE_EXCEPTION | MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_DEFERRED_WHEN_RESET,
		"MFG after reset (%s) completed\n", MTK_MFGSYS_RESET_TYPE_STRING(type));
#else
	dev_info(kbdev->dev, "MFG after reset (%s) completed", MTK_MFGSYS_RESET_TYPE_STRING(type));
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
#endif /* CONFIG_MALI_MTK_MFG_AFTER_RESET */
}

void mtk_mfgsys_mfg2_before_off(struct kbase_device *kbdev)
{
#if IS_ENABLED(CONFIG_MALI_MTK_MFG2_BEFORE_OFF)
	u64 l2_present = kbdev->gpu_props.curr_config.l2_present;
	u64 l2_trans = 0, l2_ready = 0;
	int i = 0;

	/* wait until L2 power transition is compelted or 3ms timeout */
	l2_trans = kbase_pm_get_trans_cores(kbdev, KBASE_PM_CORE_L2);
	while (l2_trans) {
		if (++i == 3000) {
			dev_err(kbdev->dev, "Waiting for L2 transition: 0x%llx timeout\n", l2_trans);
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
			mtk_logbuffer_type_print(kbdev,
				MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION,
				"Waiting for L2 transition: 0x%llx timeout\n", l2_trans);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
			break;
		}
		udelay(1);
		l2_trans = kbase_pm_get_trans_cores(kbdev, KBASE_PM_CORE_L2);
	}

	l2_ready = kbase_pm_get_ready_cores(kbdev, KBASE_PM_CORE_L2);
	/* only notify when L2 is power-on */
	if (!l2_trans && l2_ready == l2_present)
		gpufreq_set_mfgsys_config(CONFIG_MFG2_BEFORE_OFF, CONFIG_VAL_IGNORE);
#endif /* CONFIG_MALI_MTK_MFG2_BEFORE_OFF */
}

void mtk_mfgsys_mfg2_after_off(struct kbase_device *kbdev)
{
#if IS_ENABLED(CONFIG_MALI_MTK_MFG2_AFTER_OFF)
	gpufreq_set_mfgsys_config(CONFIG_MFG2_AFTER_OFF, CONFIG_VAL_IGNORE);
#endif /* CONFIG_MALI_MTK_MFG2_AFTER_OFF */
}
#else
void mtk_mfgsys_power_reset(struct kbase_device *kbdev, enum mtk_mfgsys_reset_type type) {}
void mtk_mfgsys_power_reset_no_lock(struct kbase_device *kbdev, enum mtk_mfgsys_reset_type type) {}
void mtk_mfgsys_after_reset(struct kbase_device *kbdev, enum mtk_mfgsys_reset_type type) {}
void mtk_mfgsys_mfg2_before_off(struct kbase_device *kbdev) {}
void mtk_mfgsys_mfg2_after_off(struct kbase_device *kbdev) {}
#endif /* CONFIG_MTK_GPUFREQ_V2 */

void mtk_mfgsys_gpueb_dump_ghpm_info(void)
{
#if IS_ENABLED(CONFIG_MALI_MTK_GHPM_STAGE1_ENABLE)
	dump_pm_callback_kbase_info();
	gpueb_dump_status(NULL, NULL, 0);
	dump_ghpm_info();
#endif /* CONFIG_MALI_MTK_GHPM_STAGE1_ENABLE */
}

int mtk_mfgsys_gpueb_irq_init(struct kbase_device *kbdev)
{
#if IS_ENABLED(CONFIG_MALI_MTK_MFG_GPUEB_IRQ)
	struct platform_device *pdev = NULL;
	int ret = -1, irq = -1;

	pdev = to_platform_device(kbdev->dev);
#if IS_ENABLED(CONFIG_OF)
	irq = platform_get_irq_byname(pdev, "GPUEB_MBOX1");
#else
	irq = platform_get_irq(pdev, 5);
#endif /* CONFIG_OF */
	if (irq <= 0) {
		dev_err(kbdev->dev, "Fail to get GPUEB_MBOX1 IRQ (error: %d)\n", irq);
		return -EINVAL;
	}

	kbdev->gpueb_irq = irq;
	ret = request_irq(kbdev->gpueb_irq, mtk_mfgsys_gpueb_irq_handler,
		irqd_get_trigger_type(irq_get_irq_data(kbdev->gpueb_irq)) | IRQF_SHARED,
		dev_name(kbdev->dev), kbdev);
	if (ret) {
		dev_err(kbdev->dev, "Fail to request GPUEB_MBOX1 IRQ %d (err_code: %d)\n",
			kbdev->gpueb_irq, ret);
		return -EINVAL;
	}

	kbdev->low_volt_count = 0;
	kbdev->brcast_timeout_count = 0;
#endif /* CONFIG_MALI_MTK_MFG_GPUEB_IRQ */

	return 0;
}

static irqreturn_t mtk_mfgsys_gpueb_irq_handler(int irq, void *data)
{
#if IS_ENABLED(CONFIG_MALI_MTK_MFG_GPUEB_IRQ)
	struct kbase_device *kbdev = data;
	unsigned int gpueb_mbox1_irq = 0;

	gpueb_mbox1_irq = gpueb_get_mbox1_irq();
	if (gpueb_mbox1_irq & BIT(0))
		kbdev->low_volt_count++;
	else if (gpueb_mbox1_irq & BIT(1))
		kbdev->brcast_timeout_count++;

	dev_err(kbdev->dev, "Receive GPUEB MBOX1 IRQ: 0x%08x, low_volt[%llu], brcast_timeout[%llu]\n",
		gpueb_mbox1_irq, kbdev->low_volt_count, kbdev->brcast_timeout_count);
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
	mtk_logbuffer_type_print(kbdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION,
		"Receive GPUEB MBOX1 IRQ: 0x%08x, low_volt[%llu], brcast_timeout[%llu]\n",
		gpueb_mbox1_irq, kbdev->low_volt_count, kbdev->brcast_timeout_count);
#endif /*  CONFIG_MALI_MTK_LOG_BUFFER*/

	if (kbase_prepare_to_reset_gpu(kbdev, RESET_FLAGS_NONE)) {
#if IS_ENABLED(CONFIG_MALI_MTK_MBRAIN_SUPPORT)
		ged_mali_event_update_gpu_reset_nolock(GPU_RESET_GPUEB_IRQ_NOTIFY);
#endif /* CONFIG_MALI_MTK_MBRAIN_SUPPORT */
		kbase_reset_gpu(kbdev);
	} else
		dev_err(kbdev->dev, "GPU is already under reset, ignore GPUEB IRQ reset\n");

	if (gpueb_mbox1_irq & BIT(0))
		gpueb_clr_mbox1_irq(BIT(0));
	else if (gpueb_mbox1_irq & BIT(1))
		gpueb_clr_mbox1_irq(BIT(1));
#endif /* CONFIG_MALI_MTK_MFG_GPUEB_IRQ */

	return IRQ_HANDLED;
}

u64 mtk_mfgsys_get_shader_present(u64 hw_shader_present)
{
#if IS_ENABLED(CONFIG_MTK_GPUFREQ_V2)
	unsigned int shader_present = 0;

	if (!hw_shader_present)
		return hw_shader_present;

	shader_present = gpufreq_get_shader_present();
	if (shader_present && ((hw_shader_present | shader_present) == hw_shader_present)) {
		hw_shader_present &= shader_present;
	} else {
		pr_info("%s,illegal shader present , HW: 0x%llx, SW: 0x%x\n",
			__func__, hw_shader_present, shader_present);
		BUG_ON(1);
	}
#endif /* CONFIG_MTK_GPUFREQ_V2 */

	return hw_shader_present;
}

u64 mtk_mfgsys_get_neural_present(u64 hw_neural_present)
{
#if IS_ENABLED(CONFIG_MTK_GPUFREQ_V2)
	unsigned int neural_present = 0;

	if (!hw_neural_present)
		return hw_neural_present;

	neural_present = gpufreq_get_neural_present();
	if (neural_present && ((hw_neural_present | neural_present) == hw_neural_present)) {
		hw_neural_present &= neural_present;
	} else {
		pr_info("%s,illegal neural present , HW: 0x%llx, SW: 0x%x\n",
			__func__, hw_neural_present, neural_present);
		BUG_ON(1);
	}
#endif /* CONFIG_MTK_GPUFREQ_V2 */

	return hw_neural_present;
}
