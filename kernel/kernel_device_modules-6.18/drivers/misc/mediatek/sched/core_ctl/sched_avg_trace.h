/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2021 MediaTek Inc.
 */

#undef TRACE_SYSTEM
#define TRACE_SYSTEM sched_avg

#if !defined(_SCHED_AVG_TRACE_H) || defined(TRACE_HEADER_MULTI_READ)
#define _SCHED_AVG_TRACE_H

#include <linux/types.h>
#include <linux/tracepoint.h>

TRACE_EVENT(sched_avg_pelt_se_tp,
TP_PROTO(
int cpu,
int pid,
unsigned long util,
unsigned int uclamp_min,
int old_type,
int new_type,
unsigned short old_ot_from_uclamp,
unsigned short new_ot_from_uclamp),

TP_ARGS(cpu, pid, util, uclamp_min, old_type, new_type, old_ot_from_uclamp, new_ot_from_uclamp),

TP_STRUCT__entry(
__field(int, cpu)
__field(int, pid)
__field(unsigned long, util)
__field(unsigned int, uclamp_min)
__field(int, old_type)
__field(int, new_type)
__field(unsigned short, old_ot_from_uclamp)
__field(unsigned short, new_ot_from_uclamp)
),

TP_fast_assign(
__entry->cpu = cpu;
__entry->pid = pid;
__entry->util = util;
__entry->uclamp_min = uclamp_min;
__entry->old_type = old_type;
__entry->new_type = new_type;
__entry->old_ot_from_uclamp = old_ot_from_uclamp;
__entry->new_ot_from_uclamp = new_ot_from_uclamp;
),

TP_printk("cpu=%d, pid=%d, util=%lu, uclamp_min=%u, old_type=%d, new_type=%d, old_ot_from=%u, new_ot_from=%u",
__entry->cpu, __entry->pid, __entry->util, __entry->uclamp_min,
__entry->old_type, __entry->new_type,
__entry->old_ot_from_uclamp, __entry->new_ot_from_uclamp)
);

TRACE_EVENT(sched_avg_update_nr_over_thres_locked,
TP_PROTO(
u64 curr_time,
int pid,
int over_type,
int inc,
int cpu,
int nr_up,
int nr_dn),

TP_ARGS(curr_time, pid, over_type, inc, cpu, nr_up, nr_dn),

TP_STRUCT__entry(
__field(u64, curr_time)
__field(int, pid)
__field(int, over_type)
__field(int, inc)
__field(int, cpu)
__field(int, nr_up)
__field(int, nr_dn)
),

TP_fast_assign(
__entry->curr_time = curr_time;
__entry->pid = pid;
__entry->over_type = over_type;
__entry->inc = inc;
__entry->cpu = cpu;
__entry->nr_up = nr_up;
__entry->nr_dn = nr_dn;
),

TP_printk("time=%llu, pid=%d, ot=%d, inc=%d, cpu=%d, nr_up=%d nr_dn=%d",
__entry->curr_time, __entry->pid, __entry->over_type, __entry->inc, __entry->cpu,
__entry->nr_up, __entry->nr_dn)
);


#endif

#undef TRACE_INCLUDE_PATH
#define TRACE_INCLUDE_PATH core_ctl
#undef TRACE_INCLUDE_FILE
#define TRACE_INCLUDE_FILE sched_avg_trace
/* This part must be outside protection */
#include <trace/define_trace.h>
