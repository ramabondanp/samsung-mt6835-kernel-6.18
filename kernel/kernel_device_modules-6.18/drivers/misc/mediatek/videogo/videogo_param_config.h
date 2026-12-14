/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#ifndef VIDEOGO_PARAM_CONFIG_H
#define VIDEOGO_PARAM_CONFIG_H

#include <linux/module.h>
static bool mtk_vgo_debug;
module_param(mtk_vgo_debug, bool, 0644);

// VCodec Performance Scenario
static bool mtk_vgo_sc_vcodec_perf = true;
module_param(mtk_vgo_sc_vcodec_perf, bool, 0644);

static bool mtk_vgo_venc_task_turbo = true;
module_param(mtk_vgo_venc_task_turbo, bool, 0644);

static bool mtk_vgo_vdec_task_turbo = true;
module_param(mtk_vgo_vdec_task_turbo, bool, 0644);

// Transcoding Scenario
static bool mtk_vgo_sc_trans = true;
module_param(mtk_vgo_sc_trans, bool, 0644);

static bool mtk_vgo_uclamp_min_ta = true;
module_param(mtk_vgo_uclamp_min_ta, bool, 0644);

static unsigned int mtk_vgo_uclamp_min_ta_val = 100;
module_param(mtk_vgo_uclamp_min_ta_val, uint, 0644);

static bool mtk_vgo_gpu_freq_min = true;
module_param(mtk_vgo_gpu_freq_min, bool, 0644);

static unsigned int mtk_vgo_gpu_freq_min_opp = 7;
module_param(mtk_vgo_gpu_freq_min_opp, uint, 0644);

static bool mtk_vgo_ct_to_vip = true;
module_param(mtk_vgo_ct_to_vip, bool, 0644);

static bool mtk_vgo_reset_to_boost = true;
module_param(mtk_vgo_reset_to_boost, bool, 0644);

// VP low power
static bool mtk_vgo_sc_vp_lp = true;
module_param(mtk_vgo_sc_vp_lp, bool, 0644);

static bool mtk_vgo_margin_ctrl = true;
module_param(mtk_vgo_margin_ctrl, bool, 0644);

static int mtk_vgo_margin_ctrl_val[3];
static int num_margin_ctrl = ARRAY_SIZE(mtk_vgo_margin_ctrl_val);
module_param_array(mtk_vgo_margin_ctrl_val, int, &num_margin_ctrl, 0644);

static bool mtk_vgo_runnable_boost_disable = true;
module_param(mtk_vgo_runnable_boost_disable, bool, 0644);

static bool mtk_vgo_util_est_boost_disable = true;
module_param(mtk_vgo_util_est_boost_disable, bool, 0644);

static bool mtk_vgo_rt_non_idle_preempt = true;
module_param(mtk_vgo_rt_non_idle_preempt, bool, 0644);

static bool mtk_vgo_cpu_pf_ctrl = true;
module_param(mtk_vgo_cpu_pf_ctrl, bool, 0644);

static unsigned int mtk_vgo_cpu_pf_ctrl_version;
module_param(mtk_vgo_cpu_pf_ctrl_version, uint, 0644);

static unsigned int mtk_vgo_cpu_pf_0_max = 1500000;
module_param(mtk_vgo_cpu_pf_0_max, uint, 0644);

static unsigned int mtk_vgo_cpu_pf_0_min = 1000000;
module_param(mtk_vgo_cpu_pf_0_min, uint, 0644);

static bool mtk_vgo_slc_wce_disable = true;
module_param(mtk_vgo_slc_wce_disable, bool, 0644);

static bool mtk_vgo_eas_mode = true;
module_param(mtk_vgo_eas_mode, bool, 0644);
// LOOM for VP low power
static bool mtk_vgo_sc_vp_lp_loom = true;
module_param(mtk_vgo_sc_vp_lp_loom, bool, 0644);

static bool mtk_vgo_cpucore_min_cluster_0 = true;
module_param(mtk_vgo_cpucore_min_cluster_0, bool, 0644);

static unsigned int mtk_vgo_cpucore_min_cluster_0_val;
module_param(mtk_vgo_cpucore_min_cluster_0_val, uint, 0644);

static bool mtk_vgo_cpu_busy_thres_0 = true;
module_param(mtk_vgo_cpu_busy_thres_0, bool, 0644);

static unsigned int mtk_vgo_cpu_busy_thres_0_val = 62;
module_param(mtk_vgo_cpu_busy_thres_0_val, uint, 0644);

static bool mtk_vgo_cpu_btask_up_thres_0 = true;
module_param(mtk_vgo_cpu_btask_up_thres_0, bool, 0644);

static unsigned int mtk_vgo_cpu_btask_up_thres_0_val = 50;
module_param(mtk_vgo_cpu_btask_up_thres_0_val, uint, 0644);

static bool mtk_vgo_cpu_usage_thres_0 = true;
module_param(mtk_vgo_cpu_usage_thres_0, bool, 0644);

static unsigned int mtk_vgo_cpu_usage_thres_0_val = 200;
module_param(mtk_vgo_cpu_usage_thres_0_val, uint, 0644);

static bool mtk_vgo_core_ctl_rt_nr_task_thres_0 = true;
module_param(mtk_vgo_core_ctl_rt_nr_task_thres_0, bool, 0644);

static unsigned int mtk_vgo_core_ctl_rt_nr_task_thres_0_val = 4;
module_param(mtk_vgo_core_ctl_rt_nr_task_thres_0_val, uint, 0644);

static bool mtk_vgo_offline_throttle_ms_cluster_0 = true;
module_param(mtk_vgo_offline_throttle_ms_cluster_0, bool, 0644);

static unsigned int mtk_vgo_offline_throttle_ms_cluster_0_val = 10;
module_param(mtk_vgo_offline_throttle_ms_cluster_0_val, uint, 0644);

// Thumbnail
static bool mtk_vgo_sc_thumb = true;
module_param(mtk_vgo_sc_thumb, bool, 0644);

static bool mtk_vgo_uclamp_min_fg = true;
module_param(mtk_vgo_uclamp_min_fg, bool, 0644);

static unsigned int mtk_vgo_uclamp_min_fg_val = 100;
module_param(mtk_vgo_uclamp_min_fg_val, uint, 0644);

static bool mtk_vgo_thumb_cpu_freq_min = true;
module_param(mtk_vgo_thumb_cpu_freq_min, bool, 0644);

static unsigned int mtk_vgo_thumb_cpu_freq_min_val[3] = {2000, 2000, 2000};
static unsigned int num_thumb_cpu_freq = ARRAY_SIZE(mtk_vgo_thumb_cpu_freq_min_val);
module_param_array(mtk_vgo_thumb_cpu_freq_min_val, uint, &num_thumb_cpu_freq, 0644);

static bool mtk_vgo_heif_lib_cpu_freq_min = true;
module_param(mtk_vgo_heif_lib_cpu_freq_min, bool, 0644);

static unsigned int mtk_vgo_heif_lib_cpu_freq_min_val[3] = {2000, 2000, 2000};
static unsigned int num_heif_lib_cpu_freq = ARRAY_SIZE(mtk_vgo_heif_lib_cpu_freq_min_val);
module_param_array(mtk_vgo_heif_lib_cpu_freq_min_val, uint, &num_heif_lib_cpu_freq, 0644);

static bool mtk_vgo_heif_crabby_cpu_freq_min = true;
module_param(mtk_vgo_heif_crabby_cpu_freq_min, bool, 0644);

static unsigned int mtk_vgo_heif_crabby_cpu_freq_min_val[3] = {2000, 2000, 2000};
static unsigned int num_heif_crabby_cpu_freq = ARRAY_SIZE(mtk_vgo_heif_crabby_cpu_freq_min_val);
module_param_array(mtk_vgo_heif_crabby_cpu_freq_min_val, uint, &num_heif_crabby_cpu_freq, 0644);

// Instance device open
static bool mtk_vgo_runnable_boost_enable;
module_param(mtk_vgo_runnable_boost_enable, bool, 0644);

static bool mtk_vgo_cgroup_colocate = true;
module_param(mtk_vgo_cgroup_colocate, bool, 0644);

// Low Latency
static bool mtk_vgo_sc_low_latency_dec = true;
module_param(mtk_vgo_sc_low_latency_dec, bool, 0644);
#endif // VIDEOGO_PARAM_CONFIG_H
