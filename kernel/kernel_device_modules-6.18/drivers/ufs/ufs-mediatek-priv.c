// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2025 MediaTek Inc.
 * Authors:
 *	Peter Wang <peter.wang@mediatek.com>
 */

#include <linux/cpufreq.h>
#include <linux/delay.h>
#include <linux/suspend.h>
#include <ufs/ufshcd.h>

#include "ufs-mediatek.h"
#include "ufs-mediatek-mimic.h"
#include "ufs-mediatek-priv.h"

#include <thermal_hint.h>

#define UFS_WAKE_LOCK_TIMEOUT_MS	5000
static void ufs_mtk_config_pwr_mode(struct ufs_hba *hba, int mode,
	bool scale_allow)
{
	struct ufs_pa_layer_attr pwr_info = { 0 };
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	ktime_t timeout, time_checked;
	int err;

	/* Config desired power info */
	memcpy(&pwr_info, &hba->pwr_info, sizeof(struct ufs_pa_layer_attr));

	if (mode == CLK_FORCE_SCALE_UP) {
		pwr_info.gear_rx = host->max_gear;
		pwr_info.gear_tx = host->max_gear;
	} else if (mode == CLK_FORCE_SCALE_DOWN) {
		if (scale_allow) {
			/* min_gear is set by MTK */
			pwr_info.gear_rx = hba->clk_scaling.min_gear;
			pwr_info.gear_tx = hba->clk_scaling.min_gear;
		} else {
			/*
			 * min_gear is set by default, which is G1.
			 * Just set to max_gear because in this case, we only
			 * use max gear as default gear.
			 */
			pwr_info.gear_rx = host->max_gear;
			pwr_info.gear_tx = host->max_gear;
		}
	} else if (mode == CLK_FORCE_SCALE_G1) {
		pwr_info.gear_rx = UFS_HS_G1;
		pwr_info.gear_tx = UFS_HS_G1;
	}

	__pm_stay_awake(host->ufs_wake_lock);

	/* make sure pm resume done */
	timeout = ktime_add_ms(ktime_get(), UFS_WAKE_LOCK_TIMEOUT_MS);
	do {
		time_checked = ktime_get();

		/* Wait until suspend flow exit */
		if (pm_suspend_target_state == PM_SUSPEND_ON)
			goto rpm;

		usleep_range(100, 200);
	} while (ktime_before(time_checked, timeout));

	dev_warn(hba->dev, "Wait suspend status timeout, status = %d\n", pm_suspend_target_state);
	__pm_relax(host->ufs_wake_lock);
	return;
rpm:
	pm_runtime_get_sync(&hba->ufs_device_wlun->sdev_gendev);
	blk_mq_quiesce_tagset(&hba->host->tag_set);
	ufshcd_hold(hba);

	if (ufsm_wait_for_pending_cmds(hba, 1000 * 1000)) { /* 1 sec */
		dev_err(hba->dev, "%s: ufshcd_wait_for_doorbell_clr timeout!\n",
				__func__);
		goto out;
	}

	/* Scale up, change clk mux before change gear */
	if ((mode == CLK_FORCE_SCALE_UP) && scale_allow) {
		ufsm_pm_qos_update(hba, true); // TODO: export ufshcd_pm_qos_update
		_ufs_mtk_clk_scale(hba, true);
	}

	/* Start change power mode */
	err = ufshcd_config_pwr_mode(hba, &pwr_info,
				     UFSHCD_PMC_POLICY_DONT_FORCE);
	if (err) {
		dev_err(hba->dev, "%s: Failed setting power mode, err = %d\n",
				__func__, err);
	} else {
		dev_info(hba->dev,
		      "%s: PMC Success! [RX, TX]: gear=[%d, %d], pwr[%d, %d]\n",
		      __func__,
		      hba->pwr_info.gear_rx, hba->pwr_info.gear_tx,
		      hba->pwr_info.pwr_rx, hba->pwr_info.pwr_tx);
	}

	/* Scale down, change clk mux after change gear */
	if ((mode != CLK_FORCE_SCALE_UP) && scale_allow) {
		ufsm_pm_qos_update(hba, false); // TODO: export ufshcd_pm_qos_update
		_ufs_mtk_clk_scale(hba, false);
	}

out:
	ufshcd_release(hba);
	blk_mq_unquiesce_tagset(&hba->host->tag_set);
	pm_runtime_put(&hba->ufs_device_wlun->sdev_gendev);
	__pm_relax(host->ufs_wake_lock);
}

static DEFINE_SEMAPHORE(mtk_scaling_sem, 1);
void ufs_mtk_dynamic_clock_scaling(struct ufs_hba *hba, int mode)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	unsigned long flags;
	bool scale_allow = true;
	bool scale_suspend = false;
	bool scale_resume = false;

	/* Already in desire mode */
	if (host->clk_scale_mode == mode)
		return;
	host->clk_scale_mode = mode;

	/* UFS version is below 4.0, clock scaling is not necessary */
	if (hba->dev_info.wspecversion < 0x0400)
		scale_allow = false;

	/* Host not support clock scaling or disable by customer */
	if (!hba->clk_scaling.is_initialized)
		scale_allow = false;

	/*
	 * Make sure call devfreq_resume_device/devfreq_suspend_device not in
	 * UFS runtime suspend state. Or we may have abnormal scale up in
	 * runtime suspend which mtcmos is not on.
	 */
	pm_runtime_get_sync(&hba->ufs_device_wlun->sdev_gendev);
	down(&mtk_scaling_sem);

	if (mode == CLK_SCALE_FREE_RUN) {
		blk_mq_quiesce_tagset(&hba->host->tag_set);
		if (host->saved_gear >= UFS_HS_G5)
			ufs_mtk_config_pwr_mode(hba, CLK_FORCE_SCALE_UP,
				scale_allow);
		else
			ufs_mtk_config_pwr_mode(hba, CLK_FORCE_SCALE_DOWN,
				scale_allow);

		if (scale_allow) {
			spin_lock_irqsave(hba->host->host_lock, flags);
			if (hba->clk_scaling.is_suspended) {
				scale_resume = true;
				hba->clk_scaling.is_suspended = false;
			}
			spin_unlock_irqrestore(hba->host->host_lock, flags);

			if (scale_resume)
				devfreq_resume_device(hba->devfreq);
			hba->caps |= UFSHCD_CAP_CLK_SCALING;
			hba->clk_scaling.active_reqs = 0;
		}
		blk_mq_unquiesce_tagset(&hba->host->tag_set);

		host->clk_scale_forced = false;
	} else {
		if (!host->clk_scale_forced) {
			if (scale_allow) {
				hba->caps &= ~UFSHCD_CAP_CLK_SCALING;
				/* Make sure no resume work on-going */
				cancel_work_sync(&hba->clk_scaling.resume_work);
				spin_lock_irqsave(hba->host->host_lock, flags);
				if (!hba->clk_scaling.is_suspended) {
					scale_suspend = true;
					hba->clk_scaling.is_suspended = true;
					hba->clk_scaling.window_start_t = 0;
				}
				spin_unlock_irqrestore(hba->host->host_lock, flags);

				if (scale_suspend)
					devfreq_suspend_device(hba->devfreq);
			}

			host->saved_gear = hba->pwr_info.gear_rx;
			host->clk_scale_forced = true;
		}

		ufs_mtk_config_pwr_mode(hba, mode, scale_allow);
	}

	up(&mtk_scaling_sem);
	pm_runtime_put(&hba->ufs_device_wlun->sdev_gendev);
}

/*
 * Ref-clk start calibration may have jiter, block requests and enter ah8
 */
int ufs_mtk_cali_hold(void)
{
	struct ufs_hba *hba;
	u64 timeout = 1000 * 1000; /* 1 sec */
	int i, ret = 0;

	for (i = 0; i < HOST_CNT; i++) {
		hba = ufshba[i];
		if (!hba)
			continue;

		pm_runtime_get_sync(&hba->ufs_device_wlun->sdev_gendev);
		blk_mq_quiesce_tagset(&hba->host->tag_set);

		if (ufsm_wait_for_pending_cmds(hba, timeout)) {
			dev_err(hba->dev, "%s: wait doorbell clr timeout!\n",
					__func__);
			blk_mq_unquiesce_tagset(&hba->host->tag_set);
			pm_runtime_put(&hba->ufs_device_wlun->sdev_gendev);
			ret = -EBUSY;
		}

		/*
		* To make sure clock scaling isn't work when ref-clk
		* calibration ongoing
		*/
		if (ufshcd_is_clkscaling_supported(hba)) {
			queue_work(hba->clk_scaling.workq,
				&hba->clk_scaling.suspend_work);
			flush_work(&hba->clk_scaling.suspend_work);
		}

		/* Make sure host enter AH8 and clock off */
		mdelay(15);

		down(&hba->host_sem);

		dev_info(hba->dev, "%s: UFS Block Request ret = %d\n",
			__func__, ret);
	}

	return ret;
}
EXPORT_SYMBOL_GPL(ufs_mtk_cali_hold);

/*
 * Ref-clk calibration end, unblock requests
 */
int ufs_mtk_cali_release(void)
{
	struct ufs_hba *hba;
	int i;

	for (i = 0; i < HOST_CNT; i++) {
		hba = ufshba[i];
		if (!hba)
			continue;

		up(&hba->host_sem);

		blk_mq_unquiesce_tagset(&hba->host->tag_set);
		pm_runtime_put(&hba->ufs_device_wlun->sdev_gendev);

		dev_info(hba->dev, "%s: UFS Unblock Request Success!\n",
			__func__);
	}

	return 0;
}
EXPORT_SYMBOL_GPL(ufs_mtk_cali_release);

static int ufs_thermal_hint_callback(struct notifier_block *nb,
	unsigned long event, void *data)
{
	struct ufs_hba *hba;

	hba = ufshba[0];
	if (!hba)
		goto out;

	/* Thermal hint received */
	if (event)
		ufs_mtk_clkscale_control(hba, CLK_SCALE_OP_THERMAL_HINT);
	else
		ufs_mtk_clkscale_control(hba, CLK_SCALE_OP_THERMAL_FREE);
out:
	return NOTIFY_OK;
}

static struct notifier_block ufs_thermal_hint_notifier = {
	.notifier_call = ufs_thermal_hint_callback,
};

void ufs_thermal_hint_init(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host;
	char str[32];

	host = ufshcd_get_variant(hba);
	if (host->ip_ver != IP_VER_MT6995_A0)
		return;

	snprintf(str, sizeof(str), "ufs_cooling%d", host->host_id);
	mtk_thermal_hint_notify_register(str, &ufs_thermal_hint_notifier);
}
EXPORT_SYMBOL_GPL(ufs_thermal_hint_init);

unsigned int ufs_mtk_get_mcq_irq_cpu(struct ufs_hba *hba, unsigned int cpu)
{
	static unsigned int cq0_cpu = UINT_MAX;
	struct cpufreq_policy *policy;

	if (cq0_cpu == UINT_MAX) {
		policy = cpufreq_cpu_get(0);
		if (!policy) {
			dev_info(hba->dev, "%s: fail to get cpufreq_policy, use cpu3 for CQ0\n",
				 __func__);
			cq0_cpu = 3;
		} else {
			cq0_cpu = cpumask_last(policy->related_cpus);
			cpufreq_cpu_put(policy);
		}
	}

	return (cpu == 0) ? cq0_cpu : cpu;
}
EXPORT_SYMBOL_GPL(ufs_mtk_get_mcq_irq_cpu);

/**
 * clk_scale_op_apply - Helper to perform scaling.
 * @hba: The UFS host adapter.
 * @op: The scaling operation to perform.
 *
 * Should be called with host_sem held.
 */
static void clk_scale_op_apply(struct ufs_hba *hba, enum clk_scale_op op)
{
	switch (op) {
	case CLK_SCALE_OP_FREE_RUN:
		ufs_mtk_dynamic_clock_scaling(hba, CLK_SCALE_FREE_RUN);
		break;

	case CLK_SCALE_OP_DOWN:
	case CLK_SCALE_OP_DOWN_LOCK:
	case CLK_SCALE_OP_THERMAL_HINT:
		ufs_mtk_dynamic_clock_scaling(hba, CLK_FORCE_SCALE_DOWN);
		break;

	case CLK_SCALE_OP_UP:
	case CLK_SCALE_OP_UP_LOCK:
		ufs_mtk_dynamic_clock_scaling(hba, CLK_FORCE_SCALE_UP);
		break;

	default:
		/* Should not happen for scaling ops */
		break;
	}
}

/**
 * ufs_mtk_clkscale_control - Controls the UFS clock scaling policy.
 * @hba: The UFS host adapter.
 * @op: The clock scaling operation to perform.
 *
 * Returns 0 on success, or a negative error code on failure.
 */
int ufs_mtk_clkscale_control(struct ufs_hba *hba, enum clk_scale_op op)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	bool is_thermal, is_forbid;
	int ret = 0;

	/* Only UFS 4.0 device need  */
	if (hba->dev_info.wspecversion < 0x0400)
		return 0;

	down(&hba->host_sem);

	is_thermal = !!(host->clkscale_control_state & CLK_SCALE_THERMAL);
	is_forbid = !!(host->clkscale_control_state & CLK_SCALE_FORBID);

	switch (op) {
	/* Basic Scaling Operations */
	case CLK_SCALE_OP_FREE_RUN:
	case CLK_SCALE_OP_DOWN:
	case CLK_SCALE_OP_UP:
		if (is_forbid || is_thermal) {
			ret = -EBUSY;
		} else {
			clk_scale_op_apply(hba, op);
			host->clkscale_control_last_op = op;
		}
		break;

	/* Thermal Operations */
	case CLK_SCALE_OP_THERMAL_HINT:
		if (is_thermal)
			break;
		else if (!is_forbid)
			clk_scale_op_apply(hba, CLK_SCALE_OP_THERMAL_HINT);
		host->clkscale_control_state |= CLK_SCALE_THERMAL;
		break;

	case CLK_SCALE_OP_THERMAL_FREE:
		if (!is_thermal)
			break;
		else if (!is_forbid)
			clk_scale_op_apply(hba, host->clkscale_control_last_op);
		host->clkscale_control_state &= ~CLK_SCALE_THERMAL;
		break;

	/* Locking Operations */
	case CLK_SCALE_OP_DOWN_LOCK:
	case CLK_SCALE_OP_UP_LOCK:
		if (is_forbid) {
			ret = -EBUSY;
		} else {
			clk_scale_op_apply(hba, op);
			host->clkscale_control_state |= CLK_SCALE_FORBID;
		}
		break;

	/* Unlocking Operations */
	case CLK_SCALE_OP_UNLOCK:
		if (!is_forbid)
			break;
		else if (is_thermal)
			clk_scale_op_apply(hba, CLK_SCALE_OP_THERMAL_HINT);
		else
			clk_scale_op_apply(hba, host->clkscale_control_last_op);
		host->clkscale_control_state &= ~CLK_SCALE_FORBID;
		break;

	default:
		ret = -EINVAL;
		break;
	}

	up(&hba->host_sem);

	return ret;
}
EXPORT_SYMBOL_GPL(ufs_mtk_clkscale_control);
