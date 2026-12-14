/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Calibration support for Cirrus Logic Smart Amplifiers - prototypes
 *
 * Copyright 2021 Cirrus Logic
 *
 * Author:	David Rhodes	<david.rhodes@cirrus.com>
 */

#ifndef CIRRUS_CAL_H
#define CIRRUS_CAL_H

#include <linux/device.h>
#include <linux/workqueue.h>

void cirrus_cal_complete_work(struct work_struct *work);
struct device_attribute *cirrus_cal_create_amp_attrs(const char *mfd_suffix,
						     int index);

#endif /* CIRRUS_CAL_H */
