// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include <asm/kvm_pkvm_module.h>
#include <linux/arm-smccc.h>
#include "pkvm_isp_hyp.h"
#include "isp_sec_entry.h"

const struct pkvm_module_ops *pkvm_isp_ops;

#undef PFX
#define PFX "[pkvm_isp_hyp]"

void isp_hyp_kbuf_to_sec(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[isp_hyp_kbuf_to_sec]"
	ISP_RETURN ret = 0;

	CAMSYS_SEC_LOG("++");

	regs->regs[0] = SMCCC_RET_SUCCESS;

	ret = isp_kbuf_to_sec(regs);
	if(ret < 0)
		CAMSYS_SEC_LOG("Error! Please check kbuf to sec status!");

	CAMSYS_SEC_LOG("--");
}

void isp_hyp_sethsfcam(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[isp_hyp_sethsfcam]"

	ISP_RETURN ret = 0;

	CAMSYS_SEC_LOG("++");

	regs->regs[0] = SMCCC_RET_SUCCESS;

	ret = isp_config_sethsfcam(regs);

	CAMSYS_SEC_LOG("--");
}

void isp_hyp_sethsfcamsv(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[isp_hyp_sethsfcamsv]"

	ISP_RETURN ret = 0;

	CAMSYS_SEC_LOG("++");

	regs->regs[0] = SMCCC_RET_SUCCESS;

	ret = isp_config_sethsfcamsv(regs);

	CAMSYS_SEC_LOG("--");
}

void isp_hyp_streamon(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[isp_hyp_streamon]"

	ISP_RETURN ret = 0;

	CAMSYS_SEC_LOG("++");

	regs->regs[0] = SMCCC_RET_SUCCESS;
	ret = isp_stream_ctrl(regs);

	CAMSYS_SEC_LOG("--");
}

void isp_hyp_slc_config(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[isp_hyp_slc_config]"

	ISP_RETURN ret = 0;

	CAMSYS_SEC_LOG("++");

	regs->regs[0] = SMCCC_RET_SUCCESS;
	ret = isp_slc_config(regs);

	CAMSYS_SEC_LOG("--");
}

int isp_hyp_init(const struct pkvm_module_ops *ops)
{
#undef FUNC
#define FUNC "[isp_hyp_init]"

	pkvm_isp_ops = ops;

	CAMSYS_SEC_LOG("!");

	return 0;
}
