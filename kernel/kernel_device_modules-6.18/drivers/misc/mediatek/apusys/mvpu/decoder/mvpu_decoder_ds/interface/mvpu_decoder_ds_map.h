/* SPDX-License-Identifier: GPL-2.0
 * Copyright (c) 2020 MediaTek Inc.
 */

#ifndef __MVPU_DECODER_DS_MAP_H
#define __MVPU_DECODER_DS_MAP_H

#if __KERNEL__
#include <linux/types.h>
#else
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

struct mvpu_decoder_map;

struct mvpu_decoder_map *mvpu_decoer_map_create(void);
void mvpu_decoder_map_destroy(struct mvpu_decoder_map *decoder_map,
			      void (*val_dtor)(void *));
void mvpu_decoder_map_clear(struct mvpu_decoder_map *decoder_map,
			    void (*val_dtor)(void *));

int mvpu_decoder_map_insert(struct mvpu_decoder_map *decoder_map,
			    unsigned long key, void *val);
void *mvpu_decoder_map_get(struct mvpu_decoder_map *decoder_map,
			   unsigned long key);
void *mvpu_decoder_map_erase(struct mvpu_decoder_map *decoder_map,
			     unsigned long key);

typedef int (*mvpu_decoder_map_foreach_fn)(unsigned long key, void *val,
					   void *ctx);
int mvpu_decoder_map_foreach(struct mvpu_decoder_map *decoder_map,
			     mvpu_decoder_map_foreach_fn cb, void *ctx);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* __MVPU_DECODER_DS_MAP_H */
