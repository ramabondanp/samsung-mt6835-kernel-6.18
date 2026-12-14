/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#undef TRACE_SYSTEM
#define TRACE_SYSTEM lpm_retention_trace_event

#if !defined(_LPM_RETENTION_TRACE_EVENT_H) || defined(TRACE_HEADER_MULTI_READ)
#define _LPM_RETENTION_TRACE_EVENT_H

#include <linux/tracepoint.h>

TRACE_EVENT(retention,
	TP_PROTO(int cpu, bool enabled),
	TP_ARGS(cpu, enabled),
	TP_STRUCT__entry(
		__field(int, cpu)
		__field(bool, enabled)
	),
	TP_fast_assign(
		__entry->cpu = cpu;
		__entry->enabled = enabled;
	),
	TP_printk("cpu=%d, enabled=%u", __entry->cpu, __entry->enabled)
);

TRACE_EVENT(reten_status,
	TP_PROTO(int cpu, char *gov, bool reten_enable, uint32_t flow, uint64_t idle_duration),

	TP_ARGS(cpu, gov, reten_enable, flow, idle_duration),

	TP_STRUCT__entry(
		__field(int, cpu)
		__string(gov, gov)
		__field(bool, reten_enable)
		__field(uint32_t, flow)
		__field(uint64_t, idle_duration)
	),

	TP_fast_assign(
		__entry->cpu = cpu;
		__assign_str(gov);
		__entry->reten_enable = reten_enable;
		__entry->flow = flow;
		__entry->idle_duration = idle_duration;
	),

	TP_printk("cpu=%d, gov=%s, reten_enabled=%u, flow=0x%x, idle_duration=%llu",
		   __entry->cpu, __get_str(gov), __entry->reten_enable, __entry->flow, __entry->idle_duration)
);
#endif /* _TRACE_MTK_POLICY_H */

#undef TRACE_INCLUDE_PATH
#define TRACE_INCLUDE_PATH .

#undef TRACE_INCLUDE_FILE
#define TRACE_INCLUDE_FILE lpm_retention_trace_event

/* This part must be outside protection */
#include <trace/define_trace.h>
