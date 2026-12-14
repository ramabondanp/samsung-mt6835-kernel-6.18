// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <asm-generic/errno-base.h>
#include <linux/types.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/types.h>
#include <linux/kthread.h>
#include <linux/wait.h>
#include "scp_aov_mbrain.h"

static struct task_struct *np_micro_kth;
static struct completion np_micro_cmp;

static int kth_get_scp_aov_mbrain_data(void *unused)
{
	uint32_t *shm_addr = NULL;
	size_t mem_size = 0;
	int ret = 0;
	np_micro_mbrain_cb np_micro_mbrain_cb = NULL;
	struct np_micro_mbrain *np_micro_mbrain = NULL;

	while(!kthread_should_stop()) {
		wait_for_completion_interruptible(&np_micro_cmp);

		/* get np_micro_mbrain from scp reserved mem */
		shm_addr = (uint32_t *)scp_get_reserve_mem_virt(SCP_NP_MICRO_MEM_ID);
		mem_size = scp_get_reserve_mem_size(SCP_NP_MICRO_MEM_ID);

		if (!shm_addr || mem_size < sizeof(struct np_micro_mbrain)) {
			pr_notice("[AOV MBRAIN] scp shm error detected [%p][%zu]\n",
				shm_addr, mem_size);
				return -EFAULT;
		}

		np_micro_mbrain = kmalloc(sizeof(struct np_micro_mbrain), GFP_KERNEL);
		if (np_micro_mbrain == NULL)
			return -ENOMEM;

		memset(np_micro_mbrain, 0, sizeof(struct np_micro_mbrain));
		memcpy(np_micro_mbrain, shm_addr, sizeof(struct np_micro_mbrain));

		/* mbrain side get np_micro_mbrain */
		np_micro_mbrain_cb = get_np_micro_mbrain_cb();
		if(np_micro_mbrain_cb) {
			ret = np_micro_mbrain_cb(np_micro_mbrain);
			if (ret)
				pr_notice("[AOV MBRAIN] get np_micro_mbrain failed\n");
		}

		if (np_micro_mbrain != NULL) {
			kfree(np_micro_mbrain);
			np_micro_mbrain = NULL;
		}

		reinit_completion(&np_micro_cmp);
	}

	return ret;
}

int scp_aov_mbrain_notify(void)
{
	complete(&np_micro_cmp);
	return 0;
}

int scp_aov_mbrain_report(struct npu_scp_ipi_param *param)
{
	if (!param)
		return -EINVAL;

	switch (param->act) {
	case NPU_SCP_MBRAIN_REPORT:
		scp_aov_mbrain_notify();
		break;
	default:
		pr_notice("%s Not supported act %d\n", __func__, param->act);
		break;
	}

	return 0;
}

int scp_aov_mbrain_init(void)
{
	init_completion(&np_micro_cmp);

	np_micro_kth = kthread_run(kth_get_scp_aov_mbrain_data, NULL, "scp_aov_mbrain_kth");
	if (IS_ERR(np_micro_kth)) {
		pr_err("%s failed to create kthread\n", __func__);
		return PTR_ERR(np_micro_kth);
	}

	return 0;
}

int scp_aov_mbrain_deinit(void)
{
	if (np_micro_kth != NULL)
		kthread_stop(np_micro_kth);

	return 0;
}
