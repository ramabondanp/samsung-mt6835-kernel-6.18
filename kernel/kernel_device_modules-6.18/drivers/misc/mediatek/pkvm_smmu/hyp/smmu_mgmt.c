// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#include <asm/kvm_pkvm_module.h>
#include <linux/arm-smccc.h>
#include <linux/kernel.h>
#include <linux/types.h>
#include <nvhe/iommu.h>
#include <nvhe/memory.h>
#include <nvhe/spinlock.h>

#include "arch_spinlock.h"
#include "arm_smmuv3.h"
#include "list.h"
#include "malloc.h"
#include "mpool.h"
#include "smmu.h"
#include "smmu_mgmt.h"

#ifdef phys_to_virt
#undef phys_to_virt
#endif

#define CARVEDOUT_OUT_OF_DRAM_RANGE 0
#define TFA_SMMU_INFO_DUMP 0

struct smmu_vm_locked {
	struct smmu_vm *vm;
};

struct smmu_free_page {
	struct list_head node;
	void *page_ptr;
};

struct smmu_hyp_vms smmu_vm_data;
struct mpool smmu_mpool;

/* Global STE */
paddr_t global_ste_pa;
void *global_ste;
size_t global_ste_sz;
/* CMDQ */
static void *smmu_cmdqs[CMDQ_NUM];

uint64_t _s2_ps_bits = OAS_36BITS;
uint64_t _pa_bits = 36;
uint64_t _ias = 36;

bool smmu_skip_flush;
// extern const struct pkvm_module_ops *pkvm_smmu_ops;
static struct spinlock_t free_page_lock;
static struct list_head pending_free_list;

static inline __must_check bool nvhe_check_data_corruption(bool v)
{
	return v;
}

#define NVHE_CHECK_DATA_CORRUPTION(condition)                                  \
	nvhe_check_data_corruption(({                                          \
		bool corruption = unlikely(condition);                         \
		if (corruption) {                                              \
			if (IS_ENABLED(CONFIG_BUG_ON_DATA_CORRUPTION)) {       \
				WARN_ON(1);                                     \
			} else                                                 \
				WARN_ON(1);                                    \
		}                                                              \
		corruption;                                                    \
	}))

/* The predicates checked here are taken from lib/list_debug.c. */

__list_valid_slowpath bool __list_add_valid_or_report(struct list_head *new,
						      struct list_head *prev,
						      struct list_head *next)
{
	if (NVHE_CHECK_DATA_CORRUPTION(next->prev != prev) ||
	    NVHE_CHECK_DATA_CORRUPTION(prev->next != next) ||
	    NVHE_CHECK_DATA_CORRUPTION(new == prev || new == next))
		return false;

	return true;
}

__list_valid_slowpath bool
__list_del_entry_valid_or_report(struct list_head *entry)
{
	struct list_head *prev, *next;

	prev = entry->prev;
	next = entry->next;

	if (NVHE_CHECK_DATA_CORRUPTION(next == LIST_POISON1) ||
	    NVHE_CHECK_DATA_CORRUPTION(prev == LIST_POISON2) ||
	    NVHE_CHECK_DATA_CORRUPTION(prev->next != entry) ||
	    NVHE_CHECK_DATA_CORRUPTION(next->prev != entry))
		return false;

	return true;
}

#define MPOOL_ALLOC_CONTIG(sz)                                                 \
	mpool_alloc_contiguous(&smmu_mpool, PAGES(sz), 1)

#define SID_255 (255UL)

/* default map 2MB or 4KB granule for debug or test */
static void mm_vm_identity_map_gran(struct mm_ptable_b *t, paddr_t begin,
				    paddr_t end, uint32_t mode,
				    struct mpool *ppool, paddr_t *ipa,
				    uint32_t ipa_gran)
{
	uint64_t base;
	uint64_t remain_size, entry_size;

	base = begin;
	entry_size = ipa_gran;

	if (begin >= end)
		return;
	remain_size = end - base;
	while (remain_size >= entry_size) {
		/* Check for overflow before addition */
		if (entry_size > (~0ULL - base)) {
			PKVM_SMMU_MOD_PUTS(
				"mm_vm_identity_map_gran: overflow detected");
			return;
		}
		mm_vm_identity_map(t, base, base + entry_size, mode,
				   &smmu_mpool, NULL);
		remain_size -= entry_size;
		base += entry_size;
	}
	if (remain_size > 0) {
		/* Use end directly: base + remain_size equals end by construction */
		mm_vm_identity_map(t, base, end, mode, &smmu_mpool, NULL);
	}
}

struct smmu_hyp_vms *get_vms_data(void)
{
	return &smmu_vm_data;
}

struct smmu_vm *get_vm(uint16_t vmid)
{
	if (vmid >= VMID_MAX) {
		PKVM_SMMU_MOD_PUTS("[ERROR]Invalid vmid=", vmid);
		return NULL;
	}

	return &get_vms_data()->vms[vmid];
}

static struct smmu_vm_locked smmu_vm_lock(struct smmu_vm *vm)
{
	struct smmu_vm_locked locked = {
		.vm = vm,
	};
	sl_lock(&vm->lock);

	return locked;
}

static void smmu_vm_unlock(struct smmu_vm_locked *locked)
{
	sl_unlock(&locked->vm->lock);
}

#if 0
uint8_t smmu_is_dma_coherent(void)
{
	return get_vms_data()->dma_coherent;
}

void smmu_set_dma_coherent(uint8_t dma_coherent)
{
	get_vms_data()->dma_coherent = dma_coherent;
}
#endif

static void smmu_set_skip_flush(bool if_flush)
{
	smmu_skip_flush = if_flush;
}

static bool smmu_is_skip_flush(void)
{
	return smmu_skip_flush;
}

void smmu_flush_dcache(void *ptr, uint32_t size)
{
	/* skip flush dcache if all smmu dev are dma_coherent */
	if ((has_dma_coherent_in_devices() == SMMU_ID_NUM) ||
	    smmu_is_skip_flush())
		return;

	flush_dcache_range(ptr, size);
}

void smmu_map_mpool(void)
{
	mpool_init(&smmu_mpool, PAGE_SIZE);
	mpool_enable_locks();
}

void add_mem_to_mpool(void *va, size_t size)
{
	mpool_add_chunk(&smmu_mpool, va, size);
}

void smmu_alloc_global_ste(void)
{
	/* alloc globa_ste from mpool */
	global_ste = MPOOL_ALLOC_CONTIG(GLOBAL_STE_SIZE);
	global_ste_pa = mpool_va_to_pa(global_ste);
	global_ste_sz = GLOBAL_STE_SIZE;
	get_vms_data()->ste_base = global_ste;
}

void smmu_alloc_cmdq_bufs(void)
{
	paddr_t pa;

	for (int i = 0; i < CMDQ_NUM; i++) {
		smmu_cmdqs[i] = MPOOL_ALLOC_CONTIG(CMDQ_BUF_SIZE);
		pa = mpool_va_to_pa(smmu_cmdqs[i]);
		if (!IS_ALIGNED(pa, CMDQ_BUF_SIZE)) {
			PKVM_SMMU_MOD_PUTS("cmdq no align pa=", pa);
			return;
		}
	}
}

void *smmu_mpool_alloc(size_t size)
{
	return (void *)MPOOL_ALLOC_CONTIG(CMDQ_BUF_SIZE);
}

void *smmu_get_global_ste(void)
{
	return global_ste;
}

paddr_t smmu_get_global_ste_pa(void)
{
	return global_ste_pa;
}

void *smmu_get_cmdq_buf(unsigned int idx)
{
	if (idx >= CMDQ_NUM) {
		PKVM_SMMU_MOD_PUTS("smmu_cmdq va incorrect idx=", idx);
		return NULL;
	}
	return smmu_cmdqs[idx];
}

paddr_t smmu_get_cmdq_buf_pa(unsigned int idx)
{
	if (idx >= CMDQ_NUM) {
		PKVM_SMMU_MOD_PUTS("smmu_cmdq pa incorrect idx=", idx);
		return 0;
	}
	return mpool_va_to_pa(smmu_cmdqs[idx]);
}

static struct mm_ptable_b *smmu_get_vm_ptable(uint16_t vmid)
{
	if (vmid >= VMID_MAX) {
		PKVM_SMMU_MOD_PUTS("get ptable invalid vmid", vmid);
		return NULL;
	}
	return &get_vms_data()->vms[vmid].ptable;
}

void smmu_dump_all_vm_stage2(void)
{
	uint16_t vmid;
	struct smmu_vm *vm;

	for (vmid = 0; vmid < VMID_MAX; vmid++) {
		vm = get_vm(vmid);
		if (vm == NULL) {
			PKVM_SMMU_MOD_PUTS("dump no vm");
			return;
		}
		if (vmid >= 2 && vm->dtb_traversed == 0x0)
			continue;
		smmu_dump_vm_stage2(vmid);
	}
}

void smmu_dump_vm_stage2(uint16_t vmid)
{
	struct arm_smccc_res smc_res;
	struct smmu_vm *vm;

	vm = get_vm(vmid);
	if (vm == NULL) {
		PKVM_SMMU_MOD_PUTS("dump no vm");
		return;
	}
	if (vm->ipa_granule == IPA_GRAN_4KB) {
		PKVM_SMMU_MOD_PUTS(
			"Skip page table dump, due to This vm use 4KB granule mapping");
		return;
	}
	if (TFA_SMMU_INFO_DUMP)
		arm_smccc_1_1_smc((MTK_SIP_HYP_SMMU_CONTROL |
				   MTK_SMC_GZ_PREFIX),
				  HYP_SMMU_S2_PGTABLE_DUMP, 0, vmid, 0, 0, 0, 0,
				  &smc_res);
}

uint64_t hypmmu_lookup_entry(uint64_t ipa, int *valid, uint16_t vmid)
{
	struct smmu_vm *vm;
	uint64_t pte;

	/* according vmid to get pte info */
	vm = get_vm(vmid);
	if (vm == NULL) {
		PKVM_SMMU_MOD_PUTS("smmu: vm not found vmid=", vmid);
		return 0;
	}

	pte = stage2_pte(&vm->ptable, ipa);
	*valid = pte & PTE_VALID_BIT;

	return pte;
}

static void smmu_dtb_vm_identity_map(struct mm_ptable_b *t, struct smmu_vm *vm)
{
	uint64_t base, end, size, dram_size, pa_max;
	uint32_t mode, rwx;
	uint32_t debug_ipa_granule;
	int i;

	rwx = 0x7;
	dram_size = DEFAULT_IDENTITY_IPA_SIZE;
	pa_max = SZ_1GB + dram_size;
	for (i = 0; i < SMMU_MAP_UNMAP_REGION_NUM; i++) {
		base = vm->identity_map[i].base;
		size = vm->identity_map[i].size;
		mode = vm->identity_map_mode;
		debug_ipa_granule = vm->ipa_granule;
		if (size == 0)
			break;
		/* Check for overflow before addition */
		if (size > (~0ULL - base)) {
			PKVM_SMMU_MOD_PUTS(
				"smmu_dtb_vm_identity_map: overflow detected",
				base, size);
			break;
		}
		end = base + size;

		/* The first map pte type is default identity_map_mode */
		if (i == 0) {
			if (end > pa_max)
				end = pa_max;

			if (debug_ipa_granule == IPA_GRAN_2MB) {
				PKVM_SMMU_MOD_PUTS("map 2MB vmid=", vm->vmid);
				mm_vm_identity_map_gran(t, base, end, mode,
							&smmu_mpool, NULL,
							SZ_2MB);
			} else if (debug_ipa_granule == IPA_GRAN_4KB) {
				PKVM_SMMU_MOD_PUTS("map 4KB vmid=", vm->vmid);
				mm_vm_identity_map_gran(t, base, end, mode,
							&smmu_mpool, NULL,
							SZ_4KB);
			} else
				mm_vm_identity_map(t, base, end, mode,
						   &smmu_mpool, NULL);
		} else {
			mode = rwx;
			mm_vm_identity_map(t, base, end, mode, &smmu_mpool,
					   NULL);
		}
	}
}

static void smmu_dtb_vm_identity_unmap(struct mm_ptable_b *t, struct smmu_vm *vm)
{
	uint64_t begin, end, base, size;

	for (int i = 0; i < SMMU_MAP_UNMAP_REGION_NUM; i++) {
		base = vm->identity_unmap[i].base;
		size = vm->identity_unmap[i].size;

		if (base == 0x0 || size == 0)
			break;
		begin = base;
		end = base + size;
		mm_vm_unmap(t, begin, end, &smmu_mpool);
	}
}

void smmu_vm_map(uint16_t vmid, paddr_t pa, uint32_t size, uint8_t mode)
{
	struct mm_ptable_b *t;
	struct smmu_vm_locked locked;
	uint8_t map_mode;
	struct smmu_vm *vm;

	vm = get_vm(vmid);
	if (vm == NULL || (pa > ULONG_MAX - size)) {
		PKVM_SMMU_MOD_PUTS("smmu: invalid vmid, size, pa=", vmid, size,
				   pa);
		return;
	}
	map_mode = mode | MM_FLAG_COMMIT;
	locked = smmu_vm_lock(vm);
	t = &locked.vm->ptable;
	mm_vm_identity_map(t, pa, pa + size, map_mode, &smmu_mpool, NULL);
	smmu_vm_unlock(&locked);
}

void smmu_vm_unmap(uint16_t vmid, paddr_t pa, uint32_t size)
{
	struct mm_ptable_b *t;
	struct smmu_vm_locked locked;
	struct smmu_vm *vm;

	vm = get_vm(vmid);
	if (vm == NULL || (pa > ULONG_MAX - size)) {
		PKVM_SMMU_MOD_PUTS("smmu: invalid vmid, size, pa=", vmid, size,
				   pa);
		return;
	}
	locked = smmu_vm_lock(vm);
	t = &locked.vm->ptable;
	mm_vm_unmap(t, pa, pa + size, &smmu_mpool);
	smmu_vm_unlock(&locked);
}

void smmu_vm_defragment(uint16_t vmid)
{
	struct mm_ptable_b *t;
	struct smmu_vm_locked locked;
	struct smmu_vm *vm;

	vm = get_vm(vmid);
	if (vm == NULL) {
		PKVM_SMMU_MOD_PUTS("smmu: vm not found vmid=", vmid);
		return;
	}
	if (vm->ipa_granule == IPA_GRAN_4KB)
		return;
	/* make sure that defragment procedure does not face race condition */
	locked = smmu_vm_lock(vm);
	t = &get_vms_data()->vms[vmid].ptable;
	mm_vm_defrag(t, &smmu_mpool);
	smmu_vm_unlock(&locked);
    /* Dump stage-2 page table to check defragment result */
	// smmu_dump_vm_stage2(vmid);
}

static void setup_dts_map_unmap(void)
{
	uint16_t vmid;
	struct mm_ptable_b *t;
	struct smmu_vm *vm;

	/* Init stage-2 pgd page table */
	for (vmid = 0; vmid < VMID_MAX; vmid++) {
		vm = get_vm(vmid);
		if (vm == NULL) {
			PKVM_SMMU_MOD_PUTS("smmu: vm not found vmid=", vmid);
			continue;
		}
		/*
		 * VMID 0 and 1 are dedicated to linux-vm-0 and protected-vm-1
		 * need to force init ptable, for the VMID >= 2 we will skip
		 * if the dtb has not traversed.
		 */
		if (vmid >= 2 && vm->dtb_traversed == 0x0)
			continue;
		t = smmu_get_vm_ptable(vmid);
		if (t) {
			mm_vm_init(t, vmid, &smmu_mpool);

			/* Depends on DTB map/unmap regions */
			smmu_dtb_vm_identity_map(t, vm);
			smmu_dtb_vm_identity_unmap(t, vm);
		}
	}
}

/*
 * Exclusive map :
 * map exclusive access to one VM, the other must be unampped.
 */
static void setup_dts_exclusive_map(void)
{
	int i;
	struct idt_exclusive_region *e;
	uint16_t vmid;
	struct smmu_vm *vm;
	struct mm_ptable_b *t;
	uint64_t begin, end;

	for (i = 0; i < get_vms_data()->idt_exclusive_map_idx; i++) {
		e = &get_vms_data()->idt_exclusive_map[i];

		for (vmid = 0; vmid < VMID_MAX; vmid++) {
			vm = get_vm(vmid);
			if ((vm == NULL) ||
			    (vmid >= 2 && vm->dtb_traversed == 0x0))
				continue;

			t = &vm->ptable;
			begin = e->base;
			end = begin + e->size;

			if (e->vmid == vmid) {
				/* Map matched VM */
				mm_vm_identity_map(t, begin, end, e->mode,
						   &smmu_mpool, NULL);
			} else {
				/* Unmap others VM */
				mm_vm_unmap(t, begin, end, &smmu_mpool);
			}
		}
	}
}

static void setup_dts_vm_no_map(void)
{
	uint16_t vmid;
	struct smmu_hyp_vms *vms;
	struct smmu_vm *vm;
	uint64_t begin, end;
	/* SMMU: VM no-map */
	for (vmid = 0; vmid < VMID_MAX; vmid++) {
		vms = get_vms_data();
		vm = get_vm(vmid);

		if ((vm == NULL) || (vmid >= 2 && vm->dtb_traversed == 0x0))
			continue;

		for (int i = 0; i < vms->idt_no_map_idx; i++) {
			begin = vms->idt_no_map[i].base;
			end = begin + vms->idt_no_map[i].size;
			mm_vm_unmap(&vm->ptable, begin, end, &smmu_mpool);
		}
	}
}

static void provide_vm_ttbr_to_tfa(void)
{
	struct arm_smccc_res smc_res;
	paddr_t normal_vm_ttbr_pa, protect_vm_ttbr_pa;

	normal_vm_ttbr_pa = get_vm(0)->ptable.root;
	protect_vm_ttbr_pa = get_vm(1)->ptable.root;
	if (TFA_SMMU_INFO_DUMP)
		arm_smccc_1_1_smc((MTK_SIP_HYP_SMMU_CONTROL |
				   MTK_SMC_GZ_PREFIX),
				  HYP_SMMU_S2_TTBR_INFO, 0, normal_vm_ttbr_pa,
				  protect_vm_ttbr_pa, 0, 0, 0, &smc_res);
}

void smmu_vms_identity_map(void)
{
	setup_dts_map_unmap();
	setup_dts_exclusive_map();
	setup_dts_vm_no_map();
	/* provide ttbr info to tfa */
	provide_vm_ttbr_to_tfa();
}

paddr_t mpool_va_to_pa(void *va)
{
	if (va == NULL) {
		PKVM_SMMU_MOD_PUTS("invalid va");
		return 0;
	}
	return hyp_virt_to_phys(va);
}

void *mpool_pa_to_va(paddr_t pa)
{
	return hyp_phys_to_virt(pa);
}

void add_to_exclusive_map_region(uint16_t vmid, uint64_t base, uint64_t size,
				 uint32_t mode)
{
	struct smmu_hyp_vms *vms = get_vms_data();
	struct idt_exclusive_region *e;
	int idx = vms->idt_exclusive_map_idx;

	if (idx >= SMMU_MAP_UNMAP_REGION_NUM) {
		PKVM_SMMU_MOD_PUTS("invalid idt_exclusive_map_idx=",
				   vms->idt_exclusive_map_idx);
		return;
	}

	e = &vms->idt_exclusive_map[idx];
	e->vmid = vmid;
	e->base = base;
	e->size = size;
	e->mode = mode;
	vms->idt_exclusive_map_idx++;
}
/* Check memory address belongs to the VM */
bool address_vm_range_check(struct smmu_vm *vm, uint64_t base, uint64_t end)
{
	int idx;

	if (!vm)
		return false;
	if (vm->identity_map_idx >= SMMU_MAP_UNMAP_REGION_NUM) {
		PKVM_SMMU_MOD_PUTS("check invalid identity_map_idx=",
				   vm->identity_map_idx);
		return false;
	}

	for (idx = 0; idx < vm->identity_map_idx; idx++) {
		if (base >= vm->identity_map[idx].base &&
		    end <= (vm->identity_map[idx].base +
			    vm->identity_map[idx].size))
			return true;
	}
	return false;
}

void add_to_map_region(struct smmu_vm *vm, uint64_t base, uint64_t size)
{
	int idx;

	if (vm->identity_map_idx >= SMMU_MAP_UNMAP_REGION_NUM) {
		PKVM_SMMU_MOD_PUTS("add invalid identity_map_idx=",
				   vm->identity_map_idx);
		return;
	}
	idx = vm->identity_map_idx;
	vm->identity_map[idx].base = base;
	vm->identity_map[idx].size = size;
	vm->identity_map_idx++;
}

void add_to_unmap_region(struct smmu_vm *vm, uint64_t base, uint64_t size)
{
	int idx;

	if (vm->identity_unmap_idx >= SMMU_MAP_UNMAP_REGION_NUM) {
		PKVM_SMMU_MOD_PUTS("invalid identity_unmap_idx=",
				   vm->identity_unmap_idx);
		return;
	}
	idx = vm->identity_unmap_idx;
	if (idx < SMMU_MAP_UNMAP_REGION_NUM) {
		vm->identity_unmap[idx].base = base;
		vm->identity_unmap[idx].size = size;
		vm->identity_unmap_idx++;
	}
}

void add_to_nomap_region(uint64_t base, uint64_t size)
{
	struct smmu_hyp_vms *vms;
	int idx;

	vms = get_vms_data();
	if (vms->idt_no_map_idx >= SMMU_MAP_UNMAP_REGION_NUM) {
		PKVM_SMMU_MOD_PUTS("invalid idt_no_map_idx=",
				   vms->idt_no_map_idx);
		return;
	}
	idx = vms->idt_no_map_idx;
	vms->idt_no_map[idx].base = base;
	vms->idt_no_map[idx].size = size;
	vms->idt_no_map_idx++;
}

static uint64_t *get_step(uint16_t sid)
{
	return get_vms_data()->ste_base + (64 * sid);
}

static void init_ste_valid(uint16_t sid, uint16_t valid)
{
	uint64_t *step, v;

	step = get_step(sid);
	v = (valid) ? STE_VALID : 0;
	step[0] = v;
}

static void init_all_sids_to_default_vmid(uint16_t vmid)
{
	uint64_t *step;

	for (int i = 0; i < SID_CNT; i++) {
		step = get_step(i);
		step[2] = vmid;
	}
}

#if 0
void init_vms(struct smmu_hyp_vms *vms)
{
	uint64_t *step;
	uint16_t sid;
	uint16_t vmid;
	int i;
	/* Assign sids for each VM in the DTS */
	for (vmid = 0; vmid < VMID_MAX; vmid++) {
		for (i = 0; i < vms->vms[vmid].sid_num; i++) {
			sid = vms->vms[vmid].sids[i];
			step = get_step(sid);
			step[2] = vmid;
		}
	}
}
#endif

static void init_default_s1_bypass_s2_bypass(uint16_t sid)
{
	uint64_t *step;

	step = get_step(sid);
	/* ste.config = 0b100 (s1:bypass s2:bypass) */
	step[0] &= ~((unsigned long)STE_CFG_MASK << STE_CFG_SHIFT);
	step[0] |= COMPOSE(STE_CFG_BYPASS, STE_CFG_SHIFT, STE_CFG_MASK);
}

static void init_default_s1_bypass_s2_trans(void)
{
	uint64_t *step;
	int i;

	for (i = 0; i < SID_CNT; i++) {
		step = get_step(i);
		/* ste.config = 0b110 (s1:bypass s2:translate) */
		step[0] |= COMPOSE(STE_CFG_STG2, STE_CFG_SHIFT, STE_CFG_MASK);
	}
}

void init_default_s1_s2_bypass(void);
void init_default_s1_s2_bypass(void)
{
	uint64_t *step;
	int i;

	for (i = 0; i < SID_CNT; i++) {
		step = get_step(i);
		/* ste.config = 0b110 (s1:bypass s2:translate) */
		step[0] |= COMPOSE(STE_CFG_BYPASS, STE_CFG_SHIFT, STE_CFG_MASK);
	}
}

void dump_ste_sid(uint32_t sid)
{
	uint64_t *step;

	if (sid >= SID_CNT) {
		PKVM_SMMU_MOD_PUTS("[ERROR]Invalid sid=", sid);
		return;
	}

	step = get_step((uint16_t)sid);
	PKVM_SMMU_MOD_PUTS("dump_ste_sid=", sid);
	PKVM_SMMU_MOD_PUTS("[0][1][2][3]=", step[0], step[1], step[2], step[3]);
	PKVM_SMMU_MOD_PUTS("[4][5][6][7]=", step[4], step[5], step[6], step[7]);
}

void dump_ste(void)
{
	struct arm_smccc_res smc_res;

	if (TFA_SMMU_INFO_DUMP)
		arm_smccc_1_1_smc(
			(MTK_SIP_HYP_SMMU_CONTROL | MTK_SMC_GZ_PREFIX),
			HYP_SMMU_GLOBAL_STE_DUMP, 0, 0, 0, 0, 0, 0, &smc_res);
}

static void smmu_configure_streams(void)
{
	struct smmu_hyp_vms *hyp;
	uint16_t vmid, sid, coherent;
	struct smmu_vm *vm;
	uint64_t *step;
	int i;

	coherent = get_vms_data()->default_s2sh0_coherent;

	hyp = get_vms_data();
	/* Assign streams to default vmid, except SID_255 */
	for (sid = 1; sid < SID_CNT - 1; sid++) {
		vm = &hyp->vms[hyp->default_vmid];
		vmid = hyp->default_vmid;
		step = get_step(sid);
		smmuv3_config_ste_stg2(_s2_ps_bits, _pa_bits, _ias, vmid,
				       coherent, vm->ptable, step);
	}

	/* Overwrite - Assign streams depends on DTS settings */
	for (vmid = 0; vmid < VMID_MAX; vmid++) {
		vm = &get_vms_data()->vms[vmid];
		for (i = 0; i < vm->sid_num; i++) {
			sid = vm->sids[i];
			step = get_step(sid);
			smmuv3_config_ste_stg2(_s2_ps_bits, _pa_bits, _ias,
					       vmid, coherent, vm->ptable,
					       step);
		}
	}

	/* Flush dache of the global_ste */
	/* Safe cast: global_ste_sz = GLOBAL_STE_SIZE = 16KB, fits in uint32_t */
	smmu_flush_dcache(global_ste, (uint32_t)global_ste_sz);
}

static void smmu_init_streams(void)
{
	struct smmu_hyp_vms *vms;

	vms = get_vms_data();
	/* Init default vmid */
	init_all_sids_to_default_vmid(vms->default_vmid);

	/* Default SID range 1 to 255 are valid */
	for (int sid = 1; sid < SID_CNT; sid++)
		init_ste_valid(sid, 1);

	/* Default s1:bypass s2:translate */
	// init_default_s1_s2_bypass();
	init_default_s1_bypass_s2_trans();

	/* Force SID 0 to be invalidate */
	init_ste_valid(0, 0);
}

static void setup_s2_bypass_streams(void)
{
	int sid;
	/* SID 255 dedicated for s1:bypass s2:bypass */
	init_default_s1_bypass_s2_bypass(SID_255);

	for (sid = 0; sid < SID_CNT; sid++)
		if (get_vms_data()->s2_bypass_sid[sid])
			init_default_s1_bypass_s2_bypass(sid);
}

static void provide_global_ste_to_tfa(void)
{
	struct arm_smccc_res smc_res;

	if (TFA_SMMU_INFO_DUMP)
		arm_smccc_1_1_smc((MTK_SIP_HYP_SMMU_CONTROL |
				   MTK_SMC_GZ_PREFIX),
				  HYP_SMMU_GLOBAL_STE_BASE_INFO, 0,
				  smmu_get_global_ste_pa(), GLOBAL_STE_SIZE, 0,
				  0, 0, &smc_res);
}

void smmu_mem_init(uint phase)
{
	/* 3 phase for partial initial to avoid long stall in el2 */
	if (phase == 0) {
		/* Init lazzy page free list */
		INIT_LIST_HEAD(&pending_free_list);
		/* Initialize spinlock for lazy free list */
		sl_init(&free_page_lock);
		/* Allocate cmdq buffer first due to cmdq is 1MB alignment */
		smmu_alloc_cmdq_bufs();
		/* Allocate ste buffer */
		smmu_alloc_global_ste();
	}
	if (phase == 1) {
		/* VM identity map for each static VM */
		smmu_set_skip_flush(true);
		smmu_vms_identity_map();
		smmu_set_skip_flush(false);
	}
	if (phase == 2) {
		/* Init and configure all streams for each VM */
		smmu_init_streams();
		smmu_configure_streams();
		setup_s2_bypass_streams();
		/* provide global ste address info to tfa to dump */
		provide_global_ste_to_tfa();
		dump_ste();
	}
}

/*
 * according to ipa, return page table contributes.
 * because ipa may mapped into multiple VM, therefore, using sid to decide which
 * vm's info is right.
 */
unsigned long smmu_s2_table_content_info(uint64_t ipa, uint32_t sid)
{
	uint64_t *step = NULL;
	uint16_t vmid = 0;
	struct smmu_vm *vm = NULL;
	struct smmu_vm_locked locked;
	uint64_t ipa_upper_bit = 0ULL, ipa_lower_bit = 0ULL, combine_ipa = 0ULL,
		 ret_value = 0ULL;

	if (sid >= SID_CNT) {
		PKVM_SMMU_MOD_PUTS("[ERROR]Invalid sid=", sid);
		return INVALID_SID_BIT;
	}
	step = get_step(sid);
	/* get sid's vmid */
	vmid = EXTRACT(step[2], STE_VMID_SHIFT, STE_VMID_MASK);

	vm = get_vm(vmid);
	if (vm == NULL) {
		PKVM_SMMU_MOD_PUTS("[ERROR]Invalid vmid=", vmid);
		return INVALID_VMID_BIT;
	}
	/*
	 * ipa has been transformed by guest driver, therefore need the tranform ipa
	 * back
	 */
	ipa_upper_bit = (ipa & 0xfff) << 32;
	ipa_lower_bit = (ipa & (~0xfffULL));
	combine_ipa = (ipa_upper_bit | ipa_lower_bit);

	if (combine_ipa >= DEFAULT_IDENTITY_IPA_END) {
		PKVM_SMMU_MOD_PUTS("[ERROR]Invalid ipa=", combine_ipa);
		return INVALID_IPA_BIT;
	}
	locked = smmu_vm_lock(get_vm(vmid));
	ret_value = stage2_pte(&vm->ptable, combine_ipa);
	smmu_vm_unlock(&locked);
	return ret_value;
}

void smmu_free_to_list(void *ptr);
void smmu_free_to_list(void *ptr)
{
	struct smmu_free_page *obj;

	if (!ptr) {
		PKVM_SMMU_MOD_PUTS("smmu_free_to_list: NULL pointer");
		return;
	}

	obj = malloc(sizeof(struct smmu_free_page));
	if (!obj) {
		PKVM_SMMU_MOD_PUTS(
			"smmu_free_to_list : malloc node fail, directly free page");
		mpool_free(&smmu_mpool, ptr);
	} else {
		obj->page_ptr = ptr;
		sl_lock(&free_page_lock);
		list_add(&obj->node, &pending_free_list);
		sl_unlock(&free_page_lock);
		obj = NULL; /* Ownership transferred to list */
	}
}

void smmu_lazy_free(void)
{
	struct smmu_free_page *obj, *tmp;

	sl_lock(&free_page_lock);
	list_for_each_entry_safe (obj, tmp, &pending_free_list, node) {
		list_del(&obj->node);
		mpool_free(&smmu_mpool, obj->page_ptr);
		free(obj);
	}
	sl_unlock(&free_page_lock);
}
