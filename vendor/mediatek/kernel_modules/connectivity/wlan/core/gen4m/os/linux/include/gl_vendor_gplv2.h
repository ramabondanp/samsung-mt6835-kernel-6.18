/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#ifndef _GL_VENDOR_GPLV2_H
#define _GL_VENDOR_GPLV2_H

#if (CFG_SUPPORT_GPLV2 == 1)

int mtk_cfg80211_vendor_iw_cmd(struct wiphy *wiphy,
	struct wireless_dev *wdev, const void *data, int data_len);

#endif /* (CFG_SUPPORT_GPLV2 == 1) */

#endif /* _GL_VENDOR_GPLV2_H */
