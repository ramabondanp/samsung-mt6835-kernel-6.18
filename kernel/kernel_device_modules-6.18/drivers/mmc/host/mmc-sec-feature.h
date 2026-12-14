// SPDX-License-Identifier: GPL-2.0
/*
 * Samsung Specific feature
 *
 * Copyright (C) 2026 Samsung Electronics Co., Ltd.
 *
 * Authors:
 *  Storage Driver <storage.sec@samsung.com>
 */
#ifndef __MMC_SEC_FEATURE_H__
#define __MMC_SEC_FEATURE_H__

#include <linux/mmc/host.h>

void mmc_sec_set_features(struct mmc_host *mmc, int id);
void mmc_sec_remove_features(struct mmc_host *mmc);

void mmc_sec_check_req_err(struct mmc_host *mmc, struct mmc_request *mrq);
void mmc_sec_card_event(struct mmc_host *mmc);

#endif
