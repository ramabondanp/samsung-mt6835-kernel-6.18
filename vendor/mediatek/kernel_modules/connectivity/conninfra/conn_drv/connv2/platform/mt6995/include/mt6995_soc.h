/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef MT6995_SOC_H
#define MT6995_SOC_H

#include <linux/irqreturn.h>

#define PLATFORM_SOC_CHIP_MT6995 0x6995

int consys_co_clock_type_mt6995(void);
int consys_clk_get_from_dts_mt6995(struct platform_device *pdev);
int consys_clock_buffer_ctrl_mt6995(unsigned int enable);
unsigned int consys_soc_chipid_get_mt6995(void);
int consys_platform_spm_conn_ctrl_mt6995(unsigned int enable);
void consys_set_if_pinmux_mt6995(unsigned int enable);
int consys_register_irq_mt6995(struct platform_device *pdev);
void consys_unregister_irq_mt6995(void);
irqreturn_t consys_irq_handler_mt6995(int irq, void* data);

#endif /* MT6995_SOC_H */
