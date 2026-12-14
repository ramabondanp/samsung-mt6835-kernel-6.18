/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef __LINUX_PMIC_HYP_H
#define __LINUX_PMIC_HYP_H

#include <linux/arm-smccc.h>
#include <linux/soc/mediatek/mtk_sip_svc.h>

#define CMD_TYPE(type) (type & 0xf)
#define REG_SMC_CMDA(vm_id, pmic_type, sid, reg_handle, opc, boot_on_off) \
			(((uint64_t)vm_id << 32) + ((uint64_t)pmic_type << 16) \
			+ ((uint64_t)sid << 12) + ((uint64_t)reg_handle << 4) + \
			((uint64_t)opc << 1) + ((uint64_t)boot_on_off))

#define PMIF_BYTECNT_MAX  2
#define SPMI_SMC_CMDA(vm_id, opc, cmd)  (((uint64_t)vm_id << 12) + ((uint64_t)opc << 8) + cmd)

#define REG_LOG_ENABLE 0
#define SPMI_LOG_ENABLE 1

#if REG_LOG_ENABLE
#define REG_LOG(fmt, arg...) pr_notice(fmt, ##arg)
#else
#define REG_LOG(fmt, arg...) pr_debug(fmt, ##arg)
#endif

#if SPMI_LOG_ENABLE
#define SPMI_LOG(fmt, arg...) pr_notice(fmt, ##arg)
#else
#define SPMI_LOG(fmt, arg...) pr_debug(fmt, ##arg)
#endif

struct pmif_req {
	uint8_t sid;
	uint8_t opc;
	uint16_t addr;
	uint32_t data;
	uint8_t len;
};

enum PMIC_VM_SUPPORT {
	VM_AND = 0,
	VM_TBOX,
	VM_SOS,
	VM_ATF,
	VM_COUNT,
};

enum mtk_pmic_cmd_type {
	MTK_REG_CTRL = 0,
	MTK_SPMI_CTRL,
	MTK_MAX_CTRL_TYPE,
};

enum mtk_pmic_cmd_op {
	MTK_REG_DIS = 0,
	MTK_REG_EN,
	MTK_SPMI_READ,
	MTK_SPMI_WRITE,
	MTK_SPMI_ARB,
	MTK_HYP_PMIC_RESET,
	MTK_MAX_OP_CMD,
};

#if IS_ENABLED(CONFIG_HYPER_VM_UOS)
#define VM_ID VM_AND
#endif

#if IS_ENABLED(CONFIG_HYPER_SOS)
#define VM_ID VM_SOS
#endif

#if IS_ENABLED(CONFIG_HYPER_YOCTO_UOS)
#define VM_ID VM_TBOX
#endif

#endif /* __LINUX_PMIC_HYP_H */
