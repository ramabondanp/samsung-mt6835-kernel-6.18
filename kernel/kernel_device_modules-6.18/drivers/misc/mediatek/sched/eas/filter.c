// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include <sched/sched.h>
#include <mt-plat/mtk_irq_mon.h>

#include "eas_trace.h"
#include "filter.h"

struct bypass_tracer irq_mon_bypass_tracer = {
	.cpuhp_teardown_cpu_on = 0,
};

static void csd_function_entry_cb(void *data, smp_call_func_t func, call_single_data_t *csd)
{
	struct task_struct *p, *t;
	unsigned int counter = 0, thread_irq_counter = 0;
	struct llist_node *llist = &csd->node.llist;
	struct bypass_tracer *tracer = (struct bypass_tracer *)data;
	struct per_cpu_stat *stat =  this_cpu_ptr(tracer->stat);
	char buf[20];

	if (!stat->irq_mon_log)
		return;

	if (snprintf(buf, sizeof(buf), "%ps", func) < 0)
		return;

	if (strncmp(buf, "sched_ttwu_pending", 18) != 0)
		return;

	llist_for_each_entry_safe(p, t, llist, wake_entry.llist) {
		counter++;
		if (strncmp(p->comm, "irq/", 4) == 0)
			thread_irq_counter++;
	}

	stat->thread_irq_log = ((thread_irq_counter) * 1280 > (counter) * 1024);
	if (tracer->cpuhp_teardown_cpu_on && stat->irq_mon_log && stat->thread_irq_log) {
		stat->bypass_signal = 1;
		irq_mon_skip_this_irq_long();
	}

	if (trace_sched_csd_function_entry_cb_enabled())
		trace_sched_csd_function_entry_cb(smp_processor_id(), buf, counter, thread_irq_counter,
			tracer->cpuhp_teardown_cpu_on, stat->irq_mon_log, stat->thread_irq_log, stat->bypass_signal);
}

static void probe_irq_handler_entry(void *data, int irq, struct irqaction *action)
{
	struct per_cpu_stat *stat = raw_cpu_ptr(((struct bypass_tracer *)data)->stat);

	stat->irq_mon_log = irq;
}

static void probe_irq_handler_exit(void *data, int irq, struct irqaction *action, int ret)
{
	struct per_cpu_stat *stat = raw_cpu_ptr(((struct bypass_tracer *)data)->stat);

	stat->irq_mon_log = 0;
	stat->bypass_signal = 0;
}

struct sched_tracepoint sched_tracepoint_table[] = {
	{.name = "irq_handler_entry", .func = probe_irq_handler_entry, .tracer = &irq_mon_bypass_tracer},
	{.name = "irq_handler_exit", .func = probe_irq_handler_exit, .tracer = &irq_mon_bypass_tracer},
	{.name = "csd_function_entry", .func = csd_function_entry_cb, .tracer = &irq_mon_bypass_tracer},
	{.name = NULL, .func = NULL},
};

static void lookup_tracepoints(struct tracepoint *tp, void *priv)
{
	struct sched_tracepoint *sched_tables;

	if (!tp || !tp->name)
		return;

	sched_tables = (struct sched_tracepoint *)priv;

	for (; sched_tables->name != NULL; sched_tables++) {
		if (!strcmp(sched_tables->name, tp->name)) {
			sched_tables->tp = tp;
			pr_info("found tp: %s,%pS\n", sched_tables->name, tp);
			break;
		}
	}
}

static int cpuhp_ap_startup_cb(unsigned int cpu)
{
	irq_mon_bypass_tracer.cpuhp_teardown_cpu_on = 0;

	return 0;
}

static int cpuhp_ap_teardown_cb(unsigned int cpu)
{
	irq_mon_bypass_tracer.cpuhp_teardown_cpu_on = 1;

	return 0;
}

static int cpuhp_bp_startup_cb(unsigned int cpu)
{
	irq_mon_bypass_tracer.cpuhp_teardown_cpu_on = 1;

	return 0;
}

static int cpuhp_bp_teardown_cb(unsigned int cpu)
{
	irq_mon_bypass_tracer.cpuhp_teardown_cpu_on = 0;

	return 0;
}

int sched_filter_init(void)
{
	int ret = 0;
	struct sched_tracepoint *t;
	int hpstate_ap_online, hpstate_bp_prepare;

	for_each_kernel_tracepoint(lookup_tracepoints,  (void *) sched_tracepoint_table);
	irq_mon_bypass_tracer.stat = alloc_percpu(struct per_cpu_stat);
	if (!irq_mon_bypass_tracer.stat) {
		pr_info("Failed to allocate per-cpu stat\n");
		ret = -ENOMEM;
		goto err;
	}

	sched_tp_foreach(sched_tracepoint_table, t)
	{
		if (!t->tp) {
			pr_info("register %s failed!\n", t->name);
			continue;
		}
		ret = tracepoint_probe_register(t->tp, t->func,  (void *)t->tracer);
		if (ret)
			pr_info("register %s failed!\n", t->name);
		pr_info("register %s succeeded!\n", t->name);
	}

	hpstate_ap_online = cpuhp_setup_state_nocalls(CPUHP_AP_ONLINE_DYN, "sched/AP:ONLINE_DYN",
						cpuhp_ap_startup_cb, cpuhp_ap_teardown_cb);
	if (hpstate_ap_online == -ENOSPC) {
		pr_info("fail to setup cpuhp_ap_online!\n");
		ret = -ENOSPC;
		goto fail;
	}

	hpstate_bp_prepare = cpuhp_setup_state_nocalls(CPUHP_BP_PREPARE_DYN, "sched/BP:PREPARE_DYN",
						cpuhp_bp_startup_cb, cpuhp_bp_teardown_cb);
	if (hpstate_bp_prepare == -ENOSPC) {
		pr_info("fail to setup cpuhp_bp_prepare!\n");
		cpuhp_remove_state(hpstate_ap_online);
		ret = -ENOSPC;
		goto fail;
	}

	return 0;
fail:
	free_percpu(irq_mon_bypass_tracer.stat);
	irq_mon_bypass_tracer.stat = NULL;
err:
	return ret;
}

void sched_filter_exit(void)
{
	if (irq_mon_bypass_tracer.stat) {
		free_percpu(irq_mon_bypass_tracer.stat);
		irq_mon_bypass_tracer.stat = NULL;
	}
}
