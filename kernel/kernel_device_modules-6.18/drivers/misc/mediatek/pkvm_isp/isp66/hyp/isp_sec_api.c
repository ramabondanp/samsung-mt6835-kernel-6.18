// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include <asm/kvm_host.h>
#include <linux/types.h>
#include <linux/limits.h>
#include "pkvm_isp_hyp.h"
#include "isp_sec_function.h"
#include "isp_sec_api.h"
#include <pkvm_sys.h>
#include <nvhe/memory.h>
#include <mod_debug.h>

#undef PFX
#define PFX "[isp_api]"

bool unshare_memory_from_hyp(uint64_t region_start, uint64_t region_size)
{
#undef FUNC
#define FUNC "[unshare_memory_from_hyp] "

	int ret = 0;
	uint64_t unshare_idx, region_pfn = region_start >> PAGE_SHIFT,
	  pfn_total = region_size >> PAGE_SHIFT;

	/* Unpin memory region from hyp */
	CALL_FROM_OPS(unpin_shared_mem,
		(void *)(hyp_phys_to_virt((phys_addr_t)region_start)),
		(void *)(hyp_phys_to_virt((phys_addr_t)region_start)) + region_size);
	/* Unshare memory region from hyp */
	for (unshare_idx = 0; unshare_idx < pfn_total; unshare_idx++) {
		if (region_pfn > U64_MAX - unshare_idx) {
			CAMSYS_SEC_LOG("region_pfn + unshare_idx overflow!");
			return false;
		}
		ret = CALL_FROM_OPS(host_unshare_hyp, region_pfn + unshare_idx);
		if (ret) {
			CAMSYS_SEC_LOG("unshare mem from hyp: unshare memory fail");
			return false;
		}
	}
	return true;
}

bool share_memory_to_hyp(uint64_t region_start, uint64_t region_size)
{
#undef FUNC
#define FUNC "[share_memory_to_hyp] "

	int ret = 0;
	uint64_t share_idx, share_abort_idx, region_pfn = region_start >> PAGE_SHIFT,
	  pfn_total = region_size >> PAGE_SHIFT;

	for (share_idx = 0; share_idx < pfn_total; share_idx++) {
		if (region_pfn > U64_MAX - share_idx) {
			CAMSYS_SEC_LOG("region_pfn + share_idx overflow!");
			return false;
		}
		/* host_share_hyp's input parameter is pfn no matter kernel pa or hyp pa */
		ret = CALL_FROM_OPS(host_share_hyp, region_pfn + share_idx);

		if (ret) {
			CAMSYS_SEC_LOG("share mem from hyp: host_share_hyp  fail");
			goto share_abort_handle;
		}
	}
	/* Pin those shared memory pages to hyp */
	ret = CALL_FROM_OPS(pin_shared_mem,
		(void *)(hyp_phys_to_virt((phys_addr_t)region_start)),
		(void *)(hyp_phys_to_virt((phys_addr_t)region_start)) + region_size);

	if (ret) {
		CAMSYS_SEC_LOG("share mem from hyp: pin_shared_mem fail");
		goto share_abort_handle;
	}

	return true;

share_abort_handle:
	/* Abort this memory share operation */
	for (share_abort_idx = 0; share_abort_idx < share_idx;
		 share_abort_idx++) {
		if (region_pfn > U64_MAX - share_abort_idx) {
			CAMSYS_SEC_LOG("region_pfn + share_idx overflow!");
			return false;
		}
		ret = CALL_FROM_OPS(host_unshare_hyp, region_pfn + share_abort_idx);
		if (ret) {
			CAMSYS_SEC_LOG("share mem from hyp: host_unshare_hyp fail");
			break;
		}
	}
	return false;
}

int ApiISPSetSecureState(SecMgr_CamInfo *cam_info, uint64_t val)
{
#undef FUNC
#define FUNC "[ApiISPSetSecureState] "

	int ret = 0;

	CAMSYS_SEC_LOG("++, SecTG/Sec_status/val:",
		cam_info->SecTG, cam_info->Sec_status, val);

	ret = SecDrvSetSecureState(cam_info, val);

	if (ret < 0) {
		CAMSYS_SEC_LOG("ret:", (uint64_t)ret);
	}

	return ret;
}
