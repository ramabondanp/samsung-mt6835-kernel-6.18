// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_reserved_mem.h>
#include <linux/seq_file.h>
#if IS_ENABLED(CONFIG_MALI_MTK_PROC_FS)
#include <linux/proc_fs.h>
#endif /* CONFIG_MALI_MTK_PROC_FS */
#include <platform/mtk_platform_common.h>
#include <platform/mtk_platform_common/mtk_platform_logbuffer.h>
#include <linux/string.h>
#include <linux/vmalloc.h>
#include "panthor_device.h"
#include "panthor_regs.h"
#include "panthor_gpu.h"
#ifdef CONFIG_DRM_PANTHOR_FW_SCHED
#include "am/panthor_fw.h"
#include "am/panthor_sched.h"
#else
#include "panthor_fw.h"
#endif /* CONFIG_DRM_PANTHOR_FW_SCHED */
#include "panthor_hw.h"

static phys_addr_t reserved_mem_phys;
static phys_addr_t reserved_mem_virt;
static phys_addr_t reserved_mem_size;
bool logbuffer_deferred_enable;

static DEFINE_MUTEX(logbuffer_init_lock);
static bool logbuffer_initialized;
static int logbuffer_init_refcount; /* counts how many ptdevs have called init */

/* Global logbuffer instances shared across all ptdevs.
 * All ptdevs write to the same entries memory via these globals. */
static struct mtk_logbuffer_info logbuf_global_regular;
static struct mtk_logbuffer_info logbuf_global_critical;
static struct mtk_logbuffer_info logbuf_global_exception;
static struct mtk_logbuffer_info logbuf_global_deferred;

#if IS_ENABLED(CONFIG_MALI_MTK_PROC_FS)
static int mtk_logbuffer_regular_show(struct seq_file *m, void *v)
{
	mtk_logbuffer_dump(&logbuf_global_regular, m);

	return 0;
}
DEFINE_PROC_SHOW_ATTRIBUTE(mtk_logbuffer_regular);

static int mtk_logbuffer_critical_show(struct seq_file *m, void *v)
{
	mtk_logbuffer_dump(&logbuf_global_critical, m);

	return 0;
}
DEFINE_PROC_SHOW_ATTRIBUTE(mtk_logbuffer_critical);

static int mtk_logbuffer_exception_show(struct seq_file *m, void *v)
{
	mtk_logbuffer_dump(&logbuf_global_exception, m);

	return 0;
}
DEFINE_PROC_SHOW_ATTRIBUTE(mtk_logbuffer_exception);

int mtk_logbuffer_procfs_init(struct panthor_device *ptdev, struct proc_dir_entry *parent)
{
	if (IS_ERR_OR_NULL(ptdev))
		return -1;

	if (logbuf_global_regular.entries)
		proc_create(logbuf_global_regular.name, 0440, parent,
		            &mtk_logbuffer_regular_proc_ops);

	if (logbuf_global_critical.entries)
		proc_create(logbuf_global_critical.name, 0440, parent,
		            &mtk_logbuffer_critical_proc_ops);

	if (logbuf_global_exception.entries)
		proc_create(logbuf_global_exception.name, 0440, parent,
		            &mtk_logbuffer_exception_proc_ops);

	return 0;
}

#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_FS)
static int mtk_logbuffer_deferred_enable_show(struct seq_file *m, void *v)
{
	seq_printf(m, "logbuffer_deferred_enable = %d\n", logbuffer_deferred_enable);

	return 0;
}

static int mtk_logbuffer_deferred_enable_open(struct inode *in, struct file *file)
{
	struct panthor_device *ptdev = in->i_private;
	file->private_data = ptdev;

	if (file->f_mode & FMODE_WRITE)
		return 0;

	return single_open(file, mtk_logbuffer_deferred_enable_show, in->i_private);
}

static int mtk_logbuffer_deferred_enable_release(struct inode *in, struct file *file)
{
	if (!(file->f_mode & FMODE_WRITE)) {
		struct seq_file *m = (struct seq_file *)file->private_data;

		if (m)
			seq_release(in, file);
	}

	return 0;
}

static ssize_t mtk_logbuffer_deferred_enable_write(struct file *file, const char __user *ubuf,
			size_t count, loff_t *ppos)
{
	struct panthor_device *ptdev = (struct panthor_device *)file->private_data;
	int ret = 0;
    int temp = 0;
    // CSTD_UNUSED(ppos);

	ret = kstrtoint_from_user(ubuf, count, 0, &temp);
	if (ret)
		return ret;

	if (temp == 1)
		logbuffer_deferred_enable = true;
	else
		logbuffer_deferred_enable = false;

	return count;
}

static const struct file_operations mtk_logbuffer_deferred_enable_fops = {
	.open    = mtk_logbuffer_deferred_enable_open,
	.release = mtk_logbuffer_deferred_enable_release,
	.read    = seq_read,
	.write   = mtk_logbuffer_deferred_enable_write,
	.llseek  = seq_lseek
};

int mtk_logbuffer_deferred_enable_debugfs_init(struct drm_minor *minor)
{
	if (IS_ERR_OR_NULL(minor))
		return -1;

	debugfs_create_file("logbuffer_deferred_enable", 0444,
		minor->debugfs_root, minor->dev,
		&mtk_logbuffer_deferred_enable_fops);
	return 0;
}
#else
int mtk_logbuffer_deferred_enable_debugfs_init(struct drm_minor *minor)
{
	return 0;
}
#endif /* CONFIG_MALI_MTK_DEBUG_FS */

int mtk_logbuffer_procfs_term(struct panthor_device *ptdev, struct proc_dir_entry *parent)
{
	if (IS_ERR_OR_NULL(ptdev))
		return -1;

	if (logbuf_global_regular.entries)
		remove_proc_entry(logbuf_global_regular.name, parent);

	if (logbuf_global_critical.entries)
		remove_proc_entry(logbuf_global_critical.name, parent);

	if (logbuf_global_exception.entries)
		remove_proc_entry(logbuf_global_exception.name, parent);

	return 0;
}
#endif /* CONFIG_MALI_MTK_PROC_FS */

u64 mtk_logbuffer_get_timestamp(struct panthor_device *ptdev)
{
	u64 val;
	u32 status;

	if (IS_ERR_OR_NULL(ptdev))
		return 0;

	status = gpu_read(ptdev, MCU_CTRL_REG(ptdev, MCU_STATUS));

	/* If MCU is not active, not need to print timestamp for CSFFW logs.
	 */
	if (status != MCU_STATUS_ENABLED)
		val = 0;
	else
		val = panthor_get_timestamp(ptdev);

	return val;
}

bool mtk_logbuffer_is_empty(struct mtk_logbuffer_info *logbuf)
{
	return logbuf->head == logbuf->tail;
}

bool mtk_logbuffer_is_full(struct mtk_logbuffer_info *logbuf)
{
	return logbuf->head == (logbuf->tail + 1) % logbuf->size;
}

void mtk_logbuffer_clear(struct mtk_logbuffer_info *logbuf)
{
	unsigned long flags;

	if (!logbuf->entries)
		return;

	spin_lock_irqsave(&logbuf->access_lock, flags);
	memset(logbuf->entries, 0x0, logbuf->size);
	logbuf->head = logbuf->tail = 0;
	spin_unlock_irqrestore(&logbuf->access_lock, flags);
}

void mtk_logbuffer_dump_to_dev_and_clear(struct panthor_device *const ptdev, uint32_t logType)
{
	unsigned long flags;
	char *temp_entries = NULL;
	char *temp_entries_orig = NULL;
	struct mtk_logbuffer_info *logbuf;

	if (logType & MTK_LOGBUFFER_TYPE_DEFERRED)
		logbuf = &logbuf_global_deferred;
	else
		return;

	if (!logbuf->entries)
		return;

	/* Allocate and init temp memory for copy from logbuffer */
	temp_entries = vzalloc(logbuf->size);
	if (temp_entries == NULL) {
		dev_info(ptdev->base.dev, "null temp log memory, bypass dump");
		return;
	}

	/* To avoid the following strsep changes the pointer address
	   then the memleak will be detected, we need a backup ptr used for free*/
	temp_entries_orig = temp_entries;


	spin_lock_irqsave(&logbuf->access_lock, flags);

	/* Copy the entries from the logbuffer to temp memory */
	memcpy(temp_entries, logbuf->entries, logbuf->size);

	/* Clear the logbuffer */
	memset(logbuf->entries, 0x0, logbuf->size);
	logbuf->head = logbuf->tail = 0;
	spin_unlock_irqrestore(&logbuf->access_lock, flags);

	/* Dump temp memory to kernel log */
	dev_info(ptdev->base.dev, "Start deferred dump");
	char *line = NULL;
	while ((line = strsep(&temp_entries, "\n")) != NULL) {
		if (*line == '\0') {
			continue;
		}
		dev_info(ptdev->base.dev, "%s", line);
	}
	dev_info(ptdev->base.dev, "End deferred dump");

	/* Free the temp memory */
	vfree(temp_entries_orig);
}

static void __mtk_logbuffer_print(struct panthor_device *ptdev, struct mtk_logbuffer_info *logbuf, uint8_t* buffer)
{
	unsigned long flags;
	uint64_t ts_nsec;
	uint32_t rem_nsec, entry_len;
	const char *dev_prefix;

	ts_nsec = ktime_get_ns(); //local_clock();
	dev_prefix = (!IS_ERR_OR_NULL(ptdev)) ? dev_name(ptdev->base.dev) : "unknown";

	if (!logbuf->entries)
		return;

	spin_lock_irqsave(&logbuf->access_lock, flags);

	if (!logbuf->is_circular && mtk_logbuffer_is_full(logbuf))
		goto fail_overflow;

	rem_nsec = do_div(ts_nsec, 1000000000);

	/* Calculate the new entry length */
	if (mtk_logbuffer_is_empty(logbuf)) {
		/*
		 * Since each logbuffer must be null-terminated,
		 * so add a newline at the beginning of this logbuffer
		 */
		entry_len = scnprintf(logbuf->tmp_entry,
		                      MTK_LOG_BUFFER_ENTRY_SIZE, "\n[%5lu.%06lu] %s: %s",
		                      (unsigned long)ts_nsec, (unsigned long)rem_nsec / 1000,
		                      dev_prefix, buffer);
	} else
		entry_len = scnprintf(logbuf->tmp_entry,
		                      MTK_LOG_BUFFER_ENTRY_SIZE, "[%5lu.%06lu] %s: %s",
		                      (unsigned long)ts_nsec, (unsigned long)rem_nsec / 1000,
		                      dev_prefix, buffer);

	if (entry_len == 0 || entry_len >= logbuf->size)
		goto fail_invalid_entry;

	if (!logbuf->is_circular) {
		if ((logbuf->tail + entry_len) >= logbuf->size) {
			/* Overflow */
			logbuf->tail = logbuf->size - 1;

			goto fail_overflow;
		} else {
			/* Append the new entry to the tail */
			scnprintf(logbuf->entries + logbuf->tail, entry_len + 1, "%s", logbuf->tmp_entry);

			/* Make sure the tail points to the end of the new entry */
			logbuf->tail += entry_len - 1;

			/* Update the buffer indices */
			logbuf->tail = (logbuf->tail + 1) % logbuf->size;
		}
	} else {
		if ((logbuf->tail + entry_len) >= logbuf->size) {
			/* Clean the unused contents */
			size_t remaining_size = logbuf->size - logbuf->tail;
			memset(logbuf->entries + logbuf->tail, 0, remaining_size);

			/* Update the tail and head to start over from the beginning */
			logbuf->tail = 0;
			logbuf->head = 1;

			/* Append the new entry to the tail */
			scnprintf(logbuf->entries + logbuf->tail, entry_len + 1, "%s", logbuf->tmp_entry);

			/* Make sure the tail points to the end of the new entry */
			logbuf->tail += entry_len - 1;

			/* Update the circular buffer indices */
			logbuf->tail = (logbuf->tail + 1) % logbuf->size;
			logbuf->head = (logbuf->tail + 1) % logbuf->size;
		} else {
			/* Append the new entry to the tail */
			scnprintf(logbuf->entries + logbuf->tail, entry_len + 1, "%s", logbuf->tmp_entry);

			if (mtk_logbuffer_is_full(logbuf)) {
				/* Make sure the tail points to the end of the new entry */
				logbuf->tail += entry_len - 1;

				/* Update the circular buffer indices */
				logbuf->tail = (logbuf->tail + 1) % logbuf->size;
				logbuf->head = (logbuf->tail + 1) % logbuf->size;
			} else {
				/* Make sure the tail points to the end of the new entry */
				logbuf->tail += entry_len - 1;

				/* Update the circular buffer indices */
				logbuf->tail = (logbuf->tail + 1) % logbuf->size;
			}
		}
	}

fail_overflow:
fail_invalid_entry:
	spin_unlock_irqrestore(&logbuf->access_lock, flags);
}

void mtk_logbuffer_type_print(struct panthor_device *const ptdev, uint32_t logType, const char *fmt, ...)
{
	va_list args;
	uint8_t buffer[MTK_LOG_BUFFER_ENTRY_SIZE];
	int ret = 0;

	va_start(args, fmt);
	ret = vsnprintf(buffer, sizeof(buffer), fmt, args);
	va_end(args);

	if (ret > 0) {
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER_REDIRECT)
		size_t len = strlen((char *)buffer);
		if (len == 0 || buffer[len - 1] != '\n') {
			if (len < sizeof(buffer) - 1) {
				buffer[len] = '\n';
				buffer[len + 1] = '\0';
			}
		}
#endif /* CONFIG_MALI_MTK_LOG_BUFFER_REDIRECT */
		if (logType & MTK_LOGBUFFER_TYPE_REGULAR)
			__mtk_logbuffer_print(ptdev, &logbuf_global_regular, buffer);

		if (logType & MTK_LOGBUFFER_TYPE_CRITICAL)
			__mtk_logbuffer_print(ptdev, &logbuf_global_critical, buffer);

		if (logType & MTK_LOGBUFFER_TYPE_EXCEPTION)
			__mtk_logbuffer_print(ptdev, &logbuf_global_exception, buffer);

		/* Can only be used in Panthor driver */
		if (logType & MTK_LOGBUFFER_TYPE_DEFERRED) {
			if (logbuffer_deferred_enable)
				__mtk_logbuffer_print(ptdev, &logbuf_global_deferred, buffer);
			else
				dev_info(ptdev->base.dev, "%s", buffer);
		}

		/* Can only be used in Panthor driver */
		if (logType & MTK_LOGBUFFER_TYPE_DEFERRED_WHEN_RESET) {
			if (!reset_completed(ptdev)) {
				/* The reset is happening or already failed so not to have log in kernel
				 * if deferred buffer enabled
				 */
				if (logbuffer_deferred_enable)
					__mtk_logbuffer_print(ptdev, &logbuf_global_deferred, buffer);
				else
					dev_info(ptdev->base.dev, "%s", buffer);
			} else {
				dev_info(ptdev->base.dev, "%s", buffer);
			}
		}
	}
}

void mtk_logbuffer_dump(struct mtk_logbuffer_info *logbuf, struct seq_file *seq)
{
	uint32_t start, end, used_entry_num;

	if (!logbuf->entries)
		return;

	start = logbuf->head;
	end = logbuf->tail;

	if (start > end)
		used_entry_num = logbuf->size;
	else if (start == end)
		used_entry_num = 0;
	else
		used_entry_num = (end - start + 1);

	if (seq) {
		if (logbuf->tail >= logbuf->head) {
			seq_printf(seq, "---------- %s (%d/%d) ----------",
			           logbuf->name, used_entry_num, logbuf->size);
			seq_printf(seq, "%s", logbuf->entries);
		} else {
			seq_printf(seq, "---------- %s (%d/%d) ----------\n",
			           logbuf->name, used_entry_num, logbuf->size);
			seq_printf(seq, "%s", logbuf->entries + logbuf->head);
			seq_printf(seq, "%s", logbuf->entries);
		}
	}
}

static void mtk_logbuffer_init_internal(struct panthor_device *ptdev, struct mtk_logbuffer_info *logbuf,
                                        uint8_t *rmem_virt, size_t rmem_size, size_t offset, size_t size,
                                        bool is_circular, const char *name)
{
	logbuf->fallback = (!rmem_virt || size > rmem_size) ? true : false;

	if (name && size) {
		spin_lock_init(&logbuf->access_lock);
		logbuf->tail = 0;
		logbuf->head = 0;
		logbuf->name[0] = '\0';
		logbuf->is_circular = is_circular;
		logbuf->size = size;

		if (!logbuf->fallback)
			logbuf->entries = rmem_virt + offset;
		else
			logbuf->entries = kcalloc(1, size, GFP_KERNEL);
	}

	if (logbuf->entries) {
		int ret = snprintf(logbuf->name, MTK_LOG_BUFFER_NAME_LEN, "%s", name);
		if (ret < 0)
			dev_warn(ptdev->base.dev, "failed to copy name\n");
	}

	dev_info(ptdev->base.dev,
	         "@%s: name='%s' entries=0x%p size=%u is_circular=%d rmem_virt=0x%p rmem_size=%zu fallback=%d",
	         __func__, logbuf->name, logbuf->entries, logbuf->size,
	         logbuf->is_circular, rmem_virt, rmem_size, logbuf->fallback);
}

static void mtk_logbuffer_term_internal(struct panthor_device *ptdev, struct mtk_logbuffer_info *logbuf)
{
	unsigned long flags;

	if (!logbuf->entries)
		return;

	spin_lock_irqsave(&logbuf->access_lock, flags);

	if (logbuf->fallback)
		kfree(logbuf->entries);

	logbuf->entries = NULL;
	logbuf->head = logbuf->tail = 0;

	spin_unlock_irqrestore(&logbuf->access_lock, flags);
}

int mtk_logbuffer_init(struct panthor_device *ptdev)
{
	struct device_node *rmem_node = NULL;
	struct reserved_mem *rmem = NULL;
	phys_addr_t rmem_remaining_size = 0;
	phys_addr_t logbuf_size = 0;
	phys_addr_t offset;

	if (IS_ERR_OR_NULL(ptdev))
		return -1;

	mutex_lock(&logbuffer_init_lock);
	if (logbuffer_initialized) {
		/* Global logbuffers are already initialized; nothing to do for other ptdevs */
		logbuffer_init_refcount++;
		mutex_unlock(&logbuffer_init_lock);
		dev_info(ptdev->base.dev, "@%s: logbuffer already initialized, sharing global logbuffers", __func__);
		return 0;
	}

	rmem_node = of_find_compatible_node(NULL, NULL, "mediatek,me_gpu_reserved");
	if (rmem_node) {
		rmem = of_reserved_mem_lookup(rmem_node);
		if (rmem) {
			void *rmem_virt = ioremap_wc(rmem->base, rmem->size);
			if (rmem_virt) {
				/* Ensure that the memory is cleared */
				memset(rmem_virt, 0, rmem->size);

				/* Acquire valid memory region */
				reserved_mem_phys   = (phys_addr_t)rmem->base;
				reserved_mem_virt   = (phys_addr_t)rmem_virt;
				reserved_mem_size   = (phys_addr_t)rmem->size;
				rmem_remaining_size = (phys_addr_t)rmem->size;
			}
		}
	}

	dev_info(ptdev->base.dev, "@%s: Reserved memory region: phys=0x%llx size=0x%llx virt=0x%llx",
	         __func__, reserved_mem_phys, reserved_mem_size, reserved_mem_virt);

	/* Create a circular buffer for regular logs */
	offset = 0;
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER_ENLARGE) && IS_ENABLED(CONFIG_MTK_GPU_DIAGNOSIS_DEBUG)
	logbuf_size = 1024 * 2048;
#else
	logbuf_size = 1024 * 1024;
#endif /*CONFIG_MALI_MTK_LOG_BUFFER_ENLARGE && CONFIG_MTK_GPU_DIAGNOSIS_DEBUG */
	mtk_logbuffer_init_internal(ptdev,
	                            &logbuf_global_regular,      /* logbuf */
	                            (uint8_t *)reserved_mem_virt /* rmem_va */,
	                            (size_t)rmem_remaining_size  /* rmem_size */,
	                            offset                       /* offset */,
	                            (size_t)logbuf_size          /* size */,
	                            true                         /* is_circular */,
	                            "logbuf_regular"             /* name */);
	rmem_remaining_size -= logbuf_size;

	/* Create a circular buffer for critical logs */
	offset += logbuf_size;
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER_ENLARGE) && IS_ENABLED(CONFIG_MTK_GPU_DIAGNOSIS_DEBUG)
	logbuf_size = 1024 * 1024;
#else
	logbuf_size = 1024 * 512;
#endif /*CONFIG_MALI_MTK_LOG_BUFFER_ENLARGE && CONFIG_MTK_GPU_DIAGNOSIS_DEBUG */
	mtk_logbuffer_init_internal(ptdev,
	                            &logbuf_global_critical,     /* logbuf */
	                            (uint8_t *)reserved_mem_virt /* rmem_va */,
	                            (size_t)rmem_remaining_size  /* rmem_size */,
	                            offset                       /* offset */,
	                            (size_t)logbuf_size          /* size */,
	                            true                         /* is_circular */,
	                            "logbuf_critical"            /* name */);
	rmem_remaining_size -= logbuf_size;

	/* Create a non-circular buffer for exception logs */
	offset += logbuf_size;
#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER_ENLARGE) && IS_ENABLED(CONFIG_MTK_GPU_DIAGNOSIS_DEBUG)
	logbuf_size = 1024 * 1024;
#else
	logbuf_size = 1024 * 512;
#endif /*CONFIG_MALI_MTK_LOG_BUFFER_ENLARGE && CONFIG_MTK_GPU_DIAGNOSIS_DEBUG */
	mtk_logbuffer_init_internal(ptdev,
	                            &logbuf_global_exception,      /* logbuf */
	                            (uint8_t *)reserved_mem_virt   /* rmem_virt */,
	                            (size_t)rmem_remaining_size    /* rmem_size */,
	                            offset                         /* offset */,
	                            (size_t)logbuf_size            /* size */,
	                            false                          /* is_circular */,
	                            "logbuf_exception"             /* name */);
	rmem_remaining_size -= logbuf_size;

	/* Create a non-circular buffer for deferred logs */
	logbuf_size = 1024 * 512;
	mtk_logbuffer_init_internal(ptdev,
	                            &logbuf_global_deferred        /* logbuf */,
	                            NULL                           /* rmem_virt */,
	                            (size_t)0                      /* rmem_size */,
	                            0                              /* offset */,
	                            (size_t)logbuf_size            /* size */,
	                            false                          /* is_circular */,
	                            "logbuf_deferred"              /* name */);

	/* Default enable deferred log buffer */
	logbuffer_deferred_enable = true;

	logbuffer_init_refcount = 1;
	logbuffer_initialized = true;
	mutex_unlock(&logbuffer_init_lock);

	return 0;
}

int mtk_logbuffer_term(struct panthor_device *ptdev)
{
	if (IS_ERR_OR_NULL(ptdev))
		return -1;

	mutex_lock(&logbuffer_init_lock);

	if (!logbuffer_initialized) {
		mutex_unlock(&logbuffer_init_lock);
		return 0;
	}

	logbuffer_init_refcount--;

	/* Only free global resources when the last ptdev has called term */
	if (logbuffer_init_refcount > 0) {
		mutex_unlock(&logbuffer_init_lock);
		dev_info(ptdev->base.dev, "@%s: logbuffer still in use by other ptdevs (refcount=%d)",
		         __func__, logbuffer_init_refcount);
		return 0;
	}

	/* Destroy a circular buffer for regular logs */
	mtk_logbuffer_term_internal(ptdev, &logbuf_global_regular);

	/* Destroy a circular buffer for critical logs */
	mtk_logbuffer_term_internal(ptdev, &logbuf_global_critical);

	/* Destroy a non-circular buffer for exception logs */
	mtk_logbuffer_term_internal(ptdev, &logbuf_global_exception);

	/* Destroy a non-circular buffer for deferred logs */
	mtk_logbuffer_term_internal(ptdev, &logbuf_global_deferred);

	if (reserved_mem_virt)
		iounmap((void __iomem *)reserved_mem_virt);

	logbuffer_initialized = false;

	mutex_unlock(&logbuffer_init_lock);

	return 0;
}
