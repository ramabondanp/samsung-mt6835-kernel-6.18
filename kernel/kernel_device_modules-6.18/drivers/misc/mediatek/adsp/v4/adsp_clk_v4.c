// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <linux/clk.h>
#include <linux/of.h>
#include "adsp_clk_v4.h"
#include "adsp_core.h"

enum adsp_clk {
	CLK_PD_SCP_AUDIO_AUDIO,
	CLK_PD_ADSP_TOP,
	CLK_MUX,
	ADSP_CLK_NUM
};

struct adsp_clock_attr {
	const char *name;
	struct clk *clock;
};

static struct adsp_clock_attr adsp_clks[ADSP_CLK_NUM] = {
	[CLK_PD_SCP_AUDIO_AUDIO] = {"clk_pd_scp_audio", NULL},
	[CLK_PD_ADSP_TOP] = {"clk_pd_adsp_top", NULL},
};

int audio_mt_enable_clock(void);
int audio_mt_enable_clock(void)
{
	int ret = 0;

	ret = clk_prepare_enable(adsp_clks[CLK_PD_SCP_AUDIO_AUDIO].clock);
	if (ret) {
		pr_err("%s(), clk_prepare_enable %s fail, ret %d\n",
			__func__, adsp_clks[CLK_PD_SCP_AUDIO_AUDIO].name, ret);
		return -EINVAL;
	}
	pr_debug("%s() done\n", __func__);

	return ret;
}

void audio_mt_disable_clock(void);
void audio_mt_disable_clock(void)
{
	clk_disable_unprepare(adsp_clks[CLK_PD_SCP_AUDIO_AUDIO].clock);
	pr_debug("%s(), done\n", __func__);
}

/* clock init */
int adsp_clk_probe(struct platform_device *pdev, struct adsp_clk_operations *ops)
{
#ifndef CFG_FPGA
	int ret = 0;
	size_t i;
	struct device *dev = &pdev->dev;

	for (i = 0; i < CLK_PD_ADSP_TOP; i++) {
		adsp_clks[i].clock = devm_clk_get(dev, adsp_clks[i].name);
		if (IS_ERR(adsp_clks[i].clock)) {
			ret = PTR_ERR(adsp_clks[i].clock);
			pr_err("%s devm_clk_get %s fail %d\n", __func__,
			       adsp_clks[i].name, ret);
			return ret;
		}
	}

	ops->enable = audio_mt_enable_clock;
	ops->disable = audio_mt_disable_clock;
	/* ops->select not supported, clock control by dvfs in tinysys */
#else
	pr_debug("%s(), bypass clk probe\n", __func__);
#endif

	return 0;
}

/* clock init for adsp smp on scp */
int adsp_clk_probe_on_scp(struct platform_device *pdev, struct adsp_clk_operations *ops)
{
#ifndef CFG_FPGA
	int ret = 0;
	struct device *dev = &pdev->dev;

	adsp_clks[CLK_PD_ADSP_TOP].clock = devm_clk_get(dev, adsp_clks[CLK_PD_ADSP_TOP].name);
	if (IS_ERR(adsp_clks[CLK_PD_ADSP_TOP].clock)) {
		ret = PTR_ERR(adsp_clks[CLK_PD_ADSP_TOP].clock);
		pr_err("%s devm_clk_get %s fail %d\n", __func__,
		       adsp_clks[CLK_PD_ADSP_TOP].name, ret);
		return ret;
	}

	/* always on ADSP TOP on ADSP SMP on SCP load */
	ret = clk_prepare_enable(adsp_clks[CLK_PD_ADSP_TOP].clock);
	if (ret) {
		pr_info("%s(), clk_prepare_enable %s fail, ret %d\n",
			__func__, adsp_clks[CLK_PD_ADSP_TOP].name, ret);
		return -EINVAL;
	}
#else
	pr_debug("%s(), bypass clk probe\n", __func__);
#endif

	return 0;
}

/* clock deinit */
void adsp_clk_remove(void *dev)
{
	pr_debug("%s\n", __func__);
}
