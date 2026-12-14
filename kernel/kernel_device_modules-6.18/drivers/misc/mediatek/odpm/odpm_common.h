/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __ODPM_COMMON_H__
#define __ODPM_COMMON_H__

#include <linux/proc_fs.h>
#include <linux/uaccess.h>

#define ODPM_ID_NAME_LEN           (16)

#define ODPM_SCMI_MAGIC_NUMBER     (0x15910000)
#define ODPM_SCMI_VAL_MASK         (0xFFFF)
#define ODPM_BUCK_NUM_VALID_MAX    (16)
#define ODPM_RAIL_NUM_VALID_MAX    (32)

#define ODPM_BUCK_ID_SHIFT         (0)
#define ODPM_BUCK_ID_MASK          (0xF)
#define ODPM_CLASS_FLAG_SHIFT      (4)
#define ODPM_CLASS_FLAG_MASK       (0xFF)
#define ODPM_SW_ID_SHIFT           (12)
#define ODPM_SW_ID_MASK            (0xF)

#define MTK_ODPM_BUF_WRITESZ       (512)

#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCMI)
enum APMCU_ODPM_SCMI_UUID {
	APMCU_SCMI_UUID_ODPM = 0,

	APMCU_SCMI_UUID_NUM,
};

enum ODPM_SCMI_ACT {
	ODPM_ACT_ENABLE = 1,
	ODPM_ACT_DISABLE,
	ODPM_ACT_GET_SRAM,
	ODPM_ACT_GET_BUCK_SRAM,
	ODPM_ACT_GET_RAIL_SRAM,
	ODPM_ACT_UPDATE_DATA,
	ODPM_ACT_SYNC_DATA_COMPLETED,
	ODPM_ACT_DEBUG_MODE,
	ODPM_ACT_NORMAL_MODE,
};
#endif

struct odpm_rails_info {
	/* rail name for kernel procfs node */
	const char name[ODPM_ID_NAME_LEN];

	/* mapping to specific buck id */
	const unsigned int buck_id;
};

struct odpm_rails_data {
	/* rail name and specific buck id info */
	struct odpm_rails_info info;

	/* sampling accumulated time (us) */
	unsigned long long acc_time;

	/* sampling accumulated energy (uJ) */
	unsigned int acc_energy;

	/* sampling average power (mW) for MET */
	unsigned int avg_power;
};

struct odpm_bucks_data {
	/* buck name for kernel procfs node */
	const char name[ODPM_ID_NAME_LEN];
};

struct odpm_root_data {
	/* snapshot ready flag */
	unsigned int snapshot_ready;

	/* last sampling timestamp (us:optional) */
	unsigned long long last_ts;
};

/* TODO: can be hidden by SHA 256 in SSPM registration */
enum odpm_class_flag {
	ODPM_RL_CPU_L,
	ODPM_RL_CPU_M,
	ODPM_RL_CPU_B,
	ODPM_RL_DSU,
	ODPM_RL_EMI,
	ODPM_RL_DRAMC,
	ODPM_RL_APU,
	ODPM_RL_ISP,
	ODPM_RL_VENC,
	ODPM_RL_VDEC,
	ODPM_RL_DISP,
	ODPM_RL_GPU,
};

struct odpm_rails_cfg {
	char name[ODPM_ID_NAME_LEN];
	unsigned long long acc_time;
	unsigned long long acc_energy;
	unsigned long long last_acc_time;
	unsigned int last_acc_energy;
	unsigned int avg_power;
	unsigned int class_flag;
	unsigned int sw_id;
	unsigned int buck_id;
};
struct odpm_bucks_cfg {
	char name[ODPM_ID_NAME_LEN];
	unsigned long long acc_time;
	unsigned long long acc_energy;
	unsigned int avg_power;
};
struct odpm_cfg {
	struct odpm_bucks_cfg *bucks_cfg;
	struct odpm_rails_cfg *rails_cfg;
	struct odpm_root_data *root_data;
	struct odpm_bucks_data *bucks_data;
	struct odpm_rails_data *rails_data;
	unsigned int buck_cnt;
	unsigned int rail_cnt;
	unsigned int err;
	unsigned int evt_err;
	bool enable;
	bool debug_mode;
	bool sspm_ready;
};

#endif /* __ODPM_COMMON_H__ */
