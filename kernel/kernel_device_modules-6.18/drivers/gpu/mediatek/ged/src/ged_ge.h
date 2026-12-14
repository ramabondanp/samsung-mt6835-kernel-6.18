/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __GED_GE_H__
#define __GED_GE_H__

#include <linux/types.h>
#include <ged_type.h>

/* Must be the same as item number in region_sizes[], which in
 * /vendor/mediatek/proprietary/hardware/gralloc_extra/ge_misc.cpp
 */
#define GE_ALLOC_STRUCT_NUM 22
/* So far, the max region size we use is 2572 bytes (64 bits).
 * Use the fixed region size to allocate for security.
 */
#define GE_MAX_REGION_SIZE 2572
/* The ioctl in/out buffer sizes we need at least are in a rane (64 bits):
 * (328 <= size <= (16 + ge_region_size)) bytes.
 */
#define GED_BRIDGE_BUFFER_SIZE (16 + GE_MAX_REGION_SIZE)

GED_ERROR ged_ge_init(void);
int ged_ge_exit(void);
int ged_ge_alloc(int region_num, uint32_t *region_sizes);
int ged_ge_get(int ge_fd, int region_id, int u32_offset,
	int u32_size, uint32_t *output_data);
int ged_ge_set(int ge_fd, int region_id, int u32_offset,
	int u32_size, uint32_t *input_data);
int ged_dmabuf_set_name(int32_t share_fd, char *name);

#endif
