// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#include "c2ps_regulator_policy.h"
#include <linux/math64.h>
#include <linux/string.h>


static unsigned int c2ps_regulator_debug_max_uclamp = 1000;
static unsigned int c2ps_regulator_debug_min_uclamp = 1000;
static unsigned int c2ps_regulator_bg_update_uclamp = 20;
static unsigned int c2ps_uclamp_bg_up_margin_cluster0 = 1000;
static unsigned int c2ps_uclamp_bg_up_margin_cluster1 = 1000;
static unsigned int c2ps_uclamp_bg_up_margin_cluster2 = 1000;
static unsigned int c2ps_max_cpu_idle_rate = 50;
/**************************************************************************/
int c2ps_regulator_base_update_um = 5;
int c2ps_regulator_um_min = DEFAULT_UM_MIN;
int c2ps_regulator_um_min_c0 = DEFAULT_UM_MIN;
int c2ps_regulator_um_min_c1 = DEFAULT_UM_MIN;
int c2ps_regulator_um_min_c2 = DEFAULT_UM_MIN;
int c2ps_lcore_mcore_um_ratio = 10;
int c2ps_pwr_eff_threshold = 30;
bool enable_dyna_lm_um_ratio;
int c2ps_adjust_ineff_cpu_freq_step = 1;
static int c2ps_regulator_um_max = 125;
static int c2ps_converge_target = 50;
static int c2ps_um_monitor;
static int c2ps_safe_idle_rate = 10;
static int lat_th = 1500;
static int c2ps_regulator_base_update_um_multiplier = 1;
/**************************************************************************/
module_param(enable_dyna_lm_um_ratio, bool, 0644);
module_param(c2ps_regulator_base_update_um, int, 0644);
module_param(c2ps_regulator_um_min, int, 0644);
module_param(c2ps_regulator_um_min_c0, int, 0644);
module_param(c2ps_regulator_um_min_c1, int, 0644);
module_param(c2ps_regulator_um_min_c2, int, 0644);
module_param(c2ps_regulator_um_max, int, 0644);
module_param(c2ps_safe_idle_rate, int, 0644);
module_param(c2ps_lcore_mcore_um_ratio, int, 0644);
module_param(c2ps_um_monitor, int, 0644);
/**************************************************************************/

/**
 * @brief      map to C2PS_REGULATOR_MODE_FIX
 */
void c2ps_regulator_policy_fix_uclamp(struct regulator_req *req)
{
	c2ps_info_lock(&req->tsk_info->mlock);
	C2PS_LOGD("task_id (%d) use fix uclamp policy", req->tsk_info->task_id);
	req->tsk_info->latest_uclamp = req->tsk_info->default_uclamp;
	set_uclamp(req->tsk_info->pid,
		req->tsk_info->default_uclamp,
		req->tsk_info->default_uclamp);

	if (unlikely(req->tsk_info->is_enable_dep_thread)) {
		int _i = 0;

		for (; _i < MAX_DEP_THREAD_NUM; _i++) {
			if (req->tsk_info->dep_thread[_i] <= 0)
				break;
			C2PS_LOGD("thread (%d) set dep thread: %d",
				req->tsk_info->pid, req->tsk_info->dep_thread[_i]);
			set_uclamp(req->tsk_info->dep_thread[_i],
				req->tsk_info->default_uclamp,
				req->tsk_info->default_uclamp);
		}
	}
	c2ps_info_unlock(&req->tsk_info->mlock);
}

/**
 * @brief      map to C2PS_REGULATOR_MODE_DEBUG
 * Tuning Param:
 *	- c2ps_regulator_debug_max_uclamp
 *	- c2ps_regulator_debug_min_uclamp
 */
void c2ps_regulator_policy_debug_uclamp(struct regulator_req *req)
{
	c2ps_info_lock(&req->tsk_info->mlock);
	C2PS_LOGD("task_id (%d) use fix uclamp policy", req->tsk_info->task_id);
	req->tsk_info->latest_uclamp = c2ps_regulator_debug_max_uclamp;
	set_uclamp(req->tsk_info->pid,
		c2ps_regulator_debug_max_uclamp,
		c2ps_regulator_debug_min_uclamp);

	if (unlikely(req->tsk_info->is_enable_dep_thread)) {
		int _i = 0;

		for (; _i < MAX_DEP_THREAD_NUM; _i++) {
			if (req->tsk_info->dep_thread[_i] <= 0)
				break;
			C2PS_LOGD("thread (%d) set dep thread: %d",
				req->tsk_info->pid, req->tsk_info->dep_thread[_i]);
			set_uclamp(req->tsk_info->dep_thread[_i],
				c2ps_regulator_debug_max_uclamp,
				c2ps_regulator_debug_max_uclamp);
		}
	}
	c2ps_info_unlock(&req->tsk_info->mlock);
}

/**
 * @brief      map to C2PS_REGULATOR_BGMODE_SIMPLE
 * Tuning Param:
 *  - c2ps_uclamp_bg_up_margin
 *  - c2ps_regulator_bg_update_uclamp
 *  - c2ps_uclamp_bg_up_margin_cluster0
 *  - c2ps_uclamp_bg_up_margin_cluster1
 *  - c2ps_uclamp_bg_up_margin_cluster2
 */
void c2ps_regulator_bgpolicy_simple(struct regulator_req *req)
{
	int cluster_index = 0;
	unsigned int *_bg_uclamp_up_margin[3] = {
			&c2ps_uclamp_bg_up_margin_cluster0,
			&c2ps_uclamp_bg_up_margin_cluster1,
			&c2ps_uclamp_bg_up_margin_cluster2};
	struct cpu_info *g_cpu_info = get_cpu_info();

	if (unlikely(!req->glb_info || !g_cpu_info))
		return;

	for (; cluster_index < c2ps_nr_clusters; cluster_index++) {
		int *_cur_bg_uclamp = &(req->glb_info->curr_max_uclamp[cluster_index]);
		int cpu = g_cpu_info->cluster_first_cpu[cluster_index];
		int _uclamp_max_floor;
		int *_uclamp_max_ceiling = &(req->glb_info->uclamp_max_ceiling[cluster_index]);
		int _max_uclamp_max = (int)(req->glb_info->max_uclamp[cluster_index]
				      * (100 + (*_bg_uclamp_up_margin[cluster_index])) / 100);

		c2ps_info_lock(&req->glb_info->mlock);
		_uclamp_max_floor = req->glb_info->use_uclamp_max_floor?
							req->glb_info->uclamp_max_floor[cluster_index]:0;
		c2ps_info_unlock(&req->glb_info->mlock);
		C2PS_LOGD("cluster: %d, uclamp_max_floor: %d", cluster_index, _uclamp_max_floor);

		if (unlikely(cpu < 0))
			continue;

		if ((*_bg_uclamp_up_margin[cluster_index]) == 0 &&
			 req->glb_info->need_update_bg[1 + cluster_index] >= 0 &&
			 !req->glb_info->special_uclamp_max[cluster_index])
			continue;

		if (req->glb_info->need_update_bg[1 + cluster_index] == 2) {
			*_uclamp_max_ceiling = MAX_UCLAMP;
			*_cur_bg_uclamp = MAX_UCLAMP;
		} else if (req->glb_info->need_update_bg[1 + cluster_index] == 1) {
			_max_uclamp_max = max(_max_uclamp_max, *_uclamp_max_ceiling);
			*_cur_bg_uclamp += c2ps_regulator_bg_update_uclamp;
			*_cur_bg_uclamp = min(*_cur_bg_uclamp, _max_uclamp_max);
		} else if (req->glb_info->need_update_bg[1 + cluster_index] <= -1) {
			*_uclamp_max_ceiling = _max_uclamp_max;
			*_cur_bg_uclamp -= c2ps_regulator_bg_update_uclamp;
			*_cur_bg_uclamp = max(*_cur_bg_uclamp,
						req->glb_info->max_uclamp[cluster_index]);
		} else {
			continue;
		}
		*_cur_bg_uclamp = max(*_cur_bg_uclamp, _uclamp_max_floor);
		*_cur_bg_uclamp = min(*_cur_bg_uclamp, c2ps_get_cpu_max_uclamp(cpu));
		set_gear_uclamp_max(cluster_index, *_cur_bg_uclamp);
	}

	c2ps_bg_info_systrace(
		"cluster_0_util=%d cluster_1_util=%d cluster_2_util=%d cluster_0_freq=%ld cluster_1_freq=%ld cluster_2_freq=%ld",
		req->glb_info->curr_max_uclamp[0], req->glb_info->curr_max_uclamp[1],
		req->glb_info->curr_max_uclamp[2],
		c2ps_get_cluster_uclamp_freq(0, req->glb_info->curr_max_uclamp[0]),
		c2ps_get_cluster_uclamp_freq(1, req->glb_info->curr_max_uclamp[1]),
		c2ps_get_cluster_uclamp_freq(2, req->glb_info->curr_max_uclamp[2]));
	c2ps_main_systrace(
		"special_cluster_0_util=%d special_cluster_1_util=%d special_cluster_2_util=%d ",
		req->glb_info->special_uclamp_max[0], req->glb_info->special_uclamp_max[1],
		req->glb_info->special_uclamp_max[2]);
	C2PS_LOGD("debug: uclamp max: %d, %d, %d special uclamp max: %d, %d, %d",
			  req->glb_info->curr_max_uclamp[0],
			  req->glb_info->curr_max_uclamp[1],
			  req->glb_info->curr_max_uclamp[2],
			  req->glb_info->special_uclamp_max[0],
			  req->glb_info->special_uclamp_max[1],
			  req->glb_info->special_uclamp_max[2]);
}

static void _update_cpu_freq_adjust_duration(int new_update_val, bool transient)
{
	static unsigned long relay_jiffies;
	int update_val, cluster_index;

	if (!c2ps_is_ctx_opt_enable(C2PS_FREQ_UPDATE_OPT))
		return;

	/* update value every 1000/8ms in steady-state */
	if (likely(!transient && abs(jiffies - relay_jiffies) < (HZ >> 3)))
		return;

	relay_jiffies = jiffies;
	/*
	 * when !transient, use DEFAULT_CPU_FREQ_ADJUST_NS directly to prevent user
	 * from inputing wrong default value
	 */
	update_val = transient? new_update_val : DEFAULT_CPU_FREQ_ADJUST_NS;
	C2PS_LOGD("transient: %d, update_val: %d",
		transient, update_val);
	c2ps_main_systrace("transient: %d, update_val: %d",
		transient, update_val);

	for (cluster_index = 0; cluster_index < c2ps_nr_clusters; cluster_index++) {
		c2ps_set_sugov_up_rate_limit_us_wrapper(cluster_index, update_val);
		c2ps_set_sugov_down_rate_limit_us_wrapper(cluster_index, update_val);
	}
}

static void _update_camera_preempt(bool new_update_val, bool transient)
{
	static bool is_default_val;
	int update_val;

	if (!c2ps_is_ctx_opt_enable(C2PS_PREEMPT_OPT))
		return;

	if (likely(!transient && is_default_val))
		return;

	is_default_val = !transient;

	/*
	 * when !transient, take true directly to prevent user from inputing wrong
	 * default value
	 */
	update_val = transient? new_update_val : true;
	C2PS_LOGD("transient: %d, is_default_val: %d, update_val: %d",
		transient, is_default_val, update_val);

	c2ps_set_sched_camera_preempt_wrapper(update_val);
}

/**
 * @brief      map to C2PS_REGULATOR_BGMODE_UM_STABLE_DEFAULT
 */
void c2ps_regulator_bgpolicy_um_stable_default(struct regulator_req *req)
{
	int cluster_index = 0;
	int curr_um = 0;
	int curr_um_by_cluster[MAX_NUMBER_OF_CLUSTERS] = {0,0,0};
	bool decrease_um = true;
	bool increase_um = false;
	bool dangerous_idle_rate = false;
	u32 runnable_count_sum = 0;
	int um_step = c2ps_regulator_base_update_um;
	enum c2ps_guided_index guided_index = C2PS_GUIDED_INDEX_NONE;

	if (unlikely(!req->glb_info))
		return;

	curr_um = req->glb_info->curr_um_idle;

	for (; cluster_index < c2ps_nr_clusters; cluster_index++) {
		if (req->glb_info->need_update_bg[1 + cluster_index] > 0) {
			decrease_um = false;
			increase_um = true;
			guided_index = C2PS_GUIDED_INDEX_IDLE;
		}

		if (req->glb_info->need_update_bg[1 + cluster_index] == 2)
			dangerous_idle_rate = true;
		runnable_count_sum += req->glb_info->runnable_count[cluster_index];
	}

	if (req->glb_info->is_new_long_period) {
		c2ps_adaptive_adjust_cpu_freq_ceiling(req);
		if (increase_um)
			req->glb_info->user_idle_alert_prefer_um += um_step;
		else if (decrease_um)
			req->glb_info->user_idle_alert_prefer_um -= um_step;
		req->glb_info->user_idle_alert_prefer_um =
			min(c2ps_regulator_um_max,
				max(req->glb_info->user_idle_alert_prefer_um, c2ps_regulator_um_min));
	}

	if (enable_runnable_monitor) {
		if (req->glb_info->runnable_count_signal == C2PS_RUNNABLE_DANGER) {
			C2PS_LOGD("not safe idle due to runnable_count: %u, availabe_cpus: %d",
				runnable_count_sum, req->glb_info->available_cpus);
			decrease_um = false;
			increase_um = true;
			guided_index = (guided_index == C2PS_GUIDED_INDEX_IDLE) ?
				C2PS_GUIDED_INDEX_IDLE_AND_RUNNABLE : C2PS_GUIDED_INDEX_RUNNABLE;
			um_step *= c2ps_regulator_base_update_um_multiplier;
		} else if (req->glb_info->runnable_count_signal == C2PS_RUNNABLE_NONDEC) {
			C2PS_LOGD("runnable_count non-decreasing: %u, availabe_cpus: %d, keep um",
				runnable_count_sum, req->glb_info->available_cpus);
			decrease_um = false;
		} else if (req->glb_info->runnable_count_signal == C2PS_RUNNABLE_DEC) {
			C2PS_LOGD("runnable_count decreasing: %u, availabe_cpus: %d, decrease um",
				runnable_count_sum, req->glb_info->available_cpus);
			decrease_um = true;
			increase_um = false;
			guided_index = (guided_index == C2PS_GUIDED_INDEX_IDLE) ?
				 C2PS_GUIDED_INDEX_IDLE_AND_RUNNABLE : C2PS_GUIDED_INDEX_RUNNABLE;
		}
		/*
		 * Ensure that um is only updated once
		 * within the same idle rate monitor period
		 */
		if (guided_index == C2PS_GUIDED_INDEX_IDLE) {
			if (req->glb_info->um_updated_by_idle) {
				decrease_um = false;
				increase_um = false;
			} else {
				req->glb_info->um_updated_by_idle = true;
			}
		}
	}
	if (increase_um)
		curr_um += um_step;
	else if (decrease_um)
		curr_um -= c2ps_regulator_base_update_um;

	if (req->glb_info->user_idle_alert_prefer) {
		if (curr_um < req->glb_info->user_idle_alert_prefer_um)
			guided_index = C2PS_GUIDED_INDEX_IDLE;
		curr_um = max(curr_um, req->glb_info->user_idle_alert_prefer_um);
	}

	if (dangerous_idle_rate) {
		curr_um = max(curr_um, 100);
		_update_cpu_freq_adjust_duration(0, true);
		/* re-enable preemption */
		_update_camera_preempt(false, true);
	} else {
		_update_cpu_freq_adjust_duration(DEFAULT_CPU_FREQ_ADJUST_NS, false);
		_update_camera_preempt(true, false);
	}

	if (need_by_cluster_um_min()) {
		curr_um_by_cluster[0] = min(c2ps_regulator_um_max, max(curr_um, c2ps_regulator_um_min_c0));
		curr_um_by_cluster[1] = min(c2ps_regulator_um_max, max(curr_um, c2ps_regulator_um_min_c1));
		curr_um_by_cluster[2] = min(c2ps_regulator_um_max, max(curr_um, c2ps_regulator_um_min_c2));
		c2ps_lcore_mcore_um_ratio = 10;
		/* ensure the um of each core can increase normally */
		curr_um = min(min(curr_um_by_cluster[0], curr_um_by_cluster[1]), curr_um_by_cluster[2]);
	} else {
		c2ps_decide_um_ratio(req);
		curr_um_by_cluster[0] = min(c2ps_regulator_um_max, max(curr_um, c2ps_regulator_um_min));
		curr_um_by_cluster[1] =
			min(c2ps_regulator_um_max, max(curr_um*10/c2ps_lcore_mcore_um_ratio, c2ps_regulator_um_min));
		curr_um_by_cluster[2] = min(curr_um_by_cluster[0], curr_um_by_cluster[1]);
		c2ps_lcore_mcore_um_ratio = curr_um*10/curr_um_by_cluster[1];
		curr_um = curr_um_by_cluster[0];
	}

	cluster_index = 0;
	for (; cluster_index < c2ps_nr_clusters; cluster_index++)
		c2ps_set_util_margin(cluster_index, curr_um_by_cluster[cluster_index]);

	req->glb_info->curr_um_idle = curr_um;

	c2ps_bg_info_um_default_systrace(
		"curr_um=%d um_per_cluster=%d|%d|%d runnable_cnt_per_cluster=%u|%u|%u guided_index=%d um_ratio=%d",
		curr_um, curr_um_by_cluster[0], curr_um_by_cluster[1], curr_um_by_cluster[2],
		req->glb_info->runnable_count[0], req->glb_info->runnable_count[1], req->glb_info->runnable_count[2],
		guided_index, c2ps_lcore_mcore_um_ratio);
	C2PS_LOGD(
		"debug: curr_um=%d um_per_cluster=%d|%d|%d runnable_cnt_per_cluster=%u|%u|%u guided_index=%d um_ratio=%d",
		curr_um, curr_um_by_cluster[0], curr_um_by_cluster[1], curr_um_by_cluster[2],
		req->glb_info->runnable_count[0], req->glb_info->runnable_count[1], req->glb_info->runnable_count[2],
		guided_index, c2ps_lcore_mcore_um_ratio);
}

static int _cal_latency_um(
	struct regulator_req *req,
	struct um_table_item *cur_item,
	struct um_table_item *prev_item)
{
	int latency_um = req->glb_info->curr_um;
	u64 est_latency_diff = cur_item->latency - prev_item->latency;
	u64 est_latency_1 = cur_item->latency + est_latency_diff;
	u64 est_latency_2 = cur_item->latency +  2 * est_latency_diff;
	u32 latency_spec = req->anc_info->latency_spec;
	int64_t converge_lat_val =
		(cur_item->lat_est.est_err - cur_item->lat_est.min_est_err) * 100 /
				cur_item->lat_est.min_est_err;

	if (unlikely(cur_item->latency > prev_item->latency + lat_th)) {
		prev_item->latency = (cur_item->latency + prev_item->latency)/2;
		prev_item->lat_est.est_val = prev_item->latency;
	}

	if (converge_lat_val > c2ps_converge_target) {
		C2PS_LOGD("latency not converge yet: %lld", converge_lat_val);
		goto skip_lat_um;
	}
	if (cur_item->latency >= prev_item->latency) {
		if (est_latency_1 < latency_spec &&
			est_latency_2 < latency_spec)
			latency_um -= c2ps_regulator_base_update_um;
		else if (est_latency_1 > latency_spec)
			latency_um += c2ps_regulator_base_update_um;
	} else {
		C2PS_LOGD("prev_latency is larger (%llu, %llu)",
			prev_item->latency, cur_item->latency);
		prev_item->latency = cur_item->latency;
	}

skip_lat_um:
	C2PS_LOGD(
		"check anchor %d latency: %llu prev_latency: %llu est_diff: %llu est_1: %llu est_2: %llu latency_spec: %u latency_um: %d, cur_um: %d, hit latency: %d",
		req->anc_info->anchor_id, cur_item->latency, prev_item->latency,
		est_latency_diff, est_latency_1, est_latency_2, latency_spec,
		latency_um, req->glb_info->curr_um, latency_um>req->glb_info->curr_um);

	return latency_um;
}

static int _cal_jitter_um(
	struct regulator_req *req,
	struct um_table_item *cur_item,
	struct um_table_item *prev_item)
{
	int jitter_um = req->glb_info->curr_um;

	cur_item->jitter_total_access++;
	if (cur_item->jitter < req->anc_info->jitter_spec) {
		bool decrease_jitter_um = true;
		int _possible_next_um = max(jitter_um - c2ps_regulator_base_update_um,
								c2ps_regulator_um_min);
		struct um_table_item *_possible_next_item =
				c2ps_find_um_table_by_um(req->anc_info, _possible_next_um);

		cur_item->jitter_hit_cnt = cur_item->jitter_hit_cnt > 0?
						cur_item->jitter_hit_cnt-1:cur_item->jitter_hit_cnt;

		if (likely(_possible_next_item &&
				_possible_next_item->jitter_total_access > 20)) {
			// 33% chance jitter larger than spec
			if (_possible_next_item->jitter_hit_cnt >
				_possible_next_item->jitter_total_access/3) {
				decrease_jitter_um = false;
				if (cur_item->um_stay_cnt > 5)
					_possible_next_item->jitter_hit_cnt -= 3;
			}
		}

		if (decrease_jitter_um)
			jitter_um -= c2ps_regulator_base_update_um;
	} else {
		cur_item->jitter_hit_cnt++;

		if (likely(cur_item->jitter_total_access > 20)) {
			// 33% chance jitter larger than spec
			if (cur_item->jitter_hit_cnt > cur_item->jitter_total_access/3)
				jitter_um += c2ps_regulator_base_update_um;
		}
	}

	// reduce the jitter_total_access to prevent too large number
	if (unlikely(cur_item->jitter_total_access >= 100)) {
		cur_item->jitter_hit_cnt /= 2;
		cur_item->jitter_total_access /= 2;
	}

	return jitter_um;
}

static int _cal_sys_info_um(
	struct regulator_req *req, bool *force_use_idle_rate_um, enum c2ps_guided_index *use_sys_info_um)
{
	short _cluster_index = 0;
	bool is_safe_idle_rate = true;
	int sys_info_um = req->glb_info->curr_um;
	bool is_dangerous_idle_rate = false;

	*force_use_idle_rate_um = true;

	for (; _cluster_index < c2ps_nr_clusters; _cluster_index++) {
		if (req->glb_info->avg_cluster_idle_rate[_cluster_index] <
			c2ps_safe_idle_rate) {
			is_safe_idle_rate = false;
			*use_sys_info_um = C2PS_GUIDED_INDEX_IDLE;
		}
		if (req->glb_info->avg_cluster_idle_rate[_cluster_index] <
					c2ps_max_cpu_idle_rate) {
			*force_use_idle_rate_um = false;
		}
		if (req->glb_info->need_update_bg[1 + _cluster_index] == 2)
			is_dangerous_idle_rate = true;
	}

	if (!is_safe_idle_rate || *use_sys_info_um)
		sys_info_um += (c2ps_regulator_base_update_um_multiplier * c2ps_regulator_base_update_um);
	else
		sys_info_um -= c2ps_regulator_base_update_um;

	if (is_dangerous_idle_rate) {
		sys_info_um = max(sys_info_um, 100);
		_update_cpu_freq_adjust_duration(0, true);
		/* re-enable preemption */
		_update_camera_preempt(false, true);
	} else {
		_update_cpu_freq_adjust_duration(DEFAULT_CPU_FREQ_ADJUST_NS, false);
		_update_camera_preempt(true, false);
	}

	return sys_info_um;
}

/**
 * @brief      map to C2PS_REGULATOR_BGMODE_UM_STABLE
 */
void c2ps_regulator_bgpolicy_um_stable(struct regulator_req *req)
{
	int curr_um = req->glb_info->curr_um;
	int action_um = 0;
	int action_m_core_um = 0;
	int prev_um = min(curr_um + c2ps_regulator_base_update_um, c2ps_regulator_um_max);
	struct um_table_item *_item = c2ps_find_um_table_by_um(req->anc_info, curr_um);
	struct um_table_item *_prev_item = c2ps_find_um_table_by_um(req->anc_info, prev_um);
	bool need_update_um = true;
	int latency_um = 0;
	int jitter_um = 0;
	int sys_info_um = 0;
	bool force_use_idle_rate_um = false;
	enum c2ps_guided_index use_sys_info_um = C2PS_GUIDED_INDEX_NONE;

	if (unlikely(!_item))
		return;

	req->glb_info->curr_runnable_boost_um = 0;
	c2ps_adaptive_adjust_cpu_freq_ceiling(req);

	if (likely(_item && _prev_item)) {
		sys_info_um = _cal_sys_info_um(req, &force_use_idle_rate_um, &use_sys_info_um);
		if (req->anc_info->latency_spec > 0)
			latency_um = _cal_latency_um(req, _item, _prev_item);
		if (req->anc_info->jitter_spec > 0)
			jitter_um = _cal_jitter_um(req, _item, _prev_item);
	}

	action_um = max(sys_info_um, max(latency_um, jitter_um));
	if (force_use_idle_rate_um)
		action_um = sys_info_um;

	C2PS_LOGD(
		"force_use_idle_rate_um: %d, use_sys_info_um: %d, action_um: %d, sys_info_um: %d, latency_um: %d, jitter_um: %d",
		force_use_idle_rate_um, use_sys_info_um, action_um, sys_info_um, latency_um, jitter_um);
	c2ps_main_systrace(
		"force_use_idle_rate_um: %d, use_sys_info_um: %d, action_um: %d, sys_info_um: %d, latency_um: %d, jitter_um: %d",
		force_use_idle_rate_um, use_sys_info_um, action_um, sys_info_um, latency_um, jitter_um);

	if (action_um > curr_um) {
		if (req->glb_info->um_vote.vote_result > 0)
			need_update_um = false;
		req->glb_info->um_vote.vote_result = 1;
	} else if (action_um == curr_um) {
		if (req->glb_info->um_vote.vote_result < 0)
			req->glb_info->um_vote.vote_result = 0;
		need_update_um = false;
	} else if (action_um < curr_um) {
		need_update_um = false;
		if (req->glb_info->um_vote.vote_result < 0 &&
			req->anc_info->is_last_anchor)
			need_update_um = true;
	}

	c2ps_decide_um_ratio(req);

	if (need_update_um) {
		action_um = min(c2ps_regulator_um_max,
							max(action_um, c2ps_regulator_um_min));

		action_m_core_um = min(c2ps_regulator_um_max,
						max(action_um*10/c2ps_lcore_mcore_um_ratio, c2ps_regulator_um_min));
		c2ps_lcore_mcore_um_ratio = action_um*10/action_m_core_um;

		c2ps_set_util_margin(0, action_um);
		c2ps_set_util_margin(1, action_m_core_um);
		c2ps_set_util_margin(2, min(action_um, action_m_core_um));

		req->glb_info->curr_um = action_um;
		c2ps_um_monitor = action_um;
		_item->um_stay_cnt = 0;

		C2PS_LOGD(
			"anchor id: %d, update um to %d, m_core_um: %d, is_last_anchor: %d",
			req->anc_info->anchor_id, action_um, action_m_core_um, req->anc_info->is_last_anchor);
	} else {
		_item->um_stay_cnt++;
	}

	C2PS_LOGD("anchor_id=%d um=%d latency=%llu jitter=%llu est_err=%lld min_est_err=%lld",
		req->anc_info->anchor_id, req->glb_info->curr_um,
		_item->latency, _item->jitter,
		_item->lat_est.est_err, _item->lat_est.min_est_err);
	C2PS_LOGD("um=%d runnable_cnt_0=%u runnable_cnt_1=%u runnable_cnt_2=%u um_ratio=%d",
		req->glb_info->curr_um,
		req->glb_info->runnable_count[0], req->glb_info->runnable_count[1], req->glb_info->runnable_count[2],
		c2ps_lcore_mcore_um_ratio);
	c2ps_bg_info_um_systrace(
		"stable state anchor_id=%d um=%d latency=%llu(%u) jitter=%llu(%u) est_err=%lld(%lld) um_ratio=%d",
		req->anc_info->anchor_id, req->glb_info->curr_um, _item->latency, req->anc_info->latency_spec,
		_item->jitter, req->anc_info->jitter_spec, _item->lat_est.est_err,
		_item->lat_est.min_est_err, c2ps_lcore_mcore_um_ratio);

	if (req->anc_info->is_last_anchor)
		req->glb_info->um_vote.vote_result = -1;
}

/**
 * @brief      map to C2PS_REGULATOR_BGMODE_UM_TRANSIENT
 */
void c2ps_regulator_bgpolicy_um_transient(struct regulator_req *req)
{
	int action_um = 125;

	if (unlikely(req->glb_info->overwrite_util_margin ||
				req->glb_info->decided_um_placeholder_val)) {
		action_um = max(req->glb_info->overwrite_util_margin,
						req->glb_info->decided_um_placeholder_val);
	}

	c2ps_adaptive_adjust_cpu_freq_ceiling(req);

	_update_cpu_freq_adjust_duration(0, true);
	c2ps_set_util_margin(0, action_um);
	c2ps_set_util_margin(1, action_um);
	c2ps_set_util_margin(2, action_um);
	if (enable_dyna_isolation) {
		core_ctl_set_min_cpus(1, 3, 2, 1);
		update_available_cpus();
	}
	C2PS_LOGD("transient state um=%d", action_um);
	c2ps_bg_info_um_systrace("transient state um=%d", action_um);

	req->glb_info->curr_um = max(req->glb_info->curr_um, 100);
	req->glb_info->curr_um_idle = max(req->glb_info->curr_um_idle, 100);
	req->glb_info->user_idle_alert_prefer_um =
		max(req->glb_info->user_idle_alert_prefer_um, 100);
}

void c2ps_regulator_bgpolicy_um_runnable_boost(struct regulator_req *req)
{
	int *action_um = &(req->glb_info->curr_runnable_boost_um);

	if (*action_um == 0)
		*action_um = req->glb_info->curr_um;

	*action_um += c2ps_regulator_base_update_um;
	*action_um = min(*action_um , 125);
	c2ps_set_util_margin(0, *action_um);
	c2ps_set_util_margin(1, *action_um);
	c2ps_set_util_margin(2, *action_um);
	C2PS_LOGD("runnable boost state um=%d", *action_um);
	c2ps_bg_info_um_systrace("runnable boost state um=%d", *action_um);

	req->glb_info->curr_um = max(req->glb_info->curr_um, *action_um);
}

void c2ps_decide_um_ratio(struct regulator_req *req)
{
	if (enable_dyna_lm_um_ratio) {
		struct cpu_info *g_cpu_info = get_cpu_info();
		int l_pwr_eff, m_pwr_eff, l_freq, m_freq;

		if (unlikely(!g_cpu_info || !req->glb_info))
			return;

		l_pwr_eff = c2ps_cal_pwr_eff(0, g_cpu_info);
		m_pwr_eff = c2ps_cal_pwr_eff(1, g_cpu_info);
		l_freq = c2ps_get_cur_cpu_freq(g_cpu_info->cluster_first_cpu[0]);
		m_freq = c2ps_get_cur_cpu_freq(g_cpu_info->cluster_first_cpu[1]);

		if (l_freq <= 0 || m_freq <= 0 || l_pwr_eff <= 0 || m_pwr_eff <= 0)
			return;
		else if (m_freq > req->glb_info->scn_cpu_freq_floor[1] &&
				(m_pwr_eff - l_pwr_eff) > c2ps_pwr_eff_threshold)
			c2ps_lcore_mcore_um_ratio += 1;
		else if (l_freq > req->glb_info->scn_cpu_freq_floor[0] &&
				(l_pwr_eff - m_pwr_eff) > c2ps_pwr_eff_threshold)
			c2ps_lcore_mcore_um_ratio -= 1;

		C2PS_LOGD(
			"cluster0: freq=%d pwr_eff=%d, cluster1: freq=%d pwr_eff=%d, um ratio: %d",
			l_freq, l_pwr_eff, m_freq, m_pwr_eff, c2ps_lcore_mcore_um_ratio);
		c2ps_main_systrace(
			"cluster0: freq=%d pwr_eff=%d, cluster1: freq=%d pwr_eff=%d, um ratio: %d",
			l_freq, l_pwr_eff, m_freq, m_pwr_eff, c2ps_lcore_mcore_um_ratio);
		c2ps_lcore_mcore_um_ratio = max(C2PS_UM_RATIO_LOWER_BOUND,
			min(c2ps_lcore_mcore_um_ratio, C2PS_UM_RATIO_UPPER_BOUND));
	} else if (unlikely(c2ps_lcore_mcore_um_ratio != 10)) {
		c2ps_lcore_mcore_um_ratio = 10;
	}
}

void c2ps_adaptive_adjust_cpu_freq_ceiling(struct regulator_req *req)
{
	int cluster_index = 0;
	int cluster_freq;
	struct cpu_info *g_cpu_info = get_cpu_info();
	unsigned long target_opp;

	if (unlikely(!req->glb_info || !g_cpu_info))
		return;
	for (; cluster_index < c2ps_nr_clusters; cluster_index++) {
		/* request from user */
		if (req->glb_info->single_shot_enable_ineff_cpufreq_cnt) {
			c2ps_update_cpu_freq_ceiling(cluster_index, FREQ_QOS_MAX_DEFAULT_VALUE);
			continue;
		}
		if (req->glb_info->ineff_cpu_freq[cluster_index] > 0) {
			int active_ineff_cpu_freq = req->glb_info->ineff_cpu_freq[cluster_index];

			/* Used to overwrite setting at request stage */
			if (req->glb_info->req_ineff_cpu_freq[cluster_index] > 0)
				active_ineff_cpu_freq = req->glb_info->req_ineff_cpu_freq[cluster_index];
			cluster_freq = c2ps_get_target_cpu_freq(g_cpu_info->cluster_first_cpu[cluster_index]);
			target_opp = pd_get_freq_opp_legacy(g_cpu_info->cluster_first_cpu[cluster_index],
				req->glb_info->ineff_cpu_freq_dyna[cluster_index]);
			/* begin of request ineff. freq setting */
			if (unlikely(req->glb_info->req_ineff_signal[cluster_index] == 1)) {
				target_opp = pd_get_freq_opp_legacy(g_cpu_info->cluster_first_cpu[cluster_index],
					active_ineff_cpu_freq);
				req->glb_info->req_ineff_signal[cluster_index] = 0;
			/* end of request ineff. freq setting */
			} else if (unlikely(req->glb_info->req_ineff_signal[cluster_index] == -1)) {
				target_opp = min(target_opp,
					pd_get_freq_opp_legacy(g_cpu_info->cluster_first_cpu[cluster_index],
						active_ineff_cpu_freq));
				req->glb_info->req_ineff_signal[cluster_index] = 0;
			/* dangerous idle state, increase the ineff. cpu frequency */
			} else if ((req->glb_info->avg_cluster_idle_rate[cluster_index] < background_idlerate_dangerous
				&& cluster_freq >= req->glb_info->ineff_cpu_freq_dyna[cluster_index])) {
				/* increase the ineff. cpu frequency by one step */
				target_opp = max(target_opp - c2ps_adjust_ineff_cpu_freq_step, 0);
			/* safe idle state, decrease the ineff. cpu frequency */
			} else if (req->glb_info->ineff_cpu_freq_dyna[cluster_index] > active_ineff_cpu_freq) {
				/* decrease the ineff. cpu frequency by one step */
				target_opp = min(target_opp + c2ps_adjust_ineff_cpu_freq_step,
					pd_get_freq_opp_legacy(g_cpu_info->cluster_first_cpu[cluster_index],
						active_ineff_cpu_freq));
			} else {
				/* keep the ineff. cpu frequency */
				continue;
			}

			req->glb_info->ineff_cpu_freq_dyna[cluster_index] =
				pd_get_opp_freq_legacy(g_cpu_info->cluster_first_cpu[cluster_index], target_opp);
			c2ps_update_cpu_freq_ceiling(cluster_index, req->glb_info->ineff_cpu_freq_dyna[cluster_index]);

			C2PS_LOGD("cluster=%d, idle rate=%d, current_freq=%d, updated ceiling=%d, opp=%lu",
				cluster_index, req->glb_info->avg_cluster_idle_rate[cluster_index], cluster_freq,
				req->glb_info->ineff_cpu_freq_dyna[cluster_index], target_opp);
			c2ps_main_systrace("cluster=%d, idle rate=%d, current_freq=%d, updated ceiling=%d, opp=%lu",
				cluster_index, req->glb_info->avg_cluster_idle_rate[cluster_index], cluster_freq,
				req->glb_info->ineff_cpu_freq_dyna[cluster_index], target_opp);
		}
	}
}
