/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2025 MediaTek Inc.
 */
#undef TRACE_SYSTEM
#define TRACE_SYSTEM bootprof

#if !defined(_TRACE_BOOT_PERF_H) || defined(TRACE_HEADER_MULTI_READ)
#define _TRACE_BOOT_PERF_H

#include <linux/tracepoint.h>

TRACE_EVENT(boot_perf_info,

	TP_PROTO(const char *buf),

	TP_ARGS(buf),

	TP_STRUCT__entry(
		__string(buf, buf)
	),

	TP_fast_assign(
		__assign_str(buf);
	),

	TP_printk("%s", __get_str(buf))
);

#endif /* _TRACE_BOOT_PERF_H */

#undef TRACE_INCLUDE_PATH
#define TRACE_INCLUDE_PATH .
#undef TRACE_INCLUDE_FILE
#define TRACE_INCLUDE_FILE boot_perf_trace

/* This part must be outside protection */
#include <trace/define_trace.h>
