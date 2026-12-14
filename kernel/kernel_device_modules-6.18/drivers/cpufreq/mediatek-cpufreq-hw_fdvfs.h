/* SPDX-License-Identifier: GPL-2.0
 *
 * Copyright (c) 2023 MediaTek Inc.
 */

#define FDVFS_MAGICNUM	0xABCD0001

enum FDVFS_REG_TYPE {
	FDVFS_REG,
	FDVFS_CCI_REG,
	FDVFS_SUPPORT,
};

bool is_fdvfs_support(void);
int check_fdvfs_support(void);
int cpufreq_fdvfs_switch(unsigned int target_f, unsigned int cpu_id);
int cpufreq_fdvfs_cci_switch(unsigned int target_f);
