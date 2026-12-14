// SPDX-License-Identifier: GPL-2.0
// Copyright (c) 2019 MediaTek Inc.

#include "adaptor-core-aov-ut.h"

#define AOV_DEBUG_EN 1

static bool gDebug_en = AOV_DEBUG_EN;

int adaptor_core_aov_chk_sensor_mode_setting_ut(const struct subdrv_mode_struct *ap_sensor_mode_info,
	struct imgsensor_mode_struct *aov_mode_info)
{
	u32 i, size;

	if (unlikely(!gDebug_en))
		return 0;

	if (unlikely(ap_sensor_mode_info == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("ap_sensor_mode_info is NULL\n");
		return -EFAULT;
	}

	if (unlikely(aov_mode_info == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("aov_mode_info is NULL\n");
		return -EFAULT;
	}

	size = aov_mode_info->mode_setting_len;

	for (i = 0; i < size; i++) {
		if (aov_mode_info->mode_setting_table[i] !=
			ap_sensor_mode_info->mode_setting_table[i]) {
			ADAPTOR_DRV_CORE_LOG_ERR("mode_setting_table[%d] data miss match\n", i);
			return -EFAULT;
		}
	}
	ADAPTOR_DRV_CORE_LOG_MSG("mode setting check pass\n");
	return 0;
}


static int adaptor_core_aov_chk_sensor_init_single_table(const struct adaptor_ctx *pctx,
	struct aov_sensor_global_info *aov_sensor_info)
{
	u32 i;
	u32 size = aov_sensor_info->init_setting.v1.setting_table_len;
	u16 *init_table = aov_sensor_info->init_setting.setting_table;
	u16 *ap_init_table = pctx->subctx.s_ctx.init_setting_table_v2[0].setting_table;

	if (unlikely(init_table == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("init_table is NULL\n");
		return -EFAULT;
	}

	if (unlikely(ap_init_table == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("ap_init_table is NULL\n");
		return -EFAULT;
	}

	for (i = 0; i < size; i++) {
		if (init_table[i] != ap_init_table[i]) {
			ADAPTOR_DRV_CORE_LOG_ERR("init_setting_table[%d] data miss match\n", i);
			return -EFAULT;
		}
	}

	ADAPTOR_DRV_CORE_LOG_MSG("sensor %s init setting check pass\n", pctx->subdrv->name);
	return 0;
}

static int adaptor_core_aov_chk_sensor_init_multi_table(const struct adaptor_ctx *pctx,
	struct aov_sensor_global_info *aov_sensor_info)
{
	u32 i, j;
	u32 setting_len = aov_sensor_info->init_setting_len;
	u32 table_size;
	u16 *init_table;
	u16 *ap_init_table;


	for (i = 0; i < setting_len; i++) {
		u32 idx_start = aov_sensor_info->init_setting.v2[i].buf_info.idx_start;

		table_size = aov_sensor_info->init_setting.v2[i].setting_table_len;
		init_table = &aov_sensor_info->init_setting.setting_table[idx_start];
		ap_init_table = pctx->subctx.s_ctx.init_setting_table_v2[i].setting_table;

		if (unlikely(init_table == NULL)) {
			ADAPTOR_DRV_CORE_LOG_ERR("init_table is NULL\n");
			return -EFAULT;
		}

		if (unlikely(ap_init_table == NULL)) {
			ADAPTOR_DRV_CORE_LOG_ERR("ap_init_table is NULL\n");
			return -EFAULT;
		}

		for (j = 0; j < table_size; j++) {
			if (init_table[j] != ap_init_table[j]) {
				ADAPTOR_DRV_CORE_LOG_ERR("init_setting_table[%d] data miss match\n"
					"scp[%d] = 0x%x, ap[%d] = 0x%x\n",
					i, j, init_table[j], j, ap_init_table[j]);
				return -EFAULT;
			}
		}
	}

	ADAPTOR_DRV_CORE_LOG_MSG("sensor %s init setting check pass\n", pctx->subdrv->name);
	return 0;
}

int adaptor_core_aov_chk_sensor_init_setting_ut(const struct adaptor_ctx *pctx,
	struct aov_sensor_global_info *aov_sensor_info)
{
	if (unlikely(!gDebug_en))
		return 0;

	if (unlikely(pctx == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("pctx is NULL\n");
		return -EFAULT;
	}

	if (unlikely(aov_sensor_info == NULL)) {
		ADAPTOR_DRV_CORE_LOG_ERR("aov_sensor_info is NULL\n");
		return -EFAULT;
	}

	return (aov_sensor_info->init_setting.init_setting_version == INIT_SETTING_VER_2) ?
		adaptor_core_aov_chk_sensor_init_multi_table(pctx, aov_sensor_info) :
		adaptor_core_aov_chk_sensor_init_single_table(pctx, aov_sensor_info);
}
