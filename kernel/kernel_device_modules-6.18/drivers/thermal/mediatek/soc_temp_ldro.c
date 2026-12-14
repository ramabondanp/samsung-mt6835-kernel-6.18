// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#include <linux/delay.h>
#include <linux/arm-smccc.h>
#include <linux/soc/mediatek/mtk_sip_svc.h>
#include <linux/of_irq.h>
#include <linux/interrupt.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/nvmem-consumer.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_device.h>
#include <linux/platform_device.h>
#include <linux/slab.h>
#include <linux/io.h>
#include <linux/thermal.h>
#include <linux/reset.h>
#include <linux/clk.h>
#include <linux/bits.h>
#include <linux/string.h>
#include <linux/iopoll.h>
#include "soc_temp_ldro.h"
#include "thermal_interface.h"
#include "thermal_core.h"
#include <linux/math64.h>

// TODO: porting effort
#define DTS_ADDR (14)

//#define SW_VERSION_A0		0x0000
#define SW_VERSION_B0		0x0001

static void __iomem *reboot_status, *brisket_addr[REBOOT_REG_USED_BIT];
static struct tag_chipid *chip_id;

static int ldro_get_chipid(void);
static int ldro_get_chipid(void)
{
	struct device_node *node;
	int len;

	/* chip-id already found */
	if (!chip_id) {
		node = of_find_node_by_path("/chosen");
		if (!node)
			node = of_find_node_by_path("/chosen@0");

		if (node) {
			chip_id = (struct tag_chipid *)of_get_property(node,
									"atag,chipid",
									&len);
			if (!chip_id) {
				pr_notice("[%s] could not found atag,chipid in chosen\n", __func__);
				return -ENODEV;
			}
		} else {
			pr_notice("[%s] chosen node not found in device tree\n", __func__);
			return -ENODEV;
		}
		pr_info("[%s] current sw version: %u\n", __func__, chip_id->sw_ver);
	} else {
		pr_info("[%s] saved sw version: %u\n", __func__, chip_id->sw_ver);
	}

	return chip_id->sw_ver;
}

static int of_update_ldro_data(struct ldro_data *ldro_data,
	struct platform_device *pdev)
{
	struct device *dev = ldro_data->dev;
	struct power_domain *domain;
	struct resource *res;
	//struct platform_ops *ops = &ldro_data->ops;
	unsigned int i;
	//int ret;
	int irq;

	domain = devm_kcalloc(dev, ldro_data->num_domain, sizeof(*domain),
			GFP_KERNEL);
	if (!domain)
		return -ENOMEM;

	// Get reboot status address
	for(i = 0; i < DTS_ADDR; i++) {
		res = platform_get_resource(pdev, IORESOURCE_MEM, i);
		if (!res) {
			// Check service FAIL !, Cosimo suggested using pr_info
			dev_err(dev, "Error: No IO resource, index %d\n", i);
			return -ENXIO;
		}

		if (i < DTS_ADDR-1) { // Brisket address
			brisket_addr[i] = devm_ioremap_resource(dev, res);
			if (IS_ERR(brisket_addr[i])) {
				// Check service FAIL !, Cosimo suggested using pr_info
				dev_err(dev, "Error: Failed to remap io, index %d\n", i);
				return PTR_ERR(brisket_addr[i]);
			}
		} else { // LDRO_THERMAL_REBOOT
			reboot_status = devm_ioremap_resource(dev, res);
			if (IS_ERR(reboot_status)) {
				// Check service FAIL !, Cosimo suggested using pr_info
				dev_err(dev, "Error: Failed to remap io, index %d\n", i);
				return PTR_ERR(reboot_status);
			}
		}
	}

	for (i = 0; i < ldro_data->num_domain; i++) {
		/* Get interrupt number */
		irq = platform_get_irq(pdev, i);
		if (irq < 0) {
			dev_err(dev, "Error: No IRQ resource at index %d\n", i);
			return -ENOENT;
		}
		dev_info(dev, "domain[%d] irq_num=%d\n", i, irq);
		domain[i].irq_num = irq;
	}

	ldro_data->domain = domain;
	return 0;
}

static int temperature_maker(int alive, struct ldro_data *ldro_data, int temp_temp)
{
	int temp, mask, bit_offset;

	if(alive != 1)
		return 777;
	mask = ldro_data->TmOutTemp_mask;
	bit_offset = ldro_data->TmOutTemp_bit_offset;
	temp = (temp_temp&mask)>>bit_offset;
	return temp;

}

static irqreturn_t irq_handler_ldro(int irq, void *dev_id)
{
	struct ldro_data *ldro_data = (struct ldro_data *) dev_id;
	struct device *dev = ldro_data->dev;
	static bool log_done;
	unsigned int reboot_capture = 0, reboot_ldro;
	int add_offset, bit_offset, mask, ldro_idx, cpu_idx=0;
	int log_capture = 0, log_ldro, clz, tso = 0, reboot_temp_sel, log_sel = 0;
	int sram_225 = 0; // reboot core
	int sram_226 = 0; // capture, tso
	int sram_227 = 0; // reboot sensor temp, around sensor temp, arount sensor temp
	int valid = 0, alive = 0;
	int temp_temp, temp[3] = {777, 777, 777};
	int (*surrounding)[3];


	if(log_done == 0) {
		log_done = 1;
		reboot_ldro = readl(reboot_status);
		log_ldro = reboot_ldro;

		while(reboot_ldro!= 0) {
			clz = 31-__builtin_clz(reboot_ldro);
			reboot_ldro &= (~(1<<clz)); // clean parsing bit
			if (clz >= 0 && clz < REBOOT_REG_USED_BIT ) { // for coverity check
				add_offset = ldro_data->CttRebootTempSel_offset;
				bit_offset = ldro_data->CttRebootTempSel_bit_offset;
				reboot_temp_sel = readl(brisket_addr[clz]+add_offset);
				reboot_temp_sel >>= bit_offset;

				add_offset = ldro_data->CttTargetScaleOut_offset;
				bit_offset = ldro_data->CttTargetScaleOut_bit_offset;
				tso = (readl(brisket_addr[clz]+add_offset)>>bit_offset);

				add_offset = ldro_data->CttRebootTempCapture_offset;
				reboot_capture = readl(brisket_addr[clz]+add_offset);

				if (ldro_data->log_type == 0) {
					log_sel = log_sel * 100 + reboot_temp_sel;
					// format encoding 3-digit num and void overflow
					if(reboot_capture >= 199)
						reboot_capture = 199;
					if(tso >= 99 )
						tso = 99;
					if(cpu_idx == 0) // for coverity check
						log_capture = reboot_capture*100 + tso;
					else
						log_capture = log_capture*1000*100 + reboot_capture*100 + tso;
					cpu_idx++;
					if(cpu_idx == 2) // most 2 reboot cpu info
						break;
					continue;
				}
				// else log_type 1
				if(chip_id != NULL && chip_id->sw_ver == SW_VERSION_B0)
					surrounding = ldro_data->surrounding_b0;
				else
					surrounding = ldro_data->surrounding;
				if(clz == 3 || clz == 4 || clz == 5) {
					if(reboot_temp_sel == 0x1C) {
						// A0 blind phone 0->12 (under SRAM)
						// B1 sensor change log 0->12
						surrounding[clz][0] = 12;
						surrounding[clz][1] = 4;
						surrounding[clz][2] = 8;
					} else if(reboot_temp_sel == 0x14) {
						// B1 sensor change log 12->4
						surrounding[clz][0] = 4;
						surrounding[clz][1] = 12;
						surrounding[clz][2] = 8;
					}
				}

				add_offset = ldro_data->TmTempValid_offset;
				mask = ldro_data->TmTempValid_mask;
				valid = (readl(brisket_addr[clz]+add_offset)&mask);
				if(valid == 1) {
					for(ldro_idx = 0; ldro_idx < 3; ldro_idx++) {
						add_offset = ldro_data->TmOutSel_offset;
						bit_offset = ldro_data->TmOutSel_bit_offset;
						writel(surrounding[clz][ldro_idx]<<bit_offset,
							(void __iomem *)(brisket_addr[clz]+add_offset));
						add_offset = ldro_data->TmOut_offset;
						bit_offset = ldro_data->TmOutAlive_bit_offset;
						temp_temp = readl(brisket_addr[clz]+add_offset);
						alive = (temp_temp>>bit_offset)&0x1;

						// fix coverity: ERROR: DEEP_INDENTATION
						temp[ldro_idx] = temperature_maker(alive, ldro_data, temp_temp);
					}
				}
				sram_225 = log_ldro * 100 + reboot_temp_sel;
				sram_226 = reboot_capture*100+tso;
				sram_227 = ((temp[0])*1000+temp[1])*1000+temp[2];
				writel(sram_225, (void __iomem *)(thermal_csram_base + 0x380));
				writel(sram_226, (void __iomem *)(thermal_csram_base + 0x384));
				writel(sram_227, (void __iomem *)(thermal_csram_base + 0x388));
				dev_err(dev, "Error: LDRO Reboot status %d\n", log_ldro);
				dev_err(dev, "Error: LDRO Reboot Temp selection 0x%x\n",reboot_temp_sel);
				dev_err(dev, "Error: capture %d, TSO %d\n", reboot_capture, tso);
				dev_err(dev, "Error: LDRO reboot sensor %d: %d\n", surrounding[clz][0], temp[0]);
				dev_err(dev, "Error: LDRO surrounding sensor %d: %d\n", surrounding[clz][1], temp[1]);
				dev_err(dev, "Error: LDRO surrounding sensor %d: %d\n", surrounding[clz][2], temp[2]);
				break;
			}
		}

		if (ldro_data->log_type == 0) {
			sram_225 = log_ldro;
			sram_226 = log_capture;
			sram_227 = log_sel;
			writel(sram_225, (void __iomem *)(thermal_csram_base + 0x380));
			writel(sram_226, (void __iomem *)(thermal_csram_base + 0x384));
			writel(sram_227, (void __iomem *)(thermal_csram_base + 0x388));
			dev_err(dev, "Error: LDRO Reboot status %d\n", log_ldro);
			dev_err(dev, "Error: LDRO Reboot Temp selection %d\n", log_sel);
			dev_err(dev, "Error: LDRO Reboot capture/TSO %d\n", log_capture);
		}
	}
	return IRQ_HANDLED;
}

static int ldro_register_irq_handler(struct ldro_data *ldro_data)
{
	struct device *dev = ldro_data->dev;
	int i;
	int ret;

	for (i = 0; i < ldro_data->num_domain; i++) {
		ret = devm_request_irq(dev, ldro_data->domain[i].irq_num,
				irq_handler_ldro, IRQF_TRIGGER_HIGH, "mtk_ldro", ldro_data);
		dev_info(dev, "Register LDRO ISR %d\n", ldro_data->domain[i].irq_num);
	}

	return 0;
}

static int ldro_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct ldro_data *ldro_data;
	int ret;

	ldro_data = (struct ldro_data *) of_device_get_match_data(dev);
	if (!ldro_data)	{
		dev_err(dev, "Error: Failed to get ldro platform data\n");
		return -ENODATA;
	}

	ldro_data->dev = &pdev->dev;

	//check_runtime_log_from_dts(lvts_data, pdev);

	ret = of_update_ldro_data(ldro_data, pdev);
	if (ret)
		return ret;

	platform_set_drvdata(pdev, ldro_data);

	chip_id = NULL;
	if (ldro_data->mcu_sensor_id_remap)
		ldro_get_chipid();

	ret = ldro_register_irq_handler(ldro_data);
	if (ret)
		return ret;

	//mutex_init(&ldro_data->sen_data_lock);

	//ret = lvts_register_thermal_zones(lvts_data);
	//if (ret)
	//	return ret;

	return 0;
}

static void ldro_remove(struct platform_device *pdev)
{
}

static int ldro_suspend_noirq(struct device *dev)
{
	dev_info(dev, "[Thermal/LDRO]%s\n", __func__);

	return 0;
}

static int ldro_resume_noirq(struct device *dev)
{
	dev_info(dev, "[Thermal/LDRO]%s\n", __func__);

	return 0;
}

/*==================================================
 * LDRO MT6995
 *==================================================
 */
enum mt6996_ldro_domain {
	MT6995_MCU_DOMAIN,
	MT6995_NUM_DOMAIN
};
static struct ldro_data mt6995_ldro_data = {
	.num_domain = MT6995_NUM_DOMAIN,
	.mcu_sensor_id_remap = true,
	.log_type = 1,
	.surrounding = {
		{7,5,8}, {7,5,8}, {7,5,8},
		{0,8,4}, {0,8,4}, {1,0,8},
		{9,7,15}, {9,7,15},
		{0,0,0}, {0,0,0}, // LDRO_THERMAL_REBOOT reg bit 8/9 are reserved
		{7,6,13}, {13,5,15}, {13,5,15}},
	.surrounding_b0 = {
		{7,5,8}, {7,5,8}, {7,5,8},
		{0,8,4}, {0,8,4}, {0,8,4},
		{9,7,15}, {9,7,15},
		{0,0,0}, {0,0,0}, // LDRO_THERMAL_REBOOT reg bit 8/9 are reserved
		{7,4,5}, {13,5,15}, {13,5,15}},
	//.brisket_ver = 70,
	.CttRebootTempCapture_offset = 0x16c,
	.CttTargetScaleOut_offset = 0x168,
	.CttTargetScaleOut_bit_offset = 18,
	.TmOutSel_offset = 0x178,
	.TmOutSel_bit_offset = 1,
	.TmOut_offset = 0x1b4,
	.TmOutTemp_mask = 0x3ff,
	.TmOutTemp_bit_offset = 1, // ignore 0.5'c
	.TmOutAlive_bit_offset = 15,
	.TmTempValid_offset = 0x1bc,
	.TmTempValid_mask = 0x1,
	.CttRebootTempSel_offset = 0x148,
	.CttRebootTempSel_bit_offset = 2,
};
/*==================================================
 * Support chips
 *==================================================
 */
static const struct dev_pm_ops ldro_pm_ops = {
	.suspend_noirq = ldro_suspend_noirq,
	.resume_noirq = ldro_resume_noirq,
};

static const struct of_device_id ldro_of_match[] = {
	{
		.compatible = "mediatek,mt6995-ldro",
		.data = (void *)&mt6995_ldro_data,
	},
	{
	},
};
MODULE_DEVICE_TABLE(of, ldro_of_match);
/*==================================================*/
static struct platform_driver soc_temp_ldro = {
	.probe = ldro_probe,
	.remove = ldro_remove,
	.driver = {
		.name = "mtk-soc-temp-ldro",
		.of_match_table = ldro_of_match,
		.pm = &ldro_pm_ops,
	},
};

module_platform_driver(soc_temp_ldro);
MODULE_AUTHOR("Mac Lee <mac.lee@mediatek.com>");
MODULE_DESCRIPTION("Mediatek soc temperature LDRO driver");
MODULE_LICENSE("GPL");

