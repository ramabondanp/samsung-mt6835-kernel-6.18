// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include <linux/delay.h>
#include <linux/export.h>
#include <linux/linear_range.h>
#include <linux/iio/consumer.h>
#include <linux/interrupt.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/notifier.h>
#include <linux/of.h>
#include <linux/of_device.h>
#include <linux/platform_device.h>
#include <linux/ratelimit.h>
#include <linux/regmap.h>
#include <linux/spmi.h>
#include <linux/timer.h>
#include <linux/workqueue.h>
#include <dt-bindings/spmi/spmi.h>

#include "pmic_pre_ot_notify.h"

#define PRE_OT_DBG			1
#define EVENT_PRE_OT_F			0
#define EVENT_PRE_OT_R			BIT(15)
#define SET_OFFSET			1
#define CLR_OFFSET			2

#define MT6661_TMA_UNLOCK_VALUE		0x999E
#define MT6661_CPS_W_UNLOCK_VALUE	0x4729
#define MT6667_TMA_UNLOCK_VALUE		0x9998
#define MT6667_CPS_W_UNLOCK_VALUE	0x4729

struct pmic_pre_ot_info {
	uint32_t hwcid1;
	uint32_t pre_ot_over_en_reg;
	uint32_t pre_ot_over_en_mask;
	uint32_t pre_ot_over_en_shift;
	uint32_t pre_ot_below_en_reg;
	uint32_t pre_ot_below_en_mask;
	uint32_t pre_ot_below_en_shift;
	uint32_t pre_ot_int_thr_loc_sel1_reg;
	uint32_t pre_ot_int_thr_loc_sel1_mask;
	uint32_t pre_ot_int_thr_loc_sel1_shift;
	uint32_t pre_ot_int_thr_loc_sel2_reg;
	uint32_t pre_ot_int_thr_loc_sel2_mask;
	uint32_t pre_ot_int_thr_loc_sel2_shift;
	uint32_t pre_ot_int_pre_ot1_en_reg;
	uint32_t pre_ot_int_pre_ot1_en_mask;
	uint32_t pre_ot_int_pre_ot1_en_shift;
	uint32_t pre_ot_int_pre_ot2_en_reg;
	uint32_t pre_ot_int_pre_ot2_en_mask;
	uint32_t pre_ot_int_pre_ot2_en_shift;
	uint32_t pre_ot_int_pre_ot_sel_reg;
	uint32_t pre_ot_int_pre_ot_sel_mask;
	uint32_t pre_ot_int_pre_ot_sel_shift;
	uint32_t pre_ot_int_comp1_en_reg;
	uint32_t pre_ot_int_comp1_en_mask;
	uint32_t pre_ot_int_comp1_en_shift;
	uint32_t pre_ot_int_comp2_en_reg;
	uint32_t pre_ot_int_comp2_en_mask;
	uint32_t pre_ot_int_comp2_en_shift;
	uint32_t pre_ot_int_comp3_en_reg;
	uint32_t pre_ot_int_comp3_en_mask;
	uint32_t pre_ot_int_comp3_en_shift;
	uint32_t pre_ot_int_comp4_en_reg;
	uint32_t pre_ot_int_comp4_en_mask;
	uint32_t pre_ot_int_comp4_en_shift;
	uint32_t pre_ot_int_fall_deb_sel_reg;
	uint32_t pre_ot_int_fall_deb_sel_mask;
	uint32_t pre_ot_int_fall_deb_sel_shift;
	uint32_t pre_ot_int_rise_deb_sel_reg;
	uint32_t pre_ot_int_rise_deb_sel_mask;
	uint32_t pre_ot_int_rise_deb_sel_shift;
	uint32_t pre_ot_int_below_deb_bypass_reg;
	uint32_t pre_ot_int_below_deb_bypass_mask;
	uint32_t pre_ot_int_below_deb_bypass_shift;
	uint32_t pre_ot_int_over_deb_bypass_reg;
	uint32_t pre_ot_int_over_deb_bypass_mask;
	uint32_t pre_ot_int_over_deb_bypass_shift;
	uint32_t tma_key_reg;
	uint16_t tma_key_unlock_val;
	uint32_t cps_w_key_reg;
	uint16_t cps_w_key_unlock_val;
};

static const struct pmic_pre_ot_info mt6661_pre_ot_info = {
	.hwcid1 = MT6661_HWCID1,
	.pre_ot_over_en_reg = MT6661_RG_INT_EN_PRE_OT_OVER_ADDR,
	.pre_ot_over_en_mask = MT6661_RG_INT_EN_PRE_OT_OVER_MASK << MT6661_RG_INT_EN_PRE_OT_OVER_SHIFT,
	.pre_ot_over_en_shift = MT6661_RG_INT_EN_PRE_OT_OVER_SHIFT,
	.pre_ot_below_en_reg = MT6661_RG_INT_EN_PRE_OT_BELOW_ADDR,
	.pre_ot_below_en_mask = MT6661_RG_INT_EN_PRE_OT_BELOW_MASK << MT6661_RG_INT_EN_PRE_OT_BELOW_SHIFT,
	.pre_ot_below_en_shift = MT6661_RG_INT_EN_PRE_OT_BELOW_SHIFT,
	.pre_ot_int_thr_loc_sel1_reg = MT6661_RG_THR_LOC_SEL1_ADDR,
	.pre_ot_int_thr_loc_sel1_mask = MT6661_RG_THR_LOC_SEL1_MASK << MT6661_RG_THR_LOC_SEL1_SHIFT,
	.pre_ot_int_thr_loc_sel1_shift = MT6661_RG_THR_LOC_SEL1_SHIFT,
	.pre_ot_int_thr_loc_sel2_reg = MT6661_RG_THR_LOC_SEL2_ADDR,
	.pre_ot_int_thr_loc_sel2_mask = MT6661_RG_THR_LOC_SEL2_MASK << MT6661_RG_THR_LOC_SEL2_SHIFT,
	.pre_ot_int_thr_loc_sel2_shift = MT6661_RG_THR_LOC_SEL2_SHIFT,
	.pre_ot_int_pre_ot1_en_reg = MT6661_RG_PRE_OT1_EN_ADDR,
	.pre_ot_int_pre_ot1_en_mask = MT6661_RG_PRE_OT1_EN_MASK << MT6661_RG_PRE_OT1_EN_SHIFT,
	.pre_ot_int_pre_ot1_en_shift = MT6661_RG_PRE_OT1_EN_SHIFT,
	.pre_ot_int_pre_ot2_en_reg = MT6661_RG_PRE_OT2_EN_ADDR,
	.pre_ot_int_pre_ot2_en_mask = MT6661_RG_PRE_OT2_EN_MASK << MT6661_RG_PRE_OT2_EN_SHIFT,
	.pre_ot_int_pre_ot2_en_shift = MT6661_RG_PRE_OT2_EN_SHIFT,
	.pre_ot_int_pre_ot_sel_reg = MT6661_RG_PRE_OT_SEL_ADDR,
	.pre_ot_int_pre_ot_sel_mask = MT6661_RG_PRE_OT_SEL_MASK << MT6661_RG_PRE_OT_SEL_SHIFT,
	.pre_ot_int_pre_ot_sel_shift = MT6661_RG_PRE_OT_SEL_SHIFT,
	.pre_ot_int_comp1_en_reg = MT6661_RG_PRE_OT_COMP1_EN_ADDR,
	.pre_ot_int_comp1_en_mask = MT6661_RG_PRE_OT_COMP1_EN_MASK << MT6661_RG_PRE_OT_COMP1_EN_SHIFT,
	.pre_ot_int_comp1_en_shift = MT6661_RG_PRE_OT_COMP1_EN_SHIFT,
	.pre_ot_int_comp2_en_reg = MT6661_RG_PRE_OT_COMP2_EN_ADDR,
	.pre_ot_int_comp2_en_mask = MT6661_RG_PRE_OT_COMP2_EN_MASK << MT6661_RG_PRE_OT_COMP2_EN_SHIFT,
	.pre_ot_int_comp2_en_shift = MT6661_RG_PRE_OT_COMP2_EN_SHIFT,
	.pre_ot_int_comp3_en_reg = MT6661_RG_PRE_OT_COMP3_EN_ADDR,
	.pre_ot_int_comp3_en_mask = MT6661_RG_PRE_OT_COMP3_EN_MASK << MT6661_RG_PRE_OT_COMP3_EN_SHIFT,
	.pre_ot_int_comp3_en_shift = MT6661_RG_PRE_OT_COMP3_EN_SHIFT,
	.pre_ot_int_comp4_en_reg = MT6661_RG_PRE_OT_COMP4_EN_ADDR,
	.pre_ot_int_comp4_en_mask = MT6661_RG_PRE_OT_COMP4_EN_MASK << MT6661_RG_PRE_OT_COMP4_EN_SHIFT,
	.pre_ot_int_comp4_en_shift = MT6661_RG_PRE_OT_COMP4_EN_SHIFT,
	.pre_ot_int_fall_deb_sel_reg = MT6661_RG_PRE_OT_FALL_DEB_SEL_ADDR,
	.pre_ot_int_fall_deb_sel_mask = MT6661_RG_PRE_OT_FALL_DEB_SEL_MASK <<
					MT6661_RG_PRE_OT_FALL_DEB_SEL_SHIFT,
	.pre_ot_int_fall_deb_sel_shift = MT6661_RG_PRE_OT_FALL_DEB_SEL_SHIFT,
	.pre_ot_int_rise_deb_sel_reg = MT6661_RG_PRE_OT_RISE_DEB_SEL_ADDR,
	.pre_ot_int_rise_deb_sel_mask = MT6661_RG_PRE_OT_RISE_DEB_SEL_MASK <<
					MT6661_RG_PRE_OT_RISE_DEB_SEL_SHIFT,
	.pre_ot_int_rise_deb_sel_shift = MT6661_RG_PRE_OT_RISE_DEB_SEL_SHIFT,
	.pre_ot_int_below_deb_bypass_reg = MT6661_RG_PRE_OT_BELOW_DEB_BYPASS_ADDR,
	.pre_ot_int_below_deb_bypass_mask = MT6661_RG_PRE_OT_BELOW_DEB_BYPASS_MASK <<
					    MT6661_RG_PRE_OT_BELOW_DEB_BYPASS_SHIFT,
	.pre_ot_int_below_deb_bypass_shift = MT6661_RG_PRE_OT_BELOW_DEB_BYPASS_SHIFT,
	.pre_ot_int_over_deb_bypass_reg = MT6661_RG_PRE_OT_OVER_DEB_BYPASS_ADDR,
	.pre_ot_int_over_deb_bypass_mask = MT6661_RG_PRE_OT_OVER_DEB_BYPASS_MASK <<
					   MT6661_RG_PRE_OT_OVER_DEB_BYPASS_SHIFT,
	.pre_ot_int_over_deb_bypass_shift = MT6661_RG_PRE_OT_OVER_DEB_BYPASS_SHIFT,
	.tma_key_reg = MT6661_TOP_TMA_KEY_L,
	.tma_key_unlock_val = MT6661_TMA_UNLOCK_VALUE,
	.cps_w_key_reg = MT6661_RG_CPS_W_KEY_ADDR,
	.cps_w_key_unlock_val = MT6661_CPS_W_UNLOCK_VALUE,
};

static const struct pmic_pre_ot_info mt6667_pre_ot_info = {
	.hwcid1 = MT6667_HWCID1,
	.pre_ot_over_en_reg = MT6667_RG_INT_EN_PRE_OT_OVER_ADDR,
	.pre_ot_over_en_mask = MT6667_RG_INT_EN_PRE_OT_OVER_MASK << MT6667_RG_INT_EN_PRE_OT_OVER_SHIFT,
	.pre_ot_over_en_shift = MT6667_RG_INT_EN_PRE_OT_OVER_SHIFT,
	.pre_ot_below_en_reg = MT6667_RG_INT_EN_PRE_OT_BELOW_ADDR,
	.pre_ot_below_en_mask = MT6667_RG_INT_EN_PRE_OT_BELOW_MASK << MT6667_RG_INT_EN_PRE_OT_BELOW_SHIFT,
	.pre_ot_below_en_shift = MT6667_RG_INT_EN_PRE_OT_BELOW_SHIFT,
	.pre_ot_int_thr_loc_sel1_reg = MT6667_RG_THR_LOC_SEL1_ADDR,
	.pre_ot_int_thr_loc_sel1_mask = MT6667_RG_THR_LOC_SEL1_MASK << MT6667_RG_THR_LOC_SEL1_SHIFT,
	.pre_ot_int_thr_loc_sel1_shift = MT6667_RG_THR_LOC_SEL1_SHIFT,
	.pre_ot_int_thr_loc_sel2_reg = MT6667_RG_THR_LOC_SEL2_ADDR,
	.pre_ot_int_thr_loc_sel2_mask = MT6667_RG_THR_LOC_SEL2_MASK << MT6667_RG_THR_LOC_SEL2_SHIFT,
	.pre_ot_int_thr_loc_sel2_shift = MT6667_RG_THR_LOC_SEL2_SHIFT,
	.pre_ot_int_pre_ot1_en_reg = MT6667_RG_PRE_OT1_EN_ADDR,
	.pre_ot_int_pre_ot1_en_mask = MT6667_RG_PRE_OT1_EN_MASK << MT6667_RG_PRE_OT1_EN_SHIFT,
	.pre_ot_int_pre_ot1_en_shift = MT6667_RG_PRE_OT1_EN_SHIFT,
	.pre_ot_int_pre_ot2_en_reg = MT6667_RG_PRE_OT2_EN_ADDR,
	.pre_ot_int_pre_ot2_en_mask = MT6667_RG_PRE_OT2_EN_MASK << MT6667_RG_PRE_OT2_EN_SHIFT,
	.pre_ot_int_pre_ot2_en_shift = MT6667_RG_PRE_OT2_EN_SHIFT,
	.pre_ot_int_pre_ot_sel_reg = MT6667_RG_PRE_OT_SEL_ADDR,
	.pre_ot_int_pre_ot_sel_mask = MT6667_RG_PRE_OT_SEL_MASK << MT6667_RG_PRE_OT_SEL_SHIFT,
	.pre_ot_int_pre_ot_sel_shift = MT6667_RG_PRE_OT_SEL_SHIFT,
	.pre_ot_int_comp1_en_reg = MT6667_RG_PRE_OT_COMP1_EN_ADDR,
	.pre_ot_int_comp1_en_mask = MT6667_RG_PRE_OT_COMP1_EN_MASK << MT6667_RG_PRE_OT_COMP1_EN_SHIFT,
	.pre_ot_int_comp1_en_shift = MT6667_RG_PRE_OT_COMP1_EN_SHIFT,
	.pre_ot_int_comp2_en_reg = MT6667_RG_PRE_OT_COMP2_EN_ADDR,
	.pre_ot_int_comp2_en_mask = MT6667_RG_PRE_OT_COMP2_EN_MASK << MT6667_RG_PRE_OT_COMP2_EN_SHIFT,
	.pre_ot_int_comp2_en_shift = MT6667_RG_PRE_OT_COMP2_EN_SHIFT,
	.pre_ot_int_comp3_en_reg = MT6667_RG_PRE_OT_COMP3_EN_ADDR,
	.pre_ot_int_comp3_en_mask = MT6667_RG_PRE_OT_COMP3_EN_MASK << MT6667_RG_PRE_OT_COMP3_EN_SHIFT,
	.pre_ot_int_comp3_en_shift = MT6667_RG_PRE_OT_COMP3_EN_SHIFT,
	.pre_ot_int_comp4_en_reg = MT6667_RG_PRE_OT_COMP4_EN_ADDR,
	.pre_ot_int_comp4_en_mask = MT6667_RG_PRE_OT_COMP4_EN_MASK << MT6667_RG_PRE_OT_COMP4_EN_SHIFT,
	.pre_ot_int_comp4_en_shift = MT6667_RG_PRE_OT_COMP4_EN_SHIFT,
	.pre_ot_int_fall_deb_sel_reg = MT6667_RG_PRE_OT_FALL_DEB_SEL_ADDR,
	.pre_ot_int_fall_deb_sel_mask = MT6667_RG_PRE_OT_FALL_DEB_SEL_MASK <<
					MT6667_RG_PRE_OT_FALL_DEB_SEL_SHIFT,
	.pre_ot_int_fall_deb_sel_shift = MT6667_RG_PRE_OT_FALL_DEB_SEL_SHIFT,
	.pre_ot_int_rise_deb_sel_reg = MT6667_RG_PRE_OT_RISE_DEB_SEL_ADDR,
	.pre_ot_int_rise_deb_sel_mask = MT6667_RG_PRE_OT_RISE_DEB_SEL_MASK <<
					MT6667_RG_PRE_OT_RISE_DEB_SEL_SHIFT,
	.pre_ot_int_rise_deb_sel_shift = MT6667_RG_PRE_OT_RISE_DEB_SEL_SHIFT,
	.pre_ot_int_below_deb_bypass_reg = MT6667_RG_PRE_OT_BELOW_DEB_BYPASS_ADDR,
	.pre_ot_int_below_deb_bypass_mask = MT6667_RG_PRE_OT_BELOW_DEB_BYPASS_MASK <<
					    MT6667_RG_PRE_OT_BELOW_DEB_BYPASS_SHIFT,
	.pre_ot_int_below_deb_bypass_shift = MT6667_RG_PRE_OT_BELOW_DEB_BYPASS_SHIFT,
	.pre_ot_int_over_deb_bypass_reg = MT6667_RG_PRE_OT_OVER_DEB_BYPASS_ADDR,
	.pre_ot_int_over_deb_bypass_mask = MT6667_RG_PRE_OT_OVER_DEB_BYPASS_MASK <<
					   MT6667_RG_PRE_OT_OVER_DEB_BYPASS_SHIFT,
	.pre_ot_int_over_deb_bypass_shift = MT6667_RG_PRE_OT_OVER_DEB_BYPASS_SHIFT,
	.tma_key_reg = MT6667_TOP_TMA_KEY_L,
	.tma_key_unlock_val = MT6667_TMA_UNLOCK_VALUE,
	.cps_w_key_reg = MT6667_RG_CPS_W_KEY_ADDR,
	.cps_w_key_unlock_val = MT6667_CPS_W_UNLOCK_VALUE,
};

struct pmic_pre_ot_notify {
	struct device *dev;
	struct regmap *regmap;
	struct mutex lock;
	const struct pmic_pre_ot_info *info;
	uint8_t usid;
	unsigned int *pre_ot_thres;
	unsigned int pre_ot_vthh;
	unsigned int pre_ot_vthl;
	unsigned int pre_ot_rise_en;
	unsigned int pre_ot_fall_en;
	int rising_irq_num;
	int falling_irq_num;
};

static struct pmic_pre_ot_notify *pre_ot_notify[SPMI_MAX_SLAVE_ID];

static BLOCKING_NOTIFIER_HEAD(pre_ot_notifier_list);

/**
 *	pre_ot_register_notifier - register a pre ot notifier
 *	@nb: notifier block to callback on events
 *
 *	Return: 0 on success, negative error code on failure.
 */
int pre_ot_register_notifier(struct notifier_block *nb)
{
	return blocking_notifier_chain_register(&pre_ot_notifier_list, nb);
}
EXPORT_SYMBOL(pre_ot_register_notifier);

/**
 *	pre_ot_unregister_notifier - unregister a pre ot notifier
 *	@nb: notifier block to callback on events
 *
 *	Return: 0 on success, negative error code on failure.
 */
int pre_ot_unregister_notifier(struct notifier_block *nb)
{
	return blocking_notifier_chain_unregister(&pre_ot_notifier_list, nb);
}
EXPORT_SYMBOL(pre_ot_unregister_notifier);

static int pre_ot_unlock(uint8_t usid, bool unlock)
{
	struct pmic_pre_ot_notify *l_pre_ot_notify = pre_ot_notify[usid];
	const struct pmic_pre_ot_info *info = l_pre_ot_notify->info;
	int ret = 0;
	uint16_t buf = 0;

	if (info && info->tma_key_reg && info->cps_w_key_reg) {
		buf = unlock ? info->tma_key_unlock_val : 0;
		ret |= regmap_bulk_write(l_pre_ot_notify->regmap,
					 info->tma_key_reg, &buf, 2);
		buf = unlock ? info->cps_w_key_unlock_val : 0;
		ret |= regmap_bulk_write(l_pre_ot_notify->regmap,
					 info->cps_w_key_reg, &buf, 2);
		return ret;
	}
	return -1;
}

static int pre_ot_en(uint8_t usid, bool is_over)
{
	struct pmic_pre_ot_notify *l_pre_ot_notify = pre_ot_notify[usid];
	const struct pmic_pre_ot_info *info = l_pre_ot_notify->info;
	int ret = 0;
#if PRE_OT_DBG
	unsigned int val = 0;
#endif

	pre_ot_unlock(usid, true);
	if (info->pre_ot_over_en_reg && info->pre_ot_below_en_reg) {
		ret = regmap_update_bits(l_pre_ot_notify->regmap,
					is_over ? info->pre_ot_over_en_reg + SET_OFFSET :
						  info->pre_ot_over_en_reg + CLR_OFFSET,
					info->pre_ot_over_en_mask,
					info->pre_ot_over_en_mask);
#if PRE_OT_DBG
		regmap_read(l_pre_ot_notify->regmap, info->pre_ot_over_en_reg, &val);
		dev_notice(l_pre_ot_notify->dev, "pre_ot_over_en_reg[0x%x]: 0x%x\n",
			   info->pre_ot_over_en_reg, val);
#endif
		if (ret)
			dev_notice(l_pre_ot_notify->dev, "Failed to enable PRE_OT_OVER, addr:0x%x, ret:%d\n",
				   info->pre_ot_over_en_reg, ret);
		ret = regmap_update_bits(l_pre_ot_notify->regmap,
					 is_over ? info->pre_ot_below_en_reg + CLR_OFFSET :
						   info->pre_ot_below_en_reg + SET_OFFSET,
					 info->pre_ot_below_en_mask,
					 info->pre_ot_below_en_mask);
#if PRE_OT_DBG
		regmap_read(l_pre_ot_notify->regmap, info->pre_ot_below_en_reg, &val);
		dev_notice(l_pre_ot_notify->dev, "pre_ot_below_en_reg[0x%x]: 0x%x\n",
			   info->pre_ot_below_en_reg, val);
#endif
		if (ret)
			dev_notice(l_pre_ot_notify->dev, "Failed to enable PRE_OT_BELOW, addr:0x%x, ret:%d\n",
				   info->pre_ot_below_en_reg, ret);
	}
	pre_ot_unlock(usid, false);

	return ret;
}

static void enable_pre_ot_int(uint8_t usid, uint32_t pre_ot1_en, uint32_t pre_ot2_en)
{
	struct pmic_pre_ot_notify *l_pre_ot_notify = pre_ot_notify[usid];
	const struct pmic_pre_ot_info *info = l_pre_ot_notify->info;
	int ret = 0;
#if PRE_OT_DBG
	unsigned int val = 0;
#endif

	pre_ot_unlock(usid, true);
	if (info->pre_ot_int_pre_ot1_en_reg) {
		ret = regmap_update_bits(l_pre_ot_notify->regmap,
					 info->pre_ot_int_pre_ot1_en_reg,
					 info->pre_ot_int_pre_ot1_en_mask,
					 pre_ot1_en << info->pre_ot_int_pre_ot1_en_shift);
#if PRE_OT_DBG
		regmap_read(l_pre_ot_notify->regmap, info->pre_ot_int_pre_ot1_en_reg, &val);
		dev_notice(l_pre_ot_notify->dev, "pre_ot_int_pre_ot1_en_reg[0x%x]: 0x%x\n",
			   info->pre_ot_int_pre_ot1_en_reg, val);
#endif
		if (ret)
			dev_notice(l_pre_ot_notify->dev, "Failed to enable PRE_OT1_INT, addr:0x%x, ret:%d\n",
				   info->pre_ot_int_pre_ot1_en_reg, ret);
	}
	if (info->pre_ot_int_pre_ot2_en_reg) {
		ret = regmap_update_bits(l_pre_ot_notify->regmap,
					 info->pre_ot_int_pre_ot2_en_reg,
					 info->pre_ot_int_pre_ot2_en_mask,
					 pre_ot2_en << info->pre_ot_int_pre_ot2_en_shift);
#if PRE_OT_DBG
		regmap_read(l_pre_ot_notify->regmap, info->pre_ot_int_pre_ot2_en_reg, &val);
		dev_notice(l_pre_ot_notify->dev, "pre_ot_int_pre_ot2_en_reg[0x%x]: 0x%x\n",
			   info->pre_ot_int_pre_ot2_en_reg, val);
#endif
		if (ret)
			dev_notice(l_pre_ot_notify->dev, "Failed to enable PRE_OT2_INT, addr:0x%x, ret:%d\n",
				   info->pre_ot_int_pre_ot2_en_reg, ret);
	}
	pre_ot_unlock(usid, false);
}

static void pre_ot_int_thr_loc_sel(uint8_t usid, uint32_t thr_loc_sel1, uint32_t thr_loc_sel2)
{
	struct pmic_pre_ot_notify *l_pre_ot_notify = pre_ot_notify[usid];
	const struct pmic_pre_ot_info *info = l_pre_ot_notify->info;
	int ret;
#if PRE_OT_DBG
	unsigned int val = 0;
#endif

	pre_ot_unlock(usid, true);
	if (info->pre_ot_int_thr_loc_sel1_reg) {
		ret = regmap_update_bits(l_pre_ot_notify->regmap,
					 info->pre_ot_int_thr_loc_sel1_reg,
					 info->pre_ot_int_thr_loc_sel1_mask,
					 thr_loc_sel1 << info->pre_ot_int_thr_loc_sel1_shift);
#if PRE_OT_DBG
		regmap_read(l_pre_ot_notify->regmap, info->pre_ot_int_thr_loc_sel1_reg, &val);
		dev_notice(l_pre_ot_notify->dev, "pre_ot_int_thr_loc_sel1_reg[0x%x]: 0x%x\n",
			   info->pre_ot_int_thr_loc_sel1_reg, val);
#endif
		if (ret)
			dev_notice(l_pre_ot_notify->dev, "Failed to select THR_LOC_SEL1, addr:0x%x, ret:%d\n",
				   info->pre_ot_int_thr_loc_sel1_reg, ret);
	}
	if (info->pre_ot_int_thr_loc_sel2_reg) {
		ret = regmap_update_bits(l_pre_ot_notify->regmap,
					 info->pre_ot_int_thr_loc_sel2_reg,
					 info->pre_ot_int_thr_loc_sel2_mask,
					 thr_loc_sel2 << info->pre_ot_int_thr_loc_sel2_shift);
#if PRE_OT_DBG
		regmap_read(l_pre_ot_notify->regmap, info->pre_ot_int_thr_loc_sel2_reg, &val);
		dev_notice(l_pre_ot_notify->dev, "pre_ot_int_thr_loc_sel2_reg[0x%x]: 0x%x\n",
			   info->pre_ot_int_thr_loc_sel2_reg, val);
#endif
		if (ret)
			dev_notice(l_pre_ot_notify->dev, "Failed to select THR_LOC_SEL2, addr:0x%x, ret:%d\n",
				   info->pre_ot_int_thr_loc_sel2_reg, ret);
	}
	pre_ot_unlock(usid, false);
}

static void pre_ot_int_deb_sel(uint8_t usid, uint32_t fall_deb, uint32_t rise_deb,
			       uint32_t below_bypass, uint32_t over_bypass)
{
	struct pmic_pre_ot_notify *l_pre_ot_notify = pre_ot_notify[usid];
	const struct pmic_pre_ot_info *info = l_pre_ot_notify->info;
	int ret;
#if PRE_OT_DBG
	unsigned int val = 0;
#endif

	pre_ot_unlock(usid, true);
	if (info->pre_ot_int_fall_deb_sel_reg) {
		ret = regmap_update_bits(l_pre_ot_notify->regmap,
					 info->pre_ot_int_fall_deb_sel_reg,
					 info->pre_ot_int_fall_deb_sel_mask,
					 fall_deb << info->pre_ot_int_fall_deb_sel_shift);
#if PRE_OT_DBG
		regmap_read(l_pre_ot_notify->regmap, info->pre_ot_int_fall_deb_sel_reg, &val);
		dev_notice(l_pre_ot_notify->dev, "pre_ot_int_fall_deb_sel_reg[0x%x]: 0x%x\n",
			   info->pre_ot_int_fall_deb_sel_reg, val);
#endif
		if (ret)
			dev_notice(l_pre_ot_notify->dev, "Failed to select FALL_DEB_SEL, addr:0x%x, ret:%d\n",
				   info->pre_ot_int_fall_deb_sel_reg, ret);
	}
	if (info->pre_ot_int_rise_deb_sel_reg) {
		ret = regmap_update_bits(l_pre_ot_notify->regmap,
					 info->pre_ot_int_rise_deb_sel_reg,
					 info->pre_ot_int_rise_deb_sel_mask,
					 rise_deb << info->pre_ot_int_rise_deb_sel_shift);
#if PRE_OT_DBG
		regmap_read(l_pre_ot_notify->regmap, info->pre_ot_int_rise_deb_sel_reg, &val);
		dev_notice(l_pre_ot_notify->dev, "pre_ot_int_rise_deb_sel_reg[0x%x]: 0x%x\n",
				info->pre_ot_int_rise_deb_sel_reg, val);
#endif
		if (ret)
			dev_notice(l_pre_ot_notify->dev, "Failed to select RISE_DEB_SEL, addr:0x%x, ret:%d\n",
					info->pre_ot_int_rise_deb_sel_reg, ret);
	}
	if (info->pre_ot_int_below_deb_bypass_reg) {
		ret = regmap_update_bits(l_pre_ot_notify->regmap,
					 info->pre_ot_int_below_deb_bypass_reg,
					 info->pre_ot_int_below_deb_bypass_mask,
					 below_bypass << info->pre_ot_int_below_deb_bypass_shift);
#if PRE_OT_DBG
		regmap_read(l_pre_ot_notify->regmap, info->pre_ot_int_below_deb_bypass_reg, &val);
		dev_notice(l_pre_ot_notify->dev, "pre_ot_int_below_deb_bypass_reg[0x%x]: 0x%x\n",
			   info->pre_ot_int_below_deb_bypass_reg, val);
#endif
		if (ret)
			dev_notice(l_pre_ot_notify->dev, "Failed to select BELOW_DEB_BYPASS, addr:0x%x, ret:%d\n",
				   info->pre_ot_int_below_deb_bypass_reg, ret);
	}
	if (info->pre_ot_int_over_deb_bypass_reg) {
		ret = regmap_update_bits(l_pre_ot_notify->regmap,
					 info->pre_ot_int_over_deb_bypass_reg,
					 info->pre_ot_int_over_deb_bypass_mask,
					 over_bypass << info->pre_ot_int_over_deb_bypass_shift);
#if PRE_OT_DBG
		regmap_read(l_pre_ot_notify->regmap, info->pre_ot_int_over_deb_bypass_reg, &val);
		dev_notice(l_pre_ot_notify->dev, "pre_ot_int_over_deb_bypass_reg[0x%x]: 0x%x\n",
				info->pre_ot_int_over_deb_bypass_reg, val);
#endif
		if (ret)
			dev_notice(l_pre_ot_notify->dev, "Failed to select OVER_DEB_BYPASS, addr:0x%x, ret:%d\n",
					info->pre_ot_int_over_deb_bypass_reg, ret);
	}
	pre_ot_unlock(usid, false);
}

static void enable_pre_ot_comp(uint8_t usid, uint32_t comp1_en, uint32_t comp2_en,
			       uint32_t comp3_en, uint32_t comp4_en)
{
	struct pmic_pre_ot_notify *l_pre_ot_notify = pre_ot_notify[usid];
	const struct pmic_pre_ot_info *info = l_pre_ot_notify->info;
	int ret = 0;
#if PRE_OT_DBG
	unsigned int val = 0;
#endif

	pre_ot_unlock(usid, true);
	if (info->pre_ot_int_comp1_en_reg) {
		ret = regmap_update_bits(l_pre_ot_notify->regmap,
					 info->pre_ot_int_comp1_en_reg,
					 info->pre_ot_int_comp1_en_mask,
					 comp1_en << info->pre_ot_int_comp1_en_shift);
#if PRE_OT_DBG
		regmap_read(l_pre_ot_notify->regmap, info->pre_ot_int_comp1_en_reg, &val);
		dev_notice(l_pre_ot_notify->dev, "pre_ot_int_comp1_en_reg[0x%x]: 0x%x\n",
			   info->pre_ot_int_comp1_en_reg, val);
#endif
		if (ret)
			dev_notice(l_pre_ot_notify->dev, "Failed to enable PRE_OT_COMP1_EN, addr:0x%x, ret:%d\n",
				   info->pre_ot_int_comp1_en_reg, ret);
	}
	if (info->pre_ot_int_comp2_en_reg) {
		ret = regmap_update_bits(l_pre_ot_notify->regmap,
					 info->pre_ot_int_comp2_en_reg,
					 info->pre_ot_int_comp2_en_mask,
					 comp2_en << info->pre_ot_int_comp2_en_shift);
#if PRE_OT_DBG
		regmap_read(l_pre_ot_notify->regmap, info->pre_ot_int_comp2_en_reg, &val);
		dev_notice(l_pre_ot_notify->dev, "pre_ot_int_comp2_en_reg[0x%x]: 0x%x\n",
			   info->pre_ot_int_comp2_en_reg, val);
#endif
		if (ret)
			dev_notice(l_pre_ot_notify->dev, "Failed to enable PRE_OT_COMP2_EN, addr:0x%x, ret:%d\n",
				   info->pre_ot_int_comp2_en_reg, ret);
	}
	if (info->pre_ot_int_comp3_en_reg) {
		ret = regmap_update_bits(l_pre_ot_notify->regmap,
					 info->pre_ot_int_comp3_en_reg,
					 info->pre_ot_int_comp3_en_mask,
					 comp3_en << info->pre_ot_int_comp3_en_shift);
#if PRE_OT_DBG
		regmap_read(l_pre_ot_notify->regmap, info->pre_ot_int_comp3_en_reg, &val);
		dev_notice(l_pre_ot_notify->dev, "pre_ot_int_comp3_en_reg[0x%x]: 0x%x\n",
			   info->pre_ot_int_comp3_en_reg, val);
#endif
		if (ret)
			dev_notice(l_pre_ot_notify->dev, "Failed to enable PRE_OT_COMP3_EN, addr:0x%x, ret:%d\n",
				   info->pre_ot_int_comp3_en_reg, ret);
	}
	if (info->pre_ot_int_comp4_en_reg) {
		ret = regmap_update_bits(l_pre_ot_notify->regmap,
					 info->pre_ot_int_comp4_en_reg,
					 info->pre_ot_int_comp4_en_mask,
					 comp4_en << info->pre_ot_int_comp4_en_shift);
#if PRE_OT_DBG
		regmap_read(l_pre_ot_notify->regmap, info->pre_ot_int_comp4_en_reg, &val);
		dev_notice(l_pre_ot_notify->dev, "pre_ot_int_comp4_en_reg[0x%x]: 0x%x\n",
			   info->pre_ot_int_comp4_en_reg, val);
#endif
		if (ret)
			dev_notice(l_pre_ot_notify->dev, "Failed to enable PRE_OT_COMP4_EN, addr:0x%x, ret:%d\n",
				   info->pre_ot_int_comp4_en_reg, ret);
	}
	pre_ot_unlock(usid, false);
}

static int pre_ot_thres_set(uint8_t usid, uint32_t pre_ot_sel)
{
	struct pmic_pre_ot_notify *l_pre_ot_notify = pre_ot_notify[usid];
	const struct pmic_pre_ot_info *info = l_pre_ot_notify->info;
	int ret = 0;
#if PRE_OT_DBG
	unsigned int val = 0;
#endif

	pre_ot_unlock(usid, true);
	if (info->pre_ot_int_pre_ot_sel_reg) {
		ret = regmap_update_bits(l_pre_ot_notify->regmap,
					 info->pre_ot_int_pre_ot_sel_reg,
					 info->pre_ot_int_pre_ot_sel_mask,
					 pre_ot_sel << info->pre_ot_int_pre_ot_sel_shift);
#if PRE_OT_DBG
		regmap_read(l_pre_ot_notify->regmap, info->pre_ot_int_pre_ot_sel_reg, &val);
		dev_notice(l_pre_ot_notify->dev, "pre_ot_int_pre_ot_sel_reg[0x%x]: 0x%x\n",
			   info->pre_ot_int_pre_ot_sel_reg, val);
#endif
		if (ret)
			dev_notice(l_pre_ot_notify->dev, "Failed to select PRE_OT_SEL, addr:0x%x, ret:%d\n",
				   info->pre_ot_int_pre_ot_sel_reg, ret);
	} else {
		pre_ot_unlock(usid, false);
		dev_notice(l_pre_ot_notify->dev, "no pre_ot_int_pre_ot_sel_reg\n");
		return -EINVAL;
	}
	pre_ot_unlock(usid, false);
	return ret;
}

int pre_ot_thres_get(uint8_t usid, uint32_t *pre_ot_sel)
{
	struct pmic_pre_ot_notify *l_pre_ot_notify = pre_ot_notify[usid];
	const struct pmic_pre_ot_info *info = l_pre_ot_notify->info;
	int ret = 0;
	unsigned int val = 0;

	pre_ot_unlock(usid, true);
	if (info->pre_ot_int_pre_ot_sel_reg) {
		regmap_read(l_pre_ot_notify->regmap, info->pre_ot_int_pre_ot_sel_reg, &val);
		dev_notice(l_pre_ot_notify->dev, "pre_ot_int_pre_ot_sel_reg[0x%x]: 0x%x\n",
			   info->pre_ot_int_pre_ot_sel_reg, val);
		if (ret)
			dev_notice(l_pre_ot_notify->dev, "Failed to select PRE_OT_SEL, addr:0x%x, ret:%d\n",
				   info->pre_ot_int_pre_ot_sel_reg, ret);
		else
			l_pre_ot_notify->pre_ot_thres = pre_ot_sel;
	} else {
		pre_ot_unlock(usid, false);
		dev_notice(l_pre_ot_notify->dev, "no pre_ot_int_pre_ot_sel_reg\n");
		return -EINVAL;
	}
	pre_ot_unlock(usid, false);
	return ret;
}
EXPORT_SYMBOL(pre_ot_thres_get);

static irqreturn_t pre_ot_f_int_handler(int irq, void *data)
{
	struct pmic_pre_ot_notify *l_pre_ot_notify = data;
	unsigned int event;

	if (!l_pre_ot_notify)
		return IRQ_HANDLED;

	mutex_lock(&l_pre_ot_notify->lock);

	if (irq == l_pre_ot_notify->falling_irq_num)
		event = EVENT_PRE_OT_F | (l_pre_ot_notify->usid << 8) | l_pre_ot_notify->pre_ot_vthl;
	else {
		dev_notice(l_pre_ot_notify->dev, "no compatible falling event, irq:[%d]\n", irq);
		mutex_unlock(&l_pre_ot_notify->lock);
		return IRQ_HANDLED;
	}
	blocking_notifier_call_chain(&pre_ot_notifier_list, event, NULL);
	dev_notice(l_pre_ot_notify->dev, "event: falling [%d]\n",
		   *(l_pre_ot_notify->pre_ot_thres));
	/* set to vthh */
	l_pre_ot_notify->pre_ot_thres = &l_pre_ot_notify->pre_ot_vthh;
	pre_ot_thres_set(l_pre_ot_notify->usid, *(l_pre_ot_notify->pre_ot_thres));

	pre_ot_en(l_pre_ot_notify->usid, true);

	mutex_unlock(&l_pre_ot_notify->lock);

	return IRQ_HANDLED;
}

static irqreturn_t pre_ot_r_int_handler(int irq, void *data)
{
	struct pmic_pre_ot_notify *l_pre_ot_notify = data;
	unsigned int event;

	if (!l_pre_ot_notify)
		return IRQ_HANDLED;

	mutex_lock(&l_pre_ot_notify->lock);

	if (irq == l_pre_ot_notify->rising_irq_num)
		event = EVENT_PRE_OT_R | (l_pre_ot_notify->usid << 8) | l_pre_ot_notify->pre_ot_vthh;
	else {
		dev_notice(l_pre_ot_notify->dev, "no compatible rising event, irq:[%d]\n", irq);
		mutex_unlock(&l_pre_ot_notify->lock);
		return IRQ_HANDLED;
	}
	blocking_notifier_call_chain(&pre_ot_notifier_list, event, NULL);
	dev_notice(l_pre_ot_notify->dev, "event: rising [%d]\n",
		   *(l_pre_ot_notify->pre_ot_thres));

	/* thermal team only need to know over thermal event, so we don't need to transmit fall event */
	if (l_pre_ot_notify->pre_ot_fall_en) {
		/* set to vthl */
		l_pre_ot_notify->pre_ot_thres = &l_pre_ot_notify->pre_ot_vthl;
		pre_ot_thres_set(l_pre_ot_notify->usid, *(l_pre_ot_notify->pre_ot_thres));

		pre_ot_en(l_pre_ot_notify->usid, false);
	}

	mutex_unlock(&l_pre_ot_notify->lock);

	return IRQ_HANDLED;
}

static int pmic_pre_ot_parse_dt(struct device *dev, struct pmic_pre_ot_notify *data)
{
	struct device_node *node_parent, *pre_ot_np;
	uint32_t thr_loc_sel1, thr_loc_sel2, pre_ot1_en, pre_ot2_en;
	uint32_t fall_deb_sel, rise_deb_sel, below_bypass, over_bypass;
	uint32_t comp1_en, comp2_en, comp3_en, comp4_en;
	uint32_t reg[2] = {0};
	int ret = 0;

	if (!dev || !dev->of_node || !dev->parent->of_node)
		return -ENODEV;
	node_parent = dev->parent->of_node;
	pre_ot_np = dev->of_node;

	ret = of_property_read_u32_array(node_parent, "reg", reg, 2);
	if (ret) {
		dev_info(dev, "%s does not have 'reg' property\n", __func__);
		return -EINVAL;
	}

	if (reg[1] != SPMI_USID) {
		dev_info(dev, "%s node contains unsupported 'reg' entry\n", __func__);
		return -EINVAL;
	}

	if ((reg[0] >= SPMI_MAX_SLAVE_ID) || (reg[0] <= 0)) {
		dev_info(dev, "%s invalid usid=%d\n", __func__, reg[0]);
		return -EINVAL;
	}

	data->usid = (uint8_t) reg[0];
	pre_ot_notify[data->usid] = data;
	dev_info(dev, "success to create slave-%d pre ot node\n", data->usid);

	ret = of_property_read_u32(pre_ot_np, "pre-ot-int-thr-loc-sel1", &thr_loc_sel1);
	ret |= of_property_read_u32(pre_ot_np, "pre-ot-int-thr-loc-sel2", &thr_loc_sel2);
	if (ret)
		dev_notice(dev, "[%s] failed to read pre-ot-thr-loc-sel\n", __func__);
	else
		pre_ot_int_thr_loc_sel(data->usid, thr_loc_sel1, thr_loc_sel2);

	ret = of_property_read_u32(pre_ot_np, "pre-ot-int-pre-ot1-en", &pre_ot1_en);
	ret |= of_property_read_u32(pre_ot_np, "pre-ot-int-pre-ot2-en", &pre_ot2_en);
	if (ret)
		dev_notice(dev, "[%s] failed to read pre-ot-int-pre-ot-en\n", __func__);
	else
		enable_pre_ot_int(data->usid, pre_ot1_en, pre_ot2_en);

	ret = of_property_read_u32(pre_ot_np, "pre-ot-int-vthh", &data->pre_ot_vthh);
	ret |= of_property_read_u32(pre_ot_np, "pre-ot-int-vthl", &data->pre_ot_vthl);
	if (ret) {
		dev_notice(dev, "[%s] failed to read pre-ot-int-vth\n", __func__);
		return -EINVAL;
	}
	/* Set the pre-ot threshold to check the over condition first */
	data->pre_ot_thres = &data->pre_ot_vthh;
	pre_ot_thres_set(data->usid, *(data->pre_ot_thres));

	ret = of_property_read_u32(pre_ot_np, "pre-ot-int-fall-deb-sel", &fall_deb_sel);
	ret |= of_property_read_u32(pre_ot_np, "pre-ot-int-rise-deb-sel", &rise_deb_sel);
	ret |= of_property_read_u32(pre_ot_np, "pre-ot-int-below-deb-bypass", &below_bypass);
	ret |= of_property_read_u32(pre_ot_np, "pre-ot-int-over-deb-bypass", &over_bypass);
	if (ret) {
		dev_notice(data->dev,
			   "[%s] failed to read pre-ot-int-deb-sel or pre-ot-int-deb-bypass\n", __func__);
	} else
		pre_ot_int_deb_sel(data->usid, fall_deb_sel, rise_deb_sel, below_bypass, over_bypass);

	ret = of_property_read_u32(pre_ot_np, "pre-ot-rise-en", &data->pre_ot_rise_en);
	ret |= of_property_read_u32(pre_ot_np, "pre-ot-fall-en", &data->pre_ot_fall_en);
	if (ret) {
		dev_notice(data->dev,
			   "[%s] failed to read pre-ot-rise-en or pre-ot-fall-en\n", __func__);
	}

	ret = of_property_read_u32(pre_ot_np, "pre-ot-comp1-en", &comp1_en);
	ret |= of_property_read_u32(pre_ot_np, "pre-ot-comp2-en", &comp2_en);
	ret |= of_property_read_u32(pre_ot_np, "pre-ot-comp3-en", &comp3_en);
	ret |= of_property_read_u32(pre_ot_np, "pre-ot-comp4-en", &comp4_en);
	if (ret)
		dev_notice(data->dev, "[%s] failed to read pre-ot-compx-en\n", __func__);
	enable_pre_ot_comp(data->usid, comp1_en, comp2_en, comp3_en, comp4_en);

	return ret;
}

static int pmic_pre_ot_notify_probe(struct platform_device *pdev)
{
	struct pmic_pre_ot_notify *data;
	const struct pmic_pre_ot_info *info;
	int ret, irq, i;
	static const char * const pre_ot_int[] = {"PRE_OT_R", "PRE_OT_F"};

	data = devm_kzalloc(&pdev->dev, sizeof(struct pmic_pre_ot_notify), GFP_KERNEL);
	if (!data)
		return -ENOMEM;

	info = of_device_get_match_data(&pdev->dev);
	if (!info) {
		dev_notice(&pdev->dev, "no platform data\n");
		return -EINVAL;
	}
	data->dev = &pdev->dev;
	data->info = info;
	data->regmap = dev_get_regmap(pdev->dev.parent, NULL);
	if (!data->regmap) {
		dev_notice(&pdev->dev, "failed to get regmap\n");
		return -ENODEV;
	}

	mutex_init(&data->lock);
	ret = pmic_pre_ot_parse_dt(&pdev->dev, data);
	if (ret)
		dev_notice(&pdev->dev, "parse lvsys DT failed, ret:%d\n", ret);

	for (i = 0; i < 2; i++) {
		irq = platform_get_irq_byname_optional(pdev, pre_ot_int[i]);
		if (irq < 0) {
			dev_notice(&pdev->dev, "failed to get %s irq, ret:%d\n", pre_ot_int[i], irq);
			return irq;
		}
		if (strstr(pre_ot_int[i], "_F")) {
#if PRE_OT_DBG
			pr_info("%s falling pre_ot_int[%d]: %s matched\n",
				__func__, i, pre_ot_int[i]);
#endif
			if (data->pre_ot_fall_en) {
				data->falling_irq_num = irq;
				ret = devm_request_threaded_irq(&pdev->dev, irq, NULL,
								pre_ot_f_int_handler, IRQF_ONESHOT,
								pre_ot_int[i], data);
			} else
				pr_info("%s pre_ot_fall_en is disabled\n", __func__);
		} else if (strstr(pre_ot_int[i], "_R")) {
#if PRE_OT_DBG
			pr_info("%s rising pre_ot_int[%d]: %s matched\n",
				__func__, i, pre_ot_int[i]);
#endif
			if (data->pre_ot_rise_en) {
				data->rising_irq_num = irq;
				ret = devm_request_threaded_irq(&pdev->dev, irq, NULL,
								pre_ot_r_int_handler, IRQF_ONESHOT,
								pre_ot_int[i], data);
			} else
				pr_info("%s pre_ot_rise_en is disabled\n", __func__);
		} else
			dev_notice(&pdev->dev, "failed to match pre_ot_int[%d]: %s\n", i, pre_ot_int[i]);
		if (ret < 0) {
			dev_notice(&pdev->dev, "failed to request %s irq, ret:%d\n", pre_ot_int[i], ret);
			return ret;
		}
	}
	/* WA for below_en_rg enabled after request irq */
	pre_ot_en(data->usid, true);

	return 0;
}

static const struct of_device_id pmic_pre_ot_notify_of_match[] = {
	{
		.compatible = "mediatek,mt6661-4-pre-ot-notify",
		.data = &mt6661_pre_ot_info,
	}, {
		.compatible = "mediatek,mt6661-3-pre-ot-notify",
		.data = &mt6661_pre_ot_info,
	}, {
		.compatible = "mediatek,mt6661-5-pre-ot-notify",
		.data = &mt6661_pre_ot_info,
	}, {
		.compatible = "mediatek,mt6661-6-pre-ot-notify",
		.data = &mt6661_pre_ot_info,
	}, {
		.compatible = "mediatek,mt6667-7-pre-ot-notify",
		.data = &mt6667_pre_ot_info,
	}, {
		.compatible = "mediatek,mt6667-8-pre-ot-notify",
		.data = &mt6667_pre_ot_info,
	}, {
		.compatible = "mediatek,mt6667-12-pre-ot-notify",
		.data = &mt6667_pre_ot_info,
	}, {
		.compatible = "mediatek,mt6667-13-pre-ot-notify",
		.data = &mt6667_pre_ot_info,
	}, {
		/* sentinel */
	}
};
MODULE_DEVICE_TABLE(of, pmic_pre_ot_notify_of_match);

static struct platform_driver pmic_pre_ot_notify_driver = {
	.driver = {
		.name = "pmic_pre_ot_notify",
		.of_match_table = pmic_pre_ot_notify_of_match,
	},
	.probe	= pmic_pre_ot_notify_probe,
};
module_platform_driver(pmic_pre_ot_notify_driver);

MODULE_AUTHOR("Kuan-lin Wang <kuan-lin.wang@mediatek.com>");
MODULE_DESCRIPTION("MTK pmic pre ot notify driver");
MODULE_LICENSE("GPL");
