// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2019 MediaTek Inc.
 *
 * Author: ChenHung Yang <chenhung.yang@mediatek.com>
 */

#include "mtk-aov-ctrl.h"

#include <linux/clk-provider.h>
#include <linux/of_graph.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/printk.h>
#include <linux/string.h>
#include <linux/delay.h>

#include "scp.h"
#include "scp_ramdisk.h"
#include "adaptor-def.h"

const char *ap_csi_clk_name = "clk_top_ap_step0";
const char *scp_csi_clk_name = "clk_top_aov_step0";
const char *seninf0_csi_name = "clk_top_seninf";
const char *seninf1_csi_name = "clk_top_seninf1";
const char *seninf2_csi_name = "clk_top_seninf2";
const char *seninf3_csi_name = "clk_top_seninf3";
const char *seninf4_csi_name = "clk_top_seninf4";
const char *seninf5_csi_name = "clk_top_seninf5";

static const char * const reg_names[] = {
	ADAPTOR_REGULATOR_NAMES
};

static const char * const aov_ap_reg_names[] = {
	AOV_AP_REGULATOR_NAMES
};

static const char * const state_names[] = {
	AOV_STATE_NAMES
};

static void parse_sensor_mclk(struct device_node *dep_node, struct clk **mclk,
	struct clk **mclk_ap, struct clk **mclk_scp, uint32_t sensor_id)
{
	*mclk = of_clk_get_by_name(dep_node, "mclk");
	if (IS_ERR(*mclk)) {
		*mclk = NULL;
		pr_err("[%s] check camera dts sensor(%u) mclk\n", __func__, sensor_id);
		WARN_ON(true);
	}
	*mclk_ap = of_clk_get_by_name(dep_node, "24");
	if (IS_ERR(*mclk_ap)) {
		*mclk_ap = NULL;
		pr_err("[%s] check camera dts sensor(%u) mclk 24\n", __func__, sensor_id);
		WARN_ON(true);
	}
	*mclk_scp = of_clk_get_by_name(dep_node, "26_ulposc");
	if (IS_ERR(*mclk_scp)) {
		*mclk_scp = NULL;
		pr_err("[%s] check camera dts sensor(%u) mclk 26_ulposc\n", __func__, sensor_id);
		WARN_ON(true);
	}
}

static void parse_sensor_csi_port(struct device_node *dep_node,
	uint32_t *sensor_csi_port, uint32_t sensor_id)
{
	struct device_node *csi_node = of_graph_get_remote_node(dep_node, 0, 0);

	if (!csi_node) {
		pr_err("[%s] check camera dts sensor port\n", __func__);
		WARN_ON(true);
	} else {
		const char *port_value = NULL;

		if (of_property_read_string(csi_node, "csi-port", &port_value) != 0) {
			pr_err("[%s] check camera dts sensor(%u) csi port\n", __func__, sensor_id);
			WARN_ON(true);
		} else {
			if (kstrtou32(port_value, 10, sensor_csi_port))
				pr_err("[%s] sensor(%u) csi port fail to kstrtou32\n", __func__, sensor_id);
			pr_info("[%s] sensor(%u) csi port(%u)\n", __func__, sensor_id, *sensor_csi_port);
		}
		of_node_put(csi_node);
	}
}

static void parse_sensor_regulator(struct device *aov_dev, struct device_node *dep_node,
	bool *ap_rt5133, struct regulator **regulator, uint32_t sensor_id)
{
	const char *reg_name;
	struct device_node *reg_np;
	char prop[64];
	int ret = 0;

	for (uint32_t i = 0; i < AOV_AP_GPIO_MAXCNT; i++) {
		ap_rt5133[i] = false;
		regulator[i] = NULL;
	}

	for (uint32_t i = 0; i < REGULATOR_MAXCNT; i++) {
		/* check if base/ldo1/gpio1/gpio2/gpio3
		 * RT5133 rules:
		 * enable base for all power from rt5133 at AP
		 * enable ldo1 for ldo1 and all gpio from rt5133 at AP
		 * enable ldo5 for TOF sensor using ldo5 from rt5133 at AP
		 */
		reg_name = "";
		ret = snprintf(prop, sizeof(prop), "%s-supply", reg_names[i]);
		if ((ret < 0) || (ret >= sizeof(prop))) {
			dev_info(aov_dev, "snprintf error ret %d\n", ret);
			break;
		}
		reg_np = of_parse_phandle(dep_node, prop, 0);
		if (reg_np) {
			of_property_read_string(reg_np, "regulator-name", &reg_name);
			of_node_put(reg_np);
		}
		if (strstr(reg_name, "base")) {
			ap_rt5133[AOV_RT5133_BASE] = true;
			dev_info(aov_dev, "sensor(%d) %s use %s\n", sensor_id, reg_names[i], reg_name);
		} else if (strstr(reg_name, "ldo1") ||
					strstr(reg_name, "gpio1") ||
					strstr(reg_name, "gpio2") ||
					strstr(reg_name, "gpio3")) {
			ap_rt5133[AOV_RT5133_LDO1] = true;
			dev_info(aov_dev, "sensor(%d) %s use %s\n", sensor_id, reg_names[i], reg_name);
		} else if (strstr(reg_name, "ldo5")) {
			ap_rt5133[AOV_RT5133_LDO5] = true;
			dev_info(aov_dev, "sensor(%d) %s use %s\n", sensor_id, reg_names[i], reg_name);
		} else {
			continue;
		}
	}
}

void aov_ctrl_init(struct device *dev, struct aov_ctrl_info *info)
{
	uint32_t i = 0;
	struct device_node *dep_node = NULL;
	int num_clocks = 0;
	const char *clk_name = NULL;
	info->dev = dev;

	/* seninf_top clock info for csi clock */
	dep_node = of_parse_phandle(
				dev->of_node, "seninf-top-supply", 0);
	if (!dep_node) {
		dev_info(dev, "check aov dts seninf-top-supply\n");
		WARN_ON(true);
		return;
	}
	num_clocks = of_property_count_strings(dep_node, "clock-names");
	num_clocks = (num_clocks > 0) ? num_clocks : 0;
	info->seninf_clk_rdy = (num_clocks > 0) ? true : false;
	dev_info(dev, "seninf_top's num_clocks = %d, seninf_clk_rdy = %d\n",
			num_clocks, info->seninf_clk_rdy);
	info->seninf_clk = devm_kzalloc(dev, num_clocks*sizeof(struct clk *), GFP_KERNEL);
	for (i=0; i<num_clocks; i++) {
		if (!of_property_read_string_index(dep_node, "clock-names", i, &clk_name)) {
			info->seninf_clk[i] = of_clk_get(dep_node, i);
			if (IS_ERR(info->seninf_clk[i])) {
				info->seninf_clk[i] = NULL;
				dev_info(dev, "seninf_top no clk %s\n", clk_name);
			}
			if (strcmp(clk_name, ap_csi_clk_name) == 0) {
				info->ap_csi_clk_id = i;
				dev_info(dev, "seninf_top's clock[%d]: %s\n", i, clk_name);
			} else if (strcmp(clk_name, scp_csi_clk_name) == 0) {
				info->scp_csi_clk_id = i;
				dev_info(dev, "seninf_top's clock[%d]: %s\n", i, clk_name);
			} else if (strcmp(clk_name, seninf0_csi_name) == 0) {
				info->seninf0_csi_id = i;
				dev_info(dev, "seninf_top's clock[%d]: %s\n", i, clk_name);
			} else if (strcmp(clk_name, seninf1_csi_name) == 0) {
				info->seninf1_csi_id = i;
				dev_info(dev, "seninf_top's clock[%d]: %s\n", i, clk_name);
			} else if (strcmp(clk_name, seninf2_csi_name) == 0) {
				info->seninf2_csi_id = i;
				dev_info(dev, "seninf_top's clock[%d]: %s\n", i, clk_name);
			} else if (strcmp(clk_name, seninf3_csi_name) == 0) {
				info->seninf3_csi_id = i;
				dev_info(dev, "seninf_top's clock[%d]: %s\n", i, clk_name);
			} else if (strcmp(clk_name, seninf4_csi_name) == 0) {
				info->seninf4_csi_id = i;
				dev_info(dev, "seninf_top's clock[%d]: %s\n", i, clk_name);
			} else if (strcmp(clk_name, seninf5_csi_name) == 0) {
				info->seninf5_csi_id = i;
				dev_info(dev, "seninf_top's clock[%d]: %s\n", i, clk_name);
			}
		}
	}
	of_node_put(dep_node);

	/* sensor 0 mclk info and csi port */
	dep_node = of_parse_phandle(
				dev->of_node, "sensor0", 0);
	if (dep_node) {
		parse_sensor_mclk(dep_node, &info->sensor0_mclk,
			&info->sensor0_mclk_ap, &info->sensor0_mclk_scp, 0);
		parse_sensor_csi_port(dep_node, &info->sensor0_csi_port, 0);
		parse_sensor_regulator(dev, dep_node, info->sensor0_ap_rt5133, info->sensor0_regulator, 0);
		of_node_put(dep_node);
	} else {
		dev_info(dev, "not define sensor 0 in aov dts\n");
	}

	/* sensor 1 mclk info and csi port */
	dep_node = of_parse_phandle(
				dev->of_node, "sensor1", 0);
	if (dep_node) {
		parse_sensor_mclk(dep_node, &info->sensor1_mclk,
			&info->sensor1_mclk_ap, &info->sensor1_mclk_scp, 1);
		parse_sensor_csi_port(dep_node, &info->sensor1_csi_port, 1);
		parse_sensor_regulator(dev, dep_node, info->sensor1_ap_rt5133, info->sensor1_regulator, 1);
		of_node_put(dep_node);
	} else {
		dev_info(dev, "not define sensor 1 in aov dts\n");
	}

	/* sensor 2 mclk info and csi port */
	dep_node = of_parse_phandle(
				dev->of_node, "sensor2", 0);
	if (dep_node) {
		parse_sensor_mclk(dep_node, &info->sensor2_mclk,
			&info->sensor2_mclk_ap, &info->sensor2_mclk_scp, 2);
		parse_sensor_csi_port(dep_node, &info->sensor2_csi_port, 2);
		parse_sensor_regulator(dev, dep_node, info->sensor2_ap_rt5133, info->sensor2_regulator, 2);
		of_node_put(dep_node);
	} else {
		dev_info(dev, "not define sensor 2 in aov dts\n");
	}

	/* pinctrl */
	info->pinctrl = devm_pinctrl_get(dev);
	if (IS_ERR(info->pinctrl)) {
		dev_info(dev, "fail to get pinctrl\n");
		return;
	}

	/* pinctrl states */
	for (i = 0; i < AOV_STATE_MAXCNT; i++) {
		info->state[i] = pinctrl_lookup_state(
				info->pinctrl, state_names[i]);
		if (IS_ERR(info->state[i])) {
			info->state[i] = NULL;
			dev_info(dev, "no state %s\n", state_names[i]);
		}
	}
}

static void aov_select_state(uint32_t state_id, struct aov_ctrl_info *info)
{
	int ret = 0;

	if (!info->pinctrl || !info->state[state_id]) {
		dev_info(info->dev, "info->pinctrl(%p), info->state[%u](%p)\n",
		info->pinctrl, state_id, info->state[state_id]);
		return;
	}
	ret = pinctrl_select_state(info->pinctrl, info->state[state_id]);
	if (ret < 0) {
		dev_info(info->dev, "select(%s)(fail) %d\n", state_names[state_id], ret);
		return;
	}
	dev_info(info->dev, "select(%s)(correct)\n", state_names[state_id]);
}

static void aov_set_parent(struct clk *clock, struct clk *freq)
{
	int ret = 0;

	ret = clk_prepare_enable(clock);
	if (ret) {
		pr_info("clk_prepare_enable(%s),ret(%d)(fail)\n", __clk_get_name(clock), ret);
		return;
	}
	pr_info("clk_prepare_enable(%s),ret(%d)(correct)\n", __clk_get_name(clock), ret);
	ret = clk_set_parent(clock, freq);
	if (ret) {
		pr_info("mclk(%s) clk_set_parent (%s),ret(%d)(fail)\n", __clk_get_name(clock),
			__clk_get_name(freq), ret);
		return;
	}
	pr_info("clk_set_parent(%s),ret(%d)(correct)\n", __clk_get_name(freq), ret);
	clk_disable_unprepare(clock);
	pr_info("clk_disable_unprepare(%s)\n", __clk_get_name(clock));
}

static int switch_csi_clk_to_scp(int csi_port, struct aov_ctrl_info *info)
{
	if (!info->seninf_clk_rdy) {
		dev_info(info->dev, "skip switch csi\n");
		return 0;
	}
	switch (csi_port) {
	case 0:
		aov_set_parent(info->seninf_clk[info->seninf0_csi_id], info->seninf_clk[info->scp_csi_clk_id]);
		break;
	case 1:
		aov_set_parent(info->seninf_clk[info->seninf1_csi_id], info->seninf_clk[info->scp_csi_clk_id]);
		break;
	case 2:
		aov_set_parent(info->seninf_clk[info->seninf2_csi_id], info->seninf_clk[info->scp_csi_clk_id]);
		break;
	case 3:
		aov_set_parent(info->seninf_clk[info->seninf3_csi_id], info->seninf_clk[info->scp_csi_clk_id]);
		break;
	case 4:
		aov_set_parent(info->seninf_clk[info->seninf4_csi_id], info->seninf_clk[info->scp_csi_clk_id]);
		break;
	case 5:
		aov_set_parent(info->seninf_clk[info->seninf5_csi_id], info->seninf_clk[info->scp_csi_clk_id]);
		break;
	default:
		dev_info(info->dev, "csi_port(%d) not valid, please check dts!\n",
			csi_port);
		return -EINVAL;
	}
	return 0;
}

static int switch_csi_clk_to_ap(int csi_port, struct aov_ctrl_info *info)
{
	if (!info->seninf_clk_rdy) {
		dev_info(info->dev, "skip switch csi\n");
		return 0;
	}
	switch (csi_port) {
	case 0:
		aov_set_parent(info->seninf_clk[info->seninf0_csi_id], info->seninf_clk[info->ap_csi_clk_id]);
		break;
	case 1:
		aov_set_parent(info->seninf_clk[info->seninf1_csi_id], info->seninf_clk[info->ap_csi_clk_id]);
		break;
	case 2:
		aov_set_parent(info->seninf_clk[info->seninf2_csi_id], info->seninf_clk[info->ap_csi_clk_id]);
		break;
	case 3:
		aov_set_parent(info->seninf_clk[info->seninf3_csi_id], info->seninf_clk[info->ap_csi_clk_id]);
		break;
	case 4:
		aov_set_parent(info->seninf_clk[info->seninf4_csi_id], info->seninf_clk[info->ap_csi_clk_id]);
		break;
	case 5:
		aov_set_parent(info->seninf_clk[info->seninf5_csi_id], info->seninf_clk[info->ap_csi_clk_id]);
		break;
	default:
		dev_info(info->dev, "csi_port(%d) not valid, please check dts!\n",
			csi_port);
		return -EINVAL;
	}
	return 0;
}

static int set_ap_regulator(struct device *aov_dev,
	struct regulator **regulator, bool *ap_rt5133, bool enable)
{
	int ret = 0;

	for (uint32_t i = 0; i < AOV_AP_GPIO_MAXCNT; i++) {
		if ((i != AOV_GPIO_BASE) && (ap_rt5133[i] == false))
			continue;
		if (enable) {
			regulator[i] =
				devm_regulator_get_optional(aov_dev, aov_ap_reg_names[i]);
			if (IS_ERR(regulator[i])) {
				regulator[i] = NULL;
				dev_info(aov_dev, "no reg %s\n", aov_ap_reg_names[i]);
			} else {
				ret = regulator_enable(regulator[i]);
				if (ret) {
					dev_info(aov_dev,
						"regulator_enable(%s),ret(%d)(fail)\n",
						aov_ap_reg_names[i], ret);
					return ret;
				}
			}
			dev_info(aov_dev,
				"regulator_enable(%s),ret(%d)(correct)\n",
				aov_ap_reg_names[i], ret);
			if (i == AOV_RT5133_BASE)
				usleep_range(4000, 4100);
		} else {
			if (regulator[i]) {
				ret = regulator_disable(regulator[i]);
				if (ret) {
					dev_info(aov_dev,
						"regulator_disable(%s),ret(%d)(fail)\n",
						aov_ap_reg_names[i], ret);
					return ret;
				}

				devm_regulator_put(regulator[i]);
				regulator[i] = NULL;

				dev_info(aov_dev,
					"- regulator_disable(%s),ret(%d)(correct)\n",
					aov_ap_reg_names[i], ret);
			} else {
				dev_info(aov_dev,
					"regulator(%s) already disable\n",
					aov_ap_reg_names[i]);
			}
		}
	}
	return ret;
}

int aov_resource_switch_to_scp(int32_t sensor_id, struct aov_ctrl_info *info)
{
	dev_info(info->dev, "sensor %d resource switch to scp\n", sensor_id);
	int ret = 0;

	ret = scp_debug_wake_request(DBG_WAKE_AOV);
	if (ret != 0)
		dev_info(info->dev, "scp_debug_wake_request fail! ret(%d)\n", ret);
	switch (sensor_id) {
	case 0:
		aov_select_state(STATE_CAM_0_SCL_SCP, info);
		aov_select_state(STATE_CAM_0_SDA_SCP, info);
		aov_set_parent(info->sensor0_mclk, info->sensor0_mclk_scp);
		switch_csi_clk_to_scp(info->sensor0_csi_port, info);
		set_ap_regulator(info->dev, info->sensor0_regulator, info->sensor0_ap_rt5133, true);

		break;
	case 1:
		aov_select_state(STATE_CAM_1_SCL_SCP, info);
		aov_select_state(STATE_CAM_1_SDA_SCP, info);
		aov_set_parent(info->sensor1_mclk, info->sensor1_mclk_scp);
		switch_csi_clk_to_scp(info->sensor1_csi_port, info);
		set_ap_regulator(info->dev, info->sensor1_regulator, info->sensor1_ap_rt5133, true);
		break;
	case 2:
		aov_select_state(STATE_CAM_2_SCL_SCP, info);
		aov_select_state(STATE_CAM_2_SDA_SCP, info);
		aov_set_parent(info->sensor2_mclk, info->sensor2_mclk_scp);
		switch_csi_clk_to_scp(info->sensor2_csi_port, info);
		set_ap_regulator(info->dev, info->sensor2_regulator, info->sensor2_ap_rt5133, true);
		break;
	default:
		dev_info(info->dev, "sensor(%d) not valid, please check dts!\n",
			sensor_id);
	}
	ret = scp_debug_wake_release(DBG_WAKE_AOV);
	if (ret != 0) {
		dev_info(info->dev, "scp_debug_wake_release fail! ret(%d)\n", ret);
		ret = 0;
	}
	return ret;
}

int aov_resource_switch_to_ap(int32_t sensor_id, struct aov_ctrl_info *info)
{
	dev_info(info->dev, "sensor %d resource switch to ap\n", sensor_id);
	int ret = 0;

	ret = scp_debug_wake_request(DBG_WAKE_AOV);
	if (ret != 0)
		dev_info(info->dev, "scp_debug_wake_request fail! ret(%d)\n", ret);
	switch (sensor_id) {
	case 0:
		aov_select_state(STATE_CAM_0_SCL_AP, info);
		aov_select_state(STATE_CAM_0_SDA_AP, info);
		aov_set_parent(info->sensor0_mclk, info->sensor0_mclk_ap);
		switch_csi_clk_to_ap(info->sensor0_csi_port, info);
		set_ap_regulator(info->dev, info->sensor0_regulator, info->sensor0_ap_rt5133, false);
		break;
	case 1:
		aov_select_state(STATE_CAM_1_SCL_AP, info);
		aov_select_state(STATE_CAM_1_SDA_AP, info);
		aov_set_parent(info->sensor1_mclk, info->sensor1_mclk_ap);
		switch_csi_clk_to_ap(info->sensor1_csi_port, info);
		set_ap_regulator(info->dev, info->sensor1_regulator, info->sensor1_ap_rt5133, false);
		break;
	case 2:
		aov_select_state(STATE_CAM_2_SCL_AP, info);
		aov_select_state(STATE_CAM_2_SDA_AP, info);
		aov_set_parent(info->sensor2_mclk, info->sensor2_mclk_ap);
		switch_csi_clk_to_ap(info->sensor2_csi_port, info);
		set_ap_regulator(info->dev, info->sensor2_regulator, info->sensor2_ap_rt5133, false);
		break;
	default:
		dev_info(info->dev, "sensor(%d) not valid, please check dts!\n",
			sensor_id);
	}
	ret = scp_debug_wake_release(DBG_WAKE_AOV);
	if (ret != 0) {
		dev_info(info->dev, "scp_debug_wake_release fail! ret(%d)\n", ret);
		ret = 0;
	}
	return ret;
}
