// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2023 MediaTek Inc.
 */

#include <asm/compiler.h>
#include <linux/arm-smccc.h>
#include <linux/arm_ffa.h>
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/err.h>
#include <linux/jiffies.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/pm_qos.h>
#include <linux/sched/clock.h>
#include <linux/slab.h>
#include <linux/soc/mediatek/mtk_ise.h>
//#include <linux/soc/mediatek/mtk_hwrot.h>  reserved after new smc id
#include <linux/soc/mediatek/mtk_sip_svc.h>
#include <linux/stat.h>
#include <linux/string.h>
#include <linux/timer.h>
#include <linux/proc_fs.h>
#include <linux/interconnect.h>

#if IS_ENABLED(CONFIG_MTK_DVFSRC)
#include "dvfsrc-exp.h"
#endif

#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCMI)
#include <linux/scmi_protocol.h>
#include <tinysys-scmi.h>
#endif

#if IS_ENABLED(CONFIG_TRUSTONIC_TEE_SUPPORT)
#include "hwrot-dci.h"
#endif

#include <mtk_hwrot_lpm.h>

#ifdef pr_fmt
#undef pr_fmt
#endif
#define pr_fmt(fmt)			"[hwrot_lpm]" fmt

#define HWROT_LPM_FREERUN_TIMEOUT_MS		7000
#define HWROT_LPM_PWR_OFF_DEBOUNCE_MS		1000
#define HWROT_LPM_DEINIT_TIMEOUT_MS		10000

enum hwrot_scmi_cmd {
	SCMI_MBOX_CMD_NULL = 0x0,
	SCMI_MBOX_CMD_HWROT_PWR_ON = 0x1,
	SCMI_MBOX_CMD_HWROT_PWR_OFF = 0x2,
	SCMI_MBOX_CMD_HWROT_BOOT_DEINIT = 0x3,
};

enum hwrot_power_state {
	HWROT_NO_DEFINE = 0x0,
	HWROT_ACTIVE = 0x1,
	HWROT_STAND_BY = 0x3,
	HWROT_POWER_OFF = 0x4,
	HWROT_POWER_ON_WAIT_ACK = 0x5,
	HWROT_BOOT_FAILED = 0x6,
	HWROT_TERMINATE = 0x7,
	HWROT_DEINIT
};

// TBD : need new hwrot SMC ID
enum MTK_ISE_LPM_KERNEL_OP {
	MTK_ISE_LPM_KERNEL_OP_REQ_DRAM = 0,
	MTK_ISE_LPM_KERNEL_OP_REL_DRAM,
	MTK_ISE_LPM_KERNEL_OP_NUM
};

struct hwrot_scmi_data_t {
	uint32_t cmd;
};

struct hwrot_lpm_work_struct {
	struct work_struct work;
	unsigned int flags;
	unsigned int id;
};

enum hwrot_lpm_wq_cmd {
	HWROT_LPM_FREERUN,
	HWROT_PWR_OFF,
	HWROT_LPM_DEINIT
};

enum hwrot_pwr_ut_id_enum {
	HWROT_AWAKE_LOCK = 1,
	HWROT_AWAKE_UNLOCK,
	HWROT_LOWPOWER_UT
};

#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCMI)
static int hwrot_scmi_id;
static struct scmi_tinysys_info_st *_tinfo;
#endif

struct clk *hwrot_clk;
struct mutex mutex_hwrot_lpm;
static struct timer_list hwrot_lpm_timer;
static struct timer_list hwrot_lpm_pd_timer;
static struct timer_list hwrot_lpm_deinit_timer;
static struct hwrot_lpm_work_struct hwrot_lpm_work;
static struct workqueue_struct *hwrot_lpm_wq;
static struct wakeup_source *hwrot_wakelock;
static struct pm_qos_request hwrot_lpm_pm_qos_req;

static bool hwrot_lpm_pm_qos_en;
static uint32_t hwrot_awake_cnt;
static uint32_t hwrot_wakelock_en;
static uint32_t hwrot_lpm_freerun_en;
static uint32_t hwrot_lpm_fr_ms;
static uint32_t hwrot_lpm_deinit_bypass;
static uint32_t hwrot_req_pending_cnt;
static uint32_t hwrot_awake_user_list[HWROT_AWAKE_ID_NUM];
static uint64_t hwrot_boot_cnt;
static uint32_t hwrot_qos_en;
static uint32_t hwrot_vote_dram_en;
 /* DRAM qos */
static struct icc_path *hwrot_perf_path;
static int hwrot_perf_num;
static uint32_t hwrot_perf_vote_bw;

static uint32_t hwrot_power_on(void);
static void hwrot_power_off(void);
static void hwrot_deinit(void);
static bool hwrot_scmi_init(void);

static unsigned long hwrot_req_dram(void)
{
	struct arm_smccc_res res;

	arm_smccc_smc(MTK_SIP_KERNEL_ISE_CONTROL,
			HWROT_MODULE_LPM,
			MTK_ISE_LPM_KERNEL_OP_REQ_DRAM,
			0, 0, 0, 0, 0, &res);
	return res.a0;
}

static unsigned long hwrot_rel_dram(void)
{
	struct arm_smccc_res res;

	arm_smccc_smc(MTK_SIP_KERNEL_ISE_CONTROL,
			HWROT_MODULE_LPM,
			MTK_ISE_LPM_KERNEL_OP_REL_DRAM,
			0, 0, 0, 0, 0, &res);
	return res.a0;
}

static void inc_hwrot_awake_cnt(enum mtk_hwrot_awake_id_t mtk_hwrot_awake_id)
{
	hwrot_awake_user_list[mtk_hwrot_awake_id]++;
	hwrot_awake_cnt++;
}

static void dec_hwrot_awake_cnt(enum mtk_hwrot_awake_id_t mtk_hwrot_awake_id)
{
	hwrot_awake_user_list[mtk_hwrot_awake_id]--;
	hwrot_awake_cnt--;
}

enum mtk_hwrot_awake_ack_t mtk_hwrot_awake_lock(enum mtk_hwrot_awake_id_t mtk_hwrot_awake_id)
{
	uint64_t start_time, end_time;
	uint32_t ret = HWROT_SUCCESS;

	if (!hwrot_wakelock_en) {
		pr_notice("hwrot wakelock disable!!\n");
		return HWROT_ERR_WAKELOCK_DISABLE;
	}
	if (mtk_hwrot_awake_id >= HWROT_AWAKE_ID_NUM) {
		pr_notice("err id %d\n", mtk_hwrot_awake_id);
		return HWROT_ERR_UID;
	}

	mutex_lock(&mutex_hwrot_lpm);
	start_time = cpu_clock(0);
	inc_hwrot_awake_cnt(mtk_hwrot_awake_id);
	if (hwrot_awake_cnt == 1) {
		if (hwrot_req_pending_cnt == 1)
			hwrot_req_pending_cnt--;
		else {
			if (hwrot_power_on())
				ret = HWROT_AWAKE_FAILED;
		}
	}
	end_time = cpu_clock(0);
	mutex_unlock(&mutex_hwrot_lpm);

	pr_notice("%s cnt%d user%d start=%llu, end=%llu diff=%llu\n",
		__func__, hwrot_awake_cnt, mtk_hwrot_awake_id,
		start_time, end_time, end_time - start_time);

	return ret;
}
EXPORT_SYMBOL_GPL(mtk_hwrot_awake_lock);

enum mtk_hwrot_awake_ack_t mtk_hwrot_awake_unlock(enum mtk_hwrot_awake_id_t mtk_hwrot_awake_id)
{
	uint64_t start_time, end_time;

	if (!hwrot_wakelock_en) {
		pr_notice("hwrot wakelock disable!!\n");
		return HWROT_ERR_WAKELOCK_DISABLE;
	}
	if (mtk_hwrot_awake_id >= HWROT_AWAKE_ID_NUM) {
		pr_notice("err id %d\n", mtk_hwrot_awake_id);
		return HWROT_ERR_UID;
	}
	if (hwrot_awake_user_list[mtk_hwrot_awake_id] == 0) {
		pr_notice("unlock err id %d\n", mtk_hwrot_awake_id);
		return HWROT_ERR_UNLOCK_BEFORE_LOCK;
	}
	if (hwrot_awake_cnt == 0) {
		pr_notice("ref cnt err id %d\n", mtk_hwrot_awake_id);
		return HWROT_ERR_REF_CNT;
	}

	mutex_lock(&mutex_hwrot_lpm);
	start_time = cpu_clock(0);
	dec_hwrot_awake_cnt(mtk_hwrot_awake_id);
	if (hwrot_awake_cnt == 0) {
		hwrot_req_pending_cnt++;
		mod_timer(&hwrot_lpm_pd_timer,
			jiffies + msecs_to_jiffies(HWROT_LPM_PWR_OFF_DEBOUNCE_MS));
	}
	end_time = cpu_clock(0);
	mutex_unlock(&mutex_hwrot_lpm);

	pr_notice("%s cnt%d user%d start=%llu, end=%llu diff=%llu\n",
		__func__, hwrot_awake_cnt, mtk_hwrot_awake_id,
		start_time, end_time, end_time - start_time);

	return HWROT_SUCCESS;
}
EXPORT_SYMBOL_GPL(mtk_hwrot_awake_unlock);

static void hwrot_dram_vote(void)
{
	int ret;

	ret = icc_set_bw(hwrot_perf_path, 0, hwrot_perf_vote_bw);
	if (ret < 0)
		pr_notice("%s: set_bw %u ret %d\n", __func__, hwrot_perf_vote_bw, ret);
}

static void hwrot_dram_unvote(void)
{
	int ret;

	ret = icc_set_bw(hwrot_perf_path, 0, 0);
	if (ret < 0)
		pr_notice("%s: set_bw 0 ret %d\n", __func__, ret);
}

static uint32_t hwrot_power_on(void)
{
	uint32_t ret = 0;
#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCMI)
	int ack = 0;
	struct scmi_tinysys_status rvalue;
	struct hwrot_scmi_data_t hwrot_scmi_data;
	uint32_t retry = 0, retry_limit = 20;
#endif

	/* APMCU wakelock */
	__pm_stay_awake(hwrot_wakelock);

	hwrot_req_dram();
	if (hwrot_vote_dram_en)
		hwrot_dram_vote();

	if (hwrot_lpm_pm_qos_en)
		/* request qos, not to enter apidle to save latency */
		cpu_latency_qos_update_request(&hwrot_lpm_pm_qos_req, 1000);
	else
		pr_notice("hwrot_lpm skip qos\n");

#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCMI)
	hwrot_scmi_data.cmd = SCMI_MBOX_CMD_HWROT_PWR_ON;

	do {
		ack = scmi_tinysys_common_get(_tinfo->ph, hwrot_scmi_id,
				hwrot_scmi_data.cmd, &rvalue);
		pr_debug("scmi ack r1,r2,r3 = 0x%08x, 0x%08x, 0x%08x\n",
				rvalue.r1,
				rvalue.r2,
				rvalue.r3);
		if (ack)
			pr_notice("scmi cmd %d send fail, ack = %d\n",
					hwrot_scmi_data.cmd, ack);
		if (rvalue.r1 == (uint32_t)HWROT_ACTIVE) {
			ret = 0;
			pr_info("hwrot power on done, retry=%d, cnt%llu\n",
				retry, ++hwrot_boot_cnt);
			break;
		} else if (rvalue.r1 == (uint32_t)HWROT_TERMINATE) {
			ret = 1;
			pr_info("hwrot terminate skip power on, retry=%d\n", retry);
			break;
		} else if (retry >= retry_limit) {
			ret = 1;
			pr_notice("hwrot power on failed\n");
			break;
		}
		udelay(500);
	} while (++retry);
#endif
	if (hwrot_lpm_pm_qos_en)
		/* release qos */
		cpu_latency_qos_update_request(&hwrot_lpm_pm_qos_req, PM_QOS_DEFAULT_VALUE);
	else
		pr_notice("hwrot_lpm skip qos\n");

	return ret;
}

static void hwrot_power_off(void)
{
#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCMI)
	int ack;
	struct scmi_tinysys_status rvalue;
	struct hwrot_scmi_data_t hwrot_scmi_data;
	uint32_t retry = 0, retry_limit = 400;

	hwrot_scmi_data.cmd = SCMI_MBOX_CMD_HWROT_PWR_OFF;

	do {
		ack = scmi_tinysys_common_get(_tinfo->ph, hwrot_scmi_id,
				hwrot_scmi_data.cmd, &rvalue);
		pr_debug("scmi ack r1,r2,r3 = 0x%08x, 0x%08x, 0x%08x\n",
				rvalue.r1,
				rvalue.r2,
				rvalue.r3);
		if (ack)
			pr_notice("scmi cmd %d send fail, ack = %d\n",
					hwrot_scmi_data.cmd, ack);
		if (rvalue.r1 == (uint32_t)HWROT_POWER_OFF) {
			pr_info("hwrot power off done, retry=%d\n", retry);
			break;
		} else if (rvalue.r1 == (uint32_t)HWROT_TERMINATE) {
			pr_info("hwrot terminate done, retry=%d\n", retry);
			break;
		} else if (retry >= retry_limit) {
			/*
			 * If power control already abnormal,
			 * do not call hwrot_rel_dram() release HWRoT resource.
			 */
			pr_notice("hwrot power off failed\n");
			return;
		}
		udelay(1000);
	} while (++retry);
#endif

	if (hwrot_vote_dram_en)
		hwrot_dram_unvote();
	hwrot_rel_dram();

	/* reease APMCU wakelock */
	__pm_relax(hwrot_wakelock);
}

static void hwrot_deinit(void)
{
#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCMI)
	struct scmi_tinysys_status rvalue;
	struct hwrot_scmi_data_t hwrot_scmi_data;
	uint32_t ret = 0, retry = 0, retry_limit = 5;

	hwrot_scmi_data.cmd = SCMI_MBOX_CMD_HWROT_BOOT_DEINIT;
	do {
		ret = scmi_tinysys_common_get(_tinfo->ph, hwrot_scmi_id,
				hwrot_scmi_data.cmd, &rvalue);
		pr_debug("scmi ack r1,r2,r3 = 0x%08x, 0x%08x, 0x%08x\n",
				rvalue.r1,
				rvalue.r2,
				rvalue.r3);
		if (ret)
			pr_notice("scmi cmd %d send fail, ret = %d\n",
					hwrot_scmi_data.cmd, ret);
		if (rvalue.r1 == (uint32_t)HWROT_DEINIT) {
			pr_info("deinit done, retry=%d\n", retry);
			break;
		}
		if(retry >= retry_limit) {
			pr_notice("deinit failed\n");
			/*
			 * Backtrace only happened from hwrot_lpm_work_handle,
			 * issued from timer, statically in hwrot_lpm.c
			 * WARN_ON may be redundant here.
			 */
			//WARN_ON_ONCE(1);
			break;
		}
		udelay(1000);
	} while (++retry);
#endif
}

static void hwrot_lpm_schedule_work(struct hwrot_lpm_work_struct *hwrot_lpm_ws)
{
	queue_work(hwrot_lpm_wq, &hwrot_lpm_ws->work);
}

static void hwrot_lpm_send_wq(enum hwrot_lpm_wq_cmd cmd)
{
	hwrot_lpm_work.flags = (uint32_t) cmd;
	hwrot_lpm_schedule_work(&hwrot_lpm_work);
}

static void hwrot_lpm_timeout(struct timer_list *t)
{
	hwrot_lpm_send_wq(HWROT_LPM_FREERUN);
	timer_delete(&hwrot_lpm_timer);
}

static void hwrot_lpm_pwr_off_cb(struct timer_list *t)
{
	hwrot_lpm_send_wq(HWROT_PWR_OFF);
}

static void hwrot_lpm_deinit_cb(struct timer_list *t)
{
	hwrot_lpm_send_wq(HWROT_LPM_DEINIT);
}

static void hwrot_lpm_work_handle(struct work_struct *ws)
{
	struct hwrot_lpm_work_struct *hwrot_lpm_ws
		= container_of(ws, struct hwrot_lpm_work_struct, work);
	uint32_t hwrot_lpm_cmd = hwrot_lpm_ws->flags;
	uint32_t retry_limit = 5;	// 5ms
	int ret;

	do {
		if (hwrot_scmi_init())
			break;
		pr_notice("%s: scmi init fail, retry %d!\n", __func__, retry_limit);
		udelay(1000);
	} while (--retry_limit);

	if (!retry_limit) {
		pr_notice("%s: scmi init fail, skip cmd=%d!\n", __func__, hwrot_lpm_cmd);
		return;
	}

	pr_notice("%s cmd=%d\n", __func__, hwrot_lpm_cmd);
	switch (hwrot_lpm_cmd) {
	case HWROT_LPM_FREERUN:
		ret = mtk_hwrot_awake_unlock(HWROT_PM_INIT);
		if (ret != HWROT_SUCCESS) {
			pr_notice("%s err %d", __func__, ret);
			WARN_ON_ONCE(1);
		}
		break;
	case HWROT_PWR_OFF:
		mutex_lock(&mutex_hwrot_lpm);
		if (hwrot_req_pending_cnt > 0) {
			hwrot_req_pending_cnt--;
			hwrot_power_off();
		} else
			pr_notice("%s drop pwr off %d", __func__, hwrot_req_pending_cnt);
		mutex_unlock(&mutex_hwrot_lpm);
		break;
	case HWROT_LPM_DEINIT:
		hwrot_deinit();
		break;
	}
}

static bool hwrot_scmi_init(void)
{
#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCMI)
	unsigned int ret;

	if (_tinfo)
		return true;

	_tinfo = get_scmi_tinysys_info();
	if (!_tinfo || !_tinfo->sdev) {
		pr_notice("%s: get tinfo fail\n", __func__);
		return false;
	}

	ret = of_property_read_u32(_tinfo->sdev->dev.of_node, "scmi-hwrot",
			&hwrot_scmi_id);
	if (ret) {
		pr_notice("get scmi-hwrot fail, ret %d\n", ret);
		return false;
	}
	pr_info("#@# %s(%d) scmi-hwrot_id %d\n", __func__, __LINE__, hwrot_scmi_id);
#endif
	return true;
}

static ssize_t hwrot_lpm_dbg(struct file *file, const char __user *buffer,
			size_t count, loff_t *data)
{
	char *parm_str, *cmd_str, *pinput;
	char input[32] = {0};
	long param;
	uint32_t len;
	int err;

	len = (count < (sizeof(input) - 1)) ? count : (sizeof(input) - 1);
	if (copy_from_user(input, buffer, len)) {
		pr_notice("%s: copy from user failed\n", __func__);
		return -EFAULT;
	}

	input[len] = '\0';
	pinput = input;

	cmd_str = strsep(&pinput, " ");

	if (!cmd_str)
		return -EINVAL;

	parm_str = strsep(&pinput, " ");

	if (!parm_str)
		return -EINVAL;

	err = kstrtol(parm_str, 10, &param);

	if (err)
		return err;

#ifdef HWROT_LPM_MEASURE_VOTE_BW
	if (!strncmp(cmd_str, "hwrot_pwr_vote", sizeof("hwrot_pwr_vote"))) {
		pr_notice("%s: change ddr bw from %u to %ld\n", __func__, hwrot_perf_vote_bw, param);
		hwrot_perf_vote_bw = param;
		return count;
	}
#endif

	if (!strncmp(cmd_str, "hwrot_pwr", sizeof("hwrot_pwr"))) {
		if (param == HWROT_AWAKE_LOCK)
			mtk_hwrot_awake_lock(HWROT_PM_INIT);
		else if (param == HWROT_AWAKE_UNLOCK)
			mtk_hwrot_awake_unlock(HWROT_PM_INIT);
		else if (param == HWROT_LOWPOWER_UT) {
			mtk_hwrot_awake_lock(HWROT_PM_UT);
			mtk_hwrot_awake_unlock(HWROT_PM_UT);
		} else
			pr_notice("%s unknown pwr ut\n", __func__);
	} else {
		return -EINVAL;
	}

	return count;
}

static const struct proc_ops hwrot_lpm_dbg_fops = {
	.proc_write = hwrot_lpm_dbg,
};

static int hwrot_lpm_probe(struct platform_device *pdev)
{
	struct device_node *node = pdev->dev.of_node;
	int ret;

	if (!node) {
		dev_info(&pdev->dev, "of_node required\n");
		return -EINVAL;
	}

	hwrot_boot_cnt = 0;
	hwrot_wakelock_en = 0;
	if (!of_property_read_u32(pdev->dev.of_node, "hwrot-wakelock", &hwrot_wakelock_en))
		pr_notice("hwrot-wakelock %d\n", hwrot_wakelock_en);

	hwrot_lpm_freerun_en = 0;
	if (!of_property_read_u32(pdev->dev.of_node, "hwrot-lpm-freerun", &hwrot_lpm_freerun_en))
		pr_notice("hwrot_lpm_freerun_en %d\n", hwrot_lpm_freerun_en);

	hwrot_lpm_fr_ms = 0;
	if (!of_property_read_u32(pdev->dev.of_node, "hwrot-lpm-fr-ms", &hwrot_lpm_fr_ms))
		pr_notice("hwrot_lpm_fr_ms %d\n", hwrot_lpm_fr_ms);

	if (hwrot_lpm_fr_ms < HWROT_LPM_FREERUN_TIMEOUT_MS)
		hwrot_lpm_fr_ms = HWROT_LPM_FREERUN_TIMEOUT_MS;

	hwrot_lpm_deinit_bypass = 0;
	if (!of_property_read_u32(pdev->dev.of_node, "hwrot-lpm-deinit-bypass", &hwrot_lpm_deinit_bypass))
		pr_notice("hwrot_lpm_deinit_bypass %d\n", hwrot_lpm_deinit_bypass);

	hwrot_vote_dram_en = 0;
	if (!of_property_read_u32(pdev->dev.of_node, "hwrot-lpm-vote-dram", &hwrot_vote_dram_en))
		pr_notice("hwrot-lpm-vote-dram %d\n", hwrot_vote_dram_en);

	hwrot_qos_en = 0;
	if (!of_property_read_u32(pdev->dev.of_node, "hwrot-qos", &hwrot_qos_en))
		pr_notice("hwrot-qos %d\n", hwrot_qos_en);

	if (hwrot_qos_en) {
		cpu_latency_qos_add_request(&hwrot_lpm_pm_qos_req, PM_QOS_DEFAULT_VALUE);
		if (cpu_latency_qos_request_active(&hwrot_lpm_pm_qos_req))
			hwrot_lpm_pm_qos_en = true;
		else
			hwrot_lpm_pm_qos_en = false;
	} else
		hwrot_lpm_pm_qos_en = false;

	if (hwrot_vote_dram_en) {
		hwrot_perf_path = devm_of_icc_get(&pdev->dev, "hwrot-perf-bw");
		if (IS_ERR(hwrot_perf_path)) {
			dev_info(&pdev->dev, "get hwrot-perf-bw failed = %ld\n",
					PTR_ERR(hwrot_perf_path));
			return -EINVAL;
		}
#if IS_ENABLED(CONFIG_MTK_DVFSRC)
		hwrot_perf_num = of_count_phandle_with_args(pdev->dev.of_node,
							"required-opps", NULL);
		hwrot_perf_vote_bw = dvfsrc_get_required_opp_peak_bw(pdev->dev.of_node, 0);
		if (hwrot_perf_num != 1)
			pr_notice("hwrot: only vote 1st opp:%d!!\n", hwrot_perf_num);
#else
		hwrot_perf_vote_bw = 0;
#endif
		pr_notice("hwrot: vote bw %u\n", hwrot_perf_vote_bw);
	}

	if (hwrot_wakelock_en) {
		mutex_init(&mutex_hwrot_lpm);
		mutex_lock(&mutex_hwrot_lpm);
		hwrot_req_dram();
		/*
		 * Since HWRoT already boot up at preloader phase, so init following
		 * hwrot_awake_cnt = 1
		 * hwrot_awake_user_list[HWROT_PM_INIT] = 1
		 */
		hwrot_awake_cnt = 1;
		hwrot_awake_user_list[HWROT_PM_INIT] = 1;

		hwrot_req_pending_cnt = 0;
		timer_setup(&hwrot_lpm_pd_timer, hwrot_lpm_pwr_off_cb, 0);
		mutex_unlock(&mutex_hwrot_lpm);
		proc_create("hwrot_lpm_dbg", 0200, NULL, &hwrot_lpm_dbg_fops);

		/* System wakelock */
		hwrot_wakelock = wakeup_source_register(NULL, "hwrot_lpm wakelock");

		hwrot_clk = devm_clk_get(&pdev-> dev, "pd_hwrot");
		if (IS_ERR(hwrot_clk)) {
			pr_err("hwrot_clk get failed\n");
		} else {
			ret = clk_prepare_enable(hwrot_clk);
			if (ret)
				pr_err("hwrot_clk enable failed\n");

			clk_disable_unprepare(hwrot_clk);
		}

#if IS_ENABLED(CONFIG_TRUSTONIC_TEE_SUPPORT)
		ret = hwrot_dci_init();
		if (ret)
			pr_notice("hwrot_dci_init ret = %d\n", ret);
		else
			pr_notice("hwrot_dci_init done.\n");
#endif
	} else {
	}

	if (hwrot_lpm_freerun_en) {
		timer_setup(&hwrot_lpm_timer, hwrot_lpm_timeout, 0);
		mod_timer(&hwrot_lpm_timer,
			jiffies + msecs_to_jiffies(hwrot_lpm_fr_ms));
	}

	hwrot_lpm_wq = create_singlethread_workqueue("HWROT_LPM_WQ");
	INIT_WORK(&hwrot_lpm_work.work, hwrot_lpm_work_handle);

	if (!hwrot_lpm_freerun_en & !hwrot_wakelock_en & !hwrot_lpm_deinit_bypass) {
		pr_notice("hwrot not enable, start to deinit\n ");
		timer_setup(&hwrot_lpm_deinit_timer, hwrot_lpm_deinit_cb, 0);
		mod_timer(&hwrot_lpm_deinit_timer,
			jiffies + msecs_to_jiffies(HWROT_LPM_DEINIT_TIMEOUT_MS));
	}
	return 0;
}

static void hwrot_lpm_remove(struct platform_device *pdev)
{

}

static void hwrot_lpm_shutdown(struct platform_device *pdev)
{
	/* stop service hwrot wakelock */
	hwrot_wakelock_en = 0;
	pr_notice("%s hwrot-wakelock %d\n", __func__, hwrot_wakelock_en);
}

static const struct of_device_id hwrot_lpm_of_match[] = {
	{ .compatible = "mediatek,hwrot-lpm", },
	{},
};

static struct platform_driver hwrot_lpm_driver = {
	.probe = hwrot_lpm_probe,
	.remove = hwrot_lpm_remove,
	.shutdown = hwrot_lpm_shutdown,
	.driver	= {
		.name = "hwrot-lpm",
		.owner = THIS_MODULE,
		.of_match_table = hwrot_lpm_of_match,
	},
};

static int __init hwrot_lpm_driver_init(void)
{
	return platform_driver_register(&hwrot_lpm_driver);
}

static void __exit hwrot_lpm_driver_exit(void)
{
	platform_driver_unregister(&hwrot_lpm_driver);
}
device_initcall_sync(hwrot_lpm_driver_init);
module_exit(hwrot_lpm_driver_exit);

#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCMI)
MODULE_SOFTDEP("pre: tinysys-scmi");
#endif
MODULE_DESCRIPTION("MEDIATEK Module HWRoT LPM driver");
MODULE_AUTHOR("Mediatek");
MODULE_LICENSE("GPL");
