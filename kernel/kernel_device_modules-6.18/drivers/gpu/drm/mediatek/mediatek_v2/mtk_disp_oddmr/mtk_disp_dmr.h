/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#ifndef __MTK_DISP_DMR_H__
#define __MTK_DISP_DMR_H__

#define DMR_TABLE_MAX 2
#define DMR_GAIN_MAX 15

#define DMR_DBV_TABLE_MAX 4
#define DMR_FPS_TABLE_MAX 4
#define DBI_GET_RAW_TYPE_FRAME_NUM (10)

#define MAX_BIN_NUM 8
#define MAX_BINSET_NUM 32
#define DMR_LINE_BUFFER 19
#define MAX_PID_LENGTH 256
#define MAX_DBV_MODE_NUM 5
#define CUS_MAX_DBV_NUM 50
#define CUS_MAX_FPS_NUM 5
#define DMR_SCALE_FACTOR_SIZE 32

enum mtk_dmr_version {
	MTK_DMR_V1,
	MTK_DMR_V2,
};

enum mtk_dmr_dbv_fps_type {
	GAIN_DBV_FPS_NODE = 0,
	RATIO_DBV_FPS_NODE,
	MASK_DBV_FPS_NODE,
	DBV_FPS_TYPE_NUM,
};

struct mtk_drm_dmr_basic_info {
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

struct mtk_drm_dmr_static_cfg {
	unsigned int reg_num;
	unsigned int *reg_offset;
	unsigned int *reg_mask;
	unsigned int *reg_value;
};

struct mtk_drm_dmr_fps_dbv_node {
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

struct mtk_drm_dmr_fps_dbv_change_cfg {
	unsigned int reg_num;
	unsigned int *reg_offset;
	unsigned int *reg_mask;
	unsigned int reg_total_count;
	unsigned int *reg_value; // 3D changed_reg[DBV_ind][FPS_ind],
	unsigned int reg_DC_total_count;
	unsigned int *reg_DC_value; // 3D changed_reg_DC[DBV_ind][FPS_ind],
};

struct mtk_drm_dmr_table_index {
	unsigned int DBV_table_num;
	unsigned int FPS_table_num;
	unsigned int table_byte_num;
	unsigned int DC_table_flag;
	unsigned int *DBV_table_idx; // 0, 2048
	unsigned int *FPS_table_idx; // 0, 60
};

struct mtk_drm_dmr_table_content {
	unsigned char *table_single;     // table_single[dbv0][fps0][0~table_bit_num]
	unsigned char *table_single_DC;

	unsigned char *table_L_single;
	unsigned char *table_L_single_DC;
	unsigned char *table_R_single;
	unsigned char *table_R_single_DC;
};

struct mtk_drm_oddmr_partial_update_params {
	unsigned int dbi_scale_factor_h;
	unsigned int dbi_scale_factor_v;
	unsigned int real_frame_width;
	unsigned int real_frame_height;
	unsigned int is_compression_mode;
	unsigned int compression_mode_ln_offset;
	unsigned int slice_num;
	unsigned int dmr_scale_factor_h[DMR_SCALE_FACTOR_SIZE];
	unsigned int dmr_scale_factor_v[DMR_SCALE_FACTOR_SIZE];
	unsigned int *slice_size; //byte base
	unsigned int *slice_height; //pixel base
};

struct mtk_drm_oddmr_panel_ID {
	uint32_t data_byte_num;
	uint8_t data[MAX_PID_LENGTH];
};

struct mtk_drm_dmr_cfg_info {
	struct mtk_drm_dmr_basic_info basic_info;
	struct mtk_drm_dmr_static_cfg static_cfg;
	unsigned int dbv_fps_type_num;
	struct mtk_drm_dmr_fps_dbv_node fps_dbv_node[DBV_FPS_TYPE_NUM];
	struct mtk_drm_dmr_fps_dbv_change_cfg fps_dbv_change_cfg[DBV_FPS_TYPE_NUM];
	struct mtk_drm_dmr_table_index table_index;
	struct mtk_drm_dmr_table_content table_content;
	struct mtk_drm_oddmr_partial_update_params dmr_pu_info;
	struct mtk_drm_oddmr_panel_ID panel_id;
};

struct mtk_drm_oddmr_reg_tuning {
	unsigned int reg_num;
	unsigned int *reg_addr;
	unsigned int *reg_mask;
	unsigned int *reg_value;
};

struct mtk_drm_oddmr_binset_info {
	unsigned int dbv_interval_num;
	unsigned int *dbv_interval_node; //1024 1520 2048:{0~1024, 1024~1520, 1520~2048, >2048}
	int *dbv_interval_bin_idx; // 0 1 2 -1
};

struct mtk_drm_oddmr_binset_cfg_info {
	unsigned int binfile_num;
	unsigned int binset_num;
	struct mtk_drm_dmr_basic_info basic_info;
	struct mtk_drm_oddmr_binset_info binset_list[MAX_BINSET_NUM];
	struct mtk_drm_oddmr_panel_ID panel_id;
	struct mtk_drm_dmr_fps_dbv_node remap_params;
};

struct mtk_drm_cus_setting_info {
	unsigned int dbv_mode_num;
	unsigned int default_dbv_mode;
	unsigned int dbv_fps_type_num;
	struct mtk_drm_dmr_fps_dbv_node fps_dbv_node[MAX_DBV_MODE_NUM][DBV_FPS_TYPE_NUM];
	struct mtk_drm_dmr_fps_dbv_change_cfg fps_dbv_change_cfg[MAX_DBV_MODE_NUM][DBV_FPS_TYPE_NUM];
};

struct cus_own_data {
	unsigned int size;
	void *data;
};

struct mtk_drm_oddmr_dmr_bin_wrap {
	unsigned int size;
	unsigned int bin_num;
	struct mtk_drm_dmr_cfg_info cfg_info[MAX_BIN_NUM];
};

struct mtk_disp_oddmr_dmr_data {
	atomic_t cur_dbv_node;
	atomic_t cur_fps_node;
	atomic_t cur_dbv_table_idx;
	atomic_t cur_fps_table_idx;
	struct mtk_drm_gem_obj *mura_table[MAX_BIN_NUM][DMR_DBV_TABLE_MAX][DMR_FPS_TABLE_MAX];
	struct mtk_drm_gem_obj *bigdmr_mura_table[MAX_BIN_NUM][DMR_DBV_TABLE_MAX][DMR_FPS_TABLE_MAX];
	atomic_t remap_enable;
	atomic_t dmr_bin_num;
	atomic_t cur_binset_idx;
	atomic_t cur_bin_idx;
	atomic_t bigdmr_cur_bin_idx;
	atomic_t dmr_timing_state; //bit3:binset_chg; bit2:dbv_chg; bit1:fps_chg; bit0:dbv_mode_chg
	atomic_t dmr_bin_chg;
	atomic_t cus_binset_state;
	atomic_t cus_setting_state;
	atomic_t cus_own_data_state;
	atomic_t reg_tuning_chg;
	atomic_t dmr_cfg_done;
	atomic_t dmr_switch_event;
	unsigned int max_table_size;
	unsigned int dmr_bl_level;
	unsigned int dmr_vrefresh;
	unsigned int dmr_dbv_mode;
	unsigned int dmr_binset_idx;
	unsigned int dmr_lib_stg1_all_bypass[MAX_BIN_NUM];
};

struct mtk_drm_dmr_share_info {
	unsigned int backup_reg_size;
	unsigned int backup_reg_pa;
	unsigned int backup_value_pa;
	unsigned int dmr_hw_enable;
	unsigned int panel_width;
	unsigned int panel_height;
};

int mtk_oddmr_dmr_binset_init (struct mtk_ddp_comp *comp,
	struct mtk_drm_oddmr_binset_cfg_info *binset_cfg_info);
int mtk_oddmr_dmr_init(struct mtk_ddp_comp *comp, struct mtk_drm_dmr_cfg_info *cfg_info);
int mtk_oddmr_bigdmr_init(struct mtk_ddp_comp *comp,
	struct mtk_drm_oddmr_dmr_bin_wrap *dmr_bin_wrap);
int mtk_oddmr_dmr_cus_own_data_init(struct mtk_ddp_comp *comp,
	struct cus_own_data *dmr_cus_own_data);
int mtk_oddmr_dmr_cus_binset_init(struct mtk_ddp_comp *comp,
	struct mtk_drm_oddmr_binset_cfg_info *cus_binset_info);
int mtk_oddmr_dmr_cus_setting_init(struct mtk_ddp_comp *comp,
	struct mtk_drm_cus_setting_info *cus_setting_info);
int mtk_oddmr_reg_tuning_init(struct mtk_ddp_comp *comp,
	struct mtk_drm_oddmr_reg_tuning *tuning_reg_info);
int mtk_oddmr_dmr_enable(struct mtk_ddp_comp *comp, bool en);
void mtk_oddmr_dmr_ddren_en(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, unsigned int en);
int mtk_oddmr_dmr_bpp(struct mtk_ddp_comp *comp, bool max);
void mtk_oddmr_dmr_srt_cal(struct mtk_ddp_comp *comp, int en);
void mtk_oddmr_dmr_bypass(struct mtk_ddp_comp *comp, int bypass,
		int caller, struct cmdq_pkt *handle);
void mtk_oddmr_set_dmr_enable_dual(struct mtk_ddp_comp *comp,
	uint32_t enable, struct cmdq_pkt *handle);
void mtk_oddmr_tuning_cfg(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *pkg, struct mtk_drm_oddmr_reg_tuning *tuning_info);
void mtk_bigdmr_set_partial_update(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *handle, struct mtk_rect partial_roi);
void mtk_dmr_udma_set_partial_update(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *handle, struct mtk_rect partial_roi);
void mtk_oddmr_bigdmr_config(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle);
void mtk_oddmr_top_dmr_cfg_per_frame(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle);
void mtk_oddmr_dmr_config(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle);
unsigned int mtk_oddmr_dmr_binset_check(struct mtk_ddp_comp *comp,
	unsigned int dmr_binset_idx, unsigned int dbv, struct cmdq_pkt *handle);
void mtk_oddmr_dmr_change_remap_gain(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg);
void mtk_oddmr_dmr_state_chg(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle);
bool mtk_drm_dmr_backup(struct drm_crtc *crtc, void *get_phys,
	void *get_virt, unsigned int offset, unsigned int size);
int mtk_oddmr_get_dmr_enable(struct mtk_ddp_comp *comp);
void mtk_oddmr_get_dmr_cus_own_data(struct mtk_ddp_comp *comp,
	struct cus_own_data *cus_data);
void mtk_oddmr_dmr_set_dmr_dump_enable (struct mtk_ddp_comp *comp, unsigned int en);
void mtk_oddmr_dmr_customize_info_dump(struct mtk_ddp_comp *comp);

#endif
