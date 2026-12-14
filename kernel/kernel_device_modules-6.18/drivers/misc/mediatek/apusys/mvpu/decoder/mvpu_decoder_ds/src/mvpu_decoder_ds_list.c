// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#if defined(__KERNEL__)

#include "mvpu_decoder_ds_list.h"
#include <linux/limits.h>
#include <linux/list.h>
#include <linux/slab.h>
#include <linux/xarray.h>

struct mvpu_list_node {
	struct list_head link;
	void *val;
};

struct mvpu_decoder_list {
	struct list_head head;
	size_t sz;
};

struct mvpu_decoder_list *mvpu_decoder_list_create(void)
{
	struct mvpu_decoder_list *decoder_list =
		kzalloc(sizeof(*decoder_list), GFP_KERNEL);
	if (!decoder_list)
		return NULL;

	INIT_LIST_HEAD(&decoder_list->head);
	decoder_list->sz = 0;

	return decoder_list;
}

void mvpu_decoder_list_clear(struct mvpu_decoder_list *decoder_list,
			     void (*val_dtor)(void *))
{
	if (!decoder_list)
		return;

	struct mvpu_list_node *n = NULL;
	struct mvpu_list_node *tmp = NULL;

	list_for_each_entry_safe (n, tmp, &decoder_list->head, link) {
		list_del(&n->link);

		if (val_dtor && n->val)
			val_dtor(n->val);

		kfree(n);
	}

	decoder_list->sz = 0;
}

void mvpu_decoder_list_destroy(struct mvpu_decoder_list *decoder_list,
			       void (*val_dtor)(void *))
{
	if (!decoder_list)
		return;

	mvpu_decoder_list_clear(decoder_list, val_dtor);

	kfree(decoder_list);
}

int mvpu_decoder_list_push_back(struct mvpu_decoder_list *decoder_list,
				void *val)
{
	if (!decoder_list || !val)
		return -EINVAL;

	struct mvpu_list_node *n = kmalloc(sizeof(*n), GFP_KERNEL);

	if (!n)
		return -ENOMEM;

	n->val = val;

	list_add_tail(&n->link, &decoder_list->head);

	decoder_list->sz++;

	return 0;
}

void *mvpu_decoder_list_pop_back(struct mvpu_decoder_list *decoder_list)
{
	if (!decoder_list || list_empty(&decoder_list->head))
		return NULL;

	struct mvpu_list_node *n = list_last_entry(&decoder_list->head,
						   struct mvpu_list_node, link);
	void *v = n->val;

	list_del(&n->link);

	kfree(n);

	decoder_list->sz--;

	return v;
}

size_t mvpu_decoder_list_size(const struct mvpu_decoder_list *decoder_list)
{
	if (!decoder_list)
		return 0;

	return decoder_list->sz;
}

int mvpu_decoder_list_foreach(struct mvpu_decoder_list *decoder_list,
			      mvpu_decoder_list_foreach_fn cb, void *ctx)
{
	if (!decoder_list || !cb)
		return 0;

	struct mvpu_list_node *n = NULL;
	struct mvpu_list_node *tmp = NULL;

	list_for_each_entry_safe (n, tmp, &decoder_list->head, link) {
		int ret = cb(n->val, ctx);

		if (ret)
			return ret;
	}

	return 0;
}

#endif /* defined(__KERNEL__) */
