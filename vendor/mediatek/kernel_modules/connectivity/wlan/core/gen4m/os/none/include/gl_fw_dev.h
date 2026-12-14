/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#ifndef _GL_FW_DEV_H_
#define _GL_FW_DEV_H_

extern ssize_t wifi_index_fwlog_write(struct GLUE_INFO *prGlueInfo,
	char *buf, size_t count);
int FwLogDevInitAll(void);
int FwLogDevUninitAll(void);

#endif
