/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#ifndef __MTK_DISP_OD_H__
#define __MTK_DISP_OD_H__
#include <linux/uaccess.h>
#include <uapi/drm/mediatek_drm.h>
#include <linux/clk.h>
#include <linux/component.h>
#include <linux/of_device.h>
#include <linux/of_irq.h>
#include <linux/platform_device.h>
#include <linux/ratelimit.h>
#include <linux/sched.h>
#include <uapi/linux/sched/types.h>
#include "../mtk_drm_crtc.h"

#define OD_TABLE_MAX 128
#define OD_GAIN_MAX 15
#define OD_FPS_NODE_MAX 8
#define OD_FPS_ALPHA_MAX 128
#define OD_DBV_NODE_MAX 16

#define ODDMR_SECTION_WHOLE 0
#define ODDMR_SECTION_END 0xFEFE
//MTK_ODDMR_OD_BASIC_SUB_ID
#define OD_BASIC_WHOLE ODDMR_SECTION_WHOLE
#define OD_BASIC_PARAM 0x0100
#define OD_BASIC_PQ 0x0200
#define OD_BASIC_END ODDMR_SECTION_END

//MTK_ODDMR_OD_TABLE_SUB_ID
#define OD_TABLE_WHOLE ODDMR_SECTION_WHOLE
#define OD_TABLE_BASIC_INFO 0x0100
#define OD_TABLE_GAIN_TABLE 0x0200
#define OD_TABLE_PQ_OD 0x0300
#define OD_TABLE_FPS_GAIN_TABLE 0x0400
#define OD_TABLE_DBV_GAIN_TABLE 0x0500
#define OD_TABLE_DATA 0x0600
#define OD_TABLE_END ODDMR_SECTION_END

struct drm_crtc;
struct mtk_ddp_comp;
struct cmdq_pkt;
struct mtk_drm_gem_obj;
struct mtk_oddmr_timing;
struct mtk_disp_oddmr;

enum MTK_ODDMR_PARAM_DATA_TYPE {
	ODDMR_OD_BASIC_INFO = 0x03,
	ODDMR_OD_TABLE = 0x04,
	ODDMR_1ST_OD_TABLE = 0x05,
	ODDMR_2ST_OD_TABLE = 0x06,
};

enum MTK_ODDMR_OD_MODE_TYPE {
	OD_MODE_0 = 0,
	OD_MODE_1 = 1,
	OD_MODE_2 = 2,
	OD_MODE_4 = 4,
	OD_MODE_5 = 5,
	OD_MODE_6 = 6,
	OD_MODE_7 = 7,
	OD_MODE_8 = 8,
};

/***************** file parsing ******************/
struct mtk_oddmr_pq_pair {
	uint32_t addr;
	uint32_t value;
};

struct mtk_oddmr_pq_param {
	uint32_t counts;
	struct mtk_oddmr_pq_pair *param;
};

struct mtk_oddmr_table_raw {
	/* size unit 1 byte */
	uint32_t size;
	uint8_t *value;
};

struct mtk_oddmr_table_gain {
	uint32_t item;
	uint32_t value_r;
	uint32_t value; // used as g from mt6993
	uint32_t value_b;
};

/* mt6995 fps/dbv nodes */
struct mtk_oddmr_od_node {
	uint32_t count;
	uint32_t *node;
};

/* mt6995 fps/dbv alpha nodes */
struct mtk_oddmr_od_alpha {
	uint32_t count;
	uint32_t *node;
	uint32_t *value;
};

/***************** od param ******************/
/* od alloc table pq gain_table */
/* od table */
struct mtk_oddmr_od_table_basic_info {
	uint32_t width;
	uint32_t height;
	uint32_t fps;
	uint32_t dbv;
	uint32_t min_fps;
	uint32_t max_fps;
	uint32_t min_dbv;
	uint32_t max_dbv;
	uint32_t remap_gian; // added from mt6993
	uint32_t table_offset; // added from mt6993
	uint32_t reserved;
};
struct mtk_oddmr_od_table {
	struct mtk_oddmr_od_table_basic_info table_basic_info;
	uint8_t *gain_table_raw;
	struct mtk_oddmr_pq_param pq_od;
	uint32_t fps_cnt;
	struct mtk_oddmr_table_gain fps_table[OD_GAIN_MAX];
	uint32_t bl_cnt;
	struct mtk_oddmr_table_gain bl_table[OD_GAIN_MAX];
	struct mtk_oddmr_table_raw raw_table;
};

struct mtk_oddmr_od_basic_param {
	uint32_t bin_version; // added from mt6993
	struct mtk_oddmr_panelid panelid;
	/* 0:AP 1:ddic */
	uint32_t resolution_switch_mode;
	uint32_t panel_width;
	uint32_t panel_height;
	uint32_t table_cnt;
	uint32_t od_mode;
	/* 0:no_dither 1:12to11 2:12to10 */
	uint32_t dither_sel;
	uint32_t dither_ctl;
	/* bit(0) hscaling, bit(1) vscaling */
	uint32_t scaling_mode;
	uint32_t nonlinear_node_cnt; // added from mt6993
	uint32_t od_hsk_2;
	uint32_t od_hsk_3;
	uint32_t od_hsk_4;
	uint32_t reserved;
};

/* added from mt6995 */
struct mtk_oddmr_od_basic_param2 {
	uint32_t fps_div;
	uint32_t od_2nd;
	uint32_t self_refresh_mode;
	uint32_t od_1st_user_weight_R;
	uint32_t od_1st_user_weight_G;
	uint32_t od_1st_user_weight_B;
	uint32_t od_2nd_user_weight_R;
	uint32_t od_2nd_user_weight_G;
	uint32_t od_2nd_user_weight_B;
};

/* mt6995 od_table_basic_info */
struct mtk_oddmr_od_adl_basic_info {
	uint32_t adl_offset;
	struct mtk_oddmr_od_node fps_nodes;
	struct mtk_oddmr_od_alpha fps_alphas;
	struct mtk_oddmr_od_node dbv_nodes;
	uint32_t *remap_offset; //num = dbv_node count
	uint32_t *multiframe_cnt; //num = dbv_node count
	uint32_t *self_refresh_cnt; //num = dbv_node count
	struct mtk_oddmr_od_alpha dbv_alphas;
};

/* od basic info */
struct mtk_oddmr_od_basic_info {
	struct mtk_oddmr_od_basic_param basic_param;
	struct mtk_oddmr_od_basic_param2 basic_param2;
	struct mtk_oddmr_pq_param basic_pq;
};
struct mtk_oddmr_od_param {
	struct mtk_oddmr_od_basic_info od_basic_info;
	struct mtk_oddmr_od_table *od_tables[OD_TABLE_MAX];
	bool valid_table[OD_TABLE_MAX];
	int valid_table_cnt;
	int updata_dram_table;
	/* added from mt6995 */
	struct mtk_oddmr_od_adl_basic_info adl_basic_info;
	struct mtk_drm_gem_obj *adl_table[2];
};

struct mtk_disp_od_dbv_param {
	uint32_t index_l;
	uint32_t index_h;
	uint32_t alpha;
};

/* od mt6995 tuning */
struct mtk_oddmr_od_tuning_param {
	struct mtk_disp_od_dbv_param dbv_param;
	uint32_t od_2nd;
	uint32_t sw_fps;
	uint32_t start_pq;
	uint32_t len_pq;
	uint32_t start_fps_alpha;
	uint32_t start_dbv_alpha;
	uint32_t start_adlr;
	uint32_t start_adlw;
	int adl_idx[4];
	uint32_t *buf;
	int buf_size; /* byte count of buf[] */
};

enum mtk_od_version {
	MTK_OD_V1,
	MTK_OD_V2,
	MTK_OD_V3,
	MTK_OD_V4,
};

#define NUM_OD_SCALING_MODE 3
enum mtk_od_scaling_mode {
	MTK_OD_SCALING_MODE_H = 1,
	MTK_OD_SCALING_MODE_M = 3,
	MTK_OD_SCALING_MODE_L = 7,
};

struct mtk_disp_od_primary {
	/*
	 * od_weight_trigger is used to trigger od set pq
	 * is used in resume, res switch flow frame 2
	 * frame 1: od on weight = 0 (weight_trigger == 1)
	 * frame 2: od on weight != 0 (weight_trigger == 0)
	 */
	atomic_t od_weight_trigger;
	atomic_t sof_irq_for_od_sram;
	/* 2: need oddmr hrt, 1: oddmr hrt done, 0:nothing to do */
	atomic_t od_hrt_done;
	struct mtk_oddmr_timing od_content_timing;
	struct wait_queue_head od_sram_wq;
	struct wait_queue_head od_deinit_wq;
	struct mutex od_load_param_lock;
	struct mutex od_enable_req_lock;
	struct mutex od_tuning_lock;
	struct mtk_oddmr_od_param od_param;
	int od_basic_info_loaded;
	bool frame_dirty_last;
	/* 0: vrefresh, 1: content fps */
	uint32_t od_fps_mode;
	/* 0: 1000/od_min_fps, >0: od_wait_time (ms) */
	uint32_t od_wait_time;
	uint32_t od_min_fps;
	uint32_t od_max_fps;
	ktime_t sof_time;
	ktime_t sof_time_last;
	atomic_t od_deinit;
	uint32_t scaling_mode_req;
	uint32_t scaling_mode_cur;
	bool scaling_mode_chg;
	bool is_1st_frame; //treated as 1st frame: no effect + full frame
	/* 2nd od */
	uint32_t od_2nd_last;
	uint32_t od_2nd_req;
	/* pu */
	uint32_t max_pu_cnt;
	uint32_t cur_pu_cnt;
	/* adl */
	uint8_t adl_1st_en;
	uint8_t adl_2nd_en;
	bool adl_req; //0: none, 1: bl chg / timing chg / first enable
	bool adl_force_req; //0: none, 1: resume force adl
	bool adl_en;
	atomic_t adl_lock;//locked from enabling
	int adl_idx[4];
	/* retrig */
	bool prev_frame; //0: AC, 1: retrig
	uint32_t retrig_num;
	uint32_t retrig_fps;
	int retrig_num_req;
	/* tuning */
	struct mtk_oddmr_od_tuning_param od_tuning_param;
	atomic_t od_tuning_apply;
};

struct mtk_oddmr_od_tc_param {
	bool tc_422;
	uint32_t full_height;
	uint32_t full_width;
	uint32_t pic_height;
	uint32_t pic_width;
	uint32_t slice_height;
	uint32_t slice_width;
	uint32_t chunk_size;
	uint32_t slice_num;
	uint32_t chunk_size_144b_num;
	uint32_t idd;
	uint32_t isv;
	uint32_t sii;
	uint32_t sdi;
	uint32_t flbo;
	uint32_t nbo;
	uint32_t sbo;
	uint32_t fo;
	uint32_t data_bytes[NUM_OD_SCALING_MODE];
	uint32_t data_bytes_aligned[NUM_OD_SCALING_MODE];
	bool slice_height_halved;
};

struct mtk_disp_oddmr_od_data {
	int od_enable_req;
	int od_enable;
	int od_enable_last;
	bool od_force_off;
	bool od_force_off2;
	bool od_force_off_last;
	int od_update_sram;
	uint32_t ln_offset;
	uint32_t merge_lines;
	int bpp;
	uint32_t base_line_jump;
	int od_set_pu_done;
	int od_sram_read_sel;
	uint32_t spr_rgbg_mode;
	uint32_t od_dram_sel[2];
	int od_sram_table_idx[2];
	/* TODO: sram 0,1 fixed pkg, need support sram1 update */
	/* od_sram_pkgs[a][b]
	 *	a:which table for dram
	 *	b:this table save in which sram
	 */
	struct cmdq_pkt *od_sram_pkgs[OD_TABLE_MAX][2];
	struct mtk_drm_gem_obj *r_channel;
	struct mtk_drm_gem_obj *g_channel;
	struct mtk_drm_gem_obj *b_channel;
	struct mtk_drm_gem_obj *channel;
	unsigned int hrt_idx;
	bool od_sram_check;
	bool od_sram_reading;
	uint8_t *buf_read_sram;
	unsigned int od_cur_bl_level;
	unsigned int od_cur_vrefresh;
	atomic_t od_gain_update;
	bool de_align4_en;
	/* pu */
	unsigned int *roi_height_last;
	unsigned int *roi_y_last;
	/* tc */
	struct mtk_oddmr_od_tc_param od_tc;
};

extern uint32_t g_od_check_trigger;
void mtk_oddmr_od_prepare(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle);
void mtk_oddmr_od_get_scaling(uint32_t scaling_mode, uint32_t *hscaling, uint32_t *vscaling);
int mtk_oddmr_od_bpp(struct mtk_ddp_comp *comp, int mode, uint32_t scaling_mode);
int mtk_oddmr_od_bpp_v(struct mtk_ddp_comp *comp, int mode, uint32_t scaling_mode);
void mtk_oddmr_od_timing_chg_dual(struct mtk_ddp_comp *comp,
	struct mtk_oddmr_timing *timing, struct cmdq_pkt *handle);
void mtk_oddmr_od_bl_chg(struct mtk_ddp_comp *comp, uint32_t bl_level, struct cmdq_pkt *handle);
void mtk_oddmr_create_workqueue(struct mtk_disp_oddmr *oddmr_data);
int mtk_cal_oddmr_od_valid_partial_roi(struct mtk_ddp_comp *comp,
				struct mtk_rect *partial_roi);
int mtk_oddmr_od_tc_vscaling2(struct mtk_drm_crtc *mtk_crtc);
int mtk_oddmr_od_set_partial_update(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *handle, unsigned int top_overhead_v,
		unsigned int bot_overhead_v, unsigned int full_height);
int mtk_oddmr_get_od_enable(struct mtk_ddp_comp *comp);
void mtk_oddmr_od_sec_bypass(struct mtk_ddp_comp *comp, uint32_t sec_on, struct cmdq_pkt *handle);
void mtk_oddmr_pq_od_bypass(struct mtk_ddp_comp *comp, int bypass,
		int caller, struct cmdq_pkt *handle);
void mtk_oddmr_od_config(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *handle);
void mtk_oddmr_odr_get_status(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle);
void mtk_oddmr_ddren(struct cmdq_pkt *cmdq_handle,
	struct drm_crtc *crtc, int en);
void mtk_oddmr_od_ddren_en(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, unsigned int en);
void mtk_oddmr_od_sw_reset(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle);
int disp_oddmr_sof_kthread(void *data);
void mtk_oddmr_dump_od_param(struct mtk_ddp_comp *comp);
void mtk_oddmr_od_debug(struct mtk_disp_oddmr *oddmr_data, const char *opt);
int mtk_oddmr_od_pq_ioctl_transact(struct mtk_ddp_comp *comp,
	unsigned int cmd, void *params, unsigned int size);
int mtk_oddmr_od_user_cmd(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle,
		uint32_t cmd, void *data);
void mtk_oddmr_od_pre_cfg(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle);
void mtk_oddmr_od_adl_req(struct mtk_ddp_comp *comp);
void mtk_oddmr_od_adl_trig(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle);
void mtk_oddmr_od_retrig_cfg(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle);
void mtk_oddmr_od_late_cfg_dual(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle);
void mtk_oddmr_od_restore_pre_cfg_mt6995(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle);
void mtk_oddmr_od_restore_late_cfg_mt6995(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle);
void mtk_oddmr_od_read_after_eof(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle);
void mtk_oddmr_od_trig_done_cb(struct mtk_drm_crtc *mtk_crtc);
void mtk_oddmr_od_key_dump(struct mtk_ddp_comp *comp);

enum od_debug_slot {
	/* od_eof_920 */
	OD_DBG_920 = 0,
	OD_DBG_980,
	OD_DBG_9A0,
	OD_DBG_9D4,
	/* od_eof_b20 */
	OD_DBG_B20,
	OD_DBG_B80,
	OD_DBG_BA0,
	OD_DBG_BD4,
	/* od_eof_30920 */
	OD_DBG_30920,
	OD_DBG_30924,
	OD_DBG_30928,
	OD_DBG_3092C,
	/* od_eof_30940 */
	OD_DBG_30940,
	OD_DBG_30944,
	OD_DBG_30948,
	OD_DBG_3094C,
	/* od_eof_30950 */
	OD_DBG_30950,
	OD_DBG_30954,
	OD_DBG_30958,
	OD_DBG_3095C,
	/* od_eof_30960 */
	OD_DBG_30960,
	OD_DBG_30964,
	OD_DBG_30968,
	OD_DBG_3096C,
	/* od_eof_30970 */
	OD_DBG_30970,
	OD_DBG_30974,
	OD_DBG_30978,
	OD_DBG_3097C,
	/* od_eof_307e4 */
	OD_DBG_307E4,
	OD_DBG_307E8,
	OD_DBG_307EC,
	/* od_eof_307f0 */
	OD_DBG_307F0,
	OD_DBG_307F4,
	OD_DBG_307F8,
	/* od_eof_30758 */
	OD_DBG_30758,
	OD_DBG_3075C,
	/* od_eof_30880 */
	OD_DBG_30880,
	OD_DBG_30898,
	OD_DBG_3089C,
	OD_DBG_308A0,
	/* od_eof_30884 */
	OD_DBG_30884,
	OD_DBG_308A4,
	OD_DBG_308A8,
	OD_DBG_308AC,
	/* total */
	OD_DBG_NUM,
};

#endif
