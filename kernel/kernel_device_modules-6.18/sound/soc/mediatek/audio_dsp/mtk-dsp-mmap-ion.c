// SPDX-License-Identifier: GPL-2.0
//
// mtk-dsp-mmap-ion.c  --  Mediatek Audio MMAP Get ION Buffer
//
// Copyright (c) 2017 MediaTek Inc.
// Author: Chih-Hao Chang <chih-hao.chang@mediatek.com>
// base AudioALSAPlaybackHandlerDsp.cpp of Android V

#include <linux/io.h>
#include "mtk-dsp-mmap-ion.h"

#include <linux/dma-buf.h>
#include <linux/module.h>
#include <linux/slab.h>


static int dl_fd = -1;


int mtk_dsp_get_mmap_dl_fd(void)
{
	return dl_fd;
}
EXPORT_SYMBOL_GPL(mtk_dsp_get_mmap_dl_fd);

static struct sg_table *mtk_map_dma_buf(struct dma_buf_attachment *attachment,
				 enum dma_data_direction dir)
{
	return NULL;
}

static void mtk_unmap_dma_buf(struct dma_buf_attachment *attachment,
				 struct sg_table *table,
				 enum dma_data_direction dir)
{
}

static void mtk_release(struct dma_buf *dmabuf)
{
}

static int mtk_mmap(struct dma_buf *dmabuf, struct vm_area_struct *vma)
{
	int ret;
	void *vaddr = dmabuf->priv;
	unsigned long size = vma->vm_end - vma->vm_start;
	unsigned long long paddr = (unsigned long long)vaddr;

	pr_info("%s()+, paddr %llx, vm_start %lx, size %ld %ld, pfn %lu, PAGE_SIZE %lu\n",
		__func__, paddr, vma->vm_start, size, (unsigned long)(dmabuf->size),
		PHYS_PFN(paddr), PAGE_SIZE);

	// check size
	size = (size > dmabuf->size) ? dmabuf->size : size;

	// nocached: When setting noncache, performing memset 0 on the mmap buffer will result in a bus error.
	//vma->vm_page_prot = pgprot_noncached(vma->vm_page_prot);
	vma->vm_page_prot = pgprot_writecombine(vma->vm_page_prot);

	// No special corresponding operation is needed to unmap,
	// as the kernel will automatically handle the release and cleanup of the memory region.
	ret = remap_pfn_range(vma, vma->vm_start, PHYS_PFN(paddr),
			      size, vma->vm_page_prot);

	pr_info("%s()-, ret %d\n", __func__, ret);


	return ret;
}

static const struct dma_buf_ops exp_dmabuf_ops = {
	.map_dma_buf = mtk_map_dma_buf,
	.unmap_dma_buf = mtk_unmap_dma_buf,
	.release = mtk_release,
	.mmap = mtk_mmap, // for user space
};

static struct dma_buf *mtk_dma_buf_init(unsigned long long paddr, int size)
{
	DEFINE_DMA_BUF_EXPORT_INFO(exp_info);
	struct dma_buf *dmabuf = NULL;

	exp_info.ops = &exp_dmabuf_ops;
	exp_info.size = size;
	exp_info.flags = O_RDWR;
	exp_info.priv = (void *)paddr;

	dmabuf = dma_buf_export(&exp_info);
	if (IS_ERR_OR_NULL(dmabuf)) {
		pr_info("%s() couldn't export dma_buf", __func__);
	}
	return dmabuf;
}

int mtk_dsp_dmabuf_deinit(void)
{
/* Under the Linux dmabuf mechanism, when dma_buf_fd() generates a file descriptor (fd)
   and passes it to user space (APP), the lifecycle of the fd is managed by user space.
   When the APP closes the fd, the kernel automatically releases the file struct and
   the dma_buf reference count. When the reference count reaches 0, the memory is also
   automatically released. */
#if 0
	struct dma_buf *dmabuf = NULL;
	//int ret = 0;

	pr_info("%s() fd %d\n", __func__, dl_fd);

	// Find the dma_buf associated with the given virtual address
	dmabuf = dma_buf_get(dl_fd);
	if (IS_ERR_OR_NULL(dmabuf)) {
		pr_info("%s(), dma_buf_get fail, dl_fd %d\n", __func__, dl_fd);
	}

	// Close the file descriptor
	put_unused_fd(dl_fd);

	// Release the dma_buf
	if (dmabuf != NULL) {
		dma_buf_put(dmabuf);
	}
#endif

	pr_info("%s()+ fd %d\n", __func__, dl_fd);

	// Reset
	dl_fd = -1;

	return 0;
}
EXPORT_SYMBOL_GPL(mtk_dsp_dmabuf_deinit);


int mtk_dsp_dmabuf_init(void *vaddr, unsigned long long paddr, int size)
{
	struct dma_buf *dmabuf;

	pr_info("%s(), vaddr %p, paddr %llx, size %d\n", __func__, vaddr,
		paddr, size);

	// for DL
	dmabuf = mtk_dma_buf_init(paddr, size);
	if (!IS_ERR_OR_NULL(dmabuf)) {
		dl_fd = dma_buf_fd(dmabuf, O_CLOEXEC);
		pr_info("%s() fd %d\n", __func__, dl_fd);
	}

	return 0;
}
EXPORT_SYMBOL_GPL(mtk_dsp_dmabuf_init);



MODULE_DESCRIPTION("Mediatek Smart Phone PCM Operation");
MODULE_AUTHOR("Chih-Hao Chang <chih-hao.chang@mediatek.com>");
MODULE_IMPORT_NS("DMA_BUF");
MODULE_LICENSE("GPL v2");
