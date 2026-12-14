/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#ifndef MTK_AOV_CTRL_H
#define MTK_AOV_CTRL_H

#include <linux/clk.h>
#include <linux/device.h>
#include <linux/types.h>
#include <linux/pinctrl/consumer.h>
#include <linux/regulator/consumer.h>

enum {
	STATE_CAM_0_SCL_AP = 0,
	STATE_CAM_0_SCL_SCP,
	STATE_CAM_0_SDA_AP,
	STATE_CAM_0_SDA_SCP,
	STATE_CAM_1_SCL_AP,
	STATE_CAM_1_SCL_SCP,
	STATE_CAM_1_SDA_AP,
	STATE_CAM_1_SDA_SCP,
	STATE_CAM_2_SCL_AP,
	STATE_CAM_2_SCL_SCP,
	STATE_CAM_2_SDA_AP,
	STATE_CAM_2_SDA_SCP,
	AOV_STATE_MAXCNT
};

#define AOV_STATE_NAMES \
		"cam_0_scl_ap", \
		"cam_0_scl_scp", \
		"cam_0_sda_ap", \
		"cam_0_sda_scp", \
		"cam_1_scl_ap", \
		"cam_1_scl_scp", \
		"cam_1_sda_ap", \
		"cam_1_sda_scp", \
		"cam_2_scl_ap", \
		"cam_2_scl_scp", \
		"cam_2_sda_ap", \
		"cam_2_sda_scp"

enum {
	AOV_RT5133_BASE = 0,
	AOV_RT5133_LDO1,
	AOV_RT5133_LDO5,
	AOV_GPIO_BASE,
	AOV_AP_GPIO_MAXCNT
};

#define AOV_AP_REGULATOR_NAMES \
		"base", \
		"ldo1", \
		"ldo5", \
		"gpio-base"

struct aov_ctrl_info {
	struct device *dev;
	bool seninf_clk_rdy;
	uint32_t ap_csi_clk_id;
	uint32_t scp_csi_clk_id;
	uint32_t seninf0_csi_id;
	uint32_t seninf1_csi_id;
	uint32_t seninf2_csi_id;
	uint32_t seninf3_csi_id;
	uint32_t seninf4_csi_id;
	uint32_t seninf5_csi_id;
	struct clk **seninf_clk;
	uint32_t sensor0_csi_port;
	struct clk *sensor0_mclk;
	struct clk *sensor0_mclk_ap;
	struct clk *sensor0_mclk_scp;
	struct regulator *sensor0_regulator[AOV_AP_GPIO_MAXCNT];
	bool sensor0_ap_rt5133[AOV_AP_GPIO_MAXCNT];
	uint32_t sensor1_csi_port;
	struct clk *sensor1_mclk;
	struct clk *sensor1_mclk_ap;
	struct clk *sensor1_mclk_scp;
	struct regulator *sensor1_regulator[AOV_AP_GPIO_MAXCNT];
	bool sensor1_ap_rt5133[AOV_AP_GPIO_MAXCNT];
	uint32_t sensor2_csi_port;
	struct clk *sensor2_mclk;
	struct clk *sensor2_mclk_ap;
	struct clk *sensor2_mclk_scp;
	struct regulator *sensor2_regulator[AOV_AP_GPIO_MAXCNT];
	bool sensor2_ap_rt5133[AOV_AP_GPIO_MAXCNT];
	struct pinctrl *pinctrl;
	struct pinctrl_state *state[AOV_STATE_MAXCNT];
};

void aov_ctrl_init(struct device *dev, struct aov_ctrl_info *info);

int aov_resource_switch_to_scp(int32_t sensor_id, struct aov_ctrl_info *info);

int aov_resource_switch_to_ap(int32_t sensor_id, struct aov_ctrl_info *info);

#endif  // MTK_AOV_CTRL_H
