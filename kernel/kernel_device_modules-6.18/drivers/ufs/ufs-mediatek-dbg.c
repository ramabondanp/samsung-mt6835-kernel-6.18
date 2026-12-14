// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2019 MediaTek Inc.
 * Authors:
 *	Stanley Chu <stanley.chu@mediatek.com>
 */
#include "linux/err.h"
#include "linux/export.h"
#include "linux/printk.h"
#include "linux/slab.h"
#include <linux/atomic.h>
#include <linux/debugfs.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/interrupt.h>
#include <linux/iopoll.h>
#include <linux/irqdesc.h>
#include <linux/of_address.h>
#include <linux/platform_device.h>
#include <linux/module.h>
#include <linux/proc_fs.h>
#include <linux/regulator/consumer.h>
#include <linux/sched/clock.h>
#include <linux/sched/cputime.h>
#include <linux/sched/debug.h>
#include <linux/sched/task.h>
#include <linux/seq_file.h>
#include <linux/smp.h>
#include <linux/spinlock.h>
#include <linux/sysfs.h>
#include <linux/thermal.h>
#include <linux/tracepoint.h>
#include <linux/phy/phy.h>
#include <sched/sched.h>
#include "governor.h"
#include "ufs_trace_types.h"
#include <ufs/ufshcd.h>
#if IS_ENABLED(CONFIG_MTK_AEE_IPANIC)
#include <mt-plat/mrdump.h>
#endif
#include "ufs-mediatek.h"
#include "ufs-mediatek-dbg.h"
#include "phy-mtk-ufs.h"

/* For bus hang issue debugging */
#if IS_ENABLED(CONFIG_MTK_UFS_DEBUG_BUILD)
#include "../../clk/mediatek/clk-fmeter.h"
#include "../../clk/mediatek/clkchk.h"
#endif

#define MAX_CMD_HIST_ENTRY_CNT (500)
#define UFS_AEE_BUFFER_SIZE (100 * 1024)

#define ufs_mtk_hex_dump(prefix_str, buf, len) do {                       \
	size_t __len = (len);                                            \
	print_hex_dump(KERN_ERR, prefix_str,                             \
		       __len > 4 ? DUMP_PREFIX_OFFSET : DUMP_PREFIX_NONE,\
		       16, 4, buf, __len, false);                        \
} while (0)

/*
 * Currently only ufshba use global variable for trace32 debug
 */
struct ufs_hba *ufshba[HOST_CNT];
EXPORT_SYMBOL_GPL(ufshba);

#define ufshcd_to_dbg(hba) \
	(((struct ufs_mtk_host *)ufshcd_get_variant(hba))->mdbg)

#if IS_ENABLED(CONFIG_MTK_AEE_FEATURE)
#include <mt-plat/aee.h>
#endif

extern void mt_irq_dump_status(unsigned int irq);

void ufs_mtk_eh_abort(struct ufs_hba *hba, unsigned int tag)
{
	struct ufs_mtk_dbg *mdbg = ufshcd_to_dbg(hba);

	if (!mdbg->ufs_abort_aee_count) {
		mdbg->ufs_abort_aee_count++;
		ufs_mtk_dbg_cmd_hist_disable(mdbg);
		ufs_mtk_aee_warning("ufshcd_abort at tag %d", tag);
	}
}
EXPORT_SYMBOL_GPL(ufs_mtk_eh_abort);

void ufs_mtk_eh_unipro_set_lpm(struct ufs_hba *hba, int ret)
{
	int ret2, val = 0;

	/* Check if irq is pending */
	mt_irq_dump_status(hba->irq);

	ret2 = ufshcd_dme_get(hba,
		UIC_ARG_MIB(VS_UNIPROPOWERDOWNCONTROL), &val);
	if (!ret2) {
		dev_info(hba->dev, "%s: Read 0xD0A8 val=%d\n",
			 __func__, val);
	}

	ufs_mtk_aee_warning(
		"Set 0xD0A8 timeout, ret=%d, ret2=%d, 0xD0A8=%d",
		ret, ret2, val);
}
EXPORT_SYMBOL_GPL(ufs_mtk_eh_unipro_set_lpm);

void ufs_mtk_eh_err_cnt(struct ufs_hba *hba)
{
	struct ufs_mtk_dbg *mdbg = ufshcd_to_dbg(hba);
	ktime_t delta_ktime;
	s64 delta_msecs;

	delta_ktime = ktime_sub(local_clock(), mdbg->err_ktime);
	delta_msecs = ktime_to_ms(delta_ktime);

	/* If last error happen more than 72 hrs, clear error count */
	/* Treat errors happen in 3000 ms as one time error */
	if (delta_msecs >= 3000) {
		mdbg->err_ktime = local_clock();
		ufs_mtk_aee_warning("UIC Error");
	}
}
EXPORT_SYMBOL_GPL(ufs_mtk_eh_err_cnt);

#if IS_ENABLED(CONFIG_MTK_UFS_DEBUG_BUILD)
static void __iomem *reg_ufscfg_ao;
static void __iomem *reg_ufscfg_ao_ap;
static void __iomem *reg_ufscfg_pdn;
static void __iomem *reg_vlp_cfg;
static void __iomem *reg_ifrbus_ao;
static void __iomem *reg_pericfg_ao;
static void __iomem *reg_topckgen;
static void __iomem *reg_pcie1ufs_tx;
static void __iomem *reg_pcie1peri_tx;
static void __iomem *reg_pcie1_rsiu;

void ufs_mtk_check_bus_init(u32 ip_ver)
{
	if (ip_ver == IP_VER_MT6991_A0 ||
		ip_ver == IP_VER_MT6991_B0) {
		if (reg_ufscfg_ao == NULL)
			reg_ufscfg_ao = ioremap(0x168A0000, 0x204);
	} else if (ip_ver == IP_VER_MT6995_A0 ||
		   ip_ver == IP_VER_MT6995_B0) {
		reg_pcie1ufs_tx = ioremap(0x16706000, 0x400);
		reg_pcie1peri_tx = ioremap(0x1699E000, 0x400);
		reg_pcie1_rsiu =  ioremap(0x16705000, 0x200);
		reg_ufscfg_ao_ap = ioremap(0x16870000, 0x100);
		/* Enable UFS AXI outstanding monitor */
		writel(0x1, reg_ufscfg_ao_ap + 0x1C);
	} else if (ip_ver == IP_VER_NONE) {
		if (reg_ufscfg_ao == NULL)
			reg_ufscfg_ao = ioremap(0x112B8000, 0xCC);

		if (reg_ufscfg_pdn == NULL)
			reg_ufscfg_pdn = ioremap(0x112BB000, 0xB0);

		if (reg_vlp_cfg == NULL)
			reg_vlp_cfg = ioremap(0x1C00C000, 0x930);

		if (reg_ifrbus_ao == NULL)
			reg_ifrbus_ao = ioremap(0x1002C000, 0xB00);

		if (reg_pericfg_ao == NULL)
			reg_pericfg_ao = ioremap(0x11036000, 0x2A8);

		if (reg_topckgen == NULL)
			reg_topckgen = ioremap(0x10000000, 0x500);

		pr_info("%s: init done\n", __func__);
	}
}
EXPORT_SYMBOL_GPL(ufs_mtk_check_bus_init);

/* only for IP_VER_MT6897 */
#define FM_U_FAXI_CK		3
#define FM_U_CK		44

/* for IP_VER_MT6993 */
#define MT6993_HF_FAES_UFSFDE_0_CK	56
#define MT6993_HF_FUFS_0_CK		57
#define MT6993_HF_FAES_UFSFDE_1_CK	59
#define MT6993_HF_FUFS_1_CK		60
/**
 * ufs_mtk_check_bus_status - Check and handle UFS bus status
 * @hba: Pointer to UFS host bus adapter structure
 * @hang: Boolean flag to indicate whether to check for bus hang or timeout
 *
 * This function checks the status of the UFS bus for the given host controller.
 * If the 'hang' parameter is true, it performs additional diagnostics and
 * handles potential bus hang conditions, such as logging errors.
 * It is typically used for debugging, or periodic health checks to ensure the
 * UFS bus is functioning properly.
 */
void ufs_mtk_check_bus_status(struct ufs_hba *hba, bool hang)
{
	void __iomem *reg;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	u32 i, val;

	if (host->ip_ver == IP_VER_MT6995_A0 ||
	    host->ip_ver == IP_VER_MT6995_B0) {
		/* This dump is for timeout check */
		if (!hang) {
			/*
			 * pcie1ufs 0x16706000
			 * 1. read  0x228        dbg_os_cmd_cnt
			 * 2. write 0x390[2] = 1 enable snapshot
			 * 3. read  0x370        dbg_bus (snapshot detail)
			 * 4. write 0x390[2] = 0 disable snapshot
			 */
			val = readl(reg_pcie1ufs_tx + 0x228);
			dev_err(hba->dev, "PCIE1UFS REG[0x16706228] = 0x%x\n", val);
			writel(readl(reg_pcie1ufs_tx + 0x390) | (1 << 2),
			       reg_pcie1ufs_tx + 0x390);
			val = readl(reg_pcie1ufs_tx + 0x370);
			dev_err(hba->dev, "PCIE1UFS REG[0x16706370] = 0x%x\n", val);
			writel(readl(reg_pcie1ufs_tx + 0x390) & ~(1 << 2),
			       reg_pcie1ufs_tx + 0x390);

			/*
			 * pcie1peri 0x1699E000
			 * 1. read  0x228        dbg_os_cmd_cnt
			 * 2. write 0x390[2] = 1 enable snapshot
			 * 3. read  0x370        dbg_bus (snapshot detail)
			 * 4. write 0x390[2] = 0 disable snapshot
			 */
			val = readl(reg_pcie1peri_tx + 0x228);
			dev_err(hba->dev, "PCIE1PERI REG[0x1699E228] = 0x%x\n", val);
			writel(readl(reg_pcie1peri_tx + 0x390) | (1 << 2),
			       reg_pcie1peri_tx + 0x390);
			val = readl(reg_pcie1peri_tx + 0x370);
			dev_err(hba->dev, "PCIE1PERI REG[0x1699E370] = 0x%x\n", val);
			writel(readl(reg_pcie1peri_tx + 0x390) & ~(1 << 2),
			       reg_pcie1peri_tx + 0x390);

			/* UFS AXI outstanding monitor dump */
			val = readl(reg_ufscfg_ao_ap + 0x24);
			dev_err(hba->dev, "UFS AXI OSTD MON[0x16870024] = 0x%x\n", val);
			val = readl(reg_ufscfg_ao_ap + 0x28);
			dev_err(hba->dev, "UFS AXI OSTD MON[0x16870028] = 0x%x\n", val);

			/* PCIE1 RSIU register dump */
			for (i = 0x80; i <= 0x15F; i += 4) {
				val = readl(reg_pcie1_rsiu + i);
				dev_err(hba->dev, "PCIE1_RSIU[0x16705%03x] = 0x%x\n",
					i, val);
			}
		}
	} else if (host->ip_ver == IP_VER_MT6993) {
		if (host->host_id == 0) {
			if (mt_get_fmeter_freq(MT6993_HF_FUFS_0_CK, CKGEN) == 0)
				pr_err("%s: hf_fufs_0_ck off\n", __func__);
			else if (mt_get_fmeter_freq(MT6993_HF_FAES_UFSFDE_0_CK, CKGEN) == 0)
				pr_err("%s: hf_faes_ufsfde_0_ck off\n", __func__);
			else
				return;
		} else if (host->host_id == 1) {
			if (mt_get_fmeter_freq(MT6993_HF_FUFS_1_CK, CKGEN) == 0)
				pr_err("%s: hf_fufs_1_ck off\n", __func__);
			else if (mt_get_fmeter_freq(MT6993_HF_FAES_UFSFDE_1_CK, CKGEN) == 0)
				pr_err("%s: hf_faes_ufsfde_1_ck off\n", __func__);
			else
				return;
		} else
			return;

		clkchk_external_dump();
		BUG_ON(1);
	} else if (host->ip_ver == IP_VER_MT6991_A0 ||
		host->ip_ver == IP_VER_MT6991_B0) {
		if (reg_ufscfg_ao == NULL)
			return;

		/* Read UFSCFG_AO reg to detect bus hang*/
		reg = reg_ufscfg_ao + 0x180;
		if (readl(reg) != 0x10) {
			pr_err("%s: UFS2PERI_AXI off\n", __func__);
			BUG_ON(1);
		}
	} else if (host->ip_ver == IP_VER_NONE) {
		/* Check ufs clock: ufs_axi_ck and ufs_ck */
		if (mt_get_fmeter_freq(FM_U_CK, CKGEN) == 0) {
			pr_err("%s: hf_fufs_ck off\n", __func__);
			BUG_ON(1);
		}

		if (mt_get_fmeter_freq(FM_U_FAXI_CK, CKGEN) == 0) {
			pr_err("%s: hf_fufs_faxi_ck off\n", __func__);
			BUG_ON(1);
		}

		if ((reg_ufscfg_ao == NULL) || (reg_ufscfg_pdn == NULL) ||
		    (reg_vlp_cfg == NULL) || (reg_ifrbus_ao == NULL) ||
		    (reg_pericfg_ao == NULL) || (reg_topckgen == NULL))
			return;
		/*
		 * bus protect setting:
		 * UFS_AO2FE_SLPPROT_EN 0x112B8050[0] = 0
		 * VLP_TOPAXI_PROTECTEN 0x1C00C210[8:6] = 0
		 * PERISYS_PROTECT_EN 0x1002C0E0[0] = 0
		 * PERISYS_PROTECT_EN 0x1002C0E0[5:4] = 0
		 */
		reg = reg_ufscfg_ao + 0x50;
		if ((readl(reg) & 0x1) != 0) {
			pr_err("%s: UFS_AO2FE_SLPPROT_EN = 0x%x\n", __func__, readl(reg));
			BUG_ON(1);
		}

		reg = reg_vlp_cfg + 0x210;
		if ((readl(reg) & 0x1C0) != 0) {
			pr_err("%s: VLP_TOPAXI_PROTECT_EN = 0x%x\n", __func__, readl(reg));
			BUG_ON(1);
		}

		reg = reg_ifrbus_ao + 0xE0;
		if ((readl(reg) & 0x31) != 0) {
			pr_err("%s: PERISYS_PROTECT_EN_STA_0 = 0x%x\n", __func__, readl(reg));
			BUG_ON(1);
		}

		/*
		 * cg setting:
		 * PERI_CG_1 0x11036014[22] = 0
		 * UFS_PDN_CG_0 0x112BB004[0] = 0
		 * UFS_PDN_CG_0 0x112BB004[3] = 0
		 * UFS_PDN_CG_0 0x112BB004[5] = 0
		 * CLK_CFG_0 0X10000010[9:8] = 2'b10
		 * CLK_CFG_0 0X10000010[12] = 1'b0
		 * CLK_CFG_0 0X10000010[15] = 1'b0
		 * CLK_CFG_0 0X10000010[17:16] = 2'b01
		 * CLK_CFG_0 0X10000010[20] = 1'b0
		 * CLK_CFG_0 0X10000010[23] = 1'b0
		 * CLK_CFG_10 0X100000B0[28] = 1'b0
		 * CLK_CFG_10 0X100000B0[31] = 1'b0
		 */
		reg = reg_pericfg_ao + 0x14;
		if (((readl(reg) >> 22) & 0x1) != 0) {
			pr_err("%s: PERI_CG_1 = 0x%x\n", __func__, readl(reg));
			BUG_ON(1);
		}

		reg = reg_ufscfg_pdn + 0x4;
		if ((readl(reg) & 0x29) != 0) {
			pr_err("%s: UFS_PDN_CG_0 = 0x%x\n", __func__, readl(reg));
			BUG_ON(1);
		}

		reg = reg_topckgen + 0x10;
		if ((readl(reg) & 0x939300) != 0x10200) {
			pr_err("%s: CLK_CFG_0 = 0x%x\n", __func__, readl(reg));
			BUG_ON(1);
		}

		reg = reg_topckgen + 0xB0;
		if (((readl(reg) >> 28) & 0x9) != 0) {
			pr_err("%s: CLK_CFG_10 = 0x%x\n", __func__, readl(reg));
			BUG_ON(1);
		}
	}
}
EXPORT_SYMBOL_GPL(ufs_mtk_check_bus_status);
#endif

static void ufs_mtk_dbg_print_err_hist(struct ufs_hba *hba, char **buff,
				unsigned long *size, struct seq_file *m,
				u32 id, char *err_name)
{
	int i;
	bool found = false;
	struct ufs_event_hist *e;

	if (id >= UFS_EVT_CNT)
		return;

	e = &hba->ufs_stats.event[id];

	for (i = 0; i < UFS_EVENT_HIST_LENGTH; i++) {
		int p = (i + e->pos) % UFS_EVENT_HIST_LENGTH;

		if (e->tstamp[p] == 0)
			continue;
		SPREAD_PRINTF(buff, size, m,
			"%s[%d] = 0x%x at %lld us\n", err_name, p,
			e->val[p], ktime_to_us(e->tstamp[p]));
		found = true;
	}

	if (!found)
		SPREAD_PRINTF(buff, size, m, "No record of %s\n", err_name);
}

/* Convert microseconds to Auto-Hibernate Idle Timer register value */
static u32 ufs_mtk_ahit_to_us(u32 ahit)
{
	int timer = FIELD_GET(UFSHCI_AHIBERN8_TIMER_MASK, ahit);
	int scale = FIELD_GET(UFSHCI_AHIBERN8_SCALE_MASK, ahit);

	for (; scale > 0; --scale)
		timer *= UFSHCI_AHIBERN8_SCALE_FACTOR;

	return timer;
}

/* Print EQTR record summary for host/device */
static void ufs_mtk_dbg_print_eqtr_summary(
	char **buff, unsigned long *size, struct seq_file *m, const char *label,
	u32 gear, u32 rate, struct ufshcd_tx_eqtr_record *rec)
{
	SPREAD_PRINTF(buff, size, m, "%s TX EQTR record summary -\n", label);
	SPREAD_PRINTF(buff, size, m, "Target Power Mode: HS-G%u, Rate-%s\n",
		gear, ufs_hs_rate_to_str(rate));
	SPREAD_PRINTF(buff, size, m, "Most recent record index: %d\n",
		rec->last_record_index);
	SPREAD_PRINTF(buff, size, m, "Most recent record timestamp: %llu us\n",
		ktime_to_us(rec->last_record_ts));
}

/* Print FOM matrix for host/device */
static void ufs_mtk_dbg_print_fom_matrix(
	struct ufs_hba *hba, char **buff, unsigned long *size, struct seq_file *m,
	u8 (*fom_array)[TX_HS_NUM_PRESHOOT][TX_HS_NUM_DEEMPHASIS],
	unsigned long preshoot_bitmap, unsigned long deemphasis_bitmap,
	u32 num_lanes)
{
	u8 p, d, fom_val, fom;
	char str[256], *cur;
	bool precode_en;
	size_t len;
	int lane;

	for (lane = 0; lane < num_lanes; lane++) {
		SPREAD_PRINTF(buff, size, m,
			"TX Lane %d FOM - PreShoot\\DeEmphasis\n", lane);

		cur = str;
		len = sizeof(str) - 1;
		str[sizeof(str) - 1] = '\0';
		SPREAD_PRINTF(&cur, &len, 0, "\\");
		for (d = 0; d < TX_HS_NUM_DEEMPHASIS; d++)
			SPREAD_PRINTF(&cur, &len, 0, "%8d ", d);
		SPREAD_PRINTF(buff, size, m, "%s\n", str);

		for (p = 0; p < TX_HS_NUM_PRESHOOT; p++) {
			cur = str;
			len = sizeof(str) - 1;
			str[sizeof(str) - 1] = '\0';
			SPREAD_PRINTF(&cur, &len, 0, "%d", p);
			for (d = 0; d < TX_HS_NUM_DEEMPHASIS; d++) {
				if (test_bit(p, &preshoot_bitmap) &&
				    test_bit(d, &deemphasis_bitmap)) {
					fom = fom_array[lane][p][d];
					fom_val = fom & RX_FOM_VALUE_MASK;
					precode_en = fom & RX_FOM_PRECODING_EN_BIT;
					SPREAD_PRINTF(&cur, &len, 0, "%8u%s ",
						fom_val, precode_en ? "*" : "");
				} else {
					SPREAD_PRINTF(&cur, &len, 0, "%8s ", "x");
				}
			}
			SPREAD_PRINTF(buff, size, m, "%s\n", str);
		}
	}
}

static void ufs_mtk_dbg_eqtr_dump(struct ufs_hba *hba, char **buff,
			   unsigned long *size, struct seq_file *m)
{
	struct ufs_pa_layer_attr *pwr_info = &hba->max_pwr_info.info;
	unsigned long preshoot_bitmap, deemphasis_bitmap;
	struct ufshcd_tx_eq_params *params;
	struct ufshcd_tx_eqtr_record *rec;
	u32 rate = hba->pwr_info.hs_rate;
	u32 gear = UFS_HS_G6;
	int lane;

	if (!ufshcd_is_tx_eq_supported(hba))
		return;

	params = &hba->tx_eq_params[gear - 1];
	if (!params->is_valid) {
		SPREAD_PRINTF(buff, size, m, "TX EQ params are invalid for HS-G%u, Rate-%s\n",
			gear, ufs_hs_rate_to_str(rate));
		return;
	}

	/* Host EQ settings */
	SPREAD_PRINTF(buff, size, m, "Host TX EQ PreShoot Cap: 0x%02x, DeEmphasis Cap: 0x%02x\n",
		hba->host_preshoot_cap, hba->host_deemphasis_cap);
	for (lane = 0; lane < pwr_info->lane_tx; lane++)
		SPREAD_PRINTF(buff, size, m, "Host TX Lane %d: PreShoot %u, DeEmphasis %u, FOM %u, PreCodeEn %d\n",
			lane, params->host[lane].preshoot,
			params->host[lane].deemphasis,
			params->host[lane].fom_val,
			params->host[lane].precode_en);

	/* Device EQ settings */
	SPREAD_PRINTF(buff, size, m, "Device TX EQ PreShoot Cap: 0x%02x, DeEmphasis Cap: 0x%02x\n",
		   hba->device_preshoot_cap, hba->device_deemphasis_cap);
	for (lane = 0; lane < pwr_info->lane_rx; lane++)
		SPREAD_PRINTF(buff, size, m, "Device TX Lane %d: PreShoot %u, DeEmphasis %u, FOM %u, PreCodeEn %d\n",
			lane, params->device[lane].preshoot,
			params->device[lane].deemphasis,
			params->device[lane].fom_val,
			params->device[lane].precode_en);

	rec = params->eqtr_record;
	if (!rec || !rec->last_record_index) {
		SPREAD_PRINTF(buff, size, m, "No TX EQTR records found for HS-G%u, Rate-%s.\n",
			   gear, ufs_hs_rate_to_str(rate));
		return;
	}

	/* Host EQTR record summary and FOM matrix */
	preshoot_bitmap = (hba->host_preshoot_cap << 1) | 1;
	deemphasis_bitmap = (hba->host_deemphasis_cap << 1) | 1;
	ufs_mtk_dbg_print_eqtr_summary(buff, size, m, "Host", gear, rate, rec);
	ufs_mtk_dbg_print_fom_matrix(hba, buff, size, m, rec->host_fom,
		preshoot_bitmap, deemphasis_bitmap, pwr_info->lane_tx);

	/* Device EQTR record summary and FOM matrix */
	preshoot_bitmap = (hba->device_preshoot_cap << 1) | 1;
	deemphasis_bitmap = (hba->device_deemphasis_cap << 1) | 1;
	ufs_mtk_dbg_print_eqtr_summary(buff, size, m, "Device", gear, rate, rec);
	ufs_mtk_dbg_print_fom_matrix(hba, buff, size, m, rec->device_fom,
		preshoot_bitmap, deemphasis_bitmap, pwr_info->lane_rx);
}

static void ufs_mtk_calc_err_rate(u64 errors, u64 data_cnt, u64 *mantissa,
				  u32 *exponent)
{
	u64 scale = 1;
	u32 exp = 0;
	u64 temp;
	u32 i;

	if (errors == 0 || data_cnt == 0) {
		*mantissa = 0;
		*exponent = 0;
		return;
	}

	/* Calculate exponent: exp = floor(log10(data_cnt / errors)) */
	temp = data_cnt;
	while (temp > errors && exp < 30) {
		temp = div64_u64(temp, 10);
		exp++;
	}

	/* Calculate mantissa with 3 decimal precision
	 * mantissa = (errors * 10^(exp+3)) / data_cnt
	 */
	temp = errors;
	if (exp + 3 <= 18) { /* Safe to multiply */
		for (i = 0; i < exp + 3; i++)
			scale *= 10;
		temp = div64_u64(temp * scale, data_cnt);
	} else {
		/* For very large exponents, scale in steps to avoid overflow */
		for (i = 0; i < exp + 3; i++) {
			temp = div64_u64(temp * 10, data_cnt);
			data_cnt = 1; /* After first division, just multiply */
		}
	}

	*mantissa = temp;
	*exponent = exp;
}

static int ufs_mtk_read_ber_counter(struct ufs_hba *hba, u32 *fec_count,
				    u64 *rec_count, bool peer)
{
	u32 rec_low, rec_high;
	int err;

	if (peer) {
		err = ufshcd_dme_peer_get(hba, UIC_ARG_MIB(PA_TFS_FECERRORCOUNT), fec_count);
		if (err)
			return err;
		err = ufshcd_dme_peer_get(hba, UIC_ARG_MIB(PA_TFS_RECERRORCOUNTL), &rec_low);
		if (err)
			return err;
		err = ufshcd_dme_peer_get(hba, UIC_ARG_MIB(PA_TFS_RECERRORCOUNTH), &rec_high);
		if (err)
			return err;
	} else {
		err = ufshcd_dme_get(hba, UIC_ARG_MIB(PA_TFS_FECERRORCOUNT), fec_count);
		if (err)
			return err;
		err = ufshcd_dme_get(hba, UIC_ARG_MIB(PA_TFS_RECERRORCOUNTL), &rec_low);
		if (err)
			return err;
		err = ufshcd_dme_get(hba, UIC_ARG_MIB(PA_TFS_RECERRORCOUNTH), &rec_high);
		if (err)
			return err;
	}

	*rec_count = ((u64)rec_high << 32) | rec_low;
	return 0;
}

void ufs_mtk_update_ber_record(struct ufs_hba *hba)
{
	struct ufs_mtk_dbg *mdbg = ufshcd_to_dbg(hba);
	struct ufs_mtk_ber *ber;
	u32 host_fec_cur, dev_fec_cur;
	u64 host_rec_cur, dev_rec_cur;
	u32 host_fec_diff, dev_fec_diff;
	u64 host_rec_diff, dev_rec_diff;
	u64 rate_mbps_per_lane, rate_mbps_total;
	u32 series, lanes;
	u64 time_diff_ns;
	u64 total_bits;
	u64 total_bytes;
	u64 total_frames;
	int err;
	int idx;
	unsigned long flags;

	/* Get current link configuration */
	err = ufshcd_dme_get(hba, UIC_ARG_MIB(PA_HSSERIES), &series);
	if (err)
		return;

	err = ufshcd_dme_get(hba, UIC_ARG_MIB(PA_ACTIVETXDATALANES), &lanes);
	if (err)
		return;

	/* Read counters */
	err = ufs_mtk_read_ber_counter(hba, &host_fec_cur, &host_rec_cur, false);
	if (err)
		return;

	err = ufs_mtk_read_ber_counter(hba, &dev_fec_cur, &dev_rec_cur, true);
	if (err)
		return;

	spin_lock_irqsave(&mdbg->ber_lock, flags);
	if (!mdbg->ber) {
		mdbg->ber = devm_kzalloc(hba->dev, sizeof(struct ufs_mtk_ber),
					 GFP_ATOMIC);
	}

	if (!mdbg->ber)
		goto out;

	ber = mdbg->ber;
	idx = ber->idx;

	/* First run */
	if (ber->timestamp[BER_RING_PREV(idx)] == 0) {
		ber->timestamp[idx] = ktime_get_ns();
		ber->host_fec[idx] = host_fec_cur;
		ber->host_rec[idx] = host_rec_cur;
		ber->dev_fec[idx] = dev_fec_cur;
		ber->dev_rec[idx] = dev_rec_cur;
		ber->idx = (idx + 1) % BER_RING_SIZE;
		goto out;
	}

	/* Avoid recording too frequently (< 1sec) */
	if ((ktime_get_ns() - ber->timestamp[BER_RING_PREV(idx)]) < 1000000000ULL)
		goto out;

	/* Rate calculation. Currently only support G6 */
	rate_mbps_per_lane = series == 1 ? 39936 : 46592;
	rate_mbps_total = rate_mbps_per_lane * lanes;

	/* Calculate total bits: rate(Mbps) * time(ns) / 1000 */
	ber->timestamp[idx] = ktime_get_ns();
	time_diff_ns = ber->timestamp[idx] - ber->timestamp[BER_RING_PREV(idx)];
	total_bits = div64_u64(rate_mbps_total * time_diff_ns, 1000);
	total_bytes = total_bits >> 3;
	total_frames = total_bytes >> 8; /* 256 bytes per frame */

	ber->host_fec[idx] = host_fec_cur;
	ber->host_rec[idx] = host_rec_cur;
	ber->dev_fec[idx]  = dev_fec_cur;
	ber->dev_rec[idx]  = dev_rec_cur;

	/* Diff with previous values */
	host_fec_diff = host_fec_cur - ber->host_fec[BER_RING_PREV(idx)];
	dev_fec_diff  = dev_fec_cur  - ber->dev_fec[BER_RING_PREV(idx)];
	host_rec_diff = host_rec_cur - ber->host_rec[BER_RING_PREV(idx)];
	dev_rec_diff  = dev_rec_cur  - ber->dev_rec[BER_RING_PREV(idx)];

	/* FEC: frame error rate (errors / total_frames) */
	ufs_mtk_calc_err_rate(host_fec_diff, total_frames, &ber->host_fec_m[idx], &ber->host_fec_e[idx]);
	ufs_mtk_calc_err_rate(dev_fec_diff,  total_frames, &ber->dev_fec_m[idx],  &ber->dev_fec_e[idx]);
	/* REC: symbol error rate (errors / total_bytes) */
	ufs_mtk_calc_err_rate(host_rec_diff, total_bytes, &ber->host_rec_m[idx], &ber->host_rec_e[idx]);
	ufs_mtk_calc_err_rate(dev_rec_diff,  total_bytes, &ber->dev_rec_m[idx],  &ber->dev_rec_e[idx]);

	ber->idx = (idx + 1) % BER_RING_SIZE;

out:
	spin_unlock_irqrestore(&mdbg->ber_lock, flags);
}
EXPORT_SYMBOL_GPL(ufs_mtk_update_ber_record);

void ufs_mtk_dbg_record_re_adapt(struct ufs_hba *hba, int t0, int t1)
{
	struct ufs_mtk_dbg *mdbg = ufshcd_to_dbg(hba);
	struct ufs_mtk_re_adapt_rec *rec;
	int idx;

	if (!mdbg->re_adapt_rec) {
		mdbg->re_adapt_rec = devm_kzalloc(hba->dev,
				sizeof(struct ufs_mtk_re_adapt_rec), GFP_KERNEL);
		if (!mdbg->re_adapt_rec)
			return;
	}

	rec = mdbg->re_adapt_rec;
	idx = rec->idx;

	rec->timestamp[idx] = ktime_get_ns();
	rec->t0[idx] = t0;
	rec->t1[idx] = t1;
	rec->idx = (idx + 1) % RE_ADAPT_RING_SIZE;
}
EXPORT_SYMBOL_GPL(ufs_mtk_dbg_record_re_adapt);

void ufs_mtk_dbg_ber_work(struct work_struct *work)
{
	struct ufs_mtk_host *host = container_of(work, struct ufs_mtk_host, ber_work.work);
	struct ufs_hba *hba = host->hba;

	/* Only schedule/update BER for gear 6 and above */
	if (hba->pwr_info.gear_tx < UFS_HS_G6 ||
	    hba->pwr_info.gear_rx < UFS_HS_G6)
		return;

	ufs_mtk_update_ber_record(hba);
	schedule_delayed_work(&host->ber_work, msecs_to_jiffies(10000));
}
EXPORT_SYMBOL_GPL(ufs_mtk_dbg_ber_work);

static void ufs_mtk_dbg_print_info(struct ufs_hba *hba, char **buff,
				unsigned long *size, struct seq_file *m)
{
	struct ufs_mtk_host *host;
	struct ufs_mtk_dbg *mdbg;
	int i, curr, prev;

	if (!hba)
		return;

	host = ufshcd_get_variant(hba);
	mdbg = ufshcd_to_dbg(hba);

	/* Host state */
	SPREAD_PRINTF(buff, size, m,
		      "UFS Host state=%d, host id=%d\n",
		      hba->ufshcd_state, host->host_id);
	SPREAD_PRINTF(buff, size, m,
		      "outstanding reqs=0x%lx tasks=0x%lx\n",
		      hba->outstanding_reqs, hba->outstanding_tasks);
	SPREAD_PRINTF(buff, size, m,
		      "saved_err=0x%x, saved_uic_err=0x%x\n",
		      hba->saved_err, hba->saved_uic_err);
	SPREAD_PRINTF(buff, size, m,
		      "Device power mode=%d, UIC link state=%d\n",
		      hba->curr_dev_pwr_mode, hba->uic_link_state);
	SPREAD_PRINTF(buff, size, m,
		      "PM in progress=%d, sys. suspended=%d\n",
		      hba->pm_op_in_progress, hba->is_sys_suspended);
	SPREAD_PRINTF(buff, size, m,
		      "Auto BKOPS=%d, Host self-block=%d\n",
		      hba->auto_bkops_enabled,
		      hba->host->host_self_blocked);
	SPREAD_PRINTF(buff, size, m, "AHIT=0x%x, %dus\n", hba->ahit,
		      ufs_mtk_ahit_to_us(hba->ahit));
	SPREAD_PRINTF(buff, size, m,
		      "Clk scale sup./en.=%d/%d, suspend sts/cnt=%d/%d, active_reqs=%d, min/max g.=G%d/G%d, polling_ms=%d, upthr=%d, downthr=%d\n",
		    !!ufshcd_is_clkscaling_supported(hba),
			hba->clk_scaling.is_enabled,
			hba->clk_scaling.is_suspended,
			(hba->devfreq ? atomic_read(&hba->devfreq->suspend_count) : 0xFF),
			hba->clk_scaling.active_reqs,
			hba->clk_scaling.min_gear,
			hba->clk_scaling.saved_pwr_info.gear_rx,
			hba->vps->devfreq_profile.polling_ms,
			hba->vps->ondemand_data.upthreshold,
			hba->vps->ondemand_data.downdifferential);
	if (ufshcd_is_clkgating_allowed(hba))
		SPREAD_PRINTF(buff, size, m,
			      "Clk gate=%d, suspended=%d, active_reqs=%d\n",
			      hba->clk_gating.state,
			      hba->clk_gating.is_suspended,
			      hba->clk_gating.active_reqs);
	else
		SPREAD_PRINTF(buff, size, m,
			      "clk_gating is disabled\n");
	if (host->mclk.reg_vcore && !in_interrupt() && !irqs_disabled() &&
	    preempt_count() == 0) {
		SPREAD_PRINTF(buff, size, m,
			      "Vcore = %d uv\n",
			      regulator_get_voltage(host->mclk.reg_vcore));
	} else {
		SPREAD_PRINTF(buff, size, m,
			      "Vcore = ? uv, in_interrupt:%ld, irqs_disabled:%d, preempt_count:%d\n",
			      in_interrupt(), irqs_disabled(), preempt_count());
	}
#ifdef CONFIG_PM
	SPREAD_PRINTF(buff, size, m,
		      "Runtime PM: req=%d, status:%d, err:%d\n",
		      hba->dev->power.request,
		      hba->dev->power.runtime_status,
		      hba->dev->power.runtime_error);
#endif
	SPREAD_PRINTF(buff, size, m,
		      "error handling flags=0x%x, req. abort count=%d\n",
		      hba->eh_flags, hba->req_abort_count);
	SPREAD_PRINTF(buff, size, m,
		      "Host capabilities=0x%x, hba-caps=0x%x, mtk-caps:0x%x\n",
		      hba->capabilities, hba->caps, host->caps);

	SPREAD_PRINTF(buff, size, m,
		      "Host crypto support=%s, caps=%s\n",
		      (hba->capabilities & MASK_CRYPTO_SUPPORT) ? "Yes" : "No",
		      (hba->caps & UFSHCD_CAP_CRYPTO) ? "Yes" : "No");

	SPREAD_PRINTF(buff, size, m,
		      "quirks=0x%x, dev. quirks=0x%x\n", hba->quirks,
		      hba->dev_quirks);
	SPREAD_PRINTF(buff, size, m,
		      "ver. host=0x%x, dev=0x%x\n", hba->ufs_version, hba->dev_info.wspecversion);
	SPREAD_PRINTF(buff, size, m,
		      "last_hibern8_exit_tstamp at %lld us, hibern8_exit_cnt = %d\n",
		      ktime_to_us(hba->ufs_stats.last_hibern8_exit_tstamp),
		      hba->ufs_stats.hibern8_exit_cnt);

	if (host->tz_name && !IS_ERR_OR_NULL(host->tz) &&
	    (hba->pwr_info.gear_tx >= UFS_HS_G6 ||
	     hba->pwr_info.gear_rx >= UFS_HS_G6)) {
		if (!in_interrupt() && !irqs_disabled() &&
		    preempt_count() == 0) {
			int temp = THERMAL_TEMP_INVALID, ret;

			ret = thermal_zone_get_temp(host->tz, &temp);
			if (ret)
				SPREAD_PRINTF(buff, size, m,
					"G6 PMC temp: %d, Current temp: ?? (ret = %d)\n",
					host->host_temp, ret);
			else
				SPREAD_PRINTF(buff, size, m,
					"G6 PMC temp: %d, Current temp: %d\n",
					host->host_temp, temp);


		} else {
			SPREAD_PRINTF(buff, size, m,
				      "G6 PMC temp: %d, Current temp: ?\n",
				      host->host_temp);
		}
	}

	/* Re-adapt history */
	if (mdbg->re_adapt_rec) {
		struct ufs_mtk_re_adapt_rec *rec = mdbg->re_adapt_rec;
		int i, slot;

		SPREAD_PRINTF(buff, size, m,
			      "Re-adapt history:\n");
		SPREAD_PRINTF(buff, size, m,
			      "    Timestamp   |  T0(mC) |  T1(mC)\n");

		for (i = 0; i < RE_ADAPT_RING_SIZE; i++) {
			slot = (rec->idx + i) % RE_ADAPT_RING_SIZE;
			if (!rec->timestamp[slot])
				continue;
			SPREAD_PRINTF(buff, size, m,
				      " [%5llu.%06llu] | %7d | %7d\n",
				      div_u64(rec->timestamp[slot], 1000000000ULL),
				      div_u64(rec->timestamp[slot] % 1000000000ULL, 1000),
				      rec->t0[slot],
				      rec->t1[slot]);
		}
	}
	/* BER DUMP */
	if (mdbg->ber) {
		SPREAD_PRINTF(buff, size, m,
			      "Error Rate History (Diff value in every 10s, Gear >= G6):\n");
		SPREAD_PRINTF(buff, size, m,
			      "    Timestamp   | H-FEC | H-REC | D-FEC | D-REC | H-FEC FER  | H-REC SER  | D-FEC FER  | D-REC SER\n");

		for (i = 1; i < BER_RING_SIZE; i++) {
			curr = (mdbg->ber->idx + i) % BER_RING_SIZE;
			if (!mdbg->ber->timestamp[curr])
				continue;

			prev = BER_RING_PREV(curr);
			SPREAD_PRINTF(buff, size, m,
				      " [%5llu.%06llu] | %5u | %5llu | %5u | %5llu | %1d.%.3d E-%2d | %1d.%.3d E-%2d | %1d.%.3d E-%2d | %1d.%.3d E-%2d\n",
				      div_u64(mdbg->ber->timestamp[curr], 1000000000ULL),
				      div_u64(mdbg->ber->timestamp[curr] % 1000000000ULL, 1000),
				      mdbg->ber->host_fec[curr] - mdbg->ber->host_fec[prev],
				      mdbg->ber->host_rec[curr] - mdbg->ber->host_rec[prev],
				      mdbg->ber->dev_fec[curr] - mdbg->ber->dev_fec[prev],
				      mdbg->ber->dev_rec[curr] - mdbg->ber->dev_rec[prev],
				      (u32)(mdbg->ber->host_fec_m[curr] / 1000),
				      (u32)(mdbg->ber->host_fec_m[curr] % 1000),
				      mdbg->ber->host_fec_e[curr],
				      (u32)(mdbg->ber->host_rec_m[curr] / 1000),
				      (u32)(mdbg->ber->host_rec_m[curr] % 1000),
				      mdbg->ber->host_rec_e[curr],
				      (u32)(mdbg->ber->dev_fec_m[curr] / 1000),
				      (u32)(mdbg->ber->dev_fec_m[curr] % 1000),
				      mdbg->ber->dev_fec_e[curr],
				      (u32)(mdbg->ber->dev_rec_m[curr] / 1000),
				      (u32)(mdbg->ber->dev_rec_m[curr] % 1000),
				      mdbg->ber->dev_rec_e[curr]);
		}
	}

	/* PWR info */
	SPREAD_PRINTF(buff, size, m,
		      "[RX, TX]: gear=[%d, %d], lane[%d, %d], pwr[%d, %d], rate = %d\n",
		      hba->pwr_info.gear_rx, hba->pwr_info.gear_tx,
		      hba->pwr_info.lane_rx, hba->pwr_info.lane_tx,
		      hba->pwr_info.pwr_rx,
		      hba->pwr_info.pwr_tx,
		      hba->pwr_info.hs_rate);

	if (hba->ufs_device_wlun) {
		/* Device info */
		SPREAD_PRINTF(buff, size, m,
			      "Device vendor=%.8s, model=%.16s, rev=%.4s\n",
			      hba->ufs_device_wlun->vendor,
			      hba->ufs_device_wlun->model, hba->ufs_device_wlun->rev);
	}
	SPREAD_PRINTF(buff, size, m,
		      "MCQ sup./en.: %d/%d, nr_hw_queues=%d\n",
		      hba->mcq_sup, hba->mcq_enabled, hba->nr_hw_queues);
	SPREAD_PRINTF(buff, size, m,
		      "nutrs=%d, dev_info.bqueuedepth=%d\n",
		      hba->nutrs, hba->dev_info.bqueuedepth);

	if (hba->dev_info.wspecversion >= 0x0500)
		ufs_mtk_dbg_eqtr_dump(hba, buff, size, m);

	/* Error history */
	ufs_mtk_dbg_print_err_hist(hba, buff, size, m,
			      UFS_EVT_PA_ERR, "pa_err");
	ufs_mtk_dbg_print_err_hist(hba, buff, size, m,
			      UFS_EVT_DL_ERR, "dl_err");
	ufs_mtk_dbg_print_err_hist(hba, buff, size, m,
			      UFS_EVT_NL_ERR, "nl_err");
	ufs_mtk_dbg_print_err_hist(hba, buff, size, m,
			      UFS_EVT_TL_ERR, "tl_err");
	ufs_mtk_dbg_print_err_hist(hba, buff, size, m,
			      UFS_EVT_DME_ERR, "dme_err");
	ufs_mtk_dbg_print_err_hist(hba, buff, size, m,
			      UFS_EVT_AUTO_HIBERN8_ERR,
			      "auto_hibern8_err");
	ufs_mtk_dbg_print_err_hist(hba, buff, size, m,
			      UFS_EVT_FATAL_ERR, "fatal_err");
	ufs_mtk_dbg_print_err_hist(hba, buff, size, m,
			      UFS_EVT_LINK_STARTUP_FAIL,
			      "link_startup_fail");
	ufs_mtk_dbg_print_err_hist(hba, buff, size, m,
			      UFS_EVT_RESUME_ERR, "resume_fail");
	ufs_mtk_dbg_print_err_hist(hba, buff, size, m,
			      UFS_EVT_SUSPEND_ERR, "suspend_fail");
	ufs_mtk_dbg_print_err_hist(hba, buff, size, m,
			      UFS_EVT_WL_RES_ERR, "wlun resume_fail");
	ufs_mtk_dbg_print_err_hist(hba, buff, size, m,
			      UFS_EVT_WL_SUSP_ERR, "wlun suspend_fail");
	ufs_mtk_dbg_print_err_hist(hba, buff, size, m,
			      UFS_EVT_DEV_RESET, "dev_reset");
	ufs_mtk_dbg_print_err_hist(hba, buff, size, m,
			      UFS_EVT_HOST_RESET, "host_reset");
	ufs_mtk_dbg_print_err_hist(hba, buff, size, m,
			      UFS_EVT_ABORT, "task_abort");
}

static int cmd_hist_get_entry(struct ufs_mtk_dbg *mdbg)
{
	unsigned long flags;
	unsigned int ptr;

	spin_lock_irqsave(&mdbg->cmd_hist_lock, flags);
	mdbg->cmd_hist_ptr++;
	if (mdbg->cmd_hist_ptr >= MAX_CMD_HIST_ENTRY_CNT)
		mdbg->cmd_hist_ptr = 0;
	ptr = mdbg->cmd_hist_ptr;

	mdbg->cmd_hist_cnt++;
	spin_unlock_irqrestore(&mdbg->cmd_hist_lock, flags);

	/* Initialize common fields */
	mdbg->cmd_hist[ptr].cpu = smp_processor_id();
	mdbg->cmd_hist[ptr].duration = 0;
	mdbg->cmd_hist[ptr].pid = current->pid;
	mdbg->cmd_hist[ptr].time = local_clock();

	return ptr;
}

static int cmd_hist_get_prev_ptr(int ptr)
{
	if (ptr == 0)
		return MAX_CMD_HIST_ENTRY_CNT - 1;
	else
		return (ptr - 1);
}

static void probe_android_vh_ufs_send_tm_command(void *data, struct ufs_hba *hba,
						 int tag, int str_t)
{
	u8 tm_func;
	int ptr, lun, task_tag;
	enum cmd_hist_event event = CMD_UNKNOWN;
	enum ufs_trace_str_t _str_t = str_t;
	struct utp_task_req_desc *d = &hba->utmrdl_base_addr[tag];
	struct cmd_hist_struct *cmd_hist;
	struct ufs_mtk_dbg *mdbg = ufshcd_to_dbg(hba);

	if (IS_ERR_OR_NULL(mdbg))
		return;

	if (!mdbg->cmd_hist_enabled)
		return;

	lun = (be32_to_cpu(d->upiu_req.req_header.dword_0) >> 8) & 0xFF;
	task_tag = be32_to_cpu(d->upiu_req.input_param2);
	tm_func = (be32_to_cpu(d->upiu_req.req_header.dword_1) >> 16) & 0xFFFF;

	switch (_str_t){
	case UFS_TM_SEND:
		event = CMD_TM_SEND;
		break;
	case UFS_TM_COMP:
		event = CMD_TM_COMPLETED;
		break;
	case UFS_TM_ERR:
		event = CMD_TM_COMPLETED_ERR;
		break;
	default:
		pr_notice("%s: undefined TM command (0x%x)", __func__, _str_t);
		break;
	}

	ptr = cmd_hist_get_entry(mdbg);

	cmd_hist = mdbg->cmd_hist;
	cmd_hist[ptr].event = event;
	cmd_hist[ptr].cmd.tm.lun = lun;
	cmd_hist[ptr].cmd.tm.tag = tag;
	cmd_hist[ptr].cmd.tm.task_tag = task_tag;
	cmd_hist[ptr].cmd.tm.tm_func = tm_func;
}

static void cmd_hist_add_dev_cmd(struct ufs_hba *hba,
				 struct ufshcd_lrb *lrbp,
				 enum cmd_hist_event event)
{
	int ptr;
	struct ufs_mtk_dbg *mdbg = ufshcd_to_dbg(hba);

	if (IS_ERR_OR_NULL(mdbg))
		return;

	ptr = cmd_hist_get_entry(mdbg);

	mdbg->cmd_hist[ptr].event = event;
	mdbg->cmd_hist[ptr].cmd.dev.type = hba->dev_cmd.type;
	mdbg->cmd_hist[ptr].cmd.dev.tag = lrbp->task_tag;

	if (hba->dev_cmd.type == DEV_CMD_TYPE_NOP)
		return;

	if (hba->mcq_enabled)
		mdbg->cmd_hist[ptr].cmd.dev.hwq_id = hba->dev_cmd_queue->id;
	else
		mdbg->cmd_hist[ptr].cmd.dev.hwq_id = 0;
	mdbg->cmd_hist[ptr].cmd.dev.opcode =
		hba->dev_cmd.query.request.upiu_req.opcode;
	mdbg->cmd_hist[ptr].cmd.dev.idn =
		hba->dev_cmd.query.request.upiu_req.idn;
	mdbg->cmd_hist[ptr].cmd.dev.index =
		hba->dev_cmd.query.request.upiu_req.index;
	mdbg->cmd_hist[ptr].cmd.dev.selector =
		hba->dev_cmd.query.request.upiu_req.selector;
}

static void probe_android_vh_ufs_send_command(void *data, struct ufs_hba *hba,
					      struct ufshcd_lrb *lrbp)
{
	struct ufs_mtk_dbg *mdbg = ufshcd_to_dbg(hba);

	ufs_mtk_check_bus_status(hba, true);
	if (IS_ERR_OR_NULL(mdbg))
		return;

	if (!mdbg->cmd_hist_enabled)
		return;

	if (lrbp->cmd)
		return;

	cmd_hist_add_dev_cmd(hba, lrbp, CMD_DEV_SEND);
}

static void probe_android_vh_ufs_compl_command(void *data, struct ufs_hba *hba,
					      struct ufshcd_lrb *lrbp)
{
	struct ufs_mtk_dbg *mdbg = ufshcd_to_dbg(hba);

	if (IS_ERR_OR_NULL(mdbg))
		return;

	if (!mdbg->cmd_hist_enabled)
		return;

	if (lrbp->cmd)
		return;

	cmd_hist_add_dev_cmd(hba, lrbp, CMD_DEV_COMPLETED);
}

static void probe_ufshcd_command(void *data, struct scsi_device *sdev,
				 struct ufs_hba *hba,
				 enum ufs_trace_str_t str_t, unsigned int tag,
				 u32 doorbell, u32 hwq_id, int transfer_len,
				 u32 intr, u64 lba, u8 opcode, u8 group_id)
{
	int ptr, ptr_cur;
	enum cmd_hist_event event;
	struct cmd_hist_struct *cmd_hist;
	struct ufs_mtk_dbg *mdbg = ufshcd_to_dbg(hba);
	struct ufshcd_lrb *lrbp = &hba->lrb[tag];

	if (IS_ERR_OR_NULL(mdbg))
		return;

	if (!mdbg->cmd_hist_enabled)
		return;

	if (str_t == UFS_CMD_SEND)
		event = CMD_SEND;
	else if (str_t == UFS_CMD_COMP)
		event = CMD_COMPLETED;
	else
		return;

	ptr = cmd_hist_get_entry(mdbg);

	cmd_hist = mdbg->cmd_hist;
	cmd_hist[ptr].event = event;
	cmd_hist[ptr].cmd.utp.tag = tag;
	cmd_hist[ptr].cmd.utp.transfer_len = transfer_len;
	cmd_hist[ptr].cmd.utp.lba = lba;
	cmd_hist[ptr].cmd.utp.opcode = opcode;
	cmd_hist[ptr].cmd.utp.doorbell = doorbell;
	cmd_hist[ptr].cmd.utp.intr = intr;
	cmd_hist[ptr].cmd.utp.hwq_id = hwq_id;

	cmd_hist[ptr].cmd.utp.crypt_en = (lrbp->crypto_key_slot < 0 ? 0 : 1);
	cmd_hist[ptr].cmd.utp.crypt_keyslot = lrbp->crypto_key_slot;

	if (event == CMD_COMPLETED) {
		ptr_cur = ptr;
		ptr = cmd_hist_get_prev_ptr(ptr);
		while (1) {
			if (cmd_hist[ptr].cmd.utp.tag == tag) {
				cmd_hist[ptr_cur].duration =
					local_clock() - cmd_hist[ptr].time;
				break;
			}
			ptr = cmd_hist_get_prev_ptr(ptr);
			if (ptr == ptr_cur)
				break;
		}
	}
}

static void probe_ufshcd_uic_command(void *data, struct ufs_hba *hba,
				     enum ufs_trace_str_t str_t, u32 cmd,
				     u32 arg1, u32 arg2, u32 arg3)
{
	int ptr, ptr_cur;
	enum cmd_hist_event event;
	struct cmd_hist_struct *cmd_hist;
	struct ufs_mtk_dbg *mdbg = ufshcd_to_dbg(hba);

	if (IS_ERR_OR_NULL(mdbg))
		return;

	if (!mdbg->cmd_hist_enabled)
		return;

	ptr = cmd_hist_get_entry(mdbg);

	if (str_t == UFS_CMD_SEND)
		event = CMD_UIC_SEND;
	else
		event = CMD_UIC_CMPL_GENERAL;

	cmd_hist = mdbg->cmd_hist;
	cmd_hist[ptr].event = event;
	cmd_hist[ptr].cmd.uic.cmd = cmd;
	cmd_hist[ptr].cmd.uic.arg1 = arg1;
	cmd_hist[ptr].cmd.uic.arg2 = arg2;
	cmd_hist[ptr].cmd.uic.arg3 = arg3;

	if (event == CMD_UIC_CMPL_GENERAL) {
		ptr_cur = ptr;
		ptr = cmd_hist_get_prev_ptr(ptr);
		while (1) {
			if (cmd_hist[ptr].cmd.uic.cmd == cmd) {
				cmd_hist[ptr_cur].duration =
					local_clock() - cmd_hist[ptr].time;
				break;
			}
			ptr = cmd_hist_get_prev_ptr(ptr);
			if (ptr == ptr_cur)
				break;
		}
	}
}

static void ufs_mtk_print_tr(struct ufs_hba *hba, int tag)
{
	const struct ufshcd_lrb *lrbp;

	lrbp = &hba->lrb[tag];

	if (hba->monitor.enabled) {
		dev_err(hba->dev, "UPIU[%d] - issue time %lld us\n", tag,
			div_u64(lrbp->issue_time_stamp_local_clock, 1000));
		dev_err(hba->dev, "UPIU[%d] - complete time %lld us\n", tag,
			div_u64(lrbp->compl_time_stamp_local_clock, 1000));
	}
	dev_err(hba->dev,
		"UPIU[%d] - Transfer Request Descriptor phys@0x%llx\n",
		tag, (u64)lrbp->utrd_dma_addr);

	ufs_mtk_hex_dump("UPIU TRD: ", lrbp->utr_descriptor_ptr,
			sizeof(struct utp_transfer_req_desc));
	dev_err(hba->dev, "UPIU[%d] - Request UPIU phys@0x%llx\n", tag,
		(u64)lrbp->ucd_req_dma_addr);
	ufs_mtk_hex_dump("UPIU REQ: ", lrbp->ucd_req_ptr,
			sizeof(struct utp_upiu_req));
	dev_err(hba->dev, "UPIU[%d] - Response UPIU phys@0x%llx\n", tag,
		(u64)lrbp->ucd_rsp_dma_addr);
	ufs_mtk_hex_dump("UPIU RSP: ", lrbp->ucd_rsp_ptr,
			sizeof(struct utp_upiu_rsp));
}

/* NOP retry counter before error dump, aligned with common code ufshcd.c */
#define NOP_OUT_RETRIES    10

static void ufs_mtk_trace_ufshcd_upiu(void *data, struct ufs_hba *hba,
				      enum ufs_trace_str_t str_t, void *hdr,
				      void *tsf, enum ufs_trace_tsf_t tsf_t)
{
	static int nop_retries = NOP_OUT_RETRIES;

	if (tsf_t == UFS_TSF_OSF && hba->dev_cmd.type == DEV_CMD_TYPE_NOP) {
		if (str_t == UFS_QUERY_ERR) {
			if (--nop_retries == 0) {
				dev_err(hba->dev, "DEV_CMD_TYPE_NOP failed\n");
				hba->vops->dbg_register_dump(hba);
				ufs_mtk_check_bus_status(hba, false);
				ufs_mtk_print_tr(hba, hba->reserved_slot);
				BUG_ON(1);
			}
		} else if (str_t == UFS_QUERY_COMP){
			nop_retries = NOP_OUT_RETRIES;
		}
	}
}

static int ufshcd_uic_backdoor(struct ufs_hba *hba, struct uic_command *uic_cmd)
{
	u32 cmd, result;
	int ret = 0;

	uic_cmd->argument2 = uic_cmd->argument2 & (~CONFIG_RESULT_CODE_MASK);
	switch (uic_cmd->command) {
	case UIC_CMD_DME_SET:
		cmd = 0x2;
		break;
	case UIC_CMD_DME_GET:
		cmd = 0x1;
		break;
	default:
		ret = -EINVAL;
		goto out;
	}

	ufshcd_writel(hba, uic_cmd->argument1, REG_UFS_MMIO_DBG_UIC_ID);
	if (uic_cmd->command == UIC_CMD_DME_SET) {
		ufshcd_writel(hba, uic_cmd->argument3,
			REG_UFS_MMIO_DBG_UIC_WR_VAL);
	}
	ufshcd_writel(hba, cmd, REG_UFS_MMIO_DBG_UIC_CMD);

	/* Poll every 100us, up to a maximum of 100ms */
	ret = read_poll_timeout_atomic(ufshcd_readl, result,
		result & DBG_UIC_READY, 100, 100 * 1000,
		false, hba, REG_UFS_MMIO_DBG_UIC_RESULT);

	/* Timeout */
	if (ret) {
		dev_err(hba->dev,
			"uic cmd 0x%x with arg3 0x%x completion timeout\n",
			uic_cmd->command, uic_cmd->argument3);
		goto out;
	}

	if (uic_cmd->command == UIC_CMD_DME_GET) {
		uic_cmd->argument3 = ufshcd_readl(hba,
			REG_UFS_MMIO_DBG_UIC_RD_VAL);
	}
	uic_cmd->argument2 |= (result & REG_UIC_RESULT);

	return 0;

out:
	dev_err(hba->dev, "(%s) attr-id 0x%x error code %d\n",
		__func__, UIC_GET_ATTR_ID(uic_cmd->argument1), ret);

	return ret;
}

static int ufshcd_dme_get_attr_backdoor(struct ufs_hba *hba,
	u32 attr_sel, u32 *mib_val)
{
	struct uic_command uic_cmd = {
		.command = UIC_CMD_DME_GET,
		.argument1 = attr_sel,
	};

	int ret;

	ret = ufshcd_uic_backdoor(hba, &uic_cmd);
	if (ret) {
		dev_err(hba->dev, "dme-get: attr-id 0x%x error code %d\n",
			UIC_GET_ATTR_ID(attr_sel), ret);
	}

	if (mib_val && !ret)
		*mib_val = uic_cmd.argument3;

	return ret;
}

#if IS_ENABLED(CONFIG_MTK_UFS_DEBUG_BUILD)
void ufs_mtk_threaded_irq_dump(struct ufs_hba *hba)
{
	struct irq_desc *desc = irq_to_desc(hba->irq);
	struct task_struct *t, *curr;
	unsigned long flags;
	unsigned int cpu;
	int on_cpu;

	if ((hba->mcq_enabled && hba->mcq_esi_enabled) || !desc)
		return;

	raw_spin_lock_irqsave(&desc->lock, flags);
	if (!desc->action || !desc->action->thread) {
		raw_spin_unlock_irqrestore(&desc->lock, flags);
		return;
	}
	t = desc->action->thread;
	get_task_struct(t);
	raw_spin_unlock_irqrestore(&desc->lock, flags);

	cpu = task_cpu(t);
	on_cpu = READ_ONCE(t->on_cpu);
	dev_err(hba->dev, "UFS IRQ Thread dump (irq=%u)\n", hba->irq);
	dev_err(hba->dev, "task=%s pid=%d state=%c on_cpu=%d cpu=%d\n",
		t->comm, t->pid, task_state_to_char(t), on_cpu, cpu);
#ifdef CONFIG_SCHED_INFO
	dev_err(hba->dev, "last_queued=%llu, last_arrival=%llu\n",
		READ_ONCE(t->sched_info.last_queued),
		READ_ONCE(t->sched_info.last_arrival));
#endif
	sched_show_task(t);

	if (!on_cpu) {
		rcu_read_lock();
		curr = cpu_curr(cpu);
		if (!curr) {
			rcu_read_unlock();
			goto out;
		}
		get_task_struct(curr);
		rcu_read_unlock();

		dev_err(hba->dev, "CPU%d dump\n", cpu);
		dev_err(hba->dev, "task=%s pid=%d state=%c on_cpu=%d cpu=%d\n",
			curr->comm, curr->pid, task_state_to_char(curr),
			READ_ONCE(curr->on_cpu), task_cpu(curr));
#ifdef CONFIG_SCHED_INFO
		dev_err(hba->dev, "last_queued=%llu, last_arrival=%llu\n",
			READ_ONCE(curr->sched_info.last_queued),
			READ_ONCE(curr->sched_info.last_arrival));
#endif
		sched_show_task(curr);
		put_task_struct(curr);
	}

out:
	put_task_struct(t);
}
EXPORT_SYMBOL_GPL(ufs_mtk_threaded_irq_dump);

#define NUM_OF_MON	14
#define MON_DEPTH	4
#define W_PT_BITS	0x3
#define W_PT_OFFSET	22
#define W_PT_MASK	(W_PT_BITS << W_PT_OFFSET)

static struct mon_struct mon_info[NUM_OF_MON] = {
	{REG_UFS_NOPOUT_MON, "NOP OUT"},
	{REG_UFS_NOPIN_MON, "NOP IN"},
	{REG_UFS_COMMAND_MON, "COMMAND"},
	{REG_UFS_RESP_MON, "RESPONSE"},
	{REG_UFS_DATAOUT_MON, "DATA OUT"},
	{REG_UFS_DATAIN_MON, "DATA IN"},
	{REG_UFS_TMREQ_MON, "TM REQUEST"},
	{REG_UFS_TMRESP_MON, "TM RESPONSE"},
	{REG_UFS_RTT_MON, "RTT"},
	{REG_UFS_QUERYREQ_MON, "QUERY REQUEST"},
	{REG_UFS_QUERYRESP_MON, "QUERY RESPONSE"},
	{REG_UFS_REJECT_MON, "REJECT"},
	{REG_UFS_AH8E_MON, "H8 ENTER"},
	{REG_UFS_AH8X_MON, "H8 EXIT"},
};

void ufs_mtk_mon_dump(struct ufs_hba *hba)
{
	u8 i, j, sort[MON_DEPTH];
	u32 mon_w_pt[NUM_OF_MON], w_pt;
	u32 mon_data[NUM_OF_MON][MON_DEPTH];

	/* Clear buffer */
	memset(mon_data, 0, sizeof(u32) * NUM_OF_MON * MON_DEPTH);

	dev_info(hba->dev, "format: LLTTtttt (LUN/TAG/timestamp in us\n");
	dev_info(hba->dev, "%16s    %8s %8s %8s %8s\n", "", "OLDEST", "", "", "LATEST");

	/* Fetch data in a batch */
	for (i = 0; i < NUM_OF_MON; i++) {
		for (j = 0; j < MON_DEPTH; j++) {
			mon_data[i][j] = ufshcd_readl(hba, mon_info[i].offset);
			w_pt = (mon_data[i][j] >> W_PT_OFFSET) & W_PT_BITS;

			/*
			 * Get the current write pointer,
			 * and alert if not all write pointers are the same
			 */
			if (j == 0)
				mon_w_pt[i] = w_pt;
			else if (mon_w_pt[i] != w_pt) {
				dev_info(hba->dev, "w_pt[%d][0] = %x, w_pt[%d][%d] = %x\n",
					 i, mon_w_pt[i], i, j, w_pt);
			}
		}

		/*
		 * Reorder according to the current write pointer
		 * the oldest record is listed first; the latest, last
		 */
		for (j = 0; j < MON_DEPTH; j++)
			sort[j] = (j + mon_w_pt[i]) % MON_DEPTH;

		dev_info(hba->dev, "%16s || %08x %08x %08x %08x",
			 mon_info[i].name,
			 mon_data[i][sort[0]] &~ W_PT_MASK,
			 mon_data[i][sort[1]] &~ W_PT_MASK,
			 mon_data[i][sort[2]] &~ W_PT_MASK,
			 mon_data[i][sort[3]] &~ W_PT_MASK);
	}
}
EXPORT_SYMBOL_GPL(ufs_mtk_mon_dump);

void ufs_mtk_ahb_dump(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	u32 val = ufshcd_readl(hba, REG_UFS_MMIO_DBG_AHB);

	if (host->ip_ver < IP_VER_MT6899 || host->legacy_ip_ver)
		return;

	dev_info(hba->dev, "=== INPUT ===\n");
	dev_info(hba->dev, "HTRANS(2) = 0x%x\n", (val >> 6) & 0x3);
	dev_info(hba->dev, "HADDR(32) = 0x%x\n", ufshcd_readl(hba, REG_UFS_MMIO_DBG_AHB_HADDR));
	dev_info(hba->dev, "HWRITE(1) = 0x%x\n", (val >> 8) & 0x1);
	dev_info(hba->dev, "HSIZE(3) = 0x%x\n", (val >> 9) & 0x7);
	dev_info(hba->dev, "HBURST(3) = 0x%x\n", (val >> 3) & 0x7);
	dev_info(hba->dev, "HSECUR_B(1) = 0x%x\n", (val >> 2) & 0x1);
	dev_info(hba->dev, "HREADY_IN(1) = 0x%x\n", (val >> 1) & 0x1);
	dev_info(hba->dev, "HWDATA(32) = 0x%x\n", ufshcd_readl(hba, REG_UFS_MMIO_DBG_AHB_HWDATA));
	dev_info(hba->dev, "=== OUTPUT ===\n");
	dev_info(hba->dev, "HREADY(1) = 0x%x\n", (val & 0x1));
	dev_info(hba->dev, "HRDATA(32) = 0x%x\n", ufshcd_readl(hba, REG_UFS_MMIO_DBG_AHB_HRDATA));

	val = ufshcd_readl(hba, REG_UFS_MMIO_DBG_NIT);
	dev_info(hba->dev, "=== INPUT ===\n");
	dev_info(hba->dev, "NIT_ADDR(16) = 0x%x\n", (val & 0xFFFF));
	dev_info(hba->dev, "NIT_WR(1) = 0x%x\n", ((val >> 16) & 0x1));
	dev_info(hba->dev, "NIT_WDATA(32) = 0x%x\n", ufshcd_readl(hba, REG_UFS_MMIO_DBG_NIT_WDATA));
	dev_info(hba->dev, "=== OUTPUT ===\n");
	dev_info(hba->dev, "NIT_RDATA(32) = 0x%x\n", ufshcd_readl(hba, REG_UFS_MMIO_DBG_NIT_RDATA));
}
EXPORT_SYMBOL_GPL(ufs_mtk_ahb_dump);

static u64 get_bits(u32 *data, int start, int length)
{
	int start_idx, start_ofs;
	int end, end_idx, end_ofs;
	u64 ret;

	if (start < 0 || length <= 0 || length > 64)
		return 0;

	start_idx = start / 32;
	start_ofs = start % 32;
	end = start + length - 1;
	end_idx = end / 32;
	end_ofs = end % 32;

	if (start_idx == end_idx) {
		ret = (data[start_idx] & GENMASK(end_ofs, start_ofs))
		      >> start_ofs;
	} else if (end_idx == start_idx + 1) {
		u64 l = (data[start_idx] & GENMASK(31, start_ofs)) >> start_ofs;
		u64 h = data[end_idx] & GENMASK(end_ofs, 0);

		ret = l | (h << (32 - start_ofs));
	} else {
		u64 l = (data[start_idx] & GENMASK(31, start_ofs)) >> start_ofs;
		u64 m = data[start_idx + 1];
		u64 h = data[end_idx] & GENMASK(end_ofs, 0);

		ret = l | (m << (32 - start_ofs)) | (h << (64 - start_ofs));
	}

	return ret;
}

/* use for Debug AXIM */
#define TOTAL_SEL_VALUE_LEN    (673) /* total bit width of the lastest version AXI monitor */
#define TOTAL_SEL_VALUE_LEN_16 DIV_ROUND_UP(TOTAL_SEL_VALUE_LEN, 16)
#define TOTAL_SEL_VALUE_LEN_32 DIV_ROUND_UP(TOTAL_SEL_VALUE_LEN, 32)
#define TOTAL_SEL_OFST         (16)
#define TOTAL_SEL_MASK         UFS_MASK(0xFF, TOTAL_SEL_OFST)
#define TOTAL_SEL_VALUE_MASK   (0xFFFF)

void ufs_mtk_axi_dump(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	u32 sel_val[TOTAL_SEL_VALUE_LEN_32] = {0};
	u32 i, val, reg;

	if (host->ip_ver < IP_VER_MT6897 || host->legacy_ip_ver)
		return;

	reg = REG_UFS_MMIO_DBG_AXIM;
	for (i = 0; i < TOTAL_SEL_VALUE_LEN_16; i++) {
		/* set selector to retrieve 16-bit value */
		val = (i << TOTAL_SEL_OFST) & TOTAL_SEL_MASK;
		ufshcd_writel(hba, val, reg);
		val = ufshcd_readl(hba, reg) & TOTAL_SEL_VALUE_MASK;

		/* merge into 32-bit value. note that i may not be EVEN */
		if (i % 2 == 0)
			sel_val[i / 2] |= val;
		else
			sel_val[i / 2] |= val << 16;
	}

	/*
	 * Starting from our 5.0 host (i.e., MT6995), the AXI monitor width has
	 * been increased from 128 bits to 256 bits.
	 */
	if (host->ip_ver >= IP_VER_MT6995_A0) {
		/* mru_dbg_axim_aw */
		dev_info(hba->dev,"======== mru_dbg_axim_aw ========\n");
		dev_info(hba->dev,"AWID(2)             = 0x%llx\n", get_bits(sel_val, 0, 2));
		dev_info(hba->dev,"AWADDR(36)          = 0x%09llx\n", get_bits(sel_val, 2, 36));
		dev_info(hba->dev,"AWLEN(8)            = 0x%llx\n", get_bits(sel_val, 38, 8));
		dev_info(hba->dev,"AWSIZE(3)           = 0x%llx\n", get_bits(sel_val, 46, 3));
		dev_info(hba->dev,"AWBURST(2)          = 0x%llx\n", get_bits(sel_val, 49, 2));
		dev_info(hba->dev,"AWCACHE(4)          = 0x%llx\n", get_bits(sel_val, 51, 4));
		dev_info(hba->dev,"AWUSER(4)           = 0x%llx\n", get_bits(sel_val, 55, 4));

		/* mru_dbg_axim_w */
		dev_info(hba->dev,"======== mru_dbg_axim_w ========\n");
		dev_info(hba->dev,"WID(2)              = 0x%llx\n", get_bits(sel_val, 59, 2));
		dev_info(hba->dev,"WDATA(256)[63:0]    = 0x%016llx\n", get_bits(sel_val, 61, 64));
		dev_info(hba->dev,"WDATA(256)[128:64]  = 0x%016llx\n", get_bits(sel_val, 125, 64));
		dev_info(hba->dev,"WDATA(256)[191:128] = 0x%016llx\n", get_bits(sel_val, 189, 64));
		dev_info(hba->dev,"WDATA(256)[255:192] = 0x%016llx\n", get_bits(sel_val, 253, 64));
		dev_info(hba->dev,"WSTRB(32)           = 0x%llx\n", get_bits(sel_val, 317, 32));
		dev_info(hba->dev,"WLAST(1)            = 0x%llx\n", get_bits(sel_val, 349, 1));

		/* mru_dbg_axim_b */
		dev_info(hba->dev,"======== mru_dbg_axim_b ========\n");
		dev_info(hba->dev,"BID(2)              = 0x%llx\n", get_bits(sel_val, 350, 2));
		dev_info(hba->dev,"BERSP(2)            = 0x%llx\n", get_bits(sel_val, 352, 2));

		/* mru_dbg_axim_ar */
		dev_info(hba->dev,"======== mru_dbg_axim_ar ========\n");
		dev_info(hba->dev,"ARID(2)             = 0x%llx\n", get_bits(sel_val, 354, 2));
		dev_info(hba->dev,"ARADDR(36)          = 0x%09llx\n", get_bits(sel_val, 356, 36));
		dev_info(hba->dev,"ARLEN(8)            = 0x%llx\n", get_bits(sel_val, 392, 8));
		dev_info(hba->dev,"ARSIZE(3)           = 0x%llx\n", get_bits(sel_val, 400, 3));
		dev_info(hba->dev,"ARBURST(2)          = 0x%llx\n", get_bits(sel_val, 403, 2));
		dev_info(hba->dev,"ARCACHE(4)          = 0x%llx\n", get_bits(sel_val, 405, 4));
		dev_info(hba->dev,"ARUSER(4)           = 0x%llx\n", get_bits(sel_val, 409, 4));

		/* mru_dbg_axim_r */
		dev_info(hba->dev,"======== mru_dbg_axim_r ========\n");
		dev_info(hba->dev,"RID(2)              = 0x%llx\n", get_bits(sel_val, 413, 2));
		dev_info(hba->dev,"RDATA(256)[63:0]    = 0x%016llx\n", get_bits(sel_val, 415, 64));
		dev_info(hba->dev,"RDATA(256)[128:64]  = 0x%016llx\n", get_bits(sel_val, 479, 64));
		dev_info(hba->dev,"RDATA(256)[191:128] = 0x%016llx\n", get_bits(sel_val, 543, 64));
		dev_info(hba->dev,"RDATA(256)[255:192] = 0x%016llx\n", get_bits(sel_val, 607, 64));
		dev_info(hba->dev,"RRESP(2)            = 0x%llx\n", get_bits(sel_val, 671, 2));
		dev_info(hba->dev,"RLAST(1)            = 0x%llx\n", get_bits(sel_val, 673, 1));
	} else {
		/* mru_dbg_axim_aw */
		dev_info(hba->dev,"======== mru_dbg_axim_aw ========\n");
		dev_info(hba->dev,"AWID(2)             = 0x%llx\n", get_bits(sel_val, 0, 2));
		dev_info(hba->dev,"AWADDR(36)          = 0x%09llx\n", get_bits(sel_val, 2, 36));
		dev_info(hba->dev,"AWLEN(8)            = 0x%llx\n", get_bits(sel_val, 38, 8));
		dev_info(hba->dev,"AWSIZE(3)           = 0x%llx\n", get_bits(sel_val, 46, 3));
		dev_info(hba->dev,"AWBURST(2)          = 0x%llx\n", get_bits(sel_val, 49, 2));
		dev_info(hba->dev,"AWCACHE(4)          = 0x%llx\n", get_bits(sel_val, 51, 4));
		dev_info(hba->dev,"AWUSER(4)           = 0x%llx\n", get_bits(sel_val, 55, 4));

		/* mru_dbg_axim_w */
		dev_info(hba->dev,"======== mru_dbg_axim_w ========\n");
		dev_info(hba->dev,"WID(2)              = 0x%llx\n", get_bits(sel_val, 59, 2));
		dev_info(hba->dev,"WDATA(128)[63:0]    = 0x%016llx\n", get_bits(sel_val, 61, 64));
		dev_info(hba->dev,"WDATA(128)[128:64]  = 0x%016llx\n", get_bits(sel_val, 125, 64));
		dev_info(hba->dev,"WSTRB(16)           = 0x%llx\n", get_bits(sel_val, 189, 16));
		dev_info(hba->dev,"WLAST(1)            = 0x%llx\n", get_bits(sel_val, 205, 1));

		/* mru_dbg_axim_b */
		dev_info(hba->dev,"======== mru_dbg_axim_b ========\n");
		dev_info(hba->dev,"BID(2)              = 0x%llx\n", get_bits(sel_val, 206, 2));
		dev_info(hba->dev,"BERSP(2)            = 0x%llx\n", get_bits(sel_val, 208, 2));

		/* mru_dbg_axim_ar */
		dev_info(hba->dev,"======== mru_dbg_axim_ar ========\n");
		dev_info(hba->dev,"ARID(2)             = 0x%llx\n", get_bits(sel_val, 210, 2));
		dev_info(hba->dev,"ARADDR(36)          = 0x%09llx\n", get_bits(sel_val, 212, 36));
		dev_info(hba->dev,"ARLEN(8)            = 0x%llx\n", get_bits(sel_val, 248, 8));
		dev_info(hba->dev,"ARSIZE(3)           = 0x%llx\n", get_bits(sel_val, 256, 3));
		dev_info(hba->dev,"ARURST(2)           = 0x%llx\n", get_bits(sel_val, 259, 2));
		dev_info(hba->dev,"ARCACHE(4)          = 0x%llx\n", get_bits(sel_val, 261, 4));
		dev_info(hba->dev,"ARUSER(4)           = 0x%llx\n", get_bits(sel_val, 265, 4));

		/* mru_dbg_axim_r */
		dev_info(hba->dev,"======== mru_dbg_axim_r ========\n");
		dev_info(hba->dev,"RID(2)              = 0x%llx\n", get_bits(sel_val, 269, 2));
		dev_info(hba->dev,"RDATA(128)[63:0]    = 0x%016llx\n", get_bits(sel_val, 271, 64));
		dev_info(hba->dev,"RDATA(128)[128:64]  = 0x%016llx\n", get_bits(sel_val, 335, 64));
		dev_info(hba->dev,"RRESP(2)            = 0x%llx\n", get_bits(sel_val, 399, 2));
		dev_info(hba->dev,"RLAST(1)            = 0x%llx\n", get_bits(sel_val, 401, 1));
	}
}
EXPORT_SYMBOL_GPL(ufs_mtk_axi_dump);

void ufs_mtk_pa_err_dump(struct ufs_hba *hba)
{
	u32 fec_err = 0, crc_err= 0, fmt_err = 0, rec_err_h = 0, rec_err_l = 0;
	u32 hsg6align = 0, padl_err_code;
	u64 rec_err;
	int i, ret;
	static const char *const padl_err_strs[] = {
		"Unknown",
		"BAD_PHY_SYMBOL",
		"UNMAPPED_PHY_ESC_SYMBOL",
		"UNEXPECTED_PHY_ESC_SYMBOL",
		"BAD_PA_PARAM",
		"UNCORRECTABLE_FEC_ERROR",
		"TFS_CRC_ERROR",
		"TFS_FORMAT_ERROR"
	};
	struct {
		u32 *val;
		u32 mib;
		const char *name;
	} items[] = {
		{ &fec_err, UIC_ARG_MIB(PA_TFS_FECERRORCOUNT), "FECErrorCount" },
		{ &crc_err, UIC_ARG_MIB(PA_TFS_CRCERRORCOUNT), "CRCErrorCount" },
		{ &fmt_err, UIC_ARG_MIB(PA_TFS_FORMATERRORCOUNT), "FormatErrorCount" },
		{ &rec_err_h, UIC_ARG_MIB(PA_TFS_RECERRORCOUNTH), "RecErrorCountH" },
		{ &rec_err_l, UIC_ARG_MIB(PA_TFS_RECERRORCOUNTL), "RecErrorCountL" },
		{ &hsg6align, UIC_ARG_MIB(VS_HSG6ALIGNDETECTION), "HSG6ALIGNDetection" },
	};

	for (i = 0; i < ARRAY_SIZE(items); i++) {
		ret = ufshcd_dme_get_attr_backdoor(hba, items[i].mib,
						   items[i].val);
		if (ret) {
			dev_err(hba->dev, "%s: Failed to get %s: %d\n",
				__func__, items[i].name, ret);
			return;
		}
	}

	rec_err = ((u64)rec_err_h << 32) | rec_err_l;
	padl_err_code = (hsg6align >> 24) & 0x7;

	dev_info(hba->dev, "FECErrorCount      : 0x%08X\n", fec_err);
	dev_info(hba->dev, "CRCErrorCount      : 0x%08X\n", crc_err);
	dev_info(hba->dev, "FormatErrorCount   : 0x%08X\n", fmt_err);
	dev_info(hba->dev, "RecErrorCount      : 0x%016llX\n", rec_err);
	dev_info(hba->dev, "HSG6ALIGNDetection : 0x%08X\n", hsg6align);
	dev_info(hba->dev, "padl_ErrorCode     : %u (%s)\n",
		 padl_err_code, padl_err_strs[padl_err_code]);
}
EXPORT_SYMBOL_GPL(ufs_mtk_pa_err_dump);

/* MPHY Debugging is for ENG/USERDEBUG builds only */
struct ufs_mtk_mphy_reg {
	const u32 reg;
	const u8 *str;
};
static struct ufs_mtk_mphy_reg mphy_reg_list_ufs4[] = {
	/* PHYD */
	{0xA09C, "PHYD"},  /* 0 */
	{0xA19C, "PHYD"},  /* 1 */
	{0x80C0, "PHYD"},  /* 2 */
	{0x81C0, "PHYD"},  /* 3 */
	{0xB010, "PHYD"},  /* 4 */
	{0xB010, "PHYD"},  /* 5 */
	{0xB010, "PHYD"},  /* 6 */
	{0xB010, "PHYD"},  /* 7 */
	{0xB010, "PHYD"},  /* 8 */
	{0xB110, "PHYD"},  /* 9 */
	{0xB110, "PHYD"},  /* 10 */
	{0xB110, "PHYD"},  /* 11 */
	{0xB110, "PHYD"},  /* 12 */
	{0xB110, "PHYD"},  /* 13 */
	{0xA0AC, "PHYD"},  /* 14 */
	{0xA0B0, "PHYD"},  /* 15 */
	{0xA09C, "PHYD"},  /* 16 */
	{0xA1AC, "PHYD"},  /* 17 */
	{0xA1B0, "PHYD"},  /* 18 */
	{0xA19C, "PHYD"},  /* 19 */
	{0x00B0, "PHYD"},  /* 20 */
	{0xA808, "PHYD"},  /* 21 */
	{0xA80C, "PHYD"},  /* 22 */
	{0xA810, "PHYD"},  /* 23 */
	{0xA814, "PHYD"},  /* 24 */
	{0xA818, "PHYD"},  /* 25 */
	{0xA81C, "PHYD"},  /* 26 */
	{0xA820, "PHYD"},  /* 27 */
	{0xA824, "PHYD"},  /* 28 */
	{0xA828, "PHYD"},  /* 29 */
	{0xA82C, "PHYD"},  /* 30 */
	{0xA830, "PHYD"},  /* 31 */
	{0xA834, "PHYD"},  /* 32 */
	{0xA838, "PHYD"},  /* 33 */
	{0xA83C, "PHYD"},  /* 34 */
	{0xA908, "PHYD"},  /* 35 */
	{0xA90C, "PHYD"},  /* 36 */
	{0xA910, "PHYD"},  /* 37 */
	{0xA914, "PHYD"},  /* 38 */
	{0xA918, "PHYD"},  /* 39 */
	{0xA91C, "PHYD"},  /* 40 */
	{0xA920, "PHYD"},  /* 41 */
	{0xA924, "PHYD"},  /* 42 */
	{0xA928, "PHYD"},  /* 43 */
	{0xA92C, "PHYD"},  /* 44 */
	{0xA930, "PHYD"},  /* 45 */
	{0xA934, "PHYD"},  /* 46 */
	{0xA938, "PHYD"},  /* 47 */
	{0xA93C, "PHYD"},  /* 48 */

	/* PHYA */
	{0x00B0, "ckbuf_en"                                           }, /* 49 */
	{0x00B0, "sq,imppl_en"                                        }, /* 50 */
	{0x00B0, "n2p_det,term_en"                                    }, /* 51 */
	{0x00B0, "cdr_en"                                             }, /* 52 */
	{0x00B0, "eq_vcm_en"                                          }, /* 53 */
	{0x00B0, "pi_edge_q_en"                                       }, /* 54 */
	{0x00B0, "fedac_en,eq_en,eq_ldo_en,dfe_clk_en"                }, /* 55 */
	{0x00B0, "dfe_clk_edge_sel,dfe_clk,des_en"                    }, /* 56 */
	{0x00B0, "des_en,cdr_ldo_en,comp_difp_en"                     }, /* 57 */
	{0x00B0, "cdr_ldo_en"                                         }, /* 58 */
	{0x00B0, "lck2ref"                                            }, /* 59 */
	{0x00B0, "freacq_en"                                          }, /* 60 */
	{0x00B0, "cdr_dig_en,auto_en"                                 }, /* 61 */
	{0x00B0, "bias_en"                                            }, /* 62 */
	{0x00B0, "pi_edge_i_en,eq_osacal_en,eq_osacal_bg_en,eq_ldo_en"}, /* 63 */
	{0x00B0, "des_en"                                             }, /* 64 */
	{0x00B0, "eq_en,imppl_en,sq_en,term_en"                       }, /* 65 */
	{0x00B0, "pn_swap"                                            }, /* 66 */
	{0x00B0, "sq,imppl_en"                                        }, /* 67 */
	{0x00B0, "n2p_det,term_en"                                    }, /* 68 */
	{0x00B0, "cdr_en"                                             }, /* 69 */
	{0x00B0, "eq_vcm_en"                                          }, /* 70 */
	{0x00B0, "pi_edge_q_en"                                       }, /* 71 */
	{0x00B0, "fedac_en,eq_en,eq_ldo_en,dfe_clk_en"                }, /* 72 */
	{0x00B0, "dfe_clk_edge_sel,dfe_clk,des_en"                    }, /* 73 */
	{0x00B0, "des_en,cdr_ldo_en,comp_difp_en"                     }, /* 74 */
	{0x00B0, "cdr_ldo_en"                                         }, /* 75 */
	{0x00B0, "lck2ref"                                            }, /* 76 */
	{0x00B0, "freacq_en"                                          }, /* 77 */
	{0x00B0, "cdr_dig_en,auto_en"                                 }, /* 78 */
	{0x00B0, "bias_en"                                            }, /* 79 */
	{0x00B0, "pi_edge_i_en,eq_osacal_en,eq_osacal_bg_en,eq_ldo_en"}, /* 80 */
	{0x00B0, "des_en"                                             }, /* 81 */
	{0x00B0, "eq_en,imppl_en,sq_en,term_en"                       }, /* 82 */
	{0x00B0, "pn_swap"                                            }, /* 83 */

	{0x00B0, "IPATH CODE"},  /* 84 */
	{0x00B0, "IPATH CODE"},  /* 85 */
	{0x00B0, "IPATH CODE"},  /* 86 */
	{0x00B0, "IPATH CODE"},  /* 87 */
	{0x00B0, "IPATH CODE"},  /* 88 */
	{0x00B0, "IPATH CODE"},  /* 89 */
	{0x00B0, "IPATH CODE"},  /* 90 */
	{0x00B0, "IPATH CODE"},  /* 91 */
	{0x00B0, "IPATH CODE"},  /* 92 */
	{0x00B0, "IPATH CODE"},  /* 93 */

	{0x00B0, "PI CODE"},     /* 94 */
	{0x00B0, "PI CODE"},     /* 95 */
	{0x00B0, "PI CODE"},     /* 96 */
	{0x00B0, "PI CODE"},     /* 97 */
	{0x00B0, "PI CODE"},     /* 98 */
	{0x00B0, "PI CODE"},     /* 99 */
	{0x00B0, "PI CODE"},     /* 100 */
	{0x00B0, "PI CODE"},     /* 101 */
	{0x00B0, "PI CODE"},     /* 102 */
	{0x00B0, "PI CODE"},     /* 103 */

	{0x00B0, "RXPLL_BAND"},  /* 104 */
	{0x00B0, "RXPLL_BAND"},  /* 105 */
	{0x00B0, "RXPLL_BAND"},  /* 106 */
	{0x00B0, "RXPLL_BAND"},  /* 107 */
	{0x00B0, "RXPLL_BAND"},  /* 108 */

	{0x3080, ""},  /* 109 */
	{0xC210, ""},  /* 110 */
	{0xC280, ""},  /* 111 */
	{0xC268, ""},  /* 112 */
	{0xC228, ""},  /* 113 */
	{0xC22C, ""},  /* 114 */
	{0xC220, ""},  /* 115 */
	{0xC224, ""},  /* 116 */
	{0xC284, ""},  /* 117 */
	{0xC274, ""},  /* 118 */
	{0xC278, ""},  /* 119 */
	{0xC29C, ""},  /* 110 */
	{0xC214, ""},  /* 121 */
	{0xC218, ""},  /* 122 */
	{0xC21C, ""},  /* 123 */
	{0xC234, ""},  /* 124 */
	{0xC230, ""},  /* 125 */
	{0xC244, ""},  /* 126 */
	{0xC250, ""},  /* 127 */
	{0xC270, ""},  /* 128 */
	{0xC26C, ""},  /* 129 */
	{0xC310, ""},  /* 120 */
	{0xC380, ""},  /* 131 */
	{0xC368, ""},  /* 132 */
	{0xC328, ""},  /* 133 */
	{0xC32C, ""},  /* 134 */
	{0xC320, ""},  /* 135 */
	{0xC324, ""},  /* 136 */
	{0xC384, ""},  /* 137 */
	{0xC374, ""},  /* 138 */
	{0xC378, ""},  /* 139 */
	{0xC39C, ""},  /* 140 */
	{0xC314, ""},  /* 141 */
	{0xC318, ""},  /* 142 */
	{0xC31C, ""},  /* 143 */
	{0xC334, ""},  /* 144 */
	{0xC330, ""},  /* 145 */
	{0xC344, ""},  /* 146 */
	{0xC350, ""},  /* 147 */
	{0xC370, ""},  /* 148 */
	{0xC36C, ""},  /* 149 */
};

static struct ufs_mtk_mphy_reg mphy_reg_list_ufs5[] = {
	/* ETHC LEQ/FEDAC code probe */
	{0xC468, "LEQ_L0"  }, /* 0 */
	{0xC568, "LEQ_L1"  }, /* 1 */
	{0xC49C, "FE_L0_2c"}, /* 2 */
	{0xC59C, "FE_L1_2c"}, /* 3 */

	/* ETHC SADAC code probe */
	{0xC414, "d0h_L0_2c" }, /* 4 */
	{0xC418, "d1h_L0_2c" }, /* 5 */
	{0xC418, "d2h_L0_2c" }, /* 6 */
	{0xC41C, "d3h_L0_2c" }, /* 7 */
	{0xC434, "e0_L0_2c"  }, /* 8 */
	{0xC434, "e1_L0_2c"  }, /* 9 */
	{0xC434, "e2_L0_2c"  }, /* 10 */
	{0xC434, "e3_L0_2c"  }, /* 11 */
	{0xC444, "eye0_L0_2c"}, /* 12 */
	{0xC450, "eye1_L0_2c"}, /* 13 */
	{0xC514, "d0h_L1_2c" }, /* 14 */
	{0xC518, "d1h_L1_2c" }, /* 15 */
	{0xC518, "d2h_L1_2c" }, /* 16 */
	{0xC51C, "d3h_L1_2c" }, /* 17 */
	{0xC534, "e0_L1_2c"  }, /* 18 */
	{0xC534, "e1_L1_2c"  }, /* 19 */
	{0xC534, "e2_L1_2c"  }, /* 20 */
	{0xC534, "e3_L1_2c"  }, /* 21 */
	{0xC544, "eye0_L1_2c"}, /* 22 */
	{0xC550, "eye1_L1_2c"}, /* 23 */

	/* G6K Get partial EQ values */
	{0xD014, "L0_DA_UFS_RX_EQ_LEQ_PEAKING"}, /* 24 */
	{0xD044, "L0_DA_UFS_RX_ATT_SEL"       }, /* 25 */
	{0xD04C, "L0_DA_UFS_RX_DFE_TP3_SEL"   }, /* 26 */
	{0xD114, "L1_DA_UFS_RX_EQ_LEQ_PEAKING"}, /* 27 */
	{0xD144, "L1_DA_UFS_RX_ATT_SEL"       }, /* 28 */
	{0xD14C, "L1_DA_UFS_RX_DFE_TP3_SEL"   }, /* 29 */

	/* G6K Enable Debug Out */
	{0xD078, "L0//[15:8] DA_UFS_RX_SAOS_DATA_H_1"   }, /* 30 */
	{0xD178, "L1//[15:8] DA_UFS_RX_SAOS_DATA_H_1"   }, /* 31 */
	{0xD078, "L0//[15:8] DA_UFS_RX_SAOS_DATA_M_1"   }, /* 32 */
	{0xD178, "L1//[15:8] DA_UFS_RX_SAOS_DATA_M_1"   }, /* 33 */
	{0xD078, "L0//[15:8] DA_UFS_RX_SAOS_DATA_L_1"   }, /* 34 */
	{0xD178, "L1//[15:8] DA_UFS_RX_SAOS_DATA_L_1"   }, /* 35 */
	{0xD078, "L0//[15:8] DA_UFS_RX_SAOS_DATA_DLEV_1"}, /* 36 */
	{0xD178, "L1//[15:8] DA_UFS_RX_SAOS_DATA_DLEV_1"}, /* 37 */
	{0xD078, "L0//[5:0] DA_UFS_RX_SAOS_EDGE_1"      }, /* 38 */
	{0xD178, "L1//[13:8] DA_UFS_RX_SAOS_EDGE_1"     }, /* 39 */

	/* G6K Get values */
	{0xD078, "L0//[13:8] DA_UFS_RX_EQ_LEQ_PEAKING" }, /* 40 */
	{0xD178, "L1//[13:8] DA_UFS_RX_EQ_LEQ_PEAKING" }, /* 41 */
	{0xD078, "L0//[11:8] DA_UFS_RX_EQ_VGA_CTRL1"   }, /* 42 */
	{0xD178, "L1//[11:8] DA_UFS_RX_EQ_VGA_CTRL1"   }, /* 43 */
	{0xD078, "L0//[11:8] DA_UFS_RX_EQ_VGA_CTRL2"   }, /* 44 */
	{0xD178, "L1//[11:8] DA_UFS_RX_EQ_VGA_CTRL2"   }, /* 45 */
	{0xD078, "L0//[11:8] DA_UFS_RX_ATT_SEL"        }, /* 46 */
	{0xD178, "L1//[11:8] DA_UFS_RX_ATT_SEL"        }, /* 47 */
	{0xD078, "L0//[12:8] DA_UFS_RX_DFE_TP1_SEL"    }, /* 48 */
	{0xD178, "L1//[12:8] DA_UFS_RX_DFE_TP1_SEL"    }, /* 49 */
	{0xD078, "L0//[12:8] DA_UFS_RX_DFE_TP2_SEL"    }, /* 50 */
	{0xD178, "L1//[12:8] DA_UFS_RX_DFE_TP2_SEL"    }, /* 51 */
	{0xD078, "L0//[12:8] DA_UFS_RX_DFE_TP3_SEL"    }, /* 52 */
	{0xD178, "L1//[12:8] DA_UFS_RX_DFE_TP3_SEL"    }, /* 53 */
	{0xD078, "L0//[13:8] DA_UFS_RX_CDR_CSC000_GRAY"}, /* 54 */
	{0xD178, "L1//[13:8] DA_UFS_RX_CDR_CSC000_GRAY"}, /* 55 */
	{0xD078, "L0//[13:8] DA_UFS_RX_CDR_CSC090_GRAY"}, /* 56 */
	{0xD178, "L1//[13:8] DA_UFS_RX_CDR_CSC090_GRAY"}, /* 57 */
	{0xD078, "L0//[13:8] DA_UFS_RX_CDR_CSC180_GRAY"}, /* 58 */
	{0xD178, "L1//[13:8] DA_UFS_RX_CDR_CSC180_GRAY"}, /* 59 */
	{0xD078, "L0//[13:8] DA_UFS_RX_CDR_CSC270_GRAY"}, /* 60 */
	{0xD178, "L1//[13:8] DA_UFS_RX_CDR_CSC270_GRAY"}, /* 61 */
	{0xD078, "L0//[15:8] DA_UFS_RX_DAC_DATA_H_0"   }, /* 62 */
	{0xD178, "L1//[15:8] DA_UFS_RX_DAC_DATA_H_0"   }, /* 63 */
	{0xD078, "L0//[15:8] DA_UFS_RX_DAC_DATA_H_1"   }, /* 64 */
	{0xD178, "L1//[15:8] DA_UFS_RX_DAC_DATA_H_1"   }, /* 65 */
	{0xD078, "L0//[15:8] DA_UFS_RX_DAC_DATA_M_0"   }, /* 66 */
	{0xD178, "L1//[15:8] DA_UFS_RX_DAC_DATA_M_0"   }, /* 67 */
	{0xD078, "L0//[15:8] DA_UFS_RX_DAC_DATA_M_1"   }, /* 68 */
	{0xD178, "L1//[15:8] DA_UFS_RX_DAC_DATA_M_1"   }, /* 69 */
	{0xD078, "L0//[15:8] DA_UFS_RX_DAC_DATA_L_0"   }, /* 70 */
	{0xD178, "L1//[15:8] DA_UFS_RX_DAC_DATA_L_0"   }, /* 71 */
	{0xD078, "L0//[15:8] DA_UFS_RX_DAC_DATA_L_1"   }, /* 72 */
	{0xD178, "L1//[15:8] DA_UFS_RX_DAC_DATA_L_1"   }, /* 73 */
	{0xD078, "L0//[13:8] DA_UFS_RX_DAC_EDGE_0"     }, /* 74 */
	{0xD178, "L1//[13:8] DA_UFS_RX_DAC_EDGE_0"     }, /* 75 */
	{0xD078, "L0//[13:8] DA_UFS_RX_DAC_EDGE_1"     }, /* 76 */
	{0xD178, "L1//[13:8] DA_UFS_RX_DAC_EDGE_1"     }, /* 77 */
	{0xD014, "read LEQ code"                       }, /* 78 */
	{0xD024, "read CTLE indicator value"           }, /* 79 */
	{0xD034, "read h3"                             }, /* 80 */
	{0xD114, "read LEQ code"                       }, /* 81 */
	{0xD124, "read CTLE indicator value"           }, /* 82 */
	{0xD134, "read h3"                             }, /* 83 */

	/* G6K AGC */
	{0xD040, "read dlev code"}, /* 84 */
	{0xD044, "read att code" }, /* 85 */
	{0xD038, "att outbd flag"}, /* 86 */
	{0xD140, "read dlev code"}, /* 87 */
	{0xD144, "read att code" }, /* 88 */
	{0xD138, "att outbd flag"}, /* 89 */

	/* G6K DFE */
	{0xD04C, "tap3"}, /* 90 */
	{0xD14C, "tap3"}, /* 91 */

	/* G6K XSHv2 */
	{0xD0E4, "read dly code for ph180"}, /* 92 */
	{0xD1E4, "read dly code for ph180"}, /* 93 */

	/* G6K Data skew K */
	{0xD0A0, "read dly code for clk0"  }, /* 94 */
	{0xD0A4, "read dly code for clk180"}, /* 95 */
	{0xD1A0, "read dly code for clk0"  }, /* 96 */
	{0xD1A4, "read dly code for clk180"}, /* 97 */

	/* G6K EDGE SKEW */
	{0xD08C, "Read clk270 edge slicer delay code"}, /* 98 */
	{0xD088, "Read clk270 edge slicer vth code"  }, /* 99 */
	{0xD07C, "Read clk090 edge slicer vth code"  }, /* 100 */
	{0xD18C, "Read clk270 edge slicer delay code"}, /* 101 */
	{0xD188, "Read clk270 edge slicer vth code"  }, /* 102 */
	{0xD17C, "Read clk090 edge slicer vth code"  }, /* 103 */

	/* G6K PAMN DLEV */
	{0xD0B8, "read pattern2 for ph0"}, /* 104 */
	{0xD0BC, "read pattern2 for ph1"}, /* 105 */
	{0xD0C0, "read pattern4 for ph1"}, /* 106 */
	{0xD1B8, "read pattern2 for ph0"}, /* 107 */
	{0xD1BC, "read pattern2 for ph1"}, /* 108 */
	{0xD1C0, "read pattern4 for ph1"}, /* 109 */

	/* G6K FOM==Need to cal to SW FOM */
	{0xD030, "read h0"}, /* 110 */
	{0xD034, "read h3"}, /* 111 */
	{0xD130, "read h0"}, /* 112 */
	{0xD134, "read h3"}, /* 113 */

	/* G6K ALG OUTBD */
	{0xD024, "ro_mp_g6k_ctle_dlev_outbd_count[2:0]"}, /* 114 */
	{0xD038, "ro_mp_g6k_agc_att_code_outbd[0:0]"   }, /* 115 */
	{0xD0A8, "ro_mp_g6k_skew_dly_outbd_clk180[0:0]"}, /* 116 */
	{0xD0C4, "ro_mp_g6k_pamn_dlev_outbd[15:0]"     }, /* 117 */
	{0xD0E8, "ro_mp_g6k_xsh_v2_skew_outbd[1:0]"    }, /* 118 */
	{0xD124, "ro_mp_g6k_ctle_dlev_outbd_count[2:0]"}, /* 119 */
	{0xD138, "ro_mp_g6k_agc_att_code_outbd[0:0]"   }, /* 120 */
	{0xD1A8, "ro_mp_g6k_skew_dly_outbd_clk180[0:0]"}, /* 121 */
	{0xD1C4, "ro_mp_g6k_pamn_dlev_outbd[15:0]"     }, /* 122 */
	{0xD1E8, "ro_mp_g6k_xsh_v2_skew_outbd[1:0]"    }, /* 123 */

	/* G6K ALG TIMEOUT */
	{0xD020, "ro_mp_g6k_ctle_dlev_timeout_count[20:0]"  }, /* 124 */
	{0xD024, "ro_mp_g6k_ctle_fine_leq_timeout_once[0:0]"}, /* 125 */
	{0xD02C, "ro_mp_g6k_fom_dlev_timeout_count[15:0]"   }, /* 126 */
	{0xD038, "ro_mp_g6k_agc_dlev_timeout_once[0:0]"     }, /* 127 */
	{0xD048, "ro_mp_g6k_dfe_dlev_timeout_count[15:0]"   }, /* 128 */
	{0xD080, "ro_mp_g6k_skew_timeout_clk90[0:0]"        }, /* 129 */
	{0xD084, "ro_mp_g6k_vth_timeout_clk90[0:0]"         }, /* 130 */
	{0xD088, "ro_mp_g6k_vth_timeout_cnt_clk90[12:0]"    }, /* 131 */
	{0xD090, "ro_mp_g6k_skew_timeout_clk270[0:0]"       }, /* 132 */
	{0xD094, "ro_mp_g6k_vth_timeout_clk270[0:0]"        }, /* 133 */
	{0xD098, "ro_mp_g6k_vth_timeout_cnt_clk270[12:0]"   }, /* 134 */
	{0xD0A8, "ro_mp_g6k_skew_timeout_clk180[0:0]"       }, /* 135 */
	{0xD0B0, "ro_mp_g6k_skew_timeout_cnt[19:0]"         }, /* 136 */
	{0xD0C0, "ro_mp_g6k_pamn_dlev_timeout[15:0]"        }, /* 137 */
	{0xD0E8, "ro_mp_g6k_xsh_v2_skew_timeout[1:0]"       }, /* 138 */
	{0xD120, "ro_mp_g6k_ctle_dlev_timeout_count[20:0]"  }, /* 139 */
	{0xD124, "ro_mp_g6k_ctle_fine_leq_timeout_once[0:0]"}, /* 140 */
	{0xD12C, "ro_mp_g6k_fom_dlev_timeout_count[15:0]"   }, /* 141 */
	{0xD138, "ro_mp_g6k_agc_dlev_timeout_once[0:0]"     }, /* 142 */
	{0xD148, "ro_mp_g6k_dfe_dlev_timeout_count[15:0]"   }, /* 143 */
	{0xD180, "ro_mp_g6k_skew_timeout_clk90[0:0]"        }, /* 144 */
	{0xD184, "ro_mp_g6k_vth_timeout_clk90[0:0]"         }, /* 145 */
	{0xD188, "ro_mp_g6k_vth_timeout_cnt_clk90[12:0]"    }, /* 146 */
	{0xD190, "ro_mp_g6k_skew_timeout_clk270[0:0]"       }, /* 147 */
	{0xD194, "ro_mp_g6k_vth_timeout_clk270[0:0]"        }, /* 148 */
	{0xD198, "ro_mp_g6k_vth_timeout_cnt_clk270[12:0]"   }, /* 149 */
	{0xD1A8, "ro_mp_g6k_skew_timeout_clk180[0:0]"       }, /* 150 */
	{0xD1B0, "ro_mp_g6k_skew_timeout_cnt[19:0]"         }, /* 151 */
	{0xD1C0, "ro_mp_g6k_pamn_dlev_timeout[15:0]"        }, /* 152 */
	{0xD1E8, "ro_mp_g6k_xsh_v2_skew_timeout[1:0]"       }, /* 153 */

};

#define MPHY_DUMP_NUM_UFS4 (sizeof(mphy_reg_list_ufs4) / sizeof(struct ufs_mtk_mphy_reg))
#define MPHY_DUMP_NUM_UFS5 (sizeof(mphy_reg_list_ufs5) / sizeof(struct ufs_mtk_mphy_reg))

struct ufs_mtk_mphy_struct {
	u32 record_ufs4[MPHY_DUMP_NUM_UFS4];
	u32 record_ufs5[MPHY_DUMP_NUM_UFS5];
	u64 time;
	u64 time_done;
};
static struct ufs_mtk_mphy_struct mphy_record[UFS_MPHY_STAGE_NUM];

static void ufs_mtk_dbg_phy_trace_ufs4(struct ufs_hba *hba, u8 stage)
{
	struct ufs_mtk_mphy_reg *mphy_reg = mphy_reg_list_ufs4;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	u32 *val = mphy_record[stage].record_ufs4;
	struct phy *mphy = host->mphy;

	mphy_record[stage].time = local_clock();

	ufs_mtk_phy_writel(mphy, 0xC1000200, 0x20C0);
	for (; mphy_reg < &mphy_reg_list_ufs4[2]; val++, mphy_reg++)
		*val = ufs_mtk_phy_readl(mphy, mphy_reg->reg); /* 0 ~ 1 */

	for (; mphy_reg < &mphy_reg_list_ufs4[20]; val++, mphy_reg++)
		*val = ufs_mtk_phy_readl(mphy, mphy_reg->reg); /* 2 ~ 19 */
	ufs_mtk_phy_writel(mphy, 0x00000000, 0x20C0);

	ufs_mtk_phy_writel(mphy, 0x00000000, 0x0000);
	ufs_mtk_phy_writel(mphy, 0x00000004, 0x0004);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 20 */

	for (; mphy_reg < &mphy_reg_list_ufs4[49]; val++, mphy_reg++)
		*val = ufs_mtk_phy_readl(mphy, mphy_reg->reg); /* 21 ~ 48 */

	/* DA Probe */
	ufs_mtk_phy_writel(mphy, 0x00000000, 0x0000);
	ufs_mtk_phy_writel(mphy, 0x00000007, 0x0004);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 49 */

	/* Lane 0 */
	ufs_mtk_phy_writel(mphy, 0x0000000C, 0x0000);
	ufs_mtk_phy_writel(mphy, 0x00000045, 0xA000);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 50 */

	ufs_mtk_phy_writel(mphy, 0x0000005F, 0xA000);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 51 */

	ufs_mtk_phy_writel(mphy, 0x00000085, 0xA000);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 52 */

	ufs_mtk_phy_writel(mphy, 0x0000008A, 0xA000);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 53 */

	ufs_mtk_phy_writel(mphy, 0x0000008B, 0xA000);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 54 */

	ufs_mtk_phy_writel(mphy, 0x0000008C, 0xA000);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 55 */

	ufs_mtk_phy_writel(mphy, 0x0000008D, 0xA000);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 56 */

	ufs_mtk_phy_writel(mphy, 0x0000008E, 0xA000);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 57 */

	ufs_mtk_phy_writel(mphy, 0x00000094, 0xA000);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 58 */

	ufs_mtk_phy_writel(mphy, 0x00000095, 0xA000);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 59 */

	ufs_mtk_phy_writel(mphy, 0x00000097, 0xA000);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 60 */

	ufs_mtk_phy_writel(mphy, 0x00000098, 0xA000);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 61 */

	ufs_mtk_phy_writel(mphy, 0x00000099, 0xA000);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 62 */

	ufs_mtk_phy_writel(mphy, 0x0000009C, 0xA000);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 63 */

	ufs_mtk_phy_writel(mphy, 0x0000009D, 0xA000);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 64 */

	ufs_mtk_phy_writel(mphy, 0x000000BD, 0xA000);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 65 */

	ufs_mtk_phy_writel(mphy, 0x000000CA, 0xA000);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 66 */

	/* Lane 1 */
	ufs_mtk_phy_writel(mphy, 0x0000000D, 0x0000);
	ufs_mtk_phy_writel(mphy, 0x00000045, 0xA100);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 67 */

	ufs_mtk_phy_writel(mphy, 0x0000005F, 0xA100);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 68 */

	ufs_mtk_phy_writel(mphy, 0x00000085, 0xA100);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 69 */

	ufs_mtk_phy_writel(mphy, 0x0000008A, 0xA100);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 70 */

	ufs_mtk_phy_writel(mphy, 0x0000008B, 0xA100);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 71 */

	ufs_mtk_phy_writel(mphy, 0x0000008C, 0xA100);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 72 */

	ufs_mtk_phy_writel(mphy, 0x0000008D, 0xA100);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 73 */

	ufs_mtk_phy_writel(mphy, 0x0000008E, 0xA100);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 74 */

	ufs_mtk_phy_writel(mphy, 0x00000094, 0xA100);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 75 */

	ufs_mtk_phy_writel(mphy, 0x00000095, 0xA100);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 76 */

	ufs_mtk_phy_writel(mphy, 0x00000097, 0xA100);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 77 */

	ufs_mtk_phy_writel(mphy, 0x00000098, 0xA100);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 78 */

	ufs_mtk_phy_writel(mphy, 0x00000099, 0xA100);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 79 */

	ufs_mtk_phy_writel(mphy, 0x0000009C, 0xA100);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 80 */

	ufs_mtk_phy_writel(mphy, 0x0000009D, 0xA100);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 81 */

	ufs_mtk_phy_writel(mphy, 0x000000BD, 0xA100);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 82 */

	ufs_mtk_phy_writel(mphy, 0x000000CA, 0xA100);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 83 */

	/* IPATH CODE */
	for (; mphy_reg < &mphy_reg_list_ufs4[94]; val++, mphy_reg++) {
		ufs_mtk_phy_writel(mphy, 0x00000000, 0x0000);
		ufs_mtk_phy_writel(mphy, 0x2F2E2D2C, 0x0004);
		ufs_mtk_phy_writel(mphy, 0x00000001, 0xB024);
		ufs_mtk_phy_writel(mphy, 0x00061003, 0xB000);
		ufs_mtk_phy_writel(mphy, 0x00000001, 0xB124);
		ufs_mtk_phy_writel(mphy, 0x00061003, 0xB100);
		ufs_mtk_phy_writel(mphy, 0x00000101, 0xB024);
		ufs_mtk_phy_writel(mphy, 0x00000101, 0xB124);
		ufs_mtk_phy_writel(mphy, 0x00000141, 0xB024);
		ufs_mtk_phy_writel(mphy, 0x400E1003, 0xB000);
		ufs_mtk_phy_writel(mphy, 0x00000141, 0xB124);
		ufs_mtk_phy_writel(mphy, 0x400E1003, 0xB100);
		ufs_mtk_phy_writel(mphy, 0x00000101, 0xB024);
		ufs_mtk_phy_writel(mphy, 0x000E1003, 0xB000);
		ufs_mtk_phy_writel(mphy, 0x00000101, 0xB124);
		ufs_mtk_phy_writel(mphy, 0x000E1003, 0xB100);
		*val = ufs_mtk_phy_readl(mphy, mphy_reg->reg); /* 84 ~ 93 */
	}

	for (; mphy_reg < &mphy_reg_list_ufs4[104]; val++, mphy_reg++) {
		ufs_mtk_phy_writel(mphy, 0x00000000, 0x0000);
		ufs_mtk_phy_writel(mphy, 0x2F2E2D2C, 0x0004);
		ufs_mtk_phy_writel(mphy, 0x00000001, 0xB024);
		ufs_mtk_phy_writel(mphy, 0x00061003, 0xB000);
		ufs_mtk_phy_writel(mphy, 0x00000001, 0xB124);
		ufs_mtk_phy_writel(mphy, 0x00061003, 0xB100);
		ufs_mtk_phy_writel(mphy, 0x00000001, 0xB024);
		ufs_mtk_phy_writel(mphy, 0x00000001, 0xB124);
		ufs_mtk_phy_writel(mphy, 0x00000041, 0xB024);
		ufs_mtk_phy_writel(mphy, 0x400E1003, 0xB000);
		ufs_mtk_phy_writel(mphy, 0x00000041, 0xB124);
		ufs_mtk_phy_writel(mphy, 0x400E1003, 0xB100);
		ufs_mtk_phy_writel(mphy, 0x00000001, 0xB024);
		ufs_mtk_phy_writel(mphy, 0x000E1003, 0xB000);
		ufs_mtk_phy_writel(mphy, 0x00000001, 0xB124);
		ufs_mtk_phy_writel(mphy, 0x000E1003, 0xB100);
		*val = ufs_mtk_phy_readl(mphy, mphy_reg->reg); /* 94 ~ 103 */
	}

	ufs_mtk_phy_writel(mphy, 0x00000000, 0x0000);
	ufs_mtk_phy_writel(mphy, 0x00002A28, 0x0004);
	for (; mphy_reg < &mphy_reg_list_ufs4[109]; val++, mphy_reg++)
		*val = ufs_mtk_phy_readl(mphy, mphy_reg->reg); /* 104 ~ 108 */

	ufs_mtk_phy_rmwl(mphy, BIT(5), BIT(5), 0x1044);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 109 */

	/* Enable CK */
	ufs_mtk_phy_rmwl(mphy, BIT(11), BIT(11), 0xA02C);
	ufs_mtk_phy_rmwl(mphy, BIT(11), BIT(11), 0xA12C);
	ufs_mtk_phy_rmwl(mphy, BIT(13) | BIT(14), BIT(13) | BIT(14), 0xA6C8);
	ufs_mtk_phy_rmwl(mphy, BIT(10), BIT(10), 0xA638);
	ufs_mtk_phy_rmwl(mphy, BIT(13) | BIT(14), BIT(13) | BIT(14), 0xA7C8);
	ufs_mtk_phy_rmwl(mphy, BIT(10), BIT(10), 0xA738);

	/* Dump [Lane0] RX RG */
	for (; mphy_reg < &mphy_reg_list_ufs4[112]; val++, mphy_reg++)
		*val = ufs_mtk_phy_readl(mphy, mphy_reg->reg); /* 110 ~ 111 */

	ufs_mtk_phy_rmwl(mphy, BIT(25), 0, 0xC0DC);
	ufs_mtk_phy_rmwl(mphy, BIT(25), BIT(25), 0xC0DC);
	ufs_mtk_phy_rmwl(mphy, BIT(25), 0, 0xC0DC);

	for (; mphy_reg < &mphy_reg_list_ufs4[120]; val++, mphy_reg++)
		*val = ufs_mtk_phy_readl(mphy, mphy_reg->reg); /* 112 ~ 119 */

	ufs_mtk_phy_rmwl(mphy, BIT(27), 0, 0xC0C0);
	ufs_mtk_phy_rmwl(mphy, BIT(27), BIT(27), 0xC0C0);
	ufs_mtk_phy_rmwl(mphy, BIT(27), 0, 0xC0C0);

	for (; mphy_reg < &mphy_reg_list_ufs4[130]; val++, mphy_reg++)
		*val = ufs_mtk_phy_readl(mphy, mphy_reg->reg); /* 120 ~ 129 */

	/* Dump [Lane1] RX RG */
	for (; mphy_reg < &mphy_reg_list_ufs4[132]; val++, mphy_reg++)
		*val = ufs_mtk_phy_readl(mphy, mphy_reg->reg); /* 130 ~ 131 */

	ufs_mtk_phy_rmwl(mphy, BIT(25), 0, 0xC1DC);
	ufs_mtk_phy_rmwl(mphy, BIT(25), BIT(25), 0xC1DC);
	ufs_mtk_phy_rmwl(mphy, BIT(25), 0, 0xC1DC);

	for (; mphy_reg < &mphy_reg_list_ufs4[140]; val++, mphy_reg++)
		*val = ufs_mtk_phy_readl(mphy, mphy_reg->reg); /* 132 ~ 139 */

	ufs_mtk_phy_rmwl(mphy, BIT(27), 0, 0xC1C0);
	ufs_mtk_phy_rmwl(mphy, BIT(27), BIT(27), 0xC1C0);
	ufs_mtk_phy_rmwl(mphy, BIT(27), 0, 0xC1C0);

	for (; mphy_reg < &mphy_reg_list_ufs4[140]; val++, mphy_reg++)
		*val = ufs_mtk_phy_readl(mphy, mphy_reg->reg); /* 140 ~ 149 */

	/* Disable CK */
	ufs_mtk_phy_rmwl(mphy, BIT(11), 0, 0xA02C);
	ufs_mtk_phy_rmwl(mphy, BIT(11), 0, 0xA12C);
	ufs_mtk_phy_rmwl(mphy, BIT(13) | BIT(14), 0, 0xA6C8);
	ufs_mtk_phy_rmwl(mphy, BIT(10), 0, 0xA638);
	ufs_mtk_phy_rmwl(mphy, BIT(13) | BIT(14), 0, 0xA7C8);
	ufs_mtk_phy_rmwl(mphy, BIT(10), 0, 0xA738);
};

static void ufs_mtk_dbg_phy_trace_ufs5(struct ufs_hba *hba, u8 stage)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct ufs_mtk_mphy_reg *mphy_reg = mphy_reg_list_ufs5;
	u32 *val = mphy_record[stage].record_ufs5;
	struct phy *mphy = host->mphy;

	/* ETHC LEQ/FEDAC code probe */
	ufs_mtk_phy_writel(mphy, 0x00025200, 0xC0DC);
	ufs_mtk_phy_writel(mphy, 0x02025200, 0xC0DC);
	ufs_mtk_phy_writel(mphy, 0x00025200, 0xC0DC);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 0 */
	ufs_mtk_phy_writel(mphy, 0x00025200, 0xC1DC);
	ufs_mtk_phy_writel(mphy, 0x02025200, 0xC1DC);
	ufs_mtk_phy_writel(mphy, 0x00025200, 0xC1DC);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 1 */
	ufs_mtk_phy_writel(mphy, 0x90017F80, 0xC0C0);
	ufs_mtk_phy_writel(mphy, 0x98017F80, 0xC0C0);
	ufs_mtk_phy_writel(mphy, 0x90017F80, 0xC0C0);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 2 */
	ufs_mtk_phy_writel(mphy, 0x90017F80, 0xC1C0);
	ufs_mtk_phy_writel(mphy, 0x98017F80, 0xC1C0);
	ufs_mtk_phy_writel(mphy, 0x90017F80, 0xC1C0);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 3 */

	/* ETHC SADAC code probe */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 4 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 5 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 6 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 7 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 8 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 9 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 10 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 11 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 12 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 13 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 14 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 15 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 16 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 17 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 18 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 19 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 20 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 21 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 22 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 23 */

	/* G6K Get partial EQ values */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 24 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 25 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 26 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 27 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 28 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 29 */

	/* G6K Enable Debug Out */
	ufs_mtk_phy_writel(mphy, 0x00000101, 0xD074);
	ufs_mtk_phy_writel(mphy, 0x00000101, 0xD174);
	ufs_mtk_phy_writel(mphy, 0x00000002, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x00000002, 0xD070);
	ufs_mtk_phy_writel(mphy, 0x00000002, 0xD16C);
	ufs_mtk_phy_writel(mphy, 0x00000002, 0xD170);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 30 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 31 */
	ufs_mtk_phy_writel(mphy, 0x00000003, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x00000003, 0xD070);
	ufs_mtk_phy_writel(mphy, 0x00000003, 0xD16C);
	ufs_mtk_phy_writel(mphy, 0x00000003, 0xD170);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 32 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 33 */
	ufs_mtk_phy_writel(mphy, 0x00000004, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x00000004, 0xD070);
	ufs_mtk_phy_writel(mphy, 0x00000004, 0xD16C);
	ufs_mtk_phy_writel(mphy, 0x00000004, 0xD170);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 34 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 35 */
	ufs_mtk_phy_writel(mphy, 0x00000005, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x00000005, 0xD070);
	ufs_mtk_phy_writel(mphy, 0x00000005, 0xD16C);
	ufs_mtk_phy_writel(mphy, 0x00000005, 0xD170);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 36 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 37 */
	ufs_mtk_phy_writel(mphy, 0x00000006, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x00000006, 0xD070);
	ufs_mtk_phy_writel(mphy, 0x00000006, 0xD16C);
	ufs_mtk_phy_writel(mphy, 0x00000006, 0xD170);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 38 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 39 */

	/* G6K Get values */
	ufs_mtk_phy_writel(mphy, 0x00000010, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x00000010, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 40 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 41 */
	ufs_mtk_phy_writel(mphy, 0x00000012, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x00000012, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 42 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 43 */
	ufs_mtk_phy_writel(mphy, 0x00000014, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x00000014, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 44 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 45 */
	ufs_mtk_phy_writel(mphy, 0x00000016, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x00000016, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 46 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 47 */
	ufs_mtk_phy_writel(mphy, 0x00000018, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x00000018, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 48 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 49 */
	ufs_mtk_phy_writel(mphy, 0x0000001A, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x0000001A, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 50 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 51 */
	ufs_mtk_phy_writel(mphy, 0x0000001C, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x0000001C, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 52 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 53 */
	ufs_mtk_phy_writel(mphy, 0x0000001E, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x0000001E, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 54 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 55 */
	ufs_mtk_phy_writel(mphy, 0x00000020, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x00000020, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 56 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 57 */
	ufs_mtk_phy_writel(mphy, 0x00000022, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x00000022, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 58 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 59 */
	ufs_mtk_phy_writel(mphy, 0x00000024, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x00000024, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 60 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 61 */
	ufs_mtk_phy_writel(mphy, 0x00000026, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x00000026, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 62 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 63 */
	ufs_mtk_phy_writel(mphy, 0x00000028, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x00000028, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 64 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 65 */
	ufs_mtk_phy_writel(mphy, 0x0000002A, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x0000002A, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 66 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 67 */
	ufs_mtk_phy_writel(mphy, 0x0000002C, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x0000002C, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 68 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 69 */
	ufs_mtk_phy_writel(mphy, 0x0000002E, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x0000002E, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 70 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 71 */
	ufs_mtk_phy_writel(mphy, 0x00000030, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x00000030, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 72 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 73 */
	ufs_mtk_phy_writel(mphy, 0x00000036, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x00000036, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 74 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 75 */
	ufs_mtk_phy_writel(mphy, 0x00000038, 0xD06C);
	ufs_mtk_phy_writel(mphy, 0x00000038, 0xD16C);
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 76 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 77 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 78 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 79 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 80 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 81 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 82 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 83 */

	// G6K AGC;
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 84 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 85 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 86 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 87 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 88 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 89 */
	// G6K DFE;
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 90 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 91 */
	// G6K XSHv2;
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 92 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 93 */
	// G6K Data skew K;
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 94 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 95 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 96 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 97 */

	// G6K EDGE SKEW;
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 98 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 99 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 100 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 101 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 102 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 103 */

	// G6K PAMN DLEV;
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 104 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 105 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 106 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 107 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 108 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 109 */
	// G6K FOM==Need to cal to SW FOM;
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 110 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 111 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 112 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 113 */

	// G6K ALG OUTBD;
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 114 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 115 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 116 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 117 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 118 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 119 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 120 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 121 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 122 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 123 */

	// G6K ALG TIMEOUT;
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 124 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 125 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 126 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 127 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 128 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 129 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 130 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 131 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 132 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 133 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 134 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 135 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 136 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 137 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 138 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 139 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 140 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 141 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 142 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 143 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 144 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 145 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 146 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 147 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 148 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 149 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 150 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 151 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 152 */
	*(val++) = ufs_mtk_phy_readl(mphy, (mphy_reg++)->reg); /* 153 */
}

void ufs_mtk_dbg_phy_trace(struct ufs_hba *hba, u8 stage)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	if (!ufs_mtk_is_mphy_dump(hba))
		return;

	if (mphy_record[stage].time)
		return;

	mphy_record[stage].time = local_clock();

	ufs_mtk_dbg_phy_trace_ufs4(hba, stage);
	if (!host->legacy_ip_ver && host->ip_ver >= IP_VER_MT6995_A0)
		ufs_mtk_dbg_phy_trace_ufs5(hba, stage);

	mphy_record[stage].time_done = local_clock();
}
EXPORT_SYMBOL_GPL(ufs_mtk_dbg_phy_trace);

void ufs_mtk_dbg_phy_hibern8_notify(struct ufs_hba *hba, enum uic_cmd_dme cmd,
				    enum ufs_notify_change_status status)
{
	/* record burst mode mphy status after resume exit hibern8 complete */
	if (status == POST_CHANGE && cmd == UIC_CMD_DME_HIBER_EXIT &&
		(hba->pm_op_in_progress)) {

		ufs_mtk_dbg_phy_trace(hba, UFS_MPHY_INIT);
	}
}
EXPORT_SYMBOL_GPL(ufs_mtk_dbg_phy_hibern8_notify);

void ufs_mtk_dbg_phy_dump(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct timespec64 dur;
	u32 i, j;

	if (!ufs_mtk_is_mphy_dump(hba))
		return;

	for (i = 0; i < UFS_MPHY_STAGE_NUM; i++) {
		if (mphy_record[i].time == 0)
			continue;

		pr_info("%s: MPHY stage = %d\n", __func__, i);

		dur = ns_to_timespec64(mphy_record[i].time);
		pr_info("%s: MPHY record start at %6llu.%lu\n", __func__,
			dur.tv_sec, dur.tv_nsec);

		dur = ns_to_timespec64(mphy_record[i].time_done);
		pr_info("%s: MPHY record end at %6llu.%lu\n", __func__,
			dur.tv_sec, dur.tv_nsec);

		for (j = 0; j < MPHY_DUMP_NUM_UFS4; j++) {
			pr_info("%s: 0x%04X=0x%08X, %s\n", __func__,
				mphy_reg_list_ufs4[j].reg,
				mphy_record[i].record_ufs4[j],
				mphy_reg_list_ufs4[j].str);
		}

		if (host->legacy_ip_ver || host->ip_ver < IP_VER_MT6995_A0)
			continue;

		for (j = 0; j < MPHY_DUMP_NUM_UFS5; j++) {
			pr_info("%s: 0x%04X=0x%08X, %s\n", __func__,
				mphy_reg_list_ufs5[j].reg,
				mphy_record[i].record_ufs5[j],
				mphy_reg_list_ufs5[j].str);
		}

		/* clear mphy record time to avoid to print remaining log */
		mphy_record[i].time = 0;
	}
}
EXPORT_SYMBOL_GPL(ufs_mtk_dbg_phy_dump);

void ufs_mtk_dbg_phy_dump_work(struct work_struct *work)
{
	struct ufs_mtk_host *host;
	struct ufs_hba *hba;

	host = container_of(work, struct ufs_mtk_host, phy_dmp_work.work);
	hba = host->hba;

	ufs_mtk_dbg_phy_dump(hba);
}
EXPORT_SYMBOL_GPL(ufs_mtk_dbg_phy_dump_work);

void ufs_mtk_dbg_phy_enable(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	INIT_DELAYED_WORK(&host->phy_dmp_work, ufs_mtk_dbg_phy_dump_work);
	host->phy_dmp_workq = create_singlethread_workqueue("ufs_mtk_phy_dmp_wq");

	return;
}
EXPORT_SYMBOL_GPL(ufs_mtk_dbg_phy_enable);
#endif

static void ufshcd_l2_frame_decode(struct ufs_hba *hba, bool tx,
	u8 index, u32 type, u64 info)
{
	u64 promoted = 0;
	char pstr[20] = { 0 };
	int ret = 0;

	type = (type >> (index * 2)) & 0x3;
	info = (info >> (index * 8)) & 0xff;

	switch (type) {
	case TYPE_DATA:
		dev_err(hba->dev, "[DATA] TC: %lld, frame sequence: %lld",
			(info >> DL_TC_OFFSET) & 0x1, (info & 0x1f));
		break;
	case TYPE_AFC:
		if (tx) {
			promoted = (info >> DL_PROMOTED_OFFSET) & 0x1;
			ret = snprintf(pstr, sizeof(pstr),
				"Promoted: %lld, ", promoted);
			if (ret < 0)
				break;
		}
		dev_err(hba->dev, "[AFC] Creq: %lld, %sTC: %lld, frame sequence: %lld",
			(info >> DL_CREQ_OFFSET) & 0x1, pstr,
			(info >> DL_TC_OFFSET) & 0x1, (info & 0x1f));
		break;
	case TYPE_NAC:
		dev_err(hba->dev, "[NAC] Rreq: %lld",
			(info >> DL_RREQ_OFFSET) & 0x1);
		break;
	default:
		dev_err(hba->dev, "[UNKNOWN] Unknown frame type: %u", type);
		break;
	}
}

void ufs_mtk_dbg_timeout_dump(struct ufs_hba *hba)
{
	int err;
	u32 r_d031 = 0, r_d032 = 0, r_d081 = 0, r_d083 = 0, r_d097 = 0;

	err = ufshcd_dme_get_attr_backdoor(hba,
		UIC_ARG_MIB(0xD031), &r_d031);
	if (err)
		dev_err(hba->dev, "D031, err:%d", err);

	err = ufshcd_dme_get_attr_backdoor(hba,
		UIC_ARG_MIB(0xD032), &r_d032);
	if (err)
		dev_err(hba->dev, "D032, err:%d", err);

	err = ufshcd_dme_get_attr_backdoor(hba,
		UIC_ARG_MIB(0xD081), &r_d081);
	if (err)
		dev_err(hba->dev, "D081, err:%d", err);


	err = ufshcd_dme_get_attr_backdoor(hba,
		UIC_ARG_MIB(0xD083), &r_d083);
	if (err)
		dev_err(hba->dev, "D083, err:%d", err);


	err = ufshcd_dme_get_attr_backdoor(hba,
		UIC_ARG_MIB(0xD097), &r_d097);
	if (err)
		dev_err(hba->dev, "D097, err:%d", err);

	dev_err(hba->dev, "D031: 0x%x\n", r_d031);
	dev_err(hba->dev, "D032: 0x%x\n", r_d032);
	dev_err(hba->dev, "D081: 0x%x\n", r_d081);
	dev_err(hba->dev, "D083: 0x%x\n", r_d083);
	dev_err(hba->dev, "D097: 0x%x\n", r_d097);
}
EXPORT_SYMBOL_GPL(ufs_mtk_dbg_timeout_dump);

void ufs_mtk_dbg_l2_dump(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	int err, i, j;
	u8 dl_tx_idx, dl_rx_idx;
	u32 dl_tx_history = 0, dl_rx_history = 0;
	u32 dl_tx_info_0 = 0, dl_tx_info_1 = 0;
	u32 dl_rx_info_0 = 0, dl_rx_info_1 = 0;
	u64 dl_tx_info = 0, dl_rx_info = 0;

	if (host->ip_ver < IP_VER_MT6899 || host->legacy_ip_ver)
		return;

	err = ufshcd_dme_get_attr_backdoor(hba,
		UIC_ARG_MIB(VENDOR_DL_RX_FRAME_HISTORY), &dl_rx_history);
	if (err) {
		dev_err(hba->dev, "VENDOR_DL_RX_FRAME_HISTORY, err:%d", err);
		return;
	}

	err = ufshcd_dme_get_attr_backdoor(hba,
		UIC_ARG_MIB(VENDOR_DL_RX_FRAME_INFO_0), &dl_rx_info_0);
	if (err) {
		dev_err(hba->dev, "VENDOR_DL_RX_FRAME_INFO_0, err:%d", err);
		return;
	}

	err = ufshcd_dme_get_attr_backdoor(hba,
		UIC_ARG_MIB(VENDOR_DL_RX_FRAME_INFO_1), &dl_rx_info_1);
	if (err) {
		dev_err(hba->dev, "VENDOR_DL_RX_FRAME_INFO_1, err:%d", err);
		return;
	}

	err = ufshcd_dme_get_attr_backdoor(hba,
		UIC_ARG_MIB(VENDOR_DL_TX_FRAME_HISTORY), &dl_tx_history);
	if (err) {
		dev_err(hba->dev, "VENDOR_DL_TX_FRAME_HISTORY, err:%d", err);
		return;
	}

	err = ufshcd_dme_get_attr_backdoor(hba,
		UIC_ARG_MIB(VENDOR_DL_TX_FRAME_INFO_0), &dl_tx_info_0);
	if (err) {
		dev_err(hba->dev, "VENDOR_DL_TX_FRAME_INFO_0, err:%d", err);
		return;
	}

	err = ufshcd_dme_get_attr_backdoor(hba,
		UIC_ARG_MIB(VENDOR_DL_TX_FRAME_INFO_1), &dl_tx_info_1);
	if (err) {
		dev_err(hba->dev, "VENDOR_DL_TX_FRAME_INFO_1, err:%d", err);
		return;
	}

	dev_err(hba->dev, "VENDOR_DL_RX_FRAME_HISTORY: 0x%x\n", dl_rx_history);
	dev_err(hba->dev, "VENDOR_DL_RX_FRAME_INFO_0: 0x%x\n", dl_rx_info_0);
	dev_err(hba->dev, "VENDOR_DL_RX_FRAME_INFO_1: 0x%x\n", dl_rx_info_1);
	dev_err(hba->dev, "VENDOR_DL_TX_FRAME_HISTORY: 0x%x\n", dl_tx_history);
	dev_err(hba->dev, "VENDOR_DL_TX_FRAME_INFO_0: 0x%x\n", dl_tx_info_0);
	dev_err(hba->dev, "VENDOR_DL_TX_FRAME_INFO_1: 0x%x\n", dl_tx_info_1);

	dev_err(hba->dev, "== DL TX Frame History ==");
	dl_tx_idx = (dl_tx_history >> DL_TX_FRAME_INDEX_OFFSET);
	dl_tx_info = ((u64)dl_rx_info_1 << 32) | dl_rx_info_0;
	for (i = 0; i < DL_FRAME_MAX; i++) {
		j = (i + dl_tx_idx) % DL_FRAME_MAX;
		ufshcd_l2_frame_decode(hba, true, j, dl_tx_history, dl_tx_info);
	}

	dev_err(hba->dev, "== DL RX Frame History ==");
	dl_rx_idx = (dl_rx_history >> DL_RX_FRAME_INDEX_OFFSET);
	dl_rx_info = ((u64)dl_tx_info_1 << 32) | dl_tx_info_0;
	for (i = 0; i < DL_FRAME_MAX; i++) {
		j = (i + dl_rx_idx) % DL_FRAME_MAX;
		ufshcd_l2_frame_decode(hba, false, j, dl_rx_history, dl_rx_info);
	}
}
EXPORT_SYMBOL_GPL(ufs_mtk_dbg_l2_dump);

/* Debug Probe For MT6995 and above */
struct ufs_mtk_dbg_probe_module {
	const char *name;
	const u32 group_sel_reg;
	const u8 group_high;
	const u8 group_low;
	const u8 group_num;
	const u8 byte_sel;
};
static struct ufs_mtk_dbg_probe_module dbg_module_list[] = {
	{ "CCU"     , REG_UFS_DEBUG_MSEL_G0,  3,  0, 16, BSEL_CCU      },
	{ "MRU"     , REG_UFS_DEBUG_MSEL_G0,  7,  4, 16, BSEL_MRU      },
	{ "DAU"     , REG_UFS_DEBUG_MSEL_G2, 27, 24, 16, BSEL_DAU      },
	{ "CIP"     , REG_UFS_DEBUG_MSEL_G0, 11,  8, 16, BSEL_CIP      },
	{ "SCS"     , REG_UFS_DEBUG_SEL    ,  3,  0, 16, BSEL_SCS      },
	{ "WDU"     , REG_UFS_DEBUG_MSEL_G1,  3,  0, 16, BSEL_WDU      },
	{ "WDC"     , REG_UFS_DEBUG_MSEL_G1,  7,  4, 16, BSEL_WDC      },
	{ "WDN"     , REG_UFS_DEBUG_MSEL_G1, 11,  8, 16, BSEL_WDN      },
	{ "RDU"     , REG_UFS_DEBUG_MSEL_G1, 15, 12, 16, BSEL_RDU      },
	{ "RDC"     , REG_UFS_DEBUG_MSEL_G1, 19, 16, 16, BSEL_RDC      },
	{ "RDN"     , REG_UFS_DEBUG_MSEL_G1, 23, 20, 16, BSEL_RDN      },
	{ "AXM"     , REG_UFS_DEBUG_MSEL_G2,  3,  0, 16, BSEL_AXM      },
	{ "AXMR"    , REG_UFS_DEBUG_MSEL_G2,  5,  4,  4, BSEL_AXMR     },
	{ "AXMW"    , REG_UFS_DEBUG_MSEL_G2,  7,  6,  4, BSEL_AXMW     },
	{ "AW"      , REG_UFS_DEBUG_MSEL_G2,  9,  8,  4, BSEL_AW       },
	{ "DW"      , REG_UFS_DEBUG_MSEL_G2, 11, 10,  4, BSEL_DW       },
	{ "UAU"     , REG_UFS_DEBUG_MSEL_G2, 29, 28,  4, BSEL_UAU      },
	{ "CPORT_TX",                     0,  0,  0,  0, BSEL_CPORT_TX },
	{ "CPORT_RX",                     0,  0,  0,  0, BSEL_CPORT_RX },
	{ "UNIPRO_0",                     0,  0,  0,  0, BSEL_UNIPRO_0 },
	{ "UNIPRO_1",                     0,  0,  0,  0, BSEL_UNIPRO_1 },
	{ "UNIPRO_2",                     0,  0,  0,  0, BSEL_UNIPRO_2 },
	{ "AES_ENC" , REG_UFS_DEBUG_MSEL_G2, 15, 12, 16, BSEL_AES_ENC  },
	{ "AES_DEC" , REG_UFS_DEBUG_MSEL_G2, 19, 16, 16, BSEL_AES_DEC  },
	{ "AES_CFG" , REG_UFS_DEBUG_MSEL_G2, 23, 20, 16, BSEL_AES_CFG  },
	{ "CQ"      , REG_UFS_DEBUG_SEL    ,  3,  0, 16, BSEL_CQ       },
	{ "SQ"      , REG_UFS_DEBUG_SEL    ,  3,  0, 16, BSEL_SQ       },
	{ "SQ_ARB"  , REG_UFS_DEBUG_SEL    ,  3,  0, 16, BSEL_SQ_ARB   },
	{ "SQ_PRI"  , REG_UFS_DEBUG_SEL    ,  3,  0, 16, BSEL_SQ_PRI   },
	{ "SQ_RR"   , REG_UFS_DEBUG_SEL    ,  3,  0, 16, BSEL_SQ_RR    },
	{ "AR"      , REG_UFS_DEBUG_MSEL_G1, 25, 24,  4, BSEL_AR       },
	{ "DR"      , REG_UFS_DEBUG_MSEL_G1, 27, 26,  4, BSEL_DR       },
};

/*
 * ufs_mtk_dbg_probe_read - General helper to select a debug probe group and
 * read the probe output register.
 *
 * @hba:           UFS host controller
 * @byte_sel:      Byte-select value (BSEL_*) identifying the module
 * @group_sel_reg: Register address for group selection (0 if not applicable)
 * @group_high:    High bit of the group field in @group_sel_reg
 * @group_low:     Low bit of the group field in @group_sel_reg
 * @group:         Group index to select
 *
 * Writes the group index into @group_sel_reg (when non-zero), programs
 * @byte_sel into REG_UFS_DEBUG_SEL, and returns the value read from
 * REG_UFS_PROBE.
 */
u32 ufs_mtk_dbg_probe_read(struct ufs_hba *hba, u8 byte_sel, u32 group_sel_reg,
			   u8 group_high, u8 group_low, u8 group)
{
	u32 byte_sel_val = (byte_sel << 4 | byte_sel << 10 |
			    byte_sel << 16 | byte_sel << 22);
	u32 mask;

	if (group_sel_reg) {
		mask = GENMASK(group_high, group_low);
		ufshcd_rmwl(hba, mask, (group << group_low) & mask,
			    group_sel_reg);
	}

	mask = GENMASK(27, 4);
	ufshcd_rmwl(hba, mask, byte_sel_val & mask, REG_UFS_DEBUG_SEL);

	return ufshcd_readl(hba, REG_UFS_PROBE);
}
EXPORT_SYMBOL_GPL(ufs_mtk_dbg_probe_read);

static void ufs_mtk_dbg_probe_module(struct ufs_hba *hba,
				     struct ufs_mtk_dbg_probe_module *m,
				     char **buff, unsigned long *size,
				     struct seq_file *file, const char *prefix)
{
	size_t len = 0;
	char str[256];
	u8 group;
	int ret;

	if (!m->group_sel_reg) {
		SPREAD_PRINTF(buff, size, file, "%s0x%08X\n", prefix,
			      ufs_mtk_dbg_probe_read(hba, m->byte_sel,
						     0, 0, 0, 0));
		return;
	}

	for (group = 0; group < m->group_num; group++) {
		ret = snprintf(str + len, sizeof(str) - len, "%s%d:0x%08X",
			       group ? "," : "", group,
			       ufs_mtk_dbg_probe_read(hba, m->byte_sel,
						      m->group_sel_reg,
						      m->group_high,
						      m->group_low, group));
		if (ret < 0 || ret + len > sizeof(str))
			break;

		len += ret;
	}

	SPREAD_PRINTF(buff, size, file, "%s%s\n", prefix, str);
}

static void ufs_mtk_dbg_probe_dump(struct ufs_hba *hba, char **buff,
				   unsigned long *size, struct seq_file *file)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	int ret, i, aes_core;
	char prefix[32];

	if (host->legacy_ip_ver || host->ip_ver < IP_VER_MT6995_A0)
		return;

	/* setup each byte output for all module */
	ufshcd_writel(hba, 0x00000000, REG_UFS_DEBUG_SEL_B0);
	ufshcd_writel(hba, 0x55555555, REG_UFS_DEBUG_SEL_B1);
	ufshcd_writel(hba, 0xAAAAAAAA, REG_UFS_DEBUG_SEL_B2);
	ufshcd_writel(hba, 0xFFFFFFFF, REG_UFS_DEBUG_SEL_B3);
	ufshcd_writel(hba, 0x00000000, REG_UFS_MDBG_SEL_EXT_B0);
	ufshcd_writel(hba, 0x55555555, REG_UFS_MDBG_SEL_EXT_B1);
	ufshcd_writel(hba, 0xAAAAAAAA, REG_UFS_MDBG_SEL_EXT_B2);
	ufshcd_writel(hba, 0xFFFFFFFF, REG_UFS_MDBG_SEL_EXT_B3);

	for (i = 0; i < ARRAY_SIZE(dbg_module_list); i++) {
		struct ufs_mtk_dbg_probe_module *m = &dbg_module_list[i];

		switch (m->byte_sel) {
		case BSEL_AES_ENC:
			for (aes_core = 0; aes_core < 4; aes_core++) {
				ret = snprintf(prefix, sizeof(prefix), "%s-Core%d=",
					       m->name, aes_core);
				if (ret < 0)
					break;

				ufshcd_rmwl(hba, GENMASK(7, 6), (aes_core << 6),
					    REG_UFS_AES_DEBUG_SEL);
				ufs_mtk_dbg_probe_module(hba, m, buff, size,
							 file, prefix);
			}
			break;

		case BSEL_AES_DEC:
			for (aes_core = 0; aes_core < 4; aes_core++) {
				ret = snprintf(prefix, sizeof(prefix), "%s-Core%d=",
					       m->name, aes_core);
				if (ret < 0)
					break;

				ufshcd_rmwl(hba, GENMASK(3, 2), (aes_core << 2),
					    REG_UFS_AES_DEBUG_SEL);
				ufs_mtk_dbg_probe_module(hba, m, buff, size,
							 file, prefix);
			}
			break;

		default:
			ret = snprintf(prefix, sizeof(prefix), "%s=", m->name);
			if (ret < 0)
				break;

			ufs_mtk_dbg_probe_module(hba, m, buff, size, file,
						 prefix);
		}
	}
}

static void probe_ufshcd_clk_gating(void *data, struct ufs_hba *hba,
				    int state)
{
	int ptr;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct cmd_hist_struct *cmd_hist;
	struct ufs_mtk_dbg *mdbg;

	if (IS_ERR_OR_NULL(host))
		return;

	mdbg = host->mdbg;
	if (IS_ERR_OR_NULL(mdbg))
		return;

	if (!mdbg->cmd_hist_enabled)
		return;

	ptr = cmd_hist_get_entry(mdbg);

	cmd_hist = mdbg->cmd_hist;
	cmd_hist[ptr].event = CMD_CLK_GATING;
	cmd_hist[ptr].cmd.clk_gating.state = state;

#if IS_ENABLED(CONFIG_MTK_UFS_DEBUG_BUILD)
	if (host->mphy) {
		ufs_mtk_phy_writel(host->mphy, 0xC1000200, 0x20C0);
		cmd_hist[ptr].cmd.clk_gating.arg1 =
			ufs_mtk_phy_readl(host->mphy, 0xA09C);
		cmd_hist[ptr].cmd.clk_gating.arg2 =
			ufs_mtk_phy_readl(host->mphy, 0xA19C);
		ufs_mtk_phy_writel(host->mphy, 0, 0x20C0);
	} else {
		cmd_hist[ptr].cmd.clk_gating.arg1 = 0;
		cmd_hist[ptr].cmd.clk_gating.arg2 = 0;
	}
	cmd_hist[ptr].cmd.clk_gating.arg3 = 0;
#endif
}

static void probe_ufshcd_profile_clk_scaling(void *data, struct ufs_hba *hba,
	const char *profile_info, s64 time_us, int err)
{
	int ptr;
	struct cmd_hist_struct *cmd_hist;
	struct ufs_mtk_dbg *mdbg = ufshcd_to_dbg(hba);

	if (IS_ERR_OR_NULL(mdbg))
		return;

	if (!mdbg->cmd_hist_enabled)
		return;

	ptr = cmd_hist_get_entry(mdbg);

	cmd_hist = mdbg->cmd_hist;
	cmd_hist[ptr].event = CMD_CLK_SCALING;
	if (!strcmp(profile_info, "up"))
		cmd_hist[ptr].cmd.clk_scaling.state = CLKS_SCALE_UP;
	else
		cmd_hist[ptr].cmd.clk_scaling.state = CLKS_SCALE_DOWN;
	cmd_hist[ptr].cmd.clk_scaling.err = err;
}

static void probe_ufshcd_pm(void *data, struct ufs_hba *hba,
			    int err, s64 time_us,
			    int pwr_mode, int link_state,
			    enum ufsdbg_pm_state state)
{
	int ptr;
	struct cmd_hist_struct *cmd_hist;
	struct ufs_mtk_dbg *mdbg = ufshcd_to_dbg(hba);

	if (IS_ERR_OR_NULL(mdbg))
		return;

	if (!mdbg->cmd_hist_enabled)
		return;

	ptr = cmd_hist_get_entry(mdbg);

	cmd_hist = mdbg->cmd_hist;
	cmd_hist[ptr].event = CMD_PM;
	cmd_hist[ptr].cmd.pm.state = state;
	cmd_hist[ptr].cmd.pm.err = err;
	cmd_hist[ptr].cmd.pm.time_us = time_us;
	cmd_hist[ptr].cmd.pm.pwr_mode = pwr_mode;
	cmd_hist[ptr].cmd.pm.link_state = link_state;
}

static void probe_ufshcd_runtime_suspend(void *data, struct ufs_hba *hba,
			    int err, s64 time_us,
			    int pwr_mode, int link_state)
{
	probe_ufshcd_pm(data, hba, err, time_us, pwr_mode, link_state,
			UFSDBG_RUNTIME_SUSPEND);
}

static void probe_ufshcd_runtime_resume(void *data, struct ufs_hba *hba,
			    int err, s64 time_us,
			    int pwr_mode, int link_state)
{
#if IS_ENABLED(CONFIG_MTK_UFS_DEBUG_BUILD)
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	/* Enable UFS AXI outstanding monitor */
	if (host->ip_ver == IP_VER_MT6995_A0 ||
	    host->ip_ver == IP_VER_MT6995_B0)
		writel(0x1, reg_ufscfg_ao_ap + 0x1C);
#endif
	probe_ufshcd_pm(data, hba, err, time_us, pwr_mode, link_state,
			UFSDBG_RUNTIME_RESUME);
}

static void probe_ufshcd_system_suspend(void *data, struct ufs_hba *hba,
			    int err, s64 time_us,
			    int pwr_mode, int link_state)
{
	probe_ufshcd_pm(data, hba, err, time_us, pwr_mode, link_state,
			UFSDBG_SYSTEM_SUSPEND);
}

static void probe_ufshcd_system_resume(void *data, struct ufs_hba *hba,
			    int err, s64 time_us,
			    int pwr_mode, int link_state)
{
#if IS_ENABLED(CONFIG_MTK_UFS_DEBUG_BUILD)
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	/* Enable UFS AXI outstanding monitor */
	if (host->ip_ver == IP_VER_MT6995_A0 ||
	    host->ip_ver == IP_VER_MT6995_B0)
		writel(0x1, reg_ufscfg_ao_ap + 0x1C);
#endif
	probe_ufshcd_pm(data, hba, err, time_us, pwr_mode, link_state,
			UFSDBG_SYSTEM_RESUME);
}

/*
 * Data structures to store tracepoints information
 */
struct tracepoints_table {
	const char *name;
	void *func;
	struct tracepoint *tp;
	bool init;
};

static struct tracepoints_table interests[] = {
	{.name = "ufshcd_command", .func = probe_ufshcd_command},
	{.name = "ufshcd_uic_command", .func = probe_ufshcd_uic_command},
	{.name = "ufshcd_upiu", .func = ufs_mtk_trace_ufshcd_upiu},
	{.name = "ufshcd_clk_gating", .func = probe_ufshcd_clk_gating},
	{
		.name = "ufshcd_profile_clk_scaling",
		.func = probe_ufshcd_profile_clk_scaling
	},
	{
		.name = "android_vh_ufs_send_command",
		.func = probe_android_vh_ufs_send_command
	},
	{
		.name = "android_vh_ufs_compl_command",
		.func = probe_android_vh_ufs_compl_command
	},
	{.name = "android_vh_ufs_send_tm_command", .func = probe_android_vh_ufs_send_tm_command},
	{.name = "ufshcd_wl_runtime_suspend", .func = probe_ufshcd_runtime_suspend},
	{.name = "ufshcd_wl_runtime_resume", .func = probe_ufshcd_runtime_resume},
	{.name = "ufshcd_wl_suspend", .func = probe_ufshcd_system_suspend},
	{.name = "ufshcd_wl_resume", .func = probe_ufshcd_system_resume},
};

#define FOR_EACH_INTEREST(i) \
	for (i = 0; i < sizeof(interests) / sizeof(struct tracepoints_table); \
	i++)

/*
 * Find the struct tracepoint* associated with a given tracepoint
 * name.
 */
static void lookup_tracepoints(struct tracepoint *tp, void *ignore)
{
	int i;

	FOR_EACH_INTEREST(i) {
		if (strcmp(interests[i].name, tp->name) == 0)
			interests[i].tp = tp;
	}
}

int ufs_mtk_dbg_cmd_hist_enable(struct ufs_mtk_dbg *mdbg)
{
	unsigned long flags;

	spin_lock_irqsave(&mdbg->cmd_hist_lock, flags);
	if (!mdbg->cmd_hist) {
		mdbg->cmd_hist_enabled = false;
		spin_unlock_irqrestore(&mdbg->cmd_hist_lock, flags);
		return -ENOMEM;
	}

	mdbg->cmd_hist_enabled = true;
	spin_unlock_irqrestore(&mdbg->cmd_hist_lock, flags);

	return 0;
}
EXPORT_SYMBOL_GPL(ufs_mtk_dbg_cmd_hist_enable);

int ufs_mtk_dbg_cmd_hist_disable(struct ufs_mtk_dbg *mdbg)
{
	unsigned long flags;

	spin_lock_irqsave(&mdbg->cmd_hist_lock, flags);
	mdbg->cmd_hist_enabled = false;
	spin_unlock_irqrestore(&mdbg->cmd_hist_lock, flags);

	return 0;
}
EXPORT_SYMBOL_GPL(ufs_mtk_dbg_cmd_hist_disable);

#define CLK_GATING_STATE_MAX (4)

static char *clk_gating_state_str[CLK_GATING_STATE_MAX + 1] = {
	"clks_off",
	"clks_on",
	"req_clks_off",
	"req_clks_on",
	"unknown"
};

static void ufs_mtk_dbg_print_clk_gating_event(struct ufs_mtk_dbg *mdbg,
					char **buff, unsigned long *size,
					struct seq_file *m, int ptr)
{
	struct timespec64 dur;
	struct cmd_hist_struct *cmd_hist = mdbg->cmd_hist;
	int idx = cmd_hist[ptr].cmd.clk_gating.state;

	if (idx < 0 || idx >= CLK_GATING_STATE_MAX)
		idx = CLK_GATING_STATE_MAX;

	dur = ns_to_timespec64(cmd_hist[ptr].time);
	SPREAD_PRINTF(buff, size, m,
		"%3d-CLK_GAT(%d),%6llu.%09lu,%5d,%2d,%13s,arg1=0x%X,arg2=0x%X,arg3=0x%X\n",
		ptr,
		cmd_hist[ptr].cpu,
		dur.tv_sec, dur.tv_nsec,
		cmd_hist[ptr].pid,
		cmd_hist[ptr].event,
		clk_gating_state_str[idx],
		cmd_hist[ptr].cmd.clk_gating.arg1,
		cmd_hist[ptr].cmd.clk_gating.arg2,
		cmd_hist[ptr].cmd.clk_gating.arg3
		);
}

#define CLK_SCALING_STATE_MAX (2)

static char *clk_scaling_state_str[CLK_SCALING_STATE_MAX + 1] = {
	"clk scale down",
	"clk scale up",
	"unknown"
};

static void ufs_mtk_dbg_print_clk_scaling_event(struct ufs_mtk_dbg *mdbg,
					char **buff, unsigned long *size,
					struct seq_file *m, int ptr)
{
	struct timespec64 dur;
	struct cmd_hist_struct *cmd_hist = mdbg->cmd_hist;
	int idx = cmd_hist[ptr].cmd.clk_scaling.state;

	if (idx < 0 || idx >= CLK_SCALING_STATE_MAX)
		idx = CLK_SCALING_STATE_MAX;

	dur = ns_to_timespec64(cmd_hist[ptr].time);
	SPREAD_PRINTF(buff, size, m,
		"%3d-CLKSCAL(%d),%6llu.%09lu,%5d,%2d,%15s, err:%d\n",
		ptr,
		cmd_hist[ptr].cpu,
		dur.tv_sec, dur.tv_nsec,
		cmd_hist[ptr].pid,
		cmd_hist[ptr].event,
		clk_scaling_state_str[idx],
		cmd_hist[ptr].cmd.clk_scaling.err
		);
}

#define UFSDBG_PM_STATE_MAX (4)
static char *ufsdbg_pm_state_str[UFSDBG_PM_STATE_MAX + 1] = {
	"rs",
	"rr",
	"ss",
	"sr",
	"unknown"
};

static void ufs_mtk_dbg_print_pm_event(struct ufs_mtk_dbg *mdbg,
					char **buff, unsigned long *size,
					struct seq_file *m, int ptr)
{
	struct timespec64 dur;
	struct cmd_hist_struct *cmd_hist = mdbg->cmd_hist;
	int idx = cmd_hist[ptr].cmd.pm.state;
	int err = cmd_hist[ptr].cmd.pm.err;
	unsigned long time_us = cmd_hist[ptr].cmd.pm.time_us;
	int pwr_mode = cmd_hist[ptr].cmd.pm.pwr_mode;
	int link_state = cmd_hist[ptr].cmd.pm.link_state;

	if (idx < 0 || idx >= UFSDBG_PM_STATE_MAX)
		idx = UFSDBG_PM_STATE_MAX;

	dur = ns_to_timespec64(cmd_hist[ptr].time);
	SPREAD_PRINTF(buff, size, m,
		"%3d-PWR_MOD(%d),%6llu.%09lu,%5d,%2d,%3s, ret=%d, time_us=%8lu, pwr_mode=%d, link_status=%d\n",
		ptr,
		cmd_hist[ptr].cpu,
		dur.tv_sec, dur.tv_nsec,
		cmd_hist[ptr].pid,
		cmd_hist[ptr].event,
		ufsdbg_pm_state_str[idx],
		err,
		time_us,
		pwr_mode,
		link_state
		);
}

static void ufs_mtk_dbg_print_device_reset_event(struct ufs_mtk_dbg *mdbg,
					char **buff, unsigned long *size,
					struct seq_file *m, int ptr)
{
	struct timespec64 dur;
	struct cmd_hist_struct *cmd_hist = mdbg->cmd_hist;
	int idx = cmd_hist[ptr].cmd.clk_gating.state;

	if (idx < 0 || idx >= CLK_GATING_STATE_MAX)
		idx = CLK_GATING_STATE_MAX;

	dur = ns_to_timespec64(cmd_hist[ptr].time);
	SPREAD_PRINTF(buff, size, m,
		"%3d-DEV_RST(%d),%6llu.%09lu,%5d,%2d,%13s\n",
		ptr,
		cmd_hist[ptr].cpu,
		dur.tv_sec, dur.tv_nsec,
		cmd_hist[ptr].pid,
		cmd_hist[ptr].event,
		"device reset"
		);
}

static void ufs_mtk_dbg_print_uic_event(struct ufs_mtk_dbg *mdbg,
					char **buff, unsigned long *size,
					struct seq_file *m, int ptr)
{
	struct timespec64 dur;
	struct cmd_hist_struct *cmd_hist = mdbg->cmd_hist;

	dur = ns_to_timespec64(cmd_hist[ptr].time);
	SPREAD_PRINTF(buff, size, m,
		"%3d-UIC_CMD(%d),%6llu.%09lu,%5d,%2d,0x%2x,arg1=0x%X,arg2=0x%X,arg3=0x%X,\t%llu\n",
		ptr,
		cmd_hist[ptr].cpu,
		dur.tv_sec, dur.tv_nsec,
		cmd_hist[ptr].pid,
		cmd_hist[ptr].event,
		cmd_hist[ptr].cmd.uic.cmd,
		cmd_hist[ptr].cmd.uic.arg1,
		cmd_hist[ptr].cmd.uic.arg2,
		cmd_hist[ptr].cmd.uic.arg3,
		cmd_hist[ptr].duration
		);
}

static void ufs_mtk_dbg_print_utp_event(struct ufs_mtk_dbg *mdbg,
					char **buff, unsigned long *size,
					struct seq_file *m, int ptr)
{
	struct timespec64 dur;
	struct cmd_hist_struct *cmd_hist = mdbg->cmd_hist;

	dur = ns_to_timespec64(cmd_hist[ptr].time);
	if (cmd_hist[ptr].cmd.utp.lba == 0xFFFFFFFFFFFFFFFF)
		cmd_hist[ptr].cmd.utp.lba = 0;
	SPREAD_PRINTF(buff, size, m,
		"%3d-UTP_CMD(%d),%6llu.%09lu,%5d,%2d,0x%2x,t=%2d(%1d),db:0x%8x,is:0x%8x,crypt:%d,%d,lba=%10llu,len=%6d,\t%llu\n",
		ptr,
		cmd_hist[ptr].cpu,
		dur.tv_sec, dur.tv_nsec,
		cmd_hist[ptr].pid,
		cmd_hist[ptr].event,
		cmd_hist[ptr].cmd.utp.opcode,
		cmd_hist[ptr].cmd.utp.tag,
		cmd_hist[ptr].cmd.utp.hwq_id,
		cmd_hist[ptr].cmd.utp.doorbell,
		cmd_hist[ptr].cmd.utp.intr,
		cmd_hist[ptr].cmd.utp.crypt_en,
		cmd_hist[ptr].cmd.utp.crypt_keyslot,
		cmd_hist[ptr].cmd.utp.lba,
		cmd_hist[ptr].cmd.utp.transfer_len,
		cmd_hist[ptr].duration
		);
}

static void ufs_mtk_dbg_print_dev_event(struct ufs_mtk_dbg *mdbg,
					char **buff, unsigned long *size,
					struct seq_file *m, int ptr)
{
	struct timespec64 dur;
	struct cmd_hist_struct *cmd_hist = mdbg->cmd_hist;

	dur = ns_to_timespec64(cmd_hist[ptr].time);

	SPREAD_PRINTF(buff, size, m,
		"%3d-DEV_CMD(%d),%6llu.%09lu,%5d,%2d,%4u,t=%2d(%1d),op:%u,idn:%u,idx:%u,sel:%u\n",
		ptr,
		cmd_hist[ptr].cpu,
		dur.tv_sec, dur.tv_nsec,
		cmd_hist[ptr].pid,
		cmd_hist[ptr].event,
		cmd_hist[ptr].cmd.dev.type,
		cmd_hist[ptr].cmd.dev.tag,
		cmd_hist[ptr].cmd.dev.hwq_id,
		cmd_hist[ptr].cmd.dev.opcode,
		cmd_hist[ptr].cmd.dev.idn,
		cmd_hist[ptr].cmd.dev.index,
		cmd_hist[ptr].cmd.dev.selector
		);
}

static void ufs_mtk_dbg_print_tm_event(struct ufs_mtk_dbg *mdbg,
					char **buff, unsigned long *size,
					struct seq_file *m, int ptr)
{
	struct timespec64 dur;
	struct cmd_hist_struct *cmd_hist = mdbg->cmd_hist;

	dur = ns_to_timespec64(cmd_hist[ptr].time);
	if (cmd_hist[ptr].cmd.utp.lba == 0xFFFFFFFFFFFFFFFF)
		cmd_hist[ptr].cmd.utp.lba = 0;
	SPREAD_PRINTF(buff, size, m,
		"%3d-TAS_MAN(%d),%6llu.%09lu,%5d,%2d,0x%2x,lun=%d,tag=%d,task_tag=%d\n",
		ptr,
		cmd_hist[ptr].cpu,
		dur.tv_sec, dur.tv_nsec,
		cmd_hist[ptr].pid,
		cmd_hist[ptr].event,
		cmd_hist[ptr].cmd.tm.tm_func,
		cmd_hist[ptr].cmd.tm.lun,
		cmd_hist[ptr].cmd.tm.tag,
		cmd_hist[ptr].cmd.tm.task_tag
		);
}

static void ufs_mtk_dbg_print_cmd_hist(struct ufs_hba *hba,
				char **buff, unsigned long *size,
				u32 latest_cnt, struct seq_file *m, bool omit)
{
	int ptr;
	int cnt;
	unsigned long flags;
	struct cmd_hist_struct *cmd_hist;
	struct ufs_mtk_dbg *mdbg = ufshcd_to_dbg(hba);

	if (IS_ERR_OR_NULL(mdbg))
		return;

	if (!mdbg->cmd_hist_initialized)
		return;

	spin_lock_irqsave(&mdbg->cmd_hist_lock, flags);

	cmd_hist = mdbg->cmd_hist;
	if (!cmd_hist) {
		spin_unlock_irqrestore(&mdbg->cmd_hist_lock, flags);
		return;
	}

	if (omit)
		cnt = min_t(u32, mdbg->cmd_hist_cnt, MAX_CMD_HIST_ENTRY_CNT);
	else
		cnt = MAX_CMD_HIST_ENTRY_CNT;

	if (latest_cnt)
		cnt = min_t(u32, latest_cnt, cnt);

	ptr = mdbg->cmd_hist_ptr;

	SPREAD_PRINTF(buff, size, m,
		      "UFS CMD History: Latest %d of total %d entries, ptr=%d\n",
		      latest_cnt, cnt, ptr);

	while (cnt) {
		if (cmd_hist[ptr].event < CMD_DEV_SEND)
			ufs_mtk_dbg_print_utp_event(mdbg, buff, size, m, ptr);
		else if (cmd_hist[ptr].event < CMD_TM_SEND)
			ufs_mtk_dbg_print_dev_event(mdbg, buff, size, m, ptr);
		else if (cmd_hist[ptr].event < CMD_UIC_SEND)
			ufs_mtk_dbg_print_tm_event(mdbg, buff, size, m, ptr);
		else if (cmd_hist[ptr].event < CMD_REG_TOGGLE)
			ufs_mtk_dbg_print_uic_event(mdbg, buff, size, m, ptr);
		else if (cmd_hist[ptr].event == CMD_CLK_GATING)
			ufs_mtk_dbg_print_clk_gating_event(mdbg, buff, size, m, ptr);
		else if (cmd_hist[ptr].event == CMD_CLK_SCALING)
			ufs_mtk_dbg_print_clk_scaling_event(mdbg, buff, size, m, ptr);
		else if (cmd_hist[ptr].event == CMD_PM)
			ufs_mtk_dbg_print_pm_event(mdbg, buff, size, m, ptr);
		else if (cmd_hist[ptr].event == CMD_ABORTING)
			ufs_mtk_dbg_print_utp_event(mdbg, buff, size, m, ptr);
		else if (cmd_hist[ptr].event == CMD_DEVICE_RESET)
			ufs_mtk_dbg_print_device_reset_event(mdbg, buff, size,
							     m, ptr);
		cnt--;
		ptr--;
		if (ptr < 0)
			ptr = MAX_CMD_HIST_ENTRY_CNT - 1;
	}
	if (omit)
		mdbg->cmd_hist_cnt = 1;

	spin_unlock_irqrestore(&mdbg->cmd_hist_lock, flags);

}

void ufs_mtk_dbg_dump(struct ufs_hba *hba, u32 latest_cnt)
{
	ufs_mtk_dbg_print_info(hba, NULL, NULL, NULL);

	ufs_mtk_dbg_print_cmd_hist(hba, NULL, NULL, latest_cnt, NULL, true);

	ufs_mtk_dbg_probe_dump(hba, NULL, NULL, NULL);
}
EXPORT_SYMBOL_GPL(ufs_mtk_dbg_dump);

#if IS_ENABLED(CONFIG_MTK_AEE_IPANIC)
static void ufs_mtk_dbg_get_aee_buffer(unsigned long *vaddr, unsigned long *size)
{
	unsigned long free_size = UFS_AEE_BUFFER_SIZE;
	char *buff;
	struct ufs_hba *hba = ufshba[0];
	struct ufs_mtk_dbg *mdbg = ufshcd_to_dbg(hba);

	if (!mdbg->cmd_hist) {
		pr_info("failed to dump UFS: null cmd history buffer");
		return;
	}

	if (!mdbg->ufs_aee_buffer) {
		pr_info("failed to dump UFS: null AEE buffer");
		return;
	}

	buff = mdbg->ufs_aee_buffer;
	ufs_mtk_dbg_print_info(hba, &buff, &free_size, NULL);
	ufs_mtk_dbg_print_cmd_hist(hba, &buff, &free_size,
				   MAX_CMD_HIST_ENTRY_CNT, NULL, false);
	ufs_mtk_dbg_probe_dump(hba, &buff, &free_size, NULL);

	/* return start location */
	*vaddr = (unsigned long) mdbg->ufs_aee_buffer;
	*size = UFS_AEE_BUFFER_SIZE - free_size;

	ufs_mtk_dbg_cmd_hist_enable(mdbg);
}

static void ufs_mtk_dbg_get_aee_buffer1(unsigned long *vaddr, unsigned long *size)
{
	unsigned long free_size = UFS_AEE_BUFFER_SIZE;
	char *buff;
	struct ufs_hba *hba = ufshba[1];
	struct ufs_mtk_dbg *mdbg = ufshcd_to_dbg(hba);

	if (!mdbg->cmd_hist) {
		pr_info("failed to dump UFS: null cmd history buffer");
		return;
	}

	if (!mdbg->ufs_aee_buffer) {
		pr_info("failed to dump UFS: null AEE buffer");
		return;
	}

	buff = mdbg->ufs_aee_buffer;
	ufs_mtk_dbg_print_info(hba, &buff, &free_size, NULL);
	ufs_mtk_dbg_print_cmd_hist(hba, &buff, &free_size,
				   MAX_CMD_HIST_ENTRY_CNT, NULL, false);

	/* return start location */
	*vaddr = (unsigned long) mdbg->ufs_aee_buffer;
	*size = UFS_AEE_BUFFER_SIZE - free_size;

	ufs_mtk_dbg_cmd_hist_enable(mdbg);
}
#endif

#ifndef USER_BUILD_KERNEL
#define PROC_PERM		0660
#else
#define PROC_PERM		0440
#endif

static ssize_t ufs_debug_proc_write(struct file *file, const char *buf,
				 size_t count, loff_t *data)
{
	unsigned long op = UFSDBG_UNKNOWN;
	struct ufs_hba *hba = pde_data(file_inode(file));
	struct ufs_mtk_dbg *mdbg;
	char cmd_buf[16];
	u16 rnd;

	mdbg = ufshcd_to_dbg(hba);

	if (count == 0 || count > 15)
		return -EINVAL;

	if (copy_from_user(cmd_buf, buf, count))
		return -EINVAL;

	cmd_buf[count] = '\0';
	if (kstrtoul(cmd_buf, 16, &op))
		return -EINVAL;

	if (op == UFSDBG_CMD_LIST_DUMP) {
		dev_info(hba->dev, "debug info and cmd history dump\n");
		ufs_mtk_dbg_dump(hba, MAX_CMD_HIST_ENTRY_CNT);
	} else if (op == UFSDBG_CMD_LIST_ENABLE) {
		ufs_mtk_dbg_cmd_hist_enable(mdbg);
		dev_info(hba->dev, "cmd history on\n");
	} else if (op == UFSDBG_CMD_LIST_DISABLE) {
		ufs_mtk_dbg_cmd_hist_disable(mdbg);
		dev_info(hba->dev, "cmd history off\n");
	} else if (op == UFSDBG_MPHY_DUMP) {
		dev_info(hba->dev, "ufs mphy reg debug dump\n");
		ufs_mtk_dbg_phy_trace(hba, UFS_MPHY_DUMP);
		ufs_mtk_dbg_phy_dump(hba);
	} else if (op == UFSDBG_UIC_ERR_INJECT) {
		pm_runtime_get_sync(&hba->ufs_device_wlun->sdev_gendev);
		ufshcd_hold(hba);
		get_random_bytes(&rnd, sizeof(rnd));
		dev_info(hba->dev, "Inject UIC error %d, val=%d\n", rnd % (UFS_EVT_FATAL_ERR + 1), rnd);
		ufshcd_update_evt_hist(hba, rnd %(UFS_EVT_FATAL_ERR + 1) , rnd);
		ufshcd_release(hba);
		pm_runtime_put(&hba->ufs_device_wlun->sdev_gendev);
	}

	return count;
}

static int ufs_debug_proc_show(struct seq_file *m, void *v)
{
	struct ufs_hba *hba = m->private;

	ufs_mtk_dbg_print_info(hba, NULL, NULL, m);

	ufs_mtk_dbg_print_cmd_hist(hba, NULL, NULL, MAX_CMD_HIST_ENTRY_CNT,
				   m, false);

	ufs_mtk_dbg_probe_dump(hba, NULL, NULL, m);

	return 0;
}

static int ufs_debug_proc_open(struct inode *inode, struct file *file)
{
	return single_open_size(file, ufs_debug_proc_show,
				inode->i_private, SZ_512K);
}

static const struct proc_ops ufs_debug_proc_fops = {
	.proc_open = ufs_debug_proc_open,
	.proc_write = ufs_debug_proc_write,
	.proc_read = seq_read,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
};

static int ufs_mtk_dbg_init_procfs(struct ufs_hba *hba)
{
	struct proc_dir_entry *prEntry = NULL;
	kuid_t uid;
	kgid_t gid;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	uid = make_kuid(&init_user_ns, 0);
	gid = make_kgid(&init_user_ns, 1001);

	/* Create "ufs_debug" node */
	if (host->host_id == 0) {
		prEntry = proc_create_data("ufs_debug", PROC_PERM, NULL,
			      &ufs_debug_proc_fops, hba);
	} else if (host->host_id == 1) {
		prEntry = proc_create_data("ufs1_debug", PROC_PERM, NULL,
			      &ufs_debug_proc_fops, hba);
	}

	if (prEntry)
		proc_set_user(prEntry, uid, gid);
	else
		pr_info("%s: failed to create ufs_debugn", __func__);

	return 0;
}

int ufs_mtk_dbg_tp_register(struct ufs_hba *hba)
{
	int i;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	if (host->host_id == 1)
		return 0;

	FOR_EACH_INTEREST(i) {
		if (interests[i].tp == NULL) {
			pr_info("Error: %s not found\n",
				interests[i].name);
			return -EINVAL;
		}

		if (interests[i].init)
			continue;

		tracepoint_probe_register(interests[i].tp,
					  interests[i].func,
					  NULL);
		interests[i].init = true;
	}

	return 0;
}
EXPORT_SYMBOL_GPL(ufs_mtk_dbg_tp_register);

void ufs_mtk_dbg_tp_unregister(struct ufs_hba *hba)
{
	int i;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	if (host->host_id == 1)
		return;

	FOR_EACH_INTEREST(i) {
		if (interests[i].init) {
			tracepoint_probe_unregister(interests[i].tp,
						    interests[i].func,
						    NULL);
			interests[i].init = false;
		}
	}

	tracepoint_synchronize_unregister();
}
EXPORT_SYMBOL_GPL(ufs_mtk_dbg_tp_unregister);

int ufs_mtk_dbg_register(struct ufs_hba *hba)
{
	int ret = 0;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct ufs_mtk_dbg *mdbg;
	struct cmd_hist_struct *cmd_hist;

	mdbg = kzalloc(sizeof(struct ufs_mtk_dbg), GFP_NOFS);
	if (IS_ERR_OR_NULL(mdbg)) {
		dev_err(hba->dev, "debug data alloc failed\n");
		ret = -ENOMEM;
		goto out;
	}

	/*
	 * Ignore any failure of AEE buffer allocation to still allow
	 * command history dump in procfs.
	 */
	mdbg->ufs_aee_buffer = kzalloc(UFS_AEE_BUFFER_SIZE, GFP_NOFS);

	cmd_hist = kcalloc(MAX_CMD_HIST_ENTRY_CNT,
			   sizeof(struct cmd_hist_struct),
			   GFP_KERNEL);
	if (!cmd_hist) {
		dev_err(hba->dev, "command history buffer alloc failed\n");
		ret = -ENOMEM;
		kfree(mdbg->ufs_aee_buffer);
		kfree(mdbg);
		goto out;
	}
	mdbg->cmd_hist = cmd_hist;
	mdbg->host = host;
	host->mdbg = mdbg;

	spin_lock_init(&mdbg->cmd_hist_lock);
	spin_lock_init(&mdbg->ber_lock);
	if (host->host_id < HOST_CNT)
		ufshba[host->host_id] = hba;
	mdbg->cmd_hist_initialized = true;
	mdbg->cmd_hist_ptr = MAX_CMD_HIST_ENTRY_CNT - 1;

	/* Install the tracepoints */
	for_each_kernel_tracepoint(lookup_tracepoints, NULL);

	ret = ufs_mtk_dbg_tp_register(hba);
	if (ret) {
		dev_err(hba->dev, "trace point register failed\n");
		ufs_mtk_dbg_tp_unregister(hba);
		kfree(mdbg->cmd_hist);
		kfree(mdbg->ufs_aee_buffer);
		kfree(mdbg);
		goto out;
	}

	/* Create control nodes in procfs */
	ret = ufs_mtk_dbg_init_procfs(hba);

#if IS_ENABLED(CONFIG_MTK_AEE_IPANIC)
	if (host->host_id == 0) {
		mrdump_mini_add_extra_file((unsigned long)mdbg->cmd_hist,
			__pa_nodebug(mdbg->cmd_hist), UFS_AEE_BUFFER_SIZE,
			"UFS_CMD_HIST");
		mrdump_set_extra_dump(AEE_EXTRA_FILE_UFS,
			ufs_mtk_dbg_get_aee_buffer);
	} else if (host->host_id == 1) {
		mrdump_mini_add_extra_file((unsigned long)mdbg->cmd_hist,
			__pa_nodebug(mdbg->cmd_hist), UFS_AEE_BUFFER_SIZE,
			"UFS1_CMD_HIST");
		mrdump_set_extra_dump(AEE_EXTRA_FILE_UFS1,
			ufs_mtk_dbg_get_aee_buffer1);
	}
#endif

	ufs_mtk_dbg_cmd_hist_enable(mdbg);

out:
	return ret;
}
EXPORT_SYMBOL_GPL(ufs_mtk_dbg_register);

static void __exit ufs_mtk_dbg_exit(void)
{
	return;
}

static int __init ufs_mtk_dbg_init(void)
{
	return 0;
}

module_init(ufs_mtk_dbg_init)
module_exit(ufs_mtk_dbg_exit)

MODULE_DESCRIPTION("MediaTek UFS Debugging Facility");
MODULE_AUTHOR("Stanley Chu <stanley.chu@mediatek.com>");
MODULE_LICENSE("GPL v2");
