// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#define THIS_FILE_PHASE_OUT_MTKFB
#define __INCLUDE_MTK_LOG_H_FROM_C_FILE__
#include "mtk_log.h"
#undef __INCLUDE_MTK_LOG_H_FROM_C_FILE__

#include <linux/clk.h>
#include <linux/component.h>
#include <linux/of_device.h>
#include <linux/of_irq.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>

#ifndef DRM_CMDQ_DISABLE
#include <linux/soc/mediatek/mtk-cmdq-ext.h>
#else
#include "mtk-cmdq-ext.h"
#endif

#include "mtk_drm_crtc.h"
#include "mtk_drm_ddp_comp.h"
#include "mtk_drm_drv.h"
#include "mtk_disp_ccorr.h"
#include "mtk_disp_color.h"
#include "mtk_dump.h"
#include "mtk_drm_helper.h"
#include "platform/mtk_drm_platform.h"
#include "mtk_disp_pq_helper.h"
#include "mtk_drm_trace.h"
#include "mtk_irq_mon.h"

#ifdef CONFIG_LEDS_MTK_MODULE
#define CONFIG_LEDS_BRIGHTNESS_CHANGED
#include <linux/leds-mtk.h>
#endif

#define DISP_REG_CCORR_EN		(0x000)
#define DISP_REG_CCORR_INTEN		(0x008)
#define DISP_REG_CCORR_INTSTA		(0x00C)
#define DISP_REG_CCORR_CFG		(0x020)
#define DISP_REG_CCORR_SIZE		(0x030)
#define DISP_REG_CCORR_SHADOW		(0x0A0)
#define DISP_REG_CCORR_COLOR_OFFSET_0	(0x100)
#define DISP_REG_CCORR_COLOR_OFFSET_1	(0x104)
#define DISP_REG_CCORR_COLOR_OFFSET_2	(0x108)

#define CCORR_13BIT_MASK	(0x1FFF)
#define CCORR_COLOR_OFFSET_MASK	(0x3FFFFFF)

#define CCORR_CFG_RELAY_MODE REG_FLD_MSB_LSB(0, 0)
#define CCORR_CFG_ENGINE_EN  REG_FLD_MSB_LSB(1, 1)
#define CCORR_CFG_GAMMA_OFF  REG_FLD_MSB_LSB(2, 2)

#define CCORR_INVERSE_GAMMA   (0)
#define CCORR_BYPASS_GAMMA     (1)

#define CCORR_RELAY_MODE BIT(0)

#define CCORR_REG(idx) (idx * 4 + 0x80)
#define CCORR_CLIP(val, min, max) ((val >= max) ? \
	max : ((val <= min) ? min : val))

#define CM_MATRIX_BASE 2048
static const int sRGB_to_DCI_P3[9] = {
1684,   364,      0,
68,     1980,     0,
35,     148,      1865};

static const int sRGB_to_BT2020[9] = {
1285,   674,      89,
142,    1883,     23,
34,     180,      1834};

static const int DCI_P3_to_sRGB[9] = {
2509,   -461,     0,
-86,    2134,     0,
-40,    -161,     2249};

static const int DCI_P3_to_BT2020[9] = {
1544,   407,      97,
94,     1929,     26,
-2,     36,       2014};

static const int BT2020_to_sRGB[9] = {
3401,   -1203,    -149,
-255,   2320,     -17,
-37,    -206,     2291};

static const int BT2020_to_DCI_P3[9] = {
2752,   -578,     -126,
-134,   2203,     -21,
6,      -40,      2082};

static struct drm_device *g_drm_dev;

static int disp_ccorr_write_coef_reg(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, int lock);

static void disp_ccorr_bypass(struct mtk_ddp_comp *comp, int bypass,
	int caller, struct cmdq_pkt *handle);

inline struct mtk_disp_ccorr *comp_to_ccorr(struct mtk_ddp_comp *comp)
{
	return container_of(comp, struct mtk_disp_ccorr, ddp_comp);
}

static void disp_ccorr_multiply_3x3(struct mtk_ddp_comp *comp,
		unsigned int ccorrCoef[3][3], int color_matrix[3][3],
		unsigned int resultCoef[3][3], const char *caller)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;
	int temp_Result;
	int signedCcorrCoef[3][3];
	int i, j;

	DDPINFO("%s: multiply %s\n", __func__, caller);
	for (i = 0; i < 3; i += 1) {
		DDPINFO("ccorrCoef[%d][0-2] = {%d, %d, %d}\n", i,
			ccorrCoef[i][0], ccorrCoef[i][1], ccorrCoef[i][2]);
	}

	for (i = 0; i < 3; i += 1) {
		DDPINFO("color_matrix[%d][0-2] = {%d, %d, %d}\n", i,
			color_matrix[i][0], color_matrix[i][1], color_matrix[i][2]);
	}

	/* convert unsigned 12 bit ccorr coefficient to signed 12 bit format */
	for (i = 0; i < 3; i += 1) {
		for (j = 0; j < 3; j += 1) {
			if (ccorrCoef[i][j] > primary_data->ccorr_max_positive)
				signedCcorrCoef[i][j] =
					(int)ccorrCoef[i][j] - (primary_data->ccorr_offset_base<<2);
			else
				signedCcorrCoef[i][j] = (int)ccorrCoef[i][j];
		}
	}

	for (i = 0; i < 3; i += 1) {
		DDPINFO("signedCcorrCoef[%d][0-2] = {%d, %d, %d}\n", i,
			signedCcorrCoef[i][0], signedCcorrCoef[i][1], signedCcorrCoef[i][2]);
	}

	for (i = 0; i < 3; i++) {
		for (j = 0; j < 3; j++) {
			temp_Result = 0;
			for (int k = 0; k < 3; k++)
				temp_Result += signedCcorrCoef[i][k] * color_matrix[k][j];

			temp_Result = (int)(temp_Result / primary_data->ccorr_offset_base);
			resultCoef[i][j] = CCORR_CLIP(temp_Result, primary_data->ccorr_max_negative,
				primary_data->ccorr_max_positive) & primary_data->ccorr_fullbit_mask;
		}
	}

	for (i = 0; i < 3; i += 1) {
		DDPINFO("resultCoef[%d][0-2] = {0x%x, 0x%x, 0x%x}\n", i,
			resultCoef[i][0], resultCoef[i][1], resultCoef[i][2]);
	}
}

static int disp_ccorr_write_coef_reg(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, int lock)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;
	struct DRM_DISP_CCORR_COEF_T *ccorr, *multiply_matrix;
	int ret = 0;
	unsigned int cfg_val = 0, cfg_mask = 0;
	int i, j;
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv = crtc->dev->dev_private;

	if (lock)
		mutex_lock(&primary_data->data_lock);

	DDPINFO("%s: %s, is_linear:%d, nonlinear:%d\n", __func__, mtk_dump_comp_str(comp),
		ccorr_data->is_linear, primary_data->disp_ccorr_without_gamma);
	/* to avoid different show of dual pipe, pipe1 use pipe0's config data */
	ccorr = &primary_data->disp_ccorr_coef;
	if (ccorr == NULL) {
		DDPINFO("%s: %s is not initialized\n", __func__, mtk_dump_comp_str(comp));
		ret = -EFAULT;
		goto ccorr_write_coef_unlock;
	}

	multiply_matrix = &primary_data->multiply_matrix_coef;
	memcpy(multiply_matrix->coef, ccorr->coef, sizeof(multiply_matrix->coef));
	DDPINFO("%s, data linear info[aosp:%d,rgb:%d,sb:%d,cm:%d]\n", __func__,
			primary_data->aosp_matrix.is_data_linear,
			primary_data->rgb_matrix.is_data_linear,
			primary_data->sb_matrix.is_data_linear,
			primary_data->cm_matrix.is_data_linear);

	if (!primary_data->aosp_matrix.is_data_linear)
		disp_ccorr_multiply_3x3(comp, multiply_matrix->coef, primary_data->aosp_matrix.data,
			multiply_matrix->coef, "aosp_matrix");
	if (!primary_data->rgb_matrix.is_data_linear)
		disp_ccorr_multiply_3x3(comp, multiply_matrix->coef, primary_data->rgb_matrix.data,
			multiply_matrix->coef, "rgb_matrix");
	if (!primary_data->sb_matrix.is_data_linear)
		disp_ccorr_multiply_3x3(comp, multiply_matrix->coef, primary_data->sb_matrix.data,
			multiply_matrix->coef, "sb_matrix");
	if (!primary_data->cm_matrix.is_data_linear)
		disp_ccorr_multiply_3x3(comp, multiply_matrix->coef, primary_data->cm_matrix.data,
			multiply_matrix->coef, "cm_matrix");
	ccorr = multiply_matrix;

	// only apply the aosp_matrix_offset
	ccorr->offset[0] = primary_data->aosp_matrix_offset[0];
	ccorr->offset[1] = primary_data->aosp_matrix_offset[1];
	ccorr->offset[2] = primary_data->aosp_matrix_offset[2];

	for (i = 0; i < 3; i += 1) {
		DDPINFO("out: ccorr->coef[%d][0-2] = {%d, %d, %d}\n",
				i,
				ccorr->coef[i][0],
				ccorr->coef[i][1],
				ccorr->coef[i][2]);
	}

	DDPINFO("out: ccorr->offset {%d, %d, %d}\n",
		ccorr->offset[0],
		ccorr->offset[1],
		ccorr->offset[2]);

	// For 6885 need to left shift one bit
	if (priv->data->mmsys_id != MMSYS_MT6768 &&
		priv->data->mmsys_id != MMSYS_MT6765 &&
		priv->data->mmsys_id != MMSYS_MT6761) {
		DDPINFO("%s: shifting ccorr for bit:%d\n",
			__func__,  primary_data->disp_ccorr_caps.ccorr_bit);
		if (primary_data->disp_ccorr_caps.ccorr_bit == 12) {
			for (i = 0; i < 3; i++)
				for (j = 0; j < 3; j++)
					ccorr->coef[i][j] = ccorr->coef[i][j]<<1;
		}
	}

	if (handle) {
		SET_VAL_MASK(cfg_val, cfg_mask, 1, CCORR_CFG_ENGINE_EN);
		SET_VAL_MASK(cfg_val, cfg_mask, primary_data->disp_ccorr_without_gamma, CCORR_CFG_GAMMA_OFF);

		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + CCORR_REG(0),
			((ccorr->coef[0][0] & CCORR_13BIT_MASK) << 16) |
			(ccorr->coef[0][1] & CCORR_13BIT_MASK), ~0);
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + CCORR_REG(1),
			((ccorr->coef[0][2] & CCORR_13BIT_MASK) << 16) |
			(ccorr->coef[1][0] & CCORR_13BIT_MASK), ~0);
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + CCORR_REG(2),
			((ccorr->coef[1][1] & CCORR_13BIT_MASK) << 16) |
			(ccorr->coef[1][2] & CCORR_13BIT_MASK), ~0);
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + CCORR_REG(3),
			((ccorr->coef[2][0] & CCORR_13BIT_MASK) << 16) |
			(ccorr->coef[2][1] & CCORR_13BIT_MASK), ~0);
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + CCORR_REG(4),
			((ccorr->coef[2][2] & CCORR_13BIT_MASK) << 16), ~0);
		/* Ccorr Offset */
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + DISP_REG_CCORR_COLOR_OFFSET_0,
			(ccorr->offset[0] & CCORR_COLOR_OFFSET_MASK) |
			(0x1 << 31), ~0);
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + DISP_REG_CCORR_COLOR_OFFSET_1,
			(ccorr->offset[1] & CCORR_COLOR_OFFSET_MASK), ~0);
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + DISP_REG_CCORR_COLOR_OFFSET_2,
			(ccorr->offset[2] & CCORR_COLOR_OFFSET_MASK), ~0);
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + DISP_REG_CCORR_CFG, cfg_val, cfg_mask);
	}

	DDPINFO("%s: finish\n", __func__);
ccorr_write_coef_unlock:
	if (lock)
		mutex_unlock(&primary_data->data_lock);
	disp_pq_set_test_flag(TEST_FLAG_CCORR);

	return ret;
}

static void disp_ccorr_on_start_of_frame(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;

	if (ccorr_data->is_linear == 0)
		return;
	if (atomic_read(&primary_data->ccorr_irq_en) == 1 ||
			primary_data->sbd_on) {
		atomic_set(&primary_data->ccorr_get_irq, 1);
		irq_log_store();
		wake_up_interruptible(&primary_data->ccorr_get_irq_wq);
		irq_log_store();
	}
}

static int disp_ccorr_wait_irq(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;
	int ret = 0;

	if (atomic_read(&primary_data->ccorr_get_irq) == 0) {
		DDPDBG("%s: wait_event_interruptible ++ ", __func__);
		ret = wait_event_interruptible(primary_data->ccorr_get_irq_wq,
			atomic_read(&primary_data->ccorr_get_irq) == 1);
		DDPDBG("%s: wait_event_interruptible -- ", __func__);
		DDPINFO("%s: get_irq = 1, waken up", __func__);
		DDPINFO("%s: get_irq = 1, ret = %d", __func__, ret);
	} else {
		/* If primary_data->ccorr_get_irq is already set, */
		/* means PQService was delayed */
		DDPINFO("%s: get_irq = 0", __func__);
	}

	atomic_set(&primary_data->ccorr_get_irq, 0);

	return ret;
}

static int disp_ccorr_set_coef(
	const struct DRM_DISP_CCORR_COEF_T *user_color_corr,
	struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;
	int ret = 0;
	struct DRM_DISP_CCORR_COEF_T *ccorr;

	if (user_color_corr == NULL)
		ret = -EFAULT;
	else {
		mutex_lock(&primary_data->data_lock);
		memcpy(&primary_data->disp_ccorr_coef, user_color_corr,
			sizeof(struct DRM_DISP_CCORR_COEF_T));

		DDPINFO("%s: Set module(%s) coef\n", __func__, mtk_dump_comp_str(comp));

		ret = disp_ccorr_write_coef_reg(comp, handle, 0);
		mutex_unlock(&primary_data->data_lock);
		//mtk_crtc_check_trigger(comp->mtk_crtc, false, false);
	}

	return ret;
}

static int disp_ccorr_set_interrupt(struct mtk_ddp_comp *comp, void *data)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;
	int enabled = *((int *)data);
	int ret = 0;

	if (enabled) {
		if (ccorr_data->is_linear == 1)
			atomic_set(&primary_data->ccorr_irq_en, 1);
		DDPINFO("%s: Interrupt enabled\n", __func__);
	} else {
		/* Disable output frame end interrupt */
		if (ccorr_data->is_linear == 1)
			atomic_set(&primary_data->ccorr_irq_en, 0);
		DDPINFO("%s: Interrupt disabled\n", __func__);
	}
	return ret;
}

/*
 * ret
 *     0 success
 *     1 skip for special case(disp_ccorr_number = 1)
 *     2 skip for linear setting
 *     -EFAULT error
 */
int disp_ccorr_set_color_matrix(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle,
	int32_t matrix[16], int32_t hint, bool fte_flag, bool linear)
{
	int i, j;
	int ccorr_without_gamma = 0;
	bool need_refresh = false;
	bool identity_matrix = true;
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;
	struct DRM_DISP_CCORR_COEF_T *ccorr;

	if (handle == NULL) {
		PQPR_ERR("%s: cmdq can not be NULL\n", __func__);
		return -EFAULT;
	}

	if (ccorr_data->is_linear != linear) {
		DDPMSG("%s: hwc_linear = %d, comp_linear =%d, comp:%s\n", __func__,
			linear, ccorr_data->is_linear, mtk_dump_comp_str(comp));
		return 2;
	}

	mutex_lock(&primary_data->data_lock);

	primary_data->aosp_matrix.is_data_linear = true;
	for (i = 0; i < 3; i++) {
		for (j = 0; j < 3; j++) {
			/* Copy Color Matrix */
			primary_data->aosp_matrix.data[i][j] = matrix[j*4 + i];

			/* early jump out */
			if (ccorr_without_gamma == 1)
				continue;

			if (i == j && primary_data->aosp_matrix.data[i][j] !=
					primary_data->ccorr_offset_base) {
				ccorr_without_gamma = 1;
				identity_matrix = false;
				primary_data->aosp_matrix.is_data_linear = false;
			} else if (i != j && primary_data->aosp_matrix.data[i][j] != 0) {
				ccorr_without_gamma = 1;
				identity_matrix = false;
				primary_data->aosp_matrix.is_data_linear = false;
			}
		}
	}

	DDPINFO("%s, ccorr linear:%d\n", __func__, linear);
	if (linear)
		ccorr_without_gamma = 0;
	else
		ccorr_without_gamma = 1;

	// hint: 0: identity matrix; 1: arbitraty matrix
	// fte_flag: true: gpu overlay && hwc not identity matrix
	// arbitraty matrix maybe identity matrix or color transform matrix;
	// only when set identity matrix and not gpu overlay, open display color
	DDPINFO("hint: %d, identity: %d, fte_flag: %d, %s bypass color:%d\n",
		hint, identity_matrix, fte_flag, mtk_dump_comp_str(comp), ccorr_data->bypass_color);
	if (((hint == 0) || ((hint == 1) && identity_matrix)) && (!fte_flag)) {
		if (ccorr_data->bypass_color == true) {
			disp_color_bypass(ccorr_data->color_comp, 0, PQ_FEATURE_KRN_SET_COLOR_MATRIX, handle);
			ccorr_data->bypass_color = false;
		}
	} else {
		if ((ccorr_data->bypass_color == false) &&
				(primary_data->disp_ccorr_number == 1) &&
				(ccorr_data->is_linear != 1)) {
			disp_color_bypass(ccorr_data->color_comp, 1, PQ_FEATURE_KRN_SET_COLOR_MATRIX, handle);
			ccorr_data->bypass_color = true;
		}
	}

	primary_data->aosp_matrix_offset[0] =
		(matrix[12] << 1) << primary_data->ccorr_offset_mask;
	primary_data->aosp_matrix_offset[1] =
		(matrix[13] << 1) << primary_data->ccorr_offset_mask;
	primary_data->aosp_matrix_offset[2] =
		(matrix[14] << 1) << primary_data->ccorr_offset_mask;

	primary_data->disp_ccorr_without_gamma = ccorr_without_gamma;

	disp_ccorr_write_coef_reg(comp, handle, 0);
	if ((comp->mtk_crtc != NULL) && (comp->mtk_crtc->is_dual_pipe))
		disp_ccorr_write_coef_reg(ccorr_data->companion, handle, 0);

	for (i = 0; i < 3; i++) {
		for (j = 0; j < 3; j++) {
			if (primary_data->pre_aosp_matrix.data[i][j]
				!= primary_data->aosp_matrix.data[i][j]) {
				/* refresh when matrix changed */
				need_refresh = true;
			}
			/* Copy Color Matrix */
			primary_data->pre_aosp_matrix.data[i][j] =
				primary_data->aosp_matrix.data[i][j];
		}
	}

	DDPINFO("%s, primary_data->disp_ccorr_without_gamma: [%d], need_refresh: [%d]\n",
		__func__, primary_data->disp_ccorr_without_gamma, need_refresh);

	mutex_unlock(&primary_data->data_lock);

	if (primary_data->ccorr_hw_valid == 0) {
		disp_ccorr_bypass(comp, 0, PQ_FEATURE_DEFAULT, handle);
		primary_data->ccorr_hw_valid = 1;
	}

	if (need_refresh == true && comp->mtk_crtc != NULL)
		mtk_crtc_check_trigger(comp->mtk_crtc, true, false);

	return 0;
}

int disp_ccorr_set_gain(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle,
		unsigned int gain[3], unsigned int gain_range)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;
	unsigned int matrix_gain = gain[0] / (gain_range / primary_data->ccorr_offset_base);

	if (handle == NULL) {
		PQPR_ERR("%s: cmdq can not be NULL\n", __func__);
		return -EFAULT;
	}

	DDPDBG("%s, gain[0]:%u, gain_range:%u, matrix_gain:%u\n", __func__,
			gain[0], gain_range, matrix_gain);

	mutex_lock(&primary_data->data_lock);

	primary_data->sb_matrix.data[0][0] = matrix_gain;
	primary_data->sb_matrix.data[1][1] = matrix_gain;
	primary_data->sb_matrix.data[2][2] = matrix_gain;
	if (matrix_gain == primary_data->ccorr_offset_base)
		primary_data->sb_matrix.is_data_linear = true;
	else
		primary_data->sb_matrix.is_data_linear = false;

	disp_ccorr_write_coef_reg(comp, handle, 0);
	if ((comp->mtk_crtc != NULL) && (comp->mtk_crtc->is_dual_pipe))
		disp_ccorr_write_coef_reg(ccorr_data->companion, handle, 0);

	mutex_unlock(&primary_data->data_lock);

	if (comp->mtk_crtc != NULL)
		mtk_crtc_check_trigger(comp->mtk_crtc, true, false);

	return 0;
}

int disp_ccorr_convert_colormode(struct cmdq_pkt *handle, struct mtk_drm_crtc *mtk_crtc,
		enum hal_color_mode disp_cm, enum mtk_drm_color_mode lcm_cm, bool need_cfg)
{
	struct mtk_ddp_comp *comp = NULL;
	struct mtk_ddp_comp *__comp = NULL;
	static enum hal_color_mode last_disp_cm[MAX_CRTC];
	static enum mtk_drm_color_mode last_lcm_cm[MAX_CRTC];
	bool last_data_linear;
	const int *cm_matrix = NULL;
	int i, j;

	if (mtk_crtc == NULL) {
		PQPR_ERR("%s: mtk_crtc can not be NULL!\n", __func__);
		return -EFAULT;
	}

	if (handle == NULL) {
		PQPR_ERR("%s: cmdq can not be NULL!\n", __func__);
		return -EFAULT;
	}

	int crtc_idx = drm_crtc_index(&mtk_crtc->base);

	DDPDBG("%s, crtc_idx:%d, disp_cm:%u, lcm_cm:%u, need_cfg:%d\n", __func__,
			crtc_idx, disp_cm, lcm_cm, need_cfg);

	if (disp_cm == last_disp_cm[crtc_idx] && lcm_cm == last_lcm_cm[crtc_idx])
		return 0;
	last_disp_cm[crtc_idx] = disp_cm;
	last_lcm_cm[crtc_idx] = lcm_cm;

	for_each_pq_comp_by_type_in_crtc_path(__comp, mtk_crtc, MTK_DISP_CCORR) {
		if (disp_pq_is_comp_for_pq_type(MTK_DISP_PQ_CCORR_LINEAR, __comp))
			comp = __comp;
	}
	if (comp == NULL) {
		PQPR_ERR("%s: can not find linear ccorr!\n", __func__);
		return -EFAULT;
	}

	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;

	switch ((unsigned int)disp_cm << 16 | lcm_cm) {
	case (unsigned int)HAL_COLOR_MODE_SRGB << 16 | MTK_DRM_COLOR_MODE_DCI_P3:
	case (unsigned int)HAL_COLOR_MODE_SRGB << 16 | MTK_DRM_COLOR_MODE_DISPLAY_P3:
		cm_matrix = sRGB_to_DCI_P3;
		break;
	case (unsigned int)HAL_COLOR_MODE_SRGB << 16 | MTK_DRM_COLOR_MODE_BT2020:
	case (unsigned int)HAL_COLOR_MODE_SRGB << 16 | MTK_DRM_COLOR_MODE_DISPLAY_BT2020:
		cm_matrix = sRGB_to_BT2020;
		break;
	case (unsigned int)HAL_COLOR_MODE_DCI_P3 << 16 | MTK_DRM_COLOR_MODE_SRGB:
	case (unsigned int)HAL_COLOR_MODE_DISPLAY_P3 << 16 | MTK_DRM_COLOR_MODE_SRGB:
		cm_matrix = DCI_P3_to_sRGB;
		break;
	case (unsigned int)HAL_COLOR_MODE_DCI_P3 << 16 | MTK_DRM_COLOR_MODE_BT2020:
	case (unsigned int)HAL_COLOR_MODE_DCI_P3 << 16 | MTK_DRM_COLOR_MODE_DISPLAY_BT2020:
	case (unsigned int)HAL_COLOR_MODE_DISPLAY_P3 << 16 | MTK_DRM_COLOR_MODE_BT2020:
	case (unsigned int)HAL_COLOR_MODE_DISPLAY_P3 << 16 | MTK_DRM_COLOR_MODE_DISPLAY_BT2020:
		cm_matrix = DCI_P3_to_BT2020;
		break;
	case (unsigned int)HAL_COLOR_MODE_BT2020 << 16 | MTK_DRM_COLOR_MODE_SRGB:
	case (unsigned int)HAL_COLOR_MODE_DISPLAY_BT2020 << 16 | MTK_DRM_COLOR_MODE_SRGB:
		cm_matrix = BT2020_to_sRGB;
		break;
	case (unsigned int)HAL_COLOR_MODE_BT2020 << 16 | MTK_DRM_COLOR_MODE_DCI_P3:
	case (unsigned int)HAL_COLOR_MODE_DISPLAY_BT2020 << 16 | MTK_DRM_COLOR_MODE_DCI_P3:
	case (unsigned int)HAL_COLOR_MODE_BT2020 << 16 | MTK_DRM_COLOR_MODE_DISPLAY_P3:
	case (unsigned int)HAL_COLOR_MODE_DISPLAY_BT2020 << 16 | MTK_DRM_COLOR_MODE_DISPLAY_P3:
		cm_matrix = BT2020_to_DCI_P3;
		break;
	default:
		break;
	}

	mutex_lock(&primary_data->data_lock);
	last_data_linear = primary_data->cm_matrix.is_data_linear;
	primary_data->cm_matrix.is_data_linear = cm_matrix ? false : true;
	if (last_data_linear && primary_data->cm_matrix.is_data_linear) {
		mutex_unlock(&primary_data->data_lock);
		DDPDBG("%s, data is still linear, no need config\n", __func__);
		return 0;
	}

	if (cm_matrix) {
		memcpy(primary_data->cm_matrix.data, cm_matrix, sizeof(primary_data->cm_matrix.data));
		if (primary_data->ccorr_offset_base != CM_MATRIX_BASE) {
			for (i = 0; i < 3; i++)
				for (j = 0; j < 3; j++)
					primary_data->cm_matrix.data[i][j] /=
						(CM_MATRIX_BASE / primary_data->ccorr_offset_base);
		}
	} else {
		for (i = 0; i < 3; i++) {
			for (j = 0; j < 3; j++) {
				if (i == j)
					primary_data->cm_matrix.data[i][j] = primary_data->ccorr_offset_base;
				else
					primary_data->cm_matrix.data[i][j] = 0;
			}
		}
	}

	if (need_cfg) {
		primary_data->disp_ccorr_without_gamma = CCORR_INVERSE_GAMMA;
		disp_ccorr_write_coef_reg(comp, handle, 0);
		if (mtk_crtc->is_dual_pipe && ccorr_data->companion)
			disp_ccorr_write_coef_reg(ccorr_data->companion, handle, 0);
	}
	mutex_unlock(&primary_data->data_lock);

	if (need_cfg && primary_data->ccorr_hw_valid == 0) {
		disp_ccorr_bypass(comp, 0, PQ_FEATURE_DEFAULT, handle);
		primary_data->ccorr_hw_valid = 1;
	}

	return 0;
}

#ifdef CONFIG_LEDS_BRIGHTNESS_CHANGED
static int disp_ccorr_copy_backlight_to_user(struct mtk_ddp_comp *comp, struct mtk_pq_disp_info *disp_info)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;
	int ret = 0;

	/* We assume only one thread will call this function */
	mutex_lock(&primary_data->dev_info_lock);
	primary_data->pq_backlight_db = primary_data->pq_backlight;

	if (primary_data->old_pq_backlight != primary_data->pq_backlight)
		primary_data->old_pq_backlight = primary_data->pq_backlight;

	mutex_unlock(&primary_data->dev_info_lock);

	disp_info->backlight = primary_data->pq_backlight_db;
	disp_info->panel_nits = primary_data->pq_panel_nits;
	disp_info->fps = primary_data->fps;

	DDPINFO("%s: bl:%d, nits:%d, fps:%d\n", __func__,
		primary_data->pq_backlight_db, primary_data->pq_panel_nits, primary_data->fps);

	return ret;
}

void disp_ccorr_notify_backlight_changed(struct mtk_ddp_comp *comp, int bl_1024, int panel_nits, bool need_lock)
{
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	struct pq_common_data *pq_data = mtk_crtc->pq_data;
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;

	mutex_lock(&primary_data->dev_info_lock);
	primary_data->old_pq_backlight = primary_data->pq_backlight;
	primary_data->pq_backlight = bl_1024;
	primary_data->pq_panel_nits = panel_nits;
	mutex_unlock(&primary_data->dev_info_lock);
	DDPINFO("%s: bl:%d, nits:%d\n", __func__, bl_1024, panel_nits);
}
EXPORT_SYMBOL(disp_ccorr_notify_backlight_changed);

static int led_brightness_changed_event_to_pq(struct notifier_block *nb, unsigned long event,
	void *v)
{
	int trans_level;
	struct led_conf_info *led_conf;
	struct drm_crtc *crtc = NULL;
	struct mtk_drm_crtc *mtk_crtc = NULL;
	struct mtk_ddp_comp *comp = NULL;

	led_conf = (struct led_conf_info *)v;
	if (!led_conf) {
		PQPR_ERR("%s: led_conf is NULL!\n", __func__);
		return -1;
	}
	crtc = disp_pq_get_crtc_from_connector(led_conf->connector_id, g_drm_dev);
	if (crtc == NULL) {
		led_conf->aal_enable = 0;
		PQPR_ERR("%s: failed to get crtc!\n", __func__);
		return -1;
	}
	mtk_crtc = to_mtk_crtc(crtc);
	if (!(mtk_crtc->crtc_caps.crtc_ability & ABILITY_PQ) ||
			atomic_read(&mtk_crtc->pq_data->pipe_info_filled) != 1) {
		DDPINFO("%s, bl %d no need pq, connector_id:%d, crtc_id:%d\n", __func__,
				led_conf->cdev.brightness, led_conf->connector_id, drm_crtc_index(crtc));
		led_conf->aal_enable = 0;
		return 0;
	}
	comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_CCORR, 0);
	if (!comp) {
		led_conf->aal_enable = 0;
		PQPR_ERR("%s, comp is null!\n", __func__);
		return -1;
	}

	switch (event) {
	case LED_BRIGHTNESS_CHANGED:
		trans_level = led_conf->cdev.brightness;

		if (led_conf->led_type == LED_TYPE_ATOMIC)
			break;

		disp_ccorr_notify_backlight_changed(comp, trans_level, -1, true);
		DDPINFO("%s: brightness changed: %d(%d)\n",
			__func__, trans_level, led_conf->cdev.brightness);
		break;
	case LED_STATUS_SHUTDOWN:
		if (led_conf->led_type == LED_TYPE_ATOMIC)
			break;

		disp_ccorr_notify_backlight_changed(comp, 0, -1, true);
		break;
	case LED_TYPE_CHANGED:
		pr_info("[leds -> ccorr] led type changed: %d", led_conf->led_type);
		struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
		struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;
		primary_data->led_type = (unsigned int)led_conf->led_type;
		break;
	default:
		break;
	}

	return NOTIFY_DONE;
}

static struct notifier_block leds_init_notifier = {
	.notifier_call = led_brightness_changed_event_to_pq,
};
#endif

static int disp_ccorr_eventctl(struct mtk_ddp_comp *comp, void *data)
{
	int ret = 0;
	/* TODO: dual pipe */
	int *enabled = data;
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv = crtc->dev->dev_private;

	if (!mtk_drm_use_retrigger(priv)) {
		if (enabled)
			mtk_crtc_check_trigger(mtk_crtc, true, true);
	}

	if (enabled == NULL) {
		PQPR_ERR("%s, null pointer!\n", __func__);
		return -1;
	}
	//mtk_crtc_user_cmd(crtc, comp, EVENTCTL, data);
	DDPINFO("ccorr_eventctl, enabled = %d\n", *enabled);
	disp_ccorr_set_interrupt(comp, enabled);

	return ret;
}

static int disp_ccorr_set_RGB_gain(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, int r, int g, int b)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;
	int ret;

	if (ccorr_data->is_linear != 1) {
		DDPMSG("%s: not linear, return\n", __func__);
		return 0;
	}

	mutex_lock(&primary_data->data_lock);
	primary_data->rgb_matrix.data[0][0] = r;
	primary_data->rgb_matrix.data[1][1] = g;
	primary_data->rgb_matrix.data[2][2] = b;
	if (r != primary_data->ccorr_offset_base || g != primary_data->ccorr_offset_base ||
			b != primary_data->ccorr_offset_base)
		primary_data->rgb_matrix.is_data_linear = false;
	else
		primary_data->rgb_matrix.is_data_linear = true;

	DDPINFO("%s: r[%d], g[%d], b[%d]", __func__, r, g, b);
	ret = disp_ccorr_write_coef_reg(comp, handle, 0);
	if (comp->mtk_crtc->is_dual_pipe)
		ret = disp_ccorr_write_coef_reg(ccorr_data->companion, handle, 0);
	mutex_unlock(&primary_data->data_lock);

	if (primary_data->ccorr_hw_valid == 0) {
		disp_ccorr_bypass(comp, 0, PQ_FEATURE_DEFAULT, handle);
		primary_data->ccorr_hw_valid = 1;
	}

	return ret;
}

static int disp_ccorr_cfg_set_ccorr(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, void *data, unsigned int data_size)
{
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	struct pq_common_data *pq_data = mtk_crtc->pq_data;
	struct mtk_disp_ccorr *ccorr = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr->primary_data;
	struct DRM_DISP_CCORR_COEF_T *ccorr_config;
	struct mtk_ddp_comp *output_comp = NULL;
	unsigned int connector_id = 0;
	int ret = 0;

	output_comp = mtk_ddp_comp_request_output(mtk_crtc);
	if (output_comp == NULL) {
		PQPR_ERR("%s: failed to get output_comp!\n", __func__);
		return -1;
	}
	mtk_ddp_comp_io_cmd(output_comp, NULL, GET_CONNECTOR_ID, &connector_id);

	ccorr_config = data;
	DDPINFO("%s: hal_linear = %d, comp_linear =%d, comp:%s\n", __func__,
			ccorr_config->linear, ccorr->is_linear, mtk_dump_comp_str(comp));

	if (ccorr_config->linear != ccorr->is_linear) {
		DDPINFO("%s: hal_linear = %d, comp_linear =%d, comp:%s\n", __func__,
			ccorr_config->linear, ccorr->is_linear, mtk_dump_comp_str(comp));
		return 0;
	}

	if (ccorr_config->linear == true)
		primary_data->disp_ccorr_without_gamma = CCORR_INVERSE_GAMMA;
	else
		primary_data->disp_ccorr_without_gamma = CCORR_BYPASS_GAMMA;

	if (disp_ccorr_set_coef(ccorr_config,
		comp, handle) < 0) {
		PQPR_ERR("DISP_IOCTL_SET_CCORR: failed\n");
		return -EFAULT;
	}

	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_ddp_comp *comp_ccorr1 = ccorr->companion;

		if (disp_ccorr_set_coef(ccorr_config, comp_ccorr1, handle) < 0) {
			PQPR_ERR("DISP_IOCTL_SET_CCORR: failed\n");
			return -EFAULT;
		}
	}

	if (primary_data->ccorr_hw_valid == 0) {
		disp_ccorr_bypass(comp, 0, PQ_FEATURE_DEFAULT, handle);
		primary_data->ccorr_hw_valid = 1;
	}

	return ret;
}

static int disp_ccorr_cfg_set_ccorr_v2(struct mtk_ddp_comp *comp,
	void *data, unsigned int data_size)
{
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	struct mtk_disp_ccorr *ccorr = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr->primary_data;
	struct DRM_DISP_CCORR_COEF_T *ccorr_config = data;
	struct DRM_DISP_CCORR_COEF_T *ccorr_coef;
	int ret = 0;

	DDPINFO("%s: hal_linear = %d, comp_linear =%d, comp:%s\n", __func__,
			ccorr_config->linear, ccorr->is_linear, mtk_dump_comp_str(comp));

	if (ccorr_config->linear != ccorr->is_linear) {
		DDPINFO("%s: hal_linear = %d, comp_linear =%d, comp:%s\n", __func__,
			ccorr_config->linear, ccorr->is_linear, mtk_dump_comp_str(comp));
		return 0;
	}

	mutex_lock(&primary_data->data_lock);
	if (ccorr_config->linear == true)
		primary_data->disp_ccorr_without_gamma = CCORR_INVERSE_GAMMA;
	else
		primary_data->disp_ccorr_without_gamma = CCORR_BYPASS_GAMMA;

	memcpy(&primary_data->disp_ccorr_coef, ccorr_config,
		sizeof(struct DRM_DISP_CCORR_COEF_T));

	primary_data->dirty_flag |= SET_CCORR;
	mtk_crtc->pq_data->need_fill_pq_data |= 1 << MTK_DISP_PQ_CCORR;

	DDPINFO("%s: Set module(%s) coef\n", __func__, mtk_dump_comp_str(comp));
	mutex_unlock(&primary_data->data_lock);

	return ret;
}

int disp_ccorr_act_get_irq(struct mtk_ddp_comp *comp, void *data)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *private = crtc->dev->dev_private;
	int ret = 0;

	atomic_set(&primary_data->ccorr_is_init_valid, 1);

	if (!mtk_drm_use_pq_sync(private))
		disp_ccorr_wait_irq(comp);

#ifdef CONFIG_LEDS_BRIGHTNESS_CHANGED
	if (disp_ccorr_copy_backlight_to_user(comp, (struct mtk_pq_disp_info *) data) < 0) {
		PQPR_ERR("%s: failed", __func__);
		ret = -EFAULT;
	}
#endif

	return ret;
}

static int disp_ccorr_act_sbd_cv_mode(struct mtk_ddp_comp *comp, void *data)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;

	primary_data->sbd_on = *(bool *)data;
	return 0;
}

int disp_ccorr_act_get_ccorr_caps(struct mtk_ddp_comp *comp, struct drm_mtk_ccorr_caps *ccorr_caps)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;

	memcpy(ccorr_caps, &primary_data->disp_ccorr_caps, sizeof(primary_data->disp_ccorr_caps));
	return 0;
}

int mtk_drm_ioctl_ccorr_support_color_matrix(struct drm_device *dev, void *data,
		struct drm_file *file_priv)
{
	int i = 0, j=0;
	int ret = 0;
	bool support_matrix = true;
	bool identity_matrix = true;
	struct DISP_COLOR_TRANSFORM *color_transform = data;
	struct mtk_drm_private *private = dev->dev_private;
	struct drm_crtc *crtc = private->crtc[0];
	struct mtk_disp_ccorr *ccorr_data;
	struct mtk_disp_ccorr_primary *primary_data;

	struct mtk_ddp_comp *comp = mtk_ddp_comp_sel_in_cur_crtc_path(
		to_mtk_crtc(crtc), MTK_DISP_CCORR, 0);
	if(!comp) {
		ret = -EFAULT;
		DDPINFO("%s comp is NULL ", __func__);
		return ret;
	}

	if (color_transform == NULL) {
		support_matrix = false;
		ret = -EFAULT;
		DDPINFO("unsupported matrix");
		return ret;
	}

	ccorr_data = comp_to_ccorr(comp);
	primary_data = ccorr_data->primary_data;

	// Support matrix:
	// AOSP is 4x3 matrix. Offset is located at 4th row (not zero)
	for (i = 0 ; i < 3; i++) {
		if (color_transform->matrix[i][3] != 0) {
			for (i = 0 ; i < 4; i++) {
				DDPINFO("unsupported:[%d][0-3]:[%d %d %d %d]",
					i, color_transform->matrix[i][0],
					color_transform->matrix[i][1],
					color_transform->matrix[i][2],
					color_transform->matrix[i][3]);
			}
			support_matrix = false;
			ret = -EFAULT;
			return ret;
		}
	}

	if (support_matrix) {
		ret = 0; //Zero: support color matrix.
		for (i = 0 ; i < 3; i++)
			for (j = 0 ; j < 3; j++)
				if ((i == j) &&
					(color_transform->matrix[i][j] !=
					primary_data->ccorr_offset_base)){
					identity_matrix = false;
				}
	}

	//if only one ccorr and ccorr0 is linear, AOSP matrix unsupport
	if ((primary_data->disp_ccorr_number == 1) &&
		(ccorr_data->is_linear == 1) && (!identity_matrix))
		ret = -EFAULT;
	else
		ret = 0;
	return ret;
}

int mtk_drm_ioctl_ccorr_get_pq_caps(struct drm_device *dev, void *data,
	struct drm_file *file_priv)
{
	struct mtk_drm_private *private = dev->dev_private;
	struct drm_crtc *crtc = private->crtc[0];
	struct mtk_ddp_comp *comp = mtk_ddp_comp_sel_in_cur_crtc_path(
			to_mtk_crtc(crtc), MTK_DISP_CCORR, 0);
	struct mtk_drm_pq_caps_info *pq_info = data;

	if (IS_ERR_OR_NULL(comp))
		return -EFAULT;

	return disp_ccorr_act_get_ccorr_caps(comp, &pq_info->ccorr_caps);
}

static int disp_ccorr_update_dispsys_helper(struct mtk_ddp_comp *comp,
		struct drm_device *dev)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;
	int ret = 0;
	struct mtk_drm_private *private = dev->dev_private;

	// All Support 3*4 matrix on drm architecture
	if ((primary_data->disp_ccorr_number == 1) && (ccorr_data->is_linear == 1))
		ret = mtk_drm_helper_set_opt_by_name(private->helper_opt,
			"MTK_DRM_OPT_PQ_34_COLOR_MATRIX", 0);
	else
		ret = mtk_drm_helper_set_opt_by_name(private->helper_opt,
			"MTK_DRM_OPT_PQ_34_COLOR_MATRIX", 1);

	return ret;
}

static void disp_ccorr_init_data(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_ddp_comp *color_comp;

	if (!ccorr_data->is_right_pipe)
		color_comp = mtk_ddp_comp_sel_in_cur_crtc_path(
				comp->mtk_crtc, MTK_DISP_COLOR, 0);
	else
		color_comp = mtk_ddp_comp_sel_in_dual_pipe(
				comp->mtk_crtc, MTK_DISP_COLOR, 0);
	ccorr_data->color_comp = color_comp;
}

static void disp_ccorr_init_primary_data(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;
	struct mtk_disp_ccorr *companion_data = comp_to_ccorr(ccorr_data->companion);

	if (ccorr_data->is_right_pipe) {
		kfree(ccorr_data->primary_data);
		ccorr_data->primary_data = companion_data->primary_data;
		return;
	}

	init_waitqueue_head(&primary_data->ccorr_get_irq_wq);
	mutex_init(&primary_data->dev_info_lock);
	mutex_init(&primary_data->data_lock);
	primary_data->ccorr_hw_valid = 0;
	primary_data->relay_state = 0x1 << PQ_FEATURE_DEFAULT;
	primary_data->pq_backlight = -1;
	primary_data->pq_panel_nits = -1;
	primary_data->fps = 0;
	primary_data->dirty_flag = 0x0;
}

static int disp_ccorr_update_ccorr_base(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;
	int i;

	if (primary_data->disp_ccorr_caps.ccorr_bit == 12) {
		primary_data->ccorr_offset_base = 1024;
		primary_data->ccorr_max_negative = -2048;
		primary_data->ccorr_max_positive = 2047;
		primary_data->ccorr_fullbit_mask = 0x0fff;
		primary_data->ccorr_offset_mask = 14;
	} else {
		primary_data->ccorr_offset_base = 2048;
		primary_data->ccorr_max_negative = -4096;
		primary_data->ccorr_max_positive = 4095;
		primary_data->ccorr_fullbit_mask = 0x1fff;
		primary_data->ccorr_offset_mask = 13;
	}

	for (i = 0; i < 3; i++) {
		primary_data->disp_ccorr_coef.coef[i][i] = primary_data->ccorr_offset_base;
		primary_data->aosp_matrix.data[i][i] = primary_data->ccorr_offset_base;
		primary_data->pre_aosp_matrix.data[i][i] = primary_data->ccorr_offset_base;
		primary_data->rgb_matrix.data[i][i] = primary_data->ccorr_offset_base;
		primary_data->sb_matrix.data[i][i] = primary_data->ccorr_offset_base;
		primary_data->cm_matrix.data[i][i] = primary_data->ccorr_offset_base;
		primary_data->aosp_matrix_offset[i] = 0;
	}
	primary_data->aosp_matrix.is_data_linear = true;
	primary_data->pre_aosp_matrix.is_data_linear = true;
	primary_data->rgb_matrix.is_data_linear = true;
	primary_data->sb_matrix.is_data_linear = true;
	primary_data->cm_matrix.is_data_linear = true;
	return 0;
}

static void disp_ccorr_get_property_value(struct mtk_ddp_comp *comp, struct device_node *node)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;
	int ret;

	ret = of_property_read_u32(node, "ccorr-bit", &primary_data->disp_ccorr_caps.ccorr_bit);
	if (ret)
		PQPR_ERR("read ccorr_bit failed\n");

	ret = of_property_read_u32(node, "ccorr-num-per-pipe",
			&primary_data->disp_ccorr_caps.ccorr_number);
	if (ret)
		PQPR_ERR("read ccorr_number failed\n");

	ret = of_property_read_u32(node, "ccorr-linear", &(ccorr_data->is_linear));
	if (ret)
		PQPR_ERR("read ccorr-linear failed\n");
	DDPINFO("%s(%s):ccorr_bit:%d,ccorr_number:%d, is_linear: %d\n",
		__func__, mtk_dump_comp_str(comp), primary_data->disp_ccorr_caps.ccorr_bit,
		primary_data->disp_ccorr_caps.ccorr_number, ccorr_data->is_linear);

	primary_data->disp_ccorr_number = primary_data->disp_ccorr_caps.ccorr_number;

	disp_ccorr_update_ccorr_base(comp);
}

static void disp_ccorr_bypass(struct mtk_ddp_comp *comp, int bypass,
	int caller, struct cmdq_pkt *handle)
{
	struct mtk_disp_ccorr *ccorr_data;
	struct mtk_disp_ccorr_primary *primary_data;
	struct mtk_ddp_comp *companion;

	if (comp == NULL) {
		PQPR_ERR("%s, null pointer!", __func__);
		return;
	}

	ccorr_data = comp_to_ccorr(comp);
	primary_data = ccorr_data->primary_data;
	companion = ccorr_data->companion;

	DDPINFO("%s: comp: %s, bypass: %d, caller: %d, relay_state: 0x%x\n",
		__func__, mtk_dump_comp_str(comp), bypass, caller, primary_data->relay_state);

	mutex_lock(&primary_data->data_lock);
	if (bypass) {
		if (primary_data->relay_state == 0) {
			cmdq_pkt_write(handle, comp->cmdq_base,
				comp->regs_pa + DISP_REG_CCORR_CFG, CCORR_RELAY_MODE, CCORR_RELAY_MODE);
			if (comp->mtk_crtc->is_dual_pipe && companion)
				cmdq_pkt_write(handle, companion->cmdq_base,
					companion->regs_pa + DISP_REG_CCORR_CFG, CCORR_RELAY_MODE, CCORR_RELAY_MODE);
		}
		primary_data->relay_state |= (1 << caller);
	} else {
		if (primary_data->relay_state != 0) {
			primary_data->relay_state &= ~(1 << caller);
			if (primary_data->relay_state == 0) {
				cmdq_pkt_write(handle, comp->cmdq_base,
					comp->regs_pa + DISP_REG_CCORR_CFG, 0x0, CCORR_RELAY_MODE);
				if (comp->mtk_crtc->is_dual_pipe && companion)
					cmdq_pkt_write(handle, companion->cmdq_base,
						companion->regs_pa + DISP_REG_CCORR_CFG, 0x0, CCORR_RELAY_MODE);
			}
		}
	}
	mutex_unlock(&primary_data->data_lock);
}

static void disp_ccorr_frame_atomic(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	struct pq_common_data *pq_data = mtk_crtc->pq_data;
	struct mtk_disp_ccorr *ccorr = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr->primary_data;
	struct mtk_ddp_comp *output_comp = NULL;
	unsigned int connector_id = 0;
	int ret = 0;

	if (primary_data->dirty_flag == 0)
		return;

	output_comp = mtk_ddp_comp_request_output(mtk_crtc);
	if (output_comp == NULL) {
		PQPR_ERR("%s: failed to get output_comp!\n", __func__);
		return;
	}

	mtk_drm_trace_begin("%s: 0x%x", mtk_dump_comp_str(comp), primary_data->dirty_flag);

	mtk_ddp_comp_io_cmd(output_comp, NULL, GET_CONNECTOR_ID, &connector_id);

	mutex_lock(&primary_data->data_lock);
	disp_ccorr_write_coef_reg(comp, handle, 0);
	if ((mtk_crtc != NULL) && (mtk_crtc->is_dual_pipe))
		disp_ccorr_write_coef_reg(ccorr->companion, handle, 0);

	if (primary_data->dirty_flag & SET_CCORR)
		primary_data->dirty_flag &= ~SET_CCORR;
	mutex_unlock(&primary_data->data_lock);

	if (primary_data->ccorr_hw_valid == 0) {
		disp_ccorr_bypass(comp, 0, PQ_FEATURE_DEFAULT, handle);
		primary_data->ccorr_hw_valid = 1;
	}

	mtk_drm_trace_end();
}

static int disp_ccorr_io_cmd(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle,
							enum mtk_ddp_io_cmd cmd, void *params)
{
	struct mtk_disp_ccorr *data = comp_to_ccorr(comp);

	switch (cmd) {
	case PQ_FILL_COMP_PIPE_INFO:
	{
		bool *is_right_pipe = &data->is_right_pipe;
		int ret, *path_order = &data->path_order;
		struct mtk_ddp_comp **companion = &data->companion;
		struct mtk_disp_ccorr *companion_data;

		if (atomic_read(&comp->mtk_crtc->pq_data->pipe_info_filled) == 1)
			break;
		ret = disp_pq_helper_fill_comp_pipe_info(comp, path_order, is_right_pipe, companion);
		if (!ret && comp->mtk_crtc->is_dual_pipe && data->companion) {
			companion_data = comp_to_ccorr(data->companion);
			companion_data->path_order = data->path_order;
			companion_data->is_right_pipe = !data->is_right_pipe;
			companion_data->companion = comp;
		}
		disp_ccorr_init_data(comp);
		disp_ccorr_init_primary_data(comp);
		if (comp->mtk_crtc->is_dual_pipe && data->companion) {
			disp_ccorr_init_data(data->companion);
			disp_ccorr_init_primary_data(data->companion);
		}
	}
		break;
	case NOTIFY_MODE_SWITCH:
	{
		if (data->path_order == 0) {
			struct mtk_modeswitch_param *modeswitch_param = (struct mtk_modeswitch_param *)params;

			mutex_lock(&data->primary_data->dev_info_lock);
			data->primary_data->fps = modeswitch_param->fps;
			mutex_unlock(&data->primary_data->dev_info_lock);
			DDPINFO("%s: compId: %d mode switched fps:%d\n",
				__func__, comp->id, modeswitch_param->fps);
		}
	}
		break;
	case GET_PQ_CAPS:
	{
		struct DISP_PQ_CAPS *pq_caps = (struct DISP_PQ_CAPS *)params;
		struct DISP_PQ_HW_CAPS *comp_caps;

		if (data->is_linear == 1)
			comp_caps = &pq_caps->caps[MTK_DISP_PQ_CCORR_LINEAR];
		else
			comp_caps = &pq_caps->caps[MTK_DISP_PQ_CCORR_NONLINEAR];
		comp_caps->valid = 1;
	}
		break;
	case PQ_GET_DEV_INFO:
	{
		struct DEVICE_INFO *dev_info = (struct DEVICE_INFO *)params;

		mutex_lock(&data->primary_data->dev_info_lock);
		dev_info->backlight = data->primary_data->pq_backlight;
		dev_info->panel_nits = data->primary_data->pq_panel_nits;
		dev_info->width = data->primary_data->width;
		dev_info->height = data->primary_data->height;
		dev_info->fps = data->primary_data->fps;
		mutex_unlock(&data->primary_data->dev_info_lock);
		if (comp->mtk_crtc->is_dual_pipe) {
			dev_info->pipe_line_num = 2;
		} else {
			dev_info->pipe_line_num = 1;
		}
	}
		break;
	default:
		break;
	}
	return 0;
}

static int disp_ccorr_ioctl_transact(struct mtk_ddp_comp *comp,
		unsigned int cmd, void *data, unsigned int data_size)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_drm_pq_caps_info *pq_info = NULL;
	int ret = -1;

	if (ccorr_data->is_linear == 0 &&
		cmd != PQ_CCORR_SET_PQ_CAPS &&
		cmd != PQ_CCORR_SET_CCORR)
		return 0;

	switch (cmd) {
	case PQ_CCORR_EVENTCTL:
		ret = disp_ccorr_eventctl(comp, data);
		break;
	case PQ_CCORR_AIBLD_CV_MODE:
		ret = disp_ccorr_act_sbd_cv_mode(comp, data);
		break;
	case PQ_CCORR_GET_PQ_CAPS:
		pq_info = (struct mtk_drm_pq_caps_info *)data;
		ret = disp_ccorr_act_get_ccorr_caps(comp, &pq_info->ccorr_caps);
		break;
	default:
		break;
	}
	return ret;
}

static int disp_ccorr_frame_config(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, unsigned int cmd, void *data, unsigned int data_size)
{
	int ret = -1;

	DDPINFO("%s CMD = %d\n", __func__, cmd);
	switch (cmd) {
	case PQ_CCORR_SET_CCORR:
		if (handle != NULL)
			ret = disp_ccorr_cfg_set_ccorr(comp, handle, data, data_size);
		else
			ret = disp_ccorr_cfg_set_ccorr_v2(comp, data, data_size);
		break;
	default:
		break;
	}
	return ret;
}

static int disp_ccorr_set_partial_update(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *handle, struct mtk_rect partial_roi, unsigned int enable)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	unsigned int full_height = mtk_crtc_get_height_by_comp(__func__,
						&comp->mtk_crtc->base, comp, true);
	unsigned int top_overhead_v, bot_overhead_v;

	DDPDBG("%s, %s set partial update, height:%d, enable:%d\n",
			__func__, mtk_dump_comp_str(comp), partial_roi.height, enable);

	ccorr_data->set_partial_update = enable;
	ccorr_data->roi_height = partial_roi.height;
	top_overhead_v = (!comp->mtk_crtc->tile_overhead_v.top_overhead_v)
				? 0 : ccorr_data->tile_overhead_v.top_overhead_v;
	bot_overhead_v = (!comp->mtk_crtc->tile_overhead_v.bot_overhead_v)
				? 0 : ccorr_data->tile_overhead_v.bot_overhead_v;

	DDPDBG("%s, %s overhead_v T:%d overhead_v B:%d\n",
			__func__, mtk_dump_comp_str(comp), top_overhead_v, bot_overhead_v);

	if (ccorr_data->set_partial_update == MTK_PARTIAL_UPDATE_SISO) {
		cmdq_pkt_write(handle, comp->cmdq_base,
				comp->regs_pa + DISP_REG_CCORR_SIZE,
				ccorr_data->roi_height + top_overhead_v + bot_overhead_v, 0x1fff);
	} else {
		cmdq_pkt_write(handle, comp->cmdq_base,
				comp->regs_pa + DISP_REG_CCORR_SIZE,
				full_height, 0x1fff);
	}

	return 0;
}

static void disp_ccorr_config_overhead(struct mtk_ddp_comp *comp,
	struct mtk_ddp_config *cfg)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);

	DDPINFO("line: %d\n", __LINE__);

	if (cfg->tile_overhead.is_support) {
		/*set component overhead*/
		if (!ccorr_data->is_right_pipe) {
			ccorr_data->tile_overhead.comp_overhead = 0;
			/*add component overhead on total overhead*/
			cfg->tile_overhead.left_overhead +=
				ccorr_data->tile_overhead.comp_overhead;
			cfg->tile_overhead.left_in_width +=
				ccorr_data->tile_overhead.comp_overhead;
			/*copy from total overhead info*/
			ccorr_data->tile_overhead.in_width =
				cfg->tile_overhead.left_in_width;
			ccorr_data->tile_overhead.overhead =
				cfg->tile_overhead.left_overhead;
		} else {
			ccorr_data->tile_overhead.comp_overhead = 0;
			/*add component overhead on total overhead*/
			cfg->tile_overhead.right_overhead +=
				ccorr_data->tile_overhead.comp_overhead;
			cfg->tile_overhead.right_in_width +=
				ccorr_data->tile_overhead.comp_overhead;
			/*copy from total overhead info*/
			ccorr_data->tile_overhead.in_width =
				cfg->tile_overhead.right_in_width;
			ccorr_data->tile_overhead.overhead =
				cfg->tile_overhead.right_overhead;
		}
	}
}

static void disp_ccorr_config_overhead_v(struct mtk_ddp_comp *comp,
	struct total_tile_overhead_v  *tile_overhead_v)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);

	DDPDBG("line: %d\n", __LINE__);

	/*set component overhead*/
	ccorr_data->tile_overhead_v.comp_overhead_v = 0;
	/*add component overhead on total overhead*/
	tile_overhead_v->top_overhead_v +=
		ccorr_data->tile_overhead_v.comp_overhead_v;
	tile_overhead_v->bot_overhead_v +=
		ccorr_data->tile_overhead_v.comp_overhead_v;
	/*copy from total overhead info*/
	ccorr_data->tile_overhead_v.top_overhead_v = tile_overhead_v->top_overhead_v;
	ccorr_data->tile_overhead_v.bot_overhead_v = tile_overhead_v->bot_overhead_v;
}

static void disp_ccorr_config(struct mtk_ddp_comp *comp,
			     struct mtk_ddp_config *cfg,
			     struct cmdq_pkt *handle)
{
	unsigned int width;
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;
	unsigned int top_overhead_v, bot_overhead_v;

	mutex_lock(&primary_data->dev_info_lock);
	primary_data->width = cfg->w;
	primary_data->height = cfg->h;
	mutex_unlock(&primary_data->dev_info_lock);
	if (comp->mtk_crtc->is_dual_pipe && cfg->tile_overhead.is_support) {
		width = ccorr_data->tile_overhead.in_width;
	} else {
		if (comp->mtk_crtc->is_dual_pipe)
			width = cfg->w / 2;
		else
			width = cfg->w;
	}

	DDPINFO("%s, compId: %d\n", __func__, comp->id);

	if (cfg->source_bpc == 8)
		primary_data->ccorr_8bit_switch = 1;
	else if (cfg->source_bpc == 10)
		primary_data->ccorr_8bit_switch = 0;
	else
		DDPINFO("Disp CCORR's bit is : %u\n", cfg->bpc);

	cmdq_pkt_write(handle, comp->cmdq_base,
				comp->regs_pa + DISP_REG_CCORR_CFG,
				primary_data->ccorr_8bit_switch << 10, 0x1 << 10);
	if (ccorr_data->set_partial_update != MTK_PARTIAL_UPDATE_SISO)
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + DISP_REG_CCORR_SIZE,
			(width << 16) | cfg->h, ~0);
	else {
		top_overhead_v = (!comp->mtk_crtc->tile_overhead_v.top_overhead_v)
					? 0 : ccorr_data->tile_overhead_v.top_overhead_v;
		bot_overhead_v = (!comp->mtk_crtc->tile_overhead_v.bot_overhead_v)
					? 0 : ccorr_data->tile_overhead_v.bot_overhead_v;
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + DISP_REG_CCORR_SIZE,
			(width << 16) | (ccorr_data->roi_height + top_overhead_v + bot_overhead_v), ~0);
	}

	/* Bypass shadow register*/
	if (ccorr_data->data->need_bypass_shadow)
		cmdq_pkt_write(handle, comp->cmdq_base,
			       comp->regs_pa + DISP_REG_CCORR_SHADOW, 0x1 << 2, 0x1 << 2);
	else
		cmdq_pkt_write(handle, comp->cmdq_base,
			       comp->regs_pa + DISP_REG_CCORR_SHADOW, 0x0 << 2, 0x1 << 2);

	DDPINFO("%s, compId: %d, ccorr_hw_valid: %d\n", __func__, comp->id, primary_data->ccorr_hw_valid);

	mutex_lock(&primary_data->data_lock);
	if (primary_data->ccorr_hw_valid == 1) {
		primary_data->disp_ccorr_without_gamma = CCORR_INVERSE_GAMMA;
		if (ccorr_data->is_linear != 1)
			primary_data->disp_ccorr_without_gamma = CCORR_BYPASS_GAMMA;

		disp_ccorr_write_coef_reg(comp, handle, 0);
	}

	if (primary_data->relay_state != 0)
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + DISP_REG_CCORR_CFG, 0x3, (0x1 << 1) | CCORR_RELAY_MODE);
	mutex_unlock(&primary_data->data_lock);
}

static void disp_ccorr_first_cfg(struct mtk_ddp_comp *comp,
	       struct mtk_ddp_config *cfg, struct cmdq_pkt *handle)
{
	struct drm_display_mode *mode;
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);

	if (comp->id == DDP_COMPONENT_CCORR0) {
		mode = mtk_crtc_get_display_mode_by_comp(__func__, &mtk_crtc->base, comp, false);
		if ((mode != NULL) && (ccorr_data != NULL)) {
			ccorr_data->primary_data->fps = drm_mode_vrefresh(mode);
			DDPINFO("%s: first config set fps: %d\n", __func__, ccorr_data->primary_data->fps);
		}
	}

	disp_ccorr_config(comp, cfg, handle);
}

static void disp_ccorr_start(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	cmdq_pkt_write(handle, comp->cmdq_base,
		       comp->regs_pa + DISP_REG_CCORR_EN, 0x1, 0x1);
}

static void disp_ccorr_prepare(struct mtk_ddp_comp *comp)
{
	DDPINFO("%s, comp: %s\n", __func__, mtk_dump_comp_str(comp));
	mtk_ddp_comp_clk_prepare(comp);
}

static void disp_ccorr_unprepare(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_ccorr *ccorr_data = comp_to_ccorr(comp);
	struct mtk_disp_ccorr_primary *primary_data = ccorr_data->primary_data;

	DDPINFO("%s, comp: %s\n", __func__, mtk_dump_comp_str(comp));

	wake_up_interruptible(&primary_data->ccorr_get_irq_wq); // wake up who's waiting isr
	mtk_ddp_comp_clk_unprepare(comp);
}

static int disp_ccorr_bind(struct device *dev, struct device *master,
			       void *data)
{
	struct mtk_disp_ccorr *priv = dev_get_drvdata(dev);
	struct drm_device *drm_dev = data;
	int ret;

	DDPINFO("%s\n", __func__);
	if (!g_drm_dev)
		g_drm_dev = drm_dev;

	ret = mtk_ddp_comp_register(drm_dev, &priv->ddp_comp);
	if (ret < 0) {
		dev_err(dev, "Failed to register component %s: %d\n",
			dev->of_node->full_name, ret);
		return ret;
	}

	disp_ccorr_update_dispsys_helper(&priv->ddp_comp, drm_dev);
	return 0;
}

static void disp_ccorr_unbind(struct device *dev, struct device *master,
				  void *data)
{
	struct mtk_disp_ccorr *priv = dev_get_drvdata(dev);
	struct drm_device *drm_dev = data;

	mtk_ddp_comp_unregister(drm_dev, &priv->ddp_comp);
}

static const struct mtk_ddp_comp_funcs mtk_disp_ccorr_funcs = {
	.config = disp_ccorr_config,
	.first_cfg = disp_ccorr_first_cfg,
	.start = disp_ccorr_start,
	.bypass = disp_ccorr_bypass,
	.io_cmd = disp_ccorr_io_cmd,
	.prepare = disp_ccorr_prepare,
	.unprepare = disp_ccorr_unprepare,
	.config_overhead = disp_ccorr_config_overhead,
	.config_overhead_v = disp_ccorr_config_overhead_v,
	.pq_frame_config = disp_ccorr_frame_config,
	.mutex_sof_irq = disp_ccorr_on_start_of_frame,
	.pq_ioctl_transact = disp_ccorr_ioctl_transact,
	.partial_update = disp_ccorr_set_partial_update,
	.pq_frame_atomic = disp_ccorr_frame_atomic,
};

static const struct component_ops mtk_disp_ccorr_component_ops = {
	.bind	= disp_ccorr_bind,
	.unbind = disp_ccorr_unbind,
};

static int disp_ccorr_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mtk_disp_ccorr *priv;
	enum mtk_ddp_comp_id comp_id;
	int ret = -1;

	DDPINFO("%s+\n", __func__);

	priv = devm_kzalloc(dev, sizeof(*priv), GFP_KERNEL);
	if (priv == NULL)
		goto error_dev_init;

	priv->primary_data = kzalloc(sizeof(*priv->primary_data), GFP_KERNEL);
	if (priv->primary_data == NULL) {
		ret = -ENOMEM;
		PQPR_ERR("Failed to alloc primary_data %d\n", ret);
		goto error_dev_init;
	}

	comp_id = mtk_ddp_comp_get_id(dev->of_node, MTK_DISP_CCORR);
	if ((int)comp_id < 0) {
		PQPR_ERR("Failed to identify by alias: %d\n", comp_id);
		ret = (int)comp_id;
		goto error_primary;
	}

	priv->primary_data->disp_ccorr_caps.ccorr_bit = 12;
	priv->primary_data->disp_ccorr_caps.ccorr_number = 1;
	disp_ccorr_get_property_value(&priv->ddp_comp, dev->of_node);

	ret = mtk_ddp_comp_init(dev, dev->of_node, &priv->ddp_comp, comp_id,
				&mtk_disp_ccorr_funcs);
	if (ret != 0) {
		PQPR_ERR("Failed to initialize component: %d\n", ret);
		goto error_primary;
	}

	priv->data = of_device_get_match_data(dev);

	platform_set_drvdata(pdev, priv);

	mtk_ddp_comp_pm_enable(&priv->ddp_comp);

	ret = component_add(dev, &mtk_disp_ccorr_component_ops);
	if (ret != 0) {
		dev_err(dev, "Failed to add component: %d\n", ret);
		mtk_ddp_comp_pm_disable(&priv->ddp_comp);
	}

#ifdef CONFIG_LEDS_BRIGHTNESS_CHANGED
	if (comp_id == DDP_COMPONENT_CCORR0)
		mtk_leds_register_notifier(&leds_init_notifier);
#endif
	DDPMSG("%s- %d\n", __func__, comp_id);

error_primary:
	if (ret < 0)
		kfree(priv->primary_data);
error_dev_init:
	if (ret < 0)
		devm_kfree(dev, priv);

	return ret;
}

static void disp_ccorr_remove(struct platform_device *pdev)
{
	struct mtk_disp_ccorr *priv = dev_get_drvdata(&pdev->dev);

	component_del(&pdev->dev, &mtk_disp_ccorr_component_ops);
	DDPMSG("%s-\n", __func__);
	mtk_ddp_comp_pm_disable(&priv->ddp_comp);

#ifdef CONFIG_LEDS_BRIGHTNESS_CHANGED
	if (priv->ddp_comp.id == DDP_COMPONENT_CCORR0)
		mtk_leds_unregister_notifier(&leds_init_notifier);
#endif
}

static const struct mtk_disp_ccorr_data mt6768_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = false,
};

static const struct mtk_disp_ccorr_data mt6761_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = false,
};

static const struct mtk_disp_ccorr_data mt6765_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = true,
};

static const struct mtk_disp_ccorr_data mt6885_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = false,
};

static const struct mtk_disp_ccorr_data mt6877_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = true,
};

static const struct mtk_disp_ccorr_data mt6853_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = true,
};

static const struct mtk_disp_ccorr_data mt6833_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = true,
};

static const struct mtk_disp_ccorr_data mt6781_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = true,
};

static const struct mtk_disp_ccorr_data mt6983_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = true,
};

static const struct mtk_disp_ccorr_data mt6895_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = true,
};

static const struct mtk_disp_ccorr_data mt6879_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = true,
};

static const struct mtk_disp_ccorr_data mt6985_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = true,
};

static const struct mtk_disp_ccorr_data mt6897_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = true,
};

static const struct mtk_disp_ccorr_data mt6886_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = true,
};

static const struct mtk_disp_ccorr_data mt6989_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = true,
};

static const struct mtk_disp_ccorr_data mt6878_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = true,
};

static const struct mtk_disp_ccorr_data mt6991_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = true,
};

static const struct mtk_disp_ccorr_data mt6993_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = true,
};

static const struct mtk_disp_ccorr_data mt6855_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = true,
};

static const struct mtk_disp_ccorr_data mt6995_ccorr_driver_data = {
	.support_shadow     = false,
	.need_bypass_shadow = true,
};

static const struct of_device_id mtk_disp_ccorr_driver_dt_match[] = {
	{ .compatible = "mediatek,mt6761-disp-ccorr",
	  .data = &mt6761_ccorr_driver_data},
	{ .compatible = "mediatek,mt6765-disp-ccorr",
	  .data = &mt6765_ccorr_driver_data},
	{ .compatible = "mediatek,mt6768-disp-ccorr",
	  .data = &mt6768_ccorr_driver_data},
	{ .compatible = "mediatek,mt6885-disp-ccorr",
	  .data = &mt6885_ccorr_driver_data},
	{ .compatible = "mediatek,mt6877-disp-ccorr",
	  .data = &mt6877_ccorr_driver_data},
	{ .compatible = "mediatek,mt6853-disp-ccorr",
	  .data = &mt6853_ccorr_driver_data},
	{ .compatible = "mediatek,mt6833-disp-ccorr",
	  .data = &mt6833_ccorr_driver_data},
	{ .compatible = "mediatek,mt6781-disp-ccorr",
	  .data = &mt6781_ccorr_driver_data},
	{ .compatible = "mediatek,mt6983-disp-ccorr",
	  .data = &mt6983_ccorr_driver_data},
	{ .compatible = "mediatek,mt6895-disp-ccorr",
	  .data = &mt6895_ccorr_driver_data},
	{ .compatible = "mediatek,mt6789-disp-ccorr",
	  .data = &mt6789_ccorr_driver_data},
	{ .compatible = "mediatek,mt6855-disp-ccorr",
	  .data = &mt6855_ccorr_driver_data},
	{ .compatible = "mediatek,mt6879-disp-ccorr",
	  .data = &mt6879_ccorr_driver_data},
	{ .compatible = "mediatek,mt6985-disp-ccorr",
	  .data = &mt6985_ccorr_driver_data},
	{ .compatible = "mediatek,mt6886-disp-ccorr",
	  .data = &mt6886_ccorr_driver_data},
	{ .compatible = "mediatek,mt6835-disp-ccorr",
	  .data = &mt6835_ccorr_driver_data},
	{ .compatible = "mediatek,mt6897-disp-ccorr",
	  .data = &mt6897_ccorr_driver_data},
	{ .compatible = "mediatek,mt6989-disp-ccorr",
	  .data = &mt6989_ccorr_driver_data},
	{ .compatible = "mediatek,mt6878-disp-ccorr",
	  .data = &mt6878_ccorr_driver_data},
	{ .compatible = "mediatek,mt6991-disp-ccorr",
	  .data = &mt6991_ccorr_driver_data},
	{ .compatible = "mediatek,mt6993-disp-ccorr",
	  .data = &mt6993_ccorr_driver_data},
	{ .compatible = "mediatek,mt6995-disp-ccorr",
	  .data = &mt6995_ccorr_driver_data},
	{},
};

MODULE_DEVICE_TABLE(of, mtk_disp_ccorr_driver_dt_match);

struct platform_driver mtk_disp_ccorr_driver = {
	.probe = disp_ccorr_probe,
	.remove = disp_ccorr_remove,
	.driver = {

			.name = "mediatek-disp-ccorr",
			.owner = THIS_MODULE,
			.of_match_table = mtk_disp_ccorr_driver_dt_match,
		},
};

void disp_ccorr_dump(struct mtk_ddp_comp *comp)
{
	void __iomem *baddr = comp->regs;

	if (!baddr) {
		DDPDUMP("%s, %s is NULL!\n", __func__, mtk_dump_comp_str(comp));
		return;
	}

	DDPDUMP("== %s REGS:0x%llx ==\n", mtk_dump_comp_str(comp), comp->regs_pa);
	mtk_cust_dump_reg(baddr, 0x0, 0x20, 0x30, -1);
	mtk_cust_dump_reg(baddr, 0x24, 0x28, -1, -1);
}

void disp_ccorr_regdump(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_ccorr *ccorr = comp_to_ccorr(comp);
	void __iomem *baddr = comp->regs;
	bool isDualPQ = comp->mtk_crtc->is_dual_pipe;
	int k;

	DDPDUMP("== %s REGS:0x%llx ==\n", mtk_dump_comp_str(comp),
			comp->regs_pa);
	DDPDUMP("== %s RELAY_STATE: 0x%x ==\n", mtk_dump_comp_str(comp),
			ccorr->primary_data->relay_state);
	DDPDUMP("[%s REGS Start Dump]\n", mtk_dump_comp_str(comp));
	for (k = 0; k <= 0x110; k += 16) {
		DDPDUMP("0x%04x: 0x%08x 0x%08x 0x%08x 0x%08x\n", k,
			readl(baddr + k),
			readl(baddr + k + 0x4),
			readl(baddr + k + 0x8),
			readl(baddr + k + 0xc));
	}
	DDPDUMP("[%s REGS End Dump]\n", mtk_dump_comp_str(comp));
	if (isDualPQ && ccorr->companion) {
		baddr = ccorr->companion->regs;
		DDPDUMP("== %s REGS:0x%llx ==\n", mtk_dump_comp_str(ccorr->companion),
				ccorr->companion->regs_pa);
		DDPDUMP("[%s REGS Start Dump]\n", mtk_dump_comp_str(ccorr->companion));
		for (k = 0; k < 0x110; k += 16) {
			DDPDUMP("0x%04x: 0x%08x 0x%08x 0x%08x 0x%08x\n", k,
				readl(baddr + k),
				readl(baddr + k + 0x4),
				readl(baddr + k + 0x8),
				readl(baddr + k + 0xc));
		}
		DDPDUMP("[%s REGS End Dump]\n", mtk_dump_comp_str(ccorr->companion));
	}
}

void disp_ccorr_dump_status(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_ccorr *ccorr_data;
	struct mtk_disp_ccorr_primary *primary_data;
	u32 value;

	if (!comp || !comp->regs) {
		DDPPR_ERR("%s: invalid comp\n", __func__);
		return;
	}

	ccorr_data = comp_to_ccorr(comp);
	primary_data = ccorr_data->primary_data;

	DDPDUMP("====== CCORR%d Status Dump ======\n", comp->id);

	disp_ccorr_regdump(comp);

	DDPDUMP("--- CCORR Component State ---\n");
	DDPDUMP("  is_right_pipe=%d, path_order=%d\n",
		ccorr_data->is_right_pipe, ccorr_data->path_order);
	DDPDUMP("  is_linear=%d, bypass_color=%d\n",
		ccorr_data->is_linear, ccorr_data->bypass_color);
	DDPDUMP("  set_partial_update=%u, roi_height=%u\n",
		ccorr_data->set_partial_update, ccorr_data->roi_height);

	if (primary_data) {
		DDPDUMP("--- CCORR Primary Data (SW State) ---\n");
		DDPDUMP("  relay_state=0x%x\n", primary_data->relay_state);
		DDPDUMP("  ccorr_8bit_switch=%u\n", primary_data->ccorr_8bit_switch);
		DDPDUMP("  ccorr_offset_base=%d, ccorr_max_negative=%d, ccorr_max_positive=%d\n",
			primary_data->ccorr_offset_base,
			primary_data->ccorr_max_negative,
			primary_data->ccorr_max_positive);
		DDPDUMP("  ccorr_fullbit_mask=0x%x, ccorr_offset_mask=0x%x\n",
			primary_data->ccorr_fullbit_mask,
			primary_data->ccorr_offset_mask);
		DDPDUMP("  disp_ccorr_number=%u\n", primary_data->disp_ccorr_number);
		DDPDUMP("  sbd_on=%d\n", primary_data->sbd_on);
		DDPDUMP("  ccorr_irq_en=%d, ccorr_get_irq=%d\n",
			atomic_read(&primary_data->ccorr_irq_en),
			atomic_read(&primary_data->ccorr_get_irq));
		DDPDUMP("  ccorr_is_init_valid=%d\n",
			atomic_read(&primary_data->ccorr_is_init_valid));
		DDPDUMP("  disp_ccorr_without_gamma=%d\n",
			primary_data->disp_ccorr_without_gamma);
		DDPDUMP("  ccorr_hw_valid=%u, dirty_flag=0x%x\n",
			primary_data->ccorr_hw_valid, primary_data->dirty_flag);
		DDPDUMP("  width=%d, height=%d\n", primary_data->width, primary_data->height);
		DDPDUMP("  pq_backlight=%d, pq_panel_nits=%d\n",
			primary_data->pq_backlight, primary_data->pq_panel_nits);
		DDPDUMP("  fps=%u, led_type=%u\n", primary_data->fps, primary_data->led_type);
	}

	DDPDUMP("====== CCORR%d Dump End ======\n", comp->id);
}

unsigned int disp_ccorr_bypass_info(struct mtk_drm_crtc *mtk_crtc)
{
	struct mtk_ddp_comp *comp;
	struct mtk_disp_ccorr *ccorr_data;

	comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_CCORR, 0);
	if (!comp) {
		PQPR_ERR("%s, comp is null!\n", __func__);
		return 1;
	}
	ccorr_data = comp_to_ccorr(comp);

	return ccorr_data->primary_data->relay_state != 0 ? 1 : 0;
}
