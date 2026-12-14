/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#ifndef _MTK_CAM_QOS_REGS_H
#define _MTK_CAM_QOS_REGS_H

/* baseaddr 0x3A0B4000 */
/* baseaddr 0x3A0C4000 */
/* baseaddr 0x3A0D4000 */

/* module: CAM_QOS_A_E1A */
#define REG_CAM_QOS_QOS_SW_CTL                        0x0
#define F_CAM_QOS_COH_SW_CLR_POS                                     5
#define F_CAM_QOS_COH_SW_CLR_WIDTH                                   1
#define F_CAM_QOS_COH_SW_SET_POS                                     4
#define F_CAM_QOS_COH_SW_SET_WIDTH                                   1
#define F_CAM_QOS_BW_QOS_SW_CLR_POS                                  3
#define F_CAM_QOS_BW_QOS_SW_CLR_WIDTH                                1
#define F_CAM_QOS_BW_QOS_SW_SET_POS                                  2
#define F_CAM_QOS_BW_QOS_SW_SET_WIDTH                                1
#define F_CAM_QOS_DDREN_SW_CLR_POS                                   1
#define F_CAM_QOS_DDREN_SW_CLR_WIDTH                                 1
#define F_CAM_QOS_DDREN_SW_SET_POS                                   0
#define F_CAM_QOS_DDREN_SW_SET_WIDTH                                 1

#define REG_CAM_QOS_QOS_DBG                           0x4
#define F_CAM_QOS_COH_SW_POS                                         2
#define F_CAM_QOS_COH_SW_WIDTH                                       1
#define F_CAM_QOS_BW_QOS_SW_POS                                      1
#define F_CAM_QOS_BW_QOS_SW_WIDTH                                    1
#define F_CAM_QOS_DDREN_SW_POS                                       0
#define F_CAM_QOS_DDREN_SW_WIDTH                                     1

#define REG_CAM_QOS_QOS_DDREN_CYC_MAX                 0x8
#define REG_CAM_QOS_QOS_BWQOS_CYC_MAX                 0xC
#define REG_CAM_QOS_QOS_COH_CYC_MAX                  0x10
#define REG_CAM_QOS_QOS_CTL                          0x14
#define F_CAM_QOS_COH_HW_EN_POS                                      2
#define F_CAM_QOS_COH_HW_EN_WIDTH                                    1
#define F_CAM_QOS_BW_QOS_HW_EN_POS                                   1
#define F_CAM_QOS_BW_QOS_HW_EN_WIDTH                                 1
#define F_CAM_QOS_DDREN_HW_EN_POS                                    0
#define F_CAM_QOS_DDREN_HW_EN_WIDTH                                  1

#define REG_CAM_QOS_QOS_P1_DONE_PROTECT_DELAY        0x18
#define REG_CAM_QOS_QOS_SPARE_0                      0x30
#define REG_CAM_QOS_QOS_SPARE_1                      0x34
#define REG_CAM_QOS_QOS_SPARE_2                      0x38

#endif	/* _MTK_CAM_QOS_REGS_H */
