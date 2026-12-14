// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#include <asm/kvm_mmu.h>
#include <asm/kvm_pkvm_module.h>
#include <linux/arm-smccc.h>
#include <nvhe/iommu.h>
#include <include/export.h>

#include "include/hypmmu.h"
#include "include/mtk-iommu.h"

#define DEBUG_KVM_IOMMU 0

static bool snapshot_done;

static int _init(pkvm_handle_t drv_id)
{
	return 0;
}

static int _alloc_domain(pkvm_handle_t iommu_id, struct kvm_hyp_iommu_domain *domain, int type)
{
	return 0;
}

static void _free_domain(struct kvm_hyp_iommu_domain *domain)
{
}

static int _attach_dev(pkvm_handle_t iommu, struct kvm_hyp_iommu_domain *domain,
			  pkvm_handle_t dev, u32 pasid, u32 pasid_bits, unsigned long flags)
{
	return 0;
}

static int _detach_dev(pkvm_handle_t iommu, struct kvm_hyp_iommu_domain *domain,
			  pkvm_handle_t dev, u32 pasid)
{
	return 0;
}

static bool _dabt_handler(struct user_pt_regs *regs, u64 esr, u64 addr)
{
	return mtkiommu_dabt_handler(regs, esr, addr);
}

static void _iotlb_sync(struct kvm_hyp_iommu_domain *domain,
			     struct iommu_iotlb_gather *gather)
{
}

static struct kvm_pmm_ipc percpu_pmm_ipc[MAX_CPUS];

static int _host_stage2_idmap(
				       phys_addr_t start, phys_addr_t end,
				       int prot)
{
	u64 size, idx;
	u8 order, cpuid;
	struct kvm_pmm_ipc *percpu;

	/* ignore if it's in mmio */
	if (prot & IOMMU_MMIO)
		return 0;
	/* skip when snapshot not done */
	if (!snapshot_done)
		return 0;

	size = end - start;
	order  = get_order(size);
	cpuid = get_cpu_id();
	percpu = &percpu_pmm_ipc[cpuid];

	/* gathering pages */
	idx = percpu->index++;
	percpu->pmm_ipc[idx] = PMM_MSG_ENTRY(start, order);

#if (DEBUG_KVM_IOMMU >= 2)
	MOD_PUTS3("host_s2_idmap start end prot", start, end, prot);
#endif
	return 0;
}

static void _host_stage2_idmap_complete(bool map)
{
	u8 cpuid;
	struct kvm_pmm_ipc *percpu;
	u8 attr;

	if (!snapshot_done)
		return;

	cpuid = get_cpu_id();
	percpu = &percpu_pmm_ipc[cpuid];

	if (!percpu->index)
		return;

	if (!map) {
		attr = HYP_PMM_ATTR_PROT_MEM;
		hyp_pmm_kvm_secure_pages(&percpu->pmm_ipc[0], percpu->index, attr);
	} else
		hyp_pmm_kvm_unsecure_pages(&percpu->pmm_ipc[0], percpu->index, 0);

	//MOD_PUTS2("cpuid idx", cpuid, idx);
	percpu->index = 0;

#if (DEBUG_KVM_IOMMU)
	//MOD_PUTS1("host_s2_idmap_complete map", map);
	//if (!map)
	//	MOD_PUTS1("host_s2_idmap_complete unmap", map);
#endif
}

struct kvm_iommu_ops hypmmu_ops = {
	.init						= _init,
	.alloc_domain				= _alloc_domain,
	.free_domain				= _free_domain,
	.attach_dev					= _attach_dev,
	.detach_dev					= _detach_dev,
	.dabt_handler				= _dabt_handler,
	.iotlb_sync					= _iotlb_sync,
	.host_stage2_idmap			= _host_stage2_idmap,
	.host_stage2_idmap_complete	= _host_stage2_idmap_complete,
};

void iommu_finalise(struct user_pt_regs *regs)
{
#if (DEBUG_KVM_IOMMU)
	MOD_PUTS("iommu_finalise");
#endif

	snapshot_done = true;

	regs->regs[0] = SMCCC_RET_SUCCESS;
}
