/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2025 MediaTek Inc.
 */
#ifndef _VIP_ENGINE_H_
#define _VIP_ENGINE_H_

#include <uapi/linux/sched/types.h>
#include <linux/atomic.h>

#define TOUCH_DOWN 1
#define TOUCH_SUSTAIN_MS 2000
#define INVALID_TGID -1
#define INVALID_VAL -1
#define INVALID_LOADING -1
#define MAX_NR_THREAD 200
#define MAX_RT_PRIO 100
#define MAX_NORMAL_PRIO 140
#define MIN_CPUS 4
#define LOOM_NO_AFFINITY -1
#define LOOM_NO_TASK -1

DECLARE_PER_CPU(unsigned long, max_freq_scale);
DECLARE_PER_CPU(unsigned long, min_freq_scale);

enum vipe_caller_type {
	VIPE_DEBUG_NODE,
	VIPE_GAME,
	VIPE_UX,
	VIPE_VIDEO,
	VIPE_AUDIO,
	VIPE_MAX_TYPE
};

enum vipe_ctrl_mode {
	VIPE_MODE_OFF = 0,
	VIPE_MODE_ON,
	VIPE_MODE_SPECIAL,
	VIPE_MODE_MAX,
};

extern const char * const caller_id_desc[VIPE_MAX_TYPE];

/**
 * struct vip_pid_prio_owner - Owner node for (pid, prio) VIP control using bitmask and hash table
 * @pid: Process ID
 * @prio: VIP priority
 * @max_throttle_time: Computed maximum throttle time across all current owners
 * @owner_throttle: Per-owner throttle request indexed by module_id (up to VIPE_MAX_TYPE).
 *                  Allows each owner to raise or lower their own throttle independently.
 *                  max_throttle_time is recomputed from this array on every set operation.
 * @owner_mask: Bitmask of module_id owners (bit position corresponds to module_id, up to MAX_TYPE)
 *              Each bit represents one module's ownership. Use atomic operations for thread safety.
 * @hnode: Hash node for hash table management (by (pid, prio))
 *
 * This structure is managed by a kernel hash table (see owner_ht in vip_engine.c).
 * - O(1) average lookup/insert/delete by (pid, prio)
 * - No global list traversal, only hash bucket traversal on collision
 * - Thread safety: All bitmask operations are atomic and protected by spinlock.
 */
struct vip_pid_prio_owner {
	pid_t pid;
	int prio;
	unsigned int max_throttle_time;
	unsigned int owner_throttle[VIPE_MAX_TYPE];  /* per-owner throttle, indexed by module_id */
	unsigned long owner_mask;  /* Bitmask for module ownership, use bitops for thread safety */
	struct hlist_node hnode;
};

/*
 * hook function pointer macro Unified declaration
 * Usage: VIP_ENGINE_HOOK_DECL(int, foo, (int a, int b));
 * Note: The 'args' parameter must be enclosed in parentheses.
 */
#define VIP_ENGINE_HOOK_DECL(type, name, args) \
	extern type (*name) args

VIP_ENGINE_HOOK_DECL(int, wi_add_tgid_hook, (int pid));
VIP_ENGINE_HOOK_DECL(int, wi_del_tgid_hook, (int pid));
VIP_ENGINE_HOOK_DECL(int, disable_tt_vip_hook, (u64));
VIP_ENGINE_HOOK_DECL(void, turn_on_tgd_hook, (void));
VIP_ENGINE_HOOK_DECL(void, turn_off_tgd_hook, (void));
VIP_ENGINE_HOOK_DECL(int, set_tgd_hook, (int tgd));
VIP_ENGINE_HOOK_DECL(int, unset_tgd_hook, (int tgd));
VIP_ENGINE_HOOK_DECL(void, set_td_hook, (int td));
VIP_ENGINE_HOOK_DECL(void, unset_td_hook, (int td));
VIP_ENGINE_HOOK_DECL(void, set_tdtgd_hook, (int tgd));
VIP_ENGINE_HOOK_DECL(void, unset_tdtgd_hook, (int tgd));
VIP_ENGINE_HOOK_DECL(int, tt_vip_algo_hook, (int ct_vip_qualified,
					 int launch_vip_qualified, int ssid_tgid,
					 int sui_tgid, int f_tgid, bool touching));
VIP_ENGINE_HOOK_DECL(int, is_target_found_hook, (const char *, int));

extern inline bool launch_turbo_enable(void);
extern void unset_task_priority_based_vip(int pid);
extern int get_cpu_gear_uclamp_max_capacity(unsigned int cpu, int ret_type);

#if IS_ENABLED(CONFIG_MTK_TASK_TURBO)
extern int *tt_vip_enable_p;
extern int (*task_turbo_launch_turbo_cb)(void);
#endif

/* Prototypes added to satisfy Wmissing-prototypes for exported APIs */
unsigned long get_tgid_util(int tgid);
bool is_util_overhigh(unsigned long util);
void exp_trace_turbo_vip(const char *desc, int pid);
int set_task_priority(struct task_struct *task, int prio);
int enforce_ct_to_vip(int val, int caller_id);
void set_vip_ctrl_node(int pid, int vip_prio, unsigned int throttle_time, int module_id);
void unset_vip_ctrl_node(int pid, int vip_prio, int module_id);
int set_vctd_func(int pid, int vip_prio, unsigned int throttle_time, int module_id);
int unset_vctd_func(int pid, int vip_prio, int module_id);
#endif /* _VIP_ENGINE_H_ */
