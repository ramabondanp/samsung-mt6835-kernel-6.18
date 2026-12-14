/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2020 MediaTek Inc.
 */
#ifndef __MVPU_ZRAM_H__
#define __MVPU_ZRAM_H__

#include "apu.h"

int mvpu_zram_init(void);
int mvpu_zram_buffer_init(struct mtk_apu *apu);

#endif /* __MVPU_ZRAM_H__ */
