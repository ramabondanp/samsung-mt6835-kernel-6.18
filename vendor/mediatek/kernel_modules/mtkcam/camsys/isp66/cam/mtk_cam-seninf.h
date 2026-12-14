/* SPDX-License-Identifier: GPL-2.0 */
/* Copyright (c) 2019 MediaTek Inc. */

#ifndef __MTK_CAM_SENINF_H__
#define __MTK_CAM_SENINF_H__

#include <linux/kthread.h>
#include <linux/remoteproc.h>
#include <linux/timer.h>
#include <media/v4l2-subdev.h>
#include <media/v4l2-ctrls.h>
#include <media/v4l2-fwnode.h>

#include "clk-fmeter.h"
#include "mtk_cam-seninf-def.h"
#include "mtk_cam-seninf-rproc-ctrl.h"
#include "imgsensor-user.h"
#include "mtk_cam-seninf-regs.h"
#include "mtk_cam-seninf-if.h"
#include "mtk_cam-aov.h"
#include "mtk_cam-aov-data-isp66.h"
#include "mtk_cam-seninf_control-66.h"
#include <linux/atomic.h>
#include <linux/kfifo.h>

/* def V4L2_MBUS_CSI2_IS_USER_DEFINED_DATA */
#define SENINF_VC_ROUTING
// #define REDUCE_KO_DEPENDENCY_FOR_SMT

/* #define SENTEST_DVT_SUPPORT */

#ifdef SENTEST_DVT_SUPPORT
#define PARAM_PATH "/vendor/firmware/sensor/seninf_csi_port_mode"
#endif

#define CSI_EFUSE_SET
//#define SENINF_UT_DUMP
#define ERR_DETECT_TEST
#undef DOUBLE_PIXEL_EN

/* Declaration for POC: msk vsync outmux id notification */
struct mtk_cam_device;

#define seninf_logi(_ctx, format, args...) do { \
	if ((_ctx)) { \
		dev_info((_ctx)->dev, "[%s][%s] " format, \
			((_ctx)->sensor_sd) ? (_ctx)->sensor_sd->name : "none", \
			 __func__, ##args); \
	} else { \
		pr_info("[no_seninf_ctx][%s] " format, \
			 __func__, ##args); \
	} \
} while (0)

#define seninf_logd(_ctx, format, args...) do { \
	if ((_ctx) && unlikely(*((_ctx)->core->seninf_dbg_log))) { \
		dev_info((_ctx)->dev, "[%s][%s] " format, \
			((_ctx)->sensor_sd) ? (_ctx)->sensor_sd->name : "none", \
			__func__, ##args); \
	} \
} while (0)

struct seninf_ctx;

/* aov sensor use */
#define AOV_SENINF_NUM 6
extern struct mtk_seninf_aov_ctrl g_aov_ctrl[AOV_SENINF_NUM];

struct seninf_struct_pair {
	u32 first;
	u32 second;
};

struct seninf_struct_map {
	const char * const key;
	u32 value;
};

struct seninf_outmux {
	struct list_head list;
	int idx;
	enum CAM_TYPE_ENUM cam_type;
};

struct clk_fmeter_info {
	u8 fmeter_type;
	u32 fmeter_no;
};

#define DT_REMAP_MAX_CNT 4
struct seninf_vcinfo {
	struct seninf_vc vc[SENINF_VC_MAXCNT];
	int cnt;
};

#define SEQ_DT_MAX_CNT 4
struct seninf_glp_dt {
	u32 dt[SEQ_DT_MAX_CNT];
	int cnt;
};

struct seninf_dfs {
	struct device *dev;
	struct regulator *reg;
	unsigned long *freqs;
	unsigned long *volts;
	int cnt;
};

struct mtk_seninf_work {
	struct kthread_work work;
	struct kthread_delayed_work dwork;
	struct seninf_ctx *ctx;
	struct work_data_t {
		unsigned int sof;
		void *data_ptr;
		u64 sof_ts;
	} data;
};

struct seninf_struct_pair_u64 {
	u64 first;
	u64 second;
};
struct mtk_seninf_cdphy_dvfs_step {
	struct seninf_struct_pair cphy_data_rate;
	struct seninf_struct_pair dphy_data_rate;
	unsigned int csi_clk;
	struct seninf_struct_pair cdphy_voltage;
};

struct csi_reg_base {
	void __iomem *reg_csi_base[SENINF_CSI_REG_BASE_NUN];
	enum SENINF_ASYNC_ENUM seninf_async_idx;
};

#define MAX_OUTMUX_TAG_NUM 8

struct outmux_tag_cfg {
	bool enable;
	u8 filt_vc;
	u8 filt_dt;
	u8 bit_depth;
	u32 exp_hsize;
	u32 exp_vsize;
};

struct rdy_msk_grp_id_info {
	struct list_head list;
	u8 grp_id;
};

struct outmux_cfg {
	struct list_head list;
	bool is_reset_immedate;
	u8 outmux_idx;
	u8 src_mipi;
	u8 src_sen;
	u8 pix_mode;
	struct outmux_tag_cfg tag_cfg[MAX_OUTMUX_TAG_NUM];
};

struct outmux_cfg_for_camsv_stress {
	bool is_reset_immedate;
	u8 outmux_idx;
	u8 src_mipi;
	u8 src_sen;
	u8 pix_mode;
	u8 tag_id;
	struct outmux_tag_cfg tag_cfg;
};

struct mtk_cam_seninf_bit_error {
	u32 bit_err_ctrl;
	u32 bit_err_cnt;
	u64 min_bit;
	u64 max_bit;
	u32 min_cycle_msb;
	u32 min_cycle_lsb;
	u32 max_cycle_msb;
	u32 max_cycle_lsb;
	u32 seninf_clk_mhz;
	u32 bit_rate_mhz;
};

struct mtk_cam_seninf_spacer_detector {
	u32 spacer;
	u32 vc;
	u32 dt;
	u32 valid_cnt;
	u32 num_hs1;
	u32 num_hs2;
	u32 wc;
	u32 trio;
};

struct mtk_cam_seninf_rdy_msk_cfg {
	bool rdy_sw_en;
	bool rdy_cq_en;
	bool rdy_grp_en;
	u32 rdy_grp_id;
};

struct mtk_cam_seninf_set_camtg_cfg {
	struct mtk_cam_seninf_rdy_msk_cfg rdy_msk_cfg;
	u16 pad_id;
	u16 camtg;
	u16 tag_id;
};

struct mtk_cam_seninf_tsrec_manual_cfg_info {
	__u32 vc;
	__u32 dt;
	__u8 tsrec_id;
	long long ts_diff_to_first_fs;
};

struct vsync_order_cfg_info {
	struct mtk_cam_seninf_tsrec_manual_cfg_info cfg[2];
};

struct seninf_core {
	struct device *dev;
	int pm_domain_cnt;
	struct device **pm_domain_devs;
	struct clk *clk[CLK_MAXCNT];
	struct seninf_dfs dfs;
	struct list_head list;
#ifdef SENINF_DEBUG
	struct list_head list_outmux;
	struct seninf_outmux outmux[SENINF_OUTMUX_NUM];
#endif
	struct mutex mutex;
	struct mutex seninf_top_rg_mutex;
	struct mutex cammux_page_ctrl_mutex;
	struct mutex seninf_top_mux_mutex;
	void __iomem *reg_seninf_top;
#ifdef MTK_CAM_IS_VIRT_ISP
	void __iomem *reg_seninf_async;
#endif
	void __iomem *reg_seninf_cg;
	void __iomem *reg_seninf_dbg;
	void __iomem *reg_seninf_tm;
	void __iomem *reg_seninf_mon;
	void __iomem *reg_seninf_outmux[SENINF_OUTMUX_NUM];
	void __iomem *reg_seninf_outmux_inner[SENINF_OUTMUX_NUM];

	void __iomem *reg_csi_top_0;
	void __iomem *reg_csi_top_1;
	struct csi_reg_base reg_csi_base[CSI_PORT_PHYSICAL_MAX_NUM];
	void __iomem *reg_cam_main_csi_afifo;
#ifndef MTK_CAM_IS_VIRT_ISP
	void __iomem *reg_seninf_test;
	void __iomem *reg_seninf_rst;
	void __iomem *reg_seninf_root;
	void __iomem *reg_seninf_root2;
#endif
#ifdef SENTEST_DVT_SUPPORT
	void __iomem *reg_cam_main_cg;
	void __iomem *reg_cam_main_hwccf_cg;
	void __iomem *reg_cam_asg_top;
#endif
	struct regmap *pmic_map;

	//void __iomem *reg_if;
	//void __iomem *reg_ana;
	int refcnt;

	/* rdy msk related member */

	unsigned int rdy_msk_grp_id_start;
	unsigned int rdy_msk_grp_id_end;

	unsigned int rdy_msk_sec_cam_grp_id_start;
	unsigned int rdy_msk_sec_cam_grp_id_end;

	struct mutex rdy_msk_list_mutex;
	struct list_head list_rdy_msk_grp_id;
	struct rdy_msk_grp_id_info rdy_msk_grp_arr[SENINF_OUTMUX_NUM];

	/* CCU rproc ctrl */
	struct seninf_rproc_ccu_ctrl ccu_rproc_ctrl;

	/* platform properties */
	int cphy_settle_delay_dt;
	int dphy_settle_delay_dt;
	int settle_delay_ck;
	int hs_trail_parameter;
	unsigned int force_glp_en; /* force enable generic long packet */
	bool is_porting_muxvr_range;

	spinlock_t spinlock_irq;
	spinlock_t spinlock_aov;

	struct kthread_worker seninf_worker;
	struct task_struct *seninf_kworker_task;

	unsigned int data_not_enough_detection_cnt;
	unsigned int err_lane_resync_detection_cnt;
	unsigned int crc_err_detection_cnt;
	unsigned int ecc_err_double_detection_cnt;
	unsigned int ecc_err_corrected_detection_cnt;
	/* seninf_mux fifo overrun irq */
	unsigned int fifo_overrun_detection_cnt;
	/* cam_mux h/v size irq */
	unsigned int size_err_detection_cnt;
#ifdef ERR_DETECT_TEST
	/* enable csi err detect flag */
	unsigned int err_detect_test_flag;
#endif
	/* mipi error detection count */
	unsigned int detection_cnt;
	/* enable csi irq flag */
	unsigned int csi_irq_en_flag;
	/* enable vsync irq flag */
	unsigned int vsync_irq_en_flag;
	unsigned int vsync_irq_detect_csi_irq_error_flag;
	/* flags for continuous detection */
	unsigned int err_detect_init_flag;
	unsigned int err_detect_termination_flag;

	/* aov sensor use */
	int pwr_refcnt_for_aov;
	int aov_sensor_id;

	/* debug flag for vsync */
	u32 *seninf_vsync_debug_flag;

	/* debug log flag */
	u32 *seninf_dbg_log;

	/* debug flag for aov csi clk */
	enum mtk_cam_seninf_csi_clk_for_param aov_csi_clk_switch_flag;
	u32 aov_ut_debug_for_get_csi_param;
	/* abnormal deinit flag */
	u32 aov_abnormal_deinit_flag;
	u32 aov_abnormal_deinit_usr_fd_kill_flag;
	/* abnormal init flag */
	u32 aov_abnormal_init_flag;

	struct clk_fmeter_info fmeter[CLK_FMETER_MAX];

	/* dvfs vcore power */
	struct regulator *dvfsrc_vcore_power;
	struct mtk_seninf_cdphy_dvfs_step cdphy_dvfs_step[CDPHY_DVFS_STEP_MAX_NUM];

	/* add dts info for hw ccf*/
	bool hwccf_apply;

	/* for camsv stress test*/
	struct seninf_vcinfo vcinfo_stress_test;
	u32 camsv_test_mode;
	u32 camsv_test_mode_en;
	u32 outmux_id; // 1-1 mapping camsvA,B,C...)
	u32 async_id; // use free seninf async to send test pattern

	/*
	 * Protects common clock / PMIC / power-domain disable (write side)
	 * against concurrent dump register accesses (read side).
	 *
	 * runtime_suspend holds down_write() around the core->refcnt == 0
	 * teardown block.  Dump functions hold down_read() for the entire
	 * duration of their register accesses.  This guarantees that common
	 * hardware is never torn down while any dump is reading registers,
	 * even on multi-core systems where atomic dump_refcnt checks are
	 * subject to TOCTOU races.
	 */
	struct rw_semaphore dump_rwsem;

};

struct mtk_cam_sentest_watchdog {
	struct timer_list timer;
};

enum mtk_cam_sentest_set_fl_method {
	SENTEST_SET_FL_BY_FPS,
	SENTEST_SET_FL_BY_FLLC
};

struct mtk_cam_sentest_fl_param {
	bool enable;
	enum mtk_cam_sentest_set_fl_method method;
	u32 fps;
	u32 fl_lc;
	u32 fl_lc_arr[5];
};

struct mtk_cam_seninf_rdy_msk_defer_info {
	bool defer_to_tsrec_en;
	bool sw_rdy_status;
	u8 camtg;
};

struct mtk_cam_seninf_lastest_debug_info {
	struct mutex lastest_debug_info_mutex;
	u64 lastest_ts_in_ns;
	int lastest_seninf_dump_ret;
};

struct seninf_ctx {
	struct v4l2_subdev subdev;
	struct v4l2_async_notifier notifier;
	struct device *dev;
	struct v4l2_ctrl_handler ctrl_handler;
	struct media_pad pads[PAD_MAXCNT];
	struct v4l2_subdev_format fmt[PAD_MAXCNT];
	struct seninf_core *core;
	struct list_head list;

	int port;
	int portNum;
	int portA;
	int portB;
	int num_data_lanes;
	s64 mipi_pixel_rate;
	s64 buffered_pixel_rate;
	s64 customized_pixel_rate;

	unsigned int is_4d1c:1;
	unsigned int is_cphy:1;
	unsigned int is_test_model:4;
	unsigned int is_aov_test_model;
	unsigned int is_aov_real_sensor;

	/* record aov_runtime_supend enable or not*/
	bool is_aov_enable;
#ifdef SENINF_DEBUG
	unsigned int is_test_streamon:1;
#endif
#ifdef CSI_EFUSE_SET
	unsigned int m_csi_efuse;
#endif
	unsigned int is_secure:1;
	unsigned int tsrec_idx;
	unsigned int eint_idx;
	u64 SecInfo_addr;
	int seninfAsyncIdx;
	int seninfSelSensor;
	int pad2cam[PAD_MAXCNT][MAX_DEST_NUM];
	int pad_tag_id[PAD_MAXCNT][MAX_DEST_NUM];
	/* bit error rate */
	struct mtk_cam_seninf_bit_error ber;
	/* cphy lrte spacer detector */
	struct mtk_cam_seninf_spacer_detector lrte_sd;

	/* fake sensor */
	struct mtk_fake_sensor_info fake_sensor_info;

	/* remote sensor */
	struct v4l2_subdev *sensor_sd;
	int sensor_pad_idx;
	int current_sensor_id;

	/* provided by sensor */
	struct seninf_vcinfo vcinfo;
	enum mtk_sensor_usage sensor_usage;

	/* store vc info of current mode  */
	struct seninf_vcinfo cur_vcinfo;

	u16 vc_group[VC_CH_GROUP_MAX_NUM];
	int fsync_vsync_src_pad; // e.g., raw, 3A-meta(general-embedded)
	int fps_n;
	int fps_d;
	u32 csi_clk;
	u32 hblank_pct;
	u32 vblank_pct;

	/* ref vs */
	int cur_first_vs;
	int cur_last_vs;

	/* */
	u64 cfg_done_max_delay; /* in us */

	/* dfs */
	int isp_freq;

	void __iomem *reg_ana_csi_rx[CSI_PORT_MAX_NUM];
	void __iomem *reg_ana_dphy_top[CSI_PORT_MAX_NUM];
	void __iomem *reg_ana_cphy_top[CSI_PORT_MAX_NUM];
	void __iomem *reg_csirx_mac_csi[CSI_PORT_MAX_NUM];
	void __iomem *reg_csirx_mac_top[CSI_PORT_MAX_NUM];
#ifdef SENTEST_DVT_SUPPORT
	void __iomem *reg_cam_main_cg;
	void __iomem *reg_cam_main_hwccf_cg;
	void __iomem *reg_cam_asg_top;
#endif
	void __iomem *reg_if_top;
#ifdef MTK_CAM_IS_VIRT_ISP
	void __iomem *reg_if_async;
#endif
	void __iomem *reg_if_cg;
	void __iomem *reg_if_dbg;
	void __iomem *reg_if_mon;
	void __iomem *reg_if_outmux[SENINF_OUTMUX_NUM];
	void __iomem *reg_if_outmux_inner[SENINF_OUTMUX_NUM];
	void __iomem *reg_if_tg[SENINF_ASYNC_NUM];
	void __iomem *reg_csi_top_0;
	void __iomem *reg_csi_top_1;
	void __iomem *reg_cam_main_csi_afifo;
#ifndef MTK_CAM_IS_VIRT_ISP
	void __iomem *reg_if_test;
	void __iomem *reg_if_rst;
	void __iomem *reg_if_root;
	void __iomem *reg_if_root2;
#endif

	/* resources */
	struct list_head list_outmux;
	//struct seninf_mux *mux_by[VC_CH_GROUP_MAX_NUM][TYPE_MAX_NUM];
	bool outmux_force_disable_list[SENINF_OUTMUX_NUM];

	/* flags */
	unsigned int csi_streaming:1;
	unsigned int streaming:1;





	int seninf_dphy_settle_delay_dt;
	int cphy_settle_delay_dt;
	int dphy_settle_delay_dt;
	int settle_delay_ck;
	int hs_trail_parameter;
	/*sensor mode customized csi params*/
	struct mtk_csi_param csi_param;

	int open_refcnt;
	struct mutex mutex;
	struct mutex stream_mutex;

	/* csi irq */
	unsigned int data_not_enough_cnt;
	unsigned int err_lane_resync_cnt;
	unsigned int crc_err_cnt;
	unsigned int ecc_err_double_cnt;
	unsigned int ecc_err_corrected_cnt;
	/* seninf_mux fifo overrun irq */
	unsigned int fifo_overrun_cnt;
	/* cam_mux h/v size irq */
	unsigned int size_err_cnt;
	/* error flag */
	unsigned int data_not_enough_flag;
	unsigned int err_lane_resync_flag;
	unsigned int crc_err_flag;
	unsigned int ecc_err_double_flag;
	unsigned int ecc_err_corrected_flag;
	unsigned int fifo_overrun_flag;
	unsigned int size_err_flag;
	unsigned int dbg_timeout;
	unsigned int dbg_last_dump_req;
	unsigned int power_status_flag;
	/*
	 * Incremented at the start of a debug dump (before any register access),
	 * decremented at every return path. runtime_suspend defers its own
	 * suspend (returns -EBUSY) while this ctx's counter is non-zero,
	 * preserving this ctx's core->refcnt contribution and ensuring common
	 * clocks are not disabled while this ctx's dump is in progress.
	 */
	atomic_t dump_refcnt;
	unsigned int esd_status_flag;
	unsigned int set_abort_flag;

	/* for sentest use */
	bool sentest_tsrec_update_sof_cnt_en;
	bool sentest_active_frame_en;
	u32 sentest_avtive_frame_fps;
	u64 sentest_active_frame_irq_counter;
	int sentest_active_frame_measure_result;
	u64 sentest_active_frame_irq_ref_counter;
	bool sentest_adjust_isp_en;
	bool sentest_force_tsrec_vc_dt_en;
	bool sentest_seamless_ut_en;
	bool sentest_update_tsrec_info_en;
	bool sentest_spacer_measure_en;
	bool sentest_seamless_is_set_camtg_done;
	bool sentest_mipi_measure_en;
	u64 sentest_irq_counter;
	u64 sentest_seamless_irq_counter;
	u64 sentest_seamless_irq_ref;
	u32 sentest_seamless_switch_outmux_current_list_idx;
	enum SENTEST_SEAMLESS_STATUS sentest_seamless_ut_status;
	struct mtk_cam_sentest_watchdog sentest_watchdog;
	struct mtk_seamless_switch_param sentest_seamless_cfg;
	struct kthread_worker sentest_worker;
	struct task_struct *sentest_kworker_task;
	struct vsync_order_cfg_info sentest_vsync_order_info;
	struct mtk_cam_csi_checker sentest_mac_chk_result;
	struct mtk_cam_sentest_fl_param sentest_fl_param;
	struct mtk_cam_seninf_sentest_ts hs_ts_info;
	struct mtk_cam_seninf_monitor_config senmon_info;
	struct mutex sentest_hs_ts_info_mutex;

	/* seninf ctx rdy mask info */
	struct list_head list_using_rdy_msk_grp_id;
	struct mtk_cam_seninf_rdy_msk_cfg rdy_msk_config;

	/* cammux switch debug element */
	struct mtk_cam_seninf_mux_param *dbg_chmux_param;
	struct mutex dbg_chmux_mutex;
#ifdef ERR_DETECT_TEST
	unsigned int test_cnt;
#endif
	/* record pid */
	struct pid *pid;
	/* vcore_step/clk/clk_src index */
	u32 vcore_step_index;
	u32 clk_index;
	u32 clk_src_index;
	/* debug_current_status */
	u64 debug_cur_sys_time_in_ns;
	u32 debug_cur_dphy_irq;
	u32 debug_cur_cphy_irq;
	u32 debug_cur_mac_irq;
	u32 debug_cur_mac_irq_g1;
	u32 debug_cur_seninf_irq;
	u32 debug_cur_temp;
	u32 debug_cur_mac_csi2_size_chk_ctrl0;
	u32 debug_cur_mac_csi2_size_chk_ctrl1;
	u32 debug_cur_mac_csi2_size_chk_ctrl2;
	u32 debug_cur_mac_csi2_size_chk_ctrl3;
	u32 debug_cur_mac_csi2_size_chk_ctrl4;
	u32 debug_cur_mac_csi2_size_chk_ctrl5;
	u32 debug_cur_mac_csi2_size_chk_rcv0;
	u32 debug_cur_mac_csi2_size_chk_rcv1;
	u32 debug_cur_mac_csi2_size_chk_rcv2;
	u32 debug_cur_mac_csi2_size_chk_rcv3;
	u32 debug_cur_mac_csi2_size_chk_rcv4;
	u32 debug_cur_mac_csi2_size_chk_rcv5;
	u32 debug_cur_mac_csi2_size_chk_exp0;
	u32 debug_cur_mac_csi2_size_chk_exp1;
	u32 debug_cur_mac_csi2_size_chk_exp2;
	u32 debug_cur_mac_csi2_size_chk_exp3;
	u32 debug_cur_mac_csi2_size_chk_exp4;
	u32 debug_cur_mac_csi2_size_chk_exp5;
	u32 debug_cur_mac_csi2_size_chk_err0;
	u32 debug_cur_mac_csi2_size_chk_err1;
	u32 debug_cur_mac_csi2_size_chk_err2;
	u32 debug_cur_mac_csi2_size_chk_err3;
	u32 debug_cur_mac_csi2_size_chk_err4;
	u32 debug_cur_mac_csi2_size_chk_err5;
	u32 debug_cur_mac_csi2_size_irq_en0;
	u32 debug_cur_mac_csi2_size_irq_en1;
	u32 debug_cur_mac_csi2_size_irq_en2;
	u32 debug_cur_mac_csi2_size_irq_en3;
	u32 debug_cur_mac_csi2_size_irq_en4;
	u32 debug_cur_mac_csi2_size_irq_en5;
	u32 debug_cur_mac_csi2_size_irq0;
	u32 debug_cur_mac_csi2_size_irq1;
	u32 debug_cur_mac_csi2_size_irq2;
	u32 debug_cur_mac_csi2_size_irq3;
	u32 debug_cur_mac_csi2_size_irq4;
	u32 debug_cur_mac_csi2_size_irq5;

	/* sensor socket detetion */
	u32 sensor_socket_err_cnt;

	/* Vsync in*/
	struct mutex mutex_vsync_in;
	u32 vsync_in_frame_seq_no;
	struct mtk_seninf_frame_event_info vsync_in_event_info;

	/* Rdy msk for DCG+VS */
	struct mtk_cam_seninf_rdy_msk_defer_info rdy_msk_defer_info;

	/* temp for hp9 signal interference used */
	bool is_sof_delay_support;

	struct mtk_cam_seninf_lastest_debug_info lastest_debug_info;

	/* Members for POC: msk vsync outmux id notification */
	struct mtk_cam_device *cam_dev;
	int (*vsync_notify_cb)(struct mtk_cam_device *cam,
		unsigned int outmux_ids_bitmask, u64 ts_ns);
	struct mtk_camsv_device *sv_dev;
};

struct mtk_cam_seninf_irq_event_st {
	/* for linux kfifo */
	void *msg_buffer;
	unsigned int fifo_size;
	atomic_t is_fifo_overflow;
	struct kfifo msg_fifo;
};

#define USED_CAMMUX_MAX_MUM 10
#define USED_CSI_MAX_MUM 4
struct mtk_cam_seninf_vsync_info {
	unsigned int vsync_irq_st;
	unsigned int vsync_irq_st_h;
	unsigned int ctx_port[USED_CSI_MAX_MUM];
	unsigned int csi_irq_st[USED_CSI_MAX_MUM];
	unsigned int csi_packet_cnt_st[USED_CSI_MAX_MUM];
	unsigned int used_csi_port_num;
	unsigned int used_cammux_num;
	unsigned int used_cammux[USED_CAMMUX_MAX_MUM];
	unsigned int seninf_mux_irq_st[USED_CAMMUX_MAX_MUM];
	unsigned int cammux_chk_res_st[USED_CAMMUX_MAX_MUM];
	unsigned int cammux_irq_st[USED_CAMMUX_MAX_MUM];
	unsigned int cammux_tag_vc_sel_st[USED_CAMMUX_MAX_MUM];
	unsigned int cammux_tag_dt_sel_st[USED_CAMMUX_MAX_MUM];
	unsigned int cammux_ctrl_st[USED_CAMMUX_MAX_MUM];
	unsigned int cammux_chk_ctrl_st[USED_CAMMUX_MAX_MUM];
	unsigned int cammux_chk_err_res_st[USED_CAMMUX_MAX_MUM];
	unsigned int cammux_opt_st[USED_CAMMUX_MAX_MUM];
	u64 time_mono;
};

struct mtk_cam_seninf_vsync_work {
	struct kthread_work work;
	struct seninf_core *core;
	struct mtk_cam_seninf_vsync_info vsync_info;
};

enum VSYNC_DETECT_LOG_LEVEL {
	DISABLE_VSYNC_DETECT = 0,
	ENABLE_VSYNC_DETECT_PER_FRAME_INFO = 1,
	ENABLE_VSYNC_DETECT_ONLY_CSI_IRQ_STATUS_ERROR_INFO = 2,
};

enum seninf_tag_grp_order_type {
	TAG_GRP_FIRST = 0,
	TAG_GRP_MIDDLE,
	TAG_GRP_LAST,
	TAG_GRP_NONE,
};

struct mtk_cam_seninf_tag_info {
	enum seninf_tag_grp_order_type tag_grp_order;
	bool is_grp_first;
	bool is_grp_last;
	u8 fs_order;
};

enum SENINF_SENTEST_DVT_TESTCASE_ID {
	/* CSI RG setting */
	DVT_REAL_SENSOR_CRC_TEST = 0,
	DVT_DISABLE_EMBEDDED_DATA_TEST,
	DVT_CG_MAC_TEST,
	DVT_CG_SENINF_TEST,
	DVT_CG_ASYNC_TEST,
	DVT_ASYNC_FIFO_BIST_TEST,
	DVT_SAT,
	DVT_CSI_REG_CSE_NUM,

	/* control flow change */
	DVT_PERFORMANCE_DVFS = DVT_CSI_REG_CSE_NUM,
	DVT_TEST_CASE_NUM,
};

#endif
