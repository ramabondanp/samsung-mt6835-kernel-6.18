// SPDX-License-Identifier: GPL-2.0 or MIT
/* Copyright 2024 ARM Limited. All rights reserved. */

#include "panthor_governor_core_mask.h"
#include "panthor_governor_device.h"
#include "panthor_governor_hw_access.h"
#include "panthor_governor_ipa.h"
#include "panthor_governor_trace.h"

#include <linux/clk.h>
#include <linux/clk-provider.h>
#include <linux/devfreq.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/pm_domain.h>
#include <linux/pm_runtime.h>
#include <linux/regulator/consumer.h>
#include <linux/version.h>
#include <kunit/visibility.h>

#if IS_ENABLED(CONFIG_MALI_MTK_COMMON)
#include <drm/arm_panthor_drm.h>
#else
#include <uapi/drm/panthor_drm.h>
#endif /* CONFIG_MALI_MTK_COMMON */

#if IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
#include <platform/mtk_platform_common/mtk_platform_dvfs.h>
#endif /* CONFIG_MALI_MTK_DVFS_POLICY */

#ifndef DEVFREQ_GOV_SIMPLE_ONDEMAND
#define DEVFREQ_GOV_SIMPLE_ONDEMAND "simple_ondemand"
#endif

#if IS_ENABLED(CONFIG_MALI_MTK_PWR_CTRL)
#ifdef CONFIG_DRM_PANTHOR_AUTOSUSPEND_TIMEOUT_MS
#define PANTHOR_AUTOSUSPEND_TIMEOUT_MS CONFIG_DRM_PANTHOR_AUTOSUSPEND_TIMEOUT_MS
#else
#define PANTHOR_AUTOSUSPEND_TIMEOUT_MS 50
#endif /* CONFIG_DRM_PANTHOR_AUTOSUSPEND_TIMEOUT_MS */
#endif /* CONFIG_MALI_MTK_PWR_CTRL */

static atomic_t panthor_governor_pdev_count;

#if IS_ENABLED(CONFIG_DRM_PANTHOR_GOVERNOR_TEST)
static int panthor_governor_device_status(struct device *dev, struct devfreq_dev_status *status);
static int panthor_governor_device_target(struct device *dev, unsigned long *freq, u32 flags);

int __must_check panthor_governor_get_pdev_count(void)
{
	return atomic_read(&panthor_governor_pdev_count);
}
EXPORT_SYMBOL(panthor_governor_get_pdev_count);

int panthor_governor_test_device_status(struct device *dev, struct devfreq_dev_status *status)
{
	return panthor_governor_device_status(dev, status);
}
EXPORT_SYMBOL(panthor_governor_test_device_status);

int panthor_governor_test_device_target(struct device *dev, unsigned long *freq)
{
	return panthor_governor_device_target(dev, freq, 0);
}
EXPORT_SYMBOL(panthor_governor_test_device_target);
#endif

#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
static int panthor_governor_gpu_turn_on(struct panthor_governor_device *mdev)
{
	int ret;

	if (mdev->regulator_data.regulator) {
		ret = regulator_enable(mdev->regulator_data.regulator);
		if (ret) {
			WARN(ret, "failed to enable regulator (err:%d)", ret);
			return ret;
		}
	}

	ret = clk_prepare_enable(mdev->clk);
	if (ret) {
		WARN(ret, "failed to enable clk (err:%d)", ret);
		if (mdev->regulator_data.regulator)
			regulator_disable(mdev->regulator_data.regulator);
		return ret;
	}

	return ret;
}

static int panthor_governor_gpu_turn_off(struct panthor_governor_device *mdev)
{
	int ret = 0;

	clk_disable_unprepare(mdev->clk);

	if (mdev->regulator_data.regulator) {
		ret = regulator_disable(mdev->regulator_data.regulator);
		if (WARN(ret, "failed to disable regulator"))
			clk_prepare_enable(mdev->clk);
	}

	return ret;
}
#endif /* CONFIG_MALI_MTK_DISABLE_REGULATOR */

/**
 * panthor_governor_of_parse_suppliers - Parse all suppliers under a given dependency node
 * @pdev: Platform device pointer
 * @dev: OF device node pointing to the dependency structure
 *
 * Return:
 * * 0			- Success
 * * -EPROBE_DEFER	- Suppliers not ready
 * * -EINVAL		- Invalid configuration
 * * -ENOMEM		- Memory allocation failure
 */
static inline int __must_check panthor_governor_of_parse_suppliers(struct platform_device *pdev,
							  struct device_node *dev)
{
	struct device_node *suppliers;
	struct platform_device *supplier_pdev;
	struct platform_device **supplier_pdevs __free(kfree) = NULL;
	struct device_node *supplier = NULL;
	int num_suppliers;
	int ret = 0;

	suppliers = of_get_child_by_name(dev, "suppliers");
	if (!suppliers)
		return ret;

	num_suppliers = of_get_child_count(suppliers);
	if (!num_suppliers)
		goto out;

	supplier_pdevs = kcalloc(num_suppliers, sizeof(*supplier_pdevs), GFP_KERNEL);
	if (!supplier_pdevs) {
		ret = -ENOMEM;
		goto out;
	}

	/*
	 * Iterate through the list of suppliers and check if they are ready,
	 * if not, defer the probe.
	 */
	for (int i = 0; i < num_suppliers; i++) {
		struct device_node *remote = NULL;

		supplier = of_get_next_child(suppliers, supplier);
		if (!supplier)
			goto out;

		remote = of_parse_phandle(supplier, "remote", 0);
		if (!remote) {
			dev_err(&pdev->dev, "remote node not found");
			of_node_put(supplier);
			ret = -EINVAL;
			goto out;
		}
		supplier_pdev = of_find_device_by_node(remote);
		if (!supplier_pdev) {
			dev_err(&pdev->dev, "supplier device not found");
			of_node_put(remote);
			of_node_put(supplier);
			ret = -EINVAL;
			goto out;
		}
		if (!device_is_bound(&supplier_pdev->dev)) {
			dev_info(&pdev->dev, "supplier device(%s) not ready", supplier_pdev->name);
			put_device(&supplier_pdev->dev);
			of_node_put(remote);
			of_node_put(supplier);
			ret = -EPROBE_DEFER;
			goto out;
		}
		supplier_pdevs[i] = supplier_pdev;
		put_device(&supplier_pdev->dev);
		of_node_put(remote);
	}
	of_node_put(supplier);

	/*
	 * At this point all suppliers are ready, so go ahead and create device links
	 */
	for (int i = 0; i < num_suppliers; i++) {
		struct device *supp_dev = &supplier_pdevs[i]->dev;

		get_device(supp_dev);

		ret = pm_runtime_resume_and_get(supp_dev);
		if (ret) {
			put_device(supp_dev);
			dev_err(&pdev->dev, "failed to resume supplier");
			goto out;
		}

		/*
		 * device link creation is not expected to fail at this point,
		 * so treat any failure as fatal.
		 */
		if (!device_link_add(&pdev->dev, supp_dev,
			   DL_FLAG_AUTOREMOVE_CONSUMER | DL_FLAG_PM_RUNTIME)) {
			pm_runtime_put_autosuspend(supp_dev);
			put_device(supp_dev);
			dev_err(&pdev->dev, "failed to create device link");
			ret = -ENOMEM;
			goto out;
		}

		pm_runtime_put_autosuspend(supp_dev);
		put_device(supp_dev);
		dev_dbg(&pdev->dev, "device link created: %s <=> %s",
			supplier_pdevs[i]->name, pdev->name);
	}

out:
	if (suppliers)
		of_node_put(suppliers);
	return ret;
}

/**
 * panthor_governor_of_parse_deps - Parse dependencies for a device node
 * @pdev: Platform device pointer
 *
 * Return:
 * * 0			- Success
 * * -EPROBE_DEFER	- Dependecies not ready
 * * -EINVAL		- Invalid configuration
 * * -ENOMEM		- Memory allocation failure
 */
static inline int __must_check panthor_governor_of_parse_deps(struct platform_device *pdev)
{
	struct device_node *node = dev_of_node(&pdev->dev);
	struct device_node *dep_node = of_get_child_by_name(node, "deps");
	int ret = 0;

	if (!dep_node)
		return ret;

	ret = panthor_governor_of_parse_suppliers(pdev, dep_node);
	of_node_put(dep_node);
	if (ret && ret != -EPROBE_DEFER)
		dev_err(&pdev->dev, "failed to parse dependencies");

	return ret;
}
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS))
static int panthor_governor_device_cur_freq(struct device *dev, unsigned long *freq)
{
	struct panthor_governor_device *mdev = dev_get_drvdata(dev);

	*freq = mdev->current_frequency;

	return 0;
}

static int panthor_governor_device_status(struct device *dev, struct devfreq_dev_status *status)
{
	struct panthor_governor_device *mdev = dev_get_drvdata(dev);
	struct panthor_governor_ipa_client *ipa_client = mdev->ipa;
	unsigned long core_mask_busy_time;
	u32 core_mask_threshold = 0;
	u64 target_core_mask = 0;
	int ret = 0;
	u64 utilization;

	status->total_time = 0;
	status->busy_time = 0;
	status->current_frequency = mdev->current_frequency;

	if (pm_runtime_get_if_in_use(dev) <= 0)
		return 0;

	if (ipa_client->funcs.get_status) {
		ret = ipa_client->funcs.get_status(ipa_client, status);

		if (ret)
			goto exit;

		/* Note: ipa_client->funcs.get_status() might update status->current_frequency
		 * to the actual clock frequency. For the implementation integrity,
		 * status->current_frequency needs to be overwritten with mdev->current_frequency,
		 * which was targeted by panthor_governor_device_target().
		 */
		status->current_frequency = mdev->current_frequency;
	}

	scoped_guard(mutex, &mdev->core_mask->lock) {
		if (!mdev->core_mask->active)
			goto skip_core_mask;

		ret = panthor_governor_core_mask_opp_get(mdev->core_mask, status,
							  &target_core_mask, &core_mask_threshold);

		if (ret < 0)
			goto exit;

		if (mdev->core_mask->current_core_mask != target_core_mask) {
			ret = panthor_governor_core_mask_update(mdev->core_mask, target_core_mask);

			if (ret)
				goto exit;

			/* Following a core mask update, the GPU utilization is likely
			 * to be affected. To prevent oscillation between OPPs, scale
			 * busy_time according to the threshold associated to the
			 * new core mask.
			 */
			core_mask_busy_time =
				mul_u64_u32_div(status->total_time, core_mask_threshold, 100);

			if (status->busy_time > core_mask_busy_time)
				status->busy_time = core_mask_busy_time;
		}
	}
skip_core_mask:

	utilization = status->total_time ?
			  mul_u64_u64_div_u64(status->busy_time, 100, status->total_time) : 0;
	dev_dbg(dev,
		"busy_time: %lu ns, total_time: %lu ns, current_frequency: %lu Hz, current_voltage: %lu, current_core_mask: 0x%llx, core_mask_threshold: %u, utilization: %llu",
		status->busy_time, status->total_time, status->current_frequency,
		mdev->current_voltage, mdev->core_mask->current_core_mask,
		core_mask_threshold, utilization);
	trace_panthor_governor_utilization(ipa_client->dev, status->busy_time,
						status->total_time, status->current_frequency,
						mdev->current_voltage,
						mdev->core_mask->current_core_mask, utilization);
exit:
	pm_runtime_put(dev);

	return ret;
}

static int panthor_governor_device_opp_get(struct device *dev, unsigned long *freq,
						unsigned long *volt, u32 flags)
{
	struct dev_pm_opp *opp;
	int ret = 0;

	if (IS_ERR_OR_NULL(dev) || IS_ERR_OR_NULL(freq) || IS_ERR_OR_NULL(volt))
		return -EINVAL;

	opp = devfreq_recommended_opp(dev, freq, flags);

	if (IS_ERR_OR_NULL(opp)) {
		ret = PTR_ERR_OR_ZERO(opp);
		dev_err(dev, "failed to get recommended opp: %d", ret);
		return ret;
	}

	*volt = dev_pm_opp_get_voltage(opp);

	dev_pm_opp_put(opp);

	if (!*freq)
		return -EINVAL;

	ret = dev_pm_genpd_set_performance_state(dev, *freq);
	if (ret && (ret != -ENODEV) && (ret != -EOPNOTSUPP))
		dev_err(dev, "Failed to set opp (%d) (target %lu)", ret, *freq);
	else
		ret = 0;

	dev_dbg(dev, "freq: %lu Hz, volt: %lu mV", *freq, *volt);

	return ret;
}

static int panthor_governor_device_target(struct device *dev, unsigned long *freq, u32 flags)
{
	struct panthor_governor_device *mdev = dev_get_drvdata(dev);
	struct devfreq_dev_status status = { 0 };
	unsigned long target_frequency = *freq;
	unsigned long target_voltage = 0;
	u32 core_mask_threshold = 0;
	u64 target_core_mask = 0;
	int ret;

	if (pm_runtime_get_if_in_use(dev) <= 0)
		return 0;

	ret = panthor_governor_device_opp_get(dev, &target_frequency, &target_voltage, flags);
	if (ret)
		goto exit;

	if (mdev->current_frequency != target_frequency) {
		/* Always call ipa->funcs.update() before dev_pm_opp_set_rate() */
		if (mdev->ipa->active && mdev->ipa->funcs.update) {
			ret = mdev->ipa->funcs.update(mdev->ipa);

			if (ret)
				goto exit;
		}
		ret = dev_pm_opp_set_rate(dev, target_frequency);
		if (ret) {
			dev_err(dev, "Cannot set frequency %lu Hz", target_frequency);
			goto exit;
		}
	}

	scoped_guard(mutex, &mdev->core_mask->lock) {
		if (!mdev->core_mask->active)
			goto skip_core_mask_update;

		/* The core mask OPP entry contains an array of core mask and thresholds.
		 * Make use of the first core mask value in the new Core Mask OPP entry.
		 *
		 * On new DevFreq OPP update, the core mask should be set to the
		 * first entry in the list, used between 0 and first threshold of
		 * utilization in percent.
		 *
		 * This is achieved by setting busy_time to 0 and the reference
		 * total_time to 1.
		 */
		status.total_time = 1;
		if (mdev->current_frequency <= target_frequency)
			status.busy_time = 0;
		else
			status.busy_time = status.total_time;
		status.current_frequency = target_frequency;

		ret = panthor_governor_core_mask_opp_get(mdev->core_mask, &status,
							 &target_core_mask, &core_mask_threshold);
		if (ret)
			goto exit_restore_rate;

		ret = panthor_governor_core_mask_update(mdev->core_mask, target_core_mask);

		if (ret)
			goto exit_restore_rate;
	}
skip_core_mask_update:

	*freq = target_frequency;
	mdev->current_frequency = target_frequency;
	mdev->current_voltage = target_voltage;

	goto exit;

exit_restore_rate:
	if (mdev->ipa->active && mdev->ipa->funcs.update)
		WARN_ONCE(mdev->ipa->funcs.update(mdev->ipa), "Failed to restore ipa");

	WARN_ONCE(dev_pm_opp_set_rate(dev, mdev->current_frequency), "Failed to restore frequency");

exit:
	pm_runtime_put(dev);

	return ret;
}
#endif /* CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS */
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
static struct regulator *panthor_governor_device_regulator_init(struct device *dev,
								const char **regulator_name)
{
	struct regulator *regulator = NULL;
	int ret;

	if (!dev)
		return ERR_PTR(-EINVAL);

	ret = of_property_count_strings(dev->of_node, "clock-names");

	if (ret == -EINVAL) {
		dev_err(dev, "clock-names not exist");
		return ERR_PTR(ret);
	} else if (unlikely((ret == -ENODATA) || (ret == -EILSEQ))) {
		dev_err(dev, "clock-names does not have valid value: %d", ret);
		return ERR_PTR(ret);
	} else if (unlikely(ret != 1)) {
		dev_err(dev,
			"Invalid number of clocks and regulators: %d. Expecting one pair per instance",
			ret);
		return ERR_PTR(-EINVAL);
	}

	ret = of_property_read_string_index(dev->of_node, "clock-names", 0, regulator_name);
	if (unlikely(ret)) {
		dev_err(dev, "failed to get string from clock-names: %d", ret);
		return ERR_PTR(ret);
	}

	regulator = devm_regulator_get_optional(dev, *regulator_name);
	if (IS_ERR(regulator)) {
		ret = PTR_ERR(regulator);
		if (ret == -ENODEV) {
			regulator = NULL;
			dev_info(dev, "Regulator (%s-supply) not found", *regulator_name);
			*regulator_name = NULL;
		} else
			dev_err(dev, "Failed to get (%s-supply) with err = %d",
				*regulator_name, ret);
	}

	return regulator;
}

static void panthor_governor_device_regulator_term(struct regulator *regulator)
{
	if (regulator)
		devm_regulator_put(regulator);
}

static struct clk *panthor_governor_device_clk_init(struct device *dev)
{
	return clk_get(dev, NULL);
}

static void panthor_governor_device_clk_term(struct clk *clk)
{
	clk_put(clk);
}
#endif /* CONFIG_MALI_MTK_DISABLE_REGULATOR */
static int panthor_governor_device_ioremap_init(struct platform_device *pdev)
{
	struct panthor_governor_device *mdev = dev_get_drvdata(&pdev->dev);
	struct resource *res;
	int ret = 0;

	res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
	if (res == NULL) {
		dev_err(&pdev->dev, "Invalid I/O resource");
		return -ENOENT;
	}

	mdev->gov_reg = ioremap(res->start, resource_size(res));
	if (IS_ERR_OR_NULL(mdev->gov_reg)) {
		dev_err(&pdev->dev, "Failed to ioremap resource");
		ret = -EIO;
	}

	return ret;
}

static void panthor_governor_device_ioremap_term(struct platform_device *pdev)
{
	struct panthor_governor_device *mdev = dev_get_drvdata(&pdev->dev);

	if (mdev->gov_reg)
		iounmap(mdev->gov_reg);
}

int panthor_governor_device_register(struct platform_device *const pdev)
{
	struct panthor_governor_device *mdev;
	void *devfreq_data = NULL;
	bool passive_gov = false;
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
	bool skip_gpu_turn_off = false;
#endif /* CONFIG_MALI_MTK_DISABLE_REGULATOR */
	int ret;

	if (IS_ERR_OR_NULL(pdev))
		return -EINVAL;

	passive_gov = !device_property_read_bool(&pdev->dev, "reg");

	mdev = dev_get_drvdata(&pdev->dev);

	if (IS_ERR_OR_NULL(mdev->core_mask))
		return -EINVAL;
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS))
	if (mdev->regulator_data.regulator) {
		ret = dev_pm_opp_set_regulators(mdev->dev,
						(const char *[]){mdev->regulator_data.name, NULL});
		if (ret < 0) {
			dev_err(mdev->dev, "Failed to set regulators for PM OPP: err = %d", ret);
			return ret;
		}
		mdev->regulator_data.token = ret;
	}

	ret = dev_pm_opp_of_add_table(mdev->dev);
	if (ret) {
		dev_err(mdev->dev, "Failed to initialize OPP table from dts: err = %d", ret);
		goto exit_opp_put_regulator;
	}

	ret = panthor_governor_device_opp_get(mdev->dev, &mdev->current_frequency,
						   &mdev->current_voltage,
						   DEVFREQ_FLAG_LEAST_UPPER_BOUND);
	if (ret)
		goto exit_opp_of_remove_table;

	mdev->devfreq_profile.initial_freq = mdev->current_frequency;

	if (passive_gov) {
		struct devfreq_passive_data *passive_data;
		struct devfreq *dfdev;

		passive_data = devm_kzalloc(mdev->dev, sizeof(*passive_data), GFP_KERNEL);
		if (IS_ERR_OR_NULL(passive_data)) {
			ret = -ENOMEM;
			goto exit_opp_of_remove_table;
		}

		devfreq_data = passive_data;

		dfdev = devfreq_get_devfreq_by_node(pdev->dev.parent->of_node);
		if (IS_ERR_OR_NULL(dfdev)) {
			ret = -EPROBE_DEFER;
			goto exit_kfree_passive_data;
		}

		passive_data->parent = dfdev;

		passive_data->parent_type = DEVFREQ_PARENT_DEV;
	}

	mdev->devfreq = devm_devfreq_add_device(
		mdev->dev, &mdev->devfreq_profile,
		passive_gov ? DEVFREQ_GOV_PASSIVE : DEVFREQ_GOV_SIMPLE_ONDEMAND, devfreq_data);
	if (IS_ERR(mdev->devfreq)) {
		ret = PTR_ERR(mdev->devfreq);
		dev_err(mdev->dev, "Failed to add devfreq device: err = %d", ret);
		mdev->devfreq = NULL;
		goto exit_kfree_passive_data;
	}

	lockdep_register_key(&mdev->devfreq_lockdep_key);

	mutex_lock(&mdev->devfreq->lock);
	lockdep_set_class(&mdev->devfreq->lock, &mdev->devfreq_lockdep_key);
	mutex_unlock(&mdev->devfreq->lock);

	dev_info(mdev->dev, "DEVFREQ_GOV: %s",
		 passive_gov ? DEVFREQ_GOV_PASSIVE : DEVFREQ_GOV_SIMPLE_ONDEMAND);

	devfreq_suspend_device(mdev->devfreq);
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
	ret = panthor_governor_gpu_turn_on(mdev);
	if (ret)
		goto exit_devfreq_remove;
#endif /* CONFIG_MALI_MTK_DISABLE_REGULATOR */
#endif /* CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS */

	ret = panthor_governor_core_mask_register(mdev->core_mask);
	if (ret) {
		dev_err(mdev->dev, "%s: failed to register core_mask", __func__);
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
		goto exit_gpu_turn_off;
#else
		goto exit_opp_of_remove_table;
#endif /* CONFIG_MALI_MTK_DISABLE_REGULATOR */
	}

#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS))
	ret = panthor_governor_ipa_register(mdev->ipa, mdev->current_frequency);
	if (ret) {
		dev_err(mdev->dev, "%s: failed to register IPA", __func__);
		goto exit_core_mask_unregister;
	}
#endif /* CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS */

#if IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	mtk_dvfs_init(mdev);
#endif /* CONFIG_MALI_MTK_DVFS_POLICY */

#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
	ret = panthor_governor_gpu_turn_off(mdev);
	if (ret) {
		skip_gpu_turn_off = true;
		goto exit_ipa_unregister;
	}
#endif /* CONFIG_MALI_MTK_DISABLE_REGULATOR */


	pm_runtime_enable(mdev->dev);
#if IS_ENABLED(CONFIG_MALI_MTK_PWR_CTRL)
	pm_runtime_set_autosuspend_delay(mdev->dev, PANTHOR_AUTOSUSPEND_TIMEOUT_MS);
#else
	pm_runtime_set_autosuspend_delay(mdev->dev, 100);
#endif /* CONFIG_MALI_MTK_PWR_CTRL */
	pm_runtime_use_autosuspend(mdev->dev);

	return ret;

#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
exit_ipa_unregister:
	panthor_governor_ipa_unregister(mdev->ipa);
#endif /* CONFIG_MALI_MTK_DISABLE_REGULATOR */

#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS))
exit_core_mask_unregister:
	panthor_governor_core_mask_unregister(mdev->core_mask);

#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
exit_gpu_turn_off:
	if (!skip_gpu_turn_off)
		panthor_governor_gpu_turn_off(mdev);

#endif /* CONFIG_MALI_MTK_DISABLE_REGULATOR */
exit_devfreq_remove:
	devm_devfreq_remove_device(mdev->dev, mdev->devfreq);
	mdev->devfreq = NULL;

exit_kfree_passive_data:
	if (passive_gov && devfreq_data)
		devm_kfree(mdev->dev, devfreq_data);
#endif /* CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS */
exit_opp_of_remove_table:
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS))
	dev_pm_opp_of_remove_table(mdev->dev);
#endif /* CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS */

#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS))
exit_opp_put_regulator:
	if (mdev->regulator_data.regulator)
		dev_pm_opp_put_regulators(mdev->regulator_data.token);
#endif /* CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS */

	return ret;
}
EXPORT_SYMBOL_IF_KUNIT(panthor_governor_device_register);

void panthor_governor_device_unregister(struct platform_device *pdev)
{
	struct panthor_governor_device *mdev;
	void *devfreq_data;

	if (WARN_ON(IS_ERR_OR_NULL(pdev)))
		return;

	mdev = dev_get_drvdata(&pdev->dev);

	pm_runtime_disable(mdev->dev);
	if (!pm_runtime_status_suspended(mdev->dev)) {
		WARN_ON(panthor_governor_suspend(mdev->dev));
		pm_runtime_set_suspended(mdev->dev);
	}

	panthor_governor_ipa_unregister(mdev->ipa);
	panthor_governor_core_mask_unregister(mdev->core_mask);

	if (mdev->devfreq) {
		devfreq_data = mdev->devfreq->data;
		devm_devfreq_remove_device(mdev->dev, mdev->devfreq);
		devm_kfree(mdev->dev, devfreq_data);
		mdev->devfreq = NULL;
	}

	lockdep_unregister_key(&mdev->devfreq_lockdep_key);

	dev_pm_opp_of_remove_table(mdev->dev);
	if (mdev->regulator_data.regulator)
		dev_pm_opp_put_regulators(mdev->regulator_data.token);
}
EXPORT_SYMBOL_IF_KUNIT(panthor_governor_device_unregister);
#if IS_ENABLED(CONFIG_MALI_MTK_PWR_CTRL)
int __must_check panthor_governor_mtk_am_system_pm_control(struct platform_device *pdev, int resume)
{
	struct device_node *deps_node;
	struct device_node *suppliers = NULL;
	struct device_node *supplier  = NULL;
	struct device_node *remote    = NULL;
	struct platform_device *gpu_sys_pdev;
	int ret = 0;

	deps_node = of_get_child_by_name(pdev->dev.of_node, "deps");
	if (!deps_node) {
		dev_err(&pdev->dev, "deps node is NULL");
		return -ENODEV;
	}

	suppliers = of_get_child_by_name(deps_node, "suppliers");
	if (!suppliers) {
		dev_err(&pdev->dev, "suppliers node is NULL");
		ret = -ENODEV;
		goto put_deps;
	}

	supplier = of_get_next_child(suppliers, NULL);
	if (!supplier) {
		dev_err(&pdev->dev, "supplier node is NULL");
		ret = -ENODEV;
		goto put_suppliers;
	}

	remote = of_parse_phandle(supplier, "remote", 0);
	if (!remote) {
		dev_err(&pdev->dev, "remote node is NULL");
		ret = -ENODEV;
		goto put_supplier;
	}

	gpu_sys_pdev = of_find_device_by_node(remote);
	if (!gpu_sys_pdev) {
		dev_err(&pdev->dev, "gpu_system pdev not found");
		ret = -ENODEV;
		goto put_remote;
	}

	if (resume == 1) {
		// resume gpu_system
		ret = pm_runtime_resume_and_get(&gpu_sys_pdev->dev);
		if (ret < 0) {
			dev_err(&pdev->dev, "pm_runtime_resume_and_get failed: %d", ret);
			goto put_remote;
		}
	} else {
		// suspend gpu_system
		pm_runtime_put_autosuspend(&gpu_sys_pdev->dev);
		put_device(&gpu_sys_pdev->dev);
	}

put_remote:
	of_node_put(remote);
put_supplier:
	of_node_put(supplier);
put_suppliers:
	of_node_put(suppliers);
put_deps:
	of_node_put(deps_node);
	return ret;
}
#endif /* CONFIG_MALI_MTK_PWR_CTRL */
int panthor_governor_device_init(struct platform_device *pdev,
				  struct panthor_governor_device_cfg *cfg)
{
	struct panthor_governor_device *mdev;
	struct device_node *dev_node;
	bool passive_gov;
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
	bool skip_gpu_turn_off = false;
#endif /* CONFIG_MALI_MTK_DISABLE_REGULATOR */
	int ret = 0;

	if (IS_ERR_OR_NULL(cfg) || IS_ERR_OR_NULL(pdev))
		return -EINVAL;

	dev_node = pdev->dev.of_node;

	if (!dev_node) {
		dev_err(&pdev->dev, "Missing device tree data");
		return -EINVAL;
	}

	ret = panthor_governor_of_parse_deps(pdev);
	if (ret)
		return ret;

	passive_gov = !device_property_read_bool(&pdev->dev, "reg");
	mdev = devm_kzalloc(&pdev->dev, sizeof(*mdev), GFP_KERNEL);

	if (IS_ERR_OR_NULL(mdev))
		return -ENOMEM;

	mdev->dev = &pdev->dev;
	platform_set_drvdata(pdev, mdev);
#if IS_ENABLED(CONFIG_MALI_MTK_PWR_CTRL)
	ret = panthor_governor_mtk_am_system_pm_control(pdev,1);
	if (ret)
		goto exit_platform_set_drvdata;
#endif /* CONFIG_MALI_MTK_PWR_CTRL */
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
	mdev->regulator_data.regulator =
		panthor_governor_device_regulator_init(&pdev->dev, &mdev->regulator_data.name);

	if (IS_ERR(mdev->regulator_data.regulator)) {
		ret = PTR_ERR(mdev->regulator_data.regulator);
		goto exit_platform_set_drvdata;
	}

	mdev->clk = panthor_governor_device_clk_init(&pdev->dev);

	if (IS_ERR_OR_NULL(mdev->clk)) {
		ret = PTR_ERR_OR_ZERO(mdev->clk);
		dev_err(&pdev->dev, "Failed to get clock: err = %d", ret);
		goto exit_regulator_term;
	}
#endif /* CONFIG_MALI_MTK_DISABLE_REGULATOR */
	if (cfg->funcs.governor)
		mdev->funcs = *cfg->funcs.governor;
	else if (!passive_gov) {
		mdev->funcs.ioremap_init = panthor_governor_device_ioremap_init;
		mdev->funcs.ioremap_term = panthor_governor_device_ioremap_term;
	}
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS))
	if (cfg->devfreq_profile)
		mdev->devfreq_profile = *(cfg->devfreq_profile);
	else {
		mdev->devfreq_profile = (struct devfreq_dev_profile){
			.get_cur_freq = panthor_governor_device_cur_freq,
			.get_dev_status = panthor_governor_device_status,
			.target = panthor_governor_device_target,
		};
		if (!passive_gov)
			mdev->devfreq_profile.polling_ms = PANTHOR_GOVERNOR_POLLING_MS_DEFAULT;
	}

	if (mdev->devfreq_profile.polling_ms &&
		((mdev->devfreq_profile.polling_ms < PANTHOR_GOVERNOR_POLLING_MS_MIN) ||
		 (mdev->devfreq_profile.polling_ms > PANTHOR_GOVERNOR_POLLING_MS_MAX))) {
		ret = -EINVAL;
		dev_err(mdev->dev,
			"DevFreq polling interval out of range: (req = %ums), (min = %ums), (max = %ums)",
			mdev->devfreq_profile.polling_ms, PANTHOR_GOVERNOR_POLLING_MS_MIN,
			PANTHOR_GOVERNOR_POLLING_MS_MAX);
		goto exit_clk_term;
	}
#endif /* CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS */
	if (mdev->funcs.ioremap_init) {
		ret = mdev->funcs.ioremap_init(pdev);
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS))
		if (ret)
			goto exit_clk_term;
#else
		if (ret)
			goto exit_platform_set_drvdata;
#endif /* CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS */
	}

#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
	ret = panthor_governor_gpu_turn_on(mdev);
	if (ret)
		goto exit_ioremap_term;
#endif /* (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR)) */

	mdev->core_mask =
		panthor_governor_core_mask_init(pdev, &mdev->gov_reg, cfg->funcs.core_mask);
	if (IS_ERR_OR_NULL(mdev->core_mask)) {
		ret = PTR_ERR_OR_ZERO(mdev->core_mask);
		dev_err(&pdev->dev, "%s: failed to initialize core_mask", __func__);
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
		goto exit_gpu_turn_off;
#else
		goto exit_ioremap_term;
#endif /* CONFIG_MALI_MTK_DISABLE_REGULATOR */
	}
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS))
	mdev->ipa = panthor_governor_ipa_init(pdev, &mdev->gov_reg, cfg->funcs.ipa);
	if (IS_ERR_OR_NULL(mdev->ipa)) {
		ret = PTR_ERR_OR_ZERO(mdev->ipa);
		dev_err(&pdev->dev, "%s: failed to initialize ipa", __func__);
		goto exit_core_mask_term;
	}

#endif /* CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS */
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
	ret = panthor_governor_gpu_turn_off(mdev);
	if (ret) {
		skip_gpu_turn_off = true;
		goto exit_ipa_term;
	}
#endif /* CONFIG_MALI_MTK_DISABLE_REGULATOR */
	atomic_inc(&panthor_governor_pdev_count);

	panthor_governor_trace_generic(mdev->dev, "probed");

	return ret;
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS))
exit_ipa_term:
	panthor_governor_ipa_term(mdev->ipa);
	mdev->ipa = NULL;

exit_core_mask_term:
	panthor_governor_core_mask_term(mdev->core_mask);
	mdev->core_mask = NULL;
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
exit_gpu_turn_off:
	if (!skip_gpu_turn_off)
		panthor_governor_gpu_turn_off(mdev);
#endif /* CONFIG_MALI_MTK_DISABLE_REGULATOR */
#endif /* CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS */

exit_ioremap_term:
	if (mdev->funcs.ioremap_term)
		mdev->funcs.ioremap_term(pdev);
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
exit_clk_term:
	panthor_governor_device_clk_term(mdev->clk);

exit_regulator_term:
	panthor_governor_device_regulator_term(mdev->regulator_data.regulator);
#endif /* CONFIG_MALI_MTK_DISABLE_REGULATOR */

exit_platform_set_drvdata:
	platform_set_drvdata(pdev, NULL);
	mdev->dev = NULL;

	devm_kfree(&pdev->dev, mdev);

	return ret;
}
EXPORT_SYMBOL_IF_KUNIT(panthor_governor_device_init);

void panthor_governor_device_term(struct platform_device *pdev)
{
	struct panthor_governor_device *mdev;

	if (WARN_ON(IS_ERR_OR_NULL(pdev)))
		return;

	mdev = platform_get_drvdata(pdev);
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS))
	panthor_governor_ipa_term(mdev->ipa);
#endif /* CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS */
	mdev->ipa = NULL;

	panthor_governor_core_mask_term(mdev->core_mask);
	mdev->core_mask = NULL;

	if (mdev->funcs.ioremap_term)
		mdev->funcs.ioremap_term(pdev);
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
	panthor_governor_device_clk_term(mdev->clk);
	panthor_governor_device_regulator_term(mdev->regulator_data.regulator);
#endif /* CONFIG_MALI_MTK_DISABLE_REGULATOR */

	mdev->dev = NULL;

	devm_kfree(&pdev->dev, mdev);

	WARN_ON(atomic_dec_return(&panthor_governor_pdev_count) < 0);
}
EXPORT_SYMBOL_IF_KUNIT(panthor_governor_device_term);

int panthor_governor_prepare(struct device *dev)
{
	if (pm_runtime_suspended(dev)) {
		panthor_governor_trace_generic(dev, "prepare pm_runtime_suspended");
		return 1;
	}

	panthor_governor_trace_generic(dev, "prepare");
	return 0;
}

int panthor_governor_suspend(struct device *dev)
{
	struct panthor_governor_device *mdev = dev_get_drvdata(dev);
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS))
	struct panthor_governor_ipa_client *ipa_client = mdev->ipa;
#endif
	int ret = 0;
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS))
	if (mdev->devfreq)
		devfreq_suspend_device(mdev->devfreq);

	if (ipa_client->funcs.suspend) {
		ret = ipa_client->funcs.suspend(ipa_client);

		if (WARN_ON(ret))
			return ret;
	}
#endif /* CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS */
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
	ret = panthor_governor_gpu_turn_off(mdev);
#endif /* CONFIG_MALI_MTK_DISABLE_REGULATOR */
	panthor_governor_trace_generic(dev, "suspend");
	return ret;
}

int panthor_governor_resume(struct device *dev)
{
	struct panthor_governor_device *mdev = dev_get_drvdata(dev);
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS))
	struct panthor_governor_ipa_client *ipa_client = mdev->ipa;
#endif
	int ret = 0;

#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
	ret = panthor_governor_gpu_turn_on(mdev);
	if (ret)
		return ret;

#endif /* CONFIG_MALI_MTK_DISABLE_REGULATOR */
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS))
	if (ipa_client->funcs.resume) {
		ret = ipa_client->funcs.resume(ipa_client, mdev->current_frequency);
#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_REGULATOR))
		if (WARN_ON(ret))
			return panthor_governor_gpu_turn_off(mdev);
#endif /* CONFIG_MALI_MTK_DISABLE_REGULATOR */
	}
#endif /* CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS */

#if IS_ENABLED(CONFIG_MALI_MTK_CORE_MASK_SET)
	if (mtk_common_ged_dvfs_get_gov_mask_enable() == 0) {
		if (!IS_ERR_OR_NULL(mdev->core_mask))
			panthor_governor_core_mask_resume(mdev->core_mask);
	}
#else
	panthor_governor_core_mask_resume(mdev->core_mask);
#endif /* CONFIG_MALI_MTK_CORE_MASK_SET */

#if (!IS_ENABLED(CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS))
	if (mdev->devfreq)
		devfreq_resume_device(mdev->devfreq);
#endif /*CONFIG_MALI_MTK_DISABLE_DEVFREQ_DVFS*/
	panthor_governor_trace_generic(dev, "resume");
	return ret;
}
