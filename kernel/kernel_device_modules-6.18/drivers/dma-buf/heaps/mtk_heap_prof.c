// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2025 MediaTek Inc.
 *
 * It can record information such as dmabuf alloc time and pool size,
 * and then output it through cat /proc/dma_heap/monitor.
 *
 */

#include <linux/dma-mapping.h>
#include <linux/err.h>
#include <linux/mm.h>
#include <linux/scatterlist.h>
#include <linux/seq_file.h>
#include <linux/slab.h>
#include <linux/mutex.h>
#include <linux/math.h>
#include <linux/proc_fs.h>
#include <linux/dma-buf.h>
#include <linux/dma-heap.h>
#include <uapi/linux/dma-heap.h>

#include "mtk_heap.h"
#include "mtk_heap_priv.h"
#include "mtk_page_pool.h"

struct prof_alloc_page_item {
	struct page *page;
	u64 time;
};

struct prof_dmabuf_alloc_item {
	struct dma_buf *dmabuf;
	u64 time;
	u64 dma_sync_time;
};

struct prof_alloc_page_stat {
	u32 order;
	gfp_t gfp;
	u32 alloc_count;
	u32 pass_count;
	u64 pass_time;
	u64 pass_sq_sum;
};

struct prof_dmabuf_alloc_stat {
	u64 size;
	u32 alloc_count;
	u32 fail_count;
	u32 mask_order;
	u32 order[NUM_ORDERS];
	int uncached;
	u64 alloc_time;
	u64 sq_sum;
};

struct prof_catch_sync_stat {
	u64 size;
	u32 alloc_count;
	u32 mask_order;
	u32 order[NUM_ORDERS];
	u64 sync_time;
	u64 sq_sum;
};

#define PAGE_STAT_INIT(order, count) \
	{order, 0, count, 0, 0, 0}

#define DMABUF_STAT_INIT(size, count, order, uncached) \
	{(size), count, 0, order, {0, 0, 0}, uncached, 0, 0}

#define SYNC_STAT_INIT(size, count, order) \
	{(size), count, order, {0, 0, 0}, 0, 0}

static const struct prof_alloc_page_stat page_stat_config[NUM_ORDERS] = {
	PAGE_STAT_INIT(0, 100),
	PAGE_STAT_INIT(1, 2000),
	PAGE_STAT_INIT(2, 20000),
};

static const struct prof_dmabuf_alloc_stat dmabuf_stat_config[] = {
	DMABUF_STAT_INIT(20 * SZ_1M, 30, 2, 1),
	DMABUF_STAT_INIT(20 * SZ_1M, 30, 1, 1),
	DMABUF_STAT_INIT(20 * SZ_1M, 30, 0, 1),
	DMABUF_STAT_INIT(20 * SZ_1M, 30, 2, 0),
	DMABUF_STAT_INIT(20 * SZ_1M, 30, 1, 0),
	DMABUF_STAT_INIT(20 * SZ_1M, 30, 0, 0),
	DMABUF_STAT_INIT(10 * SZ_1M, 30, 2, 1),
	DMABUF_STAT_INIT(10 * SZ_1M, 30, 2, 0),
	DMABUF_STAT_INIT(30 * SZ_1M, 20, 2, 1),
	DMABUF_STAT_INIT(30 * SZ_1M, 20, 2, 0),
};
#define PROF_DMABUF_ALLOC_COUNT ARRAY_SIZE(dmabuf_stat_config)

static const struct prof_catch_sync_stat sync_stat_config[] = {
	SYNC_STAT_INIT(20 * SZ_1M, 30, 2),
	SYNC_STAT_INIT(20 * SZ_1M, 30, 1),
	SYNC_STAT_INIT(20 * SZ_1M, 30, 0),
	SYNC_STAT_INIT(10 * SZ_1M, 30, 2),
	SYNC_STAT_INIT(30 * SZ_1M, 20, 2),
};
#define PROF_CACHE_SYNC_COUNT ARRAY_SIZE(sync_stat_config)

struct dmabuf_prof_data {
	struct prof_alloc_page_stat page_stats[NUM_ORDERS];
	struct prof_dmabuf_alloc_stat dmabuf_stats[PROF_DMABUF_ALLOC_COUNT];
	struct prof_catch_sync_stat sync_stats[PROF_CACHE_SYNC_COUNT];

	u32 max_page_item;
	struct prof_alloc_page_item *page_items;

	u32 max_dmabuf_item;
	struct prof_dmabuf_alloc_item *dmabuf_items;

	struct dma_heap *heap;
	struct dma_heap *heap_uncached;
	struct seq_file *s;
	int err;
};

static void mtk_prof_set_orders(struct dma_heap *heap)
{
	static bool set_orders;
	struct mtk_heap_priv_info *heap_priv;
	int i;

	if (set_orders)
		return;

	heap_priv = dma_heap_get_drvdata(heap);
	if (!heap_priv || !heap_priv->page_pools)
		return;

	for (i = 0; i < NUM_ORDERS; i++)
		orders[i]=heap_priv->page_pools[i]->order;

	set_orders = true;
}

static void mtk_prof_data_free(struct dmabuf_prof_data *prof_data)
{
	if (!prof_data)
		return;

	if (prof_data->heap)
		dma_heap_put(prof_data->heap);

	if (prof_data->heap_uncached)
		dma_heap_put(prof_data->heap_uncached);

	kfree(prof_data->page_items);
	kfree(prof_data->dmabuf_items);
	kfree(prof_data);
}

static struct dmabuf_prof_data *mtk_prof_data_init(struct seq_file *s)
{
	struct dmabuf_prof_data *prof_data;
	u32 i;

	prof_data = kzalloc(sizeof(*prof_data), GFP_KERNEL);
	if (!prof_data) {
		dmabuf_dump(s, "%s-%d: no memory\n", __func__, __LINE__);
		return NULL;
	}

	prof_data->s = s;
	prof_data->heap = dma_heap_find("mtk_mm");
	if (!prof_data->heap) {
		dmabuf_dump(s, "%s-%d: heap not found\n", __func__, __LINE__);
		goto free_prof;
	}
	mtk_prof_set_orders(prof_data->heap);

	prof_data->heap_uncached = dma_heap_find("mtk_mm-uncached");
	if (!prof_data->heap_uncached) {
		dmabuf_dump(s, "%s-%d: heap not found\n", __func__, __LINE__);
		goto free_prof;
	}

	for (i = 0; i < NUM_ORDERS; i++) {
		if (page_stat_config[i].order >= NUM_ORDERS)
			break;
		prof_data->page_stats[i].order = orders[page_stat_config[i].order];
		prof_data->page_stats[i].gfp = order_flags[page_stat_config[i].order];
		prof_data->page_stats[i].alloc_count = page_stat_config[i].alloc_count;
		if (prof_data->page_stats[i].alloc_count > prof_data->max_page_item)
			prof_data->max_page_item = prof_data->page_stats[i].alloc_count;
	}

	for (i = 0; i < PROF_DMABUF_ALLOC_COUNT; i++) {
		prof_data->dmabuf_stats[i] = dmabuf_stat_config[i];
		if (prof_data->dmabuf_stats[i].alloc_count > prof_data->max_dmabuf_item)
			prof_data->max_dmabuf_item = prof_data->dmabuf_stats[i].alloc_count;
	}

	for (i = 0; i < PROF_CACHE_SYNC_COUNT; i++)
		prof_data->sync_stats[i] = sync_stat_config[i];

	if (prof_data->max_page_item == 0) {
		dmabuf_dump(s, "%s-%d: max_page_item = 0\n", __func__, __LINE__);
		goto free_prof;
	}
	prof_data->page_items = kcalloc(prof_data->max_page_item,
					sizeof(*prof_data->page_items), GFP_KERNEL);
	if (!prof_data->page_items) {
		dmabuf_dump(s, "%s-%d: page_items failed\n", __func__, __LINE__);
		goto free_prof;
	}

	if (prof_data->max_dmabuf_item == 0) {
		dmabuf_dump(s, "%s-%d: max_dmabuf_item = 0\n", __func__, __LINE__);
		goto free_prof;
	}
	prof_data->dmabuf_items = kcalloc(prof_data->max_dmabuf_item,
					  sizeof(*prof_data->dmabuf_items), GFP_KERNEL);
	if (!prof_data->dmabuf_items) {
		dmabuf_dump(s, "%s-%d: dmabuf_items failed\n", __func__, __LINE__);
		goto free_prof;
	}

	return prof_data;

free_prof:
	mtk_prof_data_free(prof_data);
	return NULL;
}

static void mtk_prof_calc_page(struct dmabuf_prof_data *prof_data)
{
	struct prof_alloc_page_stat *page_stat;
	struct prof_alloc_page_item *page_item;
	u64 time1, time2, pass_time, fail_time;
	int i, j;

	for (i = 0; i < NUM_ORDERS; i++) {
		pass_time = fail_time = 0;
		page_stat = &prof_data->page_stats[i];
		page_stat->pass_count = 0;
		for (j = 0; j < page_stat->alloc_count; j++) {
			if (j >= prof_data->max_page_item)
				break;

			page_item = &prof_data->page_items[j];
			time1 = sched_clock();
			page_item->page = alloc_pages(page_stat->gfp, page_stat->order);
			time2 = sched_clock();
			page_item->time = time2 - time1;
			if (page_item->page) {
				page_stat->pass_count++;
				pass_time += page_item->time;
			}
		}

		if (page_stat->pass_count)
			page_stat->pass_time = pass_time / page_stat->pass_count;

		page_stat->pass_sq_sum = 0;
		for (j = 0; j < page_stat->alloc_count; j++) {
			if (j >= prof_data->max_page_item)
				break;

			page_item = &prof_data->page_items[j];
			if (page_item->page) {
				page_stat->pass_sq_sum += (page_item->time - page_stat->pass_time) *
							  (page_item->time - page_stat->pass_time);
				__free_pages(page_item->page, page_stat->order);
			}
			page_item->page = NULL;
		}
	}
}

static void mtk_prof_get_dmabuf_order(struct prof_dmabuf_alloc_stat *dmabuf_stat,
				      struct dma_buf *dmabuf)
{
	struct system_heap_buffer *buf = dmabuf->priv;
	struct sg_table *table = &buf->sg_table;
	struct scatterlist *sg;
	struct page *page;
	int i, j, order;

	for_each_sgtable_sg(table, sg, i) {
		if (!sg)
			break;
		page = sg_page(sg);
		order = compound_order(page);
		for (j = 0; j < NUM_ORDERS; j++) {
			if (order == orders[j]) {
				dmabuf_stat->order[j]++;
				break;
			}
		}
	}
}

static struct sg_table *mtk_prof_map_dma_buf(struct dma_buf_attachment *attachment,
					     enum dma_data_direction direction)
{
	return NULL;
}

static void mtk_prof_unmap_dma_buf(struct dma_buf_attachment *attachment,
				   struct sg_table *table,
				   enum dma_data_direction direction)
{
}

static void mtk_prof_dma_release(struct dma_buf *dmabuf)
{
}

static const struct dma_buf_ops mtk_prof_buf_ops = {
	.map_dma_buf = mtk_prof_map_dma_buf,
	.unmap_dma_buf = mtk_prof_unmap_dma_buf,
	.release = mtk_prof_dma_release,
};

static struct page *mtk_prof_largest_available(unsigned long size,unsigned int max_order)
{
	struct page *page;
	int i;

	for (i = 0; i < NUM_ORDERS; i++) {
		if (size <  (PAGE_SIZE << orders[i]))
			continue;
		if (max_order < orders[i])
			continue;

		page = alloc_pages(order_flags[i], orders[i]);
		if (!page)
			continue;

		return page;
	}
	return NULL;
}

static struct dma_buf *mtk_prof_dmabuf_allocate(struct dma_heap *heap, unsigned long len,
						bool uncached, u32 order_index)
{
	struct system_heap_buffer *buffer;
	DEFINE_DMA_BUF_EXPORT_INFO(exp_info);
	unsigned long size_remaining = len;
	unsigned int max_order = orders[0];
	struct dma_buf *dmabuf;
	struct sg_table *table;
	struct scatterlist *sg;
	struct list_head pages;
	struct page *page, *tmp_page;
	int i, ret = -ENOMEM;
	struct task_struct *task = current->group_leader;
	const struct dma_buf_ops *ops = &mtk_prof_buf_ops;
	u32 fd_flags = DMA_HEAP_VALID_FD_FLAGS;

	if (order_index > 0 && order_index <= NUM_ORDERS)
		max_order = orders[order_index - 1];

	if (DO_DMA_BUFFER_COMMON_DIV(len, PAGE_SIZE) > totalram_pages()) {
		pr_info("%s error: len %ld is more than %ld\n",
			__func__, len, totalram_pages() * PAGE_SIZE);
		return ERR_PTR(-ENOMEM);
	}

	buffer = kzalloc(sizeof(*buffer), GFP_KERNEL);
	if (!buffer)
		return ERR_PTR(-ENOMEM);

	INIT_LIST_HEAD(&buffer->attachments);
	INIT_LIST_HEAD(&buffer->iova_caches);
	mutex_init(&buffer->lock);
	buffer->heap = NULL;
	buffer->len = len;
	buffer->uncached = uncached;

	INIT_LIST_HEAD(&pages);
	i = 0;
	while (size_remaining > 0) {
		if (fatal_signal_pending(current)) {
			ret = -EINTR;
			pr_info("%s, %d, current process fatal_signal_pending\n",
				__func__, __LINE__);
			goto free_buffer;
		}

		page = mtk_prof_largest_available(size_remaining, max_order);
		if (!page) {
			if (fatal_signal_pending(current)) {
				ret = -EINTR;
				pr_info("%s, %d, current process fatal_signal_pending\n",
					__func__, __LINE__);
			}
			goto free_buffer;
		}

		list_add_tail(&page->lru, &pages);
		size_remaining -= page_size(page);
		max_order = compound_order(page);
		i++;
	}

	table = &buffer->sg_table;
	if (sg_alloc_table(table, i, GFP_KERNEL))
		goto free_buffer;

	sg = table->sgl;
	list_for_each_entry_safe(page, tmp_page, &pages, lru) {
		if (!sg)
			break;
		sg_set_page(sg, page, page_size(page), 0);
		sg = sg_next(sg);
		list_del(&page->lru);
	}

	mutex_init(&buffer->map_lock);
	/* add alloc pid & tid info */
	get_task_comm(buffer->pid_name, task);
	get_task_comm(buffer->tid_name, current);
	buffer->pid = task_pid_nr(task);
	buffer->tid = task_pid_nr(current);

	buffer->ts  = DO_DMA_BUFFER_COMMON_DIV(sched_clock(), 1000);
	buffer->gid = -1;

	/* create the dmabuf */
	exp_info.ops = ops;
	exp_info.size = buffer->len;
	exp_info.flags = fd_flags;
	exp_info.priv = buffer;
	dmabuf = dma_buf_export(&exp_info);
	if (IS_ERR(dmabuf)) {
		ret = PTR_ERR(dmabuf);
		goto free_pages;
	}

	if (buffer->uncached) {
		dma_map_sgtable(dma_heap_get_dev(heap), table, DMA_BIDIRECTIONAL, 0);
		dma_unmap_sgtable(dma_heap_get_dev(heap), table, DMA_BIDIRECTIONAL, 0);
	}

	return dmabuf;

free_pages:
	for_each_sgtable_sg(table, sg, i) {
		if (!sg)
			break;
		page = sg_page(sg);
		__free_pages(page, compound_order(page));
	}
	sg_free_table(table);
free_buffer:
	list_for_each_entry_safe(page, tmp_page, &pages, lru)
		__free_pages(page, compound_order(page));
	kfree(buffer);

	pr_info("%s, %d return error:%d\n", __func__, __LINE__, ret);
	return ERR_PTR(ret);
}

static void mtk_prof_dmabuf_free(struct dma_buf *dmabuf)
{
	struct system_heap_buffer *buffer;
	struct sg_table *table;
	struct scatterlist *sg;
	int i, j;

	if (IS_ERR_OR_NULL(dmabuf))
		return;

	buffer = dmabuf->priv;
	table = &buffer->sg_table;
	for_each_sgtable_sg(table, sg, i) {
		struct page *page;

		if (!sg) {
			pr_info("%s error: sg is null\n", __func__);
			break;
		}
		page = sg_page(sg);

		for (j = 0; j < NUM_ORDERS; j++) {
			if (compound_order(page) == orders[j])
				break;
		}
		if (j < NUM_ORDERS)
			__free_pages(page, compound_order(page));
		else
			pr_info("%s error: order %u\n", __func__, compound_order(page));
	}
	sg_free_table(table);
	kfree(buffer);
	dmabuf->priv = NULL;
	dma_buf_put(dmabuf);
}

static u64 mtk_prof_dmabuf_alloc(struct dmabuf_prof_data *prof_data,
				 struct prof_dmabuf_alloc_stat *dmabuf_stat)
{
	struct prof_dmabuf_alloc_item *dmabuf_item;
	u64 time1, time2, total_time;
	struct dma_heap *heap;
	u32 order_index;
	int i;

	total_time = 0;
	heap = (dmabuf_stat->uncached ? prof_data->heap_uncached : prof_data->heap);
	dmabuf_stat->fail_count = 0;
	for (i = 0; i < dmabuf_stat->alloc_count; i++) {
		if (i >= prof_data->max_dmabuf_item)
			break;

		dmabuf_item = &prof_data->dmabuf_items[i];
		order_index = dmabuf_stat->mask_order + 1;
		time1 = sched_clock();
		dmabuf_item->dmabuf = mtk_prof_dmabuf_allocate(heap, dmabuf_stat->size,
							       dmabuf_stat->uncached, order_index);
		time2 = sched_clock();
		dmabuf_item->time = time2 - time1;
		total_time += dmabuf_item->time;
		if (IS_ERR(dmabuf_item->dmabuf))
			dmabuf_stat->fail_count++;
	}
	return total_time;
}

static void mtk_prof_calc_sync(struct dmabuf_prof_data *prof_data,
			       struct prof_dmabuf_alloc_stat *dmabuf_stat)
{
	struct prof_catch_sync_stat *sync_stat;
	struct prof_dmabuf_alloc_item *dmabuf_item;
	struct system_heap_buffer *buffer;
	u64 time1, time2, total_time;
	struct device *dev;
	int i, j;

	dev = dma_heap_get_dev(prof_data->heap);
	for (i = 0; i < PROF_CACHE_SYNC_COUNT; i++) {
		sync_stat = &prof_data->sync_stats[i];

		if (dmabuf_stat->uncached || sync_stat->sync_time ||
		    sync_stat->size != dmabuf_stat->size ||
		    sync_stat->mask_order != dmabuf_stat->mask_order ||
		    sync_stat->alloc_count != dmabuf_stat->alloc_count)
			continue;

		for (j = 0; j < NUM_ORDERS; j++)
			sync_stat->order[j] = dmabuf_stat->order[j];

		total_time = 0;
		for (j = 0; j < dmabuf_stat->alloc_count; j++) {
			if (j >= prof_data->max_dmabuf_item)
				break;

			dmabuf_item = &prof_data->dmabuf_items[j];
			if (IS_ERR(dmabuf_item->dmabuf)) {
				dmabuf_item->dma_sync_time = 0;
				continue;
			}

			buffer = dmabuf_item->dmabuf->priv;
			dma_map_sgtable(dev, &buffer->sg_table, DMA_BIDIRECTIONAL,
					DMA_ATTR_SKIP_CPU_SYNC);
			time1 = sched_clock();
			dma_sync_sgtable_for_cpu(dev, &buffer->sg_table, DMA_BIDIRECTIONAL);
			time2 = sched_clock();
			dmabuf_item->dma_sync_time = time2 - time1;
			total_time += dmabuf_item->dma_sync_time;
			dma_unmap_sgtable(dev, &buffer->sg_table, DMA_BIDIRECTIONAL,
					  DMA_ATTR_SKIP_CPU_SYNC);
		}
		sync_stat->sync_time = total_time / dmabuf_stat->alloc_count;

		sync_stat->sq_sum = 0;
		for (j = 0; j < dmabuf_stat->alloc_count; j++) {
			if (j >= prof_data->max_dmabuf_item)
				break;
			dmabuf_item = &prof_data->dmabuf_items[j];
			sync_stat->sq_sum += (dmabuf_item->dma_sync_time - sync_stat->sync_time) *
					     (dmabuf_item->dma_sync_time - sync_stat->sync_time);
		}
	}
}

static void mtk_prof_calc_dmabuf(struct dmabuf_prof_data *prof_data)
{
	struct prof_dmabuf_alloc_stat *dmabuf_stat;
	struct prof_dmabuf_alloc_item *dmabuf_item;
	u64 total_time;
	int i, j;

	for (i = 0; i < PROF_DMABUF_ALLOC_COUNT; i++) {
		dmabuf_stat = &prof_data->dmabuf_stats[i];
		total_time = mtk_prof_dmabuf_alloc(prof_data, dmabuf_stat);
		dmabuf_stat->alloc_time = total_time / dmabuf_stat->alloc_count;
		dmabuf_stat->sq_sum = 0;
		for (j = 0; j < dmabuf_stat->alloc_count; j++) {
			if (j >= prof_data->max_dmabuf_item)
				break;

			dmabuf_item = &prof_data->dmabuf_items[j];
			dmabuf_stat->sq_sum += (dmabuf_item->time - dmabuf_stat->alloc_time) *
					       (dmabuf_item->time - dmabuf_stat->alloc_time);

			if (!IS_ERR(dmabuf_item->dmabuf))
				mtk_prof_get_dmabuf_order(dmabuf_stat, dmabuf_item->dmabuf);
		}
		mtk_prof_calc_sync(prof_data, dmabuf_stat);

		for (j = 0; j < dmabuf_stat->alloc_count; j++) {
			if (j >= prof_data->max_dmabuf_item)
				break;

			dmabuf_item = &prof_data->dmabuf_items[j];
			mtk_prof_dmabuf_free(dmabuf_item->dmabuf);
			dmabuf_item->dmabuf = NULL;
		}
	}
}

static u64 mtk_prof_get_bound(u64 sq_sum, u32 count)
{
	u64 variance;

	if (count < 2)
		return 0;

	variance = sq_sum * 10000 / (count - 1);
	variance = int_sqrt64(variance);

	count = int_sqrt(count) * 10000;
	if (count == 0)
		return 0;

	variance = (variance * 196) / count;
	return variance;
}

static u64 mtk_prof_get_page_time(struct dmabuf_prof_data *prof_data,
				  struct prof_dmabuf_alloc_stat *dmabuf_stat)
{
	u64 page_time_total = 0;
	int i;

	if (!dmabuf_stat->alloc_count)
		return page_time_total;

	for (i = 0; i < NUM_ORDERS; i++)
		page_time_total += prof_data->page_stats[i].pass_time * dmabuf_stat->order[i];

	page_time_total = page_time_total / dmabuf_stat->alloc_count;
	return page_time_total / 1000;
}

static void mtk_prof_dump(struct dmabuf_prof_data *prof_data)
{
	struct prof_dmabuf_alloc_stat *dmabuf_stat;
	struct prof_alloc_page_stat *page_stat;
	struct prof_catch_sync_stat *sync_stat;
	struct seq_file *s = prof_data->s;
	u32 avg, bound, percent;
	int i;

	dmabuf_dump(s, "------------------------- alloc pages -------------------------\n");
	dmabuf_dump(s, "%-7s %-9s %-7s %-7s %-12s %-12s\n",
		    "order", "size(kb)", "count", "fail", "time(ns)", "bounds");
	for (i = 0; i < NUM_ORDERS; i++) {
		page_stat = &prof_data->page_stats[i];
		avg = page_stat->pass_time;
		bound = mtk_prof_get_bound(page_stat->pass_sq_sum, page_stat->pass_count);
		percent = (avg > 0) ? bound * 1000 / avg : 0;
		dmabuf_dump(s, "%-7d %-9zu %-7u %-7u %-12u %u~%u(%u.%u%%)\n",
			    page_stat->order, (1 << page_stat->order) * PAGE_SIZE >> 10,
			    page_stat->alloc_count,
			    page_stat->alloc_count - page_stat->pass_count,
			    avg, avg - bound, avg + bound,
			    percent / 10, percent % 10);
	}

	dmabuf_dump(s, "\n------------------------- dmabuf alloc -------------------------\n");
	dmabuf_dump(s, "%-9s %-10s %-7s %-7s order%-3d order%-3d order%-3d %-16s %-12s %-12s\n",
		    "size(kb)", "uncached", "count", "fail", orders[0], orders[1], orders[2],
		    "alloc page(us)", "time(us)", "bounds");

	for (i = 0; i < PROF_DMABUF_ALLOC_COUNT; i++) {
		dmabuf_stat = &prof_data->dmabuf_stats[i];
		if (dmabuf_stat->size == 0)
			continue;
		avg = dmabuf_stat->alloc_time;
		bound = mtk_prof_get_bound(dmabuf_stat->sq_sum, dmabuf_stat->alloc_count);
		percent = (avg > 0) ? bound * 1000 / avg : 0;
		dmabuf_dump(s, "%-9u %-10s %-7d %-7d %-8d %-8d %-8d %-16u %-12u %u~%u(%u.%u%%)\n",
			    (u32)dmabuf_stat->size >> 10,
			    dmabuf_stat->uncached ? "Y" : "N",
			    dmabuf_stat->alloc_count,
			    dmabuf_stat->fail_count,
			    dmabuf_stat->order[0] / dmabuf_stat->alloc_count,
			    dmabuf_stat->order[1] / dmabuf_stat->alloc_count,
			    dmabuf_stat->order[2] / dmabuf_stat->alloc_count,
			    (u32)mtk_prof_get_page_time(prof_data, dmabuf_stat),
			    avg / 1000, (avg - bound) / 1000, (avg + bound) / 1000,
			    percent / 10, percent % 10);
	}

	dmabuf_dump(s, "\n------------------------- cache sync -------------------------\n");
	dmabuf_dump(s, "%-9s %-7s order%-3d order%-3d order%-3d %-12s bounds\n",
		    "size(kb)", "count", orders[0], orders[1], orders[2], "time(us)");
	for (i = 0; i < PROF_CACHE_SYNC_COUNT; i++) {
		sync_stat = &prof_data->sync_stats[i];
		if (sync_stat->size == 0)
			continue;
		avg = sync_stat->sync_time;
		bound = mtk_prof_get_bound(sync_stat->sq_sum, sync_stat->alloc_count);
		percent = (avg > 0) ? bound * 1000 / avg : 0;
		dmabuf_dump(s, "%-9llu %-7d %-8d %-8d %-8d %-12u %u~%u(%u.%u%%)\n",
			    sync_stat->size >> 10,
			    sync_stat->alloc_count,
			    sync_stat->order[0] / sync_stat->alloc_count,
			    sync_stat->order[1] / sync_stat->alloc_count,
			    sync_stat->order[2] / sync_stat->alloc_count,
			    avg / 1000, (avg - bound) / 1000, (avg + bound) / 1000,
			    percent / 10, percent % 10);
	}
}

static void mtk_dmabuf_prof_show(struct seq_file *s)
{
	struct dmabuf_prof_data *prof_data;

	prof_data = mtk_prof_data_init(s);
	if (!prof_data)
		return;

	mtk_prof_calc_page(prof_data);
	mtk_prof_calc_dmabuf(prof_data);
	mtk_prof_dump(prof_data);

	mtk_prof_data_free(prof_data);
}

static int heap_prof_proc_show(struct seq_file *s, void *v)
{
	if (!s)
		return -EINVAL;

	mtk_dmabuf_prof_show(s);
	return 0;
}

int heap_prof_proc_open(struct inode *inode, struct file *file)
{
	return single_open(file, heap_prof_proc_show, pde_data(inode));
}
