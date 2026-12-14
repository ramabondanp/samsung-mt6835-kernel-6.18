/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#ifndef __MTK_DISP_ODDMR_H__
#define __MTK_DISP_ODDMR_H__
#include <linux/uaccess.h>
#include <uapi/drm/mediatek_drm.h>
#include <linux/clk.h>
#include <linux/component.h>
#include <linux/of_device.h>
#include <linux/of_irq.h>
#include <linux/platform_device.h>
#include <linux/ratelimit.h>
#include <linux/soc/mediatek/mtk-cmdq-ext.h>
#include <linux/sched.h>
#include <uapi/linux/sched/types.h>
#include "../mtk_drm_crtc.h"
#include "../mtk_drm_ddp_comp.h"
#include "../mtk_dump.h"
#include "../mtk_drm_mmp.h"
#include "../mtk_drm_gem.h"
#include "../mtk_drm_fb.h"
#include "../mtk_dsi.h"
#include "mtk_disp_od.h"
#include "mtk_disp_dmr.h"
#include "mtk_disp_dbi.h"
#include "mtk_disp_spr2rgb.h"

extern bool debug_flow_log;
extern bool g_oddmr_dump_en;

#define ODDMRFLOW_LOG(fmt, arg...) do { \
	if (debug_flow_log) \
		DDPMSG("[FLOW]%s:" fmt, __func__, ##arg); \
	} while (0)

extern bool debug_flow_msg;
#define ODDMRFLOW_MSG(fmt, arg...) do { \
	if (debug_flow_msg) \
		DDPMSG("[FLOW]%s:" fmt, __func__, ##arg); \
	} while (0)

extern bool debug_low_log;
#define ODDMRLOW_LOG(fmt, arg...) do { \
	if (debug_low_log) \
		DDPMSG("[LOW]%s:" fmt, __func__, ##arg); \
	} while (0)

extern bool debug_api_log;
#define ODDMRAPI_LOG(fmt, arg...) do { \
	if (debug_api_log) \
		DDPMSG("[API]%s:" fmt, __func__, ##arg); \
	} while (0)

extern wait_queue_head_t g_oddmr_hrt_wq;

enum ODDMR_STATE {
	ODDMR_INVALID = 0,
	ODDMR_LOAD_PARTS,
	ODDMR_RELOAD,
	ODDMR_LOAD_DONE,
	ODDMR_INIT_DONE,
	ODDMR_TABLE_UPDATING,
	ODDMR_MODE_DONE,
};
enum ODDMR_USER_CMD {
	ODDMR_CMD_OD_SET_WEIGHT,
	ODDMR_CMD_OD_ENABLE,
	ODDMR_CMD_DMR_ENABLE,
	ODDMR_CMD_OD_INIT_END,
	ODDMR_CMD_EOF_CHECK_TRIGGER,
	ODDMR_CMD_OD_TUNING_WRITE_SRAM,
	ODDMR_CMD_ODDMR_DDREN_OFF,
	ODDMR_CMD_ODDMR_REMAP_EN,
	ODDMR_CMD_ODDMR_REMAP_OFF,
	ODDMR_CMD_ODDMR_REMAP_CHG,
	ODDMR_CMD_SET_SPR2RGB,
};
enum MTK_ODDMR_MODE_CHANGE_INDEX {
	MODE_ODDMR_NOT_DEFINED = 0,
	MODE_ODDMR_DSI_VFP = BIT(0),
	MODE_ODDMR_DSI_HFP = BIT(1),
	MODE_ODDMR_DSI_CLK = BIT(2),
	MODE_ODDMR_DSI_RES = BIT(3),
	MODE_ODDMR_DDIC = BIT(4),
	MODE_ODDMR_MSYNC20 = BIT(5),
	MODE_ODDMR_DUMMY_PKG = BIT(6),
	MODE_ODDMR_LTPO = BIT(7),
	MODE_ODDMR_MAX,
};

enum MTK_ODDMR_DMR_MODE_TYPE {
	DMR_MODE_TYPE_RGB8X8L4 = 0,
	DMR_MODE_TYPE_RGB8X8L8 = 1,
	DMR_MODE_TYPE_RGB4X4L4 = 2,
	DMR_MODE_TYPE_RGB4X4L8 = 3,
	DMR_MODE_TYPE_W2X2L4 = 4,
	DMR_MODE_TYPE_W2X2Q = 5,
	DMR_MODE_TYPE_RGB4X4Q = 6,
	DMR_MODE_TYPE_W4X4Q = 7,
	DMR_MODE_TYPE_RGB7X8Q = 8,
};

enum DISP_ODDMR_SLC_IDX {
	OD_SLC,
	DMR_SLC,
	DBI_SLC,
	ODDMR_SLC_NUM,
};

enum MTK_DBV_MODE {
	DBV_PWM_MODE,
	DBV_DC_MODE,
};

enum MTK_ODDMR_DMR_AC_REQ {
	AC_REQUEST_INVALID,
	DMR_AC_REQUEST,
};

struct mtk_disp_oddmr_data {
	bool need_bypass_shadow;
	/* dujac not support update od table */
	bool is_od_support_table_update;
	bool is_support_rtff;
	bool is_od_support_hw_skip_first_frame;
	bool is_od_need_crop_garbage;
	bool is_od_need_force_clk;
	bool is_od_support_sec;
	bool is_od_merge_lines;
	bool is_od_table_bl_chg;
	bool is_od_support_mode_chg;
	int tile_overhead;
	uint32_t dmr_buffer_size;
	uint32_t dbir_buffer_size;
	uint32_t odr_buffer_size;
	uint32_t odw_buffer_size;
	/*p_num: 1tNp, pixel num*/
	uint32_t p_num;
	irqreturn_t (*irq_handler)(int irq, void *dev_id);
	enum mtk_dbi_version dbi_version;
	enum mtk_dmr_version dmr_version;
	enum mtk_od_version od_version;
	enum mtk_oddmr_spr2rgb_version s2r_version;
	enum mtk_oddmr_remap_version remap_version;
	bool is_dmr_support_stash;
	unsigned int stash_lead_time;
	bool is_dbi_support_stash;
	bool is_od_support_stash;
	unsigned int min_port_bw;
	unsigned int min_stash_port_bw;
	int slc_read_alloc;
	int slc_period;
	void (*sodi_config)(struct drm_device *drm, enum mtk_ddp_comp_id id,
			    struct cmdq_pkt *handle, void *data);
	bool dbi_compress_support;
	bool multi_larbs_support;
	bool dbi_need_close_ddren;
	bool od_tc_support;
};

struct mtk_disp_oddmr_cfg {
	uint32_t width;
	uint32_t height;
	uint32_t comp_in_width;
	uint32_t comp_overhead;
	uint32_t total_overhead;
};
struct mtk_disp_oddmr_tile_overhead_v {
	unsigned int top_overhead_v;
	unsigned int bot_overhead_v;
	unsigned int comp_overhead_v;
};
struct mtk_disp_oddmr_parital_data_v {
	unsigned int dbi_y_ini;
	unsigned int dbi_udma_y_ini;
	unsigned int y_idx2_ini;
	unsigned int y_remain2_ini;
};

struct work_struct_oddmr_data {
	void *data;
	struct work_struct task;
};

/**
 * struct mtk_disp_oddmr_primary - DISP_oddmr driver structure for dualpipe common data
 */
struct mtk_disp_oddmr_primary {
	bool od_support;
	bool dmr_support;
	bool dbi_support;
	atomic_t frame_dirty;
	atomic_t sof_irq_available;
	/* 2: need oddmr hrt, 1: oddmr hrt done, 0:nothing to do */
	atomic_t dmr_hrt_done;
	atomic_t dbi_hrt_done;
	struct mtk_oddmr_timing current_timing;
	struct mtk_oddmr_panelid panelid;
	struct task_struct *sof_irq_event_task;
	struct wait_queue_head sof_irq_wq;
	struct wait_queue_head hrt_wq;
	struct wait_queue_head frame_dirty_wq;
	struct wait_queue_head dmr_switch_wq;
	struct wait_queue_head dmr_enable_wq;
	struct mutex clock_lock;
	struct mutex timing_lock;
	struct mutex dbi_data_lock;
	struct mutex dmr_data_lock;
	struct mutex dmr_cus_own_data_lock;
	enum ODDMR_STATE od_state;
	enum ODDMR_STATE dmr_state;
	enum ODDMR_STATE bigdmr_state;
	enum ODDMR_STATE dbi_state;
	struct mtk_drm_dmr_cfg_info dmr_multi_bin[MAX_BIN_NUM];
	struct mtk_drm_oddmr_dmr_bin_wrap bigdmr_bin_wrap;
	struct mtk_drm_oddmr_binset_cfg_info dmr_binset_cfg_info;
	struct mtk_drm_oddmr_binset_cfg_info dmr_cus_binset_info;
	struct mtk_drm_cus_setting_info dmr_cus_setting_info;
	struct cus_own_data dmr_cus_own_data;
	struct mtk_drm_oddmr_reg_tuning oddmr_reg_tuning_info;
	struct mtk_drm_dbi_cfg_info dbi_cfg_info;
	struct mtk_drm_dbi_cfg_info dbi_cfg_info_tb1;
	struct workqueue_struct *oddmr_wq;
	struct work_struct_oddmr_data update_table_work;
	int slc_frame_cnt[ODDMR_SLC_NUM];
	struct drm_mtk_dbi_caps dbi_caps;
	bool dmr_first_en;
	struct mtk_disp_od_primary od_primary;
	bool fix_bl_fps;
};

/**
 * struct mtk_disp_oddmr - DISP_oddmr driver structure
 * @ddp_comp - structure containing type enum and hardware resources
 */
struct mtk_disp_oddmr {
	struct mtk_ddp_comp	 ddp_comp;
	const struct mtk_disp_oddmr_data *data;
	bool is_right_pipe;
	int path_order;
	struct mtk_ddp_comp *companion;
	struct mtk_disp_oddmr_primary *primary_data;
	struct mtk_disp_oddmr_od_data od_data;
	struct mtk_disp_oddmr_dmr_data dmr_data;
	struct mtk_disp_oddmr_dbi_data dbi_data;
	struct mtk_disp_oddmr_remap_data remap_data;
	struct mtk_disp_oddmr_cfg cfg;
	atomic_t oddmr_clock_ref;
	int dmr_enable_req;
	int dmr_enable;
	uint32_t dmr_bypass;
	atomic_t reg_tuning_en;
	int dbi_enable_req;
	int dbi_enable;
	unsigned int spr_enable;
	unsigned int spr_relay;
	unsigned int spr_format;
	bool s2r_bypass;
	uint32_t qos_srt_dmrr;
	uint32_t last_qos_srt_dmrr;
	uint32_t qos_srt_dbir;
	uint32_t last_qos_srt_dbir;
	uint32_t srt_delay_dbi;
	uint32_t last_cal_srt_dbi;
	uint32_t qos_srt_odr;
	uint32_t last_qos_srt_odr;
	uint32_t qos_srt_odw;
	uint32_t last_qos_srt_odw;
	uint32_t last_hrt_dmrr;
	uint32_t last_hrt_dmrr_stash;
	uint32_t last_hrt_dbir;
	uint32_t last_hrt_odrw;
	uint32_t last_hrt_odrw_stash;
	struct icc_qos_ctx *qos_req_dmrr;
	struct icc_qos_ctx *qos_req_dbir;
	struct icc_qos_ctx *qos_req_odr;
	struct icc_qos_ctx *qos_req_odw;
	struct icc_qos_ctx *qos_req_dmrr_hrt;
	struct icc_qos_ctx *qos_req_dmrr_stash_hrt;
	struct icc_qos_ctx *qos_req_dbir_hrt;
	struct icc_qos_ctx *qos_req_dbir_stash_hrt;
	struct icc_qos_ctx *qos_req_odr_hrt;
	struct icc_qos_ctx *qos_req_odw_hrt;
	struct icc_qos_ctx *qos_req_odr_stash_hrt;
	struct icc_qos_ctx *qos_req_odw_stash_hrt;
	uint32_t irq_status;
	/* larb_cons idx */
	uint32_t larb_dmrr;
	uint32_t larb_dbir;
	uint32_t larb_odr;
	uint32_t larb_odw;
	uint32_t use_slc[ODDMR_SLC_NUM];
	uint32_t od_user_gain;
	uint32_t od_user_gain2;
	/*user pq od bypass lock*/
	uint32_t pq_od_bypass;
	struct mtk_disp_oddmr_tile_overhead_v tile_overhead_v;
	unsigned int set_partial_update;
	unsigned int roi_height;
	unsigned int roi_y;
	struct mtk_disp_oddmr_parital_data_v dbi_pu_data;
	struct clk *od_tc_clk;
	unsigned int oddmr_irq_en;
};

inline struct mtk_disp_oddmr *comp_to_oddmr(struct mtk_ddp_comp *comp);
inline unsigned int mtk_oddmr_read(struct mtk_ddp_comp *comp,
		unsigned int offset);
inline void mtk_oddmr_write_mask_cpu(struct mtk_ddp_comp *comp,
		unsigned int value, unsigned int offset, unsigned int mask);
inline void mtk_oddmr_write_cpu(struct mtk_ddp_comp *comp,
		unsigned int value, unsigned int offset);
inline void mtk_oddmr_write(struct mtk_ddp_comp *comp, unsigned int value,
		unsigned int offset, void *handle);
inline void mtk_oddmr_write_mask(struct mtk_ddp_comp *comp, unsigned int value,
		unsigned int offset, unsigned int mask, void *handle);
bool mtk_oddmr_match_panelid(struct mtk_oddmr_panelid *read,
		struct mtk_oddmr_panelid *expected);
int mtk_oddmr_acquire_clock(struct mtk_ddp_comp *comp);
int mtk_oddmr_release_clock(struct mtk_ddp_comp *comp);
inline struct mtk_drm_gem_obj *
mtk_oddmr_load_buffer(struct drm_crtc *crtc,
		size_t size, void *addr, bool secu);
void mtk_oddmr_set_spr2rgb(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg);
int mtk_drm_ioctl_oddmr_load_param(struct drm_device *dev, void *data,
		struct drm_file *file_priv);
int mtk_drm_ioctl_oddmr_ctl(struct drm_device *dev, void *data,
		struct drm_file *file_priv);
void mtk_oddmr_timing_chg(struct mtk_ddp_comp *comp, struct mtk_oddmr_timing *timing, struct cmdq_pkt *handle);
void mtk_oddmr_bl_chg(struct mtk_ddp_comp *comp, uint32_t bl_level, struct cmdq_pkt *handle);
int mtk_oddmr_hrt_cal_notify(struct drm_device *dev, int disp_idx, int *oddmr_hrt);
void mtk_disp_oddmr_debug(struct drm_crtc *crtc, const char *opt);
unsigned int check_oddmr_err_event(void);
void clear_oddmr_err_event(void);
void mtk_oddmr_scp_status(bool enable);
int mtk_oddmr_load_param(struct mtk_disp_oddmr *priv, struct mtk_drm_oddmr_param *param);
bool mtk_oddmr_is_svp_on_mtee(void);
void mtk_oddmr_set_top_clk_force(struct mtk_ddp_comp *comp, uint32_t enable, struct cmdq_pkt *handle);
void mtk_oddmr_set_crop(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg);
void mtk_oddmr_set_crop_dual(struct mtk_ddp_comp *comp, struct cmdq_pkt *pkg);
int mtk_oddmr_linear_interpolation(int x, int x1, int y1, int x2, int y2);
int mtk_oddmr_linear_interpolation_round(int x, int x1, int y1, int x2, int y2);
void mtk_oddmr_dmr_set_slc(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle, int ar);
int disp_oddmr_slc_request(struct mtk_ddp_comp *comp, enum DISP_ODDMR_SLC_IDX idx);
int disp_oddmr_slc_valid(struct mtk_ddp_comp *comp, enum DISP_ODDMR_SLC_IDX idx);
void mtk_oddmr_dbi_set_slc(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle, int ar);
void mtk_oddmr_od_set_slc(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle, int ar, int aw);
void init_buffer(struct bitstream_buffer *a, uint32_t initialSize);
void free_buffer(struct bitstream_buffer *a);
void init_read(struct bitstream_buffer *a);
int get_buffer(struct bitstream_buffer *a, int bits);
void put_buffer(struct bitstream_buffer *a, uint32_t data, uint32_t data_bits);
unsigned char _reverse(unsigned char n);
void mtk_oddmr_remap_gain_update(struct mtk_ddp_comp *comp,
	enum mtk_oddmr_remap_ctrl remap_ctrl, struct mtk_oddmr_remap_user_info user_info);
void mtk_oddmr_top_cfg_per_frame(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle);
void mtk_oddmr_top_config(struct mtk_ddp_comp *comp,
	struct mtk_ddp_config *cfg, struct cmdq_pkt *handle);
void mtk_oddmr_top_prepare(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle);
void mtk_oddmr_dmr_read_after_eof(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle);
void mtk_oddmr_key_dump(struct mtk_ddp_comp *comp);
void disp_oddmr_atomic_cb(struct mtk_cmdq_cb_data *cb_data);

#endif
