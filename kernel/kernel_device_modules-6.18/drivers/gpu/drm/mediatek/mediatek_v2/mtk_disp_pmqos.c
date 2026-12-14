// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#define THIS_FILE_PHASE_OUT_MTKFB
#define __INCLUDE_MTK_LOG_H_FROM_C_FILE__
#include "mtk_log.h"
#undef __INCLUDE_MTK_LOG_H_FROM_C_FILE__

#include "mtk_layering_rule.h"
#include "mtk_drm_crtc.h"
#include "mtk_disp_pmqos.h"
#include "mtk_drm_mmp.h"
#include "mtk_drm_drv.h"
#include "mtk_dump.h"
#include <linux/mutex.h>

#include "mtk_disp_vidle.h"

#include <linux/clk.h>
#include <linux/pm_opp.h>
#include <linux/regulator/consumer.h>
#include <linux/vmalloc.h>

#include <dt-bindings/interconnect/mtk,mmqos.h>
#include <soc/mediatek/mmqos.h>
#include <soc/mediatek/mmdvfs_v3.h>
#include "mtk_disp_oddmr/mtk_disp_oddmr.h"

#ifdef CONFIG_MTK_FB_MMDVFS_SUPPORT
#include <linux/interconnect.h>
#include "mtk_disp_bdg.h"
extern u32 *disp_perfs;
#endif
#if IS_ENABLED(CONFIG_MTK_DRAMC)
#include <soc/mediatek/dramc.h>
#endif

#include <linux/module.h>
int debug_vidle_bw;
module_param(debug_vidle_bw, int, 0644);

int debug_channel_bw[BW_CHANNEL_NR];
module_param_array(debug_channel_bw, int, NULL, 0644);

int debug_channel_write_bw[BW_CHANNEL_NR];
module_param_array(debug_channel_write_bw, int, NULL, 0644);

int debug_mmqos;
module_param(debug_mmqos, int, 0644);

int debug_deteriorate;
module_param(debug_deteriorate, int, 0644);

int debug_channel_overlap = 1;
module_param(debug_channel_overlap, int, 0644);

/* add for larb_ssc_ch_mapping */
DEFINE_HASHTABLE(larb_ssc_table, 5);
int ssc_cnt;
u32 *ssc_ch;

#if IS_ENABLED(CONFIG_DRM_MEDIATEK_AUTO_YCT)
#define CRTC_NUM		7
#else
#define CRTC_NUM		4
#endif
static struct drm_crtc *dev_crtc;
/* add for mm qos */
static u8 vdisp_opp = U8_MAX;
static struct regulator *mm_freq_request;
static unsigned long *g_freq_steps;
static unsigned int lp_freq;
static int g_freq_level[CRTC_NUM] = {-1, -1, -1, -1};
static bool g_freq_lp[CRTC_NUM] = {false, false, false, false};
static long g_freq;
static int step_size = 1;

#define MTK_SRAM_READ_HRT_CHANNEL_ID 18
static struct mtk_disp_dvfs_bottom *g_bottom;


#ifdef CONFIG_MTK_FB_MMDVFS_SUPPORT
struct hrt_mmclk_request {
	int layer_num;
	int volt;
};
/* aspect ratio <= 18 : 9 */
struct hrt_mmclk_request hrt_req_level_bdg_mt6768[] = {
	{20, 700000},
	{40, 700000},
	{45, 800000},
};

/* aspect ratio > 18 : 9 */
struct hrt_mmclk_request hrt_req_level_bdg_fhdp_mt6768[] = {
	{20, 700000},
	{30, 700000},
	{40, 800000},
};

/* aspect ratio <= 18 : 9 */
struct hrt_mmclk_request hrt_req_level_mt6768[] = {
	{35, 650000},
	{60, 700000},
	{70, 800000},
};

/* aspect ratio > 18 : 9 */
struct hrt_mmclk_request hrt_req_level_fhdp_mt6768[] = {
	{30, 650000},
	{50, 700000},
	{60, 800000},
};

struct hrt_mmclk_request hrt_req_level_mt6761[] = {
	{40, 650000},
	{60, 700000},
	{70, 800000},
};

//LPDDR3
/* aspect ratio <= 18 : 9 */
struct hrt_mmclk_request hrt_req_level_ddr3_hd_mt6765[] = {
	{75, 650000},
	{75, 700000},
	{75, 800000},
};

/* aspect ratio > 18 : 9 */
struct hrt_mmclk_request hrt_req_level_ddr3_fhd_mt6765[] = {
	{35, 650000},
	{35, 700000},
	{35, 800000},
};

//LPDDR4
/* aspect ratio <= 18 : 9 */
struct hrt_mmclk_request hrt_req_level_ddr4_hd_mt6765[] = {
	{75, 650000},
	{135, 700000},
	{155, 800000},
};

/* aspect ratio > 18 : 9 */
struct hrt_mmclk_request hrt_req_level_ddr4_fhd_mt6765[] = {
	{35, 650000},
	{60, 700000},
	{70, 800000},
};

//LPDDR4 and high fps
/* aspect ratio <= 18 : 9 */
struct hrt_mmclk_request hrt_req_level_ddr4_hd_hfps_mt6765[] = {
	{50, 650000},
	{90, 700000},
	{100, 800000},
};
/* aspect ratio > 18 : 9 */
struct hrt_mmclk_request hrt_req_level_ddr4_fhd_hfps_mt6765[] = {
	{20, 650000},/*23*/
	{40, 700000},/*40*/
	{45, 800000},/*47*/
};
#endif
void mtk_disp_pmqos_get_icc_path_name(char *buf, int buf_len,
				struct mtk_ddp_comp *comp, const char *qos_event)
{
	int len;

	/* mtk_dump_comp_str return shorter comp name, add prefix to match icc name in dts */
	len = snprintf(buf, buf_len, "DDP_COMPONENT_%s_%s", mtk_dump_comp_str(comp), qos_event);
	if (!(len > -1 && len < buf_len))
		DDPINFO("%s: snprintf return error", __func__);
}

static u32 mtk_disp_pmqos_get_ofs_16qos(struct device *dev, const char *name)
{
	struct device_node *np = NULL;
	int idx = 0;
	u32 offset = 0;

	if (!dev || !dev->of_node)
		return 0;

	np = dev->of_node;
	if (!of_find_property(np, "interconnect-qos", NULL))
		return 0;

	if (name) {
		idx = of_property_match_string(np, "interconnect-names", name);
		if (idx < 0)
			return 0;
	}

	of_property_read_u32_index(np, "interconnect-qos", idx * 2, &offset);

	return offset;
}

static u32 mtk_disp_pmqos_get_rw(struct device *dev, const char *name)
{
	struct device_node *np = NULL;
	int idx = 0;
	u32 is_write = 0;

	if (!dev || !dev->of_node)
		return 0;

	np = dev->of_node;
	if (!of_find_property(np, "interconnect-qos", NULL))
		return 0;

	if (name) {
		idx = of_property_match_string(np, "interconnect-names", name);
		if (idx < 0)
			return 0;
	}

	of_property_read_u32_index(np, "interconnect-qos", idx * 2 + 1, &is_write);

	return is_write;
}

void mtk_disp_icc_get(struct device *dev, struct mtk_ddp_comp *comp,
	struct icc_qos_ctx **ctx, const char *qos_event)
{
	char buf[64];

	if (!IS_ERR_OR_NULL(*ctx)) {
		DDPPR_ERR("%s,%d error comp:%u %s already exist\n",
			__func__, __LINE__, comp->id, qos_event);
		return;
	}

	*ctx = kzalloc(sizeof(struct icc_qos_ctx), GFP_KERNEL);
	if (!*ctx) {
		DDPPR_ERR("%s,%d error comp:%u %s fail to alloc memory\n",
			__func__, __LINE__, comp->id, qos_event);
		return;
	}

	mtk_disp_pmqos_get_icc_path_name(buf, sizeof(buf), comp, qos_event);
	(*ctx)->request = of_mtk_icc_get(dev, buf);
	if (IS_ERR_OR_NULL((*ctx)->request)) {
		DDPPR_ERR("%s,%d error comp:%u failed to create %s, name:%s\n",
			__func__, __LINE__, comp->id, qos_event, buf);
		return;
	}
	(*ctx)->ofs_16qos = mtk_disp_pmqos_get_ofs_16qos(dev, buf);
	(*ctx)->is_write = mtk_disp_pmqos_get_rw(dev, buf);

	DDPMSG("%s,%s create %s success ofs_16qos:0x%x(%s), dev:%s\n",
		__func__, buf, qos_event, (*ctx)->ofs_16qos,
		(*ctx)->is_write ? "write" : "read", dev_name(dev));
}

int __mtk_disp_pmqos_slot_look_up(int comp_id, int mode)
{
	switch (comp_id) {
	case DDP_COMPONENT_RDMA0:
		return DISP_PMQOS_RDMA0_BW;
	case DDP_COMPONENT_RDMA1:
		return DISP_PMQOS_RDMA1_BW;
	case DDP_COMPONENT_RDMA2:
		return DISP_PMQOS_RDMA2_BW;
	case DDP_COMPONENT_WDMA0:
		return DISP_PMQOS_WDMA0_BW;
	case DDP_COMPONENT_WDMA1:
		return DISP_PMQOS_WDMA1_BW;
	case DDP_COMPONENT_OVLSYS_WDMA2:
		return DISP_PMQOS_OVLSYS_WDMA2_BW;
	default:
		DDPPR_ERR("%s, unknown comp %d\n", __func__, comp_id);
		break;
	}

	return -EINVAL;
}

void mtk_disp_clr_debug_deteriorate(void)
{
	debug_deteriorate = 0;
}

static void mtk_disp_set_module_16qos(struct icc_qos_ctx *ctx,
	struct mtk_ddp_comp *comp, bool is_hrt)
{
	struct mtk_drm_private *priv;
	void __iomem *reg_addr = NULL;
	u32 value_16qos = 0;
	int comp_id;

	comp_id = comp->id;
	if (!(comp->mtk_crtc && comp->mtk_crtc->base.dev)) {
		DDPINFO("%s %s has invalid CRTC or device\n",
			__func__, mtk_dump_comp_str(comp));
		return;
	}
	priv = comp->mtk_crtc->base.dev->dev_private;

	if (!priv || !priv->data->set_16qos_by_port)
		return;

	if (!ctx->ofs_16qos)
		return;

	reg_addr = mtk_get_comp_subsys_addr(priv, comp);
	if (IS_ERR_OR_NULL(reg_addr))
		return;
	reg_addr += ctx->ofs_16qos;
	if (ctx->is_write) {
		if (is_hrt)
			value_16qos = priv->data->set_16qos_w_hrt;
		else
			value_16qos = priv->data->set_16qos_w_srt;
	} else {
		if (is_hrt)
			value_16qos = priv->data->set_16qos_r_hrt;
		else
			value_16qos = priv->data->set_16qos_r_srt;
	}
	if (IS_ERR_OR_NULL(reg_addr))
		return;

	/* TODO: remove this detect when SQC stage */
	if ((mtk_ddp_comp_get_type(comp_id) == MTK_OVL_EXDMA) && !is_hrt)
		DDPPR_ERR("[error]set %s/%d 16qos:0x%x=0x%x to srt\n",
			mtk_dump_comp_str_id(comp_id),
			comp_id, ctx->ofs_16qos, value_16qos);

	DDPQOS("set %s/%d 16qos:0x%x=0x%x to %s\n",
		mtk_dump_comp_str_id(comp_id),
		comp_id, ctx->ofs_16qos, value_16qos, is_hrt ? "hrt" : "srt");
	writel(value_16qos, reg_addr);
}

int __mtk_disp_set_module_srt(struct icc_qos_ctx *ctx, struct mtk_ddp_comp *comp,
				unsigned int bandwidth, unsigned int peak_bw, unsigned int bw_mode,
				bool real_srt_ostdl)
{
	struct icc_path *request;
	int comp_id;

	if (IS_ERR_OR_NULL(comp)) {
		DDPPR_ERR("%s error comp addr:0x%x\n", comp);
		return -1;
	}
	comp_id = comp->id;
	DDPQOS("%s set %s/%d bw = %u peak %u, srt_ostdl %d\n", __func__,
			mtk_dump_comp_str_id(comp_id), comp_id, bandwidth, peak_bw, real_srt_ostdl);

	if (IS_ERR_OR_NULL(ctx)) {
		DDPPR_ERR("%s set %s/%d fail ctx is NULL\n", __func__,
			mtk_dump_comp_str_id(comp_id), comp_id);
		return -1;
	}
	request = ctx->request;

	if (real_srt_ostdl != true)
		bandwidth = bandwidth * 133 / 100;

	mtk_icc_set_bw(request, MBps_to_icc(bandwidth), MBps_to_icc(peak_bw));

	/* 16 level qos */
	if (!comp->is_hrt_comp)
		mtk_disp_set_module_16qos(ctx, comp, false);
	/* 16 level qos end */

	if (debug_mmqos)
		DRM_MMP_MARK(pmqos, (comp_id << 16) | bandwidth,  (comp_id << 16) | peak_bw);

	return 0;
}

void __mtk_disp_set_module_hrt(struct icc_qos_ctx *ctx, struct mtk_ddp_comp *comp,
				unsigned int bandwidth, bool respective_ostdl)
{
	struct icc_path *request;
	unsigned int icc = MBps_to_icc(bandwidth);
	int comp_id;

	if (IS_ERR_OR_NULL(comp)) {
		DDPPR_ERR("%s error comp addr:0x%x\n", comp);
		return;
	}
	comp_id = comp->id;
	DDPQOS("%s set %s/%d peak %u\n", __func__,
			mtk_dump_comp_str_id(comp_id), comp_id, bandwidth);

	if (IS_ERR_OR_NULL(ctx)) {
		DDPPR_ERR("%s set %s/%d fail ctx is NULL\n", __func__,
			mtk_dump_comp_str_id(comp_id), comp_id);
		return;
	}
	request = ctx->request;

	if (bandwidth > 0 && respective_ostdl != true)
		icc = MTK_MMQOS_MAX_BW;
	else if (debug_deteriorate)
		icc = 0;

	mtk_icc_set_bw(request, 0, icc);

	/* 16 level qos */
	/*
	 * TODO: how to reset is_hrt_comp to false,
	 * comp maybe sometimes is hrt sometimes is srt in future
	 * maybe choose comp->stop common api to reset to false
	 */
	comp->is_hrt_comp = true;
	mtk_disp_set_module_16qos(ctx, comp, true);
	/* 16 level qos end */

	if (debug_mmqos || respective_ostdl)
		DRM_MMP_MARK(ostdl, (comp_id << 16) | bandwidth, respective_ostdl);
}

static bool mtk_disp_check_segment(struct mtk_drm_crtc *mtk_crtc,
				struct mtk_drm_private *priv)
{
	bool ret = true;
	int hact = 0;
	int vact = 0;
	int vrefresh = 0;

	if (IS_ERR_OR_NULL(mtk_crtc)) {
		DDPPR_ERR("%s, mtk_crtc is NULL\n", __func__);
		return ret;
	}

	if (IS_ERR_OR_NULL(priv)) {
		DDPPR_ERR("%s, private is NULL\n", __func__);
		return ret;
	}

	hact = mtk_crtc->base.state->adjusted_mode.hdisplay;
	vact = mtk_crtc->base.state->adjusted_mode.vdisplay;
	vrefresh = drm_mode_vrefresh(&mtk_crtc->base.state->adjusted_mode);

	if (priv->data->mmsys_id == MMSYS_MT6897 && !priv->is_tablet) {
		switch (priv->seg_id) {
		case 1:
			if (hact >= 1440 && vrefresh > 120)
				ret = false;
			break;
		case 2:
			if (hact >= 1440 && vrefresh > 144)
				ret = false;
			break;
		default:
			ret = true;
			break;
		}
	}

/*
 *	DDPMSG("%s, segment:%d, mode(%d, %d, %d)\n",
 *			__func__, priv->seg_id, hact, vact, vrefresh);
 */

	if (ret == false)
		DDPPR_ERR("%s, check sement fail: segment:%d, mode(%d, %d, %d)\n",
			__func__, priv->seg_id, hact, vact, vrefresh);

	return ret;
}

int mtk_disp_get_port_hrt_bw(struct mtk_ddp_comp *comp, enum CHANNEL_TYPE type)
{
	struct mtk_larb_port_bw port_bw = { 0 };
	int ret = 0;

	if (IS_ERR_OR_NULL(comp))
		return -EINVAL;

	port_bw.larb_id = -1;
	port_bw.bw = 0;
	port_bw.type = type;
	ret = mtk_ddp_comp_io_cmd(comp, NULL, PMQOS_GET_LARB_PORT_HRT_BW, &port_bw);
	if (port_bw.larb_id >= 0)
		return port_bw.bw;

	return 0;
}

int mtk_disp_lookup_subcomm(int larb)
{
	struct larb_ssc_entry *entry;

	hash_for_each_possible(larb_ssc_table, entry, node, larb) {
		if (entry->larb == larb)
			return entry->subcomm;
	}

	return -1;
}
int mtk_disp_lookup_channel(int larb)
{
	int subcomm = mtk_disp_lookup_subcomm(larb);

	if (subcomm == -1)
		return 4;

	return ssc_ch[subcomm];
}

void mtk_disp_add_up_channel(struct mtk_ddp_comp *comp, unsigned int bw,
	int larb_id ,unsigned int *subcomm_bw_sum);
void mtk_disp_add_up_channel(struct mtk_ddp_comp *comp, unsigned int bw,
	int larb_id ,unsigned int *subcomm_bw_sum)
{
	int ssc_id = 0;

	if (bw == 0)
		return;

	ssc_id = mtk_disp_lookup_subcomm(larb_id);
	if (ssc_id < 0) {
		DDPPR_ERR("%s get %s ssc_id fail larb:%d\n", __func__,
			mtk_dump_comp_str_id(comp->id), larb_id);
		return;
	}

	subcomm_bw_sum[ssc_id] += bw;
	DDPQOS("%s %s, ssc_id:%d, bw:%d, larb:%d\n", __func__,
		mtk_dump_comp_str_id(comp->id), ssc_id, bw, larb_id);
}

void mtk_disp_calc_ssc_bw(struct mtk_ddp_comp *comp,
	enum CHANNEL_TYPE type, unsigned int bw_base, unsigned int *subcomm_bw_sum);
void mtk_disp_calc_ssc_bw(struct mtk_ddp_comp *comp,
	enum CHANNEL_TYPE type, unsigned int bw_base, unsigned int *subcomm_bw_sum)
{
	struct mtk_larb_port_bw port_bw = { 0 };
	int ssc_id = 0;
	int i = 0;

	if (IS_ERR_OR_NULL(comp))
		return;

	port_bw.larb_id = -1;
	port_bw.bw = 0;
	port_bw.bw_base = bw_base;
	port_bw.type = type;
	mtk_ddp_comp_io_cmd(comp, NULL, PMQOS_GET_LARB_PORT_HRT_BW, &port_bw);

	// 1-comp 1-larb
	if (port_bw.larb_num == 0) {
		mtk_disp_add_up_channel(comp, port_bw.bw, port_bw.larb_id, subcomm_bw_sum);

		return;
	}

	// 1-comp N-larb
	if (port_bw.larb_num > MAX_LARB_NR) {
		DDPPR_ERR("%s %s larb_num:%d > %u\n", __func__,
			mtk_dump_comp_str_id(comp->id), port_bw.larb_num, MAX_LARB_NR);
		port_bw.larb_num = MAX_LARB_NR;
	}
	for (i = 0; i < port_bw.larb_num; i++)
		mtk_disp_add_up_channel(comp, port_bw.bws[i], port_bw.larb_ids[i], subcomm_bw_sum);
}

void mtk_disp_update_channel_bw_by_layer_MT6989(unsigned int layer, unsigned int bpp,
		unsigned int *subcomm_bw_sum, unsigned int size,
		unsigned int bw_base, enum CHANNEL_TYPE type)
{
	/* sub_comm0: layer0 + layer4 + layer9
	 * sub_comm1: layer1 + layer5 + layer8
	 * sub_comm2: layer2 + layer7 + layer11
	 * sub_comm3: layer3 + layer6 + layer10
	 */
	if (!bpp || IS_ERR_OR_NULL(subcomm_bw_sum) || size < 4)
		return;

	if (layer == 0 || layer == 4 || layer == 9)
		subcomm_bw_sum[0] += bw_base * bpp / 4;
	else if (layer == 1 || layer == 5 || layer == 8)
		subcomm_bw_sum[1] += bw_base * bpp / 4;
	else if (layer == 2 || layer == 7 || layer == 11)
		subcomm_bw_sum[2] += bw_base * bpp / 4;
	else if (layer == 3 || layer == 6 || layer == 10)
		subcomm_bw_sum[3] += bw_base * bpp / 4;
}

void mtk_disp_update_channel_bw_by_larb_MT6989(struct mtk_larb_port_bw *port_bw,
	unsigned int *subcomm_bw_sum, unsigned int size, enum CHANNEL_TYPE type)
{
	if (IS_ERR_OR_NULL(port_bw) || IS_ERR_OR_NULL(subcomm_bw_sum) || size < 4)
		return;

	if (port_bw->larb_id == 0 || port_bw->larb_id == 37)
		subcomm_bw_sum[0] += port_bw->bw;
	if (port_bw->larb_id == 1 || port_bw->larb_id == 32 || port_bw->larb_id == 36)
		subcomm_bw_sum[1] += port_bw->bw;
	if (port_bw->larb_id == 20 || port_bw->larb_id == 33 || port_bw->larb_id == 35)
		subcomm_bw_sum[2] += port_bw->bw;
	if (port_bw->larb_id == 21 || port_bw->larb_id == 34)
		subcomm_bw_sum[3] += port_bw->bw;
}

static void mtk_disp_get_channel_bw_of_ovl(struct mtk_drm_crtc *mtk_crtc,
		unsigned int *subcomm_bw_sum, unsigned int size,
		unsigned int bw_base, enum CHANNEL_TYPE type)
{
	unsigned int crtc_idx = drm_crtc_index(&mtk_crtc->base);
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;
	int i = 0;

	if (!priv || IS_ERR_OR_NULL(priv->data->update_channel_bw_by_layer) ||
		IS_ERR_OR_NULL(subcomm_bw_sum))
		return;

	for (i = 0; i < MAX_LAYER_NR; i++)
		priv->data->update_channel_bw_by_layer(i, mtk_crtc->usage_ovl_fmt[i],
				subcomm_bw_sum, size, bw_base, type);

	if (size >= 4)
		DDPQOS("%s, crtc:%d, OVL channel BW:%u,%u,%u,%u, type:%d\n",
			__func__, crtc_idx, subcomm_bw_sum[0], subcomm_bw_sum[1],
			subcomm_bw_sum[2], subcomm_bw_sum[3], type);
}

static void mtk_disp_get_channel_bw_of_pq(struct mtk_drm_crtc *mtk_crtc,
		unsigned int *subcomm_bw_sum, unsigned int size, enum CHANNEL_TYPE type)
{
	unsigned int crtc_idx = drm_crtc_index(&mtk_crtc->base);
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;
	struct mtk_larb_port_bw port_bw;
	struct mtk_ddp_comp *comp = NULL;
	int i = 0, j = 0, ret = 0;

	if (!priv || IS_ERR_OR_NULL(priv->data->update_channel_bw_by_larb) ||
		IS_ERR_OR_NULL(subcomm_bw_sum))
		return;

	for (i = 0; i < DDP_PATH_NR; i++) {
		if (mtk_crtc->ddp_mode >= DDP_MODE_NR)
			continue;

		for_each_comp_in_crtc_target_path(comp, mtk_crtc, j, i) {
			port_bw.larb_id = -1;
			port_bw.bw = 0;
			port_bw.type = CHANNEL_HRT_RW;
			ret |= mtk_ddp_comp_io_cmd(comp, NULL, PMQOS_GET_LARB_PORT_HRT_BW,&port_bw);
			if (port_bw.larb_id >= 0 && port_bw.bw > 0)
				priv->data->update_channel_bw_by_larb(&port_bw, subcomm_bw_sum,
						size, type);
		}
	}

	if (size >= 4)
		DDPQOS("%s, crtc:%d, PQ channel BW:%u,%u,%u,%u type:%d ret:%d\n",
			__func__, crtc_idx, subcomm_bw_sum[0], subcomm_bw_sum[1],
			subcomm_bw_sum[2], subcomm_bw_sum[3], type, ret);
}

static void mtk_disp_get_channel_bw_of_wdma(struct mtk_drm_crtc *mtk_crtc, unsigned int *subcomm_bw_sum,
		unsigned int size, enum CHANNEL_TYPE type, enum addon_scenario scn)
{
	unsigned int crtc_idx = drm_crtc_index(&mtk_crtc->base);
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;
	struct mtk_larb_port_bw port_bw;
	struct mtk_ddp_comp *comp = NULL;
	int ret = 0;
	struct mtk_crtc_state *mtk_crtc_state = to_mtk_crtc_state(crtc->state);

	if (!priv || IS_ERR_OR_NULL(priv->data->update_channel_bw_by_larb) ||
		IS_ERR_OR_NULL(subcomm_bw_sum))
		return;

	if (scn == IDLE_WDMA_WRITE_BACK &&
		(!mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_IDLEMGR_BY_WB) ||
		mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_IDLEMGR_BY_REPAINT)))
		return;

	comp = mtk_ddp_comp_request_output(mtk_crtc);
	/* only vdo panel support IWB*/
	if (!comp || (scn == IDLE_WDMA_WRITE_BACK && mtk_dsi_is_cmd_mode(comp)))
		return;

	if (scn == WDMA_WRITE_BACK && !mtk_crtc_state->prop_val[CRTC_PROP_OUTPUT_ENABLE])
		return;

	comp = mtk_disp_get_wdma_comp_by_scn(crtc, scn);
	if (!comp)
		return;

	port_bw.larb_id = -1;
	port_bw.bw = 0;
	port_bw.type = CHANNEL_HRT_RW;
	ret |= mtk_ddp_comp_io_cmd(comp, NULL, PMQOS_GET_LARB_PORT_HRT_BW,&port_bw);
	if (port_bw.larb_id >= 0 && port_bw.bw > 0)
		priv->data->update_channel_bw_by_larb(&port_bw, subcomm_bw_sum,
					size, type);

	if (size >= 4)
		DDPQOS("%s, crtc:%d, wdma:%u scn:%d channel BW:%u,%u,%u,%u type:%d ret:%d\n",
			__func__, crtc_idx, comp->id, scn, subcomm_bw_sum[0],
			subcomm_bw_sum[1], subcomm_bw_sum[2], subcomm_bw_sum[3], type, ret);
}

static void __mtk_disp_get_channel_hrt_bw_by_scope(struct mtk_drm_crtc *mtk_crtc,
			unsigned int scope, unsigned int *result, unsigned int size)
{
	unsigned int crtc_idx = drm_crtc_index(&mtk_crtc->base);
	unsigned int ovl_bw = 0, i;
	unsigned int bw_base = mtk_drm_primary_frame_bw(&mtk_crtc->base);
	unsigned int subcomm_bw_sum[BW_CHANNEL_NR] = { 0 };
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;

	if (size < BW_CHANNEL_NR)
		return;

	if (bw_base == MAX_MMCLK) {
		result[0] = MAX_MMCLK;
		return;
	}

	if (scope & CHANNEL_BW_OF_OVL) {
		mtk_disp_get_channel_bw_of_ovl(mtk_crtc, subcomm_bw_sum,
					ARRAY_SIZE(subcomm_bw_sum), bw_base, CHANNEL_HRT_RW);
	} else {
		/*only layer0 works at home screen idle*/
		ovl_bw =  bw_base * 125 / 100;
		subcomm_bw_sum[0] += ovl_bw;
		DDPQOS("%s, crtc:%d, OVL channel BW:%u,%u,%u,%u\n",
			__func__, crtc_idx, subcomm_bw_sum[0], subcomm_bw_sum[1],
			subcomm_bw_sum[2], subcomm_bw_sum[3]);
	}

	if (crtc_idx == 0 && (scope & CHANNEL_BW_OF_PQ))
		mtk_disp_get_channel_bw_of_pq(mtk_crtc, subcomm_bw_sum,
					ARRAY_SIZE(subcomm_bw_sum), CHANNEL_HRT_RW);

	if (crtc_idx == 0 && (scope & CHANNEL_BW_OF_WDMA_IWB))
		mtk_disp_get_channel_bw_of_wdma(mtk_crtc, subcomm_bw_sum,
					ARRAY_SIZE(subcomm_bw_sum), CHANNEL_HRT_RW, IDLE_WDMA_WRITE_BACK);

	if (priv->data->mmsys_id == MMSYS_MT6989 && crtc_idx == 0 && (scope & CHANNEL_BW_OF_WDMA_CWB))
		mtk_disp_get_channel_bw_of_wdma(mtk_crtc, subcomm_bw_sum,
					ARRAY_SIZE(subcomm_bw_sum), CHANNEL_HRT_RW, WDMA_WRITE_BACK);

	for (i = 0 ; i < BW_CHANNEL_NR ; i++)
		result[i] = subcomm_bw_sum[i];
}

unsigned int mtk_disp_get_channel_idx(enum CHANNEL_TYPE type, unsigned int i)
{
	unsigned int idx = 0;

	switch (type) {
	case CHANNEL_SRT_READ:
		idx = i * 4;//0,4,8,12
		break;
	case CHANNEL_SRT_WRITE:
		idx = i * 4 + 1;//1,5,9,13
		break;
	case CHANNEL_HRT_READ:
		idx = i * 4 + 2;//2,6,10,14
		break;
	case CHANNEL_HRT_WRITE:
		idx = i * 4 + 3;//3,7,11,15
		break;
	default:
		break;
	}

	return idx;
}

void mtk_disp_set_channel_hrt_bw(struct mtk_drm_crtc *mtk_crtc, unsigned int bw, int i)
{
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	unsigned int crtc_idx = drm_crtc_index(crtc);
	unsigned int total = 0, j, idx;

	if (i < 0) {
		DDPPR_ERR("%s i invalid\n", __func__);
		return;
	}

	if (!priv) {
		DDPPR_ERR("%s priv is not assigned\n", __func__);
		return;
	}

	if (debug_channel_bw[i])
		bw = debug_channel_bw[i];

	if (priv->req_hrt_channel_bw[crtc_idx][i] == bw)
		return;

	priv->req_hrt_channel_bw[crtc_idx][i] = bw;

	for (j = 0; j < MAX_CRTC; j++)
		total += priv->req_hrt_channel_bw[j][i];

	if (debug_deteriorate)
		total = 0;

	idx = priv->data->get_channel_idx(CHANNEL_HRT_READ, i);
	mtk_vidle_channel_bw_set(total, idx);
	DRM_MMP_MARK(channel_bw, total, i);

	DDPINFO("%s, CRTC%d chan[%d] bw=%u, total=%u\n",
						__func__, crtc_idx, i, bw, total);
}

void mtk_disp_set_channel_hrt_write_bw(struct mtk_drm_crtc *mtk_crtc, unsigned int bw, int i)
{
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	unsigned int crtc_idx = drm_crtc_index(crtc);
	unsigned int total = 0, j, idx;

	if (i < 0) {
		DDPPR_ERR("%s i invalid\n", __func__);
		return;
	}

	if (!priv) {
		DDPPR_ERR("%s priv is not assigned\n", __func__);
		return;
	}

	if (debug_channel_write_bw[i])
		bw = debug_channel_write_bw[i];

	if (priv->req_hrt_channel_write_bw[crtc_idx][i] == bw)
		return;

	priv->req_hrt_channel_write_bw[crtc_idx][i] = bw;

	for (j = 0; j < MAX_CRTC; j++)
		total += priv->req_hrt_channel_write_bw[j][i];

	if (debug_deteriorate)
		total = 0;
	idx = priv->data->get_channel_idx(CHANNEL_HRT_WRITE, i);
	mtk_vidle_channel_bw_set(total, idx);
	DRM_MMP_MARK(channel_write_bw, total, i);

	DDPINFO("%s, CRTC%d chan[%d] bw=%u, total=%u\n",
						__func__, crtc_idx, i, bw, total);
}

void mtk_disp_set_channel_hrt_bw_by_type(bool read,
		struct mtk_drm_crtc *mtk_crtc, unsigned int bw, int i)
{
	if (read)
		mtk_disp_set_channel_hrt_bw(mtk_crtc, bw, i);
	else
		mtk_disp_set_channel_hrt_write_bw(mtk_crtc, bw, i);
}

static unsigned int mtk_disp_cal_usage_bw(struct mtk_drm_crtc *mtk_crtc,
	unsigned int bw_base, int idx)
{
	unsigned int compr_ratio = 90;
	unsigned int bw = 0;

	if (!mtk_crtc->usage_ovl_fmt[idx])
		return bw;

	bw = bw_base * mtk_crtc->usage_ovl_fmt[idx] / 4;
	/* only when exdmaX's all layer is compr can consider compr_ratio */
	if (mtk_crtc->usage_ovl_compr[idx] == BIT(COMPR_TYPE_IS_COMPR))
		bw = bw * compr_ratio / 100;

	return bw;
}

static unsigned int mtk_disp_overlap_bw(struct mtk_drm_crtc *mtk_crtc,
	unsigned int bw_base, int idx1, int idx2)
{
	unsigned int bw_sum, bw1, bw2;
	struct mtk_rect layer_roi = {0, 0, 0, 0};
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;

	bw1 = mtk_disp_cal_usage_bw(mtk_crtc, bw_base, idx1);
	bw2 = mtk_disp_cal_usage_bw(mtk_crtc, bw_base, idx2);
	bw_sum = bw1 + bw2;

	if (!debug_channel_overlap)
		return bw_sum;

	if (mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_OVL_EXT_LAYER))
		return bw_sum;

	if (bw1 == 0 || bw2 == 0) {
		DDPQOS("only 1 layer: idx%d:%u, idx%d:%u\n",
			idx1, bw1, idx2, bw2);
		return bw_sum;
	}

	//two layer overlap, return sum
	if (mtk_rect_intersect(&mtk_crtc->usage_ovl_roi[idx1],
		&mtk_crtc->usage_ovl_roi[idx2], &layer_roi)) {
		DDPQOS("overlap: (%d,%d,%d,%d) & (%d,%d,%d,%d)\n",
			mtk_crtc->usage_ovl_roi[idx1].x, mtk_crtc->usage_ovl_roi[idx1].y,
			mtk_crtc->usage_ovl_roi[idx1].width, mtk_crtc->usage_ovl_roi[idx1].height,
			mtk_crtc->usage_ovl_roi[idx2].x, mtk_crtc->usage_ovl_roi[idx2].y,
			mtk_crtc->usage_ovl_roi[idx2].width, mtk_crtc->usage_ovl_roi[idx2].height);
		return bw_sum;
	}

	//two layer non-overlap, return max
	DDPQOS("non-overlap: (%d,%d,%d,%d) | (%d,%d,%d,%d), idx%d:%u, idx%d:%u\n",
		mtk_crtc->usage_ovl_roi[idx1].x, mtk_crtc->usage_ovl_roi[idx1].y,
		mtk_crtc->usage_ovl_roi[idx1].width, mtk_crtc->usage_ovl_roi[idx1].height,
		mtk_crtc->usage_ovl_roi[idx2].x, mtk_crtc->usage_ovl_roi[idx2].y,
		mtk_crtc->usage_ovl_roi[idx2].width, mtk_crtc->usage_ovl_roi[idx2].height,
		idx1, bw1, idx2, bw2);
	return (bw1 > bw2) ? bw1 : bw2;
}

void mtk_disp_update_channel_hrt_MT6991(struct mtk_drm_crtc *mtk_crtc,
						unsigned int bw_base, unsigned int channel_bw[])
{
	int i = 0, j;
	unsigned int subcomm_bw_sum[4] = {0};
	int oddmr_hrt = 0;
	struct mtk_ddp_comp *comp;

	if (!mtk_crtc->ddp_ctx[mtk_crtc->ddp_mode].req_hrt[DDP_FIRST_PATH])
		return;

	/* sub_comm0: exdma2(0) + exdma7(5) + 1_exdma5(11) + (1_exdma8)(14)
	 * sub_comm1: exdma3(1) + exdma6(4) + 1_exdma4(10) + (1_exdma9)(15)
	 * sub_comm2: exdma4(2) + exdma9(7) + 1_exdma3(9) + 1_exdma6(12)
	 * sub_comm3: exdma5(3) + exdma8(6) + 1_exdma2(8) + 1_exdma7(13)
	 */

	subcomm_bw_sum[0] += mtk_disp_overlap_bw(mtk_crtc, bw_base, 0, 5);
	subcomm_bw_sum[1] += mtk_disp_overlap_bw(mtk_crtc, bw_base, 1, 4);
	subcomm_bw_sum[2] += mtk_disp_overlap_bw(mtk_crtc, bw_base, 2, 7);
	subcomm_bw_sum[3] += mtk_disp_overlap_bw(mtk_crtc, bw_base, 3, 6);

	for (i = 0; i < MAX_LAYER_NR; i++) {
		if (mtk_crtc->usage_ovl_fmt[i]) {
			unsigned int bw = mtk_disp_cal_usage_bw(mtk_crtc, bw_base, i);

			if (i == 11 || i == 14)
				subcomm_bw_sum[0] += bw;
			else if (i == 10 || i == 15)
				subcomm_bw_sum[1] += bw;
			else if (i == 9 || i == 12)
				subcomm_bw_sum[2] += bw;
			else if (i == 8 || i == 13)
				subcomm_bw_sum[3] += bw;
		}
	}

	for_each_comp_in_cur_crtc_path(comp, mtk_crtc, i, j) {
		if (mtk_ddp_comp_get_type(comp->id) == MTK_DISP_ODDMR)
			oddmr_hrt += mtk_disp_get_port_hrt_bw(comp, CHANNEL_HRT_RW);
	}

	if (oddmr_hrt > 0)
		subcomm_bw_sum[2] += oddmr_hrt;

	if (mtk_crtc->path_data->is_discrete_path)
		subcomm_bw_sum[1] += bw_base;

	/* channel_bw[0]: comm0_ch0: sub_comm0
	 * channel_bw[1]: comm0_ch1: sub_comm1
	 * channel_bw[2]: comm1_ch0: sub_comm3
	 * channel_bw[3]: comm1_ch1: sub_comm2
	 */
	channel_bw[0] = subcomm_bw_sum[0];
	channel_bw[1] = subcomm_bw_sum[1];
	channel_bw[2] = subcomm_bw_sum[3];
	channel_bw[3] = subcomm_bw_sum[2];
}

void mtk_disp_update_channel_hrt_write_MT6991(struct mtk_drm_crtc *mtk_crtc,
						unsigned int bw_base, unsigned int channel_bw[])
{
	int i = 0, j;
	unsigned int subcomm_bw_sum[4] = {0};
	int oddmr_hrt = 0, wdma_hrt = 0;
	struct mtk_ddp_comp *comp;
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_crtc_state *crtc_state = to_mtk_crtc_state(crtc->state);
	enum addon_scenario scn;

	if (!mtk_crtc->ddp_ctx[mtk_crtc->ddp_mode].req_hrt[DDP_FIRST_PATH])
		return;

	for_each_comp_in_cur_crtc_path(comp, mtk_crtc, i, j) {
		if (mtk_ddp_comp_get_type(comp->id) == MTK_DISP_ODDMR)
			oddmr_hrt += mtk_disp_get_port_hrt_bw(comp, CHANNEL_HRT_WRITE);
	}

	/* update wdma total bw for cwb */
	if (crtc_state->prop_val[CRTC_PROP_OUTPUT_ENABLE]) {
		scn = mtk_crtc_wb_get_scn(crtc_state);
		comp = mtk_disp_get_wdma_comp_by_scn(crtc, scn);
		if (comp)
			wdma_hrt += mtk_disp_get_port_hrt_bw(comp, CHANNEL_HRT_WRITE);
		if (wdma_hrt > 0) {
			switch (comp->id) {
			case DDP_COMPONENT_OVLSYS_WDMA1:
				subcomm_bw_sum[1] += wdma_hrt;
				break;
			case DDP_COMPONENT_WDMA1:
			case DDP_COMPONENT_WDMA4:
				subcomm_bw_sum[2] += wdma_hrt;
				break;
			default:
				break;
			}
		}
	}

	if (oddmr_hrt > 0)
		subcomm_bw_sum[2] += oddmr_hrt;

	/* channel_bw[0]: comm0_ch0: sub_comm0
	 * channel_bw[1]: comm0_ch1: sub_comm1
	 * channel_bw[2]: comm1_ch0: sub_comm3
	 * channel_bw[3]: comm1_ch1: sub_comm2
	 */
	channel_bw[0] = subcomm_bw_sum[0];
	channel_bw[1] = subcomm_bw_sum[1];
	channel_bw[2] = subcomm_bw_sum[3];
	channel_bw[3] = subcomm_bw_sum[2];
}

void mtk_disp_update_channel_hrt_common(struct mtk_drm_crtc *mtk_crtc,
						unsigned int bw_base, unsigned int channel_bw[])
{
	int i, j;
	unsigned int subcomm_bw_sum[BW_CHANNEL_NR] = {0};
	struct mtk_ddp_comp *comp;
	enum CHANNEL_TYPE type;
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_crtc_state *crtc_state = to_mtk_crtc_state(crtc->state);
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;

	if (!mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_MMQOS_SUPPORT))
		return;

	if (!mtk_crtc->ddp_ctx[mtk_crtc->ddp_mode].req_hrt[DDP_FIRST_PATH])
		return;

	if (mtk_crtc->is_dual_pipe)
		bw_base = bw_base * 5 / 8;

	for_each_comp_in_cur_crtc_path(comp, mtk_crtc, i, j) {
		if (((mtk_ddp_comp_get_type(comp->id) == MTK_OVL_EXDMA) &&
			(comp->id != DDP_COMPONENT_OVL_EXDMA0))||
			(crtc_state->prop_val[CRTC_PROP_DBI_COUNT_ENABLE] &&
				mtk_ddp_comp_get_type(comp->id) == MTK_DISP_DBI_COUNT)||
			mtk_ddp_comp_get_type(comp->id) == MTK_DISP_ODDMR ||
			mtk_ddp_comp_get_type(comp->id) == MTK_DISP_MDP_RDMA) {
			type = CHANNEL_HRT_READ;
			if (mtk_ddp_comp_get_type(comp->id) == MTK_DISP_ODDMR)
				type = CHANNEL_HRT_RW;

			mtk_disp_calc_ssc_bw(comp, type, bw_base, subcomm_bw_sum);
		}
	}

	if (mtk_crtc->is_dual_pipe) {
		for_each_comp_in_dual_pipe(comp, mtk_crtc, i, j) {
			if ((mtk_ddp_comp_get_type(comp->id) == MTK_OVL_EXDMA) ||
			    mtk_ddp_comp_get_type(comp->id) == MTK_DISP_MDP_RDMA) {
				type = CHANNEL_HRT_READ;
				mtk_disp_calc_ssc_bw(comp, type, bw_base, subcomm_bw_sum);
			}
		}
	}
	if (ssc_cnt == 0) {
		DDPPR_ERR("ssc_cnt not exist\n");
		return;
	}
	for (i = 0; i < ssc_cnt; i++)
		channel_bw[ssc_ch[i]] = subcomm_bw_sum[i];
	if (priv->pq_adl)
		channel_bw[2] = channel_bw[2] > 1100 ? channel_bw[2] : 1100;
}

void mtk_disp_update_channel_hrt_write_common(struct mtk_drm_crtc *mtk_crtc,
						unsigned int bw_base, unsigned int channel_bw[])
{
	int i, j;
	unsigned int subcomm_bw_sum[BW_CHANNEL_NR] = {0};
	struct mtk_ddp_comp *comp;
	enum CHANNEL_TYPE type;
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_crtc_state *crtc_state = to_mtk_crtc_state(crtc->state);
	enum addon_scenario scn;
	struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;

	if (!mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_MMQOS_SUPPORT))
		return;

	if (!mtk_crtc->ddp_ctx[mtk_crtc->ddp_mode].req_hrt[DDP_FIRST_PATH])
		return;

	for_each_comp_in_cur_crtc_path(comp, mtk_crtc, i, j) {
		if (mtk_ddp_comp_get_type(comp->id) == MTK_DISP_ODDMR ||
			(crtc_state->prop_val[CRTC_PROP_DBI_COUNT_ENABLE] &&
				mtk_ddp_comp_get_type(comp->id) == MTK_DISP_DBI_COUNT)) {
			type = CHANNEL_HRT_WRITE;

			mtk_disp_calc_ssc_bw(comp, type, bw_base, subcomm_bw_sum);
		}
	}

	/* update wdma total bw for cwb */
	if (crtc_state->prop_val[CRTC_PROP_OUTPUT_ENABLE]) {
		scn = mtk_crtc_wb_get_scn(crtc_state);
		comp = mtk_disp_get_wdma_comp_by_scn(crtc, scn);
		type = CHANNEL_HRT_WRITE;

		mtk_disp_calc_ssc_bw(comp, type, bw_base, subcomm_bw_sum);
	}

	if (ssc_cnt == 0) {
		DDPPR_ERR("ssc_cnt not exist\n");
		return;
	}
	for (i = 0; i < ssc_cnt; i++)
		channel_bw[ssc_ch[i]] = subcomm_bw_sum[i];
	if (priv->pq_aul)
		channel_bw[0] = channel_bw[0] > 500 ? channel_bw[2] : 500;
}

static void __mtk_disp_channel_srt_bw(struct mtk_drm_crtc *mtk_crtc)
{
	int i,j;
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	unsigned int channel_sum = 0;
	int idx = 0;

	for (i = 0; i < BW_CHANNEL_NR; i++) {
		for (j = 0; j < MAX_CRTC; j++)
			channel_sum += priv->srt_channel_bw_sum[j][i];

		idx = priv->data->get_channel_idx(CHANNEL_SRT_READ, i);
		mtk_vidle_channel_bw_set(channel_sum, idx); //0, 4, 8, 12

		if (mtk_disp_get_logger_enable() && channel_sum != 0)
			DDPINFO("%s: channel_sum[%d]=%u\n",
				__func__, i, channel_sum);
		channel_sum = 0;
	}
}

static void mtk_disp_channel_srt_write_bw(struct mtk_drm_crtc *mtk_crtc)
{
	int i,j;
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	unsigned int channel_sum = 0;
	int idx = 0;

	for (i = 0; i < BW_CHANNEL_NR; i++) {
		for (j = 0; j < MAX_CRTC; j++)
			channel_sum += priv->srt_channel_write_bw_sum[j][i];

		idx = priv->data->get_channel_idx(CHANNEL_SRT_WRITE, i);
		mtk_vidle_channel_bw_set(channel_sum, idx); //1, 5, 9, 13

		if (mtk_disp_get_logger_enable() && channel_sum != 0)
			DDPINFO("%s: channel_sum[%d]=%u\n",
				__func__, i, channel_sum);
		channel_sum = 0;
	}
}

static void __mtk_disp_clear_channel_srt_bw(struct mtk_drm_crtc *mtk_crtc)
{
	int i;
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	unsigned int crtc_idx = drm_crtc_index(crtc);

	for (i = 0; i < BW_CHANNEL_NR; i++)
		priv->srt_channel_bw_sum[crtc_idx][i] = 0;
}

static void mtk_disp_clear_channel_srt_write_bw(struct mtk_drm_crtc *mtk_crtc)
{
	int i;
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	unsigned int crtc_idx = drm_crtc_index(crtc);

	for (i = 0; i < BW_CHANNEL_NR; i++)
		priv->srt_channel_write_bw_sum[crtc_idx][i] = 0;
}

#ifdef CONFIG_MTK_FB_MMDVFS_SUPPORT
void mtk_disp_hrt_mmclk_request_mt6768(struct mtk_drm_crtc *mtk_crtc, unsigned int bw);
void mtk_disp_hrt_mmclk_request_mt6768(struct mtk_drm_crtc *mtk_crtc, unsigned int bw)
{
	int layer_num;
	int ret;
	unsigned long long bw_base;
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	struct hrt_mmclk_request *req_level;

	bw_base = mtk_drm_primary_frame_bw(crtc);
	if (bw_base != 0)
		layer_num = bw * 10 / bw_base;
	else {
		DDPINFO("%s-error: frame_bw is zero, skip request mmclk\n", __func__);
		return;
	}

	if (is_bdg_supported()) {
		if (mtk_crtc->base.mode.vdisplay / mtk_crtc->base.mode.hdisplay > 18 / 9)
			req_level = hrt_req_level_bdg_fhdp_mt6768;
		else
			req_level = hrt_req_level_bdg_mt6768;
	} else {
		if (mtk_crtc->base.mode.vdisplay / mtk_crtc->base.mode.hdisplay > 18 / 9)
			req_level = hrt_req_level_fhdp_mt6768;
		else
			req_level = hrt_req_level_mt6768;
	}

	if (layer_num <= req_level[0].layer_num) {
		icc_set_bw(priv->hrt_bw_request, 0, disp_perfs[HRT_LEVEL_LEVEL2]);
		ret = regulator_set_voltage(mm_freq_request, req_level[0].volt, INT_MAX);
		if (ret)
			DDPPR_ERR("%s:regulator_set_voltage fail\n", __func__);
		DDPMSG("%s layer_num = %d, volt = %d\n", __func__, layer_num, req_level[0].volt);
	} else if (layer_num > req_level[0].layer_num && layer_num <= req_level[1].layer_num) {
		icc_set_bw(priv->hrt_bw_request, 0, disp_perfs[HRT_LEVEL_LEVEL1]);
		ret = regulator_set_voltage(mm_freq_request, req_level[1].volt, INT_MAX);
		if (ret)
			DDPPR_ERR("%s:regulator_set_voltage fail\n", __func__);
		DDPMSG("%s layer_num = %d, volt = %d\n", __func__, layer_num, req_level[1].volt);
	} else if (layer_num > req_level[1].layer_num) {
		icc_set_bw(priv->hrt_bw_request, 0, disp_perfs[HRT_LEVEL_LEVEL0]);
		ret = regulator_set_voltage(mm_freq_request, req_level[2].volt, INT_MAX);
		if (ret)
			DDPPR_ERR("%s:regulator_set_voltage fail\n", __func__);
		DDPMSG("%s layer_num = %d, volt = %d\n", __func__, layer_num, req_level[2].volt);
	}
}

void mtk_disp_hrt_mmclk_request_mt6761(struct mtk_drm_crtc *mtk_crtc, unsigned int bw);
void mtk_disp_hrt_mmclk_request_mt6761(struct mtk_drm_crtc *mtk_crtc, unsigned int bw)
{
	int layer_num;
	int ret;
	unsigned long long bw_base;
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	struct hrt_mmclk_request *req_level = hrt_req_level_mt6761;

	bw_base = mtk_drm_primary_frame_bw(crtc);
	if (bw_base != 0)
		layer_num = bw * 10 / bw_base;
	else {
		DDPMSG("%s-error: frame_bw is zero, skip request mmclk\n", __func__);
		return;
	}

	if (layer_num <= req_level[0].layer_num) {
		icc_set_bw(priv->hrt_bw_request, 0, disp_perfs[HRT_LEVEL_LEVEL2]);
		ret = regulator_set_voltage(mm_freq_request, req_level[0].volt, INT_MAX);
		if (ret)
			DDPPR_ERR("%s:regulator_set_voltage fail\n", __func__);
		DDPMSG("%s layer_num = %d, volt = %d\n", __func__, layer_num, req_level[0].volt);
	} else if (layer_num > req_level[0].layer_num && layer_num <= req_level[1].layer_num) {
		icc_set_bw(priv->hrt_bw_request, 0, disp_perfs[HRT_LEVEL_LEVEL1]);
		ret = regulator_set_voltage(mm_freq_request, req_level[1].volt, INT_MAX);
		if (ret)
			DDPPR_ERR("%s:regulator_set_voltage fail\n", __func__);
		DDPMSG("%s layer_num = %d, volt = %d\n", __func__, layer_num, req_level[1].volt);
	} else if (layer_num > req_level[1].layer_num) {
		icc_set_bw(priv->hrt_bw_request, 0, disp_perfs[HRT_LEVEL_LEVEL0]);
		ret = regulator_set_voltage(mm_freq_request, req_level[2].volt, INT_MAX);
		if (ret)
			DDPPR_ERR("%s:regulator_set_voltage fail\n", __func__);
		DDPMSG("%s layer_num = %d, volt = %d\n", __func__, layer_num, req_level[2].volt);
	}
}

void mtk_disp_hrt_mmclk_request_mt6765(struct mtk_drm_crtc *mtk_crtc, unsigned int bw);
void mtk_disp_hrt_mmclk_request_mt6765(struct mtk_drm_crtc *mtk_crtc, unsigned int bw)
{
	int layer_num;
	int ret;
#if IS_ENABLED(CONFIG_MTK_DRAMC)
	unsigned int ddr_type;
#endif
	unsigned long long bw_base;
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv = crtc->dev->dev_private;
#if IS_ENABLED(CONFIG_MTK_DRAMC)
	struct hrt_mmclk_request *req_level = hrt_req_level_ddr3_fhd_mt6765;
#else
	struct hrt_mmclk_request *req_level = hrt_req_level_ddr4_fhd_mt6765;
#endif
	struct mtk_ddp_comp *output_comp = mtk_ddp_comp_request_output(mtk_crtc);
	struct drm_display_mode *mode = NULL;
	unsigned int max_fps = 0;
	bool is_tall_aspect_ratio = ((mtk_crtc->base.mode.vdisplay*100) /
					mtk_crtc->base.mode.hdisplay) > 200 /*18:9*/;

	bw_base = mtk_drm_primary_frame_bw(crtc);
	if (bw_base != 0)
		layer_num = bw * 10 / bw_base;
	else {
		DDPINFO("%s-error: frame_bw is zero, skip request mmclk\n", __func__);
		return;
	}

	mtk_ddp_comp_io_cmd(output_comp, NULL, DSI_GET_MODE_BY_MAX_VREFRESH, &mode);
	if (mode)
		max_fps = drm_mode_vrefresh(mode);
	if (max_fps >= 90) {
		if (is_tall_aspect_ratio ||
			(mtk_crtc->base.mode.hdisplay > 800)/*fhdp*/) {
			DDPINFO("%s DDR4, fhd@90, h:%d", __func__, mtk_crtc->base.mode.hdisplay);
			req_level = hrt_req_level_ddr4_fhd_hfps_mt6765;
		} else {
			DDPINFO("%s DDR4, hd@90, h:%d", __func__, mtk_crtc->base.mode.hdisplay);
			req_level = hrt_req_level_ddr4_hd_hfps_mt6765;
		}
	} else { /*(max_fps < 90)*/
#if IS_ENABLED(CONFIG_MTK_DRAMC)
		ddr_type = mtk_dramc_get_ddr_type();
		if (ddr_type == TYPE_LPDDR4 || ddr_type == TYPE_LPDDR4X) {
			if (is_tall_aspect_ratio ||
				(mtk_crtc->base.mode.hdisplay > 800)/*fhdp*/) {
				DDPINFO("%s DDR4, fhd, h:%d",
					__func__, mtk_crtc->base.mode.hdisplay);
				req_level = hrt_req_level_ddr4_fhd_mt6765;
			} else {
				DDPINFO("%s DDR4, hd, h:%d",
					__func__, mtk_crtc->base.mode.hdisplay);
				req_level = hrt_req_level_ddr4_hd_mt6765;
			}
		} else { /*ddr3*/
			if (is_tall_aspect_ratio ||
				(mtk_crtc->base.mode.hdisplay > 800)/*fhdp*/) {
				DDPINFO("%s DDR3, fhd, h:%d",
					__func__, mtk_crtc->base.mode.hdisplay);
				req_level = hrt_req_level_ddr3_fhd_mt6765;
			} else {
				DDPINFO("%s DDR3, hd, h:%d",
					__func__, mtk_crtc->base.mode.hdisplay);
				req_level = hrt_req_level_ddr3_hd_mt6765;
			}
		}
#endif
	} /*(max_fps >= 90)*/

	if (layer_num <= req_level[0].layer_num) {
		icc_set_bw(priv->hrt_bw_request, 0, disp_perfs[HRT_LEVEL_LEVEL2]);
		ret = regulator_set_voltage(mm_freq_request, req_level[0].volt, INT_MAX);
		if (ret)
			DDPPR_ERR("%s:regulator_set_voltage fail\n", __func__);
		DDPMSG("%s layer_num = %d, volt = %d\n", __func__, layer_num, req_level[0].volt);
	} else if (layer_num > req_level[0].layer_num && layer_num <= req_level[1].layer_num) {
		icc_set_bw(priv->hrt_bw_request, 0, disp_perfs[HRT_LEVEL_LEVEL1]);
		ret = regulator_set_voltage(mm_freq_request, req_level[1].volt, INT_MAX);
		if (ret)
			DDPPR_ERR("%s:regulator_set_voltage fail\n", __func__);
		DDPMSG("%s layer_num = %d, volt = %d\n", __func__, layer_num, req_level[1].volt);
	} else if (layer_num > req_level[1].layer_num) {
		icc_set_bw(priv->hrt_bw_request, 0, disp_perfs[HRT_LEVEL_LEVEL0]);
		ret = regulator_set_voltage(mm_freq_request, req_level[2].volt, INT_MAX);
		if (ret)
			DDPPR_ERR("%s:regulator_set_voltage fail\n", __func__);
		DDPMSG("%s layer_num = %d, volt = %d\n", __func__, layer_num, req_level[2].volt);
	}
}
#endif

void mtk_disp_channel_srt_bw(struct mtk_drm_crtc *mtk_crtc)
{
	__mtk_disp_channel_srt_bw(mtk_crtc);
	mtk_disp_channel_srt_write_bw(mtk_crtc);
}

void mtk_disp_clear_channel_srt_bw(struct mtk_drm_crtc *mtk_crtc)
{
	__mtk_disp_clear_channel_srt_bw(mtk_crtc);
	mtk_disp_clear_channel_srt_write_bw(mtk_crtc);
}

void mtk_disp_total_srt_bw(struct mtk_drm_crtc *mtk_crtc, unsigned int bw)
{
	struct drm_crtc *crtc = NULL;
	struct mtk_drm_private *priv = NULL;
	unsigned int crtc_idx = 0;
	unsigned int total_srt_sum = 0;

	if(!mtk_crtc) {
		DDPPR_ERR("%s:mtk_crtc is NULL\n", __func__);
		return;
	}

	crtc = &mtk_crtc->base;
	crtc_idx = drm_crtc_index(crtc);
	priv = crtc->dev->dev_private;

	if(!priv) {
		DDPPR_ERR("%s:priv is NULL\n", __func__);
		return;
	}

	if (priv->total_srt[crtc_idx] == bw)
		return;

	priv->total_srt[crtc_idx] = bw;
	for (int i = 0; i < MAX_CRTC; i++)
		total_srt_sum += priv->total_srt[i];

	DDPINFO("%s crtc%d=%d total=%d\n", __func__, crtc_idx, bw, total_srt_sum);
	mtk_vidle_srt_bw_set(total_srt_sum);
}

int mtk_disp_set_hrt_bw(struct mtk_drm_crtc *mtk_crtc, unsigned int bw)
{
	struct drm_crtc *crtc = &mtk_crtc->base;
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	struct mtk_ddp_comp *comp;
	unsigned int tmp, total = 0, tmp1 = 0, bw_base  = 0;
	unsigned int crtc_idx = drm_crtc_index(crtc);
	int i, ret = 0, ovl_num = 0;
	bool is_force_high_step;
	int axl_hrt = 0;

	tmp = bw;

	if (mtk_crtc == NULL)
		return 0;

	if (mtk_crtc->ddp_mode >= DDP_MODE_NR)
		return 0;

	is_force_high_step = atomic_read(&mtk_crtc->force_high_step);
	if (priv->data->mmsys_id == MMSYS_MT6768 ||
		priv->data->mmsys_id == MMSYS_MT6761 ||
		priv->data->mmsys_id == MMSYS_MT6765) {
		DDPMSG("%s: no need to set module hrt bw for legacy!\n", __func__);
	} else if (!priv->data->respective_ostdl)
		mtk_disp_set_module_hrt(mtk_crtc, bw, NULL, PMQOS_SET_HRT_BW);

	/* skip same HRT BW */
	if (priv->req_hrt[crtc_idx] == tmp)
		return 0;

	priv->req_hrt[crtc_idx] = tmp;

	for (i = 0; i < MAX_CRTC; ++i)
		total += priv->req_hrt[i];

	if (bw != 0 && is_force_high_step) {
		DDPMSG("%s,total:%d->18000\n", __func__, total);
		total = 18000;
	} else if (debug_deteriorate) {
		DDPMSG("%s,total:%d->0\n", __func__, total);
		total = 0;
	}

#ifdef CONFIG_MTK_FB_MMDVFS_SUPPORT
	if (priv->data->mmsys_id == MMSYS_MT6768)
		mtk_disp_hrt_mmclk_request_mt6768(mtk_crtc, tmp);
	else if (priv->data->mmsys_id == MMSYS_MT6761)
		mtk_disp_hrt_mmclk_request_mt6761(mtk_crtc, tmp);
	else if (priv->data->mmsys_id == MMSYS_MT6765)
		mtk_disp_hrt_mmclk_request_mt6765(mtk_crtc, tmp);
#else
	if (!IS_ERR_OR_NULL(priv->hrt_bw_request)) {
		if ((priv->data->mmsys_id == MMSYS_MT6897 ||
			priv->data->mmsys_id == MMSYS_MT6895) &&
			(mtk_disp_check_segment(mtk_crtc, priv) == false))
			mtk_icc_set_bw(priv->hrt_bw_request, 0, MBps_to_icc(1));
		else
			mtk_icc_set_bw(priv->hrt_bw_request, 0, MBps_to_icc(total));
	}

	if (priv->pq_adl)
		axl_hrt += 1100;
	if (priv->pq_aul)
		axl_hrt += 500;
	if ((total > 0) && ((priv->pq_adl) || (priv->pq_aul)))
		total = total > axl_hrt ? total : axl_hrt;
	if (debug_vidle_bw)
		total = debug_vidle_bw;

	mtk_vidle_hrt_bw_set(total);
#endif
	DRM_MMP_MARK(hrt_bw, 0, tmp);

	if (mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_HRT_BY_LARB)) {

		comp = mtk_ddp_comp_request_output(mtk_crtc);

		if (comp && mtk_ddp_comp_get_type(comp->id) == MTK_DISP_DPTX) {
			if (!IS_ERR_OR_NULL(priv->dp_hrt_by_larb)) {
				tmp = tmp / (mtk_crtc->is_dual_pipe + 1);
				mtk_icc_set_bw(priv->dp_hrt_by_larb, 0, MBps_to_icc(tmp));
				DDPINFO("%s, CRTC%d(DP) HRT total=%u larb bw=%u dual=%d\n",
					__func__, crtc_idx, total, tmp, mtk_crtc->is_dual_pipe);
			}
		} else if (comp && mtk_ddp_comp_get_type(comp->id) == MTK_DSI &&
				(priv->data->mmsys_id != MMSYS_MT6989) &&
				(!priv->data->update_channel_hrt)) {
			if (total > 0) {
				bw_base = mtk_drm_primary_frame_bw(crtc);
				ovl_num = bw_base > 0 ? total / bw_base : 0;
				tmp1 = ((bw_base / 2) > total) ? total : (ovl_num < 3) ?
					(bw_base / 2) : (ovl_num < 5) ?
					bw_base : (bw_base * 3 / 2);
			}

			if (!IS_ERR_OR_NULL(priv->hrt_by_larb)) {
				if ((priv->data->mmsys_id == MMSYS_MT6897 ||
					priv->data->mmsys_id == MMSYS_MT6895) &&
					(mtk_disp_check_segment(mtk_crtc, priv) == false))
					mtk_icc_set_bw(priv->hrt_by_larb, 0, MBps_to_icc(1));
				else
					mtk_icc_set_bw(priv->hrt_by_larb, 0, MBps_to_icc(tmp1));
			}

			mtk_vidle_dvfs_bw_set(tmp1);
			mtk_crtc->qos_ctx->last_larb_hrt_req = tmp1;
			DDPINFO("%s, CRTC%d HRT bw=%u total=%u larb bw=%u ovl_num=%d bw_base=%d\n",
				__func__, crtc_idx, tmp, total, tmp1, ovl_num, bw_base);
		} else
			DDPINFO("set CRTC %d HRT bw %u %u\n", crtc_idx, tmp, total);
	} else
		DDPINFO("set CRTC %d HRT bw %u %u\n", crtc_idx, tmp, total);

	return ret;
}

void mtk_aod_scp_set_BW(void)
{
	mtk_ovl_set_aod_scp_hrt();
	mtk_vidle_hrt_bw_set(7000);
	mtk_vidle_srt_bw_set(7000);
	mtk_vidle_dvfs_set(5);
	mtk_vidle_dvfs_bw_set(7000);
	mtk_vidle_channel_bw_set(7000, 0);
	mtk_vidle_channel_bw_set(7000, 1);
	mtk_vidle_channel_bw_set(7000, 2);
	mtk_vidle_channel_bw_set(7000, 3);
}
EXPORT_SYMBOL(mtk_aod_scp_set_BW);

void mtk_disp_get_channel_hrt_bw_by_scope(struct mtk_drm_crtc *mtk_crtc,
		unsigned int scope, unsigned int *result, unsigned int size)
{
	struct drm_crtc *crtc = NULL;
	struct mtk_drm_private *priv = NULL;
	struct mtk_ddp_comp *comp;
	unsigned int crtc_idx = 0;

	if (IS_ERR_OR_NULL(mtk_crtc) ||
		mtk_crtc->ddp_mode >= DDP_MODE_NR ||
		IS_ERR_OR_NULL(result) || size == 0)
		return;

	crtc = &mtk_crtc->base;
	crtc_idx = drm_crtc_index(crtc);
	priv = crtc->dev->dev_private;
	if (!priv ||
		!mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_MAX_CHANNEL_HRT))
		return;

	comp = mtk_ddp_comp_request_output(mtk_crtc);

	if (comp && (mtk_ddp_comp_get_type(comp->id) == MTK_DSI ||
		mtk_ddp_comp_get_type(comp->id) == MTK_DISP_DPTX))
		__mtk_disp_get_channel_hrt_bw_by_scope(mtk_crtc, scope, result, size);

	return;
}

void mtk_disp_get_channel_hrt_bw(struct mtk_drm_crtc *mtk_crtc,
		unsigned int *result, unsigned int size)
{
	mtk_disp_get_channel_hrt_bw_by_scope(mtk_crtc, CHANNEL_BW_DEFAULT, result, size);
}

unsigned int mtk_disp_set_per_channel_hrt_bw(struct mtk_drm_crtc *mtk_crtc,
		unsigned int bw, unsigned int ch_idx, bool force, const char *master)
{
	struct drm_crtc *crtc = NULL;
	struct mtk_drm_private *priv = NULL;
	unsigned int last_ch_bw = 0, ch_bw = 0;
	int crtc_idx = 0, i;

	if (IS_ERR_OR_NULL(mtk_crtc) || ch_idx >= BW_CHANNEL_NR )
		goto out;

	crtc = &mtk_crtc->base;
	crtc_idx = drm_crtc_index(crtc);
	if (IS_ERR_OR_NULL(crtc->dev) || IS_ERR_OR_NULL(crtc->dev->dev_private))
		goto out;

	priv = crtc->dev->dev_private;
	if (!priv ||
		!mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_MAX_CHANNEL_HRT))
		goto out;

	/* ch bw keep unchanged */
	if (priv->req_hrt_channel_bw[crtc_idx][ch_idx] == bw)
		goto out;

	last_ch_bw = priv->req_hrt_channel_bw[crtc_idx][ch_idx];
	/* ch bw slow down */
	if (!force && priv->req_hrt_channel_bw[crtc_idx][ch_idx] > bw) {
		if (debug_mmqos)
			DDPMSG("%s, CRTC%d SLOW-DOWN channel:%u(%u->%u) ch_bw(%u,%u,%u,%u) force:%d\n",
				IS_ERR_OR_NULL(master) ? "unknown" : master,
				crtc_idx, ch_idx, last_ch_bw, bw,
				priv->req_hrt_channel_bw[crtc_idx][0],
				priv->req_hrt_channel_bw[crtc_idx][1],
				priv->req_hrt_channel_bw[crtc_idx][2],
				priv->req_hrt_channel_bw[crtc_idx][3], force);
		return bw;
	}

	/* by crtc fast up or final down */
	priv->req_hrt_channel_bw[crtc_idx][ch_idx] = bw;
	CRTC_MMP_MARK(crtc_idx, channel_bw, ch_idx, bw);

	/* all crtc report channel hrt bw */
	for (i= 0; i < MAX_CRTC; i++)
		ch_bw += priv->req_hrt_channel_bw[i][ch_idx];
	if (debug_mmqos)
		DDPMSG("%s, CRTC%d %s channel%u:%u(%u->%u) ch_bw(%u,%u,%u,%u) force:%d\n",
			IS_ERR_OR_NULL(master) ? "unknown" : master,
			crtc_idx, force ? "FINAL-DOWN" : "FAST-UP",
			ch_idx, ch_bw, last_ch_bw, bw,
			priv->req_hrt_channel_bw[crtc_idx][0],
			priv->req_hrt_channel_bw[crtc_idx][1],
			priv->req_hrt_channel_bw[crtc_idx][2],
			priv->req_hrt_channel_bw[crtc_idx][3], force);

	/* update vdisp level at case1:fast up, case2:final down*/
	if ((!force && mtk_crtc->qos_ctx->last_channel_req[ch_idx] < ch_bw) ||
		(force && mtk_crtc->qos_ctx->last_channel_req[ch_idx] <= ch_bw)) {
		DRM_MMP_MARK(channel_bw, ch_idx, ch_bw);
		mtk_vidle_channel_bw_set(ch_bw, ch_idx);
	}
	if (force && mtk_crtc->qos_ctx->last_channel_req[ch_idx] != ch_bw)
		DDPINFO("%s,ch:%u,bw:%u,last:%u,force:%d\n", __func__,
			ch_idx, ch_bw, mtk_crtc->qos_ctx->last_channel_req[ch_idx], force);

out:
	return NO_PENDING_HRT;
}

void mtk_disp_set_all_channel_hrt_bw(struct mtk_drm_crtc *mtk_crtc,
		unsigned int *bw, unsigned int size, const char *master)
{
	struct drm_crtc *crtc = NULL;
	struct mtk_drm_private *priv = NULL;
	unsigned int i, ch_bw = 0;
	int crtc_idx = 0, j;

	if (IS_ERR_OR_NULL(mtk_crtc))
		return;

	crtc = &mtk_crtc->base;
	crtc_idx = drm_crtc_index(crtc);
	if (IS_ERR_OR_NULL(crtc->dev) || IS_ERR_OR_NULL(crtc->dev->dev_private))
		return;

	priv = crtc->dev->dev_private;
	if (!mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_MAX_CHANNEL_HRT) ||
		size > BW_CHANNEL_NR || size == 0 || IS_ERR_OR_NULL(bw))
		return;

	/* by crtc update all channel hrt bw */
	for (i = 0; i< size; i++) {
		if (priv->req_hrt_channel_bw[crtc_idx][i] != bw[i]) {
			priv->req_hrt_channel_bw[crtc_idx][i] = bw[i];
			CRTC_MMP_MARK(crtc_idx, channel_bw, (i | 0xf0ce0000), bw[i]);
		}
	}

	/* all crtc report all channel hrt bw */
	for (i = 0 ; i < BW_CHANNEL_NR ; i++) {
		ch_bw = 0;
		for (j= 0; j < MAX_CRTC; j++)
			ch_bw += priv->req_hrt_channel_bw[j][i];
		mtk_vidle_channel_bw_set(ch_bw, i);
		DRM_MMP_MARK(channel_bw, (i | 0xf0ce0000), ch_bw);
	}

	if (debug_mmqos)
		DDPMSG("%s, CRTC%d UPDATE channel bw(%u,%u,%u,%u) size:%u\n",
			IS_ERR_OR_NULL(master) ? "unknown" : master, crtc_idx,
			priv->req_hrt_channel_bw[crtc_idx][0],
			priv->req_hrt_channel_bw[crtc_idx][1],
			priv->req_hrt_channel_bw[crtc_idx][2],
			priv->req_hrt_channel_bw[crtc_idx][3], size);
}

struct mtk_ddp_comp *mtk_drm_get_pan_disp_comp(struct mtk_drm_crtc *mtk_crtc);
struct mtk_ddp_comp *mtk_drm_get_pan_disp_comp(struct mtk_drm_crtc *mtk_crtc)
{
	unsigned int exdma_id = 0;
	struct mtk_ddp_comp *comp = NULL;
	int i, j;

	_parse_first_exdma(&exdma_id);
	if (exdma_id != 0) {
		for_each_comp_in_cur_crtc_path(comp, mtk_crtc, i, j) {
			if ((mtk_ddp_comp_get_type(comp->id) == MTK_OVL_EXDMA) &&
				(mtk_ddp_comp_get_alias(comp->id) == exdma_id)) {
				return comp;
			}
		}
	}

	return NULL;
}

void mtk_drm_pan_disp_set_hrt_bw(struct drm_crtc *crtc, const char *caller)
{
	struct mtk_drm_crtc *mtk_crtc;
	struct drm_display_mode *mode;
	unsigned int bw = 0, bw_base = 0, i;
	struct mtk_drm_private *priv = crtc->dev->dev_private;
	unsigned int channel_hrt[BW_CHANNEL_NR] = {0};
	unsigned int *slot = NULL;
	struct mtk_ddp_comp *comp;
	unsigned int phy_id = 0;

	dev_crtc = crtc;
	mtk_crtc = to_mtk_crtc(dev_crtc);
	mode = &crtc->state->adjusted_mode;

	bw = _layering_get_frame_bw(crtc, mode);
	mtk_disp_set_hrt_bw(mtk_crtc, bw);
	DDPINFO("%s:pan_disp_set_hrt_bw: %u\n", caller, bw);

	if (priv->data->first_dma_from_lk) {
		comp = mtk_drm_get_pan_disp_comp(mtk_crtc);
		if (!IS_ERR_OR_NULL(comp)) {
			mtk_ddp_comp_io_cmd(comp, NULL, OVL_COMP_TO_PHY_ID, &phy_id);
			DDPINFO("get fisrt exdma comp:%s, phy_id:%u\n",
					mtk_dump_comp_str_id(comp->id), phy_id);
			mtk_crtc->usage_ovl_fmt[phy_id] = 4;
			if (mtk_crtc->is_dual_pipe)
				mtk_crtc->usage_ovl_fmt[phy_id + mtk_crtc->path_data->total_exdma_num] = 4;
			if (mtk_crtc->path_data->is_exdma_dual_layer)
				mtk_crtc->usage_ovl_fmt[phy_id+1] = 4;
		} else
			DDPPR_ERR("%s can not get first exdma from lk\n", __func__);
	} else if (priv->data->mmsys_id == MMSYS_MT6991)
		mtk_crtc->usage_ovl_fmt[1] = 4;
	else if (priv->data->mmsys_id == MMSYS_MT6993)
		mtk_crtc->usage_ovl_fmt[0] = 4;

	if (mtk_drm_helper_get_opt(priv->helper_opt, MTK_DRM_OPT_MAX_CHANNEL_HRT)) {
		mtk_crtc->usage_ovl_fmt[0] = 4;
		slot = mtk_get_gce_backup_slot_va(mtk_crtc, DISP_SLOT_CUR_BW_VAL(0));
		if (slot)
			*slot = NO_PENDING_HRT;
		else
			DDPMSG("%s, invalid slot of layer0\n", __func__);
		mtk_disp_get_channel_hrt_bw(mtk_crtc, channel_hrt, ARRAY_SIZE(channel_hrt));
		mtk_disp_set_all_channel_hrt_bw(mtk_crtc, channel_hrt,
					ARRAY_SIZE(channel_hrt), __func__);
		for (i = 0 ; i < ARRAY_SIZE(channel_hrt); i++)
			mtk_crtc->qos_ctx->last_channel_req[i] = channel_hrt[i];
	}

	if (priv->data->update_channel_hrt) {
		priv->data->update_channel_hrt(mtk_crtc, bw, channel_hrt);
		DDPINFO("%s channel[%u][%u][%u][%u]\n", __func__,
			channel_hrt[0], channel_hrt[1], channel_hrt[2], channel_hrt[3]);
		for (i = 0; i < BW_CHANNEL_NR; i++)
			mtk_disp_set_channel_hrt_bw(mtk_crtc, channel_hrt[i], i);
	}

	if (priv->data->update_channel_hrt_write) {
		unsigned int channel_hrt_write[BW_CHANNEL_NR] = {0};

		priv->data->update_channel_hrt_write(mtk_crtc, bw, channel_hrt_write);
		DDPINFO("%s channel write[%u][%u][%u][%u]\n", __func__,
			channel_hrt_write[0], channel_hrt_write[1], channel_hrt_write[2], channel_hrt_write[3]);
		for (i = 0; i < BW_CHANNEL_NR; i++)
			mtk_disp_set_channel_hrt_write_bw(mtk_crtc, channel_hrt_write[i], i);
	}

	if (priv->data->respective_ostdl) {
		bw_base = mtk_drm_primary_frame_bw(crtc);
		mtk_disp_set_module_hrt(mtk_crtc, bw_base, NULL, PMQOS_SET_HRT_BW);
	}
}

void mtk_disp_hrt_repaint_blocking(const unsigned int hrt_idx)
{
	int i, ret;
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(dev_crtc);

	drm_trigger_repaint(DRM_REPAINT_FOR_IDLE, dev_crtc->dev);
	for (i = 0; i < 5; ++i) {
		ret = wait_event_timeout(
			mtk_crtc->qos_ctx->hrt_cond_wq,
			atomic_read(&mtk_crtc->qos_ctx->hrt_cond_sig),
			HZ / 5);
		if (ret == 0)
			DDPINFO("wait repaint timeout %d\n", i);
		atomic_set(&mtk_crtc->qos_ctx->hrt_cond_sig, 0);
		if (atomic_read(&mtk_crtc->qos_ctx->last_hrt_idx) >= hrt_idx)
			break;
	}
}

/* force report all display's mmqos BW include SRT & HRT */
void mtk_disp_mmqos_bw_repaint(struct mtk_drm_private *priv);
void mtk_disp_mmqos_bw_repaint(struct mtk_drm_private *priv)
{
	struct drm_crtc *crtc;
	struct mtk_drm_crtc *mtk_crtc;
	struct mtk_ddp_comp *comp;
	unsigned int i, j, k, c, tmp = 1, flag = DISP_BW_FORCE_UPDATE;
	int ret = 0;
	bool is_hrt;

	if (priv->data->respective_ostdl)
		return;

	for (c = 0 ; c < MAX_CRTC ; ++c) {
		crtc = priv->crtc[c];
		if (crtc == NULL)
			continue;
		mtk_crtc = to_mtk_crtc(crtc);

		DDP_MUTEX_LOCK_NESTED(&mtk_crtc->lock, c, __func__, __LINE__);

		if (!(mtk_crtc->enabled)) {
			DDP_MUTEX_UNLOCK_NESTED(&mtk_crtc->lock, c, __func__, __LINE__);
			continue;
		}

		for (k = 0; k < DDP_PATH_NR; k++) {
			is_hrt = (mtk_crtc->ddp_mode < DDP_MODE_NR) ?
				mtk_crtc->ddp_ctx[mtk_crtc->ddp_mode].req_hrt[k] : false;
			tmp = mtk_drm_primary_frame_bw(crtc);
			for_each_comp_in_crtc_target_path(comp, mtk_crtc, j, k) {
				//report SRT BW
				ret |= mtk_ddp_comp_io_cmd(comp, NULL, PMQOS_UPDATE_BW,
						&flag);
				//report HRT BW if path is HRT
				if (is_hrt)
					ret |= mtk_ddp_comp_io_cmd(comp, NULL, PMQOS_SET_HRT_BW,
							&tmp);
			}
			if (!mtk_crtc->is_dual_pipe)
				continue;
			for_each_comp_in_dual_pipe(comp, mtk_crtc, j, i) {
				//report SRT BW
				ret |= mtk_ddp_comp_io_cmd(comp, NULL, PMQOS_UPDATE_BW,
						&flag);
				//report HRT BW if path is HRT
				if (is_hrt)
					ret |= mtk_ddp_comp_io_cmd(comp, NULL, PMQOS_SET_HRT_BW,
							&tmp);
			}
		}

		DDP_MUTEX_UNLOCK_NESTED(&mtk_crtc->lock, c, __func__, __LINE__);
	}
}

static void mtk_disp_insert_ssc_larb(int subcomm, int larb)
{
	struct larb_ssc_entry *entry;

	entry = kmalloc(sizeof(*entry), GFP_KERNEL);
	if (!entry)
		return;

	entry->larb = larb;
	entry->subcomm = subcomm;
	// (key, value) is (larb, subcom)
	hash_add(larb_ssc_table, &entry->node, larb);
}

static void mtk_drm_larb_ssc_ch_deinit(void)
{
	struct larb_ssc_entry *entry;
	struct hlist_node *temp;
	unsigned int i;

	hash_for_each_safe(larb_ssc_table, i, temp, entry, node) {
		hash_del(&entry->node);
		kfree(entry);
	}
	ssc_cnt = 0;
	kfree(ssc_ch);
	ssc_ch = NULL;
}

int mtk_drm_larb_ssc_ch_init(struct device *dev)
{
	struct device_node *node = dev->of_node;
	int count, ret = 0, i;
	u32 *values = NULL;

	// load subcom-larb mapping from dts
	count = of_property_count_u32_elems(node, "ssc-larb");
	if (count < 0) {
		DDPPR_ERR("%s no ssc-larb property\n", __func__);
		ret = -1;
		goto deinit_larb_ssc_ch;
	}
	values = kzalloc(sizeof(u32) * count, GFP_KERNEL);
	if (!values) {
		ret = -ENOMEM;
		goto deinit_larb_ssc_ch;
	}
	ret = of_property_read_u32_array(node, "ssc-larb", values, count);
	if (ret) {
		DDPPR_ERR("%s ssc-larb read fail ret:%d\n", __func__, ret);
		goto deinit_larb_ssc_ch;
	}

	// pair fmt: <ssc larb>
	count >>= 1;
	for (i = 0; i < count; i++)
		mtk_disp_insert_ssc_larb(values[i*2], values[i*2 + 1]);
	kfree(values);
	values = NULL;

	// load subcom-channel mapping from dts
	ssc_cnt = of_property_count_u32_elems(node, "ssc-ch");
	if (ssc_cnt < 0) {
		DDPPR_ERR("%s no ssc-ch property\n", __func__);
		ret = -1;
		goto deinit_larb_ssc_ch;
	}
	ssc_ch = kzalloc(sizeof(u32) * ssc_cnt, GFP_KERNEL);
	if (!ssc_ch) {
		ret = -ENOMEM;
		goto deinit_larb_ssc_ch;
	}
	ret = of_property_read_u32_array(node, "ssc-ch", ssc_ch, ssc_cnt);
	if (ret) {
		DDPPR_ERR("%s ssc-ch read fail ret:%d\n", __func__, ret);
		goto deinit_larb_ssc_ch;
	}

	return ret;

deinit_larb_ssc_ch:
	kfree(values);
	mtk_drm_larb_ssc_ch_deinit();
	return ret;
}

int mtk_disp_hrt_cond_change_cb(struct notifier_block *nb, unsigned long value,
				void *v);
int mtk_disp_hrt_cond_change_cb(struct notifier_block *nb, unsigned long value,
				void *v)
{
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(dev_crtc);
	unsigned int hrt_idx;

	if (!atomic_read(&mtk_crtc->consider_cam_thro)) {
		DDPMSG("%s no need reduce layer\n", __func__);
		return 0;
	}
	DDP_MUTEX_LOCK(&mtk_crtc->lock, __func__, __LINE__);

	/* No need to repaint when display suspend */
	if (!mtk_crtc->enabled) {
		DDP_MUTEX_UNLOCK(&mtk_crtc->lock, __func__, __LINE__);

		return 0;
	}

	switch (value) {
	case BW_THROTTLE_START: /* CAM on */
		DDPMSG("DISP BW Throttle start\n");
		/* TODO: concider memory session */
		DDPINFO("CAM trigger repaint\n");
		hrt_idx = _layering_rule_get_hrt_idx(drm_crtc_index(dev_crtc));
		hrt_idx++;
		DDP_MUTEX_UNLOCK(&mtk_crtc->lock, __func__, __LINE__);
		mtk_disp_hrt_repaint_blocking(hrt_idx);
		mtk_disp_mmqos_bw_repaint(dev_crtc->dev->dev_private);
		DDP_MUTEX_LOCK(&mtk_crtc->lock, __func__, __LINE__);
		break;
	case BW_THROTTLE_END: /* CAM off */
		DDPMSG("DISP BW Throttle end\n");
		/* TODO: switch DC */
		DDP_MUTEX_UNLOCK(&mtk_crtc->lock, __func__, __LINE__);

		/* bw repaint might hold all crtc's mutex, need unlock current mutex first */
		mtk_disp_mmqos_bw_repaint(dev_crtc->dev->dev_private);

		DDP_MUTEX_LOCK(&mtk_crtc->lock, __func__, __LINE__);
		break;
	default:
		break;
	}

	DDP_MUTEX_UNLOCK(&mtk_crtc->lock, __func__, __LINE__);

	return 0;
}

struct notifier_block pmqos_hrt_notifier = {
	.notifier_call = mtk_disp_hrt_cond_change_cb,
};

int mtk_disp_hrt_bw_dbg(void)
{
	mtk_disp_hrt_cond_change_cb(NULL, BW_THROTTLE_START, NULL);

	return 0;
}

int mtk_disp_hrt_cond_init(struct drm_crtc *crtc)
{
	struct mtk_drm_crtc *mtk_crtc;
	struct mtk_drm_private *priv;
	unsigned int i;

	dev_crtc = crtc;
	mtk_crtc = to_mtk_crtc(dev_crtc);

	if (IS_ERR_OR_NULL(mtk_crtc)) {
		DDPPR_ERR("%s:mtk_crtc is NULL\n", __func__);
		return -EINVAL;
	}

	priv = mtk_crtc->base.dev->dev_private;

	mtk_crtc->qos_ctx = vmalloc(sizeof(struct mtk_drm_qos_ctx));
	if (mtk_crtc->qos_ctx == NULL) {
		DDPPR_ERR("%s:allocate qos_ctx failed\n", __func__);
		return -ENOMEM;
	}
	atomic_set(&mtk_crtc->qos_ctx->last_hrt_idx, 0);
	mtk_crtc->qos_ctx->last_hrt_req = 0;
	mtk_crtc->qos_ctx->last_mmclk_req_idx = 0;
	mtk_crtc->qos_ctx->last_larb_hrt_req = 0;
	for (i = 0; i < BW_CHANNEL_NR ; i++) {
		mtk_crtc->qos_ctx->last_channel_req[i] = 0;
		mtk_crtc->qos_ctx->last_channel_write_req[i] = 0;
	}

	if (drm_crtc_index(crtc) == 0 && mtk_drm_helper_get_opt(priv->helper_opt,
			MTK_DRM_OPT_MMQOS_SUPPORT))
		mtk_mmqos_register_bw_throttle_notifier(&pmqos_hrt_notifier);

	return 0;
}

static int mtk_drm_mminfra_level_init(struct device *dev)
{
	unsigned int *mminfra_bw_table = NULL;
	int i = 0, count;
	struct dev_pm_opp *opp;
	unsigned long freq = 0;
	int ret;

	ret = dev_pm_opp_of_add_table(dev);
	if (ret) {
		DDPPR_ERR("%s: dev_pm_opp_of_add_table fail ret:%d\n", __func__, ret);
		return ret;
	}

	count = dev_pm_opp_get_opp_count(dev);
	if (count <= 0) {
		DDPPR_ERR("%s: dev_pm_opp_get_opp_count fail count:%d\n", __func__, count);
		ret = count ? count : -ENODEV;
		goto remove_table;
	}

	mminfra_bw_table = devm_kcalloc(dev, count, sizeof(unsigned int), GFP_KERNEL);
	if (!mminfra_bw_table) {
		ret = -ENOMEM;
		g_bottom->mminfra_bw_table = 0;
		goto remove_table;
	}

	while (!IS_ERR(opp = dev_pm_opp_find_freq_ceil(dev, &freq))) {
		mminfra_bw_table[i] = (freq / 1000000) * 16 * 70 / 100;
		DDPMSG("%s: [%d] freq:%u, bw:%u\n",
			__func__, i, freq / 1000000, mminfra_bw_table[i]);
		freq++;
		i++;
		dev_pm_opp_put(opp);
	}

	g_bottom->mminfra_bw_count = count;
	g_bottom->mminfra_bw_table = mminfra_bw_table;

	return 0;

remove_table:
	dev_pm_opp_of_remove_table(dev);
	return ret;
}

static int mtk_drm_white_list_init(struct device *dev)
{
	struct disp_white_scen_data *white_list = NULL;
	struct device_node *np = dev->of_node;
	int num = 0, i, unit;
	int ret = 0;

	if (IS_ERR_OR_NULL(dev))
		return -EINVAL;

	num = of_property_count_elems_of_size(np, "disp-white-list",
						sizeof(unsigned int));
	if (num < 0) {
		dev_err(dev, "white list is not found,num:%d\n", num);
		return num;
	}

	if (IS_ERR_OR_NULL(white_list)) {
		white_list = devm_kcalloc(dev, num,
						 sizeof(struct disp_white_scen_data),
						 GFP_KERNEL);
		if (IS_ERR_OR_NULL(white_list))
			return -ENOMEM;
	}

	ret = of_property_read_u32_array(np, "disp-white-list",
					(unsigned int *)white_list, num);
	if (ret < 0) {
		dev_err(dev, "Failed to read white list: %d\n",
			ret);
		devm_kfree(dev, white_list);
		g_bottom->white_list = NULL;
		return ret;
	}

	unit = sizeof(struct disp_white_scen_data) / sizeof(unsigned int);
	g_bottom->white_list_len = div_u64(num, unit);
	g_bottom->white_list = white_list;

	for (i = 0; i < g_bottom->white_list_len; i++) {
		DDPMSG("%s: i:%u, 0x%x, %u, %u\n",
			__func__, i,g_bottom->white_list[i].scen,
			g_bottom->white_list[i].mminfra_level,
			g_bottom->white_list[i].vdisp_level);
	}

	return 0;
}

int mtk_drm_bottom_init(struct device *dev)
{
	int ret = 0;

	if (IS_ERR_OR_NULL(dev))
		return -EINVAL;

	/*init g_bottom*/
	if (IS_ERR_OR_NULL(g_bottom)) {
		g_bottom = kzalloc(sizeof(struct mtk_disp_dvfs_bottom), GFP_KERNEL);
		if (IS_ERR_OR_NULL(g_bottom))
			return -ENOMEM;
	}

	/*init white_list*/
	ret = mtk_drm_white_list_init(dev);
	if (ret < 0)
		goto err_white_list;

	/*init mminfra_bw_table*/
	ret = mtk_drm_mminfra_level_init(dev);
	if (ret < 0)
		goto err_mminfra_table;

	mutex_init(&g_bottom->lock);
	return 0;

err_mminfra_table:
	DDPPR_ERR("%s, failed to init mminfra table, ret:%d\n", __func__, ret);
	g_bottom->mminfra_bw_table = NULL;
	g_bottom->mminfra_bw_count = 0;

err_white_list:
	DDPPR_ERR("%s, failed to init white list, ret:%d\n", __func__, ret);
	if (!IS_ERR_OR_NULL(g_bottom)) {
		if (!IS_ERR_OR_NULL(g_bottom->white_list))
			devm_kfree(dev, g_bottom->white_list);
		g_bottom->white_list = NULL;
		g_bottom->white_list_len = 0;
		kfree(g_bottom);
	}

	return ret;
}

static void mtk_drm_enable_dvfs_bottom(bool enable)
{
	mutex_lock(&g_bottom->lock);
	if (g_bottom->support != enable) {
		g_bottom->support = enable;
		DDPMSG("%s, enable:%d\n",
			__func__, enable);
	}
	mutex_unlock(&g_bottom->lock);
}

void mtk_drm_enable_dvfs_bottom_by_hfr(struct mtk_drm_crtc *mtk_crtc)
{
	struct mtk_panel_params *panel_params = NULL;
	struct mtk_drm_private *priv = NULL;

	if (IS_ERR_OR_NULL(g_bottom) ||
		IS_ERR_OR_NULL(g_bottom->white_list) ||
		IS_ERR_OR_NULL(mtk_crtc))
		return;

	priv = mtk_crtc->base.dev->dev_private;
	if (!priv || !mtk_drm_helper_get_opt(priv->helper_opt,
			MTK_DRM_OPT_WHITE_LIST_SUPPORT))
		return;

	panel_params = mtk_drm_get_lcm_ext_params(&mtk_crtc->base);
	if (panel_params && panel_params->high_frame_rate)
		mtk_drm_enable_dvfs_bottom(true);
	else
		mtk_drm_enable_dvfs_bottom(false);
}

void mtk_drm_enable_dvfs_bottom_by_mode(struct mtk_drm_crtc *mtk_crtc, unsigned int mode_idx)
{
	struct mtk_ddp_comp *output_comp = NULL;
	unsigned int hfr = mode_idx;
	struct mtk_drm_private *priv = NULL;

	if (IS_ERR_OR_NULL(g_bottom) ||
		IS_ERR_OR_NULL(g_bottom->white_list) ||
		IS_ERR_OR_NULL(mtk_crtc))
		return;

	priv = mtk_crtc->base.dev->dev_private;
	if (!priv || !mtk_drm_helper_get_opt(priv->helper_opt,
			MTK_DRM_OPT_WHITE_LIST_SUPPORT))
		return;

	output_comp = mtk_ddp_comp_request_output(mtk_crtc);
	if (IS_ERR_OR_NULL(output_comp))
		return;

	mtk_ddp_comp_io_cmd(output_comp, NULL, DSI_GET_HIGH_FRAME_RATE, &hfr);
	if (hfr)
		mtk_drm_enable_dvfs_bottom(true);
}

static int mtk_drm_get_bottom_id(unsigned int scen)
{
	int id = -1, i, down_id = -1, up_id = -1;
	unsigned int scen_down = 0;
	unsigned int scen_up = BIT(DISP_WHITE_SCN_COUNT) - 1;

	if (IS_ERR_OR_NULL(g_bottom) ||
		IS_ERR_OR_NULL(g_bottom->white_list) || g_bottom->white_list_len == 0)
		return -EINVAL;

	if (scen == 0)
		return -1;
	for (i = 0; i < g_bottom->white_list_len; i++) {
		if (g_bottom->white_list[i].scen == scen) {
			/*get correct level*/
			id = i;
			break;
		}
		if ((g_bottom->white_list[i].scen & scen) == scen &&
			(g_bottom->white_list[i].scen & scen_up) == g_bottom->white_list[i].scen) {
			/*get up level*/
			up_id = i;
			scen_up = g_bottom->white_list[i].scen;
		} else if ((g_bottom->white_list[i].scen & scen) == g_bottom->white_list[i].scen &&
			(g_bottom->white_list[i].scen & scen_down) == scen_down) {
			/*get down level*/
			down_id = i;
			scen_down = g_bottom->white_list[i].scen;
		}
	}
	if (id < 0) {
		if (down_id >= 0) {
			DDPINFO("%s, scen:0x%x force update w/ down_id:%d, scen_down:0x%x\n",
				__func__, scen, down_id, scen_down);
			id = down_id;
		}
	}

	return id;
}

static void mtk_update_mminfra_bottom_level(unsigned int bw)
{
	DDPMSG("%s, update mminfra bottom level:%uMB/s\n",
		__func__, bw);
}

static unsigned int mtk_drm_get_bottom_vdisp_by_id(int id)
{
	unsigned int level = 0;

	if (IS_ERR_OR_NULL(g_bottom) || id < 0 || id >= g_bottom->white_list_len)
		return 0;

	level = g_bottom->white_list[id].vdisp_level;
	DDPDBG("%s,scen:0x%x, id:%u, vdisp_level:%u",
		__func__, g_bottom->disp_scen, id, level);

	return level;
}

static unsigned int mtk_drm_get_bottom_vdisp(bool lock)
{
	unsigned int level = 0;
	int id;

	if (IS_ERR_OR_NULL(g_bottom))
		return 0;

	if (lock)
		mutex_lock(&g_bottom->lock);

	id = mtk_drm_get_bottom_id(g_bottom->disp_scen);
	level = mtk_drm_get_bottom_vdisp_by_id(id);

	if (lock)
		mutex_unlock(&g_bottom->lock);

	return level;
}

static unsigned int mtk_drm_get_bottom_mminfra_by_id(int id)
{
	unsigned int level = 0, bw = 0;

	if (IS_ERR_OR_NULL(g_bottom) || id < 0 || id >= g_bottom->white_list_len)
		return 0;

	if (IS_ERR_OR_NULL(g_bottom->mminfra_bw_table))
		return 0;

	level = g_bottom->white_list[id].mminfra_level;
	if (level >= g_bottom->mminfra_bw_count)
		level = g_bottom->mminfra_bw_count - 1;

	bw = g_bottom->mminfra_bw_table[level];
	DDPDBG("%s,scen:0x%x, id:%u, mminfra_level:%u, bw:%u",
		__func__, g_bottom->disp_scen, id, level, bw);

	return bw;
}

static unsigned int mtk_drm_get_bottom_mminfra(bool lock)
{
	unsigned int bw = 0;
	int id;

	if (IS_ERR_OR_NULL(g_bottom))
		return 0;

	if (lock)
		mutex_lock(&g_bottom->lock);

	id = mtk_drm_get_bottom_id(g_bottom->disp_scen);
	bw = mtk_drm_get_bottom_mminfra_by_id(id);

	if (lock)
		mutex_unlock(&g_bottom->lock);
	return bw;
}

static void mtk_drm_update_dvfs_bottom_func(struct mtk_drm_crtc *mtk_crtc, unsigned int scen_id, bool enable, bool lock)
{
	struct mtk_drm_private *priv = NULL;
	unsigned int scen, mminfra_bw, vdisp_level;
	int id;

	if (IS_ERR_OR_NULL(g_bottom) ||
		IS_ERR_OR_NULL(mtk_crtc) || scen_id >= DISP_WHITE_SCN_COUNT)
		return;

	priv = mtk_crtc->base.dev->dev_private;
	if (!priv || !mtk_drm_helper_get_opt(priv->helper_opt,
			MTK_DRM_OPT_WHITE_LIST_SUPPORT))
		return;

	if (lock)
		mutex_lock(&g_bottom->lock);

	if (!g_bottom->support)
		goto out;

	scen = BIT(scen_id);
	if (enable) {
		scen = scen | g_bottom->disp_scen;
		if (scen_id == DISP_WHITE_SCN_12PHY)
			scen &= ~(BIT(DISP_WHITE_SCN_4PHY) | BIT(DISP_WHITE_SCN_6PHY));
		else if (scen_id == DISP_WHITE_SCN_6PHY)
			scen &= ~(BIT(DISP_WHITE_SCN_4PHY) | BIT(DISP_WHITE_SCN_12PHY));
		else if (scen_id == DISP_WHITE_SCN_4PHY)
			scen &= ~(BIT(DISP_WHITE_SCN_6PHY) | BIT(DISP_WHITE_SCN_12PHY));
	} else {
		scen = g_bottom->disp_scen & ~scen;
		if (scen_id == DISP_WHITE_SCN_4PHY)
			scen &= ~(BIT(DISP_WHITE_SCN_12PHY) | BIT(DISP_WHITE_SCN_6PHY) |
				BIT(DISP_WHITE_SCN_4PHY));
	}

	/*update bottom level*/
	if (g_bottom->disp_scen == scen)
		goto out;

	g_bottom->disp_scen = scen;
	id = mtk_drm_get_bottom_id(g_bottom->disp_scen);
	mminfra_bw = mtk_drm_get_bottom_mminfra_by_id(id);
	vdisp_level = mtk_drm_get_bottom_vdisp_by_id(id);

	DRM_MMP_MARK(dvfs_bottom, scen_id | 0xcf90000, g_bottom->disp_scen);
	DDPINFO("%s, scen_id:%u en:%d scen_mask:0x%x,bottom_id:%d mminfra:%u->%u, vdisp:%u->%u, fence:%u\n",
		__func__, scen_id, enable, g_bottom->disp_scen, id,
		g_bottom->mminfra_bottom, mminfra_bw, g_bottom->vdisp_bottom,
		vdisp_level, g_bottom->fence);

	g_bottom->vdisp_bottom = vdisp_level;
	g_bottom->mminfra_bottom = mminfra_bw;

out:
	if (lock)
		mutex_unlock(&g_bottom->lock);
}

void mtk_drm_update_dvfs_bottom(struct mtk_drm_crtc *mtk_crtc, unsigned int scen_id, bool enable)
{
	mtk_drm_update_dvfs_bottom_func(mtk_crtc, scen_id, enable, true);
}

unsigned int mtk_drm_get_dvfs_bottom(struct mtk_drm_crtc *mtk_crtc)
{
	struct mtk_drm_private *priv = NULL;
	unsigned int fence = 0;
	bool active = false;

	if (IS_ERR_OR_NULL(mtk_crtc) ||
		IS_ERR_OR_NULL(g_bottom))
		return 0;

	priv = mtk_crtc->base.dev->dev_private;
	if (!priv || !mtk_drm_helper_get_opt(priv->helper_opt,
			MTK_DRM_OPT_WHITE_LIST_SUPPORT))
		return 0;

	mutex_lock(&g_bottom->lock);
	if (!g_bottom->support || g_bottom->disp_scen == 0) {
		mutex_unlock(&g_bottom->lock);
		return 0;
	}

	if ((unsigned int)g_bottom->fence == U32_MAX)
		g_bottom->fence = 1;
	else
		g_bottom->fence++;

	if (g_bottom->disp_scen & BIT(DISP_WHITE_SCN_AP_SWITCH)) {
		g_bottom->ap_switch_fence = g_bottom->fence;
		active = true;
	}

	DRM_MMP_EVENT_START(dvfs_bottom, g_bottom->vdisp_bottom |
				(g_bottom->mminfra_bottom << 16), g_bottom->fence);

	/*report vdisp bottom*/
	if (vdisp_opp >= 0 && vdisp_opp < g_bottom->vdisp_bottom) {
		mtk_vidle_dvfs_set(g_bottom->vdisp_bottom);
		active = true;
	}

	/*report mminfra bottom*/
	if (g_bottom->mminfra_bottom > 0) {
		if (priv->data->update_channel_hrt) {
			mtk_vidle_channel_bw_set(g_bottom->mminfra_bottom, MTK_SRAM_READ_HRT_CHANNEL_ID);
			mtk_vidle_dvfs_trigger(__func__);
		} else
			mtk_update_mminfra_bottom_level(g_bottom->mminfra_bottom);
		active = true;
	}

	DDPINFO("%s, bottom fence:%u ap_switch:%u scen:0x%x vdisp:(%u,%u) mminfra:%uMB/s\n",
		__func__, g_bottom->fence, g_bottom->ap_switch_fence, g_bottom->disp_scen,
		g_bottom->vdisp_bottom, vdisp_opp, g_bottom->mminfra_bottom);

	/*return fence id for disable bottom, if bottom level > 0, or AP resolution switch*/
	if (active)
		fence = g_bottom->fence;

out:
	mutex_unlock(&g_bottom->lock);

	return fence;
}

void mtk_drm_put_dvfs_bottom(struct mtk_drm_crtc *mtk_crtc, unsigned int fence)
{
	struct mtk_drm_private *priv = NULL;

	if (IS_ERR_OR_NULL(mtk_crtc) ||
		IS_ERR_OR_NULL(g_bottom))
		return;

	priv = mtk_crtc->base.dev->dev_private;
	if (!priv || !mtk_drm_helper_get_opt(priv->helper_opt,
			MTK_DRM_OPT_WHITE_LIST_SUPPORT))
		return;

	mutex_lock(&g_bottom->lock);

	if (fence != g_bottom->fence) {
		DDPMSG("ignore timeout fence:%u, current fence:%u\n",
			fence, g_bottom->fence);
		goto out;
	}

	/*clear vdisp bottom*/
	mtk_vidle_dvfs_set(vdisp_opp);

	/*clear mminfra bottom*/
	if (priv->data->update_channel_hrt) {
		mtk_vidle_channel_bw_set(0, MTK_SRAM_READ_HRT_CHANNEL_ID);
		mtk_vidle_dvfs_trigger(__func__);
	} else
		mtk_update_mminfra_bottom_level(0);

	DRM_MMP_EVENT_END(dvfs_bottom, g_bottom->disp_scen, g_bottom->fence);

	DDPINFO("%s, bottom fence:%u ap_switch:%u scen:0x%x vdisp:(0,%u) mminfra:0MB/s\n",
		__func__, fence, g_bottom->ap_switch_fence, g_bottom->disp_scen, vdisp_opp);

out:
	mutex_unlock(&g_bottom->lock);
}

void mtk_drm_clear_ap_switch_scen(struct mtk_drm_crtc *mtk_crtc, unsigned int fence)
{
	struct mtk_drm_private *priv = NULL;

	if (IS_ERR_OR_NULL(mtk_crtc) ||
		IS_ERR_OR_NULL(g_bottom))
		return;

	priv = mtk_crtc->base.dev->dev_private;
	if (!priv || !mtk_drm_helper_get_opt(priv->helper_opt,
			MTK_DRM_OPT_WHITE_LIST_SUPPORT))
		return;

	mutex_lock(&g_bottom->lock);

	/*disable ap resoluton switch scen*/
	if (g_bottom->ap_switch_fence == fence) {
		DDPINFO("%s: clear ap switch fence:%u, scen:0x%x\n",
			__func__, g_bottom->ap_switch_fence, g_bottom->disp_scen);
		mtk_drm_update_dvfs_bottom_func(mtk_crtc, DISP_WHITE_SCN_AP_SWITCH, false, false);
		g_bottom->ap_switch_fence = 0;
	}
	mutex_unlock(&g_bottom->lock);
}

static void mtk_drm_mmdvfs_get_avail_freq(struct device *dev)
{
	int i = 0;
	struct dev_pm_opp *opp;
	unsigned long freq;
	int ret;

	step_size = dev_pm_opp_get_opp_count(dev);
	if (step_size == 0) {
		DDPPR_ERR("%s failed, opp table count == 0\n", __func__);
		return;
	}

	g_freq_steps = kcalloc(step_size, sizeof(unsigned long), GFP_KERNEL);
	freq = 0;
	//idx 0 is lowest freq, index (step_size-1) is highest freq
	while (!IS_ERR(opp = dev_pm_opp_find_freq_ceil(dev, &freq))) {
		g_freq_steps[i] = freq;
		freq++;
		i++;
		dev_pm_opp_put(opp);
	}

	ret = of_property_read_u32(dev->of_node, "lp-mmclk-freq", &lp_freq);
	DDPINFO("%s lp_freq = %d\n", __func__, lp_freq);
}

void mtk_drm_mmdvfs_init(struct device *dev)
{
	struct device_node *node = dev->of_node;
	struct mtk_drm_private *priv = dev_get_drvdata(dev);
	int ret = 0;
	u32 opp_tbl_num = 0;

	opp_tbl_num = of_count_phandle_with_args(dev->of_node, "operating-points-v2", NULL);
	if ((opp_tbl_num > 1) && priv) {
		dev_pm_opp_of_add_table_indexed(dev, priv->sw_ver);
		DDPMSG("select sw_ver %u table\n", priv->sw_ver);
	} else
		dev_pm_opp_of_add_table(dev);
	mtk_drm_mmdvfs_get_avail_freq(dev);

	/* support DPC and VDISP */
	ret = of_property_read_u8(node, "vdisp-dvfs-opp", &vdisp_opp);
	if (ret == 0) {
		mm_freq_request = devm_regulator_get_optional(dev, "dis1-shutdown");
		if (mm_freq_request == NULL)
			DDPMSG("%s use vdisp opp(%u)\n", __func__, vdisp_opp);
		else if (IS_ERR(mm_freq_request))
			mm_freq_request = NULL;
		else
			DDPMSG("%s use vdisp but regulator flow\n", __func__);
		return;
	}

	/* MMDVFS V2 */
	DDPINFO("%s, try to use MMDVFS V2\n", __func__);
	mm_freq_request = devm_regulator_get_optional(dev, "mmdvfs-dvfsrc-vcore");
	if (IS_ERR_OR_NULL(mm_freq_request))
		DDPPR_ERR("%s, get mmdvfs-dvfsrc-vcore failed\n", __func__);
}

unsigned int mtk_drm_get_mmclk_step_size(void)
{
	return step_size;
}

void mtk_drm_set_mmclk(struct drm_crtc *crtc, int level, bool lp_mode,
			const char *caller)
{
	struct dev_pm_opp *opp;
	unsigned long freq;
	int volt, ret, idx, i;
	int final_lp_mode = true;
	int final_level = -1;
	int cnt = 0;
	struct mtk_drm_crtc *mtk_crtc = to_mtk_crtc(crtc);
	struct mtk_ddp_comp *output_comp;

	idx = drm_crtc_index(crtc);

	if (IS_ERR_OR_NULL(mtk_crtc)) {
		DDPPR_ERR("%s invalid mtk_crtc\n", __func__);
		return;
	}

	/* memory session do not use */
	output_comp = mtk_ddp_comp_request_output(mtk_crtc);
	if (IS_ERR_OR_NULL(output_comp) ||
		mtk_ddp_comp_get_type(output_comp->id) == MTK_DISP_WDMA) {
		DDPINFO("crtc%d not support set mmclk\n", idx);
		return;
	}

	DDPINFO("%s[%d] g_freq_level[idx=%d]: %d, g_freq_lp[idx=%d]: %d\n",
		__func__, __LINE__, idx, level, idx, lp_mode);

	if (level < 0 || level > (step_size - 1))
		level = -1;

	if (level == g_freq_level[idx] && lp_mode == g_freq_lp[idx])
		return;

	g_freq_lp[idx] = lp_mode;
	g_freq_level[idx] = level;

	for (i = 0; i < CRTC_NUM; i++) {
		if (g_freq_level[i] == -1)
			cnt++;

		if (g_freq_level[i] != -1 && !g_freq_lp[i])
			final_lp_mode = false;

		if (g_freq_level[i] > final_level)
			final_level = g_freq_level[i];
	}

	if (cnt == CRTC_NUM)
		final_lp_mode = false;

	if (final_level >= 0)
		freq = g_freq_steps[final_level];
	else {
		freq = g_freq_steps[0];
		final_level = 0;
	}

	DDPINFO("%s[%d] final_level(freq=%d, %lu) final_lp_mode:%d\n",
		__func__, __LINE__, final_level, freq, final_lp_mode);

	if ((vdisp_opp != U8_MAX) && (mm_freq_request == NULL)) {
		struct mtk_drm_private *priv = mtk_crtc->base.dev->dev_private;
		unsigned int bottom_level = 0;

		if (final_level >= 0)
			vdisp_opp = final_level;

		if (idx != 0 && priv && mtk_drm_helper_get_opt(priv->helper_opt,
				MTK_DRM_OPT_WHITE_LIST_SUPPORT) && g_bottom) {
			mutex_lock(&g_bottom->lock);
			bottom_level = mtk_drm_get_bottom_vdisp(false);
			mtk_vidle_dvfs_set(vdisp_opp > bottom_level ?
					vdisp_opp : bottom_level);
			DDPINFO("%s, vdisp_opp:%u, bottom:%u\n",
				__func__, vdisp_opp, bottom_level);
			mutex_unlock(&g_bottom->lock);
		} else
			mtk_vidle_dvfs_set(vdisp_opp);
		return;
	}

	if (mm_freq_request) {
		if (vdisp_opp == U8_MAX) /* not support for vdisp platform */
			mmdvfs_set_lp_mode(final_lp_mode);

		opp = dev_pm_opp_find_freq_ceil(crtc->dev->dev, &freq);
		volt = dev_pm_opp_get_voltage(opp);
		dev_pm_opp_put(opp);
		ret = regulator_set_voltage(mm_freq_request, volt, INT_MAX);
		if (ret)
			DDPPR_ERR("%s:regulator_set_voltage fail\n", __func__);
	}
}

void mtk_drm_set_mmclk_by_pixclk(struct drm_crtc *crtc,
	unsigned int pixclk, const char *caller)
{
	int i;
	unsigned long freq = pixclk * 1000000;

	if (!g_freq_steps) {
		DDPPR_ERR("failed, g_freq_steps is not initialized\n");
		return;
	}

	g_freq = freq;

	if (freq > g_freq_steps[step_size - 1]) {
		DDPPR_ERR("%s:pixleclk (%lu) is to big for mmclk (%lu)\n",
			caller, freq, g_freq_steps[step_size - 1]);
		mtk_drm_set_mmclk(crtc, step_size - 1, false, caller);
		return;
	}
	if (!freq) {
		mtk_drm_set_mmclk(crtc, -1, false, caller);
		return;
	}
	for (i = step_size - 2 ; i >= 0; i--) {
		if (freq > g_freq_steps[i]) {
			mtk_drm_set_mmclk(crtc, i + 1, false, caller);
			break;
		}
		if (i == 0) {
			if (!lp_freq || (lp_freq && (freq > lp_freq)))
				mtk_drm_set_mmclk(crtc, 0, false, caller);
			else
				mtk_drm_set_mmclk(crtc, 0, true, caller);
		}
	}
}

unsigned long mtk_drm_get_freq(struct drm_crtc *crtc, const char *caller)
{
	return g_freq;
}

unsigned long mtk_drm_get_mmclk(struct drm_crtc *crtc, const char *caller)
{
	int idx;
	unsigned long freq;

	if (!crtc || !g_freq_steps)
		return 0;

	idx = drm_crtc_index(crtc);

	if (g_freq_level[idx] >= 0)
		freq = g_freq_steps[g_freq_level[idx]];
	else
		freq = g_freq_steps[0];

	DDPINFO("%s[%d]g_freq_level[idx=%d]: %d (freq=%lu)\n",
		__func__, __LINE__, idx, g_freq_level[idx], freq);

	return freq;
}

void mtk_drm_check_mmclk(void)
{
	u8 level = mtk_vidle_check_pll();

	if (level)
		vdisp_func.set_clk(g_freq_steps[level]);
}
