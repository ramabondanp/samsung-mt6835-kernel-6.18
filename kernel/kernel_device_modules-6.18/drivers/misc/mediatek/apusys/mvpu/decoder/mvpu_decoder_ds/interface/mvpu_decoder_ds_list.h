/* SPDX-License-Identifier: GPL-2.0
 * Copyright (c) 2020 MediaTek Inc.
 */

#ifndef __MVPU_DECODER_DS_LIST_H
#define __MVPU_DECODER_DS_LIST_H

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

struct mvpu_decoder_list;

struct mvpu_decoder_list *mvpu_decoder_list_create(void);
void mvpu_decoder_list_destroy(struct mvpu_decoder_list *decoder_list,
			       void (*val_dtor)(void *));
void mvpu_decoder_list_clear(struct mvpu_decoder_list *decoder_list,
			     void (*val_dtor)(void *));

int mvpu_decoder_list_push_back(struct mvpu_decoder_list *decoder_list,
				void *val);
void *mvpu_decoder_list_pop_back(struct mvpu_decoder_list *decoder_list);

size_t mvpu_decoder_list_size(const struct mvpu_decoder_list *decoder_list);

typedef int (*mvpu_decoder_list_foreach_fn)(void *val, void *ctx);
int mvpu_decoder_list_foreach(struct mvpu_decoder_list *decoder_list,
			      mvpu_decoder_list_foreach_fn cb, void *ctx);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* __MVPU_DECODER_DS_LIST_H */
