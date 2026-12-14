/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#ifndef __MTK_DISP_SPR2RGB_H__
#define __MTK_DISP_SPR2RGB_H__

#define MAX_REMAP_GAIN 4096
#define MAX_REDUCE_OFFSET 1023
#define SINGLE_REMAP_GAIN 10


enum mtk_oddmr_remap_user {
	REMAP_USER_OD, //0x1
	REMAP_USER_DMR, //0x2
	REMAP_USER_DBI, //0x4
	REMAP_USER_CUST, //0x8
	MAX_REMAP_USER_NUM,
};

enum mtk_oddmr_remap_ctrl {
	USER_REGISTER = 0x1,
	USER_UNREGISTER,
	USER_UPDATE,
	BL_CHG,
};

enum mtk_oddmr_spr2rgb_version {
	MTK_S2R_V1,
	MTK_S2R_V2,
	MTK_S2R_V3,
};

enum mtk_oddmr_remap_version {
	MTK_REMAP_V1,
	MTK_REMAP_V2,
};

struct mtk_oddmr_remap_user_info {
	enum mtk_oddmr_remap_user user;
	unsigned int reduce_offset;
	unsigned int remap_gain;
};

struct mtk_disp_oddmr_remap_data {
	unsigned int remap_user; //record whole registered user
	unsigned int cur_remap_gain; //for hw config
	unsigned int target_remap_gain; //final remap gain
	struct mtk_oddmr_remap_user_info user_info[MAX_REMAP_USER_NUM];
	unsigned int trs_step; //default 10
	unsigned int remap_update;
	unsigned int trs_en; //reamp gain transition ctrl flag
};

#endif
