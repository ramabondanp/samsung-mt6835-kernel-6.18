/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __PKVM_TMEM_HYP_H__
#define __PKVM_TMEM_HYP_H__

#include <asm/kvm_pkvm_module.h>
#include "include/mod_debug.h"

#define CALL_FROM_OPS(fn, ...) tmem_ops->fn(__VA_ARGS__)

extern const struct pkvm_module_ops *tmem_ops;

#endif /* __PKVM_TMEM_HYP_H__ */
