/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#ifndef __CONNFEM_SUBSYS_CFG_H__
#define __CONNFEM_SUBSYS_CFG_H__

#include <linux/firmware.h>

/*******************************************************************************
 *				M A C R O S
 ******************************************************************************/
#define CFM_ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))

/*******************************************************************************
 *			    D A T A   T Y P E S
 ******************************************************************************/
enum cfm_module_cfg {
	MOD_TXPWR = 0,
	MOD_TXCAL,
	MOD_NUM
};

struct connfem_mod_ops {
	const char *path;
	int (*parser)(
		const struct connfem_sku *sku,
		const struct firmware *data,
		connfem_mod_cb cb);
};

/*******************************************************************************
 *			    P U B L I C   D A T A
 ******************************************************************************/
extern const struct connfem_mod_ops mod_list[MOD_NUM];

/*******************************************************************************
 *			      F U N C T I O N S
 ******************************************************************************/

#endif /* __CONNFEM_SUBSYS_CFG_H__ */
