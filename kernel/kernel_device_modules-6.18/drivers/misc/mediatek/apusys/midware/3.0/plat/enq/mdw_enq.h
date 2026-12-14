/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#ifndef __MTK_APUENQ_H__
#define __MTK_APUENQ_H__

#include <linux/types.h>
#include "mdw_rv.h"

/* enq cmd id */
#define MDW_CMD_ENQ_IDR_MIN (1)
#define MDW_CMD_ENQ_IDR_MAX (8192)

struct mdw_cmd_enq_apu_tbl {
	/* list to mdev */
	struct list_head enq_apu_node;

	/* enq apu cmd info */
	struct mdw_rv_cmd *rc;
	uint64_t enq_id;
	pid_t pid;
};

#endif
