// SPDX-License-Identifier: GPL-2.0
// Copyright (c) 2019 MediaTek Inc.

#include "mtk_csi_phy_3_0/mtk_cam-seninf-tsrec.h"
#include "mtk_cam-seninf-sentest-ioctrl.h"
#include "mtk_cam-seninf-sentest-ctrl.h"
#include "mtk_cam-seninf_control-66.h"
#include "mtk_cam-seninf-tsrec.h"
#include "mtk_cam-seninf-hw.h"
#include "imgsensor-user.h"

/******************************************************************************/
// seninf sentest call back ioctrl --- function
/******************************************************************************/

struct seninf_sentest_ioctl {
	enum seninf_sentest_ctrl_id ctrl_id;
	int (*func)(struct seninf_ctx *ctx, void *arg);
};

int s_sentest_max_isp_clk_clk_en_for_set_ctrl(struct seninf_ctx *ctx, u32 en)
{
	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		return -EINVAL;
	}

	ctx->sentest_adjust_isp_en = en;

	dev_info(ctx->dev, "[%s] en: %d, sentest_adjust_isp_en is %d\n",
				__func__, en, ctx->sentest_adjust_isp_en);

	return 0;
}

static int s_sentest_max_isp_clk_en(struct seninf_ctx *ctx, void *arg)
{
	int *en = kmalloc(sizeof(int), GFP_KERNEL);

	if (unlikely(en == NULL)) {
		pr_info("[%s][ERROR] en is NULL\n", __func__);
		return -EINVAL;
	}

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		kfree(en);
		return -EINVAL;
	}

	if (ctx->streaming){
		dev_info(ctx->dev,
				"[ERROR][%s] set max_clk_en failed, due to streaming is %d\n",
				__func__, ctx->streaming);
		kfree(en);
		return -EINVAL;
	}

	if (copy_from_user(en, arg, sizeof(int))) {
		pr_info("[%s][ERROR] copy_from_user return failed\n", __func__);
		kfree(en);
		return -EFAULT;
	}

	ctx->sentest_adjust_isp_en = *en;

	dev_info(ctx->dev, "[%s] en: %d, sentest_adjust_isp_en is %d\n",
				__func__, *en, ctx->sentest_adjust_isp_en);

	kfree(en);
	return 0;
}

static int s_sentest_mipi_measure_en(struct seninf_ctx *ctx, void *arg)
{
	int *en = kmalloc(sizeof(int), GFP_KERNEL);

	if (unlikely(en == NULL)) {
		pr_info("[%s][ERROR] en is NULL\n", __func__);
		return -EINVAL;
	}

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		kfree(en);
		return -EINVAL;
	}

	if (ctx->streaming){
		dev_info(ctx->dev,
				"[ERROR][%s] set mipi_measure_en failed, due to streaming is %d\n",
				__func__, ctx->streaming);
		kfree(en);
		return -EINVAL;
	}

	if (copy_from_user(en, arg, sizeof(int))) {
		pr_info("[%s][ERROR] copy_from_user return failed\n", __func__);
		kfree(en);
		return -EFAULT;
	}

	ctx->sentest_mipi_measure_en = *en;

	dev_info(ctx->dev, "[%s] en: %d, sentest_mipi_measure_en is %d\n",
				__func__, *en, ctx->sentest_mipi_measure_en);

	kfree(en);
	return 0;
}

static inline int g_sentest_debug_result(struct seninf_ctx *ctx, void *arg)
{
	return seninf_sentest_get_debug_reg_result(ctx, arg);
}

static int s_sentest_seamless_ut_en(struct seninf_ctx *ctx, void *arg)
{
	int *en = kmalloc(sizeof(int), GFP_KERNEL);

	if (unlikely(en == NULL)) {
		pr_info("[%s][ERROR] en is NULL\n", __func__);
		return -EINVAL;
	}

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		kfree(en);
		return -EINVAL;
	}

	if (copy_from_user(en, arg, sizeof(int))) {
		pr_info("[%s][ERROR] copy_from_user return failed\n", __func__);
		kfree(en);
		return -EFAULT;
	}

	if (*en) {
		ctx->sentest_seamless_ut_status = SENTEST_SEAMLESS_IS_DOING;
		seninf_sentest_set_csi_chk_ctrl(ctx);
	} else
		ctx->sentest_seamless_ut_status = SENTEST_SEAMLESS_IS_IDLE;

	ctx->sentest_seamless_ut_en = *en;
	ctx->sentest_seamless_irq_ref = ctx->sentest_seamless_irq_counter;

	dev_info(ctx->dev, "[%s] en: %d, sentest_seamless_ut_en is %d\n",
				__func__, *en, ctx->sentest_seamless_ut_en);

	kfree(en);
	return 0;
}

static int s_sentest_seamless_ut_cfg(struct seninf_ctx *ctx, void *arg)
{
	struct mtk_seamless_switch_param *config =
						kmalloc(sizeof(struct mtk_seamless_switch_param),
								GFP_KERNEL);

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		goto SENTEST_SEAMLESS_UT_CFG_ERR_EXIT;
	}

	memset(&ctx->sentest_seamless_cfg, 0, sizeof(struct mtk_seamless_switch_param));

	if (unlikely(config == NULL)) {
		pr_info("[%s][ERROR] config is NULL\n", __func__);
		goto SENTEST_SEAMLESS_UT_CFG_ERR_EXIT;
	}

	if (copy_from_user(config, arg, sizeof(struct mtk_seamless_switch_param))) {
		pr_info("[%s][ERROR] copy_from_user return failed\n", __func__);
		goto SENTEST_SEAMLESS_UT_CFG_ERR_EXIT;
	}

	memcpy(&ctx->sentest_seamless_cfg, config, sizeof(struct mtk_seamless_switch_param));

	kfree(config);
	return 0;

SENTEST_SEAMLESS_UT_CFG_ERR_EXIT:
	kfree(config);
	return -EFAULT;
}

static int g_sentest_seamless_current_status(struct seninf_ctx *ctx, void *arg)
{
	static enum SENTEST_SEAMLESS_STATUS current_status;

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		return -EINVAL;
	}

	if (copy_to_user(arg, &ctx->sentest_seamless_ut_status, sizeof(enum SENTEST_SEAMLESS_STATUS))) {
		pr_info("[%s][ERROR] copy_to_user return failed\n", __func__);
		return -EFAULT;
	}

	if (current_status != ctx->sentest_seamless_ut_status)
		dev_info(ctx->dev, "[%s] sentest_seamless_ut_status: %d\n",
				__func__, ctx->sentest_seamless_ut_status);

	current_status = ctx->sentest_seamless_ut_status;

	return 0;
}

static int g_sentest_mac_spacer_measure_result(struct seninf_ctx *ctx, void *arg)
{
	struct mtk_cam_seninf_spacer_result result;

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		return -EINVAL;
	}

	if (unlikely(arg == NULL)) {
		pr_info("[%s][ERROR] arg is NULL\n", __func__);
		return -EINVAL;
	}

	if (g_seninf_ops->_get_mac_spacer_result(ctx, &result)) {
		dev_info(ctx->dev, "[%s] _set_mac_spacer_config return failed\n", __func__);
		return -EINVAL;
	}

	if (copy_to_user(arg, &result, sizeof(struct mtk_cam_seninf_spacer_result))) {
		dev_info(ctx->dev, "[%s][ERROR] copy_to_user return failed\n", __func__);
		return -EFAULT;
	}

	return 0;
}

static int g_sentest_sensor_meter_info(struct seninf_ctx *ctx, void *arg)
{
	struct mtk_cam_seninf_meter_info info;


	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		return -EINVAL;
	}

	if (copy_from_user(&info, arg, sizeof(struct mtk_cam_seninf_meter_info))) {
		pr_info("[%s][ERROR] copy_to_user return failed\n", __func__);
		return -EFAULT;
	}

	if (seninf_sentest_get_csi_mipi_measure_result(ctx, &info)) {
		pr_info("[%s][ERROR] copy_to_user return failed\n", __func__);
		return -EFAULT;
	}

	if (copy_to_user(arg, &info, sizeof(struct mtk_cam_seninf_meter_info))) {
		pr_info("[%s][ERROR] copy_to_user return failed\n", __func__);
		return -EFAULT;
	}
	return 0;
}

static int s_sentest_tsrec_vc_dt_manual_config(struct seninf_ctx *ctx, void *arg)
{
	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		return -EINVAL;
	}

	if (copy_from_user(&ctx->sentest_vsync_order_info, arg,
		sizeof(struct vsync_order_cfg_info))) {
		pr_info("[%s][ERROR] copy_to_user return failed\n", __func__);
		return -EFAULT;
	}
	ctx->sentest_force_tsrec_vc_dt_en = true;
	pr_info("[%s]sentest_force_tsrec_vc_dt_en %d\n",
		__func__, ctx->sentest_force_tsrec_vc_dt_en);

	return 0;
}

static int s_sentest_active_frame_measure_en(struct seninf_ctx *ctx, void *arg)
{
	struct mtk_cam_seninf_sentest_active_info info;

	if (unlikely(arg == NULL)) {
		pr_info("[%s][ERROR] arg is NULL\n", __func__);
		return -EINVAL;
	}

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		return -EINVAL;
	}

	if (copy_from_user(&info, arg, sizeof(struct mtk_cam_seninf_sentest_active_info))) {
		pr_info("[%s][ERROR] copy_from_user return failed\n", __func__);
		return -EFAULT;
	}

	ctx->sentest_active_frame_en = info.enable;
	ctx->sentest_avtive_frame_fps = info.fps;
	ctx->sentest_active_frame_irq_ref_counter = ctx->sentest_active_frame_irq_counter;

	pr_info("[%s]sentest_active_frame_en %d fps %d\n",
		__func__,
		ctx->sentest_active_frame_en,
		ctx->sentest_avtive_frame_fps);
	return 0;
}

static int s_sentest_mac_spacer_measure_en(struct seninf_ctx *ctx, void *arg)
{
	struct mtk_cam_seninf_spacer_cfg cfg;

	if (unlikely(arg == NULL)) {
		pr_info("[%s][ERROR] arg is NULL\n", __func__);
		goto SENTEST_S_SPACER_CFG_ERROR_EXIT;
	}

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		goto SENTEST_S_SPACER_CFG_ERROR_EXIT;
	}

	if (copy_from_user(&cfg, arg, sizeof(struct mtk_cam_seninf_spacer_cfg))) {
		pr_info("[%s][ERROR] copy_from_user return failed\n", __func__);
		goto SENTEST_S_SPACER_CFG_ERROR_EXIT;
	}

	pr_info("[%s]sentest_spacer_measure_en:%d mode:%d, target_line %u\n",
		__func__,
		cfg.measure_en,
		cfg.mode,
		cfg.measure_line);

	return g_seninf_ops->_set_mac_spacer_config(ctx, &cfg);

SENTEST_S_SPACER_CFG_ERROR_EXIT:
	return -EFAULT;
}

static int s_sentest_sensor_monitor_config(struct seninf_ctx *ctx, void *arg)
{
	int ret = 0;

	if (unlikely(arg == NULL)) {
		pr_info("[%s][ERROR] arg is NULL\n", __func__);
		goto SENTEST_S_SENSOR_MON_CFG_ERROR_EXIT;
	}

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		goto SENTEST_S_SENSOR_MON_CFG_ERROR_EXIT;
	}

	if (copy_from_user(&ctx->senmon_info, arg, sizeof(struct mtk_cam_seninf_monitor_config))) {
		pr_info("[%s][ERROR] copy_from_user return failed\n", __func__);
		goto SENTEST_S_SENSOR_MON_CFG_ERROR_EXIT;
	}

	if (ctx->senmon_info.measure_line_cnt > MAX_SENSOR_MONITOR_PROBE_NUM) {
		pr_info("[%s][ERROR] measure_line_cnt %u is invalid\n",
			__func__, ctx->senmon_info.measure_line_cnt);
		goto SENTEST_S_SENSOR_MON_CFG_ERROR_EXIT;
	}

	pr_info("[%s]senosr_monitor_en:%d measure_start_line %u measure_cnt %u\n",
		__func__,
		ctx->senmon_info.enable,
		ctx->senmon_info.start_line,
		ctx->senmon_info.measure_line_cnt);

	if (ctx->streaming)
		ret |= seninf_sentest_senmon_config(ctx);

	return ret;

SENTEST_S_SENSOR_MON_CFG_ERROR_EXIT:
	return -EFAULT;
}

static int s_sentest_vsync_notify_to_imgsensor_en(struct seninf_ctx *ctx, void *arg)
{
	int *en = kmalloc(sizeof(int), GFP_KERNEL);

	if (unlikely(en == NULL)) {
		pr_info("[%s][ERROR] en is NULL\n", __func__);
		return -EINVAL;
	}

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		kfree(en);
		return -EINVAL;
	}

	if (copy_from_user(en, arg, sizeof(int))) {
		pr_info("[%s][ERROR] copy_from_user return failed\n", __func__);
		kfree(en);
		return -EFAULT;
	}

	ctx->sentest_tsrec_update_sof_cnt_en = *en;

	dev_info(ctx->dev, "[%s] en: %d, sentest_tsrec_update_sof_cnt_en is %d\n",
				__func__, *en, ctx->sentest_tsrec_update_sof_cnt_en);

	kfree(en);
	return 0;
}

static int s_sentest_set_frame_length(struct seninf_ctx *ctx, void *arg)
{
	if (unlikely(arg == NULL)) {
		pr_info("[%s][ERROR] arg is NULL\n", __func__);
		return -EINVAL;
	}

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		return -EINVAL;
	}

	if (copy_from_user(&ctx->sentest_fl_param, arg,
		sizeof(struct mtk_cam_sentest_fl_param))) {
		pr_info("[%s][ERROR] copy_to_user return failed\n", __func__);
		return -EFAULT;
	}

	ctx->sentest_active_frame_irq_ref_counter = ctx->sentest_active_frame_irq_counter;

	pr_info("[%s]sentest set fl en=(%d), method=(%d), fps=(%d) fl=(%d), fl_arr=(%d,%d,%d,%d,%d)\n",
		__func__,
		ctx->sentest_fl_param.enable,
		ctx->sentest_fl_param.method,
		ctx->sentest_fl_param.fps,
		ctx->sentest_fl_param.fl_lc,
		ctx->sentest_fl_param.fl_lc_arr[0],
		ctx->sentest_fl_param.fl_lc_arr[1],
		ctx->sentest_fl_param.fl_lc_arr[2],
		ctx->sentest_fl_param.fl_lc_arr[3],
		ctx->sentest_fl_param.fl_lc_arr[4]
	);
	return 0;
}

static int g_sentest_seamless_last_frame_info(struct seninf_ctx *ctx, void *arg)
{

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		return -EINVAL;
	}

	if (copy_to_user(arg, &ctx->sentest_mac_chk_result, sizeof(struct mtk_cam_csi_checker))) {
		pr_info("[%s][ERROR] copy_to_user return failed\n", __func__);
		return -EFAULT;
	}

	return 0;
}

static int s_sentest_set_dvt_list(struct seninf_ctx *ctx, void *arg)
{
	int ret = 0;
	enum SENINF_SENTEST_DVT_TESTCASE_ID *dvt_test_case =
		kmalloc(sizeof(enum SENINF_SENTEST_DVT_TESTCASE_ID), GFP_KERNEL);

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		kfree(dvt_test_case);
		return -EINVAL;
	}

	if (copy_from_user(dvt_test_case, arg, sizeof(enum SENINF_SENTEST_DVT_TESTCASE_ID))) {
		pr_info("[%s][ERROR] copy_from_user return failed\n", __func__);
		kfree(dvt_test_case);
		return -EFAULT;
	}

	pr_info("[%s][INFO] dvt_test_case = %d\n", __func__, *dvt_test_case);

#ifndef SENTEST_DVT_SUPPORT
	pr_info("[%s][INFO] SENTEST_DVT_SUPPORT is not defined\n", __func__);
	kfree(dvt_test_case);
	ret = -EINVAL;
#else
	ret = seninf_sentest_dvt_set_reg(ctx, dvt_test_case);
	if(ret) {
		pr_info("[%s][ERROR] seninf_sentest_dvt_set_reg return failed ret = %d\n", __func__, ret);
		kfree(dvt_test_case);
		return ret;
	}
	kfree(dvt_test_case);
#endif
	return ret;
}

static int g_sentest_tsrec_high_resolution_ts(struct seninf_ctx *ctx, void *arg)
{
	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		return -EINVAL;
	}

	if (unlikely(arg == NULL)) {
		pr_info("[%s][ERROR] arg is NULL\n", __func__);
		return -EINVAL;
	}

	/*prevent sentest stuck due to no ts is updated */
	if (ctx->sentest_update_tsrec_info_en == 0)
		ctx->sentest_update_tsrec_info_en = true;

	mutex_lock(&ctx->sentest_hs_ts_info_mutex);

	if (copy_to_user(arg,
			&ctx->hs_ts_info,
			sizeof(struct mtk_cam_seninf_sentest_ts))) {
		pr_info("[%s][ERROR] copy_to_user return failed\n", __func__);
		mutex_unlock(&ctx->sentest_hs_ts_info_mutex);
		return -EFAULT;
	}

	mutex_unlock(&ctx->sentest_hs_ts_info_mutex);
	return 0;
}

static int g_sentest_sensor_monitor_result(struct seninf_ctx *ctx, void *arg)
{
	struct mtk_cam_seninf_monitor_result result;

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		return -EINVAL;
	}

	if (unlikely(arg == NULL)) {
		pr_info("[%s][ERROR] arg is NULL\n", __func__);
		return -EINVAL;
	}

	memset(&result, 0, sizeof(struct mtk_cam_seninf_monitor_result));

	if (g_seninf_ops->_get_sensor_monitor_result(ctx, &result)) {
		dev_info(ctx->dev, "[%s] _set_mac_spacer_config return failed\n", __func__);
		return -EINVAL;
	}

	if (copy_to_user(arg, &result, sizeof(struct mtk_cam_seninf_monitor_result))) {
		dev_info(ctx->dev, "[%s][ERROR] copy_to_user return failed\n", __func__);
		return -EFAULT;
	}

	return 0;
}


static const struct seninf_sentest_ioctl
	sentest_ioctl_table[SENINF_SENTEST_S_CTRL_ID_MAX] = {
	{SENINF_SENTEST_S_MAX_ISP_EN, s_sentest_max_isp_clk_en},
	{SENINF_SENTEST_S_SINGLE_STREAM_RAW, s_sentest_mipi_measure_en},
	{SENINF_SENTEST_S_SEAMLESS_UT_EN, s_sentest_seamless_ut_en},
	{SENINF_SENTEST_S_SEAMLESS_UT_CONFIG, s_sentest_seamless_ut_cfg},
	{SENINF_SENTEST_S_TSREC_VC_DT_MANUAL_CONFIG, s_sentest_tsrec_vc_dt_manual_config},
	{SENINF_SENTEST_S_ACTIVE_FRAME_MEASURE_EN, s_sentest_active_frame_measure_en},
	{SENINF_SENTEST_S_VSYNC_NOTIFY_TO_IMGSENSOR_EN, s_sentest_vsync_notify_to_imgsensor_en},
	{SENINF_SENTEST_S_FRAME_LENGTH, s_sentest_set_frame_length},
	{SENINF_SENTEST_S_MAC_SPACER_MEASURE_EN, s_sentest_mac_spacer_measure_en},
	{SENINF_SENTEST_S_SENSOR_MONITOR_CONFIG, s_sentest_sensor_monitor_config},
	{SENINF_SENTEST_S_DVT_LIST, s_sentest_set_dvt_list},

	{SENINF_SENTEST_G_DEBUG_RESULT, g_sentest_debug_result},
	{SENINF_SENTEST_G_SEAMLESS_STATUS, g_sentest_seamless_current_status},
	{SENINF_SENTEST_G_SENSOR_METER_INFO_BY_LINE, g_sentest_sensor_meter_info},
	{SENINF_SENTEST_G_SEAMLESS_LAST_FRAME_INFO, g_sentest_seamless_last_frame_info},
	{SENINF_SENTEST_G_TSREC_HIGH_RESOLUTION_TS, g_sentest_tsrec_high_resolution_ts},
	{SENINF_SENTEST_G_MAC_SPACER_MEASURE, g_sentest_mac_spacer_measure_result},
	{SENINF_SENTEST_G_SENSOR_MONITOR_RESULT, g_sentest_sensor_monitor_result},
};

int seninf_sentest_ioctl_entry(struct seninf_ctx *ctx, void *arg)
{
	int i;
	struct mtk_seninf_sentest_ctrl *ctrl_info = (struct mtk_seninf_sentest_ctrl *)arg;

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		return -EINVAL;
	}

	if (unlikely(ctrl_info == NULL)) {
		pr_info("[%s][ERROR] ctrl_info is NULL\n", __func__);
		return -EINVAL;
	}

	for (i = SENINF_SENTEST_G_CTRL_ID_MIN; i < SENINF_SENTEST_S_CTRL_ID_MAX; i ++) {
		if (ctrl_info->ctrl_id == sentest_ioctl_table[i].ctrl_id)
			return sentest_ioctl_table[i].func(ctx, ctrl_info->param_ptr);
	}

	pr_info("[ERROR][%s] ctrl_id %d not found\n", __func__, ctrl_info->ctrl_id);
	return -EINVAL;
}
