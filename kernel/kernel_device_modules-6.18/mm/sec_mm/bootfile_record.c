// SPDX-License-Identifier: GPL-2.0
/*
 * bootfile_record
 *
 * Copyright (C) 2026 Samsung Electronics
 *
 */
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/mutex.h>
#include <linux/string.h>
#include <linux/bitmap.h>
#include <linux/vmalloc.h>
#include <linux/atomic.h>
#include <linux/proc_fs.h>
#include <trace/hooks/mm.h>
#include <linux/namei.h>     // kern_path()
#include <trace/events/readahead.h>

#define PROC_NAME "bootfile_record"
#define MAX_PATH_LEN 256
#define MAX_BOOT_FILES 100
#define FILE_BLOCK_SIZE (4096)		/* 4KB blocks */
#define CMD_HEADER_SIZE sizeof(int)

/* bootfile structure */
struct bootfile_file {
	char filepath[MAX_PATH_LEN];
	unsigned long *bitmap;	/* The bitmap itself */
	size_t total_blocks;	/* Total blocks in bitmap */
	atomic_t set_bits;	/* Number of set bits (blocks present) */
	loff_t file_size;	/* Actual file size */
	int initialized;	/* Bitmap creation status */
	struct list_head list;
	unsigned long ino;	/* Inode number for file identification */
	struct super_block *sb;	/* Super block for file identification */
	size_t bitmap_bytes;
};

/* Global state */
static struct bootfile_file *bf_data;

static LIST_HEAD(boot_files_list);	/* protect by bf_mutex */
static DEFINE_MUTEX(bf_mutex);
static DEFINE_MUTEX(data_lock);
static atomic_t bootfile_record_status = ATOMIC_INIT(0);
static int boot_files_count;		/* protect by bf_mutex */
static void *result_buf;
static ssize_t result_buf_size;		/* Actual data size */
static struct proc_dir_entry *bootfile_record_proc;

/*
 * calculate_blocks - Calculate number of blocks needed for a given file size
 * @file_size: Size of the file in bytes
 *
 * Each block represents 4096 bytes (FILE_BLOCK_SIZE)
 *
 * Return: Number of blocks needed
 */
static size_t calculate_blocks(loff_t file_size)
{
	return (file_size + FILE_BLOCK_SIZE - 1) / FILE_BLOCK_SIZE;
}

/**
 * init_bitmap - Initialize bitmap for tracking boot file block access
 * @filepath: Path to the boot file
 * @bf: Boot file structure to initialize
 *
 * Opens the file to get its size and inode information, then allocates
 * a bitmap to track which blocks (4KB each) of the file have been accessed
 * during the boot process.
 *
 * Return: 0 on success, negative errno on failure
 */
static int init_bitmap(const char *filepath, struct bootfile_file *bf)
{
	struct path path;
	struct inode *inode;
	loff_t size;
	size_t blocks;
	size_t bitmap_bytes;
	int ret = 0;

	if (!filepath || !bf) {
		pr_err("%s: invalid parameters\n", __func__);
		return -EINVAL;
	}

	ret = kern_path(filepath, LOOKUP_FOLLOW, &path);
	if (ret) {
		pr_err("%s: kern_path('%s') failed, err=%d\n", __func__, filepath, ret);
		return ret;
	}

	/* Get file size */
	inode = d_inode(path.dentry);
	if (!inode) {
		pr_err("%s: no inode for '%s'\n", __func__, filepath);
		ret = -ENOENT;
		goto out_close;
	}

	/* Checking regular file */
	if (!S_ISREG(inode->i_mode)) {
		pr_err("%s: '%s' is not a regular file (mode=0%o)\n",
			__func__, filepath, inode->i_mode);
		ret = -EINVAL;
		goto out_close;
	}

	size = i_size_read(inode);

	if (size <= 0) {
		pr_err("%s: invalid file size %lld for %s\n",
				__func__, size, filepath);
		ret = -EINVAL;
		goto out_close;
	}

	/* Calculate blocks */
	blocks = calculate_blocks(size);

	/* Allocate bitmap */
	bitmap_bytes = BITS_TO_LONGS(blocks) * sizeof(unsigned long);
	bf->bitmap = kzalloc(bitmap_bytes, GFP_KERNEL);
	if (!bf->bitmap) {
		ret = -ENOMEM;
		goto out_close;
	}

	/* Store file information */
	bf->total_blocks = blocks;
	bf->file_size = size;
	atomic_set(&bf->set_bits, 0);
	bf->initialized = 1;
	bf->ino = inode->i_ino;
	bf->sb = inode->i_sb;
	bf->bitmap_bytes = bitmap_bytes;

out_close:
	path_put(&path);
	return ret;
}

/**
 * clear_bitmap - Clear bitmap and reset boot file structure
 * @bf: Boot file structure to clear
 *
 * Frees the bitmap memory and resets all fields in the boot file structure
 * to their initial values. This is called when removing a boot file or
 * during module cleanup.
 */
static void clear_bitmap(struct bootfile_file *bf)
{
	if (!bf)
		return;

	kfree(bf->bitmap);
	bf->bitmap = NULL;
	bf->total_blocks = 0;
	atomic_set(&bf->set_bits, 0);
	bf->file_size = 0;
	bf->filepath[0] = '\0';
	bf->initialized = 0;
	bf->ino = 0;
	bf->sb = NULL;
	bf->bitmap_bytes = 0;
}

/**
 * bootfile_stream_paths - Extract file path from array of bytes and initialize bootfile structures
 * 
 * Called when userspace write proc cmd 1:
 * replaces any previous bootfile configuration: free old bitmaps and bf_data,
 * allocate a new bootfile_file array, then read NUL-terminated paths from userspace.
 * for each valid path, init_bitmap() resolves the file, records inode/super_block identity, and allocate per-file block access bitmap.
 * succesfully initialized entries are linked onto boot_files_list.
 *
 * On success, returns the number of files registered.
 * Return -ENOMEM if bf_data allocation fails.
 **/
static int bootfile_stream_paths(const char __user **uptr,
									const char __user *uend,
									int num_paths)
{
	char path_buf[MAX_PATH_LEN];  
	struct bootfile_file *entry, *bf, *new_bf_data;
	int i;
	int bitmap;
	long copied;
	
	/* Allocate bf_data with exact size needed */
	new_bf_data = vzalloc(sizeof(struct bootfile_file) * num_paths);
	if (!new_bf_data)
		return -ENOMEM;

	/* Clear existing list */
	while (!list_empty(&boot_files_list)) {
		entry = list_first_entry(&boot_files_list,
				struct bootfile_file, list);
		list_del(&entry->list);
		clear_bitmap(entry);
	}

	/* Free old bf_data if exists */
	if (bf_data) {
		vfree(bf_data);
		bf_data = NULL;
	}

	/* Set new bf_data */
	bf_data = new_bf_data;
	boot_files_count = 0;

	for (i = 0; i < num_paths; i++) {
		if (*uptr >= uend)
			break;
		
		copied = strncpy_from_user(path_buf, *uptr, MAX_PATH_LEN);
		if (copied < 0)
			break;
		
		if (copied == 0) {
			*uptr += 1;
			continue;
		}

		if (copied >= MAX_PATH_LEN) {
			pr_warn("%s: path too long, skipping\n", __func__);
			*uptr += copied + 1;
			continue;
		}
		
		/* Copy path, ensure null-termination */
		bf = bf_data + boot_files_count;
		memcpy(bf->filepath, path_buf, copied);
		bf->filepath[copied] = '\0';

		bitmap = init_bitmap(bf->filepath, bf);
		if (bitmap < 0) {
			pr_err("%s: failed to init bitmap for %s, error %d\n",
					__func__, bf->filepath, bitmap);
			bf->filepath[0] = '\0';
		} else {
			INIT_LIST_HEAD(&bf->list);
			list_add_tail(&bf->list, &boot_files_list);
			boot_files_count++;
		}
		
		*uptr += copied + 1;
	}

	if (boot_files_count == 0)
		return -EINVAL;

	return boot_files_count;
}

/**
 * read_record - Read boot file bitmap data into result buffer
 *
 * Serializes boot file bitmap data for reading by userspace. The function
 * uses a two-pass algorithm: first pass calculates the total size needed,
 * allocates the result buffer, second pass copies all bitmap data.
 *
 * The result buffer contains for each boot file:
 * - Path length (int)
 * - File path string
 * - Bitmap size in bytes (size_t)
 * - Bitmap data
 *
 * The function is thread-safe and uses mutex locking to protect global data
 * structures.
 *
 * Return: Total bytes written to result buffer on success, negative errno on failure
 */
static ssize_t read_record(void)
{
	void *cursor;
	void *temp_buf = NULL;
	struct bootfile_file *bf;
	int cnt, files_processed = 0;
	size_t path_len, set_bits;
	size_t total_bytes = 0;
	ssize_t used_bytes = 0;

	mutex_lock(&bf_mutex);

	if (!bf_data || boot_files_count == 0) {
		pr_debug("%s: no boot files to record\n", __func__);
		mutex_unlock(&bf_mutex);
		return 0;
	}

	/* First pass: calculate needed size */
	for (cnt = 0; cnt < boot_files_count; cnt++) {
		bf = bf_data + cnt;
		if (bf->initialized && bf->bitmap) {
			path_len = strlen(bf->filepath);
			total_bytes += sizeof(int) + path_len +
				sizeof(size_t) + bf->bitmap_bytes;
		}
	}

	/* Allocate buffer with calculated size */
	if (total_bytes > 0) {
		temp_buf = vzalloc(total_bytes);
		if (!temp_buf) {
			mutex_unlock(&bf_mutex);
			return -ENOMEM;
		}
	}

	/* Second pass: copy data */
	cursor = temp_buf;
	for (cnt = 0; cnt < boot_files_count; cnt++) {
		bf = bf_data + cnt;
		if (bf->initialized && bf->bitmap) {
			path_len = strlen(bf->filepath);
			set_bits = atomic_read(&bf->set_bits);

			/*
			pr_debug("%s: processing file %d: %s, set_bits=%zu, bitmap_bytes=%zu\n",
					__func__, cnt, bf->filepath, set_bits, bf->bitmap_bytes);
			*/

			memcpy(cursor, &path_len, sizeof(int));
			cursor += sizeof(int);

			memcpy(cursor, bf->filepath, path_len);
			cursor += path_len;

			memcpy(cursor, &bf->bitmap_bytes, sizeof(size_t));
			cursor += sizeof(size_t);

			memcpy(cursor, bf->bitmap, bf->bitmap_bytes);
			cursor += bf->bitmap_bytes;

			files_processed++;
		}
	}

	used_bytes = temp_buf ? (cursor - temp_buf) : 0;
	mutex_unlock(&bf_mutex);

	mutex_lock(&data_lock);
	if (result_buf) {
		vfree(result_buf);
		result_buf = NULL;
	}
	result_buf = temp_buf;
	result_buf_size = used_bytes;
	mutex_unlock(&data_lock);

	/*
	pr_info("%s: processed %d files, allocated %zu bytes, used %zd\n",
			__func__, files_processed, total_bytes, used_bytes);
	*/

	return used_bytes;
}

static void release_bootfile_record_resources(void)
{
	struct bootfile_file *entry;

	atomic_set(&bootfile_record_status, 0);
	mutex_lock(&data_lock);
	if (result_buf) {
		vfree(result_buf);
		result_buf = NULL;
	}
	result_buf_size = 0;
	mutex_unlock(&data_lock);
	mutex_lock(&bf_mutex);
	while (!list_empty(&boot_files_list)) {
		entry = list_first_entry(&boot_files_list, struct bootfile_file, list);
		list_del(&entry->list);
		clear_bitmap(entry);
	}
	if (bf_data) {
		vfree(bf_data);
		bf_data = NULL;
	}
	boot_files_count = 0;
	mutex_unlock(&bf_mutex);
}

/**
 * record_filemap_info - Record page cache access for boot files
 * @inode: Inode of the file being accessed
 * @offset: Starting page offset in the file
 * @nr_pages: Number of pages being accessed
 *
 * This function is called from the page cache layer (filemap.c) when pages
 * are read into cache. It records which pages of boot files have been accessed
 * by setting bits in the corresponding bitmaps. This information can later be
 * retrieved to analyze boot file access patterns.
 *
 * The function only records information when recording is active and for files
 * that match the boot files configured in XML.
 *
 * Note: This is called in the page cache hot path, so it must be very fast.
 * No locking is used to avoid performance impact; race conditions with
 * parse_boot_files() are acceptable as they will only cause a few missed or
 * duplicate page recordings during configuration reload.
 */
static void record_filemap_info(struct inode *inode,
		pgoff_t offset, unsigned int nr_pages)
{
	struct bootfile_file *bf;
	unsigned int i;
	pgoff_t next_offset = offset;

	if (!atomic_read(&bootfile_record_status))
		return;

	if (READ_ONCE(boot_files_count) == 0)
		return;

	list_for_each_entry(bf, &boot_files_list, list) {
		if (inode && bf->ino != 0 && bf->sb &&
				bf->ino == inode->i_ino &&
				bf->sb == inode->i_sb) {
			for (i = 0; i < nr_pages; i++) {
				next_offset = offset + i;
				if (next_offset >= bf->total_blocks)
					return;
				if (!test_and_set_bit(next_offset, bf->bitmap))
					atomic_add(1, &bf->set_bits);
			}
			break;
		}
	}
}

static int bootfile_get_user_int(const char __user *ubuf, int *val)
{
	int tmp;

	if (copy_from_user(&tmp, ubuf, sizeof(tmp)))
		return -EFAULT;
	*val = tmp;
	return 0;
}

/**
 * bootfile_io_record_write - Write handler for bootfile record procfs interface
 * @file: The procfs file structure
 * @buf: User space buffer containing the command
 * @count: Number of bytes to write
 * @ppos: Current position in the file
 *
 * Wire format (little-endian int32):
 * - cmd 1: [cmd][path_count][path1\0path2\0...] initialize bootfile paths
 * - cmd 2: start capturing page cache access
 * - cmd 3: stop capturing (set status = 0)
 * - cmd 4: prepare captured data for reading (serialize bitmaps to result_buf)
 * - cmd 5: reset all bitmaps (clear for fresh capture cycle)
 *
 * Return: Number of bytes written, or negative errno on failure
 */
static ssize_t bootfile_io_record_write(struct file *file, const char __user *buf,
		size_t count, loff_t *ppos)
{
	int cmd;
	int rv;
	int ret;
	int num_paths;
	int reset_count;
	struct bootfile_file *bf;
	const char __user *uptr;
	const char __user *uend;

	if (count < CMD_HEADER_SIZE)
		return -EINVAL;

	rv = bootfile_get_user_int(buf, &cmd);
	if (rv < 0)
		return rv;

	switch (cmd) {
	case 1:
		if (count < 2 * CMD_HEADER_SIZE)
			return -EINVAL;

		rv = bootfile_get_user_int(buf + CMD_HEADER_SIZE, &num_paths);
		if (rv < 0)
			return rv;
		if (num_paths <= 0 || num_paths > MAX_BOOT_FILES)
			return -EINVAL;

		uptr = buf + 2 * CMD_HEADER_SIZE;
		uend = buf + count;

		mutex_lock(&bf_mutex);
		ret = bootfile_stream_paths(&uptr, uend, num_paths);
		mutex_unlock(&bf_mutex);
		if (ret < 0) {
			pr_err("%s: failed to receive bootfile list from userspace (%d)\n",
					__func__, ret);
			return ret;
		}
		break;
	case 2:
		if (boot_files_count == 0) {
			pr_warn("%s: no boot files initialized, use cmd 1 first\n", __func__);
			return -EINVAL;
		}
		if (atomic_read(&bootfile_record_status)) {
			pr_warn("%s: capture already active\n", __func__);
			return -EBUSY;
		}
		atomic_set(&bootfile_record_status, 1);
		break;
	case 3:
		atomic_set(&bootfile_record_status, 0);
		break;
	case 4:
		if (atomic_read(&bootfile_record_status)) {
			pr_warn("%s: cannot prepare data while recording in progress\n", __func__);
			return -EBUSY;
		}
		ret = read_record();
		if (ret <= 0) {
			pr_warn("%s: no data to record\n", __func__);
			return -ENODATA;
		}
		break;
	case 5:
		mutex_lock(&bf_mutex);
		reset_count = 0;
		list_for_each_entry(bf, &boot_files_list, list) {
			if (bf->bitmap && bf->initialized) {
				memset(bf->bitmap, 0, bf->bitmap_bytes);
				atomic_set(&bf->set_bits, 0);
				reset_count++;
			}
		}
		mutex_unlock(&bf_mutex);
		break;
	default:
		pr_err("%s: invalid command %d (valid: 1-5)\n", __func__, cmd);
		return -EINVAL;
	}

	return count;
}

/**
 * bootfile_io_record_read - Read recorded boot file data to user space
 * @file: The procfs file structure
 * @buf: User space buffer to copy data to
 * @count: Number of bytes to read
 * @ppos: Current position in the file
 *
 * Reads recorded boot file bitmap data from result_buf to user space.
 * Frees result_buf automatically when EOF is reached.
 *
 * Return: Number of bytes read, or negative errno on failure
 */
static ssize_t bootfile_io_record_read(struct file *file, char __user *buf,
		size_t count, loff_t *ppos)
{
	ssize_t bytes_to_read = 0;
	ssize_t bytes_remaining;
	bool is_eof = false;

	mutex_lock(&data_lock);

	/* Don't allow reading while recording is in progress */
	if (atomic_read(&bootfile_record_status)) {
		pr_warn("%s: recording in progress\n", __func__);
		mutex_unlock(&data_lock);
		return 0;
	}

	/* Calculate bytes available */
	bytes_remaining = result_buf_size - *ppos;

	if (bytes_remaining <= 0)
		goto out;

	/* Calculate bytes to read in this call */
	bytes_to_read = min_t(ssize_t, count, bytes_remaining);

	/* Copy data to user space */
	if (copy_to_user(buf, result_buf + *ppos, bytes_to_read)) {
		pr_err("%s: copy_to_user failed\n", __func__);
		mutex_unlock(&data_lock);
		return -EFAULT;
	}

	/* Update position */
	*ppos += bytes_to_read;

	/* Check if this is EOF after this read */
	if (*ppos >= result_buf_size)
		is_eof = true;

	/* Free buffer and reset if EOF reached */
	if (is_eof) {
		if (result_buf) {
			vfree(result_buf);
			result_buf = NULL;
		}
		result_buf_size = 0;
		pr_debug("%s: freed result buffer after EOF\n", __func__);
	}

out:
	mutex_unlock(&data_lock);
	return bytes_to_read;
}

static const struct proc_ops proc_bootfile_fops = {
	.proc_write = bootfile_io_record_write,
	.proc_read = bootfile_io_record_read,
	.proc_lseek = generic_file_llseek,
	.proc_release = NULL,
};

static void record_page_cache_read(void *data, struct inode *inode,
		pgoff_t index, unsigned long count)
{
	if (count)
		record_filemap_info(inode, index, count);
}

static void record_page_cache_ra(void *data, struct inode *inode,
		pgoff_t index, struct file_ra_state *ra, unsigned long count)
{
	if (count)
		record_filemap_info(inode, index, count);
}

static void record_filemap_fault(void *data, struct file *file, pgoff_t index)
{
	record_filemap_info(file->f_inode, index, 1);
}

static void record_page_cache_readahead_start(void *data,
		struct file *file, pgoff_t pgoff,
		unsigned int nr_to_read, bool sync)
{
	struct inode *inode;
	loff_t file_size;
	pgoff_t total_pages;

	inode = file_inode(file);

	if (!inode)
		return;

	/* Get actual file size in bytes and convert to pages */
	file_size = i_size_read(inode);
	total_pages = (file_size + PAGE_SIZE - 1) >> PAGE_SHIFT;

	/* If readahead request is 0 or exceeds file size, cap it to total_pages */
	if (nr_to_read == 0 || nr_to_read >= total_pages) {
		nr_to_read = total_pages;
	}
	record_filemap_info(inode, pgoff, nr_to_read);
}

static void record_filemap_get_folio(void *data,
		struct address_space *mapping, pgoff_t index,
		int fgp_flags, gfp_t gfp_mask, struct folio *folio)
{
	struct inode *inode;
	unsigned int nr_to_read;

	/* Only record if folio is valid (allocated or found in cache) */
	if (!folio)
		return;

	inode = mapping->host;
	nr_to_read = folio_nr_pages(folio);

	record_filemap_info(inode, index, nr_to_read);
}

static void record_filemap_read(void *data,
		struct file *file, loff_t pos, size_t size)
{
	struct inode *inode;
	pgoff_t page_offset;
	unsigned int nr_pages;

	if (!file || !size)
		return;

	inode = file_inode(file);
	if (!inode)
		return;

	/* Convert byte offset to page offset */
	page_offset = pos >> PAGE_SHIFT;
	nr_pages = (size + PAGE_SIZE - 1) >> PAGE_SHIFT;

	/* Record pages that were requested */
	record_filemap_info(inode, page_offset, nr_pages);
}

static void record_filemap_map_pages(void *data,
		struct file *file, pgoff_t orig_start_pgoff,
		pgoff_t first_pgoff, pgoff_t last_pgoff, vm_fault_t ret)
{
	struct inode *inode;
	unsigned int nr_pages;

	if (!file)
		return;

	inode = file_inode(file);
	if (!inode)
		return;

	/* Calculate number of pages in fault-around range from original start */
	nr_pages = last_pgoff - orig_start_pgoff + 1;

	/* Record all pages in the fault-around range from orig_start_pgoff */
	record_filemap_info(inode, orig_start_pgoff, nr_pages);
}

/**
 * bootfile_record_init - Module initialization function
 *
 * Creates the /proc interface for boot file recording control. Boot file
 * data structures are allocated dynamically in parse_boot_files() when
 * XML configuration is loaded. Result buffer is allocated dynamically
 * in read_record() when needed.
 *
 * Return: 0 on success, negative errno on failure
 */
static int __init bootfile_record_init(void)
{
	/* Create procfs entry for boot file recording control */
	bootfile_record_proc = proc_create(PROC_NAME, 0644, NULL, &proc_bootfile_fops);
	if (!bootfile_record_proc) {
		pr_err("Failed to create procfs entry\n");
		return -ENOMEM;
	}
	register_trace_android_vh_filemap_read(record_filemap_read, NULL);
	register_trace_android_vh_page_cache_read(record_page_cache_read, NULL);
	register_trace_android_vh_filemap_fault_start(record_filemap_fault, NULL);
	register_trace_page_cache_sync_ra(record_page_cache_ra, NULL);
	register_trace_page_cache_async_ra(record_page_cache_ra, NULL);
	register_trace_android_vh_page_cache_readahead_start(record_page_cache_readahead_start, NULL);
	register_trace_android_vh_filemap_get_folio(record_filemap_get_folio, NULL);
	register_trace_android_vh_filemap_map_pages(record_filemap_map_pages, NULL);
	return 0;
}

/**
 * bootfile_record_exit - Module cleanup function
 *
 * Frees all allocated memory including boot file data structures,
 * bitmaps, and result buffer.
 */
static void __exit bootfile_record_exit(void)
{
	unregister_trace_android_vh_filemap_read(record_filemap_read, NULL);
	unregister_trace_android_vh_page_cache_read(record_page_cache_read, NULL);
	unregister_trace_android_vh_filemap_fault_start(record_filemap_fault, NULL);
	unregister_trace_page_cache_sync_ra(record_page_cache_ra, NULL);
	unregister_trace_page_cache_async_ra(record_page_cache_ra, NULL);
	unregister_trace_android_vh_page_cache_readahead_start(record_page_cache_readahead_start, NULL);
	unregister_trace_android_vh_filemap_get_folio(record_filemap_get_folio, NULL);
	unregister_trace_android_vh_filemap_map_pages(record_filemap_map_pages, NULL);

	/* Clear all boot files from list */
	if (bootfile_record_proc) {
		proc_remove(bootfile_record_proc);
		bootfile_record_proc = NULL;
	}

	/* Frees bitmaps, bf_data, result_buf (matches command 0) */
	release_bootfile_record_resources();
}

module_init(bootfile_record_init);
module_exit(bootfile_record_exit);
MODULE_LICENSE("GPL");