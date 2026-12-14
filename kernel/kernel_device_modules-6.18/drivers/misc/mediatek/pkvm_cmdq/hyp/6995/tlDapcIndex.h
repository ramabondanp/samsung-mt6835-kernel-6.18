/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#ifndef __TLDAPC_INDEX_H__
#define __TLDAPC_INDEX_H__

// #include "tlApisec.h"

#define PLATFORM_TAG			"<6><8><5><5>"
#define DEVAPC_HAL_SUPPORT

/* Register definition for CMDQ usage */
#define DEVAPC_MMINFRA_AO_SYS0_BASE	0x30050000
#define DEVAPC_MMINFRA_AO_SYS1_BASE	0x30051000
#define DEVAPC_MMINFRA_AO_SYS2_BASE	0x30052000
#define DEVAPC_MMINFRA_AO_SYS3_BASE	0x30053000

/* Slave Type */
#define SLAVE_TYPE_PREFIX_INFRA_SYS1	(0)
#define SLAVE_TYPE_PREFIX_INFRA_SYS2	(255)
#define SLAVE_TYPE_PREFIX_INFRA_SYS3	(511)
#define SLAVE_TYPE_PREFIX_INFRA_SYS4	(767)

/* MM slaves' config index */

/* SYS1 */
#define DAPC_INDEX_IMG_APB_S_1		(286) /* 0x34100000 */
#define DAPC_INDEX_IMG_APB_S_7		(292) /* 0x34200000 */
#define DAPC_INDEX_IMG_APB_S_16		(301) /* 0x34300000 */
#define DAPC_INDEX_IMG_APB_S_21		(306) /* 0x34500000 */
#define DAPC_INDEX_IMG_APB_S_33		(318) /* 0x34600000 */
#define DAPC_INDEX_IMG_APB_S_49		(334) /* 0x34700000 */
#define DAPC_INDEX_IMG_APB_S_56		(341) /* 0x34800000 */

#endif // __TLDAPC_INDEX_H__
