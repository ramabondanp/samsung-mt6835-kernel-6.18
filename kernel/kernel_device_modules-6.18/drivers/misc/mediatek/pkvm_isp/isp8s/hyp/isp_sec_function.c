// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include <linux/types.h>
#include "pkvm_isp_hyp.h"
#include <pkvm_sys.h>
#include "isp_sec_function.h"

int SecDrvSetSecureState(SecMgr_CamInfo *cam_info, uint64_t val)
{
	int ret = TZ_RESULT_SUCCESS;

	CALL_FROM_OPS(puts, "+ SecTG:");
	CALL_FROM_OPS(putx64, cam_info->SecTG);

	CALL_FROM_OPS(puts, " Sec_status:");
	CALL_FROM_OPS(putx64, cam_info->Sec_status);

	CALL_FROM_OPS(puts, " val:");
	CALL_FROM_OPS(putx64, val);

	if (val > U32_MAX) {
		CALL_FROM_OPS(puts, "val overflow, cannot assign to Sec_status:");
		CALL_FROM_OPS(putx64, val);
		return ISP_RETURN_ERROR;
	}

	cam_info->Sec_status = (uint32_t)val;

	CALL_FROM_OPS(puts, "- Sec_status:");
	CALL_FROM_OPS(putx64, cam_info->Sec_status);

	return ret;
}
