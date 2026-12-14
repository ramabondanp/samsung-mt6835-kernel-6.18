// SPDX-License-Identifier: GPL-2.0
/*
 * Samsung Specific feature
 *
 * Copyright (C) 2026 Samsung Electronics Co., Ltd.
 *
 * Authors:
 *  Storage Driver <storage.sec@samsung.com>
 */

#include <linux/device.h>
#include <linux/of_gpio.h>
#include <linux/sec_class.h>

#include "../core/host.h"
#include "../core/card.h"

#include "mmc-sec-sysfs.h"

static const char *const uhs_speed_modes[] = {
	[UHS_SDR12_BUS_SPEED] = "SDR12",
	[UHS_SDR25_BUS_SPEED] = "SDR25",
	[UHS_SDR50_BUS_SPEED] = "SDR50",
	[UHS_SDR104_BUS_SPEED] = "SDR104",
	[UHS_DDR50_BUS_SPEED] = "DDR50",
};

struct device *sec_sdcard_cmd_dev;
struct device *sec_sdinfo_cmd_dev;
struct device *sec_sddata_cmd_dev;

static inline const char *sd_sec_get_size(struct mmc_card *card)
{
	static const char *const unit[] = {"KB", "MB", "GB", "TB"};
	static char size[6] = {};
	unsigned int capacity;
	int digit = 1;

	if (card->csd.read_blkbits == 9) /* 1 Sector = 512 Bytes */
		capacity = (card->csd.capacity) >> 1;
	else if (card->csd.read_blkbits == 11) /* 1 Sector = 2048 Bytes */
		capacity = (card->csd.capacity) << 1;
	else /* 1 Sector = 1024 Bytes */
		capacity = card->csd.capacity;

	if (capacity >= 380000000 && capacity <= 410000000) {
		snprintf(size, 6, "400GB");
	} else if (capacity >= 190000000 && capacity <= 210000000) {
		snprintf(size, 6, "200GB");
	} else {
		while (capacity >>= 1)
			digit++;
		snprintf(size, 6, "%d%s", 1 << (digit % 10), unit[digit / 10]);
	}

	return size;
}

static inline const char *sd_sec_get_speedmode(struct mmc_card *card)
{
	if (mmc_card_uhs(card))
		return uhs_speed_modes[card->sd_bus_speed];

	if (mmc_card_hs(card))
		return "HS";

	return "DS";
}

static ssize_t sd_sec_status_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct mmc_host *mmc = dev_get_drvdata(dev);
	struct device_node *np = mmc_sec_features.dev->of_node;

	if (!of_property_read_bool(np, "sec,hotplug-sd-slot")) {
		if (!mmc_gpio_get_cd(mmc)) {
			mmc_sec_pr(err, "SD slot tray Removed.\n");
			return sysfs_emit(buf, "%s\n", "Notray");
		}
	}

	if (mmc->card) {
		mmc_sec_pr(err, "SD card inserted.\n");
		return sysfs_emit(buf, "%s\n", "Insert");
	}

	mmc_sec_pr(err, "SD card removed.\n");
	return sysfs_emit(buf, "%s\n", "Remove");
}

static ssize_t sd_sec_maxmode_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct mmc_host *mmc = dev_get_drvdata(dev);
	struct device_node *np = mmc->parent->of_node;
	const char *bus_speed_mode = NULL;

	if (of_find_property(np, "sd-uhs-sdr104", NULL))
		bus_speed_mode = uhs_speed_modes[UHS_SDR104_BUS_SPEED];
	else if (of_find_property(np, "sd-uhs-ddr50", NULL))
		bus_speed_mode = uhs_speed_modes[UHS_DDR50_BUS_SPEED];
	else if (of_find_property(np, "sd-uhs-sdr50", NULL))
		bus_speed_mode = uhs_speed_modes[UHS_SDR50_BUS_SPEED];
	else if (of_find_property(np, "sd-uhs-sdr25", NULL))
		bus_speed_mode = uhs_speed_modes[UHS_SDR25_BUS_SPEED];
	else if (of_find_property(np, "sd-uhs-sdr12", NULL))
		bus_speed_mode = uhs_speed_modes[UHS_SDR12_BUS_SPEED];
	else if (of_find_property(np, "cap-sd-highspeed", NULL))
		bus_speed_mode = "HS";
	else
		bus_speed_mode = "DS";

	mmc_sec_pr(info, "%s : Max supported host speed mode = %s\n",
				__func__, bus_speed_mode);
	return sysfs_emit(buf, "%s\n", bus_speed_mode);
}

static ssize_t sd_sec_curmode_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct mmc_host *mmc = dev_get_drvdata(dev);
	const char *bus_speed_mode = NULL;

	if (mmc && mmc->card)
		bus_speed_mode = sd_sec_get_speedmode(mmc->card);
	else
		bus_speed_mode = "No Card";

	mmc_sec_pr(info, "%s : Current SD card speed = %s\n",
				__func__, bus_speed_mode);
	return sysfs_emit(buf, "%u\n", get_sdi_member(card_detect_cnt));
}

static ssize_t sd_sec_detect_cnt_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	mmc_sec_pr(info, "%s : CD count is = %u\n",
					__func__, get_sdi_member(card_detect_cnt));
	return sysfs_emit(buf, "%u\n", get_sdi_member(card_detect_cnt));
}

static inline void mmc_sec_calc_error_count(struct mmc_sec_err_info *err_log,
		unsigned long long *crc_cnt, unsigned long long *tmo_cnt)
{
	int i;

	/* Only sbc(0,1)/cmd(2,3)/data(4,5) is checked. */
	for (i = 0; i < 6; i++) {
		if (err_log[i].err_type == -EILSEQ && *crc_cnt < U64_MAX)
			*crc_cnt += err_log[i].count;
		if (err_log[i].err_type == -ETIMEDOUT && *tmo_cnt < U64_MAX)
			*tmo_cnt += err_log[i].count;
	}
}

static ssize_t sd_sec_error_count_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct mmc_host *mmc = dev_get_drvdata(dev);
	struct mmc_card *card = mmc->card;
	struct mmc_sec_err_info *err_log = NULL;
	struct mmc_sec_status_err_info *status_err = NULL;
	u64 crc_cnt = 0;
	u64 tmo_cnt = 0;
	int len = 0;
	int i;

	if (!card) {
		len = sysfs_emit(buf, "%s\n", "No card");
		goto out;
	}

	err_log = &get_sdi_member(err_info)[0];
	status_err = &get_sdi_member(status_err);

	len += sysfs_emit_at(buf, len, "%s\n",
				"type : err    status: first_issue_time:  last_issue_time:      count");

	for (i = 0; i < MAX_LOG_INDEX; i++) {
		len += sysfs_emit_at(buf, len,
				"%5s:%4d 0x%08x %16llu, %16llu, %10d\n",
				err_log[i].type, err_log[i].err_type,
				err_log[i].status,
				err_log[i].first_issue_time,
				err_log[i].last_issue_time,
				err_log[i].count);
	}

	mmc_sec_calc_error_count(err_log, &crc_cnt, &tmo_cnt);

	len += sysfs_emit_at(buf, len,
			"GE:%d,CC:%d,ECC:%d,WP:%d,OOR:%d,CRC:%lld,TMO:%lld\n",
			status_err->ge_cnt, status_err->cc_cnt,
			status_err->ecc_cnt, status_err->wp_cnt,
			status_err->oor_cnt, crc_cnt, tmo_cnt);
out:
	return len;
}

static ssize_t sd_sec_summary_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct mmc_host *mmc = dev_get_drvdata(dev);
	struct mmc_card *card;
	struct mmc_sec_status_err_info *status_err = &get_sdi_member(status_err);
	unsigned int serial;
	const char *size = NULL;
	const char *bus_speed_mode = NULL;

	if (mmc->card) {
		card = mmc->card;

		/* SERIAL */
		serial = card->cid.serial & (0x0000FFFF);

		/* SIZE */
		size = sd_sec_get_size(card);

		/* SPEEDMODE */
		bus_speed_mode = sd_sec_get_speedmode(card);

		/* SUMMARY */
		mmc_sec_pr(info, "MANID : 0x%02X, SERIAL : %04X, SIZE : %s, SPEEDMODE : %s\n",
				card->cid.manfid, serial, size, bus_speed_mode);
		return sysfs_emit(buf, "\"MANID\":\"0x%02X\",\"SERIAL\":\"%04X\""\
				",\"SIZE\":\"%s\",\"SPEEDMODE\":\"%s\",\"NOTI\":\"%d\"\n",
				card->cid.manfid, serial, size, bus_speed_mode,
				status_err->noti_cnt);
	} else {
		/* SUMMARY : No SD Card Case */
		mmc_sec_pr(info, "%s : No SD Card\n", __func__);
		return sysfs_emit(buf, "\"MANID\":\"NoCard\",\"SERIAL\":\"NoCard\""\
			",\"SIZE\":\"NoCard\",\"SPEEDMODE\":\"NoCard\",\"NOTI\":\"NoCard\"\n");
	}
}

static ssize_t sd_sec_cid_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct mmc_host *mmc = get_sdi_member(mmc);
	struct mmc_card *card = mmc->card;

	if (!card)
		return sysfs_emit(buf, "%s\n", "no card");

	return sysfs_emit(buf, "%08x%08x%08x%08x\n",
			card->raw_cid[0], card->raw_cid[1],
			card->raw_cid[2], card->raw_cid[3]);
}

static ssize_t sd_sec_count_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct mmc_host *mmc = get_sdi_member(mmc);
	struct mmc_card *card = mmc->card;
	struct mmc_sec_err_info *err_log = NULL;
	u64 total_cnt = 0;
	int i;

	if (!card)
		return sysfs_emit(buf, "%s\n", "no card");

	err_log = &get_sdi_member(err_info)[0];

	for (i = 0; i < 6; i++) {
		if (total_cnt < U64_MAX)
			total_cnt += err_log[i].count;
	}

	return sysfs_emit(buf, "%lld\n", total_cnt);
}

static ssize_t sd_sec_health_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct mmc_host *mmc = get_sdi_member(mmc);
	struct mmc_card *card = mmc->card;
	struct mmc_sec_err_info *err_log = NULL;
	struct mmc_sec_status_err_info *status_err = NULL;
	u64 crc_cnt = 0;
	u64 tmo_cnt = 0;

	if (!card)
		/* There should be no spaces in 'No Card'(Vold Team). */
		return sysfs_emit(buf, "%s\n", "NOCARD");

	err_log = &get_sdi_member(err_info)[0];
	status_err = &get_sdi_member(status_err);

	mmc_sec_calc_error_count(err_log, &crc_cnt, &tmo_cnt);

	if (status_err->ge_cnt > 100 || status_err->ecc_cnt > 0 ||
			status_err->wp_cnt > 0 || status_err->oor_cnt > 10 ||
			tmo_cnt > 100 || crc_cnt > 100)
		return sysfs_emit(buf, "%s\n", "BAD");

	return sysfs_emit(buf, "%s\n", "GOOD");
}

static ssize_t sd_sec_reason_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct mmc_host *mmc = get_sdi_member(mmc);
	struct mmc_card *card = mmc->card;

	if (!card)
		return sysfs_emit(buf, "%s\n",
				mmc->unused ? "INITFAIL" : "NOCARD");

	return sysfs_emit(buf, "%s\n",
			mmc_card_readonly(card) ? "PERMWP" : "NORMAL");
}

#define MMC_SD_SEC_CALC_STATUS_ERR(member) ({ \
		cur_status_err->member = status_err->member - saved_status_err->member; })

static inline void sd_sec_get_curr_err_info(unsigned long long *crc_cnt,
		unsigned long long *tmo_cnt, struct mmc_sec_status_err_info *cur_status_err)
{
	struct mmc_sec_err_info *err_log = &get_sdi_member(err_info)[0];
	struct mmc_sec_err_info *saved_err_log = &get_sdi_member(saved_err_info)[0];
	struct mmc_sec_status_err_info *status_err = &get_sdi_member(status_err);
	struct mmc_sec_status_err_info *saved_status_err = &get_sdi_member(saved_status_err);
	int i;

	/* Only sbc(0,1)/cmd(2,3)/data(4,5) is checked. */
	for (i = 0; i < 6; i++) {
		if (err_log[i].err_type == -EILSEQ && *crc_cnt < U64_MAX)
			*crc_cnt += (err_log[i].count - saved_err_log[i].count);
		if (err_log[i].err_type == -ETIMEDOUT && *tmo_cnt < U64_MAX)
			*tmo_cnt += (err_log[i].count - saved_err_log[i].count);
	}

	MMC_SD_SEC_CALC_STATUS_ERR(ge_cnt);
	MMC_SD_SEC_CALC_STATUS_ERR(cc_cnt);
	MMC_SD_SEC_CALC_STATUS_ERR(ecc_cnt);
	MMC_SD_SEC_CALC_STATUS_ERR(wp_cnt);
	MMC_SD_SEC_CALC_STATUS_ERR(oor_cnt);
	MMC_SD_SEC_CALC_STATUS_ERR(noti_cnt);
}

#define MMC_SD_SEC_SAVE_STATUS_ERR(member) ({ \
		saved_status_err->member = status_err->member; })

static inline void sd_sec_save_err_info(void)
{
	struct mmc_sec_err_info *err_log = &get_sdi_member(err_info)[0];
	struct mmc_sec_err_info *saved_err_log = &get_sdi_member(saved_err_info)[0];
	struct mmc_sec_status_err_info *status_err = &get_sdi_member(status_err);
	struct mmc_sec_status_err_info *saved_status_err = &get_sdi_member(saved_status_err);
	int i;

	/* Save current error count */
	for (i = 0; i < MAX_LOG_INDEX; i++)
		saved_err_log[i].count = err_log[i].count;

	MMC_SD_SEC_SAVE_STATUS_ERR(ge_cnt);
	MMC_SD_SEC_SAVE_STATUS_ERR(cc_cnt);
	MMC_SD_SEC_SAVE_STATUS_ERR(ecc_cnt);
	MMC_SD_SEC_SAVE_STATUS_ERR(wp_cnt);
	MMC_SD_SEC_SAVE_STATUS_ERR(oor_cnt);
	MMC_SD_SEC_SAVE_STATUS_ERR(noti_cnt);
}

static ssize_t sd_sec_data_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct mmc_host *host = dev_get_drvdata(dev);
	struct mmc_card *card = host->card;
	struct mmc_sec_status_err_info status_err = {0, };
	u64 crc_cnt = 0;
	u64 tmo_cnt = 0;

	if (card)
		sd_sec_get_curr_err_info(&crc_cnt, &tmo_cnt, &status_err);

	return sysfs_emit(buf,
		"\"GE\":\"%d\",\"CC\":\"%d\",\"ECC\":\"%d\",\"WP\":\"%d\"," \
		"\"OOR\":\"%d\",\"CRC\":\"%lld\",\"TMO\":\"%lld\"\n",
		status_err.ge_cnt,
		status_err.cc_cnt,
		status_err.ecc_cnt,
		status_err.wp_cnt,
		status_err.oor_cnt,
		crc_cnt, tmo_cnt);
}

static ssize_t sd_sec_data_store(struct device *dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct mmc_host *host = dev_get_drvdata(dev);
	struct mmc_card *card = host->card;

	if (!card)
		return -ENODEV;

	if ((buf[0] != 'C' && buf[0] != 'c') || (count != 1))
		return -EINVAL;

	sd_sec_save_err_info();

	return count;
}

static DEVICE_ATTR(status, 0444, sd_sec_status_show, NULL);
static DEVICE_ATTR(max_mode, 0444, sd_sec_maxmode_show, NULL);
static DEVICE_ATTR(current_mode, 0444, sd_sec_curmode_show, NULL);
static DEVICE_ATTR(cd_cnt, 0444, sd_sec_detect_cnt_show, NULL);
static DEVICE_ATTR(err_count, 0444, sd_sec_error_count_show, NULL);
static DEVICE_ATTR(sdcard_summary, 0444, sd_sec_summary_show, NULL);

static DEVICE_ATTR(data, 0444, sd_sec_cid_show, NULL);
static DEVICE_ATTR(sd_count, 0444, sd_sec_count_show, NULL);
static DEVICE_ATTR(fc, 0444, sd_sec_health_show, NULL);
static DEVICE_ATTR(reason, 0444, sd_sec_reason_show, NULL);

static DEVICE_ATTR(sd_data, 0664, sd_sec_data_show, sd_sec_data_store);

static struct attribute *sdcard_attributes[] = {
	&dev_attr_status.attr,
	&dev_attr_max_mode.attr,
	&dev_attr_current_mode.attr,
	&dev_attr_cd_cnt.attr,
	&dev_attr_err_count.attr,
	&dev_attr_sdcard_summary.attr,
	NULL,
};

static struct attribute_group sdcard_attr_group = {
	.attrs = sdcard_attributes,
};

static struct attribute *sdinfo_attributes[] = {
	&dev_attr_data.attr,
	&dev_attr_sd_count.attr,
	&dev_attr_fc.attr,
	&dev_attr_reason.attr,
	NULL,
};

static struct attribute_group sdinfo_attr_group = {
	.attrs = sdinfo_attributes,
};

static struct attribute *sddata_attributes[] = {
	&dev_attr_sd_data.attr,
	NULL,
};

static struct attribute_group sddata_attr_group = {
	.attrs = sddata_attributes,
};

static void mmc_sec_create_sysfs(struct mmc_host *mmc, struct device **dev,
		const struct attribute_group *dev_attr_group, const char *dev_name)
{
	*dev = sec_device_create(mmc, dev_name);

	if (IS_ERR(*dev)) {
		mmc_sec_pr(err, "Failed to create device for %s\n", dev_name);
		return;
	}

	if (sysfs_create_group(&(*dev)->kobj, dev_attr_group))
			mmc_sec_pr(err, "Failed to create %s sysfs group\n", dev_name);
}

static void mmc_sec_sd_init_sysfs(struct mmc_host *mmc)
{
	if (IS_ERR_OR_NULL(sec_sdcard_cmd_dev))
		mmc_sec_create_sysfs(mmc, &sec_sdcard_cmd_dev,
			&sdcard_attr_group, "sdcard");

	if (IS_ERR_OR_NULL(sec_sdinfo_cmd_dev))
		mmc_sec_create_sysfs(mmc, &sec_sdinfo_cmd_dev,
			&sdinfo_attr_group, "sdinfo");

	if (IS_ERR_OR_NULL(sec_sddata_cmd_dev))
		mmc_sec_create_sysfs(mmc, &sec_sddata_cmd_dev,
			&sddata_attr_group, "sddata");
}

void mmc_sec_init_sysfs(struct mmc_host *mmc)
{
	mmc_sec_sd_init_sysfs(mmc);
}

void mmc_sec_remove_sysfs(struct mmc_host *host)
{
	if (!IS_ERR_OR_NULL(sec_sdcard_cmd_dev))
		sysfs_remove_group(&sec_sdcard_cmd_dev->kobj, &sdcard_attr_group);

	if (!IS_ERR_OR_NULL(sec_sdinfo_cmd_dev))
		sysfs_remove_group(&sec_sdinfo_cmd_dev->kobj, &sdinfo_attr_group);

	if (!IS_ERR_OR_NULL(sec_sddata_cmd_dev))
		sysfs_remove_group(&sec_sddata_cmd_dev->kobj, &sddata_attr_group);
}

MODULE_LICENSE("GPL v2");
MODULE_AUTHOR("Storage Driver <storage.sec@samsung.com>");
MODULE_DESCRIPTION("Samsung specific MMC/SD feature");
MODULE_VERSION("1.0");
