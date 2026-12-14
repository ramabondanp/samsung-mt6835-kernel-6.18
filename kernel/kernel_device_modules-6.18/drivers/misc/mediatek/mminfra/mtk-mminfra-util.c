// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 * Author: Kenny Liu <kenny.liu@mediatek.com>
 */

#include <linux/io.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/sched/clock.h>
#include "clk-mtk.h"
#include "clkchk.h"
#if IS_ENABLED(CONFIG_MTK_HWCCF)
#include "hwccf_provider.h"
#include "hwccf_provider_data.h"
#endif
#include "mtk-mminfra-debug.h"
#include "mtk-mminfra-util.h"

#include <mt-plat/mtk_irq_mon.h>

#define MM_TIMESTAMP_NUM	(5)
#define MMINFRA_LOCALPM_NR	(3)
#define MMINFRA_LOCALPM_REG_NR	(10)

struct mminfra_localpm {
	void __iomem *base;
	char *name;
	u32 ofs[MMINFRA_LOCALPM_REG_NR];
};

struct mminfra_mtcmos {
	u32 voter;
	u32 vote_bit;
	atomic_t ref_cnt;
	atomic_t stack_ref_cnt;
	void __iomem *base;
	u32 mask;
	u64 on_t[MM_TIMESTAMP_NUM]; /* ms */
	u64 off_t[MM_TIMESTAMP_NUM]; /* ms */
	atomic_t user_ref_cnt[MM_TYPE_NR];
	u64 user_on_t[MM_TYPE_NR]; /* ms */
	u64 user_off_t[MM_TYPE_NR]; /* ms */
	u64 total_on_t; /* mbrain */
	u32 total_on_cnt;	/* mbrain */
	u64 user_total_on_t[MM_TYPE_NR]; /* mbrain */
	u32 user_total_on_cnt[MM_TYPE_NR]; /* mbrain */
	u64 max_latency; /* mbrain */
	u64 max_latency_t; /* mbrain */
};

struct mtk_mminfra_pd {
	u32 mminfra_mtcmos_num;
	u32 mminfra_type_num;
	u32 mminfra_type0_pwr;
	struct mminfra_mtcmos mm_mtcmos[MM_PWR_NUM_NR];
	u32 ctrl_ver;
	bool is_mtcmos_voter;
};

struct mtk_mminfra_util {
	void __iomem *vlp_base;
	u32 vlp_rsvd6_ofs;
	u32 irq_rdy_bit;
};

cmdq_dump_thread_info cmdq_dump_thread_info_cb;
static dump_localpm_extra_reg_cb_t dump_localpm_extra_reg_cb;

static struct device *g_dev;
static struct mtk_mminfra_pd *g_mm_pd;
static struct mtk_mminfra_util *g_mminfra_util;
static struct mminfra_localpm g_localpm[MMINFRA_LOCALPM_NR];
static u32 g_localpm_nr;
spinlock_t mminfra_pd_lock;
static bool is_mminfra_util_shutdown;
static bool is_pl_init;
static atomic_t mminfra_suspend = ATOMIC_INIT(0);
#if IS_ENABLED(CONFIG_MTK_MMINFRA)
static bool mminfra_record_enable;
static u64 mminfra_on_sum, mminfra_on_max;
static u64 mminfra_off_sum, mminfra_off_max;
static u32 mminfra_on_cnt, mminfra_off_cnt;
#endif
static bool is_set_smmu_busy;
void __iomem *smmu_busy_reg;
u32 smmu_busy_val;
void __iomem *mm1_prot_rdy;

void mtk_mminfra_voter_debug(u32 mm_pwr);
void mtk_mminfra_voter_debug(u32 mm_pwr)
{
	/*not implement yet*/
}

void cmdq_set_dump_hread_info_cb(cmdq_dump_thread_info cb)
{
	cmdq_dump_thread_info_cb = cb;
}
EXPORT_SYMBOL(cmdq_set_dump_hread_info_cb);

void mminfra_set_dump_localpm_extra_reg_cb(dump_localpm_extra_reg_cb_t cb)
{
	dump_localpm_extra_reg_cb = cb;
}
EXPORT_SYMBOL(mminfra_set_dump_localpm_extra_reg_cb);

#if IS_ENABLED(CONFIG_MTK_HWCCF)
void update_mminfra_stack_ref_cnt(bool on_off, u32 mm_pwr);
void update_mminfra_stack_ref_cnt(bool on_off, u32 mm_pwr)
{
	if (on_off) {
		if (mm_pwr == MM_PWR_MM_2) {
			update_mminfra_stack_ref_cnt(on_off, MM_PWR_MM_1);
			atomic_inc(&g_mm_pd->mm_mtcmos[MM_PWR_MM_2].stack_ref_cnt);
		} else if (mm_pwr == MM_PWR_MM_1) {
			update_mminfra_stack_ref_cnt(on_off, MM_PWR_MM_0);
			atomic_inc(&g_mm_pd->mm_mtcmos[MM_PWR_MM_1].stack_ref_cnt);
		} else if (mm_pwr == MM_PWR_MM_0) {
			update_mminfra_stack_ref_cnt(on_off, MM_PWR_MM_AO);
			atomic_inc(&g_mm_pd->mm_mtcmos[MM_PWR_MM_0].stack_ref_cnt);
		} else if (mm_pwr == MM_PWR_MM_AO) {
			atomic_inc(&g_mm_pd->mm_mtcmos[MM_PWR_MM_AO].stack_ref_cnt);
		}
	} else {
		if (mm_pwr == MM_PWR_MM_2) {
			update_mminfra_stack_ref_cnt(on_off, MM_PWR_MM_1);
			atomic_dec(&g_mm_pd->mm_mtcmos[MM_PWR_MM_2].stack_ref_cnt);
		} else if (mm_pwr == MM_PWR_MM_1) {
			update_mminfra_stack_ref_cnt(on_off, MM_PWR_MM_0);
			atomic_dec(&g_mm_pd->mm_mtcmos[MM_PWR_MM_1].stack_ref_cnt);
		} else if (mm_pwr == MM_PWR_MM_0) {
			update_mminfra_stack_ref_cnt(on_off, MM_PWR_MM_AO);
			atomic_dec(&g_mm_pd->mm_mtcmos[MM_PWR_MM_0].stack_ref_cnt);
		} else if (mm_pwr == MM_PWR_MM_AO) {
			atomic_dec(&g_mm_pd->mm_mtcmos[MM_PWR_MM_AO].stack_ref_cnt);
		}
	}
}

int mminfra_onoff_v1(bool on_off, u32 mm_pwr);
int mminfra_onoff_v1(bool on_off, u32 mm_pwr)
{
	int ret = 0, i;
	u32 vote_value = 0;
	int prev_ref_cnt[MM_PWR_NUM_NR];
	u64 start_time_us = 0, end_time_us = 0, diff = 0;

	/* Store previous reference counts before updating */
	for (i = 0; i < g_mm_pd->mminfra_mtcmos_num; i++) {
		prev_ref_cnt[i] = atomic_read(&g_mm_pd->mm_mtcmos[i].stack_ref_cnt);
	}

	update_mminfra_stack_ref_cnt(on_off, mm_pwr);

	if (on_off) {
		for (i = 0; i < g_mm_pd->mminfra_mtcmos_num; i++) {
			/* Only set vote_value when stack_ref_cnt changes from 0 to 1 */
			if (prev_ref_cnt[i] == 0 &&
			    atomic_read(&g_mm_pd->mm_mtcmos[i].stack_ref_cnt) == 1)
				vote_value |= (1U << g_mm_pd->mm_mtcmos[i].vote_bit);
		}
		if (vote_value == 0)
			return 0;
		irq_log_store();
		start_time_us = sched_clock()/1000;
		if (g_mm_pd->is_mtcmos_voter) {
			ret = hwccf_multi_voter_ctrl(MM_HWCCF,
				g_mm_pd->mm_mtcmos[MM_PWR_MM_2].voter, HWCCF_VOTE, vote_value);
			if (is_set_smmu_busy &&
				((vote_value & g_mm_pd->mm_mtcmos[MM_PWR_MM_2].vote_bit) ==
				g_mm_pd->mm_mtcmos[MM_PWR_MM_2].vote_bit))
				writel(readl(smmu_busy_reg) | smmu_busy_val, smmu_busy_reg);
		} else
			ret = hwccf_irq_multi_voter_ctrl(MM_HWCCF,
				g_mm_pd->mm_mtcmos[MM_PWR_MM_2].voter, HWCCF_VOTE, vote_value);
		end_time_us = sched_clock()/1000;
	} else {
		for (i = 0; i < g_mm_pd->mminfra_mtcmos_num; i++) {
			/* Only set vote_value when stack_ref_cnt changes from 1 to 0 */
			if (prev_ref_cnt[i] == 1 &&
			    atomic_read(&g_mm_pd->mm_mtcmos[i].stack_ref_cnt) == 0)
				vote_value |= (1U << g_mm_pd->mm_mtcmos[i].vote_bit);
		}
		if (vote_value == 0)
			return 0;
		irq_log_store();
		start_time_us = sched_clock()/1000;
		if (g_mm_pd->is_mtcmos_voter)
			ret = hwccf_multi_voter_ctrl(MM_HWCCF,
				g_mm_pd->mm_mtcmos[MM_PWR_MM_2].voter, HWCCF_UNVOTE, vote_value);
		else
			ret = hwccf_irq_multi_voter_ctrl(MM_HWCCF,
				g_mm_pd->mm_mtcmos[MM_PWR_MM_2].voter, HWCCF_UNVOTE, vote_value);
		end_time_us = sched_clock()/1000;
	}
	irq_log_store();
	/* Record mminfra on/off latency */
	if ((vote_value != 0) && mminfra_record_enable) {
		diff = end_time_us - start_time_us;
		if (on_off) {
			mminfra_on_sum += diff;
			if (diff > mminfra_on_max)
				mminfra_on_max = diff;
			mminfra_on_cnt++;
		} else {
			mminfra_off_sum += diff;
			if (diff > mminfra_off_max)
				mminfra_off_max = diff;
			mminfra_off_cnt++;
		}
	}

	return ret;
}

int mminfra0_onoff(bool on_off);
int mminfra0_onoff(bool on_off)
{
	int ret = 0;

	if (on_off) {
		ret = hwccf_irq_voter_ctrl(MM_HWCCF, g_mm_pd->mm_mtcmos[MM_PWR_MM_0].voter,
			HWCCF_VOTE, g_mm_pd->mm_mtcmos[MM_PWR_MM_0].vote_bit);
	} else {
		ret = hwccf_irq_voter_ctrl(MM_HWCCF, g_mm_pd->mm_mtcmos[MM_PWR_MM_0].voter,
			HWCCF_UNVOTE, g_mm_pd->mm_mtcmos[MM_PWR_MM_0].vote_bit);
	}

	return ret;
}

int mminfra1_onoff(bool on_off);
int mminfra1_onoff(bool on_off)
{
	int ret = 0;

	if (on_off) {
		ret = hwccf_irq_voter_ctrl(MM_HWCCF, g_mm_pd->mm_mtcmos[MM_PWR_MM_1].voter,
			HWCCF_VOTE, g_mm_pd->mm_mtcmos[MM_PWR_MM_1].vote_bit);
	} else {
		ret = hwccf_irq_voter_ctrl(MM_HWCCF, g_mm_pd->mm_mtcmos[MM_PWR_MM_1].voter,
			HWCCF_UNVOTE, g_mm_pd->mm_mtcmos[MM_PWR_MM_1].vote_bit);
	}

	return ret;
}

int mminfra_ao_onoff(bool on_off);
int mminfra_ao_onoff(bool on_off)
{
	int ret = 0;

	if (on_off) {
		ret = hwccf_irq_voter_ctrl(MM_HWCCF, g_mm_pd->mm_mtcmos[MM_PWR_MM_AO].voter,
			HWCCF_VOTE, g_mm_pd->mm_mtcmos[MM_PWR_MM_AO].vote_bit);
	} else {
		ret = hwccf_irq_voter_ctrl(MM_HWCCF, g_mm_pd->mm_mtcmos[MM_PWR_MM_AO].voter,
			HWCCF_UNVOTE, g_mm_pd->mm_mtcmos[MM_PWR_MM_AO].vote_bit);
	}

	return ret;
}

int mminfra2_onoff(bool on_off);
int mminfra2_onoff(bool on_off)
{
	int ret = 0;

	if (on_off) {
		ret = hwccf_irq_voter_ctrl(MM_HWCCF, g_mm_pd->mm_mtcmos[MM_PWR_MM_2].voter,
			HWCCF_VOTE, g_mm_pd->mm_mtcmos[MM_PWR_MM_2].vote_bit);
	} else {
		ret = hwccf_irq_voter_ctrl(MM_HWCCF, g_mm_pd->mm_mtcmos[MM_PWR_MM_2].voter,
			HWCCF_UNVOTE, g_mm_pd->mm_mtcmos[MM_PWR_MM_2].vote_bit);
	}

	return ret;
}
#endif

#if IS_ENABLED(CONFIG_MTK_MMINFRA)
bool is_mminfra_suspend(void)
{
	return atomic_read(&mminfra_suspend) != 0;
}
EXPORT_SYMBOL_GPL(is_mminfra_suspend);

void set_mminfra_suspend(bool suspend)
{
	atomic_set(&mminfra_suspend, suspend ? 1 : 0);
}
EXPORT_SYMBOL_GPL(set_mminfra_suspend);

bool mtk_mminfra_is_on(u32 mm_pwr)
{
	if (mm_pwr >= MM_PWR_NUM_NR) {
		pr_notice("%s: power(%d) is invalid.\n",__func__, mm_pwr);
		return false;
	}
	if (!g_mm_pd->mm_mtcmos[mm_pwr].base) {
		pr_notice("%s: mm_mtcmos[%d].base is invalid.\n",__func__, mm_pwr);
		return true;
	}
	if (!g_mm_pd->mm_mtcmos[mm_pwr].mask) {
		pr_notice("%s: mm_mtcmos[%d].mask is invalid.\n",__func__, mm_pwr);
		return true;
	}
	if ((readl(g_mm_pd->mm_mtcmos[mm_pwr].base) & g_mm_pd->mm_mtcmos[mm_pwr].mask)
				!= g_mm_pd->mm_mtcmos[mm_pwr].mask) {
		pr_notice("%s: mm_mtcmos[%d] is off.\n",__func__, mm_pwr);
		return false;
	}
	return true;

}
EXPORT_SYMBOL_GPL(mtk_mminfra_is_on);

void mtk_mminfra_power_debug(u32 mm_pwr)
{
	int i;
	u64 time_ms = 0;

	// check mminfra_pd valid
	if (!g_mm_pd) {
		pr_notice("%s: not supported\n", __func__);
		return;
	}

	pr_notice("%s:pwr[%d] in.\n", __func__, mm_pwr);

	// check mm_pwr valid
	if (mm_pwr >= g_mm_pd->mminfra_mtcmos_num) {
		pr_notice("%s: invalid mm_pwr(%d)\n", __func__, mm_pwr);
		return;
	}

	pr_notice("%s:pwr[%d] timestamp:\n", __func__, mm_pwr);
	for (i = 0; i < MM_TIMESTAMP_NUM; i++) {
		if (atomic_read(&g_mm_pd->mm_mtcmos[mm_pwr].ref_cnt) > 0) /* power on */
			pr_notice("%s:pwr[%d] T[%d] off_t[%llu]ms on_t[%llu]ms.\n", __func__,
				mm_pwr, i,
				g_mm_pd->mm_mtcmos[mm_pwr].off_t[i],
				g_mm_pd->mm_mtcmos[mm_pwr].on_t[i]);
		else /* power off */
			pr_notice("%s:pwr[%d] T[%d] on_t[%llu]ms off_t[%llu]ms.\n", __func__,
				mm_pwr, i,
				g_mm_pd->mm_mtcmos[mm_pwr].on_t[i],
				g_mm_pd->mm_mtcmos[mm_pwr].off_t[i]);
	}

	pr_notice("%s:pwr[%d] user info:\n", __func__, mm_pwr);
	for (i = 0; i < g_mm_pd->mminfra_type_num; i++) {
		if (!g_mm_pd->mm_mtcmos[mm_pwr].user_total_on_cnt[i])
			continue;
		pr_notice("%s:pwr[%d],user refcnt[%d]=[%d] on_t[%d]=[%llu]ms off_t[%d]=[%llu]ms.\n",
			__func__, mm_pwr,
			i, atomic_read(&g_mm_pd->mm_mtcmos[mm_pwr].user_ref_cnt[i]),
			i, g_mm_pd->mm_mtcmos[mm_pwr].user_on_t[i],
			i, g_mm_pd->mm_mtcmos[mm_pwr].user_off_t[i]);
	}

	pr_notice("%s:pwr[%d] mbrain info:\n", __func__, mm_pwr);
	time_ms = g_mm_pd->mm_mtcmos[mm_pwr].total_on_t;
	if (atomic_read(&g_mm_pd->mm_mtcmos[mm_pwr].ref_cnt) > 0)/* power on */
		time_ms += ((sched_clock()/1000000)
				- g_mm_pd->mm_mtcmos[mm_pwr].on_t[MM_TIMESTAMP_NUM - 1]);
	pr_notice("%s:pwr[%d],total_on_cnt=[%d] total_on_t=[%llu]ms.\n", __func__, mm_pwr,
		g_mm_pd->mm_mtcmos[mm_pwr].total_on_cnt, time_ms);
	for (i = 0; i < g_mm_pd->mminfra_type_num; i++) {
		if (!g_mm_pd->mm_mtcmos[mm_pwr].user_total_on_cnt[i])
			continue;
		time_ms = g_mm_pd->mm_mtcmos[mm_pwr].user_total_on_t[i];
		if (atomic_read(&g_mm_pd->mm_mtcmos[mm_pwr].user_ref_cnt[i]) > 0)/* power on */
			time_ms += ((sched_clock()/1000000)
				- g_mm_pd->mm_mtcmos[mm_pwr].user_on_t[i]);
		pr_notice("%s:pwr[%d],total_on_cnt[%d]=[%d] total_on_t[%d]=[%llu]ms.\n",
			__func__, mm_pwr,
			i, g_mm_pd->mm_mtcmos[mm_pwr].user_total_on_cnt[i],
			i, time_ms);
	}
	pr_notice("%s:pwr[%d] max_latency=[%llu]ms in [%llu]ms.\n", __func__,
		mm_pwr, g_mm_pd->mm_mtcmos[mm_pwr].max_latency,
		g_mm_pd->mm_mtcmos[mm_pwr].max_latency_t);

	pr_notice("%s:pwr[%d] mtk_mminfra_is_on=[%d].\n", __func__,
		mm_pwr, mtk_mminfra_is_on(mm_pwr));
	mtk_mminfra_voter_debug(mm_pwr);

	pr_notice("%s:pwr[%d] out.\n", __func__, mm_pwr);
}
EXPORT_SYMBOL_GPL(mtk_mminfra_power_debug);

void mtk_mminfra_all_power_debug(void)
{
	u32 mm_pwr;

	for (mm_pwr = 0; mm_pwr < MM_PWR_NUM_NR ; mm_pwr++)
		mtk_mminfra_power_debug(mm_pwr);
}
EXPORT_SYMBOL_GPL(mtk_mminfra_all_power_debug);

void mtk_mminfra_record(u32 type)
{
	if (type == MM_RECORD_START) {
		mminfra_record_enable = true;
		mminfra_on_sum = mminfra_on_max = 0;
		mminfra_off_sum = mminfra_off_max = 0;
		mminfra_on_cnt = mminfra_off_cnt = 0;
	} else if (type == MM_RECORD_END) {
		mminfra_record_enable = false;
		if (mminfra_on_cnt > 0)
			pr_info("[mminfra] ON: avg=%llu(us) max=%llu(us) cnt=%u\n",
				mminfra_on_sum / mminfra_on_cnt, mminfra_on_max, mminfra_on_cnt);
		else
			pr_info("[mminfra] ON: no record\n");
		if (mminfra_off_cnt > 0)
			pr_info("[mminfra] OFF: avg=%llu(us) max=%llu(us) cnt=%u\n",
				mminfra_off_sum / mminfra_off_cnt, mminfra_off_max, mminfra_off_cnt);
		else
			pr_info("[mminfra] OFF: no record\n");
	}
}
EXPORT_SYMBOL_GPL(mtk_mminfra_record);

int mtk_mminfra_on_off(bool on_off, u32 mm_pwr, u32 mm_type)
{
	int ret = 0, ref_cnt, user_ref_cnt, i, temp_cnt;
	int lpm_i, lpm_j;
	unsigned long flags;
	u64 start_t_ms = sched_clock()/1000000;
	u64 end_t_ms = 0;
	u64 temp_t;

	// check mminfra_pd valid
	if (!g_mm_pd) {
		pr_notice("%s: not supported\n", __func__);
		return -EINVAL;
	}

	if (is_mminfra_util_shutdown) {
		pr_notice("%s:[err] bypass power[%d] on[%d], mm_type[%d] shutdown[%d].\n",
			__func__, mm_pwr, on_off, mm_type,
			is_mminfra_util_shutdown);
		WARN_ON(1);
		return -EINVAL;
	}

	irq_log_store();
	spin_lock_irqsave(&mminfra_pd_lock, flags);
	irq_log_store();

	// check mm_pwr valid
	if (mm_pwr >= g_mm_pd->mminfra_mtcmos_num) {
		pr_notice("%s: invalid mm_pwr(%d)\n", __func__, mm_pwr);
		spin_unlock_irqrestore(&mminfra_pd_lock, flags);
		return -EINVAL;
	}

	// check mm_type valid
	if (mm_type >= g_mm_pd->mminfra_type_num) {
		pr_notice("%s: invalid mm_type(%d)\n", __func__, mm_type);
		spin_unlock_irqrestore(&mminfra_pd_lock, flags);
		return -EINVAL;
	}

	if (on_off) {
		// add ref_cnt
		ref_cnt = atomic_inc_return(&g_mm_pd->mm_mtcmos[mm_pwr].ref_cnt);

		// add user ref_cnt
		user_ref_cnt
			= atomic_inc_return(&g_mm_pd->mm_mtcmos[mm_pwr].user_ref_cnt[mm_type]);

		if (ref_cnt != 1) {
			// pr_notice("%s: already enabled, mm_pwr(%d) ref_cnt(%d)\n",
			// 	__func__, mm_pwr, ref_cnt);
			if (user_ref_cnt == 1) {
				end_t_ms = sched_clock()/1000000;
				g_mm_pd->mm_mtcmos[mm_pwr].user_on_t[mm_type] = end_t_ms;
				g_mm_pd->mm_mtcmos[mm_pwr].user_total_on_cnt[mm_type]++;
			}
			spin_unlock_irqrestore(&mminfra_pd_lock, flags);
			return 0;
		}
#if IS_ENABLED(CONFIG_MTK_HWCCF)
		// power on mminfra
		if (g_mm_pd->ctrl_ver == MM_CTRL_VER_1)
			ret = mminfra_onoff_v1(true, mm_pwr);
		else {
			if (mm_pwr == MM_PWR_MM_0)
				ret = mminfra0_onoff(true);
			else if (mm_pwr == MM_PWR_MM_1)
				ret = mminfra1_onoff(true);
			else if (mm_pwr == MM_PWR_MM_AO)
				ret = mminfra_ao_onoff(true);
			else if (mm_pwr == MM_PWR_MM_2)
				ret = mminfra2_onoff(true);
		}
		irq_log_store();
#endif
	} else {
		// minus ref_cnt
		ref_cnt = atomic_dec_return(&g_mm_pd->mm_mtcmos[mm_pwr].ref_cnt);

		// minus user ref_cnt
		if (atomic_read(&g_mm_pd->mm_mtcmos[mm_pwr].user_ref_cnt[mm_type]) <= 0) {
			temp_cnt = atomic_read(&g_mm_pd->mm_mtcmos[mm_pwr].user_ref_cnt[mm_type]);
			pr_notice("%s:[err] mm_mtcmos[%d].user_ref_cnt[%d]=[%d] underflow.\n",
				__func__, mm_pwr, mm_type,
				temp_cnt);
				BUG_ON(1);
		}
		user_ref_cnt
			= atomic_dec_return(&g_mm_pd->mm_mtcmos[mm_pwr].user_ref_cnt[mm_type]);

		if (ref_cnt != 0) {
			// pr_notice("%s: ref_cnt>1, mm_pwr(%d) ref_cnt(%d)\n",
			// 	__func__, mm_pwr, ref_cnt);
			if (user_ref_cnt == 0) {
				end_t_ms = sched_clock()/1000000;
				g_mm_pd->mm_mtcmos[mm_pwr].user_off_t[mm_type] = end_t_ms;
				temp_t = end_t_ms - g_mm_pd->mm_mtcmos[mm_pwr].user_on_t[mm_type];
				g_mm_pd->mm_mtcmos[mm_pwr].user_total_on_t[mm_type] += temp_t;
			}
			spin_unlock_irqrestore(&mminfra_pd_lock, flags);
			return 0;
		}
#if IS_ENABLED(CONFIG_MTK_HWCCF)
		// power off mminfra
		if (g_mm_pd->ctrl_ver == MM_CTRL_VER_1)
			ret = mminfra_onoff_v1(false, mm_pwr);
		else {
			if (mm_pwr == MM_PWR_MM_0)
				ret = mminfra0_onoff(false);
			else if (mm_pwr == MM_PWR_MM_1)
				ret = mminfra1_onoff(false);
			else if (mm_pwr == MM_PWR_MM_AO)
				ret = mminfra_ao_onoff(false);
			else if (mm_pwr == MM_PWR_MM_2)
				ret = mminfra2_onoff(false);
		}
		irq_log_store();
#endif
	}

	if (is_mminfra_suspend())
		pr_notice("%s: in suspend, on_off=%d mm_pwr=%d mm_type=%d\n",
			__func__, on_off, mm_pwr, mm_type);

	if (ret) {
		pr_notice("%s:[err] power(%d) on_off(%d) fail, type(%d) ret(%d).\n",
			__func__, mm_pwr, on_off, mm_type, ret);
		if (g_mm_pd->ctrl_ver == MM_CTRL_VER_1) {
			if (cmdq_dump_thread_info_cb)
				cmdq_dump_thread_info_cb();
			if (mtk_mminfra_is_on(MM_PWR_MM_1))
				pr_notice("mm1 prot rdy = 0x%x\n", readl(mm1_prot_rdy));

			for (lpm_i = 0; lpm_i < g_localpm_nr; lpm_i++) {
				for (lpm_j = 0; lpm_j < MMINFRA_LOCALPM_REG_NR; lpm_j++) {
					if (!g_localpm[lpm_i].ofs[lpm_j])
						continue;
					pr_notice("%s: 0x%x=0x%x\n",
						g_localpm[lpm_i].name,
						g_localpm[lpm_i].ofs[lpm_j],
						readl(g_localpm[lpm_i].base +
						      g_localpm[lpm_i].ofs[lpm_j]));
				}
			}
			if (dump_localpm_extra_reg_cb)
				dump_localpm_extra_reg_cb();
		}
		clkchk_external_dump();
		mtk_mminfra_voter_debug(mm_type);
		BUG_ON(1);
	}

	/* check power on */
	if (on_off && !mtk_mminfra_is_on(mm_pwr)) {
		pr_notice("%s:[err] power(%d) on_off(%d) fail, pwr is off, mm_type[%d].\n",
			__func__, mm_pwr, on_off, mm_type);
		mtk_mminfra_voter_debug(mm_type);
	}

	end_t_ms = sched_clock()/1000000;
	spin_unlock_irqrestore(&mminfra_pd_lock, flags);

	/* record timestamp */
	if (on_off) {
		for (i = 0; i < (MM_TIMESTAMP_NUM - 1); i++)
			g_mm_pd->mm_mtcmos[mm_pwr].on_t[i]
				= g_mm_pd->mm_mtcmos[mm_pwr].on_t[i+1];
		g_mm_pd->mm_mtcmos[mm_pwr].on_t[MM_TIMESTAMP_NUM - 1] = end_t_ms;
		g_mm_pd->mm_mtcmos[mm_pwr].user_on_t[mm_type] = end_t_ms;
		g_mm_pd->mm_mtcmos[mm_pwr].total_on_cnt++;
		g_mm_pd->mm_mtcmos[mm_pwr].user_total_on_cnt[mm_type]++;
	} else {
		for (i = 0; i < (MM_TIMESTAMP_NUM - 1); i++)
			g_mm_pd->mm_mtcmos[mm_pwr].off_t[i]
				= g_mm_pd->mm_mtcmos[mm_pwr].off_t[i+1];
		g_mm_pd->mm_mtcmos[mm_pwr].off_t[MM_TIMESTAMP_NUM - 1] = end_t_ms;
		g_mm_pd->mm_mtcmos[mm_pwr].user_off_t[mm_type] = end_t_ms;
		g_mm_pd->mm_mtcmos[mm_pwr].total_on_t += (end_t_ms
			- g_mm_pd->mm_mtcmos[mm_pwr].on_t[MM_TIMESTAMP_NUM - 1]);
		g_mm_pd->mm_mtcmos[mm_pwr].user_total_on_t[mm_type]
			+= (end_t_ms - g_mm_pd->mm_mtcmos[mm_pwr].user_on_t[mm_type]);
	}
	if ((end_t_ms - start_t_ms) > g_mm_pd->mm_mtcmos[mm_pwr].max_latency) {
		g_mm_pd->mm_mtcmos[mm_pwr].max_latency = end_t_ms - start_t_ms;
		g_mm_pd->mm_mtcmos[mm_pwr].max_latency_t = end_t_ms;
	}
	irq_log_store();

	return ret;
}
EXPORT_SYMBOL_GPL(mtk_mminfra_on_off);
#endif

int mminfra_ctrl(struct cb_params *cb_para);
int mminfra_ctrl(struct cb_params *cb_para)
{
	//pr_notice("%s: name(%s) on_off(%d) vote_bit(%d)\n", __func__,
	//	cb_para->name, cb_para->onoff, cb_para->vote_bit);

	mtk_mminfra_on_off((cb_para->onoff ? true : false),
		g_mm_pd->mminfra_type0_pwr,
		MM_TYPE_CG_LINK);

	return 0;
}

static void mminfra_util_shutdown(struct platform_device *pdev)
{
	is_mminfra_util_shutdown = true;

	if (g_mminfra_util->vlp_base) {
		writel(readl(g_mminfra_util->vlp_base + g_mminfra_util->vlp_rsvd6_ofs) &
			~(1 << g_mminfra_util->irq_rdy_bit),
			g_mminfra_util->vlp_base + g_mminfra_util->vlp_rsvd6_ofs);

		pr_notice("[mminfra]%s shutdown done vlp:%x\n", __func__,
			readl(g_mminfra_util->vlp_base + g_mminfra_util->vlp_rsvd6_ofs));
	}
	pr_notice("[mminfra]%s shutdown\n", __func__);
}

static int mminfra_util_probe(struct platform_device *pdev)
{
	u32 i, j, tmp = 0, vlp_base_pa;
	struct device_node *p_subsys, *child;
	const char *str;

	g_mm_pd = devm_kzalloc(&pdev->dev, sizeof(*g_mm_pd), GFP_KERNEL);
	if (!g_mm_pd)
		return -ENOMEM;

	g_mminfra_util = devm_kzalloc(&pdev->dev, sizeof(*g_mminfra_util), GFP_KERNEL);
	if (!g_mminfra_util)
		return -ENOMEM;

	g_dev = &pdev->dev;

	of_property_read_u32(g_dev->of_node, "mminfra-mtcmos-num",
		&g_mm_pd->mminfra_mtcmos_num);
	of_property_read_u32(g_dev->of_node, "mminfra-type-num",
		&g_mm_pd->mminfra_type_num);
	of_property_read_u32(g_dev->of_node, "mminfra-type0-pwr",
		&g_mm_pd->mminfra_type0_pwr);
	if (of_property_read_u32(g_dev->of_node, "ctrl-ver", &g_mm_pd->ctrl_ver))
		g_mm_pd->ctrl_ver = MM_CTRL_VER_0;
	g_mm_pd->is_mtcmos_voter = of_property_read_bool(g_dev->of_node, "is-mtcmos-voter");
	is_pl_init = of_property_read_bool(g_dev->of_node, "is-pl-init");
	for (i = 0; i < MM_PWR_NUM_NR; i++) {
		if (i >= g_mm_pd->mminfra_mtcmos_num)
			break;
		if (!of_property_read_u32_index(g_dev->of_node, "mminfra-mtcmos-voter", i, &tmp)) {
			g_mm_pd->mm_mtcmos[i].voter = tmp;
			pr_notice("[mminfra] mm[%d] voter(%d)\n",
				i, g_mm_pd->mm_mtcmos[i].voter);
		}
		if (!of_property_read_u32_index(g_dev->of_node, "mminfra-mtcmos-data", i, &tmp)) {
			g_mm_pd->mm_mtcmos[i].vote_bit = tmp;
			if (is_pl_init) {
				atomic_set(&g_mm_pd->mm_mtcmos[i].ref_cnt, 0);
				atomic_set(&g_mm_pd->mm_mtcmos[MM_PWR_MM_2].ref_cnt, 1);
				if (g_mm_pd->ctrl_ver == MM_CTRL_VER_1)
					atomic_set(&g_mm_pd->mm_mtcmos[i].stack_ref_cnt, 1);
				for (j = 0; j < MM_TYPE_NR; j++)
					atomic_set(&g_mm_pd->mm_mtcmos[i].user_ref_cnt[j], 0);
				atomic_set(&g_mm_pd->mm_mtcmos[MM_PWR_MM_2].user_ref_cnt[MM_TYPE_PL_INIT], 1);
			} else {
				atomic_set(&g_mm_pd->mm_mtcmos[i].ref_cnt, 0);
				if (g_mm_pd->ctrl_ver == MM_CTRL_VER_1)
					atomic_set(&g_mm_pd->mm_mtcmos[i].stack_ref_cnt, 0);
				for (j = 0; j < MM_TYPE_NR; j++)
					atomic_set(&g_mm_pd->mm_mtcmos[i].user_ref_cnt[j], 0);
			}
			pr_notice("[mminfra] mm[%d] vote_bit(%d)\n",
				i, g_mm_pd->mm_mtcmos[i].vote_bit);
		}
		if (!of_property_read_u32_index(g_dev->of_node, "mm-mtcmos-base", i, &tmp)) {
			if (tmp)
				g_mm_pd->mm_mtcmos[i].base = ioremap(tmp, 0x4);
			pr_notice("[mminfra] mm[%d] mm-mtcmos-base(0x%x)\n", i, tmp);
		}
		if (!of_property_read_u32_index(g_dev->of_node, "mm-mtcmos-mask", i, &tmp)) {
			if (tmp)
				g_mm_pd->mm_mtcmos[i].mask = tmp;
			pr_notice("[mminfra] mm[%d] mm-mtcmos-mask(0x%x)\n",
				i, g_mm_pd->mm_mtcmos[i].mask);
		}
	}

	if (g_mm_pd->ctrl_ver == MM_CTRL_VER_1) {
		if (!of_property_read_u32(g_dev->of_node, "mm1-prot-rdy", &tmp))
			mm1_prot_rdy = ioremap(tmp, 0x4);
		else
			mm1_prot_rdy = NULL;

		p_subsys = of_get_child_by_name(pdev->dev.of_node, "mminfra-localpm");
		g_localpm_nr = 0;
		if (p_subsys) {
			for_each_child_of_node(p_subsys, child) {
				if (g_localpm_nr >= MMINFRA_LOCALPM_NR) {
					of_node_put(child);
					break;
				}
				if (!of_property_read_string(child, "localpm-name", &str))
					g_localpm[g_localpm_nr].name = kstrdup(str, GFP_KERNEL);
				else
					g_localpm[g_localpm_nr].name = "localpm-unknown";
				if (!of_property_read_u32(child, "localpm-base", &tmp))
					g_localpm[g_localpm_nr].base = ioremap(tmp, 0x1000);
				for (i = 0; i < MMINFRA_LOCALPM_REG_NR; i++) {
					if (!of_property_read_u32_index(child, "localpm-ofs",
						i, &tmp))
						g_localpm[g_localpm_nr].ofs[i] = tmp;
					else
						g_localpm[g_localpm_nr].ofs[i] = 0;
				}
				pr_notice("[mminfra] localpm[%d] %s base parsed\n",
					g_localpm_nr, g_localpm[g_localpm_nr].name);
				g_localpm_nr++;
			}
			of_node_put(p_subsys);
		}
	}

	if (!of_property_read_u32(g_dev->of_node, "mminfra-vlp-base", &vlp_base_pa))
		g_mminfra_util->vlp_base = ioremap(vlp_base_pa, 0x1000);
	else
		g_mminfra_util->vlp_base = NULL;

	of_property_read_u32(g_dev->of_node, "mminfra-vlp-ao-rsvd6-ofs", &(g_mminfra_util->vlp_rsvd6_ofs));
	of_property_read_u32(g_dev->of_node, "mminfra-mm1-irq-rdy-bit", &(g_mminfra_util->irq_rdy_bit));

	spin_lock_init(&mminfra_pd_lock);
#if IS_ENABLED(CONFIG_MTK_HWCCF)
	int ret = register_mtk_clk_external_api_cb(CLK_REQUEST_MMINFRA_CB, &mminfra_ctrl, NULL);
	if (ret < 0) {
		pr_notice("[mminfra] register mminfra callback fail!\n");
	}
#endif

	/* WA: Set SMMU busy after power on */
	is_set_smmu_busy = of_property_read_bool(g_dev->of_node, "is-set-smmu-busy");
	if (!of_property_read_u32(g_dev->of_node, "smmu-busy-reg", &tmp))
		smmu_busy_reg = ioremap(tmp, 0x4);
	else
		smmu_busy_reg = NULL;
	of_property_read_u32(g_dev->of_node, "smmu-busy-val", &smmu_busy_val);

	return 0;
};

static const struct of_device_id of_mminfra_util_match_tbl[] = {
	{
		.compatible = "mediatek,mminfra-util",
	},
	{}
};

static struct platform_driver mminfra_util_drv = {
	.probe = mminfra_util_probe,
	.shutdown = mminfra_util_shutdown,
	.driver = {
		.name = "mtk-mminfra-util",
		.of_match_table = of_mminfra_util_match_tbl,
	},
};

static int __init mtk_mminfra_util_init(void)
{
	s32 status;

	status = platform_driver_register(&mminfra_util_drv);
	if (status) {
		pr_notice("Failed to register MMInfra util driver(%d)\n", status);
		return -ENODEV;
	}

	return 0;
}

static void __exit mtk_mminfra_util_exit(void)
{
	platform_driver_unregister(&mminfra_util_drv);
}

module_init(mtk_mminfra_util_init);
module_exit(mtk_mminfra_util_exit);
MODULE_DESCRIPTION("MTK MMInfra util driver");
MODULE_AUTHOR("Kenny Liu<kenny.liu@mediatek.com>");
MODULE_LICENSE("GPL");
