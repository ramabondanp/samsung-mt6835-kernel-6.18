// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 * Author: Chris-YC Chen <chris-yc.chen@mediatek.com>
 */

#include <linux/component.h>
#include <linux/dma-mapping.h>
#include <linux/ioport.h>
#include <linux/module.h>
#include <linux/of_address.h>
#include <linux/of_device.h>
#include <linux/platform_device.h>
#include <linux/math64.h>
#include <linux/delay.h>
#include <soc/mediatek/smi.h>
#include <mtk-smmu-v3.h>

#include "mtk-mml-buf.h"
#include "mtk-mml-color.h"
#include "mtk-mml-core.h"
#include "mtk-mml-driver.h"
#include "mtk-mml-dle-adaptor.h"
#include "mtk-mml-pq-core.h"

#include "tile_driver.h"
#include "mtk-mml-tile.h"
#include "tile_mdp_func.h"
#include "mtk-mml-sys.h"
#include "mtk-mml-mmp.h"

#ifdef CONFIG_MTK_SMI_EXT
#include "smi_public.h"
#endif

/* WDMA register offset */
enum wdma_register {
	WDMA_INTEN,
	WDMA_INTSTA,
	WDMA_EN,
	WDMA_RST,
	WDMA_SMI_CON,
	WDMA_CFG,
	WDMA_SRC_SIZE,
	WDMA_CLIP_SIZE,
	WDMA_CLIP_COORD,
	WDMA_SHADOW_CTRL,
	WDMA_DST_W_IN_BYTE,
	WDMA_ALPHA,
	WDMA_BKGD,
	WDMA_BKGD_MSB,
	WDMA_BUF_CON1,
	WDMA_UP_INTEN,
	WDMA_UP_INTSTA,
	WDMA_SCP_INTEN,
	WDMA_SCP_INTSTA,
	WDMA_DST_UV_PITCH,
	WDMA_DST_ADDR_OFFSET0,
	WDMA_DST_ADDR_OFFSET1,
	WDMA_DST_ADDR_OFFSET2,
	WDMA_FLOW_CTRL_DBG,
	WDMA_EXEC_DBG,
	WDMA_INPUT_CNT_DBG,
	WDMA_SMI_TRAFFIC_DBG,
	WDMA_DEBUG,
	WDMA_DUMMY_SEC,
	WDMA_DUMMY,
	WDMA_BUF_CON3,
	WDMA_BUF_CON4,
	WDMA_BUF_CON5,
	WDMA_BUF_CON6,
	WDMA_BUF_CON7,
	WDMA_BUF_CON8,
	WDMA_BUF_CON9,
	WDMA_BUF_CON10,
	WDMA_BUF_CON11,
	WDMA_BUF_CON12,
	WDMA_BUF_CON13,
	WDMA_BUF_CON14,
	WDMA_BUF_CON15,
	WDMA_BUF_CON16,
	WDMA_BUF_CON17,
	WDMA_BUF_CON18,
	WDMA_DRS_CON0,
	WDMA_DRS_CON1,
	WDMA_DRS_CON2,
	WDMA_DRS_CON3,
	WDMA_URGENT_CON0,
	WDMA_URGENT_CON1,
	WDMA_URGENT_CON2,
	WDMA_UNCOMP_MON,
	WDMA_COMP_MON,
	WDMA_FIFO_PSEUDO_SIZE,
	WDMA_DST_ADDR0,
	WDMA_DST_ADDR1,
	WDMA_DST_ADDR2,
	WDMA_SECURITY_DISABLE,
	WDMA_TARGET_LINE_THRESHOLD,
	WDMA_DST_ADDR0_MSB,
	WDMA_DST_ADDR1_MSB,
	WDMA_DST_ADDR2_MSB,
	WDMA_DST_ADDR_OFFSET0_MSB,
	WDMA_DST_ADDR_OFFSET1_MSB,
	WDMA_DST_ADDR_OFFSET2_MSB,
	WDMA_DDREN_CTRL,
	WDMA_AW_SLC,
	WDMA_SLC_ID,
	WDMA_SACRIFICE,
	WDMA_C00,
	WDMA_C01,
	WDMA_C02,
	WDMA_C10,
	WDMA_C11,
	WDMA_C12,
	WDMA_C20,
	WDMA_C21,
	WDMA_C22,
	WDMA_PRE_ADD_0,
	WDMA_PRE_ADD_1,
	WDMA_PRE_ADD_2,
	WDMA_POST_ADD_0,
	WDMA_POST_ADD_1,
	WDMA_POST_ADD_2,
	WDMA_SIDEBAND_SEL,
	WDMA_PREFETCH_TIME,
	WDMA_STASH_CFG,
	WDMA_PREFETCH_LEVEL,
	WDMA_DDREN_DEBUG,
	WDMA_INLINEROT_CTRL,
	WDMA_CRC_CTRL,
	WDMA_CRC_RESULT,
	WDMA_PARTIAL_WRITE,
	WDMA_PRE_URGENT_CON0,
	WDMA_PRE_URGENT_CON1,
	WDMA_PRE_URGENT_CON2,
	WDMA_MUTE_SAFE_CON0,
	WDMA_MUTE_SAFE_CON1,
	WDMA_MUTE_SAFE_CON2,
	WDMA_MUTE_URGENT_CON0,
	WDMA_MUTE_URGENT_CON1,
	WDMA_MUTE_URGENT_CON2,
	wdam_register_total,
};

u16 wdma_mt6995[] = {
	[WDMA_INTEN                ] = 0x000,
	[WDMA_INTSTA               ] = 0x004,
	[WDMA_EN                   ] = 0x008,
	[WDMA_RST                  ] = 0x00c,
	[WDMA_SMI_CON              ] = 0x010,
	[WDMA_CFG                  ] = 0x014,
	[WDMA_SRC_SIZE             ] = 0x018,
	[WDMA_CLIP_SIZE            ] = 0x01c,
	[WDMA_CLIP_COORD           ] = 0x020,
	[WDMA_SHADOW_CTRL          ] = 0x024,
	[WDMA_DST_W_IN_BYTE        ] = 0x028,
	[WDMA_ALPHA                ] = 0x02c,
	[WDMA_BKGD                 ] = 0x030,
	[WDMA_BKGD_MSB             ] = 0x034,
	[WDMA_BUF_CON1             ] = 0x038,
	[WDMA_UP_INTEN             ] = 0x060,
	[WDMA_UP_INTSTA            ] = 0x064,
	[WDMA_SCP_INTEN            ] = 0x068,
	[WDMA_SCP_INTSTA           ] = 0x06c,
	[WDMA_DST_UV_PITCH         ] = 0x078,
	[WDMA_DST_ADDR_OFFSET0     ] = 0x080,
	[WDMA_DST_ADDR_OFFSET1     ] = 0x084,
	[WDMA_DST_ADDR_OFFSET2     ] = 0x088,
	[WDMA_FLOW_CTRL_DBG        ] = 0x0a0,
	[WDMA_EXEC_DBG             ] = 0x0a4,
	[WDMA_INPUT_CNT_DBG        ] = 0x0a8,
	[WDMA_SMI_TRAFFIC_DBG      ] = 0x0ac,
	[WDMA_DEBUG                ] = 0x0b8,
	[WDMA_DUMMY_SEC            ] = 0x0cc,
	[WDMA_DUMMY                ] = 0x100,
	[WDMA_BUF_CON3             ] = 0x104,
	[WDMA_BUF_CON4             ] = 0x108,
	[WDMA_BUF_CON5             ] = 0x200,
	[WDMA_BUF_CON6             ] = 0x204,
	[WDMA_BUF_CON7             ] = 0x208,
	[WDMA_BUF_CON8             ] = 0x20c,
	[WDMA_BUF_CON9             ] = 0x210,
	[WDMA_BUF_CON10            ] = 0x214,
	[WDMA_BUF_CON11            ] = 0x218,
	[WDMA_BUF_CON12            ] = 0x21c,
	[WDMA_BUF_CON13            ] = 0x220,
	[WDMA_BUF_CON14            ] = 0x224,
	[WDMA_BUF_CON15            ] = 0x228,
	[WDMA_BUF_CON16            ] = 0x22c,
	[WDMA_BUF_CON17            ] = 0x230,
	[WDMA_BUF_CON18            ] = 0x234,
	[WDMA_DRS_CON0             ] = 0x250,
	[WDMA_DRS_CON1             ] = 0x254,
	[WDMA_DRS_CON2             ] = 0x258,
	[WDMA_DRS_CON3             ] = 0x25c,
	[WDMA_URGENT_CON0          ] = 0x260,
	[WDMA_URGENT_CON1          ] = 0x264,
	[WDMA_URGENT_CON2          ] = 0x268,
	[WDMA_UNCOMP_MON           ] = 0x280,
	[WDMA_COMP_MON             ] = 0x284,
	[WDMA_FIFO_PSEUDO_SIZE     ] = 0x288,
	[WDMA_DST_ADDR0            ] = 0xf00,
	[WDMA_DST_ADDR1            ] = 0xf04,
	[WDMA_DST_ADDR2            ] = 0xf08,
	[WDMA_SECURITY_DISABLE     ] = 0xf10,
	[WDMA_TARGET_LINE_THRESHOLD] = 0xf14,
	[WDMA_DST_ADDR0_MSB        ] = 0xf20,
	[WDMA_DST_ADDR1_MSB        ] = 0xf24,
	[WDMA_DST_ADDR2_MSB        ] = 0xf28,
	[WDMA_DST_ADDR_OFFSET0_MSB ] = 0xf30,
	[WDMA_DST_ADDR_OFFSET1_MSB ] = 0xf34,
	[WDMA_DST_ADDR_OFFSET2_MSB ] = 0xf38,
	[WDMA_DDREN_CTRL           ] = 0xf3c,
	[WDMA_AW_SLC               ] = 0xf40,
	[WDMA_SLC_ID               ] = 0xf44,
	[WDMA_SACRIFICE            ] = 0xf48,
	[WDMA_C00                  ] = 0xf4c,
	[WDMA_C01                  ] = 0xf50,
	[WDMA_C02                  ] = 0xf54,
	[WDMA_C10                  ] = 0xf58,
	[WDMA_C11                  ] = 0xf5c,
	[WDMA_C12                  ] = 0xf60,
	[WDMA_C20                  ] = 0xf64,
	[WDMA_C21                  ] = 0xf68,
	[WDMA_C22                  ] = 0xf6c,
	[WDMA_PRE_ADD_0            ] = 0xf70,
	[WDMA_PRE_ADD_1            ] = 0xf74,
	[WDMA_PRE_ADD_2            ] = 0xf78,
	[WDMA_POST_ADD_0           ] = 0xf7c,
	[WDMA_POST_ADD_1           ] = 0xf80,
	[WDMA_POST_ADD_2           ] = 0xf84,
	[WDMA_SIDEBAND_SEL         ] = 0xf88,
	[WDMA_PREFETCH_TIME        ] = 0xf90,
	[WDMA_STASH_CFG            ] = 0xf94,
	[WDMA_PREFETCH_LEVEL       ] = 0xf98,
	[WDMA_DDREN_DEBUG          ] = 0xf9c,
	[WDMA_INLINEROT_CTRL       ] = 0xfa0,
	[WDMA_CRC_CTRL             ] = 0xfa4,
	[WDMA_CRC_RESULT           ] = 0xfa8,
	[WDMA_PARTIAL_WRITE        ] = 0xfac,
	[WDMA_PRE_URGENT_CON0      ] = 0xfb0,
	[WDMA_PRE_URGENT_CON1      ] = 0xfb4,
	[WDMA_PRE_URGENT_CON2      ] = 0xfb8,
	[WDMA_MUTE_SAFE_CON0       ] = 0xfbc,
	[WDMA_MUTE_SAFE_CON1       ] = 0xfc0,
	[WDMA_MUTE_SAFE_CON2       ] = 0xfc4,
	[WDMA_MUTE_URGENT_CON0     ] = 0xfc8,
	[WDMA_MUTE_URGENT_CON1     ] = 0xfcc,
	[WDMA_MUTE_URGENT_CON2     ] = 0xfd0,
};

/* register mask */
#define VIDO_INT_MASK			0x00000007
#define VIDO_INT_EN_MASK		0x00000007

/* SMI offset */
#define SMI_LARB_NON_SEC_CON		0x380

int mml_wdma_racing_rdone;
module_param(mml_wdma_racing_rdone, int, 0644);

/* 0x1 for input crc, 0xd for output crc */
int mml_wdma_crc;
module_param(mml_wdma_crc, int, 0644);

int mml_wdma_bkgd_en;
module_param(mml_wdma_bkgd_en, int, 0644);
int mml_wdma_bkgd;
module_param(mml_wdma_bkgd, int, 0644);

int wdma_stash_delay = 20;
module_param(wdma_stash_delay, int, 0644);

/* ceil_m and floor_m helper function */
static u32 ceil_m(u64 n, u64 d)
{
	u32 reminder = do_div((n), (d));

	return n + (reminder != 0);
}

static u32 floor_m(u64 n, u64 d)
{
	do_div(n, d);
	return n;
}

enum mml_pq_read_mode {
	MML_PQ_EOF_MODE = 0,
	MML_PQ_SOF_MODE,
};

enum wdma_label {
	WDMA_LABEL_ADDR0 = 0,
	WDMA_LABEL_ADDR0_HIGH,
	WDMA_LABEL_ADDR1,
	WDMA_LABEL_ADDR1_HIGH,
	WDMA_LABEL_ADDR2,
	WDMA_LABEL_ADDR2_HIGH,
	WDMA_LABEL_TOTAL
};

static s32 wdma_write_ofst(struct cmdq_pkt *pkt,
			   dma_addr_t addr, dma_addr_t addr_high, u64 value)
{
	s32 ret;

	ret = cmdq_pkt_write(pkt, NULL, addr, value & GENMASK_ULL(31, 0), U32_MAX);
	if (ret)
		return ret;
	ret = cmdq_pkt_write(pkt, NULL, addr_high, value >> 32, U32_MAX);
	return ret;
}

static s32 wdma_write_addr(u32 comp_id, struct cmdq_pkt *pkt,
			   dma_addr_t addr, dma_addr_t addr_high, u64 value,
			   struct mml_task_reuse *reuse,
			   struct mml_pipe_cache *cache,
			   u16 *label_idx)
{
	s32 ret;

	ret = mml_write(comp_id, pkt, addr, value & GENMASK_ULL(31, 0), U32_MAX,
			reuse, cache, label_idx);
	if (ret)
		return ret;

	ret = mml_write(comp_id, pkt, addr_high, value >> 32, U32_MAX,
			reuse, cache, label_idx + 1);
	return ret;
}

static void wdma_update_addr(u32 comp_id, struct mml_task_reuse *reuse,
			     u16 label, u16 label_high, u64 value)
{
	mml_update(comp_id, reuse, label, value & GENMASK_ULL(31, 0));
	mml_update(comp_id, reuse, label_high, value >> 32);
}

struct wdma_data {
	const u16 *reg;
	u32 fifo;
	u32 tile_width;
	u8 read_mode;
	u8 px_per_tick;
	u8 rb_swap;		/* WA: version for rb channel swap behavior */
	bool stash;		/* enable stash prefetch with leading time */
	bool sideband;		/* sideband setting */
	u32 ostdl_stash_min;
	u32 ostdl_afbc_stash_min;
	u32 ddren_default;
};

static const struct wdma_data mt6995_mmlf_wdma_data = {
	.reg = wdma_mt6995,
	.fifo = 442,
	.tile_width = 512,
	.px_per_tick = 2,
	.read_mode = MML_PQ_SOF_MODE,
	.px_per_tick = 2,
	.stash = true,
	.sideband = true,
	.ostdl_stash_min = 49,
	.ostdl_afbc_stash_min = 513,
	.ddren_default = BIT(0),
};

struct mml_comp_wdma {
	struct mtk_ddp_comp ddp_comp;
	struct mml_comp comp;
	const struct wdma_data *data;
	const u16 *reg;
	bool ddp_bound;

	u16 event_eof;		/* wdma frame done */
	u16 event_bufa;		/* notify pipe0 that pipe1 ready buf a */
	u16 event_bufb;		/* notify pipe0 that pipe1 ready buf b */
	u16 event_buf_next;	/* notify pipe1 that pipe0 ready new round */
	int idx;

	struct device *mmu_dev;	/* for dmabuf to iova */
	struct device *mmu_dev_sec; /* for secure dmabuf to secure iova */
	/* smi register to config sram/dram mode */
	phys_addr_t smi_larb_con;
	/* inline rotate base addr */
	phys_addr_t irot_base[MML_PIPE_CNT];
	void __iomem *irot_va[MML_PIPE_CNT];

	u32 sram_cnt;
	u64 sram_pa;
	int irq;
	struct mml_pq_task *pq_task;
	/* TODO: will remove out in the feature */
	struct mml_pq_frame_data frame_data;
	bool dual;
	u32 jobid;
	u8 out_idx;
	u8 dest_cnt;
	struct workqueue_struct *wdma_ai_callback_wq;
	struct work_struct wdma_ai_callback_task;

	s32 (*clk_enable)(struct mml_comp *comp);
	s32 (*clk_disable)(struct mml_comp *comp, bool dpc);
};

/* meta data for each different frame config */
struct wdma_frame_data {
	u32 hw_fmt;
	/* 0 or 1 for 1st or 2nd out port */
	u8 out_idx;

	/* width and height before rotate */
	u32 out_w;
	u32 out_h;
	struct mml_rect compose;
	u32 y_stride;
	u32 uv_stride;
	u64 iova[MML_MAX_PLANES];
	u32 plane_offset[MML_MAX_PLANES];

	/* calculate in prepare and use as tile input */
	enum mml_orientation rotate;
	bool flip;
	bool en_x_crop;
	bool en_y_crop;
	struct mml_rect out_crop;
	u8 pending_x;
	u8 pending_y;

	/* following data calculate in init and use in tile command */
	u8 mat_en;
	u8 mat_sel;
	u32 dither_con;
	/* bits per pixel y */
	u32 bbp_y;
	/* bits per pixel uv */
	u32 bbp_uv;
	/* hor right shift uv */
	u32 hor_sh_uv;
	/* vert right shift uv */
	u32 ver_sh_uv;
	/* VIDO_FILT_TYPE_V Chroma down sample filter type */
	u32 filt_v;

	/* calculate in frame, use in each tile calc */
	u32 fifo_max_sz;
	u32 max_line_cnt;

	/* dvfs and qos */
	struct mml_frame_size max_size;
	u32 datasize;		/* qos data size in bytes */
	u32 stash_srt_bw;
	u32 stash_hrt_bw;
	u16 tile_last_x;
	u16 tile_last_y;

	struct {
		bool eol:1;	/* tile is end of current line */
		u8 sram:1;	/* sram ping pong idx of this tile */
	} wdone[256];

	/* array of indices to one of entry in cache entry list,
	 * use in reuse command
	 */
	u16 labels[WDMA_LABEL_TOTAL];

	u32 wdone_cnt;
};

static inline struct wdma_frame_data *wdma_frm_data(struct mml_comp_config *ccfg)
{
	return ccfg->data;
}

static inline struct mml_comp_wdma *comp_to_wdma(struct mml_comp *comp)
{
	return container_of(comp, struct mml_comp_wdma, comp);
}

struct wdma_ofst_addr {
	u64 y;	/* wdma_y_ofst_adr for VIDO_OFST_ADDR */
	u64 c;	/* wdma_c_ofst_adr for VIDO_OFST_ADDR_C */
	u64 v;	/* wdma_v_ofst_adr for VIDO_OFST_ADDR_V */
};

/* different wdma setting between each tile */
struct wdma_setting {
	/* parameters for calculation */
	u32 tar_xsize;
	/* result settings */
	u32 main_blk_width;
	u32 main_buf_line_num;
};

struct check_buf_param {
	u32 y_buf_size;
	u32 uv_buf_size;
	u32 y_buf_check;
	u32 uv_buf_check;
	u32 y_buf_width;
	u32 y_buf_usage;
	u32 uv_blk_width;
	u32 uv_blk_line;
	u32 uv_buf_width;
	u32 uv_buf_usage;
};

/* filt_h, filt_v, uv_xsel, uv_ysel */
static const u32 uv_table[2][4][2][4] = {
	{	/* YUV422 */
		{	/* 0 */
			{ 1 /* [1 2 1] */, 0 /* drop  */, 0, 2 },
			{ 2 /* [1 2 1] */, 0 /* drop  */, 1, 2 }, /* flip */
		}, {	/* 90 */
			{ 0 /* drop    */, 4 /* [1 1] */, 2, 1 },
			{ 0 /* drop    */, 3 /* [1 1] */, 2, 0 }, /* flip */
		}, {	/* 180 */
			{ 2 /* [1 2 1] */, 0 /* drop  */, 1, 2 },
			{ 1 /* [1 2 1] */, 0 /* drop  */, 0, 2 }, /* flip */
		}, {	/* 270 */
			{ 0 /* drop    */, 3 /* [1 1] */, 2, 0 },
			{ 0 /* drop    */, 4 /* [1 1] */, 2, 1 }, /* flip */
		},
	}, {	/* YUV420 */
		{	/* 0 */
			{ 1 /* [1 2 1] */, 3 /* [1 1] */, 0, 0 },
			{ 2 /* [1 2 1] */, 3 /* [1 1] */, 1, 0 }, /* flip */
		}, {	/* 90 */
			{ 1 /* [1 2 1] */, 4 /* [1 1] */, 0, 1 },
			{ 1 /* [1 2 1] */, 3 /* [1 1] */, 0, 0 }, /* flip */
		}, {	/* 180 */
			{ 2 /* [1 2 1] */, 4 /* [1 1] */, 1, 1 },
			{ 1 /* [1 2 1] */, 4 /* [1 1] */, 0, 1 }, /* flip */
		}, {	/* 270 */
			{ 2 /* [1 2 1] */, 3 /* [1 1] */, 1, 0 },
			{ 2 /* [1 2 1] */, 4 /* [1 1] */, 1, 1 }, /* flip */
		},
	}
};

static bool is_change_wx(u16 r, bool f)
{
	return ((r == MML_ROT_0 && f) ||
		(r == MML_ROT_180 && !f) ||
		r == MML_ROT_270);
}

static bool is_change_hy(u16 r, bool f)
{
	return ((r == MML_ROT_90 && !f) ||
		r == MML_ROT_180 ||
		(r == MML_ROT_270 && f));
}

static void wdma_config_left(struct mml_frame_dest *dest,
			     const struct mml_rect *out_crop,
			     struct wdma_frame_data *wdma_frm)
{
	wdma_frm->en_x_crop = true;
	wdma_frm->out_crop.left = 0;
	wdma_frm->out_crop.width = out_crop->width >> 1;

	if (MML_FMT_AFBC_ARGB(dest->data.format))
		wdma_frm->out_crop.width = round_up(wdma_frm->out_crop.width, 32);
	else if (MML_FMT_10BIT_PACKED(dest->data.format))
		wdma_frm->out_crop.width = round_up(wdma_frm->out_crop.width, 4);
	else if (wdma_frm->out_crop.width & 1)
		wdma_frm->out_crop.width++; /* round_up(2) */

	if (is_change_wx(wdma_frm->rotate, wdma_frm->flip))
		wdma_frm->out_crop.width = out_crop->width - wdma_frm->out_crop.width;
}

static void wdma_config_right(struct mml_frame_dest *dest,
			      const struct mml_rect *out_crop,
			      struct wdma_frame_data *wdma_frm)
{
	wdma_frm->en_x_crop = true;
	wdma_frm->out_crop.left = out_crop->width >> 1;

	if (MML_FMT_AFBC_ARGB(dest->data.format))
		wdma_frm->out_crop.left = round_up(wdma_frm->out_crop.left, 32);
	else if (MML_FMT_10BIT_PACKED(dest->data.format))
		wdma_frm->out_crop.left = round_up(wdma_frm->out_crop.left, 4);
	else if (wdma_frm->out_crop.left & 1)
		wdma_frm->out_crop.left++; /* round_up(2) */

	if (is_change_wx(wdma_frm->rotate, wdma_frm->flip))
		wdma_frm->out_crop.left = out_crop->width - wdma_frm->out_crop.left;
	wdma_frm->out_crop.width = out_crop->width - wdma_frm->out_crop.left;
}

static void wdma_config_pipe0(struct mml_frame_config *cfg,
			      struct mml_frame_dest *dest,
			      const struct mml_rect *out_crop,
			      struct wdma_frame_data *wdma_frm)
{
	wdma_config_left(dest, out_crop, wdma_frm);
}

static void wdma_config_pipe1(struct mml_frame_config *cfg,
			      struct mml_frame_dest *dest,
			      const struct mml_rect *out_crop,
			      struct wdma_frame_data *wdma_frm)
{
	wdma_config_right(dest, out_crop, wdma_frm);
}

static void wdma_config_smi(struct mml_comp_wdma *wdma,
	struct mml_frame_config *cfg, struct cmdq_pkt *pkt)
{
	const enum mml_mode mode = cfg->info.mode;
	u32 mask = GENMASK(19, 16) | (0x1 << 3);
	u32 value;

	if (!wdma->smi_larb_con)
		return;

	/* config smi addr to emi (iova) or sram, and bw throttling */
	if (mode == MML_MODE_MML_DECOUPLE)
		value = 0x1 << 3;
	else
		value = 0;

	cmdq_pkt_write(pkt, NULL, wdma->smi_larb_con, value, mask);
}

static s32 wdma_prepare(struct mml_comp *comp, struct mml_task *task,
			struct mml_comp_config *ccfg)
{
	struct mml_frame_config *cfg = task->config;
	struct wdma_frame_data *wdma_frm;
	struct mml_frame_dest *dest;
	struct mml_rect out_crop;
	u8 i;

	/* initialize component frame data for current frame config */
	wdma_frm = kzalloc(sizeof(*wdma_frm), GFP_KERNEL);
	ccfg->data = wdma_frm;

	/* cache out index for easy use */
	wdma_frm->out_idx = ccfg->node->out_idx;
	wdma_frm->rotate = cfg->out_rotate[wdma_frm->out_idx];
	wdma_frm->flip = cfg->out_flip[wdma_frm->out_idx];

	/* select output port struct */
	dest = &cfg->info.dest[wdma_frm->out_idx];

	wdma_frm->compose = dest->compose;
	wdma_frm->y_stride = dest->data.y_stride;
	wdma_frm->uv_stride = dest->data.uv_stride;
	if (wdma_frm->rotate == MML_ROT_0 || wdma_frm->rotate == MML_ROT_180) {
		wdma_frm->out_w = dest->data.width;
		wdma_frm->out_h = dest->data.height;
	} else {
		wdma_frm->out_w = dest->data.height;
		wdma_frm->out_h = dest->data.width;
		swap(wdma_frm->compose.width, wdma_frm->compose.height);
	}

	/* make sure uv stride data */
	if (MML_FMT_PLANE(dest->data.format) > 1 && !wdma_frm->uv_stride)
		wdma_frm->uv_stride = mml_color_get_min_uv_stride(
			dest->data.format, dest->data.width);

	/* plane offset for later use */
	for (i = 0; i < task->buf.dest[wdma_frm->out_idx].cnt; i++)
		wdma_frm->plane_offset[i] = dest->data.plane_offset[i];

	out_crop.left = 0;
	out_crop.top = 0;
	out_crop.width = wdma_frm->out_w;
	out_crop.height = wdma_frm->out_h;

	if (cfg->dual) {
		if (ccfg->pipe == 0)
			wdma_config_pipe0(cfg, dest, &out_crop, wdma_frm);
		else
			wdma_config_pipe1(cfg, dest, &out_crop, wdma_frm);
	} else {
		/* assign full frame */
		wdma_frm->en_x_crop = true;
		wdma_frm->out_crop = out_crop;
	}

	return (s32)sizeof(*wdma_frm);
}

static s32 wdma_buf_map(struct mml_comp *comp, struct mml_task *task,
			const struct mml_path_node *node)
{
	struct mml_comp_wdma *wdma = comp_to_wdma(comp);
	struct mml_frame_config *cfg = task->config;
	struct mml_file_buf *dest_buf = &task->buf.dest[node->out_idx];
	s32 ret = 0;

	mml_trace_ex_begin("%s", __func__);

	if (!dest_buf->dma[0].iova) {

		mml_mmp(buf_map, MMPROFILE_FLAG_START,
			((u64)task->job.jobid << 16) | comp->id, 0);

		/* get iova */
		ret = mml_buf_iova_get(cfg->info.src.secure ? wdma->mmu_dev_sec : wdma->mmu_dev,
			dest_buf);
		if (ret < 0)
			mml_err("%s iova fail %d", __func__, ret);

		mml_mmp(buf_map, MMPROFILE_FLAG_END,
			((u64)task->job.jobid << 16) | comp->id,
			(unsigned long)dest_buf->dma[0].iova);
	}

	mml_trace_ex_end();

	mml_msg("%s comp %u dma %p iova %#11llx (%u) %#11llx (%u) %#11llx (%u)",
		__func__, comp->id, dest_buf->dma[0].dmabuf,
		dest_buf->dma[0].iova,
		dest_buf->size[0],
		dest_buf->dma[1].iova,
		dest_buf->size[1],
		dest_buf->dma[2].iova,
		dest_buf->size[2]);

	return ret;
}

static s32 wdma_buf_prepare(struct mml_comp *comp, struct mml_task *task,
			    struct mml_comp_config *ccfg)
{
	struct wdma_frame_data *wdma_frm = wdma_frm_data(ccfg);
	struct mml_file_buf *dest_buf = &task->buf.dest[wdma_frm->out_idx];
	u32 i;

	for (i = 0; i < dest_buf->cnt; i++)
		wdma_frm->iova[i] = dest_buf->dma[i].iova;

	if (!wdma_frm->iova[0])
		return -EINVAL;

	return 0;
}

static s32 wdma_tile_prepare(struct mml_comp *comp, struct mml_task *task,
			     struct mml_comp_config *ccfg,
			     struct tile_func_block *func,
			     union mml_tile_data *data)
{
	struct wdma_frame_data *wdma_frm = wdma_frm_data(ccfg);
	struct mml_frame_config *cfg = task->config;
	struct mml_frame_dest *dest = &cfg->info.dest[wdma_frm->out_idx];
	struct mml_comp_wdma *wdma = comp_to_wdma(comp);

	data->wdma.dest_fmt = dest->data.format;
	data->wdma.alpha = cfg->alpharot || cfg->alpharsz;

	/* reuse wdma_frm data which processed with rotate and dual */
	data->wdma.enable_x_crop = wdma_frm->en_x_crop;
	data->wdma.enable_y_crop = wdma_frm->en_y_crop;
	data->wdma.crop = wdma_frm->out_crop;

	func->full_size_x_in = wdma_frm->out_w;
	func->full_size_y_in = wdma_frm->out_h;
	func->full_size_x_out = wdma_frm->out_w;
	func->full_size_y_out = wdma_frm->out_h;

	data->wdma.max_width = wdma->data->tile_width;
	/* WDMA support crop capability */
	func->type = TILE_TYPE_WDMA | TILE_TYPE_CROP_EN;
	func->init_func = tile_wdma_init;
	func->for_func = tile_wdma_for;
	func->back_func = tile_wdma_back;
	func->data = data;
	func->enable_flag = true;

	return 0;
}

static const struct mml_comp_tile_ops wdma_tile_ops = {
	.prepare = wdma_tile_prepare,
};

static u32 wdma_get_label_count(struct mml_comp *comp, struct mml_task *task,
				struct mml_comp_config *ccfg)
{
	return WDMA_LABEL_TOTAL;
}

static void wdma_color_fmt(struct mml_frame_config *cfg,
			   struct wdma_frame_data *wdma_frm)
{
	u32 fmt = cfg->info.dest[wdma_frm->out_idx].data.format;
	u16 profile_in = cfg->info.src.profile;
	u16 profile_out = cfg->info.dest[wdma_frm->out_idx].data.profile;

	wdma_frm->mat_en = 0;
	wdma_frm->mat_sel = 15;
	wdma_frm->bbp_y = MML_FMT_BITS_PER_PIXEL(fmt);

	switch (fmt) {
	case MML_FMT_GREY:
		/* Y only */
		wdma_frm->bbp_uv = 0;
		wdma_frm->hor_sh_uv = 0;
		wdma_frm->ver_sh_uv = 0;
		break;
	case MML_FMT_RGB565:
	case MML_FMT_BGR565:
	case MML_FMT_RGB888:
	case MML_FMT_BGR888:
		wdma_frm->bbp_uv = 0;
		wdma_frm->hor_sh_uv = 0;
		wdma_frm->ver_sh_uv = 0;
		wdma_frm->mat_en = 1;
		break;
	case MML_FMT_RGBA8888:
	case MML_FMT_BGRA8888:
	case MML_FMT_ARGB8888:
	case MML_FMT_ABGR8888:
		wdma_frm->bbp_uv = 0;
		wdma_frm->hor_sh_uv = 0;
		wdma_frm->ver_sh_uv = 0;
		wdma_frm->mat_en = 1;
		break;
	/* HW_SUPPORT_10BIT_PATH */
	case MML_FMT_ARGB2101010:
	case MML_FMT_ABGR2101010:
		wdma_frm->hw_fmt = 11;
		wdma_frm->bbp_uv = 0;
		wdma_frm->hor_sh_uv = 0;
		wdma_frm->ver_sh_uv = 0;
		wdma_frm->mat_en = 1;
		break;
	case MML_FMT_UYVY:
	case MML_FMT_VYUY:
	case MML_FMT_YUYV:
	case MML_FMT_YVYU:
		wdma_frm->bbp_uv = 0;
		wdma_frm->hor_sh_uv = 0;
		wdma_frm->ver_sh_uv = 0;
		break;
	case MML_FMT_I420:
	case MML_FMT_YV12:
		/* YUV420, 3 plane */
		wdma_frm->bbp_uv = 8;
		wdma_frm->hor_sh_uv = 1;
		wdma_frm->ver_sh_uv = 1;
		break;
	case MML_FMT_NV12:
	case MML_FMT_NV21:
		/* YUV420, 2 plane */
		wdma_frm->bbp_uv = 16;
		wdma_frm->hor_sh_uv = 1;
		wdma_frm->ver_sh_uv = 1;
		break;
	default:
		mml_err("[wdma] not support format %x", fmt);
		break;
	}

	/*
	 * 4'b0000:  0 RGB to JPEG
	 * 4'b0001:  1 RGB to FULL709
	 * 4'b0010:  2 RGB to BT601
	 * 4'b0011:  3 RGB to BT709
	 * 4'b0100:  4 JPEG to RGB
	 * 4'b0101:  5 FULL709 to RGB
	 * 4'b0110:  6 BT601 to RGB
	 * 4'b0111:  7 BT709 to RGB
	 * 4'b1000:  8 JPEG to BT601 / FULL709 to BT709
	 * 4'b1001:  9 JPEG to BT709
	 * 4'b1010: 10 BT601 to JPEG / BT709 to FULL709
	 * 4'b1011: 11 BT709 to JPEG
	 * 4'b1100: 12 BT709 to BT601
	 * 4'b1101: 13 BT601 to BT709
	 * 4'b1110: 14 JPEG to FULL709
	 * 4'b1111: 15 IDENTITY
	 *             FULL709 to JPEG
	 *             FULL709 to BT601
	 *             BT601 to FULL709
	 */
	if (profile_in == MML_YCBCR_PROFILE_BT2020 ||
	    profile_in == MML_YCBCR_PROFILE_FULL_BT2020)
		profile_in = MML_YCBCR_PROFILE_BT709;

	if (wdma_frm->mat_en == 1) {
		if (MML_FMT_IS_RGB(cfg->info.src.format) &&
		    !cfg->info.dest[wdma_frm->out_idx].pq_config.en)
			wdma_frm->mat_sel = 5;
		else if (profile_in == MML_YCBCR_PROFILE_BT601)
			wdma_frm->mat_sel = 6;
		else if (profile_in == MML_YCBCR_PROFILE_BT709)
			wdma_frm->mat_sel = 7;
		else if (profile_in == MML_YCBCR_PROFILE_JPEG)
			wdma_frm->mat_sel = 4;
		else if (profile_in == MML_YCBCR_PROFILE_FULL_BT709)
			wdma_frm->mat_sel = 5;
		else
			mml_err("[wdma] unknown profile conversion %x",
				profile_in);
	} else {
		if (profile_in == MML_YCBCR_PROFILE_JPEG &&
		    profile_out == MML_YCBCR_PROFILE_BT601) {
			wdma_frm->mat_en = 1;
			wdma_frm->mat_sel = 8;
		} else if (profile_in == MML_YCBCR_PROFILE_JPEG &&
			   profile_out == MML_YCBCR_PROFILE_BT709) {
			wdma_frm->mat_en = 1;
			wdma_frm->mat_sel = 9;
		} else if (profile_in == MML_YCBCR_PROFILE_BT601 &&
			   profile_out == MML_YCBCR_PROFILE_JPEG) {
			wdma_frm->mat_en = 1;
			wdma_frm->mat_sel = 10;
		} else if (profile_in == MML_YCBCR_PROFILE_BT709 &&
			   profile_out == MML_YCBCR_PROFILE_JPEG) {
			wdma_frm->mat_en = 1;
			wdma_frm->mat_sel = 11;
		} else if (profile_in == MML_YCBCR_PROFILE_BT709 &&
			   profile_out == MML_YCBCR_PROFILE_BT601) {
			wdma_frm->mat_en = 1;
			wdma_frm->mat_sel = 12;
		} else if (profile_in == MML_YCBCR_PROFILE_BT601 &&
			   profile_out == MML_YCBCR_PROFILE_BT709) {
			wdma_frm->mat_en = 1;
			wdma_frm->mat_sel = 13;
		} else if (profile_in == MML_YCBCR_PROFILE_JPEG &&
			   profile_out == MML_YCBCR_PROFILE_FULL_BT709) {
			wdma_frm->mat_en = 1;
			wdma_frm->mat_sel = 14;
		} else if (profile_in == MML_YCBCR_PROFILE_FULL_BT709 &&
			   profile_out == MML_YCBCR_PROFILE_BT709) {
			wdma_frm->mat_en = 1;
			wdma_frm->mat_sel = 8;
		} else if (profile_in == MML_YCBCR_PROFILE_BT709 &&
			   profile_out == MML_YCBCR_PROFILE_FULL_BT709) {
			wdma_frm->mat_en = 1;
			wdma_frm->mat_sel = 10;
		}
	}

	/* Enable 10-bit input */
	if (!MML_FMT_10BIT(fmt)) {
		wdma_frm->mat_en = 1;
		/* Enable 10-to-8 dither */
		if (MML_FMT_10BIT(cfg->info.src.format)) {
			wdma_frm->dither_con = (0x1 << 23) +
				 (0x1 << 22) +
				 (0x1 << 21) +
				 (0x0 << 2) +
				 (0x0 << 0);
		}
	}
}

static void calc_plane_offset(u32 left, u32 top,
			      u32 y_stride, u32 uv_stride,
			      u32 bbp_y, u32 bbp_uv,
			      u32 hor_sh_uv, u32 ver_sh_uv,
			      u32 *offset)
{
	if (!left && !top)
		return;

	offset[0] += (left * bbp_y >> 3) + (y_stride * top);

	offset[1] += (left >> hor_sh_uv) * (bbp_uv >> 3) +
		     (top >> ver_sh_uv) * uv_stride;

	offset[2] += (left >> hor_sh_uv) * (bbp_uv >> 3) +
		     (top >> hor_sh_uv) * uv_stride;
}

static void wdma_calc_hw_buf_setting(const struct mml_comp_wdma *wdma,
				     const struct mml_frame_config *cfg,
				     const struct mml_frame_dest *dest,
				     struct wdma_frame_data *wdma_frm)
{
	const u32 dest_fmt = dest->data.format;

	if (MML_FMT_YUV422(dest_fmt)) {
		if (MML_FMT_PLANE(dest_fmt) == 1) {
			wdma_frm->fifo_max_sz = wdma->data->tile_width * 32;
			wdma_frm->max_line_cnt = 32;
		} else {
			wdma_frm->fifo_max_sz = wdma->data->tile_width * 48;
			wdma_frm->max_line_cnt = 48;
		}
	} else if (MML_FMT_YUV420(dest_fmt)) {
		wdma_frm->fifo_max_sz = wdma->data->tile_width * 64;
		wdma_frm->max_line_cnt = 64;
	} else if (dest_fmt == MML_FMT_GREY) {
		wdma_frm->fifo_max_sz = wdma->data->tile_width * 64;
		wdma_frm->max_line_cnt = 64;
	} else {
		wdma_frm->fifo_max_sz = wdma->data->tile_width * 32;
		wdma_frm->max_line_cnt = 32;
	}
}

static void wdma_config_addr(const struct mml_comp_wdma *wdma,
			     const struct mml_frame_dest *dest,
			     const u32 dest_fmt,
			     const phys_addr_t base_pa,
			     struct wdma_frame_data *wdma_frm,
			     struct cmdq_pkt *pkt,
			     struct mml_task_reuse *reuse,
			     struct mml_pipe_cache *cache)
{
	u64 addr_c, addr_v, addr;

	mml_msg("%s base %#llx+%u %#llx+%u %#llx+%u",
		__func__,
		wdma_frm->iova[0], wdma_frm->plane_offset[0],
		wdma_frm->iova[1], wdma_frm->plane_offset[1],
		wdma_frm->iova[2], wdma_frm->plane_offset[2]);

	addr = wdma_frm->iova[0] + wdma_frm->plane_offset[0];
	addr_c = wdma_frm->iova[1] + wdma_frm->plane_offset[1];
	addr_v = wdma_frm->iova[2] + wdma_frm->plane_offset[2];

	if (!mml_slt) {
		/* Write frame base address */
		wdma_write_addr(wdma->comp.id, pkt,
				base_pa + wdma->reg[WDMA_DST_ADDR0],
				base_pa + wdma->reg[WDMA_DST_ADDR0_MSB], addr,
				reuse, cache, &wdma_frm->labels[WDMA_LABEL_ADDR0]);
		wdma_write_addr(wdma->comp.id, pkt,
				base_pa + wdma->reg[WDMA_DST_ADDR1],
				base_pa + wdma->reg[WDMA_DST_ADDR1_MSB], addr_c,
				reuse, cache, &wdma_frm->labels[WDMA_LABEL_ADDR1]);
		wdma_write_addr(wdma->comp.id, pkt,
				base_pa + wdma->reg[WDMA_DST_ADDR2],
				base_pa + wdma->reg[WDMA_DST_ADDR2_MSB], addr_v,
				reuse, cache, &wdma_frm->labels[WDMA_LABEL_ADDR2]);
	}
}

static void wdma_config_ready(struct mml_comp_wdma *wdma,
	struct mml_frame_config *cfg, u32 pipe, struct cmdq_pkt *pkt,
	bool enable)
{
	const struct mml_topology_path *path = cfg->path[pipe];
	phys_addr_t sel;
	u32 shift, mask;
	u32 sel_off = mml_sys_get_reg_ready_sel(path->mmlsys);

	if (!sel_off)
		return;
	sel = path->mmlsys->base_pa + sel_off;

	if (wdma->idx == 0)
		shift = 0;
	else if (wdma->idx == 1)
		shift = 3;
	else
		return;
	mask = cfg->dual ? (0x7 << shift) | GENMASK(31, 6) : U32_MAX;

	if (mml_wdma_racing_rdone) {
		/* debug mode, make rdone to wdma tie 1 */
		cmdq_pkt_write(pkt, NULL, sel, 0x24, U32_MAX);
		return;
	}

	if (!enable) {
		cmdq_pkt_write(pkt, NULL, sel, 0, mask);
	} else if (cfg->disp_dual) {
		/* 1:2 or 2:2 monitor both disp0 and disp1, mdpsys merge ready */
		cmdq_pkt_write(pkt, NULL, sel, 2 << shift, mask);
	} else {
		/* 1:1 or 2:1 monitor only disp0 */
		cmdq_pkt_write(pkt, NULL, sel, 0, mask);
	}
}

static s32 wdma_config_frame(struct mml_comp *comp, struct mml_task *task,
			     struct mml_comp_config *ccfg)
{
	struct mml_comp_wdma *wdma = comp_to_wdma(comp);
	struct mml_frame_config *cfg = task->config;
	struct wdma_frame_data *wdma_frm = wdma_frm_data(ccfg);
	struct mml_frame_dest *dest = &cfg->info.dest[wdma_frm->out_idx];
	struct cmdq_pkt *pkt = task->pkts[ccfg->pipe];
	struct mml_task_reuse *reuse = &task->reuse[ccfg->pipe];
	struct mml_pipe_cache *cache = &cfg->cache[ccfg->pipe];

	const phys_addr_t base_pa = comp->base_pa;
	const u32 src_fmt = cfg->info.src.format;
	const u32 dest_fmt = dest->data.format;
	const u16 rotate = wdma_frm->rotate;
	const u8 flip = wdma_frm->flip ? 1 : 0;
	const u32 h_subsample = MML_FMT_H_SUBSAMPLE(dest_fmt);
	const u32 v_subsample = MML_FMT_V_SUBSAMPLE(dest_fmt);
	const u8 plane = MML_FMT_PLANE(dest_fmt);
	const u32 preultra_en = 1;	/* always enable wdma pre-ultra */
	const u32 hw_fmt = MML_FMT_10BIT(dest_fmt) ? wdma_frm->hw_fmt :
		MML_FMT_HW_FORMAT(dest_fmt); /* wdma 10 bit setting diff */
	const u32 bkgden = mml_wdma_bkgd_en ? 1 : 0;
	const u32 ufo = MML_FMT_BLOCK(dest_fmt);
	const u32 ufo_10b = ufo && MML_FMT_10BIT(dest_fmt);

	u32 out_swap = MML_FMT_SWAP(dest_fmt);
	u32 uv_xsel, uv_ysel;
	u32 preultra;

	/* clear event */
	cmdq_pkt_clear_event(pkt, wdma->event_eof);

	wdma_color_fmt(cfg, wdma_frm);

	/* calculate for later config tile use */
	wdma_calc_hw_buf_setting(wdma, cfg, dest, wdma_frm);

	mml_msg("use config %p wdma %p", cfg, wdma);

	if (cfg->info.mode == MML_MODE_DDP_ADDON && ccfg->node->out_idx == MML_MAX_OUTPUTS - 1 &&
			task->pq_param[0].src_hdr_video_mode == MML_PQ_AIREGION) {
		/* TODO: need to fix pq_task */
		wdma->pq_task = task->pq_task;
		wdma->dual = task->config->dual;
		wdma->out_idx = ccfg->node->out_idx;
		wdma->jobid = task->job.jobid;
		wdma->dest_cnt = cfg->info.dest_cnt;
		wdma->frame_data.size_info.out_rotate[ccfg->node->out_idx] =
			cfg->out_rotate[ccfg->node->out_idx];
		memcpy(&wdma->frame_data.pq_param, task->pq_param,
			MML_MAX_OUTPUTS * sizeof(struct mml_pq_param));
		memcpy(&wdma->frame_data.info, &task->config->info,
			sizeof(struct mml_frame_info));
		memcpy(&wdma->frame_data.frame_out, &task->config->frame_out,
			MML_MAX_OUTPUTS * sizeof(struct mml_frame_size));
		memcpy(&wdma->frame_data.size_info.frame_in_crop_s[0],
			&cfg->frame_in_crop[0],
			MML_MAX_OUTPUTS *sizeof(struct mml_crop));

		wdma->frame_data.size_info.crop_size_s.width =
			cfg->frame_tile_sz.width;
		wdma->frame_data.size_info.crop_size_s.height =
			cfg->frame_tile_sz.height;
		wdma->frame_data.size_info.frame_size_s.width = cfg->frame_in.width;
		wdma->frame_data.size_info.frame_size_s.height = cfg->frame_in.height;
	}

	/* Enable engine */
	cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[WDMA_EN], 0x01, 0x00000001);
	cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[WDMA_INTEN], 0x01, 0x00000001);

	if (mml_wdma_crc)
		cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[WDMA_CRC_CTRL],
			mml_wdma_crc, U32_MAX);

	/* Enable shadow */
	cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[WDMA_SHADOW_CTRL],
		(cfg->shadow ? 0 : BIT(1)) | 0x1, U32_MAX);

	if (h_subsample) {	/* YUV422/420 out */
		wdma_frm->filt_v = MML_FMT_V_SUBSAMPLE(src_fmt) ||
			 MML_FMT_GROUP(src_fmt) == 2 ?
			 0 : uv_table[v_subsample][rotate][flip][1];
		uv_xsel = uv_table[v_subsample][rotate][flip][2];
		uv_ysel = uv_table[v_subsample][rotate][flip][3];
	} else if (dest_fmt == MML_FMT_GREY) {
		uv_xsel = 0;
		uv_ysel = 0;
	} else {
		uv_xsel = 2;
		uv_ysel = 2;
	}

	/* Note: check odd size roi_w & roi_h for uv_xsel/uv_ysel */
	if ((wdma_frm->compose.width & 0x1) && uv_xsel == 1)
		uv_xsel = 0;
	if ((wdma_frm->compose.height & 0x1) && uv_ysel == 1)
		uv_ysel = 0;

	/* Note: WDMA not support UV swap */
	if (out_swap == 1 && MML_FMT_PLANE(dest_fmt) == 3) {
		swap(wdma_frm->iova[1], wdma_frm->iova[2]);
		swap(wdma_frm->plane_offset[1], wdma_frm->plane_offset[2]);
	}

	if (!mml_slt)
		wdma_config_smi(wdma, cfg, pkt);


	calc_plane_offset(wdma_frm->compose.left, wdma_frm->compose.top,
		wdma_frm->y_stride, wdma_frm->uv_stride,
		wdma_frm->bbp_y, wdma_frm->bbp_uv,
		wdma_frm->hor_sh_uv, wdma_frm->ver_sh_uv,
		wdma_frm->plane_offset);

	/* normal dram case config wdma iova with reuse */
	wdma_config_addr(wdma, dest, dest_fmt, base_pa,
			 wdma_frm, pkt, reuse, cache);
	/* always turn off ready to wdma */
	wdma_config_ready(wdma, cfg, ccfg->pipe, pkt, false);

	/* and clear inlinerot enable since last frame maybe racing mode */
	cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[WDMA_INLINEROT_CTRL], 0, U32_MAX);

	if (cfg->info.mode == MML_MODE_DIRECT_LINK) {
		if (wdma->data->sideband)
			cmdq_pkt_write(pkt, NULL,
				base_pa + wdma->reg[WDMA_SIDEBAND_SEL],
				0x11, U32_MAX);
		cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[WDMA_DDREN_CTRL],
			wdma->data->ddren_default | BIT(1), U32_MAX);
	}

	/* Write frame related registers */
	/*
	cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[VIDO_CTRL],
		       (uv_ysel		<< 30) +
		       (uv_xsel		<< 28) +
		       (preultra_en	<< 14) +
		       (crop_en		<< 12) +
		       (out_swap	<<  8) +
		       (bkgden		<<  5) +
		       (hw_fmt		<<  0), 0xf131512f);
	*/
	cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[WDMA_CFG],
		       (wdma_frm->mat_sel << 24) +
		       (bkgden		  << 20) +
		       (ufo_10b		  << 19) +
		       (ufo		  << 18) +
		       (out_swap	  << 16) +
		       (wdma_frm->mat_en  << 11) +
		       (out_swap	  << 10) +
		       (out_swap	  << 9) +
		       (hw_fmt		  << 4) +
		       wdma_frm->dither_con, 0xffd0eff);
	cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[WDMA_BUF_CON1],
		       (preultra_en << 30), 0x40000000);

	if (unlikely(mml_wdma_bkgd_en)) {
		cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[WDMA_CFG], BIT(20), BIT(20));
		cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[WDMA_BKGD], mml_wdma_bkgd, U32_MAX);
	}

	/* set ESL */
	if (plane == 3 || plane == 2 || hw_fmt == 7)	/* 3-plane, 2-plane, Y8 */
		preultra = (216 << 12) + (196 << 0);
	else if (hw_fmt == 0 || hw_fmt == 1)		/* RGB */
		preultra = (136 << 12) + (76 << 0);
	else if (hw_fmt == 2 || hw_fmt == 3)		/* ARGB */
		preultra = (96 << 12) + (16 << 0);
	else if (hw_fmt == 4 || hw_fmt == 5)		/* UYVY */
		preultra = (176 << 12) + (136 << 0);
	else
		preultra = 0;
	/*
	cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[VIDO_DMA_PREULTRA], preultra,
		       U32_MAX);
	*/

	/* Write frame Y stride */
	cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[WDMA_DST_W_IN_BYTE], wdma_frm->y_stride,
		       U32_MAX);
	/* Write frame UV stride */
	cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[WDMA_DST_UV_PITCH], wdma_frm->uv_stride,
		       U32_MAX);

	/* Set the fixed ALPHA as 0xff */
	/*
	cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[VIDO_DITHER], 0xff000000, U32_MAX);
	*/
	/* Set VIDO_RSV_1 */
	/*
	cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[VIDO_RSV_1], 0x80000000, 0x80000000);
	*/
	/* Set VIDO_FIFO_TEST */
	cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[WDMA_FIFO_PSEUDO_SIZE],
		       wdma->data->fifo, 0xffff);
	return 0;
}

static void wdma_tile_calc(const struct mml_task *task,
			   const struct mml_comp_wdma *wdma,
			   const struct mml_frame_dest *dest,
			   const struct mml_frame_tile *tout,
			   const struct mml_tile_engine *tile,
			   const u32 idx,
			   const enum mml_mode mode,
			   struct wdma_frame_data *wdma_frm,
			   struct wdma_ofst_addr *ofst)
{
	/* Following data retrieve from tile calc result */
	u64 out_xs = wdma_frm->pending_x ? round_up(tile->out.xs, 2) : tile->out.xs;
	u64 out_ys = wdma_frm->pending_y ? round_up(tile->out.ys, 2) : tile->out.ys;
	u32 out_w = wdma_frm->out_w;
	u32 out_h = wdma_frm->out_h;
	u32 sram_block = 0;		/* buffer block number for sram */
	const char *msg = "";
	bool tile_eol = false;

	if (wdma_frm->rotate == MML_ROT_0 && !wdma_frm->flip) {
		/* Target Y offset */
		ofst->y = out_ys * wdma_frm->y_stride +
			  (out_xs * wdma_frm->bbp_y >> 3);

		/* Target U offset */
		ofst->c = (out_ys >> wdma_frm->ver_sh_uv) *
			  wdma_frm->uv_stride +
			  ((out_xs >> wdma_frm->hor_sh_uv) *
			  wdma_frm->bbp_uv >> 3);

		/* Target V offset */
		ofst->v = (out_ys >> wdma_frm->ver_sh_uv) *
			  wdma_frm->uv_stride +
			  ((out_xs >> wdma_frm->hor_sh_uv) *
			  wdma_frm->bbp_uv >> 3);

		msg = "No flip and no rotation";
	} else if (wdma_frm->rotate == MML_ROT_0 && wdma_frm->flip) {
		/* Target Y offset */
		ofst->y = out_ys * wdma_frm->y_stride +
			  ((out_w - out_xs) *
			  wdma_frm->bbp_y >> 3) - 1;

		/* Target U offset */
		ofst->c = (out_ys >> wdma_frm->ver_sh_uv) *
			  wdma_frm->uv_stride +
			  (((out_w - out_xs) >>
			  wdma_frm->hor_sh_uv) * wdma_frm->bbp_uv >> 3) - 1;

		/* Target V offset */
		ofst->v = (out_ys >> wdma_frm->ver_sh_uv) *
			  wdma_frm->uv_stride +
			  (((out_w - out_xs) >>
			  wdma_frm->hor_sh_uv) * wdma_frm->bbp_uv >> 3) - 1;

		msg = "Flip without rotation";
	} else if (wdma_frm->rotate == MML_ROT_90 && !wdma_frm->flip) {
		/* Target Y offset */
		ofst->y = out_xs * wdma_frm->y_stride +
			  ((out_h - out_ys) *
			  wdma_frm->bbp_y >> 3) - 1;

		/* Target U offset */
		ofst->c = (out_xs >> wdma_frm->ver_sh_uv) *
			  wdma_frm->uv_stride +
			  (((out_h - out_ys) >>
			  wdma_frm->hor_sh_uv) * wdma_frm->bbp_uv >> 3) - 1;

		/* Target V offset */
		ofst->v = (out_xs >> wdma_frm->ver_sh_uv) *
			  wdma_frm->uv_stride +
			  (((out_h - out_ys) >>
			  wdma_frm->hor_sh_uv) * wdma_frm->bbp_uv >> 3) - 1;

		msg = "Rotate 90 degree only";
	} else if (wdma_frm->rotate == MML_ROT_90 && wdma_frm->flip) {
		/* Target Y offset */
		ofst->y = out_xs * wdma_frm->y_stride +
			  (out_ys * wdma_frm->bbp_y >> 3);

		/* Target U offset */
		ofst->c = (out_xs >> wdma_frm->ver_sh_uv) *
			  wdma_frm->uv_stride +
			  ((out_ys >> wdma_frm->hor_sh_uv) *
			  wdma_frm->bbp_uv >> 3);

		/* Target V offset */
		ofst->v = (out_xs >> wdma_frm->ver_sh_uv) *
			  wdma_frm->uv_stride +
			  ((out_ys >> wdma_frm->hor_sh_uv) *
			  wdma_frm->bbp_uv >> 3);

		msg = "Flip and Rotate 90 degree";
	} else if (wdma_frm->rotate == MML_ROT_180 && !wdma_frm->flip) {
		/* Target Y offset */
		ofst->y = (out_h - out_ys - 1) *
			  wdma_frm->y_stride +
			  ((out_w - out_xs) *
			  wdma_frm->bbp_y >> 3) - 1;

		/* Target U offset */
		ofst->c = ((out_h - out_ys - 1) >>
			  wdma_frm->ver_sh_uv) * wdma_frm->uv_stride +
			  (((out_w - out_xs) >>
			  wdma_frm->hor_sh_uv) * wdma_frm->bbp_uv >> 3) - 1;

		/* Target V offset */
		ofst->v = ((out_h - out_ys - 1) >>
			  wdma_frm->ver_sh_uv) * wdma_frm->uv_stride +
			  (((out_w - out_xs) >>
			  wdma_frm->hor_sh_uv) * wdma_frm->bbp_uv >> 3) - 1;

		msg = "Rotate 180 degree only";
	} else if (wdma_frm->rotate == MML_ROT_180 && wdma_frm->flip) {
		/* Target Y offset */
		ofst->y = (out_h - out_ys - 1) *
			  wdma_frm->y_stride +
			  (out_xs * wdma_frm->bbp_y >> 3);

		/* Target U offset */
		ofst->c = ((out_h - out_ys - 1) >>
			  wdma_frm->ver_sh_uv) * wdma_frm->uv_stride +
			  ((out_xs >> wdma_frm->hor_sh_uv) *
			  wdma_frm->bbp_uv >> 3);

		/* Target V offset */
		ofst->v = ((out_h - out_ys - 1) >>
			  wdma_frm->ver_sh_uv) * wdma_frm->uv_stride +
			  ((out_xs >> wdma_frm->hor_sh_uv) *
			  wdma_frm->bbp_uv >> 3);

		msg = "Flip and Rotate 180 degree";
	} else if (wdma_frm->rotate == MML_ROT_270 && !wdma_frm->flip) {
		/* Target Y offset */
		ofst->y = (out_w - out_xs - 1) *
			  wdma_frm->y_stride +
			  (out_ys * wdma_frm->bbp_y >> 3);

		/* Target U offset */
		ofst->c = ((out_w - out_xs - 1) >>
			  wdma_frm->ver_sh_uv) * wdma_frm->uv_stride +
			  ((out_ys >> wdma_frm->hor_sh_uv) *
			  wdma_frm->bbp_uv >> 3);

		/* Target V offset */
		ofst->v = ((out_w - out_xs - 1) >>
			  wdma_frm->ver_sh_uv) * wdma_frm->uv_stride +
			  ((out_ys >> wdma_frm->hor_sh_uv) *
			  wdma_frm->bbp_uv >> 3);

		msg = "Rotate 270 degree only";
	} else if (wdma_frm->rotate == MML_ROT_270 && wdma_frm->flip) {
		/* Target Y offset */
		ofst->y = (out_w - out_xs - 1) *
			  wdma_frm->y_stride +
			  ((out_h - out_ys) *
			  wdma_frm->bbp_y >> 3) - 1;

		/* Target U offset */
		ofst->c = ((out_w - out_xs - 1) >>
			  wdma_frm->ver_sh_uv) * wdma_frm->uv_stride +
			  (((out_h - out_ys) >>
			  wdma_frm->hor_sh_uv) * wdma_frm->bbp_uv >> 3) - 1;

		/* Target V offset */
		ofst->v = ((out_w - out_xs - 1) >>
			  wdma_frm->ver_sh_uv) * wdma_frm->uv_stride +
			  (((out_h - out_ys) >>
			  wdma_frm->hor_sh_uv) * wdma_frm->bbp_uv >> 3) - 1;

		msg = "Flip and Rotate 270 degree";
	}

	mml_msg("%s %s: offset Y:%#010llx U:%#010llx V:%#010llx h:%hu/%hu v:%hu/%hu (%u%s)",
		__func__, msg, ofst->y, ofst->c, ofst->v,
		tout->tiles[idx].h_tile_no, tout->h_tile_cnt,
		tout->tiles[idx].v_tile_no, tout->v_tile_cnt, sram_block,
		tile_eol ? " eol" : "");
}

static void wdma_check_buf(const struct mml_frame_dest *dest,
			   struct wdma_setting *setting,
			   const struct wdma_frame_data *wdma_frm,
			   struct check_buf_param *buf)
{
	/* Checking Y buffer usage
	 * y_buf_width is just larger than main_blk_width
	 */
	buf->y_buf_width = ceil_m(setting->main_blk_width,
				  setting->main_buf_line_num) *
			   setting->main_buf_line_num;
	buf->y_buf_usage = buf->y_buf_width * setting->main_buf_line_num;
	if (buf->y_buf_usage > buf->y_buf_size) {
		setting->main_buf_line_num = setting->main_buf_line_num - 4;
		buf->y_buf_check = 0;
		buf->uv_buf_check = 0;
		return;
	}

	buf->y_buf_check = 1;

	/* Checking UV buffer usage */
	if (!MML_FMT_H_SUBSAMPLE(dest->data.format)) {
		buf->uv_blk_width = setting->main_blk_width;
		buf->uv_blk_line = setting->main_buf_line_num;
	} else {
		if (!MML_FMT_V_SUBSAMPLE(dest->data.format)) {
			/* YUV422 */
			if (wdma_frm->rotate == MML_ROT_0 ||
			    wdma_frm->rotate == MML_ROT_180) {
				buf->uv_blk_width =
					setting->main_blk_width >> 1;
				buf->uv_blk_line = setting->main_buf_line_num;
			} else {
				buf->uv_blk_width = setting->main_blk_width;
				buf->uv_blk_line =
					setting->main_buf_line_num >> 1;
			}
		} else {
			/* YUV420 */
			buf->uv_blk_width = setting->main_blk_width >> 1;
			buf->uv_blk_line = setting->main_buf_line_num >> 1;
		}
	}

	buf->uv_buf_width = ceil_m(buf->uv_blk_width, buf->uv_blk_line) *
			    buf->uv_blk_line;
	buf->uv_buf_usage = buf->uv_buf_width * buf->uv_blk_line;
	if (buf->uv_buf_usage > buf->uv_buf_size) {
		setting->main_buf_line_num = setting->main_buf_line_num - 4;
		buf->y_buf_check = 0;
		buf->uv_buf_check = 0;
	} else {
		buf->uv_buf_check = 1;
	}

	if (wdma_frm->rotate == MML_ROT_90 || wdma_frm->rotate == MML_ROT_270) {
		if (dest->data.format == MML_FMT_NV15 ||
		    dest->data.format == MML_FMT_NV51) {
			if (setting->main_buf_line_num > 32)
				setting->main_buf_line_num = 64;
			else
				setting->main_buf_line_num = 32;
		}
	}
}

static void wdma_calc_setting(struct mml_comp_wdma *wdma,
			      const struct mml_frame_dest *dest,
			      const struct wdma_frame_data *wdma_frm,
			      struct wdma_setting *setting)
{
	u32 hw_fmt = MML_FMT_HW_FORMAT(dest->data.format);
	u32 tile_width = wdma->data->tile_width;
	u32 coeff1, coeff2, temp;
	struct check_buf_param buf = {0};

	if (hw_fmt == 9 || hw_fmt == 13) {
		buf.y_buf_size = tile_width * 48;
		buf.uv_buf_size = tile_width / 2 * 48;
	} else if (hw_fmt == 8 || hw_fmt == 12) {
		buf.y_buf_size = tile_width * 64;
		buf.uv_buf_size = tile_width / 2 * 32;
	} else {
		buf.y_buf_size = tile_width * 32;
		buf.uv_buf_size = tile_width * 32;
	}

	/* Default value */
	setting->main_buf_line_num = 0;
	/* Allocate FIFO buffer */
	setting->main_blk_width = setting->tar_xsize;

	coeff1 = floor_m(wdma_frm->fifo_max_sz, setting->tar_xsize * 2) * 2;
	coeff2 = ceil_m(setting->tar_xsize, coeff1);
	temp = ceil_m(setting->tar_xsize, coeff2 * 4) * 4;

	if (temp > setting->tar_xsize)
		setting->main_buf_line_num = ceil_m(setting->tar_xsize, 4) * 4;
	else
		setting->main_buf_line_num = temp;
	if (setting->main_buf_line_num > wdma_frm->max_line_cnt)
		setting->main_buf_line_num = wdma_frm->max_line_cnt;

	/* check for internal buffer size */
	while (!buf.y_buf_check || !buf.uv_buf_check)
		wdma_check_buf(dest, setting, wdma_frm, &buf);
}

static void wdma_calc_stash_addr_boundary(struct mml_comp *comp, struct cmdq_pkt *pkt,
	enum mml_color format, enum mml_orientation rotate, u32 height, u32 ystride, u32 uvstride)
{
/*
	struct mml_comp_wdma *wdma = comp_to_wdma(comp);
*/
	u32 stash_offset_addr = 0, stash_offset_addr_cv = 0;

	if (rotate == MML_ROT_0 || rotate == MML_ROT_90) {
		if (MML_FMT_IS_ARGB(format)) {
			/* RGB, 1 plane */
			stash_offset_addr = ystride * height - 1;
		} else if (MML_FMT_10BIT(format)) {
			/* YUV 10bit */
			stash_offset_addr = ystride * (height + (4 - (height & 0x1))) - 1;
			if (uvstride)
				stash_offset_addr_cv =
					uvstride * (height + (4 - (height & 0x1))) - 1;
		} else {
			/* YUV 8bit */
			stash_offset_addr = ystride * (height+ 1) - 1;
			if (uvstride)
				stash_offset_addr_cv = uvstride * (height + 1) / 2 - 1;
		}
	}
/*
	cmdq_pkt_write(pkt, NULL, comp->base_pa + wdma->reg[VIDO_STASH_OFST_ADDR],
		stash_offset_addr, U32_MAX);
	cmdq_pkt_write(pkt, NULL, comp->base_pa + wdma->reg[VIDO_STASH_OFST_ADDR_C],
		stash_offset_addr_cv, U32_MAX);
	cmdq_pkt_write(pkt, NULL, comp->base_pa + wdma->reg[VIDO_STASH_OFST_ADDR_V],
		stash_offset_addr_cv, U32_MAX);
*/
	mml_msg("%s stash ofst addr %#010x %#010x format %#010x rot %u stride %u %u",
		__func__, stash_offset_addr, stash_offset_addr_cv, format, rotate,
		ystride, uvstride);
}

static s32 wdma_config_tile(struct mml_comp *comp, struct mml_task *task,
			    struct mml_comp_config *ccfg, u32 idx)
{
	struct mml_comp_wdma *wdma = comp_to_wdma(comp);
	struct mml_frame_config *cfg = task->config;
	struct cmdq_pkt *pkt = task->pkts[ccfg->pipe];
	struct wdma_frame_data *wdma_frm = wdma_frm_data(ccfg);
	u32 plane;

	/* frame data should not change between each tile */
	const struct mml_frame_dest *dest = &cfg->info.dest[wdma_frm->out_idx];
	const phys_addr_t base_pa = comp->base_pa;
	const enum mml_color dest_fmt = dest->data.format;

	struct mml_tile_engine *tile = config_get_tile(cfg, ccfg, idx);
	const struct mml_frame_tile *tout = cfg->frame_tile[ccfg->pipe];
/*
	u16 tile_cnt = tout->tile_cnt;
*/
	/* Following data retrieve from tile result */
	const u32 in_xs = tile->in.xs;
	const u32 in_xe = tile->in.xe;
	const u32 in_ys = tile->in.ys;
	const u32 in_ye = tile->in.ye;
	const u32 out_xs = tile->out.xs;
	const u32 out_xe = tile->out.xe;
	const u32 out_ys = tile->out.ys;
	const u32 out_ye = tile->out.ye;
	const u32 wdma_crop_ofst_x = tile->luma.x;
	const u32 wdma_crop_ofst_y = tile->luma.y;

	u32 wdma_in_xsize;
	u32 wdma_in_ysize;
	u32 wdma_tar_xsize;
	u32 wdma_tar_ysize;
	struct wdma_ofst_addr ofst = {0};
	struct wdma_setting setting = {0};
	u32 buf_line_num;

	/* Fill the tile settings */
	wdma_tile_calc(task, wdma, dest, tout, tile, idx, cfg->info.mode,
		wdma_frm, &ofst);

	/* Write Y pixel offset */
	wdma_write_ofst(pkt,
			base_pa + wdma->reg[WDMA_DST_ADDR_OFFSET0],
			base_pa + wdma->reg[WDMA_DST_ADDR_OFFSET0_MSB], ofst.y);
	/* Write U pixel offset */
	wdma_write_ofst(pkt,
			base_pa + wdma->reg[WDMA_DST_ADDR_OFFSET1],
			base_pa + wdma->reg[WDMA_DST_ADDR_OFFSET1_MSB], ofst.c);
	/* Write V pixel offset */
	wdma_write_ofst(pkt,
			base_pa + wdma->reg[WDMA_DST_ADDR_OFFSET2],
			base_pa + wdma->reg[WDMA_DST_ADDR_OFFSET2_MSB], ofst.v);

	/* Write source size and target size */
	wdma_in_xsize = in_xe - in_xs + 1;
	wdma_in_ysize = in_ye - in_ys + 1;
	wdma_tar_xsize = out_xe - out_xs + 1;
	wdma_tar_ysize = out_ye - out_ys + 1;

	cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[WDMA_SRC_SIZE],
		       (wdma_in_ysize << 16) + (wdma_in_xsize <<  0),
		       U32_MAX);

	cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[WDMA_CLIP_SIZE],
		       (wdma_tar_ysize << 16) + (wdma_tar_xsize <<  0),
		       U32_MAX);

	cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[WDMA_CLIP_COORD],
		       (wdma_crop_ofst_y << 16) + (wdma_crop_ofst_x <<  0),
		       U32_MAX);

	/* config address boundary for stash prefetch */
	if (wdma->data->stash && mml_stash_en(cfg->info.mode)) {
		if (!MML_FMT_COMPRESS(dest_fmt))
			wdma_calc_stash_addr_boundary(comp, pkt, dest_fmt, dest->rotate,
				wdma_tar_ysize, dest->data.y_stride, dest->data.uv_stride);
		else
			mml_msg("[warn]stash addr boundary not support for format %#010x",
				dest_fmt);
	}

	if (wdma_frm->pending_x || wdma_frm->pending_y) {
		/* Not use auto mode */
		u32 pending_zero = ((wdma_frm->pending_x & wdma_tar_xsize) << 2) +
				   ((wdma_frm->pending_y & wdma_tar_ysize) << 9);

		if (wdma_frm->pending_x && !is_change_wx(wdma_frm->rotate, wdma_frm->flip))
			pending_zero |= BIT(0);
		if (wdma_frm->pending_y && !is_change_hy(wdma_frm->rotate, wdma_frm->flip))
			pending_zero |= BIT(1);
		/*
		cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[VIDO_PENDING_ZERO],
			pending_zero, U32_MAX);
		*/
	}

	/* set max internal buffer for tile usage,
	 * and check for internal buffer size
	 */
	setting.tar_xsize = wdma_tar_xsize;
	wdma_calc_setting(wdma, dest, wdma_frm, &setting);

	/* line number for each tile calculated by format */
	buf_line_num = setting.main_buf_line_num;
	/*
	cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[VIDO_MAIN_BUF_SIZE],
		       (setting.main_blk_width << 16) |
		       (buf_line_num << 8) |
		       (wdma_frm->filt_v << 4), U32_MAX);
	*/

	/* Set wdma interrupt bit for debug,
	 * this bit will clear to 0 after wdma done.
	 *
	 * cmdq_pkt_write(pkt, NULL, base_pa + wdma->reg[VIDO_INT], 0x1, U32_MAX);
	 */

	/* qos accumulate tile pixel */
	if (wdma_frm->tile_last_x < tile->out.xe) {
		wdma_frm->max_size.width += wdma_tar_xsize;
		wdma_frm->tile_last_x = tile->out.xe;
	}
	if (wdma_frm->tile_last_y < tile->out.ye) {
		wdma_frm->max_size.height += wdma_tar_ysize;
		wdma_frm->tile_last_y = tile->out.ye;
	}

	/* no bandwidth for racing mode since wdma write to sram */
	/* calculate qos for later use */
	plane = MML_FMT_PLANE(dest->data.format);
	wdma_frm->datasize += mml_color_get_min_y_size(dest->data.format,
		wdma_tar_xsize, wdma_tar_ysize);
	if (plane > 1)
		wdma_frm->datasize += mml_color_get_min_uv_size(dest->data.format,
			wdma_tar_xsize, wdma_tar_ysize);
	if (plane > 2)
		wdma_frm->datasize += mml_color_get_min_uv_size(dest->data.format,
			wdma_tar_xsize, wdma_tar_ysize);

	mml_msg("%s min block width:%u min buf line num:%u dvfs size %u %u",
		__func__, setting.main_blk_width, setting.main_buf_line_num,
		wdma_frm->max_size.width, wdma_frm->max_size.height);

	return 0;
}

static void wdma_backup_crc(struct mml_comp *comp, struct mml_task *task,
	struct mml_comp_config *ccfg, u32 tile_idx)
{
#if IS_ENABLED(CONFIG_MTK_MML_DEBUG)
	struct mml_comp_wdma *wdma = comp_to_wdma(comp);
	int ret;

	if (likely(!mml_wdma_crc))
		return;

	ret = cmdq_pkt_backup(task->pkts[ccfg->pipe], comp->base_pa + wdma->reg[WDMA_CRC_RESULT],
		&task->backup_crc_wdma_tile[ccfg->pipe][tile_idx]);

	if (ret) {
		mml_err("%s fail to backup CRC", __func__);
		mml_wdma_crc = 0;
	}
#endif
}

static s32 wdma_wait(struct mml_comp *comp, struct mml_task *task,
		     struct mml_comp_config *ccfg, u32 idx)
{
	struct mml_comp_wdma *wdma = comp_to_wdma(comp);
	struct cmdq_pkt *pkt = task->pkts[ccfg->pipe];

	/* wait wdma frame done */
	cmdq_pkt_wfe(pkt, wdma->event_eof);

	if (mml_wdma_crc)
		wdma_backup_crc(comp, task, ccfg, idx);

	return 0;
}

static void wdma_backup_crc_update(struct mml_comp *comp, struct mml_task *task,
	struct mml_comp_config *ccfg)
{
#if IS_ENABLED(CONFIG_MTK_MML_DEBUG)
	u32 idx;

	if (!mml_wdma_crc)
		return;

	for (idx = 0; idx < MAX_TILE_CNT; idx++) {
		if (!task->backup_crc_wdma_tile[ccfg->pipe][idx].inst_offset)
			continue;
		cmdq_pkt_backup_update(task->pkts[ccfg->pipe], &task->backup_crc_wdma_tile[ccfg->pipe][idx]);
	}
#endif
}

static s32 wdma_post(struct mml_comp *comp, struct mml_task *task,
		     struct mml_comp_config *ccfg)
{
	struct mml_comp_wdma *wdma = comp_to_wdma(comp);
	struct wdma_frame_data *wdma_frm = wdma_frm_data(ccfg);
	struct mml_pipe_cache *cache = &task->config->cache[ccfg->pipe];
	struct mml_dev *mml = task->config->mml;

	/* accmulate data size and use max pixel */
	cache->total_datasize += wdma_frm->datasize;
	dvfs_cache_sz(mml, cache, wdma_frm->max_size.width / wdma->data->px_per_tick,
		wdma_frm->max_size.height, 0, 0);
	dvfs_cache_log(cache, comp, "wdma");

	mml_msg("%s pipe %hhu eol %u", __func__, ccfg->pipe, wdma_frm->wdone_cnt);
	return 0;
}

static s32 update_frame_addr(struct mml_comp *comp, struct mml_task *task,
			     struct mml_comp_config *ccfg)
{
	struct mml_frame_config *cfg = task->config;
	struct wdma_frame_data *wdma_frm = wdma_frm_data(ccfg);
	struct mml_frame_dest *dest = &cfg->info.dest[wdma_frm->out_idx];
	struct mml_task_reuse *reuse = &task->reuse[ccfg->pipe];

	const u32 dest_fmt = dest->data.format;
	const u32 out_swap = MML_FMT_SWAP(dest_fmt);
	u64 addr_c, addr_v, addr;

	if (out_swap == 1 && MML_FMT_PLANE(dest_fmt) == 3)
		swap(wdma_frm->iova[1], wdma_frm->iova[2]);

	addr = wdma_frm->iova[0] + wdma_frm->plane_offset[0];
	addr_c = wdma_frm->iova[1] + wdma_frm->plane_offset[1];
	addr_v = wdma_frm->iova[2] + wdma_frm->plane_offset[2];

	/* update frame base address to list */
	wdma_update_addr(comp->id, reuse,
			 wdma_frm->labels[WDMA_LABEL_ADDR0],
			 wdma_frm->labels[WDMA_LABEL_ADDR0_HIGH],
			 addr);
	wdma_update_addr(comp->id, reuse,
			 wdma_frm->labels[WDMA_LABEL_ADDR1],
			 wdma_frm->labels[WDMA_LABEL_ADDR1_HIGH],
			 addr_c);
	wdma_update_addr(comp->id, reuse,
			 wdma_frm->labels[WDMA_LABEL_ADDR2],
			 wdma_frm->labels[WDMA_LABEL_ADDR2_HIGH],
			 addr_v);

	wdma_backup_crc_update(comp, task, ccfg);

	return 0;
}

static s32 wdma_reconfig_frame(struct mml_comp *comp, struct mml_task *task,
			       struct mml_comp_config *ccfg)
{
	/* for reconfig case, no need update addr */
	return update_frame_addr(comp, task, ccfg);
}

static const struct mml_comp_config_ops wdma_cfg_ops = {
	.prepare = wdma_prepare,
	.buf_map = wdma_buf_map,
	.buf_prepare = wdma_buf_prepare,
	.get_label_count = wdma_get_label_count,
	.frame = wdma_config_frame,
	.tile = wdma_config_tile,
	.wait = wdma_wait,
	.post = wdma_post,
	.reframe = wdma_reconfig_frame,
};

static void wdma_init_frame_done_event(struct mml_comp *comp, u32 event)
{
	struct mml_comp_wdma *wdma = comp_to_wdma(comp);

	if (!wdma->event_eof)
		wdma->event_eof = event;
}

static u32 wdma_datasize_get(struct mml_task *task, struct mml_comp_config *ccfg)
{
	return wdma_frm_data(ccfg)->datasize;
}

static u32 wdma_qos_stash_bw_get(struct mml_comp *comp, struct mml_task *task,
	struct mml_comp_config *ccfg, u32 *srt_bw_out, u32 *hrt_bw_out)
{
	struct mml_comp_wdma *wdma = comp_to_wdma(comp);
	struct mml_frame_config *cfg = task->config;
	struct wdma_frame_data *wdma_frm = wdma_frm_data(ccfg);
	const struct mml_frame_dest *dest = &cfg->info.dest[wdma_frm->out_idx];
	const u32 rotate = dest->rotate;
	const u32 format = dest->data.format;
	u32 burst, srt_bw = *srt_bw_out, hrt_bw = *hrt_bw_out;
	u32 qos_min_stash_bw = MML_QOS_MIN_STASH_BW;

	if (wdma_frm->stash_srt_bw)
		goto done;

	if (rotate == MML_ROT_0 || rotate == MML_ROT_180) {
		/* same as rdma */
		wdma_frm->stash_srt_bw = srt_bw / 256;
		wdma_frm->stash_hrt_bw = hrt_bw / 256;
		goto done;
	}

	switch (format) {
	case MML_FMT_RGB888:
	case MML_FMT_BGR888:
		burst = 6;
		break;
	/* RGB 8bit/10bit */
	case MML_FMT_RGBA8888:
	case MML_FMT_BGRA8888:
	case MML_FMT_ARGB8888:
	case MML_FMT_ABGR8888:
	case MML_FMT_RGBA1010102:
	case MML_FMT_BGRA1010102:
	case MML_FMT_ARGB2101010:
	case MML_FMT_ABGR2101010:
	case MML_FMT_YUVA8888:
	case MML_FMT_AYUV8888:
	/* YUV422 1 plane */
	case MML_FMT_UYVY:
	case MML_FMT_VYUY:
	case MML_FMT_YUYV:
	case MML_FMT_YVYU:
		burst = 8;
		break;
	default:
		burst = 8;
		mml_log("%s unknown format burst for wdma %#010x", __func__, format);
		break;
	}

	wdma_frm->stash_srt_bw = srt_bw / burst;
	wdma_frm->stash_hrt_bw = hrt_bw / burst;

	if (wdma->data->ostdl_afbc_stash_min &&
		MML_FMT_AFBC(task->config->info.src.format))
		qos_min_stash_bw = wdma->data->ostdl_afbc_stash_min;
	else if (wdma->data->ostdl_stash_min)
		qos_min_stash_bw = wdma->data->ostdl_stash_min;

	wdma_frm->stash_srt_bw = max_t(u32, qos_min_stash_bw, wdma_frm->stash_srt_bw);
	if (wdma_frm->stash_hrt_bw)
		wdma_frm->stash_hrt_bw = max_t(u32, qos_min_stash_bw, wdma_frm->stash_hrt_bw);

done:
	*srt_bw_out = wdma_frm->stash_srt_bw;
	*hrt_bw_out = wdma_frm->stash_hrt_bw;

	return 0;
}

static u32 wdma_format_get(struct mml_task *task, struct mml_comp_config *ccfg)
{
	return task->config->info.dest[ccfg->node->out_idx].data.format;
}

static void wdma_store_crc(struct mml_comp *comp, struct mml_task *task,
			   struct mml_comp_config *ccfg, u32 tile_idx)
{
#if IS_ENABLED(CONFIG_MTK_MML_DEBUG)
	if (!mml_wdma_crc)
		return;

	if (!task->backup_crc_wdma_tile[ccfg->pipe][tile_idx].inst_offset) {
		mml_err("%s tile[%u].inst_offset is NULL", __func__, tile_idx);
		return;
	}

	task->dest_crc[ccfg->pipe] ^=
		cmdq_pkt_backup_get(task->pkts[ccfg->pipe],
		&task->backup_crc_wdma_tile[ccfg->pipe][tile_idx]);
#endif
}

static void wdma_clean_store_crc(struct mml_task *task, struct mml_comp_config *ccfg)
{
	task->dest_crc[ccfg->pipe] = 0;
}

static void wdma_task_done(struct mml_comp *comp, struct mml_task *task,
			   struct mml_comp_config *ccfg)
{
	struct mml_frame_config *cfg = task->config;
	const uint8_t dest_cnt = cfg->info.dest_cnt;
	struct mml_comp_wdma *wdma = comp_to_wdma(comp);
	u32 tile_cnt = cfg->frame_tile[ccfg->pipe]->tile_cnt;
	u32 idx;

	if (dest_cnt == MML_MAX_OUTPUTS &&
	    ccfg->node->out_idx == MML_MAX_OUTPUTS - 1) {
		mml_msg("%s out_idx[%d] id[%d]", __func__,
			ccfg->node->out_idx, comp->id);
		mml_pq_wdma_callback(task);
	}

	if (mml_wdma_crc) {
		wdma_clean_store_crc(task, ccfg);

		for (idx = 0; idx < tile_cnt; idx++)
			wdma_store_crc(comp, task, ccfg, idx);

		mml_msg("%s wdma%d component %2u job %u pipe %u frame crc %#010x",
			__func__, wdma->idx, comp->id, task->job.jobid, ccfg->pipe,
			task->dest_crc[ccfg->pipe]);
	}
}

static s32 mml_wdma_comp_clk_enable(struct mml_comp *comp)
{
	int ret;
	struct mml_comp_wdma *wdma = comp_to_wdma(comp);

	/* original clk enable */
	ret = wdma->clk_enable(comp);
	if (ret < 0)
		return ret;

	mml_mmp(clk_enable, MMPROFILE_FLAG_PULSE, comp->id, 0);

	return 0;
}

static s32 mml_wdma_comp_clk_disable(struct mml_comp *comp,
				     bool dpc)
{
	int ret;
	struct mml_comp_wdma *wdma = comp_to_wdma(comp);

	/* original clk enable */
	ret = wdma->clk_disable(comp, dpc);
	if (ret < 0)
		return ret;
	mml_mmp(clk_disable, MMPROFILE_FLAG_PULSE, comp->id, 0);

	return 0;
}

static const struct mml_comp_hw_ops wdma_hw_ops = {
	.init_frame_done_event = &wdma_init_frame_done_event,
	.clk_enable = &mml_wdma_comp_clk_enable,
	.clk_disable = &mml_wdma_comp_clk_disable,
	.qos_datasize_get = &wdma_datasize_get,
	.qos_stash_bw_get = &wdma_qos_stash_bw_get,
	.qos_format_get = &wdma_format_get,
	.qos_set = &mml_comp_qos_set,
	.qos_clear = &mml_comp_qos_clear,
	.task_done = wdma_task_done,
};

static void wdma_debug_dump(struct mml_comp *comp)
{
	struct mml_comp_wdma *wdma = comp_to_wdma(comp);
	void __iomem *base = comp->base;
	u32 value[41];
	u32 shadow_ctrl;
/*
	u32 debug[33];
	u32 dbg_id = 0, state, smi_req;
	u32 i;
*/
	mml_err("wdma component %u dump:", comp->id);
	value[0] = readl(base + wdma->reg[WDMA_CFG]);
	value[1] = readl(base + wdma->reg[WDMA_SRC_SIZE]);
	value[2] = readl(base + wdma->reg[WDMA_CLIP_SIZE]);
	value[3] = readl(base + wdma->reg[WDMA_CLIP_COORD]);
	value[4] = readl(base + wdma->reg[WDMA_DST_ADDR0_MSB]);
	value[5] = readl(base + wdma->reg[WDMA_DST_ADDR0]);
	value[6] = readl(base + wdma->reg[WDMA_DST_ADDR1_MSB]);
	value[7] = readl(base + wdma->reg[WDMA_DST_ADDR1]);
	value[8] = readl(base + wdma->reg[WDMA_DST_ADDR2_MSB]);
	value[9] = readl(base + wdma->reg[WDMA_DST_ADDR2]);

	mml_err("shadow WDMA_CFG %#010x WDMA_SRC_SIZE %#010x",
		value[0], value[1]);
	mml_err("shadow WDMA_CLIP_SIZE %#010x WDMA_CLIP_COORD %#010x",
		value[2], value[3]);
	mml_err("shadow WDMA_DST ADDR0_MSB %#010x ADDR0 %#010x",
		value[4], value[5]);
	mml_err("shadow WDMA_DST ADDR1_MSB %#010x ADDR1 %#010x",
		value[6], value[7]);
	mml_err("shadow WDMA_DST ADDR2_MSB %#010x ADDR2 %#010x",
		value[8], value[9]);

	/* Enable shadow read working */
	shadow_ctrl = readl(base + wdma->reg[WDMA_SHADOW_CTRL]);
	shadow_ctrl |= 0x4;
	writel(shadow_ctrl, base + wdma->reg[WDMA_SHADOW_CTRL]);

	value[0] = readl(base + wdma->reg[WDMA_RST]);
	value[1] = readl(base + wdma->reg[WDMA_CFG]);
	value[2] = readl(base + wdma->reg[WDMA_SRC_SIZE]);
	value[3] = readl(base + wdma->reg[WDMA_CLIP_SIZE]);
	value[4] = readl(base + wdma->reg[WDMA_CLIP_COORD]);
	value[5] = readl(base + wdma->reg[WDMA_DST_W_IN_BYTE]);
	value[6] = readl(base + wdma->reg[WDMA_DST_UV_PITCH]);
	value[7] = readl(base + wdma->reg[WDMA_BKGD]);
	value[8] = readl(base + wdma->reg[WDMA_BKGD_MSB]);
	value[9] = readl(base + wdma->reg[WDMA_BUF_CON1]);
	value[10] = readl(base + wdma->reg[WDMA_DST_ADDR_OFFSET0_MSB]);
	value[11] = readl(base + wdma->reg[WDMA_DST_ADDR_OFFSET0]);
	value[12] = readl(base + wdma->reg[WDMA_DST_ADDR_OFFSET1_MSB]);
	value[13] = readl(base + wdma->reg[WDMA_DST_ADDR_OFFSET1]);
	value[14] = readl(base + wdma->reg[WDMA_DST_ADDR_OFFSET2_MSB]);
	value[15] = readl(base + wdma->reg[WDMA_DST_ADDR_OFFSET2]);
	value[16] = readl(base + wdma->reg[WDMA_ALPHA]);
	value[17] = readl(base + wdma->reg[WDMA_INTEN]);
	value[18] = readl(base + wdma->reg[WDMA_INTSTA]);
	value[19] = readl(base + wdma->reg[WDMA_BUF_CON1]);
	value[20] = readl(base + wdma->reg[WDMA_UP_INTEN]);
	value[21] = readl(base + wdma->reg[WDMA_UP_INTSTA]);
	value[22] = readl(base + wdma->reg[WDMA_SCP_INTEN]);
	value[23] = readl(base + wdma->reg[WDMA_SCP_INTSTA]);
	value[24] = readl(base + wdma->reg[WDMA_DUMMY_SEC]);
	value[25] = readl(base + wdma->reg[WDMA_DUMMY]);
	value[26] = readl(base + wdma->reg[WDMA_SHADOW_CTRL]);
	value[27] = readl(base + wdma->reg[WDMA_DST_ADDR0_MSB]);
	value[28] = readl(base + wdma->reg[WDMA_DST_ADDR0]);
	value[29] = readl(base + wdma->reg[WDMA_DST_ADDR1_MSB]);
	value[30] = readl(base + wdma->reg[WDMA_DST_ADDR1]);
	value[31] = readl(base + wdma->reg[WDMA_DST_ADDR2_MSB]);
	value[32] = readl(base + wdma->reg[WDMA_DST_ADDR2]);
	value[33] = readl(base + wdma->reg[WDMA_CRC_CTRL]);
	value[34] = readl(base + wdma->reg[WDMA_CRC_RESULT]);
	value[35] = readl(base + wdma->reg[WDMA_DDREN_CTRL]);
	value[36] = readl(base + wdma->reg[WDMA_DDREN_DEBUG]);
	value[37] = readl(base + wdma->reg[WDMA_INLINEROT_CTRL]);
	value[38] = readl(base + wdma->reg[WDMA_FLOW_CTRL_DBG]);
	value[39] = readl(base + wdma->reg[WDMA_INPUT_CNT_DBG]);
	value[40] = readl(base + wdma->reg[WDMA_FIFO_PSEUDO_SIZE]);

	mml_err("WDMA_RST %#010x WDMA_CFG %#010x WDMA_SRC_SIZE %#010x",
		value[0], value[1], value[2]);
	mml_err("WDMA_CLIP_SIZE %#010x WDMA_CLIP_COORD %#010x WDMA_DST_W_IN_BYTE %#010x",
		value[3], value[4], value[5]);
	mml_err("WDMA_DST_UV_PITCH %#010x WDMA_BKGD %#010x WDMA_BKGD_MSB %#010x",
		value[6], value[7], value[8]);
	mml_err("WDMA_BUF_CON1 %#010x WDMA_FLOW_CTRL_DBG %#010x WDMA_INPUT_CNT_DBG %#010x",
		value[9], value[38], value[39]);
	mml_err("WDMA_DDREN_CTRL %#010x WDMA_DDREN_DEBUG %#010x WDMA_INLINEROT_CTRL %#010x",
		value[35], value[36], value[37]);
	if (value[33] || value[34])
		mml_err("WDMA_CRC_CTRL %#010x WDMA_CRC_RESULT %#010x", value[33], value[34]);
	mml_err("WDMA_DST_ADDR_OFFSET0 MSB %#010x ADDR %#010x",
		value[10], value[11]);
	mml_err("WDMA_DST_ADDR_OFFSET1 MSB %#010x ADDR %#010x",
		value[12], value[13]);
	mml_err("WDMA_DST_ADDR_OFFSET2 MSB %#010x ADDR %#010x",
		value[14], value[15]);
	mml_err("WDMA_ALPHA %#010x WDMA_INTEN %#010x WDMA_INTSTA %#010x",
		value[16], value[17], value[18]);
	mml_err("WDMA_BUF_CON1 %#010x WDMA_UP_INTEN %#010x WDMA_UP_INTSTA %#010x",
		value[19], value[20], value[21]);
	mml_err("WDMA_SCP_INTEN %#010x WDMA_SCP_INTSTA %#010x",
		value[22], value[23]);
	mml_err("WDMA_DUMMY_SEC %#010x WDMA_DUMMY %#010x WDMA_SHADOW_CTRL %#010x",
		value[24], value[25], value[26]);
	mml_err("WDMA_DST_ADDR0 MSB %#010x ADDR %#010x",
		value[27], value[28]);
	mml_err("WDMA_DST_ADDR1 MSB %#010x ADDR %#010x",
		value[29], value[30]);
	mml_err("WDMA_DST_ADDR2 MSB %#010x ADDR %#010x",
		value[31], value[32]);
	mml_err("WDMA_FIFO_PSEUDO_SIZE %#010x",
		value[40]);
}

static const struct mml_comp_debug_ops wdma_debug_ops = {
	.dump = &wdma_debug_dump,
};

static int mml_bind(struct device *dev, struct device *master, void *data)
{
	struct mml_comp_wdma *wdma = dev_get_drvdata(dev);
	struct drm_device *drm_dev = data;
	s32 ret;

	if (!drm_dev) {
		ret = mml_register_comp(master, &wdma->comp);
		if (ret)
			dev_err(dev, "Failed to register mml component %s: %d\n",
				dev->of_node->full_name, ret);
	} else {
		ret = mml_ddp_comp_register(drm_dev, &wdma->ddp_comp);
		if (ret)
			dev_err(dev, "Failed to register ddp component %s: %d\n",
				dev->of_node->full_name, ret);
		else
			wdma->ddp_bound = true;
	}
	return ret;
}

static void mml_unbind(struct device *dev, struct device *master, void *data)
{
	struct mml_comp_wdma *wdma = dev_get_drvdata(dev);
	struct drm_device *drm_dev = data;

	if (!drm_dev) {
		mml_unregister_comp(master, &wdma->comp);
	} else {
		mml_ddp_comp_unregister(drm_dev, &wdma->ddp_comp);
		wdma->ddp_bound = false;
	}
}

static const struct component_ops mml_comp_ops = {
	.bind	= mml_bind,
	.unbind = mml_unbind,
};

static struct mml_comp_wdma *dbg_probed_components[4];
static int dbg_probed_count;

static void wdma_callback_work(struct work_struct *work_item)
{
#if !IS_ENABLED(CONFIG_MTK_MML_LEGACY)
	struct mml_comp_wdma *wdma = NULL;

	wdma = container_of(work_item, struct mml_comp_wdma, wdma_ai_callback_task);
	mml_pq_ir_wdma_callback(wdma->pq_task, wdma->frame_data,
		wdma->jobid, wdma->dual);
#endif
}

static irqreturn_t mml_wdma_irq_handler(int irq, void *dev_id)
{
	irqreturn_t ret = IRQ_NONE;

	return ret;
}

static int probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mml_comp_wdma *priv;
	s32 ret;
	int irq = -1;
	struct mml_dev *mml = auto_get_mml_dev();

	priv = devm_kzalloc(dev, sizeof(*priv), GFP_KERNEL);
	if (!priv)
		return -ENOMEM;

	platform_set_drvdata(pdev, priv);
	priv->data = of_device_get_match_data(dev);
	priv->reg = priv->data->reg;

	if (mml_drv_auto_guest_support(mml)) {
		priv->clk_enable = mml_auto_clk_enable;
		priv->clk_disable = mml_auto_clk_disable;
	} else {
		priv->clk_enable = mml_comp_clk_enable;
		priv->clk_disable = mml_comp_clk_disable;
	}

	if (smmu_v3_enabled()) {
		/* shared smmu device, setup 34bit in dts */
		priv->mmu_dev = mml_smmu_get_shared_device(dev, "mtk,smmu-shared");
		priv->mmu_dev_sec = mml_smmu_get_shared_device(dev, "mtk,smmu-shared-sec");
	} else {
		priv->mmu_dev = dev;
		priv->mmu_dev_sec = dev;
		ret = dma_set_mask_and_coherent(dev, DMA_BIT_MASK(34));
		if (ret)
			mml_err("fail to config wdma dma mask %d", ret);
	}

	ret = mml_comp_init(pdev, &priv->comp);
	if (ret) {
		dev_err(dev, "Failed to init mml component: %d\n", ret);
		return ret;
	}

	/* init larb for smi and mtcmos */
	ret = mml_comp_init_larb(&priv->comp, dev);
	if (ret) {
		if (ret == -EPROBE_DEFER)
			return ret;
		dev_err(dev, "fail to init component %u larb ret %d\n",
			priv->comp.id, ret);
	}

	/* store smi larb con register for later use */
	priv->smi_larb_con = priv->comp.larb_base +
		SMI_LARB_NON_SEC_CON + priv->comp.larb_port * 4;

	of_property_read_u16(dev->of_node, "event-frame-done",
			     &priv->event_eof);
	of_property_read_u16(dev->of_node, "event-bufa",
			     &priv->event_bufa);
	of_property_read_u16(dev->of_node, "event-bufb",
			     &priv->event_bufb);
	of_property_read_u16(dev->of_node, "event-buf-next",
			     &priv->event_buf_next);

	/* get index of wdma by alias */
	priv->idx = of_alias_get_id(dev->of_node, "mml-wdma");

	/* parse inline rot node for racing mode */
	priv->irot_base[0] = mml_get_node_base_pa(pdev, "inlinerot", 0, &priv->irot_va[0]);
	priv->irot_base[1] = mml_get_node_base_pa(pdev, "inlinerot", 1, &priv->irot_va[1]);

	/* assign ops */
	priv->comp.tile_ops = &wdma_tile_ops;
	priv->comp.config_ops = &wdma_cfg_ops;
	priv->comp.hw_ops = &wdma_hw_ops;
	priv->comp.debug_ops = &wdma_debug_ops;

	if (priv->data->read_mode == MML_PQ_EOF_MODE) {
		priv->wdma_ai_callback_wq = create_workqueue("wdma_ai_callback");
		INIT_WORK(&priv->wdma_ai_callback_task, wdma_callback_work);

		irq = platform_get_irq(pdev, 0);
		if (irq < 0)
			dev_info(dev, "Failed to get wdma irq for AI Callback: %d\n", irq);
		else {
			priv->irq = irq;
			ret = devm_request_irq(dev, irq, mml_wdma_irq_handler,
				IRQF_TRIGGER_NONE | IRQF_SHARED, dev_name(dev), priv);
			if (ret)
				dev_info(dev, "register irq fail: %d irg:%d\n", ret, irq);
			else
				dev_info(dev, "register irq success: %d irg:%d\n", ret, irq);
		}
	}

	dbg_probed_components[dbg_probed_count++] = priv;

	ret = mml_comp_add(priv->comp.id, dev, &mml_comp_ops);

	mml_log("wdma%d (%u) smi larb con %pa event eof %hu sync %hu/%hu/%hu",
		priv->idx, priv->comp.id, &priv->smi_larb_con,
		priv->event_eof,
		priv->event_bufa,
		priv->event_bufb,
		priv->event_buf_next);


	return ret;
}

static void remove(struct platform_device *pdev)
{
	component_del(&pdev->dev, &mml_comp_ops);
	component_del(&pdev->dev, &mml_comp_ops);
}

const struct of_device_id mml_wdma_driver_dt_match[] = {
	{
		.compatible = "mediatek,mt6995-mml1_wdma",
		.data = &mt6995_mmlf_wdma_data,
	},
	{},
};
MODULE_DEVICE_TABLE(of, mml_wdma_driver_dt_match);

struct platform_driver mml_wdma_driver = {
	.probe = probe,
	.remove = remove,
	.driver = {
		.name = "mediatek-mml-wdma",
		.owner = THIS_MODULE,
		.of_match_table = mml_wdma_driver_dt_match,
	},
};

//module_platform_driver(mml_wdma_driver);

static s32 dbg_case;
static s32 dbg_set(const char *val, const struct kernel_param *kp)
{
	s32 result;

	result = kstrtos32(val, 0, &dbg_case);
	mml_log("%s: debug_case=%d", __func__, dbg_case);

	switch (dbg_case) {
	case 0:
		mml_log("use read to dump component status");
		break;
	default:
		mml_err("invalid debug_case: %d", dbg_case);
		break;
	}
	return result;
}

static s32 dbg_get(char *buf, const struct kernel_param *kp)
{
	s32 length = 0;
	u32 i;

	switch (dbg_case) {
	case 0:
		length += snprintf(buf + length, PAGE_SIZE - length,
			"[%d] probed count: %d\n", dbg_case, dbg_probed_count);
		for (i = 0; i < dbg_probed_count; i++) {
			struct mml_comp *comp = &dbg_probed_components[i]->comp;

			length += snprintf(buf + length, PAGE_SIZE - length,
				"  - [%d] mml comp_id: %d.%d @%pa name: %s bound: %d\n", i,
				comp->id, comp->sub_idx, &comp->base_pa,
				comp->name ? comp->name : "(null)", comp->bound);
			length += snprintf(buf + length, PAGE_SIZE - length,
				"  -         larb_port: %d @%pa pw: %d clk: %d\n",
				comp->larb_port, &comp->larb_base,
				comp->pw_cnt, comp->clk_cnt);
			length += snprintf(buf + length, PAGE_SIZE - length,
				"  -     ddp comp_id: %d bound: %d\n",
				dbg_probed_components[i]->ddp_comp.id,
				dbg_probed_components[i]->ddp_bound);
		}
		break;
	default:
		mml_err("not support read for debug_case: %d", dbg_case);
		break;
	}
	buf[length] = '\0';

	return length;
}

static const struct kernel_param_ops dbg_param_ops = {
	.set = dbg_set,
	.get = dbg_get,
};
module_param_cb(wdma_debug, &dbg_param_ops, NULL, 0644);
MODULE_PARM_DESC(wdma_debug, "mml wdma debug case");

MODULE_AUTHOR("Dennis-YC Hsieh <dennis-yc.hsieh@mediatek.com>");
MODULE_DESCRIPTION("MediaTek SoC display MML WDMA driver");
MODULE_LICENSE("GPL v2");
