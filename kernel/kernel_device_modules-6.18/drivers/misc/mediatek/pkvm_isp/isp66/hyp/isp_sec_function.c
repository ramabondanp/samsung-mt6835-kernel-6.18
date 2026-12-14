// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include <linux/types.h>
#include <linux/limits.h>
#include "pkvm_isp_hyp.h"
#include <pkvm_sys.h>
#include "isp_sec_function.h"

#undef PFX
#define PFX "[isp_func]"

int SecDrvSetSecureState(SecMgr_CamInfo *cam_info, uint64_t val)
{
#undef FUNC
#define FUNC "[SecDrvSetSecureState]"

	int ret = TZ_RESULT_SUCCESS;

	CAMSYS_SEC_LOG("++ SecTG/Sec_status/val:",
		cam_info->SecTG, cam_info->Sec_status, val);

	if (val > U32_MAX) {
		CAMSYS_SEC_LOG("val overflow, cannot assign to Sec_status:", val);
		return ISP_RETURN_ERROR;
	}

	cam_info->Sec_status = (uint32_t)val;

	CAMSYS_SEC_LOG("-- Sec_status:", cam_info->Sec_status);

	return ret;
}
