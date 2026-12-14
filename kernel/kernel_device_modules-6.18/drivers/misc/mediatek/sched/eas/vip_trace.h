/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)

#undef TRACE_SYSTEM
#define TRACE_SYSTEM scheduler

#if !defined(_VIP_TRACE_H) || defined(TRACE_HEADER_MULTI_READ)
#define _VIP_TRACE_H
#include <linux/tracepoint.h>

TRACE_EVENT(sched_find_imbalanced_vvip_gear,
	TP_PROTO(int cpu, int num_vvip_in_gear),

	TP_ARGS(cpu, num_vvip_in_gear),

	TP_STRUCT__entry(
		__field(int, cpu)
		__field(int, num_vvip_in_gear)
	),

	TP_fast_assign(
		__entry->cpu               = cpu;
		__entry->num_vvip_in_gear  = num_vvip_in_gear;
	),

	TP_printk("cpu=%d num_vvip_in_gear=%d",
		  __entry->cpu, __entry->num_vvip_in_gear)
);

TRACE_EVENT(sched_find_min_num_vip_cpus_slow_cpus,
	TP_PROTO(int pid, struct cpumask *vip_candidate, struct cpumask *allowed_cpu_mask_for_slow),

	TP_ARGS(pid, vip_candidate, allowed_cpu_mask_for_slow),

	TP_STRUCT__entry(
		__field(int, pid)
		__field(long, vip_candidate)
		__field(long, allowed_cpu_mask_for_slow)
	),

	TP_fast_assign(
		__entry->pid					= pid;
		__entry->vip_candidate          = cpumask_bits(vip_candidate)[0];
		__entry->allowed_cpu_mask_for_slow     = cpumask_bits(allowed_cpu_mask_for_slow)[0];
	),

	TP_printk("pid=%d vip_candidate=0x%lx allowed_cpu_mask_for_slow=0x%lx",
		__entry->pid, __entry->vip_candidate, __entry->allowed_cpu_mask_for_slow)
);

TRACE_EVENT(sched_find_min_num_vip_cpus,
	TP_PROTO(bool failed, int pid, struct cpumask *vip_candidate, u64 num_vip_in_cpu_bit),

	TP_ARGS(failed, pid, vip_candidate, num_vip_in_cpu_bit),

	TP_STRUCT__entry(
		__field(bool, failed)
		__field(int, pid)
		__field(long, vip_candidate)
		__field(u64, num_vip_in_cpu_bit)
	),

	TP_fast_assign(
		__entry->failed					= failed;
		__entry->pid					= pid;
		__entry->vip_candidate          = cpumask_bits(vip_candidate)[0];
		__entry->num_vip_in_cpu_bit     = num_vip_in_cpu_bit
	),

	TP_printk("failed=%d pid=%d vip_candidate=0x%lx num_vip_in_cpu_bit=%llu",
		  __entry->failed, __entry->pid, __entry->vip_candidate, __entry->num_vip_in_cpu_bit)
);

TRACE_EVENT(sched_get_vip_task_prio,
	TP_PROTO(struct task_struct *p, int vip_prio, bool is_ls,
			unsigned int ls_vip_threshold, unsigned int group_threshold,
			bool is_basic_vip, bool tgid_vip_on, bool is_vip_tgid, int vip_in_gh),

	TP_ARGS(p, vip_prio, is_ls,
			ls_vip_threshold, group_threshold,
			is_basic_vip, tgid_vip_on, is_vip_tgid, vip_in_gh),

	TP_STRUCT__entry(
		__field(int, pid)
		__field(int, vip_prio)
		__field(int, prio)
		__field(bool, is_ls)
		__field(unsigned int, ls_vip_threshold)
		__field(int, cpuctl)
		__field(unsigned int, group_threshold)
		__field(bool, is_basic_vip)
		__field(bool, tgid_vip_on)
		__field(bool, is_vip_tgid)
		__field(int, vip_in_gh)
	),

	TP_fast_assign(
		__entry->pid               = p->pid;
		__entry->vip_prio          = vip_prio;
		__entry->prio              = p->prio;
		__entry->is_ls             = is_ls;
		__entry->ls_vip_threshold  = ls_vip_threshold;
		__entry->cpuctl            = sched_cgroup_state(p, cpu_cgrp_id);
		__entry->group_threshold   = group_threshold;
		__entry->is_basic_vip      = is_basic_vip;
		__entry->tgid_vip_on       = tgid_vip_on;
		__entry->is_vip_tgid       = is_vip_tgid;
		__entry->vip_in_gh         = vip_in_gh;
	),

	TP_printk("pid=%d vip_prio=%d prio=%d is_ls=%d ls_vip_threshold=%d cpuctl=%d group_threshold=%d is_basic_vip=%d tgid_vip_on=%d is_vip_tgid=%d vip_in_gh=%d",
		  __entry->pid, __entry->vip_prio, __entry->prio, __entry->is_ls,
		  __entry->ls_vip_threshold, __entry->cpuctl, __entry->group_threshold,
		  __entry->is_basic_vip, __entry->tgid_vip_on, __entry->is_vip_tgid, __entry->vip_in_gh)
);
TRACE_EVENT(sched_insert_vip_task,
	TP_PROTO(struct task_struct *p, int cpu, int vip_prio, bool is_curr,
			pid_t prev_pid, pid_t next_pid, bool requeue, bool is_first_entry, int num_vip),

	TP_ARGS(p, cpu, vip_prio, is_curr, prev_pid, next_pid, requeue,
		is_first_entry, num_vip),

	TP_STRUCT__entry(
		__field(int, pid)
		__field(int, cpu)
		__field(int, vip_prio)
		__field(bool, is_curr)
		__field(int, prev_pid)
		__field(int, next_pid)
		__field(bool, requeue)
		__field(bool, is_first_entry)
		__field(int, prio)
		__field(int, cpuctl)
		__field(int, num_vip)
	),

	TP_fast_assign(
		__entry->pid       = p->pid;
		__entry->cpu       = cpu;
		__entry->vip_prio  = vip_prio;
		__entry->is_curr   = is_curr;
		__entry->prev_pid  = prev_pid;
		__entry->next_pid  = next_pid;
		__entry->requeue   = requeue;
		__entry->is_first_entry = is_first_entry;
		__entry->prio    = p->prio;
		__entry->cpuctl  = sched_cgroup_state(p, cpu_cgrp_id);
		__entry->num_vip = num_vip;
	),

	TP_printk("pid=%d cpu=%d num_vip=%d vip_prio=%d is_curr=%d prev_pid=%d next_pid=%d requeue=%d, is_first_entry=%d, prio=%d, cpuctl=%d",
		  __entry->pid, __entry->cpu, __entry->num_vip, __entry->vip_prio, __entry->is_curr,
		  __entry->prev_pid, __entry->next_pid, __entry->requeue, __entry->is_first_entry,
		__entry->prio, __entry->cpuctl)
);

TRACE_EVENT(sched_deactivate_vip_task,
	TP_PROTO(pid_t pid, int cpu, bool is_curr, pid_t prev_pid,
			pid_t next_pid, int num_vip, bool requeue),

	TP_ARGS(pid, cpu, is_curr, prev_pid, next_pid, num_vip, requeue),

	TP_STRUCT__entry(
		__field(int, pid)
		__field(int, cpu)
		__field(bool, is_curr)
		__field(int, prev_pid)
		__field(int, next_pid)
		__field(int, num_vip)
		__field(bool, requeue)
	),

	TP_fast_assign(
		__entry->pid       = pid;
		__entry->cpu       = cpu;
		__entry->is_curr   = is_curr;
		__entry->prev_pid  = prev_pid;
		__entry->next_pid  = next_pid;
		__entry->num_vip   = num_vip;
		__entry->requeue   = requeue;
	),

	TP_printk("pid=%d cpu=%d is_curr=%d orig_prev_pid=%d orig_next_pid=%d num_vip=%d requeue=%d",
		  __entry->pid, __entry->cpu, __entry->is_curr, __entry->prev_pid,
		  __entry->next_pid, __entry->num_vip, __entry->requeue)
);

TRACE_EVENT(sched_set_vip,
	TP_PROTO(int id, int done, char *type, int vip_prio, int throttle_time, int slot_id),

	TP_ARGS(id, done, type, vip_prio, throttle_time, slot_id),

	TP_STRUCT__entry(
		__field(int, id)
		__field(int, done)
		__string(type, type)
		__field(int, vip_prio)
		__field(int, throttle_time)
		__field(int, slot_id)
	),

	TP_fast_assign(
		__entry->id       = id;
		__entry->done       = done;
		__assign_str(type);
		__entry->vip_prio       = vip_prio;
		__entry->throttle_time  = throttle_time;
		__entry->slot_id  = slot_id;
	),

	TP_printk("id=%d done=%d type=%s vip_prio=%d throttle_time=%d, slot_id=%d",
		  __entry->id, __entry->done,	__get_str(type),
		  __entry->vip_prio, __entry->throttle_time, __entry->slot_id)
);

TRACE_EVENT(sched_unset_vip,
	TP_PROTO(int id, int done, char *type, int slot_id),

	TP_ARGS(id, done, type, slot_id),

	TP_STRUCT__entry(
		__field(int, id)
		__field(int, done)
		__string(type, type)
		__field(int, slot_id)
	),

	TP_fast_assign(
		__entry->id       = id;
		__entry->done       = done;
		__assign_str(type);
		__entry->slot_id       = slot_id;
	),

	TP_printk("id=%d done=%d type=%s, slot_id=%d",
		  __entry->id, __entry->done,	__get_str(type), __entry->slot_id)
);

TRACE_EVENT(sched_vip_throttled,
	TP_PROTO(pid_t pid, int cpu, int vip_prio, int throttle_time, int exec_time),

	TP_ARGS(pid, cpu, vip_prio, throttle_time, exec_time),

	TP_STRUCT__entry(
		__field(int, pid)
		__field(int, cpu)
		__field(int, vip_prio)
		__field(int, throttle_time)
		__field(int, exec_time)
	),

	TP_fast_assign(
		__entry->pid       = pid;
		__entry->cpu       = cpu;
		__entry->vip_prio  = vip_prio;
		__entry->throttle_time  = throttle_time;
		__entry->exec_time   = exec_time;
	),

	TP_printk("pid=%d cpu=%d vip_prio=%d throttle_time=%d exec_time=%d",
		  __entry->pid, __entry->cpu, __entry->vip_prio,
		  __entry->throttle_time, __entry->exec_time)
);

TRACE_EVENT(sched_vip_info,
	TP_PROTO(int pid, int cpu,
			int sum_nr_vip_tasks, int sum_num_vip_pushable,
			unsigned long vrq_runnable_avg, unsigned long vse_runnable_avg,
			unsigned long vse_last_queued, int vse_push_count,
			enum source source),
	TP_ARGS(pid, cpu,
		sum_nr_vip_tasks, sum_num_vip_pushable,
		vrq_runnable_avg, vse_runnable_avg,
		vse_last_queued, vse_push_count,
		source),

	TP_STRUCT__entry(
		__field(int, pid)
		__field(int, cpu)
		__field(int, sum_nr_vip_tasks)
		__field(int, sum_num_vip_pushable)
		__field(unsigned long, vrq_runnable_avg)
		__field(unsigned long, vse_runnable_avg)
		__field(unsigned long, vse_last_queued)
		__field(int, vse_push_count)
		__string(source_str, source_str[source])
	),

	TP_fast_assign(
		__entry->pid                    = pid;
		__entry->cpu                    = cpu;
		__entry->sum_nr_vip_tasks       = sum_nr_vip_tasks;
		__entry->sum_num_vip_pushable   = sum_num_vip_pushable;
		__entry->vrq_runnable_avg       = vrq_runnable_avg;
		__entry->vse_runnable_avg       = vse_runnable_avg;
		__entry->vse_last_queued        = vse_last_queued;
		__entry->vse_push_count         = vse_push_count;
		__assign_str(source_str);
	),

	TP_printk("pid=%d cpu=%d num_vip=%d num_vip_pushable=%d vrq_runnable_avg=%lu vse_runnable_avg=%lu vse_last_queued=%lu vse_push_count=%d source=%s",
		__entry->pid,
		__entry->cpu,
		__entry->sum_nr_vip_tasks,
		__entry->sum_num_vip_pushable,
		__entry->vrq_runnable_avg,
		__entry->vse_runnable_avg,
		__entry->vse_last_queued,
		__entry->vse_push_count,
		__get_str(source_str)
	)
);

TRACE_EVENT(sched_vip_timer,
	TP_PROTO(int cpu, int pid, unsigned long long time, enum vip_timer_action action, enum source source),
	TP_ARGS(cpu, pid, time, action, source),

	TP_STRUCT__entry(
		__field(int, cpu)
		__field(int, pid)
		__field(unsigned long long, time)
		__string(vip_timer_action_str, vip_timer_action_str[action])
		__string(source_str, source_str[source])
	),

	TP_fast_assign(
		__entry->cpu                    = cpu;
		__entry->pid                    = pid;
		__entry->time                   = time;
		__assign_str(vip_timer_action_str);
		__assign_str(source_str);
	),

	TP_printk("cpu=%d pid=%d time=%llu action=%s source=%s",
		__entry->cpu,
		__entry->pid,
		__entry->time,
		__get_str(vip_timer_action_str),
		__get_str(source_str)
	)
);

TRACE_EVENT(sched_vip_runnable,
	TP_PROTO(int cpu, unsigned long run_delay),
	TP_ARGS(cpu, run_delay),

	TP_STRUCT__entry(
		__field(int, cpu)
		__field(unsigned long, run_delay)
	),

	TP_fast_assign(
		__entry->cpu                    = cpu;
		__entry->run_delay              = run_delay;
	),

	TP_printk("cpu=%d run_delay=%lu",
		__entry->cpu,
		__entry->run_delay
	)
);

TRACE_EVENT(sched_vip_timer_select,
	TP_PROTO(int pid, int src_cpu, int dst_cpu, int vip_push_count, unsigned long long last_queued),
	TP_ARGS(pid, src_cpu, dst_cpu, vip_push_count, last_queued),

	TP_STRUCT__entry(
		__field(int, pid)
		__field(int, src_cpu)
		__field(int, dst_cpu)
		__field(int, vip_push_count)
		__field(unsigned long long, last_queued)
	),

	TP_fast_assign(
		__entry->pid					= pid;
		__entry->src_cpu	            = src_cpu;
		__entry->dst_cpu	            = dst_cpu;
		__entry->vip_push_count	        = vip_push_count;
		__entry->last_queued	        = last_queued;
	),

	TP_printk("pid=%d src_cpu=%d dst_cpu=%d vip_push_count=%d last_queued=%llu",
		__entry->pid,
		__entry->src_cpu,
		__entry->dst_cpu,
		__entry->vip_push_count,
		__entry->last_queued
	)
);

TRACE_EVENT(sched_vip_timer_select_detail,
	TP_PROTO(int pid, int src_cpu, int try_cpu, bool is_idle, unsigned long runnable_avg),
	TP_ARGS(pid, src_cpu, try_cpu, is_idle, runnable_avg),

	TP_STRUCT__entry(
		__field(int, pid)
		__field(int, src_cpu)
		__field(int, try_cpu)
		__field(bool, is_idle)
		__field(unsigned long, runnable_avg)
	),

	TP_fast_assign(
		__entry->pid					= pid;
		__entry->src_cpu	            = src_cpu;
		__entry->try_cpu	            = try_cpu;
		__entry->is_idle	            = is_idle;
		__entry->runnable_avg	        = runnable_avg;
	),

	TP_printk("pid=%d src_cpu=%d try_cpu=%d is_idle=%d runnable_avg=%lu",
		__entry->pid,
		__entry->src_cpu,
		__entry->try_cpu,
		__entry->is_idle,
		__entry->runnable_avg
	)
);

TRACE_EVENT(sched_vip_timer_trigger,
	TP_PROTO(int src_cpu, int pid, int dst_cpu, enum vip_timer_reason reason),
	TP_ARGS(src_cpu, pid, dst_cpu, reason),

	TP_STRUCT__entry(
		__field(int, src_cpu)
		__field(int, pid)
		__field(int, dst_cpu)
		__string(reason_str, vip_timer_reason_str[reason])
	),

	TP_fast_assign(
		__entry->src_cpu	= src_cpu;
		__entry->pid		= pid;
		__entry->dst_cpu	= dst_cpu;
		__assign_str(reason_str);
	),

	TP_printk("src_cpu=%d pid=%d dst_cpu=%d reason=%s",
		__entry->src_cpu,
		__entry->pid,
		__entry->dst_cpu,
		__get_str(reason_str)
	)
);

TRACE_EVENT(sched_vip_pull_reject,
	TP_PROTO(int pid, int dst_cpu, int src_cpu, int cluster, enum vip_timer_reason reason),
	TP_ARGS(pid, dst_cpu, src_cpu, cluster, reason),

	TP_STRUCT__entry(
		__field(int, pid)
		__field(int, dst_cpu)
		__field(int, src_cpu)
		__field(int, cluster)
		__string(reason_str, vip_timer_reason_str[reason])
	),

	TP_fast_assign(
		__entry->pid		= pid;
		__entry->dst_cpu	= dst_cpu;
		__entry->src_cpu	= src_cpu;
		__entry->cluster	= cluster;
		__assign_str(reason_str);
	),

	TP_printk("pid=%d dst_cpu=%d src_cpu=%d cluster=%d reason=%s",
		__entry->pid,
		__entry->dst_cpu,
		__entry->src_cpu,
		__entry->cluster,
		__get_str(reason_str)
	)
);

TRACE_EVENT(sched_vip_timer_prepare,
	TP_PROTO(int cpu, int pid, int prio, unsigned long long next_time,
			int period_by_prio, int skip_on_enqueue,
			enum prepare_vip_timer_result result, enum source source),
	TP_ARGS(cpu, pid, prio, next_time, period_by_prio, skip_on_enqueue, result, source),

	TP_STRUCT__entry(
		__field(int, cpu)
		__field(int, pid)
		__field(int, prio)
		__field(unsigned long long, next_time)
		__field(int, period_by_prio)
		__field(int, skip_on_enqueue)
		__string(result_str, prepare_vip_timer_result_str[result])
		__string(source_str, source_str[source])
	),

	TP_fast_assign(
		__entry->cpu              = cpu;
		__entry->pid              = pid;
		__entry->prio             = prio;
		__entry->next_time        = next_time;
		__entry->period_by_prio   = period_by_prio;
		__entry->skip_on_enqueue  = skip_on_enqueue;
		__assign_str(result_str);
		__assign_str(source_str);
	),

	TP_printk("cpu=%d pid=%d prio=%d next_time=%llu period_by_prio=%d skip_on_enqueue=%d result=%s source=%s",
		__entry->cpu, __entry->pid, __entry->prio, __entry->next_time,
		__entry->period_by_prio, __entry->skip_on_enqueue,
		__get_str(result_str), __get_str(source_str))
);

#endif /* _VIP_TRACE_H */

/* This part must be outside protection */
#undef TRACE_INCLUDE_PATH
#undef TRACE_INCLUDE_FILE
#define TRACE_INCLUDE_PATH .
#define TRACE_INCLUDE_FILE vip_trace
#include <trace/define_trace.h>

#endif /* CONFIG_MTK_SCHED_VIP_TASK */
