/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __MTK_CPUFREQ_OPP_PV_TABLE_WRAPPER_H__
#define __MTK_CPUFREQ_OPP_PV_TABLE_WRAPPER_H__

#if IS_ENABLED(CONFIG_MTK_PLAT_POWER_MT6768)
#include "plat_k68/mtk_cpufreq_opp_pv_table.h"
#elif IS_ENABLED(CONFIG_MEDIATEK_CPU_DVFS_MT6761)
#include "plat_k6761/mtk_cpufreq_opp_pv_table.h"
#elif IS_ENABLED(CONFIG_MTK_PLAT_POWER_MT6765)
#include "plat_k6765/mtk_cpufreq_opp_pv_table.h"
#elif IS_ENABLED(CONFIG_MTK_PLAT_POWER_6781)
#include "plat_k6781/mtk_cpufreq_opp_pv_table.h"
#elif IS_ENABLED(CONFIG_MTK_PLAT_POWER_6833)
#include "plat_k6833/mtk_cpufreq_opp_pv_table.h"
#elif IS_ENABLED(CONFIG_MTK_PLAT_POWER_6853)
#include "plat_k6853/mtk_cpufreq_opp_pv_table.h"
#elif IS_ENABLED(CONFIG_MEDIATEK_CPU_DVFS_MT6877)
#include "plat_k6877/mtk_cpufreq_opp_pv_table.h"
#elif IS_ENABLED(CONFIG_MTK_PLAT_POWER_6893)
#include "plat_k6893/mtk_cpufreq_opp_pv_table.h"
#else
#error "No valid platform defined for mtk_cpufreq_opp_pv_table.h!"
#endif

#endif /* __MTK_CPUFREQ_OPP_PV_TABLE_WRAPPER_H__ */