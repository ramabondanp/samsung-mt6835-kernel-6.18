/* SPDX-License-Identifier: GPL-2.0 */
/* Copyright (c) 2024 MediaTek Inc. */

#ifndef __ADAPTOR_PLAT_H__
#define __ADAPTOR_PLAT_H__

#include <linux/types.h>
#include <linux/device.h>

/**
 * struct adaptor_plat_ops - platform-specific operations for imgsensor
 *
 * @parse_fmeter_dt: Resolve fmeter IDs from DT clock bindings.
 *             @dev: device whose of_node carries the clock properties
 *             Returns: 0 on success, negative errno on failure
 *
 * @get_fmeter_freq: Query fmeter frequency by mclk index.
 *             platform maps it to the internal fmeter ID.
 *             @idx: mclk index (CLK_MCLK, CLK_MCLK1, ...)
 *             Returns: measured frequency in kHz, or 0 on failure
 */
struct adaptor_plat_ops {
	int          (*parse_fmeter_dt)(struct device *dev);
	unsigned int (*get_fmeter_freq)(unsigned long long idx);
};

/* Called by adaptor_plat_mtxxxx to register its ops */
int adaptor_plat_register_ops(const struct adaptor_plat_ops *ops);

/* Called by imgsensor_isp66 to retrieve the registered ops */
const struct adaptor_plat_ops *adaptor_plat_get_ops(void);

#endif /* __ADAPTOR_PLAT_H__ */
