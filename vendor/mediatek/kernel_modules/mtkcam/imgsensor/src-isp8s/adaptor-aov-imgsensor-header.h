/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#ifndef __ADAPTOR_AOV_IMGSENSOR_HEADER_H
#define __ADAPTOR_AOV_IMGSENSOR_HEADER_H

#include "imgsensor-user.h"
#include "imgsensor-krn_user.h"
#include "adaptor-def.h"
#include "adaptor-subdrv.h"

#define MAX_AOV_SUPPORT_SENSOR_NUM 2
#define MAX_AOV_SUPPORT_SENSOR_MOD_NUM 3
#define MAX_AOV_SUPPORT_SENSOR_PW_SEQ_NUM 10

#define MAX_AOV_SENSOR_MODE_ARRAY_SIZE 800
#define MAX_AOV_SENSOR_ANA_GAIN_TABLE_SIZE 1024
#define MAX_AOV_SENSOR_INIT_ARRAY_SIZE 3500
#define MAX_AOV_SENSOR_INIT_SECTION 10

enum SENSOR_INIT_VERSION {
	INIT_SETTING_VER_1,
	INIT_SETTING_VER_2,
};

struct init_buffer_info {
	u32 idx_start;
	u32 idx_end;
};

struct reg_setting_entry_v1 {
	u32 i2c_transfer_tlb_data_type;
	u32 setting_table_len;
	int delay;

};

struct reg_setting_entry_v2 {
	u32 i2c_transfer_tlb_data_type;
	u32 setting_table_len;
	int delay;
	struct init_buffer_info buf_info;
};

struct init_setting_table{
	union {
		struct reg_setting_entry_v1 v1;
		struct reg_setting_entry_v2 v2[MAX_AOV_SENSOR_INIT_SECTION];
	};
	u16 setting_table[MAX_AOV_SENSOR_INIT_ARRAY_SIZE];
	enum SENSOR_INIT_VERSION init_setting_version;
};

struct aov_pw_seq_entry {
	struct subdrv_pw_seq_entry seq[MAX_AOV_SUPPORT_SENSOR_PW_SEQ_NUM];
	u8 pw_seq_num;
};

struct imgsensor_mode_struct {
	u16 scenario_id;
	u16 mode_setting_table[MAX_AOV_SENSOR_MODE_ARRAY_SIZE];
	u32 mode_setting_len;
	u32 raw_cnt;
	u32 exp_cnt;

	u64 pclk;
	u32 linelength;
	u32 framelength;
	u16 max_framerate;
	u32 mipi_pixel_rate;
	u32 readout_length;
	u32 read_margin;
	u32 framelength_step;
	u32 coarse_integ_step;
	u32 min_exposure_line;
	u32 min_vblanking_line;
	u32 exposure_margin;
	u32 tline_ns;

	u8 rosc_mode;

	u32 ae_binning_ratio;
	int fine_integ_line;
	u8 delay_frame;
	struct mtk_mbus_frame_desc_entry frame_desc;
	struct mtk_csi_param csi_param;

	/* assign value only if fixed value by mode */
	u8 sensor_output_dataformat;
	//u32 ana_gain_min; // Deprecated, use multi_exposure_ana_gain_range instead
	//u32 ana_gain_max; // Deprecated, use multi_exposure_ana_gain_range instead
	u32 dig_gain_min;
	u32 dig_gain_max;
	u32 dig_gain_step;
	struct u32_min_max multi_exposure_ana_gain_range[IMGSENSOR_EXPOSURE_CNT];
	struct u64_min_max multi_exposure_shutter_range[IMGSENSOR_EXPOSURE_CNT];
	u32 bit_depth;
};
struct aov_sensor_global_info {
	u8 csi_port_id;
	u32 sensor_idx;
	u32 sensor_id;
	struct reg_ reg_addr_sensor_id;
	u8 i2c_addr_table[5]; /* must end with 0xFF */
	u32 i2c_burst_write_support;
	u32 i2c_transfer_data_type;
	u8 mirror;

	u8 mipi_sensor_type; /* 0,MIPI_OPHY_NCSI2; 1,MIPI_OPHY_CSI2, default is NCSI2 */
	u8 mipi_lane_num;
	u32 ob_pedestal;

	u8 sensor_output_dataformat;
	u32 ana_gain_def; /* ana_gain = 4x, ISO400 = 0dB */
	u32 ana_gain_min;
	u32 ana_gain_max;
	u32 ana_gain_type;
	u32 ana_gain_step;
	u32 ana_gain_table[MAX_AOV_SENSOR_ANA_GAIN_TABLE_SIZE];  /*support up to x64 gain value */
	u32 ana_gain_table_size;
	u32 tuning_iso_base; /* ana_gain = 1x, support min ISO100 */
	u32 exposure_def;
	u32 exposure_min;
	u32 exposure_max;
	u32 exposure_step;
	u8 exposure_margin;
	u32 dig_gain_min;
	u32 dig_gain_max;
	u32 dig_gain_step;

	u32 frame_length_max; /* max frame length for sensor capability, maybe using fll_lshift */
	u32 frame_length_max_without_lshift; /* max of FLL register */

	u8 ae_effective_frame;
	u8 frame_time_delay_frame; /* EX: sony => 3 ; non-sony => 2 */

	u8 temperature_support;

	u16 reg_addr_stream;
	u16 reg_addr_mirror_flip;
	struct reg_ reg_addr_exposure[IMGSENSOR_STAGGER_EXPOSURE_CNT];

	u8 fll_lshift_max;
	u8 cit_lshift_max;
	u16 long_exposure_support;
	u16 reg_addr_exposure_lshift;
	u16 reg_addr_frame_length_lshift;
	struct reg_ reg_addr_ana_gain[IMGSENSOR_STAGGER_EXPOSURE_CNT];
	struct reg_ reg_addr_dig_gain[IMGSENSOR_STAGGER_EXPOSURE_CNT];
	struct reg_ reg_addr_frame_length;
	u16 reg_addr_temp_en;
	u16 reg_addr_temp_read;

	struct init_setting_table init_setting;
	u32 init_setting_len;
	int sensor_mode_num;
	struct imgsensor_mode_struct mode[MAX_AOV_SUPPORT_SENSOR_MOD_NUM];
	bool is_ctle_param_porting;
	bool is_insertion_loss_porting;
	struct mtk_sensor_ctle_param ctle_param;
	struct mtk_sensor_insertion_loss insertion_loss;
	struct aov_pw_seq_entry aov_pw_seq;
};

struct aov_sensors_info {
	u8 aov_sensor_num;
	u32 checksum;
	struct aov_sensor_global_info sensor_dev[MAX_AOV_SUPPORT_SENSOR_NUM];
};

#endif /* __ADAPTOR_AOV_IMGSENSOR_HEADER_H */
