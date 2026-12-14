// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2018 MediaTek Inc.
 *
 */

#include <linux/module.h>
#include <linux/of_device.h>
#include <linux/pm.h>
#include <linux/platform_device.h>
#include "mtk_imgsys-data-66.h"
#include "mtk_imgsys-probe.h"

int imgsys_dip_dbg_en;
module_param(imgsys_dip_dbg_en, int, 0644);

int imgsys_traw_dbg_en;
module_param(imgsys_traw_dbg_en, int, 0644);

int imgsys_pqdip_dbg_en;
module_param(imgsys_pqdip_dbg_en, int, 0644);

int imgsys_wpe_dbg_en;
module_param(imgsys_wpe_dbg_en, int, 0644);

int imgsys_omc_dbg_en;
module_param(imgsys_omc_dbg_en, int, 0644);

int imgsys_me_dbg_en;
module_param(imgsys_me_dbg_en, int, 0644);

int imgsys_mae_dbg_en;
module_param(imgsys_mae_dbg_en, int, 0644);

int imgsys_dfp_dbg_en;
module_param(imgsys_dfp_dbg_en, int, 0644);

int imgsys_dpe_dbg_en;
module_param(imgsys_dpe_dbg_en, int, 0644);

int imgsys_isc_ctrl;
module_param(imgsys_isc_ctrl, int, 0644);

int imgsys_isc_log_en;
module_param(imgsys_isc_log_en, int, 0644);

static const struct dev_pm_ops mtk_imgsys_pm_ops = {
	SET_RUNTIME_PM_OPS(mtk_imgsys_runtime_suspend,
						mtk_imgsys_runtime_resume, NULL)
};

static const struct of_device_id mtk_imgsys_of_match[] = {
	{ .compatible = "mediatek,imgsys-isp66-mt6995", .data = (void *)&imgsys_data_mt6995},
	{ .compatible = "mediatek,imgsys-isp66-mt6953", .data = (void *)&imgsys_data_mt6953},
	{}
};
MODULE_DEVICE_TABLE(of, mtk_imgsys_of_match);

static struct platform_driver mtk_imgsys_driver = {
	.probe   = mtk_imgsys_probe,
	.remove  = mtk_imgsys_remove,
	.shutdown = mtk_imgsys_shutdown,
	.driver  = {
		.name = "imgisp66",
		.owner	= THIS_MODULE,
		.pm = &mtk_imgsys_pm_ops,
		.of_match_table = of_match_ptr(mtk_imgsys_of_match),
	}
};

#ifdef IMGSYS_PROBE_W_THREAD
/*
 * Using thread for driver registration, speed up the boot process.
 */
static int mtk_imgsys_init_kthread(void *data)
{
	int ret = 0;

	ret = platform_driver_register(&mtk_imgsys_driver);
	if (ret) {
		pr_err("[imgsys] mtk_imgsys_driver probe fail: %d\n", ret);
		return ret;
	}

	return 0;
}

static int __init mtk_imgsys_module_init(void)
{
	struct task_struct *imgsys_init_task = NULL;

	imgsys_init_task = kthread_run(mtk_imgsys_init_kthread, NULL,
			"mtk_imgsys_init_kthread");
	if (IS_ERR(imgsys_init_task)) {
		pr_err("[imgsys] Failed to create imgsys_init_kthread\n");
		return PTR_ERR(imgsys_init_task);
	}

	return 0;
}

static void __exit mtk_imgsys_module_exit(void)
{
	platform_driver_unregister(&mtk_imgsys_driver);
}

module_init(mtk_imgsys_module_init);
module_exit(mtk_imgsys_module_exit);
#else
module_platform_driver(mtk_imgsys_driver);
#endif

MODULE_AUTHOR("Marvin Lin <Marvin.Lin@mediatek.com>");
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Mediatek imgsys driver");

