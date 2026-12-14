// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2026 MediaTek Inc.
 * Authors:
 *	Peter Wang <peter.wang@mediatek.com>
 */

#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/sysfs.h>
#include <ufs/ufshcd.h>
#include "ufs-mediatek.h"
#include "ufs-mediatek-eyemon.h"
#include "ufs-mediatek-mimic.h"
#include "ufs-mediatek-priv.h"


#define MPHY_RX_LANE0_INDEX 4
#define MPHY_RX_LANE1_INDEX 5
#define EYEMON_SET 0
#define EYEMON_GET 1
#define DEVICE_EYE 0
#define HOST_EYE   1
#define PAM4_EYE_NUM 3

#define PA_SCRAMBLING		0x1585

#define EYEMON_PRINTF(evt, fmt, args...)  seq_printf(evt, fmt, ##args)
#define EYEMON_MIN3(a, b, c) ((a) < (b) ? \
	((a) < (c) ? (a) : (c)) : ((b) < (c) ? (b) : (c)))

#define FOR_EOM_VOLTAGE_LOOP for (voltage = eom->voltage_start;\
	voltage >= eom->voltage_end; voltage -= eom->voltage_step)
#define FOR_EOM_TIMING_LOOP for (timing = eom->timing_start;\
	timing <= eom->timing_end; timing += eom->timing_step)

static DEFINE_SEMAPHORE(eyemon_sem, 1);

struct eyemon_cmd {
	int get_set; /* 1: dme_(peer_)get, 0: dme_(peer_)set */
	u32 attr;
	u32 value;
};

struct ufs_eyemon_info {
	struct ufs_hba *hba;
	u8 eyemon_cap;
	u8 scan_lane;
	u8 lane_index;
	u8 eye_role;
	u8 target_test_count;
	u32 eye_count;
	u32 eye_data_cnt;
	u8 eye_num;
	u8 eye_pos;
	int max_timing_step;
	int max_voltage_step;
	int timing_step;
	int voltage_step;
	int max_timing_offset;
	int max_voltage_offset;
	int ui_per_step;
	int mv_per_step;
	int timing_start;
	int timing_end;
	int voltage_start;
	int voltage_end;
	u8 *eye_data;
};

enum eyemon_position {
	EYEMON_MID,
	EYEMON_LOW,
	EYEMON_UP,
	EYEMON_COUNT
};

enum eyemon_cmd_type {
	EYEMON_ENABLE,
	TIMING_SET,
	VOLTAGE_SET,
	EYEMON_START,
	ERR_CNT_GET,
	EYEMON_DISABLE,
	TARGET_TEST_COUNT,
	TESTED_COUNT,
	EYEMON_CAPABILITY,
	MAX_TIMING_STEPS_CAPABILITY,
	MAX_TIMING_OFFSET_CAPABILITY,
	MAX_VOLTAGE_STEPS_CAPABILITY,
	MAX_VOLTAGE_OFFSET_CAPABILITY,
	EYEMON_EN_CHECK,
};

struct eyemon_cmd eyemon_cmd_para[]= {
	{EYEMON_SET, RX_EYEMON_ENABLE, 0},
	{EYEMON_SET, RX_EYEMON_TIMING_STEPS, 0},
	{EYEMON_SET, RX_EYEMON_VOLTAGE_STEPS, 0},
	{EYEMON_GET, RX_EYEMON_START, 0},
	{EYEMON_GET, RX_EYEMON_ERROR_COUNT, 0},
	{EYEMON_SET, RX_EYEMON_ENABLE, 0},
	{EYEMON_SET, RX_EYEMON_TARGET_TEST_COUNT, 0},
	{EYEMON_GET, RX_EYEMON_TESTED_COUNT, 0},
	{EYEMON_GET, RX_EYEMON_CAP, 0},
	{EYEMON_GET, RX_EYEMON_TIMING_MAX_STEPS_CAP, 0},
	{EYEMON_GET, RX_EYEMON_TIMING_MAX_OFFSET_CAP, 0},
	{EYEMON_GET, RX_EYEMON_VOLTAGE_MAX_STEPS_CAP, 0},
	{EYEMON_GET, RX_EYEMON_VOLTAGE_MAX_OFFSET_CAP, 0},
	{EYEMON_GET, RX_EYEMON_ENABLE, 0},
};

enum rx_eyemon_capability {
	EOM_SUPPORT                     = BIT(0),
	OFFLINE_SUPPORT                 = BIT(1),
	PAM4_EYE_SUPPORT                = BIT(2),
	EXTENDED_ERROR_COUNT_SUPPORT    = BIT(3),
	EXTENDED_VOLTAGE_SUPPORT        = BIT(4)
};

enum rx_eyemon_enable {
	EYE_MASK_M                      = BIT(0),
	EYE_MASK_L                      = BIT(1),
	EYE_MASK_U                      = BIT(2),
	RX_EYEMON_DISABLE_ON_STOP       = BIT(3),
	RX_EYEMON_OFFLINE               = BIT(4),
	RX_EYEMON_EXTENDED_ECOUNT       = BIT(5),
	RX_EYEMON_EXTENDED_VRANGE       = BIT(6)
};

static int eyemon_cmd_parameter_setting(struct eyemon_cmd *cmd,
	int cmd_type, int write_val)
{
	int err = 0;

	if ((cmd_type < EYEMON_ENABLE) || (cmd_type > EYEMON_EN_CHECK))
		return -1;

	cmd->get_set = eyemon_cmd_para[cmd_type].get_set;
	cmd->attr = eyemon_cmd_para[cmd_type].attr;
	cmd->value = eyemon_cmd_para[cmd_type].value | write_val;

	return err;
}

static int eyemon_dev_command(struct ufs_hba *hba, struct eyemon_cmd *cmd,
	int write_val, int lane_index, int cmd_type)
{
	int err = 0;

	err = eyemon_cmd_parameter_setting(cmd, cmd_type, write_val);

	if (cmd->get_set == EYEMON_SET) {
		err = ufshcd_dme_peer_set(hba,
			UIC_ARG_MIB_SEL(cmd->attr, lane_index), cmd->value);
	}  else if (cmd->get_set == EYEMON_GET) {
		err = ufshcd_dme_peer_get(hba,
			UIC_ARG_MIB_SEL(cmd->attr, lane_index), &cmd->value);
	}

	return err;
}

static int eyemon_host_command(struct ufs_hba *hba, struct eyemon_cmd *cmd,
	int write_val, int lane_index, int cmd_type)
{
	int err = 0;

	err = eyemon_cmd_parameter_setting(cmd, cmd_type, write_val);

	if (cmd->get_set == EYEMON_SET) {
		err = ufshcd_dme_set(hba,
			UIC_ARG_MIB_SEL(cmd->attr, lane_index), cmd->value);
	}  else if (cmd->get_set == EYEMON_GET) {
		err = ufshcd_dme_get(hba,
			UIC_ARG_MIB_SEL(cmd->attr, lane_index), &cmd->value);
	}

	return err;
}

static int eyemon_command(struct ufs_eyemon_info *eom,
	struct eyemon_cmd *cmd, int write_val, int cmd_type)
{
	struct ufs_hba *hba = eom->hba;
	int err = 0;

	if (eom->eye_role == DEVICE_EYE)
		err = eyemon_dev_command(eom->hba, cmd, write_val,
			eom->lane_index, cmd_type);
	else
		err = eyemon_host_command(eom->hba, cmd, write_val,
			eom->lane_index, cmd_type);

	if (err) {
		dev_err(hba->dev, "%s: fail cmd_type=%d, ret=%d!\n",
			__func__, cmd_type, err);
	}

	return err;
}

static int eyemon_scan_prepare(struct seq_file *m, struct ufs_eyemon_info *eom)
{
	struct ufs_hba *hba = eom->hba;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct eyemon_cmd cmd;
	int err = 0;

	eom->target_test_count = 0x3F;

	err = eyemon_command(eom, &cmd, 0, MAX_TIMING_STEPS_CAPABILITY);
	if (err) {
		EYEMON_PRINTF(m, "Failed get max_timing_step! ret=%d!\n",
			err);
		return -1;
	}
	eom->max_timing_step = cmd.value;

	err = eyemon_command(eom, &cmd, 0, MAX_VOLTAGE_STEPS_CAPABILITY);
	if (err) {
		EYEMON_PRINTF(m, "Failed get max_voltage_step! ret=%d!\n",
			err);
		return -1;
	}
	eom->max_voltage_step = cmd.value;

	if (eom->eye_role == HOST_EYE) {
		/* Host step need fine tune for gear 5 */
		if (host->max_gear == UFS_HS_G5)
			eom->max_timing_step = 32;
	}

	if (eom->max_timing_step >= 63)
		eom->timing_step = 4;
	else if (eom->max_timing_step >= 31)
		eom->timing_step = 2;
	else
		eom->timing_step = 1;

	if (eom->max_voltage_step >= 63)
		eom->voltage_step = 4;
	else if (eom->max_voltage_step >= 31)
		eom->voltage_step = 2;
	else
		eom->voltage_step = 1;

	eom->eye_count = ((eom->max_timing_step * 2 / eom->timing_step) + 1) *
		((eom->max_voltage_step * 2 / eom->voltage_step) + 1) *
		eom->eye_num;

	EYEMON_PRINTF(m, "[UFS] %s eyemon lane %d result ===================\n",
		(eom->eye_role == HOST_EYE ? "HOST" : "DEVICE"),
		eom->scan_lane);

	/* get max timing and voltage */
	err = eyemon_command(eom, &cmd, 0, MAX_TIMING_OFFSET_CAPABILITY);
	if (err)
		return err;
	eom->max_timing_offset = cmd.value;

	err = eyemon_command(eom, &cmd, 0, MAX_VOLTAGE_OFFSET_CAPABILITY);
	if (err)
		return err;
	eom->max_voltage_offset = cmd.value;

	eom->ui_per_step = eom->max_timing_offset * 100 / eom->max_timing_step;
	eom->mv_per_step = eom->max_voltage_offset * 10 * 100 /
		eom->max_voltage_step;

	/* Mediatek host EOM mv_per_step always = 6mV */
	if ((host->ip_ver >= IP_VER_MT6991_A0) && (eom->eye_role == HOST_EYE))
		eom->mv_per_step = 600;

	EYEMON_PRINTF(m, "[UFS] max timing steps: %d\n",
		eom->max_timing_step);
	EYEMON_PRINTF(m, "[UFS] max voltage steps: %d\n",
		eom->max_voltage_step);
	EYEMON_PRINTF(m, "[UFS] max timing offset: 0.%02d UI\n",
		eom->max_timing_offset);
	EYEMON_PRINTF(m, "[UFS] max voltage offset: %d mV\n",
		eom->max_voltage_offset * 10);
	EYEMON_PRINTF(m, "[UFS] timing per step: 0.%04d UI\n",
		eom->ui_per_step);
	EYEMON_PRINTF(m, "[UFS] voltage per step: %d.%02d mV\n",
		eom->mv_per_step / 100, eom->mv_per_step % 100);

	eom->voltage_start = eom->max_voltage_step * 2;
	eom->voltage_end = 0;
	eom->timing_start = 0;
	eom->timing_end = eom->max_timing_step * 2;

	EYEMON_PRINTF(m, "[UFS] voltage_start: %d, voltage_end: %d, voltage_step: %d\n",
		eom->voltage_start, eom->voltage_end, eom->voltage_step);

	EYEMON_PRINTF(m, "[UFS] timing_start: %d, timing_end: %d, timing_step: %d\n",
		eom->timing_start, eom->timing_end, eom->timing_step);

	return 0;
}

#define EYEMON_START_TIMEOUT_MS  1000  /* 1 second timeout */
static void eyemon_scan_one(struct ufs_eyemon_info *eom, int timing, int voltage)
{
	struct ufs_hba *hba = eom->hba;
	struct eyemon_cmd cmd;
	bool flag_res = true;
	int timing_offset, voltage_offset;
	u32 enable_val;
	u32 err_cnt;
	int err;
	unsigned long timeout;
	int retry = 3;

	timing_offset = timing - eom->max_timing_step;
	if (timing - eom->max_timing_step < 0)
		timing_offset = (eom->max_timing_step - timing) | (1 << 6);

	voltage_offset = voltage - eom->max_voltage_step;
	if (voltage - eom->max_voltage_step < 0)
		voltage_offset = (eom->max_voltage_step - voltage) | (1 << 6);

	/* set timing step */
	err = eyemon_command(eom, &cmd, timing_offset, TIMING_SET);
	if (err)
		goto fail_exit;

	/* set voltage step */
	err = eyemon_command(eom, &cmd, voltage_offset, VOLTAGE_SET);
	if (err)
		goto fail_exit;

	/* set target test count */
	err = eyemon_command(eom, &cmd, eom->target_test_count,
		TARGET_TEST_COUNT);
	if (err)
		goto fail_exit;

	/* eyemon enable */
	if (eom->eye_num == 1) {
		enable_val = 1;
	} else {
		enable_val = BIT(eom->eye_pos) | RX_EYEMON_DISABLE_ON_STOP;
		if (eom->eyemon_cap & OFFLINE_SUPPORT)
			enable_val |= RX_EYEMON_OFFLINE;
	}
	err = eyemon_command(eom, &cmd, enable_val, EYEMON_ENABLE);
	if (err)
		goto fail_exit;

	/* power mode change to highest mode */
	ufs_mtk_dynamic_clock_scaling(hba, CLK_FORCE_SCALE_UP);

	/* start to calculate error count until EYEMON_START bit = 0 */
	while (retry > 0) {
		/* read flag to assure sending FLR on traffic */
		err = ufshcd_query_flag(hba, UPIU_QUERY_OPCODE_READ_FLAG,
				QUERY_FLAG_IDN_FDEVICEINIT, 0, &flag_res);
		if (err)
			goto fail_exit;

		timeout = jiffies + msecs_to_jiffies(EYEMON_START_TIMEOUT_MS);

		while (true) {
			err = eyemon_command(eom, &cmd, 0, EYEMON_START);
			if (err)
				goto fail_exit;

			if (!cmd.value)
				break;

			if (time_after(jiffies, timeout)) {
				retry--;
				if (retry <= 0) {
					dev_warn(hba->dev,
						"%s: EYEMON_START timeout, (t, v) = (%d, %d)\n",
						__func__,
						timing_offset, voltage_offset);
					err = -ETIMEDOUT;
					goto fail_exit;
				}
				dev_warn(hba->dev,
					"%s: EYEMON_START timeout, retry remaining = %d, (t, v) = (%d, %d)\n",
					__func__, retry,
					timing_offset, voltage_offset);
				break; /* break inner loop to re-send FLR */
			}
		}

		if (!cmd.value)
			break; /* success, exit outer loop */
	}

	/* get err cnt */
	err = eyemon_command(eom, &cmd, 0, ERR_CNT_GET);
	if (err)
		goto fail_exit;

	err_cnt = cmd.value;

	/* eyemon disable */
	if (eom->eye_num == 1) {
		err = eyemon_command(eom, &cmd, 0, EYEMON_DISABLE);
		if (err)
			goto fail_exit;
	}

	/* change to lower power mode to trigger configuration update */
	if ((eom->eye_num == 1) || (!(eom->eyemon_cap & OFFLINE_SUPPORT)))
		ufs_mtk_dynamic_clock_scaling(hba, CLK_FORCE_SCALE_G1);

fail_exit:
	if (err) {
		err_cnt = eom->target_test_count;
		dev_err(hba->dev, "%s: Fail point skip! (t, v) = (%d, %d)\n",
			__func__, timing_offset, voltage_offset);
		flush_work(&hba->eh_work);
	}

	/* calculate average error count and tested count */
	eom->eye_data[eom->eye_data_cnt] = err_cnt;
	eom->eye_data_cnt++;
}

static void eyemon_scan_grid(struct ufs_eyemon_info *eom)
{
	struct ufs_hba *hba = eom->hba;
	int timing, voltage;

	/*
	 * Adjust power mode to ensure configuration update for EOM (Eye
	 * Opening Monitor). If offline not support, force clock scaling
	 * to Gear 1 to trigger the update.
	 */
	if ((eom->eye_num == 1) || (!(eom->eyemon_cap & OFFLINE_SUPPORT)))
		ufs_mtk_dynamic_clock_scaling(hba, CLK_FORCE_SCALE_G1);

	/*
	 * sweep offset from left to right (timing = [0:2 * max_timing_step]),
	 * top to down (voltage = [2 * max_voltage_step:0])
	 * ex: max_voltage_step = max_timing_step = 64
	 *
	 *                             - - > (timing from 0 to 128)
	 *                             0 4 ......124 128
	 *                             - - - - - - - - -
	 *                        128 |x x x x x x x x x|
	 *                 |      124 |x x x x x x x x x|
	 *                 |      ... |x x x o o o x x x|
	 *                 |      ... |x o o o o o o o x|
	 *                 v      ... |x x x o o o x x x|
	 * (voltage from 128 to 0)  4 |x x x x x x x x x|
	 *                          0 |x x x x x x x x x|
	 *                             - - - - - - - - -
	 */

	/* sweep offset from top left to bottom right of the eye */
	FOR_EOM_VOLTAGE_LOOP {
		FOR_EOM_TIMING_LOOP {
			eyemon_scan_one(eom, timing, voltage);
		}
	}

	ufs_mtk_dynamic_clock_scaling(hba, CLK_SCALE_FREE_RUN);
}

/*
 * Get the eye data index by timing & voltage, and prevent index out of bounds
 */
static int eyemon_get_eye_index(struct ufs_eyemon_info *eom,
	int timing, int voltage, int *index)
{
	struct ufs_hba *hba = eom->hba;
	int total_timing_offset, total_voltage_offset, total_offset_per_eye;
	int err = 0;

	if (timing < min(eom->timing_start, eom->timing_end) ||
		timing > max(eom->timing_start, eom->timing_end) ||
		voltage < min(eom->voltage_start, eom->voltage_end) ||
		voltage > max(eom->voltage_start, eom->voltage_end)) {
		dev_err(hba->dev, "Eye data index out of bound\n");
		return -1;
	}

	total_timing_offset = (max(eom->timing_start, eom->timing_end) -
		min(eom->timing_start, eom->timing_end)) /
		eom->timing_step + 1;

	total_voltage_offset = (max(eom->voltage_start, eom->voltage_end) -
		min(eom->voltage_start, eom->voltage_end)) /
		eom->voltage_step + 1;

	total_offset_per_eye = total_voltage_offset * total_timing_offset;

	*index = eom->eye_pos * total_offset_per_eye +
		(max(eom->voltage_start, eom->voltage_end) - voltage) /
		eom->voltage_step * total_timing_offset + timing /
		eom->timing_step;

	if (*index >= eom->eye_data_cnt || *index < 0) {
		dev_err(hba->dev, "Eye data index out of bound\n");
		return -1;
	}

	return err;
}

static int eyemon_scan_find_max(struct seq_file *m, struct ufs_eyemon_info *eom)
{
	int timing, voltage;
	int tmp_w = 0;
	int max_w = 0;
	int max_w_idx = 0;
	int tmp_h = 0;
	int max_h = 0;
	int max_h_idx = 0;
	int err = 0;
	int i = 0;
	int val = 0;
	int tmp_ui, tmp_mv;

	FOR_EOM_VOLTAGE_LOOP {
		FOR_EOM_TIMING_LOOP {
			err = eyemon_get_eye_index(eom, timing, voltage, &i);
			if (err)
				return err;

			val = eom->eye_data[i];
			if (val == 0) {
				tmp_w++;
				if (tmp_w > max_w) {
					max_w = tmp_w;
					max_w_idx = voltage;
				}
			} else {
				tmp_w = 0;
			}
		}
		tmp_w = 0;
	}

	tmp_ui = max_w * eom->timing_step * eom->ui_per_step;
	EYEMON_PRINTF(m, "[UFS] max width:0.%02d UI (voltage index = %d, max_w = %d)\n",
		tmp_ui, max_w_idx - eom->max_voltage_step, max_w);

	FOR_EOM_TIMING_LOOP {
		FOR_EOM_VOLTAGE_LOOP {
			err = eyemon_get_eye_index(eom, timing, voltage, &i);
			if (err)
				return err;

			val = eom->eye_data[i];
			if (val == 0) {
				tmp_h++;
				if (tmp_h > max_h) {
					max_h = tmp_h;
					max_h_idx = timing;
				}
			} else {
				tmp_h = 0;
			}
		}
		tmp_h = 0;
	}

	tmp_mv = max_h * eom->voltage_step * eom->mv_per_step;
	EYEMON_PRINTF(m, "[UFS] eye height:%d.%02d mV (timing index = %d, max_h = %d)\n",
		tmp_mv / 100, tmp_mv % 100,
		max_h_idx - eom->max_timing_step, max_h);

	return 0;
}

static int eyemon_scan_draw(struct seq_file *m,
	struct ufs_eyemon_info *eom, bool overlap)
{
	int timing, voltage;
	int err = 0;
	char eye_row[1000] = "";
	char eye_tmp[4] = "";
	char row_label[16] = "";
	int i = 0, j = 0, k = 0;
	u32 data;

	/* print eye monitor result on terminal */
	FOR_EOM_VOLTAGE_LOOP {
		memset(eye_row, 0, sizeof(eye_row));
		if (snprintf(row_label, sizeof(row_label), "[%+03d]: ",
			voltage - eom->max_voltage_step) < 0)
			return -1;

		strcat(eye_row, row_label);

		FOR_EOM_TIMING_LOOP {
			if (overlap) {
				eom->eye_pos = EYEMON_MID;
				err = eyemon_get_eye_index(eom,
					timing, voltage, &i);
				if (err)
					return err;
				eom->eye_pos = EYEMON_LOW;
				err = eyemon_get_eye_index(eom,
					timing, voltage, &j);
				if (err)
					return err;
				eom->eye_pos = EYEMON_UP;
				err = eyemon_get_eye_index(eom,
					timing, voltage, &k);
				if (err)
					return err;

				data = EYEMON_MIN3(eom->eye_data[i],
					eom->eye_data[j], eom->eye_data[k]);
			} else {
				err = eyemon_get_eye_index(eom,
					timing, voltage, &i);
				if (err)
					return err;
				data = eom->eye_data[i];
			}

			if (snprintf(eye_tmp, sizeof(eye_tmp), "%02x ",
				data) < 0)
				return -1;

			strcat(eye_row, eye_tmp);
		}
		strcat(eye_row, "\n");

		EYEMON_PRINTF(m, "%s", eye_row);
	}

	EYEMON_PRINTF(m, "\n");

	return 0;
}

static int eyemon_scan(struct seq_file *m, struct ufs_eyemon_info *eom)
{
	static const char *const eye_name[] = {
		"EYE_Mid",
		"EYE_Low",
		"EYE_Up"
	};
	int err;
	u32 eye;

	err = eyemon_scan_prepare(m, eom);
	if (err)
		return err;

	eom->eye_data = kcalloc(eom->eye_count, sizeof(u32), GFP_KERNEL);
	if (eom->eye_data == NULL)
		return -1;

	for (eye = 0; eye < eom->eye_num; eye++) {
		if (eom->eye_num == PAM4_EYE_NUM)
			EYEMON_PRINTF(m, "[UFS] eye: %s\n", eye_name[eye]);
		eom->eye_pos = eye;

		eyemon_scan_grid(eom);

		/* find max width & height */
		err = eyemon_scan_find_max(m, eom);
		if (err)
			goto exit_free_eye_data;

		err = eyemon_scan_draw(m, eom, false);
	}

	if (eom->eye_num == PAM4_EYE_NUM) {
		EYEMON_PRINTF(m, "[UFS] PAM4 eye overlap\n");
		err = eyemon_scan_draw(m, eom, true);
	}

exit_free_eye_data:
	kfree(eom->eye_data);

	return err;
}

static void eyemon_scan_show(struct ufs_hba *hba, struct seq_file *m,
	int eye_role, int lane)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);
	struct ufs_eyemon_info eom = {0};
	struct eyemon_cmd cmd;
	int err;

	/* init set eom parameter */
	eom.hba = hba;
	eom.scan_lane = lane;
	eom.lane_index = MPHY_RX_LANE0_INDEX + lane;
	eom.eye_role = eye_role;

	/* hold resource for eom */
	pm_runtime_get_sync(&hba->ufs_device_wlun->sdev_gendev);
	ufshcd_hold(hba);
	down(&eyemon_sem);

	/* check eye monitor capability */
	err = eyemon_command(&eom, &cmd, 0, EYEMON_CAPABILITY);
	if (err)
		goto out;

	eom.eyemon_cap = cmd.value;
	EYEMON_PRINTF(m,
		"[UFS] %s eye monitor caps: 0x%x!\n",
		(eye_role == HOST_EYE) ? "Host" : "Device", eom.eyemon_cap);

	if (!(eom.eyemon_cap & EOM_SUPPORT) || ((eye_role == HOST_EYE) &&
		((host->ip_ver <= IP_VER_MT6899) ||
		 (host->ip_ver == IP_VER_MT6995_A0)))) {
		EYEMON_PRINTF(m,
			"[UFS] %s does not support eye monitor!\n",
			(eye_role == HOST_EYE) ? "Host" : "Device");
		goto out;
	}

	if (host->max_gear >= UFS_HS_G6 && (eom.eyemon_cap & PAM4_EYE_SUPPORT))
		eom.eye_num = PAM4_EYE_NUM;
	else
		eom.eye_num = 1;

	if (eom.eye_num == 1)
		blk_mq_quiesce_tagset(&hba->host->tag_set);

	/*
	 * Disable auto-hibern8 for eye monitor scan.
	 * Prevent traffic+FLR enter auto-hibern8 if test count increase.
	 */
	err = ufs_mtk_auto_hibern8_disable(hba);
	if (err) {
		dev_err(hba->dev, "%s: disable AH8 failed (%d)",
			__func__, err);
		goto out_unquiesce;
	}

	/* Enable scramble, else eye diagram may bigger than reality */
	err = ufshcd_dme_set(hba, UIC_ARG_MIB(PA_SCRAMBLING), 1);
	if (err) {
		dev_err(hba->dev, "%s: Enable scramble failed (%d)",
			__func__, err);
		goto out_ah8;
	}

	err = eyemon_scan(m, &eom);
	if (err)
		EYEMON_PRINTF(m, "Failed eye monitor scan! ret=%d!\n",
			err);

	/* Disable scramble */
	err = ufshcd_dme_set(hba, UIC_ARG_MIB(PA_SCRAMBLING), 0);
	if (err) {
		dev_err(hba->dev, "%s: Disable scramble failed (%d)",
			__func__, err);
		goto out_ah8;
	}

	/* Change power mode to trigger scramble update */
	ufs_mtk_dynamic_clock_scaling(hba, CLK_FORCE_SCALE_G1);
	ufs_mtk_dynamic_clock_scaling(hba, CLK_SCALE_FREE_RUN);

out_ah8:
	/* Enable auto-hibern8 */
	ufshcd_writel(hba, hba->ahit, REG_AUTO_HIBERNATE_IDLE_TIMER);

out_unquiesce:
	if (eom.eye_num == 1)
		blk_mq_unquiesce_tagset(&hba->host->tag_set);

out:
	/* release resource for eom */
	up(&eyemon_sem);
	ufshcd_release(hba);
	pm_runtime_put(&hba->ufs_device_wlun->sdev_gendev);
}

static int device_eye_proc_show(struct seq_file *m, void *v)
{
	struct ufs_hba *hba = m->private;

	eyemon_scan_show(hba, m, DEVICE_EYE, 0);
	eyemon_scan_show(hba, m, DEVICE_EYE, 1);

	return 0;
}

static int device_eye_proc_open(struct inode *inode, struct file *file)
{
	return single_open(file, device_eye_proc_show, inode->i_private);
}

static const struct proc_ops device_eye_proc_fops = {
	.proc_open = device_eye_proc_open,
	.proc_read = seq_read,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
};

static int host_eye_proc_show(struct seq_file *m, void *v)
{
	struct ufs_hba *hba = m->private;

	eyemon_scan_show(hba, m, HOST_EYE, 0);
	eyemon_scan_show(hba, m, HOST_EYE, 1);

	return 0;
}

static int host_eye_proc_open(struct inode *inode, struct file *file)
{
	return single_open(file, host_eye_proc_show, inode->i_private);
}

static const struct proc_ops host_eye_proc_fops = {
	.proc_open = host_eye_proc_open,
	.proc_read = seq_read,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
};

#ifndef USER_BUILD_KERNEL
#define PROC_PERM		0660
#else
#define PROC_PERM		0440
#endif
void ufs_mtk_eyemon_init_procfs(struct ufs_hba *hba)
{
	struct proc_dir_entry *prEntry = NULL;
	kuid_t uid;
	kgid_t gid;
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	uid = make_kuid(&init_user_ns, 0);
	gid = make_kgid(&init_user_ns, 1001);

	/* Create "eyemon" node */
	if (host->host_id == 0) {
		prEntry = proc_create_data("device_eye", PROC_PERM, NULL,
			      &device_eye_proc_fops, hba);
		prEntry = proc_create_data("host_eye", PROC_PERM, NULL,
			      &host_eye_proc_fops, hba);
	} else if (host->host_id == 1) {
		prEntry = proc_create_data("device_eye1", PROC_PERM, NULL,
			      &device_eye_proc_fops, hba);
		prEntry = proc_create_data("host_eye1", PROC_PERM, NULL,
			      &host_eye_proc_fops, hba);
	}

	if (prEntry)
		proc_set_user(prEntry, uid, gid);
	else
		pr_info("%s: failed to create procfs eyemon", __func__);
}
EXPORT_SYMBOL_GPL(ufs_mtk_eyemon_init_procfs);

