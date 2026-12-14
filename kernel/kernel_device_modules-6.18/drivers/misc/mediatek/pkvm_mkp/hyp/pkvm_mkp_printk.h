/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#ifndef __PKVM_MKP_PRINTK_H
#define __PKVM_MKP_PRINTK_H

#include "handle.h"
#include <mod_debug.h>

#define CALL_FROM_OPS(fn, ...) module_ops->fn(__VA_ARGS__)

#endif
