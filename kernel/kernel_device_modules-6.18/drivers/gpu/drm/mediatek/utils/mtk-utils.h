/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2023 MediaTek Inc.
 * Author: Iris-sc Yang <iris-sc.yang@mediatek.com>
 */

#ifndef __MTK_UTILS_H__
#define __MTK_UTILS_H__

enum util_color_space {
	E_UTIL_COLOR_SPACE_RGB,
	E_UTIL_COLOR_SPACE_YUV,
	E_UTIL_COLOR_SPACE_MAX
};

enum util_color_range {
	E_UTIL_COLOR_RANGE_LIMIT,
	E_UTIL_COLOR_RANGE_FULL,
	E_UTIL_COLOR_RANGE_MAX
};

enum util_matrix_coef {
	E_UTIL_MATRIX_COEF_BT709,
	E_UTIL_MATRIX_COEF_BT601,
	E_UTIL_MATRIX_COEF_BT2020,
	E_UTIL_MATRIX_COEF_MAX
};

struct util_matrix_param {
	u8 bit_depth;
	enum util_color_space color_space;
	enum util_color_range range;
	enum util_matrix_coef coeff;
};


struct util_matrix_cfg {
	struct util_matrix_param front;
	struct util_matrix_param end;

	/* value format */
	u8 prev_vector_sign_bit;
	u8 prev_vector_precision;
	u8 coef_sign_bit;
	u8 coef_precision;
	u8 post_vector_sign_bit;
	u8 post_vector_precision;

};

struct util_matrix_info {
	/* pre-add vector */
	u16 i0, i1, i2;
	/* post-add vector */
	u16 o0, o1, o2;
	/* matrix coefficient */
	u16 c00, c01, c02;
	u16 c10, c11, c12;
	u16 c20, c21, c22;
};

int utils_matrix_generator(struct util_matrix_cfg *in, struct util_matrix_info *out);

#endif
