// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2020 MediaTek Inc.
 */

#include <linux/spinlock.h>
#include <linux/slab.h>
#include <linux/delay.h>
#include <mt-plat/aee.h>
#include <linux/interrupt.h>
#include <linux/io.h>
//#include <mt-plat/sync_write.h>
#include "scp_ipi_pin.h"
#include "scp_helper.h"
#include "scp_excep.h"
#include "scp_dvfs.h"
#include "sap.h"

static inline void scp_wdt_clear(uint32_t coreid)
{
	coreid == 0 ? writel(B_WDT_IRQ, R_CORE0_WDT_IRQ) :
		writel(B_WDT_IRQ, R_CORE1_WDT_IRQ);
}

static void wait_scp_ready_to_reboot(void)
{
	int retry = 0;
	unsigned long c0, c1;
	bool sap_ready_to_reboot = false;

	/* clr after SCP side INT trigger,
	 * or SCP may lost INT max wait = 200ms
	 */
	for (retry = SCP_WFI_WAIT_TIMEOUT; retry > 0; retry--) {
		c0 = readl(SCP_GPR_CORE0_REBOOT);
		c1 = scpreg.core_nums == 2 ? readl(SCP_GPR_CORE1_REBOOT) :
			CORE_RDY_TO_REBOOT;
		sap_ready_to_reboot = is_sap_ready_to_reboot();
		if ((c0 == CORE_RDY_TO_REBOOT) && (c1 == CORE_RDY_TO_REBOOT)
			&& sap_ready_to_reboot)
			break;
		udelay(2);
	}

	if (retry == 0)
		pr_notice("[SCP] SCP don't stay in wfi c0:%lx c1:%lx sap:%d\n",
			c0, c1, sap_ready_to_reboot);
	udelay(10);
}

/*
 * handler for wdt irq for scp
 * dump scp register
 */
static void scp_A_wdt_handler(struct tasklet_struct *t)
{
	unsigned int reg0 = readl(R_CORE0_WDT_IRQ);
	unsigned int reg1 = scpreg.core_nums == 2 ?
		readl(R_CORE1_WDT_IRQ) : 0;
	unsigned int sap_wdt = is_sap_trigger_wdt();
	int adsp_wdt_get_status = 0;

	if (scpreg.cosubsys_support)
		adsp_wdt_get_status = scp_cosubsys_notify_callback(COSUBSYS_EVENT_GET_ADSP_WDT_STATUS);

	pr_notice("%s: reg0=%x reg1=%x, sap wdt=%x, adsp_wdt_get_status=%x\n",
		__func__, reg0, reg1, sap_wdt, adsp_wdt_get_status);

#if SCP_RECOVERY_SUPPORT
	if (scp_set_reset_status() == RESET_STATUS_STOP) {
		pr_debug("[SCP] start to reset scp...\n");
		scp_dump_last_regs();
		sap_dump_last_regs();
		//scp_send_reset_wq(RESET_TYPE_WDT);
		if (scpreg.cosubsys_support &&
			adsp_wdt_get_status == NOTIFY_OK) {
			scp_send_reset_wq(RESET_TYPE_ADSP_WDT);
		} else {
			scp_send_reset_wq(RESET_TYPE_WDT);
		}
	} else
		pr_notice("%s: scp resetting\n", __func__);
#endif

	wait_scp_ready_to_reboot();

#if SCP_RESERVED_MEM && IS_ENABLED(CONFIG_OF_RESERVED_MEM)
	if (scpreg.secure_dump) {
		if (reg0)
			scp_do_wdt_clear(0);
		if (reg1)
			scp_do_wdt_clear(1);
		if (sap_wdt)
			scp_do_wdt_clear(sap_get_core_id());
		if (adsp_wdt_get_status == NOTIFY_OK)
			scp_cosubsys_notify_callback(COSUBSYS_EVENT_CLR_ADSP_WDT);
	} else
#endif
	{
		if (reg0)
			scp_wdt_clear(0);
		if (reg1)
			scp_wdt_clear(1);
	}
	enable_irq(t->data);
}

DECLARE_TASKLET(scp_A_irq0_tasklet, scp_A_wdt_handler);
DECLARE_TASKLET(scp_A_irq1_tasklet, scp_A_wdt_handler);

/*
 * dispatch scp irq
 * reset scp and generate exception if needed
 * @param irq:      irq id
 * @param dev_id:   should be NULL
 */
irqreturn_t scp_A_irq_handler(int irq, void *dev_id)
{
	disable_irq_nosync(irq);
	if (likely(irq == scpreg.irq0))
		tasklet_schedule(&scp_A_irq0_tasklet);
	else
		tasklet_schedule(&scp_A_irq1_tasklet);
	return IRQ_HANDLED;
}

