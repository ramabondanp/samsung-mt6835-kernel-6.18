/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __ADSP_REG_H
#define __ADSP_REG_H

/* #define ADSP_BASE in use file */
#define ADSP_A_WDT_STATUS           (ADSP_BASE + 0x030)
#define ADSP_A_WDT_REG              (ADSP_BASE + 0x034)
#define ADSP_B_WDT_STATUS           (ADSP_BASE + 0x5030)
#define ADSP_B_WDT_REG              (ADSP_BASE + 0x5034)
#define WDT_EN_BIT                  (1 << 0)

#define ADSP_SCP2SPM_IPC_CLR        (ADSP_BASE_CFG3 + 0x018)
#define ADSP_WAKEUP_SPM             (0x1 << 1)

#define ADSP_CFGREG_RSV_RW_REG0     (ADSP_BASE_CFG4 + 0x000)
#define ADSP_GENERAL_IRQ_CLR        (ADSP_BASE_CFG4 + 0x014)
#define ADSP_2HOST_IRQ_BIT          (1 << 0)
#define ADSP_AFE2HOST_IRQ_BIT       (1 << 3)
#define ADSP_GENERAL_IRQ_INUSED     \
	(ADSP_A_2HOST_IRQ_BIT | ADSP_B_2HOST_IRQ_BIT \
	| ADSP_A_AFE2HOST_IRQ_BIT | ADSP_B_AFE2HOST_IRQ_BIT)
#define ADSP_SEMAPHORE              (ADSP_BASE_CFG4 + 0x0A0)

#define ADSP_A_IS_WFI               (1 << 0)
#define ADSP_B_IS_WFI               (1 << 1)
#define ADSP_STATUS_MASK            (ADSP_A_IS_WFI | ADSP_B_IS_WFI)

/* tbuf */
#define ADSP_A_TBUF_WPTR            (ADSP_BASE + 0x8c)
#define ADSP_B_TBUF_WPTR            (ADSP_BASE + 0x508c)

/* Register definitions for ADSP SMP on SCP */
#define SCP_CORE0_WDT_IRQ           (ADSP_BASE + 0x030)
#define SCP_CORE0_WDT_CFG           (ADSP_BASE + 0x034)
#define SCP_CORE0_R_GPR0            (ADSP_BASE + 0x040)

#define SCP_CORE1_WDT_IRQ           (ADSP_BASE_CFG2 + 0x030)
#define SCP_CORE1_WDT_CFG           (ADSP_BASE_CFG2 + 0x034)

#define SCP_SEMPAHORE               (ADSP_BASE_CFG3 + 0x004)
#define SCP2SPM_IPC_CLR             (ADSP_BASE_CFG3 + 0x018)

/* replace audio sys cirq */
#define SCP_MBOX5_OUT_IRQ_CLR       (ADSP_BASE_CFG4 + 0x10C)
#endif
