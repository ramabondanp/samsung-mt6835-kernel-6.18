/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2020 MediaTek Inc.
 */
#ifndef __MVPU_ZRAM_EXPORT_H__
#define __MVPU_ZRAM_EXPORT_H__

#include <linux/platform_device.h>

#define MVPU_COMPRESS_DRV_NAME "mtk-zram-compress"

enum IO_BUF_IDX {
	IO_BUF_FULL,
	IO_BUF_PING,
	IO_BUF_PONG,
	IO_BUF_LAST,
};

typedef void (*comp_cb_fn)(int32_t, void *, unsigned short*, int64_t *, unsigned int, enum IO_BUF_IDX);

struct mvpu_instance {
	comp_cb_fn cb;
};

/* MVPU compression operations */
struct mvpu_compress_ops {
	void *(*create)(comp_cb_fn cb, void *batch_binary, unsigned int batch_binary_len);
	int (*compress_page)(void *mvpu_instance, struct page *src_page[], unsigned int page_num,
			     unsigned int hard_limit, unsigned int boost_value, bool dual_core,
			     enum IO_BUF_IDX buf_idx);
	void (*destroy)(void *mvpu_instance);
};

/* Platform device data */
struct mvpu_compress_pdata {
	struct module *owner;
	struct mvpu_compress_ops ops;
};

#endif /* __MVPU_ZRAM_EXPORT_H__ */
