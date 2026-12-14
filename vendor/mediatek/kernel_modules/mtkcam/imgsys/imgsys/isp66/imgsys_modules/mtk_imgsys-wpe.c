// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2020 MediaTek Inc.
 *
 * Author: Floria Huang <floria.huang@mediatek.com>
 *
 */

#include <linux/device.h>
#include <linux/of_address.h>
#include <linux/pm_runtime.h>
#include <linux/remoteproc.h>
#include <linux/version.h>
#include <smi.h>

// GCE header
#include <linux/soc/mediatek/mtk-cmdq-ext.h>

#include "iommu_debug.h"
// #ifdef WPE_TF_DUMP_7SP_1
// #include <dt-bindings/memory/mt6897-larb-port.h>
// #endif

// #define M4U_PORT_DUMMY_EIS  (0)
// #define M4U_PORT_DUMMY_TNR  (1)
// #define M4U_PORT_DUMMY_LITE (2)

#include "mtk_imgsys-wpe.h"
#include "mtk-hcp.h"
#include "mtk_imgsys-v4l2-debug.h"
#include "../../cmdq/isp66/mtk_imgsys-cmdq-qof.h"

/*
 * for 6995
 * WPE_EIS: 0x34220000 ~ 0x34222000
 * WPE_TNR: 0x34530000 ~ 0x34532000
 * WPE_LITE: 0x34620000 ~ 0x34622000
 * for 6953
 * WPE_EIS: 0x15220000 ~ 0x15222000
 * WPE_TNR: 0x15530000 ~ 0x15532000
 * WPE_LITE: 0x15620000 ~ 0x15622000
 */
/* The number of all WPE type (WPE_EIS, WPE_TNR, WPE_LITE) */
#define WPE_HW_NUM        3

// wpe base address in different platform
unsigned int g_wpe_base;
#define WPE_A_BASE        (0x34220000)  /* imgsys_dev->dev_ver is 0, for 6995 */
#define WPE_A_BASE_P      (0x15220000)  /* imgsys_dev->dev_ver is 1, for 6953 */

// wpe base address offset in different WPE type {WPE_EIS, WPE_TNR, WPE_LITE}
const unsigned int *g_mtk_imgsys_wpe_base_ofst;
/* imgsys_dev->dev_ver is 0, for 6995 */
const unsigned int mtk_imgsys_wpe_base_ofst[WPE_HW_NUM] = {0x0, 0x310000, 0x400000};
/* imgsys_dev->dev_ver is 1, for xxxx */
const unsigned int mtk_imgsys_wpe_base_ofst_1[WPE_HW_NUM] = {0x0, 0x310000, 0x400000};

// wpe type supported in different platform
const bool *g_wpe_hw_support;
const bool wpe_hw_support[WPE_HW_NUM] = {true, true, true};  /* imgsys_dev->dev_ver is 0, for 6995 */
const bool wpe_hw_support_1[WPE_HW_NUM] = {true, true, true};  /* imgsys_dev->dev_ver is 1, for xxxx */

const unsigned int mtk_imgsys_wpe_reg_size[WPE_HW_NUM] = {0x1200, 0x1200, 0x1200};

//CTL_MOD_EN
#define PQDIP_DL  0x40    // WPE_TOP_MDPCROP_EN (6,6)
#define DIP_DL    0x80    // WPE_TOP_ISPCROP_EN (7,7)
#define TRAW_DL   0x1000  // WPE_TOP_TILERAW_CROP_EN: (12,12)
#define DECOMP_EN 0x400   // WPE_TOP_DECOMP_EN (10,10)

// register ofst
#define WPE_REG_DBG_SET     (0x3C)  // WPE_E1A_WPE_TOP_CTL_DBG_SET
#define WPE_REG_DBG_PORT    (0x40)  // WPE_E1A_WPE_TOP_CTL_DBG_PORT
#define WPE_REG_DMA_DBG_SET     (0xEA8) // WPE_DMATOP_E1A_WPE_DMATOP_DMA_DBG_SEL
#define WPE_REG_DMA_DBG_PORT    (0xEB0)  // WPE_DMATOP_E1A_WPE_DMATOP_DMA_DBG_PORT
#define WPE_REG_PSP_DBG_SET     (0x5A4) // WPE_PSP_E1A_WPE_PSP_MERGE_CTL2
#define WPE_REG_PSP_DBG_PORT    (0x5A8)  // WPE_PSP_E1A_WPE_PSP_MERGE_CTL3
#define WPE_REG_CQ_THR0_CTL (0xC48)  // DIPCQ_E1A_DIPCQ_CQ_THR0_CTL
#define WPE_REG_CQ_THR1_CTL (0xC58)  // DIPCQ_E1A_DIPCQ_CQ_THR1_CTL
#define WPE_REG_DEC_CTL1    (0xFC0)  // WPE_DEC_E1A_WPE_DEC_DEC_CTL1

const struct mtk_imgsys_init_array
			mtk_imgsys_wpe_init_ary[] = {
	{0x0014, 0x80000000}, /* WPE_TOP_CTL_INT_EN, en w-clr */
	{0x001C, 0xFFFFFFFF}, /* WPE_TOP_CTL_INT_STATUSX, w-clr */
	{0x0028, 0x00000001}, /* WPE_TOP_CTL_DDREN_SW_CTL */
	{0x00C8, 0x80000000}, /* WPE_TOP_CQ_IRQ_EN, en w-clr */
	{0x00D8, 0xFFFFFFFF}, /* WPE_TOP_CQ_IRQ_STX, w-clr */
	{0x00E0, 0xFFFFFFFF}, /* WPE_TOP_CQ_IRQ_STX2, w-clr */
	{0x00E8, 0xFFFFFFFF}, /* WPE_TOP_CQ_IRQ_STX3, w-clr */
	{0x0118, 0x080A0A82}, /* WPE_TOP_STG_CTL */
	{0x011C, 0x00002001}, /* WPE_TOP_STG_CTL_RANGE_UD */
	{0x0120, 0x00010010}, /* WPE_TOP_STG_CTL_RANGE_LR */
	// {0x0124, 0x00010010}, /* WPE_TOP_STG_CTL_RANGE_LR */

	// Disable WPE DCE
	{0x004C, 0xFFFFFFFF}, /* WPE_TOP_CTL_WPE_DCM_DIS */
	{0x0050, 0xFFFFFFFF}, /* WPE_TOP_CTL_DMA_DCM_DIS */
	{0x00B8, 0xFFFFFFFF}, /* WPE_TOP_CTL_WPE_DCM_DIS2 */
	{0x00BC, 0xFFFFFFFF}, /* WPE_TOP_CTL_DMA_DCM_DIS2 */
	{0x0FC4, 0x0000003F}, /* WPE_DEC_DEC_CTL2 */

	// {0x04A0, 0x10000040}, /* SVECI_CON, fifo size 0x40 */
	// {0x04A4, 0x10400040}, /* SVECI_CON2, set pre-ultra */
	// {0x04A8, 0x00400040}, /* SVECI_CON3, disable ultra */
	// {0x0660, 0x10000040}, /* VECI_CON, fifo size 0x40 */
	// {0x0664, 0x10400040}, /* VECI_CON2, set pre-ultra */
	// {0x0668, 0x00400040}, /* VECI_CON3, disable ultra */
	// {0x06E0, 0x10000040}, /* VEC2I_CON, fifo size 0x40 */
	// {0x06E4, 0x10400040}, /* VEC2I_CON2, set pre-ultra */
	// {0x06E8, 0x00400040}, /* VEC2I_CON3, disable ultra */
	// {0x0760, 0x10000040}, /* SVEC2I_CON, fifo size 0x40 */
	// {0x0764, 0x10400040}, /* SVEC2I_CON2, set pre-ultra */
	// {0x0768, 0x00400040}, /* SVEC2I_CON3, disable ultra */
	// {0x0B44, 0x00000002}, /* WPE_CACHE_RWCTL_CTL */
	// {0x0B88, 0x00400040}, /* WPE_CACHE_CACHI_CON2_0 */
	// {0x0B8C, 0x00400040}, /* WPE_CACHE_CACHI_CON3_0 */
	// {0x07E0, 0x10000040}, /* WPEO_CON, fifo size 0x40 */
	// {0x07E4, 0x10400040}, /* WPEO_CON2, set pre-ultra */
	// {0x07E8, 0x00400040}, /* WPEO_CON3, disable ultra */
	// {0x08A0, 0x10000040}, /* WPEO2_CON, fifo size 0x40 */
	// {0x08A4, 0x10400040}, /* WPEO2_CON2, set pre-ultra */
	// {0x08A8, 0x00400040}, /* WPEO2_CON3, disable ultra */
	// {0x0960, 0x10000040}, /* MSKO_CON, fifo size 0x40 */
	// {0x0964, 0x10400040}, /* MSKO_CON2, set pre-ultra */
	// {0x0968, 0x00400040}, /* MSKO_CON3, disable ultra */
	// {0x0A80, 0x00000000}, /* WPE_STG_EN_CTRL */
	// {0x0EA0, 0x80000000}, /* WPE_DMA_DMA_ERR_CTRL */
};
#define WPE_INIT_ARRAY_COUNT  ARRAY_SIZE(mtk_imgsys_wpe_init_ary)

struct imgsys_reg_range {
	uint32_t str;
	uint32_t end;
};

// Need to align with userspace's wpe_hw.h
union wpe_cq_cmd_desc_t {
	struct {
		// 1st word
		uint32_t reg_offset_address : 24;  // apb initial address
		uint32_t dummy_0 : 6;  // all zeros
		uint32_t code : 2;  // descriptor code, 0x0: pab, 0x1: null, 0x3: end_marker

		// 2nd word
		uint32_t dram_addr_lsb : 32;  // dram lsb address

		// 3rd word
		uint32_t dram_addr_msb : 4;  // dram msb address
		uint32_t dummy_1 : 12;  // all zeros
		uint32_t reg_count : 14;  // register count
		uint32_t dummy_2 : 2;  // all zeros
	};
	uint32_t raw[3];
};

void __iomem *gWpeRegBA[WPE_HW_NUM] = {0L};
static void __iomem *gVcoreRegBA;

int imgsys_wpe_tfault_callback(int port,
	dma_addr_t mva, void *data)
{
	void __iomem *wpeRegBA = 0L;
	unsigned int larb = 0;
	unsigned int engine = 0;
	int ret = 0;
	bool is_qof_wpe1_eis = false;
	bool is_qof_wpe3_lite = false;
	unsigned int ofst_idx;
	int i;

	pr_debug("%s: +\n", __func__);
	/* port: [10:5] larb / larb11: wpe_eis; larb48: wpe_tnr; larb49: wpe_lite */
	larb = ((port>>5) & 0x3F);

	pr_info("%s: iommu port:0x%x, larb:%d, idx:%d, addr:0x%08lx, +\n", __func__,
		port, larb, (port & 0x1F), (unsigned long)mva);

	/* iomap registers */
	engine = (larb == 11) ? REG_MAP_E_WPE_EIS : ((larb == 48) ? REG_MAP_E_WPE_TNR : REG_MAP_E_WPE_LITE);
	ofst_idx = engine - REG_MAP_E_WPE_EIS;
	wpeRegBA = gWpeRegBA[ofst_idx];
	if (!wpeRegBA) {
		pr_info("%s: WPE_%d, RegBA=0", __func__, port);
		return 1;
	}

	ret = smi_isp_wpe1_eis_tnr_get_if_in_use((void *)&is_qof_wpe1_eis);
	if (ret == -1) {
		pr_info("smi_isp_wpe1_eis_tnr_get_if_in_use = -1. return. stop dump\n");
		return 1;
	}

	ret = smi_isp_wpe2_lite_get_if_in_use((void *)&is_qof_wpe3_lite);
	if (ret == -1) {
		smi_isp_wpe1_eis_tnr_put((void *)&is_qof_wpe1_eis);
		pr_info("smi_isp_wpe2_lite_get_if_in_use = -1. return. stop dump\n");
		return 1;
	}
	pr_info("%s: ==== Dump WPE_%d, TF port: 0x%x =====",
		__func__, ofst_idx, port);

	// Dump all wpe register
	for (i = 0; i < mtk_imgsys_wpe_reg_size[ofst_idx]; i += 0x10) {
		pr_info("%s: [0x%08X] 0x%08X 0x%08X 0x%08X 0x%08X", __func__,
			(unsigned int)(g_wpe_base + g_mtk_imgsys_wpe_base_ofst[ofst_idx] + i),
			(unsigned int)ioread32((void *)(wpeRegBA + i)),
			(unsigned int)ioread32((void *)(wpeRegBA + i + 0x4)),
			(unsigned int)ioread32((void *)(wpeRegBA + i + 0x8)),
			(unsigned int)ioread32((void *)(wpeRegBA + i + 0xC)));
	}

	mtk_smi_dbg_hang_detect("WPE");

	pr_info("[gals_tx dgb addr] 0x34780048 = 0x%08X",
		(unsigned int)ioread32((void *)(gVcoreRegBA + 0x48)));
	pr_info("[gals_tx dgb addr] 0x3478004C = 0x%08X",
		(unsigned int)ioread32((void *)(gVcoreRegBA + 0x4C)));
	pr_info("[gals_tx dgb addr] 0x34780050 = 0x%08X",
		(unsigned int)ioread32((void *)(gVcoreRegBA + 0x50)));
	pr_info("[gals_tx dgb addr] 0x34780054 = 0x%08X",
		(unsigned int)ioread32((void *)(gVcoreRegBA + 0x54)));
	pr_info("[ACK dgb addr] 0x347800C4 = 0x%08X",
		(unsigned int)ioread32((void *)(gVcoreRegBA + 0xC4)));
	pr_info("[ACK dgb addr] 0x347800C8 = 0x%08X",
		(unsigned int)ioread32((void *)(gVcoreRegBA + 0xC8)));
	pr_info("[ACK dgb addr] 0x347800CC = 0x%08X",
		(unsigned int)ioread32((void *)(gVcoreRegBA + 0xCC)));
	smi_isp_wpe1_eis_tnr_put((void *)&is_qof_wpe1_eis);
	smi_isp_wpe2_lite_put((void *)&is_qof_wpe3_lite);

	return 1;
}

void imgsys_wpe_set_initial_value(struct mtk_imgsys_dev *imgsys_dev)
{
	unsigned int hw_idx = 0, ary_idx = 0;

	switch (imgsys_dev->dev_ver) {
	case 1:
		g_mtk_imgsys_wpe_base_ofst = mtk_imgsys_wpe_base_ofst_1;
		g_wpe_base = WPE_A_BASE_P;
		g_wpe_hw_support = wpe_hw_support_1;
		break;
	default:
		g_mtk_imgsys_wpe_base_ofst = mtk_imgsys_wpe_base_ofst;
		g_wpe_base = WPE_A_BASE;
		g_wpe_hw_support = wpe_hw_support;
		break;
	}

	if (imgsys_wpe_9_dbg_enable())
		dev_dbg(imgsys_dev->dev, "%s: +\n", __func__);

	for (hw_idx = REG_MAP_E_WPE_EIS; hw_idx <= REG_MAP_E_WPE_LITE; hw_idx++) {
		/* iomap registers */
		ary_idx = hw_idx - REG_MAP_E_WPE_EIS;
		if (!g_wpe_hw_support[ary_idx])
			continue;

		gWpeRegBA[ary_idx] = of_iomap(imgsys_dev->dev->of_node, hw_idx);
		if (!gWpeRegBA[ary_idx]) {
			dev_info(imgsys_dev->dev,
				"%s: error: unable to iomap wpe_%d registers, devnode(%s).\n",
				__func__, hw_idx, imgsys_dev->dev->of_node->name);
			continue;
		}
	}

	gVcoreRegBA = of_iomap(imgsys_dev->dev->of_node, REG_MAP_E_IMG_VCORE);
	if (!gVcoreRegBA) {
		pr_info("%s:unable to iomap Vcore reg, devnode()\n",
			__func__);
	}
	dev_info(imgsys_dev->dev, "%s: -\n", __func__);
}

void imgsys_wpe_set_hw_initial_value(struct mtk_imgsys_dev *imgsys_dev)
{
	void __iomem *ofset = NULL;
	unsigned int i = 0;
	unsigned int hw_idx = 0, ary_idx = 0;

	if (imgsys_wpe_9_dbg_enable())
		dev_info(imgsys_dev->dev, "%s: +\n", __func__);

	for (hw_idx = REG_MAP_E_WPE_EIS; hw_idx <= REG_MAP_E_WPE_LITE; hw_idx++) {
		/* iomap registers */
		ary_idx = hw_idx - REG_MAP_E_WPE_EIS;
		if (!g_wpe_hw_support[ary_idx])
			continue;
		for (i = 0 ; i < WPE_INIT_ARRAY_COUNT ; i++) {
			ofset = gWpeRegBA[ary_idx] + mtk_imgsys_wpe_init_ary[i].ofset;
			writel(mtk_imgsys_wpe_init_ary[i].val, ofset);
		}
	}

	dev_info(imgsys_dev->dev, "%s: -\n", __func__);
}

bool imgsys_wpe_done_chk(struct mtk_imgsys_dev *imgsys_dev, uint32_t engine)
{
	void __iomem *wpeRegBA = 0L;
	unsigned int hw_idx = 0, ofst_idx;
	unsigned int wpeBase = 0;
	bool ret = true; //true: done
	uint32_t value = 0;
	uint32_t reg_ofst = 0x1c; //WPE_E1A_WPE_TOP_CTL_INT_STATUSX

	if (engine & IMGSYS_HW_FLAG_WPE_EIS)
		hw_idx = (unsigned int) REG_MAP_E_WPE_EIS;
	else if (engine & IMGSYS_HW_FLAG_WPE_TNR)
		hw_idx = (unsigned int) REG_MAP_E_WPE_TNR;
	else
		hw_idx = (unsigned int) REG_MAP_E_WPE_LITE;

	/* iomap registers */
	ofst_idx = hw_idx - (unsigned int) REG_MAP_E_WPE_EIS;
	if (ofst_idx >= WPE_HW_NUM) {
		pr_info("%s: ofst_idx(%d) >= WPE_HW_NUM(%d)",
			__func__, ofst_idx, (uint32_t)WPE_HW_NUM);
		return ret;
	}

	wpeBase = g_wpe_base + g_mtk_imgsys_wpe_base_ofst[ofst_idx];

	wpeRegBA = gWpeRegBA[ofst_idx];
	if (!wpeRegBA) {
		pr_info("%s: WPE_%d, RegBA = 0", __func__, hw_idx);
		return ret;
	}

	value = (uint32_t)ioread32((void *)(wpeRegBA + reg_ofst));

	if (!(value & 0x1)) {
		ret = false;
		pr_info(
		"%s: hw_comb:0x%x, polling WPE done fail!!! [0x%08x] 0x%x",
		__func__, engine,
		(unsigned int)(wpeBase + reg_ofst), value);
	}

	return ret;
}

void imgsys_wpe_updatecq(struct mtk_imgsys_dev *imgsys_dev,
			 struct img_swfrm_info *user_info,
			 struct private_data *priv_data,
			 int req_fd,
			 u64 tuning_iova,
			 unsigned int mode)
{
	const struct mtk_hcp_ops *hcp_ops = mtk_hcp_fetch_ops(imgsys_dev->scp_pdev);
	unsigned int j = 0;
	u64 u_iova_addr = 0;
	struct mtk_imgsys_req_fd_info *fd_info = NULL;
	struct dma_buf *dbuf = NULL;
	struct mtk_imgsys_request *req = NULL;
	struct mtk_imgsys_dev_buffer *dev_b = 0;
	u64 *u_cq_desc = NULL;
	union wpe_cq_cmd_desc_t *cq_desc = NULL;
	unsigned int tun_ofst = 0;
	struct flush_buf_info wpe_buf_info;
	void *cq_base = NULL;

	if (hcp_ops && hcp_ops->fetch_wpe_cq_mb_virt)
		cq_base = hcp_ops->fetch_wpe_cq_mb_virt(imgsys_dev->scp_pdev, mode);

	if (unlikely(cq_base == NULL)) {
		pr_err("[%s][%d] cq base is null!\n", __func__, __LINE__);
		return;
	}

	if (priv_data->need_update_desc) {
		// Update WPE_A_UFOD_P2 cq descriptor
		if (priv_data->buf_fd) {
			#ifndef MTK_IOVA_NOTCHECK
			dbuf = dma_buf_get(priv_data->buf_fd);
			#endif
			fd_info = &imgsys_dev->req_fd_cache.info_array[req_fd];
			req = (struct mtk_imgsys_request *) fd_info->req_addr_va;
			dev_b = req->buf_map[imgsys_dev->is_singledev_mode(req)];
			u_iova_addr = imgsys_dev->imgsys_get_iova(dbuf,
					priv_data->buf_fd,
					imgsys_dev, dev_b) + priv_data->buf_offset;

			u_cq_desc = (u64 *)((void *)(cq_base +
				priv_data->desc_offset +
				(WPE_UFOD_P2_DESC_OFST * (sizeof(union wpe_cq_cmd_desc_t)))));

			cq_desc = (union wpe_cq_cmd_desc_t *)u_cq_desc;
			cq_desc->dram_addr_lsb = u_iova_addr & 0xFFFFFFFF;
			cq_desc->dram_addr_msb = (u_iova_addr >> 32) & 0xF;
			if (imgsys_wpe_9_dbg_enable()) {
				pr_debug("%s: buf_fd(0x%08x) buf_ofst(0x%08x) buf_iova(0x%llx)\n",
					__func__, priv_data->buf_fd,
					priv_data->buf_offset, u_iova_addr);
				pr_debug("%s: des_ofst(0x%08x) cq_kva(0x%p) cq_desc(0x%x/0x%x/0x%x)\n",
					__func__, priv_data->desc_offset,
					u_cq_desc, cq_desc->raw[0], cq_desc->raw[1], cq_desc->raw[2]);
			}
		}

		// Update PSP tuning cq descriptor
		if (tuning_iova) {
			u_cq_desc = (u64 *)((void *)(cq_base + priv_data->desc_offset));
			cq_desc = (union wpe_cq_cmd_desc_t *)u_cq_desc;
			for (j = 0; j < WPE_CQ_DESC_NUM; j++) {
				if (cq_desc->dummy_1 == PSEUDO_DESC_TUNING) {
					tun_ofst = cq_desc->dram_addr_lsb;
					cq_desc->dram_addr_lsb = (tun_ofst + tuning_iova) & 0xFFFFFFFF;
					cq_desc->dram_addr_msb = ((tun_ofst + tuning_iova) >> 32) & 0xF;
					cq_desc->dummy_1 = 0x0; // set dummy_1 back to all zeros

					if (imgsys_wpe_9_dbg_enable()) {
						pr_debug("%s: tuning_buf_iova(0x%llx) tun_ofst(0x%08x)\n",
							__func__, tuning_iova, tun_ofst);
						pr_debug("%s: des_ofst(0x%08x) cq_kva(0x%p) cq_desc(0x%x/0x%x/0x%x)\n",
							__func__, priv_data->desc_offset,
							u_cq_desc, cq_desc->raw[0], cq_desc->raw[1], cq_desc->raw[2]);
					}
				}
				cq_desc++;
			}
		}
		if (hcp_ops && hcp_ops->fetch_wpe_cq_mb_fd)
			wpe_buf_info.fd = hcp_ops->fetch_wpe_cq_mb_fd(imgsys_dev->scp_pdev, mode);
		wpe_buf_info.offset = priv_data->desc_offset;
		wpe_buf_info.len =
			((sizeof(union wpe_cq_cmd_desc_t) * WPE_CQ_DESC_NUM) + WPE_REG_SIZE);
		wpe_buf_info.mode = mode;
		wpe_buf_info.is_tuning = false;
		if (imgsys_wpe_9_dbg_enable())
			pr_debug("imgsys_fw cq wpe_buf_info (%d/%d/%d), mode(%d)",
				wpe_buf_info.fd, wpe_buf_info.len,
				wpe_buf_info.offset, wpe_buf_info.mode);
		if (hcp_ops && hcp_ops->flush_mb && hcp_ops->fetch_wpe_cq_mb_id)
			hcp_ops->flush_mb(
				imgsys_dev->scp_pdev,
				hcp_ops->fetch_wpe_cq_mb_id(imgsys_dev->scp_pdev, mode),
				wpe_buf_info.offset,
				wpe_buf_info.len);

	}

	if (priv_data->need_flush_tdr) {
		// tdr buffer
		if (hcp_ops && hcp_ops->fetch_wpe_tdr_mb_fd)
			wpe_buf_info.fd = hcp_ops->fetch_wpe_tdr_mb_fd(imgsys_dev->scp_pdev, mode);
		wpe_buf_info.offset = priv_data->tdr_offset;
		wpe_buf_info.len = WPE_TDR_BUF_MAXSZ;
		wpe_buf_info.mode = mode;
		wpe_buf_info.is_tuning = false;
		if (imgsys_wpe_9_dbg_enable())
			pr_debug("imgsys_fw tdr wpe_buf_info (%d/%d/%d), mode(%d)",
				wpe_buf_info.fd, wpe_buf_info.len,
				wpe_buf_info.offset, wpe_buf_info.mode);
		if (hcp_ops && hcp_ops->flush_mb && hcp_ops->fetch_wpe_tdr_mb_id)
			hcp_ops->flush_mb(
				imgsys_dev->scp_pdev,
				hcp_ops->fetch_wpe_tdr_mb_id(imgsys_dev->scp_pdev, mode),
				wpe_buf_info.offset,
				wpe_buf_info.len);

	}
}

void imgsys_wpe_cmdq_set_hw_initial_value(struct mtk_imgsys_dev *imgsys_dev,
		void *pkt, int hw_idx)
{
	unsigned int ofset;
	unsigned int i = 0;
	unsigned int ary_idx = 0;
	struct cmdq_pkt *package = NULL;
	unsigned int wpeBase = 0;

	if (imgsys_dev == NULL || pkt == NULL) {
		dump_stack();
		pr_err("[%s][%d] param fatal error!", __func__, __LINE__);
		return;
	}
	package = (struct cmdq_pkt *)pkt;

	if (imgsys_wpe_9_dbg_enable())
		dev_info(imgsys_dev->dev, "%s: +\n", __func__);

	ary_idx = hw_idx - REG_MAP_E_WPE_EIS;
	wpeBase = g_wpe_base + g_mtk_imgsys_wpe_base_ofst[ary_idx];

	if (g_wpe_hw_support[ary_idx]) {
		/* iomap registers */
		for (i = 0 ; i < WPE_INIT_ARRAY_COUNT ; i++) {
			ofset = wpeBase + mtk_imgsys_wpe_init_ary[i].ofset;
			cmdq_pkt_write(package, NULL, ofset /*address*/,
					mtk_imgsys_wpe_init_ary[i].val, 0xffffffff);
		}
	} else {
		pr_err("[%s][%d] wpe %d: fail to write init value!",
				__func__, __LINE__, ary_idx);
	}

	dev_info(imgsys_dev->dev, "%s: -\n", __func__);
}

// TODO, this function haven't immgrate to MT6993
static void imgsys_wpe_debug_ufo_dump(struct mtk_imgsys_dev *imgsys_dev,
							void __iomem *wpeRegBA)
{
	unsigned int i;
	unsigned int debug_value[55] = {0x0};
	unsigned int sel_value = 0x0;

	writel((0xB<<12), (wpeRegBA + WPE_REG_DBG_SET));
	sel_value = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_SET));
	for (i = 0; i < 55; i++) {
		writel((i + 0xC00), (wpeRegBA + WPE_REG_DEC_CTL1));
		debug_value[i] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_PORT));
	}

	pr_info("%s: [0x%x]dbg_sel: 0x%X, [0x%x]dec_ctrl1 [0x%x]ufo_st",
	  __func__, WPE_REG_DBG_SET, sel_value, WPE_REG_DEC_CTL1, WPE_REG_DBG_PORT);

	for (i = 0; i <= 10; i++) {
		pr_info("%s: [l][0x%x] 0x%08X 0x%08X 0x%08X 0x%08X 0x%08X",
		  __func__, (unsigned int)(0xC00+i*5),
		  debug_value[i*5+0], debug_value[i*5+1], debug_value[i*5+2],
		  debug_value[i*5+3], debug_value[i*5+4]);
	}

}

static void imgsys_wpe_debug_dl_dump(struct mtk_imgsys_dev *imgsys_dev,
							void __iomem *wpeRegBA)
{
	unsigned int dbg_sel_value[3] = {0x0, 0x0, 0x0};
	unsigned int debug_value[3] = {0x0, 0x0, 0x0};
	unsigned int sel_value[3] = {0x0, 0x0, 0x0};

	dbg_sel_value[0] = (0xC << 12); //PQDIP
	dbg_sel_value[1] = (0xD << 12); //DIP
	dbg_sel_value[2] = (0xE << 12); //TRAW

	//req/rdy status (output)
	writel((dbg_sel_value[0] | (0x0 << 8)), (wpeRegBA + WPE_REG_DBG_SET));
	sel_value[0] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_SET));
	debug_value[0] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_PORT));

	writel((dbg_sel_value[1] | (0x0 << 8)), (wpeRegBA + WPE_REG_DBG_SET));
	sel_value[1] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_SET));
	debug_value[1] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_PORT));

	writel((dbg_sel_value[2] | (0x0 << 8)), (wpeRegBA + WPE_REG_DBG_SET));
	sel_value[2] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_SET));
	debug_value[2] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_PORT));

	pr_info("%s:[0x%x]dbg_sel,[0x%x]val/REQ/RDY:PQDIP[0x%x]0x%x/%d/%d,DIP[0x%x]0x%x/%d/%d,TRAW[0x%x]0x%x/%d/%d",
		__func__, WPE_REG_DBG_SET, WPE_REG_DBG_PORT,
		sel_value[0], debug_value[0],
		((debug_value[0] >> 24) & 0x1), ((debug_value[0] >> 23) & 0x1),
		sel_value[1], debug_value[1],
		((debug_value[1] >> 24) & 0x1), ((debug_value[1] >> 23) & 0x1),
		sel_value[2], debug_value[2],
		((debug_value[2] >> 24) & 0x1), ((debug_value[2] >> 23) & 0x1));

	//line & pix cnt
	writel((dbg_sel_value[0] | (0x1 << 8)), (wpeRegBA + WPE_REG_DBG_SET));
	sel_value[0] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_SET));
	debug_value[0] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_PORT));

	writel((dbg_sel_value[1] | (0x1 << 8)), (wpeRegBA + WPE_REG_DBG_SET));
	sel_value[1] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_SET));
	debug_value[1] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_PORT));

	writel((dbg_sel_value[2] | (0x1 << 8)), (wpeRegBA + WPE_REG_DBG_SET));
	sel_value[2] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_SET));
	debug_value[2] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_PORT));

	pr_info("%s:[0x%x]dbg_sel,[0x%x](31:16)LnCnt(15:0)PixCnt:PQDIP[0x%x]0x%x,DIP[0x%x]0x%x,TRAW[0x%x]0x%x",
		__func__, WPE_REG_DBG_SET, WPE_REG_DBG_PORT,
		sel_value[0], debug_value[0], sel_value[1], debug_value[1],
		sel_value[2], debug_value[2]);

	// eol/eot (output)
	writel((dbg_sel_value[0] | (0x2 << 8)), (wpeRegBA + WPE_REG_DBG_SET));
	sel_value[0] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_SET));
	debug_value[0] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_PORT));

	writel((dbg_sel_value[1] | (0x2 << 8)), (wpeRegBA + WPE_REG_DBG_SET));
	sel_value[1] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_SET));
	debug_value[1] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_PORT));

	writel((dbg_sel_value[2] | (0x2 << 8)), (wpeRegBA + WPE_REG_DBG_SET));
	sel_value[2] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_SET));
	debug_value[2] = (unsigned int)ioread32((void *)(wpeRegBA + WPE_REG_DBG_PORT));

	pr_info("%s:[0x%x]dbg_sel,[0x%x]eol/eot:PQDIP[0x%x]0x%x,DIP[0x%x]0x%x,TRAW[0x%x]0x%x",
		__func__, WPE_REG_DBG_SET, WPE_REG_DBG_PORT,
		sel_value[0], debug_value[0], sel_value[1], debug_value[1],
		sel_value[2], debug_value[2]);
}

static void imgsys_wpe_debug_sel_dump(struct mtk_imgsys_dev *imgsys_dev,
							void __iomem *wpeRegBA)
{
	unsigned int debug_value[5] = {0x0};
	unsigned int sel_value[5] = {0x0};
	int i, j, n, batch;

	struct wpe_dbg_info {
		const char *name;
		int count;
		const unsigned int *sels;
		unsigned int reg_set;
		unsigned int reg_port;
	};

	static const unsigned int sel_csr_debug[] = {0x0b00};
	static const unsigned int sel_vec[] = {
		0x1000, 0x1101, 0x1002, 0x1103, 0x1004, 0x1005, 0x1006, 0x1007, 0x1008,
		0x1009
	};
	static const unsigned int sel_cache_l[] = {
		0x2248, 0x2348, 0x2448, 0x2548, 0x2249, 0x2349, 0x2449, 0x2549, 0x2258,
		0x2358, 0x2458, 0x2558, 0x2259, 0x2359, 0x2459, 0x2559, 0x2268, 0x2368,
		0x2468, 0x2568, 0x2269, 0x2369, 0x2469, 0x2569, 0x2278, 0x2378, 0x2478,
		0x2578, 0x2279, 0x2379, 0x2479, 0x2579, 0x2042, 0x2142, 0x2242, 0x2342,
		0x2442, 0x2052, 0x2152, 0x2252, 0x2352, 0x2452, 0x2062, 0x2162, 0x2262,
		0x2362, 0x2462, 0x2072, 0x2172, 0x2272, 0x2372, 0x2472, 0x2044, 0x2144,
		0x2844, 0x2944, 0x2045, 0x2145, 0x2845, 0x2945, 0x2054, 0x2154, 0x2854,
		0x2954, 0x2055, 0x2155, 0x2855, 0x2955, 0x2064, 0x2164, 0x2864, 0x2964,
		0x2065, 0x2165, 0x2865, 0x2965, 0x2074, 0x2174, 0x2874, 0x2974, 0x2075,
		0x2175, 0x2875, 0x2975, 0x2040, 0x2050, 0x2060, 0x2070, 0x2041, 0x2141,
		0x2241, 0x2051, 0x2151, 0x2251, 0x2061, 0x2161, 0x2261, 0x2071, 0x2171,
		0x2271, 0x2200, 0x2300, 0x2400, 0x2500, 0x2210, 0x2310, 0x2410, 0x2510
	};
	static const unsigned int sel_tdr[] = {
		0x3100, 0x3200, 0x3400, 0x3500, 0x3700, 0x3800, 0x3a00
	};
	static const unsigned int sel_psp[] = {
		0x4200, 0x4300, 0x4600, 0x4700, 0x4800, 0x4900, 0x4a00, 0x4b00, 0x4c00
	};
	static const unsigned int sel_top[] = {0x5000};
	static const unsigned int sel_wpe_ctl[] = {0x6000};
	static const unsigned int sel_c24[] = {0x7100};
	static const unsigned int sel_mdpcrop[] = {0x8500};
	static const unsigned int sel_ispcrop[] = {0x9100};
	static const unsigned int sel_wpe_mdp_chksum[] = {0xc000, 0xc100, 0xc200};
	static const unsigned int sel_wpe_dip_chksum[] = {0xd000, 0xd100, 0xd200};
	static const unsigned int sel_wpe_tileraw_chksum[] = {0xe000, 0xe100, 0xe200};
	static const unsigned int sel_wpe_wpeo_chksum[] = {
		0x10000, 0x10100, 0x10200
	};
	static const unsigned int sel_wpe_wpeo2_chksum[] = {
		0x11000, 0x11100, 0x11200
	};
	static const unsigned int sel_wpe_msko_chksum[] = {
		0x12000, 0x12100, 0x12200
	};
	static const unsigned int sel_msko_crop[] = {0x14100};
	static const unsigned int sel_wpeo_crop[] = {0x15100};
	static const unsigned int sel_wpeo2_crop[] = {0x16100};
	static const unsigned int sel_tileraw_crop[] = {0x17100};
	static const unsigned int sel_c02[] = {0x19100, 0x19200, 0x19300};
	static const unsigned int sel_pak_c[] = {0x1a100};
	static const unsigned int sel_pak_y[] = {0x1b100};
	static const unsigned int sel_cache_r[] = {
		0x1c248, 0x1c348, 0x1c448, 0x1c548, 0x1c249, 0x1c349, 0x1c449, 0x1c549,
		0x1c258, 0x1c358, 0x1c458, 0x1c558, 0x1c259, 0x1c359, 0x1c459, 0x1c559,
		0x1c268, 0x1c368, 0x1c468, 0x1c568, 0x1c269, 0x1c369, 0x1c469, 0x1c569,
		0x1c278, 0x1c378, 0x1c478, 0x1c578, 0x1c279, 0x1c379, 0x1c479, 0x1c579,
		0x1c042, 0x1c142, 0x1c242, 0x1c342, 0x1c442, 0x1c052, 0x1c152, 0x1c252,
		0x1c352, 0x1c452, 0x1c062, 0x1c162, 0x1c262, 0x1c362, 0x1c462, 0x1c072,
		0x1c172, 0x1c272, 0x1c372, 0x1c472, 0x1c044, 0x1c144, 0x1c844, 0x1c944,
		0x1c045, 0x1c145, 0x1c845, 0x1c945, 0x1c054, 0x1c154, 0x1c854, 0x1c954,
		0x1c055, 0x1c155, 0x1c855, 0x1c955, 0x1c064, 0x1c164, 0x1c864, 0x1c964,
		0x1c065, 0x1c165, 0x1c865, 0x1c965, 0x1c074, 0x1c174, 0x1c874, 0x1c974,
		0x1c075, 0x1c175, 0x1c875, 0x1c975, 0x1c040, 0x1c050, 0x1c060, 0x1c070,
		0x1c041, 0x1c141, 0x1c241, 0x1c051, 0x1c151, 0x1c251, 0x1c061, 0x1c161,
		0x1c261, 0x1c071, 0x1c171, 0x1c271, 0x1c200, 0x1c300, 0x1c400, 0x1c500,
		0x1c210, 0x1c310, 0x1c410, 0x1c510
	};
	static const unsigned int sel_svec[] = {0x1d000, 0x1d101};
	static const unsigned int sel_obt_rst[] = {0x1e000};
	static const unsigned int sel_wpe_ctrl[] = {0x3c};
	static const unsigned int sel_veci[] = {
		0x20000100, 0x20000200, 0x20000300
	};
	static const unsigned int sel_vec2i[] = {
		0x20000101, 0x20000201, 0x20000301
	};
	static const unsigned int sel_sveci[] = {
		0x20000103, 0x20000203, 0x20000303, 0x20000900
	};
	static const unsigned int sel_svec2i[] = {
		0x20000104, 0x20000204, 0x20000304, 0x20000901
	};
	static const unsigned int sel_wpeo[] = {
		0x20000105, 0x20000205, 0x20000305
	};
	static const unsigned int sel_wpeo2[] = {
		0x20000106, 0x20000206, 0x20000306
	};
	static const unsigned int sel_msko[] = {
		0x20000107, 0x20000207, 0x20000307
	};
	static const unsigned int sel_iu_rdma[] = {
		0x3C80000A, 0x3B80000A, 0x3880000A, 0x3780000A
	};
	static const unsigned int sel_iu_wdma[] = {
		0x3780000B, 0x3880000B, 0x3B80000B, 0x3C80000B
	};
	static const unsigned int sel_rdma_cmd_status[] = {
		0x2580000A, 0x2581000A, 0x2582000A, 0x2583000A, 0x2584000A, 0x2585000A
	};
	static const unsigned int sel_control_fifo_status[] = {
		0x20000A00, 0x20000B00, 0x20000C00, 0x20000500, 0x20010600, 0x20030600
	};
	static const unsigned int sel_ufod_cmd_if_status[] = {
		0x20000A01, 0x20000B01, 0x20000C01, 0x20000501, 0x20010601, 0x20030601
	};
	static const unsigned int sel_psp_merge[] = {
		(0x02 << 24) + 1, (0x12 << 24) + 1, (0x22 << 24) + 1, (0x03 << 24) + 1,
	};

#define DBG_INFO(name, reg_s, reg_p) \
	{#name, ARRAY_SIZE(sel_##name), sel_##name, reg_s, reg_p}

	static const struct wpe_dbg_info infos[] = {
		DBG_INFO(csr_debug, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(vec, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(cache_l, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(tdr, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(psp, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(top, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(wpe_ctl, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(c24, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(mdpcrop, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(ispcrop, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(wpe_mdp_chksum, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(wpe_dip_chksum, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(wpe_tileraw_chksum, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(wpe_wpeo_chksum, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(wpe_wpeo2_chksum, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(wpe_msko_chksum, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(msko_crop, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(wpeo_crop, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(wpeo2_crop, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(tileraw_crop, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(c02, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(pak_c, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(pak_y, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(cache_r, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(svec, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(obt_rst, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(wpe_ctrl, WPE_REG_DBG_SET, WPE_REG_DBG_PORT),
		DBG_INFO(veci, WPE_REG_DMA_DBG_SET, WPE_REG_DMA_DBG_PORT),
		DBG_INFO(vec2i, WPE_REG_DMA_DBG_SET, WPE_REG_DMA_DBG_PORT),
		DBG_INFO(sveci, WPE_REG_DMA_DBG_SET, WPE_REG_DMA_DBG_PORT),
		DBG_INFO(svec2i, WPE_REG_DMA_DBG_SET, WPE_REG_DMA_DBG_PORT),
		DBG_INFO(wpeo, WPE_REG_DMA_DBG_SET, WPE_REG_DMA_DBG_PORT),
		DBG_INFO(wpeo2, WPE_REG_DMA_DBG_SET, WPE_REG_DMA_DBG_PORT),
		DBG_INFO(msko, WPE_REG_DMA_DBG_SET, WPE_REG_DMA_DBG_PORT),
		DBG_INFO(iu_rdma, WPE_REG_DMA_DBG_SET, WPE_REG_DMA_DBG_PORT),
		DBG_INFO(iu_wdma, WPE_REG_DMA_DBG_SET, WPE_REG_DMA_DBG_PORT),
		DBG_INFO(rdma_cmd_status, WPE_REG_DMA_DBG_SET, WPE_REG_DMA_DBG_PORT),
		DBG_INFO(control_fifo_status, WPE_REG_DMA_DBG_SET, WPE_REG_DMA_DBG_PORT),
		DBG_INFO(ufod_cmd_if_status, WPE_REG_DMA_DBG_SET, WPE_REG_DMA_DBG_PORT),
		DBG_INFO(psp_merge, WPE_REG_PSP_DBG_SET, WPE_REG_PSP_DBG_PORT)
	};

#undef DBG_INFO

	for (i = 0; i < ARRAY_SIZE(infos); i++) {
		for (j = 0; j < infos[i].count; j += 5) {
			batch = infos[i].count - j;
			if (batch > 5)
				batch = 5;

			for (n = 0; n < batch; n++) {
				writel(infos[i].sels[j + n], (wpeRegBA + infos[i].reg_set));
				sel_value[n] = (unsigned int)ioread32((void *)(wpeRegBA + infos[i].reg_set));
				debug_value[n] = (unsigned int)ioread32((void *)(wpeRegBA + infos[i].reg_port));
			}

			if (batch == 1) {
				pr_info("%s:[0x%x]dbg_sel,[0x%x]dbg_port, %s[0x%x]0x%x",
					__func__, infos[i].reg_set, infos[i].reg_port,
					infos[i].name, sel_value[0], debug_value[0]);
			} else if (batch == 2) {
				pr_info("%s:[0x%x]dbg_sel,[0x%x]dbg_port, %s[0x%x]0x%x, [0x%x]0x%x",
					__func__, infos[i].reg_set, infos[i].reg_port,
					infos[i].name, sel_value[0], debug_value[0],
					sel_value[1], debug_value[1]);
			} else if (batch == 3) {
				pr_info("%s:[0x%x]dbg_sel,[0x%x]dbg_port, %s[0x%x]0x%x, [0x%x]0x%x, [0x%x]0x%x",
					__func__, infos[i].reg_set, infos[i].reg_port,
					infos[i].name, sel_value[0], debug_value[0],
					sel_value[1], debug_value[1], sel_value[2], debug_value[2]);
			} else if (batch == 4) {
				pr_info("%s:[0x%x]dbg_sel,[0x%x]dbg_port, %s[0x%x]0x%x, [0x%x]0x%x, [0x%x]0x%x, [0x%x]0x%x",
					__func__, infos[i].reg_set, infos[i].reg_port,
					infos[i].name, sel_value[0], debug_value[0],
					sel_value[1], debug_value[1], sel_value[2], debug_value[2],
					sel_value[3], debug_value[3]);
			} else if (batch == 5) {
				pr_info("%s:[0x%x]dbg_sel,[0x%x]dbg_port, %s[0x%x]0x%x, [0x%x]0x%x, [0x%x]0x%x, [0x%x]0x%x, [0x%x]0x%x",
					__func__, infos[i].reg_set, infos[i].reg_port,
					infos[i].name, sel_value[0], debug_value[0],
					sel_value[1], debug_value[1], sel_value[2], debug_value[2],
					sel_value[3], debug_value[3], sel_value[4], debug_value[4]);
			}
		}
	}
}

void imgsys_wpe_debug_dump(struct mtk_imgsys_dev *imgsys_dev,
							unsigned int engine)
{
	void __iomem *wpeRegBA = 0L;
	unsigned int ctl_en;
	unsigned int ofst_idx = 0, hw_idx = 0;
	unsigned int engine_id[WPE_HW_NUM] = {
		IMGSYS_HW_FLAG_WPE_EIS,
		IMGSYS_HW_FLAG_WPE_TNR,
		IMGSYS_HW_FLAG_WPE_LITE
	};
	int i;

	pr_info("%s hw_comb:0x%x: +\n", __func__, engine);

	for (hw_idx = 0; hw_idx < WPE_HW_NUM; hw_idx++) {
		if ((engine & engine_id[hw_idx]) == 0)
			continue;

		/* iomap registers */
		ofst_idx = hw_idx;

		wpeRegBA = gWpeRegBA[ofst_idx];
		if (!wpeRegBA) {
			pr_info("%s: WPE_%d, RegBA = 0", __func__, ofst_idx);
			return;
		}
		pr_info("%s: ==== Dump WPE_%d =====", __func__, ofst_idx);

		//DL
		ctl_en = (unsigned int)ioread32((void *)(wpeRegBA + 0x4));
		if (ctl_en & (PQDIP_DL|DIP_DL|TRAW_DL)) {
			pr_info("%s: WPE Done: %d", __func__,
				!(ioread32((void *)(wpeRegBA))) &&
				(ioread32((void *)(wpeRegBA + 0x1C)) & 0x1));
			pr_info("%s: WPE_DL: PQDIP(%d), DIP(%d), TRAW(%d)", __func__,
				(ctl_en & PQDIP_DL) > 0, (ctl_en & DIP_DL) > 0, (ctl_en & TRAW_DL) > 0);
			imgsys_wpe_debug_dl_dump(imgsys_dev, wpeRegBA);
		}

		imgsys_wpe_debug_sel_dump(imgsys_dev, wpeRegBA);

		// Dump all wpe register
		for (i = 0; i < mtk_imgsys_wpe_reg_size[ofst_idx]; i += 0x10) {
			pr_info("%s: [0x%08X] 0x%08X 0x%08X 0x%08X 0x%08X", __func__,
				(unsigned int)(g_wpe_base + g_mtk_imgsys_wpe_base_ofst[ofst_idx] + i),
				(unsigned int)ioread32((void *)(wpeRegBA + i)),
				(unsigned int)ioread32((void *)(wpeRegBA + i + 0x4)),
				(unsigned int)ioread32((void *)(wpeRegBA + i + 0x8)),
				(unsigned int)ioread32((void *)(wpeRegBA + i + 0xC)));

			ssize_t written = mtk_img_kernel_write(imgsys_dev->scp_pdev,
				"[0x%08X] 0x%08X 0x%08X 0x%08X 0x%08X\n",
				(unsigned int)(g_wpe_base + g_mtk_imgsys_wpe_base_ofst[ofst_idx] + i),
				(unsigned int)ioread32((void *)(wpeRegBA + i)),
				(unsigned int)ioread32((void *)(wpeRegBA + i + 0x4)),
				(unsigned int)ioread32((void *)(wpeRegBA + i + 0x8)),
				(unsigned int)ioread32((void *)(wpeRegBA + i + 0xC)));

			if(written < 0)
				pr_debug("Failed to write WPE register values to AEE buffer\n");
		}

		//UFO
		if (ctl_en & DECOMP_EN)
			imgsys_wpe_debug_ufo_dump(imgsys_dev, wpeRegBA);
	}

	pr_info("[gals_tx dgb addr] 0x34780048 = 0x%08X",
		(unsigned int)ioread32((void *)(gVcoreRegBA + 0x48)));
	pr_info("[gals_tx dgb addr] 0x3478004C = 0x%08X",
		(unsigned int)ioread32((void *)(gVcoreRegBA + 0x4C)));
	pr_info("[gals_tx dgb addr] 0x34780050 = 0x%08X",
		(unsigned int)ioread32((void *)(gVcoreRegBA + 0x50)));
	pr_info("[gals_tx dgb addr] 0x34780054 = 0x%08X",
		(unsigned int)ioread32((void *)(gVcoreRegBA + 0x54)));
	pr_info("[ACK dgb addr] 0x347800C4 = 0x%08X",
		(unsigned int)ioread32((void *)(gVcoreRegBA + 0xC4)));
	pr_info("[ACK dgb addr] 0x347800C8 = 0x%08X",
		(unsigned int)ioread32((void *)(gVcoreRegBA + 0xC8)));
	pr_info("[ACK dgb addr] 0x347800CC = 0x%08X",
		(unsigned int)ioread32((void *)(gVcoreRegBA + 0xCC)));

	pr_info("%s: -\n", __func__);
}

void imgsys_wpe_uninit(struct mtk_imgsys_dev *imgsys_dev)
{
	unsigned int i;

	for (i = 0; i < WPE_HW_NUM; i++) {
		if (g_wpe_hw_support[i]) {
			iounmap(gWpeRegBA[i]);
			gWpeRegBA[i] = 0L;
		}
	}

	if (gVcoreRegBA) {
		iounmap(gVcoreRegBA);
		gVcoreRegBA = 0L;
	}
}
#if (KERNEL_VERSION(6, 13, 0) > LINUX_VERSION_CODE)
MODULE_IMPORT_NS(DMA_BUF);
#else
MODULE_IMPORT_NS("DMA_BUF");
#endif
