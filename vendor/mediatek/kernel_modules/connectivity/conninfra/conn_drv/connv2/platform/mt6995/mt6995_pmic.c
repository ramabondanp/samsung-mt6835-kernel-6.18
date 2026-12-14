// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include <linux/platform_device.h>
#include <linux/regulator/consumer.h>
#include <linux/regmap.h>
#include <linux/timer.h>

#include "osal.h"
#include "consys_hw.h"
#include "consys_reg_util.h"
#include "pmic_mng.h"
#include "mt6995_pmic.h"
#include "mt6995_consys_reg_offset.h"
#include "mt6995_pos.h"
#include "mt6995_soc.h"

static struct regulator *reg_VGPS09;
static struct regulator *reg_VGPS18;

static int consys_plt_pmic_get_from_dts_mt6995(struct platform_device*, struct conninfra_dev_cb*);
static int consys_plt_pmic_common_power_ctrl_mt6995(unsigned int enable,
					unsigned int curr_status, unsigned int next_status);
static int consys_plt_pmic_common_power_low_power_mode_mt6995(unsigned int enable,
					unsigned int curr_status, unsigned int next_status);

const struct consys_platform_pmic_ops g_consys_platform_pmic_ops_mt6995 = {
	.consys_pmic_get_from_dts = consys_plt_pmic_get_from_dts_mt6995,
	.consys_pmic_common_power_ctrl = consys_plt_pmic_common_power_ctrl_mt6995,
	.consys_pmic_common_power_low_power_mode = consys_plt_pmic_common_power_low_power_mode_mt6995,
};

static int consys_plt_pmic_common_power_ctrl_mt6995(unsigned int enable,
					unsigned int curr_status, unsigned int next_status)
{
	int ret = 0;
#ifndef CONFIG_FPGA_EARLY_PORTING
	struct regmap *r2 = g_regmap_mt6661_2;

	if (reg_VGPS09 == NULL) {
		pr_info("%s reg_VGPS09 is NULL", __func__);
		return -1;
	}

	if (reg_VGPS18 == NULL) {
		pr_info("%s reg_VGPS18 is NULL", __func__);
		return -1;
	}

	if (r2 == NULL) {
		pr_info("%s g_regmap_mt6661_2 is NULL", __func__);
		return -1;
	}

	if (curr_status == 0 && next_status != 0) {
		regulator_set_voltage(reg_VGPS09, 900000, 900000);
		regulator_set_voltage(reg_VGPS18, 1800000, 1800000);
		regmap_write(r2, MT6661_RG_BUCK5_VOTER2_EN_LO_SET_ADDR, 1 << 4);

		if (consys_co_clock_type_mt6995() == CONNSYS_CLOCK_SCHEMATIC_26M_EXTCXO ||
			consys_is_rc_mode_enable_mt6995() == 0) {
			regulator_set_mode(reg_VGPS18, REGULATOR_MODE_NORMAL);
			regulator_set_mode(reg_VGPS09, REGULATOR_MODE_NORMAL);
			ret = regulator_enable(reg_VGPS18);
			ret = regulator_enable(reg_VGPS09);
			pr_info("%s set VGPS09 SW_EN=1, ret = %d\n", __func__, ret);
			pr_info("%s set VGPS18 SW_EN=1, ret = %d\n", __func__, ret);
		}
	}

	if (curr_status != 0 && next_status == 0) {
		if (consys_is_rc_mode_enable_mt6995() == 0) {
			ret = regulator_disable(reg_VGPS18);
			ret = regulator_disable(reg_VGPS09);
			pr_info("%s set VGPS18 SW_EN=0 for legacy mode, ret = %d\n", __func__, ret);
		}
		regmap_write(r2, MT6661_RG_BUCK5_VOTER2_EN_LO_CLR_ADDR, 1 << 4);
	}
#endif
	return ret;
}

static int consys_plt_pmic_get_from_dts_mt6995(struct platform_device* pdev, struct conninfra_dev_cb* cb)
{
	reg_VGPS09 = devm_regulator_get_optional(&pdev->dev, "vcn09");
	if (IS_ERR(reg_VGPS09)) {
		pr_notice("[%s] Regulator_get VCN_09 fail\n", __func__);
		reg_VGPS09 = NULL;
	}

	reg_VGPS18 = devm_regulator_get_optional(&pdev->dev, "vcn18");
	if (IS_ERR(reg_VGPS18)) {
		pr_notice("[%s] Regulator_get VCN_18 fail\n", __func__);
		reg_VGPS18 = NULL;
	}
	return 0;
}

static int consys_plt_pmic_common_power_low_power_mode_mt6995(unsigned int enable,
					unsigned int curr_status, unsigned int next_status)
{
	int ret = 0;
#ifndef CONFIG_FPGA_EARLY_PORTING
	struct regmap *r = g_regmap_mt6661;
	struct regmap *r2 = g_regmap_mt6661_2;


	if (((curr_status != 0) && (next_status != 0)) || (enable == 0))
		return 0;

	if (r == NULL) {
		pr_info("%s g_regmap_mt6661 is NULL\n", __func__);
		return -1;
	}

	if (r2 == NULL) {
		pr_info("%s g_regmap_mt6661_2 is NULL\n", __func__);
		return -1;
	}

	if (reg_VGPS09 == NULL) {
		pr_info("%s reg_VGPS09 is NULL\n", __func__);
		return -1;
	}

	if (reg_VGPS18 == NULL) {
		pr_info("%s reg_VGPS18 is NULL\n", __func__);
		return -1;
	}

	if (consys_is_rc_mode_enable_mt6995()) {
		regmap_write(r, MT6661_RG_LDO_LNC60_7_RC_MX0_SEL, 6);
		regmap_write(r, MT6661_RG_LDO_LNC60_7_RC_OP_MODE0_CLR, 1 << 1);
		regmap_write(r, MT6661_RG_LDO_LNC60_7_RC_OP_EN0_SET,   1 << 1);
		regmap_write(r, MT6661_RG_LDO_LNC60_7_RC_OP_CFG0_CLR,  1 << 1);

		regmap_write(r2, MT6661_RG_LDO_LNC60_7_RC_MX0_SEL, 6);
		regmap_write(r2, MT6661_RG_LDO_LNC60_7_RC_OP_MODE0_CLR, 1 << 1);
		regmap_write(r2, MT6661_RG_LDO_LNC60_7_RC_OP_EN0_SET,   1 << 1);
		regmap_write(r2, MT6661_RG_LDO_LNC60_7_RC_OP_CFG0_CLR,  1 << 1);

		if (consys_co_clock_type_mt6995() == CONNSYS_CLOCK_SCHEMATIC_26M_EXTCXO) {
			ret = regulator_disable(reg_VGPS18);
			ret = regulator_disable(reg_VGPS09);
			pr_info("%s set reg_VGPS18 SW_EN=0 for TCXO, ret = %d\n", __func__, ret);
		}
	}
#endif
	return ret;
}

