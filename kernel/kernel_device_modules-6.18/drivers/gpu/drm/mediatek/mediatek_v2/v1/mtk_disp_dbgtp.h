/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __MTK_DISP_DBGTP_H__
#define __MTK_DISP_DBGTP_H__


#define FIFO_MON_NUM (4)
#define FIFO_MON_V2_NUM (5)
#define DISPSYS_NUM (4)
#define OVLSYS_NUM (3)
#define MMLSYS_NUM (3)
#define MAX_SMI_MON_NUM (4)
#define SMI_MON_PORT_NUM (4)

/* Display Debug Top Regs */
//DISP_DEBUG_TOP Base address: (+0x3EE8_0000)
#define DISP_DBG_TOP_EN                    0x00
#define DISP_DBG_TOP_RST                   0x04
#define DISP_DBG_TOP_CON                   0x08
#define DISP_TRIGGER_PRD                   REG_FLD_MSB_LSB(17, 0)
#define DISP_PERIODIC_DUMP_EN              REG_FLD_MSB_LSB(20, 20)
#define DISP_FIFO_MON_MODE_EN              REG_FLD_MSB_LSB(21, 21)/* New add REG from MT6995 */
#define DISP_STOP_PERIOD_DUMP              REG_FLD_MSB_LSB(24, 24)
#define DISP_STOP_PERIOD_ONCE              REG_FLD_MSB_LSB(25, 25)
#define DISP_SW_BUSY_EN                    REG_FLD_MSB_LSB(27, 27)/* New add REG from MT6995 */
#define DISP_SW_BUSY                       REG_FLD_MSB_LSB(28, 28)/* New add REG from MT6995 */
#define DISP_DDREN_EN                      REG_FLD_MSB_LSB(29, 29)/* New add REG from MT6995 */
#define DISP_UNDERRUN_CLR                  REG_FLD_MSB_LSB(30, 30)/* New add REG from MT6995 */
#define DISP_RESERVE_BIT                   REG_FLD_MSB_LSB(31, 31)/* New add REG from MT6995 */

#define DISP_DBG_TOP_CON2                  0x0C
#define DISP_DBG_TOP_SWITCH                0x10
#define DISP_DBG_TOP_TIMEOUT               0x14
#define DISP_DBG_TOP_TIMEOUT_EN            REG_FLD_MSB_LSB(0, 0)
#define DISP_DBG_TOP_TIMEOUT_PRD           REG_FLD_MSB_LSB(20, 16)

#define DISP_DBG_TOP_ATID                  0x18
#define DISP_DBG_TOP_ATB_CFG               0x1C
#define DISP_DBG_TOP_ATB_RG1               REG_FLD_MSB_LSB(11, 10)
#define DISP_DBG_TOP_ATB_RG2               REG_FLD_MSB_LSB(9, 9)
#define DISP_DBG_TOP_ATB_RG3               REG_FLD_MSB_LSB(8, 8)
#define DISP_DBG_TOP_ATB_RG4               REG_FLD_MSB_LSB(6, 2)
#define DISP_DBG_TOP_ATB_RG5               REG_FLD_MSB_LSB(1, 1)
#define DISP_DBG_TOP_ATB_RG6               REG_FLD_MSB_LSB(0, 0)

#define DISP_DBG_FIFO_MON_CFG0             0x20
#define DISP_FIFO_MON_EN                   REG_FLD_MSB_LSB(0, 0)
#define DISP_FIFO_MON_INT_THRESHOLD        REG_FLD_MSB_LSB(6, 1)
#define DISP_FIFO_MON_TRIG_THRESHOLD       REG_FLD_MSB_LSB(12, 7)

#define DISP_DBG_FIFO_MON_CFG1             0x24
#define DISP_DBG_FIFO_MON_CFG2             0x28
#define DISP_DBG_FIFO_MON_CFG3             0x2C

#define DISP_DBG_FIFO_MON_RST              0x30
#define DISP_DBG_FIFO_MON_INTEN            0x34
#define DISP_FIFO_MON3_INT_EN              REG_FLD_MSB_LSB(3, 3)
#define DISP_FIFO_MON2_INT_EN              REG_FLD_MSB_LSB(2, 2)
#define DISP_FIFO_MON1_INT_EN              REG_FLD_MSB_LSB(1, 1)
#define DISP_FIFO_MON0_INT_EN              REG_FLD_MSB_LSB(0, 0)

#define DISP_DBG_FIFO_MON_INTSTA           0x38
#define DISP_DBG_FIFO_MON_INT_CLR          0x3C
#define DISP_FIFO_MON3_INT_CLR             REG_FLD_MSB_LSB(3, 3)
#define DISP_FIFO_MON2_INT_CLR             REG_FLD_MSB_LSB(2, 2)
#define DISP_FIFO_MON1_INT_CLR             REG_FLD_MSB_LSB(1, 1)
#define DISP_FIFO_MON0_INT_CLR             REG_FLD_MSB_LSB(0, 0)

#define DISP_DBG_FIFO_MON_UP_INTEN         0x40
#define DISP_FIFO_MON3_UP_INT_EN           REG_FLD_MSB_LSB(3, 3)
#define DISP_FIFO_MON2_UP_INT_EN           REG_FLD_MSB_LSB(2, 2)
#define DISP_FIFO_MON1_UP_INT_EN           REG_FLD_MSB_LSB(1, 1)
#define DISP_FIFO_MON0_UP_INT_EN           REG_FLD_MSB_LSB(0, 0)

#define DISP_DBG_FIFO_MON_UP_INTSTA        0x44
#define DISP_DBG_FIFO_MON_UP_INT_CLR       0x48
#define DISP_FIFO_MON3_UP_INT_CLR          REG_FLD_MSB_LSB(3, 3)
#define DISP_FIFO_MON2_UP_INT_CLR          REG_FLD_MSB_LSB(2, 2)
#define DISP_FIFO_MON1_UP_INT_CLR          REG_FLD_MSB_LSB(1, 1)
#define DISP_FIFO_MON0_UP_INT_CLR          REG_FLD_MSB_LSB(0, 0)

/* New add REG from MT6995 */
#define DISP_DBG_TOP_MTCMOS_PROT           0x20
#define DISP_DBG_FIFO_MON_V2_CFG0          0x100
#define DISP_FIFO_MON_V2_EN                  REG_FLD_MSB_LSB(0, 0)
#define DISP_FIFO_MON_V2_TRIG_STOP_SEL       REG_FLD_MSB_LSB(5, 4)
#define DISP_FIFO_MON_V2_TRIG_THRESHOLD0     REG_FLD_MSB_LSB(13, 8)
#define DISP_FIFO_MON_V2_TRIG_THRESHOLD1     REG_FLD_MSB_LSB(21, 16)
#define DISP_FIFO_MON_V2_TRIG_THRESHOLD2     REG_FLD_MSB_LSB(29, 24)
#define DISP_DBG_FIFO_MON_V2_CFG1          0x104
#define DISP_DBG_FIFO_MON_V2_CFG2          0x108
#define DISP_DBG_FIFO_MON_V2_CFG3          0x10C
#define DISP_DBG_FIFO_MON_V2_CFG4          0x110
#define DISP_DBG_FIFO_MON_V2_RST           0x114
#define DISP_DBG_FIFO_MON_V2_INTEN0        0x118
#define DISP_FIFO_MON_BELOW_THRESHOLD0_INT_EN             REG_FLD_MSB_LSB(0, 0)
#define DISP_FIFO_MON_BELOW_THRESHOLD1_INT_EN             REG_FLD_MSB_LSB(1, 1)
#define DISP_FIFO_MON_BELOW_THRESHOLD2_INT_EN             REG_FLD_MSB_LSB(2, 2)
#define DISP_FIFO_MON_UNDERRUN_INT_EN                     REG_FLD_MSB_LSB(3, 3)
#define DISP_DBG_FIFO_MON_V2_INTEN1        0x11C
#define DISP_DBG_FIFO_MON_V2_INTEN2        0x120
#define DISP_DBG_FIFO_MON_V2_INTEN3        0x124
#define DISP_DBG_FIFO_MON_V2_INTEN4        0x128
#define DISP_DBG_FIFO_MON_V2_INTSTA0       0x12C
#define DISP_DBG_FIFO_MON_V2_INTSTA1       0x130
#define DISP_DBG_FIFO_MON_V2_INTSTA2       0x134
#define DISP_DBG_FIFO_MON_V2_INTSTA3       0x138
#define DISP_DBG_FIFO_MON_V2_INTSTA4       0x13C
#define DISP_DBG_FIFO_MON_V2_UP_INTEN0        0x140
#define DISP_FIFO_MON_BELOW_THRESHOLD0_UP_INT_EN             REG_FLD_MSB_LSB(0, 0)
#define DISP_FIFO_MON_BELOW_THRESHOLD1_UP_INT_EN             REG_FLD_MSB_LSB(1, 1)
#define DISP_FIFO_MON_BELOW_THRESHOLD2_UP_INT_EN             REG_FLD_MSB_LSB(2, 2)
#define DISP_FIFO_MON_UNDERRUN_UP_INT_EN                     REG_FLD_MSB_LSB(3, 3)
#define DISP_DBG_FIFO_MON_V2_UP_INTEN1        0x144
#define DISP_DBG_FIFO_MON_V2_UP_INTEN2        0x148
#define DISP_DBG_FIFO_MON_V2_UP_INTEN3        0x14C
#define DISP_DBG_FIFO_MON_V2_UP_INTEN4        0x150
#define DISP_DBG_FIFO_MON_V2_UP_INTSTA0       0x154
#define DISP_DBG_FIFO_MON_V2_UP_INTSTA1       0x158
#define DISP_DBG_FIFO_MON_V2_UP_INTSTA2       0x15C
#define DISP_DBG_FIFO_MON_V2_UP_INTSTA3       0x160
#define DISP_DBG_FIFO_MON_V2_UP_INTSTA4       0x164
#define DISP_DBG_FIFO_MON_SEL       0x168
#define DISP_FIFO_MON_SEL_EN             REG_FLD_MSB_LSB(0, 0)
#define DISP_FIFO_MON_SEL_               REG_FLD_MSB_LSB(3, 1)
#define DISP_DBG_ARB_FSM_STATUS     0x500
#define DISP_DBG_TOP_FSM_STATUS     0x504


/* DISPSYS */
//MT6993
//Module name: DISPSYS_CONFIG Base address: (+0x3E300000)
//Module name: DISP0B_DISPSYS_CONFIG Base address: (+0x3E500000)
#define DISPSYS_DEBUG_SUBSYS                              0xA10
#define SUBSYS_SMI_TRIG_EN                                REG_FLD_MSB_LSB(17, 17)
#define SUBSYS_DSI_TRIG_EN                                REG_FLD_MSB_LSB(18, 18)
#define SUBSYS_INLINEROTATE_INFO_EN                       REG_FLD_MSB_LSB(19, 19)
#define SUBSYS_CROSSBAR_INFO_EN                           REG_FLD_MSB_LSB(20, 20)
#define SUBSYS_MON_INFO_EN                                REG_FLD_MSB_LSB(21, 21)
#define SUBSYS_MON_ENGINE_EN                              REG_FLD_MSB_LSB(22, 22)
#define SUBSYS_MON_ENGINE_RST                             REG_FLD_MSB_LSB(23, 23)
//smi
#define DISPSYS_DISP_SMI_DBG_MON_LARB0_CON0               0xA14
#define SMI_MON_SLICE_TIME                                REG_FLD_MSB_LSB(11, 0)
#define SMI_MON_DUMP_SEL                                  REG_FLD_MSB_LSB(17, 16)
#define SMI_MON_RST_BY_FRAME                              REG_FLD_MSB_LSB(20, 20)
#define SMI_MON_ENABLE                                    REG_FLD_MSB_LSB(22, 22)
#define DISPSYS_DISP_SMI_DBG_MON_LARB0_MON0_ADDR          0xA18
#define DISPSYS_DISP_SMI_DBG_MON_LARB0_MON0_SEL           0xA1C
#define SMI_MON_PORT_ID                                   REG_FLD_MSB_LSB(4, 0)
#define SMI_MON_PORT_CG_CTL                               REG_FLD_MSB_LSB(5, 5)
#define SMI_MON_PORT_RST                                  REG_FLD_MSB_LSB(6, 6)
#define DISPSYS_DISP_SMI_DBG_MON_LARB0_MON1_ADDR          0xA20
#define DISPSYS_DISP_SMI_DBG_MON_LARB0_MON1_SEL           0xA24
#define DISPSYS_DISP_SMI_DBG_MON_LARB0_MON2_ADDR          0xA28
#define DISPSYS_DISP_SMI_DBG_MON_LARB0_MON2_SEL           0xA2C
#define DISPSYS_DISP_SMI_DBG_MON_LARB0_MON3_ADDR          0xA30
#define DISPSYS_DISP_SMI_DBG_MON_LARB0_MON3_SEL           0xA34
//crossbar
#define PQ_OUT_CROSSBAR_DEBUG_MONITOR_PTR                 0xEBC
#define PQ_IN_CROSSBAR_DEBUG_MONITOR_PTR                  0xEC0
#define PC_OUT_CROSSBAR_DEBUG_MONITOR_PTR                 0xEC4
#define PC_IN_CROSSBAR_DEBUG_MONITOR_PTR                  0xEC8

//MT6995
#define DISPSYS_DEBUG_V2_SUBSYS                           0xA14
#define SUBSYS_ARB_TIMEOUT_VAL                            REG_FLD_MSB_LSB(15, 0)
#define SUBSYS_ARB_PORT_EN                                REG_FLD_MSB_LSB(16, 16)
#define DISPSYS_DEBUG_SUBSYS_INFO_MASK                    0xA18
#define DISPSYS_DEBUG_SUBSYS_CBM0_INFO_MASK               0xA1C
#define DISPSYS_DEBUG_SUBSYS_CBM1_INFO_MASK               0xA20
#define DISPSYS_DEBUG_SUBSYS_INLROT_INFO_MASK             0xA24
#define DISPSYS_DISP_V2_SMI_DBG_MON_LARB0_CON0            0xA28
#define SMI_MON_LARB0_SLICE_TIME                          REG_FLD_MSB_LSB(11, 0)
#define SMI_MON_LARB0_PRECISION                           REG_FLD_MSB_LSB(14, 12)
#define SMI_MON_LARB0_DBG_SEL                             REG_FLD_MSB_LSB(17, 16)
#define SMI_MON_LARB0_FRAME_RST_EN                        REG_FLD_MSB_LSB(20, 20)
#define SMI_MON_LARB0_MON_EN                              REG_FLD_MSB_LSB(22, 22)
#define SMI_MON_LARB0_TIME_FACTOR                         REG_FLD_MSB_LSB(31, 24)
#define DISPSYS_DISP_SMI_DBG_MON_V2_OFFSET                0x14
//crossbar
#define PQ_OUT_CROSSBAR_DEBUG_MONITOR_V2_PTR              0xEA8
#define PQ_IN_CROSSBAR_DEBUG_MONITOR_V2_PTR               0xEAC
#define PC_OUT_CROSSBAR_DEBUG_MONITOR_V2_PTR              0xEB0
#define PC_IN_CROSSBAR_DEBUG_MONITOR_V2_PTR               0xEB4


//Module name: DISPSYS1_CONFIG Base address: (+0x3E700000)
//Module name: DISP1B_DISPSYS1_CONFIG Base address: (+0x3E900000)
#define DISPSYS1_DEBUG_SUBSYS                            0xA14
#define DISPSYS1_DISP_SMI_DBG_MON_LARB0_CON0             0xA18
#define DISPSYS1_DISP_SMI_DBG_MON_LARB0_MON0_ADDR        0xA1C
#define DISPSYS1_DISP_SMI_DBG_MON_LARB0_MON0_SEL         0xA20
#define DISPSYS1_DISP_SMI_DBG_MON_LARB0_MON1_ADDR        0xA24
#define DISPSYS1_DISP_SMI_DBG_MON_LARB0_MON1_SEL         0xA28
#define DISPSYS1_DISP_SMI_DBG_MON_LARB0_MON2_ADDR        0xA2C
#define DISPSYS1_DISP_SMI_DBG_MON_LARB0_MON2_SEL         0xA30
#define DISPSYS1_DISP_SMI_DBG_MON_LARB0_MON3_ADDR        0xA34
#define DISPSYS1_DISP_SMI_DBG_MON_LARB0_MON3_SEL         0xA38
//crossbar
#define SPLITTER_OUT_CROSSBAR_DEBUG_MONITOR_PTR          0xDB0
#define SPLITTER_IN_CROSSBAR_DEBUG_MONITOR_PTR           0xDB4
#define MERGE_OUT_CROSSBAR_DEBUG_MONITOR_PTR             0xDB8
#define INSIDE_PC_CROSSBAR_DEBUG_MONITOR_PTR             0xDBC
#define COMP_OUT_CROSSBAR_DEBUG_MONITOR_PTR              0xDC0

//MT6995
#define DISPSYS1_DEBUG_SUBSYS_INFO_MASK                    0xA18
#define DISPSYS1_DEBUG_SUBSYS_CBM0_INFO_MASK               0xA1C
#define DISPSYS1_DEBUG_SUBSYS_CBM1_INFO_MASK               0xA20
#define DISPSYS1_DEBUG_SUBSYS_INLROT_INFO_MASK             0xA24
#define DISPSYS1_DISP_SMI_DBG_MON_V2_OFFSET                0x10
//crossbar
#define SPLITTER_OUT_CROSSBAR_DEBUG_MONITOR_V2_PTR         0xDA8
#define SPLITTER_IN_CROSSBAR_DEBUG_MONITOR_V2_PTR          0xDAC
#define MERGE_OUT_CROSSBAR_DEBUG_MONITOR_V2_PTR            0xDB0
#define INSIDE_PC_CROSSBAR_DEBUG_MONITOR_V2_PTR            0xDB4
#define COMP_OUT_CROSSBAR_DEBUG_MONITOR_V2_PTR             0xDB8


/* ovlsys */
//Module name: OVLSYS_CONFIG Base address: (+0x32900000)
//Module name: OVL1_OVLSYS_CONFIG Base address: (+0x32C00000)
//Module name: OVL2_OVLSYS_CONFIG Base address: (+0x3E000000)
#define OVLSYS_DEBUG_SUBSYS                                   0xA14
#define OVLSYS_DISP_SMI_DBG_MON_LARB0_CON0                    0xA18
#define OVLSYS_DISP_SMI_DBG_MON_LARB0_MON0_ADDR               0xA1C
#define OVLSYS_DISP_SMI_DBG_MON_LARB0_MON0_SEL                0xA20
#define OVLSYS_DISP_SMI_DBG_MON_LARB0_MON1_ADDR               0xA24
#define OVLSYS_DISP_SMI_DBG_MON_LARB0_MON1_SEL                0xA28
#define OVLSYS_DISP_SMI_DBG_MON_LARB0_MON2_ADDR               0xA2C
#define OVLSYS_DISP_SMI_DBG_MON_LARB0_MON2_SEL                0xA30
#define OVLSYS_DISP_SMI_DBG_MON_LARB0_MON3_ADDR               0xA34
#define OVLSYS_DISP_SMI_DBG_MON_LARB0_MON3_SEL                0xA38
#define OVLSYS_DISP_SMI_DBG_MON_LARB1_CON0                    0xA3C
#define OVLSYS_DISP_SMI_DBG_MON_LARB1_MON0_ADDR               0xA40
#define OVLSYS_DISP_SMI_DBG_MON_LARB1_MON0_SEL                0xA44
#define OVLSYS_DISP_SMI_DBG_MON_LARB1_MON1_ADDR               0xA48
#define OVLSYS_DISP_SMI_DBG_MON_LARB1_MON1_SEL                0xA4C
#define OVLSYS_DISP_SMI_DBG_MON_LARB1_MON2_ADDR               0xA50
#define OVLSYS_DISP_SMI_DBG_MON_LARB1_MON2_SEL                0xA54
#define OVLSYS_DISP_SMI_DBG_MON_LARB1_MON3_ADDR               0xA58
#define OVLSYS_DISP_SMI_DBG_MON_LARB1_MON3_SEL                0xA5C
#define OVLSYS_DISP_SMI_DBG_MON_LARB20_CON0                   0xA60
#define OVLSYS_DISP_SMI_DBG_MON_LARB20_MON0_ADDR              0xA64
#define OVLSYS_DISP_SMI_DBG_MON_LARB20_MON0_SEL               0xA68
#define OVLSYS_DISP_SMI_DBG_MON_LARB20_MON1_ADDR              0xA6C
#define OVLSYS_DISP_SMI_DBG_MON_LARB20_MON1_SEL               0xA70
#define OVLSYS_DISP_SMI_DBG_MON_LARB20_MON2_ADDR              0xA74
#define OVLSYS_DISP_SMI_DBG_MON_LARB20_MON2_SEL               0xA78
#define OVLSYS_DISP_SMI_DBG_MON_LARB20_MON3_ADDR              0xA7C
#define OVLSYS_DISP_SMI_DBG_MON_LARB20_MON3_SEL               0xA80
#define OVLSYS_DISP_SMI_DBG_MON_LARB21_CON0                   0xA84
#define OVLSYS_DISP_SMI_DBG_MON_LARB21_MON0_ADDR              0xA88
#define OVLSYS_DISP_SMI_DBG_MON_LARB21_MON0_SEL               0xA8C
#define OVLSYS_DISP_SMI_DBG_MON_LARB21_MON1_ADDR              0xA90
#define OVLSYS_DISP_SMI_DBG_MON_LARB21_MON1_SEL               0xA94
#define OVLSYS_DISP_SMI_DBG_MON_LARB21_MON2_ADDR              0xA98
#define OVLSYS_DISP_SMI_DBG_MON_LARB21_MON2_SEL               0xA9C
#define OVLSYS_DISP_SMI_DBG_MON_LARB21_MON3_ADDR              0xAA0
#define OVLSYS_DISP_SMI_DBG_MON_LARB21_MON3_SEL               0xAA4
//crossbar
#define OVL_RSZ_IN_CROSSBAR_DEBUG_MONITOR_PTR                 0xE8C
#define OVL_PQ_IN_CROSSBAR_DEBUG_MONITOR_PTR                  0xE90
#define OVL_OUTPROC_OUT_CROSSBAR_DEBUG_MONITOR_PTR            0xE94
#define OVL_EXDMA_OUT_CROSSBAR_DEBUG_MONITOR_PTR              0xE98
#define OVL_BLENDER_OUT_CROSSBAR_DEBUG_MONITOR_PTR            0xE9C

//MT6995
#define OVLSYS_DEBUG_SUBSYS_INFO_MASK                         0xA18
#define OVLSYS_DEBUG_SUBSYS_CBM0_INFO_MASK                    0xA1C
#define OVLSYS_DEBUG_SUBSYS_CBM1_INFO_MASK                    0xA20
#define OVLSYS_DEBUG_SUBSYS_INLROT_INFO_MASK                  0xA24
#define OVLSYS_DISP_SMI_DBG_MON_V2_OFFSET                     0x10
//crossbar
#define OVL_RSZ_IN_CROSSBAR_DEBUG_MONITOR_V2_PTR              0xE54
#define OVL_PQ_IN_CROSSBAR_DEBUG_MONITOR_V2_PTR               0xE58
#define OVL_OUTPROC_OUT_CROSSBAR_DEBUG_MONITOR_V2_PTR         0xE5C
#define OVL_EXDMA_OUT_CROSSBAR_DEBUG_MONITOR_V2_PTR           0xE60
#define OVL_BLENDER_OUT_CROSSBAR_DEBUG_MONITOR_V2_PTR         0xE64

/* mmlsys */
//Module name: MMLSYS_CONFIG Base address: (+0x3200_0000)
//Module name: MML1_MMLSYS_CONFIG Base address: (+0x3230_0000)
//Module name: MML2_MMLSYS_CONFIG Base address: (+0x3260_0000)
#define MMLSYS_DEBUG_SUBSYS                                    0xA0C
#define MMLSYS_DISP_SMI_DBG_MON_LARB0_CON0                     0xA10
#define MMLSYS_DISP_SMI_DBG_MON_LARB0_MON0_ADDR                0xA14
#define MMLSYS_DISP_SMI_DBG_MON_LARB0_MON0_SEL                 0xA18
#define MMLSYS_DISP_SMI_DBG_MON_LARB0_MON1_ADDR                0xA1C
#define MMLSYS_DISP_SMI_DBG_MON_LARB0_MON1_SEL                 0xA20
#define MMLSYS_DISP_SMI_DBG_MON_LARB0_MON2_ADDR                0xA24
#define MMLSYS_DISP_SMI_DBG_MON_LARB0_MON2_SEL                 0xA28
#define MMLSYS_DISP_SMI_DBG_MON_LARB0_MON3_ADDR                0xA2C
#define MMLSYS_DISP_SMI_DBG_MON_LARB0_MON3_SEL                 0xA30
#define MMLSYS_DISP_SMI_DBG_MON_LARB1_CON0                     0xA34
#define MMLSYS_DISP_SMI_DBG_MON_LARB1_MON0_ADDR                0xA38
#define MMLSYS_DISP_SMI_DBG_MON_LARB1_MON0_SEL                 0xA3C
#define MMLSYS_DISP_SMI_DBG_MON_LARB1_MON1_ADDR                0xA40
#define MMLSYS_DISP_SMI_DBG_MON_LARB1_MON1_SEL                 0xA44
#define MMLSYS_DISP_SMI_DBG_MON_LARB1_MON2_ADDR                0xA48
#define MMLSYS_DISP_SMI_DBG_MON_LARB1_MON2_SEL                 0xA4C
#define MMLSYS_DISP_SMI_DBG_MON_LARB1_MON3_ADDR                0xA50
#define MMLSYS_DISP_SMI_DBG_MON_LARB1_MON3_SEL                 0xA54
//crossbar
#define MML_PQ_OUT_CROSSBAR_DEBUG_MONITOR_PTR                  0xF5C
#define MML_PQ_IN_CROSSBAR_DEBUG_MONITOR_PTR                   0xF60

//MT6995
#define MMLSYS_DEBUG_V2_SUBSYS                                 0xA10
#define MMLSYS_DEBUG_SUBSYS_INFO_MASK                          0xA14
#define MMLSYS_DEBUG_SUBSYS_CBM0_INFO_MASK                     0xA18
#define MMLSYS_DEBUG_SUBSYS_CBM1_INFO_MASK                     0xA1C
#define MMLSYS_DEBUG_SUBSYS_INLROT_INFO_MASK                   0xA20
#define MMLSYS_DISP_SMI_DBG_MON_V2_OFFSET                      0x14
//crossbar
#define MML_PQ_OUT_CROSSBAR_DEBUG_MONITOR_V2_PTR               0xF54
#define MML_PQ_IN_CROSSBAR_DEBUG_MONITOR_V2_PTR                0xF58


/* DSI mon config */
#define DSI_MON_EN                               REG_FLD_MSB_LSB(0, 0)
#define DSI_MON_RST_BYF                          REG_FLD_MSB_LSB(4, 4)
#define DSI_MON_SEL_DBG                          REG_FLD_MSB_LSB(15, 0)
#define DSI_MON_SEL_BUF                          REG_FLD_MSB_LSB(31, 16)
#define DSI_MON_TGT_PIX                          REG_FLD_MSB_LSB(14, 0)


enum DISP_DBGTP_VER {
	DBGTP_V1 = 0,
	DBGTP_V2
};

struct dbgtp_dsi {
	bool dsi_mon_en;
	bool dsi_mon_reset_byf;
	unsigned int dsi_mon_sel;
	unsigned int dsi_buf_sel;
	unsigned int dsi_tgt_pix;
};

struct dbgtp_smi {
	bool smi_mon_en;
	bool rst_by_frame;
	unsigned int slice_time;
	unsigned int smi_mon_dump_sel;
	unsigned int smi_mon_addr[SMI_MON_PORT_NUM];
	unsigned int smi_mon_portid[SMI_MON_PORT_NUM];
	bool smi_mon_cg_ctl[SMI_MON_PORT_NUM];
};

struct dbgtp_subsys {
	bool subsys_mon_en;
	bool need_update;
	bool subsys_smi_trig_en;
	bool subsys_dsi_trig_en;
	bool subsys_inlinerotate_info_en;
	bool subsys_crossbar_info_en;
	bool subsys_mon_info_en;
	unsigned int crossbar_mon_cfg0;
	unsigned int crossbar_mon_cfg1;
	unsigned int crossbar_mon_cfg2;
	unsigned int crossbar_mon_cfg3;
	unsigned int crossbar_mon_cfg4;

	struct dbgtp_smi smi_mon[MAX_SMI_MON_NUM];
	struct dbgtp_dsi dsi_mon;
};

struct mtk_dbgtp {
	bool dhdc;  /* display hardware debugging capabilities */
	bool dbgtp_en;
	bool need_update;
	unsigned int dbgtp_switch;
	bool dbgtp_prd_trig_en;
	bool dbgtp_fifo_mon_mode_en;
	bool dbgtp_sw_busy_en;
	bool dbgtp_sw_busy;
	unsigned int dbgtp_trig_prd;
	bool dbgtp_ddren_en;
	bool dbgtp_underrun_clr;
	bool dbgtp_reserve_bit;
	bool dbgtp_timeout_en;
	unsigned int dbgtp_timeout_prd;
	bool dsi_lpc_mon_en;
	bool is_validation_mode;
	bool dbgtp_version;

	/* For camera ELA trace be covered issues */
	bool is_cam_hrt_issue;
	/* For debug top trace cover other trace issues */
	bool is_disp_hrt_issue;
	unsigned int hrt_time_count;

	/* debug FIFO mon */
	bool fifo_mon_en[FIFO_MON_V2_NUM];
	unsigned int fifo_mon_trig_thrd[FIFO_MON_V2_NUM];
	bool fifo_mon_sel;
	unsigned int disp_bwr_sel;

	/* dpc */
	unsigned int dbgtp_dpc_mon_cfg;

	/* subsys */
	struct dbgtp_subsys dispsys[DISPSYS_NUM];
	struct dbgtp_subsys ovlsys[OVLSYS_NUM];
	struct dbgtp_subsys mmlsys[MMLSYS_NUM];
};

struct mtk_drm_private;
struct mtk_drm_crtc;

void mtk_dbgtp_config_restore(struct mtk_drm_private *priv);
void mtk_dbgtp_config(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *cmdq_handle);
void mtk_dbgtp_all_setting_dump(struct mtk_drm_private *priv);
void mtk_dbgtp_all_regs_dump(struct mtk_drm_private *priv);
void mtk_dbgtp_default_cfg_load(struct mtk_drm_private *priv);
void mtk_dbgtp_load_all_open_setting(struct mtk_drm_private *priv);
void mtk_dbgtp_switch(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *cmdq_handle, bool en);
dma_addr_t mtk_get_dbgtp_comp_pa(void);
void mtk_dbgtp_set_mminfra_funnel(bool en);
void mtk_dbgtp_set_trace_top_funnel(bool en);
void mtk_dbgtp_dump_mminfra_funnel(void);
int mtk_dbgtp_dump(void);
void mtk_dbgtp_set_disptrace_funnel(struct cmdq_pkt *cmdq_handle, unsigned int crtl);
void mtk_dbgtp_underrun_clr(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *cmdq_handle);

/* Just for mt6993*/
void mtk_dbgtp_dsi_gce_event_config(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *cmdq_handle);
void mtk_dbgtp_fifo_mon_config(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *cmdq_handle);
void mtk_dbgtp_fifo_mon_set_trig_threshold(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *cmdq_handle);
void mtk_dbgtp_update(struct mtk_drm_private *priv);

struct dbgtp_funcs {
	/* only for mml debug driver */
	void (*dbgtp_mmlsys_config)(struct cmdq_pkt *cmdq_handle, struct cmdq_base *clt_base, unsigned int mmlsys_id,
		resource_size_t config_regs_pa, void __iomem *config_regs);
	void (*dbgtp_mmlsys_config_dump)(void __iomem *config_regs, unsigned int mmlsys_id);
};
#endif
