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
#include <linux/nvmem-consumer.h>

#include "mtk-aov-drv.h"
#include "mtk-aov-ulposc.h"
#include "mtk-aov-ulposc-hw.h"
#include "isp66/mtk-aov-osc3_scp_2_ctrl.h"
#include "mtk-aov-core.h"
#include "mtk-aov-regs.h"
#include "mtk-aov-log.h"

#include "scp_ipi_pin.h"
#include "scp_ramdisk.h"

#define ULPOSC_CALI_TARGET 26000 // unit: kHz
#define ULPOSC_RESULT_TARGET 26000 // unit: kHz
#define ULPOSC_CALI_ICO_CURRENT_BITS	(4)
#define ULPOSC_CALI_C_BANK_BITS	(8)
#define CALI_DIV_VAL	(512)
#define FM_CNT2FREQ(cnt)	(cnt * 26000 / CALI_DIV_VAL) // unit: kHz
#define FM_FREQ2CNT(freq)	(freq * CALI_DIV_VAL / 26000) // unit: kHz

static unsigned int ulposc_cali_config[ULPOSC_CALI_CONFIG_NUM] = {
	0x22AF7267, 0x00001A30, 0x0AE305E3
};
static unsigned int ulposc_cali_result[ULPOSC_CALI_CONFIG_NUM] = {
	0x00000000, 0x00000000, 0x00000000
};

static void aov_ulposc_init(struct mtk_aov *aov_dev)
{
	struct aov_ulposc_info *info = &(aov_dev->ulposc_info);
	int i = 0;

	info->ulposc_cali_target = ULPOSC_CALI_TARGET;
	info->ulposc_cali_result_target = ULPOSC_RESULT_TARGET;
	info->ulposc_cali_f0_bit = ULPOSC_CALI_ICO_CURRENT_BITS;
	info->ulposc_cali_f2_bit = ULPOSC_CALI_C_BANK_BITS;
	for (i = 0; i < ULPOSC_CALI_CONFIG_NUM; i++) {
		info->ulposc_cali_config_setting[i] = ulposc_cali_config[i];
		info->ulposc_cali_result[i] = ulposc_cali_result[i];
	}
}

static void aov_ulposc_enable(struct mtk_aov *aov_dev, bool en)
{
	struct aov_ulposc_info *info = &(aov_dev->ulposc_info);
	void *base = info->base;

	if (en) {
		AOV_BITS(base, OSC3_OSCPON_CON0, RG_OSC3_EN, true);
		udelay(90);
	} else
		AOV_BITS(base, OSC3_OSCPON_CON0, RG_OSC3_EN, false);

	dev_info(aov_dev->dev, "[%s] en(%d) OSC3_OSCPON_CON0 = 0x%08x", __func__,
		en, AOV_READ_REG(base, OSC3_OSCPON_CON0));
}

static int aov_ulposc_apply_efuse_data(struct mtk_aov *aov_dev)
{
	struct aov_ulposc_info *info = &(aov_dev->ulposc_info);
	void *base = info->base;
	unsigned int efuse[2];
#ifdef EFUSE_API
	struct nvmem_cell *cell;
	size_t len = 0;
	u32 *buf;
#endif

	memset(efuse, 0, sizeof(efuse));

#ifdef EFUSE_API
	cell = nvmem_cell_get(aov_dev->dev, "ocif_osc_set");
	if (IS_ERR(cell)) {
		dev_info(aov_dev->dev, "[%s] read efuse error cell %ld\n", __func__, PTR_ERR(cell));
		return PTR_ERR(cell);
	}
	buf = (u32 *)nvmem_cell_read(cell, &len);
	nvmem_cell_put(cell);
	if (IS_ERR(buf)) {
		dev_info(aov_dev->dev, "[%s] read efuse error buf %ld\n", __func__, PTR_ERR(buf));
		return PTR_ERR(buf);
	}
	memcpy(efuse, buf, sizeof(efuse));
	kfree(buf);
#else
	efuse[0] = AOV_READ_REG(base, OSC3_EFUSE_DATA_CON0);
	efuse[1] = AOV_READ_REG(base, OSC3_EFUSE_DATA_CON1);
#endif

	if (efuse[0] == 0 || efuse[1] == 0) {
		dev_info(aov_dev->dev, "[%s] No efuse data. Returned.\n", __func__);
		return -1;
	}

	AOV_BITS(base, OSC3_CON2, RG_OSC3_CON2_EFUSE, (efuse[0] >> 16) & 0xffff);
	AOV_BITS(base, OSC3_CON1, RG_OSC3_CON1_EFUSE, (efuse[1] >> 16) & 0xffff);
	// AOV_BITS(base, OSC3_CON0, RG_OSC3_CON0_EFUSE, efuse[1] & 0xffff);

	dev_info(aov_dev->dev, "[%s]: 0x%08x, 0x%08x", __func__,
		efuse[0],
		efuse[1]);

	return 0;
}

static int aov_ulposc_set_config(struct mtk_aov *aov_dev, int type)
{
	struct aov_ulposc_info *info = &(aov_dev->ulposc_info);
	void *base = info->base;

	switch (type) {
	case PRE_CONFIG:
		AOV_WRITE_REG(base, OSC3_CON0, info->ulposc_cali_config_setting[0]);
		AOV_WRITE_REG(base, OSC3_CON1, info->ulposc_cali_config_setting[1]);
		AOV_WRITE_REG(base, OSC3_CON2, info->ulposc_cali_config_setting[2]);
		aov_ulposc_apply_efuse_data(aov_dev);
		// AOV_BITS(base, OSC3_CON0, RG_OSC3_MOD, 0x3);
		udelay(10);
		break;
	case CALI_CONFIG:
		AOV_WRITE_REG(base, OSC3_CON0, info->ulposc_cali_result[0]);
		AOV_WRITE_REG(base, OSC3_CON1, info->ulposc_cali_result[1]);
		AOV_WRITE_REG(base, OSC3_CON2, info->ulposc_cali_result[2]);
		udelay(10);
		break;
	case INIT_CONFIG:
		/* OSC3 Clock Setting Sequence */
		AOV_WRITE_REG(base, OSC3_CLKMON_REG_CON3, 0x00000000);
		AOV_WRITE_REG(base, OSC3_CLKMON_REG_CON0, 0xFFFF1000);
		AOV_WRITE_REG(base, OSC3_CLKMON_REG_CON0, 0xFFFF9000);
		AOV_WRITE_REG(base, OSC3_CLKMON_REG_CON1, 0x01FF0000);
		AOV_WRITE_REG(base, OSC3_CLKMON_REG_CON2, 0x000000E5);
		/* OSC3 Initial Setting Sequence */
		AOV_WRITE_REG(base, OSC3_OSCPON_CON0, 0x91800081);
		AOV_WRITE_REG(base, OSC3_OSCPON_CON0, 0x71800081);
		AOV_WRITE_REG(base, OSC3_MODE_CON0, 0x00000001);
		AOV_WRITE_REG(base, OSC3_MODE_CON0, 0x00000111);
		AOV_WRITE_REG(base, OSC3_OSCPON_CON0, 0xF1800081);
		break;
	default:
		break;
	};

	return 0;
}

static void aov_ulposc_set_cali_mode(struct mtk_aov *aov_dev, int type)
{
	struct aov_ulposc_info *info = &(aov_dev->ulposc_info);
	void *base = info->base;

	switch (type) {
	case KV_SLOPE_MODE:
	case ICO_CURRENT_MODE:
		AOV_BITS(base, OSC3_CON0, RG_OSC3_K, 1);
		break;
	case C_BANK_MODE:
		AOV_BITS(base, OSC3_CON0, RG_OSC3_K, 0);
		break;
	default:
		break;
	};
}

static void aov_ulposc_set_cali_kv_slope_value(struct mtk_aov *aov_dev, int value)
{
	struct aov_ulposc_info *info = &(aov_dev->ulposc_info);
	void *base = info->base;

	AOV_BITS(base, OSC3_CON2, RG_OSC3_VCO_K_SLOPE, value);
	dev_info(aov_dev->dev, "[%s] factor(%d)\n", __func__, value);
}

static void aov_ulposc_set_cali_ico_current_value(struct mtk_aov *aov_dev, int value)
{
	struct aov_ulposc_info *info = &(aov_dev->ulposc_info);
	void *base = info->base;

	AOV_BITS(base, OSC3_CON2, RG_OSC3_VCO_ICO_CURRENT, value);
	dev_info(aov_dev->dev, "[%s] factor(%d)\n", __func__, value);
}

static void aov_ulposc_set_cali_factor2_value(struct mtk_aov *aov_dev, int value)
{
	struct aov_ulposc_info *info = &(aov_dev->ulposc_info);
	void *base = info->base;

	AOV_BITS(base, OSC3_CON0, RG_OSC3_CALI, value);
	dev_info(aov_dev->dev, "[%s] factor(%d)\n", __func__, value);
}

static int aov_ulposc_get_fmeter_result(struct mtk_aov *aov_dev, int type)
{
	struct aov_ulposc_info *info = &(aov_dev->ulposc_info);
	void *base = info->base;
	unsigned int freq = 0;

	switch (type) {
	case CALI_FMETER:
	case RESULT_FMETER:
		AOV_WRITE_REG(base, OSC3_CLKMON_REG_CON0, 0xFFFF9010);
		udelay(45);
		freq = FM_CNT2FREQ(AOV_READ_BITS(base, OSC3_CLKMON_REG_CON1, CAL_CNT));
		AOV_WRITE_REG(base, OSC3_CLKMON_REG_CON0, 0xFFFF9000);
		if (freq == 0) {
			/* freq is not expected to be 0 */
			pr_notice("[%s]: freq %d, pls check CCF configs\n", __func__, freq);
		} else {
			dev_info(aov_dev->dev, "[%s] %dkHz\n", __func__, freq);
		}
		break;
	default:
		dev_info(aov_dev->dev, "[%s] no support fmeter type:%d\n", __func__, type);
		break;
	};

	return freq;
}

static void aov_ulposc_set_cali_result(struct mtk_aov *aov_dev)
{
	struct aov_ulposc_info *info = &(aov_dev->ulposc_info);
	void *base = info->base;

	// AOV_BITS(base, OSC3_CON0, RG_OSC3_MOD, 0x3);
	info->ulposc_cali_result[0] = AOV_READ_REG(base, OSC3_CON0);
	info->ulposc_cali_result[1] = AOV_READ_REG(base, OSC3_CON1);
	info->ulposc_cali_result[2] = AOV_READ_REG(base, OSC3_CON2);

	dev_info(aov_dev->dev, "[%s] 0x%08x, 0x%08x, 0x%08x", __func__,
		info->ulposc_cali_result[0],
		info->ulposc_cali_result[1],
		info->ulposc_cali_result[2]);
}

static int aov_ulposc_scp_awake_ops(struct mtk_aov *aov_dev, int value)
{
	int ret = 0;
	int timeout = 10; /* max wait 1s */

	while (timeout) {
		if (value) {
			ret = scp_debug_wake_request(DBG_WAKE_AOV);
			if (!ret) {
				dev_info(aov_dev->dev, "[%s] scp_debug_wake_request\n", __func__);
				break;
			}
			dev_info(aov_dev->dev,
				"[%s] scp_debug_wake_request ret(%d) retry(%d)\n",
				__func__, ret, timeout);
		} else {
			ret = scp_debug_wake_release(DBG_WAKE_AOV);
			if (!ret) {
				dev_info(aov_dev->dev, "[%s] scp_debug_wake_release\n", __func__);
				break;
			}
			dev_info(aov_dev->dev,
				"[%s] scp_debug_wake_release ret(%d) retry(%d)\n",
				__func__, ret, timeout);
		}
		// error retry here
		mdelay(100);
		timeout--;
	}

	if (ret) {
		// error handle here
		if (value) {
			dev_info(aov_dev->dev, "[%s] scp_debug_wake_request ret(%d)\n", __func__, ret);
			// WRAP_AEE_EXCEPTION("scp_debug_wake_request", "Err");
		} else {
			dev_info(aov_dev->dev, "[%s] scp_debug_wake_release ret(%d)\n", __func__, ret);
			// WRAP_AEE_EXCEPTION("scp_debug_wake_release", "Err");
		}
	}

	return ret;
}

struct mtk_aov_ulposc_ops ulposc_isp66 = {
	._init = aov_ulposc_init,
	._set_config = aov_ulposc_set_config,
	._set_cali_mode = aov_ulposc_set_cali_mode,
	._set_cali_kv_slope_value = aov_ulposc_set_cali_kv_slope_value,
	._set_cali_ico_current_value = aov_ulposc_set_cali_ico_current_value,
	._set_cali_factor2_value = aov_ulposc_set_cali_factor2_value,
	._get_fmeter_result = aov_ulposc_get_fmeter_result,
	._set_cali_result = aov_ulposc_set_cali_result,
	._scp_awake_ops = aov_ulposc_scp_awake_ops,
	._enable = aov_ulposc_enable,
};
