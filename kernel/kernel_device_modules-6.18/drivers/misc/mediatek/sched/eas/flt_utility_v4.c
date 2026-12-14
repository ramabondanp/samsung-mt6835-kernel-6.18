// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2021 MediaTek Inc.
 */
#include <linux/init.h>
#include <linux/module.h>
#include <linux/sched.h>
#include <linux/kernel.h>
#include <linux/io.h>
#include <linux/mm.h>
#include <linux/slab.h>
#include <linux/cpumask.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/timekeeping.h>
#include <linux/energy_model.h>
#include <linux/cgroup.h>
#include <trace/hooks/sched.h>
#include <trace/hooks/cgroup.h>
#include <linux/sched/cputime.h>
#include <sched/sched.h>
#include <sugov/cpufreq.h>
#include "sched_sys_common.h"
#include "eas_plus.h"
#include "common.h"
#include "flt_init.h"
#include "flt_api.h"
#include "group.h"
#include "flt_utility_api.h"
#include "flt_cal.h"
#include "eas_trace.h"

#define CPU_NUM		8
#define RESERVED_LEN	412
#define WP_LEN		16
#define WC_LEN		16
#define WC_MASK	0xffff
#define CPU_S		(0)
#define GP_NIDS		(CPU_S + (PER_ENTRY * CPU_NUM))
#define GP_NIDWP	(GP_NIDS + (PER_ENTRY))
#define CPU_R		(GP_NIDWP + (PER_ENTRY * GROUP_ID_RECORD_MAX))
#define GP_R		(CPU_R + (PER_ENTRY * CPU_NUM))
#define GP_H		(GP_R + (PER_ENTRY * GROUP_ID_RECORD_MAX))
#define FLT_VALID	(GP_H + (PER_ENTRY * GROUP_ID_RECORD_MAX))
#define GP_RWP		(FLT_VALID + PER_ENTRY)
#define RQ_O		(GP_RWP + (PER_ENTRY * GROUP_ID_RECORD_MAX))
#define GP_MAX_NIDWP	(RQ_O + (PER_ENTRY * CPU_NUM))
#define GP_MIN_NIDWP	(GP_MAX_NIDWP + (PER_ENTRY * GROUP_ID_RECORD_MAX))
#define PER_CPUGP_NIDWP	(GP_MIN_NIDWP + (PER_ENTRY * GROUP_ID_RECORD_MAX))
#define NS_CPU		(PER_CPUGP_NIDWP + (PER_ENTRY * GROUP_ID_RECORD_MAX * CPU_NUM))
#define NS_DECAY_CPU	(NS_CPU + (PER_ENTRY * CPU_NUM))
#define NS_TB_CPU	(NS_DECAY_CPU + (PER_ENTRY * CPU_NUM))


#define AP_CPU_SETTING_ADDR (NS_TB_CPU \
					+ (PER_ENTRY * CPU_NUM)  \
					+ RESERVED_LEN)
#define AP_GP_SETTING_STA_ADDR (AP_CPU_SETTING_ADDR + (PER_ENTRY * CPU_NUM))
#define AP_FLT_CTL (AP_GP_SETTING_STA_ADDR + (PER_ENTRY * GROUP_ID_RECORD_MAX))
#define AP_WS_CTL (AP_FLT_CTL + PER_ENTRY)
#define AP_PE_CTL	(AP_WS_CTL + PER_ENTRY)
#define AP_STPCT_CTL (AP_PE_CTL + (PER_ENTRY * CPU_NUM))

#define NS_EN  0x1
#define DECAY_EN  0x2

#define CPU_DECAY_MAX	5

#define PCT_MIN		0
#define PCT_MAX		100

#define FLT_MODE4_EN 4
#define CPU_DEFAULT_STPCT PCT_MAX

#undef FLT_MODE_SEL
#define FLT_MODE_SEL FLT_MODE4_EN
#undef FLT_VER
#define FLT_VER	BIT(2)

static int FLT_FN(nid) = FLT_GP_NID;
static int FLT_FN(grp_wt) = FLT_GP_NWT;

static int FLT_FN(is_valid)(void)
{
	int res = 0;

	res = flt_get_data(FLT_VALID);
	return res;
}

static int FLT_FN(get_window_size)(void)
{
	int res = 0;

	res = flt_get_data(AP_WS_CTL);

	return res;
}

static int FLT_FN(set_window_size)(int ws)
{
	int res = 0;

	flt_update_data(ws, AP_WS_CTL);

	return res;
}

static int FLT_FN(set_mode)(u32 mode)
{
	int res = 0;

	if (mode == FLT_MODE_SEL)
		flt_update_data(FLT_VER, AP_FLT_CTL);
	else
		flt_update_data(0, AP_FLT_CTL);

	return res;
}

static int FLT_FN(get_mode)(void)
{
	int res = 0;

	res = flt_get_data(AP_FLT_CTL);

	return res;
}

static int FLT_FN(sched_set_group_policy_eas)(int grp_id, int ws, int wp, int wc)
{
	int res = 0;
	unsigned int offset, update_data;

	if (SANITY_ERR_GRP(grp_id) ||
		SANITY_ERR_WS(ws) ||
		SANITY_ERR_WP(wp) ||
		SANITY_ERR_WC(wc))
		return -1;

	offset = grp_id * PER_ENTRY;
	update_data = (wp << WP_LEN) | wc;
	flt_update_data(ws, AP_WS_CTL);
	flt_update_data(update_data, AP_GP_SETTING_STA_ADDR + offset);

	return res;
}

static int FLT_FN(sched_get_group_policy_eas)(int grp_id, int *ws, int *wp, int *wc)
{
	int res = 0;
	unsigned int offset, update_data;

	if (SANITY_ERR_GRP(grp_id))
		return -1;
	offset = grp_id * PER_ENTRY;
	update_data = flt_get_data(AP_GP_SETTING_STA_ADDR + offset);
	*ws = flt_get_data(AP_WS_CTL);
	*wp = update_data >> WP_LEN;
	*wc = update_data & WC_MASK;

	return res;
}

static int FLT_FN(sched_set_cpu_policy_eas)(int cpu, int ws, int wp, int wc)
{
	int res = 0;
	unsigned int offset, update_data;

	if (SANITY_ERR_CPU(cpu) ||
		!cpumask_test_cpu(cpu, cpu_possible_mask) ||
		SANITY_ERR_WS(ws) ||
		SANITY_ERR_WP(wp) ||
		SANITY_ERR_WC(wc))
		return -1;
	offset = cpu * PER_ENTRY;
	update_data = (wp << WP_LEN) | wc;
	flt_update_data(ws, AP_WS_CTL);
	flt_update_data(update_data, AP_CPU_SETTING_ADDR + offset);
	return res;
}

static int FLT_FN(sched_get_cpu_policy_eas)(int cpu, int *ws, int *wp, int *wc)
{
	int res = 0;
	unsigned int offset, update_data;

	if (!cpumask_test_cpu(cpu, cpu_possible_mask))
		return -1;
	offset = cpu * PER_ENTRY;
	update_data = flt_get_data(AP_CPU_SETTING_ADDR + offset);
	*ws = flt_get_data(AP_WS_CTL);
	*wp = update_data >> WP_LEN;
	*wc = update_data & WC_MASK;

	return res;
}

static int FLT_FN(get_max_group)(int grp_id)
{
	int res = 0;
	unsigned int offset;

	if (SANITY_ERR_GRP(grp_id) || FLT_FN(is_valid)() != 1)
		return -1;
	offset = grp_id * PER_ENTRY;
	if (FLT_FN(nid) == FLT_GP_NID)
		res = flt_get_data(GP_MAX_NIDWP + offset);

	return res;
}

static int FLT_FN(get_grp_hint)(int grp_id)
{
	int res = 0;
	unsigned int offset;

	if (SANITY_ERR_GRP(grp_id) || FLT_FN(is_valid)() != 1)
		return -1;
	offset = grp_id * PER_ENTRY;
	res = flt_get_data(GP_H + offset);

	return res;
}

static int FLT_FN(get_cpu_r)(int cpu)
{
	int res = 0;
	unsigned int offset;

	if (!cpumask_test_cpu(cpu, cpu_possible_mask) || FLT_FN(is_valid)() != 1)
		return -1;

	offset = cpu * PER_ENTRY;
	res = flt_get_data(CPU_R + offset);
	return res;
}

static int FLT_FN(get_grp_r)(int grp_id)
{
	int res = 0;
	unsigned int offset;

	if (SANITY_ERR_GRP(grp_id) || FLT_FN(is_valid)() != 1)
		return -1;
	offset = grp_id * PER_ENTRY;
	res = flt_get_data(GP_R + offset);

	return res;
}

static int FLT_FN(get_cpu_by_wp)(int cpu)
{
	struct flt_rq *fsrq;
	int cpu_dmand_util = 0;

	if (unlikely(!cpumask_test_cpu(cpu, cpu_possible_mask)))
		return -1;

	fsrq = &per_cpu(flt_rq, cpu);

	cpu_dmand_util = READ_ONCE(fsrq->cpu_tar_util);
	return cpu_dmand_util;
}

static int FLT_FN(get_cpu_flt_sugov)(int cpu)
{
	struct flt_rq *fsrq;
	int sugov_flt = 0;

	if (unlikely(!cpumask_test_cpu(cpu, cpu_possible_mask)))
		return -1;

	fsrq = &per_cpu(flt_rq, cpu);

	sugov_flt = READ_ONCE(fsrq->sugov_flt);
	return sugov_flt;
}

static int FLT_FN(get_cpu_by_type)(int cpu, enum _flt_cpu_type type)
{
	int res = 0;
	unsigned int offset, sta;

	if (!cpumask_test_cpu(cpu, cpu_possible_mask) ||
	    FLT_FN(is_valid)() != 1 ||
	    type >= FLT_CPU_NUM ||
	    type < FLT_CPU_S)
		return -1;

	switch (type) {
	case FLT_CPU_S:
		sta = CPU_S;
		break;
	case FLT_CPU_NS:
		if (!IS_FLAG_SET(flt_get_version(), NS_EN))
			return -1;
		sta = NS_CPU;
		break;
	case FLT_CPU_NS_PE:
		if (!IS_FLAG_SET(flt_get_version(), DECAY_EN))
			return -1;
		sta = NS_DECAY_CPU;
		break;
	case FLT_CPU_TB_WIN:
		if (!IS_FLAG_SET(flt_get_version(), DECAY_EN))
			return -1;
		sta = NS_TB_CPU;
		break;
	case FLT_CPU_TB_MAX:
		if (!IS_FLAG_SET(flt_get_version(), DECAY_EN))
			return -1;
		res = max(FLT_FN(get_cpu_by_type)(cpu, FLT_CPU_S),
			FLT_FN(get_cpu_by_type)(cpu, FLT_CPU_NS_PE));
		goto out;
	case FLT_CPU_TB_MIN:
		if (!IS_FLAG_SET(flt_get_version(), DECAY_EN))
			return -1;
		res = min(FLT_FN(get_cpu_by_type)(cpu, FLT_CPU_S),
			FLT_FN(get_cpu_by_type)(cpu, FLT_CPU_NS_PE));
		goto out;
	default:
		return -1;
	}

	offset = cpu * PER_ENTRY;
	res = flt_get_data(sta + offset);
out:
	return res;
}

static int FLT_FN(sched_get_cpu_group_eas)(int cpu_idx, int grp_id)
{
	int res = 0, flt_util = 0;
	unsigned int offset;

	if (SANITY_ERR_GRP(grp_id) ||
		!cpumask_test_cpu(cpu_idx, cpu_possible_mask))
		return -1;

	offset = (grp_id * CPU_NUM * PER_ENTRY) + (cpu_idx * PER_ENTRY);
	flt_util = flt_get_data(PER_CPUGP_NIDWP + offset);

	res = clamp_t(int, flt_util, 0, cpu_cap_ceiling(cpu_idx));

	return res;
}

static int FLT_FN(get_o_util)(int cpu)
{
	int cpu_dmand_util = 0;
	unsigned int offset;

	if (unlikely(!cpumask_test_cpu(cpu, cpu_possible_mask)))
		return -1;

	offset = cpu * PER_ENTRY;
	cpu_dmand_util = flt_get_data(RQ_O + offset);
	return cpu_dmand_util;
}

static int FLT_FN(set_grp_dvfs_ctrl)(int set)
{
	/* control grp dvfs reference signal*/
	if (set)
		set_grp_dvfs_ctrl(FLT_MODE_SEL);
	else
		set_grp_dvfs_ctrl(0);
	return 0;
}

static int FLT_FN(setnid)(u32 mode)
{
	if (mode >= FLT_GP_NUM)
		return -1;
	FLT_FN(nid) = mode;
	return 0;
}

static u32 FLT_FN(getnid)(void)
{
	return FLT_FN(nid);
}

static int FLT_FN(res_init)(void)
{
	int cpu, i;

	flt_set_ws(CPU_DEFAULT_WS);
	for_each_possible_cpu(cpu)
		flt_sched_set_cpu_policy_eas(cpu, CPU_DEFAULT_WS, CPU_DEFAULT_WP, CPU_DEFAULT_WC);
	for_each_possible_cpu(cpu)
		flt_sched_set_cpu_stpct(cpu, CPU_DEFAULT_STPCT);
	for (i = 0; i < GROUP_ID_RECORD_MAX; i++)
		flt_sched_set_group_policy_eas(i, CPU_DEFAULT_WS, GRP_DEFAULT_WP, GRP_DEFAULT_WC);
	for_each_possible_cpu(cpu)
		flt_sched_set_cpu_decay(cpu, CPU_DEFAULT_DECAY);
	flt_update_data(FLT_VER, AP_FLT_CTL);
	return 0;
}

static int FLT_FN(get_grp_weight)(void)
{
	return FLT_FN(grp_wt);
}

static int FLT_FN(set_grp_weight)(int set)
{
	if (set >= FLT_GP_WT_NUM)
		return -1;
	FLT_FN(grp_wt) = set;
	return 0;
}

static int FLT_FN(get_grp_thr_weight)(void)
{
	int wt = 1;

	return wt;
}

static int FLT_FN(sched_set_cpu_decay)(int cpu, unsigned int decay)
{
	int res = 0;
	unsigned int offset;

	if (SANITY_ERR_CPU(cpu) ||
		!cpumask_test_cpu(cpu, cpu_possible_mask) ||
		decay > CPU_DECAY_MAX)
		return -1;
	offset = cpu * PER_ENTRY;
	flt_update_data(decay, AP_PE_CTL + offset);

	return res;
}

static int FLT_FN(sched_get_cpu_decay)(int cpu, unsigned int *decay)
{
	int res = 0;
	unsigned int offset;

	if (!cpumask_test_cpu(cpu, cpu_possible_mask))
		return -1;
	offset = cpu * PER_ENTRY;
	*decay = flt_get_data(AP_PE_CTL + offset);

	return res;
}

static int FLT_FN(sched_set_cpu_stpct)(int cpu, unsigned int pct)
{
	int res = 0;
	unsigned int offset;

	if (!cpumask_test_cpu(cpu, cpu_possible_mask) || pct > PCT_MAX)
		return -1;
	offset = cpu * PER_ENTRY;
	flt_update_data(pct, AP_STPCT_CTL + offset);

	return res;
}

static int FLT_FN(sched_get_cpu_stpct)(int cpu, unsigned int *pct)
{
	int res = 0;
	unsigned int offset;

	if (!cpumask_test_cpu(cpu, cpu_possible_mask))
		return -1;
	offset = cpu * PER_ENTRY;
	*pct = flt_get_data(AP_STPCT_CTL + offset);

	return res;
}

const struct flt_class FLT_FN(api_hooks) = {
	.flt_get_ws_api = FLT_FN(get_window_size),
	.flt_set_ws_api = FLT_FN(set_window_size),
	.flt_get_mode_api = FLT_FN(get_mode),
	.flt_set_mode_api = FLT_FN(set_mode),
	.flt_sched_set_group_policy_eas_api = FLT_FN(sched_set_group_policy_eas),
	.flt_sched_get_group_policy_eas_api = FLT_FN(sched_get_group_policy_eas),
	.flt_sched_set_cpu_policy_eas_api = FLT_FN(sched_set_cpu_policy_eas),
	.flt_sched_get_cpu_policy_eas_api = FLT_FN(sched_get_cpu_policy_eas),
	.flt_get_max_group_api = FLT_FN(get_max_group),
	.flt_get_cpu_by_wp_api = FLT_FN(get_cpu_by_wp),
	.flt_get_cpu_by_type_api = FLT_FN(get_cpu_by_type),
	.flt_sched_get_cpu_group_eas_api = FLT_FN(sched_get_cpu_group_eas),
	.flt_get_grp_h_eas_api = FLT_FN(get_grp_hint),
	.flt_get_cpu_r_api = FLT_FN(get_cpu_r),
	.flt_get_cpu_o_eas_api = FLT_FN(get_o_util),
	.flt_get_grp_r_eas_api = FLT_FN(get_grp_r),
	.flt_set_grp_dvfs_ctrl_api = FLT_FN(set_grp_dvfs_ctrl),
	.flt_setnid_eas_api = FLT_FN(setnid),
	.flt_getnid_eas_api = FLT_FN(getnid),
	.flt_res_init_api = FLT_FN(res_init),
	.flt_get_grp_weight_api = FLT_FN(get_grp_weight),
	.flt_set_grp_weight_api = FLT_FN(set_grp_weight),
	.flt_get_grp_thr_weight_api = FLT_FN(get_grp_thr_weight),
	.flt_sched_set_cpu_decay_api = FLT_FN(sched_set_cpu_decay),
	.flt_sched_get_cpu_decay_api = FLT_FN(sched_get_cpu_decay),
	.flt_sched_set_cpu_stpct_api = FLT_FN(sched_set_cpu_stpct),
	.flt_sched_get_cpu_stpct_api = FLT_FN(sched_get_cpu_stpct),
	.flt_sched_get_cpu_flt_sugov_api = FLT_FN(get_cpu_flt_sugov),
};

void FLT_FN(register_api_hooks)(void);
void FLT_FN(register_api_hooks)(void) {
	flt_class_mode = &FLT_FN(api_hooks);
}
