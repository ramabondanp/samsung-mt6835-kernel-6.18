// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include "c2ps_common.h"
#include "c2ps_common_kernel_version.h"


/* MTK EAS flt */
inline bool c2ps_flt_ctrl_force_get_wrapper(void)
{
#if IS_ENABLED(CONFIG_MTK_SCHED_GROUP_AWARE) && IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
	return flt_ctrl_force_get();
#else
	return false;
#endif
}

inline void c2ps_flt_ctrl_force_set_wrapper(int set __maybe_unused)
{
#if IS_ENABLED(CONFIG_MTK_SCHED_GROUP_AWARE) && IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
	flt_ctrl_force_set(set);
#endif
}

inline u32 c2ps_group_get_mode_wrapper(void)
{
#if IS_ENABLED(CONFIG_MTK_SCHED_GROUP_AWARE) && IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
	return group_get_mode();
#else
	return 0;
#endif
}

inline void c2ps_group_set_mode_wrapper(u32 mode __maybe_unused)
{
#if IS_ENABLED(CONFIG_MTK_SCHED_GROUP_AWARE) && IS_ENABLED(CONFIG_MTK_SCHED_FAST_LOAD_TRACKING)
	group_set_mode(mode);
#endif
}

/* ignore idle ctrl*/
inline int c2ps_ignore_idle_ctrl_get_wrapper(void)
{
#if KERNEL_VERSION(6, 6, 0) <= LINUX_VERSION_CODE && KERNEL_VERSION(6, 12, 0) > LINUX_VERSION_CODE
	return get_ignore_idle_ctrl();
#elif KERNEL_VERSION(6, 12, 0) <= LINUX_VERSION_CODE
	return sugov_ignore_idle_cpu_util_enable_get();
#endif
	return 0;
}

inline void c2ps_ignore_idle_ctrl_set_wrapper(bool val)
{
#if KERNEL_VERSION(6, 6, 0) <= LINUX_VERSION_CODE && KERNEL_VERSION(6, 18, 0) > LINUX_VERSION_CODE
	set_ignore_idle_ctrl(val);
#elif KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE
	sugov_ignore_idle_cpu_util_enable_set(val, INPUT_FROM_USER_WITH_KNOB);
#endif
}

/* set turn point freq */
inline void c2ps_set_turn_point_freq_wrapper(int cpu, unsigned long freq)
{
#if KERNEL_VERSION(6, 6, 0) <= LINUX_VERSION_CODE && KERNEL_VERSION(6, 18, 0) > LINUX_VERSION_CODE
	set_turn_point_freq(cpu, freq);
#elif KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE
	cpu_util_margin_turn_point_freq_set_with_id(cpu, freq, CAMERA);
#endif
}

/* set util margin high */
inline void c2ps_set_util_margin_high_wrapper(int key, int value)
{
#if KERNEL_VERSION(6, 6, 0) <= LINUX_VERSION_CODE && KERNEL_VERSION(6, 18, 0) > LINUX_VERSION_CODE
	set_target_margin(key, value);
#elif KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE
	cpu_util_margin_high_set_with_id(key, value, CAMERA);
#endif
}

/* set util margin low */
inline void c2ps_set_util_margin_low_wrapper(int key, int value)
{
#if KERNEL_VERSION(6, 6, 0) <= LINUX_VERSION_CODE && KERNEL_VERSION(6, 18, 0) > LINUX_VERSION_CODE
	set_target_margin_low(key, value);
#elif KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE
	cpu_util_margin_low_set_with_id(key, value, CAMERA);
#endif
}

/* unset util margin high */
inline void c2ps_unset_util_margin_high_wrapper(int key)
{
#if KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE
	cpu_util_margin_high_unset_with_id(key, CAMERA);
#else
	unset_target_margin(key);
#endif
}

/* unset util margin low */
inline void c2ps_unset_util_margin_low_wrapper(int key)
{
#if KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE
	cpu_util_margin_low_unset_with_id(key, CAMERA);
#else
	unset_target_margin_low(key);
#endif
}

/* vip task */
inline bool c2ps_is_task_vip_wrapper(int pid)
{
#if KERNEL_VERSION(6, 6, 0) <= LINUX_VERSION_CODE
	struct task_struct *p;
	int vip_prio = -1;
	bool task_vip = false;

	rcu_read_lock();
	p = find_task_by_vpid(pid);
	if (p) {
		get_task_struct(p);
		vip_prio = get_vip_task_prio(p);
		if (prio_is_vip(vip_prio, -1))
			task_vip = true;
		put_task_struct(p);
	}
	rcu_read_unlock();
	return task_vip;
#else
	return false;
#endif
}

inline void c2ps_set_vip_task_wrapper(int pid, int vip_prior,
					unsigned int vip_throttle_time __maybe_unused)
{
#if KERNEL_VERSION(6, 6, 0) <= LINUX_VERSION_CODE
	switch (vip_prior) {
	case 0:
		set_task_basic_vip_and_throttle(pid, vip_throttle_time);
		break;
	case 1:
	case 2:
	case 3:
		set_task_priority_based_vip_and_throttle(
			pid, vip_prior, vip_throttle_time);
		break;
	case 4:
		set_task_vvip_and_throttle(pid, vip_throttle_time);
		break;
	case -2:
		if (c2ps_is_task_vip_wrapper(pid)) {
			C2PS_LOGD("thread: %d unset VIP", pid);
			c2ps_unset_vip_task_wrapper(pid);
		}
		break;
	default:
		break;
	}
#else
	switch (vip_prior) {
	case 0:
	case 1:
	case 2:
	case 3:
	case 4:
		set_task_basic_vip(pid);
		break;
	case -2:
		C2PS_LOGD("thread: %d unset VIP", pid);
		unset_task_basic_vip(pid);
		break;
	default:
		break;
	}
#endif
}

inline void c2ps_unset_vip_task_wrapper(int pid __maybe_unused)
{
#if KERNEL_VERSION(6, 6, 0) <= LINUX_VERSION_CODE
	struct task_struct *p;
	int vip_prior = -1;

	rcu_read_lock();
	p = find_task_by_vpid(pid);
	if (p) {
		get_task_struct(p);
		vip_prior = get_vip_task_prio(p);
		put_task_struct(p);
	}
	rcu_read_unlock();

	switch (vip_prior) {
	case 0:
		unset_task_basic_vip(pid);
		break;
	case 1:
	case 2:
	case 3:
		unset_task_priority_based_vip(pid);
		break;
	case 4:
		unset_task_vvip(pid);
		break;
	default:
		break;
	}
#endif
}

/* uclamp value preprocessing */
inline int c2ps_uclamp_preprocess_wrapper(int ori_uclamp, int um __maybe_unused)
{
#if KERNEL_VERSION(6, 12, 0) <= LINUX_VERSION_CODE
	return ori_uclamp;
#else
	return ori_uclamp * 100 / um;
#endif
}

/* prefetch policy */
inline void c2ps_set_pf_policy_wrapper(bool enable __maybe_unused)
{
#if KERNEL_VERSION(6, 12, 0) <= LINUX_VERSION_CODE
	mtk_set_pf_ctrl_enable(enable, PF_CTRL_USER_CAM);
#endif
}

/* kernel timer */
inline void c2ps_del_timer_sync_wrapper(struct timer_list *timer)
{
#if (KERNEL_VERSION(6, 15, 0) > LINUX_VERSION_CODE)
	del_timer_sync(timer);
#else
	timer_delete_sync(timer);
#endif
}

inline void c2ps_del_timer_wrapper(struct timer_list *timer)
{
#if (KERNEL_VERSION(6, 15, 0) > LINUX_VERSION_CODE)
	del_timer(timer);
#else
	timer_delete(timer);
#endif
}

/* kernel nr_running */
inline int c2ps_get_nr_running_wrapper(struct rq *rq)
{
	if (unlikely(rq == NULL))
		return 0;
#if (KERNEL_VERSION(6, 14, 0) <= LINUX_VERSION_CODE)
	return READ_ONCE(rq->cfs.h_nr_queued);
#else
	return READ_ONCE(rq->cfs.h_nr_running);
#endif
}

/* ctx opt */
inline void c2ps_set_sched_camera_new_idle_wrapper(bool val __maybe_unused)
{
#if (KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE)
	set_sched_camera_new_idle(val);
#endif
}

inline bool c2ps_is_sched_camera_new_idle_wrapper(void)
{
#if (KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE)
	return is_sched_camera_new_idle();
#else
	return false;
#endif
}

inline void c2ps_set_sched_camera_select_fair_wrapper(bool val __maybe_unused)
{
#if (KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE)
	set_sched_camera_select_fair(val);
#endif
}

inline bool c2ps_is_sched_camera_select_fair_wrapper(void)
{
#if (KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE)
	return is_sched_camera_select_fair();
#else
	return false;
#endif
}

inline void c2ps_set_sched_camera_select_rt_wrapper(bool val __maybe_unused)
{
#if (KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE)
	set_sched_camera_select_rt(val);
#endif
}

inline bool c2ps_is_sched_camera_select_rt_wrapper(void)
{
#if (KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE)
	return is_sched_camera_select_rt();
#else
	return false;
#endif
}

inline void c2ps_set_sched_camera_preempt_wrapper(bool val __maybe_unused)
{
#if (KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE)
	set_sched_camera_preempt(val);
#endif
}

inline bool c2ps_is_sched_camera_preempt_wrapper(void)
{
#if (KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE)
	return is_sched_camera_preempt();
#else
	return false;
#endif
}

inline void c2ps_set_sugov_up_rate_limit_us_wrapper(int gear_idx __maybe_unused,
	unsigned int up_rate_limit_us __maybe_unused)
{
#if (KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE)
	set_sugov_up_rate_limit_us(gear_idx, up_rate_limit_us);
#endif
}

inline unsigned int c2ps_get_sugov_up_rate_limit_us_wrapper(int gear_idx __maybe_unused)
{
#if (KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE)
	return get_sugov_up_rate_limit_us(gear_idx);
#else
	return 0;
#endif
}

inline void c2ps_set_sugov_down_rate_limit_us_wrapper(int gear_idx __maybe_unused,
	unsigned int down_rate_limit_us __maybe_unused)
{
#if (KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE)
	set_sugov_down_rate_limit_us(gear_idx, down_rate_limit_us);
#endif
}

inline unsigned int c2ps_get_sugov_down_rate_limit_us_wrapper(int gear_idx __maybe_unused)
{
#if (KERNEL_VERSION(6, 18, 0) <= LINUX_VERSION_CODE)
	return get_sugov_down_rate_limit_us(gear_idx);
#else
	return 0;
#endif
}

inline struct rq *c2ps_task_rq_lock_wrapper(struct task_struct *p, struct rq_flags *rf)
{
#if (KERNEL_VERSION(7, 0, 0) <= LINUX_VERSION_CODE)
	return _task_rq_lock(p, rf);
#else
	return task_rq_lock(p, rf);
#endif
}
