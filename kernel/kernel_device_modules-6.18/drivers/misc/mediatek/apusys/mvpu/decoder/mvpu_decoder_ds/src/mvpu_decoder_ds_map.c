// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#if defined(__KERNEL__)

#include "mvpu_decoder_ds_map.h"
#include <linux/limits.h>
#include <linux/list.h>
#include <linux/slab.h>
#include <linux/xarray.h>

struct mvpu_decoder_map {
	struct xarray xa;
};

struct mvpu_decoder_map *mvpu_decoer_map_create(void)
{
	struct mvpu_decoder_map *decoder_map =
		kzalloc(sizeof(*decoder_map), GFP_KERNEL);
	if (!decoder_map)
		return NULL;

	xa_init(&decoder_map->xa);

	return decoder_map;
}

void mvpu_decoder_map_clear(struct mvpu_decoder_map *decoder_map,
			    void (*val_dtor)(void *))
{
	if (!decoder_map)
		return;

	struct xarray *xa = &decoder_map->xa;

	unsigned long idx = 0;
	void *entry = NULL;

	while ((entry = xa_find(xa, &idx, ULONG_MAX, XA_PRESENT))) {
		void *old = xa_erase(xa, idx);

		if (val_dtor && old)
			val_dtor(old);

		idx++;
	}
}

void mvpu_decoder_map_destroy(struct mvpu_decoder_map *decoder_map,
			      void (*val_dtor)(void *))
{
	if (!decoder_map)
		return;

	mvpu_decoder_map_clear(decoder_map, val_dtor);

	kfree(decoder_map);
}

int mvpu_decoder_map_insert(struct mvpu_decoder_map *decoder_map,
			    unsigned long key, void *val)
{
	return xa_insert(&decoder_map->xa, key, val, GFP_KERNEL);
}

void *mvpu_decoder_map_get(struct mvpu_decoder_map *decoder_map,
			   unsigned long key)
{
	return xa_load(&decoder_map->xa, key);
}

void *mvpu_decoder_map_erase(struct mvpu_decoder_map *decoder_map,
			     unsigned long key)
{
	return xa_erase(&decoder_map->xa, key);
}

int mvpu_decoder_map_foreach(struct mvpu_decoder_map *decoder_map,
			     mvpu_decoder_map_foreach_fn cb, void *ctx)
{
	if (!decoder_map || !cb)
		return 0;

	unsigned long k = 0;
	void *v = NULL;

	xa_for_each (&decoder_map->xa, k, v) {
		int ret = cb(k, v, ctx);

		if (ret)
			return ret;
	}

	return 0;
}

#endif /* defined(__KERNEL__) */
