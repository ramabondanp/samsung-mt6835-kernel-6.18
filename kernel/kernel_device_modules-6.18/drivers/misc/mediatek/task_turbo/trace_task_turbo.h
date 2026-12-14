/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2019 MediaTek Inc.
 */
#undef TRACE_SYSTEM
#define TRACE_SYSTEM task_turbo

#if !defined(_TRACE_TASK_TURBO_H) || defined(TRACE_HEADER_MULTI_READ)
#define _TRACE_TASK_TURBO_H

#include <linux/sched.h>
#include <linux/types.h>
#include <linux/tracepoint.h>
#include <task_turbo.h>

TRACE_EVENT(turbo_feats_set,
	TP_PROTO(unsigned int feats),
	TP_ARGS(feats),

	TP_STRUCT__entry(
		__field(unsigned int, feats)
	),
	TP_fast_assign(
		__entry->feats = feats;
	),
	TP_printk("feats=%d", __entry->feats)
);

TRACE_EVENT(turbo_set,
	TP_PROTO(struct task_struct *p),
	TP_ARGS(p),

	TP_STRUCT__entry(
		__field(pid_t, pid)
		__field(int, prio)
		__field(unsigned int, turbo)
	),
	TP_fast_assign(
		__entry->pid = p->pid;
		__entry->prio = p->prio;
		__entry->turbo = get_task_turbo_t(p)->turbo;
	),
	TP_printk("pid=%d prio=%d turbo=%d",
		__entry->pid,
		__entry->prio,
		__entry->turbo)
);

TRACE_EVENT(turbo_inherit_failed,
	TP_PROTO(int turbo, unsigned int inherit_types,
		unsigned short inherit_cnt, int return_line),
	TP_ARGS(turbo, inherit_types, inherit_cnt, return_line),

	TP_STRUCT__entry(
		__field(int, turbo)
		__field(unsigned int, inherit_types)
		__field(unsigned short, inherit_cnt)
		__field(int, return_line)
	),
	TP_fast_assign(
		__entry->turbo = turbo;
		__entry->inherit_types = inherit_types;
		__entry->inherit_cnt = inherit_cnt;
		__entry->return_line = return_line;
	),
	TP_printk("turbo=%d inherit_types=%d inherit_cnt=%d line=%d",
			__entry->turbo,
			__entry->inherit_types,
			__entry->inherit_cnt,
			__entry->return_line)
);

TRACE_EVENT(turbo_inherit_start,
	TP_PROTO(struct task_struct *from, struct task_struct *to),
	TP_ARGS(from, to),

	TP_STRUCT__entry(
		__field(pid_t, f_pid)
		__field(int, f_prio)
		__field(unsigned int, f_turbo)
		__field(unsigned int, f_inherit_types)
		__field(pid_t, t_pid)
		__field(int, t_prio)
		__field(unsigned int, t_turbo)
		__field(unsigned int, t_inherit_types)
	),
	TP_fast_assign(
		__entry->f_pid		 = from->pid;
		__entry->f_prio		 = from->prio;
		__entry->f_turbo	 = get_task_turbo_t(from)->turbo;
		__entry->f_inherit_types = atomic_read(&get_task_turbo_t(from)->inherit_types);
		__entry->t_pid		 = to->pid;
		__entry->t_prio		 = to->prio;
		__entry->t_turbo	 = get_task_turbo_t(to)->turbo;
		__entry->t_inherit_types = atomic_read(&get_task_turbo_t(to)->inherit_types);
	),
	TP_printk("f_pid=%d f_prio=%d f_turbo=%d f_inherit_types=%d t_pid=%d t_prio=%d t_turbo=%d t_inherit_types=%d",
		__entry->f_pid,
		__entry->f_prio,
		__entry->f_turbo,
		__entry->f_inherit_types,
		__entry->t_pid,
		__entry->t_prio,
		__entry->t_turbo,
		__entry->t_inherit_types)
);

TRACE_EVENT(turbo_inherit_end,
	TP_PROTO(struct task_struct *p),
	TP_ARGS(p),

	TP_STRUCT__entry(
		__field(pid_t, pid)
		__field(int, prio)
		__field(unsigned int, turbo)
		__field(unsigned int, inherit_types)
	),
	TP_fast_assign(
		__entry->pid		 = p->pid;
		__entry->prio		 = p->prio;
		__entry->turbo		 = get_task_turbo_t(p)->turbo;
		__entry->inherit_types	 = atomic_read(&get_task_turbo_t(p)->inherit_types);
	),
	TP_printk("pid=%d prio=%d turbo=%d inherit_types=%d",
		__entry->pid,
		__entry->prio,
		__entry->turbo,
		__entry->inherit_types)
);

TRACE_EVENT(select_turbo_cpu,
	TP_PROTO(int target_cpu, struct task_struct *task, int max_spare_cap, int max_spare_cpu),
	TP_ARGS(target_cpu, task, max_spare_cap, max_spare_cpu),
	TP_STRUCT__entry(
		__field(int, target_cpu)
		__field(int, pid)
		__field(int, max_spare_cap)
		__field(int, max_spare_cpu)
	),

	TP_fast_assign(
		__entry->target_cpu = target_cpu;
		__entry->pid = task->pid;
		__entry->max_spare_cap = max_spare_cap;
		__entry->max_spare_cpu = max_spare_cpu;
	),

	TP_printk("target_cpu=%d pid=%d max_spare_cap=%d max_spare_cpu=%d",
		__entry->target_cpu,
		__entry->pid,
		__entry->max_spare_cap,
		__entry->max_spare_cpu)
);

TRACE_EVENT(turbo_futex_plist_add,
	TP_PROTO(int prev_pid, bool prev_turbo, int next_pid, bool next_turbo),
	TP_ARGS(prev_pid, prev_turbo, next_pid, next_turbo),
	TP_STRUCT__entry(
		__field(int, prev_pid)
		__field(bool, prev_turbo)
		__field(int, next_pid)
		__field(bool, next_turbo)
	),

	TP_fast_assign(
		__entry->prev_pid = prev_pid;
		__entry->prev_turbo = prev_turbo;
		__entry->next_pid = next_pid;
		__entry->next_turbo = next_turbo;
	),

	TP_printk("prev_pid=%d prev_turbo=%d next_pid=%d next_turbo=%d",
		__entry->prev_pid,
		__entry->prev_turbo,
		__entry->next_pid,
		__entry->next_turbo)
);

TRACE_EVENT(turbo_vvip_set,
	TP_PROTO(int pid),
	TP_ARGS(pid),
	TP_STRUCT__entry(
		__field(int, pid)
	),

	TP_fast_assign(
		__entry->pid = pid;
	),

	TP_printk("pid=%d",
		__entry->pid)
);

TRACE_EVENT(turbo_vvip_unset,
	TP_PROTO(int pid),
	TP_ARGS(pid),
	TP_STRUCT__entry(
		__field(int, pid)
	),

	TP_fast_assign(
		__entry->pid = pid;
	),

	TP_printk("pid=%d",
		__entry->pid)
);

#endif /*_TRACE_TASK_TURBO_H */

#undef TRACE_INCLUDE_PATH
#undef TRACE_INCLUDE_FILE
#define TRACE_INCLUDE_PATH .
#define TRACE_INCLUDE_FILE trace_task_turbo
/* This part must be outside protection */
#include <trace/define_trace.h>
