// SPDX-License-Identifier: GPL-2.0
/*
 * zram_ext
 *
 * Copyright (C) 2024 Samsung Electronics
 *
 */

#include <linux/bio.h>
#include <linux/bitops.h>
#include <linux/blkdev.h>
#include <linux/freezer.h>
#include <linux/highmem.h>
#include <linux/kernel.h>
#include <linux/loop.h>
#include <linux/statfs.h>
#include <linux/sec_mm.h>
#include <linux/swap.h>
#include <linux/swapops.h>
#include <uapi/linux/falloc.h>
#include <trace/hooks/mm.h>

#include "zram_ext.h"

#define print_hex_dump_fmt(src, size) \
	print_hex_dump(KERN_ERR, "", DUMP_PREFIX_OFFSET, 16, 1, src, size, 1)

#ifdef CONFIG_ZRAM_EXT
#ifdef CONFIG_ZRAM_PERF_STAT
static void zram_perf_io_end(struct zram_wb_work *zw, int rw)
{
	struct zram *zram = zw->zram;
	struct zram_perf_stat *perf_stat = &zram->stats.perf_stat[rw];
	unsigned long nr_pages;
	ktime_t delta;

	if (!zram->perf_stat_enabled)
		return;

	nr_pages = atomic64_add_return(NR_ZWBS, &perf_stat->nr_pages);
	if (atomic64_dec_return(&perf_stat->nr_io))
		return;

	delta = ktime_sub(ktime_get_boottime(), perf_stat->start);
	atomic64_add(delta, &perf_stat->time);
	atomic64_add(nr_pages, &perf_stat->cnt);
	atomic64_sub(nr_pages, &perf_stat->nr_pages);
}

static void zram_perf_io_start(struct zram_wb_work *zw, int rw)
{
	struct zram *zram = zw->zram;
	struct zram_perf_stat *perf_stat = &zram->stats.perf_stat[rw];

	if (!zram->perf_stat_enabled)
		return;

	if (atomic64_inc_return(&perf_stat->nr_io) == 1)
		perf_stat->start = ktime_get_boottime();
}

static ssize_t perf_stat_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct zram *zram = dev_to_zram(dev);
	ssize_t ret = 0;
	int i;
	u64 cnt, time, tp;

	if (!zram->perf_stat_enabled)
		return ret;

	for (i = 0; i < NR_IO_TYPES; i++) {
		cnt = atomic64_read(&zram->stats.perf_stat[i].cnt);
		time = atomic64_read(&zram->stats.perf_stat[i].time);
		tp = cnt * NSEC_PER_SEC * PAGE_SIZE / 1024 / 1024 / time;
		ret += scnprintf(buf + ret, PAGE_SIZE - ret,
				"%5s: %8llu MB/s\n", i ? "WRITE" : "READ", tp);
	}
	return ret;
}

static ssize_t perf_stat_store(struct device *dev,
		struct device_attribute *attr, const char *buf, size_t len)
{
	struct zram *zram = dev_to_zram(dev);
	int i;
	bool val;

	if (!kstrtobool(buf, &val)) {
		zram->perf_stat_enabled = val;
		for (i = 0; i < NR_IO_TYPES; i++)
			memset(&zram->stats.perf_stat[i], 0x00,
					sizeof(struct zram_perf_stat));
	}
	return len;
}

DEVICE_ATTR_RW(perf_stat);
#endif

static unsigned long zram_reserve_bdev_chunk(struct zram *zram, bool is_lru)
{
	unsigned long chunk_idx = 1;
	unsigned long max_idx = blk_to_chunk_idx(zram->nr_pages);

#ifdef CONFIG_ZRAM_LRU_WRITEBACK
	if (is_lru)
		max_idx = blk_to_chunk_idx(zram->nr_lru_pages);
	else
		chunk_idx = blk_to_chunk_idx(zram->nr_lru_pages); 
#endif
retry:
	/* skip 0 bit to confuse zram.handle = 0 */
	chunk_idx = find_next_zero_bit(zram->chunk_bitmap, max_idx, chunk_idx);
	if (chunk_idx == max_idx)
		return 0;

	if (test_and_set_bit(chunk_idx, zram->chunk_bitmap))
		goto retry;

	atomic64_add(NR_ZWBS, &zram->stats.bd_count);
	if (!is_lru)
		atomic64_add(NR_ZWBS, &zram->stats.bd_ppr_count);
	return chunk_idx;
}

static void zram_release_bdev_chunk(struct zram *zram, unsigned long chunk_idx)
{
	unsigned long flags;

	spin_lock_irqsave(&zram->refcount_lock, flags);
	if (zram->refcount_table && !--zram->refcount_table[chunk_idx]) {
		clear_bit(chunk_idx, zram->chunk_bitmap);
		atomic64_sub(NR_ZWBS, &zram->stats.bd_count);
		if (!is_lru_idx(zram, chunk_to_blk_idx(chunk_idx)))
			atomic64_sub(NR_ZWBS, &zram->stats.bd_ppr_count);
	}
	spin_unlock_irqrestore(&zram->refcount_lock, flags);
}

void zram_release_bdev_block(struct zram *zram, unsigned long handle)
{
	int size = handle & (PAGE_SIZE - 1) ? : PAGE_SIZE;

	if (size) {
		atomic64_sub(size, &zram->stats.bd_size);
		atomic64_dec(&zram->stats.bd_objcnt);
		if (!is_lru_idx(zram, handle >> IDX_SHIFT)) {
			atomic64_sub(size, &zram->stats.bd_ppr_size);
			atomic64_dec(&zram->stats.bd_ppr_objcnt);
		}
	}
	zram_release_bdev_chunk(zram, blk_to_chunk_idx(handle >> IDX_SHIFT));
}

static void pin_chunk_bdev(struct zram *zram, unsigned long chunk_idx)
{
	unsigned long flags;

	spin_lock_irqsave(&zram->refcount_lock, flags);
	if (zram->refcount_table)
		zram->refcount_table[chunk_idx]++;
	spin_unlock_irqrestore(&zram->refcount_lock, flags);
}

static void unpin_chunk_bdev(struct zram *zram, unsigned long chunk_idx)
{
	zram_release_bdev_chunk(zram, chunk_idx);
}

static void copy_to_buf(struct page **pages, void *dst,
			int idx, int offset, int size)
{
	int sizes[2];
	u8 *src;

	sizes[0] = min_t(int, size, PAGE_SIZE - offset);
	sizes[1] = size - sizes[0];

	if (sizes[0]) {
		src = kmap_local_page(pages[idx]);
		memcpy(dst, src + offset, sizes[0]);
		kunmap_local(src);
	}
	if (sizes[1]) {
		src = kmap_local_page(pages[idx + 1]);
		memcpy(dst + sizes[0], src, sizes[1]);
		kunmap_local(src);
	}
}

static void print_hex_dump_pages(struct page **src_page, int idx)
{
	const char * const keywords[] = {"Prev", "This", "Next"};
	int min_idx = max_t(int, idx - 1, 0);
	int max_idx = min_t(int, idx + 1, NR_ZWBS - 1);
	int i;
	void *src;

	for (i = min_idx; i <= max_idx; i++) {
		pr_err("%s page\n", keywords[i - idx + 1]);
		src = kmap_local_page(src_page[i]);
		print_hex_dump_fmt(src, PAGE_SIZE);
		kunmap_local(src);
	}
}

static void check_marker(struct zram *zram, struct page **pages, int idx,
			void *addr, int size, u32 index)
{
	unsigned char lzo_marker[4] = {0x11, 0x00, 0x00};
	u32 prio;

	if (size == PAGE_SIZE)
		return;

	prio = get_slot_comp_priority(zram, index);
	if (strncmp(zram->comps[prio]->ops->name, "lzo-rle", 7))
		return;
	if (!memcmp(addr + size - 3, lzo_marker, 3))
		return;
	pr_err("%ps marker error, addr=0x%px len=%u\n", (void *)_RET_IP_, addr, size);
	if (pages)
		print_hex_dump_pages(pages, idx);
	else
		print_hex_dump_fmt(addr, size);
	zram_error_count_store(zram, ERR_TYPE1);
}

void zram_decomp_fail(struct zram *zram, u32 prio,
		u32 index, int size, int ret, void *addr)
{
	pr_err("%s Decompression failed! err=%d, index=%u, len=%d, vaddr=0x%px\n",
		zram->comps[prio]->ops->name, ret, index, size, addr);
	print_hex_dump_fmt(addr, size);
	zram_error_count_store(zram, ERR_TYPE1);
}

static int zram_decomp_page(struct zram *zram, struct page **src_page,
		struct page *dst_page, unsigned long handle)
{
	struct zram_wb_header *zhdr;
	struct zcomp_strm *zstrm;
	int page_idx = (handle >> IDX_SHIFT) & ~ZWBS_ALIGN_MASK;
	int offset = (handle >> PAGE_SHIFT) & (PAGE_SIZE - 1);
	int size = handle & (PAGE_SIZE - 1) ? : PAGE_SIZE;
	int ret = 0, header_sz = sizeof(struct zram_wb_header);
	u32 index, prio;
	u8 *src, *dst, *addr;

#ifdef CONFIG_ZRAM_LRU_WRITEBACK
	if (is_lru_idx(zram, handle >> IDX_SHIFT)) {
		page_idx = 0;
		if (size == PAGE_SIZE) {
			src = kmap_local_page(src_page[page_idx]);
			dst = kmap_local_page(dst_page);
			memcpy(dst, src, PAGE_SIZE);
			kunmap_local(dst);
			kunmap_local(src);
			return 0;
		}
	}
#endif
	src = kmap_local_page(src_page[page_idx]);
	zhdr = (struct zram_wb_header *)(src + offset);
	index = zhdr->index;
	if (zhdr->size != size) {
		pr_err("%s zhdr error, size should be %u but was %u src=0x%px offset=%u\n",
			__func__, size, zhdr->size, src, offset);
		print_hex_dump_pages(src_page, page_idx);
		zram_error_count_store(zram, ERR_TYPE2);
		kunmap_local(src);
		return -EINVAL;
	}
	dst = kmap_local_page(dst_page);
	if (size == PAGE_SIZE) {
		copy_to_buf(src_page, dst, page_idx, offset + header_sz, size);
		goto out;
	}
	prio = get_slot_comp_priority(zram, index);
	zstrm = zcomp_stream_get(zram->comps[prio]);
	if (offset + header_sz + size > PAGE_SIZE) {
		addr = zstrm->buffer;
		copy_to_buf(src_page, addr, page_idx, offset + header_sz, size);
	} else {
		addr = src + offset + header_sz;
	}
	ret = zcomp_decompress(zram->comps[prio], zstrm, addr, size, dst);
	zcomp_stream_put(zstrm);
	if (unlikely(ret))
		zram_decomp_fail(zram, prio, index, size, ret, addr);
out:
	kunmap_local(dst);
	kunmap_local(src);

	return ret;
}

static void zram_free_read_work(struct zram *zram,
		struct zram_wb_work *zw, unsigned int chunk_idx)
{
	unsigned long flags;
	int i;

	if (!is_lru_idx(zram, chunk_to_blk_idx(chunk_idx))) {
		spin_lock_irqsave(&zram->read_state_lock, flags);
		if (--zram->read_state[chunk_idx].nr_waits > 0) {
			spin_unlock_irqrestore(&zram->read_state_lock, flags);
			return;
		}
		zram->read_state[chunk_idx].zw = NULL;
		spin_unlock_irqrestore(&zram->read_state_lock, flags);
		clear_bit(chunk_idx, zram->read_bitmap);
		for (i = 0; i < NR_ZWBS; i++)
			__free_page(zw->src_page[i]);
	} else {
		__free_page(zw->src_page[0]);
	}
	kvfree(zw);
}

static int zram_try_add_read_waiter(struct zram_wb_work *zw,
		struct page *page, unsigned long handle, struct bio *parent)
{
	struct zram_read_waiter *waiter;

	spin_lock(&zw->lock);
	if (!zw->bio_chain || zw->bio_chain->bi_private != parent) {
		spin_unlock(&zw->lock);
		return -EINVAL;
	}
	spin_unlock(&zw->lock);

	waiter = kmalloc(sizeof(struct zram_read_waiter), GFP_NOIO);
	if (!waiter)
		return -EBUSY;

	spin_lock(&zw->lock);
	if (!zw->bio_chain || zw->bio_chain->bi_private != parent) {
		spin_unlock(&zw->lock);
		kfree(waiter);
		return -EINVAL;
	}
	waiter->page = page;
	waiter->handle = handle;
	INIT_LIST_HEAD(&waiter->list);
	list_add(&waiter->list, &zw->list);
	spin_unlock(&zw->lock);

	return 0;
}

static int zram_flush_read_waiter(struct zram *zram,
		struct zram_wb_work *zw, int errno)
{
	struct zram_read_waiter *waiter;

	spin_lock(&zw->lock);
	zw->bio_chain = NULL;
	while (!list_empty(&zw->list)) {
		waiter = list_last_entry(&zw->list, struct zram_read_waiter, list);
		list_del(&waiter->list);
		spin_unlock(&zw->lock);
		if (!errno)
			errno = zram_decomp_page(zram, zw->src_page,
					waiter->page, waiter->handle);
		kfree(waiter);
		spin_lock(&zw->lock);
	}
	spin_unlock(&zw->lock);

	return errno;
}

static int zram_hook_read_work(struct zram *zram, struct page *page,
		unsigned long handle, unsigned long chunk_idx,
		u32 index, struct bio *parent)
{
	struct zram_wb_work *zw;
	unsigned long flags;
	int ret = -EINVAL;

	if (!page)
		return -EBUSY;

	spin_lock_irqsave(&zram->read_state_lock, flags);
	if (!zram->read_state[chunk_idx].nr_waits) {
		spin_unlock_irqrestore(&zram->read_state_lock, flags);
		return -EBUSY;
	}
	zram->read_state[chunk_idx].nr_waits++;
	zw = zram->read_state[chunk_idx].zw;
	spin_unlock_irqrestore(&zram->read_state_lock, flags);

	ret = zram_try_add_read_waiter(zw, page, handle, parent);
	if (ret == -EINVAL) {
		wait_for_completion(&zram->read_state[chunk_idx].done);
		/* read bio returned errno */
		if (!zw->errno) {
			slot_lock(zram, index);
			ret = zram_decomp_page(zram, zw->src_page, page, handle);
			slot_unlock(zram, index);
		}
	}
	zram_free_read_work(zram, zw, chunk_idx);

	return ret;
}

static void zram_move_entry(struct zram *zram, struct page **pages,
		int idx, unsigned long blk_idx, int offset, int size, u32 index)
{
	struct zcomp_strm *zstrm;
	unsigned long handle = -ENOMEM;
	unsigned long expected = to_handle(blk_idx + idx, offset, size);
	unsigned long alloced_pages;
	int header_sz = sizeof(struct zram_wb_header);
	u8 *mem;
	u32 prio;
	gfp_t gfp_mask = __GFP_HIGHMEM | __GFP_MOVABLE | __GFP_CMA;
	bool straddled = offset + header_sz + size > PAGE_SIZE;

retry:
	slot_lock(zram, index);
	if (!slot_allocated(zram, index) ||
			!test_slot_flag(zram, index, ZRAM_WB) ||
			get_slot_handle(zram, index) != expected) {
		slot_unlock(zram, index);
		if (!IS_ERR_VALUE(handle))
			zs_free(zram->mem_pool, handle);
		return;
	}

	if (IS_ERR_VALUE(handle))
		handle = zs_malloc(zram->mem_pool, size,
				__GFP_KSWAPD_RECLAIM | __GFP_NOWARN | gfp_mask,
				page_to_nid(pages[idx]));
	if (IS_ERR_VALUE(handle)) {
		slot_unlock(zram, index);
		handle = zs_malloc(zram->mem_pool, size, GFP_KERNEL | gfp_mask,
				page_to_nid(pages[idx]));
		goto retry;
	}
	alloced_pages = zs_get_total_pages(zram->mem_pool);
	update_used_max(zram, alloced_pages);

	if (straddled) {
		zstrm = zcomp_stream_get(zram->comps[ZRAM_PRIMARY_COMP]);
		copy_to_buf(pages, zstrm->buffer, idx, offset + header_sz, size);
		zs_obj_write(zram->mem_pool, handle, zstrm->buffer, size);
		zcomp_stream_put(zstrm);
	} else {
		mem = kmap_local_page(pages[idx]);
		zs_obj_write(zram->mem_pool, handle,
				mem + offset + header_sz, size);
		kunmap_local(mem);
	}

	atomic64_add(size, &zram->stats.compr_data_size);
	prio = get_slot_comp_priority(zram, index);
	slot_free(zram, index);
	set_slot_handle(zram, index, handle);
	set_slot_size(zram, index, size);
	set_slot_comp_priority(zram, index, prio);
	if (size == PAGE_SIZE) {
		set_slot_flag(zram, index, ZRAM_HUGE);
		atomic64_inc(&zram->stats.huge_pages);
	}
#ifdef CONFIG_ZRAM_LRU_WRITEBACK
	add_to_lru_list(zram, index);
#endif
	slot_unlock(zram, index);
	atomic64_inc(&zram->stats.pages_stored);
}

static void zram_move_to_zspool(struct zram *zram, struct page **pages,
				unsigned long blk_idx)
{
	struct zram_wb_header *zhdr;
	int size, offset = 0, idx = 0;
	int header_sz = sizeof(struct zram_wb_header);
	u32 index, max_index = zram->disksize >> PAGE_SHIFT;
	u8 *mem;

	while (idx < NR_ZWBS) {
		mem = kmap_local_page(pages[idx]);
		zhdr = (struct zram_wb_header *)(mem + offset);
		index = zhdr->index;
		size = zhdr->size;
		kunmap_local(mem);

		/* last object */
		if (index == UINT_MAX && size == 0) {
			idx++;
			offset = 0;
			continue;
		}

		/* corrupted page */
		if (index >= max_index || size > PAGE_SIZE)
			break;

		/* store entry in zspool */
		zram_move_entry(zram, pages, idx, blk_idx, offset, size, index);

		offset += (size + header_sz);
		idx += (offset / PAGE_SIZE);
		offset %= PAGE_SIZE;
		/* check next offset again */
		if (offset + header_sz > PAGE_SIZE) {
			idx++;
			offset = 0;
		}
	}
}

static void zram_read_done_work(struct work_struct *work)
{
	struct zram_wb_work *zw = container_of(work, struct zram_wb_work, work);
	struct zram *zram = zw->zram;
	struct page **src_page = zw->src_page;
	struct page *dst_page = zw->dst_page;
	struct bio *bio = zw->bio;
	struct bio *bio_chain = zw->bio_chain;
	unsigned long blk_idx = (zw->handle >> IDX_SHIFT) & ZWBS_ALIGN_MASK;
	unsigned long chunk_idx = blk_to_chunk_idx(blk_idx);
	int errno = blk_status_to_errno(bio->bi_status);
	bool is_lru = is_lru_idx(zram, blk_idx);

	if (dst_page) {
		if (errno)
			bio_chain->bi_status = bio->bi_status;
		else if (zram_decomp_page(zram, src_page, dst_page, zw->handle))
			bio_chain->bi_status = BLK_STS_IOERR;
		if (!is_lru && zram_flush_read_waiter(zram, zw, errno))
			bio_chain->bi_status = BLK_STS_IOERR;
		bio_endio(bio_chain);
	}

	if (!errno && !is_lru)
		zram_move_to_zspool(zram, zw->src_page, blk_idx);
	zram_free_read_work(zram, zw, chunk_idx);
	unpin_chunk_bdev(zram, chunk_idx);
	atomic_dec(&zram->workers_inflight);
	bio_put(bio);
}

static void zram_read_end_io(struct bio *bio)
{
	struct page *page = bio->bi_io_vec[0].bv_page;
	struct zram_wb_work *zw = (struct zram_wb_work *)page_private(page);
	struct zram *zram = zw->zram;
	unsigned long chunk_idx = blk_to_chunk_idx(zw->handle >> IDX_SHIFT);
	int errno = blk_status_to_errno(bio->bi_status);

#ifdef CONFIG_ZRAM_PERF_STAT
	zram_perf_io_end(zw, READ);
#endif
	if (errno) {
		zw->errno = errno;
		pr_err("%s read bio returned errno %d\n", __func__, errno);
	}
	if (!is_lru_idx(zram, chunk_to_blk_idx(chunk_idx)))
		complete_all(&zram->read_state[chunk_idx].done);

	INIT_WORK(&zw->work, zram_read_done_work);
	schedule_work(&zw->work);
}

static bool zram_read_from_bdev(struct zram *zram, struct page *page,
		unsigned long handle, struct bio *parent, bool is_lru)
{
	struct zram_wb_work *zw;
	struct bio *bio;
	unsigned long blk_idx;
	unsigned long chunk_idx;
	unsigned long flags;
	int i;
	int nr_pages;

	bio = bio_alloc(zram->bdev, NR_ZWBS, REQ_OP_READ, GFP_NOIO);
	if (!bio)
		return false;
	zw = kvzalloc(sizeof(struct zram_wb_work), GFP_NOIO);
	if (!zw) {
		bio_put(bio);
		return false;
	}
	zw->dst_page = page;
	zw->zram = zram;
	zw->bio = bio;
	zw->handle = handle;
	if (is_lru) {
		blk_idx = handle >> IDX_SHIFT;
		nr_pages = 1;
		atomic64_inc(&zram->stats.bd_reads);
	} else {
		blk_idx = (handle >> IDX_SHIFT) & ZWBS_ALIGN_MASK;
		nr_pages = NR_ZWBS;
		atomic64_add(NR_ZWBS, &zram->stats.bd_reads);
		atomic64_add(NR_ZWBS, &zram->stats.bd_ppr_reads);
	}
	bio->bi_end_io = zram_read_end_io;
	bio->bi_iter.bi_sector = blk_idx * (PAGE_SIZE >> 9);
	for (i = 0; i < nr_pages; i++) {
		zw->src_page[i] = alloc_page(GFP_NOIO | __GFP_HIGHMEM);
		if (!zw->src_page[i])
			goto free_pages;
		__bio_add_page(bio, zw->src_page[i], PAGE_SIZE, 0);
	}
	set_page_private(zw->src_page[0], (unsigned long)zw);
	if (parent) {
		zw->bio_chain = bio_alloc(zram->bdev, 1, REQ_OP_READ, GFP_NOIO);
		if (!zw->bio_chain)
			goto free_pages;
		zw->bio_chain->bi_opf = parent->bi_opf;
		bio_chain(zw->bio_chain, parent);
	}
#ifdef CONFIG_ZRAM_PERF_STAT
	zram_perf_io_start(zw, READ);
#endif
	if (!is_lru) {
		chunk_idx = blk_to_chunk_idx(blk_idx);
		INIT_LIST_HEAD(&zw->list);
		spin_lock_init(&zw->lock);
		init_completion(&zram->read_state[chunk_idx].done);
		spin_lock_irqsave(&zram->read_state_lock, flags);
		zram->read_state[chunk_idx].nr_waits = 1;
		zram->read_state[chunk_idx].zw = zw;
		spin_unlock_irqrestore(&zram->read_state_lock, flags);
	}
	atomic_inc(&zram->workers_inflight);
	submit_bio(bio);

	return true;
free_pages:
	for (i = 0; i < nr_pages; i++) {
		if (!zw->src_page[i])
			break;
		__free_page(zw->src_page[i]);
	}
	kvfree(zw);
	bio_put(bio);

	return false;
}

static int try_read_from_bdev(struct zram *zram, struct page *page,
		u32 index, struct bio *parent)
{
	unsigned long handle;
	unsigned long chunk_idx;
	int ret;
	bool is_lru;

	slot_lock(zram, index);
	if (!test_slot_flag(zram, index, ZRAM_WB)) {
		slot_unlock(zram, index);
		return -ENOENT;
	}
	handle = get_slot_handle(zram, index);
	chunk_idx = blk_to_chunk_idx(handle >> IDX_SHIFT);
	pin_chunk_bdev(zram, chunk_idx);
	is_lru = is_lru_idx(zram, chunk_to_blk_idx(chunk_idx));
	if (!is_lru && test_and_set_bit(chunk_idx, zram->read_bitmap)) {
		slot_unlock(zram, index);
		ret = zram_hook_read_work(zram, page, handle,
				chunk_idx, index, parent);
		unpin_chunk_bdev(zram, chunk_idx);
		return ret;
	}
	slot_unlock(zram, index);
	if (!zram_read_from_bdev(zram, page, handle, parent, is_lru)) {
		clear_bit(chunk_idx, zram->read_bitmap);
		unpin_chunk_bdev(zram, chunk_idx);
		return -EBUSY;
	}
	if (page)
		atomic64_inc(&zram->stats.bd_objreads);
	return 0;
}

int zram_read_page(struct zram *zram, struct page *page, u32 index,
			  struct bio *parent)
{
	int ret;

	slot_lock(zram, index);
	while (test_slot_flag(zram, index, ZRAM_WB)) {
		slot_unlock(zram, index);
		ret = try_read_from_bdev(zram, page, index, parent);
		if (ret == -EBUSY)
			schedule_timeout_uninterruptible(1);
		else if (!ret || ret != -ENOENT)
			return ret;
		slot_lock(zram, index);
	}
	ret = read_from_zspool(zram, page, index);
#ifdef CONFIG_ZRAM_LRU_WRITEBACK
	move_to_lru_list_tail(zram, index);
#endif
	slot_unlock(zram, index);
	return ret;
}

static int zram_prefetchd(void *data)
{
	struct zram *zram = data;
	struct zram_request *req;
	struct list_head *list = &zram->prefetch_list;
	u32 index;

	set_freezable();

	while (!kthread_should_stop()) {
		wait_event_freezable(zram->prefetch_wait,
				atomic_read(&zram->nr_prefetch) ||
				kthread_should_stop());
		while (atomic_read(&zram->nr_prefetch)) {
			if (try_to_freeze() || kthread_should_stop())
				break;
			spin_lock(&zram->prefetch_lock);
			req = list_last_entry(list, struct zram_request, list);
			while (req->first < req->last) {
				index = req->index[req->first++];
				atomic_dec(&zram->nr_prefetch);
				spin_unlock(&zram->prefetch_lock);
				try_read_from_bdev(zram, NULL, index, NULL);
				spin_lock(&zram->prefetch_lock);
			}
			spin_unlock(&zram->prefetch_lock);
			if (req->first == MAX_REQ_IDX) {
				spin_lock(&zram->prefetch_lock);
				list_del_init(&req->list);
				spin_unlock(&zram->prefetch_lock);
				kvfree(req);
			}
		}
	}
	return 0;
}

static bool zram_wb_available(struct zram *zram)
{
	struct loop_device *lo;
	struct inode *inode;
	struct dentry *root;
	struct kstatfs statbuf;
	u64 min_free_blocks;
	int ret;

	if (!zram->backing_dev || !zram->bdev || !zram->bdev->bd_disk)
		return false;

	if (zram->wb_limit_enable && !zram->bd_wb_limit)
		return false;

	if (atomic64_read(&zram->stats.bd_count) == zram->nr_pages)
		return false;
	if (atomic64_read(&zram->stats.bd_objcnt) >= zram->nr_pages * 4)
		return false;

	lo = zram->bdev->bd_disk->private_data;
	if (!lo || !lo->lo_backing_file)
		return false;

	inode = lo->lo_backing_file->f_mapping->host;
	root = inode->i_sb->s_root;
	if (!root->d_sb->s_op->statfs)
		return false;

	ret = root->d_sb->s_op->statfs(root, &statbuf);
	if (ret)
		return false;
	/*
	 * To guarantee "reserved block(133MB on Q-os)" for system,
	 * SQZR is triggered only when devices have enough storage free space
	 * more than SZ_1G or reserved block * 2.
	 */
	min_free_blocks = max_t(u64, SZ_1G / statbuf.f_bsize,
			(statbuf.f_bfree - statbuf.f_bavail) * 2);
	if (statbuf.f_bavail < min_free_blocks)
		return false;

	return true;
}

static void fallocate_block(struct zram *zram, unsigned long blk_idx)
{
	struct block_device *bdev = zram->bdev;

	if (!bdev)
		return;

	mutex_lock(&zram->falloc_lock);
	/* check 2MB block bitmap. if unset, fallocate 2MB block at once */
	if (!test_and_set_bit(blk_idx / NR_FALLOC_PAGES, zram->falloc_bitmap)) {
		struct loop_device *lo = bdev->bd_disk->private_data;
		struct file *file = lo->lo_backing_file;
		loff_t pos = (blk_idx & FALLOC_ALIGN_MASK) << PAGE_SHIFT;
		loff_t len = NR_FALLOC_PAGES << PAGE_SHIFT;
		int mode = FALLOC_FL_KEEP_SIZE;
		int ret;

		file_start_write(file);
		ret = file->f_op->fallocate(file, mode, pos, len);
		if (ret)
			pr_err("%s pos %lx failed %d\n", __func__, (unsigned long)pos, ret);
		file_end_write(file);
	}
	mutex_unlock(&zram->falloc_lock);
}

static void free_writeback_buffer(struct zram_wb_buffer *buf)
{
	int i;

	for (i = 0; i < NR_ZWBS; i++)
		if (buf->page[i])
			__free_page(buf->page[i]);
	kvfree(buf);
}

static struct zram_wb_buffer *alloc_writeback_buffer(void)
{
	struct zram_wb_buffer *buf;
	int i;

	buf = kvzalloc(sizeof(struct zram_wb_buffer), GFP_KERNEL);
	if (!buf)
		return NULL;

	for (i = 0; i < NR_ZWBS; i++) {
		buf->page[i] = alloc_page(GFP_KERNEL);
		if (!buf->page[i])
			goto out;
	}
	return buf;

out:
	free_writeback_buffer(buf);
	return NULL;
}

static void mark_end_of_page(struct zram_wb_buffer *buf)
{
	struct zram_wb_header *zhdr;
	struct page *page = buf->page[buf->idx];
	int offset = buf->off[buf->idx];
	void *mem;

	if (offset + sizeof(struct zram_wb_header) <= PAGE_SIZE) {
		mem = kmap_local_page(page);
		zhdr = (struct zram_wb_header *)(mem + offset);
		zhdr->index = UINT_MAX;
		zhdr->size = 0;
		kunmap_local(mem);
	}
}

static int zram_writeback_fill_page(struct zram *zram,
		struct zram_wb_buffer *buf, u32 index, bool is_lru)
{
	struct zcomp_strm *zstrm;
	struct zram_wb_header *zhdr;
	unsigned long handle;
	int idx = buf->idx;
	int offset = buf->off[idx];
	int size, prio, sizes[2];
	int header_sz = sizeof(struct zram_wb_header);
	void *src, *dst;

	slot_lock(zram, index);
	if (!slot_allocated(zram, index) ||
			!test_slot_flag(zram, index, ZRAM_IDLE) ||
			test_slot_flag(zram, index, ZRAM_WB) ||
			test_slot_flag(zram, index, ZRAM_SAME) ||
			test_slot_flag(zram, index, ZRAM_PP_SLOT)) {
		slot_unlock(zram, index);
		return 0;
	}
	size = get_slot_size(zram, index);
	if (is_lru && size == PAGE_SIZE)
		header_sz = 0;
	if (((is_lru || idx == NR_ZWBS - 1) &&
			offset + header_sz + size > PAGE_SIZE) ||
			offset + header_sz > PAGE_SIZE) {
		slot_unlock(zram, index);
		return -ENOSPC;
	}
	/*
	 * Clearing ZRAM_PP_SLOT is duty of caller.
	 * IOW, slot_free never clear it.
	 */
	set_slot_flag(zram, index, ZRAM_PP_SLOT);
	/* Need for hugepage writeback racing */
	set_slot_flag(zram, index, ZRAM_IDLE);

	handle = get_slot_handle(zram, index);
	if (!handle) {
		clear_slot_flag(zram, index, ZRAM_PP_SLOT);
		clear_slot_flag(zram, index, ZRAM_IDLE);
		slot_unlock(zram, index);
		return -ENOENT;
	}
	prio = get_slot_comp_priority(zram, index);
	zstrm = zcomp_stream_get(zram->comps[prio]);
	src = zs_obj_read_begin(zram->mem_pool, handle, zstrm->local_copy);
	dst = kmap_local_page(buf->page[idx]);
	if (header_sz) {
		zhdr = (struct zram_wb_header *)(dst + offset);
		zhdr->index = index;
		zhdr->size = size;
		dst = (u8 *)(zhdr + 1);
	}
	if (offset + header_sz + size > PAGE_SIZE) {
		sizes[0] = PAGE_SIZE - (offset + header_sz);
		sizes[1] = size - sizes[0];
		memcpy(dst, src, sizes[0]);
		kunmap_local(dst);
		dst = kmap_local_page(buf->page[idx + 1]);
		memcpy(dst, src + sizes[0], sizes[1]);
		buf->off[idx + 1] = sizes[1];
	} else {
		memcpy(dst, src, size);
	}
	kunmap_local(dst);
	check_marker(zram, NULL, 0, src, size, index);
	zs_obj_read_end(zram->mem_pool, handle, src);
	zcomp_stream_put(zstrm);
	slot_unlock(zram, index);

	return size;
}

static void clear_slot_flags(struct zram *zram, struct zram_wb_buffer *buf)
{
	int i, j;
	u32 index;

	for (i = 0; i < NR_ZWBS; i++) {
		for (j = 0; j < buf->cnt[i]; j++) {
			index = buf->entry[i][j].index;
			slot_lock(zram, index);
			if (slot_allocated(zram, index)) {
				clear_slot_flag(zram, index, ZRAM_PP_SLOT);
				clear_slot_flag(zram, index, ZRAM_IDLE);
			}
			slot_unlock(zram, index);
		}
	}
}

static void zram_writeback_complete(struct zram_wb_work *zw)
{
	if (zw->wq) {
		atomic_inc(&zw->zram->nr_active_ctx);
		if (!atomic_dec_return(zw->refcount))
			wake_up(zw->wq);
		atomic_dec(&zw->zram->nr_active_ctx);
	}
	free_writeback_buffer(zw->buf);
	bio_put(zw->bio);
	kvfree(zw);
}

static void zram_update_max_stats(struct zram *zram)
{
	unsigned long bd_count, bd_ppr_count, bd_size, bd_ppr_size;

	bd_count = atomic64_read(&zram->stats.bd_count);
	if (bd_count <= atomic64_read(&zram->stats.bd_max_count))
		return;

	bd_ppr_count = atomic64_read(&zram->stats.bd_ppr_count);
	bd_size = atomic64_read(&zram->stats.bd_size);
	bd_ppr_size = atomic64_read(&zram->stats.bd_ppr_size);
	atomic64_set(&zram->stats.bd_max_count, bd_count);
	atomic64_set(&zram->stats.bd_ppr_max_count, bd_ppr_count);
	atomic64_set(&zram->stats.bd_max_size, bd_size);
	atomic64_set(&zram->stats.bd_ppr_max_size, bd_ppr_size);
}

static void zram_writeback_done(struct zram *zram, struct zram_wb_entry *entry,
				unsigned long blk_idx)
{
	u32 index = entry->index;
	int offset = entry->offset;
	int size = entry->size;
	u32 prio;
	bool is_lru = is_lru_idx(zram, blk_idx);

	slot_lock(zram, index);
	if (!slot_allocated(zram, index) ||
			!test_slot_flag(zram, index, ZRAM_IDLE) ||
			!test_slot_flag(zram, index, ZRAM_PP_SLOT)) {
		clear_slot_flag(zram, index, ZRAM_PP_SLOT);
		clear_slot_flag(zram, index, ZRAM_IDLE);
		atomic64_dec(&zram->stats.bd_objcnt);
		if (!is_lru)
			atomic64_dec(&zram->stats.bd_ppr_objcnt);
		zram_release_bdev_chunk(zram, blk_to_chunk_idx(blk_idx));
		slot_unlock(zram, index);
		return;
	}
	prio = get_slot_comp_priority(zram, index);
	slot_free(zram, index);
	clear_slot_flag(zram, index, ZRAM_PP_SLOT);
	set_slot_flag(zram, index, ZRAM_WB);
	set_slot_comp_priority(zram, index, prio);
	atomic64_add(size, &zram->stats.bd_size);
	if (!is_lru)
		atomic64_add(size, &zram->stats.bd_ppr_size);
	set_slot_handle(zram, index, to_handle(blk_idx, offset, size));
	slot_unlock(zram, index);
	atomic64_inc(&zram->stats.pages_stored);
}

static void zram_writeback_done_work(struct work_struct *work)
{
	struct zram_wb_work *zw = container_of(work, struct zram_wb_work, work);
	struct zram_wb_buffer *buf = zw->buf;
	struct zram *zram = zw->zram;
	unsigned long blk_idx = zw->handle;
	unsigned long flags;
	int count = 0;
	int i, j;
	int errno = blk_status_to_errno(zw->bio->bi_status);
	bool is_lru = is_lru_idx(zram, blk_idx);

	if (errno) {
		pr_err("%s write bio returned errno %d\n", __func__, errno);
		clear_slot_flags(zw->zram, zw->buf);
		zram_writeback_complete(zw);
		return;
	}
	for (i = 0; i < NR_ZWBS; i++)
		count += buf->cnt[i];

	spin_lock_irqsave(&zram->refcount_lock, flags);
	if (!zram->refcount_table) {
		spin_unlock_irqrestore(&zram->refcount_lock, flags);
		return;
	}
	zram->refcount_table[blk_to_chunk_idx(blk_idx)] = count;
	spin_unlock_irqrestore(&zram->refcount_lock, flags);
	atomic64_add(count, &zram->stats.bd_objwrites);
	atomic64_add(count, &zram->stats.bd_objcnt);

	for (i = 0; i < NR_ZWBS; blk_idx++, i++)
		for (j = 0; j < buf->cnt[i]; j++)
			zram_writeback_done(zram, &buf->entry[i][j], blk_idx);

	zram_update_max_stats(zram);
	atomic64_add(NR_ZWBS, &zram->stats.bd_writes);
	if (!is_lru) {
		atomic64_add(count, &zram->stats.bd_ppr_objcnt);
		atomic64_add(NR_ZWBS, &zram->stats.bd_ppr_writes);
	}
	if (zram->wb_limit_enable)
		zram->bd_wb_limit -= min_t(u64, NR_ZWBS, zram->bd_wb_limit);
	zram_writeback_complete(zw);
}

static void zram_writeback_end_io(struct bio *bio)
{
	struct page *page = bio->bi_io_vec[0].bv_page;
	struct zram_wb_work *zw = (struct zram_wb_work *)page_private(page);

#ifdef CONFIG_ZRAM_PERF_STAT
	zram_perf_io_end(zw, WRITE);
#endif
	INIT_WORK(&zw->work, zram_writeback_done_work);
	schedule_work(&zw->work);
}

static int zram_writeback_page(struct zram *zram, struct zram_wb_buffer *buf,
				wait_queue_head_t *wq, atomic_t *refcount, bool is_lru)
{
	struct zram_wb_work *zw;
	struct bio *bio;
	unsigned long chunk_idx;
	unsigned long blk_idx;
	int i;

	chunk_idx = zram_reserve_bdev_chunk(zram, is_lru);
	if (!chunk_idx) {
		clear_slot_flags(zram, buf);
		free_writeback_buffer(buf);
		return -ENOMEM;
	}
	blk_idx = chunk_to_blk_idx(chunk_idx);
	/* fallocate 2MB block if not allocated yet */
	fallocate_block(zram, blk_idx);

	bio = bio_alloc(zram->bdev, NR_ZWBS, REQ_OP_WRITE, GFP_KERNEL);
	zw = kvzalloc(sizeof(struct zram_wb_work), GFP_KERNEL);
	zw->zram = zram;
	zw->bio = bio;
	zw->handle = blk_idx;
	zw->buf = buf;
	if (wq) {
		zw->wq = wq;
		zw->refcount = refcount;
		atomic_inc(refcount);
	}
	set_page_private(buf->page[0], (unsigned long)zw);
	bio->bi_end_io = zram_writeback_end_io;
	bio->bi_iter.bi_sector = blk_idx * (PAGE_SIZE >> 9);
	for (i = 0; i < NR_ZWBS; i++)
		__bio_add_page(bio, buf->page[i], PAGE_SIZE, 0);
#ifdef CONFIG_ZRAM_PERF_STAT
	zram_perf_io_start(zw, WRITE);
#endif
	submit_bio(bio);
	return 0;
}

static int zram_writeback_index(struct zram *zram,
		struct zram_wb_buffer **bufptr, u32 index,
		wait_queue_head_t *wq, atomic_t *refcount, bool is_lru)
{
	struct zram_wb_buffer *buf = *bufptr;
	struct zram_wb_entry *entry;
	int size, i, ret = 0;

retry:
	/* allocate new buffer for writeback */
	if (buf == NULL) {
		buf = alloc_writeback_buffer();
		if (buf == NULL) {
			*bufptr = NULL;
			return -ENOMEM;
		}
	}
	i = buf->idx;

	size = zram_writeback_fill_page(zram, buf, index, is_lru);
	if (size > 0) {
		entry = &buf->entry[i][buf->cnt[i]];
		entry->index = index;
		entry->offset = buf->off[i];
		entry->size = size;
		buf->off[i] += (size + sizeof(struct zram_wb_header));
		buf->cnt[i]++;
	}
	/* writeback if page is full/entry is full */
	if (size == -ENOSPC || buf->cnt[i] == ZRAM_WB_THRESHOLD) {
		mark_end_of_page(buf);
		if (++buf->idx == NR_ZWBS) {
			ret = zram_writeback_page(zram, buf, wq, refcount, is_lru);
			buf = NULL;
		}
		if (ret == 0)
			goto retry;
	}
	*bufptr = buf;
	return ret;
}

int zram_writeback_list(struct zram *zram, struct list_head *list)
{
	struct zram_request *req;
	struct zram_wb_buffer *buf = NULL;
	DECLARE_WAIT_QUEUE_HEAD_ONSTACK(wq);
	atomic_t refcount = ATOMIC_INIT(1);
	int ret = 0;
	u32 index;

	while (!list_empty(list)) {
		req = list_last_entry(list, struct zram_request, list);
		while (req->first < req->last) {
			index = req->index[req->first++];
			if (ret || am_app_launch || !zram_wb_available(zram)) {
				ret = -EBUSY;
				slot_lock(zram, index);
				clear_slot_flag(zram, index, ZRAM_IDLE);
				slot_unlock(zram, index);
				continue;
			}
			zram_writeback_index(zram, &buf, index, &wq, &refcount, false);
		}
		list_del_init(&req->list);
		kvfree(req);
	}

	if (!ret && buf && buf->cnt[0] && zram_wb_available(zram)) {
		/* mark end of pages */
		for (; buf->idx < NR_ZWBS; buf->idx++)
			mark_end_of_page(buf);
		zram_writeback_page(zram, buf, &wq, &refcount, false);
	} else if (buf) {
		clear_slot_flags(zram, buf);
		free_writeback_buffer(buf);
	}
	atomic_dec(&refcount);
	/* wait until all writeback requests are completed */
	while (atomic_read(&refcount) > 0)
		wait_event_timeout(wq, !atomic_read(&refcount), HZ);
	/* double-check all active contexts are done */
	while (atomic_read(&zram->nr_active_ctx))
		schedule_timeout_uninterruptible(1);
	return ret;
}

void zram_request_prefetch(struct zram *zram, u32 index)
{
	struct zram_request *req;
	struct list_head *list = &zram->prefetch_list;
	unsigned long handle;
	unsigned long blk_idx;
	unsigned long chunk_idx;
	static unsigned long prev_idx;

	if (!slot_trylock(zram, index))
		return;
	if (!slot_allocated(zram, index) ||
			!test_slot_flag(zram, index, ZRAM_WB)) {
		slot_unlock(zram, index);
		return;
	}
	handle = get_slot_handle(zram, index);
	blk_idx = handle >> IDX_SHIFT;
	chunk_idx = blk_to_chunk_idx(blk_idx);
	if (chunk_idx == prev_idx ||
			test_bit(chunk_idx, zram->read_bitmap)) {
		slot_unlock(zram, index);
		return;
	}
	prev_idx = chunk_idx;
	slot_unlock(zram, index);

	spin_lock(&zram->prefetch_lock);
	req = list_first_entry_or_null(list, struct zram_request, list);
	if (!req || req->last == MAX_REQ_IDX) {
		spin_unlock(&zram->prefetch_lock);
		req = kvzalloc(sizeof(struct zram_request), GFP_NOIO);
		if (!req)
			return;
		INIT_LIST_HEAD(&req->list);
		spin_lock(&zram->prefetch_lock);
		list_add(&req->list, list);
	}
	req->index[req->last++] = index;
	atomic_inc(&zram->nr_prefetch);
	spin_unlock(&zram->prefetch_lock);
	wake_up(&zram->prefetch_wait);
}

void zram_request_writeback(struct zram *zram,
		struct list_head *list, u32 index)
{
	struct zram_request *req;

	if (!zram_wb_available(zram))
		return;
	if (index >= (zram->disksize >> PAGE_SHIFT))
		return;
	if (!slot_trylock(zram, index))
		return;
	if (!slot_allocated(zram, index) ||
			test_slot_flag(zram, index, ZRAM_IDLE) ||
			test_slot_flag(zram, index, ZRAM_WB) ||
			test_slot_flag(zram, index, ZRAM_SAME) ||
			test_slot_flag(zram, index, ZRAM_PP_SLOT)) {
		slot_unlock(zram, index);
		return;
	}
#ifdef CONFIG_ZRAM_LRU_WRITEBACK
	del_from_lru_list(zram, index);
#endif
	set_slot_flag(zram, index, ZRAM_IDLE);
	slot_unlock(zram, index);

	req = list_first_entry_or_null(list, struct zram_request, list);
	if (!req || req->last == MAX_REQ_IDX) {
		req = kvzalloc(sizeof(struct zram_request), GFP_NOIO);
		if (!req)
			return;
		INIT_LIST_HEAD(&req->list);
		list_add(&req->list, list);
	}
	req->index[req->last++] = index;
}

static void zram_count_entry_type(void *data,
		swp_entry_t swpent, int map_count,
		unsigned long *swap_shared, unsigned long *writeback,
		unsigned long *same, unsigned long *huge)
{
	struct zram *zram = (struct zram *)data;
	u32 index = swp_offset(swpent);

	if (index >= (zram->disksize >> PAGE_SHIFT))
		return;

	if (!slot_trylock(zram, index))
		return;
	if (slot_allocated(zram, index)) {
		if (test_slot_flag(zram, index, ZRAM_WB))
			(*writeback)++;
		else if (test_slot_flag(zram, index, ZRAM_SAME))
			(*same)++;
		else if (test_slot_flag(zram, index, ZRAM_HUGE))
			(*huge)++;
	}
	slot_unlock(zram, index);
	if (map_count > 1)
		(*swap_shared)++;
}

static void zram_show_entry_type(void *data, struct seq_file *m,
		unsigned long swap_shared, unsigned long writeback,
		unsigned long same, unsigned long huge)
{
	seq_printf(m, "SwapShared:     %8lu kB\n", K(swap_shared));
	seq_printf(m, "Writeback:      %8lu kB\n", K(writeback));
	seq_printf(m, "Same:           %8lu kB\n", K(same));
	seq_printf(m, "Huge:           %8lu kB\n", K(huge));
}

static long get_zram_total_kbytes(struct zram *zram)
{
	unsigned long kbytes;

	if (!zram || !down_read_trylock(&zram->init_lock))
		return 0;

	if (!init_done(zram) || !zram->mem_pool)
		kbytes = 0;
	else
		kbytes = K(zs_get_total_pages(zram->mem_pool));
	up_read(&zram->init_lock);

	return kbytes;
}

static void zram_show_mem(void *data, unsigned int filter, nodemask_t *nodemask)
{
	struct zram *zram = data;
	long total_kbytes = get_zram_total_kbytes(zram);

	if (total_kbytes == 0)
		return;

	pr_info("%s: %ld kB\n", zram->disk->disk_name, total_kbytes);
}

static void zram_meminfo(void *data, struct seq_file *m)
{
	struct zram *zram = data;
	long total_kbytes = get_zram_total_kbytes(zram);

	if (total_kbytes == 0)
		return;

	show_val_meminfo(m, zram->disk->disk_name, total_kbytes);
}

DEFINE_RATELIMIT_STATE(force_upload_rs, HZ, 10);

void zram_error_count_store(struct zram *zram, int type)
{
	atomic64_inc(&zram->stats.error_count[type]);
	pr_info("zram error count: %llu %llu\n",
			(u64)atomic64_read(&zram->stats.error_count[0]),
			(u64)atomic64_read(&zram->stats.error_count[1]));
	BUG_ON(force_upload_mode() || !__ratelimit(&force_upload_rs));
}

#define MAX_ERROR_COUNT 100ULL

static ssize_t error_count_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct zram *zram = dev_to_zram(dev);
	u64 error_count[NR_ERR_TYPES];

	down_read(&zram->init_lock);
	error_count[0] = (u64)atomic64_read(&zram->stats.error_count[0]);
	error_count[1] = (u64)atomic64_read(&zram->stats.error_count[1]);
	up_read(&zram->init_lock);

	return scnprintf(buf, PAGE_SIZE, "%llu %llu\n",
			min_t(u64, MAX_ERROR_COUNT, error_count[0]),
			min_t(u64, MAX_ERROR_COUNT, error_count[1]));
}

DEVICE_ATTR_RO(error_count);

#define FOUR_K(x) ((x) * (1 << (PAGE_SHIFT - 12)))
static ssize_t bd_stat_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct zram *zram = dev_to_zram(dev);
	ssize_t ret;

	down_read(&zram->init_lock);
	ret = scnprintf(buf, PAGE_SIZE,
			"%8d %8llu %8llu %8llu %8llu %8llu %8llu %8llu %8llu "
			"%8llu %8llu %8llu %8llu %8llu %8llu %8llu %8llu\n",
			0,
			FOUR_K((u64)atomic64_read(&zram->stats.bd_count)),
			FOUR_K((u64)atomic64_read(&zram->stats.bd_reads)),
			FOUR_K((u64)atomic64_read(&zram->stats.bd_writes)),
			FOUR_K((u64)atomic64_read(&zram->stats.bd_objcnt)),
			(u64)(atomic64_read(&zram->stats.bd_size) >> PAGE_SHIFT),
			FOUR_K((u64)atomic64_read(&zram->stats.bd_max_count)),
			(u64)(atomic64_read(&zram->stats.bd_max_size) >> PAGE_SHIFT),
			FOUR_K((u64)atomic64_read(&zram->stats.bd_ppr_count)),
			FOUR_K((u64)atomic64_read(&zram->stats.bd_ppr_reads)),
			FOUR_K((u64)atomic64_read(&zram->stats.bd_ppr_writes)),
			FOUR_K((u64)atomic64_read(&zram->stats.bd_ppr_objcnt)),
			(u64)(atomic64_read(&zram->stats.bd_ppr_size) >> PAGE_SHIFT),
			FOUR_K((u64)atomic64_read(&zram->stats.bd_ppr_max_count)),
			(u64)(atomic64_read(&zram->stats.bd_ppr_max_size) >> PAGE_SHIFT),
			FOUR_K((u64)atomic64_read(&zram->stats.bd_objreads)),
			FOUR_K((u64)atomic64_read(&zram->stats.bd_objwrites)));
	up_read(&zram->init_lock);

	return ret;
}

static ssize_t bd_stat_store(struct device *dev,
		struct device_attribute *attr,
		const char *buf, size_t len)
{
	struct zram *zram = dev_to_zram(dev);

	atomic64_set(&zram->stats.bd_max_count, 0);
	atomic64_set(&zram->stats.bd_max_size, 0);

	return len;
}

DEVICE_ATTR_RW(bd_stat);

#ifdef CONFIG_ZRAM_LRU_WRITEBACK
#define LRU_LIMIT_RATIO 3
#define ZRAM_WBD_INTERVAL ((10)*(HZ))
#define ZRAM_LRU_WRITEBACK_LIMIT 5120
static struct zram *g_zram;

static int zram_balance_ratio = 25;	/* nand writeback ratio */
module_param(zram_balance_ratio, int, 0644);

DEFINE_STATIC_KEY_FALSE(lru_writeback_enabled_key);
#define lru_writeback_enabled static_branch_unlikely(&lru_writeback_enabled_key)

bool is_lru_idx(struct zram *zram, unsigned long blk_idx)
{
	if (!lru_writeback_enabled)
		return false;
	return blk_idx < zram->nr_lru_pages;
}

void add_to_lru_list(struct zram *zram, u32 index)
{
	if (!lru_writeback_enabled)
		return;
	spin_lock(&zram->lru_lock);
	list_add_tail(&zram->lru[index], &zram->lru_list);
	spin_unlock(&zram->lru_lock);
	set_slot_flag(zram, index, ZRAM_LRU);
	atomic64_inc(&zram->stats.lru_pages);
}

void del_from_lru_list(struct zram *zram, u32 index)
{
	if (!lru_writeback_enabled)
		return;
	if (!test_slot_flag(zram, index, ZRAM_LRU))
		return;
	clear_slot_flag(zram, index, ZRAM_LRU);
	atomic64_dec(&zram->stats.lru_pages);
	spin_lock(&zram->lru_lock);
	if (!list_empty(&zram->lru[index]))
		list_del_init(&zram->lru[index]);
	spin_unlock(&zram->lru_lock);
}

void move_to_lru_list_tail(struct zram *zram, u32 index)
{
	if (!lru_writeback_enabled)
		return;
	spin_lock(&zram->lru_lock);
	if (!list_empty(&zram->lru[index]))
		list_move_tail(&zram->lru[index], &zram->lru_list);
	spin_unlock(&zram->lru_lock);
}

static void putback_to_lru_list(struct zram *zram, u32 index)
{
	if (!lru_writeback_enabled)
		return;
	spin_lock(&zram->lru_lock);
	list_add(&zram->lru[index], &zram->lru_list);
	spin_unlock(&zram->lru_lock);
}

static u32 entry_to_index(struct zram *zram, struct list_head *list)
{
	if ((unsigned long)list < (unsigned long)zram->lru)
		return zram->disksize >> PAGE_SHIFT;
	return (u32)(((unsigned long)list - (unsigned long)zram->lru) /
			sizeof(struct list_head));
}

static bool zram_should_writeback(struct zram *zram,
				unsigned long pages, bool trigger)
{
	unsigned long stored = atomic64_read(&zram->stats.lru_pages);
	unsigned long writtenback = atomic64_read(&zram->stats.bd_objcnt) -
				    atomic64_read(&zram->stats.bd_ppr_objcnt);
	unsigned long min_stored_byte;
	int writtenback_ratio = stored ? (writtenback * 100) / stored : 0;
	int min_writtenback_ratio = zram_balance_ratio;
	int margin = max_t(int, 1, zram_balance_ratio / 10);
	int max_pages = ZRAM_LRU_WRITEBACK_LIMIT;
	static unsigned long time_stamp;
	bool ret = true;

	if (!zram_wb_available(zram))
		return false;

	/* avoid app launch time */
	if (am_app_launch)
		return false;

	/* stop thread when writtenback enough */
	if (pages > max_pages)
		return false;

	/* do not trigger again before time interval */
	if (trigger && time_is_after_jiffies(time_stamp))
		return false;

	if (trigger)
		min_writtenback_ratio -= margin;
	else
		min_writtenback_ratio += margin;
	if (min_writtenback_ratio < writtenback_ratio)
		ret = false;

	if (zram->disksize / 4 > SZ_1G)
		min_stored_byte = SZ_1G;
	else
		min_stored_byte = zram->disksize / 4;

	if ((stored << PAGE_SHIFT) < min_stored_byte)
		ret = false;

	if (trigger && ret == true)
		time_stamp = jiffies + ZRAM_WBD_INTERVAL;

	return ret;
}

void try_wakeup_zram_wbd(struct zram *zram)
{
	unsigned long bd_count;

	if (lru_writeback_enabled && zram->backing_dev &&
			!zram->wbd_running &&
			zram_should_writeback(zram, 0, true)) {
		bd_count = atomic64_read(&zram->stats.bd_count);
		/* wakeup zram_wbd with enough free blocks */
		if (zram->nr_pages - bd_count < NR_ZWBS)
			return;

		zram->wbd_running = true;
		wake_up(&zram->wbd_wait);
	}
}

static int zram_app_launch_notifier(struct notifier_block *nb, 
		unsigned long action, void *data)
{
	if (!action && g_zram)
		try_wakeup_zram_wbd(g_zram);
	return 0;
}

static struct notifier_block zram_app_launch_nb = {
	.notifier_call = zram_app_launch_notifier,
};

static bool zram_try_mark_page(struct zram *zram, u32 index)
{
	if (!slot_trylock(zram, index))
		return false;
	if (!slot_allocated(zram, index) ||
			!test_slot_flag(zram, index, ZRAM_LRU) ||
			test_slot_flag(zram, index, ZRAM_IDLE) ||
			test_slot_flag(zram, index, ZRAM_WB) ||
			test_slot_flag(zram, index, ZRAM_SAME) ||
			test_slot_flag(zram, index, ZRAM_PP_SLOT)) {
		slot_unlock(zram, index);
		return false;
	}
	spin_lock(&zram->lru_lock);
	if (!list_empty(&zram->lru[index])) {
		spin_unlock(&zram->lru_lock);
		slot_unlock(zram, index);
		return false;
	}
	spin_unlock(&zram->lru_lock);
	set_slot_flag(zram, index, ZRAM_IDLE);
	slot_unlock(zram, index);
	return true;
}

static int zram_wbd(void *data)
{
	struct zram *zram = data;
	struct zram_wb_buffer *buf = NULL;
	struct list_head *entry;
	u32 index;

	set_freezable();

	while (!kthread_should_stop()) {
		unsigned long nr_pages = 0;

		wait_event_freezable(zram->wbd_wait,
				zram->wbd_running || kthread_should_stop());
		while (zram_should_writeback(zram, nr_pages++, false)) {
			if (try_to_freeze() || kthread_should_stop())
				break;
			spin_lock(&zram->lru_lock);
			if (list_empty(&zram->lru_list)) {
				spin_unlock(&zram->lru_lock);
				break;
			}
			entry = zram->lru_list.next;
			list_del_init(entry);
			spin_unlock(&zram->lru_lock);
			index = entry_to_index(zram, entry);
			if (zram_try_mark_page(zram, index)) {
				if (zram_writeback_index(zram, &buf,
						index, NULL, NULL, true)) {
					putback_to_lru_list(zram, index);
					schedule_timeout(HZ/10);
				}
			} 
		}
		zram->wbd_running = false;
	}
	if (buf)
		free_writeback_buffer(buf);

	return 0;
}

int init_lru_writeback(struct zram *zram, u64 disksize)
{
	struct sched_param param = { .sched_priority = 0 };
	size_t num_pages, index, size;

	if (!zram->backing_dev)
		return 0;
	if (totalram_pages() > GB_TO_PAGES(4))
		return 0;
	num_pages = disksize >> PAGE_SHIFT;
	size = array_size(num_pages, sizeof(struct list_head));
	zram->lru = kvzalloc(size, GFP_KERNEL);
	if (!zram->lru)
		return -ENOMEM;
	for (index = 0; index < num_pages; index++)
		INIT_LIST_HEAD(&zram->lru[index]);
	init_waitqueue_head(&zram->wbd_wait);
	INIT_LIST_HEAD(&zram->lru_list);
	spin_lock_init(&zram->lru_lock);
	zram->wbd = kthread_run(zram_wbd, zram, "%s_wbd", zram->disk->disk_name);
	if (IS_ERR(zram->wbd))
		return PTR_ERR(zram->wbd);

	sched_setscheduler(zram->wbd, SCHED_IDLE, &param);
	zram->nr_lru_pages = (zram->nr_pages * LRU_LIMIT_RATIO / 10) & ZWBS_ALIGN_MASK;

	g_zram = zram;
	atomic_notifier_chain_register(&am_app_launch_notifier,
			&zram_app_launch_nb);
	static_branch_enable(&lru_writeback_enabled_key);
	return 0;
}

void deinit_lru_writeback(struct zram *zram)
{
	static_branch_disable(&lru_writeback_enabled_key);
	if (!IS_ERR_OR_NULL(zram->wbd)) {
		kthread_stop(zram->wbd);
		zram->wbd = NULL;
	}
	if (zram->lru) {
		kvfree(zram->lru);
		zram->lru = NULL;
	}
}
#endif

void deinit_zram_ext(struct zram *zram)
{
	unsigned long flags;
	u16 *refcount_table = zram->refcount_table;

	if (!IS_ERR_OR_NULL(zram->prefetchd)) {
		kthread_stop(zram->prefetchd);
		zram->prefetchd = NULL;
	}
	if (zram->read_state) {
		kvfree(zram->read_state);
		zram->read_state = NULL;
	}
	if (zram->read_bitmap) {
		kvfree(zram->read_bitmap);
		zram->read_bitmap = NULL;
	}
	if (zram->chunk_bitmap) {
		kvfree(zram->chunk_bitmap);
		zram->chunk_bitmap = NULL;
	}
	if (zram->falloc_bitmap) {
		kvfree(zram->falloc_bitmap);
		zram->falloc_bitmap = NULL;
	}
	spin_lock_irqsave(&zram->refcount_lock, flags);
	zram->refcount_table = NULL;
	spin_unlock_irqrestore(&zram->refcount_lock, flags);

	kvfree(refcount_table);
	exit_zram_madvise();
}

int init_zram_ext(struct zram *zram, unsigned long nr_pages, unsigned int size)
{
	/* backing dev should be large enough */
	if (size < max_t(int, NR_FALLOC_PAGES, NR_ZWBS))
		return -EINVAL;

	zram->falloc_bitmap = kvzalloc(size / NR_FALLOC_PAGES, GFP_KERNEL);
	if (!zram->falloc_bitmap)
		goto out;
	zram->chunk_bitmap = kvzalloc(size / NR_ZWBS, GFP_KERNEL);
	if (!zram->chunk_bitmap)
		goto out;
	zram->read_bitmap = kvzalloc(size / NR_ZWBS, GFP_KERNEL);
	if (!zram->read_bitmap)
		goto out;
	size = nr_pages * sizeof(struct zram_read_state) / NR_ZWBS;
	zram->read_state = kvzalloc(size, GFP_KERNEL);
	if (!zram->read_state)
		goto out;
	size = nr_pages * sizeof(*zram->refcount_table) / NR_ZWBS;
	zram->refcount_table = kvzalloc(size, GFP_KERNEL);
	if (!zram->refcount_table)
		goto out;
	mutex_init(&zram->falloc_lock);
	spin_lock_init(&zram->prefetch_lock);
	spin_lock_init(&zram->read_state_lock);
	spin_lock_init(&zram->refcount_lock);
	INIT_LIST_HEAD(&zram->prefetch_list);
	init_waitqueue_head(&zram->prefetch_wait);
	zram->prefetchd = kthread_run(zram_prefetchd, zram,
			"%s_prefetchd", zram->disk->disk_name);
	if (IS_ERR(zram->prefetchd))
		goto out;
	zram->wb_limit_enable = true;
	init_zram_madvise(zram);
	return 0;
out:
	deinit_zram_ext(zram);
	return -ENOMEM;
}

void zram_register_vendor_hooks(struct zram *zram)
{
	register_trace_android_vh_smaps_pte_entry(zram_count_entry_type, zram);
	register_trace_android_vh_show_smap(zram_show_entry_type, zram);
	register_trace_android_vh_show_mem(zram_show_mem, zram);
	register_trace_android_vh_meminfo_proc_show(zram_meminfo, zram);
}

void zram_unregister_vendor_hooks(struct zram *zram)
{
	unregister_trace_android_vh_smaps_pte_entry(zram_count_entry_type, zram);
	unregister_trace_android_vh_show_smap(zram_show_entry_type, zram);
	unregister_trace_android_vh_show_mem(zram_show_mem, zram);
	unregister_trace_android_vh_meminfo_proc_show(zram_meminfo, zram);
}
#endif
