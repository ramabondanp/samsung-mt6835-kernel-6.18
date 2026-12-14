/* SPDX-License-Identifier: GPL-2.0 */
/*
 * mtk-mmap-ion.h  --  Mediatek Smart Phone PCM Operation
 *
 * Copyright (c) 2017 MediaTek Inc.
 * Author: Chih-Hao Chang <chih-hao.chang@mediatek.com>
 */

#ifndef _MTK_DSP_MMAP_ION_H_
#define _MTK_DSP_MMAP_ION_H_

#define MMAP_BUFFER_SIZE    (24*1024)



int mtk_dsp_get_mmap_dl_fd(void);
int mtk_dsp_dmabuf_init(void *vaddr, unsigned long long paddr, int size);
int mtk_dsp_dmabuf_deinit(void);



#endif

