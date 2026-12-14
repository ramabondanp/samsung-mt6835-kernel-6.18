// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <linux/io.h>
#include <linux/delay.h>
#include <linux/of.h>
#include "adsp_reg.h"
#include "adsp_platform_driver.h"
#include "adsp_platform.h"
#include "adsp_core.h"
#include "scp_helper.h"

#ifdef ADSP_BASE
#undef ADSP_BASE
#endif
#ifdef ADSP_BASE_CFG2
#undef ADSP_BASE_CFG2
#endif
#ifdef ADSP_BASE_CFG3
#undef ADSP_BASE_CFG3
#endif
#ifdef ADSP_BASE_CFG4
#undef ADSP_BASE_CFG4
#endif

#define ADSP_BASE                  mt_base
#define ADSP_BASE_CFG2             mt_base_cfg2
#define ADSP_BASE_CFG3             mt_base_cfg3
#define ADSP_BASE_CFG4             mt_base_cfg4

#define SET_BITS(addr, mask) writel(readl(addr) | (mask), addr)
#define CLR_BITS(addr, mask) writel(readl(addr) & ~(mask), addr)
#define READ_BITS(addr, mask) (readl(addr) & (mask))

static void __iomem *mt_base;
static void __iomem *mt_base_cfg2;
static void __iomem *mt_base_cfg3;
static void __iomem *mt_base_cfg4;

/* map to different register address base on platform */
static void __iomem *sysirq_clr_reg;
static void __iomem *audioirq_clr_reg;
static void __iomem *core_a_wdt_status_reg;
static void __iomem *core_b_wdt_status_reg;
static void __iomem *sys_status_reg;
static void __iomem *semaphore_reg;
static void __iomem *spm_ipc_clr_reg;

/* get chip id */
struct tag_chipid {
	u32 size;
	u32 hw_code;
	u32 hw_subcode;
	u32 hw_ver;
	u32 sw_ver;
};

static struct tag_chipid *chip_id;


static int adsp_get_chipid(void)
{
	struct device_node *node;

	if (!chip_id) {
		node = of_find_node_by_path("/chosen");
		if (!node)
			node = of_find_node_by_path("/chosen@0");
		if (node) {
			chip_id = (struct tag_chipid *) of_get_property(node, "atag,chipid", NULL);
			if (!chip_id) {
				pr_info("could not find atag,chipid in chosen\n");
				return -ENODEV;
			}
		} else {
			pr_info("chosen node not found in device tree\n");
			return -ENODEV;
		}
	}

	return chip_id->sw_ver;
}

/* below access adsp register necessary */
void adsp_mt_clr_sysirq(u32 cid)
{
	writel(ADSP_2HOST_IRQ_BIT, sysirq_clr_reg);
}

void adsp_mt_clr_auidoirq(u32 cid)
{
	if (adsp_get_chipid() > 0) {
		/* route via SCP cfgreg_ap to avoid reg conflict */
		adsp_clr_audioirq_reg(0);
	} else {
		/* just clear correct bits*/
		writel(ADSP_AFE2HOST_IRQ_BIT, audioirq_clr_reg);
	}
}

void adsp_mt_disable_wdt(u32 cid)
{
	if (!is_adsp_on_scp()) {
		adsp_clear_wdt();
	} else {
		SET_BITS(core_a_wdt_status_reg, WDT_EN_BIT);
		SET_BITS(core_b_wdt_status_reg, WDT_EN_BIT);
	}
}

u32 adsp_mt_wdt_status(void)
{
	u32 core_a_val = readl(core_a_wdt_status_reg);
	u32 core_b_val = readl(core_b_wdt_status_reg);

	pr_info("%s(), coreA %d, coreB %d\n", __func__, core_a_val, core_b_val);
	return core_a_val | core_b_val;
}

static void adsp_mt_clr_spm(u32 cid)
{
	if (!is_adsp_on_scp())
		adsp_clr_spm_reg(0); // by SCP team API to avoid reg conflict
	else
		CLR_BITS(spm_ipc_clr_reg, ADSP_WAKEUP_SPM);
}

static u32 adsp_mt_read_adsp_sys_status(u32 cid)
{
	if (adsp_query_state(ADSP_QUERY_PWR_CLK) == false)
		return ADSP_SUSPEND;
	return readl(sys_status_reg);
}

static void adsp_mt_toggle_semaphore(u32 bit)
{
	if (!is_adsp_on_scp())
		adsp_toggle_scp_semaphore(bit);
	else
		writel((1 << bit), semaphore_reg);
}

static u32 adsp_mt_get_semaphore(u32 bit)
{
	if (!is_adsp_on_scp())
		return adsp_get_scp_semaphore(bit);
	else
		return (readl(semaphore_reg) >> bit) & 0x1;
}

static u32 adsp_mt_get_tbuf_wptr_val(u32 core_id)
{
	void __iomem *wptr_reg;

	if (core_id == 0)
		wptr_reg = ADSP_A_TBUF_WPTR;
	else if (core_id == 1)
		wptr_reg = ADSP_B_TBUF_WPTR;
	else
		return 0;

	return readl(wptr_reg) & 0x3f;
}

void adsp_hardware_init(struct adspsys_priv *adspsys)
{
	struct adsp_hardware_operations *hw_ops;

	if (unlikely(!adspsys))
		return;

	mt_base = adspsys->cfg;
	mt_base_cfg2 = adspsys->cfg2;
	mt_base_cfg3 = adspsys->cfg3;
	mt_base_cfg4 = adspsys->cfg4;

	/* map to different register */
	if (!(adspsys->smp_on_scp)) {
		sysirq_clr_reg = ADSP_GENERAL_IRQ_CLR;
		audioirq_clr_reg = ADSP_GENERAL_IRQ_CLR;
		core_a_wdt_status_reg = ADSP_A_WDT_STATUS;
		core_b_wdt_status_reg = ADSP_B_WDT_STATUS;
		sys_status_reg = ADSP_CFGREG_RSV_RW_REG0;
		semaphore_reg = ADSP_SEMAPHORE;
	} else {
		/* Use mbox5 instead of sysirq reg to avoid accessing
		 * unmapped region; sysirq not executed on smp_on_scp.
		 */
		sysirq_clr_reg = SCP_MBOX5_OUT_IRQ_CLR;
		audioirq_clr_reg = SCP_MBOX5_OUT_IRQ_CLR;
		core_a_wdt_status_reg = SCP_CORE0_WDT_IRQ;
		core_b_wdt_status_reg = SCP_CORE1_WDT_IRQ;
		sys_status_reg = SCP_CORE0_R_GPR0;
		semaphore_reg = SCP_SEMPAHORE;
		spm_ipc_clr_reg = SCP2SPM_IPC_CLR;
	}

	/* platform operation initialization */
	hw_ops = &adspsys->hw_ops;

	hw_ops->clr_spm = adsp_mt_clr_spm;
	hw_ops->toggle_semaphore = adsp_mt_toggle_semaphore;
	hw_ops->get_semaphore = adsp_mt_get_semaphore;
	hw_ops->read_adsp_sys_status = adsp_mt_read_adsp_sys_status;
	hw_ops->get_wdt_status = adsp_mt_wdt_status;
	hw_ops->get_tbuf_wptr_val = adsp_mt_get_tbuf_wptr_val;
	/* hw_ops->set_swirq not support */
	/* hw_ops->check_swirq not support */
	/* hw_ops->check_hifi_status not support */
	/* hw_ops->is_adsp_axibus_idle not support */
	/* hw_ops->get_dpsw_status not support */

	/* warm-up call */
	adsp_get_chipid();
}
