/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#ifndef __MTK_DISP_DBI_H__
#define __MTK_DISP_DBI_H__

#include "mtk_disp_spr2rgb.h"

#define DBI_COUNTING_PARAM_MAX_NUM 10
#define DBI_COMP_CURVE_NUM 3

enum DBIChannel{
	DBI_CH_R = 0,
	DBI_CH_G = 1,
	DBI_CH_B = 2,
	DBI_CHANNEL_NUM = 3
};

enum mtk_dbi_version {
	MTK_DBI_V1,
	MTK_DBI_V2,
	MTK_DBI_V3,
};

enum DBICompTableFormat {
	DBI_COMP_TABLE_TRUNC = 0,
	DBI_COMP_TABLE_COMPRESSION = 1
};

struct mtk_drm_oddmr_dbv_node {
	unsigned int DBV_num;
	unsigned int *DBV_node; // 0, 1024, 2048, 4095
};

struct mtk_drm_oddmr_dbv_chg_cfg {
	unsigned int reg_num;
	unsigned int reg_total_count;
	unsigned int *reg_offset;
	unsigned int *reg_mask;
	unsigned int *reg_value;
};

struct mtk_dbi_reg_list {
	uint32_t reg_num;
	uint32_t *addr;
	uint32_t *mask;
	uint32_t *value;
};

struct mtk_dbi_mode_reg_list {
	uint32_t reg_num;
	uint32_t *addr;
	uint32_t *mask;
	uint32_t mode_num;
	uint32_t *mode_value; // shape: [mode_num][reg_num]
};

struct mtk_disp_oddmr_dbi_data {
	atomic_t cur_dbv_node;
	atomic_t cur_fps_node;
	atomic_t cur_table_idx;
	atomic_t update_table_idx;
	atomic_t update_table_done;
	atomic_t enter_scp;
	struct mtk_drm_gem_obj *dbi_table[2];
	unsigned int dbi_table_block_h[2];
	unsigned int dbi_table_block_v[2];
	unsigned int dbi_table_size[2];
	int table_format[2];
	unsigned int slice_height[2];
	unsigned int slice_num[2];
	unsigned int *slice_offset[2];
	unsigned int used_entry[2];

	int curr_table_format;
	unsigned int curr_slice_height;
	unsigned int curr_slice_num;
	unsigned int *curr_slice_offset;
	unsigned int curr_used_entry;

	unsigned int table_size;
	unsigned int min_block_v;
	unsigned int min_block_h;

	unsigned int cur_max_time;
	atomic_t max_time_set_done;
	atomic_t remap_enable;
	atomic_t gain_ratio;
	unsigned int scp_param_size;
	unsigned int load_scp_param;
	void *scp_param;
	unsigned int support_scp;
	void *scp_lifecycle;
	unsigned int scp_lifecycle_size;
	void __iomem *spm_base;

	unsigned int remap_target_manual;
	struct mtk_dbi_staic_backup *static_backup;
	struct mtk_drm_oddmr_dbv_chg_cfg dbv_change_cfg_nomask;
	bool hw_init;
};

struct mtk_drm_dbi_rg_backup {
	unsigned int size;
	unsigned int backup_offset_pa;
	unsigned int backup_value_pa;
};

struct mtk_drm_dbi_counting_info {
	unsigned int size;
	unsigned int addr_pa;
};

struct mtk_drm_dbi_share_info {
	unsigned int unused_offset;
	int dbi_init_done;
	int dbi_hw_enable;
	unsigned int panel_width;
	unsigned int panel_height;
	unsigned int curr_fps;
	unsigned int curr_bl;
	unsigned int curr_temp;
	unsigned int spr_format;
	struct mtk_drm_dbi_rg_backup backup;
	struct mtk_drm_dbi_counting_info counting_info;
	unsigned int lifecycle_addr_pa;
	unsigned int lifecycle_addr_va;
	unsigned int pic_addr_pa[2];
	unsigned int pic_addr_va[2];
	unsigned int table_addr_pa;
	unsigned int table_addr_va;
};

struct bitstream_buffer_v2{
	uint8_t *_self;
	uint8_t *_buffer;
	bool _buffer_from_external;
	uint32_t used_entry;
	uint32_t used_bit;
	uint32_t size;
	uint32_t read_bit;
};

struct mtk_dbi_count_buf_cfg{
	uint32_t level;
	uint32_t capacity_ms;      // ms
	uint32_t _hw_threshold; // for debug
	uint32_t sw_timer_ms; // ms
	struct mtk_dbi_reg_list buf_reg_list;
};

struct mtk_dbi_curve_2d {
	uint32_t num;
	union { int32_t *x; uint32_t *ux; float *fx; };
	union { int32_t *y; uint32_t *uy; float *fy; };
};

struct mtk_dbi_count_hw_param{
	// basic gain
	struct mtk_dbi_curve_2d dbv_gain_curve[3];
	struct mtk_dbi_curve_2d fps_gain_curve[3];
	struct mtk_dbi_curve_2d temp_gain_curve[3];

	// irdrop gain
	uint32_t irdrop_enable;
	uint32_t irdrop_total_weight[3];
	struct mtk_dbi_curve_2d irdrop_total_gain_curve;
	struct mtk_dbi_curve_2d irdrop_ratio_gain_curve[3];
	struct mtk_dbi_curve_2d irdrop_dbv_gain_curve[3];

	// gain norm (time norm)
	uint32_t gain_norm[3];
};

struct mtk_dbi_count_helper {
	// used with struct pc_dbi_mode_reg_list static_cfg
	// change by hw counting / hw sampling
	uint32_t static_hw_counting_mode_index;
	uint32_t static_hw_sampling_mode_index;
	uint32_t static_default_mode_index;

	uint32_t hw_sampling_slice_mode;

	// used with struct pc_dbi_mode_reg_list dfmt_cfg
	// change by spr on/off
	uint32_t dfmt_rgbg_mode_index;
	uint32_t dfmt_bgrg_mode_index;
	uint32_t dfmt_rgb_mode_index;

	// used with struct pc_dbi_hw_count_config hw_count_cfg
	uint32_t hw_count_temp_offset;

	// data shape after downsampling by spr / counting block size
	uint32_t in_height;
	uint32_t in_width;
	uint32_t in_channel;
};

struct mtk_dbi_hw_count_config {
	uint32_t hw_count_param_num;
	struct mtk_dbi_count_hw_param hw_count_param[DBI_COUNTING_PARAM_MAX_NUM];
	//struct mtk_dbi_reg_list hw_count_reg_list;
	struct mtk_dbi_mode_reg_list code_gain_packed;
};

struct mtk_oddmr_dbi_remap_param {
	struct mtk_dbi_curve_2d remap_dbv_targetcode_curve;
};

struct mtk_drm_dbi_basic_info {
	unsigned int panel_id_len;
	unsigned char panel_id[16];
	unsigned int panel_width;
	unsigned int panel_height;
	unsigned int h_num;
	unsigned int v_num;
	unsigned int catch_bit;
	unsigned int partial_update_scale_factor_h;
	unsigned int partial_update_scale_factor_v;
	unsigned int partial_update_real_frame_width;
	unsigned int partial_update_real_frame_height;
	unsigned int blank_bit;
	unsigned int zero_bit;
//	unsigned int scale_factor_v; //block size
//	unsigned int real_frame_height;
};

struct mtk_drm_dbi_static_cfg {
	unsigned int reg_num;
	unsigned int *reg_offset;
	unsigned int *reg_mask;
	unsigned int *reg_value;
};

struct mtk_drm_dbi_fps_dbv_node {
	unsigned int DBV_num;
	unsigned int FPS_num;
	unsigned int DC_flag;
	unsigned int remap_gain_address;
	unsigned int remap_gain_mask;
	unsigned int remap_gain_target_code;
	unsigned int remap_reduce_offset_num;
	unsigned int remap_dbv_gain_num;
	unsigned int *DBV_node; // 0, 1024, 2048, 4095
	unsigned int *FPS_node; // 0, 30, 60, 120
	unsigned int *remap_reduce_offset_node;
	unsigned int *remap_reduce_offset_value;
	unsigned int *remap_dbv_gain_node;
	unsigned int *remap_dbv_gain_value;
};

struct mtk_drm_dbi_fps_dbv_change_cfg {
	unsigned int reg_num;
	unsigned int *reg_offset;
	unsigned int *reg_mask;
	unsigned int reg_total_count;
	unsigned int *reg_value; // 3D changed_reg[DBV_ind][FPS_ind],
	unsigned int reg_DC_total_count;
	unsigned int *reg_DC_value; // 3D changed_reg_DC[DBV_ind][FPS_ind],
};

struct mtk_dbi_alg_comp_hw_param {
	void *_mem_base_addr; // support share mem
	uint32_t _mem_used_size;
	struct bitstream_buffer_v2 dram_table;
	uint32_t table_format;
	uint32_t slice_height;
	uint32_t slice_num;
	uint32_t *slice_offset;
	uint32_t max_line_size; // byte
	struct mtk_drm_dbi_static_cfg static_cfg;
	struct mtk_drm_dbi_fps_dbv_change_cfg fps_dbv_change_cfg;
};

struct bitstream_buffer {
	uint8_t *_self;
	uint8_t *_buffer;
	uint32_t used_entry;
	uint32_t used_bit;
	uint32_t size;
	uint32_t read_bit;
	struct mtk_drm_dbi_static_cfg static_cfg;
	struct mtk_drm_dbi_fps_dbv_change_cfg fps_dbv_change_cfg;
};

struct mtk_drm_dbi_cfg_info {
	struct mtk_drm_dbi_basic_info basic_info;
	struct mtk_drm_dbi_static_cfg static_cfg;
	struct mtk_drm_dbi_fps_dbv_node fps_dbv_node;
	struct mtk_drm_dbi_fps_dbv_change_cfg fps_dbv_change_cfg;
	struct mtk_drm_oddmr_dbv_node dbv_node;
	struct mtk_drm_oddmr_dbv_chg_cfg dbv_change_cfg;
	struct mtk_oddmr_dbi_remap_param remap_param;

/*dbi count*/
	struct mtk_dbi_count_helper count_helper;
	struct mtk_dbi_hw_count_config count_cfg;
	struct mtk_dbi_mode_reg_list count_static_cfg;
	struct mtk_dbi_mode_reg_list count_dfmt_cfg;
};

struct mtk_dbi_staic_backup {
	uint32_t num;
	uint32_t offset[100];
	uint32_t value[100];
	uint32_t mask[100];
};

unsigned int mtk_oddmr_dbi_find_start_slice(uint32_t slice_num, uint32_t slice_height, uint32_t start_line);
void mtk_oddmr_dbi_config(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle);
uint32_t mtk_oddmr_dbi_alpha_blend_int(uint32_t list_num, uint32_t *list_node,
	uint32_t *list_value, uint32_t target, uint32_t frac_bit);
void mtk_oddmr_dbi_change_remap_gain(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *pkg, uint32_t cur_max_time, enum mtk_oddmr_remap_ctrl remap_ctrl);
void mtk_oddmr_dbi_bl_chg(struct mtk_ddp_comp *comp, uint32_t bl_level, struct cmdq_pkt *handle);
void mtk_oddmr_dbi_timing_chg_dual(struct mtk_ddp_comp *comp,
	struct mtk_oddmr_timing *timing, struct cmdq_pkt *handle);
int mtk_oddmr_dbi_bpp(struct mtk_ddp_comp *comp);
void mtk_oddmr_dbi_srt_cal(struct mtk_ddp_comp *comp, int en);
void mtk_oddmr_dbi_ddren_en(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, unsigned int en);
int mtk_oddmr_dbi_init(struct mtk_ddp_comp *comp, struct mtk_drm_dbi_cfg_info *cfg_info);
int mtk_oddmr_dbi_enable(struct mtk_ddp_comp *comp, bool en);
unsigned int mtk_oddmr_get_dbi_hw_enable(struct mtk_drm_crtc *mtk_crtc);
unsigned int mtk_oddmr_get_dbi_init_done(struct mtk_drm_crtc *mtk_crtc);
void mtk_oddmr_dbi_trigger_ir_drop(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, uint32_t height);
void mtk_oddmr_dbi_read_ir_drop(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle);
int mtk_oddmr_get_dbi_enable(struct mtk_ddp_comp *comp);
void kernel_dbi_table_update(struct mtk_ddp_comp *comp, struct bitstream_buffer *ret_drm_data);
void kernel_dbi_table_update_V2(struct mtk_ddp_comp *comp, struct bitstream_buffer *ret_drm_data);
void kernel_dbi_table_update_V3(struct mtk_ddp_comp *comp, struct mtk_dbi_alg_comp_hw_param *data);
int mtk_oddmr_dbi_get_scp_lifecycle(struct mtk_ddp_comp *comp, void *params);
bool mtk_drm_dbi_backup(struct drm_crtc *crtc, void *get_phys, void *get_virt,
	void *get_size, unsigned int curr_bl, unsigned int curr_fps, int curr_temp);
void mtk_oddmr_dbi_config_per_frame_MT6995_A0(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle);
void mtk_oddmr_set_dbi_enable(struct mtk_ddp_comp *comp, uint32_t enable,
		struct cmdq_pkt *handle);



#endif
