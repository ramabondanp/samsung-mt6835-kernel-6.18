// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023 MediaTek Inc.
 * Author: Chirs-YC Chen <chris-yc.chen@mediatek.com>
 */

#include "mtk-mml-dpc.h"
#include "mtk-mml-core.h"
#include "mtk-mml-mmp.h"

/* min HRT bandwidth (MB/s) for rrot1 to raise mminfra opp */
#define MML_RROT1_HRT_MIN_BW	4906

int mml_dl_dpc = MML_DPC_PKT_VOTE;
module_param(mml_dl_dpc, int, 0644);

static struct dpc_funcs mml_dpc_funcs;
static enum mtk_dpc_version mml_dpc_version;

enum mml_dpc_sys_info {
	SYS_TO_DPC_SUBSYS,
	DISP_VIDLE_USER,
	MML_DPC_SYS_INFO_CNT,
};

static const u32 mml_dpc_sys_map[mml_max_sys][MML_DPC_SYS_INFO_CNT] = {
	[mml_sys_tile] = { DPC_SUBSYS_MML0, DISP_VIDLE_USER_MML0 },
	[mml_sys_frame] = { DPC_SUBSYS_MML1, DISP_VIDLE_USER_MML1 },
};

static const u32 mml_dpc_sys_map_v3[mml_max_sys][MML_DPC_SYS_INFO_CNT] = {
	[mml_sys_tile] = { DPC3_SUBSYS_MML0, DISP_VIDLE_USER_MML0 },
	[mml_sys_frame] = { DPC3_SUBSYS_MML1, DISP_VIDLE_USER_MML1 },
	[mml_sys_dma] = { DPC3_SUBSYS_MML2, DISP_VIDLE_USER_MML2 },
};

static const u32 mml_dpc_sys_map_v3_2[mml_max_sys][MML_DPC_SYS_INFO_CNT] = {
	[mml_sys_tile] = { DPC4_SUBSYS_MML2, DISP_VIDLE_USER_MML2 },
	[mml_sys_frame] = { DPC4_SUBSYS_MML1, DISP_VIDLE_USER_MML1 },
	[mml_sys_dma] = { DPC4_SUBSYS_MML2, DISP_VIDLE_USER_MML2 },
};

enum mml_dpc_larb_info {
	MML_LARB_ID,
	LARB_TO_DPC_SUBSYS,
	DPC_CHANNEL_ID_SRT_R,
	DPC_CHANNEL_ID_SRT_W,
	DPC_CHANNEL_ID_HRT_R,
	DPC_CHANNEL_ID_HRT_W,
	DPC_CHANNEL_ID_HRT_MIN,
	MML_DPC_LARB_INFO_CNT,
};

/* Describe the mapping information of each larb.
 * Including LARB_ID, DPC_SUBSYS, CHANNEL_ID_SRT_R, CHANNEL_ID_SRT_W, CHANNEL_ID_HRT_R, CHANNEL_ID_HRT_W
 * larb_idx mapping from mml-mt6xxx.h MML_LARBXX_IDX
 */

/* before mt6993 [larb2, larb3] */
static const u32 mml_dpc_larb_map[MML_MAX_LARB][MML_DPC_LARB_INFO_CNT] = {
/* LARB_ID, DPC_SUBSYS, CHANNEL_ID_SRT_R, CHANNEL_ID_SRT_W, CHANNEL_ID_HRT_R, CHANNEL_ID_HRT_W */
	{ 2, DPC_SUBSYS_MML0, 0, 1, 2, 3 },
	{ 3, DPC_SUBSYS_MML1, 8, 9, 10, 11 },
};

/* mt6993 [larb2, larb3, larb56, larb57, larb58] DPC3 */
static const u32 mml_dpc_larb_map_v3[MML_MAX_LARB][MML_DPC_LARB_INFO_CNT] = {
/* LARB_ID, DPC_SUBSYS, CHANNEL_ID_SRT_R, CHANNEL_ID_SRT_W, CHANNEL_ID_HRT_R, CHANNEL_ID_HRT_W */
	{ 2, DPC3_SUBSYS_MML0, 4, 5, 6, 7 },
	{ 3, DPC3_SUBSYS_MML1, 12, 13, 14, 15 },
	{ 56, DPC3_SUBSYS_MML2, 0, 1, 2, 3 },
	{ 57, DPC3_SUBSYS_MML2, 8, 9, 10, 11 },
	{ 58, DPC3_SUBSYS_MML2, 0, 1, 2, 3 }, /* sync to larb58 */
};

/* mt6995 [larb3, larb56, larb57, larb58] DPC4 */
static const u32 mml_dpc_larb_map_v3_2[MML_MAX_LARB][MML_DPC_LARB_INFO_CNT] = {
/* LARB_ID, DPC_SUBSYS, CHANNEL_ID_SRT_R, CHANNEL_ID_SRT_W, CHANNEL_ID_HRT_R, CHANNEL_ID_HRT_W, CHANNEL_ID_HRT_MIN */
	{ 2, DPC4_SUBSYS_MML2, 12, 13, 14, 15 },
	{ 3, DPC4_SUBSYS_MML1, 0, 1, 2, 3 },
	{ 56, DPC4_SUBSYS_MML2, 12, 13, 14, 15 },
	{ 57, DPC4_SUBSYS_MML2, 0, 1, 2, 3, MML_RROT1_HRT_MIN_BW },
	{ 58, DPC4_SUBSYS_MML2, 12, 13, 14, 15 }, /* sync to larb58 */
};

void mml_dpc_register(const struct dpc_funcs *funcs, enum mtk_dpc_version version)
{
	mml_dpc_funcs = *funcs;
	mml_dpc_version = version;
}
EXPORT_SYMBOL_GPL(mml_dpc_register);

void mml_dpc_group_enable(u32 sysid, bool en, int *auto_ref)
{
	int check;

	if (mml_dpc_funcs.dpc_group_enable == NULL) {
		mml_msg_dpc("%s dpc_group_enable not exist", __func__);
		return;
	}

	switch (mml_dpc_version) {
	case DPC_VER2:
		mml_dpc_funcs.dpc_group_enable(
			mml_dpc_sys_map[sysid][SYS_TO_DPC_SUBSYS], en);
		break;
	case DPC_VER1:
	case DPC_VER3:
		check = en ? --(*auto_ref) : (*auto_ref)++;
		if (!check)
			mml_dpc_funcs.dpc_group_enable(DPC_SUBSYS_MML1, en);
		break;
	default:
		mml_err("%s mml_dpc_version %d", __func__, mml_dpc_version);
		break;
	}
}

void mml_dpc_mtcmos_auto(u32 sysid, const bool en, const s8 mode)
{
	enum mtk_dpc_mtcmos_mode mtcmos_mode = en ? DPC_MTCMOS_AUTO : DPC_MTCMOS_MANUAL;

	if (mml_dpc_version == DPC_VER2)
		return;

	if (mml_dpc_funcs.dpc_mtcmos_auto == NULL) {
		mml_msg_dpc("%s dpc_mtcmos_auto not exist", __func__);
		return;
	}

	switch (mml_dpc_version) {
	case DPC_VER1:
		mml_dpc_funcs.dpc_mtcmos_auto(
			mml_dpc_sys_map[sysid][SYS_TO_DPC_SUBSYS], mtcmos_mode);
		break;
	case DPC_VER3:
		mml_msg_dpc("%s dpc_mtcmos_auto %s", __func__, en ? "auto" : "manual");
		mml_dpc_funcs.dpc_mtcmos_auto(
			mml_dpc_sys_map_v3_2[sysid][SYS_TO_DPC_SUBSYS], mtcmos_mode);
		break;
	default:
		mml_err("%s mml_dpc_version %d", __func__, mml_dpc_version);
		break;
	}

	mml_mmp(dpc_auto, MMPROFILE_FLAG_PULSE, mtcmos_mode, mml_dpc_version);
}

int mml_dpc_power_keep(u32 sysid)
{
	enum mtk_vidle_voter_user user = DISP_VIDLE_USER_MML;

	switch (mml_dpc_version) {
	case DPC_VER1:
	case DPC_VER2:
		user = mml_dpc_sys_map[sysid][DISP_VIDLE_USER];
		break;
	case DPC_VER3:
		user = mml_dpc_sys_map_v3_2[sysid][DISP_VIDLE_USER];
		break;
	default:
		mml_err("%s mml_dpc_version %d", __func__, mml_dpc_version);
		break;
	}

	if (mml_dpc_funcs.dpc_vidle_power_keep == NULL) {
		mml_msg_dpc("%s dpc_power_keep not exist", __func__);
		return -1;
	}

	mml_msg_dpc("%s exception flow keep sys id %u user %d", __func__, sysid, user);
	return mml_dpc_funcs.dpc_vidle_power_keep(user);
}

void mml_dpc_power_release(u32 sysid)
{
	enum mtk_vidle_voter_user user = DISP_VIDLE_USER_MML;

	switch (mml_dpc_version) {
	case DPC_VER1:
	case DPC_VER2:
		user = mml_dpc_sys_map[sysid][DISP_VIDLE_USER];
		break;
	case DPC_VER3:
		user = mml_dpc_sys_map_v3_2[sysid][DISP_VIDLE_USER];
		break;
	default:
		mml_err("%s mml_dpc_version %d", __func__, mml_dpc_version);
		break;
	}

	if (mml_dpc_funcs.dpc_vidle_power_release == NULL) {
		mml_msg_dpc("%s dpc_power_release not exist", __func__);
		return;
	}

	mml_msg_dpc("%s exception flow release sys id %u user %d", __func__, sysid, user);
	mml_dpc_funcs.dpc_vidle_power_release(user);
}

void mml_dpc_isr_keep(void)
{
	if (mml_dpc_funcs.dpc_vidle_power_keep) {
		mml_dpc_funcs.dpc_vidle_power_keep(DISP_VIDLE_USER_MML_CLK_ISR);

		mml_mmp(dpc_isr_flow, MMPROFILE_FLAG_START, 0, mml_dpc_version);
	}
}

void mml_dpc_isr_release(void)
{
	if (mml_dpc_funcs.dpc_vidle_power_release) {
		mml_mmp(dpc_isr_flow, MMPROFILE_FLAG_END, 0, mml_dpc_version);

		mml_dpc_funcs.dpc_vidle_power_release(DISP_VIDLE_USER_MML_CLK_ISR);
	}
}

int mml_dpc_power_keep_gce(enum mml_mode mode, struct cmdq_pkt *pkt, u16 gpr, struct cmdq_reuse *reuse)
{
	enum mtk_vidle_voter_user user = DISP_VIDLE_USER_MML0_CMDQ;

	switch (mode) {
	case MML_MODE_DIRECT_LINK:
	case MML_MODE_RACING:
	case MML_MODE_MML_DECOUPLE:
		user = DISP_VIDLE_USER_MML0_CMDQ;
		break;
	case MML_MODE_MML_DECOUPLE2:
		user = DISP_VIDLE_USER_MML1_CMDQ;
		break;
	case MML_MODE_DDP_ADDON:
		user = DISP_VIDLE_USER_MML2_CMDQ;
		break;
	default:
		mml_err("%s mode %d without dpc user cmdq", __func__, mode);
		break;
	}

	if (!mml_dpc_funcs.dpc_vidle_power_keep_by_gce) {
		mml_msg_dpc("%s dpc_vidle_power_keep_by_gce not exist", __func__);
		return -1;
	}

	mml_msg_dpc("%s exception flow gce user %d keep", __func__, user);

	mml_dpc_funcs.dpc_vidle_power_keep_by_gce(pkt, user, gpr, (void *)reuse);
	return 0;
}

void mml_dpc_power_release_gce(enum mml_mode mode, struct cmdq_pkt *pkt, struct cmdq_reuse *reuse)
{
	enum mtk_vidle_voter_user user = DISP_VIDLE_USER_MML0_CMDQ;

	switch (mode) {
	case MML_MODE_DIRECT_LINK:
	case MML_MODE_RACING:
	case MML_MODE_MML_DECOUPLE:
		user = DISP_VIDLE_USER_MML0_CMDQ;
		break;
	case MML_MODE_MML_DECOUPLE2:
		user = DISP_VIDLE_USER_MML1_CMDQ;
		break;
	case MML_MODE_DDP_ADDON:
		user = DISP_VIDLE_USER_MML2_CMDQ;
		break;
	default:
		mml_err("%s mode %d without dpc user cmdq", __func__, mode);
		break;
	}

	if (!mml_dpc_funcs.dpc_vidle_power_release_by_gce) {
		mml_msg_dpc("%s dpc_vidle_power_release_by_gce not exist", __func__);
		return;
	}

	mml_msg_dpc("%s exception flow gce user %d release", __func__, user);

	mml_dpc_funcs.dpc_vidle_power_release_by_gce(pkt, user, (void *)reuse);
}

void mml_dpc_hrt_bw_set(u32 sys_idx, const u32 bw_in_mb, bool force_keep)
{
	if (mml_dpc_funcs.dpc_hrt_bw_set == NULL) {
		mml_msg_dpc("%s dpc_hrt_bw_set not exist", __func__);
		return;
	}

	switch (mml_dpc_version) {
	case DPC_VER1:
		if (sys_idx == mml_sys_frame || sys_idx == mml_sys_tile)
			mml_dpc_funcs.dpc_hrt_bw_set(
				mml_dpc_sys_map[sys_idx][SYS_TO_DPC_SUBSYS],
				bw_in_mb, force_keep);
		break;
	case DPC_VER2:
		if (sys_idx == mml_sys_frame || sys_idx == mml_sys_tile)
			mml_dpc_funcs.dpc_hrt_bw_set(
				mml_dpc_sys_map[sys_idx][SYS_TO_DPC_SUBSYS],
				bw_in_mb, force_keep);
		break;
	case DPC_VER3:
		mml_dpc_funcs.dpc_hrt_bw_set(
			mml_dpc_sys_map_v3_2[sys_idx][SYS_TO_DPC_SUBSYS],
			bw_in_mb, force_keep);
		break;
	default:
		mml_err("%s mml_dpc_version %d", __func__, mml_dpc_version);
		break;
	}
}

void mml_dpc_srt_bw_set(u32 sys_idx, const u32 bw_in_mb, bool force_keep)
{
	if (mml_dpc_funcs.dpc_srt_bw_set == NULL) {
		mml_msg_dpc("%s dpc_srt_bw_set not exist", __func__);
		return;
	}

	switch (mml_dpc_version) {
	case DPC_VER1:
		if (sys_idx == mml_sys_frame || sys_idx == mml_sys_tile)
			mml_dpc_funcs.dpc_srt_bw_set(
				mml_dpc_sys_map[sys_idx][SYS_TO_DPC_SUBSYS],
				bw_in_mb, force_keep);
		break;
	case DPC_VER2:
		if (sys_idx == mml_sys_frame || sys_idx == mml_sys_tile)
			mml_dpc_funcs.dpc_srt_bw_set(
				mml_dpc_sys_map[sys_idx][SYS_TO_DPC_SUBSYS],
				bw_in_mb, force_keep);
		break;
	case DPC_VER3:
		mml_dpc_funcs.dpc_srt_bw_set(
			mml_dpc_sys_map_v3_2[sys_idx][SYS_TO_DPC_SUBSYS],
			bw_in_mb, force_keep);
		break;
	default:
		mml_err("%s mml_dpc_version %d", __func__, mml_dpc_version);
		break;
	}
}

void mml_dpc_dvfs_set(const u8 level, bool force)
{
	if (mml_dpc_funcs.dpc_dvfs_set == NULL) {
		mml_msg_dpc("%s dpc_dvfs_set not exist", __func__);
		return;
	}

	mml_dpc_funcs.dpc_dvfs_set(DPC_SUBSYS_MML, level, force);
}

void mml_dpc_dvfs_trigger(void)
{
	if (mml_dpc_funcs.dpc_dvfs_trigger == NULL) {
		mml_msg_dpc("%s dpc_dvfs_trigger not exist", __func__);
		return;
	}

	mml_dpc_funcs.dpc_dvfs_trigger("MML");
}

void mml_dpc_channel_bw_set_by_idx(u32 larb_idx, u32 bw, bool hrt, bool min_ch_bw)
{
	if (mml_dpc_version == DPC_VER1)
		return;

	if (mml_dpc_funcs.dpc_channel_bw_set_by_idx == NULL) {
		mml_msg_dpc("%s dpc_channel_bw_set_by_idx not exist", __func__);
		return;
	}

	switch (mml_dpc_version) {
	case DPC_VER2:
		/* larb_idx = sys_id */
		if (hrt) {
			if (larb_idx == mml_sys_frame ||
			    larb_idx == mml_sys_tile)
				mml_dpc_funcs.dpc_channel_bw_set_by_idx(
					mml_dpc_larb_map[larb_idx][LARB_TO_DPC_SUBSYS],
					mml_dpc_larb_map[larb_idx][DPC_CHANNEL_ID_HRT_R],
					bw);
		} else {
			if (larb_idx == mml_sys_frame ||
			    larb_idx == mml_sys_tile)
				mml_dpc_funcs.dpc_channel_bw_set_by_idx(
					mml_dpc_larb_map[larb_idx][LARB_TO_DPC_SUBSYS],
					mml_dpc_larb_map[larb_idx][DPC_CHANNEL_ID_SRT_R],
					bw);
		}
		break;
	case DPC_VER3:
		if (hrt) {
			if (bw && min_ch_bw)
				bw = max_t(u32, bw,
					mml_dpc_larb_map_v3_2[larb_idx][DPC_CHANNEL_ID_HRT_MIN]);
			mml_dpc_funcs.dpc_channel_bw_set_by_idx(
				mml_dpc_larb_map_v3_2[larb_idx][LARB_TO_DPC_SUBSYS],
				mml_dpc_larb_map_v3_2[larb_idx][DPC_CHANNEL_ID_HRT_R],
				bw);
		} else {
			mml_dpc_funcs.dpc_channel_bw_set_by_idx(
				mml_dpc_larb_map_v3_2[larb_idx][LARB_TO_DPC_SUBSYS],
				mml_dpc_larb_map_v3_2[larb_idx][DPC_CHANNEL_ID_SRT_R],
				bw);
		}

		mml_msg_dpc("%s checker: mml_dpc_version %d, larb_idx %d, to dpc subsys %d bw %u",
			__func__, mml_dpc_version, larb_idx,
			mml_dpc_larb_map_v3_2[larb_idx][LARB_TO_DPC_SUBSYS], bw);
		break;
	default:
		mml_err("%s mml_dpc_version %d", __func__, mml_dpc_version);
		break;
	}
}


void mml_dpc_channel_bw_set_by_idx_stash(u32 larb_idx, u32 bw, bool hrt)
{
	u8 idx = 0;

	if (mml_dpc_version == DPC_VER1)
		return;

	if (mml_dpc_funcs.dpc_channel_bw_set_by_idx == NULL) {
		mml_msg_dpc("%s dpc_channel_bw_set_by_idx not exist", __func__);
		return;
	}

	switch (mml_dpc_version) {
	case DPC_VER2:
		/* larb_idx = sysid */
		switch (larb_idx) {
		case mml_sys_tile:
		case mml_sys_frame:
			idx = hrt ? mml_dpc_larb_map[larb_idx][DPC_CHANNEL_ID_HRT_W] :
			    mml_dpc_larb_map[larb_idx][DPC_CHANNEL_ID_SRT_W];
			break;
		default:
			return;
		}
		break;
	case DPC_VER3:
		idx = hrt ? mml_dpc_larb_map_v3_2[larb_idx][DPC_CHANNEL_ID_HRT_W] :
			    mml_dpc_larb_map_v3_2[larb_idx][DPC_CHANNEL_ID_SRT_W];
		break;
	default:
		mml_err("%s mml_dpc_version %d", __func__, mml_dpc_version);
		break;
	}

	mml_dpc_funcs.dpc_channel_bw_set_by_idx(DPC_SUBSYS_MML, idx, bw);
}

void mml_dpc_channel_bw_set(u32 sysid, u32 bw)
{
	u8 idx;

	if (mml_dpc_version == DPC_VER2 || mml_dpc_version == DPC_VER3)
		return;

	if (mml_dpc_funcs.dpc_channel_bw_set_by_idx == NULL) {
		mml_msg_dpc("%s dpc_channel_bw_set_by_idx not exist", __func__);
		return;
	}

	idx = 3;

	mml_dpc_funcs.dpc_channel_bw_set_by_idx(mml_dpc_sys_map[sysid][SYS_TO_DPC_SUBSYS], idx, bw);
}

void mml_dpc_dump(void)
{
	if (!mml_dpc_funcs.dpc_analysis) {
		mml_msg_dpc("%s dpc_analysis not exist", __func__);
		return;
	}

	mml_dpc_funcs.dpc_analysis();
}
