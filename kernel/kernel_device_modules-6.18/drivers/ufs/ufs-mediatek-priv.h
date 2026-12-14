/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2023 MediaTek Inc.
 */

#ifndef _UFS_MEDIATEK_PRIV_
#define _UFS_MEDIATEK_PRIV_

#include "ufs-mediatek.h"

extern struct ufs_hba *ufshba[HOST_CNT];

/* Clock Scaling Control Operations (the command) */
enum clk_scale_op {
	CLK_SCALE_OP_FREE_RUN,
	CLK_SCALE_OP_DOWN,
	CLK_SCALE_OP_UP,
	CLK_SCALE_OP_DOWN_LOCK,
	CLK_SCALE_OP_UP_LOCK,
	CLK_SCALE_OP_UNLOCK,
	CLK_SCALE_OP_THERMAL_HINT,
	CLK_SCALE_OP_THERMAL_FREE,
	CLK_SCALE_OP_NUM,
};

/* Clock Scaling Control State Flags */
#define CLK_SCALE_FORBID  BIT(0)
#define CLK_SCALE_THERMAL BIT(1)

int ufs_mtk_auto_hibern8_disable(struct ufs_hba *hba);
int ufs_mtk_cali_hold(void);
int ufs_mtk_cali_release(void);
void _ufs_mtk_clk_scale(struct ufs_hba *hba, bool scale_up);
void ufs_mtk_dynamic_clock_scaling(struct ufs_hba *hba, int mode);
void ufs_thermal_hint_init(struct ufs_hba *hba);
unsigned int ufs_mtk_get_mcq_irq_cpu(struct ufs_hba *hba, unsigned int cpu);
int ufs_mtk_clkscale_control(struct ufs_hba *hba, enum clk_scale_op op);

#endif /* _UFS_MEDIATEK_PRIV_ */
