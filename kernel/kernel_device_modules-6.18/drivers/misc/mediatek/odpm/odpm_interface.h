/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __ODPM_INTERFACE_H__
#define __ODPM_INTERFACE_H__

enum ODPM_RET_STA {
	ODPM_RET_SUCCESS		= 0x0,
	ODPM_RET_PLAT_ERR		= 0x1,
	ODPM_RET_ARGS_INVAL		= 0x2,
	ODPM_RET_KERN_INVAL		= 0x4,
	ODPM_RET_KERN_FAULT		= 0x8,
	ODPM_RET_DTS_ERR		= 0x10,
	ODPM_RET_SCMI_ERR		= 0x20,
	ODPM_RET_PROCFS_ERR		= 0x40,
	ODPM_RET_SIZE_ERR		= 0x80,
};

/* odpm interfaces for requesting rails energy data */
int odpm_get_is_enable(bool *is_enable);
int odpm_get_bucks_num(unsigned int *num);
int odpm_get_rails_num(unsigned int *num);
int odpm_get_buck_id(unsigned int rail_id, unsigned int *buck_id);
int odpm_get_buck_name(unsigned int buck_id, char **ret_name);
int odpm_get_rail_name(unsigned int rail_id, char **ret_name);
int odpm_sync_latest_data(void);
int odpm_get_rail_acc_energy(unsigned int rail_num,
			     unsigned long long *acc_energy,
			     unsigned long long *acc_time);

#endif /* __ODPM_INTERFACE_H__ */
