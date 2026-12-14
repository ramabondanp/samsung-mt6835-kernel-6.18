/* SPDX-License-Identifier: GPL-2.0
 *
 * Copyright (c) 2021 MediaTek Inc.
 */
#ifndef __MTK_DISP_PQ_DEVICE_H__
#define __MTK_DISP_PQ_DEVICE_H__

#include <linux/uaccess.h>
#include <uapi/drm/mediatek_drm.h>

// the two include files must to be same!
//     (kernel: mtk_disp_pq_device.h / hal: pq_device.h)
//Todo: should replace include the mediatek_drm.h

#define DISP_C3D17_INDEX_SIZE (17 * 3)

struct TDSHP_CLARITY_REG {
	uint32_t dirty_flg;
	struct DISP_TDSHP_REG disp_tdshp_regs;
	struct DISP_TDSHP_CLARITY_REG disp_clarity_regs;
};

enum C3D_PROP1 : uint32_t {
	C3D_10BIT = 10,
	C3D_12BIT = 12,
};

enum GAMMA_PROP1 : uint32_t {
	GAMMA_10BIT = 10,
	GAMMA_12BIT = 12,
};

struct DISP_PQ_HW_CAPS {
	int valid;
	int prop1;
	int prop2;
};

struct DISP_PQ_CAPS {
	struct DISP_PQ_HW_CAPS caps[MTK_DISP_PQ_NUM];
};

struct DISP_PQ_RELAY {
	bool relay;
	bool wait_hw_config_done;
	uint32_t pq_types;
	enum PQ_FEATURE_BIT_SHIFT caller;
};

struct DISP_PQ_CONFIG_CTL {
	__u32 crtc_id;
	__u32 pq_fence_idx;
	__u32 present_fence_idx;
	__u8 only_rel_pq_fence;
	__u8 len;
	void *data;
};

struct DEVICE_INFO {
	int32_t backlight;
	int32_t panel_nits;
	int32_t fps;
	int32_t pipe_line_num;
	int32_t width;
	int32_t height;
	int32_t reserved[26]; // total int32_t number 32
	void *aal_hist;
	void *color_hist0;
	void *color_hist1;
	void *reserved_prt[13]; // total pointer number 16
};

enum CHIST_COLOR_FORMT {
	CHIST_COLOR_FORMAT_A = 0,
	CHIST_COLOR_FORMAT_R,
	CHIST_COLOR_FORMAT_G,
	CHIST_COLOR_FORMAT_B,
	CHIST_COLOR_FORMAT_Y,
	CHIST_COLOR_FORMAT_U,
	CHIST_COLOR_FORMAT_V,
	CHIST_COLOR_FORMAT_H,
	CHIST_COLOR_FORMAT_S,
	CHIST_COLOR_FORMAT_M,
	CHIST_COLOR_FORMAT_APL = 11,
	CHIST_COLOR_FORMAT_MAX
};

enum CHIST_WEIGHT_SET_IN {
	CHIST_NON_LINEAR_RGB,
	CHIST_LINEAR_SRGB,
	CHIST_LINEAR_2_2,
};

#define DISP_CHIST_NORMAL_CHANNEL_COUNT 7
#define DISP_CHIST_CHANNEL_COUNT 9

struct drm_mtk_channel_config_v2 {
	unsigned int channel_id;
	bool enabled;
	enum CHIST_COLOR_FORMT color_format;
	unsigned int bin_count;
	unsigned int blk_width;
	unsigned int blk_height;
	unsigned int roi_start_x;
	unsigned int roi_start_y;
	unsigned int roi_end_x;
	unsigned int roi_end_y;
	unsigned int apl_weight_r;
	unsigned int apl_weight_g;
	unsigned int apl_weight_b;
	unsigned int apl_weight_set_in;
	unsigned int ext_data0;
	unsigned int ext_data1;
	unsigned int ext_data2;
};

struct drm_mtk_chist_config_v2 {
	unsigned int device_id;
	unsigned int lcm_color_mode;
	unsigned int config_channel_count;
	enum MTK_DRM_CHIST_CALLER caller;
	struct drm_mtk_channel_config_v2 chist_config[DISP_CHIST_CHANNEL_COUNT];
};

struct drm_mtk_chist_info_v2 {
	unsigned int present_fence;
	unsigned int device_id;
	enum MTK_DRM_CHIST_CALLER caller;
	unsigned int get_channel_count;
	struct drm_mtk_channel_hist channel_hist[DISP_CHIST_CHANNEL_COUNT];
	unsigned int lcm_width;
	unsigned int lcm_height;
};

struct drm_mtk_chist_caps_v2 {
	unsigned int device_id;
	unsigned int support_color;
	unsigned int lcm_width;
	unsigned int lcm_height;
	struct drm_mtk_channel_config_v2 chist_config[DISP_CHIST_CHANNEL_COUNT];
};

struct DISP_C3D_REG {
	unsigned int lut1d[DISP_C3D_1DLUT_SIZE];
	unsigned long long lut3d;
	int bin_num;
	unsigned int dirty_flag;
	unsigned int c3d_prog_index[DISP_C3D17_INDEX_SIZE];
};

#define DRM_IOCTL_MTK_PQ_FRAME_CONFIG_V2    DRM_IOWR(DRM_COMMAND_BASE + \
		DRM_MTK_PQ_FRAME_CONFIG_V2, struct DISP_PQ_CONFIG_CTL)

#endif

