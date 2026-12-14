// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include <asm/kvm_host.h>
#include <asm/kvm_pkvm_module.h>
#include <linux/arm-smccc.h>
#include <range_sglist_ops.h>
#include <nvhe/memory.h>
#include <nvhe/spinlock.h>
#include <linux/limits.h>
#include "pkvm_isp_hyp.h"
#include "isp_sec_api.h"
#include "isp_sec_entry.h"
#include "isp_sec_platform.h"

// #define SENINF_NOT_READY

#undef PFX
#define PFX "[isp_entry]"

#define BUF_SIZE_UPPERBOUND (256 * 1024 * 1024)

/* CERT INT31-C compliant: bit manipulation avoids overflow */
#define SAFE_RETVAL(r) ({                                  \
		int _ret = (r);                                        \
		_ret < 0 ? ~(u64)(-(int64_t)_ret - 1) : (u64)_ret;     \
})

static hyp_spinlock_t g_chk_va_lock;
void *g_chk_va;

void *get_chk_va(void)
{
	return g_chk_va;
}

ISP_RETURN isp_kbuf_to_sec(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[isp_kbuf_to_sec] "

	phys_addr_t kbuf_pa;
	void *kbuf_va = NULL;
	void *tmem_va = NULL;
	uint64_t size, pg_cnt, unmap;
	ISP_RETURN ret = ISP_RETURN_ERROR;

	CAMSYS_SEC_LOG("++");

	kbuf_pa = regs->regs[1];
	size = regs->regs[2];
	pg_cnt = regs->regs[3];
	unmap = regs->regs[4];

	CAMSYS_SEC_LOG("kbuf_pa/size/pg_cnt/unmap:", kbuf_pa, size, pg_cnt, unmap);

	if (size == 0 || pg_cnt == 0 ||
    	pg_cnt > size / sizeof(struct pkvm_sglist_page)) {
			CAMSYS_SEC_LOG("pg_cnt out of range pg_cnt/size:", pg_cnt, size);
			regs->regs[0] = SAFE_RETVAL(SMCCC_RET_INVALID_PARAMETER);
    	return ISP_RETURN_ERROR;
	}

	if (share_memory_to_hyp(kbuf_pa, size) == false) {
		CAMSYS_SEC_LOG("share_memory_to_hyp fail");
		/* Explicit cast to convert signed error code to unsigned register */
		regs->regs[0] = SAFE_RETVAL(SMCCC_RET_INVALID_PARAMETER);
		return ISP_RETURN_ERROR;
	}

	kbuf_va = (void *)hyp_phys_to_virt((phys_addr_t)kbuf_pa);

	hyp_spin_lock(&g_chk_va_lock);

	if (!unmap) {
		tmem_va = g_chk_va;
		if (!tmem_va) {
			tmem_va = CALL_FROM_OPS(alloc_module_va, BUF_SIZE_UPPERBOUND >> PAGE_SHIFT);
			if (!tmem_va) {
				hyp_spin_unlock(&g_chk_va_lock);
				CAMSYS_SEC_LOG("alloc_module_va failed");
				regs->regs[0] = SAFE_RETVAL(SMCCC_RET_INVALID_PARAMETER);
				return ISP_RETURN_ERROR;
			}
		}
		map_module_sglist(tmem_va, (struct pkvm_sglist_page *)kbuf_va, pg_cnt, false);
		g_chk_va = tmem_va;
	} else {
		if (!g_chk_va) {
			hyp_spin_unlock(&g_chk_va_lock);
			CAMSYS_SEC_LOG("error: g_chk_va is NULL, cannot unmap");
			regs->regs[0] = SAFE_RETVAL(SMCCC_RET_INVALID_PARAMETER);
			return ISP_RETURN_ERROR;
		}
		/* since tmem_va has been allocated, we only need to use g_chk_va to unmap */
		map_module_sglist(g_chk_va, (struct pkvm_sglist_page *)kbuf_va, pg_cnt, true);
	}

	hyp_spin_unlock(&g_chk_va_lock);

	if (unshare_memory_from_hyp(kbuf_pa, size) == false) {
		CAMSYS_SEC_LOG("unshare_memory_to_hyp fail");
		/* Explicit cast to convert signed error code to unsigned register */
		regs->regs[0] = SAFE_RETVAL(SMCCC_RET_INVALID_PARAMETER);
		return ISP_RETURN_ERROR;
	}


	ret = ISP_RETURN_SUCCESS;
	CAMSYS_SEC_LOG("--");

	return ret;
}

ISP_RETURN isp_config_sethsfcam(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[isp_config_sethsfcam] "

	ISP_RETURN ret = ISP_RETURN_ERROR;
	SecMgr_CamInfo *cam_info = NULL;
	uint64_t enable_raw, tg_idx, En;
	void *chk_va = NULL;

	CAMSYS_SEC_LOG("++");

	enable_raw = regs->regs[1];
	tg_idx = regs->regs[2];
	En = regs->regs[3];

	chk_va = get_chk_va();

	if (!chk_va) {
		CAMSYS_SEC_LOG("error: chk_va is NULL, buffer not initialized");
		regs->regs[0] = SAFE_RETVAL(SMCCC_RET_INVALID_PARAMETER);
		return ISP_RETURN_ERROR;
	}
	CAMSYS_SEC_LOG("chk_va:", (u64)chk_va);

	if (tg_idx > U32_MAX) {
		CAMSYS_SEC_LOG("tg_idx overflow, cannot assign to SecTG:", tg_idx);
		return ISP_RETURN_ERROR;
	}

	cam_info = (SecMgr_CamInfo *)chk_va;
	cam_info->SecTG = (uint32_t)(tg_idx & 0xFFFFFFFF);


	CAMSYS_SEC_LOG("P1 secure status/tg value:", cam_info->Sec_status, cam_info->SecTG);

	if (En) {
		ApiISPSetSecureState(cam_info, camsys_check_value);
		CAMSYS_SEC_LOG("enabled, camsys return value:", cam_info->Sec_status);
	} else {
		ApiISPSetSecureState(cam_info, 0);
		CAMSYS_SEC_LOG("disabled, camsys return value:", cam_info->Sec_status);
	}

	isp_sec_configCam_platform(En, enable_raw);

	ret = ISP_RETURN_SUCCESS;
	CAMSYS_SEC_LOG("--");

	return ret;
}

ISP_RETURN isp_config_sethsfcamsv(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[isp_config_sethsfcamsv] "

	ISP_RETURN ret = ISP_RETURN_ERROR;
	uint64_t enable_raw, En;

	CAMSYS_SEC_LOG("++");

	enable_raw = regs->regs[2];
	En = regs->regs[3];

	CAMSYS_SEC_LOG("enable_raw/ En:", enable_raw, En);

	isp_sec_configCamsv_platform(En, enable_raw);

	ret = ISP_RETURN_SUCCESS;
	CAMSYS_SEC_LOG("--");

	return ret;
}

ISP_RETURN isp_stream_ctrl(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[isp_stream_ctrl] "

	ISP_RETURN ret = ISP_RETURN_ERROR;
	SecMgr_CamInfo *cam_info = NULL;
	uint64_t enable_raw, without_tg;
	void *chk_va = NULL;

	CAMSYS_SEC_LOG("++");

	enable_raw = regs->regs[1];
	without_tg = regs->regs[2];

	chk_va = get_chk_va();

	if (!chk_va) {
		CAMSYS_SEC_LOG("error: chk_va is NULL, buffer not initialized");
		regs->regs[0] = SAFE_RETVAL(SMCCC_RET_INVALID_PARAMETER);
		return ISP_RETURN_ERROR;
	}

	cam_info = (SecMgr_CamInfo *)chk_va;

	CALL_FROM_OPS(putx64, (u64)chk_va);

	CAMSYS_SEC_LOG("P1 secure status/tg value:", cam_info->Sec_status, cam_info->SecTG);

#ifdef SENINF_NOT_READY
	/* Bypass seninf check, due to seninf secure porting not ready */
	ApiISPSetSecureState(cam_info, sensor_check_value);
#endif

	if (cam_info->Sec_status == sensor_check_value) {
		ApiISPSetSecureState(cam_info, sensor_check_value);
		isp_sec_streamOn_platform(without_tg, enable_raw);
	} else {
		CAMSYS_SEC_LOG("error : seninf secure initial fail");
	}

	ret = ISP_RETURN_SUCCESS;
	CAMSYS_SEC_LOG("--");

	return ret;
}

ISP_RETURN isp_slc_config(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[isp_slc_config] "

	ISP_RETURN ret = ISP_RETURN_ERROR;
	uint64_t En, portID, with_discard, enable_raw;

	CAMSYS_SEC_LOG("++");

	enable_raw = regs->regs[1];
	portID = regs->regs[2];
	with_discard = regs->regs[3];
	En = regs->regs[4];

	CAMSYS_SEC_LOG("enable_raw/portID/ En:", enable_raw, portID, En);

	isp_sec_slc_config_platform(enable_raw, portID, with_discard, En);

	ret = ISP_RETURN_SUCCESS;

	CAMSYS_SEC_LOG("--");

	return ret;
}
