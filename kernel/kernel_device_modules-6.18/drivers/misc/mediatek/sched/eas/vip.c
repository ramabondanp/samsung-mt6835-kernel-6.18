// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023 MediaTek Inc.
 */
#include <linux/sched.h>
#include <linux/sched/cputime.h>
#include <sched/sched.h>
#include <trace/hooks/sched.h>
#include <trace/hooks/cgroup.h>

#include "vip.h"
#include "eas_plus.h"
#include "util/tsk_util.h"
#include "camera_policy.h"

#include "sched_trace.h"
#include "sched_lock_ctrl.h"
#include "mt-plat/mtk_irq_mon.h"
#define CREATE_TRACE_POINTS
#include "vip_trace.h"
#undef CREATE_TRACE_POINTS

static bool vip_switch_push;
static int *tgid_vip_arr;

int tgid_vip_status;
unsigned int ls_vip_threshold                   =  DEFAULT_VIP_PRIO_THRESHOLD;
bool vip_enable;
DEFINE_KNOB(vip_timer, 0);
DEFINE_KNOB(vip_timer_idle_pull, 0);
DEFINE_KNOB(vip_timer_skip_on_enqueue, 0);
DEFINE_KNOB(vip_timer_period_by_prio, 0);
DEFINE_KNOB(vvip_idle_pull, 1);
DEFINE_PER_CPU(struct vip_rq, vrq);
EXPORT_PER_CPU_SYMBOL(vrq);

#define is_VIP_basic(vse)          (vse->basic_vip)
#define is_VIP_cg(vse)             (vse->cg_vip)
#define is_VIP_tg(vse)             (vse->tg_vip)
#define is_VIP_ls(vse)             (vse->ls_vip)
#define is_VVIP(vse)               (vse->vvip)
#define is_priority_based_vip(vse) ((vse->priority_based_prio <= MAX_PRIORITY_BASED_VIP) &&	\
	(vse->priority_based_prio >= MIN_PRIORITY_BASED_VIP))

/**
 * vip_list_add - add @node to @head
 *
 * @node:	&struct plist_node pointer
 * @head:	&struct plist_head pointer
 */
static void vip_list_add(struct plist_node *node, struct plist_head *head, bool at_front)
{
	struct plist_node *first, *iter, *prev = NULL, *last, *reverse_iter;
	struct list_head *node_next = &head->node_list;
	bool found;

	WARN_ON(!plist_node_empty(node));
	WARN_ON(!list_empty(&node->prio_list));

	if (plist_head_empty(head))
		goto ins_node;

	first = iter = plist_first(head);
	last = reverse_iter = list_entry(first->prio_list.prev, struct plist_node, prio_list);

	do {
		found = at_front ? (node->prio >= iter->prio) : (node->prio > iter->prio);
		if (found) {
			node_next = &iter->node_list;
			if (node->prio == iter->prio) {
				/* Replace iter as the prio head */
				list_replace_init(&iter->prio_list, &node->prio_list);
				goto ins_node;
			}
			break;
		} else if (node->prio <= reverse_iter->prio) {
			prev = reverse_iter;
			iter = list_entry(reverse_iter->prio_list.next,
				struct plist_node, prio_list);
			if (likely(reverse_iter != last))
				node_next = &iter->node_list;
			break;
		}

		prev = iter;
		iter = list_entry(iter->prio_list.next,
				struct plist_node, prio_list);
		reverse_iter = list_entry(reverse_iter->prio_list.prev,
				struct plist_node, prio_list);
	} while (iter != first);

	if (!prev || prev->prio != node->prio)
		list_add_tail(&node->prio_list, &iter->prio_list);
ins_node:
	list_add_tail(&node->node_list, node_next);
}

/**
 * vip_list_del - Remove a @node from plist.
 *
 * @node:	&struct plist_node pointer - entry to be removed
 * @head:	&struct plist_head pointer - list head
 */
static void vip_list_del(struct plist_node *node, struct plist_head *head)
{
	if (!list_empty(&node->prio_list)) {
		if (node->node_list.next != &head->node_list) {
			struct plist_node *next;

			next = list_entry(node->node_list.next,
					struct plist_node, node_list);

			/* add the next plist_node into prio_list */
			if (list_empty(&next->prio_list))
				list_add(&next->prio_list, &node->prio_list);
		}
		list_del_init(&node->prio_list);
	}

	list_del_init(&node->node_list);
}

unsigned int sum_num_vip_in_cpu(int cpu)
{
	struct vip_rq *vip_rq = &per_cpu(vrq, cpu);

	return vip_rq->sum_nr_vip_tasks;
}
EXPORT_SYMBOL(sum_num_vip_in_cpu);

inline unsigned int num_vip_in_cpu(int cpu, int vip_prio)
{
	struct vip_rq *vip_rq = &per_cpu(vrq, cpu);

	return vip_rq->num_vip_tasks[vip_prio];
}

inline unsigned int get_num_higher_prio_vip(int cpu, int vip_prio)
{
	int sum_num = 0;

	for (vip_prio += 1; vip_prio < NUM_VIP_PRIO; vip_prio++)
		sum_num += num_vip_in_cpu(cpu, vip_prio);

	return sum_num;
}

static inline void set_vip_period(struct vip_rq *vip_rq, unsigned long long period)
{
	vip_rq->vip_period = period;
}

static inline unsigned long long get_vip_period(struct vip_rq *vip_rq)
{
	return vip_rq->vip_period;
}

static inline struct task_struct *task_of_vse(struct vip_sched_entity *vse)
{
	struct mtk_task *mts = container_of(vse, struct mtk_task, vip_task);
	struct task_struct *ts = task_of_mts(mts);
	return ts;
}

static inline struct task_struct *task_of_node(struct list_head *lh)
{
	struct plist_node *node = list_entry(lh, struct plist_node, node_list);
	struct vip_sched_entity *vse = list_entry(node, struct vip_sched_entity, node);

	return task_of_vse(vse);
}

static inline struct vip_sched_entity *task_vse(struct task_struct *p)
{
	return &((struct mtk_task *)android_task_vendor_data(p))->vip_task;
}

static int get_group_threshold(struct task_struct *p)
{
	struct cgroup_subsys_state *css = task_css(p, cpu_cgrp_id);
	struct task_group *tg = container_of(css, struct task_group, css);
	struct vip_task_group *vtg = &((struct mtk_tg *) tg->android_vendor_data1)->vtg;

	return vtg ? vtg->threshold : -1;
}

static int get_group_throttle_time(struct task_struct *p)
{
	struct cgroup_subsys_state *css = task_css(p, cpu_cgrp_id);
	struct task_group *tg = container_of(css, struct task_group, css);
	struct vip_task_group *vtg = &((struct mtk_tg *) tg->android_vendor_data1)->vtg;

	return vtg ? vtg->throttle_time : -1;
}

inline unsigned int vip_task_limit(struct vip_sched_entity *vse)
{
	return is_VIP_cg(vse) ? get_group_throttle_time(task_of_vse(vse)) : vse->throttle_time;
}
EXPORT_SYMBOL(vip_task_limit);

static inline bool is_vse_pushable(struct vip_sched_entity *vse)
{
	return (vse->vip_push_count < VIP_PUSH_COUNT);
}

static inline struct rq *rq_of_vrq(struct vip_rq *vip_rq)
{
	return cpu_rq(vip_rq->cpu);
}

static inline u64 vrq_clock(struct vip_rq *vip_rq)
{
	return rq_clock(rq_of_vrq(vip_rq));
}

static bool __vip_timer_restart(struct vip_rq *vip_rq, enum source source)
{
	struct hrtimer *timer = &vip_rq->vip_timer;
	ktime_t time = vip_rq->vip_time;
	struct vip_sched_entity *vse = vip_rq->pushable_vse;

	if (!vse)
		return false;

	/* Check if timer is queued or callback is running */
	if (hrtimer_is_queued(timer) || hrtimer_callback_running(timer))
		return false;

	hrtimer_start(timer, time, HRTIMER_MODE_REL_PINNED);

	trace_sched_vip_timer(vip_rq->cpu, task_of_vse(vse)->pid, time, VIP_TIMER_START, source);

	return true;
}

static void __vip_timer_start(void *arg)
{
	struct vip_rq *vip_rq = arg;
	struct rq *rq = rq_of_vrq(vip_rq);
	enum source source = READ_ONCE(vip_rq->timer_source);

	guard(eas_rq_lock)(rq);
	__vip_timer_restart(vip_rq, source);
}

static ktime_t compute_vip_expiry_locked(struct vip_rq *vip_rq, struct vip_sched_entity *vse)
{
	u64 now = vrq_clock(vip_rq);
	u64 last = vse->last_queued;
	u64 period = vip_rq->vip_period;
	u64 elapsed;

	if (unlikely(!last || now < last))
		return VIP_TIMER_SKIP;

	if (READ_ONCE(vip_timer_period_by_prio))
		period /= (vse->node.prio + 1);

	if (now == last)
		return READ_ONCE(vip_timer_skip_on_enqueue) ? VIP_TIMER_SKIP : ns_to_ktime(period);

	elapsed = now - last;
	return ns_to_ktime(elapsed >= period ? 0 : period - elapsed);
}

static struct vip_sched_entity *pick_pushable_vse_locked(struct vip_rq *vip_rq)
{
	struct vip_sched_entity *vse, *picked_vse = NULL;
	unsigned long long min_last_queued = ULLONG_MAX;

	plist_for_each_prio_entry(vse, &vip_rq->vip_tasks, node) {
		int prio = vse->node.prio;
		int i, nr_same_prio = vip_rq->num_vip_tasks[prio];
		struct vip_sched_entity *tmp_vse = vse;

		for (i = 0 ; i < nr_same_prio ; i++) {
			if (tmp_vse->last_queued && is_vse_pushable(tmp_vse)
				&& tmp_vse->last_queued < min_last_queued) {
				picked_vse = tmp_vse;
				min_last_queued = tmp_vse->last_queued;
				break;
			}
			tmp_vse = plist_next_entry(tmp_vse, node);
		}
	}
	return picked_vse;
}

/* Helper: prepare next timer, returns true if ready to start */
static bool __prepare_next_timer_locked(struct vip_rq *vip_rq, enum source source)
{
	struct vip_sched_entity *next_vse = NULL;
	ktime_t next_time = 0;
	enum prepare_vip_timer_result result;
	bool ret = false;

	if (!READ_ONCE(vip_timer)) {
		result = PREPARE_VIP_TIMER_OFF;
		goto done;
	}

	if (!vip_rq->sum_nr_vip_pushable) {
		result = PREPARE_VIP_TIMER_NO_PUSHABLE;
		goto done;
	}

	if (vip_rq->pushable_vse) {
		result = PREPARE_VIP_TIMER_ALREADY_SET;
		goto done;
	}

	next_vse = pick_pushable_vse_locked(vip_rq);
	if (!next_vse) {
		result = PREPARE_VIP_TIMER_NO_VSE;
		goto done;
	}

	next_time = compute_vip_expiry_locked(vip_rq, next_vse);
	if (next_time == VIP_TIMER_SKIP) {
		result = PREPARE_VIP_TIMER_SKIP;
		goto done;
	}

	vip_rq->pushable_vse = next_vse;
	vip_rq->vip_time = next_time;
	WRITE_ONCE(vip_rq->timer_source, source);

	result = PREPARE_VIP_TIMER_SUCCESS;
	ret = true;

done:
	trace_sched_vip_timer_prepare(
		vip_rq->cpu,
		next_vse ? task_of_vse(next_vse)->pid : -1,
		next_vse ? next_vse->node.prio : -1,
		next_time,
		READ_ONCE(vip_timer_period_by_prio),
		READ_ONCE(vip_timer_skip_on_enqueue),
		result,
		source
	);

	return ret;
}

static void vip_timer_start(struct vip_rq *vip_rq, enum source source)
{
	int src_cpu = vip_rq->cpu;
	int cur_cpu = smp_processor_id();

	if (!__prepare_next_timer_locked(vip_rq, source))
		return;

	if (src_cpu == cur_cpu)
		__vip_timer_restart(vip_rq, source);
	else
		smp_call_function_single_async(src_cpu, &vip_rq->vip_csd);
}

static void vip_try_to_restart_timer(struct vip_rq *vip_rq, struct vip_sched_entity *vse, enum source source)
{
	int ret;
	enum vip_timer_action action;
	bool is_timer_running;

	if (!READ_ONCE(vip_timer))
		return;

	if (vse != vip_rq->pushable_vse)
		return;

	ret = hrtimer_try_to_cancel(&vip_rq->vip_timer);

	/*
	 * Timer callback is running (-1): clear pushable_vse so callback
	 * will restart timer with new candidate when it finishes.
	 * Timer not active (0) or cancelled (1): clear and restart timer.
	 */
	is_timer_running = (ret == HRTIMER_CALLBACK_RUNNING);
	action = is_timer_running ? VIP_TIMER_STILL_RUNNING : VIP_TIMER_CANCEL;

	vip_rq->pushable_vse = NULL;
	trace_sched_vip_timer(vip_rq->cpu, vse ? task_of_vse(vse)->pid : -1,
			      0, action, source);

	if (!is_timer_running)
		vip_timer_start(vip_rq, source);
}

static void vip_info_enqueue(struct vip_rq *vip_rq, struct vip_sched_entity *vse, enum source source)
{
	if (!vse->last_queued) {
		vse->last_queued = vrq_clock(vip_rq);
		vse->runnable_avg = task_of_vse(vse)->se.avg.runnable_avg;
		vip_rq->sum_nr_vip_pushable += is_vse_pushable(vse);
		vip_rq->runnable_avg += vse->runnable_avg;
		vip_timer_start(vip_rq, source);
	}

	trace_sched_vip_info(task_of_vse(vse)->pid, vip_rq->cpu, vip_rq->sum_nr_vip_tasks, vip_rq->sum_nr_vip_pushable,
			vip_rq->runnable_avg, vse->runnable_avg, vse->last_queued, vse->vip_push_count, source);
}

static void vip_info_dequeue(struct vip_rq *vip_rq, struct vip_sched_entity *vse, enum source source)
{
	if (vse->last_queued) {
		vse->last_queued = 0;
		vip_rq->sum_nr_vip_pushable -= is_vse_pushable(vse);
		vip_rq->runnable_avg -= vse->runnable_avg;
		vip_try_to_restart_timer(vip_rq, vse, source);
	}

	if (!task_is_running(task_of_vse(vse)) || source == VIP_SWITCH_IN)
		vse->vip_push_count = 0;

	trace_sched_vip_info(task_of_vse(vse)->pid, vip_rq->cpu, vip_rq->sum_nr_vip_tasks, vip_rq->sum_nr_vip_pushable,
			vip_rq->runnable_avg, vse->runnable_avg, vse->last_queued, vse->vip_push_count, source);
}

void vip_runnable_info(struct rq *rq, struct task_struct *p)
{
	if (trace_sched_vip_runnable_enabled()) {
		struct vip_rq *vip_rq = &per_cpu(vrq, cpu_of(rq));
		struct vip_sched_entity *vse = task_vse(p);
		unsigned long long delta = 0;

		if (!READ_ONCE(vse->on_rq))
			return;

		if (!p->sched_info.last_queued)
			return;

		delta = vrq_clock(vip_rq) - p->sched_info.last_queued;
		vip_rq->run_delay += delta;

		trace_sched_vip_runnable(vip_rq->cpu, vip_rq->run_delay);
	}
}

int vip_in_gh;
void turn_on_vip_in_gh(void);
void turn_on_vip_in_gh(void)
{
	vip_in_gh = 1;
}
EXPORT_SYMBOL(turn_on_vip_in_gh);

void turn_off_vip_in_gh(void);
void turn_off_vip_in_gh(void)
{
	vip_in_gh = 0;
}
EXPORT_SYMBOL(turn_off_vip_in_gh);

static struct cpumask find_min_num_vip_cpus_slow(int pid, int prio, struct cpumask *allowed_cpu_mask_for_slow)
{
	unsigned int cpu, num_same_vip, num_higher_vip, min_num_same_vip = UINT_MAX, min_num_higher_vip = UINT_MAX;
	struct cpumask vip_candidate;

	for_each_cpu(cpu, allowed_cpu_mask_for_slow) {
		num_higher_vip = get_num_higher_prio_vip(cpu, prio);
		if (num_higher_vip > min_num_higher_vip)
			continue;

		if (num_higher_vip < min_num_higher_vip) {
			min_num_higher_vip = num_higher_vip;
			min_num_same_vip = UINT_MAX;
		}
		num_same_vip = num_vip_in_cpu(cpu, prio);

		if (num_same_vip <= min_num_same_vip) {
			if (num_same_vip < min_num_same_vip) {
				cpumask_clear(&vip_candidate);
				min_num_same_vip = num_same_vip;
			}
			/* only record min higher & min same */
			cpumask_set_cpu(cpu, &vip_candidate);
		}
	}

	trace_sched_find_min_num_vip_cpus_slow_cpus(pid, &vip_candidate, allowed_cpu_mask_for_slow);

	return vip_candidate;
}

/* utilize 4 bit to represent max num VIP in CPU is 16. */
#define MAX_NUM_VIP_IN_CPU_BIT 4
/* the objective is to find min num same prio VIP within min num higher prio VIP
 * e.g. CPU0 HP(higher prio): 1, SP(same prio): 0, CPU1 HP:0 SP:1
 * we should choice CPU1 since VIP can task turns with same prio.
 */
#define ret_first_vip(vip_rq) (plist_head_empty(&vip_rq->vip_tasks) ? NULL : \
	plist_first_entry(&vip_rq->vip_tasks, struct vip_sched_entity, node))

static inline bool need_update_allow_mask_slow(struct rq *rq)
{
	if (rq->rt.rt_nr_running >= 1 && !rt_rq_throttled(&(rq->rt)))
		return false;
	return true;
}

static inline bool need_update_allow_mask(int cpu, struct task_struct *p)
{
	if (!cpumask_test_cpu(cpu, p->cpus_ptr))
		return false;
	if (cpu_paused(cpu) || cpu_high_irqload(cpu))
		return false;
	return true;
}

static inline bool need_update_vip_mask(struct cpumask *vip_candidate, int *nr_vip_in_cpu_arr,
	int *min_nr_same_vip, int cpu, struct task_struct *p, int prio)
{
	struct vip_rq *vip_rq = &per_cpu(vrq, cpu);
	struct vip_sched_entity *first_vip = NULL;
	unsigned int nr_same_prio;

	first_vip = ret_first_vip(vip_rq);
	if (first_vip && first_vip->node.prio > prio)
		return false;

	/* the VIP selecting CPU is on this CPU */
	nr_same_prio = vip_rq->num_vip_tasks[prio];
	if (task_is_vip(p, NOT_VIP) && task_cpu(p) == cpu)
		nr_same_prio -= 1;
	nr_vip_in_cpu_arr[cpu] = nr_same_prio;
	if (nr_same_prio > *min_nr_same_vip)
		return false;

	if (nr_same_prio < *min_nr_same_vip) {
		cpumask_clear(vip_candidate);
		*min_nr_same_vip = nr_same_prio;
	}
	return true;
}

struct cpumask find_min_num_vip_cpus(struct perf_domain *pd, struct task_struct *p,
		int prio, struct cpumask *allowed_cpu_mask, int order_index, int end_index, int reverse) {
	unsigned int min_nr_same_vip = UINT_MAX;
	unsigned int nr_vip_in_cpu_arr[MAX_NR_CPUS] = {[0 ... MAX_NR_CPUS-1] = -1};
	struct cpumask vip_candidate, allowed_cpu_mask_for_slow;
	int cluster;
	bool failed = false;
	bool use_gh = vip_in_gh;
#if IS_ENABLED(CONFIG_MTK_PRIO_TASK_CONTROL)
	bool prio_gh = false;
#endif

	cpumask_clear(&vip_candidate);

	/* Remain this to prevent from crucial error. */
	if (!pd) {
		failed = true;
		goto backup;
	}

	cpumask_clear(&allowed_cpu_mask_for_slow);
	
#if IS_ENABLED(CONFIG_MTK_PRIO_TASK_CONTROL)
	if (prio_ctrl_is_high_prio_task(p)) {
		use_gh = true;
		prio_gh = true;
	}
#endif

	/* fast path: find min num SP(Same Prio) VIP within CPUs don't have higher prio */
	for (cluster = 0; cluster < num_sched_clusters; cluster++) {
		struct cpumask *clustered_cpus;
		unsigned int cpu;

		if (!use_gh)
			clustered_cpus = get_gear_cpumask(cluster);
		else
			clustered_cpus = &cpu_array[order_index][cluster][reverse];

		for_each_cpu_and(cpu, clustered_cpus, cpu_active_mask) {
			struct rq *rq = cpu_rq(cpu);

			if (!need_update_allow_mask(cpu, p))
				continue;
			cpumask_set_cpu(cpu, allowed_cpu_mask);

			if (!need_update_allow_mask_slow(rq))
				continue;
			cpumask_set_cpu(cpu, &allowed_cpu_mask_for_slow);

			if (!need_update_vip_mask(&vip_candidate, nr_vip_in_cpu_arr, &min_nr_same_vip, cpu, p, prio))
				continue;
			cpumask_set_cpu(cpu, &vip_candidate);
		}
		if (use_gh && (cluster >= end_index)) {
#if IS_ENABLED(CONFIG_MTK_PRIO_TASK_CONTROL)
			/*
			 * Preferred gear has no usable CPU: retain fallback
			 * behavior instead of creating a hard big-core pin.
			 */
			if (prio_gh && cpumask_empty(&vip_candidate))
				continue;
#endif
 			break;
		}
	}

	if (!cpumask_empty(&vip_candidate))
		goto out;

	/* slow path: only enter when all allowed CPUs have HP(Higher Prio) VIP.
	 * compare num HP VIP with each CPUs to find min num HP CPUs,
	 * and find min num SP(Same Prio) CPUs within min num HP CPUs.
	 */
	if (cpumask_weight(&allowed_cpu_mask_for_slow) != 0)
		vip_candidate = find_min_num_vip_cpus_slow(p->pid, prio, &allowed_cpu_mask_for_slow);

backup:
	if (!cpumask_weight(&vip_candidate)) {
		/* no cpu selected above, use available CPUs */
		cpumask_andnot(&vip_candidate, p->cpus_ptr, cpu_pause_mask);
		cpumask_and(&vip_candidate, &vip_candidate, cpu_active_mask);
		cpumask_copy(allowed_cpu_mask, &vip_candidate);
	}

out:
	if (trace_sched_find_min_num_vip_cpus_enabled()) {
		int cpu;
		u64 num_vip_in_cpu_bit = 0;

		for(cpu = 0; cpu < MAX_NR_CPUS; cpu++) {
			num_vip_in_cpu_bit <<= MAX_NUM_VIP_IN_CPU_BIT;
			if (nr_vip_in_cpu_arr[cpu] != -1)
				num_vip_in_cpu_bit |= (nr_vip_in_cpu_arr[cpu] << 1);
			else
				num_vip_in_cpu_bit |= 1;
		}
		trace_sched_find_min_num_vip_cpus(failed, p->pid, &vip_candidate, num_vip_in_cpu_bit);
	}
	return vip_candidate;
}

int find_vip_backup_cpu(struct task_struct *p, struct cpumask *allowed_cpu_mask, int prev_cpu, int target)
{
	unsigned long best_cap = 0;
	int cpu, best_cpu = -1;

	/* Search CPUs starting from the first bit of the mask until meet target.
	 * 0 1 2 3 4 5 6 7
	 * |-start |-target
	 * CPU4~7 have searched in mtk_select_idle_capacity, here we search CPUs0~3
	 */
	for_each_cpu(cpu, allowed_cpu_mask) {
		unsigned long cpu_cap = capacity_of(cpu);

		if (cpu == target)
			break;

		if (task_fits_capacity(p, cpu_cap, cpu, get_adaptive_margin(cpu)))
			return cpu;

		if (cpu_cap > best_cap) {
			best_cap = cpu_cap;
			best_cpu = cpu;
		}
	}

	if (best_cpu != -1)
		return best_cpu;

	/* all CPUs have no spare capacity, find cache benefit CPU */
	if (cpumask_test_cpu(target, allowed_cpu_mask))
		return target;
	else if (prev_cpu != target && cpumask_test_cpu(prev_cpu, allowed_cpu_mask))
		return prev_cpu;

	return cpumask_first(allowed_cpu_mask);
}

struct task_struct *next_vip_runnable_in_cpu(struct rq *rq, int type)
{
	struct vip_rq *vip_rq = &per_cpu(vrq, cpu_of(rq));
	struct vip_sched_entity *vse;
	struct task_struct *p, *curr = rq->curr;

	plist_for_each_prio_entry(vse, &vip_rq->vip_tasks, node) {
		int prio = vse->node.prio;
		int i, nr_same_prio = vip_rq->num_vip_tasks[prio];
		struct vip_sched_entity *tmp_vse = vse;

		if (prio != type)
			continue;

		for (i = 0 ; i < nr_same_prio ; i++) {
			p = task_of_vse(tmp_vse);
			/* we should pull runnable here, so don't pull curr*/
			if (rq->donor == p)
				continue;
			if (!curr || p->pid != curr->pid)
				return p;
			tmp_vse = plist_next_entry(tmp_vse, node);
		}
	}

	return NULL;
}

void set_vip_switch_push(void)
{
	vip_switch_push = true;
}
EXPORT_SYMBOL(set_vip_switch_push);

void unset_vip_switch_push(void)
{
	vip_switch_push = false;
}
EXPORT_SYMBOL(unset_vip_switch_push);

int find_imbalanced_vvip_gear(void)
{
	for (int gear = num_sched_clusters - 1; gear >= 0 ; gear--) {
		int num_vvip_in_gear = 0, num_cpu = 0;
		struct cpumask *clustered_cpus = get_gear_cpumask(gear);
		int cpu = -1;

		for_each_cpu_and(cpu, clustered_cpus, cpu_active_mask) {
			num_vvip_in_gear += num_vip_in_cpu(cpu, VVIP);
			num_cpu++;

			trace_sched_find_imbalanced_vvip_gear(cpu, num_vvip_in_gear);
		}

		/* Choice it since it's biggiest gaar without VVIP */
		if (!num_vvip_in_gear)
			return gear;

		/* Choice it since it's biggest imbalanced gear */
		if (num_vvip_in_gear % num_cpu != 0)
			return gear;
	}

	/* choice biggest gear when all gear balanced and have VVIP */
	return num_sched_clusters - 1;
}

bool prio_is_vip(int vip_prio, int type)
{
	if (type == VVIP)
		return (vip_prio == VVIP);

	return (vip_prio != NOT_VIP);
}
EXPORT_SYMBOL(prio_is_vip);

bool task_is_vvip_tagged(struct task_struct *p)
{
	struct vip_sched_entity *vse = task_vse(p);

	return !rt_task(p) && is_VVIP(vse);
}
EXPORT_SYMBOL(task_is_vvip_tagged);

bool task_is_vip(struct task_struct *p, int type)
{
	struct vip_sched_entity *vse = task_vse(p);

	if (rt_task(p))
		return false;

	if (type == VVIP)
		return (vse->node.prio == VVIP);

	if (type == MAX_PRIORITY_BASED_VIP)
		return ((vse->node.prio <= MAX_PRIORITY_BASED_VIP) && (vse->node.prio >= MIN_PRIORITY_BASED_VIP));

	return (vse->node.prio != NOT_VIP);
}
EXPORT_SYMBOL(task_is_vip);

static inline void __enqueue_vip_entity(struct vip_rq *vip_rq, struct vip_sched_entity *vse, bool at_front)
{
	vip_list_add(&vse->node, &vip_rq->vip_tasks, at_front);
	WRITE_ONCE(vse->on_rq, 1);
}

static void enqueue_vip_entity(struct vip_rq *vip_rq, struct vip_sched_entity *vse, bool is_curr, bool requeue)
{
	int prio = vse->node.prio;

	if (READ_ONCE(vse->on_rq))
		return;

	if (task_of_vse(vse)->se.sched_delayed)
		return;

	if (requeue) {
		__enqueue_vip_entity(vip_rq, vse, false);
		goto done;
	}
	else
		__enqueue_vip_entity(vip_rq, vse, is_curr);

	/* update the vip_rq info */
	vip_rq->num_vip_tasks[prio]++;
	vip_rq->sum_nr_vip_tasks++;

	/* Skip vse updates for current task during
	   enqueue/dequeue while current task is running,
	   vse info is already processed during context switches. */
	if (!is_curr)
		vip_info_enqueue(vip_rq, vse, VIP_ENQUEUE);
done:
	if (trace_sched_insert_vip_task_enabled()) {
		struct task_struct *p = task_of_vse(vse);
		struct list_head *node = &vse->node.node_list;
		pid_t prev_pid = list_is_first(node, &vip_rq->vip_tasks.node_list) ? 0 : task_of_node(node->prev)->pid;
		pid_t next_pid = list_is_last(node, &vip_rq->vip_tasks.node_list) ? 0 : task_of_node(node->next)->pid;
		bool is_first = !prev_pid;

		trace_sched_insert_vip_task(p, vip_rq->cpu, prio, is_curr, prev_pid, next_pid, requeue,
			is_first, vip_rq->sum_nr_vip_tasks);
	}
}

static inline void __dequeue_vip_entity(struct vip_rq *vip_rq, struct vip_sched_entity *vse)
{
	vip_list_del(&vse->node, &vip_rq->vip_tasks);
	WRITE_ONCE(vse->on_rq, 0);
}

static void dequeue_vip_entity(struct vip_rq *vip_rq, struct vip_sched_entity *vse, bool is_curr, bool requeue)
{
	struct list_head *node;
	pid_t prev_pid, next_pid;
	int prio = vse->node.prio;

	if (!READ_ONCE(vse->on_rq))
		return;

	/* record original prev and next before dequeuing */
	if (trace_sched_deactivate_vip_task_enabled()) {
		node = &vse->node.node_list;
		prev_pid = list_is_first(node, &vip_rq->vip_tasks.node_list) ? 0 : task_of_node(node->prev)->pid;
		next_pid = list_is_last(node, &vip_rq->vip_tasks.node_list) ? 0 : task_of_node(node->next)->pid;
	}

	__dequeue_vip_entity(vip_rq, vse);

	if (requeue)
		goto done;

	/* update the vip_rq info */
	vip_rq->num_vip_tasks[prio]--;
	vip_rq->sum_nr_vip_tasks--;

	/* update the vse info */
	vse->node.prio = NOT_VIP;
	vse->faster_compute_eng = false;

	/* Skip vse updates for current task during
	   enqueue/dequeue while current task is running,
	   vse info is already processed during context switches. */
	if (!is_curr)
		vip_info_dequeue(vip_rq, vse, VIP_DEQUEUE);
done:
	if (trace_sched_deactivate_vip_task_enabled())
		trace_sched_deactivate_vip_task(task_of_vse(vse)->pid, vip_rq->cpu, is_curr,
			prev_pid, next_pid, vip_rq->sum_nr_vip_tasks, requeue);
}

static bool __set_group_vip_prio_and_throttle(struct task_group *tg, unsigned int prio,
						       unsigned int throttle_time)
{
	struct vip_task_group *vtg;

	if (tg == &root_task_group)
		return false;

	vtg = &((struct mtk_tg *) tg->android_vendor_data1)->vtg;
	vtg->threshold = prio;
	if (throttle_time)
		vtg->throttle_time = throttle_time;
	return true;
}

static unsigned int __get_group_vip_prio(struct task_group *tg)
{
	struct vip_task_group *vtg;

	if (tg == &root_task_group)
		return 0;

	vtg = &((struct mtk_tg *) tg->android_vendor_data1)->vtg;
	return vtg->threshold;
}

int unset_group_vip_prio(unsigned int cpuctl_id)
{
	struct task_group *tg = search_tg_by_cpuctl_id(cpuctl_id);
	bool done = __set_group_vip_prio_and_throttle(tg, DEFAULT_VIP_PRIO_THRESHOLD, VIP_TIME_LIMIT_DEFAULT);

	return done;
}
EXPORT_SYMBOL(unset_group_vip_prio);

static int set_group_vip_prio_by_name(char *group_name, unsigned int prio)
{
	struct task_group *tg = search_tg_by_name(group_name);
	bool done = __set_group_vip_prio_and_throttle(tg, prio, 0);

	return done;
}

static int set_group_vip_prio_and_throttle_by_name(char *group_name, unsigned int prio,
						    unsigned int throttle_time_ms)
{
	struct task_group *tg = search_tg_by_name(group_name);
	bool done = __set_group_vip_prio_and_throttle(tg, prio,
				min(throttle_time_ms * NSEC_PER_MSEC, VIP_TIME_LIMIT_MAX));

	return done;
}

int set_group_vip_prio(unsigned int cpuctl_id, unsigned int prio)
{
	struct task_group *tg = search_tg_by_cpuctl_id(cpuctl_id);
	bool done = __set_group_vip_prio_and_throttle(tg, prio, 0);

	return done;
}
EXPORT_SYMBOL(set_group_vip_prio);

int set_group_vip_prio_and_throttle(unsigned int cpuctl_id, unsigned int prio,
				     unsigned int throttle_time_ms)
{
	struct task_group *tg = search_tg_by_cpuctl_id(cpuctl_id);
	bool done = __set_group_vip_prio_and_throttle(tg, prio,
				min(throttle_time_ms * NSEC_PER_MSEC, VIP_TIME_LIMIT_MAX));

	return done;
}
EXPORT_SYMBOL(set_group_vip_prio_and_throttle);

unsigned int get_group_vip_prio(unsigned int cpuctl_id)
{
	struct task_group *tg = search_tg_by_cpuctl_id(cpuctl_id);

	return __get_group_vip_prio(tg);
}
EXPORT_SYMBOL(get_group_vip_prio);

/* top-app interface */
void set_top_app_vip(unsigned int prio)
{
	set_group_vip_prio_by_name("top-app", prio);
}
EXPORT_SYMBOL(set_top_app_vip);

void set_top_app_vip_and_throttle(unsigned int prio, unsigned int throttle_time_ms)
{
	set_group_vip_prio_and_throttle_by_name("top-app", prio, throttle_time_ms);
}
EXPORT_SYMBOL(set_top_app_vip_and_throttle);

void unset_top_app_vip(void)
{
	set_group_vip_prio_by_name("top-app", DEFAULT_VIP_PRIO_THRESHOLD);
}
EXPORT_SYMBOL(unset_top_app_vip);
/* end of top-app interface */

/* foreground interface */
void set_foreground_vip(unsigned int prio)
{
	set_group_vip_prio_by_name("foreground", prio);
}
EXPORT_SYMBOL(set_foreground_vip);

void set_foreground_vip_and_throttle(unsigned int prio, unsigned int throttle_time_ms)
{
	set_group_vip_prio_and_throttle_by_name("foreground", prio, throttle_time_ms);
}
EXPORT_SYMBOL(set_foreground_vip_and_throttle);

void unset_foreground_vip(void)
{
	set_group_vip_prio_by_name("foreground", DEFAULT_VIP_PRIO_THRESHOLD);
}
EXPORT_SYMBOL(unset_foreground_vip);
/* end of foreground interface */

/* background interface */
void set_background_vip(unsigned int prio)
{
	set_group_vip_prio_by_name("background", prio);
}
EXPORT_SYMBOL(set_background_vip);

void set_background_vip_and_throttle(unsigned int prio, unsigned int throttle_time_ms)
{
	set_group_vip_prio_and_throttle_by_name("background", prio, throttle_time_ms);
}
EXPORT_SYMBOL(set_background_vip_and_throttle);

void unset_background_vip(void)
{
	set_group_vip_prio_by_name("background", DEFAULT_VIP_PRIO_THRESHOLD);
}
EXPORT_SYMBOL(unset_background_vip);
/* end of background interface */

static bool is_VIP_task_group(struct task_struct *p)
{
	return p->prio <= get_group_threshold(p);
}

/* ------------------ LS (Latency Sensitive) Task ------------------ */
void set_ls_task_vip(unsigned int prio)
{
	ls_vip_threshold = prio;
}
EXPORT_SYMBOL(set_ls_task_vip);

void unset_ls_task_vip(void)
{
	ls_vip_threshold = DEFAULT_VIP_PRIO_THRESHOLD;
}
EXPORT_SYMBOL(unset_ls_task_vip);

static bool is_VIP_latency_sensitive(struct task_struct *p)
{
	return is_task_latency_sensitive(p) && p->prio <= ls_vip_threshold;
}
/* ------------------ end of LS (Latency Sensitive) Task ------------------ */

/* ------------------ VVIP (Highest Priority) & Throttle ------------------ */
static bool __set_task_vvip_and_throttle(int pid, bool isvvip, unsigned int throttle_time_ms)
{
	struct task_struct *p;
	struct vip_sched_entity *vse;
	bool done = false;

	guard(rcu)();
	p = find_task_by_vpid(pid);
	if (!p)
		return done;
	get_task_struct(p);
	vse = task_vse(p);
	vse->vvip = isvvip;
	if (throttle_time_ms)
		vse->throttle_time = throttle_time_ms;
	done = true;
	put_task_struct(p);

	return done;
}

void set_task_vvip_and_throttle(int pid, unsigned int throttle_time_ms)
{
	bool done = __set_task_vvip_and_throttle(pid, true,  min(throttle_time_ms * NSEC_PER_MSEC, VIP_TIME_LIMIT_MAX));

	trace_sched_set_vip(pid, done, "vvip_throttle", VVIP, throttle_time_ms, 0);
}
EXPORT_SYMBOL(set_task_vvip_and_throttle);

void set_task_vvip(int pid)
{
	bool done = __set_task_vvip_and_throttle(pid, true,  0);

	trace_sched_set_vip(pid, done, "vvip", VVIP, 0, 0);
}
EXPORT_SYMBOL(set_task_vvip);

void unset_task_vvip(int pid)
{
	bool done = __set_task_vvip_and_throttle(pid, false, VIP_TIME_LIMIT_DEFAULT);

	trace_sched_unset_vip(pid, done, "VVIP", 0);
}
EXPORT_SYMBOL(unset_task_vvip);
/* ------------------ end of VVIP (Highest Priority) & Throttle  ------------------ */

/* ------------------ Priority based VIP & Throttle ------------------ */
static bool __set_task_priority_based_vip_and_throttle(int pid, int prio, unsigned int throttle_time_ms)
{
	struct task_struct *p;
	struct vip_sched_entity *vse;
	bool done = false;

	guard(rcu)();
	p = find_task_by_vpid(pid);
	if (!p)
		return done;
	get_task_struct(p);
	vse = task_vse(p);
	vse->priority_based_prio = prio;
	if (throttle_time_ms)
		vse->throttle_time = throttle_time_ms;
	done = true;
	put_task_struct(p);

	return done;
}

void set_task_priority_based_vip_and_throttle(int pid, int prio, unsigned int throttle_time_ms)
{
	bool done = __set_task_priority_based_vip_and_throttle(pid,
					clamp(prio, MIN_PRIORITY_BASED_VIP, MAX_PRIORITY_BASED_VIP),
					min(throttle_time_ms * NSEC_PER_MSEC, VIP_TIME_LIMIT_MAX));

	trace_sched_set_vip(pid, done, "priority_based_vip_throttle", prio, throttle_time_ms, 0);
}
EXPORT_SYMBOL(set_task_priority_based_vip_and_throttle);

void set_task_priority_based_vip(int pid, int prio)
{
	bool done = __set_task_priority_based_vip_and_throttle(pid, prio, 0);

	trace_sched_set_vip(pid, done, "priority_based_vip", prio, 0, 0);
}
EXPORT_SYMBOL(set_task_priority_based_vip);

void unset_task_priority_based_vip(int pid)
{
	bool done = __set_task_priority_based_vip_and_throttle(pid, NOT_VIP, VIP_TIME_LIMIT_DEFAULT);

	trace_sched_unset_vip(pid, done, "priority_based_vip", 0);
}
EXPORT_SYMBOL(unset_task_priority_based_vip);
/* ------------------ end of Priority based VIP & Throttle ------------------ */

/* TGID */
int show_tgid(int slot_id)
{
	return tgid_vip_arr[slot_id];
}
EXPORT_SYMBOL(show_tgid);

int set_tgid_vip(int tgid)
{
	int slot_id = -1;  /* -1 indicates no slot assigned */
	int set_state;

	scoped_guard(rcu) {
		if (find_task_by_vpid(tgid) == NULL) {
			set_state = TGID_NOT_FOUND;
			goto out;
		}
	}

	for (slot_id = 0; slot_id < NUM_MAXIMUM_TGID; slot_id++) {
		if (tgid_vip_arr[slot_id] == -1) {
			tgid_vip_arr[slot_id] = tgid;
			set_state = TGID_SET_SUCCESS;
			goto out;
		}
	}

	set_state = TGID_SLOT_EXCEED;

out:
	trace_sched_set_vip(tgid, set_state, "tgid", WORKER_VIP,
			VIP_TIME_LIMIT_DEFAULT / NSEC_PER_MSEC, slot_id);

	return set_state;
}
EXPORT_SYMBOL(set_tgid_vip);

int unset_tgid_vip(int tgid)
{
	int slot_id = -1;  /* -1 indicates slot not found */
	int unset_state;
	int i;

	for (i = 0; i < NUM_MAXIMUM_TGID; i++) {
		if (tgid_vip_arr[i] == tgid) {
			tgid_vip_arr[i] = -1;
			slot_id = i;
			unset_state = TGID_SET_SUCCESS;
			goto out;
		}
	}

	unset_state = TGID_SLOT_EXCEED;

out:
	trace_sched_unset_vip(tgid, unset_state, "tgid", slot_id);

	return unset_state;
}
EXPORT_SYMBOL(unset_tgid_vip);

static bool is_VIP_tgid(struct task_struct *p)
{
	int slot_id;

	for (slot_id = 0; slot_id < NUM_MAXIMUM_TGID; slot_id++) {
		if (p->tgid == tgid_vip_arr[slot_id])
			return true;
	}

	return false;
}

void turn_on_tgid_vip(void)
{
	tgid_vip_status = 1;
}
EXPORT_SYMBOL(turn_on_tgid_vip);

void turn_off_tgid_vip(void)
{
	tgid_vip_status = 0;
}
EXPORT_SYMBOL(turn_off_tgid_vip);

static int tgid_vip_on(void)
{
	return tgid_vip_status;
}
/* end of TGID */

/* ------------------ Basic VIP & Throttle ------------------ */
static bool __set_task_basic_vip_and_throttle(int pid, bool isvip, unsigned int throttle_time_ms)
{
	struct task_struct *p;
	struct vip_sched_entity *vse;
	int done = false;

	guard(rcu)();
	p = find_task_by_vpid(pid);
	if (!p)
		return done;
	get_task_struct(p);
	vse = task_vse(p);
	vse->basic_vip = isvip;
	if (throttle_time_ms)
		vse->throttle_time = throttle_time_ms;
	done = true;
	put_task_struct(p);

	return done;
}

void set_task_basic_vip_and_throttle(int pid, unsigned int throttle_time_ms)
{
	bool done = __set_task_basic_vip_and_throttle(pid, true,
					min(throttle_time_ms * NSEC_PER_MSEC, VIP_TIME_LIMIT_MAX));

	trace_sched_set_vip(pid, done, "basic_vip_and_throttle", WORKER_VIP, throttle_time_ms, 0);
}
EXPORT_SYMBOL(set_task_basic_vip_and_throttle);

void set_task_basic_vip(int pid)
{
	bool done = __set_task_basic_vip_and_throttle(pid, true, 0);

	trace_sched_set_vip(pid, done, "basic_vip", WORKER_VIP, 0, 0);
}
EXPORT_SYMBOL(set_task_basic_vip);

void unset_task_basic_vip(int pid)
{
	bool done = __set_task_basic_vip_and_throttle(pid, false, VIP_TIME_LIMIT_DEFAULT);

	trace_sched_unset_vip(pid, done, "basic_vip", 0);
}
EXPORT_SYMBOL(unset_task_basic_vip);
/* ------------------ end of Basic VIP & Throttle ------------------ */

int get_vip_task_prio(struct task_struct *p)
{
	int vip_prio = NOT_VIP;
	struct vip_sched_entity *vse = task_vse(p);

	if (rt_task(p))
		return NOT_VIP;

	/* prio = 4 */
	if (is_VVIP(vse)) {
		vip_prio = VVIP;
		goto out;
	}

	/* prio = 1~3*/
	if (is_priority_based_vip(vse)) {
		vip_prio = vse->priority_based_prio;
		goto out;
	}

	/* prio = 0 */
	vse->cg_vip = is_VIP_task_group(p);
	vse->tg_vip = tgid_vip_on() && is_VIP_tgid(p);
	vse->ls_vip = is_VIP_latency_sensitive(p);
	if (is_VIP_cg(vse) || is_VIP_ls(vse) || is_VIP_basic(vse) || is_VIP_tg(vse))
		vip_prio = WORKER_VIP;

out:
	trace_sched_get_vip_task_prio(p, vip_prio, is_task_latency_sensitive(p),
		ls_vip_threshold, get_group_threshold(p), is_VIP_basic(vse),
		tgid_vip_on(), is_VIP_tgid(p), vip_in_gh);
	return vip_prio;
}
EXPORT_SYMBOL(get_vip_task_prio);

void vip_enqueue_task(struct rq *rq, struct task_struct *p)
{
	struct vip_rq *vip_rq = &per_cpu(vrq, cpu_of(rq));
	struct vip_sched_entity *vse = task_vse(p);
	int prio = get_vip_task_prio(p);

	if (unlikely(!vip_enable))
		return;

	if (prio == NOT_VIP)
		return;

	/*
	 * This can happen during migration or enq/deq for prio/class change.
	 * it was once VIP but got demoted, it will not be VIP until
	 * it goes to sleep again.
	 */
	if (vse->total_exec > vip_task_limit(vse))
		return;

	vse->node.prio = prio;
	enqueue_vip_entity(vip_rq, vse, task_on_cpu(rq, p), false);

	/*
	 * We inserted the task at the appropriate position. Take the
	 * task runtime snapshot. From now onwards we use this point as a
	 * baseline to enforce the slice and demotion.
	 */
	if (!vse->total_exec) /* queue after sleep */
		vse->sum_exec_snapshot = p->se.sum_exec_runtime;
}

/*
 * VIP task runtime update happens here. Three possibilities:
 *
 * de-activated: The VIP consumed its runtime. Non VIP can preempt.
 * slice expired: VIP slice is expired and other VIP can preempt.
 * slice not expired: This VIP task can continue to run.
 */
static void account_vip_runtime(struct rq *rq, struct task_struct *curr)
{
	struct vip_rq *vip_rq = &per_cpu(vrq, cpu_of(rq));
	struct vip_sched_entity *vse = task_vse(curr);
	s64 delta;
	unsigned int limit;

	lockdep_assert_held(&rq->__lock);

	/*
	 * RQ clock update happens in tick path in the scheduler.
	 * Since we drop the lock in the scheduler before calling
	 * into vendor hook, it is possible that update flags are
	 * reset by another rq lock and unlock. Do the update here
	 * if required.
	 */
	if (!(rq->clock_update_flags & RQCF_UPDATED))
		update_rq_clock(rq);

	/* sum_exec_snapshot can be ahead. See below increment */
	delta = curr->se.sum_exec_runtime - vse->sum_exec_snapshot;
	if (delta < 0)
		delta = 0;
	else
		delta += rq_clock_task(rq) - curr->se.exec_start;
	/* slice is not expired */
	if (delta < VIP_TIME_SLICE)
		return;

	/*
	 * slice is expired, check if we have to dequeue the
	 * VIP entity, otherwise requeue the entity in the list so
	 * that other VIP tasks gets a chance.
	 */
	vse->sum_exec_snapshot += delta;
	vse->total_exec += delta;

	limit = vip_task_limit(vse);
	if (vse->total_exec > limit) {
		dequeue_vip_entity(vip_rq, vse, true, false);
		trace_sched_vip_throttled(curr->pid, cpu_of(rq), vse->node.prio,
			limit / NSEC_PER_MSEC, vse->total_exec / NSEC_PER_MSEC);
		return;
	}

	/* only this vip entity in rq, skip re-queue section */
	if (vip_rq->sum_nr_vip_tasks == 1)
		return;

	/* slice expired. re-queue the task */
	dequeue_vip_entity(vip_rq, vse, true, true);
	enqueue_vip_entity(vip_rq, vse, true, true);
}

static void vip_check_preempt_wakeup(void *unused, struct rq *rq, struct task_struct *p,
				bool *preempt, bool *nopreempt, int wake_flags,
				struct sched_entity *se, struct sched_entity *pse)
{
	struct vip_rq *vip_rq = &per_cpu(vrq, cpu_of(rq));
	struct vip_sched_entity *vse_p = task_vse(p);
	struct vip_sched_entity *vse_c = task_vse(rq->curr);
	bool resched = false;

	if(is_sched_camera_preempt()) {
		*nopreempt = true;
		return;
	}

	if (unlikely(!vip_enable))
		return;

	/*
	 * current is not VIP, so preemption decision
	 * is simple.
	 */
	if (!READ_ONCE(vse_c->on_rq)) {
		*preempt = READ_ONCE(vse_p->on_rq);
		return; /* CFS decides preemption */
	}

	/*
	 * current is VIP. update its runtime before deciding the
	 * preemption.
	 */
	account_vip_runtime(rq, rq->curr);
	resched = !list_is_first(&vse_c->node.node_list, &vip_rq->vip_tasks.node_list);
	/*
	 * current is no longer eligible to run. It must have been
	 * picked (because of VIP) ahead of other tasks in the CFS
	 * tree, so drive preemption to pick up the next task from
	 * the tree, which also includes picking up the first in
	 * the VIP queue.
	 */
	if (resched)
		*preempt = true;
	else
	/* current is the first in the queue, so no preemption */
		*nopreempt = true;
}

static void vip_cfs_tick(struct rq *rq)
{
	struct vip_rq *vip_rq = &per_cpu(vrq, cpu_of(rq));
	struct vip_sched_entity *vse = task_vse(rq->curr);

	if (unlikely(!vip_enable))
		return;

	irq_log_store();

	guard(eas_rq_lock)(rq);

	irq_log_store();

	if (!READ_ONCE(vse->on_rq))
		goto out;

	account_vip_runtime(rq, rq->curr);

	irq_log_store();

	/*
	 * If the current fair task is not VIP means, we have to re-schedule to
	 * see if we can run any other task including VIP tasks.
	 */
	if (!list_is_first(&vse->node.node_list, &vip_rq->vip_tasks.node_list) && rq->cfs.h_nr_queued > 1)
		resched_curr(rq);

	irq_log_store();

out:

	irq_log_store();
}

static void vip_lb_tick(struct rq *rq)
{
	vip_cfs_tick(rq);
}

static void vip_scheduler_tick(void *unused, struct rq *rq)
{
	if (unlikely(!vip_enable))
		return;

	if (!fair_task(rq->curr))
		return;

	irq_log_store();

	vip_lb_tick(rq);

	irq_log_store();
}

void vip_replace_next_task_fair(void *unused, struct rq *rq, struct task_struct **p,
				struct task_struct *prev);
void vip_replace_next_task_fair(void *unused, struct rq *rq, struct task_struct **p,
				struct task_struct *prev)
{
	struct vip_rq *vip_rq = &per_cpu(vrq, cpu_of(rq));
	struct vip_sched_entity *vse;
	struct task_struct *vip_p;

	if (unlikely(!vip_enable))
		return;

	/* We don't have VIP tasks queued */
	if (!vip_rq->sum_nr_vip_tasks)
		/* we should pull VIPs from other CPU */
		return;

	/* Return the first task from VIP queue */
	vse = plist_first_entry(&vip_rq->vip_tasks, struct vip_sched_entity, node);
	vip_p = task_of_vse(vse);

#ifdef CONFIG_SCHED_CLASS_EXT
	if (vip_p->scx.flags & SCX_TASK_QUEUED)
		return;
#endif

	if (task_cpu(vip_p) != cpu_of(rq)) {
		pr_info("pick task not in rq, vip=%d in cpu=%d but picked at cpu=%d\n",
			vip_p->pid, task_cpu(vip_p), cpu_of(rq));
		return;
	}

	*p = vip_p;
}

__no_kcsan
void vip_dequeue_task(struct rq *rq, struct task_struct *p)
{
	struct vip_rq *vip_rq = &per_cpu(vrq, cpu_of(rq));
	struct vip_sched_entity *vse = task_vse(p);

	if (unlikely(!vip_enable))
		return;

	dequeue_vip_entity(vip_rq, vse, task_on_cpu(rq, p), false);

	/*
	 * Reset the exec time during sleep so that it starts
	 * from scratch upon next wakeup. total_exec should
	 * be preserved when task is enq/deq while it is on
	 * runqueue.
	 */
	if (READ_ONCE(p->__state) != TASK_RUNNING)
		vse->total_exec = 0;
}

static void init_vip_sched_entity(struct task_struct *p)
{
	struct vip_sched_entity *vse = &((struct mtk_task *)android_task_vendor_data(p))->vip_task;

	plist_node_init(&vse->node, NOT_VIP);
	vse->sum_exec_snapshot         = 0;
	vse->total_exec                = 0;
	vse->basic_vip                 = false;
	vse->cg_vip                    = false;
	vse->tg_vip                    = false;
	vse->ls_vip                    = false;
	vse->vvip                      = false;
	vse->faster_compute_eng        = false;
	WRITE_ONCE(vse->on_rq, 0);
	vse->priority_based_prio       = NOT_VIP;
	vse->throttle_time             = VIP_TIME_LIMIT_DEFAULT;
	vse->vip_push_count            = 0;
	vse->last_queued               = 0;
	vse->runnable_avg              = 0;
}

static void init_task_pushable_node(struct task_struct *p)
{
	INIT_LIST_HEAD((&((struct mtk_task *)android_task_vendor_data(p))->pushable_node));
}

static void init_task_gear_hints(struct task_struct *p)
{
	struct task_gear_hints *ghts = &((struct mtk_task *)android_task_vendor_data(p))->gear_hints;

	ghts->gear_start = GEAR_HINT_UNSET;
	ghts->num_gear   = GEAR_HINT_UNSET;
	ghts->reverse    = 0;
}

static void init_dpt_v2_task_struct(struct task_struct *p)
{
	struct dpt_task_struct *dts = &((struct mtk_task *)android_task_vendor_data(p))->dpt_task;

	dts->util_cpu_sum	= 0;
	dts->util_coef2_sum	= 0;
	dts->util_cpu_avg	= 0;
	dts->util_coef2_avg	= 0;
	dts->util_cpu_est	= 0;
	dts->util_coef2_est	= 0;
	/* Can't sleep when spin_lock as atomic context, using GFP_ATOMIC to allocate. */
	dts->perf_scaling_factor       = kzalloc(sizeof(*dts->perf_scaling_factor), GFP_ATOMIC);
	dts->inv_perf_scaling_factor   = kzalloc(sizeof(*dts->inv_perf_scaling_factor), GFP_ATOMIC);

	dts->without_DPT_ctrl = 0;
}

static void vip_new_tasks(void *unused, struct task_struct *new)
{
	init_vip_sched_entity(new);
	init_task_gear_hints(new);
	init_task_pushable_node(new);

	/* init_dpt_v2_task_struct(new); */
	init_uest_task_struct(new);
}

static void __init_vip_group(struct cgroup_subsys_state *css)
{
	struct task_group *tg = container_of(css, struct task_group, css);
	struct vip_task_group *vtg = &((struct mtk_tg *) tg->android_vendor_data1)->vtg;

	vtg->threshold = DEFAULT_VIP_PRIO_THRESHOLD;
	vtg->throttle_time = VIP_TIME_LIMIT_DEFAULT;
}

static void vip_cpu_cgroup_online(void *unused, struct cgroup_subsys_state *css)
{
	__init_vip_group(css);
	_init_tg_mask(css);
}

static void init_vip_group(void)
{
	struct cgroup_subsys_state *css = &root_task_group.css;
	struct cgroup_subsys_state *top_css = css;

	guard(rcu)();
	__init_vip_group(&root_task_group.css);
	css_for_each_child(css, top_css)
		__init_vip_group(css);
}

DEFINE_PER_CPU(struct task_struct *, runnable_vip);
static void vip_push_runnable(struct rq *src_rq)
{
	int this_cpu = cpu_of(src_rq);
	int new_cpu = -1;
	struct task_struct *task_to_pushed = per_cpu(runnable_vip, src_rq->cpu);
	struct vip_sched_entity *vse;
	struct rq *dst_rq;

	if (in_interrupt())
		goto put_task;

	if (cpumask_weight(task_to_pushed->cpus_ptr) <= 1)
		goto put_task;

	vse = task_vse(task_to_pushed);

	if (is_sched_camera_select_fair())
		new_cpu = camera_select_rq_fair(task_to_pushed, this_cpu);
	else {
		vse->faster_compute_eng = true;
		mtk_find_energy_efficient_cpu(NULL, task_to_pushed, this_cpu, 0, &new_cpu, -1);
	}

	if (new_cpu < 0)
		goto put_task;

	if (new_cpu == this_cpu)
		goto put_task;

	dst_rq = cpu_rq(new_cpu);
	eas_double_lock_balance(src_rq, dst_rq);

	if (in_interrupt())
		goto unlock;

	if ((task_rq(task_to_pushed) != src_rq) ||
		(cpu_rq(task_cpu(task_to_pushed))->curr->pid == task_to_pushed->pid) ||
		(!task_on_rq_queued(task_to_pushed)))
		goto unlock;

	/* de-queue from curr rq */
	update_rq_clock(src_rq);

	if (!cpu_online(new_cpu) || cpu_paused(new_cpu))
		goto unlock;

	deactivate_task(src_rq, task_to_pushed, DEQUEUE_NOCLOCK);
	set_task_cpu(task_to_pushed, new_cpu);

	/* en-queue to dst rq */
	update_rq_clock(dst_rq);
	lockdep_assert_rq_held(dst_rq);
	activate_task(dst_rq, task_to_pushed, ENQUEUE_NOCLOCK);
	wakeup_preempt(dst_rq, task_to_pushed, 0);

	trace_sched_force_migrate(task_to_pushed, new_cpu, MIGR_SWITCH_PUSH_VIP);

unlock:
	eas_double_unlock_balance(src_rq, dst_rq);
put_task:
	put_task_struct(task_to_pushed);
}

static inline struct task_struct *find_max_last_queued_task(struct vip_rq *vip_rq)
{
	struct task_struct *p, *max_task = NULL;
	struct vip_sched_entity *vse;
	unsigned long long max_last_queued = 0;

	/* Check if there are VIP tasks */
	if (!vip_rq->sum_nr_vip_tasks)
		return NULL;

	plist_for_each_entry(vse, &vip_rq->vip_tasks, node) {
		p = task_of_vse(vse);

		/* Pick max last queued time of task */
		if (p->sched_info.last_queued > max_last_queued) {
			max_task = p;
			max_last_queued = p->sched_info.last_queued;
		}
	}

	return max_task;
}

static inline enum vip_timer_reason should_push_vip_task(struct rq *rq, struct task_struct *p)
{
	if (!p || task_current(rq, p) || task_current_donor(rq, p))
		return VIP_TIMER_TASK_NULL_OR_CURRENT;
	if (p->nr_cpus_allowed == 1 || p->se.sched_delayed)
		return VIP_TIMER_TASK_AFFINITY_OR_DELAYED;
	if (task_rq(p) != rq || !task_on_rq_queued(p))
		return VIP_TIMER_TASK_NOT_QUEUED;
	return VIP_TIMER_SUCCESS;
}

DEFINE_PER_CPU(struct balance_callback, vip_push_head);
void vip_sched_switch(struct task_struct *prev, struct task_struct *next, struct rq *rq)
{
	struct vip_rq *vip_rq = &per_cpu(vrq, cpu_of(rq));
	struct vip_sched_entity *vse_prev = task_vse(prev);
	struct vip_sched_entity *vse_next = task_vse(next);
	bool is_prev_vip, is_next_vip;

	if (unlikely(!vip_enable))
		return;

	if (in_interrupt())
		return;

	if (unlikely(prev == next))
		return;

	is_prev_vip = READ_ONCE(vse_prev->on_rq);
	is_next_vip = READ_ONCE(vse_next->on_rq);

	if (is_prev_vip)
		vip_info_enqueue(vip_rq, vse_prev, VIP_SWITCH_OUT);
	if (is_next_vip)
		vip_info_dequeue(vip_rq, vse_next, VIP_SWITCH_IN);

	vip_runnable_info(rq, next);

	if (vip_switch_push && !is_next_vip) {
		struct task_struct *p = find_max_last_queued_task(vip_rq);

		if (should_push_vip_task(rq, p) != VIP_TIMER_SUCCESS)
			return;

		/* VIP task is runnable, push it. */
		get_task_struct(p);
		per_cpu(runnable_vip, rq->cpu) = p;
		queue_balance_callback(rq, &per_cpu(vip_push_head, rq->cpu), vip_push_runnable);
	} else {
		if (!is_prev_vip)
			return;

		if (!task_is_running(prev))
			return;

		if (next->prio == 0)
			return;

		/* VIP task is runnable, push it. */
		get_task_struct(prev);
		per_cpu(runnable_vip, rq->cpu) = prev;
		queue_balance_callback(rq, &per_cpu(vip_push_head, rq->cpu), vip_push_runnable);
	}
}

/* Hook from `trace_android_vh_free_task` */
static void free_task_hook(void *unused, struct task_struct *tsk)
{
	struct dpt_task_struct *dts = &((struct mtk_task *)android_task_vendor_data(tsk))->dpt_task;

	kfree(dts->perf_scaling_factor);
	kfree(dts->inv_perf_scaling_factor);
}

static void register_vip_hooks(void)
{
	int ret = 0;

	ret = register_trace_android_rvh_cpu_cgroup_online(vip_cpu_cgroup_online,
		NULL);
	if (ret)
		pr_info("register cpu_cgroup_online hooks failed, returned %d\n", ret);

	ret = register_trace_android_rvh_check_preempt_wakeup_fair(vip_check_preempt_wakeup, NULL);
	if (ret)
		pr_info("register check_preempt_wakeup_fair hooks failed, returned %d\n", ret);

	ret = register_trace_android_vh_scheduler_tick(vip_scheduler_tick, NULL);
	if (ret)
		pr_info("register scheduler_tick failed\n");

	ret = register_trace_android_rvh_replace_next_task_fair(vip_replace_next_task_fair, NULL);
	if (ret)
		pr_info("register replace_next_task_fair hooks failed, returned %d\n", ret);

	ret = register_trace_android_vh_free_task(free_task_hook, NULL);
	if (ret)
		pr_info("register free_task_hook failed, returned %d\n", ret);
}

bool try_to_pull_VVIP(int this_cpu)
{
	struct rq *src_rq, *this_rq;
	struct rq_flags src_rf;
	struct task_struct *p;
	int cpu, vip_prio;

	/* Only pull VIP tasks during VIP timer events */
	if (!is_vvip_idle_pull())
		return false;

	if (!cpumask_test_cpu(this_cpu, &bcpus))
		return false;

	this_rq = cpu_rq(this_cpu);

	for (int cluster_idx = 0; cluster_idx < num_sched_clusters; cluster_idx++) {
		for_each_cpu_and(cpu, get_gear_cpumask(cluster_idx), cpu_active_mask) {

			if (cpu_paused(cpu))
				continue;

			if (cpu == this_cpu)
				continue;

			src_rq = cpu_rq(cpu);

			if (num_vip_in_cpu(cpu, VVIP) < 1)
				continue;

			else if (num_vip_in_cpu(cpu, VVIP) == 1) {
				/* the only one VVIP in cpu is running */
				if (src_rq->curr) {
					vip_prio = get_vip_task_prio(src_rq->curr);
					if (prio_is_vip(vip_prio, VVIP))
						continue;
				}
			}

			/* There are runnables in cpu */
			eas_rq_lock_irqsave(src_rq, &src_rf);
			if (src_rq->curr)
				update_rq_clock(src_rq);
			p = next_vip_runnable_in_cpu(src_rq, VVIP);
			if (p && cpumask_test_cpu(this_cpu, p->cpus_ptr)) {
				deactivate_task(src_rq, p, DEQUEUE_NOCLOCK);
				set_task_cpu(p, this_cpu);
				eas_rq_unlock_irqrestore(src_rq, &src_rf);

				attach_one_task(this_rq, p);
				trace_sched_force_migrate(p, this_cpu, MIGR_IDLE_PULL_VVIP_RUNNABLE);

				return true;
			}
			eas_rq_unlock_irqrestore(src_rq, &src_rf);
		}
	}
	return false;
}

bool try_to_pull_VIP(int dst_cpu)
{
	int src_cpu, cluster;
	struct cpumask *cluster_mask;
	struct rq *rq;
	struct vip_rq *vip_rq;
	struct vip_sched_entity *vse;
	struct task_struct *p = NULL;
	enum vip_timer_reason reason;

	/* Only pull VIP tasks during VIP timer events */
	if (!is_vip_timer() || !is_vip_timer_idle_pull())
		return false;

	/* Iterate through all CPU clusters to find a VIP task to pull */
	for (cluster = 0; cluster < num_sched_clusters; cluster++) {
		cluster_mask = get_gear_cpumask(cluster);

		/* Check each CPU in the current cluster */
		for_each_cpu_and(src_cpu, cluster_mask, cpu_active_mask) {
			if (cpu_paused(src_cpu)) {
				reason = VIP_TIMER_CPU_PAUSED;
				goto next_cpu;
			}
			if (src_cpu == dst_cpu) {
				reason = VIP_TIMER_CPU_SAME;
				goto next_cpu;
			}

			rq = cpu_rq(src_cpu);
			if (rq->curr == rq->idle) {
				reason = VIP_TIMER_CPU_IDLE;
				goto next_cpu;
			}

			/*
			 * Use explicit scope block with guard() to allow goto statements.
			 * The guard will automatically unlock when exiting the scope block,
			 * either normally or via goto.
			 */
			{
				guard(eas_rq_lock)(rq);

				vip_rq = &per_cpu(vrq, src_cpu);
				vse = vip_rq->pushable_vse;

				if (!vse) {
					reason = VIP_TIMER_NO_VSE;
					goto next_cpu;
				}

				p = task_of_vse(vse);

				reason = should_push_vip_task(rq, p);
				if (reason != VIP_TIMER_SUCCESS)
					goto next_cpu;

				if (!cpumask_test_cpu(dst_cpu, p->cpus_ptr)) {
					reason = VIP_TIMER_AFFINITY_MISMATCH;
					goto next_cpu;
				}

				/* Found a suitable VIP task - deactivate it from source CPU */
				update_rq_clock(rq);
				deactivate_task(rq, p, DEQUEUE_NOCLOCK);
				set_task_cpu(p, dst_cpu);
			}

			/*
			 * Enqueue to destination rq.
			 * We only reach here if deactivate_task succeeded above.
			 */
			{
				rq = cpu_rq(dst_cpu);
				guard(eas_rq_lock)(rq);

				update_rq_clock(rq);
				activate_task(rq, p, ENQUEUE_NOCLOCK);
				wakeup_preempt(rq, p, 0);
			}
			trace_sched_force_migrate(p, dst_cpu, MIGR_IDLE_PULL_VIP_RUNNABLE);

			return true;
next_cpu:
			trace_sched_vip_pull_reject(p ? p->pid : -1, dst_cpu, src_cpu, cluster, reason);
		}
	}

	/* No suitable VIP task found to pull */
	return false;
}

static int vip_pick_idle_cpu(struct task_struct *p, int src_cpu)
{
	int cpu, cluster;
	int dst_cpu = -1;
	int order_index = 0, end_index = 0, reverse = 0;
	struct cpumask *cluster_mask;
	unsigned long min_runnable_avg = ULONG_MAX;
	bool use_gh = vip_in_gh;
#if IS_ENABLED(CONFIG_MTK_PRIO_TASK_CONTROL)
	bool prio_gh = false;

	if (prio_ctrl_is_high_prio_task(p)) {
		use_gh = true;
		prio_gh = true;
	}
#endif

	if (use_gh)
		mtk_get_gear_indicies(p, &order_index, &end_index, &reverse, true);
	else
		order_index = topology_cluster_id(src_cpu);

	for (cluster = 0; cluster < num_sched_clusters; cluster++) {
		cluster_mask = &cpu_array[order_index][cluster][reverse];
		for_each_cpu_and(cpu, cluster_mask, cpu_active_mask) {
			if (!cpumask_test_cpu(cpu, p->cpus_ptr))
				continue;
			if (cpu_paused(cpu))
				continue;
			if (cpu == src_cpu)
				continue;
			if (mtk_available_idle_cpu(cpu)) {
				dst_cpu = cpu;

				trace_sched_vip_timer_select_detail(p->pid, src_cpu, cpu, 1, 0);
				goto done;
			} else {
				unsigned long runnable_avg = cpu_rq(cpu)->avg_rt.runnable_avg +
								per_cpu(vrq, cpu).runnable_avg;

				if (runnable_avg < min_runnable_avg) {
					min_runnable_avg = runnable_avg;
					dst_cpu = cpu;
				}

				trace_sched_vip_timer_select_detail(p->pid, src_cpu, cpu, 0, runnable_avg);
			}
		}
		if (use_gh && (cluster >= end_index)) {
#if IS_ENABLED(CONFIG_MTK_PRIO_TASK_CONTROL)
			if (prio_gh && dst_cpu < 0)
				continue;
#endif
			break;
		}
	}

done:
	return dst_cpu;
}

static enum hrtimer_restart vip_timer_handler(struct hrtimer *timer)
{
	struct vip_rq *vip_rq = container_of(timer, struct vip_rq, vip_timer);
	int dst_cpu = -1, src_cpu = vip_rq->cpu;
	struct rq *rq = cpu_rq(src_cpu);
	struct vip_sched_entity *vse;
	struct task_struct *p = NULL;
	enum vip_timer_reason reason = VIP_TIMER_SUCCESS;
	int pid = 0;
	bool need_put_task = false;
	bool restart_timer = false;

	/* Lock and validate pushable_vse in protected context */
	{
		guard(eas_rq_lock)(rq);

		vse = vip_rq->pushable_vse;

		if (!vse) {
			reason = VIP_TIMER_NO_VSE;
			goto done;
		}

		/* Get task reference before any operations to ensure it stays valid */
		p = task_of_vse(vse);
		get_task_struct(p);
		need_put_task = true;

		pid = p->pid;

		/* Check global switch with memory barrier */
		if (unlikely(!READ_ONCE(vip_timer))) {
			reason = VIP_TIMER_OFF;
			vip_rq->pushable_vse = NULL;
			goto done;
		}

		/* Validate task is still pushable */
		reason = should_push_vip_task(rq, p);
		if (reason != VIP_TIMER_SUCCESS) {
			vip_rq->pushable_vse = NULL;
			goto done;
		}

		/* Select destination CPU */
		dst_cpu = vip_pick_idle_cpu(p, src_cpu);
		if (dst_cpu < 0) {
			reason = VIP_TIMER_NO_DST_CPU;
			vip_rq->pushable_vse = NULL;
			goto done;
		}

		/* Success path - access vse safely now that we hold task reference */
		trace_sched_vip_timer_select(p->pid, src_cpu, dst_cpu,
					     vse->vip_push_count, vse->last_queued);

		/* Dequeue from source rq */
		update_rq_clock(rq);
		deactivate_task(rq, p, DEQUEUE_NOCLOCK);
		set_task_cpu(p, dst_cpu);
		vse->vip_push_count++;

		/*
		 * Try to prepare next timer while still holding src_cpu lock.
		 * Note: pushable_vse already cleared by vip_try_to_restart_timer
		 * during deactivate_task hook (callback running case).
		 */
		restart_timer = __prepare_next_timer_locked(vip_rq, VIP_TIMER_CALLBACK);
	}

	/*
	 * Enqueue to destination rq.
	 * We only reach here if deactivate_task succeeded above,
	 * so reason must be VIP_TIMER_SUCCESS.
	 */
	{
		rq = cpu_rq(dst_cpu);
		guard(eas_rq_lock)(rq);

		update_rq_clock(rq);
		activate_task(rq, p, ENQUEUE_NOCLOCK);
		wakeup_preempt(rq, p, 0);
	}
	trace_sched_force_migrate(p, dst_cpu, MIGR_VIP_TIMER);

done:
	if (need_put_task)
		put_task_struct(p);

	trace_sched_vip_timer_trigger(src_cpu, pid, dst_cpu, reason);

	if (restart_timer && likely(vip_rq->pushable_vse)) {
		if (trace_sched_vip_timer_enabled()) {
			struct vip_sched_entity *next_vse = vip_rq->pushable_vse;
			int next_pid = next_vse ? task_of_vse(next_vse)->pid : -1;

			trace_sched_vip_timer(src_cpu, next_pid, vip_rq->vip_time,
								VIP_TIMER_START, VIP_TIMER_CALLBACK);
		}
		hrtimer_forward_now(&vip_rq->vip_timer, vip_rq->vip_time);
		return HRTIMER_RESTART;
	}

	return HRTIMER_NORESTART;
}

static void init_vip_timer(struct vip_rq *vip_rq)
{
	struct hrtimer *timer = &vip_rq->vip_timer;

	INIT_CSD(&vip_rq->vip_csd, __vip_timer_start, vip_rq);
	set_vip_period(vip_rq, VIP_TIMER);
	hrtimer_setup(timer, &vip_timer_handler, CLOCK_MONOTONIC, HRTIMER_MODE_REL_PINNED);
}

static void init_vip_rq(int cpu)
{
	struct vip_rq *vip_rq = &per_cpu(vrq, cpu);
	int vip_prio;

	plist_head_init(&vip_rq->vip_tasks);
	vip_rq->sum_nr_vip_tasks      = 0;
	vip_rq->sum_nr_vip_pushable   = 0;
	vip_rq->cpu                   = cpu;
	vip_rq->vip_time              = 0;
	vip_rq->pushable_vse          = NULL;
	vip_rq->runnable_avg          = 0;
	vip_rq->timer_source          = VIP_ENQUEUE;  /* default source */

	/* new idle balance*/
	INIT_LIST_HEAD(&vip_rq->pushable_list);

	/* camera new idle balance*/
	vip_rq->migration_cost        = 0;

	for (vip_prio = 0; vip_prio < NUM_VIP_PRIO; vip_prio++)
		vip_rq->num_vip_tasks[vip_prio] = 0;

	init_vip_timer(vip_rq);

	/*
	 * init vip related value to idle thread.
	 * some times we'll reference VIP variables from idle process,
	 * so initial it's value to prevent KE.
	 */
	init_vip_sched_entity(cpu_rq(cpu)->idle);
	init_task_pushable_node(cpu_rq(cpu)->idle);
	init_dpt_v2_task_struct(cpu_rq(cpu)->idle);
}

void vip_init(void)
{
	struct task_struct *g, *p;
	int cpu, slot_id, ret;

	ret = register_trace_android_rvh_wake_up_new_task(vip_new_tasks, NULL);
	if (ret)
		pr_info("register android_rvh_wake_up_new_task failed, returned %d\n", ret);

	/* init vip related value to group*/
	init_vip_group();

	/* init vip related value to exist tasks */
	read_lock(&tasklist_lock);
	for_each_process_thread(g, p) {
		init_vip_sched_entity(p);
		init_task_gear_hints(p);
		init_task_pushable_node(p);
		init_dpt_v2_task_struct(p);
		init_uest_task_struct(p);
	}
	read_unlock(&tasklist_lock);

	/* init vip related value to each rq */
	for_each_possible_cpu(cpu)
		init_vip_rq(cpu);

	tgid_vip_status = 0;
	tgid_vip_arr = kcalloc(NUM_MAXIMUM_TGID, sizeof(int),  GFP_KERNEL);
	for (slot_id = 0; slot_id < NUM_MAXIMUM_TGID; slot_id++)
		tgid_vip_arr[slot_id] = -1;

	/* init vip related value to newly forked tasks */
	register_vip_hooks();
	vip_enable = sched_vip_enable_get();
}

void set_vip_timer_policy(unsigned int val)
{
	if (val < BIT(VIP_TIMER_POLICY_NUM)) {
		set_vip_timer_idle_pull(val & BIT(VIP_TIMER_IDLE_PULL));
		set_vip_timer_skip_on_enqueue(val & BIT(VIP_TIMER_SKIP_ON_ENQUEUE));
		set_vip_timer_period_by_prio(val & BIT(VIP_TIMER_PERIOD_BY_PRIO));
	}
}
