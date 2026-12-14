// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include <asm/kvm_pkvm_module.h>
#include <linux/arm-smccc.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <pkvm_mgmt/pkvm_mgmt.h>
#include "pkvm_isp_host.h"

static int isp_hvc_register(void)
{
	struct arm_smccc_res res;
	int ret;

	ret = pkvm_register_el2_mod_call(kvm_nvhe_sym(isp_hyp_sethsfcam));
	arm_smccc_1_1_smc(SMC_ID_MTK_PKVM_ADD_HVC,
		SMC_ID_MTK_PKVM_ISP_SETHSFCAM, ret, 0, 0, 0, 0, &res);

	ret = pkvm_register_el2_mod_call(kvm_nvhe_sym(isp_hyp_sethsfcamsv));
	arm_smccc_1_1_smc(SMC_ID_MTK_PKVM_ADD_HVC,
		SMC_ID_MTK_PKVM_ISP_SETHSFCAMSV, ret, 0, 0, 0, 0, &res);

	ret = pkvm_register_el2_mod_call(kvm_nvhe_sym(isp_hyp_streamon));
	arm_smccc_1_1_smc(SMC_ID_MTK_PKVM_ADD_HVC,
		SMC_ID_MTK_PKVM_ISP_STREAMON, ret, 0, 0, 0, 0, &res);

	ret = pkvm_register_el2_mod_call(kvm_nvhe_sym(isp_hyp_slc_config));
	arm_smccc_1_1_smc(SMC_ID_MTK_PKVM_ADD_HVC,
		SMC_ID_MTK_PKVM_ISP_SLC_CONFIG, ret, 0, 0, 0, 0, &res);

	ret = pkvm_register_el2_mod_call(kvm_nvhe_sym(isp_hyp_kbuf_to_sec));
	arm_smccc_1_1_smc(SMC_ID_MTK_PKVM_ADD_HVC,
		SMC_ID_MTK_PKVM_ISP_BUF_SEND, ret, 0, 0, 0, 0, &res);

	return 0;
}
static int __init isp_nvhe_init(void)
{
	int ret;

	if (!is_protected_kvm_enabled()) {
		pr_info(PFX "%s: skip to init pkvm isp module\n", __func__);
		return 0;
	}

	ret = pkvm_load_el2_module(kvm_nvhe_sym(isp_hyp_init));
	if (ret) {
		pr_info(PFX "%s: failed to load pkvm isp module, ret %d\n", __func__, ret);
		return ret;
	}

	ret = isp_hvc_register();
	if (ret) {
		pr_info(PFX "%s: failed to register isp hvc, ret %d\n", __func__, ret);
		return ret;
	}

	pr_info(PFX "%s: success to load pkvm isp module\n", __func__);

	return 0;
}

EXPORT_SYMBOL(kvm_nvhe_sym(get_chk_va));

module_init(isp_nvhe_init);
MODULE_LICENSE("GPL");
