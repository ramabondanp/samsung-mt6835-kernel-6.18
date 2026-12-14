/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __MTK_PLATFORM_MFGSYS_H__
#define __MTK_PLATFORM_MFGSYS_H__

/**************************************************
 * Definition
 **************************************************/
#define MTK_MFGSYS_RESET_TYPE_STRING(type) \
	( \
		type == MTK_MFGSYS_RESET_SOFT ? __stringify(RESET_SOFT) : \
		type == MTK_MFGSYS_RESET_HARD ? __stringify(RESET_HARD) : \
		type == MTK_MFGSYS_SYS_SOFT_RESET ? __stringify(SYS_SOFT_RESET) : \
		type == MTK_MFGSYS_SYS_HARD_RESET ? __stringify(SYS_HARD_RESET) : \
		type == MTK_MFGSYS_CLOSE_WINDOW ? __stringify(CLOSE_WINDOW) : "UNKNOWN" \
	)

/**************************************************
 * Enumeration
 **************************************************/
enum mtk_mfgsys_reset_type {
	MTK_MFGSYS_RESET_SOFT = 0,
	MTK_MFGSYS_RESET_HARD = 1,
	MTK_MFGSYS_SYS_SOFT_RESET,
	MTK_MFGSYS_SYS_HARD_RESET,
	MTK_MFGSYS_CLOSE_WINDOW,
};

/**************************************************
 * Function
 **************************************************/
void mtk_mfgsys_power_reset(struct kbase_device *kbdev, enum mtk_mfgsys_reset_type type);
void mtk_mfgsys_power_reset_no_lock(struct kbase_device *kbdev, enum mtk_mfgsys_reset_type type);
void mtk_mfgsys_after_reset(struct kbase_device *kbdev, enum mtk_mfgsys_reset_type type);
void mtk_mfgsys_mfg2_before_off(struct kbase_device *kbdev);
void mtk_mfgsys_mfg2_after_off(struct kbase_device *kbdev);
void mtk_mfgsys_gpueb_dump_ghpm_info(void);
int mtk_mfgsys_gpueb_irq_init(struct kbase_device *kbdev);
u64 mtk_mfgsys_get_shader_present(u64 hw_shader_present);
u64 mtk_mfgsys_get_neural_present(u64 hw_neural_present);

#endif /* __MTK_PLATFORM_MFGSYS_H__ */
