// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */
#include <linux/kthread.h>
#include <linux/delay.h>
#include <linux/sched.h>
#include <linux/of.h>
#include "videogo_driver.h"
#include "videogo_public.h"
#include "videogo_policy_table.h"
#include "videogo_service_utils.h"

#define MIN_INT (-0x7fffffff-1)

#define MAX_SESSIONS 16
#define OPP_IDX_MAX_FREQ 0
#define OPP_IDX_MIN_FREQ 56
#define OPP_STEP_MIN 1
#define OPP_STEP_DEFAULT 16
#define VENC_BUSY_LOWER_THRESHOLD 900	// utilization >= 90%
#define VENC_BUSY_UPPER_THRESHOLD 1100	// utilization <= 105%
#define STABLE_COUNT_LIMIT 4
#define DELAY_COUNT_LIMIT 4
#define FPS_TOLERANCE 3

#define MARGIN_MIN_LIMIT -55
#define MARGIN_MAX_LIMIT 20
#define MARGIN_DFLT_VALUE 0
#define MARGIN_STEP_SIZE 15

/*
 * Cooling Period Mechanism:
 *
 * Purpose: Prevent margin value from decreasing too rapidly, which could
 *          cause performance fluctuations. System stability must be proven
 *          before allowing margin reduction.
 *
 * How it works:
 *   - margin_cooling_off_remain_time acts as a "stability counter"
 *   - Counter decrements every CHECK_INTERVAL_MS (500ms) when system is stable
 *   - Counter resets to MARGIN_COOLING_OFF_TIME (3) when margin increases
 *     (indicates system instability)
 *   - When counter reaches 0: system has been stable for 3 * 500ms = 1.5 seconds
 *   - Only then can margin be decreased if usage conditions are met
 *
 * State transitions:
 *   HIGH_LOAD → margin increases, timer resets to 3
 *   STABLE → timer counts down (3 → 2 → 1 → 0)
 *   STABLE + timer=0 + LOW_LOAD → margin decreases, timer resets to 3
 */
#define MARGIN_COOLING_OFF_TIME 3
#define CHECK_INTERVAL_MS 500

int dts_gpu_min_opp_val;

// CPU margin control threshold parameters (configurable via sysfs)
int margin_cpul_usage_lower = 50;      // Lower threshold for little cluster total usage
int margin_cpul_usage_upper = 200;     // Upper threshold for little cluster total usage
int margin_cpul_max_usage_thres = 85;  // Threshold for little cluster max single-core usage
int margin_cpul_usage_high = 250;      // High threshold for little cluster total usage
int margin_cooling_off_remain_time = MARGIN_COOLING_OFF_TIME;

static struct task_struct *margin_control_task;

struct transcode_session_ctx {
	int pid;
	bool active;
	bool initialized;
	bool locked;
	int init_boost_fps;
	int target_opp_idx;
	int stable_counter;
	int delay_counter;
	int last_fps;
	int opp_step;
};

static struct transcode_session_ctx g_sessions[MAX_SESSIONS];
static int last_alive_count[CODEC_TYPE_COUNT];

// Margin history tracking
struct margin_history margin_hist = {
	.enabled = true,
	.usage_threshold = 85,
	.consecutive_low_load_count = 0,
	.explore_threshold = 6,  // 6 periods * 500ms = 3 seconds of sustained low load
};

int lowlatencydec_count;
int sec_count[CODEC_TYPE_COUNT] = { 0 };

static void set_service_info(int scenario_id, int policy_id, int param_cnt, int *params, const char *name)
{
	int ret;
	char log_msg[LOG_MSG_LEN];
	struct vgo_powerhal_msg msg = {0};

	ret = snprintf(log_msg, LOG_MSG_LEN, "acq %s", name);
	if (ret < 0 || ret >= LOG_MSG_LEN) {
		strscpy(log_msg, "log error", LOG_MSG_LEN);
		log_msg[LOG_MSG_LEN - 1] = '\0';
	}

	mtk_vgo_debug("%s: sid=%d, pid=%d, pcnt=%d", log_msg, scenario_id, policy_id, param_cnt);
	msg.scenario_id = scenario_id;
	msg.policy_id = policy_id;
	if (param_cnt > VGO_MAX_PARAMS)
		param_cnt = VGO_MAX_PARAMS;
	msg.param_cnt = param_cnt;
	for(int i = 0; i < param_cnt; i++)
		msg.params[i] = params[i];

	videogo_service_put(&msg);
}

static void set_gpu_min_opp(int opp_idx)
{
	int sid = VGO_TRANS, pid = VGO_GPU_FREQ_MIN;
	int g_current_min_opp = scenario_table[sid].policy_params[pid][0];


	if (opp_idx < OPP_IDX_MAX_FREQ)
		opp_idx = OPP_IDX_MAX_FREQ;
	if (opp_idx > OPP_IDX_MIN_FREQ)
		opp_idx = OPP_IDX_MIN_FREQ;

	if (g_current_min_opp != opp_idx) {
		mtk_vgo_info("[GPU Driver] Adjust Min OPP Limit: %d -> %d (Lower is Faster)",
			   g_current_min_opp, opp_idx);
		scenario_table[sid].policy_params[pid][0] = opp_idx;
		set_service_info(sid, pid, policy_table[pid].param_cnt,
				scenario_table[sid].policy_params[pid],
				policy_table[pid].name);
	}
}

static struct transcode_session_ctx *get_session_ctx(int pid)
{
	int i;

	for (i = 0; i < MAX_SESSIONS; i++)
		if (g_sessions[i].active && g_sessions[i].pid == pid)
			return &g_sessions[i];

	for (i = 0; i < MAX_SESSIONS; i++)
		if (!g_sessions[i].active) {
			memset(&g_sessions[i], 0, sizeof(struct transcode_session_ctx));
			g_sessions[i].pid = pid;
			g_sessions[i].active = true;
			g_sessions[i].opp_step = OPP_STEP_DEFAULT;
			g_sessions[i].target_opp_idx = dts_gpu_min_opp_val;
			return &g_sessions[i];
		}

	return NULL;
}

int clear_session_ctx(int pid)
{
	int i, count = 0;

	for (i = 0; i < MAX_SESSIONS; i++) {
		if (g_sessions[i].active) {
			if (g_sessions[i].pid == pid)
				memset(&g_sessions[i], 0, sizeof(struct transcode_session_ctx));
			else
				count++;
		}
	}
	if (!count)
		scenario_table[VGO_TRANS].policy_params[VGO_GPU_FREQ_MIN][0] = dts_gpu_min_opp_val;
	return count;
}

static void update_transcoding_gpu_policy(void)
{
	int min_required_gpu_opp = OPP_IDX_MIN_FREQ;
	struct inst_node *venc_node, *vdec_node, *found_vdec;
	struct transcode_session_ctx *ctx;
	bool has_session = false;

	list_for_each_entry(venc_node, &inst_list[VENC], list) {
		found_vdec = NULL;
		list_for_each_entry(vdec_node, &inst_list[VDEC], list) {
			if (vdec_node->caller_pid == venc_node->caller_pid) {
				found_vdec = vdec_node;
				break;
			}
		}
		if (!found_vdec)
			continue; // not Transcoding

		ctx = get_session_ctx(venc_node->caller_pid);

		if (!ctx)
			continue;

		// 3. get Metrics
		int current_fps = venc_node->oprate_avdvfs;
		int hw_time_us = venc_node->hw_proc_time[0];
		int venc_utilization = (hw_time_us * current_fps ) / 1000;

		if (!current_fps)
			continue;
		// stage1: initialize (the first current_fps is boost mode)
		if (!ctx->initialized) {
			ctx->init_boost_fps = current_fps;
			ctx->initialized = true;
			ctx->last_fps = current_fps;
			mtk_vgo_info("[PID %d] Init Boost: %d FPS OPP %d", ctx->pid, ctx->init_boost_fps,
				ctx->target_opp_idx);

			// GPU OPP is lower
			if (venc_utilization > VENC_BUSY_LOWER_THRESHOLD) {
				ctx->target_opp_idx -= ctx->opp_step;
				if (ctx->target_opp_idx < OPP_IDX_MAX_FREQ)
					ctx->target_opp_idx = OPP_IDX_MAX_FREQ;
				mtk_vgo_info("[PID %d] Boost! Util=%d > threshold, raise GPU freq OPP=%d",
					ctx->pid, venc_utilization, ctx->target_opp_idx);
				set_gpu_min_opp(min_required_gpu_opp);
			}
			continue;
		}
		has_session = true;

		// stage2: decision
		if (ctx->locked)
			goto policy_update;

		// check bottleneck
		int fps_diff = current_fps - ctx->last_fps;

		// find GPU sweet spot
		if (venc_utilization >= VENC_BUSY_LOWER_THRESHOLD &&
				 venc_utilization <= VENC_BUSY_UPPER_THRESHOLD) {
			if (fps_diff >= 0 && abs(fps_diff) <= FPS_TOLERANCE) {
				// FPS stable, keep decrease freq
				ctx->target_opp_idx += ctx->opp_step;
				if (ctx->target_opp_idx > OPP_IDX_MIN_FREQ)
					ctx->target_opp_idx = OPP_IDX_MIN_FREQ;
				mtk_vgo_debug("[PID %d] Stable zone, try lower GPU OPP %d",
					 ctx->pid, ctx->target_opp_idx);
			} else if (fps_diff < 0 && abs(fps_diff) >= FPS_TOLERANCE) {
				// FPS decrease, back to previous OPP and decrease the step
				ctx->target_opp_idx -= ctx->opp_step;
				if (ctx->target_opp_idx < OPP_IDX_MAX_FREQ)
					ctx->target_opp_idx = OPP_IDX_MAX_FREQ;
				if (ctx->opp_step > OPP_STEP_MIN)
					ctx->opp_step = ctx->opp_step / 2;
				ctx->stable_counter++;
				mtk_vgo_debug("[PID %d] Underperf, rollback OPP %d",
					ctx->pid, ctx->target_opp_idx);

				if (ctx->stable_counter >= STABLE_COUNT_LIMIT) {
					ctx->locked = 1;
					mtk_vgo_info("[PID %d] Sweet spot found, lock at OPP %d",
						ctx->pid, ctx->target_opp_idx);
				}
			}
			if (ctx->target_opp_idx == OPP_IDX_MIN_FREQ) {
				ctx->stable_counter++;

				if (ctx->stable_counter >= STABLE_COUNT_LIMIT) {
					ctx->locked = 1;
					mtk_vgo_info("[PID %d] Reach min OPP, lock at OPP %d",
						ctx->pid, ctx->target_opp_idx);
				}
			}
		// VENC is not busy, keep decrease freq
		} else if (venc_utilization < VENC_BUSY_LOWER_THRESHOLD) {
			ctx->target_opp_idx += ctx->opp_step;
			if (ctx->target_opp_idx > OPP_IDX_MIN_FREQ)
				ctx->target_opp_idx = OPP_IDX_MIN_FREQ;
			mtk_vgo_debug("[PID %d] VENC isn't busy, try lower GPU OPP %d",
						 ctx->pid, ctx->target_opp_idx);
			if (ctx->target_opp_idx == OPP_IDX_MIN_FREQ) {
				ctx->stable_counter++;

				if (ctx->stable_counter >= STABLE_COUNT_LIMIT) {
					ctx->locked = 1;
					mtk_vgo_info("[PID %d] Reach min OPP, lock at OPP %d",
						ctx->pid, ctx->target_opp_idx);
				}
			}
		// VENC abnormal
		} else if (venc_utilization > VENC_BUSY_UPPER_THRESHOLD) {
			ctx->delay_counter++;
			if (ctx->delay_counter > DELAY_COUNT_LIMIT || (fps_diff < 0)) {
				ctx->target_opp_idx -= ctx->opp_step;
				if (ctx->target_opp_idx < OPP_IDX_MAX_FREQ)
					ctx->target_opp_idx = OPP_IDX_MAX_FREQ;
				if (ctx->opp_step > OPP_STEP_MIN)
					ctx->opp_step = ctx->opp_step / 2;
				ctx->stable_counter++;
				mtk_vgo_debug("[PID %d] HW overload, rollback OPP %d, delay=%d",
					ctx->pid, ctx->target_opp_idx, ctx->delay_counter);

				if (ctx->stable_counter >= STABLE_COUNT_LIMIT) {
					ctx->locked = 1;
					mtk_vgo_info("[PID %d] Sweet spot found, lock at OPP %d",
						ctx->pid, ctx->target_opp_idx);
				}
				ctx->delay_counter = 0;
			} else
				mtk_vgo_debug("[PID %d] HW Overload! waiting for FPS drop, delay=%d",
					ctx->pid, ctx->delay_counter);
		}
policy_update:
		ctx->last_fps = current_fps;
		if(ctx->target_opp_idx < min_required_gpu_opp)
			min_required_gpu_opp = ctx->target_opp_idx;
	}

	if (has_session)
		set_gpu_min_opp(min_required_gpu_opp);
}

// Margin history tracking functions
// All possible margin values (sorted from low to high)
// Starting from 0, adjusting by ±15, clamped to [-55, 20]
static const int margin_values[MARGIN_HISTORY_ENTRIES] = {
	-55, -40, -25, -15, 0, 15, 20
};

void init_margin_history(void)
{
	int i;

	spin_lock_init(&margin_hist.lock);

	// Initialize entries for each possible margin value
	for (i = 0; i < MARGIN_HISTORY_ENTRIES; i++) {
		margin_hist.entries[i].margin_value = margin_values[i];
		margin_hist.entries[i].max_total_usage = 0;
		margin_hist.entries[i].max_usage = 0;
		margin_hist.entries[i].sample_count = 0;
		margin_hist.entries[i].valid = false;
	}
}

/**
 * reset_margin_history - Clear all margin history when no codec instances
 *
 * Called when alive_count reaches zero for both VDEC and VENC.
 * Resets margin history, cooling period, and exploration state to allow
 * fresh optimization for the next video playback session.
 */
void reset_margin_history(void)
{
	unsigned long flags;
	int i;

	if (!margin_hist.enabled)
		return;  // Feature disabled, skip reset

	spin_lock_irqsave(&margin_hist.lock, flags);

	// Clear all margin history entries
	for (i = 0; i < MARGIN_HISTORY_ENTRIES; i++) {
		margin_hist.entries[i].max_total_usage = 0;
		margin_hist.entries[i].max_usage = 0;
		margin_hist.entries[i].sample_count = 0;
		margin_hist.entries[i].valid = false;
	}

	// Reset exploration state
	margin_hist.consecutive_low_load_count = 0;

	spin_unlock_irqrestore(&margin_hist.lock, flags);

	// Reset cooling period counter (not protected by margin_hist.lock)
	margin_cooling_off_remain_time = MARGIN_COOLING_OFF_TIME;

	mtk_vgo_debug("Margin history and state reset (all codec instances exited)");
}

static int margin_to_entry_index(int margin)
{
	int i;
	int closest_idx = 0;
	int min_diff = abs(margin - margin_values[0]);

	// Clamp margin to valid range
	if (margin < MARGIN_MIN_LIMIT)
		margin = MARGIN_MIN_LIMIT;
	if (margin > MARGIN_MAX_LIMIT)
		margin = MARGIN_MAX_LIMIT;

	// Find the closest margin value in the array
	for (i = 1; i < MARGIN_HISTORY_ENTRIES; i++) {
		int diff = abs(margin - margin_values[i]);

		if (diff < min_diff) {
			min_diff = diff;
			closest_idx = i;
		}
	}

	return closest_idx;
}

static void record_margin_usage(int margin, int total_usage, int max_usage)
{
	int idx;
	struct margin_usage_entry *entry;
	unsigned long flags;

	if (!margin_hist.enabled)
		return;

	idx = margin_to_entry_index(margin);
	entry = &margin_hist.entries[idx];

	spin_lock_irqsave(&margin_hist.lock, flags);

	entry->max_total_usage = MAX(entry->max_total_usage, total_usage);
	entry->max_usage = MAX(entry->max_usage, max_usage);
	entry->sample_count++;
	entry->valid = true;
	mtk_vgo_debug("update (max_total_usage, max_usage)=(%d, %d)",
		entry->max_total_usage, entry->max_usage);

	spin_unlock_irqrestore(&margin_hist.lock, flags);
}

static bool can_decrease_margin(int target_margin)
{
	int idx;
	struct margin_usage_entry *entry;
	unsigned long flags;
	bool can_decrease;

	if (!margin_hist.enabled)
		return true;  // Feature disabled, allow decrease

	idx = margin_to_entry_index(target_margin);
	entry = &margin_hist.entries[idx];

	spin_lock_irqsave(&margin_hist.lock, flags);

	// If no valid historical data for this exact margin value, allow exploration
	if (!entry->valid) {
		can_decrease = true;
		mtk_vgo_debug("vgo: allow margin %d (no history)", target_margin);
	} else {
		// Check if historical max usage at this margin exceeds threshold
		can_decrease = (entry->max_usage < margin_hist.usage_threshold);

		if (!can_decrease) {
			/*
			 * Historical data blocks the decrease, BUT if system has been
			 * in sustained low load for long enough, allow exploratory decrease.
			 * This handles cases where temporary high load (e.g., from other modules)
			 * created a high historical record that may no longer be relevant.
			 */
			if (margin_hist.consecutive_low_load_count >= margin_hist.explore_threshold) {
				mtk_vgo_info("vgo: explore margin %d after %d periods of low load (resetting history: max_usage=%d)",
					target_margin,
					margin_hist.consecutive_low_load_count,
					entry->max_usage);

				// Reset this entry to allow re-learning
				entry->valid = false;
				entry->sample_count = 0;
				entry->max_total_usage = 0;
				entry->max_usage = 0;

				can_decrease = true;
			} else {
				mtk_vgo_debug("vgo: block margin %d (history: max_usage=%d >= threshold=%d, low_load_streak=%d/%d)",
					target_margin,
					entry->max_usage,
					margin_hist.usage_threshold,
					margin_hist.consecutive_low_load_count,
					margin_hist.explore_threshold);
			}
		} else {
			mtk_vgo_debug("vgo: allow margin %d (history: max_usage=%d < threshold=%d)",
				target_margin, entry->max_usage, margin_hist.usage_threshold);
		}
	}

	spin_unlock_irqrestore(&margin_hist.lock, flags);

	return can_decrease;
}

static int get_target_margin(int margin_low)
{
	int i = 0;

	if (margin_low < MARGIN_MIN_LIMIT)
		margin_low = MARGIN_MIN_LIMIT;

	if (margin_low > MARGIN_MAX_LIMIT)
		margin_low = MARGIN_MAX_LIMIT;

	for (i = 0; i < MARGIN_HISTORY_ENTRIES; i++) {
		if (margin_values[i] >= margin_low)
			return margin_values[i];
	}

	return margin_values[MARGIN_HISTORY_ENTRIES - 1];
}

static int adjust_cpu0_margin_thread_fn(void *data)
{
	int original_val = scenario_table[VGO_VP].policy_params[VGO_MARGIN_CONTROL_0][2];
	int margin_low = original_val, target_margin = 0;
	int sid = VGO_VP, pid = VGO_MARGIN_CONTROL_0;

	while (!kthread_should_stop() && is_vp()) {

		int curr_cpux_usage = 0;
		int total_cpul_usage = 0, max_cpul_usage = 0;
		int total_cpum_usage = 0;
		int total_cpub_usage = 0;
		int cpu;

		for (cpu = 0; cpu < clusters[0].cpu_count; cpu++) {
			curr_cpux_usage = get_cpu_usage(cpu);
			max_cpul_usage = MAX(max_cpul_usage, curr_cpux_usage);
			total_cpul_usage += curr_cpux_usage;
		}

		for (cpu = 0; cpu < clusters[1].cpu_count; cpu++)
			total_cpum_usage += get_cpu_usage(clusters[0].cpu_count + cpu);

		for (cpu = 0; cpu < clusters[2].cpu_count; cpu++)
			total_cpub_usage += get_cpu_usage(
				clusters[0].cpu_count + clusters[1].cpu_count + cpu);

		mtk_vgo_debug("total_cpul_usage=%d, max_cpul_usage=%d (%d~%d)",
			total_cpul_usage, max_cpul_usage, 0, clusters[0].cpu_count - 1);
		mtk_vgo_debug("total_cpum_usage=%d (%d~%d)", total_cpum_usage,
			clusters[0].cpu_count,
			clusters[0].cpu_count + clusters[1].cpu_count - 1);
		mtk_vgo_debug("total_cpub_usage=%d (%d~%d)", total_cpub_usage,
			clusters[0].cpu_count + clusters[1].cpu_count,
			clusters[0].cpu_count + clusters[1].cpu_count + clusters[2].cpu_count - 1);

		/*
		 * Decrement stability timer every iteration (unless system needs margin increase).
		 * This counts down to prove the system has been stable for a sustained period.
		 */
		if (margin_cooling_off_remain_time > 0)
			margin_cooling_off_remain_time--;

		/* If neither condition met: system is stable, timer continues counting down */
		// Record current usage at current margin level for history tracking
		record_margin_usage(margin_low, total_cpul_usage, max_cpul_usage);

		// Decision logic with history check
		if ((total_cpul_usage >= margin_cpul_usage_lower &&
				total_cpul_usage <= margin_cpul_usage_upper) &&
				(max_cpul_usage < margin_cpul_max_usage_thres)) {
			/*
			 * Track consecutive low load periods for exploration mode.
			 */
			margin_hist.consecutive_low_load_count++;
			mtk_vgo_debug("vgo: low load streak = %d", margin_hist.consecutive_low_load_count);

			target_margin = get_target_margin(margin_low - MARGIN_STEP_SIZE);

			if (can_decrease_margin(target_margin)) {
				/*
				 * System is in low-load range and may benefit from lower margin.
				 * But only decrease if cooling period has expired (timer=0),
				 * ensuring system has been stable for at least 1.5 seconds.
				 */
				if (margin_cooling_off_remain_time <= 0) {
					margin_low = target_margin;
					margin_cooling_off_remain_time = MARGIN_COOLING_OFF_TIME;
				} else
					mtk_vgo_debug("vgo: blocked margin decrease to %d (still under cooling period %d)",
						target_margin, margin_cooling_off_remain_time);

			} else {
				mtk_vgo_debug("vgo: blocked margin decrease to %d (historical high usage)",
					target_margin);
			}

		} else if (total_cpul_usage > margin_cpul_usage_high ||
				max_cpul_usage >= margin_cpul_max_usage_thres) {
			/*
			 * System is in high-load range, immediately increase margin
			 * and reset cooling timer (system is unstable, must re-prove stability).
			 * Also reset low load streak counter.
			 */
			margin_low = get_target_margin(margin_low + MARGIN_STEP_SIZE * 2);
			margin_cooling_off_remain_time = MARGIN_COOLING_OFF_TIME;

			// Reset counter if system is not in sustained low load
			if (margin_hist.consecutive_low_load_count > 0) {
				mtk_vgo_debug("vgo: low load streak reset (was %d)",
					margin_hist.consecutive_low_load_count);
				margin_hist.consecutive_low_load_count = 0;
			}
		}

		if (scenario_table[sid].policy_params[pid][2] != margin_low) {
			mtk_vgo_debug("update margin_low from %d to %d",
				scenario_table[sid].policy_params[pid][2], margin_low);
			scenario_table[sid].policy_params[pid][2] = margin_low;
			set_service_info(sid, pid, policy_table[pid].param_cnt,
				scenario_table[sid].policy_params[pid],
				policy_table[pid].name);
		}

		if (msleep_interruptible(CHECK_INTERVAL_MS))
			break;
	}
	if (scenario_table[sid].policy_params[pid][2] != original_val)
		scenario_table[sid].policy_params[pid][2] = original_val;

	margin_control_task = NULL;

	return 0;
}

static void unset_service_info(int scenario_id, int policy_id, const char *name)
{
	int ret;
	char log_msg[LOG_MSG_LEN];
	struct vgo_powerhal_msg msg = {0};

	ret = snprintf(log_msg, LOG_MSG_LEN, "rel %s", name);
	if (ret < 0 || ret >= LOG_MSG_LEN) {
		strscpy(log_msg, "log error", LOG_MSG_LEN);
		log_msg[LOG_MSG_LEN - 1] = '\0';
	}

	mtk_vgo_debug("%s: sid=%d, pid=%d", log_msg, scenario_id, policy_id);
	msg.scenario_id = scenario_id;
	msg.policy_id = policy_id;
	msg.param_cnt = 1;
	msg.params[0] = VGO_POLICY_UNSET_PARAM;

	videogo_service_put(&msg);
}

static void set_cpu_pf_0(int scenario_id, int policy_id, int param_cnt, int *params, const char *name)
{
	int ret;

	if (policy_id < 0 || policy_id >= VGO_POLICY_COUNT) {
		mtk_vgo_err("Invalid policy_id: %d", policy_id);
		return;
	}

	if (policy_table[policy_id].version == 2)
		set_service_info(scenario_id, policy_id, param_cnt, params, name);
	else {
		if (mtk_set_pf_ctrl_enable(true, PF_CTRL_USER_VP) != 0)
			mtk_vgo_err("Failed to mtk_set_pf_ctrl_enable");

		ret = mtk_get_pf_ctrl_enable();
		mtk_vgo_debug("acq %s %s: %d", name, ret ? "enable" : "disable", ret);
	}
}

static void unset_cpu_pf_0(int scenario_id, int policy_id, const char *name)
{
	int ret;

	if (policy_id < 0 || policy_id >= VGO_POLICY_COUNT) {
		mtk_vgo_err("Invalid policy_id: %d", policy_id);
		return;
	}

	if (policy_table[policy_id].version == 2)
		unset_service_info(scenario_id, policy_id, name);
	else {
		mtk_set_pf_ctrl_enable(false, PF_CTRL_USER_VP);

		ret = mtk_get_pf_ctrl_enable();
		mtk_vgo_debug("rel %s %s: %d", name, ret ? "enable" : "disable", ret);
	}
}

static void trans_proc(struct vgo_scenario *sc)
{
	// if the instances are changed, send reset_hint to vcodec to reset
	struct vgo_data reset_hint = { 0 };

	mtk_vgo_debug("alive(%d %d), last_alive(%d %d)",
		alive_count[VDEC], alive_count[VENC],
		last_alive_count[VDEC], last_alive_count[VENC]);

	if (alive_count[VDEC] < last_alive_count[VDEC] ||
		alive_count[VENC] < last_alive_count[VENC]) {
		mtk_vcodec_vgo_send(VGO_SEND_BOOST, &reset_hint);
	}

	last_alive_count[VDEC] = alive_count[VDEC];
	last_alive_count[VENC] = alive_count[VENC];

	update_transcoding_gpu_policy();
}

static void vp_loom_proc(struct vgo_scenario *sc)
{
	if(!sc->active) {
		if (margin_control_task)
			return;

		margin_control_task = kthread_run(adjust_cpu0_margin_thread_fn, NULL, "k_margin_ctrl");

		if (IS_ERR(margin_control_task)) {
			mtk_vgo_err("Failed to create margin control task");
			margin_control_task = NULL;
		}
	}
}

static void vcodec_perf_proc(struct vgo_scenario *sc)
{
	int pid;

	mutex_lock(&video_task_mutex);
	if (memcmp(&video_task, &old_video_task, sizeof(struct task_tgid)) != 0) {
		mtk_vgo_info("VDEC(%d %d), VENC(%d %d), C2(%d) -> VDEC(%d %d), VENC(%d %d), C2(%d)",
			old_video_task.worker_tgid[VDEC], old_video_task.ipi_recv_tgid[VDEC],
			old_video_task.worker_tgid[VENC], old_video_task.ipi_recv_tgid[VENC], old_video_task.c2_tgid,
			video_task.worker_tgid[VDEC], video_task.ipi_recv_tgid[VDEC],
			video_task.worker_tgid[VENC], video_task.ipi_recv_tgid[VENC], video_task.c2_tgid);

		old_video_task = video_task;

		pid = VGO_VDEC_TASK_TURBO_PER_TASK_VIP;
		sc->policy_params[pid][0] = video_task.worker_tgid[VDEC];
		sc->policy_params[pid][1] = video_task.ipi_recv_tgid[VDEC];
		sc->policy_params[pid][2] = video_task.c2_tgid;
		sc->policy_set[pid] = false;

		pid = VGO_VENC_TASK_TURBO_PER_TASK_VIP;
		sc->policy_params[pid][0] = video_task.worker_tgid[VENC];
		sc->policy_params[pid][1] = video_task.ipi_recv_tgid[VENC];
		sc->policy_params[pid][2] = video_task.c2_tgid;
		sc->policy_set[pid] = false;
	}
	mutex_unlock(&video_task_mutex);
}

struct vgo_scenario scenario_table[VGO_SCENARIO_COUNT] = {
	[VGO_VCODEC_PERF] = {
		.id = VGO_VCODEC_PERF,
		.name = "vgo-vcodec-perf",
		.policy_ids = { VGO_VDEC_TASK_TURBO_PER_TASK_VIP,
			VGO_VENC_TASK_TURBO_PER_TASK_VIP, VGO_POLICY_END },
		.policy_params = { 0 },
		.policy_set = { false },
		.enable = false,
		.is_perf = true,
		.active = false,
		.check_func = is_vcodec_perf,
		.proc_func = vcodec_perf_proc,
	},

	[VGO_TRANS] = {
		.id = VGO_TRANS,
		.name = "vgo-trans",
		.policy_ids = { VGO_UCLAMP_MIN_TA, VGO_UCLAMP_MIN_FG,
			VGO_GPU_FREQ_MIN, VGO_CT_TO_VIP, VGO_EAS_MODE,
			VGO_POLICY_END },
		.policy_params = { 0 },
		.policy_set = { false },
		.enable = false,
		.is_perf = true,
		.active = false,
		.check_func = is_trans,
		.proc_func = trans_proc,
	},

	[VGO_HEIF_CRABBY] = {
		.id = VGO_HEIF_CRABBY,
		.name = "vgo-heif-crabby",
		.policy_ids = { VGO_UCLAMP_MIN_TA, VGO_UCLAMP_MIN_FG,
			VGO_EAS_MODE, VGO_POLICY_END },
		.policy_params = { 0 },
		.policy_set = { false },
		.enable = false,
		.is_perf = true,
		.active = false,
		.check_func = is_heif_crabby,
		.proc_func = NULL,
	},

	[VGO_HEIF_CRABBY_SPORT] = {
		.id = VGO_HEIF_CRABBY_SPORT,
		.name = "vgo-heif-crabby-sport",
		.policy_ids = { VGO_UCLAMP_MIN_TA, VGO_UCLAMP_MIN_FG,
			VGO_CPU_FREQ_MIN, VGO_EAS_MODE, VGO_POLICY_END },
		.policy_params = { 0 },
		.policy_set = { false },
		.enable = false,
		.is_perf = true,
		.active = false,
		.check_func = is_heif_crabby_sport,
		.proc_func = NULL,
	},

	[VGO_IMAGE_SW_CODEC_SPORT] = {
		.id = VGO_IMAGE_SW_CODEC_SPORT,
		.name = "vgo-image-sw-codec-sport",
		.policy_ids = { VGO_UCLAMP_MIN_TA, VGO_CPU_FREQ_MIN,
			VGO_EAS_MODE, VGO_POLICY_END },
		.policy_params = { 0 },
		.policy_set = { false },
		.enable = false,
		.is_perf = true,
		.active = false,
		.check_func = is_image_sw_codec_sport,
		.proc_func = NULL,
	},

	[VGO_THUMB] = {
		.id = VGO_THUMB,
		.name = "vgo-thumb",
		.policy_ids = { VGO_UCLAMP_MIN_FG, VGO_CPU_FREQ_MIN,
			VGO_EAS_MODE, VGO_POLICY_END },
		.policy_params = { 0 },
		.policy_set = { false },
		.enable = false,
		.is_perf = true,
		.active = false,
		.check_func = is_thumb,
		.proc_func = NULL,
	},

	[VGO_HEIF_LIB] = {
		.id = VGO_HEIF_LIB,
		.name = "vgo-heif-lib",
		.policy_ids = { VGO_UCLAMP_MIN_FG, VGO_CPU_FREQ_MIN,
			VGO_EAS_MODE, VGO_POLICY_END },
		.policy_params = { 0 },
		.policy_set = { false },
		.enable = false,
		.is_perf = true,
		.active = false,
		.check_func = is_heif_lib,
		.proc_func = NULL,
	},

	[VGO_LOW_LATENCY_DEC] = {
		.id = VGO_LOW_LATENCY_DEC,
		.name = "vgo-low-latency-dec",
		.policy_ids = { VGO_EAS_MODE, VGO_POLICY_END },
		.policy_params = { 0 },
		.policy_set = { false },
		.enable = false,
		.is_perf = true,
		.active = false,
		.check_func = is_low_latency_dec,
		.proc_func = NULL,
	},

	[VGO_SVP] = {
		.id = VGO_SVP,
		.name = "vgo-svp",
		.policy_ids = { VGO_CPU_FREQ_MIN, VGO_POLICY_END },
		.policy_params = { 0 },
		.policy_set = { false },
		.enable = false,
		.is_perf = true,
		.active = false,
		.check_func = is_svp,
		.proc_func = NULL,
	},

	[VGO_VP_LOOM] = {
		.id = VGO_VP_LOOM,
		.name = "vgo-vp-loom",
		.policy_ids = { VGO_CPUCORE_MIN_0, VGO_CPU_BUSY_THRES_0,
			VGO_BTASK_UP_THRESH_0, VGO_POLICY_END },
		.policy_params = { 0 },
		.policy_set = { false },
		.enable = false,
		.is_perf = false,
		.active = false,
		.check_func = is_loom,
		.proc_func = vp_loom_proc,
	},

	[VGO_VP] = {
		.id = VGO_VP,
		.name = "vgo-vp",
		.policy_ids = { VGO_RUNNABLE_BOOST, VGO_RT_NON_IDLE_PREEMPT,
			VGO_MARGIN_CONTROL_0, VGO_CPU_PF_0, VGO_UTIL_EST_BOOST,
			VGO_CORE_CTL_RT_NR_TASK_THRES_0, VGO_OFFLINE_THROTTLE_MS_0,
			VGO_OFFLINE_THROTTLE_MS_1, VGO_OFFLINE_THROTTLE_MS_2,
			VGO_DISABLE_WCE_TO_SLC, VGO_EAS_MODE,
			VGO_LDVFS_CPU_CAP_ADJ_INT_0, VGO_POLICY_END },
		.policy_params = { 0 },
		.policy_set = { false },
		.enable = false,
		.is_perf = false,
		.active = false,
		.check_func = is_vp,
		.proc_func = NULL,
	},
};

struct vgo_policy policy_table[VGO_POLICY_COUNT] = {
	[VGO_BTASK_UP_THRESH_0] = {
		.id = VGO_BTASK_UP_THRESH_0,
		.name = "vgo-btask-up-thresh-0",
		.param_cnt = 1,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = true,
	},
	[VGO_CORE_CTL_RT_NR_TASK_THRES_0] = {
		.id = VGO_CORE_CTL_RT_NR_TASK_THRES_0,
		.name = "vgo-core-ctl-rt-nr-task-thres-0",
		.param_cnt = 1,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = true,
	},
	[VGO_CPUCORE_MIN_0] = {
		.id = VGO_CPUCORE_MIN_0,
		.name = "vgo-cpucore-min-0",
		.param_cnt = 1,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = true,
	},
	[VGO_CPU_BUSY_THRES_0] = {
		.id = VGO_CPU_BUSY_THRES_0,
		.name = "vgo-cpu-busy-thres-0",
		.param_cnt = 1,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = true,
	},
	[VGO_CPU_FREQ_MIN] = {
		.id = VGO_CPU_FREQ_MIN,
		.name = "vgo-cpu-freq-min",
		.param_cnt = 3,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = true,
	},
	[VGO_CPU_PF_0] = {
		.id = VGO_CPU_PF_0,
		.name = "vgo-cpu-pf-0",
		.param_cnt = 3,
		.enable = false,
		.set_func = set_cpu_pf_0,
		.unset_func = unset_cpu_pf_0,
		.version = 1,
		.allow_params_update = true,
	},
	[VGO_CT_TO_VIP] = {
		.id = VGO_CT_TO_VIP,
		.name = "vgo-ct-to-vip",
		.param_cnt = 1,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = true,
	},
	[VGO_EAS_MODE] = {
		.id = VGO_EAS_MODE,
		.name = "vgo-eas-mode",
		.param_cnt = 1,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = true,
	},
	[VGO_GPU_FREQ_MIN] = {
		.id = VGO_GPU_FREQ_MIN,
		.name = "vgo-gpu-freq-min",
		.param_cnt = 1,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = true,
	},
	[VGO_MARGIN_CONTROL_0] = {
		.id = VGO_MARGIN_CONTROL_0,
		.name = "vgo-margin-control-0",
		.param_cnt = 3,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = true,
	},
	[VGO_OFFLINE_THROTTLE_MS_0] = {
		.id = VGO_OFFLINE_THROTTLE_MS_0,
		.name = "vgo-offline-throttle-ms-0",
		.param_cnt = 1,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = true,
	},
	[VGO_OFFLINE_THROTTLE_MS_1] = {
		.id = VGO_OFFLINE_THROTTLE_MS_1,
		.name = "vgo-offline-throttle-ms-1",
		.param_cnt = 1,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = true,
	},
	[VGO_OFFLINE_THROTTLE_MS_2] = {
		.id = VGO_OFFLINE_THROTTLE_MS_2,
		.name = "vgo-offline-throttle-ms-2",
		.param_cnt = 1,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = true,
	},
	[VGO_RT_NON_IDLE_PREEMPT] = {
		.id = VGO_RT_NON_IDLE_PREEMPT,
		.name = "vgo-rt-non-idle-preempt",
		.param_cnt = 1,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = true,
	},
	[VGO_RUNNABLE_BOOST] = {
		.id = VGO_RUNNABLE_BOOST,
		.name = "vgo-runnable-boost",
		.param_cnt = 1,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = true,
	},
	[VGO_UCLAMP_MIN_FG] = {
		.id = VGO_UCLAMP_MIN_FG,
		.name = "vgo-uclamp-min-fg",
		.param_cnt = 1,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = true,
	},
	[VGO_UCLAMP_MIN_TA] = {
		.id = VGO_UCLAMP_MIN_TA,
		.name = "vgo-uclamp-min-ta",
		.param_cnt = 1,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = true,
	},
	[VGO_UTIL_EST_BOOST] = {
		.id = VGO_UTIL_EST_BOOST,
		.name = "vgo-util-est-boost",
		.param_cnt = 1,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = true,
	},
	[VGO_VDEC_TASK_TURBO_PER_TASK_VIP] = {
		.id = VGO_VDEC_TASK_TURBO_PER_TASK_VIP,
		.name = "vgo-vdec-task-turbo-per-task-vip",
		.param_cnt = 3,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = false,
	},
	[VGO_VENC_TASK_TURBO_PER_TASK_VIP] = {
		.id = VGO_VENC_TASK_TURBO_PER_TASK_VIP,
		.name = "vgo-venc-task-turbo-per-task-vip",
		.param_cnt = 3,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = false,
	},
	[VGO_DISABLE_WCE_TO_SLC] = {
		.id = VGO_DISABLE_WCE_TO_SLC,
		.name = "vgo-disable-wce-to-slc",
		.param_cnt = 1,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = false,
	},
	[VGO_LDVFS_CPU_CAP_ADJ_INT_0] = {
		.id = VGO_LDVFS_CPU_CAP_ADJ_INT_0,
		.name = "vgo-ldvfs-cpu-cap-adj-int-0",
		.param_cnt = 2,
		.enable = false,
		.set_func = set_service_info,
		.unset_func = unset_service_info,
		.allow_params_update = false,
	},
};

int find_scenario_by_name(const char *name)
{
	int i;

	for(i = 0; i < VGO_SCENARIO_COUNT; i++) {
		if (scenario_table[i].name == NULL)
			continue;
		if (!strcmp(scenario_table[i].name, name))
			return i;
	}
	return -1;
}

int find_policy_by_name(const char *name)
{
	int i;

	for(i = 0; i < VGO_POLICY_COUNT; i++)
		if (!strcmp(policy_table[i].name, name))
			return i;
	return -1;
}

int parse_policy_table(struct device_node *np)
{
	struct device_node *policy_tbl_np, *policy_np, *ver_np;
	int found = 0, pid, len;
	u32 version;
	const __be32 *p;

	policy_tbl_np = of_find_node_by_name(np, "policy-table");
	if (!policy_tbl_np) {
		mtk_vgo_err("policy-table node not found");
		return -ENODEV;
	}

	for_each_child_of_node(policy_tbl_np, policy_np) {
		const char *policy_name = policy_np->name;

		pid = find_policy_by_name(policy_name);

		if (pid < 0) {
			mtk_vgo_debug("policy node '%s' not found in policy_table[]", policy_name);
			continue;
		}
		found++;

		p = of_get_property(policy_np, "version", &len);
		if (!p || len < sizeof(u32)) {
			mtk_vgo_debug("policy '%s' has no valid version property\n", policy_name);
			continue;
		}

		ver_np = of_find_node_by_phandle(be32_to_cpu(*p));
		if (ver_np) {
			// 是 phandle，讀取 node 的 version property
			if (of_property_read_u32(ver_np, "version", &version)) {
				mtk_vgo_debug("pf_ctrl's policy '%s' has no version property\n", policy_name);
				of_node_put(ver_np);
				continue;
			}
			of_node_put(ver_np);
		} else {
			// 不是 phandle，直接讀取數值
			version = be32_to_cpu(*p);
		}
		policy_table[pid].version = version;
	}

	if (found == 0) {
		mtk_vgo_err("no valid policy node found in policy-table");
		return -ENOENT;
	}
	return 0;
}

int parse_scenario_table(struct device_node *np)
{
	struct device_node *scenario_tbl_np, *scenario_np, *policies_np, *policy_np;
	int sid, pid, found = 0;
	u32 enable;

	scenario_tbl_np = of_find_node_by_name(np, "scenario-table");
	if (!scenario_tbl_np) {
		mtk_vgo_err("scenario-table node not found");
		return -ENODEV;
	}

	for_each_child_of_node(scenario_tbl_np, scenario_np) {
		// get scenario name
		const char *scenario_name = scenario_np->name;

		sid = find_scenario_by_name(scenario_name);
		if (sid < 0) {
			mtk_vgo_err("scenario node '%s' not found in scenario_table[]", scenario_name);
			continue; // 找不到就略過
		}
		found++;

		// enable
		if (!of_property_read_u32(scenario_np, "enable", &enable))
			scenario_table[sid].enable = !!enable;
		else
			mtk_vgo_info("scenario '%s' missing 'enable' property", scenario_name);

		// policies
		policies_np = of_find_node_by_name(scenario_np, "policies");
		if (!policies_np) {
			mtk_vgo_info("scenario '%s' missing 'policies' node", scenario_name);
			continue;
		}

		for_each_child_of_node(policies_np, policy_np) {
			// get policy name
			const char *policy_name = policy_np->name; // fallback

			// mapping policy name to policy_table id
			pid = find_policy_by_name(policy_name);
			if (pid < 0) {
				mtk_vgo_err("policy '%s' in scenario '%s' not found in policy_table[]",
					policy_name, scenario_name);
				continue;
			}

			// enable
			if (!of_property_read_u32(policy_np, "enable", &enable))
				scenario_table[sid].policy_enable[pid] = !!enable;
			else
				mtk_vgo_info("policy '%s' in scenario '%s' missing 'enable' property",
					policy_name, scenario_name);

			// params
			if (!of_property_read_u32_array(policy_np, "params",
				scenario_table[sid].policy_params[pid], policy_table[pid].param_cnt))
				;
			else
				memset(scenario_table[sid].policy_params[pid], 0,
					sizeof(u32) * policy_table[pid].param_cnt);
		}
	}

	if (found == 0) {
		mtk_vgo_err("no valid scenario node found in scenario-table");
		return -ENOENT;
	}
	return 0;
}

bool is_vcodec_perf(void)
{
	return scenario_table[VGO_VCODEC_PERF].enable;
}

bool is_vp(void)
{
	if (alive_count[VENC])
		return false;
	if (over_fps_count[VDEC])
		return false;

	return scenario_table[VGO_VP].enable &&
		(match_fps_count[VDEC] >= 1 && match_fps_count[VDEC] <= 2);
}

bool is_loom(void)
{
	if (scenario_table[VGO_VP_LOOM].enable && is_vp()) {
		if (atomic_cmpxchg(&reset_loom, 1, 0) == 1 &&
			scenario_table[VGO_VP].policy_params[VGO_MARGIN_CONTROL_0][2] != MARGIN_DFLT_VALUE) {
			scenario_table[VGO_VP].policy_params[VGO_MARGIN_CONTROL_0][2] = MARGIN_DFLT_VALUE;
			set_service_info(VGO_VP, VGO_MARGIN_CONTROL_0, policy_table[VGO_MARGIN_CONTROL_0].param_cnt,
				scenario_table[VGO_VP].policy_params[VGO_MARGIN_CONTROL_0],
				policy_table[VGO_MARGIN_CONTROL_0].name);
			return false;
		}
		return true;
	}

	return false;
}

bool is_trans(void)
{
	return scenario_table[VGO_TRANS].enable && isTranscoding;
}

bool is_low_latency_dec(void)
{
	return scenario_table[VGO_LOW_LATENCY_DEC].enable && lowlatencydec_count;
}

bool is_thumb(void)
{
	return scenario_table[VGO_THUMB].enable && atomic_read(&isSCHint[VGO_HINT_THUMB]);
}

bool is_svp(void)
{
	return scenario_table[VGO_SVP].enable && sec_count[VDEC];
}

bool is_heif_crabby(void)
{
	return scenario_table[VGO_HEIF_CRABBY].enable && atomic_read(&isSCHint[VGO_HINT_HEIF_CRABBY]);
}

bool is_heif_crabby_sport(void)
{
	return scenario_table[VGO_HEIF_CRABBY_SPORT].enable && atomic_read(&isSCHint[VGO_HINT_HEIF_CRABBY_SPORT]);
}

bool is_heif_lib(void)
{
	return scenario_table[VGO_HINT_HEIF_LIB].enable && atomic_read(&isSCHint[VGO_HINT_HEIF_LIB]);
}

bool is_image_sw_codec_sport(void)
{
	return scenario_table[VGO_IMAGE_SW_CODEC_SPORT].enable && atomic_read(&isSCHint[VGO_HINT_IMAGE_SW_CODEC_SPORT]);
}
