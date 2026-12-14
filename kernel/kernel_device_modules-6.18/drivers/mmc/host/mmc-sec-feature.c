// SPDX-License-Identifier: GPL-2.0
/*
 * Samsung Specific feature
 *
 * Copyright (C) 2026 Samsung Electronics Co., Ltd.
 *
 * Authors:
 *  Storage Driver <storage.sec@samsung.com>
 */
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/mmc/mmc.h>
#include <linux/sched/clock.h>

#include "mmc-sec-feature.h"
#include "mmc-sec-sysfs.h"

#define NOTI_PER_ERR(val, cnt) ((val) && !((val) % (cnt))) ? true : false

struct mmc_sec_feature_info mmc_sec_features;

static inline bool sd_sec_notify_error(struct mmc_sec_status_err_info *status_err)
{
	return (NOTI_PER_ERR(status_err->ge_cnt, 1000) ||
			NOTI_PER_ERR(status_err->ecc_cnt, 1000) ||
			NOTI_PER_ERR(status_err->wp_cnt, 100) ||
			NOTI_PER_ERR(status_err->oor_cnt, 100));
}

static int sd_sec_sdcard_uevent(const struct device *dev,
		struct kobj_uevent_env *env)
{
	struct mmc_host *host = dev_get_drvdata(dev);
	struct mmc_sec_status_err_info *status_err = &get_sdi_member(status_err);
	int retval;

	add_uevent_var(env, "DEVNAME=%s", dev->kobj.name);

	retval = add_uevent_var(env, "IOERROR=%s", host->card ? (
			sd_sec_notify_error(status_err) ?
			"YES" : "NO") : "NoCard");

	return retval;
}

static void sd_sec_sdcard_noti_work(struct work_struct *work)
{
	struct mmc_sec_device_info *cdi;
	struct mmc_sec_status_err_info *status_err = NULL;
	int ret;

	cdi = container_of(work, struct mmc_sec_device_info, noti_work);
	if (!cdi->mmc->card)
		return;

	status_err = &cdi->status_err;

	status_err->noti_cnt++;
	mmc_sec_pr(info, "%s: send notification for SD card IO error. cnt(%d)\n",
			mmc_hostname(cdi->mmc), status_err->noti_cnt);

	ret = kobject_uevent(&sec_sdcard_cmd_dev->kobj, KOBJ_CHANGE);
	if (ret)
		mmc_sec_pr(err, "%s: failed to send uevent with err %d\n", __func__, ret);
}

static struct device_type sdcard_type = {
	.uevent = sd_sec_sdcard_uevent,
};

static void mmc_sec_inc_err_count(int index, int error, u32 status)
{
	struct mmc_sec_err_info *err_log = NULL;
	int i = 0;
	int cpu = raw_smp_processor_id();

	if (!error)
		return;

	err_log = &get_sdi_member(err_info)[0];

	/*
	 * -EIO(-5): I/O error case. So log as CRC.
	 * -ENOMEDIUM(-123), etc: SW timeout and other error. So log as TIMEOUT.
	 */
	switch (error) {
	case -EIO:
		error = -EILSEQ;
		break;
	case -EILSEQ:
		break;
	default:
		error = -ETIMEDOUT;
		break;
	}

	for (i = 0; i < MAX_ERR_TYPE_INDEX; i++) {
		if (err_log[index + i].err_type == error) {
			index += i;
			break;
		}
	}

	if (i >= MAX_ERR_TYPE_INDEX)
		return;

	/* log device status and time if this is the first error  */
	if (!err_log[index].status || !(R1_CURRENT_STATE(status) & R1_STATE_TRAN))
		err_log[index].status = status;
	if (!err_log[index].first_issue_time)
		err_log[index].first_issue_time = cpu_clock(cpu);

	err_log[index].last_issue_time = cpu_clock(cpu);
	err_log[index].count++;
}

static void mmc_sec_inc_status_err(struct mmc_card *card, u32 status)
{
	struct mmc_sec_status_err_info *status_err = &get_sdi_member(status_err);
	bool noti;

	if (status & R1_ERROR)
		status_err->ge_cnt++;
	if (status & R1_CC_ERROR)
		status_err->cc_cnt++;
	if (status & R1_CARD_ECC_FAILED)
		status_err->ecc_cnt++;
	if (status & R1_WP_VIOLATION)
		status_err->wp_cnt++;
	if (status & R1_OUT_OF_RANGE)
		status_err->oor_cnt++;

	noti = sd_sec_notify_error(status_err);

	/*
	 * Make notification for SD card errors
	 *
	 * Condition :
	 *	 GE, ECC : Every 1000 error
	 *	 WP, OOR : Every  100 error
	 */
	if (noti && mmc_card_sd(card) && sec_sdcard_cmd_dev)
		schedule_work(&get_sdi_member(noti_work));
}

#define MMC_BLK_TIMEOUT_MS (9 * 1000)
static bool mmc_sec_check_busy_stuck(u32 status)
{
	if (time_before(jiffies,
		get_sdi_member(tstamp_last_cmd) + msecs_to_jiffies(MMC_BLK_TIMEOUT_MS)))
		return false;

	if (status && (!(status & R1_READY_FOR_DATA) ||
			(R1_CURRENT_STATE(status) == R1_STATE_PRG)))
		return true;

	return false;
}

static void mmc_sec_log_err_count(struct mmc_card *card, struct mmc_request *mrq)
{
	u32 status = (mrq->sbc ? mrq->sbc->resp[0] : 0) |
				(mrq->stop ? mrq->stop->resp[0] : 0) |
				(mrq->cmd ? mrq->cmd->resp[0] : 0);

	if (status & STATUS_MASK)
		mmc_sec_inc_status_err(card, status);

	if (mrq->cmd->error)
		mmc_sec_inc_err_count(SD_CMD_OFFSET, mrq->cmd->error, status);
	if (mrq->sbc && mrq->sbc->error)
		mmc_sec_inc_err_count(SD_SBC_OFFSET, mrq->sbc->error, status);
	if (mrq->data && mrq->data->error)
		mmc_sec_inc_err_count(SD_DATA_OFFSET, mrq->data->error, status);
	if (mrq->stop && mrq->stop->error)
		mmc_sec_inc_err_count(SD_STOP_OFFSET, mrq->stop->error, status);

	/*
	 * Core driver polls card busy for 10s, MMC_BLK_TIMEOUT_MS.
	 * If card status is still in prog state after 9s by cmd13
	 * and tstamp_last_cmd has not been updated by next cmd,
	 * log as write busy timeout.
	 */
	if (mrq->cmd->opcode != MMC_SEND_STATUS)
		return;

	if (mmc_sec_check_busy_stuck(status)) {
		/* card stuck in prg state */
		mmc_sec_inc_err_count(SD_BUSY_OFFSET, -ETIMEDOUT, status);
		/* not to check card busy again */
		set_sdi_member(tstamp_last_cmd, jiffies);
	}
}

static bool mmc_sec_check_cmd_type(struct mmc_request *mrq)
{
	/*
	 * cmd->flags info
	 * MMC_CMD_AC	 (0b00 << 5) : Addressed commands
	 * MMC_CMD_ADTC  (0b01 << 5) : Addressed data transfer commands
	 * MMC_CMD_BC	 (0b10 << 5) : Broadcast commands
	 * MMC_CMD_BCR	 (0b11 << 5) : Broadcast commands with response
	 *
	 * Log the errors only for AC or ADTC type
	 */
	if (!(mrq->cmd->flags & MMC_RSP_PRESENT))
		return false;

	if (mrq->cmd->flags & MMC_CMD_BC)
		return false;
	/*
	 * No need to check if MMC_RSP_136 set or cmd MMC_APP_CMD.
	 * CMD55 is sent with MMC_CMD_AC flag but no need to log.
	 */
	if ((mrq->cmd->flags & MMC_RSP_136) ||
			(mrq->cmd->opcode == MMC_APP_CMD))
		return false;

	return true;
}

void mmc_sec_check_req_err(struct mmc_host *mmc, struct mmc_request *mrq)
{
	if (!mmc->card || !mrq || !mrq->cmd)
		return;

	/* Return if the cmd is tuning block */
	if ((mrq->cmd->opcode == MMC_SEND_TUNING_BLOCK) ||
			(mrq->cmd->opcode == MMC_SEND_TUNING_BLOCK_HS200))
		return;

	/* set CMD(except CMD13) timestamp to check card stuck */
	if (mrq->cmd->opcode != MMC_SEND_STATUS)
		set_sdi_member(tstamp_last_cmd, jiffies);

	if (mmc_sec_check_cmd_type(mrq))
		mmc_sec_log_err_count(mmc->card, mrq);
}
EXPORT_SYMBOL_GPL(mmc_sec_check_req_err);

static void mmc_sec_clear_err_count(void)
{
	struct mmc_sec_err_info *err_log = &get_sdi_member(err_info)[0];
	struct mmc_sec_status_err_info *status_err = &get_sdi_member(status_err);
	int i;

	for (i = 0; i < MAX_LOG_INDEX; i++) {
		err_log[i].status = 0;
		err_log[i].first_issue_time = 0;
		err_log[i].last_issue_time = 0;
		err_log[i].count = 0;
	}

	memset(status_err, 0, sizeof(struct mmc_sec_status_err_info));
}

static void mmc_sec_init_err_count(struct mmc_sec_device_info *cdi)
{
	static const char *const req_types[] = {
		"sbc  ", "cmd  ", "data ", "stop ", "busy "
	};
	struct mmc_sec_err_info *err_log = &cdi->err_info[0];
	int i;

	/*
	 * err_log[0].type = "sbc  "
	 * err_log[0].err_type = -EILSEQ;
	 * err_log[1].type = "sbc  "
	 * err_log[1].err_type = -ETIMEDOUT;
	 * ...
	 */
	for (i = 0; i < MAX_LOG_INDEX; i++) {
		snprintf(err_log[i].type, sizeof(char) * 5, "%s",
				req_types[i / MAX_ERR_TYPE_INDEX]);

		err_log[i].err_type =
			(i % MAX_ERR_TYPE_INDEX == 0) ? -EILSEQ : -ETIMEDOUT;
	}
}

void mmc_sec_card_event(struct mmc_host *mmc)
{
	bool status;
	unsigned int curr_cd_cnt = get_sdi_member(card_detect_cnt);

	status = mmc_gpio_get_cd(mmc) > 0 ? true : false;
	if (!status)
		mmc->unused = 0;

	if (curr_cd_cnt < UINT_MAX)
		set_sdi_member(card_detect_cnt, curr_cd_cnt + 1);

	mmc_sec_clear_err_count();
}
EXPORT_SYMBOL_GPL(mmc_sec_card_event);

void mmc_sec_set_features(struct mmc_host *mmc, int id)
{
	struct device *dev = mmc_sec_features.dev;
	struct mmc_sec_device_info *cdi = NULL;

	/* only for SD card(id == 1) */
	if (id != 1)
		return;

	cdi = devm_kzalloc(dev, sizeof(struct mmc_sec_device_info),
			GFP_KERNEL);
	if (!cdi) {
		mmc_sec_pr(err, "%s : Failed allocating cdi(%lu)\n",
				__func__, sizeof(struct mmc_sec_device_info));
		return;
	}

	cdi->mmc = mmc;

	mmc_sec_features.sdi = cdi;

	/* caps */
	mmc->caps |= MMC_CAP_CD_WAKE;
	mmc->caps2 |= MMC_CAP2_NO_PRESCAN_POWERUP;

	/* Initialize cd_cnt to 0 */
	cdi->card_detect_cnt = 0;

	mmc_sec_init_err_count(cdi);

	mmc_sec_init_sysfs(mmc);

	/* register sd uevent */
	sec_sdcard_cmd_dev->type = &sdcard_type;
	INIT_WORK(&cdi->noti_work, sd_sec_sdcard_noti_work);
}
EXPORT_SYMBOL_GPL(mmc_sec_set_features);

void mmc_sec_remove_features(struct mmc_host *mmc)
{
	mmc_sec_remove_sysfs(mmc);
}
EXPORT_SYMBOL_GPL(mmc_sec_remove_features);

static const struct of_device_id mmc_sec_driver_match[] = {
	{ .compatible = "samsung,mmc-sec-driver" },
	{},
};
MODULE_DEVICE_TABLE(of, mmc_sec_driver_match);

static int mmc_sec_driver_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;

	mmc_sec_features.dev = dev;

	return 0;
}

static void mmc_sec_driver_remove(struct platform_device *pdev)
{
	return;
}

static struct platform_driver mmc_sec_platform_driver = {
	.driver = {
		.name = "mmc-sec-driver",
		.owner = THIS_MODULE,
		.of_match_table = of_match_ptr(mmc_sec_driver_match),
	},
	.probe = mmc_sec_driver_probe,
	.remove = mmc_sec_driver_remove,
};

module_platform_driver(mmc_sec_platform_driver);

MODULE_LICENSE("GPL v2");
MODULE_AUTHOR("Storage Driver <storage.sec@samsung.com>");
MODULE_DESCRIPTION("Samsung specific MMC/SD feature");
MODULE_VERSION("1.0");
