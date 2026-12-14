/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2025 MediaTek Inc.
 */

#ifndef _SCHED_KNOB_INIT_H
#define _SCHED_KNOB_INIT_H

#include "sched_knob_ctrl.h"
#include "sched_version_ctrl.h"

/* default value nums per knob */

#define SYS_WIDE 1                  /* one val system wide */
#define PER_CORE CONFIG_MAX_NR_CPUS /* per core based knob */

/* default value range of knob */

#define UTIL_MIN 0                  /* default util floor */
#define UTIL_MAX 1024               /* default util ceiling */

#define DONT_TRN 0                  /* use adaptive margin */
#define FREQ_TRN 1                  /* use turn point margin with effective turn point freq */
#define ZERO_MGN 0                  /* default high, low margin for MODE_LIGHT */
#define UTIL_MGN 20                 /* default high, low margin for GKI */

#define GTHR_MIN 0                  /* do not gather due to zero cap_scale() */
#define GTHR_DFT 1024               /* do not scale with margin */
#define GTHR_MAX 2048               /* TBD */

#define FREQ_MIN 0                  /* default frequency floor */
#define FREQ_MAX 5000000            /* default frequency ceiling */

#define X(knob)                                                                                 \
struct _knob default_##knob##_get(void);                                                        \
												\
void default_##knob##_set(int min, int max,                                                     \
		int mode_default_value_num, int mode_default_value_list[],                      \
		int mode_light_value_num, int mode_light_value_list[]);                         \
												\
void default_##knob##_init(void);
ALL_LIST
#undef X

void version_knob_init(enum _sched_version sched_ctrl);

#endif /* _SCHED_KNOB_INIT_H */
