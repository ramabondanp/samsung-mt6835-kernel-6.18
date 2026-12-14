// SPDX-License-Identifier: GPL-2.0
// Copyright (c) 2022 MediaTek Inc.

/*****************************************************************************
 *
 * Filename:
 * ---------
 *	 ov50xmipiraw_Sensor.c
 *
 * Project:
 * --------
 *	 ALPS
 *
 * Description:
 * ------------
 *	 Source code of Sensor driver
 *
 *
 *------------------------------------------------------------------------------
 * Upper this line, this part is controlled by CC/CQ. DO NOT MODIFY!!
 *============================================================================
 ****************************************************************************/
#include "ov50xmipiraw_Sensor.h"

#define PFX "ov50x_camera_sensor"
#define LOG_INF(format, args...) pr_err(PFX "[%s] " format, __func__, ##args)

static void set_group_hold(void *arg, u8 en);
static u16 get_gain2reg(u32 gain);
static int ov50x_seamless_switch(struct subdrv_ctx *ctx, u8 *para, u32 *len);
static int ov50x_set_test_pattern(struct subdrv_ctx *ctx, u8 *para, u32 *len);
static int init_ctx(struct subdrv_ctx *ctx,	struct i2c_client *i2c_client, u8 i2c_write_id);
static int vsync_notify(struct subdrv_ctx *ctx,	unsigned int sof_cnt, u64 sof_ts);
static int ov50x_get_linetime_in_ns(void *arg,
	u32 scenario_id, u32 *linetime_in_ns, enum GET_LINETIME_ENUM linetime_type,
	enum IMGSENSOR_EXPOSURE exp_idx);

static struct subdrv_feature_control feature_control_list[] = {
	{SENSOR_FEATURE_SET_TEST_PATTERN, ov50x_set_test_pattern},
	{SENSOR_FEATURE_SEAMLESS_SWITCH, ov50x_seamless_switch},
};

static u32 ov50x_dcg_ratio_table_dcg_compose[] = {16000};
static u32 ov50x_dcg_ratio_table_dcg_raw[] = {350625};

static struct mtk_sensor_saturation_info saturation_info_dcg_compose = {
	.OB_pedestal = 64,
	.adc_bit = 10,
	.ob_bm = 64,
	.bit_depth = 14,
	.valid_bit = 14,
	.dummy_padding = NONE_PADDING,
};

static struct mtk_sensor_saturation_info saturation_info_lofic_14b = {
	.OB_pedestal = 64 << 4,
	.adc_bit = 10,
	.ob_bm = 64,
	.bit_depth = 14,
	.valid_bit = 10,
	.dummy_padding = LSB_PADDING,
};

static struct mtk_sensor_saturation_info saturation_info_lofic_10b = {
	.OB_pedestal = 64,
	.adc_bit = 10,
	.ob_bm = 64,
	.bit_depth = 10,
	.valid_bit = 10,
	.dummy_padding = LSB_PADDING,
};

#define pd_i4Crop { \
		/* <pre> <cap> <normal_video> <hs_video> <slim_video> <custom1> */ \
		{0, 256}, {0, 256}, {0, 256}, {0, 256}, {0, 256}, {0, 256},\
}/*(i4FullRawW - output_size_W) / 2, (i4FullRawH - output_size_H) / 2*/

static struct SET_PD_BLOCK_INFO_T imgsensor_pd_info = {
	.i4OffsetX = 0,
	.i4OffsetY = 0,
	.i4PitchX = 0,
	.i4PitchY = 0,
	.i4PairNum = 0,
	.i4SubBlkW = 0,
	.i4SubBlkH = 0,
	.i4PosL = {{0, 0} },
	.i4PosR = {{0, 0} },
	.i4BlockNumX = 0,
	.i4BlockNumY = 0,
	.i4LeFirst = 0,
	.i4Crop = pd_i4Crop,
	.iMirrorFlip = IMAGE_NORMAL,
	.i4FullRawW = 4096,
	.i4FullRawH = 3072,
	.i4VCPackNum = 1,
	.PDAF_Support = PDAF_SUPPORT_CAMSV_QPD,
	.i4ModeIndex = 0x2,
	.sPDMapInfo[0] = {
		.i4PDPattern = 1,/* all-pd */
		.i4BinFacX = 2,
		.i4BinFacY = 4,
		.i4PDRepetition = 0,
		.i4PDOrder = {1}, /* R=1, L=0 */
	},
};

static struct mtk_mbus_frame_desc_entry frame_desc_prev[] = {
	{
		.bus.csi2 = {
			.channel = 0,
			.data_type = 0x2b,
			.hsize = 0x1000,
			.vsize = 0x0A00,
			.user_data_desc = VC_STAGGER_NE,
			.fs_order = 0,
		},
	},
	{
		.bus.csi2 = {
			.channel = 0,
			.data_type = 0x30,
			.hsize = 0x1000,
			.vsize = 0x0280,
			.dt_remap_to_type = MTK_MBUS_FRAME_DESC_REMAP_TO_RAW10,
			.user_data_desc = VC_PDAF_STATS_NE_PIX_1,
		},
	},
};

static struct mtk_mbus_frame_desc_entry frame_desc_cap[] = {
	{
		.bus.csi2 = {
			.channel = 0,
			.data_type = 0x2b,
			.hsize = 0x1000,
			.vsize = 0x0A00,
			.user_data_desc = VC_STAGGER_NE,
			.fs_order = 0,
		},
	},
	{
		.bus.csi2 = {
			.channel = 0,
			.data_type = 0x30,
			.hsize = 0x1000,
			.vsize = 0x0280,
			.dt_remap_to_type = MTK_MBUS_FRAME_DESC_REMAP_TO_RAW10,
			.user_data_desc = VC_PDAF_STATS_NE_PIX_1,
		},
	},
};

static struct mtk_mbus_frame_desc_entry frame_desc_vid[] = {
	{
		.bus.csi2 = {
			.channel = 0,
			.data_type = 0x2d,
			.hsize = 0x1000,
			.vsize = 0x0A00,
			.user_data_desc = VC_STAGGER_NE,
			.fs_order = 0,
			.saturation_info = &saturation_info_dcg_compose,
		},
	},
	{
		.bus.csi2 = {
			.channel = 1,
			.data_type = 0x2d,
			.hsize = 0x1000,
			.vsize = 0x0A00,
			.user_data_desc = VC_STAGGER_ME,
			.fs_order = 1,
			.saturation_info = &saturation_info_lofic_14b,
		},
	},
	{
		.bus.csi2 = {
			.channel = 0,
			.data_type = 0x30,
			.hsize = 0x1000,
			.vsize = 0x0280,
			.dt_remap_to_type = MTK_MBUS_FRAME_DESC_REMAP_TO_RAW10,
			.user_data_desc = VC_PDAF_STATS_NE_PIX_1,
		},
	},
};

static struct mtk_mbus_frame_desc_entry frame_desc_hs[] = {
	{
		.bus.csi2 = {
			.channel = 0,
			.data_type = 0x2b,
			.hsize = 0x1000,
			.vsize = 0x0A00,
			.user_data_desc = VC_STAGGER_NE,
			.fs_order = 0,
		},
	},
	{
		.bus.csi2 = {
			.channel = 1,
			.data_type = 0x2b,
			.hsize = 0x1000,
			.vsize = 0x0A00,
			.user_data_desc = VC_STAGGER_ME,
			.fs_order = 1,
		},
	},
	{
		.bus.csi2 = {
			.channel = 0,
			.data_type = 0x30,
			.hsize = 0x1000,
			.vsize = 0x0280,
			.dt_remap_to_type = MTK_MBUS_FRAME_DESC_REMAP_TO_RAW10,
			.user_data_desc = VC_PDAF_STATS_NE_PIX_1,
		},
	},
};

static struct mtk_mbus_frame_desc_entry frame_desc_slim[] = {
	{
		.bus.csi2 = {
			.channel = 0,
			.data_type = 0x2d,
			.hsize = 0x1000,
			.vsize = 0x0A00,
			.user_data_desc = VC_STAGGER_NE,
			.fs_order = 0,
			.saturation_info = &saturation_info_dcg_compose,
		},
	},
	{
		.bus.csi2 = {
			.channel = 0,
			.data_type = 0x30,
			.hsize = 0x0800,
			.vsize = 0x0280,
			.dt_remap_to_type = MTK_MBUS_FRAME_DESC_REMAP_TO_RAW10,
			.user_data_desc = VC_PDAF_STATS_NE_PIX_1,
		},
	},
};

static struct mtk_mbus_frame_desc_entry frame_desc_cus1[] = {
	{
		.bus.csi2 = {
			.channel = 0,
			.data_type = 0x2d,
			.hsize = 0x1000,
			.vsize = 0x0A00,
			.user_data_desc = VC_STAGGER_NE,
			.fs_order = 0,
			.saturation_info = &saturation_info_dcg_compose,
		},
	},
	{
		.bus.csi2 = {
			.channel = 1,
			.data_type = 0x2b,
			.hsize = 0x1000,
			.vsize = 0x0A00,
			.user_data_desc = VC_STAGGER_ME,
			.fs_order = 1,
			.saturation_info = &saturation_info_lofic_10b,
		},
	},
	{
		.bus.csi2 = {
			.channel = 0,
			.data_type = 0x30,
			.hsize = 0x1000,
			.vsize = 0x0280,
			.dt_remap_to_type = MTK_MBUS_FRAME_DESC_REMAP_TO_RAW10,
			.user_data_desc = VC_PDAF_STATS_NE_PIX_1,
		},
	},
};

static struct subdrv_mode_struct mode_struct[] = {
	{
		.frame_desc = frame_desc_prev,
		.num_entries = ARRAY_SIZE(frame_desc_prev),
		.mode_setting_table = ov50x_preview_setting,
		.mode_setting_len = ARRAY_SIZE(ov50x_preview_setting),
		.seamless_switch_group = 1,
		.seamless_switch_mode_setting_table = ov50x_preview_setting,
		.seamless_switch_mode_setting_len = ARRAY_SIZE(ov50x_preview_setting),
		.hdr_mode = HDR_NONE,
		.raw_cnt = 1,
		.exp_cnt = 1,
		.pclk = 96000000,
		.linelength = 2580,
		.framelength = 1240,
		.max_framerate = 300,
		.mipi_pixel_rate = 2400000000,
		.readout_lines = 6,
		.readout_length = 0,
		.read_margin = 0,
		.framelength_step = 1,
		.coarse_integ_step = 1,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_LE].min = 1,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_LE].max = 0xFFFFFF - 40,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_LE].min = BASEGAIN * 1,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_LE].max = BASEGAIN * 255,
		.imgsensor_winsize_info = {
			.full_w = 8192,
			.full_h = 6144,
			.x0_offset = 0,
			.y0_offset = 512,
			.w0_size = 8192,
			.h0_size = 5120,
			.scale_w = 4096,
			.scale_h = 2560,
			.x1_offset = 0,
			.y1_offset = 0,
			.w1_size = 4096,
			.h1_size = 2560,
			.x2_tg_offset = 0,
			.y2_tg_offset = 0,
			.w2_tg_size = 4096,
			.h2_tg_size = 2560,
		},
		.pdaf_cap = TRUE,
		.imgsensor_pd_info = &imgsensor_pd_info,
		.ae_binning_ratio = 1000,
		.fine_integ_line = 0,
		.csi_param = {
			.cphy_lrte_support = 1,
		},
		.dpc_enabled = true,
		.pdc_enabled = true,
		.delay_frame = 2,
	},
	{
		.frame_desc = frame_desc_cap,
		.num_entries = ARRAY_SIZE(frame_desc_cap),
		.mode_setting_table = ov50x_capture_setting,
		.mode_setting_len = ARRAY_SIZE(ov50x_capture_setting),
		.seamless_switch_group = 1,
		.seamless_switch_mode_setting_table = ov50x_capture_setting,
		.seamless_switch_mode_setting_len = ARRAY_SIZE(ov50x_capture_setting),
		.hdr_mode = HDR_NONE,
		.raw_cnt = 1,
		.exp_cnt = 1,
		.pclk = 96000000,
		.linelength = 2580,
		.framelength = 1240,
		.max_framerate = 300,
		.mipi_pixel_rate = 2400000000,
		.readout_lines = 6,
		.readout_length = 0,
		.read_margin = 0,
		.framelength_step = 1,
		.coarse_integ_step = 1,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_LE].min = 1,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_LE].max = 0xFFFFFF - 40,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_LE].min = BASEGAIN * 1,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_LE].max = BASEGAIN * 255,
		.imgsensor_winsize_info = {
			.full_w = 8192,
			.full_h = 6144,
			.x0_offset = 0,
			.y0_offset = 512,
			.w0_size = 8192,
			.h0_size = 5120,
			.scale_w = 4096,
			.scale_h = 2560,
			.x1_offset = 0,
			.y1_offset = 0,
			.w1_size = 4096,
			.h1_size = 2560,
			.x2_tg_offset = 0,
			.y2_tg_offset = 0,
			.w2_tg_size = 4096,
			.h2_tg_size = 2560,
		},
		.pdaf_cap = TRUE,
		.imgsensor_pd_info = &imgsensor_pd_info,
		.ae_binning_ratio = 1000,
		.fine_integ_line = 0,
		.csi_param = {
			.cphy_lrte_support = 1,
		},
		.dpc_enabled = true,
		.pdc_enabled = true,
		.delay_frame = 2,
	},
	{
		.frame_desc = frame_desc_vid,
		.num_entries = ARRAY_SIZE(frame_desc_vid),
		.mode_setting_table = ov50x_normal_video_setting,
		.mode_setting_len = ARRAY_SIZE(ov50x_normal_video_setting),
		.seamless_switch_group = 1,
		.seamless_switch_mode_setting_table = ov50x_normal_video_setting,
		.seamless_switch_mode_setting_len = ARRAY_SIZE(ov50x_normal_video_setting),
		.hdr_mode = HDR_RAW_DCG_COMPOSE_LOFIC,
		.raw_cnt = 2,
		.exp_cnt = 3,
		.pclk = 96000000,
		.linelength = 3256,
		.framelength = 982,
		.max_framerate = 300,
		.mipi_pixel_rate = 1714285714,
		.readout_lines = 6,
		.readout_length = 0,
		.read_margin = 0,
		.framelength_step = 1,
		.coarse_integ_step = 1,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_LE].min = 1,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_LE].max = 0xFFFFFF - 40,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_ME].min = 1,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_ME].max = 0xFFFFFF - 40,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_SE].min = 1,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_SE].max = 0xFFFFFF - 40,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_LE].min = BASEGAIN * 1,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_LE].max = BASEGAIN * 63.75,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_ME].min = BASEGAIN * 1,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_ME].max = BASEGAIN * 15.94,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_SE].min = BASEGAIN * 1,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_SE].max = BASEGAIN * 3.98,
		.multiexp_s_info[IMGSENSOR_EXPOSURE_SE].fine_integ_line = 1177,
		.imgsensor_winsize_info = {
			.full_w = 8192,
			.full_h = 6144,
			.x0_offset = 0,
			.y0_offset = 512,
			.w0_size = 8192,
			.h0_size = 5120,
			.scale_w = 4096,
			.scale_h = 2560,
			.x1_offset = 0,
			.y1_offset = 0,
			.w1_size = 4096,
			.h1_size = 2560,
			.x2_tg_offset = 0,
			.y2_tg_offset = 0,
			.w2_tg_size = 4096,
			.h2_tg_size = 2560,
		},
		.pdaf_cap = TRUE,
		.imgsensor_pd_info = &imgsensor_pd_info,
		.ae_binning_ratio = 1000,
		.fine_integ_line = 0,
		.csi_param = {
			.cphy_lrte_support = 1,
		},
		.dcg_info = {
			.dcg_mode = IMGSENSOR_DCG_COMPOSE,
			.dcg_gain_mode = IMGSENSOR_DCG_DIRECT_MODE,
			.dcg_gain_ratio_min = 1000,
			.dcg_gain_ratio_max = 16000,
			.dcg_gain_ratio_step = 0,
			.dcg_gain_table = ov50x_dcg_ratio_table_dcg_compose,
			.dcg_gain_table_size = sizeof(ov50x_dcg_ratio_table_dcg_compose),
			.dcg_ratio_group = {5632, 1024, 78, 0, 0},
		},
		.dpc_enabled = true,
		.pdc_enabled = true,
		.delay_frame = 2,
		.sensor_output_dataformat = SENSOR_OUTPUT_FORMAT_RAW14_4CELL_HW_BAYER_B,
	},
	{
		.frame_desc = frame_desc_hs,
		.num_entries = ARRAY_SIZE(frame_desc_hs),
		.mode_setting_table = ov50x_hs_video_setting,
		.mode_setting_len = ARRAY_SIZE(ov50x_hs_video_setting),
		.seamless_switch_group = 1,
		.seamless_switch_mode_setting_table = ov50x_hs_video_setting,
		.seamless_switch_mode_setting_len = ARRAY_SIZE(ov50x_hs_video_setting),
		.hdr_mode = HDR_RAW_DCG_RAW,
		.raw_cnt = 2,
		.exp_cnt = 2,
		.pclk = 96000000,
		.linelength = 2358,
		.framelength = 1357,
		.max_framerate = 300,
		.mipi_pixel_rate = 2400000000,
		.readout_lines = 6,
		.readout_length = 0,
		.read_margin = 0,
		.framelength_step = 1,
		.coarse_integ_step = 1,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_LE].min = 1,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_LE].max = 0xFFFFFF - 40,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_ME].min = 1,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_ME].max = 0xFFFFFF - 40,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_LE].min = BASEGAIN * 1,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_LE].max = BASEGAIN * 63.75,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_ME].min = BASEGAIN * 1,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_ME].max = BASEGAIN * 15.94,
		.imgsensor_winsize_info = {
			.full_w = 8192,
			.full_h = 6144,
			.x0_offset = 0,
			.y0_offset = 512,
			.w0_size = 8192,
			.h0_size = 5120,
			.scale_w = 4096,
			.scale_h = 2560,
			.x1_offset = 0,
			.y1_offset = 0,
			.w1_size = 4096,
			.h1_size = 2560,
			.x2_tg_offset = 0,
			.y2_tg_offset = 0,
			.w2_tg_size = 4096,
			.h2_tg_size = 2560,
		},
		.pdaf_cap = TRUE,
		.imgsensor_pd_info = &imgsensor_pd_info,
		.ae_binning_ratio = 1000,
		.fine_integ_line = 0,
		.csi_param = {
			.cphy_lrte_support = 1,
		},
		.dcg_info = {
			.dcg_mode = IMGSENSOR_DCG_RAW,
			.dcg_gain_mode = IMGSENSOR_DCG_DIRECT_MODE,
			.dcg_gain_ratio_min = 1000,
			.dcg_gain_ratio_max = 350625,
			.dcg_gain_ratio_step = 0,
			.dcg_gain_table = ov50x_dcg_ratio_table_dcg_raw,
			.dcg_gain_table_size = sizeof(ov50x_dcg_ratio_table_dcg_raw),
			.dcg_ratio_group = {5632, 1024, 0, 0, 0},
		},
		.dpc_enabled = true,
		.pdc_enabled = true,
		.delay_frame = 2,
	},
	{
		.frame_desc = frame_desc_slim,
		.num_entries = ARRAY_SIZE(frame_desc_slim),
		.mode_setting_table = ov50x_slim_video_setting,
		.mode_setting_len = ARRAY_SIZE(ov50x_slim_video_setting),
		.seamless_switch_group = 1,
		.seamless_switch_mode_setting_table = ov50x_slim_video_setting,
		.seamless_switch_mode_setting_len = ARRAY_SIZE(ov50x_slim_video_setting),
		.hdr_mode = HDR_RAW_DCG_COMPOSE,
		.raw_cnt = 1,
		.exp_cnt = 2,
		.pclk = 96000000,
		.linelength = 1500,
		.framelength = 2133,
		.max_framerate = 300,
		.mipi_pixel_rate = 1714285714,
		.readout_lines = 3,
		.readout_length = 0,
		.read_margin = 0,
		.framelength_step = 1,
		.coarse_integ_step = 1,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_LE].min = 4,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_LE].max = 0xFFFFFF - 40,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_ME].min = 4,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_ME].max = 0xFFFFFF - 40,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_LE].min = BASEGAIN * 1,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_LE].max = BASEGAIN * 63.75,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_ME].min = BASEGAIN * 1,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_ME].max = BASEGAIN * 15.94,
		.imgsensor_winsize_info = {
			.full_w = 8192,
			.full_h = 6144,
			.x0_offset = 0,
			.y0_offset = 512,
			.w0_size = 8192,
			.h0_size = 5120,
			.scale_w = 4096,
			.scale_h = 2560,
			.x1_offset = 0,
			.y1_offset = 0,
			.w1_size = 4096,
			.h1_size = 2560,
			.x2_tg_offset = 0,
			.y2_tg_offset = 0,
			.w2_tg_size = 4096,
			.h2_tg_size = 2560,
		},
		.pdaf_cap = TRUE,
		.imgsensor_pd_info = &imgsensor_pd_info,
		.ae_binning_ratio = 1000,
		.fine_integ_line = 0,
		.csi_param = {
			.cphy_lrte_support = 1,
		},
		.dcg_info = {
			.dcg_mode = IMGSENSOR_DCG_COMPOSE,
			.dcg_gain_mode = IMGSENSOR_DCG_DIRECT_MODE,
			.dcg_gain_ratio_min = 1000,
			.dcg_gain_ratio_max = 16000,
			.dcg_gain_ratio_step = 0,
			.dcg_gain_table = ov50x_dcg_ratio_table_dcg_compose,
			.dcg_gain_table_size = sizeof(ov50x_dcg_ratio_table_dcg_compose),
			.dcg_ratio_group = {5632, 1024, 0, 0, 0},
		},
		.dpc_enabled = true,
		.pdc_enabled = true,
		.delay_frame = 2,
		.sensor_output_dataformat = SENSOR_OUTPUT_FORMAT_RAW14_4CELL_B,
	},
	{
		.frame_desc = frame_desc_cus1,
		.num_entries = ARRAY_SIZE(frame_desc_cus1),
		.mode_setting_table = ov50x_custom1_setting,
		.mode_setting_len = ARRAY_SIZE(ov50x_custom1_setting),
		.seamless_switch_group = 1,
		.seamless_switch_mode_setting_table = ov50x_custom1_setting,
		.seamless_switch_mode_setting_len = ARRAY_SIZE(ov50x_custom1_setting),
		.hdr_mode = HDR_RAW_DCG_COMPOSE_LOFIC,
		.raw_cnt = 2,
		.exp_cnt = 3,
		.pclk = 96000000,
		.linelength = 3256,
		.framelength = 982,
		.max_framerate = 300,
		.mipi_pixel_rate = 1714285714,
		.readout_lines = 6,
		.readout_length = 0,
		.read_margin = 0,
		.framelength_step = 1,
		.coarse_integ_step = 1,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_LE].min = 1,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_LE].max = 0xFFFFFF - 40,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_ME].min = 1,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_ME].max = 0xFFFFFF - 40,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_SE].min = 1,
		.multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_SE].max = 0xFFFFFF - 40,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_LE].min = BASEGAIN * 1,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_LE].max = BASEGAIN * 63.75,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_ME].min = BASEGAIN * 1,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_ME].max = BASEGAIN * 15.94,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_SE].min = BASEGAIN * 1,
		.multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_SE].max = BASEGAIN * 3.98,
		.multiexp_s_info[IMGSENSOR_EXPOSURE_SE].fine_integ_line = 1177,
		.imgsensor_winsize_info = {
			.full_w = 8192,
			.full_h = 6144,
			.x0_offset = 0,
			.y0_offset = 512,
			.w0_size = 8192,
			.h0_size = 5120,
			.scale_w = 4096,
			.scale_h = 2560,
			.x1_offset = 0,
			.y1_offset = 0,
			.w1_size = 4096,
			.h1_size = 2560,
			.x2_tg_offset = 0,
			.y2_tg_offset = 0,
			.w2_tg_size = 4096,
			.h2_tg_size = 2560,
		},
		.pdaf_cap = TRUE,
		.imgsensor_pd_info = &imgsensor_pd_info,
		.ae_binning_ratio = 1000,
		.fine_integ_line = 0,
		.csi_param = {
			.cphy_lrte_support = 1,
		},
		.dcg_info = {
			.dcg_mode = IMGSENSOR_DCG_COMPOSE,
			.dcg_gain_mode = IMGSENSOR_DCG_DIRECT_MODE,
			.dcg_gain_ratio_min = 1000,
			.dcg_gain_ratio_max = 16000,
			.dcg_gain_ratio_step = 0,
			.dcg_gain_table = ov50x_dcg_ratio_table_dcg_compose,
			.dcg_gain_table_size = sizeof(ov50x_dcg_ratio_table_dcg_compose),
			.dcg_ratio_group = {5632, 1024, 78, 0, 0},
		},
		.dpc_enabled = true,
		.pdc_enabled = true,
		.delay_frame = 2,
		.sensor_output_dataformat = SENSOR_OUTPUT_FORMAT_RAW14_4CELL_HW_BAYER_B,
	},
};

static struct subdrv_static_ctx static_ctx = {
	.sensor_id = 0x565058,
	.reg_addr_sensor_id = {0x300A, 0x300B, 0x300C},
	.i2c_addr_table = {0x6D, 0x21, 0x45, 0x47, 0xFF},
	.i2c_burst_write_support = TRUE,
	.i2c_transfer_data_type = I2C_DT_ADDR_16_DATA_8,
	.mirror = IMAGE_NORMAL,

	.sensor_interface_type = SENSOR_INTERFACE_TYPE_MIPI,
	.mipi_sensor_type = MIPI_CPHY,
	.mipi_lane_num = SENSOR_MIPI_3_LANE,
	.ob_pedestal = 0x40,

	.sensor_output_dataformat = SENSOR_OUTPUT_FORMAT_RAW_4CELL_HW_BAYER_B,
	.ana_gain_def = BASEGAIN * 4,
	.ana_gain_min = BASEGAIN * 1,
	.ana_gain_max = BASEGAIN * 255,
	.ana_gain_type = 1,
	.ana_gain_step = 4,
	.ana_gain_table = ov50x_ana_gain_table,
	.ana_gain_table_size = sizeof(ov50x_ana_gain_table),
	.tuning_iso_base = 100,
	.exposure_def = 0x3D0,
	.exposure_min = 1,
	.exposure_max = 0xFFFFFF - 40,
	.exposure_step = 1,
	.exposure_margin = 40,

	.frame_length_max = 0xFFFFFF,
	.ae_effective_frame = 2,
	.frame_time_delay_frame = 2,
	.start_exposure_offset = 0,
	.line_interleave_num = 2,

	.pdaf_type = PDAF_SUPPORT_CAMSV_QPD,
	.hdr_type = HDR_SUPPORT_DCG|HDR_SUPPORT_DCG_LOFIC,
	.seamless_switch_support = TRUE,
	.temperature_support = FALSE,

	.g_gain2reg = get_gain2reg,
	.s_gph = set_group_hold,

	.reg_addr_stream = 0x0100,
	.reg_addr_mirror_flip = PARAM_UNDEFINED,
	.reg_addr_exposure = {
		{0x3500, 0x3501, 0x3502},
		{0x3540, 0x3541, 0x3542},
		{0x3580, 0x3581, 0x3582}
	},
	.long_exposure_support = FALSE,
	.reg_addr_exposure_lshift = PARAM_UNDEFINED,
	.reg_addr_ana_gain = {
		{0x3508, 0x3509},
		{0x3548, 0x3549},
		{0x3588, 0x3589}
	},

	.reg_addr_frame_length = {0x3840, 0x380E, 0x380F},

	.reg_addr_temp_en = PARAM_UNDEFINED,
	.reg_addr_temp_read = PARAM_UNDEFINED,
	.reg_addr_auto_extend = PARAM_UNDEFINED,
	.reg_addr_frame_count = 0x387f,

	.init_setting_table = ov50x_init_setting,
	.init_setting_len = ARRAY_SIZE(ov50x_init_setting),
	.mode = mode_struct,
	.sensor_mode_num = ARRAY_SIZE(mode_struct),
	.list = feature_control_list,
	.list_len = ARRAY_SIZE(feature_control_list),

	.chk_s_off_sta = 0,
	.chk_s_off_end = 0,
	.checksum_value = 0,
	.cust_get_linetime_in_ns = ov50x_get_linetime_in_ns,
	.cycle_base_ratio = 16,
};

static struct subdrv_ops ops = {
	.get_id = common_get_imgsensor_id,
	.init_ctx = init_ctx,
	.open = common_open,
	.get_info = common_get_info,
	.get_resolution = common_get_resolution,
	.control = common_control,
	.feature_control = common_feature_control,
	.close = common_close,
	.get_frame_desc = common_get_frame_desc,
	.get_temp = common_get_temp,
	.get_csi_param = common_get_csi_param,
	.vsync_notify = vsync_notify,
	.update_sof_cnt = common_update_sof_cnt,
};

static struct subdrv_pw_seq_entry pw_seq[] = {
	{HW_ID_MCLK, {24}, 0},
	{HW_ID_RST, {0}, 0},
	{HW_ID_AVDD, {2700000, 2900000}, 0},
	{HW_ID_AVDD1, {1800000, 1800000}, 0},
	{HW_ID_DVDD1, {850000, 1030000}, 0},
	{HW_ID_DOVDD, {1800000, 1800000}, 1000},
	{HW_ID_MCLK_DRIVING_CURRENT, {8}, 1000},
	{HW_ID_RST, {1}, 4000}
};

const struct subdrv_entry ov50x_mipi_raw_entry = {
	.name = "ov50x_mipi_raw",
	.id = 0x565058,
	.pw_seq = pw_seq,
	.pw_seq_cnt = ARRAY_SIZE(pw_seq),
	.ops = &ops,
};

static void set_group_hold(void *arg, u8 en)
{
	struct subdrv_ctx *ctx = (struct subdrv_ctx *)arg;

	if (en) {
		set_i2c_buffer(ctx, 0x3208, 0x00);
	} else {
		set_i2c_buffer(ctx, 0x3208, 0x10);
		set_i2c_buffer(ctx, 0x3208, 0xA0);
	}
}

static u16 get_gain2reg(u32 gain)
{
	return gain * 256 / BASEGAIN;
}

static int ov50x_seamless_switch(struct subdrv_ctx *ctx, u8 *para, u32 *len)
{
	enum SENSOR_SCENARIO_ID_ENUM scenario_id;
	struct mtk_hdr_ae *ae_ctrl = NULL;
	u64 *feature_data = (u64 *)para;
	u32 exp_cnt = 0;

	if (feature_data == NULL) {
		DRV_LOGE(ctx, "input scenario is null!");
		return ERROR_NONE;
	}
	scenario_id = *feature_data;
	if ((feature_data + 1) != NULL)
		ae_ctrl = (struct mtk_hdr_ae *)((uintptr_t)(*(feature_data + 1)));
	else
		DRV_LOGE(ctx, "no ae_ctrl input");

	check_current_scenario_id_bound(ctx);
	DRV_LOG(ctx, "E: set seamless switch %u %u\n", ctx->current_scenario_id, scenario_id);
	if (!ctx->extend_frame_length_en)
		DRV_LOGE(ctx, "please extend_frame_length before seamless_switch!\n");
	ctx->extend_frame_length_en = FALSE;

	if (scenario_id >= ctx->s_ctx.sensor_mode_num) {
		DRV_LOGE(ctx, "invalid sid:%u, mode_num:%u\n",
			scenario_id, ctx->s_ctx.sensor_mode_num);
		return ERROR_NONE;
	}
	if (ctx->s_ctx.mode[scenario_id].seamless_switch_group == 0 ||
		ctx->s_ctx.mode[scenario_id].seamless_switch_group !=
			ctx->s_ctx.mode[ctx->current_scenario_id].seamless_switch_group) {
		DRV_LOGE(ctx, "seamless_switch not supported\n");
		return ERROR_NONE;
	}
	if (ctx->s_ctx.mode[scenario_id].seamless_switch_mode_setting_table == NULL) {
		DRV_LOGE(ctx, "Please implement seamless_switch setting\n");
		return ERROR_NONE;
	}

	exp_cnt = ctx->s_ctx.mode[scenario_id].exp_cnt;
	ctx->is_seamless = TRUE;
	update_mode_info_seamless_switch(ctx, scenario_id);

	set_table_to_buffer(ctx, ov50x_seamless_switch_step1,
		ARRAY_SIZE(ov50x_seamless_switch_step1));
	set_table_to_buffer(ctx,
		ctx->s_ctx.mode[scenario_id].seamless_switch_mode_setting_table,
		ctx->s_ctx.mode[scenario_id].seamless_switch_mode_setting_len);

	ctx->ae_ctrl_gph_en = 1;
	if (ae_ctrl) {
		switch (ctx->s_ctx.mode[scenario_id].hdr_mode) {
		case HDR_RAW_DCG_RAW:
		case HDR_RAW_DCG_COMPOSE:
		case HDR_RAW_DCG_RAW_LOFIC:
		case HDR_RAW_DCG_COMPOSE_LOFIC:
			set_shutter(ctx, ae_ctrl->exposure.le_exposure);
			if (ctx->s_ctx.mode[scenario_id].dcg_info.dcg_gain_mode
				== IMGSENSOR_DCG_DIRECT_MODE)
				set_multi_gain(ctx, (u32 *)&ae_ctrl->gain, exp_cnt);
			else
				set_gain(ctx, ae_ctrl->gain.le_gain);
			break;
		default:
			set_shutter(ctx, ae_ctrl->exposure.le_exposure);
			set_gain(ctx, ae_ctrl->gain.le_gain);
			break;
		}
	}
	ctx->ae_ctrl_gph_en = 0;

	set_table_to_buffer(ctx, ov50x_seamless_switch_step2,
		ARRAY_SIZE(ov50x_seamless_switch_step2));
	set_table_to_buffer(ctx, ov50x_seamless_switch_step3,
		ARRAY_SIZE(ov50x_seamless_switch_step3));
	commit_i2c_buffer(ctx);

	ctx->is_seamless = FALSE;
	ctx->ref_sof_cnt = ctx->sof_cnt;
	ctx->fast_mode_on = TRUE;
	DRV_LOG(ctx, "X: set seamless switch done\n");
	return ERROR_NONE;
}

static int ov50x_set_test_pattern(struct subdrv_ctx *ctx, u8 *para, u32 *len)
{
	u32 mode = *((u32 *)para);

	if (mode != ctx->test_pattern)
		DRV_LOGE(ctx, "mode(%u->%u)\n", ctx->test_pattern, mode);
	/* 1:Solid Color 2:Color Bar 5:Black */
	switch (mode) {
	case 2:
		subdrv_i2c_wr_u8(ctx, 0x50c1, 0x01);
		break;
	case 5:
		subdrv_i2c_wr_u8(ctx, 0x350a, 0x00);
		subdrv_i2c_wr_u8(ctx, 0x401a, 0x00);
		break;
	default:
		break;
	}

	if (mode != ctx->test_pattern)
		switch (ctx->test_pattern) {
		case 2:
			subdrv_i2c_wr_u8(ctx, 0x50c1, 0x00);
			break;
		case 5:
			subdrv_i2c_wr_u8(ctx, 0x350a, 0x01);
			subdrv_i2c_wr_u8(ctx, 0x401a, 0x40);
			break;
		default:
			break;
		}

	ctx->test_pattern = mode;
	return ERROR_NONE;
}

static int init_ctx(struct subdrv_ctx *ctx,	struct i2c_client *i2c_client, u8 i2c_write_id)
{
	memcpy(&(ctx->s_ctx), &static_ctx, sizeof(struct subdrv_static_ctx));
	subdrv_ctx_init(ctx);
	ctx->i2c_client = i2c_client;
	ctx->i2c_write_id = i2c_write_id;
	return 0;
}

static int vsync_notify(struct subdrv_ctx *ctx,	unsigned int sof_cnt, u64 sof_ts)
{
	DRV_LOG(ctx, "sof_cnt(%u) ctx->ref_sof_cnt(%u) ctx->fast_mode_on(%d)",
		sof_cnt, ctx->ref_sof_cnt, ctx->fast_mode_on);
	ctx->sof_cnt = sof_cnt;
	if (ctx->fast_mode_on && (sof_cnt > ctx->ref_sof_cnt)) {
		ctx->fast_mode_on = FALSE;
		ctx->ref_sof_cnt = 0;
		DRV_LOG(ctx, "seamless_switch disabled.");
	}
	return 0;
}

static int ov50x_get_linetime_in_ns(void *arg,
	u32 scenario_id, u32 *linetime_in_ns, enum GET_LINETIME_ENUM linetime_type,
	enum IMGSENSOR_EXPOSURE exp_idx)
{
	struct subdrv_ctx *ctx = (struct subdrv_ctx *)arg;
	struct subdrv_mode_struct *mode_info = &ctx->s_ctx.mode[scenario_id];
	u64 u64_linetime_in_ns;
	u32 ratio;

	u64_linetime_in_ns = (u64)mode_info->linelength * 1000000 +
		(mode_info->pclk / 1000 - 1);
	do_div(u64_linetime_in_ns, mode_info->pclk / 1000);

	switch (linetime_type) {
	case GET_READOUT_LINETIME:
		ratio = mode_info->readout_lines ? mode_info->readout_lines : 1;
		*linetime_in_ns = u64_linetime_in_ns / ratio;
		break;
	case GET_SHUTTER_LINETIME:
	default:
		*linetime_in_ns = u64_linetime_in_ns;
		break;
	}

	DRV_LOG(ctx, "type(%u) linetime(%d)ns\n", linetime_type, *linetime_in_ns);
	return 0;
}
