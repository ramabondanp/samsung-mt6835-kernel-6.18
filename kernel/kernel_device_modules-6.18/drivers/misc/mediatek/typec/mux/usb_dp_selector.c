// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2020 MediaTek Inc.
 */
#include <linux/io.h>
#include <linux/gpio.h>
#include <linux/platform_device.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of_platform.h>
#include <linux/usb/typec.h>
#include <linux/usb/typec_mux.h>
#include <linux/usb/typec_dp.h>

#if IS_ENABLED(CONFIG_MTK_USB_TYPEC_MUX)
#include "mux_switch.h"
#endif

#define CHECK_HPD_DELAY 2000

#define HPD_INT_EVNET		BIT(3)
#define HPD_CONNECT		BIT(2)
#define HPD_DISCONNECT		BIT(1)

/* MT6983 UDS_V1 offset = [11] */
#define UDS_V1_CTRL_MASK BIT(11)

/* MT6985 UDS_V2 offset = [18] dp 4-lanes offset = [19] */
#define UDS_V2_CTRL_MASK GENMASK(19, 18)
#define UDS_V2_CTRL_VAL(x) (((x) & 0x3) << 18)

/* MT6995 force mode */
#define EMULATOR_DETXRX_EN	0x0
#define IPMUX_SAFEMODE_BYPASS BIT(1)

#define IPMUX_CTL_FORCE_01	0x4
#define IPMUX_MODE_FRC_EN_MASK GENMASK(1, 0)

/* UDS_V3 force mode configuration settings
 * bit[1:0] = 00: invalid config
 *          = 01/11: u3 + dp
 *          = 10: dp 4 lanes
 * bit[2:2] = 0: normal
 *          = 1: flip
 */
#define IPMUX_CTL_FORCE_02	0x8
#define UDS_V3_CTRL_MASK GENMASK(2, 0)
#define UDS_V3_CTRL_VAL(x) (((x) & 0x7))

/* UDS_V4 misc_cfg registers at offset 0x80/0x84
 * misc_cfg_1 (0x80):
 * bit[5]     = rg_safemode_bypass
 * bit[7:6]   = rg_typec_ipmux_mode_frc_val
 * bit[8]     = rg_typec_ipmux_safe_mode_disable_frc_val
 * bit[9]     = rg_typec_ipmux_cable_orientation_frc_val
 * bit[10]    = rg_typec_ipmux_mode_frc_en
 * bit[12]    = rg_typec_ipmux_cable_orientation_frc_en
 * bit[14:13] = rg_typec_ipmux_mode_pd_frc_val
 * bit[15]    = rg_typec_ipmux_safe_mode_disable_pd_frc_val
 * bit[16]    = rg_typec_ipmux_cable_orientation_pd_frc_val
 * bit[17]    = rg_typec_ipmux_mode_pd_frc_en
 * bit[19]    = rg_typec_ipmux_cable_orientation_pd_frc_en
 * misc_cfg_2 (0x84):
 * bit[0]     = rg_sspxtp_safemode_bypass
 *
 * ctrl_val encoding (same as V3): bit[2]=orientation, bit[1:0]=mode
 */
#define MISC_CFG_1		0x80
#define MISC_CFG_2		0x84

#define RG_SAFEMODE_BYPASS			BIT(5)
#define RG_TYPEC_IPMUX_MODE_FRC_EN		BIT(10)
#define RG_TYPEC_IPMUX_CABLE_ORIENTATION_FRC_EN	BIT(12)
#define RG_TYPEC_IPMUX_MODE_PD_FRC_EN		BIT(17)
#define RG_TYPEC_IPMUX_CABLE_ORIENTATION_PD_FRC_EN	BIT(19)

#define RG_SSPXTP_SAFEMODE_BYPASS		BIT(0)

#define UDS_V4_MODE_FRC_VAL_MASK	GENMASK(7, 6)
#define UDS_V4_MODE_FRC_VAL(m)		((m) << 6)

#define UDS_V4_ORIENT_FRC_VAL_MASK	BIT(9)
#define UDS_V4_ORIENT_FRC_VAL(o)	((o) << 9)

#define UDS_V4_MODE_PD_FRC_VAL_MASK	GENMASK(14, 13)
#define UDS_V4_MODE_PD_FRC_VAL(m)	((m) << 13)

#define UDS_V4_ORIENT_PD_FRC_VAL_MASK	BIT(16)
#define UDS_V4_ORIENT_PD_FRC_VAL(o)	((o) << 16)

#define UDS_V4_FRC_EN_MASK	(RG_TYPEC_IPMUX_MODE_FRC_EN |		\
				 RG_TYPEC_IPMUX_CABLE_ORIENTATION_FRC_EN |	\
				 RG_TYPEC_IPMUX_MODE_PD_FRC_EN |		\
				 RG_TYPEC_IPMUX_CABLE_ORIENTATION_PD_FRC_EN)

enum usb_dp_sw_vers {
	UDS_V1 = 1,
	UDS_V2,
	UDS_V3,
	UDS_V4,
};

/*
 * 0 init
 * 1 off mode
 * 2 USB only mode        NORMAL
 * 3 USB only mode        FLIP
 * 4 DP only mode 4-lane NORMAL
 * 5 DP only mode 4-lane FLIP
 * 6 DP 2 lane + USB mode NORMAL
 * 7 DP 2 lane + USB mode FLIP
 */

enum uds_mode {
	UDS_MODE_INIT = 0,
	UDS_MODE_NONE,
	UDS_MODE_USB_FRONT,
	UDS_MODE_USB_BACK,
	UDS_MODE_DP4L_FRONT,
	UDS_MODE_DP4L_BACK,
	UDS_MODE_DP_FRONT,
	UDS_MODE_DP_BACK,
};

enum uds_dp_state {
	UDS_DP_STATE_NONE = 0,
	UDS_DP_STATE_CONFIG,
	UDS_DP_STATE_CONNECT,
	UDS_DP_STATE_DISCONNECT,
	UDS_DP_STATE_HDP_PENDIG,
};

struct usb_dp_selector {
	struct device *dev;
	struct typec_switch_dev *sw;
	struct typec_mux_dev *mux;
	struct mutex lock;
	enum typec_orientation orientation;
	void __iomem *uds_base;
	int uds_ver;
	enum uds_mode current_mode;
	enum uds_dp_state dp_state;
	struct delayed_work check_wk;
};

static inline void uds_setbits(void __iomem *base, u32 bits)
{
	void __iomem *addr = base;
	u32 tmp = readl(addr);

	writel((tmp | (bits)), addr);
}

static inline void uds_clrbits(void __iomem *base, u32 bits)
{
	void __iomem *addr = base;
	u32 tmp = readl(addr);

	writel((tmp & ~(bits)), addr);
}

static inline void uds_updatebits(void __iomem *base, u32 mask, u32 val)
{
	void __iomem *addr = base;
	u32 tmp = readl(addr);

	tmp &= ~mask;
	tmp |= val & mask;
	writel(tmp, addr);
}

static void uds_set_mode_v1(struct usb_dp_selector *uds, enum uds_mode new_mode)
{
	switch (new_mode) {
	case UDS_MODE_NONE:
		/* Switch the mux to the reverse side to cut off DP and U3 */
		if (uds->orientation == TYPEC_ORIENTATION_NORMAL)
			uds_setbits(uds->uds_base, UDS_V1_CTRL_MASK);
		else if (uds->orientation == TYPEC_ORIENTATION_REVERSE)
			uds_clrbits(uds->uds_base, UDS_V1_CTRL_MASK);
		break;
	/* DP 2 lane + USB mode NORMAL*/
	case UDS_MODE_USB_FRONT:
	case UDS_MODE_DP_FRONT:
		uds_clrbits(uds->uds_base, UDS_V1_CTRL_MASK);
		break;
	/* DP 2 lane + USB mode FLIP */
	case UDS_MODE_USB_BACK:
	case UDS_MODE_DP_BACK:
		uds_setbits(uds->uds_base, UDS_V1_CTRL_MASK);
		break;
	default:
		break;
	}
}

static void uds_set_mode_v2(struct usb_dp_selector *uds, enum uds_mode new_mode)
{
	u32 ctrl_val;

	switch (new_mode) {
	case UDS_MODE_NONE:
		/* Switch the mux to the reverse side to cut off DP and U3 */
		ctrl_val = (uds->orientation == TYPEC_ORIENTATION_NORMAL) ? 0x1 : 0x0;
		break;
	/* DP 2 lane + USB mode NORMAL*/
	case UDS_MODE_USB_FRONT:
	case UDS_MODE_DP_FRONT:
		ctrl_val = 0x0;
		break;
	/* DP 2 lane + USB mode FLIP */
	case UDS_MODE_USB_BACK:
	case UDS_MODE_DP_BACK:
		ctrl_val = 0x1;
		break;
	/* DP only mode 4-lane NORMAL */
	case UDS_MODE_DP4L_FRONT:
		ctrl_val = 0x2;
		break;
	/* DP only mode 4-lane FLIP */
	case UDS_MODE_DP4L_BACK:
		ctrl_val = 0x3;
		break;
	default:
		return;
	}

	uds_updatebits(uds->uds_base, UDS_V2_CTRL_MASK, UDS_V2_CTRL_VAL(ctrl_val));
}

static void uds_set_mode_v3(struct usb_dp_selector *uds, enum uds_mode new_mode)
{
	u32 ctrl_val =0;
	enum uds_mode current_mode = uds->current_mode;

	/* If switching mode from none to some mode */
	if (current_mode <= UDS_MODE_NONE && new_mode != UDS_MODE_NONE) {
		/* switch from safe mode to force mode */
		uds_setbits(uds->uds_base + EMULATOR_DETXRX_EN, IPMUX_SAFEMODE_BYPASS);
		uds_setbits(uds->uds_base + IPMUX_CTL_FORCE_01, IPMUX_MODE_FRC_EN_MASK);
	/* If switching mode from some mode to none */
	} else if (current_mode != UDS_MODE_NONE && new_mode == UDS_MODE_NONE) {
		/* Switch to safe mode to disable DP and U3 */
		uds_clrbits(uds->uds_base + EMULATOR_DETXRX_EN, IPMUX_SAFEMODE_BYPASS);
		return;
	}

	switch (new_mode) {
	/* DP 2 lane + USB mode NORMAL*/
	case UDS_MODE_USB_FRONT:
	case UDS_MODE_DP_FRONT:
		ctrl_val = 0x1;
		break;
	/* DP 2 lane + USB mode FLIP */
	case UDS_MODE_USB_BACK:
	case UDS_MODE_DP_BACK:
		ctrl_val = 0x5;
		break;
	/* DP only mode 4-lane NORMAL */
	case UDS_MODE_DP4L_FRONT:
		ctrl_val = 0x2;
		break;
	/* DP only mode 4-lane FLIP */
	case UDS_MODE_DP4L_BACK:
		ctrl_val = 0x6;
		break;
	default:
		return;
	}

	uds_updatebits(uds->uds_base + IPMUX_CTL_FORCE_02,
		UDS_V3_CTRL_MASK, UDS_V3_CTRL_VAL(ctrl_val));
}

static void uds_set_mode_v4(struct usb_dp_selector *uds, enum uds_mode new_mode)
{
	u32 mode_val = 0, orient_val = 0;
	enum uds_mode current_mode = uds->current_mode;

	dev_info(uds->dev, "%s from %d to %d\n", __func__, current_mode, new_mode);

	if (current_mode == new_mode)
		return;

	/* If switching mode from none to some mode */
	if (current_mode <= UDS_MODE_NONE && new_mode != UDS_MODE_NONE) {
		/* switch from safe mode to force mode */
		uds_setbits(uds->uds_base + MISC_CFG_1,
			RG_SAFEMODE_BYPASS | UDS_V4_FRC_EN_MASK);
		uds_setbits(uds->uds_base + MISC_CFG_2, RG_SSPXTP_SAFEMODE_BYPASS);
	/* If switching mode from some mode to none */
	} else if (current_mode != UDS_MODE_NONE && new_mode == UDS_MODE_NONE) {
		/* Switch to safe mode to disable DP and U3 */
		uds_clrbits(uds->uds_base + MISC_CFG_1, RG_SAFEMODE_BYPASS);
		uds_clrbits(uds->uds_base + MISC_CFG_2, RG_SSPXTP_SAFEMODE_BYPASS);
		uds->current_mode = new_mode;
		return;
	}

	switch (new_mode) {
	/* USB only mode NORMAL */
	case UDS_MODE_USB_FRONT:
		mode_val = 0x1;
		break;
	/* USB only mode FLIP */
	case UDS_MODE_USB_BACK:
		mode_val = 0x1;
		orient_val = 1;
		break;
	/* DP only mode 4-lane NORMAL */
	case UDS_MODE_DP4L_FRONT:
		mode_val = 0x2;
		break;
	/* DP only mode 4-lane FLIP */
	case UDS_MODE_DP4L_BACK:
		mode_val = 0x2;
		orient_val = 1;
		break;
	/* DP 2 lane + USB mode NORMAL */
	case UDS_MODE_DP_FRONT:
		mode_val = 0x3;
		break;
	/* DP 2 lane + USB mode FLIP */
	case UDS_MODE_DP_BACK:
		mode_val = 0x3;
		orient_val = 1;
		break;
	default:
		return;
	}

	uds_updatebits(uds->uds_base + MISC_CFG_1,
		UDS_V4_MODE_FRC_VAL_MASK | UDS_V4_ORIENT_FRC_VAL_MASK |
		UDS_V4_MODE_PD_FRC_VAL_MASK | UDS_V4_ORIENT_PD_FRC_VAL_MASK,
		UDS_V4_MODE_FRC_VAL(mode_val) | UDS_V4_ORIENT_FRC_VAL(orient_val) |
		UDS_V4_MODE_PD_FRC_VAL(mode_val) | UDS_V4_ORIENT_PD_FRC_VAL(orient_val));
	uds->current_mode = new_mode;
}

static void uds_set_mode(struct usb_dp_selector *uds, enum uds_mode new_mode)
{
	enum uds_mode current_mode = uds->current_mode;

	dev_info(uds->dev, "%s from %d to %d\n", __func__, current_mode, new_mode);

	if (current_mode == new_mode)
		return;

	if (uds->uds_ver == UDS_V1)
		uds_set_mode_v1(uds, new_mode);
	else if (uds->uds_ver == UDS_V2)
		uds_set_mode_v2(uds, new_mode);
	else if (uds->uds_ver == UDS_V3)
		uds_set_mode_v3(uds, new_mode);
	else if (uds->uds_ver == UDS_V4) {
		uds_set_mode_v4(uds, new_mode);
		return;
	}

	uds->current_mode = new_mode;
}

static void uds_dp_status_update(struct usb_dp_selector *uds,
			struct typec_displayport_data *dp_data)
{
#if IS_ENABLED(CONFIG_DEVICE_MODULES_DRM_MEDIATEK)
	enum uds_dp_state new_state;
	bool config, hpd, irq, exit_dp, hdp_pending;
	u8 dp_pin_assign;

	if (!dp_data)
		return;

	new_state = uds->dp_state;
	config = !!(dp_data->conf);
	hpd = !!(dp_data->status & DP_STATUS_HPD_STATE);
	irq = !!(dp_data->status & DP_STATUS_IRQ_HPD);
	exit_dp = !!(dp_data->status & DP_STATUS_EXIT_DP_MODE);
	hdp_pending = (uds->dp_state == UDS_DP_STATE_HDP_PENDIG);
	dp_pin_assign = DP_CONF_GET_PIN_ASSIGN(dp_data->conf);

	switch (uds->dp_state) {
	case UDS_DP_STATE_HDP_PENDIG:
	case UDS_DP_STATE_NONE:
		if (config) {
			/* Set DP orientation and pin assignment */
			mtk_dp_aux_swap_enable(uds->orientation == TYPEC_ORIENTATION_NORMAL);
			mtk_dp_set_pin_assign(dp_pin_assign);
			new_state = UDS_DP_STATE_CONFIG;

			/* Mark force HPD WA by DP Team Request. */
			/* schedule_delayed_work(&uds->check_wk, msecs_to_jiffies(CHECK_HPD_DELAY)); */
		} else {
			/* hpd nofication before config */
			new_state = hpd ? UDS_DP_STATE_HDP_PENDIG : UDS_DP_STATE_NONE;
			/* Exit early if there's no config */
			break;
		}
		fallthrough;
	case UDS_DP_STATE_CONFIG:
	case UDS_DP_STATE_DISCONNECT:
		if (hpd || hdp_pending) {
			mtk_dp_SWInterruptSet(HPD_CONNECT);
			new_state = UDS_DP_STATE_CONNECT;
		} else {
			/* Exit early if there's no hpd */
			break;
		}
		fallthrough;
	case UDS_DP_STATE_CONNECT:
		if (hpd && irq) {
			mtk_dp_SWInterruptSet(HPD_INT_EVNET);
		} else if (!hpd) {
			mtk_dp_SWInterruptSet(HPD_DISCONNECT);
			new_state = UDS_DP_STATE_DISCONNECT;
		}
		break;
	default:
		return;
	}

	/* This hook is for DP back to none */
	if (exit_dp)
		new_state = UDS_DP_STATE_NONE;

	if (new_state != uds->dp_state) {
		dev_info(uds->dev, "change dp state form %d to %d\n", uds->dp_state, new_state);
		uds->dp_state = new_state;
	}
#endif
}

static int usb_dp_selector_switch_set(struct typec_switch_dev *sw,
			      enum typec_orientation orientation)
{
	struct usb_dp_selector *uds = typec_switch_get_drvdata(sw);
	struct typec_displayport_data dp_data = {};

	dev_info(uds->dev, "%s %d\n", __func__, orientation);

	mutex_lock(&uds->lock);

	switch (orientation) {
	case TYPEC_ORIENTATION_NONE:
		uds_set_mode(uds, UDS_MODE_NONE);
		/* Force to exit DP mode and disconnect HPD */
		if (uds->dp_state != UDS_DP_STATE_NONE) {
			dp_data.status |= DP_STATUS_EXIT_DP_MODE;
			uds_dp_status_update(uds, &dp_data);
		}
		break;
	case TYPEC_ORIENTATION_NORMAL:
		/* USB NORMAL TX1, DP TX2 */
		uds_set_mode(uds, UDS_MODE_USB_FRONT);
		break;
	case TYPEC_ORIENTATION_REVERSE:
		/* USB FLIP TX2, DP TX1 */
		uds_set_mode(uds, UDS_MODE_USB_BACK);
		break;
	default:
		break;
	}

	uds->orientation = orientation;

	mutex_unlock(&uds->lock);
	return 0;
}

/*
 * case
 * Pin Assignment C 4-lans
 * Pin Assignment E 4-lans
 * Pin Assignment D 2-lans
 * Pin Assignment F 2-lans
 */

static int usb_dp_selector_mux_set(struct typec_mux_dev *mux,
				struct typec_mux_state *state)
{
	struct usb_dp_selector *uds = typec_mux_get_drvdata(mux);
	struct typec_displayport_data *dp_data;
	int ret = 0;
	unsigned int svid;

	if (!state || !state->data) {
		dev_info(uds->dev, "%s data is NULL, reject.\n", __func__);
		return 0;
	}

	mutex_lock(&uds->lock);

	dp_data = state->data;
	svid = state->alt ? state->alt->svid : 0;

	dev_info(uds->dev, "%s: svid=0x%x, mode=%lu\n",
		__func__, svid, state->mode);
	dev_info(uds->dev, "%s: config=0x%x, status=0x%x\n",
		__func__, dp_data->conf, dp_data->status);

	if (svid == USB_TYPEC_DP_SID) {
		switch (state->mode) {
		/* 4-lanes */
		case TYPEC_DP_STATE_C:
		case TYPEC_DP_STATE_E:
			uds_set_mode(uds, (uds->orientation == TYPEC_ORIENTATION_NORMAL)
				? UDS_MODE_DP4L_FRONT : UDS_MODE_DP4L_BACK);
			break;
		/* 2-lanes */
		case TYPEC_DP_STATE_D:
		case TYPEC_DP_STATE_F:
			uds_set_mode(uds, (uds->orientation == TYPEC_ORIENTATION_NORMAL)
				? UDS_MODE_DP_FRONT : UDS_MODE_DP_BACK);
			break;
		default:
			break;
		}
	}

	uds_dp_status_update(uds, dp_data);

	mutex_unlock(&uds->lock);

	return ret;
}

static void check_hpd(struct work_struct *work)
{
	struct delayed_work *check_wk = to_delayed_work(work);
	struct usb_dp_selector *uds = container_of(check_wk,
					struct usb_dp_selector, check_wk);
	struct typec_displayport_data dp_data = {};

	mutex_lock(&uds->lock);
	if (uds->dp_state == UDS_DP_STATE_CONFIG) {
		dev_info(uds->dev, "%s: force hpd\n", __func__);
		dp_data.status |= DP_STATUS_HPD_STATE;
		uds_dp_status_update(uds, &dp_data);
	}
	mutex_unlock(&uds->lock);
}

static int usb_dp_selector_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct usb_dp_selector *uds;
	struct typec_switch_desc sw_desc = { };
	struct typec_mux_desc mux_desc = { };
	int ret;

	uds = devm_kzalloc(&pdev->dev, sizeof(*uds), GFP_KERNEL);
	if (!uds)
		return -ENOMEM;

	uds->dev = dev;

	uds->uds_base = devm_platform_ioremap_resource_byname(pdev, "usb_dp_reg");
	if (IS_ERR(uds->uds_base))
		return PTR_ERR(uds->uds_base);

	ret = device_property_read_u32(dev, "mediatek,uds-ver",
			&uds->uds_ver);

	if (ret) {
		uds->uds_ver = 1;
		dev_info(dev, "used default usb_dp selector reg version = %d\n", uds->uds_ver);
	} else {
		dev_info(dev, "uds-ver = %d\n", uds->uds_ver);
	}

	uds->dp_state = UDS_DP_STATE_NONE;
	uds->orientation = TYPEC_ORIENTATION_NONE;
	mutex_init(&uds->lock);

	INIT_DEFERRABLE_WORK(&uds->check_wk, check_hpd);

	/* Setting Switch callback */
	sw_desc.drvdata = uds;
	sw_desc.fwnode = dev->fwnode;
	sw_desc.set = usb_dp_selector_switch_set;

#if IS_ENABLED(CONFIG_MTK_USB_TYPEC_MUX)
	uds->sw = mtk_typec_switch_register(dev, &sw_desc);
#else
	uds->sw = typec_switch_register(dev, &sw_desc);
#endif
	if (IS_ERR(uds->sw)) {
		dev_info(dev, "error registering typec switch: %ld\n",
			PTR_ERR(uds->sw));
		return PTR_ERR(uds->sw);
	}

	/* Setting MUX callback */
	mux_desc.drvdata = uds;
	mux_desc.fwnode = dev->fwnode;
	mux_desc.set = usb_dp_selector_mux_set;
#if IS_ENABLED(CONFIG_MTK_USB_TYPEC_MUX)
	uds->mux = mtk_typec_mux_register(dev, &mux_desc);
#else
	uds->mux = typec_mux_register(dev, &mux_desc);
#endif
	if (IS_ERR(uds->mux)) {
		dev_info(dev, "error registering typec mux: %ld\n",
			PTR_ERR(uds->mux));
#if IS_ENABLED(CONFIG_MTK_USB_TYPEC_MUX)
			mtk_typec_switch_unregister(uds->sw);
#else
			typec_switch_unregister(uds->sw);
#endif
		return PTR_ERR(uds->mux);
	}

	platform_set_drvdata(pdev, uds);

	dev_info(dev, "probe done\n");
	return 0;
}

static void usb_dp_selector_remove(struct platform_device *pdev)
{
	struct usb_dp_selector *uds = platform_get_drvdata(pdev);

	mtk_typec_switch_unregister(uds->sw);
}

static const struct of_device_id usb_dp_selector_ids[] = {
	{.compatible = "mediatek,usb_dp_selector",},
	{},
};

static struct platform_driver usb_dp_selector_driver = {
	.driver = {
		.name = "usb_dp_selector",
		.of_match_table = usb_dp_selector_ids,
	},
	.probe = usb_dp_selector_probe,
	.remove = usb_dp_selector_remove,
};

module_platform_driver(usb_dp_selector_driver);

MODULE_DESCRIPTION("Type-C DP/USB selector");
MODULE_LICENSE("GPL v2");
