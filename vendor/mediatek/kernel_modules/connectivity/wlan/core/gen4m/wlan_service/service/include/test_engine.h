/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#ifndef __TEST_ENGINE_H__
#define __TEST_ENGINE_H__

#include "operation.h"

/*****************************************************************************
 *	Macrolog_dump
 *****************************************************************************/
#define engine_min(_a, _b) ((_a > _b) ? _b : _a)

#define engine_max(_a, _b) ((_a > _b) ? _a : _b)

#define engine_ceil(_a, _b) (((_a%_b) > 0) ? ((_a/_b)+1) : (_a/_b))

#define TEST_ANT_USER_DEF 0x80000000

/*****************************************************************************
 *	Enum value definition
 *****************************************************************************/

/*****************************************************************************
 *	Data struct definition
 *****************************************************************************/
struct test_he_ru_const {
	u_int32	max_index;
	u_int16	sd;		/* data subcarriers */
	u_int16	sd_d;		/* data subcarriers for DCM */
	u_int16	sd_s;		/* data subcarriers short */
	u_int16	sd_s_d;		/* data subcarriers short for DCM*/
};

/*****************************************************************************
 *	Function declaration
 *****************************************************************************/

#endif /* __TEST_ENGINE_H__ */
