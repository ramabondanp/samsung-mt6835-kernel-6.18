// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include <asm/kvm_pkvm_module.h>
#include "mapping_attr.h"
#include "handle.h"
#include "mkp_err.h"
#include "emi_mpu.h"
#include "pkvm_mkp_printk.h"

//#define MORE_LOCAL_DEBUG

/* The heart of lookup mapping entry */
static void __mkp_lookup_mapping_entry(u64 ipa, u64 *entry_level, u64 *permission)
{
	int ret;
	u64 descriptor = 0;
	s8 level;

	/* Clear entry_size and permission */
	*entry_level = 0;
	*permission = 0x0;

	/* Query corresponding descriptor */
	ret = module_ops->host_stage2_get_leaf(ipa, &descriptor, &level);
	if (ret)
		MOD_PUTS_V2("[MKP] __mkp_lookup_mapping_entry: failed to get pte");

	BUG_ON(level < 0);
	*entry_level = (u64)level;

	/*
	 * For pkvm, there is a lazy map mechanism only happened to the pte with RWX.
	 * In this case, descriptor will be zero.
	 */
	if (descriptor == 0) {
		*permission |= MT_RW;
		*permission |= MT_MEM;
		*permission |= MT_X;
		return;
	}

	/* Query access permission */
	if (descriptor & S2AP_R)
		*permission |= MT_RD;
	if (descriptor & S2AP_W)
		*permission |= MT_WR;
	if (!(descriptor & S2XN))
		*permission |= MT_X;

	/* Query memory type */
	if (descriptor & S2MT_NORMAL)
		*permission |= MT_MEM;
	else
		*permission |= MT_DEV;
}

/* If the permission is 0 after query, this function will MT_MEM if the handle object was unmapped previously */
static inline void lookup_entry_for_mkp_set_mapping(struct handle_object *hobj, u64 *el, u64 *perm)
{
	__mkp_lookup_mapping_entry(hobj->start, el, perm);

	/* Need S2MT_NORMAL */
	if (*perm == MT_DEV && !not_unmap(hobj->attrset))
		*perm = MT_MEM;
}

/* Apply attr to permission */
static u64 attrset_to_perm(u32 curr_attr, enum attr_type apply_attr)
{
	u64 perm = S2_MEM_DEFAULT_ATTR;

	BUG_ON(perm != KVM_PGTABLE_PROT_RWX);

	/* Check current permission from attrset */
	if (!ro_is_not_applied(curr_attr))
		perm &= ~MT_WR;

	if (!rw_is_not_applied(curr_attr))
		perm |= MT_RW;

	if (!nx_is_not_applied(curr_attr)) {
		perm &= ~MT_X;
	}

	if (!_x_is_not_applied(curr_attr)) {
		perm &= ~MT_AXN;
		perm |= MT_X;
	}

	/* Apply attr to permission */
	switch (apply_attr) {
	case ATTR_RO:
		perm &= ~MT_WR;
		break;
	case ATTR_RW:
		perm |= MT_RW;
		break;
	case ATTR_NX:
		perm &= ~MT_X;
		break;
	case ATTR__X:
		perm &= ~MT_AXN;
		perm |= MT_X;
		break;
	default:
		MOD_PUTS_V2("No support for attr currently:", apply_attr);
		/* Nothing change */
	}

#ifdef MORE_LOCAL_DEBUG
	MOD_PUTS_V2("To apply permission:", perm);
#endif
	return perm;
}

#define PMD_PAGES	(1UL << (PMD_SHIFT - PAGE_SHIFT))

/* Helpers to update EL1S2 page table permission (IPA == PA). It is set only for non device type. */
static int mkp_set_mapping_prot(u32 policy, u64 start, u64 size, u64 perm)
{
	u64 pfn = start >> PAGE_SHIFT;
	int nr_pages = size >> PAGE_SHIFT;
	int ret = -1;
	bool bypass_fail = (nr_pages == 1) ? true : false;

#ifdef MORE_LOCAL_DEBUG
	/* Remove device type */
	if (perm & MT_DEV) {
		MOD_PUTS_V2("Device type is not allowed in mkp_set_mapping_prot!", start);
		perm &= ~MT_DEV;
	} else {
		MOD_PUTS_V2("mkp_set_mapping_prot:", policy, start, perm);
	}
#endif

	/* Do fine-grained settings to bypass hypervisor parts (hyp text or data) */
	if (policy == MKP_POLICY_KERNEL_CODE ||
	    policy == MKP_POLICY_KERNEL_RODATA ||
	    policy == MKP_POLICY_MKP) {

		do {
			/* Reset ret to mark new iteration */
			ret = -1;

			/* Update PMD-size mapping */
			if (IS_ALIGNED(pfn, PMD_PAGES) && nr_pages >= PMD_PAGES) {
				ret = module_ops->host_stage2_mod_prot(pfn, perm, PMD_PAGES, false);

				/* Update nr_pages when success */
				if (!ret) {
					pfn += PMD_PAGES;
					nr_pages -= PMD_PAGES;
				}
#ifdef MORE_LOCAL_DEBUG
				else {
					MOD_PUTS_V2("The PMD-size region may contain non-pKVM mappings for:", pfn);
				}
#endif
			}

			/* Update PAGE-size mapping */
			if (ret < 0) {
				ret = module_ops->host_stage2_mod_prot(pfn, perm, 1, false);

#ifdef MORE_LOCAL_DEBUG
				if (ret < 0)
					MOD_PUTS_V2("The PAGE-size region may contain non-pKVM mappings for:", pfn);
#endif
				/* Update nr_pages no matter whether it's success or fail */
				pfn++;
				nr_pages--;
			}

			/* If the hyp text or data is the last one of the region, just bypass it */
			if (nr_pages == 0 && ret < 0) {
#ifdef MORE_LOCAL_DEBUG
				MOD_PUTS_V2("The last one of the region contains non-pKVM mapping.");
#endif
				bypass_fail = true;
			}

		} while (nr_pages > 0);

	} else {
		ret = module_ops->host_stage2_mod_prot(pfn, perm, nr_pages, false);
#ifdef MORE_LOCAL_DEBUG
		if (ret < 0)
			MOD_PUTS_V2("The region may contain non-pKVM mappings for:", pfn, nr_pages);
#endif
	}

	/* Bypass fail when the region is fully overlapped with hyp text */
	if (bypass_fail) {
#ifdef MORE_LOCAL_DEBUG
		MOD_PUTS_V2("mkp_set_mapping_prot - the region is fully overlapped with hyp text.");
#endif
		ret = 0;
	}

	return ret;
}

/* for HVC_FUNC_SET_MAPPING_RO */
int mkp_set_mapping_ro(u32 policy, u32 handle)
{
	struct handle_object *handle_obj;
	int ret = 0;

	/* Before operation, we need to take out handle */
	handle_obj = take_out_handle(handle);

	/* Is handle valid */
	if (handle_obj == NULL) {
		ret = ERR_INVALID_HANDLE;
		goto out;
	}

	/* Do validation */
	ret = validate_handle(handle_obj, policy, /* Nothing to check */0, false);
	if (ret != 0)
		goto out;

	/* Has RO been applied */
	if (ro_is_not_applied(handle_obj->attrset)) {
		u64 perm;
		bool no_hw_access = policy_has_no_hw_access(policy);

		/* Translate attr to permission */
		perm = attrset_to_perm(handle_obj->attrset, ATTR_RO);

		/* Check whether it's applied for memory */
		if (no_hw_access)
			ret = mkp_set_mapping_prot(policy, handle_obj->start, handle_obj->size, perm);

		/* Update attrset if applied successfully */
		if (!ret) {
			handle_obj->attrset = to_apply_ro(handle_obj->attrset);

			/* MPU Kernel Protection region setup */
			if (policy == MKP_POLICY_KERNEL_CODE) {
				if (emi_kp_set_protection(handle_obj->start, handle_obj->start + handle_obj->size,
						KP_RGN_KERNEL_CODE, MKP_KERNEL))
					MOD_PUTS_V2("[MKP] emi_kp_set_protection for kernel code fail.");
			} else if (policy == MKP_POLICY_KERNEL_RODATA) {
				if (emi_kp_set_protection(handle_obj->start, handle_obj->start + handle_obj->size,
						KP_RGN_KERNEL_RODATA, MKP_KERNEL))
					MOD_PUTS_V2("[MKP] emi_kp_set_protection for kernel rodata fail.");
			}
		}
	}

out:
	/* After operation, we need to put back handle */
	put_back_handle(handle_obj);

	return ret;
}

/* for HVC_FUNC_SET_MAPPING_RW */
int mkp_set_mapping_rw(u32 policy, u32 handle)
{
	struct handle_object *handle_obj;
	int ret = 0;

	/* Before operation, we need to take out handle */
	handle_obj = take_out_handle(handle);

	/* Is handle valid */
	if (handle_obj == NULL) {
		ret = ERR_INVALID_HANDLE;
		goto out;
	}

	/* Do validation */
	ret = validate_handle(handle_obj, policy, ro_is_not_applied(handle_obj->attrset) ? 0 : NO_UPGRADE_TO_WRITE, false);
	if (ret != 0)
		goto out;

	/* Has RW been applied */
	if (rw_is_not_applied(handle_obj->attrset)) {
		u64 perm;
		bool no_hw_access = policy_has_no_hw_access(policy);

		/* Translate attr to permission */
		perm = attrset_to_perm(handle_obj->attrset, ATTR_RW);

		/* Check whether it's applied for memory */
		if (no_hw_access)
			ret = mkp_set_mapping_prot(policy, handle_obj->start, handle_obj->size, perm);

		/* Update attrset if applied successfully */
		if (!ret)
			handle_obj->attrset = to_apply_rw(handle_obj->attrset);
	}

out:
	/* After operation, we need to put back handle */
	put_back_handle(handle_obj);

	return ret;

}

/* for HVC_FUNC_SET_MAPPING_NX */
int mkp_set_mapping_nx(u32 policy, u32 handle)
{
	struct handle_object *handle_obj;
	int ret = 0;

	/* Before operation, we need to take out handle */
	handle_obj = take_out_handle(handle);

	/* Is handle valid */
	if (handle_obj == NULL) {
		ret = ERR_INVALID_HANDLE;
		goto out;
	}

	/* Do validation */
	ret = validate_handle(handle_obj, policy, /* Nothing to check */0, false);
	if (ret != 0)
		goto out;

	/* Has NX been applied */
	if (nx_is_not_applied(handle_obj->attrset)) {
		u64 perm;
		bool no_hw_access = policy_has_no_hw_access(policy);

		/* Translate attr to permission */
		perm = attrset_to_perm(handle_obj->attrset, ATTR_NX);

		/* Check whether it's applied for memory */
		if (no_hw_access)
			ret = mkp_set_mapping_prot(policy, handle_obj->start, handle_obj->size, perm);

		/* Update attrset if applied successfully */
		if (!ret)
			handle_obj->attrset = to_apply_nx(handle_obj->attrset);
	}

out:
	/* After operation, we need to put back handle */
	put_back_handle(handle_obj);

	return ret;

}

/* for HVC_FUNC_SET_MAPPING_X */
int mkp_set_mapping_x(u32 policy, u32 handle)
{
	struct handle_object *handle_obj;
	int ret = 0;

	/* Before operation, we need to take out handle */
	handle_obj = take_out_handle(handle);

	/* Is handle valid */
	if (handle_obj == NULL) {
		ret = ERR_INVALID_HANDLE;
		goto out;
	}

	/* Do validation */
	ret = validate_handle(handle_obj, policy, nx_is_not_applied(handle_obj->attrset) ? 0 : NO_UPGRADE_TO_EXEC, false);
	if (ret != 0)
		goto out;

	/* Has X been applied */
	if (_x_is_not_applied(handle_obj->attrset)) {
		u64 perm;
		bool no_hw_access = policy_has_no_hw_access(policy);

		/* Translate attr to permission */
		perm = attrset_to_perm(handle_obj->attrset, ATTR__X);

		/* Check whether it's applied for memory */
		if (no_hw_access)
			ret = mkp_set_mapping_prot(policy, handle_obj->start, handle_obj->size, perm);

		/* Update attrset if applied successfully */
		if (!ret)
			handle_obj->attrset = to_apply__x(handle_obj->attrset);
	}

out:
	/* After operation, we need to put back handle */
	put_back_handle(handle_obj);

	return ret;

}

/*
 * For HVC_FUNC_CLEAR_MAPPING -
 * No similar callbacks provided by pKVM, change it for validation only.
 */
int mkp_clear_mapping(u32 policy, u32 handle)
{
	struct handle_object *handle_obj;
	int ret = 0;

	/* Before operation, we need to take out handle */
	handle_obj = take_out_handle(handle);

	/* Is handle valid */
	if (handle_obj == NULL) {
		ret = ERR_INVALID_HANDLE;
		goto out;
	}

	/* Do validation - block all existing policies with known CHARs. */
	ret = validate_handle(handle_obj, policy, POLICY_CHAR_MASK, false);
	if (ret != 0)
		goto out;

	/* Has unmap been applied */
	if (not_unmap(handle_obj->attrset)) {

#if 0
		/*
		 * No similar callbacks for the implementation -
		 * host_donate_hyp will mark page's host state to be PKVM_NOPAGE.
		 * When users want to map it again w/o hyp_donate_host, the ops will fail.
		 */

		u64 pfn;
		int nr_pages;

		/* IPA == PA */
		nr_pages = handle_obj->size >> PAGE_SHIFT;
		pfn = handle_obj->start >> PAGE_SHIFT;
		ret = module_ops->host_donate_hyp(pfn, nr_pages);
#else
		/*
		 * Mark it as zero permission -
		 *
		 * Suppose start:nr_pages is 45fd00000:1, then the result will be listed as follows,
		 *
		 * PTE before
		 * 0x000000045fc20000-0x0000000460000000        3968K 3   R W X
		 *
		 * PTE after
		 * 0x000000045fc20000-0x000000045fd00000         896K 3   R W X
		 * 0x000000045fd00000-0x000000045fd01000           4K 3
		 * 0x000000045fd01000-0x0000000460000000        3068K 3   R W X
		 *
		 * Because its owner ship is not changed to PKVM_NOMAP, so it can be restored by above mapping APIs.
		 */
		ret = mkp_set_mapping_prot(policy, handle_obj->start, handle_obj->size, 0);
#endif

		/* Update attrset if applied successfully */
		if (!ret)
			handle_obj->attrset = to_apply_unmap(handle_obj->attrset);
	}

out:
	/* After operation, we need to put back handle */
	put_back_handle(handle_obj);

	return ret;
}

/* for HVC_FUNC_LOOKUP_MAPPING_ENTRY */
int mkp_lookup_mapping_entry(u32 policy, u32 handle, u64 *entry_size, u64 *permission)
{
#define PERM_R	(0b100)
#define PERM_W	(0b010)
#define PERM_X	(0b001)

	struct handle_object *handle_obj;
	int ret = 0;
	u64 perm, entry_level, perm_rwx = 0;

	/* Before operation, we need to take out handle */
	handle_obj = take_out_handle(handle);

	/* Is handle valid */
	if (handle_obj == NULL) {
		ret = ERR_INVALID_HANDLE;
		goto out;
	}

	/* Do validation */
	ret = validate_handle(handle_obj, policy, nx_is_not_applied(handle_obj->attrset) ? 0 : NO_UPGRADE_TO_EXEC, false);
	if (ret != 0)
		goto out;

	/* Look up the current permission */
	__mkp_lookup_mapping_entry(handle_obj->start, &entry_level, &perm);
	*entry_size = BIT(ARM64_HW_PGTABLE_LEVEL_SHIFT(entry_level));

	/* Transform to (R: 100b, W:010b, X: 001b) */
	if ((perm & MT_RD) == MT_RD)
		perm_rwx |= PERM_R;
	if ((perm & MT_WR) == MT_WR)
		perm_rwx |= PERM_W;
	if ((perm & MT_AXN) == 0)
		perm_rwx |= PERM_X;

	/* Return result */
	*permission = perm_rwx;

out:
	/* After operation, we need to put back handle */
	put_back_handle(handle_obj);
	return ret;

#undef	PERM_R
#undef	PERM_W
#undef	PERM_X
}

/* Recover to original S2 mapping attrs for MT_MEM */
int reset_to_s2_mapping_attrs(struct handle_object *obj)
{
	u64 el, perm;
	int ret = 0;

	/* Look up the current permission */
	__mkp_lookup_mapping_entry(obj->start, &el, &perm);
	if (perm == KVM_PGTABLE_PROT_RWX)
		goto out;

	/* Recover to original S2 mapping attrs for MT_MEM */
	ret = mkp_set_mapping_prot(obj->policy, obj->start, obj->size, KVM_PGTABLE_PROT_RWX);

	/* Reset attrset */
	obj->attrset = ATTR_SET_DEFAULT;
out:
	return ret;
}
