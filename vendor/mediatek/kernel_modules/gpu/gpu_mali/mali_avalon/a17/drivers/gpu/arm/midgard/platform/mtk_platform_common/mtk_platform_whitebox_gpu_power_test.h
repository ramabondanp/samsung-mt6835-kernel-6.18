// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#ifndef __MTK_PLATFORM_WHITEBOX_GPU_POWER_TEST_H__
#define __MTK_PLATFORM_WHITEBOX_GPU_POWER_TEST_H__

int mtk_debug_whitebox_gpu_power_test_debugfs_init(struct kbase_device *kbdev);
int mtk_debug_whitebox_gpu_power_test_init(void);

#endif /* __MTK_PLATFORM_WHITEBOX_GPU_POWER_TEST_H__ */