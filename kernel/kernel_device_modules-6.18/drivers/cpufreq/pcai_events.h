/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#undef TRACE_SYSTEM
#define TRACE_SYSTEM pcai_ctrl

#if !defined(_TRACE_PCAI_EVENTS_H) || defined(TRACE_HEADER_MULTI_READ)
#define _TRACE_PCAI_EVENTS_H

#include <linux/tracepoint.h>

TRACE_EVENT(pcai_ctrl,
	TP_PROTO(unsigned int cpu, unsigned int pcai_f, unsigned int pcai_s),
	TP_ARGS(cpu, pcai_f, pcai_s),

	TP_STRUCT__entry(
		__field(unsigned int, cpu)
		__field(unsigned int, pcai_f)
		__field(unsigned int, pcai_s)
	),
	TP_fast_assign(
		__entry->cpu = cpu;
		__entry->pcai_f = pcai_f;
		__entry->pcai_s = pcai_s;
	),
	TP_printk("cpu=%u f=%u s=%u",
		__entry->cpu,
		__entry->pcai_f,
		__entry->pcai_s)
);

#endif /* _TRACE_PCAI_EVENTS_H */

#undef TRACE_INCLUDE_FILE
#undef TRACE_INCLUDE_PATH
#define TRACE_INCLUDE_PATH .
#define TRACE_INCLUDE_FILE pcai_events

/* This part must be outside protection */
#include <trace/define_trace.h>
