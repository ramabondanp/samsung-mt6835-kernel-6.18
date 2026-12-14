/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2025 MediaTek Inc.
 */

#ifndef _SCHED_KNOB_USER_H
#define _SCHED_KNOB_USER_H

#include <linux/xarray.h>
#include <linux/rbtree.h>
#include <linux/mutex.h>

#define MAX_NR_CPUS CONFIG_MAX_NR_CPUS

typedef void (*set_fn_t)(int key, int value, int input);
typedef void (*unset_fn_t)(int key, int input);

enum knob_id {
	IOCTL = 0,
	CAMERA = 1,
	MAX_ID
};

enum knob_sort_order {
	BIGGER = 0,
	SMALLER = 1,
};

struct user_db {
	struct xarray        xa;
	struct rb_root       rb_root;
	struct mutex         lock;
	enum knob_sort_order order;
	set_fn_t             set_fn;
	unset_fn_t           unset_fn;
};

/* ---- export APIs ---- */
#define USER_DB_DECLARE_APIS(knob)                                             \
extern void knob##_set_with_id(int key, int value, enum knob_id id);           \
extern void knob##_unset_with_id(int key, enum knob_id id);                    \
extern void knob##_dump_trace(int key)

USER_DB_DECLARE_APIS(cpu_util_margin_high);
USER_DB_DECLARE_APIS(cpu_util_margin_low);
USER_DB_DECLARE_APIS(cpu_util_margin_turn_point_freq);

/* ---- init & exit ---- */
void init_sched_knob_user(void);
void exit_sched_knob_user(void);

#endif /* _SCHED_KNOB_USER_H */
