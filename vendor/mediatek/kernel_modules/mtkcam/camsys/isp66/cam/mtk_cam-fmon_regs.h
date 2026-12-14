/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#ifndef _MTK_CAM_FMON_REGS_H
#define _MTK_CAM_FMON_REGS_H

/* baseaddr 0x3C924800 */

/* module: CAM_FMON_E1A */
#define REG_CAM_FMON_SETTING_0                        0x0
#define F_CAM_FMON_FIFO_MON_EN_RST_CYCLE_POS                         4
#define F_CAM_FMON_FIFO_MON_EN_RST_CYCLE_WIDTH                       16
#define F_CAM_FMON_FIFO_MON_EN_RST_TRIG_POS                          2
#define F_CAM_FMON_FIFO_MON_EN_RST_TRIG_WIDTH                        1
#define F_CAM_FMON_FIFO_MON_EN_SEL_POS                               1
#define F_CAM_FMON_FIFO_MON_EN_SEL_WIDTH                             1
#define F_CAM_FMON_FIFO_MON_EN_POS                                   0
#define F_CAM_FMON_FIFO_MON_EN_WIDTH                                 1

#define REG_CAM_FMON_SETTING_1                        0x4
#define F_CAM_FMON_ELA_PREFILL_SEL_POS                               26
#define F_CAM_FMON_ELA_PREFILL_SEL_WIDTH                             1
#define F_CAM_FMON_ELA_PREFILL_SEL_FORCE_POS                         25
#define F_CAM_FMON_ELA_PREFILL_SEL_FORCE_WIDTH                       1
#define F_CAM_FMON_ELA_BUS_SEL_POS                                   24
#define F_CAM_FMON_ELA_BUS_SEL_WIDTH                                 1
#define F_CAM_FMON_URGENT_CLEAR_POS                                  22
#define F_CAM_FMON_URGENT_CLEAR_WIDTH                                1
#define F_CAM_FMON_URGENT_MODE_POS                                   21
#define F_CAM_FMON_URGENT_MODE_WIDTH                                 1
#define F_CAM_FMON_FIFO_TYPE_3_POS                                   20
#define F_CAM_FMON_FIFO_TYPE_3_WIDTH                                 1
#define F_CAM_FMON_FIFO_TYPE_2_POS                                   19
#define F_CAM_FMON_FIFO_TYPE_2_WIDTH                                 1
#define F_CAM_FMON_FIFO_TYPE_1_POS                                   18
#define F_CAM_FMON_FIFO_TYPE_1_WIDTH                                 1
#define F_CAM_FMON_FIFO_TYPE_0_POS                                   17
#define F_CAM_FMON_FIFO_TYPE_0_WIDTH                                 1
#define F_CAM_FMON_STOP_MASK_4_POS                                   16
#define F_CAM_FMON_STOP_MASK_4_WIDTH                                 1
#define F_CAM_FMON_STOP_MASK_3_POS                                   15
#define F_CAM_FMON_STOP_MASK_3_WIDTH                                 1
#define F_CAM_FMON_STOP_MASK_2_POS                                   14
#define F_CAM_FMON_STOP_MASK_2_WIDTH                                 1
#define F_CAM_FMON_STOP_MASK_1_POS                                   13
#define F_CAM_FMON_STOP_MASK_1_WIDTH                                 1
#define F_CAM_FMON_STOP_MASK_0_POS                                   12
#define F_CAM_FMON_STOP_MASK_0_WIDTH                                 1
#define F_CAM_FMON_SRC_SEL_3_POS                                     10
#define F_CAM_FMON_SRC_SEL_3_WIDTH                                   2
#define F_CAM_FMON_SRC_SEL_2_POS                                     8
#define F_CAM_FMON_SRC_SEL_2_WIDTH                                   2
#define F_CAM_FMON_SRC_SEL_1_POS                                     6
#define F_CAM_FMON_SRC_SEL_1_WIDTH                                   2
#define F_CAM_FMON_SRC_SEL_0_POS                                     4
#define F_CAM_FMON_SRC_SEL_0_WIDTH                                   2

#define REG_CAM_FMON_THRESHOLD_0                      0x8
#define F_CAM_FMON_PER_THR_0_POS                                     16
#define F_CAM_FMON_PER_THR_0_WIDTH                                   7
#define F_CAM_FMON_FIFO_THR_0_POS                                    0
#define F_CAM_FMON_FIFO_THR_0_WIDTH                                  13

#define REG_CAM_FMON_THRESHOLD_1                      0xC
#define F_CAM_FMON_PER_THR_1_POS                                     16
#define F_CAM_FMON_PER_THR_1_WIDTH                                   7
#define F_CAM_FMON_FIFO_THR_1_POS                                    0
#define F_CAM_FMON_FIFO_THR_1_WIDTH                                  13

#define REG_CAM_FMON_THRESHOLD_2                     0x10
#define F_CAM_FMON_PER_THR_2_POS                                     16
#define F_CAM_FMON_PER_THR_2_WIDTH                                   7
#define F_CAM_FMON_FIFO_THR_2_POS                                    0
#define F_CAM_FMON_FIFO_THR_2_WIDTH                                  13

#define REG_CAM_FMON_THRESHOLD_3                     0x14
#define F_CAM_FMON_PER_THR_3_POS                                     16
#define F_CAM_FMON_PER_THR_3_WIDTH                                   7
#define F_CAM_FMON_FIFO_THR_3_POS                                    0
#define F_CAM_FMON_FIFO_THR_3_WIDTH                                  13

#define REG_CAM_FMON_WIND_SET_0                      0x18
#define F_CAM_FMON_WINDOW_LEN_1_POS                                  16
#define F_CAM_FMON_WINDOW_LEN_1_WIDTH                                15
#define F_CAM_FMON_WINDOW_LEN_0_POS                                  0
#define F_CAM_FMON_WINDOW_LEN_0_WIDTH                                15

#define REG_CAM_FMON_WIND_SET_1                      0x1C
#define F_CAM_FMON_WINDOW_LEN_3_POS                                  16
#define F_CAM_FMON_WINDOW_LEN_3_WIDTH                                15
#define F_CAM_FMON_WINDOW_LEN_2_POS                                  0
#define F_CAM_FMON_WINDOW_LEN_2_WIDTH                                15

#define REG_CAM_FMON_SETTING_2                       0x20
#define F_CAM_FMON_C_TRIG_START_PERCENTAGE_MODE_POS                  31
#define F_CAM_FMON_C_TRIG_START_PERCENTAGE_MODE_WIDTH                1
#define F_CAM_FMON_TRIG_SRC_SEL_3_POS                                30
#define F_CAM_FMON_TRIG_SRC_SEL_3_WIDTH                              1
#define F_CAM_FMON_TRIG_SRC_SEL_2_POS                                29
#define F_CAM_FMON_TRIG_SRC_SEL_2_WIDTH                              1
#define F_CAM_FMON_TRIG_SRC_SEL_1_POS                                28
#define F_CAM_FMON_TRIG_SRC_SEL_1_WIDTH                              1
#define F_CAM_FMON_TRIG_SRC_SEL_0_POS                                27
#define F_CAM_FMON_TRIG_SRC_SEL_0_WIDTH                              1
#define F_CAM_FMON_FMON_O_TRIG_MSK_3_POS                             26
#define F_CAM_FMON_FMON_O_TRIG_MSK_3_WIDTH                           1
#define F_CAM_FMON_FMON_O_TRIG_MSK_2_POS                             25
#define F_CAM_FMON_FMON_O_TRIG_MSK_2_WIDTH                           1
#define F_CAM_FMON_FMON_O_TRIG_MSK_1_POS                             24
#define F_CAM_FMON_FMON_O_TRIG_MSK_1_WIDTH                           1
#define F_CAM_FMON_FMON_O_TRIG_MSK_0_POS                             23
#define F_CAM_FMON_FMON_O_TRIG_MSK_0_WIDTH                           1
#define F_CAM_FMON_FMON_MODE_POS                                     22
#define F_CAM_FMON_FMON_MODE_WIDTH                                   1
#define F_CAM_FMON_TRIG_MUX_SEL_3_POS                                21
#define F_CAM_FMON_TRIG_MUX_SEL_3_WIDTH                              1
#define F_CAM_FMON_TRIG_MUX_SEL_2_POS                                20
#define F_CAM_FMON_TRIG_MUX_SEL_2_WIDTH                              1
#define F_CAM_FMON_TRIG_MUX_SEL_1_POS                                19
#define F_CAM_FMON_TRIG_MUX_SEL_1_WIDTH                              1
#define F_CAM_FMON_TRIG_MUX_SEL_0_POS                                18
#define F_CAM_FMON_TRIG_MUX_SEL_0_WIDTH                              1
#define F_CAM_FMON_TRIG_SRC_MUX_SEL_3_POS                            17
#define F_CAM_FMON_TRIG_SRC_MUX_SEL_3_WIDTH                          1
#define F_CAM_FMON_TRIG_SRC_MUX_SEL_2_POS                            16
#define F_CAM_FMON_TRIG_SRC_MUX_SEL_2_WIDTH                          1
#define F_CAM_FMON_TRIG_SRC_MUX_SEL_1_POS                            15
#define F_CAM_FMON_TRIG_SRC_MUX_SEL_1_WIDTH                          1
#define F_CAM_FMON_TRIG_SRC_MUX_SEL_0_POS                            14
#define F_CAM_FMON_TRIG_SRC_MUX_SEL_0_WIDTH                          1
#define F_CAM_FMON_URGENT_MASK_3_POS                                 13
#define F_CAM_FMON_URGENT_MASK_3_WIDTH                               1
#define F_CAM_FMON_URGENT_MASK_2_POS                                 12
#define F_CAM_FMON_URGENT_MASK_2_WIDTH                               1
#define F_CAM_FMON_URGENT_MASK_1_POS                                 11
#define F_CAM_FMON_URGENT_MASK_1_WIDTH                               1
#define F_CAM_FMON_URGENT_MASK_0_POS                                 10
#define F_CAM_FMON_URGENT_MASK_0_WIDTH                               1
#define F_CAM_FMON_CTI_STOP_PATH_MSK_4_POS                           9
#define F_CAM_FMON_CTI_STOP_PATH_MSK_4_WIDTH                         1
#define F_CAM_FMON_CTI_STOP_PATH_MSK_3_POS                           8
#define F_CAM_FMON_CTI_STOP_PATH_MSK_3_WIDTH                         1
#define F_CAM_FMON_CTI_STOP_PATH_MSK_2_POS                           7
#define F_CAM_FMON_CTI_STOP_PATH_MSK_2_WIDTH                         1
#define F_CAM_FMON_CTI_STOP_PATH_MSK_1_POS                           6
#define F_CAM_FMON_CTI_STOP_PATH_MSK_1_WIDTH                         1
#define F_CAM_FMON_CTI_STOP_PATH_MSK_0_POS                           5
#define F_CAM_FMON_CTI_STOP_PATH_MSK_0_WIDTH                         1
#define F_CAM_FMON_CTI_START_PATH_MSK_4_POS                          4
#define F_CAM_FMON_CTI_START_PATH_MSK_4_WIDTH                        1
#define F_CAM_FMON_CTI_START_PATH_MSK_3_POS                          3
#define F_CAM_FMON_CTI_START_PATH_MSK_3_WIDTH                        1
#define F_CAM_FMON_CTI_START_PATH_MSK_2_POS                          2
#define F_CAM_FMON_CTI_START_PATH_MSK_2_WIDTH                        1
#define F_CAM_FMON_CTI_START_PATH_MSK_1_POS                          1
#define F_CAM_FMON_CTI_START_PATH_MSK_1_WIDTH                        1
#define F_CAM_FMON_CTI_START_PATH_MSK_0_POS                          0
#define F_CAM_FMON_CTI_START_PATH_MSK_0_WIDTH                        1

#define REG_CAM_FMON_SETTING_3                       0x24
#define F_CAM_FMON_C_PRE_FILL_START_MASK_EN_POS                      17
#define F_CAM_FMON_C_PRE_FILL_START_MASK_EN_WIDTH                    1
#define F_CAM_FMON_C_PRE_FILL_ACK_MASK_EN_POS                        16
#define F_CAM_FMON_C_PRE_FILL_ACK_MASK_EN_WIDTH                      1
#define F_CAM_FMON_C_CTI_START_MASK_ACK_EN_POS                       5
#define F_CAM_FMON_C_CTI_START_MASK_ACK_EN_WIDTH                     1
#define F_CAM_FMON_C_CTI_STOP_MASK_ACK_EN_POS                        4
#define F_CAM_FMON_C_CTI_STOP_MASK_ACK_EN_WIDTH                      1
#define F_CAM_FMON_STOP_DEP_PTH_MSK_3_POS                            3
#define F_CAM_FMON_STOP_DEP_PTH_MSK_3_WIDTH                          1
#define F_CAM_FMON_STOP_DEP_PTH_MSK_2_POS                            2
#define F_CAM_FMON_STOP_DEP_PTH_MSK_2_WIDTH                          1
#define F_CAM_FMON_STOP_DEP_PTH_MSK_1_POS                            1
#define F_CAM_FMON_STOP_DEP_PTH_MSK_1_WIDTH                          1
#define F_CAM_FMON_STOP_DEP_PTH_MSK_0_POS                            0
#define F_CAM_FMON_STOP_DEP_PTH_MSK_0_WIDTH                          1

#define REG_CAM_FMON_IRQ_SETTING_0                   0x28
#define F_CAM_FMON_IRQ_CLEAR_POS                                     31
#define F_CAM_FMON_IRQ_CLEAR_WIDTH                                   1
#define F_CAM_FMON_IRQ_ELA_START_NO_STOP_MSK_POS                     21
#define F_CAM_FMON_IRQ_ELA_START_NO_STOP_MSK_WIDTH                   1
#define F_CAM_FMON_IRQ_END_PATH_MSK_3_POS                            20
#define F_CAM_FMON_IRQ_END_PATH_MSK_3_WIDTH                          1
#define F_CAM_FMON_IRQ_END_PATH_MSK_2_POS                            19
#define F_CAM_FMON_IRQ_END_PATH_MSK_2_WIDTH                          1
#define F_CAM_FMON_IRQ_END_PATH_MSK_1_POS                            18
#define F_CAM_FMON_IRQ_END_PATH_MSK_1_WIDTH                          1
#define F_CAM_FMON_IRQ_END_PATH_MSK_0_POS                            17
#define F_CAM_FMON_IRQ_END_PATH_MSK_0_WIDTH                          1
#define F_CAM_FMON_IRQ_START_PATH_MSK_3_POS                          16
#define F_CAM_FMON_IRQ_START_PATH_MSK_3_WIDTH                        1
#define F_CAM_FMON_IRQ_START_PATH_MSK_2_POS                          15
#define F_CAM_FMON_IRQ_START_PATH_MSK_2_WIDTH                        1
#define F_CAM_FMON_IRQ_START_PATH_MSK_1_POS                          14
#define F_CAM_FMON_IRQ_START_PATH_MSK_1_WIDTH                        1
#define F_CAM_FMON_IRQ_START_PATH_MSK_0_POS                          13
#define F_CAM_FMON_IRQ_START_PATH_MSK_0_WIDTH                        1
#define F_CAM_FMON_IRQ_PRE_FILL_URGENT_MASK_POS                      12
#define F_CAM_FMON_IRQ_PRE_FILL_URGENT_MASK_WIDTH                    1
#define F_CAM_FMON_IRQ_PRE_FILL_PORT_TERM_MASK_POS                   11
#define F_CAM_FMON_IRQ_PRE_FILL_PORT_TERM_MASK_WIDTH                 1
#define F_CAM_FMON_IRQ_PRE_FILL_DN_DONE_MASK_POS                     10
#define F_CAM_FMON_IRQ_PRE_FILL_DN_DONE_MASK_WIDTH                   1
#define F_CAM_FMON_IRQ_PRE_FILL_UP_DONE_MASK_POS                     9
#define F_CAM_FMON_IRQ_PRE_FILL_UP_DONE_MASK_WIDTH                   1
#define F_CAM_FMON_IRQ_PRE_FILL_PROTOCOL_ERR_MASK_POS                8
#define F_CAM_FMON_IRQ_PRE_FILL_PROTOCOL_ERR_MASK_WIDTH              1
#define F_CAM_FMON_IRQ_PRE_FILL_TRIG_STOP_MASK_POS                   7
#define F_CAM_FMON_IRQ_PRE_FILL_TRIG_STOP_MASK_WIDTH                 1
#define F_CAM_FMON_IRQ_PRE_FILL_TRIG_STR_MASK_POS                    6
#define F_CAM_FMON_IRQ_PRE_FILL_TRIG_STR_MASK_WIDTH                  1
#define F_CAM_FMON_IRQ_CTI_OUT_STOP_MSK_SEL_POS                      5
#define F_CAM_FMON_IRQ_CTI_OUT_STOP_MSK_SEL_WIDTH                    1
#define F_CAM_FMON_IRQ_CTI_OUT_STOP_MSK_POS                          4
#define F_CAM_FMON_IRQ_CTI_OUT_STOP_MSK_WIDTH                        1
#define F_CAM_FMON_IRQ_CTI_IN_STOP_MSK_3_POS                         3
#define F_CAM_FMON_IRQ_CTI_IN_STOP_MSK_3_WIDTH                       1
#define F_CAM_FMON_IRQ_CTI_IN_STOP_MSK_2_POS                         2
#define F_CAM_FMON_IRQ_CTI_IN_STOP_MSK_2_WIDTH                       1
#define F_CAM_FMON_IRQ_CTI_IN_STOP_MSK_1_POS                         1
#define F_CAM_FMON_IRQ_CTI_IN_STOP_MSK_1_WIDTH                       1
#define F_CAM_FMON_IRQ_CTI_IN_STOP_MSK_0_POS                         0
#define F_CAM_FMON_IRQ_CTI_IN_STOP_MSK_0_WIDTH                       1

#define REG_CAM_FMON_IRQ_SETTING_1                   0x2C
#define F_CAM_FMON_IRQ_TRIG_START_NO_STOP_TIMER_POS                  0
#define F_CAM_FMON_IRQ_TRIG_START_NO_STOP_TIMER_WIDTH                16

#define REG_CAM_FMON_FT_PAT_STATUS_0                 0x30
#define F_CAM_FMON_FT_TEST_STATUS_1_POS                              16
#define F_CAM_FMON_FT_TEST_STATUS_1_WIDTH                            16
#define F_CAM_FMON_FT_TEST_STATUS_0_POS                              0
#define F_CAM_FMON_FT_TEST_STATUS_0_WIDTH                            16

#define REG_CAM_FMON_FT_PAT_STATUS_1                 0x34
#define F_CAM_FMON_FT_TEST_STATUS_3_POS                              16
#define F_CAM_FMON_FT_TEST_STATUS_3_WIDTH                            16
#define F_CAM_FMON_FT_TEST_STATUS_2_POS                              0
#define F_CAM_FMON_FT_TEST_STATUS_2_WIDTH                            16

#define REG_CAM_FMON_FT_PAT_STATUS_2                 0x38
#define F_CAM_FMON_FT_TEST_STATUS_5_POS                              16
#define F_CAM_FMON_FT_TEST_STATUS_5_WIDTH                            16
#define F_CAM_FMON_FT_TEST_STATUS_4_POS                              0
#define F_CAM_FMON_FT_TEST_STATUS_4_WIDTH                            16

#define REG_CAM_FMON_FT_PAT_STATUS_3                 0x3C
#define F_CAM_FMON_FT_TEST_STATUS_7_POS                              16
#define F_CAM_FMON_FT_TEST_STATUS_7_WIDTH                            16
#define F_CAM_FMON_FT_TEST_STATUS_6_POS                              0
#define F_CAM_FMON_FT_TEST_STATUS_6_WIDTH                            16

#define REG_CAM_FMON_FT_PAT_STATUS_4                 0x40
#define F_CAM_FMON_FT_TEST_STATUS_9_POS                              16
#define F_CAM_FMON_FT_TEST_STATUS_9_WIDTH                            16
#define F_CAM_FMON_FT_TEST_STATUS_8_POS                              0
#define F_CAM_FMON_FT_TEST_STATUS_8_WIDTH                            16

#define REG_CAM_FMON_IRQ_TRIG                        0x44
#define F_CAM_FMON_C_IRQ_OUT_MASK4_POS                               24
#define F_CAM_FMON_C_IRQ_OUT_MASK4_WIDTH                             1
#define F_CAM_FMON_C_IRQ_OUT_MASK3_POS                               23
#define F_CAM_FMON_C_IRQ_OUT_MASK3_WIDTH                             1
#define F_CAM_FMON_C_IRQ_OUT_MASK2_POS                               22
#define F_CAM_FMON_C_IRQ_OUT_MASK2_WIDTH                             1
#define F_CAM_FMON_C_IRQ_OUT_MASK1_POS                               21
#define F_CAM_FMON_C_IRQ_OUT_MASK1_WIDTH                             1
#define F_CAM_FMON_C_IRQ_OUT_MASK0_POS                               20
#define F_CAM_FMON_C_IRQ_OUT_MASK0_WIDTH                             1
#define F_CAM_FMON_CSR_IRQ_POL_SEL_OUT_POS                           12
#define F_CAM_FMON_CSR_IRQ_POL_SEL_OUT_WIDTH                         5
#define F_CAM_FMON_CSR_IRQ_POL_SEL_INTERNAL_POS                      4
#define F_CAM_FMON_CSR_IRQ_POL_SEL_INTERNAL_WIDTH                    5
#define F_CAM_FMON_CSR_IRQ_CLR_MODE_POS                              2
#define F_CAM_FMON_CSR_IRQ_CLR_MODE_WIDTH                            1
#define F_CAM_FMON_CSR_IRQ_TRIG_POS                                  1
#define F_CAM_FMON_CSR_IRQ_TRIG_WIDTH                                1
#define F_CAM_FMON_CSR_VERIF_EN_POS                                  0
#define F_CAM_FMON_CSR_VERIF_EN_WIDTH                                1

#define REG_CAM_FMON_DELAY_EXT_0                     0x48
#define F_CAM_FMON_TRIG_WIN_EXT_CNT_3_POS                            21
#define F_CAM_FMON_TRIG_WIN_EXT_CNT_3_WIDTH                          7
#define F_CAM_FMON_TRIG_WIN_EXT_CNT_2_POS                            14
#define F_CAM_FMON_TRIG_WIN_EXT_CNT_2_WIDTH                          7
#define F_CAM_FMON_TRIG_WIN_EXT_CNT_1_POS                            7
#define F_CAM_FMON_TRIG_WIN_EXT_CNT_1_WIDTH                          7
#define F_CAM_FMON_TRIG_WIN_EXT_CNT_0_POS                            0
#define F_CAM_FMON_TRIG_WIN_EXT_CNT_0_WIDTH                          7

#define REG_CAM_FMON_DELAY_EXT_1                     0x4C
#define F_CAM_FMON_TRIG_WIN_EXT_CNT_4_POS                            0
#define F_CAM_FMON_TRIG_WIN_EXT_CNT_4_WIDTH                          8

#define REG_CAM_FMON_WIN_DELAY_CNT                   0x50
#define F_CAM_FMON_TRIG_STOP_WIN_DLY_CNT_3_POS                       21
#define F_CAM_FMON_TRIG_STOP_WIN_DLY_CNT_3_WIDTH                     7
#define F_CAM_FMON_TRIG_STOP_WIN_DLY_CNT_2_POS                       14
#define F_CAM_FMON_TRIG_STOP_WIN_DLY_CNT_2_WIDTH                     7
#define F_CAM_FMON_TRIG_STOP_WIN_DLY_CNT_1_POS                       7
#define F_CAM_FMON_TRIG_STOP_WIN_DLY_CNT_1_WIDTH                     7
#define F_CAM_FMON_TRIG_STOP_WIN_DLY_CNT_0_POS                       0
#define F_CAM_FMON_TRIG_STOP_WIN_DLY_CNT_0_WIDTH                     7

#define REG_CAM_FMON_WIN_DELAY_THR_0                 0x54
#define F_CAM_FMON_TRIG_STOP_FIFO_THR_1_POS                          13
#define F_CAM_FMON_TRIG_STOP_FIFO_THR_1_WIDTH                        13
#define F_CAM_FMON_TRIG_STOP_FIFO_THR_0_POS                          0
#define F_CAM_FMON_TRIG_STOP_FIFO_THR_0_WIDTH                        13

#define REG_CAM_FMON_WIN_DELAY_THR_1                 0x58
#define F_CAM_FMON_TRIG_STOP_FIFO_THR_3_POS                          13
#define F_CAM_FMON_TRIG_STOP_FIFO_THR_3_WIDTH                        13
#define F_CAM_FMON_TRIG_STOP_FIFO_THR_2_POS                          0
#define F_CAM_FMON_TRIG_STOP_FIFO_THR_2_WIDTH                        13

#define REG_CAM_FMON_GCE_EVENT                       0x60
#define F_CAM_FMON_GCE_1_STATUS_POS                                  6
#define F_CAM_FMON_GCE_1_STATUS_WIDTH                                1
#define F_CAM_FMON_GCE_0_STATUS_POS                                  5
#define F_CAM_FMON_GCE_0_STATUS_WIDTH                                1
#define F_CAM_FMON_GCE_CLEAR_POS                                     4
#define F_CAM_FMON_GCE_CLEAR_WIDTH                                   1
#define F_CAM_FMON_CSR_GCE_1_TRIG_POS                                3
#define F_CAM_FMON_CSR_GCE_1_TRIG_WIDTH                              1
#define F_CAM_FMON_CSR_GCE_1_VERIF_EN_POS                            2
#define F_CAM_FMON_CSR_GCE_1_VERIF_EN_WIDTH                          1
#define F_CAM_FMON_CSR_GCE_0_TRIG_POS                                1
#define F_CAM_FMON_CSR_GCE_0_TRIG_WIDTH                              1
#define F_CAM_FMON_CSR_GCE_0_VERIF_EN_POS                            0
#define F_CAM_FMON_CSR_GCE_0_VERIF_EN_WIDTH                          1

#define REG_CAM_FMON_GCE_EVENT_0                     0x64
#define F_CAM_FMON_GCE1_EN_0_POS                                     27
#define F_CAM_FMON_GCE1_EN_0_WIDTH                                   1
#define F_CAM_FMON_GCE0_EN_0_POS                                     26
#define F_CAM_FMON_GCE0_EN_0_WIDTH                                   1
#define F_CAM_FMON_GCE_L_THR_0_POS                                   13
#define F_CAM_FMON_GCE_L_THR_0_WIDTH                                 13
#define F_CAM_FMON_GCE_H_THR_0_POS                                   0
#define F_CAM_FMON_GCE_H_THR_0_WIDTH                                 13

#define REG_CAM_FMON_GCE_EVENT_1                     0x68
#define F_CAM_FMON_GCE1_EN_1_POS                                     27
#define F_CAM_FMON_GCE1_EN_1_WIDTH                                   1
#define F_CAM_FMON_GCE0_EN_1_POS                                     26
#define F_CAM_FMON_GCE0_EN_1_WIDTH                                   1
#define F_CAM_FMON_GCE_L_THR_1_POS                                   13
#define F_CAM_FMON_GCE_L_THR_1_WIDTH                                 13
#define F_CAM_FMON_GCE_H_THR_1_POS                                   0
#define F_CAM_FMON_GCE_H_THR_1_WIDTH                                 13

#define REG_CAM_FMON_GCE_EVENT_2                     0x6C
#define F_CAM_FMON_GCE1_EN_2_POS                                     27
#define F_CAM_FMON_GCE1_EN_2_WIDTH                                   1
#define F_CAM_FMON_GCE0_EN_2_POS                                     26
#define F_CAM_FMON_GCE0_EN_2_WIDTH                                   1
#define F_CAM_FMON_GCE_L_THR_2_POS                                   13
#define F_CAM_FMON_GCE_L_THR_2_WIDTH                                 13
#define F_CAM_FMON_GCE_H_THR_2_POS                                   0
#define F_CAM_FMON_GCE_H_THR_2_WIDTH                                 13

#define REG_CAM_FMON_GCE_EVENT_3                     0x70
#define F_CAM_FMON_GCE1_EN_3_POS                                     27
#define F_CAM_FMON_GCE1_EN_3_WIDTH                                   1
#define F_CAM_FMON_GCE0_EN_3_POS                                     26
#define F_CAM_FMON_GCE0_EN_3_WIDTH                                   1
#define F_CAM_FMON_GCE_L_THR_3_POS                                   13
#define F_CAM_FMON_GCE_L_THR_3_WIDTH                                 13
#define F_CAM_FMON_GCE_H_THR_3_POS                                   0
#define F_CAM_FMON_GCE_H_THR_3_WIDTH                                 13

#define REG_CAM_FMON_C_TMUX_TEST_00                  0x80
#define F_CAM_FMON_C_TXMUX0_TEST_EN_POS                              31
#define F_CAM_FMON_C_TXMUX0_TEST_EN_WIDTH                            1
#define F_CAM_FMON_C_TXMUX0_FIFO_FULL_WINCNT_POS                     16
#define F_CAM_FMON_C_TXMUX0_FIFO_FULL_WINCNT_WIDTH                   8
#define F_CAM_FMON_C_TXMUX0_RGN0_WIN_POS                             0
#define F_CAM_FMON_C_TXMUX0_RGN0_WIN_WIDTH                           15

#define REG_CAM_FMON_C_TMUX_TEST_01                  0x84
#define F_CAM_FMON_C_TXMUX0_RGN0_FIFO_PTR_POS                        16
#define F_CAM_FMON_C_TXMUX0_RGN0_FIFO_PTR_WIDTH                      13
#define F_CAM_FMON_C_TXMUX0_RGN1_FIFO_PTR_POS                        0
#define F_CAM_FMON_C_TXMUX0_RGN1_FIFO_PTR_WIDTH                      13

#define REG_CAM_FMON_C_TMUX_TEST_10                  0x88
#define F_CAM_FMON_C_TXMUX1_TEST_EN_POS                              31
#define F_CAM_FMON_C_TXMUX1_TEST_EN_WIDTH                            1
#define F_CAM_FMON_C_TXMUX1_FIFO_FULL_WINCNT_POS                     16
#define F_CAM_FMON_C_TXMUX1_FIFO_FULL_WINCNT_WIDTH                   8
#define F_CAM_FMON_C_TXMUX1_RGN0_WIN_POS                             0
#define F_CAM_FMON_C_TXMUX1_RGN0_WIN_WIDTH                           15

#define REG_CAM_FMON_C_TMUX_TEST_11                  0x8C
#define F_CAM_FMON_C_TXMUX1_RGN0_FIFO_PTR_POS                        16
#define F_CAM_FMON_C_TXMUX1_RGN0_FIFO_PTR_WIDTH                      13
#define F_CAM_FMON_C_TXMUX1_RGN1_FIFO_PTR_POS                        0
#define F_CAM_FMON_C_TXMUX1_RGN1_FIFO_PTR_WIDTH                      13

#define REG_CAM_FMON_C_TMUX_TEST_20                  0x90
#define F_CAM_FMON_C_TXMUX2_TEST_EN_POS                              31
#define F_CAM_FMON_C_TXMUX2_TEST_EN_WIDTH                            1
#define F_CAM_FMON_C_TXMUX2_FIFO_FULL_WINCNT_POS                     16
#define F_CAM_FMON_C_TXMUX2_FIFO_FULL_WINCNT_WIDTH                   8
#define F_CAM_FMON_C_TXMUX2_RGN0_WIN_POS                             0
#define F_CAM_FMON_C_TXMUX2_RGN0_WIN_WIDTH                           15

#define REG_CAM_FMON_C_TMUX_TEST_21                  0x94
#define F_CAM_FMON_C_TXMUX2_RGN0_FIFO_PTR_POS                        16
#define F_CAM_FMON_C_TXMUX2_RGN0_FIFO_PTR_WIDTH                      13
#define F_CAM_FMON_C_TXMUX2_RGN1_FIFO_PTR_POS                        0
#define F_CAM_FMON_C_TXMUX2_RGN1_FIFO_PTR_WIDTH                      13

#define REG_CAM_FMON_C_TMUX_TEST_30                  0x98
#define F_CAM_FMON_C_TXMUX3_TEST_EN_POS                              31
#define F_CAM_FMON_C_TXMUX3_TEST_EN_WIDTH                            1
#define F_CAM_FMON_C_TXMUX3_FIFO_FULL_WINCNT_POS                     16
#define F_CAM_FMON_C_TXMUX3_FIFO_FULL_WINCNT_WIDTH                   8
#define F_CAM_FMON_C_TXMUX3_RGN0_WIN_POS                             0
#define F_CAM_FMON_C_TXMUX3_RGN0_WIN_WIDTH                           15

#define REG_CAM_FMON_C_TMUX_TEST_31                  0x9C
#define F_CAM_FMON_C_TXMUX3_RGN0_FIFO_PTR_POS                        16
#define F_CAM_FMON_C_TXMUX3_RGN0_FIFO_PTR_WIDTH                      13
#define F_CAM_FMON_C_TXMUX3_RGN1_FIFO_PTR_POS                        0
#define F_CAM_FMON_C_TXMUX3_RGN1_FIFO_PTR_WIDTH                      13

#define REG_CAM_FMON_C_PRFL_TEST_0                   0xA0
#define F_CAM_FMON_C_PRE_FILL_PATGEN_EN_POS                          31
#define F_CAM_FMON_C_PRE_FILL_PATGEN_EN_WIDTH                        1
#define F_CAM_FMON_C_TRIG_PRE_FILL_PATGEN_POS                        30
#define F_CAM_FMON_C_TRIG_PRE_FILL_PATGEN_WIDTH                      1
#define F_CAM_FMON_C_PRE_FILL_URGENT_STR_TIME_POS                    20
#define F_CAM_FMON_C_PRE_FILL_URGENT_STR_TIME_WIDTH                  10
#define F_CAM_FMON_C_PRE_FILL_URGENT_DUR_TIME_POS                    10
#define F_CAM_FMON_C_PRE_FILL_URGENT_DUR_TIME_WIDTH                  10
#define F_CAM_FMON_C_ORG_URGENT_STR_TIME_POS                         0
#define F_CAM_FMON_C_ORG_URGENT_STR_TIME_WIDTH                       10

#define REG_CAM_FMON_C_PRFL_TEST_1                   0xA4
#define F_CAM_FMON_C_ORG_URGENT_DUR_TIME_POS                         22
#define F_CAM_FMON_C_ORG_URGENT_DUR_TIME_WIDTH                       10
#define F_CAM_FMON_C_PATGEN_PORT_TERM_UP_EN_POS                      21
#define F_CAM_FMON_C_PATGEN_PORT_TERM_UP_EN_WIDTH                    1
#define F_CAM_FMON_C_PORT_TERM_UP_STR_TIME_POS                       11
#define F_CAM_FMON_C_PORT_TERM_UP_STR_TIME_WIDTH                     10
#define F_CAM_FMON_C_PATGEN_PORT_TERM_DN_EN_POS                      10
#define F_CAM_FMON_C_PATGEN_PORT_TERM_DN_EN_WIDTH                    1
#define F_CAM_FMON_C_PORT_TERM_DN_STR_TIME_POS                       0
#define F_CAM_FMON_C_PORT_TERM_DN_STR_TIME_WIDTH                     10

#define REG_CAM_FMON_C_PRFL_TEST_2                   0xA8
#define F_CAM_FMON_C_PATGEN_UP_EN_POS                                31
#define F_CAM_FMON_C_PATGEN_UP_EN_WIDTH                              1
#define F_CAM_FMON_C_PATGEN_UP_REQ_STR_TIME_POS                      20
#define F_CAM_FMON_C_PATGEN_UP_REQ_STR_TIME_WIDTH                    10
#define F_CAM_FMON_C_PATGEN_UP_ACK_STR_TIME_POS                      10
#define F_CAM_FMON_C_PATGEN_UP_ACK_STR_TIME_WIDTH                    10

#define REG_CAM_FMON_C_PRFL_TEST_3                   0xAC
#define F_CAM_FMON_C_PATGEN_DN_EN_POS                                31
#define F_CAM_FMON_C_PATGEN_DN_EN_WIDTH                              1
#define F_CAM_FMON_C_PATGEN_DN_REQ_STR_TIME_POS                      20
#define F_CAM_FMON_C_PATGEN_DN_REQ_STR_TIME_WIDTH                    10
#define F_CAM_FMON_C_PATGEN_DN_ACK_STR_TIME_POS                      10
#define F_CAM_FMON_C_PATGEN_DN_ACK_STR_TIME_WIDTH                    10

#define REG_CAM_FMON_IRQ_STATUS_2                    0xE0
#define F_CAM_FMON_IRQ_IP_STATUS_4_POS                               18
#define F_CAM_FMON_IRQ_IP_STATUS_4_WIDTH                             7
#define F_CAM_FMON_IRQ_IP_STATUS_3_POS                               14
#define F_CAM_FMON_IRQ_IP_STATUS_3_WIDTH                             4
#define F_CAM_FMON_IRQ_IP_STATUS_2_POS                               10
#define F_CAM_FMON_IRQ_IP_STATUS_2_WIDTH                             4
#define F_CAM_FMON_IRQ_IP_STATUS_1_POS                               6
#define F_CAM_FMON_IRQ_IP_STATUS_1_WIDTH                             4
#define F_CAM_FMON_IRQ_IP_STATUS_0_POS                               0
#define F_CAM_FMON_IRQ_IP_STATUS_0_WIDTH                             6

#define REG_CAM_FMON_IRQ_STATUS_0                    0xE4
#define F_CAM_FMON_STATUS_IRQ_4_X_POS                                20
#define F_CAM_FMON_STATUS_IRQ_4_X_WIDTH                              7
#define F_CAM_FMON_STATUS_IRQ_TRIG_START_NO_STOP_X_POS               17
#define F_CAM_FMON_STATUS_IRQ_TRIG_START_NO_STOP_X_WIDTH             1
#define F_CAM_FMON_STATUS_IRQ_EXT_CTI_X_POS                          16
#define F_CAM_FMON_STATUS_IRQ_EXT_CTI_X_WIDTH                        1
#define F_CAM_FMON_STATUS_IRQ_3_X_POS                                12
#define F_CAM_FMON_STATUS_IRQ_3_X_WIDTH                              4
#define F_CAM_FMON_STATUS_IRQ_2_X_POS                                8
#define F_CAM_FMON_STATUS_IRQ_2_X_WIDTH                              4
#define F_CAM_FMON_STATUS_IRQ_1_X_POS                                4
#define F_CAM_FMON_STATUS_IRQ_1_X_WIDTH                              4
#define F_CAM_FMON_STATUS_IRQ_0_X_POS                                0
#define F_CAM_FMON_STATUS_IRQ_0_X_WIDTH                              4

#define REG_CAM_FMON_IRQ_STATUS_1                    0xE8
#define F_CAM_FMON_STATUS_IRQ_4_XX_POS                               20
#define F_CAM_FMON_STATUS_IRQ_4_XX_WIDTH                             7
#define F_CAM_FMON_STATUS_IRQ_TRIG_START_NO_STOP_XX_POS              17
#define F_CAM_FMON_STATUS_IRQ_TRIG_START_NO_STOP_XX_WIDTH            1
#define F_CAM_FMON_STATUS_IRQ_EXT_CTI_XX_POS                         16
#define F_CAM_FMON_STATUS_IRQ_EXT_CTI_XX_WIDTH                       1
#define F_CAM_FMON_STATUS_IRQ_3_XX_POS                               12
#define F_CAM_FMON_STATUS_IRQ_3_XX_WIDTH                             4
#define F_CAM_FMON_STATUS_IRQ_2_XX_POS                               8
#define F_CAM_FMON_STATUS_IRQ_2_XX_WIDTH                             4
#define F_CAM_FMON_STATUS_IRQ_1_XX_POS                               4
#define F_CAM_FMON_STATUS_IRQ_1_XX_WIDTH                             4
#define F_CAM_FMON_STATUS_IRQ_0_XX_POS                               0
#define F_CAM_FMON_STATUS_IRQ_0_XX_WIDTH                             4

#define REG_CAM_FMON_DBG_STATUS                      0xEC
#define F_CAM_FMON_O_ELA_TRIG_STATUS_4_POS                           13
#define F_CAM_FMON_O_ELA_TRIG_STATUS_4_WIDTH                         1
#define F_CAM_FMON_O_ELA_TRIG_STATUS_3_POS                           12
#define F_CAM_FMON_O_ELA_TRIG_STATUS_3_WIDTH                         1
#define F_CAM_FMON_O_ELA_TRIG_STATUS_2_POS                           11
#define F_CAM_FMON_O_ELA_TRIG_STATUS_2_WIDTH                         1
#define F_CAM_FMON_O_ELA_TRIG_STATUS_1_POS                           10
#define F_CAM_FMON_O_ELA_TRIG_STATUS_1_WIDTH                         1
#define F_CAM_FMON_O_ELA_TRIG_STATUS_0_POS                           9
#define F_CAM_FMON_O_ELA_TRIG_STATUS_0_WIDTH                         1
#define F_CAM_FMON_CTI_O_STOP_STATUS_POS                             8
#define F_CAM_FMON_CTI_O_STOP_STATUS_WIDTH                           1
#define F_CAM_FMON_CTI_IN_STOP_STATUS_POS                            7
#define F_CAM_FMON_CTI_IN_STOP_STATUS_WIDTH                          1
#define F_CAM_FMON_CTI_O_START_STATUS_POS                            6
#define F_CAM_FMON_CTI_O_START_STATUS_WIDTH                          1
#define F_CAM_FMON_CTI_IN_START_STATUS_POS                           5
#define F_CAM_FMON_CTI_IN_START_STATUS_WIDTH                         1
#define F_CAM_FMON_PRE_FILL_TRIG_STATUS_POS                          4
#define F_CAM_FMON_PRE_FILL_TRIG_STATUS_WIDTH                        1
#define F_CAM_FMON_AXI_TRIG_STATUS_3_POS                             3
#define F_CAM_FMON_AXI_TRIG_STATUS_3_WIDTH                           1
#define F_CAM_FMON_AXI_TRIG_STATUS_2_POS                             2
#define F_CAM_FMON_AXI_TRIG_STATUS_2_WIDTH                           1
#define F_CAM_FMON_AXI_TRIG_STATUS_1_POS                             1
#define F_CAM_FMON_AXI_TRIG_STATUS_1_WIDTH                           1
#define F_CAM_FMON_AXI_TRIG_STATUS_0_POS                             0
#define F_CAM_FMON_AXI_TRIG_STATUS_0_WIDTH                           1

/* FMON_TX_CTRL */
#define F_CAM_FMON_TX_CTRL_P1_DONE_10_POS                           31
#define F_CAM_FMON_TX_CTRL_P1_DONE_10_WIDTH                         1
#define F_CAM_FMON_TX_CTRL_SOF_10_POS                               30
#define F_CAM_FMON_TX_CTRL_SOF_10_WIDTH                             1
#define F_CAM_FMON_TX_CTRL_FULL_10_POS                              29
#define F_CAM_FMON_TX_CTRL_FULL_10_WIDTH                            1
#define F_CAM_FMON_TX_CTRL_IN_DEP_10_POS                            16
#define F_CAM_FMON_TX_CTRL_IN_DEP_10_WIDTH                          13
#define F_CAM_FMON_TX_CTRL_FULL_MASK_10_POS                         15
#define F_CAM_FMON_TX_CTRL_FULL_MASK_10_WIDTH                       1
#define F_CAM_FMON_TX_CTRL_FULL_MASK_0_9_POS                        5
#define F_CAM_FMON_TX_CTRL_FULL_MASK_0_9_WIDTH                      10
#define F_CAM_FMON_TX_CTRL_SRC_SLE_POS                              1
#define F_CAM_FMON_TX_CTRL_SRC_SLE_WIDTH                            4
#define F_CAM_FMON_TX_CTRL_FIFO_MON_EN_POS                          0
#define F_CAM_FMON_TX_CTRL_FIFO_MON_EN_WIDTH                        1

#endif	/* _MTK_CAM_FMON_REGS_H */
