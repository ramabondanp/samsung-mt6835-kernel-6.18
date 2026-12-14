/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#undef TRACE_SYSTEM
#define TRACE_SYSTEM scheduler

#if !defined(_SCHED_KNOB_TRACE_EVENT_H) || defined(TRACE_HEADER_MULTI_READ)
#define _SCHED_KNOB_TRACE_EVENT_H

#include <linux/tracepoint.h>

DECLARE_EVENT_CLASS(sched_rq_lock,

	TP_PROTO(int cpu, const char *file, int line, const char *func, unsigned long caller),

	TP_ARGS(cpu, file, line, func, caller),

	TP_STRUCT__entry(
		__field(int, cpu)
		__string(file, file)
		__field(int, line)
		__string(func, func)
		__field(unsigned long, caller)
	),

	TP_fast_assign(
		__entry->cpu = cpu;
		__assign_str(file);
		__entry->line = line;
		__assign_str(func);
		__entry->caller = caller;
	),

	TP_printk("cpu=%d @%s:%d func=%s caller=%pS",
		__entry->cpu,
		__get_str(file),
		__entry->line,
		__get_str(func),
		(void *)(__entry->caller)
	)
);

DEFINE_EVENT(sched_rq_lock, sched_rq_lock_start,
	TP_PROTO(int cpu, const char *file, int line, const char *func, unsigned long caller),
	TP_ARGS(cpu, file, line, func, caller)
);

DEFINE_EVENT(sched_rq_lock, sched_rq_lock_end,
	TP_PROTO(int cpu, const char *file, int line, const char *func, unsigned long caller),
	TP_ARGS(cpu, file, line, func, caller)
);

DEFINE_EVENT(sched_rq_lock, sched_rq_unlock_start,
	TP_PROTO(int cpu, const char *file, int line, const char *func, unsigned long caller),
	TP_ARGS(cpu, file, line, func, caller)
);

DEFINE_EVENT(sched_rq_lock, sched_rq_unlock_end,
	TP_PROTO(int cpu, const char *file, int line, const char *func, unsigned long caller),
	TP_ARGS(cpu, file, line, func, caller)
);

#endif /* _SCHED_KNOB_TRACE_EVENT_H */

#undef TRACE_INCLUDE_PATH
#undef TRACE_INCLUDE_FILE

#define TRACE_INCLUDE_PATH .
#define TRACE_INCLUDE_FILE sched_knob_trace

#include <trace/define_trace.h>
