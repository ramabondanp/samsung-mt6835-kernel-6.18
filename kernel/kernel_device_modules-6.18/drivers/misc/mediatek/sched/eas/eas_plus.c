// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2019 MediaTek Inc.
 */
#include <linux/math64.h>
#include <linux/module.h>
#include <linux/sched/cputime.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <sched/sched.h>
#include "util/cpu_util.h"
#include <sugov/cpufreq.h>
#include <linux/sort.h>
#include "common.h"
#include "sched_hook_ctrl.h"
#if IS_ENABLED(CONFIG_MTK_GEARLESS_SUPPORT)
#include "mtk_energy_model/v3/energy_model.h"
#else
#include "mtk_energy_model/v1/energy_model.h"
#endif
#include "eas_plus.h"
#include "eas/shortcut/compress.h"
#include "eas_trace.h"
#if IS_ENABLED(CONFIG_MTK_THERMAL_INTERFACE)
#include <thermal_interface.h>
#endif
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
#include "vip.h"
#endif
#if IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
#include "group.h"
#include "flt_cal.h"
#endif

#include <mt-plat/mtk_irq_mon.h>
#include "arch.h"

#include "balance.h"

#include "hal_cpu.h"
#include "tas/tas.h"
#include "sched_knob_ctrl.h"

MODULE_LICENSE("GPL");

#ifndef CONFIG_RT_SOFTIRQ_AWARE_SCHED
DEFINE_PER_CPU(__u32, active_softirqs);
#endif

/* DPTv2 SWPM sysctl helper functions*/
void init_swpm_pwr_coef_by_gear(int mode, unsigned int gear_id)
{
	if (init_swpm_pwr_coef_by_gear_hook)
		init_swpm_pwr_coef_by_gear_hook(mode, gear_id);
}
EXPORT_SYMBOL_GPL(init_swpm_pwr_coef_by_gear);

void set_swpm_pwr_coef(unsigned int gear_id, unsigned int *vals, unsigned int vals_size)
{
	if (set_swpm_pwr_coef_hook)
		set_swpm_pwr_coef_hook(gear_id, vals, vals_size);
}
EXPORT_SYMBOL_GPL(set_swpm_pwr_coef);

void get_swpm_pwr_coef(unsigned int gear_id, unsigned int *vals, unsigned int vals_size)
{
	if (get_swpm_pwr_coef_hook)
		get_swpm_pwr_coef_hook(gear_id, vals, vals_size);
}
EXPORT_SYMBOL_GPL(get_swpm_pwr_coef);

struct cpumask __cpu_pause_mask;
EXPORT_SYMBOL(__cpu_pause_mask);

struct perf_domain *find_pd(struct perf_domain *pd, int cpu)
{
	while (pd) {
		if (cpumask_test_cpu(cpu, perf_domain_span(pd)))
			return pd;

		pd = pd->next;
	}

	return NULL;
}

inline bool check_has_overutilize_cpu(struct cpumask *grp)
{

	int cpu;

	for_each_cpu(cpu, grp) {
		if (cpu_rq(cpu)->nr_running >= 2 && /*要修改*/
			!fits_capacity(mtk_cpu_util_cfs(cpu), capacity_of(cpu),
				get_adaptive_margin(cpu)))
			return true;
	}
	return false;
}

/* modified from kmainline cpu_overutilized() */
static bool mtk_cpu_overutilized(int cpu)
{
	int cpu_overutilized_disable = cpu_overutilized_disable_get();
	int cluster_id = topology_cluster_id(cpu);
	struct cpumask *clustered_cpus = get_gear_cpumask(cluster_id);
	unsigned long sum_util = 0, sum_cap = 0;
	bool ret = false;
	int i = 0;

	if (cpu_overutilized_disable)
		goto done;

	if ((cpumask_weight(clustered_cpus) == 1 && cluster_id == get_sys_max_cap_cluster()))
		goto done;

	if (is_dpt_v2_support()) {
		for_each_cpu_and(i, clustered_cpus, cpu_active_mask) {
			unsigned long cpu_util = 0, coef1_util = 0, coef2_util = 0;

			sum_util += mtk_cpu_util_cfs_dpt_v2(i, &cpu_util, &coef1_util, &coef2_util);
			sum_cap += dpt_v2_local_capacity_all_util_of(i);
		}
	} else {
		for_each_cpu_and(i, clustered_cpus, cpu_active_mask) {
			sum_util += mtk_cpu_util_cfs(i);
			sum_cap += capacity_of(i);
		}
	}

	ret = !fits_capacity(sum_util, sum_cap, get_adaptive_margin(cpu));

done:
	if (trace_sched_cpu_overutilized_enabled())
		trace_sched_cpu_overutilized(
			cpu_overutilized_disable, cpu, clustered_cpus, sum_util, sum_cap, ret);

	return ret;
}

void hook_cpu_overutilized(void *data, int cpu, int *overutilized)
{
	if (!get_eas_hook())
		return;

	*overutilized = mtk_cpu_overutilized(cpu);
}

/* modified from kmainline is_rd_overutilized() */
bool mtk_is_rd_overutilized(struct root_domain *rd)
{
	return READ_ONCE(rd->overutilized);
}

/* modified from kmainline set_rd_overutilized() */
static void mtk_set_rd_overutilized(struct root_domain *rd, bool flag)
{
	WRITE_ONCE(rd->overutilized, flag);
	trace_sched_overutilized_tp(rd, flag);
}

/* modified from kmainline check_update_overutilized_status() */
void mtk_check_update_overutilized_status(bool is_rd_overutilized, struct rq *rq)
{
	if (is_rd_overutilized && !mtk_cpu_overutilized(rq->cpu))
		mtk_set_rd_overutilized(rq->rd, 0);

}

#if IS_ENABLED(CONFIG_MTK_THERMAL_AWARE_SCHEDULING)
int thermal_headroom[MAX_NR_CPUS];
unsigned int thermal_headroom_cpu_order[MAX_NR_CPUS];
unsigned long next_update_thermal;
static DEFINE_SPINLOCK(thermal_headroom_lock);

void get_thermal_headroom_cpu_order(unsigned int *order)
{
	spin_lock(&thermal_headroom_lock);
	memcpy(order, thermal_headroom_cpu_order, MAX_NR_CPUS * sizeof(unsigned int));
	spin_unlock(&thermal_headroom_lock);
}

static int cmp_thermal_headroom_desc(const void *a, const void *b)
{
	unsigned int cpu_a = *(unsigned int *)a;
	unsigned int cpu_b = *(unsigned int *)b;

	if (thermal_headroom[cpu_a] > thermal_headroom[cpu_b])
		return -1;
	else if (thermal_headroom[cpu_a] < thermal_headroom[cpu_b])
		return 1;
	else
		return 0;
}

static void update_thermal_headroom(void)
{
	int cpu;
	unsigned long tmp_mask = 1UL << THERMAL_HEADROOM;
	struct cpu_thermal_info tmp_info = {0};

	if (!(thermal_aware_enable_get() & BIT(THERMAL_HEADROOM)))
		return;

	if (spin_trylock(&thermal_headroom_lock)) {
		if (time_before(jiffies, next_update_thermal)) {
			spin_unlock(&thermal_headroom_lock);
			return;
		}

		for (cpu = 0; cpu < MAX_NR_CPUS; cpu++) {
			hal_cpu_get_thermal_info(HW_INFO_CPU, cpu, tmp_mask, &tmp_info);
			thermal_headroom[cpu] = tmp_info.headroom;
			thermal_headroom_cpu_order[cpu] = cpu;
		}
		sort(thermal_headroom_cpu_order, MAX_NR_CPUS,
			sizeof(unsigned int), cmp_thermal_headroom_desc, NULL);

		next_update_thermal = jiffies + thermal_headroom_interval_tick;

		if (trace_sched_next_update_thermal_headroom_enabled())
			trace_sched_next_update_thermal_headroom(jiffies, next_update_thermal);

		spin_unlock(&thermal_headroom_lock);
	}
}
#endif /* CONFIG_MTK_THERMAL_AWARE_SCHEDULING */

/* eenv unused? */
unsigned long pd_get_util_cpufreq(struct energy_env *eenv, struct cpumask *pd_cpus,
		unsigned long max_util, unsigned long allowed_cpu_cap, unsigned long scale_cpu)
{
	unsigned long  freq = 0, arch_max_freq __maybe_unused = 0;

#if IS_ENABLED(CONFIG_NONLINEAR_FREQ_CTL)
	mtk_map_util_freq(NULL, max_util, pd_cpus, &freq, eenv->wl_cpu);
#else
	arch_max_freq = pd_get_opp_freq(cpumask_first(pd_cpus), 0);
	max_util = map_util_perf(max_util);
	max_util = min(max_util, allowed_cpu_cap);
	freq = map_util_freq(max_util, arch_max_freq, scale_cpu);
#endif

	/* final freq aware outside min_freq ctrl*/
	freq = max(freq, per_cpu(min_freq, cpumask_first(pd_cpus)));

	return freq;
}
EXPORT_SYMBOL_GPL(pd_get_util_cpufreq);

static inline
int pd_get_efficient_state_opp(int cpu,	unsigned long freq, int wl)
{
	int opp = -1;

#if IS_ENABLED(CONFIG_MTK_OPP_CAP_INFO)
	opp = pd_freq2opp(cpu, freq, false, wl);
#else
	int i;
	struct em_perf_state *ps;
	struct em_perf_domain *empd;

	empd = em_cpu_get(cpu);
	if (!empd)
		return opp;

	/*
	 * Find the lowest performance state of the Energy Model above the
	 * requested frequency.
	 */
	for (i = 0; i < empd->nr_perf_states; i++) {
		ps = &empd->table[i];
		if (ps->frequency >= freq)
			break;
	}

	i = min(i, pd->nr_perf_states - 1);
	opp = empd->nr_perf_states - i - 1;
#endif

	return opp;
}

DEFINE_PER_CPU(cpumask_var_t, em_energy_mask);

static inline
unsigned long estimate_energy(int pid, int opp, unsigned long sum_util,
		struct energy_env *eenv, unsigned long scale_cpu,
		unsigned long freq, unsigned long extern_volt, unsigned long max_util,
		int candidate_cpu, unsigned int dpt_v2_sratio, dpt_v2_cap_params_struct dpt_v2_cap_params,
		struct cpumask *eas_pd_cpus, unsigned int eas_pd_fcpu)
{
	int cpu, this_cpu, wl = 0;
	unsigned long cap;
#if IS_ENABLED(CONFIG_MTK_OPP_CAP_INFO)
	unsigned long freq_legacy;
#else
	struct em_perf_state *ps;
#endif
	struct em_perf_domain *empd;
	unsigned long energy = 0;
	int *cpu_temp = eenv->cpu_temp;
	struct cpumask *epd_cpus = eas_pd_cpus;
	unsigned int mtk_em, get_lkg;
	unsigned long output[MAX_NR_CPUS + 6] = {0};
	unsigned long data[5] = {0};
	struct cpumask *cpus = this_cpu_cpumask_var_ptr(em_energy_mask);

	this_cpu = cpu = eas_pd_fcpu;

	empd = em_cpu_get(eas_pd_fcpu);
	if (!empd)
		goto out;

#if IS_ENABLED(CONFIG_MTK_OPP_CAP_INFO)
	if(eenv->dpt_v2_support)
		cap = 1024 * (unsigned long)pd_opp2freq(candidate_cpu, opp, false, 0) / get_cpu_max_freq(cpu);
	else
		cap = pd_opp2cap(cpu, opp, false, eenv->wl_cpu);
#else
	ps = &empd->table[empd->nr_perf_states - 1];
	cap = freq * scale_cpu / ps->frequency;
#endif

#if IS_ENABLED(CONFIG_MTK_OPP_CAP_INFO)
	mtk_em = 1;
#else
	mtk_em = 0;
	ps = &empd->table[empd->nr_perf_states - opp - 1];
	output[2] = ps->cost;
#endif

#if IS_ENABLED(CONFIG_MTK_LEAKAGE_AWARE_TEMP)
	get_lkg = 1;
#else
	get_lkg = 0;
#endif

	cpumask_and(cpus, epd_cpus, cpu_online_mask);

	data[0] = sum_util;
	data[1] = extern_volt;
	data[2] = cap;
	data[3] = scale_cpu;
	data[4] = eenv->dpt_v2_support;

	energy = get_cpu_power(pid, mtk_em, get_lkg, false, eenv->wl_cpu,
		eenv->val_s, false, DPT_CALL_MTK_EM_CPU_ENERGY,
		candidate_cpu, cpu_temp, opp, cpus->bits[0],
		data, output, empd, freq, max_util,
		eenv->dpt_v2_swpm_support, dpt_v2_sratio, dpt_v2_cap_params);

	if (get_lkg) {
		for_each_cpu_and(cpu, epd_cpus, cpu_online_mask) {
			if (trace_sched_leakage_enabled())
				trace_sched_leakage(cpu, opp, output[5], cpu_temp[cpu],
					output[cpu + 6], output[1], sum_util, output[3]);
		}
	}

out:
#if IS_ENABLED(CONFIG_MTK_OPP_CAP_INFO)
	wl = eenv->wl_cpu;

	/* for pd_opp_capacity is scaled based on maximum scale 1024, so cost = pwr_eff * 1024 */
	if (trace_sched_em_cpu_energy_enabled()) {
		freq_legacy = pd_get_opp_freq_legacy(this_cpu, pd_get_freq_opp_legacy(this_cpu,
											freq));
		trace_sched_em_cpu_energy(wl, opp, freq_legacy, "pwr_eff", output[2], sum_util,
			scale_cpu, output[0], output[1], output[4], extern_volt, cap);
	}
#else
	if (trace_sched_em_cpu_energy_enabled())
		trace_sched_em_cpu_energy(wl, opp, freq, "ps->cost", output[2], sum_util,
			scale_cpu, output[0], output[1], output[4], extern_volt, cap);
#endif

	return energy;
}

/**
 * em_cpu_energy() - Estimates the energy consumed by the CPUs of a
		performance domain
 * @pd		: performance domain for which energy has to be estimated
 * @max_util	: highest utilization among CPUs of the domain
 * @sum_util	: sum of the utilization of all CPUs in the domain
 *
 * This function must be used only for CPU devices. There is no validation,
 * i.e. if the EM is a CPU type and has cpumask allocated. It is called from
 * the scheduler code quite frequently and that is why there is not checks.
 *
 * Return: the sum of the energy consumed by the CPUs of the domain assuming
 * a capacity state satisfying the max utilization of the domain.
 */
unsigned long mtk_em_cpu_energy(int pid, unsigned long epd_freq, unsigned long sum_util,
		unsigned long scale_cpu, struct energy_env *eenv,
		unsigned long extern_volt, unsigned long max_util,
		int candidate_cpu, unsigned int dpt_v2_sratio, dpt_v2_cap_params_struct dpt_v2_cap_params,
		struct cpumask *eas_pd_cpus, unsigned int eas_pd_fcpu)
{
	unsigned long freq;
	int epd_fcpu, opp = -1;
	struct cpumask *epd_cpus = eas_pd_cpus;

	if (!sum_util)
		return 0;

	/*
	 * In order to predict the performance state, map the utilization of
	 * the most utilized CPU of the performance domain to a requested
	 * frequency, like schedutil.
	 */
	epd_fcpu = cpumask_first(epd_cpus);
	freq = max(epd_freq, per_cpu(min_freq, epd_fcpu));

	opp = pd_get_efficient_state_opp(epd_fcpu, freq, eenv->wl_cpu);

	/*
	 * The capacity of a CPU in the domain at the performance state (ps)
	 * can be computed as:
	 *
	 *             ps->freq * scale_cpu
	 *   ps->cap = --------------------                          (1)
	 *                 cpu_max_freq
	 *
	 * So, ignoring the costs of idle states (which are not available in
	 * the EM), the energy consumed by this CPU at that performance state
	 * is estimated as:
	 *
	 *             ps->power * cpu_util
	 *   cpu_nrg = --------------------                          (2)
	 *                   ps->cap
	 *
	 * since 'cpu_util / ps->cap' represents its percentage of busy time.
	 *
	 *   NOTE: Although the result of this computation actually is in
	 *         units of power, it can be manipulated as an energy value
	 *         over a scheduling period, since it is assumed to be
	 *         constant during that interval.
	 *
	 * By injecting (1) in (2), 'cpu_nrg' can be re-expressed as a product
	 * of two terms:
	 *
	 *             ps->power * cpu_max_freq   cpu_util
	 *   cpu_nrg = ------------------------ * ---------          (3)
	 *                    ps->freq            scale_cpu
	 *
	 * The first term is static, and is stored in the em_perf_state struct
	 * as 'ps->cost'.
	 *
	 * Since all CPUs of the domain have the same micro-architecture, they
	 * share the same 'ps->cost', and the same CPU capacity. Hence, the
	 * total energy of the domain (which is the simple sum of the energy of
	 * all of its CPUs) can be factorized as:
	 *
	 *            ps->cost * \Sum cpu_util
	 *   pd_nrg = ------------------------                       (4)
	 *                  scale_cpu
	 */
	return estimate_energy(pid, opp, sum_util, eenv, scale_cpu, freq, extern_volt,
			max_util, candidate_cpu, dpt_v2_sratio, dpt_v2_cap_params,
			eas_pd_cpus, eas_pd_fcpu);
}

#define OFFS_THERMAL_LIMIT_S 0x1208
#define THERMAL_INFO_SIZE 200

static void __iomem *sram_base_addr;
static struct eas_info eas_node;

int init_sram_info(void)
{
	struct device_node *dvfs_node;
	struct platform_device *pdev_temp;
	struct resource *csram_res;

	// first try to read sram_base_addr from cpuhvfs
	dvfs_node = of_find_node_by_name(NULL, "cpuhvfs");
	if (dvfs_node != NULL) {
		pdev_temp = of_find_device_by_node(dvfs_node);
		if (pdev_temp == NULL) {
			pr_info("failed to find pdev @ %s\n", __func__);
			return -EINVAL;
		}

		csram_res = platform_get_resource(pdev_temp, IORESOURCE_MEM, 1);

		if (csram_res)
			sram_base_addr =
				ioremap(csram_res->start + OFFS_THERMAL_LIMIT_S, THERMAL_INFO_SIZE);
		else {
			pr_info("%s can't get resource\n", __func__);
			return -ENODEV;
		}

		if (!sram_base_addr) {
			pr_info("Remap thermal info failed in cpuhvfs node\n");

			return -EIO;
		}
	} else {
		pr_info("failed to find node @ %s, try to read eas-info from dts.\n", __func__);
		// second try to read sram_base_addr from eas-info
		parse_eas_data(&eas_node);
		if (eas_node.available) {
			sram_base_addr = ioremap(eas_node.csram_base + eas_node.offs_thermal_limit_s,
						THERMAL_INFO_SIZE);
			if (!sram_base_addr) {
				pr_info("Remap thermal info failed in eas-info node\n");
				return -EIO;
			}
		}
	}

	return 0;
}

#if IS_ENABLED(CONFIG_MTK_THERMAL_INTERFACE)
inline void update_thermal_pressure_capacity(bool update_all, int this_cpu)
{
	unsigned int cpu;
	unsigned long max_capacity, thermal_max_capacity;
	unsigned long last_th_pressure, th_pressure;
	unsigned int freq_thermal, last_th_freq;
	int wl = get_curr_wl(), r_o = is_dpt_v2_support() ? 1 : 0;
	unsigned gear_id, this_gear_id = topology_cluster_id(this_cpu);
	unsigned long tmp_mask = 1UL << THERMAL_FREQUENCY;
	struct cpu_thermal_info tmp_info = {0};

	for_each_cpu_wrap(cpu, cpu_possible_mask, this_cpu) {
		gear_id = topology_cluster_id(cpu);
		if (!update_all && (gear_id != this_gear_id))
			continue;

		hal_cpu_get_thermal_info(HW_INFO_CPU, cpu, tmp_mask, &tmp_info);
		freq_thermal = tmp_info.frequency;

		last_th_freq = READ_ONCE(per_cpu(thermal_freq, cpu));
		trace_sched_frequency_limits(cpu, freq_thermal);

		thermal_max_capacity = pd_freq2util(cpu, freq_thermal, true, wl, NULL, r_o);
		max_capacity = pd_opp2cap(cpu, 0, true, wl);
		th_pressure = max_capacity - thermal_max_capacity;
		last_th_pressure = READ_ONCE(per_cpu(hw_pressure, cpu));

		if (trace_sched_update_thermal_pressure_capacity_enabled())
			trace_sched_update_thermal_pressure_capacity(cpu,
				th_pressure, max_capacity, thermal_max_capacity, wl);

		if (th_pressure == last_th_pressure && freq_thermal == last_th_freq)
			continue;

		WRITE_ONCE(per_cpu(hw_pressure, cpu), th_pressure);
		WRITE_ONCE(per_cpu(thermal_freq, cpu), freq_thermal);
	}
}
#endif

void mtk_tick_entry(void *data, struct rq *rq)
{
	unsigned int this_cpu = cpu_of(rq);
	bool sbb_trigger, is_cpu_to_update_thermal = false, update_all __maybe_unused = true;
	u64 idle_time, wall_time, cpu_utilize;
	struct sbb_cpu_data *sbb_data = per_cpu(sbb, rq->cpu);
	if (!get_eas_hook())
		return;

	if (!get_eas_hook())
		return;

	irq_log_store();

	if (!get_init_driver_after_vendor_init_done())
		init_driver_after_vendor_init();

#if IS_ENABLED(CONFIG_MTK_GEARLESS_SUPPORT)
	if (is_wl_support())
		update_wl_tbl(this_cpu, &is_cpu_to_update_thermal);
#endif // CONFIG_MTK_GEARLESS_SUPPORT

	shortcut_compress_update(get_em_wl());

	sbb_trigger = is_sbb_trigger(rq);

	if (sbb_trigger) {
		if (sbb_data->tick_start) {
			idle_time = get_cpu_idle_time(rq->cpu, &wall_time, 1);

			cpu_utilize = 100 - (100 * (idle_time -
				sbb_data->idle_time)) /
				(wall_time - sbb_data->wall_time);

			sbb_data->idle_time = idle_time;
			sbb_data->wall_time = wall_time;

			if (cpu_utilize >=
				get_sbb_active_ratio_gear(topology_cluster_id(this_cpu))) {
				sbb_data->active = 1;

				sbb_data->boost_factor =
				min_t(u32, sbb_data->boost_factor * 2, 4);

				sbb_data->cpu_utilize = cpu_utilize;
			} else {
				sbb_data->active = 0;
				sbb_data->boost_factor = 1;
			}
		} else {
			sbb_data->active = 0;
			sbb_data->tick_start = 1;
			sbb_data->boost_factor = 1;
		}
	} else {
		sbb_data->active = 0;
		sbb_data->tick_start = 0;
		sbb_data->boost_factor = 1;
	}

	/* Check who should update thermal pressure.
	 * if WL or DPT is on, the CPU which update WL or DPT should update thermal for all CPUs.
	 * if both are off, the first CPU of the pd should update thermal for pd CPUs.
	 */
#if IS_ENABLED(CONFIG_MTK_GEARLESS_SUPPORT)
	if (!is_wl_support() && !DPT_TURN_ON)
#else
	if (!DPT_TURN_ON)
#endif
		update_all = false;
	else if (!is_cpu_to_update_thermal)
		return;

#if IS_ENABLED(CONFIG_MTK_THERMAL_AWARE_SCHEDULING)
	update_thermal_headroom();
#endif

#if IS_ENABLED(CONFIG_MTK_THERMAL_INTERFACE)
	irq_log_store();
	update_thermal_pressure_capacity(update_all, this_cpu);
	irq_log_store();
#endif

	tas_sched_tick();
	irq_log_store();
}

/*
 * Enable/Disable honoring sync flag in energy-aware wakeups
 */
unsigned int sched_sync_hint_enable = 1;
void set_wake_sync(unsigned int sync)
{
	sched_sync_hint_enable = sync;
}
EXPORT_SYMBOL_GPL(set_wake_sync);

unsigned int get_wake_sync(void)
{
	return sched_sync_hint_enable;
}
EXPORT_SYMBOL_GPL(get_wake_sync);

void mtk_set_wake_flags(void *data, int *wake_flags, unsigned int *mode)
{
	if (!get_eas_hook())
		return;

	if (!sched_sync_hint_enable)
		*wake_flags &= ~WF_SYNC;
}

unsigned int new_idle_balance_interval_ns  =  1000000;
unsigned int thermal_headroom_interval_tick =  1;
unsigned int many_heavy_task_interval_tick =  1;

void set_newly_idle_balance_interval_us(unsigned int interval_us)
{
	new_idle_balance_interval_ns = interval_us * 1000;

	if (trace_sched_newly_idle_balance_interval_enabled())
		trace_sched_newly_idle_balance_interval(interval_us);
}
EXPORT_SYMBOL_GPL(set_newly_idle_balance_interval_us);

unsigned int get_newly_idle_balance_interval_us(void)
{
	return new_idle_balance_interval_ns / 1000;
}
EXPORT_SYMBOL_GPL(get_newly_idle_balance_interval_us);

void set_get_thermal_headroom_interval_tick(unsigned int tick)
{
	thermal_headroom_interval_tick = tick;

	if (trace_sched_headroom_interval_tick_enabled())
		trace_sched_headroom_interval_tick(tick);
}
EXPORT_SYMBOL_GPL(set_get_thermal_headroom_interval_tick);

unsigned int get_thermal_headroom_interval_tick(void)
{
	return thermal_headroom_interval_tick;
}
EXPORT_SYMBOL_GPL(get_thermal_headroom_interval_tick);

unsigned long next_update_sys_heavy;   /* in jiffy units */
atomic_t system_in_many_heavy_tasks = ATOMIC_INIT(0);

void hook_sched_tick(void *data, struct rq *rq)
{
	if (!get_eas_hook())
		return;

	unsigned long now = jiffies;
	unsigned long old = READ_ONCE(next_update_sys_heavy);
	unsigned long new;

	if (time_before(now, old))
		goto skip;

	new = now + many_heavy_task_interval_tick;
	if (cmpxchg(&next_update_sys_heavy, old, new) != old)
		goto skip;

	atomic_set(&system_in_many_heavy_tasks, system_has_many_heavy_task());

skip:
	if (rq->curr->policy == SCHED_NORMAL)
		check_for_migration(rq->curr);
}

static inline bool mtk_is_fair_pushable_task(struct task_struct *p, int cpu)
{
	int src_capacity;

	if (p->se.sched_delayed)
		return false;

	if (p->nr_cpus_allowed == 1)
		return false;

	if (is_task_latency_sensitive(p))
		return true;

	src_capacity = arch_scale_cpu_capacity(cpu);
	if (!task_fits_capacity(p, src_capacity, cpu, get_adaptive_margin(cpu)))
		return true;

	return false;
}

static void mtk_sched_account_entity_enqueue(struct rq *rq, struct task_struct *p)
{
	int cpu = cpu_of(rq);
	struct vip_rq *vip_rq = &per_cpu(vrq, cpu);
	struct mtk_task *mts = (struct mtk_task *)android_task_vendor_data(p);

	if (mtk_is_fair_pushable_task(p,  cpu))
		list_add(&mts->pushable_node, &vip_rq->pushable_list);
}

static void mtk_sched_account_entity_dequeue(struct rq *rq, struct task_struct *p)
{
	struct mtk_task *mts = (struct mtk_task *)android_task_vendor_data(p);
	struct list_head *node = &mts->pushable_node;

	/*
	 * Exiting tasks present at module load miss both init paths.
	 * list_empty() cannot detect this: next is NULL, not self.
	 */
	if (unlikely(!node->next || !node->prev)) {
		INIT_LIST_HEAD(node);
		return;
	}

	list_del_init(node);
}

void mtk_hook_after_enqueue_task(void *data, struct rq *rq,
				struct task_struct *p, int flags)
{
	int this_cpu = smp_processor_id();
	struct sugov_rq_data *sugov_data_ptr;
	struct sugov_rq_data *sugov_data_ptr2;
	bool is_fair_task = fair_task(p);

	if (!get_eas_hook())
		return;

#if IS_ENABLED(CONFIG_MTK_SCHED_BIG_TASK_ROTATE)
	rotat_after_enqueue_task(data, rq, p);
#endif

#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
	if (is_fair_task) {
		irq_log_entry_store(vip_enqueue_task);
		vip_enqueue_task(rq, p);
		irq_log_exit_store(vip_enqueue_task);
	}
#endif

	if (is_fair_task)
		mtk_sched_account_entity_enqueue(rq, p);

#if IS_ENABLED(CONFIG_MTK_CPUFREQ_SUGOV_EXT)
	sugov_data_ptr = &per_cpu(rq_data, rq->cpu)->sugov_data;
	sugov_data_ptr2 = &per_cpu(rq_data, this_cpu)->sugov_data;
	if (READ_ONCE(sugov_data_ptr->enq_update_dsu_freq) == true
			|| READ_ONCE(sugov_data_ptr2->enq_dvfs) == true) {
		irq_log_entry_store(cpufreq_update_util);
		cpufreq_update_util(rq, 0);
		irq_log_exit_store(cpufreq_update_util);

		WRITE_ONCE(sugov_data_ptr2->enq_dvfs, false);
	}
	WRITE_ONCE(sugov_data_ptr->enq_ing, false);
#endif

	if (trace_sched_eevdf_enabled()) {
		if (p && p->prio > 99)
			trace_sched_eevdf(rq->cpu, p, flags, AFTER_ENQUEUE_TASK);
	}
}

void mtk_hook_after_dequeue_task(void *data, struct rq *rq,
				struct task_struct *p, int flags, bool *dequeue_task_result)
{
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
	vip_dequeue_task(rq, p);
#endif

	mtk_sched_account_entity_dequeue(rq, p);

	if (trace_sched_eevdf_enabled()) {
		if (p && p->prio > 99)
			trace_sched_eevdf(rq->cpu, p, flags, AFTER_DEQUEUE_TASK);
	}
}

void hook_enqueue_task_fair(void *data, struct rq *rq,
				struct task_struct *p, int flags)
{
	if (trace_sched_eevdf_enabled()) {
		if (p && p->prio > 99)
			trace_sched_eevdf(rq->cpu, p, flags, ENQUEUE_TASK_FAIR);
	}
}

void hook_dequeue_task_fair(void *data, struct rq *rq,
				struct task_struct *p, int flags)
{
	if (trace_sched_eevdf_enabled()) {
		if (p && p->prio > 99)
			trace_sched_eevdf(rq->cpu, p, flags, DEQUEUE_TASK_FAIR);
	}
}

#if IS_ENABLED(CONFIG_MTK_OPP_CAP_INFO) && IS_ENABLED(CONFIG_MTK_GEARLESS_SUPPORT)
static inline
unsigned long aligned_freq_to_legacy_freq(int cpu, unsigned long freq)
{
	return pd_get_opp_freq_legacy(cpu, pd_get_freq_opp_legacy(cpu, freq));
}

__always_inline
unsigned long calc_pwr_eff(int wl, int cpu, unsigned long cpu_util, int *val_s, int dpt_v2_support, dpt_v2_cap_params_struct dpt_v2_cap_params)
{
	int opp;
	unsigned long static_pwr_eff, pwr_eff;
	int util = 0;
	int cap;
	int pd_pwr_eff;
	int unused_debug[6];

	if (dpt_v2_support) {
		int swpm_vars[11];

		swpm_vars[7] = sched_dpt_v2_swpm_mode_get();
		swpm_vars[8] = 100 - 100 * dpt_v2_cap_params.cpu_util_local / dpt_v2_cap_params.total_util_local;

		if (sched_dpt_v2_swpm_mode_get() == 2 && get_cpu_power_scaling_factor_hook) {
			get_cpu_power_scaling_factor_hook(cpu, &per_cpu(__dpt_rq, cpu).util_cfs.power_scaling_factor);
			swpm_vars[2] = per_cpu(__dpt_rq, cpu).util_cfs.power_scaling_factor;
		}

		dpt_v2_cap_params.cpu_util_local = dpt_v2_cap_params.cpu_util_local == 0 ? 1 : dpt_v2_cap_params.cpu_util_local;
		opp = dpt_v2_linear_local_cap2opp_hook(cpu, false, util);
		pd_pwr_eff = dpt_v2_opp2pwr_eff_hook(cpu, opp, false, 0, swpm_vars,
			dpt_v2_cap_params.cpu_util_local, dpt_v2_cap_params.total_util_local,
			dpt_v2_cap_params.IPC_scaling_factor);
		cap = dpt_v2_opp2global_cap_hook(false, topology_cluster_id(cpu), opp,
			dpt_v2_cap_params.cpu_util_local, dpt_v2_cap_params.total_util_local,
			dpt_v2_cap_params.IPC_scaling_factor);

		if (trace_sched_dptv2_swpm_enabled())
			trace_sched_dptv2_swpm(cpu, 0, swpm_vars);
	}
	else {
		util = get_cpu_util_with_margin(cpu, cpu_util);
		opp = pd_util2opp(cpu, util, false, wl);
		pd_pwr_eff = pd_opp2pwr_eff(cpu, opp, false, wl);
		cap = pd_opp2cap(cpu, opp, false, wl);
	}

	static_pwr_eff = pd_get_opp_leakage(cpu, opp, get_cpu_temp(cpu)/1000) / cap;
	pwr_eff = pd_pwr_eff + static_pwr_eff;

	if (dpt_v2_support && trace_sched_calc_pwr_eff_dpt_v2_enabled())
		trace_sched_calc_pwr_eff_dpt_v2(cpu, cpu_util, opp, cap,
				pd_pwr_eff, static_pwr_eff, pwr_eff, unused_debug);
	else if (trace_sched_calc_pwr_eff_enabled())
		trace_sched_calc_pwr_eff(cpu, cpu_util, opp, -1, cap,
				pd_pwr_eff, static_pwr_eff, pwr_eff, -1, -1);

	return pwr_eff;
}

__always_inline
unsigned long calc_pwr_eff_v2(struct energy_env *eenv, int cpu, unsigned long max_util,
		unsigned long pd_freq, struct cpumask *cpus, unsigned long extern_volt,
		int dpt_v2_support, dpt_v2_cap_params_struct dpt_v2_cap_params)
{
	unsigned long pwr_eff;
	unsigned long output[6] = {0};
	int temp = get_cpu_temp(cpu)/1000;

	pwr_eff = get_cpu_pwr_eff(cpu, pd_freq, false, eenv->wl_cpu,
			eenv->val_s, false, DPT_CALL_CALC_PWR_EFF, temp, extern_volt, output,
			dpt_v2_support, dpt_v2_cap_params);

	if (trace_sched_calc_pwr_eff_enabled())
		trace_sched_calc_pwr_eff(cpu, max_util, (int) output[0], (int) output[5],
			(int) output[2], output[1], output[3], pwr_eff, output[4], extern_volt);

	return pwr_eff;
}

__always_inline
unsigned long shared_buck_calc_pwr_eff(struct energy_env *eenv, int dst_cpu, struct task_struct *p,
		unsigned long max_util, struct cpumask *cpus, bool is_dsu_pwr_triggered,
		unsigned long min, unsigned long max, int dpt_v2_support, dpt_v2_cap_params_struct dpt_v2_cap_params)
{
	int epd_idx = cpumask_first(cpus);
	unsigned long pwr_eff;
	unsigned long gear_max_util = -1;
	unsigned long dsu_volt = -1, pd_volt = -1, gear_volt = -1, extern_volt = -1;
	int dst_idx, vc_mode;
	unsigned long pd_freq = 0, gear_freq, scale_cpu;

	scale_cpu = arch_scale_cpu_capacity(epd_idx);

	if (eenv->dpt_v2_support)
		pd_freq = eenv_pd_max_util_dpt_v2(eenv, cpus, p, dst_cpu, &min, &max);
	else
		pd_freq = pd_get_util_cpufreq(eenv, cpus,
				max_util, eenv->pds_cpu_cap[epd_idx], scale_cpu);

	if (eenv->wl_support && is_dsu_pwr_triggered) {
		dsu_volt = update_dsu_status(eenv, false, pd_freq, epd_idx, dst_cpu);

		if (!shared_gear(eenv->gear_idx))
			dsu_volt = 0;
	} else {
		dsu_volt = 0;
	}

	if (!cpumask_equal(cpus, get_gear_cpumask(eenv->gear_idx))) {
		unsigned long vc_base_pwr_eff;
		/* dvfs Vin/Vout */
		pd_volt = pd_get_freq_volt(epd_idx, pd_freq, false, eenv->wl_cpu);

		dst_idx = (dst_cpu >= 0) ? 1 : 0;
		gear_max_util = eenv->gear_max_util[eenv->gear_idx][dst_idx];
		gear_freq = pd_get_util_cpufreq(eenv, cpus,
				gear_max_util, eenv->pds_cpu_cap[epd_idx], scale_cpu);
		gear_volt = pd_get_freq_volt(epd_idx, gear_freq, false, eenv->wl_cpu);

		if (!vc_enabled(epd_idx) || in_vc_bypass(gear_volt, pd_volt)) {
			extern_volt = max(gear_volt, dsu_volt);
			pwr_eff = calc_pwr_eff_v2(eenv, dst_cpu, max_util, pd_freq,
					cpus, extern_volt, dpt_v2_support, dpt_v2_cap_params);
			vc_mode = 1;
		} else {
			extern_volt = 0;
			pwr_eff = calc_pwr_eff_v2(eenv, dst_cpu, max_util, pd_freq,
					cpus, extern_volt, dpt_v2_support, dpt_v2_cap_params);
			pwr_eff = ((pd_volt) ? (pwr_eff * gear_volt / pd_volt) : pwr_eff);
			vc_mode = 2;
		}

		vc_base_pwr_eff= compute_vc_energy(epd_idx, vc_mode, gear_freq, gear_volt,
				pd_freq, pd_volt, pwr_eff, pd_freq2util(dst_cpu, pd_freq, true,
				eenv->wl_cpu, NULL, dpt_v2_support));
		pwr_eff += vc_base_pwr_eff;
	} else {
		extern_volt = dsu_volt;
		pwr_eff = calc_pwr_eff_v2(eenv, dst_cpu, max_util, pd_freq,
				cpus, extern_volt, dpt_v2_support, dpt_v2_cap_params);
		vc_mode = 0;
	}

	if (trace_sched_shared_buck_calc_pwr_eff_enabled())
		trace_sched_shared_buck_calc_pwr_eff(dst_cpu, epd_idx, cpus,
			eenv->wl_cpu, pwr_eff, vc_mode, gear_max_util, max_util,
			gear_volt, pd_volt, dsu_volt, extern_volt);

	return pwr_eff;
}

#else
__always_inline
unsigned long calc_pwr_eff(int wl, int cpu, unsigned long cpu_util, int *val_s, int dpt_v2_support, dpt_v2_cap_params_struct dpt_v2_cap_params)
{
	return 0;
}

__always_inline
unsigned long calc_pwr_eff_v2(struct energy_env *eenv, int cpu, unsigned long max_util,
		struct cpumask *cpus, unsigned long extern_volt, int dpt_v2_support, dpt_v2_cap_params_struct dpt_v2_cap_params)
{
	return 0;
}

__always_inline
unsigned long shared_buck_calc_pwr_eff(struct energy_env *eenv, int dst_cpu, struct task_struct *p,
		unsigned long max_util, struct cpumask *cpus, bool is_dsu_pwr_triggered,
		unsigned long min, unsigned long max, int dpt_v2_support, dpt_v2_cap_params_struct dpt_v2_cap_params)
{
	return 0;
}
#endif

#if IS_ENABLED(CONFIG_MTK_EAS)
static inline s64 entity_key(struct cfs_rq *cfs_rq, struct sched_entity *se)
{
	return (s64)(se->vruntime - cfs_rq->zero_vruntime);
}

int _entity_eligible(struct cfs_rq *cfs_rq, struct sched_entity *se);
int _entity_eligible(struct cfs_rq *cfs_rq, struct sched_entity *se)
{
	struct sched_entity *curr = cfs_rq->curr;
	s64 avg = cfs_rq->sum_w_vruntime;
	long load = cfs_rq->sum_weight;

	if (curr && curr->on_rq) {
		unsigned long weight = scale_load_down(curr->load.weight);

		avg += entity_key(cfs_rq, curr) * weight;
		load += weight;
	}

	return avg >= entity_key(cfs_rq, se) * load;
}

unsigned int dpt_v2_cw_counter[MAX_NR_CPUS] = {[0 ... MAX_NR_CPUS - 1 ] = 0};
void __iomem *dpt_v2_cw_counter_addr[MAX_NR_CPUS];
void record_task_scaling_factor(struct task_struct *prev, struct task_struct *next, int this_cpu);
void record_task_scaling_factor(struct task_struct *prev, struct task_struct *next, int this_cpu)
{
	int c, s;
	struct dpt_task_struct *dts = &((struct mtk_task *) android_task_vendor_data(prev))->dpt_task;

	if (unlikely(!dpt_v2_cw_counter_addr[0])) {
		int __cpu;

		if (!get_dpt_v2_cs_counter_addr_hook)
			return;

		for_each_possible_cpu(__cpu) {
			dpt_v2_cw_counter_addr[__cpu] = get_dpt_v2_cs_counter_addr_hook(__cpu);
			pr_info("cpu=%d addr=%p\n", __cpu, dpt_v2_cw_counter_addr[__cpu]);
		}
	}

	if (prev == next)
		return;

	get_cpu_perf_scaling_factor_hook(this_cpu, dts->perf_scaling_factor);
	get_cpu_power_scaling_factor_hook(this_cpu, &dts->power_scaling_factor);

	if ( check_cpu_perf_scaling_factor_hook )
		check_cpu_perf_scaling_factor_hook(this_cpu, dts->perf_scaling_factor);

	if ( check_cpu_power_scaling_factor_hook)
		check_cpu_power_scaling_factor_hook(this_cpu, &dts->power_scaling_factor);

	for (c = 0; c < NUM_CONVERT_TYPE; c++)
		for (s = 0; s < NUM_SCALING_TYPE; s++)
			(*dts->inv_perf_scaling_factor)[c][s] = scale_ratio(
				1 << __get_scaling_factor_shift_bit(),
				(*dts->perf_scaling_factor)[c][s]);

	dpt_v2_cw_counter[this_cpu] += 1;
	if (dpt_v2_cw_counter_addr[this_cpu])
		iowrite64(dpt_v2_cw_counter[this_cpu], dpt_v2_cw_counter_addr[this_cpu]);

	if (trace_sched_record_task_scaling_factor_enabled())
		trace_sched_record_task_scaling_factor(prev, this_cpu,
			(*dts->perf_scaling_factor)[TO_BCORE],
			(*dts->perf_scaling_factor)[BCORE2MCORE],
			(*dts->perf_scaling_factor)[BCORE2LCORE],
			dts->power_scaling_factor, dpt_v2_cw_counter[this_cpu]);
}

void mtk_sched_switch(void *data, struct task_struct *prev,
		struct task_struct *next, struct rq *rq)
{
	if (!get_eas_hook())
		return;

	if (next->pid == 0)
		per_cpu(sbb, rq->cpu)->active = 0;

	if (trace_sched_stat_vdeadline_enabled()) {
		if (prev->pid != 0 && next->pid != 0) {
			if (prev->prio > 99 && next->prio > 99) {
				trace_sched_stat_vdeadline(prev, next);
			}
		}
	}

	if (is_dpt_v2_support())
		record_task_scaling_factor(prev, next, cpu_of(rq));

#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
	vip_sched_switch(prev, next, rq);
#endif /* CONFIG_MTK_SCHED_VIP_TASK */

#if IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
	flt_android_rvh_schedule(data, prev, next, rq);
#endif
}

void mtk_update_misfit_status(void *data, struct task_struct *p, struct rq *rq, bool *need_update)
{
	unsigned long util, uclamp_min, uclamp_max, capacity, misfit_task_load = 0;
	int fits, dpt_v2_support = is_dpt_v2_support(), cpu = cpu_of(rq);
	unsigned long cpu_util_local, coef1_util_local, coef2_util_local, cpu_util_uclamped = 0;
	unsigned int cpu_est_local, coef1_est_local, coef2_est_local;

	*need_update = false;

	if (!p || p->nr_cpus_allowed == 1 ||
			(arch_scale_cpu_capacity(cpu) == p->max_allowed_capacity)) {
		rq->misfit_task_load = 0;
		return;
	}

	uclamp_min = uclamp_eff_value(p, UCLAMP_MIN);
	uclamp_max = uclamp_eff_value(p, UCLAMP_MAX);

	if (dpt_v2_support) {
		task_global_to_local_dpt_v2(cpu, p, &cpu_util_local, &coef1_util_local, &coef2_util_local, &cpu_est_local, &coef1_est_local, &coef2_est_local);
		cpu_util_local = max(cpu_util_local, cpu_est_local);
		coef1_util_local = max(coef1_util_local, coef1_est_local);
		coef2_util_local = max(coef2_util_local, coef2_est_local);
		capacity = dpt_v2_local_capacity_all_util_of(cpu);

		fits = util_fits_capacity_dpt_v2(cpu_util_local, coef1_util_local, coef2_util_local, uclamp_min, uclamp_max,
			capacity, cpu, &cpu_util_uclamped);
	}
	else {
		util = task_util_est(p);
		capacity = capacity_of(cpu);
		fits = util_fits_capacity(util, uclamp_min, uclamp_max, capacity, cpu);
	}
	if (fits > 0) {
		rq->misfit_task_load = 0;
		goto out;
	}

	/*
	 * Make sure that misfit_task_load will not be null even if
	 * task_h_load() returns 0.
	 */
	misfit_task_load = task_h_load(p);
	rq->misfit_task_load = max_t(unsigned long, misfit_task_load, 1);
	//rq->misfit_reason = MISFIT_PERF;
out:
	if (dpt_v2_support) {
		if (trace_sched_mtk_update_misfit_status_dpt_v2_enabled())
			trace_sched_mtk_update_misfit_status_dpt_v2(cpu, fits, p->pid, cpu_util_uclamped, cpu_util_local,
				coef1_util_local, coef2_util_local, uclamp_min, uclamp_max, capacity, misfit_task_load);
	}

	else if (trace_sched_mtk_update_misfit_status_enabled())
		trace_sched_mtk_update_misfit_status(cpu, fits, p->pid, util,
			uclamp_min, uclamp_max, capacity, misfit_task_load);

}
#endif /* CONFIG_MTK_EAS */

int set_util_est_ctrl(bool enable)
{
	sysctl_util_est = enable;
	return 0;
}
