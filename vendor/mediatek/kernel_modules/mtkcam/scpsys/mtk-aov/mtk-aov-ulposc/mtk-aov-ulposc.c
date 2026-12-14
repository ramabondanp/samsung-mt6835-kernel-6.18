// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 *
 * Author: ChenHung Yang <chenhung.yang@mediatek.com>
 */

#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/module.h>
#include <linux/regmap.h>
#include <linux/mfd/syscon.h>
#include <linux/io.h>
#include <linux/delay.h>
#include <clk-fmeter.h>

#include "mtk-aov-drv.h"
#include "mtk-aov-ulposc.h"
#include "mtk-aov-ulposc-hw.h"
#include "mtk-aov-core.h"
#include "mtk-aov-regs.h"
#include "mtk-aov-log.h"

struct mtk_aov_ulposc_ops *g_ulposc_ops;

int aov_ulposc_turn_on_off(struct mtk_aov *aov_dev, bool turnon)
{
	int ret = 0;

	// ap turn on
	if (g_ulposc_ops->_enable) {
		g_ulposc_ops->_enable(aov_dev, turnon);
		return 0;
	}

	// scp turn on
	if (turnon) {
		ret = aov_core_send_cmd(aov_dev, AOV_SCP_CMD_TURN_ON_ULPOSC, NULL, 0, false);
		if (ret < 0)
			dev_info(aov_dev->dev, "%s: send cmd(%d) fail", __func__, AOV_SCP_CMD_TURN_ON_ULPOSC);
		else
			dev_info(aov_dev->dev, "%s: send cmd(%d) done", __func__, AOV_SCP_CMD_TURN_ON_ULPOSC);
	} else {
		ret = aov_core_send_cmd(aov_dev, AOV_SCP_CMD_TURN_OFF_ULPOSC, NULL, 0, false);
		if (ret < 0)
			dev_info(aov_dev->dev, "%s: send cmd(%d) fail", __func__, AOV_SCP_CMD_TURN_OFF_ULPOSC);
		else
			dev_info(aov_dev->dev, "%s: send cmd(%d) done", __func__, AOV_SCP_CMD_TURN_OFF_ULPOSC);
	}

	return 0;
}

static int aov_ulposc_check_cali_result_with_criteria(struct mtk_aov *aov_dev, unsigned int rate)
{
	struct aov_ulposc_info *info = &(aov_dev->ulposc_info);
	unsigned int current_val = 0;
	int ret = 0;

	if (g_ulposc_ops->_scp_awake_ops) {
		ret = g_ulposc_ops->_scp_awake_ops(aov_dev, 1);
		if (ret)
			return 0;
	}

	aov_ulposc_turn_on_off(aov_dev, 0);
	g_ulposc_ops->_set_config(aov_dev, CALI_CONFIG);
	aov_ulposc_turn_on_off(aov_dev, 1);

	current_val = g_ulposc_ops->_get_fmeter_result(aov_dev, RESULT_FMETER);

	if (current_val < (info->ulposc_cali_result_target * (100 + rate)/100) &&
		current_val > (info->ulposc_cali_result_target * (100 - rate)/100)) {
		info->ulposc_cali_done = true;
		dev_info(aov_dev->dev,"[%s] pass: %dkHz, target: %dkHz\n", __func__,
			current_val, info->ulposc_cali_result_target);
	} else {
		dev_info(aov_dev->dev,"[%s] fail: %dkHz, target: %dkHz\n", __func__,
			current_val, info->ulposc_cali_result_target);
	}

	if (g_ulposc_ops->_scp_awake_ops)
		ret = g_ulposc_ops->_scp_awake_ops(aov_dev, 0);

	return info->ulposc_cali_done;
}

int aov_ulposc_check_cali_result(struct mtk_aov *aov_dev)
{
	return aov_ulposc_check_cali_result_with_criteria(aov_dev, ULPOSC_CALI_MIS_RATE_TEMP_VAR);
}

static int aov_ulposc_cali_process(struct mtk_aov *aov_dev)
{
	struct aov_ulposc_info *info = &(aov_dev->ulposc_info);
	unsigned int target_val = 0, current_val = 0, ret = 0;
	unsigned int min = 0, max = 0, mid  = 0;
	unsigned int diff_by_min = 0, diff_by_max = 0xffffffff;
	unsigned int factor_cali_result = 0;
	unsigned int cur_slope = 0, best_slope = 0, err = 0, best_slope_err = 0xffffffff;
	int i = 0;

	target_val = info->ulposc_cali_target;

	/* calibration KV slope */
	if (g_ulposc_ops->_set_cali_mode)
		g_ulposc_ops->_set_cali_mode(aov_dev, KV_SLOPE_MODE);

	if (g_ulposc_ops->_set_cali_kv_slope_value) {
		dev_info(aov_dev->dev, "[%s] calibration KV slope %dkHz\n", __func__, target_val);
		for (i = 0; i < ULPOSC_CALI_KV_SLOPE_ROUND; i++) {
			cur_slope = (1 << i) - 1;
			g_ulposc_ops->_set_cali_kv_slope_value(aov_dev, cur_slope);
			current_val = g_ulposc_ops->_get_fmeter_result(aov_dev, CALI_FMETER);
			err = (current_val > target_val) ? (current_val - target_val) : (target_val - current_val);
			if (err < best_slope_err) {
				best_slope = cur_slope;
				best_slope_err = err;
			}
		}
		g_ulposc_ops->_set_cali_kv_slope_value(aov_dev, best_slope);
	}

	/* calibration ICO current f0 (binary search) */
	if (g_ulposc_ops->_set_cali_mode)
		g_ulposc_ops->_set_cali_mode(aov_dev, ICO_CURRENT_MODE);

	if (g_ulposc_ops->_set_cali_ico_current_value) {
		dev_info(aov_dev->dev, "[%s] calibration ICO current %dkHz\n", __func__, target_val);
		min = 0x0;
		max = 0x1 << info->ulposc_cali_f0_bit;

		do {
			mid = (min + max) / 2;
			if (mid == min) {
				pr_debug("turning_factor0 mid(%u) == min(%u)\n", mid, min);
				break;
			}
			g_ulposc_ops->_set_cali_ico_current_value(aov_dev, mid);
			current_val = g_ulposc_ops->_get_fmeter_result(aov_dev, CALI_FMETER);
			if (current_val > target_val)
				max = mid;
			else
				min = mid;
		} while (min <= max);

		g_ulposc_ops->_set_cali_ico_current_value(aov_dev, min);
		current_val = g_ulposc_ops->_get_fmeter_result(aov_dev, CALI_FMETER);
		diff_by_min = (current_val > target_val) ? (current_val - target_val) : (target_val - current_val);
		g_ulposc_ops->_set_cali_ico_current_value(aov_dev, max);
		current_val = g_ulposc_ops->_get_fmeter_result(aov_dev, CALI_FMETER);
		diff_by_max = (current_val > target_val) ? (current_val - target_val) : (target_val - current_val);
		factor_cali_result = (diff_by_min < diff_by_max) ? min : max;
		g_ulposc_ops->_set_cali_ico_current_value(aov_dev, factor_cali_result);
	}

	/* calibration C_BANK f1+f2 (binary search) */
	if (g_ulposc_ops->_set_cali_mode)
		g_ulposc_ops->_set_cali_mode(aov_dev, C_BANK_MODE);

	if (g_ulposc_ops->_set_cali_factor1_value) {
		dev_info(aov_dev->dev, "[%s] calibration C_BANK f1 %dkHz\n", __func__, target_val);
		min = 0x0;
		max = 0x1 << info->ulposc_cali_f1_bit;

		do {
			mid = (min + max) / 2;
			if (mid == min) {
				pr_debug("turning_factor1 mid(%u) == min(%u)\n", mid, min);
				break;
			}
			g_ulposc_ops->_set_cali_factor1_value(aov_dev, mid);
			current_val = g_ulposc_ops->_get_fmeter_result(aov_dev, CALI_FMETER);
			if (current_val > target_val)
				max = mid;
			else
				min = mid;
		} while (min <= max);

		g_ulposc_ops->_set_cali_factor1_value(aov_dev, min);
		current_val = g_ulposc_ops->_get_fmeter_result(aov_dev, CALI_FMETER);
		diff_by_min = (current_val > target_val) ? (current_val - target_val) : (target_val - current_val);
		g_ulposc_ops->_set_cali_factor1_value(aov_dev, max);
		current_val = g_ulposc_ops->_get_fmeter_result(aov_dev, CALI_FMETER);
		diff_by_max = (current_val > target_val) ? (current_val - target_val) : (target_val - current_val);
		factor_cali_result = (diff_by_min < diff_by_max) ? min : max;
		g_ulposc_ops->_set_cali_factor1_value(aov_dev, factor_cali_result);
	}

	if (g_ulposc_ops->_set_cali_factor2_value) {
		dev_info(aov_dev->dev, "[%s] calibration C_BANK f2 %dkHz\n", __func__, target_val);
		min = 0x0;
		max = 0x1 << info->ulposc_cali_f2_bit;

		do {
			mid = (min + max) / 2;
			if (mid == min) {
				pr_debug("turning_factor2 mid(%u) == min(%u)\n", mid, min);
				break;
			}
			g_ulposc_ops->_set_cali_factor2_value(aov_dev, mid);
			current_val =  g_ulposc_ops->_get_fmeter_result(aov_dev, CALI_FMETER);
			if (current_val > target_val)
				max = mid;
			else
				min = mid;
		} while (min <= max);

		g_ulposc_ops->_set_cali_factor2_value(aov_dev, min);
		current_val = g_ulposc_ops->_get_fmeter_result(aov_dev, CALI_FMETER);
		diff_by_min = (current_val > target_val) ? (current_val - target_val):(target_val - current_val);
		g_ulposc_ops->_set_cali_factor2_value(aov_dev, max);
		current_val = g_ulposc_ops->_get_fmeter_result(aov_dev, CALI_FMETER);
		diff_by_max = (current_val > target_val) ? (current_val - target_val):(target_val - current_val);
		factor_cali_result = (diff_by_min < diff_by_max) ? min : max;
		g_ulposc_ops->_set_cali_factor2_value(aov_dev, factor_cali_result);
	}

	/* set calibration result */
	g_ulposc_ops->_set_cali_result(aov_dev);

	/* check calibration result */
	ret = aov_ulposc_check_cali_result_with_criteria(aov_dev, ULPOSC_CALI_MIS_RATE);
	if (ret)
		dev_info(aov_dev->dev, "[%s] pass,\n", __func__);
	else
		dev_info(aov_dev->dev, "[%s] fail,\n", __func__);

	return 0;
}

void aov_ulposc_dts_init(struct mtk_aov *aov_dev)
{
	unsigned int base_pa = 0;
	struct aov_ulposc_info *info = &(aov_dev->ulposc_info);

	info->ulposc_support = of_property_read_bool(aov_dev->dev->of_node, "ulposc-support");
	if (!info->ulposc_support) {
		dev_info(aov_dev->dev, "%s: no ulposc support\n", __func__);
		return;
	}

	if (of_property_read_string(aov_dev->dev->of_node, "ver", &(info->ver)))
		info->ver = "isp8";

	g_ulposc_ops = &ulposc_isp8;

	if (!strcasecmp(info->ver, "isp8"))
		g_ulposc_ops = &ulposc_isp8;
	else if (!strcasecmp(info->ver, "isp8s") || !strcasecmp(info->ver, "v2"))
		g_ulposc_ops = &ulposc_isp8s;
	else if (!strcasecmp(info->ver, "isp66"))
		g_ulposc_ops = &ulposc_isp66;

	g_ulposc_ops->_init(aov_dev);
	info->ulposc_cali_done = false;
	if (!of_property_read_u32(aov_dev->dev->of_node, "vlp-base", &base_pa))
		info->base = ioremap(base_pa, 0x1000);
	else if (!of_property_read_u32(aov_dev->dev->of_node, "base", &base_pa))
		info->base = ioremap(base_pa, 0x1000);
	else
		info->base = NULL;
}

int aov_ulposc_cali(struct mtk_aov *aov_dev)
{
	struct aov_ulposc_info *info = &(aov_dev->ulposc_info);
	int ret = 0;

	if (!info->ulposc_support) {
		dev_info(aov_dev->dev, "%s:no ulposc-support", __func__);
		return 0;
	}

	if (info->ulposc_cali_done) {
		dev_info(aov_dev->dev, "%s:ulposc cali done, no need to cali", __func__);
		return 0;
	}

	if (g_ulposc_ops->_scp_awake_ops) {
		ret = g_ulposc_ops->_scp_awake_ops(aov_dev, 1);
		if (ret)
			return ret;
	}
	g_ulposc_ops->_set_config(aov_dev, INIT_CONFIG);
	aov_ulposc_turn_on_off(aov_dev, 0);
	g_ulposc_ops->_set_config(aov_dev, PRE_CONFIG);
	aov_ulposc_turn_on_off(aov_dev, 1);
	aov_ulposc_cali_process(aov_dev);
	aov_ulposc_turn_on_off(aov_dev, 0);
	if (g_ulposc_ops->_scp_awake_ops)
		ret = g_ulposc_ops->_scp_awake_ops(aov_dev, 0);

	return 0;
}
