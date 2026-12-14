// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025-2026 MediaTek Inc.
 */

#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_platform.h>
#include <linux/of_reserved_mem.h>

#include "aiste_debug.h"
#include "aiste_plat.h"
#include "aiste_scmi.h"

static struct scmi_tinysys_info_st *tinfo;
static int feature_id;

void aiste_scmi_init(unsigned int g_aiste_addr, unsigned int g_aiste_size)
{
	aiste_drv_debug("%s: addr=0x%x, size=0x%x\n", __func__, g_aiste_addr, g_aiste_size);
	int err;

	if ((g_aiste_addr > 0) && (g_aiste_size > 0)) {
		if (!tinfo) {
#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCMI)
			tinfo = get_scmi_tinysys_info();
#endif
			if ((IS_ERR_OR_NULL(tinfo)) || (IS_ERR_OR_NULL(tinfo->ph))) {
				aiste_err("%s: tinfo or tinfo->ph is wrong!!\n", __func__);
				tinfo = NULL;
				} else {
					err = of_property_read_u32(tinfo->sdev->dev.of_node,
						"scmi-aiste", &feature_id);
					if (err) {
						aiste_err("%s: get scmi-aiste fail\n", __func__);
						return;
					}

					aiste_drv_debug("%s: get scmi_smi succeed id=%d!!\n",
						__func__, feature_id);

#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCMI)
					err = scmi_tinysys_common_set(tinfo->ph, feature_id, AISTE_INIT,
						g_aiste_addr, g_aiste_size, 0, 0);
#endif
					if (err)
						aiste_err("%s: call scmi_tinysys_common_set err=%d\n",
						__func__, err);
			}
		}
	}
}

int aiste_scmi_set(uint16_t ddr_boost)
{
	int err = 0;
	int performance_level = AISTE_OFF;
	const struct DdrBoostConfig *config = NULL;
	const struct DdrBoostConfig *ddrBoostConfigs = aiste_data->ddr_boost_configs;

	/* Find matching configuration based on ddr_boost level */
	for (int i = aiste_data->num_ddr_boost_configs - 1; i >= 0; --i) {
		config = &ddrBoostConfigs[i];
		if (ddr_boost >= config->threshold) {
			performance_level = config->performance_level;
			if(aiste_data->plat_smc_set)
				aiste_data->plat_smc_set(performance_level);
			break;
		}
	}

#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCMI)
	err = scmi_tinysys_common_set(tinfo->ph, feature_id, performance_level, 0, 0, 0, 0);
#endif
	if (err) {
		aiste_err("%s: call scmi_tinysys_common_set err=%d\n", __func__, err);
		return -EINVAL;
	}
	aiste_qos_debug("%s: set ddr performance level=%d\n", __func__, performance_level);

	return 0;
}
