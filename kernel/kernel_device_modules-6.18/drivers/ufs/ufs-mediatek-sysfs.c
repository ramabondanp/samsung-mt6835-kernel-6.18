// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2023 MediaTek Inc.
 * Authors:
 *	Stanley Chu <stanley.chu@mediatek.com>
 *	Peter Wang <peter.wang@mediatek.com>
 */

#include <linux/async.h>
#include <linux/irq.h>
#include <linux/mutex.h>
#include <linux/sysfs.h>
#include <scsi/scsi_cmnd.h>
#include <ufs/ufshcd.h>
#include "ufs-mediatek.h"
#include "ufs-mediatek-dbg.h"
#include "ufs-mediatek-mimic.h"
#include "ufs-mediatek-priv.h"
#include "ufs-mediatek-sysfs.h"


static ssize_t downdifferential_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct ufs_hba *hba = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", hba->vps->ondemand_data.downdifferential);
}

static ssize_t downdifferential_store(struct device *dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct ufs_hba *hba = dev_get_drvdata(dev);
	u32 value;
	int err = 0;

	if (kstrtou32(buf, 0, &value))
		return -EINVAL;

	mutex_lock(&hba->devfreq->lock);
	if (value > 100 || value > hba->vps->ondemand_data.upthreshold) {
		err = -EINVAL;
		goto out;
	}
	hba->vps->ondemand_data.downdifferential = value;

out:
	mutex_unlock(&hba->devfreq->lock);
	return err ? err : count;
}

static ssize_t upthreshold_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct ufs_hba *hba = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", hba->vps->ondemand_data.upthreshold);
}

static ssize_t upthreshold_store(struct device *dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct ufs_hba *hba = dev_get_drvdata(dev);
	u32 value;
	int err = 0;

	if (kstrtou32(buf, 0, &value))
		return -EINVAL;

	mutex_lock(&hba->devfreq->lock);
	if (value > 100 || value < hba->vps->ondemand_data.downdifferential) {
		err = -EINVAL;
		goto out;
	}
	hba->vps->ondemand_data.upthreshold = value;

out:
	mutex_unlock(&hba->devfreq->lock);
	return err ? err : count;
}

static ssize_t clkscale_control_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	static const char *const mode_str[] = {
		[CLK_SCALE_FREE_RUN]   = "free run",
		[CLK_FORCE_SCALE_DOWN] = "scale down",
		[CLK_FORCE_SCALE_UP]   = "scale up",
		[CLK_FORCE_SCALE_G1]   = "scale HS-G1",
	};
	struct ufs_hba *hba = dev_get_drvdata(dev);
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	ssize_t size = 0;
	u32 state;
	int mode;

	down(&hba->host_sem);
	mode = host->clk_scale_mode;
	state = host->clkscale_control_state;
	up(&hba->host_sem);

	size += snprintf(buf + size, PAGE_SIZE - size,
		"current mode : %s\n", mode_str[mode]);
	size += snprintf(buf + size, PAGE_SIZE - size,
		"thermal      : %s\n", (state & CLK_SCALE_THERMAL) ? "true" : "false");
	size += snprintf(buf + size, PAGE_SIZE - size,
		"forbid       : %s\n", (state & CLK_SCALE_FORBID) ? "true" : "false");
	size += snprintf(buf + size, PAGE_SIZE - size,
		"===== control manual =====\n");
	size += snprintf(buf + size, PAGE_SIZE - size,
		"0: free run\n");
	size += snprintf(buf + size, PAGE_SIZE - size,
		"1: scale down\n");
	size += snprintf(buf + size, PAGE_SIZE - size,
		"2: scale up\n");
	size += snprintf(buf + size, PAGE_SIZE - size,
		"3: scale down and forbid change\n");
	size += snprintf(buf + size, PAGE_SIZE - size,
		"4: scale up and forbid change\n");
	size += snprintf(buf + size, PAGE_SIZE - size,
		"5: allow change and back to the last stage\n");

	return size;
}

static ssize_t clkscale_control_store(struct device *dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct ufs_hba *hba = dev_get_drvdata(dev);
	const char *opcode = buf;
	ssize_t ret;
	u32 value;

	if (!strncmp(buf, "powerhal_set: ", 14))
		opcode = buf + 14;

	if (kstrtou32(opcode, 0, &value) || value > CLK_SCALE_OP_UNLOCK)
		return -EINVAL;

	ret = ufs_mtk_clkscale_control(hba, value);
	if (!ret)
		ret = count;

	return ret;
}

static DEVICE_ATTR_RW(downdifferential);
static DEVICE_ATTR_RW(upthreshold);
static DEVICE_ATTR_RW(clkscale_control);

static struct attribute *ufs_mtk_sysfs_clkscale_attrs[] = {
	&dev_attr_downdifferential.attr,
	&dev_attr_upthreshold.attr,
	&dev_attr_clkscale_control.attr,
	NULL
};

struct attribute_group ufs_mtk_sysfs_clkscale_group = {
	.name = "clkscale",
	.attrs = ufs_mtk_sysfs_clkscale_attrs,
};

static void init_clk_scaling_sysfs(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	host->clkscale_control_last_op = CLK_SCALE_OP_FREE_RUN;
	host->clkscale_control_state = 0;
	if (sysfs_create_group(&hba->dev->kobj, &ufs_mtk_sysfs_clkscale_group))
		dev_info(hba->dev, "Failed to create sysfs for clkscale_control\n");
}

static void remove_clk_scaling_sysfs(struct ufs_hba *hba)
{
	sysfs_remove_group(&hba->dev->kobj, &ufs_mtk_sysfs_clkscale_group);
}

static int write_irq_affinity(unsigned int irq, const char *buf)
{
	cpumask_var_t new_mask;
	int ret;

	if (!zalloc_cpumask_var(&new_mask, GFP_KERNEL))
		return -ENOMEM;

	ret = cpumask_parse(buf, new_mask);
	if (ret)
		goto free;

	if (!cpumask_intersects(new_mask, cpu_online_mask)) {
		ret = -EINVAL;
		goto free;
	}

	ret = irq_set_affinity(irq, new_mask);

free:
	free_cpumask_var(new_mask);
	return ret;
}

static ssize_t smp_affinity_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct ufs_hba *hba = dev_get_drvdata(dev);
	struct irq_desc *desc = irq_to_desc(hba->irq);
	const struct cpumask *mask;

	mask = desc->irq_common_data.affinity;
#ifdef CONFIG_GENERIC_PENDING_IRQ
	if (irqd_is_setaffinity_pending(&desc->irq_data))
		mask = desc->pending_mask;
#endif

	return snprintf(buf, PAGE_SIZE, "%*pb\n", cpumask_pr_args(mask));
}

static ssize_t smp_affinity_store(struct device *dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct ufs_hba *hba = dev_get_drvdata(dev);
	unsigned long mask;
	int ret = count;

	if (kstrtoul(buf, 16, &mask) || mask >= 256)
		return -EINVAL;

	ret = write_irq_affinity(hba->irq, buf);
	if (!ret)
		ret = count;

	dev_info(hba->dev, "set irq affinity %lx\n", mask);

	return count;
}

static DEVICE_ATTR_RW(smp_affinity);

static struct attribute *ufs_mtk_sysfs_irq_attrs[] = {
	&dev_attr_smp_affinity.attr,
	NULL
};

struct attribute_group ufs_mtk_sysfs_irq_group = {
	.name = "irq",
	.attrs = ufs_mtk_sysfs_irq_attrs,
};

static void init_irq_sysfs(struct ufs_hba *hba)
{
	if (sysfs_create_group(&hba->dev->kobj, &ufs_mtk_sysfs_irq_group))
		dev_info(hba->dev, "Failed to create sysfs for irq\n");
}

static void remove_irq_sysfs(struct ufs_hba *hba)
{
	sysfs_remove_group(&hba->dev->kobj, &ufs_mtk_sysfs_irq_group);
}

static ssize_t dbg_tp_unregister_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct ufs_hba *hba = dev_get_drvdata(dev);
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	ssize_t size = 0;
	int value;

	value = atomic_read(&host->dbg_tp_unregister);
	size += snprintf(buf + size, PAGE_SIZE, "%d\n", value);

	return size;
}

static ssize_t dbg_tp_unregister_store(struct device *dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct ufs_hba *hba = dev_get_drvdata(dev);
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	const char *opcode = buf;
	u32 value;

	if (kstrtou32(opcode, 0, &value) || value > 1)
		return -EINVAL;

	if (value == atomic_xchg(&host->dbg_tp_unregister, value))
		return count;

	if (value)
		ufs_mtk_dbg_tp_unregister(hba);
	else
		ufs_mtk_dbg_tp_register(hba);

	return count;
}

static ssize_t skip_blocktag_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct ufs_hba *hba = dev_get_drvdata(dev);
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	ssize_t size = 0;
	int value;

	value = atomic_read((&host->skip_btag));
	size += snprintf(buf + size, PAGE_SIZE, "%d\n", value);

	return size;
}

static ssize_t skip_blocktag_store(struct device *dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct ufs_hba *hba = dev_get_drvdata(dev);
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	const char *opcode = buf;
	u32 value;

	if (kstrtou32(opcode, 0, &value) || value > 1)
		return -EINVAL;

	atomic_set(&host->skip_btag, value);

	return count;
}

static u32 mcq_get_irq(struct ufs_hba *hba, unsigned int cpu)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct blk_mq_tag_set *tag_set = &hba->host->tag_set;
	struct blk_mq_queue_map *map = &tag_set->map[HCTX_TYPE_DEFAULT];
	unsigned int nr = map->nr_queues;
	unsigned int q_index;

	q_index = map->mq_map[cpu];
	if (q_index > nr) {
		dev_err(hba->dev, "hwq index %d exceed %d\n",
			q_index, nr);
		return MTK_MCQ_INVALID_IRQ;
	}

	return host->mcq_intr_info[q_index].irq;
}

static void irq_affinity_boost(struct ufs_hba *hba, bool boost)
{
	unsigned int aff_boost[8] = {0, 1, 2, 3, 0, 1, 2, 3};
	unsigned int irq, cpu;
	int i, ret;

	for (i = 0; i < 8; i++) {
		irq = mcq_get_irq(hba, i);
		if (irq == MTK_MCQ_INVALID_IRQ) {
			dev_err(hba->dev,
			    "invalid irq. unable to bind irq to cpu%d\n", i);
		}

		cpu = boost ? aff_boost[i] : ufs_mtk_get_mcq_irq_cpu(hba, i);

		ret = irq_set_affinity(irq, cpumask_of(cpu));
		if (ret) {
			dev_err(hba->dev, "set irq %d affinity to CPU %d failed\n",
				irq, cpu);
		}
	}
}

static ssize_t irq_affinity_boost_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct ufs_hba *hba = dev_get_drvdata(dev);
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	ssize_t size = 0;
	int value;

	value = atomic_read(&host->irq_affinity_boost);
	size += snprintf(buf + size, PAGE_SIZE, "%d\n", value);

	return size;
}

static ssize_t irq_affinity_boost_store(struct device *dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct ufs_hba *hba = dev_get_drvdata(dev);
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	const char *opcode = buf;
	u32 boost;

	if (kstrtou32(opcode, 0, &boost) || boost > 1)
		return -EINVAL;

	if (boost == atomic_xchg(&host->irq_affinity_boost, boost))
		return count;

	if (boost)
		irq_affinity_boost(hba, true);
	else
		irq_affinity_boost(hba, false);

	return count;
}

static DEVICE_ATTR_RW(skip_blocktag);
static DEVICE_ATTR_RW(dbg_tp_unregister);
static DEVICE_ATTR_RW(irq_affinity_boost);

static struct attribute *ufs_mtk_sysfs_attrs[] = {
	&dev_attr_skip_blocktag.attr,
	&dev_attr_dbg_tp_unregister.attr,
	&dev_attr_irq_affinity_boost.attr,
	NULL
};

struct attribute_group ufs_mtk_sysfs_group = {
	.attrs = ufs_mtk_sysfs_attrs,
};

void ufs_mtk_init_sysfs(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	atomic_set(&host->skip_btag, 0);
	atomic_set(&host->dbg_tp_unregister, 0);
	if (sysfs_create_group(&hba->dev->kobj, &ufs_mtk_sysfs_group))
		dev_info(hba->dev, "Failed to create sysfs for btag\n");

	if (hba->caps & UFSHCD_CAP_CLK_SCALING)
		init_clk_scaling_sysfs(hba);

	init_irq_sysfs(hba);
}
EXPORT_SYMBOL_GPL(ufs_mtk_init_sysfs);

void ufs_mtk_remove_sysfs(struct ufs_hba *hba)
{
	sysfs_remove_group(&hba->dev->kobj, &ufs_mtk_sysfs_group);

	if (hba->caps & UFSHCD_CAP_CLK_SCALING)
		remove_clk_scaling_sysfs(hba);

	remove_irq_sysfs(hba);
}
EXPORT_SYMBOL_GPL(ufs_mtk_remove_sysfs);
