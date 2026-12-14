// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include <mbraink_ioctl_struct_def.h>
#include <mbraink_modules_ops_def.h>
#include <bridge/mbraink_bridge_conninfra.h>
#include "mbraink_v6995_conninfra.h"

#define GET_CONNINFRA_SLEEP_DATA_MAX_LOOP	10
void mbraink_v6995_get_conninfra_sleep_data(u32 *conninfra_sleep_buffer);
void mbraink_v6995_get_conninfra_sleep_data(u32 *conninfra_sleep_buffer)
{
	enum conninfra2mbr_status ret;
	u32 sleep_data[MAX_CONNINFRA_SLEEP_DATA_LENGTH];
	int loop = 0;

	do {
		loop++;

		memset(&sleep_data, 0, sizeof(sleep_data));

		ret = mbraink_bridge_conninfra_get_sleep_data(MBR2CONNINFRA_TEST, sleep_data, sizeof(sleep_data));
		if (ret == CONNINFRA2MBR_FAIL)
			break;

		if (ret == CONNINFRA2MBR_NOT_DONE)
			continue;

		if (ret == CONNINFRA2MBR_DONE) {
			memcpy(conninfra_sleep_buffer, sleep_data, sizeof(sleep_data));
			break;
		}

	} while (loop < GET_CONNINFRA_SLEEP_DATA_MAX_LOOP);
}

static struct mbraink_conninfra_ops mbraink_v6995_conninfra_ops = {
	.get_conninfra_sleep_data = mbraink_v6995_get_conninfra_sleep_data,
};

int mbraink_v6995_conninfra_init(void)
{
	int ret = 0;

	ret = register_mbraink_conninfra_ops(&mbraink_v6995_conninfra_ops);

	return ret;
}

int mbraink_v6995_conninfra_deinit(void)
{
	unregister_mbraink_conninfra_ops();

	return 0;
}


