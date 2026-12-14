// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 * Copyright (c) 2025 Daniel Chang <yu-shuo.chang@mediatek.com>
 */

#include <linux/device.h>
#include <linux/arm-smccc.h>
#include <linux/soc/mediatek/mtk_sip_svc.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/platform_device.h>
#include <soc/mediatek/emi.h>

struct emi_qos_test {
	unsigned int emi_cen_cnt;
	unsigned int base_id;
	unsigned int offset;
};

/* global pointer for sysfs operations*/
static struct emi_qos_test *qos_test;

static ssize_t emi_qos_test_show(struct device_driver *driver, char *buf)
{
	struct arm_smccc_res smc_res;
	unsigned int i;
	ssize_t len = 0;

	/* Check if qos_test is initialized */
	if (!qos_test) {
		return scnprintf(buf, PAGE_SIZE,
			"Error: driver not probed yet\n");
	}

	len += scnprintf(buf + len, PAGE_SIZE - len,
		"base_id: %u, offset: 0x%x, emi_cen_cnt: %u\n\n",
		qos_test->base_id, qos_test->offset, qos_test->emi_cen_cnt);

	/* Make SMC calls based on emi_cen_cnt */
	for (i = 0; i < qos_test->emi_cen_cnt; i++) {
		/* SMC call with MTK_EMI_QOS_TEST
		 * Parameters:
		 *   a0: MTK_SIP_EMIMPU_CONTROL
		 *   a1: MTK_EMI_QOS_TEST (operation type)
		 *   a2: base_id (fixed)
		 *   a3: offset
		 *   a4: i (iteration index)
		 */
		arm_smccc_smc(MTK_SIP_EMIMPU_CONTROL,
			      MTK_EMI_QOS_TEST,
			      qos_test->base_id,
			      qos_test->offset,
			      i,
			      0, 0, 0,
			      &smc_res);

		len += scnprintf(buf + len, PAGE_SIZE - len,
			"[%u] base_id=%u offset=0x%x idx=%u: val=0x%lx\n",
			i, qos_test->base_id, qos_test->offset, i, smc_res.a1);

		/* Check if buffer is getting full */
		if (len >= PAGE_SIZE - 100) {
			len += scnprintf(buf + len, PAGE_SIZE - len,
				"... output truncated (buffer full)\n");
			break;
		}
	}

	return len;
}

static ssize_t emi_qos_test_store
	(struct device_driver *driver, const char *buf, size_t count)
{
	unsigned int base_id, offset;
	int ret = 0, n;

	n = sscanf(buf, "%10u %10x\n", &base_id, &offset);

	if ((n != 2)) {
		pr_info("%s: Please enter correct input format. n=%d\n", __func__, n);
		goto out;
	}

	pr_info("%s: %u 0x%x\n",
				__func__, base_id, offset);

	qos_test->base_id = base_id;
	qos_test->offset = offset;

out:
	return ret ? : count;
}

static DRIVER_ATTR_RW(emi_qos_test);

static void emi_qos_test_remove(struct platform_device *pdev)
{
	dev_info(&pdev->dev, "driver removed\n");
	qos_test = NULL;
}

static int emi_qos_test_probe(struct platform_device *pdev)
{
	struct device_node *emiqos_node = pdev->dev.of_node;
	struct device_node *emicen_node =
		of_parse_phandle(emiqos_node, "mediatek,emi-reg", 0);
	struct emi_qos_test *qtest;

	if (!emicen_node) {
		dev_err(&pdev->dev, "No emi-reg\n");
		return -ENXIO;
	}

	qtest = devm_kzalloc(&pdev->dev,
		sizeof(struct emi_qos_test), GFP_KERNEL);
	if (!qtest)
		return -ENOMEM;

	qtest->emi_cen_cnt = of_property_count_elems_of_size(
			emicen_node, "reg", sizeof(unsigned int) * 4);
	if (qtest->emi_cen_cnt <= 0) {
		dev_err(&pdev->dev, "No reg\n");
		return -ENXIO;
	}

	qos_test = qtest;

	dev_info(&pdev->dev, "driver probed\n");

	return 0;
}

static const struct of_device_id emi_qos_test_of_ids[] = {
	{.compatible = "mediatek,emi-qos-test",},
	{}
};

static struct platform_driver emi_qos_test_drv = {
	.probe = emi_qos_test_probe,
	.remove = emi_qos_test_remove,
	.driver = {
		.name = "emi_qos_test_drv",
		.owner = THIS_MODULE,
		.of_match_table = emi_qos_test_of_ids,
	},
};

static void __exit emi_qos_test_exit(void)
{
	pr_info("emi qos test unloaded\n");

	driver_remove_file(&emi_qos_test_drv.driver,
					&driver_attr_emi_qos_test);

	platform_driver_unregister(&emi_qos_test_drv);

}
static int __init emi_qos_test_init(void)
{
	int ret;

	pr_info("emi qos test loaded\n");

	ret = platform_driver_register(&emi_qos_test_drv);
	if (ret) {
		pr_info("emi qos test: failed to register driver\n");
		return ret;
	}

	ret = driver_create_file(&emi_qos_test_drv.driver,
							&driver_attr_emi_qos_test);
	if (ret) {
		pr_info("emi qos test: failed to create control file\n");
		return ret;
	}

	return 0;
}

module_init(emi_qos_test_init);
module_exit(emi_qos_test_exit);

MODULE_DESCRIPTION("MediaTek EMI QoS Test Driver");
MODULE_LICENSE("GPL");
