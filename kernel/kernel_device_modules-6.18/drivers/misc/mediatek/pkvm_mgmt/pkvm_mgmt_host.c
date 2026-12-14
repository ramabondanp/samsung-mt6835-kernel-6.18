// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#include <linux/kernel.h>
#include <linux/kvm.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/init.h>

#include <asm/kvm_pkvm.h>
#include <asm/kvm_pkvm_module.h>
#include <pkvm_mgmt/pkvm_mgmt.h>
#include "pkvm_mgmt_host.h"
#include "debug_protection.h"

#undef pr_fmt
#define pr_fmt(fmt) "[PKVM_MGMT]: " fmt
#define PKVM_MGMT_VER	(1)

EXPORT_SYMBOL(kvm_nvhe_sym(hyp_pmm_hal_register));
EXPORT_SYMBOL(kvm_nvhe_sym(hyp_pmm_secure_range));
EXPORT_SYMBOL(kvm_nvhe_sym(hyp_pmm_unsecure_range));
EXPORT_SYMBOL(kvm_nvhe_sym(hyp_pmm_kvm_secure_pages));
EXPORT_SYMBOL(kvm_nvhe_sym(hyp_pmm_kvm_unsecure_pages));
EXPORT_SYMBOL(kvm_nvhe_sym(APC_ImgsensorProtEnable));
EXPORT_SYMBOL(kvm_nvhe_sym(APC_ImgsensorProtDisable));
EXPORT_SYMBOL(kvm_nvhe_sym(APC_CamIspProtEnable));
EXPORT_SYMBOL(kvm_nvhe_sym(APC_CamIspProtDisable));
EXPORT_SYMBOL(kvm_nvhe_sym(SECIO_WRITE));
EXPORT_SYMBOL(kvm_nvhe_sym(SECIO_READ));
EXPORT_SYMBOL(kvm_nvhe_sym(map_module_sglist));

static int hyp_pmm_assign_buffer_v2_hcall;
static int hyp_pmm_unassign_buffer_v2_hcall;
static int hyp_pmm_defragment_hcall;

u32 pkvm_mgmt_get_ver(void)
{
	return PKVM_MGMT_VER;
}
EXPORT_SYMBOL(pkvm_mgmt_get_ver);

static long pkvm_vendor_ioctl(struct file *filp, unsigned int ioctl,
	unsigned long arg)
{
	struct file *kvm_file = NULL;
	int ret = -EPERM;

	do {
		if (unlikely(ioctl != PKVM_VENDOR_IOCTL_ENABLE_SMC)) {
			ret = -EOPNOTSUPP;
			break;
		}

		if (arg > UINT_MAX) {
			ret = -EINVAL;
			break;
		}
		kvm_file = fget(arg);
		if (IS_ERR_OR_NULL(kvm_file)) {
			ret = -EINVAL;
			break;
		}

		ret = pkvm_enable_smc_forwarding(kvm_file);
		if (unlikely(ret != 0)) {
			pr_err("pkvm enable smc forwarding failed\n");
			break;
		}

		pr_info("pkvm enable smc forwarding successfully\n");
		ret = 0;
	} while (false);

	if (!IS_ERR_OR_NULL(kvm_file)) {
		(void)fput(kvm_file);
		kvm_file = NULL;
	}

	return ret;
}

static const struct file_operations pkvm_vendor_ops = {
	.unlocked_ioctl = pkvm_vendor_ioctl,
};

static struct miscdevice pkvm_vendor_dev = {
	MISC_DYNAMIC_MINOR,
	"pkvm_vendor_mtk_tz",
	&pkvm_vendor_ops,
};

static int __init setup_hvc_call(void)
{
	struct arm_smccc_res res;

	hyp_pmm_assign_buffer_v2_hcall = pkvm_register_el2_mod_call(
		kvm_nvhe_sym(hyp_pmm_assign_buffer_v2));
	hyp_pmm_unassign_buffer_v2_hcall = pkvm_register_el2_mod_call(
		kvm_nvhe_sym(hyp_pmm_unassign_buffer_v2));
	hyp_pmm_defragment_hcall = pkvm_register_el2_mod_call(
		kvm_nvhe_sym(hyp_pmm_defragment));

	arm_smccc_1_1_smc(SMC_ID_MTK_PKVM_ADD_HVC,
			  SMC_ID_MTK_PKVM_PMM_ASSIGN_BUFFER_V2,
			  hyp_pmm_assign_buffer_v2_hcall , 0, 0, 0, 0, &res);
	arm_smccc_1_1_smc(SMC_ID_MTK_PKVM_ADD_HVC,
			  SMC_ID_MTK_PKVM_PMM_UNASSIGN_BUFFER_V2,
			  hyp_pmm_unassign_buffer_v2_hcall , 0, 0, 0, 0, &res);
	arm_smccc_1_1_smc(SMC_ID_MTK_PKVM_ADD_HVC,
			  SMC_ID_MTK_PKVM_PMM_DEFRAGMENT,
			  hyp_pmm_defragment_hcall , 0, 0, 0, 0, &res);
	return 0;
}

static int __init pkvm_mgmt_nvhe_init(void)
{
	int ret;

	if (!is_protected_kvm_enabled())
		return 0;

	ret = pkvm_load_el2_module(kvm_nvhe_sym(pkvm_mgmt_hyp_init));
	if (ret) {
		pr_err("pkvm load el2 module failed\n");
		return ret;
	}

	ret = setup_hvc_call();
	if (ret) {
		pr_err("setup_hvc_call failed\n");
		return ret;
	}

	ret = debug_protection_init();
	if (ret) {
		pr_err("protection_debug_init failed\n");
		return ret;
	}

	ret = misc_register(&pkvm_vendor_dev);
	if (!!ret) {
		pr_warn("registering pkvm_vendor_dev failed\n");
		ret = 0;
	}

	pr_info("pkvm_mgmt_nvhe_init successfully\n");
	return 0;
}
module_init(pkvm_mgmt_nvhe_init);
MODULE_LICENSE("GPL");
