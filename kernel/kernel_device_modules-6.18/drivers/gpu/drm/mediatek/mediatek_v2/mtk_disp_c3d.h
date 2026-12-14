/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#ifndef __MTK_DISP_C3D_H__
#define __MTK_DISP_C3D_H__

#include <linux/uaccess.h>
#include <uapi/drm/mediatek_drm.h>

#ifndef DRM_CMDQ_DISABLE
#include <linux/soc/mediatek/mtk-cmdq-ext.h>
#else
#include "mtk-cmdq-ext.h"
#endif
#include <linux/clk.h>
#include <linux/component.h>
#include <linux/of_device.h>
#include <linux/of_irq.h>
#include <linux/of_address.h>
#include <linux/platform_device.h>
#include <linux/module.h>
#include <linux/workqueue.h>
#include <linux/delay.h>

#include "mtk_drm_crtc.h"
#include "mtk_drm_ddp_comp.h"
#include "mtk_drm_drv.h"
#include "mtk_drm_mmp.h"
#include "mtk_drm_lowpower.h"
#include "mtk_dump.h"
#include "mtk_disp_adl.h"

#define C3D_3DLUT_SIZE_17BIN (17 * 17 * 17 * 3)
#define C3D_3DLUT_SIZE_9BIN (9 * 9 * 9 * 3)

#define DISP_C3D_SRAM_SIZE_17BIN (17 * 17 * 17)
#define DISP_C3D_SRAM_SIZE_9BIN (9 * 9 * 9)

enum C3D_CMDQ_TYPE {
	C3D_USERSPACE = 0,
	C3D_RESUME,
	C3D_CMDQ_MAX,
};

struct DISP_C3D_REG_17BIN {
	unsigned int lut3d_reg[C3D_3DLUT_SIZE_17BIN];
};

struct DISP_C3D_REG_9BIN {
	unsigned int lut3d_reg[C3D_3DLUT_SIZE_9BIN];
};

struct mtk_disp_c3d_data {
	bool support_shadow;
	bool need_bypass_shadow;
	bool support_adl;
	int def_bin_num;
	int def_sram_start_addr;
	int def_sram_end_addr;
	// sram addr will be reset when cross SOF
	bool disable_sram_auto_inc;
};

struct mtk_disp_c3d_tile_overhead {
	unsigned int in_width;
	unsigned int overhead;
	unsigned int comp_overhead;
};

struct mtk_disp_c3d_tile_overhead_v {
	unsigned int top_overhead_v;
	unsigned int bot_overhead_v;
	unsigned int comp_overhead_v;
};

struct mtk_disp_c3d_primary {
	struct DISP_C3D_REG_17BIN c3d_reg;
	unsigned int c3d_sram_cfg[DISP_C3D_SRAM_SIZE_17BIN * 2];
	unsigned int c3d_lut1d[DISP_C3D_1DLUT_SIZE];
	bool set_lut_flag;
	bool update_sram_ignore;
	bool skip_update_sram;
	struct mutex clk_lock;
	struct mutex data_lock;
	struct cmdq_pkt *sram_pkt[C3D_CMDQ_MAX];
	atomic_t c3d_sram_hw_init;
	unsigned int relay_state;
	struct mtk_cmdq_cb_data *cb_data;
	atomic_t pkt_async_flush;
	unsigned int dirty_flag;
	unsigned int c3d_prog_index[DISP_C3D17_INDEX_SIZE];
	uint32_t c3d_reg_valid;
	struct mtk_disp_adl_client adl_client;
};

struct mtk_disp_c3d {
	struct mtk_ddp_comp ddp_comp;
	struct drm_crtc *crtc;
	const struct mtk_disp_c3d_data *data;
	bool is_right_pipe;
	int path_order;
	struct mtk_ddp_comp *companion;
	struct mtk_disp_c3d_primary *primary_data;
	struct mtk_disp_c3d_tile_overhead tile_overhead;
	struct mtk_disp_c3d_tile_overhead_v tile_overhead_v;
	bool c3dlut_updated;
	bool pkt_reused[C3D_CMDQ_MAX];
	struct cmdq_reuse reuse_c3d[C3D_CMDQ_MAX][DISP_C3D_SRAM_SIZE_17BIN * 2 + 5];
	atomic_t c3d_clock_ref;
	atomic_t c3d_force_sram_apb;
	bool has_set_1dlut;
	unsigned int set_partial_update;
	unsigned int roi_height;
	int bin_num;
	int sram_start_addr;
	int sram_end_addr;
	int c3dlut_size;
	int lut_bit;
	unsigned int auto_flip;

	/* adl */
	struct platform_device *adl_pdev;
};

enum DISP_C3D_DIRTY_FLAG {
	SET_LUT = 0x00000001,
	SET_INDEX = 0x00000002,
};

inline struct mtk_disp_c3d *comp_to_c3d(struct mtk_ddp_comp *comp);
void disp_c3d_debug(struct drm_crtc *crtc, const char *opt);
void disp_c3d_regdump(struct mtk_ddp_comp *comp);
void disp_c3d_dump_status(struct mtk_ddp_comp *comp, int dump_size);

// for displayPQ update to swpm tppa
unsigned int disp_c3d_bypass_info(struct mtk_drm_crtc *mtk_crtc, int num);
void disp_c3d_3dlut_dump(struct mtk_ddp_comp *comp);

#endif

