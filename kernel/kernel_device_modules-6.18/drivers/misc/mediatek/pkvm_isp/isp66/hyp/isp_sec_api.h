/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#ifndef __ISP_SEC_API_H__
#define __ISP_SEC_API_H__

#include <pkvm_trustzone.h>

bool share_memory_to_hyp(uint64_t region_start, uint64_t region_size);
bool unshare_memory_from_hyp(uint64_t region_start, uint64_t region_size);
int ApiISPSetSecureState(SecMgr_CamInfo *cam_info, uint64_t val);

#endif
