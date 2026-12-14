/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2016 MediaTek Inc.
 */

#ifndef __CCCI_FSM_SYS_H__
#define __CCCI_FSM_SYS_H__

#define AED_STR_LEN		(2048)

struct mdee_info_collect {
	spinlock_t mdee_info_lock;
	char mdee_info[AED_STR_LEN];
};

void fsm_sys_mdee_info_notify(const char *buf);
int fsm_sys_init(void);
#if IS_ENABLED(CONFIG_KTF_TEST_ECCCI)
void set_scp_ut_case_cb(int (*cb)(const char *buf, size_t count));
#endif
extern u32 get_expected_boot_status_val(void);
#endif /* __CCCI_FSM_SYS_H__ */
