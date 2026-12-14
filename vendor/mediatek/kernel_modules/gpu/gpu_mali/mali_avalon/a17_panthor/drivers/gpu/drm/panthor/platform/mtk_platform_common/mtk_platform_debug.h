// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __MTK_PLATFORM_DEBUG_H__
#define __MTK_PLATFORM_DEBUG_H__

#define PANTHOR_PLATFORM_TAG  "[PANTHOR/PLATFORM]"
#define PANTHOR_PLATFORM_LOGD(fmt, args...) \
	do { if (PANTHOR_PLATFORM_DEBUG_ENABLE) \
            {pr_info(PANTHOR_PLATFORM_TAG"[DEBUG]@%s: "fmt"\n", __func__, ##args);} \
        else \
            {pr_debug(PANTHOR_PLATFORM_TAG"[DEBUG]@%s: "fmt"\n", __func__, ##args);} \
        } while (0)
#define PANTHOR_PLATFORM_LOGE(fmt, args...) \
	pr_info(PANTHOR_PLATFORM_TAG"[ERROR]@%s: "fmt"\n", __func__, ##args)
#define PANTHOR_PLATFORM_LOGI(fmt, args...) \
	pr_info(PANTHOR_PLATFORM_TAG"[INFO]@%s: "fmt"\n", __func__, ##args)

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
/* Dump infra status */
void mtk_debug_dump_infra_status_init(void);
void mtk_debug_dump_infra_status_term(void);
void mtk_debug_dump_infra_status(struct panthor_device *ptdev);
void mtk_debug_dump_gic_status(struct panthor_device *ptdev);
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP */

#endif /* __MTK_PLATFORM_DEBUG_H__ */
