// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2019 MediaTek Inc.
 * Authors:
 *	Stanley Chu <stanley.chu@mediatek.com>
 *	Peter Wang <peter.wang@mediatek.com>
 */

#include <linux/arm-smccc.h>
#include <linux/bitfield.h>
#include <linux/bvec.h>
#include <linux/clk.h>
#include <linux/cpumask.h>
#include <linux/delay.h>
#include <linux/of_platform.h>
#include <linux/of_address.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/phy/phy.h>
#include <linux/platform_device.h>
#include <linux/printk.h>
#include <linux/regulator/consumer.h>
#include <linux/reset.h>
#include <linux/rpmb.h>
#include <linux/stddef.h>
#include <linux/thermal.h>
#include <linux/tracepoint.h>
#include <scsi/scsi_proto.h>
#include <scsi/scsi_dbg.h>
#include <ufs/ufs_quirks.h>
#include <ufs/ufshcd.h>
#include <ufs/unipro.h>
#include <phy-mtk-ufs.h>

#include "ufshcd-crypto.h"
#include "ufshcd-pltfrm.h"

/* MediaTek UFS facilities */
#include "ufs-mediatek-btag.h"
#include "ufs-mediatek-dbg.h"
#include "ufs-mediatek-eyemon.h"
#include "ufs-mediatek-mbrain.h"
#include "ufs-mediatek-mimic.h"
#include "ufs-mediatek-priv.h"
#include "ufs-mediatek-rpmb.h"
#include "ufs-mediatek-sip.h"
#include "ufs-mediatek-sysfs.h"
#include "ufs-mediatek.h"

/* Power Throttling */
#if IS_ENABLED(CONFIG_MTK_LOW_BATTERY_POWER_THROTTLING)
#include <mtk_low_battery_throttling.h>
#endif

#if IS_ENABLED(CONFIG_MTK_BATTERY_OC_POWER_THROTTLING)
#include <mtk_battery_oc_throttling.h>
#endif

#if IS_ENABLED(CONFIG_SEC_UFS_FEATURE)
#include "ufs-sec-feature.h"
#endif

extern void mt_irq_dump_status(unsigned int irq);
static int ufs_mtk_config_mcq(struct ufs_hba *hba, bool irq);
void _ufs_mtk_clk_scale(struct ufs_hba *hba, bool scale_up);

#define CREATE_TRACE_POINTS
#include "ufs-mediatek-trace.h"
#undef CREATE_TRACE_POINTS

#define MAX_SUPP_MAC 64
#define MCQ_QUEUE_OFFSET(c) ((((c) >> 16) & 0xFF) * 0x200)

static const struct ufs_dev_quirk ufs_mtk_dev_fixups[] = {
	{ .wmanufacturerid = UFS_ANY_VENDOR,
	  .model = UFS_ANY_MODEL,
	  .quirk = UFS_DEVICE_QUIRK_DELAY_BEFORE_LPM },
	{ .wmanufacturerid = UFS_VENDOR_SKHYNIX,
	  .model = "H9HQ21AFAMZDAR",
	  .quirk = UFS_DEVICE_QUIRK_SUPPORT_EXTENDED_FEATURES },
	{}
};

static const struct of_device_id ufs_mtk_of_match[] = {
	{ .compatible = "mediatek,mt8183-ufshci" },
	{ .compatible = "mediatek,mt8195-ufshci" },
	{},
};
MODULE_DEVICE_TABLE(of, ufs_mtk_of_match);

/*
 * Details of UIC Errors
 */
static const char *const ufs_uic_err_str[] = {
	"PHY Adapter Layer",
	"Data Link Layer",
	"Network Link Layer",
	"Transport Link Layer",
	"DME"
};

static const char *const ufs_uic_pa_err_str[] = {
	"PHY error on Lane 0",
	"PHY error on Lane 1",
	"PHY error on Lane 2",
	"PHY error on Lane 3",
	"Generic PHY Adapter Error. This should be the LINERESET indication"
};

static const char *const ufs_uic_dl_err_str[] = {
	"NAC_RECEIVED",
	"TCx_REPLAY_TIMER_EXPIRED",
	"AFCx_REQUEST_TIMER_EXPIRED",
	"FCx_PROTECTION_TIMER_EXPIRED",
	"CRC_ERROR",
	"RX_BUFFER_OVERFLOW",
	"MAX_FRAME_LENGTH_EXCEEDED",
	"WRONG_SEQUENCE_NUMBER",
	"AFC_FRAME_SYNTAX_ERROR",
	"NAC_FRAME_SYNTAX_ERROR",
	"EOF_SYNTAX_ERROR",
	"FRAME_SYNTAX_ERROR",
	"BAD_CTRL_SYMBOL_TYPE",
	"PA_INIT_ERROR",
	"PA_ERROR_IND_RECEIVED",
	"PA_INIT"
};

static bool ufs_mtk_is_boost_crypt_enabled(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	return host->caps & UFS_MTK_CAP_BOOST_CRYPT_ENGINE;
}

static bool ufs_mtk_is_va09_supported(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	return host->caps & UFS_MTK_CAP_VA09_PWR_CTRL;
}

static bool ufs_mtk_is_broken_vcc(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	return host->caps & UFS_MTK_CAP_BROKEN_VCC;
}

static bool ufs_mtk_is_pmc_via_fastauto(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	return host->caps & UFS_MTK_CAP_PMC_VIA_FASTAUTO;
}

static bool ufs_mtk_is_tx_skew_fix(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	return host->caps & UFS_MTK_CAP_TX_SKEW_FIX;
}

static bool ufs_mtk_is_rtff_mtcmos(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	return host->caps & UFS_MTK_CAP_RTFF_MTCMOS;
}

static bool ufs_mtk_is_allow_vccqx_lpm(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	return host->caps & UFS_MTK_CAP_ALLOW_VCCQX_LPM;
}

static bool ufs_mtk_is_clk_scale_ready(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct ufs_mtk_clk *mclk = &host->mclk;

	/*
	 * On MT6995, ufs_noc is used for scaling as ufs_sel may operate at
	 * fixed rate for HS-G4 and HS-G5.
	 */
	if (host->ip_ver == IP_VER_MT6995_A0 ||
	    host->ip_ver == IP_VER_MT6995_B0) {
		return mclk->ufs_noc_clki &&
		       mclk->ufs_noc_max_clki &&
		       mclk->ufs_noc_min_clki;
	} else {
		return mclk->ufs_sel_clki &&
		       mclk->ufs_sel_max_clki &&
		       mclk->ufs_sel_min_clki;
	}
}

static void ufs_mtk_cfg_unipro_cg(struct ufs_hba *hba, bool enable)
{
	u32 tmp;

	if (enable) {
		ufshcd_dme_get(hba,
			       UIC_ARG_MIB(VS_SAVEPOWERCONTROL), &tmp);
		tmp = tmp |
		      (1 << RX_SYMBOL_CLK_GATE_EN) |
		      (1 << SYS_CLK_GATE_EN) |
		      (1 << TX_CLK_GATE_EN);
		ufshcd_dme_set(hba,
			       UIC_ARG_MIB(VS_SAVEPOWERCONTROL), tmp);

		ufshcd_dme_get(hba,
			       UIC_ARG_MIB(VS_DEBUGCLOCKENABLE), &tmp);
		tmp = tmp & ~(1 << TX_SYMBOL_CLK_REQ_FORCE);
		ufshcd_dme_set(hba,
			       UIC_ARG_MIB(VS_DEBUGCLOCKENABLE), tmp);
	} else {
		ufshcd_dme_get(hba,
			       UIC_ARG_MIB(VS_SAVEPOWERCONTROL), &tmp);
		tmp = tmp & ~((1 << RX_SYMBOL_CLK_GATE_EN) |
			      (1 << SYS_CLK_GATE_EN) |
			      (1 << TX_CLK_GATE_EN));
		ufshcd_dme_set(hba,
			       UIC_ARG_MIB(VS_SAVEPOWERCONTROL), tmp);

		ufshcd_dme_get(hba,
			       UIC_ARG_MIB(VS_DEBUGCLOCKENABLE), &tmp);
		tmp = tmp | (1 << TX_SYMBOL_CLK_REQ_FORCE);
		ufshcd_dme_set(hba,
			       UIC_ARG_MIB(VS_DEBUGCLOCKENABLE), tmp);
	}
}

static bool ufs_mtk_crypto_selftest_check(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	bool aes_ok = true;
	u32 val;

	/* MT6995: use debug probe to retrieve crypto selftest result */
	if (host->ip_ver == IP_VER_MT6995_A0 || host->ip_ver == IP_VER_MT6995_B0) {
		/* AES ENC core 0: MSEL_G2 bits[15:12], AES_DEBUG_SEL bits[7:6] */
		ufshcd_rmwl(hba, GENMASK(7, 6), 0, REG_UFS_AES_DEBUG_SEL);
		val = ufs_mtk_dbg_probe_read(hba, BSEL_AES_ENC,
					REG_UFS_DEBUG_MSEL_G2, 15, 12, 7);
		aes_ok = val & BIT(10);
		if (!aes_ok)
			dev_info(hba->dev, "AES selftest failed\n");
	}

	return aes_ok;
}

static void ufs_mtk_crypto_enable(struct ufs_hba *hba)
{
	struct arm_smccc_res res;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	ufs_mtk_crypto_ctrl(host->host_id, res, 1);
	if (res.a0) {
		dev_info(hba->dev, "%s: crypto enable failed, err: %lu\n",
			 __func__, res.a0);
		hba->caps &= ~UFSHCD_CAP_CRYPTO;
	}
}

static void ufs_mtk_host_reset(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct arm_smccc_res res;

#if IS_ENABLED(CONFIG_SEC_UFS_FEATURE)
	/* check device_stuck info before host reset */
	ufs_sec_check_device_stuck();
#endif

	reset_control_assert(host->hci_reset);
	reset_control_assert(host->crypto_reset);
	reset_control_assert(host->unipro_reset);
	reset_control_assert(host->mphy_reset);

	usleep_range(100, 110);

	reset_control_deassert(host->unipro_reset);
	reset_control_deassert(host->crypto_reset);
	reset_control_deassert(host->hci_reset);
	reset_control_deassert(host->mphy_reset);

	/* restore mphy setting aftre mphy reset */
	if (host->mphy_reset)
		ufs_mtk_mphy_ctrl(host->host_id, UFS_MPHY_RESTORE, res);
}

static void ufs_mtk_init_reset_control(struct ufs_hba *hba,
				       struct reset_control **rc,
				       char *str)
{
	*rc = devm_reset_control_get(hba->dev, str);
	if (IS_ERR(*rc)) {
		dev_info(hba->dev, "Failed to get reset control %s: %ld\n",
			 str, PTR_ERR(*rc));
		*rc = NULL;
	}
}

static void ufs_mtk_init_reset(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	ufs_mtk_init_reset_control(hba, &host->hci_reset,
				   "hci_rst");
	ufs_mtk_init_reset_control(hba, &host->unipro_reset,
				   "unipro_rst");
	ufs_mtk_init_reset_control(hba, &host->crypto_reset,
				   "crypto_rst");
	/*
	ufs_mtk_init_reset_control(hba, &host->mphy_reset,
				   "mphy_rst");
	*/
}

static int ufs_mtk_hce_enable_notify(struct ufs_hba *hba,
				     enum ufs_notify_change_status status)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	u32 value;

	if (status == PRE_CHANGE) {
		if (host->unipro_lpm) {
			hba->vps->hba_enable_delay_us = 0;
		} else {
			hba->vps->hba_enable_delay_us = 600;
			ufs_mtk_host_reset(hba);
		}

		if (hba->caps & UFSHCD_CAP_CRYPTO)
			ufs_mtk_crypto_enable(hba);

		if (host->caps & UFS_MTK_CAP_DISABLE_AH8) {
			ufshcd_writel(hba, 0,
				      REG_AUTO_HIBERNATE_IDLE_TIMER);
			hba->capabilities &= ~MASK_AUTO_HIBERN8_SUPPORT;
			hba->ahit = 0;
		}

		/*
		 * Turn on CLK_CG early to bypass abnormal ERR_CHK signal
		 * to prevent host hang issue.
		 * For MT6995 A0/B0, also disable WDP CG to prevent host hang.
		 */
		if (host->ip_ver == IP_VER_MT6995_A0 ||
		    host->ip_ver == IP_VER_MT6995_B0) {
			ufshcd_rmwl(hba, CLOCK_AXI_EN | CLOCK_WDP_EN,
				    CLOCK_AXI_EN | CLOCK_WDP_EN,
				    REG_UFS_XOUFS_CTRL);
		} else {
			ufshcd_rmwl(hba, CLOCK_AXI_EN, CLOCK_AXI_EN,
				    REG_UFS_XOUFS_CTRL);
		}

#if IS_ENABLED(CONFIG_MTK_UFS_DEBUG_BUILD)
		/* Turn on H8 monitor */
		ufshcd_rmwl(hba, MON_EN, MON_EN, REG_UFS_MMIO_OPT_CTRL_0);
#endif

		if (host->legacy_ip_ver)
			return 0;

		/* DDR_EN setting */
		if (host->ip_ver >= IP_VER_MT6989) {
			ufshcd_rmwl(hba, UFS_MASK(0x7FFF, 8),
				0x453000, REG_UFS_MMIO_OPT_CTRL_0);
		}

		/* Enable multi-rtt */
		if (host->ip_ver >= IP_VER_MT6991_A0) {
			ufshcd_rmwl(hba, MRTT_EN, MRTT_EN,
				    REG_UFS_MMIO_OPT_CTRL_0);
		}

		/* Enable random performance improvement */
		if (host->ip_ver >= IP_VER_MT6991_A0 &&
		    host->ip_ver < IP_VER_MT6995_A0) {
			ufshcd_rmwl(hba, RDN_PFM_IMPV_DIS, 0,
				    REG_UFS_MMIO_OPT_CTRL_0);
		}

		/* Enable data coherence */
		if (host->ip_ver == IP_VER_MT6993)
			ufshcd_rmwl(hba, 0x1, 0x1, REG_UFS_MMIO_RSV_CTRL);
	} else if (status == POST_CHANGE) {
		if (host->ip_ver == IP_VER_MT6993) {
			value = ufshcd_readl(hba, REG_UFS_MMIO_RSV_CTRL);
			if ((value & 0x2) == 0)
				dev_err(hba->dev, "missing ack of hw coh request.\n");
		}
	}

	return 0;
}

static int ufs_mtk_bind_mphy(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct device *dev = hba->dev;
	struct device_node *np = dev->of_node;
	int err = 0;

	host->mphy = devm_of_phy_get_by_index(dev, np, 0);

	if (host->mphy == ERR_PTR(-EPROBE_DEFER)) {
		/*
		 * UFS driver might be probed before the phy driver does.
		 * In that case we would like to return EPROBE_DEFER code.
		 */
		err = -EPROBE_DEFER;
		dev_info(dev,
			 "%s: required phy hasn't probed yet. err = %d\n",
			__func__, err);
	} else if (IS_ERR(host->mphy)) {
		err = PTR_ERR(host->mphy);
		if (err != -ENODEV) {
			dev_info(dev, "%s: PHY get failed %d\n", __func__,
				 err);
		}
	}

	if (err)
		host->mphy = NULL;
	/*
	 * Allow unbound mphy because not every platform needs specific
	 * mphy control.
	 */
	if (err == -ENODEV)
		err = 0;

	return err;
}

static int ufs_mtk_setup_ref_clk(struct ufs_hba *hba, bool on)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct arm_smccc_res res;
	ktime_t timeout, time_checked;
	u32 value;

	if (host->ref_clk_enabled == on)
		return 0;

	ufs_mtk_ref_clk_notify(host->host_id, on, PRE_CHANGE, res);

	if (on) {
		ufshcd_writel(hba, REFCLK_REQUEST, REG_UFS_REFCLK_CTRL);
	} else {
		ufshcd_delay_us(host->ref_clk_gating_wait_us, 10);
		ufshcd_writel(hba, REFCLK_RELEASE, REG_UFS_REFCLK_CTRL);
	}

	/* Wait for ack */
	timeout = ktime_add_us(ktime_get(), REFCLK_REQ_TIMEOUT_US);
	do {
		time_checked = ktime_get();
		value = ufshcd_readl(hba, REG_UFS_REFCLK_CTRL);

		/* Wait until ack bit equals to req bit */
		if (((value & REFCLK_ACK) >> 1) == (value & REFCLK_REQUEST))
			goto out;

		usleep_range(100, 200);
	} while (ktime_before(time_checked, timeout));

	dev_err(hba->dev, "missing ack of refclk req, reg: 0x%x\n", value);

	/*
	 * If clock on timeout, assume clock is off, notify tfa do clock
	 * off setting.(keep DIFN disable, release resource)
	 * If clock off timeout, assume clock will off finally,
	 * set ref_clk_enabled directly.(keep DIFN disable, keep resource)
	 */
	if (on)
		ufs_mtk_ref_clk_notify(host->host_id, false, POST_CHANGE, res);
	else
		host->ref_clk_enabled = false;

	return -ETIMEDOUT;

out:
	host->ref_clk_enabled = on;
	if (on)
		ufshcd_delay_us(host->ref_clk_ungating_wait_us, 10);

	ufs_mtk_ref_clk_notify(host->host_id, on, POST_CHANGE, res);

	return 0;
}

static void ufs_mtk_setup_ref_clk_wait_us(struct ufs_hba *hba,
					  u16 gating_us)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	if (hba->dev_info.clk_gating_wait_us) {
		host->ref_clk_gating_wait_us =
			hba->dev_info.clk_gating_wait_us;
	} else {
		host->ref_clk_gating_wait_us = gating_us;
	}

	host->ref_clk_ungating_wait_us = REFCLK_DEFAULT_WAIT_US;
}

static void ufs_mtk_dbg_sel(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	if (!host->legacy_ip_ver && host->ip_ver >= IP_VER_MT6983) {
		ufshcd_writel(hba, 0x820820, REG_UFS_DEBUG_SEL);
		ufshcd_writel(hba, 0x0, REG_UFS_DEBUG_SEL_B0);
		ufshcd_writel(hba, 0x55555555, REG_UFS_DEBUG_SEL_B1);
		ufshcd_writel(hba, 0xaaaaaaaa, REG_UFS_DEBUG_SEL_B2);
		ufshcd_writel(hba, 0xffffffff, REG_UFS_DEBUG_SEL_B3);
	} else {
		ufshcd_writel(hba, 0x20, REG_UFS_DEBUG_SEL);
	}
}

static int ufs_mtk_wait_idle_state(struct ufs_hba *hba,
			    unsigned long retry_ms)
{
	u64 timeout, time_checked;
	u32 val, sm;
	bool wait_idle;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	/* cannot use plain ktime_get() in suspend */
	timeout = ktime_get_mono_fast_ns() + retry_ms * 1000000UL;

	/* wait a specific time after check base */
	udelay(10);
	wait_idle = false;

	do {
		time_checked = ktime_get_mono_fast_ns();
		if (host->legacy_ip_ver || host->ip_ver < IP_VER_MT6899) {
			ufs_mtk_dbg_sel(hba);
			val = ufshcd_readl(hba, REG_UFS_PROBE);
		} else {
			val = ufshcd_readl(hba, REG_UFS_UFS_MMIO_OTSD_CTRL);
			val = val >> 16;
		}

		sm = val & 0x1f;

		/*
		 * if state is in H8 enter and H8 enter confirm
		 * wait until return to idle state.
		 */
		if ((sm >= VS_HIB_ENTER) && (sm <= VS_HIB_EXIT)) {
			wait_idle = true;
			udelay(50);
			continue;
		} else if (!wait_idle)
			break;

		if (wait_idle && (sm == VS_HCE_BASE))
			break;
	} while (time_checked < timeout);

	if (wait_idle && sm != VS_HCE_BASE) {
		dev_info(hba->dev, "wait idle tmo: 0x%x\n", val);
		return -ETIMEDOUT;
	}

	return 0;
}

static int ufs_mtk_wait_link_state(struct ufs_hba *hba, u32 state,
				   unsigned long max_wait_ms)
{
	ktime_t timeout, time_checked;
	u32 val;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	timeout = ktime_add_ms(ktime_get(), max_wait_ms);
	do {
		time_checked = ktime_get();

		if (host->legacy_ip_ver || host->ip_ver < IP_VER_MT6899) {
			ufs_mtk_dbg_sel(hba);
			val = ufshcd_readl(hba, REG_UFS_PROBE);
			val = val >> 28;
		} else {
			val = ufshcd_readl(hba, REG_UFS_UFS_MMIO_OTSD_CTRL);
			val = val >> 24;
		}

		if (val == state)
			return 0;

		/* Sleep for max. 200us */
		usleep_range(100, 200);
	} while (ktime_before(time_checked, timeout));

	return -ETIMEDOUT;
}

static int ufs_mtk_mphy_power_on(struct ufs_hba *hba, bool on)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct phy *mphy = host->mphy;
	struct arm_smccc_res res;
	int ret = 0;

	if (!mphy || !(on ^ host->mphy_powered_on))
		return 0;

	if (on) {
		if (ufs_mtk_is_va09_supported(hba)) {
			ret = regulator_enable(host->reg_va09);
			if (ret < 0)
				goto out;
			/* wait 200 us to stablize VA09 */
			usleep_range(200, 210);
			ufs_mtk_va09_pwr_ctrl(host->host_id , res, 1);
		}
		phy_power_on(mphy);
	} else {
		phy_power_off(mphy);
		if (ufs_mtk_is_va09_supported(hba)) {
			ufs_mtk_va09_pwr_ctrl(host->host_id , res, 0);
			ret = regulator_disable(host->reg_va09);
		}
	}
out:
	if (ret) {
		dev_info(hba->dev,
			 "failed to %s va09: %d\n",
			 on ? "enable" : "disable",
			 ret);
	} else {
		host->mphy_powered_on = on;
	}

	return ret;
}

static int ufs_mtk_get_host_clk(struct device *dev, const char *name,
				struct clk **clk_out)
{
	struct clk *clk;
	int err = 0;

	clk = devm_clk_get(dev, name);
	if (IS_ERR(clk))
		err = PTR_ERR(clk);
	else
		*clk_out = clk;

	return err;
}

static void ufs_mtk_boost_crypt(struct ufs_hba *hba, bool boost)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct ufs_mtk_crypt_cfg *cfg;
	struct regulator *reg;
	int volt, ret;

	if (!ufs_mtk_is_boost_crypt_enabled(hba))
		return;

	cfg = host->crypt;
	volt = cfg->vcore_volt;
	reg = cfg->reg_vcore;

	ret = clk_prepare_enable(cfg->clk_crypt_mux);
	if (ret) {
		dev_info(hba->dev, "clk_prepare_enable(): %d\n",
			 ret);
		return;
	}

	if (boost) {
		ret = regulator_set_voltage(reg, volt, INT_MAX);
		if (ret) {
			dev_info(hba->dev,
				 "failed to set vcore to %d\n", volt);
			goto out;
		}

		ret = clk_set_parent(cfg->clk_crypt_mux,
				     cfg->clk_crypt_perf);
		if (ret) {
			dev_info(hba->dev,
				 "failed to set clk_crypt_perf\n");
			regulator_set_voltage(reg, 0, INT_MAX);
			goto out;
		}
	} else {
		ret = clk_set_parent(cfg->clk_crypt_mux,
				     cfg->clk_crypt_lp);
		if (ret) {
			dev_info(hba->dev,
				 "failed to set clk_crypt_lp\n");
			goto out;
		}

		ret = regulator_set_voltage(reg, 0, INT_MAX);
		if (ret) {
			dev_info(hba->dev,
				 "failed to set vcore to MIN\n");
		}
	}
out:
	clk_disable_unprepare(cfg->clk_crypt_mux);
}

static int ufs_mtk_init_host_clk(struct ufs_hba *hba, const char *name,
				 struct clk **clk)
{
	int ret;

	ret = ufs_mtk_get_host_clk(hba->dev, name, clk);
	if (ret) {
		dev_info(hba->dev, "%s: failed to get %s: %d", __func__,
			 name, ret);
	}

	return ret;
}

static void ufs_mtk_init_boost_crypt(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct ufs_mtk_crypt_cfg *cfg;
	struct device *dev = hba->dev;
	struct regulator *reg;
	u32 volt;

	host->crypt = devm_kzalloc(dev, sizeof(*(host->crypt)),
				   GFP_KERNEL);
	if (!host->crypt)
		goto disable_caps;

	reg = devm_regulator_get_optional(dev, "dvfsrc-vcore");
	if (IS_ERR(reg)) {
		dev_info(dev, "failed to get dvfsrc-vcore: %ld",
			 PTR_ERR(reg));
		goto disable_caps;
	}

	if (of_property_read_u32(dev->of_node, "boost-crypt-vcore-min",
				 &volt)) {
		dev_info(dev, "failed to get boost-crypt-vcore-min");
		goto disable_caps;
	}

	cfg = host->crypt;
	if (ufs_mtk_init_host_clk(hba, "crypt_mux",
				  &cfg->clk_crypt_mux))
		goto disable_caps;

	if (ufs_mtk_init_host_clk(hba, "crypt_lp",
				  &cfg->clk_crypt_lp))
		goto disable_caps;

	if (ufs_mtk_init_host_clk(hba, "crypt_perf",
				  &cfg->clk_crypt_perf))
		goto disable_caps;

	cfg->reg_vcore = reg;
	cfg->vcore_volt = volt;
	host->caps |= UFS_MTK_CAP_BOOST_CRYPT_ENGINE;

disable_caps:
	return;
}

static void ufs_mtk_init_va09_pwr_ctrl(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	host->reg_va09 = devm_regulator_get(hba->dev, "va09");
	if (IS_ERR(host->reg_va09))
		dev_info(hba->dev, "failed to get va09");
	else
		host->caps |= UFS_MTK_CAP_VA09_PWR_CTRL;
}

static void ufs_mtk_init_host_caps(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct device_node *np = hba->dev->of_node;
	struct device_node *np_fuzz_tfa = NULL;

	if (of_property_read_bool(np, "mediatek,ufs-boost-crypt"))
		ufs_mtk_init_boost_crypt(hba);

	if (of_property_read_bool(np, "mediatek,ufs-support-va09"))
		ufs_mtk_init_va09_pwr_ctrl(hba);

	if (of_property_read_bool(np, "mediatek,ufs-disable-ah8"))
		host->caps |= UFS_MTK_CAP_DISABLE_AH8;

	if (of_property_read_bool(np, "mediatek,ufs-broken-vcc"))
		host->caps |= UFS_MTK_CAP_BROKEN_VCC;

	if (of_property_read_bool(np, "mediatek,ufs-pmc-via-fastauto"))
		host->caps |= UFS_MTK_CAP_PMC_VIA_FASTAUTO;

	if (of_property_read_bool(np, "mediatek,ufs-tx-skew-fix"))
		host->caps |= UFS_MTK_CAP_TX_SKEW_FIX;

	if (of_property_read_bool(np, "mediatek,ufs-disable-mcq"))
		host->caps |= UFS_MTK_CAP_DISABLE_MCQ;

	if (of_property_read_bool(np, "mediatek,ufs-rtff-mtcmos")) {
		np_fuzz_tfa = of_find_node_by_name(NULL, "atf-logger");
		if (!np_fuzz_tfa ||
		    !of_property_read_bool(np_fuzz_tfa, "mediatek,afl-fuzzer-enabled"))
			host->caps |= UFS_MTK_CAP_RTFF_MTCMOS;
	}

	if (of_property_read_bool(np, "mediatek,ufs-broken-rtc"))
		host->caps |= UFS_MTK_CAP_MCQ_BROKEN_RTC;

#if IS_ENABLED(CONFIG_MTK_UFS_DEBUG_BUILD)
	if (of_property_read_bool(np, "mediatek,ufs-mphy-debug"))
		host->caps |= UFS_MTK_CAP_MPHY_DUMP;
#endif

	dev_info(hba->dev, "caps: 0x%x", host->caps);
}

static void ufs_mtk_scale_perf(struct ufs_hba *hba, bool scale_up)
{
	ufs_mtk_boost_crypt(hba, scale_up);
}

static void ufs_mtk_pwr_ctrl(struct ufs_hba *hba, bool on)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	if (on) {
		phy_power_on(host->mphy);
		ufs_mtk_setup_ref_clk(hba, on);
		if (!ufshcd_is_clkscaling_supported(hba))
			ufs_mtk_scale_perf(hba, on);
	} else {
		if (!ufshcd_is_clkscaling_supported(hba))
			ufs_mtk_scale_perf(hba, on);
		ufs_mtk_setup_ref_clk(hba, on);
		phy_power_off(host->mphy);
	}
}

static void ufs_mtk_mcq_disable_irq(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	u32 irq, i;

	if (!hba->mcq_enabled)
		return;

	if (host->mcq_nr_intr == 0)
		return;

	for (i = 0; i < host->mcq_nr_intr; i++) {
		irq = host->mcq_intr_info[i].irq;
		disable_irq(irq);
	}
	host->is_mcq_intr_enabled = false;
}

static void ufs_mtk_mcq_enable_irq(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	u32 irq, i;

	if (!hba->mcq_enabled)
		return;

	if (host->mcq_nr_intr == 0)
		return;

	if (host->is_mcq_intr_enabled == true)
		return;

	for (i = 0; i < host->mcq_nr_intr; i++) {
		irq = host->mcq_intr_info[i].irq;
		enable_irq(irq);
	}
	host->is_mcq_intr_enabled = true;
}

/**
 * ufs_mtk_setup_clocks - enables/disable clocks
 * @hba: host controller instance
 * @on: If true, enable clocks else disable them.
 * @status: PRE_CHANGE or POST_CHANGE notify
 *
 * Return: 0 on success, non-zero on failure.
 */
static int ufs_mtk_setup_clocks(struct ufs_hba *hba, bool on,
				enum ufs_notify_change_status status)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	bool clk_pwr_off = false;
	int ret = 0;
	u32 value;

	/*
	 * In case ufs_mtk_init() is not yet done, simply ignore.
	 * This ufs_mtk_setup_clocks() shall be called from
	 * ufs_mtk_init() after init is done.
	 */
	if (!host)
		return 0;

	if (!on && status == PRE_CHANGE) {
		/* Release data coherence req */
		if (host->ip_ver == IP_VER_MT6993)
			ufshcd_rmwl(hba, 0x1, 0x0, REG_UFS_MMIO_RSV_CTRL);

		if (ufshcd_is_link_off(hba)) {
			clk_pwr_off = true;
		} else if (ufshcd_is_link_hibern8(hba) ||
			 (!ufshcd_can_hibern8_during_gating(hba) &&
			 ufshcd_is_auto_hibern8_enabled(hba))) {
			/*
			 * Gate ref-clk and poweroff mphy if link state is in
			 * OFF or Hibern8 by either Auto-Hibern8 or
			 * ufshcd_link_state_transition().
			 */
			ret = ufs_mtk_wait_link_state(hba,
						      VS_LINK_HIBERN8,
						      15);
			if (!ret)
				clk_pwr_off = true;
		}

		if (clk_pwr_off) {
			cancel_delayed_work_sync(&host->ber_work);
			ufs_mtk_pwr_ctrl(hba, false);
		} else {
			dev_warn(hba->dev, "Clock is not turned off, hba->ahit = 0x%x, AHIT = 0x%x\n",
				hba->ahit,
				ufshcd_readl(hba,
					REG_AUTO_HIBERNATE_IDLE_TIMER));
		}

		if (host->ip_ver == IP_VER_MT6993) {
			value = ufshcd_readl(hba, REG_UFS_MMIO_RSV_CTRL);
			if (value & 0x2)
				dev_err(hba->dev, "missing ack of hw coh release.\n");
		}
		ufs_mtk_mcq_disable_irq(hba);
	} else if (on && status == POST_CHANGE) {
		/* Enable data coherence */
		if (host->ip_ver == IP_VER_MT6993)
			ufshcd_rmwl(hba, 0x1, 0x1, REG_UFS_MMIO_RSV_CTRL);

		ufs_mtk_pwr_ctrl(hba, true);

		if (hba->pwr_info.gear_tx >= UFS_HS_G6 ||
		    hba->pwr_info.gear_rx >= UFS_HS_G6)
			schedule_delayed_work(&host->ber_work,
					      msecs_to_jiffies(10000));

		if (host->ip_ver == IP_VER_MT6993) {
			value = ufshcd_readl(hba, REG_UFS_MMIO_RSV_CTRL);
			if ((value & 0x2) == 0)
				dev_err(hba->dev, "missing ack of hw coh request.\n");
		}
		ufs_mtk_mcq_enable_irq(hba);
	}

	return ret;
}

static u32 ufs_mtk_mcq_get_irq(struct ufs_hba *hba, unsigned int cpu)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct blk_mq_tag_set *tag_set = &hba->host->tag_set;
	struct blk_mq_queue_map	*map = &tag_set->map[HCTX_TYPE_DEFAULT];
	unsigned int nr = map->nr_queues;
	unsigned int q_index;

	q_index = map->mq_map[cpu];
	if (q_index >= nr) {
		dev_err(hba->dev, "hwq index %d exceed %d\n",
			q_index, nr);
		return MTK_MCQ_INVALID_IRQ;
	}

	return host->mcq_intr_info[q_index].irq;
}

static void ufs_mtk_mcq_set_irq_affinity(struct ufs_hba *hba, unsigned int cpu)
{
	unsigned int irq, _cpu;
	int ret;

	irq = ufs_mtk_mcq_get_irq(hba, cpu);
	if (irq == MTK_MCQ_INVALID_IRQ) {
		dev_err(hba->dev, "invalid irq. unable to bind irq to cpu%d", cpu);
		return;
	}

	_cpu = ufs_mtk_get_mcq_irq_cpu(hba, cpu);
	ret = irq_set_affinity(irq, cpumask_of(_cpu));
	if (ret) {
		dev_err(hba->dev, "set irq %d affinity to CPU %d failed\n",
			irq, _cpu);
		return;
	}
	dev_info(hba->dev, "set irq %d affinity to CPU: %d\n", irq, _cpu);
}

struct tracepoints_table {
	const char *name;
	void *func;
	struct tracepoint *tp;
	bool init;
	unsigned int vend;
};

static void ufs_mtk_trace_vh_send_command(void *data, struct ufs_hba *hba, struct ufshcd_lrb *lrbp)
{
	if (!lrbp->cmd)
		return;

	ufs_mtk_btag_send_command(hba, lrbp);
}

static void ufs_mtk_trace_vh_compl_command(void *data, struct ufs_hba *hba, struct ufshcd_lrb *lrbp)
{
	struct scsi_cmnd *cmd = lrbp->cmd;

	if (!cmd)
		return;

#if IS_ENABLED(CONFIG_MTK_RPMB)
	ufs_rpmb_vh_compl_command(hba, lrbp);
#endif

	ufs_mtk_btag_compl_command(hba, lrbp);
}

static void ufs_mtk_trace_vh_check_int_errors(void *data, struct ufs_hba *hba, bool queue_eh_work)
{
	/* Disable UIC Error intr since eh work is scheduled */
	if (queue_eh_work && hba->uic_error &&
	   (hba->uic_error != UFSM_UIC_PA_GENERIC_ERROR) &&
	   !((hba->dev_quirks & UFS_DEVICE_QUIRK_RECOVERY_FROM_DL_NAC_ERRORS) &&
	    (hba->uic_error & UFSM_UIC_DL_NAC_RECEIVED_ERROR)))
		ufsm_disable_intr(hba, UIC_ERROR);
}

static void ufs_mtk_trace_ufshcd_init(void *data, struct ufs_hba *hba, int err,
				      s64 usecs, int dev_state, int link_state)
{
	unsigned int cpu;

	if (hba->mcq_enabled) {
		/* Iterate all cpus to set affinity for mcq irqs */
		for (cpu = 0; cpu < nr_cpu_ids; cpu++)
			ufs_mtk_mcq_set_irq_affinity(hba, cpu);

		/* Use none scheduler for mcq */
		hba->host->tag_set.flags |= BLK_MQ_F_NO_SCHED_BY_DEFAULT;
	}
}

static struct tracepoints_table interests[] = {
	{
		.name = "android_vh_ufs_send_command",
		.func = ufs_mtk_trace_vh_send_command
	},
	{
		.name = "android_vh_ufs_compl_command",
		.func = ufs_mtk_trace_vh_compl_command
	},
	{
		.name = "android_vh_ufs_check_int_errors",
		.func = ufs_mtk_trace_vh_check_int_errors
	},
	{
		.name = "ufshcd_init",
		.func = ufs_mtk_trace_ufshcd_init
	},
};

#define FOR_EACH_INTEREST(i) \
	for (i = 0; i < sizeof(interests) / sizeof(struct tracepoints_table); \
	i++)

static void ufs_mtk_lookup_tracepoints(struct tracepoint *tp,
				       void *ignore)
{
	int i;

	FOR_EACH_INTEREST(i) {
		if (strcmp(interests[i].name, tp->name) == 0)
			interests[i].tp = tp;
	}
}

static void ufs_mtk_uninstall_tracepoints(struct ufs_hba *hba)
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
		}
	}
}

static int ufs_mtk_install_tracepoints(struct ufs_hba *hba)
{
	int i;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	if (host->host_id == 1)
		return 0;

	/* Install the tracepoints */
	for_each_kernel_tracepoint(ufs_mtk_lookup_tracepoints, NULL);

	FOR_EACH_INTEREST(i) {
		if (interests[i].tp == NULL) {
			dev_info(hba->dev, "Error: tracepoint %s not found\n",
				interests[i].name);
			continue;
		}

		tracepoint_probe_register(interests[i].tp,
					  interests[i].func,
					  NULL);
		interests[i].init = true;
	}

	return 0;
}

static bool ufs_mtk_is_legacy_chipset(struct ufs_hba *hba, u32 hw_ip_ver)
{
	bool is_legacy = false;

	switch (hw_ip_ver) {
	case IP_LEGACY_VER_MT6893:
	case IP_LEGACY_VER_MT6781:
		/* can add other legacy chipset ID here accordingly */
		is_legacy = true;
		break;
	default:
		break;
	}
	dev_info(hba->dev, "legacy IP version - 0x%x, is legacy : %d", hw_ip_ver, is_legacy);

	return is_legacy;
}

/*
 * HW version format has been changed from 01MMmmmm to 1MMMmmmm, since
 * project MT6878. In order to perform correct version comparison,
 * version number is changed by SW for the following projects.
 * IP_VER_MT6983	0x00360000 to 0x10360000
 * IP_VER_MT6897	0x01440000 to 0x10440000
 * IP_VER_MT6989	0x01450000 to 0x10450000
 * IP_VER_MT6991	0x01460000 to 0x10460000
 */
static void ufs_mtk_get_hw_ip_version(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	u32 hw_ip_ver;

	hw_ip_ver = ufshcd_readl(hba, REG_UFS_MTK_IP_VER);

	if (((hw_ip_ver & (0xFF << 24)) == (0x1 << 24)) ||
	    ((hw_ip_ver & (0xFF << 24)) == 0)) {
		hw_ip_ver &= ~(0xFF << 24);
		hw_ip_ver |= (0x1 << 28);
	}

	host->ip_ver = hw_ip_ver;

	host->legacy_ip_ver = ufs_mtk_is_legacy_chipset(hba, hw_ip_ver);
}

static void ufs_mtk_get_controller_version(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	int ret, ver = 0;

	if (host->hw_ver.major)
		return;

	/* Set default (minimum) version anyway */
	host->hw_ver.major = 2;

	ret = ufshcd_dme_get(hba, UIC_ARG_MIB(PA_LOCALVERINFO), &ver);
	if (ret) {
		dev_err(hba->dev, "%s: dme get PA_LOCALVERINFO failed (%d)\n",
			__func__, ret);
		BUG_ON(1);
	} else {
		if (ver >= UFS_UNIPRO_VER_1_8) {
			host->hw_ver.major = 3;
			/*
			 * Fix HCI version for some platforms with
			 * incorrect version
			 */
			if (hba->ufs_version < ufshci_version(3, 0))
				hba->ufs_version = ufshci_version(3, 0);
		}
		host->unipro_local_ver = ver;
	}
}

static u32 ufs_mtk_get_ufs_hci_version(struct ufs_hba *hba)
{
	return hba->ufs_version;
}

/**
 * ufs_mtk_init_clocks - Init mtk driver private clocks
 *
 * @hba: per adapter instance
 */
static void ufs_mtk_init_clocks(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct list_head *head = &hba->clk_list_head;
	struct ufs_clk_info *clki, *clki_tmp;
	struct device *dev = hba->dev;
	struct regulator *reg;
	u32 volt;

	/*
	 * Find private clocks and store them in struct ufs_mtk_clk.
	 * Remove "ufs_*_min_src" and "ufs_*_min_src" from list to avoid
	 * being switched on/off in clock gating.
	 */
	list_for_each_entry_safe(clki, clki_tmp, head, list) {
		if (!strcmp(clki->name, "ufshci_ufs")) {
			host->mclk.ufs_clki = clki;
		} else if (!strcmp(clki->name, "ufs_sel")) {
			host->mclk.ufs_sel_clki = clki;
		} else if (!strcmp(clki->name, "ufs_sel_max_src")) {
			host->mclk.ufs_sel_max_clki = clki;
			clk_disable_unprepare(clki->clk);
			list_del(&clki->list);
		} else if (!strcmp(clki->name, "ufs_sel_min_src")) {
			host->mclk.ufs_sel_min_clki = clki;
			clk_disable_unprepare(clki->clk);
			list_del(&clki->list);
		} else if (!strcmp(clki->name, "ufs_fde")) {
			host->mclk.ufs_fde_clki = clki;
		} else if (!strcmp(clki->name, "ufs_fde_max_src")) {
			host->mclk.ufs_fde_max_clki = clki;
			clk_disable_unprepare(clki->clk);
			list_del(&clki->list);
		} else if (!strcmp(clki->name, "ufs_fde_min_src")) {
			host->mclk.ufs_fde_min_clki = clki;
			clk_disable_unprepare(clki->clk);
			list_del(&clki->list);
		} else if (!strcmp(clki->name, "ufs_noc")) {
			host->mclk.ufs_noc_clki = clki;
		} else if (!strcmp(clki->name, "ufs_noc_max_src")) {
			host->mclk.ufs_noc_max_clki = clki;
			clk_disable_unprepare(clki->clk);
			list_del(&clki->list);
		} else if (!strcmp(clki->name, "ufs_noc_min_src")) {
			host->mclk.ufs_noc_min_clki = clki;
			clk_disable_unprepare(clki->clk);
			list_del(&clki->list);
		}
	}

	list_for_each_entry(clki, head, list) {
		dev_info(hba->dev, "clk \"%s\" present", clki->name);
	}

	if (!ufs_mtk_is_clk_scale_ready(hba)) {
		hba->caps &= ~UFSHCD_CAP_CLK_SCALING;
		dev_info(hba->dev,
			 "%s: Clk-scaling not ready. Feature disabled.",
			 __func__);
		return;
	}

	/*
	 * Default get vcore if dts have these settings.
	 * No matter clock scaling support or not. (may disable by customer)
	 */
	reg = devm_regulator_get_optional(dev, "dvfsrc-vcore");
	if (IS_ERR(reg)) {
		dev_info(dev, "failed to get dvfsrc-vcore: %ld",
			 PTR_ERR(reg));
		return;
	}

	if (of_property_read_u32(dev->of_node, "clk-scale-up-vcore-min",
				 &volt)) {
		dev_info(dev, "failed to get clk-scale-up-vcore-min");
		return;
	}

	host->mclk.reg_vcore = reg;
	host->mclk.vcore_volt = volt;

	/* If default boot is max gear, request vcore */
	if (reg && volt && host->clk_scale_up) {
		if (regulator_set_voltage(reg, volt, INT_MAX)) {
			dev_info(hba->dev,
				"Failed to set vcore to %d\n", volt);
		}
	}
}

/**
 * ufs_mtk_enable_host_clk - mtk ufshci clock enable
 *
 * @param hba: per adapter instance
 */
static void ufs_mtk_enable_host_clk(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct ufs_clk_info *ufs_clki = host->mclk.ufs_clki;
	struct ufs_clk_info *ufs_noc_clki = host->mclk.ufs_noc_clki;
	int ret = 0;

	if (ufs_clki) {
		ret = clk_prepare_enable(ufs_clki->clk);
		if (ret) {
			dev_err(hba->dev, "%s: %s prepare enable failed, %d\n",
				__func__, ufs_clki->name, ret);
		}
	}

	if (ufs_noc_clki) {
		ret = clk_prepare_enable(ufs_noc_clki->clk);
		if (ret) {
			dev_err(hba->dev, "%s: %s prepare enable failed, %d\n",
				__func__, ufs_noc_clki->name, ret);
		}
	}
}

/**
 * ufs_mtk_disable_host_clk - mtk ufshci clock disable
 *i
 * @param hba: per adapter instance
 */
static void ufs_mtk_disable_host_clk(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct ufs_clk_info *ufs_clki = host->mclk.ufs_clki;
	struct ufs_clk_info *ufs_noc_clki = host->mclk.ufs_noc_clki;

	if (ufs_clki)
		clk_disable_unprepare(ufs_clki->clk);

	if (ufs_noc_clki)
		clk_disable_unprepare(ufs_noc_clki->clk);
}


#define MAX_VCC_NAME 30
static int ufs_mtk_vreg_fix_vcc(struct ufs_hba *hba)
{
	struct ufs_vreg_info *info = &hba->vreg_info;
	struct device_node *np = hba->dev->of_node;
	struct device *dev = hba->dev;
	char vcc_name[MAX_VCC_NAME];
	struct arm_smccc_res res;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	int err, ver;

	if (info->vcc)
		return 0;

	if (of_property_read_bool(np, "mediatek,ufs-vcc-by-num")) {
		ufs_mtk_get_vcc_num(host->host_id, res);
		if (res.a1 > UFS_VCC_NONE && res.a1 < UFS_VCC_MAX) {
			err = snprintf(vcc_name, MAX_VCC_NAME, "vcc-opt%lu", res.a1);
			if (err < 0 || err >= MAX_VCC_NAME)
				return -EINVAL;
		} else {
			return -ENODEV;
		}
	} else if (of_property_read_bool(np, "mediatek,ufs-vcc-by-ver")) {
		ver = (hba->dev_info.wspecversion & 0xF00) >> 8;
		err = snprintf(vcc_name, MAX_VCC_NAME, "vcc-ufs%u", ver);
		if (err < 0 || err >= MAX_VCC_NAME)
			return -EINVAL;
	} else {
		return 0;
	}

	err = ufshcd_populate_vreg(dev, vcc_name, &info->vcc, false);
	if (err)
		return err;

	err = ufshcd_get_vreg(dev, info->vcc);
	if (err)
		return err;

	err = regulator_enable(info->vcc->reg);
	if (!err) {
		info->vcc->enabled = true;
		dev_info(dev, "%s: %s enabled\n", __func__, vcc_name);
	}

	return err;
}

static void ufs_mtk_vreg_fix_vccqx(struct ufs_hba *hba)
{
	struct ufs_vreg_info *info = &hba->vreg_info;
	struct ufs_vreg **vreg_on, **vreg_off;

	if (hba->dev_info.wspecversion >= 0x0300) {
		vreg_on = &info->vccq;
		vreg_off = &info->vccq2;
	} else {
		vreg_on = &info->vccq2;
		vreg_off = &info->vccq;
	}

	if (*vreg_on)
		(*vreg_on)->always_on = true;

	if (*vreg_off) {
		regulator_disable((*vreg_off)->reg);
		devm_kfree(hba->dev, (*vreg_off)->name);
		devm_kfree(hba->dev, *vreg_off);
		*vreg_off = NULL;
	}
}

static void ufs_mtk_setup_clk_gating(struct ufs_hba *hba)
{
	unsigned long flags;
	u32 ah_ms = 10;
	u32 ah_scale, ah_timer;
	u32 scale_us[] = {1, 10, 100, 1000, 10000, 100000};

	if (ufshcd_is_clkgating_allowed(hba)) {
		if (ufshcd_is_auto_hibern8_supported(hba) && hba->ahit) {
			ah_scale = FIELD_GET(UFSHCI_AHIBERN8_SCALE_MASK,
					  hba->ahit);
			ah_timer = FIELD_GET(UFSHCI_AHIBERN8_TIMER_MASK,
					  hba->ahit);
			if (ah_scale <= 5)
				ah_ms = ah_timer * scale_us[ah_scale] / 1000;
		}

		spin_lock_irqsave(hba->host->host_lock, flags);
		hba->clk_gating.delay_ms = max(ah_ms, 10U);
		spin_unlock_irqrestore(hba->host->host_lock, flags);
	}
}

/* Convert microseconds to Auto-Hibernate Idle Timer register value */
static u32 ufs_mtk_us_to_ahit(unsigned int timer) // TODO:remove
{
	unsigned int scale;

	for (scale = 0; timer > UFSHCI_AHIBERN8_TIMER_MASK; ++scale)
		timer /= UFSHCI_AHIBERN8_SCALE_FACTOR;

	return FIELD_PREP(UFSHCI_AHIBERN8_TIMER_MASK, timer) |
	       FIELD_PREP(UFSHCI_AHIBERN8_SCALE_MASK, scale);
}

static void ufs_mtk_fix_ahit(struct ufs_hba *hba)
{
	unsigned int us;

	if (ufshcd_is_auto_hibern8_supported(hba)) {
#if IS_ENABLED(CONFIG_SEC_UFS_FEATURE)
		us = 2000;
#else
		switch (hba->dev_info.wmanufacturerid) {
		case UFS_VENDOR_SAMSUNG:
			/* configure auto-hibern8 timer to 3.5 ms */
			us = 3500;
			break;

		case UFS_VENDOR_MICRON:
			/* configure auto-hibern8 timer to 2 ms */
			us = 2000;
			break;

		default:
			/* configure auto-hibern8 timer to 1 ms */
			us = 1000;
			break;
		}
#endif

		hba->ahit = ufs_mtk_us_to_ahit(us);
	}

	ufs_mtk_setup_clk_gating(hba);
}

static void ufs_mtk_fix_clock_scaling(struct ufs_hba *hba)
{
	/* UFS version is below 4.0, clock scaling is not necessary */
	if ((hba->dev_info.wspecversion < 0x0400)  &&
		ufs_mtk_is_clk_scale_ready(hba)) {
		hba->caps &= ~UFSHCD_CAP_CLK_SCALING;

		_ufs_mtk_clk_scale(hba, false);
	}
}

static void ufs_mtk_delay_eh_work_fn(struct work_struct *dwork)
{
	struct ufs_hba *hba;
	struct ufs_mtk_host *host;

	host = container_of(dwork, struct ufs_mtk_host, delay_eh_work.work);
	hba = host->hba;

	queue_work(hba->eh_wq, &hba->eh_work);
}

static void ufs_mtk_re_adapt_work(struct work_struct *work)
{
	int mode;
	struct ufs_hba *hba;
	struct ufs_mtk_host *host;

	host = container_of(work, struct ufs_mtk_host, re_adapt_work);
	hba = host->hba;

	down(&hba->host_sem);
	mode = host->clk_scale_mode;
	ufs_mtk_dynamic_clock_scaling(hba, CLK_FORCE_SCALE_DOWN);
	ufs_mtk_dynamic_clock_scaling(hba, mode);
	up(&hba->host_sem);
}

static int ufs_mtk_read_host_temp(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	int temp = THERMAL_TEMP_INVALID;
	int ret;

	if (IS_ERR_OR_NULL(host->tz))
		host->tz = thermal_zone_get_zone_by_name(host->tz_name);

	if (IS_ERR(host->tz))
		return temp;

	ret = thermal_zone_get_temp(host->tz, &temp);
	if (ret) {
		dev_err(hba->dev, "Fail to read temperature from %s (%d)\n",
			host->tz_name, ret);
	}

	return temp;
}

static bool ufs_mtk_need_re_adapt(int t0, int t1)
{
	int diff = abs(t1 - t0);

	/* (1) Cooled across 25C boundary by more than 25C */
	if (t0 > 25000 && t1 <= 25000 && diff > 25000)
		return true;

	/* (2) Heated across 60C boundary by more than 25C */
	if (t0 < 60000 && t1 >= 60000 && diff > 25000)
		return true;

	/* (3) Already hot (>=60C) and drifted by more than 25C */
	if (t0 >= 60000 && diff > 25000)
		return true;

	/* (4) Any direction, drifted by more than 50C */
	if (diff > 50000)
		return true;

	return false;
}

static void ufs_mtk_check_temp_work(struct work_struct *dwork)
{
	int temp;
	struct ufs_hba *hba;
	struct ufs_mtk_host *host;

	host = container_of(dwork, struct ufs_mtk_host, check_temp_work.work);
	hba = host->hba;

	temp = ufs_mtk_read_host_temp(hba);

	if (temp != THERMAL_TEMP_INVALID &&
	    ufs_mtk_need_re_adapt(host->host_temp, temp)) {
		dev_info(hba->dev, "Trigger re-adapt. current temp = %d, original temp = %d\n",
			temp, host->host_temp);
		ufs_mtk_dbg_record_re_adapt(hba, host->host_temp, temp);
		queue_work(host->re_adapt_workq, &host->re_adapt_work);
		return;
	}

	queue_delayed_work(host->check_temp_workq,
			&host->check_temp_work, msecs_to_jiffies(50));
}

static void ufs_mtk_init_mcq_irq(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct platform_device *pdev;
	int i;
	int irq;

	host->mcq_nr_intr = UFSHCD_MAX_Q_NR;
	pdev = container_of(hba->dev, struct platform_device, dev);

	if (host->caps & UFS_MTK_CAP_DISABLE_MCQ)
		goto failed;

	for (i = 0; i < host->mcq_nr_intr; i++) {
		/* irq index 0 is legacy irq, sq/cq irq start from index 1 */
		irq = platform_get_irq(pdev, i + 1);
		if (irq < 0) {
			host->mcq_intr_info[i].irq = MTK_MCQ_INVALID_IRQ;
			goto failed;
		}
		host->mcq_intr_info[i].hba = hba;
		host->mcq_intr_info[i].irq = irq;
		dev_info(hba->dev, "get platform mcq irq: %d, %d\n", i, irq);
	}

	return;
failed:
       /* invalidate irq info */
	for (i = 0; i < host->mcq_nr_intr; i++)
		host->mcq_intr_info[i].irq = MTK_MCQ_INVALID_IRQ;

	host->mcq_nr_intr = 0;
}

static bool ufs_host_mcq_support(struct ufs_hba *hba)
{
	u32 cap = ufshcd_readl(hba, REG_CONTROLLER_CAPABILITIES);

	return FIELD_GET(MASK_MCQ_SUPPORT, cap);
}


static int ufs_mtk_cpu_online_notify(unsigned int cpu, struct hlist_node *node)
{
	const struct cpumask *cur_mask;
	struct ufs_mtk_host *host;
	struct ufs_hba *hba;
	struct cpumask mask;
	unsigned int irq;
	int cq0_cpu;
	int ret = 0;

	if (!node)
		return 0;

	host = hlist_entry_safe(node, struct ufs_mtk_host, cpuhp_node);
	hba = host->hba;

	if (hba->mcq_enabled && cpu != 0) {
		ufs_mtk_mcq_set_irq_affinity(hba, cpu);

		/* Migrate mcq irq of cpu0 */
		irq = ufs_mtk_mcq_get_irq(hba, 0);
		if (irq == MTK_MCQ_INVALID_IRQ)
			return 0;

		cq0_cpu = ufs_mtk_get_mcq_irq_cpu(hba, 0);

		cur_mask = irq_get_effective_affinity_mask(irq);
		if (!cur_mask) {
			dev_info(hba->dev, "%s: get irq %u affinity failed\n",
				__func__, irq);
			return 0;
		}

		if (cpu == cq0_cpu) {
			cpumask_set_cpu(cq0_cpu, &mask);
		} else if (cpumask_test_cpu(0, cur_mask)) {
			/* bind irq of cpu0 to other cpus */
			cpumask_setall(&mask);
			cpumask_clear_cpu(0, &mask);
			cpumask_clear_cpu(cq0_cpu, &mask);
		} else {
			dev_info(hba->dev, "cur_mask for irq %u: %*pbl\n", irq,
				cpumask_pr_args(cur_mask));
			return 0;
		}

		ret = irq_set_affinity_hint(irq, &mask);
		dev_info(hba->dev, "set irq %u affinity to CPU %*pbl %s\n",
			irq, cpumask_pr_args(&mask), ret ? "failed" : "");
	}

	if (cpu == 0) {
		ret = irq_set_affinity_hint(hba->irq, cpumask_of(cpu));
		dev_info(hba->dev, "set irq %u affinity to CPU: %u %s\n",
					hba->irq, cpu, ret ? "failed" : "");
	}

	return 0;
}

static int ufs_mtk_cpu_offline_notify(unsigned int cpu, struct hlist_node *node)
{
	struct ufs_mtk_host *host;
	struct ufs_hba *hba;
	struct cpumask mask;
	unsigned int irq;
	int cq0_cpu;
	int ret = 0;

	if (!node)
		return 0;

	host = hlist_entry_safe(node, struct ufs_mtk_host, cpuhp_node);
	hba = host->hba;

	cq0_cpu = ufs_mtk_get_mcq_irq_cpu(hba, 0);

	if (hba->mcq_enabled && cpu == cq0_cpu) {
		/* Avoid binding CQ0 irq affinity to CPU0 */
		cpumask_setall(&mask);
		cpumask_clear_cpu(0, &mask);
		cpumask_clear_cpu(cq0_cpu, &mask);

		/* Migrate mcq CQ0 irq to other CPUs */
		irq = ufs_mtk_mcq_get_irq(hba, 0);
		if (irq != MTK_MCQ_INVALID_IRQ) {
			ret = irq_set_affinity_hint(irq, &mask);
			dev_info(hba->dev, "set irq %d affinity to CPU %*pbl %s\n",
					irq, cpumask_pr_args(&mask), ret ? "failed" : "");
		}
	}

	return 0;
}

/**
 * ufs_mtk_init - find other essential mmio bases
 * @hba: host controller instance
 *
 * Binds PHY with controller and powers up PHY enabling clocks
 * and regulators.
 *
 * Return: -EPROBE_DEFER if binding fails, returns negative error
 * on phy power up failure and returns zero on success.
 */
static int ufs_mtk_init(struct ufs_hba *hba)
{
	const struct of_device_id *id;
	struct device_node *np_fuzz_tfa = NULL;
	struct device *dev = hba->dev;
	struct ufs_mtk_host *host;
	struct Scsi_Host *shost = hba->host;
	int err = 0;
	struct arm_smccc_res res;
	struct tag_ufs *atag;
	u32 val;

	host = devm_kzalloc(dev, sizeof(*host), GFP_KERNEL);
	if (!host) {
		err = -ENOMEM;
		dev_info(dev, "%s: no memory for mtk ufs host\n", __func__);
		goto out;
	}

	host->hba = hba;
	ufshcd_set_variant(hba, host);

	atag = (struct tag_ufs *)ufs_mtk_get_boot_property(dev->of_node,
			"atag,ufs", NULL);
	if (!atag)
		dev_err(hba->dev, "cannot find atag,ufs");
	else {
		host->atag = atag;
		dev_info(hba->dev, "atag,rpmb region 2 key state=%d", atag->rpmb_r2_kst);
		dev_info(hba->dev, "atag,rpmb region 3 key state=%d", atag->rpmb_r3_kst);
	}

	id = of_match_device(ufs_mtk_of_match, dev);
	if (!id) {
		err = -EINVAL;
		goto out;
	}

	err = of_property_read_u32(dev->of_node, "id", &val);
	if (!err) {
		host->host_id = val;
		dev_info(dev, "set host id to %d\n", host->host_id);
	} else {
		host->host_id = 0;
		dev_info(dev, "default set host id to 0\n");
	}

	err = of_property_read_string(dev->of_node, "thermal-zone", &host->tz_name);
	if (err) {
		dev_info(hba->dev, "Thermal-zone not specified. Disable temperature monitoring\n");
		host->tz_name = NULL;
	} else {
		INIT_DELAYED_WORK(&host->check_temp_work, ufs_mtk_check_temp_work);
		host->check_temp_workq = create_singlethread_workqueue("ufs_mtk_thermal_wq");
		INIT_WORK(&host->re_adapt_work, ufs_mtk_re_adapt_work);
		host->re_adapt_workq = create_singlethread_workqueue("ufs_mtk_re_adapt_wq");
	}

	/* Initialize host capability */
	ufs_mtk_init_host_caps(hba);

	ufs_mtk_init_mcq_irq(hba);

	err = ufs_mtk_bind_mphy(hba);
	if (err)
		goto out_variant_clear;

	ufs_mtk_init_reset(hba);

	/* backup mphy setting if mphy can reset */
	if (host->mphy_reset)
		ufs_mtk_mphy_ctrl(host->host_id, UFS_MPHY_BACKUP, res);

	np_fuzz_tfa = of_find_node_by_name(NULL, "atf-logger");
	if (!np_fuzz_tfa ||
	    !of_property_read_bool(np_fuzz_tfa, "mediatek,afl-fuzzer-enabled")) {
		/* Enable runtime autosuspend */
		hba->caps |= UFSHCD_CAP_RPM_AUTOSUSPEND;

		/* Enable clock-gating */
		hba->caps |= UFSHCD_CAP_CLK_GATING;
	}

	/* Enable WriteBooster */
	hba->caps |= UFSHCD_CAP_WB_EN;

	/* Enable clk scaling*/
	hba->caps |= UFSHCD_CAP_CLK_SCALING;
	host->clk_scale_up = true; /* default is max freq */
	host->clk_scale_mode = CLK_SCALE_FREE_RUN;
	host->clk_scale_forced = false;

	/*
	 * Enable TX EQTR.
	 * Only HS-G6 supports TX EQTR, so it can always be set.
	 * There will be no impact if HS-G6 is not supported.
	 */
	hba->caps |= UFSHCD_CAP_TX_EQUALIZATION;

	/* Set runtime pm delay to replace default */
	shost->rpm_autosuspend_delay = MTK_RPM_AUTOSUSPEND_DELAY_MS;

	hba->quirks |= UFSHCI_QUIRK_SKIP_MANUAL_WB_FLUSH_CTRL;

	hba->quirks |= UFSHCD_QUIRK_MCQ_BROKEN_INTR;
	if (host->caps & UFS_MTK_CAP_MCQ_BROKEN_RTC)
		hba->quirks |= UFSHCD_QUIRK_MCQ_BROKEN_RTC;

	hba->vps->wb_flush_threshold = UFS_WB_BUF_REMAIN_PERCENT(80);

	if (host->caps & UFS_MTK_CAP_DISABLE_AH8)
		hba->caps |= UFSHCD_CAP_HIBERN8_WITH_CLK_GATING;

	if (host->caps & UFS_MTK_CAP_DISABLE_MCQ)
		hba->quirks |= UFSHCD_QUIRK_BROKEN_LSDBS_CAP;

#if IS_ENABLED(CONFIG_SEC_UFS_FEATURE)
	ufs_sec_override_hba(hba);
#endif

	if (ufs_mtk_is_mphy_dump(hba))
		ufs_mtk_dbg_phy_enable(hba);

	ufs_mtk_init_clocks(hba);

	ufs_mtk_init_sysfs(hba);

	/*
	 * ufshcd_vops_init() is invoked after
	 * ufshcd_setup_clock(true) in ufshcd_hba_init() thus
	 * phy clock setup is skipped.
	 *
	 * Enable phy clocks specifically here.
	 */
	ufs_mtk_mphy_power_on(hba, true);

	if (ufs_mtk_is_rtff_mtcmos(hba)) {
		/*
		 * While the clock is already on, we neend this explicit hold to
		 * prevents it from being disabled during suspend and resume.
		 */
		ufs_mtk_enable_host_clk(hba);

		/* First Restore here, to avoid backup unexpected value */
		ufs_mtk_mtcmos_ctrl(host->host_id, false, res);
		ufs_mtk_mtcmos_ctrl(host->host_id, true, res);
	}

	ufs_mtk_setup_clocks(hba, true, POST_CHANGE);

	ufs_mtk_get_hw_ip_version(hba);

	/* Enable inline encryption */
	if (ufs_mtk_crypto_selftest_check(hba)) {
		hba->caps |= UFSHCD_CAP_CRYPTO;
	} else {
		dev_info(hba->dev,
			 "%s: AES selftest failed, disable crypto capability.\n",
			  __func__);
	}

#if IS_ENABLED(CONFIG_MTK_UFS_DEBUG_BUILD)
	ufs_mtk_check_bus_init(host->ip_ver);
#endif

	init_completion(&host->luns_added);
	INIT_DELAYED_WORK(&host->delay_eh_work, ufs_mtk_delay_eh_work_fn);
	host->delay_eh_workq = create_singlethread_workqueue("ufs_mtk_eh_wq");
	INIT_DELAYED_WORK(&host->ber_work, ufs_mtk_dbg_ber_work);
	host->ufs_wake_lock = wakeup_source_register(NULL, "ufs_wake_lock");

	if (host->caps & UFS_MTK_CAP_DISABLE_MCQ || !ufs_host_mcq_support(hba))
		ufs_mtk_btag_init(hba);

	ufs_mtk_dbg_register(hba);
	ufs_mtk_eyemon_init_procfs(hba);

#if IS_ENABLED(CONFIG_SEC_UFS_FEATURE)
	/* register vendor hooks */
	ufs_sec_register_vendor_hooks();
#endif

	if (host->host_id == 0)
		ufs_mtk_rpmb_init(hba);

	ufs_mb_init(hba);
	ufs_thermal_hint_init(hba);

	host->cpuhp_state = cpuhp_setup_state_multi(CPUHP_AP_ONLINE_DYN, "ufs:online",
					ufs_mtk_cpu_online_notify, ufs_mtk_cpu_offline_notify);
	if (host->cpuhp_state < 0)
		dev_err(hba->dev, "Setup cpu hotplug state failed, ret: %d\n", host->cpuhp_state);

	goto out;

out_variant_clear:
	ufshcd_set_variant(hba, NULL);
out:
	return err;
}

static int ufs_mtk_negotiate_pwr_mode(struct ufs_hba *hba,
				      const struct ufs_pa_layer_attr *dev_max_params,
				      struct ufs_pa_layer_attr *dev_req_params)
{
	struct ufs_host_params host_params;

	ufshcd_init_host_params(&host_params);
	host_params.hs_rx_gear = UFS_HS_G6;
	host_params.hs_tx_gear = UFS_HS_G6;

	if (dev_max_params->pwr_rx == SLOW_MODE ||
	    dev_max_params->pwr_tx == SLOW_MODE)
		host_params.desired_working_mode = UFS_PWM_MODE;

	return ufshcd_negotiate_pwr_params(&host_params, dev_max_params, dev_req_params);
}

static bool ufs_mtk_pmc_via_fastauto(struct ufs_hba *hba,
				     struct ufs_pa_layer_attr *dev_req_params)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	if (!ufs_mtk_is_pmc_via_fastauto(hba))
		return false;

	/* TODO:
	 * The enum ufs_unipro_ver in the common code should be updated.
	 * UFS_UNIPRO_VER_2_0 = 6 and UFS_UNIPRO_VER_3_0 = 7 is missing.
	 * Need to upstream and use the enum instead of hardcoding 7.
	 */
	if (host->unipro_local_ver >= 7 && host->unipro_remote_ver >= 7)
		return false;

	if (dev_req_params->hs_rate == hba->pwr_info.hs_rate)
		return false;

	if (dev_req_params->pwr_tx != FAST_MODE &&
	    dev_req_params->gear_tx < UFS_HS_G4)
		return false;

	if (dev_req_params->pwr_rx != FAST_MODE &&
	    dev_req_params->gear_rx < UFS_HS_G4)
		return false;

	if (dev_req_params->pwr_tx == SLOW_MODE ||
	    dev_req_params->pwr_rx == SLOW_MODE)
		return false;

	return true;
}

static bool ufs_mtk_pmc_via_hsg1(struct ufs_hba *hba,
				 struct ufs_pa_layer_attr *dev_req_params)
{
	if (!ufs_mtk_is_pmc_via_fastauto(hba))
		return false;

	if (dev_req_params->hs_rate == hba->pwr_info.hs_rate)
		return false;

	if (dev_req_params->pwr_tx == hba->pwr_info.pwr_tx &&
	    dev_req_params->pwr_rx == hba->pwr_info.pwr_rx)
		return false;

	if (dev_req_params->pwr_tx != FAST_MODE ||
	    dev_req_params->pwr_rx != FAST_MODE )
		return false;

	if (dev_req_params->gear_tx == UFS_HS_G1 &&
	    dev_req_params->gear_rx == UFS_HS_G1 )
		return false;

	return true;
}

static void ufs_mtk_adjust_sync_length(struct ufs_hba *hba)
{
	int i;
	u32 value;
	u32 cnt, att, min;
	struct attr_min {
		u32 attr;
		u32 min_value;
	} pa_min_sync_length[] = {
		{PA_TXHSG1SYNCLENGTH, 0x48},
		{PA_TXHSG2SYNCLENGTH, 0x48},
		{PA_TXHSG3SYNCLENGTH, 0x48},
		{PA_TXHSG4SYNCLENGTH, 0x48},
		{PA_TXHSG5SYNCLENGTH, 0x48}
	};

	cnt = sizeof(pa_min_sync_length) / sizeof(struct attr_min);
	for (i = 0; i < cnt; i++) {
		att = pa_min_sync_length[i].attr;
		min = pa_min_sync_length[i].min_value;
		ufshcd_dme_get(hba, UIC_ARG_MIB(att), &value);
		if (value < min)
			ufshcd_dme_set(hba, UIC_ARG_MIB(att), min);

		ufshcd_dme_peer_get(hba, UIC_ARG_MIB(att), &value);
		if (value < min)
			ufshcd_dme_peer_set(hba, UIC_ARG_MIB(att), min);
	}
}

static void ufs_mtk_pmc_hsg1(struct ufs_hba *hba, struct ufs_pa_layer_attr *req,
			     bool fastauto)
{
	enum ufs_pa_pwr_mode pwr_mode = fastauto ? FASTAUTO_MODE : FAST_MODE;
	int ret;

	ufs_mtk_adjust_sync_length(hba);

	ufshcd_dme_set(hba, UIC_ARG_MIB(PA_TXTERMINATION), true);
	ufshcd_dme_set(hba, UIC_ARG_MIB(PA_TXGEAR), UFS_HS_G1);

	ufshcd_dme_set(hba, UIC_ARG_MIB(PA_RXTERMINATION), true);
	ufshcd_dme_set(hba, UIC_ARG_MIB(PA_RXGEAR), UFS_HS_G1);

	ufshcd_dme_set(hba, UIC_ARG_MIB(PA_ACTIVETXDATALANES), req->lane_tx);
	ufshcd_dme_set(hba, UIC_ARG_MIB(PA_ACTIVERXDATALANES), req->lane_rx);
	ufshcd_dme_set(hba, UIC_ARG_MIB(PA_HSSERIES), req->hs_rate);

	ufshcd_dme_set(hba, UIC_ARG_MIB(PA_TXHSADAPTTYPE), PA_NO_ADAPT);

	if (!(hba->quirks & UFSHCD_QUIRK_SKIP_DEF_UNIPRO_TIMEOUT_SETTING)) {
		ufshcd_dme_set(hba, UIC_ARG_MIB(PA_PWRMODEUSERDATA0),
			       DL_FC0ProtectionTimeOutVal_Default);
		ufshcd_dme_set(hba, UIC_ARG_MIB(PA_PWRMODEUSERDATA1),
			       DL_TC0ReplayTimeOutVal_Default);
		ufshcd_dme_set(hba, UIC_ARG_MIB(PA_PWRMODEUSERDATA2),
			       DL_AFC0ReqTimeOutVal_Default);
		ufshcd_dme_set(hba, UIC_ARG_MIB(PA_PWRMODEUSERDATA3),
			       DL_FC1ProtectionTimeOutVal_Default);
		ufshcd_dme_set(hba, UIC_ARG_MIB(PA_PWRMODEUSERDATA4),
			       DL_TC1ReplayTimeOutVal_Default);
		ufshcd_dme_set(hba, UIC_ARG_MIB(PA_PWRMODEUSERDATA5),
			       DL_AFC1ReqTimeOutVal_Default);

		ufshcd_dme_set(hba, UIC_ARG_MIB(DME_LocalFC0ProtectionTimeOutVal),
			       DL_FC0ProtectionTimeOutVal_Default);
		ufshcd_dme_set(hba, UIC_ARG_MIB(DME_LocalTC0ReplayTimeOutVal),
			       DL_TC0ReplayTimeOutVal_Default);
		ufshcd_dme_set(hba, UIC_ARG_MIB(DME_LocalAFC0ReqTimeOutVal),
			       DL_AFC0ReqTimeOutVal_Default);
	}

	ret = ufshcd_uic_change_pwr_mode(hba, pwr_mode << 4 | pwr_mode);
	if (ret) {
		dev_err(hba->dev, "%s: HSG1B %s failed (%d)", __func__,
			fastauto ? "FASTAUTO" : "FAST", ret);
	}

	hba->pwr_info.gear_rx = UFS_HS_G1;
	hba->pwr_info.gear_tx = UFS_HS_G1;
	hba->pwr_info.lane_rx = req->lane_rx;
	hba->pwr_info.lane_tx = req->lane_tx;
	hba->pwr_info.pwr_rx = pwr_mode;
	hba->pwr_info.pwr_tx = pwr_mode;
	hba->pwr_info.hs_rate = req->hs_rate;
}

static int ufs_mtk_pre_pwr_change(struct ufs_hba *hba,
				struct ufs_pa_layer_attr *dev_req_params)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	int ret = 0;

	/*
	 * The EQTR may cause an initial change to a low gear. Continuously
	 * track the highest gear to store the correct maximum value.
	 */
	if (host->max_gear < dev_req_params->gear_rx)
		host->max_gear = dev_req_params->gear_rx;

	if (ufs_mtk_pmc_via_fastauto(hba, dev_req_params))
		ufs_mtk_pmc_hsg1(hba, dev_req_params, true);
	else if (ufs_mtk_pmc_via_hsg1(hba, dev_req_params))
		ufs_mtk_pmc_hsg1(hba, dev_req_params, false);

	/* if already configured to the requested pwr_mode, skip adapt */
	if (dev_req_params->gear_rx == hba->pwr_info.gear_rx &&
	    dev_req_params->gear_tx == hba->pwr_info.gear_tx &&
	    dev_req_params->lane_rx == hba->pwr_info.lane_rx &&
	    dev_req_params->lane_tx == hba->pwr_info.lane_tx &&
	    dev_req_params->pwr_rx == hba->pwr_info.pwr_rx &&
	    dev_req_params->pwr_tx == hba->pwr_info.pwr_tx &&
	    dev_req_params->hs_rate == hba->pwr_info.hs_rate) {
		return ret;
	}

	/*
	 * PA_TXHSADAPTTYPE is a UniPro 1.8+/UFS 3.0+ attribute. Devices older
	 * than UFS 3.0 do not implement it, so skip adapt configuration to
	 * avoid guaranteed DME_SET failures.
	 */
	if (hba->dev_info.wspecversion < 0x0300)
		goto exit;

	if (dev_req_params->pwr_rx == FAST_MODE ||
	    dev_req_params->pwr_rx == FASTAUTO_MODE) {
		if (host->hw_ver.major >= 3) {
			ret = ufshcd_dme_configure_adapt(hba,
						   dev_req_params->gear_tx,
						   PA_INITIAL_ADAPT);
		} else {
			ret = ufshcd_dme_configure_adapt(hba,
				   dev_req_params->gear_tx,
				   PA_NO_ADAPT);
		}
	} else {
		ret = ufshcd_dme_configure_adapt(hba,
			   dev_req_params->gear_tx,
			   PA_NO_ADAPT);
	}
exit:
	return ret;
}

int ufs_mtk_auto_hibern8_disable(struct ufs_hba *hba)
{
	int ret;

	/* disable auto-hibern8 */
	ufshcd_writel(hba, 0, REG_AUTO_HIBERNATE_IDLE_TIMER);

	/* wait host return to idle state when auto-hibern8 off */
	ret = ufs_mtk_wait_idle_state(hba, 100);
	if (ret)
		goto out;

	ret = ufs_mtk_wait_link_state(hba, VS_LINK_UP, 100);

out:
	if (ret) {
		dev_warn(hba->dev, "exit h8 state fail, ret=%d\n", ret);

		// ufshcd_force_error_recovery(hba); TODO: enable later

		/* trigger error handler and break suspend */
		ret = -EBUSY;
	}

	return ret;
}

static int ufs_mtk_pwr_change_notify(struct ufs_hba *hba,
				enum ufs_notify_change_status stage,
				struct ufs_pa_layer_attr *dev_req_params)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	int temp, ret = 0;

	switch (stage) {
	case PRE_CHANGE:
		if (host->ip_ver == IP_VER_MT6995_A0 &&
		    hba->pwr_info.lane_tx == 1 &&
		    dev_req_params->lane_tx == 2) {
			/* set TX1 rg_mp_tx_ser_ldo_en */
			ufs_mtk_phy_set_bit(host->mphy, BIT(3), 0x8110);

			/* set TX1 rg_mp_tx_frc_ser_ldo_en */
			ufs_mtk_phy_set_bit(host->mphy, BIT(2), 0x8110);
		}
		if (ufshcd_is_auto_hibern8_supported(hba))
			ufs_mtk_auto_hibern8_disable(hba);
		ret = ufs_mtk_pre_pwr_change(hba, dev_req_params);
		break;
	case POST_CHANGE:
		if (host->ip_ver == IP_VER_MT6995_A0 &&
		    hba->pwr_info.lane_tx == 2) {
			/* clear TX1 rg_mp_tx_frc_ser_ldo_en */
			ufs_mtk_phy_clr_bit(host->mphy, BIT(2), 0x8110);

			/* clear TX1 rg_mp_tx_ser_ldo_en */
			ufs_mtk_phy_clr_bit(host->mphy, BIT(3), 0x8110);
		}
		if (hba->pwr_info.gear_tx >= UFS_HS_G6 ||
		    hba->pwr_info.gear_rx >= UFS_HS_G6) {
			if (host->tz_name) {
				/* Record current host temperature */
				temp = ufs_mtk_read_host_temp(hba);
				if (temp != THERMAL_TEMP_INVALID) {
					host->host_temp = temp;
					queue_delayed_work(host->check_temp_workq,
						&host->check_temp_work, msecs_to_jiffies(50));
				}
			}
			/* Record BER counters immediately */
			schedule_delayed_work(&host->ber_work, 0);
		} else {
			if (host->tz_name)
				cancel_delayed_work_sync(&host->check_temp_work);
			cancel_delayed_work(&host->ber_work);
		}
		if (ufshcd_is_auto_hibern8_supported(hba))
			ufshcd_writel(hba, hba->ahit,
				      REG_AUTO_HIBERNATE_IDLE_TIMER);
#if IS_ENABLED(CONFIG_SEC_UFS_FEATURE)
		ufs_sec_set_skip_flush(false);
#endif
		break;
	default:
		ret = -EINVAL;
		break;
	}

	return ret;
}

static int ufs_mtk_unipro_set_lpm(struct ufs_hba *hba, bool lpm)
{
	int ret;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	ret = ufshcd_dme_set(hba,
			     UIC_ARG_MIB_SEL(VS_UNIPROPOWERDOWNCONTROL, 0),
			     lpm ? 1 : 0);
	if (!ret || !lpm) {
		/*
		 * Forcibly set as non-LPM mode if UIC commands is failed
		 * to use default hba_enable_delay_us value for re-enabling
		 * the host.
		 */
		host->unipro_lpm = lpm;
	}

	if (ret)
		ufs_mtk_eh_unipro_set_lpm(hba, ret);

	return ret;
}

static int ufs_mtk_pre_link(struct ufs_hba *hba)
{
	int ret;
	u32 tmp;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	ufs_mtk_get_controller_version(hba);

	ret = ufs_mtk_unipro_set_lpm(hba, false);
	if (ret)
		goto out;

	/*
	 * Setting PA_Local_TX_LCC_Enable to 0 before link startup
	 * to make sure that both host and device TX LCC are disabled
	 * once link startup is completed.
	 */
	ret = ufshcd_disable_host_tx_lcc(hba);
	if (ret)
		goto out;

	/* Disable deep stall */
	ret = ufshcd_dme_get(hba, UIC_ARG_MIB(VS_SAVEPOWERCONTROL), &tmp);
	if (ret)
		goto out;

	tmp &= ~(1 << DEEP_STALL_EN);
	ret = ufshcd_dme_set(hba, UIC_ARG_MIB(VS_SAVEPOWERCONTROL), tmp);
	if (ret)
		goto out;

	/* Enable the 1144 functions setting */
	if (host->ip_ver == IP_VER_MT6989) {
		ret = ufshcd_dme_get(hba, UIC_ARG_MIB(VS_DEBUGOMC), &tmp);
		if (ret)
			goto out;

		tmp |= 0x10;
		ret = ufshcd_dme_set(hba, UIC_ARG_MIB(VS_DEBUGOMC), tmp);
		if (ret)
			goto out;
	}

	/* Enable RX_SYM_CLK_GAT to decrease clk noise */
	if (host->ip_ver >= IP_VER_MT6991_B0) {
		ret = ufshcd_dme_get(hba, UIC_ARG_MIB(VS_SAVEPOWERCONTROL), &tmp);
		if (ret)
			goto out;

		tmp |= 1 << RX_SYMBOL_CLK_GATE_EN;
		ret = ufshcd_dme_set(hba, UIC_ARG_MIB(VS_SAVEPOWERCONTROL), tmp);
		if (ret)
			goto out;
	}

out:
	if (ret)
		dev_err(hba->dev, "%s: err = %d\n", __func__, ret);

	return ret;
}

static void ufs_mtk_post_link(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	int ret, ver = 0;
	u32 tmp;

	/* fix device PA_INIT no adapt */
	if (host->ip_ver >= IP_VER_MT6899) {
		ufshcd_dme_get(hba, UIC_ARG_MIB(VS_DEBUGOMC), &tmp);
		tmp |= 0x100;
		ufshcd_dme_set(hba, UIC_ARG_MIB(VS_DEBUGOMC), tmp);
	}

	/* enable unipro clock gating feature */
	ufs_mtk_cfg_unipro_cg(hba, true);

	/*
	 * Only need to get the remote version, since the local version has
	 * already been read in pre-link by ufs_mtk_get_controller_version.
	 */
	if (!host->unipro_remote_ver) {
		ret = ufshcd_dme_get(hba, UIC_ARG_MIB(PA_REMOTEVERINFO), &ver);
		if (ret) {
			dev_err(hba->dev,
				"%s: dme get PA_REMOTEVERINFO failed (%d)\n",
				__func__, ret);
		} else {
			host->unipro_remote_ver = ver;
		}
	}
	dev_info(hba->dev, "UniPro local version %d, remote version %d\n",
		 host->unipro_local_ver, host->unipro_remote_ver);

	/* Set nop_out_timeout to 200ms */
	hba->nop_out_timeout = 200;
}

static int ufs_mtk_link_startup_notify(struct ufs_hba *hba,
				       enum ufs_notify_change_status stage)
{
	int ret = 0;

	switch (stage) {
	case PRE_CHANGE:
		ret = ufs_mtk_pre_link(hba);
		break;
	case POST_CHANGE:
		ufs_mtk_post_link(hba);
		break;
	default:
		ret = -EINVAL;
		break;
	}

	return ret;
}

static int ufs_mtk_device_reset(struct ufs_hba *hba)
{
	struct arm_smccc_res res;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

#if IS_ENABLED(CONFIG_SEC_UFS_FEATURE)
	/* guarantee device internal cache flush */
	if (hba->eh_flags && ufs_sec_is_flush_needed()) {
		dev_info(hba->dev, "%s: Waiting ufs device internal cache flush\n",
			__func__);
		ssleep(2);
		ufs_sec_set_skip_flush(true);
		ufs_sec_inc_hwrst_cnt();
	}
#endif

	ufs_mtk_device_reset_ctrl(host->host_id, 0, res);

	/* disable hba in middle of device reset */
	ufshcd_hba_stop(hba);

	/*
	 * The reset signal is active low. UFS devices shall detect
	 * more than or equal to 1us of positive or negative RST_n
	 * pulse width.
	 *
	 * To be on safe side, keep the reset low for at least 10us.
	 */
	usleep_range(10, 15);

	ufs_mtk_device_reset_ctrl(host->host_id, 1, res);

	/* Some devices may need time to respond to rst_n */
	usleep_range(10000, 15000);

	dev_info(hba->dev, "device reset done\n");

	return 0;
}

static int ufs_mtk_link_set_hpm(struct ufs_hba *hba)
{
	int err;
	u32 val;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	err = ufshcd_hba_enable(hba);
	if (err)
		return err;

	err = ufs_mtk_unipro_set_lpm(hba, false);
	if (err) {
		if (host->ip_ver < IP_VER_MT6899) {
			ufs_mtk_dbg_sel(hba);
			val = ufshcd_readl(hba, REG_UFS_PROBE);
		} else {
			val = ufshcd_readl(hba, REG_UFS_UFS_MMIO_OTSD_CTRL);
		}
		ufshcd_update_evt_hist(hba, UFS_EVT_RESUME_ERR, (u32)val);
		val = ufshcd_readl(hba, REG_INTERRUPT_STATUS);
		ufshcd_update_evt_hist(hba, UFS_EVT_RESUME_ERR, (u32)val);
		return err;
	}

	err = ufshcd_uic_hibern8_exit(hba);
	if (err)
		return err;

	/* Check link state to make sure exit h8 success */
	err = ufs_mtk_wait_idle_state(hba, 100);
	if (err) {
		dev_warn(hba->dev, "wait idle fail, err=%d\n", err);
		return err;
	}
	err = ufs_mtk_wait_link_state(hba, VS_LINK_UP, 100);
	if (err) {
		dev_warn(hba->dev, "exit h8 state fail, err=%d\n", err);
		return err;
	}
	ufshcd_set_link_active(hba);

	err = ufshcd_make_hba_operational(hba);
	if (err)
		return err;

	if (hba->mcq_enabled) {
		ufs_mtk_config_mcq(hba, false);
		ufshcd_mcq_make_queues_operational(hba);
		ufshcd_mcq_config_mac(hba, hba->nutrs);
		ufshcd_mcq_enable(hba);
	}

	return 0;
}

static int ufs_mtk_link_set_lpm(struct ufs_hba *hba)
{
	int err;

	/* Disable reset confirm feature by UniPro */
	ufshcd_rmwl(hba, HCE_DISABLE_WAIT, 0, REG_UFS_XOUFS_CTRL);

	err = ufs_mtk_unipro_set_lpm(hba, true);
	if (err) {
		/* Resume UniPro state for following error recovery */
		ufs_mtk_unipro_set_lpm(hba, false);
		return err;
	}

	return 0;
}

static void ufs_mtk_vccqx_set_lpm(struct ufs_hba *hba, bool lpm)
{
	struct ufs_vreg *vccqx = NULL;

	if (!hba->vreg_info.vccq && !hba->vreg_info.vccq2)
		return;

	if (hba->vreg_info.vccq)
		vccqx = hba->vreg_info.vccq;
	else
		vccqx = hba->vreg_info.vccq2;

	regulator_set_mode(vccqx->reg,
			   lpm ? REGULATOR_MODE_IDLE : REGULATOR_MODE_NORMAL);
}

static void ufs_mtk_vsx_set_lpm(struct ufs_hba *hba, bool lpm)
{
	struct arm_smccc_res res;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	ufs_mtk_device_pwr_ctrl(host->host_id, !lpm,
				(unsigned long)hba->dev_info.wspecversion,
				res);
}

static void ufs_mtk_dev_vreg_set_lpm(struct ufs_hba *hba, bool lpm)
{
	bool skip_vccqx = false;

	/* Prevent entering LPM when device is still active */
	if (lpm && ufshcd_is_ufs_dev_active(hba))
		return;

	/* Skip vccqx lpm control and control vsx only */
	if (!hba->vreg_info.vccq && !hba->vreg_info.vccq2)
		skip_vccqx = true;

	/* VCC is always-on, control vsx only */
	if (!hba->vreg_info.vcc)
		skip_vccqx = true;

	/* Broken vcc keep vcc always on, most case control vsx only */
	if (lpm && hba->vreg_info.vcc && hba->vreg_info.vcc->enabled) {
		/* Some device vccqx/vsx can enter lpm */
		if (ufs_mtk_is_allow_vccqx_lpm(hba))
			skip_vccqx = false;
		else /* control vsx only */
			skip_vccqx = true;
	}

	if (lpm) {
		if (!skip_vccqx)
			ufs_mtk_vccqx_set_lpm(hba, lpm);
		ufs_mtk_vsx_set_lpm(hba, lpm);
	} else {
		ufs_mtk_vsx_set_lpm(hba, lpm);
		if (!skip_vccqx)
			ufs_mtk_vccqx_set_lpm(hba, lpm);
	}
}

static int ufs_mtk_suspend(struct ufs_hba *hba, enum ufs_pm_op pm_op,
	enum ufs_notify_change_status status)
{
	int err;
	struct arm_smccc_res res;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	if (status == PRE_CHANGE) {
		if (ufshcd_is_auto_hibern8_supported(hba))
			return ufs_mtk_auto_hibern8_disable(hba);
		return 0;
	}

#if IS_ENABLED(CONFIG_SEC_UFS_FEATURE)
	if (hba->shutting_down)
		ufs_sec_print_err(true);
	else
		ufs_sec_print_err(false);
#endif

	if (ufshcd_is_link_hibern8(hba)) {
		err = ufs_mtk_link_set_lpm(hba);
		if (err)
			goto fail;
	}

	if (!ufshcd_is_link_active(hba)) {
		/*
		 * Make sure no error will be returned to prevent
		 * ufshcd_suspend() re-enabling regulators while vreg is still
		 * in low-power mode.
		 */
		err = ufs_mtk_mphy_power_on(hba, false);
		if (err)
			goto fail;
	}

	if (ufshcd_is_link_off(hba))
		ufs_mtk_device_reset_ctrl(host->host_id, 0, res);

	ufs_mtk_sram_pwr_ctrl(host->host_id, false, res);

	/* Release pm_qos/clk if in scale-up mode during suspend */
	if (ufshcd_is_clkscaling_supported(hba) && (host->clk_scale_up)) {
		ufsm_pm_qos_update(hba, false);
		_ufs_mtk_clk_scale(hba, false);
	} else if ((!ufshcd_is_clkscaling_supported(hba) &&
		    hba->pwr_info.gear_rx >= UFS_HS_G5)) {
		_ufs_mtk_clk_scale(hba, false);
	}

	return 0;
fail:
	/*
	 * Set link as off state enforcedly to trigger
	 * ufshcd_host_reset_and_restore() in ufshcd_suspend()
	 * for completed host reset.
	 */
	ufshcd_set_link_off(hba);
	return -EAGAIN;
}

static int ufs_mtk_resume(struct ufs_hba *hba, enum ufs_pm_op pm_op)
{
	int err;
	struct arm_smccc_res res;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	if (hba->ufshcd_state != UFSHCD_STATE_OPERATIONAL)
		ufs_mtk_dev_vreg_set_lpm(hba, false);

	ufs_mtk_sram_pwr_ctrl(host->host_id, true, res);

	err = ufs_mtk_mphy_power_on(hba, true);
	if (err)
		goto fail;

	/* Request pm_qos/clk if in scale-up mode after resume */
	if (ufshcd_is_clkscaling_supported(hba) && (host->clk_scale_up)) {
		ufsm_pm_qos_update(hba, true);// TODO: export ufshcd_pm_qos_update
		_ufs_mtk_clk_scale(hba, true);
	} else if ((!ufshcd_is_clkscaling_supported(hba) &&
		    hba->pwr_info.gear_rx >= UFS_HS_G5)) {
		_ufs_mtk_clk_scale(hba, true);
	}

	if (ufshcd_is_link_hibern8(hba)) {
		err = ufs_mtk_link_set_hpm(hba);
		if (err)
			goto fail;
	}

	return 0;

fail:
	/*
	 * Check if the platform (parent) device has resumed, and ensure that
	 * power, clock, and MTCMOS are all turned on.
	 */
	err = ufshcd_link_recovery(hba);
	if (err) {
		dev_err(hba->dev, "Device PM: req=%d, status:%d, err:%d\n",
			hba->dev->power.request,
			hba->dev->power.runtime_status,
			hba->dev->power.runtime_error);
	}

	return 0; /* Cannot return a failure, otherwise, the I/O will hang. */
}

static void ufs_mtk_dbg_register_dump(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	/*
	 * Skip debug dump since critical information has already
	 * been printed previously before the eh work was scheduled.
	 */
	if (ufsm_eh_in_progress(hba))
		goto out;

	/*
	 * Perform the IRQ dump as early as possible. This is particularly
	 * critical for IRQ stuck issues, as they may already be self-resolved
	 * before a late dump gets a chance to record it.
	 */
	ufs_mtk_threaded_irq_dump(hba);
	mt_irq_dump_status(hba->irq);

	ufs_mtk_ahb_dump(hba);
	ufs_mtk_axi_dump(hba);
	ufs_mtk_mon_dump(hba);

	if (hba->pwr_info.gear_rx == UFS_HS_G6 &&
	    hba->pwr_info.gear_tx == UFS_HS_G6)
		ufs_mtk_pa_err_dump(hba);

	/* Dump ufshci register 0x0 ~ 0x9C */
	ufshcd_dump_regs(hba, 0, UFSHCI_REG_SPACE_SIZE, "UFSHCI (0x0000): ");

	/* Dump ufshci register 0xA0 ~ 0xFC */
	ufshcd_dump_regs(hba, REG_UFS_SYS_THROTTLING,
			 REG_UFS_HCLK_DIVIDER - REG_UFS_SYS_THROTTLING + 4,
			 "UFSHCI (0x00C0): ");

	/* Dump ufshci register 0x100 ~ 0x164 */
	ufshcd_dump_regs(hba, REG_UFS_CCAP,
			 REG_UFS_MMIO_OPT_CTRL_1 - REG_UFS_CCAP + 4,
			 "UFSHCI (0x0100): ");

	/* Dump ufshci register 0x170 */
	ufshcd_dump_regs(hba, REG_UFS_MMIO_STS_0, 4, "UFSHCI (0x0170): ");

	/* Dump ufshci register 0x1B0 */
	ufshcd_dump_regs(hba, REG_UFS_DESIGN_VERSION_ID, 4, "UFSHCI (0x01B0): ");

	/* Dump ufshci register 0x200 */
	ufshcd_dump_regs(hba, REG_UFS_MMIO_ADDR_MHCAP, 4, "UFSHCI (0x0200): ");

	/* Dump ufshci register 0x300 */
	ufshcd_dump_regs(hba, REG_UFS_MEM_CFG, 4, "UFSHCI (0x0300): ");

	if (hba->mcq_enabled) {
		/* Dump ufshci register 0x380 ~ 388 */
		ufshcd_dump_regs(hba, REG_UFS_MCQ_CFG, 12, "UFSHCI (0x0380): ");

		/* Dump ufshci register 0x1600 ~ 17F4 */
		ufshcd_dump_regs(hba, REG_UFS_SQATTR_0,
				 REG_UFS_CQCFG_7 - REG_UFS_SQATTR_0 + 4,
				 "UFSHCI (0x1600): ");
	}

	/* Dump ufshci register 0x2100 */
	ufshcd_dump_regs(hba, REG_UFS_EXTREG, 0x4, "UFSHCI (0x2100): ");

	/* Dump ufshci register 0x2200 ~ 0x2248 */
	ufshcd_dump_regs(hba, REG_UFS_MPHYCTRL,
			 REG_UFS_MTK_STATUS - REG_UFS_MPHYCTRL + 4,
			 "UFSHCI (0x2200): ");

	if (host->ip_ver < IP_VER_MT6899) {
		/* Direct debugging information to REG_MTK_PROBE */
		ufs_mtk_dbg_sel(hba);
		/* Dump ufshci register 0x22C8 */
		ufshcd_dump_regs(hba, REG_UFS_PROBE, 0x4,
				 "Debug Probe (0x22C8): ");
	}

	if (hba->mcq_enabled) {
		/* Dump ufshci register 0x22FC ~ 0x2304 */
		ufshcd_dump_regs(hba, REG_UFS_SQ_DBR_DBG,
				 REG_UFS_ACT_STS - REG_UFS_SQ_DBR_DBG + 4,
				 "UFSHCI (0x22FC): ");
	}

	if (host->ip_ver == IP_VER_MT6993) {
		/* Dump ufshci register chinfra request 0x2308 */
		ufshcd_dump_regs(hba, REG_UFS_MMIO_RSV_CTRL, 0x4,
				 "MMIO_RSV_CTRL (0x2308): ");
	}

	if (hba->mcq_enabled) {
		/* Dump ufshci register 0x2400 ~ 0x2404 */
		ufshcd_dump_regs(hba, REG_UFS_SQ_DBR_DBG_2,
				 REG_UFS_SQ_DBR_DBG_3 - REG_UFS_SQ_DBR_DBG_2 + 4,
				 "UFSHCI (0x2400): ");

		/* Dump ufshci register 0x2800 ~ 0x297C */
		ufshcd_dump_regs(hba, REG_UFS_MTK_SQD,
				 REF_UFS_MTK_CQ7_IACR - REG_UFS_MTK_SQD + 4,
				 "UFSHCI (0x2800): ");
	}

	ufs_mtk_dbg_dump(hba, 100);

	ufs_mtk_dbg_phy_trace(hba, UFS_MPHY_ERR);

	if (ufs_mtk_is_mphy_dump(hba)) {
		queue_delayed_work(host->phy_dmp_workq,
				   &host->phy_dmp_work,
				   msecs_to_jiffies(500));
	}

out:
	ufs_mtk_eh_err_cnt(hba);
}

static int ufs_mtk_apply_dev_quirks(struct ufs_hba *hba)
{
	struct ufs_dev_info *dev_info = &hba->dev_info;
	u16 mid = dev_info->wmanufacturerid;

	if (mid == UFS_VENDOR_SAMSUNG) {
		ufshcd_dme_set(hba, UIC_ARG_MIB(PA_TACTIVATE), 6);
		ufshcd_dme_set(hba, UIC_ARG_MIB(PA_HIBERN8TIME), 10);
	} else if (mid == UFS_VENDOR_MICRON) {
		/* Only for the host which have TX skew issue */
		if (ufs_mtk_is_tx_skew_fix(hba) &&
			(STR_PRFX_EQUAL("MT128GBCAV2U31", dev_info->model) ||
			STR_PRFX_EQUAL("MT256GBCAV4U31", dev_info->model) ||
			STR_PRFX_EQUAL("MT512GBCAV8U31", dev_info->model) ||
			STR_PRFX_EQUAL("MT256GBEAX4U40", dev_info->model) ||
			STR_PRFX_EQUAL("MT512GAYAX4U40", dev_info->model) ||
			STR_PRFX_EQUAL("MT001TAYAX8U40", dev_info->model))) {
			ufshcd_dme_set(hba, UIC_ARG_MIB(PA_TACTIVATE), 8);
		}
	}

	/*
	 * Decide waiting time before gating reference clock and
	 * after ungating reference clock according to vendors'
	 * requirements.
	 */
	if (mid == UFS_VENDOR_SAMSUNG)
		ufs_mtk_setup_ref_clk_wait_us(hba, 1);
	else if (mid == UFS_VENDOR_SKHYNIX)
		ufs_mtk_setup_ref_clk_wait_us(hba, 30);
	else if (mid == UFS_VENDOR_TOSHIBA)
		ufs_mtk_setup_ref_clk_wait_us(hba, 100);
	else
		ufs_mtk_setup_ref_clk_wait_us(hba,
					      REFCLK_DEFAULT_WAIT_US);

#if IS_ENABLED(CONFIG_SEC_UFS_FEATURE)
	/* check only at the first init */
	if (!(hba->eh_flags || hba->pm_op_in_progress)) {
		/* sec special features */
		ufs_sec_set_features(hba);
	}
	ufs_sec_config_features(hba);
#endif

	return 0;
}

static void ufs_mtk_fixup_dev_quirks(struct ufs_hba *hba)
{
	struct ufs_dev_info *dev_info = &hba->dev_info;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	ufshcd_fixup_dev_quirks(hba, ufs_mtk_dev_fixups);

	if (STR_PRFX_EQUAL("H9HQ15AFAMBDAR", dev_info->model))
		host->caps |= UFS_MTK_CAP_BROKEN_VCC | UFS_MTK_CAP_ALLOW_VCCQX_LPM;

	if (STR_PRFX_EQUAL("MT256GAXAT4U31", dev_info->model))
		host->caps |= UFS_MTK_CAP_BROKEN_VCC;

	if (ufs_mtk_is_broken_vcc(hba) && hba->vreg_info.vcc) {
		hba->vreg_info.vcc->always_on = true;
		/*
		 * VCC will be kept always-on thus we don't
		 * need any delay during regulator operations
		 */
		hba->dev_quirks &= ~UFS_DEVICE_QUIRK_DELAY_BEFORE_LPM;
	} else if (hba->dev_info.wspecversion >= 0x0500) {
		/*
		 * Use 35ms delay for VCC off due to large capacitance to meet
		 * vendor's slew rate requirement for 5.0 (max 4A/us).
		 */
		hba->vcc_off_delay_us = 35000;

		/*
		 * Add a delay after enabling UFS5 VCC to ensure the voltage
		 * is stable before the refclk is enabled.
		 */
		if (host->ip_ver == IP_VER_MT6995_A0 ||
		    host->ip_ver == IP_VER_MT6995_B0)
			hba->quirks |= UFSHCD_QUIRK_VCC_ON_DELAY;
	} else {
		hba->vcc_off_delay_us = 5000;
	}

	ufs_mtk_vreg_fix_vcc(hba);
	ufs_mtk_vreg_fix_vccqx(hba);
	ufs_mtk_fix_ahit(hba);
	ufs_mtk_fix_clock_scaling(hba);

	ufs_mtk_install_tracepoints(hba);
}

static void ufs_mtk_event_notify(struct ufs_hba *hba,
				 enum ufs_event_type evt, void *data)
{
	unsigned int val = *(u32 *)data;
	unsigned long reg;
	uint8_t bit;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct ufs_mbrain_entry *entry;
	struct timespec64 tv = { 0 };
	struct ufs_event_hist *e;
	struct ufshcd_tx_eq_params *params;

	/* Dump l2 info ASAP, else l2 info may overwrite by HW */
	if (evt <= UFS_EVT_DME_ERR)
		ufs_mtk_dbg_l2_dump(hba);

	trace_ufs_mtk_event(evt, val);

	/* error check for mbrain */
	if (evt <= UFS_EVT_FATAL_ERR){
		e = &hba->ufs_stats.event[evt];
		entry = &host->mb_entries[evt][e->pos];
		if (entry->busy) {
			dev_info(hba->dev, "mb event %d has no free entry\n", evt);
			goto out_mb;
		}

		ktime_get_real_ts64(&tv);
		entry->busy = true;

		entry->data.mb_ts = (tv.tv_sec * 1000) + (tv.tv_nsec / 1000000);
		entry->data.event = evt;
		entry->data.gear_rx = hba->pwr_info.gear_rx;
		entry->data.gear_tx = hba->pwr_info.gear_tx;
		entry->data.val = val;

		/* Queue work to write error to mbrain. */
		ufs_mb_queue_error(hba, entry);
	}
out_mb:

	/* Print details of UIC Errors */
	if (evt <= UFS_EVT_DME_ERR) {
		dev_info(hba->dev,
			 "Host UIC Error Code (%s): %08x\n",
			 ufs_uic_err_str[evt], val);
		reg = val;
		if (hba->pwr_info.gear_rx >= UFS_HS_G6 &&
		    hba->pwr_info.gear_tx >= UFS_HS_G6)
			schedule_delayed_work(&host->ber_work, 0);
	}

	if (evt == UFS_EVT_PA_ERR) {
		for_each_set_bit(bit, &reg, ARRAY_SIZE(ufs_uic_pa_err_str))
			dev_info(hba->dev, "%s\n", ufs_uic_pa_err_str[bit]);

		/* Got a LINERESET indication. */
		if (reg & UIC_PHY_ADAPTER_LAYER_GENERIC_ERROR)
			ufs_mtk_dbg_phy_trace(hba, UFS_MPHY_UIC_LINE_RESET);
		else
			ufs_mtk_dbg_phy_trace(hba, UFS_MPHY_UIC);

		ufs_mtk_dbg_register_dump(hba);

		if ((reg & UIC_PHY_ADAPTER_LAYER_ERROR_CODE_MASK) == 0x3) {
			dev_info(hba->dev, "force reset only 0x80000003!\n");

			/* Disable UIC error intr to stop consecutive irq */
			ufsm_disable_intr(hba, UFSHCD_ERROR_MASK);

			hba->force_reset = true;
			ufsm_schedule_eh_work(hba);
		}
	}

	if (evt == UFS_EVT_FATAL_ERR) {
		/* intr_status */
		reg = val;
		if (reg & (CONTROLLER_FATAL_ERROR | SYSTEM_BUS_FATAL_ERROR)) {
			ufsm_disable_intr(hba, UFSHCD_ERROR_MASK);
			/* for fatal error, eh will be queued automatically */
		}

		ufs_mtk_dbg_register_dump(hba);
	}

	if (evt == UFS_EVT_DL_ERR) {
		for_each_set_bit(bit, &reg, ARRAY_SIZE(ufs_uic_dl_err_str))
			dev_info(hba->dev, "%s\n", ufs_uic_dl_err_str[bit]);

		ufs_mtk_dbg_phy_trace(hba, UFS_MPHY_UIC);

		ufs_mtk_dbg_register_dump(hba);

		params = &hba->tx_eq_params[UFS_HS_G6 - 1];
		if (params->is_valid &&
		    hba->pwr_info.gear_rx == UFS_HS_G6 &&
		    hba->pwr_info.gear_tx == UFS_HS_G6) {
			params->is_valid = false;
			hba->force_reset = true;
			ufsm_schedule_eh_work(hba);
		}
	}

	if (evt == UFS_EVT_ABORT) {
		ufs_mtk_check_bus_status(hba, false);
		ufs_mtk_dbg_timeout_dump(hba);
		ufs_mtk_eh_abort(hba, val);
	}

#if IS_ENABLED(CONFIG_SEC_UFS_FEATURE)
	ufs_sec_inc_op_err(hba, evt, data);
#endif
}

static void ufs_mtk_config_scaling_param(struct ufs_hba *hba,
				struct devfreq_dev_profile *profile,
				struct devfreq_simple_ondemand_data *data)
{
	/* Customize min gear in clk scaling */
	hba->clk_scaling.min_gear = UFS_HS_G4;

	hba->vps->devfreq_profile.polling_ms = 200;
	hba->vps->ondemand_data.upthreshold = 40;
	hba->vps->ondemand_data.downdifferential = 20;
}

void _ufs_mtk_clk_scale(struct ufs_hba *hba, bool scale_up)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct ufs_mtk_clk *mclk = &host->mclk;
	struct regulator *reg;
	int i, volt, ret = 0;
	struct {
		struct ufs_clk_info *clki;
		struct ufs_clk_info *min;
		struct ufs_clk_info *max;
	} clks[] = {
		{ .clki = mclk->ufs_sel_clki,
		  .min  = mclk->ufs_sel_min_clki,
		  .max  = mclk->ufs_sel_max_clki },
		{ .clki = mclk->ufs_fde_clki,
		  .min  = mclk->ufs_fde_min_clki,
		  .max  = mclk->ufs_fde_max_clki },
		{ .clki = mclk->ufs_noc_clki,
		  .min  = mclk->ufs_noc_min_clki,
		  .max  = mclk->ufs_noc_max_clki },
	};

	if (!hba->clk_scaling.is_initialized)
		return;

	reg = host->mclk.reg_vcore;
	volt = host->mclk.vcore_volt;
	if (reg && volt != 0 && scale_up) {
		ret = regulator_set_voltage(reg, volt, INT_MAX);
		if (ret) {
			dev_info(hba->dev, "Failed to set vcore to %d\n", volt);
			return;
		}
	}

	for (i = 0; i < ARRAY_SIZE(clks); i++) {
		struct ufs_clk_info *target, *clki = clks[i].clki;

		target = scale_up ? clks[i].max : clks[i].min;

		if (!clki || !target)
			continue;

		ret = clk_prepare_enable(clki->clk);
		if (ret) {
			dev_info(hba->dev, "%s clk_prepare_enable failed, ret %d\n",
				 clki->name, ret);
			return;
		}

		ret = clk_set_parent(clki->clk, target->clk);
		if (ret) {
			dev_info(hba->dev, "%s scale %s clk_set_parent failed, ret %d\n",
				 clki->name, scale_up ? "up" : "down", ret);
			clk_disable_unprepare(clki->clk);
			return;
		}

		clk_disable_unprepare(clki->clk);
	}

	if (reg && volt != 0 && !scale_up) {
		ret = regulator_set_voltage(reg, 0, INT_MAX);
		if (ret) {
			dev_info(hba->dev, "Failed to set vcore to MIN\n");
			return;
		}
	}
}

/**
 * ufs_mtk_clk_scale - Internal clk scaling operation
 *
 * MTK platform supports clk scaling by switching parent of ufs_sel(mux).
 * The ufs_sel downstream to ufs_ck which feeds directly to UFS hardware.
 * Max and min clocks rate of ufs_sel defined in dts should match rate of
 * "ufs_sel_max_src" and "ufs_sel_min_src" respectively.
 * This prevent changing rate of pll clock that is shared between modules.
 *
 * On MT6995, ufs_noc is used for scaling as ufs_sel may operate at a fixed
 * rate for HS-G4 and HS-G5.
 *
 * @hba: per adapter instance
 * @scale_up: True for scaling up and false for scaling down
 */
static void ufs_mtk_clk_scale(struct ufs_hba *hba, bool scale_up)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct ufs_mtk_clk *mclk = &host->mclk;
	struct ufs_clk_info *clki;

	if (host->ip_ver == IP_VER_MT6995_A0 ||
	    host->ip_ver == IP_VER_MT6995_B0) {
		clki = mclk->ufs_noc_clki;
	} else {
		clki = mclk->ufs_sel_clki;
	}

	if (host->clk_scale_up == scale_up)
		goto out;

	if (scale_up)
		_ufs_mtk_clk_scale(hba, true);
	else
		_ufs_mtk_clk_scale(hba, false);

	host->clk_scale_up = scale_up;

	/* Must always set before clk_set_rate() */
	if (scale_up)
		clki->curr_freq = clki->max_freq;
	else
		clki->curr_freq = clki->min_freq;
out:
	trace_ufs_mtk_clk_scale(clki->name, scale_up, clk_get_rate(clki->clk));
}

static int ufs_mtk_clk_scale_notify(struct ufs_hba *hba, bool scale_up,
				    unsigned long target_freq,
				    enum ufs_notify_change_status status)
{
	if (!ufshcd_is_clkscaling_supported(hba))
		return 0;

	if (status == PRE_CHANGE) {
		/* Switch parent before clk_set_rate() */
		ufs_mtk_clk_scale(hba, scale_up);
	} else {
		/* Request interrupt latency QoS accordingly */
		ufs_mtk_scale_perf(hba, scale_up);
	}

	return 0;
}

static int ufs_mtk_get_hba_mac(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	/* MCQ operation not permitted */
	if (host->caps & UFS_MTK_CAP_DISABLE_MCQ)
		return -EPERM;

	return MAX_SUPP_MAC;
}

static int ufs_mtk_op_runtime_config(struct ufs_hba *hba)
{
	struct ufshcd_mcq_opr_info_t *opr;
	int i;

	hba->mcq_opr[OPR_SQD].offset = REG_UFS_MTK_SQD;
	hba->mcq_opr[OPR_SQIS].offset = REG_UFS_MTK_SQIS;
	hba->mcq_opr[OPR_CQD].offset = REG_UFS_MTK_CQD;
	hba->mcq_opr[OPR_CQIS].offset = REG_UFS_MTK_CQIS;

	for (i = 0; i < OPR_MAX; i++) {
		opr = &hba->mcq_opr[i];
		opr->stride = REG_UFS_MCQ_STRIDE;
		opr->base = hba->mmio_base + opr->offset;
	}

	return 0;
}

static int ufs_mtk_mcq_config_resource(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	/* fail mcq initialization if interrupt is not filled properly */
	if (!host->mcq_nr_intr) {
		dev_info(hba->dev, "IRQs not ready. MCQ disabled.");
		return -EINVAL;
	}

	hba->mcq_base = hba->mmio_base + MCQ_QUEUE_OFFSET(hba->mcq_capabilities);
	return 0;
}

static irqreturn_t ufs_mtk_mcq_intr(int irq, void *__intr_info)
{
	struct ufs_mtk_mcq_intr_info *mcq_intr_info = __intr_info;
	struct ufs_hba *hba = mcq_intr_info->hba;
	struct ufs_hw_queue *hwq;
	u32 events;
	int qid = mcq_intr_info->qid;

	hwq = &hba->uhq[qid];

	events = ufshcd_mcq_read_cqis(hba, qid);
	if (events)
		ufshcd_mcq_write_cqis(hba, events, qid);

	if (events & UFSHCD_MCQ_CQIS_TAIL_ENT_PUSH_STS)
		ufshcd_mcq_poll_cqe_lock(hba, hwq);

	return IRQ_HANDLED;
}

static int ufs_mtk_config_mcq_irq(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	u32 irq, i;
	int ret;

	for (i = 0; i < host->mcq_nr_intr; i++) {
		irq = host->mcq_intr_info[i].irq;
		if (irq == MTK_MCQ_INVALID_IRQ) {
			dev_err(hba->dev, "invalid irq. %d\n", i);
			return -ENOPARAM;
		}

		host->mcq_intr_info[i].qid = i;
		ret = devm_request_irq(hba->dev, irq, ufs_mtk_mcq_intr, 0, UFSHCD,
				       &host->mcq_intr_info[i]);

		dev_dbg(hba->dev, "request irq %d intr %s\n", irq, ret ? "failed" : "");

		if (ret) {
			dev_err(hba->dev, "Cannot request irq %d\n", ret);
			return ret;
		}
	}
	host->is_mcq_intr_enabled = true;

	if (host->cpuhp_state >= 0) {
		ret = cpuhp_state_add_instance_nocalls(host->cpuhp_state, &host->cpuhp_node);

		if (ret) {
			dev_err(hba->dev, "Add cpu hotplug instance failed, ret: %d\n", ret);
			cpuhp_remove_multi_state(host->cpuhp_state);
		}
	}

	return ret;
}

static int ufs_mtk_config_mcq(struct ufs_hba *hba, bool irq)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	int ret = 0;

	/* Disable irq option register */
	ufshcd_rmwl(hba, MCQ_INTR_EN_MSK, 0, REG_UFS_MMIO_OPT_CTRL_0);

	if (!host->mcq_set_intr) {
		if (irq) {
			ret = ufs_mtk_config_mcq_irq(hba);
			if (ret)
				return ret;
		}

		host->mcq_set_intr = true;
	}

	ufshcd_rmwl(hba, MCQ_AH8, MCQ_AH8, REG_UFS_MMIO_OPT_CTRL_0);
	ufshcd_rmwl(hba, MCQ_INTR_EN_MSK, MCQ_MULTI_INTR_EN, REG_UFS_MMIO_OPT_CTRL_0);

	return 0;
}

static int ufs_mtk_config_esi(struct ufs_hba *hba)
{
	ufs_mtk_btag_init(hba);

	return ufs_mtk_config_mcq(hba, true);
}

static void ufs_mtk_config_scsi_dev(struct scsi_device *sdev)
{
	struct ufs_hba *hba = shost_priv(sdev->host);
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	dev_dbg(hba->dev, "lu %llu scsi dev configured", sdev->lun);

	if (!hba->mcq_enabled)
		blk_queue_flag_set(QUEUE_FLAG_SAME_FORCE, sdev->request_queue);
	else
		blk_queue_flag_clear(QUEUE_FLAG_SAME_COMP, sdev->request_queue);

	if (hba->luns_avail == 1) {
		dev_info(hba->dev, "%s: LUNs ready", __func__);
		complete(&host->luns_added);
	}

#if IS_ENABLED(CONFIG_SEC_UFS_FEATURE)
	ufs_sec_update_sdev(sdev);
#endif
}

static u8 ufs_mtk_get_sw_fom(struct ufs_hba *hba, int lane)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	u32 g6k_rgs0_bank, g6k_rg0_bank;
	u32 val, h0, hn1, h1, h2, h3, tap1;
	s32 hn1_w, h1_w, h2_w, h3_w;
	s32 denom, r_isi, fom;

	if (lane >= 2)
		return 0;

	g6k_rgs0_bank = 0xD000 + lane * 0x100;
	g6k_rg0_bank = 0xD200 + lane * 0x100;

	val   = ufs_mtk_phy_readl(host->mphy, g6k_rg0_bank + 0xE4);
	denom = sign_extend32(FIELD_GET(GENMASK(16,  8), val), 8);
	if (denom <= 0)
		return 0;

	val   = ufs_mtk_phy_readl(host->mphy, g6k_rgs0_bank + 0x4C);
	tap1  = sign_extend32(FIELD_GET(GENMASK(12,  8), val), 4);

	val   = ufs_mtk_phy_readl(host->mphy, g6k_rgs0_bank + 0x30);
	h0    = abs(sign_extend32(FIELD_GET(GENMASK(31, 24), val), 7));
	hn1   = abs(sign_extend32(FIELD_GET(GENMASK(20, 16), val), 4));

	val   = ufs_mtk_phy_readl(host->mphy, g6k_rgs0_bank + 0x34);
	h1    = abs(sign_extend32(FIELD_GET(GENMASK( 4,  0), val), 4) + tap1);
	h2    = abs(sign_extend32(FIELD_GET(GENMASK(12,  8), val), 4));
	h3    = abs(sign_extend32(FIELD_GET(GENMASK(20, 16), val), 4));

	val   = ufs_mtk_phy_readl(host->mphy, g6k_rg0_bank + 0xB0);
	hn1_w = sign_extend32(FIELD_GET(GENMASK( 6,  4), val), 2);
	h1_w  = sign_extend32(FIELD_GET(GENMASK(14, 12), val), 2);
	h2_w  = sign_extend32(FIELD_GET(GENMASK(18, 16), val), 2);
	h3_w  = sign_extend32(FIELD_GET(GENMASK(22, 20), val), 2);

	hn1 = (hn1_w < 0) ? hn1 >> (-hn1_w) : hn1 << hn1_w;
	h1  = ( h1_w < 0) ?  h1 >> ( -h1_w) :  h1 <<  h1_w;
	h2  = ( h2_w < 0) ?  h2 >> ( -h2_w) :  h2 <<  h2_w;
	h3  = ( h3_w < 0) ?  h3 >> ( -h3_w) :  h3 <<  h3_w;
	r_isi = abs(h0 - hn1 - h1 - h2 - h3);

	fom = (s32)((128LL * (s64)r_isi) / denom - 1);

	return (u8)clamp_val(fom, 0, 127);
}

static int ufs_mtk_get_rx_fom(struct ufs_hba *hba,
			      struct ufs_pa_layer_attr *pwr_mode,
			      struct tx_eqtr_iter *h_iter,
			      struct tx_eqtr_iter *d_iter)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	int lane, ret;

	if (host->ip_ver == IP_VER_MT6995_A0 ||
	    host->ip_ver == IP_VER_MT6995_B0) {
		for (lane = 0; lane < pwr_mode->lane_rx; lane++)
			d_iter->fom[lane] = ufs_mtk_get_sw_fom(hba, lane);

		if (hba->dev_info.wmanufacturerid == UFS_VENDOR_TOSHIBA) {
			ret = ufshcd_uic_hibern8_enter(hba);
			if (ret)
				return ret;

			ret = ufshcd_uic_hibern8_exit(hba);
			if (ret)
				return ret;
		}
	}

	return 0;
}

static int ufs_mtk_tx_eqtr_notify(struct ufs_hba *hba,
				  enum ufs_notify_change_status status,
				  struct ufs_pa_layer_attr *pwr_mode)
{
	int ret = 0;
	u32 cap;

	switch (status) {
	case PRE_CHANGE:
		if (ufshcd_is_auto_hibern8_supported(hba))
			ufs_mtk_auto_hibern8_disable(hba);

		ufs_mtk_adjust_sync_length(hba);

		if (!hba->host_deemphasis_cap) {
			ret = ufshcd_dme_get(hba,
				UIC_ARG_MIB(TX_HS_DEEMPHASIS_SETTING_CAP), &cap);
			if (ret)
				return ret;

			/* Bypass Host RX d6.0 and d7.6 for device quirks. */
			if (hba->dev_info.wmanufacturerid == UFS_VENDOR_SAMSUNG)
				hba->host_deemphasis_cap = cap & 0x1F;
			else
				hba->host_deemphasis_cap = cap & TX_EQTR_CAP_MASK;
		}

		if (!hba->host_preshoot_cap) {
			ret = ufshcd_dme_get(hba,
				UIC_ARG_MIB(TX_HS_PRESHOOT_SETTING_CAP), &cap);
			if (ret)
				return ret;

			/* Bypass Host RX p3.5 and p4.7 for device quirks. */
			if (hba->dev_info.wmanufacturerid == UFS_VENDOR_TOSHIBA)
				hba->host_preshoot_cap = cap & 0x1F;
			else
				hba->host_preshoot_cap = cap & TX_EQTR_CAP_MASK;
		}
		break;
	case POST_CHANGE:
		if (ufshcd_is_auto_hibern8_supported(hba))
			ufshcd_writel(hba, hba->ahit,
				      REG_AUTO_HIBERNATE_IDLE_TIMER);
		break;
	default:
		ret = -EINVAL;
		break;
	}

	return ret;
}

static void ufs_mtk_hibern8_notify(struct ufs_hba *hba, enum uic_cmd_dme cmd,
				   enum ufs_notify_change_status status)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	static bool do_re_adapt;
	u32 g6k_fsm;
	int lane;

#if IS_ENABLED(CONFIG_MTK_UFS_DEBUG_BUILD)
	ufs_mtk_dbg_phy_hibern8_notify(hba, cmd, status);
#endif
	if (host->ip_ver != IP_VER_MT6995_A0 ||
	    hba->pwr_info.gear_rx < UFS_HS_G6)
		return;

	if (cmd == UIC_CMD_DME_HIBER_ENTER && status == POST_CHANGE) {
		/* Check G6 background K rollback state */
		for (lane = 0; lane < hba->pwr_info.lane_rx; lane++) {
			g6k_fsm =  FIELD_GET(GENMASK(15, 0),
				ufs_mtk_phy_readl(host->mphy, 0xD010 + lane * 0x100));
			/* G6K fsm should be 0x1 (idle) */
			if (g6k_fsm != 0x1) {
				dev_info(hba->dev,
					"Lane%d G6K rollback failed, fsm = 0x%04x\n",
					lane, g6k_fsm);
				do_re_adapt = true;
			}
		}
	} else if (cmd == UIC_CMD_DME_HIBER_EXIT &&
		status == POST_CHANGE && do_re_adapt) {
		dev_info(hba->dev, "Do re-adapt for G6K rollback fail\n");
		queue_work(host->re_adapt_workq, &host->re_adapt_work);
		do_re_adapt = false;
	}
}

/*
 * struct ufs_hba_mtk_vops - UFS MTK specific variant operations
 *
 * The variant operations configure the necessary controller and PHY
 * handshake during initialization.
 */
static const struct ufs_hba_variant_ops ufs_hba_mtk_vops = {
	.name                = "mediatek.ufshci",
	.max_num_rtt         = MTK_MAX_NUM_RTT,
	.init                = ufs_mtk_init,
	.get_ufs_hci_version = ufs_mtk_get_ufs_hci_version,
	.setup_clocks        = ufs_mtk_setup_clocks,
	.hce_enable_notify   = ufs_mtk_hce_enable_notify,
	.link_startup_notify = ufs_mtk_link_startup_notify,
	.negotiate_pwr_mode  = ufs_mtk_negotiate_pwr_mode,
	.pwr_change_notify   = ufs_mtk_pwr_change_notify,
	.hibern8_notify      = ufs_mtk_hibern8_notify,
	.apply_dev_quirks    = ufs_mtk_apply_dev_quirks,
	.fixup_dev_quirks    = ufs_mtk_fixup_dev_quirks,
	.suspend             = ufs_mtk_suspend,
	.resume              = ufs_mtk_resume,
	.dbg_register_dump   = ufs_mtk_dbg_register_dump,
	.device_reset        = ufs_mtk_device_reset,
	.event_notify        = ufs_mtk_event_notify,
	.config_scaling_param = ufs_mtk_config_scaling_param,
	.clk_scale_notify    = ufs_mtk_clk_scale_notify,
	/* mcq vops */
	.get_hba_mac         = ufs_mtk_get_hba_mac,
	.op_runtime_config   = ufs_mtk_op_runtime_config,
	.mcq_config_resource = ufs_mtk_mcq_config_resource,
	.config_esi          = ufs_mtk_config_esi,
	.config_scsi_dev     = ufs_mtk_config_scsi_dev,
	.get_rx_fom          = ufs_mtk_get_rx_fom,
	.tx_eqtr_notify      = ufs_mtk_tx_eqtr_notify
};

/**
 * ufs_mtk_probe - probe routine of the driver
 * @pdev: pointer to Platform device handle
 *
 * Return: zero for success and non-zero for failure.
 */
static int ufs_mtk_probe(struct platform_device *pdev)
{
	int err = 0;
	struct device *dev = &pdev->dev;
	struct device_node *reset_node;
	struct platform_device *reset_pdev;
	struct device_link *link;
	struct ufs_hba *hba;
	struct device_node *peer_np;
	struct platform_device *peer_pdev;
	u32 peer_id = 0;
	u32 id = 0;

	reset_node = of_find_compatible_node(NULL, NULL,
					     "ti,syscon-reset");
	if (!reset_node) {
		dev_notice(dev, "find ti,syscon-reset fail\n");
		goto skip_reset;
	}
	reset_pdev = of_find_device_by_node(reset_node);
	if (!reset_pdev) {
		dev_notice(dev, "find reset_pdev fail\n");
		goto skip_reset;
	}
	link = device_link_add(dev, &reset_pdev->dev,
		DL_FLAG_AUTOPROBE_CONSUMER);
	put_device(&reset_pdev->dev);
	if (!link) {
		dev_notice(dev, "add reset device_link fail\n");
		goto skip_reset;
	}
	/* supplier is not probed */
	if (link->status == DL_STATE_DORMANT) {
		err = -EPROBE_DEFER;
		goto out;
	}

	err = of_property_read_u32(dev->of_node, "id", &id);
	if (err || id == 0) /* no property id or id is 0 */
		goto skip_reset;

	/* let ufs1 wait until all LUNs of ufs0 have been added */
	for_each_compatible_node(peer_np, NULL, "mediatek,mt8183-ufshci") {
		if (of_property_read_u32(peer_np, "id", &peer_id))
			continue;
		if (peer_id == 0) {
			peer_pdev = of_find_device_by_node(peer_np);
			if (!peer_pdev) {
				dev_info(dev, "find UFS0 dev fail\n");
				goto skip_reset;
			}

			hba = platform_get_drvdata(peer_pdev);
			if (!hba || (hba->luns_avail != 1)) {
				dev_info(dev, "UFS0 LUNs not all ready");
				err = -EPROBE_DEFER;
				goto out;
			}
			break;
		}
	}

skip_reset:
	/* perform generic probe */
	err = ufshcd_pltfrm_init(pdev, &ufs_hba_mtk_vops);
	if (err) {
		dev_err(dev, "probe failed %d\n", err);
		goto out;
	}

	hba = platform_get_drvdata(pdev);
	if (!hba)
		goto out;

	if (hba->irq && !hba->mcq_enabled)
		irq_set_affinity_hint(hba->irq, get_cpu_mask(3));

	/*
	 * Because the default power setting of VSx (the upper layer of
	 * VCCQ/VCCQ2) is HWLP, we need to prevent VCCQ/VCCQ2 from
	 * entering LPM.
	 */
	ufs_mtk_dev_vreg_set_lpm(hba, false);

#if IS_ENABLED(CONFIG_SEC_UFS_FEATURE)
	ufs_sec_init_logging();
#endif

out:
	of_node_put(reset_node);
	return err;
}

/**
 * ufs_mtk_remove - set driver_data of the device to NULL
 * @pdev: pointer to platform device handle
 *
 * Always return 0
 */
static void ufs_mtk_remove(struct platform_device *pdev)
{
	struct ufs_hba *hba = platform_get_drvdata(pdev);
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	cpuhp_state_remove_instance_nocalls(host->cpuhp_state, &host->cpuhp_node);
	cpuhp_remove_multi_state(host->cpuhp_state);

	ufs_mtk_btag_exit(hba);

	ufs_mtk_remove_sysfs(hba);

	ufs_mtk_uninstall_tracepoints(hba);

	ufshcd_pltfrm_remove(pdev);

#if IS_ENABLED(CONFIG_SEC_UFS_FEATURE)
	ufs_sec_remove_features(hba);
#endif
}

#ifdef CONFIG_PM_SLEEP
static int ufs_mtk_system_suspend(struct device *dev)
{
	int ret = 0;
	struct ufs_hba *hba = dev_get_drvdata(dev);
	struct ufs_mtk_host *host;
	struct arm_smccc_res res;

	host = ufshcd_get_variant(hba);

#if IS_ENABLED(CONFIG_RPMB)
	if ((host->host_id == 0) && down_trylock(&host->rpmb_sem))
		return -EBUSY;
#endif

	if (hba->shutting_down) {
		ret = -EBUSY;
		goto out;
	}

	ret = ufshcd_system_suspend(dev);
	if (ret)
		goto out;

	if (pm_runtime_suspended(hba->dev))
		goto out;

	/* Cannot enter low power mode or turn off MTCMOS if active */
	if (!ufshcd_is_ufs_dev_active(hba)) {
		ufs_mtk_dev_vreg_set_lpm(hba, true);

		if (ufs_mtk_is_rtff_mtcmos(hba)) {
			ufs_mtk_mtcmos_ctrl(host->host_id, false, res);
			ufs_mtk_disable_host_clk(hba);
		}
	}

out:
#if IS_ENABLED(CONFIG_RPMB)
	if ((host->host_id == 0) && ret)
		up(&host->rpmb_sem);
#endif
	return ret;
}

static int ufs_mtk_system_resume(struct device *dev)
{
	int ret = 0;
	struct ufs_hba *hba = dev_get_drvdata(dev);
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct arm_smccc_res res;

	if (pm_runtime_suspended(hba->dev))
		goto out;

	if (!ufshcd_is_ufs_dev_active(hba)) {
		if (ufs_mtk_is_rtff_mtcmos(hba)) {
			ufs_mtk_enable_host_clk(hba);
			ufs_mtk_mtcmos_ctrl(host->host_id, true, res);
		}

		ufs_mtk_dev_vreg_set_lpm(hba, false);
	}

out:
	ret = ufshcd_system_resume(dev);

#if IS_ENABLED(CONFIG_RPMB)
	if (!ret) {
		if (host->host_id == 0)
			up(&host->rpmb_sem);
	}
#endif

	return ret;
}
#endif

#ifdef CONFIG_PM
static int ufs_mtk_runtime_suspend(struct device *dev)
{
	struct ufs_hba *hba = dev_get_drvdata(dev);
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct arm_smccc_res res;
	int ret = 0;

	ret = ufshcd_runtime_suspend(dev);
	if (ret)
		return ret;

	/* Cannot enter low power mode or turn off MTCMOS if active */
	if (!ufshcd_is_ufs_dev_active(hba)) {
		ufs_mtk_dev_vreg_set_lpm(hba, true);

		if (ufs_mtk_is_rtff_mtcmos(hba)) {
			ufs_mtk_mtcmos_ctrl(host->host_id, false, res);
			ufs_mtk_disable_host_clk(hba);
		}
	}

	return 0;
}

static int ufs_mtk_runtime_resume(struct device *dev)
{
	struct ufs_hba *hba = dev_get_drvdata(dev);
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct arm_smccc_res res;

	if (!ufshcd_is_ufs_dev_active(hba)) {
		if (ufs_mtk_is_rtff_mtcmos(hba)) {
			ufs_mtk_enable_host_clk(hba);
			ufs_mtk_mtcmos_ctrl(host->host_id, true, res);
		}

		ufs_mtk_dev_vreg_set_lpm(hba, false);
	}

	return ufshcd_runtime_resume(dev);
}
#endif

static int ufs_mtk_suspend_prepare(struct device *dev)
{
	struct ufs_hba *hba = dev_get_drvdata(dev);

	if (hba->pwr_info.gear_tx >= UFS_HS_G6 ||
	    hba->pwr_info.gear_rx >= UFS_HS_G6)
		return -EBUSY;

	return ufshcd_suspend_prepare(dev);
}

static const struct dev_pm_ops ufs_mtk_pm_ops = {
	SET_SYSTEM_SLEEP_PM_OPS(ufs_mtk_system_suspend,
				ufs_mtk_system_resume)
	SET_RUNTIME_PM_OPS(ufs_mtk_runtime_suspend,
			   ufs_mtk_runtime_resume, NULL)
	.prepare	 = ufs_mtk_suspend_prepare,
	.complete	 = ufshcd_resume_complete,
};

static struct platform_driver ufs_mtk_pltform = {
	.probe      = ufs_mtk_probe,
	.remove = ufs_mtk_remove,
	.driver = {
		.name   = "ufshcd-mtk",
		.pm     = &ufs_mtk_pm_ops,
		.of_match_table = ufs_mtk_of_match,
	},
};

MODULE_AUTHOR("Stanley Chu <stanley.chu@mediatek.com>");
MODULE_AUTHOR("Peter Wang <peter.wang@mediatek.com>");
MODULE_DESCRIPTION("MediaTek UFS Host Driver");
MODULE_LICENSE("GPL v2");

module_platform_driver(ufs_mtk_pltform);
