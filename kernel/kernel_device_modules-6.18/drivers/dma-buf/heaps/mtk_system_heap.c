// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2023 MediaTek Inc.
 *
 * DMABUF System heap exporter
 *
 */

#define pr_fmt(fmt) "dma_heap: system "fmt

#include <linux/dma-buf.h>
#include <linux/dma-direct.h>
#include <linux/dma-mapping.h>
#include <linux/dma-map-ops.h>
#include <linux/dma-heap.h>
#include <linux/err.h>
#include <linux/highmem.h>
#include <linux/mm.h>
#include <linux/module.h>
#include <linux/scatterlist.h>
#include <linux/slab.h>
#include <linux/swap.h>
#include <linux/swiotlb.h>
#include <linux/vmalloc.h>
#include <linux/kernel.h>
#include <linux/platform_device.h>
#include <linux/sec_mm.h>
#include <trace/hooks/mm.h>

#include "mtk_page_pool.h"
#include "mtk-deferred-free-helper.h"
#include <uapi/linux/dma-buf.h>

#include <linux/iommu.h>
#include "mtk_heap_priv.h"
#include "mtk_heap.h"
#include "mtk_page_pool.h"
#include "mtk-smmu-v3.h"

#define MAP_FAILED_DUMP_RS_INTERVAL	(2 * HZ)
#define MAP_FAILED_DUMP_RS_BURST	(1)
#define RUN_TIMEOUT_TO_LOG		(100000000ULL)

atomic64_t dma_heap_normal_total = ATOMIC64_INIT(0);
EXPORT_SYMBOL(dma_heap_normal_total);

atomic64_t sys_heap_total_bytes = ATOMIC64_INIT(0);
atomic64_t sys_uncached_heap_total_bytes = ATOMIC64_INIT(0);
atomic64_t mtk_mm_heap_total_bytes = ATOMIC64_INIT(0);
atomic64_t mtk_mm_uncached_heap_total_bytes = ATOMIC64_INIT(0);

static dmaheap_slc_callback slc_callback;
static dmabuf_mbrain_callback mbrain_cb;
#if IS_ENABLED(CONFIG_MTK_IOMMU_DEBUG)
struct dma_buf_map_fail_cb_info {
	dma_buf_map_fail_callback cb;
	void *cb_data;
};
static struct dma_buf_map_fail_cb_info dma_buf_map_fail_cb_info;
#endif

is_mtk_heap_dmabuf_cb is_sec_heap_dmabuf;
EXPORT_SYMBOL_GPL(is_sec_heap_dmabuf);

dmabuf_rbtree_dump_cb dmabuf_rbtree_dump_by_domain;
EXPORT_SYMBOL_GPL(dmabuf_rbtree_dump_by_domain);

const struct file_operations *dma_buf_file_fops;
EXPORT_SYMBOL_GPL(dma_buf_file_fops);

struct mtk_uncached_pool {
	struct mtk_dmabuf_page_pool	*pool;
	unsigned int			fetch_start;
	unsigned int 			fetch_num;
	bool 				skip_fetch;
};

static bool smmu_v3_enable;
static const struct dma_map_ops *smmu_dma_ops;
static struct iova_cache_data *get_iova_cache(struct system_heap_buffer *buffer,
					      u64 tab_id, bool coherent,
					      enum dma_data_direction direction)
{
	struct iova_cache_data *cache_data;

	list_for_each_entry(cache_data, &buffer->iova_caches, iova_caches) {
		if ((cache_data->tab_id == tab_id) &&
		    (cache_data->coherent == coherent) &&
		    (cache_data->direction == direction))
			return cache_data;
	}
	return NULL;
}
/* vendor hook functions */
static atomic64_t *get_total_bytes_ptr(struct dma_heap *heap)
{
	if (!strcmp(dma_heap_get_name(heap), "system"))
		return &sys_heap_total_bytes;
	else if (!strcmp(dma_heap_get_name(heap), "system-uncached"))
		return &sys_uncached_heap_total_bytes;
	else if (!strcmp(dma_heap_get_name(heap), "mtk_mm"))
		return &mtk_mm_heap_total_bytes;
	else if (!strcmp(dma_heap_get_name(heap), "mtk_mm-uncached"))
		return &mtk_mm_uncached_heap_total_bytes;
	return NULL;
}

static long get_total_bytes(void)
{
	return atomic64_read(&sys_heap_total_bytes) +
		atomic64_read(&mtk_mm_heap_total_bytes);
}

static long get_total_bytes_uncached(void)
{
	return atomic64_read(&sys_uncached_heap_total_bytes) +
		atomic64_read(&mtk_mm_uncached_heap_total_bytes);
}

static void mtk_system_heap_show_mem(void *data, unsigned int filter, nodemask_t *nodemask)
{
	pr_info("%s: %ld kB\n", "system", get_total_bytes() >> 10);
	pr_info("%s: %ld kB\n", "system-uncached", get_total_bytes_uncached() >> 10);
}

static void mtk_system_heap_meminfo(void *data, struct seq_file *m)
{
	show_val_meminfo(m, "system", get_total_bytes() >> 10);
	show_val_meminfo(m, "system-uncached", get_total_bytes_uncached() >> 10);
}

static int iommu_dma_map_sgtable(struct device *dev, struct sg_table *sgt,
				 enum dma_data_direction dir,
				 unsigned long attrs, u32 ssid)
{
	if (smmu_v3_enable && ssid != SMMU_NO_SSID)
		return mtk_smmu_map_sgtable(dev, sgt, dir, attrs, ssid);
	else
		return dma_map_sgtable(dev, sgt, dir, attrs);
}

static void iommu_dma_unmap_sgtable(struct device *dev, struct sg_table *sgt,
				    enum dma_data_direction dir,
				    unsigned long attrs, u32 ssid)
{
	if (smmu_v3_enable && ssid != SMMU_NO_SSID)
		mtk_smmu_unmap_sgtable(dev, sgt, dir, attrs, ssid);
	else
		dma_unmap_sgtable(dev, sgt, dir, attrs);
}

static bool needs_swiotlb_bounce(struct device *dev, struct sg_table *table)
{
	struct iommu_domain *domain = iommu_get_domain_for_dev(dev);
	struct scatterlist *sg;
	int i;

	for_each_sgtable_dma_sg(table, sg, i) {
		// SG_DMA_SWIOTLB is set only for dma-iommu, not for dma-direct
		if (domain && IS_ENABLED(CONFIG_NEED_SG_DMA_FLAGS)) {
			if (sg_dma_is_swiotlb(table->sgl))
				return true;
		} else {
			phys_addr_t paddr = domain ?
					    iommu_iova_to_phys(domain, sg_dma_address(sg)) :
					    dma_to_phys(dev, sg_dma_address(sg));
			if (swiotlb_find_pool(dev, paddr))
				return true;
		}
	}
	return false;
}

/* function declare */
static int system_buf_priv_dump(const struct dma_buf *dmabuf,
				struct seq_file *s);

static int dup_sg_table(struct sg_table *from, struct sg_table *to)
{
	struct scatterlist *sg, *new_sg;
	int ret, i;

	ret = sg_alloc_table(to, from->orig_nents, GFP_KERNEL);
	if (ret)
		return ret;

	new_sg = to->sgl;
	for_each_sgtable_sg(from, sg, i) {
		sg_set_page(new_sg, sg_page(sg), sg->length, sg->offset);
		new_sg = sg_next(new_sg);
	}

	return 0;
}

static struct sg_table *dup_sg_table_by_range(struct sg_table *table,
					unsigned int offset, unsigned int len)
{
	struct sg_table *new_table;
	int ret, i;
	struct scatterlist *sg, *new_sg;
	unsigned int sg_offset = 0, sg_len;
	unsigned int contig_size = 0, found_start = 0;

	new_table = kzalloc(sizeof(*new_table), GFP_KERNEL);
	if (!new_table)
		return ERR_PTR(-ENOMEM);

	ret = sg_alloc_table(new_table, table->orig_nents, GFP_KERNEL);
	if (ret) {
		kfree(new_table);
		return ERR_PTR(-ENOMEM);
	}

	new_sg = new_table->sgl;
	new_table->nents = 0;

	for_each_sg(table->sgl, sg, table->orig_nents, i) {
		if (!found_start) {
			sg_offset += sg->length;
			if (sg_offset <= offset)
				continue;
			found_start = 1;
			sg_len = len + sg->length - (sg_offset - offset);
		}

		if (contig_size >= sg_len)
			break;

		memcpy(new_sg, sg, sizeof(*sg));
		contig_size += sg->length;
		new_sg = sg_next(new_sg);
		new_table->nents++;
	}

	return new_table;
}

/* source copy to dest, no memory alloc */
static int copy_sg_table(struct sg_table *source, struct sg_table *dest)
{
	int i;
	struct scatterlist *sgl, *dest_sgl;

	if (source->orig_nents != dest->orig_nents) {
		pr_info("nents not match %d-%d\n",
			source->orig_nents, dest->orig_nents);

		return -EINVAL;
	}

	/* copy mapped nents */
	dest->nents = source->nents;

	dest_sgl = dest->sgl;
	for_each_sg(source->sgl, sgl, source->orig_nents, i) {
		if (!dest_sgl || !sgl) {
			pr_info("%s error: dest_sgl or sgl is null\n", __func__);
			break;
		}

		memcpy(dest_sgl, sgl, sizeof(*sgl));
		dest_sgl = sg_next(dest_sgl);
	}

	return 0;
};

/*
 * must check domain info before call fill_buffer_info
 * @Return 0: pass
 */
static int fill_buffer_info(struct system_heap_buffer *buffer,
			    struct sg_table *table,
			    struct dma_buf_attachment *a,
			    enum dma_data_direction dir,
			    u64 tab_id, unsigned int dom_id)
{
	struct iommu_fwspec *fwspec = dev_iommu_fwspec_get(a->dev);
	struct sg_table *new_table = NULL;
	struct iova_cache_data *cache_data;
	bool coherent = dev_is_dma_coherent(a->dev);
	int ret = 0;

	/*
	 * devices without iommus attribute,
	 * use common flow, skip set buf_info
	 */
	if (!smmu_v3_enable &&
	   (!fwspec || tab_id >= MTK_M4U_TAB_NR_MAX ||
	    dom_id >= MTK_M4U_DOM_NR_MAX))
		return 0;

	/* smmu only suuport one domain */
	if (smmu_v3_enable && !fwspec)
		return 0;

	cache_data = get_iova_cache(buffer, tab_id, coherent, dir);
	if (cache_data != NULL && cache_data->mapped[dom_id]) {
		struct device *dev = cache_data->dev_info[dom_id].dev;

		pr_info("%s already mapped for dev:%s, tab_id:%llu, dom_id:%u",
			__func__, dev_name(dev), tab_id, dom_id);
		return -EINVAL;
	}

	new_table = kzalloc(sizeof(*new_table), GFP_KERNEL);
	if (!new_table)
		return -ENOMEM;

	ret = sg_alloc_table(new_table, table->orig_nents, GFP_KERNEL);
	if (ret) {
		pr_info("%s err: sg_alloc_table failed\n", __func__);
		kfree(new_table);
		return -ENOMEM;
	}

	ret = copy_sg_table(table, new_table);
	if (ret) {
		kfree(new_table);
		return ret;
	}

	if (!cache_data) {
		cache_data = kzalloc(sizeof(*cache_data), GFP_KERNEL);
		if (!cache_data) {
			kfree(new_table);
			return -ENOMEM;
		}
		cache_data->tab_id = tab_id;
		cache_data->coherent = coherent;
		cache_data->direction = dir;
		list_add(&cache_data->iova_caches, &buffer->iova_caches);
	}

	cache_data->mapped_table[dom_id] = new_table;
	cache_data->mapped[dom_id] = true;
	cache_data->dev_info[dom_id].dev = a->dev;
	cache_data->dev_info[dom_id].direction = dir;
	/* TODO: check map_attrs affect??? */
	cache_data->dev_info[dom_id].map_attrs = a->dma_map_attrs;

	return 0;
}

static void mtk_query_smmu_dma_ops(struct device *dev)
{
	if (likely(!smmu_v3_enable || smmu_dma_ops))
		return;

	if (dev && get_smmu_device(dev) && dev->dma_ops)
		smmu_dma_ops = dev->dma_ops;
}

static bool is_cache_sync_dev(struct device *dev)
{
	if (dev && !dev_is_dma_coherent(dev) &&
	    (!dev->dma_ops || (dev->dma_ops == smmu_dma_ops)))
		return true;

	return false;
}

static int dma_coherent_check(struct dma_buf *dmabuf, struct device *dev, bool uncached)
{
#if IS_ENABLED(CONFIG_MTK_IOMMU_DEBUG)
	if (dev && dev_is_dma_coherent(dev) && uncached) {
		pr_info("%s fail, coherent dev:%s use uncached buffer!",
			__func__, dev_name(dev));
		return -EINVAL;
	}
#endif

	if (dev && !dev_is_dma_coherent(dev) && is_coherent_heap_dmabuf(dmabuf)) {
		pr_info_ratelimited("%s fail, non-coherent dev:%s use coherent dmabuf\n",
				    __func__, dev_name(dev));
		return -EINVAL;
	}

	return 0;
}

#define RUN_TIMEOUT_NS		(2000000ULL) /* 2ms */

static void run_timeout_count(u64 start, u64 end)
{
	if (end - start > RUN_TIMEOUT_NS)
		mtk_dmabuf_inc_sync_timeout_cnt();
}

static unsigned int buffer_calc_frag_ratio(struct system_heap_buffer *buffer)
{
	struct sg_table *table = &buffer->sg_table;
	unsigned long size;

	if (buffer->len < PAGE_SIZE)
		size = PAGE_SIZE;
	else
		size = buffer->len;

	return (table->nents * 100) / (size / PAGE_SIZE);
}

#define CACHE_SYNC_START(record_enable, sync_start) do { \
	record_enable = mtk_dmabuf_sync_timeout_record_enable(); \
	if (record_enable) { \
		sync_start = sched_clock(); \
	} \
} while (0)

#define CACHE_SYNC_END(record_enable, sync_start, sync_end) do { \
	if (record_enable) { \
		sync_end = sched_clock(); \
		run_timeout_count(sync_start, sync_end); \
	} \
} while (0)

#define CACHE_SYNC_TRACE_START(record_enable, sync_start) do { \
	DMABUF_TRACE_LOW_BEGIN("dmabuf_cache_sync"); \
	CACHE_SYNC_START(record_enable, sync_start); \
} while (0)

#define CACHE_SYNC_TRACE_END(record_enable, sync_start, sync_end) do { \
	CACHE_SYNC_END(record_enable, sync_start, sync_end); \
	DMABUF_TRACE_LOW_END(); \
} while (0)

static int system_heap_attach(struct dma_buf *dmabuf,
			      struct dma_buf_attachment *attachment)
{
	struct system_heap_buffer *buffer = dmabuf->priv;
	struct dma_heap_attachment *a;
	u64 tm1, tm2, tm_mid;
	int ret;

	ret = dma_coherent_check(dmabuf, attachment->dev, buffer->uncached);
	if (ret)
		return ret;

	tm1 = sched_clock();
	DMABUF_TRACE_BEGIN("%s(%lu,%u)", __func__, buffer->len, buffer->sg_table.nents);
	a = kzalloc(sizeof(*a), GFP_KERNEL);
	if (!a) {
		DMABUF_TRACE_END();
		return -ENOMEM;
	}

	DMABUF_TRACE_BEGIN("dup_sg_table");
	ret = dup_sg_table(&buffer->sg_table, &a->table);
	DMABUF_TRACE_END();
	if (ret) {
		kfree(a);
		DMABUF_TRACE_END();
		return ret;
	}

	tm_mid = sched_clock();
	dmabuf_name_check(dmabuf, attachment->dev);
	mtk_query_smmu_dma_ops(attachment->dev);

	a->dev = attachment->dev;
	INIT_LIST_HEAD(&a->list);
	a->mapped = false;
	a->uncached = buffer->uncached;
	a->ssid = SMMU_NO_SSID;
	attachment->priv = a;

	mutex_lock(&buffer->lock);
	list_add(&a->list, &buffer->attachments);
	mutex_unlock(&buffer->lock);

	tm2 = sched_clock();
	if (tm2 - tm1 > RUN_TIMEOUT_TO_LOG)
		pr_info("dmabuf-time-attach:%llums,%llums,size:%lu,nent:%u\n",
			(tm2 - tm1)/1000000, (tm_mid - tm1)/1000000,
			buffer->len, buffer->sg_table.nents);

	DMABUF_TRACE_END();
	return 0;
}

static void system_heap_detach(struct dma_buf *dmabuf,
			       struct dma_buf_attachment *attachment)
{
	struct system_heap_buffer *buffer = dmabuf->priv;
	struct dma_heap_attachment *a = attachment->priv;

	mutex_lock(&buffer->lock);
	list_del(&a->list);
	mutex_unlock(&buffer->lock);

	sg_free_table(&a->table);
	kfree(a);
}

static struct sg_table *mtk_mm_heap_map_dma_buf(struct dma_buf_attachment *attachment,
						enum dma_data_direction direction)
{
	static DEFINE_RATELIMIT_STATE(dump_rs, MAP_FAILED_DUMP_RS_INTERVAL,
				      MAP_FAILED_DUMP_RS_BURST);
	struct dma_heap_attachment *a = attachment->priv;
	struct sg_table *table = &a->table;
	int attr = attachment->dma_map_attrs;
	struct iova_cache_data *cache_data;
	u64 tm1, tm2, tm_mid;
	u64 sync_start, sync_end;
	bool record_enable;
	int ret;

	struct iommu_fwspec *fwspec = dev_iommu_fwspec_get(attachment->dev);
	unsigned int dom_id = 0;
	u64 tab_id = 0;
	struct system_heap_buffer *buffer = attachment->dmabuf->priv;
	bool coherent = dev_is_dma_coherent(attachment->dev);
	u32 ssid = a->ssid;

	if (a->uncached)
		attr |= DMA_ATTR_SKIP_CPU_SYNC;

	tm1 = sched_clock();
	DMABUF_TRACE_BEGIN("%s(%lu,%u,%d,%u-%u-%u)", __func__, buffer->len, buffer->sg_table.nents,
			   !!buffer->uncached, buffer->orders_num[0], buffer->orders_num[1],
			   buffer->orders_num[2]);
	dmabuf_log_map(attachment->dmabuf);
	mutex_lock(&buffer->map_lock);

	if (fwspec && !smmu_v3_enable) {
		dom_id = MTK_M4U_TO_DOM(fwspec->ids[0]);
		tab_id = MTK_M4U_TO_TAB(fwspec->ids[0]);
		cache_data = get_iova_cache(buffer, tab_id, coherent, direction);
	} else if (fwspec && smmu_v3_enable) {
		tab_id = get_smmu_tab_id_for_dev_ssid(attachment->dev, ssid);
		cache_data = get_iova_cache(buffer, tab_id, coherent, direction);
		dom_id = 0;
	}

	/* device with iommus attribute AND mapped before */
	if (fwspec && cache_data != NULL && cache_data->mapped[dom_id]) {
		/* mapped before, return saved table */
		ret = copy_sg_table(cache_data->mapped_table[dom_id], table);

		mutex_unlock(&buffer->map_lock);
		tm_mid = sched_clock();
		if (ret) {
			DMABUF_TRACE_END();
			return ERR_PTR(-EINVAL);
		}

		a->mapped = true;

		if (!(attr & DMA_ATTR_SKIP_CPU_SYNC)) {
			CACHE_SYNC_START(record_enable, sync_start);
			dma_sync_sgtable_for_device(attachment->dev, table, direction);
			CACHE_SYNC_END(record_enable, sync_start, sync_end);
		}

		tm2 = sched_clock();
		if (tm2 - tm1 > RUN_TIMEOUT_TO_LOG)
			pr_info("dmabuf-time-map cache:%llums,%llums,size:%lu,nent:%u\n",
				(tm2 - tm1)/1000000, (tm2 - tm_mid)/1000000,
				buffer->len, buffer->sg_table.nents);
		DMABUF_TRACE_END();
		return table;
	}

	/* first map OR device without iommus attribute */
	if (!(attr & DMA_ATTR_SKIP_CPU_SYNC))
		CACHE_SYNC_START(record_enable, sync_start);
	ret = iommu_dma_map_sgtable(attachment->dev, table, direction, attr, ssid);
	if (!(attr & DMA_ATTR_SKIP_CPU_SYNC))
		CACHE_SYNC_END(record_enable, sync_start, sync_end);
	if (ret) {
		pr_info("%s map fail tab:%llu, dom:%d, dev:%s\n",
			__func__, tab_id, dom_id, dev_name(attachment->dev));
		mutex_unlock(&buffer->map_lock);

#if IS_ENABLED(CONFIG_MTK_IOMMU_DEBUG)
		if (dma_buf_map_fail_cb_info.cb)
			dma_buf_map_fail_cb_info.cb(dma_buf_map_fail_cb_info.cb_data);
#endif

		DMABUF_TRACE_END("%s(fail)", __func__);
		if (!__ratelimit(&dump_rs))
			return ERR_PTR(-ENOMEM);

		if (dmabuf_rbtree_dump_by_domain)
			dmabuf_rbtree_dump_by_domain(tab_id, dom_id);

		return ERR_PTR(-ENOMEM);
	}

	tm_mid = sched_clock();
	DMABUF_TRACE_BEGIN("fill_buffer_info");
	ret = fill_buffer_info(buffer, table,
			       attachment, direction, tab_id, dom_id);
	DMABUF_TRACE_END();
	if (ret) {
		mutex_unlock(&buffer->map_lock);
		DMABUF_TRACE_END();
		return ERR_PTR(ret);
	}
	mutex_unlock(&buffer->map_lock);
	a->mapped = true;

	tm2 = sched_clock();
	if (tm2 - tm1 > RUN_TIMEOUT_TO_LOG)
		pr_info("dmabuf-time-map:%llums,%llums,size:%lu,nent:%u\n",
			(tm2 - tm1)/1000000, (tm2 - tm_mid)/1000000,
			buffer->len, buffer->sg_table.nents);
	DMABUF_TRACE_END();
	return table;
}

static struct sg_table *system_heap_map_dma_buf(struct dma_buf_attachment *attachment,
						enum dma_data_direction direction)
{
	struct dma_heap_attachment *a = attachment->priv;
	struct sg_table *table = &a->table;
	int attr = attachment->dma_map_attrs;
	struct system_heap_buffer *buffer = attachment->dmabuf->priv;
	u64 sync_start, sync_end;
	bool record_enable;
	int ret;

	if (a->uncached)
		attr |= DMA_ATTR_SKIP_CPU_SYNC;

	DMABUF_TRACE_BEGIN("%s(%lu,%u,%d,%u-%u-%u)",
			   __func__, buffer->len, buffer->sg_table.nents,!!buffer->uncached,
			   buffer->orders_num[0], buffer->orders_num[1], buffer->orders_num[2]);
	if (!(attr & DMA_ATTR_SKIP_CPU_SYNC))
		CACHE_SYNC_START(record_enable, sync_start);
	ret = iommu_dma_map_sgtable(attachment->dev, table, direction, attr, a->ssid);
	if (!(attr & DMA_ATTR_SKIP_CPU_SYNC))
		CACHE_SYNC_END(record_enable, sync_start, sync_end);
	if (ret) {
		DMABUF_TRACE_END();
		return ERR_PTR(ret);
	}

	if (a->uncached && needs_swiotlb_bounce(attachment->dev, table)) {
		pr_err("Cannot map uncached system heap buffer for %s, as it requires SWIOTLB",
			dev_name(attachment->dev));
		dma_unmap_sgtable(attachment->dev, table, direction, attr);
		DMABUF_TRACE_END();
		return ERR_PTR(-EINVAL);
	}

	a->mapped = true;
	DMABUF_TRACE_END();
	return table;
}

static void system_heap_unmap_dma_buf(struct dma_buf_attachment *attachment,
				      struct sg_table *table,
				      enum dma_data_direction direction)
{
	struct dma_heap_attachment *a = attachment->priv;
	int attr = attachment->dma_map_attrs;
	struct iommu_fwspec *fwspec = dev_iommu_fwspec_get(attachment->dev);
	struct dma_buf *buf = attachment->dmabuf;
	struct system_heap_buffer *buffer = buf->priv;
	u64 sync_start, sync_end;
	bool record_enable;

	DMABUF_TRACE_LOW_BEGIN("%s(%lu,%u,%u-%u-%u)", __func__, buffer->len, buffer->sg_table.nents,
			       buffer->orders_num[0], buffer->orders_num[1], buffer->orders_num[2]);
	if (a->uncached)
		attr |= DMA_ATTR_SKIP_CPU_SYNC;
	a->mapped = false;

	/*
	 * mtk_mm heap: for devices with iommus attribute,
	 * unmap iova when release dma-buf.
	 * system heap: unmap it every time
	 */
	if (is_mtk_mm_heap_dmabuf(buf) && fwspec) {
		if (!(attr & DMA_ATTR_SKIP_CPU_SYNC)) {
			CACHE_SYNC_START(record_enable, sync_start);
			dma_sync_sgtable_for_cpu(attachment->dev, table, direction);
			CACHE_SYNC_END(record_enable, sync_start, sync_end);
		}
		DMABUF_TRACE_LOW_END();
		return;
	}

	if (!(attr & DMA_ATTR_SKIP_CPU_SYNC))
		CACHE_SYNC_START(record_enable, sync_start);
	iommu_dma_unmap_sgtable(attachment->dev, table, direction, attr, a->ssid);
	if (!(attr & DMA_ATTR_SKIP_CPU_SYNC))
		CACHE_SYNC_END(record_enable, sync_start, sync_end);
	DMABUF_TRACE_LOW_END();
}

static int system_heap_dma_buf_begin_cpu_access(struct dma_buf *dmabuf,
						enum dma_data_direction direction)
{
	struct system_heap_buffer *buffer = dmabuf->priv;
	struct dma_heap_attachment *a;
	bool synced = false;
	u64 sync_start, sync_end;
	bool record_enable;

	DMABUF_TRACE_LOW_BEGIN("%s(%lu,%u,%u-%u-%u)", __func__, buffer->len, buffer->sg_table.nents,
			       buffer->orders_num[0], buffer->orders_num[1], buffer->orders_num[2]);
	mutex_lock(&buffer->lock);

	if (buffer->vmap_cnt)
		invalidate_kernel_vmap_range(buffer->vaddr, buffer->len);

	if (!buffer->uncached) {
		list_for_each_entry(a, &buffer->attachments, list) {
			if (!a->mapped)
				continue;

			if (synced && is_cache_sync_dev(a->dev))
				continue;

			CACHE_SYNC_TRACE_START(record_enable, sync_start);
			dma_sync_sgtable_for_cpu(a->dev, &a->table, direction);
			CACHE_SYNC_TRACE_END(record_enable, sync_start, sync_end);
			if (!synced)
				synced = is_cache_sync_dev(a->dev);
		}
	}
	mutex_unlock(&buffer->lock);
	dmabuf_log_begin_cpu(dmabuf);
	DMABUF_TRACE_LOW_END();

	return 0;
}

static int system_heap_dma_buf_end_cpu_access(struct dma_buf *dmabuf,
					      enum dma_data_direction direction)
{
	struct system_heap_buffer *buffer = dmabuf->priv;
	struct dma_heap_attachment *a;
	bool synced = false;
	u64 sync_start, sync_end;
	bool record_enable;

	DMABUF_TRACE_LOW_BEGIN("%s(%lu,%u,%u-%u-%u)", __func__, buffer->len, buffer->sg_table.nents,
			       buffer->orders_num[0], buffer->orders_num[1], buffer->orders_num[2]);
	mutex_lock(&buffer->lock);

	if (buffer->vmap_cnt)
		flush_kernel_vmap_range(buffer->vaddr, buffer->len);

	if (!buffer->uncached) {
		list_for_each_entry(a, &buffer->attachments, list) {
			if (!a->mapped)
				continue;

			if (synced && is_cache_sync_dev(a->dev))
				continue;

			CACHE_SYNC_TRACE_START(record_enable, sync_start);
			dma_sync_sgtable_for_device(a->dev, &a->table, direction);
			CACHE_SYNC_TRACE_END(record_enable, sync_start, sync_end);
			if (!synced)
				synced = is_cache_sync_dev(a->dev);
		}
	}
	mutex_unlock(&buffer->lock);
	dmabuf_log_end_cpu(dmabuf);
	DMABUF_TRACE_LOW_END();

	return 0;
}

static int mtk_slc_dma_buf_end_cpu_access(struct dma_buf *dmabuf,
					      enum dma_data_direction direction)
{
	//pr_info("%s slc_callback 0x%lx\n", __func__, (unsigned long)slc_callback);
	if (slc_callback)
		slc_callback(dmabuf);

	return 0;
}

static int system_heap_mmap(struct dma_buf *dmabuf, struct vm_area_struct *vma)
{
	struct system_heap_buffer *buffer = dmabuf->priv;
	struct sg_table *table = &buffer->sg_table;
	unsigned long addr = vma->vm_start;
	struct sg_page_iter piter;
	int ret;

	if (buffer->uncached)
		vma->vm_page_prot = pgprot_writecombine(vma->vm_page_prot);

	for_each_sgtable_page(table, &piter, vma->vm_pgoff) {
		struct page *page = sg_page_iter_page(&piter);

		ret = remap_pfn_range(vma, addr, page_to_pfn(page), PAGE_SIZE,
				      vma->vm_page_prot);
		if (ret) {
			pr_info("%s-%d error: %d\n", __func__, __LINE__, ret);
			return ret;
		}
		addr += PAGE_SIZE;
		if (addr >= vma->vm_end)
			return 0;
	}
	return 0;
}

static int mtk_mm_heap_mmap(struct dma_buf *dmabuf, struct vm_area_struct *vma)
{
	struct system_heap_buffer *buffer = dmabuf->priv;
	struct sg_table *table = &buffer->sg_table;
	unsigned long addr = vma->vm_start;
	unsigned long offset = vma->vm_pgoff * PAGE_SIZE;
	struct scatterlist *sg;
	unsigned int i;
	int ret;

	if (buffer->uncached)
		vma->vm_page_prot = pgprot_writecombine(vma->vm_page_prot);

	for_each_sg(table->sgl, sg, table->nents, i) {
		struct page *page;
		unsigned long remainder = vma->vm_end - addr;
		unsigned long len;

		if (!sg) {
			pr_info("%s error: sg is null\n", __func__);
			break;
		}
		page = sg_page(sg);
		len = sg->length;

		if (offset >= sg->length) {
			offset -= sg->length;
			continue;
		} else if (offset) {
			page += offset / PAGE_SIZE;
			len = sg->length - offset;
			offset = 0;
		}
		len = min(len, remainder);
		ret = remap_pfn_range(vma, addr, page_to_pfn(page), len,
				      vma->vm_page_prot);
		if (ret) {
			pr_info("%s-%d error: %d\n", __func__, __LINE__, ret);
			return ret;
		}
		addr += len;
		if (addr >= vma->vm_end)
			break;
	}
	dmabuf_log_mmap(dmabuf);

	return 0;
}

static void *system_heap_do_vmap(struct system_heap_buffer *buffer)
{
	struct sg_table *table = &buffer->sg_table;
	struct page **pages = NULL;
	int npages = 0;
	struct page **tmp = pages;
	struct sg_page_iter piter;
	pgprot_t pgprot = PAGE_KERNEL;
	void *vaddr;

	/*
	 * in 32bit project compile the arithmetic division, the "/" will
	 * cause the __aeabi_uldivmod error.
	 *
	 * use DO_DMA_BUFFER_COMMON_DIV and DO_DMA_BUFFER_COMMON_MOD to
	 * intead "/".
	 *
	 * original code is
	 * int npages = PAGE_ALIGN(buffer->len) / PAGE_SIZE;
	 */
	npages = DO_DMA_BUFFER_COMMON_DIV(PAGE_ALIGN(buffer->len), PAGE_SIZE);

	pages = vmalloc(sizeof(struct page *) * npages);
	tmp = pages;

	if (!pages) {
		pr_info("%s vmalloc %d pages fail!", __func__, npages);
		return ERR_PTR(-ENOMEM);
	}

	if (buffer->uncached)
		pgprot = pgprot_writecombine(PAGE_KERNEL);

	for_each_sgtable_page(table, &piter, 0) {
		WARN_ON(tmp - pages >= npages);
		*tmp++ = sg_page_iter_page(&piter);
	}

	vaddr = vmap(pages, npages, VM_MAP, pgprot);
	vfree(pages);

	if (!vaddr) {
		pr_info("%s vmap %d pages fail!", __func__, npages);
		return ERR_PTR(-ENOMEM);
	}

	return vaddr;
}

static int system_heap_vmap(struct dma_buf *dmabuf, struct iosys_map *map)
{
	struct system_heap_buffer *buffer = dmabuf->priv;
	void *vaddr;
	int ret = 0;

	mutex_lock(&buffer->lock);
	if (buffer->vmap_cnt) {
		buffer->vmap_cnt++;
		iosys_map_set_vaddr(map, buffer->vaddr);
		goto out;
	}

	vaddr = system_heap_do_vmap(buffer);
	if (IS_ERR(vaddr)) {
		ret = PTR_ERR(vaddr);
		goto out;
	}

	buffer->vaddr = vaddr;
	buffer->vmap_cnt++;
	iosys_map_set_vaddr(map, buffer->vaddr);
out:
	mutex_unlock(&buffer->lock);

	return ret;
}

static void system_heap_vunmap(struct dma_buf *dmabuf, struct iosys_map *map)
{
	struct system_heap_buffer *buffer = dmabuf->priv;

	mutex_lock(&buffer->lock);
	if (!--buffer->vmap_cnt) {
		vunmap(buffer->vaddr);
		buffer->vaddr = NULL;
	}
	mutex_unlock(&buffer->lock);
	iosys_map_clear(map);
}

static int system_heap_zero_buffer(struct system_heap_buffer *buffer)
{
	struct sg_table *sgt = &buffer->sg_table;
	struct sg_page_iter piter;
	struct page *p;
	void *vaddr;
	int ret = 0;

	for_each_sgtable_page(sgt, &piter, 0) {
		p = sg_page_iter_page(&piter);
		vaddr = kmap_local_page(p);
		memset(vaddr, 0, PAGE_SIZE);
		kunmap_local(vaddr);
	}

	return ret;
}

static void dma_buf_refill_page_pool(struct mtk_dmabuf_page_pool *pool)
{
	if (pool && pool->refill_kthread && !pool->refilling && pool->need_refill &&
	    pool->need_refill(pool))
		wake_up_process(pool->refill_kthread);
}

static void dma_buf_recycle_page_pool(struct mtk_dmabuf_page_pool *pool)
{
	if (pool && pool->refill_kthread && !pool->recycling && pool->need_recycle &&
	    pool->need_recycle(pool))
		wake_up_process(pool->refill_kthread);
}

void dma_buf_flush_page(struct device *dev, struct page *page)
{
	dma_addr_t dma_addr;
	unsigned long size;

	size = page_size(page);
	dma_addr = dma_map_page_attrs(dev, page, 0, size, DMA_BIDIRECTIONAL, 0);
	dma_unmap_page_attrs(dev, dma_addr, size, DMA_BIDIRECTIONAL, DMA_ATTR_SKIP_CPU_SYNC);
}
EXPORT_SYMBOL_GPL(dma_buf_flush_page);

static void system_heap_buf_free(struct mtk_deferred_freelist_item *item,
				 enum mtk_df_reason reason)
{
	struct mtk_dmabuf_page_pool *uncached_pool;
	struct mtk_dmabuf_page_pool **page_pools;
	struct mtk_heap_priv_info *heap_priv;
	struct system_heap_buffer *buffer;
	struct sg_table *table;
	struct scatterlist *sg;
	int i, j;

	buffer = container_of(item, struct system_heap_buffer, deferred_free);
	heap_priv = dma_heap_get_drvdata(buffer->heap);
	page_pools = heap_priv ? heap_priv->page_pools : NULL;
	uncached_pool = heap_priv ? heap_priv->uncached_pool : NULL;
	DMABUF_TRACE_LOW_BEGIN("%s(0x%llx,%lu,%u)", __func__, (u64)buffer & 0xFFFFFF,
			       buffer->len, buffer->sg_table.nents);

	/* Zero the buffer pages before adding back to the pool */
	if (reason == MTK_DF_NORMAL)
		if (system_heap_zero_buffer(buffer))
			reason = MTK_DF_UNDER_PRESSURE; // On failure, just free

	table = &buffer->sg_table;
	for_each_sgtable_sg(table, sg, i) {
		struct page *page;

		if (!sg) {
			pr_info("%s error: sg is null\n", __func__);
			break;
		}
		page = sg_page(sg);

		if (reason == MTK_DF_UNDER_PRESSURE || !page_pools) {
			__free_pages(page, compound_order(page));
		} else {
			for (j = 0; j < NUM_ORDERS; j++) {
				if (compound_order(page) == orders[j])
					break;
			}

			if (j < NUM_ORDERS) {
				if (uncached_pool && compound_order(page) == 0) {
					dma_buf_flush_page(dma_heap_get_dev(buffer->heap), page);
					mtk_dmabuf_page_pool_free(uncached_pool, page);
				} else {
					mtk_dmabuf_page_pool_free(page_pools[j], page);
				}
			} else {
				pr_info("%s error order:%u\n", __func__, compound_order(page));
			}
		}
	}

	if (page_pools)
		dma_buf_recycle_page_pool(page_pools[0]);

	sg_free_table(table);
	kfree(buffer);
	DMABUF_TRACE_LOW_END();
}

static void mtk_mm_heap_dma_buf_release(struct dma_buf *dmabuf)
{
	struct system_heap_buffer *buffer = dmabuf->priv;
	int npages = 0;
	unsigned long buf_len = buffer->len;
	struct iova_cache_data *cache_data, *temp_data;
	struct mtk_heap_dev_info dev_info;
	struct sg_table *table;
	unsigned long attrs;
	u32 ssid = SMMU_NO_SSID;
	int k;
	atomic64_t *total_bytes_ptr = get_total_bytes_ptr(buffer->heap);

	DMABUF_TRACE_LOW_BEGIN("%s(0x%llx,%lu,%u,%u-%u-%u)", __func__, (u64)buffer & 0xFFFFFF,
			       buffer->len, buffer->sg_table.nents,buffer->orders_num[0],
			       buffer->orders_num[1], buffer->orders_num[2]);
	/*
	 * in 32bit project compile the arithmetic division, the "/" will
	 * cause the __aeabi_uldivmod error.
	 *
	 * use DO_DMA_BUFFER_COMMON_DIV and DO_DMA_BUFFER_COMMON_MOD to
	 * intead "/".
	 *
	 * original code is
	 * int npages = PAGE_ALIGN(buffer->len) / PAGE_SIZE;
	 */
	npages = DO_DMA_BUFFER_COMMON_DIV(PAGE_ALIGN(buffer->len), PAGE_SIZE);

	spin_lock(&dmabuf->name_lock);
	pr_debug("%s: inode:%lu, size:%lu, name:%s\n", __func__,
		 file_inode(dmabuf->file)->i_ino, buffer->len,
		 dmabuf->name?:"NULL");
	spin_unlock(&dmabuf->name_lock);

	dmabuf_release_check(dmabuf);

	/* unmap all domains' iova */
	list_for_each_entry_safe(cache_data, temp_data, &buffer->iova_caches, iova_caches) {
		for (k = 0; k < MTK_M4U_DOM_NR_MAX; k++) {
			table = cache_data->mapped_table[k];
			dev_info = cache_data->dev_info[k];
			attrs = dev_info.map_attrs;

			if (buffer->uncached)
				attrs |= DMA_ATTR_SKIP_CPU_SYNC;

			if (!cache_data->mapped[k])
				continue;

			if (smmu_v3_enable)
				ssid = smmu_tab_id_to_ssid(cache_data->tab_id);

			DMABUF_TRACE_LOW_BEGIN("iommu_dma_unmap_sgtable");
			iommu_dma_unmap_sgtable(dev_info.dev, table,
						dev_info.direction,
						attrs, ssid);
			DMABUF_TRACE_LOW_END();
			cache_data->mapped[k] = false;
			sg_free_table(table);
			kfree(table);
		}
		list_del(&cache_data->iova_caches);
		kfree(cache_data);
	}

	/* free buffer memory */
	mtk_deferred_free(&buffer->deferred_free, system_heap_buf_free, npages);

	if (atomic64_sub_return(buf_len, &dma_heap_normal_total) < 0) {
		pr_info("warn: %s, total memory underflow, 0x%llx!!, reset as 0\n",
			__func__, atomic64_read(&dma_heap_normal_total));
		atomic64_set(&dma_heap_normal_total, 0);
	}

	if (total_bytes_ptr && atomic64_sub_return(buf_len, total_bytes_ptr) < 0) {
		pr_info("warn: %s, total memory underflow, 0x%llx!!, reset as 0\n",
			__func__, atomic64_read(total_bytes_ptr));
		atomic64_set(total_bytes_ptr, 0);
	}

	DMABUF_TRACE_LOW_END();
}

static void system_heap_dma_buf_release(struct dma_buf *dmabuf)
{
	struct system_heap_buffer *buffer = dmabuf->priv;
	struct mtk_dmabuf_page_pool **page_pools;
	struct mtk_heap_priv_info *heap_priv;
	unsigned long buf_len = buffer->len;
	struct sg_table *table;
	struct scatterlist *sg;
	int i, j;
	atomic64_t *total_bytes_ptr = get_total_bytes_ptr(buffer->heap);

	DMABUF_TRACE_LOW_BEGIN("%s(0x%llx,%lu,%u,%u-%u-%u)", __func__, (u64)buffer & 0xFFFFFF,
			       buffer->len, buffer->sg_table.nents,buffer->orders_num[0],
			       buffer->orders_num[1], buffer->orders_num[2]);
	dmabuf_release_check(dmabuf);

	heap_priv = dma_heap_get_drvdata(buffer->heap);
	page_pools = heap_priv ? heap_priv->page_pools : NULL;

	/* Zero the buffer pages before adding back to the pool */
	system_heap_zero_buffer(buffer);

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
		if (j < NUM_ORDERS) {
			if (page_pools)
				mtk_dmabuf_page_pool_free(page_pools[j], page);
			else
				__free_pages(page, compound_order(page));
		} else {
			pr_info("%s error: order %u\n", __func__, compound_order(page));
		}
	}
	sg_free_table(table);
	kfree(buffer);

	if (atomic64_sub_return(buf_len, &dma_heap_normal_total) < 0) {
		pr_info("warn: %s, total memory underflow, 0x%llx!!, reset as 0\n",
			__func__, atomic64_read(&dma_heap_normal_total));
		atomic64_set(&dma_heap_normal_total, 0);
	}
	
	if (total_bytes_ptr && atomic64_sub_return(buf_len, total_bytes_ptr) < 0) {
		pr_info("warn: %s, total memory underflow, 0x%llx!!, reset as 0\n",
			__func__, atomic64_read(total_bytes_ptr));
		atomic64_set(total_bytes_ptr, 0);
	}

	DMABUF_TRACE_LOW_END();
}

static int system_heap_dma_buf_get_flags(struct dma_buf *dmabuf, unsigned long *flags)
{
	struct system_heap_buffer *buffer = dmabuf->priv;

	*flags = buffer->uncached;

	return 0;
}

static int dmabuf_check_user_args(unsigned int offset, unsigned int len,
					unsigned long buf_len)
{
	if (!len || len > buf_len || offset >= buf_len ||
	    offset + len > buf_len)
		return -EINVAL;

	return 0;
}

static int mtk_mm_heap_dma_buf_begin_cpu_access_partial(struct dma_buf *dmabuf,
					enum dma_data_direction direction,
					unsigned int offset, unsigned int len)
{
	struct system_heap_buffer *buffer = dmabuf->priv;
	struct dma_heap_attachment *a;
	struct sg_table *sgt_tmp;
	bool synced = false;
	u64 sync_start, sync_end;
	bool record_enable;
	int ret;

	DMABUF_TRACE_LOW_BEGIN("%s(%lu,%u,%u-%u-%u)", __func__, buffer->len, buffer->sg_table.nents,
			       buffer->orders_num[0], buffer->orders_num[1], buffer->orders_num[2]);
	mutex_lock(&buffer->lock);

	ret = dmabuf_check_user_args(offset, len, buffer->len);
	if (ret) {
		pr_err("%s: invalid args, off:0x%x, len:0x%x, buf_len:0x%lx\n",
		       __func__, offset, len, buffer->len);
		mutex_unlock(&buffer->lock);
		DMABUF_TRACE_LOW_END();
		return ret;
	}

	if (buffer->vmap_cnt)
		invalidate_kernel_vmap_range(buffer->vaddr + offset, len);


	if (!buffer->uncached) {
		list_for_each_entry(a, &buffer->attachments, list) {
			if (!a->mapped)
				continue;

			if (synced && is_cache_sync_dev(a->dev))
				continue;

			sgt_tmp = dup_sg_table_by_range(&a->table, offset, len);
			if (IS_ERR(sgt_tmp)) {
				pr_err("%s: dup sg_table failed!\n", __func__);
				mutex_unlock(&buffer->lock);
				return -ENOMEM;
			}

			CACHE_SYNC_TRACE_START(record_enable, sync_start);
			dma_sync_sg_for_cpu(a->dev, sgt_tmp->sgl,
					    sgt_tmp->nents, direction);
			CACHE_SYNC_TRACE_END(record_enable, sync_start, sync_end);
			if (!synced)
				synced = is_cache_sync_dev(a->dev);

			sg_free_table(sgt_tmp);
			kfree(sgt_tmp);
		}
	}

	mutex_unlock(&buffer->lock);
	dmabuf_log_begin_cpu_partial(dmabuf, len);
	DMABUF_TRACE_LOW_END();

	return 0;
}

static int mtk_mm_heap_dma_buf_end_cpu_access_partial(struct dma_buf *dmabuf,
					enum dma_data_direction direction,
					unsigned int offset, unsigned int len)
{
	struct system_heap_buffer *buffer = dmabuf->priv;
	struct dma_heap_attachment *a;
	struct sg_table *sgt_tmp;
	bool synced = false;
	u64 sync_start, sync_end;
	bool record_enable;
	int ret;

	DMABUF_TRACE_LOW_BEGIN("%s(%lu,%u,%u-%u-%u)", __func__, buffer->len, buffer->sg_table.nents,
			       buffer->orders_num[0], buffer->orders_num[1], buffer->orders_num[2]);
	mutex_lock(&buffer->lock);

	ret = dmabuf_check_user_args(offset, len, buffer->len);
	if (ret) {
		pr_err("%s: invalid args, off:0x%x, len:0x%x, buf_len:0x%lx\n",
		       __func__, offset, len, buffer->len);
		mutex_unlock(&buffer->lock);
		DMABUF_TRACE_LOW_END();
		return ret;
	}

	if (buffer->vmap_cnt)
		flush_kernel_vmap_range(buffer->vaddr + offset, len);

	if (!buffer->uncached) {
		list_for_each_entry(a, &buffer->attachments, list) {
			if (!a->mapped)
				continue;

			if (synced && is_cache_sync_dev(a->dev))
				continue;

			sgt_tmp = dup_sg_table_by_range(&a->table, offset, len);
			if (IS_ERR(sgt_tmp)) {
				pr_err("%s: dup sg_table failed!\n", __func__);
				mutex_unlock(&buffer->lock);
				return -ENOMEM;
			}

			CACHE_SYNC_TRACE_START(record_enable, sync_start);
			dma_sync_sg_for_device(a->dev, sgt_tmp->sgl,
					       sgt_tmp->nents, direction);
			CACHE_SYNC_TRACE_END(record_enable, sync_start, sync_end);
			if (!synced)
				synced = is_cache_sync_dev(a->dev);

			sg_free_table(sgt_tmp);
			kfree(sgt_tmp);
		}
	}

	mutex_unlock(&buffer->lock);
	dmabuf_log_end_cpu_partial(dmabuf, len);
	DMABUF_TRACE_LOW_END();

	return 0;
}

static const struct dma_buf_ops mtk_mm_heap_buf_ops = {
	/* 1 attachment can only map 1 iova */
	.attach = system_heap_attach,
	.detach = system_heap_detach,
	.map_dma_buf = mtk_mm_heap_map_dma_buf,
	.unmap_dma_buf = system_heap_unmap_dma_buf,
	.begin_cpu_access = system_heap_dma_buf_begin_cpu_access,
	.end_cpu_access = system_heap_dma_buf_end_cpu_access,
	.begin_cpu_access_partial =
			mtk_mm_heap_dma_buf_begin_cpu_access_partial,
	.end_cpu_access_partial = mtk_mm_heap_dma_buf_end_cpu_access_partial,
	.mmap = mtk_mm_heap_mmap,
	.vmap = system_heap_vmap,
	.vunmap = system_heap_vunmap,
	.release = mtk_mm_heap_dma_buf_release,
	.get_flags = system_heap_dma_buf_get_flags,
};

static const struct dma_buf_ops system_heap_buf_ops = {
	/* 1 attachment can only map 1 iova */
	.attach = system_heap_attach,
	.detach = system_heap_detach,
	.map_dma_buf = system_heap_map_dma_buf,
	.unmap_dma_buf = system_heap_unmap_dma_buf,
	.begin_cpu_access = system_heap_dma_buf_begin_cpu_access,
	.end_cpu_access = system_heap_dma_buf_end_cpu_access,
	.mmap = system_heap_mmap,
	.vmap = system_heap_vmap,
	.vunmap = system_heap_vunmap,
	.release = system_heap_dma_buf_release,
	.get_flags = system_heap_dma_buf_get_flags,
};

static const struct dma_buf_ops mtk_slc_heap_buf_ops = {
	/* 1 attachment can only map 1 iova */
	.attach = system_heap_attach,
	.detach = system_heap_detach,
	.map_dma_buf = system_heap_map_dma_buf,
	.unmap_dma_buf = system_heap_unmap_dma_buf,
	.begin_cpu_access = system_heap_dma_buf_begin_cpu_access,
	.end_cpu_access = mtk_slc_dma_buf_end_cpu_access,
	.mmap = system_heap_mmap,
	.vmap = system_heap_vmap,
	.vunmap = system_heap_vunmap,
	.release = system_heap_dma_buf_release,
	.get_flags = system_heap_dma_buf_get_flags,
};

static struct page *alloc_largest_available(unsigned long size,
					    unsigned int max_order,
					    struct mtk_dmabuf_page_pool **page_pools,
					    struct page_alloc_stat *stat)
{
	struct page *page;
	int i;

	for (i = 0; i < NUM_ORDERS; i++) {
		if (size < (PAGE_SIZE << orders[i]))
			continue;
		if (max_order < orders[i])
			continue;

		if (likely(page_pools)) {
			page = mtk_dmabuf_page_pool_alloc_stat(page_pools[i], stat);
			if (!page)
				continue;

			dma_buf_refill_page_pool(page_pools[i]);
		} else {
			page = alloc_pages(order_flags[i], orders[i]);
		}

		return page;
	}
	return NULL;
}

/*
 * allocate_largest_available - alloc pages for mtk_mm-uncached buffer.
 * 1. fetch order(9) page from order9 pool or buddy system
 * 2. fetch order(4) page from order4 pool or buddy system
 * 3. fetch order0 page from uncached pool(u0) which already flush cache
 *    ex: buffer size = 2M + 128K + 32K
 *             fetch_start  fetech_start+fetch_num-1
 *               |           |
 *               |           |
 *  Pages:|9|4|4|u0|u0|u0|u0|u0|0|0|0|
 *
 * 4. fetch order(0) from order0 pool or buddy system
 * 5. when alloc uncached buffer do flush pages later, need skip flush pages which alloc from
 * uncached pool(u0)
 */
static struct page *alloc_largest_available_uncached(unsigned long size,
						     unsigned int max_order, int cursor,
						     struct mtk_dmabuf_page_pool **page_pools,
						     struct mtk_uncached_pool *uncached_pool,
						     struct page_alloc_stat *stat)
{
	struct page *page;
	int i;

	for (i = 0; i < NUM_ORDERS; i++) {
		if (size < (PAGE_SIZE << orders[i]))
			continue;
		if (max_order < orders[i])
			continue;

		if (likely(page_pools)) {
			if (orders[i] == 0 && !uncached_pool->skip_fetch) {
				if (unlikely(max_order))
					uncached_pool->fetch_start = cursor;

				page = mtk_dmabuf_page_pool_fetch_stat(uncached_pool->pool, stat);
				dma_buf_refill_page_pool(uncached_pool->pool);
				if (page) {
					uncached_pool->fetch_num++;

					return page;
				}
				uncached_pool->skip_fetch = true;
			}

			page = mtk_dmabuf_page_pool_alloc_stat(page_pools[i], stat);
			if (!page)
				continue;

			dma_buf_refill_page_pool(page_pools[i]);
		} else {
			page = alloc_pages(order_flags[i], orders[i]);
		}

		return page;
	}
	return NULL;
}

static void dma_buf_cache_sync_fast(struct device *dev, struct sg_table *table,
				    struct mtk_uncached_pool *uncached_pool)
{
	struct scatterlist *sg;
	u64 sync_start, sync_end;
	bool record_enable;
	int i;

	DMABUF_TRACE_BEGIN("dma_buf_flush(%u/%u)", uncached_pool->fetch_num, table->orig_nents);
	CACHE_SYNC_START(record_enable, sync_start);

	if (!uncached_pool->fetch_num) {
		dma_map_sgtable(dev, table, DMA_BIDIRECTIONAL, 0);
		dma_unmap_sgtable(dev, table, DMA_BIDIRECTIONAL, DMA_ATTR_SKIP_CPU_SYNC);
	} else  if (uncached_pool->fetch_num < table->orig_nents) {
		/* fetch_num == table->orig_nents means all pages fetch from uncached pool */
		for_each_sgtable_sg(table, sg, i) {
			if (!sg) {
				pr_info("%s error: sg is null\n", __func__);
				break;
			}
			if (i < uncached_pool->fetch_start ||
			    i >= uncached_pool->fetch_start + uncached_pool->fetch_num)
				dma_buf_flush_page(dev, sg_page(sg));
		}
	}

	CACHE_SYNC_END(record_enable, sync_start, sync_end);
	DMABUF_TRACE_END();
}

static void mbrain_callback(struct system_heap_buffer *buffer,
			    u64 time_allocate, u64 time_cache_sync,
			    unsigned int *order_allocate, unsigned int fetch_order0)
{
	if (mbrain_cb) {
		struct dmabuf_mbrain debug_data = {0};
		struct timespec64 tv = {0};
		unsigned int j;

		ktime_get_real_ts64(&tv);
		debug_data.pid = buffer->pid;
		debug_data.size = buffer->len;
		debug_data.uncached = buffer->uncached;
		debug_data.time_start = (tv.tv_sec*1000) + (tv.tv_nsec/1000000);
		debug_data.allocate_duration = time_allocate/1000;
		debug_data.cache_sync_duration = time_cache_sync/1000;
		debug_data.fetch_order0 = fetch_order0;
		for (j = 0; j < NUM_ORDERS && j < DMABUF_MBRAIN_ORDER; j++) {
			debug_data.order_available[j] = orders[j];
			debug_data.order_allocated[j] = order_allocate[j];
		}
		mbrain_cb(&debug_data);
	}
}

static struct dma_buf *system_heap_do_allocate(struct dma_heap *heap,
					       unsigned long len,
					       u32 fd_flags,
					       u64 heap_flags,
					       bool uncached,
					       const struct dma_buf_ops *ops)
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
	struct mtk_dmabuf_page_pool **page_pools;
	struct mtk_heap_priv_info *heap_priv = dma_heap_get_drvdata(heap);
	struct mtk_uncached_pool uncached_pool = {0};
	unsigned int j;
	u64 tm1, tm2, tm_mid, tm_cache_sync = 0;
	u64 page_alloc_start_time = 0;
	struct page_alloc_stat stat = {0};
	atomic64_t *total_bytes_ptr = get_total_bytes_ptr(heap);

	tm1 = sched_clock();
	DMABUF_TRACE_BEGIN("%s(%s,%lu)", __func__, dma_heap_get_name(heap), len);
	page_pools = heap_priv ? heap_priv->page_pools : NULL;
	uncached_pool.pool = heap_priv ? heap_priv->uncached_pool : NULL;

	/*
	 * in 32bit project compile the arithmetic division, the "/" will
	 * cause the __aeabi_uldivmod error.
	 *
	 * use DO_DMA_BUFFER_COMMON_DIV and DO_DMA_BUFFER_COMMON_MOD to
	 * intead "/".
	 *
	 * original code is
	 * if (len / PAGE_SIZE > totalram_pages()) {
	 */
	if (DO_DMA_BUFFER_COMMON_DIV(len, PAGE_SIZE) > totalram_pages()) {
		pr_info("%s error: len %ld is more than %ld\n",
			__func__, len, totalram_pages() * PAGE_SIZE);
		DMABUF_TRACE_END();
		return ERR_PTR(-ENOMEM);
	}

	buffer = kzalloc(sizeof(*buffer), GFP_KERNEL);
	if (!buffer) {
		DMABUF_TRACE_END();
		return ERR_PTR(-ENOMEM);
	}

	INIT_LIST_HEAD(&buffer->attachments);
	INIT_LIST_HEAD(&buffer->iova_caches);
	mutex_init(&buffer->lock);
	buffer->heap = heap;
	buffer->len = len;
	buffer->uncached = uncached;
	buffer->coherent = (heap_priv ? heap_priv->coherent : false);

	page_alloc_start_time = sched_clock();
	INIT_LIST_HEAD(&pages);
	i = 0;
	while (size_remaining > 0) {
		/*
		 * Avoid trying to allocate memory if the process
		 * has been killed by SIGKILL
		 */
		if (fatal_signal_pending(current)) {
			ret = -EINTR;
			pr_info("%s, %d, %s, current process fatal_signal_pending\n",
				__func__, __LINE__, dma_heap_get_name(heap));
			goto free_buffer;
		}

		if (likely(!uncached_pool.pool))
			page = alloc_largest_available(size_remaining, max_order,
						       page_pools, &stat);
		else
			page = alloc_largest_available_uncached(size_remaining, max_order, i,
								page_pools, &uncached_pool, &stat);
		if (!page) {
			if (fatal_signal_pending(current)) {
				ret = -EINTR;
				pr_info("%s, %d, %s, current process fatal_signal_pending\n",
					__func__, __LINE__, dma_heap_get_name(heap));
			}
			goto free_buffer;
		}

		list_add_tail(&page->lru, &pages);
		size_remaining -= page_size(page);
		max_order = compound_order(page);
		i++;
	}
	stat.total_alloc_time = sched_clock() - page_alloc_start_time;

	for (j = 0; j < NUM_ORDERS; j++)
		buffer->orders_num[j] = stat.order_pages[j];

	table = &buffer->sg_table;
	if (sg_alloc_table(table, i, GFP_KERNEL))
		goto free_buffer;

	tm_mid = sched_clock();
	sg = table->sgl;
	list_for_each_entry_safe(page, tmp_page, &pages, lru) {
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

	/*
	 * in 32bit project compile the arithmetic division, the "/" will
	 * cause the __aeabi_uldivmod error.
	 *
	 * use DO_DMA_BUFFER_COMMON_DIV and DO_DMA_BUFFER_COMMON_MOD to
	 * intead "/".
	 *
	 * original code is
	 * buffer->ts  = sched_clock() / 1000;
	 */
	buffer->ts  = DO_DMA_BUFFER_COMMON_DIV(sched_clock(), 1000);
	buffer->show = system_buf_priv_dump;
	buffer->gid = -1;

	/* create the dmabuf */
	exp_info.exp_name = dma_heap_get_name(heap);
	exp_info.ops = ops;
	exp_info.size = buffer->len;
	exp_info.flags = fd_flags;
	exp_info.priv = buffer;
	DMABUF_TRACE_BEGIN("dma_buf_export(0x%llx,n:%u,[0]=%u:%u/%u [1]=%u:%u/%u "
			   "[2]=%u:%u/%u t=%llu/%llu,frag:%u%%)",
			   (u64)buffer & 0xFFFFFF, buffer->sg_table.nents,
			   stat.order_pages[0], stat.pool_pages[0], stat.alloc_pages[0],
			   stat.order_pages[1], stat.pool_pages[1], stat.alloc_pages[1],
			   stat.order_pages[2], stat.pool_pages[2], stat.alloc_pages[2],
			   stat.alloc_pages_time, stat.total_alloc_time,
			   buffer_calc_frag_ratio(buffer));
	dmabuf = dma_buf_export(&exp_info);
	DMABUF_TRACE_END();
	if (IS_ERR(dmabuf)) {
		ret = PTR_ERR(dmabuf);
		goto free_pages;
	}
	if (unlikely(!dma_buf_file_fops))
		dma_buf_file_fops = dmabuf->file->f_op;

	/*
	 * For uncached buffers, we need to initially flush cpu cache, since
	 * the __GFP_ZERO on the allocation means the zeroing was done by the
	 * cpu and thus it is likely cached. Map (and implicitly flush) and
	 * unmap it now so we don't get corruption later on.
	 */
	if (buffer->uncached) {
		tm_cache_sync = sched_clock();
		dma_buf_cache_sync_fast(dma_heap_get_dev(heap), table, &uncached_pool);
		tm_cache_sync = sched_clock() - tm_cache_sync;
	}

	atomic64_add(dmabuf->size, &dma_heap_normal_total);
	if (total_bytes_ptr)
		atomic64_add(dmabuf->size, total_bytes_ptr);

	tm2 = sched_clock();
	dmabuf_log_allocate(heap, tm2 - tm1, i, len);
	if (tm2 - tm1 > RUN_TIMEOUT_TO_LOG)
		pr_info("dmabuf-time-alloc %llums,%llums,size:%lu,nent:%u,heap:%s,pool:%lu\n",
			(tm2 - tm1)/1000000, (tm_mid - tm1)/1000000,
			buffer->len, buffer->sg_table.nents,
			dma_heap_get_name(heap), mtk_dmabuf_page_pool_size(heap)>>10);

	mbrain_callback(buffer, tm2 - tm1, tm_cache_sync,
			buffer->orders_num,
			uncached_pool.fetch_num);
	DMABUF_TRACE_END();
	return dmabuf;

free_pages:
	for_each_sgtable_sg(table, sg, i) {
		struct page *p = sg_page(sg);

		__free_pages(p, compound_order(p));
	}
	sg_free_table(table);
free_buffer:
	list_for_each_entry_safe(page, tmp_page, &pages, lru)
		__free_pages(page, compound_order(page));
	kfree(buffer);

	pr_info("%s, %d return error:%d\n", __func__, __LINE__, ret);
	DMABUF_TRACE_END();
	return ERR_PTR(ret);
}

static struct dma_buf *system_heap_allocate(struct dma_heap *heap,
					    unsigned long len,
					    u32 fd_flags,
					    u64 heap_flags)
{
	struct mtk_heap_priv_info *heap_priv = dma_heap_get_drvdata(heap);

	return system_heap_do_allocate(heap, len, fd_flags, heap_flags,
				       heap_priv ? heap_priv->uncached : false,
				       &system_heap_buf_ops);
}

static struct dma_buf *mtk_mm_heap_allocate(struct dma_heap *heap,
					    unsigned long len,
					    u32 fd_flags,
					    u64 heap_flags)
{
	struct mtk_heap_priv_info *heap_priv = dma_heap_get_drvdata(heap);

	return system_heap_do_allocate(heap, len, fd_flags, heap_flags,
				       heap_priv ? heap_priv->uncached : false,
				       &mtk_mm_heap_buf_ops);
}

static struct dma_buf *mtk_slc_heap_allocate(struct dma_heap *heap,
					    unsigned long len,
					    u32 fd_flags,
					    u64 heap_flags)
{
	return system_heap_do_allocate(heap, len, fd_flags, heap_flags, false,
				       &mtk_slc_heap_buf_ops);
}

static const struct dma_heap_ops system_heap_ops = {
	.allocate = system_heap_allocate,
};

static const struct dma_heap_ops mtk_mm_heap_ops = {
	.allocate = mtk_mm_heap_allocate,
};

static const struct dma_heap_ops mtk_slc_heap_ops = {
	.allocate = mtk_slc_heap_allocate,
};

static int system_buf_priv_dump(const struct dma_buf *dmabuf,
				struct seq_file *s)
{
	int k = 0;
	struct system_heap_buffer *buf = NULL;
	struct list_head *cache_node;
	struct iova_cache_data *cache_data;

	if (WARN_ON(!dmabuf || !dmabuf->priv))
		return 0;

	buf = dmabuf->priv;

	dmabuf_dump(s, "\tbuf_priv: uncached:%d alloc_pid:%d(%s)tid:%d(%s) alloc_time:%lluus\n",
		    !!buf->uncached,
		    buf->pid, buf->pid_name,
		    buf->tid, buf->tid_name,
		    buf->ts);

	if (is_system_heap_dmabuf(dmabuf))
		return 0;

	mutex_lock(&buf->map_lock);
	list_for_each(cache_node, &buf->iova_caches) {
		cache_data = list_entry(cache_node, struct iova_cache_data, iova_caches);
		for (k = 0; k < MTK_M4U_DOM_NR_MAX; k++) {
			bool mapped = cache_data->mapped[k];
			struct device *dev = cache_data->dev_info[k].dev;
			struct sg_table *sgt = cache_data->mapped_table[k];

			if (!mapped || !sgt || !sgt->sgl || !dev || !dev_iommu_fwspec_get(dev))
				continue;

			dmabuf_dump(s,
				    "\tbuf_priv: tab:%-2llu dom:%-2d map:%d iova:0x%-12lx attr:0x%-4lx dir:%-2d dev:%s\n",
				    cache_data->tab_id, k, mapped,
				    (unsigned long)sg_dma_address(sgt->sgl),
				    cache_data->dev_info[k].map_attrs,
				    cache_data->dev_info[k].direction,
				    dev_name(dev));
		}
	}
	mutex_unlock(&buf->map_lock);

	return 0;
}

/**
 * return none-zero value means dump fail.
 *       maybe the input dmabuf isn't this heap buffer, no need dump
 *
 * return 0 means dump pass
 */
static int system_heap_buf_priv_dump(const struct dma_buf *dmabuf,
				     struct dma_heap *heap,
				     void *priv)
{
	struct seq_file *s = priv;
	struct system_heap_buffer *buf = dmabuf->priv;

	if (!is_system_heap_dmabuf(dmabuf) && !is_mtk_mm_heap_dmabuf(dmabuf))
		return -EINVAL;

	if (heap != buf->heap)
		return -EINVAL;

	if (buf->show)
		return buf->show(dmabuf, s);

	return -EINVAL;
}


static int set_heap_dev_dma(struct device *heap_dev)
{
	if (!heap_dev)
		return -EINVAL;

	dma_coerce_mask_and_coherent(heap_dev, DMA_BIT_MASK(64));

	if (!heap_dev->dma_parms) {
		heap_dev->dma_parms = devm_kzalloc(heap_dev,
						   sizeof(*heap_dev->dma_parms),
						   GFP_KERNEL);
		if (!heap_dev->dma_parms)
			return -ENOMEM;

		dma_set_max_seg_size(heap_dev, (unsigned int)DMA_BIT_MASK(64));
	}

	return 0;
}

static bool dmabuf_uncached_pool_enabled(void)
{
	struct device_node *node = NULL;

	node = of_find_compatible_node(NULL, NULL, "mediatek,dmaheap-features");
	if (!node)
		return false;

	if (of_property_read_bool(node, "mtk,uncached-pool"))
		return true;

	return false;
}

static int mtk_heap_create(const char *name, const struct dma_heap_ops *ops,
			   bool uncached, bool pool)
{
	struct dma_heap_export_info exp_info;
	struct mtk_heap_priv_info *heap_priv;
	struct mtk_heap_priv_info *heap_priv_uncache;
	struct dma_heap *heap;
	char *name_uncache;
	int ret;

	heap_priv = kzalloc(sizeof(*heap_priv), GFP_KERNEL);
	if (!heap_priv) {
		ret = -ENOMEM;
		goto out;
	}

	exp_info.priv = heap_priv;
	exp_info.name = name;
	exp_info.ops = ops;

	if (pool) {
		heap_priv->page_pools = dynamic_page_pools_create(orders, NUM_ORDERS);
		if (IS_ERR(heap_priv->page_pools)) {
			ret = -ENOMEM;
			goto out_free_heap;
		}
	}
	heap_priv->uncached = false;
	heap_priv->coherent = false;
	heap_priv->buf_priv_dump = system_heap_buf_priv_dump;

	heap = dma_heap_add(&exp_info);
	if (IS_ERR(heap)) {
		ret = -ENOMEM;
		goto out_free_pools;
	}
	ret = set_heap_dev_dma(dma_heap_get_dev(heap));
	if (ret)
		goto out_free_pools;

	pr_info("%s add heap[%s] success\n", __func__, exp_info.name);
	/* Add uncached heap if need */
	if (uncached) {
		name_uncache = kasprintf(GFP_KERNEL, "%s-uncached", name);
		if (!name_uncache) {
			ret = -ENOMEM;
			goto out_free_pools;
		}
		heap_priv_uncache = kzalloc(sizeof(*heap_priv), GFP_KERNEL);
		if (!heap_priv_uncache) {
			ret = -ENOMEM;
			goto out_free_heap_1;
		}

		exp_info.priv = heap_priv_uncache;
		exp_info.name = name_uncache;
		exp_info.ops = ops;

		if (pool && ops == &mtk_mm_heap_ops && dmabuf_uncached_pool_enabled()) {
			heap_priv_uncache->uncached_pool =
					mtk_dmabuf_page_pool_create(LOW_ORDER_GFP, 0);
			if (IS_ERR_OR_NULL(heap_priv_uncache->uncached_pool)) {
				ret = -ENOMEM;
				goto out_free_heap_2;
			}
			heap_priv_uncache->uncached_pool->order_index = 2;
			heap_priv->page_pools[0]->uncached_pool = heap_priv_uncache->uncached_pool;
		}

		heap_priv_uncache->page_pools = heap_priv->page_pools;
		heap_priv_uncache->uncached = true;
		heap_priv_uncache->coherent = false;
		heap_priv_uncache->buf_priv_dump = system_heap_buf_priv_dump;

		heap = dma_heap_add(&exp_info);
		if (IS_ERR(heap)) {
			ret = -ENOMEM;
			goto out_free_heap_2;
		}

		ret = set_heap_dev_dma(dma_heap_get_dev(heap));
		if (ret)
			goto out_free_heap_2;

		pr_info("%s add heap[%s] success\n", __func__, exp_info.name);
	}

	register_trace_android_vh_show_mem(mtk_system_heap_show_mem, NULL);
	register_trace_android_vh_meminfo_proc_show(mtk_system_heap_meminfo, NULL);

	return 0;

out_free_heap_2:
	if (!IS_ERR_OR_NULL(heap_priv_uncache->uncached_pool))
		mtk_dmabuf_page_pool_destroy(heap_priv_uncache->uncached_pool);

	kfree(heap_priv_uncache);
out_free_heap_1:
	kfree(name_uncache);
out_free_pools:
	dynamic_page_pools_free(heap_priv->page_pools, NUM_ORDERS);
out_free_heap:
	kfree(heap_priv);
out:
	pr_info("%s: failed to create heap %s with error %d\n",
		__func__, name, ret);
	return ret;
}

int mtk_dma_heap_config_parse(struct device *dev, struct mtk_dma_heap_config *heap_config)
{
	const struct mtk_dma_heap_match_data *dmaheap_data = of_device_get_match_data(dev);
	const struct device_node *node = dev->of_node;
	const char *heap_name;
	u32 trusted_mem_type;
	u32 max_align;
	int ret;

	if (!dmaheap_data || !heap_config)
		return -EINVAL;

	ret = of_property_read_string(node, "heap-name", &heap_name);
	if (ret) {
		pr_info("%s has no heap-name node:%s\n", __func__, node->name);
		return -EINVAL;
	}

	heap_config->heap_type = dmaheap_data->dmaheap_type;
	heap_config->heap_name = heap_name;
	heap_config->heap_uncached = of_property_read_bool(node, "heap-uncached");

	ret = of_property_read_string(node, "region-heap-align-name", &heap_name);
	if (!ret)
		heap_config->region_heap_align_name = heap_name;

	ret = of_property_read_u32(node, "trusted-mem-type", &trusted_mem_type);
	if (!ret)
		heap_config->trusted_mem_type = trusted_mem_type;

	ret = of_property_read_u32(node, "heap-max-align", &max_align);
	if (!ret)
		heap_config->max_align = max_align;

	heap_config->dev = dev;
	pr_info("%s node:%s,type:%d,name:%s,uncached:%d,trusted:%d,dev:%s\n",
		__func__, node->name, heap_config->heap_type,
		heap_config->heap_name?:"NULL", heap_config->heap_uncached?1:0,
		heap_config->trusted_mem_type,
		heap_config->dev?dev_name(heap_config->dev):"NULL");

	return 0;
}
EXPORT_SYMBOL_GPL(mtk_dma_heap_config_parse);

static int mtk_mm_coherent_heap_create(struct mtk_dma_heap_config *heap_config)
{
	struct mtk_heap_priv_info *coh_heap_priv;
	struct mtk_heap_priv_info *heap_priv;
	struct dma_heap *coh_heap = NULL;
	struct dma_heap *heap = NULL;
	int ret;

	ret = mtk_heap_create(heap_config->heap_name, &mtk_mm_heap_ops, false, false);
	if (ret)
		return ret;

	/* check heap and set coherent property */
	coh_heap = dma_heap_find(heap_config->heap_name);
	if (!coh_heap) {
		ret = -ENODEV;
		goto out;
	}

	coh_heap_priv = dma_heap_get_drvdata(coh_heap);
	if (!coh_heap_priv) {
		ret = -ENODEV;
		goto out;
	}
	coh_heap_priv->coherent = true;

	/* Coherent heap and mtk_mm heap have the same page pool */
	heap = dma_heap_find("mtk_mm");
	if (heap) {
		heap_priv = dma_heap_get_drvdata(heap);
		if (heap_priv)
			coh_heap_priv->page_pools = heap_priv->page_pools;
	}

out:
	if (heap)
		dma_heap_put(heap);
	if (coh_heap)
		dma_heap_put(coh_heap);

	return ret;
}

static int mtk_dma_heap_config_probe(struct platform_device *pdev)
{
	struct mtk_dma_heap_config heap_config = {0};
	int ret;

	ret = mtk_dma_heap_config_parse(&pdev->dev, &heap_config);
	if (ret)
		return ret;

	if (heap_config.heap_type == DMA_HEAP_MTK_SLC)
		mtk_heap_create(heap_config.heap_name, &mtk_slc_heap_ops, false, false);

	if (heap_config.heap_type == DMA_HEAP_MTK_MM_COHERENT) {
		ret = mtk_mm_coherent_heap_create(&heap_config);
		if (ret)
			pr_info("%s, create coherent heap, ret:%d\n", __func__, ret);
	}

	return 0;
}

static const struct mtk_dma_heap_match_data dmaheap_data_mtk_slc = {
	.dmaheap_type = DMA_HEAP_MTK_SLC,
};

static const struct mtk_dma_heap_match_data dmaheap_data_mtk_mm_coherent = {
	.dmaheap_type = DMA_HEAP_MTK_MM_COHERENT,
};

static const struct of_device_id mtk_dma_heap_match_table[] = {
	{	.compatible = "mediatek,dmaheap-mtk-slc",
		.data = &dmaheap_data_mtk_slc,
	},
	{
		.compatible = "mediatek,dmaheap-mtk-mm-coherent",
		.data = &dmaheap_data_mtk_mm_coherent,
	},
	{},
};

static struct platform_driver mtk_dma_heap_config_driver = {
	.probe = mtk_dma_heap_config_probe,
	.driver = {
		.name = "mtk-dma-heap-config",
		.of_match_table = mtk_dma_heap_match_table,
	},
};

static int mtk_system_heap_create(void)
{
	int ret;

	// smmu support 4K/2M/1G granule
	smmu_v3_enable = smmu_v3_enabled();
	if (smmu_v3_enable) {
#if IS_ENABLED(CONFIG_ARM64_16K_PAGES)
		orders[0] = 11;
		orders[1] = 7;
#else
		orders[0] = 9;
#endif
	}

	mtk_dmabuf_page_pool_init_shrinker();
	mtk_deferred_freelist_init();

	mtk_heap_create("system", &system_heap_ops, true, true);
	mtk_heap_create("mtk_mm", &mtk_mm_heap_ops, true, true);

	ret = platform_driver_register(&mtk_dma_heap_config_driver);
	if (ret < 0) {
		pr_info("%s fail to register mtk_slc heap: %d\n", __func__, ret);
		return ret;
	}

	return 0;
}

static void mtk_system_heap_exit(void)
{
	platform_driver_unregister(&mtk_dma_heap_config_driver);
}

const char *refill_heap_names[] = {
	"mtk_mm",
	NULL,
};

const char **mtk_refill_heap_names(void)
{
	return &refill_heap_names[0];
}
EXPORT_SYMBOL_GPL(mtk_refill_heap_names);

/* ref code: dma_buf.c, dma_buf_set_name */
long mtk_dma_buf_set_name(struct dma_buf *dmabuf, const char *buf)
{
	char *name = kstrndup(buf, DMA_BUF_NAME_LEN, GFP_KERNEL);
	long ret = 0;

	if (IS_ERR(name))
		return PTR_ERR(name);

	/* different with dma_buf.c, always enable setting name */
	spin_lock(&dmabuf->name_lock);
	kfree(dmabuf->name);
	dmabuf->name = name;
	spin_unlock(&dmabuf->name_lock);

	return ret;
} EXPORT_SYMBOL_GPL(mtk_dma_buf_set_name);

int is_mtk_mm_heap_dmabuf(const struct dma_buf *dmabuf)
{
	if (dmabuf && dmabuf->ops == &mtk_mm_heap_buf_ops)
		return 1;
	return 0;
}
EXPORT_SYMBOL_GPL(is_mtk_mm_heap_dmabuf);

int is_system_heap_dmabuf(const struct dma_buf *dmabuf)
{
	if (dmabuf && dmabuf->ops == &system_heap_buf_ops)
		return 1;
	return 0;
}
EXPORT_SYMBOL_GPL(is_system_heap_dmabuf);

static int is_mtk_heap_dmabuf(const struct dma_buf *dmabuf)
{
	if (IS_ERR_OR_NULL(dmabuf))
		return 0;

	if (dmabuf->ops == &mtk_mm_heap_buf_ops ||
	    dmabuf->ops == &system_heap_buf_ops ||
	    dmabuf->ops == &mtk_slc_heap_buf_ops ||
	    (is_sec_heap_dmabuf && is_sec_heap_dmabuf(dmabuf)))
		return 1;

	return 0;
}

int is_uncached_dmabuf(const struct dma_buf *dmabuf)
{
	struct system_heap_buffer *buffer;

	if (!is_mtk_heap_dmabuf(dmabuf))
		return 0;

	buffer = dmabuf->priv;
	if (IS_ERR_OR_NULL(buffer))
		return 0;

	return buffer->uncached;
}
EXPORT_SYMBOL_GPL(is_uncached_dmabuf);

int is_coherent_heap_dmabuf(const struct dma_buf *dmabuf)
{
	struct system_heap_buffer *buffer;

	if (!is_mtk_heap_dmabuf(dmabuf))
		return 0;

	buffer = dmabuf->priv;
	if (IS_ERR_OR_NULL(buffer))
		return 0;

	return buffer->coherent;
}
EXPORT_SYMBOL_GPL(is_coherent_heap_dmabuf);

hang_dump_cb hang_dump_proc;
EXPORT_SYMBOL_GPL(hang_dump_proc);

int mtk_dmaheap_register_slc_callback(dmaheap_slc_callback cb)
{
	//pr_info("%s slc_callback:0x%lx cb:0x%lx\n", __func__,
	//	(unsigned long)slc_callback, (unsigned long)cb);
	if (slc_callback)
		return -EPERM;

	slc_callback = cb;
	return 0;
}
EXPORT_SYMBOL_GPL(mtk_dmaheap_register_slc_callback);

int mtk_dmaheap_unregister_slc_callback(void)
{
	slc_callback = NULL;
	return 0;
}
EXPORT_SYMBOL_GPL(mtk_dmaheap_unregister_slc_callback);

int dma_buf_set_gid(struct dma_buf *dmabuf, int gid)
{
	struct system_heap_buffer *buffer;

	if (!is_mtk_heap_dmabuf(dmabuf))
		return -EINVAL;

	buffer = dmabuf->priv;
	if (IS_ERR_OR_NULL(buffer))
		return -EINVAL;

	buffer->gid = gid;
	return 0;
}
EXPORT_SYMBOL_GPL(dma_buf_set_gid);

int dma_buf_get_gid(struct dma_buf *dmabuf)
{
	struct system_heap_buffer *buffer;

	if (!is_mtk_heap_dmabuf(dmabuf))
		return -EINVAL;

	buffer = dmabuf->priv;
	if (IS_ERR_OR_NULL(buffer))
		return -EINVAL;

	return buffer->gid;
}
EXPORT_SYMBOL_GPL(dma_buf_get_gid);

struct dma_buf_attachment *dma_buf_attach_ssid(struct dma_buf *dmabuf,
					       struct device *dev, u32 ssid)
{
	struct dma_buf_attachment *attach = dma_buf_attach(dmabuf, dev);
	struct dma_heap_attachment *a;

	if (!is_mtk_heap_dmabuf(dmabuf)) {
		if (IS_ERR_OR_NULL(dmabuf) || IS_ERR_OR_NULL(dev)) {
			pr_info("%s invalid dmabuf or dev\n", __func__);
		} else {
			pr_info("%s dma_buf(%s) not support ssid:%u dev:%s\n",
				__func__, (dmabuf->exp_name ? dmabuf->exp_name : ""),
				ssid, dev_name(dev));
		}
		return attach;
	}

	if (!IS_ERR_OR_NULL(attach)) {
		a = attach->priv;
		if (!IS_ERR_OR_NULL(a))
			a->ssid = ssid;
	}

	return attach;
}
EXPORT_SYMBOL_GPL(dma_buf_attach_ssid);

int register_dmabuf_mbrain_cb(dmabuf_mbrain_callback dmabuf_mbrain_cb)
{
	if (!dmabuf_mbrain_cb)
		return -ENODATA;

	mbrain_cb = dmabuf_mbrain_cb;
	pr_info("register mbrain callback done\n");
	return 0;
}
EXPORT_SYMBOL_GPL(register_dmabuf_mbrain_cb);

int unregister_dmabuf_mbrain_cb(void)
{
	mbrain_cb = NULL;
	pr_info("unregister mbrain callback done\n");
	return 0;
}
EXPORT_SYMBOL_GPL(unregister_dmabuf_mbrain_cb);

#if IS_ENABLED(CONFIG_MTK_IOMMU_DEBUG)
int register_dma_buf_map_fail_cb(dma_buf_map_fail_callback cb, void *cb_data)
{
	if (!cb)
		return -ENODATA;

	if (dma_buf_map_fail_cb_info.cb)
		return -EEXIST;

	dma_buf_map_fail_cb_info.cb = cb;
	dma_buf_map_fail_cb_info.cb_data = cb_data;
	pr_info("register dma_buf map fail callback done\n");
	return 0;
}
EXPORT_SYMBOL_GPL(register_dma_buf_map_fail_cb);

int unregister_dma_buf_map_fail_cb(void)
{
	dma_buf_map_fail_cb_info.cb = NULL;
	dma_buf_map_fail_cb_info.cb_data = NULL;
	pr_info("unregister dma_buf map fail callback done\n");
	return 0;
}
EXPORT_SYMBOL_GPL(unregister_dma_buf_map_fail_cb);
#endif

module_init(mtk_system_heap_create);
module_exit(mtk_system_heap_exit);
MODULE_LICENSE("GPL");
MODULE_IMPORT_NS("DMA_BUF");
MODULE_IMPORT_NS("DMA_BUF_HEAP");
