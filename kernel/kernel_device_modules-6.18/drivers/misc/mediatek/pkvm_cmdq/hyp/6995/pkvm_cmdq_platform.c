// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include "pkvm_cmdq_hyp.h"
#include "pkvm_cmdq_platform.h"
#include <asm/kvm_pkvm_module.h>
#include <pkvm_sys.h>
#include "cmdq_sec_iwc_common.h"

#define GCED_BASE_PA 0x30100000
#define GCED2_BASE_PA 0x30300000
#define GCEM_BASE_PA 0x30180000
#define GCEM2_BASE_PA 0x30380000

void cmdq_set_plat_ops(const struct pkvm_module_ops *ops)
{
#undef FUNC
#define FUNC "[cmdq_set_plat_ops]"
	CMDQ_MSG("enter");
}

static const uint32_t cmdq_max_task_in_thread[CMDQ_MAX_SECURE_THREAD_COUNT] = {10, 10, 4, 10, 10};
uint32_t cmdq_tz_get_max_task_in_thread(const uint32_t thread)
{
	return cmdq_tz_is_a_secure_thread(thread) ?
		cmdq_max_task_in_thread[thread - CMDQ_MIN_SECURE_THREAD_ID] / CMDQ_MAX_SECURE_CORE_COUNT : 0;
}

static const uint32_t cmdq_tz_cmd_block_size[CMDQ_MAX_SECURE_THREAD_COUNT] = {
	4 << 12, 4 << 12, 20 << 12, 4 << 12, 4 << 12};
uint32_t cmdq_tz_get_cmd_block_size(const uint32_t thread)
{
	return cmdq_tz_is_a_secure_thread(thread) ?
		cmdq_tz_cmd_block_size[thread - CMDQ_MIN_SECURE_THREAD_ID] : 0;
}

uint32_t cmdq_get_base_by_hwid(uint8_t hwid)
{
#undef FUNC
#define FUNC "[cmdq_get_base_by_hwid]"
	if (hwid == 0)
		return GCED_BASE_PA;
	else if (hwid == 1)
		return GCED2_BASE_PA;
	else if (hwid == 2)
		return GCEM_BASE_PA;
	else if (hwid == 3)
		return GCEM2_BASE_PA;

	CMDQ_ERR("HWID not supported: %x", (unsigned int)hwid);
	return 0;
}

uint8_t cmdq_get_hwid_by_base(uint32_t base)
{
#undef FUNC
#define FUNC "[cmdq_get_hwid_by_base]"
	if (base == GCED_BASE_PA)
		return 0;
	else if (base == GCED2_BASE_PA)
		return 1;
	else if (base == GCEM_BASE_PA)
		return 2;
	else if (base == GCEM2_BASE_PA)
		return 3;

	CMDQ_ERR("base not supported: %x", base);
	return 0;
}


uint32_t cmdq_secio_type(const uint32_t addr, const uint32_t cmdq_id)
{
	switch (addr) {
	case CMDQ_SECIO_TYPE_RANGE_0
		... CMDQ_SECIO_TYPE_RANGE_1:
		if (cmdq_id == 0)
			return SECIO_GCE;
		else if (cmdq_id == 1)
			return SECIO_GCE_D2;
		else if (cmdq_id == 2)
			return SECIO_GCE_M;
		return SECIO_GCE_M2;
	case CMDQ_SECIO_TYPE_RANGE_7
		... CMDQ_SECIO_TYPE_RANGE_8:
		if (cmdq_id == 0)
			return SECIO_GCE_SECURITY;
		else if (cmdq_id == 1)
			return SECIO_GCE_D2_SECURITY;
		else if (cmdq_id == 2)
			return SECIO_GCE_M_SECURITY;
		return SECIO_GCE_M2_SECURITY;
	default:
		return SECIO_MAX;
	}
	return SECIO_MAX;
}

void cmdq_tz_assign_tzmp_command(struct TaskStruct *pTask)
{
#define MAE_SECURE_SUPPORT (1)
#define MAE_BASE	0x34300000

	if (pTask->hwid == 3 && pTask->thread == 9) { /* cmdq task */
		cmdq_task_wfe(pTask, CMDQ_SYNC_TOKEN_TZMP_ADL_WAIT);
		cmdq_task_write_value_addr(pTask, GCEM2_BASE_PA + 0xbc, 0xfeedbeaf, UINT_MAX);
		cmdq_task_set_event(pTask, CMDQ_SYNC_TOKEN_TZMP_ADL_SET);
	} else if (pTask->hwid == 3 && pTask->thread == 10) { /* img task */
		cmdq_task_wfe(pTask, CMDQ_SYNC_TOKEN_TZMP_ISP_WAIT);

		/* imgsys dapc enable */
		pTask->enginesNeedDAPC = 1LL << CMDQ_SEC_ISP_IMGI;
		cmdq_tz_set_dapc_security_reg(pTask, true, true);

		/* Set imgsys GDomain and NSbit */
		cmdq_drv_imgsys_set_domain((void *)pTask, true);

		/* imgsys dapc disable */
		cmdq_tz_set_dapc_security_reg(pTask, false, true);

		cmdq_task_handshake_event(pTask, CMDQ_SYNC_TOKEN_TZMP_ISP_SET);

		cmdq_task_wfe(pTask, CMDQ_SYNC_TOKEN_TZMP_ISP_WAIT);

		/* imgsys dapc enable */
		cmdq_tz_set_dapc_security_reg(pTask, true, true);

		/* Clear imgsys GDomain and NSbit */
		cmdq_drv_imgsys_set_domain((void *)pTask, false);

		/* imgsys dapc disable */
		cmdq_tz_set_dapc_security_reg(pTask, false, true);

		cmdq_task_handshake_event(pTask, CMDQ_SYNC_TOKEN_TZMP_ISP_SET);
	} else if (pTask->hwid == 3 && pTask->thread == 11) { /* aie task */
		cmdq_task_wfe(pTask, CMDQ_SYNC_TOKEN_TZMP_AIE_WAIT);
		//dapc
		pTask->enginesNeedDAPC = 1LL << CMDQ_SEC_FDVT;
		cmdq_tz_set_dapc_security_reg(pTask, true, true); //enable DEVAPC

		cmdq_task_write_value_addr(pTask, MAE_BASE + 0x3200, 0x9, UINT_MAX);
		cmdq_task_write_value_addr(pTask, MAE_BASE + 0x3230, 0x1, UINT_MAX);

		cmdq_tz_set_dapc_security_reg(pTask, false, true); //disable DEVAPC

		cmdq_task_handshake_event(pTask, CMDQ_SYNC_TOKEN_TZMP_AIE_SET);
		cmdq_task_wfe(pTask, CMDQ_SYNC_TOKEN_TZMP_AIE_WAIT);
		//close sec

		pTask->enginesNeedDAPC = 1LL << CMDQ_SEC_FDVT;
		cmdq_tz_set_dapc_security_reg(pTask, true, true); //enable DEVAPC

		cmdq_task_write_value_addr(pTask, MAE_BASE + 0x3200, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, MAE_BASE + 0x3230, 0x0, UINT_MAX);
		cmdq_tz_set_dapc_security_reg(pTask, false, true); //disable DEVAPC

		cmdq_task_handshake_event(pTask, CMDQ_SYNC_TOKEN_TZMP_AIE_SET);
	} else if(pTask->hwid == 3 && pTask->thread == 8) {
		cmdq_task_wfe(pTask, CMDQ_SYNC_TOKEN_TZMP_ISC_WAIT);
		// devapc enable
		cmdq_drv_imgsys_set_slc((void *)pTask);
		// devapc disable
		cmdq_task_handshake_event(pTask, CMDQ_SYNC_TOKEN_TZMP_ISC_SET);
	}
}

void cmdq_task_cb(struct TaskStruct *pTask)
{
#undef FUNC
#define FUNC "[cmdq_task_cb]"
	CMDQ_MSG("hwid: %x thread: %d", pTask->hwid, pTask->thread);

	if (pTask->hwid == 3 && pTask->thread == 8)
		cmdq_drv_imgsys_slc_cb(pTask->hwid);
}

bool m4u_larb_port_without_aid(const uint32_t port)
{
	return false;
}

bool is_mdp_thread(const uint8_t hwid, const uint32_t thrd)
{
	return false;
}

