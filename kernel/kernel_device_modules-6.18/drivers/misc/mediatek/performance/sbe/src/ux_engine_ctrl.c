// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2020 MediaTek Inc.
 */

#include <linux/hrtimer.h>
#include <linux/ktime.h>
#include <linux/sort.h>
#include <linux/sched.h>
#include <uapi/linux/sched/types.h>
#include <linux/sched/cputime.h>
#include <linux/sched/task.h>
#include <sched/sched.h>

#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
#include <eas/vip.h>
#endif

#include "ux_engine_ctrl.h"
#include "sbe_sysfs.h"
#include "sbe_base.h"
#include "sbe_cpu_ctrl.h"
#include "sbe_miniprogram.h"
#include "vip_engine/vip_engine_main.h"
#include "vip_engine/vip_engine_binder.h"

#define MONITOR_DURATION_MS		2000
#define HEAVY_THREAD_THRESHOLD		0
#define MAX_THREADS			256

#define  UX_ENGINE_BOOST_TIMEOUT_MAX_SECONDS 8

static int sbe_ux_engine_enable;
static int sbe_ux_engine_static_thread_uclamp_max = 1024;
static int sbe_ux_engine_static_thread_uclamp_min = 1024;
static int sbe_ux_engine_top_thread_uclamp_max = 1024;
static int sbe_ux_engine_top_thread_uclamp_min = 1024;
static int sbe_ux_engine_static_thread_vip_level = VVIP;
//static int sbe_ux_engine_top_thread_vip_level = MAX_PRIORITY_BASED_VIP;
static int sbe_ux_engine_top_thread_vip_level = VVIP;
static int sbe_ux_engine_static_thread_cpu_prefer_mask = 0xf0;
static int sbe_ux_engine_top_thread_cpu_prefer_mask = 0xf0;
static int sbe_ux_engine_poll_thread_timer_interval_ms = 100;
static int sbe_ux_engine_boost_time_seconds = 6;
static int sbe_ux_engine_boost_timeout_seconds = 10;
static int sbe_ux_engine_pelt_unboost_ratio = 30;
static int sbe_ux_engine_pelt_consecutive_low = 3;
static int sbe_ux_engine_pelt_check_interval_ms = 100;
static int sbe_ux_engine_pelt_min_threshold_ns = 10000000; /* 10ms */
static int sbe_ux_engine_pelt_auto_unboost_enable = 1;

module_param(sbe_ux_engine_enable, int, 0644);
module_param(sbe_ux_engine_static_thread_uclamp_max, int, 0644);
module_param(sbe_ux_engine_static_thread_uclamp_min, int, 0644);
module_param(sbe_ux_engine_top_thread_uclamp_max, int, 0644);
module_param(sbe_ux_engine_top_thread_uclamp_min, int, 0644);
module_param(sbe_ux_engine_static_thread_vip_level, int, 0644);
module_param(sbe_ux_engine_top_thread_vip_level, int, 0644);
module_param(sbe_ux_engine_static_thread_cpu_prefer_mask, int, 0644);
module_param(sbe_ux_engine_top_thread_cpu_prefer_mask, int, 0644);
module_param(sbe_ux_engine_poll_thread_timer_interval_ms, int, 0644);
module_param(sbe_ux_engine_boost_timeout_seconds, int, 0644);
module_param(sbe_ux_engine_boost_time_seconds, int, 0644);
module_param(sbe_ux_engine_pelt_unboost_ratio, int, 0644);
module_param(sbe_ux_engine_pelt_consecutive_low, int, 0644);
module_param(sbe_ux_engine_pelt_check_interval_ms, int, 0644);
module_param(sbe_ux_engine_pelt_min_threshold_ns, int, 0644);
module_param(sbe_ux_engine_pelt_auto_unboost_enable, int, 0644);

static struct thread_stat stats[MAX_THREADS];
static int stat_count;
static struct thread_stat prev_stats[MAX_THREADS];
static int prev_stat_count;

#define MAX_HEAVY_THREADS	256
struct heavy_thread_info {
	pid_t tid;
	char comm[TASK_COMM_LEN];
	u64 cpu_time_delta;
};
static struct heavy_thread_info heavy_thread_pool[MAX_HEAVY_THREADS];
/* PELT parameters for weighted runtime estimation */
#define PELT_SCALE 1024

/* Current sample weight percentage (default 75%) */
static int sbe_ux_engine_pelt_current_weight = 85;
/* History decay percentage (default 90%, means 10% decay per sample) */
static int sbe_ux_engine_pelt_history_decay = 75;
module_param(sbe_ux_engine_pelt_current_weight, int, 0644);
module_param(sbe_ux_engine_pelt_history_decay, int, 0644);

static int heavy_thread_count;

#define BOOST_THREAD_MAX_CNT	20

/* Predefined critical thread name list */
#define PREDEFINED_THREAD_MAX_CNT	20  /* Increased capacity for dynamic extension */
#define PREDEFINED_THREAD_NAME_LEN	16

#include "ux_engine_thread_config.h"

/* Dynamic predefined thread name array */
static char dynamic_predefined_thread_names[PREDEFINED_THREAD_MAX_CNT][PREDEFINED_THREAD_NAME_LEN];
static int dynamic_predefined_count;
static DEFINE_MUTEX(predefined_thread_mutex);

static struct kobject *predefined_kobj;

struct boost_policy_info {
	int vip_boost_level;
	int uclamp_min;
	int uclamp_max;
	int cpu_prefer;
};

struct boost_thread_info {
	pid_t tid;
	pid_t pid; /* Main process pid */
	char comm[TASK_COMM_LEN];
	int boost_flag;
	int is_predefined; /* Mark if it is a predefined thread */
	struct boost_policy_info boost_policy;
	u64 pelt_peak; /* Peak PELT value during boost */
	u64 pelt_boost_start; /* PELT value when boost started */
	int pelt_low_count; /* Consecutive low load count */
	u64 last_check_time; /* Last check time in jiffies */
};
static struct boost_thread_info boost_thread_pool[BOOST_THREAD_MAX_CNT];

static struct hrtimer sbe_loading_monitor_timer;
static struct hrtimer sbe_ux_engine_reset_policy_timer;

static pid_t app_pid;
static int monitoring;
static u64 start_time;

#define UX_ENGINE_ON_BOOST   1
#define UX_ENGINE_FREE_BOOST 0

static int sbe_ux_engine_boost_status;

void (*sbe_collect_thread_stats_fp)(
	pid_t pid,
	struct thread_stat *stats_ptr,
	int *stat_count_ptr,
	struct thread_stat *prev_stats_ptr,
	int *prev_stat_count_ptr,
	int max_threads,
	int loading_history_len,
	int *sample_count_ptr,
	int monitoring,
	int *end_timer_ptr
);
EXPORT_SYMBOL(sbe_collect_thread_stats_fp);

/* Callback function type for thread iteration */
typedef void (*thread_iterator_callback_t)(struct task_struct *t, void *data);

/* Function to iterate threads and call callback - uses GPL functions internally but exports as non-GPL */
int sbe_iterate_process_threads(pid_t pid, thread_iterator_callback_t callback, void *data)
{
	struct task_struct *task;
	struct task_struct *t;
	int ret = 0;

	/* Validate input parameters */
	if (!callback || !data)
		return -EINVAL;

	if (pid <= 0)
		return -EINVAL;

	rcu_read_lock();
	task = find_task_by_vpid(pid);
	if (!task) {
		rcu_read_unlock();
		return -ESRCH;
	}
	rcu_read_unlock();

	get_task_struct(task);

	for_each_thread(task, t) {
		if (t)
			callback(t, data);
	}

	put_task_struct(task);
	return ret;
}
EXPORT_SYMBOL(sbe_iterate_process_threads);

/* Function pointer for thread iteration */
int (*sbe_iterate_process_threads_fp)(pid_t pid, thread_iterator_callback_t callback, void *data);
EXPORT_SYMBOL(sbe_iterate_process_threads_fp);

int get_sbe_ux_engine_pelt_current_weight(void)
{
	return sbe_ux_engine_pelt_current_weight;
}
EXPORT_SYMBOL(get_sbe_ux_engine_pelt_current_weight);

int get_sbe_ux_engine_pelt_history_decay(void)
{
	return sbe_ux_engine_pelt_history_decay;
}
EXPORT_SYMBOL(get_sbe_ux_engine_pelt_history_decay);

static u64 get_sum_running(struct thread_stat *stat)
{
	u64 sum = 0;
	int i;
	int count = stat->best_running_history_count;

	if (count > LOADING_HISTORY_LEN)
		count = LOADING_HISTORY_LEN;

	if (count == 0)
		return 0;

	for (i = 0; i < count; i++)
		sum += stat->best_running_history[i];
	if (count > 0)
		return sum / count;

	return 0;
}

/* Sort by average loading of the last 10 samples every 100ms */
static void sbe_sort_loading_poll(void)
{
	/*
	 * int i, j;
	 * struct thread_stat tmp;
	 *
	 * for (i = 0; i < stat_count - 1; i++) {
	 *	for (j = i + 1; j < stat_count; j++) {
	 *		if (get_sum_running(&stats[i]) < get_sum_running(&stats[j])) {
	 *			tmp = stats[i];
	 *			stats[i] = stats[j];
	 *			stats[j] = tmp;
	 *		}
	 *	}
	 * }
	 */
	int i;

	sbe_trace("%s - top loading threads:\n", __func__);
	for (i = 0; i < stat_count; i++)
		sbe_trace("tid:%d, comm:%s, pelt_estimated_runtime:%llu, avg_loading:%d\n",
			stats[i].tid, stats[i].comm,
			stats[i].pelt_estimated_runtime,
			get_sum_running(&stats[i]));
}

/* Sort by cpu_time_delta at the end of sbe_sort_running_4s */
static void sbe_sort_running_end(void)
{
	int i, j;
	struct thread_stat tmp;

	for (i = 0; i < stat_count - 1; i++) {
		for (j = i + 1; j < stat_count; j++) {
			if (stats[i].cpu_time_delta < stats[j].cpu_time_delta) {
				tmp = stats[i];
				stats[i] = stats[j];
				stats[j] = tmp;
			}
		}
	}
	sbe_trace("%s - top running threads:\n", __func__);
	for (i = 0; i < stat_count; i++)
		sbe_trace("tid:%d, comm:%s, running_time:%llu\n",
			stats[i].tid, stats[i].comm, stats[i].cpu_time_delta);
}

static int sample_count; /* Sampling count */
int end_timer; /* End timer flag */

/* Check if the thread name is a predefined critical thread */
static int is_predefined_thread(const char *comm)
{
	int i;

	/* Check static predefined thread names */
	for (i = 0; i < STATIC_PREDEFINED_CNT; i++) {
		if (static_predefined_thread_names[i] &&
			strstr(comm, static_predefined_thread_names[i]) != NULL)
			return 1;
	}

	/* Check dynamic predefined thread names */
	mutex_lock(&predefined_thread_mutex);
	for (i = 0; i < dynamic_predefined_count; i++) {
		if (strlen(dynamic_predefined_thread_names[i]) > 0 &&
			strstr(comm, dynamic_predefined_thread_names[i]) != NULL) {
			mutex_unlock(&predefined_thread_mutex);
			return 1;
		}
	}
	mutex_unlock(&predefined_thread_mutex);

	return 0;
}

/* Add a dynamic predefined thread name */
static int add_dynamic_predefined_thread(const char *thread_name)
{
	int ret = 0;
	int i;

	mutex_lock(&predefined_thread_mutex);

	if (dynamic_predefined_count >= PREDEFINED_THREAD_MAX_CNT) {
		/* Dynamic predefined thread list is full */
		ret = -ENOMEM;
		mutex_unlock(&predefined_thread_mutex);
		return ret;
	}

	if (strlen(thread_name) >= PREDEFINED_THREAD_NAME_LEN) {
		/* Thread name too long */
		ret = -EINVAL;
		mutex_unlock(&predefined_thread_mutex);
		return ret;
	}

	/* Check if it already exists */
	for (i = 0; i < dynamic_predefined_count; i++) {
		if (strcmp(dynamic_predefined_thread_names[i], thread_name) == 0) {
			pr_info("sbe: Thread name already exists: %s\n", thread_name);
			ret = -EEXIST;
			mutex_unlock(&predefined_thread_mutex);
			return ret;
		}
	}

	strscpy(dynamic_predefined_thread_names[dynamic_predefined_count],
		thread_name, PREDEFINED_THREAD_NAME_LEN);
	dynamic_predefined_count++;

	pr_info("sbe: Added dynamic predefined thread: %s (count: %d)\n",
		thread_name, dynamic_predefined_count);

	mutex_unlock(&predefined_thread_mutex);
	return ret;
}

/* Clear the dynamic predefined thread name list */
static void clear_dynamic_predefined_threads(void)
{
	mutex_lock(&predefined_thread_mutex);
	memset(dynamic_predefined_thread_names, 0, sizeof(dynamic_predefined_thread_names));
	dynamic_predefined_count = 0;
	pr_info("sbe: Cleared all dynamic predefined threads\n");
	mutex_unlock(&predefined_thread_mutex);
}

/* Show all predefined thread names */
static int show_all_predefined_threads(char *buf, int buf_size)
{
	int len = 0;
	int i;

	len += snprintf(buf + len, buf_size - len, "Static predefined threads:\n");
	for (i = 0; i < STATIC_PREDEFINED_CNT; i++) {
		len += snprintf(buf + len, buf_size - len, "  %s\n",
				static_predefined_thread_names[i]);
		if (len >= buf_size - 1)
			break;
	}

	mutex_lock(&predefined_thread_mutex);
	len += snprintf(buf + len, buf_size - len,
			"Dynamic predefined threads (%d):\n",
			dynamic_predefined_count);
	for (i = 0; i < dynamic_predefined_count; i++) {
		len += snprintf(buf + len, buf_size - len, "  %s\n",
				dynamic_predefined_thread_names[i]);
		if (len >= buf_size - 1)
			break;
	}
	mutex_unlock(&predefined_thread_mutex);

	return len;
}

/* Helper: Find slot to insert predefined thread */
static int find_insert_slot_for_predefined(int best_thread_idx, int i)
{
	int j, k;
	int insert_idx = -1;

	/* Find empty slot */
	for (j = 0; j < BOOST_THREAD_MAX_CNT; j++) {
		if (boost_thread_pool[j].tid <= 0) {
			insert_idx = j;
			break;
		}
	}

	/* If no empty slot, check for same name but smaller cpu_time_delta */
	if (insert_idx == -1 && i >= 0 && i < STATIC_PREDEFINED_CNT) {
		for (j = 0; j < BOOST_THREAD_MAX_CNT; j++) {
			if (!boost_thread_pool[j].is_predefined)
				continue;
			if (strstr(boost_thread_pool[j].comm,
				static_predefined_thread_names[i]) == NULL)
				continue;

			for (k = 0; k < stat_count; k++) {
				if (stats[k].tid != boost_thread_pool[j].tid)
					continue;
				if (best_thread_idx >= 0 && best_thread_idx < stat_count &&
					   stats[best_thread_idx].cpu_time_delta >
					   stats[k].cpu_time_delta) {
					insert_idx = j;
					sbe_trace(
						"Replacing predefined thread: old tid=%d (delta=%llu) with new tid=%d (delta=%llu)\n",
						boost_thread_pool[j].tid,
						stats[k].cpu_time_delta,
						stats[best_thread_idx].tid,
						stats[best_thread_idx].cpu_time_delta);
				}
				break;
			}
			if (insert_idx != -1)
				break;
		}
	}

	/* If still no slot, replace the last non-predefined thread */
	if (insert_idx == -1) {
		for (j = BOOST_THREAD_MAX_CNT - 1; j >= 0; j--) {
			if (!boost_thread_pool[j].is_predefined) {
				insert_idx = j;
				break;
			}
		}
	}

	return insert_idx;
}

/* Helper: Add predefined thread to boost pool */
static void add_predefined_to_boost_pool(int insert_idx, int best_thread_idx)
{
	if (insert_idx < 0 || insert_idx >= BOOST_THREAD_MAX_CNT ||
	    best_thread_idx < 0 || best_thread_idx >= stat_count)
		return;

	boost_thread_pool[insert_idx].tid = stats[best_thread_idx].tid;
	boost_thread_pool[insert_idx].pid = app_pid;
	strscpy(boost_thread_pool[insert_idx].comm,
		stats[best_thread_idx].comm,
		TASK_COMM_LEN);
	boost_thread_pool[insert_idx].boost_flag = 0;
	boost_thread_pool[insert_idx].is_predefined = 1;
	boost_thread_pool[insert_idx].boost_policy.vip_boost_level =
		sbe_ux_engine_static_thread_vip_level;
	boost_thread_pool[insert_idx].boost_policy.uclamp_min =
		sbe_ux_engine_static_thread_uclamp_min;
	boost_thread_pool[insert_idx].boost_policy.uclamp_max =
		sbe_ux_engine_static_thread_uclamp_max;
	boost_thread_pool[insert_idx].boost_policy.cpu_prefer =
		sbe_ux_engine_static_thread_cpu_prefer_mask;
	sbe_trace(
		"Added best predefined thread to boost pool: tid=%d, comm=%s, cpu_time_delta=%llu\n",
		stats[best_thread_idx].tid,
		stats[best_thread_idx].comm,
		stats[best_thread_idx].cpu_time_delta);
}

/* Helper function to check dynamic predefined threads and update best match */
static void check_dynamic_predefined_threads(int *best_thread_idx, u64 *max_cpu_time_delta)
{
	int j, k;

	mutex_lock(&predefined_thread_mutex);
	for (k = 0; k < dynamic_predefined_count; k++) {
		if (strlen(dynamic_predefined_thread_names[k]) == 0)
			continue;

		for (j = 0; j < stat_count; j++) {
			if (strstr(stats[j].comm, dynamic_predefined_thread_names[k]) == NULL)
				continue;

			if (stats[j].cpu_time_delta > *max_cpu_time_delta) {
				*max_cpu_time_delta = stats[j].cpu_time_delta;
				*best_thread_idx = j;
			}
		}
	}
	mutex_unlock(&predefined_thread_mutex);
}

/* Ensure predefined threads are in boost_thread_pool */
static void sbe_ensure_predefined_threads_in_boost_pool(void)
{
	int i, j, found;

	/* First, mark existing predefined threads */
	for (i = 0; i < BOOST_THREAD_MAX_CNT; i++) {
		if (boost_thread_pool[i].tid > 0)
			boost_thread_pool[i].is_predefined = is_predefined_thread(boost_thread_pool[i].comm);
	}

	/* For each predefined thread name, find the thread with the largest cpu_time_delta */
	for (i = 0; i < STATIC_PREDEFINED_CNT; i++) {
		int best_thread_idx = -1;
		u64 max_cpu_time_delta = 0;

		/*
		 * Find all threads with this predefined name,
		 * select the one with the largest cpu_time_delta
		 */
		for (j = 0; j < stat_count; j++) {
			if (strstr(stats[j].comm, static_predefined_thread_names[i]) != NULL) {
				if (stats[j].cpu_time_delta > max_cpu_time_delta) {
					max_cpu_time_delta = stats[j].cpu_time_delta;
					best_thread_idx = j;
				}
			}
		}

		/* Check dynamic predefined thread names */
		check_dynamic_predefined_threads(&best_thread_idx, &max_cpu_time_delta);

		/* If found, ensure it is in boost_thread_pool */
		if (best_thread_idx >= 0 && best_thread_idx < stat_count) {
			found = 0;
			for (j = 0; j < BOOST_THREAD_MAX_CNT; j++) {
				if (boost_thread_pool[j].tid == stats[best_thread_idx].tid) {
					found = 1;
					boost_thread_pool[j].is_predefined = 1;
					sbe_trace(
						"Found predefined thread in boost pool: tid=%d, comm=%s, cpu_time_delta=%llu\n",
						stats[best_thread_idx].tid,
						stats[best_thread_idx].comm,
						stats[best_thread_idx].cpu_time_delta);
					break;
				}
			}

			/* If not found, add to boost_thread_pool */
			if (!found) {
				int insert_idx;

				insert_idx = find_insert_slot_for_predefined(best_thread_idx, i);
				if (insert_idx != -1)
					add_predefined_to_boost_pool(insert_idx, best_thread_idx);
			}
		}
	}
}

static int heavy_thread_info_cmp(const void *a, const void *b)
{
	const struct heavy_thread_info *ta = a;
	const struct heavy_thread_info *tb = b;

	if (tb->cpu_time_delta > ta->cpu_time_delta)
		return 1;
	else if (tb->cpu_time_delta < ta->cpu_time_delta)
		return -1;
	else
		return 0;
}
static bool should_unboost_thread(struct boost_thread_info *info, u64 current_pelt)
{
	u64 threshold;
	u64 relative_threshold;

	if (!sbe_ux_engine_pelt_auto_unboost_enable)
		return false;

	/* Update peak PELT value */
	if (current_pelt > info->pelt_peak)
		info->pelt_peak = current_pelt;

	/*
	 * Calculate dynamic threshold (peak * ratio%,
	 * but not lower than min threshold)
	 */
	relative_threshold = info->pelt_peak * sbe_ux_engine_pelt_unboost_ratio / 100;
	threshold = (relative_threshold > sbe_ux_engine_pelt_min_threshold_ns) ?
		relative_threshold : sbe_ux_engine_pelt_min_threshold_ns;

	/* Check if current load is below threshold */
	if (current_pelt < threshold) {
		info->pelt_low_count++;

		/* Consecutive low load detection */
		if (info->pelt_low_count >= sbe_ux_engine_pelt_consecutive_low) {
			/* Extra protection: predefined threads don't auto-unboost */
			if (info->is_predefined)
				return false;

			sbe_trace("should_unboost: tid=%d, pelt=%llu, peak=%llu, threshold=%llu, count=%d\n",
				info->tid, current_pelt, info->pelt_peak,
				threshold, info->pelt_low_count);
			return true;
		}
	} else {
		info->pelt_low_count = 0;
	}

	return false;
}

/* Refresh boost_thread_pool with predefined threads from the given process */
void refresh_boost_thread_pool(pid_t app_pid)
{
	struct task_struct *task;
	struct task_struct *t;
	int i;
	int found_count = 0;

	sbe_trace("%s: Clearing and refreshing boost_thread_pool for app_pid=%d\n", __func__, app_pid);

	/* Completely clear boost_thread_pool */
	memset(boost_thread_pool, 0, sizeof(boost_thread_pool));
	for (i = 0; i < BOOST_THREAD_MAX_CNT; i++) {
		boost_thread_pool[i].tid = -1;
		boost_thread_pool[i].pid = 0;
	}

	/* Find the main process task_struct */
	rcu_read_lock();
	task = find_task_by_vpid(app_pid);
	if (!task) {
		rcu_read_unlock();
		sbe_trace("%s: Process %d not found\n", __func__, app_pid);
		return;
	}
	get_task_struct(task);
	rcu_read_unlock();

	/* Iterate through all threads in the thread group */
	for_each_thread(task, t) {
		int is_predefined = 0;

		/* Check if this thread matches any predefined thread name */
		is_predefined = is_predefined_thread(t->comm);

		if (!is_predefined)
			continue;

		/* Find an empty slot to add the predefined thread */
		for (i = 0; i < BOOST_THREAD_MAX_CNT; i++) {
			if (boost_thread_pool[i].tid <= 0) {
				/* Found empty slot */
				boost_thread_pool[i].tid = t->pid;
				boost_thread_pool[i].pid = app_pid;
				strscpy(boost_thread_pool[i].comm, t->comm, TASK_COMM_LEN);
				boost_thread_pool[i].boost_flag = 0;
				boost_thread_pool[i].is_predefined = 1;
				boost_thread_pool[i].boost_policy.vip_boost_level =
					sbe_ux_engine_static_thread_vip_level;
				boost_thread_pool[i].boost_policy.uclamp_min =
					sbe_ux_engine_static_thread_uclamp_min;
				boost_thread_pool[i].boost_policy.uclamp_max =
					sbe_ux_engine_static_thread_uclamp_max;
				boost_thread_pool[i].boost_policy.cpu_prefer =
					sbe_ux_engine_static_thread_cpu_prefer_mask;
				found_count++;
				sbe_trace("Added predefined thread: tid=%d, comm=%s, pid=%d\n",
					t->pid, t->comm, app_pid);
				break;
			}
		}
	}

	put_task_struct(task);

	sbe_trace("%s: Refresh complete, found %d predefined threads\n",
		__func__, found_count);
}

/*
 * void set_top_app_cpumask(unsigned int cpumask_val)
 * {
 *	set_group_prefer_cpus_by_name(cpumask_val, "top-app");
 * }
 * EXPORT_SYMBOL_GPL(set_top_app_cpumask);
 */

static void sbe_set_per_boost_thread_policy(int tid, int enable, struct boost_policy_info policy)
{
	if (tid <= 0)
		return;

#if IS_ENABLED(CONFIG_MTK_SCHEDULER) && IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
	if (enable)
		set_vip_ctrl_node(tid, policy.vip_boost_level, 12, 2);
	else
		unset_vip_ctrl_node(tid, policy.vip_boost_level, 2);
#endif
	if (enable) {
		do_enable_binder_uclamp_inheritance(enable);
		do_set_binder_uclamp_param(tid, policy.uclamp_max, policy.uclamp_min);
	} else {
		do_unset_binder_uclamp_param(tid);
	}

	if (enable)
		set_task_ls_prefer_cpus(tid, policy.cpu_prefer);
	else
		unset_task_ls_prefer_cpus(tid);

	sbe_trace("%s: tid %d, enable %d, cpu_prefer %d, uclamp_min %d, uclamp_max %d\n",
		__func__, tid, enable, policy.cpu_prefer,
		policy.uclamp_min, policy.uclamp_max);
}

static void sbe_set_boost_thread_policy(int enable)
{
	int i;

	if (enable) {
		for (i = 0; i < BOOST_THREAD_MAX_CNT; i++) {
			if (boost_thread_pool[i].tid > 0 && !boost_thread_pool[i].boost_flag) {
				sbe_set_per_boost_thread_policy(boost_thread_pool[i].tid, 1,
								boost_thread_pool[i].boost_policy);
				boost_thread_pool[i].boost_flag = 1;
				sbe_ux_engine_boost_status = UX_ENGINE_ON_BOOST;

				/* Initialize PELT tracking fields */
				boost_thread_pool[i].pelt_peak = 0;
				boost_thread_pool[i].pelt_boost_start = 0;
				boost_thread_pool[i].pelt_low_count = 0;
				boost_thread_pool[i].last_check_time = get_jiffies_64();
			}
		}
	} else {
		for (i = 0; i < BOOST_THREAD_MAX_CNT; i++) {
			if (boost_thread_pool[i].tid > 0 && boost_thread_pool[i].boost_flag) {
				sbe_set_per_boost_thread_policy(boost_thread_pool[i].tid, 0,
								boost_thread_pool[i].boost_policy);
				boost_thread_pool[i].boost_flag = 0;
				sbe_ux_engine_boost_status = UX_ENGINE_FREE_BOOST;
			}
		}
	}
}

static int sbe_get_boost_thread_pool_status(char *buf, int buf_size)
{
	int len = 0;
	int i;
	int active_count = 0;

	/* Count active threads */
	for (i = 0; i < BOOST_THREAD_MAX_CNT; i++) {
		if (boost_thread_pool[i].tid > 0)
			active_count++;
	}

	len += snprintf(buf + len, buf_size - len,
			"Current boost_thread_pool (%d active):\n",
			active_count);

	if (active_count > 0) {
		/* Table header */
		len += snprintf(buf + len, buf_size - len,
				"%-3s %-8s %-16s %-5s %-4s %-3s %-8s %-8s %-3s\n",
				"IDX", "TID", "COMM", "BOOST", "PRED", "VIP", "UMIN", "UMAX", "CPU");

		/* Separator */
		len += snprintf(buf + len, buf_size - len,
				"--- -------- ---------------- ----- ---- --- -------- -------- ---\n");

		/* Data rows */
		for (i = 0; i < BOOST_THREAD_MAX_CNT; i++) {
			if (boost_thread_pool[i].tid > 0) {
				len += snprintf(buf + len, buf_size - len,
						"%-3d %-8d %-16s %-5d %-4d %-3d %-8d %-8d %-3d\n",
						i,
						boost_thread_pool[i].tid,
						boost_thread_pool[i].comm,
						boost_thread_pool[i].boost_flag,
						boost_thread_pool[i].is_predefined,
						boost_thread_pool[i].boost_policy.vip_boost_level,
						boost_thread_pool[i].boost_policy.uclamp_min,
						boost_thread_pool[i].boost_policy.uclamp_max,
						boost_thread_pool[i].boost_policy.cpu_prefer);
				if (len >= buf_size - 1)
					break;
			}
		}
	} else {
		len += snprintf(buf + len, buf_size - len,
				"No active threads in boost pool.\n");
	}

	return len;
}

static void sbe_update_heavy_threads(void)
{
	int i, j;
	int boost_idx = 0;

	/* Must Force Rest pre boost thread pool */
	sbe_set_boost_thread_policy(0);

	heavy_thread_count = 0;
	memset(heavy_thread_pool, 0, sizeof(heavy_thread_pool));
	for (i = 0; i < stat_count; ++i) {
		if (prev_stats[i].cpu_time_delta > HEAVY_THREAD_THRESHOLD &&
		    strcmp(prev_stats[i].comm, "HeapTaskDaemon") != 0) {
			if (heavy_thread_count < MAX_HEAVY_THREADS) {
				heavy_thread_pool[heavy_thread_count].tid = prev_stats[i].tid;
				heavy_thread_pool[heavy_thread_count].cpu_time_delta = prev_stats[i].cpu_time_delta;
				strscpy(heavy_thread_pool[heavy_thread_count].comm,
					prev_stats[i].comm, TASK_COMM_LEN);
				heavy_thread_count++;
			}
		}
	}
	sbe_trace("Heavy thread pool updated, count=%d\n", heavy_thread_count);

	sort(heavy_thread_pool, heavy_thread_count,
	     sizeof(struct heavy_thread_info), heavy_thread_info_cmp, NULL);

	for (i = 0; i < heavy_thread_count; ++i) {
		sbe_trace("Heavy thread[%d]: tid=%d, name=%s, cpu_time_delta=%llu\n",
			i, heavy_thread_pool[i].tid,
			heavy_thread_pool[i].comm,
			heavy_thread_pool[i].cpu_time_delta);
	}

	/* Clear boost_thread_pool */
	memset(boost_thread_pool, 0, sizeof(boost_thread_pool));
	for (i = 0; i < BOOST_THREAD_MAX_CNT; i++) {
		boost_thread_pool[i].tid = -1;
		boost_thread_pool[i].pid = 0;
	}

	/* First, ensure predefined threads are in boost_thread_pool */
	sbe_ensure_predefined_threads_in_boost_pool();

	/*
	 * Then fill in heavy threads,
	 * but do not overwrite predefined threads
	 */
	for (i = 0; i < heavy_thread_count && boost_idx < BOOST_THREAD_MAX_CNT; i++) {
		/*
		 * Check if this heavy thread is already in boost_thread_pool
		 * (may be a predefined thread)
		 */
		int already_exists = 0;

		for (j = 0; j < BOOST_THREAD_MAX_CNT; j++) {
			if (boost_thread_pool[j].tid == heavy_thread_pool[i].tid) {
				already_exists = 1;
				break;
			}
		}

		if (!already_exists) {
			/* Find an empty slot */
			while (boost_idx < BOOST_THREAD_MAX_CNT && boost_thread_pool[boost_idx].tid > 0)
				boost_idx++;

			if (boost_idx < BOOST_THREAD_MAX_CNT) {
				boost_thread_pool[boost_idx].tid = heavy_thread_pool[i].tid;
				boost_thread_pool[boost_idx].pid = app_pid;
				strscpy(boost_thread_pool[boost_idx].comm,
					heavy_thread_pool[i].comm, TASK_COMM_LEN);
				boost_thread_pool[boost_idx].boost_flag = 0;
				boost_thread_pool[boost_idx].is_predefined =
					is_predefined_thread(heavy_thread_pool[i].comm);
				/* Initialize boost_policy fields */
				if (boost_thread_pool[boost_idx].is_predefined) {
					/* Predefined threads use higher boost policy */
					boost_thread_pool[boost_idx].boost_policy.vip_boost_level =
						sbe_ux_engine_static_thread_vip_level;
					boost_thread_pool[boost_idx].boost_policy.uclamp_min =
						sbe_ux_engine_static_thread_uclamp_min;
					boost_thread_pool[boost_idx].boost_policy.uclamp_max =
						sbe_ux_engine_static_thread_uclamp_max;
					boost_thread_pool[boost_idx].boost_policy.cpu_prefer =
						sbe_ux_engine_static_thread_cpu_prefer_mask;
				} else {
					/* Normal heavy threads use standard boost policy */
					boost_thread_pool[boost_idx].boost_policy.vip_boost_level =
						sbe_ux_engine_top_thread_vip_level;
					boost_thread_pool[boost_idx].boost_policy.uclamp_min =
						sbe_ux_engine_top_thread_uclamp_min;
					boost_thread_pool[boost_idx].boost_policy.uclamp_max =
						sbe_ux_engine_top_thread_uclamp_max;
					boost_thread_pool[boost_idx].boost_policy.cpu_prefer =
						sbe_ux_engine_top_thread_cpu_prefer_mask;
				}
				boost_idx++;
			}
		}
	}

	/* Print final boost_thread_pool status */
	for (i = 0; i < BOOST_THREAD_MAX_CNT; i++) {
		if (boost_thread_pool[i].tid > 0) {
			sbe_trace("Boost thread[%d]: tid=%d, comm=%s, predefined=%d\n",
				i, boost_thread_pool[i].tid,
				boost_thread_pool[i].comm,
				boost_thread_pool[i].is_predefined);
		}
	}
}

static void sbe_monitor_loading_work_func(struct work_struct *work)
{
	int i, j;
	u64 now;

	if (!sbe_collect_thread_stats_fp)
		return;

	sbe_collect_thread_stats_fp(
		app_pid,
		stats,
		&stat_count,
		prev_stats,
		&prev_stat_count,
		MAX_THREADS,
		LOADING_HISTORY_LEN,
		&sample_count,
		monitoring,
		&end_timer
	);

	/* Do loading ranking every 100ms */
	sbe_sort_loading_poll();
	/*
	 * if (monitoring && (*sample_count_ptr) % 10 == 0) {
	 *	sbe_sort_loading_100ms();
	 *	sbe_ensure_predefined_threads_in_boost_pool();
	 * }
	 */

	/* Check PELT-based auto-unboost for active boost threads */
	if (monitoring && sbe_ux_engine_boost_status == UX_ENGINE_ON_BOOST) {
		now = get_jiffies_64();

		for (i = 0; i < BOOST_THREAD_MAX_CNT; i++) {
			if (boost_thread_pool[i].tid <= 0 || !boost_thread_pool[i].boost_flag)
				continue;

			/* Check at configured interval */
			if (jiffies_to_msecs(now - boost_thread_pool[i].last_check_time) <
				sbe_ux_engine_pelt_check_interval_ms)
				continue;

			boost_thread_pool[i].last_check_time = now;

			/* Find corresponding thread stats */
			for (j = 0; j < stat_count; j++) {
				if (stats[j].tid == boost_thread_pool[i].tid) {
					if (should_unboost_thread(&boost_thread_pool[i],
								stats[j].pelt_estimated_runtime)) {
						sbe_trace("Auto-unboost thread: tid=%d, comm=%s, pelt=%llu\n",
							boost_thread_pool[i].tid,
							boost_thread_pool[i].comm,
							stats[j].pelt_estimated_runtime);
						sbe_set_per_boost_thread_policy(
							boost_thread_pool[i].tid, 0,
							boost_thread_pool[i].boost_policy);
						boost_thread_pool[i].boost_flag = 0;
					}
					break;
				}
			}
		}
	}

	/* Stop monitoring and sort after sbe_ux_engine_boost_time_seconds */
	if (monitoring &&
		(sample_count >= (sbe_ux_engine_boost_time_seconds * 1000 /
			sbe_ux_engine_poll_thread_timer_interval_ms))) {
		sbe_sort_running_end();
		end_timer = 1;
	}

	if (end_timer) {
		monitoring = 0;
		sbe_update_heavy_threads();
		sample_count = 0;
		sbe_trace("Monitor stopped, heavy threads updated\n");
	} else {
		hrtimer_start(&sbe_loading_monitor_timer,
		ktime_set(0, (NSEC_PER_SEC / 1000) *
			sbe_ux_engine_poll_thread_timer_interval_ms),
			HRTIMER_MODE_REL);
}
}

static DECLARE_WORK(sbe_monitor_loading_work, sbe_monitor_loading_work_func);

static enum hrtimer_restart sbe_monitor_timer_callback(struct hrtimer *timer)
{
	schedule_work(&sbe_monitor_loading_work);
	/* pr_info("Mschedule_work sbe_monitor_loading_work\n"); */
	return HRTIMER_NORESTART;
}


static void sbe_start_thread_monitor_loading_work_fn(struct work_struct *work)
{
	int i, j;
	int need_refresh = 0;

	if (!sbe_collect_thread_stats_fp)
		return;


	sbe_set_boost_thread_policy(0);

	/*
	 * Before boosting, check if any predefined thread in boost_thread_pool
	 * has a main thread pid (pid) different from the current app_pid.
	 * If so, refresh boost_thread_pool with threads from the current app_pid.
	 */
	for (int k = 0; k < BOOST_THREAD_MAX_CNT; k++) {
		if (boost_thread_pool[k].is_predefined && boost_thread_pool[k].pid != app_pid) {
			need_refresh = 1;
			break;
		}
	}
	if (need_refresh)
		refresh_boost_thread_pool(app_pid);


	sbe_set_boost_thread_policy(1);

	monitoring = 0;
	sample_count = 0;
	end_timer = 0;

	stat_count = 0;
	prev_stat_count = 0;

	for (i = 0; i < MAX_THREADS; i++) {
		stats[i].tid = -1;
		stats[i].best_running_history_count = 0;
		for (j = 0; j < LOADING_HISTORY_LEN; j++)
			stats[i].best_running_history[j] = 0;
	}

	for (i = 0; i < MAX_THREADS; i++) {
		prev_stats[i].tid = -1;
		prev_stats[i].best_running_history_count = 0;
		for (j = 0; j < LOADING_HISTORY_LEN; j++)
			prev_stats[i].best_running_history[j] = 0;
	}

	sbe_collect_thread_stats_fp(
		app_pid,
		stats,
		&stat_count,
		prev_stats,
		&prev_stat_count,
		MAX_THREADS,
		LOADING_HISTORY_LEN,
		&sample_count,
		monitoring,
		&end_timer
	);
	monitoring = 1;

	hrtimer_start(&sbe_loading_monitor_timer,
	ktime_set(0, (NSEC_PER_SEC / 1000) *
		sbe_ux_engine_poll_thread_timer_interval_ms),
		HRTIMER_MODE_REL);
	sbe_trace("Monitor started for pid %d\n", app_pid);
	pr_info("Monitor started for pid %d\n", app_pid);

	hrtimer_start(&sbe_ux_engine_reset_policy_timer,
		ktime_set(0, NSEC_PER_SEC * sbe_ux_engine_boost_timeout_seconds),
		HRTIMER_MODE_REL);
}

static DECLARE_WORK(sbe_start_thread_monitor_loading_work, sbe_start_thread_monitor_loading_work_fn);

static void sbe_start_thread_monitor(pid_t pid)
{
	if (pid <= 0)
		return;

	app_pid = pid;
	start_time = get_jiffies_64();
	schedule_work(&sbe_start_thread_monitor_loading_work);
}

/**
 * sbe_parse_activity_info - Parse activity information string
 * @s_name: Input string in format "pkg|act|last_pkg|last_act"
 * @package_name: Output buffer for package name
 * @activity_name: Output buffer for activity name
 * @last_package_name: Output buffer for last package name
 * @last_activity_name: Output buffer for last activity name
 * @buf_size: Size of output buffers
 *
 * Returns: Number of tokens parsed (should be 4 for success)
 */
static int sbe_parse_activity_info(const char *s_name,
				    char *package_name,
				    char *activity_name,
				    char *last_package_name,
				    char *last_activity_name,
				    size_t buf_size)
{
	char s_name_copy[1024] = {0};
	char *token;
	char *ptr;
	int token_count = 0;

	if (!s_name || !package_name || !activity_name ||
	    !last_package_name || !last_activity_name) {
		return 0;
	}

	/* Make a copy of s_name since strsep modifies the string */
	strscpy(s_name_copy, s_name, sizeof(s_name_copy));

	ptr = s_name_copy;

	/* Parse tokens separated by '|' using strsep */
	while ((token = strsep(&ptr, "|")) != NULL && token_count < 4) {
		switch (token_count) {
		case 0:
			/* First token: package_name */
			strscpy(package_name, token, buf_size);
			break;
		case 1:
			/* Second token: activity_name */
			strscpy(activity_name, token, buf_size);
			break;
		case 2:
			/* Third token: last_package_name */
			strscpy(last_package_name, token, buf_size);
			break;
		case 3:
			/* Fourth token: last_activity_name */
			strscpy(last_activity_name, token, buf_size);
			break;
		}
		token_count++;
	}

	return token_count;
}

int sbe_do_activity_switch(int start, int pid, int lastPid, char *s_name)
{
	char pkg[SBE_PKG_NAME_LEN] = {0};
	char act[SBE_ACTIVITY_NAME_LEN] = {0};
	char last_pkg[SBE_PKG_NAME_LEN] = {0};
	char last_act[SBE_ACTIVITY_NAME_LEN] = {0};
	int token_count = 0;

	/* Early return: check prerequisites */
	if (!sbe_ux_engine_enable || pid <= 0 || !s_name)
		return 0;

	sbe_trace("%s: pid=%d, lastPid=%d, info=%s", __func__, pid, lastPid, s_name);

	/* Parse activity information: "pkg|act|last_pkg|last_act" */
	token_count = sbe_parse_activity_info(s_name, pkg, act, last_pkg, last_act,
					      SBE_PKG_NAME_LEN);

	/* Validate parsed data */
	if (token_count < 4) {
		sbe_miniprogram_reset();
		return 0;
	}

	/* Verify if it's a supported mini program platform */
	if (!sbe_miniprogram_check(pkg, act, pid)) {
		sbe_miniprogram_reset();
		return 0;
	}

	/* Mini program detected - start monitoring */
	sbe_trace("SBE: Mini program detected [%s] pkg=%s, act=%s, pid=%d->%d\n",
		sbe_miniprogram_get_platform_name(), pkg, act, lastPid, pid);

	sbe_start_thread_monitor(pid);

	return 0;
}
EXPORT_SYMBOL(sbe_do_activity_switch);


static void sbe_ux_engine_reset_policy_work_func(struct work_struct *work)
{
	sbe_set_boost_thread_policy(0);
}

static DECLARE_WORK(sbe_ux_engine_reset_policy_work, sbe_ux_engine_reset_policy_work_func);

static enum hrtimer_restart sbe_ux_engine_reset_policy_timer_callback(struct hrtimer *timer)
{
	schedule_work(&sbe_ux_engine_reset_policy_work);
	sbe_trace("Force Rest UX Engine Policy");
	return HRTIMER_NORESTART;
}


void sbe_init_ux_engine_ctrl(void)
{
	int i;

	sbe_ux_engine_enable = 1;

	for (i = 0; i < BOOST_THREAD_MAX_CNT; i++) {
		boost_thread_pool[i].tid = -1;
		boost_thread_pool[i].pid = 0;
		memset(boost_thread_pool[i].comm, 0, TASK_COMM_LEN);
		boost_thread_pool[i].boost_flag = 0;
		boost_thread_pool[i].is_predefined = 0;
		/* Initialize boost_policy fields */
		boost_thread_pool[i].boost_policy.vip_boost_level = -1;
		boost_thread_pool[i].boost_policy.uclamp_min = -1;
		boost_thread_pool[i].boost_policy.uclamp_max = -1;
		boost_thread_pool[i].boost_policy.cpu_prefer = 0xff;
		/* Initialize PELT tracking fields */
		boost_thread_pool[i].pelt_peak = 0;
		boost_thread_pool[i].pelt_boost_start = 0;
		boost_thread_pool[i].pelt_low_count = 0;
		boost_thread_pool[i].last_check_time = 0;
	}

	hrtimer_setup(&sbe_loading_monitor_timer, &sbe_monitor_timer_callback,
		CLOCK_MONOTONIC, HRTIMER_MODE_REL);
	hrtimer_setup(&sbe_ux_engine_reset_policy_timer,
		&sbe_ux_engine_reset_policy_timer_callback,
		CLOCK_MONOTONIC, HRTIMER_MODE_REL);
}
/* sysfs: add predefined thread name */
static ssize_t predefined_thread_add_store(struct kobject *kobj,
					struct kobj_attribute *attr,
					const char *buf, size_t count)
{
	char thread_name[PREDEFINED_THREAD_NAME_LEN];
	int ret;
	size_t len;

	if (count >= PREDEFINED_THREAD_NAME_LEN) {
		/* Thread name too long (max 15 chars) */
		return -EINVAL;
	}

	/* Copy and remove newline */
	len = count;
	strscpy(thread_name, buf, len + 1);
	if (len > 0 && thread_name[len - 1] == '\n')
		thread_name[len - 1] = '\0';

	ret = add_dynamic_predefined_thread(thread_name);
	if (ret < 0)
		return ret;

	return count;
}

/* sysfs: show all predefined thread names */
static ssize_t predefined_thread_list_show(struct kobject *kobj,
					struct kobj_attribute *attr,
					char *buf)
{
	return show_all_predefined_threads(buf, PAGE_SIZE);
}

/* sysfs: clear dynamic predefined thread names */
static ssize_t predefined_thread_clear_store(struct kobject *kobj,
					struct kobj_attribute *attr,
					const char *buf, size_t count)
{
	if (strncmp(buf, "clear", 5) == 0 || strncmp(buf, "1", 1) == 0) {
		clear_dynamic_predefined_threads();
		return count;
	}

	/* Invalid command. Use 'clear' or '1' to clear dynamic threads */
	return -EINVAL;
}

/* sysfs: show current boost_thread_pool status */
static ssize_t boost_thread_pool_show(struct kobject *kobj,
				struct kobj_attribute *attr,
				 char *buf)
{
	return sbe_get_boost_thread_pool_status(buf, PAGE_SIZE);
}

/* Use macros defined in sbe_sysfs.h to create attributes */
KOBJ_ATTR_WO(predefined_thread_add);
KOBJ_ATTR_RO(predefined_thread_list);
KOBJ_ATTR_WO(predefined_thread_clear);
KOBJ_ATTR_RO(boost_thread_pool);

/* Initialize predefined thread sysfs interface */
int sbe_predefined_sysfs_init(struct kobject *parent)
{
	int ret;

	/* Create predefined subdirectory under sbe */
	ret = sbe_sysfs_create_dir(parent, "predefined", &predefined_kobj);
	if (ret) {
		pr_err("sbe: Failed to create predefined directory\n");
		return ret;
	}

	/* Create attribute files */
	sbe_sysfs_create_file(predefined_kobj, &kobj_attr_predefined_thread_add);
	sbe_sysfs_create_file(predefined_kobj, &kobj_attr_predefined_thread_list);
	sbe_sysfs_create_file(predefined_kobj, &kobj_attr_predefined_thread_clear);
	sbe_sysfs_create_file(predefined_kobj, &kobj_attr_boost_thread_pool);

	return 0;
}

/* Cleanup predefined thread sysfs interface */
void sbe_predefined_sysfs_exit(void)
{
	if (predefined_kobj) {
		sbe_sysfs_remove_file(predefined_kobj, &kobj_attr_predefined_thread_add);
		sbe_sysfs_remove_file(predefined_kobj, &kobj_attr_predefined_thread_list);
		sbe_sysfs_remove_file(predefined_kobj, &kobj_attr_predefined_thread_clear);
		sbe_sysfs_remove_file(predefined_kobj, &kobj_attr_boost_thread_pool);
		sbe_sysfs_remove_dir(&predefined_kobj);
		pr_info("sbe: Removed predefined thread sysfs interface\n");
	}
}
