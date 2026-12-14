/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Calibration support for Cirrus Logic Smart Amplifiers - CSPL prototypes
 *
 * Copyright 2021 Cirrus Logic
 *
 * Author:	David Rhodes	<david.rhodes@cirrus.com>
 */

#ifndef CIRRUS_CAL_CSPL_H
#define CIRRUS_CAL_CSPL_H

#include <sound/cirrus/core.h>

int cirrus_cal_logger_get_variable(struct cirrus_amp *amp, unsigned int id,
				   unsigned int *result);
int cirrus_cal_cspl_cal_apply(struct cirrus_amp *amp);
int cirrus_cal_cspl_read_temp(struct cirrus_amp *amp);
int cirrus_cal_cspl_set_surface_temp(struct cirrus_amp *amp, int temperature);
int cirrus_cal_cspl_v_val_start(struct cirrus_amp *amps, int num_amps,
				bool separate);

#endif /* CIRRUS_CAL_CSPL_H */
