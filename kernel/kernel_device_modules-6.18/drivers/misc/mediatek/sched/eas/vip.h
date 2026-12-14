/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2023 MediaTek Inc.
 */

#ifndef _VIP_H
#define _VIP_H

#include "../common.h"
extern bool vip_enable;

#define VIP_PUSH_COUNT              3
#define VIP_TIMER                   (500 * NSEC_PER_USEC)
#define VIP_TIME_SLICE              (3 * NSEC_PER_MSEC)
#define VIP_TIME_LIMIT_DEFAULT      (4 * VIP_TIME_SLICE)
#define VIP_TIME_LIMIT_MAX          (125 * VIP_TIME_LIMIT_DEFAULT)
#define VIP_TIMER_SKIP              (-1)
#define HRTIMER_CALLBACK_RUNNING    (-1)
#define TGID_SLOT_EXCEED            -2
#define TGID_NOT_FOUND              -1
#define TGID_SET_SUCCESS            0
#define NUM_MAXIMUM_TGID            12
#define NOT_VIP                     -1
#define DEFAULT_VIP_PRIO_THRESHOLD  99
#define on_rq(lh) (!list_empty(lh))
#define task_of_mts(mts)                                    \
({                                                        \
	void *__mts = (void *)(mts);                       \
	(__mts == android_task_vendor_data(&init_task)) ?  \
	&init_task : ((struct task_struct *)__mts - 1);    \
})

/**
 * plist_for_each_prio_entry	-	iterate over plist by priority
 * @pos:	the type * to use as a loop cursor.
 * @head:	the head for your plist.
 * @mem:	the name of the plist_node within the struct.
 */
#define plist_for_each_prio_entry(pos, head, mem)                            \
	for (pos = plist_head_empty(head) ? NULL :                               \
		plist_first_entry(head, typeof(*pos), mem);                          \
		pos;                                                                 \
		pos = list_entry_is_head(list_next_entry(pos, mem.prio_list),        \
								(head)->node_list.next - 1,                  \
								mem.prio_list) ? NULL :                      \
								list_next_entry(pos, mem.prio_list))         \

/**
 * plist_next_entry - get the next entry in list
 * @pos:	the type * to cursor
 */
#define plist_next_entry(pos, mem) \
	list_next_entry(pos, mem.node_list)

enum vip_type {
	WORKER_VIP,
	MIN_PRIORITY_BASED_VIP,
	RESERVED_PB_VIP,
	MAX_PRIORITY_BASED_VIP,
	VVIP,
	NUM_VIP_PRIO
};

enum vip_group {
	VIP_GROUP_TOPAPP,
	VIP_GROUP_FOREGROUND,
	VIP_GROUP_BACKGROUND,
	VIP_GROUP_NUM
};

enum vip_timer_policy_bit {
	VIP_TIMER_IDLE_PULL,
	VIP_TIMER_SKIP_ON_ENQUEUE,
	VIP_TIMER_PERIOD_BY_PRIO,
	VIP_TIMER_POLICY_NUM
};

enum vip_timer_reason {
	VIP_TIMER_SUCCESS,
	VIP_TIMER_NO_VSE,
	VIP_TIMER_OFF,
	VIP_TIMER_NOT_PUSHABLE,
	VIP_TIMER_NO_DST_CPU,
	VIP_TIMER_TASK_NULL_OR_CURRENT,
	VIP_TIMER_TASK_AFFINITY_OR_DELAYED,
	VIP_TIMER_TASK_NOT_QUEUED,
	VIP_TIMER_CPU_PAUSED,
	VIP_TIMER_CPU_IDLE,
	VIP_TIMER_CPU_SAME,
	VIP_TIMER_AFFINITY_MISMATCH,
	MAX_VIP_TIMER_REASON
};

static const char *vip_timer_reason_str[MAX_VIP_TIMER_REASON] = {
	[VIP_TIMER_SUCCESS]                     = "SUCCESS",
	[VIP_TIMER_NO_VSE]                      = "NO_VSE",
	[VIP_TIMER_OFF]                         = "TIMER_OFF",
	[VIP_TIMER_NOT_PUSHABLE]                = "NOT_PUSHABLE",
	[VIP_TIMER_NO_DST_CPU]                  = "NO_DST_CPU",
	[VIP_TIMER_TASK_NULL_OR_CURRENT]        = "TASK_NULL_OR_CURRENT",
	[VIP_TIMER_TASK_AFFINITY_OR_DELAYED]    = "TASK_AFFINITY_OR_DELAYED",
	[VIP_TIMER_TASK_NOT_QUEUED]             = "TASK_NOT_QUEUED",
	[VIP_TIMER_CPU_PAUSED]                  = "CPU_PAUSED",
	[VIP_TIMER_CPU_IDLE]                    = "CPU_IDLE",
	[VIP_TIMER_CPU_SAME]                    = "CPU_SAME",
	[VIP_TIMER_AFFINITY_MISMATCH]           = "AFFINITY_MISMATCH",
};

enum prepare_vip_timer_result {
	PREPARE_VIP_TIMER_SUCCESS,
	PREPARE_VIP_TIMER_OFF,
	PREPARE_VIP_TIMER_NO_PUSHABLE,
	PREPARE_VIP_TIMER_ALREADY_SET,
	PREPARE_VIP_TIMER_NO_VSE,
	PREPARE_VIP_TIMER_SKIP,
	MAX_PREPARE_VIP_TIMER_RESULT
};

static const char *prepare_vip_timer_result_str[MAX_PREPARE_VIP_TIMER_RESULT] = {
	[PREPARE_VIP_TIMER_SUCCESS]       = "PREPARE_VIP_TIMER_SUCCESS",
	[PREPARE_VIP_TIMER_OFF]           = "PREPARE_VIP_TIMER_OFF",
	[PREPARE_VIP_TIMER_NO_PUSHABLE]   = "PREPARE_VIP_TIMER_NO_PUSHABLE",
	[PREPARE_VIP_TIMER_ALREADY_SET]   = "PREPARE_VIP_TIMER_ALREADY_SET",
	[PREPARE_VIP_TIMER_NO_VSE]        = "PREPARE_VIP_TIMER_NO_VSE",
	[PREPARE_VIP_TIMER_SKIP]          = "PREPARE_VIP_TIMER_SKIP",
};

struct vip_rq {
	struct plist_head          vip_tasks;
	int                        num_vip_tasks[NUM_VIP_PRIO];
	int                        sum_nr_vip_tasks;
	int                        sum_nr_vip_pushable;
	int                        cpu;
	ktime_t                    vip_time;
	struct hrtimer             vip_timer;
	unsigned long long         vip_period;
	call_single_data_t         vip_csd;
	struct vip_sched_entity   *pushable_vse;
	unsigned long              runnable_avg;
	enum source                timer_source;  /* source for timer start trace */

	/* vip rq runnable time */
	unsigned long              run_delay;

	/* new idle balance*/
	struct list_head           pushable_list;

	/* camera new idle balance*/
	unsigned long              enq_util;
	u64                        migration_cost;
};

DECLARE_PER_CPU(struct vip_rq, vrq);
DECLARE_KNOB(vip_timer);
DECLARE_KNOB(vip_timer_idle_pull);
DECLARE_KNOB(vip_timer_skip_on_enqueue);
DECLARE_KNOB(vip_timer_period_by_prio);
DECLARE_KNOB(vvip_idle_pull);

/* ------------------ VVIP (Highest Priority) Interfaces ------------------ */

/**
 * @brief Sets the specified PID task to VVIP state.
 * @note This function does not change the task's throttle_time. If a custom
 *       value was previously set to replace the default, it remains unchanged.
 * @param pid Process identifier.
 */
extern void set_task_vvip(int pid);

/**
 * @brief Sets the specified PID task to VVIP state with a resource throttle.
 * @param pid Process identifier.
 * @param throttle_time_ms Throttling time (ms) to limit the task's resource usage.
 */
extern void set_task_vvip_and_throttle(int pid, unsigned int throttle_time_ms);

/**
 * @brief Unsets the VVIP state for the specified PID task.
 * @note This function resets throttle_time to VIP_TIME_LIMIT_DEFAULT.
 * @param pid Process identifier.
 */
extern void unset_task_vvip(int pid);

/* ------------------ Priority-based VIP Interfaces ------------------ */

/**
 * @brief Sets a task to VIP state based on the specified priority.
 * @note This function does not change the task's throttle_time. If a custom
 *       value was previously set to replace the default, it remains unchanged.
 * @param pid Process identifier.
 * @param prio Priority level value.
 */
extern void set_task_priority_based_vip(int pid, int prio);

/**
 * @brief Sets a task to VIP state with priority and a resource throttle.
 * @param pid Process identifier.
 * @param prio Priority level value.
 * @param throttle_time_ms Throttling time.
 */
extern void set_task_priority_based_vip_and_throttle(int pid, int prio, unsigned int throttle_time_ms);

/**
 * @brief Unsets the priority-based VIP state for the specified PID task.
 * @note This function resets throttle_time to VIP_TIME_LIMIT_DEFAULT.
 * @param pid Process identifier.
 */
extern void unset_task_priority_based_vip(int pid);

/* ------------------ Basic VIP Interfaces ------------------ */

/**
 * @brief Sets the specified PID task to basic VIP state.
 * @note This function does not change the task's throttle_time. If a custom
 *       value was previously set to replace the default, it remains unchanged.
 * @param pid Process identifier.
 */
extern void set_task_basic_vip(int pid);

/**
 * @brief Sets the specified PID task to basic VIP state with a resource throttle.
 * @param pid Process identifier.
 * @param throttle_time_ms Throttling time.
 */
extern void set_task_basic_vip_and_throttle(int pid, unsigned int throttle_time_ms);

/**
 * @brief Unsets the basic VIP state for the specified PID task.
 * @note This function resets throttle_time to VIP_TIME_LIMIT_DEFAULT.
 * @param pid Process identifier.
 */
extern void unset_task_basic_vip(int pid);

/* ------------------ TGID (Thread Group ID) Interfaces ------------------ */

/**
 * @brief Sets an entire TGID (Thread Group/Process) to VIP state.
 * @param tgid Thread Group identifier (typically the main process PID).
 * @return int Execution result (e.g., 0 for success, negative for error).
 */
extern int set_tgid_vip(int tgid);

/**
 * @brief Unsets the VIP state for an entire TGID.
 * @param tgid Thread Group identifier.
 * @return int Execution result.
 */
extern int unset_tgid_vip(int tgid);

/**
 * @brief Enables the TGID VIP feature globally.
 */
extern void turn_on_tgid_vip(void);

/**
 * @brief Disables the TGID VIP feature globally.
 */
extern void turn_off_tgid_vip(void);

/**
 * @brief Displays the TGID information stored in a specific slot.
 * @param slot_id Storage slot index.
 * @return int The TGID value in the specified slot.
 */
extern int show_tgid(int slot_id);

/* ------------------ LS (Latency Sensitive) Task Interfaces ------------------ */

/**
 * @brief Sets the priority for Latency Sensitive (LS) tasks.
 * @param prio Priority level.
 */
extern void set_ls_task_vip(unsigned int prio);

/**
 * @brief Unsets the VIP state for Latency Sensitive tasks.
 */
extern void unset_ls_task_vip(void);

extern void set_vip_switch_push(void);
extern void unset_vip_switch_push(void);
extern int set_group_vip_prio(unsigned int cpuctl_id, unsigned int prio);
extern int set_group_vip_prio_and_throttle(unsigned int cpuctl_id, unsigned int prio,
					    unsigned int throttle_time_ms);
extern int unset_group_vip_prio(unsigned int cpuctl_id);
extern unsigned int get_group_vip_prio(unsigned int cpuctl_id);
extern void set_top_app_vip(unsigned int prio);
extern void set_top_app_vip_and_throttle(unsigned int prio, unsigned int throttle_time_ms);
extern void set_foreground_vip(unsigned int prio);
extern void set_foreground_vip_and_throttle(unsigned int prio, unsigned int throttle_time_ms);
extern void set_background_vip(unsigned int prio);
extern void set_background_vip_and_throttle(unsigned int prio, unsigned int throttle_time_ms);
extern bool sched_vip_enable_get(void);
extern int get_vip_task_prio(struct task_struct *p);
extern bool task_is_vvip_tagged(struct task_struct *p);
extern bool task_is_vip(struct task_struct *p, int type);
extern bool prio_is_vip(int vip_prio, int type);
extern unsigned int sum_num_vip_in_cpu(int cpu);
extern inline unsigned int num_vip_in_cpu(int cpu, int vip_prio);
extern inline bool is_task_latency_sensitive(struct task_struct *p);
extern int find_imbalanced_vvip_gear(void);
extern struct task_struct *next_vip_runnable_in_cpu(struct rq *rq, int type);
extern struct cpumask find_min_num_vip_cpus(struct perf_domain *pd, struct task_struct *p,
		int vip_prio, struct cpumask *allowed_cpu_mask, int order_index, int end_index, int reverse);
extern int find_vip_backup_cpu(struct task_struct *p, struct cpumask *allowed_cpu_mask, int prev_cpu, int target);
extern unsigned int get_adaptive_margin(unsigned int cpu);
extern void vip_sched_switch(struct task_struct *prev, struct task_struct *next, struct rq *rq);
extern inline unsigned int get_num_higher_prio_vip(int cpu, int vip_prio);
extern void vip_enqueue_task(struct rq *rq, struct task_struct *p);
extern void vip_dequeue_task(struct rq *rq, struct task_struct *p);
extern void vip_init(void);

extern void _init_tg_mask(struct cgroup_subsys_state *css);
extern struct cpumask *get_gear_cpumask(unsigned int gear);
extern int vip_in_gh;
extern unsigned int sum_num_vip_in_cpu(int cpu);
extern inline unsigned int vip_task_limit(struct vip_sched_entity *vse);
void vip_runnable_info(struct rq *rq, struct task_struct *p);
bool try_to_pull_VVIP(int this_cpu);
bool try_to_pull_VIP(int dst_cpu);
void set_vip_timer_policy(unsigned int val);

#endif /* _VIP_H */
