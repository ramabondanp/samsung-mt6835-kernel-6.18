/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#undef TRACE_SYSTEM
#define TRACE_SYSTEM mtk_hw_power_throttling

#if !defined(_TRACE_MTK_HW_POWER_THROTTLING_H) || defined(TRACE_HEADER_MULTI_READ)
#define _TRACE_MTK_HW_POWER_THROTTLING_H

#include <linux/tracepoint.h>
#include <linux/types.h>

TRACE_EVENT(hpt_level_event,
	TP_PROTO(unsigned int hpt_level, unsigned int cnt, unsigned int dur),
	TP_ARGS(hpt_level, cnt, dur),

	TP_STRUCT__entry(
		__field(unsigned int, hpt_level)
		__field(unsigned int, cnt)
		__field(unsigned int, dur)
	),

	TP_fast_assign(
		__entry->hpt_level = hpt_level;
		__entry->cnt = cnt;
		__entry->dur = dur;
	),

	TP_printk("hpt_level[%u]: cnt[%u], dur[%u]",
		__entry->hpt_level,
		__entry->cnt,
		__entry->dur)
);

TRACE_EVENT(hpt_ctrl_status_event,
	TP_PROTO(unsigned int hpt_ctrl, unsigned int hpt_status),
	TP_ARGS(hpt_ctrl, hpt_status),

	TP_STRUCT__entry(
		__field(unsigned int, hpt_ctrl)
		__field(unsigned int, hpt_status)
	),

	TP_fast_assign(
		__entry->hpt_ctrl = hpt_ctrl;
		__entry->hpt_status = hpt_status;
	),

	TP_printk("hpt_ctrl: 0x%x, hpt_status: 0x%x",
		__entry->hpt_ctrl,
		__entry->hpt_status)
);

#endif /* _TRACE_MTK_HW_POWER_THROTTLING_H */

#undef TRACE_INCLUDE_PATH
#define TRACE_INCLUDE_PATH .
#undef TRACE_INCLUDE_FILE
#define TRACE_INCLUDE_FILE mtk_hw_power_throttling_trace

#include <trace/define_trace.h>
