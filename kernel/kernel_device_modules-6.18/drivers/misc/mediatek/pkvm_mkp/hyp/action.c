// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include <asm/kvm_pkvm_module.h>
#include "action.h"
#include "handle.h"
#include "policy.h"
#include <nvhe/spinlock.h>
#include "pkvm_mkp_printk.h"

/* #define ENABLE_UNIT_TEST */

/* Threshold of warning count */
#define MAX_WARNING_COUNT	(3)

static hyp_spinlock_t polvio_lock __cacheline_aligned;
static u32 policy_violations[MKP_POLICY_NR];
static int start_actions;

/* Check whether it exceeds the threshold and update the count of warning */
static bool exceed_warning_threshold(u32 policy)
{
	bool exceeded = false;

	hyp_spin_lock(&polvio_lock);

	policy_violations[policy]++;
	exceeded = (policy_violations[policy] > MAX_WARNING_COUNT);

	hyp_spin_unlock(&polvio_lock);

	return exceeded;
}

/*
 * This will trigger a data abort expected to be trapped to
 * mkp_sync_handler which will then inject a data abort to lower EL.
 */
#if !defined(ENABLE_UNIT_TEST)
noinline static void __do_action_panic(void)
{
	u64 val = MKPPANIC_MAGIC;	/* mkppanic */

	asm volatile (
"	mov x1, #0\n"
"	str %0, [x1]\n"
	:
	: "r" (val)
	: "x1", "cc");
}
#endif

void do_action_panic(const char *func, int ln)
{
	if (start_actions == 0)
		return;

	module_ops->puts("(OOPS for PANIC) violation at:");
	module_ops->puts(func);
	module_ops->putx64(ln);
#if !defined(ENABLE_UNIT_TEST)
	__do_action_panic();
#endif
}

/* Caller needs to keep the count in a function static variable */
void do_action_warning(u32 *warn_cnt, const char *func, int ln)
{
	if (start_actions == 0)
		return;

	*warn_cnt = *warn_cnt + 1;
	if (*warn_cnt > MAX_WARNING_COUNT) {

		module_ops->puts("(OOPS for WARNING) violation at:");
		module_ops->puts(func);
		module_ops->putx64(ln);

#if !defined(ENABLE_UNIT_TEST)
		__do_action_panic();
#endif
	} else {
		module_ops->puts("(WARNING) violation at:");
		module_ops->puts(func);
		module_ops->putx64(ln);
	}
}

/* Do action according to ipa */
bool do_action_panic_ipa(u64 ipa, bool trigger_panic)
{
	u32 policy;
	u32 policy_char_action;
	bool ret = false;

	if (start_actions == 0)
		return ret;

	/*  Which policy the ipa belongs to */
	policy = query_policy_from_ipa(ipa);

	/* Identify actions */
	policy_char_action = get_policy_characteristic(policy) & ACTION_BITS;
	switch (policy_char_action) {
	case ACTION_PANIC:
		ret = true;
		break;
	case ACTION_WARNING:
		ret = exceed_warning_threshold(policy);
		fallthrough;
	case ACTION_NOTIFICATION:
		MOD_PUTS_V2("Violation on:", ipa, policy);
		break;
	default:
		ret = false;
		break;
	}

	/* Trigger panic actively */
	if (ret && trigger_panic) {
#if !defined(ENABLE_UNIT_TEST)
		__do_action_panic();
#else
		module_ops->puts("trigger panic!");
#endif
	}

	/* Leave the panic to the caller */
	return ret;
}

/* Do corresponding policy action */
void do_policy_action(enum mkp_policy_id policy, const char *func, int ln)
{
	u32 policy_char_action;
	bool ret = false;

	if (start_actions == 0)
		return;

	/* Identify actions */
	policy_char_action = get_policy_characteristic(policy) & ACTION_BITS;
	switch (policy_char_action) {
	case ACTION_PANIC:
		ret = true;
		break;
	case ACTION_WARNING:
		ret = exceed_warning_threshold(policy);
		fallthrough;
	case ACTION_NOTIFICATION:
	default:
		break;
	}

	/* OOPS or not */
	if (ret) {
		module_ops->puts(func);
		module_ops->putx64(ln);
#if !defined(ENABLE_UNIT_TEST)
		__do_action_panic();
#endif
	} else {
		module_ops->puts(func);
		module_ops->putx64(ln);
	}
}

#if defined(ENABLE_UNIT_TEST)
static inline u32 get_policy_violation_cnt(u32 policy)
{
	u32 cnt;

	hyp_spin_lock(&polvio_lock);
	cnt = policy_violations[policy];
	hyp_spin_unlock(&polvio_lock);

	return cnt;
}

static void test_action(void)
{
	static u32 warn_cnt;
	int err_line = __LINE__;

	do_action_warning(&warn_cnt, __func__, __LINE__);
	if (warn_cnt != 1) {
		err_line = __LINE__;
		goto fail;
	}

	do_action_panic(__func__, __LINE__);

	do_policy_action(MKP_POLICY_KERNEL_CODE, __func__, __LINE__);
	if (get_policy_violation_cnt(MKP_POLICY_KERNEL_CODE) != 1) {
		err_line = __LINE__;
		goto fail;
	}

	do_action_warning(&warn_cnt, __func__, __LINE__);
	if (warn_cnt != 2) {
		err_line = __LINE__;
		goto fail;
	}

	do_action_panic(__func__, __LINE__);

	do_policy_action(MKP_POLICY_KERNEL_CODE, __func__, __LINE__);
	if (get_policy_violation_cnt(MKP_POLICY_KERNEL_CODE) != 2) {
		err_line = __LINE__;
		goto fail;
	}

	do_action_warning(&warn_cnt, __func__, __LINE__);
	do_action_warning(&warn_cnt, __func__, __LINE__);
	if (warn_cnt != 4) {
		err_line = __LINE__;
		goto fail;
	}

	do_action_panic(__func__, __LINE__);

	do_policy_action(MKP_POLICY_KERNEL_CODE, __func__, __LINE__);
	do_policy_action(MKP_POLICY_KERNEL_CODE, __func__, __LINE__);
	if (get_policy_violation_cnt(MKP_POLICY_KERNEL_CODE) != 4) {
		err_line = __LINE__;
		goto fail;
	}

	module_ops->puts("test success");
	return;
fail:
	module_ops->puts("test fail at:");
	module_ops->putx64(err_line);
}
#endif

/* Initialize data structure for policy actions */
void initialize_policy_action(void)
{
	int i;

	/* Initialize the count to 1 */
	for (i = 0; i < MKP_POLICY_NR; i++)
		policy_violations[i] = 0;

	/* Initialize global lock explicitly */
	hyp_spin_lock_init(&polvio_lock);

	/* After this, do_action_xx takes effect */
	start_actions = 1;

#if defined(ENABLE_UNIT_TEST)
	test_action();
#endif
}
