/* SPDX-License-Identifier: GPL-2.0 or MIT */
/* Copyright 2025 ARM Limited. All rights reserved. */

#ifndef __PANTHOR_AM_DISCOVER_H__
#define __PANTHOR_AM_DISCOVER_H__

#include <linux/bitfield.h>
#include <linux/io.h>
#include <linux/wordpart.h>

#define AM_ID 0x0
#define   AM_ID_ARCH_MAJOR(x)			FIELD_GET(GENMASK_ULL(63, 56), x)
#define   AM_ID_ARCH_MINOR(x)			FIELD_GET(GENMASK_ULL(55, 48), x)
#define   AM_ID_ARCH_REV(x)			FIELD_GET(GENMASK_ULL(47, 40), x)
#define   AM_ID_PROD_MAJOR(x)			FIELD_GET(GENMASK_ULL(39, 32), x)
#define   AM_ID_VER_MAJOR(x)			FIELD_GET(GENMASK_ULL(23, 16), x)
#define   AM_ID_VER_MINOR(x)			FIELD_GET(GENMASK_ULL(15, 8), x)
#define   AM_ID_VER_STATUS(x)			FIELD_GET(GENMASK_ULL(7, 0), x)

#define AM_UNIT_FEATURES 0x8
#define   AM_UNIT_FEATURES_PARTITIONS(x)	FIELD_GET(GENMASK(7, 0), x)
#define   AM_UNIT_FEATURES_ACCESS_WINDOWS(x)	FIELD_GET(GENMASK(15, 8), x)
#define   AM_UNIT_FEATURES_SLICES(x)		FIELD_GET(GENMASK(23, 16), x)
#define   AM_UNIT_FEATURES_RESOURCE_GROUPS(x)	FIELD_GET(GENMASK(31, 24), x)


struct panthor_am_discover {
	u64 am_id;
	u64 am_unit_features;
};


static inline u32 gpu_read(void __iomem *iomem, u32 reg)
{
	return readl(iomem + reg);
}

static inline u64 gpu_read64(void __iomem *iomem, u32 reg)
{
	return (u64)gpu_read(iomem, reg) | ((u64)gpu_read(iomem, reg + 4) << 32);
}

static inline void gpu_read128(void __iomem *iomem, u32 reg, u64 *dest)
{
	dest[0] = gpu_read64(iomem, reg);
	dest[1] = gpu_read64(iomem, reg + 8);
}

static inline void gpu_write(void __iomem *iomem, u32 reg, u32 val)
{
	writel(val, iomem + reg);
}

static inline void gpu_write64(void __iomem *iomem, u32 reg, u64 val)
{
	gpu_write(iomem, reg, lower_32_bits(val));
	gpu_write(iomem, reg + 4, upper_32_bits(val));
}

static inline void gpu_write128(void __iomem *iomem, u32 reg, u64 *src)
{
	gpu_write64(iomem, reg, src[0]);
	gpu_write64(iomem, reg + 8, src[1]);
}

static inline int panthor_am_discover_init(struct panthor_am_discover *props, void __iomem *iomem)
{
	props->am_id = gpu_read64(iomem, AM_ID);
	if (!props->am_id)
		return -ENODEV;

	props->am_unit_features = gpu_read64(iomem, AM_UNIT_FEATURES);


	return 0;
}



#endif /* __PANTHOR_AM_DISCOVER_H__ */
