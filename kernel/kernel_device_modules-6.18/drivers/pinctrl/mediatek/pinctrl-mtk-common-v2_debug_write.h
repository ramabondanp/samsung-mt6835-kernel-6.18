/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2026 MediaTek Inc.
 *
 * Author: Light Hsieh <light.hsieh@mediatek.com>
 *
 */

#include <dt-bindings/pinctrl/mt65xx.h>
#include <linux/gpio.h>
#include <linux/gpio/consumer.h>
#include <linux/seq_file.h>
#include "pinctrl-paris.h"
#include "pinctrl-mtk-common-v2_debug.h"

static int mtk_hw_set_value_wrap(struct mtk_pinctrl *hw, unsigned int gpio,
	int value, int field)
{
	const struct mtk_pin_desc *desc;

	if (gpio > hw->soc->npins)
		return -EINVAL;

	if (hw->soc->capability_flags & (FLAG_MT63XX | FLAG_MT66XX)) {
		if (field == PINCTRL_PIN_REG_MODE)
			mt63xx_pmx_set_ad_switch(hw, gpio, value);

		return mt63xx_hw_set_value(hw, gpio, field, value);
	}

	desc = (const struct mtk_pin_desc *)&hw->soc->pins[gpio];
	return mtk_hw_set_value(hw, desc, field, value);
}

#define mtk_pctrl_set_pinmux(hw, gpio, val)		\
	mtk_hw_set_value_wrap(hw, gpio, val, PINCTRL_PIN_REG_MODE)

/* MTK HW use 0 as input, 1 for output
 * This interface is for set direct register value,
 * so don't reverse
 */
#define mtk_pctrl_set_direction(hw, gpio, val)		\
	mtk_hw_set_value_wrap(hw, gpio, val, PINCTRL_PIN_REG_DIR)

#define mtk_pctrl_set_out(hw, gpio, val)		\
	mtk_hw_set_value_wrap(hw, gpio, val, PINCTRL_PIN_REG_DO)

#define mtk_pctrl_set_smt(hw, gpio, val)		\
	mtk_hw_set_value_wrap(hw, gpio, val, PINCTRL_PIN_REG_SMT)

#define mtk_pctrl_set_ies(hw, gpio, val)		\
	mtk_hw_set_value_wrap(hw, gpio, val, PINCTRL_PIN_REG_IES)

#define mtk_pctrl_set_drv(hw, gpio, val)		\
	mtk_hw_set_value_wrap(hw, gpio, val, PINCTRL_PIN_REG_DRV)

#define mtk_pctrl_set_pullen(hw, gpio, val)		\
	mtk_hw_set_value_wrap(hw, gpio, val, PINCTRL_PIN_REG_PULLEN)

#define mtk_pctrl_set_pullsel(hw, gpio, val)		\
	mtk_hw_set_value_wrap(hw, gpio, val, PINCTRL_PIN_REG_PULLSEL)

static ssize_t mtk_gpio_write(struct file *file, const char __user *ubuf,
	size_t count, loff_t *ppos)
{
	const struct mtk_pin_desc *desc;
	struct mtk_pinctrl *hw;
	int i, gpio, val, val2, vals[12];
	int pullup = 0, pullen = 0;
	char attrs[12], buf[64] = {0};
	int r1r0_en[4] = {MTK_PUPD_SET_R1R0_00, MTK_PUPD_SET_R1R0_01,
			  MTK_PUPD_SET_R1R0_10, MTK_PUPD_SET_R1R0_11};
	int mt63xx;

	hw = (struct mtk_pinctrl *)
		(((struct seq_file *)file->private_data)->private);

	if (!hw || !hw->soc) {
		pr_notice("[pinctrl]cannot find %s device\n",
			MTK_PINCTRL_DEV);
		return count;
	}

	if (hw->soc->capability_flags & (FLAG_MT63XX | FLAG_MT66XX))
		mt63xx = 1;
	else
		mt63xx = 0;

	if (count == 0)
		return -1;
	if (count > 63)
		count = 63;

	if (copy_from_user(buf, ubuf, count))
		return -1;

	if (!strncmp(buf, "mode", 4)
		&& (sscanf(buf+4, "%4d %3d", &gpio, &val) == 2)) {
		mtk_pctrl_set_pinmux(hw, gpio, val);
	} else if (!strncmp(buf, "dir", 3)
		&& (sscanf(buf+3, "%4d %2d", &gpio, &val) == 2)) {
		mtk_pctrl_set_direction(hw, gpio, val);
	} else if (!strncmp(buf, "out", 3)
		&& (sscanf(buf+3, "%4d %2d", &gpio, &val) == 2)) {
		mtk_pctrl_set_direction(hw, gpio, 1);
		mtk_pctrl_set_out(hw, gpio, val);
	} else if (!strncmp(buf, "pullen", 6)
		&& (sscanf(buf+6, "%4d %4d", &gpio, &val) == 2)) {
		if (gpio < 0 || gpio >= hw->soc->npins) {
			pr_notice("invalid pin number\n");
			goto out;
		}
		if (!mt63xx) {
			desc = (const struct mtk_pin_desc *)
				&hw->soc->pins[gpio];
			hw->soc->bias_get_combo(hw, desc, &pullup, &pullen);
			if (pullen < MTK_PUPD_SET_R1R0_00) {
				pullen = !!val;
				if (pullup == 2)
					pullup = 0;
			} else if (pullen >= MTK_PUPD_SET_R1R0_00 &&
				   pullen <= MTK_PUPD_SET_R1R0_11) {
				if (val < 0)
					val = 0;
				else if (val > 3)
					val = 3;
				pullen = r1r0_en[val];
			} else if (pullen >= MTK_PULL_SET_RSEL_000 &&
				   pullen <= MTK_PULL_SET_RSEL_MAX) {
				/* don't support to change rsel via pullen */
				pullen = !!val;
				if (pullup == 2)
					pullup = 0;
			} else {
				goto out;
			}
			hw->soc->bias_set_combo(hw, desc, pullup, pullen);
		} else
			mtk_pctrl_set_pullen(hw, gpio, !!val);
	} else if ((!strncmp(buf, "pullsel", 7))
		&& (sscanf(buf+7, "%4d %2d", &gpio, &val) == 2)) {
		if (gpio < 0 || gpio >= hw->soc->npins) {
			pr_notice("invalid pin number\n");
			goto out;
		}
		desc = (const struct mtk_pin_desc *)&hw->soc->pins[gpio];
		if (!mt63xx) {
			hw->soc->bias_get_combo(hw, desc, &pullup, &pullen);
			if (pullen == 0)
				pullen = 1;
			hw->soc->bias_set_combo(hw, desc, !!val, pullen);
		} else
			mtk_pctrl_set_pullsel(hw, gpio, !!val);
	} else if ((!strncmp(buf, "ies", 3))
		&& (sscanf(buf+3, "%4d %2d", &gpio, &val) == 2)) {
		mtk_pctrl_set_ies(hw, gpio, val);
	} else if ((!strncmp(buf, "smt", 3))
		&& (sscanf(buf+3, "%4d %2d", &gpio, &val) == 2)) {
		mtk_pctrl_set_smt(hw, gpio, val);
	} else if ((!strncmp(buf, "driving", 7))
		&& (sscanf(buf+7, "%4d %4d", &gpio, &val) == 2)) {
		if (hw->soc->drive_set) {
			if (gpio < 0 || gpio >= hw->soc->npins) {
				pr_notice("invalid pin number\n");
				goto out;
			}
			desc = (const struct mtk_pin_desc *)
				&hw->soc->pins[gpio];
			hw->soc->drive_set(hw, desc, val);
		} else
			mtk_pctrl_set_drv(hw, gpio, val);
	} else if ((!strncmp(buf, "r1r0", 4))
		&& (sscanf(buf+4, "%4d %2d %2d", &gpio, &val, &val2) == 3)) {
		if (gpio < 0 || gpio >= hw->soc->npins) {
			pr_notice("invalid pin number\n");
			goto out;
		}
		desc = (const struct mtk_pin_desc *)&hw->soc->pins[gpio];
		if (mt63xx) {
			pr_notice("[pinctrl] r1r0 not supported\n");
			goto out;
		}
		hw->soc->bias_get_combo(hw, desc, &pullup, &pullen);
		pullen = r1r0_en[(((!!val) << 1) + !!val2)];
		hw->soc->bias_set_combo(hw, desc, pullup, pullen);
	} else if ((!strncmp(buf, "rsel", 4))
		&& (sscanf(buf+4, "%4d %4d", &gpio, &val) == 2)) {
		if (gpio < 0 || gpio >= hw->soc->npins) {
			pr_notice("invalid pin number\n");
			goto out;
		}
		desc = (const struct mtk_pin_desc *)&hw->soc->pins[gpio];
		if (mt63xx) {
			pr_notice("[pinctrl] rsel not supported\n");
			goto out;
		}
		hw->soc->bias_get_combo(hw, desc, &pullup, &pullen);
		hw->soc->bias_set_combo(hw, desc, pullup,
			val + MTK_PULL_SET_RSEL_000);
	} else if (!strncmp(buf, "set", 3)) {
		if (!mt63xx) {
			val = sscanf(buf+3, "%4d %c%c%c%c%c%c%c%c%c%c %c%c",
				&gpio,
				&attrs[0], &attrs[1], &attrs[2], &attrs[3],
				&attrs[4], &attrs[5], &attrs[6], &attrs[7],
				&attrs[8], &attrs[9], &attrs[10], &attrs[11]);
			if (val < 11) {
				pr_notice("invalid input count %d\n", val);
				goto out;
			}
		} else {
			val = sscanf(buf+3, "%4d %c%c%c%c%c%c%c%c%c",
				&gpio,
				&attrs[0], &attrs[1], &attrs[2], &attrs[3],
				&attrs[4], &attrs[5], &attrs[6],
				&attrs[8], &attrs[9]);
			if (val < 10) {
				pr_notice("invalid input count %d\n", val);
				goto out;
			}
		}
		for (i = 0; i < ARRAY_SIZE(attrs); i++) {
			if ((attrs[i] >= '0') && (attrs[i] <= '9'))
				vals[i] = attrs[i] - '0';
			else
				vals[i] = 0;
		}
		if (gpio < 0 || gpio >= hw->soc->npins) {
			pr_notice("invalid pin number\n");
			goto out;
		}
		desc = (const struct mtk_pin_desc *)&hw->soc->pins[gpio];
		/* MODE */
		mtk_pctrl_set_pinmux(hw, gpio, vals[0]);
		/* DIR */
		mtk_pctrl_set_direction(hw, gpio, !!vals[1]);
		/* DOUT */
		if (vals[1])
			mtk_pctrl_set_out(hw, gpio, !!vals[2]);
		/* DRIVING */
		if (hw->soc->drive_set)
			hw->soc->drive_set(hw, desc, vals[4]*10 + vals[5]);
		else
			mtk_pctrl_set_drv(hw, gpio, vals[4]*10 + vals[5]);
		/* SMT */
		mtk_pctrl_set_smt(hw, gpio, vals[6]);
		/* IES */
		if (!mt63xx)
			mtk_pctrl_set_ies(hw, gpio, vals[7]);
		/* PULL */
		if (!mt63xx) {
			hw->soc->bias_get_combo(hw, desc, &pullup, &pullen);
			if ((pullen < MTK_PUPD_SET_R1R0_00)
			 || (pullen >= MTK_PULL_SET_RSEL_000 &&
			     pullen <= MTK_PULL_SET_RSEL_MAX)){
				hw->soc->bias_set_combo(hw, desc, !!vals[9],
					!!vals[8]);
			} else if (pullen >= MTK_PUPD_SET_R1R0_00 &&
				   pullen <= MTK_PUPD_SET_R1R0_11) {
				val = (((!!vals[10]) << 1) + !!vals[11]);
				pullen = r1r0_en[val];
				hw->soc->bias_set_combo(hw, desc, !!vals[9],
					pullen);
			}
		} else {
			mtk_pctrl_set_pullen(hw, gpio, !!vals[8]);
			mtk_pctrl_set_pullsel(hw, gpio, !!vals[9]);
		}
	}

out:
	return count;
}
