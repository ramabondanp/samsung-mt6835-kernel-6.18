/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2018 MediaTek Inc.
 */

#ifndef __ADSP_EXCEP_H__
#define __ADSP_EXCEP_H__

#include <linux/interrupt.h>

#define ADSP_AED_STR_LEN    (512)
#define ADSP_WDT_TIMEOUT    (60 * HZ)    /* 60 seconds*/
#define ADSP_KE_DUMP_LEN    (256 * 1024)
#define ADSP_RESET_RETRY_MAXTIME  (7)

enum adsp_excep_id {
	EXCEP_LOAD_FIRMWARE = 0,
	EXCEP_RESET,
	EXCEP_BOOTUP,
	EXCEP_RUNTIME,
	EXCEP_KERNEL,
	ADSP_NR_EXCEP,
};

/* adsp reg dump */
/* hifi: size 512B */
struct adsp_coredump_hifi {
	u32 reserved_0[67];
	u32 pc;
	u32 exccause;
	u32 excvaddr;
	u32 reserved_1[7];
	u8 task_name[16];
	u32 reserved_2[47];
};
/* rv: size 512B */
struct adsp_coredump_rv {
	u32 reserved_0[32];
	u32 pc;
	u32 exccause;
	u32 excvaddr;
	u32 reserved_1[15];
	u8 task_name[16];
	u32 tbuf_dump_data[64];
	u32 trigger_wdt;
	u32 reserved_3[9];
};

/* coredump: total 1KB */
struct adsp_coredump {
	union {
		struct adsp_coredump_hifi hifi;
		struct adsp_coredump_rv rv;
	};
	u8 assert_log[512];
};

struct adsp_exception_control {
	int excep_id;
	void *priv_data;
	void *buf_backup;
	size_t buf_size;

	struct mutex lock;
	struct workqueue_struct *workq;
	struct wait_queue_head *waitq;
	struct work_struct aed_work;
	struct wakeup_source *wakeup_lock;
	struct completion done;

	struct timer_list wdt_timer;
	unsigned int wdt_counter;

	/* clear aed dump for cosys */
	void (*force_compl_scp_coredump)(void);
	/* exception aed dispatch for cosys */
	void (*external_aed)(void);
};

struct adsp_mem_header {
	u32 magic;
	u32 size;
	u8 name[8];
};

void adsp_wdt_handler(int irq, void *data, int cid);
bool adsp_aed_dispatch(enum adsp_excep_id type, void *data);
int init_adsp_exception_control(struct device *dev,
				struct workqueue_struct *wq,
				struct wait_queue_head *waitq);
int deinit_adsp_exception_control(void);
bool is_aed_work_busy(void);
void adsp_register_force_compl_scp_coredump_callback(void (*callback)(void));
void adsp_register_external_aed_callback(void (*callback)(void));

#if IS_ENABLED(CONFIG_MTK_ADSP_V4)
void adsp_cosys_event_stop(void);
void adsp_cosys_exception_dump(void);
void adsp_cosys_aed_dump(void);
#endif

#endif
