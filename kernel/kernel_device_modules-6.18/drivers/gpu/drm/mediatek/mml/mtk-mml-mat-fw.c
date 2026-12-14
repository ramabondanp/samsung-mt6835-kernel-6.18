// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <linux/module.h>

#include "mtk-mml-mat-fw.h"

#include "mtk-mml-color.h"

#include "utils/mtk-utils.h"

/* force all on */
int mml_mat_fw;
module_param(mml_mat_fw, int, 0644);
EXPORT_SYMBOL(mml_mat_fw);

/* force single on */
int mml_mat_fw_rdma;
module_param(mml_mat_fw_rdma, int, 0644);
int mml_mat_fw_rrot;
module_param(mml_mat_fw_rrot, int, 0644);
int mml_mat_fw_wrot;
module_param(mml_mat_fw_wrot, int, 0644);

int mml_mat_msg;
module_param(mml_mat_msg, int, 0644);

static inline u16 _neg(u16 n, u16 b)
{
	return n >> (b - 1) & 1;
}

static inline u16 _abs(u16 s, u16 n, u16 b)
{
	return s ? (1 << b) - n : n;
}

static inline s32 _sn(u16 s, u16 n)
{
	return s ? -n : n;
}

static inline char _s(u16 s)
{
	return s ? '-' : ' ';
}

static inline u32 _i(u16 n, u16 p)
{
	return n >> p;
}

static inline u32 _d(u32 n, u32 p, u32 d)
{
	return (n & (1 << p) - 1) * d >> p;
}

void mml_mat_dump(const char *prefix, const struct mml_ycbcr_mat *m)
{
	struct mml_ycbcr_mat s, n;

	s.i0 = _neg(m->i0, m->vector_sign_bit);
	s.i1 = _neg(m->i1, m->vector_sign_bit);
	s.i2 = _neg(m->i2, m->vector_sign_bit);
	s.o0 = _neg(m->o0, m->vector_sign_bit);
	s.o1 = _neg(m->o1, m->vector_sign_bit);
	s.o2 = _neg(m->o2, m->vector_sign_bit);
	s.c00 = _neg(m->c00, m->coef_sign_bit);
	s.c01 = _neg(m->c01, m->coef_sign_bit);
	s.c02 = _neg(m->c02, m->coef_sign_bit);
	s.c10 = _neg(m->c10, m->coef_sign_bit);
	s.c11 = _neg(m->c11, m->coef_sign_bit);
	s.c12 = _neg(m->c12, m->coef_sign_bit);
	s.c20 = _neg(m->c20, m->coef_sign_bit);
	s.c21 = _neg(m->c21, m->coef_sign_bit);
	s.c22 = _neg(m->c22, m->coef_sign_bit);
	n.i0 = _abs(s.i0, m->i0, m->vector_sign_bit);
	n.i1 = _abs(s.i1, m->i1, m->vector_sign_bit);
	n.i2 = _abs(s.i2, m->i2, m->vector_sign_bit);
	n.o0 = _abs(s.o0, m->o0, m->vector_sign_bit);
	n.o1 = _abs(s.o1, m->o1, m->vector_sign_bit);
	n.o2 = _abs(s.o2, m->o2, m->vector_sign_bit);
	n.c00 = _abs(s.c00, m->c00, m->coef_sign_bit);
	n.c01 = _abs(s.c01, m->c01, m->coef_sign_bit);
	n.c02 = _abs(s.c02, m->c02, m->coef_sign_bit);
	n.c10 = _abs(s.c10, m->c10, m->coef_sign_bit);
	n.c11 = _abs(s.c11, m->c11, m->coef_sign_bit);
	n.c12 = _abs(s.c12, m->c12, m->coef_sign_bit);
	n.c20 = _abs(s.c20, m->c20, m->coef_sign_bit);
	n.c21 = _abs(s.c21, m->c21, m->coef_sign_bit);
	n.c22 = _abs(s.c22, m->c22, m->coef_sign_bit);

	mat_msg(
		"%sc00=%5d, c01=%5d, c02=%5d, i0=%4d, o0=%4d,  [[%c%d.%05d, %c%d.%05d, %c%d.%05d],   [v0   %c%d.%04d,   [%c%d.%04d,",
		prefix, _sn(s.c00, n.c00), _sn(s.c01, n.c01), _sn(s.c02, n.c02),
		_sn(s.i0, n.i0), _sn(s.o0, n.o0),
		_s(s.c00), _i(n.c00, m->coef_precision), _d(n.c00, m->coef_precision, 100000),
		_s(s.c01), _i(n.c01, m->coef_precision), _d(n.c01, m->coef_precision, 100000),
		_s(s.c02), _i(n.c02, m->coef_precision), _d(n.c02, m->coef_precision, 100000),
		_s(s.i0), _i(n.i0, m->vector_precision), _d(n.i0, m->vector_precision, 10000),
		_s(s.o0), _i(n.o0, m->vector_precision), _d(n.o0, m->vector_precision, 10000));
	mat_msg(
		"%sc10=%5d, c11=%5d, c12=%5d, i1=%4d, o1=%4d,   [%c%d.%05d, %c%d.%05d, %c%d.%05d], x  v1 + %c%d.%04d, +  %c%d.%04d,",
		prefix, _sn(s.c10, n.c10), _sn(s.c11, n.c11), _sn(s.c12, n.c12),
		_sn(s.i1, n.i1), _sn(s.o1, n.o1),
		_s(s.c10), _i(n.c10, m->coef_precision), _d(n.c10, m->coef_precision, 100000),
		_s(s.c11), _i(n.c11, m->coef_precision), _d(n.c11, m->coef_precision, 100000),
		_s(s.c12), _i(n.c12, m->coef_precision), _d(n.c12, m->coef_precision, 100000),
		_s(s.i1), _i(n.i1, m->vector_precision), _d(n.i1, m->vector_precision, 10000),
		_s(s.o1), _i(n.o1, m->vector_precision), _d(n.o1, m->vector_precision, 10000));
	mat_msg(
		"%sc20=%5d, c21=%5d, c22=%5d, i2=%4d, o2=%4d,   [%c%d.%05d, %c%d.%05d, %c%d.%05d]]    v2   %c%d.%04d]    %c%d.%04d]",
		prefix, _sn(s.c20, n.c20), _sn(s.c21, n.c21), _sn(s.c22, n.c22),
		_sn(s.i2, n.i2), _sn(s.o2, n.o2),
		_s(s.c20), _i(n.c20, m->coef_precision), _d(n.c20, m->coef_precision, 100000),
		_s(s.c21), _i(n.c21, m->coef_precision), _d(n.c21, m->coef_precision, 100000),
		_s(s.c22), _i(n.c22, m->coef_precision), _d(n.c22, m->coef_precision, 100000),
		_s(s.i2), _i(n.i2, m->vector_precision), _d(n.i2, m->vector_precision, 10000),
		_s(s.o2), _i(n.o2, m->vector_precision), _d(n.o2, m->vector_precision, 10000));
}


static enum util_matrix_coef mml_mat_coef_to_util(enum mml_ycbcr_encoding ycbcr_enc)
{
	enum util_matrix_coef util_coef;

	switch (ycbcr_enc) {
	case MML_YCBCR_ENC_BT709:
		util_coef = E_UTIL_MATRIX_COEF_BT709;
		break;
	case MML_YCBCR_ENC_BT2020:
	case MML_YCBCR_ENC_BT2020_CON:
		util_coef = E_UTIL_MATRIX_COEF_BT2020;
		break;
	default:
		util_coef = E_UTIL_MATRIX_COEF_BT601;
		break;
	}

	return util_coef;
}


int mat_fw(struct mat_fw_in *in, struct mat_fw_out *out)
{
	struct util_matrix_cfg gen_in;
	struct util_matrix_info gen_out;

	gen_in.front.bit_depth = in->src.pixel_bit;
	gen_in.front.color_space = in->src.is_yuv ?
		E_UTIL_COLOR_SPACE_YUV : E_UTIL_COLOR_SPACE_RGB;
	gen_in.front.range = (in->src.color.color_range == MML_COLOR_RANGE_LIMITED) ?
		E_UTIL_COLOR_RANGE_LIMIT : E_UTIL_COLOR_RANGE_FULL;
	gen_in.front.coeff = mml_mat_coef_to_util(in->src.color.ycbcr_enc);

	gen_in.end.bit_depth = in->dest.pixel_bit;
	gen_in.end.color_space = in->dest.is_yuv ?
		E_UTIL_COLOR_SPACE_YUV : E_UTIL_COLOR_SPACE_RGB;
	gen_in.end.range = (in->dest.color.color_range == MML_COLOR_RANGE_LIMITED) ?
		E_UTIL_COLOR_RANGE_LIMIT : E_UTIL_COLOR_RANGE_FULL;
	gen_in.end.coeff = mml_mat_coef_to_util(in->dest.color.ycbcr_enc);

	gen_in.prev_vector_sign_bit = in->vector_sign_bit;
	gen_in.prev_vector_precision = in->vector_precision;
	gen_in.post_vector_sign_bit = in->vector_sign_bit;
	gen_in.post_vector_precision = in->vector_precision;
	gen_in.coef_sign_bit = in->coef_sign_bit;
	gen_in.coef_precision = in->coef_precision;
	utils_matrix_generator(&gen_in, &gen_out);

	out->mat.i0 = gen_out.i0;
	out->mat.i1 = gen_out.i1;
	out->mat.i2 = gen_out.i2;
	out->mat.o0 = gen_out.o0;
	out->mat.o1 = gen_out.o1;
	out->mat.o2 = gen_out.o2;
	out->mat.c00 = gen_out.c00;
	out->mat.c01 = gen_out.c01;
	out->mat.c02 = gen_out.c02;
	out->mat.c10 = gen_out.c10;
	out->mat.c11 = gen_out.c11;
	out->mat.c12 = gen_out.c12;
	out->mat.c20 = gen_out.c20;
	out->mat.c21 = gen_out.c21;
	out->mat.c22 = gen_out.c22;

	return 0;
}

MODULE_DESCRIPTION("MTK MML MAT FW");
MODULE_LICENSE("GPL");
