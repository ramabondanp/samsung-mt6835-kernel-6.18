// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2023 MediaTek Inc.
 */

#ifdef pr_fmt
#undef pr_fmt
#endif
#define pr_fmt(fmt)    "iommu_engine: test " fmt

#include <linux/iopoll.h>

#include "iommu_engine.h"

#ifdef IOMMU_ENGINE_EN

#define F_BIT_SET(bit)			(1<<(bit))
#define F_BIT_VAL(val, bit)		((!!(val))<<(bit))
#define ENG_POLL_TIMEOUT_US		(1000000) /* 1s */
#define ENG_BUFLEN			(SZ_4K)
#define TOP_ADDR(addr)			((unsigned int)((addr >> 32) & GENMASK(3, 0)))
#define LOW_ADDR(addr)			((unsigned int)(addr & GENMASK(31, 0)))

/* CQDMA definitions */
#define CQDMA_EN			(0x8)
#define CQDMA_EN_BIT			F_BIT_SET(0)

#define CQDMA_SRC_ADDR			(0x1C)
#define CQDMA_SRC_ADDR2			(0x60)
#define CQDMA_DST_ADDR			(0x20)
#define CQDMA_DST_ADDR2			(0x64)
#define CQDMA_LEN			(0x24)

/* MM fake engine definitions */
#define	FAKE_ENG_EN			(0x0)
#define	ENG_EN				F_BIT_SET(0)

#define	FAKE_ENG_RST			(0x4)
#define	ENG_RESET			F_BIT_SET(0)

#define FAKE_ENG_CON0			(0xC)
#define ENG_RD_DIS			F_BIT_SET(0)
#define ENG_WR_DIS			F_BIT_SET(1)
#define ENG_PAT_MODE			GENMASK(16, 13)
#define ENG_PAT_MODE_ALL_0		(0x0)


#define FAKE_ENG_CON1			(0x10)
/* number of read command in 1 burst read */
#define RD_CMD_AMOUNT			GENMASK(4, 0)
/* number of write command in 1 burst write */
#define WR_CMD_AMOUNT			GENMASK(9, 5)
#define CMD_AMOUNT_16			(0x10)

#define FAKE_ENG_CON2			(0x14)
#define ENG_BURST_LEN			GENMASK(3, 0)
#define BURST_LEN_8			(0x7)
#define ENG_BURST_SZ			GENMASK(6, 4)
#define BURST_SZ_16B			(0x4)
#define BURST_SZ_32B			(0x5)
#define ENG_PROT			GENMASK(9, 7)
#define ENG_PROT_PRIV			(0x1)
#define ENG_PROT_NSEC			(0x2)
#define ENG_PROT_INST			(0x4)

/* number of group */
#define	FAKE_ENG_CON3			(0x18)

#define	FAKE_ENG_START_ADDR		(0x1C)
#define	FAKE_ENG_IDLE			(0xB4)
#define ENG_IS_IDLE			F_BIT_SET(0)

#define	FAKE_ENG_ADDR			(0x24)
#define	FAKE_ENG_HASH			(0xB8)
#define	FAKE_ENG_MODE			(0xFFC)
#define	MODE_ON				F_BIT_SET(0)

static struct dma_engine_data *dma_engine_data[DMA_ENGINE_NUM];

static void cqdma_set(unsigned long src, unsigned long dst, unsigned int sz)
{
	void __iomem *base = dma_engine_data[DMA_ENGINE_CQDMA]->base;
	u32 regval = 0;
	int ret = 0;

	/* src */
	writel_relaxed(TOP_ADDR(src), base + CQDMA_SRC_ADDR2);
	writel_relaxed(LOW_ADDR(src), base + CQDMA_SRC_ADDR);
	/* dst */
	writel_relaxed(TOP_ADDR(dst), base + CQDMA_DST_ADDR2);
	writel_relaxed(LOW_ADDR(dst), base + CQDMA_DST_ADDR);
	/* len */
	writel_relaxed(sz, base + CQDMA_LEN);
	/* trigger */
	writel_relaxed(CQDMA_EN_BIT, base + CQDMA_EN);

	ret = readl_relaxed_poll_timeout(base + CQDMA_EN, regval,
					 FIELD_GET(CQDMA_EN_BIT, regval) == 0,
					 1, ENG_POLL_TIMEOUT_US);
	if(ret)
		pr_info("%s, engine polling not responding", __func__);
	else
		pr_info("%s, engine polling done", __func__);
}

static int cqdma_access(dma_addr_t dma0addr, void *va0, dma_addr_t dma1addr, void *va1, size_t sz)
{
	unsigned char *ptr0 = (unsigned char *)va0;
	unsigned char *ptr1 = (unsigned char *)va1;
	int i;

	for (i = 0; i < sz; i++) {
		ptr0[i] = 0xc;
		ptr1[i] = 0xf;
	}

	cqdma_set(dma0addr, dma1addr, sz);

	for (i = 0; i < sz; i++) {
		if (ptr1[i] != 0xc) {
			pr_info("%s, dma copy data failed, ptr1[%d]=0x%x\n", __func__, i, ptr1[i]);
			return -1;
		}
	}
	pr_info("%s success, dma0addr:0x%llx, dma1addr:0x%llx, sz:0x%zx\n", __func__, dma0addr,
		dma1addr, sz);

	return 0;
}

static void mm_fk_eng_set(unsigned long dma_addr, unsigned int sz) {
	const u32 group_sz = CMD_AMOUNT_16 * (BURST_LEN_8 + 1) * (1 << BURST_SZ_16B);
	void __iomem *base = dma_engine_data[DMA_ENGINE_MMINFRA]->base;
	u32 group_num = sz / group_sz;
	u32 regval = 0;
	int ret;

	writel_relaxed(MODE_ON, base + FAKE_ENG_MODE);
	writel_relaxed(ENG_RESET, base + FAKE_ENG_RST);

	writel_relaxed(LOW_ADDR(dma_addr), base + FAKE_ENG_START_ADDR);
	writel_relaxed(TOP_ADDR(dma_addr), base + FAKE_ENG_ADDR);

	writel_relaxed(0, base + FAKE_ENG_HASH);
	writel_relaxed(ENG_RD_DIS | FIELD_PREP(ENG_PAT_MODE, ENG_PAT_MODE_ALL_0),
		       base + FAKE_ENG_CON0);
	writel_relaxed(FIELD_PREP(ENG_BURST_LEN, BURST_LEN_8) |
		       FIELD_PREP(ENG_BURST_SZ, BURST_SZ_16B) |
		       FIELD_PREP(ENG_PROT, ENG_PROT_NSEC),
		       base + FAKE_ENG_CON2);

	writel_relaxed(FIELD_PREP(WR_CMD_AMOUNT, CMD_AMOUNT_16), base + FAKE_ENG_CON1);
	/* write (group_num * cmd_num * burst_len * burst_sz)byte to all 0 */
	writel_relaxed(group_num, base + FAKE_ENG_CON3);

	writel_relaxed(0, base + FAKE_ENG_RST);
	writel_relaxed(ENG_EN, base + FAKE_ENG_EN);
	ret = readl_relaxed_poll_timeout(base + FAKE_ENG_IDLE, regval,
					 regval == ENG_IS_IDLE,
					 1, ENG_POLL_TIMEOUT_US);
	if(ret)
		pr_info("%s, engine polling not responding", __func__);

	pr_info("%s: mod:%d, addr:0x%x_%08x, en:%d, con0:0x%x, con1:0x%x, con2:0x%x, con3:0x%x\n",
		__func__, readl_relaxed(base + FAKE_ENG_MODE),
		readl_relaxed(base + FAKE_ENG_ADDR),
		readl_relaxed(base + FAKE_ENG_START_ADDR),
		readl_relaxed(base + FAKE_ENG_EN),
		readl_relaxed(base + FAKE_ENG_CON0),
		readl_relaxed(base + FAKE_ENG_CON1),
		readl_relaxed(base + FAKE_ENG_CON2),
		readl_relaxed(base + FAKE_ENG_CON3));

	writel_relaxed(0, base + FAKE_ENG_MODE);
	writel_relaxed(0, base + FAKE_ENG_EN);
}

static int mm_fk_eng_access(dma_addr_t dma_addr, void *va, size_t sz)
{
	unsigned char *ptr = (unsigned char *)va;
	int i;

	for (i = 0; i < sz; i++)
		ptr[i] = 0xff;

	mm_fk_eng_set(dma_addr, sz);

	for (i = 0; i < sz; i++) {
		if (ptr[i] != 0) {
			pr_info("%s, dma copy data failed, ptr[%d]=0x%x\n", __func__, i, ptr[i]);
			return -1;
		}
	}
	pr_info("%s success, dma_addr:0x%llx, sz:0x%zx\n", __func__, dma_addr, sz);

	return 0;
}

int engine_access(int engine, struct device *dev, struct dma_device_res *res)
{
	int ret = 0;

	switch (engine) {
	case DMA_ENGINE_CQDMA:
		ret = cqdma_access(res[0].dma_addr, res[0].vaddr,
				   res[1].dma_addr, res[1].vaddr,
				   ENG_BUFLEN);
		break;
	case DMA_ENGINE_MMINFRA:
		ret = mm_fk_eng_access(res[0].dma_addr, res[0].vaddr, ENG_BUFLEN);
		break;
	default:
		pr_info("%s not support engine(%d)\n", __func__, engine);
		ret = -EINVAL;
		break;
	}

	return ret;
}
EXPORT_SYMBOL_GPL(engine_access);

static int generic_init_engine(int engine, struct device *dev)
{
	const char *MMAP_REG_PROP_NAME = "dma-mmap-reg";
	struct dma_engine_data *data;
	const __be32 *p;
	u64 base, size;
	int len;

	if (engine < 0 || engine >= DMA_ENGINE_NUM) {
	    pr_info("%s: invalid engine(%d)\n", __func__, engine);
	    return -EINVAL;
	}

	data = devm_kzalloc(dev, sizeof(*data), GFP_KERNEL);
	if (!data)
		return -ENOMEM;

	p = of_get_property(dev->of_node, MMAP_REG_PROP_NAME, &len);
	if (!p || len < 2) {
		pr_info("parse engine(%d) reg failed", engine);
		return -EINVAL;
	}
	base = of_read_number(p++, 1);
	size = of_read_number(p, 1);
	data->base = ioremap(base, size);
	if (!data->base) {
		pr_info("map engine(%d) reg failed", engine);
		return -ENOMEM;
	}

	data->engine = engine;
	data->dev = dev;
	dma_engine_data[engine] = data;

	return 0;
}

int engine_init(int engine, struct device *dev)
{
	int ret = 0;

	switch (engine) {
	case DMA_ENGINE_CQDMA:
	case DMA_ENGINE_MMINFRA:
		ret = generic_init_engine(engine, dev);
		break;
	default:
		pr_info("%s not support engine(%d)\n", __func__, engine);
		ret = -EINVAL;
		break;
	}

	return ret;
}
EXPORT_SYMBOL_GPL(engine_init);
#endif

MODULE_DESCRIPTION("MediaTek IOMMU test engine");
MODULE_LICENSE("GPL");
