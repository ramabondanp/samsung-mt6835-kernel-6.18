/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 * Author Wy Chuang<wy.chuang@mediatek.com>
 */

#ifndef __MTK_GAUGE_OPENRG_VAL_H__
#define __MTK_GAUGE_OPENRG_VAL_H__

enum gauge_open_rg_list {
	FGADC_ZCV_CAR_LAT0 = 0,
	FGADC_ZCV_CAR_LAT1,
	FGADC_ZCV_CAR_LAT2,
	FGADC_ZCV_CAR_LAT3,
	FGADC_ZCV_NCAR_LAT0,
	FGADC_ZCV_NCAR_LAT1,
	FGADC_ZCV_NCAR_LAT2,
	FGADC_ZCV_NCAR_LAT3,
	FGADC_ZCV_NCAR_LAT4,
	FGADC_ZCV,
	FGADC_ZCV_CURR,
	FGADC_NAG_VBAT,
	FGADC_OPEN_RG_MAX
};

#define GAUGE_OPENRG_PROP(_name, _prop)	\
{		\
	.attr   = __ATTR(fg_openrg_##_name, 0444, gauge_openrg_sysfs_show, NULL),\
	.prop   = _prop,				  \
	.get	= _name,						\
}

struct mtk_gauge_openrg_info {
	struct device_attribute attr;
	enum gauge_open_rg_list prop;
	int (*get)(struct mtk_gauge *gauge, struct mtk_gauge_openrg_info *attr, int *val);
};

#endif /* __MTK_GAUGE_OPENRG_VAL_H__  */
