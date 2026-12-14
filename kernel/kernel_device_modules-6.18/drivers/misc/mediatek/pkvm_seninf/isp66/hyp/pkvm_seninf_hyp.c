// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <asm/kvm_pkvm_module.h>
#include <linux/arm-smccc.h>
#include <linux/module.h>
#include <seninf_ta.h>

#include "pkvm_seninf_hyp.h"
#include "seninf_auth.h"
#include "seninf_sec_drv.h"
#include "seninf_tee_reg.h"
#include "sensor_cfg_sec.h"

#ifdef memset
#undef memset
#endif

#undef PFX
#define PFX "[pkvm_seninf_hyp]"

const struct pkvm_module_ops *pkvm_seninf_ops;

static SENINF_RETURN seninf_checkpipe(uint64_t pa);
static SENINF_RETURN seninf_free(void);

void *memset(void *dst, int c, size_t count)
{
	return CALL_FROM_OPS(memset, dst, c, count);
}

static SENINF_RETURN seninf_sync_to_va(void *preg)
{
#undef FUNC
#define FUNC "[seninf_sync_to_va]"

	SENINF_RETURN ret = SENINF_RETURN_SUCCESS;

	SENINF_SEC_LOG("++");
	ret = seninf_ta_drv_sync_to_va(preg);
	if (ret < 0) {
		SENINF_SEC_LOG("-- ret < 0:",
			(unsigned long long)(unsigned int)ret);
	} else {
		SENINF_SEC_LOG("-- ret:",
			(unsigned long long)ret);
	}

	return ret;
}

static SENINF_RETURN seninf_checkpipe(uint64_t pa)
{
#undef FUNC
#define FUNC "[seninf_checkpipe]"

	struct Seninf_tee_reg preg_va = {0};
	SENINF_RETURN ret = seninf_sync_to_va(&preg_va);

	if (ret < 0) {
		SENINF_SEC_LOG("++ seninf_sync_to_va done,ret < 0:",
			(unsigned long long)(unsigned int)ret);
	} else {
		SENINF_SEC_LOG("++ seninf_sync_to_va done,ret:",
			(unsigned long long)ret);
	}

	if(ret != SENINF_RETURN_SUCCESS) {
		if (ret < 0) {
			SENINF_SEC_LOG("seninf_sync_to_va error!ret < 0:",
				(unsigned long long)(unsigned int)ret);
		}

		return SENINF_RETURN_ERROR;
	}

#if defined(IS_SINGLE_SEC_PORT_SUPPORT)
	/* Configure secure csi port: Don't modify this code */
	ret = sensor_cfg_single_sec_port(Single_Secure_csi_port_front);
	SENINF_SEC_LOG("sensor_cfg_single_sec_port/ret:",
		(unsigned long long)(unsigned int)Single_Secure_csi_port_front,
		(unsigned long long)(unsigned int)ret);

#elif defined(IS_MULTI_SEC_PORT_SUPPORT)
	/* Configure secure csi port: Don't modify this code */
	ret = sensor_cfg_multi_sec_port_front(Multi_Secure_csi_port_front);
	SENINF_SEC_LOG("sensor_cfg_multi_sec_port_front/ret:",
		(unsigned long long)(unsigned int)Multi_Secure_csi_port_front,
		(unsigned long long)(unsigned int)ret);

	ret = sensor_cfg_multi_sec_port_rear(Multi_Secure_csi_port_rear);
	SENINF_SEC_LOG("sensor_cfg_multi_sec_port_rear/ret:",
		(unsigned long long)(unsigned int)Multi_Secure_csi_port_rear,
		(unsigned long long)(unsigned int)ret);
#endif

	/*check authority by va*/
	ret = seninf_auth(&preg_va, pa);
	if (ret < 0) {
		SENINF_SEC_LOG("seninf_auth done,ret < 0:",
			(unsigned long long)(unsigned int)ret);
	} else {
		SENINF_SEC_LOG("seninf_auth done,ret:",
			(unsigned long long)ret);
	}

	ret |= seninf_ta_drv_checkpipe(ret);
	if (ret < 0) {
		SENINF_SEC_LOG("-- seninf_ta_drv_checkpipe done,ret < 0:",
			(unsigned long long)(unsigned int)ret);
	} else {
		SENINF_SEC_LOG("-- seninf_ta_drv_checkpipe done,ret:",
			(unsigned long long)ret);
	}

	return ret;
}

static SENINF_RETURN seninf_free(void)
{
#undef FUNC
#define FUNC "[seninf_free]"

	SENINF_RETURN ret = SENINF_RETURN_SUCCESS;

	SENINF_SEC_LOG("++ close secure seninf_mux first!");

	ret |= seninf_ta_drv_free(NULL);

#ifdef DAPC_EN
	/*unlock after seninf_mux_en = 0*/
	ret |= seninf_dapc_unlock();
	if (ret < 0) {
		SENINF_SEC_LOG("-- unlocked seninf devapc done,ret < 0:",
			(unsigned long long)(unsigned int)ret);
	} else {
		SENINF_SEC_LOG("-- unlocked seninf devapc done,ret:",
			(unsigned long long)ret);
	}
#else
#ifdef HW_PORT_NOT_RDY
#else
	ret |= seninf_lock_exclude_disable();
#endif
	if (ret < 0) {
		SENINF_SEC_LOG("-- seninf_lock_exclude_disable done,ret < 0:",
			(unsigned long long)(unsigned int)ret);
	} else {
		SENINF_SEC_LOG("-- seninf_lock_exclude_disable done,ret:",
			(unsigned long long)ret);
	}
#endif

	return ret;
}

void seninf_hyp_checkpipe(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[seninf_hyp_checkpipe]"

	SENINF_RETURN ret = 0;
	uint64_t pa;

	SENINF_SEC_LOG("++");

	regs->regs[0] = SMCCC_RET_SUCCESS;
	pa = (regs->regs[2] << 32) | regs->regs[1];
	SENINF_SEC_LOG("pa:", pa);
	ret = seninf_checkpipe(pa);
	if (ret < 0)
		regs->regs[1] = (unsigned long long)(unsigned int)ret;
	else
		regs->regs[1] = (unsigned long long)ret;

	if (ret < 0) {
		SENINF_SEC_LOG("-- seninf_checkpipe done,ret < 0/regs[1]:",
			(unsigned long long)(unsigned int)ret,
			(unsigned long long)regs->regs[1]);
	} else {
		SENINF_SEC_LOG("-- seninf_checkpipe done,ret/regs[1]:",
			(unsigned long long)ret,
			(unsigned long long)regs->regs[1]);
	}
}

void seninf_hyp_free(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[seninf_hyp_free]"

	SENINF_RETURN ret = SENINF_RETURN_SUCCESS;

	SENINF_SEC_LOG("++");

	regs->regs[0] = SMCCC_RET_SUCCESS;
	ret = seninf_free();
	if (ret < 0)
		regs->regs[1] = (unsigned long long)(unsigned int)ret;
	else
		regs->regs[1] = (unsigned long long)ret;

	if (ret < 0) {
		SENINF_SEC_LOG("-- seninf_free done,ret < 0/regs[1]:",
			(unsigned long long)(unsigned int)ret,
			(unsigned long long)regs->regs[1]);
	} else {
		SENINF_SEC_LOG("-- seninf_free done,ret/regs[1]:",
			(unsigned long long)ret,
			(unsigned long long)regs->regs[1]);
	}
}

int seninf_hyp_init(const struct pkvm_module_ops *ops)
{
#undef FUNC
#define FUNC "[seninf_hyp_init]"

	pkvm_seninf_ops = ops;
	SENINF_SEC_LOG("success");
	return 0;
}

/* Module metadata for modpost and hyp trace format registration */
MODULE_DESCRIPTION("MTK pkvm seninf 6995 hyp module");
MODULE_LICENSE("GPL");
MODULE_AUTHOR("MediaTek Inc.");
