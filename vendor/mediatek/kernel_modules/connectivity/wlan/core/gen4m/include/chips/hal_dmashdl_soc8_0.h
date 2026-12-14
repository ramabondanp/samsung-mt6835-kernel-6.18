/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file   hal_dmashdl_soc8_0.h
*    \brief  DMASHDL HAL API for soc8_0
*
*    This file contains all routines which are exported
     from MediaTek 802.11 Wireless LAN driver stack to GLUE Layer.
*/

#ifndef _HAL_DMASHDL_SOC8_0_H
#define _HAL_DMASHDL_SOC8_0_H

/*******************************************************************************
*                         C O M P I L E R   F L A G S
********************************************************************************
*/

/*******************************************************************************
*                    E X T E R N A L   R E F E R E N C E S
********************************************************************************
*/

/*******************************************************************************
*                              C O N S T A N T S
********************************************************************************
*/
/* === DMASHDL LITE SETTING === */
#define SOC8_0_DMASHDL_LMAC_QUEUE_NUM                  (32)

#define SOC8_0_DMASHDL_PLE_TOTAL_PAGE_SIZE             (0x3E0)
#define SOC8_0_DMASHDL_PSE_TOTAL_PAGE_SIZE             (0x10)
#define SOC8_0_DMASHDL_PKT_PLE_MAX_PAGE                (0x1)
#define SOC8_0_DMASHDL_PKT_PSE_MAX_PAGE                (0x8)

#define SOC8_0_DMASHDL_GROUP_0_CONTROL_EN              (1)
#define SOC8_0_DMASHDL_GROUP_1_CONTROL_EN              (1)
#define SOC8_0_DMASHDL_GROUP_2_CONTROL_EN              (1)
#define SOC8_0_DMASHDL_GROUP_3_CONTROL_EN              (1)
#define SOC8_0_DMASHDL_GROUP_4_CONTROL_EN              (1)
#define SOC8_0_DMASHDL_GROUP_5_CONTROL_EN              (1)
#define SOC8_0_DMASHDL_GROUP_6_CONTROL_EN              (0)
#define SOC8_0_DMASHDL_GROUP_7_CONTROL_EN              (0)
#define SOC8_0_DMASHDL_GROUP_8_CONTROL_EN              (0)
#define SOC8_0_DMASHDL_GROUP_9_CONTROL_EN              (0)
#define SOC8_0_DMASHDL_GROUP_10_CONTROL_EN             (0)
#define SOC8_0_DMASHDL_GROUP_11_CONTROL_EN             (0)
#define SOC8_0_DMASHDL_GROUP_12_CONTROL_EN             (0)
#define SOC8_0_DMASHDL_GROUP_13_CONTROL_EN             (0)
#define SOC8_0_DMASHDL_GROUP_14_CONTROL_EN             (0)
#define SOC8_0_DMASHDL_GROUP_15_CONTROL_EN             (1)

/* Max/Min Quota initial value (Quota can be changed at runtime) */
#define SOC8_0_DMASHDL_GROUP_0_MAX_QUOTA               (0x200)
#define SOC8_0_DMASHDL_GROUP_1_MAX_QUOTA               (0x200)
#define SOC8_0_DMASHDL_GROUP_2_MAX_QUOTA               (0x200)
#define SOC8_0_DMASHDL_GROUP_3_MAX_QUOTA               (0x1ff)
#define SOC8_0_DMASHDL_GROUP_4_MAX_QUOTA               (0x1ff)
#define SOC8_0_DMASHDL_GROUP_5_MAX_QUOTA               (0x1ff)
#define SOC8_0_DMASHDL_GROUP_6_MAX_QUOTA               (0x0)
#define SOC8_0_DMASHDL_GROUP_7_MAX_QUOTA               (0x0)
#define SOC8_0_DMASHDL_GROUP_8_MAX_QUOTA               (0x0)
#define SOC8_0_DMASHDL_GROUP_9_MAX_QUOTA               (0x0)
#define SOC8_0_DMASHDL_GROUP_10_MAX_QUOTA              (0x0)
#define SOC8_0_DMASHDL_GROUP_11_MAX_QUOTA              (0x0)
#define SOC8_0_DMASHDL_GROUP_12_MAX_QUOTA              (0x0)
#define SOC8_0_DMASHDL_GROUP_13_MAX_QUOTA              (0x0)
#define SOC8_0_DMASHDL_GROUP_14_MAX_QUOTA              (0x0)
#define SOC8_0_DMASHDL_GROUP_15_MAX_QUOTA              (0x30)

#define SOC8_0_DMASHDL_GROUP_0_MIN_QUOTA               (0x10)
#define SOC8_0_DMASHDL_GROUP_1_MIN_QUOTA               (0x10)
#define SOC8_0_DMASHDL_GROUP_2_MIN_QUOTA               (0x10)
#define SOC8_0_DMASHDL_GROUP_3_MIN_QUOTA               (0x10)
#define SOC8_0_DMASHDL_GROUP_4_MIN_QUOTA               (0x10)
#define SOC8_0_DMASHDL_GROUP_5_MIN_QUOTA               (0x10)
#define SOC8_0_DMASHDL_GROUP_6_MIN_QUOTA               (0x0)
#define SOC8_0_DMASHDL_GROUP_7_MIN_QUOTA               (0x0)
#define SOC8_0_DMASHDL_GROUP_8_MIN_QUOTA               (0x0)
#define SOC8_0_DMASHDL_GROUP_9_MIN_QUOTA               (0x0)
#define SOC8_0_DMASHDL_GROUP_10_MIN_QUOTA              (0x0)
#define SOC8_0_DMASHDL_GROUP_11_MIN_QUOTA              (0x0)
#define SOC8_0_DMASHDL_GROUP_12_MIN_QUOTA              (0x0)
#define SOC8_0_DMASHDL_GROUP_13_MIN_QUOTA              (0x0)
#define SOC8_0_DMASHDL_GROUP_14_MIN_QUOTA              (0x0)
#define SOC8_0_DMASHDL_GROUP_15_MIN_QUOTA              (0x0)

#define SOC8_0_DMASHDL_QUEUE_0_TO_GROUP                (0x0)   /* LMAC AC00 */
#define SOC8_0_DMASHDL_QUEUE_1_TO_GROUP                (0x0)   /* LMAC AC01 */
#define SOC8_0_DMASHDL_QUEUE_2_TO_GROUP                (0x0)   /* LMAC AC02 */
#define SOC8_0_DMASHDL_QUEUE_3_TO_GROUP                (0x4)   /* LMAC AC03 */
#define SOC8_0_DMASHDL_QUEUE_4_TO_GROUP                (0x1)   /* LMAC AC10 */
#define SOC8_0_DMASHDL_QUEUE_5_TO_GROUP                (0x1)   /* LMAC AC11 */
#define SOC8_0_DMASHDL_QUEUE_6_TO_GROUP                (0x1)   /* LMAC AC12 */
#define SOC8_0_DMASHDL_QUEUE_7_TO_GROUP                (0x4)   /* LMAC AC13 */
#define SOC8_0_DMASHDL_QUEUE_8_TO_GROUP                (0x2)   /* LMAC AC20 */
#define SOC8_0_DMASHDL_QUEUE_9_TO_GROUP                (0x2)   /* LMAC AC21 */
#define SOC8_0_DMASHDL_QUEUE_10_TO_GROUP               (0x2)   /* LMAC AC22 */
#define SOC8_0_DMASHDL_QUEUE_11_TO_GROUP               (0x4)   /* LMAC AC23 */
#define SOC8_0_DMASHDL_QUEUE_12_TO_GROUP               (0x3)   /* LMAC AC30 */
#define SOC8_0_DMASHDL_QUEUE_13_TO_GROUP               (0x3)   /* LMAC AC31 */
#define SOC8_0_DMASHDL_QUEUE_14_TO_GROUP               (0x3)   /* LMAC AC32 */
#define SOC8_0_DMASHDL_QUEUE_15_TO_GROUP               (0x4)   /* LMAC AC33 */
#define SOC8_0_DMASHDL_QUEUE_16_TO_GROUP               (0x5)   /* ALTX */
#define SOC8_0_DMASHDL_QUEUE_17_TO_GROUP               (0x0)   /* BMC */
#define SOC8_0_DMASHDL_QUEUE_18_TO_GROUP               (0x0)   /* BCN */
#define SOC8_0_DMASHDL_QUEUE_19_TO_GROUP               (0x0)   /* HW Reserved */
#define SOC8_0_DMASHDL_QUEUE_20_TO_GROUP               (0x5)   /* TGID=1 ALTX */
#define SOC8_0_DMASHDL_QUEUE_21_TO_GROUP               (0x0)   /* TGID=1 BMC  */
#define SOC8_0_DMASHDL_QUEUE_22_TO_GROUP               (0x0)   /* TGID=1 BCN  */
#define SOC8_0_DMASHDL_QUEUE_23_TO_GROUP               (0x0)   /* HW Reserved */
#define SOC8_0_DMASHDL_QUEUE_24_TO_GROUP               (0x0)   /* NAF */
#define SOC8_0_DMASHDL_QUEUE_25_TO_GROUP               (0x0)   /* NBCN */
#define SOC8_0_DMASHDL_QUEUE_26_TO_GROUP               (0x0)   /* FIXFID */
#define SOC8_0_DMASHDL_QUEUE_27_TO_GROUP               (0x0)   /* Reserved */
#define SOC8_0_DMASHDL_QUEUE_28_TO_GROUP               (0x5)   /* TGID=2 ALTX */
#define SOC8_0_DMASHDL_QUEUE_29_TO_GROUP               (0x0)   /* TGID=2 BMC  */
#define SOC8_0_DMASHDL_QUEUE_30_TO_GROUP               (0x0)   /* TGID=2 BCN  */
#define SOC8_0_DMASHDL_QUEUE_31_TO_GROUP               (0x0)   /* HW Reserved */

enum ENUM_CONCURRENT_TYPE {
	CONCURRENT_6G_6G_AND_2G = 0,
	CONCURRENT_2G_6G_AND_2G,
	CONCURRENT_5G_5G_AND_2G,
	CONCURRENT_2G_5G_AND_2G,
	CONCURRENT_6G_6G_AND_5G,
	CONCURRENT_5G_6G_AND_5G,
	CONCURRENT_SAME_BAND,
	CONCURRENT_TYPE_NUM
};
/*******************************************************************************
*                         D A T A   T Y P E S
********************************************************************************
*/

/*******************************************************************************
*                            P U B L I C   D A T A
********************************************************************************
*/
extern struct DMASHDL_CFG rSoc8_0DmashdlCfg;

/*******************************************************************************
*                           P R I V A T E   D A T A
********************************************************************************
*/

/*******************************************************************************
*                                 M A C R O S
********************************************************************************
*/

/*******************************************************************************
*                  F U N C T I O N   D E C L A R A T I O N S
********************************************************************************
*/

/*******************************************************************************
*                              F U N C T I O N S
********************************************************************************
*/

void soc8_0DmashdlInit(struct ADAPTER *prAdapter);

#endif /* _HAL_DMASHDL_SOC8_0_H */
