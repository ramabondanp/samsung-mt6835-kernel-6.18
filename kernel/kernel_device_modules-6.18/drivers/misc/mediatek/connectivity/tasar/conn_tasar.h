/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */


#pragma once

#include <linux/types.h>

#define CONN_TASAR_LOG_DBG_LVL     3
#define CONN_TASAR_LOG_INFO_LVL    2
#define CONN_TASAR_LOG_WARN_LVL    1
#define CONN_TASAR_LOG_ERR_LVL     0

extern unsigned int gTasarDbgLvl;

#define CONN_TASAR_LOG_DBG(fmt, arg...) \
do { \
	if (gTasarDbgLvl >= CONN_TASAR_LOG_DBG_LVL) \
		pr_info("[TASAR][D]%s:"  fmt, __func__, ##arg); \
} while (0)
#define CONN_TASAR_LOG_INFO(fmt, arg...)  \
do { \
	if (gTasarDbgLvl >= CONN_TASAR_LOG_INFO_LVL) \
		pr_info("[TASAR][I]%s:"  fmt, __func__, ##arg); \
} while (0)
#define CONN_TASAR_LOG_WARN(fmt, arg...) \
do { \
	if (gTasarDbgLvl >= CONN_TASAR_LOG_WARN_LVL) \
		pr_info("[TASAR][W]%s:"  fmt, __func__, ##arg); \
} while (0)
#define CONN_TASAR_LOG_ERR(fmt, arg...) \
do { \
	if (gTasarDbgLvl >= CONN_TASAR_LOG_ERR_LVL) \
		pr_info("[TASAR][E]%s(%d):"  fmt, __func__, __LINE__, ##arg); \
} while (0)

/* Convert nanosecond to millisecond */
#ifndef NSEC_PER_MSEC
#define NSEC_PER_MSEC 1000000L
#endif

#define CONN_TASAR_IOC_MAGIC   'T'
#define CONN_TASAR_IOC_GET_CACHE_STATS  _IOR(CONN_TASAR_IOC_MAGIC, 0x01, struct conn_tasar_info)
#define CONN_TASAR_IOC_GET_LATEST_STATS _IOR(CONN_TASAR_IOC_MAGIC, 0x02, struct conn_tasar_info)

/* Driver type enum */
enum conn_tasar_drv {
	CONN_TASAR_DRV_WIFI = 0,		/* Wi-Fi driver */
	CONN_TASAR_DRV_BT,			/* Bluetooth driver */
	CONN_TASAR_DRV_MAX,			/* Number of driver types */
};

/* TASAR operation type enum */
enum conn_tasar_op {
	CONN_TASAR_OP_GET = 0,		/* Get data operation */
	CONN_TASAR_OP_SET,		/* Set data operation */
};

/* Notify connsys driver reason */
enum conn_cb_reason {
	CONN_CB_UPDATE_BOOT_INFO = 0,	/* update boot info to connsys driver */
	CONN_CB_GET_SHUTDOWN_INFO,		/* get shutdown info from connsys driver */
};

/* enum to indicate host write state */
enum conn_tasar_host_write_status {
	CONN_TASAR_HOST_WRITE_NONE = 0,		/* No write occurred yet */
	CONN_TASAR_HOST_WRITE_OK   = 1,		/* Last host write succeeded */
	CONN_TASAR_HOST_WRITE_FAIL = 2		/* Last host write failed */
};

/* tasar md msg type */
enum conn_tasar_ccci_msg {
	CONN_TASAR_CCCI_MSG_ON_OFF = 0,		/* md/connsys on/off info */
	CONN_TASAR_CCCI_MSG_BOOT,			/* md/connsys boot info */
	CONN_TASAR_CCCI_MSG_REG,			/* md/connsys REG info */
	CONN_TASAR_CCCI_MSG_ECI,			/* md/connsys ECI info */
	CONN_TASAR_CCCI_MSG_MAX,			/* Number of msg types */
};

typedef int (*conn_tasar_cb_t)(int reason);

/* Structure for Modem CCCI info */
struct conn_tasar_md_ccci_info {
	u8	md_info_invalid_flag;		/* 1: info invalid, 0: info valid */
	u8	md_msg;				/* md ccci msg type */
	u8	md_status;			/* Modem current status */
	u16	md_used_scf;			/* Used SCF count from modem */
	u8	md_time_win;			/* SCF time window */
	u64	md_off_epoch_time;		/* Modem offset epoch time in milliseconds */
	u64	delta_t_md_off;			/* latest md off time */
} __packed;

/* Structure for firmware TASAR info (per driver) */
struct conn_tasar_fw_info {
	u8	conn_info_invalid_flag;		/* 1: info invalid, 0: info valid */
	u16	wifi_used_scf;			/* Wi-Fi used SCF */
	u16	wifi_get_scf;			/* Wi-Fi get SCF */
	u16	bt_used_scf;			/* Bluetooth used SCF */
	u16	bt_get_scf;			/* Bluetooth get SCF */
	u16	conn_total_scf;			/* Total SCF for connection */
	u8	conn_time_win;			/* Connection time window */
	u64	conn_off_epoch_time;		/* Connection offset epoch time in milliseconds */
	u64	conn_used_scf;			/* wifi_used_scf + bt_used_scf */
	u64	delta_t_latest_conn_off;	/* latest connsys off time */
} __packed;

/* Main TASAR info structure maintained by connadp */
/* Magic value definition for structure validity check, must be "TSAR" in ASCII */
#define CONN_TASAR_MAGIC 0x54534152

struct conn_tasar_info {
	u32 magic;					/* Structure magic for validity, must be CONN_TASAR_MAGIC */
	u64 phone_boot_epoch_time;			/* Phone boot epoch time (milliseconds) */
	struct conn_tasar_md_ccci_info md_ccci_info;	/* Modem CCCI info structure */
	struct conn_tasar_fw_info fw_tasar_info;	/* connsy firmware TASAR */
} __packed;

/* API for connsys: Get or set firmware TASAR info
 * op == CONN_TASAR_OP_GET: retrieve info from kernel
 * op == CONN_TASAR_OP_SET: update info, may trigger user-space uevent notification
 */
int conn_tasar_fw_info_op(enum conn_tasar_op op, enum conn_tasar_drv drv, struct conn_tasar_fw_info *pinfo);

/* API for connsys: Get or set Modem CCCI info */
int conn_tasar_md_info_op(enum conn_tasar_op op, enum conn_tasar_drv drv, struct conn_tasar_md_ccci_info *pinfo);

/* API for connsys: Check reboot data status */
int conn_tasar_host_write_status(void);

/* API for connsys: Driver callback registration
 * Each driver (WiFi/BT) must register its callback before /dev/conn_tasar_dev node creation.
 * Device node will be created after the first callback is registered.
 */
int conn_tasar_register_callback(enum conn_tasar_drv drv, conn_tasar_cb_t cb);

/* API for connadp: Driver module initialization and deinitialization */
int conn_tasar_init(void);
void conn_tasar_deinit(void);
