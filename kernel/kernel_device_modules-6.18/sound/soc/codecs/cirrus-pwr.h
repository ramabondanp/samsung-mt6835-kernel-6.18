/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Power-management support for Cirrus Logic Smart Amplifiers - prototypes
 *
 * Copyright 2018 Cirrus Logic
 *
 * Author:	David Rhodes	<david.rhodes@cirrus.com>
 */

#ifndef CIRRUS_PWR_H
#define CIRRUS_PWR_H

#include <linux/device.h>

struct device_attribute *cirrus_pwr_create_amp_attrs(const char *mfd_suffix,
						     int index);

#endif /* CIRRUS_PWR_H */
