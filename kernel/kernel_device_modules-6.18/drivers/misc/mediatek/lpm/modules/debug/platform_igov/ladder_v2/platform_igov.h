/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */


#ifndef __PLATFORM_IGOV_H__
#define __PLATFORM_IGOV_H__

/* IDLE_GOVERNOR_BINNING MAX */
#define IGOV_RESIDENCY_BIN_MAX              (2)

/* dispatcher control and sel type */
#define IGOV_SMC_CTRL_MASK                  (0xFFU)
#define IGOV_SMC_CTRL_CMD_SHIFT             (0)
#define IGOV_SMC_CTRL_PARM_SHIFT            (8)

#define IGOV_SMC_USER_SEL_MASK              (0xFFU)
#define IGOV_SMC_USER_SEL_TYPE_SHIFT        (0)
#define IGOV_SMC_USER_SEL_PARM_SHIFT        (8)

enum platform_igov_smc_ctrl_type {
	IGOV_SMC_SW_CTRL_MODE,
	IGOV_SMC_ENABLE,
	IGOV_SMC_FORCE_ENABLE,
	IGOV_SMC_DEBUG_MODE,
	IGOV_SMC_CONFIG_LOCK,
	IGOV_SMC_DEBUG_LATCH,
	IGOV_SMC_DEBUG_RESET,
	IGOV_SMC_DEBUG_DUMP_SEL,
	IGOV_SMC_SW_RESET,
	IGOV_SMC_REINIT,
};

enum platform_igov_smc_config_sel_type {
	IGOV_SMC_SEL_CON_INVALID = 0,
	IGOV_SMC_SEL_CON_RESIDENCY,
	IGOV_SMC_SEL_CON_BINNING,
	IGOV_SMC_SEL_CON_THRESHOLD,
	IGOV_SMC_SEL_CON_RESOURCE,
	IGOV_SMC_SEL_CON_DISABLE,
	IGOV_SMC_SEL_CON_FORCEREQ,
	IGOV_SMC_SEL_CON_MONITOR,
};

enum platform_igov_smc_monitor_sel_type {
	IGOV_SMC_SEL_MON_INVALID = 0,
	IGOV_SMC_SEL_MON_FAILCNT,
	IGOV_SMC_SEL_MON_DURATION,
	IGOV_SMC_SEL_MON_BINNING_1,
	IGOV_SMC_SEL_MON_BINNING_2,
};

void lpm_platform_igov_fs_init(void);
int lpm_platform_igov_fs_deinit(void);

#endif
