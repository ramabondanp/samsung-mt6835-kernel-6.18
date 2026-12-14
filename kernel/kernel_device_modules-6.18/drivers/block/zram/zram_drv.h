/*
 * Compressed RAM block device
 *
 * Copyright (C) 2008, 2009, 2010  Nitin Gupta
 *               2012, 2013 Minchan Kim
 *
 * This code is released using a dual license strategy: BSD/GPL
 * You can choose the licence that better fits your requirements.
 *
 * Released under the terms of 3-clause BSD License
 * Released under the terms of GNU General Public License Version 2.0
 *
 */

#ifndef _ZRAM_DRV_H_
#define _ZRAM_DRV_H_

#include <linux/rwsem.h>
#include <linux/zsmalloc.h>

#if IS_ENABLED(CONFIG_ZRAM_ANDROID_IOCTL)
#include <linux/xarray.h>
#endif

#include "zcomp.h"
#include "zram_ext.h"

#define SECTORS_PER_PAGE_SHIFT	(PAGE_SHIFT - SECTOR_SHIFT)
#define SECTORS_PER_PAGE	(1 << SECTORS_PER_PAGE_SHIFT)
#define ZRAM_LOGICAL_BLOCK_SHIFT 12
#define ZRAM_LOGICAL_BLOCK_SIZE	(1 << ZRAM_LOGICAL_BLOCK_SHIFT)
#define ZRAM_SECTOR_PER_LOGICAL_BLOCK	\
	(1 << (ZRAM_LOGICAL_BLOCK_SHIFT - SECTOR_SHIFT))

/*
 * ZRAM is mainly used for memory efficiency so we want to keep memory
 * footprint small and thus squeeze size and zram pageflags into a flags
 * member. The lower ZRAM_FLAG_SHIFT bits is for object size (excluding
 * header), which cannot be larger than PAGE_SIZE (requiring PAGE_SHIFT
 * bits), the higher bits are for zram_pageflags.
 *
 * We use BUILD_BUG_ON() to make sure that zram pageflags don't overflow.
 */
#define ZRAM_FLAG_SHIFT (PAGE_SHIFT + 1)

/* Only 2 bits are allowed for comp priority index */
#define ZRAM_COMP_PRIORITY_MASK	0x3

/* Flags for zram pages (table[page_no].flags) */
enum zram_pageflags {
	ZRAM_SAME = ZRAM_FLAG_SHIFT,	/* Page consists the same element */
	ZRAM_ENTRY_LOCK, /* entry access lock bit */
	ZRAM_WB,	/* page is stored on backing_device */
	ZRAM_PP_SLOT,	/* Selected for post-processing */
	ZRAM_HUGE,	/* Incompressible page */
	ZRAM_IDLE,	/* not accessed page since last idle marking */
	ZRAM_INCOMPRESSIBLE, /* none of the algorithms could compress it */
	ZRAM_LRU,

	ZRAM_COMP_PRIORITY_BIT1, /* First bit of comp priority index */
	ZRAM_COMP_PRIORITY_BIT2, /* Second bit of comp priority index */

	__NR_ZRAM_PAGEFLAGS,
};

/*
 * Allocated for each disk page.  We use bit-lock (ZRAM_ENTRY_LOCK bit
 * of flags) to save memory.  There can be plenty of entries and standard
 * locking primitives (e.g. mutex) will significantly increase sizeof()
 * of each entry and hence of the meta table.
 */
struct zram_table_entry {
	unsigned long handle;
	union {
		unsigned long __lock;
		struct attr {
			u32 flags;
#ifdef CONFIG_ZRAM_TRACK_ENTRY_ACTIME
			u32 ac_time;
#endif
		} attr;
	};
	struct lockdep_map dep_map;
};

#ifdef CONFIG_ZRAM_EXT
enum zram_error_types {
	ERR_TYPE1,
	ERR_TYPE2,

	NR_ERR_TYPES,
};
#endif

#ifdef CONFIG_ZRAM_PERF_STAT
#define NR_IO_TYPES 2

struct zram_perf_stat {
	ktime_t start;
	atomic64_t nr_io;
	atomic64_t nr_pages;
	atomic64_t time;
	atomic64_t cnt;
};
#endif

struct zram_stats {
	atomic64_t compr_data_size;	/* compressed size of pages stored */
	atomic64_t failed_reads;	/* can happen when memory is too low */
	atomic64_t failed_writes;	/* can happen when memory is too low */
	atomic64_t notify_free;	/* no. of swap slot free notifications */
	atomic64_t same_pages;		/* no. of same element filled pages */
	atomic64_t huge_pages;		/* no. of huge pages */
	atomic64_t huge_pages_since;	/* no. of huge pages since zram set up */
	atomic64_t pages_stored;	/* no. of pages currently stored */
	atomic_long_t max_used_pages;	/* no. of maximum pages stored */
	atomic64_t miss_free;		/* no. of missed free */
#ifdef	CONFIG_ZRAM_WRITEBACK
	atomic64_t bd_count;		/* no. of pages in backing device */
	atomic64_t bd_reads;		/* no. of reads from backing device */
	atomic64_t bd_writes;		/* no. of writes from backing device */
#endif
#ifdef CONFIG_ZRAM_EXT
	atomic64_t bd_objcnt;
	atomic64_t bd_size;
	atomic64_t bd_max_count;
	atomic64_t bd_max_size;
	atomic64_t bd_ppr_count;
	atomic64_t bd_ppr_reads;
	atomic64_t bd_ppr_writes;
	atomic64_t bd_ppr_objcnt;
	atomic64_t bd_ppr_size;
	atomic64_t bd_ppr_max_count;
	atomic64_t bd_ppr_max_size;
	atomic64_t bd_objreads;
	atomic64_t bd_objwrites;
	atomic64_t error_count[NR_ERR_TYPES];
#ifdef CONFIG_ZRAM_LRU_WRITEBACK
	atomic64_t lru_pages;
#endif
#endif
#ifdef CONFIG_ZRAM_PERF_STAT
	struct zram_perf_stat perf_stat[NR_IO_TYPES];
#endif
};

#ifdef CONFIG_ZRAM_MULTI_COMP
#define ZRAM_PRIMARY_COMP	0U
#define ZRAM_SECONDARY_COMP	1U
#define ZRAM_MAX_COMPS	4U
#else
#define ZRAM_PRIMARY_COMP	0U
#define ZRAM_SECONDARY_COMP	0U
#define ZRAM_MAX_COMPS	1U
#endif

struct zram {
	struct zram_table_entry *table;
	struct zs_pool *mem_pool;
	struct zcomp *comps[ZRAM_MAX_COMPS];
	struct zcomp_params params[ZRAM_MAX_COMPS];
	struct gendisk *disk;
	/* Prevent concurrent execution of device init */
	struct rw_semaphore init_lock;
	/*
	 * the number of pages zram can consume for storing compressed data
	 */
	unsigned long limit_pages;

	struct zram_stats stats;
	/*
	 * This is the limit on amount of *uncompressed* worth of data
	 * we can store in a disk.
	 */
	u64 disksize;	/* bytes */
	const char *comp_algs[ZRAM_MAX_COMPS];
	s8 num_active_comps;
	/*
	 * zram is claimed so open request will be failed
	 */
	bool claim; /* Protected by disk->open_mutex */
#ifdef CONFIG_ZRAM_WRITEBACK
	struct file *backing_dev;
	bool wb_limit_enable;
	bool compressed_wb;
	u32 wb_batch_size;
	u64 bd_wb_limit;
	struct block_device *bdev;
	unsigned long *bitmap;
	unsigned long nr_pages;
#endif
#if IS_ENABLED(CONFIG_ZRAM_ANDROID_IOCTL)
	struct xarray prefetch_cache;
#endif
#ifdef CONFIG_ZRAM_MEMORY_TRACKING
	struct dentry *debugfs_dir;
#endif
	atomic_t pp_in_progress;
#ifdef CONFIG_ZRAM_EXT
	struct task_struct *prefetchd;
	struct list_head prefetch_list;
	struct mutex falloc_lock;
	struct zram_read_state *read_state;
	spinlock_t prefetch_lock;
	spinlock_t read_state_lock;
	spinlock_t refcount_lock;
	wait_queue_head_t prefetch_wait;
	unsigned long *chunk_bitmap;
	unsigned long *falloc_bitmap;
	unsigned long *read_bitmap;
	u16 *refcount_table;
	atomic_t nr_prefetch;
	atomic_t nr_active_ctx;
	atomic_t workers_inflight;
#ifdef CONFIG_ZRAM_LRU_WRITEBACK
	struct task_struct *wbd;
	struct list_head lru_list;
	struct list_head *lru;
	spinlock_t lru_lock;
	wait_queue_head_t wbd_wait;
	unsigned long nr_lru_pages;
	bool wbd_running;
#endif
#endif
#ifdef CONFIG_ZRAM_PERF_STAT
	bool perf_stat_enabled;
#endif
};

bool init_done(struct zram *zram);

#if defined CONFIG_ZRAM_WRITEBACK || defined CONFIG_ZRAM_MULTI_COMP

/*
 * A post-processing bucket is, essentially, a size class, this defines
 * the range (in bytes) of pp-slots sizes in particular bucket.
 */
#define PP_BUCKET_SIZE_RANGE	64
#define NUM_PP_BUCKETS		((PAGE_SIZE / PP_BUCKET_SIZE_RANGE) + 1)

struct zram_pp_ctl {
	struct list_head	pp_buckets[NUM_PP_BUCKETS];
};

struct zram_pp_ctl *init_pp_ctl(void);
void release_pp_ctl(struct zram *zram, struct zram_pp_ctl *ctl);
#endif

#ifdef CONFIG_ZRAM_WRITEBACK
struct zram_wb_ctl {
	/* idle list is accessed only by the writeback task, no concurency */
	struct list_head idle_reqs;
	/* done list is accessed concurrently, protect by done_lock */
	struct list_head done_reqs;
	wait_queue_head_t done_wait;
	spinlock_t done_lock;
	atomic_t num_inflight;
	u64 processed_bytes;
};

struct zram_wb_ctl *init_wb_ctl(struct zram *zram);
void release_wb_ctl(struct zram_wb_ctl *wb_ctl);
int scan_slots_for_writeback(struct zram *zram, u32 mode,
			     unsigned long lo, unsigned long hi,
			     struct zram_pp_ctl *ctl);
int zram_writeback_slots(struct zram *zram,
			 struct zram_pp_ctl *ctl,
			 struct zram_wb_ctl *wb_ctl);
int scan_slot_for_prefetch(struct zram *zram, unsigned long index,
			   struct zram_pp_ctl *ctl);
int zram_prefetch_slots(struct zram *zram, struct zram_pp_ctl *ctl);
#endif

#if IS_ENABLED(CONFIG_ZRAM_ANDROID_IOCTL)
void zram_prefetch_cache_init(struct zram *zram);
void zram_prefetch_cache_destroy(struct zram *zram);
bool zram_prefetch_cache_exist(struct zram *zram, u32 index);
int zram_prefetch_cache_store(struct zram *zram, u32 index,
			      unsigned long blk_idx);
int zram_prefetch_cache_reuse(struct zram *zram, u32 index);
int zram_prefetch_cache_drop(struct zram *zram, u32 index);
#else
static inline void zram_prefetch_cache_init(struct zram *zram) {};
static inline void zram_prefetch_cache_destroy(struct zram *zram) {};
static inline bool zram_prefetch_cache_exist(struct zram *zram, u32 index)
{
	return false;
}

static inline int zram_prefetch_cache_store(struct zram *zram, u32 index,
					    unsigned long blk_idx)
{
	return 0; /* unsupported */
}

static inline int zram_prefetch_cache_reuse(struct zram *zram, u32 index)
{
	return -EOPNOTSUPP;
}

static inline int zram_prefetch_cache_drop(struct zram *zram, u32 index)
{
	return -EOPNOTSUPP;
}
#endif

#ifdef CONFIG_ZRAM_EXT
void slot_free(struct zram *zram, u32 index);
#define slot_dep_map(zram, index) (&(zram)->table[(index)].dep_map)
int zram_read_page(struct zram *zram, struct page *page, u32 index,
		   struct bio *parent);
int read_from_zspool(struct zram *zram, struct page *page, u32 index);

/*
 * entry locking rules:
 *
 * 1) Lock is exclusive
 *
 * 2) lock() function can sleep waiting for the lock
 *
 * 3) Lock owner can sleep
 *
 * 4) Use TRY lock variant when in atomic context
 *    - must check return value and handle locking failers
 */
static inline __must_check bool slot_trylock(struct zram *zram, u32 index)
{
	unsigned long *lock = &zram->table[index].__lock;

	if (!test_and_set_bit_lock(ZRAM_ENTRY_LOCK, lock)) {
		mutex_acquire(slot_dep_map(zram, index), 0, 1, _RET_IP_);
		lock_acquired(slot_dep_map(zram, index), _RET_IP_);
		return true;
	}

	return false;
}

static inline void slot_lock(struct zram *zram, u32 index)
{
	unsigned long *lock = &zram->table[index].__lock;

	mutex_acquire(slot_dep_map(zram, index), 0, 0, _RET_IP_);
	wait_on_bit_lock(lock, ZRAM_ENTRY_LOCK, TASK_UNINTERRUPTIBLE);
	lock_acquired(slot_dep_map(zram, index), _RET_IP_);
}

static inline void slot_unlock(struct zram *zram, u32 index)
{
	unsigned long *lock = &zram->table[index].__lock;

	mutex_release(slot_dep_map(zram, index), _RET_IP_);
	clear_and_wake_up_bit(ZRAM_ENTRY_LOCK, lock);
}

static inline struct zram *dev_to_zram(struct device *dev)
{
	return (struct zram *)dev_to_disk(dev)->private_data;
}

static inline unsigned long get_slot_handle(struct zram *zram, u32 index)
{
	return zram->table[index].handle;
}

static inline void set_slot_handle(struct zram *zram, u32 index, unsigned long handle)
{
	zram->table[index].handle = handle;
}

static inline bool test_slot_flag(struct zram *zram, u32 index,
			   enum zram_pageflags flag)
{
	return zram->table[index].attr.flags & BIT(flag);
}

static inline void set_slot_flag(struct zram *zram, u32 index,
			  enum zram_pageflags flag)
{
	zram->table[index].attr.flags |= BIT(flag);
}

static inline void clear_slot_flag(struct zram *zram, u32 index,
			    enum zram_pageflags flag)
{
	zram->table[index].attr.flags &= ~BIT(flag);
}

static inline size_t get_slot_size(struct zram *zram, u32 index)
{
	return zram->table[index].attr.flags & (BIT(ZRAM_FLAG_SHIFT) - 1);
}

static inline void set_slot_size(struct zram *zram, u32 index, size_t size)
{
	unsigned long flags = zram->table[index].attr.flags >> ZRAM_FLAG_SHIFT;

	zram->table[index].attr.flags = (flags << ZRAM_FLAG_SHIFT) | size;
}

static inline bool slot_allocated(struct zram *zram, u32 index)
{
	return get_slot_size(zram, index) ||
		test_slot_flag(zram, index, ZRAM_SAME) ||
		test_slot_flag(zram, index, ZRAM_WB);
}

static inline void set_slot_comp_priority(struct zram *zram, u32 index,
					  u32 prio)
{
	prio &= ZRAM_COMP_PRIORITY_MASK;
	/*
	 * Clear previous priority value first, in case if we recompress
	 * further an already recompressed page
	 */
	zram->table[index].attr.flags &= ~(ZRAM_COMP_PRIORITY_MASK <<
					   ZRAM_COMP_PRIORITY_BIT1);
	zram->table[index].attr.flags |= (prio << ZRAM_COMP_PRIORITY_BIT1);
}

static inline u32 get_slot_comp_priority(struct zram *zram, u32 index)
{
	u32 prio = zram->table[index].attr.flags >> ZRAM_COMP_PRIORITY_BIT1;

	return prio & ZRAM_COMP_PRIORITY_MASK;
}

static inline void update_used_max(struct zram *zram, const unsigned long pages)
{
	unsigned long cur_max = atomic_long_read(&zram->stats.max_used_pages);

	do {
		if (cur_max >= pages)
			return;
	} while (!atomic_long_try_cmpxchg(&zram->stats.max_used_pages,
					  &cur_max, pages));
}
#endif
#endif
