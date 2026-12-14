// SPDX-License-Identifier: GPL-2.0
// Copyright (c) 2019 MediaTek Inc.


#include <asm-generic/errno-base.h>
#include <linux/atomic.h>
#include <linux/platform_device.h>
#include <linux/of.h>

#include "adaptor-core.h"
#include "adaptor-core-aov.h"
#include "adaptor-core-aov-ut.h"
#include "kd_imgsensor_define_v4l2.h"


atomic_t sensor_count = ATOMIC_INIT(0);

static struct adaptor_core_aov_global_sensor_ctx {
	struct adaptor_ctx *adaptor_ctxs[MAX_ADAPTOR_CORE_SUPPORT_SENSOR_NUM];
}g_aov_sensor_ctx;


int adaptor_core_aov_init(void)
{
	memset(&g_aov_sensor_ctx, 0, sizeof(struct adaptor_core_aov_global_sensor_ctx));
	return 0;
}

int adaptor_core_aov_register_sensor_ctx(struct adaptor_ctx *ctx)
{
	unsigned int idx = atomic_read(&sensor_count);

	if (unlikely(ctx == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("ctx is NULL\n");
		return -EFAULT;
	}

	if (idx >= MAX_ADAPTOR_CORE_SUPPORT_SENSOR_NUM) {
		ADAPTOR_DRV_CORE_LOG_ERR("idx %d is exceed boundary %d\n",
			idx, MAX_ADAPTOR_CORE_SUPPORT_SENSOR_NUM);

		return -EFAULT;
	}

	g_aov_sensor_ctx.adaptor_ctxs[idx] = ctx;
	atomic_inc(&sensor_count);

	return 0;
};

static unsigned int adaptor_core_aov_get_readout_time_us(const struct adaptor_ctx *pctx,
	u32 mode_id)
{
	unsigned int readout_time_us = 0;
	union feature_para para = {0};
	u32 len = 0;

	para.u64[0] = mode_id;
	subdrv_call(((struct adaptor_ctx *)pctx), feature_control,
		SENSOR_FEATURE_GET_READOUT_BY_SCENARIO,
		para.u8, &len);

	readout_time_us = (unsigned int)para.u64[1] / 1000;

	return readout_time_us;
}

static int adaptor_core_aov_copy_aov_pwr_info(const struct adaptor_ctx *pctx,
	struct aov_sensor_global_info *aov_sensor_info)
{
	int i;

	if (unlikely(pctx == NULL || pctx->subdrv == NULL || pctx->subdrv->aov_pw_seq == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("pctx is NULL\n");
		return -EFAULT;
	}

	if (unlikely(aov_sensor_info == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("aov_sensor_info is NULL\n");
		return -EFAULT;
	}

	if (unlikely(pctx->subdrv->aov_pw_seq_cnt > MAX_AOV_SUPPORT_SENSOR_PW_SEQ_NUM)) {
		ADAPTOR_DRV_CORE_LOG_ERR("aov_pw_seq_cnt %d is exceed the max support num %d\n",
			pctx->subdrv->aov_pw_seq_cnt, MAX_AOV_SUPPORT_SENSOR_PW_SEQ_NUM);
		return -EFAULT;
	}

	memcpy(&aov_sensor_info->aov_pw_seq.seq,
		pctx->subdrv->aov_pw_seq,
		sizeof(struct subdrv_pw_seq_entry) * pctx->subdrv->aov_pw_seq_cnt);

	aov_sensor_info->aov_pw_seq.pw_seq_num = pctx->subdrv->aov_pw_seq_cnt;


	for (i = 0; i < aov_sensor_info->aov_pw_seq.pw_seq_num; i++)
		ADAPTOR_DRV_CORE_LOG_MSG("[%d] id %d, max %d, min %d, delay %d\n",
			i,
			aov_sensor_info->aov_pw_seq.seq[i].id,
			aov_sensor_info->aov_pw_seq.seq[i].val.para1,
			aov_sensor_info->aov_pw_seq.seq[i].val.para2,
			aov_sensor_info->aov_pw_seq.seq[i].delay);

	return 0;
}

static int adaptor_core_aov_copy_init_table_with_multi_table(
	struct init_setting_table *aov_info_init_info, const struct subdrv_static_ctx *ap_ctx)
{
	void *src_ptr;
	u32 size;
	u32 size_acc = 0;
	u8 i;

	if (unlikely(aov_info_init_info == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("aov_info_init_info is NULL\n");
		return -EFAULT;
	}

	if (unlikely(ap_ctx == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("ap_ctx is NULL\n");
		return -EFAULT;
	}

	aov_info_init_info->init_setting_version = INIT_SETTING_VER_2;

	for (i = 0; i < ap_ctx->init_setting_table_v2_cnt; i++) {
		void *scp_init_table_ptr;
		struct init_buffer_info *buf_info;

		src_ptr = ap_ctx->init_setting_table_v2[i].setting_table;
		size = ap_ctx->init_setting_table_v2[i].setting_table_len;

		if (unlikely(src_ptr == NULL)) {
			ADAPTOR_DRV_CORE_LOG_ERR("src_ptr is NULL)\n");
			return -EFAULT;
		}

		if (i >= MAX_AOV_SENSOR_INIT_SECTION) {
			ADAPTOR_DRV_CORE_LOG_ERR("i %d is exceed max range %d)\n",
				i, MAX_AOV_SENSOR_INIT_SECTION);
			return -EFAULT;
		}

		buf_info = &aov_info_init_info->v2[i].buf_info;

		if (unlikely(buf_info == NULL)) {
			ADAPTOR_DRV_CORE_LOG_ERR("buf_info is NULL)\n");
			return -EFAULT;
		}

		if (size == 0) {
			ADAPTOR_DRV_CORE_LOG_ERR("size %u, is NULL)\n", size);
			return -EFAULT;
		}

		buf_info->idx_start = size_acc;
		size_acc += size;
		buf_info->idx_end = size_acc - 1;

		if (buf_info->idx_start >= MAX_AOV_SENSOR_INIT_ARRAY_SIZE) {
			ADAPTOR_DRV_CORE_LOG_ERR("idx_start %u, is exceed max buf size %d\n",
				buf_info->idx_start, MAX_AOV_SENSOR_INIT_ARRAY_SIZE);
			return -EFAULT;
		}

		scp_init_table_ptr = &aov_info_init_info->setting_table[buf_info->idx_start];

		if (unlikely(scp_init_table_ptr == NULL)) {
			ADAPTOR_DRV_CORE_LOG_ERR("scp_init_table_ptr is NULL)\n");
			return -EFAULT;
		}

		if (size_acc > MAX_AOV_SENSOR_INIT_ARRAY_SIZE) {
			ADAPTOR_DRV_CORE_LOG_ERR("size %u, is exceed max support size %d\n",
				size_acc, MAX_AOV_SENSOR_INIT_ARRAY_SIZE);
			return -EFAULT;
		}

		memcpy(scp_init_table_ptr, src_ptr, sizeof(u16) * size);


		ADAPTOR_DRV_CORE_LOG_ERR(" init setting section %d copy to buf_range(%u to %u) size %u, copy done\n",
			i, buf_info->idx_start, buf_info->idx_end, size);

		aov_info_init_info->v2[i].i2c_transfer_tlb_data_type =
			ap_ctx->init_setting_table_v2[i].i2c_transfer_tlb_data_type;

		aov_info_init_info->v2[i].setting_table_len =
			ap_ctx->init_setting_table_v2[i].setting_table_len;

		aov_info_init_info->v2[i].delay =
			ap_ctx->init_setting_table_v2[i].delay;
	}
	return 0;
}

static int adaptor_core_aov_copy_init_table_with_single_table(
	struct init_setting_table *aov_info_init_info, const struct subdrv_static_ctx *ap_ctx)
{
	void *src_ptr;
	u32 size;

	if (unlikely(aov_info_init_info == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("aov_info_init_info is NULL\n");
		return -EFAULT;
	}

	if (unlikely(ap_ctx == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("ap_ctx is NULL\n");
		return -EFAULT;
	}

	if (ap_ctx->init_setting_table_v2_cnt == 0) {
		ADAPTOR_DRV_CORE_LOG_ERR("init_setting_table_v2_cnt is NULL\n");
		return -EFAULT;
	}

	src_ptr = ap_ctx->init_setting_table_v2[0].setting_table;
	size = ap_ctx->init_setting_table_v2[0].setting_table_len;

	if (size > MAX_AOV_SENSOR_INIT_ARRAY_SIZE || size == 0) {
		ADAPTOR_DRV_CORE_LOG_ERR("size %u, is exceed max support size %d / or is NULL)\n",
			size, MAX_AOV_SENSOR_INIT_ARRAY_SIZE);
		return -EFAULT;
	}

	memcpy(aov_info_init_info->setting_table, src_ptr, sizeof(u16) * size);

	aov_info_init_info->init_setting_version = INIT_SETTING_VER_1;

	aov_info_init_info->v1.i2c_transfer_tlb_data_type =
		ap_ctx->init_setting_table_v2[0].i2c_transfer_tlb_data_type;

	aov_info_init_info->v1.setting_table_len =
		ap_ctx->init_setting_table_v2[0].setting_table_len;

	aov_info_init_info->v1.delay =
		ap_ctx->init_setting_table_v2[0].delay;

	return 0;
}

static int adaptor_core_aov_copy_ana_gain_table(const struct adaptor_ctx *pctx,
	struct aov_sensor_global_info *aov_sensor_info)
{
	u32 table_size = 0;
	u32 *gain_table = pctx->subctx.s_ctx.ana_gain_table;

	if (gain_table == NULL) {
		ADAPTOR_DRV_CORE_LOG_ERR("ana_gain_table is NULL\n");
		return -EFAULT;
	}

	table_size = (pctx->subctx.s_ctx.ana_gain_table_size > (MAX_AOV_SENSOR_ANA_GAIN_TABLE_SIZE * sizeof(u32))) ?
		(MAX_AOV_SENSOR_ANA_GAIN_TABLE_SIZE * sizeof(u32)) :
		(pctx->subctx.s_ctx.ana_gain_table_size);

	memcpy(aov_sensor_info->ana_gain_table, (void *)gain_table, table_size);
	aov_sensor_info->ana_gain_table_size = table_size;

	return 0;
};

static int adaptor_core_aov_copy_aov_sensor_global_info(const struct adaptor_ctx *pctx,
	struct aov_sensor_global_info *aov_sensor_info)
{
	int ret = 0;

	if (unlikely(pctx == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("pctx is NULL\n");
		return -EFAULT;
	}

	if (unlikely(aov_sensor_info == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("aov_sensor_info is NULL\n");
		return -EFAULT;
	}
	aov_sensor_info->sensor_idx = pctx->idx;
	aov_sensor_info->sensor_id = pctx->subctx.s_ctx.sensor_id;
	aov_sensor_info->i2c_burst_write_support  = pctx->subctx.s_ctx.i2c_burst_write_support;
	aov_sensor_info->i2c_transfer_data_type = pctx->subctx.s_ctx.i2c_transfer_data_type;
	aov_sensor_info->mirror = pctx->subctx.s_ctx.mirror;
	aov_sensor_info->mipi_sensor_type = pctx->subctx.s_ctx.mipi_sensor_type;
	aov_sensor_info->mipi_lane_num = pctx->subctx.s_ctx.mipi_lane_num;
	aov_sensor_info->ob_pedestal = pctx->subctx.s_ctx.ob_pedestal;
	aov_sensor_info->sensor_output_dataformat = pctx->subctx.s_ctx.sensor_output_dataformat;
	aov_sensor_info->ana_gain_def = pctx->subctx.s_ctx.ana_gain_def;
	aov_sensor_info->ana_gain_min = pctx->subctx.s_ctx.ana_gain_min;
	aov_sensor_info->ana_gain_max = pctx->subctx.s_ctx.ana_gain_max;
	aov_sensor_info->ana_gain_step = pctx->subctx.s_ctx.ana_gain_step;
	aov_sensor_info->ana_gain_type = pctx->subctx.s_ctx.ana_gain_type;
	aov_sensor_info->tuning_iso_base = pctx->subctx.s_ctx.tuning_iso_base;
	aov_sensor_info->exposure_def = pctx->subctx.s_ctx.exposure_def;
	aov_sensor_info->exposure_min = pctx->subctx.s_ctx.exposure_min;
	aov_sensor_info->exposure_max = pctx->subctx.s_ctx.exposure_max;
	aov_sensor_info->exposure_step = pctx->subctx.s_ctx.exposure_step;
	aov_sensor_info->exposure_margin = pctx->subctx.s_ctx.exposure_margin;
	aov_sensor_info->dig_gain_min = pctx->subctx.s_ctx.dig_gain_min;
	aov_sensor_info->dig_gain_max = pctx->subctx.s_ctx.dig_gain_max;
	aov_sensor_info->dig_gain_step = pctx->subctx.s_ctx.dig_gain_step;
	aov_sensor_info->frame_length_max = pctx->subctx.s_ctx.frame_length_max;
	aov_sensor_info->frame_length_max_without_lshift = pctx->subctx.s_ctx.frame_length_max_without_lshift;
	aov_sensor_info->ae_effective_frame = pctx->subctx.s_ctx.ae_effective_frame;
	aov_sensor_info->frame_time_delay_frame = pctx->subctx.s_ctx.frame_time_delay_frame;
	aov_sensor_info->temperature_support = pctx->subctx.s_ctx.temperature_support;
	aov_sensor_info->fll_lshift_max = pctx->subctx.s_ctx.fll_lshift_max;
	aov_sensor_info->cit_lshift_max = pctx->subctx.s_ctx.cit_lshift_max;
	aov_sensor_info->reg_addr_stream = pctx->subctx.s_ctx.reg_addr_stream;
	aov_sensor_info->reg_addr_mirror_flip = pctx->subctx.s_ctx.reg_addr_mirror_flip;
	aov_sensor_info->reg_addr_exposure_lshift = pctx->subctx.s_ctx.reg_addr_exposure_lshift;
	aov_sensor_info->reg_addr_frame_length_lshift = pctx->subctx.s_ctx.reg_addr_frame_length_lshift;
	aov_sensor_info->reg_addr_temp_en = pctx->subctx.s_ctx.reg_addr_temp_en;
	aov_sensor_info->reg_addr_temp_read = pctx->subctx.s_ctx.reg_addr_temp_read;
	aov_sensor_info->init_setting_len =  pctx->subctx.s_ctx.init_setting_table_v2_cnt;

	memcpy(&aov_sensor_info->reg_addr_sensor_id,
		&pctx->subctx.s_ctx.reg_addr_sensor_id,
		sizeof(struct reg_));

	memcpy(&aov_sensor_info->reg_addr_frame_length,
		&pctx->subctx.s_ctx.reg_addr_frame_length,
		sizeof(struct reg_));

	memcpy(aov_sensor_info->i2c_addr_table,
		pctx->subctx.s_ctx.i2c_addr_table,
		sizeof(u8) * 5);

	memcpy(&aov_sensor_info->reg_addr_exposure,
		pctx->subctx.s_ctx.reg_addr_exposure,
		sizeof(struct reg_) * IMGSENSOR_STAGGER_EXPOSURE_CNT);

	memcpy(&aov_sensor_info->reg_addr_ana_gain,
		pctx->subctx.s_ctx.reg_addr_ana_gain,
		sizeof(struct reg_) * IMGSENSOR_STAGGER_EXPOSURE_CNT);

	memcpy(&aov_sensor_info->reg_addr_dig_gain,
		pctx->subctx.s_ctx.reg_addr_dig_gain,
		sizeof(struct reg_) * IMGSENSOR_STAGGER_EXPOSURE_CNT);


	/* copy ana gain table */
	if (adaptor_core_aov_copy_ana_gain_table(pctx, aov_sensor_info)) {
		ADAPTOR_DRV_CORE_LOG_ERR("adaptor_core_aov_copy_ana_gain_table return failed)\n");
		return -EFAULT;
	}


	/* copy and check sensor init setting
	 *  due to ISF is adopt init v2 only,
	 *  thus, the aov init compose would currently support v2 only
	 */
	if (pctx->subctx.s_ctx.init_setting_table_v2) {
		ret = (pctx->subctx.s_ctx.init_setting_table_v2_cnt > 1) ?
			adaptor_core_aov_copy_init_table_with_multi_table(
				&aov_sensor_info->init_setting , &pctx->subctx.s_ctx) :
			adaptor_core_aov_copy_init_table_with_single_table(
				&aov_sensor_info->init_setting , &pctx->subctx.s_ctx);

		if (ret) {
			ADAPTOR_DRV_CORE_LOG_ERR("adaptor_core_aov_copy_init_table return failed)\n");
			return -EFAULT;
		}

		if (adaptor_core_aov_chk_sensor_init_setting_ut(pctx, aov_sensor_info)) {
			ADAPTOR_DRV_CORE_LOG_ERR("adaptor_core_aov_chk_sensor_init_setting_ut return failed)\n");
			return -EFAULT;
		}

	} else {
		ADAPTOR_DRV_CORE_LOG_ERR("not support init setting compose for init table v1)\n");
		return -EFAULT;
	}

	/* copy sensor ctle param */
	if (pctx->subctx.s_ctx.ctle_param) {
		aov_sensor_info->is_ctle_param_porting = true;
		memcpy(&aov_sensor_info->ctle_param,
			pctx->subctx.s_ctx.ctle_param,
			sizeof(struct mtk_sensor_ctle_param));
	}

	/* copy sensor insertion loess param */
	if (pctx->subctx.s_ctx.insertion_loss) {
		aov_sensor_info->is_insertion_loss_porting = true;
		memcpy(&aov_sensor_info->insertion_loss,
			pctx->subctx.s_ctx.insertion_loss,
			sizeof(struct mtk_sensor_insertion_loss));
	}

	return 0;
}

static int adaptor_core_aov_copy_frame_desc(const struct subdrv_mode_struct *ap_sensor_mode_info,
	struct imgsensor_mode_struct *aov_mode_info)
{
	u8 i;
	struct mtk_mbus_frame_desc_entry_csi2 *csi2;

	if (unlikely(ap_sensor_mode_info == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("ap_sensor_mode_info is NULL\n");
		return -EFAULT;
	}

	if (unlikely(aov_mode_info == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("aov_mode_info is NULL\n");
		return -EFAULT;
	}

	for (i = 0; i < ap_sensor_mode_info->num_entries; i++) {
		csi2 = &ap_sensor_mode_info->frame_desc[i].bus.csi2;

		if (unlikely(csi2 == NULL)) {
			ADAPTOR_DRV_CORE_LOG_ERR("csi2 is NULL\n");
			return -EFAULT;
		}

		/* only target NE raw data */
		if (csi2->user_data_desc != VC_STAGGER_NE &&
			csi2->user_data_desc != VC_RAW_DATA &&
			csi2->user_data_desc != VC_NONE)
			continue;

		memcpy(&aov_mode_info->frame_desc.bus.csi2, csi2, sizeof(struct mtk_mbus_frame_desc_entry_csi2));


		switch (csi2->data_type) {
		case 0x2b:
			aov_mode_info->bit_depth = 10;
			break;
		case 0x2c:
			aov_mode_info->bit_depth = 12;
			break;
		case 0x2d:
			aov_mode_info->bit_depth = 14;

			break;
		case 0x2e:
			aov_mode_info->bit_depth = 16;
			break;

		default:
			ADAPTOR_DRV_CORE_LOG_ERR("data_type 0x%x is invalied\n", csi2->data_type);
			return -EFAULT;
		}

		return 0;
	}

	ADAPTOR_DRV_CORE_LOG_ERR("cannot target any vailed user_data_desc\n");
	return -EFAULT;
}

static int adaptor_core_aov_copy_mode_setting(const struct subdrv_mode_struct *ap_sensor_mode_info,
	struct imgsensor_mode_struct *aov_mode_info)
{
	u32 size;

	if (unlikely(ap_sensor_mode_info == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("ap_sensor_mode_info is NULL\n");
		return -EFAULT;
	}

	if (unlikely(aov_mode_info == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("aov_mode_info is NULL\n");
		return -EFAULT;
	}

	size = ap_sensor_mode_info->mode_setting_len;
	if (size >= MAX_AOV_SENSOR_MODE_ARRAY_SIZE) {
		ADAPTOR_DRV_CORE_LOG_ERR("mode_setting_len %u is exceed max support size %u\n",
			size, MAX_AOV_SENSOR_MODE_ARRAY_SIZE);
		return -EFAULT;
	}

	memcpy(aov_mode_info->mode_setting_table, ap_sensor_mode_info->mode_setting_table, sizeof(u16) * size);

	if (adaptor_core_aov_chk_sensor_mode_setting_ut(ap_sensor_mode_info, aov_mode_info)) {
		ADAPTOR_DRV_CORE_LOG_ERR("adaptor_core_aov_chk_sensor_mode_setting_ut return failed\n");
		return -EFAULT;
	}

	return 0;
}

static int adaptor_core_aov_copy_aov_sensor_mode_info(const struct adaptor_ctx *pctx,
	struct aov_sensor_global_info *aov_sensor_info)
{
	u8 i = 0;
	const struct subdrv_mode_struct *ap_sensor_mode_info;
	struct imgsensor_mode_struct *scp_sensor_mode_info;

	if (unlikely(pctx == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("pctx is NULL\n");
		return -EFAULT;
	}

	if (unlikely(aov_sensor_info == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("aov_sensor_info is NULL\n");
		return -EFAULT;
	}

	for (i = 0; i < pctx->subctx.s_ctx.sensor_mode_num; i++) {
		u8 aov_mode_id = aov_sensor_info->sensor_mode_num;

		if (unlikely(aov_mode_id >= MAX_AOV_SUPPORT_SENSOR_MOD_NUM)) {
			ADAPTOR_DRV_CORE_LOG_MSG(
				"current stored aov mode (%d) is exceeds MAX_AOV_SUPPORT_SENSOR_MOD_NUM %d skip current scen %d\n",
				aov_mode_id, MAX_AOV_SUPPORT_SENSOR_MOD_NUM, i);
			return 0;
		}

		ap_sensor_mode_info = &pctx->subctx.s_ctx.mode[i];
		scp_sensor_mode_info = &aov_sensor_info->mode[aov_mode_id];

		if (unlikely(scp_sensor_mode_info == NULL)) {
			ADAPTOR_DRV_CORE_LOG_ERR("scp_sensor_mode_info is NULL\n");
			return -EFAULT;
		}

		if (unlikely(ap_sensor_mode_info == NULL)) {
			ADAPTOR_DRV_CORE_LOG_ERR("ap_sensor_mode_info is NULL\n");
			return -EFAULT;
		}

		if (!ap_sensor_mode_info->aov_mode)
			continue;

		scp_sensor_mode_info->scenario_id = i;
		scp_sensor_mode_info->mode_setting_len = ap_sensor_mode_info->mode_setting_len;
		scp_sensor_mode_info->raw_cnt = ap_sensor_mode_info->raw_cnt;
		scp_sensor_mode_info->exp_cnt = ap_sensor_mode_info->exp_cnt;
		scp_sensor_mode_info->pclk = ap_sensor_mode_info->pclk;
		scp_sensor_mode_info->linelength = ap_sensor_mode_info->linelength;
		scp_sensor_mode_info->framelength = ap_sensor_mode_info->framelength;
		scp_sensor_mode_info->max_framerate = ap_sensor_mode_info->max_framerate;
		scp_sensor_mode_info->mipi_pixel_rate = ap_sensor_mode_info->mipi_pixel_rate;
		scp_sensor_mode_info->readout_length = adaptor_core_aov_get_readout_time_us(pctx, aov_mode_id);
		scp_sensor_mode_info->read_margin = ap_sensor_mode_info->read_margin;
		scp_sensor_mode_info->framelength_step = ap_sensor_mode_info->framelength_step;
		scp_sensor_mode_info->coarse_integ_step = ap_sensor_mode_info->coarse_integ_step;
		scp_sensor_mode_info->min_exposure_line = ap_sensor_mode_info->min_exposure_line;
		scp_sensor_mode_info->min_vblanking_line = ap_sensor_mode_info->min_vblanking_line;
		scp_sensor_mode_info->exposure_margin = ap_sensor_mode_info->exposure_margin;
		scp_sensor_mode_info->rosc_mode = ap_sensor_mode_info->rosc_mode;
		scp_sensor_mode_info->ae_binning_ratio = ap_sensor_mode_info->ae_binning_ratio;
		scp_sensor_mode_info->fine_integ_line = ap_sensor_mode_info->fine_integ_line;
		scp_sensor_mode_info->delay_frame = ap_sensor_mode_info->delay_frame;
		scp_sensor_mode_info->sensor_output_dataformat = ap_sensor_mode_info->sensor_output_dataformat;
		scp_sensor_mode_info->dig_gain_min = ap_sensor_mode_info->dig_gain_min;
		scp_sensor_mode_info->dig_gain_max = ap_sensor_mode_info->dig_gain_max;
		scp_sensor_mode_info->dig_gain_step = ap_sensor_mode_info->dig_gain_step;

		if (pctx->subctx.s_ctx.cust_get_linetime_in_ns != NULL)
			pctx->subctx.s_ctx.cust_get_linetime_in_ns((void *)&pctx->subctx, i,
				&scp_sensor_mode_info->tline_ns, 0, 0);
		else {
			scp_sensor_mode_info->tline_ns =
				(u64)scp_sensor_mode_info->linelength * 1000000000 / scp_sensor_mode_info->pclk;
		}

		memcpy(&scp_sensor_mode_info->csi_param,
			&ap_sensor_mode_info->csi_param,
			sizeof(struct mtk_csi_param));

		memcpy(&scp_sensor_mode_info->multi_exposure_ana_gain_range,
			&ap_sensor_mode_info->multi_exposure_ana_gain_range,
			sizeof(struct u32_min_max));

		memcpy(&scp_sensor_mode_info->multi_exposure_shutter_range,
			&ap_sensor_mode_info->multi_exposure_shutter_range,
			sizeof(struct u64_min_max));

		if (adaptor_core_aov_copy_frame_desc(ap_sensor_mode_info, scp_sensor_mode_info)) {
			ADAPTOR_DRV_CORE_LOG_ERR("adaptor_core_aov_copy_frame_desc return failed at scen %d\n", i);
			return -EFAULT;
		}

		if (adaptor_core_aov_copy_mode_setting(ap_sensor_mode_info, scp_sensor_mode_info)) {
			ADAPTOR_DRV_CORE_LOG_ERR("adaptor_core_aov_copy_mode_setting return failed scen %d\n", i);
			return -EFAULT;
		}

		ADAPTOR_DRV_CORE_LOG_MSG("scenario %d copy done\n", i);
		aov_sensor_info->sensor_mode_num++;
	}

	return 0;
}

static int adaptor_core_aov_cal_checksum(struct aov_sensors_info *info)
{
	u32 i;
	u64 check_sum = 0;
	u32 buffer_size;
	const u8 *buffer;

	if (unlikely(info == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("info is NULL\n");
		return -EFAULT;
	}

	buffer_size = sizeof(info->sensor_dev);
	buffer = (const u8 *) &info->sensor_dev;

	for (i = 0; i < buffer_size; i++)
		check_sum += buffer[i];

	info->checksum = check_sum;
	ADAPTOR_DRV_CORE_LOG_MSG("checksum = 0x%x, buffer_size 0x%x\n",
		info->checksum, buffer_size);

	return 0;
}

static int adaptor_core_aov_get_csi_port_info(const struct adaptor_ctx *pctx,
	struct aov_sensor_global_info *aov_sensor_info)
{
#define CSI_PORT_MAX_NUM_ 18
	struct device_node *csi_end_point_node = NULL;
	struct device_node *sensor_out_node = NULL;
	struct device_node *seninf_csi_node = NULL;
	struct device_node *seninf_csi_bus = NULL;
	const char *name;
	int i;
	const char * const csi_port_names[CSI_PORT_MAX_NUM_] = {
		"0","1","2","3","4","5","0A","0B","1A","1B","2A","2B","3A","3B","4A","4B","5A","5B"};

	sensor_out_node = of_get_child_by_name(pctx->dev->of_node, "port");
	if (sensor_out_node == NULL) {
		ADAPTOR_DRV_CORE_LOG_ERR("get sensor_out_node failed\n");
		return -EFAULT;
	}

	sensor_out_node = of_get_child_by_name(sensor_out_node, "endpoint");
	if (sensor_out_node == NULL) {
		ADAPTOR_DRV_CORE_LOG_ERR("get sensor_out_node failed\n");
		return -EFAULT;
	}

	csi_end_point_node = of_parse_phandle(sensor_out_node, "remote-endpoint", 0);
	if (csi_end_point_node == NULL) {
		ADAPTOR_DRV_CORE_LOG_ERR("get csi_end_point_node failed\n");
		return -EFAULT;
	}

	seninf_csi_bus = of_get_parent(csi_end_point_node); // get port node
	if (seninf_csi_bus == NULL) {
		ADAPTOR_DRV_CORE_LOG_ERR("get seninf_csi_bus failed\n");
		return -EFAULT;
	}

	seninf_csi_node = of_get_parent(seninf_csi_bus);
	if (seninf_csi_node == NULL) {
		ADAPTOR_DRV_CORE_LOG_ERR("get seninf_csi_node failed\n");
		return -EFAULT;
	}

	if (of_property_read_string(seninf_csi_node, "csi-port", &name)) {
		ADAPTOR_DRV_CORE_LOG_ERR("get csi-port info failed\n");
		return -EFAULT;
	}

	for (i = 0; i < CSI_PORT_MAX_NUM_; i++) {
		if (!strcasecmp(name, csi_port_names[i])) {
			aov_sensor_info->csi_port_id = i;
			ADAPTOR_DRV_CORE_LOG_MSG(
				"parse csi port info (id: %d) success\n",
				aov_sensor_info->csi_port_id);
			return 0;
		}
	}

	return -EFAULT;
}

int adaptor_core_aov_get_aov_info_from_ap(struct aov_sensors_info *info)
{
	int j;
	struct adaptor_ctx *pctx;
	const int sensor_amount = atomic_read(&sensor_count);

	if (unlikely(info == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("info is NULL\n");
		return -EFAULT;
	}

	memset(info, 0, sizeof(struct aov_sensors_info));
	ADAPTOR_DRV_CORE_LOG_MSG("detected sensor cnt 0x%x\n", sensor_amount);
	ADAPTOR_DRV_CORE_LOG_MSG("sizeof aov_sensor_info struct  %lu\n", sizeof(struct aov_sensors_info));

	for (j = 0; j < sensor_amount; j++) {

		if (j >= MAX_ADAPTOR_CORE_SUPPORT_SENSOR_NUM) {
			ADAPTOR_DRV_CORE_LOG_MSG("dont ask why\n");
			break;
		}

		pctx = g_aov_sensor_ctx.adaptor_ctxs[j];

		if (unlikely(pctx == NULL ||
				pctx->subdrv == NULL ||
				pctx->subdrv->name == NULL)) {
			ADAPTOR_DRV_CORE_LOG_ERR("adaptor_ctxs[%d] is NULL (sesnor amount %u)\n", j, sensor_amount);
			continue;
		}

		if (!pctx->subctx.s_ctx.aov_sensor_support) {
			ADAPTOR_DRV_CORE_LOG_MSG("[%s] does not support aov, skip copy this sensor info\n",
				pctx->subdrv->name);
			continue;
		}

		ADAPTOR_DRV_CORE_LOG_MSG("[%s] aov info query start\n", pctx->subdrv->name);

		if (info->aov_sensor_num >= MAX_AOV_SUPPORT_SENSOR_NUM) {
			ADAPTOR_DRV_CORE_LOG_ERR("aov_sensor_num %d is exceed aov max support num %d\n",
				info->aov_sensor_num,
				MAX_AOV_SUPPORT_SENSOR_NUM);
			return 0;
		}

		if (adaptor_core_aov_copy_aov_pwr_info(pctx, &info->sensor_dev[info->aov_sensor_num])) {
			ADAPTOR_DRV_CORE_LOG_ERR("[%s] adaptor_core_aov_copy_aov_pwr_info return failed\n",
				pctx->subdrv->name);
			return -EFAULT;
		}

		if (adaptor_core_aov_get_csi_port_info(pctx, &info->sensor_dev[info->aov_sensor_num])) {
			ADAPTOR_DRV_CORE_LOG_ERR("[%s] adaptor_core_aov_get_csi_port_info return failed\n",
				pctx->subdrv->name);
			return -EFAULT;
		}

		if (adaptor_core_aov_copy_aov_sensor_global_info(pctx, &info->sensor_dev[info->aov_sensor_num])) {
			ADAPTOR_DRV_CORE_LOG_ERR("[%s] adaptor_core_aov_copy_aov_sensor_global_info return failed\n",
				pctx->subdrv->name);
			return -EFAULT;
		}

		if (adaptor_core_aov_copy_aov_sensor_mode_info(pctx, &info->sensor_dev[info->aov_sensor_num])) {
			ADAPTOR_DRV_CORE_LOG_ERR("[%s] adaptor_core_aov_copy_aov_sensor_mode_info return failed\n",
				pctx->subdrv->name);
			return -EFAULT;
		}

		if (adaptor_core_aov_cal_checksum(info)) {
			ADAPTOR_DRV_CORE_LOG_ERR("[%s] adaptor_core_aov_cal_checksum return failed\n",
				pctx->subdrv->name);
			return -EFAULT;
		}

		ADAPTOR_DRV_CORE_LOG_MSG("aov_sensor[%d]: sensor_name %s copy done\n",
			info->aov_sensor_num, pctx->subdrv->name);

		info->aov_sensor_num++;
	}

	return 0;
}
