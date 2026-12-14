/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2023 MediaTek Inc.
 */

#ifndef __HWROT_LPM_H__
#define __HWROT_LPM_H__


/*
 * This is a HWROT power request usage white list,
 * hwrot awake namming: hwrot_XX_YY
 * XX : Host feature
 * YY : function of the feature
 */

enum mtk_hwrot_awake_id_t {
	HWROT_PM_INIT,
	HWROT_PM_UT,
	HWROT_TEE,
	HWROT_AWAKE_ID_NUM
};

enum mtk_hwrot_awake_ack_t {
	HWROT_SUCCESS = 0x0,
	HWROT_AWAKE_FAILED,
	HWROT_ERR_WAKELOCK_DISABLE,
	HWROT_ERR_UID,
	HWROT_ERR_UNLOCK_BEFORE_LOCK,
	HWROT_ERR_REF_CNT,
	HWROT_ERR_NUM
};

enum mtk_hwrot_awake_ack_t mtk_hwrot_awake_lock(enum mtk_hwrot_awake_id_t mtk_hwrot_awake_id);
enum mtk_hwrot_awake_ack_t mtk_hwrot_awake_unlock(enum mtk_hwrot_awake_id_t mtk_hwrot_awake_id);
#endif
