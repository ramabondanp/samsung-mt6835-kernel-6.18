/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef MBRAINK_BRIDGE_CONNINFRA_H
#define MBRAINK_BRIDGE_CONNINFRA_H

#include <linux/types.h>

enum conninfra2mbr_status {
	CONNINFRA2MBR_NOT_SUPPORT,
	CONNINFRA2MBR_FAIL,
	CONNINFRA2MBR_NOT_DONE,
	CONNINFRA2MBR_DONE,
};

enum mbr2conninfra_reason {
	MBR2CONNINFRA_TEST,
	MBR2CONNINFRA_PERIODIC,
	MBR2CONNINFRA_AP_RESUME,
};

struct mbraink2conninfra_ops {
	enum conninfra2mbr_status (*get_sleep_data)(enum mbr2conninfra_reason reason,
					u32 *sleep_data, size_t dest_size);
};

void mbraink_bridge_conninfra_init(void);
void mbraink_bridge_conninfra_deinit(void);
void register_conninfra2mbraink_ops(struct mbraink2conninfra_ops *ops);
void unregister_conninfra2mbraink_ops(void);
enum conninfra2mbr_status mbraink_bridge_conninfra_get_sleep_data(enum mbr2conninfra_reason reason,
						u32 *sleep_data, size_t dest_size);


#endif /*MBRAINK_BRIDGE_CONNINFRA_H*/
