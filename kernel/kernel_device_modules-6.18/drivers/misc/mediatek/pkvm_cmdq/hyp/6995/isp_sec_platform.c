// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include "pkvm_cmdq_platform.h"
#include "pkvm_cmdq_hyp.h"
#include <asm/kvm_pkvm_module.h>

const struct pkvm_module_ops *pkvm_cmdq_isp_ops;
#define CALL_FROM_CMDQ_ISP_OPS(fn, ...) pkvm_cmdq_isp_ops->fn(__VA_ARGS__)

void cmdq_set_isp_ops(const struct pkvm_module_ops *ops)
{
	pkvm_cmdq_isp_ops = ops;
	CALL_FROM_CMDQ_ISP_OPS(puts, __func__);
	CALL_FROM_CMDQ_ISP_OPS(puts, PFX_CMDQ_MSG "enter");
}

#define SLC_SEC_THD (8)
void cmdq_drv_imgsys_slc_cb(const uint8_t hwid)
{
	uint32_t base = cmdq_get_base_by_hwid(hwid);

	if (!base) {
		CALL_FROM_CMDQ_ISP_OPS(puts, PFX_CMDQ_ERR "base is error hwid:");
		CALL_FROM_CMDQ_ISP_OPS(putx64, (u64)hwid);
		return;
	}

	CALL_FROM_CMDQ_ISP_OPS(puts, __func__);
	CALL_FROM_CMDQ_ISP_OPS(puts, PFX_CMDQ_MSG "spr1:");
	CALL_FROM_CMDQ_ISP_OPS(putx64, (u64)CMDQ_REG_GET32(base, CMDQ_THR_SPR1(base, SLC_SEC_THD)));
	CALL_FROM_CMDQ_ISP_OPS(puts, PFX_CMDQ_MSG "spr2:");
	CALL_FROM_CMDQ_ISP_OPS(putx64, (u64)CMDQ_REG_GET32(base, CMDQ_THR_SPR2(base, SLC_SEC_THD)));
	CALL_FROM_CMDQ_ISP_OPS(puts, PFX_CMDQ_MSG "spr3:");
	CALL_FROM_CMDQ_ISP_OPS(putx64, (u64)CMDQ_REG_GET32(base, CMDQ_THR_SPR3(base, SLC_SEC_THD)));
}

int32_t cmdq_drv_imgsys_set_slc(void *data)
{
	struct TaskStruct *pTask   = NULL;

	pTask = (struct TaskStruct *)data;
	cmdq_task_write_value_addr(pTask, (0x3480A000 + 0x000), 0x0000000C, UINT_MAX);
	cmdq_task_write_value_addr(pTask, (0x3480A000 + 0x004), 0x00000004, UINT_MAX);
	cmdq_task_write_value_addr(pTask, (0x3480A000 + 0x008), 0x11830010, UINT_MAX);
	cmdq_task_write_value_addr(pTask, (0x3480A000 + 0x00C), 0x11930010, UINT_MAX);
	cmdq_task_write_value_addr(pTask, (0x3480A000 + 0x010), 0x11A30010, UINT_MAX);
	cmdq_task_write_value_addr(pTask, (0x3480A000 + 0x014), 0x11B30010, UINT_MAX);
	cmdq_task_read(pTask, (0x3480A000 + 0x000), CMDQ_THR_SPR_IDX1);
	cmdq_task_read(pTask, (0x3480A000 + 0x004), CMDQ_THR_SPR_IDX2);
	cmdq_task_read(pTask, (0x3480A000 + 0x008), CMDQ_THR_SPR_IDX3);
	CALL_FROM_CMDQ_ISP_OPS(puts, __func__);
	CALL_FROM_CMDQ_ISP_OPS(puts, PFX_CMDQ_MSG "called");

	return 0;
}

int32_t cmdq_drv_imgsys_set_domain(void *data, bool isSet)
{
	struct TaskStruct *pTask   = NULL;

	pTask = (struct TaskStruct *)data;

	if (isSet) {
		/* ME */
		cmdq_task_write_value_addr(pTask, 0x3460A000, 0x08, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3460A004, 0x16, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3460A008, 0x01, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3460A00C, 0x00, UINT_MAX);

		/* WPE-TNR/WPE_TNR/WPE_LITE */
		cmdq_task_write_value_addr(pTask, 0x34202000, 0x16, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34505000, 0x16, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34603000, 0x16, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34202100, 0x00, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3420211C, 0xE1FC, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34505100, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3450511C, 0xE1FC, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34603100, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3460311C, 0xE1FC, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34202108, 0x080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34202110, 0x080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34202114, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34505108, 0x080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34505110, 0x080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34505114, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34603108, 0x080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34603110, 0x080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34603114, 0x08080808, UINT_MAX);


		/* TRAW_ROOT*/
		cmdq_task_write_value_addr(pTask, 0x34703000, 0x16, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806000, 0x16, UINT_MAX);
		/* TRAW */
		cmdq_task_write_value_addr(pTask, 0x34703500, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703550, 0xF300FFF0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703554, 0x800FFFFF, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703558, 0x396, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3470350C, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3470351C, 0x0808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703520, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703524, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703528, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3470352C, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703530, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703534, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703540, 0x08000000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703544, 0x080800, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703548, 0x08000008, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3470354C, 0x0808, UINT_MAX);

		cmdq_task_write_value_addr(pTask, 0x34806500, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806550, 0xF300FFF0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806554, 0x800FFFFF, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806558, 0x396, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806508, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3480650C, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806510, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3480651C, 0x0808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806520, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806524, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806528, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3480652C, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806530, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806534, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806540, 0x08000000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806544, 0x080800, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806548, 0x08000008, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3480654C, 0x0808, UINT_MAX);

		/* DIP: CID*/
		cmdq_task_write_value_addr(pTask, 0x3410A000, 0x16, UINT_MAX);
		/* DIP-NR */
		cmdq_task_write_value_addr(pTask, 0x3410C000, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C068, 0x7FFF, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C06C, 0xFF818006, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C070, 0xC001FFFF, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C074, 0x4, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C004, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C008, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C00C, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C010, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C024, 0x00080800, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C030, 0x08000000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C034, 0x00000008, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C038, 0x08000000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C03C, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C040, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C044, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C048, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C04C, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C050, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C054, 0x08, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C060, 0x08080000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C064, 0x080000, UINT_MAX);

		/* DIP-TOP */
		cmdq_task_write_value_addr(pTask, 0x3410B000, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B04C, 0x31C7FFF0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B050, 0x11FFFFFC, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B054, 0xE, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B008, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B00C, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B010, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B014, 0x00080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B018, 0x08080000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B01C, 0x08, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B020, 0x0808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B024, 0x08080000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B028, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B02C, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B030, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B034, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B038, 0x08080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B03C, 0x00000008, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B040, 0x08, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B044, 0x08080800, UINT_MAX);

		/* PQDIP-A/B */
		cmdq_task_write_value_addr(pTask, 0x34203000, 0x16, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34503000, 0x16, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34203200, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34203214, 0x70, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34503200, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34503214, 0x70, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34203208, 0x080808, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34503208, 0x080808, UINT_MAX);

		/* PQDIPA WDMAO */
		cmdq_task_write_value_addr(pTask, 0x34203400, 0x00000, UINT_MAX);
		if (mtkcam_security_cam_normal_preview_support) {
			cmdq_task_write_value_addr(pTask, 0x34203404, 0x000000, UINT_MAX);
			cmdq_task_write_value_addr(pTask, 0x34203408, 0x0, UINT_MAX);
		} else {
			cmdq_task_write_value_addr(pTask, 0x34203404, 0x08, UINT_MAX);
			cmdq_task_write_value_addr(pTask, 0x34203408, 0x1, UINT_MAX);
		}
		/* PQDIPB WROTO */
		cmdq_task_write_value_addr(pTask, 0x34503400, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34503408, 0x1, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34503404, 0x08, UINT_MAX);

	} else {
		/* ME */
		cmdq_task_write_value_addr(pTask, 0x3460A000, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3460A004, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3460A008, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3460A00C, 0x0, UINT_MAX);

		/* WPE-TNR/WPE_TNR/WPE_LITE */
		cmdq_task_write_value_addr(pTask, 0x34202000, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34505000, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34603000, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34202100, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3420211C, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34505100, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3450511C, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34603100, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3460311C, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34202108, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34202110, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34202114, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34505108, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34505110, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34505114, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34603108, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34603110, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34603114, 0x0, UINT_MAX);


		/* TRAW_ROOT*/
		cmdq_task_write_value_addr(pTask, 0x34703000, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806000, 0x0, UINT_MAX);
		/* TRAW */
		cmdq_task_write_value_addr(pTask, 0x34703500, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703550, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703554, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703558, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3470350C, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3470351C, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703520, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703524, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703528, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3470352C, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703530, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703534, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703540, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703544, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34703548, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3470354C, 0x0, UINT_MAX);

		cmdq_task_write_value_addr(pTask, 0x34806500, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806550, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806554, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806558, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806508, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3480650C, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806510, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3480651C, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806520, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806524, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806528, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3480652C, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806530, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806534, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806540, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806544, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34806548, 0x0, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3480654C, 0x0, UINT_MAX);

		/* DIP: CID*/
		cmdq_task_write_value_addr(pTask, 0x3410A000, 0x0, UINT_MAX);
		/* DIP-NR */
		cmdq_task_write_value_addr(pTask, 0x3410C000, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C068, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C06C, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C070, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C074, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C004, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C008, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C00C, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C010, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C024, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C030, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C034, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C038, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C03C, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C040, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C044, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C048, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C04C, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C050, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C054, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C060, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410C064, 0x0000, UINT_MAX);

		/* DIP-TOP */
		cmdq_task_write_value_addr(pTask, 0x3410B000, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B04C, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B050, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B054, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B008, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B00C, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B010, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B014, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B018, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B01C, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B020, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B024, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B028, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B02C, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B030, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B034, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B038, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B03C, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B040, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x3410B044, 0x0000, UINT_MAX);

		/* PQDIP-A/B */
		cmdq_task_write_value_addr(pTask, 0x34203000, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34503000, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34203200, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34203214, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34503200, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34503214, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34203208, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34503208, 0x0000, UINT_MAX);

		/* PQDIPA WDMAO */
		cmdq_task_write_value_addr(pTask, 0x34203400, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34203404, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34203408, 0x0000, UINT_MAX);
		/* PQDIPB WROTO */
		cmdq_task_write_value_addr(pTask, 0x34503400, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34503408, 0x0000, UINT_MAX);
		cmdq_task_write_value_addr(pTask, 0x34503404, 0x0000, UINT_MAX);
	}

	return 0;
}
