// SPDX-License-Identifier: GPL-2.0 or MIT
/* Copyright 2019 Linaro, Ltd, Rob Herring <robh@kernel.org> */
/* Copyright 2023 Collabora ltd. */
/* Copyright 2025 ARM Limited. All rights reserved. */

#include <drm/drm_debugfs.h>
#include <drm/drm_drv.h>
#include <drm/drm_exec.h>
#include <drm/drm_file.h>
#include <drm/drm_gpuvm.h>
#include <drm/drm_managed.h>
#include <drm/gpu_scheduler.h>
#if IS_ENABLED(CONFIG_MALI_MTK_COMMON)
#include <drm/arm_panthor_drm.h>
#else
#include <drm/panthor_drm.h>
#endif /* CONFIG_MALI_MTK_COMMON */

#include <linux/atomic.h>
#include <linux/bitfield.h>
#include <linux/delay.h>
#include <linux/dma-mapping.h>
#include <linux/hmm.h>
#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/iopoll.h>
#include <linux/iommu.h>
#include <linux/kmemleak.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/rwsem.h>
#include <linux/sched.h>
#include <linux/shmem_fs.h>
#include <linux/sizes.h>

#include "iommu/io-pgtable.h"
#include "panthor_device.h"
#include "panthor_fw.h"
#include "panthor_gem.h"
#include "panthor_gpu.h"
#include "panthor_heap.h"
#include "panthor_hw.h"
#include "panthor_mmu.h"
#include "panthor_props.h"
#include "panthor_regs.h"
#include "panthor_sched.h"
#include "panthor_trace.h"

#if IS_ENABLED(CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG)
#include "panthor_fw_csffw_tl_ds.h"
#endif /* CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG */

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
#include <platform/mtk_platform_common.h>
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP */

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
#include <platform/mtk_platform_common/mtk_platform_logbuffer.h>
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER_REDIRECT)
#include <platform/mtk_platform_common/mtk_platform_logbuffer_redirect.h>
#endif /* CONFIG_MALI_MTK_LOG_BUFFER_REDIRECT */

#ifdef CONFIG_DRM_PANTHOR_AS_ACTIVE_TIMEOUT_US
#define AS_ACTIVE_TIMEOUT_US	CONFIG_DRM_PANTHOR_AS_ACTIVE_TIMEOUT_US
#else
#define AS_ACTIVE_TIMEOUT_US	1000000
#endif

#define MAX_AS_SLOTS			32

#define MCU_AS				0

struct panthor_vm;

/**
 * struct panthor_as_slot - Address space slot
 */
struct panthor_as_slot {
	/** @vm: VM bound to this slot. NULL is no VM is bound. */
	struct panthor_vm *vm;
};

/**
 * struct panthor_mmu - MMU related data
 */
struct panthor_mmu {
	/** @irq: The MMU irq. */
	struct panthor_irq irq;

	/**
	 * @as: Address space related fields.
	 *
	 * The GPU has a limited number of address spaces (AS) slots, forcing
	 * us to re-assign them to re-assign slots on-demand.
	 */
	struct {
		/** @as.slots_lock: Lock protecting access to all other AS fields. */
		struct mutex slots_lock;

		/** @as.alloc_mask: Bitmask encoding the allocated slots. */
		unsigned long alloc_mask;

		/** @as.faulty_mask: Bitmask encoding the faulty slots. */
		unsigned long faulty_mask;

		/** @as.slots: VMs currently bound to the AS slots. */
		struct panthor_as_slot slots[MAX_AS_SLOTS];

		/**
		 * @as.lru_list: List of least recently used VMs.
		 *
		 * We use this list to pick a VM to evict when all slots are
		 * used.
		 *
		 * There should be no more active VMs than there are AS slots,
		 * so this LRU is just here to keep VMs bound until there's
		 * a need to release a slot, thus avoid unnecessary TLB/cache
		 * flushes.
		 */
		struct list_head lru_list;

		/** @as.slots_disabled: Set to true when MMU is disabled */
		bool slots_disabled;
	} as;

	/** @vm: VMs management fields */
	struct {
		/** @vm.lock: Lock protecting access to list. */
		struct mutex lock;

		/** @vm.list: List containing all VMs. */
		struct list_head list;

		/** @vm.reset_in_progress: True if a reset is in progress. */
		bool reset_in_progress;

		/** @vm.wq: Workqueue used for the VM_BIND queues. */
		struct workqueue_struct *wq;

		/** @vm.as_idr: Idr handle  */
		struct idr as_idr;
	} vm;
};

/**
 * struct panthor_vm_pool - VM pool object
 */
struct panthor_vm_pool {
	/** @xa: Array used for VM handle tracking. */
	struct xarray xa;
};

/**
 * struct panthor_vma - GPU mapping object
 *
 * This is used to track GEM mappings in GPU space.
 */
struct panthor_vma {
	/** @base: Inherits from drm_gpuva. */
	struct drm_gpuva base;

	/** @node: Used to implement deferred release of VMAs. */
	struct list_head node;

	/**
	 * @flags: Combination of drm_panthor_vm_bind_op_flags.
	 *
	 * Only map related flags are accepted.
	 */
	u64 flags;

	/** @evicted: True if the VMA has been evicted. */
	bool evicted;
};

struct panthor_userptr_vma {
	/** @base: Inherits from panthor_vma. */
	struct panthor_vma base;

	/** @initial_bind: userptr has been bound at least once */
	bool initial_bind;

	/** @gpu_mapped: userptr backing pages mapped into GPU VA */
	bool gpu_mapped;

	/**
	 * @notifier: MMU notifier for user pointer (invalidation call back)
	 */
	struct mmu_interval_notifier notifier;

	/** @sgt: storage for a scatter gather table */
	struct sg_table sgt;

	/** @sg: allocated scatter gather table */
	struct sg_table *sg;

	/** @notifier_seq: notifier sequence number */
	unsigned long notifier_seq;
};

/**
 * struct panthor_vm_op_ctx - VM operation context
 *
 * With VM operations potentially taking place in a dma-signaling path, we
 * need to make sure everything that might require resource allocation is
 * pre-allocated upfront. This is what this operation context is far.
 *
 * We also collect resources that have been freed, so we can release them
 * asynchronously, and let the VM_BIND scheduler process the next VM_BIND
 * request.
 */
struct panthor_vm_op_ctx {
	/** @rsvd_page_tables: Pages reserved for the MMU page table update. */
	struct {
		/** @rsvd_page_tables.count: Number of pages reserved. */
		u32 count;

		/** @rsvd_page_tables.ptr: Point to the first unused page in the @pages table. */
		u32 ptr;

		/**
		 * @rsvd_page_tables.pages: Array of pages that can be used for an MMU page table
		 * update.
		 *
		 * After an VM operation, there might be free pages left in this array.
		 * They should be returned to the pt_cache as part of the op_ctx cleanup.
		 */
		void **pages;
	} rsvd_page_tables;

	/**
	 * @preallocated_vmas: Pre-allocated VMAs to handle the remap case.
	 *
	 * Partial unmap requests or map requests overlapping existing mappings will
	 * trigger a remap call, which need to register up to three panthor_vma objects
	 * (one for the new mapping, and two for the previous and next mappings).
	 */
	struct panthor_vma *preallocated_vmas[3];

	/** @flags: Combination of drm_panthor_vm_bind_op_flags. */
	u64 flags;

	/** @va: Virtual range targeted by the VM operation. */
	struct {
		/** @va.addr: Start address. */
		u64 addr;

		/** @va.range: Range size. */
		u64 range;
	} va;

	/**
	 * @returned_vmas: List of panthor_vma objects returned after a VM operation.
	 *
	 * For unmap operations, this will contain all VMAs that were covered by the
	 * specified VA range.
	 *
	 * For map operations, this will contain all VMAs that previously mapped to
	 * the specified VA range.
	 *
	 * Those VMAs, and the resources they point to will be released as part of
	 * the op_ctx cleanup operation.
	 */
	struct list_head returned_vmas;

	/** @map: Fields specific to a map operation. */
	struct {
		/** @map.vm_bo: Buffer object to map. */
		struct drm_gpuvm_bo *vm_bo;

		/** @map.bo_offset: Offset in the buffer object. */
		u64 bo_offset;

		/** @map.bo: the BO being mapped. */
		struct panthor_gem_object *bo;
	} map;
};

#define NUM_SYNC_NODES 32

/**
 * struct panthor_vm - VM object
 *
 * A VM is an object representing a GPU (or MCU) virtual address space.
 * It embeds the MMU page table for this address space, a tree containing
 * all the virtual mappings of GEM objects, and other things needed to manage
 * the VM.
 *
 * Except for the MCU VM, which is managed by the kernel, all other VMs are
 * created by userspace and mostly managed by userspace, using the
 * %DRM_IOCTL_PANTHOR_VM_BIND ioctl.
 *
 * A portion of the virtual address space is reserved for kernel objects,
 * like heap chunks, and userspace gets to decide how much of the virtual
 * address space is left to the kernel (half of the virtual address space
 * by default).
 */
struct panthor_vm {
	/**
	 * @base: Inherit from drm_gpuvm.
	 *
	 * We delegate all the VA management to the common drm_gpuvm framework
	 * and only implement hooks to update the MMU page table.
	 */
	struct drm_gpuvm base;

	/**
	 * @sched: Scheduler used for asynchronous VM_BIND request.
	 *
	 * We use a 1:1 scheduler here.
	 */
	struct drm_gpu_scheduler sched;

	/**
	 * @entity: Scheduling entity representing the VM_BIND queue.
	 *
	 * There's currently one bind queue per VM. It doesn't make sense to
	 * allow more given the VM operations are serialized anyway.
	 */
	struct drm_sched_entity entity;

	/** @ptdev: Device. */
	struct panthor_device *ptdev;

	/** @vm_id: This VM's ID in the VM pool. */
	u32 vm_id;

	/** @memattr: Value to program to the AS_MEMATTR register. */
	u64 memattr;

	/** @pgtbl_ops: Page table operations. */
	struct io_pgtable_ops *pgtbl_ops;

	/** @root_page_table: Stores the root page table pointer. */
	void *root_page_table;

	/**
	 * @op_lock: Lock used to serialize operations on a VM.
	 *
	 * The serialization of jobs queued to the VM_BIND queue is already
	 * taken care of by drm_sched, but we need to serialize synchronous
	 * and asynchronous VM_BIND request. This is what this lock is for.
	 */
	struct mutex op_lock;

	/**
	 * @op_ctx: The context attached to the currently executing VM operation.
	 *
	 * NULL when no operation is in progress.
	 */
	struct panthor_vm_op_ctx *op_ctx;

	/**
	 * @mm: Memory management object representing the auto-VA/kernel-VA.
	 *
	 * Used to auto-allocate VA space for kernel-managed objects (tiler
	 * heaps, ...).
	 *
	 * For the MCU VM, this is managing the VA range that's used to map
	 * all shared interfaces.
	 *
	 * For user VMs, the range is specified by userspace, and must not
	 * exceed half of the VA space addressable.
	 */
	struct drm_mm mm;

	/** @userptr_rebind_lock: Lock to serialize the repin and cleanup for a userptr_vma */
	struct mutex userptr_rebind_lock;

	/** @mm_lock: Lock protecting the @mm field. */
	struct mutex mm_lock;

	/** @kernel_auto_va: Automatic VA-range for kernel BOs. */
	struct {
		/** @kernel_auto_va.start: Start of the automatic VA-range for kernel BOs. */
		u64 start;

		/** @kernel_auto_va.size: Size of the automatic VA-range for kernel BOs. */
		u64 end;
	} kernel_auto_va;

	/** @as: Address space related fields. */
	struct {
		/**
		 * @as.id: Context ID assigned to the VM.
		 *
		 * A value of -1 means the Context ID is not assigned.
		 */
		int id;

		/** @as.active_cnt: Number of active users of this VM. */
		refcount_t active_cnt;

		/**
		 * @as.lru_node: Used to instead the VM in the panthor_mmu::as::lru_list.
		 *
		 * Active VMs should not be inserted in the LRU list.
		 */
		struct list_head lru_node;

		/** @as.jasid: ID of the address space this VM is bound to.
		 *
		 *  Address space ID is returned by Firmware.
		 */
		int jasid;
	} as;

	/**
	 * @heaps: Tiler heap related fields.
	 */
	struct {
		/**
		 * @heaps.pool: The heap pool attached to this VM.
		 *
		 * Will stay NULL until someone creates a heap context on this VM.
		 */
		struct panthor_heap_pool *pool;

		/** @heaps.lock: Lock used to protect access to @pool. */
		struct mutex lock;
	} heaps;

	/** @node: Used to insert the VM in the panthor_mmu::vm::list. */
	struct list_head node;

	/**
	 * @groups_list: Groups that are bind to a group slot are added to this list.
	 *
	 * Memory shrinker will traverse this list to free the unused pages.
	 */
	struct list_head groups_list;

	/** @disconnect_lock: Lock protecting access to the groups_list */
	struct mutex disconnect_lock;

	/** @for_mcu: True if this is the MCU VM. */
	bool for_mcu;

	/**
	 * @destroyed: True if the VM was destroyed.
	 *
	 * No further bind requests should be queued to a destroyed VM.
	 */
	bool destroyed;

	/**
	 * @unusable: True if the VM has turned unusable because something
	 * bad happened during an asynchronous request.
	 *
	 * We don't try to recover from such failures, because this implies
	 * informing userspace about the specific operation that failed, and
	 * hoping the userspace driver can replay things from there. This all
	 * sounds very complicated for little gain.
	 *
	 * Instead, we should just flag the VM as unusable, and fail any
	 * further request targeting this VM.
	 *
	 * We also provide a way to query a VM state, so userspace can destroy
	 * it and create a new one.
	 *
	 * As an analogy, this would be mapped to a VK_ERROR_DEVICE_LOST
	 * situation, where the logical device needs to be re-created.
	 */
	bool unusable;

	/**
	 * @unhandled_fault: Unhandled fault happened.
	 *
	 * This should be reported to the scheduler, and the queue/group be
	 * flagged as faulty as a result.
	 */
	bool unhandled_fault;

	/** @dummy_sync_kbo: A dummy page used to ensure FW sync regions are always backed. */
	struct panthor_kernel_bo *dummy_sync_kbo;

	/** @ctx_input_kbo: Kernel BO needed to back the CTX_INPUT_BLOCK memory region. */
	struct panthor_kernel_bo *ctx_input_kbo;

	/** @ctx_priv_kbo: Kernel BO needed to back the CTX_PRIV memory region. */
	struct panthor_kernel_bo *ctx_priv_kbo;

	/** @sync_offset_mm: Memory management object for sync object offsets. */
	struct drm_mm sync_offset_mm;

	/** @sync_gpu_va_node: Virtual memory nodes for each sync page. */
	struct drm_mm_node *sync_gpu_va_node[NUM_SYNC_NODES];

	/** @sync_buf_pages_cnt: Number of in-use sync pages. */
	u32 sync_buf_pages_cnt;

	/** @sync_buf_arr_num_elems_in_use: Number of in-use sync objects. */
	u32 sync_buf_arr_num_elems_in_use;

	/** @sync_bos_list: Sync BOs that are currently mapped are added to this list. */
	struct list_head sync_bos_list;

	/** @sync_lock: Lock protecting access to sync_bos_list */
	struct mutex sync_lock;

	/**
	 * @fault: Tracking information for FATAL faults that occurred on this AS.
	 */
	struct panthor_vm_fault fault;

	/**
	 * @dummy_page: A dummy page used for sparse mappings.
	 */
	struct panthor_kernel_bo *dummy_page;

	/** @rcu: For safe freeing of exported dma fences */
	struct rcu_head rcu;

	/** @locked_region: Information about the currently locked region currently. */
	struct {
		/** @locked_region.start: Start of the locked region. */
		u64 start;

		/** @locked_region.size: Size of the locked region. */
		u64 size;
	} locked_region;

	/** @reclaim: Fields related to BO reclaim. */
	struct {
		/** @reclaim.lru: LRU of BOs that are only mapped to this VM. */
		struct drm_gem_lru lru;

		/**
		 * @reclaim.lru_purgeable: List of BOs that can be purged on memory pressure.
		 *
		 * Only BOs that are used for scratch purpose, and are private to a VM, are
		 * added to this list.
		 */
		struct drm_gem_lru lru_purgeable;

		/**
		 * @reclaim.lru_node: Node used to insert the VM in
		 * panthor_device::reclaim::vms.
		 */
		struct list_head lru_node;
	} reclaim;

	/**
	 * @client_id: The drm_client_id associated with the Panthor VM.
	 */
	u64 client_id;

#if IS_ENABLED(CONFIG_MALI_MTK_PKMD_MMU_PAGE_FAULT_LOG)
	char group_leader_comm[TASK_COMM_LEN];
	int group_tgid;
#endif /* CONFIG_MALI_MTK_PKMD_MMU_PAGE_FAULT_LOG */
};

/**
 * struct panthor_vm_bind_job - VM bind job
 */
struct panthor_vm_bind_job {
	/** @base: Inherit from drm_sched_job. */
	struct drm_sched_job base;

	/** @refcount: Reference count. */
	struct kref refcount;

	/** @cleanup_op_ctx_work: Work used to cleanup the VM operation context. */
	struct work_struct cleanup_op_ctx_work;

	/** @vm: VM targeted by the VM operation. */
	struct panthor_vm *vm;

	/** @ctx: Operation context. */
	struct panthor_vm_op_ctx ctx;
};

/**
 * DOC: pt_cache - Cache used to allocate MMU page tables.
 *
 * The pre-allocation pattern forces us to over-allocate to plan for
 * the worst case scenario, and return the pages we didn't use.
 *
 * Having a kmem_cache allows us to speed allocations.
 */
static struct kmem_cache *pt_cache;

/**
 * alloc_pt() - Custom page table allocator
 * @cookie: Cookie passed at page table allocation time.
 * @size: Size of the page table. This size should be fixed,
 * and determined at creation time based on the granule size.
 * @gfp: GFP flags.
 *
 * We want a custom allocator so we can use a cache for page table
 * allocations and amortize the cost of the over-reservation that's
 * done to allow asynchronous VM operations.
 *
 * Return: non-NULL on success, NULL if the allocation failed for any
 * reason.
 */
static void *alloc_pt(void *cookie, size_t size, gfp_t gfp)
{
	struct panthor_vm *vm = cookie;
	void *page;

	/* Allocation of the root page table happening during init. */
	if (unlikely(!vm->root_page_table)) {
		struct page *p;

		drm_WARN_ON(&vm->ptdev->base, vm->op_ctx);
		p = alloc_pages_node(dev_to_node(vm->ptdev->base.dev),
					 gfp | __GFP_ZERO, get_order(size));
		page = p ? page_address(p) : NULL;
		vm->root_page_table = page;
		return page;
	}

	/* We're not supposed to have anything bigger than 4k here, because we picked a
	 * 4k granule size at init time.
	 */
	if (drm_WARN_ON(&vm->ptdev->base, size != SZ_4K))
		return NULL;

	if (!vm->op_ctx) {
		/* No op_ctx means userptr or alloc-on-fault, in that case we
		 * just allocate with non-blocking gfp flags.
		 */
		page = kmem_cache_zalloc(pt_cache, __GFP_NORETRY | __GFP_NOWARN);
		if (!page)
			return NULL;

		/* Call to kmemleak_ignore() isn't needed here as kmemleak itself won't
		 * track the memory allocated with __GFP_NORETRY & __GFP_NOWARN flags.
		 */
		return page;
	}

	/* We must have some op_ctx attached to the VM and it must have at least one
	 * free page.
	 */
	if (drm_WARN_ON(&vm->ptdev->base, !vm->op_ctx) ||
		drm_WARN_ON(&vm->ptdev->base,
			vm->op_ctx->rsvd_page_tables.ptr >= vm->op_ctx->rsvd_page_tables.count))
		return NULL;

	page = vm->op_ctx->rsvd_page_tables.pages[vm->op_ctx->rsvd_page_tables.ptr++];
	memset(page, 0, SZ_4K);

	/* Page table entries don't use virtual addresses, which trips out
	 * kmemleak. kmemleak_alloc_phys() might work, but physical addresses
	 * are mixed with other fields, and I fear kmemleak won't detect that
	 * either.
	 *
	 * Let's just ignore memory passed to the page-table driver for now.
	 */
	kmemleak_ignore(page);
	return page;
}

/**
 * free_pt() - Custom page table free function
 * @cookie: Cookie passed at page table allocation time.
 * @data: Page table to free.
 * @size: Size of the page table. This size should be fixed,
 * and determined at creation time based on the granule size.
 */
static void free_pt(void *cookie, void *data, size_t size)
{
	struct panthor_vm *vm = cookie;

	if (unlikely(vm->root_page_table == data)) {
		free_pages((unsigned long)data, get_order(size));
		vm->root_page_table = NULL;
		return;
	}

	if (drm_WARN_ON(&vm->ptdev->base, size != SZ_4K))
		return;

	/* Return the page to the pt_cache. */
	kmem_cache_free(pt_cache, data);
}

static int wait_ready(struct panthor_device *ptdev, u32 as_nr, bool external)
{
	int ret;
	u32 val;
	const u32 as_status = external ? AS_STATUS_AS_ACTIVE_EXT : AS_STATUS_AS_ACTIVE_INT;

	/* Wait for the MMU status to indicate there is no active command, in
	 * case one is pending.
	 */
	ret = gpu_read_relaxed_poll_timeout_atomic(
		ptdev, MMU_AS_REG(ptdev, as_nr, AS_STATUS), val,
		!(val & as_status) || !panthor_has_gpu_access(ptdev), 10, AS_ACTIVE_TIMEOUT_US);

	if (ret) {
		panthor_device_schedule_reset(ptdev);
		drm_err(&ptdev->base, "AS%u %s bit stuck", as_nr,
			external ? "AS_ACTIVE_EXT" : "AS_ACTIVE_INT");
	}

	return ret;
}

int panthor_mmu_wait_mcu_as_active_int(struct panthor_device *ptdev)
{
	return wait_ready(ptdev, 0, false);
}

static int write_cmd(struct panthor_device *ptdev, u32 as_nr, u32 cmd)
{
	int status;

	/* write AS_COMMAND when MMU is ready to accept another command */
	status = wait_ready(ptdev, as_nr, true);
	if (status)
		return status;

	gpu_write(ptdev, MMU_AS_REG(ptdev, as_nr, AS_COMMAND), cmd);

	return status;
}

static int unlock_region(struct panthor_device *ptdev, u32 as_nr)
{
	return write_cmd(ptdev, as_nr, AS_COMMAND_UNLOCK);
}

static int lock_region(struct panthor_device *ptdev, u32 as_nr,
			   u64 region_start, u64 size)
{
	u32 va_bits = GPU_MMU_FEATURES_VA_BITS(ptdev->gpu_info.mmu_features);
	u64 full_va_range = 1ull << va_bits;
	u8 region_width;
	u64 region;
	u64 region_end = region_start + size;

	if (!size)
		return 0;

	if (drm_WARN_ON(&ptdev->base, region_end > full_va_range))
		return -EFAULT;

	/*
	 * The locked region is a naturally aligned power of 2 block encoded as
	 * log2 minus(1).
	 * Calculate the desired start/end and look for the highest bit which
	 * differs. The smallest naturally aligned block must include this bit
	 * change, the desired region starts with this bit (and subsequent bits)
	 * zeroed and ends with the bit (and subsequent bits) set to one.
	 */
	region_width = max(fls64(region_start ^ (region_end - 1)),
			   const_ilog2(AS_LOCK_REGION_MIN_SIZE));

	/*
	 * Mask off the low bits of region_start (which would be ignored by
	 * the hardware anyway)
	 */
	region_start &= GENMASK_ULL(63, region_width);

	region = (region_width - 1) | region_start;

	/* Lock the region that needs to be updated */
	gpu_write64(ptdev, MMU_AS_REG(ptdev, as_nr, AS_LOCKADDR), region);
	write_cmd(ptdev, as_nr, AS_COMMAND_LOCK);

	return 0;
}

static int mmu_hw_do_flush_on_gpu_ctrl(struct panthor_device *ptdev, int as_nr,
					   u32 op)
{
	const u32 l2_flush = CACHE_CLEAN | CACHE_INV;
	u32 lsc_flush = 0;
	int ret;

	if (op == AS_COMMAND_FLUSH_MEM)
		lsc_flush = CACHE_CLEAN | CACHE_INV;

	ret = wait_ready(ptdev, as_nr, true);
	if (ret)
		return ret;

	if (op != AS_COMMAND_FLUSH_MEM ||
		!panthor_hw_has_issue(ptdev, PANTHOR_HW_ISSUE_2425029)) {
		ret = panthor_gpu_flush_caches(ptdev, l2_flush, lsc_flush, 0);
		if (ret)
			return ret;
	} else {
		u64 val;
		const unsigned long timeout_us = 50000;

		/* when GPU suffers for GPU2019_3901 HW issue we first need to
		 * flush LSC, wait for SHADER_PWRTRANS to become 0
		 * and then flush L2 cache
		 */
		ret = panthor_gpu_flush_caches(ptdev, 0, lsc_flush, 0);
		if (ret)
			return ret;

		ret = gpu_read64_poll_timeout_atomic(ptdev,
							 PWR_CTRL_REG(ptdev, PWR_SHADER_PWRTRANS), val,
							 (val == 0), 1, timeout_us);
		if (ret) {
			drm_warn(&ptdev->base, "SHADER_PWRTRANS %016llx set for too long",
				 gpu_read64(ptdev, PWR_CTRL_REG(ptdev, PWR_SHADER_PWRTRANS)));
			/* Continue with the MMU flush operation */
		}
		ret = panthor_gpu_flush_caches(ptdev, l2_flush, 0, 0);
		if (ret)
			return ret;
	}
	/*
	 * Explicitly unlock the region as the AS is not unlocked
	 * automatically at the end of the operation, unlike FLUSH_MEM
	 * or FLUSH_PT.
	 */
	ret = unlock_region(ptdev, as_nr);
	if (ret)
		return ret;

	return wait_ready(ptdev, as_nr, true);
}

static int mmu_hw_do_operation_locked(struct panthor_device *ptdev, int as_nr,
					  u64 iova, u64 size, u32 op)
{
	int ret;

	lockdep_assert_held(&ptdev->mmu->as.slots_lock);

	if (as_nr < 0)
		return 0;

	if (op != AS_COMMAND_FLUSH_PT && op != AS_COMMAND_FLUSH_MEM) {
		drm_err(&ptdev->base,
			"Provided op=%d is not supported by %s", op, __func__);
		return -EINVAL;
	}

	/*
	 * If the AS number is greater than zero, then we can be sure
	 * the device is up and running, so we don't need to explicitly
	 * power it up
	 */

	ret = lock_region(ptdev, as_nr, iova, size);
	if (ret)
		return ret;

	return mmu_hw_do_flush_on_gpu_ctrl(ptdev, as_nr, op);
}

static u32 panthor_mmu_as_fault_mask(struct panthor_device *ptdev, u32 as)
{
	return BIT(as);
}

/* Forward declaration to call helpers within as_enable/disable */
static void panthor_mmu_irq_handler(struct panthor_device *ptdev, u32 status);
PANTHOR_IRQ_HANDLER(mmu, MMU, panthor_mmu_irq_handler);

static int panthor_mmu_as_enable(struct panthor_device *ptdev, u32 as_nr,
				 u64 transtab, u64 transcfg, u64 memattr)
{
	u32 va_bits = GPU_MMU_FEATURES_VA_BITS(ptdev->gpu_info.mmu_features);
	u64 full_va_range = 1ull << va_bits;
	int ret;

	ret = mmu_hw_do_operation_locked(ptdev, as_nr, 0,
					 full_va_range, AS_COMMAND_FLUSH_MEM);
	if (ret)
		return ret;

	panthor_mmu_irq_enable_events(&ptdev->mmu->irq,
					  panthor_mmu_as_fault_mask(ptdev, as_nr));

	gpu_write64(ptdev, MMU_AS_REG(ptdev, as_nr, AS_TRANSTAB), transtab);
	gpu_write64(ptdev, MMU_AS_REG(ptdev, as_nr, AS_MEMATTR), memattr);
	gpu_write64(ptdev, MMU_AS_REG(ptdev, as_nr, AS_TRANSCFG), transcfg);

	ret = write_cmd(ptdev, as_nr, AS_COMMAND_UPDATE);
	if (ret)
		return ret;

	return wait_ready(ptdev, as_nr, true);
}

static int panthor_mmu_as_disable(struct panthor_device *ptdev, u32 as_nr)
{
	u32 va_bits = GPU_MMU_FEATURES_VA_BITS(ptdev->gpu_info.mmu_features);
	u64 full_va_range = 1ull << va_bits;
	int ret;

	if (drm_WARN_ON(&ptdev->base, ptdev->mmu->as.slots_disabled))
		return -EINVAL;

	if (!panthor_has_gpu_access(ptdev))
		return 0;

	panthor_mmu_irq_disable_events(&ptdev->mmu->irq,
					   panthor_mmu_as_fault_mask(ptdev, as_nr));

	ret = mmu_hw_do_operation_locked(ptdev, as_nr, 0,
					 full_va_range, AS_COMMAND_FLUSH_MEM);

	if (ret)
		return ret;

	gpu_write64(ptdev, MMU_AS_REG(ptdev, as_nr, AS_TRANSTAB), 0);
	gpu_write64(ptdev, MMU_AS_REG(ptdev, as_nr, AS_MEMATTR), 0);
	gpu_write64(ptdev, MMU_AS_REG(ptdev, as_nr, AS_TRANSCFG), AS_TRANSCFG_ADRMODE_UNMAPPED);

	return write_cmd(ptdev, as_nr, AS_COMMAND_UPDATE);
}

static u32 panthor_mmu_fault_mask(struct panthor_device *ptdev, u32 value)
{
	/* Bits 16 to 31 mean REQ_COMPLETE. */
	return value & GENMASK(15, 0);
}

/**
 * panthor_vm_has_unhandled_faults() - Check if a VM has unhandled faults
 * @vm: VM to check.
 *
 * Return: true if the VM has unhandled faults, false otherwise.
 */
bool panthor_vm_has_unhandled_faults(struct panthor_vm *vm)
{
	return vm->unhandled_fault;
}

/**
 * panthor_vm_is_unusable() - Check if the VM is still usable
 * @vm: VM to check.
 *
 * Return: true if the VM is unusable, false otherwise.
 */
bool panthor_vm_is_unusable(struct panthor_vm *vm)
{
	return vm->unusable;
}

/**
 * panthor_vm_is_destroyed() - Check if the VM is still alive
 * @vm: VM to check.
 *
 * Return: true if the VM is destroyed, false otherwise.
 */
bool panthor_vm_is_destroyed(struct panthor_vm *vm)
{
	guard(mutex)(&vm->op_lock);
	return vm->destroyed;
}

static void panthor_vm_release_as_locked(struct panthor_vm *vm)
{
	struct panthor_device *ptdev = vm->ptdev;

	lockdep_assert_held(&ptdev->mmu->as.slots_lock);

	if (drm_WARN_ON(&ptdev->base, vm->as.jasid < 0))
		return;

	ptdev->mmu->as.slots[vm->as.jasid].vm = NULL;
	clear_bit(vm->as.jasid, &ptdev->mmu->as.alloc_mask);
	vm->as.jasid = -1;
	if (!panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_FW_SCHED)) {
		refcount_set(&vm->as.active_cnt, 0);
		list_del_init(&vm->as.lru_node);
	}
}

static int panthor_vm_active_with_jasid_locked(struct panthor_vm *vm,
						   int jasid, bool force_enable)
{
	struct panthor_device *ptdev = vm->ptdev;
	struct io_pgtable_cfg *cfg = &io_pgtable_ops_to_pgtable(vm->pgtbl_ops)->cfg;
	u64 transtab, transcfg;
	int ret;
	u32 fault_mask;

	lockdep_assert_held(&ptdev->mmu->as.slots_lock);

	if (drm_WARN_ON(&ptdev->base,
			(jasid < 0) || (jasid >= ptdev->props->mmu_as_count)))
		return -EINVAL;

	if (drm_WARN_ON(&ptdev->base,
			((vm->as.id < 0) || !refcount_read(&vm->as.active_cnt)) &&
			(vm != panthor_fw_vm(ptdev))))
		return -EINVAL;

	if (vm->as.jasid == jasid) {
		drm_WARN_ON(&ptdev->base, ptdev->mmu->as.slots[jasid].vm != vm);

		/* Unhandled pagefault on this AS, the MMU was disabled. We need to
		 * re-enable the MMU after clearing+unmasking the AS interrupts.
		 */
		if (force_enable ||
			(ptdev->mmu->as.faulty_mask & panthor_mmu_as_fault_mask(ptdev, jasid)))
			goto out_enable_as;

		return 0;
	}

	/* Due to certain corner case scenarios, Host could be asked to assign a
	 * different JASID to a VM that already has a JASID assigned to it.
	 * So have to first disable the already assigned JASID.
	 */
	if ((vm->as.jasid >= 0) && (vm->as.jasid != jasid)) {
		drm_WARN_ON(&ptdev->base, ptdev->mmu->as.slots[vm->as.jasid].vm != vm);
		panthor_mmu_as_disable(ptdev, vm->as.jasid);
		panthor_vm_release_as_locked(vm);
	}

	if (ptdev->mmu->as.slots[jasid].vm) {
		panthor_mmu_as_disable(ptdev, jasid);
		panthor_vm_release_as_locked(ptdev->mmu->as.slots[jasid].vm);
	}

	vm->as.jasid = jasid;
	set_bit(jasid, &ptdev->mmu->as.alloc_mask);
	ptdev->mmu->as.slots[jasid].vm = vm;

out_enable_as:
	transtab = cfg->arm_lpae_s1_cfg.ttbr;
	transcfg = AS_TRANSCFG_PTW_MEMATTR_WB |
		   AS_TRANSCFG_PTW_RA |
		   AS_TRANSCFG_ADRMODE_AARCH64_4K |
		   AS_TRANSCFG_INA_BITS(55 - ptdev->props->mmu_va_bits);
	if (ptdev->coherent)
		transcfg |= AS_TRANSCFG_PTW_SH_OS;

	/* If the VM is re-activated, we clear the fault. */
	vm->unhandled_fault = false;

	/* Unhandled pagefault on this AS, clear the fault and enable the AS,
	 * which re-enables interrupts.
	 */
	fault_mask = panthor_mmu_as_fault_mask(ptdev, jasid);
	if (ptdev->mmu->as.faulty_mask & fault_mask) {
		gpu_write(ptdev, MMU_IRQ_REG(ptdev, MMU_INT_CLEAR), fault_mask);
		ptdev->mmu->as.faulty_mask &= ~panthor_mmu_as_fault_mask(ptdev, jasid);
	}

	ret = panthor_mmu_as_enable(vm->ptdev, vm->as.jasid, transtab, transcfg, vm->memattr);
	if (!ret && vm->locked_region.size) {
		lock_region(ptdev, vm->as.jasid, vm->locked_region.start, vm->locked_region.size);
		ret = wait_ready(ptdev, vm->as.jasid, true);
	}

	return ret;
}

int panthor_vm_active_with_jasid(struct panthor_vm *vm, int jasid,
				 bool force_enable)
{
	struct panthor_device *ptdev = vm->ptdev;
	int ret;

	mutex_lock(&ptdev->mmu->as.slots_lock);
	ret = panthor_vm_active_with_jasid_locked(vm, jasid, force_enable);
	mutex_unlock(&ptdev->mmu->as.slots_lock);

	return ret;
}

int panthor_vm_alloc_id(struct panthor_vm *vm)
{
	struct panthor_device *ptdev = vm->ptdev;

	mutex_lock(&ptdev->mmu->as.slots_lock);
	if (vm->as.id < 0) {
		int id;

		if (drm_WARN_ON(&ptdev->base, refcount_read(&vm->as.active_cnt))) {
			mutex_unlock(&ptdev->mmu->as.slots_lock);
			return -EINVAL;
		}
		mutex_unlock(&ptdev->mmu->as.slots_lock);
		id = idr_alloc_cyclic(&ptdev->mmu->vm.as_idr, NULL, 0,
					  ptdev->fw->iface_ops->get_max_csgs(ptdev) - 1, GFP_KERNEL);
		if (id < 0)
			return -ENOMEM;
		mutex_lock(&ptdev->mmu->as.slots_lock);
		if (!drm_WARN_ON(&ptdev->base, vm->as.id >= 0)) {
			vm->as.id = id;
			refcount_set(&vm->as.active_cnt, 1);
		}
	} else
		refcount_inc(&vm->as.active_cnt);
	mutex_unlock(&ptdev->mmu->as.slots_lock);

	return 0;
}

void panthor_vm_free_id(struct panthor_vm *vm)
{
	struct panthor_device *ptdev = vm->ptdev;

	mutex_lock(&ptdev->mmu->as.slots_lock);

	if (drm_WARN_ON(&ptdev->base, (vm->as.id < 0) || !refcount_read(&vm->as.active_cnt))) {
		mutex_unlock(&ptdev->mmu->as.slots_lock);
		return;
	}

	if (refcount_dec_and_test(&vm->as.active_cnt)) {
		if (vm->as.jasid >= 0) {
			if (!ptdev->mmu->as.slots_disabled)
				panthor_mmu_as_disable(ptdev, vm->as.jasid);
			panthor_vm_release_as_locked(vm);
		}
		idr_remove(&ptdev->mmu->vm.as_idr, vm->as.id);
		vm->as.id = -1;
	}

	mutex_unlock(&ptdev->mmu->as.slots_lock);
}

/**
 * panthor_vm_jasid() - Get the AS slot attached to a VM
 * @vm: VM to get the AS slot of.
 *
 * Return: -1 if the VM is not assigned an AS slot yet, >= 0 otherwise.
 */
int panthor_vm_jasid(struct panthor_vm *vm)
{
	return vm->as.jasid;
}

/**
 * panthor_vm_active() - Flag a VM as active
 * @vm: VM to flag as active.
 *
 * Assigns an address space to a VM so it can be used by the GPU/MCU.
 *
 * Return: 0 on success, a negative error code otherwise.
 */
int panthor_vm_active(struct panthor_vm *vm)
{
	struct panthor_device *ptdev = vm->ptdev;
	struct io_pgtable_cfg *cfg = &io_pgtable_ops_to_pgtable(vm->pgtbl_ops)->cfg;
	int ret = 0, as, cookie;
	u64 transtab, transcfg;
	u32 fault_mask;

	if (!drm_dev_enter(&ptdev->base, &cookie))
		return -ENODEV;

	if (refcount_inc_not_zero(&vm->as.active_cnt))
		goto out_dev_exit;

	mutex_lock(&ptdev->mmu->as.slots_lock);

	if (refcount_inc_not_zero(&vm->as.active_cnt))
		goto out_unlock;

	/* As soon as active is called, we place the VM at the end of the VM LRU.
	 * If something fails after that, the only downside is that this VM that
	 * never became active in the first place will be reclaimed last, but
	 * that's an acceptable trade-off.
	 */
	mutex_lock(&ptdev->reclaim.lock);
	if (vm->reclaim.lru.count)
		list_move_tail(&vm->reclaim.lru_node, &ptdev->reclaim.vms);
	mutex_unlock(&ptdev->reclaim.lock);

	as = vm->as.jasid;
	if (as >= 0) {
		/* Unhandled pagefault on this AS, the MMU was disabled. We need to
		 * re-enable the MMU after clearing+unmasking the AS interrupts.
		 */
		if (ptdev->mmu->as.faulty_mask & panthor_mmu_as_fault_mask(ptdev, as))
			goto out_enable_as;

		goto out_make_active;
	}

	/* Check for a free AS */
	if (vm->for_mcu) {
		drm_WARN_ON(&ptdev->base, ptdev->mmu->as.alloc_mask & BIT(0));
		as = 0;
	} else {
		as = ffz(ptdev->mmu->as.alloc_mask | BIT(0));
	}

	if (!(BIT(as) & ptdev->gpu_info.as_present)) {
		struct panthor_vm *lru_vm;

		lru_vm = list_first_entry_or_null(&ptdev->mmu->as.lru_list,
						  struct panthor_vm,
						  as.lru_node);
		if (drm_WARN_ON(&ptdev->base, !lru_vm)) {
			ret = -EBUSY;
			goto out_unlock;
		}

		drm_WARN_ON(&ptdev->base, refcount_read(&lru_vm->as.active_cnt));
		as = lru_vm->as.jasid;
		panthor_vm_release_as_locked(lru_vm);
	}

	/* Assign the free or reclaimed AS to the FD */
	vm->as.jasid = as;
	set_bit(as, &ptdev->mmu->as.alloc_mask);
	ptdev->mmu->as.slots[as].vm = vm;

out_enable_as:
	transtab = cfg->arm_lpae_s1_cfg.ttbr;
	transcfg = AS_TRANSCFG_PTW_MEMATTR_WB |
		   AS_TRANSCFG_PTW_RA |
		   AS_TRANSCFG_ADRMODE_AARCH64_4K |
		   AS_TRANSCFG_INA_BITS(55 - ptdev->props->mmu_va_bits);
	if (ptdev->coherent)
		transcfg |= AS_TRANSCFG_PTW_SH_OS;

	/* If the VM is re-activated, we clear the fault. */
	vm->unhandled_fault = false;

	/* Unhandled pagefault on this AS, clear the fault and enable the AS,
	 * which re-enables interrupts.
	 */
	fault_mask = panthor_mmu_as_fault_mask(ptdev, as);
	if (ptdev->mmu->as.faulty_mask & fault_mask) {
		gpu_write(ptdev, MMU_IRQ_REG(ptdev, MMU_INT_CLEAR), fault_mask);
		ptdev->mmu->as.faulty_mask &= ~fault_mask;
	}

	ret = panthor_mmu_as_enable(vm->ptdev, vm->as.jasid, transtab, transcfg, vm->memattr);
	if (!ret && vm->locked_region.size) {
		lock_region(ptdev, vm->as.jasid, vm->locked_region.start, vm->locked_region.size);
		ret = wait_ready(ptdev, vm->as.jasid, true);
	}

out_make_active:
	if (!ret) {
		refcount_set(&vm->as.active_cnt, 1);
		list_del_init(&vm->as.lru_node);
	}

out_unlock:
	mutex_unlock(&ptdev->mmu->as.slots_lock);

out_dev_exit:
	drm_dev_exit(cookie);
	return ret;
}

/**
 * panthor_vm_idle() - Flag a VM idle
 * @vm: VM to flag as idle.
 *
 * When we know the GPU is done with the VM (no more jobs to process),
 * we can relinquish the AS slot attached to this VM, if any.
 *
 * We don't release the slot immediately, but instead place the VM in
 * the LRU list, so it can be evicted if another VM needs an AS slot.
 * This way, VMs keep attached to the AS they were given until we run
 * out of free slot, limiting the number of MMU operations (TLB flush
 * and other AS updates).
 */
void panthor_vm_idle(struct panthor_vm *vm)
{
	struct panthor_device *ptdev = vm->ptdev;

	if (!refcount_dec_and_mutex_lock(&vm->as.active_cnt, &ptdev->mmu->as.slots_lock))
		return;

	if (!drm_WARN_ON(&ptdev->base, vm->as.jasid == -1 || !list_empty(&vm->as.lru_node)))
		list_add_tail(&vm->as.lru_node, &ptdev->mmu->as.lru_list);

	refcount_set(&vm->as.active_cnt, 0);
	mutex_unlock(&ptdev->mmu->as.slots_lock);
}

u32 panthor_vm_page_size(struct panthor_vm *vm)
{
	const struct io_pgtable *pgt = io_pgtable_ops_to_pgtable(vm->pgtbl_ops);
	u32 pg_shift = ffs(pgt->cfg.pgsize_bitmap) - 1;

	return 1u << pg_shift;
}

static void panthor_vm_stop(struct panthor_vm *vm)
{
	drm_sched_stop(&vm->sched, NULL);
}

static void panthor_vm_start(struct panthor_vm *vm)
{
	drm_sched_start(&vm->sched, 0);
}

/**
 * panthor_vm_as() - Get the context ID assigned to a VM
 * @vm: VM to get the context ID of.
 *
 * Return: -1 if the VM is not assigned a context ID yet, >= 0 otherwise.
 */
int panthor_vm_as(struct panthor_vm *vm)
{
	drm_WARN_ON_ONCE(&vm->ptdev->base,
			 !panthor_hw_has_feature(vm->ptdev, PANTHOR_HW_FEATURE_FW_SCHED));

	return vm->as.id;
}

struct panthor_kernel_bo *panthor_vm_ctx_priv_kbo(struct panthor_vm *vm)
{
	return vm->ctx_priv_kbo;
}

struct panthor_kernel_bo *panthor_vm_ctx_input_kbo(struct panthor_vm *vm)
{
	return vm->ctx_input_kbo;
}

static size_t get_pgsize(u64 addr, size_t size, size_t *count)
{
	/*
	 * io-pgtable only operates on multiple pages within a single table
	 * entry, so we need to split at boundaries of the table size, i.e.
	 * the next block size up. The distance from address A to the next
	 * boundary of block size B is logically B - A % B, but in unsigned
	 * two's complement where B is a power of two we get the equivalence
	 * B - A % B == (B - A) % B == (n * B - A) % B, and choose n = 0 :)
	 */
	size_t blk_offset = -addr % SZ_2M;

	if (blk_offset || size < SZ_2M) {
		*count = min_not_zero(blk_offset, size) / SZ_4K;
		return SZ_4K;
	}
	blk_offset = -addr % SZ_1G ?: SZ_1G;
	*count = min(blk_offset, size) / SZ_2M;
	return SZ_2M;
}

static int panthor_vm_flush_range(struct panthor_vm *vm, u64 iova, u64 size)
{
	struct panthor_device *ptdev = vm->ptdev;
	int ret = 0, cookie;

	if ((vm->as.jasid < 0) || ptdev->mmu->as.slots_disabled)
		return 0;

	/* If the device is unplugged, we just silently skip the flush. */
	if (!drm_dev_enter(&ptdev->base, &cookie))
		return 0;

	if (panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_FW_SCHED)) {
		down_read(&ptdev->protm.sync_lock);
		mutex_lock(&ptdev->mmu->as.slots_lock);
		if ((vm->as.jasid >= 0) && !ptdev->mmu->as.slots_disabled) {
			ret = mmu_hw_do_operation_locked(ptdev, vm->as.jasid, iova, size,
							 AS_COMMAND_FLUSH_PT);
		}
		mutex_unlock(&ptdev->mmu->as.slots_lock);
		up_read(&ptdev->protm.sync_lock);
	} else {
		mutex_lock(&ptdev->mmu->as.slots_lock);
		ret = mmu_hw_do_operation_locked(ptdev, vm->as.jasid, iova, size,
						 AS_COMMAND_FLUSH_PT);
		mutex_unlock(&ptdev->mmu->as.slots_lock);
	}

	drm_dev_exit(cookie);
	return ret;
}

/**
 * panthor_vm_flush_all() - Flush L2 caches for the entirety of a VM's AS
 * @vm: VM whose cache to flush
 *
 * Return: 0 on success, a negative error code if flush failed.
 */
int panthor_vm_flush_all(struct panthor_vm *vm)
{
	return panthor_vm_flush_range(vm, vm->base.mm_start, vm->base.mm_range);
}

static int panthor_vm_unmap_pages(struct panthor_vm *vm, u64 iova, u64 size, u32 granularity)
{
	struct panthor_device *ptdev = vm->ptdev;
	struct io_pgtable_ops *ops = vm->pgtbl_ops;
	u64 offset = 0;
#if IS_ENABLED(CONFIG_MALI_MTK_PKMD_MMU_PAGE_FAULT_LOG)
	struct mtk_mmu_debug_info mmu_debug_info;
	u64 time_in_ns;
#endif /* CONFIG_MALI_MTK_PKMD_MMU_PAGE_FAULT_LOG */

	if (granularity && !IS_ALIGNED(iova, granularity))
		return -EINVAL;

	drm_WARN_ON(&ptdev->base,
			(iova < vm->locked_region.start) ||
			(iova + size > vm->locked_region.start + vm->locked_region.size));
	drm_dbg(&ptdev->base, "unmap: as=%d, iova=%llx, len=%llx", vm->as.jasid, iova, size);
#if IS_ENABLED(CONFIG_MALI_MTK_PKMD_MMU_PAGE_FAULT_LOG)
	if (vm) {
		mutex_lock(&ptdev->mmu_debug_info_lock);
		time_in_ns = ktime_get_raw_ns() / 1000;
		mmu_debug_info = (struct mtk_mmu_debug_info) { time_in_ns,
								size,
								iova,
								panthor_vm_client_id(vm),
								panthor_vm_id(vm),
								vm->group_tgid,
								vm->as.jasid,
								vm->for_mcu,
								MMU_OP_UNMAP};
		ptdev->mmu_dbg[ptdev->mmu_debug_info_head % MMU_DEBUG_INFO_BUFFER_SIZE] = mmu_debug_info;
		ptdev->mmu_debug_info_head++;
		mutex_unlock(&ptdev->mmu_debug_info_lock);

#if IS_ENABLED(CONFIG_MALI_MTK_PKMD_MMU_DBG_LOG)
		if(ptdev->mmu_dbg_config_value != MMU_DBG_CFG_LOG_DIS) {
			drm_err(&ptdev->base, "[MMU][unmap] iova 0x%llx, size 0x%llx, client_id %llx, vm_id %x, as_id %d, for_mcu %x, tgid %d\n",
				iova, size,
				panthor_vm_client_id(vm),
				panthor_vm_id(vm),
				vm->as.jasid,
				vm->for_mcu,
				vm->group_tgid
			);
		}
#endif /* CONFIG_MALI_MTK_PKMD_MMU_DBG_LOG */
	}
#endif /* CONFIG_MALI_MTK_PKMD_MMU_PAGE_FAULT_LOG */

#if IS_ENABLED(CONFIG_MALI_MTK_PKMD_MMU_DBG_LOG)
	if(ptdev->mmu_dbg_config_value == MMU_DBG_CFG_LOG_BT_EN) {
		dump_stack();
	}
#endif /* CONFIG_MALI_MTK_PKMD_MMU_DBG_LOG */

	while (offset < size) {
		size_t unmapped_sz = 0, pgcount;
		size_t next_sz = granularity ? min(granularity, size - offset) : size - offset;
		size_t pgsize = get_pgsize(iova + offset, next_sz, &pgcount);

		if (granularity) {
			if (!ops->iova_to_phys(ops, iova + offset)) {
				offset += pgsize * pgcount;
				continue;
			}
		}

#if IS_ENABLED(CONFIG_MALI_MTK_PKMD_MMU_DBG_LOG)
		if(ptdev->mmu_dbg_config_value >= MMU_DBG_CFG_LOG_PA_EN) {
			drm_err(&ptdev->base, "[MMU][unmap] as=%d, iova=%llx, paddr=%llx\n",
				vm->as.jasid, iova + offset, ops->iova_to_phys(ops, iova + offset));
		}
#endif /* CONFIG_MALI_MTK_PKMD_MMU_DBG_LOG */

		unmapped_sz = ops->unmap_pages(ops, iova + offset, pgsize, pgcount, NULL);

		if (drm_WARN_ON(&ptdev->base, unmapped_sz != pgsize * pgcount)) {
			drm_err(&ptdev->base, "failed to unmap range %llx-%llx (requested range %llx-%llx)\n",
				iova + offset + unmapped_sz,
				iova + offset + pgsize * pgcount,
				iova, iova + size);
			return  -EINVAL;
		}
		offset += unmapped_sz;
	}

	return 0;
}

static int
panthor_vm_map_pages(struct panthor_vm *vm, u64 iova, int prot, u64 policy_bits,
			 struct sg_table *sgt, u64 offset, u64 size)
{
	struct panthor_device *ptdev = vm->ptdev;
	unsigned int count;
	struct scatterlist *sgl;
	struct io_pgtable_ops *ops = vm->pgtbl_ops;
	u64 start_iova = iova;
	int ret;

	if (!size)
		return 0;

	drm_WARN_ON(&ptdev->base,
			(iova < vm->locked_region.start) ||
			(iova + size > vm->locked_region.start + vm->locked_region.size));

#if IS_ENABLED(CONFIG_MALI_MTK_PKMD_MMU_DBG_LOG)
	if(ptdev->mmu_dbg_config_value == MMU_DBG_CFG_LOG_BT_EN) {
		dump_stack();
	}
#endif /* CONFIG_MALI_MTK_PKMD_MMU_DBG_LOG */

	for_each_sgtable_dma_sg(sgt, sgl, count) {
		dma_addr_t paddr = sg_dma_address(sgl);
		size_t len = sg_dma_len(sgl);

		if (len <= offset) {
			offset -= len;
			continue;
		}

		paddr += offset;
		len -= offset;
		len = min_t(size_t, len, size);
		size -= len;

		drm_dbg(&ptdev->base, "map: as=%d, iova=%llx, paddr=%pad, len=%zx, policy_bits=0x%llx",
			vm->as.jasid, iova, &paddr, len, policy_bits);

#if IS_ENABLED(CONFIG_MALI_MTK_PKMD_MMU_DBG_LOG)
		if(ptdev->mmu_dbg_config_value >= MMU_DBG_CFG_LOG_PA_EN) {
			drm_err(&ptdev->base, "[MMU][map] as=%d, iova=%llx, paddr=%pad, len=%zx\n",
				vm->as.jasid, iova, &paddr, len);
		}
#endif /* CONFIG_MALI_MTK_PKMD_MMU_DBG_LOG */

		while (len) {
			size_t pgcount, mapped = 0;
			size_t pgsize = get_pgsize(iova | paddr, len, &pgcount);

			ret = ops->map_pages(ops, iova, paddr,
						 pgsize, pgcount, prot, GFP_KERNEL, &mapped,
						 policy_bits);
			iova += mapped;
			paddr += mapped;
			len -= mapped;

			if (drm_WARN_ON(&ptdev->base, !ret && !mapped))
				ret = -ENOMEM;

			if (ret) {
				/* If something failed, unmap what we've already mapped before
				 * returning. The unmap call is not supposed to fail.
				 */
				drm_WARN_ON(&ptdev->base,
						panthor_vm_unmap_pages(vm, start_iova,
								   iova - start_iova, 0));
				return ret;
			}
		}

		if (!size)
			break;

		offset = 0;
	}

	return 0;
}

static int panthor_vm_map_single_page(struct panthor_vm *vm, u64 iova, int prot, u64 policy_bits,
					  struct sg_table *sgt, u64 offset,
					  u64 size)
{
	struct panthor_device *ptdev = vm->ptdev;
	struct scatterlist *sgl = sgt->sgl;
	struct io_pgtable_ops *ops = vm->pgtbl_ops;
	u64 start_iova = iova;
	size_t len;
	u32 vm_pgsz = panthor_vm_page_size(vm);
	dma_addr_t paddr;

	if (!size)
		return 0;

	if (offset || !sgl)
		return -EINVAL;

	len = sg_dma_len(sgl);

	if (len < vm_pgsz)
		return -EINVAL;

	paddr = sg_dma_address(sgl);

	/* Virtual address range and physical address of the page shall be
	 * GPU page size aligned.
	 */
	if (!IS_ALIGNED(iova | size | paddr, vm_pgsz))
		return -EINVAL;

	drm_dbg(&ptdev->base, "map: as=%d, iova=%llx, paddr=%pad, len=%zx",
		vm->as.jasid, iova, &paddr, len);

#if IS_ENABLED(CONFIG_MALI_MTK_PKMD_MMU_DBG_LOG)
	if(ptdev->mmu_dbg_config_value >= MMU_DBG_CFG_LOG_PA_EN) {
		drm_err(&ptdev->base, "[MMU][map] as=%d, iova=%llx, paddr=%pad, len=%zx\n",
			vm->as.jasid, iova, &paddr, len);
	}
	if(ptdev->mmu_dbg_config_value == MMU_DBG_CFG_LOG_BT_EN) {
		dump_stack();
	}
#endif /* CONFIG_MALI_MTK_PKMD_MMU_DBG_LOG */

	while (size) {
		size_t mapped = 0;
		int ret;

		ret = ops->map_pages(ops, iova, paddr, vm_pgsz, 1, prot,
					 GFP_KERNEL, &mapped, policy_bits);
		iova += mapped;
		size -= mapped;

		if (drm_WARN_ON(&ptdev->base, !ret && !mapped))
			ret = -ENOMEM;

		if (ret) {
			/* If something failed, unmap what we've already mapped before
			 * returning. The unmap call is not supposed to fail.
			 */
			drm_WARN_ON(&ptdev->base,
					panthor_vm_unmap_pages(vm, start_iova,
							   iova - start_iova, 0));
			return ret;
		}
	}

	return 0;
}

static int flags_to_prot(u64 flags)
{
	int prot = 0;

	if (flags & DRM_PANTHOR_VM_BIND_OP_MAP_NOEXEC)
		prot |= IOMMU_NOEXEC;

	if (!(flags & DRM_PANTHOR_VM_BIND_OP_MAP_UNCACHED))
		prot |= IOMMU_CACHE;

	if (flags & DRM_PANTHOR_VM_BIND_OP_MAP_COHERENT)
		prot |= IOMMU_COHERENT;

	if (flags & DRM_PANTHOR_VM_BIND_OP_MAP_READONLY)
		prot |= IOMMU_READ;
	else
		prot |= IOMMU_READ | IOMMU_WRITE;

	return prot;
}

/**
 * panthor_vm_alloc_va() - Allocate a region in the auto-va space
 * @vm: VM to allocate a region on.
 * @va: start of the VA range. Can be PANTHOR_VM_KERNEL_AUTO_VA if the user
 * wants the VA to be automatically allocated from the auto-VA range.
 * @size: size of the VA range.
 * @va_node: drm_mm_node to initialize. Must be zero-initialized.
 *
 * Some GPU objects, like heap chunks, are fully managed by the kernel and
 * need to be mapped to the userspace VM, in the region reserved for kernel
 * objects.
 *
 * This function takes care of allocating a region in the kernel auto-VA space.
 *
 * Return: 0 on success, an error code otherwise.
 */
int
panthor_vm_alloc_va(struct panthor_vm *vm, u64 va, u64 size,
			struct drm_mm_node *va_node)
{
	ssize_t vm_pgsz = panthor_vm_page_size(vm);
	int ret;

	if (!size || !IS_ALIGNED(size, vm_pgsz))
		return -EINVAL;

	if (va != PANTHOR_VM_KERNEL_AUTO_VA && !IS_ALIGNED(va, vm_pgsz))
		return -EINVAL;

	mutex_lock(&vm->mm_lock);
	if (va != PANTHOR_VM_KERNEL_AUTO_VA) {
		va_node->start = va;
		va_node->size = size;
		ret = drm_mm_reserve_node(&vm->mm, va_node);
	} else {
		ret = drm_mm_insert_node_in_range(&vm->mm, va_node, size,
						  size >= SZ_2M ? SZ_2M : SZ_4K,
						  0, vm->kernel_auto_va.start,
						  vm->kernel_auto_va.end,
						  DRM_MM_INSERT_BEST);
	}
	mutex_unlock(&vm->mm_lock);

	return ret;
}

/**
 * panthor_vm_free_va() - Free a region allocated with panthor_vm_alloc_va()
 * @vm: VM to free the region on.
 * @va_node: Memory node representing the region to free.
 */
void panthor_vm_free_va(struct panthor_vm *vm, struct drm_mm_node *va_node)
{
	mutex_lock(&vm->mm_lock);
	drm_mm_remove_node(va_node);
	mutex_unlock(&vm->mm_lock);
}

static void panthor_vm_bo_put(struct drm_gpuvm_bo *vm_bo)
{
	struct panthor_gem_object *bo = to_panthor_bo(vm_bo->obj);
	struct drm_gpuvm *vm = vm_bo->vm;

	/* We must retain the GEM before calling drm_gpuvm_bo_put(),
	 * otherwise the mutex might be destroyed while we hold it.
	 * Same goes for the VM, since we take the VM resv lock.
	 */
	drm_gem_object_get(&bo->base);
	drm_gpuvm_get(vm);

	/* We take the resv lock to protect against concurrent accesses to the
	 * gpuvm evicted/extobj lists that are modified in
	 * drm_gpuvm_bo_destroy(), which is called if drm_gpuvm_bo_put()
	 * releases sthe last vm_bo reference.
	 * We take the BO GPUVA list lock to protect the vm_bo removal from the
	 * GEM vm_bo list.
	 */
	dma_resv_lock(drm_gpuvm_resv(vm), NULL);
	mutex_lock(&bo->base.gpuva.lock);
	drm_gpuvm_bo_put(vm_bo);
	if (drm_gpuvm_resv(vm) == bo->base.resv)
		panthor_gem_update_reclaim_state_locked(bo, NULL);
	mutex_unlock(&bo->base.gpuva.lock);
	dma_resv_unlock(drm_gpuvm_resv(vm));

	/* We couldn't call this when we unlinked, because the resv lock can't
	 * be taken in the dma signalling path, so call it now.
	 */
	if (drm_gpuvm_resv(vm) != bo->base.resv) {
		dma_resv_lock(bo->base.resv, NULL);
		mutex_lock(&bo->base.gpuva.lock);
		panthor_gem_update_reclaim_state_locked(bo, NULL);
		mutex_unlock(&bo->base.gpuva.lock);
		dma_resv_unlock(bo->base.resv);
	}

	drm_gpuvm_put(vm);
	drm_gem_object_put(&bo->base);
}

static int panthor_vm_lock_region_locked(struct panthor_vm *vm, u64 start, u64 size)
{
	struct panthor_device *ptdev = vm->ptdev;

	guard(mutex)(&ptdev->mmu->as.slots_lock);

	drm_WARN_ON(&ptdev->base, vm->locked_region.start || vm->locked_region.size);
	vm->locked_region.start = start;
	vm->locked_region.size = size;

	if ((vm->as.jasid < 0) || ptdev->mmu->as.slots_disabled)
		return 0;

	panthor_fw_pmode_exit_sync(ptdev);
	lock_region(ptdev, vm->as.jasid, start, size);
	return wait_ready(ptdev, vm->as.jasid, true);
}

static int panthor_vm_lock_region(struct panthor_vm *vm, u64 start, u64 size)
{
	struct panthor_device *ptdev = vm->ptdev;

	if (panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_FW_SCHED))
		down_read(&ptdev->protm.sync_lock);

	return panthor_vm_lock_region_locked(vm, start, size);
}

static void panthor_vm_unlock_region_locked(struct panthor_vm *vm)
{
	struct panthor_device *ptdev = vm->ptdev;

	guard(mutex)(&ptdev->mmu->as.slots_lock);

	vm->locked_region.start = 0;
	vm->locked_region.size = 0;

	if ((vm->as.jasid < 0) || ptdev->mmu->as.slots_disabled)
		return;

	mmu_hw_do_flush_on_gpu_ctrl(ptdev, vm->as.jasid, AS_COMMAND_FLUSH_MEM);
}

static void panthor_vm_unlock_region(struct panthor_vm *vm)
{
	struct panthor_device *ptdev = vm->ptdev;

	panthor_vm_unlock_region_locked(vm);

	if (panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_FW_SCHED))
		up_read(&ptdev->protm.sync_lock);
}

#define PANTHOR_USERPTR_VMA_FLAG	DRM_PANTHOR_VM_BIND_OP_TYPE_MAP_USERPTR
static bool panthor_vma_is_userptr(struct panthor_vma *vma)
{
	return vma->flags & PANTHOR_USERPTR_VMA_FLAG;
}

static u64 npages_in_range(unsigned long start, unsigned long end)
{
	return (end - start) >> PAGE_SHIFT;
}

static void userptr_free_sg(struct panthor_vm *vm,
				struct panthor_userptr_vma *userptr_vma)
{
	enum dma_data_direction dir =
		(userptr_vma->base.flags & DRM_PANTHOR_VM_BIND_OP_MAP_READONLY) ?
			DMA_TO_DEVICE : DMA_BIDIRECTIONAL;

	lockdep_assert_held(&vm->op_lock);

	dma_sync_sgtable_for_device(vm->ptdev->base.dev, userptr_vma->sg, dir);
	dma_unmap_sgtable(vm->ptdev->base.dev, userptr_vma->sg, dir, 0);

	sg_free_table(userptr_vma->sg);
	userptr_vma->sg = NULL;
}

static int userptr_alloc_sg(struct panthor_vm *vm, struct sg_table *st,
				struct hmm_range *range)
{
	unsigned long i, npages, hmm_pfn;
	unsigned long num_chunks = 0;

	mutex_lock(&vm->op_lock);

	if (mmu_interval_read_retry(range->notifier, range->notifier_seq)) {
		mutex_unlock(&vm->op_lock);
		return -EAGAIN;
	}

	npages = npages_in_range(range->start, range->end);
	for (i = 0; i < npages;) {
		unsigned long len;

		hmm_pfn = range->hmm_pfns[i];
		drm_WARN_ON(&vm->ptdev->base, !(hmm_pfn & HMM_PFN_VALID));

		len = 1UL << hmm_pfn_to_map_order(hmm_pfn);

		/* If order > 0 the page may extend beyond range->start */
		len -= (hmm_pfn & ~HMM_PFN_FLAGS) & (len - 1);
		i += len;
		num_chunks++;
	}
	mutex_unlock(&vm->op_lock);

	return sg_alloc_table(st, num_chunks, GFP_KERNEL);
}

static int userptr_build_sg(struct panthor_vm *vm, struct hmm_range *range,
				struct sg_table *st, bool write)
{
	unsigned long npages = npages_in_range(range->start, range->end);
	struct scatterlist *sgl;
	struct page *page;
	unsigned long i, j;

	lockdep_assert_held(&vm->op_lock);

	i = 0;
	for_each_sg(st->sgl, sgl, st->nents, j) {
		unsigned long hmm_pfn, size;

		hmm_pfn = range->hmm_pfns[i];
		page = hmm_pfn_to_page(hmm_pfn);
		drm_WARN_ON(&vm->ptdev->base, is_device_private_page(page));

		size = 1UL << hmm_pfn_to_map_order(hmm_pfn);
		size -= page_to_pfn(page) & (size - 1);
		i += size;

		if (unlikely(j == st->nents - 1)) {
			drm_WARN_ON(&vm->ptdev->base, i < npages);
			if (i > npages)
				size -= (i - npages);

			sg_mark_end(sgl);
		} else {
			drm_WARN_ON(&vm->ptdev->base, i >= npages);
		}

		sg_set_page(sgl, page, size << PAGE_SHIFT, 0);
	}

	/* CPU cache will be cleaned for the pages on map, which is needed
	 * before mapping the pages to GPU.
	 */
	return dma_map_sgtable(vm->ptdev->base.dev, st,
				   write ? DMA_BIDIRECTIONAL : DMA_TO_DEVICE, 0);
}

static void cleanup_userptr_vma(struct panthor_vm *vm, struct panthor_vma *vma)
{
	struct panthor_userptr_vma *userptr_vma =
		container_of(vma, struct panthor_userptr_vma, base);

	mmu_interval_notifier_remove(&userptr_vma->notifier);

	guard(mutex)(&vm->userptr_rebind_lock);
	mutex_lock(&vm->op_lock);

	drm_WARN_ON_ONCE(&vm->ptdev->base, userptr_vma->initial_bind);
	drm_WARN_ON_ONCE(&vm->ptdev->base, userptr_vma->gpu_mapped);

	if (userptr_vma->sg)
		userptr_free_sg(vm, userptr_vma);

	mutex_unlock(&vm->op_lock);

	kfree(userptr_vma);
}

static int get_userptr_pages(struct panthor_vm *vm,
			  struct panthor_userptr_vma *userptr_vma)
{
	unsigned long timeout;
	unsigned long *pfns;
	struct panthor_device *ptdev = vm->ptdev;
	u64 userptr_start = userptr_vma->base.base.gem.offset;
	u64 userptr_end = userptr_start + userptr_vma->base.base.va.range;
	struct hmm_range hmm_range = {
		.pfn_flags_mask = 0, /* ignore pfns */
		.default_flags = HMM_PFN_REQ_FAULT,
		.start = userptr_start,
		.end = userptr_end,
		.notifier = &userptr_vma->notifier,
		.dev_private_owner = &vm->ptdev->base,
	};
	bool write = !(userptr_vma->base.flags & DRM_PANTHOR_VM_BIND_OP_MAP_READONLY);
	unsigned long notifier_seq;
	u64 npages;
	int ret;

	notifier_seq = mmu_interval_read_begin(&userptr_vma->notifier);
	if (notifier_seq == userptr_vma->notifier_seq)
		return 0;

	if (drm_WARN(&vm->ptdev->base, userptr_vma->sg, "SGT already allocated"))
		userptr_free_sg(vm, userptr_vma);

	npages = npages_in_range(userptr_start, userptr_end);
	pfns = kvmalloc_array(npages, sizeof(*pfns), GFP_KERNEL);
	if (unlikely(!pfns))
		return -ENOMEM;

	if (write)
		hmm_range.default_flags |= HMM_PFN_REQ_WRITE;

	if (!mmget_not_zero(userptr_vma->notifier.mm)) {
		ret = -EFAULT;
		goto free_pfns;
	}

	hmm_range.hmm_pfns = pfns;
	timeout = jiffies + msecs_to_jiffies(HMM_RANGE_DEFAULT_TIMEOUT);

	while (true) {
		hmm_range.notifier_seq = mmu_interval_read_begin(&userptr_vma->notifier);

		mmap_read_lock(userptr_vma->notifier.mm);
		ret = hmm_range_fault(&hmm_range);
		mmap_read_unlock(userptr_vma->notifier.mm);

		if (ret == -EBUSY) {
			if (time_after(jiffies, timeout))
				break;
			continue;
		}
		break;
	}

	mmput(userptr_vma->notifier.mm);

	if (ret)
		goto free_pfns;

	ret = userptr_alloc_sg(vm, &userptr_vma->sgt, &hmm_range);
	if (ret) {
		drm_info(&ptdev->base, "Userptr range invalidated while allocating SGT\n");
		goto free_pfns;
	}

	mutex_lock(&vm->op_lock);
	if (mmu_interval_read_retry(hmm_range.notifier, hmm_range.notifier_seq)) {
		drm_info(&ptdev->base, "Userptr range invalidated while allocating SGT\n");
		ret = -EAGAIN;
		goto out_unlock;
	}

	ret = userptr_build_sg(vm, &hmm_range, &userptr_vma->sgt, write);
	if (ret)
		goto out_unlock;

	userptr_vma->sg = &userptr_vma->sgt;
	userptr_vma->notifier_seq = hmm_range.notifier_seq;
	mutex_unlock(&vm->op_lock);
	kvfree(pfns);
	return 0;

out_unlock:
	mutex_unlock(&vm->op_lock);
	sg_free_table(&userptr_vma->sgt);
free_pfns:
	kvfree(pfns);
	return ret;
}


static int panthor_vm_rebind_userptr_pages(struct panthor_vm *vm, struct panthor_vma *vma)
{
	struct panthor_userptr_vma *userptr_vma =
		container_of(vma, struct panthor_userptr_vma, base);
	int ret = 0;

	lockdep_assert_held(&vm->userptr_rebind_lock);
	lockdep_assert_held(&vm->op_lock);

	if (unlikely(vm->unusable))
		return -ENOMEM;
	if (drm_WARN_ON_ONCE(&vm->ptdev->base, !userptr_vma->initial_bind))
		return -EINVAL;
	if (drm_WARN_ON(&vm->ptdev->base, userptr_vma->gpu_mapped))
		return 0;

	mutex_unlock(&vm->op_lock);
	ret = get_userptr_pages(vm, userptr_vma);
	mutex_lock(&vm->op_lock);

	if (ret) {
		/* Fatal error */
		vm->unusable = true;
		goto out;
	}

	/* Unmapping of the userptr occurred while pinning the backing pages */
	if (!userptr_vma->initial_bind)
		goto out;

	ret = mmu_interval_read_retry(&userptr_vma->notifier, userptr_vma->notifier_seq);
	if (ret)
		goto out;

	ret = panthor_vm_lock_region(vm, userptr_vma->base.base.va.addr,
					userptr_vma->base.base.va.range);
	if (ret)
		goto out_unlock;

	/* Map the new pages */
	ret = panthor_vm_map_pages(vm,
		userptr_vma->base.base.va.addr,
		flags_to_prot(userptr_vma->base.flags),
		POLICY_GROUP_DEFAULT_BITS,
		userptr_vma->sg,
		0,
		userptr_vma->base.base.va.range);

	u32 as_fault_mask = panthor_mmu_as_fault_mask(vm->ptdev, vm->as.jasid);

	gpu_write(vm->ptdev, MMU_IRQ_REG(vm->ptdev, MMU_INT_CLEAR), as_fault_mask);

	userptr_vma->gpu_mapped = true;

out_unlock:
	panthor_vm_unlock_region(vm);
out:
	return ret;
}

static void panthor_vm_cleanup_op_ctx(struct panthor_vm_op_ctx *op_ctx,
					  struct panthor_vm *vm)
{
	struct panthor_vma *vma, *tmp_vma;

	u32 remaining_pt_count = op_ctx->rsvd_page_tables.count -
				 op_ctx->rsvd_page_tables.ptr;

	if (remaining_pt_count) {
		kmem_cache_free_bulk(pt_cache, remaining_pt_count,
					 op_ctx->rsvd_page_tables.pages +
					 op_ctx->rsvd_page_tables.ptr);
	}

	kfree(op_ctx->rsvd_page_tables.pages);

	if (op_ctx->map.vm_bo)
		panthor_vm_bo_put(op_ctx->map.vm_bo);

	if (op_ctx->map.bo) {
		panthor_gem_unpin(op_ctx->map.bo);
		drm_gem_object_put(&op_ctx->map.bo->base);
	}

	for (u32 i = 0; i < ARRAY_SIZE(op_ctx->preallocated_vmas); i++)
		kfree(op_ctx->preallocated_vmas[i]);

	list_for_each_entry_safe(vma, tmp_vma, &op_ctx->returned_vmas, node) {
		list_del(&vma->node);
		if (panthor_vma_is_userptr(vma))
			cleanup_userptr_vma(vm, vma);
		else {
			panthor_vm_bo_put(vma->base.vm_bo);
			kfree(vma);
		}

	}
}

static struct panthor_vma *
panthor_vm_op_ctx_get_vma(struct panthor_vm_op_ctx *op_ctx)
{
	for (u32 i = 0; i < ARRAY_SIZE(op_ctx->preallocated_vmas); i++) {
		struct panthor_vma *vma = op_ctx->preallocated_vmas[i];

		if (vma) {
			op_ctx->preallocated_vmas[i] = NULL;
			return vma;
		}
	}

	return NULL;
}

static int
panthor_vm_op_ctx_prealloc_vmas(struct panthor_vm_op_ctx *op_ctx)
{
	u32 vma_count;

	switch (op_ctx->flags & (u32)DRM_PANTHOR_VM_BIND_OP_TYPE_MASK) {
	case DRM_PANTHOR_VM_BIND_OP_TYPE_MAP:
		/* One VMA for the new mapping, and two more VMAs for the remap case
		 * which might contain both a prev and next VA.
		 */
		vma_count = 3;
		break;

	case DRM_PANTHOR_VM_BIND_OP_TYPE_UNMAP:
		/* Two VMAs can be needed for an unmap, as an unmap can happen
		 * in the middle of a drm_gpuva, requiring a remap with both
		 * prev & next VA. Or an unmap can span more than one drm_gpuva
		 * where the first and last ones are covered partially, requiring
		 * a remap for the first with a prev VA and remap for the last
		 * with a next VA.
		 */
		vma_count = 2;
		break;

	default:
		return 0;
	}

	for (u32 i = 0; i < vma_count; i++) {
		struct panthor_vma *vma = kzalloc(sizeof(*vma), GFP_KERNEL);

		if (!vma)
			return -ENOMEM;

		op_ctx->preallocated_vmas[i] = vma;
	}

	return 0;
}

static void panthor_vm_init_op_ctx(struct panthor_vm_op_ctx *op_ctx,
				   u64 size, u64 va, u64 flags)
{
	memset(op_ctx, 0, sizeof(*op_ctx));
	INIT_LIST_HEAD(&op_ctx->returned_vmas);
	op_ctx->flags = flags;
	op_ctx->va.range = size;
	op_ctx->va.addr = va;
}

static int panthor_vm_op_ctx_prealloc_pts(struct panthor_vm_op_ctx *op_ctx)
{
	u64 size = op_ctx->va.range;
	u64 va = op_ctx->va.addr;
	int ret;

	/* L1, L2 and L3 page tables.
	 * We could optimize L3 allocation by iterating over the sgt and merging
	 * 2M contiguous blocks, but it's simpler to over-provision and return
	 * the pages if they're not used.
	 */
	u64 pt_count = ((ALIGN(va + size, 1ull << 39) - ALIGN_DOWN(va, 1ull << 39)) >> 39) +
			   ((ALIGN(va + size, 1ull << 30) - ALIGN_DOWN(va, 1ull << 30)) >> 30) +
			   ((ALIGN(va + size, 1ull << 21) - ALIGN_DOWN(va, 1ull << 21)) >> 21);

	op_ctx->rsvd_page_tables.pages = kcalloc(pt_count,
						 sizeof(*op_ctx->rsvd_page_tables.pages),
						 GFP_KERNEL);
	if (!op_ctx->rsvd_page_tables.pages)
		return -ENOMEM;

	ret = kmem_cache_alloc_bulk(pt_cache, GFP_KERNEL, pt_count,
					op_ctx->rsvd_page_tables.pages);
	op_ctx->rsvd_page_tables.count = ret;
	if (ret != pt_count)
		return -ENOMEM;

	return 0;
}

#define PANTHOR_VM_BIND_OP_MAP_FLAGS \
	(DRM_PANTHOR_VM_BIND_OP_MAP_READONLY | \
	 DRM_PANTHOR_VM_BIND_OP_MAP_NOEXEC | \
	 DRM_PANTHOR_VM_BIND_OP_MAP_UNCACHED | \
	 DRM_PANTHOR_VM_BIND_OP_MAP_SINGLE_PAGE | \
	 DRM_PANTHOR_VM_BIND_OP_MAP_NULL_PAGE | \
	 (u32)DRM_PANTHOR_VM_BIND_OP_TYPE_MASK | \
	 DRM_PANTHOR_VM_BIND_OP_MAP_COHERENT | \
	 (u64)DRM_PANTHOR_VM_BIND_OP_POLICY_ID_MASK)

static int panthor_vm_prepare_map_op_ctx(struct panthor_vm_op_ctx *op_ctx,
					 struct panthor_vm *vm,
					 struct panthor_gem_object *bo,
					 u64 offset,
					 u64 size, u64 va,
					 u64 flags)
{
	struct drm_gpuvm_bo *preallocated_vm_bo;
	struct sg_table *sgt = NULL;
	u8 policy_id;
	u64 new_policy_bits = POLICY_GROUP_DEFAULT_BITS;
	bool policy_found = false;
	int ret;

	trace_panthor_vm_generic_work_guard(vm->ptdev, vm, "ioctl", "prepare_map_op_ctx");

	if (!bo)
		return -EINVAL;

	if ((flags & ~PANTHOR_VM_BIND_OP_MAP_FLAGS) ||
		(flags & (u32)DRM_PANTHOR_VM_BIND_OP_TYPE_MASK) != DRM_PANTHOR_VM_BIND_OP_TYPE_MAP)
		return -EINVAL;

	if (!(flags & DRM_PANTHOR_VM_BIND_OP_MAP_SINGLE_PAGE)) {
		/* Make sure the VA and size are in-bounds. */
		if (size > bo->base.size ||
			offset > bo->base.size - size)
			return -EINVAL;
	}

	if (bo->flags & DRM_PANTHOR_BO_ALLOC_ON_FAULT) {
		if (!IS_ALIGNED(offset | va, bo->alloc_on_fault.granularity)) {
			drm_dbg(&vm->ptdev->base,
				"Cannot bind offset 0x%llX of alloc-on-fault BO to GPU VA 0x%llX - not aligned with granularity 0x%X",
				offset, va, bo->alloc_on_fault.granularity);
			return -EINVAL;
		}
	}

	policy_id = DRM_PANTHOR_VM_BIND_OP_GET_POLICY_ID(flags);
	/**
	 * Lookup policy_bits only when policy_id != POLICY_GROUP_DEFAULT_ID.
	 * POLICY_GROUP_DEFAULT_ID is mapped to POLICY_GROUP_DEFAULT_BITS.
	 */
	if (policy_id != POLICY_GROUP_DEFAULT_ID) {
		for (int i = 0; i < vm->ptdev->policy_groups_count; i++) {
			if (vm->ptdev->policy_groups[i].id == policy_id) {
				new_policy_bits = vm->ptdev->policy_groups[i].policy_bits;
				policy_found = true;
				break;
			}
		}
		if (!policy_found) {
			if (vm->ptdev->policy_groups_count)
				return -EINVAL;
			drm_warn_once(&vm->ptdev->base,
					  "platform not configured to support group_ids");
		}
	}
	/**
	 * Policy bits of a BO can only be changed when it doesn't have memory mapped to
	 * the GPU.
	 */
	scoped_guard(mutex, &bo->base.gpuva.lock) {
		if (list_empty(&bo->base.gpuva.list))
			bo->policy_bits = new_policy_bits;
		else if (bo->policy_bits != new_policy_bits)
			return -EINVAL;
	}

	/* If the BO has an exclusive VM attached, it can't be mapped to other VMs. */
	if (bo->exclusive_vm && bo->exclusive_vm != vm)
		return -EINVAL;

	panthor_vm_init_op_ctx(op_ctx, size, va, flags);

	trace_panthor_vm_generic_work_begin(vm->ptdev, vm, "ioctl", "prealloc_vmas");
	ret = panthor_vm_op_ctx_prealloc_vmas(op_ctx);
	trace_panthor_vm_generic_work_end(vm->ptdev, vm, "ioctl", "prealloc_vmas");
	if (ret)
		goto err_cleanup;

	if (!(bo->flags & DRM_PANTHOR_BO_ALLOC_ON_FAULT)) {
		/* Pre-reserve the BO pages, so the map operation doesn't have to
		 * allocate.
		 */
		trace_panthor_vm_generic_work_begin(vm->ptdev, vm, "ioctl",
							"panthor_gem_pin");
		ret = panthor_gem_pin(bo);
		trace_panthor_vm_generic_work_end(vm->ptdev, vm, "ioctl",
						  "panthor_gem_pin");
		if (ret)
			goto err_cleanup;

		drm_gem_object_get(&bo->base);
		op_ctx->map.bo = bo;

		sgt = panthor_gem_get_dev_sgt(bo);
		if (IS_ERR(sgt)) {
			ret = PTR_ERR(sgt);
			goto err_cleanup;
		}
	}

	trace_panthor_vm_generic_work_begin(vm->ptdev, vm, "ioctl", "preallocated_vm_bo");
	preallocated_vm_bo = drm_gpuvm_bo_create(&vm->base, &bo->base);
	trace_panthor_vm_generic_work_end(vm->ptdev, vm, "ioctl", "preallocated_vm_bo");
	if (!preallocated_vm_bo) {
		ret = -ENOMEM;
		goto err_cleanup;
	}

	/* drm_gpuvm_bo_obtain_prealloc() will call drm_gpuvm_bo_put() on our
	 * pre-allocated BO if the <BO,VM> association exists. Given we
	 * only have one ref on preallocated_vm_bo, drm_gpuvm_bo_destroy() will
	 * be called immediately, and we have to hold the VM resv lock when
	 * calling this function.
	 */
	dma_resv_lock(panthor_vm_resv(vm), NULL);
	mutex_lock(&bo->base.gpuva.lock);
	op_ctx->map.vm_bo = drm_gpuvm_bo_obtain_prealloc(preallocated_vm_bo);
	mutex_unlock(&bo->base.gpuva.lock);
	dma_resv_unlock(panthor_vm_resv(vm));

	op_ctx->map.bo_offset = offset;

	if (!(bo->flags & DRM_PANTHOR_BO_ALLOC_ON_FAULT)) {
		ret = panthor_vm_op_ctx_prealloc_pts(op_ctx);
		if (ret)
			goto err_cleanup;

		/* Insert BO into the extobj list last, when we know nothing can fail. */
		if (bo->base.resv != panthor_vm_resv(vm)) {
			dma_resv_lock(panthor_vm_resv(vm), NULL);
			drm_gpuvm_bo_extobj_add(op_ctx->map.vm_bo);
			dma_resv_unlock(panthor_vm_resv(vm));
		}
	}

	/* And finally update the BO state. */
	dma_resv_lock(bo->base.resv, NULL);
	mutex_lock(&bo->base.gpuva.lock);
	panthor_gem_update_reclaim_state_locked(bo, NULL);
	mutex_unlock(&bo->base.gpuva.lock);
	dma_resv_unlock(bo->base.resv);

	return 0;

err_cleanup:
	panthor_vm_cleanup_op_ctx(op_ctx, vm);
	return ret;
}

static bool userptr_vma_invalidate(struct mmu_interval_notifier *mni,
				   const struct mmu_notifier_range *range,
				   unsigned long cur_seq)
{
	struct panthor_userptr_vma *userptr_vma =
		container_of(mni, struct panthor_userptr_vma, notifier);
	struct panthor_vma *vma = &userptr_vma->base;
	struct panthor_vm *vm = container_of(vma->base.vm, struct panthor_vm, base);

	if (!mmu_notifier_range_blockable(range))
		return false;

	drm_dbg(&vm->ptdev->base,
		"MMU NOTIFIER: GPU addr %llx, size %llx, invalidate range %lx-%lx",
		vma->base.va.addr, vma->base.va.range, range->start, range->end);


	guard(mutex)(&vm->op_lock);

	mmu_interval_set_seq(mni, cur_seq);

	/* No need to stop GPU access if the userptr is not yet bound. */
	if (!userptr_vma->initial_bind || !userptr_vma->gpu_mapped)
		return true;

	if (userptr_vma->gpu_mapped) {
		drm_WARN_ON(&vm->ptdev->base,
				panthor_vm_lock_region(vm, userptr_vma->base.base.va.addr,
							userptr_vma->base.base.va.range));

		panthor_vm_unmap_pages(vm,
			userptr_vma->base.base.va.addr,
			userptr_vma->base.base.va.range, 0);

		panthor_vm_unlock_region(vm);
		userptr_vma->gpu_mapped = false;
	}

	if (userptr_vma->sg)
		userptr_free_sg(vm, userptr_vma);

	return true;
}

static const struct mmu_interval_notifier_ops userptr_vma_notifier_ops = {
	.invalidate = userptr_vma_invalidate,
};

static int panthor_vm_prepare_userptr_map_op_ctx(struct panthor_vm_op_ctx *op_ctx,
						 struct panthor_vm *vm,
						 u64 userptr_va,
						 u64 size, u64 gpu_va,
						 u64 flags)
{
	struct panthor_userptr_vma *userptr_vma;
	u64 pt_count;
	int ret;

	/* Aligned on page size. */
	if (!IS_ALIGNED(gpu_va | userptr_va | size, panthor_vm_page_size(vm)))
		return -EINVAL;

	if (flags & (DRM_PANTHOR_VM_BIND_OP_MAP_SINGLE_PAGE | DRM_PANTHOR_VM_BIND_OP_MAP_NULL_PAGE))
		return -EINVAL;

	/* POLICY_ID is not supported for userptr mappings */
	if (flags & DRM_PANTHOR_VM_BIND_OP_POLICY_ID_MASK)
		return -EINVAL;

	/* Imported memory cannot be GPU executable */
	if (!(flags & DRM_PANTHOR_VM_BIND_OP_MAP_NOEXEC))
		return -EINVAL;

	memset(op_ctx, 0, sizeof(*op_ctx));
	INIT_LIST_HEAD(&op_ctx->returned_vmas);
	op_ctx->flags = flags;
	op_ctx->va.range = size;
	op_ctx->va.addr = gpu_va;

	/* L1, L2 and L3 page tables.
	 * We could optimize L3 allocation by iterating over the sgt and merging
	 * 2M contiguous blocks, but it's simpler to over-provision and return
	 * the pages if they're not used.
	 */
	pt_count = ((ALIGN(gpu_va + size, 1ull << 39) - ALIGN_DOWN(gpu_va, 1ull << 39)) >> 39) +
		   ((ALIGN(gpu_va + size, 1ull << 30) - ALIGN_DOWN(gpu_va, 1ull << 30)) >> 30) +
		   ((ALIGN(gpu_va + size, 1ull << 21) - ALIGN_DOWN(gpu_va, 1ull << 21)) >> 21);

	op_ctx->rsvd_page_tables.pages = kcalloc(pt_count,
						 sizeof(*op_ctx->rsvd_page_tables.pages),
						 GFP_KERNEL);
	if (!op_ctx->rsvd_page_tables.pages) {
		ret = -ENOMEM;
		goto err_cleanup;
	}

	ret = kmem_cache_alloc_bulk(pt_cache, GFP_KERNEL, pt_count,
					op_ctx->rsvd_page_tables.pages);
	op_ctx->rsvd_page_tables.count = ret;
	if (ret != pt_count) {
		ret = -ENOMEM;
		goto err_cleanup;
	}

	userptr_vma = kzalloc(sizeof(*userptr_vma), GFP_KERNEL);
	if (!userptr_vma) {
		ret = -ENOMEM;
		goto err_cleanup;
	}

	userptr_vma->base.base.gem.offset = userptr_va;
	userptr_vma->base.base.va.range = size;
	userptr_vma->base.flags = flags;

	ret = mmu_interval_notifier_insert(&userptr_vma->notifier,
					   current->mm,
					   userptr_va, size,
					   &userptr_vma_notifier_ops);
	if (ret) {
		kfree(userptr_vma);
		goto err_cleanup;
	}

	userptr_vma->notifier_seq = LONG_MAX;

	op_ctx->preallocated_vmas[0] = &userptr_vma->base;
	op_ctx->map.bo_offset = userptr_va;

	return 0;

err_cleanup:
	panthor_vm_cleanup_op_ctx(op_ctx, vm);
	return ret;
}


static int panthor_vm_prepare_unmap_op_ctx(struct panthor_vm_op_ctx *op_ctx,
					   struct panthor_vm *vm,
					   u64 va, u64 size)
{
	u32 pt_count = 0;
	int ret;

	memset(op_ctx, 0, sizeof(*op_ctx));
	INIT_LIST_HEAD(&op_ctx->returned_vmas);
	op_ctx->va.range = size;
	op_ctx->va.addr = va;
	op_ctx->flags = DRM_PANTHOR_VM_BIND_OP_TYPE_UNMAP;

	/* Pre-allocate L3 page tables to account for the split-2M-block
	 * situation on unmap.
	 */
	if (va != ALIGN(va, SZ_2M))
		pt_count++;

	if (va + size != ALIGN(va + size, SZ_2M) &&
		ALIGN(va + size, SZ_2M) != ALIGN(va, SZ_2M))
		pt_count++;

	ret = panthor_vm_op_ctx_prealloc_vmas(op_ctx);
	if (ret)
		goto err_cleanup;

	if (pt_count) {
		op_ctx->rsvd_page_tables.pages = kcalloc(pt_count,
							 sizeof(*op_ctx->rsvd_page_tables.pages),
							 GFP_KERNEL);
		if (!op_ctx->rsvd_page_tables.pages) {
			ret = -ENOMEM;
			goto err_cleanup;
		}

		ret = kmem_cache_alloc_bulk(pt_cache, GFP_KERNEL, pt_count,
						op_ctx->rsvd_page_tables.pages);
		if (ret != pt_count) {
			ret = -ENOMEM;
			goto err_cleanup;
		}
		op_ctx->rsvd_page_tables.count = pt_count;
	}

	return 0;

err_cleanup:
	panthor_vm_cleanup_op_ctx(op_ctx, vm);
	return ret;
}

static void panthor_vm_prepare_sync_only_op_ctx(struct panthor_vm_op_ctx *op_ctx,
						struct panthor_vm *vm)
{
	memset(op_ctx, 0, sizeof(*op_ctx));
	INIT_LIST_HEAD(&op_ctx->returned_vmas);
	op_ctx->flags = DRM_PANTHOR_VM_BIND_OP_TYPE_SYNC_ONLY;
}

/**
 * panthor_vm_get_bo_for_va() - Get the GEM object mapped at a virtual address
 * @vm: VM to look into.
 * @va: Virtual address to search for.
 * @bo_offset: Offset of the GEM object mapped at this virtual address.
 * Only valid on success.
 *
 * The object returned by this function might no longer be mapped when the
 * function returns. It's the caller responsibility to ensure there's no
 * concurrent map/unmap operations making the returned value invalid, or
 * make sure it doesn't matter if the object is no longer mapped.
 *
 * Return: A valid pointer on success, an ERR_PTR() otherwise.
 */
struct panthor_gem_object *
panthor_vm_get_bo_for_va(struct panthor_vm *vm, u64 va, u64 *bo_offset)
{
	struct panthor_gem_object *bo = ERR_PTR(-ENOENT);
	struct drm_gpuva *gpuva;
	struct panthor_vma *vma;

	/* Take the VM lock to prevent concurrent map/unmap operations. */
	mutex_lock(&vm->op_lock);
	gpuva = drm_gpuva_find_first(&vm->base, va, 1);
	vma = gpuva ? container_of(gpuva, struct panthor_vma, base) : NULL;
	if (vma && vma->base.gem.obj) {
		drm_gem_object_get(vma->base.gem.obj);
		bo = to_panthor_bo(vma->base.gem.obj);
		*bo_offset = vma->base.gem.offset + (va - vma->base.va.addr);
	}
	mutex_unlock(&vm->op_lock);

	return bo;
}

#define PANTHOR_VM_MIN_KERNEL_VA_SIZE	SZ_256M

static u64
panthor_vm_create_get_user_va_range(const struct drm_panthor_vm_create *args,
					u64 full_va_range)
{
	u64 user_va_range;

	/* Make sure we have a minimum amount of VA space for kernel objects. */
	if (full_va_range < PANTHOR_VM_MIN_KERNEL_VA_SIZE)
		return 0;

	if (args->user_va_range) {
		/* Use the user provided value if != 0. */
		user_va_range = args->user_va_range;
	} else if (TASK_SIZE_OF(current) < full_va_range) {
		/* If the task VM size is smaller than the GPU VA range, pick this
		 * as our default user VA range, so userspace can CPU/GPU map buffers
		 * at the same address.
		 */
		user_va_range = TASK_SIZE_OF(current);
	} else {
		/* If the GPU VA range is smaller than the task VM size, we
		 * just have to live with the fact we won't be able to map
		 * all buffers at the same GPU/CPU address.
		 *
		 * If the GPU VA range is bigger than 4G (more than 32-bit of
		 * VA), we split the range in two, and assign half of it to
		 * the user and the other half to the kernel, if it's not, we
		 * keep the kernel VA space as small as possible.
		 */
		user_va_range = full_va_range > SZ_4G ?
				full_va_range / 2 :
				full_va_range - PANTHOR_VM_MIN_KERNEL_VA_SIZE;
	}

	if (full_va_range - PANTHOR_VM_MIN_KERNEL_VA_SIZE < user_va_range)
		user_va_range = full_va_range - PANTHOR_VM_MIN_KERNEL_VA_SIZE;

	return user_va_range;
}

#define PANTHOR_VM_CREATE_FLAGS		0

static int
panthor_vm_create_check_args(const struct panthor_device *ptdev,
				 const struct drm_panthor_vm_create *args,
				 u64 *kernel_va_start, u64 *kernel_va_range)
{
	u64 full_va_range = 1ull << ptdev->props->mmu_va_bits;
	u64 user_va_range;

	if (args->flags & ~PANTHOR_VM_CREATE_FLAGS)
		return -EINVAL;

	user_va_range = panthor_vm_create_get_user_va_range(args, full_va_range);
	if (!user_va_range || (args->user_va_range && args->user_va_range > user_va_range))
		return -EINVAL;

	/* Pick a kernel VA range that's a power of two, to have a clear split. */
	*kernel_va_range = rounddown_pow_of_two(full_va_range - user_va_range);
	*kernel_va_start = full_va_range - *kernel_va_range;
	return 0;
}

/*
 * Only 32 VMs per open file. If that becomes a limiting factor, we can
 * increase this number.
 */
#define PANTHOR_MAX_VMS_PER_FILE	32

/*
 * Mark added on an entry of VM pool Xarray to identify if the VM has been
 * fully initialized and can be accessed elsewhere in the driver code.
 */
#define VM_REGISTERED XA_MARK_1

static int
panthor_vm_alloc_sync_mem(struct panthor_vm *vm)
{
	if (!panthor_hw_has_feature(vm->ptdev, PANTHOR_HW_FEATURE_FW_SCHED))
		return 0;

	vm->dummy_sync_kbo = panthor_kernel_bo_create(vm->ptdev, panthor_fw_vm(vm->ptdev),
							  PAGE_SIZE,
							  DRM_PANTHOR_BO_NO_MMAP,
							  DRM_PANTHOR_KBO_SKIP_GPU_MAP,
							  0,
							  0, "dummy_sync");
	if (IS_ERR(vm->dummy_sync_kbo))
		return PTR_ERR(vm->dummy_sync_kbo);

	vm->ctx_input_kbo = panthor_fw_alloc_ctx_input_mem(vm->ptdev);
	if (IS_ERR(vm->ctx_input_kbo)) {
		panthor_kernel_bo_destroy(vm->dummy_sync_kbo);
		return PTR_ERR(vm->ctx_input_kbo);
	}

	vm->ctx_priv_kbo = panthor_fw_alloc_ctx_priv_mem(vm->ptdev);
	if (IS_ERR(vm->ctx_priv_kbo)) {
		panthor_kernel_bo_destroy(vm->ctx_input_kbo);
		panthor_kernel_bo_destroy(vm->dummy_sync_kbo);
		return PTR_ERR(vm->ctx_priv_kbo);
	}

	return 0;
}

static void panthor_vm_free_sync_mem(struct panthor_vm *vm)
{
	if (!panthor_hw_has_feature(vm->ptdev, PANTHOR_HW_FEATURE_FW_SCHED))
		return;

	panthor_kernel_bo_destroy(vm->ctx_priv_kbo);
	panthor_kernel_bo_destroy(vm->ctx_input_kbo);
	panthor_kernel_bo_destroy(vm->dummy_sync_kbo);
}

/**
 * panthor_vm_pool_create_vm() - Create a VM
 * @pfile: Pointer to Panthor device file instance for which VM is being created.
 * @args:  Arguments passed for VM_CREATE ioctl.
 *
 * Return: a positive VM ID on success, a negative error code otherwise.
 */
int panthor_vm_pool_create_vm(struct panthor_file *pfile,
				  struct drm_panthor_vm_create *args)
{
	struct panthor_device *ptdev = pfile->ptdev;
	struct panthor_vm_pool *pool = pfile->vms;
	u64 kernel_va_start, kernel_va_range;
	struct panthor_vm *vm;
	int ret;
	u32 id;

	guard(mutex)(&pfile->vm_create_lock);

	ret = panthor_vm_create_check_args(ptdev, args, &kernel_va_start, &kernel_va_range);
	if (ret)
		return ret;

	/* Make sure all VMs per file have the same split for GPU VA space */
	if (pfile->user_va_range && (pfile->user_va_range != kernel_va_start))
		return -EINVAL;

	vm = panthor_vm_create(ptdev, false, kernel_va_start, kernel_va_range,
				   kernel_va_start, kernel_va_range);
	if (IS_ERR(vm))
		return PTR_ERR(vm);

	/* Dummy page for sparse mappings */
	vm->dummy_page = panthor_kernel_bo_create(ptdev, vm, PAGE_SIZE,
						  DRM_PANTHOR_BO_NO_MMAP,
						  DRM_PANTHOR_KBO_SKIP_GPU_MAP,
						  0, 0, "sparse_dummy");
	if (IS_ERR(vm->dummy_page)) {
		panthor_vm_put(vm);
		return PTR_ERR(vm->dummy_page);
	}

	ret = panthor_vm_alloc_sync_mem(vm);
	if (ret) {
		panthor_kernel_bo_destroy(vm->dummy_page);
		panthor_vm_put(vm);
		return ret;
	}


	ret = xa_alloc(&pool->xa, &id, vm,
			   XA_LIMIT(1, PANTHOR_MAX_VMS_PER_FILE), GFP_KERNEL);

	if (ret) {
		panthor_kernel_bo_destroy(vm->dummy_page);
		panthor_vm_put(vm);
		return ret;
	}

	vm->vm_id = id;
	vm->client_id = panthor_file_get_id(pfile);
	args->user_va_range = kernel_va_start;
	pfile->user_va_range = kernel_va_start;

	trace_panthor_vm_create(ptdev, vm);

	xa_set_mark(&pool->xa, id, VM_REGISTERED);
#if IS_ENABLED(CONFIG_MALI_MTK_PKMD_MMU_PAGE_FAULT_LOG)
	if (current && current->group_leader)
		memcpy(vm->group_leader_comm, current->group_leader->comm, sizeof(current->group_leader->comm));
	if (current && current->tgid)
		vm->group_tgid = current->tgid;
#endif /* CONFIG_MALI_MTK_PKMD_MMU_PAGE_FAULT_LOG */


	return id;
}

static void panthor_vm_destroy(struct panthor_vm *vm)
{
	struct panthor_heap_pool *heap_pool;

	if (!vm)
		return;

	scoped_guard(mutex, &vm->op_lock)
		vm->destroyed = true;


	/* Tell scheduler to stop all GPU work related to this VM */
	if (refcount_read(&vm->as.active_cnt) > 0)
		panthor_sched_prepare_for_vm_destruction(vm->ptdev, &vm->groups_list);

	mutex_lock(&vm->heaps.lock);
	heap_pool = vm->heaps.pool;
	vm->heaps.pool = NULL;
	mutex_unlock(&vm->heaps.lock);
	panthor_heap_pool_destroy(heap_pool);

	panthor_kernel_bo_destroy(xchg(&vm->dummy_page, NULL));

	drm_WARN_ON(&vm->ptdev->base,
			panthor_vm_unmap_range(vm, vm->base.mm_start, vm->base.mm_range));
	panthor_vm_put(vm);
}

/**
 * panthor_vm_pool_destroy_vm() - Destroy a VM.
 * @pool: VM pool.
 * @handle: VM handle.
 *
 * This function doesn't free the VM object or its resources, it just kills
 * all mappings, and makes sure nothing can be mapped after that point.
 *
 * If there was any active jobs at the time this function is called, these
 * jobs should experience page faults and be killed as a result.
 *
 * The VM resources are freed when the last reference on the VM object is
 * dropped.
 *
 * Return: 0 on success, error on failure.
 */
int panthor_vm_pool_destroy_vm(struct panthor_vm_pool *pool, u32 handle)
{
	struct panthor_vm *vm;

	if (!xa_get_mark(&pool->xa, handle, VM_REGISTERED))
		return -EINVAL;

	vm = xa_erase(&pool->xa, handle);

	panthor_vm_destroy(vm);

	return vm ? 0 : -EINVAL;
}

/**
 * panthor_vm_pool_get_vm() - Retrieve VM object bound to a VM handle
 * @pool: VM pool to check.
 * @handle: Handle of the VM to retrieve.
 *
 * Return: A valid pointer if the VM exists, NULL otherwise.
 */
struct panthor_vm *
panthor_vm_pool_get_vm(struct panthor_vm_pool *pool, unsigned long handle)
{
	struct panthor_vm *vm;

	xa_lock(&pool->xa);
	vm = panthor_vm_get(xa_find(&pool->xa, &handle, handle, VM_REGISTERED));
	xa_unlock(&pool->xa);

	return vm;
}

/**
 * panthor_vm_pool_destroy() - Destroy a VM pool.
 * @pfile: File.
 *
 * Destroy all VMs in the pool, and release the pool resources.
 *
 * Note that VMs can outlive the pool they were created from if other
 * objects hold a reference to there VMs.
 */
void panthor_vm_pool_destroy(struct panthor_file *pfile)
{
	struct panthor_vm *vm;
	unsigned long i;

	if (!pfile->vms)
		return;

	xa_for_each(&pfile->vms->xa, i, vm)
		panthor_vm_destroy(vm);

	xa_destroy(&pfile->vms->xa);
	kfree(pfile->vms);
}

/**
 * panthor_vm_pool_create() - Create a VM pool
 * @pfile: File.
 *
 * Return: 0 on success, a negative error code otherwise.
 */
int panthor_vm_pool_create(struct panthor_file *pfile)
{
	pfile->vms = kzalloc(sizeof(*pfile->vms), GFP_KERNEL);
	if (!pfile->vms)
		return -ENOMEM;

	xa_init_flags(&pfile->vms->xa, XA_FLAGS_ALLOC1);
	return 0;
}

/* dummy TLB ops, the real TLB flush happens in panthor_vm_flush_range() */
static void mmu_tlb_flush_all(void *cookie)
{
}

static void mmu_tlb_flush_walk(unsigned long iova, size_t size, size_t granule, void *cookie)
{
}

static const struct iommu_flush_ops mmu_tlb_ops = {
	.tlb_flush_all = mmu_tlb_flush_all,
	.tlb_flush_walk = mmu_tlb_flush_walk,
};

int panthor_vm_unmap_pages_direct(struct panthor_vm *vm, u64 iova, u64 size)
{
	int ret;

	guard(mutex)(&vm->op_lock);

	panthor_vm_lock_region(vm, iova, size);

	ret = panthor_vm_unmap_pages(vm, iova, size, 0);

	panthor_vm_unlock_region(vm);

	return ret;
}

struct alloc_on_fault_map_data {
	struct panthor_vma *vma;
	struct panthor_gem_object *bo;
	u64 chunk_va;
	u64 bo_offset;
	u32 chunk_size;
};

static int panthor_vm_map_chunk_on_demand_init(struct panthor_vm *vm, u64 fault_va,
						   struct alloc_on_fault_map_data *m)
{
	struct drm_gpuva *gpuva;
	u64 vma_offset;

	if (!vm)
		return -EINVAL;

	lockdep_assert_held(&vm->op_lock);

	gpuva = drm_gpuva_find_first(&vm->base, fault_va, 1);
	if (!gpuva)
		return -EINVAL;

	/* Ensure the whole struct is zeroed, in case its size is greater than
	 * the fields we explicitly assign due to alignment requirements.
	 */
	memset(m, 0, sizeof(*m));

	m->vma = container_of(gpuva, struct panthor_vma, base);
	if (!m->vma->base.gem.obj)
		return -EINVAL;

	m->bo = to_panthor_bo(m->vma->base.gem.obj);

	m->chunk_va = fault_va & ~((u64)m->bo->alloc_on_fault.granularity - 1);
	/* Offset between the start of the virtual memory region and the start of the chunk */
	vma_offset = m->chunk_va - m->vma->base.va.addr;
	/* Offset within the buffer object */
	m->bo_offset = m->vma->base.gem.offset + vma_offset;
	/* The last chunk may be smaller if the BO size is not aligned to granularity */
	m->chunk_size = min(m->bo->alloc_on_fault.granularity, m->bo->base.size - m->bo_offset);

	return 0;
}

static struct sg_table *panthor_vm_alloc_chunk(struct panthor_vm *vm,
						   const struct alloc_on_fault_map_data m)
{
	const gfp_t other_gfp = __GFP_NORETRY | __GFP_NOWARN;
	struct sg_table *sgt;
	struct page **pages;
	u32 granularity = m.bo->alloc_on_fault.granularity;
	const u32 npages = m.chunk_size >> PAGE_SHIFT;
	pgoff_t first_page = m.bo_offset >> PAGE_SHIFT;
	size_t allocated_pages = 0;
	struct panthor_device *ptdev = container_of(m.bo->base.dev, struct panthor_device, base);

	if (!m.bo->alloc_on_fault.sgts || !m.bo->backing.pages || !m.bo->base.filp->f_mapping)
		return NULL;

	sgt = m.bo->alloc_on_fault.sgts + (first_page / (granularity >> PAGE_SHIFT));
	pages = m.bo->backing.pages;

	if (dma_resv_lock_interruptible(m.bo->base.resv, NULL))
		goto err_resv_lock;

	for (u32 i = first_page; i < first_page + npages; ++i) {
		struct page *p;

		drm_WARN_ON(&ptdev->base, i >= (m.bo->base.size >> PAGE_SHIFT));

		if (pages[i])
			continue;

		p = shmem_read_mapping_page(m.bo->base.filp->f_mapping, i);

		if (IS_ERR(p)) {
			panthor_gem_backing_pages_allocated(m.bo, allocated_pages);
			goto err_page_alloc;
		}

		pages[i] = p;
		allocated_pages++;
	}

	panthor_gem_backing_pages_allocated(m.bo, allocated_pages);

	/* Check that another interrupt didn't happen while we dropped op_lock
	 * and allocate an SGT for this chunk already.
	 */
	if (!sgt->sgl) {
		if (sg_alloc_table_from_pages(sgt, pages + first_page, npages,
						  0, m.chunk_size, other_gfp))
			goto err_page_alloc;

		if (dma_map_sgtable(vm->ptdev->base.dev, sgt, DMA_BIDIRECTIONAL, 0))
			goto err_term_sgt;
	}

	dma_resv_unlock(m.bo->base.resv);

	return sgt;

err_term_sgt:
	sg_free_table(sgt);
err_page_alloc:
	/* We don't need to worry about freeing the pages we allocated - they
	 * are still linked to shmem's `pages` array so will be freed when the
	 * BO is released.
	 */
	dma_resv_unlock(m.bo->base.resv);
err_resv_lock:
	return NULL;
}

/**
 * panthor_vm_map_chunk_on_demand_locked() - Map a chunk on page fault
 * @vm: virtual memory space.
 * @fault_va: faulting GPU virtual address (potentially unaligned).
 *
 * Map one "chunk" (1 granularity's worth) of pages into a alloc-on-fault BO.
 *
 * Return: 0 on success, an error code otherwise.
 */
static int panthor_vm_map_chunk_on_demand_locked(struct panthor_vm *vm, u64 fault_va)
{
	struct alloc_on_fault_map_data m;
	struct alloc_on_fault_map_data m_relock;
	u32 granularity;
	struct sg_table *sgt;
	int ret = 0;

	lockdep_assert_held(&vm->op_lock);

	if (panthor_vm_map_chunk_on_demand_init(vm, fault_va, &m))
		return -EINVAL;

	granularity = m.bo->alloc_on_fault.granularity;

	if (!IS_ALIGNED(m.bo_offset, granularity))
		return -EINVAL;

	if (m.bo_offset + granularity < m.bo_offset ||
		m.bo_offset + m.chunk_size > m.vma->base.va.range)
		return -EINVAL;

	/* Ensure the BO doesn't disappear while we're trying to allocate it */
	drm_gem_object_get(&m.bo->base);

	drm_dbg(&vm->ptdev->base,
		"Allocating chunk on GPU fault: chunk VA = 0x%llX, BO offset = 0x%llX, npages = 0x%X, size = 0x%zX",
		m.chunk_va, m.bo_offset, m.chunk_size >> PAGE_SHIFT, m.bo->base.size);


	/* Drop vm->op_lock while we allocate in case the allocation invokes
	 * the shrinker (which would in turn try and take op_lock again).
	 */
	mutex_unlock(&vm->op_lock);
	sgt = panthor_vm_alloc_chunk(vm, m);
	mutex_lock(&vm->op_lock);

	if (!sgt)
		goto err_put_obj;

	/* Check that the VA wasn't remapped to a different BO (or
	 * unmapped) while we were allocating.
	 */
	if (panthor_vm_map_chunk_on_demand_init(vm, fault_va, &m_relock))
		goto err_term_sgt;

	if (memcmp(&m_relock, &m, sizeof(m_relock)))
		goto err_term_sgt;

	panthor_vm_lock_region(vm, m.chunk_va, m.chunk_size);

	if (!vm->pgtbl_ops->iova_to_phys(vm->pgtbl_ops, m.chunk_va)) {
		ret = panthor_vm_map_pages(vm, m.chunk_va, flags_to_prot(m.vma->flags),
					   m.bo->policy_bits, sgt, 0, m.chunk_size);
		if (ret) {
			panthor_vm_unlock_region(vm);
			goto err_term_sgt;
		}
	}

	u32 as_fault_mask = panthor_mmu_as_fault_mask(vm->ptdev, vm->as.jasid);

	/* Clearing the MMU interrupt needs to be done after updating the page
	 * tables but before issuing a FLUSH command. The FLUSH cmd has a side
	 * effect that it restarts stalled memory transactions which may cause
	 * another fault to occur. If we cleared the interrupt later, we might
	 * accidentally clear the new interrupts, meaning other faults don't
	 * handled.
	 */
	gpu_write(vm->ptdev, MMU_IRQ_REG(vm->ptdev, MMU_INT_CLEAR), as_fault_mask);

	panthor_vm_unlock_region(vm);

	drm_gem_object_put(&m.bo->base);

	return 0;

err_term_sgt:
	dma_unmap_sgtable(vm->ptdev->base.dev, sgt, DMA_BIDIRECTIONAL, 0);
	sg_free_table(sgt);

err_put_obj:
	drm_gem_object_put(&m.bo->base);

	return ret ? ret : -ENOMEM;
}

static int panthor_vm_handle_fault(struct panthor_device *ptdev, u32 as)
{
	struct panthor_vm *vm;
	struct panthor_gem_object *bo = NULL;
	struct drm_gpuva *gpuva;
	struct panthor_vma *vma;
	int ret = 0;
	u64 addr;

	scoped_guard(mutex, &ptdev->mmu->as.slots_lock) {
		addr = gpu_read64(ptdev, MMU_AS_REG(ptdev, as, AS_FAULTADDRESS));

		if (ptdev->mmu->vm.reset_in_progress) {
			drm_WARN_ON(&ptdev->base, ptdev->mmu->vm.reset_in_progress);
			return -EFAULT;
		}

		vm = panthor_vm_get(ptdev->mmu->as.slots[as].vm);
		if (!vm)
			return -EFAULT;
	}

	mutex_lock(&vm->userptr_rebind_lock);
	mutex_lock(&vm->op_lock);

	gpuva = drm_gpuva_find_first(&vm->base, addr, 1);
	vma = gpuva ? container_of(gpuva, struct panthor_vma, base) : NULL;

	if (vma && vma->base.gem.obj)
		bo = to_panthor_bo(vma->base.gem.obj);

	if (vma && panthor_vma_is_userptr(vma)) {
		ret = panthor_vm_rebind_userptr_pages(vm, vma);
		mutex_unlock(&vm->userptr_rebind_lock);
	} else if (bo && (bo->flags & DRM_PANTHOR_BO_ALLOC_ON_FAULT)) {
		mutex_unlock(&vm->userptr_rebind_lock);
		ret = panthor_vm_map_chunk_on_demand_locked(vm, addr);
	} else {
		mutex_unlock(&vm->userptr_rebind_lock);
		ret = -EFAULT;
	}

	if (ret)
		goto out;

	scoped_guard(mutex, &ptdev->mmu->as.slots_lock) {
		u32 as_fault_mask = panthor_mmu_as_fault_mask(ptdev, as);

		if (ptdev->page_fault_count.cpu_va)
			*ptdev->page_fault_count.cpu_va = ++ptdev->page_fault_count.count;

		/* Re-enable the interrupt, because this fault was recoverable */
		ptdev->mmu->as.faulty_mask &= ~as_fault_mask;
	}

out:
	mutex_unlock(&vm->op_lock);
	panthor_vm_put(vm);

	return ret;
}

static void panthor_vm_report_group_mmu_fault(struct panthor_device *ptdev, struct panthor_vm *vm,
						  struct panthor_vm_fault *fault)
{
	panthor_sched_report_mmu_fault_for_vm_groups(ptdev, &vm->groups_list, fault);
}

static void panthor_mmu_handle_fault(struct panthor_device *ptdev, u32 as, u64 address,
					 u32 status, bool valid_address)
{
	u32 as_fault_mask = panthor_mmu_as_fault_mask(ptdev, as);

	lockdep_assert_held(&ptdev->mmu->as.slots_lock);

	if (ptdev->page_fault_count.cpu_va)
		*ptdev->page_fault_count.cpu_va = ++ptdev->page_fault_count.count;

	if (ptdev->mmu->as.slots[as].vm) {
		struct panthor_vm *vm = ptdev->mmu->as.slots[as].vm;
		struct panthor_vm_fault fault = {
			.address = address,
			.status = status,
			.valid_address = valid_address,
		};

		vm->unhandled_fault = true;

		panthor_vm_get(vm);
		mutex_unlock(&ptdev->mmu->as.slots_lock);
		panthor_vm_report_group_mmu_fault(ptdev, vm, &fault);
		panthor_vm_put(vm);
		mutex_lock(&ptdev->mmu->as.slots_lock);
	}

	ptdev->mmu->as.faulty_mask |= as_fault_mask;

	/* Disable the MMU to kill jobs on this AS. */
	panthor_mmu_as_disable(ptdev, as);

	gpu_write(ptdev, MMU_IRQ_REG(ptdev, MMU_INT_CLEAR), as_fault_mask);
}

#if IS_ENABLED(CONFIG_MALI_MTK_PKMD_MMU_PAGE_FAULT_LOG)
static void dump_mmu_records(struct panthor_device *ptdev, u64 fault_addr, struct panthor_vm *vm) {
	size_t idx;
	size_t tail;

	mutex_lock(&ptdev->mmu_debug_info_lock);

	tail = ptdev->mmu_debug_info_head < MMU_DEBUG_INFO_BUFFER_SIZE ? ptdev->mmu_debug_info_head : MMU_DEBUG_INFO_BUFFER_SIZE;

#if 0 // disable to avoid issues of "kernel log too much"
	drm_err(&ptdev->base, "[MMU] Dumping mmu debug info : %zu records\n", tail);

	/* Each line include 5 records. */
	for (idx = 0; (idx + 5) <= tail; idx += 5) {
		drm_err(&ptdev->base,
			"[MMU] "
			"%llu,%llx,%llx,%llx,%d,%d,%d,%d,%d "
			"%llu,%llx,%llx,%llx,%d,%d,%d,%d,%d "
			"%llu,%llx,%llx,%llx,%d,%d,%d,%d,%d "
			"%llu,%llx,%llx,%llx,%d,%d,%d,%d,%d "
			"%llu,%llx,%llx,%llx,%d,%d,%d,%d,%d \n",
			ptdev->mmu_dbg[idx].time, ptdev->mmu_dbg[idx].size, ptdev->mmu_dbg[idx].iova, ptdev->mmu_dbg[idx].client_id, ptdev->mmu_dbg[idx].vm_id, ptdev->mmu_dbg[idx].tgid, ptdev->mmu_dbg[idx].as_id, ptdev->mmu_dbg[idx].for_mcu, ptdev->mmu_dbg[idx].mmu_op_type,
			ptdev->mmu_dbg[idx+1].time, ptdev->mmu_dbg[idx+1].size, ptdev->mmu_dbg[idx+1].iova, ptdev->mmu_dbg[idx+1].client_id, ptdev->mmu_dbg[idx+1].vm_id, ptdev->mmu_dbg[idx+1].tgid, ptdev->mmu_dbg[idx+1].as_id, ptdev->mmu_dbg[idx+1].for_mcu, ptdev->mmu_dbg[idx+1].mmu_op_type,
			ptdev->mmu_dbg[idx+2].time, ptdev->mmu_dbg[idx+2].size, ptdev->mmu_dbg[idx+2].iova, ptdev->mmu_dbg[idx+2].client_id, ptdev->mmu_dbg[idx+2].vm_id, ptdev->mmu_dbg[idx+2].tgid, ptdev->mmu_dbg[idx+2].as_id, ptdev->mmu_dbg[idx+2].for_mcu, ptdev->mmu_dbg[idx+2].mmu_op_type,
			ptdev->mmu_dbg[idx+3].time, ptdev->mmu_dbg[idx+3].size, ptdev->mmu_dbg[idx+3].iova, ptdev->mmu_dbg[idx+3].client_id, ptdev->mmu_dbg[idx+3].vm_id, ptdev->mmu_dbg[idx+3].tgid, ptdev->mmu_dbg[idx+3].as_id, ptdev->mmu_dbg[idx+3].for_mcu, ptdev->mmu_dbg[idx+3].mmu_op_type,
			ptdev->mmu_dbg[idx+4].time, ptdev->mmu_dbg[idx+4].size, ptdev->mmu_dbg[idx+4].iova, ptdev->mmu_dbg[idx+4].client_id, ptdev->mmu_dbg[idx+4].vm_id, ptdev->mmu_dbg[idx+4].tgid, ptdev->mmu_dbg[idx+4].as_id, ptdev->mmu_dbg[idx+4].for_mcu, ptdev->mmu_dbg[idx+4].mmu_op_type);
		}

	/* Dump the rest of the records. */
	for (; idx < tail; idx++) {
		drm_err(&ptdev->base,
			"[MMU] %llu,%llx,%llx,%llx,%d,%d,%d,%d,%d \n",
			ptdev->mmu_dbg[idx].time, ptdev->mmu_dbg[idx].size, ptdev->mmu_dbg[idx].iova, ptdev->mmu_dbg[idx].client_id,
			ptdev->mmu_dbg[idx].vm_id, ptdev->mmu_dbg[idx].tgid, ptdev->mmu_dbg[idx].as_id, ptdev->mmu_dbg[idx].for_mcu,
			ptdev->mmu_dbg[idx].mmu_op_type);
	}
#endif

#define DBG_NEAR_REGION_THRESHOLD 0x8000 // bytes
	for (idx = 0; idx < tail; idx++) {
		u64 start_addr = max(0, ptdev->mmu_dbg[idx].iova - DBG_NEAR_REGION_THRESHOLD);
		u64 end_addr = ptdev->mmu_dbg[idx].iova + ptdev->mmu_dbg[idx].size + DBG_NEAR_REGION_THRESHOLD;
		if(fault_addr >= start_addr && fault_addr < end_addr && ptdev->mmu_dbg[idx].tgid == vm->group_tgid) {
			drm_err(&ptdev->base,
				"[MMU][mmu_dump][close_region][debug_v1] time(microsec) %llu, size 0x%llx, gpu_va 0x%llx, "
				"client_id 0x%llx, vm_id %x, tgid %d, as_id %d, for_mcu %x, op(0: map, 1: unmap) %d\n",
				ptdev->mmu_dbg[idx].time, ptdev->mmu_dbg[idx].size, ptdev->mmu_dbg[idx].iova,
				ptdev->mmu_dbg[idx].client_id, ptdev->mmu_dbg[idx].vm_id, ptdev->mmu_dbg[idx].tgid, ptdev->mmu_dbg[idx].as_id,
				ptdev->mmu_dbg[idx].for_mcu, ptdev->mmu_dbg[idx].mmu_op_type);
		}
		if(fault_addr >= start_addr && fault_addr < end_addr) {
			drm_err(&ptdev->base,
				"[MMU][mmu_dump][close_region][debug_v2] time(microsec) %llu, size 0x%llx, gpu_va 0x%llx, "
				"client_id 0x%llx, vm_id %x, tgid %d, as_id %d, for_mcu %x, op(0: map, 1: unmap) %d\n",
				ptdev->mmu_dbg[idx].time, ptdev->mmu_dbg[idx].size, ptdev->mmu_dbg[idx].iova,
				ptdev->mmu_dbg[idx].client_id, ptdev->mmu_dbg[idx].vm_id, ptdev->mmu_dbg[idx].tgid, ptdev->mmu_dbg[idx].as_id,
				ptdev->mmu_dbg[idx].for_mcu, ptdev->mmu_dbg[idx].mmu_op_type);
		}
	}

	mutex_unlock(&ptdev->mmu_debug_info_lock);
}
#endif /* CONFIG_MALI_MTK_PKMD_MMU_PAGE_FAULT_LOG */

static void panthor_mmu_irq_handle_unhandled_fault(struct panthor_device *ptdev, u32 as)
{
	guard(mutex)(&ptdev->mmu->as.slots_lock);

	const u32 fault_status = gpu_read(ptdev, MMU_AS_REG(ptdev, as, AS_FAULTSTATUS));
	const u64 addr = gpu_read64(ptdev, MMU_AS_REG(ptdev, as, AS_FAULTADDRESS));
	const u32 exception_type = fault_status & 0xFF;
	const u32 access_type = fault_status & AS_FAULTSTATUS_ACCESS_TYPE_MASK;
	const u32 source_id = (fault_status >> 16);
#if IS_ENABLED(CONFIG_MALI_MTK_PKMD_MMU_PAGE_FAULT_LOG)
	struct panthor_vm *vm;
#endif /* CONFIG_MALI_MTK_PKMD_MMU_PAGE_FAULT_LOG */

#if IS_ENABLED(CONFIG_MALI_MTK_UPF_DFD_DUMP)
		if (mtk_common_debug_upf_dfd_dump_enable()) {
			if (exception_type == DRM_PANTHOR_EXCEPTION_PERMISSION_FAULT_0 ||
				exception_type == DRM_PANTHOR_EXCEPTION_PERMISSION_FAULT_1 ||
				exception_type == DRM_PANTHOR_EXCEPTION_PERMISSION_FAULT_2 ||
				exception_type == DRM_PANTHOR_EXCEPTION_PERMISSION_FAULT_3 ||
				exception_type == DRM_PANTHOR_EXCEPTION_TRANSLATION_FAULT_0 ||
				exception_type == DRM_PANTHOR_EXCEPTION_TRANSLATION_FAULT_1 ||
				exception_type == DRM_PANTHOR_EXCEPTION_TRANSLATION_FAULT_2 ||
				exception_type == DRM_PANTHOR_EXCEPTION_TRANSLATION_FAULT_3 ||
				exception_type == DRM_PANTHOR_EXCEPTION_TRANSLATION_FAULT_4 ||
				0) {
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
				mtk_logbuffer_type_print(ptdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION,
					"[UPF_DFD] Unhandled Page fault in AS%d at VA 0x%016llX\n"
					"raw fault status: 0x%X\n"
					"exception type 0x%X: %s\n"
					"access type 0x%X: %s\n"
					"source id 0x%X\n",
					as, addr,
					fault_status,
					exception_type, panthor_exception_name(ptdev, exception_type),
					access_type >> AS_FAULTSTATUS_ACCESS_TYPE_SHIFT,
					panthor_access_type_name(ptdev, access_type),
					source_id);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER*/
				BUG_ON(1);
			}
		}
#endif /* CONFIG_MALI_MTK_UPF_DFD_DUMP */

	/* terminal fault, print info about the fault */
	drm_err(&ptdev->base,
		"Unhandled Page fault in AS%d at VA 0x%016llX\n"
		"raw fault status: 0x%X\n"
		"exception type 0x%X: %s\n"
		"access type 0x%X: %s\n"
		"source id 0x%X\n",
		as, addr,
		fault_status,
		exception_type, panthor_exception_name(ptdev, exception_type),
		access_type >> AS_FAULTSTATUS_ACCESS_TYPE_SHIFT,
		panthor_access_type_name(ptdev, access_type),
		source_id);

#if IS_ENABLED(CONFIG_MALI_MTK_PKMD_MMU_PAGE_FAULT_LOG)
		vm = panthor_vm_get(ptdev->mmu->as.slots[as].vm);
		drm_err(&ptdev->base, "[MMU][kbase_mmu_report_fault_and_kill] \n"
			"iova 0x%llx, page_size 0x%x, \n"
			"client_id %llx, vm_id %x, as_id %d, for_mcu %x\n"
			"tgid %d \n"
			"group_leader : %s\n",
			addr, panthor_vm_page_size(vm),
			panthor_vm_client_id(vm),
			panthor_vm_id(vm),
			vm->as.jasid,
			vm->for_mcu,
			vm->group_tgid,
			vm->group_leader_comm
		);
		dump_mmu_records(ptdev, addr, vm);
		panthor_vm_put(vm);
#endif /* CONFIG_MALI_MTK_PKMD_MMU_PAGE_FAULT_LOG */

	ptdev->hw->ops.fault_source_show(ptdev, source_id, access_type);

	panthor_mmu_handle_fault(ptdev, as, addr, fault_status, true);
}

void panthor_mmu_report_gpu_fault(struct panthor_device *ptdev, u32 fault_status)
{
	guard(mutex)(&ptdev->mmu->as.slots_lock);

	const bool bus_fault = (fault_status & GPU_FAULT_STATUS_EXCEPTION_MASK) ==
		GPU_FAULT_STATUS_EXCEPTION_GPU_BUS_FAULT;
	const bool jasid_valid = (fault_status >> 11) & 0x1;
	u32 jasid_mask = BIT((fault_status >> 12) & 0xf);
	bool affects_mcu;

	/* If there is no AS to attribute the fault to, all of them need to be torn down. */
	if (!jasid_valid)
		jasid_mask = ptdev->gpu_info.as_present;

	affects_mcu = !!(jasid_mask & BIT(MCU_AS));
	/* Remove the MCU_AS from the mask, as otherwise the GPU reset sequence
	 * will run into a timeout (slowing down the recovery) when trying to
	 * suspend the FW.
	 * MCU will anyways get disabled & re-enabled as a part of GPU reset sequence
	 * and cold boot of FW will be done.
	 */
	jasid_mask &= ~BIT(MCU_AS);

	while (jasid_mask) {
		u32 as = ffs(jasid_mask) - 1;

		panthor_mmu_handle_fault(ptdev, as, 0, fault_status, false);

		jasid_mask &= ~panthor_mmu_as_fault_mask(ptdev, as);
	}

	panthor_sched_report_mmu_fault(ptdev);

	if (bus_fault || affects_mcu)
		panthor_device_schedule_reset(ptdev);
}

static void panthor_mmu_irq_handler(struct panthor_device *ptdev, u32 status)
{
	trace_panthor_device_generic_work_guard(ptdev, "irq", "mmu");

	bool has_unhandled_faults = false;

	status = panthor_mmu_fault_mask(ptdev, status);

	int cookie;
#if IS_ENABLED(CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG)
	PANTHOR_TLSTREAM_IRQ(ptdev, MTK_TL_IRQ_MMU);
#endif /* CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG */
	if (!drm_dev_enter(&ptdev->base, &cookie))
		return;

	while (status) {
		u32 as = ffs(status | (status >> 16)) - 1;

		if (panthor_vm_handle_fault(ptdev, as) != 0) {
			panthor_mmu_irq_handle_unhandled_fault(ptdev, as);
			has_unhandled_faults = true;
		}

		status &= ~panthor_mmu_as_fault_mask(ptdev, as);
	}

	if (has_unhandled_faults)
		panthor_sched_report_mmu_fault(ptdev);

	drm_dev_exit(cookie);
}

/**
 * panthor_mmu_suspend() - Suspend the MMU logic
 * @ptdev: Device.
 *
 * All we do here is de-assign the AS slots on all active VMs, so things
 * get flushed to the main memory, and no further access to these VMs are
 * possible.
 *
 * We also suspend the MMU IRQ.
 */
void panthor_mmu_suspend(struct panthor_device *ptdev)
{
	mutex_lock(&ptdev->mmu->as.slots_lock);
	for (u32 i = 0; i < ARRAY_SIZE(ptdev->mmu->as.slots); i++) {
		struct panthor_vm *vm = ptdev->mmu->as.slots[i].vm;

		if (vm) {
			drm_WARN_ON(&ptdev->base, panthor_mmu_as_disable(ptdev, i));
			if (!panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_FW_SCHED))
				panthor_vm_release_as_locked(vm);
		}
	}

	ptdev->mmu->as.slots_disabled = true;
	mutex_unlock(&ptdev->mmu->as.slots_lock);

	panthor_mmu_irq_suspend(&ptdev->mmu->irq);
}

/**
 * panthor_mmu_resume() - Resume the MMU logic
 * @ptdev: Device.
 *
 */
void panthor_mmu_resume(struct panthor_device *ptdev)
{
	mutex_lock(&ptdev->mmu->as.slots_lock);

	ptdev->mmu->as.faulty_mask = 0;

	/*
	 * For Panthor with Legacy FW, don't re-enable previously active VMs.
	 * Other parts of the driver will call panthor_vm_active() on the
	 * VMs they intend to use.
	 */
	if (panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_FW_SCHED)) {
		/*
		 * We re-enable previously active VMs.
		 */
		for (u32 i = 0; i < ARRAY_SIZE(ptdev->mmu->as.slots); i++) {
			struct panthor_vm *vm = ptdev->mmu->as.slots[i].vm;

			if (vm)
				panthor_vm_active_with_jasid_locked(vm, vm->as.jasid, true);
		}
	} else {
		ptdev->mmu->as.alloc_mask = 0;
	}
	ptdev->mmu->as.slots_disabled = false;

	mutex_unlock(&ptdev->mmu->as.slots_lock);
	/*
	 * Resume the IRQ.
	 */
	panthor_mmu_irq_resume(&ptdev->mmu->irq);
}

/**
 * panthor_mmu_pre_reset() - Prepare for a reset
 * @ptdev: Device.
 *
 * Suspend the IRQ, and make sure all VM_BIND queues are stopped, so we
 * don't get asked to do a VM operation while the GPU is down.
 *
 * We don't cleanly shutdown the AS slots here, because the reset might
 * come from an AS_ACTIVE_BIT stuck situation.
 */
void panthor_mmu_pre_reset(struct panthor_device *ptdev)
{
	struct panthor_vm *vm;

	panthor_mmu_irq_suspend(&ptdev->mmu->irq);

	mutex_lock(&ptdev->mmu->vm.lock);
	ptdev->mmu->vm.reset_in_progress = true;
	list_for_each_entry(vm, &ptdev->mmu->vm.list, node)
		panthor_vm_stop(vm);
	mutex_unlock(&ptdev->mmu->vm.lock);
}

/**
 * panthor_mmu_post_reset() - Restore things after a reset
 * @ptdev: Device.
 *
 * Put the MMU logic back in action after a reset. That implies resuming the
 * IRQ and re-enabling the VM_BIND queues.
 */
void panthor_mmu_post_reset(struct panthor_device *ptdev)
{
	struct panthor_vm *vm;

	mutex_lock(&ptdev->mmu->as.slots_lock);

	/* Now that the reset is effective, we can assume that none of the
	 * AS slots are setup, and clear the faulty flags too.
	 */
	if (!panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_FW_SCHED))
		ptdev->mmu->as.alloc_mask = 0;
	ptdev->mmu->as.faulty_mask = 0;

	for (u32 i = 0; i < ARRAY_SIZE(ptdev->mmu->as.slots); i++) {
		struct panthor_vm *vm = ptdev->mmu->as.slots[i].vm;

		if (vm) {
			if (panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_FW_SCHED))
				panthor_vm_active_with_jasid_locked(vm, vm->as.jasid, true);
			else
				panthor_vm_release_as_locked(vm);
		}
	}

	ptdev->mmu->as.slots_disabled = false;
	mutex_unlock(&ptdev->mmu->as.slots_lock);

	panthor_mmu_irq_resume(&ptdev->mmu->irq);

	/* Restart the VM_BIND queues. */
	mutex_lock(&ptdev->mmu->vm.lock);
	list_for_each_entry(vm, &ptdev->mmu->vm.list, node) {
		panthor_vm_start(vm);
	}
	ptdev->mmu->vm.reset_in_progress = false;
	mutex_unlock(&ptdev->mmu->vm.lock);
}

static void panthor_vm_unmap_free_sync_mem(struct panthor_vm *vm)
{
	struct panthor_device *ptdev = vm->ptdev;
	struct panthor_vm *fw_vm = panthor_fw_vm(ptdev);

	if (!panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_FW_SCHED))
		return;

	drm_WARN_ON_ONCE(&ptdev->base, !list_empty(&vm->sync_bos_list));
	for (int i = 0; i < vm->sync_buf_arr_num_elems_in_use; i++) {
		panthor_vm_unmap_range(fw_vm,
					   vm->sync_gpu_va_node[i]->start,
					   vm->sync_gpu_va_node[i]->size);
		panthor_vm_free_va(fw_vm, vm->sync_gpu_va_node[i]);
		kfree(vm->sync_gpu_va_node[i]);
	}

	drm_mm_takedown(&vm->sync_offset_mm);
	panthor_vm_free_sync_mem(vm);
	mutex_destroy(&vm->sync_lock);
}


static void panthor_vm_free(struct drm_gpuvm *gpuvm)
{
	struct panthor_vm *vm = container_of(gpuvm, struct panthor_vm, base);
	struct panthor_device *ptdev = vm->ptdev;
	struct panthor_heap_pool *heap_pool = NULL;

	mutex_lock(&ptdev->reclaim.lock);
	list_del_init(&vm->reclaim.lru_node);
	mutex_unlock(&ptdev->reclaim.lock);

	mutex_lock(&vm->heaps.lock);
	if (drm_WARN_ON(&ptdev->base, vm->heaps.pool))
		heap_pool = vm->heaps.pool;
	mutex_unlock(&vm->heaps.lock);
	panthor_heap_pool_destroy(heap_pool);
	mutex_destroy(&vm->heaps.lock);

	mutex_lock(&ptdev->mmu->vm.lock);
	list_del(&vm->node);
	/* Restore the scheduler state so we can call drm_sched_entity_destroy()
	 * and drm_sched_fini(). If get there, that means we have no job left
	 * and no new jobs can be queued, so we can start the scheduler without
	 * risking interfering with the reset.
	 */
	if (ptdev->mmu->vm.reset_in_progress)
		panthor_vm_start(vm);
	mutex_unlock(&ptdev->mmu->vm.lock);

	drm_sched_entity_destroy(&vm->entity);
	drm_sched_fini(&vm->sched);

	if (vm != panthor_fw_vm(ptdev))
		panthor_vm_unmap_free_sync_mem(vm);


	mutex_lock(&ptdev->mmu->as.slots_lock);
	if (vm->as.jasid >= 0) {
		int cookie;

		if (panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_FW_SCHED))
			drm_WARN_ON_ONCE(&ptdev->base, vm != panthor_fw_vm(ptdev));
		if (drm_dev_enter(&ptdev->base, &cookie)) {
			if (!ptdev->mmu->as.slots_disabled)
				panthor_mmu_as_disable(ptdev, vm->as.jasid);
			drm_dev_exit(cookie);
		}

		panthor_vm_release_as_locked(vm);
	}
	mutex_unlock(&ptdev->mmu->as.slots_lock);

	trace_panthor_vm_destroy(vm->ptdev, vm);

	panthor_free_io_pgtable_ops(vm->pgtbl_ops);

	drm_mm_takedown(&vm->mm);
	kfree_rcu(vm, rcu);
	drm_dev_put(&ptdev->base);
}

/**
 * panthor_vm_put() - Release a reference on a VM
 * @vm: VM to release the reference on. Can be NULL.
 */
void panthor_vm_put(struct panthor_vm *vm)
{
	drm_gpuvm_put(vm ? &vm->base : NULL);
}

/**
 * panthor_vm_get() - Get a VM reference
 * @vm: VM to get the reference on. Can be NULL.
 *
 * Return: @vm value.
 */
struct panthor_vm *panthor_vm_get(struct panthor_vm *vm)
{
	if (vm)
		drm_gpuvm_get(&vm->base);

	return vm;
}

struct panthor_device *panthor_vm_device(struct panthor_vm *vm)
{
	if (!vm)
		return NULL;

	return vm->ptdev;
}

u32 panthor_vm_id(const struct panthor_vm *vm)
{
	if (WARN_ON(!vm))
		return 0;

	return vm->vm_id;
}

u64 panthor_vm_client_id(const struct panthor_vm *vm)
{
	if (WARN_ON_ONCE(!vm))
		return 0;

	return vm->client_id;
}

/**
 * panthor_vm_get_heap_pool() - Get the heap pool attached to a VM
 * @vm: VM to query the heap pool on.
 * @create: True if the heap pool should be created when it doesn't exist.
 *
 * Heap pools are per-VM. This function allows one to retrieve the heap pool
 * attached to a VM.
 *
 * If no heap pool exists yet, and @create is true, we create one.
 *
 * The returned panthor_heap_pool should be released with panthor_heap_pool_put().
 *
 * Return: A valid pointer on success, an ERR_PTR() otherwise.
 */
struct panthor_heap_pool *panthor_vm_get_heap_pool(struct panthor_vm *vm, bool create)
{
	struct panthor_heap_pool *pool;

	mutex_lock(&vm->heaps.lock);
	if (!vm->heaps.pool && create) {
		mutex_unlock(&vm->heaps.lock);
		pool = panthor_heap_pool_create(vm->ptdev, vm);
		mutex_lock(&vm->heaps.lock);
		if (!IS_ERR(pool)) {
			if (vm->heaps.pool || vm->destroyed) {
				panthor_heap_pool_put(pool);
				pool = ERR_PTR(-EINVAL);
			} else
				vm->heaps.pool = panthor_heap_pool_get(pool);
		}
	} else {
		pool = panthor_heap_pool_get(vm->heaps.pool);
		if (!pool)
			pool = ERR_PTR(-ENOENT);
	}
	mutex_unlock(&vm->heaps.lock);

	return pool;
}

/**
 * panthor_vm_heaps_sizes() - Calculate size of all heap chunks across all
 * heaps over all the heap pools in a VM
 * @pfile: File.
 * @stats: Memory stats to be updated.
 *
 * Calculate all heap chunk sizes in all heap pools bound to a VM. If the VM
 * is active, record the size as active as well.
 */
void panthor_vm_heaps_sizes(struct panthor_file *pfile, struct drm_memory_stats *stats)
{
	struct panthor_vm *vm;
	unsigned long i;

	if (!pfile->vms)
		return;

	xa_lock(&pfile->vms->xa);
	xa_for_each(&pfile->vms->xa, i, vm) {
		size_t size = panthor_heap_pool_size(vm->heaps.pool);
		stats->resident += size;
		if (vm->as.id >= 0)
			stats->active += size;
	}
	xa_unlock(&pfile->vms->xa);
}

static u64 get_memattr(struct panthor_device *ptdev)
{
	u64 memattr = 0;
	u8 out_attr_nc = 0; /* Non-cached */
	u8 out_attr_wb = 0; /* Write back cached */
	u8 out_attr_sh = 0; /* Shared */

	/**
	 * Always use SH_MIDGARD_INNER mode.
	 * The shareability of the memory is determined by the shareability
	 * bits in the PTE entry and memory type & coherency mode set in
	 * the MEMATTR register.
	 * With SH_MIDGARD_INNER mode and memory type as cached (Write_Back),
	 * - Using PTE.sh = ARM_LPAE_PTE_SH_IS sets the shareability as
	 *   INTERNAL_SHAREABLE as per the arch spec.
	 * - Using PTE.sh = ARM_LPAE_PTE_SH_OS (if system coherency is enabled)
	 *   sets the shareability as OUTER_SHAREABLE.
	 */
	if (!panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_GPU_DISCOVER)) {
		out_attr_nc = AS_MEMATTR_AARCH64_SH_MIDGARD_INNER;
		out_attr_wb = AS_MEMATTR_AARCH64_SH_MIDGARD_INNER;
		out_attr_sh = AS_MEMATTR_AARCH64_SH_MIDGARD_INNER;
	}

	/**
	 * ARM_LPAE_MAIR_ATTR_IDX_NC (Non-cacheable)
	 * The non-cacheable type is always non-shareable
	 */
	out_attr_nc |= AS_MEMATTR_AARCH64_INNER_ALLOC_EXPL(false, false);
	out_attr_nc |= AS_MEMATTR_AARCH64_INNER_OUTER_NC;
	memattr |= (u64)out_attr_nc << (8 * 0);

	/* ARM_LPAE_MAIR_ATTR_IDX_CACHE */
	out_attr_wb |= AS_MEMATTR_AARCH64_INNER_ALLOC_EXPL(true, true);
	out_attr_wb |= AS_MEMATTR_AARCH64_INNER_OUTER_WB;
	memattr |= (u64)out_attr_wb << (8 * 1);

	/**
	 * ARM_LPAE_MAIR_ATTR_IDX_DEV (Shared)
	 * When coherency is enabled, the SHARED memory type is used, if
	 * coherency is disabled, this memory type is uncached.
	 *
	 * With the SHARED memory type the GPU makes uncached accesses
	 * to memory, but those accesses are coherent with the CPU cache.
	 */
	out_attr_sh |= AS_MEMATTR_AARCH64_INNER_ALLOC_EXPL(false, false);
	out_attr_sh |= ptdev->coherent ? AS_MEMATTR_AARCH64_SHARED :
			AS_MEMATTR_AARCH64_INNER_OUTER_NC;
	memattr |= (u64)out_attr_sh << (8 * 2);

	return memattr;
}

static void panthor_vma_link(struct panthor_vm *vm,
				 struct panthor_vma *vma,
				 struct drm_gpuvm_bo *vm_bo)
{
	struct panthor_gem_object *bo = to_panthor_bo(vma->base.gem.obj);

	mutex_lock(&bo->base.gpuva.lock);
	drm_gpuva_link(&vma->base, vm_bo);
	drm_WARN_ON(&vm->ptdev->base, drm_gpuvm_bo_put(vm_bo));
	mutex_unlock(&bo->base.gpuva.lock);
}

static void panthor_vma_unlink(struct panthor_vm *vm,
				   struct panthor_vma *vma)
{
	struct panthor_gem_object *bo = to_panthor_bo(vma->base.gem.obj);
	struct drm_gpuvm_bo *vm_bo = drm_gpuvm_bo_get(vma->base.vm_bo);

	mutex_lock(&bo->base.gpuva.lock);
	drm_gpuva_unlink(&vma->base);
	mutex_unlock(&bo->base.gpuva.lock);

	trace_panthor_mem_bo_unbind(vm->ptdev, panthor_vm_client_id(vm), vm, bo, vma->base.va.addr,
					vma->base.va.range);

	/* drm_gpuva_unlink() release the vm_bo, but we manually retained it
	 * when entering this function, so we can implement deferred VMA
	 * destruction. Re-assign it here.
	 */
	vma->base.vm_bo = vm_bo;
	list_add_tail(&vma->node, &vm->op_ctx->returned_vmas);
}

static void panthor_vma_init(struct panthor_vma *vma, u64 flags)
{
	INIT_LIST_HEAD(&vma->node);
	vma->flags = flags;
}

#define PANTHOR_VM_MAP_FLAGS \
	(DRM_PANTHOR_VM_BIND_OP_MAP_READONLY | \
	 DRM_PANTHOR_VM_BIND_OP_MAP_NOEXEC | \
	 DRM_PANTHOR_VM_BIND_OP_MAP_UNCACHED | \
	 DRM_PANTHOR_VM_BIND_OP_MAP_SINGLE_PAGE | \
	 DRM_PANTHOR_VM_BIND_OP_MAP_NULL_PAGE | \
	 DRM_PANTHOR_VM_BIND_OP_MAP_COHERENT)

/* Don't allow mapped alloc-on-fault buffers to end up with unaligned mappings */
static bool check_alloc_on_fault_map_op(struct drm_gpuva_op_map *op)
{
	struct panthor_gem_object *bo;
	struct panthor_device *ptdev;
	u32 granularity;

	if (!op || !op->gem.obj)
		return true;

	bo = to_panthor_bo(op->gem.obj);
	ptdev = container_of(bo->base.dev, struct panthor_device, base);

	if (!(bo->flags & DRM_PANTHOR_BO_ALLOC_ON_FAULT))
		return true;

	granularity = bo->alloc_on_fault.granularity;
	if (!granularity) {
		drm_dbg(&ptdev->base, "Cannot map BO of size 0x%zX with 0 granularity",
			bo->base.size);
		return false;
	}

	if (!IS_ALIGNED(op->va.addr | op->gem.offset, granularity)) {
		drm_dbg(&ptdev->base,
			"Cannot map BO of size 0x%zX: Requested address 0x%llX or offset 0x%llX not aligned with granularity 0x%X",
			bo->base.size, op->va.addr, op->gem.offset, granularity);
		return false;
	}

	/* Disallow partial mappings of alloc-on-fault buffers */
	if (op->va.range != bo->base.size) {
		drm_dbg(&ptdev->base,
			"Cannot map BO of size 0x%zX: partial mapping of range 0x%llX disallowed",
			bo->base.size, op->va.range);
		return false;
	}

	return true;
}

static int vm_map_vma(struct panthor_vm *vm, u64 iova, u64 flags,
			  struct sg_table *sgt, u64 bo_offset, u64 size, u64 policy_bits)
{
	int prot;

	prot = flags_to_prot(flags);
#if IS_ENABLED(CONFIG_MALI_MTK_PKMD_MMU_PAGE_FAULT_LOG)
	struct panthor_device *ptdev;
	struct mtk_mmu_debug_info mmu_debug_info;
	u64 time_in_ns;
#endif /* CONFIG_MALI_MTK_PKMD_MMU_PAGE_FAULT_LOG */

#if IS_ENABLED(CONFIG_MALI_MTK_PKMD_MMU_PAGE_FAULT_LOG)
	if (vm) {
		ptdev = vm->ptdev;
		mutex_lock(&ptdev->mmu_debug_info_lock);
		time_in_ns = ktime_get_raw_ns() / 1000;
		mmu_debug_info = (struct mtk_mmu_debug_info) { time_in_ns,
								size,
								iova,
								panthor_vm_client_id(vm),
								panthor_vm_id(vm),
								vm->group_tgid,
								vm->as.jasid,
								vm->for_mcu,
								MMU_OP_MAP};
		ptdev->mmu_dbg[ptdev->mmu_debug_info_head % MMU_DEBUG_INFO_BUFFER_SIZE] = mmu_debug_info;
		ptdev->mmu_debug_info_head++;
		mutex_unlock(&ptdev->mmu_debug_info_lock);

#if IS_ENABLED(CONFIG_MALI_MTK_PKMD_MMU_DBG_LOG)
		if(ptdev->mmu_dbg_config_value != MMU_DBG_CFG_LOG_DIS) {
			drm_err(&ptdev->base, "[MMU][map] iova 0x%llx, flags 0x%llx, size 0x%llx, client_id %llx, vm_id %x, as_id %d, for_mcu %x, tgid %d\n",
				iova, flags, size,
				panthor_vm_client_id(vm),
				panthor_vm_id(vm),
				vm->as.jasid,
				vm->for_mcu,
				vm->group_tgid
			);
		}
#endif /* CONFIG_MALI_MTK_PKMD_MMU_DBG_LOG */
	}
#endif /* CONFIG_MALI_MTK_PKMD_MMU_PAGE_FAULT_LOG */

	if (flags & DRM_PANTHOR_VM_BIND_OP_MAP_SINGLE_PAGE) {
		/* We only support repeated single page mapping starting at offset 0.
		 * When GPUVM core code get this support, then we can remove this limitation.
		 */
		if (bo_offset != 0)
			return -EINVAL;

		return panthor_vm_map_single_page(vm, iova, prot, policy_bits,
						  sgt, bo_offset, size);
	}

	return panthor_vm_map_pages(vm, iova, prot, policy_bits, sgt, bo_offset, size);
}

static int panthor_gpuva_sm_step_map(struct drm_gpuva_op *op, void *priv)
{
	struct panthor_vm *vm = priv;
	struct panthor_vm_op_ctx *op_ctx = vm->op_ctx;
	struct panthor_vma *vma = panthor_vm_op_ctx_get_vma(op_ctx);
	bool is_userptr_vma;
	int ret = 0;
	struct panthor_gem_object *bo = op->map.gem.obj ? to_panthor_bo(op->map.gem.obj) : NULL;
	struct panthor_userptr_vma *userptr_vma =
		container_of(vma, struct panthor_userptr_vma, base);

	if (!vma)
		return -EINVAL;

	if (!check_alloc_on_fault_map_op(&op->map))
		return -EINVAL;

	is_userptr_vma = panthor_vma_is_userptr(vma);
	panthor_vma_init(vma, op_ctx->flags & (PANTHOR_VM_MAP_FLAGS | PANTHOR_USERPTR_VMA_FLAG));

	if (!bo || !(bo->flags & DRM_PANTHOR_BO_ALLOC_ON_FAULT)) {
		ret = vm_map_vma(vm, op->map.va.addr, vma->flags,
				 is_userptr_vma ? userptr_vma->sg : op_ctx->map.bo->dmap.sgt,
				 is_userptr_vma ? 0 : op->map.gem.offset,
				 op->map.va.range,
				 is_userptr_vma ? POLICY_GROUP_DEFAULT_BITS :
						  op_ctx->map.bo->policy_bits);
	}

	if (ret) {
		if (is_userptr_vma)
			list_add_tail(&vma->node, &op_ctx->returned_vmas);
		return ret;
	}

	/* Ref owned by the mapping now, clear the obj field so we don't release the
	 * pinning/obj ref behind GPUVA's back.
	 */
	drm_gpuva_map(&vm->base, &vma->base, &op->map);

	trace_panthor_mem_bo_bind(vm->ptdev, panthor_vm_client_id(vm), vm,
				  to_panthor_bo(vma->base.gem.obj), vma->base.va.addr,
				  vma->base.va.range);

	if (is_userptr_vma) {
		userptr_vma->initial_bind = true;
		userptr_vma->gpu_mapped = true;
		return 0;
	}

	panthor_vma_link(vm, vma, op_ctx->map.vm_bo);

	op_ctx->map.vm_bo = NULL;
	return 0;
}

static int panthor_gpuva_sm_step_remap(struct drm_gpuva_op *op,
					   void *priv)
{
	struct panthor_vma *unmap_vma = container_of(op->remap.unmap->va, struct panthor_vma, base);
	struct panthor_vm *vm = priv;
	struct panthor_vm_op_ctx *op_ctx = vm->op_ctx;
	struct panthor_vma *prev_vma = NULL, *next_vma = NULL;
	u64 unmap_start, unmap_range;
	u32 granularity = 0;
	int ret;

	if (panthor_vma_is_userptr(unmap_vma))
		return -EINVAL;

	if (unmap_vma->base.gem.obj) {
		struct panthor_gem_object *unmapped_bo = to_panthor_bo(unmap_vma->base.gem.obj);

		/* Disallow partial unmappings of alloc-on-fault buffers */
		if (unmapped_bo->flags & DRM_PANTHOR_BO_ALLOC_ON_FAULT)
			return -EINVAL;
		/* If partial unmappings were allowed, they would use this value of granularity */
		granularity = unmapped_bo->alloc_on_fault.granularity;
	}

	if (!check_alloc_on_fault_map_op(op->remap.prev) ||
		!check_alloc_on_fault_map_op(op->remap.next))
		return -EINVAL;

	drm_gpuva_op_remap_to_unmap_range(&op->remap, &unmap_start, &unmap_range);
	if (!unmap_vma->evicted) {
		ret = panthor_vm_unmap_pages(vm, unmap_start, unmap_range, granularity);
		if (ret)
			return ret;
	}

	if (op->remap.prev) {
		prev_vma = panthor_vm_op_ctx_get_vma(op_ctx);
		panthor_vma_init(prev_vma, unmap_vma->flags);
		prev_vma->evicted = unmap_vma->evicted;
	}

	if (op->remap.next) {
		/* We need to correct this offset as long as GPUVM don't have support
		 * for repeated page mappings. When GPUVM supports repeated mappings,
		 * then we should make use of that and remove this fix.
		 */
		if (unmap_vma->flags & DRM_PANTHOR_VM_BIND_OP_MAP_SINGLE_PAGE)
			op->remap.next->gem.offset = 0;

		next_vma = panthor_vm_op_ctx_get_vma(op_ctx);
		panthor_vma_init(next_vma, unmap_vma->flags);
		next_vma->evicted = unmap_vma->evicted;
	}

	drm_gpuva_remap(prev_vma ? &prev_vma->base : NULL,
			next_vma ? &next_vma->base : NULL,
			&op->remap);

	if (prev_vma) {
		/* panthor_vma_link() transfers the vm_bo ownership to
		 * the VMA object. Since the vm_bo we're passing is still
		 * owned by the old mapping which will be released when this
		 * mapping is destroyed, we need to grab a ref here.
		 */
		panthor_vma_link(vm, prev_vma,
				 drm_gpuvm_bo_get(op->remap.unmap->va->vm_bo));
	}

	if (next_vma) {
		panthor_vma_link(vm, next_vma,
				 drm_gpuvm_bo_get(op->remap.unmap->va->vm_bo));
	}

	panthor_vma_unlink(vm, unmap_vma);
	return 0;
}

static int panthor_userptr_gpuva_unmap(struct panthor_vma *unmap_vma,
					   struct panthor_vm *vm, struct drm_gpuva_op *op)
{
	struct panthor_userptr_vma *userptr_vma =
			container_of(unmap_vma, struct panthor_userptr_vma, base);
	int ret;

	if (userptr_vma->gpu_mapped) {
		ret = panthor_vm_unmap_pages(vm, unmap_vma->base.va.addr,
						unmap_vma->base.va.range, 0);
		if (drm_WARN_ON(&vm->ptdev->base, ret))
			return ret;
	}

	drm_WARN_ON_ONCE(&vm->ptdev->base, !userptr_vma->initial_bind);
	userptr_vma->initial_bind = false;
	userptr_vma->gpu_mapped = false;

	drm_gpuva_unmap(&op->unmap);
	list_add_tail(&unmap_vma->node, &vm->op_ctx->returned_vmas);

	trace_panthor_mem_bo_unbind(vm->ptdev, panthor_vm_client_id(vm), vm,
					NULL, unmap_vma->base.va.addr, unmap_vma->base.va.range);

	return 0;
}

static int panthor_gpuva_sm_step_unmap(struct drm_gpuva_op *op,
					   void *priv)
{
	struct panthor_vma *unmap_vma = container_of(op->unmap.va, struct panthor_vma, base);
	struct panthor_vm *vm = priv;
	int ret;
	u32 granularity = 0;

	if (op->unmap.va->gem.obj) {
		struct panthor_gem_object *unmapped_bo = to_panthor_bo(op->unmap.va->gem.obj);

		/* This function should only be called when unmapping an entire BO
		 * (otherwise it would be a call to `...remap()`. Check this with a WARN_ON
		 * as we currently forbid partial mapping/unmapping of GPF buffers.
		 */
		if (unmapped_bo->flags & DRM_PANTHOR_BO_ALLOC_ON_FAULT &&
			WARN_ON(unmap_vma->base.va.range != unmapped_bo->base.size))
			return -EINVAL;
		granularity = unmapped_bo->alloc_on_fault.granularity;
	}

	if (panthor_vma_is_userptr(unmap_vma))
		return panthor_userptr_gpuva_unmap(unmap_vma, vm, op);

	if (!unmap_vma->evicted) {
		ret = panthor_vm_unmap_pages(vm, unmap_vma->base.va.addr,
						 unmap_vma->base.va.range, granularity);
		if (drm_WARN(&vm->ptdev->base, ret, "panthor_vm_unmap_pages failed :%d", ret))
			return ret;
	}

	drm_gpuva_unmap(&op->unmap);
	panthor_vma_unlink(vm, unmap_vma);

	return 0;
}

void panthor_vm_update_bo_reclaim_lru_locked(struct panthor_gem_object *bo)
{
	struct panthor_device *ptdev = container_of(bo->base.dev, struct panthor_device, base);
	struct panthor_vm *vm = NULL;
	struct drm_gpuvm_bo *vm_bo;

	dma_resv_assert_held(bo->base.resv);
	lockdep_assert_held(&bo->base.gpuva.lock);

	drm_gem_for_each_gpuvm_bo(vm_bo, &bo->base) {
		if (vm_bo->evicted)
			continue;

		/* We're only supposed to have one non-evicted vm_bo in the list if we get
		 * there.
		 */
		drm_WARN_ON(&ptdev->base, vm);
		vm = container_of(vm_bo->vm, struct panthor_vm, base);

		mutex_lock(&ptdev->reclaim.lock);
		if (!bo->purgeable)
			drm_gem_lru_move_tail_locked(&vm->reclaim.lru, &bo->base);
		else
			drm_gem_lru_move_tail_locked(&vm->reclaim.lru_purgeable, &bo->base);
		if (list_empty(&vm->reclaim.lru_node))
			list_move(&vm->reclaim.lru_node, &ptdev->reclaim.vms);
		mutex_unlock(&ptdev->reclaim.lock);
	}
}

void panthor_vm_update_bo_reclaim_lru_purgeable(struct panthor_gem_object *bo)
{
	struct panthor_device *ptdev = container_of(bo->base.dev, struct panthor_device, base);

	if (drm_WARN_ON_ONCE(&ptdev->base, !bo->exclusive_vm))
		return;

	if (drm_WARN_ON_ONCE(&ptdev->base, bo->purgeable))
		return;

	if (!panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_FW_SCHED))
		return;

	dma_resv_lock(bo->base.resv, NULL);
	mutex_lock(&bo->base.gpuva.lock);
	bo->purgeable = true;
	if (bo->reclaim_state == PANTHOR_GEM_GPU_MAPPED_SINGLE_VM)
		panthor_vm_update_bo_reclaim_lru_locked(bo);
	mutex_unlock(&bo->base.gpuva.lock);
	dma_resv_unlock(bo->base.resv);
}

int panthor_vm_evict_bo_mappings_locked(struct panthor_gem_object *bo)
{
	struct drm_gpuvm_bo *vm_bo;

	drm_gem_for_each_gpuvm_bo(vm_bo, &bo->base) {
		struct panthor_vm *vm = container_of(vm_bo->vm, struct panthor_vm, base);
		struct drm_gpuva *va;

		if (!mutex_trylock(&vm->op_lock))
			return -EDEADLK;

		/* It can be that the vm_bo was already evicted but a new
		 * mapping pointing to this BO got created in the meantime,
		 * thus turning the vm_bo in partially evicted state. In that case
		 * we don't call drm_gpuvm_bo_evict() again because this would
		 * mess up with the internal gpuvm lists, but we do walk the
		 * VAs on this vm_bo to make sure the non-evicted ones are
		 * torn down.
		 */
		if (!vm_bo->evicted)
			drm_gpuvm_bo_evict(vm_bo, true);

		drm_gpuvm_bo_for_each_va(va, vm_bo) {
			struct panthor_vma *vma = container_of(va, struct panthor_vma, base);

			if (vma->evicted)
				continue;

			/* If something fail in the middle of a VM_BO eviction, the VM_BO
			 * is considered fully evicted, but some of its VMAs might still be
			 * active. That's okay because the pages won't be released if this
			 * function returns an error.
			 *
			 * On the next job targeting this VM, the partially evicted VM_BO
			 * will be validated, causing all its evicted VMAs to be repopulated
			 * before the job runs. So no GPU fault expected.
			 */
			panthor_vm_lock_region_locked(vm, va->va.addr, va->va.range);
			panthor_vm_unmap_pages(vm, va->va.addr, va->va.range, 0);
			panthor_vm_unlock_region_locked(vm);
			vma->evicted = true;
		}

		mutex_unlock(&vm->op_lock);
	}

	return 0;
}

static struct panthor_vma *select_evicted_vma(struct drm_gpuvm_bo *vm_bo,
						  struct panthor_vm_op_ctx *op_ctx)
{
	struct panthor_vm *vm = container_of(vm_bo->vm, struct panthor_vm, base);
	struct panthor_vma *first_evicted_vma = NULL;
	struct drm_gpuva *va;

	/* Take op_lock to protect against va insertion/removal. */
	mutex_lock(&vm->op_lock);
	drm_gpuvm_bo_for_each_va(va, vm_bo) {
		struct panthor_vma *vma = container_of(va, struct panthor_vma, base);

		if (vma->evicted) {
			first_evicted_vma = vma;
			panthor_vm_init_op_ctx(op_ctx, va->va.range, va->va.addr, vma->flags);
			op_ctx->map.bo_offset = va->gem.offset;
			break;
		}
	}
	mutex_unlock(&vm->op_lock);

	return first_evicted_vma;
}

static int remap_evicted_vma(struct drm_gpuvm_bo *vm_bo,
				 struct panthor_vma *evicted_vma,
				 struct panthor_vm_op_ctx *op_ctx)
{
	struct panthor_vm *vm = container_of(vm_bo->vm, struct panthor_vm, base);
	struct panthor_gem_object *bo = to_panthor_bo(vm_bo->obj);
	struct drm_gpuva *va;
	bool found = false;
	int ret;

	ret = panthor_vm_op_ctx_prealloc_pts(op_ctx);
	if (ret)
		goto out_cleanup;

	/* Take op_lock to protect against va insertion/removal. */
	mutex_lock(&vm->op_lock);
	drm_gpuvm_bo_for_each_va(va, vm_bo) {
		struct panthor_vma *vma = container_of(va, struct panthor_vma, base);

		if (vma != evicted_vma)
			continue;

		/* Because we had to release the lock between the evicted_vma selection
		 * and its repopulation, we can't rely solely on pointer equality (the
		 * VMA might have been freed and a new one allocated at the same address).
		 * If the evicted bit is still set, we're sure it's our VMA, because
		 * population/eviction is serialized with the BO resv lock.
		 */
		if (vma->evicted)
			found = true;

		break;
	}

	if (found) {
		vm->op_ctx = op_ctx;
		ret = panthor_vm_lock_region(vm, evicted_vma->base.va.addr,
						 evicted_vma->base.va.range);
		if (!ret) {
			ret = vm_map_vma(vm, evicted_vma->base.va.addr,
					 evicted_vma->flags, bo->dmap.sgt,
					 evicted_vma->base.gem.offset,
					 evicted_vma->base.va.range,
					 bo->policy_bits);
		}

		if (!ret)
			evicted_vma->evicted = false;

		panthor_vm_unlock_region(vm);
		vm->op_ctx = NULL;
	}

	mutex_unlock(&vm->op_lock);

out_cleanup:
	panthor_vm_cleanup_op_ctx(op_ctx, vm);
	return ret;
}

static int panthor_vm_restore_vmas(struct drm_gpuvm_bo *vm_bo)
{
	struct panthor_vm *vm = container_of(vm_bo->vm, struct panthor_vm, base);
	struct panthor_gem_object *bo = to_panthor_bo(vm_bo->obj);
	struct panthor_vm_op_ctx op_ctx;

	if (drm_WARN_ON_ONCE(&vm->ptdev->base, !bo->dmap.sgt))
		return -EINVAL;

	for (struct panthor_vma *vma = select_evicted_vma(vm_bo, &op_ctx);
		 vma; vma = select_evicted_vma(vm_bo, &op_ctx)) {
		int ret;

		ret = remap_evicted_vma(vm_bo, vma, &op_ctx);
		if (ret)
			return ret;
	}

	return 0;
}

static int panthor_vm_bo_validate(struct drm_gpuvm_bo *vm_bo,
				  struct drm_exec *exec)
{
	struct panthor_gem_object *bo = to_panthor_bo(vm_bo->obj);
	int ret;

	ret = panthor_gem_swapin_locked(bo);
	if (ret)
		return ret;

	ret = panthor_vm_restore_vmas(vm_bo);
	if (ret)
		return ret;

	drm_gpuvm_bo_evict(vm_bo, false);
	mutex_lock(&bo->base.gpuva.lock);
	panthor_gem_update_reclaim_state_locked(bo, NULL);
	mutex_unlock(&bo->base.gpuva.lock);
	return 0;
}

static const struct drm_gpuvm_ops panthor_gpuvm_ops = {
	.vm_free = panthor_vm_free,
	.sm_step_map = panthor_gpuva_sm_step_map,
	.sm_step_remap = panthor_gpuva_sm_step_remap,
	.sm_step_unmap = panthor_gpuva_sm_step_unmap,
	.vm_bo_validate = panthor_vm_bo_validate,
};

/**
 * panthor_vm_resv() - Get the dma_resv object attached to a VM.
 * @vm: VM to get the dma_resv of.
 *
 * Return: A dma_resv object.
 */
struct dma_resv *panthor_vm_resv(struct panthor_vm *vm)
{
	return drm_gpuvm_resv(&vm->base);
}

struct drm_gem_object *panthor_vm_root_gem(struct panthor_vm *vm)
{
	if (!vm)
		return NULL;

	return vm->base.r_obj;
}

static int
panthor_vm_exec_op(struct panthor_vm *vm, struct panthor_vm_op_ctx *op,
		   bool flag_vm_unusable_on_failure)
{
	u32 op_type = op->flags & (u32)DRM_PANTHOR_VM_BIND_OP_TYPE_MASK;
	int ret;

	if (op_type == DRM_PANTHOR_VM_BIND_OP_TYPE_SYNC_ONLY)
		return 0;

	mutex_lock(&vm->op_lock);
	vm->op_ctx = op;

	ret = panthor_vm_lock_region(vm, op->va.addr, op->va.range);
	if (ret)
		goto out;

	switch (op_type) {
	case DRM_PANTHOR_VM_BIND_OP_TYPE_MAP: {
		if (vm->unusable || vm->destroyed) {
			ret = -EINVAL;
			break;
		}

		trace_panthor_vm_generic_work_begin(vm->ptdev, vm, "ioctl", "vm_exec_op_map");

		const struct drm_gpuvm_map_req map_req = {
			.map.va.addr = op->va.addr,
			.map.va.range = op->va.range,
			.map.gem.obj = op->map.vm_bo->obj,
			.map.gem.offset = op->map.bo_offset,
		};
		ret = drm_gpuvm_sm_map(&vm->base, vm, &map_req);

		trace_panthor_vm_generic_work_end(vm->ptdev, vm, "ioctl", "vm_exec_op_map");
		break;
	}

	case DRM_PANTHOR_VM_BIND_OP_TYPE_UNMAP:
		trace_panthor_vm_generic_work_begin(vm->ptdev, vm, "ioctl", "vm_exec_op_unmap");

		ret = drm_gpuvm_sm_unmap(&vm->base, vm, op->va.addr, op->va.range);

		trace_panthor_vm_generic_work_end(vm->ptdev, vm, "ioctl", "vm_exec_op_unmap");
		break;

	default:
		ret = -EINVAL;
		break;
	}

out:
	panthor_vm_unlock_region(vm);

	if (ret && flag_vm_unusable_on_failure)
		vm->unusable = true;

	vm->op_ctx = NULL;
	mutex_unlock(&vm->op_lock);

	return ret;
}

static struct dma_fence *
panthor_vm_bind_run_job(struct drm_sched_job *sched_job)
{
	struct panthor_vm_bind_job *job = container_of(sched_job, struct panthor_vm_bind_job, base);
	bool cookie;
	int ret;

	/* Not only we report an error whose result is propagated to the
	 * drm_sched finished fence, but we also flag the VM as unusable, because
	 * a failure in the async VM_BIND results in an inconsistent state. VM needs
	 * to be destroyed and recreated.
	 */
	cookie = dma_fence_begin_signalling();
	ret = panthor_vm_exec_op(job->vm, &job->ctx, true);
	dma_fence_end_signalling(cookie);

	return ret ? ERR_PTR(ret) : NULL;
}

static void panthor_vm_bind_job_release(struct kref *kref)
{
	struct panthor_vm_bind_job *job = container_of(kref, struct panthor_vm_bind_job, refcount);

	if (job->base.s_fence)
		drm_sched_job_cleanup(&job->base);

	panthor_vm_cleanup_op_ctx(&job->ctx, job->vm);
	panthor_vm_put(job->vm);
	kfree(job);
}

/**
 * panthor_vm_bind_job_put() - Release a VM_BIND job reference
 * @sched_job: Job to release the reference on.
 */
void panthor_vm_bind_job_put(struct drm_sched_job *sched_job)
{
	struct panthor_vm_bind_job *job =
		container_of(sched_job, struct panthor_vm_bind_job, base);

	if (sched_job)
		kref_put(&job->refcount, panthor_vm_bind_job_release);
}

static void
panthor_vm_bind_free_job(struct drm_sched_job *sched_job)
{
	struct panthor_vm_bind_job *job =
		container_of(sched_job, struct panthor_vm_bind_job, base);

	drm_sched_job_cleanup(sched_job);

	/* Do the heavy cleanups asynchronously, so we're out of the
	 * dma-signaling path and can acquire dma-resv locks safely.
	 */
	queue_work(panthor_cleanup_wq, &job->cleanup_op_ctx_work);
}

static enum drm_gpu_sched_stat
panthor_vm_bind_timedout_job(struct drm_sched_job *sched_job)
{
	WARN(1, "VM_BIND ops are synchronous for now, there should be no timeout!");
	return DRM_GPU_SCHED_STAT_RESET;
}

static const struct drm_sched_backend_ops panthor_vm_bind_ops = {
	.run_job = panthor_vm_bind_run_job,
	.free_job = panthor_vm_bind_free_job,
	.timedout_job = panthor_vm_bind_timedout_job,
};

static void init_sync_data(struct panthor_vm *vm, bool for_mcu)
{
	const u64 max_offset = (SZ_4G - 1) * SZ_16K;

	if (for_mcu)
		return;

	drm_mm_init(&vm->sync_offset_mm, 0, max_offset);
	INIT_LIST_HEAD(&vm->sync_bos_list);
	mutex_init(&vm->sync_lock);
}

/**
 * panthor_vm_create() - Create a VM
 * @ptdev: Device.
 * @for_mcu: True if this is the FW MCU VM.
 * @kernel_va_start: Start of the range reserved for kernel BO mapping.
 * @kernel_va_size: Size of the range reserved for kernel BO mapping.
 * @auto_kernel_va_start: Start of the auto-VA kernel range.
 * @auto_kernel_va_size: Size of the auto-VA kernel range.
 *
 * Return: A valid pointer on success, an ERR_PTR() otherwise.
 */
struct panthor_vm *
panthor_vm_create(struct panthor_device *ptdev, bool for_mcu,
		  u64 kernel_va_start, u64 kernel_va_size,
		  u64 auto_kernel_va_start, u64 auto_kernel_va_size)
{
	u32 va_bits = ptdev->props->mmu_va_bits;
	u32 pa_bits = ptdev->props->mmu_pa_bits;
	u64 full_va_range = 1ull << va_bits;
	struct drm_gem_object *dummy_gem;
	struct drm_gpu_scheduler *sched;
	const struct drm_sched_init_args sched_args = {
		.ops = &panthor_vm_bind_ops,
		.submit_wq = ptdev->mmu->vm.wq,
		.num_rqs = 1,
		.credit_limit = 1,
		/* Bind operations are synchronous for now, no timeout needed. */
		.timeout = MAX_SCHEDULE_TIMEOUT,
		.name = "panthor-vm-bind",
		.dev = ptdev->base.dev,
	};
	struct io_pgtable_cfg pgtbl_cfg;
	u64 min_va, va_range;
	struct panthor_vm *vm;
	int ret;

	vm = kzalloc(sizeof(*vm), GFP_KERNEL);
	if (!vm)
		return ERR_PTR(-ENOMEM);

	init_rcu_head(&vm->rcu);
	/* We allocate a dummy GEM for the VM. */
	dummy_gem = drm_gpuvm_resv_object_alloc(&ptdev->base);
	if (!dummy_gem) {
		ret = -ENOMEM;
		goto err_free_vm;
	}

	mutex_init(&vm->heaps.lock);
	vm->for_mcu = for_mcu;
	vm->ptdev = ptdev;
	mutex_init(&vm->op_lock);

	min_va = 0;
	va_range = full_va_range;

	init_sync_data(vm, for_mcu);


	mutex_init(&vm->userptr_rebind_lock);
	mutex_init(&vm->mm_lock);
	drm_mm_init(&vm->mm, kernel_va_start, kernel_va_size);
	vm->kernel_auto_va.start = auto_kernel_va_start;
	vm->kernel_auto_va.end = vm->kernel_auto_va.start + auto_kernel_va_size - 1;

	drm_gem_lru_init(&vm->reclaim.lru, &ptdev->reclaim.lock);
	drm_gem_lru_init(&vm->reclaim.lru_purgeable, &ptdev->reclaim.lock);
	INIT_LIST_HEAD(&vm->reclaim.lru_node);
	INIT_LIST_HEAD(&vm->node);
	vm->as.jasid = -1;
	if (!panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_FW_SCHED))
		INIT_LIST_HEAD(&vm->as.lru_node);
	else
		vm->as.id = -1;

	INIT_LIST_HEAD(&vm->groups_list);
	mutex_init(&vm->disconnect_lock);
	refcount_set(&vm->as.active_cnt, 0);

	pgtbl_cfg = (struct io_pgtable_cfg) {
		.pgsize_bitmap	= SZ_4K | SZ_2M,
		.ias		= va_bits,
		.oas		= pa_bits,
		.coherent_walk	= ptdev->coherent,
		.tlb		= &mmu_tlb_ops,
		.iommu_dev	= ptdev->base.dev,
		.alloc		= alloc_pt,
		.free		= free_pt,
		.valid_policy_bits = ptdev->policy_group_valid_bits,
	};

	vm->pgtbl_ops = panthor_alloc_io_pgtable_ops(ARM_64_LPAE_S1, &pgtbl_cfg, vm);
	if (!vm->pgtbl_ops) {
		ret = -EINVAL;
		goto err_mm_takedown;
	}

	ret = drm_sched_init(&vm->sched, &sched_args);
	if (ret)
		goto err_free_io_pgtable;

	sched = &vm->sched;
	ret = drm_sched_entity_init(&vm->entity, 0, &sched, 1, NULL);
	if (ret)
		goto err_sched_fini;

	vm->memattr = get_memattr(ptdev);

	mutex_lock(&ptdev->mmu->vm.lock);
	list_add_tail(&vm->node, &ptdev->mmu->vm.list);

	/* If a reset is in progress, stop the scheduler. */
	if (ptdev->mmu->vm.reset_in_progress)
		panthor_vm_stop(vm);
	mutex_unlock(&ptdev->mmu->vm.lock);

	/* We intentionally leave the reserved range to zero, because we want kernel VMAs
	 * to be handled the same way user VMAs are.
	 */
	drm_gpuvm_init(&vm->base, for_mcu ? "panthor-MCU-VM" : "panthor-GPU-VM",
			   DRM_GPUVM_RESV_PROTECTED | DRM_GPUVM_IMMEDIATE_MODE,
			   &ptdev->base, dummy_gem, min_va, va_range, 0, 0,
			   &panthor_gpuvm_ops);
	drm_gem_object_put(dummy_gem);
	/* Take a reference on the device pointer, as due to asynchronous freeing
	 * of queue groups the last reference on VM can get dropped after the last
	 * reference on device has been dropped. This can happen if the device is
	 * unplugged whilst there are opened instances of render node.
	 */
	drm_dev_get(&ptdev->base);

	return vm;

err_sched_fini:
	drm_sched_fini(&vm->sched);

err_free_io_pgtable:
	panthor_free_io_pgtable_ops(vm->pgtbl_ops);

err_mm_takedown:
	drm_mm_takedown(&vm->mm);
	drm_gem_object_put(dummy_gem);
err_free_vm:
	kfree(vm);
	return ERR_PTR(ret);
}

static int
panthor_vm_bind_prepare_op_ctx(struct drm_file *file,
				   struct panthor_vm *vm,
				   const struct drm_panthor_vm_bind_op *op,
				   struct panthor_vm_op_ctx *op_ctx)
{
	struct panthor_file *pfile = file->driver_priv;
	ssize_t vm_pgsz = panthor_vm_page_size(vm);
	struct drm_gem_object *gem;
	u64 flags = DRM_PANTHOR_VM_BIND_OP_GET_FLAGS(op);
	u64 map_flags;
	int ret;

	trace_panthor_vm_generic_work_guard(vm->ptdev, vm, "ioctl", "prepare_op_ctx");

	/**
	 * If memory needs to be mapped as uncached on GPU side or coherency is disabled,
	 * then the memory can't be coherent with the CPU.
	 */
	if ((flags & DRM_PANTHOR_VM_BIND_OP_MAP_COHERENT) &&
		((flags & DRM_PANTHOR_VM_BIND_OP_MAP_UNCACHED) || !vm->ptdev->coherent))
		return -EINVAL;

	/* Aligned on page size. */
	if (!IS_ALIGNED(op->va | op->size | op->bo_offset, vm_pgsz))
		return -EINVAL;

	/* Check for overflow */
	if ((op->va + op->size) < op->va)
		return -EINVAL;

	/* Do not map the first 64k of GPU VA range on affected GPUs */
	if (panthor_hw_has_issue(vm->ptdev, PANTHOR_HW_ISSUE_4275983) && op->va < SZ_64K)
		return -EINVAL;

	/* GPU VA shall be within the GPU virtual address range managed by Userspace. */
	if ((op->va + op->size) > pfile->user_va_range)
		drm_warn_once(&vm->ptdev->base, "GPU VA outside the range managed by Userspace");

	switch (flags & (u32)DRM_PANTHOR_VM_BIND_OP_TYPE_MASK) {
	case DRM_PANTHOR_VM_BIND_OP_TYPE_MAP:
		if (!op->size)
			return 0;

		if (!IS_ALIGNED(op->bo_offset, vm_pgsz))
			return -EINVAL;

		map_flags = flags;
		if (map_flags & DRM_PANTHOR_VM_BIND_OP_MAP_NULL_PAGE) {
			if (op->bo_handle)
				return -EINVAL;

			scoped_guard(mutex, &vm->op_lock) {
				if (vm->destroyed || !vm->dummy_page)
					return -EINVAL;

				gem = vm->dummy_page->obj;
				drm_gem_object_get(gem);
				map_flags |= DRM_PANTHOR_VM_BIND_OP_MAP_SINGLE_PAGE;
			}
		} else {
			trace_panthor_vm_generic_work_begin(vm->ptdev, vm, "ioctl",
								"gem_object_lookup");
			gem = drm_gem_object_lookup(file, op->bo_handle);
			trace_panthor_vm_generic_work_end(vm->ptdev, vm, "ioctl",
							  "gem_object_lookup");
		}
		ret = panthor_vm_prepare_map_op_ctx(op_ctx, vm,
							gem ? to_panthor_bo(gem) : NULL,
							op->bo_offset,
							op->size,
							op->va,
							map_flags);
		drm_gem_object_put(gem);
		return ret;

	case DRM_PANTHOR_VM_BIND_OP_TYPE_UNMAP:
		if (!op->size)
			return 0;

		if (flags & ~((u64)(u32)DRM_PANTHOR_VM_BIND_OP_TYPE_MASK))
			return -EINVAL;

		if (op->bo_handle || op->bo_offset)
			return -EINVAL;

		return panthor_vm_prepare_unmap_op_ctx(op_ctx, vm, op->va, op->size);

	case DRM_PANTHOR_VM_BIND_OP_TYPE_SYNC_ONLY:
		if (flags & ~((u64)(u32)DRM_PANTHOR_VM_BIND_OP_TYPE_MASK))
			return -EINVAL;

		if (op->bo_handle || op->bo_offset)
			return -EINVAL;

		if (op->va || op->size)
			return -EINVAL;

		if (!op->syncs.count)
			return -EINVAL;

		panthor_vm_prepare_sync_only_op_ctx(op_ctx, vm);
		return 0;

	default:
		return -EINVAL;
	}
}

static void panthor_vm_bind_job_cleanup_op_ctx_work(struct work_struct *work)
{
	struct panthor_vm_bind_job *job =
		container_of(work, struct panthor_vm_bind_job, cleanup_op_ctx_work);

	panthor_vm_bind_job_put(&job->base);
}

/**
 * panthor_vm_bind_job_create() - Create a VM_BIND job
 * @file: File.
 * @vm: VM targeted by the VM_BIND job.
 * @op: VM operation data.
 *
 * Return: A valid pointer on success, an ERR_PTR() otherwise.
 */
struct drm_sched_job *
panthor_vm_bind_job_create(struct drm_file *file,
			   struct panthor_vm *vm,
			   const struct drm_panthor_vm_bind_op *op)
{
	struct panthor_vm_bind_job *job;
	int ret;

	if (!vm)
		return ERR_PTR(-EINVAL);

	if (vm->destroyed || vm->unusable)
		return ERR_PTR(-EINVAL);

	/* ASYNC bind not supported for USERPTR */
	if ((op->flags & (u32)DRM_PANTHOR_VM_BIND_OP_TYPE_MASK) ==
		 DRM_PANTHOR_VM_BIND_OP_TYPE_MAP_USERPTR)
		return ERR_PTR(-EINVAL);

	job = kzalloc(sizeof(*job), GFP_KERNEL);
	if (!job)
		return ERR_PTR(-ENOMEM);

	ret = panthor_vm_bind_prepare_op_ctx(file, vm, op, &job->ctx);
	if (ret) {
		kfree(job);
		return ERR_PTR(ret);
	}

	INIT_WORK(&job->cleanup_op_ctx_work, panthor_vm_bind_job_cleanup_op_ctx_work);
	kref_init(&job->refcount);
	job->vm = panthor_vm_get(vm);

	ret = drm_sched_job_init(&job->base, &vm->entity, 1, vm, file->client_id);
	if (ret)
		goto err_put_job;

	return &job->base;

err_put_job:
	panthor_vm_bind_job_put(&job->base);
	return ERR_PTR(ret);
}

/**
 * panthor_vm_bind_job_prepare_resvs() - Prepare VM_BIND job dma_resvs
 * @exec: The locking/preparation context.
 * @sched_job: The job to prepare resvs on.
 *
 * Locks and prepare the VM resv.
 *
 * If this is a map operation, locks and prepares the GEM resv.
 *
 * Return: 0 on success, a negative error code otherwise.
 */
int panthor_vm_bind_job_prepare_resvs(struct drm_exec *exec,
					  struct drm_sched_job *sched_job)
{
	struct panthor_vm_bind_job *job = container_of(sched_job, struct panthor_vm_bind_job, base);
	int ret;

	/* Acquire the VM lock an reserve a slot for this VM bind job. */
	ret = drm_gpuvm_prepare_vm(&job->vm->base, exec, 1);
	if (ret)
		return ret;

	if (job->ctx.map.vm_bo) {
		/* Lock/prepare the GEM being mapped. */
		ret = drm_exec_prepare_obj(exec, job->ctx.map.vm_bo->obj, 1);
		if (ret)
			return ret;
	}

	return 0;
}

/**
 * panthor_vm_bind_job_update_resvs() - Update the resv objects touched by a job
 * @exec: drm_exec context.
 * @sched_job: Job to update the resvs on.
 */
void panthor_vm_bind_job_update_resvs(struct drm_exec *exec,
					  struct drm_sched_job *sched_job)
{
	struct panthor_vm_bind_job *job = container_of(sched_job, struct panthor_vm_bind_job, base);

	/* Explicit sync => we just register our job finished fence as bookkeep. */
	drm_gpuvm_resv_add_fence(&job->vm->base, exec,
				 &sched_job->s_fence->finished,
				 DMA_RESV_USAGE_BOOKKEEP,
				 DMA_RESV_USAGE_BOOKKEEP);
}

void panthor_vm_update_resvs(struct panthor_vm *vm, struct drm_exec *exec,
				 struct dma_fence *fence,
				 enum dma_resv_usage private_usage,
				 enum dma_resv_usage extobj_usage)
{
	drm_gpuvm_resv_add_fence(&vm->base, exec, fence, private_usage, extobj_usage);
}

int panthor_vm_sync_userptr(struct panthor_file *pfile, struct drm_panthor_bo_sync_op *op)
{
	struct panthor_vm *vm __free(panthor_vm_put) =
		panthor_vm_pool_get_vm(pfile->vms, op->vm_id);
	struct drm_gpuva *gpuva;
	struct panthor_vma *vma;
	struct panthor_userptr_vma *userptr_vma;

	if (!vm)
		return -EINVAL;

	if (op->size == 0)
		return -EINVAL;

	guard(mutex)(&vm->op_lock);

	gpuva = drm_gpuva_find_first(&vm->base, op->userptr_gpu_va, 1);
	vma = gpuva ? container_of(gpuva, struct panthor_vma, base) : NULL;

	if (!vma || !panthor_vma_is_userptr(vma))
		return -EINVAL;

	if (op->userptr_gpu_va != gpuva->va.addr)
		return -EINVAL;

	userptr_vma = container_of(vma, struct panthor_userptr_vma, base);
	if (!userptr_vma->sg)
		return 0;

	if (op->offset + op->size > userptr_vma->base.base.va.range)
		return -EINVAL;

	panthor_gem_sync_sg(vm->ptdev, userptr_vma->sg, op->size, op->offset, op->type);

	return 0;
}

static int panthor_vm_userptr_map(struct drm_file *file,
				  struct panthor_vm *vm,
				  const struct drm_panthor_vm_bind_op *op)
{
	struct panthor_vm_op_ctx op_ctx;
	struct panthor_userptr_vma *userptr_vma;
	int ret;

	ret = panthor_vm_prepare_userptr_map_op_ctx(&op_ctx, vm, untagged_addr(op->bo_offset),
							op->size, op->va,
							DRM_PANTHOR_VM_BIND_OP_GET_FLAGS(op));
	if (ret)
		return ret;

	userptr_vma = container_of(op_ctx.preallocated_vmas[0],
				   struct panthor_userptr_vma, base);

	ret = get_userptr_pages(vm, userptr_vma);
	if (ret)
		goto out;

	mutex_lock(&vm->op_lock);
	if (mmu_interval_read_retry(&userptr_vma->notifier, userptr_vma->notifier_seq)) {
		ret = -EINVAL;
		goto out_unlock;
	}

	ret = panthor_vm_lock_region(vm, op_ctx.va.addr, op_ctx.va.range);
	if (ret)
		goto out_unlock_region;

	vm->op_ctx = &op_ctx;
	const struct drm_gpuvm_map_req map_req = {
		.map.va.addr = op_ctx.va.addr,
		.map.va.range = op_ctx.va.range,
		.map.gem.offset = op_ctx.map.bo_offset,
	};
	ret = drm_gpuvm_sm_map(&vm->base, vm, &map_req);

out_unlock_region:
	panthor_vm_unlock_region(vm);

out_unlock:
	mutex_unlock(&vm->op_lock);
out:
	if (ret) {
		op_ctx.preallocated_vmas[0] = NULL;
		list_add_tail(&userptr_vma->base.node, &op_ctx.returned_vmas);
	}

	panthor_vm_cleanup_op_ctx(&op_ctx, vm);
	return ret;
}

/**
 * panthor_vm_bind_exec_sync_op() - Execute a VM_BIND operation synchronously.
 * @file: File.
 * @vm: VM targeted by the VM operation.
 * @op: Data describing the VM operation.
 *
 * Return: 0 on success, a negative error code otherwise.
 */
int panthor_vm_bind_exec_sync_op(struct drm_file *file,
				 struct panthor_vm *vm,
				 struct drm_panthor_vm_bind_op *op)
{
	struct panthor_vm_op_ctx op_ctx;
	int ret;

	trace_panthor_vm_generic_work_guard(vm->ptdev, vm, "ioctl", "vm_bind_exec_sync_op");
	/* No sync objects allowed on synchronous operations. */
	if (op->syncs.count)
		return -EINVAL;

	if (!op->size)
		return 0;

	if ((op->flags & (u32)DRM_PANTHOR_VM_BIND_OP_TYPE_MASK) ==
		DRM_PANTHOR_VM_BIND_OP_TYPE_MAP_USERPTR)
		return panthor_vm_userptr_map(file, vm, op);

	ret = panthor_vm_bind_prepare_op_ctx(file, vm, op, &op_ctx);
	if (ret)
		return ret;

	ret = panthor_vm_exec_op(vm, &op_ctx, false);
	panthor_vm_cleanup_op_ctx(&op_ctx, vm);

	return ret;
}

/**
 * panthor_vm_map_bo_range() - Map a GEM object range to a VM
 * @vm: VM to map the GEM to.
 * @bo: GEM object to map.
 * @offset: Offset in the GEM object.
 * @size: Size to map.
 * @va: Virtual address to map the object to.
 * @flags: Combination of drm_panthor_vm_bind_op_flags flags.
 * Only map-related flags are valid.
 *
 * Internal use only. For userspace requests, use
 * panthor_vm_bind_exec_sync_op() instead.
 *
 * Return: 0 on success, a negative error code otherwise.
 */
int panthor_vm_map_bo_range(struct panthor_vm *vm, struct panthor_gem_object *bo,
				u64 offset, u64 size, u64 va, u64 flags)
{
	struct panthor_vm_op_ctx op_ctx;
	int ret;

	ret = panthor_vm_prepare_map_op_ctx(&op_ctx, vm, bo, offset, size, va, flags);
	if (ret)
		return ret;

	ret = panthor_vm_exec_op(vm, &op_ctx, false);
	panthor_vm_cleanup_op_ctx(&op_ctx, vm);

	return ret;
}

/**
 * panthor_vm_unmap_range() - Unmap a portion of the VA space
 * @vm: VM to unmap the region from.
 * @va: Virtual address to unmap. Must be 4k aligned.
 * @size: Size of the region to unmap. Must be 4k aligned.
 *
 * Internal use only. For userspace requests, use
 * panthor_vm_bind_exec_sync_op() instead.
 *
 * Return: 0 on success, a negative error code otherwise.
 */
int panthor_vm_unmap_range(struct panthor_vm *vm, u64 va, u64 size)
{
	struct panthor_vm_op_ctx op_ctx;
	int ret;

	ret = panthor_vm_prepare_unmap_op_ctx(&op_ctx, vm, va, size);
	if (ret)
		return ret;

	ret = panthor_vm_exec_op(vm, &op_ctx, false);
	panthor_vm_cleanup_op_ctx(&op_ctx, vm);

	return ret;
}

static bool can_swap(void)
{
	return get_nr_swap_pages() > 0;
}

static unsigned long vm_reclaim_pages_count(struct panthor_vm *vm)
{
	unsigned long count = 0;

	mutex_lock(&vm->heaps.lock);
	if (vm->heaps.pool)
		count = panthor_heap_pool_get_unused_pages(vm->heaps.pool);
	mutex_unlock(&vm->heaps.lock);

	count += vm->reclaim.lru_purgeable.count;

	if (can_swap())
		count += vm->reclaim.lru.count;

	return count;
}

static unsigned long vm_purge_priv_bos(struct panthor_vm *vm,
					   unsigned long nr_to_free, unsigned long *remaining)
{
	unsigned long freed_pages = 0;

	mutex_lock(&vm->heaps.lock);
	if (vm->heaps.pool)
		freed_pages = panthor_heap_pool_free_unused_pages(vm->heaps.pool);
	mutex_unlock(&vm->heaps.lock);

	if (freed_pages >= nr_to_free)
		return freed_pages;

	freed_pages += drm_gem_lru_scan(&vm->reclaim.lru_purgeable,
					nr_to_free - freed_pages,
					remaining,
					panthor_gem_try_evict, NULL);

	return freed_pages;
}

static unsigned long vm_evict_priv_bos(struct panthor_vm *vm,
					   unsigned long nr_to_free, unsigned long *remaining)
{
	if (!can_swap())
		return 0;

	return drm_gem_lru_scan(&vm->reclaim.lru,
				nr_to_free,
				remaining,
				panthor_gem_try_evict, NULL);
}

void panthor_vm_disconnect_lock(struct panthor_vm *vm)
{
	mutex_lock(&vm->disconnect_lock);
}

void panthor_vm_disconnect_unlock(struct panthor_vm *vm)
{
	mutex_unlock(&vm->disconnect_lock);
}

unsigned long panthor_vm_reclaim_pages_count(struct panthor_device *ptdev)
{
	struct panthor_vm *vm;
	unsigned long count = 0;

	guard(mutex)(&ptdev->mmu->vm.lock);
	list_for_each_entry(vm, &ptdev->mmu->vm.list, node) {
		if (panthor_sched_is_vm_groups_empty(&vm->groups_list))
			count += vm_reclaim_pages_count(vm);
	}

	return count;
}

unsigned long panthor_vm_reclaim_priv_bos(struct panthor_device *ptdev,
					  unsigned long nr_to_free,
					  unsigned long *remaining,
					  u64 min_empty_time)
{
	struct panthor_vm *vm;
	unsigned long freed = 0;

	guard(mutex)(&ptdev->mmu->vm.lock);

	for (int pass = 1; pass <= 2; pass++) {
		list_for_each_entry(vm, &ptdev->mmu->vm.list, node) {
			/* Skip VMs that are active on GPU in the first pass */
			if ((pass == 1) && panthor_vm_jasid(vm) >= 0)
				continue;
			/* Skip inactive VMs in the 2nd pass */
			if ((pass == 2) && panthor_vm_jasid(vm) < 0)
				continue;
			scoped_guard(mutex_try, &vm->disconnect_lock) {
				if (panthor_sched_disconnect_empty_vm_groups(&vm->groups_list,
										 min_empty_time)) {
					freed += vm_purge_priv_bos(vm, nr_to_free, remaining);
					if (freed >= nr_to_free)
						return freed;
				}
			}
		}
	}

	for (int pass = 1; pass <= 2; pass++) {
		list_for_each_entry(vm, &ptdev->mmu->vm.list, node) {
			/* Skip VMs that are active on GPU in the first pass */
			if ((pass == 1) && panthor_vm_jasid(vm) >= 0)
				continue;
			/* Skip inactive VMs in the 2nd pass */
			if ((pass == 2) && panthor_vm_jasid(vm) < 0)
				continue;
			scoped_guard(mutex_try, &vm->disconnect_lock) {
				if (panthor_sched_disconnect_empty_vm_groups(&vm->groups_list,
										 min_empty_time)) {
					freed += vm_evict_priv_bos(vm, nr_to_free, remaining);
					if (freed >= nr_to_free)
						return freed;
				}
			}
		}
	}

	return freed;
}

int panthor_vm_validate(struct panthor_vm *vm)
{
	int ret;

	lockdep_assert_held(&vm->disconnect_lock);

	dma_resv_lock(panthor_vm_resv(vm), NULL);
	ret = drm_gpuvm_validate(&vm->base, NULL);
	dma_resv_unlock(panthor_vm_resv(vm));

	return ret;
}

void panthor_vm_add_group_to_list(struct panthor_vm *vm, struct list_head *group_node)
{
	if (drm_WARN_ON(&vm->ptdev->base, !list_empty(group_node)))
		return;

	list_add(group_node, &vm->groups_list);
}

void panthor_vm_remove_group_from_list(struct panthor_vm *vm, struct list_head *group_node)
{
	if (list_empty(group_node))
		return;

	if (drm_WARN_ON(&vm->ptdev->base, list_empty(&vm->groups_list)))
		return;

	list_del_init(group_node);
}

void panthor_vm_unlink_purged_kbo(struct panthor_kernel_bo *kbo)
{
	if (kbo == NULL)
		return;

	if (kbo->va_node == NULL) {
		drm_err(&kbo->ptdev->base, "Accessing GPU VA of unbound kernel BO\n");
		return;
	}
	struct panthor_vm *vm = to_panthor_bo(kbo->obj)->exclusive_vm;

	struct drm_gpuva *gpuva = drm_gpuva_find(&vm->base,
						 panthor_kernel_bo_gpuva(kbo),
						 kbo->obj->size);
	struct panthor_vma *vma = container_of(gpuva, struct panthor_vma, base);

	mutex_lock(&vm->op_lock);
	drm_gpuva_remove(gpuva);
	mutex_unlock(&vm->op_lock);

	dma_resv_lock(drm_gpuvm_resv(&vm->base), NULL);
	mutex_lock(&kbo->obj->gpuva.lock);
	drm_gpuva_unlink(&vma->base);
	mutex_unlock(&kbo->obj->gpuva.lock);
	dma_resv_unlock(drm_gpuvm_resv(&vm->base));

	trace_panthor_mem_bo_unbind(vm->ptdev,
					panthor_vm_client_id(vm),
					vm,
					to_panthor_bo(kbo->obj),
					vma->base.va.addr,
					vma->base.va.range);

	kfree(vma);

	panthor_vm_free_va(vm, kbo->va_node);
	kfree(kbo->va_node);
}

/**
 * panthor_vm_prepare_mapped_bos_resvs() - Prepare resvs on VM BOs.
 * @exec: Locking/preparation context.
 * @vm: VM targeted by the GPU job.
 * @slot_count: Number of slots to reserve.
 *
 * GPU jobs assume all BOs bound to the VM at the time the job is submitted
 * are available when the job is executed. In order to guarantee that, we
 * need to reserve a slot on all BOs mapped to a VM and update this slot with
 * the job fence after its submission.
 *
 * Return: 0 on success, a negative error code otherwise.
 */
int panthor_vm_prepare_mapped_bos_resvs(struct drm_exec *exec, struct panthor_vm *vm,
					u32 slot_count)
{
	int ret;

	/* Acquire the VM lock and reserve a slot for this GPU job. */
	ret = drm_gpuvm_prepare_vm(&vm->base, exec, slot_count);
	if (ret)
		return ret;

	ret = drm_gpuvm_prepare_objects(&vm->base, exec, slot_count);
	if (ret)
		return ret;

	if (panthor_hw_has_feature(vm->ptdev, PANTHOR_HW_FEATURE_FW_SCHED))
		return 0;
	else
		return drm_gpuvm_validate(&vm->base, exec);
}

unsigned long
panthor_mmu_reclaim_priv_bos(struct panthor_device *ptdev,
				 unsigned int nr_to_scan, unsigned long *remaining,
				 bool (*shrink)(struct drm_gem_object *,
						struct ww_acquire_ctx *))
{
	unsigned long freed = 0;
	LIST_HEAD(remaining_vms);
	LIST_HEAD(vms);

	mutex_lock(&ptdev->reclaim.lock);
	list_splice_init(&ptdev->reclaim.vms, &vms);

	while (freed < nr_to_scan) {
		struct panthor_vm *vm;

		vm = list_first_entry_or_null(&vms, typeof(*vm),
						  reclaim.lru_node);
		if (!vm)
			break;

		if (!kref_get_unless_zero(&vm->base.kref)) {
			list_del_init(&vm->reclaim.lru_node);
			continue;
		}

		mutex_unlock(&ptdev->reclaim.lock);

		freed += drm_gem_lru_scan(&vm->reclaim.lru, nr_to_scan - freed,
					  remaining, shrink, NULL);

		mutex_lock(&ptdev->reclaim.lock);

		/* If the VM is still in the temporary list, remove it so we
		 * can proceed with the next VM.
		 */
		if (vm == list_first_entry_or_null(&vms, typeof(*vm), reclaim.lru_node)) {
			list_del_init(&vm->reclaim.lru_node);

			/* Keep the VM around if there are still things to
			 * reclaim, so we can preserve the LRU order when
			 * re-inserting in ptdev->reclaim.vms at the end.
			 */
			if (vm->reclaim.lru.count > 0)
				list_add_tail(&vm->reclaim.lru_node, &remaining_vms);
		}

		mutex_unlock(&ptdev->reclaim.lock);

		panthor_vm_put(vm);

		mutex_lock(&ptdev->reclaim.lock);
	}

	/* Re-insert VMs with remaining data to reclaim at the beginning of
	 * the LRU. Note that any activeness change on the VM that happened
	 * while we were reclaiming would have moved the VM out of our
	 * temporary [remaining_]vms list, meaning anything we re-insert here
	 * preserves the LRU order.
	 */
	list_splice_tail(&vms, &remaining_vms);
	list_splice(&remaining_vms, &ptdev->reclaim.vms);
	mutex_unlock(&ptdev->reclaim.lock);

	return freed;
}

static void insert_sync_bo_in_list(struct panthor_vm *vm,
				   struct panthor_sync_obj_bo *new_sync_bo)
{
	struct panthor_sync_obj_bo *sync_bo;

	if (list_empty(&vm->sync_bos_list)) {
		list_add_tail(&new_sync_bo->node, &vm->sync_bos_list);
		return;
	}

	list_for_each_entry(sync_bo, &vm->sync_bos_list, node) {
		if (sync_bo->offset_node.start > new_sync_bo->offset_node.start)
			break;
	}

	list_add_tail(&new_sync_bo->node, &sync_bo->node);
}

static int allocate_gpu_va_for_sync_buf_arr_elem(struct panthor_vm *vm,
						 u32 sync_buf_arr_elem_idx)
{
	struct panthor_device *ptdev = vm->ptdev;
	struct panthor_vm *fw_vm = panthor_fw_vm(ptdev);
	struct drm_mm_node *sync_gpu_va_node =
		kzalloc(sizeof(*sync_gpu_va_node), GFP_KERNEL);
	u64 range_start = SZ_4G;
	u64 range_end = (48 * SZ_1T) - 1;
	u32 elem_size = (1 << sync_buf_arr_elem_idx) * SZ_16K;
	int ret;

	mutex_lock(&fw_vm->mm_lock);
	ret = drm_mm_insert_node_in_range(&fw_vm->mm, sync_gpu_va_node, elem_size,
					  SZ_4K,  0,
					  range_start, range_end,
					  DRM_MM_INSERT_BEST);
	mutex_unlock(&fw_vm->mm_lock);

	vm->sync_gpu_va_node[sync_buf_arr_elem_idx] = sync_gpu_va_node;
	vm->sync_buf_arr_num_elems_in_use++;
	panthor_fw_update_sync_buf_entry_in_ctx_input_iface(ptdev, vm->ctx_input_kbo,
				sync_buf_arr_elem_idx, sync_gpu_va_node->start);
	return ret;
}

static int get_sync_buf_idx(u64 offset)
{
	int idx = fls64((offset / SZ_16K) + 1) - 1;

	if (idx >= NUM_SYNC_NODES)
		return -EINVAL;

	return idx;
}

static u64 offset_within_sync_buf_array_elem(int idx, u64 offset)
{
	const u64 array_element_offset = ((1UL << idx) - 1) * SZ_16K;

	return offset - array_element_offset;
}

static u64 get_sync_page_gpu_va(struct panthor_vm *vm, u64 offset)
{
	u64 va_offset;
	int idx = get_sync_buf_idx(offset);

	if (idx == -EINVAL) {
		drm_err(&vm->ptdev->base, "Offset 0x%llx out of range for sync buffer!", offset);
		return 0;
	}

	if (!vm->sync_gpu_va_node[idx])
		allocate_gpu_va_for_sync_buf_arr_elem(vm, idx);

	va_offset = offset_within_sync_buf_array_elem(idx, offset);

	return vm->sync_gpu_va_node[idx]->start + va_offset;
}

static u64 panthor_vm_get_sync_bo_gpu_va_locked(struct panthor_vm *vm, u64 offset)
{
	u64 va_offset;
	int idx = get_sync_buf_idx(offset);

	lockdep_assert_held(&vm->sync_lock);

	if (idx == -EINVAL) {
		drm_err(&vm->ptdev->base, "Offset 0x%llx out of range for sync buffer!", offset);
		return 0;
	}

	if (!vm->sync_gpu_va_node[idx])
		return 0;

	va_offset = offset_within_sync_buf_array_elem(idx, offset);

	return vm->sync_gpu_va_node[idx]->start + va_offset;
}

/**
 * panthor_vm_get_sync_bo_gpu_va() - Get GPU VA of sync BO located at offset
 * @vm: VM to acquire the GPU VA from.
 * @offset: Offset of sync BO in the VM
 *
 * Return: GPU VA of the requested sync BO offset.
 */
u64 panthor_vm_get_sync_bo_gpu_va(struct panthor_vm *vm, u64 offset)
{
	guard(mutex)(&vm->sync_lock);
	return panthor_vm_get_sync_bo_gpu_va_locked(vm, offset);
}

/**
 * panthor_vm_map_sync_bo() - Map sync BO in FW VM space.
 * @vm: VM where the sync BO is located.
 * @sync_bo: Sync BO to map into FW VM.
 *
 * Return: 0 on success, a negative error code otherwise.
 */
int panthor_vm_map_sync_bo(struct panthor_vm *vm,
			   struct panthor_sync_obj_bo *sync_bo)
{
	struct panthor_device *ptdev = vm->ptdev;
	struct panthor_vm *fw_vm = panthor_fw_vm(ptdev);
	u32 num_pages = sync_bo->obj->size >> PAGE_SHIFT;
	u64 gpu_va, next_sync_bo_offset, next_sync_bo_offset_aligned;
	int ret;

	guard(mutex)(&vm->sync_lock);

	ret = drm_mm_insert_node_in_range(&vm->sync_offset_mm,
					  &sync_bo->offset_node,
					  sync_bo->obj->size, PAGE_SIZE, 0,
					  0, U64_MAX, DRM_MM_INSERT_LOW);
	if (ret)
		return ret;

	for (int i = 0; i < num_pages; i++) {
		gpu_va = get_sync_page_gpu_va(vm, sync_bo->offset_node.start + (i * PAGE_SIZE));
		drm_WARN_ON_ONCE(&ptdev->base, !gpu_va);
		ret = panthor_vm_map_bo_range(fw_vm, to_panthor_bo(sync_bo->obj),
							 i * PAGE_SIZE, PAGE_SIZE,
							 gpu_va,
							 DRM_PANTHOR_VM_BIND_OP_MAP_NOEXEC |
							 DRM_PANTHOR_VM_BIND_OP_MAP_UNCACHED |
							 DRM_PANTHOR_VM_BIND_OP_MAP_COHERENT);
		if (ret) {
			drm_warn(&ptdev->base, "Failed to map sync_bo at gpu_va %llx", gpu_va);
			while (i-- > 0) {
				gpu_va = get_sync_page_gpu_va(vm,
						sync_bo->offset_node.start + (i * PAGE_SIZE));
				panthor_vm_map_bo_range(fw_vm,
						to_panthor_bo(vm->dummy_sync_kbo->obj),
						0, PAGE_SIZE,
						gpu_va,
						DRM_PANTHOR_VM_BIND_OP_MAP_NOEXEC |
						DRM_PANTHOR_VM_BIND_OP_MAP_UNCACHED |
						DRM_PANTHOR_VM_BIND_OP_MAP_COHERENT);
			}
			drm_mm_remove_node(&sync_bo->offset_node);
			return ret;
		}
	}

	insert_sync_bo_in_list(vm, sync_bo);

	if (sync_bo != list_last_entry(&vm->sync_bos_list, typeof(*sync_bo), node))
		return 0;

	next_sync_bo_offset = sync_bo->offset_node.start + (num_pages * PAGE_SIZE);
	next_sync_bo_offset_aligned = (next_sync_bo_offset + SZ_16K - 1) & ~(SZ_16K - 1);

	if (next_sync_bo_offset_aligned <= (vm->sync_buf_pages_cnt * SZ_16K))
		return 0;

	vm->sync_buf_pages_cnt = next_sync_bo_offset_aligned / SZ_16K;
	panthor_fw_update_sync_pages_cnt_in_ctx_input_iface(ptdev, vm->ctx_input_kbo,
								vm->sync_buf_pages_cnt);

	/* Check if dummy page mapping is needed */
	if (next_sync_bo_offset != next_sync_bo_offset_aligned) {
		if (drm_WARN_ON(&ptdev->base, PAGE_SIZE != SZ_4K))
			return 0;

		/* Check if dummy page mapping was already done by previous sync BO */
		struct panthor_sync_obj_bo *prev_sync_bo = list_is_singular(&vm->sync_bos_list) ?
							   NULL : list_prev_entry(sync_bo, node);

		if (prev_sync_bo) {
			u64 prev_sync_bo_offset_end =
				prev_sync_bo->offset_node.start + prev_sync_bo->offset_node.size;

			if (drm_WARN_ON(&ptdev->base,
					(prev_sync_bo_offset_end & ~(SZ_16K - 1)) ==
					(next_sync_bo_offset_aligned & ~(SZ_16K - 1))))
				return 0;
		}

		while (next_sync_bo_offset != next_sync_bo_offset_aligned) {
			gpu_va = panthor_vm_get_sync_bo_gpu_va_locked(vm, next_sync_bo_offset);
			drm_WARN_ON_ONCE(&ptdev->base, !gpu_va);
			ret = panthor_vm_map_bo_range(fw_vm,
					to_panthor_bo(vm->dummy_sync_kbo->obj),
					0, PAGE_SIZE,
					gpu_va,
					DRM_PANTHOR_VM_BIND_OP_MAP_NOEXEC |
					DRM_PANTHOR_VM_BIND_OP_MAP_UNCACHED |
					DRM_PANTHOR_VM_BIND_OP_MAP_COHERENT);
			if (ret) {
				drm_warn(&ptdev->base,
						"Failed to map dummy sync page at gpu_va %llx",
						gpu_va);
				/* TBD handle error */
				return ret;
			}
			next_sync_bo_offset += PAGE_SIZE;
		}
	}

	return 0;
}

/**
 * panthor_vm_unmap_sync_bo() - Unmap sync BO from FW VM space.
 * @vm: VM where the sync BO is located.
 * @sync_bo: Sync BO to unmap from FW VM.
 */
void panthor_vm_unmap_sync_bo(struct panthor_vm *vm,
				  struct panthor_sync_obj_bo *sync_bo)
{
	struct panthor_device *ptdev = vm->ptdev;
	struct panthor_vm *fw_vm = panthor_fw_vm(ptdev);
	u32 num_pages = sync_bo->obj->size >> PAGE_SHIFT;
	u64 gpu_va;

	guard(mutex)(&vm->sync_lock);

	for (int i = 0; i < num_pages; i++) {
		gpu_va = panthor_vm_get_sync_bo_gpu_va_locked(vm,
				sync_bo->offset_node.start + (i * PAGE_SIZE));
		drm_WARN_ON_ONCE(&ptdev->base, !gpu_va);
		panthor_vm_map_bo_range(fw_vm, to_panthor_bo(vm->dummy_sync_kbo->obj),
						   0, PAGE_SIZE,
						   gpu_va,
						   DRM_PANTHOR_VM_BIND_OP_MAP_NOEXEC |
						   DRM_PANTHOR_VM_BIND_OP_MAP_UNCACHED |
						   DRM_PANTHOR_VM_BIND_OP_MAP_COHERENT);
	}

	drm_mm_remove_node(&sync_bo->offset_node);
	list_del_init(&sync_bo->node);
}

static void vm_cleanup_unused_sync_buf_array_elems(struct panthor_vm *vm)
{
	struct panthor_device *ptdev = vm->ptdev;
	struct panthor_vm *fw_vm = panthor_fw_vm(ptdev);
	struct panthor_sync_obj_bo *last_sync_bo;
	u64 next_sync_bo_offset = 0;

	guard(mutex)(&vm->sync_lock);

	last_sync_bo = !list_empty(&vm->sync_bos_list) ?
		list_last_entry(&vm->sync_bos_list, typeof(struct panthor_sync_obj_bo), node) :
		NULL;
	if (last_sync_bo) {
		next_sync_bo_offset = last_sync_bo->offset_node.start +
					  last_sync_bo->offset_node.size;
	}

	u32 sync_buf_arr_elem_idx = fls((next_sync_bo_offset / SZ_16K) + 1) - 1;
	u32 sync_buf_arr_num_elems_in_use = vm->sync_buf_arr_num_elems_in_use;

	for (int i = sync_buf_arr_num_elems_in_use - 1; i > (int)sync_buf_arr_elem_idx; i--) {
		u32 array_element_offset_in_pages = (1UL << i) - 1;
		u32 elem_size = (1UL << i) * SZ_16K;

		drm_WARN_ON_ONCE(&ptdev->base, elem_size != vm->sync_gpu_va_node[i]->size);

		vm->sync_buf_pages_cnt = array_element_offset_in_pages;
		panthor_fw_update_sync_pages_cnt_in_ctx_input_iface(ptdev, vm->ctx_input_kbo,
									vm->sync_buf_pages_cnt);

		/* Send SAMPLE_SYNC_BLK_CNT command to the FW */
		panthor_sched_send_sample_sync_blk_cnt(&vm->groups_list);

		panthor_vm_unmap_range(fw_vm,
					   vm->sync_gpu_va_node[i]->start,
					   vm->sync_gpu_va_node[i]->size);
		panthor_vm_free_va(fw_vm, vm->sync_gpu_va_node[i]);
		kfree(vm->sync_gpu_va_node[i]);
		vm->sync_gpu_va_node[i] = NULL;
		vm->sync_buf_arr_num_elems_in_use--;
		panthor_fw_update_sync_buf_entry_in_ctx_input_iface(ptdev, vm->ctx_input_kbo, i, 0);
	}

	if (next_sync_bo_offset != (vm->sync_buf_pages_cnt * SZ_16K)) {
		u64 next_sync_bo_offset_aligned =
			(next_sync_bo_offset + SZ_16K - 1) & ~(SZ_16K - 1);
		u32 sync_pages_to_unmap =
			vm->sync_buf_pages_cnt - (next_sync_bo_offset_aligned / SZ_16K);
		u32 elem_size_in_sync_pages = (1UL << sync_buf_arr_elem_idx);
		u64 array_element_offset, offset_within_elem;

		if (!sync_pages_to_unmap)
			return;

		vm->sync_buf_pages_cnt -= sync_pages_to_unmap;
		panthor_fw_update_sync_pages_cnt_in_ctx_input_iface(ptdev, vm->ctx_input_kbo,
									vm->sync_buf_pages_cnt);

		/* Send SAMPLE_SYNC_BLK_CNT command to the FW */
		panthor_sched_send_sample_sync_blk_cnt(&vm->groups_list);

		array_element_offset = ((1UL << sync_buf_arr_elem_idx) - 1) * SZ_16K;
		offset_within_elem = next_sync_bo_offset_aligned - array_element_offset;
		panthor_vm_unmap_range(fw_vm,
				vm->sync_gpu_va_node[sync_buf_arr_elem_idx]->start +
				offset_within_elem,
				sync_pages_to_unmap * SZ_16K);

		if (sync_pages_to_unmap == elem_size_in_sync_pages) {
			panthor_vm_free_va(fw_vm, vm->sync_gpu_va_node[sync_buf_arr_elem_idx]);
			kfree(vm->sync_gpu_va_node[sync_buf_arr_elem_idx]);
			vm->sync_gpu_va_node[sync_buf_arr_elem_idx] = NULL;
			vm->sync_buf_arr_num_elems_in_use--;
			panthor_fw_update_sync_buf_entry_in_ctx_input_iface(ptdev,
						vm->ctx_input_kbo, sync_buf_arr_elem_idx, 0);
		}
	}
}

void panthor_vm_cleanup_unused_sync_buf_array_elems(struct panthor_device *ptdev)
{
	struct drm_device *dev = &ptdev->base;
	struct drm_file *file;

	/* To avoid circular lock dependency between 'mmu->vm.lock' and
	 * 'vm->sync_lock`, via the shrinker callback, 'dev->filelist' and
	 * 'pfile->vms' are used to loop through the VMs instead of using
	 * 'mmu->vm.list'.
	 */
	guard(mutex)(&dev->filelist_mutex);
	list_for_each_entry(file, &dev->filelist, lhead) {
		struct panthor_file *pfile = file->driver_priv;
		struct panthor_vm_pool *pool = pfile->vms;
		struct panthor_vm *vm;
		unsigned long i;

		xa_lock(&pool->xa);
		xa_for_each_marked(&pool->xa, i, vm, VM_REGISTERED) {
			panthor_vm_get(vm);
			xa_unlock(&pool->xa);

			if (vm != panthor_fw_vm(ptdev))
				vm_cleanup_unused_sync_buf_array_elems(vm);

			panthor_vm_put(vm);
			xa_lock(&pool->xa);
		}
		xa_unlock(&pool->xa);
	}
}

/**
 * panthor_mmu_unplug() - Unplug the MMU logic
 * @ptdev: Device.
 *
 * No access to the MMU regs should be done after this function is called.
 * We suspend the IRQ and disable all VMs to guarantee that.
 */
void panthor_mmu_unplug(struct panthor_device *ptdev)
{
	if (!IS_ENABLED(CONFIG_PM) || pm_runtime_active(ptdev->base.dev))
		panthor_mmu_irq_suspend(&ptdev->mmu->irq);

	mutex_lock(&ptdev->mmu->as.slots_lock);
	for (u32 i = 0; i < ARRAY_SIZE(ptdev->mmu->as.slots); i++) {
		struct panthor_vm *vm = ptdev->mmu->as.slots[i].vm;

		if (vm) {
			drm_WARN_ON(&ptdev->base, panthor_mmu_as_disable(ptdev, i));
			panthor_vm_release_as_locked(vm);
		}
	}
	mutex_unlock(&ptdev->mmu->as.slots_lock);

	idr_destroy(&ptdev->mmu->vm.as_idr);
}

static void panthor_mmu_release_wq(struct drm_device *ddev, void *res)
{
	destroy_workqueue(res);
}

/**
 * panthor_mmu_init() - Initialize the MMU logic.
 * @ptdev: Device.
 *
 * Return: 0 on success, a negative error code otherwise.
 */
int panthor_mmu_init(struct panthor_device *ptdev)
{
	struct panthor_mmu *mmu;
	int ret, irq;

	mmu = drmm_kzalloc(&ptdev->base, sizeof(*mmu), GFP_KERNEL);
	if (!mmu)
		return -ENOMEM;

	INIT_LIST_HEAD(&mmu->as.lru_list);
	ret = drmm_mutex_init(&ptdev->base, &mmu->as.slots_lock);
	if (ret)
		return ret;

	INIT_LIST_HEAD(&mmu->vm.list);
	ret = drmm_mutex_init(&ptdev->base, &mmu->vm.lock);
	if (ret)
		return ret;

	idr_init(&mmu->vm.as_idr);
	ptdev->mmu = mmu;

	irq = platform_get_irq_byname(to_platform_device(ptdev->base.dev),
					  ptdev->hw->map.mmu_irq.name);
	if (irq <= 0)
		return -ENODEV;

	ret = panthor_request_mmu_irq(ptdev, &mmu->irq, irq,
					  panthor_mmu_fault_mask(ptdev, ~0));
	if (ret)
		return ret;

	mmu->vm.wq = alloc_workqueue("panthor-vm-bind", WQ_UNBOUND, 0);
	if (!mmu->vm.wq)
		return -ENOMEM;

	return drmm_add_action_or_reset(&ptdev->base, panthor_mmu_release_wq, mmu->vm.wq);
}

#ifdef CONFIG_DEBUG_FS
static int show_vm_gpuvas(struct panthor_vm *vm, struct seq_file *m)
{
	int ret;

	mutex_lock(&vm->op_lock);
	ret = drm_debugfs_gpuva_info(m, &vm->base);
	mutex_unlock(&vm->op_lock);

	return ret;
}

static int show_each_vm(struct seq_file *m, void *arg)
{
	struct drm_info_node *node = (struct drm_info_node *)m->private;
	struct drm_device *ddev = node->minor->dev;
	struct panthor_device *ptdev = container_of(ddev, struct panthor_device, base);
	int (*show)(struct panthor_vm *, struct seq_file *) = node->info_ent->data;
	struct panthor_vm *vm;
	int ret = 0;

	mutex_lock(&ptdev->mmu->vm.lock);
	list_for_each_entry(vm, &ptdev->mmu->vm.list, node) {
		ret = show(vm, m);
		if (ret < 0)
			break;

		seq_puts(m, "\n");
	}
	mutex_unlock(&ptdev->mmu->vm.lock);

	return ret;
}

static struct drm_info_list panthor_mmu_debugfs_list[] = {
	DRM_DEBUGFS_GPUVA_INFO(show_each_vm, show_vm_gpuvas),
};

/**
 * panthor_mmu_debugfs_init() - Initialize MMU debugfs entries
 * @minor: Minor.
 */
void panthor_mmu_debugfs_init(struct drm_minor *minor)
{
	drm_debugfs_create_files(panthor_mmu_debugfs_list,
				 ARRAY_SIZE(panthor_mmu_debugfs_list),
				 minor->debugfs_root, minor);
}
#endif /* CONFIG_DEBUG_FS */

/**
 * panthor_mmu_pt_cache_init() - Initialize the page table cache.
 *
 * Return: 0 on success, a negative error code otherwise.
 */
int panthor_mmu_pt_cache_init(void)
{
	pt_cache = kmem_cache_create("panthor-mmu-pt", SZ_4K, SZ_4K, 0, NULL);
	if (!pt_cache)
		return -ENOMEM;

	return 0;
}

/**
 * panthor_mmu_pt_cache_fini() - Destroy the page table cache.
 */
void panthor_mmu_pt_cache_fini(void)
{
	kmem_cache_destroy(pt_cache);
}

struct panthor_vm_fault *panthor_vm_get_fault(struct panthor_vm *vm)
{
	if (!vm)
		return NULL;

	return &vm->fault;
}

#if IS_ENABLED(CONFIG_DRM_PANTHOR_KUNIT_TEST)
#include "tests/mocks/panthor_mock_mmu.c"
#endif
