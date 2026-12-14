// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include "gpufreq_v2.h"
#include <linux/hrtimer.h>
#include <linux/io.h>
#include <linux/kallsyms.h>
#include <linux/ktime.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_device.h>
#include <linux/of_gpio.h>
#include <linux/platform_device.h>
#include <linux/power_supply.h>
#include <linux/proc_fs.h>
#include <linux/nvmem-consumer.h>
#include <linux/seq_file.h>
#include <linux/spinlock.h>
#include <linux/timer.h>
#include <linux/types.h>
#include "mtk_hw_power_throttling.h"
#include "pmic_lbat_service.h"
#include "pmic_lvsys_notify.h"

#define CREATE_TRACE_POINTS
#include "mtk_hw_power_throttling_trace.h"

/* Logging macros */
#define HPT_LOG(fmt, args...)    pr_info("[HPT_DBG] " fmt, ##args)

/* Verbose logging - can be disabled by commenting out this define */
//#define HPT_VERBOSE_LOG_ENABLED
#ifdef HPT_VERBOSE_LOG_ENABLED
#define HPT_LOG_VERBOSE(fmt, args...)    pr_info("[HPT_DBG_VERBOSE] %s:%d: " fmt, __func__, __LINE__, ##args)
#else
#define HPT_LOG_VERBOSE(...)    do {} while (0)
#endif

#define LOG_DURATION msecs_to_jiffies(10000)
#define MAX_VALUE 0x7FFF
#define MAX_SF_VALUE 7
#define MAX_SOC_STAGES 10
#define MAX_TEMP_STAGES 10
#define STR_SIZE 256
#define NAME_LENGTH 32
#define CPU_MINIMUM_FREQ 300000
/* trace configuration */
#define HPT_TRACE_DEFAULT_INTERVAL_MS 10  /* Default 10ms interval */
#define HPT_TRACE_MIN_INTERVAL_MS 1       /* Minimum 1ms interval */
#define HPT_TRACE_MAX_INTERVAL_MS 1000    /* Maximum 1000ms interval */

static struct delayed_work hpt_dbg_work;
static struct notifier_block hpt_nb;
static hpt_mbrain_func cb_func_hpt;

/* trace timer */
static struct hrtimer hpt_trace_timer;
static unsigned int hpt_trace_enable;
static unsigned int hpt_trace_interval_ms = HPT_TRACE_DEFAULT_INTERVAL_MS;

struct hpt_t hpt;
struct xpu_dbg_t last_klog_xpu_dbg;

// Global/static variables for SF/freq tables and levels
static const char *pt_version;
static const char *efuse_field = "fab_info";
static u32 last_spbm_oc_cnt[MAX_OC_LEVEL];
static u32 last_spbm_oc_dur[MAX_OC_LEVEL];
static unsigned int *cpu_cluster_sf;
static unsigned int *cpu_freq_limit;
static unsigned int *gpu_freq_limit;
static unsigned int *apu_freq_limit;
static unsigned int *preuv_tb;
static unsigned int *preuv_lv;
static unsigned int *preuv_trigger_tb;  /* All trigger level tables for PMIC source */
static unsigned int *preuv_release_tb;  /* All release level tables for PMIC source */
static unsigned int *preuv_trigger_lv;  /* Current working trigger levels */
static unsigned int *preuv_release_lv;  /* Current working release levels */
static unsigned int *aging_level;       /* Aging level offsets: [temp_stage * (aging_max_stage + 1) + aging_stage] */
static unsigned int cpu_sf_cluster_num;
static unsigned int hpt_max_level;
static unsigned int hpt_enable_num;
static unsigned int freq_tb_num, preuv_tb_num;
static unsigned int cpu_freq_tb_idx;
static unsigned int gpu_freq_tb_idx;
static unsigned int apu_freq_tb_idx;
static unsigned int preuv_tb_idx;
static unsigned int stop_update_bat_info;
static unsigned int pmic_preuv_source;
static DEFINE_MUTEX(apu_freq_lock);
static DEFINE_MUTEX(cpu_freq_lock);
static DEFINE_MUTEX(gpu_freq_lock);
static DEFINE_MUTEX(preuv_lock);

void __iomem *cpu_dbg_base;              //non-Flagship HBVC based HWPT debug log
void __iomem *cpu_limit_freq_tcm;        //Flagship platfom HWPT throttle limit freq TCM address
void __iomem *cpu_sf_tcm;
void __iomem *hpt_ctrl_base;             //Flagship platform HWPT control panel
void __iomem *hpt_ctrl;                  //non-Flagship platform HWPT control panel
void __iomem *hpt_sram_base;
void __iomem *hpt_status_base;           //Flagship platform HWPT trigger/release status
void __iomem *spbm_csram_base;           //Flagship platform HWPT debug log

struct chipid {
	u32 size;
	u32 hw_code;
	u32 hw_subcode;
	u32 hw_ver;
	u32 sw_ver;
};

struct xpu_hpt_priv {
	char freq_limit_name[NAME_LENGTH];
	u32 *freq_limit;
};

static struct xpu_hpt_priv cpu_hpt_info[CPU_CLUSTER] = {
	[BCPU] = {
		.freq_limit_name = "bcpu-limit-freq-tb",
	},
	[MCPU] = {
		.freq_limit_name = "mcpu-limit-freq-tb",
	},
	[LCPU] = {
		.freq_limit_name = "lcpu-limit-freq-tb",
	},
	[DSU] = {
		.freq_limit_name = "dsu-limit-freq-tb",
	},
	[CME] = {
		.freq_limit_name = "cme-limit-freq-tb",
	}
};

static struct xpu_hpt_priv gpu_hpt_info = {
	.freq_limit_name = "gpu-limit-freq-tb",
};

static struct xpu_hpt_priv apu_hpt_info = {
	.freq_limit_name = "apu-limit-freq-tb",
};

static void __iomem *hpt_iomap_byname(struct device *dev, struct device_node *np, const char *name)
{
	struct resource r;
	int idx;

	idx = of_property_match_string(np, "reg-names", name);
	if (idx < 0)
		return NULL;

	if (of_address_to_resource(np, idx, &r))
		return NULL;

	return devm_ioremap(dev, r.start, resource_size(&r));
}

static unsigned int __used hpt_read_sram(int offset)
{
	void __iomem *addr = hpt_sram_base + offset * 4;

	if (!hpt_sram_base) {
		HPT_LOG("hpt_sram_base error %p\n", hpt_sram_base);
		return 0;
	}
	return readl(addr);
}

static void __used hpt_write_sram(unsigned int val, int offset)
{
	if (!hpt_sram_base) {
		HPT_LOG("hpt_sram_base error %p\n", hpt_sram_base);
		return;
	}
	writel(val, (void __iomem *)(hpt_sram_base + offset * 4));
}

static unsigned int __used reg_read(void __iomem *reg_base, int offset)
{
	void __iomem *addr = reg_base + offset * 4;

	if (!reg_base) {
		HPT_LOG("reg_base error %p, offset %d\n", reg_base, offset);
		return 0;
	}
	return readl(addr);
}

static void __used reg_write(void __iomem *reg_base, int offset, unsigned int val)
{
	if (!reg_base) {
		HPT_LOG("reg_base error %p, offset %d\n", reg_base, offset);
		return;
	}
	writel(val, (void __iomem *)(reg_base + offset * 4));
}

static int __used get_xpu_debug_info(struct xpu_dbg_t *data)
{
	unsigned int val;

	if (!data)
		return -EINVAL;

	if (cpu_dbg_base) {
		/* Read debug info for each CPU cluster */
		for (int i = 0; i < cpu_sf_cluster_num; i++) {
			/* Register 0: Scaling factor */
			val = reg_read(cpu_dbg_base, i * 4);
			data->cpu_cluster_sf[i] = val & 0x7;

			/* Register 1: Throttle length and throttle counter for each CPU cluster */
			val = reg_read(cpu_dbg_base, i * 4 + 2);
			data->cpu_cluster_len[i] = (val >> 16) & 0x3FF;
			data->cpu_cluster_cnt[i] = val & 0xFFFF;

			/* Register 2: Throttle cumulative length for each cluster */
			val = reg_read(cpu_dbg_base, i * 4 + 3);
			data->cpu_cluster_th_t[i] = val;
		}
		data->apu_limit_freq = hpt_read_sram(LV1_HPT_APU_LIMIT_FREQ);
	}

	return 0;
}

/* trace timer callback */
static enum hrtimer_restart hpt_trace_timer_callback(struct hrtimer *timer)
{
	unsigned int reg_ctrl = 0, reg_status = 0;
	unsigned int cnt, dur;
	unsigned long long duration_unit = 3846; /* 38.46 ns */
	unsigned int duration_us_factor = 100000;
	int i;

	/* Quick read and trace - must be fast in interrupt context */
	if (spbm_csram_base) {
		/* Read HPT control and status registers */
		if (hpt_ctrl)
			reg_ctrl = reg_read(hpt_ctrl, 0);
		else if (hpt_ctrl_base)
			reg_ctrl = reg_read(hpt_ctrl_base, HPT_CTRL);

		if (hpt_status_base)
			reg_status = reg_read(hpt_status_base, 0);

		/* Trace control/status first */
		trace_hpt_ctrl_status_event(reg_ctrl, reg_status);

		/* Read and trace each HPT level */
		for (i = 0; i < hpt_max_level; i++) {
			cnt = reg_read(spbm_csram_base + SPBM_PREUV_CNT, i * 2);
			dur = reg_read(spbm_csram_base + SPBM_PREUV_DUR, i * 2);
			dur = dur * (duration_unit) / (duration_us_factor);

			/* Trace HPT level event */
			trace_hpt_level_event(i + 1, cnt, dur);
		}
	} else if (cpu_dbg_base) {
		struct xpu_dbg_t dbg_data;

		memset(&dbg_data, 0, sizeof(dbg_data));

		/* Read HPT control and status registers */
		if (hpt_ctrl)
			reg_ctrl = reg_read(hpt_ctrl, 0);
		else if (hpt_ctrl_base)
			reg_ctrl = reg_read(hpt_ctrl_base, HPT_CTRL);

		if (hpt_status_base)
			reg_status = reg_read(hpt_status_base, 0);

		/* Trace control/status */
		trace_hpt_ctrl_status_event(reg_ctrl, reg_status);

		get_xpu_debug_info(&dbg_data);
		for (int i = 0; i < cpu_sf_cluster_num; i++)
			trace_hpt_level_event(i + 1, dbg_data.cpu_cluster_cnt[i], dbg_data.cpu_cluster_th_t[i]);
	}

	/* Restart timer if still enabled */
	if (hpt_trace_enable) {
		hrtimer_forward_now(timer, ms_to_ktime(hpt_trace_interval_ms));
		return HRTIMER_RESTART;
	}

	return HRTIMER_NORESTART;
}

static void hpt_print_dbg_log(struct work_struct *work)
{
	unsigned long duration, time;
	struct xpu_dbg_t dbg_data;
	static ktime_t l_ktime;
	ktime_t ktime;
	u64 dur;
	unsigned int cpu_cluster_cnt, cpu_cluster_th_t, cnt, d_cnt, d_dur;
	unsigned long long duration_unit = 3846; /* 38.46 ns */
	unsigned int  duration_us_factor = 100000;
	int offset, ret, i;
	char str[STR_SIZE];
	static int prev_oc_count;

	if (!hpt.hpt_drv_done)
		return;

	ktime = ktime_get();
	duration = ktime_us_delta(ktime, l_ktime);
	time = ktime_to_us(ktime);
	l_ktime = ktime;

	get_xpu_debug_info(&dbg_data);

	offset = 0;

	ret = snprintf(str + offset, STR_SIZE - offset,
		"hpt_dbg t[k:%lu,d:%lu(ms)] bat[soc:%d t:%d] ",
		time / 1000, duration / 1000, hpt.soc, hpt.temp);

	if (ret < 0)
		HPT_LOG("%s:%d: snprintf error %d\n", __func__, __LINE__, ret);
	else
		offset = offset + ret;

	if (cpu_dbg_base) {
		for (int i = 0; i < cpu_sf_cluster_num; i++) {
			cpu_cluster_cnt = (dbg_data.cpu_cluster_cnt[i] -
						last_klog_xpu_dbg.cpu_cluster_cnt[i]) & 0xFFFF;
			cpu_cluster_th_t = dbg_data.cpu_cluster_th_t[i] - last_klog_xpu_dbg.cpu_cluster_th_t[i];
			ret = snprintf(str + offset, STR_SIZE - offset,
				"cpu_cluster%u [cnt:%u len:%u sf:%u]",
				i, cpu_cluster_cnt, cpu_cluster_th_t, dbg_data.cpu_cluster_sf[i]);
			if (ret < 0)
				HPT_LOG("%s:%d: snprintf error %d\n", __func__, __LINE__, ret);
			else
				offset = offset + ret;
		}
		ret = snprintf(str + offset, STR_SIZE - offset, " APU [freq:%u]", dbg_data.apu_limit_freq);
		if (ret < 0)
			HPT_LOG("%s:%d: snprintf error %d\n", __func__, __LINE__, ret);
		else
			offset = offset + ret;
	} else if (spbm_csram_base) {
		for (i = 0; i < hpt_max_level; i++){
			cnt = reg_read(spbm_csram_base + SPBM_PREUV_CNT, i * 2);
			dur = (u64)reg_read(spbm_csram_base + SPBM_PREUV_DUR, i * 2);

			d_cnt = cnt - last_spbm_oc_cnt[i];
			d_dur = dur - last_spbm_oc_dur[i];

			last_spbm_oc_cnt[i] = cnt;
			last_spbm_oc_dur[i] = dur;

			dur = dur * duration_unit / duration_us_factor;
			d_dur = d_dur * duration_unit / duration_us_factor;

			ret = snprintf(str + offset, STR_SIZE - offset,
				"hpt_level[%d]: cnt[%u](+%u), dur[%llu](+%u) ", i + 1, cnt, d_cnt, dur, d_dur);
			if (ret < 0)
				pr_info("%s:%d: snprintf error %d\n", __func__, __LINE__, ret);
			else
				offset = offset + ret;
		}
	}

	HPT_LOG("%s\n", str);

	memcpy(&last_klog_xpu_dbg, &dbg_data, sizeof(struct xpu_dbg_t));
	schedule_delayed_work(&hpt_dbg_work, LOG_DURATION);

	if (cpu_dbg_base) {
		if ((cpu_cluster_cnt != prev_oc_count) && (cb_func_hpt != NULL))
			cb_func_hpt();
		prev_oc_count = cpu_cluster_cnt;
	} else if (spbm_csram_base) {
		cnt = reg_read(spbm_csram_base + SPBM_PREUV_CNT, 0);
		if ((cnt != prev_oc_count) && (cb_func_hpt != NULL))
			cb_func_hpt();
		prev_oc_count = cnt;
	}
}

static unsigned int gpu_preuv_config_id(int level)
{
	if (hpt_max_level >= 2 && level < hpt_max_level - 1)
		return CONFIG_PREUVLO_LV1;
	return CONFIG_PREUVLO;
}

static unsigned int calculate_dsu_cme_freq(int level, int temp_stage, int soc_stage)
{
	unsigned int bcpu_freq, mcpu_freq, lcpu_freq, max_freq;
	unsigned int index;

	index = level * ((hpt.temp_max_stage + 1) * (hpt.soc_max_stage + 1)) +
		(hpt.soc_max_stage + 1) * temp_stage + soc_stage;

	bcpu_freq = cpu_hpt_info[BCPU].freq_limit ? cpu_hpt_info[BCPU].freq_limit[index] : 0;
	mcpu_freq = cpu_hpt_info[MCPU].freq_limit ? cpu_hpt_info[MCPU].freq_limit[index] : 0;
	lcpu_freq = cpu_hpt_info[LCPU].freq_limit ? cpu_hpt_info[LCPU].freq_limit[index] : 0;

	/* Find maximum frequency among BCPU, MCPU, LCPU */
	max_freq = bcpu_freq;
	if (mcpu_freq > max_freq)
		max_freq = mcpu_freq;
	if (lcpu_freq > max_freq)
		max_freq = lcpu_freq;

	/* Return MAX * 0.7 (using integer math: MAX * 7 / 10) */
	return (max_freq * 7) / 10;
}

static void update_limit_freq(void)
{
	unsigned int index, cal_freq;
	int i, j;
	struct xpu_hpt_priv *hpt_info_p;

	if (hpt.temp_max_stage == 0 || hpt.soc_max_stage == 0)
		return;

	if (cpu_sf_cluster_num != 0){
		for (i = 0; i < cpu_sf_cluster_num; i++) {
			index = i * ((hpt.temp_max_stage + 1) * (hpt.soc_max_stage + 1)) +
					(hpt.soc_max_stage + 1) * hpt.temp_cur_stage + hpt.soc_cur_stage;
			if (!IS_ERR(cpu_sf_tcm))
				reg_write(cpu_sf_tcm, i, cpu_cluster_sf[index]);
			HPT_LOG_VERBOSE("cpu_cluster_sf[%d]: %d\n", index, cpu_cluster_sf[index]);
		}
	} else {
		for (i = 0; i < hpt_max_level; i++) {
			for (j = 0; j < CPU_CLUSTER; j++){
				hpt_info_p = &cpu_hpt_info[j];
				index = i * ((hpt.temp_max_stage + 1) * (hpt.soc_max_stage + 1)) +
					(hpt.soc_max_stage + 1) * hpt.temp_cur_stage + hpt.soc_cur_stage;
				mutex_lock(&cpu_freq_lock);
				/* DSU and CME auto-calculated from BCPU/MCPU/LCPU */
				if (j == DSU || j == CME) {
					cal_freq = calculate_dsu_cme_freq(i, hpt.temp_cur_stage, hpt.soc_cur_stage);
					if (cal_freq >= 300000) {
						reg_write(cpu_limit_freq_tcm, i * CPU_CLUSTER + j, cal_freq);
						HPT_LOG_VERBOSE("HPT LV%d %s freq = %d\n",
							i + 1, (j == DSU) ? "DSU" : "CME", cal_freq);
					} else {
						reg_write(cpu_limit_freq_tcm, i * CPU_CLUSTER + j, CPU_MINIMUM_FREQ);
						HPT_LOG_VERBOSE("HPT LV%d %s freq less than 300 MHz, set %d\n",
							i + 1, (j == DSU) ? "DSU" : "CME", CPU_MINIMUM_FREQ);
					}
				} else if (hpt_info_p->freq_limit[index] != 0) {
					reg_write(cpu_limit_freq_tcm, i * CPU_CLUSTER +
							j, hpt_info_p->freq_limit[index]);
					HPT_LOG_VERBOSE("HPT LV%d CPU_CLUSTER %d hpt_info_p->freq_limit[%d] = %d\n",
							i + 1, j, index, hpt_info_p->freq_limit[index]);
				}
				mutex_unlock(&cpu_freq_lock);
			}
		}
	}

	for (i = 0; i < hpt_max_level; i++) {
		index = i * ((hpt.temp_max_stage + 1) * (hpt.soc_max_stage + 1)) +
				(hpt.soc_max_stage + 1) * hpt.temp_cur_stage + hpt.soc_cur_stage;
		mutex_lock(&apu_freq_lock);
		if (apu_hpt_info.freq_limit[index] != 0)
			hpt_write_sram (apu_hpt_info.freq_limit[index], LV1_HPT_APU_LIMIT_FREQ + i);
		HPT_LOG_VERBOSE("HPT LV%d: apu_hpt_info.freq_limit[%d] = %d\n", i + 1,
			index, apu_hpt_info.freq_limit[index]);
		mutex_unlock(&apu_freq_lock);
		mutex_lock(&gpu_freq_lock);
		if (gpu_hpt_info.freq_limit[index] != 0)
			gpufreq_set_mfgsys_config(gpu_preuv_config_id(i), gpu_hpt_info.freq_limit[index]);
		HPT_LOG_VERBOSE("HPT LV%d: gpu_hpt_info.freq_limit[%d] = %d\n", i + 1,
			index, gpu_hpt_info.freq_limit[index]);
		mutex_unlock(&gpu_freq_lock);
	}
}

static void update_preuv(void)
{
	unsigned int index, trigger_volt, release_volt, aging_offset = 0;

	if (hpt.temp_max_stage == 0 || hpt.soc_max_stage == 0)
		return;

	/* Check if preuv tables are configured */
	if (preuv_tb_num == 0) {
		HPT_LOG_VERBOSE("preuv tables not configured, skip update\n");
		return;
	}

	/* Validate array pointers based on PMIC source */
	if (pmic_preuv_source == 1) {
		if (!preuv_trigger_lv || !preuv_release_lv) {
			HPT_LOG("preuv_trigger_lv or preuv_release_lv is NULL\n");
			return;
		}
	} else {
		if (!preuv_lv) {
			HPT_LOG("preuv_lv is NULL\n");
			return;
		}
	}

	/* Get aging offset based on current temperature stage and aging stage */
	if (hpt.aging_max_stage > 0 && aging_level &&
	    hpt.temp_cur_stage <= hpt.temp_max_stage &&
	    hpt.aging_cur_stage <= hpt.aging_max_stage) {
		aging_offset = aging_level[(hpt.aging_max_stage + 1) * hpt.temp_cur_stage + hpt.aging_cur_stage];
		HPT_LOG_VERBOSE("Aging offset: temp_stage=%d, aging_stage=%d, offset=%d\n",
				hpt.temp_cur_stage, hpt.aging_cur_stage, aging_offset);
	}

	for (int i = 0; i < hpt_max_level; i++) {
		index = i * ((hpt.temp_max_stage + 1) * (hpt.soc_max_stage + 1)) +
				(hpt.soc_max_stage + 1) * hpt.temp_cur_stage + hpt.soc_cur_stage;
		if (pmic_preuv_source == 1) {
			/* Use PMIC source with trigger and release levels */
			trigger_volt = preuv_trigger_lv[index] + aging_offset;
			release_volt = preuv_release_lv[index] + aging_offset;
			mutex_lock(&preuv_lock);
			HPT_LOG_VERBOSE("HPT LV%d: preuv trigger[%d]=%d+%d=%d, release[%d]=%d+%d=%d\n",
					i + 1, index, preuv_trigger_lv[index], aging_offset, trigger_volt,
					index, preuv_release_lv[index], aging_offset, release_volt);
			mutex_unlock(&preuv_lock);
			lvsys_set_hwpt_thd(HWPT_LVSYS1 + i, release_volt, trigger_volt);

		} else {
			/* Use legacy single level API */
			if (hpt_max_level == 1){
				mutex_lock(&preuv_lock);
				lbat_set_preuv_lvl(preuv_lv[index] + aging_offset);
				HPT_LOG_VERBOSE("preuv_lv[%d] = %d + aging_offset %d\n",
						index, preuv_lv[index], aging_offset);
				mutex_unlock(&preuv_lock);
			}
		}
	}
}

static int get_preuv_aging_stage(void)
{
	int cycle = 0, i;
	struct power_supply *psy;
	union power_supply_propval val;

	if (!hpt.psy)
		return 0;

	psy = hpt.psy;

	if (strcmp(psy->desc->name, "battery") != 0) {
		HPT_LOG("[%s]: psy->desc->name is '%s'\n", __func__, psy->desc->name);
		return 0;
	}

	if (hpt.aging_max_stage <= 0)
		return 0;

	if (power_supply_get_property(psy, POWER_SUPPLY_PROP_CYCLE_COUNT, &val) == 0)
		cycle = val.intval;
	else
		return hpt.aging_cur_stage;

	/* Determine aging stage based on cycle count and thresholds */
	for (i = 0; i < hpt.aging_max_stage; i++) {
		if (cycle < hpt.aging_thd[i])
			break;
	}

	return i;
}

static void bat_handler(struct work_struct *work)
{
	struct power_supply *psy = hpt.psy;
	union power_supply_propval val;
	static int last_soc = MAX_VALUE, last_temp = MAX_VALUE;
	unsigned int temp_stage, soc_stage;
	unsigned int aging_stage;
	int ret = 0, soc, temp;
	bool loop;

	if (!hpt.psy) {
		HPT_LOG("[%s] psy not init\n", __func__);
		return;
	}
#if IS_ENABLED(CONFIG_BATTERY_SAMSUNG_MTK)
	if (strcmp(psy->desc->name, "mtk-fg-battery") != 0) {
#else
	if (strcmp(psy->desc->name, "battery") != 0) {
#endif
		HPT_LOG("[%s] psy->desc->name = %s\n", __func__, psy->desc->name);
		return;
	}
	ret = power_supply_get_property(psy, POWER_SUPPLY_PROP_CAPACITY, &val);
	if (ret){
		HPT_LOG("[%s] get POWER_SUPPLY_PROP_CAPACITY failed, ret = %d\n", __func__, ret);
		return;
	}
	soc = val.intval;

	ret = power_supply_get_property(psy, POWER_SUPPLY_PROP_TEMP, &val);
	if (ret){
		HPT_LOG("[%s] get POWER_SUPPLY_PROP_TEMP failed, ret = %d\n", __func__, ret);
		return;
	}
	temp = val.intval / 10;

	if (soc > 100 || soc < 0) {
		HPT_LOG("%s:%d soc:%d return\n", __func__, __LINE__, soc);
		return;
	}
	if (soc == last_soc && temp == last_temp) {
		HPT_LOG("soc and temperature are all the same\n");
		return;
	}

	soc_stage = hpt.soc_cur_stage;
	temp_stage = hpt.temp_cur_stage;

	do {
		loop = false;
		if (soc < last_soc) {
			if (soc_stage < hpt.soc_max_stage) {
				if (soc < hpt.soc_thd[soc_stage]) {
					soc_stage++;
					loop = true;
				}
			}
		} else if (soc > last_soc) {
			if (soc_stage > 0) {
				if (soc >= hpt.soc_thd[soc_stage-1]) {
					soc_stage--;
					loop = true;
				}
			}
		}
		if (temp < last_temp) {
			if (temp_stage < hpt.temp_max_stage) {
				if (temp < hpt.temp_thd[temp_stage]) {
					temp_stage++;
					loop = true;
				}
			}
		} else if (temp > last_temp) {
			if (temp_stage > 0) {
				if (temp >= hpt.temp_thd[temp_stage-1]) {
					temp_stage--;
					loop = true;
				}
			}
		}
	} while (loop);

	if (stop_update_bat_info)
		return;

	/* Get current aging stage */
	aging_stage = get_preuv_aging_stage();

	if ((last_soc == MAX_VALUE) || (temp_stage <= hpt.temp_max_stage && temp_stage != hpt.temp_cur_stage) ||
		(soc_stage <= hpt.soc_max_stage && soc_stage != hpt.soc_cur_stage) ||
		(aging_stage <= hpt.aging_max_stage && aging_stage != hpt.aging_cur_stage)) {
		hpt.soc_cur_stage = soc_stage;
		hpt.temp_cur_stage = temp_stage;
		hpt.aging_cur_stage = aging_stage;

		HPT_LOG("soc_stage %d, temp_stage %d, aging_stage %d\n",
			hpt.soc_cur_stage, hpt.temp_cur_stage, hpt.aging_cur_stage);
		update_limit_freq();
		update_preuv();
	}

	if (temp != last_temp || soc != last_soc) {
		if (cancel_delayed_work_sync(&hpt_dbg_work))
			hpt_print_dbg_log(NULL);
		last_temp = temp;
		last_soc = soc;
		hpt.soc = soc;
		hpt.temp = temp;
	}
}

static int hpt_psy_event(struct notifier_block *nb, unsigned long event, void *v)
{
	struct power_supply *psy = v;

	if (!hpt.hpt_drv_done) {
		HPT_LOG("[%s] hpt not init\n", __func__);
		return NOTIFY_DONE;
	}

	hpt.psy = psy;
	schedule_work(&hpt.bat_work);

	return NOTIFY_DONE;
}

static int __used read_hpt_dts(struct platform_device *pdev)
{
	int ret, temp_count, soc_count, num, total_entries;
	unsigned int trigger_val, release_val;
	struct device_node *np;
	struct xpu_hpt_priv *hpt_info_p;
	char buf[NAME_LENGTH];

	np = pdev->dev.of_node;

	if (!np) {
		dev_notice(&pdev->dev, "get HW power throttle dts fail\n");
		return -ENODATA;
	}

	/* Read enable bits */
	ret = of_property_read_u32(np, "hpt-enable-num", &hpt_enable_num);
	if (ret) {
		HPT_LOG("hpt-enable-num not found, using default 24\n");
		hpt_enable_num = 24;
	} else
		HPT_LOG_VERBOSE("hpt-enable-num: %d\n", hpt_enable_num);

	ret = of_property_read_u32(np, "cpu-sf-cluster-num", &cpu_sf_cluster_num);
	if (ret) {
		HPT_LOG("cpu-sf-cluster-num not found\n");
		cpu_sf_cluster_num = 0;
	} else
		HPT_LOG_VERBOSE("cpu-sf-cluster-num: %d\n", cpu_sf_cluster_num);

	ret = of_property_read_u32(np, "hpt-max-level", &hpt_max_level);
	if (ret) {
		HPT_LOG("cpu-cluster-num not found, using default 1\n");
		hpt_max_level = 1;
	} else
		HPT_LOG_VERBOSE("hpt-max-level: %d\n", hpt_max_level);

	/* Read PT version */
	ret = of_property_read_string(np, "pt-version", &pt_version);
	if (ret) {
		HPT_LOG("pt-version unavailable");
	}

	/* Read temperature stage thresholds */
	temp_count = of_property_count_u32_elems(np, "temperature-stage-threshold");
	HPT_LOG_VERBOSE("temperature-stage-threshold count: %d\n", temp_count);
	if (temp_count <= 0 || temp_count > MAX_TEMP_STAGES - 1) {
		HPT_LOG("Invalid temperature-stage-threshold count %d\n", temp_count);
		temp_count = 0;
	}
	hpt.temp_max_stage = temp_count;

	/* Allocate temperature threshold array */
	if (temp_count > 0) {
		hpt.temp_thd = devm_kcalloc(&pdev->dev, temp_count, sizeof(int), GFP_KERNEL);
		if (!hpt.temp_thd)
			return -ENOMEM;

		ret = of_property_read_u32_array(np, "temperature-stage-threshold",
						(u32 *)hpt.temp_thd, temp_count);
		if (ret) {
			HPT_LOG("Failed to read temperature-stage-threshold\n");
			return ret;
		}
#ifdef HPT_VERBOSE_LOG_ENABLED
		for (int i = 0; i < temp_count; i++)
			HPT_LOG_VERBOSE("temp_thd[%d] = %d\n", i, hpt.temp_thd[i]);
#endif
	}

	/* Read SOC stage thresholds */
	soc_count = of_property_count_u32_elems(np, "soc-threshold");
	if (soc_count <= 0) {
		HPT_LOG("Invalid soc-threshold count %d\n", soc_count);
		soc_count = 0;
	}
	hpt.soc_max_stage = soc_count;

	/* Allocate SOC threshold array */
	if (soc_count > 0) {
		hpt.soc_thd = devm_kcalloc(&pdev->dev, soc_count, sizeof(int), GFP_KERNEL);
		if (!hpt.soc_thd)
			return -ENOMEM;

		ret = of_property_read_u32_array(np, "soc-threshold",
						(u32 *)hpt.soc_thd, soc_count);
		if (ret) {
			HPT_LOG("Failed to read soc-threshold\n");
			return ret;
		}
#ifdef HPT_VERBOSE_LOG_ENABLED
		for (int i = 0; i < soc_count; i++)
			HPT_LOG_VERBOSE("soc_thd[%d] = %d\n", i, hpt.soc_thd[i]);
#endif
	}

	/* Calculate total entries needed for SF tables and pre-UV table */
	total_entries = (temp_count + 1) * (soc_count + 1);

	if (cpu_sf_cluster_num != 0) {
	/* Read CPU cluster SF levels setting if available */
		cpu_cluster_sf = devm_kcalloc(&pdev->dev, total_entries *
						cpu_sf_cluster_num, sizeof(unsigned int), GFP_KERNEL);
		if (!cpu_cluster_sf)
			return -ENOMEM;

		for (int i = 0; i < cpu_sf_cluster_num; i++){
			memset(buf, 0, sizeof(buf));
			ret = snprintf (buf, sizeof(buf), "cpu-cluster%d-sf", i);
			if (ret < 0)
				HPT_LOG("%s:%d: snprintf error %d\n", __func__, __LINE__, ret);
			num = of_property_count_u32_elems(np, buf);
			if (num == total_entries) {
				ret = of_property_read_u32_array(np, buf, &cpu_cluster_sf[i * total_entries], num);
				if (ret) {
					HPT_LOG("Failed to read %s, using default\n", buf);
					break;
				}
#ifdef HPT_VERBOSE_LOG_ENABLED
				for (int j = 0; j < total_entries; j++)
					HPT_LOG_VERBOSE("cpu_cluster_sf[%d] = %d\n",
					i * total_entries + j, cpu_cluster_sf[i * total_entries + j]);
#endif
			} else if (num > 0) {
				HPT_LOG("%s count mismatch: expected %d, got %d\n", buf, total_entries, num);
			}
		}
	} else {
		for (int i = 0; i < CPU_CLUSTER; i++){
			hpt_info_p = &cpu_hpt_info[i];
			hpt_info_p->freq_limit = devm_kcalloc(&pdev->dev, hpt_max_level *
						total_entries, sizeof(unsigned int), GFP_KERNEL);
			if (!hpt_info_p->freq_limit)
				return -ENOMEM;

			if (i == DSU || i == CME)
				continue;
			for (int j = 0; j < hpt_max_level; j++) {
				memset(buf, 0, sizeof(buf));
				ret = snprintf(buf, sizeof(buf), "lv%d-%s%d", j + 1, hpt_info_p->freq_limit_name, 0);
				if (ret < 0)
					HPT_LOG("%s:%d: snprintf error %d\n", __func__, __LINE__, ret);
				num = of_property_count_u32_elems(np, buf);
				if (num == total_entries) {
					ret = of_property_read_u32_array(np, buf, &hpt_info_p->freq_limit[j *
									total_entries], num);
					if (ret) {
						HPT_LOG("Failed to read %s, using default\n", buf);
						break;
					}
#ifdef HPT_VERBOSE_LOG_ENABLED
					for (int k = 0; k < total_entries; k++)
						HPT_LOG_VERBOSE("hpt_info_p->freq_limit[%d] = %d\n",
						j * total_entries + k, hpt_info_p->freq_limit[j * total_entries + k]);
#endif
				} else if (num > 0) {
					HPT_LOG("%s count mismatch: expected %d, got %d\n", buf, total_entries, num);
				}
			}
		}
	}

	/* Read GPU limit frequency if available */
	gpu_hpt_info.freq_limit = devm_kcalloc(&pdev->dev, hpt_max_level *
					total_entries, sizeof(unsigned int), GFP_KERNEL);
	if (!gpu_hpt_info.freq_limit)
		return -ENOMEM;

	for (int i = 0; i < hpt_max_level; i++) {
		memset(buf, 0, sizeof(buf));
		ret = snprintf(buf, sizeof(buf), "lv%d-%s%d", i + 1, gpu_hpt_info.freq_limit_name, 0);
		if (ret < 0)
			HPT_LOG("%s:%d: snprintf error %d\n", __func__, __LINE__, ret);
		num = of_property_count_u32_elems(np, buf);
		if (num == total_entries) {
			ret = of_property_read_u32_array(np, buf, &gpu_hpt_info.freq_limit[i *
									total_entries], total_entries);
			if (ret) {
				HPT_LOG("Failed to read %s, using default\n", buf);
				break;
			}
#ifdef HPT_VERBOSE_LOG_ENABLED
			for (int j = 0; j < total_entries; j++)
				HPT_LOG_VERBOSE("gpu_hpt_info.freq_limit[%d] = %d\n",
					i * total_entries + j, gpu_hpt_info.freq_limit[i * total_entries + j]);
#endif
		} else if (num > 0) {
			HPT_LOG("%s count mismatch: expected %d, got %d\n", buf, total_entries, num);
		}
	}

	/* Read APU limit frequency if available */
	apu_hpt_info.freq_limit = devm_kcalloc(&pdev->dev, hpt_max_level *
					total_entries, sizeof(unsigned int), GFP_KERNEL);
	if (!apu_hpt_info.freq_limit)
		return -ENOMEM;

	for (int i = 0; i < hpt_max_level; i++) {
		memset(buf, 0, sizeof(buf));
		ret = snprintf(buf, sizeof(buf), "lv%d-%s%d", i + 1, apu_hpt_info.freq_limit_name, 0);
		if (ret < 0)
			HPT_LOG("%s:%d: snprintf error %d\n", __func__, __LINE__, ret);
		num = of_property_count_u32_elems(np, buf);
		if (num < 0) {
			ret = snprintf(buf, sizeof(buf), "lv%d-%s%d", i + 1, "apu-limit-current-tb", 0);
			if (ret < 0)
				HPT_LOG("%s:%d: snprintf error %d\n", __func__, __LINE__, ret);
			num = of_property_count_u32_elems(np, buf);
		}
		if (num == total_entries) {
			ret = of_property_read_u32_array(np, buf, &apu_hpt_info.freq_limit[i *
									total_entries], total_entries);
			if (ret) {
				HPT_LOG("Failed to read %s, using default\n", buf);
				break;
			}
#ifdef HPT_VERBOSE_LOG_ENABLED
			for (int j = 0; j < total_entries; j++)
				HPT_LOG_VERBOSE("apu_hpt_info.freq_limit[%d] = %d\n",
				i * total_entries + j, apu_hpt_info.freq_limit[i * total_entries + j]);
#endif
		} else if (num > 0) {
			HPT_LOG("%s count mismatch: expected %d, got %d\n", buf, total_entries, num);
		}
	}

	/* read XPU-freq-tb */
	ret = of_property_read_u32(np, "freq-tb-num", &freq_tb_num);
	if (ret) {
		HPT_LOG("freq-tb-num not found\n");
		freq_tb_num = 0;
	}

	if (freq_tb_num == 0)
		goto preuv_tb_init;

	cpu_freq_limit = devm_kcalloc(&pdev->dev, CPU_CLUSTER * total_entries * hpt_max_level * freq_tb_num, sizeof(unsigned int), GFP_KERNEL);
	if (!cpu_freq_limit) {
		freq_tb_num = 0;
		return -ENOMEM;
	}
	gpu_freq_limit = devm_kcalloc(&pdev->dev, total_entries * hpt_max_level * freq_tb_num, sizeof(unsigned int), GFP_KERNEL);
	if (!gpu_freq_limit){
		freq_tb_num = 0;
		return -ENOMEM;
	}
	apu_freq_limit = devm_kcalloc(&pdev->dev, total_entries * hpt_max_level * freq_tb_num, sizeof(unsigned int), GFP_KERNEL);
	if (!apu_freq_limit){
		freq_tb_num = 0;
		return -ENOMEM;
	}

	for (int i = 0; i < freq_tb_num; i++) {
		for (int j = 0; j < CPU_CLUSTER; j++) {
			if (j == DSU || j == CME)
				continue;
			hpt_info_p = &cpu_hpt_info[j];
			for (int k = 0; k < hpt_max_level; k++) {
				memset(buf, 0, sizeof(buf));
				ret = snprintf(buf, sizeof(buf), "lv%d-%s%d", k + 1, hpt_info_p->freq_limit_name, i);
				if (ret < 0)
					HPT_LOG("%s:%d: snprintf error %d\n", __func__, __LINE__, ret);
				num = of_property_count_u32_elems(np, buf);
				if (num == total_entries) {
					ret = of_property_read_u32_array(np, buf, &cpu_freq_limit[i * CPU_CLUSTER *
						hpt_max_level * total_entries + j * hpt_max_level * total_entries +
						k * total_entries], num);
					if (ret) {
						HPT_LOG("Failed to read %s, using default\n", buf);
						freq_tb_num = 0;
						goto preuv_tb_init;
					}
#ifdef HPT_VERBOSE_LOG_ENABLED
					for (int m = 0; m < total_entries; m++)
						HPT_LOG_VERBOSE("CPU TABLE %d CLUSTER %d LV%d freq_limit[%d] = %d\n",
						i, j, k + 1, m, cpu_freq_limit[i * CPU_CLUSTER * hpt_max_level *
						total_entries + j * hpt_max_level * total_entries + k *
						total_entries + m]);
#endif
				} else {
					freq_tb_num = 0;
					goto preuv_tb_init;
				}
			}
		}
		for (int j = 0; j < hpt_max_level; j++) {
			memset(buf, 0, sizeof(buf));
			ret = snprintf(buf, sizeof(buf), "lv%d-%s%d", j + 1, gpu_hpt_info.freq_limit_name, i);
			if (ret < 0)
				HPT_LOG("%s:%d: snprintf error %d\n", __func__, __LINE__, ret);
			num = of_property_count_u32_elems(np, buf);
			if (num == total_entries) {
				ret = of_property_read_u32_array(np, buf, &gpu_freq_limit[i * hpt_max_level *
					total_entries + j * total_entries], num);
				if (ret) {
					HPT_LOG("Failed to read %s, using default\n", buf);
					freq_tb_num = 0;
					goto preuv_tb_init;
				}
#ifdef HPT_VERBOSE_LOG_ENABLED
					for (int m = 0; m < total_entries; m++)
						HPT_LOG_VERBOSE("GPU TABLE %d LV%d freq_limit[%d] = %d\n",i, j + 1, m,
						gpu_freq_limit[i * hpt_max_level * total_entries + j * total_entries +
						m]);
#endif
			} else {
				freq_tb_num = 0;
				goto preuv_tb_init;
			}
		}
		for (int k = 0; k < hpt_max_level; k++) {
			memset(buf, 0, sizeof(buf));
			ret = snprintf(buf, sizeof(buf), "lv%d-%s%d", k + 1, apu_hpt_info.freq_limit_name, i);
			if (ret < 0)
				HPT_LOG("%s:%d: snprintf error %d\n", __func__, __LINE__, ret);
			num = of_property_count_u32_elems(np, buf);
			if (num == total_entries) {
				ret = of_property_read_u32_array(np, buf, &apu_freq_limit[i * hpt_max_level * total_entries + k *
								total_entries], num);
				if (ret) {
					HPT_LOG("Failed to read %s, using default\n", buf);
					freq_tb_num = 0;
					goto preuv_tb_init;
				}
#ifdef HPT_VERBOSE_LOG_ENABLED
				for (int m = 0; m < total_entries; m++)
					HPT_LOG_VERBOSE("APU TABLE %d LV%d apu_freq_limit[%d] = %d\n",
						i, k + 1, m, apu_freq_limit[i * hpt_max_level * total_entries + k *
						total_entries + m]);
#endif
			} else {
				freq_tb_num = 0;
				goto preuv_tb_init;
			}
		}
	}

preuv_tb_init:
	/* Read pmic-preuv-source */
	ret = of_property_read_u32(np, "pmic-preuv-source", &pmic_preuv_source);
	if (ret) {
		HPT_LOG("pmic-preuv-source not found, using default (0)\n");
		pmic_preuv_source = 0;
	} else {
		HPT_LOG_VERBOSE("pmic-preuv-source: %d\n", pmic_preuv_source);
	}

	/* read soc-preuv-level-tb */
	ret = of_property_read_u32(np, "preuv-tb-num", &preuv_tb_num);
	if (ret) {
		HPT_LOG("preuv-tb-num not found, try default tb0\n");
		preuv_tb_num = 1;  /* Default to 1 to try reading tb0 */
	}
	if (pmic_preuv_source == 1) {
		/* Read trigger and release level tables for PMIC source */
		preuv_trigger_tb = devm_kcalloc(&pdev->dev, total_entries * hpt_max_level * preuv_tb_num,
						sizeof(unsigned int), GFP_KERNEL);
		if (!preuv_trigger_tb) {
			HPT_LOG("Failed to allocate preuv_trigger_tb\n");
			preuv_tb_num = 0;
			goto skip_preuv_init;
		}

		preuv_release_tb = devm_kcalloc(&pdev->dev, total_entries * hpt_max_level * preuv_tb_num,
						sizeof(unsigned int), GFP_KERNEL);
		if (!preuv_release_tb) {
			HPT_LOG("Failed to allocate preuv_release_tb\n");
			preuv_tb_num = 0;
			goto skip_preuv_init;
		}

		/* Read and validate trigger/release level tables */
		for (int i = 0; i < preuv_tb_num; i++) {
			bool table_valid = true;

			for (int k = 0; k < hpt_max_level; k++) {
				/* Read trigger level table */
				memset(buf, 0, sizeof(buf));
				ret = snprintf(buf, sizeof(buf), "lv%d-soc-preuv-l-tb%d", k + 1, i);
				if (ret < 0)
					HPT_LOG("%s:%d: snprintf error %d\n", __func__, __LINE__, ret);
				num = of_property_count_u32_elems(np, buf);
				if (num == total_entries) {
					ret = of_property_read_u32_array(np, buf,
							&preuv_trigger_tb[i * hpt_max_level * total_entries +
							k * total_entries], num);
					if (ret) {
						HPT_LOG("Failed to read %s\n", buf);
						table_valid = false;
						break;
					}
				} else {
					HPT_LOG("%s count mismatch: expected %d, got %d\n",
						buf, total_entries, num);
					table_valid = false;
					break;
				}

				/* Read release level table */
				memset(buf, 0, sizeof(buf));
				ret = snprintf(buf, sizeof(buf), "lv%d-soc-preuv-h-tb%d", k + 1, i);
				if (ret < 0)
					HPT_LOG("%s:%d: snprintf error %d\n", __func__, __LINE__, ret);
				num = of_property_count_u32_elems(np, buf);
				if (num == total_entries) {
					ret = of_property_read_u32_array(np, buf,
							&preuv_release_tb[i * hpt_max_level * total_entries +
							k * total_entries], num);
					if (ret) {
						HPT_LOG("Failed to read %s\n", buf);
						table_valid = false;
						break;
					}
				} else {
					HPT_LOG("%s count mismatch: expected %d, got %d\n",
						buf, total_entries, num);
					table_valid = false;
					break;
				}

				/* Validate trigger < release for each entry */
				for (int m = 0; m < total_entries; m++) {
					trigger_val = preuv_trigger_tb[i * hpt_max_level *
								total_entries + k * total_entries + m];
					release_val = preuv_release_tb[i * hpt_max_level *
								total_entries + k * total_entries + m];

					if (trigger_val >= release_val && (trigger_val != 0 || release_val != 0)) {
						HPT_LOG("pre-UVLO volt: TABLE %d LV%d: trigger(%u) >= release(%u)\n",
							i, k + 1, trigger_val, release_val);
						table_valid = false;
						break;
					}
#ifdef HPT_VERBOSE_LOG_ENABLED
					HPT_LOG_VERBOSE("PREUV TABLE %d LV%d entry %d: trigger=%u, release=%u\n",
						i, k + 1, m, trigger_val, release_val);
#endif
				}

				if (!table_valid)
					break;
			}

			if (!table_valid) {
				HPT_LOG("Table %d validation failed, disabling preuv tables\n", i);
				preuv_tb_num = 0;
				goto skip_preuv_init;
			}
		}

		/* Allocate working buffers for current trigger and release levels */
		preuv_trigger_lv = devm_kcalloc(&pdev->dev, total_entries * hpt_max_level,
						sizeof(unsigned int), GFP_KERNEL);
		if (!preuv_trigger_lv) {
			HPT_LOG("Failed to allocate preuv_trigger_lv\n");
			preuv_tb_num = 0;
			goto skip_preuv_init;
		}

		preuv_release_lv = devm_kcalloc(&pdev->dev, total_entries * hpt_max_level,
						sizeof(unsigned int), GFP_KERNEL);
		if (!preuv_release_lv) {
			HPT_LOG("Failed to allocate preuv_release_lv\n");
			preuv_tb_num = 0;
			goto skip_preuv_init;
		}

		/* Initialize working buffers with first table (table 0) */
		memcpy(preuv_trigger_lv, preuv_trigger_tb,
			sizeof(unsigned int) * hpt_max_level * total_entries);
		memcpy(preuv_release_lv, preuv_release_tb,
			sizeof(unsigned int) * hpt_max_level * total_entries);
		preuv_tb_idx = 0;
		HPT_LOG("PMIC preuv tables initialized: %d table(s)\n", preuv_tb_num);
	} else {
		/* Legacy single level table */
		preuv_tb = devm_kcalloc(&pdev->dev, total_entries * hpt_max_level * preuv_tb_num,
					sizeof(unsigned int), GFP_KERNEL);
		if (!preuv_tb) {
			HPT_LOG("Failed to allocate preuv_tb\n");
			preuv_tb_num = 0;
			goto skip_preuv_init;
		}

		for (int i = 0; i < preuv_tb_num; i++) {
			for (int k = 0; k < hpt_max_level; k++) {
				memset(buf, 0, sizeof(buf));
				ret = snprintf(buf, sizeof(buf), "lv%d-soc-preuv-tb%d", k + 1, i);
				if (ret < 0)
					HPT_LOG("%s:%d: snprintf error %d\n", __func__, __LINE__, ret);
				num = of_property_count_u32_elems(np, buf);
				if (num == total_entries) {
					ret = of_property_read_u32_array(np, buf,
							&preuv_tb[i * hpt_max_level * total_entries +
							k * total_entries], num);
					if (ret) {
						HPT_LOG("Failed to read %s\n", buf);
						preuv_tb_num = 0;
						goto skip_preuv_init;
					}
#ifdef HPT_VERBOSE_LOG_ENABLED
					for (int m = 0; m < total_entries; m++)
						HPT_LOG_VERBOSE("PREUV TABLE %d LV%d preuv_tb[%d] = %d\n",
								i, k + 1, m, preuv_tb[i * hpt_max_level *
								total_entries + k * total_entries + m]);
#endif
				} else {
					HPT_LOG("%s count mismatch or not found: expected %d, got %d\n",
						buf, total_entries, num);
					preuv_tb_num = 0;
					goto skip_preuv_init;
				}
			}
		}

		/* Allocate working buffer for current preuv levels in legacy mode */
		preuv_lv = devm_kcalloc(&pdev->dev, total_entries * hpt_max_level,
					sizeof(unsigned int), GFP_KERNEL);
		if (!preuv_lv) {
			HPT_LOG("Failed to allocate preuv_lv\n");
			preuv_tb_num = 0;
			goto skip_preuv_init;
		}

		/* Initialize working buffer with first table (table 0) for legacy mode */
		memcpy(preuv_lv, preuv_tb,
			sizeof(unsigned int) * hpt_max_level * total_entries);
		preuv_tb_idx = 0;
		HPT_LOG("Legacy preuv tables initialized: %d table(s)\n", preuv_tb_num);
	}

skip_preuv_init:

	/* Read aging configuration */
	num = of_property_count_u32_elems(np, "preuv-aging-threshold");
	if (num > 0) {
		/* N thresholds = N+1 aging stages */
		hpt.aging_max_stage = num;

		/* Allocate aging threshold array */
		hpt.aging_thd = devm_kcalloc(&pdev->dev, num,
						sizeof(int), GFP_KERNEL);
		if (!hpt.aging_thd) {
			HPT_LOG("Failed to allocate hpt.aging_thd\n");
			hpt.aging_max_stage = 0;
			goto skip_aging_init;
		}

		ret = of_property_read_u32_array(np, "preuv-aging-threshold",
						(u32 *)hpt.aging_thd, num);
		if (ret) {
			HPT_LOG("Failed to read preuv-aging-threshold\n");
			hpt.aging_max_stage = 0;
			goto skip_aging_init;
		}

#ifdef HPT_VERBOSE_LOG_ENABLED
		for (int i = 0; i < num; i++)
			HPT_LOG_VERBOSE("hpt.aging_thd[%d] = %d\n",
					i, hpt.aging_thd[i]);
#endif

		/* Allocate 1D array for aging level offsets: [temp_stage * (aging_max_stage + 1) + aging_stage] */
		aging_level = devm_kcalloc(&pdev->dev,
						(hpt.aging_max_stage + 1) * (temp_count + 1),
					sizeof(unsigned int), GFP_KERNEL);
		if (!aging_level) {
			HPT_LOG("Failed to allocate aging_level\n");
			hpt.aging_max_stage = 0;
			goto skip_aging_init;
		}

		/* Read aging level offsets for each temperature stage */
		for (int i = 0; i <= temp_count; i++) {
			memset(buf, 0, sizeof(buf));
			ret = snprintf(buf, sizeof(buf), "preuv-aging-level-t%d", i);
			if (ret < 0) {
				HPT_LOG("%s:%d: snprintf error %d\n", __func__, __LINE__, ret);
				continue;
			}

			ret = of_property_read_u32_array(np, buf,
						&aging_level[(hpt.aging_max_stage + 1) * i],
						hpt.aging_max_stage + 1);
			if (ret) {
				HPT_LOG("Failed to read %s, ret=%d\n", buf, ret);
				hpt.aging_max_stage = 0;
				goto skip_aging_init;
			}

#ifdef HPT_VERBOSE_LOG_ENABLED
			for (int j = 0; j < hpt.aging_max_stage + 1; j++)
				HPT_LOG_VERBOSE("aging_level[temp=%d][aging=%d] = %d\n",
						i, j, aging_level[(hpt.aging_max_stage + 1) * i + j]);
#endif
		}

		HPT_LOG("Aging config: %d stages, %d temp stages\n",
			hpt.aging_max_stage + 1, temp_count + 1);
		hpt.aging_cur_stage = 0;
	} else {
		HPT_LOG_VERBOSE("preuv-aging-threshold not found, aging disabled\n");
		hpt.aging_max_stage = 0;
	}

skip_aging_init:
	return 0;
}

int get_hpt_mbrain_data_v2(struct hpt_mbrain_data_v2 *data)
{
	struct xpu_dbg_t dbg_data;
	unsigned long long duration_unit = 3846; /* 38.46 ns */
	unsigned int  duration_us_factor = 100000;
	u64 dur;
	int i;

	memset(&dbg_data, 0, sizeof(dbg_data));

	data->oc_support_level = hpt_max_level;

	if (cpu_dbg_base){
		get_xpu_debug_info(&dbg_data);
		data->oc_count[0] = dbg_data.cpu_cluster_cnt[0];
		data->oc_duration_us[0] = dbg_data.cpu_cluster_th_t[0];
	} else if (spbm_csram_base){
		for (i = 0; i < hpt_max_level; i++){
			data->oc_count[i] = reg_read(spbm_csram_base + SPBM_PREUV_CNT, i * 2);
			dur = (u64)reg_read(spbm_csram_base + SPBM_PREUV_DUR, i * 2);
			data->oc_duration_us[i] = dur * (duration_unit) / (duration_us_factor);
		}
	}

	return 0;
}
EXPORT_SYMBOL(get_hpt_mbrain_data_v2);

int register_hpt_mbrain_v2_cb(hpt_mbrain_func func_p)
{
	if (!func_p)
		return -EINVAL;

	cb_func_hpt = func_p;
	return 0;
}
EXPORT_SYMBOL(register_hpt_mbrain_v2_cb);

int unregister_hpt_mbrain_v2_cb(void)
{
	cb_func_hpt = NULL;
	return 0;
}
EXPORT_SYMBOL(unregister_hpt_mbrain_v2_cb);

static int mt_hpt_ctrl_proc_show(struct seq_file *m, void *v)
{
	unsigned int reg = 0;

	if (hpt_ctrl){
		reg = reg_read(hpt_ctrl, 0);
		seq_printf(m, "hpt_ctrl: 0x%x\n", reg);
	} else if (hpt_ctrl_base) {
		reg = reg_read(hpt_ctrl_base, HPT_CTRL);
		seq_printf(m, "hpt_ctrl: 0x%x\n", reg);
	}
	if (hpt_status_base){
		reg = reg_read(hpt_status_base, 0);
		seq_printf(m, "hpt_status: 0x%x\n", reg);
	}
	return 0;
}

static ssize_t mt_hpt_ctrl_proc_write
(struct file *file, const char __user *buffer, size_t count, loff_t *data)
{
	char desc[64], cmd[21];
	unsigned int len = 0, val = 0, current_val;

	len = (count < (sizeof(desc) - 1)) ? count : (sizeof(desc) - 1);
	if (copy_from_user(desc, buffer, len))
		return 0;
	desc[len] = '\0';

	if (sscanf(desc, "%20s %2u", cmd, &val) != 2) {
		pr_notice("parameter number not correct\n");

		return -EPERM;
	}

	if (strncmp(cmd, "ctrl", 4))
		return -EINVAL;

	if (val <= hpt_enable_num) {
		if (hpt_ctrl){
			current_val = reg_read(hpt_ctrl, 0);
			val = (current_val & ~hpt_enable_num) | (val & hpt_enable_num);
			reg_write(hpt_ctrl, 0, val);
		} else if (hpt_ctrl_base) {
			current_val = reg_read(hpt_ctrl_base, HPT_CTRL);
			val = (current_val & ~hpt_enable_num) | (val & hpt_enable_num);
			reg_write(hpt_ctrl_base, HPT_CTRL_SET, val);
			val = ~val;
			reg_write(hpt_ctrl_base, HPT_CTRL_CLR, val);
		}
	} else
		HPT_LOG("hpt ctrl should be less than %d\n", hpt_enable_num);

	return count;
}

static int mt_hpt_sf_setting_proc_show(struct seq_file *m, void *v)
{
	unsigned int val;

	if (cpu_sf_cluster_num == 0 || cpu_limit_freq_tcm)
		return 0;

	for (int i = 0; i < cpu_sf_cluster_num; i++) {
		val = reg_read(cpu_dbg_base, i * 4);
		val = val & 0x7;
		seq_printf (m, "CPU cluster %u SF: %u\n", i, val);
	}

	val  = hpt_read_sram(LV1_HPT_APU_LIMIT_FREQ);
	seq_printf(m, "APU limit freq: %u\n", val);

	return 0;
}

static ssize_t mt_hpt_sf_setting_proc_write
(struct file *file, const char __user *buffer, size_t count, loff_t *data)
{
	char desc[64];
	char xpu_type[13];
	unsigned int sf, len = 0;

	len = (count < (sizeof(desc) - 1)) ? count : (sizeof(desc) - 1);

	if (copy_from_user(desc, buffer, len))
		return 0;

	desc[len] = '\0';

	if (sscanf(desc, "%12s %1u", xpu_type, &sf) != 2) {
		pr_notice("parameter number not correct\n");
		return -EPERM;
	}

	if (cpu_sf_cluster_num == 0 || cpu_limit_freq_tcm)
		return 0;

	if (strcmp(xpu_type, "CPU_cluster0") == 0) {
		if (sf <= MAX_SF_VALUE && cpu_sf_cluster_num >= 1)
			reg_write(cpu_sf_tcm, 0, sf);
	} else if (strcmp(xpu_type, "CPU_cluster1") == 0) {
		if (sf <= MAX_SF_VALUE && cpu_sf_cluster_num >= 2)
			reg_write(cpu_sf_tcm, 1, sf);
	} else if (strcmp(xpu_type, "CPU_cluster2") == 0) {
		if (sf <= MAX_SF_VALUE && cpu_sf_cluster_num >= 3)
			reg_write(cpu_sf_tcm, 2, sf);
	} else if (strcmp(xpu_type, "APU") == 0) {
		hpt_write_sram (sf, LV1_HPT_APU_LIMIT_FREQ);
	} else {
		HPT_LOG("Invalid CPU type\n");
		return -EPERM;
	}

	return count;
}

static int mt_switch_cpu_freq_tb_proc_show(struct seq_file *m, void *v)
{
	if (freq_tb_num != 0)
		seq_printf(m, "CPU freq table: %u\n", cpu_freq_tb_idx);
	else
		seq_puts(m, "switch CPU freq table not support\n");
	return 0;
}

static ssize_t mt_switch_cpu_freq_tb_proc_write(struct file *file, const char __user *buffer, size_t count,
			loff_t *data)
{
	char desc[64], cmd[21];
	unsigned int len = 0, table_idx = 0;
	struct xpu_hpt_priv *hpt_info_p;
	int i;
	unsigned int total_entries = (hpt.temp_max_stage + 1) * (hpt.soc_max_stage + 1);

	len = (count < (sizeof(desc) - 1)) ? count : (sizeof(desc) - 1);
	if (copy_from_user(desc, buffer, len))
		return -EFAULT;
	desc[len] = '\0';

	if (freq_tb_num == 0)
		return -EINVAL;

	if (sscanf(desc, "%20s %2u", cmd, &table_idx) != 2) {
		pr_notice("parameter number not correct\n");
		return -EPERM;
	}

	if (strncmp(cmd, "cpu_freq_tb", 11) != 0)
		return -EINVAL;

	if (table_idx >= freq_tb_num) {
		HPT_LOG("Invalid table index %u\n", table_idx);
		return -EINVAL;
	}

	mutex_lock(&cpu_freq_lock);
	for (i = 0; i < CPU_CLUSTER; i++) {
		hpt_info_p = &cpu_hpt_info[i];
		memcpy(hpt_info_p->freq_limit,
			&cpu_freq_limit[table_idx * (CPU_CLUSTER * hpt_max_level * total_entries) +
			i * hpt_max_level * total_entries],
			sizeof(unsigned int) * hpt_max_level * total_entries);
	}
	cpu_freq_tb_idx = table_idx;
	mutex_unlock(&cpu_freq_lock);

	update_limit_freq();
	/*debug*/
	for (i = 0; i < CPU_CLUSTER; i++) {
		hpt_info_p = &cpu_hpt_info[i];
		for (int j = 0; j < hpt_max_level * total_entries; j++)
			HPT_LOG("cpu cluster [%d][%d] = %d\n", i, j, hpt_info_p->freq_limit[j]);
	}

	return count;
}

static int mt_switch_gpu_freq_tb_proc_show(struct seq_file *m, void *v)
{
	if (freq_tb_num != 0)
		seq_printf(m, "GPU freq table: %u\n", gpu_freq_tb_idx);
	else
		seq_puts(m, "switch GPU freq table not support\n");
	return 0;
}

static ssize_t mt_switch_gpu_freq_tb_proc_write(struct file *file, const char __user *buffer, size_t count,
			loff_t *data)
{
	char desc[64], cmd[21];
	unsigned int len = 0, table_idx = 0;
	unsigned int total_entries = (hpt.temp_max_stage + 1) * (hpt.soc_max_stage + 1);

	len = (count < (sizeof(desc) - 1)) ? count : (sizeof(desc) - 1);
	if (copy_from_user(desc, buffer, len))
		return -EFAULT;
	desc[len] = '\0';

	if (freq_tb_num == 0)
		return -EINVAL;

	if (sscanf(desc, "%20s %2u", cmd, &table_idx) != 2) {
		pr_notice("parameter number not correct\n");
		return -EPERM;
	}

	if (strncmp(cmd, "gpu_freq_tb", 11) != 0)
		return -EINVAL;

	if (table_idx >= freq_tb_num) {
		HPT_LOG("Invalid table index %u\n", table_idx);
		return -EINVAL;
	}

	mutex_lock(&gpu_freq_lock);
	memcpy(gpu_hpt_info.freq_limit,
		&gpu_freq_limit[table_idx * hpt_max_level * total_entries],
		sizeof(unsigned int) * hpt_max_level * total_entries);
	gpu_freq_tb_idx = table_idx;
	mutex_unlock(&gpu_freq_lock);



	update_limit_freq();
	/*debug*/
	for (int i = 0; i < hpt_max_level * total_entries; i++){
		HPT_LOG("gpu_freq_limit[%d] = %d\n", i, gpu_hpt_info.freq_limit[i]);
	}
	return count;
}

static int mt_switch_apu_freq_tb_proc_show(struct seq_file *m, void *v)
{
	if (freq_tb_num != 0)
		seq_printf(m, "APU freq table: %u\n", apu_freq_tb_idx);
	else
		seq_puts(m, "switch APU freq table not support\n");
	return 0;
}

static ssize_t mt_switch_apu_freq_tb_proc_write(struct file *file, const char __user *buffer, size_t count,
			loff_t *data)
{
	char desc[64], cmd[21];
	unsigned int len = 0, table_idx = 0;
	unsigned int total_entries = (hpt.temp_max_stage + 1) * (hpt.soc_max_stage + 1);

	len = (count < (sizeof(desc) - 1)) ? count : (sizeof(desc) - 1);
	if (copy_from_user(desc, buffer, len))
		return -EFAULT;
	desc[len] = '\0';

	if (freq_tb_num == 0)
		return -EINVAL;

	if (sscanf(desc, "%20s %2u", cmd, &table_idx) != 2) {
		pr_notice("parameter number not correct\n");
		return -EPERM;
	}

	if (strncmp(cmd, "apu_freq_tb", 11) != 0)
		return -EINVAL;

	if (table_idx >= freq_tb_num) {
		HPT_LOG("Invalid table index %u\n", table_idx);
		return -EINVAL;
	}

	mutex_lock(&apu_freq_lock);
	memcpy(apu_hpt_info.freq_limit,
		&apu_freq_limit[table_idx * hpt_max_level * total_entries],
		sizeof(unsigned int) * hpt_max_level * total_entries);
	apu_freq_tb_idx = table_idx;
	mutex_unlock(&apu_freq_lock);

	update_limit_freq();
	/*debug*/
	for (int i = 0; i < hpt_max_level * total_entries; i++){
		HPT_LOG("apu_freq_limit[%d] = %d\n", i, apu_hpt_info.freq_limit[i]);
	}
	return count;
}

static int mt_switch_preuv_tb_proc_show(struct seq_file *m, void *v)
{
	mutex_lock(&preuv_lock);
		if (preuv_tb_num != 0)
		seq_printf(m, "preuv table: %u\n", preuv_tb_idx);
	else
		seq_puts(m, "switch preuv table not support\n");
	mutex_unlock(&preuv_lock);

	return 0;
}

static ssize_t mt_switch_preuv_tb_proc_write(struct file *file, const char __user *buffer, size_t count,
			loff_t *data)
{
	char desc[64], cmd[21];
	unsigned int len = 0, table_idx = 0;
	unsigned int total_entries = (hpt.temp_max_stage + 1) * (hpt.soc_max_stage + 1);

	len = (count < (sizeof(desc) - 1)) ? count : (sizeof(desc) - 1);
	if (copy_from_user(desc, buffer, len))
		return -EFAULT;
	desc[len] = '\0';

	if (preuv_tb_num == 0)
		return -EINVAL;

	if (sscanf(desc, "%20s %2u", cmd, &table_idx) != 2) {
		pr_notice("parameter number not correct\n");
		return -EPERM;
	}

	if (strncmp(cmd, "preuv_tb", 8) != 0)
		return -EINVAL;

	if (table_idx >= preuv_tb_num) {
		pr_notice("Invalid table index %u\n", table_idx);
		return -EINVAL;
	}

	mutex_lock(&preuv_lock);
	if (pmic_preuv_source == 1) {
		/* Copy selected table from storage to working buffers for PMIC source */
		memcpy(preuv_trigger_lv,
			&preuv_trigger_tb[table_idx * hpt_max_level * total_entries],
			sizeof(unsigned int) * hpt_max_level * total_entries);
		memcpy(preuv_release_lv,
			&preuv_release_tb[table_idx * hpt_max_level * total_entries],
			sizeof(unsigned int) * hpt_max_level * total_entries);
	} else {
		/* Legacy single level table */
		memcpy(preuv_lv,
			&preuv_tb[table_idx * hpt_max_level * total_entries],
			sizeof(unsigned int) * hpt_max_level * total_entries);
	}
	preuv_tb_idx = table_idx;
	mutex_unlock(&preuv_lock);

	/* Update aging stage and apply new thresholds */
	hpt.aging_cur_stage = get_preuv_aging_stage();
	HPT_LOG("Switch preuv table to %d, current aging_stage=%d\n", table_idx, hpt.aging_cur_stage);

	update_preuv();

	return count;
}

static int mt_hpt_freq_setting_proc_show(struct seq_file *m, void *v)
{
	unsigned int val;
	int i, j;

	if (cpu_sf_cluster_num != 0 && !cpu_limit_freq_tcm)
		return 0;

	for (i = 0; i < hpt_max_level; i++){
		for (j = 0; j < CPU_CLUSTER; j++) {
			val = reg_read(cpu_limit_freq_tcm, (i * CPU_CLUSTER + j));
			seq_printf (m, "%s%d LV%d limit freq: %u\n", cpu_hpt_info[j].freq_limit_name,
				cpu_freq_tb_idx, i + 1, val);
		}
		seq_printf(m, "%s%d LV%d limit freq: %u\n", gpu_hpt_info.freq_limit_name, gpu_freq_tb_idx, i + 1,
			gpu_hpt_info.freq_limit[i * (hpt.temp_max_stage + 1) * (hpt.soc_max_stage + 1) +
			(hpt.soc_max_stage + 1) * hpt.temp_cur_stage + hpt.soc_cur_stage]);
		val = hpt_read_sram(LV1_HPT_APU_LIMIT_FREQ + i);
		seq_printf(m, "%s%d LV%d limit freq: %u\n", apu_hpt_info.freq_limit_name, apu_freq_tb_idx, i + 1, val);
	}

	return 0;
}

static ssize_t mt_hpt_freq_setting_proc_write
(struct file *file, const char __user *buffer, size_t count, loff_t *data)
{
	char desc[64];
	char xpu_type[13];
	unsigned int hpt_level, freq, len = 0;

	len = (count < (sizeof(desc) - 1)) ? count : (sizeof(desc) - 1);

	if (copy_from_user(desc, buffer, len))
		return 0;

	desc[len] = '\0';

	if (sscanf(desc, "%12s %1u %10u", xpu_type, &hpt_level, &freq) != 3) {
		pr_notice("parameter number not correct\n");
		return -EPERM;
	}

	if (cpu_sf_cluster_num != 0 && !cpu_limit_freq_tcm)
		return 0;

	if (strcmp(xpu_type, "BCPU") == 0) {
		if (hpt_level == 0 || hpt_level > hpt_max_level)
			return -EPERM;
		reg_write(cpu_limit_freq_tcm, 0 + ((hpt_level - 1) * CPU_CLUSTER), freq);
	} else if (strcmp(xpu_type, "MCPU") == 0) {
		if (hpt_level == 0 || hpt_level > hpt_max_level)
			return -EPERM;
		reg_write(cpu_limit_freq_tcm, 1 + ((hpt_level - 1) * CPU_CLUSTER), freq);
	} else if (strcmp(xpu_type, "LCPU") == 0) {
		if (hpt_level == 0 || hpt_level > hpt_max_level)
			return -EPERM;
		reg_write(cpu_limit_freq_tcm, 2 + ((hpt_level - 1) * CPU_CLUSTER), freq);
	} else if (strcmp(xpu_type, "DSU") == 0) {
		if (hpt_level == 0 || hpt_level > hpt_max_level)
			return -EPERM;
		reg_write(cpu_limit_freq_tcm, 3 + ((hpt_level - 1) * CPU_CLUSTER), freq);
	} else if (strcmp(xpu_type, "CME") == 0) {
		if (hpt_level == 0 || hpt_level > hpt_max_level)
			return -EPERM;
		reg_write(cpu_limit_freq_tcm, 4 + ((hpt_level - 1) * CPU_CLUSTER), freq);
	} else if (strcmp(xpu_type, "GPU") == 0){
		if (hpt_level == 0 || hpt_level > hpt_max_level)
			return -EPERM;
		gpufreq_set_mfgsys_config(gpu_preuv_config_id(hpt_level - 1), freq);
	} else if (strcmp(xpu_type, "APU") == 0){
		if (hpt_level == 0 || hpt_level > hpt_max_level)
			return -EPERM;
		hpt_write_sram(freq, LV1_HPT_APU_LIMIT_FREQ + (hpt_level - 1));
	} else {
		HPT_LOG("Invalid CPU type\n");
		return -EPERM;
	}

	return count;
}

static int mt_hpt_preuv_setting_proc_show(struct seq_file *m, void *v)
{
	u8 lvl = 0;
	unsigned int trigger_volt, release_volt;

	if (pmic_preuv_source == 1) {
		/* PMIC source */
		seq_puts(m, "pre-UVLO Source: PMIC\n");
		for (int i = 0; i < hpt_max_level; i++){
			if (lvsys_get_hwpt_thd(HWPT_LVSYS1 + i, &release_volt, &trigger_volt) == 0)
				seq_printf(m, "HWPT LV%d: trigger_lv = %u, release_lv = %u\n",
					i + 1, trigger_volt, release_volt);
		}

	} else {
		/* Charger source */
		seq_puts(m, "pre-UVLO Source: Charger\n");
		if (lbat_get_preuv_lvl(&lvl) == 0)
			seq_printf(m, "Current preuv level: %u\n", lvl);
		else
			seq_puts(m, "Failed to get current preuv level\n");
	}

	return 0;
}

static ssize_t mt_hpt_preuv_setting_proc_write
(struct file *file, const char __user *buffer, size_t count, loff_t *data)
{
	char desc[64], cmd[21];
	unsigned int len = 0;
	unsigned int preuv_level = 0, trigger_volt = 0, release_volt = 0;
	int ret = 0;

	len = (count < (sizeof(desc) - 1)) ? count : (sizeof(desc) - 1);
	if (copy_from_user(desc, buffer, len))
		return 0;
	desc[len] = '\0';

	if (pmic_preuv_source == 1) {
		if (sscanf(desc, "%20s %1u %4u %4u", cmd, &preuv_level, &trigger_volt, &release_volt) != 4) {
			HPT_LOG("parameter number not correct\n");
			return -EPERM;
		}

		if (strncmp(cmd, "hpt_volt", 8))
			return -EINVAL;

		if (preuv_level == 0 || preuv_level > hpt_max_level) {
			HPT_LOG("preuv_lv %u out of range\n", preuv_level);
			return -EINVAL;
		}

		if (trigger_volt > 3500 || release_volt > 3600) {
			HPT_LOG("Invalid trigger volt(%u) or release volt(%u)\n",
				trigger_volt, release_volt);
			return -EINVAL;
		}

		if (trigger_volt >= release_volt) {
			HPT_LOG("Invalid volt: trigger(%u) must be < release(%u)\n",
				trigger_volt, release_volt);
			return -EINVAL;
		}

		HPT_LOG("Setting PMIC Pre-UVLO: level=%u, trigger=%u, release=%u\n",
			preuv_level, trigger_volt, release_volt);

		ret = lvsys_set_hwpt_thd(HWPT_LVSYS1 + preuv_level - 1, release_volt, trigger_volt);
		if (ret){
			HPT_LOG("Failed to set PMIC Pre-UVLO");
			return ret;
		}
		return count;

	} else {
		/* Charger source: need 2 parameters (cmd, preuv_level) */
		if (sscanf(desc, "%20s %2u", cmd, &preuv_level) != 2) {
			HPT_LOG("parameter number not correct\n");
			return -EPERM;
		}

		if (strncmp(cmd, "hpt_volt", 8))
			return -EINVAL;

		if (preuv_level > 5) {
			HPT_LOG("preuv_lv %u out of range\n", preuv_level);
			return -EINVAL;
		}

		ret = lbat_set_preuv_lvl(preuv_level);
		if (ret)
			HPT_LOG("Failed to set charger pre-UVLO level, ret=%d\n", ret);
		else
			HPT_LOG("Set charger pre-UVLO level=%u, ret=%d\n", preuv_level, ret);

	}

	return count;
}

static int mt_stop_update_bat_info_proc_show(struct seq_file *m, void *v)
{
	if (stop_update_bat_info)
		seq_printf(m, "stop = %d, temp and vol stage will not update\n", stop_update_bat_info);
	else
		seq_printf(m, "stop = %d, temp and vol stage will update\n", stop_update_bat_info);
	return 0;
}

static ssize_t mt_stop_update_bat_info_proc_write
(struct file *file, const char __user *buffer, size_t count, loff_t *data)
{
	char desc[64], cmd[21];
	unsigned int len = 0, val = 0;

	len = (count < (sizeof(desc) - 1)) ? count : (sizeof(desc) - 1);
	if (copy_from_user(desc, buffer, len))
		return 0;
	desc[len] = '\0';

	if (sscanf(desc, "%20s %1u", cmd, &val) != 2) {
		pr_notice("parameter number not correct\n");
		return -EPERM;
	}

	if (strncmp(cmd, "stop", 4))
		return -EINVAL;

	stop_update_bat_info = val;

	return count;
}

static int mt_hpt_trace_enable_proc_show(struct seq_file *m, void *v)
{
	seq_printf(m, "HPT trace: %s\n",
		   hpt_trace_enable ? "ENABLED" : "DISABLED");
	seq_printf(m, "Trace interval: %u ms\n", hpt_trace_interval_ms);
	return 0;
}

static ssize_t mt_hpt_trace_enable_proc_write
(struct file *file, const char __user *buffer, size_t count, loff_t *data)
{
	char desc[64], cmd[21];
	unsigned int len = 0, val = 0;

	len = (count < (sizeof(desc) - 1)) ? count : (sizeof(desc) - 1);
	if (copy_from_user(desc, buffer, len))
		return 0;
	desc[len] = '\0';

	if (sscanf(desc, "%20s %1u", cmd, &val) != 2)
		return -EPERM;

	if (strncmp(cmd, "enable", 6))
		return -EINVAL;

	if (val != 0 && val != 1)
		return -EINVAL;

	/* Stop timer if disabling */
	if (!val && hpt_trace_enable) {
		hpt_trace_enable = 0;
		hrtimer_cancel(&hpt_trace_timer);
		pr_info("HPT trace disabled\n");
	}
	/* Start timer if enabling */
	else if (val && !hpt_trace_enable) {
		hpt_trace_enable = 1;
		hrtimer_start(&hpt_trace_timer,
			      ms_to_ktime(hpt_trace_interval_ms),
			      HRTIMER_MODE_REL);
		pr_info("HPT trace enabled (interval: %u ms)\n",
			hpt_trace_interval_ms);
	}

	return count;
}

static int mt_hpt_trace_interval_proc_show(struct seq_file *m, void *v)
{
	seq_printf(m, "Current interval: %u ms\n", hpt_trace_interval_ms);
	return 0;
}

static ssize_t mt_hpt_trace_interval_proc_write
(struct file *file, const char __user *buffer, size_t count, loff_t *data)
{
	char desc[64], cmd[21];
	unsigned int len = 0, val = 0;
	int was_enabled;

	len = (count < (sizeof(desc) - 1)) ? count : (sizeof(desc) - 1);
	if (copy_from_user(desc, buffer, len))
		return 0;
	desc[len] = '\0';

	if (sscanf(desc, "%20s %10u", cmd, &val) != 2)
		return -EPERM;

	if (strncmp(cmd, "interval", 8))
		return -EINVAL;

	if (val < HPT_TRACE_MIN_INTERVAL_MS || val > HPT_TRACE_MAX_INTERVAL_MS) {
		pr_notice("Invalid interval: %u ms\n", val);
		return -EINVAL;
	}

	/* Restart timer with new interval if currently enabled */
	was_enabled = hpt_trace_enable;
	if (was_enabled) {
		hpt_trace_enable = 0;
		hrtimer_cancel(&hpt_trace_timer);
	}

	hpt_trace_interval_ms = val;

	if (was_enabled) {
		hpt_trace_enable = 1;
		hrtimer_start(&hpt_trace_timer,
			      ms_to_ktime(hpt_trace_interval_ms),
			      HRTIMER_MODE_REL);
		pr_info("HPT trace interval updated to %u ms\n", hpt_trace_interval_ms);
	}

	return count;
}

static int mt_xpu_dbg_dump_proc_show(struct seq_file *m, void *v)
{
	struct xpu_dbg_t dbg_data;
	unsigned long long duration_unit = 3846; /* 38.46 ns */
	unsigned int  duration_us_factor = 100000;
	int i;
	unsigned int cnt;
	u64 dur;

	if (cpu_dbg_base){
		get_xpu_debug_info(&dbg_data);
		for (int i = 0; i < cpu_sf_cluster_num; i++) {
			seq_printf(m,"cpu_cluster%u [cnt:%u len:%u sf:%u]",
			i, dbg_data.cpu_cluster_cnt[i], dbg_data.cpu_cluster_th_t[i], dbg_data.cpu_cluster_sf[i]);
		}
		seq_printf(m, " APU [sf:%u]\n", dbg_data.apu_limit_freq);
	} else if (spbm_csram_base){
		for (i = 0; i < hpt_max_level; i++){
			cnt = reg_read(spbm_csram_base + SPBM_PREUV_CNT, i * 2);
			dur = (u64)reg_read(spbm_csram_base + SPBM_PREUV_DUR, i * 2);
			dur = dur * (duration_unit) / (duration_us_factor);
			seq_printf(m, "hpt_level [%d]: cnt[%u], dur[%llu] ", i + 1, cnt, dur);
		}
		seq_puts(m, "\n");
	}

	return 0;
}

static int mt_pt_version_proc_show(struct seq_file *m, void *v)
{
	if (pt_version)
		seq_printf(m, "PT version: %s\n", pt_version);
	else
		seq_puts(m, "PT version: Not available\n");
	return 0;
}

#define PROC_FOPS_RW(name)						\
static int mt_ ## name ## _proc_open(struct inode *inode, struct file *file)\
{									\
	return single_open(file, mt_ ## name ## _proc_show, pde_data(inode));\
}									\
static const struct proc_ops mt_ ## name ## _proc_fops = {	\
	.proc_open		= mt_ ## name ## _proc_open,			\
	.proc_read		= seq_read,					\
	.proc_lseek		= seq_lseek,					\
	.proc_release		= single_release,				\
	.proc_write		= mt_ ## name ## _proc_write,			\
}

#define PROC_FOPS_RO(name)						\
static int mt_ ## name ## _proc_open(struct inode *inode, struct file *file)\
{									\
	return single_open(file, mt_ ## name ## _proc_show, pde_data(inode));\
}									\
static const struct proc_ops mt_ ## name ## _proc_fops = {	\
	.proc_open		= mt_ ## name ## _proc_open,		\
	.proc_read		= seq_read,				\
	.proc_lseek		= seq_lseek,				\
	.proc_release	= single_release,			\
}

#define PROC_ENTRY(name)	{__stringify(name), &mt_ ## name ## _proc_fops}

PROC_FOPS_RW(hpt_ctrl);
PROC_FOPS_RW(hpt_sf_setting);
PROC_FOPS_RW(hpt_preuv_setting);
PROC_FOPS_RO(xpu_dbg_dump);
PROC_FOPS_RW(hpt_freq_setting);
PROC_FOPS_RO(pt_version);
PROC_FOPS_RW(switch_cpu_freq_tb);
PROC_FOPS_RW(switch_gpu_freq_tb);
PROC_FOPS_RW(switch_apu_freq_tb);
PROC_FOPS_RW(switch_preuv_tb);
PROC_FOPS_RW(stop_update_bat_info);
PROC_FOPS_RW(hpt_trace_enable);
PROC_FOPS_RW(hpt_trace_interval);

static int mt_hpt_create_procfs(void)
{
	struct proc_dir_entry *dir = NULL;
	int i;

	struct pentry {
		const char *name;
		const struct proc_ops *fops;
	};

	const struct pentry entries[] = {
		PROC_ENTRY(hpt_ctrl),
		PROC_ENTRY(hpt_sf_setting),
		PROC_ENTRY(hpt_preuv_setting),
		PROC_ENTRY(xpu_dbg_dump),
		PROC_ENTRY(hpt_freq_setting),
		PROC_ENTRY(pt_version),
		PROC_ENTRY(switch_cpu_freq_tb),
		PROC_ENTRY(switch_gpu_freq_tb),
		PROC_ENTRY(switch_apu_freq_tb),
		PROC_ENTRY(switch_preuv_tb),
		PROC_ENTRY(stop_update_bat_info),
		PROC_ENTRY(hpt_trace_enable),
		PROC_ENTRY(hpt_trace_interval),
	};

	dir = proc_mkdir("hpt", NULL);

	if (!dir) {
		HPT_LOG("fail to create /proc/hpt @ %s()\n", __func__);
		return -ENOMEM;
	}

	for (i = 0; i < ARRAY_SIZE(entries); i++) {
		if (!proc_create(entries[i].name, 0660, dir, entries[i].fops))
			HPT_LOG("@%s: create /proc/hpt/%s failed\n", __func__,
				    entries[i].name);
	}

	return 0;
}

static int hw_power_throttling_probe(struct platform_device *pdev)
{
	bool is_e1 = false;
	int ret;
	size_t len;
	struct chipid *chip_id;
	struct device_node *np = pdev->dev.of_node, *es_np, *e1_np, *node;
	struct nvmem_cell *cell;
	u32 *nvmem_buf, value;

	cell = nvmem_cell_get(&pdev->dev, efuse_field);
	if (!IS_ERR(cell)) {
		nvmem_buf = (u32 *)nvmem_cell_read(cell, &len);
		nvmem_cell_put(cell);
		if (!IS_ERR(nvmem_buf)) {
			value = *nvmem_buf;
			HPT_LOG("fab_value = %u", value);

			node = of_find_node_by_path("/chosen");
			if (!node)
				node = of_find_node_by_path("/chosen@0");

			if (node) {
				chip_id = (struct chipid *)of_get_property(node, "atag,chipid", NULL);
				if (!chip_id)
					HPT_LOG("could not found atag,chipid in chosen\n");
				else if (!chip_id->sw_ver)
					is_e1 = true;
			} else
				HPT_LOG("chosen node not found in device tree\n");

			if (is_e1) {
				e1_np = of_find_compatible_node(NULL, NULL, "mediatek,e1-hw-power-throttling");
				if (e1_np != NULL){
					pdev->dev.of_node = e1_np;
					np = e1_np;
				} else
					HPT_LOG("e1_np is NULL");
			} else if (value == 0) {
				es_np = of_find_compatible_node(NULL, NULL, "mediatek,es-hw-power-throttling");
				if (es_np != NULL){
					pdev->dev.of_node = es_np;
					np = es_np;
				} else
					HPT_LOG("es_np is NULL");
			}
			kfree(nvmem_buf);
		} else
			HPT_LOG ("get fab_info failed");
	}

	hpt_sram_base       = hpt_iomap_byname(&pdev->dev, np, "hpt_sram");
	if (!hpt_sram_base) {
		dev_notice(&pdev->dev, "hpt_sram missing, abort\n");
		return -ENODEV;
	}

	hpt_ctrl_base = hpt_iomap_byname(&pdev->dev, np, "hpt_ctrl_base");

	hpt_ctrl = hpt_iomap_byname(&pdev->dev, np, "hpt_ctrl");

	cpu_dbg_base = hpt_iomap_byname(&pdev->dev, np, "cpu_dbg");

	hpt_status_base = hpt_iomap_byname(&pdev->dev, np, "hpt_status_base");

	spbm_csram_base = hpt_iomap_byname(&pdev->dev, np, "spbm_csram_base");

	cpu_limit_freq_tcm = hpt_iomap_byname(&pdev->dev, np, "cpu_limit_freq_tcm");

	cpu_sf_tcm = hpt_iomap_byname(&pdev->dev, np, "cpu_sf_tcm_base");

	INIT_WORK(&hpt.bat_work, bat_handler);

	read_hpt_dts(pdev);

	hpt_nb.notifier_call = hpt_psy_event;

	ret = power_supply_reg_notifier(&hpt_nb);
	if (ret) {
		dev_notice(&pdev->dev, "power_supply_reg_notifier fail\n");
		return ret;
	}

	mt_hpt_create_procfs();

	INIT_DELAYED_WORK(&hpt_dbg_work, hpt_print_dbg_log);

	schedule_delayed_work(&hpt_dbg_work, LOG_DURATION);

	/* Initialize trace timer */
	hrtimer_setup(&hpt_trace_timer, hpt_trace_timer_callback, CLOCK_MONOTONIC, HRTIMER_MODE_REL);
	hpt_trace_enable = 0;  /* Disabled by default */

	hpt.hpt_drv_done = 1;
	return 0;
}

static const struct of_device_id hw_power_throttling_of_match[] = {
	{ .compatible = "mediatek,hw-power-throttling", },
	{},
};

MODULE_DEVICE_TABLE(of, hw_power_throttling_of_match);

static struct platform_driver hw_power_throttling_driver = {
	.probe = hw_power_throttling_probe,
	.driver = {
		.name = "mtk_hw_power_throttling",
		.of_match_table = hw_power_throttling_of_match,
	},
};

module_platform_driver(hw_power_throttling_driver);
MODULE_AUTHOR("Yujen Chen");
MODULE_DESCRIPTION("MTK HW power throttling");
MODULE_LICENSE("GPL");
