// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#define pr_fmt(fmt) KBUILD_MODNAME "@(%s:%d) " fmt, __func__, __LINE__

#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/math64.h>
#include <linux/of.h>
#include <linux/types.h>
#include <linux/pm_runtime.h>
#include <linux/iio/consumer.h>

#include "osal.h"
#include "conninfra_conf.h"
#include "connv3_hw.h"
#include "connv3_clock_mng.h"
#include "coredump/connv3_dump_mng.h"
#include "connv3_mt6995_pmic.h"
#include "conn_adaptor.h"
#include "mt6653_dbg.h"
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
#define CONN_HW_VER			0x6653
#define CONN_ADIE_ID			0x6653

#define MT6653_PLAT_CUSTOM_DATA_SIZE	4

/*******************************************************************************
*                    E X T E R N A L   R E F E R E N C E S
********************************************************************************
*/
extern struct platform_device *g_connv3_pdev;
extern int connv3_plt_pinctrl_is_dfd_pin_init_done_mt6995(void);

/*******************************************************************************
*                              C O N S T A N T S
********************************************************************************
*/

/*******************************************************************************
*                             D A T A   T Y P E S
********************************************************************************
*/
static u32 g_custom_data_size = 0;
static u8 g_custom_param[MT6653_PLAT_CUSTOM_DATA_SIZE] = {0};

/*******************************************************************************
*                  F U N C T I O N   D E C L A R A T I O N S
********************************************************************************
*/

u32 connv3_soc_get_chipid_mt6995(void);
int connv3_get_mbrain_conninfra_data_mt6995(uint32_t *buf, uint32_t size, uint32_t *used);

static u32 connv3_get_adie_chipid_mt6995(void);
static u32 connv3_reset_type_support_mt6995(void);
static u8* connv3_get_custom_option_mt6995(u32 *size);
static u32 connv3_check_platform_status_mt6995(void);

/*******************************************************************************
*                            P U B L I C   D A T A
********************************************************************************
*/

static bool g_is_co_clock_mt6995 = false;

struct connv3_hw_ops_struct g_connv3_hw_ops_mt6995 = {
	.connsys_plt_get_chipid = connv3_soc_get_chipid_mt6995,
	.connsys_plt_get_adie_chipid = connv3_get_adie_chipid_mt6995,
	.connsys_plt_reset_type_support = connv3_reset_type_support_mt6995,
	.connsys_plt_get_custom_option = connv3_get_custom_option_mt6995,
	.connsys_plt_check_status = connv3_check_platform_status_mt6995,
	.connsys_plt_get_mbrain_conninfra_data = connv3_get_mbrain_conninfra_data_mt6995,
};

const struct connv3_coredump_platform_ops g_connv3_dump_ops_mt6995 = {
	.connv3_dump_plt_get_chipid = connv3_get_adie_chipid_mt6995,
	.connv3_dump_plt_exception_filter = connv3_dump_exception_filter,
};

extern struct connv3_hw_ops_struct g_consys_hw_ops_mt6995;
extern struct connv3_platform_pmic_ops g_connv3_platform_pmic_ops_mt6995;
extern struct connv3_platform_pinctrl_ops g_connv3_platform_pinctrl_ops_mt6995;
extern const struct connv3_platform_dbg_ops g_connv3_hw_dbg_mt6653;

const struct connv3_plat_data g_connv3_mt6995_plat_data = {
	.chip_id = PLATFORM_SOC_CHIP,
	.consys_hw_version = CONN_HW_VER,
	.hw_ops = &g_connv3_hw_ops_mt6995,
	.platform_pmic_ops = &g_connv3_platform_pmic_ops_mt6995,
	.platform_pinctrl_ops = &g_connv3_platform_pinctrl_ops_mt6995,
	.platform_coredump_ops = &g_connv3_dump_ops_mt6995,
	.platform_dbg_ops = &g_connv3_hw_dbg_mt6653,
};

u32 connv3_soc_get_chipid_mt6995(void)
{
	return PLATFORM_SOC_CHIP;
}

u32 connv3_get_adie_chipid_mt6995(void)
{
	return CONN_ADIE_ID;
}

static u32 connv3_reset_type_support_mt6995(void)
{
	return connv3_plt_pinctrl_is_dfd_pin_init_done_mt6995();
}

u32 connv3_dump_exception_filter(char *exp_log)
{
	int match_idx;

	match_idx = conninfra_conf_exp_filter_check(exp_log);

	if (match_idx >= 0) {
		pr_info("[%s] exp_log = %s, match_idx = %d\n", __func__, exp_log, match_idx);
		return 1;
	}

	return 0;
}

u32 connv3_check_platform_status_mt6995(void)
{
	connv3_plt_pmic_vbat_status_mt6995();
	connv3_plt_pmic_check_status_mt6995();
	return 0;
}

u8* connv3_get_custom_option_mt6995(u32 *size)
{
	static bool is_init = false;
	static u16 ext_32K_ticks = 32500;
	static u16 poweroffble_ap_enable_pmic = 0; /* control PMIC_EN1 */
	static u16 pmic_uvlo_level = 0; /* 0: skip, 1: 2.0V, 2: 2.1V, 3: 2.2V */
	static u16 pmic_rising_uvlo_level = 0; /* 0: skip, 1: 2.6V, 2: 2.7V */

	u32 value;
	int ret;

	if (!is_init) {
		ret = of_property_read_u32(g_connv3_pdev->dev.of_node, "ext-32k-ticks", &value);
		if (ret)
			pr_notice("[%s] read co_clock prop fail\n", __func__);
		else
			ext_32K_ticks = (u16)value;

		if (g_is_co_clock_mt6995)
			poweroffble_ap_enable_pmic = 1;
		else
			poweroffble_ap_enable_pmic = 0;

		ret = of_property_read_u32(g_connv3_pdev->dev.of_node, "pmic-uvlo-level", &value);
		if (ret)
			pr_notice("[%s] use default PMIC UVLO level\n", __func__);
		else
			pmic_uvlo_level = (u16)value;

		ret = of_property_read_u32(g_connv3_pdev->dev.of_node, "pmic-rising-uvlo-level", &value);
		if (ret)
			pr_notice("[%s] use default PMIC UVLO level\n", __func__);
		else
			pmic_rising_uvlo_level = (u16)value;

		/* Copy data to array */
		memcpy(g_custom_param, &ext_32K_ticks, 2);
		/* 1.2V 32K input: g_custom_param[2] bit[0]
		 * For 6995 with 6687, it is always true.
		 */
		g_custom_param[2] = 0x1;
		/* g_custom_param[2] bit[1] */
		if (poweroffble_ap_enable_pmic)
			g_custom_param[2] |= 0x02;
		/* g_custom_param[2] bit[2:3] */
		if (pmic_uvlo_level)
			g_custom_param[2] |= ((pmic_uvlo_level & 0x3) << 2);
		/* g_custom_param[3] bit[4:6] */
		if (pmic_rising_uvlo_level)
			g_custom_param[2] |= ((pmic_rising_uvlo_level & 0x7) << 4);
		g_custom_data_size = MT6653_PLAT_CUSTOM_DATA_SIZE; /* one byte as reserved. */

		is_init = true;
	}

	if (size == NULL) {
		pr_notice("[%s] input error, size == NULL\n", __func__);
		return NULL;
	}

	*size = g_custom_data_size;
	pr_info("[%s] data size = %d data=[0x%x 0x%x 0x%x 0x%x]\n",
		__func__, *size,
		g_custom_param[0], g_custom_param[1], g_custom_param[2], g_custom_param[3]);
	return g_custom_param;
}

#define CONNINFRA_VERSION	0x03
#define MBRAIN_DATA_VERSION	0x02
int connv3_get_mbrain_conninfra_data_mt6995(uint32_t *buf, uint32_t size, uint32_t *used)
{
	int index = 0, remain_size = size, power_data_size = 0;

	buf[0] = (uint32_t)((CONNINFRA_VERSION << 24) | (MBRAIN_DATA_VERSION << 16));
	index++;
	remain_size--;

	get_mt6653_power_state_dump_data(buf + index, remain_size, &power_data_size);
	buf[0] |= (uint32_t)(((uint8_t)power_data_size) << 8);
	*used = power_data_size + 1;

	return 0;
}
