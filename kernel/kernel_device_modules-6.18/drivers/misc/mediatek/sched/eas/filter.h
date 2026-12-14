/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2025 MediaTek Inc.
 */

#ifndef _FILTER_H
#define _FILTER_H

struct per_cpu_stat {
	unsigned int irq_mon_log;
	unsigned int thread_irq_log;
	bool bypass_signal;
};

struct bypass_tracer {
	unsigned int cpuhp_teardown_cpu_on;
	struct per_cpu_stat __percpu *stat;
};

extern struct bypass_tracer irq_mon_bypass_tracer;

struct sched_tracepoint {
	const char *name;
	void *func;
	struct tracepoint *tp;
	bool probe;
	struct bypass_tracer *tracer;
};

extern struct sched_tracepoint sched_tracepoint_table[];

#define sched_tp_foreach(tbl, t) \
	for ((t) = (tbl); (t) && (t)->name != NULL; (t)++)

int sched_filter_init(void);
void sched_filter_exit(void);

#endif /* _FILTER_H */
