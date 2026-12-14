// SPDX-License-Identifier: GPL-2.0
/*
 * io_record/
 *
 * Copyright (C) 2024 Samsung Electronics
 *
 */

#include <linux/module.h>
#include <linux/file.h>
#include <linux/rmap.h>
#include <linux/sort.h>
#include <linux/vmalloc.h>
#include <linux/pagewalk.h>
#include <linux/io_record.h>
#include <trace/hooks/fs.h>
#include <trace/hooks/mm.h>

#define NUM_IO_INFO_IN_BUF (64 * 1024) /* # of struct io_info */
#define NUM_VMA_INFO_IN_BUF (64 * 1024) /* # of VMA resident entries */
#define RESULT_BUF_SIZE_IN_BYTES (512 * 1024) /* 512 KB */
#define RESULT_BUF_END_MAGIC (~0) /* -1 */

struct io_info {
	struct file *file;
	struct inode *inode;
	int offset;
	int nr_pages;
};

struct resident_walk_data {
	struct file *file;
	pgoff_t range_start;
	int range_nr;
	int count;
};

enum io_record_cmd_types {
	IO_RECORD_INIT = 1,
	IO_RECORD_START = 2,
	IO_RECORD_STOP = 3,
	IO_RECORD_POST_PROCESSING = 4,
	IO_RECORD_POST_PROCESSING_DONE = 5,
};

static struct io_info *record_buf; /* array of struct io_info */
static struct io_info *vma_buf; /* array of VMA resident entries */
static int vma_buf_count; /* vma_buf array idx */
static void *result_buf; /* buffer used for post processing result */
static void *result_buf_cursor; /* this is touched by post processing only */
static atomic_t record_buf_cursor = ATOMIC_INIT(-1); /* record_buf array idx */
static int record_target; /* pid # of group leader */
static bool record_enable;
static DEFINE_RWLOCK(record_rwlock);
static DEFINE_MUTEX(status_lock);
static DEFINE_MUTEX(vma_buf_lock);
static enum io_record_cmd_types current_status = IO_RECORD_INIT;

/*
 * format in result buf per file:
 * <A = length of "path", (size = sizeof(int))>
 * <"path" string, (size = A)>
 * <tuple array, (size = B * sizeof(int) * 2>
 * <end MAGIC, (val = -1, size = sizeof(int) * 2>
 */

static void write_to_result_buf(void *src, int size)
{
	memcpy(result_buf_cursor, src, size);
	result_buf_cursor = result_buf_cursor + size;
}

/* this assumes that start_idx~end_idx belong to the same inode */
static int fill_result_buf(int start_idx, int end_idx)
{
	struct file *file;
	char *path, strbuf[MAX_FILEPATH_LEN];
	int i, size_expected, pathsize, result_buf_used;
	int prev_offset = -1;
	int max_size = 0;
	void *buf_start;

	file = record_buf[start_idx].file;
	path = d_path(&file->f_path, strbuf, MAX_FILEPATH_LEN);
	if (!path || IS_ERR(path))
		return 0;

	/* max size check (not strict) */
	result_buf_used = result_buf_cursor - result_buf;
	size_expected = sizeof(int) * 2 +                         /* end magic of this attempt */
			sizeof(int) + strlen(path) +              /* for path string */
			sizeof(int) * 2 * (end_idx - start_idx) + /* data */
			sizeof(int);                              /* end magic of post-processing */
	if (size_expected > RESULT_BUF_SIZE_IN_BYTES - result_buf_used)
		return -EINVAL;

	buf_start = result_buf_cursor;
	pathsize = strlen(path);
	write_to_result_buf(&pathsize, sizeof(int));
	write_to_result_buf(path, pathsize);

	/* fill the result buf using the record buf */
	for (i = start_idx; i < end_idx; i++) {
		if (prev_offset == -1) {
			prev_offset = record_buf[i].offset;
			max_size = record_buf[i].nr_pages;
			continue;
		}
		/* in the last range */
		if (prev_offset + max_size >=
		    record_buf[i].offset + record_buf[i].nr_pages)
			continue;

		if (prev_offset + max_size >= record_buf[i].offset) {
			max_size = record_buf[i].offset +
				record_buf[i].nr_pages - prev_offset;
		} else {
			write_to_result_buf(&prev_offset, sizeof(int));
			write_to_result_buf(&max_size, sizeof(int));
			prev_offset = record_buf[i].offset;
			max_size = record_buf[i].nr_pages;
		}
	}
	/* fill the record buf */
	write_to_result_buf(&prev_offset, sizeof(int));
	write_to_result_buf(&max_size, sizeof(int));

	/* fill the record buf with final magic */
	prev_offset = RESULT_BUF_END_MAGIC;
	max_size = RESULT_BUF_END_MAGIC;
	write_to_result_buf(&prev_offset, sizeof(int));
	write_to_result_buf(&max_size, sizeof(int));

	/* return # of bytes written to result buf */
	return result_buf_cursor - buf_start;
}

static inline void set_record_enable(bool enable)
{
	write_lock(&record_rwlock);
	record_enable = enable;
	write_unlock(&record_rwlock);
}

/* assume caller has read lock of record_rwlock */
static inline bool __get_record_status(void)
{
	return record_enable;
}

static inline void set_record_target(int pid)
{
	write_lock(&record_rwlock);
	record_target = pid;
	write_unlock(&record_rwlock);
}

static void release_records(void)
{
	struct io_info *info;
	int i;

	for (i = 0; i < atomic_read(&record_buf_cursor); i++) {
		info = record_buf + i;
		fput(info->file);
	}
}

static void __release_vma_records_locked(void)
{
	int i;

	if (!vma_buf)
		return;

	for (i = 0; i < vma_buf_count; i++)
		fput(vma_buf[i].file);
	vma_buf_count = 0;
	vfree(vma_buf);
	vma_buf = NULL;
}

static void release_vma_records(void)
{
	mutex_lock(&vma_buf_lock);
	__release_vma_records_locked();
	mutex_unlock(&vma_buf_lock);
}

/* change the current status, and do the init jobs for the status */
static bool change_current_status(enum io_record_cmd_types status)
{
	switch (status) {
	case IO_RECORD_INIT:
		set_record_enable(false);
		set_record_target(-1);
		release_records();
		release_vma_records();
		atomic_set(&record_buf_cursor, 0);
		if (result_buf) {
			vfree(result_buf);
			result_buf = NULL;
		}
		result_buf_cursor = NULL;
		if (record_buf) {
			vfree(record_buf);
			record_buf = NULL;
		}
		break;
	case IO_RECORD_START:
		if (!record_buf) {
			/* __vmalloc + memset: vzalloc does not support __GFP_RETRY_MAYFAIL */
			record_buf = __vmalloc(sizeof(struct io_info) * NUM_IO_INFO_IN_BUF, GFP_KERNEL | __GFP_RETRY_MAYFAIL);
			if (!record_buf) {
				pr_err("io_record: failed to allocate record_buf\n");
				return false;
			}
			memset(record_buf, 0, sizeof(struct io_info) * NUM_IO_INFO_IN_BUF);
		}
		set_record_enable(true);
		break;
	case IO_RECORD_STOP:
		set_record_enable(false);
		break;
	default:
		break;
	}
	current_status = status;
	return true;
}

/*
 * Only this function contains the status change rules.
 * Caller should hold status lock
 */
static inline bool change_status_if_valid(enum io_record_cmd_types next_status)
{
	bool ret = false;

	if (next_status == IO_RECORD_INIT &&
	    current_status != IO_RECORD_POST_PROCESSING)
		ret = true;
	else if (next_status == current_status + 1)
		ret = true;
	if (ret)
		ret = change_current_status(next_status);

	return ret;
}

static bool set_record_status(enum io_record_cmd_types status, int pid)
{
	bool ret;

	mutex_lock(&status_lock);
	ret = change_status_if_valid(status);
	if (ret && status == IO_RECORD_START)
		set_record_target(pid);
	mutex_unlock(&status_lock);
	return ret;
}

static void io_info_swap(void *lhs, void *rhs, int size)
{
	struct io_info tmp;
	struct io_info *linfo = (struct io_info *)lhs;
	struct io_info *rinfo = (struct io_info *)rhs;

	memcpy(&tmp, linfo, sizeof(struct io_info));
	memcpy(linfo, rinfo, sizeof(struct io_info));
	memcpy(rinfo, &tmp, sizeof(struct io_info));
}

static int io_info_compare(const void *lhs, const void *rhs)
{
	struct io_info *linfo = (struct io_info *)lhs;
	struct io_info *rinfo = (struct io_info *)rhs;

	if ((unsigned long)linfo->inode > (unsigned long)rinfo->inode)
		return 1;
	if ((unsigned long)linfo->inode < (unsigned long)rinfo->inode)
		return -1;
	if ((unsigned long)linfo->offset > (unsigned long)rinfo->offset)
		return 1;
	if ((unsigned long)linfo->offset < (unsigned long)rinfo->offset)
		return -1;
	return 0;
}

static bool post_processing_records(void)
{
	struct inode *prev = NULL;
	int start_idx = -1, end_idx = -1;
	int last_magic = RESULT_BUF_END_MAGIC;
	int i, io_count;
	bool ret = false;

	mutex_lock(&status_lock);
	if (!change_status_if_valid(IO_RECORD_POST_PROCESSING))
		goto out;

	if (!result_buf) {
		/* __vmalloc + memset: vzalloc does not support __GFP_RETRY_MAYFAIL */
		result_buf = __vmalloc(RESULT_BUF_SIZE_IN_BYTES, GFP_KERNEL | __GFP_RETRY_MAYFAIL);
		if (!result_buf) {
			pr_err("io_record: failed to allocate result_buf\n");
			if (!change_current_status(IO_RECORD_INIT)) {
				pr_err("io_record: failed to reset to INIT\n");
			}
			goto out;
		}
		memset(result_buf, 0, RESULT_BUF_SIZE_IN_BYTES);
	}
	result_buf_cursor = result_buf;

	/* Copy vma_buf into record_buf up to 64K limit */
	io_count = atomic_read(&record_buf_cursor);
	mutex_lock(&vma_buf_lock);
	if (vma_buf) {
		for (i = 0; i < vma_buf_count; i++) {
			if (io_count >= NUM_IO_INFO_IN_BUF)
				break;
			record_buf[io_count] = vma_buf[i];
			io_count++;
		}
		/* Release VMA entries that didn't fit */
		for (; i < vma_buf_count; i++)
			fput(vma_buf[i].file);
		vma_buf_count = 0;
		vfree(vma_buf);
		vma_buf = NULL;
	}
	mutex_unlock(&vma_buf_lock);
	atomic_set(&record_buf_cursor, io_count);

	/* From this point, we assume that no one touches record buf */
	/* sort based on inode pointer address */
	sort(record_buf, atomic_read(&record_buf_cursor),
	     sizeof(struct io_info), &io_info_compare, &io_info_swap);

	/* fill the result buf per inode */
	for (i = 0; i < atomic_read(&record_buf_cursor); i++) {
		if (prev != record_buf[i].inode) {
			end_idx = i;
			/* if result buf full, break without write */
			if (prev && fill_result_buf(start_idx, end_idx) < 0)
				break;
			prev = record_buf[i].inode;
			start_idx = i;
		}
	}

	if (start_idx != -1)
		fill_result_buf(start_idx, i);

	/* fill the last magic to indicate end of result */
	write_to_result_buf(&last_magic, sizeof(int));
	ret = change_status_if_valid(IO_RECORD_POST_PROCESSING_DONE);
out:
	mutex_unlock(&status_lock);
	return ret;
}

static void io_record_store(struct file *file, pgoff_t offset, int nr_pages)
{
	struct io_info *info;
	int cnt;

	if (!file || !nr_pages)
		return;

	/* check without lock */
	if (task_tgid_nr(current) != record_target)
		return;

	cnt = atomic_read(&record_buf_cursor);
	if (cnt < 0 || cnt >= NUM_IO_INFO_IN_BUF)
		return;

	if (!read_trylock(&record_rwlock))
		return;

	if (!__get_record_status())
		goto out;

	if (!record_buf)
		goto out;

	/* strict check */
	if (task_tgid_nr(current) != record_target)
		goto out;

	cnt = atomic_inc_return(&record_buf_cursor) - 1;

	/* buffer is full */
	if (cnt >= NUM_IO_INFO_IN_BUF) {
		atomic_dec(&record_buf_cursor);
		goto out;
	}

	info = record_buf + cnt;

	get_file(file); /* will be put in release_records */
	info->file = file;
	info->inode = file_inode(file);
	info->offset = (int)offset;
	info->nr_pages = nr_pages;
out:
	read_unlock(&record_rwlock);
}

static inline int vma_buf_store(struct resident_walk_data *wd)
{
	if (wd->range_nr <= 0)
		return 0;

	if (wd->count >= NUM_VMA_INFO_IN_BUF)
		return -ENOSPC;

	if (wd->range_start > INT_MAX) {
		wd->range_start = 0;
		wd->range_nr = 0;
		return 0;
	}

	vma_buf[wd->count].file = wd->file;
	vma_buf[wd->count].inode = file_inode(wd->file);
	vma_buf[wd->count].offset = (int)wd->range_start;
	vma_buf[wd->count].nr_pages = wd->range_nr;
	get_file(wd->file);
	wd->count++;
	wd->range_start = 0;
	wd->range_nr = 0;
	return 0;
}

static int resident_pte_entry(pte_t *pte, unsigned long addr,
			      unsigned long next, struct mm_walk *walk)
{
	struct resident_walk_data *wd = walk->private;
	pgoff_t pgoff = ((addr - walk->vma->vm_start) >> PAGE_SHIFT) + walk->vma->vm_pgoff;
	pte_t ptent = ptep_get(pte);
	int ret = 0;

	if (!pte_present(ptent)) {
		if (wd->range_nr > 0)
			return vma_buf_store(wd);
		return 0;
	}

	if (wd->range_nr > 0 && pgoff == (wd->range_start + wd->range_nr)) {
		wd->range_nr++;
	} else {
		if (wd->range_nr > 0) {
			ret = vma_buf_store(wd);
			if (ret)
				return ret;
		}

		wd->range_start = pgoff;
		wd->range_nr = 1;
	}
	return 0;
}

static int resident_pmd_entry(pmd_t *pmd, unsigned long addr,
			      unsigned long next, struct mm_walk *walk)
{
#ifdef CONFIG_TRANSPARENT_HUGEPAGE
	struct resident_walk_data *wd = walk->private;
	pmd_t pmdval = pmdp_get(pmd);
	spinlock_t *ptl;
	int ret = 0;

	/* Not a huge page - let walker descend to PTE level (ACTION_SUBTREE default) */
	if (!pmd_trans_huge(pmdval))
		return 0;

	/* Handle THP: record as resident range without splitting */
	ptl = pmd_trans_huge_lock(pmd, walk->vma);
	if (!ptl) {
		walk->action = ACTION_CONTINUE;
		return 0;
	}

	pmdval = pmdp_get(pmd);
	if (pmd_present(pmdval)) {
		pgoff_t pgoff = ((addr - walk->vma->vm_start) >> PAGE_SHIFT) + walk->vma->vm_pgoff;

		if (wd->range_nr > 0 && pgoff == (wd->range_start + wd->range_nr)) {
			if (wd->range_nr > INT_MAX - HPAGE_PMD_NR) {
				ret = vma_buf_store(wd);
				if (ret) {
					spin_unlock(ptl);
					return ret;
				}
				wd->range_start = pgoff;
				wd->range_nr = HPAGE_PMD_NR;
			} else {
				wd->range_nr += HPAGE_PMD_NR;
			}
		} else {
			if (wd->range_nr > 0) {
				ret = vma_buf_store(wd);
				if (ret) {
					spin_unlock(ptl);
					return ret;
				}
			}
			wd->range_start = pgoff;
			wd->range_nr = HPAGE_PMD_NR;
		}
	}

	spin_unlock(ptl);
	/* Skip PTE-level walk for this PMD - prevents split_huge_pmd() */
	walk->action = ACTION_CONTINUE;
	return 0;
#else
	return 0;  /* Without THP, no huge pages to handle */
#endif
}

static const struct mm_walk_ops resident_walk_ops = {
	.pte_entry = resident_pte_entry,
#ifdef CONFIG_TRANSPARENT_HUGEPAGE
	.pmd_entry = resident_pmd_entry,
#endif
};

static void capture_vma_resident(struct task_struct *task)
{
	struct mm_struct *mm;
	struct vm_area_struct *vma;
	struct resident_walk_data wd = { .count = 0 };
	struct vma_iterator vmi;
	int ret;

	if (vma_buf) {
		pr_warn("io_record: vma_buf already allocated, releasing previous\n");
		__release_vma_records_locked();
	}

	vma_buf = vzalloc(sizeof(struct io_info) * NUM_VMA_INFO_IN_BUF);
	if (!vma_buf) {
		pr_err("io_record: failed to allocate vma_buf\n");
		return;
	}

	mm = get_task_mm(task);
	if (!mm)
		goto out_free;

	if (mmap_read_lock_killable(mm))
		goto out_mm;

	vma_iter_init(&vmi, mm, 0);
	for_each_vma(vmi, vma) {
		if (!vma->vm_file)
			continue;
		if (vma->vm_flags & (VM_IO | VM_PFNMAP))
			continue;
		if (wd.count >= NUM_VMA_INFO_IN_BUF) {
			pr_warn("io_record: vma_buf full, skipping remaining VMAs\n");
			break;
		}

		cond_resched();

		wd.file = vma->vm_file;
		wd.range_start = 0;
		wd.range_nr = 0;

		ret = walk_page_range(mm, vma->vm_start, vma->vm_end, &resident_walk_ops, &wd);
		if (ret == -ENOSPC) {
			pr_warn("io_record: vma_buf full during walk, stopping\n");
			break;
		}
		if (ret)
			pr_warn("io_record: walk_page_range failed: %d\n", ret);

		if (wd.range_nr > 0) {
			ret = vma_buf_store(&wd);
			if (ret == -ENOSPC)
				pr_warn("io_record: vma_buf full on final flush\n");
		}

		wd.range_start = 0;
		wd.range_nr = 0;
	}
	mmap_read_unlock(mm);
	mmput(mm);
	vma_buf_count = wd.count;
	return;

out_mm:
	mmput(mm);
out_free:
	vfree(vma_buf);
	vma_buf = NULL;
	vma_buf_count = 0;
}

ssize_t io_record_read(char __user *buf, size_t count, loff_t *ppos)
{
	int result_buf_size;
	int ret;

	mutex_lock(&status_lock);
	if (current_status != IO_RECORD_POST_PROCESSING_DONE) {
		ret = -EFAULT;
		goto out;
	}

	if (!result_buf || !result_buf_cursor) {
		ret = -EFAULT;
		goto out;
	}

	result_buf_size = result_buf_cursor - result_buf;
	if (*ppos >= result_buf_size) {
		ret = 0;
		goto out;
	}

	ret = *ppos + count < result_buf_size ?
			count : result_buf_size - *ppos;
	if (copy_to_user(buf, result_buf + *ppos, ret)) {
		ret = -EFAULT;
		goto out;
	}

	*ppos = *ppos + ret;
out:
	mutex_unlock(&status_lock);
	return ret;
}

bool io_record_write(struct task_struct *task, int type)
{
	switch (type) {
	case IO_RECORD_INIT:
	case IO_RECORD_STOP:
		return set_record_status(type, task_pid_nr(task));
	case IO_RECORD_START:
		if (!set_record_status(type, task_pid_nr(task)))
			return false;
		mutex_lock(&vma_buf_lock);
		capture_vma_resident(task);
		mutex_unlock(&vma_buf_lock);
		return true;
	case IO_RECORD_POST_PROCESSING:
		return post_processing_records();
	}
	return false;
}

void io_record_reset(void)
{
	int loopnum = 1;

	if (!record_buf)
		return;

	while (!set_record_status(IO_RECORD_INIT, -1))
		loopnum++;

	if (loopnum > 1)
		pr_err("%s,%d: loopnum %d\n", __func__, __LINE__, loopnum);
}

static void io_record_do_read_fault(void *data, struct vm_fault *vmf,
		unsigned long fault_around_pages)
{
	if (vmf->vma->vm_ops->map_pages && fault_around_pages == 1)
		io_record_store(vmf->vma->vm_file, vmf->pgoff, 1);
}

static void io_record_filemap_map_pages(void *data, struct file *file,
		pgoff_t orig_start_pgoff, pgoff_t first_pgoff,
		pgoff_t last_pgoff, vm_fault_t ret)
{
	if (ret == VM_FAULT_NOPAGE)
		io_record_store(file, orig_start_pgoff, last_pgoff - orig_start_pgoff + 1);
}

static void io_record_filemap_read(void *data, struct file *file,
		loff_t pos, size_t size)
{
	io_record_store(file, pos >> PAGE_SHIFT,
			(size + PAGE_SIZE - 1) >> PAGE_SHIFT);
}

static int __init io_record_init(void)
{
	mutex_lock(&status_lock);
	change_status_if_valid(IO_RECORD_INIT);
	mutex_unlock(&status_lock);

	register_trace_android_vh_do_read_fault(
			io_record_do_read_fault, NULL);
	register_trace_android_vh_filemap_map_pages(
			io_record_filemap_map_pages, NULL);
	register_trace_android_vh_filemap_read(
			io_record_filemap_read, NULL);
	return 0;
}

static void __exit io_record_exit(void)
{
	release_records();
	release_vma_records();

	if (record_buf)
		vfree(record_buf);
	if (result_buf)
		vfree(result_buf);

	unregister_trace_android_vh_do_read_fault(
			io_record_do_read_fault, NULL);
	unregister_trace_android_vh_filemap_map_pages(
			io_record_filemap_map_pages, NULL);
	unregister_trace_android_vh_filemap_read(
			io_record_filemap_read, NULL);
}

module_init(io_record_init);
module_exit(io_record_exit);
MODULE_LICENSE("GPL");
