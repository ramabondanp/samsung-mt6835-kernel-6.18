// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2026 MediaTek Inc.
 * Author: Qiqi Wang <qiqi.wang@mediatek.com>
 */

#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/clk.h>
#include <linux/io.h>
#include <linux/mfd/syscon.h>
#include <linux/slab.h>
#include <linux/delay.h>
#include <linux/clkdev.h>
#include <linux/module.h>
#include <linux/sched/clock.h>
#include <linux/arm-smccc.h>
#include <linux/time64.h>
#include <linux/timekeeping.h>
#include <linux/clk-provider.h>
#include <linux/slab.h>
#include <linux/soc/mediatek/mtk_sip_svc.h>

#include "clk-smc-provider.h"
#include "clk_smc.h"

static bool is_registered;

static inline struct mtk_clk_mux *to_mtk_clk_mux(struct clk_hw *hw)
{
	return container_of(hw, struct mtk_clk_mux, hw);
}

static inline struct mtk_clk_mux_ivi *to_mtk_clk_mux_ivi(struct clk_hw *hw)
{
	return container_of(hw, struct mtk_clk_mux_ivi, hw);
}

static int mtk_clk_mux_fenc_is_enabled(struct clk_hw *hw)
{
	FPGA_SIMULATION_RET1(FPGA_SIM, clk_hw_get_name(hw));

	struct mtk_clk_mux_ivi *mux = to_mtk_clk_mux_ivi(hw);
	u32 val = 0;

	if (!is_registered)
		return 0;

	regmap_read(mux->regmap, mux->data->fenc_sta_mon_ofs, &val);

	return (val & BIT(mux->data->fenc_shift)) != 0;
}

static u8 mtk_clk_mux_get_parent(struct clk_hw *hw)
{
	struct mtk_clk_mux *mux = to_mtk_clk_mux(hw);
	u32 mask = GENMASK(mux->data->mux_width - 1, 0);
	u32 val = 0;

	regmap_read(mux->regmap, mux->data->mux_ofs, &val);
	val = (val >> mux->data->mux_shift) & mask;

	return val;
}

static int __mtk_clk_mux_set_parent_lock(struct clk_hw *hw, u8 index, bool setclr, bool upd, u32 cksta_delay_us)
{
	struct mtk_clk_mux *mux = to_mtk_clk_mux(hw);
	struct clk_hw *qs_hw;
	u32 mask = GENMASK(mux->data->mux_width - 1, 0);
	u32 val = 0, orig = 0, new = 0;
	unsigned long flags = 0;
	bool qs_pll_need_off = false;
	int ret = 0, i = 0;

	if (mux->lock)
		spin_lock_irqsave(mux->lock, flags);
	else
		__acquire(mux->lock);

	if (setclr) {
		regmap_read(mux->regmap, mux->data->mux_ofs, &orig);

		new = (orig & ~(mask << mux->data->mux_shift))
				| (index << mux->data->mux_shift);

		if (new != orig) {
			if ((mux->flags & CLK_ENABLE_QUICK_SWITCH) == CLK_ENABLE_QUICK_SWITCH) {
				new = mux->data->qs_shift;

				qs_hw = clk_hw_get_parent_by_index(hw, new);
				if (!qs_hw) {
					pr_notice("qs_hw is null, index = %d\n", new);
					ret = -EFAULT;
					goto null_pointer_error;
				}
				qs_hw = clk_hw_get_parent(qs_hw);
				if (!qs_hw) {
					pr_err("qs_hw is null\n");
					ret = -EFAULT;
					goto null_pointer_error;
				}

				if (!mtk_hwv_pll_is_on(qs_hw)) {
					/* mainpll2 enable for quick switch */
					mtk_hwv_pll_on(qs_hw);
					qs_pll_need_off = true;
				}
			}

			if ((mux->flags & CLK_ENABLE_MERGE_CONTROL) == CLK_ENABLE_MERGE_CONTROL) {
				ret = sp_merge_clk_control(mux, index, mask);
			} else {
				regmap_write(mux->regmap, mux->data->clr_ofs,
						mask << mux->data->mux_shift);
				regmap_write(mux->regmap, mux->data->set_ofs,
						index << mux->data->mux_shift);
			}
		}

		if (upd)
			if ((mux->flags & CLK_ENABLE_MERGE_CONTROL) != CLK_ENABLE_MERGE_CONTROL)
				regmap_write(mux->regmap, mux->data->upd_ofs,
						BIT(mux->data->upd_shift));

		if (qs_pll_need_off && (mux->flags & CLK_ENABLE_QUICK_SWITCH)
				== CLK_ENABLE_QUICK_SWITCH) {
			/* mainpll2 disable for quick switch */
			mtk_hwv_pll_off(qs_hw);
		}
	} else
		regmap_update_bits(mux->regmap, mux->data->mux_ofs,
			mask << mux->data->mux_shift,
			index << mux->data->mux_shift);

	if (mux->data->chk_ofs) {
		i = 0;
		while (1) {
			regmap_read(mux->regmap, mux->data->chk_ofs, &val);

			if ((val & BIT(mux->data->chk_shift)) == 0)
				break;

			if (i < MTK_WAIT_SET_PARENT_CNT)
				udelay(MTK_WAIT_SET_PARENT_US);
			else {
				pr_notice("%s: %s err caused by cksta busy, ori:%x, nex:%x, clksrc index: %u\n",
						__func__, mux->data->name, orig, new, index);
				mtk_clk_notify(mux->regmap, NULL, clk_hw_get_name(hw),
					mux->data->chk_ofs, 0,
					mux->data->chk_shift, CLK_EVT_SET_PARENT_ERR);
			}
			i++;
		}
	} else if (cksta_delay_us) {
		// Delay to ensure clk stability after switch
		udelay(cksta_delay_us);
	}

null_pointer_error:
	if (mux->lock)
		spin_unlock_irqrestore(mux->lock, flags);
	else
		__release(mux->lock);

	return ret;
}

static int mtk_clk_mux_set_parent_setclr_upd_lock(struct clk_hw *hw, u8 index)
{
	return __mtk_clk_mux_set_parent_lock(hw, index, true, true, 0);
}

static int mtk_clk_mux_set_parent_setclr_upd_lock_fenc_delay(struct clk_hw *hw, u8 index)
{
	// For FENC mux missing CKSTA reg, requires adding delay to ensure clk ready.
	return __mtk_clk_mux_set_parent_lock(hw, index, true, true, MTK_FENC_SET_PARENT_WAIT_US);
}

static int mtk_clk_mux_determine_rate_dummy(struct clk_hw *hw, struct clk_rate_request *req)
{
	return 0;
}

static int mtk_clk_mux_smc_enable(struct clk_hw *hw)
{
	FPGA_SIMULATION_RET0(FPGA_SIM, clk_hw_get_name(hw));

	struct mtk_clk_mux_ivi *mux = to_mtk_clk_mux_ivi(hw);
	unsigned long flags = 0;
	struct arm_smccc_res ares;
	int ret = 0;

	if (mux->lock)
		spin_lock_irqsave(mux->lock, flags);
	else
		__acquire(mux->lock);

	arm_smccc_smc(MTK_SIP_KERNEL_HWCCF_CONTROL, MTK_KERNEL_OP_CLOCK_CTRL, CLK_SMC_CMD(VM_NUM, CLK_OPS,
		CLK_ID(mux->pvd_id, mux->id), CLK_EN), 0x0, 0, 0, 0, 0, &ares);
	ret = ares.a2;
	if (ret) {
		pr_info("%s %s smc_cmd:0x%llx, ret:%d\n", __func__, clk_hw_get_name(hw),
			CLK_SMC_CMD(VM_NUM, 1, CLK_ID(mux->pvd_id, mux->id), CLK_EN), ret);
	}

	if (mux->lock)
		spin_unlock_irqrestore(mux->lock, flags);
	else
		__release(mux->lock);

	return 0;
}

static void mtk_clk_mux_smc_disable(struct clk_hw *hw)
{
	FPGA_SIMULATION_RNULL(FPGA_SIM, clk_hw_get_name(hw));

	struct mtk_clk_mux_ivi *mux = to_mtk_clk_mux_ivi(hw);
	struct arm_smccc_res ares;
	int ret = 0;

	arm_smccc_smc(MTK_SIP_KERNEL_HWCCF_CONTROL, MTK_KERNEL_OP_CLOCK_CTRL, CLK_SMC_CMD(VM_NUM, CLK_OPS,
		CLK_ID(mux->pvd_id, mux->id), CLK_DIS), 0x0, 0, 0, 0, 0, &ares);
	ret = ares.a2;
	if (ret)
		pr_info("%s %s smc_cmd:0x%llx, ret:%d\n", __func__, clk_hw_get_name(hw),
			CLK_SMC_CMD(VM_NUM, 1, CLK_ID(mux->pvd_id, mux->id), CLK_DIS), ret);
}

static int __cg_enable_hwv_smc(struct clk_hw *hw, bool inv)
{
	struct mtk_clk_gate_ivi *cg = to_mtk_clk_gate_ivi(hw);
	u32 val = 0;
	struct arm_smccc_res ares;
	int ret = 0;

	if (cg->flags & HWV_CHK_VCP_READY)
		mtk_clk_polling_vcp_ready();

	if (cg->flags & CLK_EN_MM_INFRA_PWR)
		mtk_clk_mminfra_hwv_power_ctrl(true);

	do {
		arm_smccc_smc(MTK_SIP_KERNEL_HWCCF_CONTROL, MTK_KERNEL_OP_CLOCK_CTRL,
			CLK_SMC_CMD(VM_NUM, CLK_OPS, CLK_ID(cg->pvd_id, cg->id), CLK_EN),
			0x0, 0, 0, 0, 0, &ares);
		ret = ares.a2;
	}while (ret == -EBUSY);

	if (ret == -ETIMEOUT)
		goto hwv_fail;

	mtk_clk_notify(cg->regmap, cg->hwv_regmap, clk_hw_get_name(hw),
			cg->sta_ofs, (cg->hwv_set_ofs / MTK_HWV_ID_OFS),
			cg->bit, CLK_EVT_HWV_CG_CHK_PWR);

	if (cg->flags & CLK_EN_MM_INFRA_PWR)
		mtk_clk_mminfra_hwv_power_ctrl(false);

	return 0;

hwv_fail:
	regmap_read(cg->regmap, cg->hwv_sta_ofs, &val);
	pr_info("%s cg enable timeout(%x)\n", clk_hw_get_name(hw), val);

	mtk_clk_notify(cg->regmap, cg->hwv_regmap, clk_hw_get_name(hw),
			cg->sta_ofs, (cg->hwv_set_ofs / MTK_HWV_ID_OFS),
			cg->bit, CLK_EVT_HWV_CG_TIMEOUT);
	if (cg->flags & CLK_EN_MM_INFRA_PWR)
		mtk_clk_mminfra_hwv_power_ctrl(false);

	return -EBUSY;
}

static void mtk_cg_disable_hwv_smc(struct clk_hw *hw)
{
	struct mtk_clk_gate_ivi *cg = to_mtk_clk_gate_ivi(hw);
	struct arm_smccc_res ares;
	u32 val;
	int ret = 0;

	if (cg->flags & HWV_CHK_VCP_READY)
		mtk_clk_polling_vcp_ready();

	if (cg->flags & CLK_EN_MM_INFRA_PWR)
		mtk_clk_mminfra_hwv_power_ctrl(true);

	do {
		arm_smccc_smc(MTK_SIP_KERNEL_HWCCF_CONTROL, MTK_KERNEL_OP_CLOCK_CTRL,
			CLK_SMC_CMD(VM_NUM, CLK_OPS, CLK_ID(cg->pvd_id, cg->id), CLK_DIS),
			0x0, 0, 0, 0, 0, &ares);
		ret = ares.a2;
	}while (ret == -EBUSY);

	if (ret == -ETIMEOUT)
		goto hwv_fail;

	mtk_clk_notify(cg->regmap, cg->hwv_regmap, clk_hw_get_name(hw),
			cg->sta_ofs, (cg->hwv_set_ofs / MTK_HWV_ID_OFS),
			cg->bit, CLK_EVT_HWV_CG_CHK_PWR);

	mtk_clk_notify(NULL, NULL, clk_hw_get_name(hw), 0, 0, 0, CLK_EVT_CLK_TRACE);

	if (cg->flags & CLK_EN_MM_INFRA_PWR)
		mtk_clk_mminfra_hwv_power_ctrl(false);

	return;

hwv_fail:
	regmap_read(cg->regmap, cg->sta_ofs, &val);
	pr_info("%s cg unprepare timeout(0x%x)\n", clk_hw_get_name(hw), val);

	mtk_clk_notify(cg->regmap, cg->hwv_regmap, clk_hw_get_name(hw),
			cg->sta_ofs, (cg->hwv_set_ofs / MTK_HWV_ID_OFS),
			cg->bit, CLK_EVT_HWV_CG_TIMEOUT);
	if (cg->flags & CLK_EN_MM_INFRA_PWR)
		mtk_clk_mminfra_hwv_power_ctrl(false);
}

static int mtk_cg_enable_smc(struct clk_hw *hw)
{
	struct mtk_clk_gate_ivi *cg = to_mtk_clk_gate_ivi(hw);
	struct arm_smccc_res ares;
	int ret = 0;

	arm_smccc_smc(MTK_SIP_KERNEL_HWCCF_CONTROL, MTK_KERNEL_OP_CLOCK_CTRL, CLK_SMC_CMD(VM_NUM, CLK_OPS,
		CLK_ID(cg->pvd_id, cg->id), CLK_EN), 0x0, 0, 0, 0, 0, &ares);
	ret = ares.a2;
	if (ret) {
		pr_info("%s %s smc_cmd:0x%llx, ret:%d\n", __func__, clk_hw_get_name(hw),
			CLK_SMC_CMD(VM_NUM, 1, CLK_ID(cg->pvd_id, cg->id), CLK_EN), ret);
	}

	mtk_clk_notify(NULL, NULL, clk_hw_get_name(hw), 0, 1, 0, CLK_EVT_CLK_TRACE);

	return ret;
}

static void mtk_cg_disable_smc(struct clk_hw *hw)
{
	struct mtk_clk_gate_ivi *cg = to_mtk_clk_gate_ivi(hw);
	struct arm_smccc_res ares;
	int ret = 0;

	arm_smccc_smc(MTK_SIP_KERNEL_HWCCF_CONTROL, MTK_KERNEL_OP_CLOCK_CTRL, CLK_SMC_CMD(VM_NUM, CLK_OPS,
		CLK_ID(cg->pvd_id, cg->id), CLK_DIS), 0x0, 0, 0, 0, 0, &ares);
	ret = ares.a2;
	if (ret)
		pr_info("%s %s warning smc_cmd:0x%llx, ret:%d\n", __func__, clk_hw_get_name(hw),
			CLK_SMC_CMD(VM_NUM, CLK_OPS, CLK_ID(cg->pvd_id, cg->id), CLK_DIS), ret);

	mtk_clk_notify(NULL, NULL, clk_hw_get_name(hw), 0, 0, 0, CLK_EVT_CLK_TRACE);
}

static void mtk_cg_disable_unused_smc(struct clk_hw *hw)
{
	struct mtk_clk_gate_ivi *cg = to_mtk_clk_gate_ivi(hw);
	const char *c_n = clk_hw_get_name(hw);
	struct arm_smccc_res ares;
	int ret = 0;

	pr_notice("disable_unused - %s\n", c_n);

	arm_smccc_smc(MTK_SIP_KERNEL_HWCCF_CONTROL, MTK_KERNEL_OP_CLOCK_CTRL, CLK_SMC_CMD(VM_NUM, CLK_OPS,
		CLK_ID(cg->pvd_id, cg->id), CLK_DIS), 0x0, 0, 0, 0, 0, &ares);
	ret = ares.a2;
	if (ret)
		pr_info("%s %s warning smc_cmd:0x%llx, ret:%d\n", __func__, clk_hw_get_name(hw),
			CLK_SMC_CMD(VM_NUM, CLK_OPS, CLK_ID(cg->pvd_id, cg->id), CLK_DIS), ret);
}

static int mtk_cg_enable_hwv_smc(struct clk_hw *hw)
{
	mtk_clk_notify(NULL, NULL, clk_hw_get_name(hw), 0, 1, 0, CLK_EVT_CLK_TRACE);

	return __cg_enable_hwv_smc(hw, false);
}

static int mtk_cg_bit_is_cleared(struct clk_hw *hw)
{
	FPGA_SIMULATION_RET1(FPGA_SIM, clk_hw_get_name(hw));

	struct mtk_clk_gate_ivi *cg = to_mtk_clk_gate_ivi(hw);
	struct clk_hw *p_hw, *gp_hw;
	u32 val = 0;
	bool is_enabled = false;

	if (!is_registered)
		return 0;

	p_hw = clk_hw_get_parent(hw);
	if (p_hw) {
		gp_hw = clk_hw_get_parent(p_hw);
		if (gp_hw) {
			is_enabled = clk_hw_is_enabled(gp_hw);
			if (!is_enabled)
				return 0;
		}
	}

	regmap_read(cg->regmap, cg->sta_ofs, &val);

	val &= BIT(cg->bit);

	return val == 0;
}

static int mtk_cg_bit_is_set_null(struct clk_hw *hw)
{
	return 1;
}

static int mtk_cg_enable_null(struct clk_hw *hw)
{
	return 0;
}

static void mtk_cg_disable_null(struct clk_hw *hw)
{
}

static void mtk_cg_disable_unused_null(struct clk_hw *hw)
{
}

const struct clk_ops mtk_mux_gate_smc_delay_ops = {
	.enable = mtk_clk_mux_smc_enable,
	.disable = mtk_clk_mux_smc_disable,
	.is_enabled = mtk_clk_mux_fenc_is_enabled,
	.get_parent = mtk_clk_mux_get_parent,
	.set_parent = mtk_clk_mux_set_parent_setclr_upd_lock_fenc_delay,
	.determine_rate = mtk_clk_mux_determine_rate_dummy,
};
EXPORT_SYMBOL_GPL(mtk_mux_gate_smc_delay_ops);

const struct clk_ops mtk_mux_gate_smc_ops = {
	.enable = mtk_clk_mux_smc_enable,
	.disable = mtk_clk_mux_smc_disable,
	.is_enabled = mtk_clk_mux_fenc_is_enabled,
	.get_parent = mtk_clk_mux_get_parent,
	.set_parent = mtk_clk_mux_set_parent_setclr_upd_lock,
	.determine_rate = mtk_clk_mux_determine_rate_dummy,
};
EXPORT_SYMBOL_GPL(mtk_mux_gate_smc_ops);

const struct clk_ops mtk_mux_fenc_clr_set_upd_smc_ops = {
	.is_enabled = mtk_clk_mux_fenc_is_enabled,
	.get_parent = mtk_clk_mux_get_parent,
	.set_parent = mtk_clk_mux_set_parent_setclr_upd_lock,
	.determine_rate = mtk_clk_mux_determine_rate_dummy,
};
EXPORT_SYMBOL_GPL(mtk_mux_fenc_clr_set_upd_smc_ops);

/* ivi hyper ops */
const struct clk_ops mtk_clk_gate_ops_smc = {
	.is_prepared	= mtk_cg_bit_is_cleared,
	.enable		= mtk_cg_enable_smc,
	.disable	= mtk_cg_disable_smc,
	.disable_unused = mtk_cg_disable_unused_smc,
};
EXPORT_SYMBOL_GPL(mtk_clk_gate_ops_smc);

const struct clk_ops mtk_clk_gate_ops_hwv_smc = {
	.is_prepared	= mtk_cg_bit_is_cleared,
	.enable		= mtk_cg_enable_hwv_smc,
	.disable	= mtk_cg_disable_hwv_smc,
	.disable_unused = mtk_cg_disable_unused_smc,
};
EXPORT_SYMBOL_GPL(mtk_clk_gate_ops_hwv_smc);

const struct clk_ops mtk_clk_gate_smc_ops_null = {
	.is_prepared	= mtk_cg_bit_is_set_null,
	.enable		= mtk_cg_enable_null,
	.disable	= mtk_cg_disable_null,
	.disable_unused = mtk_cg_disable_unused_null,
};
EXPORT_SYMBOL(mtk_clk_gate_smc_ops_null);

static struct clk *mtk_clk_register_mux_ivi(const struct mtk_mux_ivi *mux,
				 struct regmap *regmap,
				 struct regmap *hw_voter_regmap,
				 spinlock_t *lock)
{
	struct mtk_clk_mux_ivi *clk_mux;
	struct clk_init_data init = {};
	struct clk *clk;

	clk_mux = kzalloc(sizeof(*clk_mux), GFP_KERNEL);
	if (!clk_mux)
		return ERR_PTR(-ENOMEM);

	init.name = mux->name;
	init.flags = mux->flags;
	init.parent_names = mux->parent_names;
	init.num_parents = mux->num_parents;
	if (mux->flags & CLK_USE_HW_VOTER) {
		if (hw_voter_regmap)
			init.ops = mux->ops;
		else
			init.ops = mux->dma_ops;
	} else
		init.ops = mux->ops;

	clk_mux->regmap = regmap;
	clk_mux->hwv_regmap = hw_voter_regmap;
	clk_mux->data = mux;
	clk_mux->lock = lock;
	clk_mux->flags = mux->flags;
	clk_mux->hw.init = &init;
	clk_mux->id = mux->id;
	clk_mux->pvd_id = mux->pvd_id;

	clk = clk_register(NULL, &clk_mux->hw);
	if (IS_ERR(clk)) {
		kfree(clk_mux);
		return clk;
	}

	return clk;
}

int mtk_clk_register_muxes_ivi(const struct mtk_mux_ivi *muxes,
			   int num, struct device_node *node,
			   spinlock_t *lock,
			   struct clk_onecell_data *clk_data)
{
	struct regmap *regmap, *hw_voter_regmap, *hwv_mult_regmap = NULL;
	struct clk *clk;
	int i;

	is_registered = false;

	regmap = syscon_node_to_regmap(node);
	if (IS_ERR(regmap)) {
		pr_info("Cannot find regmap for %pOF: %ld\n", node,
		       PTR_ERR(regmap));
		return PTR_ERR(regmap);
	}

	hw_voter_regmap = syscon_regmap_lookup_by_phandle(node, "hw-voter-regmap");
	if (IS_ERR(hw_voter_regmap))
		hw_voter_regmap = NULL;

	for (i = 0; i < num; i++) {
		const struct mtk_mux_ivi *mux = &muxes[i];

		if (IS_ERR_OR_NULL(clk_data->clks[mux->id])) {
			if (mux->hwv_comp) {
				hwv_mult_regmap = syscon_regmap_lookup_by_phandle(node,
						mux->hwv_comp);
				if (IS_ERR(hwv_mult_regmap))
					hwv_mult_regmap = NULL;
				hw_voter_regmap = hwv_mult_regmap;
			}

			clk = mtk_clk_register_mux_ivi(mux, regmap, hw_voter_regmap, lock);

			if (IS_ERR(clk)) {
				pr_err("Failed to register clk %s: %ld\n",
				       mux->name, PTR_ERR(clk));
				continue;
			}

			clk_data->clks[mux->id] = clk;
		}
	}

	is_registered = true;

	return 0;
}
EXPORT_SYMBOL_GPL(mtk_clk_register_muxes_ivi);

struct clk *mtk_clk_register_gate_hwv_ivi(
		const struct mtk_gate_ivi *gate,
		struct regmap *regmap,
		struct regmap *hwv_regmap,
		struct device *dev)
{
	struct mtk_clk_gate_ivi *cg;
	struct clk *clk;
	struct clk_init_data init = {};

	is_registered = false;

	cg = kzalloc(sizeof(*cg), GFP_KERNEL);
	if (!cg)
		return ERR_PTR(-ENOMEM);

	init.name = gate->name;
	init.flags = gate->flags | CLK_SET_RATE_PARENT | CLK_OPS_PARENT_ENABLE;
	if ((gate->flags & TYPE_MTCMOS) == TYPE_MTCMOS)
		init.flags = gate->flags;
	init.parent_names = gate->parent_name ? &gate->parent_name : NULL;
	init.num_parents = gate->parent_name ? 1 : 0;
	if (gate->flags & CLK_USE_HW_VOTER) {
		if (hwv_regmap)
			init.ops = gate->ops;
		else
			init.ops = gate->dma_ops;
	} else
		init.ops = gate->ops;

	cg->regmap = regmap;
	cg->hwv_regmap = hwv_regmap;
	cg->set_ofs = gate->regs->set_ofs;
	cg->clr_ofs = gate->regs->clr_ofs;
	cg->sta_ofs = gate->regs->sta_ofs;
	cg->hwv_set_ofs = gate->hwv_regs->set_ofs;
	cg->hwv_clr_ofs = gate->hwv_regs->clr_ofs;
	cg->hwv_sta_ofs = gate->hwv_regs->sta_ofs;
	cg->bit = gate->shift;
	cg->flags = gate->flags;
	cg->id = gate->id;
	cg->pvd_id = gate->pvd_id;

	cg->hw.init = &init;

	clk = clk_register(dev, &cg->hw);
	if (IS_ERR(clk))
		kfree(cg);

	is_registered = true;

	return clk;
}
EXPORT_SYMBOL_GPL(mtk_clk_register_gate_hwv_ivi);

struct clk *mtk_clk_register_gate_ivi(
		const struct mtk_gate_ivi *gate,
		struct regmap *regmap,
		struct device *dev)
{
	struct mtk_clk_gate_ivi *cg;
	struct clk *clk;
	struct clk_init_data init = {};

	is_registered = false;

	cg = kzalloc(sizeof(*cg), GFP_KERNEL);
	if (!cg)
		return ERR_PTR(-ENOMEM);

	init.name = gate->name;
	init.flags = gate->flags | CLK_SET_RATE_PARENT | CLK_OPS_PARENT_ENABLE;
	init.parent_names = gate->parent_name ? &gate->parent_name : NULL;
	init.num_parents = gate->parent_name ? 1 : 0;
	if (gate->flags & CLK_USE_HW_VOTER)
		init.ops = gate->dma_ops;
	else
		init.ops = gate->ops;

	if(!init.ops)
		init.ops = &mtk_clk_gate_smc_ops_null;

	cg->regmap = regmap;
	if (gate->regs) {
		cg->set_ofs = gate->regs->set_ofs;
		cg->clr_ofs = gate->regs->clr_ofs;
		cg->sta_ofs = gate->regs->sta_ofs;
	}
	cg->bit = gate->shift;
	cg->flags = gate->flags;
	cg->id = gate->id;
	cg->pvd_id = gate->pvd_id;

	cg->hw.init = &init;

	clk = clk_register(dev, &cg->hw);
	if (IS_ERR(clk))
		kfree(cg);

	is_registered = true;

	return clk;
}
EXPORT_SYMBOL_GPL(mtk_clk_register_gate_ivi);

int mtk_clk_register_gates_ivi_with_dev(struct device_node *node,
		const struct mtk_gate_ivi *clks,
		int num, struct clk_onecell_data *clk_data,
		struct device *dev)
{
	int i;
	struct clk *clk;
	struct regmap *regmap, *hw_voter_regmap, *hwv_mult_regmap = NULL;

	if (!clk_data)
		return -ENOMEM;

	regmap = syscon_node_to_regmap(node);
	if (IS_ERR(regmap)) {
		pr_info("Cannot find regmap for %pOF: %ld\n", node,
				PTR_ERR(regmap));
		return PTR_ERR(regmap);
	}

	hw_voter_regmap = syscon_regmap_lookup_by_phandle(node, "hw-voter-regmap");
	if (IS_ERR_OR_NULL(hw_voter_regmap))
		hw_voter_regmap = NULL;

	for (i = 0; i < num; i++) {
		const struct mtk_gate_ivi *gate = &clks[i];

		if (!IS_ERR_OR_NULL(clk_data->clks[gate->id]))
			continue;

		if (gate->hwv_comp) {
			hwv_mult_regmap = syscon_regmap_lookup_by_phandle(node,
					gate->hwv_comp);
			if (IS_ERR(hwv_mult_regmap))
				hwv_mult_regmap = NULL;
			hw_voter_regmap = hwv_mult_regmap;
		}

		if (hw_voter_regmap && gate->flags & CLK_USE_HW_VOTER)
			clk = mtk_clk_register_gate_hwv_ivi(gate,
					regmap,
					hw_voter_regmap,
					dev);
		else
			clk = mtk_clk_register_gate_ivi(gate, regmap, dev);

		if (IS_ERR(clk)) {
			pr_err("Failed to register clk %s: %ld\n",
					gate->name, PTR_ERR(clk));
			continue;
		}

		clk_data->clks[gate->id] = clk;
	}

	return 0;
}
EXPORT_SYMBOL(mtk_clk_register_gates_ivi_with_dev);

int mtk_clk_register_gates_ivi(struct device_node *node,
		const struct mtk_gate_ivi *clks,
		int num, struct clk_onecell_data *clk_data)
{
	return mtk_clk_register_gates_ivi_with_dev(node,
		clks, num, clk_data, NULL);
}
EXPORT_SYMBOL_GPL(mtk_clk_register_gates_ivi);

int mtk_clk_ivi_simple_probe(struct platform_device *pdev)
{
	const struct mtk_clk_desc_ivi *mcd;
	struct clk_onecell_data *clk_data;
	struct device_node *node = pdev->dev.of_node;
	int r;

	mcd = of_device_get_match_data(&pdev->dev);
	if (!mcd)
		return -EINVAL;

	clk_data = mtk_alloc_clk_data(mcd->num_clks);
	if (!clk_data)
		return -ENOMEM;

	r = mtk_clk_register_gates_ivi(node, mcd->clks, mcd->num_clks, clk_data);
	if (r)
		return r;

	return of_clk_add_provider(node, of_clk_src_onecell_get, clk_data);
}
EXPORT_SYMBOL(mtk_clk_ivi_simple_probe);
MODULE_LICENSE("GPL");
