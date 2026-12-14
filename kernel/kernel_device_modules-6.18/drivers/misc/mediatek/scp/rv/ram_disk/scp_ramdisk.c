// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2024 MediaTek Inc.
 */

#include <linux/module.h>
#include <linux/init.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/device.h>
#include <linux/string.h>
#include <linux/errno.h>
#include <linux/io.h>
#include <linux/delay.h>
#include <linux/spinlock.h>
#include "scp_ramdisk.h"

/* Local configuration structure for debug wake (reserved for future use) */
struct scp_ramdisk_config {
	unsigned int debug_wake_en;
	void __iomem *vlpcfg_scp_slp;
	unsigned int vlpcfg_scp_slp_sta_offset;
	unsigned int debug_wake_peri_on_bit;
	unsigned int debug_wake_slp_sta_mask;
};

/* Local variables */
static struct scp_ramdisk_config ramdisk_cfg;

/* Debug wake counters and usage tracking */
static int scp_debug_wake_counts;
static struct DebugWakeUsageInfo debugWakeUsage[DBG_WAKE_USER_ID_MAX];

/* Debug wake spinlock and timeout */
DEFINE_SPINLOCK(scp_debug_wake_spinlock);
unsigned int scp_debug_wake_timeout;

/* SCP cold boot ready status (managed by scp.ko) */
static unsigned int scp_ramdisk_cold_boot_ready;

/**
 * scp_ramdisk_set_cold_boot_ready - Set SCP cold boot ready status
 * @ready: 1 if ready, 0 if not ready
 *
 * This function is called by scp.ko to notify scp_ramdisk when SCP is ready
 */
void scp_ramdisk_set_cold_boot_ready(unsigned int ready)
{
	scp_ramdisk_cold_boot_ready = ready;
}
EXPORT_SYMBOL_GPL(scp_ramdisk_set_cold_boot_ready);

/*
 * Initialize debug wake configuration from device tree
 * This is a placeholder for future functionality
 */
static int scp_ramdisk_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct resource *res;
	const char *scp_debug_wake_en = NULL;
	int ret;

	pr_notice("[SCP_RAMDISK] %s begin\n", __func__);

	/* Initialize config structure */
	memset(&ramdisk_cfg, 0, sizeof(ramdisk_cfg));

	/* scp debug wake support */
	ramdisk_cfg.debug_wake_en = 0;
	if (!of_property_read_string(pdev->dev.of_node,
				"scp-debug-wake-support", &scp_debug_wake_en)) {
		if (!strncmp(scp_debug_wake_en, "enable", strlen("enable"))) {
			pr_notice("[SCP_RAMDISK] debug_wake_en enabled\n");
			ramdisk_cfg.debug_wake_en = 1;
		} else {
			pr_notice("[SCP_RAMDISK] debug_wake_en disabled\n");
			return 0;
		}
	} else {
		pr_notice("[SCP_RAMDISK] scp-debug-wake-support not found\n");
		return 0;
	}

	/* vlpcfg_scp_slp - get resource index 33 */
	res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
	if (!res) {
		pr_notice("[SCP_RAMDISK] vlpcfg_scp_slp resource not found\n");
		return -ENODEV;
	}
	ramdisk_cfg.vlpcfg_scp_slp = devm_ioremap_resource(dev, res);
	if (IS_ERR((void const *) ramdisk_cfg.vlpcfg_scp_slp)) {
		pr_notice("[SCP_RAMDISK] vlpcfg_scp_slp ioremap error\n");
		return PTR_ERR(ramdisk_cfg.vlpcfg_scp_slp);
	}
	pr_notice("[SCP_RAMDISK] vlpcfg_scp_slp base = 0x%p\n", ramdisk_cfg.vlpcfg_scp_slp);

	/* vlpcfg-scp-slp-status-offset */
	ret = of_property_read_u32(pdev->dev.of_node, "vlpcfg-scp-slp-status-offset",
				&ramdisk_cfg.vlpcfg_scp_slp_sta_offset);
	if (ret) {
		ramdisk_cfg.vlpcfg_scp_slp_sta_offset = 0;
		pr_notice("[SCP_RAMDISK] vlpcfg_scp_slp_sta_offset is not defined\n");
	}
	pr_notice("[SCP_RAMDISK] vlpcfg_scp_slp_sta_offset = %d\n", ramdisk_cfg.vlpcfg_scp_slp_sta_offset);

	/* debug_wake_peri_on_bit */
	ret = of_property_read_u32(pdev->dev.of_node, "scp-slp-wake-dbg-peri-on-bit",
				&ramdisk_cfg.debug_wake_peri_on_bit);
	if (ret) {
		ramdisk_cfg.debug_wake_peri_on_bit = 0;
		pr_notice("[SCP_RAMDISK] debug_wake_peri_on_bit is not defined\n");
	}
	pr_notice("[SCP_RAMDISK] debug_wake_peri_on_bit = %d\n", ramdisk_cfg.debug_wake_peri_on_bit);

	/* debug_wake_slp_sta_mask */
	ret = of_property_read_u32(pdev->dev.of_node, "scp-slp-status-mask",
				&ramdisk_cfg.debug_wake_slp_sta_mask);
	if (ret) {
		ramdisk_cfg.debug_wake_slp_sta_mask = 0;
		pr_notice("[SCP_RAMDISK] debug_wake_slp_sta_mask is not defined\n");
	}
	pr_notice("[SCP_RAMDISK] debug_wake_slp_sta_mask = %d\n", ramdisk_cfg.debug_wake_slp_sta_mask);

	/* 800 us */
	scp_debug_wake_timeout = 80;

	pr_notice("[SCP_RAMDISK] probe completed successfully\n");
	return 0;
}

static void scp_ramdisk_remove(struct platform_device *pdev)
{
	pr_notice("[SCP_RAMDISK] %s\n", __func__);
}

static const struct of_device_id scp_ramdisk_of_ids[] = {
	{ .compatible = "mediatek,scp-ramdisk", },
	{}
};
MODULE_DEVICE_TABLE(of, scp_ramdisk_of_ids);

static struct platform_driver scp_ramdisk_driver = {
	.probe = scp_ramdisk_probe,
	.remove = scp_ramdisk_remove,
	.driver = {
		.name = "scp_ramdisk",
		.owner = THIS_MODULE,
		.of_match_table = of_match_ptr(scp_ramdisk_of_ids),
	},
};

/*
 * Request SCP debug wake
 * @param user_id: debug wake user ID
 * @return: 0 on success, -1 on failure
 */
int scp_debug_wake_request(enum debug_wake_user_id user_id)
{
	unsigned long spin_flags;
	int *scp_awake_count;
	int count = 0;
	int check_count = 0;
	int tmp;
	int ret = -1;
	unsigned int slp_status;

	if (!ramdisk_cfg.debug_wake_en) {
		pr_debug("%s: debug_wake_en is not enabled\n", __func__);
		return 0;
	}

	scp_awake_count = &scp_debug_wake_counts;

	/* scp lock awake */
	spin_lock_irqsave(&scp_debug_wake_spinlock, spin_flags);
	debugWakeUsage[user_id].user_cnt++;
	if (debugWakeUsage[user_id].user_cnt != 1)
		pr_notice("%s: user_id:%d, user_cnt:%d request unpair\n",
			__func__, user_id, debugWakeUsage[user_id].user_cnt);
	if (*scp_awake_count > 0) {
		*scp_awake_count = *scp_awake_count + 1;
		spin_unlock_irqrestore(&scp_debug_wake_spinlock, spin_flags);
		return 0;
	}

	/* set peri on  */
	tmp = readl(ramdisk_cfg.vlpcfg_scp_slp);
	tmp = tmp | (1 << ramdisk_cfg.debug_wake_peri_on_bit);
	writel(tmp, ramdisk_cfg.vlpcfg_scp_slp);
	pr_notice("%s: vlpcfg_scp_slp=%x,user_id:%d\n",
		 __func__, tmp, user_id);
	/* wait at least 200ns */
	ndelay(200);
	while (++count != scp_debug_wake_timeout) {
		/* check slp status */
		slp_status = readl(ramdisk_cfg.vlpcfg_scp_slp +
		ramdisk_cfg.vlpcfg_scp_slp_sta_offset);
		if (slp_status & ramdisk_cfg.debug_wake_slp_sta_mask)
			udelay(10);
		else if (check_count == 0) /* check twice */
			check_count++;
		else {
			ret = 0;
			break;
		}
	}

	/* scp lock awake success*/
	if (ret != -1)
		*scp_awake_count = *scp_awake_count + 1;
	else
		pr_err("%s: fail\n", __func__);

	spin_unlock_irqrestore(&scp_debug_wake_spinlock, spin_flags);

	return ret;
}
EXPORT_SYMBOL_GPL(scp_debug_wake_request);

/*
 * Release SCP debug wake
 * @param user_id: debug wake user ID
 * @return: 0 on success, -1 on failure
 */
int scp_debug_wake_release(enum debug_wake_user_id user_id)
{
	unsigned long spin_flags;
	int *scp_awake_count;
	int count = 0;
	int tmp;
	int ret = -1;

	if (!ramdisk_cfg.debug_wake_en) {
		pr_debug("%s: debug_wake_en is not enabled\n", __func__);
		return 0;
	}

	scp_awake_count = &scp_debug_wake_counts;

	/* scp unlock awake */
	spin_lock_irqsave(&scp_debug_wake_spinlock, spin_flags);
	debugWakeUsage[user_id].user_cnt--;
	if (debugWakeUsage[user_id].user_cnt > 0)
		pr_notice("%s: user_id:%d, user_cnt:%d release unpair\n",
			__func__, user_id, debugWakeUsage[user_id].user_cnt);

	if (*scp_awake_count != 1) {
		if ( *scp_awake_count > 0)
			*scp_awake_count = *scp_awake_count - 1;
		spin_unlock_irqrestore(&scp_debug_wake_spinlock, spin_flags);
		return 0;
	}

	/* clear peri on  */
	tmp = readl(ramdisk_cfg.vlpcfg_scp_slp);
	tmp = tmp & ~(1 << ramdisk_cfg.debug_wake_peri_on_bit);
	writel(tmp, ramdisk_cfg.vlpcfg_scp_slp);
	pr_notice("%s: vlpcfg_scp_slp=%x,user_id:%d\n",
		 __func__, tmp, user_id);
	while (++count != scp_debug_wake_timeout) {
		/* check peri on bit is clear*/
		if (readl(ramdisk_cfg.vlpcfg_scp_slp) & (1 << ramdisk_cfg.debug_wake_peri_on_bit))
			udelay(10);
		else {
			ret = 0;
			break;
		}
	}

	/* scp unlock awake success*/
	if (ret != -1)
		*scp_awake_count = *scp_awake_count - 1;
	else
		pr_err("%s: fail\n", __func__);

	spin_unlock_irqrestore(&scp_debug_wake_spinlock, spin_flags);

	return ret;
}
EXPORT_SYMBOL_GPL(scp_debug_wake_release);

/*
 * Dump SCP debug wake usage information
 */
void scp_debug_wake_dump(void)
{
	uint8_t i;

	if (!ramdisk_cfg.debug_wake_en) {
		pr_debug("%s: debug_wake_en is not enabled\n", __func__);
		return;
	}
	pr_notice("%s: ref count:%d\n", __func__, scp_debug_wake_counts);
	for(i = 0; i < DBG_WAKE_USER_ID_MAX; i++)
		pr_notice("%s: user_id:%d, user_cnt:%d\n", __func__, i, debugWakeUsage[i].user_cnt);
}
EXPORT_SYMBOL_GPL(scp_debug_wake_dump);

static int __init scp_ramdisk_init(void)
{
	int ret;

	pr_notice("[SCP_RAMDISK] module init\n");
	ret = platform_driver_register(&scp_ramdisk_driver);
	if (ret) {
		pr_notice("[SCP_RAMDISK] platform driver register failed: %d\n", ret);
		return ret;
	}

	pr_notice("[SCP_RAMDISK] module loaded\n");
	return 0;
}

static void __exit scp_ramdisk_exit(void)
{
	pr_notice("[SCP_RAMDISK] module exit\n");
	platform_driver_unregister(&scp_ramdisk_driver);
	pr_notice("[SCP_RAMDISK] module unloaded\n");
}

module_init(scp_ramdisk_init);
module_exit(scp_ramdisk_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("MediaTek SCP Ramdisk Module");
MODULE_AUTHOR("MediaTek Inc.");
