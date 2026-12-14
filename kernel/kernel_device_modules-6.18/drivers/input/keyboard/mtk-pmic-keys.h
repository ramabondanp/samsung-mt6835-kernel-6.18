/* SPDX-License-Identifier: GPL-2.0 */

/*
 *
 * Copyright (c) 2025 MediaTek Inc.
 *
 */

#ifndef MTK_PMIC_KEYS_H
#define MTK_PMIC_KEYS_H

extern int last_key_get(bool mode);
extern int last_key_set(bool mode);
extern int ktf_mtk_pmic_kpd_test(char *str);

#endif
