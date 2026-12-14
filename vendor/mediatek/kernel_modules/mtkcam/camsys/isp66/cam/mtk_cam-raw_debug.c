// SPDX-License-Identifier: GPL-2.0
//
// Copyright (c) 2019 MediaTek Inc.

#include <linux/device.h>
#include <linux/io.h>

#include "mtk_cam-raw.h"
#include "mtk_cam-qof.h"
#include "mtk_cam-plat.h"
#include "mtk_cam-raw_regs.h"
#include "mtk_cam-reg_utils.h"
#include "mtk_cam-raw_debug.h"

// place below all other include
#include "mtk_cam-virt-isp.h"

#define LOGGER_PREFIX_SIZE 16
#define LOGGER_BUFSIZE 128
struct buffered_logger {
	struct device *dev;

	char prefix[LOGGER_PREFIX_SIZE];
	char buf[LOGGER_BUFSIZE + 1];
	int size;
};

#define INIT_LOGGER(logger, _dev)	\
({						\
	(logger)->dev = _dev;			\
	(logger)->prefix[0] = '\0';		\
	(logger)->buf[LOGGER_BUFSIZE] = '\0';	\
	(logger)->size = 0;			\
})

static __printf(2, 3)
void mtk_cam_log_set_prefix(struct buffered_logger *log, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	vscnprintf(log->prefix, LOGGER_PREFIX_SIZE, fmt, args);
	va_end(args);
}

static void mtk_cam_log_flush(struct buffered_logger *log)
{
	dev_info(log->dev, "%s: %.*s\n",
		 log->prefix, log->size, log->buf);
	log->size = 0;
}

static __printf(2, 3)
void mtk_cam_log_push(struct buffered_logger *log, const char *fmt, ...)
{
	va_list args;
	int len;

	va_start(args, fmt);
	len = vscnprintf(log->buf + log->size, LOGGER_BUFSIZE - log->size + 1,
			 fmt, args);
	va_end(args);

	if (len + log->size < LOGGER_BUFSIZE) {
		log->size += len;
		return;
	}

	mtk_cam_log_flush(log);

	va_start(args, fmt);
	len = vscnprintf(log->buf + log->size, LOGGER_BUFSIZE - log->size + 1,
			 fmt, args);
	va_end(args);

	log->size += len;

	if (len == LOGGER_BUFSIZE)
		dev_info(log->dev, "log buffer size not enough: %d\n",
			 LOGGER_BUFSIZE);
}

void dump_raw_dma_err_st(struct mtk_raw_device *raw)
{
	size_t list_size = 0;
	struct reg_to_dump *raw_dma_list = NULL;
	struct buffered_logger log;
	int i = 0, err_st;

	CALL_PLAT_HW(query_raw_dma_list, &list_size, &raw_dma_list);

	INIT_LOGGER(&log, raw->dev);
	mtk_cam_log_set_prefix(&log, "%s", "RAW DMA ERR: ");
	for (i = 0; i < list_size; i++) {
		// skip 0
		err_st = readl_relaxed(raw->dmatop_base + raw_dma_list[i].reg);
		if (err_st & 0xffff) {
			mtk_cam_log_push(&log, " %s: 0x%08x",
					raw_dma_list[i].name, err_st);
		}
	}
	mtk_cam_log_flush(&log);
	qof_int_en_raw_dma_err(raw, true);
}

void dump_yuv_dma_err_st(struct mtk_yuv_device *yuv)
{
	size_t list_size = 0;
	struct reg_to_dump *yuv_dma_list = NULL;
	struct buffered_logger log;
	int i = 0, err_st;

	CALL_PLAT_HW(query_yuv_dma_list, &list_size, &yuv_dma_list);

	INIT_LOGGER(&log, yuv->dev);
	mtk_cam_log_set_prefix(&log, "%s", "YUV DMA ERR: ");
	for (i = 0; i < list_size; i++) {
		// skip 0
		err_st = readl_relaxed(yuv->dmatop_base + yuv_dma_list[i].reg);
		if (err_st & 0xffff) {
			mtk_cam_log_push(&log, " %s: 0x%08x",
					yuv_dma_list[i].name, err_st);
		}
	}
	mtk_cam_log_flush(&log);

	qof_int_en_yuv_dma_err(yuv, true);
}

void dump_dmatop_dc_st(struct mtk_raw_device *raw)
{
	char str[256];
	int n;

	str[0] = '\0';
	n = scnprintf(str, sizeof(str), "chasing status 0x%08x/0x%08x",
		      readl(raw->dmatop_base + REG_CAMRAWDMATOP_DC_DBG_CHASING_STATUS),
		      readl(raw->dmatop_base + REG_CAMRAWDMATOP_DC_DBG_CHASING_STATUS2));

	/*
	 * n += scnprintf(str + n, sizeof(str) - n, " src_sel 0x%08x",
	 * readl(raw->dmatop_base + REG_CAMRAWDMATOP_DC_DBG_CHASING_SRC_SEL));
	 */

	n += scnprintf(str + n, sizeof(str) - n, ", DC DBG LINE CNT:");
	n += scnprintf(str + n, sizeof(str) - n, " RAWI_R5:0x%08x",
		      readl(raw->dmatop_base + REG_CAMRAWDMATOP_DC_DBG_LINE_CNT_RAWI_R5));
	n += scnprintf(str + n, sizeof(str) - n, " UFDI_R5:0x%08x",
		      readl(raw->dmatop_base + REG_CAMRAWDMATOP_DC_DBG_LINE_CNT_UFDI_R5));
	n += scnprintf(str + n, sizeof(str) - n, " RAWI_R2:0x%08x",
		      readl(raw->dmatop_base + REG_CAMRAWDMATOP_DC_DBG_LINE_CNT_RAWI_R2));
	n += scnprintf(str + n, sizeof(str) - n, " UFDI_R2:0x%08x",
		      readl(raw->dmatop_base + REG_CAMRAWDMATOP_DC_DBG_LINE_CNT_UFDI_R2));

	dev_info(raw->dev, "%s: %s\n", __func__, str);
}

void dump_dc_dbg_ln_history(struct mtk_raw_device *raw)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(raw->dc_dbg_ln); ++i) {
		dev_info(raw->dev,
			 "%s: raw-%d cur %llu irq ts %llu r5/u5/r2/u2 0x%08x/0x%08x/0x%08x/0x%08x",
			 __func__, raw->id,
			 raw->dc_dbg_ln[i].cur_boottime_ns,
			 raw->dc_dbg_ln[i].irq_boottime_ns,
			 raw->dc_dbg_ln[i].rawi5, raw->dc_dbg_ln[i].ufdi5,
			 raw->dc_dbg_ln[i].rawi2, raw->dc_dbg_ln[i].ufdi2);
	}
}

#define RDYREQ_DBG_DATA 0x21
void set_topdebug_rdyreq(struct mtk_raw_device *dev, u32 event)
{
	u32 val;

	/* camctl */
	val = 0;
	SET_FIELD(&val, CAMCTL_DEBUG_TOP_SEL, RDYREQ_DBG_DATA);
	writel(val, dev->base + REG_CAMCTL_DBG_SET);
	val = 0;
	SET_FIELD(&val, CAMCTL_SNAPSHOT_SEL, event);
	writel(val, dev->base + REG_CAMCTL_DBG_SET3);

	/* camctl2 */
	val = 0;
	SET_FIELD(&val, CAMCTL2_DEBUG_TOP_SEL, RDYREQ_DBG_DATA);
	writel(val, dev->ctl2_base + REG_CAMCTL2_DBG_SET);
	val = 0;
	SET_FIELD(&val, CAMCTL2_SNAPSHOT_SEL, event);
	writel(event, dev->ctl2_base + REG_CAMCTL2_DBG_SET3);

	/* camctl3 */
	val = 0;
	SET_FIELD(&val, CAMCTL3_DEBUG_TOP_SEL, RDYREQ_DBG_DATA);
	writel(val, dev->ctl3_base + REG_CAMCTL3_DBG_SET);

	/* camctl4 */
	val = 0;
	SET_FIELD(&val, CAMCTL4_DEBUG_TOP_SEL, RDYREQ_DBG_DATA);
	writel(val, dev->ctl4_base + REG_CAMCTL4_DBG_SET);

	/* camctl5, no related setting */
}

#define FBC_DBG_DATA 0x24
static void dump_topdebug_fbc(struct mtk_raw_device *dev)
{
	static const u32 debug_fbc_sel_raw[] = {
		0x0, 0x1, 0x2, 0x3,
	};
	static const u32 debug_fbc_sel_yuv[] = {
		0x0, 0x1, 0x2, 0x3, 0x4, 0x5, 0x6, 0x7,
	};
	void __iomem *dbg_set, *dbg_port;
	u32 set = 0;
	int i;

	/* raw fbc */
	dbg_set  = dev->base + REG_CAMCTL_DBG_SET;
	dbg_port = dev->base + REG_CAMCTL_DBG_PORT;
	for (i = 0; i < ARRAY_SIZE(debug_fbc_sel_raw); i++) {
		SET_FIELD(&set, CAMCTL_DEBUG_TOP_SEL, FBC_DBG_DATA);
		SET_FIELD(&set, CAMCTL_DEBUG_MOD_SEL, debug_fbc_sel_raw[i]);
		writel(set, dbg_set);
		dev_info(dev->dev, "RAW FBC debug_set 0x%08x port 0x%08x\n",
			 readl(dbg_set), readl(dbg_port));
	}

	/* yuv fbc */
	dbg_set  = dev->ctl2_base + REG_CAMCTL2_DBG_SET;
	dbg_port = dev->ctl2_base + REG_CAMCTL2_DBG_PORT;
	for (i = 0; i < ARRAY_SIZE(debug_fbc_sel_yuv); i++) {
		SET_FIELD(&set, CAMCTL2_DEBUG_TOP_SEL, FBC_DBG_DATA);
		SET_FIELD(&set, CAMCTL2_DEBUG_MOD_SEL, debug_fbc_sel_yuv[i]);
		writel(set, dbg_set);
		dev_info(dev->dev, "YUV FBC debug_set 0x%08x port 0x%08x\n",
			 readl(dbg_set), readl(dbg_port));
	}
}

void dump_topdebug_rdyreq_status(struct mtk_raw_device *dev)
{
	static const u32 debug_sel[] = {
		0x0, 0x4, 0x8, 0xc, 0x10, 0x14, 0x24, 0x28, 0x2C,
	};
	static const u32 debug_sel_2[] = {
		0x0, 0x4, 0x8, 0xc, 0x10, 0x14, 0x20,
	};
	static const u32 debug_sel_345[] = {
		0x0, 0x4, 0x8, 0xc, 0x10, 0x14
	};
	void __iomem *dbg_rdy, *dbg_req;
	int i;

	for (i = 0; i < ARRAY_SIZE(debug_sel); i++) {
		dbg_req = dev->base + REG_CAMCTL_MOD_REQ_STATUS;
		dbg_rdy = dev->base + REG_CAMCTL_MOD_RDY_STATUS;
		dbg_req = dbg_req + debug_sel[i];
		dbg_rdy = dbg_rdy + debug_sel[i];
		dev_info(dev->dev, "CTL  debug_req 0x%08x debug_rdy 0x%08x\n",
			 readl(dbg_req), readl(dbg_rdy));
	}

	for (i = 0; i < ARRAY_SIZE(debug_sel_2); i++) {
		dbg_req = dev->ctl2_base + REG_CAMCTL2_MOD_REQ_STATUS;
		dbg_rdy = dev->ctl2_base + REG_CAMCTL2_MOD_RDY_STATUS;
		dbg_req = dbg_req + debug_sel_2[i];
		dbg_rdy = dbg_rdy + debug_sel_2[i];
		dev_info(dev->dev, "CTL2 debug_req 0x%08x debug_rdy 0x%08x\n",
			 readl(dbg_req), readl(dbg_rdy));
	}

	for (i = 0; i < ARRAY_SIZE(debug_sel_345); i++) {
		dbg_req = dev->ctl3_base + REG_CAMCTL3_MOD_REQ_STATUS;
		dbg_rdy = dev->ctl3_base + REG_CAMCTL3_MOD_RDY_STATUS;
		dbg_req = dbg_req + debug_sel_345[i];
		dbg_rdy = dbg_rdy + debug_sel_345[i];
		dev_info(dev->dev, "CTL3 debug_req 0x%08x debug_rdy 0x%08x\n",
			 readl(dbg_req), readl(dbg_rdy));
	}

	for (i = 0; i < ARRAY_SIZE(debug_sel_345); i++) {
		dbg_req = dev->ctl4_base + REG_CAMCTL4_MOD_REQ_STATUS;
		dbg_rdy = dev->ctl4_base + REG_CAMCTL4_MOD_RDY_STATUS;
		dbg_req = dbg_req + debug_sel_345[i];
		dbg_rdy = dbg_rdy + debug_sel_345[i];
		dev_info(dev->dev, "CTL4 debug_req 0x%08x debug_rdy 0x%08x\n",
			 readl(dbg_req), readl(dbg_rdy));
	}

	for (i = 0; i < ARRAY_SIZE(debug_sel_345); i++) {
		dbg_req = dev->ctl5_base + REG_CAMCTL5_MOD21_REQ_STATUS;
		dbg_rdy = dev->ctl5_base + REG_CAMCTL5_MOD21_RDY_STATUS;
		dbg_req = dbg_req + debug_sel_345[i];
		dbg_rdy = dbg_rdy + debug_sel_345[i];
		dev_info(dev->dev, "CTL5 debug_req 0x%08x debug_rdy 0x%08x\n",
			 readl(dbg_req), readl(dbg_rdy));
	}

	dump_topdebug_fbc(dev);
}

/* CAM_CQDMA_TOP only */
#define MAX_DEBUG_SIZE (32)
void mtk_cam_dump_cq_dma_debug(struct mtk_raw_device *raw_dev,
			       void __iomem *dmatop_base,
			       const char *dma_name,
			       struct dma_debug_item *items, int n)
{
	struct device *dev = raw_dev->dev;
	void __iomem *dbg_sel  = dmatop_base + REG_CQDMATOP_DMA_DBG_SEL;
	void __iomem *dbg_port = dmatop_base + REG_CQDMATOP_DMA_DBG_PORT;
	int i = 0;
	unsigned int vals[MAX_DEBUG_SIZE];
	int crc_en;

	if (n >= MAX_DEBUG_SIZE) {
		dev_info(dev, "%s: should enlarge array size for n(%d)\n",
			__func__, n);
		return;
	}

	crc_en = readl(dbg_sel) & FBIT(CQDMATOP_CRC_EN);

	for (i = 0; i < n; i++) {
		int cur_sel, actual_sel;

		cur_sel = items[i].debug_sel;
		writel(FBIT(CQDMATOP_DMA_DBG_EN) | crc_en | cur_sel, dbg_sel);

		actual_sel = readl(dbg_sel);
		if ((actual_sel ^ cur_sel) & (FBIT(CQDMATOP_CRC_EN) - 1))
			dev_info(dev, "failed to write dbg_sel %08x actual %08x\n",
				 cur_sel, actual_sel);

		vals[i] = readl(dbg_port);
	};

	dev_info(dev, "%s: %s\n", __func__, dma_name);
	for (i = 0; i < n; i++)
		dev_info(dev, "%08x: %08x [%s]\n",
			 crc_en | items[i].debug_sel, vals[i], items[i].msg);
}

/* CAMRAWDMATOP only */
void mtk_cam_dump_dma_debug(struct mtk_raw_device *raw_dev,
			    void __iomem *dmatop_base,
			    const char *dma_name,
			    struct dma_debug_item *items, int n)
{
	struct device *dev = raw_dev->dev;
	void __iomem *dbg_sel  = dmatop_base + REG_CAMRAWDMATOP_DMA_DBG_SEL;
	void __iomem *dbg_port = dmatop_base + REG_CAMRAWDMATOP_DMA_DBG_PORT;
	int i = 0;
	unsigned int vals[MAX_DEBUG_SIZE];
	int crc_en;

	if (n >= MAX_DEBUG_SIZE) {
		dev_info(dev, "%s: should enlarge array size for n(%d)\n",
			__func__, n);
		return;
	}

	crc_en = readl(dbg_sel) & FBIT(CAMRAWDMATOP_CRC_EN);

	for (i = 0; i < n; i++) {
		int cur_sel, actual_sel;

		cur_sel = items[i].debug_sel;
		writel(FBIT(CAMRAWDMATOP_DMA_DBG_EN) | crc_en | cur_sel, dbg_sel);

		actual_sel = readl(dbg_sel);
		if ((actual_sel ^ cur_sel) & (FBIT(CAMRAWDMATOP_CRC_EN) - 1))
			dev_info(dev, "failed to write dbg_sel %08x actual %08x\n",
				 cur_sel, actual_sel);

		vals[i] = readl(dbg_port);
	};

	dev_info(dev, "%s: %s\n", __func__, dma_name);
	for (i = 0; i < n; i++)
		dev_info(dev, "%08x: %08x [%s]\n",
			 crc_en | items[i].debug_sel, vals[i], items[i].msg);
}

/* CAMYUVDMATOP only */
void mtk_cam_dump_yuv_dma_debug(struct mtk_yuv_device *yuv_dev,
				void __iomem *dmatop_base,
				const char *dma_name,
				struct dma_debug_item *items, int n)
{
	struct device *dev = yuv_dev->dev;
	void __iomem *dbg_sel  = dmatop_base + REG_CAMYUVDMATOP_DMA_DBG_SEL;
	void __iomem *dbg_port = dmatop_base + REG_CAMYUVDMATOP_DMA_DBG_PORT;
	int i = 0;
	unsigned int vals[MAX_DEBUG_SIZE];
	int crc_en;

	if (n >= MAX_DEBUG_SIZE) {
		dev_info(dev, "%s: should enlarge array size for n(%d)\n",
			__func__, n);
		return;
	}

	crc_en = readl(dbg_sel) & FBIT(CAMYUVDMATOP_CRC_EN);

	for (i = 0; i < n; i++) {
		int cur_sel, actual_sel;

		cur_sel = items[i].debug_sel;
		writel(FBIT(CAMYUVDMATOP_DMA_DBG_EN) | crc_en | cur_sel, dbg_sel);

		actual_sel = readl(dbg_sel);
		if ((actual_sel ^ cur_sel) & (FBIT(CAMYUVDMATOP_CRC_EN) - 1))
			dev_info(dev, "failed to write dbg_sel %08x actual %08x\n",
				 cur_sel, actual_sel);

		vals[i] = readl(dbg_port);
	};

	dev_info(dev, "%s: %s\n", __func__, dma_name);
	for (i = 0; i < n; i++)
		dev_info(dev, "%08x: %08x [%s]\n",
			 crc_en | items[i].debug_sel, vals[i], items[i].msg);
}

void mtk_cam_dump_ufd_debug(struct mtk_raw_device *raw_dev,
			    const char *mod_name, unsigned int base)
{
	struct device *dev = raw_dev->dev;
	void __iomem *dbg_sel =  raw_dev->base + base + UFD_DBG_DEBUG_SEL;
	void __iomem *dbg_port = raw_dev->base + base + UFD_DBG_DEBUG_DATA;
	int sel = 0;

	for (sel = 0x1; sel <= 0x10; sel++) {
		writel(sel, dbg_sel);
		dev_info(dev, "%s: sel=0x%08x data=0x%08x\n",
				 mod_name, sel, readl(dbg_port));
	}
}

void mtk_cam_dump_rcnc_debug(struct mtk_raw_device *raw_dev,
			     const char *mod_name, unsigned int base)
{
	struct device *dev = raw_dev->dev;
	void __iomem *dbg_sel =  raw_dev->base + base + RCNC_DBG_DEBUG_SEL;
	void __iomem *dbg_port = raw_dev->base + base + RCNC_DBG_DEBUG_DATA;
	int sel = 0;

	for (sel = 0x0; sel <= 0x4; sel++) {
		writel(sel, dbg_sel);
		dev_info(dev, "%s: sel=0x%08x data=0x%08x\n",
			 mod_name, sel, readl(dbg_port));
	}
}

void mtk_cam_dump_raw_pmrg_debug(struct mtk_raw_device *raw_dev,
				 const char *mod_name, unsigned int base)
{
	struct device *dev = raw_dev->dev;
	void __iomem *dbg_sel =  raw_dev->base + base + PMRG_DBG_DEBUG_SEL;
	void __iomem *dbg_port = raw_dev->base + base + PMRG_DBG_DEBUG_DATA;
	int sel = 0;

	for (sel = 0x0; sel <= 0xb; sel++) {
		writel(sel, dbg_sel);
		dev_info(dev, "%s: sel=0x%08x data=0x%08x\n",
			 mod_name, sel, readl(dbg_port));
	}
}

void mtk_cam_dump_yuv_pmrg_debug(struct mtk_raw_device *raw_dev,
				 const char *mod_name, unsigned int base)
{
	struct device *dev = raw_dev->dev;
	void __iomem *dbg_sel =  raw_dev->ctl2_base + base + PMRG_DBG_DEBUG_SEL;
	void __iomem *dbg_port = raw_dev->ctl2_base + base + PMRG_DBG_DEBUG_DATA;
	int sel = 0;

	for (sel = 0x0; sel <= 0xb; sel++) {
		writel(sel, dbg_sel);
		dev_info(dev, "%s: sel=0x%08x data=0x%08x\n",
			 mod_name, sel, readl(dbg_port));
	}
}

void mtk_cam_dump_cq_debug(struct mtk_raw_device *raw_dev)
{
	void __iomem *dbg_sel =  raw_dev->base + REG_CAMCQ_DBG_DEBUG_SEL;
	void __iomem *dbg_port = raw_dev->base + REG_CAMCQ_DBG_DEBUG_DATA;
	u32 ori_cq_en = readl(raw_dev->base_inner + REG_CAMCQ_CQ_EN);
	u32 ori_cq_sub_en = readl(raw_dev->base_inner + REG_CAMCQ_CQ_SUB_EN);
	u32 cq_en, cq_sub_en;
	int sel = 0, main_sub_sel = 0, i = 0;
	static const u32 crc_debug_sel[] = {
		/* req group 1~7,10,11 */
		0x0, 0x1, 0x2, 0x4, 0x5, 0x6, 0x8, 0x9, 0xa, 0xc, 0xd, 0xe,
	};

	dump_raw_sub_reg(raw_dev, "cq_debug before");

	for (main_sub_sel = 0; main_sub_sel <= 1; ++main_sub_sel) {
		cq_en = ori_cq_en;
		SET_FIELD(&cq_en, CAMCQ_CQ_DBG_MAIN_SUB_SEL, main_sub_sel);
		writel(cq_en, raw_dev->base + REG_CAMCQ_CQ_EN);

		for (sel = 0x0; sel <= 0x8; sel++) {
			writel(sel, dbg_sel);
			dev_info(raw_dev->dev,
				"%s: %s sel=0x%08x data=0x%08x\n",
				__func__, (main_sub_sel) ? "sub" : "main",
				sel, readl(dbg_port));
		}
	}

	/* main cq CRC */
	cq_en = ori_cq_en;
	SET_FIELD(&cq_en, CAMCQ_CQ_DBG_MAIN_SUB_SEL, 0);
	SET_FIELD(&cq_en, CAMCQ_CQ_DBG_SEL, 1);
	writel(cq_en, raw_dev->base + REG_CAMCQ_CQ_EN);

	for (i = 0; i < ARRAY_SIZE(crc_debug_sel); ++i) {
		writel(crc_debug_sel[i], dbg_sel);
		dev_info(raw_dev->dev,
			"%s: main crc sel=0x%08x data=0x%08x\n",
			__func__, crc_debug_sel[i], readl(dbg_port));
	}

	/* sub cq CRC */
	cq_en = ori_cq_en;
	SET_FIELD(&cq_en, CAMCQ_CQ_DBG_MAIN_SUB_SEL, 1);
	SET_FIELD(&cq_en, CAMCQ_CQ_DBG_SEL, 1);
	writel(cq_en, raw_dev->base + REG_CAMCQ_CQ_EN);

	cq_sub_en = ori_cq_sub_en;
	SET_FIELD(&cq_sub_en, CAMCQ_CQ_SUB_DBG_SEL, 1);
	writel(cq_sub_en, raw_dev->base + REG_CAMCQ_CQ_SUB_EN);

	for (i = 0; i < ARRAY_SIZE(crc_debug_sel); ++i) {
		writel(crc_debug_sel[i], dbg_sel);
		dev_info(raw_dev->dev,
			"%s: sub crc sel=0x%08x data=0x%08x\n",
			__func__, crc_debug_sel[i], readl(dbg_port));
	}

	dev_info(raw_dev->dev, "%s: start_status 0x%08x",
		__func__, readl(raw_dev->base + REG_CAMCTL_CQ_START_ST));

	writel(ori_cq_en, raw_dev->base + REG_CAMCQ_CQ_EN);
	writel(ori_cq_en, raw_dev->base_inner + REG_CAMCQ_CQ_EN);
	writel(ori_cq_sub_en, raw_dev->base + REG_CAMCQ_CQ_SUB_EN);
	writel(ori_cq_sub_en, raw_dev->base_inner + REG_CAMCQ_CQ_SUB_EN);

	dump_raw_sub_reg(raw_dev, "cq_debug after");
}

void mtk_cam_dump_lsc_debug(struct mtk_raw_device *raw_dev)
{
	struct device *dev = raw_dev->dev;
	void __iomem *dbg_sel =  raw_dev->ctl5_base + REG_LSC_DBG_DEBUG_SEL;
	void __iomem *dbg_port = raw_dev->ctl5_base + REG_LSC_DBG_DEBUG_DATA;
	int sel = 0;

	for (sel = 0x0; sel <= 0x4; sel++) {
		writel(sel, dbg_sel);
		dev_info(dev, "%s: sel=0x%08x data=0x%08x\n",
			 __func__, sel, readl(dbg_port));
	}
}

