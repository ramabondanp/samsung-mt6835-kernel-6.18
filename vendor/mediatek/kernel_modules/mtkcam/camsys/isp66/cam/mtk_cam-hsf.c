// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2018 MediaTek Inc.
 *
 * Author: Louis Kuo <louis.kuo@mediatek.com>
 */
#include <linux/component.h>
#include <linux/iopoll.h>
#include <linux/module.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/kernel.h>

#include <linux/platform_data/mtk_ccd.h>
#include <linux/pm_runtime.h>
#include <linux/remoteproc.h>
#include <linux/types.h>
#include <linux/videodev2.h>
#include <linux/version.h>

#include <media/videobuf2-v4l2.h>
#include <media/v4l2-fwnode.h>
#include <media/v4l2-mc.h>
#include <media/v4l2-subdev.h>
#include "mtk_cam.h"
#include "mtk_cam-hsf.h"
#include "mtk_cam-engine.h"
#include "mtk_cam-raw_regs.h"
#include "mtk_heap.h"
#include <linux/soc/mediatek/mtk_sip_svc.h>
#include "iommu_debug.h"
#include <public/trusted_mem_api.h>

#define SKIP_IN_FPGA_EP

#define raw_readl_relaxed(raw, base, off) \
({\
		raw->io_ops->__readl_relaxed(raw, base, off); \
})

uint64_t chk_pa;

uint64_t get_chk_pa(void)
{
	return chk_pa;
}
EXPORT_SYMBOL_GPL(get_chk_pa);

struct dma_buf *mtk_cam_dmabuf_alloc(struct mtk_cam_ctx *ctx, unsigned int size)
{
	struct mtk_cam_device *cam = ctx->cam;
	struct dma_heap *heap_type;
	struct dma_buf *dbuf;

	heap_type = dma_heap_find("mtk_prot_page-uncached");

	if (!heap_type) {
		dev_info(cam->dev, "heap type error\n");
		return NULL;
	}

	dbuf = dma_heap_buffer_alloc(heap_type, size,
		O_CLOEXEC | O_RDWR, DMA_HEAP_VALID_HEAP_FLAGS);

	dma_heap_put(heap_type);
	if (IS_ERR(dbuf)) {
		dev_info(cam->dev, "region-based hsf buffer allocation fail\n");
		return NULL;
	}
	dev_info(cam->dev, "%s done dbuf = 0x%pad\n", __func__, (unsigned int *)dbuf);
	return dbuf;
}

int mtk_cam_dmabuf_get_iova(struct mtk_cam_ctx *ctx,
	struct device *dev, struct mtk_cam_dma_map *dmap)
{
	struct mtk_cam_device *cam = ctx->cam;
	struct dma_buf_attachment *attach;
	struct sg_table *table;

	attach = dma_buf_attach(dmap->dbuf, dev);
	dev_info(cam->dev, "get dbuf dma_buf_attach done(%s)\n",
		smmu_v3_enabled() ? "SMMU" : "IOMMU");
	if (IS_ERR(attach)) {
		dev_info(cam->dev, "dma_buf_attach failed\n");
		return -1;
	}

	table = dma_buf_map_attachment(attach, DMA_TO_DEVICE);
	dev_info(cam->dev, "get dbuf dma_buf_map_attachment done\n");

	if (IS_ERR(table)) {
		dev_info(cam->dev, "dma_buf_map_attachment failed\n");
		dma_buf_detach(dmap->dbuf, attach);
		return -1;
	}
	dmap->attach = attach;
	dmap->table = table;
	dmap->dma_addr = sg_dma_address(table->sgl);
	dev_info(cam->dev, "dma_addr:0x%llx\n", dmap->dma_addr);
	return 0;
}

/**
 * Calculate the order such that (PAGE_SIZE << order) == size.
 * Returns -1 if size is invalid (not a power of two or less than PAGE_SIZE).
 */
static int get_page_order(size_t size)
{
	int order = 0;
	size_t temp_size = PAGE_SIZE;

	/* Error: size too small */
	if (size < PAGE_SIZE)
		return -1;

	/* Check if size is a power of two and a multiple of PAGE_SIZE
	 * return -1 if not: size not a power of two or not aligned
	 */
	if ((size & (size - 1)) != 0 || (size % PAGE_SIZE) != 0)
		return -1;

	while (temp_size < size) {
		temp_size <<= 1;
		order++;
	}

	return order;
}

static u32 get_num_pages_sg(struct scatterlist *sg)
{
	u32 num_pages = 0U;

	do {
		num_pages ++;
	} while ((sg = sg_next(sg)));

	return num_pages;
}

static int mtk_cam_dmabuf_get_sgl_pa(struct mtk_cam_ctx *ctx,
			       struct mtk_cam_dma_map *dmap)
{
	if (ctx == NULL) {
		pr_info("%s error: ctx is NULL pointer\n", __func__);
		return -1;
	}
#ifdef SKIP_IN_FPGA_EP
	struct mtk_cam_device *cam = ctx->cam;
	struct mtk_cam_hsf_ctrl *hsf_config = NULL;
	struct mtk_cam_hsf_info *share_buf = NULL;
	uint64_t pfn = 0, size = 0;
	int order = 0;
	int cnt = 0, kbuf_sz = 0;

	hsf_config = ctx->hsf;
	if (hsf_config == NULL) {
		pr_info("%s error: hsf_config is NULL pointer check hsf initial\n", __func__);
		return -1;
	}

	share_buf = hsf_config->share_buf;
	if (share_buf == NULL) {
		pr_info("%s hsf config fail share buffer not alloc\n", __func__);
		return -1;
	}

	if (dmap == NULL) {
		pr_info("[%s] error: dmap is NULL pointer!\n", __func__);
		return -1;
	}

	if (dmap->table == NULL) {
		pr_info("[%s] error: dmap->table is NULL pointer!\n", __func__);
		return -1;
	}

	struct scatterlist *sg = dmap->table->sgl;

	if (sg == NULL) {
		pr_info("[%s] error: sg is NULL pointer!\n", __func__);
		return -1;
	}

#if IS_ENABLED(CONFIG_MTK_PKVM_ISP)
	kbuf_sz = PAGE_ALIGN(get_num_pages_sg(sg) * sizeof(struct pkvm_sglist_page));
#endif
	dev_info(cam->dev, "num of pages %d, kbuf_sz %d\n", get_num_pages_sg(sg), kbuf_sz);

#if IS_ENABLED(CONFIG_MTK_PKVM_ISP)
	share_buf->sglist_pg = kmalloc(kbuf_sz, GFP_KERNEL);
	if (share_buf->sglist_pg == NULL)
		return -1;
#endif

	share_buf->sgl_cnt = get_num_pages_sg(sg);
	share_buf->kbuf_size = kbuf_sz;
	while (sg) {
		pfn = sg_phys(sg) >> PAGE_SHIFT;
		size = sg->length;
		order = get_page_order(size);
		if (order < 0) {
			dev_info(cam->dev, "order %d, size %llu\n", order, size);
#if IS_ENABLED(CONFIG_MTK_PKVM_ISP)
			kfree(hsf_config->share_buf->sglist_pg);
#endif
			return -1;
		}
#if IS_ENABLED(CONFIG_MTK_PKVM_ISP)
		share_buf->sglist_pg[cnt].pfn = pfn;
		share_buf->sglist_pg[cnt].order = order;
#endif
		dev_info(cam->dev, "sg_phys:0x%llx, pfn:0x%llx, order:%d, size %llu, cnt:%d\n",
				sg_phys(dmap->table->sgl), pfn, order, size, cnt);
		cnt++;
		sg = sg_next(sg);
	}

	dev_info(cam->dev, "PAGE_SHIFT %d, PAGE_SIZE %lu, size %llu, nents %d/%d\n", PAGE_SHIFT, PAGE_SIZE,
		size, dmap->table->nents, dmap->table->orig_nents);

	return 0;
#else
	return 0;
#endif
}

void mtk_cam_dmabuf_free_iova(struct mtk_cam_ctx *ctx, struct mtk_cam_dma_map *dmap)
{
	if (dmap->attach == NULL || dmap->table == NULL) {
		//dev_info(cam->dev, "dmap is null\n");
		return;
	}
#if KERNEL_VERSION(6, 6, 0) <= LINUX_VERSION_CODE
		dma_buf_unmap_attachment_unlocked(dmap->attach, dmap->table, DMA_TO_DEVICE);
#else
		dma_buf_unmap_attachment(dmap->attach, dmap->table, DMA_TO_DEVICE);
#endif
	dma_buf_detach(dmap->dbuf, dmap->attach);
	dma_heap_buffer_free(dmap->dbuf);
}

int mtk_cam_hsf_init(struct mtk_cam_ctx *ctx)
{
	struct mtk_cam_device *cam = ctx->cam;
	struct mtk_cam_hsf_ctrl *hsf_config;
	int Buf_s = 0;
#ifdef PERFORMANCE_HSF
	int time_start = 0, time_end = 0, us = 0;
	struct timespec64 ts;

	ktime_get_real_ts64(&ts);
	time_start = ts.tv_sec * 1000000ULL + ts.tv_nsec / 1000ULL;
#endif

	hsf_config = ctx->hsf = kmalloc(sizeof(struct mtk_cam_hsf_ctrl), GFP_KERNEL);
	if (ctx->hsf == NULL) {
		dev_info(cam->dev, "ctx->hsf == NULL\n");
		return -1;
	}

	Buf_s = sizeof(struct mtk_cam_hsf_info);
	Buf_s = ((Buf_s) + (PAGE_SIZE-1)) & ~(PAGE_SIZE-1); //align Page size
	hsf_config->share_buf = kmalloc(Buf_s, GFP_KERNEL);
	if (hsf_config->share_buf == NULL) {
		dev_info(cam->dev, "share_buf kmalloc fail\n");
		return -1;
	}
	memset(hsf_config->share_buf, 0, Buf_s); /*init data */

	hsf_config->cq_buf = kmalloc(sizeof(struct mtk_cam_dma_map), GFP_KERNEL);
	if (hsf_config->cq_buf == NULL)
		return -1;

	hsf_config->chk_buf = kmalloc(sizeof(struct mtk_cam_dma_map), GFP_KERNEL);
	if (hsf_config->chk_buf == NULL)
		return -1;

#ifdef PERFORMANCE_HSF
	ktime_get_real_ts64(&ts);
	time_end = ts.tv_sec * 1000000ULL + ts.tv_nsec / 1000ULL;
	us = time_end - time_start;
	dev_info(cam->dev, "hsf alloc time %d us\n", us);
#endif

	if (is_protected_kvm_enabled()) {
		mtk_cam_pkvm_init(ctx);
		dev_info(cam->dev, "hsf(pkvm) initial ready\n");
	}

	return 0;
}

int mtk_cam_hsf_stream_ctrl(struct mtk_cam_ctx *ctx, unsigned int without_tg)
{
	if (is_protected_kvm_enabled())
		mtk_cam_pkvm_stream_ctrl(ctx, without_tg);

	return 0;
}

int mtk_cam_sv_hsf_config(struct mtk_cam_ctx *ctx, bool En)
{
	if (is_protected_kvm_enabled())
		mtk_cam_pkvm_sv_config(ctx, En);

	return 0;
}

int mtk_cam_hsf_config(struct mtk_cam_ctx *ctx, unsigned int raw_id)
{
#define CQ_SIZE 0x1000
	struct mtk_cam_device *cam = ctx->cam;
	struct mtk_cam_hsf_ctrl *hsf_config = NULL;
	struct mtk_cam_hsf_info *share_buf = NULL;
	struct mtk_cam_dma_map *dma_map_cq = NULL;
	struct mtk_cam_dma_map *dma_map_chk = NULL;
	struct device *dev_to_attach;
	//struct mtk_raw_device *raw_dev;

#ifdef PERFORMANCE_HSF
	int time_start = 0, time_end = 0, us = 0;
	struct timespec64 ts;

	ktime_get_real_ts64(&ts);
	time_start = ts.tv_sec * 1000000ULL + ts.tv_nsec / 1000ULL;
#endif

	if (ctx == NULL) {
		pr_info("%s error: ctx is NULL pointer\n", __func__);
		return -1;
	}

	hsf_config = ctx->hsf;
	if (hsf_config == NULL) {
		pr_info("%s error: hsf_config is NULL pointer check hsf initial\n", __func__);
		return -1;
	}

	share_buf = hsf_config->share_buf;
	if (share_buf == NULL) {
		pr_info("%s hsf config fail share buffer not alloc\n", __func__);
		return -1;
	}

#ifdef PERFORMANCE_HSF
	ktime_get_real_ts64(&ts);
	time_end = ts.tv_sec * 1000000ULL + ts.tv_nsec / 1000ULL;
	us = time_end - time_start;
	dev_info(cam->dev, "hsf initial time %d us\n", us);
#endif

	share_buf->cq_size = CQ_SIZE;
	share_buf->enable_raw = ctx->used_engine;
	share_buf->cam_module = raw_id;
	share_buf->cam_tg = raw_id;

	/*
	 * dma_map_cq: cq buffer is not allocated here.
	 * therefore, dma_map_cq will not be used.
	 * keep for future use.
	 * dma_map_chk: chunk buffer is for trust chain,
	 * to handshake with seninf.
	 */
	dma_map_cq = hsf_config->cq_buf;
	dma_map_chk = hsf_config->chk_buf;

	//TEST: secure iova map to camsys device.
	dma_map_cq->dbuf = mtk_cam_dmabuf_alloc(ctx, CQ_SIZE);
	if (!dma_map_cq->dbuf) {
		dev_info(cam->dev, "mtk_cam_dmabuf_alloc fail\n");
		return -1;
	}

	dev_info(cam->dev, "mtk_cam_dmabuf_alloc Done\n");
	if (smmu_v3_enabled()) {
		dev_to_attach = ctx->cam->smmu_dev;
		dev_info(cam->dev, "dev_to_attach smmu_dev\n");
	} else {
		dev_to_attach = ctx->cam->engines.raw_devs[0];
		dev_info(cam->dev, "dev_to_attach raw_devs\n");
	}

	if (!dev_to_attach){
		dev_info(cam->dev, "dev_to_attach is null!\n");
	}

	if (mtk_cam_dmabuf_get_iova(ctx, dev_to_attach, dma_map_cq) != 0) {
		dev_info(cam->dev, "Get cq iova failed\n");
		return -1;
	}
	share_buf->cq_dst_iova = dma_map_cq->dma_addr;
	dev_info(cam->dev, "dma_map_cq->dma_addr:0x%llx dma_map_cq->hsf_handle:0x%llx\n",
		dma_map_cq->dma_addr, dma_map_cq->hsf_handle);

	dma_map_chk->dbuf = mtk_cam_dmabuf_alloc(ctx, CQ_SIZE);
	if (!dma_map_chk->dbuf) {
		dev_info(cam->dev, "mtk_cam_dmabuf_alloc dma_map_chk fail\n");
		return -1;
	}

	dev_info(cam->dev, "mtk_cam_dmabuf_alloc chk buf Done\n");
	if (mtk_cam_dmabuf_get_iova(ctx, dev_to_attach, dma_map_chk) != 0) {
		dev_info(cam->dev, "Get chk iova failed\n");
		return -1;
	}

	dev_info(cam->dev, "dma_map_chk->dma_addr:0x%llx dma_map_chk->hsf_handle:0x%llx\n",
		dma_map_chk->dma_addr, dma_map_chk->hsf_handle);

	share_buf->chunk_hsfhandle = dma_map_chk->hsf_handle;
	share_buf->chunk_iova =  dma_map_chk->dma_addr;

	mtk_cam_dmabuf_get_sgl_pa(ctx, dma_map_chk);
	mtk_cam_pkvm_kbuf_to_sec(ctx, 0);

	if (is_protected_kvm_enabled())
		mtk_cam_pkvm_setcam(ctx);

#ifdef PERFORMANCE_HSF
	ktime_get_real_ts64(&ts);
	time_start = ts.tv_sec * 1000000ULL + ts.tv_nsec / 1000ULL;
#endif

#ifdef PERFORMANCE_HSF
	ktime_get_real_ts64(&ts);
	time_end = ts.tv_sec * 1000000ULL + ts.tv_nsec / 1000ULL;
	us = time_end - time_start;
	dev_info(cam->dev, "hsf config time %d us\n", us);
#endif

	return 0;
}

int mtk_cam_hsf_uninit(struct mtk_cam_ctx *ctx)
{
	struct mtk_cam_device *cam = ctx->cam;
	struct mtk_cam_hsf_ctrl *hsf_config = NULL;
	struct mtk_raw_device *raw_dev = NULL;
	int ret = 0;
	int raw_id, raw_engine;
#ifdef PERFORMANCE_HSF
	int time_start = 0, time_end = 0, us = 0;
	struct timespec64 ts;

	ktime_get_real_ts64(&ts);
	time_start = ts.tv_sec * 1000000ULL + ts.tv_nsec / 1000ULL;
#endif
	hsf_config = ctx->hsf;
	if (hsf_config == NULL) {
		pr_info("%s error: hsf_config is NULL pointer\n", __func__);
		return -1;
	}

	if (ret != 0) {
		dev_info(cam->dev, "HSF camera unint fail ret = %d\n", ret);
		return -1;
	}

	raw_engine = bit_map_subset_of(MAP_HW_RAW, ctx->used_engine);
	raw_id = find_first_bit_set(raw_engine);
	raw_dev = dev_get_drvdata(cam->engines.raw_devs[raw_id]);

	reset(raw_dev);

	if (is_protected_kvm_enabled()) {
		mtk_cam_pkvm_free(ctx);
	}

	mtk_cam_pkvm_kbuf_to_sec(ctx, 1);

	dev_info(cam->dev, "%s: REG_CAMCQ_CQ_THR0_BASEADDR: in/out: 0x%x/0x%x\n",
		__func__,
		raw_readl_relaxed(raw_dev, raw_dev->base_inner, REG_CAMCQ_CQ_THR0_BASEADDR),
		raw_readl_relaxed(raw_dev, raw_dev->base, REG_CAMCQ_CQ_THR0_BASEADDR));
	mtk_cam_dmabuf_free_iova(ctx, hsf_config->cq_buf);
	mtk_cam_dmabuf_free_iova(ctx, hsf_config->chk_buf);

#ifdef PERFORMANCE_HSF
	ktime_get_real_ts64(&ts);
	time_end = ts.tv_sec * 1000000ULL + ts.tv_nsec / 1000ULL;
	us = time_end - time_start;
	dev_info(cam->dev, "%s %d us\n", __func__, us);
#endif
#if IS_ENABLED(CONFIG_MTK_PKVM_ISP)
	kfree(hsf_config->share_buf->sglist_pg);
#endif
	kfree(hsf_config->share_buf);
	kfree(hsf_config->cq_buf);
	kfree(hsf_config->chk_buf);
	kfree(ctx->hsf);
	ctx->hsf = NULL;

	ctx->enable_hsf_raw = 0;

	return 0;
}

int mtk_cam_hsf_slc_config(struct mtk_raw_device *raw, struct mtk_cam_hsf_id_info info)
{
	if (is_protected_kvm_enabled())
		mtk_cam_pkvm_slc_config(raw, info);

	return 0;
}

int mtk_cam_hsf_aid(struct mtk_cam_ctx *ctx, unsigned int enable,
		    unsigned int feature, unsigned int used_engine)
{
	struct mtk_cam_device *cam = ctx->cam;
	struct aid_info pData;
	int ret = 0;

	pData.enable = enable;
	pData.feature = feature;
	pData.used_engine = used_engine;
	dev_info(cam->dev, "%s: set AID, enable:%d feature:%d eng:0x%x\n",
		 __func__, enable, feature, used_engine);


	if (ret != 0)
		dev_info(cam->dev, "set AID fail, enable:%d feature:%d, ret = %d\n",
			 enable, feature, ret);

	return ret;
}

int mtk_cam_sv_start_fifo_detection(struct mtk_camsv_device *sv_dev)
{
	struct mtk_cam_device *cam = sv_dev->cam;
	int ret = 0 ;
	struct fifo_info pData;

	pData.camsv_idx = sv_dev->id;
	pData.AP_time = 0;

	dev_info(cam->dev, "[fifo]: (%s) , camsv_id: %d\n",__func__, pData.camsv_idx);

	if (ret != 0)
		dev_info(cam->dev, "[fifo]: %s fail\n", __func__);
	else
		return ret;

	return ret;
}

int mtk_cam_sv_execute_fifo_dump(struct mtk_camsv_device *sv_dev, uint64_t timestamp)
{
	struct mtk_cam_device *cam = sv_dev->cam;
	int ret = 0 ;
	struct fifo_info pData;

	pData.camsv_idx = sv_dev->id;
	pData.AP_time = timestamp;

	dev_info(cam->dev, "[fifo]: (%s) , camsv_id: %d\n",__func__, pData.camsv_idx);

	if (ret != 0)
		dev_info(cam->dev, "[fifo]: %s fail\n", __func__);

	return ret;
}

int mtk_cam_sv_stop_fifo_detection(struct mtk_camsv_device *sv_dev)
{
	struct mtk_cam_device *cam = sv_dev->cam;
	int ret = 0 ;
	struct fifo_info pData;

	pData.camsv_idx = sv_dev->id;
	pData.AP_time = 0;

	dev_info(cam->dev, "[fifo]: (%s) , camsv_id: %d\n",__func__, pData.camsv_idx);

	if (ret != 0)
		dev_info(cam->dev, "[fifo]: %s fail\n", __func__);

	return ret;
}
