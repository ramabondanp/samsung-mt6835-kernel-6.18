/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef C2PS_COMMON_INCLUDE_C2PS_COMMON_KERNEL_VERSION_H_
#define C2PS_COMMON_INCLUDE_C2PS_COMMON_KERNEL_VERSION_H_

#include <linux/sched.h>
#include <linux/mutex.h>
#include <linux/jiffies.h>
#include <linux/kthread.h>
#include <linux/unistd.h>
#include <linux/module.h>
#include <linux/cpufreq.h>
#include <linux/topology.h>
#include <linux/time.h>
#include <linux/hashtable.h>
#include <uapi/linux/sched/types.h>
#include <linux/version.h>
#include <linux/pm_qos.h>
#include "sched/sched.h"

#if KERNEL_VERSION(6, 12, 0) <= LINUX_VERSION_CODE
#include "sched_knob_ctrl.h"
#include "pf_ctrl.h"
#endif

#if KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE
#include "mtk_scenario_policy/include/camera_policy.h"
#include "sched_knob_user.h"
#endif

/*****************************************************************************/
bool c2ps_flt_ctrl_force_get_wrapper(void);
void c2ps_flt_ctrl_force_set_wrapper(int set);
u32 c2ps_group_get_mode_wrapper(void);
void c2ps_group_set_mode_wrapper(u32 mode);
int c2ps_ignore_idle_ctrl_get_wrapper(void);
void c2ps_ignore_idle_ctrl_set_wrapper(bool val);
void c2ps_set_turn_point_freq_wrapper(int cpu, unsigned long freq);
void c2ps_set_util_margin_high_wrapper(int key, int value);
void c2ps_set_util_margin_low_wrapper(int key, int value);
void c2ps_unset_util_margin_high_wrapper(int key);
void c2ps_unset_util_margin_low_wrapper(int key);
int c2ps_uclamp_preprocess_wrapper(int ori_uclamp, int um);
bool c2ps_is_task_vip_wrapper(int pid);
void c2ps_set_vip_task_wrapper(int pid, int vip_prior, unsigned int vip_throttle_time);
void c2ps_unset_vip_task_wrapper(int pid);
void c2ps_set_pf_policy_wrapper(bool enable);
void c2ps_del_timer_sync_wrapper(struct timer_list *timer);
void c2ps_del_timer_wrapper(struct timer_list *timer);
int c2ps_get_nr_running_wrapper(struct rq *rq);

void c2ps_set_sched_camera_new_idle_wrapper(bool val);
bool c2ps_is_sched_camera_new_idle_wrapper(void);
void c2ps_set_sched_camera_select_fair_wrapper(bool val);
bool c2ps_is_sched_camera_select_fair_wrapper(void);
void c2ps_set_sched_camera_select_rt_wrapper(bool val);
bool c2ps_is_sched_camera_select_rt_wrapper(void);
void c2ps_set_sched_camera_preempt_wrapper(bool val);
bool c2ps_is_sched_camera_preempt_wrapper(void);
void c2ps_set_sugov_up_rate_limit_us_wrapper(int gear_idx, unsigned int up_rate_limit_us);
unsigned int c2ps_get_sugov_up_rate_limit_us_wrapper(int gear_idx);
void c2ps_set_sugov_down_rate_limit_us_wrapper(int gear_idx, unsigned int down_rate_limit_us);
unsigned int c2ps_get_sugov_down_rate_limit_us_wrapper(int gear_idx);
struct rq *c2ps_task_rq_lock_wrapper(struct task_struct *p, struct rq_flags *rf);

/*****************************************************************************/
#if IS_ENABLED(CONFIG_MTK_SCHED_GROUP_AWARE) && IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
extern bool flt_ctrl_force_get(void);
extern void flt_ctrl_force_set(int set);
extern u32 group_get_mode(void);
extern void group_set_mode(u32 mode);
#endif  // IS_ENABLED(CONFIG_MTK_SCHED_GROUP_AWARE) && IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)

/*****************************************************************************/
#if KERNEL_VERSION(6, 6, 0) <= LINUX_VERSION_CODE
extern void set_task_vvip_and_throttle(int pid, unsigned int throttle_time);
extern void set_task_priority_based_vip_and_throttle(
	int pid, int prio, unsigned int throttle_time);
extern void set_task_basic_vip_and_throttle(
	int pid, unsigned int throttle_time);
extern int get_vip_task_prio(struct task_struct *p);
extern bool prio_is_vip(int vip_prio, int type);
extern void unset_task_priority_based_vip(int pid);
extern void unset_task_vvip(int pid);
#endif  // KERNEL_VERSION(6, 6, 0) <= LINUX_VERSION_CODE

/*****************************************************************************/
#if KERNEL_VERSION(6, 6, 0) <= LINUX_VERSION_CODE && KERNEL_VERSION(6, 12, 0) > LINUX_VERSION_CODE
extern bool get_ignore_idle_ctrl(void);
extern void set_ignore_idle_ctrl(bool val);
extern int set_turn_point_freq(int cpu, unsigned long freq);
extern int set_target_margin_low(int cpu, int margin);
extern int set_target_margin(int cpu, int margin);
#endif  // KERNEL_VERSION(6, 6, 0) <= LINUX_VERSION_CODE < KERNEL_VERSION(6, 12, 0)

/*****************************************************************************/
#if KERNEL_VERSION(6, 12, 0) <= LINUX_VERSION_CODE
extern int unset_target_margin(int gearid);
extern int unset_target_margin_low(int gearid);
extern int mtk_set_pf_ctrl_enable(bool enable, unsigned int user);
extern int sugov_ignore_idle_cpu_util_enable_get(void);
#endif  // KERNEL_VERSION(6, 12, 0) <= LINUX_VERSION_CODE

/*****************************************************************************/
#if KERNEL_VERSION(6, 15, 0) <= LINUX_VERSION_CODE
#endif  // KERNEL_VERSION(6, 15, 0) <= LINUX_VERSION_CODE

/*****************************************************************************/
#if KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE
extern void sugov_ignore_idle_cpu_util_enable_set(int value, int input);
extern void set_sched_camera_new_idle(bool val);
extern bool is_sched_camera_new_idle(void);
extern void set_sched_camera_select_fair(bool val);
extern bool is_sched_camera_select_fair(void);
extern void set_sched_camera_select_rt(bool val);
extern bool is_sched_camera_select_rt(void);
extern void set_sched_camera_preempt(bool val);
extern bool is_sched_camera_preempt(void);
extern void set_sugov_up_rate_limit_us(int gear_idx, unsigned int up_rate_limit_us);
extern unsigned int get_sugov_up_rate_limit_us(int gear_idx);
extern void set_sugov_down_rate_limit_us(int gear_idx, unsigned int down_rate_limit_us);
extern unsigned int get_sugov_down_rate_limit_us(int gear_idx);
#endif  // KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE

/*****************************************************************************/
#if (KERNEL_VERSION(7, 0, 0) <= LINUX_VERSION_CODE)
extern struct rq *_task_rq_lock(struct task_struct *p, struct rq_flags *rf);
#else
extern struct rq *task_rq_lock(struct task_struct *p, struct rq_flags *rf);
#endif  /* KERNEL_VERSION(7, 0, 0) <= LINUX_VERSION_CODE */

#endif  // C2PS_COMMON_INCLUDE_C2PS_COMMON_KERNEL_VERSION_H_
