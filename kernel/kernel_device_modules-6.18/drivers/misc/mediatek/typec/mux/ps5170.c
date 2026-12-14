// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#include <linux/delay.h>
#include <linux/gpio.h>
#include <linux/i2c.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/notifier.h>
#include <linux/of_platform.h>
#include <linux/pinctrl/consumer.h>
#include <linux/platform_device.h>
#include <linux/usb/typec.h>
#include <linux/usb/typec_mux.h>
#include <linux/atomic.h>
#include <linux/interrupt.h>
#include <linux/regmap.h>
#include <linux/of_device.h>
#include <linux/arm-smccc.h>
#include <linux/soc/mediatek/mtk_sip_svc.h>
#include <linux/usb/typec_dp.h>

#if IS_ENABLED(CONFIG_MTK_USB_TYPEC_MUX)
#include "mux_switch.h"
#endif

#if IS_ENABLED(CONFIG_DEVICE_MODULES_USB_MTU3)
#include "mtu3.h"
#endif

#define SUSPEND_RESUME_TIMEOUT (HZ) /* 1s */

#define ps5170_ORIENTATION_NONE                 0x80

/* USB Only */
#define ps5170_ORIENTATION_NORMAL               0xc0
#define ps5170_ORIENTATION_FLIP                 0xd0
/* DP Only */
#define ps5170_ORIENTATION_NORMAL_DP            0xa0
#define ps5170_ORIENTATION_FLIP_DP              0xb0
/* USB + DP */
#define ps5170_ORIENTATION_NORMAL_USBDP         0xe0
#define ps5170_ORIENTATION_FLIP_USBDP           0xf0

/* PMIC Voter offset */
#define VS_VOTER_EN_LO 0x0
#define VS_VOTER_EN_LO_SET 0x1
#define VS_VOTER_EN_LO_CLR 0x2

enum redriver_smc_request {
	REDRIVER_SMC_PMIC_REQUEST = 4,
	REDRIVER_SMC_PMIC_RELEASE,
};

enum redriver_power_state {
	REDRIVER_DP_CONFIG = 0,
	REDRIVER_DISABLE,
};

/**
 * enum redriver_tx_eq - TX EQ register indices
 * @EQ0_TX: Register 0x50, bits [6:4]
 * @EQ1_TX: Register 0x5d, bits [6:4]
 * @EQ2_TX: Register 0x54, bits [7:4]
 * @TX_EQ_COUNT: Number of TX EQ settings
 */
enum redriver_tx_eq {
	EQ0_TX = 0,
	EQ1_TX,
	EQ2_TX,
	TX_EQ_COUNT
};

/**
 * enum redriver_rx_eq - RX EQ register indices
 * @EQ0_RX: Register 0x51, bits [6:4]
 * @DCCM: Register 0x77, bits [5:4]
 * @ITAIL: Register 0x78, bit [0] + 0x77, bits [7:6]
 * @EQ1_RX: Register 0x78, bits [7:5]
 * @EQ2_RX: Register 0x54, bits [3:0]
 * @RX_EQ_COUNT: Number of RX EQ settings
 */
enum redriver_rx_eq {
	EQ0_RX = 0,
	DCCM,
	ITAIL,
	EQ1_RX,
	EQ2_RX,
	RX_EQ_COUNT
};

/*
 * 0 init
 * 1 off mode
 * 2 USB only mode        NORMAL
 * 3 USB only mode        FLIP
 * 4 DP only mode 4-lane  NORMAL
 * 5 DP only mode 4-lane  FLIP
 * 6 DP 2 lane + USB mode NORMAL
 * 7 DP 2 lane + USB mode FLIP
 */

enum ps5170_mode {
	PS5170_MODE_INIT = 0,
	PS5170_MODE_NONE,
	PS5170_MODE_USB_FRONT,
	PS5170_MODE_USB_BACK,
	PS5170_MODE_DP4L_FRONT,
	PS5170_MODE_DP4L_BACK,
	PS5170_MODE_DP_FRONT,
	PS5170_MODE_DP_BACK,
};

/**
 * struct ps5170_eq_config - EQ configuration for PS5170
 * @tx_eq: TX EQ values
 * @tx_eq_tuning: TX EQ tuning enabled
 * @tx_gain: TX gain value
 * @rx_eq: RX EQ values
 * @rx_eq_tuning: RX EQ tuning enabled
 */
struct ps5170_eq_config {
	u32 tx_eq[TX_EQ_COUNT];
	bool tx_eq_tuning;
	u32 tx_gain;
	u32 rx_eq[RX_EQ_COUNT];
	bool rx_eq_tuning;
};

struct ps5170 {
	struct device *dev;
	struct i2c_client *i2c;
	struct typec_switch_dev *sw;
	struct typec_mux_dev *mux;
	struct pinctrl *pinctrl;
	struct pinctrl_state *enable;
	struct pinctrl_state *disable;
	struct mutex lock;
	enum typec_orientation orientation;
	struct work_struct reconfig_dp_work;
	struct workqueue_struct *wq;

	atomic_t in_sleep;

	/* pmic vs voter */
	struct regmap *vsv;
	u32 vsv_reg;
	u32 vsv_mask;
	u32 vsv_vers;

	struct ps5170_eq_config eq;

	uint8_t pin_assign;
	u8 polarity;
	bool is_dp;
	enum ps5170_mode current_mode;

#if IS_ENABLED(CONFIG_DEVICE_MODULES_USB_MTU3)
	struct ssusb_mtk *ssusb;
	struct notifier_block ssusb_nb;
	bool usb_sync_enabled;
	bool usb_on;
#endif
};

struct set_mode_work_data {
	struct ps5170 *ps;
	struct work_struct set_mode_work;
	enum ps5170_mode new_mode;
	bool free_work;
};

static void ps5170_smc_request(struct ps5170 *ps,
		enum redriver_power_state state)
{
	struct arm_smccc_res res;
	int op;

	dev_info(ps->dev, "%s state = %d\n", __func__, state);

	switch (state) {
	case REDRIVER_DP_CONFIG:
		op = REDRIVER_SMC_PMIC_REQUEST;
		break;
	case REDRIVER_DISABLE:
		op = REDRIVER_SMC_PMIC_RELEASE;
		break;
	default:
		return;
	}

	arm_smccc_smc(MTK_SIP_KERNEL_USB_CONTROL,
		op, 0, 0, 0, 0, 0, 0, &res);
}

static void ps5170_vsvoter_set(struct ps5170 *ps)
{
	u32 reg, msk, val;

	if (IS_ERR_OR_NULL(ps->vsv))
		return;

	/* write 1 to set and clr, update reg address */
	reg = ps->vsv_reg + VS_VOTER_EN_LO_SET;
	msk = ps->vsv_mask;
	val = ps->vsv_mask;

	regmap_update_bits(ps->vsv, reg, msk, val);
	dev_info(ps->dev, "%s set voter for vs\n", __func__);

}

static void ps5170_vsvoter_clr(struct ps5170 *ps)
{
	u32 reg, msk, val;

	if (IS_ERR_OR_NULL(ps->vsv))
		return;

	/* write 1 to set and clr, update reg address */
	reg = ps->vsv_reg + VS_VOTER_EN_LO_CLR;
	msk = ps->vsv_mask;
	val = ps->vsv_mask;

	regmap_update_bits(ps->vsv, reg, msk, val);
	dev_info(ps->dev, "%s clr voter for vs\n", __func__);

}

static int ps5170_vsvoter_of_property_parse(struct ps5170 *ps,
				struct device_node *dn)
{
	struct of_phandle_args args;
	struct platform_device *pdev;
	int ret;

	/* vs vote function is optional */
	if (!of_property_read_bool(dn, "mediatek,vs-voter"))
		return 0;

	ret = of_parse_phandle_with_fixed_args(dn,
		"mediatek,vs-voter", 3, 0, &args);
	if (ret)
		return ret;

	pdev = of_find_device_by_node(args.np->child);
	if (!pdev)
		return -ENODEV;

	ps->vsv = dev_get_regmap(pdev->dev.parent, NULL);
	if (!ps->vsv)
		return -ENODEV;

	ps->vsv_reg = args.args[0];
	ps->vsv_mask = args.args[1];
	ps->vsv_vers = args.args[2];
	dev_info(ps->dev, "vsv - reg:0x%x, mask:0x%x, version:%d\n",
		ps->vsv_reg, ps->vsv_mask, ps->vsv_vers);

	return PTR_ERR_OR_ZERO(ps->vsv);
}

/**
 * ps5170_driving_of_property_parse - Parse EQ/gain properties from device tree
 * @ps: PS5170 device context
 */
static void ps5170_driving_of_property_parse(struct ps5170 *ps)
{
	struct ps5170_eq_config *eq = &ps->eq;
	u32 tx_eq[TX_EQ_COUNT];

	if (!device_property_read_u32_array(ps->dev, "mediatek,tx-eq-value",
					   eq->tx_eq, TX_EQ_COUNT)) {
		eq->tx_eq_tuning = true;
	} else if (!device_property_read_u32_array(ps->dev, "mediatek,tx-eq",
						  tx_eq, TX_EQ_COUNT)) {
		eq->tx_eq[EQ0_TX] = (tx_eq[EQ0_TX] >> 4) & 0x7;
		/* Old version of EQ2_TX is EQ1_TX */
		eq->tx_eq[EQ1_TX] = (tx_eq[EQ2_TX] >> 4) & 0xf;
		/* Old version of EQ1_TX is EQ2_TX */
		eq->tx_eq[EQ2_TX] = (tx_eq[EQ1_TX] >> 4) & 0x7;
		eq->tx_eq_tuning = true;
	}

	if (eq->tx_eq_tuning)
		dev_info(ps->dev, "EQ0_TX=0x%x EQ1_TX=0x%x EQ2_TX=0x%x\n",
			eq->tx_eq[EQ0_TX], eq->tx_eq[EQ1_TX],
			eq->tx_eq[EQ2_TX]);

	if (!device_property_read_u32(ps->dev, "mediatek,tx-gain-value",
				     &eq->tx_gain))
		dev_info(ps->dev, "GAIN_TX=0x%x\n", eq->tx_gain);

	if (!device_property_read_u32_array(ps->dev, "mediatek,rx-eq-value",
					   eq->rx_eq, RX_EQ_COUNT)) {
		eq->rx_eq_tuning = true;
		dev_info(ps->dev, "EQ0_RX=0x%x DCCM=0x%x ITAIL=0x%x EQ1_RX=0x%x EQ2_RX=0x%x\n",
			eq->rx_eq[EQ0_RX], eq->rx_eq[DCCM], eq->rx_eq[ITAIL],
			eq->rx_eq[EQ1_RX], eq->rx_eq[EQ2_RX]);
	}
}

/**
 * ps5170_write_eq - Write EQ value to register with mask
 * @ps: PS5170 device context
 * @reg: Register address
 * @mask: Bit mask
 * @value: Value to write
 */
static void ps5170_write_eq(struct ps5170 *ps, int reg, u8 mask, u8 value)
{
	int data;

	data = i2c_smbus_read_byte_data(ps->i2c, reg);
	if (data < 0) {
		dev_info(ps->dev, "%s: i2c error\n", __func__);
		return;
	}
	data = (data & ~mask) | (value & mask);
	i2c_smbus_write_byte_data(ps->i2c, reg, data);
}

/**
 * ps5170_apply_tx_eq - Apply TX EQ settings to hardware
 * @ps: PS5170 device context
 */
static void ps5170_apply_tx_eq(struct ps5170 *ps)
{
	struct ps5170_eq_config *eq = &ps->eq;

	if (!eq->tx_eq_tuning)
		return;

	ps5170_write_eq(ps, 0x50, 0x70, (eq->tx_eq[EQ0_TX] << 4));
	ps5170_write_eq(ps, 0x5d, 0x70, (eq->tx_eq[EQ1_TX] << 4));
	ps5170_write_eq(ps, 0x54, 0xf0, (eq->tx_eq[EQ2_TX] << 4));
}

/**
 * ps5170_apply_tx_gain - Apply TX gain setting to hardware
 * @ps: PS5170 device context
 */
static void ps5170_apply_tx_gain(struct ps5170 *ps)
{
	struct ps5170_eq_config *eq = &ps->eq;

	ps5170_write_eq(ps, 0x5c, 0x01, eq->tx_gain);
}

/**
 * ps5170_apply_rx_eq - Apply RX EQ settings to hardware
 * @ps: PS5170 device context
 */
static void ps5170_apply_rx_eq(struct ps5170 *ps)
{
	struct ps5170_eq_config *eq = &ps->eq;

	if (!eq->rx_eq_tuning)
		return;

	ps5170_write_eq(ps, 0x51, 0x86, 0x86);
	ps5170_write_eq(ps, 0x51, 0x70, (eq->rx_eq[EQ0_RX] << 4));
	ps5170_write_eq(ps, 0x77, 0x30, (eq->rx_eq[DCCM] << 4));
	ps5170_write_eq(ps, 0x77, 0xc0, ((eq->rx_eq[ITAIL] & 0x3) << 6));
	ps5170_write_eq(ps, 0x78, 0x01, ((eq->rx_eq[ITAIL] & 0x4) >> 2));
	ps5170_write_eq(ps, 0x78, 0xe0, (eq->rx_eq[EQ1_RX] << 5));
	ps5170_write_eq(ps, 0x54, 0x0f, (eq->rx_eq[EQ2_RX] << 0));
}

/**
 * parse_hex_values - Parse space-separated hex values from buffer
 * @buf: Input buffer
 * @values: Output array
 * @num_values: Number of values to parse
 *
 * Returns 0 on success, negative error code on failure.
 */
static int parse_hex_values(const char *buf, u32 *values, int num_values)
{
	char *input, *token;
	int i;

	input = kstrdup(buf, GFP_KERNEL);
	if (!input)
		return -ENOMEM;

	/* Start parsing the hex values. */
	for (i = 0; i < num_values; i++) {
		token = strsep(&input, " ");
		if (!token || kstrtouint(token, 16, &values[i])) {
			kfree(input);
			return -EINVAL;
		}
	}

	token = strsep(&input, " ");
	kfree(input);

	return token ? -EINVAL : 0;
}

static ssize_t tx_eq_store(struct device *dev,
			   struct device_attribute *attr,
			   const char *buf, size_t count)
{
	struct ps5170 *ps = dev_get_drvdata(dev);
	struct ps5170_eq_config *eq = &ps->eq;
	u32 val[TX_EQ_COUNT];
	int ret, i;

	ret = parse_hex_values(buf, val, TX_EQ_COUNT);
	if (ret)
		return ret;

	for (i = 0; i < TX_EQ_COUNT; i++)
		eq->tx_eq[i] = (u8)(val[i] & 0xff);

	eq->tx_eq_tuning = true;
	ps5170_apply_tx_eq(ps);

	return count;
}

static ssize_t tx_eq_show(struct device *dev,
			  struct device_attribute *attr,
			  char *buf)
{
	struct ps5170 *ps = dev_get_drvdata(dev);
	struct ps5170_eq_config *eq = &ps->eq;
	ssize_t len = 0;

	if (eq->tx_eq_tuning) {
		len = sysfs_emit(buf, "EQ0_TX=0x%x EQ1_TX=0x%x EQ2_TX=0x%x\n",
				 eq->tx_eq[EQ0_TX], eq->tx_eq[EQ1_TX],
				 eq->tx_eq[EQ2_TX]);
	} else {
		len = sysfs_emit(buf, "Use default value\n");
	}

	len += sysfs_emit_at(buf, len, "0x50=0x%x 0x5d=0x%x 0x54=0x%x\n",
			     i2c_smbus_read_byte_data(ps->i2c, 0x50),
			     i2c_smbus_read_byte_data(ps->i2c, 0x5d),
			     i2c_smbus_read_byte_data(ps->i2c, 0x54));

	return len;
}
static DEVICE_ATTR_RW(tx_eq);

static ssize_t tx_gain_store(struct device *dev,
			     struct device_attribute *attr,
			     const char *buf, size_t count)
{
	struct ps5170 *ps = dev_get_drvdata(dev);
	struct ps5170_eq_config *eq = &ps->eq;
	u8 val;

	if (kstrtou8(buf, 0, &val))
		return -EINVAL;

	eq->tx_gain = val & 0x1;
	ps5170_apply_tx_gain(ps);

	return count;
}

static ssize_t tx_gain_show(struct device *dev,
			    struct device_attribute *attr,
			    char *buf)
{
	struct ps5170 *ps = dev_get_drvdata(dev);
	struct ps5170_eq_config *eq = &ps->eq;
	ssize_t len = 0;

	len = sysfs_emit(buf, "GAIN_TX=0x%x\n", eq->tx_gain);
	len += sysfs_emit_at(buf, len, "0x5c=0x%x\n",
			     i2c_smbus_read_byte_data(ps->i2c, 0x5c));

	return len;
}
static DEVICE_ATTR_RW(tx_gain);

static ssize_t rx_eq_store(struct device *dev,
			   struct device_attribute *attr,
			   const char *buf, size_t count)
{
	struct ps5170 *ps = dev_get_drvdata(dev);
	struct ps5170_eq_config *eq = &ps->eq;
	u32 val[RX_EQ_COUNT];
	int ret, i;

	ret = parse_hex_values(buf, val, RX_EQ_COUNT);
	if (ret)
		return ret;

	for (i = 0; i < RX_EQ_COUNT; i++)
		eq->rx_eq[i] = (u8)(val[i] & 0xff);

	eq->rx_eq_tuning = true;
	ps5170_apply_rx_eq(ps);

	return count;
}

static ssize_t rx_eq_show(struct device *dev,
			  struct device_attribute *attr,
			  char *buf)
{
	struct ps5170 *ps = dev_get_drvdata(dev);
	struct ps5170_eq_config *eq = &ps->eq;
	ssize_t len = 0;

	if (eq->rx_eq_tuning) {
		len = sysfs_emit(buf, "EQ0_RX=0x%x DCCM=0x%x ITAIL=0x%x EQ1_RX=0x%x EQ2_RX=0x%x\n",
				 eq->rx_eq[EQ0_RX], eq->rx_eq[DCCM], eq->rx_eq[ITAIL],
				 eq->rx_eq[EQ1_RX], eq->rx_eq[EQ2_RX]);
	} else {
		len = sysfs_emit(buf, "Use default value\n");
	}

	len += sysfs_emit_at(buf, len, "0x51=0x%x 0x77=0x%x 0x78=0x%x 0x54=0x%x\n",
			     i2c_smbus_read_byte_data(ps->i2c, 0x51),
			     i2c_smbus_read_byte_data(ps->i2c, 0x77),
			     i2c_smbus_read_byte_data(ps->i2c, 0x78),
			     i2c_smbus_read_byte_data(ps->i2c, 0x54));

	return len;
}
static DEVICE_ATTR_RW(rx_eq);

static struct attribute *ps5170_attrs[] = {
	&dev_attr_tx_eq.attr,
	&dev_attr_tx_gain.attr,
	&dev_attr_rx_eq.attr,
	NULL
};

static const struct attribute_group ps5170_group = {
	.attrs = ps5170_attrs,
};

static int ps5170_init(struct ps5170 *ps)
{
	/* Configure PS5170 redriver */

	i2c_smbus_write_byte_data(ps->i2c, 0x9d, 0x80);
	/* add a delay */
	mdelay(20);
	i2c_smbus_write_byte_data(ps->i2c, 0x9d, 0x00);
	/* auto power down */
	i2c_smbus_write_byte_data(ps->i2c, 0x40, 0x80);
	/* Force AUX RX data reverse */
	i2c_smbus_write_byte_data(ps->i2c, 0x9F, 0x02);
	/* Fine tune LFPS swing */
	/* i2c_smbus_write_byte_data(ps->i2c, 0x8d, 0x01); */
	/* Fine tune LFPS swing */
	/* i2c_smbus_write_byte_data(ps->i2c, 0x90, 0x01); */
	i2c_smbus_write_byte_data(ps->i2c, 0x51, 0x87);
	i2c_smbus_write_byte_data(ps->i2c, 0x50, 0x20);
	i2c_smbus_write_byte_data(ps->i2c, 0x54, 0x11);
	i2c_smbus_write_byte_data(ps->i2c, 0x5d, 0x66);
	i2c_smbus_write_byte_data(ps->i2c, 0x52, 0x20);
	i2c_smbus_write_byte_data(ps->i2c, 0x55, 0x00);
	i2c_smbus_write_byte_data(ps->i2c, 0x56, 0x00);
	i2c_smbus_write_byte_data(ps->i2c, 0x57, 0x00);
	i2c_smbus_write_byte_data(ps->i2c, 0x58, 0x00);
	i2c_smbus_write_byte_data(ps->i2c, 0x59, 0x00);
	i2c_smbus_write_byte_data(ps->i2c, 0x5a, 0x00);
	i2c_smbus_write_byte_data(ps->i2c, 0x5b, 0x00);
	i2c_smbus_write_byte_data(ps->i2c, 0x5e, 0x06);
	i2c_smbus_write_byte_data(ps->i2c, 0x5f, 0x00);
	i2c_smbus_write_byte_data(ps->i2c, 0x60, 0x00);
	i2c_smbus_write_byte_data(ps->i2c, 0x61, 0x03);
	i2c_smbus_write_byte_data(ps->i2c, 0x65, 0x40);
	i2c_smbus_write_byte_data(ps->i2c, 0x66, 0x00);
	i2c_smbus_write_byte_data(ps->i2c, 0x67, 0x03);
	i2c_smbus_write_byte_data(ps->i2c, 0x75, 0x0C);
	i2c_smbus_write_byte_data(ps->i2c, 0x77, 0x00);
	i2c_smbus_write_byte_data(ps->i2c, 0x78, 0x7C);

	/* apply tx eq, gain, and rx eq settings */
	ps5170_apply_tx_eq(ps);
	ps5170_apply_tx_gain(ps);
	ps5170_apply_rx_eq(ps);

	return 0;
}

static bool is_dp_mode(enum ps5170_mode mode)
{
	return (mode == PS5170_MODE_DP_FRONT || mode == PS5170_MODE_DP_BACK ||
		mode == PS5170_MODE_DP4L_FRONT || mode == PS5170_MODE_DP4L_BACK);
}

static void ps5170_dp_disable(struct ps5170 *ps)
{
	dev_info(ps->dev, "%s Disable DP\n", __func__);
	/* switch off */
	i2c_smbus_write_byte_data(ps->i2c, 0x40, 0x80);
	/* Disable AUX channel */
	i2c_smbus_write_byte_data(ps->i2c, 0xa0, 0x02);
	/* HPD low */
	i2c_smbus_write_byte_data(ps->i2c, 0xa1, 0x00);
	mdelay(10);
	/* Release PMIC LPM Request */
	ps5170_smc_request(ps, REDRIVER_DISABLE);
}

static void ps5170_dp_enable(struct ps5170 *ps, enum ps5170_mode mode)
{
	dev_info(ps->dev, "%s Enable DP %d\n", __func__, mode);
	/* Request PMIC LPM resource */
	ps5170_smc_request(ps, REDRIVER_DP_CONFIG);

	switch (mode) {
	case PS5170_MODE_DP4L_FRONT:
		/* DP Only mode 4-lane */
		i2c_smbus_write_byte_data(ps->i2c, 0x40, ps5170_ORIENTATION_NORMAL_DP);
		break;
	case PS5170_MODE_DP4L_BACK:
		/* DP Only mode 4-lane */
		i2c_smbus_write_byte_data(ps->i2c, 0x40, ps5170_ORIENTATION_FLIP_DP);
		break;
	case PS5170_MODE_DP_FRONT:
		/*  DP 2 lane + USB mode */
		i2c_smbus_write_byte_data(ps->i2c, 0x40, ps5170_ORIENTATION_NORMAL_USBDP);
		break;
	case PS5170_MODE_DP_BACK:
		/*  DP 2 lane + USB mode */
		i2c_smbus_write_byte_data(ps->i2c, 0x40, ps5170_ORIENTATION_FLIP_USBDP);
		break;
	default:
		break;
	}

	/* Enable AUX channel */
	i2c_smbus_write_byte_data(ps->i2c, 0xa0, 0x00);
	/* HPD */
	i2c_smbus_write_byte_data(ps->i2c, 0xa1, 0x04);
}

static void ps5170_set_mode_work(struct work_struct *work)
{
	struct set_mode_work_data *work_data =
		container_of(work, struct set_mode_work_data, set_mode_work);
	struct ps5170 *ps = work_data->ps;
	enum ps5170_mode current_mode, new_mode;
	bool do_free_work;
	unsigned long timeout;

	new_mode = work_data->new_mode;
	current_mode = ps->current_mode;
	do_free_work = work_data->free_work;

	dev_info(ps->dev, "%s from %d to %d\n", __func__, current_mode, new_mode);

	if (current_mode == new_mode)
		goto same_mode;

	timeout = jiffies + SUSPEND_RESUME_TIMEOUT;

	while (time_before(jiffies, timeout)) {
		if (!atomic_read(&ps->in_sleep))
			break;
		dev_info(ps->dev, "wait for suspend/resume complete\n");
		msleep(20);
	}

	/* power on first when mode switch to on */
	if (current_mode == PS5170_MODE_NONE && new_mode != PS5170_MODE_NONE) {
		/* vote vs to enable */
		ps5170_vsvoter_set(ps);
		mdelay(10);
		/* switch on */
		if (ps->enable) {
			pinctrl_select_state(ps->pinctrl, ps->enable);
			mdelay(20);
		}
		ps5170_init(ps);
	}

	/* apply usb mode and dp mode setting */
	if (new_mode == PS5170_MODE_USB_FRONT)
		i2c_smbus_write_byte_data(ps->i2c, 0x40,
			ps5170_ORIENTATION_NORMAL);
	else if (new_mode == PS5170_MODE_USB_BACK)
		i2c_smbus_write_byte_data(ps->i2c, 0x40,
			ps5170_ORIENTATION_FLIP);
	else if (is_dp_mode(new_mode))
		ps5170_dp_enable(ps, new_mode);

	/* power off when mode switch to off */
	if (current_mode != PS5170_MODE_NONE && new_mode == PS5170_MODE_NONE) {
		/* apply dp off first */
		if (is_dp_mode(current_mode))
			ps5170_dp_disable(ps);

		/* switch off */
		i2c_smbus_write_byte_data(ps->i2c, 0x40, 0x80);
		if (ps->disable)
			pinctrl_select_state(ps->pinctrl, ps->disable);
		mdelay(10);
		/* vote vs to disable  */
		ps5170_vsvoter_clr(ps);
	}

	ps->current_mode = new_mode;

same_mode:
	if (do_free_work)
		kfree(work_data);
}

static void ps5170_set_mode(struct ps5170 *ps, enum ps5170_mode mode, bool sync)
{
	struct set_mode_work_data *work_data;

	work_data = kzalloc(sizeof(struct set_mode_work_data), GFP_ATOMIC);
	if (!work_data)
		return;

	INIT_WORK(&work_data->set_mode_work, ps5170_set_mode_work);

	work_data->ps = ps;
	work_data->new_mode = mode;
	work_data->free_work = !sync;
	queue_work(ps->wq, &work_data->set_mode_work);

	if (sync) {
		flush_work(&work_data->set_mode_work);
		kfree(work_data);
	}
}

static int ps5170_switch_set(struct typec_switch_dev *sw,
		enum typec_orientation orientation)
{
	struct ps5170 *ps = typec_switch_get_drvdata(sw);

	dev_info(ps->dev, "%s %d\n", __func__, orientation);

	mutex_lock(&ps->lock);

	switch (orientation) {
	case TYPEC_ORIENTATION_NONE:
		ps5170_set_mode(ps, PS5170_MODE_NONE, true);
		ps->pin_assign = 0;
		ps->is_dp = false;
		break;
	case TYPEC_ORIENTATION_NORMAL:
		if (ps->usb_on)
			ps5170_set_mode(ps, PS5170_MODE_USB_FRONT, false);
		break;
	case TYPEC_ORIENTATION_REVERSE:
		if (ps->usb_on)
			ps5170_set_mode(ps, PS5170_MODE_USB_BACK, false);
		break;
	default:
		break;
	}

	ps->orientation = orientation;
	mutex_unlock(&ps->lock);
	return 0;
}

/*
 * case
 * Pin Assignment C 4-lans
 * Pin Assignment E 4-lans
 * Pin Assignment D 2-lans
 * Pin Assignment F 2-lans
 */

static void ps5170_reconfig_dp_work(struct work_struct *data)
{
	struct ps5170 *ps = container_of(data, struct ps5170, reconfig_dp_work);

	dev_info(ps->dev, "Reconfig DP channel, pin_assign = %d, polarity = %d.\n",
		ps->pin_assign, ps->orientation);

	mutex_lock(&ps->lock);

	switch (ps->pin_assign) {
	case TYPEC_DP_STATE_C:
	case TYPEC_DP_STATE_E:
		/* Set mode to none first to reset the state */
		ps5170_set_mode(ps, PS5170_MODE_NONE, false);
		ps5170_set_mode(ps, (ps->orientation == TYPEC_ORIENTATION_NORMAL)
			? PS5170_MODE_DP4L_FRONT : PS5170_MODE_DP4L_BACK, false);
		break;
	case TYPEC_DP_STATE_D:
	case TYPEC_DP_STATE_F:
		/* Set mode to none first to reset the state */
		ps5170_set_mode(ps, PS5170_MODE_NONE, false);
		ps5170_set_mode(ps, (ps->orientation == TYPEC_ORIENTATION_NORMAL)
			? PS5170_MODE_DP_FRONT : PS5170_MODE_DP_BACK, false);
		break;
	default:
		break;
	}

	mutex_unlock(&ps->lock);
}

static int ps5170_mux_set(struct typec_mux_dev *mux,
		struct typec_mux_state *state)
{
	struct ps5170 *ps = typec_mux_get_drvdata(mux);

	if (!state) {
		dev_info(ps->dev, "%s state is NULL, reject.\n", __func__);
		return 0;
	}

	mutex_lock(&ps->lock);

	if (state->alt && state->alt->svid == USB_TYPEC_DP_SID) {
		dev_info(ps->dev, "%s: state->mode=%lu\n", __func__, state->mode);

		switch (state->mode) {
		case TYPEC_DP_STATE_C:
		case TYPEC_DP_STATE_E:
			ps5170_set_mode(ps, (ps->orientation == TYPEC_ORIENTATION_NORMAL)
				? PS5170_MODE_DP4L_FRONT : PS5170_MODE_DP4L_BACK, false);
			break;
		case TYPEC_DP_STATE_D:
		case TYPEC_DP_STATE_F:
			ps5170_set_mode(ps, (ps->orientation == TYPEC_ORIENTATION_NORMAL)
				? PS5170_MODE_DP_FRONT : PS5170_MODE_DP_BACK, false);
			break;
		default:
			goto not_support;
		}

		ps->pin_assign = state->mode;
		ps->is_dp = true;
	}

not_support:
	mutex_unlock(&ps->lock);

	return 0;
}

#if IS_ENABLED(CONFIG_DEVICE_MODULES_USB_MTU3)
static int ssusb_power_notifier(struct notifier_block *nb,
		unsigned long event, void *data)
{
	struct ps5170 *ps = container_of(nb, struct ps5170, ssusb_nb);

	dev_info(ps->dev, "%s event: %lu, dp: %d\n", __func__, event, ps->is_dp);

	mutex_lock(&ps->lock);

	if (!ps->usb_sync_enabled || ps->is_dp)
		goto skip;

	switch (event) {
	case SSUSB_POWER_EVENT_ON:
		if  (ps->orientation == TYPEC_ORIENTATION_NORMAL)
			ps5170_set_mode(ps, PS5170_MODE_USB_FRONT, true);
		else if (ps->orientation == TYPEC_ORIENTATION_REVERSE)
			ps5170_set_mode(ps, PS5170_MODE_USB_BACK, true);
		ps->usb_on = true;
		break;
	case SSUSB_POWER_EVENT_OFF:
		if (ps->orientation == TYPEC_ORIENTATION_NORMAL ||
			ps->orientation == TYPEC_ORIENTATION_REVERSE)
			ps5170_set_mode(ps, PS5170_MODE_NONE, true);
		ps->usb_on = false;
		break;
	default:
		break;
	}

skip:
	mutex_unlock(&ps->lock);
	return NOTIFY_OK;
}

static int ssusb_power_notifier_init(struct ps5170 *ps)
{
	int ret = 0;

	/* set usb_on to true as default state */
	ps->usb_on = true;

	ps->usb_sync_enabled = of_property_read_bool(ps->dev->of_node, "enable-usb-sync");
	if (!ps->usb_sync_enabled)
		goto done;

	ps->ssusb = ssusb_get_drvdata(ps->dev);
	if (!ps->ssusb) {
		dev_info(ps->dev, "failed to get ssusb drvdata\n");
		ret = -EPROBE_DEFER;
		goto done;
	}

	ps->ssusb_nb.notifier_call = ssusb_power_notifier;
	ret = ssusb_power_register_notifier(ps->ssusb, &ps->ssusb_nb);
	if (ret < 0) {
		dev_info(ps->dev, "failed to register notifier for ssusb power\n");
		ps->ssusb_nb.notifier_call = NULL;
		goto done;
	}
	ps->usb_on = ssusb_is_power_on(ps->ssusb);
done:
	dev_info(ps->dev, "usb_sync_enabled: %d, ret: %d\n", ps->usb_sync_enabled, ret);
	return ret;
}
#endif

static int ps5170_pinctrl_init(struct ps5170 *ps)
{
	struct device *dev = ps->dev;
	int ret = 0;

	ps->pinctrl = devm_pinctrl_get(dev);
	if (IS_ERR(ps->pinctrl)) {
		ret = PTR_ERR(ps->pinctrl);
		dev_info(dev, "failed to get pinctrl, ret=%d\n", ret);
		return ret;
	}

	ps->enable = pinctrl_lookup_state(ps->pinctrl, "enable");
	if (IS_ERR(ps->enable)) {
		dev_info(dev, "Can *NOT* find enable\n");
		ps->enable = NULL;
	} else {
		dev_info(dev, "Find enable\n");
	}

	ps->disable = pinctrl_lookup_state(ps->pinctrl, "disable");
	if (IS_ERR(ps->disable)) {
		dev_info(dev, "Can *NOT* find disable\n");
		ps->disable = NULL;
	} else {
		dev_info(dev, "Find disable\n");
	}

	return ret;
}

static void ps5170_typec_state_replay(struct ps5170 *ps)
{
#if IS_ENABLED(CONFIG_MTK_USB_TYPEC_MUX)
	enum typec_orientation orientation;
	struct typec_mux_state state = {};

	if (!mtk_typec_switch_get(ps->dev, &orientation))
		ps5170_switch_set(ps->sw, orientation);

	if (!mtk_typec_mux_get(ps->dev, &state))
		ps5170_mux_set(ps->mux, &state);
#endif
}

static int ps5170_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct device_node *node = dev->of_node;
	struct typec_switch_desc sw_desc = { };
	struct typec_mux_desc mux_desc = { };
	struct ps5170 *ps;
	int ret = 0;

	ps = devm_kzalloc(dev, sizeof(*ps), GFP_KERNEL);
	if (!ps)
		return -ENOMEM;

	ps->i2c = client;
	ps->dev = dev;

	atomic_set(&ps->in_sleep, 0);
	ps->pin_assign = 0;
	ps->is_dp = false;

	ret = ps5170_vsvoter_of_property_parse(ps, node);
	if (ret)
		dev_info(dev, "failed to parse vsv property\n");

	ps5170_driving_of_property_parse(ps);

	mutex_init(&ps->lock);

	ret = ps5170_pinctrl_init(ps);
	if (ret < 0)
		return ret;

	ps->wq = create_singlethread_workqueue("ps5170_wq");
	if (!ps->wq) {
		dev_err(dev, "failed to create workqueue\n");
		return -ENOMEM;
	}
	INIT_WORK(&ps->reconfig_dp_work, ps5170_reconfig_dp_work);

	i2c_set_clientdata(client, ps);

	ps5170_set_mode(ps, PS5170_MODE_NONE, true);

#if IS_ENABLED(CONFIG_DEVICE_MODULES_USB_MTU3)
	ret = ssusb_power_notifier_init(ps);
	if (ret == -EPROBE_DEFER)
		goto err_destroy_wq;
#endif

	/* Setting Switch callback */
	sw_desc.drvdata = ps;
	sw_desc.fwnode = dev->fwnode;
	sw_desc.set = ps5170_switch_set;
#if IS_ENABLED(CONFIG_MTK_USB_TYPEC_MUX)
	ps->sw = mtk_typec_switch_register(dev, &sw_desc);
#else
	ps->sw = typec_switch_register(dev, &sw_desc);
#endif
	if (IS_ERR(ps->sw)) {
		dev_info(dev, "error registering typec switch: %ld\n",
			PTR_ERR(ps->sw));
		ret = PTR_ERR(ps->sw);
		goto err_unregister_notifier;
	}

	/* Setting MUX callback */
	mux_desc.drvdata = ps;
	mux_desc.fwnode = dev->fwnode;
	mux_desc.set = ps5170_mux_set;
#if IS_ENABLED(CONFIG_MTK_USB_TYPEC_MUX)
	ps->mux = mtk_typec_mux_register(dev, &mux_desc);
#else
	ps->mux = typec_mux_register(dev, &mux_desc);
#endif
	if (IS_ERR(ps->mux)) {
		dev_info(dev, "error registering typec mux: %ld\n",
			PTR_ERR(ps->mux));
		ret = PTR_ERR(ps->mux);
		goto err_unregister_sw;
	}

	ps5170_typec_state_replay(ps);

	ret = devm_device_add_group(ps->dev, &ps5170_group);
	if (ret)
		dev_info(ps->dev, "error creating sysfs attributes\n");

	dev_info(dev, "probe done\n");
	return 0;

err_unregister_sw:
#if IS_ENABLED(CONFIG_MTK_USB_TYPEC_MUX)
	mtk_typec_switch_unregister(ps->sw);
#else
	typec_switch_unregister(ps->sw);
#endif
err_unregister_notifier:
#if IS_ENABLED(CONFIG_DEVICE_MODULES_USB_MTU3)
	if (ps->ssusb && ps->ssusb_nb.notifier_call)
		ssusb_power_unregister_notifier(ps->ssusb, &ps->ssusb_nb);
#endif
err_destroy_wq:
	flush_workqueue(ps->wq);
	destroy_workqueue(ps->wq);
	return ret;
}

static void ps5170_remove(struct i2c_client *client)
{
	struct ps5170 *ps = i2c_get_clientdata(client);

#if IS_ENABLED(CONFIG_DEVICE_MODULES_USB_MTU3)
	if (ps->ssusb && ps->ssusb_nb.notifier_call)
		ssusb_power_unregister_notifier(ps->ssusb, &ps->ssusb_nb);
#endif

#if IS_ENABLED(CONFIG_MTK_USB_TYPEC_MUX)
	mtk_typec_mux_unregister(ps->mux);
	mtk_typec_switch_unregister(ps->sw);
#else
	typec_mux_unregister(ps->mux);
	typec_switch_unregister(ps->sw);
#endif

	flush_workqueue(ps->wq);
	destroy_workqueue(ps->wq);

}

static int __maybe_unused ps5170_suspend(struct device *dev)
{
	struct i2c_client *i2c = to_i2c_client(dev);

	if (device_may_wakeup(dev))
		enable_irq_wake(i2c->irq);
	return 0;
}

static int __maybe_unused ps5170_resume(struct device *dev)
{
	struct i2c_client *i2c = to_i2c_client(dev);
	struct ps5170 *ps = i2c_get_clientdata(i2c);

	if (device_may_wakeup(dev))
		disable_irq_wake(i2c->irq);

	/* Clear in_sleep flag now that I2C bus is ready.
	 * This allows any pending operations to proceed safely.
	 */
	atomic_set(&ps->in_sleep, 0);

	/* Perform I2C operations here after I2C bus is fully resumed */
	if (ps->pin_assign) {
		pinctrl_select_state(ps->pinctrl, ps->enable);
		schedule_work(&ps->reconfig_dp_work);
	} else {
		/* pull high en pin to enter normal mode if connected */
		if (ps->usb_on && (ps->orientation == TYPEC_ORIENTATION_NORMAL ||
			ps->orientation == TYPEC_ORIENTATION_REVERSE))
			pinctrl_select_state(ps->pinctrl, ps->enable);
		else
			pinctrl_select_state(ps->pinctrl, ps->disable);
	}

	return 0;
}

static int ps5170_suspend_noirq(struct device *dev)
{
	struct i2c_client *i2c = to_i2c_client(dev);
	struct ps5170 *ps = i2c_get_clientdata(i2c);

	atomic_set(&ps->in_sleep, 1);

	/* pull low en pin to enter deep idle mode */
	pinctrl_select_state(ps->pinctrl, ps->disable);
	return 0;
}

static int ps5170_resume_noirq(struct device *dev)
{
	/* Don't clear in_sleep flag here. It will be cleared in
	 * ps5170_resume() after I2C bus is fully resumed.
	 * This prevents any I2C operations from being attempted
	 * before the I2C bus controller is ready.
	 */
	return 0;
}

static const struct dev_pm_ops ps5170_pm_ops = {
	SET_SYSTEM_SLEEP_PM_OPS(ps5170_suspend, ps5170_resume)
	SET_NOIRQ_SYSTEM_SLEEP_PM_OPS(ps5170_suspend_noirq,
				      ps5170_resume_noirq)
};

static const struct i2c_device_id ps5170_table[] = {
	{ "ps5170" },
	{ }
};
MODULE_DEVICE_TABLE(i2c, ps5170_table);

static const struct of_device_id ps5170_of_match[] = {
	{.compatible = "parade,ps5170"},
	{ },
};
MODULE_DEVICE_TABLE(of, ps5170_of_match);

static struct i2c_driver ps5170_driver = {
	.driver = {
		.name = "ps5170",
		.pm = &ps5170_pm_ops,
		.of_match_table = ps5170_of_match,
	},
	.probe = ps5170_probe,
	.remove	= ps5170_remove,
	.id_table = ps5170_table,
};
module_i2c_driver(ps5170_driver);

MODULE_DESCRIPTION("ps5170 Type-C Redriver");
MODULE_LICENSE("GPL v2");
