/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#ifndef __MTK_DISP_COLOR_H__
#define __MTK_DISP_COLOR_H__

struct mtk_disp_color_data {
	unsigned int color_offset;
	bool support_color21;
	bool support_color30;
	unsigned int color_window;
	bool support_shadow;
	bool need_bypass_shadow;
};

struct mtk_disp_color_tile_overhead {
	unsigned int in_width;
	unsigned int overhead;
	unsigned int comp_overhead;
};

struct mtk_disp_color_tile_overhead_v {
	unsigned int top_overhead_v;
	unsigned int bot_overhead_v;
	unsigned int comp_overhead_v;
};

struct color_backup {
	unsigned int COLOR_CFG_MAIN;
};

struct mtk_disp_color_primary {
	struct DISP_PQ_PARAM color_param;
	int ncs_tuning_mode;
	unsigned int split_en;
	unsigned int split_window_x_start;
	unsigned int split_window_y_start;
	unsigned int split_window_x_end;
	unsigned int split_window_y_end;
	struct DISPLAY_COLOR_REG color_reg;
	int color_reg_valid;
	unsigned int width;
	struct MDP_COLOR_CAP mdp_color_cap;
	struct DISPLAY_PQ_T color_index;
	struct DISP_AAL_DRECOLOR_PARAM drecolor_param;
	struct color_backup color_backup;
	struct mutex data_lock;
	unsigned int relay_state;
	unsigned int dirty_flag;
};

/**
 * struct mtk_disp_color - DISP_COLOR driver structure
 * @ddp_comp - structure containing type enum and hardware resources
 * @crtc - associated crtc to report irq events to
 */
struct mtk_disp_color {
	struct mtk_ddp_comp ddp_comp;
	struct drm_crtc *crtc;
	const struct mtk_disp_color_data *data;
	bool is_right_pipe;
	int path_order;
	struct mtk_ddp_comp *companion;
	struct mtk_disp_color_primary *primary_data;
	struct mtk_disp_color_tile_overhead tile_overhead;
	struct mtk_disp_color_tile_overhead_v tile_overhead_v;
	unsigned long color_dst_w;
	unsigned long color_dst_h;
	atomic_t color_is_clock_on;
	spinlock_t clock_lock;
	unsigned int set_partial_update;
	unsigned int roi_height;
};

enum DISP_COLOR_DIRTY_FLAG {
	SET_COLOR_REG = 0x00000001,
	DRECOLOR_SET_PARAM = 0x00000002,
};

struct disp_color_tn_regs {
//0X400
	int allBp;
	int yeBp;
	int seBp;
	int heBp;
//0x420 DISP_COLOR_DBG_CFG_MAIN in color
	int cr_ink_mode; //22-24
	int cb_ink_mode; //19-21
	int y_ink_mode; //16-18
	int w1_ink_en; //11
	int cr_replace; //10
	int cb_replace; //9
	int y_replace; //8
	int cap_en; // 2
	int ink_en; //0
//0x484 DISP_COLOR_POS_MAIN
	int pos_y; //bit16-31
	int pos_x; //bit0-15
//0x488 DISP_COLOR_INK_DATA_MAIN
	int ink_data_cb; //bit16-25
	int ink_data_y; //bit0-9
//0x48C DISP_COLOR_INK_DATA_MAIN_CR
	int ink_data_cr; //bit0-9
};

struct DISP_TN_REG {
	int offset;
	int value;
};

struct disp_color_tn_regs_map {
	__u32 offset;
	__u32 mask;
};

bool disp_color_reg_get(struct mtk_ddp_comp *comp,
	const char *reg_name, int *value);
void disp_color_bypass(struct mtk_ddp_comp *comp, int bypass, int caller,
	struct cmdq_pkt *handle);
void disp_color_regdump(struct mtk_ddp_comp *comp);
void disp_color_write_pos_main_for_dual_pipe(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, struct DISP_WRITE_REG *wParams,
	unsigned int pa, unsigned int pa1);
unsigned long disp_color_get_reg_offset(const char *reg_name);
// for displayPQ update to swpm tppa
unsigned int disp_color_bypass_info(struct mtk_drm_crtc *mtk_crtc);
#endif
