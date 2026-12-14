/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (c) 2026 MediaTek Inc.
 * Author: Qiqi Wang <qiqi.wang@mediatek.com>
 */

#ifndef __CLK_SMC_PROVIDER_H
#define __CLK_SMC_PROVIDER_H

#include <linux/regmap.h>
#include <linux/clk-provider.h>

#include "clk-mux.h"
#include "clk-gate.h"
#include "clk-mtk.h"

struct mtk_clk_gate_ivi {
	struct clk_hw	hw;
	int id;
	int pvd_id;
	unsigned long	flags;
	struct regmap	*regmap;
	struct regmap	*hwv_regmap;
	int		set_ofs;
	int		clr_ofs;
	int		sta_ofs;
	int		hwv_set_ofs;
	int		hwv_clr_ofs;
	int		hwv_sta_ofs;
	u8		bit;
};

struct mtk_gate_ivi {
	int id;
	int pvd_id;
	const char *name;
	const char *parent_name;
	const char *hwv_comp;
	const struct mtk_gate_regs *regs;
	const struct mtk_gate_regs *hwv_regs;
	int shift;
	const struct clk_ops *ops;
	const struct clk_ops *dma_ops;
	unsigned long flags;
};

struct mtk_clk_desc_ivi {
	const struct mtk_gate_ivi *clks;
	size_t num_clks;
};

struct mtk_clk_mux_ivi {
	struct clk_hw hw;
	struct regmap *regmap;
	struct regmap *hwv_regmap;
	const struct mtk_mux_ivi *data;
	spinlock_t *lock;
	int id;
	int pvd_id;
	unsigned int flags;
};

struct mtk_mux_ivi {
	int id;
	int pvd_id;
	const char *name;
	const char * const *parent_names;
	const char *hwv_comp;
	unsigned int flags;

	u32 mux_ofs;
	u32 set_ofs;
	u32 clr_ofs;
	u32 upd_ofs;
	u32 hwv_set_ofs;
	u32 hwv_clr_ofs;
	u32 hwv_sta_ofs;
	u32 hwv_upd_ofs;
	u32 hwv_upd_id;
	u32 chk_ofs;
	u32 fenc_sta_mon_ofs;

	u8 mux_shift;
	u8 mux_width;
	u8 gate_shift;
	u8 upd_shift;
	u8 ipi_shift;
	u8 qs_shift;
	u8 chk_shift;
	u8 fenc_shift;

	const struct clk_ops *ops;
	const struct clk_ops *dma_ops;

	signed char num_parents;
};

static inline struct mtk_clk_gate_ivi *to_mtk_clk_gate_ivi(struct clk_hw *hw)
{
	return container_of(hw, struct mtk_clk_gate_ivi, hw);
}

extern const struct clk_ops mtk_clk_gate_ops_smc;
extern const struct clk_ops mtk_clk_gate_ops_hwv_smc;
extern const struct clk_ops mtk_mux_gate_smc_ops;
extern const struct clk_ops mtk_mux_gate_smc_delay_ops;
extern const struct clk_ops mtk_mux_fenc_clr_set_upd_smc_ops;

#define MUX_GATE_FENC_CLR_SET_UPD_CHK_IVI(_id, _name, _parents, _mux_ofs,	\
			_mux_set_ofs, _mux_clr_ofs, _shift, _width,	\
			_gate, _upd_ofs, _upd, _chk_ofs, _chk, _fenc_sta_mon_ofs, _fenc)		\
		GATE_FENC_CLR_SET_UPD_CHK_FLAGS(_id, _name, _parents, _mux_ofs,	\
			_mux_set_ofs, _mux_clr_ofs, _shift, _width,	\
			_gate, _upd_ofs, _upd, _chk_ofs, _chk, _fenc_sta_mon_ofs, _fenc, 0,	\
			mtk_mux_gate_smc_ops)

#define MUX_GATE_FENC_CLR_SET_UPD_NCHK_IVI(_id, _name, _parents, _mux_ofs,		\
			_mux_set_ofs, _mux_clr_ofs, _shift, _width,	\
			_gate, _upd_ofs, _upd, _fenc_sta_mon_ofs, _fenc)				\
		GATE_FENC_CLR_SET_UPD_CHK_FLAGS(_id, _name, _parents, _mux_ofs,	\
			_mux_set_ofs, _mux_clr_ofs, _shift, _width,	\
			_gate, _upd_ofs, _upd, 0, 0, _fenc_sta_mon_ofs, _fenc, 0,			\
			mtk_mux_gate_smc_delay_ops)

#define MUX_FENC_CLR_SET_UPD_CHK_IVI(_id, _name, _parents, _mux_ofs,	\
			_mux_set_ofs, _mux_clr_ofs, _shift, _width,	\
			_upd_ofs, _upd, _chk_ofs, _chk,			\
			_fenc_sta_mon_ofs, _fenc)			\
		GATE_FENC_CLR_SET_UPD_CHK_FLAGS(_id, _name, _parents, _mux_ofs,	\
			_mux_set_ofs, _mux_clr_ofs, _shift, _width,	\
			0, _upd_ofs, _upd, _chk_ofs, _chk,		\
			_fenc_sta_mon_ofs, _fenc, 0,		\
			mtk_mux_fenc_clr_set_upd_smc_ops)

#define MUX_MULT_HWV_FENC_IVI_FLAGS(_id, _name, _parents, _mux_ofs,		\
			_mux_set_ofs, _mux_clr_ofs, _hwv_comp,	\
			_hwv_sta_ofs, _hwv_set_ofs, _hwv_clr_ofs,	\
			_shift, _width, _gate, _upd_ofs, _upd,		\
			_chk_ofs, _chk, _fenc_sta_mon_ofs, _fenc, _flags) {		\
		.id = _id,						\
		.name = _name,						\
		.mux_ofs = _mux_ofs,					\
		.set_ofs = _mux_set_ofs,				\
		.clr_ofs = _mux_clr_ofs,				\
		.hwv_comp = _hwv_comp,					\
		.hwv_sta_ofs = _hwv_sta_ofs,				\
		.hwv_set_ofs = _hwv_set_ofs,				\
		.hwv_clr_ofs = _hwv_clr_ofs,				\
		.upd_ofs = _upd_ofs,					\
		.chk_ofs = _chk_ofs,					\
		.fenc_sta_mon_ofs = _fenc_sta_mon_ofs,	\
		.mux_shift = _shift,					\
		.mux_width = _width,					\
		.gate_shift = _gate,					\
		.upd_shift = _upd,					\
		.chk_shift = _chk,					\
		.fenc_shift = _fenc,				\
		.parent_names = _parents,				\
		.num_parents = ARRAY_SIZE(_parents),			\
		.flags =  CLK_USE_HW_VOTER | _flags,	\
		.ops = &mtk_mux_gate_smc_ops,				\
		.dma_ops = &mtk_mux_gate_smc_ops,		\
	}

#define MUX_MULT_HWV_FENC_IVI(_id, _name, _parents, _mux_ofs,			\
			_mux_set_ofs, _mux_clr_ofs, _hwv_comp,		\
			_hwv_sta_ofs, _hwv_set_ofs, _hwv_clr_ofs,	\
			_shift, _width, _gate, _upd_ofs, _upd,		\
			_chk_ofs, _chk, _fenc_sta_mon_ofs, _fenc)	\
		MUX_MULT_HWV_FENC_IVI_FLAGS(_id, _name, _parents, _mux_ofs,	\
			_mux_set_ofs, _mux_clr_ofs, _hwv_comp,		\
			_hwv_sta_ofs, _hwv_set_ofs, _hwv_clr_ofs,	\
			_shift, _width, _gate, _upd_ofs, _upd,		\
			_chk_ofs, _chk, _fenc_sta_mon_ofs, _fenc, 0)

struct clk *mtk_clk_register_gate_hwv_ivi(
		const struct mtk_gate_ivi *gate,
		struct regmap *regmap,
		struct regmap *hwv_regmap,
		struct device *dev);

struct clk *mtk_clk_register_gate_ivi(
		const struct mtk_gate_ivi *gate,
		struct regmap *regmap,
		struct device *dev);

int mtk_clk_register_gates_ivi(struct device_node *node,
			const struct mtk_gate_ivi *clks, int num,
			struct clk_onecell_data *clk_data);

int mtk_clk_register_gates_with_dev_ivi(struct device_node *node,
		const struct mtk_gate_ivi *clks,
		int num, struct clk_onecell_data *clk_data,
		struct device *dev);

int mtk_clk_ivi_simple_probe(struct platform_device *pdev);

int mtk_clk_register_muxes_ivi(const struct mtk_mux_ivi *muxes,
			   int num, struct device_node *node,
			   spinlock_t *lock,
			   struct clk_onecell_data *clk_data);
#endif /* __CLK_SMC_PROVIDER_H */
