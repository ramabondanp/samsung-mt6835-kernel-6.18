// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2021 MediaTek Inc.
 *
 * Author: Light Hsieh <light.hsieh@mediatek.com>
 *
 */

#include <linux/module.h>

#include <dt-bindings/pinctrl/mt65xx.h>
#include <linux/gpio.h>
#include <linux/gpio/consumer.h>
#include <../../gpio/gpiolib.h>
#include <linux/delay.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include "pinctrl-paris.h"
#include "pinctrl-mtk-common-v2_debug.h"

//#define ENABLE_DBG_WRITE
#ifdef ENABLE_DBG_WRITE
#include "pinctrl-mtk-common-v2_debug_write.h"
#endif

#define PULL_DELAY 50 /* in ms */
#define FUN_3STATE "gpio_get_value_tristate"

/*
 * At the end we want all GPIOs to be dynamically allocated from 0.
 * However, some legacy drivers still perform fixed allocation.
 * Until they are all fixed, leave 0-512 space for them.
 */
#define GPIO_DYNAMIC_BASE	512
/*
 * Define the maximum of the possible GPIO in the global numberspace.
 * While the GPIO base and numbers are positive, we limit it with signed
 * maximum as a lot of code is using negative values for special cases.
 */
#define GPIO_DYNAMIC_MAX	INT_MAX

static const char *pinctrl_paris_modname = MTK_PINCTRL_DEV;

static struct mtk_pinctrl *g_hw;

static void mtk_gpio_find_mtk_pinctrl_dev(void)
{
	unsigned int pin = GPIO_DYNAMIC_BASE;
	struct gpio_desc *gdesc;
	struct mtk_pinctrl *hw;

	do {
		gdesc = gpio_to_desc(pin);

		if (!gdesc)
			break;

		pin += gdesc->gdev->chip->ngpio;

		if (!strncmp(pinctrl_paris_modname,
				gdesc->gdev->chip->label,
				strlen(pinctrl_paris_modname))) {
			hw = gpiochip_get_data(gdesc->gdev->chip);
			if (!hw || !hw->dev || !hw->dev->parent)
				continue;

			if (!strcmp(hw->dev->parent->kobj.name, "soc") ||
			    !strcmp(hw->dev->parent->kobj.name, "platform")) {
				if (hw->soc->bias_get_combo &&
				    hw->soc->bias_set_combo) {
					g_hw = hw;
					return;
				}
			}
		}

	} while (gdesc);

	pr_notice("[pinctrl]cannot find %s gpiochip\n", pinctrl_paris_modname);
}

int gpio_get_tristate_input(unsigned int pin)
{
	struct mtk_pinctrl *hw = NULL;
	const struct mtk_pin_desc *desc;
	int val, val_up, val_down, ret, pullup, pullen, pull_type;

	if (!g_hw)
		mtk_gpio_find_mtk_pinctrl_dev();
	if (!g_hw)
		return  -ENOTSUPP;
	hw = g_hw;

	if (!hw->soc) {
		pr_notice("invalid gpio chip\n");
		return -EINVAL;
	}

	if ((pin < hw->chip.base) || (pin - hw->chip.base >= hw->soc->npins)) {
		pr_notice(FUN_3STATE ": invalid pin number: %u , "
			"valid range: %u ~ %u\n",
			pin, hw->chip.base, hw->chip.base + hw->soc->npins - 1);
		return -EINVAL;
	}

	desc = (const struct mtk_pin_desc *)&hw->soc->pins[pin - hw->chip.base];

	ret = mtk_hw_get_value(hw, desc, PINCTRL_PIN_REG_MODE, &val);
	if (ret)
		return ret;
	if (val != 0) {
		pr_notice(FUN_3STATE ":GPIO%d in mode %d, not GPIO mode\n",
			pin, val);
		return -EINVAL;
	}

	ret = hw->soc->bias_get_combo(hw, desc, &pullup, &pullen);
	if (ret)
		return ret;
	if (pullen == 0 ||  pullen == MTK_PUPD_SET_R1R0_00) {
		pr_notice(FUN_3STATE ":GPIO%d not pullen, skip floating test\n",
			pin);
		return gpio_get_value(pin);
	}
	if ((pullen > MTK_PUPD_SET_R1R0_00) && (pullen <= MTK_PUPD_SET_R1R0_11))
		pull_type = 1;
	else
		pull_type = 0;

	/* set pullsel as pull-up and get input value */
	pr_notice(FUN_3STATE ":pull up GPIO%d\n", pin);
	ret = hw->soc->bias_set_combo(hw, desc, 1,
		(pull_type ? MTK_PUPD_SET_R1R0_11 : MTK_ENABLE));
	if (ret)
		goto out;
	mdelay(PULL_DELAY);
	val_up = gpio_get_value(pin);
	pr_notice(FUN_3STATE ":GPIO%d input %d\n", pin, val_up);

	/* set pullsel as pull-down and get input value */
	pr_notice(FUN_3STATE ":pull down GPIO%d\n", pin);
	ret = hw->soc->bias_set_combo(hw, desc, 0,
		(pull_type ? MTK_PUPD_SET_R1R0_11 : MTK_ENABLE));
	if (ret)
		goto out;
	mdelay(PULL_DELAY);
	val_down = gpio_get_value(pin);
	pr_notice(FUN_3STATE ":GPIO%d input %d\n", pin, val_down);

	if (val_up && val_down)
		ret = 1;
	else if (!val_up && !val_down)
		ret = 0;
	else if (val_up && !val_down)
		ret = 2;
	else {
		pr_notice(FUN_3STATE ":GPIO%d pull HW is abnormal\n", pin);
		ret = -EINVAL;
	}

out:
	/* restore pullsel */
	hw->soc->bias_set_combo(hw, desc, pullup, pullen);

	return ret;
}

void gpio_dump_regs_range(int start, int end)
{
	struct gpio_chip *chip = NULL;
	struct mtk_pinctrl *hw;
	char buf[96];
	int i;

	if (!g_hw)
		mtk_gpio_find_mtk_pinctrl_dev();
	if (!g_hw)
		return;

	hw = g_hw;
	chip = &hw->chip;

	if (start < 0) {
		start = 0;
		end = chip->ngpio - 1;
	}
	if (end < 0)
		end = chip->ngpio - 1;
	if (end > chip->ngpio - 1)
		end = chip->ngpio - 1;

	pr_notice("PIN: (MODE)(DIR)(DOUT)(DIN)(DRIVE)(SMT)(IES)(PULL_EN)(PULL_SEL)(R1 R0)\n");

	for (i = start; i <= end; i++) {
		(void)mtk_pctrl_show_one_pin(hw, i, buf, 96);
		pr_notice("%s\n", buf);
	}
}
EXPORT_SYMBOL_GPL(gpio_dump_regs_range);

void gpio_dump_regs(void)
{
	gpio_dump_regs_range(-1, -1);
}
EXPORT_SYMBOL_GPL(gpio_dump_regs);

#define PIN_DBG_BUF_SZ 96
static int mtk_gpio_proc_show(struct seq_file *file, void *v)
{
	struct mtk_pinctrl *hw = (struct mtk_pinctrl *)file->private;
	struct gpio_chip *chip;
	unsigned int i = 0, start;
	int mt63xx;

	if (!hw) {
		pr_debug("[pinctrl] Err: NULL pointer!\n");
		return 0;
	}

	if (hw->soc->capability_flags & (FLAG_MT63XX | FLAG_MT66XX))
		mt63xx = 1;
	else
		mt63xx = 0;

	chip = &hw->chip;

	seq_printf(file, "pins base: %d\n", chip->base);
	if (!mt63xx)
		seq_puts(file, "PIN: (MODE)(DIR)(DOUT)(DIN)(DRIVE)(SMT)(IES)(PULL_EN)(PULL_SEL)(R1 R0)\n");
	else
		seq_puts(file, "PIN: (MODE)(DIR)(DOUT)(DIN)(DRIVE)(SMT)(PULL_EN)(PULL_SEL)(SR)\n");

	if (hw->soc->capability_flags & FLAG_GPIO_START_IDX_1)
		start = 1;
	else
		start = 0;
	for (i = start; i < chip->ngpio; i++) {
		if (!mt63xx && mtk_is_virt_gpio(hw, i))
			continue;
		hw->pctrl->desc->pctlops->pin_dbg_show(hw->pctrl, file, i);
		seq_puts(file, "\n");
	}

	return 0;
}

static int mtk_gpio_open(struct inode *inode, struct file *file)
{
	return single_open(file, mtk_gpio_proc_show, pde_data(inode));
}

static const struct proc_ops mtk_gpio_fops = {
	.proc_open		= mtk_gpio_open,
	.proc_read		= seq_read,
	.proc_lseek		= seq_lseek,
	.proc_release		= seq_release,
#ifdef ENABLE_DBG_WRITE
	.proc_write		= mtk_gpio_write,
#endif
};

static struct proc_dir_entry *mtk_gpio_debug_root;

static int mtk_gpio_init_procfs(void)
{
	struct proc_dir_entry *proc_entry = NULL;
	struct mtk_pinctrl *hw = NULL;
	struct gpio_desc *gdesc;
	unsigned int pin = GPIO_DYNAMIC_BASE;
	kuid_t uid;
	kgid_t gid;

	uid = make_kuid(&init_user_ns, 0);
	gid = make_kgid(&init_user_ns, 1001);

	mtk_gpio_debug_root = proc_mkdir("mtk_gpio", NULL);
	if (!mtk_gpio_debug_root) {
		pr_notice("[pinctrl]error create mtk_gpio\n");
		return -1;
	}

	do {
		gdesc = gpio_to_desc(pin);

		if (gdesc && !strncmp(pinctrl_paris_modname,
				gdesc->gdev->chip->label,
				strlen(pinctrl_paris_modname))) {
			hw = gpiochip_get_data(gdesc->gdev->chip);
			if (!hw || !hw->soc || !hw->dev) {
				pr_notice("invalid gpio chip\n");
				return -EINVAL;
			}

			if (!strcmp(hw->dev->parent->kobj.name, "soc") ||
			    !strcmp(hw->dev->parent->kobj.name, "platform")) {
				if (hw->soc->bias_get_combo &&
				    hw->soc->bias_set_combo) {
					proc_entry = proc_create_data("soc.pinctrl",
						S_IFREG | 0444, mtk_gpio_debug_root,
						&mtk_gpio_fops, hw);
				}
			} else
				proc_entry = proc_create_data(hw->dev->kobj.name,
					S_IFREG | 0444, mtk_gpio_debug_root,
					&mtk_gpio_fops, hw);

			if (proc_entry)
				proc_set_user(proc_entry, uid, gid);
		}

		if (gdesc)
			pin += gdesc->gdev->chip->ngpio;

	} while (gdesc);

	return 0;
}

static int pinctrl_mtk_v2_dbg_probe(struct platform_device *pdev)
{
	return mtk_gpio_init_procfs();
}

static const struct of_device_id pinctrl_mtk_v2_dbg_of_match[] = {
	{ .compatible = "mediatek,pinctrl-dbg-v2", },
	{ }
};

static struct platform_driver pinctrl_mtk_v2_dbg_driver = {
	.driver = {
		.name = "pinctrl-mtk-v2-dbg",
		.of_match_table = pinctrl_mtk_v2_dbg_of_match,
	},
	.probe = pinctrl_mtk_v2_dbg_probe,
};

static int __init pinctrl_mtk_debug_v2_init(void)
{
	return platform_driver_register(&pinctrl_mtk_v2_dbg_driver);
}

static void __exit pinctrl_mtk_debug_v2_exit(void)
{
	if (mtk_gpio_debug_root)
		remove_proc_subtree("mtk_gpio", NULL);
}

late_initcall(pinctrl_mtk_debug_v2_init);
module_exit(pinctrl_mtk_debug_v2_exit);

MODULE_LICENSE("GPL v2");
MODULE_DESCRIPTION("MediaTek Pinctrl DEBUG Driver");
