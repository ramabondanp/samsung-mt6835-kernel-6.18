// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#include <asm/alternative-macros.h>
#include <asm/kvm_host.h>
#include <asm/kvm_pkvm_module.h>
#include <linux/arm-smccc.h>

#include <pkvm_mgmt/pkvm_mgmt.h>
#include <nvhe/spinlock.h>
#include "include/pkvm_ctrl.h"
#include "include/hyp_pmm.h"
#include "pkvm_mgmt_hyp.h"

#undef memcpy
#undef memset

/*
 * Here saves all el2 smc call ids for blocking any invalid el1 smc
 * call to use el2 smc call ids
 */
static const uint64_t el2_smc_id_list[] = {
	MTK_SIP_HYP_MPU_PERM_SET,     MTK_SIP_HYP_DEVAPC_CTRL,
	MTK_SIP_HYP_APUSYS_CTRL,      MTK_SIP_HYP_MPU_FEAT_PERM_SET,
	MTK_SIP_HYP_GET_RND,	      MTK_SIP_HYP_STATIC_SECMEM_GET,
	MTK_SIP_HYP_SECIO_WRITE,      MTK_SIP_HYP_SECIO_READ,
	MTK_SIP_HYP_EL3_ERET_DONE,    MTK_SIP_HYP_IOMPU_CONTROL,
	MTK_SIP_HYP_KP_CONTROL,	      MTK_SIP_HYP_IMPU_CONTROL,
	MTK_SIP_HYP_IOMMU_GZ_CONTROL, MTK_SIP_HYP_SMMU_CONTROL,
	MTK_SIP_HYP_SMPU_CONTROL,     MTK_SIP_HYP_UFS_CONTROL,
	MTK_SIP_HYP_PKVM_CONTROL,     MTK_SIP_HYP_CMDQ_CONTROL,
};

struct nlist {
	u64 key;
	int val;
};

#define HVC_TABLE_SIZE 64
const struct pkvm_module_ops *pkvm_ops;
static struct nlist hvc_table[HVC_TABLE_SIZE];
static u32 hvc_cur_index;
static hyp_spinlock_t handler_glist_lock;

#ifdef memcpy
#undef memcpy
#endif

#define CALL_FROM_OPS(fn, ...) pkvm_ops->fn(__VA_ARGS__)

#define ARM_SMCCC_SMC_32_OR_64(smc_val)                                        \
	((smc_val) & ~(ARM_SMCCC_SMC_64 << ARM_SMCCC_CALL_CONV_SHIFT))

void *memcpy(void *dst, const void *src, size_t count)
{
	return CALL_FROM_OPS(memcpy, dst, src, count);
}

#define SMC_ACCEPT_SECURE_BUF	0x123

static int add_hvc(u64 smc_id, int hvc_id)
{
	int ret = 0;
	hyp_spin_lock(&handler_glist_lock);
	if (hvc_cur_index >= HVC_TABLE_SIZE)
		ret = -1;
	else {
		hvc_table[hvc_cur_index].key = smc_id;
		hvc_table[hvc_cur_index].val = hvc_id;
		hvc_cur_index++;
	}
	hyp_spin_unlock(&handler_glist_lock);

	return ret;
}

static int lookup_hvc(u64 smc_id)
{
	int i = 0;
	int max_size = hvc_cur_index < HVC_TABLE_SIZE ? hvc_cur_index : HVC_TABLE_SIZE;

	for (i = 0; i < max_size; i++) {
		if (hvc_table[i].key == smc_id)
			return hvc_table[i].val;
	}
	return -1;
}

static bool check_ffa_call(u64 func_id)
{
	/* remove maximum bit from the function num field */
	func_id &= ~0x8000UL;

	return ARM_SMCCC_IS_FAST_CALL(func_id) &&
	       ARM_SMCCC_OWNER_NUM(func_id) == ARM_SMCCC_OWNER_STANDARD &&
	       ARM_SMCCC_FUNC_NUM(func_id) >= FFA_MIN_FUNC_NUM &&
	       ARM_SMCCC_FUNC_NUM(func_id) <= FFA_MAX_FUNC_NUM;
}

static bool mtk_smc_handler(struct user_pt_regs *ctxt)
{
	__u64 *regs = ctxt->regs;
	u64 smc_id = regs[0] & ~ARM_SMCCC_CALL_HINTS;
	u64 smc_key_id;
	int hvc_id;
	size_t i = 0;

	if (check_ffa_call(smc_id)) {
		ctxt->regs[0] &= ~0x8000UL;
		return false;
	}

	for (i = 0; i < ARRAY_SIZE(el2_smc_id_list); i++) {
		if (ARM_SMCCC_SMC_32_OR_64(smc_id) ==
		    ARM_SMCCC_SMC_32_OR_64(el2_smc_id_list[i]))
			return true;
	}

	hvc_id = lookup_hvc(smc_id);
	if (hvc_id != -1) {
		regs[1] = hvc_id;
		return true;
	}

	switch (smc_id){
	case SMC_ID_MTK_PKVM_ADD_HVC:
		hvc_id = lookup_hvc(smc_id);
		if (hvc_id != -1) {
			regs[0] = (u64)SMC_RET_MTK_PKVM_SMC_HANDLER_DUPLICATED_ID;
			regs[1] = hvc_id;
			return true;
		}

		smc_key_id = regs[1];
		if (regs[2] > INT_MAX) {
			regs[0] = SMC_RET_MTK_PKVM_SMC_HANDLER_INVALID_HVC_ID;
			return true;
		}
		hvc_id = (int)regs[2];
		if (add_hvc(smc_key_id, hvc_id)) {
			regs[0] = (u64)SMC_RET_MTK_PKVM_SMC_HANDLER_OUT_OF_HVC_COUNT;
			regs[1] = hvc_id;
		}

		return true;
	}
	return false;
}

/* For pkvm print */
void pkvm_print_tfa_char(const char ch)
{
	arm_smccc_1_1_smc(MTK_SIP_HYP_PKVM_CONTROL, PKVM_HYP_PUTS, (unsigned long)(unsigned char)ch, 0, 0);
}

static enum pkvm_smc_handler_ret smc_handler(struct arm_smccc_1_2_regs *regs,
					     struct arm_smccc_1_2_regs *res,
					     pkvm_handle_t handle)
{
	u64 ipa, nr_pages;
	int ret;

	// ops->memcpy((void *)res, (void *)regs, sizeof(*res));
	memcpy((void *)res, (void *)regs, sizeof(*res));

	if (regs->a0 != SMC_ACCEPT_SECURE_BUF)
		return GUEST_SMC_NOT_HANDLED;

	/* TODO: validate guest identity using @handle !*/

	ipa = regs->a1;
	nr_pages = regs->a2;
	ret = pkvm_ops->guest_accept_module_prot_page(ipa, nr_pages);
	if (ret == -ENOMEM)
		return GUEST_SMC_NEED_TOPUP;

	res->a0 = (u64)ret;

	return GUEST_SMC_HANDLED;
}

enum pkvm_smc_handler_ret tz_guest_smc_handler(struct arm_smccc_1_2_regs *args,
		struct arm_smccc_1_2_regs *res, pkvm_handle_t handle)
{
	if (args->a0 != MTK_SIP_HYP_PKVM_CONTROL)
		return GUEST_SMC_NOT_HANDLED;

	arm_smccc_1_2_smc(args, res);

	return GUEST_SMC_HANDLED;
}

static int module_owned_fault_handler(u64 phys, u64 ipa, u64 size, pkvm_handle_t handle)
{
	/* TODO: check the pfn ! */

	return 0;
}

int pkvm_mgmt_hyp_init(const struct pkvm_module_ops *ops)
{
	int ret;

	pkvm_ops = ops;

	hyp_spin_lock_init(&handler_glist_lock);

	ops->register_serial_driver(pkvm_print_tfa_char);

	ret = ops->register_host_smc_handler(mtk_smc_handler);
	if (ret) {
		MOD_PUTS_V2("register smc hanlder failed. ret =", ret);
		return ret;
	}

	ret = ops->register_guest_smc_handler(smc_handler);
	if (ret)
		return ret;

	ret = ops->register_guest_accept_module_owned_handler(module_owned_fault_handler);
	if (ret)
		return ret;

	ret = ops->register_guest_smc_handler(tz_guest_smc_handler);
	if (ret) {
		ops->puts("register trustzone guest smc handler failed");
		ops->putx64(ret);
		return ret;
	}

	ret = hyp_pmm_init();
	if (ret) {
		MOD_PUTS_V2("hyp_pmm_init failed. ret =", ret);
		return ret;
	}

	register_cpu_hal();

	return 0;
}
