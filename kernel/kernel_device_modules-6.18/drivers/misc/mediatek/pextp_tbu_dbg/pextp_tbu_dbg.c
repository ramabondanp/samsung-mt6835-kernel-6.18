// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <linux/device.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/pm.h>
#include <linux/seq_file.h>

#include <mtk-iommu-util.h>

#define LINE_SZ		(130)

#define SMMU_GLB_CTL0		0x000
#define SMMU_GLB_CTL1		0x004
#define SMMU_GLB_CTL2		0x008
#define SMMU_GLB_CTL4		0x010
#define SMMU_GLB_CTL6		0x018

#define SMMU_GLB_MON0		0x050
#define SMMU_GLB_MON1		0x054
#define SMMU_GLB_MON2		0x058
#define SMMU_GLB_MON3		0x05C
#define SMMU_GLB_MON4		0x060

#define SMMU_PMU_CTL0		0x070
#define SMMU_PMU_MON0		0x074
#define SMMU_LMU_CTL0		0x078

#define SMMU_IRQ_STA		0x080
#define SMMU_IRQ_ACK		0x084
#define SMMU_IRQ_ACK_CNT	0x0088
#define SMMU_IRQ_DIS		0x08C

#define SMMU_IRQ_CNT		0x100

#define SMMU_TBU0_CTL0		0x300
#define SMMU_TBU0_CTL1		0x304
#define SMMU_TBU0_CTL2		0x308
#define SMMU_TBU0_CTL4		0x310
#define SMMU_TBU0_CTL5		0x314
#define SMMU_TBU0_CTL6		0x318
#define SMMU_TBU0_CTL7		0x31C

#define SMMU_TBU0_MON0		0x330
#define SMMU_TBU0_MON1		0x334
#define SMMU_TBU0_MON2		0x338
#define SMMU_TBU0_MON3		0x33C
#define SMMU_TBU0_MON4		0x340
#define SMMU_TBU0_MON5		0x344
#define SMMU_TBU0_MON6		0x348
#define SMMU_TBU0_MON7		0x34C
#define SMMU_TBU0_MON8		0x350
#define SMMU_TBU0_MON9		0x354
#define SMMU_TBU0_MON10		0x358

#define SMMU_TBU0_DBG0		0x360
#define SMMU_TBU0_DBG1		0x364
#define SMMU_TBU0_DBG2		0x368
#define SMMU_TBU0_DBG3		0x36C
#define SMMU_TBU0_DBG4		0x370
#define SMMU_TBU0_DBG5		0x374

#define SMMU_TBU0_RTFM0		0x380
#define SMMU_TBU0_RTFM1		0x384
#define SMMU_TBU0_RTFM2		0x388

#define SMMU_TBU0_WTFM0		0x390
#define SMMU_TBU0_WTFM1		0x394
#define SMMU_TBU0_WTFM2		0x398

#define SMMU_TBU0_MON11		0x3d0
#define SMMU_TBU0_MON12		0x3d4
#define SMMU_TBU0_MON13		0x3d8

#define pextp_smmu_dump(file, fmt, args...)		\
	do {						\
		if (file) {				\
			seq_printf(file, fmt, ##args);	\
		} else {				\
			pr_info(fmt, ##args);		\
		}					\
	} while (0)

struct smmu_tbu_reg {
	u32 offset;
	char *name;
};

struct pextp_tbu_data {
	struct smmu_tbu_reg *pextp_tbu_regs;
	int size;
};

/**
 * struct pextp_tbu_info - PEXTP sys TBU information
 * @dev: pointer to PEXTP TBU device
 * @base: IO mapped PEXTP TBU register base
 */
struct pextp_tbu_info {
	struct device *dev;
	void __iomem *base;
	struct pextp_tbu_data *data;
};

static int pextp_tbu_pm_get(struct smmu_tbu_device *tbu)
{
	struct pextp_tbu_info *pextp_tbu = dev_get_drvdata(tbu->dev);

	if (!pextp_tbu)
		return -ENODEV;

	/* To-do: Check PEXTP TBU alive or not */

	return 0;
}

static int pextp_tbu_pm_put(struct smmu_tbu_device *tbu)
{
	/* Nothing to do here */
	return 0;
}

static void _pextp_tbu_dbg_dump(struct pextp_tbu_info *pextp_tbu, struct seq_file *s)
{
	struct smmu_tbu_reg *pextp_tbu_regs;
	char output[LINE_SZ];
	int offset = 0;
	u32 i, val;

	if (!pextp_tbu->data) {
		dev_info(pextp_tbu->dev, "TBU register info not found\n");
		return;
	}

	pextp_tbu_regs = pextp_tbu->data->pextp_tbu_regs;

	for (i = 0; i < pextp_tbu->data->size;) {
		val = readl_relaxed(pextp_tbu->base + pextp_tbu_regs[i].offset);
		offset += snprintf(output + offset, LINE_SZ - offset, "%-11s:0x%03x=0x%-8x",
				   pextp_tbu_regs[i].name, pextp_tbu_regs[i].offset, val);

		if (++i % 4 == 0 || i == pextp_tbu->data->size) {
			pextp_smmu_dump(s, "%s\n", output);
			offset = 0;
		} else {
			offset += snprintf(output + offset, LINE_SZ - offset, " ");
		}
	}
}

static void pextp_tbu_dbg_dump(struct smmu_tbu_device *tbu, struct seq_file *s)
{
	struct pextp_tbu_info *pextp_tbu = dev_get_drvdata(tbu->dev);

	if (!pextp_tbu)
		return;

	dev_info(pextp_tbu->dev, "Dump PEXTP TBU register\n");

	if (pextp_tbu_pm_get(tbu)) {
		dev_info(pextp_tbu->dev, "TBU power check fail\n");
		return;
	}

	/* PEXTP TBU debug dump */
	_pextp_tbu_dbg_dump(pextp_tbu, s);
}

static struct smmu_tbu_impl pextp_tbu_impl = {
	.pm_get = pextp_tbu_pm_get,
	.pm_put = pextp_tbu_pm_put,
	.debug_dump = pextp_tbu_dbg_dump,
};

static struct smmu_tbu_device pextp_tbu_device = {
	.impl = &pextp_tbu_impl,
};

static int pextp_tbu_register(struct pextp_tbu_info *pextp_tbu)
{
	int ret;

	INIT_LIST_HEAD(&pextp_tbu_device.node);
	pextp_tbu_device.dev = pextp_tbu->dev;
	pextp_tbu_device.type = SOC_SMMU;
	pextp_tbu_device.tbu_base = pextp_tbu->base;
	pextp_tbu_device.tbu_cnt = 1;

	ret = mtk_smmu_register_tbu(&pextp_tbu_device);
	dev_info(pextp_tbu->dev, "%s: register TBU device: %d\n",
		 __func__, ret);

	return ret;
}

static void pextp_tbu_unregister(struct pextp_tbu_info *pextp_tbu)
{
	int ret;

	ret = mtk_smmu_unregister_tbu(&pextp_tbu_device);
	if (ret)
		dev_info(pextp_tbu->dev, "Failed to unregister PEXTP TBU: %d\n",
			 ret);
}

static int pextp_tbu_dbg_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct pextp_tbu_info *pextp_tbu;
	struct resource *regs;
	int ret;

	pextp_tbu = devm_kzalloc(dev, sizeof(struct pextp_tbu_info), GFP_KERNEL);
	if (!pextp_tbu)
		return -ENOMEM;

	regs = platform_get_resource_byname(pdev, IORESOURCE_MEM, "pextp-tbu");
	if (!regs)
		return -EINVAL;

	pextp_tbu->base = devm_ioremap_resource(dev, regs);
	if (IS_ERR(pextp_tbu->base)) {
		dev_info(dev, "failed to map register base\n");
		return PTR_ERR(pextp_tbu->base);
	}

	pextp_tbu->dev = dev;
	pextp_tbu->data = (struct pextp_tbu_data *)of_device_get_match_data(dev);
	platform_set_drvdata(pdev, pextp_tbu);

	ret = pextp_tbu_register(pextp_tbu);
	if (ret) {
		dev_info(dev, "failed to register TBU device\n");
		return ret;
	}

	return 0;
}

static void pextp_tbu_dbg_remove(struct platform_device *pdev)
{
	struct pextp_tbu_info *pextp_tbu = platform_get_drvdata(pdev);

	pextp_tbu_unregister(pextp_tbu);
}

static int __maybe_unused pextp_tbu_dbg_suspend_noirq(struct device *dev)
{
	return 0;
}

static int __maybe_unused pextp_tbu_dbg_resume_noirq(struct device *dev)
{
	return 0;
}

static const struct dev_pm_ops pextp_tbu_dbg_pm_ops = {
	SET_NOIRQ_SYSTEM_SLEEP_PM_OPS(pextp_tbu_dbg_suspend_noirq,
				      pextp_tbu_dbg_resume_noirq)
};

static struct smmu_tbu_reg pextp_tbu_regs_mt6995[] = {
	{ SMMU_GLB_CTL0, "GLB_CTL0" },
	{ SMMU_GLB_CTL1, "GLB_CTL1" },
	{ SMMU_GLB_CTL2, "GLB_CTL2" },
	{ SMMU_GLB_CTL4, "GLB_CTL4" },
	{ SMMU_GLB_CTL6, "GLB_CTL6" },
	{ SMMU_GLB_MON0, "GLB_MON0" },
	{ SMMU_GLB_MON1, "GLB_MON1" },
	{ SMMU_GLB_MON2, "GLB_MON2" },
	{ SMMU_GLB_MON3, "GLB_MON3" },
	{ SMMU_GLB_MON4, "GLB_MON4" },
	{ SMMU_PMU_CTL0, "PMU_CTL0" },
	{ SMMU_PMU_MON0, "PMU_MON0" },
	{ SMMU_LMU_CTL0, "LMU_CTL0" },
	{ SMMU_IRQ_STA, "IRQ_STA" },
	{ SMMU_IRQ_ACK, "IRQ_ACK" },
	{ SMMU_IRQ_ACK_CNT, "IRQ_ACK_CNT" },
	{ SMMU_IRQ_DIS, "IRQ_DIS" },
	{ SMMU_IRQ_CNT, "IRQ_CNT" },
	{ SMMU_TBU0_CTL0, "TBU0_CTL0" },
	{ SMMU_TBU0_CTL1, "TBU0_CTL1" },
	{ SMMU_TBU0_CTL2, "TBU0_CTL2" },
	{ SMMU_TBU0_CTL4, "TBU0_CTL4" },
	{ SMMU_TBU0_CTL5, "TBU0_CTL5" },
	{ SMMU_TBU0_CTL6, "TBU0_CTL6" },
	{ SMMU_TBU0_CTL7, "TBU0_CTL7" },
	{ SMMU_TBU0_MON0, "TBU0_MON0" },
	{ SMMU_TBU0_MON1, "TBU0_MON1" },
	{ SMMU_TBU0_MON2, "TBU0_MON2" },
	{ SMMU_TBU0_MON3, "TBU0_MON3" },
	{ SMMU_TBU0_MON4, "TBU0_MON4" },
	{ SMMU_TBU0_MON5, "TBU0_MON5" },
	{ SMMU_TBU0_MON6, "TBU0_MON6" },
	{ SMMU_TBU0_MON7, "TBU0_MON7" },
	{ SMMU_TBU0_MON8, "TBU0_MON8" },
	{ SMMU_TBU0_MON9, "TBU0_MON9" },
	{ SMMU_TBU0_MON10, "TBU0_MON10" },
	{ SMMU_TBU0_DBG0, "TBU0_DBG0" },
	{ SMMU_TBU0_DBG1, "TBU0_DBG1" },
	{ SMMU_TBU0_DBG2, "TBU0_DBG2" },
	{ SMMU_TBU0_DBG3, "TBU0_DBG3" },
	{ SMMU_TBU0_DBG4, "TBU0_DBG4" },
	{ SMMU_TBU0_DBG5, "TBU0_DBG5" },
	{ SMMU_TBU0_RTFM0, "TBU0_RTFM0" },
	{ SMMU_TBU0_RTFM1, "TBU0_RTFM1" },
	{ SMMU_TBU0_RTFM2, "TBU0_RTFM2" },
	{ SMMU_TBU0_WTFM0, "TBU0_WTFM0" },
	{ SMMU_TBU0_WTFM1, "TBU0_WTFM1" },
	{ SMMU_TBU0_WTFM2, "TBU0_WTFM2" },
	{ SMMU_TBU0_MON11, "TBU0_MON11" },
	{ SMMU_TBU0_MON12, "TBU0_MON12" },
	{ SMMU_TBU0_MON13, "TBU0_MON13" },
};

static const struct pextp_tbu_data mt6995_data = {
	.pextp_tbu_regs = pextp_tbu_regs_mt6995,
	.size = ARRAY_SIZE(pextp_tbu_regs_mt6995),
};

static const struct of_device_id pextp_tbu_dbg_of_match[] = {
	{ .compatible = "mediatek,mt6995-pextp-tbu-dbg", .data = &mt6995_data },
	{},
};
MODULE_DEVICE_TABLE(of, pextp_tbu_dbg_of_match);

static struct platform_driver pextp_tbu_dbg_driver = {
	.probe = pextp_tbu_dbg_probe,
	.remove = pextp_tbu_dbg_remove,
	.driver = {
		.name = "pextp-tbu-dbg",
		.of_match_table = pextp_tbu_dbg_of_match,
		.pm = &pextp_tbu_dbg_pm_ops,
	},
};

static int __init pextp_tbu_dbg_init(void)
{
	return platform_driver_register(&pextp_tbu_dbg_driver);
}

static void __exit pextp_tbu_dbg_exit(void)
{
	platform_driver_unregister(&pextp_tbu_dbg_driver);
}

module_init(pextp_tbu_dbg_init);
module_exit(pextp_tbu_dbg_exit);
MODULE_LICENSE("GPL");
