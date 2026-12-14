// SPDX-License-Identifier: GPL-2.0 or MIT
/* Copyright 2023 Collabora ltd. */
/* Copyright 2025 ARM Limited. All rights reserved. */

#ifdef CONFIG_ARM_ARCH_TIMER
#include <asm/arch_timer.h>
#endif

#include <linux/clk.h>
#include <linux/debugfs.h>
#include <linux/vmalloc.h>
#include <linux/dma-mapping.h>
#include <linux/firmware.h>
#include <linux/iopoll.h>
#include <linux/iosys-map.h>
#include <linux/mutex.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>

#include <kunit/static_stub.h>

#include <drm/drm_drv.h>
#include <drm/drm_managed.h>

#include "panthor_device.h"
#include "panthor_fw.h"
#include "panthor_fw_common.h"
#include "csf/panthor_fw.h"
#include "am/panthor_fw.h"
#include "panthor_gem.h"
#include "panthor_gpu.h"
#include "panthor_gpu_metrics.h"
#include "panthor_hw.h"
#include "panthor_mmu.h"
#include "panthor_perf.h"
#include "panthor_props.h"
#include "panthor_regs.h"
#include "panthor_sched.h"
#include "panthor_trace.h"
#if IS_ENABLED(CONFIG_MALI_MTK_CORE_MASK_SET)
#include <platform/mtk_platform_common/mtk_platform_dvfs.h>
#endif /* CONFIG_MALI_MTK_CORE_MASK_SET */

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
#include <platform/mtk_platform_common/mtk_platform_logbuffer.h>
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER_REDIRECT)
#include <platform/mtk_platform_common/mtk_platform_logbuffer_redirect.h>
#endif /* CONFIG_MALI_MTK_LOG_BUFFER_REDIRECT */

#if IS_ENABLED(CONFIG_MALI_MTK_ADAPTIVE_POWER_POLICY)
#include <linux/version.h>
#include <ged_dvfs.h>
#include <ged_notify_sw_vsync.h>
#define API_BOOST_IDLE_TIME_NS 25000000
#endif /* CONFIG_MALI_MTK_ADAPTIVE_POWER_POLICY */

#if IS_ENABLED(CONFIG_MALI_MTK_MBRAIN_SUPPORT)
#include <ged_mali_event.h>
#include <platform/mtk_platform_common/mtk_platform_mali_event.h>
#endif /* CONFIG_MALI_MTK_MBRAIN_SUPPORT */

#if IS_ENABLED(CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG)
#include "panthor_trace.h"
#include "panthor_fw_csffw_tl_ds.h"
#endif /* CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG */
#if IS_ENABLED(CONFIG_MALI_MTK_FW_LOG_ENABLE)
static bool panthor_fw_log_enable = true;
#else
static bool panthor_fw_log_enable;
#endif /* CONFIG_MALI_MTK_FW_LOG_ENABLE */
module_param(panthor_fw_log_enable, bool, 0444);
MODULE_PARM_DESC(panthor_fw_log_enable, "Enable firmware logging");

/* Default value of 1 */
static bool yield_now_enabled = true;
module_param(yield_now_enabled, bool, 0444);
MODULE_PARM_DESC(yield_now_enabled, "Enable YIELD_NOW/YIELD_IDLE support");

#define CSF_FW_NAME "mali_csffw.bin"

#define PING_INTERVAL_MS			12000
#ifdef CONFIG_DRM_PANTHOR_FW_BOOT_TIMEOUT_MS
#define FW_BOOT_TIMEOUT_MS			CONFIG_DRM_PANTHOR_FW_BOOT_TIMEOUT_MS
#else
#define FW_BOOT_TIMEOUT_MS			2000
#endif
#ifdef CONFIG_DRM_PANTHOR_FW_STOP_TIMEOUT_US
#define FW_STOP_TIMEOUT_US			CONFIG_DRM_PANTHOR_FW_STOP_TIMEOUT_US
#else
#define FW_STOP_TIMEOUT_US			1000000
#endif
#ifdef CONFIG_DRM_PANTHOR_GPU_EXIT_PROTM_TIMEOUT_US
#define GPU_EXIT_PROTM_TIMEOUT_US		CONFIG_DRM_PANTHOR_GPU_EXIT_PROTM_TIMEOUT_US
#else
#define GPU_EXIT_PROTM_TIMEOUT_US		5000
#endif

/*
 * ARMv7 instruction: Branch with Link calls a subroutine at a PC-relative address.
 */
#define ARMV7_T1_BL_IMM_INSTR 0xd800f000

/*
 * ARMv7 instruction: Branch with Link calls a subroutine at a PC-relative address, maximum
 * negative jump offset.
 */
#define ARMV7_T1_BL_IMM_RANGE_MIN -16777216

/*
 * ARMv7 instruction: Branch with Link calls a subroutine at a PC-relative address, maximum
 * positive jump offset.
 */
#define ARMV7_T1_BL_IMM_RANGE_MAX 16777214

/*
 * ARMv7 instruction: Double NOP instructions.
 */
#define ARMV7_DOUBLE_NOP_INSTR 0xbf00bf00

/**
 * panthor_yield_enabled() - Check if firmware-based yield is enabled.
 * @ptdev: Device
 *
 * Returns true if the firmware-based yield feature is enabled for the current GPU.
 *
 * Return: true if enabled, false otherwise.
 */
bool panthor_yield_enabled(struct panthor_device *ptdev)
{
	if (!panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_YIELD))
		return false;

	return yield_now_enabled;
}

/**
 * panthor_fw_glb_iface_input_idle_timer_set_ns() - Set idle timer in nanoseconds.
 * @ptdev: Device
 * @value_ns: Timeout value in nanoseconds.
 *
 * Return: 0 on success, negative error code on failure.
 */
int panthor_fw_glb_iface_input_idle_timer_set_ns(struct panthor_device *ptdev,
						 u64 value_ns)
{
	if (!ptdev->fw->iface_ops->set_idle_timer_ns)
		return -EIO;

	return ptdev->fw->iface_ops->set_idle_timer_ns(ptdev, value_ns);
}

/**
 * panthor_fw_csf_version() - Get the CSF firmware version.
 * @ptdev: Device
 *
 * Return: CSF version as a 32-bit value.
 */
u32 panthor_fw_csf_version(struct panthor_device *ptdev)
{
	if (!ptdev->fw->iface_ops->get_csf_version)
		return -EIO;

	return ptdev->fw->iface_ops->get_csf_version(ptdev);
}

struct panthor_kernel_bo *
panthor_fw_alloc_ctx_priv_mem(struct panthor_device *ptdev)
{
	if (ptdev->fw->iface_ops->alloc_ctx_priv_mem)
		return ptdev->fw->iface_ops->alloc_ctx_priv_mem(ptdev);

	return NULL;
}

struct panthor_kernel_bo *
panthor_fw_alloc_ctx_input_mem(struct panthor_device *ptdev)
{
	if (ptdev->fw->iface_ops->alloc_ctx_input_mem)
		return ptdev->fw->iface_ops->alloc_ctx_input_mem(ptdev);

	return NULL;
}

void panthor_fw_update_sync_buf_entry_in_ctx_input_iface(struct panthor_device *ptdev,
			struct panthor_kernel_bo *ctx_input_kbo, u32 index, u64 val)
{
	if (ptdev->fw->iface_ops->update_sync_buf_entry_in_ctx_input_iface)
		return ptdev->fw->iface_ops->update_sync_buf_entry_in_ctx_input_iface(
							ctx_input_kbo, index, val);
}

void panthor_fw_update_sync_pages_cnt_in_ctx_input_iface(struct panthor_device *ptdev,
			struct panthor_kernel_bo *ctx_input_kbo, u32 count)
{
	if (ptdev->fw->iface_ops->update_sync_pages_cnt_in_ctx_input_iface)
		return ptdev->fw->iface_ops->update_sync_pages_cnt_in_ctx_input_iface(
							ctx_input_kbo, count);
}


static int panthor_fw_active_mcu_vm(struct panthor_device *ptdev, struct panthor_vm *vm)
{
	if (panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_FW_SCHED))
		return panthor_vm_active_with_jasid(vm, 0, false);
	else
		return panthor_vm_active(vm);
}

/**
 * panthor_fw_vm() - Get the MCU VM object.
 * @ptdev: Device
 *
 * Return: Pointer to the virtual memory object
 */
struct panthor_vm *panthor_fw_vm(struct panthor_device *ptdev)
{
	return ptdev->fw->vm;
}

static void panthor_fw_free_dummy_csg_priv_page(struct panthor_device *ptdev)
{
	panthor_kernel_bo_destroy(ptdev->fw->dummy_csg_priv_kbo);
	ptdev->fw->dummy_csg_priv_kbo = NULL;
}

static int panthor_fw_alloc_dummy_csg_priv_page(struct panthor_device *ptdev)
{
	if (ptdev->fw->dummy_csg_priv_kbo)
		return 0;

	ptdev->fw->dummy_csg_priv_kbo = panthor_kernel_bo_create(ptdev,
								 panthor_fw_vm(ptdev), PAGE_SIZE,
								 DRM_PANTHOR_BO_NO_MMAP,
								 DRM_PANTHOR_KBO_SKIP_GPU_MAP,
								 0, 0,
								 "csg_private_dummy_page");
	if (IS_ERR(ptdev->fw->dummy_csg_priv_kbo))
		return PTR_ERR(ptdev->fw->dummy_csg_priv_kbo);

	return 0;
}

static int panthor_fw_binary_iter_read(struct panthor_device *ptdev,
					   struct panthor_fw_binary_iter *iter,
					   void *out, size_t size)
{
	size_t new_offset = iter->offset + size;

	if (new_offset > iter->size || new_offset < iter->offset) {
		drm_err(&ptdev->base, "Firmware too small\n");
		return -EINVAL;
	}

	memcpy(out, iter->data + iter->offset, size);
	iter->offset = new_offset;
	return 0;
}

static int panthor_fw_binary_sub_iter_init(struct panthor_device *ptdev,
					   struct panthor_fw_binary_iter *iter,
					   struct panthor_fw_binary_iter *sub_iter,
					   size_t size)
{
	size_t new_offset = iter->offset + size;

	if (new_offset > iter->size || new_offset < iter->offset) {
		drm_err(&ptdev->base, "Firmware entry too long\n");
		return -EINVAL;
	}

	sub_iter->offset = 0;
	sub_iter->data = iter->data + iter->offset;
	sub_iter->size = size;
	iter->offset = new_offset;
	return 0;
}

static void panthor_fw_init_section_mem(struct panthor_device *ptdev,
					struct panthor_fw_section *section)
{
	struct panthor_fw_section_iface *iface;
	bool was_mapped;
	int ret;

	if (!section)
		return;

	if (!section->data)
		return;

	if (section->flags & CSF_FW_BINARY_IFACE_ENTRY_DYNAMIC)
		return;

	iface = (struct panthor_fw_section_iface *)(section->data);
	was_mapped = section->mem->kmap;
	if (!iface->data.size && !(section->flags & CSF_FW_BINARY_IFACE_ENTRY_ZERO))
		return;

	ret = panthor_kernel_bo_vmap(section->mem);
	if (drm_WARN(&ptdev->base, ret, "panthor_kernel_bo_vmap failed: %d", ret))
		return;

	memcpy(section->mem->kmap, iface->data.buf, iface->data.size);
	if (section->flags & CSF_FW_BINARY_IFACE_ENTRY_ZERO) {
		memset(section->mem->kmap + iface->data.size, 0,
			   panthor_kernel_bo_size(section->mem) - iface->data.size);
	}

	if (!was_mapped)
		panthor_kernel_bo_vunmap(section->mem);
}

static int panthor_fw_load_section_entry(struct panthor_device *ptdev,
					 const struct firmware *fw,
					 struct panthor_fw_binary_iter *iter,
					 u32 ehdr)
{
	ssize_t vm_pgsz = panthor_vm_page_size(ptdev->fw->vm);
	struct panthor_fw_binary_section_entry_hdr hdr;
	struct panthor_fw_section_iface *iface;
	struct panthor_fw_section *section;
	bool is_protm_section = false;
	int ret;

	ret = panthor_fw_binary_iter_read(ptdev, iter, &hdr, sizeof(hdr));
	if (ret)
		return ret;

	if (hdr.va.end == hdr.va.start) {
		drm_info(&ptdev->base, "Firmware contains 0 size section entry\n");
		return 0;
	}

	if (hdr.data.end < hdr.data.start) {
		drm_err(&ptdev->base, "Firmware corrupted, data.end < data.start (0x%x < 0x%x)\n",
			hdr.data.end, hdr.data.start);
		return -EINVAL;
	}

	if (hdr.va.end < hdr.va.start) {
		drm_err(&ptdev->base, "Firmware corrupted, hdr.va.end < hdr.va.start (0x%x < 0x%x)\n",
			hdr.va.end, hdr.va.start);
		return -EINVAL;
	}

	if (hdr.data.end > fw->size) {
		drm_err(&ptdev->base, "Firmware corrupted, file truncated? data_end=0x%x > fw size=0x%zx\n",
			hdr.data.end, fw->size);
		return -EINVAL;
	}

	if (!IS_ALIGNED(hdr.va.start, vm_pgsz) || !IS_ALIGNED(hdr.va.end, vm_pgsz)) {
		drm_err(&ptdev->base, "Firmware corrupted, virtual addresses not page aligned: 0x%x-0x%x\n",
			hdr.va.start, hdr.va.end);
		return -EINVAL;
	}

	if (panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_FW_SCHED)) {
		if (hdr.flags & ~CSF_FW_BINARY_IFACE_ENTRY_SUPPORTED_FLAGS_FW_SCHED) {
			drm_err(&ptdev->base,
				"Firmware contains interface with unsupported flags (0x%x)\n",
				hdr.flags);
			return -EINVAL;
		}
	} else {
		if (hdr.flags & ~CSF_FW_BINARY_IFACE_ENTRY_SUPPORTED_FLAGS) {
			drm_err(&ptdev->base,
				"Firmware contains interface with unsupported flags (0x%x)\n",
				hdr.flags);
			return -EINVAL;
		}
	}

	if ((hdr.flags & CSF_FW_BINARY_IFACE_ENTRY_PROT) && !ptdev->protm.heap) {
		drm_warn(&ptdev->base,
			 "Firmware protected mode entry not be supported, ignoring");

		return 0;
	} else if ((hdr.flags & CSF_FW_BINARY_IFACE_ENTRY_PROT) && ptdev->protm.heap) {
		drm_info(&ptdev->base, "Firmware protected mode entry supported");
		is_protm_section = true;
	}

	if (hdr.va.start == CSF_MCU_SHARED_REGION_START &&
		!(hdr.flags & CSF_FW_BINARY_IFACE_ENTRY_SHARED)) {
		drm_err(&ptdev->base,
			"Interface at 0x%llx must be shared", CSF_MCU_SHARED_REGION_START);
		return -EINVAL;
	}

	section = drmm_kzalloc(&ptdev->base, sizeof(*section), GFP_KERNEL);
	if (!section)
		return -ENOMEM;

	iface = drmm_kzalloc(&ptdev->base, sizeof(*iface), GFP_KERNEL);
	if (!iface)
		return -ENOMEM;

	section->type = CSF_FW_BINARY_ENTRY_TYPE_IFACE;

	section->flags = hdr.flags;
	iface->va.start = hdr.va.start;
	iface->va.end = hdr.va.end;
	iface->data.size = hdr.data.end - hdr.data.start;

	if (iface->data.size > 0) {
		void *data = drmm_kmalloc(&ptdev->base, iface->data.size, GFP_KERNEL);

		if (!data)
			return -ENOMEM;

		memcpy(data, fw->data + hdr.data.start, iface->data.size);
		iface->data.buf = data;
	}

	if (!panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_FW_SCHED)) {
		void *name_entry = (void *)iter->data + iter->offset;
		u32 name_len = strnlen(name_entry, iter->size - iter->offset);
		char *name;

		if (iter->size < (iter->offset + name_len + 1 + sizeof(u32))) {
			drm_err(&ptdev->base, "Memory setup too short to contain virtual exe start");
			return -EINVAL;
		}

		name = drmm_kmalloc(&ptdev->base, name_len + 1, GFP_KERNEL);

		if (!name)
			return -ENOMEM;

		memcpy(name, iter->data + iter->offset, name_len);
		name[name_len] = '\0';
		section->name = name;
		iface->va.exe_start = *((u32 *)(iter->data + iter->offset + name_len + 1));
	} else
		iface->va.exe_start = *((u32 *)(iter->data + iter->offset));

	section->data = iface;

	if (iface->va.start < (CSF_MCU_SHARED_REGION_START + CSF_MCU_SHARED_REGION_SIZE) &&
		(hdr.flags & CSF_FW_BINARY_IFACE_ENTRY_DYNAMIC))
		return -EINVAL;

	if (hdr.flags & CSF_FW_BINARY_IFACE_ENTRY_FULLY_BACKED &&
		iface->va.start >= (CSF_MCU_SHARED_REGION_START + CSF_MCU_SHARED_REGION_SIZE)) {
		ret = panthor_fw_alloc_dummy_csg_priv_page(ptdev);
		if (ret)
			return ret;

		ret = panthor_vm_map_bo_range(panthor_fw_vm(ptdev),
						  to_panthor_bo(ptdev->fw->dummy_csg_priv_kbo->obj), 0,
						  hdr.va.end - hdr.va.start, hdr.va.start,
						  DRM_PANTHOR_VM_BIND_OP_MAP_NOEXEC |
						  DRM_PANTHOR_VM_BIND_OP_MAP_READONLY |
						  DRM_PANTHOR_VM_BIND_OP_MAP_SINGLE_PAGE);

		if (ret)
			return ret;
	} else if (!(hdr.flags & CSF_FW_BINARY_IFACE_ENTRY_DYNAMIC) &&
		   hdr.va.start < hdr.va.end) {
		u32 cache_mode = section->flags & CSF_FW_BINARY_IFACE_ENTRY_CACHE_MODE_MASK;
		bool shared = !!(section->flags & CSF_FW_BINARY_IFACE_ENTRY_SHARED);
		u64 vm_map_flags = 0;
		u32 section_size = iface->va.end - iface->va.start;
		u64 va = iface->va.start;
		u32 bo_flags = 0;

		if (!(section->flags & CSF_FW_BINARY_IFACE_ENTRY_WR))
			vm_map_flags |= DRM_PANTHOR_VM_BIND_OP_MAP_READONLY;

		if (!(section->flags & CSF_FW_BINARY_IFACE_ENTRY_EX))
			vm_map_flags |= DRM_PANTHOR_VM_BIND_OP_MAP_NOEXEC;

		switch (cache_mode) {
		/* Uncached and non coherent GPU mapping */
		case CSF_FW_BINARY_IFACE_ENTRY_CACHE_MODE_NONE:
			vm_map_flags |= DRM_PANTHOR_VM_BIND_OP_MAP_UNCACHED;
			break;
		/**
		 * Uncached and coherent GPU mapping
		 * The mapping only needs to be coherent if its shared with the host.
		 */
		case CSF_FW_BINARY_IFACE_ENTRY_CACHE_MODE_UNCACHED_COHERENT:
		/**
		 * CSF GPU's fallback from CSF_FW_BINARY_IFACE_ENTRY_CACHE_MODE_CACHED_COHERENT
		 * to CSF_FW_BINARY_IFACE_ENTRY_CACHE_MODE_UNCACHED_COHERENT due to lack of
		 * full ACE support.
		 */
		case CSF_FW_BINARY_IFACE_ENTRY_CACHE_MODE_CACHED_COHERENT:
			vm_map_flags |= DRM_PANTHOR_VM_BIND_OP_MAP_UNCACHED;
			/* Shared means shared with host, requires a persistent CPU mapping */
			if (ptdev->coherent && shared) {
				vm_map_flags |= DRM_PANTHOR_VM_BIND_OP_MAP_COHERENT;
				bo_flags |= DRM_PANTHOR_BO_WB_MMAP;
			}
			break;
		}

		section->mem = panthor_kernel_bo_create(ptdev, panthor_fw_vm(ptdev),
					section_size,
					DRM_PANTHOR_BO_NO_MMAP | bo_flags,
					(is_protm_section ? DRM_PANTHOR_KBO_PROTECTED_HEAP : 0),
					vm_map_flags, va, "fw_section_load");
		if (IS_ERR(section->mem)) {
			ret = PTR_ERR(section->mem);
			drm_err(&ptdev->base, "fw: Failed to allocate section 0x%X - 0x%X: err = %d\n",
					iface->va.start, iface->va.end, ret);
			section->mem = NULL;

			return ret;
		}
	}

	list_add_tail(&section->node, &ptdev->fw->sections);

	if (hdr.va.start == CSF_MCU_SHARED_REGION_START)
		ptdev->fw->shared_section = section;

	return 0;
}

static int panthor_fw_read_cfg(struct panthor_device *ptdev,
				   const struct firmware *fw,
				   struct panthor_fw_binary_iter *iter,
				   u32 ehdr)
{
	struct panthor_fw_cfg_info_hdr hdr;
	struct panthor_fw_section_cfg *cfg_data;
	struct panthor_fw_section *section;
	char *name = NULL;
	u32 name_len;
	int ret;

	ret = panthor_fw_binary_iter_read(ptdev, iter, &hdr, sizeof(hdr));
	if (ret)
		return ret;

	section = drmm_kzalloc(&ptdev->base, sizeof(*section), GFP_KERNEL);
	if (!section)
		return -ENOMEM;

	cfg_data = drmm_kzalloc(&ptdev->base, sizeof(*cfg_data), GFP_KERNEL);
	if (!cfg_data) {
		ret = -ENOMEM;
		goto free_section;
	}

	section->type = CSF_FW_BINARY_ENTRY_TYPE_CONFIG;
	name_len = iter->size - iter->offset;
	if (name_len == 0) {
		drm_err(&ptdev->base, "No name in firmware data buffer entry\n");
		ret = -EINVAL;
		goto free_cfg_data;
	}

	name = drmm_kzalloc(&ptdev->base, name_len + 1, GFP_KERNEL);
	if (!name) {
		ret = -ENOMEM;
		goto free_cfg_data;
	}

	ret = panthor_fw_binary_iter_read(ptdev, iter, name, name_len);
	if (ret)
		goto free_name;

	name[name_len] = '\0';
	section->name = name;
	cfg_data->hdr = hdr;
	section->data = cfg_data;
	list_add_tail(&section->node, &ptdev->fw->sections);

	return 0;

free_name:
	drmm_kfree(&ptdev->base, name);
free_cfg_data:
	drmm_kfree(&ptdev->base, cfg_data);
free_section:
	drmm_kfree(&ptdev->base, section);

	return ret;
}

static int panthor_fw_load_data_buffer_entry(struct panthor_device *ptdev,
						 const struct firmware *fw,
						 struct panthor_fw_binary_iter *iter,
						 u32 ehdr)
{
	struct panthor_fw_data_buffer_entry_hdr hdr;
	struct panthor_fw_section_data_buffer *tbuf;
	struct panthor_fw_section *section;
	u32 name_len;
	char *name = NULL;
	int ret;

	ret = panthor_fw_binary_iter_read(ptdev, iter, &hdr, sizeof(hdr));
	if (ret)
		return ret;

	section = drmm_kzalloc(&ptdev->base, sizeof(*section), GFP_KERNEL);
	if (!section)
		return -ENOMEM;

	tbuf = drmm_kzalloc(&ptdev->base, sizeof(*tbuf), GFP_KERNEL);
	if (!tbuf) {
		ret = -ENOMEM;
		goto free_section;
	}

	section->type = CSF_FW_BINARY_ENTRY_TYPE_DATA_BUFFER;

	name_len = iter->size - iter->offset;
	if (name_len == 0) {
		drm_err(&ptdev->base, "No name in firmware data buffer entry\n");
		ret = -EINVAL;
		goto free_tbuf;
	}

	name = drmm_kzalloc(&ptdev->base, name_len + 1, GFP_KERNEL);
	if (!name) {
		ret = -ENOMEM;
		goto free_tbuf;
	}

	ret = panthor_fw_binary_iter_read(ptdev, iter, name, name_len);
	if (ret)
		goto free_name;

	name[name_len] = '\0';
	section->name = name;
	tbuf->hdr = hdr;
	section->data = tbuf;

	list_add_tail(&section->node, &ptdev->fw->sections);

	if (!strcmp(name, "fwlog"))
		ptdev->fw->fwlog_section = section;
	if (!strcmp(name, "timeline"))
		ptdev->fw->timeline_section = section;
	if (!strcmp(name, "gpu_metrics"))
		ptdev->fw->gpu_metrics_section = section;

	return 0;

free_name:
	drmm_kfree(&ptdev->base, name);
free_tbuf:
	drmm_kfree(&ptdev->base, tbuf);
free_section:
	drmm_kfree(&ptdev->base, section);

	return ret;
}

static int panthor_fw_load_timeline_metadata_entry(struct panthor_device *ptdev,
						   const struct firmware *fw,
						   struct panthor_fw_binary_iter *iter,
						   u32 ehdr)
{
	struct panthor_fw_timeline_metadata_entry_hdr hdr;
	struct panthor_fw_section_timeline_metadata *tbuf;
	struct panthor_fw_section *section;
	u32 name_len;
	char *name = NULL;
	int ret;

	ret = panthor_fw_binary_iter_read(ptdev, iter, &hdr, sizeof(hdr));
	if (ret)
		return ret;

	section = drmm_kzalloc(&ptdev->base, sizeof(*section), GFP_KERNEL);
	if (!section)
		return -ENOMEM;

	tbuf = drmm_kzalloc(&ptdev->base, sizeof(*tbuf), GFP_KERNEL);
	if (!tbuf) {
		ret = -ENOMEM;
		goto free_section;
	}

	section->type = CSF_FW_BINARY_ENTRY_TYPE_TIMELINE_METADATA;

	name_len = iter->size - iter->offset;
	if (name_len == 0) {
		ret = -EINVAL;
		goto free_tbuf;
	}

	name = drmm_kzalloc(&ptdev->base, name_len + 1, GFP_KERNEL);
	if (!name) {
		ret = -ENOMEM;
		goto free_tbuf;
	}

	ret = panthor_fw_binary_iter_read(ptdev, iter, name, name_len);
	if (ret)
		goto free_name;

	name[name_len] = '\0';
	section->name = name;
	tbuf->hdr = hdr;
	tbuf->data = fw->data + hdr.start_offset;
	section->data = tbuf;

	list_add_tail(&section->node, &ptdev->fw->sections);

	if (!strcmp(name, "timeline_header"))
		ptdev->fw->timeline_metadata_section = section;

	return 0;

free_name:
	drmm_kfree(&ptdev->base, name);
free_tbuf:
	drmm_kfree(&ptdev->base, tbuf);
free_section:
	drmm_kfree(&ptdev->base, section);

	return ret;
}

static int panthor_fw_load_func_call_list_entry(struct panthor_device *ptdev,
						const struct firmware *fw,
						struct panthor_fw_binary_iter *iter,
						u32 ehdr)
{
	u32 section_size = CSF_FW_BINARY_ENTRY_SIZE(ehdr);
	struct panthor_fw_func_call_list_entry_hdr hdr;
	int ret;

	if (section_size < sizeof(hdr)) {
		drm_err(&ptdev->base,
			"Function call list section size too small (0x%X < 0x%zX)",
			section_size, sizeof(hdr));
		return -EINVAL;
	}

	ret = panthor_fw_binary_iter_read(ptdev, iter, &hdr, sizeof(hdr));
	if (ret)
		return ret;

	ptdev->fw->func_call_list = hdr;

	return 0;
}

static int panthor_fw_load_page_fault_count_entry(struct panthor_device *ptdev,
						const struct firmware *fw,
						struct panthor_fw_binary_iter *iter,
						u32 ehdr)
{
	int ret = panthor_fw_binary_iter_read(ptdev, iter, &ehdr, sizeof(ehdr));

	if (ret)
		return ret;

	ptdev->page_fault_count.ptr_addr = ehdr;
	if (!ehdr)
		drm_warn(&ptdev->base, "Page fault count FW present but no address specified\n");

	return 0;
}

static int panthor_fw_read_build_info(struct panthor_device *ptdev,
					  const struct firmware *fw,
					  struct panthor_fw_binary_iter *iter,
					  u32 ehdr)
{
	struct panthor_fw_build_info_hdr hdr;
	static const char git_sha_header[] = "git_sha: ";
	const int header_len = sizeof(git_sha_header) - 1;
	int ret;

	ret = panthor_fw_binary_iter_read(ptdev, iter, &hdr, sizeof(hdr));
	if (ret)
		return ret;

	if (hdr.meta_start > fw->size ||
		hdr.meta_start + hdr.meta_size > fw->size) {
		drm_err(&ptdev->base, "Firmware build info corrupt\n");
		/* We don't need the build info, so continue */
		return 0;
	}

	if (memcmp(git_sha_header, fw->data + hdr.meta_start, header_len)) {
		/* Not the expected header, this isn't metadata we understand */
		return 0;
	}

	/* Check that the git SHA is NULL terminated as expected */
	if (fw->data[hdr.meta_start + hdr.meta_size - 1] != '\0') {
		drm_warn(&ptdev->base, "Firmware's git sha is not NULL terminated\n");
		/* Don't treat as fatal */
		return 0;
	}

	drm_info(&ptdev->base, "Firmware git sha: %s\n",
		 fw->data + hdr.meta_start + header_len);

	return 0;
}

static void
panthor_reload_fw_sections(struct panthor_device *ptdev, bool full_reload)
{
	struct panthor_fw_section *section;

	trace_panthor_device_generic_work_guard(ptdev, "fw", "reload_fw_sections");
#if IS_ENABLED(CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG)
	PANTHOR_TLSTREAM_CSFFW_FW_RELOADING(ptdev);
#endif /* CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG */
	list_for_each_entry(section, &ptdev->fw->sections, node) {
		struct panthor_fw_section_iface *iface = section->data;
		struct sg_table *sgt;

		if (section->type != CSF_FW_BINARY_ENTRY_TYPE_IFACE)
			continue;

		if (!full_reload && !(section->flags & CSF_FW_BINARY_IFACE_ENTRY_WR))
			continue;

		if (section->flags & CSF_FW_BINARY_IFACE_ENTRY_DYNAMIC)
			continue;

		panthor_fw_init_section_mem(ptdev, section);

		/* Skip cache flush if there was no access made to the section
		 * to either zero it or to copy the data to it from the FW image.
		 */
		if (!iface->data.size && !(section->flags & CSF_FW_BINARY_IFACE_ENTRY_ZERO))
			continue;

		sgt = to_panthor_bo(section->mem->obj)->dmap.sgt;
		/* An sgt should have been requested when the kernel BO was GPU-mapped. */
		if (!drm_WARN_ON_ONCE(&ptdev->base, !sgt))
			dma_sync_sgtable_for_device(ptdev->base.dev, sgt, DMA_TO_DEVICE);
	}
}

static int panthor_fw_load_entry(struct panthor_device *ptdev,
				 const struct firmware *fw,
				 struct panthor_fw_binary_iter *iter)
{
	struct panthor_fw_binary_iter eiter;
	u32 ehdr;
	int ret;

	ret = panthor_fw_binary_iter_read(ptdev, iter, &ehdr, sizeof(ehdr));
	if (ret)
		return ret;

	if ((iter->offset % sizeof(u32)) ||
		(CSF_FW_BINARY_ENTRY_SIZE(ehdr) % sizeof(u32))) {
		drm_err(&ptdev->base, "Firmware entry isn't 32 bit aligned, offset=0x%x size=0x%x\n",
			(u32)(iter->offset - sizeof(u32)), CSF_FW_BINARY_ENTRY_SIZE(ehdr));
		return -EINVAL;
	}

	if (panthor_fw_binary_sub_iter_init(ptdev, iter, &eiter,
						CSF_FW_BINARY_ENTRY_SIZE(ehdr) - sizeof(ehdr)))
		return -EINVAL;

	switch (CSF_FW_BINARY_ENTRY_TYPE(ehdr)) {
	case CSF_FW_BINARY_ENTRY_TYPE_IFACE:
		return panthor_fw_load_section_entry(ptdev, fw, &eiter, ehdr);
	case CSF_FW_BINARY_ENTRY_TYPE_BUILD_INFO_METADATA:
		return panthor_fw_read_build_info(ptdev, fw, &eiter, ehdr);
	case CSF_FW_BINARY_ENTRY_TYPE_DATA_BUFFER:
		return panthor_fw_load_data_buffer_entry(ptdev, fw, &eiter, ehdr);
	case CSF_FW_BINARY_ENTRY_TYPE_TIMELINE_METADATA:
		return panthor_fw_load_timeline_metadata_entry(ptdev, fw, &eiter, ehdr);
	case CSF_FW_BINARY_ENTRY_TYPE_CONFIG:
		return panthor_fw_read_cfg(ptdev, fw, &eiter, ehdr);
	case CSF_FW_BINARY_ENTRY_TYPE_FUNC_CALL_LIST:
		return panthor_fw_load_func_call_list_entry(ptdev, fw, &eiter, ehdr);
	case CSF_FW_BINARY_ENTRY_TYPE_PAGE_FAULT_COUNT:
		return panthor_fw_load_page_fault_count_entry(ptdev, fw, &eiter, ehdr);

	/* FIXME: handle those entry types? */
	case CSF_FW_BINARY_ENTRY_TYPE_FUTF_TEST:
		return 0;
	default:
		break;
	}

	if (ehdr & CSF_FW_BINARY_ENTRY_OPTIONAL)
		return 0;

	drm_err(&ptdev->base,
		"Unsupported non-optional entry type %u in firmware\n",
		CSF_FW_BINARY_ENTRY_TYPE(ehdr));
	return -EINVAL;
}

static int panthor_fw_load(struct panthor_device *ptdev)
{
	const struct firmware *fw = NULL;
	struct panthor_fw_binary_iter iter = {};
	u32 hdr_size = ptdev->fw->iface_ops->get_hdr_size();
	void *hdr;
	char fw_path[128];
	u32 size;
	int ret;

	hdr = drmm_kzalloc(&ptdev->base, hdr_size, GFP_KERNEL);
	if (!hdr)
		return -ENOMEM;

	snprintf(fw_path, sizeof(fw_path), "arm/mali/arch%d.%d/%s",
			ptdev->gpu_id.arch_major,
			ptdev->gpu_id.arch_minor,
			CSF_FW_NAME);

	ret = request_firmware(&fw, fw_path, ptdev->base.dev);
	if (ret) {
		drm_err(&ptdev->base, "Failed to load firmware image '%s'\n",
			CSF_FW_NAME);
		drmm_kfree(&ptdev->base, hdr);
		return ret;
	}

	iter.data = fw->data;
	iter.size = fw->size;
	ret = panthor_fw_binary_iter_read(ptdev, &iter, hdr, hdr_size);
	if (ret)
		goto out;

	ret = ptdev->fw->iface_ops->validate_header(ptdev, hdr, fw->size, &size);
	if (ret)
		goto out;

	iter.size = size;

	while (iter.offset < size) {
		ret = panthor_fw_load_entry(ptdev, fw, &iter);
		if (ret)
			goto out;
	}

	if (!ptdev->fw->shared_section) {
		drm_err(&ptdev->base, "Shared interface region not found\n");
		ret = -EINVAL;
		goto out;
	}

out:
	release_firmware(fw);
	drmm_kfree(&ptdev->base, hdr);
	return ret;
}

struct panthor_fw_section *panthor_get_fw_image_section(
			struct panthor_device *ptdev,
			u64 gpu_va, u64 size, bool is_protected)
{
	struct panthor_fw_section *section;
	struct panthor_fw_section_iface *iface;

	list_for_each_entry(section, &ptdev->fw->sections, node) {
		iface = (struct panthor_fw_section_iface *)(section->data);
		if ((gpu_va >= iface->va.start) && ((gpu_va + size) <= iface->va.end) &&
		   !(is_protected ^ ((section->flags & CSF_FW_BINARY_IFACE_ENTRY_PROT) ? 1 : 0)))
			return section;
	}

	return NULL;
}

struct page *panthor_fw_get_glb_user_output_block_page(struct panthor_device *ptdev)
{
	return ptdev->fw->glb_user_output_block_page;
}

struct page *panthor_fw_get_dummy_glb_user_output_block_page(struct panthor_device *ptdev)
{
	return to_panthor_bo(ptdev->fw->dummy_csg_priv_kbo->obj)->backing.pages[0];
}

static int panthor_fw_allocate_section(struct panthor_device *ptdev,
					   struct panthor_fw_section *section)
{
	struct panthor_fw_section_iface *iface;
	struct panthor_gem_object *bo;
	int ret = 0;

	if (!section->mem)
		return 0;

	iface = (struct panthor_fw_section_iface *)(section->data);
	if (drm_WARN_ON(&ptdev->base, section->mem->va_node->start != iface->va.start))
		return -EINVAL;

	if (section->flags & CSF_FW_BINARY_IFACE_ENTRY_SHARED) {
		ret = panthor_kernel_bo_vmap(section->mem);
		if (ret)
			return ret;
	}

	panthor_fw_init_section_mem(ptdev, section);
	bo = to_panthor_bo(section->mem->obj);
	/* An sgt should have been requested when the kernel BO was GPU-mapped. */
	if (drm_WARN_ON_ONCE(&ptdev->base, !bo->dmap.sgt))
		return -EINVAL;

	/* Skip cache flush if there was no access made to the section
	 * to either zero it or to copy the data to it from the FW image.
	 */
	if (!iface->data.size && !(section->flags & CSF_FW_BINARY_IFACE_ENTRY_ZERO))
		return 0;

	dma_sync_sgtable_for_device(ptdev->base.dev, bo->dmap.sgt, DMA_TO_DEVICE);

	return 0;
}

static int panthor_fw_allocate_sections(struct panthor_device *ptdev)
{
	int ret = 0;
	struct panthor_fw_section *section;

	list_for_each_entry(section, &ptdev->fw->sections, node) {

		if (section->type != CSF_FW_BINARY_ENTRY_TYPE_IFACE)
			continue;

		ret = panthor_fw_allocate_section(ptdev, section);
		if (ret != 0)
			break;
	}

	return ret;
}

static struct firmware_data_buffer_init_data_t {
	const char *name;
	u32 trace_enable_init_mask[4];
	u32 num_pages;
} firmware_data_buffer_init_data[] = {
#if IS_ENABLED(CONFIG_MALI_MTK_FW_LOG_ENABLE)
	{ "fwlog", { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF }, 512 },
#else
	{ "fwlog", { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF }, 4 },
#endif /* CONFIG_MALI_MTK_FW_LOG_ENABLE */
	{ "timeline", { 0, }, 128 },
	{ "gpu_metrics", { 0, }, 16 },
};

static int panthor_fw_get_data_buffer_init_data(struct panthor_device *ptdev,
						const char *name,
						u32 *trace_enable_init_mask,
						u32 *num_pages)
{
	for (size_t i = 0; i < ARRAY_SIZE(firmware_data_buffer_init_data); ++i) {
		struct firmware_data_buffer_init_data_t *data =
							&firmware_data_buffer_init_data[i];

		if (strcmp(name, data->name) != 0)
			continue;

		if (trace_enable_init_mask) {
			for (size_t i = 0; i < ARRAY_SIZE(data->trace_enable_init_mask); ++i)
				trace_enable_init_mask[i] = data->trace_enable_init_mask[i];
		}

		if (num_pages)
			*num_pages = data->num_pages;

		return 0;
	}

	drm_dbg(&ptdev->base, "Unsupported Data buffer entry found: \'%s\'\n", name);

	return -EINVAL;
}

/**
 * iface_fw_to_section_data_addr() - Find the FW section data address of an MCU
 *                                   address
 * @ptdev: Device.
 * @mcu_va: MCU address.
 * Return: The address within a panthor_fw_section_iface->data.buf
 */
static void *iface_fw_to_section_data_addr(struct panthor_device *ptdev, u32 mcu_va)
{
	struct panthor_fw_section *section;

	if (!ptdev)
		return NULL;

	list_for_each_entry(section, &ptdev->fw->sections, node) {
		struct panthor_fw_section_iface *iface;

		if (section->type != CSF_FW_BINARY_ENTRY_TYPE_IFACE)
			continue;

		iface = (struct panthor_fw_section_iface *)(section->data);
		if (!iface->data.buf)
			continue;

		if (iface->va.start <= mcu_va && mcu_va <= iface->va.end) {
			u32 offset = mcu_va - iface->va.start;

			if (offset + sizeof(u32) >= iface->data.size)
				continue;

			return (void *)(iface->data.buf + offset);
		}
	}

	return NULL;
}

static void *iface_fw_to_exe_section_data_addr(struct panthor_device *ptdev, u32 mcu_va)
{
	struct panthor_fw_section *section;
	void *match_addr = NULL;

	if (!ptdev)
		return NULL;

	list_for_each_entry(section, &ptdev->fw->sections, node) {
		struct panthor_fw_section_iface *iface;

		if (section->type != CSF_FW_BINARY_ENTRY_TYPE_IFACE)
			continue;

		iface = (struct panthor_fw_section_iface *)(section->data);

		if (!iface->data.buf)
			continue;

		if (iface->va.exe_start <= mcu_va &&
			mcu_va <= (iface->va.exe_start + iface->data.size)) {
			u32 offset = mcu_va - iface->va.exe_start;

			match_addr = (void *)(iface->data.buf + offset);
			if (iface->va.start == iface->va.exe_start)
				continue;
		}
	}

	return match_addr;
}

static u32 panthor_get_cache_line_alignment(struct panthor_device *ptdev)
{
	u32 cpu_cache_line_size = cache_line_size();
	u32 l2_features = ptdev->gpu_info.l2_features;
	u32 gpu_cache_line_size = BIT(GPU_L2_FEATURES_LINE_SIZE(l2_features));

	return max_t(u32, cpu_cache_line_size, gpu_cache_line_size);
}

static int panthor_fw_patch_logging_calls(struct panthor_device *ptdev)
{
	u32 start_va = ptdev->fw->func_call_list.start_address;
	u32 end_va = ptdev->fw->func_call_list.end_address;
	u32 entry_va;

	for (entry_va = start_va; entry_va + sizeof(u32) < end_va; entry_va += 2 * sizeof(u32)) {

		u32 *calling_address_p = iface_fw_to_section_data_addr(ptdev, entry_va);
		u32 *callee_address_p =
				iface_fw_to_section_data_addr(ptdev, entry_va + sizeof(u32));
		u32 bl_instruction, diff;
		u32 imm11, imm10, i1, i2, j1, j2, sign;

		if (!calling_address_p || !callee_address_p) {
			drm_err(&ptdev->base, "Failed to get FW addresses for 0x%X-0x%zX\n",
							entry_va, entry_va + sizeof(u32));
			return -EINVAL;
		}

		u32 calling_address = *calling_address_p;
		u32 callee_address = *callee_address_p;

		diff = callee_address - calling_address - 4;
		sign = !!(diff & 0x80000000);
		if (ARMV7_T1_BL_IMM_RANGE_MIN > (s32)diff ||
			ARMV7_T1_BL_IMM_RANGE_MAX < (s32)diff) {
			drm_warn(&ptdev->base, "FW log patch 0x%x out of range, skipping",
					calling_address);
			continue;
		}

		i1 = (diff & 0x00800000) >> 23;
		j1 = !i1 ^ sign;
		i2 = (diff & 0x00400000) >> 22;
		j2 = !i2 ^ sign;
		imm11 = (diff & 0xffe) >> 1;
		imm10 = (diff & 0x3ff000) >> 12;

		/* Compose BL instruction */
		bl_instruction = ARMV7_T1_BL_IMM_INSTR;
		bl_instruction |= j1 << 29;
		bl_instruction |= j2 << 27;
		bl_instruction |= imm11 << 16;
		bl_instruction |= sign << 10;
		bl_instruction |= imm10;

		u32 *calling_address_fw = iface_fw_to_exe_section_data_addr(ptdev, calling_address);

		if (!calling_address_fw) {
			drm_err(&ptdev->base,
				"Failed to get FW address for call site 0x%X\n", calling_address);

			return -EINVAL;
		}

		*calling_address_fw = bl_instruction;
	}

	return 0;
}

static int panthor_fw_patch_data_buffer(struct panthor_device *ptdev,
					struct panthor_fw_section *section,
					struct panthor_kernel_bo *ptr_kbo,
					u64 *offset)
{
	u32 num_pages;
	u32 trace_enable_init_mask[4];
	u32 insert_gpu_va, extract_gpu_va;
	struct panthor_fw_section_data_buffer *tbuf;
	u32 cache_line_alignment;
	int ret = 0;

	if (!section || !ptdev || !ptr_kbo || !offset)
		return -EINVAL;

	cache_line_alignment = panthor_get_cache_line_alignment(ptdev);
	tbuf = (struct panthor_fw_section_data_buffer *)(section->data);
	if (!tbuf)
		return -EINVAL;

	/*
	 * Make sure there's enough space in the pointer page for insert and
	 * extract pointers.
	 */
	if (drm_WARN_ON(&ptdev->base, *offset > (ptr_kbo->va_node->size - sizeof(u32) * 2)))
		return -ENOMEM;

	ret = panthor_fw_get_data_buffer_init_data(ptdev, section->name,
						&trace_enable_init_mask[0], &num_pages);
	if (ret != 0)
		return ret;

	tbuf->size_bytes = num_pages << PAGE_SHIFT;

	/* Allocate the actual data buffer */
	section->mem = panthor_kernel_bo_create(ptdev, panthor_fw_vm(ptdev),
					tbuf->size_bytes,
					0, 0,
					DRM_PANTHOR_VM_BIND_OP_MAP_NOEXEC |
					DRM_PANTHOR_VM_BIND_OP_MAP_UNCACHED,
					PANTHOR_VM_KERNEL_AUTO_VA, "fw_section_patch");

	if (IS_ERR(section->mem)) {
		ret = PTR_ERR(section->mem);
		section->mem = NULL;
		return ret;
	}

	ret = panthor_kernel_bo_vmap(section->mem);
	if (ret)
		goto free_tbuf_kbo;

	tbuf->insert_cpu_va = (u32 *)(((u8 *) ptr_kbo->kmap) + *offset);
	tbuf->extract_cpu_va = (u32 *)(((u8 *) (ptr_kbo->kmap)) + cache_line_alignment + *offset);
	insert_gpu_va = panthor_kernel_bo_gpuva(ptr_kbo) + *offset;
	extract_gpu_va = panthor_kernel_bo_gpuva(ptr_kbo) + cache_line_alignment + *offset;
	*offset += 2 * cache_line_alignment;

	*(tbuf->insert_cpu_va) = 0;
	*(tbuf->extract_cpu_va) = 0;

	u32 *size_address = iface_fw_to_section_data_addr(ptdev, tbuf->hdr.size_address);
	u32 *insert_address = iface_fw_to_section_data_addr(ptdev, tbuf->hdr.insert_address);
	u32 *extract_address = iface_fw_to_section_data_addr(ptdev, tbuf->hdr.extract_address);
	u32 *data_address = iface_fw_to_section_data_addr(ptdev, tbuf->hdr.data_address);
	u32 *trace_enable_address = iface_fw_to_section_data_addr(ptdev,
							tbuf->hdr.trace_enable_address);

	if (!size_address || !insert_address || !extract_address ||
				!data_address || !trace_enable_address) {
		drm_err(&ptdev->base,
			"Invalid trace buffer addresses:\n"
			"hdr.size=0x%x, hdr.insert=0x%x, hdr.extract=0x%x, hdr.data=0x%x ->\n"
			"&size=0x%p, &insert=0x%p, &extract=0x%p, &data=0x%p\n",
			tbuf->hdr.size_address, tbuf->hdr.insert_address,
			tbuf->hdr.extract_address, tbuf->hdr.data_address,
			size_address, insert_address, extract_address, data_address);

		return -EINVAL;
	}

	*size_address = num_pages << PAGE_SHIFT;
	*insert_address = insert_gpu_va;
	*extract_address = extract_gpu_va;
	*data_address = panthor_kernel_bo_gpuva(section->mem);

	for (u32 i = 0; i < tbuf->hdr.trace_enable_entry_count; ++i) {
		u32 reg_offset = i >> 5;

		if (reg_offset >= ARRAY_SIZE(trace_enable_init_mask)) {
			drm_warn(&ptdev->base, "Data buffer \'%s\' has %u entries - will not fit in init mask\n",
				section->name, tbuf->hdr.trace_enable_entry_count);
			break;
		}

		/* Set component mask to enable firmware logging for all the components */
		trace_enable_address[reg_offset] = 0xFFFFFFFF;
	}

	return ret;

free_tbuf_kbo:
	panthor_kernel_bo_destroy(section->mem);
	section->mem = NULL;

	return ret;
}

/**
 * panthor_fw_init_page_fault_counter() - Initialise the page fault counter
 *
 * Set the GPU address of the page fault counter's memory location in the FW iface.
 *
 * @ptdev: Device
 * @ptr_kbo: Kernel BO storing FW extract/insert pointers
 * @offset: address offset where page fault counter is stored
 */
static int panthor_fw_init_page_fault_counter(struct panthor_device *ptdev,
						  struct panthor_kernel_bo *ptr_kbo,
						  u64 *offset)
{
	u32 *ptr_addr;
	u32 cache_line_alignment = panthor_get_cache_line_alignment(ptdev);

	if (!ptdev->page_fault_count.ptr_addr) {
		drm_warn(&ptdev->base, "Page fault counter section found with zero address - ignoring\n");
		return 0;
	}

	*offset = roundup(*offset, cache_line_alignment);

	if (*offset > PAGE_SIZE - sizeof(ptdev->page_fault_count.count)) {
		drm_warn(&ptdev->base, "Invalid offset. No space left for page fault counter\n");
		return -EINVAL;
	}

	ptr_addr = iface_fw_to_section_data_addr(ptdev, ptdev->page_fault_count.ptr_addr);

	if (!ptr_addr) {
		drm_err(&ptdev->base, "Invalid FW configuration address 0x%X\n",
			ptdev->page_fault_count.ptr_addr);
		return -EINVAL;
	}
	*ptr_addr = panthor_kernel_bo_gpuva(ptr_kbo) + *offset;

	ptdev->page_fault_count.cpu_va = (u32 *)(((u8 *) ptr_kbo->kmap) + *offset);

	*ptdev->page_fault_count.cpu_va = ptdev->page_fault_count.count = 0;

	*offset += cache_line_alignment;

	return 0;
}

/**
 * panthor_fw_init_patch_data_buf() - Initialise data buffers and patch their addresses into
 *                      the FW binary
 * @ptdev: Device.
 *
 * Return: 0 on success, error on failure.
 */
static int panthor_fw_init_patch_data_buf(struct panthor_device *ptdev)
{
	struct panthor_fw_section *section;
	struct panthor_kernel_bo *ptr_kbo;
	struct panthor_gem_object *bo;
	u64 ptr_offset = 0;
	int ret = 0;

	/*
	 * Allocate a page for the pointers. Kbase uses two pages - one RW (by
	 * the GPU) for extract pointers, and one GPU-writeable-only page for
	 * the insert pointers. However Panthor does not yet support that
	 * write-only mappings so just use a single page for now.
	 */
	ptr_kbo = panthor_kernel_bo_create(ptdev, panthor_fw_vm(ptdev),
					PAGE_SIZE,
					DRM_PANTHOR_BO_NO_MMAP,
					0,
					DRM_PANTHOR_VM_BIND_OP_MAP_NOEXEC |
					DRM_PANTHOR_VM_BIND_OP_MAP_UNCACHED,
					PANTHOR_VM_KERNEL_AUTO_VA, "fw_ptr");

	if (IS_ERR(ptr_kbo))
		return PTR_ERR(ptr_kbo);

	ptdev->fw->data_buf_ptr_kbo = ptr_kbo;

	ret = panthor_kernel_bo_vmap(ptr_kbo);
	if (ret)
		goto free_ptr_kbo;

	list_for_each_entry(section, &ptdev->fw->sections, node) {
		struct panthor_fw_section_cfg *cfg;
		int ret = 0;

		switch (section->type) {
		case CSF_FW_BINARY_ENTRY_TYPE_DATA_BUFFER:
			if (strcmp(section->name, "fwlog") != 0 &&
					strcmp(section->name, "gpu_metrics") != 0 &&
					strcmp(section->name, "timeline") != 0)
				break;

			ret = panthor_fw_patch_data_buffer(ptdev, section, ptr_kbo, &ptr_offset);
			if (ret) {
				drm_err(&ptdev->base,
					"Failed to patch data buffer \'%s\', error %d\n",
									section->name, ret);
				goto free_ptr_kbo;
			}

			break;
		case CSF_FW_BINARY_ENTRY_TYPE_CONFIG:
			if (strcmp(section->name, "Log verbosity"))
				break;

			cfg = (struct panthor_fw_section_cfg *)(section->data);
			u32 *config_address =
				iface_fw_to_section_data_addr(ptdev, cfg->hdr.address);

			if (!config_address) {
				drm_err(&ptdev->base, "Invalid fw configuration address 0x%x",
						cfg->hdr.address);
				ret = -EINVAL;
				goto free_ptr_kbo;
			}

			/* Configure Log verbosity to max */
			*config_address = cfg->hdr.max;
			break;

		default:
			break;
		}
	}

	ret = panthor_fw_init_page_fault_counter(ptdev, ptr_kbo, &ptr_offset);
	if (ret)
		goto free_ptr_kbo;

	bo = to_panthor_bo(ptr_kbo->obj);
	dma_sync_sgtable_for_device(ptdev->base.dev, bo->dmap.sgt, DMA_TO_DEVICE);

	return ret;

free_ptr_kbo:
	panthor_kernel_bo_destroy(ptr_kbo);
	return ret;
}

static ssize_t panthor_fw_data_buffer_read(struct panthor_device *ptdev,
					   struct panthor_fw_section *section,
					   struct panthor_fw_section_data_buffer *tbuf,
					   u8 *data,
					   size_t num_bytes)
{
	u8 *data_cpu_va;
	u32 insert_offset;
	u32 extract_offset;
	ssize_t bytes_copied;

	if (!section || !tbuf || !ptdev || !data)
		return -EINVAL;

	data_cpu_va = section->mem->kmap;
	if (!tbuf->insert_cpu_va || !tbuf->extract_cpu_va)
		return -EINVAL;

	insert_offset = *(tbuf->insert_cpu_va);
	extract_offset = *(tbuf->extract_cpu_va);

	if (insert_offset >= extract_offset) {
		bytes_copied = min_t(u32, num_bytes, insert_offset - extract_offset);
		memcpy(data, &data_cpu_va[extract_offset], bytes_copied);
		extract_offset += bytes_copied;
	} else {
		u32 bytes_copied_head, bytes_copied_tail;

		bytes_copied_tail = min_t(u32, num_bytes, tbuf->size_bytes - extract_offset);
		memcpy(data, &data_cpu_va[extract_offset], bytes_copied_tail);

		bytes_copied_head = min_t(u32, num_bytes - bytes_copied_tail, insert_offset);
		memcpy(&data[bytes_copied_tail], data_cpu_va, bytes_copied_head);

		bytes_copied = bytes_copied_head + bytes_copied_tail;
		extract_offset += bytes_copied;
		if (extract_offset >= tbuf->size_bytes)
			extract_offset = bytes_copied_head;
	}

	*(tbuf->extract_cpu_va) = extract_offset;

	return bytes_copied;
}

void panthor_fw_dump_trace_buffer(struct panthor_device *ptdev)
{
	struct panthor_fw_section *section;
	struct panthor_fw_section_data_buffer *tbuf;
	ssize_t nread;
	u8 *p, *pnewline, *pend;
	u8 *temp_buf = kmalloc(PAGE_SIZE + 1, GFP_KERNEL);

	if (!temp_buf)
		return;

	section = ptdev->fw->fwlog_section;
	if (!section)
		return;

	tbuf = (struct panthor_fw_section_data_buffer *)(section->data);
	if (!tbuf)
		return;

	do {
		nread = panthor_fw_data_buffer_read(ptdev, section, tbuf, temp_buf, PAGE_SIZE);

		p = temp_buf;
		pend = p + nread;
		while (p < pend && (pnewline = memchr(p, '\n', (size_t)(pend - p)))) {
			/* Null-terminate the string */
			*pnewline = 0;
			pr_err("%s\n", p);
			p = pnewline + 1;
		}
	} while (nread);

	kfree(temp_buf);
}

static int panthor_data_buffer_debugfs_open(struct inode *in, struct file *file)
{
	struct panthor_device *ptdev = in->i_private;

	file->private_data = ptdev;

	return 0;
}

static ssize_t panthor_data_buffer_debugfs_read(struct file *file,
						char __user *buf, size_t size, loff_t *ppos)
{
	char dump_buf[128];
	ssize_t nread;
	struct panthor_device *ptdev;
	struct panthor_fw_section *section;

	if (!file || !buf || !ppos)
		return -EINVAL;

	ptdev = file->private_data;
	if (!ptdev)
		return -EINVAL;

	if (!ptdev->fw)
		return -EINVAL;

	section = ptdev->fw->fwlog_section;
	if (!section)
		return -EINVAL;

	struct panthor_fw_section_data_buffer *tbuf;

	tbuf = (struct panthor_fw_section_data_buffer *)(section->data);
	if (!tbuf)
		return -EINVAL;

	if (size > tbuf->size_bytes)
		size = tbuf->size_bytes;

	if (size > sizeof(dump_buf))
		size = sizeof(dump_buf);

	nread = panthor_fw_data_buffer_read(ptdev, section, tbuf, dump_buf, size);

	if (nread < 0) {
		drm_err(&ptdev->base, "Failed to read from data buffer, err = %zd\n", nread);
		return nread;
	}

	if (nread > sizeof(dump_buf))
		return -EINVAL;

	unsigned long not_copied = copy_to_user(buf, dump_buf, nread);

	if (not_copied) {
		drm_err(&ptdev->base, "Failed to copy data buffer data to user space buffer");
		return -EFAULT;
	}

	*ppos += nread;

	return nread;
}

static const struct file_operations data_buffer_debugfs_fops = {
	.owner = THIS_MODULE,
	.open = panthor_data_buffer_debugfs_open,
	.read = panthor_data_buffer_debugfs_read,
};

void panthor_fw_debugfs_init(struct drm_minor *minor)
{
	debugfs_create_file("fwlog", 0444, minor->debugfs_root, minor->dev,
			&data_buffer_debugfs_fops);
}

static void panthor_job_irq_handler(struct panthor_device *ptdev, u32 status)
{
	bool old_fw_state;

	trace_panthor_device_generic_work_guard(ptdev, "fw", "job_irq_handler");
#if IS_ENABLED(CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG)
	PANTHOR_TLSTREAM_IRQ(ptdev, MTK_TL_IRQ_JOB);
#endif /* CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG */
	old_fw_state = ptdev->fw->booted;

	if (!ptdev->fw->booted && (status & JOB_INT_GLOBAL_IF))
		ptdev->fw->booted = true;

	/* Skip on first boot */
	if (old_fw_state) {
		if (ptdev->fw->iface_ops->glb_event_is_fatal(ptdev))
			panthor_fw_set_hanged(ptdev, true);
	}

	wake_up_all(&ptdev->fw->req_waitqueue);

	/* If the FW is not booted, don't process IRQs, just flag the FW as booted. */
	if (!ptdev->fw->booted)
		return;

	/* Clear interrupts before processing FW events.
	 * Otherwise clearing JOB_IRQ might clear new FW events
	 * which might be triggered by FW event handlers.
	 */
	gpu_write(ptdev, JOB_IRQ_REG(ptdev, JOB_INT_CLEAR), status);

	panthor_sched_report_fw_events(ptdev, status);

	panthor_perf_report_irq(ptdev, status);
}
PANTHOR_IRQ_HANDLER(job, JOB, panthor_job_irq_handler);

static int panthor_fw_start(struct panthor_device *ptdev)
{
	bool timedout = false;
#if IS_ENABLED(CONFIG_MALI_MTK_CORE_MASK_SET)
	u64 mcu_core_mask = 0;
#endif /* CONFIG_MALI_MTK_CORE_MASK_SET */

	trace_panthor_device_fw_start(ptdev);

	ptdev->fw->booted = false;
	panthor_job_irq_enable_events(&ptdev->fw->irq, ~0);
	panthor_job_irq_resume(&ptdev->fw->irq);
#if IS_ENABLED(CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG)
	PANTHOR_TLSTREAM_CSFFW_FW_ENABLING(ptdev);
#endif /* CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG */
	gpu_write(ptdev, MCU_CTRL_REG(ptdev, MCU_CONTROL), MCU_CONTROL_AUTO);

	if (!wait_event_timeout(ptdev->fw->req_waitqueue,
				ptdev->fw->booted,
				msecs_to_jiffies(FW_BOOT_TIMEOUT_MS))) {
		if (!ptdev->fw->booted &&
			!(gpu_read(ptdev, JOB_IRQ_REG(ptdev, JOB_INT_RAWSTAT)) & JOB_INT_GLOBAL_IF))
			timedout = true;
	}

	if (timedout) {
		const char *status_str = panthor_fw_mcu_status(ptdev);

		drm_err(&ptdev->base, "Failed to boot MCU (status=%s)",	status_str);
		trace_panthor_device_fw_start_failed(ptdev);
		return -ETIMEDOUT;
	}

#if IS_ENABLED(CONFIG_MALI_MTK_MBRAIN_SUPPORT)
	if (panthor_fw_is_hanging(ptdev))
		ged_mali_event_notify_fence_timeout_event(5566, FENCE_TYPE_DEBUG_FW_INTERNAL_ERROR, 3);
#endif /* CONFIG_MALI_MTK_MBRAIN_SUPPORT */

	panthor_fw_set_hanged(ptdev, false);

#if IS_ENABLED(CONFIG_MALI_MTK_CORE_MASK_SET)
	mcu_core_mask = gpu_read(ptdev, GPU_CSF_MCU_CORE_MASK);
	if (mcu_core_mask != 0)
		mtk_set_mcu_core_mask(mcu_core_mask);
#endif /* CONFIG_MALI_MTK_CORE_MASK_SET */

	trace_panthor_device_fw_enabled(ptdev);
	return 0;
}

static void panthor_fw_stop(struct panthor_device *ptdev)
{
	u32 status;

	trace_panthor_device_fw_stop(ptdev);
#if IS_ENABLED(CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG)
	PANTHOR_TLSTREAM_CSFFW_FW_DISABLING(ptdev);
#endif /* CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG */
	gpu_write(ptdev, MCU_CTRL_REG(ptdev, MCU_CONTROL), MCU_CONTROL_DISABLE);
	if (gpu_read_poll_timeout_atomic(ptdev, MCU_CTRL_REG(ptdev, MCU_STATUS), status,
					 status == MCU_STATUS_DISABLED, 10, FW_STOP_TIMEOUT_US)) {
		drm_err(&ptdev->base, "Failed to stop MCU");
		trace_panthor_device_fw_stop_failed(ptdev);
		return;
	}
#if IS_ENABLED(CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG)
	PANTHOR_TLSTREAM_CSFFW_FW_OFF(ptdev);
#endif /* CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG */
	trace_panthor_device_fw_disabled(ptdev);
}

/**
 * panthor_fw_pre_reset() - Call before a reset.
 * @ptdev: Device.
 * @on_hang: true if the reset was triggered on a GPU hang.
 *
 * If the reset is not triggered on a hang, we try to gracefully halt the
 * MCU, so we can do a fast-reset when panthor_fw_post_reset() is called.
 */
void panthor_fw_pre_reset(struct panthor_device *ptdev, bool on_hang)
{
	/* Make sure we won't be woken up by a ping. */
	cancel_delayed_work_sync(&ptdev->fw->watchdog.ping_work);

	panthor_gpu_metrics_suspend(ptdev);

	ptdev->fw->fast_reset = false;

	if (ptdev->fw->iface_ops->pre_reset)
		ptdev->fw->iface_ops->pre_reset(ptdev, on_hang);

	panthor_fw_stop(ptdev);
	panthor_job_irq_suspend(&ptdev->fw->irq);
	panthor_sched_cancel_fw_events_work(ptdev);
}

/**
 * panthor_fw_post_reset() - Call after a reset.
 * @ptdev: Device.
 *
 * Start the FW. If this is not a fast reset, all FW sections are reloaded to
 * make sure we can recover from a memory corruption.
 *
 * Return: 0 on success, error on failure.
 */
int panthor_fw_post_reset(struct panthor_device *ptdev)
{
	int ret;
#if IS_ENABLED(CONFIG_MALI_MTK_ADAPTIVE_POWER_POLICY)
	struct panthor_am_fw_global_iface *glb_iface = panthor_am_fw_get_glb_iface(ptdev);

	if (ged_gpu_apo_support())
		ged_get_active_time();
#endif /* CONFIG_MALI_MTK_ADAPTIVE_POWER_POLICY */

	if (!panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_FW_SCHED)) {
		/* Make the MCU VM active. */
		ret = panthor_vm_active(ptdev->fw->vm);
		if (ret)
			goto fail_out;
	}

	/* If this is a fast reset, try to start the MCU without reloading
	 * the FW sections. If it fails, go for a full reset.
	 */
	if (ptdev->fw->fast_reset) {
		ptdev->fw->iface_ops->mcu_set_active(ptdev);
		ret = panthor_fw_start(ptdev);
		if (!ret)
			goto out;

		/* Forcibly reset the MCU and force a slow reset, so we get a
		 * fresh boot on the next panthor_fw_start() call.
		 */
		panthor_fw_stop(ptdev);
		ptdev->fw->fast_reset = false;
		drm_err(&ptdev->base, "FW fast reset failed, trying a slow reset");

		if (ptdev->fw->iface_ops->post_reset)
			ptdev->fw->iface_ops->post_reset(ptdev);

		ret = panthor_vm_flush_all(ptdev->fw->vm);
		if (ret) {
			drm_err(&ptdev->base, "FW slow reset failed (couldn't flush FW's AS l2cache)");
			goto fail_out;
		}
	}

	/* Reload all sections, including RO ones. We're not supposed
	 * to end up here anyway, let's just assume the overhead of
	 * reloading everything is acceptable.
	 */
	panthor_reload_fw_sections(ptdev, true);

	ret = panthor_fw_start(ptdev);
	if (ret) {
		drm_err(&ptdev->base, "FW slow reset failed (couldn't start the FW )");
		goto fail_out;
	}

out:
	panthor_gpu_metrics_resume(ptdev);

#ifdef CONFIG_DRM_PANTHOR_FW_SCHED
	if (panthor_has_gpu_access(ptdev)) {
		drm_WARN(&ptdev->base, !panthor_am_fw_mcu_active(ptdev), "MCU not ACTIVE");
		drm_WARN(&ptdev->base, panthor_gpu_db_disabled(ptdev), "db disabled");
	}
#endif
#if IS_ENABLED(CONFIG_MALI_MTK_ADAPTIVE_POWER_POLICY)
	if ((ged_gpu_apo_support() == APO_2_0_NORMAL_SUPPORT) &&
		ged_gpu_apo_api_sync_support() && ged_get_apo_api_boost())
		glb_iface->input_idle_timer.value_ns = API_BOOST_IDLE_TIME_NS;
	else
		glb_iface->input_idle_timer.value_ns = IDLE_HYSTERESIS_NS;
#endif /* CONFIG_MALI_MTK_ADAPTIVE_POWER_POLICY */
	/* We must re-initialize the global interface even on fast-reset. */
	ptdev->fw->iface_ops->init_global_iface(ptdev);

	/* Kick the watchdog. */
	mod_delayed_work(ptdev->reset.wq, &ptdev->fw->watchdog.ping_work,
			 msecs_to_jiffies(PING_INTERVAL_MS));

	return 0;

fail_out:
	trace_panthor_device_power_fw_boot_failed(ptdev);
	return ret;
}

/**
 * struct fw_timeline_state - data needed for parsing timeline events
 */
struct fw_timeline_state {
	/** @ptdev: Device from where events are coming. */
	struct panthor_device *ptdev;
	/** @next_event_id_valid: Is next_event_id valid? */
	bool next_event_id_valid;
	/** @overflow: Is buffer completely filled? */
	bool overflow;
	/** @next_event_id: Expected id of the next event. */
	u16 next_event_id;
};

__printf(5, 6) static void csffw_emit_generic_marker(struct fw_timeline_state *state, char *buf,
		size_t size, u16 msg_id, const char *fmt, ...)
{
	va_list args;
	int i;

	va_start(args, fmt);
	i = vscnprintf(buf, size, fmt, args);
	va_end(args);

	WARN_ONCE(i == size - 1,
			"formatting of csffw message with msg_id=%d doesn't fit into temporary buffer, truncating",
			msg_id);

	trace_panthor_device_generic_marker(state->ptdev, "csffw_timeline", buf);
}

#include "panthor_fw_csffw_tl_emit.h"

static size_t fw_consume_event(struct fw_timeline_state *state, const char *buf, size_t len)
{
	if (len < 4)
		return 0;
	u32 event_header = *(const u32 *)buf;
	u16 event_id = event_header & 0xffff;
	u16 event_size = event_header >> 16;

	buf += 4;
	len -= 4;

	if (len < event_size)
		return 0;

	if (event_id != 0 && state->next_event_id_valid && state->next_event_id != event_id)
		state->overflow = true;
	else
		fw_parse_event(state, buf, event_size);

	state->next_event_id_valid = true;
	state->next_event_id = event_id + 1;
	/* event_id == 0 happens only once, on wraparound next id is 1 */
	if (state->next_event_id == 0)
		state->next_event_id = 1;

	return event_size + 4;
}

static int fw_consume_events(struct fw_timeline_state *state, const char *buf, size_t len)
{
	size_t all = 0, consumed;

	do {
		consumed = fw_consume_event(state, buf, len);

		buf += consumed;
		len -= consumed;
		all += consumed;
	} while (consumed > 0 && !state->overflow);

	return all;
}

/**
 * fw_trace_fn() - TODO docs
 * @arg: pointer to struct panthor_device that spawned this thread function.
 *
 * TODO more detailed docs
 *
 * Return: 0 on success, error on failure.
 */
static int fw_trace_fn(void *arg)
{
	char trace_buf[1024];
	ssize_t nread;
	struct panthor_device *ptdev = arg;
	struct panthor_fw_section *section;
	struct panthor_fw_section_data_buffer *tbuf;
	size_t off = 0;
	struct fw_timeline_state state;

	if (!ptdev || !ptdev->fw)
		return -EINVAL;

	section = ptdev->fw->timeline_section;
	if (!section)
		return -EINVAL;

	tbuf = (struct panthor_fw_section_data_buffer *)(section->data);
	if (!tbuf)
		return -EINVAL;

	state.ptdev = ptdev;
	state.next_event_id_valid = false;
	state.overflow = false;
	state.next_event_id = 0;

	while (!kthread_should_stop()) {
		nread = panthor_fw_data_buffer_read(ptdev, section, tbuf, trace_buf + off,
						sizeof(trace_buf) - off);

		if (nread < 0) {
			drm_err(&ptdev->base,
				"Failed to read from data buffer, err = %zd\n", nread);
			return nread;
		}

		if (nread == 0) {
			usleep_range_idle(500, 1000);
			continue;
		}

		nread += off;

		size_t consumed = fw_consume_events(&state, trace_buf, nread);

		if (consumed != nread) {
			memmove(&trace_buf[0], &trace_buf[consumed], nread - consumed);
			off = nread - consumed;
		} else {
			off = 0;
		}

		if (state.overflow) {
			drm_err(&ptdev->base, "CSFFW overflow, dropping whole buffer\n");
			*(tbuf->extract_cpu_va) = *(tbuf->insert_cpu_va);
			state.overflow = false;
			state.next_event_id_valid = false;
			off = 0;
		}
	}

	return 0;
}

/**
 * panthor_fw_enable_trace() - TODO docs
 * @ptdev: Device.
 *
 * TODO more detailed docs
 *
 * Return: 0 on success, error on failure.
 */
int panthor_fw_enable_trace(struct panthor_device *ptdev)
{
	struct task_struct *task;

	drm_WARN_ON_ONCE(&ptdev->base, ptdev->fw_trace_task);
	task = kthread_create(fw_trace_fn, ptdev, "panthor-fw-trace");
	if (IS_ERR(task))
		return -EINVAL;
#if IS_ENABLED(CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG)
	atomic_set(&ptdev->timeline_flags, 1);
#endif /* CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG */
	ptdev->fw_trace_task = get_task_struct(task);
	wake_up_process(task);
	return 0;
}

/**
 * panthor_fw_disable_trace() - TODO docs
 * @ptdev: Device.
 *
 * TODO more detailed docs
 */
void panthor_fw_disable_trace(struct panthor_device *ptdev)
{
	struct task_struct *task = ptdev->fw_trace_task;

	if (!task)
		return;

	kthread_stop(task);
#if IS_ENABLED(CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG)
	atomic_set(&ptdev->timeline_flags, 0);
#endif /* CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG */
	ptdev->fw_trace_task = NULL;
	put_task_struct(task);
}

static void panthor_fw_destroy_memory_sections(struct panthor_device *ptdev)
{
	struct panthor_fw_section *section;

	list_for_each_entry(section, &ptdev->fw->sections, node) {
		switch (section->type) {
		case CSF_FW_BINARY_ENTRY_TYPE_IFACE:
			if (section->flags & CSF_FW_BINARY_IFACE_ENTRY_FULLY_BACKED) {
				struct panthor_fw_section_iface *iface = section->data;

				panthor_vm_unmap_range(ptdev->fw->vm,
							   iface->va.start,
							   iface->va.end - iface->va.start);
			}
			fallthrough;
		case CSF_FW_BINARY_ENTRY_TYPE_DATA_BUFFER:
			panthor_kernel_bo_destroy(section->mem);
			section->mem = NULL;
			break;
		default:
			break;
		}
	}
}

/**
 * panthor_gpu_metrics_read() - read GPU metric events from FW
 * @ptdev: pointer to struct panthor_device.
 *
 * Return: the number of bytes available in the buffer or -errno if failed
 */
ssize_t panthor_gpu_metrics_read(struct panthor_device *ptdev)
{
	struct panthor_gpu_metrics_data *data = &ptdev->gpu_metrics->data;
	struct panthor_fw_section *section;
	struct panthor_fw_section_data_buffer *data_buf;
	ssize_t nread;

	if (!ptdev->gpu_metrics->task)
		return 0;

	section = ptdev->fw->gpu_metrics_section;
	data_buf = (struct panthor_fw_section_data_buffer *)(section->data);

	nread =	panthor_fw_data_buffer_read(ptdev, section, data_buf,
					data->data + data->off,
					sizeof(data->data) - data->off);

	if (nread < 0) {
		drm_err(&ptdev->base,
			"Failed to read from data buffer, err = %zd\n", nread);
		return nread;
	}

	if (nread == 0)
		return 0;

	data->off += nread;

	return data->off;
}

/**
 * panthor_gpu_metrics_reset() - reset GPU metrics raw data state
 * @ptdev: pointer to struct panthor_device.
 */
void panthor_gpu_metrics_reset(struct panthor_device *ptdev)
{
	struct panthor_fw_section *section = ptdev->fw->gpu_metrics_section;
	struct panthor_fw_section_data_buffer *data_buf =
		(struct panthor_fw_section_data_buffer *)(section->data);
	struct panthor_gpu_metrics_data *data = &ptdev->gpu_metrics->data;

	*(data_buf->extract_cpu_va) = *(data_buf->insert_cpu_va);
	data->off = 0;
}

/**
 * panthor_gpu_metrics_fn() - GPU metrics thread main entry
 * @arg: pointer to struct panthor_device that spawned this thread function.
 *
 * Periodically drains the GPU metrics buffer.
 *
 * Return: 0 on success, -errno on failure.
 */
int panthor_gpu_metrics_fn(void *arg)
{
	struct panthor_device *ptdev = arg;
	struct panthor_fw_section *section;

	/* Note: ptdev->fw and ptdev->fw->gpu_metrics_section
	 * must be not NULL because they are needed later.
	 */
	if (!ptdev || !ptdev->fw)
		return -EINVAL;

	section = ptdev->fw->gpu_metrics_section;
	if (!section || !section->data)
		return -EINVAL;

	return panthor_gpu_metrics_kthread(ptdev);
}

/**
 * panthor_fw_unplug() - Called when the device is unplugged.
 * @ptdev: Device.
 *
 * This function must make sure all pending operations are flushed before
 * will release device resources, thus preventing any interaction with
 * the HW.
 *
 * If there is still FW-related work running after this function returns,
 * they must use drm_dev_{enter,exit}() and skip any HW access when
 * drm_dev_enter() returns false.
 */
void panthor_fw_unplug(struct panthor_device *ptdev)
{
	cancel_delayed_work_sync(&ptdev->fw->watchdog.ping_work);

	panthor_fw_disable_trace(ptdev);

	if (!IS_ENABLED(CONFIG_PM) || pm_runtime_active(ptdev->base.dev)) {
		/* Make sure the IRQ handler cannot be called after this point. */
		if (ptdev->fw->irq.irq)
			panthor_job_irq_suspend(&ptdev->fw->irq);

		/*
		 * Make sure any FW event work triggered by the IRQ handler
		 * is cancelled before the FW interfaces are unmapped.
		 */
		panthor_sched_cancel_fw_events_work(ptdev);

#ifndef CONFIG_DRM_PANTHOR_FW_SCHED
		if (ptdev->fw->iface_ops->wait_mcu_active(ptdev)) {
			ptdev->fw->iface_ops->halt_mcu(ptdev);
			if (ptdev->fw->iface_ops->wait_mcu_halted(ptdev))
				drm_warn(&ptdev->base, "Failed to halt MCU on unplug");
		}
#endif

		panthor_fw_stop(ptdev);
	}

	/* We intentionally don't call panthor_vm_idle() and let
	 * panthor_mmu_unplug() release the AS we acquired with
	 * panthor_vm_active() so we don't have to track the VM active/idle
	 * state to keep the active_refcnt balanced.
	 */
	if (ptdev->fw->iface_ops->free_ifaces)
		ptdev->fw->iface_ops->free_ifaces(ptdev);

	panthor_kernel_bo_destroy(ptdev->fw->glb_user_output_block_kbo);
	ptdev->fw->glb_user_output_block_kbo = NULL;
	panthor_fw_destroy_memory_sections(ptdev);

	panthor_kernel_bo_destroy(ptdev->fw->data_buf_ptr_kbo);
	ptdev->fw->data_buf_ptr_kbo = NULL;

	panthor_fw_free_dummy_csg_priv_page(ptdev);
	panthor_vm_put(ptdev->fw->vm);
#if IS_ENABLED(CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG)
	PANTHOR_TLSTREAM_L2_STATE(ptdev, MTK_TL_L2_TRANS_TO_OFF);
#endif /* CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG */
	if (!IS_ENABLED(CONFIG_PM) || pm_runtime_active(ptdev->base.dev))
		ptdev->hw->ops.l2_power_off(ptdev);
#if IS_ENABLED(CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG)
	PANTHOR_TLSTREAM_L2_STATE(ptdev, MTK_TL_L2_OFF);
#endif /* CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG */
}

void panthor_fw_mcu_status_changed(struct panthor_device *ptdev)
{
	wake_up_all(&ptdev->fw->req_waitqueue);
}

static void panthor_fw_ping(struct panthor_device *ptdev)
{
	struct panthor_fw_global_iface *glb_iface = panthor_fw_get_glb_iface(ptdev);

	panthor_fw_toggle_reqs(ptdev->fw_glb_iface_lock, glb_iface, req, ack, GLB_PING);
	gpu_write(ptdev, CSF_DOORBELL(CSF_GLB_DOORBELL_ID), 1);
}

static void panthor_fw_ping_work(struct work_struct *work)
{
	struct panthor_fw *fw = container_of(work, struct panthor_fw, watchdog.ping_work.work);
	struct panthor_device *ptdev = fw->irq.ptdev;

	if (panthor_device_reset_is_pending(ptdev))
		return;

	if (ptdev->fw->iface_ops->toggle_ping_req(ptdev)) {
		panthor_device_schedule_reset(ptdev);
		drm_err(&ptdev->base, "FW ping timeout, scheduling a reset");
	} else {
		mod_delayed_work(ptdev->reset.wq, &fw->watchdog.ping_work,
				 msecs_to_jiffies(PING_INTERVAL_MS));
	}
}

static void panthor_fw_init_iface_fops(struct panthor_device *ptdev)
{
#ifdef CONFIG_DRM_PANTHOR_FW_SCHED
		panthor_am_fw_init_iface_ops(ptdev);
#else
		panthor_csf_fw_init_iface_ops(ptdev);
#endif
}

/**
 * panthor_fw_init() - Initialize FW related data.
 * @ptdev: Device.
 *
 * Return: 0 on success, a negative error code otherwise.
 */
int panthor_fw_init(struct panthor_device *ptdev)
{
	struct panthor_fw *fw;
	int ret, irq;
	u32 va_bits = ptdev->props->mmu_va_bits;
	u64 full_va_range = 1ull << va_bits;

	fw = drmm_kzalloc(&ptdev->base, sizeof(*fw), GFP_KERNEL);
	if (!fw)
		return -ENOMEM;

	ptdev->fw = fw;
	init_waitqueue_head(&fw->req_waitqueue);
	INIT_LIST_HEAD(&fw->sections);
	INIT_DELAYED_WORK(&fw->watchdog.ping_work, panthor_fw_ping_work);
	ptdev->fw->dummy_csg_priv_kbo = NULL;

	irq = platform_get_irq_byname(to_platform_device(ptdev->base.dev),
					  ptdev->hw->map.job_irq.name);
	if (irq <= 0)
		return -ENODEV;

	ret = panthor_request_job_irq(ptdev, &fw->irq, irq, 0);
	if (ret) {
		drm_err(&ptdev->base, "failed to request job irq");
		return ret;
	}
#if IS_ENABLED(CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG)
	PANTHOR_TLSTREAM_L2_STATE(ptdev, MTK_TL_L2_TRANS_TO_ON);
#endif /* CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG */
	ret = ptdev->hw->ops.l2_power_on(ptdev);
#if IS_ENABLED(CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG)
	PANTHOR_TLSTREAM_L2_STATE(ptdev, MTK_TL_L2_ON);
#endif /* CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG */
	if (ret)
		return ret;

	fw->vm = panthor_vm_create(ptdev, true,
				   0, full_va_range,
				   CSF_MCU_SHARED_REGION_START,
				   CSF_MCU_SHARED_REGION_SIZE);
	if (IS_ERR(fw->vm)) {
		ret = PTR_ERR(fw->vm);
		fw->vm = NULL;
		goto err_l2_poweroff;
	}

	panthor_fw_init_iface_fops(ptdev);

	ret = panthor_fw_load(ptdev);
	if (ret)
		goto err_fw_load;

	if (panthor_fw_log_enable) {
		ret = panthor_fw_patch_logging_calls(ptdev);
		if (ret) {
			drm_err(&ptdev->base, "Patch FW log callsites failed\n");
			goto err_fw_load;
		}
	}

	ret = panthor_fw_init_patch_data_buf(ptdev);
	if (ret) {
		drm_err(&ptdev->base, "Data buffers patch failed\n");
		goto err_fw_load;
	}

	ret = panthor_fw_allocate_sections(ptdev);
	if (ret)
		goto err_data_buf;

	ret = panthor_fw_active_mcu_vm(ptdev, fw->vm);
	if (ret)
		/* The MMU_unplug deals with the VM disabling */
		goto err_data_buf;

	ret = panthor_fw_start(ptdev);
	if (ret)
		goto err_data_buf;

	ret = ptdev->fw->iface_ops->init_ifaces(ptdev);
	if (ret)
		goto err_fw_stop;

	ptdev->fw->iface_ops->init_global_iface(ptdev);

	/* Kick the watchdog. */
	mod_delayed_work(ptdev->reset.wq, &ptdev->fw->watchdog.ping_work,
			 msecs_to_jiffies(PING_INTERVAL_MS));

#if IS_ENABLED(CONFIG_MALI_MTK_COMMON)
	dev_info(ptdev->base.dev, "CSF firmware was successfully initialized by process '%s'", current->comm);

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
	mtk_logbuffer_type_print(ptdev, MTK_LOGBUFFER_TYPE_EXCEPTION,
		"[%llxt] CSF firmware was successfully initialized by process '%s'\n",
		mtk_logbuffer_get_timestamp(ptdev), current->comm);
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
#endif /* CONFIG_MALI_MTK_COMMON */

	return 0;

err_fw_stop:
	/* Make sure the JOB IRQ handler cannot be called */
	panthor_job_irq_suspend(&ptdev->fw->irq);
	panthor_fw_stop(ptdev);
err_data_buf:
	panthor_kernel_bo_destroy(ptdev->fw->data_buf_ptr_kbo);
	ptdev->fw->data_buf_ptr_kbo = NULL;
err_fw_load:
	panthor_fw_destroy_memory_sections(ptdev);
	panthor_fw_free_dummy_csg_priv_page(ptdev);
	panthor_vm_put(ptdev->fw->vm);
	ptdev->fw->vm = NULL;
err_l2_poweroff:
#if IS_ENABLED(CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG)
	PANTHOR_TLSTREAM_L2_STATE(ptdev, MTK_TL_L2_TRANS_TO_OFF);
#endif /* CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG */
	ptdev->hw->ops.l2_power_off(ptdev);
#if IS_ENABLED(CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG)
	PANTHOR_TLSTREAM_L2_STATE(ptdev, MTK_TL_L2_OFF);
#endif /* CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG */
	return ret;
}

void panthor_fw_set_hanged(struct panthor_device *ptdev, bool value)
{
	ptdev->fw->hanged = value;
}

bool panthor_fw_is_hanging(struct panthor_device *ptdev)
{
	return ptdev->fw->hanged;
}

int panthor_fw_gpu_suspend(struct panthor_device *ptdev)
{
	KUNIT_STATIC_STUB_REDIRECT(panthor_fw_gpu_suspend, ptdev);
	int ret = 0;
	/* Make sure the ping work doesn't run after GPU suspend */
	cancel_delayed_work_sync(&ptdev->fw->watchdog.ping_work);

	if (ptdev->fw->iface_ops->gpu_suspend)
		ret = ptdev->fw->iface_ops->gpu_suspend(ptdev);

	if (ret) {
		panthor_fw_stop(ptdev);
		panthor_device_schedule_reset(ptdev);
	}

	return ret;
}

int panthor_fw_pmode_exit_wait_event_timeout(struct panthor_device *ptdev)
{
	int ret = 0;

	/* Send PING request to force an exit */
	panthor_fw_ping(ptdev);

	ret = wait_event_timeout(ptdev->fw->req_waitqueue,
			!(gpu_read(ptdev, GPU_CTRL_REG(ptdev, GPU_STATUS)) &
			GPU_STATUS_PROTM_ACTIVE),
			msecs_to_jiffies(500));

	if (!ret) {
		drm_err(&ptdev->base, "Wait for forced protected mode exit timed out");
		panthor_device_schedule_reset(ptdev);
		return -ETIMEDOUT;
	}

	return 0;
}

/* Wait for protm to exit before locking a region
 * if it does not exit in a reasonable amount of time, force exit.
 */
void panthor_fw_pmode_exit_sync(struct panthor_device *ptdev)
{
	u32 status;

	/* Busy-wait (5ms) for FW to exit protected mode on its own */
	if (!gpu_read_poll_timeout_atomic(ptdev, GPU_CTRL_REG(ptdev, GPU_STATUS), status,
					  !(status & GPU_STATUS_PROTM_ACTIVE), 10,
					  GPU_EXIT_PROTM_TIMEOUT_US))
		return;

	panthor_fw_pmode_exit_wait_event_timeout(ptdev);
}

MODULE_FIRMWARE("arm/mali/arch10.8/mali_csffw.bin");
MODULE_FIRMWARE("arm/mali/arch10.10/mali_csffw.bin");
MODULE_FIRMWARE("arm/mali/arch10.12/mali_csffw.bin");
MODULE_FIRMWARE("arm/mali/arch11.8/mali_csffw.bin");
MODULE_FIRMWARE("arm/mali/arch12.8/mali_csffw.bin");
MODULE_FIRMWARE("arm/mali/arch13.8/mali_csffw.bin");
MODULE_FIRMWARE("arm/mali/arch14.8/mali_csffw.bin");
MODULE_FIRMWARE("arm/mali/arch15.0/mali_csffw.bin");
MODULE_FIRMWARE("arm/mali/arch15.8/mali_csffw.bin");
