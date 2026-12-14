/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#ifndef __ISP_SEC_API_H__
#define __ISP_SEC_API_H__

#include <pkvm_trustzone.h>


int ApiISPSetSecureState(SecMgr_CamInfo *cam_info, uint64_t val);

#ifdef CAMSYS_SECIO_WA
TZ_RESULT __SECIO_WRITE(uint32_t io_type, uint32_t reg_offset, uint32_t write_val);
TZ_RESULT __SECIO_READ(uint32_t io_type, uint32_t reg_offset, uint32_t *read_val);
#endif

#endif
