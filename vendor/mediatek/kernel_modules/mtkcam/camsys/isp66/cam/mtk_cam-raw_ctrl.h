/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#ifndef __MTK_CAM_RAW_CTRL_H
#define __MTK_CAM_RAW_CTRL_H

#include "mtk_camera-v4l2-controls-66.h"

/* more control with 30fps scenario : stagger, long exposure */
#define SENSOR_I2C_TIME_NS		(9 * 1000000ULL)
#define SENSOR_I2C_TIME_NS_60FPS	(6 * 1000000ULL)
#define SENSOR_I2C_TIME_NS_HIGH_FPS	(3 * 1000000ULL)
#define CQ_PROCESSING_TIME_NS	(1 * 100000ULL)

/* FPSx10, ex 300 = 30FPS */
#define INTERVAL_NS(fps)	(10000000000ULL / fps)

static inline
bool res_raw_is_dc_mode(const struct mtk_cam_resource_raw_v2 *res_raw)
{
	return res_raw->hw_mode == MTK_CAM_HW_MODE_DIRECT_COUPLED &&
		res_raw->scen.id != MTK_CAM_SCEN_TIMESHARE;
}
static inline bool scen_is_timeshare(const struct mtk_cam_scen *scen)
{
	return scen->id == MTK_CAM_SCEN_TIMESHARE;
}

static inline
bool res_raw_ois_compensation(const struct mtk_cam_resource_raw_v2 *res_raw)
{
	return res_raw->ois_compensation == 1;
}

static inline bool scen_is_normal(const struct mtk_cam_scen *scen)
{
	return scen->id == MTK_CAM_SCEN_NORMAL ||
		scen->id == MTK_CAM_SCEN_ODT_NORMAL ||
		scen->id == MTK_CAM_SCEN_M2M_NORMAL ||
		scen->id == MTK_CAM_SCEN_TIMESHARE;
}

static inline bool scen_is_mstream(const struct mtk_cam_scen *scen)
{
	return scen->id == MTK_CAM_SCEN_MSTREAM ||
		scen->id == MTK_CAM_SCEN_ODT_MSTREAM;
}

static inline bool scen_is_smvr(const struct mtk_cam_scen *scen)
{
	return scen->id == MTK_CAM_SCEN_SMVR;
}

static inline bool scen_is_dcg_sensor_merge(const struct mtk_cam_scen *scen)
{
	if (scen_is_normal(scen))
		return (scen->scen.normal.stagger_type ==
				MTK_CAM_STAGGER_DCG_SENSOR_MERGE);

	if (scen_is_smvr(scen))
		return (scen->scen.smvr.stagger_type ==
				MTK_CAM_STAGGER_DCG_SENSOR_MERGE);

	return false;
}

static inline bool scen_is_dcg_ap_merge(const struct mtk_cam_scen *scen)
{
	if (scen_is_normal(scen))
		return (scen->scen.normal.stagger_type ==
				MTK_CAM_STAGGER_DCG_AP_MERGE);

	if (scen_is_smvr(scen))
		return (scen->scen.smvr.stagger_type ==
				MTK_CAM_STAGGER_DCG_AP_MERGE);

	return false;
}

static inline bool scen_is_dcg_vsvl(const struct mtk_cam_scen *scen)
{
	if ((scen_is_dcg_ap_merge(scen)) ||
		(scen_is_dcg_sensor_merge(scen))) {
		if (scen_is_normal(scen))
			return (scen->scen.normal.dcg_ext == MTK_CAM_DCG_EXT_VSVL);
		else if (scen_is_smvr(scen))
			return (scen->scen.smvr.dcg_ext == MTK_CAM_DCG_EXT_VSVL);
	}

	return false;
}

static inline bool scen_is_dcg_lofic(const struct mtk_cam_scen *scen)
{
	if ((scen_is_dcg_ap_merge(scen)) ||
		(scen_is_dcg_sensor_merge(scen))) {
		if (scen_is_normal(scen))
			return (scen->scen.normal.dcg_ext == MTK_CAM_DCG_EXT_LOFIC);
		else if (scen_is_smvr(scen))
			return (scen->scen.smvr.dcg_ext == MTK_CAM_DCG_EXT_LOFIC);
	}

	return false;
}

static inline bool scen_is_vhdr(const struct mtk_cam_scen *scen)
{
	switch (scen->id) {
	case MTK_CAM_SCEN_NORMAL:
	case MTK_CAM_SCEN_M2M_NORMAL:
	case MTK_CAM_SCEN_ODT_NORMAL:
	case MTK_CAM_SCEN_TIMESHARE:
		return (scen->scen.normal.max_exp_num > 1 ||
			scen_is_dcg_sensor_merge(scen));
	case MTK_CAM_SCEN_MSTREAM:
	case MTK_CAM_SCEN_ODT_MSTREAM:
		return 1;
	case MTK_CAM_SCEN_SMVR:
		return (scen->scen.smvr.stagger_type != MTK_CAM_STAGGER_NONE);
	default:
		break;
	}
	return 0;
}

static inline bool scen_is_extisp(const struct mtk_cam_scen *scen)
{
	return (scen->id == MTK_CAM_SCEN_EXT_ISP);
}

static inline bool scen_is_m2m(const struct mtk_cam_scen *scen)
{
	return (scen->id == MTK_CAM_SCEN_ODT_NORMAL ||
		scen->id == MTK_CAM_SCEN_ODT_MSTREAM ||
		scen->id == MTK_CAM_SCEN_M2M_NORMAL);
}

static inline bool scen_is_m2m_apu(const struct mtk_cam_scen *scen,
				   const struct mtk_cam_apu_info *apu_info)
{
	return scen->id == MTK_CAM_SCEN_M2M_NORMAL &&
		(apu_info->apu_path != APU_NONE);
}

static inline bool apu_info_is_dc(const struct mtk_cam_apu_info *apu_info)
{
	return apu_info->apu_path == APU_DC_RAW;
}

static inline bool scen_is_stagger_lbmf(const struct mtk_cam_scen *scen)
{
	if (scen_is_normal(scen) &&
		scen->scen.normal.max_exp_num > 1 &&
		scen->scen.normal.stagger_type == MTK_CAM_STAGGER_LBMF)
		return true;

	return false;
}

static inline bool scen_is_stagger_dol(const struct mtk_cam_scen *scen)
{
	if (scen_is_normal(scen) &&
		scen->scen.normal.exp_num > 1 &&
		scen->scen.normal.stagger_type == MTK_CAM_STAGGER_NORMAL)
		return true;

	return false;
}

static inline u64 reserved_i2c_time(u64 frame_interval_ns)
{
	u64 i2c_time;

	/* > 60fps */
	if (frame_interval_ns < INTERVAL_NS(600))
		i2c_time = SENSOR_I2C_TIME_NS_HIGH_FPS;
	else if (INTERVAL_NS(600) <= frame_interval_ns &&
		 frame_interval_ns < INTERVAL_NS(305))
		i2c_time = SENSOR_I2C_TIME_NS_60FPS;
	else
		i2c_time = SENSOR_I2C_TIME_NS;

	return i2c_time;
}

static inline int scen_sensor_exp_num(struct mtk_cam_scen *scen)
{
	int exp = 1;

	switch (scen->id) {
	case MTK_CAM_SCEN_NORMAL:
	case MTK_CAM_SCEN_ODT_NORMAL:
	case MTK_CAM_SCEN_M2M_NORMAL:
	case MTK_CAM_SCEN_TIMESHARE:
		if (scen->scen.normal.exp_num == 0)
			pr_info("%s: error: NORMAL SCEN(%d) w/o setting exp_num",
				__func__, scen->id);
		else
			exp = scen->scen.normal.exp_num;
		break;
	case MTK_CAM_SCEN_MSTREAM:
	case MTK_CAM_SCEN_ODT_MSTREAM:
		switch (scen->scen.mstream.type) {
		case MTK_CAM_MSTREAM_NE_SE:
		case MTK_CAM_MSTREAM_SE_NE:
			exp = 2;
			break;
		case MTK_CAM_MSTREAM_1_EXPOSURE:
			exp = 1;
			break;
		default:
			break;
		}
		break;
	case MTK_CAM_SCEN_EXT_ISP:
		exp = 1;
		break;
	case MTK_CAM_SCEN_SMVR:
		if (scen->scen.smvr.exp_num == 0)
			pr_info("%s: error: NORMAL SCEN(%d) w/o setting exp_num",
				__func__, scen->id);
		else
			exp = scen->scen.smvr.exp_num;
		break;
	default:
		break;
	}

	return exp;
}

static inline int scen_exp_num(struct mtk_cam_scen *scen)
{
	int exp = 1;

	switch (scen->id) {
	case MTK_CAM_SCEN_NORMAL:
	case MTK_CAM_SCEN_ODT_NORMAL:
	case MTK_CAM_SCEN_M2M_NORMAL:
	case MTK_CAM_SCEN_TIMESHARE:
		if (scen->scen.normal.exp_num == 0)
			pr_info("%s: error: NORMAL SCEN(%d) w/o setting exp_num",
				__func__, scen->id);
		else if (scen_is_dcg_vsvl(scen)) {
			exp = 0;
			exp += (scen->scen.normal.exp_for_raw & MTK_CAM_EXP_LE) ? 1 : 0;
			exp += (scen->scen.normal.exp_for_raw & MTK_CAM_EXP_ME) ? 1 : 0;
			exp += (scen->scen.normal.exp_for_raw & MTK_CAM_EXP_SE) ? 1 : 0;
		} else
			exp = scen->scen.normal.exp_num;
		break;
	case MTK_CAM_SCEN_MSTREAM:
	case MTK_CAM_SCEN_ODT_MSTREAM:
		switch (scen->scen.mstream.type) {
		case MTK_CAM_MSTREAM_NE_SE:
		case MTK_CAM_MSTREAM_SE_NE:
			exp = 2;
			break;
		case MTK_CAM_MSTREAM_1_EXPOSURE:
			exp = 1;
			break;
		default:
			break;
		}
		break;
	case MTK_CAM_SCEN_EXT_ISP:
		exp = 1;
		break;
	case MTK_CAM_SCEN_SMVR:
		if (scen->scen.smvr.exp_num == 0)
			pr_info("%s: error: NORMAL SCEN(%d) w/o setting exp_num",
				__func__, scen->id);
		else if (scen_is_dcg_vsvl(scen)) {
			exp = 0;
			exp += (scen->scen.smvr.exp_for_raw & MTK_CAM_EXP_LE) ? 1 : 0;
			exp += (scen->scen.smvr.exp_for_raw & MTK_CAM_EXP_ME) ? 1 : 0;
			exp += (scen->scen.smvr.exp_for_raw & MTK_CAM_EXP_SE) ? 1 : 0;
		} else
			exp = scen->scen.smvr.exp_num;
		break;
	default:
		break;
	}

	return exp;
}

#define SCEN_MAX_LEN 40
static inline int scen_to_str(char *buff, size_t size,
			      const struct mtk_cam_scen *scen)
{
	int n = 0;

	if (scen_is_normal(scen))
		n = scnprintf(buff, size, "scen:id=%d n:exp=%d/%d raw/sv=%#x/%#x stag=%d dcg_ext=%d",
			      scen->id,
			      scen->scen.normal.exp_num,
			      scen->scen.normal.max_exp_num,
			      scen->scen.normal.exp_for_raw,
			      scen->scen.normal.exp_for_camsv_bin,
			      scen->scen.normal.stagger_type,
			      scen->scen.normal.dcg_ext);
	else if (scen_is_mstream(scen))
		n = scnprintf(buff, size, "scen:id=%d m:type=%d",
			     scen->id,
			     scen->scen.mstream.type);
	else if (scen_is_smvr(scen))
		n = scnprintf(buff, size, "scen:id=%d smvr:sub=%d%s stag=%d raw/sv=%#x/%#x dcg_ext=%d",
			      scen->id,
			      scen->scen.smvr.subsample_num,
			      scen->scen.smvr.output_first_frame_only ? " 1st-only" : "",
			      scen->scen.smvr.stagger_type,
			      scen->scen.smvr.exp_for_raw,
			      scen->scen.smvr.exp_for_camsv_bin,
			      scen->scen.smvr.dcg_ext);

	return n;
}

#define RES_RAW_MAX_LEN (SCEN_MAX_LEN + 120)
static inline int raw_res_to_str(char *buff, size_t size,
				 const struct mtk_cam_resource_raw_v2 *r)
{
	int n;

	n = scen_to_str(buff, size, &r->scen);

	n += scnprintf(buff + n, size - n,
		       " pxlmode=%d freq=%d bin=%d hwmode=%d ois=%d raw=(0x%x,0x%x,%d) timeshare=%d",
		       r->raw_pixel_mode, r->freq / 1000000,
		       r->bin, r->hw_mode, r->ois_compensation,
		       r->raws, r->raws_must, r->raws_max_num,
		       scen_is_timeshare(&r->scen) ? r->scen.scen.timeshare.group : 0);

	if (r->img_wbuf_num || r->img_wbuf_size)
		n += scnprintf(buff + n, size - n, " wbuf=%dx%d",
			       r->img_wbuf_num, r->img_wbuf_size);

	if (r->slb_size)
		n += scnprintf(buff + n, size - n, " slb_s=%u", r->slb_size);

	return n;
}

#endif /*__MTK_CAM_RAW_CTRL_H*/
