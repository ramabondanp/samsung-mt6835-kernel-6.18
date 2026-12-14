/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2025 MediaTek Inc.
 */

#ifndef _SCHED_LOCK_MONITOR_H
#define _SCHED_LOCK_MONITOR_H

#include "sched_knob_trace.h"

#define DEBUG true

/* rq lock */
#ifdef DEBUG
#define eas_raw_spin_rq_lock(rq) do {                                                           \
	if (trace_sched_rq_lock_start_enabled())                                                \
		trace_sched_rq_lock_start(rq->cpu, __FILE__, __LINE__, __func__, _RET_IP_);     \
												\
	raw_spin_rq_lock(rq);                                                                   \
												\
	if (trace_sched_rq_lock_end_enabled())                                                  \
		trace_sched_rq_lock_end(rq->cpu, __FILE__, __LINE__, __func__, _RET_IP_);       \
} while (false)
#else // DEBUG
#define eas_raw_spin_rq_lock(rq) raw_spin_rq_lock(rq)
#endif // DEBUG

#ifdef DEBUG
#define eas_raw_spin_rq_unlock(rq) do {                                                         \
	if (trace_sched_rq_unlock_start_enabled())                                              \
		trace_sched_rq_unlock_start(rq->cpu, __FILE__, __LINE__, __func__, _RET_IP_);   \
												\
	raw_spin_rq_unlock(rq);                                                                 \
												\
	if (trace_sched_rq_unlock_end_enabled())                                                \
		trace_sched_rq_unlock_end(rq->cpu, __FILE__, __LINE__, __func__, _RET_IP_);     \
} while (false)
#else // DEBUG
#define eas_raw_spin_rq_unlock(rq) raw_spin_rq_unlock(rq)
#endif // DEBUG

#ifdef DEBUG
#define eas_rq_lock(rq, rq_flags) do {                                                          \
	if (trace_sched_rq_lock_start_enabled())                                                \
		trace_sched_rq_lock_start(rq->cpu, __FILE__, __LINE__, __func__, _RET_IP_);     \
												\
	rq_lock(rq, rq_flags);                                                                  \
												\
	if (trace_sched_rq_lock_end_enabled())                                                  \
		trace_sched_rq_lock_end(rq->cpu, __FILE__, __LINE__, __func__, _RET_IP_);       \
} while (false)
#else // DEBUG
#define eas_rq_lock(rq, rq_flags) rq_lock(rq, rq_flags)
#endif // DEBUG

#ifdef DEBUG
#define eas_rq_unlock(rq, rq_flags) do {                                                        \
	if (trace_sched_rq_unlock_start_enabled())                                              \
		trace_sched_rq_unlock_start(rq->cpu, __FILE__, __LINE__, __func__, _RET_IP_);   \
												\
	rq_unlock(rq, rq_flags);                                                                \
												\
	if (trace_sched_rq_unlock_end_enabled())                                                \
		trace_sched_rq_unlock_end(rq->cpu, __FILE__, __LINE__, __func__, _RET_IP_);     \
} while (false)
#else // DEBUG
#define eas_rq_unlock(rq, rq_flags) rq_unlock(rq, rq_flags)
#endif // DEBUG

/* rq lock with irq save */

#ifdef DEBUG
#define eas_raw_spin_rq_lock_irqsave(rq, rq_flags) do {                                         \
	if (trace_sched_rq_lock_start_enabled())                                                \
		trace_sched_rq_lock_start(rq->cpu, __FILE__, __LINE__, __func__, _RET_IP_);     \
												\
	raw_spin_rq_lock_irqsave(rq, rq_flags);                                                 \
												\
	if (trace_sched_rq_lock_end_enabled())                                                  \
		trace_sched_rq_lock_end(rq->cpu, __FILE__, __LINE__, __func__, _RET_IP_);       \
} while (false)
#else // DEBUG
#define eas_raw_spin_rq_lock_irqsave(rq, rq_flags) raw_spin_rq_lock_irqsave(rq, rq_flags)
#endif // DEBUG

#ifdef DEBUG
#define eas_raw_spin_rq_unlock_irqrestore(rq, rq_flags) do {                                    \
	if (trace_sched_rq_unlock_start_enabled())                                              \
		trace_sched_rq_unlock_start(rq->cpu, __FILE__, __LINE__, __func__, _RET_IP_);   \
												\
	raw_spin_rq_unlock_irqrestore(rq, rq_flags);                                            \
												\
	if (trace_sched_rq_unlock_end_enabled())                                                \
		trace_sched_rq_unlock_end(rq->cpu, __FILE__, __LINE__, __func__, _RET_IP_);     \
} while (false)
#else // DEBUG
#define eas_raw_spin_rq_unlock_irqrestore(rq, rq_flags) raw_spin_rq_unlock_irqrestore(rq, rq_flags)
#endif // DEBUG

#ifdef DEBUG
#define eas_rq_lock_irqsave(rq, rq_flags) do {                                                  \
	if (trace_sched_rq_lock_start_enabled())                                                \
		trace_sched_rq_lock_start(rq->cpu, __FILE__, __LINE__, __func__, _RET_IP_);     \
												\
	rq_lock_irqsave(rq, rq_flags);                                                          \
												\
	if (trace_sched_rq_lock_end_enabled())                                                  \
		trace_sched_rq_lock_end(rq->cpu, __FILE__, __LINE__, __func__, _RET_IP_);       \
} while (false)
#else // DEBUG
#define eas_rq_lock_irqsave(rq, rq_flags) rq_lock_irqsave(rq, rq_flags)
#endif // DEBUG

#ifdef DEBUG
#define eas_rq_unlock_irqrestore(rq, rq_flags) do {                                             \
	if (trace_sched_rq_unlock_start_enabled())                                              \
		trace_sched_rq_unlock_start(rq->cpu, __FILE__, __LINE__, __func__, _RET_IP_);   \
												\
	rq_unlock_irqrestore(rq, rq_flags);                                                     \
												\
	if (trace_sched_rq_unlock_end_enabled())                                                \
		trace_sched_rq_unlock_end(rq->cpu, __FILE__, __LINE__, __func__, _RET_IP_);     \
} while (false)
#else // DEBUG
#define eas_rq_unlock_irqrestore(rq, rq_flags) rq_unlock_irqrestore(rq, rq_flags)
#endif // DEBUG

/* double rq lock */

#ifdef DEBUG
#define eas_double_rq_lock(rq1, rq2) do {                                                       \
	if (trace_sched_rq_lock_start_enabled()) {                                              \
		trace_sched_rq_lock_start(rq1->cpu, __FILE__, __LINE__, __func__, _RET_IP_);    \
		trace_sched_rq_lock_start(rq2->cpu, __FILE__, __LINE__, __func__, _RET_IP_);    \
	}                                                                                       \
												\
	double_rq_lock(rq1, rq2);                                                               \
												\
	if (trace_sched_rq_lock_end_enabled()) {                                                \
		trace_sched_rq_lock_end(rq1->cpu, __FILE__, __LINE__, __func__, _RET_IP_);      \
		trace_sched_rq_lock_end(rq2->cpu, __FILE__, __LINE__, __func__, _RET_IP_);      \
	}                                                                                       \
} while(false)
#else // DEBUG
#define eas_double_rq_lock(rq1, rq2) double_rq_lock(rq1, rq2)
#endif // DEBUG

#ifdef DEBUG
#define eas_double_rq_unlock(rq1, rq2) do {                                                     \
	if (trace_sched_rq_unlock_start_enabled()) {                                            \
		trace_sched_rq_unlock_start(rq1->cpu, __FILE__, __LINE__, __func__, _RET_IP_);  \
		trace_sched_rq_unlock_start(rq2->cpu, __FILE__, __LINE__, __func__, _RET_IP_);  \
	}                                                                                       \
												\
	double_rq_unlock(rq1, rq2);                                                             \
												\
	if (trace_sched_rq_unlock_end_enabled()) {                                              \
		trace_sched_rq_unlock_end(rq1->cpu, __FILE__, __LINE__, __func__, _RET_IP_);    \
		trace_sched_rq_unlock_end(rq2->cpu, __FILE__, __LINE__, __func__, _RET_IP_);    \
	}                                                                                       \
} while(false)
#else // DEBUG
#define eas_double_rq_unlock(rq1, rq2) double_rq_unlock(rq1, rq2)
#endif // DEBUG

/* double rq lock with cpu pin */

#ifdef DEBUG
#define eas_double_lock_balance(rq1, rq2) do {                                                  \
	if (trace_sched_rq_lock_start_enabled()) {                                              \
		trace_sched_rq_lock_start(rq1->cpu, __FILE__, __LINE__, __func__, _RET_IP_);    \
		trace_sched_rq_lock_start(rq2->cpu, __FILE__, __LINE__, __func__, _RET_IP_);    \
	}                                                                                       \
												\
	double_lock_balance(rq1, rq2);                                                          \
												\
	if (trace_sched_rq_lock_end_enabled()) {                                                \
		trace_sched_rq_lock_end(rq1->cpu, __FILE__, __LINE__, __func__, _RET_IP_);      \
		trace_sched_rq_lock_end(rq2->cpu, __FILE__, __LINE__, __func__, _RET_IP_);      \
	}                                                                                       \
} while(false)
#else // DEBUG
#define eas_double_lock_balance(rq1, rq2) double_lock_balance(rq1, rq2)
#endif // DEBUG

#ifdef DEBUG
#define eas_double_unlock_balance(rq1, rq2) do {                                                \
	if (trace_sched_rq_unlock_start_enabled()) {                                            \
		trace_sched_rq_unlock_start(rq1->cpu, __FILE__, __LINE__, __func__, _RET_IP_);  \
		trace_sched_rq_unlock_start(rq2->cpu, __FILE__, __LINE__, __func__, _RET_IP_);  \
	}                                                                                       \
												\
	double_unlock_balance(rq1, rq2);                                                        \
												\
	if (trace_sched_rq_unlock_end_enabled()) {                                              \
		trace_sched_rq_unlock_end(rq1->cpu, __FILE__, __LINE__, __func__, _RET_IP_);    \
		trace_sched_rq_unlock_end(rq2->cpu, __FILE__, __LINE__, __func__, _RET_IP_);    \
	}                                                                                       \
} while(false)
#else // DEBUG
#define eas_double_unlock_balance(rq1, rq2) double_unlock_balance(rq1, rq2)
#endif // DEBUG

DEFINE_LOCK_GUARD_1(eas_rq_lock, struct rq,
		    eas_rq_lock(_T->lock, &_T->rf),
		    eas_rq_unlock(_T->lock, &_T->rf),
		    struct rq_flags rf)

#endif /* _SCHED_LOCK_MONITOR_H */
