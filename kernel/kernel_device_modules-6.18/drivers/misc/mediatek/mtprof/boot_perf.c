// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2025 MediaTek Inc.
 */
#include <linux/hrtimer.h>
#include <linux/io.h>
#include <linux/moduleparam.h>
#include <linux/of_platform.h>
#include <linux/of_address.h>
#include <linux/seq_buf.h>

#include <linux/trace_events.h>
//For trace events
#ifndef CREATE_TRACE_POINTS
#define CREATE_TRACE_POINTS
#endif
#include "boot_perf_trace.h"

#define TAG	"BOOT_PERF"
#define DEF_INTERVAL_MS      10
#define DEF_DURATION_MS   60000
#define DELAY_MS           5000
#define BUFFER_SIZE         512

// profiling mode
enum PFMode {
    PF_DIS = 0,
    PF_BASIC,
    PF_TRACE
};

struct perf_data {
	u8 cluster_len;
	//timer parameters
	struct hrtimer perf_hrtimer;
	ktime_t kt_period;
	u32 duration;
	bool booted;
#if IS_ENABLED(MTPROF_BOOTPERF_CINFO)
	u32 offs_addr;
	u32 cpuhvfs_len;
	u32 csram_size;
	void __iomem *csram_base;
#endif
#if IS_ENABLED(MTPROF_BOOTPERF_THINFO)
	bool tcm_mode;
	void __iomem *tsram_base;
#endif
};

static struct perf_data *g_perf;
static unsigned int prof_mode;
module_param_named(mode, prof_mode, uint, 0644);

//Common function
void mt_perf_info_init(void);
void mt_perf_info_exit(void);
static int get_cluster_num(void);
extern bool mt_boot_finish(void);

/*******************************************/
/* Reference from perf_common              */
/*******************************************/
#if IS_ENABLED(MTPROF_BOOTPERF_CINFO)
// parameters
#define OFFS_INTERFACE_TYPE         0x1124
#define OFFS_CUR_KHZ_CLUS           0x11E0
#define OFFS_CUR_KHZ_CORE           0x13A4
#define INTERFACE_MAGIC_NUM         0xABCD0001

#define csram_read(base, offs)        \
        (IS_ERR_OR_NULL(base) ? 0 : __raw_readl(base + (offs)))

static int boot_cpuhvfs_info_init(void)
{
	struct device_node *dn_c = NULL;
	struct device_node *fnp = NULL;
	struct resource csram_res;
	resource_size_t size;
	int index = -1;
	int ret = -1;

	if (!g_perf) {
		pr_info("%s:%s: Err: g_perf is NULL\n", TAG, __func__);
		goto EXIT;
	}
	// initial default value
	g_perf->csram_base = NULL;
	g_perf->offs_addr = OFFS_CUR_KHZ_CLUS;
	g_perf->cpuhvfs_len = g_perf->cluster_len;

	/* get cpuhvfs driver base address */
	dn_c = of_find_compatible_node(NULL, NULL, "mediatek,cpufreq-hybrid");

	if (!dn_c) {
		pr_info("%s: Not Support hvfs DT\n", TAG);
		goto EXIT;
	}

	index = of_property_match_string(dn_c, "reg-names", "CSRAM");
	if (index < 0) {
		pr_info("%s: Not Support CSRAM DT\n", TAG);
		goto EXIT;
	}

	if (of_address_to_resource(dn_c, index, &csram_res)) {
		pr_info("%s: fail to get csram_res addr.(index:%d)\n", TAG, index);
		goto EXIT;
	}

	size = resource_size(&csram_res);
	g_perf->csram_base = ioremap(csram_res.start, size);
	if (!g_perf->csram_base) {
		pr_err("%s: csram_base is NULL.(start:0x%llx size:%llu)\n",
				TAG, csram_res.start, size);
		goto EXIT;
	}
	g_perf->csram_size = size;

	fnp = of_find_node_by_name(NULL, "perf-tracker-info");
	if (fnp) {
		u32 para = 0;
		of_property_read_u32(fnp, "is-percore-need-to-check", &para);
		if (para) {
			u32 chk_percore_offs = 0;

			of_property_read_u32(fnp, "check-percore", &chk_percore_offs);
			if (!chk_percore_offs)
				chk_percore_offs = OFFS_INTERFACE_TYPE;

			if (csram_read(g_perf->csram_base, chk_percore_offs) == INTERFACE_MAGIC_NUM) {
				g_perf->offs_addr = OFFS_CUR_KHZ_CORE;
				g_perf->cpuhvfs_len = num_possible_cpus();
			}
		}
	}
	pr_info("%s: hvfs_info len:%d(base:0x%llx, offset:0x%x)\n",
		TAG, g_perf->cpuhvfs_len, csram_res.start, g_perf->offs_addr);

	ret = 0;
EXIT:
	if (fnp)
		of_node_put(fnp);
	if (dn_c)
		of_node_put(dn_c);
	return ret;
}

static void boot_cpuhvfs_info_release(void)
{
	if (g_perf && g_perf->csram_base) {
		iounmap(g_perf->csram_base);
		g_perf->csram_base = NULL;
	}
}

static void get_boot_cpuhvfs_info(struct seq_buf *s)
{
	int i;
	u32 offs_addr;
	u32 len;

	if (!g_perf || !g_perf->csram_base || !s) {
		return;
	}

	offs_addr = g_perf->offs_addr;
	len = g_perf->cpuhvfs_len;

	if (len > num_possible_cpus()) {
		return;
	}

	/* Validate both loop range and aggregate slot fit within mapped region */
	if ((offs_addr + (len + 1) * 4) > g_perf->csram_size) {
		pr_info("%s: csram offset out of range(offs:0x%x len:%d size:%u)\n",
			TAG, offs_addr, len, g_perf->csram_size);
		return;
	}

	for (i = 0; i < len; i++) {
		seq_buf_printf(s, "%4d ",
			(csram_read(g_perf->csram_base, offs_addr + (i * 4)) / 1000));
	}

	seq_buf_printf(s, "(%4d) ",
		(csram_read(g_perf->csram_base, offs_addr + (len * 4)) / 1000));
}
#else //IS_ENABLED(MTPROF_BOOTPERF_CINFO)
static int boot_cpuhvfs_info_init(void) {	return -1;}
static void boot_cpuhvfs_info_release(void) {}
static void get_boot_cpuhvfs_info(struct seq_buf *s) {}
#endif //IS_ENABLED(MTPROF_BOOTPERF_CINFO)

/*******************************************/
/* Reference from thermal_trace in         */
/* drivers/thermal                         */
/*******************************************/
#if IS_ENABLED(MTPROF_BOOTPERF_THINFO)

#include <thermal_interface.h>
/* Thermal function and parameters */

#define MAX_HEADROOM (100)
#define INIT_VALUE  (-274)

#define tsram_read_ext(base, offs) \
        sign_extend32(readl(base + (offs)), 31)
#define tsram_read(base, offs)          \
        (IS_ERR_OR_NULL(base) ? 0 : tsram_read_ext(base, offs))

#define TEMP_OFFSET(tcm)          \
        ((tcm) ? CPU_TEMP_TCM_OFFSET : CPU_TEMP_OFFSET )
#define HEADROOM_OFFSET(tcm)      \
        ((tcm) ? CPU_HEADROOM_TCM_OFFSET : CPU_HEADROOM_OFFSET)
#define LIMIT_FREQ_OFFSET(tcm)   \
        ((tcm) ?  CPU_LIMIT_FREQ_TCM_OFFSET : CPU_LIMIT_FREQ_OFFSET)
#define CUR_FREQ_OFFSET(tcm)      \
	      ((tcm) ? CPU_CUR_FREQ_TCM_OFFSET  : CPU_CUR_FREQ_OFFSET)

static int boot_thermal_info_init(void)
{
	struct resource tsram_res;
	struct device_node *dn_t = NULL;
	int index = -1;
	int ret = -1;

	if (!g_perf) {
		pr_info("%s:%s: Err: g_perf is NULL\n", TAG, __func__);
		return -1;
	}
	g_perf->tsram_base = NULL;
	g_perf->tcm_mode = true;

	dn_t = of_find_compatible_node(NULL, NULL, "mediatek,therm_intf");
	if (!dn_t) {
		pr_info("%s: Not Support therm_intf DT\n", TAG);
		return -1;
	}

	index = of_property_match_string(dn_t, "reg-names", "therm_cputcm");
	if (index < 0) {
		pr_debug("%s: Not Support tcm reg,try sram reg DT\n", TAG);
		index = of_property_match_string(dn_t, "reg-names", "therm_sram");
		if (index < 0) {
			pr_info("%s: Not Support sram & cputcm DT\n", TAG);
			goto EXIT;
		}
		g_perf->tcm_mode = false;
	}

	if (of_address_to_resource(dn_t, index, &tsram_res)) {
		pr_info("%s: fail to get tsram_res addr.(index:%d)\n", TAG, index);
		goto EXIT;
	}

	g_perf->tsram_base = ioremap(tsram_res.start, resource_size(&tsram_res));
	if (!g_perf->tsram_base) {
		pr_err("%s: tsram_base is NULL.(index:%d, start:0x%llx size:%llu)\n",
				TAG, index, tsram_res.start, resource_size(&tsram_res));
		goto EXIT;
	}

	pr_info("%s: Th_info base:0x%llx(TCM:%d)\n",
		TAG, tsram_res.start, g_perf->tcm_mode);

	ret = 0;
EXIT:
	of_node_put(dn_t);
	return ret;
}

static void boot_thermal_info_release(void)
{
	if (g_perf && g_perf->tsram_base) {
		iounmap(g_perf->tsram_base);
		g_perf->tsram_base = NULL;
	}
}

static void get_boot_thermal_info(struct seq_buf *s)
{
	int i;
	u32 len;
	bool mode;
	int temp = 0;
	int headroom = 0;
	unsigned int limit_f = 0;
	unsigned int cur_f = 0;

	if (!g_perf || !g_perf->tsram_base || !s) {
		return;
	}

	len = g_perf->cluster_len;
	mode = g_perf->tcm_mode;
	seq_buf_printf(s, "|C(M):");
	for (i = 0; i < len; i++) {
		limit_f = tsram_read(g_perf->tsram_base,
			LIMIT_FREQ_OFFSET(mode) + 4 * i) / 1000;

		cur_f = tsram_read(g_perf->tsram_base,
			CUR_FREQ_OFFSET(mode) + 4 * i) / 1000;

		seq_buf_printf(s, "%4d(%4d) ", cur_f, limit_f);
	}

	seq_buf_printf(s, "|T(H):");
	for_each_possible_cpu(i) {
		temp = tsram_read(g_perf->tsram_base,
			TEMP_OFFSET(mode) + 4 * i) / 1000;
		headroom = tsram_read(g_perf->tsram_base,
			HEADROOM_OFFSET(mode) + 4 * i);
		if (temp == INIT_VALUE || headroom > MAX_HEADROOM) {
			// CPU offline or invalid value
			temp = 0;
			headroom = 0;
		}
		seq_buf_printf(s, "%2d(%2d) ", temp, headroom);
	}
}
#else //IS_ENABLED(MTPROF_BOOTPERF_THINFO)
static int boot_thermal_info_init(void) { return -1; }
static void boot_thermal_info_release(void) {}
static void get_boot_thermal_info(struct seq_buf *s) {}
#endif //IS_ENABLED(MTPROF_BOOTPERF_THINFO)
/*******************************************/
/* Boot Perf common function               */
/*******************************************/
/* Get cluster number */
static int get_cluster_num(void)
{
	struct device_node *map, *cluster;
	unsigned int cluster_num = 0;

	map = of_find_node_by_path("/cpus/cpu-map");
	if (!map) {
		pr_info("Warn: No cpu-map in DT\n");
		return -1;
	}

	for_each_child_of_node(map, cluster) {
		cluster_num++;
	}
	of_node_put(map);

	if (cluster_num > num_possible_cpus()) {
		pr_info("Err: cluster num > %d \n", num_possible_cpus());
		return -1;
	}
	return cluster_num;
}

/* Get and generate trace string */
static size_t boot_perf_info_trace(char *buffer, size_t buf_size)
{
	struct seq_buf s;

	if (!buffer || buf_size == 0)
		return 0;

	seq_buf_init(&s, buffer, buf_size);

	get_boot_cpuhvfs_info(&s);
	get_boot_thermal_info(&s);

	if (seq_buf_has_overflowed(&s)) {
		pr_info("%s: buffer overflow, output truncated\n", TAG);
	}

	return seq_buf_used(&s);
}

/* hrtimter handler */
static enum hrtimer_restart bootperf_timer_handler(struct hrtimer *timer)
{
	char buffer[BUFFER_SIZE];

	if (!g_perf) {
		pr_info("%s:%s:g_perf is NULL.\n", TAG, __func__);
		return HRTIMER_NORESTART;
	}

	if (boot_perf_info_trace(buffer, sizeof(buffer)) > 0)
		trace_boot_perf_info(buffer);

	if (g_perf->duration == 0) {
		pr_info("%s:stop tracker \n",TAG);
		return HRTIMER_NORESTART;
	}

	g_perf->duration--;
	if (mt_boot_finish() && !g_perf->booted) {
		g_perf->booted = true;
		g_perf->duration = DELAY_MS/DEF_INTERVAL_MS;
		pr_info("%s: boot finish.Delay %dms to stop tracer\n", TAG, DELAY_MS);
	}
	hrtimer_forward_now(timer, g_perf->kt_period);

	return HRTIMER_RESTART;
}

/* Init & trigger timer */
static int bootperf_tracing_init(void)
{
	if (!g_perf) {
		pr_info("%s:%s: Err: g_perf is NULL\n", TAG, __func__);
		return -1;
	}

	// initial default value
	g_perf->booted = false;
	g_perf->duration = DEF_DURATION_MS/DEF_INTERVAL_MS;

	// Init sample timer
	hrtimer_setup(&g_perf->perf_hrtimer, bootperf_timer_handler, CLOCK_MONOTONIC,
			HRTIMER_MODE_REL);

	g_perf->kt_period = ktime_set(0, DEF_INTERVAL_MS*1000000); //nanoseconds
	hrtimer_start(&g_perf->perf_hrtimer, g_perf->kt_period, HRTIMER_MODE_REL);

	return 0;
}

/* release resource */
static void boot_info_deinit(void)
{
	boot_cpuhvfs_info_release();
	boot_thermal_info_release();

	if (g_perf) {
		kfree(g_perf);
		g_perf = NULL;
	}

	pr_info("%s:%s done\n", TAG, __func__);
}

/* Init boot perf */
void mt_perf_info_init(void)
{
	struct device_node *dn = NULL;
	char buffer[BUFFER_SIZE];
	u32 dn_mode = 0;
	int num = 0;
	bool state = false;
	// check module param first, than DTS.
	if (prof_mode <= PF_DIS) {
		dn = of_find_node_by_name(NULL, "bootprof");
		if (dn != NULL) {
			if (!of_property_read_u32(dn, "prof_mode", &dn_mode))
				prof_mode = dn_mode;

			of_node_put(dn);
		}
	}

	if (prof_mode <= PF_DIS || mt_boot_finish() || g_perf) {
		return;
	}

	g_perf = kmalloc(sizeof(*g_perf), GFP_KERNEL);
	if (!g_perf) {
		pr_info("%s:%s: Err: g_perf is NULL\n", TAG, __func__);
		return;
	}

	g_perf->cluster_len = 2;

	num = get_cluster_num();
	if (num > 0)
		g_perf->cluster_len = num;

	if (boot_cpuhvfs_info_init() == 0)
		state = true;

	if (boot_thermal_info_init() == 0)
		state = true;

	if (!state) {
		pr_info("%s: Not Init.\n", TAG);
		goto EXIT;
	}

	if (boot_perf_info_trace(buffer, sizeof(buffer)) > 0)
		pr_info("%s: (mod:%d,clur:%d) %s\n", TAG, prof_mode, g_perf->cluster_len, buffer);

	if (prof_mode == PF_TRACE) {
		if (bootperf_tracing_init() != 0) {
			pr_info("%s:trace init is fail\n", TAG);
			goto EXIT;
		}
		// enable event to capture early boot info
		trace_set_clr_event(NULL, "boot_perf_info", 1);
		return;
	}
EXIT:
	boot_info_deinit();

}

/* release boot perf*/
void mt_perf_info_exit(void)
{
	if (!g_perf) {
		pr_info("%s:%s: Err: g_perf is NULL\n", TAG, __func__);
		return;
	}
	hrtimer_cancel(&g_perf->perf_hrtimer);
	boot_info_deinit();

}
