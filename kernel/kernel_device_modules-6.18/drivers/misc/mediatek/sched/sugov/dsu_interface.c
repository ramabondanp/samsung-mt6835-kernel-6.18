// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <asm/io.h>
#include <linux/cpufreq.h>
#include <linux/kthread.h>
#include <linux/irq_work.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include "sugov/cpufreq.h"
#include "dsu_interface.h"
#include "hal_cpu.h"

/* l3_ctl_init */
static void __iomem *clkg_sram_base_addr;
static void __iomem *wlc_sram_base_addr;
static void __iomem *l3ctl_sram_base_addr;
static void __iomem *cdsu_sram_base_addr;
static bool l3ctl_support;

bool is_l3ctl_support(void)
{
	return l3ctl_support;
}
EXPORT_SYMBOL_GPL(is_l3ctl_support);

void __iomem *get_clkg_sram_base_addr(void)
{
	return clkg_sram_base_addr;
}
EXPORT_SYMBOL_GPL(get_clkg_sram_base_addr);

void __iomem *get_l3ctl_sram_base_addr(void)
{
	return l3ctl_sram_base_addr;
}
EXPORT_SYMBOL(get_l3ctl_sram_base_addr);

void __iomem *get_cdsu_sram_base_addr(void)
{
	return cdsu_sram_base_addr;
}
EXPORT_SYMBOL_GPL(get_cdsu_sram_base_addr);

int dsu_pwr_freq_init(void)
{
	struct device_node *dev_node;
	struct platform_device *pdev_temp;
	struct resource *sram_res;

	l3ctl_support = false;

	/* init l3ctl sram*/
	dev_node = of_find_node_by_name(NULL, "cpuqos-v3");
	if (!dev_node) {
		pr_info("failed to find node cpuqos-v3 @ %s\n", __func__);
		return -ENODEV;
	}

	pdev_temp = of_find_device_by_node(dev_node);
	if (!pdev_temp) {
		pr_info("failed to find cpuqos_v3 pdev @ %s\n", __func__);
		return -ENODEV;
	}

	sram_res = platform_get_resource(pdev_temp, IORESOURCE_MEM, 0);
	if (!sram_res) {
		pr_info("failed to get cpuqos-v3 resource 0\n");
		return -ENOENT;
	}

	l3ctl_sram_base_addr = ioremap(sram_res->start, resource_size(sram_res));
	if (!l3ctl_sram_base_addr) {
		pr_info("failed to ioremap cpuqos-v3 resource 0\n");
		return -ENXIO;
	}

	l3ctl_support = true;

	return 0;
}

int dsu_pwr_swpm_init(void)
{
	struct device_node *dev_node;
	struct platform_device *pdev_temp;
	struct resource *sram_res;
	int ret = 0;

	/* init wlc sram */
	dev_node = of_find_node_by_name(NULL, "wl-info");
	if (!dev_node) {
		pr_info("failed to find node wl_info @ %s\n", __func__);
		return -ENODEV;
	}

	pdev_temp = of_find_device_by_node(dev_node);
	if (!pdev_temp) {
		pr_info("failed to find wl_info pdev @ %s\n", __func__);
		return -EINVAL;
	}

	sram_res = platform_get_resource(pdev_temp, IORESOURCE_MEM, 0);
	if (sram_res) {
		wlc_sram_base_addr = ioremap(sram_res->start,
				resource_size(sram_res));
	} else {
		pr_info("%s can't get wl_info resource\n", __func__);
		return -EINVAL;
	}

	/* init clkg sram */
	dev_node = of_find_node_by_name(NULL, "cpuhvfs");
	if (!dev_node) {
		pr_info("failed to find node cpuhvfs @ %s\n", __func__);
		return -ENODEV;
	}

	pdev_temp = of_find_device_by_node(dev_node);
	if (!pdev_temp) {
		pr_info("failed to find cpuhvfs pdev @ %s\n", __func__);
		return -EINVAL;
	}

	sram_res = platform_get_resource(pdev_temp, IORESOURCE_MEM, 0);

	if (sram_res)
		clkg_sram_base_addr = ioremap(sram_res->start,
				resource_size(sram_res));
	else {
		pr_info("%s can't get cpuhvfs resource\n", __func__);
		return -ENODEV;
	}

	sram_res = platform_get_resource(pdev_temp, IORESOURCE_MEM, 1);

	if (sram_res)
		cdsu_sram_base_addr = ioremap(sram_res->start,
				resource_size(sram_res));
	else {
		pr_info("%s can't get cpuhvfs resource\n", __func__);
		return -ENODEV;
	}

	return ret;
}

static unsigned int dsu_coef[3] = {0};
unsigned int *init_mtk_dsu_coef(void)
{
	int ret;
	struct device_node *eas_node;

	eas_node = of_find_node_by_name(NULL, "eas-info");
	if (eas_node == NULL)
		pr_info("failed to find node @ %s\n", __func__);
	else {
		ret = of_property_read_u32_array(eas_node, "dsu", dsu_coef,
				ARRAY_SIZE(dsu_coef));
		if (ret < 0)
			pr_info("no dsu err_code=%d %s\n", ret,  __func__);
	}

	return dsu_coef;
}
EXPORT_SYMBOL(init_mtk_dsu_coef);

unsigned int *get_mtk_dsu_coef(void)
{
	return dsu_coef;
}
EXPORT_SYMBOL(get_mtk_dsu_coef);

/* dsu fine grained */
int default_dsu_fine_ctrl_enabled;
static void __iomem *dsu_fine_ctrl_enabled_addr;
static void __iomem *dsu_fine_ctrl_addr;
static void __iomem *dsu_fine_val_C0_addr;
static void __iomem *dsu_fine_val_C1_addr;
static void __iomem *dsu_fine_val_C2_addr;

bool is_dfg_support(void)
{
	return default_dsu_fine_ctrl_enabled;
}
EXPORT_SYMBOL_GPL(is_dfg_support);

int dsu_freq_init(void)
{
	struct device_node *dev_node;
	struct platform_device *pdev_temp;
	struct resource *sram_res;
	int ret = 0;
	int dfg_support;

	/* init dsu fine grained */
	dev_node = of_find_node_by_name(NULL, "dfg-info");
	if (!dev_node) {
		pr_info("failed to find node dfg_info @ %s\n", __func__);
		return -ENODEV;
	}

	pdev_temp = of_find_device_by_node(dev_node);
	if (!pdev_temp) {
		pr_info("failed to find dfg_info pdev @ %s\n", __func__);
		return -EINVAL;
	}

	ret = of_property_read_u32(dev_node, "dfg-support", &dfg_support);
	default_dsu_fine_ctrl_enabled = dfg_support;
	if (ret)
		dfg_support = 0;

	sram_res = platform_get_resource(pdev_temp, IORESOURCE_MEM, 0);
	if (sram_res) {
		dsu_fine_ctrl_addr = ioremap(sram_res->start,
				resource_size(sram_res));
	} else {
		pr_info("%s can't dfg_info resource\n", __func__);
		return -ENODEV;
	}

	sram_res = platform_get_resource(pdev_temp, IORESOURCE_MEM, 1);
	if (sram_res) {
		dsu_fine_val_C2_addr = ioremap(sram_res->start,
				resource_size(sram_res));
	} else {
		pr_info("%s can't dfg_info resource\n", __func__);
		return -ENODEV;
	}

	sram_res = platform_get_resource(pdev_temp, IORESOURCE_MEM, 2);
	if (sram_res) {
		dsu_fine_val_C1_addr = ioremap(sram_res->start,
				resource_size(sram_res));
	} else {
		pr_info("%s can't dfg_info resource\n", __func__);
		return -ENODEV;
	}

	sram_res = platform_get_resource(pdev_temp, IORESOURCE_MEM,3);
	if (sram_res) {
		dsu_fine_val_C0_addr = ioremap(sram_res->start,
				resource_size(sram_res));
	} else {
		pr_info("%s can't dfg_info resource\n", __func__);
		return -ENODEV;
	}

	sram_res = platform_get_resource(pdev_temp, IORESOURCE_MEM, 4);
	if (sram_res) {
		dsu_fine_ctrl_enabled_addr = ioremap(sram_res->start,
				resource_size(sram_res));
		iowrite8(default_dsu_fine_ctrl_enabled, dsu_fine_ctrl_enabled_addr);
	} else {
		pr_info("%s can't dfg_info resource\n", __func__);
		return -ENODEV;
	}
	return ret;
}

/* write pelt weight and pelt sum */
void update_pelt_data(unsigned int pelt_weight, unsigned int pelt_sum)
{
	if (is_l3ctl_support()){
		iowrite32(pelt_sum, l3ctl_sram_base_addr+PELT_SUM_OFFSET);
		iowrite32(pelt_weight, l3ctl_sram_base_addr+PELT_WET_OFFSET);
	}
}
EXPORT_SYMBOL_GPL(update_pelt_data);

/* get workload type */
unsigned int get_wl(unsigned int wl_idx)
{
	struct cpu_wl_info hal_info = {0};

	hal_cpu_get_wl_info((1UL << WLC_CURR_TYPE), &hal_info);

	return hal_info.cur_wl_type;
}

/* dsu fine grained */
void set_dsu_fine_ctrl_enable(int set)
{
	iowrite8(set, dsu_fine_ctrl_enabled_addr);
}
EXPORT_SYMBOL(set_dsu_fine_ctrl_enable);

int get_dsu_fine_ctrl_enable(void)
{
	int dsu_fine_ctrl_enable = 0;

	if (dsu_fine_ctrl_enabled_addr)
		dsu_fine_ctrl_enable = ioread8(dsu_fine_ctrl_enabled_addr);

	return dsu_fine_ctrl_enable;
}
EXPORT_SYMBOL(get_dsu_fine_ctrl_enable);

bool get_dsu_fine_ctrl(void)
{
    int dsu_fine_ctrl = 0;

	if(get_dsu_fine_ctrl_enable())
		dsu_fine_ctrl = ioread8(dsu_fine_ctrl_addr);

    return dsu_fine_ctrl;
}
EXPORT_SYMBOL(get_dsu_fine_ctrl);

int get_fine_value_pct_gear(int gearid)
{
	unsigned int fine_value_pct = 0;

	switch (gearid){
	case 0:
		fine_value_pct = ioread8(dsu_fine_val_C0_addr);
		break;
	case 1:
		fine_value_pct = ioread8(dsu_fine_val_C1_addr);
		break;
	case 2:
		fine_value_pct = ioread8(dsu_fine_val_C2_addr);
		break;
	default:
		return 0;
	}
    return fine_value_pct;
}
EXPORT_SYMBOL(get_fine_value_pct_gear);

int get_fine_value_pct_cpu(int cpu)
{
	int fine_value_pct = 0;
	int gearid = topology_cluster_id(cpu);

	fine_value_pct = get_fine_value_pct_gear(gearid);

	return fine_value_pct;
}
EXPORT_SYMBOL(get_fine_value_pct_cpu);


static int epp_aggr_hint_dsu_pct_c0 = EPP_AGGR_DISABLED;
static int epp_aggr_hint_dsu_pct_c1 = EPP_AGGR_DISABLED;
static int epp_aggr_hint_dsu_pct_c2 = EPP_AGGR_DISABLED;
static unsigned int epp_aggr_hint_type = EPP_AGGR_HINT_TYPE;

/**
 * clamp_dsu_pct_value - Clamp DSU percentage value to valid range
 * @val: Input value
 *
 * Returns: Clamped value between DSU_PCT_MIN and DSU_PCT_MAX
 */
static inline int clamp_dsu_pct_value(int val)
{
	if (val <= -1)
		return EPP_AGGR_DISABLED;
	if (val <= EPP_AGGR_MIN)
		return EPP_AGGR_MIN + EPP_AGGR_BASE_VALUE;
	if (val > EPP_AGGR_MAX)
		return EPP_AGGR_MAX + EPP_AGGR_BASE_VALUE;
	return val + EPP_AGGR_BASE_VALUE;
}

/**
 * set_dsu_pct - Set DSU percentage vote from caller
 * DSU control is enabled when the effective dsu_pct > DSU_PCT_DISABLED.
 */
void set_epp_hint(int gear_index, int val)
{
	/* Clamp value to valid range */
	if (gear_index == 0)
		epp_aggr_hint_dsu_pct_c0 = clamp_dsu_pct_value(val);
	else if (gear_index == 1)
		epp_aggr_hint_dsu_pct_c1 = clamp_dsu_pct_value(val);
	else if (gear_index == 2)
		epp_aggr_hint_dsu_pct_c2 = clamp_dsu_pct_value(val);
}
EXPORT_SYMBOL_GPL(set_epp_hint);

/**
 * get_dsu_pct - Get current effective DSU percentage
 *
 * Returns the maximum value from all valid votes.
 */
int get_epp_hint(int gear_index)
{
	/* Clamp value to valid range */
	if (gear_index == 0)
		return epp_aggr_hint_dsu_pct_c0;
	else if (gear_index == 1)
		return epp_aggr_hint_dsu_pct_c1;
	else if (gear_index == 2)
		return epp_aggr_hint_dsu_pct_c2;
	else
		return EPP_AGGR_DISABLED;
}
EXPORT_SYMBOL_GPL(get_epp_hint);

void set_epp_hint_type(unsigned int val)
{
	if(val > 1)
		epp_aggr_hint_type = 0;
	else
		epp_aggr_hint_type = val;
}
EXPORT_SYMBOL_GPL(set_epp_hint_type);

int get_epp_hint_type(void)
{
	return epp_aggr_hint_type;
}
EXPORT_SYMBOL_GPL(get_epp_hint_type);


