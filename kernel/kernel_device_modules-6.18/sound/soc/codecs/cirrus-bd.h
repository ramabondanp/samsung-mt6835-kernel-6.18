/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Big-data logging support for Cirrus Logic Smart Amplifiers - prototypes
 *
 * Copyright 2017 Cirrus Logic
 *
 * Author:	David Rhodes	<david.rhodes@cirrus.com>
 */

#ifndef CIRRUS_BD_H
#define CIRRUS_BD_H

#include <sound/cirrus/core.h>

int cirrus_bd_write_ctl(struct cirrus_amp *amp, const char *name,
			int type, unsigned int id, unsigned int value);
int cirrus_bd_read_ctl(struct cirrus_amp *amp, const char *name,
		       int type, unsigned int id, unsigned int *value);
struct device_attribute *cirrus_bd_create_amp_attrs(const char *mfd_suffix,
						    const char *bd_suffix,
						    int index);

#endif /* CIRRUS_BD_H */
