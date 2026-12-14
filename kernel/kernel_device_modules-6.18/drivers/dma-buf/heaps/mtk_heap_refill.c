// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2023 MediaTek Inc.
 *
 * It can record information such as dmabuf alloc time and pool size,
 * and then output it through cat /proc/dma_heap/monitor.
 *
 */

#include <asm/page.h>
#include <linux/dma-mapping.h>
#include <linux/err.h>
#include <linux/highmem.h>
#include <linux/mm.h>
#include <linux/scatterlist.h>
#include <linux/seq_file.h>
#include <linux/slab.h>
#include <linux/vmalloc.h>
#include <linux/mutex.h>
#include <linux/kthread.h>
#include <uapi/linux/sched/types.h>
#include <linux/dma-buf.h>
#include <linux/dma-heap.h>
#include <uapi/linux/dma-heap.h>

#include "mtk_heap.h"
#include "mtk_heap_priv.h"
#include "mtk_page_pool.h"

static int pool_refill_check_memory_pages = (SZ_1M / PAGE_SIZE);

#define  POOL_REMOVE_HIGH_PAGES	(totalram_pages() / 5)
#define  POOL_REMOVE_LOW_PAGES	(totalram_pages() / 6)

static int pool_recycle_high_water = -1; //600;
static int pool_recycle_low_water = -1; //300;

static unsigned int pool_refill_high_water[NUM_ORDERS] = {100, 100, 0};
static unsigned int pool_refill_low_water[NUM_ORDERS] = {40, 40, 0};
static unsigned int uncached_pool_refill_high_water = 100;
static unsigned int uncached_pool_refill_low_water = 40;

static unsigned long total_high_wmark_pages;
static struct device *refill_flush_dev;

#define REFILL_HIGN_TIMEOUT_NS			(15000000)
#define REFILL_HIGN_RECOVER_INTERVAL_NS 	(100000000)
#define REFILL_UNCACHED_TIMEOUT_NS		(100000000)
#define REFILL_UNCACHED_RECOVER_INTERVAL_NS	(100000000)
static int __maybe_unused mtk_refill_order(unsigned int order, int value)
{
	if (order >= NUM_ORDERS)
		return -1;

	if (value >= 0) {
		pool_refill_high_water[order] = value;
		pool_refill_low_water[order] = value * 4/10;
	}

	return pool_refill_high_water[order];
}

static int mtk_pool_total_pages(struct mtk_dmabuf_page_pool **pools)
{
	int num_pages = 0, i;

	for (i = 0; i < NUM_ORDERS; i++)
		num_pages += mtk_dmabuf_page_pool_total(pools[i], true);

	num_pages += mtk_dmabuf_uncached_pool_total(pools);

	return num_pages;
}

static bool mtk_pools_above_recycle_high(struct mtk_dmabuf_page_pool **pools)
{
	if (pool_recycle_high_water < 0)
		pool_recycle_high_water = POOL_REMOVE_HIGH_PAGES;

	return pool_recycle_high_water && mtk_pool_total_pages(pools) >= pool_recycle_high_water;
}

static bool mtk_pool_above_recycle_high(struct mtk_dmabuf_page_pool *pool)
{
	return mtk_pools_above_recycle_high(pool->pool_list);
}

static bool mtk_pools_above_recycle_low(struct mtk_dmabuf_page_pool **pools)
{
	if (pool_recycle_low_water < 0)
		pool_recycle_low_water = POOL_REMOVE_LOW_PAGES;

	return mtk_pool_total_pages(pools) >= pool_recycle_low_water;
}

static int mtk_pool_get_total_high_water(void)
{
	int i, total = 0;

	for (i = 0; i < NUM_ORDERS; i++)
		total += pool_refill_high_water[i];
	return total;
}

static bool mtk_pool_above_refill_high(struct mtk_dmabuf_page_pool *pool)
{
	return mtk_dmabuf_page_pool_total(pool, true) >> (20 - PAGE_SHIFT) >=
			pool_refill_high_water[pool->order_index];
}

static bool mtk_pool_above_refill_high_double(struct mtk_dmabuf_page_pool *pool)
{
	return mtk_dmabuf_page_pool_total(pool, true) >> (20 - PAGE_SHIFT) >=
			pool_refill_high_water[pool->order_index] * 2;
}

static bool mtk_pool_below_refill_low(struct mtk_dmabuf_page_pool *pool)
{
	if (pool->refill_pause_time != 0) {
		u64 tm = sched_clock();

		if (tm - pool->refill_pause_time > REFILL_HIGN_RECOVER_INTERVAL_NS)
			pool->refill_pause_time = 0;
		else
			return false;
	}

	return (mtk_dmabuf_page_pool_total(pool, true) >> (20 - PAGE_SHIFT) <
		pool_refill_low_water[pool->order_index]);
}

static inline
struct page *mtk_pool_alloc_pages(gfp_t gfp, unsigned int order)
{
	if (fatal_signal_pending(current))
		return NULL;

	return alloc_pages(gfp, order);
}

static void mtk_pool_recycle_page(struct mtk_dmabuf_page_pool **pools)
{
	struct page *page = NULL;
	u32 page_count = 0;
	u64 tm1, tm2;
	int i;

	for (i = NUM_ORDERS - 1; i >= 0; i--) {
		tm1 = sched_clock();
		page_count = 0;
		while (mtk_pools_above_recycle_low(pools) &&
		       mtk_pool_above_refill_high_double(pools[i])) {
			page = mtk_dmabuf_page_pool_fetch(pools[i]);
			if (!page)
				break;

			page_count += 1 << pools[i]->order;
			__free_pages(page, pools[i]->order);
		}
		tm2 = sched_clock();

		if (page_count > 0)
			dmabuf_log_recycle(pools[i], tm2-tm1, page_count);
	}
}

__no_kcsan static inline
void mtk_pool_set_refilling(struct mtk_dmabuf_page_pool **pools,
					       bool refilling)
{
	int i;

	for (i = 0; i < NUM_ORDERS; i++) {
		pools[i]->refill_time = sched_clock();
		pools[i]->refilling = refilling;
	}
}

static unsigned long total_high_wmark_pages_get(void)
{
	if (total_high_wmark_pages == 0) {
		unsigned long total = 0;
		struct zone *zone;
		int i;

		for (i = 0; i < MAX_NR_ZONES; i++) {
			zone = &contig_page_data.node_zones[i];
			total += high_wmark_pages(zone);
		}
		total_high_wmark_pages = total;
	}

	return total_high_wmark_pages;
}

static inline
bool mtk_pool_memory_may_refill(struct mtk_dmabuf_page_pool *pool)
{
	return (global_zone_page_state(NR_FREE_PAGES) > total_high_wmark_pages);
}

static int mtk_pool_refill_order_high(struct mtk_dmabuf_page_pool *pool)
{
	gfp_t gfp_refill = (pool->gfp_mask | __GFP_RECLAIM) & ~__GFP_NORETRY;
	u32 refill_page_cnt = 0;
	struct page *page;
	bool may_refill = true;
	u64 tm1, tm2, tm_middle;
	int ret = 0;

	may_refill = mtk_pool_memory_may_refill(pool);
	if (!may_refill)
		return -1;

	if (pool->order_index == 0)
		gfp_refill = pool->gfp_mask;

	tm1 = sched_clock();
	DMABUF_TRACE_LOW_BEGIN("%s(%d)", __func__, pool->order);
	while (!mtk_pool_above_refill_high(pool) && may_refill) {
		page = mtk_pool_alloc_pages(gfp_refill, pool->order);
		if (!page) {
			ret = -2;
			pool->refill_pause_time= sched_clock();
			break;
		}

		mtk_dmabuf_page_pool_add(pool, page);
		refill_page_cnt += 1 << pool->order;

		may_refill = mtk_pool_memory_may_refill(pool);

		tm_middle = sched_clock();
		if (tm_middle - tm1 > REFILL_HIGN_TIMEOUT_NS) {
			pool->refill_pause_time = sched_clock();
			break;
		}
	}
	tm2 = sched_clock();

	if (!may_refill)
		ret = -1;

	dmabuf_log_refill(pool, tm2-tm1, ret, refill_page_cnt);
	DMABUF_TRACE_LOW_END("%s(%u)", __func__, refill_page_cnt);

	return ret;
}

static int mtk_pool_refill_order0(struct mtk_dmabuf_page_pool *pool, bool normal)
{
	u32 refill_page_cnt = 0, refill_page_chk = 0;
	struct page *page;
	u64 tm1, tm2;
	int ret = 0;
	bool filling = true, may_refill = true;

	may_refill = mtk_pool_memory_may_refill(pool);
	if (!may_refill)
		return -1;

	if (normal)
		filling = !mtk_pool_above_refill_high(pool);
	else
		filling = (mtk_pool_total_pages(pool->pool_list) >>
					(20 - PAGE_SHIFT) <
					mtk_pool_get_total_high_water()) ||
					!mtk_pool_above_refill_high(pool);

	if (!filling)
		return 0;

	tm1 = sched_clock();
	while (filling && may_refill) {
		page = mtk_pool_alloc_pages(pool->gfp_mask, pool->order);
		if (!page) {
			ret = -2;
			break;
		}

		mtk_dmabuf_page_pool_add(pool, page);
		refill_page_cnt++;

		if (normal)
			filling = !mtk_pool_above_refill_high(pool);
		else
			filling = (mtk_pool_total_pages(pool->pool_list) >>
					(20 - PAGE_SHIFT) <
					mtk_pool_get_total_high_water()) ||
					!mtk_pool_above_refill_high(pool);

		if (refill_page_cnt - refill_page_chk >
		    pool_refill_check_memory_pages) {
			refill_page_chk = refill_page_cnt;
			may_refill = mtk_pool_memory_may_refill(pool);
		}
	}
	tm2 = sched_clock();

	if (!may_refill)
		ret = -1;

	dmabuf_log_refill(pool, tm2-tm1, ret, refill_page_cnt);

	return ret;
}

static void mtk_pool_refill_pages(struct mtk_dmabuf_page_pool **pools)
{
	bool order0_normal = true;
	int i, ret;

	for (i = 0; i < NUM_ORDERS - 1; i++) {
		if (!mtk_pool_below_refill_low(pools[i]))
			continue;

		ret = mtk_pool_refill_order_high(pools[i]);
		if (ret < 0 && order0_normal)
			order0_normal = false;
	}

	if (pool_refill_low_water[NUM_ORDERS - 1] > 0)
		mtk_pool_refill_order0(pools[NUM_ORDERS - 1], order0_normal);
}

static bool mtk_uncached_pool_above_refill_high(struct mtk_dmabuf_page_pool *pool)
{
	return mtk_dmabuf_page_pool_total(pool, true) >> (20 - PAGE_SHIFT) >=
			uncached_pool_refill_high_water;
}

static bool mtk_uncached_pool_above_refill_high_double(struct mtk_dmabuf_page_pool *pool)
{
	return mtk_dmabuf_page_pool_total(pool, true) >> (20 - PAGE_SHIFT) >=
			uncached_pool_refill_high_water * 2;
}

static bool mtk_uncached_pool_below_refill_low(struct mtk_dmabuf_page_pool *pool)
{
	if (pool->refill_pause_time != 0) {
		u64 tm = sched_clock();

		if (tm - pool->refill_pause_time > REFILL_UNCACHED_RECOVER_INTERVAL_NS)
			pool->refill_pause_time = 0;
		else
			return false;
	}

	return mtk_dmabuf_page_pool_total(pool, true) >> (20 - PAGE_SHIFT) <
		uncached_pool_refill_low_water;
}

static void mtk_uncached_pool_recycle_page(struct mtk_dmabuf_page_pool **pools,
					   struct mtk_dmabuf_page_pool *pool)
{
	struct page *page = NULL;

	while (mtk_pools_above_recycle_low(pools) &&
	       mtk_uncached_pool_above_refill_high_double(pool)) {
		page = mtk_dmabuf_page_pool_fetch(pool);
		if (!page)
			break;

		__free_pages(page, pool->order);
	}
}

static void mtk_uncached_pool_refill_pages(struct mtk_dmabuf_page_pool *pool)
{
	u32 refill_page_cnt = 0, refill_page_chk = 0;
	bool may_refill = true;
	struct page *page;
	u64 tm1, tm2;

	if (!mtk_uncached_pool_below_refill_low(pool))
		return;

	may_refill = mtk_pool_memory_may_refill(pool);
	if (!may_refill)
		return;

	tm1 = sched_clock();
	DMABUF_TRACE_LOW_BEGIN("%s(%d)", __func__, pool->order);
	while (!mtk_uncached_pool_above_refill_high(pool) && may_refill) {
		page = mtk_pool_alloc_pages(pool->gfp_mask, pool->order);
		if (!page) {
			pool->refill_pause_time= sched_clock();
			break;
		}

		dma_buf_flush_page(refill_flush_dev, page);
		mtk_dmabuf_page_pool_add(pool, page);
		refill_page_cnt++;

		if (refill_page_cnt - refill_page_chk > pool_refill_check_memory_pages) {
			refill_page_chk = refill_page_cnt;
			may_refill = mtk_pool_memory_may_refill(pool);
		}

		tm2 = sched_clock();
		if (tm2 - tm1 > REFILL_UNCACHED_TIMEOUT_NS) {
			pool->refill_pause_time = sched_clock();
			break;
		}
	}
	DMABUF_TRACE_LOW_END("%s(%u)", __func__, refill_page_cnt);
}

static int refill_dma_heap_pool(void *data)
{
	struct mtk_dmabuf_page_pool **pools = data;
	struct mtk_dmabuf_page_pool *uncached_pool;

	uncached_pool = pools[0]->uncached_pool;

	while (1) {
		if (unlikely(mtk_pools_above_recycle_high(pools))) {
			pools[0]->recycling = true;
			mtk_pool_recycle_page(pools);
			pools[0]->recycling = false;
		} else {
			mtk_pool_set_refilling(pools, true);
			mtk_pool_refill_pages(pools);
			mtk_pool_set_refilling(pools, false);
		}

		if (uncached_pool) {
			if (unlikely(mtk_pools_above_recycle_high(pools))) {
				uncached_pool->recycling = true;
				mtk_uncached_pool_recycle_page(pools, uncached_pool);
				uncached_pool->recycling = false;
			} else {
				uncached_pool->refilling = true;
				mtk_uncached_pool_refill_pages(uncached_pool);
				uncached_pool->refilling = false;
			}
		}

		set_current_state(TASK_INTERRUPTIBLE);
		if (unlikely(kthread_should_stop())) {
			set_current_state(TASK_RUNNING);
			break;
		}
		schedule();
		set_current_state(TASK_RUNNING);
	}

	return 0;
}

#if IS_ENABLED(CONFIG_MTK_IOMMU_DEBUG)
static const unsigned int test_refill_high_water[NUM_ORDERS] = {120, 120, 0};
static const unsigned int test_refill_low_water[NUM_ORDERS] = {100, 100, 0};
static const unsigned int test_uncached_refill_high_water = 120;
static const unsigned int test_uncached_refill_low_water = 100;
static const unsigned int backup_refill_high_water[NUM_ORDERS] = {100, 100, 0};
static const unsigned int backup_refill_low_water[NUM_ORDERS] = {40, 40, 0};
static const unsigned int backup_uncached_refill_high_water = 100;
static const unsigned int backup_uncached_refill_low_water = 40;
static const int test_recycle_high_water = 600;
static const int test_recycle_low_water = 300;

void mtk_heap_refill_test_start(bool cached_fill, bool uncached_fill);
void mtk_heap_refill_test_end(void);
void mtk_heap_recycle_test_en(bool enable);

void mtk_heap_refill_test_start(bool cached_fill, bool uncached_fill)
{
	struct mtk_dmabuf_page_pool **pools, *uncached_pool;
	struct mtk_heap_priv_info *heap_priv;
	struct page *page = NULL;
	const char **heap_names;
	struct dma_heap *heap;
	int i;

	heap_names = mtk_refill_heap_names();
	if (!heap_names || !heap_names[0])
		return;

	heap = dma_heap_find(heap_names[0]);
	heap_priv = heap ? dma_heap_get_drvdata(heap) : NULL;
	if (!heap_priv || !heap_priv->page_pools)
		return;

	pools = heap_priv->page_pools;
	uncached_pool = pools[0]->uncached_pool;
	if (!uncached_pool)
		return;

	for (i = 0; i < NUM_ORDERS; i++) {
		pool_refill_high_water[i] = cached_fill ? test_refill_high_water[i] : 0;
		pool_refill_low_water[i] = cached_fill ? test_refill_low_water[i] : 0;
	}
	uncached_pool_refill_high_water = uncached_fill ? test_uncached_refill_high_water : 0;
	uncached_pool_refill_low_water = uncached_fill ? test_uncached_refill_low_water : 0;

	if (!cached_fill) {
		for (i = NUM_ORDERS - 1; i >= 0; i--) {
			while (1) {
				page = mtk_dmabuf_page_pool_fetch(pools[i]);
				if (!page)
					break;

				__free_pages(page, pools[i]->order);
			}
		}
	}
	if (!uncached_fill) {
		while (1) {
			page = mtk_dmabuf_page_pool_fetch(uncached_pool);
			if (!page)
				break;

			__free_pages(page, uncached_pool->order);
		}
	}
	if (cached_fill || uncached_fill)
		wake_up_process(pools[0]->refill_kthread);
}

void mtk_heap_refill_test_end(void)
{
	int i;

	for (i = 0; i < NUM_ORDERS; i++) {
		pool_refill_high_water[i] = backup_refill_high_water[i];
		pool_refill_low_water[i] = backup_refill_low_water[i];
	}
	uncached_pool_refill_high_water = backup_uncached_refill_high_water;
	uncached_pool_refill_low_water = backup_uncached_refill_low_water;
}

void mtk_heap_recycle_test_en(bool enable)
{
	pool_recycle_high_water = enable ? test_recycle_high_water : POOL_REMOVE_HIGH_PAGES;
	pool_recycle_low_water = enable ? test_recycle_low_water : POOL_REMOVE_LOW_PAGES;
}
#endif

static void mtk_pool_refill_create(struct dma_heap *heap)
{
	struct sched_param param = { .sched_priority = 0 };
	struct mtk_dmabuf_page_pool *uncached_pool;
	struct mtk_heap_priv_info *heap_priv;
	struct task_struct *refill_kthread;
	int i;

	heap_priv = dma_heap_get_drvdata(heap);
	if (!heap_priv || !heap_priv->page_pools) {
		pr_info("%s %s no page pools\n", __func__, dma_heap_get_name(heap));
		return;
	}

	if (heap_priv->page_pools[0]->refill_kthread) {
		pr_info("%s %s the refill thread exists\n", __func__,
			dma_heap_get_name(heap));
		return;
	}

	uncached_pool = heap_priv->page_pools[0]->uncached_pool;
	if (uncached_pool && !refill_flush_dev)
		refill_flush_dev = dma_heap_get_dev(heap);

	refill_kthread = kthread_run(refill_dma_heap_pool, heap_priv->page_pools,
				     "%s_refill_thread", dma_heap_get_name(heap));
	if (IS_ERR(refill_kthread)) {
		pr_info("%s, creating thread fail\n", __func__);
		return;
	}

	sched_setscheduler(refill_kthread, SCHED_IDLE, &param);
	wake_up_process(refill_kthread);
	for (i = 0; i < NUM_ORDERS; i++) {
		heap_priv->page_pools[i]->need_refill = mtk_pool_below_refill_low;
		heap_priv->page_pools[i]->need_recycle = mtk_pool_above_recycle_high;
		heap_priv->page_pools[i]->refill_kthread = refill_kthread;
	}

	if (uncached_pool) {
		uncached_pool->need_refill = mtk_uncached_pool_below_refill_low;
		uncached_pool->need_recycle = mtk_pool_above_recycle_high;
		uncached_pool->refill_kthread = refill_kthread;
	}
	pr_info("%s %s success\n", __func__, dma_heap_get_name(heap));
}

static int mtk_heap_refill_enable_init(void)
{
	const char **heap_names = mtk_refill_heap_names();
	struct dma_heap *heap;
	int i = 0;

	total_high_wmark_pages_get();

	if (!heap_names)
		return 0;

	while (heap_names[i]) {
		heap = dma_heap_find(heap_names[i]);
		i++;

		if (!heap)
			continue;

		mtk_pool_refill_create(heap);
		dma_heap_put(heap);
	}

#if IS_ENABLED(CONFIG_MTK_IOMMU_DEBUG)
	mtk_register_refill_order_callback(mtk_refill_order);
#endif

	return 0;
}

module_init(mtk_heap_refill_enable_init);
MODULE_LICENSE("GPL");
MODULE_IMPORT_NS("DMA_BUF_HEAP");
