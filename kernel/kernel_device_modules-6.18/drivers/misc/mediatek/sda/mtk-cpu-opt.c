// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include <linux/arm-smccc.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/kernel.h>
#include <linux/kthread.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_device.h>
#include <linux/platform_device.h>
#include <linux/printk.h>
#include <linux/soc/mediatek/mtk_sip_svc.h>
#include "sda.h"

#define TAG "CPU-Errata"
static unsigned int cpu_errata_opt;

static void init_cpu_errata_opt(void)
{
	struct arm_smccc_res res;

	cpu_errata_opt = 1;

	arm_smccc_smc(MTK_SIP_SDA_CONTROL, SDA_ERRATA_WORKAROUND_CTRL, ERRATA_STATUS_GET,
		0, 0, 0, 0, 0, &res);
	if (res.a0 == ERRATA_DISABLE || res.a0 == ERRATA_ENABLE) {
		pr_info("%s: %s successfully: %lu\n", TAG, __func__, res.a0);
		cpu_errata_opt = res.a0;
	}

}

static int set_cpu_errata_opt(const char *buf,
				const struct kernel_param *kp)
{
	int ret;
	unsigned int val = NR_ERRATA_CTRL;
	struct arm_smccc_res res;

	ret = kstrtouint(buf, 0, &val);
	if (val >= NR_ERRATA_CTRL)
		ret = -EINVAL;

	if (!ret) {
		if(val == ERRATA_DISABLE) {
			arm_smccc_smc(MTK_SIP_SDA_CONTROL, SDA_ERRATA_WORKAROUND_CTRL, ERRATA_DISABLE,
				0, 0, 0, 0, 0, &res);
			if (res.a0) {
				pr_info("%s: %s ERRATA_DISABLE successfully\n", TAG, __func__);
				return 0;
			}
		}
		if(val == ERRATA_ENABLE) {
			arm_smccc_smc(MTK_SIP_SDA_CONTROL, SDA_ERRATA_WORKAROUND_CTRL, ERRATA_ENABLE,
				0, 0, 0, 0, 0, &res);
			if (res.a0) {
				pr_info("%s: %s ERRATA_ENABLE successfully\n", TAG, __func__);
				return 0;
			}
		}
		cpu_errata_opt = val;
	}

	return ret;
}

struct cpu_opt_driver {
	struct device *dev;
	struct task_struct *monitor_task;
};

static int cpu_opt_monitor_thread(void *data)
{
	struct cpu_opt_driver *cpu_opt = data;
	struct arm_smccc_res res;

	while (!kthread_should_stop()) {
		dev_dbg(cpu_opt->dev, "%s: periodic check\n", __func__);
		/* Call SMC to get CME status */
		arm_smccc_smc(MTK_SIP_SDA_CONTROL, SDA_ERRATA_WORKAROUND_CTRL, ERRATA_CME_4006934,
				0, 0, 0, 0, 0, &res);
		msleep_interruptible(1000);
	}

	return 0;
}

static int mtk_cpu_opt_set_feature(struct device *dev)
{
	struct arm_smccc_res res;

	/* Call SMC to set CPU feature (CME PPU state) without address parameter */
	arm_smccc_smc(MTK_SIP_SDA_CONTROL, SDA_MTK_CPU_OPT, MTK_SET_CPU_OPT, 0,
			0, 0, 0, 0, &res);

	if (res.a0) {
		dev_err(dev, "%s: failed to set CPU feature (ret=0x%lx)\n",
				__func__, res.a0);
		return -EFAULT;
	}

	dev_info(dev, "%s: successfully set CPU feature\n", __func__);

	return 0;
}

static int mtk_cpu_opt_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct cpu_opt_driver *cpu_opt;
	struct device_node *node;
	struct tag_chipid *chipid;
	int ret;

	dev_info(dev, "MTK CPU OPT driver probed\n");

	cpu_opt = devm_kzalloc(dev, sizeof(*cpu_opt), GFP_KERNEL);
	if (!cpu_opt)
		return -ENOMEM;

	cpu_opt->dev = dev;
	platform_set_drvdata(pdev, cpu_opt);

	/* Directly set CPU feature via SMC call */
	ret = mtk_cpu_opt_set_feature(dev);
	if (ret) {
		dev_err(dev, "Failed to set CPU feature\n");
		return ret;
	}

	/* Set CPU errata options */
	init_cpu_errata_opt();

	/* Set MT6995 CME errata: 4006934 workaround */
	node = of_find_node_by_path("/chosen");

	if (!node)
		node = of_find_node_by_path("/chosen@0");

	if (node) {
		chipid = (struct tag_chipid *) of_get_property(node,
				"atag,chipid", NULL);
		if (!chipid)
			return 0;

		pr_info("get chipid 0x%x:0x%x:0x%x:0x%x.\n",
			chipid->hw_code, chipid->hw_subcode, chipid->hw_ver, chipid->sw_ver);

		if (chipid->hw_code == 0x1529 && chipid->hw_subcode == 0x8a00) {
			cpu_opt->monitor_task = kthread_run(cpu_opt_monitor_thread, cpu_opt,
					    "cpu_opt_monitor");
			if (IS_ERR(cpu_opt->monitor_task)) {
				dev_err(dev, "Failed to create monitor kthread\n");
				return PTR_ERR(cpu_opt->monitor_task);
			}
		}
	}

	dev_info(dev, "MTK CPU OPT driver probe completed successfully\n");

	return 0;
}

static void mtk_cpu_opt_remove(struct platform_device *pdev)
{
	struct cpu_opt_driver *cpu_opt = platform_get_drvdata(pdev);

	if (cpu_opt->monitor_task)
		kthread_stop(cpu_opt->monitor_task);

	dev_info(&pdev->dev, "MTK CPU OPT driver removed\n");
}

static const struct of_device_id mtk_cpu_opt_of_ids[] = {
	{ .compatible = "mediatek,mtk-cpu-opt", },
	{}
};

static struct platform_driver mtk_cpu_opt_drv = {
	.driver = {
		.name = "mtk-cpu-opt",
		.bus = &platform_bus_type,
		.owner = THIS_MODULE,
		.of_match_table = mtk_cpu_opt_of_ids,
	},
	.probe = mtk_cpu_opt_probe,
	.remove = mtk_cpu_opt_remove,
};

static int __init mtk_cpu_opt_init(void)
{
	int ret;

	ret = platform_driver_register(&mtk_cpu_opt_drv);
	if (ret) {
		pr_err("mtk-cpu-opt: failed to register driver\n");
		return ret;
	}

	pr_info("mtk-cpu-opt driver initialized\n");

	return 0;
}

static void __exit mtk_cpu_opt_exit(void)
{
	platform_driver_unregister(&mtk_cpu_opt_drv);
}

module_init(mtk_cpu_opt_init);
module_exit(mtk_cpu_opt_exit);

static const struct kernel_param_ops cpu_errata_opt_param_ops = {
	.set = set_cpu_errata_opt,
	.get = param_get_uint,
};

param_check_uint(cpu_errata_opt, &cpu_errata_opt);
module_param_cb(cpu_errata_opt, &cpu_errata_opt_param_ops, &cpu_errata_opt, 0644);
MODULE_PARM_DESC(cpu_errata_opt, "enable cpu_errata_opt features if needed");
MODULE_DESCRIPTION("MediaTek CPU Feature Optimization Driver");
MODULE_LICENSE("GPL");
