// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#include <linux/types.h>
#include <linux/module.h>
#include <linux/of_platform.h>
#include <linux/debugfs.h>

#include <drm/drm_auth.h>
#include <drm/drm_debugfs.h>
#include <drm/drm_drv.h>
#include <drm/drm_exec.h>
#include <drm/drm_file.h>
#include <drm/drm_ioctl.h>
#include <drm/drm_syncobj.h>
#include <drm/drm_utils.h>

#include "panthor_drv.h"
#include "panthor_device.h"
#include "mtk_platform_debug_iter_cshw_dump.h"

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
#include "mtk_platform_logbuffer.h"
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */

#define CSHW_BASE 0x0030000
#define CSHW_CSHWIF_0 0x4000 /* () CSHWIF 0 registers */
#define CSHWIF(n) (CSHW_BASE + CSHW_CSHWIF_0 + (n)*256)
#define CSHWIF_REG(n, r) (CSHWIF(n) + r)

#define CSHW_CTRL_REG(r)     (CSHW_BASE + 0x0000 + r)
#define CSHW_IT_COMP_REG(r)  (CSHW_BASE + 0x1000 + r)
#define CSHW_IT_FRAG_REG(r)  (CSHW_BASE + 0x2000 + r)
#define CSHW_IT_TILER_REG(r) (CSHW_BASE + 0x3000 + r)
#define CSHW_IT_NEURAL_REG(r)(CSHW_BASE + 0x7000 + r)

#define   GPU_FEATURES_NEURAL_ENGINE			BIT(4)

struct iter_info {
    u32 ctrl;
    u32 status;
    u32 jasid;
    u64 ep_allow;
    u64 ep_ready;
    u32 irq_raw;
    u32 irq_status;
    u32 ep_evt_status;
    u32 block_sb_entry;
    u32 fault_status;
    u32 queue_count;
};

struct hwif_info {
    u32 status;
    u32 jasid;
    u64 emul_instr;
    u32 wait_status;
    u32 sb_set_sel;
    u32 sb_sel;
    u32 cmd_counter;
    u32 evt_raw;
    u32 evt_irq_status;
    u32 evt_halt_status;
    u32 fault_status;
    u64 fault_addr;
};

static void dump_iter_registers_locked(struct panthor_device *ptdev,
                                       const struct mtk_common_debug_args *args)
{
    // comp, frag, tiler, neural
    struct iter_info iter_info[4];
    u32 base_iter_reg[4] = {
        CSHW_BASE + 0x1000,
        CSHW_BASE + 0x2000,
        CSHW_BASE + 0x3000,
        CSHW_BASE + 0x7000
    };
    bool has_ne = false;
    int i = 0;
    char prefix_buf[32] = "";
    const char *prefix = "";

    if (IS_ERR_OR_NULL(ptdev))
        return;

    if (!panthor_has_gpu_access(ptdev))
        return;

    if (args && (args->flags & MTK_DBG_ARG_FLAG_FST_SEQ)) {
        scnprintf(prefix_buf, sizeof(prefix_buf), "[FST_SEQ_%u] ", args->fst_seq);
        prefix = prefix_buf;
    }

    has_ne = ptdev->gpu_info.gpu_features & GPU_FEATURES_NEURAL_ENGINE;

    if (pm_runtime_get_if_in_use(ptdev->base.dev) > 0) {
        // comp, frag, tiler
        for (i = 0; i < 3; ++i) {
            iter_info[i].ctrl = gpu_read(ptdev, (base_iter_reg[i] + 0x0));
            iter_info[i].status = gpu_read(ptdev, (base_iter_reg[i] + 0x4));
            iter_info[i].jasid = gpu_read(ptdev, (base_iter_reg[i] + 0x8));
            iter_info[i].ep_allow = (u64)gpu_read(ptdev, (base_iter_reg[i] + 0x10)) | ((u64)gpu_read(ptdev, (base_iter_reg[i] + 0x14)) << 32);
            iter_info[i].ep_ready = (u64)gpu_read(ptdev, (base_iter_reg[i] + 0x18)) | ((u64)gpu_read(ptdev, (base_iter_reg[i] + 0x1C)) << 32);
            iter_info[i].irq_raw = gpu_read(ptdev, (base_iter_reg[i] + 0xD0));
            iter_info[i].irq_status = gpu_read(ptdev, (base_iter_reg[i] + 0xDC));
            iter_info[i].ep_evt_status = gpu_read(ptdev, (base_iter_reg[i] + 0xA4));
            iter_info[i].block_sb_entry = gpu_read(ptdev, (base_iter_reg[i] + 0xA0));
            iter_info[i].fault_status = gpu_read(ptdev, (base_iter_reg[i] + 0xE0));
            iter_info[i].queue_count = gpu_read(ptdev, (base_iter_reg[i] + 0x20));
        }
        if (has_ne) {
            int ne_idx = 3;
            iter_info[ne_idx].ctrl = gpu_read(ptdev, (base_iter_reg[ne_idx] + 0x0));
            iter_info[ne_idx].status = gpu_read(ptdev, (base_iter_reg[ne_idx] + 0x4));
            iter_info[ne_idx].jasid = gpu_read(ptdev, (base_iter_reg[ne_idx] + 0x8));
            iter_info[ne_idx].ep_allow = (u64)gpu_read(ptdev, (base_iter_reg[ne_idx] + 0x10)) | ((u64)gpu_read(ptdev, (base_iter_reg[ne_idx] + 0x14)) << 32);
            iter_info[ne_idx].ep_ready = (u64)gpu_read(ptdev, (base_iter_reg[ne_idx] + 0x18)) | ((u64)gpu_read(ptdev, (base_iter_reg[ne_idx] + 0x1C)) << 32);
            iter_info[ne_idx].irq_raw = gpu_read(ptdev, (base_iter_reg[ne_idx] + 0xD0));
            iter_info[ne_idx].irq_status = gpu_read(ptdev, (base_iter_reg[ne_idx] + 0xDC));
            iter_info[ne_idx].ep_evt_status = gpu_read(ptdev, (base_iter_reg[ne_idx] + 0xA4));
            iter_info[ne_idx].block_sb_entry = gpu_read(ptdev, (base_iter_reg[ne_idx] + 0xA0));
            iter_info[ne_idx].fault_status = gpu_read(ptdev, (base_iter_reg[ne_idx] + 0xE0));
            iter_info[ne_idx].queue_count = gpu_read(ptdev, (base_iter_reg[ne_idx] + 0x20));
        }

        // dump register here
        dev_err(ptdev->base.dev, "%sCompute  CTRL: %x STATUS: %x JASID: %u EP_ALLOW: %llx EP_READY: %llx IRQ_RAW: %8x IRQ_STATUS: %8x EP_EVT_STATUS: %x BLOCKED_SB_ENTRY: %8x FAULT_STATUS %x QUEUE_COUNT %x",
            prefix,
            iter_info[0].ctrl, iter_info[0].status, iter_info[0].jasid, iter_info[0].ep_allow, iter_info[0].ep_ready,
            iter_info[0].irq_raw, iter_info[0].irq_status, iter_info[0].ep_evt_status, iter_info[0].block_sb_entry,
            iter_info[0].fault_status, iter_info[0].queue_count);
        dev_err(ptdev->base.dev, "%sFragment CTRL: %x STATUS: %x JASID: %u EP_ALLOW: %llx EP_READY: %llx IRQ_RAW: %8x IRQ_STATUS: %8x EP_EVT_STATUS: %x BLOCKED_SB_ENTRY: %8x FAULT_STATUS %x QUEUE_COUNT %x",
            prefix,
            iter_info[1].ctrl, iter_info[1].status, iter_info[1].jasid, iter_info[1].ep_allow, iter_info[1].ep_ready,
            iter_info[1].irq_raw, iter_info[1].irq_status, iter_info[1].ep_evt_status, iter_info[1].block_sb_entry,
            iter_info[1].fault_status, iter_info[1].queue_count);
        dev_err(ptdev->base.dev, "%sTiler    CTRL: %x STATUS: %x JASID: %u EP_ALLOW: %llx EP_READY: %llx IRQ_RAW: %8x IRQ_STATUS: %8x EP_EVT_STATUS: %x BLOCKED_SB_ENTRY: %8x FAULT_STATUS %x QUEUE_COUNT %x",
            prefix,
            iter_info[2].ctrl, iter_info[2].status, iter_info[2].jasid, iter_info[2].ep_allow, iter_info[2].ep_ready,
            iter_info[2].irq_raw, iter_info[2].irq_status, iter_info[2].ep_evt_status, iter_info[2].block_sb_entry,
            iter_info[2].fault_status, iter_info[2].queue_count);
        if (has_ne) {
            dev_err(ptdev->base.dev, "%sNEURAL    CTRL: %x STATUS: %x JASID: %u EP_ALLOW: %llx EP_READY: %llx IRQ_RAW: %8x IRQ_STATUS: %8x EP_EVT_STATUS: %x BLOCKED_SB_ENTRY: %8x FAULT_STATUS %x QUEUE_COUNT %x",
                prefix,
                iter_info[3].ctrl, iter_info[3].status, iter_info[3].jasid, iter_info[3].ep_allow, iter_info[3].ep_ready,
                iter_info[3].irq_raw, iter_info[3].irq_status, iter_info[3].ep_evt_status, iter_info[3].block_sb_entry,
                iter_info[3].fault_status, iter_info[3].queue_count);
        }
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
        mtk_logbuffer_type_print(ptdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION,
            "%sCompute  CTRL: %x STATUS: %x JASID: %u EP_ALLOW: %llx EP_READY: %llx IRQ_RAW: %8x IRQ_STATUS: %8x EP_EVT_STATUS: %x BLOCKED_SB_ENTRY: %8x FAULT_STATUS %x QUEUE_COUNT %x\n",
            prefix,
            iter_info[0].ctrl, iter_info[0].status, iter_info[0].jasid, iter_info[0].ep_allow, iter_info[0].ep_ready,
            iter_info[0].irq_raw, iter_info[0].irq_status, iter_info[0].ep_evt_status, iter_info[0].block_sb_entry,
            iter_info[0].fault_status, iter_info[0].queue_count);
        mtk_logbuffer_type_print(ptdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION,
            "%sFragment CTRL: %x STATUS: %x JASID: %u EP_ALLOW: %llx EP_READY: %llx IRQ_RAW: %8x IRQ_STATUS: %8x EP_EVT_STATUS: %x BLOCKED_SB_ENTRY: %8x FAULT_STATUS %x QUEUE_COUNT %x\n",
            prefix,
            iter_info[1].ctrl, iter_info[1].status, iter_info[1].jasid, iter_info[1].ep_allow, iter_info[1].ep_ready,
            iter_info[1].irq_raw, iter_info[1].irq_status, iter_info[1].ep_evt_status, iter_info[1].block_sb_entry,
            iter_info[1].fault_status, iter_info[1].queue_count);
        mtk_logbuffer_type_print(ptdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION,
            "%sTiler    CTRL: %x STATUS: %x JASID: %u EP_ALLOW: %llx EP_READY: %llx IRQ_RAW: %8x IRQ_STATUS: %8x EP_EVT_STATUS: %x BLOCKED_SB_ENTRY: %8x FAULT_STATUS %x QUEUE_COUNT %x\n",
            prefix,
            iter_info[2].ctrl, iter_info[2].status, iter_info[2].jasid, iter_info[2].ep_allow, iter_info[2].ep_ready,
            iter_info[2].irq_raw, iter_info[2].irq_status, iter_info[2].ep_evt_status, iter_info[2].block_sb_entry,
            iter_info[2].fault_status, iter_info[2].queue_count);
        if (has_ne) {
            mtk_logbuffer_type_print(ptdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION,
                "%sNEURAL    CTRL: %x STATUS: %x JASID: %u EP_ALLOW: %llx EP_READY: %llx IRQ_RAW: %8x IRQ_STATUS: %8x EP_EVT_STATUS: %x BLOCKED_SB_ENTRY: %8x FAULT_STATUS %x QUEUE_COUNT %x\n",
                prefix,
                iter_info[3].ctrl, iter_info[3].status, iter_info[3].jasid, iter_info[3].ep_allow, iter_info[3].ep_ready,
                iter_info[3].irq_raw, iter_info[3].irq_status, iter_info[3].ep_evt_status, iter_info[3].block_sb_entry,
                iter_info[3].fault_status, iter_info[3].queue_count);
        }
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
        pm_runtime_put_autosuspend(ptdev->base.dev);
    } else {
        dev_err(ptdev->base.dev, "%sskip dump_iter_registers due to GPU not in use", prefix);
    }
}

static void dump_hwif_registers_locked(struct panthor_device *ptdev,
                                       const struct mtk_common_debug_args *args)
{
	int i = 0;
    struct hwif_info hwif_info;
    uint32_t nr_hw_interfaces = 6;
    bool has_ne = false;
    char prefix_buf[32] = "";
    const char *prefix = "";

    if (IS_ERR_OR_NULL(ptdev))
        return;

    if (!panthor_has_gpu_access(ptdev))
        return;

    if (args && (args->flags & MTK_DBG_ARG_FLAG_FST_SEQ)) {
        scnprintf(prefix_buf, sizeof(prefix_buf), "[FST_SEQ_%u] ", args->fst_seq);
        prefix = prefix_buf;
    }

    has_ne = ptdev->gpu_info.gpu_features & GPU_FEATURES_NEURAL_ENGINE;

    dev_err(ptdev->base.dev, "%sdump_hwif_registers", prefix);
    if (pm_runtime_get_if_in_use(ptdev->base.dev) > 0) {
        for (i = 0; (i < nr_hw_interfaces); i++) {
            u32 comp_iter = 0;
            u32 frag_iter = 0;
            u32 tiler_iter = 0;
            u32 neural_iter = 0;
            u64 cmd_ptr = gpu_read(ptdev, CSHWIF_REG(i, 0x0)) |
                ((u64)gpu_read(ptdev, CSHWIF_REG(i, 0x4)) << 32);
            u64 cmd_ptr_end = gpu_read(ptdev, CSHWIF_REG(i, 0x8)) |
                ((u64)gpu_read(ptdev, CSHWIF_REG(i, 0xC)) << 32);
            int as_nr = gpu_read(ptdev, CSHWIF_REG(i, 0x34));

            if (!cmd_ptr)
                continue;

            hwif_info.status = gpu_read(ptdev, CSHWIF_REG(i, 0x24));
            hwif_info.jasid = gpu_read(ptdev, CSHWIF_REG(i, 0x34));
            hwif_info.emul_instr = (u64)gpu_read(ptdev, CSHWIF_REG(i, 0x60)) | ((u64)gpu_read(ptdev, CSHWIF_REG(i, 0x64)) << 32);
            hwif_info.wait_status = gpu_read(ptdev, CSHWIF_REG(i, 0x74));
            hwif_info.sb_set_sel = gpu_read(ptdev, CSHWIF_REG(i, 0x78));
            hwif_info.sb_sel = gpu_read(ptdev, CSHWIF_REG(i, 0x7C));

            hwif_info.cmd_counter = gpu_read(ptdev, CSHWIF_REG(i, 0x80));
            hwif_info.evt_raw = gpu_read(ptdev, CSHWIF_REG(i, 0x98));
            hwif_info.evt_irq_status = gpu_read(ptdev, CSHWIF_REG(i, 0xA4));
            hwif_info.evt_halt_status = gpu_read(ptdev, CSHWIF_REG(i, 0xAC));
            hwif_info.fault_status = gpu_read(ptdev, CSHWIF_REG(i, 0xB0));
            hwif_info.fault_addr = (u64)gpu_read(ptdev, CSHWIF_REG(i, 0xB8)) | ((u64)gpu_read(ptdev, CSHWIF_REG(i, 0xBC)) << 32);

            comp_iter = gpu_read(ptdev, CSHWIF_REG(i, 0x28));
            frag_iter = gpu_read(ptdev, CSHWIF_REG(i, 0x2C));
            tiler_iter = gpu_read(ptdev, CSHWIF_REG(i, 0x30));
            if (has_ne)
                neural_iter = gpu_read(ptdev, CSHWIF_REG(i, 0x38));

            dev_err(ptdev->base.dev, "%sRegister dump of CSHWIF %d", prefix, i);
            dev_err(ptdev->base.dev, "%sCMD_PTR: %llx CMD_PTR_END: %llx STATUS: %x JASID: %x EMUL_INSTR: %llx WAIT_STATUS: %x SB_SET_SEL: %x SB_SEL: %x",
                prefix,
                cmd_ptr, cmd_ptr_end, hwif_info.status, hwif_info.jasid, hwif_info.emul_instr,
                hwif_info.wait_status, hwif_info.sb_set_sel, hwif_info.sb_sel);
            dev_err(ptdev->base.dev, "%sCMD_COUNTER: %x EVT_RAW: %x EVT_IRQ_STATUS: %x EVT_HALT_STATUS: %x FAULT_STATUS: %x FAULT_ADDR: %llx",
                prefix,
                hwif_info.cmd_counter, hwif_info.evt_raw, hwif_info.evt_irq_status, hwif_info.evt_halt_status,
                hwif_info.fault_status, hwif_info.fault_addr);
            if (has_ne) {
                dev_err(ptdev->base.dev, "%sITER_COMPUTE: %x ITER_FRAGMENT: %x ITER_TILER: %x ITER_NEURAL: %x",
                    prefix,
                    comp_iter, frag_iter, tiler_iter, neural_iter);
            } else {
                dev_err(ptdev->base.dev, "%sITER_COMPUTE: %x ITER_FRAGMENT: %x ITER_TILER: %x",
                    prefix,
                    comp_iter, frag_iter, tiler_iter);
            }
            dev_err(ptdev->base.dev, "\n");
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER)
            mtk_logbuffer_type_print(ptdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION,
                "%sRegister dump of CSHWIF %d\n", prefix, i);
            mtk_logbuffer_type_print(ptdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION,
                "%sCMD_PTR: %llx CMD_PTR_END: %llx STATUS: %x JASID: %x EMUL_INSTR: %llx WAIT_STATUS: %x SB_SET_SEL: %x SB_SEL: %x\n",
                prefix,
                cmd_ptr, cmd_ptr_end, hwif_info.status, hwif_info.jasid, hwif_info.emul_instr,
                hwif_info.wait_status, hwif_info.sb_set_sel, hwif_info.sb_sel);
            mtk_logbuffer_type_print(ptdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION,
                "%sCMD_COUNTER: %x EVT_RAW: %x EVT_IRQ_STATUS: %x EVT_HALT_STATUS: %x FAULT_STATUS: %x FAULT_ADDR: %llx\n",
                prefix,
                hwif_info.cmd_counter, hwif_info.evt_raw, hwif_info.evt_irq_status, hwif_info.evt_halt_status,
                hwif_info.fault_status, hwif_info.fault_addr);
            if (has_ne) {
                mtk_logbuffer_type_print(ptdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION,
                    "%sITER_COMPUTE: %x ITER_FRAGMENT: %x ITER_TILER: %x ITER_NEURAL: %x\n",
                    prefix,
                    comp_iter, frag_iter, tiler_iter, neural_iter);
            } else {
                mtk_logbuffer_type_print(ptdev, MTK_LOGBUFFER_TYPE_CRITICAL | MTK_LOGBUFFER_TYPE_EXCEPTION,
                    "%sITER_COMPUTE: %x ITER_FRAGMENT: %x ITER_TILER: %x\n",
                    prefix,
                    comp_iter, frag_iter, tiler_iter);
            }
#endif /* CONFIG_MALI_MTK_LOG_BUFFER */
        }
        pm_runtime_put_autosuspend(ptdev->base.dev);
    } else {
        dev_err(ptdev->base.dev, "%sskip dump_hwif_registers due to GPU not in use", prefix);
    }
}

static void dump_cshw_registers_locked(struct panthor_device *ptdev,
                                       const struct mtk_common_debug_args *args)
{
    char prefix_buf[32] = "";
    const char *prefix = "";

    if (IS_ERR_OR_NULL(ptdev))
        return;

    if (!panthor_has_gpu_access(ptdev))
        return;

    if (args && (args->flags & MTK_DBG_ARG_FLAG_FST_SEQ)) {
        scnprintf(prefix_buf, sizeof(prefix_buf), "[FST_SEQ_%u] ", args->fst_seq);
        prefix = prefix_buf;
    }

    dev_err(ptdev->base.dev, "%sdump_cshw_registers", prefix);

    if (pm_runtime_get_if_in_use(ptdev->base.dev) > 0) {
	    dev_err(ptdev->base.dev, "%sCSHW_IDVS_CTRL: %x", prefix, gpu_read(ptdev, CSHW_CTRL_REG(0xD0)));
        pm_runtime_put_autosuspend(ptdev->base.dev);
    }
}

void mtk_debug_csf_dump_iter_hwif_locked(struct panthor_device *ptdev,
					 const struct mtk_common_debug_args *args)
{
    if (IS_ERR_OR_NULL(ptdev))
		return;

	dump_iter_registers_locked(ptdev, args);
	dump_hwif_registers_locked(ptdev, args);
	dump_cshw_registers_locked(ptdev, args);
}


#if IS_ENABLED(CONFIG_DEBUG_FS)
static int mtk_debug_cshw_ctrl_dump_show(struct seq_file *m, void *v)
{
	struct panthor_device *ptdev = (struct panthor_device *)m->private;

    if (IS_ERR_OR_NULL(ptdev))
        return -1;

    if (panthor_has_gpu_access(ptdev)) {
		seq_printf(m, "CSHW_IDVS_CTRL = %x\n", gpu_read(ptdev, CSHW_CTRL_REG(0xD0)));
		mtk_debug_csf_dump_iter_hwif_locked(ptdev, NULL);
	}

	return 0;
}

static int mtk_debug_cshw_ctrl_dump_open(struct inode *in, struct file *file)
{
	struct panthor_device *ptdev = in->i_private;
	file->private_data = ptdev;

	if (file->f_mode & FMODE_WRITE)
		return 0;

	return single_open(file, mtk_debug_cshw_ctrl_dump_show, in->i_private);
}

static int mtk_debug_cshw_ctrl_dump_release(struct inode *in, struct file *file)
{
	if (!(file->f_mode & FMODE_WRITE)) {
		struct seq_file *m = (struct seq_file *)file->private_data;

		if (m)
			seq_release(in, file);
	}

	return 0;
}

static const struct file_operations mtk_debug_cshw_ctrl_dump_fops = {
	.open    = mtk_debug_cshw_ctrl_dump_open,
	.release = mtk_debug_cshw_ctrl_dump_release,
	.read    = seq_read,
	.llseek  = seq_lseek
};

int mtk_debug_cshw_ctrl_dump_debugfs_init(struct drm_minor *minor)
{
	if (IS_ERR_OR_NULL(minor))
		return -1;

	debugfs_create_file("cshw_ctrl_dump", 0444, minor->debugfs_root, minor->dev,
			&mtk_debug_cshw_ctrl_dump_fops);
	return 0;
}
#else /* CONFIG_DEBUG_FS */
int mtk_debug_cshw_ctrl_dump_debugfs_init(struct drm_minor *minor)
{
	return 0;
}
#endif /* CONFIG_DEBUG_FS */