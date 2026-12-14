// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <linux/backlight.h>
#include <drm/drm_mipi_dsi.h>
#include <drm/drm_panel.h>
#include <drm/drm_modes.h>
#include <linux/delay.h>
#include <drm/drm_connector.h>
#include <drm/drm_device.h>

#include <linux/gpio/consumer.h>
#include <linux/regulator/consumer.h>
#include "../../../misc/mediatek/gate_ic/gate_i2c.h"

#include <video/mipi_display.h>
#include <video/of_videomode.h>
#include <video/videomode.h>

#include <linux/module.h>
#include <linux/of_platform.h>
#include <linux/of_graph.h>
#include <linux/platform_device.h>

#define CONFIG_MTK_PANEL_EXT
#if defined(CONFIG_MTK_PANEL_EXT)
#include "../mediatek/mediatek_v2/mtk_panel_ext.h"
#include "../mediatek/mediatek_v2/mtk_drm_graphics_base.h"
#endif

#ifdef CONFIG_MTK_ROUND_CORNER_SUPPORT
#include "../mediatek/mediatek_v2/mtk_corner_pattern/mtk_data_hw_roundedpattern.h"
#endif

#include "panel-nt37708-alpha-cmd-cpd2454.h"

#define lcm_err(fmt, ...) \
	pr_info("lcm_err: %s(%d): " fmt,  __func__, __LINE__, ##__VA_ARGS__)

#define lcm_info(fmt, ...) \
	pr_info("lcm_info: %s(%d): " fmt, __func__, __LINE__, ##__VA_ARGS__)

#define lcm_dcs_write_seq_static(ctx, seq...) \
({\
	static const u8 d[] = { seq };\
	lcm_dcs_write(ctx, d, ARRAY_SIZE(d));\
})

static struct mtk_panel_params ext_params[MODE_NUM];

#ifdef CONFIG_MTK_RES_SWITCH_ON_AP
static enum RES_SWITCH_TYPE res_switch_type = RES_SWITCH_NO_USE;
#endif

#ifdef SPR_IN_SWICTH_ENABLE
static bool panel_spr_enable;
#endif

#define MTK_EVB_BOARD_KEEP_POWER_ON

struct lcm {
	struct device *dev;
	struct drm_panel panel;
	struct backlight_device *backlight;
	//struct gpio_desc *bias_pos, *bias_neg;
	struct gpio_desc *reset_gpio;
	struct gpio_desc *vddr_gpio;
	//struct gpio_desc *vddi_gpio;
	//struct gpio_desc *ason_0p8_gpio;
	//struct gpio_desc *ason_1p8_gpio;
	//struct gpio_desc *ason_1p2_gpio;
	//struct gpio_desc *ccm_1p2_gpio;

	//struct regulator *oled_vddi;
	//struct regulator *oled_vci;
	struct regulator *vci_supply;
	struct regulator *vddi_supply;

	bool prepared;
	bool enabled;

	unsigned int gate_ic;

	struct drm_display_mode *m;
	int error;
	bool readback_flag;

	u32 dvv; // only support dv2 & dv3
};

static inline struct lcm *panel_to_lcm(struct drm_panel *panel)
{
	return container_of(panel, struct lcm, panel);
}

static void lcm_dcs_write(struct lcm *ctx, const void *data, size_t len)
{
	struct mipi_dsi_device *dsi = to_mipi_dsi_device(ctx->dev);
	ssize_t ret;
	char *addr;

	if (ctx->error < 0)
		return;

	addr = (char *)data;
	if ((int)*addr < 0xB0)
		ret = mipi_dsi_dcs_write_buffer(dsi, data, len);
	else
		ret = mipi_dsi_generic_write(dsi, data, len);
	if (ret < 0) {
		pr_info("error %zd writing seq: %ph\n", ret, data);
		ctx->error = ret;
	}
}

inline void push_table(struct lcm *ctx, struct LCD_setting_table *table,
	unsigned int count, unsigned char force_update)
{
	unsigned int i;
	char delay_ms;

	for (i = 0; i < count; i++) {
		if (!table[i].count) {
			delay_ms = table[i].para_list[0];
			lcm_info("delay %dms(max 255ms once)\n", delay_ms);
			usleep_range(delay_ms * 1000, delay_ms * 1000 + 100);
		} else {
			lcm_dcs_write(ctx, &table[i].para_list,
					table[i].count);
		}
	}
}

inline void push_table_cmdq(struct mtk_dsi *dsi, dcs_write_gce cb, void *handle, struct LCD_setting_table *table,
		unsigned int count, unsigned char force_update)
{
	unsigned int i;

	for (i = 0; i < count; i++)
		cb(dsi, handle, &table[i].para_list, table[i].count);

}

#ifdef PANEL_SUPPORT_READBACK
static int lcm_dcs_read(struct lcm *ctx, u8 cmd, void *data, size_t len)
{
	struct mipi_dsi_device *dsi = to_mipi_dsi_device(ctx->dev);
	ssize_t ret;

	if (ctx->error < 0)
		return 0;

	ret = mipi_dsi_dcs_read(dsi, cmd, data, len);
	if (ret < 0) {
		lcm_err("error %d reading dcs seq:(%#x)\n", ret, cmd);
		ctx->error = ret;
	}

	return ret;
}

static void lcm_panel_get_data(struct lcm *ctx)
{
	u8 buffer[3] = {0};
	static int ret;

	if (ret == 0) {
		ret = lcm_dcs_read(ctx, 0x0A, buffer, 1);
		lcm_info("return %d data(0x%08x) to dsi engine\n",
			 ret, buffer[0] | (buffer[1] << 8));
	}
}
#endif

static int get_mode_enum(struct drm_display_mode *m)
{
	int ret = 0, m_vrefresh = 0;

	if (m == NULL) {
		lcm_info("%s display mode is null\n", __func__);
		return -1;
	}

	m_vrefresh = drm_mode_vrefresh(m);
	if (m_vrefresh == 120)
		ret = FHD_120_360TE;
	else if (m_vrefresh == 60)
		ret = FHD_60_360TE;
	else if (m_vrefresh == 90)
		ret = FHD_90_360TE;
	else
		lcm_info("Invalid fps\n");
	return ret;
}

static int lcm_panel_power_regulator_init(struct device *dev, struct lcm *ctx)
{
	int ret = 0;

	ctx->reset_gpio = devm_gpiod_get(ctx->dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(ctx->reset_gpio)) {
		pr_info("%s: cannot get reset-gpios %ld\n",
			__func__, PTR_ERR(ctx->reset_gpio));
		return PTR_ERR(ctx->reset_gpio);
	}

#ifndef MTK_EVB_BOARD_KEEP_POWER_ON
	ctx->vddr_gpio = devm_gpiod_get_index(ctx->dev, "vddr", 0, GPIOD_OUT_HIGH);
	if (IS_ERR(ctx->vddr_gpio)) {
		pr_info("%s: cannot get vddr_gpio %ld\n",
			__func__, PTR_ERR(ctx->vddr_gpio));
		return PTR_ERR(ctx->vddr_gpio);
	}
	devm_gpiod_put(ctx->dev, ctx->vddr_gpio);

	ctx->vddi_supply = devm_regulator_get_optional(dev, "vddi");
	if (IS_ERR(ctx->vci_supply)) {
		lcm_err("cannot get vci_supply %ld\n", PTR_ERR(ctx->vci_supply));
		return PTR_ERR(ctx->vci_supply);
	}
	ret = regulator_set_voltage(ctx->vci_supply, 3000000, 3000000);

	ctx->vci_supply = devm_regulator_get_optional(dev, "vci");
	if (IS_ERR(ctx->vci_supply)) {
		lcm_err("cannot get vci_supply %ld\n", PTR_ERR(ctx->vci_supply));
		return PTR_ERR(ctx->vci_supply);
	}
	ret = regulator_set_voltage(ctx->vci_supply, 3000000, 3000000);
#endif

	return ret;
}

static int lcm_panel_power_enable(struct lcm *ctx)
{
	int ret = 0;

	pr_info("%s+\n", __func__);

#ifdef CONFIG_LCM_DISABLED_CODE // mark: cpd2454 panel power on seq
		cpd2454_panel_power_on {
			type =
				"regulator,enable", "vddi-supply",
				"delay,usleep", "1000 1100",
				"gpio,high", "vddr-gpios",
				"delay,usleep", "1000 1100",
				"regulator,enable", "vci-supply",
				"delay,usleep", "13000 13100",
				"pinctrl", "default";
		};
#endif

#ifndef MTK_EVB_BOARD_KEEP_POWER_ON
	lcm_set_regulator(ctx->vddi_supply, 1);
	usleep_range(1000, 1100);

	gpiod_set_value(ctx->vddr_gpio, 1);
	usleep_range(1000, 1100);

	lcm_set_regulator(ctx->vci_supply, 1);
	usleep_range(13000, 13100);
#endif

#ifdef CONFIG_LCM_DISABLED_CODE // mark: cpd2454 panel reset seq
		cpd2454_panel_reset {
			type =
				"gpio,high", "reset-gpios",
				"delay,usleep", "3000 3100",
				"gpio,low", "reset-gpios",
				"delay,usleep", "3000 3100",
				"gpio,high", "reset-gpios",
				"delay,usleep", "13000 13100";
		};
#endif

	gpiod_set_value(ctx->reset_gpio, 1);
	usleep_range(3000, 3100);
	gpiod_set_value(ctx->reset_gpio, 0);
	usleep_range(3000, 3100);
	gpiod_set_value(ctx->reset_gpio, 1);
	usleep_range(13000, 13100);

	pr_info("%s-\n", __func__);

	return ret;
}

static int lcm_panel_power_disable(struct lcm *ctx)
{
	int ret = 0;

	pr_info("%s+\n", __func__);

#ifdef CONFIG_LCM_DISABLED_CODE // cpd2454 panel power off seq
		cpd2454_panel_power_off {
			type =
				"gpio,low", "reset-gpios",
				"delay,usleep", "2000 2100",
				"regulator,disable", "vci-supply",
				"delay,usleep", "2000 2100",
				"gpio,low", "vddr-gpios",
				"delay,usleep", "2000 2100",
				"regulator,disable", "vddi-supply",
				"pinctrl", "sleep";
		};
#endif

	gpiod_set_value(ctx->reset_gpio, 0);
	usleep_range(2000, 2100);

#ifndef MTK_EVB_BOARD_KEEP_POWER_ON
	lcm_set_regulator(ctx->vci_supply, 0);
	usleep_range(2000, 2100);
	gpiod_set_value(ctx->vddr_gpio, 0);
	usleep_range(2000, 2100);
	lcm_set_regulator(ctx->vddi_supply, 0);
	usleep_range(2000, 2100);
#endif

	pr_info("%s-\n", __func__);

	return ret;
}

static int lcm_panel_init(struct drm_panel *panel)
{
	struct lcm *ctx;
//	int mode_id = -1;
//	struct drm_display_mode *m;

	ctx = panel_to_lcm(panel);

	lcm_info("%s++\n", __func__);

	if (!panel) {
		pr_err("%s error, panel is NULL\n", __func__);
		return -1;
	}

	push_table(ctx, init_setting_fhd_120hz_dv1, ARRAY_SIZE(init_setting_fhd_120hz_dv1), 0);

#ifdef SPR_IN_SWICTH_ENABLE
	if (panel_spr_enable)
		push_table(ctx, panel_spr_on, ARRAY_SIZE(panel_spr_on), 0);
	else
		push_table(ctx, panel_spr_off, ARRAY_SIZE(panel_spr_off), 0);

	lcm_info("panel_spr_enable: %d\n", panel_spr_enable);
#endif

	lcm_info("run cmd_set_fps_120hz_360te_18pluse_dv1\n");
	push_table(ctx, cmd_set_fps_120hz_360te_18pluse_dv1, ARRAY_SIZE(cmd_set_fps_120hz_360te_18pluse_dv1), 0);

#ifdef CONFIG_LCM_DISABLED_CODE

	push_table(dsi, &ctx->error, init_setting_fhd_120hz_dv1, ARRAY_SIZE(init_setting_fhd_120hz_dv1));

#ifdef SPR_IN_SWICTH_ENABLE
	if (panel_spr_enable)
		push_table(dsi, &ctx->error, panel_spr_on, ARRAY_SIZE(panel_spr_on));
	else
		push_table(dsi, &ctx->error, panel_spr_off, ARRAY_SIZE(panel_spr_off));

	lcm_info("panel_spr_enable: %d\n", panel_spr_enable);
#endif

	vdisp->frame_sync.displayon_ts = ktime_get();

	mode_id = get_mode_enum(m);
	switch (mode_id) {
	case FHD_60:
		push_table(dsi, &ctx->error, cmd_set_fps_60hz_18pluse_dv1, ARRAY_SIZE(cmd_set_fps_60hz_18pluse_dv1));
		break;
	case FHD_90:
		push_table(dsi, &ctx->error, cmd_set_fps_90hz_18pluse_dv1, ARRAY_SIZE(cmd_set_fps_90hz_18pluse_dv1));
		break;
	case FHD_120:
		push_table(dsi, &ctx->error, cmd_set_fps_120hz_18pluse_dv1, ARRAY_SIZE(cmd_set_fps_120hz_18pluse_dv1));
		break;
	case FHD_60_1PULSE:
		push_table(dsi, &ctx->error, cmd_set_fps_60hz_1pluse_dv1, ARRAY_SIZE(cmd_set_fps_60hz_1pluse_dv1));
		break;
	case FHD_120_1PULSE:
		push_table(dsi, &ctx->error, cmd_set_fps_120hz_1pluse_dv1, ARRAY_SIZE(cmd_set_fps_120hz_1pluse_dv1));
		break;
	default:
		push_table(dsi, &ctx->error, cmd_set_fps_120hz_360te_18pluse_dv1,
			ARRAY_SIZE(cmd_set_fps_120hz_360te_18pluse_dv1));
		break;
	}
	lcm_info("dvt_version: %d, mode_id: %d\n", ctx->dvt_version, mode_id);
#endif

	lcm_info("%s --\n", __func__);
	return 0;
}



static int lcm_disable(struct drm_panel *panel)
{
	struct lcm *ctx = panel_to_lcm(panel);

	if (!ctx->enabled)
		return 0;

	if (ctx->backlight) {
		ctx->backlight->props.power = FB_BLANK_POWERDOWN;
		backlight_update_status(ctx->backlight);
	}

	ctx->enabled = false;

	return 0;
}

static int lcm_panel_deinit(struct drm_panel *panel);

static int lcm_unprepare(struct drm_panel *panel)
{
	struct lcm *ctx = panel_to_lcm(panel);

	lcm_info("%s +\n", __func__);

	if (!ctx->prepared)
		return 0;

	ctx->error = 0;
	ctx->prepared = false;
	lcm_panel_power_disable(ctx);
	lcm_panel_deinit(panel);
	lcm_info("%s -\n", __func__);

	return 0;
}

static int lcm_panel_deinit(struct drm_panel *panel)
{
	struct lcm *ctx = panel_to_lcm(panel);

	lcm_info("%s +\n", __func__);
	if (!ctx->prepared)
		return 0;

	push_table(ctx, lcm_suspend_setting, ARRAY_SIZE(lcm_suspend_setting), 0);

	lcm_info("%s -\n", __func__);
	return 0;
}

static int lcm_prepare(struct drm_panel *panel)
{
	struct lcm *ctx = panel_to_lcm(panel);
	int ret;

	lcm_info("%s +\n", __func__);
	if (ctx->prepared)
		return 0;

	lcm_panel_power_enable(ctx);

	lcm_panel_init(panel);

	ret = ctx->error;
	if (ret < 0)
		lcm_unprepare(panel);

	ctx->prepared = true;

	lcm_info("%s lcm prepared\n", __func__);

#ifdef CONFIG_LCM_DISABLED_CODE //defined(CONFIG_MTK_PANEL_EXT)
	mtk_panel_tch_rst(panel);
#endif

#ifdef CONFIG_LCM_DISABLED_CODE //PANEL_SUPPORT_READBACK
	lcm_panel_get_data(ctx);
#endif

	lcm_info("%s -\n", __func__);
	return ret;
}


static int lcm_enable(struct drm_panel *panel)
{
	struct lcm *ctx = panel_to_lcm(panel);

	if (ctx->enabled)
		return 0;

	if (ctx->backlight) {
		ctx->backlight->props.power = FB_BLANK_UNBLANK;
		backlight_update_status(ctx->backlight);
	}

	ctx->enabled = true;

	return 0;
}


static const struct drm_display_mode display_mode[MODE_NUM] = {
	[FHD_120_360TE] = {
		.clock = 400713, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     FHD_FRAME_WIDTH,
		.hsync_start =  FHD_FRAME_WIDTH + HFP,
		.hsync_end =    FHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       FHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     FHD_FRAME_HEIGHT,
		.vsync_start =  FHD_FRAME_HEIGHT + VFP,
		.vsync_end =    FHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       FHD_FRAME_HEIGHT + VFP + VSA + VBP + OFST_360HZ,
	},
	[FHD_90_360TE] = {
		.clock = 300535, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     FHD_FRAME_WIDTH,
		.hsync_start =  FHD_FRAME_WIDTH + HFP,
		.hsync_end =    FHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       FHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     FHD_FRAME_HEIGHT,
		.vsync_start =  FHD_FRAME_HEIGHT + VFP,
		.vsync_end =    FHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       FHD_FRAME_HEIGHT + VFP + VSA + VBP + OFST_360HZ,
	},
	[FHD_60_360TE] = {
		.clock = 200356, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     FHD_FRAME_WIDTH,
		.hsync_start =  FHD_FRAME_WIDTH + HFP,
		.hsync_end =    FHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       FHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     FHD_FRAME_HEIGHT,
		.vsync_start =  FHD_FRAME_HEIGHT + VFP,
		.vsync_end =    FHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       FHD_FRAME_HEIGHT + VFP + VSA + VBP + OFST_360HZ,
	},
	[FHD_120] = {
		.clock = 400713, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     FHD_FRAME_WIDTH,
		.hsync_start =  FHD_FRAME_WIDTH + HFP,
		.hsync_end =    FHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       FHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     FHD_FRAME_HEIGHT,
		.vsync_start =  FHD_FRAME_HEIGHT + VFP,
		.vsync_end =    FHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       FHD_FRAME_HEIGHT + VFP + VSA + VBP,
	},
	[FHD_90] = {
		.clock = 300535, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     FHD_FRAME_WIDTH,
		.hsync_start =  FHD_FRAME_WIDTH + HFP,
		.hsync_end =    FHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       FHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     FHD_FRAME_HEIGHT,
		.vsync_start =  FHD_FRAME_HEIGHT + VFP,
		.vsync_end =    FHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       FHD_FRAME_HEIGHT + VFP + VSA + VBP,
	},
	[FHD_60] = {
		.clock = 200356, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     FHD_FRAME_WIDTH,
		.hsync_start =  FHD_FRAME_WIDTH + HFP,
		.hsync_end =    FHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       FHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     FHD_FRAME_HEIGHT,
		.vsync_start =  FHD_FRAME_HEIGHT + VFP,
		.vsync_end =    FHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       FHD_FRAME_HEIGHT + VFP + VSA + VBP,
	},
	[FHD_120_1PULSE] = {
		.clock = 400713, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     FHD_FRAME_WIDTH,
		.hsync_start =  FHD_FRAME_WIDTH + HFP,
		.hsync_end =    FHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       FHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     FHD_FRAME_HEIGHT,
		.vsync_start =  FHD_FRAME_HEIGHT + VFP,
		.vsync_end =    FHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       FHD_FRAME_HEIGHT + VFP + VSA + VBP + OFST_1PLUSE,
	},
	[FHD_60_1PULSE] = {
		.clock = 200356, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     FHD_FRAME_WIDTH,
		.hsync_start =  FHD_FRAME_WIDTH + HFP,
		.hsync_end =    FHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       FHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     FHD_FRAME_HEIGHT,
		.vsync_start =  FHD_FRAME_HEIGHT + VFP,
		.vsync_end =    FHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       FHD_FRAME_HEIGHT + VFP + VSA + VBP + OFST_1PLUSE,
	},
#ifdef CONFIG_MTK_RES_SWITCH_ON_AP
	[VFHD_120_360TE] = {
		.clock = 325008, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     VFHD_FRAME_WIDTH,
		.hsync_start =  VFHD_FRAME_WIDTH + HFP,
		.hsync_end =    VFHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       VFHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     VFHD_FRAME_HEIGHT,
		.vsync_start =  VFHD_FRAME_HEIGHT + VFP,
		.vsync_end =    VFHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       VFHD_FRAME_HEIGHT + VFP + VSA + VBP + OFST_360HZ,
	},
	[VFHD_90_360TE] = {
		.clock = 243756, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     VFHD_FRAME_WIDTH,
		.hsync_start =  VFHD_FRAME_WIDTH + HFP,
		.hsync_end =    VFHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       VFHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     VFHD_FRAME_HEIGHT,
		.vsync_start =  VFHD_FRAME_HEIGHT + VFP,
		.vsync_end =    VFHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       VFHD_FRAME_HEIGHT + VFP + VSA + VBP + OFST_360HZ,
	},
	[VFHD_60_360TE] = {
		.clock = 162504, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     VFHD_FRAME_WIDTH,
		.hsync_start =  VFHD_FRAME_WIDTH + HFP,
		.hsync_end =    VFHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       VFHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     VFHD_FRAME_HEIGHT,
		.vsync_start =  VFHD_FRAME_HEIGHT + VFP,
		.vsync_end =    VFHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       VFHD_FRAME_HEIGHT + VFP + VSA + VBP + OFST_360HZ,
	},
	[VFHD_120] = {
		.clock = 323676, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     VFHD_FRAME_WIDTH,
		.hsync_start =  VFHD_FRAME_WIDTH + HFP,
		.hsync_end =    VFHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       VFHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     VFHD_FRAME_HEIGHT,
		.vsync_start =  VFHD_FRAME_HEIGHT + VFP,
		.vsync_end =    VFHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       VFHD_FRAME_HEIGHT + VFP + VSA + VBP,
	},
	[VFHD_90] = {
		.clock = 242757, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     VFHD_FRAME_WIDTH,
		.hsync_start =  VFHD_FRAME_WIDTH + HFP,
		.hsync_end =    VFHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       VFHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     VFHD_FRAME_HEIGHT,
		.vsync_start =  VFHD_FRAME_HEIGHT + VFP,
		.vsync_end =    VFHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       VFHD_FRAME_HEIGHT + VFP + VSA + VBP,
	},
	[VFHD_60] = {
		.clock = 161838, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     VFHD_FRAME_WIDTH,
		.hsync_start =  VFHD_FRAME_WIDTH + HFP,
		.hsync_end =    VFHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       VFHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     VFHD_FRAME_HEIGHT,
		.vsync_start =  VFHD_FRAME_HEIGHT + VFP,
		.vsync_end =    VFHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       VFHD_FRAME_HEIGHT + VFP + VSA + VBP,
	},
	[VFHD_120_1PULSE] = {
		.clock = 326340, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     VFHD_FRAME_WIDTH,
		.hsync_start =  VFHD_FRAME_WIDTH + HFP,
		.hsync_end =    VFHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       VFHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     VFHD_FRAME_HEIGHT,
		.vsync_start =  VFHD_FRAME_HEIGHT + VFP,
		.vsync_end =    VFHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       VFHD_FRAME_HEIGHT + VFP + VSA + VBP + OFST_1PLUSE,
	},
	[VFHD_60_1PULSE] = {
		.clock = 163170, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     VFHD_FRAME_WIDTH,
		.hsync_start =  VFHD_FRAME_WIDTH + HFP,
		.hsync_end =    VFHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       VFHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     VFHD_FRAME_HEIGHT,
		.vsync_start =  VFHD_FRAME_HEIGHT + VFP,
		.vsync_end =    VFHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       VFHD_FRAME_HEIGHT + VFP + VSA + VBP + OFST_1PLUSE,
	},
#endif
};


static struct drm_display_mode *get_mode_by_id(struct drm_connector *connector,
	unsigned int mode)
{
	struct drm_display_mode *m;
	unsigned int i = 0;

	list_for_each_entry(m, &connector->modes, head) {
		if (i == mode)
			return m;
		i++;
	}

	return NULL;
}

static int mtk_panel_ext_param_set(struct drm_panel *panel,
	struct drm_connector *connector, unsigned int mode)
{
	struct mtk_panel_ext *ext = find_panel_ext(panel);
	int mode_id = -1;

	if (!connector || !panel || !ext) {
		lcm_err("invalid param\n");
		return -1;
	}

	mode_id = get_mode_enum(get_mode_by_id(connector, mode));
	if (mode_id < 0 || mode_id >= MODE_NUM) {
		lcm_info("invalid mode_id:%d\n", mode_id);
		return -1;
	}
	lcm_info("mode_id = %d\n", mode_id);

	ext->params = &ext_params[mode_id];

	return 0;
}

static int mtk_panel_ext_param_get(struct drm_panel *panel,
		struct drm_connector *connector,
		struct mtk_panel_params **ext_param,
		unsigned int mode)
{
	int mode_id = -1;

	if (!connector || !panel) {
		lcm_err("invalid param\n");
		return -1;
	}

	mode_id = get_mode_enum(get_mode_by_id(connector, mode));
	if (mode_id < 0 || mode_id >= MODE_NUM) {
		lcm_info("invalid mode_id:%d\n", mode_id);
		return -1;
	}
	*ext_param = &ext_params[mode_id];

	return 0;
}

static int mode_switch(struct drm_panel *panel,
		struct drm_connector *connector, unsigned int cur_mode,
		unsigned int dst_mode, enum MTK_PANEL_MODE_SWITCH_STAGE stage)
{
	int ret = 0;
//	struct lcm *ctx = panel_to_lcm(panel);
	struct drm_display_mode *m = get_mode_by_id(connector, dst_mode);

	pr_info("%s cur_mode = %d dst_mode %d vrefresh %d\n", __func__, cur_mode, dst_mode, drm_mode_vrefresh(m));

#ifdef CONFIG_LCM_DISABLED_CODE  // keep 120hz power on
	if (mte_support == MTE_SUPPORT)
		push_table(ctx, cmd_set_fps_mte, ARRAY_SIZE(cmd_set_fps_mte), 0);
	else if (drm_mode_vrefresh(m) == 120)
		push_table(ctx, cmd_set_fps_360te, ARRAY_SIZE(cmd_set_fps_360te), 0);
	else if (drm_mode_vrefresh(m) == 90)
		push_table(ctx, cmd_set_fps_360te, ARRAY_SIZE(cmd_set_fps_360te), 0);
	else if (drm_mode_vrefresh(m) == 60)
		push_table(ctx, cmd_set_fps_360te, ARRAY_SIZE(cmd_set_fps_360te), 0);
	else
		ret = 1;
#endif

	return ret;
}

#if defined(CONFIG_MTK_PANEL_EXT)

static int lcm_setbacklight_cmdq(void *dsi, dcs_write_gce cb, void *handle,
				 unsigned int level)
{
	cmd_bl_level[0].para_list[1] = (unsigned char)((level>>8) & 0xF);
	cmd_bl_level[0].para_list[2] = (unsigned char)(level & 0xFF);
	pr_info("dsi set backlight level %d\n", level);

	push_table_cmdq(dsi, cb, handle, cmd_set_backlight_pre_set,
		sizeof(cmd_set_backlight_pre_set) / sizeof(struct LCD_setting_table), 1);
	push_table_cmdq(dsi, cb, handle, cmd_bl_level, sizeof(cmd_bl_level) / sizeof(struct LCD_setting_table), 1);

	return 0;
}

#define TO_ROI_SETTING(addr, base, offset) \
		{\
			{0x05, {addr, (base >> 8) & 0xFF, base & 0xFF, ((base + offset - 1) >> 8) & 0xFF, \
				(base + offset - 1) & 0xFF}},\
		}

#define TO_XEQ_SETTING(addr, setting) \
		{\
			{0x02, {addr, setting}},\
		}


static struct mtk_panel_params ext_params[MODE_NUM] = {
	[FHD_120_360TE] = {
		.pll_clk = MIPI_DATA_RATE_120HZ / 2,
		.cust_esd_check = CUST_ESD_CHECK,
		.esd_check_enable = ESD_CHECK_ENABLE,
		.lcm_esd_check_table[0] = {
			.cmd = 0x0A,
			.count = 1,
			.para_list[0] = 0x9c,
		},
		.physical_width_um = PHYSICAL_WIDTH,
		.physical_height_um = PHYSICAL_HEIGHT,
		.output_mode = MTK_PANEL_DSC_SINGLE_PORT,
		.is_support_dbi = true,
		.lcm_color_mode = MTK_DRM_COLOR_MODE_DISPLAY_P3,
		.dsc_params = {
			.enable                =  FHD_DSC_ENABLE,
			.ver                   =  FHD_DSC_VER,
			.slice_mode            =  FHD_DSC_SLICE_MODE,
			.rgb_swap              =  FHD_DSC_RGB_SWAP,
			.dsc_cfg               =  FHD_DSC_DSC_CFG,
			.rct_on                =  FHD_DSC_RCT_ON,
			.bit_per_channel       =  FHD_DSC_BIT_PER_CHANNEL,
			.dsc_line_buf_depth    =  FHD_DSC_DSC_LINE_BUF_DEPTH,
			.bp_enable             =  FHD_DSC_BP_ENABLE,
			.bit_per_pixel         =  FHD_DSC_BIT_PER_PIXEL,
			.pic_height            =  FHD_FRAME_HEIGHT,
			.pic_width             =  FHD_FRAME_WIDTH,
			.slice_height          =  FHD_DSC_SLICE_HEIGHT,
			.slice_width           =  FHD_DSC_SLICE_WIDTH,
			.chunk_size            =  FHD_DSC_CHUNK_SIZE,
			.xmit_delay            =  FHD_DSC_XMIT_DELAY,
			.dec_delay             =  FHD_DSC_DEC_DELAY,
			.scale_value           =  FHD_DSC_SCALE_VALUE,
			.increment_interval    =  FHD_DSC_INCREMENT_INTERVAL,
			.decrement_interval    =  FHD_DSC_DECREMENT_INTERVAL,
			.line_bpg_offset       =  FHD_DSC_LINE_BPG_OFFSET,
			.nfl_bpg_offset        =  FHD_DSC_NFL_BPG_OFFSET,
			.slice_bpg_offset      =  FHD_DSC_SLICE_BPG_OFFSET,
			.initial_offset        =  FHD_DSC_INITIAL_OFFSET,
			.final_offset          =  FHD_DSC_FINAL_OFFSET,
			.flatness_minqp        =  FHD_DSC_FLATNESS_MINQP,
			.flatness_maxqp        =  FHD_DSC_FLATNESS_MAXQP,
			.rc_model_size         =  FHD_DSC_RC_MODEL_SIZE,
			.rc_edge_factor        =  FHD_DSC_RC_EDGE_FACTOR,
			.rc_quant_incr_limit0  =  FHD_DSC_RC_QUANT_INCR_LIMIT0,
			.rc_quant_incr_limit1  =  FHD_DSC_RC_QUANT_INCR_LIMIT1,
			.rc_tgt_offset_hi      =  FHD_DSC_RC_TGT_OFFSET_HI,
			.rc_tgt_offset_lo      =  FHD_DSC_RC_TGT_OFFSET_LO,
			.ext_pps_cfg = {
				.enable = 1,
				.rc_buf_thresh = rc_buf_thresh,
				.range_min_qp = range_min_qp,
				.range_max_qp = range_max_qp,
				.range_bpg_ofs = range_bpg_ofs,
			},
		},
#ifdef SPR_IN_SWICTH_ENABLE
		.spr_params = {
			.enable = 1,
			.relay = 0,
			.postalign_en = 1,
			.bypass_dither = 1,
			.custom_header = 11,//0x2C for default set
			.spr_format_type = MTK_PANEL_RGBG_BGRG_TYPE,
			//.rg_xy_swap = 1,
			.mtk_spr_ip_params = panel_boe_nt37707_spr_ip_cfg,
			.spr_switch_type = SPR_SWITCH_TYPE1,
		},

		.spr_output_mode = MTK_PANEL_PACKED_SPR_8_BITS,

		.dsc_params_spr_in = {
			.enable			   =  FHD_SPR_IN_DSC_ENABLE,
			.ver				   =  FHD_SPR_IN_DSC_VER,
			.slice_mode		   =  FHD_SPR_IN_DSC_SLICE_MODE,
			.rgb_swap			   =  FHD_SPR_IN_DSC_RGB_SWAP,
			.dsc_cfg			   =  FHD_SPR_IN_DSC_DSC_CFG,
			.rct_on			   =  FHD_SPR_IN_DSC_RCT_ON,
			.bit_per_channel	   =  FHD_SPR_IN_DSC_BIT_PER_CHANNEL,
			.dsc_line_buf_depth    =  FHD_SPR_IN_DSC_DSC_LINE_BUF_DEPTH,
			.bp_enable			   =  FHD_SPR_IN_DSC_BP_ENABLE,
			.bit_per_pixel		   =  FHD_SPR_IN_DSC_BIT_PER_PIXEL,
			.pic_height		   =  FHD_FRAME_HEIGHT,
			.pic_width			   =  FHD_FRAME_WIDTH,
			.slice_height		   =  FHD_SPR_IN_DSC_SLICE_HEIGHT,
			.slice_width		   =  FHD_SPR_IN_DSC_SLICE_WIDTH,
			.chunk_size		   =  FHD_SPR_IN_DSC_CHUNK_SIZE,
			.xmit_delay		   =  FHD_SPR_IN_DSC_XMIT_DELAY,
			.dec_delay			   =  FHD_SPR_IN_DSC_DEC_DELAY,
			.scale_value		   =  FHD_SPR_IN_DSC_SCALE_VALUE,
			.increment_interval    =  FHD_SPR_IN_DSC_INCREMENT_INTERVAL,
			.decrement_interval    =  FHD_SPR_IN_DSC_DECREMENT_INTERVAL,
			.line_bpg_offset	   =  FHD_SPR_IN_DSC_LINE_BPG_OFFSET,
			.nfl_bpg_offset	   =  FHD_SPR_IN_DSC_NFL_BPG_OFFSET,
			.slice_bpg_offset	   =  FHD_SPR_IN_DSC_SLICE_BPG_OFFSET,
			.initial_offset	   =  FHD_SPR_IN_DSC_INITIAL_OFFSET,
			.final_offset		   =  FHD_SPR_IN_DSC_FINAL_OFFSET,
			.flatness_minqp	   =  FHD_SPR_IN_DSC_FLATNESS_MINQP,
			.flatness_maxqp	   =  FHD_SPR_IN_DSC_FLATNESS_MAXQP,
			.rc_model_size		   =  FHD_SPR_IN_DSC_RC_MODEL_SIZE,
			.rc_edge_factor	   =  FHD_SPR_IN_DSC_RC_EDGE_FACTOR,
			.rc_quant_incr_limit0  =  FHD_SPR_IN_DSC_RC_QUANT_INCR_LIMIT0,
			.rc_quant_incr_limit1  =  FHD_SPR_IN_DSC_RC_QUANT_INCR_LIMIT1,
			.rc_tgt_offset_hi	   =  FHD_SPR_IN_DSC_RC_TGT_OFFSET_HI,
			.rc_tgt_offset_lo	   =  FHD_SPR_IN_DSC_RC_TGT_OFFSET_LO,
			.ext_pps_cfg = {
				.enable = 1,
				.rc_buf_thresh = rc_buf_thresh_spr,
				.range_min_qp = range_min_qp_spr,
				.range_max_qp = range_max_qp_spr,
				.range_bpg_ofs = range_bpg_ofs_spr,
			},
		},
#endif
		.dyn_fps = {
			.switch_en = 1,
			.vact_timing_fps = 120,
		},
#ifdef CONFIG_LCM_DISABLED_CODE
		.cmd_null_pkt_en = NULL_PACKET_EN,
		.cmd_null_pkt_len = NULL_PKT_LEN_360HZ,
		.round_corner_en = 1,
		.corner_pattern_height = ROUND_CORNER_H_TOP_PANEL_BOE_nt37708_PD2509,
		.corner_pattern_height_bot = ROUND_CORNER_H_BOT_PANEL_BOE_nt37708_PD2509,
		.corner_pattern_tp_size = sizeof(top_rc_pattern),
		.corner_pattern_lt_addr = (void *)top_rc_pattern,
#endif

// #ifdef PARTIAL_UPDATE_ENABLE
//		.corner_pattern_size_per_line = (void *)nt37707_cmd_120hz_pattern_size_per_line_putest,
// #endif
		.data_rate = MIPI_DATA_RATE_120HZ,
		.skip_vblank = 3,
		.real_te_duration = 2778,
	},
	[FHD_90_360TE] = {
		.pll_clk = MIPI_DATA_RATE_120HZ / 2,
		.cust_esd_check = CUST_ESD_CHECK,
		.esd_check_enable = ESD_CHECK_ENABLE,
		.lcm_esd_check_table[0] = {
			.cmd = 0x0A,
			.count = 1,
			.para_list[0] = 0x9c,
		},
		.physical_width_um = PHYSICAL_WIDTH,
		.physical_height_um = PHYSICAL_HEIGHT,
		.output_mode = MTK_PANEL_DSC_SINGLE_PORT,
		.is_support_dbi = true,
		.lcm_color_mode = MTK_DRM_COLOR_MODE_DISPLAY_P3,
		.dsc_params = {
			.enable                =  FHD_DSC_ENABLE,
			.ver                   =  FHD_DSC_VER,
			.slice_mode            =  FHD_DSC_SLICE_MODE,
			.rgb_swap              =  FHD_DSC_RGB_SWAP,
			.dsc_cfg               =  FHD_DSC_DSC_CFG,
			.rct_on                =  FHD_DSC_RCT_ON,
			.bit_per_channel       =  FHD_DSC_BIT_PER_CHANNEL,
			.dsc_line_buf_depth    =  FHD_DSC_DSC_LINE_BUF_DEPTH,
			.bp_enable             =  FHD_DSC_BP_ENABLE,
			.bit_per_pixel         =  FHD_DSC_BIT_PER_PIXEL,
			.pic_height            =  FHD_FRAME_HEIGHT,
			.pic_width             =  FHD_FRAME_WIDTH,
			.slice_height          =  FHD_DSC_SLICE_HEIGHT,
			.slice_width           =  FHD_DSC_SLICE_WIDTH,
			.chunk_size            =  FHD_DSC_CHUNK_SIZE,
			.xmit_delay            =  FHD_DSC_XMIT_DELAY,
			.dec_delay             =  FHD_DSC_DEC_DELAY,
			.scale_value           =  FHD_DSC_SCALE_VALUE,
			.increment_interval    =  FHD_DSC_INCREMENT_INTERVAL,
			.decrement_interval    =  FHD_DSC_DECREMENT_INTERVAL,
			.line_bpg_offset       =  FHD_DSC_LINE_BPG_OFFSET,
			.nfl_bpg_offset        =  FHD_DSC_NFL_BPG_OFFSET,
			.slice_bpg_offset      =  FHD_DSC_SLICE_BPG_OFFSET,
			.initial_offset        =  FHD_DSC_INITIAL_OFFSET,
			.final_offset          =  FHD_DSC_FINAL_OFFSET,
			.flatness_minqp        =  FHD_DSC_FLATNESS_MINQP,
			.flatness_maxqp        =  FHD_DSC_FLATNESS_MAXQP,
			.rc_model_size         =  FHD_DSC_RC_MODEL_SIZE,
			.rc_edge_factor        =  FHD_DSC_RC_EDGE_FACTOR,
			.rc_quant_incr_limit0  =  FHD_DSC_RC_QUANT_INCR_LIMIT0,
			.rc_quant_incr_limit1  =  FHD_DSC_RC_QUANT_INCR_LIMIT1,
			.rc_tgt_offset_hi      =  FHD_DSC_RC_TGT_OFFSET_HI,
			.rc_tgt_offset_lo      =  FHD_DSC_RC_TGT_OFFSET_LO,
			.ext_pps_cfg = {
				.enable = 1,
				.rc_buf_thresh = rc_buf_thresh,
				.range_min_qp = range_min_qp,
				.range_max_qp = range_max_qp,
				.range_bpg_ofs = range_bpg_ofs,
			},
		},
#ifdef SPR_IN_SWICTH_ENABLE
		.spr_params = {
			.enable = 1,
			.relay = 0,
			.postalign_en = 1,
			.bypass_dither = 1,
			.custom_header = 11,//0x2C for default set
			.spr_format_type = MTK_PANEL_RGBG_BGRG_TYPE,
			//.rg_xy_swap = 1,
			.mtk_spr_ip_params = panel_boe_nt37707_spr_ip_cfg,
			.spr_switch_type = SPR_SWITCH_TYPE1,
		},

		.spr_output_mode = MTK_PANEL_PACKED_SPR_8_BITS,

		.dsc_params_spr_in = {
			.enable			   =  FHD_SPR_IN_DSC_ENABLE,
			.ver				   =  FHD_SPR_IN_DSC_VER,
			.slice_mode		   =  FHD_SPR_IN_DSC_SLICE_MODE,
			.rgb_swap			   =  FHD_SPR_IN_DSC_RGB_SWAP,
			.dsc_cfg			   =  FHD_SPR_IN_DSC_DSC_CFG,
			.rct_on			   =  FHD_SPR_IN_DSC_RCT_ON,
			.bit_per_channel	   =  FHD_SPR_IN_DSC_BIT_PER_CHANNEL,
			.dsc_line_buf_depth    =  FHD_SPR_IN_DSC_DSC_LINE_BUF_DEPTH,
			.bp_enable			   =  FHD_SPR_IN_DSC_BP_ENABLE,
			.bit_per_pixel		   =  FHD_SPR_IN_DSC_BIT_PER_PIXEL,
			.pic_height		   =  FHD_FRAME_HEIGHT,
			.pic_width			   =  FHD_FRAME_WIDTH,
			.slice_height		   =  FHD_SPR_IN_DSC_SLICE_HEIGHT,
			.slice_width		   =  FHD_SPR_IN_DSC_SLICE_WIDTH,
			.chunk_size		   =  FHD_SPR_IN_DSC_CHUNK_SIZE,
			.xmit_delay		   =  FHD_SPR_IN_DSC_XMIT_DELAY,
			.dec_delay			   =  FHD_SPR_IN_DSC_DEC_DELAY,
			.scale_value		   =  FHD_SPR_IN_DSC_SCALE_VALUE,
			.increment_interval    =  FHD_SPR_IN_DSC_INCREMENT_INTERVAL,
			.decrement_interval    =  FHD_SPR_IN_DSC_DECREMENT_INTERVAL,
			.line_bpg_offset	   =  FHD_SPR_IN_DSC_LINE_BPG_OFFSET,
			.nfl_bpg_offset	   =  FHD_SPR_IN_DSC_NFL_BPG_OFFSET,
			.slice_bpg_offset	   =  FHD_SPR_IN_DSC_SLICE_BPG_OFFSET,
			.initial_offset	   =  FHD_SPR_IN_DSC_INITIAL_OFFSET,
			.final_offset		   =  FHD_SPR_IN_DSC_FINAL_OFFSET,
			.flatness_minqp	   =  FHD_SPR_IN_DSC_FLATNESS_MINQP,
			.flatness_maxqp	   =  FHD_SPR_IN_DSC_FLATNESS_MAXQP,
			.rc_model_size		   =  FHD_SPR_IN_DSC_RC_MODEL_SIZE,
			.rc_edge_factor	   =  FHD_SPR_IN_DSC_RC_EDGE_FACTOR,
			.rc_quant_incr_limit0  =  FHD_SPR_IN_DSC_RC_QUANT_INCR_LIMIT0,
			.rc_quant_incr_limit1  =  FHD_SPR_IN_DSC_RC_QUANT_INCR_LIMIT1,
			.rc_tgt_offset_hi	   =  FHD_SPR_IN_DSC_RC_TGT_OFFSET_HI,
			.rc_tgt_offset_lo	   =  FHD_SPR_IN_DSC_RC_TGT_OFFSET_LO,
			.ext_pps_cfg = {
				.enable = 1,
				.rc_buf_thresh = rc_buf_thresh_spr,
				.range_min_qp = range_min_qp_spr,
				.range_max_qp = range_max_qp_spr,
				.range_bpg_ofs = range_bpg_ofs_spr,
			},
		},
#endif
		.dyn_fps = {
			.switch_en = 1,
			.vact_timing_fps = 120,
		},

#ifdef CONFIG_LCM_DISABLED_CODE
		.cmd_null_pkt_en = NULL_PACKET_EN,
		.cmd_null_pkt_len = NULL_PKT_LEN_360HZ,
		.round_corner_en = 1,
		.corner_pattern_height = ROUND_CORNER_H_TOP_PANEL_BOE_nt37708_PD2509,
		.corner_pattern_height_bot = ROUND_CORNER_H_BOT_PANEL_BOE_nt37708_PD2509,
		.corner_pattern_tp_size = sizeof(top_rc_pattern),
		.corner_pattern_lt_addr = (void *)top_rc_pattern,
#endif

// #ifdef PARTIAL_UPDATE_ENABLE
//		.corner_pattern_size_per_line = (void *)nt37707_cmd_120hz_pattern_size_per_line_putest,
// #endif
		.data_rate = MIPI_DATA_RATE_120HZ,
		.skip_vblank = 4,
		.real_te_duration = 2778,
	},
	[FHD_60_360TE] = {
		.pll_clk = MIPI_DATA_RATE_120HZ / 2,
		.cust_esd_check = CUST_ESD_CHECK,
		.esd_check_enable = ESD_CHECK_ENABLE,
		.lcm_esd_check_table[0] = {
			.cmd = 0x0A,
			.count = 1,
			.para_list[0] = 0x9c,
		},
		.physical_width_um = PHYSICAL_WIDTH,
		.physical_height_um = PHYSICAL_HEIGHT,
		.output_mode = MTK_PANEL_DSC_SINGLE_PORT,
		.is_support_dbi = true,
		.lcm_color_mode = MTK_DRM_COLOR_MODE_DISPLAY_P3,
		.dsc_params = {
			.enable                =  FHD_DSC_ENABLE,
			.ver                   =  FHD_DSC_VER,
			.slice_mode            =  FHD_DSC_SLICE_MODE,
			.rgb_swap              =  FHD_DSC_RGB_SWAP,
			.dsc_cfg               =  FHD_DSC_DSC_CFG,
			.rct_on                =  FHD_DSC_RCT_ON,
			.bit_per_channel       =  FHD_DSC_BIT_PER_CHANNEL,
			.dsc_line_buf_depth    =  FHD_DSC_DSC_LINE_BUF_DEPTH,
			.bp_enable             =  FHD_DSC_BP_ENABLE,
			.bit_per_pixel         =  FHD_DSC_BIT_PER_PIXEL,
			.pic_height            =  FHD_FRAME_HEIGHT,
			.pic_width             =  FHD_FRAME_WIDTH,
			.slice_height          =  FHD_DSC_SLICE_HEIGHT,
			.slice_width           =  FHD_DSC_SLICE_WIDTH,
			.chunk_size            =  FHD_DSC_CHUNK_SIZE,
			.xmit_delay            =  FHD_DSC_XMIT_DELAY,
			.dec_delay             =  FHD_DSC_DEC_DELAY,
			.scale_value           =  FHD_DSC_SCALE_VALUE,
			.increment_interval    =  FHD_DSC_INCREMENT_INTERVAL,
			.decrement_interval    =  FHD_DSC_DECREMENT_INTERVAL,
			.line_bpg_offset       =  FHD_DSC_LINE_BPG_OFFSET,
			.nfl_bpg_offset        =  FHD_DSC_NFL_BPG_OFFSET,
			.slice_bpg_offset      =  FHD_DSC_SLICE_BPG_OFFSET,
			.initial_offset        =  FHD_DSC_INITIAL_OFFSET,
			.final_offset          =  FHD_DSC_FINAL_OFFSET,
			.flatness_minqp        =  FHD_DSC_FLATNESS_MINQP,
			.flatness_maxqp        =  FHD_DSC_FLATNESS_MAXQP,
			.rc_model_size         =  FHD_DSC_RC_MODEL_SIZE,
			.rc_edge_factor        =  FHD_DSC_RC_EDGE_FACTOR,
			.rc_quant_incr_limit0  =  FHD_DSC_RC_QUANT_INCR_LIMIT0,
			.rc_quant_incr_limit1  =  FHD_DSC_RC_QUANT_INCR_LIMIT1,
			.rc_tgt_offset_hi      =  FHD_DSC_RC_TGT_OFFSET_HI,
			.rc_tgt_offset_lo      =  FHD_DSC_RC_TGT_OFFSET_LO,
			.ext_pps_cfg = {
				.enable = 1,
				.rc_buf_thresh = rc_buf_thresh,
				.range_min_qp = range_min_qp,
				.range_max_qp = range_max_qp,
				.range_bpg_ofs = range_bpg_ofs,
			},
		},
#ifdef SPR_IN_SWICTH_ENABLE
		.spr_params = {
			.enable = 1,
			.relay = 0,
			.postalign_en = 1,
			.bypass_dither = 1,
			.custom_header = 11,//0x2C for default set
			.spr_format_type = MTK_PANEL_RGBG_BGRG_TYPE,
			//.rg_xy_swap = 1,
			.mtk_spr_ip_params = panel_boe_nt37707_spr_ip_cfg,
			.spr_switch_type = SPR_SWITCH_TYPE1,
		},

		.spr_output_mode = MTK_PANEL_PACKED_SPR_8_BITS,

		.dsc_params_spr_in = {
			.enable			   =  FHD_SPR_IN_DSC_ENABLE,
			.ver				   =  FHD_SPR_IN_DSC_VER,
			.slice_mode		   =  FHD_SPR_IN_DSC_SLICE_MODE,
			.rgb_swap			   =  FHD_SPR_IN_DSC_RGB_SWAP,
			.dsc_cfg			   =  FHD_SPR_IN_DSC_DSC_CFG,
			.rct_on			   =  FHD_SPR_IN_DSC_RCT_ON,
			.bit_per_channel	   =  FHD_SPR_IN_DSC_BIT_PER_CHANNEL,
			.dsc_line_buf_depth    =  FHD_SPR_IN_DSC_DSC_LINE_BUF_DEPTH,
			.bp_enable			   =  FHD_SPR_IN_DSC_BP_ENABLE,
			.bit_per_pixel		   =  FHD_SPR_IN_DSC_BIT_PER_PIXEL,
			.pic_height		   =  FHD_FRAME_HEIGHT,
			.pic_width			   =  FHD_FRAME_WIDTH,
			.slice_height		   =  FHD_SPR_IN_DSC_SLICE_HEIGHT,
			.slice_width		   =  FHD_SPR_IN_DSC_SLICE_WIDTH,
			.chunk_size		   =  FHD_SPR_IN_DSC_CHUNK_SIZE,
			.xmit_delay		   =  FHD_SPR_IN_DSC_XMIT_DELAY,
			.dec_delay			   =  FHD_SPR_IN_DSC_DEC_DELAY,
			.scale_value		   =  FHD_SPR_IN_DSC_SCALE_VALUE,
			.increment_interval    =  FHD_SPR_IN_DSC_INCREMENT_INTERVAL,
			.decrement_interval    =  FHD_SPR_IN_DSC_DECREMENT_INTERVAL,
			.line_bpg_offset	   =  FHD_SPR_IN_DSC_LINE_BPG_OFFSET,
			.nfl_bpg_offset	   =  FHD_SPR_IN_DSC_NFL_BPG_OFFSET,
			.slice_bpg_offset	   =  FHD_SPR_IN_DSC_SLICE_BPG_OFFSET,
			.initial_offset	   =  FHD_SPR_IN_DSC_INITIAL_OFFSET,
			.final_offset		   =  FHD_SPR_IN_DSC_FINAL_OFFSET,
			.flatness_minqp	   =  FHD_SPR_IN_DSC_FLATNESS_MINQP,
			.flatness_maxqp	   =  FHD_SPR_IN_DSC_FLATNESS_MAXQP,
			.rc_model_size		   =  FHD_SPR_IN_DSC_RC_MODEL_SIZE,
			.rc_edge_factor	   =  FHD_SPR_IN_DSC_RC_EDGE_FACTOR,
			.rc_quant_incr_limit0  =  FHD_SPR_IN_DSC_RC_QUANT_INCR_LIMIT0,
			.rc_quant_incr_limit1  =  FHD_SPR_IN_DSC_RC_QUANT_INCR_LIMIT1,
			.rc_tgt_offset_hi	   =  FHD_SPR_IN_DSC_RC_TGT_OFFSET_HI,
			.rc_tgt_offset_lo	   =  FHD_SPR_IN_DSC_RC_TGT_OFFSET_LO,
			.ext_pps_cfg = {
				.enable = 1,
				.rc_buf_thresh = rc_buf_thresh_spr,
				.range_min_qp = range_min_qp_spr,
				.range_max_qp = range_max_qp_spr,
				.range_bpg_ofs = range_bpg_ofs_spr,
			},
		},
#endif
		.dyn_fps = {
			.switch_en = 1,
			.vact_timing_fps = 120,
		},

#ifdef CONFIG_LCM_DISABLED_CODE
		.cmd_null_pkt_en = NULL_PACKET_EN,
		.cmd_null_pkt_len = NULL_PKT_LEN_360HZ,
		.round_corner_en = 1,
		.corner_pattern_height = ROUND_CORNER_H_TOP_PANEL_BOE_nt37708_PD2509,
		.corner_pattern_height_bot = ROUND_CORNER_H_BOT_PANEL_BOE_nt37708_PD2509,
		.corner_pattern_tp_size = sizeof(top_rc_pattern),
		.corner_pattern_lt_addr = (void *)top_rc_pattern,
#endif

// #ifdef PARTIAL_UPDATE_ENABLE
//		.corner_pattern_size_per_line = (void *)nt37707_cmd_120hz_pattern_size_per_line_putest,
// #endif
		.data_rate = MIPI_DATA_RATE_120HZ,
		.skip_vblank = 6,
		.real_te_duration = 2778,
	},
	[FHD_120] = {
		.pll_clk = MIPI_DATA_RATE_120HZ / 2,
		.cust_esd_check = CUST_ESD_CHECK,
		.esd_check_enable = ESD_CHECK_ENABLE,
		.lcm_esd_check_table[0] = {
			.cmd = 0x0A,
			.count = 1,
			.para_list[0] = 0x9c,
		},
		.physical_width_um = PHYSICAL_WIDTH,
		.physical_height_um = PHYSICAL_HEIGHT,
		.output_mode = MTK_PANEL_DSC_SINGLE_PORT,
		.is_support_dbi = true,
		.lcm_color_mode = MTK_DRM_COLOR_MODE_DISPLAY_P3,
		.dsc_params = {
			.enable                =  FHD_DSC_ENABLE,
			.ver                   =  FHD_DSC_VER,
			.slice_mode            =  FHD_DSC_SLICE_MODE,
			.rgb_swap              =  FHD_DSC_RGB_SWAP,
			.dsc_cfg               =  FHD_DSC_DSC_CFG,
			.rct_on                =  FHD_DSC_RCT_ON,
			.bit_per_channel       =  FHD_DSC_BIT_PER_CHANNEL,
			.dsc_line_buf_depth    =  FHD_DSC_DSC_LINE_BUF_DEPTH,
			.bp_enable             =  FHD_DSC_BP_ENABLE,
			.bit_per_pixel         =  FHD_DSC_BIT_PER_PIXEL,
			.pic_height            =  FHD_FRAME_HEIGHT,
			.pic_width             =  FHD_FRAME_WIDTH,
			.slice_height          =  FHD_DSC_SLICE_HEIGHT,
			.slice_width           =  FHD_DSC_SLICE_WIDTH,
			.chunk_size            =  FHD_DSC_CHUNK_SIZE,
			.xmit_delay            =  FHD_DSC_XMIT_DELAY,
			.dec_delay             =  FHD_DSC_DEC_DELAY,
			.scale_value           =  FHD_DSC_SCALE_VALUE,
			.increment_interval    =  FHD_DSC_INCREMENT_INTERVAL,
			.decrement_interval    =  FHD_DSC_DECREMENT_INTERVAL,
			.line_bpg_offset       =  FHD_DSC_LINE_BPG_OFFSET,
			.nfl_bpg_offset        =  FHD_DSC_NFL_BPG_OFFSET,
			.slice_bpg_offset      =  FHD_DSC_SLICE_BPG_OFFSET,
			.initial_offset        =  FHD_DSC_INITIAL_OFFSET,
			.final_offset          =  FHD_DSC_FINAL_OFFSET,
			.flatness_minqp        =  FHD_DSC_FLATNESS_MINQP,
			.flatness_maxqp        =  FHD_DSC_FLATNESS_MAXQP,
			.rc_model_size         =  FHD_DSC_RC_MODEL_SIZE,
			.rc_edge_factor        =  FHD_DSC_RC_EDGE_FACTOR,
			.rc_quant_incr_limit0  =  FHD_DSC_RC_QUANT_INCR_LIMIT0,
			.rc_quant_incr_limit1  =  FHD_DSC_RC_QUANT_INCR_LIMIT1,
			.rc_tgt_offset_hi      =  FHD_DSC_RC_TGT_OFFSET_HI,
			.rc_tgt_offset_lo      =  FHD_DSC_RC_TGT_OFFSET_LO,
			.ext_pps_cfg = {
				.enable = 1,
				.rc_buf_thresh = rc_buf_thresh,
				.range_min_qp = range_min_qp,
				.range_max_qp = range_max_qp,
				.range_bpg_ofs = range_bpg_ofs,
			},
		},
#ifdef SPR_IN_SWICTH_ENABLE
		.spr_params = {
			.enable = 1,
			.relay = 0,
			.postalign_en = 1,
			.bypass_dither = 1,
			.custom_header = 11,//0x2C for default set
			.spr_format_type = MTK_PANEL_RGBG_BGRG_TYPE,
			//.rg_xy_swap = 1,
			.mtk_spr_ip_params = panel_boe_nt37707_spr_ip_cfg,
			.spr_switch_type = SPR_SWITCH_TYPE1,
		},

		.spr_output_mode = MTK_PANEL_PACKED_SPR_8_BITS,

		.dsc_params_spr_in = {
			.enable			   =  FHD_SPR_IN_DSC_ENABLE,
			.ver				   =  FHD_SPR_IN_DSC_VER,
			.slice_mode		   =  FHD_SPR_IN_DSC_SLICE_MODE,
			.rgb_swap			   =  FHD_SPR_IN_DSC_RGB_SWAP,
			.dsc_cfg			   =  FHD_SPR_IN_DSC_DSC_CFG,
			.rct_on			   =  FHD_SPR_IN_DSC_RCT_ON,
			.bit_per_channel	   =  FHD_SPR_IN_DSC_BIT_PER_CHANNEL,
			.dsc_line_buf_depth    =  FHD_SPR_IN_DSC_DSC_LINE_BUF_DEPTH,
			.bp_enable			   =  FHD_SPR_IN_DSC_BP_ENABLE,
			.bit_per_pixel		   =  FHD_SPR_IN_DSC_BIT_PER_PIXEL,
			.pic_height		   =  FHD_FRAME_HEIGHT,
			.pic_width			   =  FHD_FRAME_WIDTH,
			.slice_height		   =  FHD_SPR_IN_DSC_SLICE_HEIGHT,
			.slice_width		   =  FHD_SPR_IN_DSC_SLICE_WIDTH,
			.chunk_size		   =  FHD_SPR_IN_DSC_CHUNK_SIZE,
			.xmit_delay		   =  FHD_SPR_IN_DSC_XMIT_DELAY,
			.dec_delay			   =  FHD_SPR_IN_DSC_DEC_DELAY,
			.scale_value		   =  FHD_SPR_IN_DSC_SCALE_VALUE,
			.increment_interval    =  FHD_SPR_IN_DSC_INCREMENT_INTERVAL,
			.decrement_interval    =  FHD_SPR_IN_DSC_DECREMENT_INTERVAL,
			.line_bpg_offset	   =  FHD_SPR_IN_DSC_LINE_BPG_OFFSET,
			.nfl_bpg_offset	   =  FHD_SPR_IN_DSC_NFL_BPG_OFFSET,
			.slice_bpg_offset	   =  FHD_SPR_IN_DSC_SLICE_BPG_OFFSET,
			.initial_offset	   =  FHD_SPR_IN_DSC_INITIAL_OFFSET,
			.final_offset		   =  FHD_SPR_IN_DSC_FINAL_OFFSET,
			.flatness_minqp	   =  FHD_SPR_IN_DSC_FLATNESS_MINQP,
			.flatness_maxqp	   =  FHD_SPR_IN_DSC_FLATNESS_MAXQP,
			.rc_model_size		   =  FHD_SPR_IN_DSC_RC_MODEL_SIZE,
			.rc_edge_factor	   =  FHD_SPR_IN_DSC_RC_EDGE_FACTOR,
			.rc_quant_incr_limit0  =  FHD_SPR_IN_DSC_RC_QUANT_INCR_LIMIT0,
			.rc_quant_incr_limit1  =  FHD_SPR_IN_DSC_RC_QUANT_INCR_LIMIT1,
			.rc_tgt_offset_hi	   =  FHD_SPR_IN_DSC_RC_TGT_OFFSET_HI,
			.rc_tgt_offset_lo	   =  FHD_SPR_IN_DSC_RC_TGT_OFFSET_LO,
			.ext_pps_cfg = {
				.enable = 1,
				.rc_buf_thresh = rc_buf_thresh_spr,
				.range_min_qp = range_min_qp_spr,
				.range_max_qp = range_max_qp_spr,
				.range_bpg_ofs = range_bpg_ofs_spr,
			},
		},
#endif
		.dyn_fps = {
			.switch_en = 1,
			.vact_timing_fps = 120,
		},

#ifdef CONFIG_LCM_DISABLED_CODE
		.cmd_null_pkt_en = NULL_PACKET_EN,
		.cmd_null_pkt_len = NULL_PKT_LEN_120HZ,
		.round_corner_en = 1,
		.corner_pattern_height = ROUND_CORNER_H_TOP_PANEL_BOE_nt37708_PD2509,
		.corner_pattern_height_bot = ROUND_CORNER_H_BOT_PANEL_BOE_nt37708_PD2509,
		.corner_pattern_tp_size = sizeof(top_rc_pattern),
		.corner_pattern_lt_addr = (void *)top_rc_pattern,
#endif

// #ifdef PARTIAL_UPDATE_ENABLE
//		.corner_pattern_size_per_line = (void *)nt37707_cmd_120hz_pattern_size_per_line_putest,
// #endif
		.data_rate = MIPI_DATA_RATE_120HZ,
		.skip_vblank = 1,
		.real_te_duration = 8333,
	},
	[FHD_90] = {
		.pll_clk = MIPI_DATA_RATE_120HZ / 2,
		.cust_esd_check = CUST_ESD_CHECK,
		.esd_check_enable = ESD_CHECK_ENABLE,
		.lcm_esd_check_table[0] = {
			.cmd = 0x0A,
			.count = 1,
			.para_list[0] = 0x9c,
		},
		.physical_width_um = PHYSICAL_WIDTH,
		.physical_height_um = PHYSICAL_HEIGHT,
		.output_mode = MTK_PANEL_DSC_SINGLE_PORT,
		.is_support_dbi = true,
		.lcm_color_mode = MTK_DRM_COLOR_MODE_DISPLAY_P3,
		.dsc_params = {
			.enable                =  FHD_DSC_ENABLE,
			.ver                   =  FHD_DSC_VER,
			.slice_mode            =  FHD_DSC_SLICE_MODE,
			.rgb_swap              =  FHD_DSC_RGB_SWAP,
			.dsc_cfg               =  FHD_DSC_DSC_CFG,
			.rct_on                =  FHD_DSC_RCT_ON,
			.bit_per_channel       =  FHD_DSC_BIT_PER_CHANNEL,
			.dsc_line_buf_depth    =  FHD_DSC_DSC_LINE_BUF_DEPTH,
			.bp_enable             =  FHD_DSC_BP_ENABLE,
			.bit_per_pixel         =  FHD_DSC_BIT_PER_PIXEL,
			.pic_height            =  FHD_FRAME_HEIGHT,
			.pic_width             =  FHD_FRAME_WIDTH,
			.slice_height          =  FHD_DSC_SLICE_HEIGHT,
			.slice_width           =  FHD_DSC_SLICE_WIDTH,
			.chunk_size            =  FHD_DSC_CHUNK_SIZE,
			.xmit_delay            =  FHD_DSC_XMIT_DELAY,
			.dec_delay             =  FHD_DSC_DEC_DELAY,
			.scale_value           =  FHD_DSC_SCALE_VALUE,
			.increment_interval    =  FHD_DSC_INCREMENT_INTERVAL,
			.decrement_interval    =  FHD_DSC_DECREMENT_INTERVAL,
			.line_bpg_offset       =  FHD_DSC_LINE_BPG_OFFSET,
			.nfl_bpg_offset        =  FHD_DSC_NFL_BPG_OFFSET,
			.slice_bpg_offset      =  FHD_DSC_SLICE_BPG_OFFSET,
			.initial_offset        =  FHD_DSC_INITIAL_OFFSET,
			.final_offset          =  FHD_DSC_FINAL_OFFSET,
			.flatness_minqp        =  FHD_DSC_FLATNESS_MINQP,
			.flatness_maxqp        =  FHD_DSC_FLATNESS_MAXQP,
			.rc_model_size         =  FHD_DSC_RC_MODEL_SIZE,
			.rc_edge_factor        =  FHD_DSC_RC_EDGE_FACTOR,
			.rc_quant_incr_limit0  =  FHD_DSC_RC_QUANT_INCR_LIMIT0,
			.rc_quant_incr_limit1  =  FHD_DSC_RC_QUANT_INCR_LIMIT1,
			.rc_tgt_offset_hi      =  FHD_DSC_RC_TGT_OFFSET_HI,
			.rc_tgt_offset_lo      =  FHD_DSC_RC_TGT_OFFSET_LO,
			.ext_pps_cfg = {
				.enable = 1,
				.rc_buf_thresh = rc_buf_thresh,
				.range_min_qp = range_min_qp,
				.range_max_qp = range_max_qp,
				.range_bpg_ofs = range_bpg_ofs,
			},
		},
#ifdef SPR_IN_SWICTH_ENABLE
		.spr_params = {
			.enable = 1,
			.relay = 0,
			.postalign_en = 1,
			.bypass_dither = 1,
			.custom_header = 11,//0x2C for default set
			.spr_format_type = MTK_PANEL_RGBG_BGRG_TYPE,
			//.rg_xy_swap = 1,
			.mtk_spr_ip_params = panel_boe_nt37707_spr_ip_cfg,
			.spr_switch_type = SPR_SWITCH_TYPE1,
		},

		.spr_output_mode = MTK_PANEL_PACKED_SPR_8_BITS,

		.dsc_params_spr_in = {
			.enable			   =  FHD_SPR_IN_DSC_ENABLE,
			.ver				   =  FHD_SPR_IN_DSC_VER,
			.slice_mode		   =  FHD_SPR_IN_DSC_SLICE_MODE,
			.rgb_swap			   =  FHD_SPR_IN_DSC_RGB_SWAP,
			.dsc_cfg			   =  FHD_SPR_IN_DSC_DSC_CFG,
			.rct_on			   =  FHD_SPR_IN_DSC_RCT_ON,
			.bit_per_channel	   =  FHD_SPR_IN_DSC_BIT_PER_CHANNEL,
			.dsc_line_buf_depth    =  FHD_SPR_IN_DSC_DSC_LINE_BUF_DEPTH,
			.bp_enable			   =  FHD_SPR_IN_DSC_BP_ENABLE,
			.bit_per_pixel		   =  FHD_SPR_IN_DSC_BIT_PER_PIXEL,
			.pic_height		   =  FHD_FRAME_HEIGHT,
			.pic_width			   =  FHD_FRAME_WIDTH,
			.slice_height		   =  FHD_SPR_IN_DSC_SLICE_HEIGHT,
			.slice_width		   =  FHD_SPR_IN_DSC_SLICE_WIDTH,
			.chunk_size		   =  FHD_SPR_IN_DSC_CHUNK_SIZE,
			.xmit_delay		   =  FHD_SPR_IN_DSC_XMIT_DELAY,
			.dec_delay			   =  FHD_SPR_IN_DSC_DEC_DELAY,
			.scale_value		   =  FHD_SPR_IN_DSC_SCALE_VALUE,
			.increment_interval    =  FHD_SPR_IN_DSC_INCREMENT_INTERVAL,
			.decrement_interval    =  FHD_SPR_IN_DSC_DECREMENT_INTERVAL,
			.line_bpg_offset	   =  FHD_SPR_IN_DSC_LINE_BPG_OFFSET,
			.nfl_bpg_offset	   =  FHD_SPR_IN_DSC_NFL_BPG_OFFSET,
			.slice_bpg_offset	   =  FHD_SPR_IN_DSC_SLICE_BPG_OFFSET,
			.initial_offset	   =  FHD_SPR_IN_DSC_INITIAL_OFFSET,
			.final_offset		   =  FHD_SPR_IN_DSC_FINAL_OFFSET,
			.flatness_minqp	   =  FHD_SPR_IN_DSC_FLATNESS_MINQP,
			.flatness_maxqp	   =  FHD_SPR_IN_DSC_FLATNESS_MAXQP,
			.rc_model_size		   =  FHD_SPR_IN_DSC_RC_MODEL_SIZE,
			.rc_edge_factor	   =  FHD_SPR_IN_DSC_RC_EDGE_FACTOR,
			.rc_quant_incr_limit0  =  FHD_SPR_IN_DSC_RC_QUANT_INCR_LIMIT0,
			.rc_quant_incr_limit1  =  FHD_SPR_IN_DSC_RC_QUANT_INCR_LIMIT1,
			.rc_tgt_offset_hi	   =  FHD_SPR_IN_DSC_RC_TGT_OFFSET_HI,
			.rc_tgt_offset_lo	   =  FHD_SPR_IN_DSC_RC_TGT_OFFSET_LO,
			.ext_pps_cfg = {
				.enable = 1,
				.rc_buf_thresh = rc_buf_thresh_spr,
				.range_min_qp = range_min_qp_spr,
				.range_max_qp = range_max_qp_spr,
				.range_bpg_ofs = range_bpg_ofs_spr,
			},
		},
#endif
		.dyn_fps = {
			.switch_en = 1,
			.vact_timing_fps = 90,
		},
#ifdef CONFIG_LCM_DISABLED_CODE
		.cmd_null_pkt_en = NULL_PACKET_EN,
		.cmd_null_pkt_len = NULL_PKT_LEN_90HZ,
		.round_corner_en = 1,
		.corner_pattern_height = ROUND_CORNER_H_TOP_PANEL_BOE_nt37708_PD2509,
		.corner_pattern_height_bot = ROUND_CORNER_H_BOT_PANEL_BOE_nt37708_PD2509,
		.corner_pattern_tp_size = sizeof(top_rc_pattern),
		.corner_pattern_lt_addr = (void *)top_rc_pattern,
#endif

// #ifdef PARTIAL_UPDATE_ENABLE
//		.corner_pattern_size_per_line = (void *)nt37707_cmd_120hz_pattern_size_per_line_putest,
// #endif
		.data_rate = MIPI_DATA_RATE_120HZ,
		.skip_vblank = 1,
		.real_te_duration = 11111,
	},

	[FHD_60] = {
		.pll_clk = MIPI_DATA_RATE_120HZ / 2,
		.cust_esd_check = CUST_ESD_CHECK,
		.esd_check_enable = ESD_CHECK_ENABLE,
		.lcm_esd_check_table[0] = {
			.cmd = 0x0A,
			.count = 1,
			.para_list[0] = 0x9c,
		},
		.physical_width_um = PHYSICAL_WIDTH,
		.physical_height_um = PHYSICAL_HEIGHT,
		.output_mode = MTK_PANEL_DSC_SINGLE_PORT,
		.is_support_dbi = true,
		.lcm_color_mode = MTK_DRM_COLOR_MODE_DISPLAY_P3,
		.dsc_params = {
			.enable                =  FHD_DSC_ENABLE,
			.ver                   =  FHD_DSC_VER,
			.slice_mode            =  FHD_DSC_SLICE_MODE,
			.rgb_swap              =  FHD_DSC_RGB_SWAP,
			.dsc_cfg               =  FHD_DSC_DSC_CFG,
			.rct_on                =  FHD_DSC_RCT_ON,
			.bit_per_channel       =  FHD_DSC_BIT_PER_CHANNEL,
			.dsc_line_buf_depth    =  FHD_DSC_DSC_LINE_BUF_DEPTH,
			.bp_enable             =  FHD_DSC_BP_ENABLE,
			.bit_per_pixel         =  FHD_DSC_BIT_PER_PIXEL,
			.pic_height            =  FHD_FRAME_HEIGHT,
			.pic_width             =  FHD_FRAME_WIDTH,
			.slice_height          =  FHD_DSC_SLICE_HEIGHT,
			.slice_width           =  FHD_DSC_SLICE_WIDTH,
			.chunk_size            =  FHD_DSC_CHUNK_SIZE,
			.xmit_delay            =  FHD_DSC_XMIT_DELAY,
			.dec_delay             =  FHD_DSC_DEC_DELAY,
			.scale_value           =  FHD_DSC_SCALE_VALUE,
			.increment_interval    =  FHD_DSC_INCREMENT_INTERVAL,
			.decrement_interval    =  FHD_DSC_DECREMENT_INTERVAL,
			.line_bpg_offset       =  FHD_DSC_LINE_BPG_OFFSET,
			.nfl_bpg_offset        =  FHD_DSC_NFL_BPG_OFFSET,
			.slice_bpg_offset      =  FHD_DSC_SLICE_BPG_OFFSET,
			.initial_offset        =  FHD_DSC_INITIAL_OFFSET,
			.final_offset          =  FHD_DSC_FINAL_OFFSET,
			.flatness_minqp        =  FHD_DSC_FLATNESS_MINQP,
			.flatness_maxqp        =  FHD_DSC_FLATNESS_MAXQP,
			.rc_model_size         =  FHD_DSC_RC_MODEL_SIZE,
			.rc_edge_factor        =  FHD_DSC_RC_EDGE_FACTOR,
			.rc_quant_incr_limit0  =  FHD_DSC_RC_QUANT_INCR_LIMIT0,
			.rc_quant_incr_limit1  =  FHD_DSC_RC_QUANT_INCR_LIMIT1,
			.rc_tgt_offset_hi      =  FHD_DSC_RC_TGT_OFFSET_HI,
			.rc_tgt_offset_lo      =  FHD_DSC_RC_TGT_OFFSET_LO,
			.ext_pps_cfg = {
				.enable = 1,
				.rc_buf_thresh = rc_buf_thresh,
				.range_min_qp = range_min_qp,
				.range_max_qp = range_max_qp,
				.range_bpg_ofs = range_bpg_ofs,
			},
		},
#ifdef SPR_IN_SWICTH_ENABLE
		.spr_params = {
			.enable = 1,
			.relay = 0,
			.postalign_en = 1,
			.bypass_dither = 1,
			.custom_header = 11,//0x2C for default set
			.spr_format_type = MTK_PANEL_RGBG_BGRG_TYPE,
			//.rg_xy_swap = 1,
			.mtk_spr_ip_params = panel_boe_nt37707_spr_ip_cfg,
			.spr_switch_type = SPR_SWITCH_TYPE1,
		},

		.spr_output_mode = MTK_PANEL_PACKED_SPR_8_BITS,

		.dsc_params_spr_in = {
			.enable			   =  FHD_SPR_IN_DSC_ENABLE,
			.ver				   =  FHD_SPR_IN_DSC_VER,
			.slice_mode		   =  FHD_SPR_IN_DSC_SLICE_MODE,
			.rgb_swap			   =  FHD_SPR_IN_DSC_RGB_SWAP,
			.dsc_cfg			   =  FHD_SPR_IN_DSC_DSC_CFG,
			.rct_on			   =  FHD_SPR_IN_DSC_RCT_ON,
			.bit_per_channel	   =  FHD_SPR_IN_DSC_BIT_PER_CHANNEL,
			.dsc_line_buf_depth    =  FHD_SPR_IN_DSC_DSC_LINE_BUF_DEPTH,
			.bp_enable			   =  FHD_SPR_IN_DSC_BP_ENABLE,
			.bit_per_pixel		   =  FHD_SPR_IN_DSC_BIT_PER_PIXEL,
			.pic_height		   =  FHD_FRAME_HEIGHT,
			.pic_width			   =  FHD_FRAME_WIDTH,
			.slice_height		   =  FHD_SPR_IN_DSC_SLICE_HEIGHT,
			.slice_width		   =  FHD_SPR_IN_DSC_SLICE_WIDTH,
			.chunk_size		   =  FHD_SPR_IN_DSC_CHUNK_SIZE,
			.xmit_delay		   =  FHD_SPR_IN_DSC_XMIT_DELAY,
			.dec_delay			   =  FHD_SPR_IN_DSC_DEC_DELAY,
			.scale_value		   =  FHD_SPR_IN_DSC_SCALE_VALUE,
			.increment_interval    =  FHD_SPR_IN_DSC_INCREMENT_INTERVAL,
			.decrement_interval    =  FHD_SPR_IN_DSC_DECREMENT_INTERVAL,
			.line_bpg_offset	   =  FHD_SPR_IN_DSC_LINE_BPG_OFFSET,
			.nfl_bpg_offset	   =  FHD_SPR_IN_DSC_NFL_BPG_OFFSET,
			.slice_bpg_offset	   =  FHD_SPR_IN_DSC_SLICE_BPG_OFFSET,
			.initial_offset	   =  FHD_SPR_IN_DSC_INITIAL_OFFSET,
			.final_offset		   =  FHD_SPR_IN_DSC_FINAL_OFFSET,
			.flatness_minqp	   =  FHD_SPR_IN_DSC_FLATNESS_MINQP,
			.flatness_maxqp	   =  FHD_SPR_IN_DSC_FLATNESS_MAXQP,
			.rc_model_size		   =  FHD_SPR_IN_DSC_RC_MODEL_SIZE,
			.rc_edge_factor	   =  FHD_SPR_IN_DSC_RC_EDGE_FACTOR,
			.rc_quant_incr_limit0  =  FHD_SPR_IN_DSC_RC_QUANT_INCR_LIMIT0,
			.rc_quant_incr_limit1  =  FHD_SPR_IN_DSC_RC_QUANT_INCR_LIMIT1,
			.rc_tgt_offset_hi	   =  FHD_SPR_IN_DSC_RC_TGT_OFFSET_HI,
			.rc_tgt_offset_lo	   =  FHD_SPR_IN_DSC_RC_TGT_OFFSET_LO,
			.ext_pps_cfg = {
				.enable = 1,
				.rc_buf_thresh = rc_buf_thresh_spr,
				.range_min_qp = range_min_qp_spr,
				.range_max_qp = range_max_qp_spr,
				.range_bpg_ofs = range_bpg_ofs_spr,
			},
		},
#endif
		.dyn_fps = {
			.switch_en = 1,
			.vact_timing_fps = 60,
		},

#ifdef CONFIG_LCM_DISABLED_CODE
		.cmd_null_pkt_en = NULL_PACKET_EN,
		.cmd_null_pkt_len = NULL_PKT_LEN_60HZ,
		.round_corner_en = 1,
		.corner_pattern_height = ROUND_CORNER_H_TOP_PANEL_BOE_nt37708_PD2509,
		.corner_pattern_height_bot = ROUND_CORNER_H_BOT_PANEL_BOE_nt37708_PD2509,
		.corner_pattern_tp_size = sizeof(top_rc_pattern),
		.corner_pattern_lt_addr = (void *)top_rc_pattern,
#endif

// #ifdef PARTIAL_UPDATE_ENABLE
//		.corner_pattern_size_per_line = (void *)nt37707_cmd_120hz_pattern_size_per_line_putest,
// #endif
		.data_rate = MIPI_DATA_RATE_120HZ,
		.skip_vblank = 1,
		.real_te_duration = 16667,
	},

	[FHD_120_1PULSE] = {
		.pll_clk = MIPI_DATA_RATE_120HZ / 2,
		.cust_esd_check = CUST_ESD_CHECK,
		.esd_check_enable = ESD_CHECK_ENABLE,
		.lcm_esd_check_table[0] = {
			.cmd = 0x0A,
			.count = 1,
			.para_list[0] = 0x9c,
		},
		.physical_width_um = PHYSICAL_WIDTH,
		.physical_height_um = PHYSICAL_HEIGHT,
		.output_mode = MTK_PANEL_DSC_SINGLE_PORT,
		.is_support_dbi = true,
		.lcm_color_mode = MTK_DRM_COLOR_MODE_DISPLAY_P3,
		.dsc_params = {
			.enable                =  FHD_DSC_ENABLE,
			.ver                   =  FHD_DSC_VER,
			.slice_mode            =  FHD_DSC_SLICE_MODE,
			.rgb_swap              =  FHD_DSC_RGB_SWAP,
			.dsc_cfg               =  FHD_DSC_DSC_CFG,
			.rct_on                =  FHD_DSC_RCT_ON,
			.bit_per_channel       =  FHD_DSC_BIT_PER_CHANNEL,
			.dsc_line_buf_depth    =  FHD_DSC_DSC_LINE_BUF_DEPTH,
			.bp_enable             =  FHD_DSC_BP_ENABLE,
			.bit_per_pixel         =  FHD_DSC_BIT_PER_PIXEL,
			.pic_height            =  FHD_FRAME_HEIGHT,
			.pic_width             =  FHD_FRAME_WIDTH,
			.slice_height          =  FHD_DSC_SLICE_HEIGHT,
			.slice_width           =  FHD_DSC_SLICE_WIDTH,
			.chunk_size            =  FHD_DSC_CHUNK_SIZE,
			.xmit_delay            =  FHD_DSC_XMIT_DELAY,
			.dec_delay             =  FHD_DSC_DEC_DELAY,
			.scale_value           =  FHD_DSC_SCALE_VALUE,
			.increment_interval    =  FHD_DSC_INCREMENT_INTERVAL,
			.decrement_interval    =  FHD_DSC_DECREMENT_INTERVAL,
			.line_bpg_offset       =  FHD_DSC_LINE_BPG_OFFSET,
			.nfl_bpg_offset        =  FHD_DSC_NFL_BPG_OFFSET,
			.slice_bpg_offset      =  FHD_DSC_SLICE_BPG_OFFSET,
			.initial_offset        =  FHD_DSC_INITIAL_OFFSET,
			.final_offset          =  FHD_DSC_FINAL_OFFSET,
			.flatness_minqp        =  FHD_DSC_FLATNESS_MINQP,
			.flatness_maxqp        =  FHD_DSC_FLATNESS_MAXQP,
			.rc_model_size         =  FHD_DSC_RC_MODEL_SIZE,
			.rc_edge_factor        =  FHD_DSC_RC_EDGE_FACTOR,
			.rc_quant_incr_limit0  =  FHD_DSC_RC_QUANT_INCR_LIMIT0,
			.rc_quant_incr_limit1  =  FHD_DSC_RC_QUANT_INCR_LIMIT1,
			.rc_tgt_offset_hi      =  FHD_DSC_RC_TGT_OFFSET_HI,
			.rc_tgt_offset_lo      =  FHD_DSC_RC_TGT_OFFSET_LO,
			.ext_pps_cfg = {
				.enable = 1,
				.rc_buf_thresh = rc_buf_thresh,
				.range_min_qp = range_min_qp,
				.range_max_qp = range_max_qp,
				.range_bpg_ofs = range_bpg_ofs,
			},
		},
#ifdef SPR_IN_SWICTH_ENABLE
		.spr_params = {
			.enable = 1,
			.relay = 0,
			.postalign_en = 1,
			.bypass_dither = 1,
			.custom_header = 11,//0x2C for default set
			.spr_format_type = MTK_PANEL_RGBG_BGRG_TYPE,
			//.rg_xy_swap = 1,
			.mtk_spr_ip_params = panel_boe_nt37707_spr_ip_cfg,
			.spr_switch_type = SPR_SWITCH_TYPE1,
		},

		.spr_output_mode = MTK_PANEL_PACKED_SPR_8_BITS,

		.dsc_params_spr_in = {
			.enable			   =  FHD_SPR_IN_DSC_ENABLE,
			.ver				   =  FHD_SPR_IN_DSC_VER,
			.slice_mode		   =  FHD_SPR_IN_DSC_SLICE_MODE,
			.rgb_swap			   =  FHD_SPR_IN_DSC_RGB_SWAP,
			.dsc_cfg			   =  FHD_SPR_IN_DSC_DSC_CFG,
			.rct_on			   =  FHD_SPR_IN_DSC_RCT_ON,
			.bit_per_channel	   =  FHD_SPR_IN_DSC_BIT_PER_CHANNEL,
			.dsc_line_buf_depth    =  FHD_SPR_IN_DSC_DSC_LINE_BUF_DEPTH,
			.bp_enable			   =  FHD_SPR_IN_DSC_BP_ENABLE,
			.bit_per_pixel		   =  FHD_SPR_IN_DSC_BIT_PER_PIXEL,
			.pic_height		   =  FHD_FRAME_HEIGHT,
			.pic_width			   =  FHD_FRAME_WIDTH,
			.slice_height		   =  FHD_SPR_IN_DSC_SLICE_HEIGHT,
			.slice_width		   =  FHD_SPR_IN_DSC_SLICE_WIDTH,
			.chunk_size		   =  FHD_SPR_IN_DSC_CHUNK_SIZE,
			.xmit_delay		   =  FHD_SPR_IN_DSC_XMIT_DELAY,
			.dec_delay			   =  FHD_SPR_IN_DSC_DEC_DELAY,
			.scale_value		   =  FHD_SPR_IN_DSC_SCALE_VALUE,
			.increment_interval    =  FHD_SPR_IN_DSC_INCREMENT_INTERVAL,
			.decrement_interval    =  FHD_SPR_IN_DSC_DECREMENT_INTERVAL,
			.line_bpg_offset	   =  FHD_SPR_IN_DSC_LINE_BPG_OFFSET,
			.nfl_bpg_offset	   =  FHD_SPR_IN_DSC_NFL_BPG_OFFSET,
			.slice_bpg_offset	   =  FHD_SPR_IN_DSC_SLICE_BPG_OFFSET,
			.initial_offset	   =  FHD_SPR_IN_DSC_INITIAL_OFFSET,
			.final_offset		   =  FHD_SPR_IN_DSC_FINAL_OFFSET,
			.flatness_minqp	   =  FHD_SPR_IN_DSC_FLATNESS_MINQP,
			.flatness_maxqp	   =  FHD_SPR_IN_DSC_FLATNESS_MAXQP,
			.rc_model_size		   =  FHD_SPR_IN_DSC_RC_MODEL_SIZE,
			.rc_edge_factor	   =  FHD_SPR_IN_DSC_RC_EDGE_FACTOR,
			.rc_quant_incr_limit0  =  FHD_SPR_IN_DSC_RC_QUANT_INCR_LIMIT0,
			.rc_quant_incr_limit1  =  FHD_SPR_IN_DSC_RC_QUANT_INCR_LIMIT1,
			.rc_tgt_offset_hi	   =  FHD_SPR_IN_DSC_RC_TGT_OFFSET_HI,
			.rc_tgt_offset_lo	   =  FHD_SPR_IN_DSC_RC_TGT_OFFSET_LO,
			.ext_pps_cfg = {
				.enable = 1,
				.rc_buf_thresh = rc_buf_thresh_spr,
				.range_min_qp = range_min_qp_spr,
				.range_max_qp = range_max_qp_spr,
				.range_bpg_ofs = range_bpg_ofs_spr,
			},
		},
#endif
		.dyn_fps = {
			.switch_en = 1,
			.vact_timing_fps = 120,
		},

#ifdef CONFIG_LCM_DISABLED_CODE
		.cmd_null_pkt_en = NULL_PACKET_EN,
		.cmd_null_pkt_len = NULL_PKT_LEN_120HZ,
		.round_corner_en = 1,
		.corner_pattern_height = ROUND_CORNER_H_TOP_PANEL_BOE_nt37708_PD2509,
		.corner_pattern_height_bot = ROUND_CORNER_H_BOT_PANEL_BOE_nt37708_PD2509,
		.corner_pattern_tp_size = sizeof(top_rc_pattern),
		.corner_pattern_lt_addr = (void *)top_rc_pattern,
#endif

// #ifdef PARTIAL_UPDATE_ENABLE
//		.corner_pattern_size_per_line = (void *)nt37707_cmd_120hz_pattern_size_per_line_putest,
// #endif
		.data_rate = MIPI_DATA_RATE_120HZ,
		.skip_vblank = 1,
		.real_te_duration = 8333,
	},

	[FHD_60_1PULSE] = {
		.pll_clk = MIPI_DATA_RATE_120HZ / 2,
		.cust_esd_check = CUST_ESD_CHECK,
		.esd_check_enable = ESD_CHECK_ENABLE,
		.lcm_esd_check_table[0] = {
			.cmd = 0x0A,
			.count = 1,
			.para_list[0] = 0x9c,
		},
		.physical_width_um = PHYSICAL_WIDTH,
		.physical_height_um = PHYSICAL_HEIGHT,
		.output_mode = MTK_PANEL_DSC_SINGLE_PORT,
		.is_support_dbi = true,
		.lcm_color_mode = MTK_DRM_COLOR_MODE_DISPLAY_P3,
		.dsc_params = {
			.enable                =  FHD_DSC_ENABLE,
			.ver                   =  FHD_DSC_VER,
			.slice_mode            =  FHD_DSC_SLICE_MODE,
			.rgb_swap              =  FHD_DSC_RGB_SWAP,
			.dsc_cfg               =  FHD_DSC_DSC_CFG,
			.rct_on                =  FHD_DSC_RCT_ON,
			.bit_per_channel       =  FHD_DSC_BIT_PER_CHANNEL,
			.dsc_line_buf_depth    =  FHD_DSC_DSC_LINE_BUF_DEPTH,
			.bp_enable             =  FHD_DSC_BP_ENABLE,
			.bit_per_pixel         =  FHD_DSC_BIT_PER_PIXEL,
			.pic_height            =  FHD_FRAME_HEIGHT,
			.pic_width             =  FHD_FRAME_WIDTH,
			.slice_height          =  FHD_DSC_SLICE_HEIGHT,
			.slice_width           =  FHD_DSC_SLICE_WIDTH,
			.chunk_size            =  FHD_DSC_CHUNK_SIZE,
			.xmit_delay            =  FHD_DSC_XMIT_DELAY,
			.dec_delay             =  FHD_DSC_DEC_DELAY,
			.scale_value           =  FHD_DSC_SCALE_VALUE,
			.increment_interval    =  FHD_DSC_INCREMENT_INTERVAL,
			.decrement_interval    =  FHD_DSC_DECREMENT_INTERVAL,
			.line_bpg_offset       =  FHD_DSC_LINE_BPG_OFFSET,
			.nfl_bpg_offset        =  FHD_DSC_NFL_BPG_OFFSET,
			.slice_bpg_offset      =  FHD_DSC_SLICE_BPG_OFFSET,
			.initial_offset        =  FHD_DSC_INITIAL_OFFSET,
			.final_offset          =  FHD_DSC_FINAL_OFFSET,
			.flatness_minqp        =  FHD_DSC_FLATNESS_MINQP,
			.flatness_maxqp        =  FHD_DSC_FLATNESS_MAXQP,
			.rc_model_size         =  FHD_DSC_RC_MODEL_SIZE,
			.rc_edge_factor        =  FHD_DSC_RC_EDGE_FACTOR,
			.rc_quant_incr_limit0  =  FHD_DSC_RC_QUANT_INCR_LIMIT0,
			.rc_quant_incr_limit1  =  FHD_DSC_RC_QUANT_INCR_LIMIT1,
			.rc_tgt_offset_hi      =  FHD_DSC_RC_TGT_OFFSET_HI,
			.rc_tgt_offset_lo      =  FHD_DSC_RC_TGT_OFFSET_LO,
			.ext_pps_cfg = {
				.enable = 1,
				.rc_buf_thresh = rc_buf_thresh,
				.range_min_qp = range_min_qp,
				.range_max_qp = range_max_qp,
				.range_bpg_ofs = range_bpg_ofs,
			},
		},
#ifdef SPR_IN_SWICTH_ENABLE
		.spr_params = {
			.enable = 1,
			.relay = 0,
			.postalign_en = 1,
			.bypass_dither = 1,
			.custom_header = 11,//0x2C for default set
			.spr_format_type = MTK_PANEL_RGBG_BGRG_TYPE,
			//.rg_xy_swap = 1,
			.mtk_spr_ip_params = panel_boe_nt37707_spr_ip_cfg,
			.spr_switch_type = SPR_SWITCH_TYPE1,
		},

		.spr_output_mode = MTK_PANEL_PACKED_SPR_8_BITS,

		.dsc_params_spr_in = {
			.enable			   =  FHD_SPR_IN_DSC_ENABLE,
			.ver				   =  FHD_SPR_IN_DSC_VER,
			.slice_mode		   =  FHD_SPR_IN_DSC_SLICE_MODE,
			.rgb_swap			   =  FHD_SPR_IN_DSC_RGB_SWAP,
			.dsc_cfg			   =  FHD_SPR_IN_DSC_DSC_CFG,
			.rct_on			   =  FHD_SPR_IN_DSC_RCT_ON,
			.bit_per_channel	   =  FHD_SPR_IN_DSC_BIT_PER_CHANNEL,
			.dsc_line_buf_depth    =  FHD_SPR_IN_DSC_DSC_LINE_BUF_DEPTH,
			.bp_enable			   =  FHD_SPR_IN_DSC_BP_ENABLE,
			.bit_per_pixel		   =  FHD_SPR_IN_DSC_BIT_PER_PIXEL,
			.pic_height		   =  FHD_FRAME_HEIGHT,
			.pic_width			   =  FHD_FRAME_WIDTH,
			.slice_height		   =  FHD_SPR_IN_DSC_SLICE_HEIGHT,
			.slice_width		   =  FHD_SPR_IN_DSC_SLICE_WIDTH,
			.chunk_size		   =  FHD_SPR_IN_DSC_CHUNK_SIZE,
			.xmit_delay		   =  FHD_SPR_IN_DSC_XMIT_DELAY,
			.dec_delay			   =  FHD_SPR_IN_DSC_DEC_DELAY,
			.scale_value		   =  FHD_SPR_IN_DSC_SCALE_VALUE,
			.increment_interval    =  FHD_SPR_IN_DSC_INCREMENT_INTERVAL,
			.decrement_interval    =  FHD_SPR_IN_DSC_DECREMENT_INTERVAL,
			.line_bpg_offset	   =  FHD_SPR_IN_DSC_LINE_BPG_OFFSET,
			.nfl_bpg_offset	   =  FHD_SPR_IN_DSC_NFL_BPG_OFFSET,
			.slice_bpg_offset	   =  FHD_SPR_IN_DSC_SLICE_BPG_OFFSET,
			.initial_offset	   =  FHD_SPR_IN_DSC_INITIAL_OFFSET,
			.final_offset		   =  FHD_SPR_IN_DSC_FINAL_OFFSET,
			.flatness_minqp	   =  FHD_SPR_IN_DSC_FLATNESS_MINQP,
			.flatness_maxqp	   =  FHD_SPR_IN_DSC_FLATNESS_MAXQP,
			.rc_model_size		   =  FHD_SPR_IN_DSC_RC_MODEL_SIZE,
			.rc_edge_factor	   =  FHD_SPR_IN_DSC_RC_EDGE_FACTOR,
			.rc_quant_incr_limit0  =  FHD_SPR_IN_DSC_RC_QUANT_INCR_LIMIT0,
			.rc_quant_incr_limit1  =  FHD_SPR_IN_DSC_RC_QUANT_INCR_LIMIT1,
			.rc_tgt_offset_hi	   =  FHD_SPR_IN_DSC_RC_TGT_OFFSET_HI,
			.rc_tgt_offset_lo	   =  FHD_SPR_IN_DSC_RC_TGT_OFFSET_LO,
			.ext_pps_cfg = {
				.enable = 1,
				.rc_buf_thresh = rc_buf_thresh_spr,
				.range_min_qp = range_min_qp_spr,
				.range_max_qp = range_max_qp_spr,
				.range_bpg_ofs = range_bpg_ofs_spr,
			},
		},
#endif
		.dyn_fps = {
			.switch_en = 1,
			.vact_timing_fps = 60,
		},

#ifdef CONFIG_LCM_DISABLED_CODE
		.cmd_null_pkt_en = NULL_PACKET_EN,
		.cmd_null_pkt_len = NULL_PKT_LEN_60HZ,
		.round_corner_en = 1,
		.corner_pattern_height = ROUND_CORNER_H_TOP_PANEL_BOE_nt37708_PD2509,
		.corner_pattern_height_bot = ROUND_CORNER_H_BOT_PANEL_BOE_nt37708_PD2509,
		.corner_pattern_tp_size = sizeof(top_rc_pattern),
		.corner_pattern_lt_addr = (void *)top_rc_pattern,
#endif

// #ifdef PARTIAL_UPDATE_ENABLE
//		.corner_pattern_size_per_line = (void *)nt37707_cmd_120hz_pattern_size_per_line_putest,
// #endif
		.data_rate = MIPI_DATA_RATE_120HZ,
		.skip_vblank = 1,
		.real_te_duration = 16667,
	},
};


#ifdef CONFIG_MTK_RES_SWITCH_ON_AP
static enum RES_SWITCH_TYPE mtk_get_res_switch_type(void)
{
	lcm_info("res_switch_type: %d\n", res_switch_type);
	return res_switch_type;
}
#endif

#ifdef SPR_IN_SWICTH_ENABLE
static int lcm_set_spr_cmdq(void *dsi, struct drm_panel *panel, dcs_grp_write_gce cb,
	void *handle, unsigned int en)
{
	static struct mtk_panel_para_table panel_spr_on_tb[] = {
		/* SPR on */
		{0x06, {0xF0, 0x55, 0xAA, 0x52, 0x08, 0x07}},
		{0x02, {0xB0, 0x8C}},
		{0x02, {0x03, 0x00}},
		{0x26, {0xA9,0x01,0x00,0xA2,0x00,0x17,0x07,0x02,0x03,0xDE,0x08,0x0E,0x00,0x01,0x34,0x25,0x31,0x04,0x25,
			0x00,
				0x02,0x01,0xDD,0x00,0x00,0x5F,0x00,0x00,0x00,0x00,
				0x01,0x00,0xA2,0x18,0x1A,0x00,0x00,0x00}},
	};

	static struct mtk_panel_para_table panel_spr_off_tb[] = {
		/* SPR off */
		{0x06, {0xF0, 0x55, 0xAA, 0x52, 0x08, 0x07}},
		{0x02, {0xB0, 0x0C}},
		{0x02, {0x03, 0x10}},
		{0x26, {0xA9,0x01,0x00,0xA2,0x00,0x17,0x07,0x02,0x03,0xDE,0x08,0x0E,0x00,0x10,0x34,0x25,0x30,0x14,0x25,
			0x00,
				0x02,0x01,0xDD,0x00,0x00,0x4F,0x00,0x00,0x00,0x00,
				0x01,0x00,0xA2,0x18,0x1A,0x00,0x00,0x00}},
	};

	lcm_debug("en %d\n", en);

	/* ddic spr off */
	if (en == 0xfefe) {
		panel_spr_enable = false;
		return -1;
	}

	/* ddic spr on */
	if (en == 0xeeee) {
		panel_spr_enable = true;
		return -1;
	}

	if (!cb)
		return -1;

	if (!handle)
		return -1;

	if (en)
		cb(dsi, handle, panel_spr_on_tb, ARRAY_SIZE(panel_spr_on_tb));
	else
		cb(dsi, handle, panel_spr_off_tb, ARRAY_SIZE(panel_spr_off_tb));

	return 0;
}
#endif


static struct mtk_panel_funcs ext_funcs = {
	.set_backlight_cmdq = lcm_setbacklight_cmdq,
	.ext_param_set = mtk_panel_ext_param_set,
	.ext_param_get = mtk_panel_ext_param_get,
#ifdef CONFIG_MTK_RES_SWITCH_ON_AP
	.get_res_switch_type = mtk_get_res_switch_type,
#endif
	.mode_switch = mode_switch,
//	.lcm_pre_prepare = lcm_pre_prepare,
//	.lcm_post_unprepare = lcm_post_unprepare,
#ifdef SPR_IN_SWICTH_ENABLE
	.set_spr_cmdq = lcm_set_spr_cmdq,
#endif
};


#endif

static int lcm_get_modes(struct drm_panel *panel, struct drm_connector *connector)
{
	struct drm_display_mode *mode[MODE_NUM];
//	int i =0;

	mode[0] = drm_mode_duplicate(connector->dev, &display_mode[0]);
	if (!mode[0]) {
		dev_info(connector->dev->dev, "failed to add mode %ux%ux@%u\n",
			display_mode[0].hdisplay, display_mode[0].vdisplay,
			drm_mode_vrefresh(&display_mode[0]));
		return -ENOMEM;
	}

	mode[0]->type = DRM_MODE_TYPE_DRIVER | DRM_MODE_TYPE_PREFERRED;
	drm_mode_probed_add(connector, mode[0]);
	drm_mode_set_name(mode[0]);

	lcm_info("The number of display mode is %d\n", MODE_NUM);
#ifdef CONFIG_LCM_DISABLED_CODE  //mark: only 120hz mode
	for (i = 1; i < MODE_NUM; i++) {
		mode[i] = drm_mode_duplicate(connector->dev, &display_mode[i]);
		if (!mode[i]) {
			dev_info(connector->dev->dev, "not enough memory\n");
			return -ENOMEM;
		}

		mode[i]->type = DRM_MODE_TYPE_DRIVER;
		drm_mode_probed_add(connector, mode[i]);
		if (i == FHD_120
#ifdef CONFIG_MTK_RES_SWITCH_ON_AP
		   || i == VFHD_120
#endif
		   )
			snprintf(mode[i]->name, DRM_DISPLAY_MODE_LEN, "%dx%d%s",
				 mode[i]->hdisplay, mode[i]->vdisplay, "x120cmdx3x120");
		else if (i == FHD_90
#ifdef CONFIG_MTK_RES_SWITCH_ON_AP
			|| i == VFHD_90
#endif
			)
			snprintf(mode[i]->name, DRM_DISPLAY_MODE_LEN, "%dx%d%s",
				 mode[i]->hdisplay, mode[i]->vdisplay, "x90cmdx3x90");
		else if (i == FHD_60
#ifdef CONFIG_MTK_RES_SWITCH_ON_AP
			|| i == VFHD_60
#endif
			)
			snprintf(mode[i]->name, DRM_DISPLAY_MODE_LEN, "%dx%d%s",
				 mode[i]->hdisplay, mode[i]->vdisplay, "x60cmdx3x60");
		else if (i == FHD_120_1PULSE
#ifdef CONFIG_MTK_RES_SWITCH_ON_AP
		   || i == VFHD_120_1PULSE
#endif
		   )
			snprintf(mode[i]->name, DRM_DISPLAY_MODE_LEN, "%dx%d%s",
				 mode[i]->hdisplay, mode[i]->vdisplay, "x120cmdx4x120");
		else if (i == FHD_60_1PULSE
#ifdef CONFIG_MTK_RES_SWITCH_ON_AP
			|| i == VFHD_60_1PULSE
#endif
			)
			snprintf(mode[i]->name, DRM_DISPLAY_MODE_LEN, "%dx%d%s",
				 mode[i]->hdisplay, mode[i]->vdisplay, "x60cmdx4x60");
		else
			drm_mode_set_name(mode[i]);
	}
#endif
	connector->display_info.width_mm = 64;
	connector->display_info.height_mm = 129;

	return MODE_NUM;
}

static const struct drm_panel_funcs lcm_drm_funcs = {
	.disable = lcm_disable,
	.unprepare = lcm_unprepare,
	.prepare = lcm_prepare,
	.enable = lcm_enable,
	.get_modes = lcm_get_modes,
};


static int lcm_probe(struct mipi_dsi_device *dsi)
{
	struct device *dev = &dsi->dev;
	struct lcm *ctx;
	struct device_node *backlight;
	struct device_node *dsi_node, *remote_node = NULL, *endpoint = NULL;
	int ret;
//	int mte_value = 0;
#ifdef CONFIG_MTK_RES_SWITCH_ON_AP
	int value = 0;
#endif

	pr_info("%s+\n", __func__);
	dsi_node = of_get_parent(dev->of_node);
	if (dsi_node) {
		endpoint = of_graph_get_next_endpoint(dsi_node, NULL);
		if (endpoint) {
			remote_node = of_graph_get_remote_port_parent(endpoint);
			if (!remote_node) {
				pr_info("No panel connected,skip probe lcm\n");
				return -ENODEV;
			}
			pr_info("device node name:%s\n", remote_node->name);
		}
	}
	if (remote_node != dev->of_node) {
		pr_info("%s+ skip probe due to not current lcm\n", __func__);
		return -ENODEV;
	}

	ctx = devm_kzalloc(dev, sizeof(struct lcm), GFP_KERNEL);
	if (!ctx)
		return -ENOMEM;

	mipi_dsi_set_drvdata(dsi, ctx);

	ctx->dev = dev;
	dsi->lanes = 4;
	dsi->format = MIPI_DSI_FMT_RGB888;

	dsi->mode_flags = MIPI_DSI_MODE_LPM | MIPI_DSI_MODE_NO_EOT_PACKET
			 | MIPI_DSI_CLOCK_NON_CONTINUOUS;

#ifdef CONFIG_MTK_RES_SWITCH_ON_AP
	ret = of_property_read_u32(dev->of_node, "res-switch", &value);
	if (!ret)
		res_switch_type = (enum RES_SWITCH_TYPE)value;
	else
		lcm_err("res-switch read failure\n");
	lcm_info("res_switch_type = %d\n", res_switch_type);
#endif

	backlight = of_parse_phandle(dev->of_node, "backlight", 0);
	if (backlight) {
		ctx->backlight = of_find_backlight_by_node(backlight);
		of_node_put(backlight);

		if (!ctx->backlight)
			return -EPROBE_DEFER;
	}

	if (lcm_panel_power_regulator_init(dev, ctx))
		pr_info("%s, lcm_panel_power_regulator_init Failed\n", __func__);

#ifdef CONFIG_LCM_DISABLED_CODE  // mark: remove panel power on seq

	//lcm_set_regulator(ctx->oled_vddi, 1);
	usleep_range(2000, 2100);
	//lcm_set_regulator(ctx->oled_vci, 1);
	usleep_range(2000, 2100);
	gpiod_set_value(ctx->vddr_gpio, 1);
	usleep_range(2000, 2100);
	//nvtchip_power_on(ctx);

		cpd2454_panel_power_on {
			type =
				"regulator,enable", "vddi-supply",
				"delay,usleep", "1000 1100",
				"gpio,high", "vddr-gpios",
				"delay,usleep", "1000 1100",
				"regulator,enable", "vci-supply",
				"delay,usleep", "13000 13100",
				"pinctrl", "default";
		};

	lcm_set_regulator(ctx->vddi_supply, 1);
	usleep_range(1000, 1100);

	gpiod_set_value(ctx->vddr_gpio, 1);
	usleep_range(1000, 1100);

	lcm_set_regulator(ctx->vci_supply, 1);
	usleep_range(13000, 13100);

#endif

#ifndef CONFIG_MTK_DISP_NO_LK
	ctx->prepared = true;
	ctx->enabled = true;
#endif

	drm_panel_init(&ctx->panel, dev, &lcm_drm_funcs, DRM_MODE_CONNECTOR_DSI);
	ctx->panel.dev = dev;
	ctx->panel.funcs = &lcm_drm_funcs;

	drm_panel_add(&ctx->panel);

	ret = mipi_dsi_attach(dsi);
	if (ret < 0)
		drm_panel_remove(&ctx->panel);

#if defined(CONFIG_MTK_PANEL_EXT)
	mtk_panel_tch_handle_reg(&ctx->panel);
	ret = mtk_panel_ext_create(dev, &ext_params[0], &ext_funcs, &ctx->panel);
	if (ret < 0)
		return ret;
#endif

	pr_info("%s-\n", __func__);

	return ret;
}

static void lcm_remove(struct mipi_dsi_device *dsi)
{
	struct lcm *ctx = mipi_dsi_get_drvdata(dsi);
#if defined(CONFIG_MTK_PANEL_EXT)
	struct mtk_panel_ctx *ext_ctx = find_panel_ctx(&ctx->panel);
#endif

#if defined(CONFIG_MTK_PANEL_EXT)
	if (ext_ctx) {
		mtk_panel_detach(ext_ctx);
		mtk_panel_remove(ext_ctx);
	}
#endif
}

static const struct of_device_id lcm_of_match[] = {
	{ .compatible = "nt37708,alpha,cmd,cpd2454", },
	{ }
};

MODULE_DEVICE_TABLE(of, lcm_of_match);

static struct mipi_dsi_driver lcm_driver = {
	.probe = lcm_probe,
	.remove = lcm_remove,
	.driver = {
		.name = "panel-nt37708-alpha-cmd-cpd2454",
		.owner = THIS_MODULE,
		.of_match_table = lcm_of_match,
	},
};

module_mipi_dsi_driver(lcm_driver);

MODULE_AUTHOR("Mark Xu <mark.xu@mediatek.com>");
MODULE_DESCRIPTION("NT37708 ALPHA CMD CPD2454 Panel Driver");
MODULE_LICENSE("GPL");
