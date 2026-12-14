/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file  uni_fw_dl.h
 */

#ifndef _CONNFEM_H
#define _CONNFEM_H

#if (CFG_SUPPORT_CONNFEM == 1)
#include "connfem_api.h"

void connfemDataDL(struct ADAPTER *prAdapter);
#endif /* CFG_SUPPORT_CONNFEM */
#endif /* _CONNFEM_H */
