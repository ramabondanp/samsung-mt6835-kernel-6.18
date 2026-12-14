/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#ifndef MTK_AOV_ULPOSC_H
#define MTK_AOV_ULPOSC_H

#include <linux/regmap.h>

#define KHZ_TO_MHZ(freq)	(freq / 1000)
#define ULPOSC_CALI_MIS_RATE	(2)
#define ULPOSC_CALI_MIS_RATE_TEMP_VAR	(4)
#define ULPOSC_CALI_CONFIG_NUM 3 // CON0/CON1/CON2
#define ULPOSC_CALI_KV_SLOPE_ROUND	(5)

enum ULPOSC_CONFIG_TYPE {
	PRE_CONFIG = 0,
	CALI_CONFIG = 1,
	INIT_CONFIG = 2,
	ULPOSC_CONFIG_MAX,
};

enum ULPOSC_FMETER_TYPE {
	CALI_FMETER = 0,
	RESULT_FMETER = 1,
	ULPOSC_FMETER_MAX,
};

enum ULPOSC_CALI_TYPE {
	KV_SLOPE_MODE = 0,
	ICO_CURRENT_MODE = 1,
	C_BANK_MODE = 2,
	ULPOSC_CALI_MAX,
};

struct aov_ulposc_info {
	bool ulposc_support;
	bool ulposc_cali_done;
	unsigned int ulposc_cali_config_setting[ULPOSC_CALI_CONFIG_NUM];
	unsigned int ulposc_cali_result[ULPOSC_CALI_CONFIG_NUM];
	unsigned int ulposc_cali_target;
	unsigned int ulposc_cali_result_target;
	unsigned int ulposc_cali_f0_bit;
	unsigned int ulposc_cali_f1_bit;
	unsigned int ulposc_cali_f2_bit;
	unsigned int ulposc_cali_fmeter_id;
	unsigned int ulposc_result_fmeter_id;
	void __iomem *base;
	const char *ver;
};

int aov_ulposc_cali(struct mtk_aov *aov_dev);
void aov_ulposc_dts_init(struct mtk_aov *aov_dev);
int aov_ulposc_check_cali_result(struct mtk_aov *aov_dev);
int aov_ulposc_turn_on_off(struct mtk_aov *aov_dev, bool turnon);
#endif /* MTK_AOV_ULPOSC_H */
