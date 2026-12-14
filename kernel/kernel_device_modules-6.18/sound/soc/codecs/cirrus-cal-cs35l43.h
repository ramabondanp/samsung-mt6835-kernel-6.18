/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Calibration support for CS35L43 Cirrus Logic Smart Amplifier - prototypes
 *
 * Copyright 2021 Cirrus Logic
 *
 * Author:	David Rhodes	<david.rhodes@cirrus.com>
 */

#ifndef CIRRUS_CAL_CS35L43_H
#define CIRRUS_CAL_CS35L43_H

#include <sound/cirrus/core.h>

int cirrus_cal_cs35l43_cal_apply(struct cirrus_amp *amp);
int cirrus_cal_cs35l43_read_temp(struct cirrus_amp *amp);
int cirrus_cal_cs35l43_set_surface_temp(struct cirrus_amp *amp, int temperature);
int cirrus_cal_cs35l43_v_val_start(struct cirrus_amp *amps, int num_amps,
				   bool separate);

#endif /* CIRRUS_CAL_CS35L43_H */
