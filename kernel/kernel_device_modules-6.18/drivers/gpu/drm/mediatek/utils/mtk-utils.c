// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include <linux/module.h>
#include <linux/types.h>
#include <linux/errno.h>
#include "mtk-utils.h"

int utils_dgb;
module_param(utils_dgb, int, 0644);

int utils_dbg_para[6];
int utils_dbg_para_n;
module_param_array(utils_dbg_para, int, &utils_dbg_para_n, 0644);

int utils_dbg_para_out[15];
int utils_dbg_para_out_n;
module_param_array(utils_dbg_para_out, int, &utils_dbg_para_out_n, 0644);

#define mtk_utils_log(fmt, args...) \
do { \
	if (utils_dgb) \
		pr_notice("[csc]" fmt, ##args);\
} while (0)

struct l_util_matrix_coeff_info {
	u32 kb;
	u32 kr;
	u32 kg;
	u32 com_kb;
	u32 com_kr;
	u32 p5_com_kb;
	u32 p5_com_kr;
};

struct l_util_matrix_coeff_info l_coeff_cfg[E_UTIL_MATRIX_COEF_MAX] = {
	[E_UTIL_MATRIX_COEF_BT709] = {4732, 13933, 46871, 60804, 51603, 30402, 25801},
	[E_UTIL_MATRIX_COEF_BT601] = {7471, 19595, 38470, 58065, 45941, 29032, 22970},
	[E_UTIL_MATRIX_COEF_BT2020] = {3886, 17216, 44434, 61650, 48320, 30825, 24160}};


static void _util_csc_range_value_calc(s32 csc[3][3], enum util_color_space yuv,
	u16 in_y, u16 in_c, u16 out_y, u16 out_c);
static void _util_csc_range_value_get(enum util_color_range range, enum util_color_space yuv,
	u8 depth, u16 *rety, u16 *retc);
static void _util_csc_offset_get(s32 off[3], enum util_color_space yuv, enum util_color_range range);
static void _util_csc_trans_precision(int ss, u8 sign_bit, u8 precision, s32 val_in, u16 *pval_out);
static void _matrix_inverse(s32 Minv[3][3], s32 M[3][3]);
static void _matrix_get(struct l_util_matrix_coeff_info *info, s32 M[3][3]);
static void _matrix_mult(s32 M1[3][3], s32 M2[3][3], s32 MRet[3][3]);
static void _matrix_dbg(struct util_matrix_cfg *in);

static char _util_csc_color_space_str(enum util_color_space yuv)
{
	if (yuv == E_UTIL_COLOR_SPACE_RGB)
		return 'R';
	else
		return 'Y';
}

static char _util_csc_color_range_str(enum util_color_range range)
{
	if (range == E_UTIL_COLOR_RANGE_FULL)
		return 'F';
	else
		return 'L';
}

static char *_util_csc_matrix_coeff_str(enum util_matrix_coef mc)
{
	if (mc == E_UTIL_MATRIX_COEF_BT709)
		return "709";
	else if (mc == E_UTIL_MATRIX_COEF_BT601)
		return "601";
	else
		return "2020";
}

static void _util_csc_range_value_calc(s32 csc[3][3], enum util_color_space yuv,
	u16 in_y, u16 in_c, u16 out_y, u16 out_c)
{
	if (yuv == E_UTIL_COLOR_SPACE_YUV) {
		csc[0][0] = csc[0][0] * out_y / in_y;
		csc[0][1] = csc[0][1] * out_c / in_c;
		csc[0][2] = csc[0][2] * out_c / in_c;
		csc[1][0] = csc[1][0] * out_y / in_y;
		csc[1][1] = csc[1][1] * out_c / in_c;
		csc[1][2] = csc[1][2] * out_c / in_c;
		csc[2][0] = csc[2][0] * out_y / in_y;
		csc[2][1] = csc[2][1] * out_c / in_c;
		csc[2][2] = csc[2][2] * out_c / in_c;
	} else {
		csc[0][0] = csc[0][0] * out_y / in_y;
		csc[0][1] = csc[0][1] * out_y / in_y;
		csc[0][2] = csc[0][2] * out_y / in_y;
		csc[1][0] = csc[1][0] * out_c / in_c;
		csc[1][1] = csc[1][1] * out_c / in_c;
		csc[1][2] = csc[1][2] * out_c / in_c;
		csc[2][0] = csc[2][0] * out_c / in_c;
		csc[2][1] = csc[2][1] * out_c / in_c;
		csc[2][2] = csc[2][2] * out_c / in_c;
	}
}

static void _util_csc_range_value_get(enum util_color_range range, enum util_color_space yuv,
	u8 depth, u16 *rety, u16 *retc)
{
	u16 ret_y, ret_c;

	if (range == E_UTIL_COLOR_RANGE_FULL) {
		ret_y = (depth == 8)? 1020:1023;
		ret_c = (depth == 8)? 1020:1023;
	} else {
		ret_y = 876;
		ret_c = (yuv == E_UTIL_COLOR_SPACE_YUV)? 896:876;
	}
	if (rety)
		*rety = ret_y;
	if (retc)
		*retc = ret_c;
}

static void _util_csc_offset_get(s32 off[3], enum util_color_space yuv, enum util_color_range range)
{
	if (yuv == E_UTIL_COLOR_SPACE_YUV) {
		off[0] = (range == E_UTIL_COLOR_RANGE_LIMIT)?4096:0;
		off[1] = 32768;
		off[2] = 32768;
	} else {
		off[0] = (range == E_UTIL_COLOR_RANGE_LIMIT)?4096:0;
		off[1] = (range == E_UTIL_COLOR_RANGE_LIMIT)?4096:0;
		off[2] = (range == E_UTIL_COLOR_RANGE_LIMIT)?4096:0;
	}
}

static void _util_csc_trans_precision(int ss, u8 sign_bit, u8 precision, s32 val_in, u16 *pval_out)
{
	s32 tmp = 0;
	u16 val_out;

	if (val_in < 0) {
		tmp = -val_in;
		tmp = 0 - ((tmp  + (1 << (15 - precision)))>> (16 - precision));
		val_out = tmp & ((1 << (sign_bit+1)) - 1);
	} else {
		val_out = (val_in + (1 << (15 - precision))) >> (16 - precision);
		if ((ss < 0) && (val_out > 0))
			val_out = (1 << (sign_bit)) - val_out;
	}
	if (pval_out)
		*pval_out = val_out;
}

static void _matrix_inverse(s32 Minv[3][3], s32 M[3][3])
{
	s32 a = M[0][0];
	s32 b = M[0][1];
	s32 c = M[0][2];
	s32 d = M[1][0];
	s32 e = M[1][1];
	s32 f = M[1][2];
	s32 g = M[2][0];
	s32 h = M[2][1];
	s32 i = M[2][2];

	s64 ei_fh = (s64)e * i - (s64)f * h; // a b c a
	s64 fg_di = (s64)f * g - (s64)d * i; // d e f d
	s64 dh_eg = (s64)d * h - (s64)e * g; // g h i g
	s64 hc_ib = (s64)h * c - (s64)i * b; // a b c a
	s64 ia_gc = (s64)i * a - (s64)g * c;
	s64 gb_ha = (s64)g * b - (s64)h * a;
	s64 bf_ce = (s64)b * f - (s64)c * e;
	s64 cd_af = (s64)c * d - (s64)a * f;
	s64 ae_bd = (s64)a * e - (s64)b * d;

	s64 det = a * ei_fh + b * fg_di + c * dh_eg;

	u64 absEifh = (ei_fh > 0) ? ei_fh : ei_fh * (-1);
	u64 absFgdi = (fg_di > 0) ? fg_di : fg_di * (-1);
	u64 absDheg = (dh_eg > 0) ? dh_eg : dh_eg * (-1);
	u64 absHcib = (hc_ib > 0) ? hc_ib : hc_ib * (-1);
	u64 absIagc = (ia_gc > 0) ? ia_gc : ia_gc * (-1);
	u64 absGbha = (gb_ha > 0) ? gb_ha : gb_ha * (-1);
	u64 absBfce = (bf_ce > 0) ? bf_ce : bf_ce * (-1);
	u64 absCdaf = (cd_af > 0) ? cd_af : cd_af * (-1);
	u64 absAebd = (ae_bd > 0) ? ae_bd : ae_bd * (-1);

	u64 absDet = (det == 0)? 1: ((det > 0)?det:(-det));

	Minv[0][0] = (s32)((absEifh << (28)) / absDet);
	Minv[1][0] = (s32)((absFgdi << (28)) / absDet);
	Minv[2][0] = (s32)((absDheg << (28)) / absDet);
	Minv[0][1] = (s32)((absHcib << (28)) / absDet);
	Minv[1][1] = (s32)((absIagc << (28)) / absDet);
	Minv[2][1] = (s32)((absGbha << (28)) / absDet);
	Minv[0][2] = (s32)((absBfce << (28)) / absDet);
	Minv[1][2] = (s32)((absCdaf << (28)) / absDet);
	Minv[2][2] = (s32)((absAebd << (28)) / absDet);

	Minv[0][0] = Minv[0][0] << (4);
	Minv[1][0] = Minv[1][0] << (4);
	Minv[2][0] = Minv[2][0] << (4);
	Minv[0][1] = Minv[0][1] << (4);
	Minv[1][1] = Minv[1][1] << (4);
	Minv[2][1] = Minv[2][1] << (4);
	Minv[0][2] = Minv[0][2] << (4);
	Minv[1][2] = Minv[1][2] << (4);
	Minv[2][2] = Minv[2][2] << (4);

	Minv[0][0] = ((ei_fh >= 0 && det >= 0) || (ei_fh < 0 && det < 0)) ? Minv[0][0] : -1 * Minv[0][0];
	Minv[1][0] = ((fg_di >= 0 && det >= 0) || (fg_di < 0 && det < 0)) ? Minv[1][0] : -1 * Minv[1][0];
	Minv[2][0] = ((dh_eg >= 0 && det >= 0) || (dh_eg < 0 && det < 0)) ? Minv[2][0] : -1 * Minv[2][0];
	Minv[0][1] = ((hc_ib >= 0 && det >= 0) || (hc_ib < 0 && det < 0)) ? Minv[0][1] : -1 * Minv[0][1];
	Minv[1][1] = ((ia_gc >= 0 && det >= 0) || (ia_gc < 0 && det < 0)) ? Minv[1][1] : -1 * Minv[1][1];
	Minv[2][1] = ((gb_ha >= 0 && det >= 0) || (gb_ha < 0 && det < 0)) ? Minv[2][1] : -1 * Minv[2][1];
	Minv[0][2] = ((bf_ce >= 0 && det >= 0) || (bf_ce < 0 && det < 0)) ? Minv[0][2] : -1 * Minv[0][2];
	Minv[1][2] = ((cd_af >= 0 && det >= 0) || (cd_af < 0 && det < 0)) ? Minv[1][2] : -1 * Minv[1][2];
	Minv[2][2] = ((ae_bd >= 0 && det >= 0) || (ae_bd < 0 && det < 0)) ? Minv[2][2] : -1 * Minv[2][2];
}

static void _matrix_get(struct l_util_matrix_coeff_info *info, s32 M[3][3])
{
	M[0][0] = info->kr;
	M[0][1] = info->kg;
	M[0][2] = info->kb;
	M[1][0] = (s32)((((s64)(-32768) * (s64)info->kr) - ((s64)info->p5_com_kb)) / info->com_kb);
	M[1][1] = (s32)((((s64)(-32768) * (s64)info->kg) - ((s64)info->p5_com_kb)) / info->com_kb);
	M[1][2] = 32768;
	M[2][0] = 32768;
	M[2][1] = (s32)((((s64)(-32768) * (s64)info->kg) - ((s64)info->p5_com_kr)) / info->com_kr);
	M[2][2] = (s32)((((s64)(-32768) * (s64)info->kb) - ((s64)info->p5_com_kr)) / info->com_kr);
}

static void _matrix_mult(s32 M1[3][3], s32 M2[3][3], s32 MRet[3][3])
{
	int i, j;
	s64 tmp;

	for (i = 0; i < 3; i++) {
		for (j = 0; j < 3; j++) {
			tmp = (s64)M1[i][0] * M2[0][j] + (s64)M1[i][1] * M2[1][j] + (s64)M1[i][2] * M2[2][j];
			tmp = (tmp + 32768) / 65536;
			MRet[i][j] = (s32) tmp;
		}
	}
}

static void _matrix_dbg(struct util_matrix_cfg *in)
{
	if (utils_dgb <= 0)
		return;

	if (utils_dbg_para_n != 6)
		return;

	if ((utils_dbg_para[0] >= 0) && (utils_dbg_para[0] < E_UTIL_COLOR_SPACE_MAX))
		in->front.color_space = utils_dbg_para[0];

	if ((utils_dbg_para[1] >= 0) && (utils_dbg_para[1] < E_UTIL_COLOR_SPACE_MAX))
		in->end.color_space = utils_dbg_para[1];

	if ((utils_dbg_para[2] >= 0) && (utils_dbg_para[2] < E_UTIL_COLOR_RANGE_MAX))
		in->front.range = utils_dbg_para[2];

	if ((utils_dbg_para[3] >= 0) && (utils_dbg_para[3] < E_UTIL_COLOR_RANGE_MAX))
		in->end.range = utils_dbg_para[3];

	if ((utils_dbg_para[4] >= 0) && (utils_dbg_para[4] < E_UTIL_MATRIX_COEF_MAX))
		in->front.coeff = utils_dbg_para[4];

	if ((utils_dbg_para[5] >= 0) && (utils_dbg_para[5] < E_UTIL_MATRIX_COEF_MAX))
		in->end.coeff = utils_dbg_para[5];
}


static void _matrix_dbg_out(struct util_matrix_info *out)
{
	if (utils_dgb <= 0)
		return;

	if (utils_dbg_para_out_n != 15)
		return;

	out->i0 = utils_dbg_para_out[0];
	out->i1 = utils_dbg_para_out[1];
	out->i2 = utils_dbg_para_out[2];
	out->o0 = utils_dbg_para_out[3];
	out->o1 = utils_dbg_para_out[4];
	out->o2 = utils_dbg_para_out[5];
	out->c00 = utils_dbg_para_out[6];
	out->c01 = utils_dbg_para_out[7];
	out->c02 = utils_dbg_para_out[8];
	out->c10 = utils_dbg_para_out[9];
	out->c11 = utils_dbg_para_out[10];
	out->c12 = utils_dbg_para_out[11];
	out->c20 = utils_dbg_para_out[12];
	out->c21 = utils_dbg_para_out[13];
	out->c22 = utils_dbg_para_out[14];
}

int utils_matrix_generator(struct util_matrix_cfg *in, struct util_matrix_info *out)
{
	s32 csc_coef1[3][3] = {{65536, 0, 0}, {0, 65536, 0}, {0, 0, 65536}};
	s32 csc_coef2[3][3] = {{65536, 0, 0}, {0, 65536, 0}, {0, 0, 65536}};
	s32 csc_coeff[3][3] = {{65536, 0, 0}, {0, 65536, 0}, {0, 0, 65536}};
	s32 pre_off[3];
	s32 post_off[3];
	struct l_util_matrix_coeff_info *info;
	struct l_util_matrix_coeff_info *info1;
	u16 in_y, in_c, out_y, out_c;

	if ((in == NULL) || (out == NULL) || (in->front.coeff >= E_UTIL_MATRIX_COEF_MAX)) {
		mtk_utils_log("invalid input: %p %p coeff:%u\n", in, out, (in)?(in->front.coeff):0xff);
		return -EINVAL;
	}

	_matrix_dbg(in);

	mtk_utils_log("color :%c%c%s.%u %c%c%s.%u format:%u %u %u %u %u %u\n",
		_util_csc_color_space_str(in->front.color_space),
		_util_csc_color_range_str(in->front.range),
		_util_csc_matrix_coeff_str(in->front.coeff), in->front.bit_depth,
		_util_csc_color_space_str(in->end.color_space),
		_util_csc_color_range_str(in->end.range),
		_util_csc_matrix_coeff_str(in->end.coeff), in->end.bit_depth,
		in->prev_vector_sign_bit, in->prev_vector_precision,
		in->coef_sign_bit, in->coef_precision,
		in->post_vector_sign_bit, in->post_vector_precision);

	if (in->front.color_space != in->end.color_space) {
		if (in->front.color_space == E_UTIL_COLOR_SPACE_YUV)
			info = &l_coeff_cfg[in->front.coeff];
		else
			info = &l_coeff_cfg[in->end.coeff];
		_matrix_get(info, csc_coeff);
		if (in->front.color_space == E_UTIL_COLOR_SPACE_YUV)
			_matrix_inverse(csc_coeff, csc_coeff);
	} else if ((in->front.color_space == E_UTIL_COLOR_SPACE_YUV) && (in->front.coeff != in->end.coeff)) {
		info = &l_coeff_cfg[in->front.coeff];
		_matrix_get(info, csc_coef1);
		_matrix_inverse(csc_coef1, csc_coef1);
		info1 = &l_coeff_cfg[in->end.coeff];
		_matrix_get(info1, csc_coef2);
		_matrix_mult(csc_coef2, csc_coef1, csc_coeff);
	}

	_util_csc_range_value_get(in->front.range, in->front.color_space, in->front.bit_depth, &in_y, &in_c);
	_util_csc_range_value_get(in->end.range, in->end.color_space, in->end.bit_depth, &out_y, &out_c);
	_util_csc_range_value_calc(csc_coeff, in->front.color_space, in_y, in_c, out_y, out_c);

	_util_csc_offset_get(pre_off, in->front.color_space, in->front.range);
	_util_csc_offset_get(post_off, in->end.color_space, in->end.range);

	if ((in->front.color_space == in->end.color_space) && (in->front.range == in->end.range)
		&& (in->front.coeff == in->end.coeff) && (in->front.bit_depth == in->end.bit_depth)) {
		memset(pre_off, 0, sizeof(pre_off));
		memset(post_off, 0, sizeof(post_off));
	}
	_util_csc_trans_precision(-1, in->prev_vector_sign_bit, in->prev_vector_precision, pre_off[0], &out->i0);
	_util_csc_trans_precision(-1, in->prev_vector_sign_bit, in->prev_vector_precision, pre_off[1], &out->i1);
	_util_csc_trans_precision(-1, in->prev_vector_sign_bit, in->prev_vector_precision, pre_off[2], &out->i2);

	_util_csc_trans_precision(1, in->post_vector_sign_bit, in->post_vector_precision, post_off[0], &out->o0);
	_util_csc_trans_precision(1, in->post_vector_sign_bit, in->post_vector_precision, post_off[1], &out->o1);
	_util_csc_trans_precision(1, in->post_vector_sign_bit, in->post_vector_precision, post_off[2], &out->o2);

	_util_csc_trans_precision(1, in->coef_sign_bit, in->coef_precision, csc_coeff[0][0], &out->c00);
	_util_csc_trans_precision(1, in->coef_sign_bit, in->coef_precision, csc_coeff[0][1], &out->c01);
	_util_csc_trans_precision(1, in->coef_sign_bit, in->coef_precision, csc_coeff[0][2], &out->c02);
	_util_csc_trans_precision(1, in->coef_sign_bit, in->coef_precision, csc_coeff[1][0], &out->c10);
	_util_csc_trans_precision(1, in->coef_sign_bit, in->coef_precision, csc_coeff[1][1], &out->c11);
	_util_csc_trans_precision(1, in->coef_sign_bit, in->coef_precision, csc_coeff[1][2], &out->c12);
	_util_csc_trans_precision(1, in->coef_sign_bit, in->coef_precision, csc_coeff[2][0], &out->c20);
	_util_csc_trans_precision(1, in->coef_sign_bit, in->coef_precision, csc_coeff[2][1], &out->c21);
	_util_csc_trans_precision(1, in->coef_sign_bit, in->coef_precision, csc_coeff[2][2], &out->c22);

	_matrix_dbg_out(out);
	mtk_utils_log("coeff: %u %u %u %u %u %u %u %u %u prev: %u %u %u post: %u %u %u\n",
	out->c00, out->c01, out->c02, out->c10, out->c11, out->c12, out->c20, out->c21, out->c22,
	out->i0, out->i1, out->i2, out->o0, out->o1, out->o2);

	return 0;
}

