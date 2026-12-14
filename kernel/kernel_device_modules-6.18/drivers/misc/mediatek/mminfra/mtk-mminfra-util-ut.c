// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 * Author: Kenny Liu <kenny.liu@mediatek.com>
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/random.h>
#include <linux/sched/clock.h>
#include <linux/kthread.h>
#include <linux/delay.h>
#include <linux/spinlock.h>
#include "mtk-mminfra-util.h"

/* Unit test for mtk-mminfra-util */

/* Test case 1: Test invalid input for pwr/type */
static int mminfra_util_ut_invalid_input(const char *val, const struct kernel_param *kp)
{
	int ret;
	unsigned int test_case, arg0;

	ret = sscanf(val, "%u %u", &test_case, &arg0);
	if (ret != 2) {
		pr_notice("%s: invalid input: %s, result(%d)\n", __func__, val, ret);
		return -EINVAL;
	}

	pr_notice("%s: input: %s\n", __func__, val);

	switch (test_case) {
	case 0: /* Test invalid mm_pwr */
		pr_notice("%s: Test invalid mm_pwr(%u)\n", __func__, arg0);
		ret = mtk_mminfra_on_off(true, arg0, MM_TYPE_MMINFRA_DBG);
		if (ret == -EINVAL)
			pr_notice("%s: Test case(%d) pass - invalid mm_pwr correctly detected\n",
				__func__, test_case);
		else
			pr_notice("%s: Test case(%d) fail - invalid mm_pwr not detected, ret=%d\n",
				__func__, test_case, ret);
		break;

	case 1: /* Test invalid mm_type */
		pr_notice("%s: Test invalid mm_type(%u)\n", __func__, arg0);
		ret = mtk_mminfra_on_off(true, MM_PWR_MM_2, arg0);
		if (ret == -EINVAL)
			pr_notice("%s: Test case(%d) pass - invalid mm_type correctly detected\n",
				__func__, test_case);
		else
			pr_notice("%s: Test case(%d) fail - invalid mm_type not detected, ret=%d\n",
				__func__, test_case, ret);
		break;

	default:
		pr_notice("%s: wrong test_case(%d)\n", __func__, test_case);
		break;
	}

	return 0;
}

/* Test case 2: Test concurrent power operations */
struct concurrent_test_param {
	u32 mm_pwr;
	u32 mm_type;
	u32 iterations;
	u32 delay_ms;
	atomic_t *thread_count;
	int result;
};
/* Test Result Codes */
enum mminfra_test_result {
	MMINFRA_TEST_PASS = 0,
	MMINFRA_TEST_FAIL = -1,
};

static struct task_struct *concurrent_threads[4];
static struct concurrent_test_param thread_params[4];

static void random_usleep(unsigned int min_us, unsigned int max_us)
{
    unsigned int range = max_us - min_us;
    unsigned int rand_us = min_us;

    if (range > 0) {
        rand_us += get_random_u32() % (range + 1);
    }
    usleep_range(rand_us, rand_us + 10);
}

static int concurrent_power_thread(void *data)
{
	struct concurrent_test_param *param = (struct concurrent_test_param *)data;
	int ret, i;

	pr_notice("%s: Thread started - mm_pwr=%u, mm_type=%u, iterations=%u, delay=%u\n",
		__func__, param->mm_pwr, param->mm_type,
		param->iterations, param->delay_ms);

	for (i = 0; i < param->iterations; i++) {
		ret = mtk_mminfra_on_off(true, param->mm_pwr, param->mm_type);
		if (ret) {
			pr_notice("%s: mtk_mminfra_on_off on failed at iteration %u, ret=%d\n",
				__func__, i, ret);
			param->result = MMINFRA_TEST_FAIL;
		}

		if (param->delay_ms)
			random_usleep(0, param->delay_ms * 1000);

		ret = mtk_mminfra_on_off(false, param->mm_pwr, param->mm_type);
		if (ret) {
			pr_notice("%s: mtk_mminfra_on_off off failed at iteration %u, ret=%d\n",
				__func__, i, ret);
			param->result = MMINFRA_TEST_FAIL;
		}

		if (param->delay_ms)
			random_usleep(0, param->delay_ms * 1000);
	}

	atomic_dec(param->thread_count);
	pr_notice("%s: Thread completed - mm_pwr=%u, mm_type=%u, iterations=%u thread_cnt=%u\n",
			__func__, param->mm_pwr, param->mm_type, param->iterations,
			atomic_read(param->thread_count));

	return 0;
}

/**
 * mminfra_test_wait_for_completion - Waits for all worker threads to finish.
 * @thread_count: Pointer to atomic variable tracking active threads.
 * @timeout_ms: Timeout in milliseconds.
 */
static int mminfra_test_wait_for_completion(atomic_t *thread_count, unsigned long timeout_ms)
{
	unsigned long timeout = msecs_to_jiffies(timeout_ms);
	unsigned long start = jiffies;

	/* 等待 thread_count 歸零，表示所有 worker thread 都已結束 */
	while (atomic_read(thread_count) > 0) {
		if (time_after(jiffies, start + timeout)) {
			return -1; // timeout
		}
		msleep(10); // 避免 busy-wait
	}
	return 0;
}

static int mminfra_util_ut_concurrent(const char *val, const struct kernel_param *kp)
{
	int ret, i;
	unsigned int test_case, arg0, arg1;
	atomic_t thread_count;

	ret = sscanf(val, "%u %u %u", &test_case, &arg0, &arg1);
	if (ret != 3) {
		pr_notice("%s: invalid input: %s, result(%d)\n", __func__, val, ret);
		return -EINVAL;
	}

	pr_notice("%s: input: %s\n", __func__, val);
	switch (test_case) {
	case 0: /* Start concurrent test with arg0=threads, arg1=iterations */
		pr_notice("%s: Start concurrent test with %u threads, %u iterations\n",
			__func__, arg0, arg1);
		atomic_set(&thread_count, arg0);
		/* Initialize thread parameters */
		for (i = 0; i < arg0; i++) {
			thread_params[i].mm_pwr = MM_PWR_MM_2;
			thread_params[i].mm_type = MM_TYPE_MMINFRA_DBG;
			thread_params[i].iterations = arg1;
			thread_params[i].thread_count = &thread_count;
			thread_params[i].delay_ms = 5; /* delay between operations */
			thread_params[i].result = MMINFRA_TEST_PASS;

			concurrent_threads[i] = kthread_run(concurrent_power_thread,
				&thread_params[i], "mminfra_test_%d", i);

			if (IS_ERR(concurrent_threads[i])) {
				pr_notice("%s: Failed to create test thread %d\n", __func__, i);
				concurrent_threads[i] = NULL;
			}
		}

		/* Wait for all threads to complete */
		ret = mminfra_test_wait_for_completion(&thread_count, 30000); /* 30 second timeout */
		if (ret != 0) {
			pr_notice("%s: Threads did not complete within timeout\n", __func__);
			ret = MMINFRA_TEST_FAIL;
		}
		/* Check results from all threads */
		for (i = 0; i < arg0; i++) {
			if (thread_params[i].result != MMINFRA_TEST_PASS) {
				pr_notice("%s: Thread %d failed with result %d\n", __func__, i,
							thread_params[i].result);
				ret = MMINFRA_TEST_FAIL;
			}
		}
		/* Clean up any remaining threads */
		for (i = 0; i < arg0; i++) {
			if (!IS_ERR_OR_NULL(concurrent_threads[i])) {
				kthread_stop(concurrent_threads[i]);
			}
		}
		if (ret == MMINFRA_TEST_PASS)
			pr_notice("%s: successfully\n", __func__);
		else
			pr_notice("%s: fail\n", __func__);

		break;

	case 1: /* Check power status after concurrent test */
#if IS_ENABLED(CONFIG_MTK_MMINFRA)
		pr_notice("%s: Check power status\n", __func__);
		mtk_mminfra_all_power_debug();
#endif
		break;

	default:
		pr_notice("%s: wrong test_case(%d)\n", __func__, test_case);
		break;
	}

	return 0;
}

/* Register kernel parameters for unit tests */
static const struct kernel_param_ops mminfra_util_ut_invalid_input_ops = {
	.set = mminfra_util_ut_invalid_input,
};
module_param_cb(mminfra_util_ut_invalid_input, &mminfra_util_ut_invalid_input_ops, NULL, 0644);
MODULE_PARM_DESC(mminfra_util_ut_invalid_input, "mminfra util ut for invalid input");

static const struct kernel_param_ops mminfra_util_ut_concurrent_ops = {
	.set = mminfra_util_ut_concurrent,
};
module_param_cb(mminfra_util_ut_concurrent, &mminfra_util_ut_concurrent_ops, NULL, 0644);
MODULE_PARM_DESC(mminfra_util_ut_concurrent, "mminfra util ut for concurrent operations");

static int __init mtk_mminfra_util_ut_init(void)
{
	pr_notice("%s done\n", __func__);

	return 0;
}

static void __exit mtk_mminfra_util_ut_exit(void)
{
	pr_notice("%s done\n", __func__);
}

module_init(mtk_mminfra_util_ut_init);
module_exit(mtk_mminfra_util_ut_exit);
MODULE_DESCRIPTION("MTK MMInfra util ut driver");
MODULE_AUTHOR("Kenny Liu<kenny.liu@mediatek.com>");
MODULE_LICENSE("GPL");
