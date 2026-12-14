/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __SENINF_AUTH_H__
#define __SENINF_AUTH_H__

#include <linux/types.h>
#include <seninf_ta.h>

#include "seninf_drv_csi_info.h"
#include "seninf_tee_reg.h"

#define SENINF_AUTH_FAILED 0xFFFFFFFFU

struct SecMgr_CamInfo {
	uint32_t SecTG;
	uint32_t Sec_status;
};

SENINF_RETURN seninf_auth(struct Seninf_tee_reg *preg, uint64_t pa);
SENINF_RETURN seninf_check_outmux_dt(enum Seninf_outmux_enum outmux);
int seninf_CID_handler(enum Seninf_async_enum seninf, enum Seninf_outmux_enum outmux, int enable);
enum Seninf_async_enum seninf_auth_get_async(struct Seninf_tee_reg *preg, enum Seninf_outmux_enum outmux);
int seninf_auth_is_outmux_en(struct Seninf_tee_reg *preg, enum Seninf_outmux_enum outmux);
int ApiISPGetSecureState(uint64_t pa, struct SecMgr_CamInfo *sensor_check, int ret);

int seninf_lock_exclude_enable(struct Seninf_tee_reg *preg,
	enum Seninf_async_enum seninf, enum Seninf_outmux_enum outmux);

int seninf_lock_exclude_disable(void);

#endif
