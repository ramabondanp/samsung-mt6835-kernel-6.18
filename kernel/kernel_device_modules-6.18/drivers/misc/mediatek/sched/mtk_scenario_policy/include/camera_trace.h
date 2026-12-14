/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#undef TRACE_SYSTEM
#define TRACE_SYSTEM scheduler

#if !defined(_CAMERA_TRACE_H) || defined(TRACE_HEADER_MULTI_READ)
#define _CAMERA_TRACE_H
#include <linux/tracepoint.h>

TRACE_EVENT(sched_camera_pick_cpu_detail,
	TP_PROTO(int dst_cpu, int src_cpu, unsigned long idle, unsigned long util),
	TP_ARGS(dst_cpu, src_cpu, idle, util),

	TP_STRUCT__entry(
		__field(int, dst_cpu)
		__field(int, src_cpu)
		__field(unsigned long, idle)
		__field(unsigned long, util)
	),

	TP_fast_assign(
		__entry->dst_cpu                = dst_cpu;
		__entry->src_cpu                = src_cpu;
		__entry->idle                   = idle;
		__entry->util                   = util;
	),

	TP_printk("dst_cpu=%d src_cpu=%d idle=%lu util=%lu",
		__entry->dst_cpu,
		__entry->src_cpu,
		__entry->idle,
		__entry->util
	)
);

TRACE_EVENT(sched_camera_pick_cpu,
	TP_PROTO(int dst_cpu, int target, int idle_cpu, unsigned long max_util, unsigned long max_idle),
	TP_ARGS(dst_cpu, target, idle_cpu, max_util, max_idle),

	TP_STRUCT__entry(
		__field(int, dst_cpu)
		__field(int, target)
		__field(int, idle_cpu)
		__field(unsigned long, max_util)
		__field(unsigned long, max_idle)
	),

	TP_fast_assign(
		__entry->dst_cpu                = dst_cpu;
		__entry->target                 = target;
		__entry->idle_cpu               = idle_cpu;
		__entry->max_util               = max_util;
		__entry->max_idle               = max_idle;
	),

	TP_printk("dst_cpu=%d target=%d idle_cpu=%d max_util=%lu max_idle=%lu",
		__entry->dst_cpu,
		__entry->target,
		__entry->idle_cpu,
		__entry->max_util,
		__entry->max_idle
	)
);

TRACE_EVENT(sched_camera_select,
	TP_PROTO(int pid, int prev_cpu, int dst_cpu),
	TP_ARGS(pid, prev_cpu, dst_cpu),

	TP_STRUCT__entry(
		__field(int, pid)
		__field(int, prev_cpu)
		__field(int, dst_cpu)
	),

	TP_fast_assign(
		__entry->pid                    = pid;
		__entry->prev_cpu               = prev_cpu;
		__entry->dst_cpu                = dst_cpu;
	),

	TP_printk("pid=%d prev_cpu=%d dst_cpu=%d",
		__entry->pid,
		__entry->prev_cpu,
		__entry->dst_cpu
	)
);

TRACE_EVENT(sched_camera_select_detail,
	TP_PROTO(int pid, int prev_cpu, int try_cpu, unsigned long sum, unsigned long W1, unsigned long W2, unsigned long W3, unsigned long W4),
	TP_ARGS(pid, prev_cpu, try_cpu, sum, W1, W2, W3, W4),

	TP_STRUCT__entry(
		__field(int, pid)
		__field(int, prev_cpu)
		__field(int, try_cpu)
		__field(unsigned long, sum)
		__field(unsigned long, W1)
		__field(unsigned long, W2)
		__field(unsigned long, W3)
		__field(unsigned long, W4)
	),

	TP_fast_assign(
		__entry->pid                    = pid;
		__entry->prev_cpu               = prev_cpu;
		__entry->try_cpu                = try_cpu;
		__entry->sum                    = sum;
		__entry->W1                     = W1;
		__entry->W2                     = W2;
		__entry->W3                     = W3;
		__entry->W4                     = W4;
	),

	TP_printk("pid=%d prev_cpu=%d try_cpu=%d sum=%lu W1=%lu W2=%lu W3=%lu W4=%lu",
		__entry->pid,
		__entry->prev_cpu,
		__entry->try_cpu,
		__entry->sum,
		__entry->W1,
		__entry->W2,
		__entry->W3,
		__entry->W4
	)
);

TRACE_EVENT(sched_camera_select_rt,
	TP_PROTO(int pid, int src_cpu, int dst_cpu),
	TP_ARGS(pid, src_cpu, dst_cpu),

	TP_STRUCT__entry(
		__field(int, pid)
		__field(int, src_cpu)
		__field(int, dst_cpu)
	),

	TP_fast_assign(
		__entry->pid                    = pid;
		__entry->src_cpu                = src_cpu;
		__entry->dst_cpu                = dst_cpu;
	),

	TP_printk("pid=%d src_cpu=%d dst_cpu=%d",
		__entry->pid,
		__entry->src_cpu,
		__entry->dst_cpu
	)
);

TRACE_EVENT(sched_camera_select_rt_detail,
	TP_PROTO(int pid, int src_cpu, int try_cpu, bool is_idle, int prio),
	TP_ARGS(pid, src_cpu, try_cpu, is_idle, prio),

	TP_STRUCT__entry(
		__field(int, pid)
		__field(int, src_cpu)
		__field(int, try_cpu)
		__field(bool, is_idle)
		__field(int, prio)
	),

	TP_fast_assign(
		__entry->pid                    = pid;
		__entry->src_cpu                = src_cpu;
		__entry->try_cpu                = try_cpu;
		__entry->is_idle                = is_idle;
		__entry->prio                   = prio;
	),

	TP_printk("pid=%d src_cpu=%d try_cpu=%d is_idle=%d prio=%d",
		__entry->pid,
		__entry->src_cpu,
		__entry->try_cpu,
		__entry->is_idle,
		__entry->prio
	)
);

#endif /* _CAMERA_TRACE_H */

/* This part must be outside protection */
#undef TRACE_INCLUDE_PATH
#undef TRACE_INCLUDE_FILE
#define TRACE_INCLUDE_PATH .
#define TRACE_INCLUDE_FILE camera_trace
#include <trace/define_trace.h>
