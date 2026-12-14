// SPDX-License-Identifier: GPL-2.0
// Copyright (c) 2019 MediaTek Inc.

#include "adaptor-sentest-ioctrl.h"
#include "adaptor-sentest-ctrl.h"

/******************************************************************************/
// adaptor sentest call back ioctrl --- function
/******************************************************************************/
struct adaptor_sentest_ioctl {
	enum sentest_ctrl_id ctrl_id;
	int (*func)(struct adaptor_ctx *ctx, void *arg);
};

static int sentest_g_sensor_profile(struct adaptor_ctx *ctx, void *user_buf)
{
	struct subdrv_ctx *subctx;
	struct mtk_sensor_profile sensor_profile;
	struct mtk_cam_sentest_cfg_info *sentest_cfg_info;

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		return -EINVAL;
	}

	subctx = &ctx->subctx;
	if (unlikely(subctx == NULL)) {
		pr_info("[%s][ERROR] subctx is NULL\n", __func__);
		return -EINVAL;
	}

	sentest_cfg_info = &ctx->sentest_cfg_info;
	if (unlikely(sentest_cfg_info == NULL)) {
		pr_info("[%s][ERROR] sentest_cfg_info is NULL\n", __func__);
		return -EINVAL;
	}

	if (!sentest_cfg_info->power_on_profile_en) {
		dev_info(ctx->dev, "[%s] power_on_profile_en is %d, set\n",
				__func__, sentest_cfg_info->power_on_profile_en);

		return -EFAULT;
	}

	if (!ctx->is_streaming) {
		dev_info(ctx->dev,
			"[%s][ERR] ctx->is_streaming %d, cleaer the result to 0\n",
			__func__, ctx->is_streaming);
		return -EFAULT;
	}

	memset(&sensor_profile, 0, sizeof(struct mtk_sensor_profile));

	sensor_profile.i2c_init_period    = subctx->sensor_pw_on_profile.i2c_init_period;
	sensor_profile.i2c_init_table_len = subctx->sensor_pw_on_profile.i2c_init_table_len;
	sensor_profile.i2c_cfg_period     = subctx->sensor_pw_on_profile.i2c_cfg_period;
	sensor_profile.i2c_cfg_table_len  = subctx->sensor_pw_on_profile.i2c_cfg_table_len;
	sensor_profile.hw_power_on_period = subctx->sensor_pw_on_profile.hw_power_on_period;

	if (copy_to_user(user_buf, &sensor_profile, sizeof(struct mtk_sensor_profile))) {
		dev_info(ctx->dev,
			"[%s][ERR] copy_to_user return failed\n", __func__);
		return -EFAULT;
	}

	dev_info(ctx->dev, "sensor_profile copy_to_user is done\n");
	return 0;
}

static int sentest_g_conceptual_info(struct adaptor_ctx *ctx, void *user_arg)
{
	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		return -EINVAL;
	}

	if (copy_to_user(user_arg, &ctx->is_conceptual_mipi, sizeof(unsigned int))) {
		dev_info(ctx->dev,
			"[%s][ERR] copy_to_user return failed\n", __func__);
		return -EFAULT;
	}

	dev_info(ctx->dev, "[%s] is done\n", __func__);
	return 0;
}

static int sentest_g_tsrec_info(struct adaptor_ctx *ctx, void *arg)
{
	return sentest_get_current_tsrec_info(ctx,
				(struct mtk_cam_seninf_sentest_ts *)arg);
}

static int sentest_g_mode_setting(struct adaptor_ctx *ctx, void *arg)
{
	struct mtk_sentest_sensor_setting_info result;

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		return -EFAULT;
	}

	if (unlikely(arg == NULL)) {
		pr_info("[%s][ERROR] arg is NULL\n", __func__);
		return -EFAULT;
	}

	if (copy_from_user(&result, arg, sizeof(struct mtk_sentest_sensor_setting_info))) {
		pr_info("[%s][ERROR] copy_from_user return failed\n", __func__);
		return -EFAULT;
	}

	if (sentest_get_sensor_setting_info(ctx, &result)) {
		pr_info("[%s][ERROR] sentest_get_sensor_setting_info return failed\n", __func__);
		return -EFAULT;
	}

	if (copy_to_user(arg, &result, sizeof(struct mtk_sentest_sensor_setting_info))) {
		pr_info("[%s][ERROR] copy_to_user return failed\n", __func__);
		return -EFAULT;
	}

	return 0;
}

static int sentest_g_fl_info_by_scenario(struct adaptor_ctx *ctx, void *arg)
{
	struct mtk_fl_info_by_scenario info;

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		return -EINVAL;
	}

	if (unlikely(arg == NULL)) {
		pr_info("[%s][ERROR] arg is NULL\n", __func__);
		return -EFAULT;
	}

	if (copy_from_user(&info, arg, sizeof(struct mtk_fl_info_by_scenario))) {
		pr_info("[%s][ERROR] copy_from_user return failed\n", __func__);
		return -EFAULT;
	}

	if (info.scenario_id >= ctx->mode_cnt) {
		pr_info(
			"[%s][ERROR] scenario_id (%u) out of range (max (%u))\n",
			__func__, info.scenario_id, ctx->mode_cnt - 1
		);
		return -EINVAL;
	}

	info.min = ctx->subctx.s_ctx.mode[info.scenario_id].framelength;
	info.max = ctx->subctx.s_ctx.frame_length_max_without_lshift
				? ctx->subctx.s_ctx.frame_length_max_without_lshift
				: ctx->subctx.s_ctx.frame_length_max;
	info.step = ctx->subctx.s_ctx.mode[info.scenario_id].framelength_step;

	if (copy_to_user(arg, &info, sizeof(struct mtk_fl_info_by_scenario))){
		dev_info(ctx->dev,
			"[%s][ERR] copy_to_user return failed\n", __func__);
		return -EFAULT;
	}

	dev_info(ctx->dev, "[%s] is done\n", __func__);
	return 0;
}

static int sentest_g_lut_info_by_scenario(struct adaptor_ctx *ctx, void *arg)
{
	struct mtk_lut_info_by_scenario info;
	struct mode_lut_static_info *mode_lut_s_info;
	__u32 frame_length_step_in_lut[IMGSENSOR_LUT_MAXCNT];

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		return -EINVAL;
	}

	if (unlikely(arg == NULL)) {
		pr_info("[%s][ERROR] arg is NULL\n", __func__);
		return -EFAULT;
	}

	if (copy_from_user(&info, arg, sizeof(struct mtk_lut_info_by_scenario))) {
		pr_info("[%s][ERROR] copy_from_user return failed\n", __func__);
		return -EFAULT;
	}

	if (info.scenario_id >= ctx->mode_cnt) {
		pr_info(
			"[%s][ERROR] scenario_id (%u) out of range (max (%u))\n",
			__func__, info.scenario_id, ctx->mode_cnt - 1
		);
		return -EINVAL;
	}

	memcpy(info.frame_length_in_lut, ctx->subctx.frame_length_in_lut_rg,
		sizeof(ctx->subctx.frame_length_in_lut_rg));

	mode_lut_s_info = ctx->subctx.s_ctx.mode[info.scenario_id].mode_lut_s_info;
	for (int i = 0; i < IMGSENSOR_LUT_MAXCNT; i++)
		frame_length_step_in_lut[i] = mode_lut_s_info[i].framelength_step;

	memcpy(info.frame_length_step_in_lut, frame_length_step_in_lut,
		sizeof(frame_length_step_in_lut));

	if (copy_to_user(arg, &info, sizeof(struct mtk_lut_info_by_scenario))){
		dev_info(ctx->dev,
			"[%s][ERR] copy_to_user return failed\n", __func__);
		return -EFAULT;
	}

	dev_info(ctx->dev, "[%s] is done\n", __func__);
	return 0;
}

static int sentest_s_tsrec_traget_frame_id(struct adaptor_ctx *ctx, void *arg)
{
	u32 *frame_id = kmalloc(sizeof(u32), GFP_KERNEL);
	struct mtk_cam_sentest_cfg_info *sentest_info;

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		goto SENTEST_G_TSREC_FRAME_ID_ERROR_EXIT;
	}

	if (unlikely(frame_id == NULL)) {
		pr_info("[%s][ERROR] frame_id is NULL\n", __func__);
		goto SENTEST_G_TSREC_FRAME_ID_ERROR_EXIT;
	}

	sentest_info = &ctx->sentest_cfg_info;
	if (unlikely(sentest_info == NULL)) {
		pr_info("[%s][ERROR] sentest_info is NULL\n", __func__);
		goto SENTEST_G_TSREC_FRAME_ID_ERROR_EXIT;
	}

	if (copy_from_user(frame_id, arg, sizeof(u32))) {
		pr_info("[%s][ERROR] copy_from_user return failed\n", __func__);
		goto SENTEST_G_TSREC_FRAME_ID_ERROR_EXIT;
	}

	sentest_info->listen_tsrec_frame_id = *frame_id;
	dev_info(ctx->dev,
		"listen_tsrec_frame_id: %u\n", sentest_info->listen_tsrec_frame_id);
	kfree(frame_id);
	return 0;

SENTEST_G_TSREC_FRAME_ID_ERROR_EXIT:
	kfree(frame_id);
	return -EFAULT;
}

static int sentest_s_sensor_profile_en(struct adaptor_ctx *ctx, void *arg)
{
	int *en = kmalloc(sizeof(int), GFP_KERNEL);
	struct mtk_cam_sentest_cfg_info *sentest_cfg_info;

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		goto SENTEST_S_SENSOR_PROFILE_ERROR_EXIT;
	}

	if (unlikely(en == NULL)) {
		pr_info("[%s][ERROR] en is NULL\n", __func__);
		goto SENTEST_S_SENSOR_PROFILE_ERROR_EXIT;
	}

	sentest_cfg_info = &ctx->sentest_cfg_info;
	if (unlikely(sentest_cfg_info == NULL)) {
		pr_info("[%s][ERROR] sentest_cfg_info is NULL\n", __func__);
		goto SENTEST_S_SENSOR_PROFILE_ERROR_EXIT;
	}

	if (copy_from_user(en, arg, sizeof(int))) {
		pr_info("[%s][ERROR] copy_from_user return failed\n", __func__);
		goto SENTEST_S_SENSOR_PROFILE_ERROR_EXIT;
	}

	sentest_cfg_info->power_on_profile_en = (*en) ? true : false;

	dev_info(ctx->dev, "[%s] en: %d, power_on_profile_en is %d\n",
				__func__, *en, sentest_cfg_info->power_on_profile_en);

	kfree(en);
	return 0;

SENTEST_S_SENSOR_PROFILE_ERROR_EXIT:
	kfree(en);
	return -EFAULT;
}

static int sentest_s_lbmf_delay_do_ae_en(struct adaptor_ctx *ctx, void *arg)
{
	int *en = kmalloc(sizeof(int), GFP_KERNEL);
	struct mtk_cam_sentest_cfg_info *sentest_cfg_info;

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		goto SENTEST_S_LBMF_DEALY_DO_AE_ERROR_EXIT;
	}

	if (unlikely(en == NULL)) {
		pr_info("[%s][ERROR] en is NULL\n", __func__);
		goto SENTEST_S_LBMF_DEALY_DO_AE_ERROR_EXIT;
	}

	sentest_cfg_info = &ctx->sentest_cfg_info;
	if (unlikely(sentest_cfg_info == NULL)) {
		pr_info("[%s][ERROR] sentest_cfg_info is NULL\n", __func__);
		goto SENTEST_S_LBMF_DEALY_DO_AE_ERROR_EXIT;
	}

	if (copy_from_user(en, arg, sizeof(int))) {
		pr_info("[%s][ERROR] copy_from_user return failed\n", __func__);
		goto SENTEST_S_LBMF_DEALY_DO_AE_ERROR_EXIT;
	}

	sentest_cfg_info->lbmf_delay_do_ae_en = (*en) ? true : false;

	dev_info(ctx->dev, "[%s] en: %d, lbmf_delay_do_ae_en is %d\n",
				__func__, *en, sentest_cfg_info->lbmf_delay_do_ae_en);

	kfree(en);
	return 0;

SENTEST_S_LBMF_DEALY_DO_AE_ERROR_EXIT:
	kfree(en);
	return -EFAULT;
}

static const struct adaptor_sentest_ioctl
	sentest_ioctl_table[SENTEST_S_CTRL_ID_MAX] = {
	{SENTEST_G_SENSOR_PROFILE, sentest_g_sensor_profile},
	{SENTEST_G_TSREC_TIME_STAMP, sentest_g_tsrec_info},
	{SENTEST_G_SENSOR_SETTING_TABLE_INFO, sentest_g_mode_setting},
	{SENTEST_G_MIPI_CONCEPTUAL_INFO, sentest_g_conceptual_info},
	{SENTEST_G_FL_INFO_BY_SCENARIO, sentest_g_fl_info_by_scenario},
	{SENTEST_G_LUT_INFO_BY_SCENARIO, sentest_g_lut_info_by_scenario},
	{SENTEST_S_SENSOR_PROFILE_EN, sentest_s_sensor_profile_en},
	{SENTEST_S_SENSOR_LBMF_DO_DELAY_AE_EN, sentest_s_lbmf_delay_do_ae_en},
	{SENTEST_S_TSREC_TRAGET_FRAME_ID, sentest_s_tsrec_traget_frame_id},

};

int sentest_ioctl_entry(struct adaptor_ctx *ctx, void *arg)
{
	int i;
	struct mtk_adaptor_sentest_ctrl *ctrl_info = (struct mtk_adaptor_sentest_ctrl *)arg;

	if (unlikely(ctx == NULL)) {
		pr_info("[%s][ERROR] ctx is NULL\n", __func__);
		return -EINVAL;
	}

	if (unlikely(ctrl_info == NULL)) {
		pr_info("[%s][ERROR] ctrl_info is NULL\n", __func__);
		return -EINVAL;
	}

	for (i = SENTEST_G_CTRL_ID_MIN; i < SENTEST_S_CTRL_ID_MAX; i ++) {
		if (ctrl_info->ctrl_id == sentest_ioctl_table[i].ctrl_id)
			return sentest_ioctl_table[i].func(ctx, ctrl_info->param_ptr);
	}

	pr_info("[ERROR][%s] ctrl_id %d not found\n", __func__, ctrl_info->ctrl_id);
	return -EINVAL;
}
