// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2025 MediaTek Inc.
 * Author: Ed Tsai <ed.tsai@mediatek.com>
 */

#ifndef _PHY_MTK_UFS_H
#define _PHY_MTK_UFS_H

#include <linux/phy/phy.h>
#include <linux/types.h>

u32 ufs_mtk_phy_readl(struct phy *generic_phy, u32 reg);
void ufs_mtk_phy_writel(struct phy *generic_phy, u32 val, u32 reg);
void ufs_mtk_phy_rmwl(struct phy *generic_phy, u32 mask, u32 val, u32 reg);
void ufs_mtk_phy_set_bit(struct phy *generic_phy, u32 bit_mask, u32 reg);
void ufs_mtk_phy_clr_bit(struct phy *generic_phy, u32 bit_mask, u32 reg);

#endif /* _PHY_MTK_UFS_H */
