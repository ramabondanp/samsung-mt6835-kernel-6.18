// SPDX-License-Identifier: GPL-2.0 or MIT
/* Copyright 2025 ARM Limited. All rights reserved. */

#include <linux/module.h>
#include <linux/of_device.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/types.h>


#include "panthor_utils.h"

#include "panthor_arbiter.h"
#include "panthor_arbitration_internal.h"
#include "panthor_partition_control.h"
#include "panthor_resource_group.h"
#include "panthor_subsystem.h"

#define CREATE_TRACE_POINTS
#include "panthor_arbitration_trace.h"

#define PARTITION_CONTROL_MATCH "pc%u"
#define RESOURCE_GROUP_MATCH "rg%u"

#if IS_ENABLED(CONFIG_MALI_MTK_PWR_CTRL)
#ifdef CONFIG_DRM_PANTHOR_AUTOSUSPEND_TIMEOUT_MS
#define PANTHOR_AUTOSUSPEND_TIMEOUT_MS CONFIG_DRM_PANTHOR_AUTOSUSPEND_TIMEOUT_MS
#else
#define PANTHOR_AUTOSUSPEND_TIMEOUT_MS 50
#endif /* CONFIG_DRM_PANTHOR_AUTOSUSPEND_TIMEOUT_MS */
#else
#define PANTHOR_PM_AUTOSUSPEND_DELAY_MS 100
#endif /* CONFIG_MALI_MTK_PWR_CTRL */

struct panthor_subsystem_config {
	const char *name;
	const char *match_fmt;

	u32 max_instances;
	struct panthor_subsystem **instances;

	int (*init)(struct panthor_subsystem *s);
};

void arbitration_child_device_destroy(struct device *dev)
{
	platform_device_unregister(to_platform_device(dev));
}

struct device *arbitration_child_device_create(struct panthor_arbitration *adev,
					       struct resource *res,
					       const char *name, int idx)
{
	struct device *parent = adev->dev;
	struct platform_device *child;

	struct platform_device_info pdevinfo = {
		.parent = parent,
		.name = name,
		.id = idx,
		.res = res,
		.num_res = !!res,
		.size_data = 0,
		.dma_mask = 0,
	};

	child = platform_device_register_full(&pdevinfo);
	if (IS_ERR(child)) {
		dev_err(parent, "Failed to create child device: %pe", child);
		return ERR_CAST(child);
	}

	return &child->dev;
}

static int arbitration_subsystems_init(struct panthor_arbitration *adev,
				       struct platform_device *pdev)
{
	const struct panthor_subsystem_config configs[] = {
		{
			.name = "pc",
			.match_fmt = PARTITION_CONTROL_MATCH,
			.max_instances = MAX_PARTITIONS,
			.instances = adev->partitions,
			.init = panthor_partition_control_init,
		},
		{
			.name = "rg",
			.match_fmt = RESOURCE_GROUP_MATCH,
			.max_instances = MAX_RESOURCE_GROUPS,
			.instances = adev->resource_groups,
			.init = panthor_resource_group_init,
		},
	};

	for (int i = 0; i < pdev->num_resources; i++) {
		struct resource *res = &pdev->resource[i];

		if (!res->name)
			continue;

		for (int cidx = 0; cidx < ARRAY_SIZE(configs); cidx++) {
			const struct panthor_subsystem_config *cfg =
				&configs[cidx];
			struct panthor_subsystem *subsys;
			struct device *child;
			int idx, ret;

			if (sscanf(res->name, cfg->match_fmt, &idx) != 1)
				continue;

			if (idx >= cfg->max_instances) {
				dev_warn(adev->dev,
					 "Unexpected id %u, skipping %s", idx,
					 res->name);
				continue;
			}
			idx = array_index_nospec(idx, cfg->max_instances);

			if (cfg->instances[idx] != NULL) {
				dev_warn(adev->dev,
					 "Duplicate id %d, skipping %s", idx,
					 res->name);
				continue;
			}

			/*
			 * We must be able to create a child device otherwise we
			 * will not able to interface with the arbiter. This
			 * operation must succeed or we must fail the whole
			 * operation.
			 */
			child = arbitration_child_device_create(
				adev, res, cfg->name, idx);
			if (IS_ERR(child))
				return PTR_ERR(child);

			subsys = panthor_subsystem_create(child, res);
			if (IS_ERR(subsys)) {
#if IS_ENABLED(CONFIG_MALI_MTK_COMMON)
				dev_err(adev->dev, "Failed to create subsystem %d for %s",
					 idx, res->name);
#endif /* CONFIG_MALI_MTK_COMMON */
				arbitration_child_device_destroy(child);
				ret = PTR_ERR(subsys);
				if (ret == -ENOMEM)
					return ret;
				continue;
			}

			ret = cfg->init(subsys);
			if (ret) {
#if IS_ENABLED(CONFIG_MALI_MTK_COMMON)
				dev_err(adev->dev,
					 "Failed to initialize subsystem %d for %s",
					 idx, res->name);
#else
				dev_warn(adev->dev,
					 "Failed to initialize subsystem %d for %s",
					 idx, res->name);
#endif /* CONFIG_MALI_MTK_COMMON */
				panthor_subsystem_destroy(subsys);
				arbitration_child_device_destroy(child);
				continue;
			}

			/*
			 * Set panthor_subsystem as the drvdata as this will
			 * allow the subsystems to access its priv data from
			 * the arbiter callbacks.
			 */
			dev_set_drvdata(child, subsys);

			cfg->instances[idx] = subsys;
			list_add_tail(&subsys->node, &adev->subsystem_list);
			break;
		}
	}

	return 0;
}

static void arbitration_subsystems_term(struct panthor_arbitration *adev)
{
	struct panthor_subsystem *s, *tmp;

	list_for_each_entry_safe(s, tmp, &adev->subsystem_list, node) {
		panthor_subsystem_term(s);
		panthor_subsystem_destroy(s);
		arbitration_child_device_destroy(s->dev);
	}
}

static int panthor_arbitration_probe(struct platform_device *pdev)
{
	struct panthor_arbitration *adev;
	struct device *dev = &pdev->dev;
	int ret;

	if (!pdev)
		return -EINVAL;

	ret = panthor_of_parse_deps(pdev);
	if (ret)
		return ret;

	adev = devm_kzalloc(dev, sizeof(*adev), GFP_KERNEL);
	if (!adev)
		return -ENOMEM;

	adev->dev = dev;

	INIT_LIST_HEAD(&adev->subsystem_list);
	INIT_LIST_HEAD(&adev->arbiter_list);

	dev_set_drvdata(dev, adev);

	ret = devm_pm_runtime_enable(dev);
	if (ret)
		return ret;

	ret = pm_runtime_resume_and_get(dev);
	if (ret)
		return ret;

	ret = arbitration_subsystems_init(adev, pdev);
	if (ret)
		goto err_term_subsystems;

	ret = arbiter_instances_init(adev);
	if (ret)
		goto err_term_arbiters;

#if IS_ENABLED(CONFIG_MALI_MTK_PWR_CTRL)
	pm_runtime_set_autosuspend_delay(dev, PANTHOR_AUTOSUSPEND_TIMEOUT_MS);
#else
	pm_runtime_set_autosuspend_delay(dev, PANTHOR_PM_AUTOSUSPEND_DELAY_MS);
#endif /* CONFIG_MALI_MTK_PWR_CTRL */

	pm_runtime_use_autosuspend(dev);

	pm_runtime_put_autosuspend(dev);

	return 0;

err_term_arbiters:
	/* Rollback already initialized arbiters and arbiter child devices. */
	arbiter_instances_term(adev);

err_term_subsystems:
	/*
	 * Rollback the already initialized subsystems. Especially the child
	 * devices created by this driver.
	 */
	arbitration_subsystems_term(adev);

	pm_runtime_put_sync_suspend(dev);
	return ret;
}

static void panthor_arbitration_remove(struct platform_device *pdev)
{
	struct panthor_arbitration *adev = platform_get_drvdata(pdev);

	if (!adev)
		return;

	pm_runtime_get_sync(adev->dev);

	arbiter_instances_term(adev);
	arbitration_subsystems_term(adev);

	pm_runtime_put_sync_suspend(adev->dev);
	pm_runtime_set_suspended(adev->dev);
}

static int panthor_arbitration_prepare(struct device *dev)
{
	if (pm_runtime_suspended(dev))
		return 1;

	return 0;
}

static int panthor_arbitration_runtime_suspend(struct device *dev)
{
	struct panthor_arbitration *adev = dev_get_drvdata(dev);
	struct panthor_subsystem *s;
	int ret;

	if (!adev)
		return 0;

	trace_panthor_arbitration_pm_suspend_guard(dev);

	ret = panthor_subsystem_op_with_rollback(
		&adev->subsystem_list, s, panthor_subsystem_runtime_suspend,
		panthor_subsystem_runtime_resume);
	if (ret) {
		dev_err(adev->dev, "Failed runtime suspend for %s with %d",
			dev_name(s->dev), ret);
		pm_runtime_mark_last_busy(dev);
	}

	return ret;
}

static int panthor_arbitration_runtime_resume(struct device *dev)
{
	struct panthor_arbitration *adev = dev_get_drvdata(dev);
	struct panthor_subsystem *s;
	int ret;

	if (!adev)
		return 0;

	trace_panthor_arbitration_pm_resume_guard(dev);

	ret = panthor_subsystem_op_with_rollback(
		&adev->subsystem_list, s, panthor_subsystem_runtime_resume,
		panthor_subsystem_runtime_suspend);
	if (ret)
		dev_err(adev->dev, "Failed runtime resume for %s with %d",
			dev_name(s->dev), ret);

	return ret;
}

static int panthor_arbitration_suspend(struct device *dev)
{
	struct panthor_arbitration *adev = dev_get_drvdata(dev);
	struct panthor_subsystem *s;
	int ret;

	if (!adev)
		return 0;

	trace_panthor_arbitration_pm_suspend_guard(dev);

	ret = arbiter_instances_suspend(adev);
	if (ret)
		return ret;

	ret = panthor_subsystem_op_with_rollback(&adev->subsystem_list, s,
						 panthor_subsystem_suspend,
						 panthor_subsystem_resume);
	if (ret)
		dev_err(adev->dev, "Suspend failed for %s with %d",
			dev_name(s->dev), ret);

	return ret;
}

static int panthor_arbitration_resume(struct device *dev)
{
	struct panthor_arbitration *adev = dev_get_drvdata(dev);
	struct panthor_subsystem *s;
	int ret;

	if (!adev)
		return 0;

	trace_panthor_arbitration_pm_resume_guard(dev);

	ret = panthor_subsystem_op_with_rollback(&adev->subsystem_list, s,
						 panthor_subsystem_resume,
						 panthor_subsystem_suspend);
	if (ret)
		dev_err(adev->dev, "Suspend failed for %s with %d",
			dev_name(s->dev), ret);

	ret = arbiter_instances_resume(adev);
	if (ret)
		return ret;

	return ret;
}

static int panthor_arbitration_runtime_idle(struct device *dev)
{
	struct panthor_arbitration *adev = dev_get_drvdata(dev);
	struct panthor_subsystem *s, *tmp;
	int ret = 0;

	if (!adev)
		return 0;

	list_for_each_entry_safe(s, tmp, &adev->subsystem_list, node) {
		ret = panthor_subsystem_runtime_idle(s);
		if (ret)
			break;
	}

	trace_panthor_arbitration_pm_idle(dev, ret);

	return ret;
}

static const struct dev_pm_ops panthor_arbitration_pm_ops = {
	.prepare = panthor_arbitration_prepare,
	.suspend = panthor_arbitration_suspend,
	.resume = panthor_arbitration_resume,
	.runtime_resume = panthor_arbitration_runtime_resume,
	.runtime_suspend = panthor_arbitration_runtime_suspend,
	.runtime_idle = panthor_arbitration_runtime_idle,
};


static const struct of_device_id panthor_arbitration_of_match[] = {
	{ .compatible = "arm,mali-gen5-am-arbitration" },
	{ /* Sentinel */ },
};

static struct platform_driver panthor_arbitration_driver = {
	.probe = panthor_arbitration_probe,
	.remove = panthor_arbitration_remove,
	.driver = {
		.name = "panthor-arbitration",
		.of_match_table = panthor_arbitration_of_match,
		.pm = pm_ptr(&panthor_arbitration_pm_ops),
	},
};

module_platform_driver(panthor_arbitration_driver);

MODULE_AUTHOR("ARM Ltd.");
MODULE_DESCRIPTION("Panthor HW-assisted virtualization Driver");
MODULE_LICENSE("Dual MIT/GPL");
