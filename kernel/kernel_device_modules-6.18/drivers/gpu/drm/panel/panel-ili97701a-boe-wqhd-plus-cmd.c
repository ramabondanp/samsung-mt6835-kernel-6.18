// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023 MediaTek Inc.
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

#include "panel-ili97701a-boe-wqhd-plus-cmd.h"
#define PANEL_INIT_V2 0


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
	struct gpio_desc *vddi_gpio;
	//struct gpio_desc *ason_0p8_gpio;
	//struct gpio_desc *ason_1p8_gpio;
	//struct gpio_desc *ason_1p2_gpio;
	//struct gpio_desc *ccm_1p2_gpio;
	//struct regulator *oled_vddi;
	//struct regulator *oled_vci;
	struct regulator *vci_supply;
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
	if (m_vrefresh == 144)
		ret = WQHD_144;
	else if (m_vrefresh == 120)
		ret = WQHD_120;
	else if (m_vrefresh == 60)
		ret = WQHD_60;
	else if (m_vrefresh == 90)
		ret = WQHD_90;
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
	devm_gpiod_put(ctx->dev, ctx->reset_gpio);
#ifndef MTK_EVB_BOARD_KEEP_POWER_ON
	ctx->vddr_gpio = devm_gpiod_get_index(ctx->dev, "vddr", 0, GPIOD_OUT_HIGH);
	if (IS_ERR(ctx->vddr_gpio)) {
		pr_info("%s: cannot get vddr_gpio %ld\n",
			__func__, PTR_ERR(ctx->vddr_gpio));
		return PTR_ERR(ctx->vddr_gpio);
	}
	devm_gpiod_put(ctx->dev, ctx->vddr_gpio);
	ctx->vddi_gpio = devm_gpiod_get_index(ctx->dev, "vddi", 0, GPIOD_OUT_HIGH);
	if (IS_ERR(ctx->vddi_gpio)) {
		pr_info("%s: cannot get vddi_gpio %ld\n",
			__func__, PTR_ERR(ctx->vddi_gpio));
		return PTR_ERR(ctx->vddi_gpio);
	}
	devm_gpiod_put(ctx->dev, ctx->vddi_gpio);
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
#ifndef MTK_EVB_BOARD_KEEP_POWER_ON
	gpiod_set_value(ctx->vddi_gpio, 1);
	usleep_range(3000, 3100);
	gpiod_set_value(ctx->vddr_gpio, 1);
	usleep_range(5000, 5100);
	lcm_set_regulator(ctx->vci_supply, 1);
	usleep_range(3000, 3100);
#endif
	gpiod_set_value(ctx->reset_gpio, 1);
	usleep_range(3000, 3100);
	gpiod_set_value(ctx->reset_gpio, 0);
	usleep_range(3000, 3100);
	gpiod_set_value(ctx->reset_gpio, 1);
	usleep_range(35000, 35100);
	pr_info("%s-\n", __func__);
	return ret;
}
static int lcm_panel_power_disable(struct lcm *ctx)
{
	int ret = 0;

	pr_info("%s+\n", __func__);
	gpiod_set_value(ctx->reset_gpio, 0);
	usleep_range(4000, 4100);
#ifndef MTK_EVB_BOARD_KEEP_POWER_ON
	lcm_set_regulator(ctx->vci_supply, 0);
	usleep_range(6000, 6100);
	gpiod_set_value(ctx->vddr_gpio, 0);
	usleep_range(8000, 8100);
	lcm_set_regulator(ctx->oled_vddi, 0);
	usleep_range(5000, 5100);
#endif
	pr_info("%s-\n", __func__);
	return ret;
}
static int lcm_panel_init(struct drm_panel *panel)
{
	struct lcm *ctx;
	int mode_id = -1;
	struct drm_display_mode *m;

	ctx = panel_to_lcm(panel);
	lcm_info("%s++\n", __func__);
	if (!panel) {
		pr_err("%s error, panel is NULL\n", __func__);
		return -1;
	}
#ifndef MTK_EVB_BOARD_KEEP_POWER_ON
	push_table(ctx, cmd_set_pmic_6020, ARRAY_SIZE(cmd_set_pmic_6020), 0);
#endif
	push_table(ctx, init_setting_wqhd_144hz, ARRAY_SIZE(init_setting_wqhd_144hz), 0);

	m = ctx->m;
	mode_id = get_mode_enum(m);
	lcm_info("%s mode_id = %d, dvt_version:%d,\n", __func__, mode_id, ctx->dvv);

	switch (mode_id) {
	case WQHD_60:
		push_table(ctx, cmd_set_fps_60hz_1pluse_dv1, ARRAY_SIZE(cmd_set_fps_60hz_1pluse_dv1), 0);
		break;
	case WQHD_90:
		push_table(ctx, cmd_set_fps_90hz_1pluse_dv1, ARRAY_SIZE(cmd_set_fps_90hz_1pluse_dv1), 0);
		break;
	case WQHD_120:
		push_table(ctx, cmd_set_fps_120hz_1pluse_dv1, ARRAY_SIZE(cmd_set_fps_120hz_1pluse_dv1), 0);
		break;
	default:
		lcm_info("run init_setting_wqhd_144hz\n");
		//push_table(ctx, init_setting_wqhd_144hz, ARRAY_SIZE(init_setting_wqhd_144hz), 0);
		break;
	}
	lcm_info("%s --\n", __func__);
	return 0;
}

#if PANEL_INIT_V2
static int lcm_panel_init_v2(void *dsi_drv, struct drm_panel *panel, void *handle, mtk_dsi_ddic_cmd cb,
			struct mtk_dsi_cmd_option *cmd_opt)
{
	struct lcm *ctx = NULL;
	int mode_id = -1;
	struct drm_display_mode *m;
	static struct mipi_dsi_msg set_pmic[ARRAY_SIZE(cmd_set_pmic_6020)] = { 0 };
	static struct mipi_dsi_msg init_wqhd_144hz[ARRAY_SIZE(init_setting_wqhd_144hz)] = { 0 };
	static struct mipi_dsi_msg set_fps_60hz[ARRAY_SIZE(cmd_set_fps_60hz_1pluse_dv1)] = { 0 };
	static struct mipi_dsi_msg set_fps_90hz[ARRAY_SIZE(cmd_set_fps_90hz_1pluse_dv1)] = { 0 };
	static struct mipi_dsi_msg set_fps_120hz[ARRAY_SIZE(cmd_set_fps_120hz_1pluse_dv1)] = { 0 };
	static int flag;
	int i;

	ctx = panel_to_lcm(panel);
	lcm_info("%s++\n", __func__);
	if (!panel) {
		pr_err("%s error, panel is NULL\n", __func__);
		return -1;
	}

	if (!flag) {
		flag = 1;
		for (i = 0; i < ARRAY_SIZE(cmd_set_pmic_6020); i++) {
			set_pmic[i].tx_len = cmd_set_pmic_6020[i].count;
			set_pmic[i].tx_buf = cmd_set_pmic_6020[i].para_list;
		}
		for (i = 0; i < ARRAY_SIZE(init_setting_wqhd_144hz); i++) {
			init_wqhd_144hz[i].tx_len= init_setting_wqhd_144hz[i].count;
			init_wqhd_144hz[i].tx_buf = init_setting_wqhd_144hz[i].para_list;
		}
		for (i = 0; i < ARRAY_SIZE(cmd_set_fps_60hz_1pluse_dv1); i++) {
			set_fps_60hz[i].tx_len = cmd_set_fps_60hz_1pluse_dv1[i].count;
			set_fps_60hz[i].tx_buf = cmd_set_fps_60hz_1pluse_dv1[i].para_list;
		}
		for (i = 0; i < ARRAY_SIZE(cmd_set_fps_90hz_1pluse_dv1); i++) {
			set_fps_90hz[i].tx_len = cmd_set_fps_90hz_1pluse_dv1[i].count;
			set_fps_90hz[i].tx_buf = cmd_set_fps_90hz_1pluse_dv1[i].para_list;
		}
		for (i = 0; i < ARRAY_SIZE(cmd_set_fps_120hz_1pluse_dv1); i++) {
			set_fps_120hz[i].tx_len = cmd_set_fps_120hz_1pluse_dv1[i].count;
			set_fps_120hz[i].tx_buf = cmd_set_fps_120hz_1pluse_dv1[i].para_list;
		}
	}

#ifndef MTK_EVB_BOARD_KEEP_POWER_ON
	struct mtk_dsi_cmd_msg cmd_msg_set_pmic = {
		.is_rd = 0, /* 0:write 1:read */
		.is_package = 0,
		.rd_to_slot = 0,
		.cmd_num = ARRAY_SIZE(cmd_set_pmic_6020),
		.transfer_mode = PACKET_LP_MODE,
		.cmd_msg = set_pmic,
	};
#endif
	struct mtk_dsi_cmd_msg cmd_msg_init_wqhd_144hz = {
		.is_rd = 0, /* 0:write 1:read */
		.is_package = 0,
		.rd_to_slot = 0,
		.cmd_num = ARRAY_SIZE(init_setting_wqhd_144hz),
		.transfer_mode = PACKET_LP_MODE,
		.cmd_msg = init_wqhd_144hz,
	};
	struct mtk_dsi_cmd_msg cmd_msg_set_fps_60hz = {
		.is_rd = 0, /* 0:write 1:read */
		.is_package = 0,
		.rd_to_slot = 0,
		.cmd_num = ARRAY_SIZE(cmd_set_fps_60hz_1pluse_dv1),
		.transfer_mode = PACKET_LP_MODE,
		.cmd_msg = set_fps_60hz,
	};
	struct mtk_dsi_cmd_msg cmd_msg_set_fps_90hz = {
		.is_rd = 0, /* 0:write 1:read */
		.is_package = 0,
		.rd_to_slot = 0,
		.cmd_num = ARRAY_SIZE(cmd_set_fps_90hz_1pluse_dv1),
		.transfer_mode = PACKET_LP_MODE,
		.cmd_msg = set_fps_90hz,
	};
	struct mtk_dsi_cmd_msg cmd_msg_set_fps_120hz = {
		.is_rd = 0, /* 0:write 1:read */
		.is_package = 0,
		.rd_to_slot = 0,
		.cmd_num = ARRAY_SIZE(cmd_set_fps_120hz_1pluse_dv1),
		.transfer_mode = PACKET_LP_MODE,
		.cmd_msg = set_fps_120hz,
	};

#ifndef MTK_EVB_BOARD_KEEP_POWER_ON
	cb(dsi_drv, handle, cmd_opt, &cmd_msg_set_pmic);
#endif
	cb(dsi_drv, handle, cmd_opt, &cmd_msg_init_wqhd_144hz);

	m = ctx->m;
	mode_id = get_mode_enum(m);
	lcm_info("%s mode_id = %d, dvt_version:%d,\n", __func__, mode_id, ctx->dvv);

	switch (mode_id) {
	case WQHD_60:
		cb(dsi_drv, handle, cmd_opt, &cmd_msg_set_fps_60hz);
		break;
	case WQHD_90:
		cb(dsi_drv, handle, cmd_opt, &cmd_msg_set_fps_90hz);
		break;
	case WQHD_120:
		cb(dsi_drv, handle, cmd_opt, &cmd_msg_set_fps_120hz);
		break;
	default:
		lcm_info("run init_setting_wqhd_144hz\n");
		break;
	}

	lcm_info("%s --\n", __func__);
	return 0;
}
#endif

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

#if PANEL_INIT_V2
static int lcm_panel_deinit_v2(void *dsi_drv, struct drm_panel *panel, void *handle, mtk_dsi_ddic_cmd cb,
			struct mtk_dsi_cmd_option *cmd_opt)
{
	int i;
	static int flag;
	struct lcm *ctx = panel_to_lcm(panel);
	static struct mipi_dsi_msg deinit_cmd[ARRAY_SIZE(lcm_suspend_setting)] = { 0 };

	lcm_info("%s +\n", __func__);
	if (!ctx->prepared)
		return 0;

	if (!flag) {
		flag = 1;
		for (i = 0; i < ARRAY_SIZE(lcm_suspend_setting); i++) {
			deinit_cmd[i].tx_len= lcm_suspend_setting[i].count;
			deinit_cmd[i].tx_buf = lcm_suspend_setting[i].para_list;
		}
	}

	struct mtk_dsi_cmd_msg deinit_msg = {
		.is_rd = 0, /* 0:write 1:read */
		.is_package = 0,
		.rd_to_slot = 0,
		.cmd_num = ARRAY_SIZE(lcm_suspend_setting),
		.transfer_mode = PACKET_LP_MODE,
		.cmd_msg = deinit_cmd,
	};

	cb(dsi_drv, handle, cmd_opt, &deinit_msg);

	lcm_info("%s -\n", __func__);
	return 0;
}
#endif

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
	[WQHD_144] = {
		.clock = 676953, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     FHD_FRAME_WIDTH,
		.hsync_start =  FHD_FRAME_WIDTH + HFP,
		.hsync_end =    FHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       FHD_FRAME_WIDTH + HFP + HSA + HBP, //1440 + 30
		.vdisplay =     FHD_FRAME_HEIGHT,
		.vsync_start =  FHD_FRAME_HEIGHT + VFP,
		.vsync_end =    FHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       FHD_FRAME_HEIGHT + VFP + VSA + VBP, //3168 + 30
	},
	[WQHD_120] = {
		.clock = 564173, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     FHD_FRAME_WIDTH,
		.hsync_start =  FHD_FRAME_WIDTH + HFP,
		.hsync_end =    FHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       FHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     FHD_FRAME_HEIGHT,
		.vsync_start =  FHD_FRAME_HEIGHT + VFP,
		.vsync_end =    FHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       FHD_FRAME_HEIGHT + VFP + VSA + VBP,
	},
	[WQHD_90] = {
		.clock = 423096, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     FHD_FRAME_WIDTH,
		.hsync_start =  FHD_FRAME_WIDTH + HFP,
		.hsync_end =    FHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       FHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     FHD_FRAME_HEIGHT,
		.vsync_start =  FHD_FRAME_HEIGHT + VFP,
		.vsync_end =    FHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       FHD_FRAME_HEIGHT + VFP + VSA + VBP,
	},
	[WQHD_60] = {
		.clock = 282064, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     FHD_FRAME_WIDTH,
		.hsync_start =  FHD_FRAME_WIDTH + HFP,
		.hsync_end =    FHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       FHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     FHD_FRAME_HEIGHT,
		.vsync_start =  FHD_FRAME_HEIGHT + VFP,
		.vsync_end =    FHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       FHD_FRAME_HEIGHT + VFP + VSA + VBP,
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
	[VFHD_72_360TE] = {
		.clock = 195005, /* htotal * vtotal * vrefresh / 1000 */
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
	[VFHD_90_1PULSE] = {
		.clock = 244575, /* htotal * vtotal * vrefresh / 1000 */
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
	[VFHD_120_6PULSE] = {
		.clock = 327672, /* htotal * vtotal * vrefresh / 1000 */
		.hdisplay =     VFHD_FRAME_WIDTH,
		.hsync_start =  VFHD_FRAME_WIDTH + HFP,
		.hsync_end =    VFHD_FRAME_WIDTH + HFP + HSA,
		.htotal =       VFHD_FRAME_WIDTH + HFP + HSA + HBP,
		.vdisplay =     VFHD_FRAME_HEIGHT,
		.vsync_start =  VFHD_FRAME_HEIGHT + VFP,
		.vsync_end =    VFHD_FRAME_HEIGHT + VFP + VSA,
		.vtotal =       VFHD_FRAME_HEIGHT + VFP + VSA + VBP + OFST_6PLUSE,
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

	if (!connector || !panel) {
		lcm_err("invalid param\n");
		return -1;
	}
	mode_id = get_mode_enum(get_mode_by_id(connector, mode));
	lcm_info("mode_id = %d\n", mode_id);

	if (mode_id < 0 || mode_id >= MODE_NUM) {
		lcm_err("invalid disp mode\n");
		return -1;
	}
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
		lcm_err("invalid disp mode\n");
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
	struct lcm *ctx = panel_to_lcm(panel);
	struct drm_display_mode *m = get_mode_by_id(connector, dst_mode);

	pr_info("%s cur_mode = %d dst_mode %d vrefresh %d\n", __func__, cur_mode, dst_mode, drm_mode_vrefresh(m));
// keep 120hz power on
	if (drm_mode_vrefresh(m) == 144)
		push_table(ctx, cmd_set_fps_144hz_1pluse_dv1, ARRAY_SIZE(cmd_set_fps_144hz_1pluse_dv1), 0);
	else if (drm_mode_vrefresh(m) == 120)
		push_table(ctx, cmd_set_fps_120hz_1pluse_dv1, ARRAY_SIZE(cmd_set_fps_120hz_1pluse_dv1), 0);
	else if (drm_mode_vrefresh(m) == 90)
		push_table(ctx, cmd_set_fps_90hz_1pluse_dv1, ARRAY_SIZE(cmd_set_fps_90hz_1pluse_dv1), 0);
	else if (drm_mode_vrefresh(m) == 60)
		push_table(ctx, cmd_set_fps_60hz_1pluse_dv1, ARRAY_SIZE(cmd_set_fps_60hz_1pluse_dv1), 0);
	else
		ret = 1;
	return ret;
}

static int mode_switch_v2(void *dsi_drv, struct drm_panel *panel, void *handle,
		mtk_dsi_ddic_cmd cb, struct drm_connector *connector, unsigned int cur_mode,
		unsigned int dst_mode, enum MTK_PANEL_MODE_SWITCH_STAGE stage,
		struct mtk_dsi_cmd_option *cmd_opt)
{
	int i = 0;
	int ret = 0;
	static int flag;
	struct drm_display_mode *m = get_mode_by_id(connector, dst_mode);
	static struct mipi_dsi_msg init_144hz[ARRAY_SIZE(cmd_set_fps_144hz_1pluse_dv1)] = { 0 };
	static struct mipi_dsi_msg init_120hz[ARRAY_SIZE(cmd_set_fps_120hz_1pluse_dv1)] = { 0 };
	static struct mipi_dsi_msg init_90hz[ARRAY_SIZE(cmd_set_fps_90hz_1pluse_dv1)] = { 0 };
	static struct mipi_dsi_msg init_60hz[ARRAY_SIZE(cmd_set_fps_60hz_1pluse_dv1)] = { 0 };

	pr_info("%s cur_mode = %d dst_mode %d vrefresh %d\n", __func__, cur_mode, dst_mode, drm_mode_vrefresh(m));

	if (!flag) {
		flag = 1;
		for (i = 0; i < ARRAY_SIZE(cmd_set_fps_144hz_1pluse_dv1); i++) {
			init_144hz[i].tx_len = cmd_set_fps_144hz_1pluse_dv1[i].count;
			init_144hz[i].tx_buf = cmd_set_fps_144hz_1pluse_dv1[i].para_list;
		}
		for (i = 0; i < ARRAY_SIZE(cmd_set_fps_120hz_1pluse_dv1); i++) {
			init_120hz[i].tx_len = cmd_set_fps_120hz_1pluse_dv1[i].count;
			init_120hz[i].tx_buf = cmd_set_fps_120hz_1pluse_dv1[i].para_list;
		}
		for (i = 0; i < ARRAY_SIZE(cmd_set_fps_90hz_1pluse_dv1); i++) {
			init_90hz[i].tx_len = cmd_set_fps_90hz_1pluse_dv1[i].count;
			init_90hz[i].tx_buf = cmd_set_fps_90hz_1pluse_dv1[i].para_list;
		}
		for (i = 0; i < ARRAY_SIZE(cmd_set_fps_60hz_1pluse_dv1); i++) {
			init_60hz[i].tx_len = cmd_set_fps_60hz_1pluse_dv1[i].count;
			init_60hz[i].tx_buf = cmd_set_fps_60hz_1pluse_dv1[i].para_list;
		}
	}
	struct mtk_dsi_cmd_msg cmd_msg_144hz = {
		.is_rd = 0, /* 0:write 1:read */
		.is_package = 0,
		.rd_to_slot = 0,
		.cmd_num = ARRAY_SIZE(cmd_set_fps_144hz_1pluse_dv1),
		.transfer_mode = PACKET_HS_MODE,
		.cmd_msg = init_144hz,
	};

	struct mtk_dsi_cmd_msg cmd_msg_120hz = {
		.is_rd = 0, /* 0:write 1:read */
		.is_package = 0,
		.rd_to_slot = 0,
		.cmd_num = ARRAY_SIZE(cmd_set_fps_120hz_1pluse_dv1),
		.transfer_mode = PACKET_HS_MODE,
		.cmd_msg = init_120hz,
	};

	struct mtk_dsi_cmd_msg cmd_msg_90hz = {
		.is_rd = 0, /* 0:write 1:read */
		.is_package = 0,
		.rd_to_slot = 0,
		.cmd_num = ARRAY_SIZE(cmd_set_fps_90hz_1pluse_dv1),
		.transfer_mode = PACKET_HS_MODE,
		.cmd_msg = init_90hz,
	};

	struct mtk_dsi_cmd_msg cmd_msg_60hz = {
		.is_rd = 0, /* 0:write 1:read */
		.is_package = 0,
		.rd_to_slot = 0,
		.cmd_num = ARRAY_SIZE(cmd_set_fps_60hz_1pluse_dv1),
		.transfer_mode = PACKET_HS_MODE,
		.cmd_msg = init_60hz,
	};

	if (drm_mode_vrefresh(m) == 144)
		cb(dsi_drv, handle, cmd_opt, &cmd_msg_144hz);
	else if (drm_mode_vrefresh(m) == 120)
		cb(dsi_drv, handle, cmd_opt, &cmd_msg_120hz);
	else if (drm_mode_vrefresh(m) == 90)
		cb(dsi_drv, handle, cmd_opt, &cmd_msg_90hz);
	else if (drm_mode_vrefresh(m) == 60)
		cb(dsi_drv, handle, cmd_opt, &cmd_msg_60hz);
	else
		ret = 1;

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

static int lcm_setbacklight_cmdq_v2(void *dsi, mtk_dsi_ddic_cmd cb,
	void *handle, unsigned int level, struct mtk_dsi_cmd_option *cmd_opt)
{
	unsigned int i;
	struct mipi_dsi_msg bl_tb_cmd = { 0 };

	cmd_bl_level[0].para_list[1] = (unsigned char)((level>>8) & 0xF);
	cmd_bl_level[0].para_list[2] = (unsigned char)(level & 0xFF);

	if (!cb)
		return -1;

	pr_info("dsi set backlight level %d\n", level);

	// for (i = 0; i < sizeof(cmd_set_backlight_pre_set) / sizeof(struct LCD_setting_table); i++) {
		// bl_tb_cmd.tx_buf = cmd_set_backlight_pre_set[i].para_list;
		// bl_tb_cmd.tx_len = cmd_set_backlight_pre_set[i].count;

		// struct mtk_dsi_cmd_msg bl_pre_set_msg = {
			// .is_rd = 0, /* 0:write 1:read */
			// .is_package = 0,
			// .cmd_num = 1,
			// .transfer_mode = PACKET_HS_MODE,
			// .cmd_msg = &bl_tb_cmd,
		// };
		// cb(dsi, handle, cmd_opt, &bl_pre_set_msg);
	// }

	for (i = 0; i < sizeof(cmd_bl_level) / sizeof(struct LCD_setting_table); i++) {
		bl_tb_cmd.tx_buf = cmd_bl_level[i].para_list;
		bl_tb_cmd.tx_len = cmd_bl_level[i].count;

		struct mtk_dsi_cmd_msg bl_tb_msg = {
			.is_rd = 0, /* 0:write 1:read */
			.is_package = 0,
			.cmd_num = 1,
			.transfer_mode = PACKET_HS_MODE,
			.cmd_msg = &bl_tb_cmd,
		};
		cb(dsi, handle, cmd_opt, &bl_tb_msg);
	}

	return 0;
}

static int lcm_update_roi_grp_cmdq(void *dsi, dcs_grp_write_gce cb,
	void *handle, unsigned int x, unsigned int y, unsigned int w, unsigned int h)
{
	int ret = 0;
	struct mtk_panel_para_table roi_grp_setting[] = {
		{0x05, {0x2A, (x >> 8) & 0xFF, x & 0xFF, ((x + w - 1) >> 8) & 0xFF,
				(x + w - 1) & 0xFF}},
		{0x05, {0x2B, (y >> 8) & 0xFF, y & 0xFF, ((y + h - 1) >> 8) & 0xFF,
				(y + h - 1) & 0xFF}},
	};

	if (!cb)
		return -1;

	cb(dsi, handle, roi_grp_setting, ARRAY_SIZE(roi_grp_setting));

	lcm_info("(x,y,w,h): (%d,%d,%d,%d)\n", x, y, w, h);

	return ret;
}

static int lcm_update_roi_cmdq_v2(void *dsi_drv,
		mtk_dsi_ddic_cmd cb, void *handle,
		unsigned int x, unsigned int y, unsigned int w, unsigned int h,
		struct mtk_dsi_cmd_option *cmd_opt)
{
	int i = 0;
	struct mtk_panel_para_table roi_grp_setting[] = {
		{0x05, {0x2A, (x >> 8) & 0xFF, x & 0xFF, ((x + w - 1) >> 8) & 0xFF,
				(x + w - 1) & 0xFF}},
		{0x05, {0x2B, (y >> 8) & 0xFF, y & 0xFF, ((y + h - 1) >> 8) & 0xFF,
				(y + h - 1) & 0xFF}},
	};
	struct mipi_dsi_msg update_cmd_roi[ARRAY_SIZE(roi_grp_setting)] = { 0 };

	if (!cb)
		return -1;

#if defined(PU_PANEL_DEBUGGER)
	lcm_info("%s, (x,y,w,h): (%d,%d,%d,%d), %d\n", __func__, x, y, w, h,
		(int)ARRAY_SIZE(roi_grp_setting));
#endif

	for (i = 0; i < ARRAY_SIZE(roi_grp_setting); i++) {
		update_cmd_roi[i].tx_buf = roi_grp_setting[i].para_list;
		update_cmd_roi[i].tx_len = roi_grp_setting[i].count;
	}
	struct mtk_dsi_cmd_msg roi_grp_setting_msg = {
		.is_package = 1,
		.transfer_mode = PACKET_HS_MODE,
		.cmd_num = ARRAY_SIZE(roi_grp_setting),
		.cmd_msg = update_cmd_roi,
	};

	cb(dsi_drv, handle, cmd_opt, &roi_grp_setting_msg);

	return 0;
}

static struct mtk_panel_params ext_params[MODE_NUM] = {
	[WQHD_144] = {
		.pll_clk = MIPI_DATA_RATE_144HZ / 2,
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
		.is_support_dmr = true,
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
		.dyn_fps = {
			.switch_en = 1,
			.vact_timing_fps = 144,
		},
		.data_rate = MIPI_DATA_RATE_144HZ,
		.real_te_duration = TE_DURATION(144),
		.skip_vblank = 1,
		.round_corner_en = 1,
		.corner_pattern_height = ROUND_CORNER_H_TOP,
		.corner_pattern_height_bot = ROUND_CORNER_H_BOT,
		.corner_pattern_tp_size = sizeof(top_rc_pattern),
		.corner_pattern_lt_addr = (void *)top_rc_pattern,
		.corner_pattern_size_per_line = (void *)top_rc_pattern_size_per_line,
	},
	[WQHD_120] = {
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
		.is_support_dmr = true,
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
		.dyn_fps = {
			.switch_en = 1,
			.vact_timing_fps = 120,
		},
		.data_rate = MIPI_DATA_RATE_120HZ,
		.real_te_duration = TE_DURATION(120),
		.skip_vblank = 1,
		.round_corner_en = 1,
		.corner_pattern_height = ROUND_CORNER_H_TOP,
		.corner_pattern_height_bot = ROUND_CORNER_H_BOT,
		.corner_pattern_tp_size = sizeof(top_rc_pattern),
		.corner_pattern_lt_addr = (void *)top_rc_pattern,
		.corner_pattern_size_per_line = (void *)top_rc_pattern_size_per_line,
	},
	[WQHD_90] = {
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
		.is_support_dmr = true,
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
		.dyn_fps = {
			.switch_en = 1,
			.vact_timing_fps = 90,
		},
		.data_rate = MIPI_DATA_RATE_90HZ,
		.real_te_duration = TE_DURATION(90),
		.skip_vblank = 1,
		.round_corner_en = 1,
		.corner_pattern_height = ROUND_CORNER_H_TOP,
		.corner_pattern_height_bot = ROUND_CORNER_H_BOT,
		.corner_pattern_tp_size = sizeof(top_rc_pattern),
		.corner_pattern_lt_addr = (void *)top_rc_pattern,
		.corner_pattern_size_per_line = (void *)top_rc_pattern_size_per_line,
	},
	[WQHD_60] = {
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
		.is_support_dmr = true,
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
		.dyn_fps = {
			.switch_en = 1,
			.vact_timing_fps = 60,
		},
		.data_rate = MIPI_DATA_RATE_60HZ,
		.real_te_duration = TE_DURATION(60),
		.skip_vblank = 1,
		.round_corner_en = 1,
		.corner_pattern_height = ROUND_CORNER_H_TOP,
		.corner_pattern_height_bot = ROUND_CORNER_H_BOT,
		.corner_pattern_tp_size = sizeof(top_rc_pattern),
		.corner_pattern_lt_addr = (void *)top_rc_pattern,
		.corner_pattern_size_per_line = (void *)top_rc_pattern_size_per_line,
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
		{0x11, {0xA9,
			0x02, 0x07, 0xB0, 0x00, 0x04, 0x8C, 0xC0, 0x00, 0x00, 0x00,
			0x01, 0x00, 0x03, 0x00, 0x00, 0x00}},
	};
	static struct mtk_panel_para_table panel_spr_off_tb[] = {
		/* SPR off */
		{0x11, {0xA9,
			0x02, 0x07, 0xB0, 0x00, 0x04, 0x8C, 0xC4, 0x00, 0x00, 0x40,
			0x01, 0x00, 0x03, 0x00, 0x00, 0x10}},
	};
	lcm_info("en 0x%x\n", en);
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
	if (en) {
		cb(dsi, handle, panel_spr_on_tb, ARRAY_SIZE(panel_spr_on_tb));
		lcm_info("spr on\n");
	} else {
		cb(dsi, handle, panel_spr_off_tb, ARRAY_SIZE(panel_spr_off_tb));
		lcm_info("spr off\n");
	}
	return 0;
}

static int lcm_set_spr_cmdq_v2(void *dsi_drv, struct drm_panel *panel, mtk_dsi_ddic_cmd cb,
		void *handle, unsigned int en, struct mtk_dsi_cmd_option *cmd_opt)
{
	int i;

	static struct mtk_panel_para_table panel_spr_on_tb[] = {
		/* SPR on */
		{0x11, {0xA9,
			0x02, 0x07, 0xB0, 0x00, 0x04, 0x8C, 0xC0, 0x00, 0x00, 0x00,
			0x01, 0x00, 0x03, 0x00, 0x00, 0x00}},
	};
	static struct mtk_panel_para_table panel_spr_off_tb[] = {
		/* SPR off */
		{0x11, {0xA9,
			0x02, 0x07, 0xB0, 0x00, 0x04, 0x8C, 0xC4, 0x00, 0x00, 0x40,
			0x01, 0x00, 0x03, 0x00, 0x00, 0x10}},
	};
	lcm_info("en 0x%x\n", en);

	struct mipi_dsi_msg panel_spr_on_cmd[ARRAY_SIZE(panel_spr_on_tb)] = { 0 };
	struct mipi_dsi_msg panel_spr_off_cmd[ARRAY_SIZE(panel_spr_off_tb)] = { 0 };

	for (i = 0; i < ARRAY_SIZE(panel_spr_on_cmd); i++) {
		panel_spr_on_cmd[i].tx_len= panel_spr_on_tb[i].count;
		panel_spr_on_cmd[i].tx_buf = panel_spr_on_tb[i].para_list;
	}
	for (i = 0; i < ARRAY_SIZE(panel_spr_off_cmd); i++) {
		panel_spr_off_cmd[i].tx_len= panel_spr_off_tb[i].count;
		panel_spr_off_cmd[i].tx_buf = panel_spr_off_tb[i].para_list;
	}

	struct mtk_dsi_cmd_msg panel_spr_on_msg = {
		.is_rd = 0, /* 0:write 1:read */
		.is_package = 1,
		.cmd_num = ARRAY_SIZE(panel_spr_on_cmd),
		.transfer_mode = PACKET_HS_MODE,
		.cmd_msg = panel_spr_on_cmd,
	};
	struct mtk_dsi_cmd_msg panel_spr_off_msg = {
		.is_rd = 0, /* 0:write 1:read */
		.is_package = 1,
		.cmd_num = ARRAY_SIZE(panel_spr_off_cmd),
		.transfer_mode = PACKET_HS_MODE,
		.cmd_msg = panel_spr_off_cmd,
	};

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
		cb(dsi_drv, handle, cmd_opt, &panel_spr_on_msg);
	else
		cb(dsi_drv, handle, cmd_opt, &panel_spr_off_msg);
	return 0;
}
#endif
static struct mtk_panel_funcs ext_funcs = {
	.set_backlight_cmdq = lcm_setbacklight_cmdq,
	.lcm_update_roi_grp_cmdq = lcm_update_roi_grp_cmdq,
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

	/* dsi cmd v2 interface */
	.set_backlight_cmdq_v2 = lcm_setbacklight_cmdq_v2,
	.mode_switch_v2 = mode_switch_v2,
#ifdef SPR_IN_SWICTH_ENABLE
	.set_spr_cmdq_v2 = lcm_set_spr_cmdq_v2,
#endif
	.lcm_update_roi_cmdq_v2 = lcm_update_roi_cmdq_v2,
};
#endif
static int lcm_get_modes(struct drm_panel *panel, struct drm_connector *connector)
{
	struct drm_display_mode *mode[MODE_NUM];
	int i =0;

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

	for (i = 1; i < MODE_NUM; i++) {
		mode[i] = drm_mode_duplicate(connector->dev, &display_mode[i]);
		if (!mode[i]) {
			dev_info(connector->dev->dev, "not enough memory\n");
			return -ENOMEM;
		}

		mode[i]->type = DRM_MODE_TYPE_DRIVER;
		drm_mode_probed_add(connector, mode[i]);
		drm_mode_set_name(mode[i]);
	}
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

int lcm_probe(struct mipi_dsi_device *dsi)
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
	pr_info("%s+ panel-ili97701a-boe-wqhd-plus-cmd\n", __func__);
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
	{ .compatible = "mt6995,ili97701a-boe-wqhd-plus,cmd", },
	{ }
};

MODULE_DEVICE_TABLE(of, lcm_of_match);

static struct mipi_dsi_driver lcm_driver = {
	.probe = lcm_probe,
	.remove = lcm_remove,
	.driver = {
		.name = "panel-ili97701a-boe-wqhd-plus-cmd",
		.owner = THIS_MODULE,
		.of_match_table = lcm_of_match,
	},
};

module_mipi_dsi_driver(lcm_driver);

MODULE_AUTHOR("Castro Dong <castro.dong@mediatek.com>");
MODULE_DESCRIPTION("MT6995 ILI97701-BOE-WQHD-PLUS CMD Panel Driver");
MODULE_LICENSE("GPL");
