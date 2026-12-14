/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __MTK_DISP_BIF_H__
#define __MTK_DISP_BIF_H__

#include <linux/platform_device.h>
#include <linux/clk.h>
#include "mtk_rect.h"
#include "mtk_drm_ddp_comp.h"

/* Forward declarations */
struct mtk_drm_crtc;
struct cmdq_pkt;
struct mtk_crtc_path_data;

/**
 * get_bif_mode - Get current BIF operation mode
 *
 * Returns the global BIF mode setting controlled by module parameter.
 *
 * Return: -1=force disable, 0=auto, 1=HS-IDLE only, 2=all scenarios
 */
static inline int get_bif_mode(void)
{
	extern int bif_mode;
	return bif_mode;
}

/* ========== BIF Platform Configuration ========== */

/**
 * struct mtk_bif_platform_config - BIF platform configuration
 * @support_bif: Platform supports BIF feature
 * @align_by_dma: Align method (by DMA or by size)
 * @wdma_limit: WDMA alignment limitation
 * @diff_thr: Difference threshold for BIF racing
 * @mutex_mod_0: Mutex module 0 configuration for read path
 * @mutex_mod_1: Mutex module 1 configuration for read path
 */
struct mtk_bif_platform_config {
	bool support_bif;
	int align_by_dma;
	int wdma_limit;
	int diff_thr;
	u32 mutex_mod_0;
	u32 mutex_mod_1;
};

/**
 * struct mtk_bif_platform_ops - BIF platform-specific operations
 * @racing_config: Configure racing mode
 * @read_path_mutex: Configure read path mutex
 * @path_insert: Insert BIF path
 * @path_remove: Remove BIF path
 * @resource_ctrl: Control platform resources (APSRC/DDREN)
 * @sodi_config: Configure SODI (optional, only for some platforms)
 */
struct mtk_bif_platform_ops {
	void (*racing_config)(struct cmdq_pkt *handle,
			struct mtk_drm_crtc *mtk_crtc,
			bool racing);

	void (*read_path_mutex)(struct mtk_drm_crtc *mtk_crtc,
			struct cmdq_pkt *handle);

	void (*path_insert)(struct mtk_drm_crtc *mtk_crtc,
			struct cmdq_pkt *handle);

	void (*path_remove)(struct mtk_drm_crtc *mtk_crtc,
			struct cmdq_pkt *handle);

	void (*resource_ctrl)(struct mtk_drm_crtc *mtk_crtc,
			struct cmdq_pkt *handle,
			bool en);

	void (*sodi_config)(struct mtk_drm_crtc *mtk_crtc,
			struct cmdq_pkt *handle,
			bool en);
};

/* ========== End Platform Configuration ========== */

#define for_each_bif_read_comp_id_in_path_data(comp_id, path_data, __i, p_mode)      \
	for ((p_mode) = 0; (p_mode) < DDP_MODE_NR; (p_mode)++)		  \
		for ((__i) = 0;						\
			(((__i) < ((path_data)->bif_read_path_len[p_mode])) &&  \
			(((comp_id) = ((path_data)->bif_read_path[p_mode][__i])), 1));		\
			(__i)++)

#define for_each_bif_write_comp_id_in_path_data(comp_id, path_data, __i, p_mode)      \
	for ((p_mode) = 0; (p_mode) < DDP_MODE_NR; (p_mode)++)		  \
		for ((__i) = 0;						\
			(((__i) < ((path_data)->bif_write_path_len[p_mode])) &&	\
			(((comp_id) = ((path_data)->bif_write_path[p_mode][__i])), 1));		\
			(__i)++)

/* ========== Hardware Register Definitions ========== */

#define DISP1_BIF_CON	0x3D0
#define RG_BIF_EN			BIT(31)
#define RG_BIF_TIFF_THR		REG_FLD_MSB_LSB(28, 24)
#define RG_BIF_BUFFER_SIZE	REG_FLD_MSB_LSB(23, 0)
#define DISP1_BIF_OFFSET_ADDR	0x3D4

/* It's smc cmd to request/release 'aov_bus' platform resource
 * Note: the smc cmd should align to tfa
 */
#define BIF_RES_CRTL 0xA0

/**
 * enum BIF_EN_MODE - BIF enable modes
 * @BIF_DISABLE: BIF disabled
 * @BIF_HS_IDLE: Enable BIF only during HS-IDLE
 * @BIF_ALL_SCN: Enable BIF in all scenarios
 */
enum BIF_EN_MODE {
	BIF_DISABLE = 0,
	BIF_HS_IDLE = 1,
	BIF_ALL_SCN = 2,
};

/**
 * enum BIF_STAGE - BIF operation stages
 * @BIF_UNKNOWN_MODE: Unknown/uninitialized state
 * @BIF_DEFAULT_MODE: DRAM, OVL to DSI
 * @BIF_READ_MODE: SRAM, RDMA to DSI
 * @BIF_ON: enter hsidle -> backup complete -> ready to enter bif flow (racing mode -> read mode)
 * @BIF_RACING: BIF racing mode (write and read)
 */
enum BIF_STAGE {
	BIF_UNKNOWN_MODE = 0,
	BIF_DEFAULT_MODE = 1,
	BIF_READ_MODE = 2,
	BIF_ON = 3,
	BIF_RACING = 4,
};

struct mtk_bif_info {
	struct mtk_ddp_comp *wb_comp;
	struct mtk_ddp_comp *read_comp;
	struct mtk_rect src_roi;
	struct mtk_bif_slbc_ctx *slbc_ctx;
	struct mtk_ddp_config cfg;
	bool racing_en;
	bool dsc_comp;
	int bif_enable;
	int lcm_width;
	int lcm_height;
	int wb_frame_done_event;
	int wdma_offset;
	enum BIF_STAGE stage;
	u32 ovlsys_0[2];
	u32 ovlsys_1[2];
	u32 dispsys_0[2];
	u32 dispsys_1[2];
	struct task_struct *bif_task;
	wait_queue_head_t bif_task_wq;
	atomic_t bif_release;
	struct mtk_cmdq_pkt_info *bif_pkt_info;

	/* Platform configuration and operations */
	const struct mtk_bif_platform_config *config;
	const struct mtk_bif_platform_ops *ops;
};

/* ------------ State Query / Control ------------ */

/**
 * mtk_crtc_support_bif - Check if CRTC supports BIF feature
 * @mtk_crtc: MTK CRTC instance
 *
 * Return: true if .support_bif is TRUE
 */
bool mtk_crtc_support_bif(struct mtk_drm_crtc *mtk_crtc);

/**
 * bif_support_mode_by_dts - Check if BIF is supported by device tree
 * @priv: MTK DRM private data
 *
 * Return: true if priv->bif_support_mode, dts bif-enable = <1>
 */
bool bif_support_mode_by_dts(struct mtk_drm_private *priv);

/**
 * bif_enabled - Check if BIF is currently enabled
 * @crtc: DRM CRTC instance
 *
 * Return: BIF enable mode
 */
int bif_enabled(struct drm_crtc *crtc);

/**
 * set_bif_enable - Enable or disable BIF feature
 * @crtc: DRM CRTC instance
 * @en: true to enable, false to disable
 * @line: caller line number for debug tracking
 */
void set_bif_enable(struct drm_crtc *crtc, bool en, int line);

/**
 * get_bif_stage - Get current BIF stage
 * @mtk_crtc: MTK CRTC instance
 *
 * Return: Current BIF stage (BIF_UNKNOWN_MODE, BIF_DEFAULT_MODE, etc.)
 */
enum BIF_STAGE get_bif_stage(struct mtk_drm_crtc *mtk_crtc);

/* ------------ Initialization ------------ */

/**
 * mtk_bif_info_init - Initialize BIF information structure
 * @mtk_crtc: MTK CRTC instance
 *
 * Allocates and initializes the BIF info structure, including SLBC context,
 * task queue, and platform-specific configuration.
 */
void mtk_bif_info_init(struct mtk_drm_crtc *mtk_crtc);

/**
 * mtk_bif_info_deinit - Clean up BIF information structure
 * @mtk_crtc: MTK CRTC instance
 *
 * Releases BIF resources including SLBC context and frees allocated memory.
 */
void mtk_bif_info_deinit(struct mtk_drm_crtc *mtk_crtc);

/**
 * mtk_update_bif_roi - Update BIF region of interest
 * @mtk_crtc: MTK CRTC instance
 *
 * Recalculates and updates the source ROI for BIF based on current display configuration.
 */
void mtk_update_bif_roi(struct mtk_drm_crtc *mtk_crtc);

/**
 * mtk_bif_data_init - Initialize BIF data from path configuration
 * @mtk_crtc: MTK CRTC instance
 * @drm_dev: DRM device
 * @path_data: CRTC path configuration data
 * @i: Path index
 *
 * Sets up BIF read/write paths and components based on DTS configuration.
 */
void mtk_bif_data_init(struct mtk_drm_crtc *mtk_crtc,
	struct drm_device *drm_dev, const struct mtk_crtc_path_data *path_data, int i);

/**
 * mtk_bif_path_prepare - Prepare BIF hardware path
 * @mtk_crtc: MTK CRTC instance
 *
 * Prepares the BIF data path by configuring hardware components.
 */
void mtk_bif_path_prepare(struct mtk_drm_crtc *mtk_crtc);

/**
 * mtk_bif_ddp_comp_prepare - Prepare BIF DDP components
 * @mtk_crtc: MTK CRTC instance
 *
 * Enables clocks and prepares BIF-related DDP components (WDMA, RDMA).
 */
void mtk_bif_ddp_comp_prepare(struct mtk_drm_crtc *mtk_crtc);

/**
 * mtk_bif_ddp_comp_unprepare - Unprepare BIF DDP components
 * @mtk_crtc: MTK CRTC instance
 *
 * Disables clocks and unprepares BIF-related DDP components.
 */
void mtk_bif_ddp_comp_unprepare(struct mtk_drm_crtc *mtk_crtc);

/**
 * mtk_attach_bif_comp - Attach BIF components to CRTC
 * @mtk_crtc: MTK CRTC instance
 *
 * Associates BIF read and write components with the CRTC.
 */
void mtk_attach_bif_comp(struct mtk_drm_crtc *mtk_crtc);

/* ------------ State Control ------------ */

/**
 * mtk_bif_on_backup - Backup frame data before entering idle mode
 * @mtk_crtc: MTK CRTC instance
 * @en_mode: BIF enable mode (BIF_HS_IDLE or BIF_ALL_SCN)
 *
 * Captures the current display frame to buffer before system enters idle state.
 *
 * Return: Previous BIF stage before backup operation
 */
enum BIF_STAGE mtk_bif_on_backup(struct mtk_drm_crtc *mtk_crtc, enum BIF_EN_MODE en_mode);

/**
 * mtk_bif_on_enter - Enter BIF mode and switch to read path
 * @crtc: DRM CRTC instance
 * @handle: CMDQ packet handle for hardware commands
 * @stage: Target BIF stage to enter
 *
 * Transitions display pipeline to BIF read mode, configuring hardware to
 * read from buffered frame instead of live rendering.
 */
void mtk_bif_on_enter(struct drm_crtc *crtc, struct cmdq_pkt *handle, enum BIF_STAGE stage);

/**
 * mtk_bif_on_source_release - Release platform resources after entering BIF
 * @crtc: DRM CRTC instance
 * @stage: Current BIF stage
 *
 * Releases APSRC/DDREN resources and optionally SLBC after successfully
 * entering BIF mode to save power.
 */
void mtk_bif_on_source_release(struct drm_crtc *crtc, enum BIF_STAGE stage);

/**
 * mtk_bif_source_keep - Request platform resources before leaving BIF
 * @crtc: DRM CRTC instance
 *
 * Requests APSRC/DDREN and SLBC resources in preparation for exiting
 * BIF mode and resuming normal rendering.
 */
void mtk_bif_source_keep(struct drm_crtc *crtc);

/**
 * mtk_bif_leave - Exit BIF mode and restore normal rendering path
 * @crtc: DRM CRTC instance
 * @handle: CMDQ packet handle for hardware commands
 *
 * Transitions display pipeline back to normal rendering mode, reconfiguring
 * hardware to use live rendering instead of buffered frame.
 */
void mtk_bif_leave(struct drm_crtc *crtc, struct cmdq_pkt *handle);

/**
 * mtk_bif_read_dpc_stage - switch to DPC stage 0 before dump read mode
 */
void mtk_bif_read_dpc_stage(struct mtk_drm_crtc *mtk_crtc);

/* ------------ Resource Management  ------------ */

/**
 * mtk_bif_apsrc_ddren_control - Control APSRC/DDREN platform resources
 * @mtk_crtc: MTK CRTC instance
 * @handle: CMDQ packet handle for hardware commands
 * @en: true to request resources, false to release
 *
 * Manages platform power resources (APSRC/DDREN) required for BIF operation.
 * Uses platform-specific SMC calls to control resource state.
 */
void mtk_bif_apsrc_ddren_control(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *handle, bool en);

/*------------ Component Configuration ------------ */

/**
 * mtk_bif_comp_config - Configure BIF components with display parameters
 * @mtk_crtc: MTK CRTC instance
 * @cfg: Display configuration (resolution, format, etc.)
 * @cmdq_handle: CMDQ packet handle for hardware commands
 *
 * Configures BIF read and write components (WDMA/RDMA) with display parameters
 * including resolution, alignment, and buffer settings.
 */
void mtk_bif_comp_config(struct mtk_drm_crtc *mtk_crtc, struct mtk_ddp_config *cfg,
	struct cmdq_pkt *cmdq_handle);

/**
 * mtk_bif_comp_stop - Stop BIF components
 * @mtk_crtc: MTK CRTC instance
 * @cmdq_handle: CMDQ packet handle for hardware commands
 *
 * Stops BIF read and write components and clears their configuration.
 */
void mtk_bif_comp_stop(struct mtk_drm_crtc *mtk_crtc, struct cmdq_pkt *cmdq_handle);

/**
 * mtk_crtc_bif_set_comp_bw - Set component bandwidth requirement
 * @mtk_crtc: MTK CRTC instance
 * @comp: DDP component
 * @zero: true to set bandwidth to zero, false to set normal bandwidth
 *
 * Adjusts bandwidth allocation for BIF components based on operation mode.
 */
void mtk_crtc_bif_set_comp_bw(struct mtk_drm_crtc *mtk_crtc, struct mtk_ddp_comp *comp, bool zero);


/**
 * mtk_dump_bif_info - Dump BIF information for debugging
 * Prints BIF configuration, state, and hardware register values for debugging.
 */
void mtk_dump_bif_info(struct mtk_bif_info *bif_info, struct drm_crtc *crtc);

/**
 * mtk_dump_bif_comp - Dump BIF component information
 * @mtk_crtc: MTK CRTC instance
 *
 * Prints detailed information about BIF read/write components and their states.
 */
void mtk_dump_bif_comp(struct mtk_drm_crtc *mtk_crtc);

#endif
