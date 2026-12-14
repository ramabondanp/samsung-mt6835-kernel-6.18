// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <linux/slab.h>
#include "sched_knob_ctrl.h"
#include "sched_knob_user.h"
#include "sugov_trace.h"

#define SANITY_KEY(key)  ((key >= 0 && key < MAX_NR_CPUS))

struct user {
	enum knob_id id;
	int value;
	struct rb_node rb;
};

static void user_db_init_array(struct user_db dbs[MAX_NR_CPUS], enum knob_sort_order order,
	set_fn_t set_fn, unset_fn_t unset_fn)
{
	int i;

	for (i = 0; i < MAX_NR_CPUS; i++) {
		xa_init(&dbs[i].xa);
		dbs[i].rb_root = RB_ROOT;
		mutex_init(&dbs[i].lock);
		dbs[i].order = order;
		dbs[i].set_fn = set_fn;
		dbs[i].unset_fn = unset_fn;
	}
}

static void user_db_destroy_array(struct user_db dbs[MAX_NR_CPUS])
{
	int i;

	for (i = 0; i < MAX_NR_CPUS; i++) {
		struct user_db *db = &dbs[i];
		struct rb_node *node;
		struct user *user;

		scoped_guard(mutex, &db->lock)
		{
			while ((node = rb_first(&db->rb_root))) {
				user = rb_entry(node, struct user, rb);
				rb_erase(&user->rb, &db->rb_root);
				xa_erase(&db->xa, user->id);
				kfree(user);
			}
		}
	}
}

/* ---- rb-tree ordering and insertion ---- */
static bool user_before(enum knob_sort_order order, const struct user *a, const struct user *b)
{
	if (a->value != b->value) {
		if (order == BIGGER)
			return a->value > b->value;
		else
			return a->value < b->value;
	}
	return a->id < b->id;
}

static void rb_insert_user(struct user_db *db, struct user *user)
{
	struct rb_node **link = &db->rb_root.rb_node;
	struct rb_node *parent = NULL;

	while (*link) {
		struct user *cur = rb_entry(*link, struct user, rb);

		parent = *link;
		if (user_before(db->order, user, cur))
			link = &(*link)->rb_left;
		else
			link = &(*link)->rb_right;
	}
	rb_link_node(&user->rb, parent, link);
	rb_insert_color(&user->rb, &db->rb_root);
}

/* ---- locked primitives ---- */
static struct user *__user_db_find_locked(struct user_db *db, enum knob_id id)
{
	return xa_load(&db->xa, id);
}

static int __user_db_add_locked(struct user_db *db, struct user *user)
{
	int err = xa_err(xa_store(&db->xa, user->id, user, GFP_KERNEL));

	if (err)
		return err;

	rb_insert_user(db, user);

	return 0;
}

static void __user_db_update_val_locked(struct user_db *db, struct user *user, int value)
{
	rb_erase(&user->rb, &db->rb_root);
	user->value = value;
	rb_insert_user(db, user);
}

static struct user *__user_db_delete_id_locked(struct user_db *db, enum knob_id id)
{
	struct user *user = xa_erase(&db->xa, id);

	if (!user)
		return NULL;

	rb_erase(&user->rb, &db->rb_root);

	return user;
}

/*
 *  =======================================================================
 *  Internal core functions (static)
 *  =======================================================================
 */
static void user_db_upsert(struct user_db dbs[MAX_NR_CPUS], int key, int value, enum knob_id id)
{
	struct user_db *db;
	struct user *user, *new_user;
	struct rb_node *n;
	int first_val = 0, err = 0;
	bool has_first = false, is_add = false;

	if (!SANITY_KEY(key))
		return;

	db = &dbs[key];
	new_user = kzalloc(sizeof(*new_user), GFP_KERNEL);
	if (!new_user)
		return;

	new_user->id = id;
	new_user->value = value;
	scoped_guard(mutex, &db->lock) {
		user = __user_db_find_locked(db, id);
		if (user)
			__user_db_update_val_locked(db, user, value);
		else {
			err = __user_db_add_locked(db, new_user);
			if (!err)
				is_add = true; /* DB owns it */
		}
		if (!err) {
			n = rb_first(&db->rb_root);
			if (n) {
				first_val = rb_entry(n, struct user, rb)->value;
				has_first = true;
			}
		}
	}

	/* Free only if DB didn't take ownership. */
	if (!is_add)
		kfree(new_user);
	if (err)
		return;
	if (has_first)
		db->set_fn(key, first_val, INPUT_FROM_USER_WITH_KNOB);
}

static void user_db_delete(struct user_db dbs[MAX_NR_CPUS], int key, enum knob_id id)
{
	struct user_db *db;
	struct user *user = NULL;
	struct rb_node *n;
	int first_val = 0;
	bool has_first = false, is_delete = false;

	if (!SANITY_KEY(key))
		return;

	db = &dbs[key];
	scoped_guard(mutex, &db->lock) {
		user = __user_db_delete_id_locked(db, id);
		if (user) {
			is_delete = true;
			n = rb_first(&db->rb_root);
			if (n) {
				first_val = rb_entry(n, struct user, rb)->value;
				has_first = true;
			}
		}
	}

	if (is_delete)
		kfree(user);
	if (!has_first)
		db->unset_fn(key, INPUT_FROM_USER_WITH_KNOB);
	else
		db->set_fn(key, first_val, INPUT_FROM_USER_WITH_KNOB);
}

static void user_db_dump_trace(struct user_db dbs[MAX_NR_CPUS], int key, const char *knob_name)
{
	struct user_db *db;
	struct rb_node *n;
	struct user *user;

	if (!SANITY_KEY(key))
		return;

	db = &dbs[key];
	if (trace_sched_knob_dump_with_key_enabled()) {
		guard(mutex)(&db->lock);
		for (n = rb_first(&db->rb_root); n; n = rb_next(n)) {
			user = rb_entry(n, struct user, rb);
			trace_sched_knob_dump_with_key(knob_name, key, user->id, user->value);
		}
	}
}

/*
 *  =======================================================================
 *  User DB arrays + export APIs
 *  =======================================================================
 */
#define USER_DB_ARRAY(knob) user_dbs_##knob
#define USER_DB_DEFINE_ARRAY(knob)                                             \
static struct user_db USER_DB_ARRAY(knob)[MAX_NR_CPUS]

#define USER_DB_DEFINE_APIS(knob)                                              \
void knob##_set_with_id(int key, int value, enum knob_id id)                   \
{                                                                              \
	user_db_upsert(USER_DB_ARRAY(knob), key, value, id);                       \
}EXPORT_SYMBOL(knob##_set_with_id);                                            \
void knob##_unset_with_id(int key, enum knob_id id)                            \
{                                                                              \
	user_db_delete(USER_DB_ARRAY(knob), key, id);                              \
}EXPORT_SYMBOL(knob##_unset_with_id);                                          \
void knob##_dump_trace(int key)                                                \
{                                                                              \
	user_db_dump_trace(USER_DB_ARRAY(knob), key, #knob);                       \
}EXPORT_SYMBOL(knob##_dump_trace)

#define USER_DB_INIT(knob, order)                                              \
user_db_init_array(USER_DB_ARRAY(knob), (order), knob##_set_with_key, knob##_unset_with_key)

#define USER_DB_DESTROY(knob)                                                  \
user_db_destroy_array(USER_DB_ARRAY(knob))

USER_DB_DEFINE_ARRAY(cpu_util_margin_high);
USER_DB_DEFINE_ARRAY(cpu_util_margin_low);
USER_DB_DEFINE_ARRAY(cpu_util_margin_turn_point_freq);
USER_DB_DEFINE_APIS(cpu_util_margin_high);
USER_DB_DEFINE_APIS(cpu_util_margin_low);
USER_DB_DEFINE_APIS(cpu_util_margin_turn_point_freq);

void init_sched_knob_user(void)
{
	USER_DB_INIT(cpu_util_margin_high, BIGGER);
	USER_DB_INIT(cpu_util_margin_low, BIGGER);
	USER_DB_INIT(cpu_util_margin_turn_point_freq, BIGGER);
}

void exit_sched_knob_user(void)
{
	USER_DB_DESTROY(cpu_util_margin_high);
	USER_DB_DESTROY(cpu_util_margin_low);
	USER_DB_DESTROY(cpu_util_margin_turn_point_freq);
}
