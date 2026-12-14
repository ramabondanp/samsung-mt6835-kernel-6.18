// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#define pr_fmt(fmt) KBUILD_MODNAME "@(%s:%d) " fmt, __func__, __LINE__

#include <linux/delay.h>
#include <linux/math64.h>
#include <linux/of.h>
#include <linux/types.h>
#include <linux/pm_runtime.h>
#include <linux/regulator/consumer.h>
#include <linux/regulator/driver.h>
#include <linux/regmap.h>

#include "osal.h"
#include "connv3_hw.h"
#include "coredump/connv3_dump_mng.h"
#include "connv3_mt6995.h"

/*******************************************************************************
*                         C O M P I L E R   F L A G S
********************************************************************************
*/

/*******************************************************************************
*                                 M A C R O S
********************************************************************************
*/
#define PLATFORM_SOC_CHIP		0x6995
#define CONN_HW_VER			0x7999
#define CONN_ADIE_ID			0x7999

/*******************************************************************************
*                    E X T E R N A L   R E F E R E N C E S
********************************************************************************
*/

/*******************************************************************************
*                              C O N S T A N T S
********************************************************************************
*/

/*******************************************************************************
*                             D A T A   T Y P E S
********************************************************************************
*/

/*******************************************************************************
*                  F U N C T I O N   D E C L A R A T I O N S
********************************************************************************
*/

static u32 connv3_get_adie_chipid_mt6995_mt7999(void);
/* For development */
static u32 connsys_pre_cal_blocking_enable_mt6995_mt7999(void);

struct connv3_hw_ops_struct g_connv3_hw_ops_mt6995_mt7999 = {
	.connsys_plt_get_chipid = connv3_soc_get_chipid_mt6995,
	.connsys_plt_get_adie_chipid = connv3_get_adie_chipid_mt6995_mt7999,
	.connsys_plt_pre_cal_blocking_enable = connsys_pre_cal_blocking_enable_mt6995_mt7999,
};

const struct connv3_coredump_platform_ops g_connv3_dump_ops_mt6995_mt7999 = {
	.connv3_dump_plt_get_chipid = connv3_get_adie_chipid_mt6995_mt7999,
	.connv3_dump_plt_exception_filter = connv3_dump_exception_filter,
};

extern struct connv3_hw_ops_struct g_consys_hw_ops_mt6995_mt7999;
extern struct connv3_platform_pmic_ops g_connv3_platform_pmic_ops_mt6995;
extern struct connv3_platform_pinctrl_ops g_connv3_platform_pinctrl_ops_mt6995;

const struct connv3_plat_data g_connv3_mt6995_mt7999_plat_data = {
	.chip_id = PLATFORM_SOC_CHIP,
	.consys_hw_version = CONN_HW_VER,
	.hw_ops = &g_connv3_hw_ops_mt6995_mt7999,
	.platform_pmic_ops = &g_connv3_platform_pmic_ops_mt6995,
	.platform_pinctrl_ops = &g_connv3_platform_pinctrl_ops_mt6995,
	.platform_coredump_ops = &g_connv3_dump_ops_mt6995_mt7999,
	.platform_dbg_ops = NULL, // No debug SOP
	.platform_clock_ops = NULL, // Not co-clock
};

static u32 connv3_get_adie_chipid_mt6995_mt7999(void)
{
	return CONN_ADIE_ID;
}

u32 connsys_pre_cal_blocking_enable_mt6995_mt7999(void)
{
	/* Disable pre-cal blocking for fpga project */
	return 0;
}

